#!/usr/bin/env python3
# pruebas_qemu.py - prueba Hispa-ARM en QEMU -M raspi3b (sin ventana).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Como en la Raspberry Pi 3B de verdad, la consola es la mini-UART: el primer
# -serial (la PL011) va a un archivo y el segundo (la mini-UART) a la
# entrada y la salida de QEMU, por donde se teclean las órdenes (en UTF-8,
# como las manda PuTTY con el teclado español) y se leen las respuestas.
#
#  1) arranque a 640 x 480: el saludo, la frecuencia, la pantalla; las
#     órdenes una a una; la edición (flechas, retroceso, Supr, historial,
#     Tab, Ctrl+U); las tildes y ñ ¿ ¡ € @ \ con «eco»; «apaga»;
#     capturas de la pantalla (y que la zona de la consola cambia);
#  2) arranque a 1920 x 1080: que la pantalla es la del «monitor» y el reloj
#     avanza en ella;
#  3) «reinicia»: el vigilante reinicia (QEMU, con -no-reboot, se cierra);
#  4) el núcleo de prueba de la excepción (kernel8-excepcion.img);
#  5) la red (0.0.3): «-device usb-net» (CDC-ECM; QEMU no tiene el LAN9514)
#     y «usb-kbd» detrás del concentrador de QEMU: la enumeración, DHCP
#     contra la red de usuario, ping, el teclado español (sendkey) y la
#     consola remota por hostfwd con su clave (la buena, las malas y el
#     freno, una sola sesión, telnet, inactividad) y hispa_remoto.py;
#  6) sin clave en cmdline.txt (no se abre) y con dirección fija; 7) una
#     clave corta (no vale);
#  9) (0.0.4) un concentrador vacío: el diagnóstico del USB en la pantalla,
#     y la red (usb-net) enchufada después, con la placa en marcha;
#  8) una red local «de pega»: tramas Ethernet crudas por -netdev dgram:
#     ARP, el ping que llega y SYN desde dentro y desde fuera de la LAN;
# (0.0.6) en 1, «mensajes», «msg» y «diario» en la de la pantalla; en 5,
#     «mensaje» en los dos sentidos (el recuadro en vídeo inverso en la
#     pantalla y su contraste), los mensajes sin leer al entrar, «mensajes»,
#     «diario» desde la remota (sin la clave aunque se teclee) y
#     hispa_remoto.py --mensajes / --mensaje.
# (0.0.7) 11 a 16) la carga por red firmada, con los núcleos de pruebas (CLAVES DE
#     PRUEBAS) y paquetes firmados aquí con la clave de pruebas: el ciclo
#     entero con hispa_remoto.py --actualiza (recibir, FIRMA BUENA, salto en
#     caliente, «en prueba», confirmar), dos cargas seguidas, sin confirmar
#     (vuelve la de la tarjeta al acabar el plazo), un núcleo que se cuelga
#     (el vigilante), uno que se queda sin clave (S-4), «apaga» y «reinicia»
#     en prueba, y todos los paquetes malos.
#     EL VIGILANTE: QEMU -M raspi3b no cuenta PM_WDOG (se comprueba aquí, con
#     el núcleo «vigreal»: en cuanto se arma, reinicia). Los núcleos de QEMU
#     llevan por eso el vigilante SIMULADO: dejan marcas «#VIG» por la PL011 y
#     este guion hace de vigilante (si pasan 16 s sin marca, system_reset).
#
# Cada QEMU va en su propia sesión (setsid) con «timeout», y al acabar se
# mata su grupo entero (kill -- -PGID): nunca nada de más arriba.
#
#   python3 -I pruebas_qemu.py [carpeta]        (por omisión, construido/)
import os
import re
import signal
import socket
import struct
import hashlib
import shutil
import subprocess
import sys
import threading
import time
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import arm_paquete as PAQ  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else "construido"
if not os.path.isabs(OUT):
    OUT = os.path.join(AQUI, OUT)
QEMU = os.environ.get("QEMU", "qemu-system-aarch64")
with open(os.path.join(AQUI, "version.h"), encoding="utf-8") as _f:
    _h = _f.read()
VERSION = ".".join(re.search(r'#define HISPA_ARM_%s +(\d+)' % _c, _h).group(1) for _c in ("MAYOR", "MENOR", "PARCHE"))
SERIE = int(re.search(r'#define HISPA_ARM_SERIE +(\d+)', _h).group(1))
# los núcleos «de después» (Makefile, qemu/sig1 y qemu/sig2): la serie y el
# parche de version.h más 1 y más 2
_V = tuple(int(re.search(r'#define HISPA_ARM_%s +(\d+)' % _c, _h).group(1)) for _c in ("MAYOR", "MENOR", "PARCHE"))
SERIE1, SERIE2 = SERIE + 1, SERIE + 2
V1T, V2T = (_V[0], _V[1], _V[2] + 1), (_V[0], _V[1], _V[2] + 2)
VER1, VER2 = "%d.%d.%d" % V1T, "%d.%d.%d" % V2T
ETAPA = re.search(r'#define HISPA_ARM_ETAPA +"(.*)"', _h).group(1)
SALUDO = "Hispa-ARM %s «de pruebas» (%s)" % (VERSION, ETAPA)
BIEN = 0
MAL = 0


def bien(q):
    global BIEN
    BIEN += 1
    print("  bien: " + q, flush=True)


def mal(q):
    global MAL
    MAL += 1
    print("  MAL:  " + q, flush=True)


class Qemu:
    def __init__(self, imagen, nombre, extra=(), reinicia=False, tope=240):
        """reinicia: sin -no-reboot (un reinicio vuelve a arrancar la imagen: «la
        tarjeta») y con este guion haciendo de vigilante (las marcas #VIG)"""
        self.nombre = nombre
        self.sock = os.path.join(OUT, "qemu-mon-%s.%d" % (nombre, os.getpid()))
        try:
            os.unlink(self.sock)
        except FileNotFoundError:
            pass
        self.pl011 = os.path.join(OUT, "serie-pl011-%s.txt" % nombre)
        orden = ["timeout", "-k", "5", str(tope), QEMU, "-M", "raspi3b",
                 "-kernel", imagen, "-display", "none",
                 "-serial", "file:" + self.pl011, "-serial", "stdio",
                 "-monitor", "unix:%s,server,nowait" % self.sock] + \
                ([] if reinicia else ["-no-reboot"]) + list(extra)
        self.vig = []			# (cuándo, «arma»/«refresca»/«para»/«REINICIO»)
        self.vig_armado = False
        self.vig_reinicios = 0
        self.vig_fin = False
        self.err = open(os.path.join(OUT, "qemu-%s.err" % nombre), "wb")
        self.p = subprocess.Popen(orden, stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=self.err,
                                  start_new_session=True)	# setsid
        self.salida = bytearray()
        self.cerrojo = threading.Lock()
        self.hilo = threading.Thread(target=self._lee, daemon=True)
        self.hilo.start()
        for _ in range(50):
            if os.path.exists(self.sock):
                break
            time.sleep(0.1)
        self.hilo_vig = None
        if reinicia:
            self.hilo_vig = threading.Thread(target=self._vigila, daemon=True)
            self.hilo_vig.start()

    VIG_PLAZO = 16.0		# el de PM_WDOG al máximo (0xFFFFF tics de 1/65536 s)

    def _vigila(self):
        """el vigilante de la placa, hecho aquí: lee las marcas «#VIG …» de la
        PL011 y, si está armado y pasan 16 s sin que lo refresquen, reinicia"""
        pos, resto, ultima = 0, b"", time.time()
        while not self.vig_fin and self.p.poll() is None:
            try:
                with open(self.pl011, "rb") as f:
                    f.seek(pos)
                    d = f.read()
            except OSError:
                d = b""
            pos += len(d)
            resto += d
            while b"\n" in resto:
                linea, resto = resto.split(b"\n", 1)
                if linea.startswith(b"#VIG "):
                    que = linea[5:].decode("ascii", "replace").strip()
                    self.vig.append((time.time(), que))
                    ultima = time.time()
                    self.vig_armado = que in ("arma", "refresca")
            if self.vig_armado and time.time() - ultima >= self.VIG_PLAZO:
                self.vig.append((time.time(), "REINICIO"))
                self.vig_armado = False
                self.vig_reinicios += 1
                self.monitor("system_reset")
            time.sleep(0.05)

    def vig_cuenta(self, que, desde=0.0):
        return sum(1 for t, q in self.vig if q == que and t >= desde)

    def _lee(self):
        while True:
            b = self.p.stdout.read1(4096)
            if not b:
                break
            with self.cerrojo:
                self.salida += b

    def texto(self, desde=0):
        """lo salido (desde el octeto «desde»), como texto"""
        with self.cerrojo:
            return self.salida[desde:].decode("utf-8", "replace")

    def espera(self, que, desde=0, tope=15.0):
        """espera a que salga «que» (texto) después del octeto «desde»"""
        fin = time.time() + tope
        q = que.encode()
        while time.time() < fin:
            with self.cerrojo:
                if self.salida.find(q, desde) >= 0:
                    return True
            if self.p.poll() is not None:
                break
            time.sleep(0.05)
        with self.cerrojo:
            return self.salida.find(q, desde) >= 0

    def largo(self):
        with self.cerrojo:
            return len(self.salida)

    def teclea(self, s, pausa=0.02):
        """como una persona: octeto a octeto (lo que manda PuTTY, en UTF-8)"""
        for b in (s if isinstance(s, bytes) else s.encode("utf-8")):
            self.p.stdin.write(bytes([b]))
            self.p.stdin.flush()
            time.sleep(pausa)

    def orden(self, s, espera, tope=10.0):
        """teclea una orden con Intro y espera el indicador siguiente"""
        desde = self.largo()
        self.teclea(s + (b"\r" if isinstance(s, bytes) else "\r"))
        ok = self.espera(espera, desde, tope)
        self.espera("Hispa-ARM> ", desde + 1, 5.0)
        with self.cerrojo:
            r = self.salida[desde:].decode("utf-8", "replace")
        return ok, r

    def monitor(self, orden):
        try:
            s = socket.socket(socket.AF_UNIX)
            s.connect(self.sock)
            s.settimeout(2)
            time.sleep(0.2)
            try:
                s.recv(4096)
            except Exception:
                pass
            s.sendall((orden + "\n").encode())
            time.sleep(0.8)
            try:
                s.recv(4096)
            except Exception:
                pass
            s.close()
        except OSError:
            pass

    def captura(self, nombre):
        ruta = os.path.join(OUT, nombre)
        try:
            os.unlink(ruta)
        except FileNotFoundError:
            pass
        self.monitor("screendump %s -f png" % ruta)
        for _ in range(30):
            if os.path.exists(ruta) and os.path.getsize(ruta) > 0:
                break
            time.sleep(0.1)
        return ruta

    def para(self):
        self.vig_fin = True
        if self.p.poll() is None:
            self.monitor("quit")
            try:
                self.p.wait(3)
            except subprocess.TimeoutExpired:
                pass
        try:
            os.killpg(self.p.pid, signal.SIGKILL)	# kill -- -PGID
        except ProcessLookupError:
            pass
        try:
            self.p.wait(5)
        except subprocess.TimeoutExpired:
            pass
        self.hilo.join(2)
        self.err.close()
        with open(os.path.join(OUT, "serie-%s.txt" % self.nombre), "wb") as f:
            f.write(bytes(self.salida))
        try:
            os.unlink(self.sock)
        except FileNotFoundError:
            pass


def png(ruta):
    """lee un PNG de 8 bits RGB/RGBA (lo que saca screendump): ancho, alto, filas"""
    with open(ruta, "rb") as f:
        d = f.read()
    if d[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    i, idat, w, h, tipo = 8, b"", 0, 0, 2
    while i < len(d):
        n = int.from_bytes(d[i:i + 4], "big")
        t = d[i + 4:i + 8]
        c = d[i + 8:i + 8 + n]
        if t == b"IHDR":
            w, h = int.from_bytes(c[0:4], "big"), int.from_bytes(c[4:8], "big")
            tipo = c[9]
        elif t == b"IDAT":
            idat += c
        i += 12 + n
    bpp = 4 if tipo == 6 else 3
    raw = zlib.decompress(idat)
    filas, prev, k = [], bytearray(w * bpp), 0
    for _ in range(h):
        ft = raw[k]
        fila = bytearray(raw[k + 1:k + 1 + w * bpp])
        k += 1 + w * bpp
        for x in range(len(fila)):
            a = fila[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if ft == 1:
                fila[x] = (fila[x] + a) & 255
            elif ft == 2:
                fila[x] = (fila[x] + b) & 255
            elif ft == 3:
                fila[x] = (fila[x] + (a + b) // 2) & 255
            elif ft == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                fila[x] = (fila[x] + pr) & 255
        filas.append(bytes(fila))
        prev = fila
    return w, h, filas


def hay(r, que, nombre):
    if que in r:
        bien(nombre)
    else:
        mal("%s (falta «%s»)" % (nombre, que))

# ---------------------------------------------------------------------------
# La red (0.0.3): QEMU no emula el LAN9514; emula el DWC2, su concentrador y
# «usb-net» (CDC-ECM), que es lo que se prueba aquí con la misma pila.
# ---------------------------------------------------------------------------
CLAVE = "Prueba-2026"
PUERTO = 12323 + os.getpid() % 1000


def conecta(tope=5.0):
    s = socket.create_connection(("127.0.0.1", PUERTO), timeout=tope)
    s.settimeout(tope)
    return s


def lee_hasta(s, que, tope=8.0):
    fin, b = time.time() + tope, b""
    q = que.encode() if isinstance(que, str) else que
    while time.time() < fin and q not in b:
        try:
            d = s.recv(4096)
        except socket.timeout:
            continue
        except OSError:
            break
        if not d:
            break
        b += d
    return b


def cerrada(s, tope=6.0):
    """1 si la otra punta cierra (recv da b"") antes del tope"""
    fin = time.time() + tope
    while time.time() < fin:
        try:
            d = s.recv(4096)
        except socket.timeout:
            continue
        except OSError:
            return True
        if not d:
            return True
    return False


def red_slirp(k8):
    print("== 5. La red en QEMU: USB, concentrador, CDC-ECM, DHCP, ping, teclado y consola remota ==", flush=True)
    extra = ["-netdev", "user,id=n,hostfwd=tcp:127.0.0.1:%d-:2323" % PUERTO,
             "-device", "usb-net,netdev=n", "-device", "usb-kbd",
             "-append", "hispa.clave=%s hispa.inactividad=15" % CLAVE]
    q = Qemu(k8, "red", extra)
    try:
        q.espera("Hispa-ARM> ", 0, 25)
        if q.espera("por DHCP", 0, 20):
            bien("DHCP: dirección por DHCP")
        else:
            mal("DHCP: no llega la dirección")
        r = q.texto()
        hay(r, "cmdline.txt: el buzón (GET_COMMAND_LINE).", "cmdline.txt por el buzón (GET_COMMAND_LINE)")
        hay(r, "USB: 5 modo anfitrión: sí", "USB: el DWC2 en modo anfitrión")
        hay(r, "USB: 2 núcleo: GSNPSID 4f54", "diario del USB: la identificación del núcleo")
        if re.search(r"USB: 1 buzón \(encender y esperar\): 2 palabras, estado 0x1, \d+ ms: encendido", r):
            bien("diario del USB: el encendido por el buzón")
        else:
            mal("diario del USB: el encendido por el buzón")
        hay(r, "USB: 1c según el firmware: estado", "diario del USB: lo que dice el firmware (GET_POWER_STATE, GET_TIMING)")
        hay(r, "habilitado, velocidad", "diario del USB: el puerto raíz, habilitado")
        hay(r, "USB: en marcha con el intento A", "USB: en marcha a la primera (intento A)")
        hay(r, "USB: red CDC-ECM en el aparato", "USB: la configuración CDC-ECM elegida (la 2 de usb-net)")
        hay(r, "es un concentrador de", "USB: el concentrador (el de QEMU, como el del LAN9514)")
        hay(r, "0525:a4a2", "USB: enumera usb-net detrás del concentrador")
        hay(r, "Red: CDC-ECM (Ethernet por USB), MAC ··:··:··:··:", "red CDC-ECM, con la MAC tapada")
        hay(r, "Teclado USB:", "USB: el teclado (usb-kbd)")
        hay(r, "Red: dirección 10.0.2.15 por DHCP (puerta 10.0.2.2", "DHCP: 10.0.2.15 con la puerta 10.0.2.2")
        hay(r, "Consola remota: abierta en el puerto 2323", "la consola remota se abre con la clave")
        if CLAVE in r:
            mal("¡la clave sale por la serie!")
        else:
            bien("la clave no sale por la serie")

        ok, r = q.orden("red", "Consola remota:")
        hay(r, "Dirección:    10.0.2.15, máscara 255.255.255.0 (DHCP)", "orden red: dirección y máscara")
        hay(r, "Puerta:       10.0.2.2", "orden red: la puerta")
        hay(r, "Enlace:       con cable", "orden red: el enlace")
        hay(r, "nadie conectado", "orden red: la consola remota, sin nadie")
        ok, r = q.orden("red completa", "Consola remota:")
        if re.search(r"MAC:          [0-9A-F]{2}(:[0-9A-F]{2}){5}", r):
            bien("«red completa» enseña la MAC entera")
        else:
            mal("«red completa» no enseña la MAC")
        ok, r = q.orden("ping 10.0.2.2", "recibidos", tope=15)
        if re.search(r"4 enviados, [1-4] recibidos", r):
            bien("ping a la puerta de enlace (ICMP eco ida y vuelta)")
        else:
            mal("ping: «%s»" % r.strip()[-80:])
        ok, r = q.orden("usb", "errores de línea", tope=5)
        time.sleep(0.5)
        r = q.texto(q.largo() - 2000) if q.largo() > 2000 else q.texto()
        hay(r, "red CDC-ECM", "orden usb: la red")
        hay(r, "El diario de la puesta en marcha:", "orden usb: el diario")
        hay(r, "Registros ahora: GSNPSID", "orden usb: los registros")
        hay(r, "teclado (distribución española)", "orden usb: el teclado")
        hay(r, "concentrador", "orden usb: el concentrador")

        print("  -- el teclado USB con la distribución española --", flush=True)
        desde = q.largo()
        for k in ("e", "c", "o", "spc", "semicolon", "apostrophe", "a", "spc", "alt_r-2",
                  "spc", "alt_r-grave_accent", "spc", "shift-equal", "spc", "shift-apostrophe", "u",
                  "spc", "alt_r-e", "ret"):
            q.monitor("sendkey " + k)
        q.espera("octetos", desde, 10)
        r = q.texto(desde)
        for cp, l in (("00F1", "ñ (la tecla de la ñ)"), ("00E1", "á (tecla muerta ´ y a)"),
                      ("0040", "@ (AltGr+2)"), ("005C", "\\ (AltGr+º)"), ("00BF", "¿ (Mayús+¡)"),
                      ("00FC", "ü (Mayús+´ y u)"), ("20AC", "€ (AltGr+E)")):
            hay(r, "U+" + cp, "teclado USB: " + l)

        print("  -- la consola remota por TCP --", flush=True)
        s = conecta()
        b = lee_hasta(s, "Clave: ")
        if b"Clave: " in b and b"SIN CIFRAR" in b:
            bien("remota: pide la clave y avisa de que va sin cifrar")
        else:
            mal("remota: no pide la clave (%r)" % b[:80])
        if b.startswith(b"\xff\xfb\x01\xff\xfb\x03"):
            bien("H-5: al conectar, IAC WILL ECO y IAC WILL SGA (el telnet no repite la clave)")
        else:
            mal("H-5: no ofrece WILL ECO al conectar (%r)" % b[:12])
        s.sendall(b"\xff\xfd\x01\xff\xfd\x03")  # IAC DO ECO, IAC DO SGA: aceptados
        s.sendall(b"\xff\xfd\x18")          # IAC DO TERMINAL-TYPE: no
        s.sendall((CLAVE + "\r\n").encode())
        b = lee_hasta(s, "Hispa-ARM> ")
        if b"\xff\xfc\x18" in b:
            bien("remota: a IAC DO TERMINAL-TYPE contesta IAC WONT")
        else:
            mal("remota: no rechaza la negociación de telnet")
        if b"\xff\xfc\x01" in b or b"\xff\xfc\x03" in b:
            mal("H-5: a DO ECO / DO SGA contesta WONT (debía aceptarlos)")
        else:
            bien("H-5: DO ECO y DO SGA aceptados (sin WONT)")
        if CLAVE.encode() in b:
            mal("H-5: ¡la clave vuelve repetida!")
        else:
            bien("H-5: la clave no se repite")
        hay(b.decode("utf-8", "replace"), "Bienvenido", "remota: con la clave buena, dentro")
        s.sendall(b"placa\r\n")
        b = lee_hasta(s, "Serie:").decode("utf-8", "replace")
        hay(b, "Placa:        Raspberry Pi 3 Model B", "remota: la orden «placa»")
        lee_hasta(s, "Hispa-ARM> ", 2)
        s.sendall("eco ñ€¿\r\n".encode())
        b = lee_hasta(s, "octetos").decode("utf-8", "replace")
        hay(b, "U+00F1 U+20AC U+00BF", "remota: UTF-8 por la red (ñ € ¿)")
        lee_hasta(s, "Hispa-ARM> ", 2)
        s.sendall(b"red\r\n")
        b = lee_hasta(s, "Consola remota:").decode("utf-8", "replace") + \
            lee_hasta(s, "Hispa-ARM> ", 2).decode("utf-8", "replace")
        hay(b, "conectado desde 10.0.2.2", "remota: «red» dice quién está conectado")
        s2 = conecta()
        b = lee_hasta(s2, "más tarde")
        hay(b.decode("utf-8", "replace"), "Ya hay una sesión abierta (desde 10.0.2.2)", "remota: una sola sesión a la vez")
        if cerrada(s2):
            bien("remota: a la segunda se le cierra")
        else:
            mal("remota: la segunda sigue abierta")
        s2.close()
        time.sleep(0.5)
        hay(q.texto(), "Remota (10.0.2.2)> placa", "lo que se manda por la red se apunta en la serie")
        s.sendall(b"salir\r\n")
        b = lee_hasta(s, "Hasta luego")
        if b"Hasta luego" in b and cerrada(s):
            bien("remota: «salir» cierra la sesión")
        else:
            mal("remota: «salir» no cierra")
        s.close()

        time.sleep(1)
        print("  -- el cliente hispa_remoto.py --", flush=True)
        env = dict(os.environ, HISPA_CLAVE=CLAVE)
        cli = os.path.join(AQUI, "herramientas", "hispa_remoto.py")
        try:
            p = subprocess.run([sys.executable, "-I", cli, "127.0.0.1:%d" % PUERTO, "--orden", "placa",
                                "--orden", "eco olé"], env=env, capture_output=True, timeout=40)
            o = p.stdout.decode("utf-8", "replace")
            if p.returncode == 0 and "Raspberry Pi 3 Model B" in o and "U+00E9" in o:
                bien("hispa_remoto.py --orden: placa y eco, en lote")
            else:
                mal("hispa_remoto.py: código %d, «%s» «%s»" % (p.returncode, o[:200], p.stderr[:200]))
        except subprocess.TimeoutExpired:
            mal("hispa_remoto.py no acaba")

        mensajes_slirp(q, cli, env)
        rafaga_slirp(q)

        print("  -- claves malas y el freno --", flush=True)
        time.sleep(2)
        s = conecta()
        lee_hasta(s, "Clave: ")
        s.sendall(b"otra-mala-1\r\n")
        b = lee_hasta(s, "Clave: ")
        hay(b.decode("utf-8", "replace"), "Clave incorrecta.", "remota: clave mala, la vuelve a pedir")
        s.sendall(b"otra-mala-2\r\n")
        b = lee_hasta(s, "Clave: ")
        hay(b.decode("utf-8", "replace"), "Clave incorrecta.", "remota: la segunda mala, también")
        s.sendall(b"otra-mala-3\r\n")
        b = lee_hasta(s, "espere")
        hay(b.decode("utf-8", "replace"), "Demasiadas: espere 5 s", "remota: a la tercera mala, frena 5 s")
        if cerrada(s):
            bien("remota: y cierra")
        else:
            mal("remota: no cierra tras frenar")
        s.close()
        s = conecta()
        b = lee_hasta(s, "\n", 4)
        hay(b.decode("utf-8", "replace"), "Demasiadas claves malas: espere", "remota: durante el freno no deja ni probar")
        s.close()
        time.sleep(6)
        s = conecta()
        lee_hasta(s, "Clave: ")
        s.sendall(b"otra-mala-4\r\n")
        b = lee_hasta(s, "espere")
        hay(b.decode("utf-8", "replace"), "espere 10 s", "remota: la espera crece (10 s)")
        s.close()
        time.sleep(11)
        s = conecta()
        lee_hasta(s, "Clave: ")
        s.sendall((CLAVE + "\r\n").encode())
        b = lee_hasta(s, "Hispa-ARM> ")
        hay(b.decode("utf-8", "replace"), "Bienvenido", "remota: pasado el freno, la buena entra")
        print("  -- 15 s sin teclear (hispa.inactividad=15) --", flush=True)
        b = lee_hasta(s, "sin teclear", 25)
        hay(b.decode("utf-8", "replace"), "Se corta: 1 min sin teclear", "remota: se corta sin actividad")
        if cerrada(s):
            bien("remota: cerrada por inactividad")
        else:
            mal("remota: sigue abierta tras la inactividad")
        s.close()
        time.sleep(1)
        try:
            p = subprocess.run([sys.executable, "-I", cli, "127.0.0.1:%d" % PUERTO, "--orden", "placa"],
                               env=dict(os.environ, HISPA_CLAVE="mala-mala-mala"), capture_output=True, timeout=40)
            if p.returncode == 2 and b"Clave incorrecta" in p.stderr:
                bien("hispa_remoto.py con la clave mala: lo dice y sale con 2")
            else:
                mal("hispa_remoto.py con la clave mala: código %d, %r" % (p.returncode, p.stderr[:120]))
        except subprocess.TimeoutExpired:
            mal("hispa_remoto.py (clave mala) no acaba")
        cap = q.captura("pantalla-red.png")
        if os.path.exists(cap) and os.path.getsize(cap) > 0:
            bien("captura de la pantalla con la línea «Red»")
        todo = q.texto()
        hay(todo, "Consola remota: cortada por inactividad.", "la serie dice que se cortó")
        if "EXCEPCI" in todo:
            mal("salió una EXCEPCIÓN")
        else:
            bien("sin excepciones en la red")
    finally:
        q.para()


TINTA = (200, 215, 235)     # la consola de la pantalla (principal.c)
FONDO = (6, 10, 18)


def luminancia(c):
    def lin(v):
        v /= 255
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    r, g, b = (lin(v) for v in c)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contraste(a, b):
    la, lb = sorted((luminancia(a), luminancia(b)), reverse=True)
    return (la + 0.05) / (lb + 0.05)


def cuenta_color(ruta, color, desde_fila):
    p = png(ruta)
    if not p:
        return -1
    w, h, filas = p
    bpp = len(filas[0]) // w
    n = 0
    for y in range(desde_fila * h // 1000, h):
        f = filas[y]
        for x in range(0, w * bpp, bpp):
            if tuple(f[x:x + 3]) == color:
                n += 1
    return n


def lee_indicador(s, tope=6.0):
    return lee_hasta(s, "Hispa-ARM> ", tope).decode("utf-8", "replace")


def mensajes_slirp(q, cli, env):
    """0.0.6: hablar en los dos sentidos (la sesión se corta a los 15 s sin teclear)"""
    print("  -- mensajes entre la pantalla y la remota, y el diario (0.0.6) --", flush=True)
    ok, r = q.orden("eco " + CLAVE, "octetos")          # alguien teclea la clave en la pantalla
    ok, r = q.orden("mensaje Hola, ¿me lees? ñ €", "Guardado")
    hay(r, "no hay nadie en la consola remota", "mensaje de la pantalla sin nadie: guardado")
    s = conecta()
    lee_hasta(s, "Clave: ")
    s.sendall((CLAVE + "\r\n").encode())
    b = lee_indicador(s)
    hay(b, "Hay 1 mensaje de la pantalla sin leer: escriba «mensajes».", "al entrar: los mensajes sin leer")
    s.sendall(b"mensajes\r\n")
    b = lee_hasta(s, "lees? ñ €").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "pantalla             Hola, ¿me lees? ñ €", "remota: «mensajes» trae el de la pantalla")

    time.sleep(0.5)
    cap_a = q.captura("pantalla-antes-mensaje.png")
    desde = q.largo()
    # con un control C1 (U+0085) en medio, que no debe llegar a la pantalla
    s.sendall("mensaje ¿Me ves, Pi? Soy\u0085 yo: ñ €\r\n".encode())
    b = lee_hasta(s, "guardado").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "Mensaje puesto en la pantalla de la Pi", "remota: «mensaje» dice que ha salido en la pantalla")
    q.espera("para contestar", desde, 5)
    r = q.texto(desde)
    hay(r, "MENSAJE DE CLAUDE (10.0.2.2)", "pantalla: el recuadro «MENSAJE DE CLAUDE (IP)»")
    hay(r, "¿Me ves, Pi? Soy yo: ñ €", "pantalla: el texto del mensaje, sin el control C1")
    hay(r, "\x1b[7m+- MENSAJE DE CLAUDE", "pantalla: en vídeo inverso y con marco (no solo color)")
    if "\u0085" in r:
        mal("el control C1 llega a la pantalla")
    else:
        bien("los controles del mensaje no llegan a la pantalla")
    if "Remota (10.0.2.2)> mensaje" in r:
        mal("el mensaje sale dos veces (también como orden remota)")
    else:
        bien("el mensaje sale solo en su recuadro")
    time.sleep(1)
    cap_d = q.captura("pantalla-mensaje.png")
    na = cuenta_color(cap_a, TINTA, 600)
    nd = cuenta_color(cap_d, TINTA, 600)
    if na >= 0 and nd - na > 20000:
        bien("pantalla: el recuadro se pinta en vídeo inverso (%d puntos de tinta de fondo más)" % (nd - na))
    else:
        mal("pantalla: no se ve el vídeo inverso (%d → %d puntos)" % (na, nd))
    k = contraste(TINTA, FONDO)
    if k >= 7:
        bien("contraste del recuadro %.1f:1 (WCAG AAA, por luminancia: vale con daltonismo)" % k)
    else:
        mal("contraste del recuadro %.1f:1" % k)

    desde = q.largo()
    ok, r = q.orden("mensaje Sí, te veo: ¡olé! ñ €", "Mensaje enviado")
    hay(r, "Mensaje enviado a Claude (10.0.2.2)", "pantalla: «mensaje» llega a la remota")
    b = lee_hasta(s, "para contestar").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "MENSAJE DE LA PANTALLA", "remota: el recuadro «MENSAJE DE LA PANTALLA» al momento")
    hay(b, "Sí, te veo: ¡olé! ñ €", "remota: el texto, en UTF-8")

    s.sendall(b"diario 60\r\n")
    b = lee_hasta(s, "Mensaje enviado a Claude").decode("utf-8", "replace") + lee_indicador(s, 3)
    hay(b, "Diario de la consola de la pantalla", "remota: «diario 60»")
    hay(b, "Hispa-ARM> mensaje Sí, te veo: ¡olé! ñ €", "diario: lo que se escribió en la pantalla")
    hay(b, "Mensaje de Claude (10.0.2.2): ¿Me ves, Pi? Soy yo: ñ €", "diario: el mensaje de la remota")
    hay(b, "Hispa-ARM> eco «clave»", "diario: la clave tecleada sale como «clave»")
    hay(b, "Consola remota: entra 10.0.2.2.", "diario: los avisos")
    if CLAVE in b:
        mal("¡la clave sale en el diario!")
    else:
        bien("la clave no sale en el diario")
    if "hispa.clave" in b or "inactividad=" in b:
        mal("¡la línea de arranque sale en el diario!")
    else:
        bien("la línea de arranque no sale en el diario")
    if re.search(r"hace \d\d:\d\d:\d\d  Hispa-ARM> ", b):
        bien("diario: cada línea con «hace HH:MM:SS»")
    else:
        mal("diario: sin la hora")
    s.sendall(b"diario 2\r\n")
    b = lee_hasta(s, "caben 200").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "(las 2 últimas de", "remota: «diario 2»")
    s.sendall(b"mensajes\r\n")
    b = lee_hasta(s, "olé! ñ €").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "red (10.0.2.2)", "«mensajes»: el de la red, con su dirección")
    s.sendall(b"salir\r\n")
    lee_hasta(s, "Hasta luego")
    cerrada(s)
    s.close()
    time.sleep(1)

    try:
        p = subprocess.run([sys.executable, "-I", cli, "127.0.0.1:%d" % PUERTO, "--mensaje", "desde el cliente, ¿ok? ñ",
                            "--mensajes"], env=env, capture_output=True, timeout=40)
        o = p.stdout.decode("utf-8", "replace")
        if p.returncode == 0 and "Sí, te veo" in o and "desde el cliente, ¿ok? ñ" in o:
            bien("hispa_remoto.py --mensaje y --mensajes")
        else:
            mal("hispa_remoto.py --mensajes: código %d, «%s» «%s»" % (p.returncode, o[-300:], p.stderr[:200]))
    except subprocess.TimeoutExpired:
        mal("hispa_remoto.py --mensajes no acaba")
    hay(q.texto(), "MENSAJE DE CLAUDE (10.0.2.2)", "el mensaje del cliente sale en la pantalla")
    try:
        p = subprocess.run([sys.executable, "-I", cli, "127.0.0.1:%d" % PUERTO, "--mensaje", "x" * 80],
                           env=env, capture_output=True, timeout=10)
        if p.returncode == 2 and b"de 1 a 58 letras" in p.stderr:
            bien("hispa_remoto.py: un mensaje demasiado largo no se manda")
        else:
            mal("hispa_remoto.py con un mensaje largo: %d %r" % (p.returncode, p.stderr[:120]))
    except subprocess.TimeoutExpired:
        mal("hispa_remoto.py (mensaje largo) no acaba")
    time.sleep(1)


def rafaga_slirp(q):
    """H-4: una ráfaga más grande que entrada[] no pierde nada"""
    print("  -- H-4: una ráfaga de 300 órdenes de golpe (2100 octetos) --", flush=True)
    s = conecta()
    lee_hasta(s, "Clave: ")
    s.sendall((CLAVE + "\r\n").encode())
    lee_hasta(s, "Hispa-ARM> ")
    s.sendall(b"eco a\r\n" * 300)
    marca = b"(1 letras, 1 octetos)"
    fin, b = time.time() + 40, b""
    while time.time() < fin and b.count(marca) < 300:
        try:
            d = s.recv(65536)
        except socket.timeout:
            continue
        except OSError:
            break
        if not d:
            break
        b += d
    n = b.count(marca)
    if n == 300:
        bien("H-4: las 300 órdenes de la ráfaga, todas contestadas (nada se pierde)")
    else:
        mal("H-4: de la ráfaga se contestan %d de 300" % n)
    s.sendall(b"salir\r\n")
    lee_hasta(s, "Hasta luego")
    s.close()
    time.sleep(1)


def red_atasco(k8):
    print("== 10. (H-1) Una remota que no lee: la ventana a cero ==", flush=True)
    extra = ["-netdev", "user,id=n,hostfwd=tcp:127.0.0.1:%d-:2323" % PUERTO,
             "-device", "usb-net,netdev=n", "-append", "hispa.clave=%s" % CLAVE]
    q = Qemu(k8, "atasco", extra)
    try:
        q.espera("Consola remota: abierta", 0, 25)
        q.espera("por DHCP", 0, 20)
        time.sleep(1)
        atasco_slirp(q)
        if "EXCEPCI" in q.texto():
            mal("salió una EXCEPCIÓN")
    finally:
        q.para()


def atasco_slirp(q):
    """H-1: quien no lee (ventana a cero) no congela la placa y se le corta"""
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
    s.settimeout(5)
    s.connect(("127.0.0.1", PUERTO))
    lee_hasta(s, "Clave: ")
    s.sendall((CLAVE + "\r\n").encode())
    lee_hasta(s, "Hispa-ARM> ")
    desde = q.largo()
    s.sendall(b"usb\r\n" * 150)        # cientos de KiB de respuesta, sin leer nada
    peor, ok_todas = 0.0, True
    fin = time.time() + 75
    while time.time() < fin and "sin poder mandarle nada" not in q.texto(desde):
        t0 = time.time()
        ok, r = q.orden("hora", "reloj con pila", tope=5)
        peor = max(peor, time.time() - t0)
        ok_todas = ok_todas and ok
        try:
            s.sendall(b"usb\r\n" * 40)     # más, hasta llenar lo que guarda QEMU por el camino
        except socket.timeout:
            pass
        except OSError:
            break
        time.sleep(2)
    if ok_todas and peor < 2.5:
        bien("con la remota atascada, la pantalla y la serie siguen contestando (peor: %.1f s)" % peor)
    else:
        mal("con la remota atascada, la placa no contesta bien (peor: %.1f s)" % peor)
    hay(q.texto(desde), "Consola remota: cortada (15 s sin poder mandarle nada).", "H-1: la sesión atascada se corta")
    s.close()
    time.sleep(1)
    s = conecta()
    lee_hasta(s, "Clave: ")
    s.sendall((CLAVE + "\r\n").encode())
    b = lee_hasta(s, "Hispa-ARM> ").decode("utf-8", "replace")
    hay(b, "Bienvenido", "H-1: después se puede entrar otra vez")
    s.sendall(b"salir\r\n")
    lee_hasta(s, "Hasta luego")
    s.close()
    time.sleep(1)


def red_sin_clave(k8):
    print("== 6. Sin clave en cmdline.txt (la imagen tal cual), con dirección fija ==", flush=True)
    extra = ["-netdev", "user,id=n,hostfwd=tcp:127.0.0.1:%d-:2323" % PUERTO,
             "-device", "usb-net,netdev=n",
             "-append", "hispa.ip=10.0.2.15/24 hispa.puerta=10.0.2.2 hispa.clave="]
    q = Qemu(k8, "sinclave", extra)
    try:
        q.espera("Hispa-ARM> ", 0, 25)
        r = q.texto()
        hay(r, "Red: dirección fija 10.0.2.15 (de cmdline.txt).", "dirección fija de cmdline.txt (sin DHCP)")
        hay(r, "Consola remota: CERRADA (no hay «hispa.clave=…»", "sin clave, la consola remota NO se abre")
        if "por DHCP" in r:
            mal("con hispa.ip hace DHCP igual")
        else:
            bien("con hispa.ip no hace DHCP")
        ok, r = q.orden("red", "Consola remota:")
        hay(r, "(fija, de cmdline.txt)", "orden red: dirección fija")
        hay(r + q.texto(q.largo() - 300), "cerrada: falta la clave", "orden red: dice por qué está cerrada")
        ok, r = q.orden("ping 10.0.2.2 2", "recibidos", tope=10)
        if re.search(r"2 enviados, [1-2] recibidos", r):
            bien("ping con la dirección fija")
        else:
            mal("ping con la dirección fija: «%s»" % r.strip()[-80:])
        try:
            s = conecta()
            b = lee_hasta(s, "Clave", 4)
            if b"Clave" in b:
                mal("sin clave, el puerto 2323 pide clave")
            else:
                bien("sin clave, el puerto 2323 no contesta (RST)")
            s.close()
        except OSError:
            bien("sin clave, el puerto 2323 no contesta")
    finally:
        q.para()
    print("== 7. Una clave que no vale (corta) ==", flush=True)
    # con el árbol de dispositivos de la Pi 3B si está (lo descarga «make
    # imagen»), como en la tarjeta: el firmware lo deja en memoria y en x0
    dtb = os.path.join(OUT, "firmware", "bcm2710-rpi-3-b.dtb")
    extra = ["-dtb", dtb] if os.path.exists(dtb) else []
    q = Qemu(k8, "clavecorta", ["-netdev", "user,id=n", "-device", "usb-net,netdev=n",
                                "-append", "hispa.clave=corta"] + extra)
    try:
        q.espera("Hispa-ARM> ", 0, 25)
        hay(q.texto(), "Consola remota: CERRADA (la clave de cmdline.txt no vale", "una clave de menos de 8 letras no abre")
        if extra:
            hay(q.texto(), "Red: CDC-ECM", "con el árbol de dispositivos (-dtb) arranca igual")
    finally:
        q.para()


def eth(dst, src, tipo, datos):
    return dst + src + struct.pack("!H", tipo) + datos


def suma(b):
    if len(b) % 2:
        b += b"\0"
    s = sum(struct.unpack("!%dH" % (len(b) // 2), b))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return (~s) & 0xFFFF


def ipv4(src, dst, proto, datos):
    h = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 20 + len(datos), 1, 0x4000, 64, proto, 0,
                    socket.inet_aton(src), socket.inet_aton(dst))
    h = h[:10] + struct.pack("!H", suma(h)) + h[12:]
    return h + datos


def tcp_syn(src, dst, sp, dp, seq):
    t = struct.pack("!HHIIBBHHH", sp, dp, seq, 0, 5 << 4, 0x02, 8192, 0, 0)
    ps = socket.inet_aton(src) + socket.inet_aton(dst) + struct.pack("!BBH", 0, 6, len(t))
    t = t[:16] + struct.pack("!H", suma(ps + t)) + t[18:]
    return ipv4(src, dst, 6, t)


def red_en_caliente(k8):
    print("== 9. El adaptador de red enchufado con la placa en marcha (y el diagnóstico en la pantalla) ==", flush=True)
    # un concentrador sin nada: sin red ni teclado, la pantalla enseña el
    # diagnóstico; luego se enchufa usb-net (CDC-ECM) en su puerto 2
    extra = ["-netdev", "user,id=n", "-device", "usb-hub,port=1",
             "-append", "hispa.clave=Pino-Verde-47"]
    q = Qemu(k8, "caliente", extra)
    try:
        q.espera("Hispa-ARM> ", 0, 25)
        r = q.texto()
        hay(r, "es un concentrador de 8 puertos; con algo: ninguno", "en caliente: el concentrador, vacío")
        hay(r, "Red: no hay tarjeta de red.", "en caliente: al arrancar no hay red")
        time.sleep(2.5)
        c1 = q.captura("pantalla-diagnostico.png")
        desde = q.largo()
        q.monitor("device_add usb-net,netdev=n,port=1.2")
        if q.espera("por DHCP", desde, 20):
            bien("en caliente: la red enchufada después coge dirección por DHCP")
        else:
            mal("en caliente: sin dirección tras enchufar la red")
        r = q.texto(desde)
        hay(r, "USB: red CDC-ECM en el aparato", "en caliente: el adaptador CDC-ECM, atendido")
        hay(r, "Consola remota: abierta en el puerto 2323", "en caliente: la consola remota se abre entonces")
        ok, r = q.orden("ping 10.0.2.2 2", "recibidos", tope=10)
        if re.search(r"2 enviados, [1-2] recibidos", r):
            bien("en caliente: ping por la red enchufada después")
        else:
            mal("en caliente: ping: «%s»" % r.strip()[-80:])
        time.sleep(1.5)
        c2 = q.captura("pantalla-diagnostico-despues.png")
        a, b = png(c1), png(c2)
        if a and b and sum(1 for y in range(a[1] // 4, a[1] // 2) if a[2][y] != b[2][y]) > 40:
            bien("en caliente: la pantalla pasa del diagnóstico a los datos de siempre")
        else:
            mal("en caliente: la pantalla no cambia al llegar la red")
        if "EXCEPCIÓN" in q.texto():
            mal("en caliente: hay una excepción")
        else:
            bien("en caliente: sin excepciones")
    finally:
        q.para()


def red_lan_de_pega(k8):
    print("== 8. Una red local «de pega» (tramas crudas por -netdev dgram) ==", flush=True)
    yo = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    yo.bind(("127.0.0.1", 0))
    mi_p = yo.getsockname()[1]
    qp = 20000 + os.getpid() % 20000
    extra = ["-netdev", "dgram,id=n,local.type=inet,local.host=127.0.0.1,local.port=%d,"
             "remote.type=inet,remote.host=127.0.0.1,remote.port=%d" % (qp, mi_p),
             "-device", "usb-net,netdev=n",
             "-append", "hispa.ip=192.168.1.30/24 hispa.puerta=192.168.1.1 hispa.clave=%s" % CLAVE]
    q = Qemu(k8, "lan", extra)
    yo.settimeout(0.3)
    mi_mac = bytes.fromhex("021122334455")
    pc = "192.168.1.40"
    tramas = []

    def recoge(segundos, cond):
        fin = time.time() + segundos
        while time.time() < fin:
            try:
                d, _ = yo.recvfrom(4096)
            except socket.timeout:
                continue
            tramas.append(d)
            if cond(d):
                return d
        return None

    def manda(t):
        yo.sendto(t, ("127.0.0.1", qp))

    try:
        q.espera("Hispa-ARM> ", 0, 25)
        g = recoge(5, lambda d: d[12:14] == b"\x08\x06" and d[20:22] == b"\x00\x01" and d[38:42] == socket.inet_aton("192.168.1.30"))
        if g:
            bien("ARP «gratuito» al ponerse la dirección fija")
        else:
            mal("no sale el ARP gratuito")
        su_mac = g[6:12] if g else b"\xff" * 6
        # ARP: ¿quién tiene la .30?
        arp = struct.pack("!HHBBH6s4s6s4s", 1, 0x0800, 6, 4, 1, mi_mac, socket.inet_aton(pc),
                          b"\0" * 6, socket.inet_aton("192.168.1.30"))
        manda(eth(b"\xff" * 6, mi_mac, 0x0806, arp))
        r = recoge(3, lambda d: d[12:14] == b"\x08\x06" and d[20:22] == b"\x00\x02")
        if r and r[22:28] == su_mac and r[0:6] == mi_mac:
            bien("contesta al ARP con su MAC")
        else:
            mal("no contesta al ARP")
        # ping desde la red local
        icmp = struct.pack("!BBHHH", 8, 0, 0, 0x1234, 1) + b"hispa-arm-prueba"
        icmp = icmp[:2] + struct.pack("!H", suma(icmp)) + icmp[4:]
        manda(eth(su_mac, mi_mac, 0x0800, ipv4(pc, "192.168.1.30", 1, icmp)))
        r = recoge(3, lambda d: d[12:14] == b"\x08\x00" and d[23] == 1 and d[34] == 0)
        if r and r[42:58] == b"hispa-arm-prueba":
            bien("contesta al ping que llega (ICMP eco)")
        else:
            mal("no contesta al ping")

        def syn(src, dp, sp):
            manda(eth(su_mac, mi_mac, 0x0800, tcp_syn(src, "192.168.1.30", sp, dp, 1000)))
            return recoge(3, lambda d: d[12:14] == b"\x08\x00" and d[23] == 6 and
                          struct.unpack("!H", d[36:38])[0] == sp)
        r = syn(pc, 2323, 40001)
        if r and r[47] & 0x12 == 0x12:
            bien("SYN desde la red local (192.168.1.40) al 2323: SYN+ACK")
        else:
            mal("desde la red local no contesta SYN+ACK")
        # el router se presenta (así se sabe su MAC: lo de fuera va por él)
        arp = struct.pack("!HHBBH6s4s6s4s", 1, 0x0800, 6, 4, 1, bytes.fromhex("02aabbccddee"),
                          socket.inet_aton("192.168.1.1"), b"\0" * 6, socket.inet_aton("192.168.1.30"))
        manda(eth(b"\xff" * 6, bytes.fromhex("02aabbccddee"), 0x0806, arp))
        recoge(1, lambda d: False)
        r = syn("8.8.8.8", 2323, 40002)
        if r and r[47] & 0x04:
            bien("SYN desde fuera (8.8.8.8): RST")
        else:
            mal("desde fuera no da RST")
        r = syn("100.64.0.1", 2323, 40003)
        if r and r[47] & 0x04:
            bien("SYN desde 100.64.0.1 (no es de la red local): RST")
        else:
            mal("desde 100.64.x no da RST")
        r = syn(pc, 23, 40004)
        if r and r[47] & 0x04:
            bien("SYN a otro puerto (23): RST")
        else:
            mal("a otro puerto no da RST")
        time.sleep(0.5)
        hay(q.texto(), "Consola remota: rechazada 8.8.8.8 (no es de la red local).", "la serie apunta lo rechazado")
        # H-3: las conexiones a medias (SYN sin el ACK final) duran 10 s
        r1, r2, r3 = syn(pc, 2323, 40005), syn(pc, 2323, 40006), syn(pc, 2323, 40007)
        r = syn(pc, 2323, 40009)
        if r1 and r2 and r3 and r and r[47] & 0x04:
            bien("H-3: con las %d conexiones a medias, la siguiente: RST" % 3)
        else:
            mal("H-3: no se llenan las conexiones a medias")
        recoge(11, lambda d: False)
        r = syn(pc, 2323, 40008)
        if r and r[47] & 0x12 == 0x12:
            bien("H-3: a los 10 s se sueltan y se puede entrar (SYN+ACK)")
        else:
            mal("H-3: las conexiones a medias no se sueltan")
    finally:
        q.para()
        yo.close()


# ---------------------------------------------------------------------------
# 11 a 16. (0.0.7) La carga por red firmada (la 16: la auditoría del código, A-1 a A-3)
# ---------------------------------------------------------------------------
CLI = os.path.join(AQUI, "herramientas", "hispa_remoto.py")


def cliente(args, tope=260):
    """hispa_remoto.py contra el QEMU en marcha: (código, salida, errores)"""
    env = dict(os.environ, HISPA_CLAVE=CLAVE)
    try:
        p = subprocess.run([sys.executable, "-I", CLI, "127.0.0.1:%d" % PUERTO] + args,
                           capture_output=True, text=True, env=env, timeout=tope)
    except subprocess.TimeoutExpired:
        return -1, "", "no acaba en %d s" % tope
    return p.returncode, p.stdout, p.stderr


def sesion(tope=10.0):
    """entra en la consola remota con la clave; el zócalo, o None"""
    fin = time.time() + tope
    while time.time() < fin:
        try:
            s = conecta(5.0)
        except OSError:
            time.sleep(0.5)
            continue
        b = lee_hasta(s, "Clave: ", 5)
        if b"Clave: " in b:
            s.sendall((CLAVE + "\r\n").encode())
            if b"Hispa-ARM> " in lee_hasta(s, "Hispa-ARM> ", 6):
                return s
        s.close()
        time.sleep(0.5)
    return None


def ordena(s, o, tope=8.0):
    s.sendall((o + "\r").encode())
    return lee_hasta(s, "\nHispa-ARM> ", tope).decode("utf-8", "replace")


def lee_fin(s, marcas, tope):
    """lee hasta que salga alguna marca y, después, lo que llegue en 1,5 s más
    (o hasta que cierren); devuelve (texto, cerrada)"""
    fin, b, visto, cerro = time.time() + tope, b"", None, False
    s.settimeout(0.3)
    while time.time() < fin:
        try:
            d = s.recv(4096)
        except socket.timeout:
            d = None
        except OSError:
            cerro = True
            break
        if d == b"":
            cerro = True
            break
        if d:
            b += d
        if visto is None and any(m.encode() in b for m in marcas):
            visto = time.time()
        if visto is not None and time.time() - visto > 1.5:
            break
    s.settimeout(5.0)
    return b.decode("utf-8", "replace"), cerro


def manda_paquete(datos, tope=45.0, corta_en=None, espera_tras=None):
    """una sesión nueva, «actualiza recibe» y los octetos crudos. Devuelve (lo
    que contesta la placa, si ha cerrado la sesión, el zócalo o None)"""
    s = sesion()
    if not s:
        return "(no se puede entrar)", True, None
    s.sendall(b"actualiza recibe\r")
    b = lee_hasta(s, "LISTO 256+1048576 trozos 1024", 30)
    if b"LISTO" not in b:
        return b.decode("utf-8", "replace"), False, s
    lee_hasta(s, "Hispa-ARM> ", 5)
    s.settimeout(30.0)
    try:
        if corta_en is not None:
            s.sendall(datos[:corta_en])
            time.sleep(1.0)
            s.close()
            return "", True, None
        s.sendall(datos)
    except OSError:
        pass
    r, cerro = lee_fin(s, ("FIRMA BUENA", "RECHAZADO"), espera_tras or tope)
    if cerro:
        s.close()
        return r, True, None
    return r, False, s


def sale(s):
    if s:
        try:
            s.sendall(b"salir\r")
            lee_hasta(s, "Hasta luego", 2)
        except OSError:
            pass
        s.close()


def imagen_rara(serie=SERIE1, parche=V1T[2], tam=70000):
    """S-7: una «imagen» con su sello y, por lo demás, llena de 0xFF, de «\\r\\n»,
    de negociaciones de telnet y de Ctrl+C/Ctrl+D: tiene que llegar octeto a octeto"""
    cuerpo = (b"\xff" * 4096 + b"\r\n" * 2048 + b"\xff\xfb\x01\xff\xfd\x03\xff\xff\xff\xf4\x03\x04\x00\x1b[2J" * 512 +
              b"salir\r\nreinicia\r\n" * 64)
    im = bytearray((cuerpo * (tam // len(cuerpo) + 1))[:tam])
    im[0x40:0x80] = (PAQ.SELLO_MAGIA + struct.pack("<HIQHHHHII", 1, PAQ.PLACA_RPI3, serie, 0, 0, parche, 1,
                                                    tam + 65536, tam) + bytes(24))
    im[-16:] = PAQ.FIN_IMAGEN
    return bytes(im)


def paquetes():
    """los paquetes de las pruebas, firmados aquí con las claves DE PRUEBAS"""
    d = os.path.join(OUT, "paquetes")
    os.makedirs(d, exist_ok=True)
    sem = PAQ.lee_privada_de_pruebas(os.path.join(AQUI, "pruebas", "clave_pruebas_principal.privada"))
    sem_r = PAQ.lee_privada_de_pruebas(os.path.join(AQUI, "pruebas", "clave_pruebas_reserva.privada"))
    im = {}
    for n, ruta in (("actual", "kernel8.img"), ("sig1", "sig1/kernel8.img"), ("sig2", "sig2/kernel8.img"),
                    ("cuelgue", "cuelgue/kernel8.img"), ("sincmd", "sincmd/kernel8.img")):
        with open(os.path.join(OUT, ruta), "rb") as f:
            im[n] = f.read()
    r = {"im": im, "sem": sem, "sem_r": sem_r, "dir": d}
    for n in ("sig1", "sig2", "cuelgue", "sincmd"):
        r[n] = os.path.join(d, n + ".nucleo")
        with open(r[n], "wb") as f:
            f.write(PAQ.empaqueta(im[n], sem, "%s de QEMU" % n))
    return r


EXTRA_RED = ["-netdev", "user,id=n,hostfwd=tcp:127.0.0.1:%d-:2323" % PUERTO, "-device", "usb-net,netdev=n"]


def arranca_red(q, nombre, tope=40):
    ok = q.espera("Hispa-ARM> ", 0, 25) and q.espera("por DHCP", 0, tope)
    if not ok:
        mal("%s: la placa no arranca con red" % nombre)
    return ok


def espera_vuelta(q, desde, que, tope=40):
    """tras un reinicio: que vuelva a salir el saludo y «que» (después de «desde»)"""
    return q.espera(SALUDO, desde, tope) and q.espera(que, desde, tope) and q.espera("por DHCP", desde, tope)


def actualiza_malos(q, P):
    """todos los paquetes malos (y los raros que tienen que valer), a mano"""
    print("  -- paquetes buenos y malos, octeto a octeto --", flush=True)
    im1, sem, sem_r = P["im"]["sig1"], P["sem"], P["sem_r"]
    bueno = PAQ.empaqueta(im1, sem, VER1 + " de QEMU")
    otra = os.urandom(32)
    principal = PAQ.ed_publica(sem)

    def cambia(d, i, m=1):
        t = bytearray(d)
        t[i] ^= m
        return bytes(t)

    # 1. la firma con un bit cambiado: rechazado, y la sesión SIGUE (llegaron los t justos)
    r, cerro, s = manda_paquete(cambia(bueno, 200))
    if "CABECERA ACEPTADA (falta comprobar la firma): dice ser %s «%s de QEMU», serie %d" % (VER1, VER1, SERIE1) in r:
        bien("K-4: antes de la firma solo se dice «CABECERA ACEPTADA (falta comprobar la firma): dice ser…»")
    else:
        mal("K-4: lo que se dice antes de la firma: %r" % r[:300])
    if "RECHAZADO: la firma no es buena." in r and "No se ha cambiado nada." in r and not cerro:
        bien("firma con un bit cambiado: RECHAZADO (la firma no es buena)")
    else:
        mal("firma con un bit cambiado: %r" % r[-300:])
    if s and "sigo-aqui" in ordena(s, "eco sigo-aqui"):
        bien("K-2: tras un «RECHAZADO» con los octetos justos se vuelve a las órdenes")
    else:
        mal("K-2: tras el rechazo la sesión no vuelve a las órdenes")
    r = ordena(s, "actualiza") if s else ""
    if re.search(r"Autocomprobación de la firma \(RFC 8032, TEST 1\): buena \(\d+ ms\)", r):
        bien("K-9: la autocomprobación (RFC 8032, TEST 1) se ha hecho antes de aceptar el primer paquete: buena")
    else:
        mal("K-9: la autocomprobación no sale en «actualiza»: %r" % r[:400])
    hay(r, "Paquete en memoria: ninguno.", "y no queda ningún paquete en memoria")
    sale(s)

    # 2. el bueno: FIRMA BUENA; comprueba, estado y olvida
    r, cerro, s = manda_paquete(bueno)
    m = re.search(r"FIRMA BUENA \(clave principal [0-9a-f]{16}\), comprobada en (\d+) ms: " +
                  re.escape("Hispa-ARM %s «%s de QEMU», serie %d." % (VER1, VER1, SERIE1)), r)
    if m and not cerro:
        bien("un paquete bueno: FIRMA BUENA con la clave principal (comprobada en %s ms en QEMU)" % m.group(1))
    else:
        mal("un paquete bueno: %r" % r[-300:])
    if "VAN 50 %" in r and "RECIBIDO; comprobando la firma" in r:
        bien("la placa va diciendo por dónde va (VAN n %, RECIBIDO)")
    else:
        mal("no dice por dónde va: %r" % r[:300])
    if s:
        r = ordena(s, "actualiza")
        hay(r, "Paquete en memoria: Hispa-ARM %s «%s de QEMU», serie %d, %d octetos" % (VER1, VER1, SERIE1, len(im1)), "«actualiza» enseña el paquete comprobado")
        r = ordena(s, "actualiza comprueba", 20)
        hay(r, "FIRMA BUENA (clave principal", "«actualiza comprueba» lo comprueba otra vez")
        r = ordena(s, "actualiza olvida")
        hay(r, "Paquete tirado. No se ha cambiado nada.", "«actualiza olvida» lo tira")
        r = ordena(s, "actualiza arranca")
        hay(r, "No hay ningún paquete con FIRMA BUENA en memoria", "sin paquete comprobado, «actualiza arranca» no hace nada")
    sale(s)
    t = q.texto()
    if "recibiendo de 10.0.2.2 un paquete SIN COMPROBAR (dice ser %s, serie %d" % (VER1, SERIE1) in t:
        bien("K-4: en la consola de la placa y el diario, «SIN COMPROBAR», sin el nombre")
    else:
        mal("K-4: lo apuntado en la placa antes de la firma")
    hay(t, "paquete con FIRMA BUENA (clave principal): Hispa-ARM %s, serie %d" % (VER1, SERIE1), "y luego, «FIRMA BUENA» con su SHA-512")

    # 3-4. un bit de la cabecera firmada; un bit de la imagen
    r, cerro, s = manda_paquete(cambia(bueno, 130))
    if "RECHAZADO: la firma no es buena." in r:
        bien("un bit cambiado en la cabecera (el nombre): RECHAZADO (la firma no es buena)")
    else:
        mal("un bit cambiado en la cabecera: %r" % r[-300:])
    sale(s)
    r, cerro, s = manda_paquete(cambia(bueno, 256 + 5000, 0x10))
    if "RECHAZADO: ha llegado dañado (el SHA-512 de la imagen no cuadra)" in r:
        bien("un bit cambiado en la imagen: RECHAZADO (el SHA-512 no cuadra)")
    else:
        mal("un bit cambiado en la imagen: %r" % r[-300:])
    sale(s)

    # 5. con la clave de reserva: vale (y pone a cero la cuenta de fallos)
    r, cerro, s = manda_paquete(PAQ.empaqueta(im1, sem_r, "reserva"))
    if "FIRMA BUENA (clave reserva " in r:
        bien("un paquete firmado con la clave de RESERVA: FIRMA BUENA")
    else:
        mal("con la clave de reserva: %r" % r[-300:])
    if s:
        ordena(s, "actualiza olvida")
    sale(s)

    # 6. dice ser de la principal (su huella) pero lo firma otra clave
    r, cerro, s = manda_paquete(PAQ.empaqueta(im1, otra, "falso", publica=principal))
    if "RECHAZADO: la firma no es buena." in r:
        bien("K-4: con la huella de la clave principal pero firmado por otra: RECHAZADO (la huella solo elige la clave)")
    else:
        mal("huella buena, firma de otra clave: %r" % r[-300:])
    sale(s)

    # 7. la imagen cambiada y la cabecera rehecha (SHA-512 nuevo), con la firma vieja
    im_mod = cambia(im1, 9000, 0x40)
    cab_mod = PAQ.haz_cabecera(im_mod, principal, VER1 + " de QEMU")
    r, cerro, s = manda_paquete(cab_mod[:192] + bueno[192:256] + im_mod)
    if "RECHAZADO: la firma no es buena." in r:
        bien("la imagen cambiada con el SHA-512 rehecho y la firma vieja: RECHAZADO (la firma no es buena)")
    else:
        mal("imagen cambiada con SHA rehecho: %r" % r[-300:])
    # ya van 2 fallos de firma seguidos: aún no hay freno
    sale(s)

    # 8. el sello de la imagen no dice lo que la cabecera (bien firmado)
    r, cerro, s = manda_paquete(PAQ.empaqueta(im1, sem, "sello", version=V2T))
    if "RECHAZADO: el sello de la imagen y la cabecera no dicen lo mismo (la versión)." in r:
        bien("cabecera %s con una imagen %s (bien firmado): RECHAZADO (el sello no cuadra)" % (VER2, VER1))
    else:
        mal("sello que no cuadra: %r" % r[-300:])
    sale(s)

    # S-7: una imagen llena de 0xFF, «\r\n», telnet y Ctrl+C: llega tal cual
    rara = imagen_rara()
    r, cerro, s = manda_paquete(PAQ.empaqueta(rara, sem, "0xFF y \\r\\n"))
    if "FIRMA BUENA (clave principal" in r and not cerro:
        bien("S-7: una imagen llena de 0xFF, «\\r\\n», negociaciones de telnet y Ctrl+C llega octeto a octeto (FIRMA BUENA)")
    else:
        mal("S-7: la imagen de 0xFF y \\r\\n: %r" % r[-300:])
    if s:
        ordena(s, "actualiza olvida")
    sale(s)

    # ---- los que se rechazan ya en la cabecera: se cierra la sesión (K-2) ----
    def cabecera_mala(titulo, espera, **cambios):
        p = PAQ.empaqueta(cambios.pop("imagen", im1), cambios.pop("semilla", sem), cambios.pop("nombre", "malo"), **cambios)
        r, cerro, s = manda_paquete(p[:256], tope=12)
        if "RECHAZADO: " in r and espera in r and "Se cierra la sesión." in r and cerro and "CABECERA ACEPTADA" not in r:
            bien("%s: RECHAZADO en la cabecera y se cierra la sesión" % titulo)
        else:
            mal("%s: %r (cerrada: %s)" % (titulo, r[-300:], cerro))
        if s:
            s.close()

    cabecera_mala("la MISMA serie (%d, la que está en marcha)" % SERIE, "serie", imagen=P["im"]["actual"])
    cabecera_mala("una serie menor (%d): no se baja de versión" % (SERIE - 1), "serie", serie=SERIE - 1)
    cabecera_mala("un tamaño de 1 MiB y un octeto", "1048577", tam=(1 << 20) + 1, memoria=2 << 20)
    cabecera_mala("un tamaño de 0xFFFFFFFF", "4294967295", tam=0xFFFFFFFF)
    cabecera_mala("un tamaño en memoria de 9 MiB (se saldría de la zona del núcleo)", "memoria", memoria=9 << 20)
    cabecera_mala("para otra placa (Pi 4)", "otra placa", placa=0x00271100)
    cabecera_mala("para otra arquitectura", "otra arquitectura", arq=2)
    cabecera_mala("otro formato de paquete", "formato 2", formato=2)
    cabecera_mala("otro algoritmo de firma", "algoritmo de firma 2", algoritmo=2)
    cabecera_mala("otra dirección de carga", "0x00080004", carga=0x80004)
    cabecera_mala("algo en un campo reservado", "reservado", res1=b"\x01" + bytes(5))
    cabecera_mala("K-4: un nombre con ESC (órdenes para el terminal)", "nombre", nombre=b"\x1b[2J\x1b[31m" + bytes(23))
    cabecera_mala("firmado con una clave que la placa no conoce", "una clave que esta placa no conoce", semilla=otra)
    if "\x1b[2J\x1b[31m" in q.texto():
        mal("K-4: el nombre con ESC ha llegado a la consola de la placa")
    else:
        bien("K-4: el nombre con ESC no sale por ningún lado")

    # K-2: lo que no es un paquete (y lo que venga detrás) NO se lee como órdenes
    basura = (b"eco K2-FUGA\r" * 30)[:256] + b"eco K2-FUGA-DETRAS\rmensaje K2-FUGA\r"
    r, cerro, s = manda_paquete(basura, tope=12)
    if "RECHAZADO: la cabecera no empieza por HISPAARM" in r and cerro and "K2-FUGA" not in r:
        bien("K-2: 256 octetos que no son un paquete: RECHAZADO, sesión cerrada, y nada se lee como orden")
    else:
        mal("K-2: lo que no es un paquete: %r (cerrada: %s)" % (r[-300:], cerro))
    if s:
        s.close()

    # octetos de más detrás del paquete
    r, cerro, s = manda_paquete(bueno + b"eco K2-FUGA-COLA\r", tope=30)
    if "RECHAZADO: han llegado octetos de más detrás del paquete." in r and cerro and "FIRMA BUENA" not in r:
        bien("K-2: octetos de más detrás del paquete: RECHAZADO y se cierra la sesión (no se leen como órdenes)")
    else:
        mal("octetos de más: %r (cerrada: %s)" % (r[-300:], cerro))
    if s:
        s.close()
    s = sesion()
    r = ordena(s, "diario 60", 10) if s else ""
    if s and "K2-FUGA" not in r and "K2-FUGA" not in q.texto():
        bien("K-2: ninguna de esas «órdenes» coladas en los paquetes se ha ejecutado (ni en el diario ni en la pantalla)")
    else:
        mal("K-2: algo de lo colado se ha ejecutado")
    r = ordena(s, "actualiza") if s else ""
    hay(r, "Paquete en memoria: ninguno.", "y tras el rechazo no queda paquete en memoria")
    sale(s)

    # corte a mitad
    desde = q.largo()
    manda_paquete(bueno, corta_en=256 + 40000)
    if q.espera("la sesión se ha cortado a mitad del paquete; se tira lo recibido", desde, 20):
        bien("corte a mitad del paquete: la placa lo dice y tira lo recibido")
    else:
        mal("corte a mitad: la placa no dice nada")
    s = sesion(20)
    r = ordena(s, "actualiza") if s else ""
    hay(r, "Paquete en memoria: ninguno.", "tras el corte se puede volver a entrar y no hay paquete")
    sale(s)

    # se para a mitad: a los 15 s, fuera
    t0 = time.time()
    r, cerro, s = manda_paquete(bueno[:256 + 3000], tope=30, espera_tras=30)
    dt = time.time() - t0
    if "RECHAZADO: se ha parado a mitad (15 s sin recibir nada)." in r and cerro and 13 < dt < 25:
        bien("el plazo: un paquete que se para a mitad se rechaza a los 15 s (%.0f s) y se cierra la sesión" % dt)
    else:
        mal("el plazo: %r (cerrada: %s, %.0f s)" % (r[-300:], cerro, dt))
    if s:
        s.close()

    # S-8: el freno. Van 0 fallos de firma seguidos (el último bueno los puso a cero): 3 seguidos frenan
    for i in range(3):
        r, cerro, s = manda_paquete(cambia(bueno, 210))
        sale(s)
    s = sesion()
    r = ordena(s, "actualiza recibe") if s else ""
    m = re.search(r"Demasiados paquetes rechazados: espere (\d+) s\.", r)
    if m and 1 <= int(m.group(1)) <= 5:
        bien("S-8: al tercer paquete seguido con la firma mala, «actualiza recibe» se frena (%s s)" % m.group(1))
    else:
        mal("S-8: el freno no sale: %r" % r[-300:])
    r = ordena(s, "actualiza") if s else ""
    hay(r, "por paquetes rechazados (3 seguidos)", "S-8: «actualiza» dice que está frenada")
    sale(s)
    time.sleep(6)
    r, cerro, s = manda_paquete(bueno)
    if "FIRMA BUENA" in r:
        bien("S-8: pasado el freno, un paquete bueno entra (y la cuenta vuelve a cero)")
    else:
        mal("S-8: tras el freno: %r" % r[-300:])
    if s:
        ordena(s, "actualiza olvida")
    sale(s)


def actualiza_ciclo(P):
    print("== 11. La carga por red firmada: el ciclo entero y los paquetes malos ==", flush=True)
    q = Qemu(os.path.join(OUT, "kernel8.img"), "act-ciclo",
             EXTRA_RED + ["-append", "hispa.clave=%s hispa.inactividad=120" % CLAVE], reinicia=True, tope=700)
    try:
        if not arranca_red(q, "ciclo"):
            return
        r = q.texto()
        if re.search(r"Carga por red firmada: serie %d; claves: principal [0-9a-f]{16}, reserva [0-9a-f]{16}\." % SERIE, r):
            bien("al arrancar dice la serie y las huellas de las dos claves")
        else:
            mal("al arrancar no dice la serie ni las claves")
        hay(r, "CLAVES DE PRUEBAS: este núcleo es solo para QEMU. NO USAR EN LA PLACA.", "K-8: el núcleo de QEMU dice que lleva CLAVES DE PRUEBAS")
        ok, r = q.orden("actualiza", "Protocolo de traspaso")
        hay(r, "Hispa-ARM %s, serie %d: arrancada de la tarjeta." % (VERSION, SERIE), "«actualiza»: la versión, la serie y de dónde arrancó")
        hay(r, "Carga por red: disponible (solo paquetes firmados de serie mayor que %d" % SERIE, "«actualiza»: la carga, disponible")
        hay(r, "Paquete en memoria: ninguno.", "«actualiza»: sin paquete")
        hay(r, "Vigilante: parado", "«actualiza»: el vigilante, parado por omisión")
        hay(r, "sin hacer (se hace al primer «actualiza recibe»)", "«actualiza»: la autocomprobación, aún sin hacer")
        hay(r, "CLAVES DE PRUEBAS", "«actualiza»: avisa de las claves de pruebas")
        ok, r = q.orden("actualiza recibe", "remota")
        hay(r, "«actualiza recibe» solo desde la consola remota, con la clave.", "por el cable serie NO se recibe")
        ok, r = q.orden("actualiza arranca", "remota")
        hay(r, "«actualiza arranca» solo desde la consola remota, con la clave.", "por el cable serie NO se arranca")
        ok, r = q.orden("actualiza confirma", "confirmar")
        hay(r, "Este núcleo no está en prueba: no hay nada que confirmar.", "«actualiza confirma» sin estar en prueba")
        ok, r = q.orden("actualiza patata", "hispa_remoto.py")
        hay(r, "hispa_remoto.py --actualiza FICHERO", "«actualiza» con algo raro: explica qué hay")
        ok, r = q.orden("versión", "Copyright")
        hay(r, "Versión %s, serie %d (de la tarjeta) CLAVES DE PRUEBAS." % (VERSION, SERIE), "«versión» dice la serie y de dónde arrancó")
        ok, r = q.orden("ayuda", "apaga")
        if "actualiza" in r and "vigilante" in r:
            bien("«ayuda» enseña «actualiza» y «vigilante»")
        else:
            mal("«ayuda» no enseña las órdenes nuevas")
        # el vigilante permanente (apagado por omisión)
        t0 = time.time()
        ok, r = q.orden("vigilante", "Refrescos")
        hay(r, "Vigilante (PM_WDOG, ~16 s): parado.", "«vigilante»: parado por omisión")
        ok, r = q.orden("vigilante sí", "Refrescos")
        hay(r, "armado (permanente)", "«vigilante sí» lo arma")
        time.sleep(4)
        ok, r = q.orden("vigilante no", "Refrescos")
        hay(r, "Vigilante (PM_WDOG, ~16 s): parado.", "«vigilante no» lo para")
        time.sleep(1.5)
        n_ref = q.vig_cuenta("refresca", t0)
        if q.vig_cuenta("arma", t0) == 1 and 3 <= n_ref <= 7 and q.vig_cuenta("para", t0) == 1 and q.vig and q.vig[-1][1] == "para":
            bien("K-1: armado, el bucle principal lo refresca una vez por segundo (%d en ~5 s) y «no» lo para" % n_ref)
        else:
            mal("el vigilante permanente: marcas %r" % [x for _, x in q.vig])

        actualiza_malos(q, P)

        # ---- el ciclo entero con el cliente ----
        print("  -- hispa_remoto.py --actualiza: de la %s a la %s --" % (VERSION, VER1), flush=True)
        desde, t0 = q.largo(), time.time()
        c, o, e = cliente(["--actualiza", P["sig1"]])
        if c == 0 and "FIRMA BUENA" in o and "Ha arrancado Hispa-ARM %s (serie %d) en caliente" % (VER1, SERIE1) in o and "CONFIRMADA" in o:
            bien("el cliente manda, arranca, vuelve a entrar, comprueba la versión y confirma (código 0, %.0f s)" % (time.time() - t0))
        else:
            mal("el ciclo con el cliente: código %d, %r %r" % (c, o[-500:], e[-300:]))
        t = q.texto(desde)
        hay(t, "se arranca en caliente Hispa-ARM %s (serie %d); vigilante armado, 300 s para confirmar" % (VER1, SERIE1), "la placa lo apunta antes de saltar")
        hay(t, "Todo parado, comprobado otra vez y el vigilante armado: salto al núcleo nuevo (serie %d)." % SERIE1, "K-5: el USB parado de verdad y el paquete comprobado otra vez antes del salto")
        hay(t, "Hispa-ARM %s «de pruebas»" % VER1, "el núcleo nuevo saluda")
        hay(t, "Arranque EN CALIENTE desde Hispa-ARM %s (serie %d), pedido por 10.0.2.2. Protocolo de traspaso 1." % (VERSION, SERIE), "K-7: el núcleo nuevo lee el bloque de traspaso (magia, CRC, serie)")
        hay(t, "EN PRUEBA: el vigilante está armado. Confirme con «actualiza confirma» antes de 300 s", "arranca EN PRUEBA y lo dice")
        hay(t, "cmdline.txt: el buzón (GET_COMMAND_LINE).", "S-5: el núcleo nuevo vuelve a leer cmdline.txt por su cuenta")
        hay(t, "USB: en marcha con el intento A", "S-5: el núcleo nuevo pone en marcha el USB desde cero")
        hay(t, "CONFIRMADO desde la consola remota", "la confirmación queda apuntada")
        # las marcas del vigilante: arma (el viejo, antes de saltar), arma (el nuevo, al
        # entrar), refresca x 3 (pantalla, USB, red) y luego el bucle, hasta «para»
        for _ in range(100):		# la marca «para» de la confirmación llega por la PL011
            if q.vig and q.vig[-1][1] == "para":
                break
            time.sleep(0.05)
        marcas = [(tt, x) for tt, x in q.vig if tt >= t0]
        # (la marca del primer punto fijo, antes de poner en marcha la serie, puede no salir)
        if len(marcas) > 1 and marcas[1][1] == "arma":
            del marcas[1]
        nombres = [x for _, x in marcas]
        if nombres[:4] == ["arma", "refresca", "refresca", "refresca"] and nombres[-1] == "para" and "REINICIO" not in nombres:
            hueco = max(b[0] - a[0] for a, b in zip(marcas, marcas[1:]))
            al_bucle = marcas[4][0] - marcas[0][0] if len(marcas) > 4 else -1
            bien("K-1: el vigilante se arma antes de saltar, el núcleo nuevo lo refresca en sus 4 puntos fijos y luego el bucle; "
                 "del salto al bucle, %.1f s en QEMU (el hueco mayor entre refrescos, %.1f s; el plazo, 16 s)" % (al_bucle, hueco))
        else:
            mal("K-1: las marcas del vigilante en el ciclo: %r" % nombres[:12])
        if q.vig_reinicios == 0:
            bien("y la placa no se ha reiniciado en todo el ciclo")
        else:
            mal("la placa se ha reiniciado %d veces" % q.vig_reinicios)
        ok, r = q.orden("actualiza", "Protocolo de traspaso")
        hay(r, "Hispa-ARM %s, serie %d: arrancada EN CALIENTE desde la %s (serie %d), pedido por 10.0.2.2." % (VER1, SERIE1, VERSION, SERIE), "«actualiza» en el núcleo nuevo: de dónde viene")
        hay(r, "Arranque confirmado: se queda hasta el próximo apagado o reinicio (la tarjeta no ha cambiado).", "y que está confirmado")
        hay(r, "Vigilante: parado", "el vigilante, parado tras confirmar")
        ok, r = q.orden("versión", "Copyright")
        hay(r, "Versión %s, serie %d (en caliente) CLAVES DE PRUEBAS." % (VER1, SERIE1), "«versión» en el núcleo nuevo")
        q.captura("pantalla-actualizada.png")

        print("  -- otra carga seguida: de la %s (en caliente) a la %s --" % (VER1, VER2), flush=True)
        desde = q.largo()
        c, o, e = cliente(["--actualiza", P["sig2"]])
        if c == 0 and "Ha arrancado Hispa-ARM %s (serie %d) en caliente" % (VER2, SERIE2) in o and "CONFIRMADA" in o:
            bien("dos cargas seguidas: un núcleo cargado en caliente carga el siguiente (%s -> %s)" % (VER1, VER2))
        else:
            mal("la segunda carga: código %d, %r %r" % (c, o[-400:], e[-300:]))
        hay(q.texto(desde), "Arranque EN CALIENTE desde Hispa-ARM %s (serie %d)" % (VER1, SERIE1), "y el %s sabe que viene del %s" % (VER2, VER1))
        c, o, e = cliente(["--actualiza", P["sig2"]])
        if c == 4 and "no es mayor" in e and "No se ha mandado nada" in e:
            bien("el cliente no manda un paquete de la misma serie (código 4, lo dice)")
        else:
            mal("el cliente con la misma serie: código %d, %r" % (c, e[-300:]))
        with open(P["sig1"], "rb") as f:
            p1 = f.read()
        r, cerro, s = manda_paquete(p1[:256], tope=12)
        if "RECHAZADO: " in r and "serie" in r and cerro:
            bien("bajar de versión (la %s a una placa con la %s), a mano: RECHAZADO" % (VER1, VER2))
        else:
            mal("bajar de versión: %r" % r[-300:])
        if s:
            s.close()
        c, o, e = cliente(["--actualiza", os.path.join(OUT, "kernel8.img")])
        if c == 4 and "no es un paquete" in e:
            bien("el cliente no manda algo que no es un paquete (código 4)")
        else:
            mal("el cliente con un fichero que no es un paquete: código %d, %r" % (c, e[-200:]))

        print("  -- «reinicia»: vuelve la versión de la tarjeta --", flush=True)
        desde = q.largo()
        q.teclea("reinicia\r")
        if espera_vuelta(q, desde, "Hispa-ARM %s «de pruebas»" % VERSION):
            bien("tras «reinicia» arranca otra vez la %s (la de la tarjeta): la carga no ha tocado la tarjeta" % VERSION)
        else:
            mal("tras «reinicia» no vuelve la versión de la tarjeta")
        time.sleep(1)
        ok, r = q.orden("actualiza", "Protocolo de traspaso")
        hay(r, "Hispa-ARM %s, serie %d: arrancada de la tarjeta." % (VERSION, SERIE), "y «actualiza» dice que arrancó de la tarjeta")
        if "NO SE CONFIRMÓ" not in q.texto(desde):
            bien("y no dice que hubiera un núcleo sin confirmar (estaba confirmado)")
        else:
            mal("dice que había un núcleo sin confirmar")
    finally:
        q.para()


def actualiza_prueba(P):
    print("== 12. En prueba: sin confirmar, confirmar por el cable, «reinicia» y «apaga» ==", flush=True)
    q = Qemu(os.path.join(OUT, "kernel8.img"), "act-prueba",
             EXTRA_RED + ["-append", "hispa.clave=%s hispa.inactividad=120 hispa.prueba=60" % CLAVE], reinicia=True, tope=600)
    try:
        if not arranca_red(q, "prueba"):
            return
        ok, r = q.orden("actualiza", "Protocolo de traspaso")
        hay(r, "Plazo para confirmar lo que arranque esta versión: 60 s (hispa.prueba=)", "hispa.prueba=60 en cmdline.txt")
        desde, t0 = q.largo(), time.time()
        c, o, e = cliente(["--actualiza", P["sig1"], "--sin-confirmar"])
        if c == 0 and "Queda EN PRUEBA y SIN CONFIRMAR" in o and "CONFIRMADA" not in o:
            bien("el cliente con --sin-confirmar: arranca la %s y la deja en prueba" % VER1)
        else:
            mal("--sin-confirmar: código %d, %r %r" % (c, o[-400:], e[-300:]))
        hay(q.texto(desde), "Confirme con «actualiza confirma» antes de 60 s", "el plazo (60 s) viaja en el bloque de traspaso")
        ok, r = q.orden("actualiza", "Protocolo de traspaso")
        if re.search(r"EN PRUEBA: confirme con «actualiza confirma» antes de 0 min \d\d s o volverá la versión de la tarjeta\.", r):
            bien("«actualiza» dice EN PRUEBA y lo que queda")
        else:
            mal("«actualiza» en prueba: %r" % r[:300])
        hay(r, "Vigilante: ARMADO (en prueba)", "el vigilante, armado mientras está en prueba")
        ok, r = q.orden("versión", "Copyright")
        if re.search(re.escape("Versión %s, serie %d " % (VER1, SERIE1)) + r"\(en caliente, EN PRUEBA \d:\d\d\)", r):
            bien("«versión» dice EN PRUEBA y la cuenta atrás (en letras, no solo en color)")
        else:
            mal("«versión» en prueba: %r" % r[:200])
        q.captura("pantalla-en-prueba.png")
        # K-3: en prueba no se encadena
        s = sesion()
        r = ordena(s, "actualiza recibe") if s else ""
        hay(r, "No se puede: este núcleo está EN PRUEBA. Confírmelo antes", "K-3: en prueba, «actualiza recibe» se niega")
        r = ordena(s, "actualiza arranca") if s else ""
        hay(r, "No se puede: este núcleo está EN PRUEBA. Confírmelo antes", "K-3: en prueba, «actualiza arranca» se niega")
        r = ordena(s, "vigilante no") if s else ""
        hay(r, "el vigilante sigue armado hasta «actualiza confirma»", "en prueba, «vigilante no» no para el vigilante")
        sale(s)
        c, o, e = cliente(["--actualiza", P["sig2"]])
        if c == 4 and "EN PRUEBA" in e and "No se ha mandado nada" in e:
            bien("K-3: el cliente no manda nada a una placa en prueba (código 4)")
        else:
            mal("K-3: el cliente con la placa en prueba: código %d, %r" % (c, e[-300:]))
        # nadie confirma: al acabar el plazo vuelve la de la tarjeta
        if q.espera("EN PRUEBA y sin confirmar en 60 s: la placa se reinicia y vuelve la versión de la tarjeta.", desde, 75):
            dt = time.time() - t0
            bien("sin confirmar: al acabar el plazo (60 s) la placa se reinicia sola (a los %.0f s de mandar)" % dt)
        else:
            mal("sin confirmar: no se reinicia al acabar el plazo")
        d2 = q.texto().rfind("sin confirmar en 60 s")
        d2 = len(q.texto()[:d2].encode("utf-8"))
        if espera_vuelta(q, d2, "El núcleo de prueba (%s, serie %d) NO SE CONFIRMÓ: se ha vuelto a la %s de la tarjeta." % (VER1, SERIE1, VERSION)):
            bien("y vuelve la %s de la tarjeta, que DICE que el núcleo de prueba no se confirmó" % VERSION)
        else:
            mal("tras el plazo no vuelve la de la tarjeta (o no lo dice)")
        if q.vig_reinicios == 0:
            bien("K-1: en todo ese tiempo el vigilante no ha saltado (lo refresca el bucle); el reinicio ha sido por el plazo")
        else:
            mal("el vigilante ha saltado %d veces" % q.vig_reinicios)
        time.sleep(1)
        ok, r = q.orden("actualiza", "Protocolo de traspaso")
        hay(r, "El núcleo de prueba (%s, serie %d) no se confirmó" % (VER1, SERIE1), "«actualiza» lo recuerda")

        print("  -- confirmar por el cable serie --", flush=True)
        c, o, e = cliente(["--actualiza", P["sig1"], "--sin-confirmar"])
        t1 = time.time()
        ok, r = q.orden("actualiza confirma", "tarjeta sigue")
        if c == 0 and "Arranque bueno confirmado: Hispa-ARM %s (serie %d) se queda y se para el vigilante." % (VER1, SERIE1) in r and \
           "la tarjeta sigue con la %s" % VERSION in r:
            bien("«actualiza confirma» por el cable serie también vale (y dice que la tarjeta sigue con la %s)" % VERSION)
        else:
            mal("confirmar por el cable: código %d, %r" % (c, r[:300]))
        time.sleep(3)
        if q.vig and q.vig[-1][1] == "para" and q.vig[-1][0] >= t1:
            bien("K-10: al confirmar se para el vigilante (y ya no se refresca)")
        else:
            mal("al confirmar no se para el vigilante: %r" % [x for _, x in q.vig[-4:]])

        print("  -- «reinicia» estando en prueba --", flush=True)
        c, o, e = cliente(["--actualiza", P["sig2"], "--sin-confirmar"])
        desde = q.largo()
        q.teclea("reinicia\r")
        ok1 = q.espera("Este núcleo está EN PRUEBA y sin confirmar: al reiniciar vuelve la versión de la tarjeta.", desde, 8)
        if c == 0 and ok1 and espera_vuelta(q, desde, "Hispa-ARM %s «de pruebas»" % VERSION):
            bien("«reinicia» en prueba: lo avisa y vuelve la %s de la tarjeta" % VERSION)
        else:
            mal("«reinicia» en prueba (código %d)" % c)

        print("  -- «apaga» estando en prueba --", flush=True)
        time.sleep(1)
        c, o, e = cliente(["--actualiza", P["sig1"], "--sin-confirmar"])
        desde, t1, antes = q.largo(), time.time(), q.vig_reinicios
        q.teclea("apaga\r")
        ok1 = q.espera("se para el vigilante; al volver a enchufar arranca la versión de la tarjeta", desde, 8)
        ok2 = q.espera("Vigilante: parado antes de parar.", desde, 8)
        time.sleep(20)
        if c == 0 and ok1 and ok2 and q.vig[-1][1] == "para" and q.vig_reinicios == antes and SALUDO not in q.texto(desde):
            bien("K-10: «apaga» en prueba para antes el vigilante: 20 s después la placa sigue parada (no se enciende sola)")
        else:
            mal("«apaga» en prueba: código %d, avisos %s %s, marcas %r" % (c, ok1, ok2, [x for _, x in q.vig[-3:]]))
    finally:
        q.para()


def actualiza_cuelgue(P):
    print("== 13. Un núcleo que se cuelga (el vigilante) y uno que se queda sin clave (S-4) ==", flush=True)
    q = Qemu(os.path.join(OUT, "kernel8.img"), "act-cuelgue",
             EXTRA_RED + ["-append", "hispa.clave=%s hispa.inactividad=120 hispa.prueba=60" % CLAVE], reinicia=True, tope=500)
    try:
        if not arranca_red(q, "cuelgue"):
            return
        desde, t0 = q.largo(), time.time()
        c, o, e = cliente(["--actualiza", P["cuelgue"], "--espera", "100"])
        if c == 5 and "ha vuelto con Hispa-ARM %s (serie %d), arrancada de la tarjeta" % (VERSION, SERIE) in e and \
           "NO se confirma nada" in e and "CONFIRMADA" not in o:
            bien("un núcleo (bien firmado) que se cuelga: el cliente ve que ha vuelto la %s de la tarjeta y NO confirma (código 5)" % VERSION)
        else:
            mal("núcleo que se cuelga: código %d, %r %r" % (c, o[-300:], e[-400:]))
        t = q.texto(desde)
        hay(t, "Prueba: cargado en caliente, me cuelgo antes de llegar al bucle", "el núcleo de prueba se cuelga antes del bucle")
        marcas = [(tt, x) for tt, x in q.vig if tt >= t0]
        nombres = [x for _, x in marcas]
        if len(marcas) > 1 and marcas[1][1] == "arma":
            del marcas[1]
            nombres = [x for _, x in marcas]
        if nombres[:2] == ["arma", "REINICIO"] and q.vig_reinicios == 1:
            bien("K-1: colgado antes del bucle, nadie refresca el vigilante (ni la interrupción del reloj): salta a los %.0f s y reinicia" %
                 (marcas[1][0] - marcas[0][0]))
        else:
            mal("K-1: las marcas del vigilante con el núcleo colgado: %r" % nombres[:8])
        hay(t, "El núcleo de prueba (%s, serie %d) NO SE CONFIRMÓ: se ha vuelto a la %s de la tarjeta." % (VER1, SERIE1, VERSION),
            "y la %s de la tarjeta dice que el núcleo de prueba no se confirmó" % VERSION)

        print("  -- S-4: un núcleo que en caliente se queda sin cmdline.txt (sin clave ni IP) --", flush=True)
        time.sleep(1)
        desde, t0, antes = q.largo(), time.time(), q.vig_reinicios
        c, o, e = cliente(["--actualiza", P["sincmd"], "--espera", "150"])
        dt = time.time() - t0
        t = q.texto(desde)
        if c == 5 and "arrancada de la tarjeta" in e and "NO se confirma nada" in e:
            bien("S-4: sin clave no hay consola remota, nadie puede confirmar y vuelve la tarjeta: el cliente lo dice (código 5, %.0f s)" % dt)
        else:
            mal("S-4: código %d, %r %r" % (c, o[-300:], e[-400:]))
        hay(t, "cmdline.txt: ninguno (PRUEBA_SIN_CMDLINE)", "S-4: el núcleo de prueba arranca sin cmdline.txt")
        hay(t, "Consola remota: CERRADA", "S-4: y con la consola remota cerrada")
        hay(t, "EN PRUEBA y sin confirmar en 60 s: la placa se reinicia", "S-4: al acabar el plazo se reinicia")
        if q.vig_reinicios == antes:
            bien("S-4: el vigilante no salta (el núcleo va bien, solo que nadie puede entrar): lo arregla el plazo")
        else:
            mal("S-4: ha saltado el vigilante")
    finally:
        q.para()


def actualiza_apagada(P):
    print("== 14. hispa.actualiza=no (S-3), el núcleo de la placa sin claves y «make imagen» (K-8) ==", flush=True)
    q = Qemu(os.path.join(OUT, "kernel8.img"), "act-no",
             EXTRA_RED + ["-append", "hispa.clave=%s hispa.actualiza=no hispa.vigilante=si" % CLAVE], reinicia=True)
    try:
        if arranca_red(q, "apagada"):
            t0 = time.time()
            hay(q.texto(), "Vigilante permanente (hispa.vigilante=si): se armará al llegar al bucle principal.",
                "hispa.vigilante=si: el permanente no se arma durante el arranque")
            time.sleep(20)
            hay(q.texto(), "Vigilante permanente (hispa.vigilante=si): armado", "y se arma al llegar al bucle")
            if q.vig_cuenta("arma") == 1 and q.vig_cuenta("refresca") >= 15 and q.vig_reinicios == 0:
                bien("K-1: el vigilante permanente, 20 s armado (más que su plazo de 16 s) sin saltar: lo refresca el bucle")
            else:
                mal("el vigilante permanente de cmdline.txt: %r" % [x for _, x in q.vig][:6])
            hay(q.texto(), "Carga por red: NO DISPONIBLE: está apagada en cmdline.txt (hispa.actualiza=no).", "S-3: hispa.actualiza=no: lo dice al arrancar")
            s = sesion()
            r = ordena(s, "actualiza recibe") if s else ""
            hay(r, "No se puede: la carga por red está apagada en cmdline.txt (hispa.actualiza=no).", "S-3: «actualiza recibe» se niega")
            sale(s)
            c, o, e = cliente(["--actualiza", P["sig1"]])
            if c == 4 and "NO DISPONIBLE" in e and "No se ha mandado nada" in e:
                bien("S-3: el cliente lo ve y no manda nada (código 4)")
            else:
                mal("S-3: el cliente: código %d, %r" % (c, e[-300:]))
    finally:
        q.para()

    # el núcleo PARA LA PLACA (las claves de claves_placa.h): en el repositorio van a cero
    placa = os.path.join(os.path.dirname(OUT), "kernel8.img")
    claves = PAQ.claves_de_cabecera(os.path.join(AQUI, "claves_placa.h"))
    if not os.path.exists(placa):
        mal("falta %s (make)" % placa)
        return
    with open(placa, "rb") as f:
        img = f.read()
    pruebas = PAQ.claves_de_pruebas()
    if b"#VIG " not in img and all(k not in img for k in pruebas.values()) and b"me cuelgo" not in img and b"PRUEBA_SIN_CMDLINE" not in img:
        bien("K-8: el núcleo para la placa NO lleva las claves de pruebas, ni el vigilante simulado, ni código de prueba")
    else:
        mal("K-8: el núcleo para la placa lleva algo de pruebas")
    if not any(claves["principal"]):
        q = Qemu(placa, "act-placa")
        try:
            q.espera("Hispa-ARM> ", 0, 25)
            r = q.texto()
            hay(r, "Carga por red: NO DISPONIBLE: este núcleo no lleva claves de firma (claves_placa.h está vacío).",
                "sin las claves de verdad, el núcleo de la placa arranca con la carga por red NO DISPONIBLE")
            if "CLAVES DE PRUEBAS" not in r:
                bien("y no dice «CLAVES DE PRUEBAS»")
            else:
                mal("el núcleo de la placa dice CLAVES DE PRUEBAS")
            ok, r = q.orden("actualiza", "Protocolo de traspaso")
            hay(r, "Clave de firma principal: no hay.", "«actualiza»: no hay claves")
        finally:
            q.para()
    for carpeta, que in ((OUT, "con las claves DE PRUEBAS"), (os.path.dirname(OUT), "sin las claves de verdad")):
        if carpeta != OUT and any(claves["principal"]):
            continue
        p = subprocess.run([os.path.join(AQUI, "haz_imagen.sh"), carpeta, os.path.join(carpeta, "kernel8.img")],
                           capture_output=True, text=True)
        hechas = [f for f in os.listdir(carpeta) if f.endswith("-RPi3.img")]
        if p.returncode != 0 and "NO se hace la imagen para la placa" in p.stderr and not hechas:
            bien("K-8: la imagen para la placa SE NIEGA a hacerse %s" % que)
        else:
            mal("K-8: haz_imagen.sh %s: código %d, %r" % (que, p.returncode, p.stderr[-300:]))
    # N-b: sin decirle cuál, el núcleo es el de «para-firmar»; si no lo hay, no hay imagen
    sin = os.path.join(OUT, "sin-para-firmar")
    os.makedirs(sin, exist_ok=True)
    shutil.copy(os.path.join(os.path.dirname(OUT), "kernel8.img"), sin)
    p = subprocess.run([os.path.join(AQUI, "haz_imagen.sh"), sin], capture_output=True, text=True)
    if p.returncode != 0 and "para-firmar" in p.stderr and not [f for f in os.listdir(sin) if f.endswith(".img") and f != "kernel8.img"]:
        bien("N-b: haz_imagen.sh usa el kernel8.img de «para-firmar»: sin él (aunque haya uno en la carpeta) no hay imagen")
    else:
        mal("N-b: haz_imagen.sh sin para-firmar: código %d, %r" % (p.returncode, p.stderr[-300:]))
    p = subprocess.run(["make", "-C", AQUI, "imagen", "CLAVES=pruebas", "OUT=" + OUT], capture_output=True, text=True)
    if p.returncode != 0 and "solo para la placa" in p.stdout + p.stderr:
        bien("K-8: «make imagen CLAVES=pruebas» se niega")
    else:
        mal("«make imagen CLAVES=pruebas»: código %d" % p.returncode)


def actualiza_vigreal():
    print("== 15. ¿Cuenta QEMU el vigilante de verdad (PM_WDOG)? ==", flush=True)
    k = os.path.join(OUT, "vigreal", "kernel8.img")
    if not os.path.exists(k):
        mal("falta %s" % k)
        return
    q = Qemu(k, "act-vigreal")
    try:
        q.espera("Hispa-ARM> ", 0, 25)
        t0 = time.time()
        q.teclea("vigilante sí\r")
        try:
            q.p.wait(12)
            bien("QEMU -M raspi3b NO cuenta PM_WDOG: en cuanto se arma el vigilante de verdad, reinicia (%.1f s; en la placa serían 16 s "
                 "sin refrescar). Por eso los núcleos de QEMU llevan el vigilante simulado" % (time.time() - t0))
        except subprocess.TimeoutExpired:
            mal("QEMU ya no reinicia al armar PM_WDOG (¿lo cuenta?): se puede probar el vigilante de verdad y quitar el simulado")
    finally:
        q.para()


def actualiza_auditoria(P):
    print("== 16. La auditoría del código (A-1, A-2, A-3): los núcleos de verdad y las herramientas ==", flush=True)
    paq = os.path.join(AQUI, "..", "tools", "arm_paquete.py")
    cla = os.path.join(AQUI, "..", "tools", "arm_clave.py")
    pruebas = PAQ.claves_de_pruebas()
    sem1 = b"\x01" * 32
    k1, k2 = PAQ.ed_publica(sem1), PAQ.ed_publica(b"\x02" * 32)	# «de verdad», de usar y tirar

    def corre(*args):
        p = subprocess.run([sys.executable, "-I"] + list(args), capture_output=True, text=True)
        return p.returncode, p.stdout, p.stderr

    # A-2: cada núcleo de QEMU lleva las marcas de lo que no es para la placa
    S, D, C = "vigilante simulado", "apaño para el DWC2 de QEMU", "claves de pruebas"
    for ruta, marcas in (("kernel8.img", (C, S, D)), ("sig1/kernel8.img", (C, S, D)), ("sig2/kernel8.img", (C, S, D)),
                         ("cuelgue/kernel8.img", (C, S, D, "PRUEBA_CUELGUE")),
                         ("sincmd/kernel8.img", (C, S, D, "PRUEBA_SIN_CMDLINE")),
                         ("excepcion/kernel8.img", (C, S, D, "PRUEBA_EXCEPCION")),
                         ("lenta/kernel8.img", (C, S, D, "PRUEBA_FIRMA_LENTA")),
                         ("usbfallos/kernel8.img", (C, S, D, "PRUEBA_USB_FALLOS")),
                         ("vigreal/kernel8.img", (C, D))):
        with open(os.path.join(OUT, ruta), "rb") as f:
            img = f.read()
        motivos = PAQ.no_vale_para_placa(img)
        tiene = set(m[len("lleva algo que no es para la placa ("):-1] for m in motivos if m.startswith("lleva algo que no es"))
        dentro = PAQ.claves_de_dentro(img)
        if tiene == set(marcas) and dentro == pruebas and any("DE PRUEBAS" in m for m in motivos):
            bien("A-2: qemu/%s lleva dentro las claves de pruebas y sus marcas «no es para la placa»: %s" %
                 (ruta, ", ".join(sorted(tiene))))
        else:
            mal("A-2: qemu/%s: marcas %r (esperaba %r), motivos %r" % (ruta, sorted(tiene), sorted(marcas), motivos))

    # A-1 (4): «arma» con el núcleo de QEMU SE NIEGA, se pida con la clave que se pida
    d = os.path.join(OUT, "auditoria")
    os.makedirs(d, exist_ok=True)
    for publica, que in ((k1, "una clave de verdad"), (pruebas["principal"], "la clave de pruebas")):
        base = os.path.join(d, "no-%s" % PAQ.huella(publica).hex())
        c, o, e = corre(paq, "arma", os.path.join(OUT, "kernel8.img"), "--publica", publica.hex(), "--salida", base)
        if c == 1 and "PRUEBAS" in e and "no vale para la placa" in e.lower() and not os.path.exists(base + ".mensaje") and \
           not os.path.exists(base + ".sinfirma"):
            bien("A-1: «arm_paquete.py arma» con el núcleo de QEMU y %s SE NIEGA y no escribe ni el .mensaje" % que)
        else:
            mal("A-1: arma con el núcleo de QEMU y %s: código %d, %r" % (que, c, e[-300:]))
    # y un «.mensaje» de ese núcleo hecho a mano (sin pasar por «arma»): «revisa» y «pedido» se niegan
    with open(os.path.join(OUT, "sig1", "kernel8.img"), "rb") as f:
        img1 = f.read()
    fm = os.path.join(d, "qemu.mensaje")
    with open(fm, "wb") as f:
        f.write(PAQ.mensaje_de(PAQ.haz_cabecera(img1, pruebas["principal"]) + img1))
    c, o, e = corre(paq, "revisa", fm)
    c2, o2, e2 = corre(paq, "pedido", fm, "--publica", pruebas["principal"].hex(), "--otra-huella",
                       PAQ.huella(pruebas["reserva"]).hex())
    if c == 1 and c2 == 1 and o2 == "" and "NO VALE PARA LA PLACA" in e:
        bien("A-1: el «.mensaje» de un núcleo de QEMU: «revisa» y «pedido» se niegan (no hay texto para el Telegram)")
    else:
        mal("A-1: revisa/pedido con un núcleo de QEMU: %d %d %r %r" % (c, c2, e[-200:], e2[-200:]))

    # el núcleo de la placa del repositorio (claves a cero): sin marcas, y tampoco se arma
    placa = os.path.join(os.path.dirname(OUT), "kernel8.img")
    with open(placa, "rb") as f:
        imgp = f.read()
    en_repo = PAQ.claves_de_cabecera(os.path.join(AQUI, "claves_placa.h"))
    motivos = PAQ.no_vale_para_placa(imgp, en_repo)
    if PAQ.claves_de_dentro(imgp) == en_repo and PAQ.MARCA_NO_PLACA not in imgp and b"#VIG " not in imgp:
        bien("A-1: el núcleo de la placa lleva dentro, en su bloque, justo las claves de claves_placa.h, y ninguna marca de QEMU")
    else:
        mal("A-1: el núcleo de la placa: %r" % motivos)
    if not any(en_repo["principal"]):
        c, o, e = corre(paq, "arma", placa, "--publica", k1.hex(), "--salida", os.path.join(d, "cero"))
        if c == 1 and "a cero" in e and not os.path.exists(os.path.join(d, "cero.mensaje")):
            bien("A-1: con las claves a cero (como está el repositorio), «arma» tampoco prepara nada")
        else:
            mal("A-1: arma con las claves a cero: código %d, %r" % (c, e[-300:]))

    # Un núcleo PARA LA PLACA de verdad, con dos claves de usar y tirar: en una
    # copia de las fuentes (el claves_placa.h del repositorio no se toca), con
    # «incrusta» y «make». Con él, el camino entero de las herramientas.
    copia = os.path.join(d, "fuentes", "arm")
    os.makedirs(os.path.join(copia, "pruebas"), exist_ok=True)
    for n in os.listdir(AQUI):
        if n.endswith((".c", ".h", ".S", ".ld")) or n == "Makefile":
            shutil.copyfile(os.path.join(AQUI, n), os.path.join(copia, n))
    for n in os.listdir(os.path.join(AQUI, "pruebas")):
        if n.endswith(".h"):
            shutil.copyfile(os.path.join(AQUI, "pruebas", n), os.path.join(copia, "pruebas", n))
    ch = os.path.join(copia, "claves_placa.h")
    c, o, e = corre(cla, "incrusta", "--principal", k1.hex(), "--reserva", k2.hex(), "--fichero", ch)
    p = subprocess.run(["make", "-s", "-C", copia, "OUT=construido"], capture_output=True, text=True)
    kt = os.path.join(copia, "construido", "kernel8.img")
    if c != 0 or p.returncode != 0 or not os.path.exists(kt):
        mal("no sale el núcleo de la placa con claves de usar y tirar: %r" % (e + p.stderr)[-300:])
        return
    with open(kt, "rb") as f:
        imgt = f.read()
    h1, h2 = PAQ.huella(k1).hex(), PAQ.huella(k2).hex()
    if PAQ.claves_de_dentro(imgt) == dict(principal=k1, reserva=k2) and PAQ.no_vale_para_placa(imgt, PAQ.claves_de_cabecera(ch)) == []:
        bien("A-1: un núcleo de la placa con dos claves (de usar y tirar): las herramientas leen DENTRO esas dos, y vale para la placa")
    else:
        mal("A-1: el núcleo con claves de usar y tirar: %r" % PAQ.no_vale_para_placa(imgt, PAQ.claves_de_cabecera(ch)))
    if len(imgt) == len(imgp) and sum(1 for a, b in zip(imgt, imgp) if a != b) <= 64:
        bien("y solo cambia del núcleo sin claves en los 64 octetos de las dos claves")
    else:
        mal("el núcleo con claves no se parece al de sin claves (%d y %d octetos)" % (len(imgt), len(imgp)))
    c, o, e = corre(cla, "comprueba-imagen", kt, "--claves", ch)
    hay(o, "vale para la placa: Hispa-ARM %s, serie %d; claves principal %s y reserva %s." % (VERSION, SERIE, h1, h2),
        "A-1: «comprueba-imagen» lo da por bueno para la imagen")
    base = os.path.join(d, "tirar")
    c, o, e = corre(paq, "arma", kt, "--publica", k1.hex(), "--salida", base, "--claves", ch)
    c2, o2, e2 = corre(paq, "pedido", base + ".mensaje", "--publica", k1.hex(), "--otra-huella", h2)
    if c == 0 and c2 == 0 and "claves de dentro: principal %s, reserva %s" % (h1, h2) in o2 and \
       "Firmar Hispa-ARM %s «%s», serie %d" % (VERSION, VERSION, SERIE) in o2 and \
       "SHA-256 de kernel8.img (%d octetos): %s" % (len(imgt), hashlib.sha256(imgt).hexdigest()) in o2:
        bien("A-1: con ese núcleo, «arma» prepara el .mensaje y «pedido» da el texto del Telegram con las claves de dentro")
        for lin in o2.splitlines():
            print("        | " + lin, flush=True)
    else:
        mal("A-1: arma/pedido con el núcleo de usar y tirar: %d %d %r %r" % (c, c2, e[-300:], e2[-300:]))
    # la serie de esta versión sube respecto a la anterior firmada, y no se vuelve a firmar
    ser = os.path.join(d, "series-tirar.txt")
    with open(ser, "w", encoding="utf-8") as f:
        f.write("%d  0.0.%d  %s  01/01/2026  aa\n" % (SERIE - 1, _V[2] - 1, "0" * 64))
    c, o, e = corre(paq, "revisa", base + ".mensaje", "--series", ser, "--claves", ch)
    c2, o2, e2 = corre(paq, "pedido", base + ".mensaje", "--publica", k1.hex(), "--otra-huella", h2, "--series", ser)
    if c == 0 and c2 == 0:
        bien("K-8: con la serie %d ya firmada, la %d SUBE: «revisa» y «pedido» la dan por buena" % (SERIE - 1, SERIE))
    else:
        mal("K-8: la serie %d tras la %d: %d %d %r %r" % (SERIE, SERIE - 1, c, c2, e[-200:], e2[-200:]))
    with open(ser, "a", encoding="utf-8") as f:
        f.write("%d  %s  %s  01/01/2026  aa\n" % (SERIE, VERSION, "1" * 64))
    c, o, e = corre(paq, "revisa", base + ".mensaje", "--series", ser, "--claves", ch)
    c2, o2, e2 = corre(paq, "pedido", base + ".mensaje", "--publica", k1.hex(), "--otra-huella", h2, "--series", ser)
    if c == 1 and c2 == 1 and o2 == "" and "la serie %d NO SUBE" % SERIE in e:
        bien("K-8: con la %d ya firmada, la %d NO SUBE: «revisa» y «pedido» se niegan" % (SERIE, SERIE))
    else:
        mal("K-8: la serie %d ya firmada: %d %d %r %r" % (SERIE, c, c2, e[-200:], e2[-200:]))
    c, o, e = corre(paq, "pedido", base + ".mensaje", "--publica", k2.hex(), "--otra-huella", h1)
    if c == 1 and o == "" and "como principal" in e:
        bien("A-1: «pedido» con otra pública que la principal de dentro: se niega")
    else:
        mal("A-1: pedido con otra pública: código %d" % c)
    # una firma buena de la clave «de verdad» sobre el núcleo de QEMU: no se pega
    paq1 = PAQ.haz_cabecera(img1, k1) + img1
    with open(base + ".q.sinfirma", "wb") as f:
        f.write(paq1)
    with open(base + ".q.firma", "wb") as f:
        f.write(PAQ.ed_firma(sem1, PAQ.mensaje_de(paq1)))
    c, o, e = corre(paq, "pega", base + ".q.sinfirma", base + ".q.firma", "--publica", k1.hex(), "--salida", base + ".q.nucleo",
                    "--claves", ch)
    if c == 1 and "NO VALE PARA LA PLACA" in e and not os.path.exists(base + ".q.nucleo"):
        bien("A-1: y si aun así hubiera una firma de verdad sobre un núcleo de QEMU, «pega» no hace el paquete")
    else:
        mal("A-1: pega sobre un núcleo de QEMU: código %d" % c)
    q = Qemu(kt, "act-tirar")
    try:
        q.espera("Hispa-ARM> ", 0, 25)
        r = q.texto()
        hay(r, "Carga por red firmada: serie %d; claves: principal %s, reserva %s." % (SERIE, h1, h2),
            "y ese núcleo, al arrancar, dice las mismas dos huellas que leen las herramientas")
        if "CLAVES DE PRUEBAS" not in r:
            bien("y no dice «CLAVES DE PRUEBAS»")
        else:
            mal("el núcleo con claves de usar y tirar dice CLAVES DE PRUEBAS")
    finally:
        q.para()

    # A-3: si comprobar el paquete tardó más de 10 s, «actualiza arranca» se niega
    q = Qemu(os.path.join(OUT, "lenta", "kernel8.img"), "act-lenta",
             EXTRA_RED + ["-append", "hispa.clave=%s hispa.inactividad=120" % CLAVE], reinicia=True)
    try:
        if arranca_red(q, "lenta"):
            c, o, e = cliente(["--actualiza", P["sig1"], "--solo-manda"])
            if c == 0 and "FIRMA BUENA" in o + e:
                bien("A-3: el núcleo que hace como que tarda 20 s más recibe el paquete: FIRMA BUENA")
            else:
                mal("A-3: el núcleo lento no recibe: código %d, %r" % (c, (o + e)[-300:]))
            s = sesion()
            r = ordena(s, "actualiza arranca") if s else ""
            if re.search(r"No se salta: comprobar el paquete tardó 2\d{4} ms \(más de 10000\)", r):
                bien("A-3: «actualiza arranca» SE NIEGA si la comprobación tardó más de 10.000 ms")
            else:
                mal("A-3: «actualiza arranca» con la firma lenta: %r" % r[-300:])
            r = ordena(s, "actualiza", 10) if s else ""
            hay(r, "arrancada de la tarjeta", "y la placa sigue con su versión, sin saltar ni reiniciar")
            hay(r, "FIRMA BUENA", "con el paquete aún en memoria")
            sale(s)
            if q.vig_reinicios == 0 and q.vig_cuenta("arma") == 0:
                bien("y no se ha armado el vigilante")
            else:
                mal("A-3: el vigilante se ha movido: %r" % [x for _, x in q.vig][:6])
    finally:
        q.para()


def usb_fallos():
    print("== 17. (U-1, U-2) Aparatos USB que fallan: paquete del extremo 0, sin configurar, sin dirección ==", flush=True)
    # núcleo usbfallos (-DPRUEBA_USB_FALLOS, usb.c): detrás del concentrador,
    # el del puerto 1 dice un paquete de 0 en el extremo 0, el del 2 no
    # acepta SET_CONFIGURATION y las direcciones empiezan en la 125: el
    # concentrador 125, el teclado (1.1) 126, el ratón (1.2) 127 y la tableta
    # (1.3) se queda sin ninguna
    k = os.path.join(OUT, "usbfallos", "kernel8.img")
    if not os.path.exists(k):
        mal("falta qemu/usbfallos/kernel8.img (make nucleos-qemu)")
        return
    extra = ["-device", "usb-hub,port=1", "-device", "usb-kbd,port=1.1",
             "-device", "usb-mouse,port=1.2", "-device", "usb-tablet,port=1.3"]
    q = Qemu(k, "usbfallos", extra)

    def aparatos(r):
        tras = r.split("Aparatos:", 1)
        if len(tras) < 2:
            return None
        return re.findall(r"\n +(\d+)  ([0-9a-f]{4}:[0-9a-f]{4})  ", tras[1].replace("\r", ""))

    try:
        q.espera("Hispa-ARM> ", 0, 30)
        time.sleep(1)
        r = q.texto()
        hay(r, "es un concentrador de 8 puertos; con algo: 1 2 3", "U-1/U-2: el concentrador con sus tres aparatos")
        hay(r, "USB: el aparato del puerto de concentrador 1 dice un paquete de 0 en el extremo 0 (no vale): se usa 8",
            "U-2: un paquete de 0 en el extremo 0 se cambia por 8 y se dice")
        hay(r, "Teclado USB:", "U-2: con el paquete de 8, el teclado se configura y se atiende")
        hay(r, "SET_CONFIGURATION 1 NO VA en el aparato 127 (0627:0001): no se ha podido configurar",
            "U-1: el que no acepta SET_CONFIGURATION: «no se ha podido configurar»")
        hay(r, "el aparato del puerto de concentrador 3 no se atiende: ya se han dado las 127 direcciones USB",
            "U-1: el que llega sin direcciones libres: se dice")
        desde = q.largo()
        ok, r = q.orden("usb", "errores de línea", tope=8)
        time.sleep(0.5)
        ap = aparatos(q.texto(desde))
        if ap is not None and [d for d, _ in ap] == ["125", "126"]:
            bien("U-1: «usb» lista solo el concentrador (125) y el teclado (126): ni el sin configurar ni un hueco fantasma")
        else:
            mal("U-1: «usb» lista %r" % (ap,))
        # enchufado en marcha, sin direcciones: tampoco ocupa sitio
        desde = q.largo()
        for p in (4, 5, 6):
            q.monitor("device_add usb-mouse,port=1.%d" % p)
        if q.espera("puerto de concentrador 6 no se atiende: ya se han dado las 127", desde, 15):
            bien("U-1: tres más enchufados en marcha, sin direcciones: se dicen")
        else:
            mal("U-1: los enchufados en marcha: %r" % q.texto(desde)[-300:])
        desde = q.largo()
        ok, r = q.orden("usb", "errores de línea", tope=8)
        time.sleep(0.5)
        ap = aparatos(q.texto(desde))
        if ap is not None and [d for d, _ in ap] == ["125", "126"] and not any(v == "0000:0000" for _, v in ap):
            bien("U-1: tras enchufarlos siguen los mismos dos aparatos (no se llenan los 16 huecos de fantasmas)")
        else:
            mal("U-1: tras enchufar sin direcciones, «usb» lista %r" % (ap,))
        if "EXCEPCI" in q.texto():
            mal("U-1/U-2: hay una excepción")
        else:
            bien("U-1/U-2: sin excepciones")
    finally:
        q.para()


def actualiza_todo():
    P = paquetes()
    actualiza_ciclo(P)
    actualiza_prueba(P)
    actualiza_cuelgue(P)
    actualiza_apagada(P)
    actualiza_vigreal()
    actualiza_auditoria(P)


def main():
    os.makedirs(OUT, exist_ok=True)
    k8 = os.path.join(OUT, "kernel8.img")
    if len(sys.argv) > 2 and sys.argv[2] == "actualiza":	# solo lo de la 0.0.7
        actualiza_todo()
        print("== %d bien, %d mal ==" % (BIEN, MAL), flush=True)
        return 0 if MAL == 0 else 1

    print("== 1. Arranque y órdenes (QEMU raspi3b, 640 x 480) ==", flush=True)
    q = Qemu(k8, "consola")
    try:
        if q.espera("Hispa-ARM> ", 0, 20):
            bien("sale el indicador «Hispa-ARM> »")
        else:
            mal("no sale el indicador")
        r = q.texto()
        hay(r, SALUDO, "saludo por la serie")
        hay(r, "Entró en EL2; ahora en EL1.", "baja de EL2 a EL1")
        hay(r, "Placa: Raspberry Pi 3 Model B", "modelo de la placa por el buzón")
        hay(r, "se lee de la mini-UART", "la consola es la mini-UART (la de la Pi 3B)")
        hay(r, "Frecuencia del ARM: estaba a", "pone la frecuencia")
        hay(r, "Pantalla: 640 x 480", "pantalla a 640 x 480 (la señal de QEMU)")
        hay(r, "Escriba «ayuda» para ver las órdenes.", "dice cómo seguir")
        # sin nada en el USB: el diario dice dónde se queda (y sale en la pantalla)
        hay(r, "USB: 8 conexión: NADA en 2 s (HPRT", "sin aparatos: el diario del USB dice que no hay conexión, con HPRT")
        hay(r, "USB: 4 intento B (", "sin aparatos: prueba el segundo intento (el PHY de otra forma)")
        hay(r, "USB: EL USB NO VA: nada en el puerto raíz", "sin aparatos: «EL USB NO VA» y el motivo")
        time.sleep(1)
        cap1 = q.captura("pantalla-arranque.png")

        ok, r = q.orden("ayuda", "salir")
        hay(r, "Órdenes de Hispa-ARM " + VERSION, "ayuda")
        for o in ("placa", "memoria", "hora", "temperatura", "frecuencia",
                  "pantalla", "led", "reinicia", "apaga", "eco", "red", "ping", "usb", "salir",
                  "mensaje", "mensajes", "diario"):
            hay(r, "\r\n  " + o, "la ayuda dice «%s»" % o)
        ok, r = q.orden("placa", "Serie:")
        hay(r, "Placa:        Raspberry Pi 3 Model B", "placa")
        hay(r, "Firmware:", "placa: el firmware")
        ok, r = q.orden("memoria", "libre")
        hay(r, "Memoria del ARM: ", "memoria")
        hay(r, "Hispa-ARM ocupa ", "memoria: lo que ocupa el núcleo")
        ok, r = q.orden("hora", "reloj con pila")
        if re.search(r"Encendido hace 00:00:\d\d \(\d+ s\); [1-9]\d* interrupciones", r):
            bien("hora (y hay interrupciones del temporizador)")
        else:
            mal("hora: «%s»" % r.strip()[:120])
        ok, r = q.orden("temperatura", "Alimentación:")
        hay(r, "Temperatura de la CPU:", "temperatura")
        ok, r = q.orden("frecuencia", "Puesta a la")
        hay(r, "Frecuencia del ARM:", "frecuencia")
        hay(r, "Puesta a la máxima", "frecuencia: a la máxima desde el arranque")
        ok, r = q.orden("frecuencia mínima", "Puesta a la")
        hay(r, "Puesta a la mínima", "frecuencia mínima")
        ok, r = q.orden("frecuencia MAXIMA", "Puesta a la")
        hay(r, "Puesta a la máxima", "frecuencia máxima (en mayúsculas y sin tilde)")
        ok, r = q.orden("pantalla", "Tamaño elegido")
        hay(r, "Pantalla: 640 x 480, 32 bits por punto", "pantalla")
        ok, r = q.orden("led apaga", "LED verde")
        hay(r, "LED verde de actividad: apagado.", "led apaga")
        ok, r = q.orden("led parpadea", "LED verde")
        hay(r, "LED verde de actividad: parpadea", "led parpadea")
        ok, r = q.orden("VERSIÓN", "Copyright")
        hay(r, SALUDO, "«VERSIÓN» (mayúsculas y tilde)")
        ok, r = q.orden("xyzzy", "ayuda")
        hay(r, "No conozco la orden «xyzzy»", "una orden que no existe")

        print("  -- la edición de la línea --", flush=True)
        ok, r = q.orden("hra\x1b[D\x1b[Do", "reloj con pila")
        hay(r, "Encendido hace", "flecha izquierda: «hra» ← ← «o» = «hora»")
        ok, r = q.orden("horx\x7fa", "reloj con pila")
        hay(r, "Encendido hace", "retroceso: «horx» ⌫ «a» = «hora»")
        ok, r = q.orden("hoxra\x1b[D\x1b[D\x1b[D\x1b[3~", "reloj con pila")
        hay(r, "Encendido hace", "Supr: «hoxra» ← ← ← Supr = «hora»")
        ok, r = q.orden("hzz\x1b[D\x1b[D\x1b[C\x1b[Cx\x08\x08\x08ora", "reloj con pila")
        hay(r, "Encendido hace", "flecha derecha y retroceso con 0x08")
        ok, r = q.orden("basura\x15hora", "reloj con pila")
        hay(r, "Encendido hace", "Ctrl+U borra la línea")
        ok, r = q.orden("\x1b[A", "reloj con pila")
        hay(r, "Encendido hace", "historial: flecha arriba repite «hora»")
        ok, r = q.orden("\x1b[A\x1b[A\x1b[A", "Copyright")
        hay(r, "Hispa-ARM %s «de pruebas»" % VERSION, "historial: tres arriba = «VERSIÓN»")
        ok, r = q.orden("\x1b[A" * 6 + "\x1b[B", "LED verde")
        hay(r, "LED verde de actividad: parpadea", "historial: arriba y abajo = «led parpadea»")
        ok, r = q.orden("\x1bOA", "LED verde")
        hay(r, "LED verde de actividad: parpadea", "flechas en modo aplicación (ESC O A)")
        ok, r = q.orden("tempe\t", "Alimentación:")
        hay(r, "Temperatura de la CPU:", "Tab completa «tempe» → «temperatura»")
        ok, r = q.orden("ra\x1b[Hho\x1b[F", "reloj con pila")
        # «ra», Inicio, «ho» delante, Fin: «hora»
        hay(r, "Encendido hace", "Inicio y Fin (ESC [ H, ESC [ F)")

        print("  -- el teclado español por la serie (UTF-8) --", flush=True)
        ok, r = q.orden("eco ñ á é í ó ú ü ¿ ¡ € @ \\ Ñ ç º ª", "octetos")
        hay(r, "ñ á é í ó ú ü ¿ ¡ € @ \\ Ñ ç º ª", "eco devuelve las letras tal cual")
        for cp, l in (("00F1", "ñ"), ("00E1", "á"), ("00BF", "¿"), ("00A1", "¡"),
                      ("20AC", "€"), ("0040", "@"), ("005C", "\\"), ("00D1", "Ñ"),
                      ("00E7", "ç")):
            hay(r, "U+" + cp, "la serie trae «%s» (U+%s)" % (l, cp))
        hay(r, "(31 letras, 46 octetos)", "eco cuenta letras y octetos")
        ok, r = q.orden("eco añ\x7f\x7fño", "octetos")
        hay(r, "\r\nño\r\n", "retroceso sobre la ñ (borra la letra entera)")
        ok, r = q.orden("eco ¿qué\x1b[D\x1b[D\x1b[Dxx", "octetos")
        hay(r, "¿xxqué", "flechas sobre letras con tilde: «¿qué» ← ← ← «xx» = «¿xxqué»")
        ok, r = q.orden(b"eco \xff\xfe\xc3 malo", "octetos")
        hay(r, "\r\nmalo\r\n", "lo que no es UTF-8 se descarta")
        # A-1 de la etapa 1 (0.0.8): la línea más larga en octetos, 66 letras
        # de 4 (264 y el cero: los 265 del búfer de a_utf8, justos); la 67.ª
        # no cabe (campana). La orden no existe, pero contesta con ella
        # entera hasta donde cabe en la respuesta, y todo sigue igual.
        cara = "\U0001F600"
        ok, r = q.orden(cara * 67, "ayuda", tope=20)
        m = re.search("No conozco la orden «(%s+)" % cara, r)
        if m and len(m.group(1)) >= 50 and "\a" in r:
            bien("A-1: 66 letras de 4 octetos (la 67.ª, campana): contesta con ellas (%d en la respuesta)" % len(m.group(1)))
        else:
            mal("A-1: la línea de 66 letras de 4 octetos: %r" % r[-200:])
        ok, r = q.orden("\x1b[A", "ayuda", tope=20)
        hay(r, "No conozco la orden «" + cara * 50, "A-1: el historial la devuelve entera (flecha arriba)")
        ok, r = q.orden("hora", "reloj con pila")
        hay(r, "Encendido hace", "A-1: tras la línea de 264 octetos, la consola sigue bien")

        print("  -- mensajes y diario en la consola de la pantalla (0.0.6) --", flush=True)
        ok, r = q.orden("mensajes", "mensaje <texto>")
        hay(r, "No hay mensajes.", "«mensajes» sin ninguno")
        ok, r = q.orden("mensaje", "Escriba")
        hay(r, "Escriba «mensaje» y el texto", "«mensaje» sin texto dice cómo")
        ok, r = q.orden("msg  Hola   ¿Qué TAL?  ", "Guardado")
        hay(r, "no hay nadie en la consola remota", "«msg» (alias) sin nadie en la red: se guarda")
        ok, r = q.orden("MENSAJES", "Hola")
        hay(r, "pantalla             Hola   ¿Qué TAL?", "«mensajes»: el de la pantalla, con sus mayúsculas, tildes y espacios")
        ok, r = q.orden("diario 6", "TAL")
        time.sleep(0.3)
        r = q.texto(q.largo() - 1500)
        hay(r, "Diario de la consola de la pantalla (las 6 últimas", "«diario 6»")
        hay(r, "  Hispa-ARM> msg  Hola   ¿Qué TAL?", "el diario guarda lo escrito")
        hay(r, "Guardado: no hay nadie", "el diario guarda lo contestado")
        ok, r = q.orden("diario 3", "caben 200")
        time.sleep(0.3)
        if re.search(r"hace \d\d:\d\d:\d\d  Diario de la consola", q.texto(q.largo() - 800)):
            mal("el diario se apunta a sí mismo")
        else:
            bien("el diario no se apunta a sí mismo")
        ok, r = q.orden("diario x", "Escriba")
        hay(r, "Escriba «diario» o «diario N»", "«diario x»: dice cómo")

        time.sleep(1.5)
        cap2 = q.captura("pantalla-consola.png")
        a, b = png(cap1), png(cap2)
        if a and b:
            w, h, fa = a
            _, _, fb = b
            # la zona de la consola: el último tercio de la pantalla
            dif = sum(1 for y in range(h * 2 // 3, h - 24) if fa[y] != fb[y])
            if dif > 40:
                bien("la zona de la consola en pantalla cambia con las órdenes (%d filas)" % dif)
            else:
                mal("la zona de la consola no cambia (%d filas)" % dif)
        else:
            mal("no hay capturas de la pantalla")

        ok, r = q.orden("apaga", "desenchufar")
        hay(r, "ya se puede desenchufar", "apaga")
        time.sleep(1)
        q.captura("pantalla-apagada.png")
        if q.p.poll() is None:
            bien("tras «apaga» la placa sigue quieta (sin reiniciar ni fallar)")
        else:
            mal("tras «apaga» QEMU se ha cerrado")
        desde = q.largo()
        q.teclea("hora\r")
        time.sleep(1.5)
        if "Encendido" not in q.texto(desde):
            bien("tras «apaga» ya no contesta")
        else:
            mal("tras «apaga» sigue contestando")
        todo = q.texto()
        if "EXCEPCI" in todo:
            mal("salió una EXCEPCIÓN")
        else:
            bien("sin excepciones")
    finally:
        q.para()
    try:
        with open(q.pl011, "rb") as f:
            pl = f.read().decode("utf-8", "replace")
        hay(pl, "Escriba «ayuda» para ver las órdenes.", "lo mismo sale también por la PL011")
    except OSError:
        mal("no hay salida de la PL011")

    print("== 2. Pantalla grande (1920 x 1080) ==", flush=True)
    q = Qemu(k8, "1080", ["-global", "bcm2835-fb.xres=1920", "-global", "bcm2835-fb.yres=1080"])
    try:
        q.espera("Hispa-ARM> ", 0, 20)
        r = q.texto()
        hay(r, "Señal HDMI: 1920 x 1080.", "la señal HDMI que da el firmware")
        hay(r, "Pantalla: 1920 x 1080", "el framebuffer a la resolución de la señal")
        ok, r = q.orden("pantalla", "Tamaño elegido")
        hay(r, "Tamaño elegido: 1920 x 1080 (la señal HDMI)", "orden pantalla a 1920 x 1080")
        ok, r = q.orden("ayuda", "apaga")
        time.sleep(1)
        c1 = q.captura("pantalla-1080-1.png")
        time.sleep(2)
        c2 = q.captura("pantalla-1080-2.png")
        a, b = png(c1), png(c2)
        if a and a[0] == 1920 and a[1] == 1080:
            bien("captura de 1920 x 1080")
        else:
            mal("la captura no es de 1920 x 1080")
        if a and b and a[2] != b[2]:
            bien("la pantalla cambia en 2 s (el reloj avanza)")
        else:
            mal("la pantalla no cambia")
    finally:
        q.para()

    print("== 3. «reinicia» (el vigilante) ==", flush=True)
    q = Qemu(k8, "reinicia")
    try:
        q.espera("Hispa-ARM> ", 0, 20)
        desde = q.largo()
        q.teclea("reinicia\r")
        try:
            q.p.wait(8)
            bien("la placa se reinicia (QEMU, con -no-reboot, se cierra)")
        except subprocess.TimeoutExpired:
            mal("no se ha reiniciado en 8 s")
        q.hilo.join(2)
        hay(q.texto(desde), "Reiniciando la placa", "reinicia lo dice antes")
    finally:
        q.para()

    print("== 4. Vector de excepción (kernel8-excepcion.img) ==", flush=True)
    ke = os.path.join(OUT, "kernel8-excepcion.img")
    if os.path.exists(ke):
        q = Qemu(ke, "excepcion")
        try:
            q.espera("Clase 0x", 0, 15)
            time.sleep(1)
            q.captura("pantalla-excepcion.png")
            r = q.texto()
        finally:
            q.para()
        hay(r, "Prueba: leo de una dirección que no existe", "la prueba provoca el fallo")
        hay(r, "EXCEPCIÓN síncrona del mismo nivel (EL1) con su pila", "tipo de la excepción")
        hay(r, "Clase 0x25: aborto de datos (mismo nivel)", "clase de ESR en español")
        hay(r, "Dirección de memoria (FAR):        0xffff000000000000", "dirección que falló (FAR)")
        hay(r, "Dirección de la instrucción (ELR): 0x00000000000", "dirección de la instrucción (ELR)")
    else:
        mal("falta kernel8-excepcion.img (make prueba-excepcion)")

    red_slirp(k8)
    red_sin_clave(k8)
    red_lan_de_pega(k8)
    red_en_caliente(k8)
    red_atasco(k8)
    usb_fallos()
    actualiza_todo()

    print("== %d bien, %d mal ==" % (BIEN, MAL), flush=True)
    return 0 if MAL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
