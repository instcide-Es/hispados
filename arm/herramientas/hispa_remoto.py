#!/usr/bin/env python3
# hispa_remoto.py - cliente de la consola remota de Hispa-ARM (puerto 2323).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Python 3 estándar, sin nada que instalar. La consola remota NO va cifrada
# (es para la red de casa; SSH llegará en la etapa 5).
#
# La clave NUNCA en la línea de órdenes (se vería en «ps»): se lee de la
# variable HISPA_CLAVE o de un fichero (por omisión ~/.hispa_clave, que
# debería ser solo suyo: chmod 600).
#
#   hispa_remoto.py 192.168.1.30                    interactivo
#   hispa_remoto.py 192.168.1.30 --orden placa --orden red
#   hispa_remoto.py 192.168.1.30:2323 --clave-fichero /ruta/clave --orden "eco ñ"
#   hispa_remoto.py 192.168.1.30 --mensajes          lee los mensajes y sale
#   hispa_remoto.py 192.168.1.30 --mensaje "hola, ¿me ves?"   uno a la pantalla
#   hispa_remoto.py 192.168.1.30 --orden "diario 50"  lo que se hizo en la Pi
#   hispa_remoto.py 192.168.1.30 --actualiza Hispa-ARM-0.0.11-RPi3.nucleo
#       (0.0.7) manda un núcleo FIRMADO, lo arranca en caliente, vuelve a
#       entrar, comprueba que ha arrancado esa versión y la confirma. Si algo
#       falla lo dice y NO confirma (a los pocos minutos vuelve sola la
#       versión de la tarjeta). --sin-confirmar: lo deja «en prueba».
#
# En modo interactivo, los mensajes que se escriben en la pantalla de la Pi
# («mensaje …») salen al momento en un recuadro, con un pitido.
#
# En lote, escribe lo que contesta cada orden (sin el eco ni el indicador) y
# sale con 0 si todo fue bien, 2 si la clave no vale, 3 si no se puede
# conectar o se corta. Con --actualiza, además: 4 si el paquete no se manda o
# la placa lo rechaza (no se ha cambiado nada) y 5 si el núcleo nuevo no
# arranca, no es el que se mandó o no se deja confirmar (vuelve o volverá la
# versión de la tarjeta).
#
# El paquete se manda por la MISMA sesión, en binario: tras «actualiza recibe»
# la placa contesta «LISTO …» y a partir de ahí lee octetos CRUDOS, exactamente
# 256 + t (la cabecera dice t). Crudos quiere decir crudos: un 0xFF se manda
# como un 0xFF (NO se dobla, como pediría telnet) y un «\r\n» de la imagen
# son esos dos octetos. Ni uno de más: lo que sobre cierra la sesión.
import argparse
import os
import re
import select
import socket
import struct
import sys
import threading
import time

INDICADOR = b"Hispa-ARM> "
AVISO_MENSAJE = "MENSAJE DE LA PANTALLA".encode()
MAX_LINEA = 66          # letras que caben en la línea de la consola de la Pi
ANSI = re.compile(rb"\x1b\[[0-9;]*[A-Za-z]")
# las negociaciones de telnet (la Pi ofrece WILL ECHO y WILL SGA al conectar)
IAC = re.compile(rb"\xff[\xfb-\xfe].")


def lee_clave(fichero):
    c = os.environ.get("HISPA_CLAVE")
    if c:
        return c.strip()
    ruta = os.path.expanduser(fichero)
    try:
        with open(ruta, encoding="utf-8") as f:
            return f.readline().strip()
    except OSError:
        sys.exit("No encuentro la clave: ponga HISPA_CLAVE o el fichero %s." % ruta)


class Remoto:
    def __init__(self, ip, puerto, tope):
        self.s = socket.create_connection((ip, puerto), timeout=tope)
        self.s.settimeout(None)
        self.buf = b""
        self.tope = tope

    def recibe(self, espera):
        r, _, _ = select.select([self.s], [], [], espera)
        if not r:
            return True
        d = self.s.recv(65536)
        if not d:
            return False
        self.buf += d
        return True

    def hasta(self, *marcas, tope=None):
        """lee hasta que salga alguna marca; devuelve (lo leído, marca) o (lo leído, None)"""
        fin = time.time() + (tope or self.tope)
        while True:
            for m in marcas:
                i = self.buf.find(m)
                if i >= 0:
                    hecho = self.buf[:i + len(m)]
                    self.buf = self.buf[i + len(m):]
                    return hecho, m
            if time.time() > fin or not self.recibe(0.2):
                hecho, self.buf = self.buf, b""
                return hecho, None

    def manda(self, texto):
        self.s.sendall(texto.encode("utf-8") if isinstance(texto, str) else texto)

    def entra(self, clave):
        _, m = self.hasta(b"Clave: ", b"espere", b"Ya hay una")
        if m != b"Clave: ":
            resto, _ = self.hasta(b"\n", tope=2)
            sys.stderr.write("La Pi no deja entrar: %s\n" % (m or b"").decode() + resto.decode("utf-8", "replace"))
            return False
        self.manda(clave + "\r\n")
        hecho, m = self.hasta(INDICADOR, b"incorrecta")
        self.bienvenida = ANSI.sub(b"", IAC.sub(b"", hecho)).replace(b"\r", b"").decode("utf-8", "replace")
        if m != INDICADOR:
            sys.stderr.write("Clave incorrecta (o se acabó el tiempo).\n")
            return False
        return True

    def orden(self, o):
        self.manda(o + "\r")
        hecho, m = self.hasta(b"\n" + INDICADOR, b"\r" + INDICADOR, tope=max(self.tope, 30))
        texto = ANSI.sub(b"", IAC.sub(b"", hecho)).replace(b"\r", b"")
        if m:
            texto = texto[:-len(INDICADOR)]
        lineas = texto.decode("utf-8", "replace").split("\n")
        if lineas and lineas[0].strip() == o.strip():
            lineas = lineas[1:]		# el eco de lo escrito
        return "\n".join(lineas).rstrip("\n"), m is not None


VERSION_RE = re.compile(r"Hispa-ARM (\d+)\.(\d+)\.(\d+), serie (\d+): arrancada (EN CALIENTE|de la tarjeta)")
TROZO = 1024


def estado(r):
    """lo que dice «actualiza»: (versión, serie, en caliente, en prueba, texto) o None"""
    texto, bien = r.orden("actualiza")
    m = VERSION_RE.search(texto)
    if not bien or not m:
        return None
    return ((int(m.group(1)), int(m.group(2)), int(m.group(3))), int(m.group(4)),
            m.group(5) == "EN CALIENTE", "EN PRUEBA: confirme" in texto, texto)


def lee_paquete(fichero):
    """el .nucleo y lo que dice su cabecera (sin fiarse: la placa lo comprueba todo)"""
    with open(fichero, "rb") as f:
        d = f.read()
    if len(d) < 256 + 1024 or d[:8] != b"HISPAARM":
        raise ValueError("no es un paquete de Hispa-ARM (.nucleo)")
    ma, me, pa = struct.unpack_from("<HHH", d, 20)
    serie, tam = struct.unpack_from("<QI", d, 32)
    if tam != len(d) - 256:
        raise ValueError("la cabecera dice %d octetos de imagen y el fichero trae %d (¿cortado?)" % (tam, len(d) - 256))
    if tam > (1 << 20):
        raise ValueError("la imagen pasa de 1 MiB")
    if d[192:256] == bytes(64):
        raise ValueError("está SIN FIRMAR (es un .sinfirma: falta pegarle la firma con arm_paquete.py pega)")
    return d, (ma, me, pa), serie


def di(texto):
    sys.stdout.write(texto + "\n")
    sys.stdout.flush()


def lineas_de(crudo):
    return [l.strip() for l in ANSI.sub(b"", crudo).replace(b"\r", b"").decode("utf-8", "replace").split("\n") if l.strip()]


def actualiza(ip, puerto, clave, a):
    """manda, arranca, vuelve a entrar, comprueba la versión y confirma"""
    try:
        paquete, version, serie = lee_paquete(a.actualiza)
    except (OSError, ValueError) as e:
        sys.stderr.write("%s: %s. No se ha mandado nada.\n" % (a.actualiza, e))
        return 4
    v = "%d.%d.%d" % version
    try:
        r = Remoto(ip, puerto, a.tope)
    except OSError as e:
        sys.stderr.write("No se puede conectar a %s:%d (%s). No se ha mandado nada.\n" % (ip, puerto, e))
        return 3
    try:
        if not r.entra(clave):
            return 2
        e = estado(r)
        if not e:
            sys.stderr.write("La placa no entiende «actualiza» (¿es una versión anterior a la 0.0.7?). No se ha mandado nada.\n")
            return 4
        v_de, serie_de = "%d.%d.%d" % e[0], e[1]
        di("La placa lleva Hispa-ARM %s (serie %d). El paquete: Hispa-ARM %s (serie %d), %d octetos." %
           (v_de, serie_de, v, serie, len(paquete)))
        if e[3]:
            sys.stderr.write("La placa está EN PRUEBA con un núcleo sin confirmar: no se encadena. No se ha mandado nada.\n")
            return 4
        if "NO DISPONIBLE" in e[4]:
            motivo = [l for l in e[4].split("\n") if "NO DISPONIBLE" in l][0].strip()
            sys.stderr.write("%s No se ha mandado nada.\n" % motivo)
            return 4
        if serie <= serie_de:
            sys.stderr.write("La serie del paquete (%d) no es mayor que la de la placa (%d): lo rechazaría. "
                             "No se ha mandado nada.\n" % (serie, serie_de))
            return 4
        # ---- mandar ----
        r.manda("actualiza recibe\r")
        hecho, m = r.hasta(b"LISTO 256+", b"\n" + INDICADOR, tope=max(a.tope, 60))
        if m != b"LISTO 256+":
            sys.stderr.write("La placa no quiere recibir: %s\nNo se ha mandado nada.\n" % " ".join(lineas_de(hecho)[1:]).replace(INDICADOR.decode().strip(), "").strip())
            return 4
        r.hasta(INDICADOR, tope=10)		# el resto de la línea «LISTO» y el indicador
        fin = time.time() + 150
        enviado = 0
        visto = b""
        resultado = None
        while resultado is None:
            if time.time() > fin:
                sys.stderr.write("La placa no contesta. NO se ha arrancado nada.\n")
                return 3
            if enviado < len(paquete):
                _, w, _ = select.select([], [r.s], [], 0.2)
                if w:
                    # crudos, tal cual: ni se dobla el 0xFF ni se toca el \r\n
                    enviado += r.s.send(paquete[enviado:enviado + TROZO])
            if not r.recibe(0 if enviado < len(paquete) else 0.5):
                visto += r.buf
                r.buf = b""
                resultado = "cortado"
                break
            while b"\n" in r.buf:
                linea, r.buf = r.buf.split(b"\n", 1)
                visto += linea + b"\n"
                t = linea.decode("utf-8", "replace").strip()
                if not t:
                    continue
                if t.startswith("VAN "):
                    if sys.stdout.isatty():
                        sys.stdout.write("\r  " + t + " ")
                        sys.stdout.flush()
                    continue
                di(("\n" if sys.stdout.isatty() else "") + "  " + t)
                if t.startswith("FIRMA BUENA"):
                    resultado = "buena"
                elif t.startswith("RECHAZADO"):
                    resultado = "rechazado"
        if resultado != "buena":
            for t in lineas_de(r.buf):
                di("  " + t)
            if resultado == "cortado" and b"RECHAZADO" not in visto:
                sys.stderr.write("Se cortó la sesión a mitad del paquete. La placa tira lo recibido: no se ha cambiado nada.\n")
                return 3
            sys.stderr.write("La placa ha RECHAZADO el paquete. No se ha cambiado nada.\n")
            return 4
        r.hasta(b"\n", tope=2)			# «Para arrancarla: …»
        if a.solo_manda:
            di("El paquete queda en la memoria de la placa, comprobado. Para arrancarlo: «actualiza arranca».")
            r.manda("salir\r")
            r.hasta(b"Hasta luego", tope=2)
            return 0
        # ---- arrancar ----
        r.manda("actualiza arranca\r")
        hecho, m = r.hasta(b"Se corta esta sesi", b"\n" + INDICADOR, tope=30)
        if m != b"Se corta esta sesi":
            sys.stderr.write("La placa no lo arranca: %s\n" % " ".join(lineas_de(hecho)[1:]))
            return 4
        r.hasta(b"de la tarjeta.", tope=3)
        di("La placa arranca Hispa-ARM %s en caliente; se corta la sesión. Esperando a que vuelva..." % v)
    except OSError as e:
        sys.stderr.write("Se cortó la conexión (%s).\n" % e)
        return 3
    finally:
        r.s.close()

    # ---- volver a entrar, comprobar la versión y confirmar ----
    time.sleep(3)
    fin = time.time() + a.espera
    intento = 0
    ultimo = "no contesta"
    while time.time() < fin:
        intento += 1
        try:
            r = Remoto(ip, puerto, min(a.tope, 8))
        except OSError as e:
            ultimo = "no se puede conectar (%s)" % e
            time.sleep(2)
            continue
        try:
            if not r.entra(clave):
                ultimo = "no deja entrar con la clave"
                time.sleep(3)
                continue
            e = estado(r)
            if not e:
                ultimo = "no contesta a «actualiza»"
                time.sleep(2)
                continue
            v_es = "%d.%d.%d" % e[0]
            if (e[0], e[1]) != (version, serie) or not e[2]:
                sys.stderr.write("La placa ha vuelto con Hispa-ARM %s (serie %d), %s: el núcleo nuevo NO ha arrancado bien "
                                 "(o se ha reiniciado). NO se confirma nada.\n" %
                                 (v_es, e[1], "en caliente" if e[2] else "arrancada de la tarjeta"))
                return 5
            di("Ha arrancado Hispa-ARM %s (serie %d) en caliente y se entra con la clave (intento %d)." % (v_es, e[1], intento))
            if not e[3]:
                di("Ya estaba confirmada.")
                return guarda(ip, puerto, clave, a, r, version, serie) if a.guarda else 0
            if a.sin_confirmar:
                di("Queda EN PRUEBA y SIN CONFIRMAR (--sin-confirmar): si nadie escribe «actualiza confirma», "
                   "vuelve sola la versión de la tarjeta.")
                return 0
            texto, bien = r.orden("actualiza confirma")
            for l in texto.split("\n"):
                if l.strip():
                    di("  " + l.strip())
            e = estado(r)
            if "Arranque bueno confirmado" not in texto or not e or e[3]:
                sys.stderr.write("NO se ha podido confirmar: la placa volverá sola a la versión de la tarjeta.\n")
                return 5
            if a.guarda:
                di("CONFIRMADA en memoria: ahora se guarda en la tarjeta (--guarda).")
                return guarda(ip, puerto, clave, a, r, version, serie)
            di("CONFIRMADA: la placa se queda con Hispa-ARM %s hasta el próximo apagado o reinicio "
               "(la tarjeta sigue con la %s: para dejarla, --guarda o «actualiza guarda»)." % (v_es, v_de))
            try:
                r.manda("salir\r")
                r.hasta(b"Hasta luego", tope=2)
            except OSError:
                pass
            return 0
        except OSError as e:
            ultimo = "se cortó (%s)" % e
            time.sleep(2)
        finally:
            r.s.close()
    sys.stderr.write("La placa no ha vuelto en %d s (%s). NO se ha confirmado nada: si el núcleo nuevo no va, "
                     "la placa vuelve sola a la versión de la tarjeta (el vigilante).\n" % (a.espera, ultimo))
    return 5


def guarda(ip, puerto, clave, a, r, version, serie):
    """(etapa 2) «actualiza guarda»: la versión confirmada se escribe en la
    ranura de la tarjeta que NO es la estable; luego se reinicia, el eslabón
    la arranca EN PRUEBA desde la tarjeta, se vuelve a entrar, se comprueba y
    se confirma (y pasa a ser la estable). Si algo falla, la estable sigue."""
    v = "%d.%d.%d" % version
    texto, bien = r.orden("actualiza guarda")
    for l in texto.split("\n"):
        if l.strip():
            di("  " + l.strip())
    if "GUARDADA en la ranura" not in texto:
        sys.stderr.write("NO se ha guardado en la tarjeta (la copia estable sigue como estaba).\n")
        return 6
    try:
        r.manda("reinicia\r")
    except OSError:
        pass
    di("Reinicio: el eslabón tiene que arrancar la %s EN PRUEBA desde la tarjeta..." % v)
    time.sleep(5)
    fin, ultimo = time.time() + a.espera, "no ha vuelto"
    while time.time() < fin:
        try:
            r2 = Remoto(ip, puerto, min(a.tope, 8))
        except OSError as e:
            ultimo = "no se puede conectar (%s)" % e
            time.sleep(2)
            continue
        try:
            if not r2.entra(clave):
                ultimo = "no deja entrar"
                time.sleep(3)
                continue
            e = estado(r2)
            if not e:
                ultimo = "no contesta a «actualiza»"
                time.sleep(2)
                continue
            if (e[0], e[1]) != (version, serie) or e[2] or not e[3] or "por el eslabón" not in e[4]:
                sys.stderr.write("Tras reiniciar NO está la %s de la tarjeta EN PRUEBA (está la %d.%d.%d, serie %d%s): "
                                 "NO se confirma nada; si la nueva no va, el eslabón vuelve solo a la estable.\n" %
                                 ((v,) + e[0] + (e[1], ", en prueba" if e[3] else "")))
                return 5
            texto, bien = r2.orden("actualiza confirma")
            for l in texto.split("\n"):
                if l.strip():
                    di("  " + l.strip())
            if "pasa a ser la copia ESTABLE" not in texto:
                sys.stderr.write("NO se ha podido apuntar como estable: al reiniciar volverá la estable anterior.\n")
                return 5
            di("GUARDADA Y CONFIRMADA: la tarjeta arranca ya Hispa-ARM %s (serie %d); la anterior queda de respaldo." % (v, serie))
            try:
                r2.manda("salir\r")
                r2.hasta(b"Hasta luego", tope=2)
            except OSError:
                pass
            return 0
        except OSError as x:
            ultimo = "se cortó (%s)" % x
            time.sleep(2)
        finally:
            r2.s.close()
    sys.stderr.write("La placa no ha vuelto en %d s (%s). Sin confirmar, el eslabón vuelve solo a la copia estable.\n"
                     % (a.espera, ultimo))
    return 5


def interactivo(r):
    def lector():
        cola = b""
        while True:
            try:
                d = r.s.recv(4096)
            except OSError:
                break
            if not d:
                break
            # un mensaje de la pantalla: además del recuadro, un pitido
            if AVISO_MENSAJE in cola + d:
                sys.stdout.write("\a")
            cola = (cola + d)[-len(AVISO_MENSAJE):]
            sys.stdout.write(IAC.sub(b"", d).decode("utf-8", "replace"))
            sys.stdout.flush()
        os._exit(0)
    for linea in getattr(r, "bienvenida", "").split("\n"):
        if "sin leer" in linea:
            sys.stdout.write(linea.strip() + "\a\n")
    sys.stdout.write("Conectado. «salir» o Ctrl+D para acabar; «mensaje <texto>» para\n"
                     "escribir en la pantalla de la Pi.\n" + INDICADOR.decode())
    sys.stdout.flush()
    threading.Thread(target=lector, daemon=True).start()
    for linea in sys.stdin:
        r.manda(linea.rstrip("\n") + "\r")
    r.manda("salir\r")
    time.sleep(1)


def main():
    p = argparse.ArgumentParser(description="Consola remota de Hispa-ARM (sin cifrar: solo la red de casa).")
    p.add_argument("direccion", help="IP de la Pi (o IP:puerto)")
    p.add_argument("--puerto", type=int, default=2323)
    p.add_argument("--clave-fichero", default="~/.hispa_clave",
                   help="fichero con la clave en la primera línea (o la variable HISPA_CLAVE)")
    p.add_argument("--orden", action="append", default=[], help="orden que mandar (se puede repetir)")
    p.add_argument("--mensajes", action="store_true", help="enseña los mensajes guardados y sale")
    p.add_argument("--mensaje", action="append", default=[], metavar="TEXTO",
                   help="manda un mensaje a la pantalla de la Pi (se puede repetir)")
    p.add_argument("--tope", type=float, default=10.0, help="segundos de espera")
    p.add_argument("--actualiza", metavar="FICHERO",
                   help="manda un núcleo firmado (.nucleo), lo arranca, vuelve a entrar, comprueba la versión y confirma")
    p.add_argument("--sin-confirmar", action="store_true",
                   help="con --actualiza: no confirma (el núcleo queda en prueba y, si nadie confirma, vuelve el de la tarjeta)")
    p.add_argument("--solo-manda", action="store_true",
                   help="con --actualiza: manda y deja que la placa lo compruebe, pero no lo arranca")
    p.add_argument("--guarda", action="store_true",
                   help="con --actualiza: tras confirmar, la guarda en la tarjeta (la ranura que no es la estable), "
                        "reinicia, la prueba desde la tarjeta y la confirma (etapa 2)")
    p.add_argument("--espera", type=int, default=120,
                   help="con --actualiza: segundos que se espera a que la placa vuelva (por omisión 120)")
    a = p.parse_args()
    if a.guarda and (not a.actualiza or a.sin_confirmar or a.solo_manda):
        p.error("--guarda va con --actualiza (y sin --sin-confirmar ni --solo-manda)")
    if a.actualiza and (a.orden or a.mensaje or a.mensajes):
        p.error("--actualiza va solo (sin --orden ni mensajes)")
    for t in a.mensaje:
        t = " ".join(t.split())
        if not t or len("mensaje " + t) > MAX_LINEA:
            p.error("el mensaje tiene que tener de 1 a %d letras" % (MAX_LINEA - len("mensaje ")))
        a.orden.append("mensaje " + t)
    if a.mensajes:
        a.orden.append("mensajes")
    ip, puerto = a.direccion, a.puerto
    if ":" in ip:
        ip, pp = ip.rsplit(":", 1)
        puerto = int(pp)
    clave = lee_clave(a.clave_fichero)
    if a.actualiza:
        return actualiza(ip, puerto, clave, a)
    try:
        r = Remoto(ip, puerto, a.tope)
    except OSError as e:
        sys.stderr.write("No se puede conectar a %s:%d (%s).\n" % (ip, puerto, e))
        return 3
    try:
        if not r.entra(clave):
            return 2
        if not a.orden:
            interactivo(r)
            return 0
        ok = True
        for o in a.orden:
            texto, bien = r.orden(o)
            print(texto)
            if not bien:
                sys.stderr.write("La orden «%s» no acabó (¿se cortó?).\n" % o)
                ok = False
                break
        try:
            r.manda("salir\r")
            r.hasta(b"Hasta luego", tope=2)
        except OSError:
            pass
        return 0 if ok else 3
    except OSError as e:
        sys.stderr.write("Se cortó la conexión (%s).\n" % e)
        return 3
    finally:
        r.s.close()


if __name__ == "__main__":
    sys.exit(main())
