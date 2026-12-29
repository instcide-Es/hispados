#!/usr/bin/env python3
# hispa_vigia.py - el VIGÍA de Hispa-ARM: escucha en la red local los avisos
# de las placas (los AVISOS del arranque con dos copias: la copia de
# respaldo, o la vuelta a la estable porque la nueva falló; el texto de la
# placa dice cuál y por qué), les
# acusa recibo y lo hace llegar a una persona con una orden que se configura
# (la que manda el correo o el Telegram). Va en otro ordenador de la red
# (una Raspberry, un PC encendido…), como servicio de un usuario sin
# privilegios (tools/LEEME-VIGIA.txt).
#
# La placa no lleva ni correo, ni TLS, ni contraseñas: manda un datagrama
# UDP corto y sin secretos (arm/aviso.c). Este guion tampoco lleva ni
# claves ni contraseñas: las tiene la orden externa, que es cosa aparte.
#
# Lo que llega por la red es HOSTIL: tope de tamaño, solo texto que se ve,
# solo de las redes permitidas, y nada de lo recibido se ejecuta ni se usa
# como ruta: solo va, como TEXTO, en un argumento de la orden (sin shell).
#
# Un aviso por suceso (la placa repite hasta el acuse; aquí no se repite) y,
# mientras la placa siga con el aviso, como mucho un recordatorio
# al día.
#
#   hispa_vigia.py --config /ruta/vigia.ini
#
# vigia.ini:
#   [vigia]
#   escucha = 0.0.0.0:7300
#   permitidas = 192.168.1.0/24
#   estado = /home/usuario/.local/state/hispa-vigia/estado.json
#   orden = /home/usuario/bin/manda-aviso --asunto "Hispa-ARM"
#   recordatorio_horas = 24
#   placas = 1A2B, 00FF        (opcional: solo estas; las demás se cuentan y se tiran)
#   avisos_hora = 10           (tope de avisos de TODAS las placas en una hora)
#   max_placas = 64            (tope de placas distintas que se recuerdan)
#   caducidad_dias = 7         (V-4: las placas no oídas en estos días se olvidan)
#
# V-1 (segunda vuelta): el UDP de la red local se puede falsificar. Por eso
# hay un tope GLOBAL de avisos por hora y de placas recordadas: un torrente
# de avisos falsos (cada uno con otra «placa») no dispara la orden más de
# «avisos_hora» veces en una hora; lo que pasa del tope se cuenta, se apunta
# en el registro (una vez por hora) y no se acusa (la placa de verdad lo
# repite y llega cuando haya sitio). Con «placas» solo se atiende a las
# conocidas. LÍMITE CONOCIDO (V-3): el acuse tampoco va firmado: alguien de
# la red local puede acusar en nombre del vigía y la placa dejaría de
# repetir su aviso; ver LEEME-VIGIA.txt.
#
# «orden» se parte como en la shell (shlex) pero NO pasa por la shell; el
# texto del aviso se añade como ÚLTIMO argumento.
#
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import argparse
import configparser
import ipaddress
import json
import os
import shlex
import socket
import subprocess
import sys
import time

TAM_MAX = 1024              # lo que pase de aquí no se mira
CAMPOS = ("placa", "suceso", "estado", "version", "motivo")
CABECERA = "HISPA-ARM AVISO 1"
ORDEN_TIEMPO = 60           # segundos que se le dan a la orden externa
AVISOS_HORA = 10            # V-1: tope de avisos (de todas las placas) por hora
MAX_PLACAS = 64             # V-1: tope de claves «placa@ip» recordadas
CADUCIDAD_DIAS = 7          # V-4: las no oídas en estos días se olvidan


def limpio(texto, tope):
    """solo letras que se ven (y el espacio): ni controles, ni ESC, ni
    caracteres de formato de Unicode que engañen a la vista"""
    import unicodedata
    salida = []
    for c in texto:
        cat = unicodedata.category(c)
        if c == " " or (cat[0] in "LNPS" and cat != "Co"):
            salida.append(c)
        else:
            salida.append("?")
        if len(salida) >= tope:
            break
    return "".join(salida)


def lee_aviso(datos):
    """el datagrama de la placa -> dict, o None si no es un aviso que valga"""
    if not datos or len(datos) > TAM_MAX:
        return None
    try:
        texto = datos.decode("utf-8", "strict")
    except UnicodeDecodeError:
        return None
    lineas = texto.split("\n")
    if lineas[0].rstrip("\r") != CABECERA:
        return None
    aviso = {}
    for l in lineas[1:]:
        l = l.rstrip("\r")
        if not l:
            continue
        if ":" not in l:
            return None
        clave, valor = l.split(":", 1)
        clave = clave.strip()
        if clave not in CAMPOS or clave in aviso:
            return None
        aviso[clave] = limpio(valor.strip(), 300)
    if set(aviso) != set(CAMPOS):
        return None
    placa = aviso["placa"]
    if len(placa) != 4 or any(c not in "0123456789ABCDEF" for c in placa):
        return None
    if not aviso["suceso"].isdigit() or len(aviso["suceso"]) > 9:
        return None
    if aviso["estado"] not in ("respaldo", "sigue"):
        return None
    aviso["suceso"] = int(aviso["suceso"])
    return aviso


def acuse(aviso):
    return ("HISPA-ARM ACUSE %s %d\n" % (aviso["placa"], aviso["suceso"])).encode()


class Vigia:
    def __init__(self, orden, permitidas, ruta_estado, recordatorio_horas=24, reloj=time.time, registro=None,
                 placas=None, avisos_hora=AVISOS_HORA, max_placas=MAX_PLACAS, caducidad_dias=CADUCIDAD_DIAS):
        self.orden = list(orden)
        self.placas = set(placas) if placas else None
        self.avisos_hora = int(avisos_hora)
        self.max_placas = int(max_placas)
        # V-4: el cupo no se llena para siempre: lo que no se oye en
        # «caducidad_dias» se olvida (y con «placas = …» no se puede llenar)
        self.caducidad = float(caducidad_dias) * 86400
        self.disparos = []          # cuándo se lanzó la orden (la última hora)
        self.descartados = 0        # lo que no se atendió por los topes
        self.ultimo_tope = None     # cuándo se apuntó en el registro
        self.permitidas = [ipaddress.ip_network(p, strict=False) for p in permitidas]
        self.ruta_estado = ruta_estado
        self.recordatorio = recordatorio_horas * 3600
        self.reloj = reloj
        self.registro = registro or (lambda t: print(t, flush=True))
        self.estado = {}
        self.carga()

    @staticmethod
    def entrada_vale(k, v):
        """V-2: lo del disco tampoco se cree a ciegas (tipos y tamaños)"""
        if not isinstance(k, str) or len(k) > 80 or not isinstance(v, dict):
            return False
        if not isinstance(v.get("suceso"), int) or isinstance(v.get("suceso"), bool):
            return False
        if not isinstance(v.get("motivo"), str) or not isinstance(v.get("version", ""), str):
            return False
        for campo in ("ultimo_aviso", "visto"):
            u = v.get(campo, 0)
            if not isinstance(u, (int, float)) or isinstance(u, bool) or u != u:
                return False
        return True

    def caduca(self, ahora):
        """V-4: se olvidan las placas no oídas en «caducidad» segundos"""
        viejas = [k for k, v in self.estado.items()
                  if ahora - v.get("visto", v.get("ultimo_aviso", 0)) > self.caducidad]
        for k in viejas:
            del self.estado[k]
        if viejas:
            self.registro("olvidadas %d placas no oídas en %g días" % (len(viejas), self.caducidad / 86400))
            self.guarda()
        return len(viejas)

    def carga(self):
        self.estado = {}
        try:
            with open(self.ruta_estado, encoding="utf-8") as f:
                e = json.load(f)
        except (OSError, ValueError, RecursionError):
            return
        if isinstance(e, dict):
            for k, v in e.items():
                if len(self.estado) >= self.max_placas:
                    break
                if self.entrada_vale(k, v):
                    self.estado[k] = v

    def guarda(self):
        """V-2: si no se puede (disco lleno, permisos), se dice y se sigue"""
        try:
            self.guarda_ya()
        except (OSError, TypeError, ValueError) as x:
            self.registro("NO SE PUEDE GUARDAR EL ESTADO (%s): %s" % (self.ruta_estado, x))

    def guarda_ya(self):
        d = os.path.dirname(self.ruta_estado)
        if d:
            os.makedirs(d, exist_ok=True)
        tmp = self.ruta_estado + ".nuevo"
        with open(tmp, "w", encoding="utf-8") as f:
            json.dump(self.estado, f, ensure_ascii=False, indent=1)
        os.replace(tmp, self.ruta_estado)

    def permitida(self, ip):
        try:
            a = ipaddress.ip_address(ip)
        except ValueError:
            return False
        return any(a in red for red in self.permitidas)

    def avisa(self, texto):
        """la orden externa, con el texto de ÚLTIMO argumento; sin shell"""
        try:
            r = subprocess.run(self.orden + [texto], shell=False, stdin=subprocess.DEVNULL,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               timeout=ORDEN_TIEMPO, close_fds=True)
            return r.returncode == 0
        except (OSError, subprocess.TimeoutExpired):
            return False

    def recibe(self, datos, ip):
        """un datagrama: devuelve el acuse (bytes) o None"""
        if not self.permitida(ip):
            return None
        aviso = lee_aviso(datos)
        if aviso is None:
            return None
        ahora = self.reloj()
        self.caduca(ahora)
        if self.placas is not None and aviso["placa"] not in self.placas:
            return self.descarta(ahora, "placa %s desconocida" % aviso["placa"])
        clave = "%s@%s" % (aviso["placa"], ip)
        previo = self.estado.get(clave)
        if previo is None and len(self.estado) >= self.max_placas:
            return self.descarta(ahora, "ya hay %d placas apuntadas" % self.max_placas)
        if previo is not None:
            # V-4: oída; se apunta en disco como mucho una vez por hora
            if ahora - previo.get("visto", 0) >= 3600:
                previo["visto"] = ahora
                self.guarda()
        nuevo = (previo is None or previo.get("suceso") != aviso["suceso"] or previo.get("motivo") != aviso["motivo"])
        texto = None
        if nuevo:
            # (sin tocar el protocolo: «estado: respaldo» es solo «aviso
            # nuevo»; lo que pasó lo dice el texto de la placa)
            texto = ("Hispa-ARM: AVISO del arranque con dos copias en la placa %s (%s).\n"
                     "Versión: %s\nMotivo: %s\nSuceso: %d" % (aviso["placa"], ip, aviso["version"], aviso["motivo"], aviso["suceso"]))
        elif ahora - previo.get("ultimo_aviso", 0) >= self.recordatorio:
            texto = ("Hispa-ARM (recordatorio): la placa %s (%s) SIGUE con el AVISO del arranque con dos copias.\n"
                     "Versión: %s\nMotivo: %s\nSuceso: %d" % (aviso["placa"], ip, aviso["version"], aviso["motivo"], aviso["suceso"]))
        if texto is not None:
            self.disparos = [t for t in self.disparos if ahora - t < 3600]
            if len(self.disparos) >= self.avisos_hora:
                return self.descarta(ahora, "ya van %d avisos en la última hora" % self.avisos_hora)
            self.disparos.append(ahora)
            enviado = self.avisa(texto)
            self.registro("%s aviso de %s suceso %d: %s" % ("ENVIADO" if enviado else "NO SE PUDO ENVIAR",
                                                          clave, aviso["suceso"], aviso["motivo"]))
            if enviado or nuevo:
                # si la orden falla, se vuelve a intentar con el próximo
                # «sigue» de la placa (cada hora), no a cada datagrama
                self.estado[clave] = {"suceso": aviso["suceso"], "motivo": aviso["motivo"],
                                      "version": aviso["version"], "visto": ahora,
                                      "ultimo_aviso": ahora if enviado else ahora - self.recordatorio + 3600}
                self.guarda()
        return acuse(aviso)

    def descarta(self, ahora, porque):
        """V-1: no se atiende (ni se acusa); se cuenta y, como mucho una vez
        por hora, se apunta en el registro"""
        self.descartados += 1
        if self.ultimo_tope is None or ahora - self.ultimo_tope >= 3600:
            self.ultimo_tope = ahora
            self.registro("TOPE: avisos sin atender (%s); van %d" % (porque, self.descartados))
        return None


def lee_config(ruta):
    c = configparser.ConfigParser(interpolation=None)
    with open(ruta, encoding="utf-8") as f:
        c.read_file(f)
    s = c["vigia"]
    host, _, puerto = s.get("escucha", "0.0.0.0:7300").rpartition(":")
    orden = shlex.split(s["orden"])
    if not orden or not os.path.isabs(orden[0]):
        raise ValueError("«orden» tiene que empezar por la ruta completa de un programa")
    permitidas = [p.strip() for p in s.get("permitidas", "192.168.0.0/16").split(",") if p.strip()]
    estado = s.get("estado", os.path.expanduser("~/.local/state/hispa-vigia/estado.json"))
    placas = [p.strip().upper() for p in s.get("placas", "").split(",") if p.strip()]
    for p in placas:
        if len(p) != 4 or any(c not in "0123456789ABCDEF" for c in p):
            raise ValueError("«placas»: %r no es un número de placa (4 cifras hexadecimales)" % p)
    avisos_hora = s.getint("avisos_hora", AVISOS_HORA)
    max_placas = s.getint("max_placas", MAX_PLACAS)
    caducidad = s.getfloat("caducidad_dias", CADUCIDAD_DIAS)
    if avisos_hora < 1 or max_placas < 1 or not caducidad > 0:
        raise ValueError("«avisos_hora», «max_placas» y «caducidad_dias» tienen que ser más que 0")
    return (host or "0.0.0.0", int(puerto), orden, permitidas, estado, s.getfloat("recordatorio_horas", 24),
            placas or None, avisos_hora, max_placas, caducidad)


def sirve(sock, vigia, una_vez=False):
    while True:
        try:
            datos, (ip, puerto) = sock.recvfrom(TAM_MAX + 1)
        except socket.timeout:
            if una_vez:
                return
            continue
        try:
            respuesta = vigia.recibe(datos, ip)
        except Exception as x:      # V-2: un fallo no tira el servicio
            try:
                vigia.registro("FALLO al atender un datagrama de %s: %r" % (ip, x))
            except Exception:
                pass
            respuesta = None
        if respuesta:
            try:
                sock.sendto(respuesta, (ip, puerto))
            except OSError:
                pass
        if una_vez:
            return


def main(argv=None):
    a = argparse.ArgumentParser(description="El vigía de Hispa-ARM (avisos del arranque con dos copias).")
    a.add_argument("--config", required=True)
    a.add_argument("--prueba", help="manda este texto con la orden configurada y sale")
    o = a.parse_args(argv)
    host, puerto, orden, permitidas, estado, horas, placas, avisos_hora, max_placas, caducidad = lee_config(o.config)
    v = Vigia(orden, permitidas, estado, horas, placas=placas, avisos_hora=avisos_hora, max_placas=max_placas,
              caducidad_dias=caducidad)
    if placas is None:
        v.registro("OJO: sin «placas = …» en vigia.ini: cualquiera de la red local puede ocupar el cupo de placas (ver LEEME-VIGIA)")
    if o.prueba is not None:
        ok = v.avisa(limpio(o.prueba, 500))
        print("orden: " + ("bien" if ok else "FALLA"))
        return 0 if ok else 1
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((host, puerto))
    v.registro("vigía escuchando en %s:%d (redes %s)" % (host, puerto, ", ".join(permitidas)))
    sirve(sock, v)


if __name__ == "__main__":
    sys.exit(main())
