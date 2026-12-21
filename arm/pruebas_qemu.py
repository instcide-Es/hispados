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
import subprocess
import sys
import threading
import time
import zlib

AQUI = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else "construido"
if not os.path.isabs(OUT):
    OUT = os.path.join(AQUI, OUT)
QEMU = os.environ.get("QEMU", "qemu-system-aarch64")
with open(os.path.join(AQUI, "hispa.h"), encoding="utf-8") as _f:
    _h = _f.read()
VERSION = re.search(r'#define HISPA_ARM_VERSION "(.*)"', _h).group(1)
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
    def __init__(self, imagen, nombre, extra=()):
        self.nombre = nombre
        self.sock = os.path.join(OUT, "qemu-mon-%s.%d" % (nombre, os.getpid()))
        try:
            os.unlink(self.sock)
        except FileNotFoundError:
            pass
        self.pl011 = os.path.join(OUT, "serie-pl011-%s.txt" % nombre)
        orden = ["timeout", "-k", "5", "240", QEMU, "-M", "raspi3b",
                 "-kernel", imagen, "-display", "none",
                 "-serial", "file:" + self.pl011, "-serial", "stdio",
                 "-monitor", "unix:%s,server,nowait" % self.sock,
                 "-no-reboot"] + list(extra)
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
    ok, r = q.orden("eco " + CLAVE, "octetos")          # Carlos teclea la clave en la pantalla
    ok, r = q.orden("mensaje Hola Claude, ¿me lees? ñ €", "Guardado")
    hay(r, "no hay nadie en la consola remota", "mensaje de la pantalla sin nadie: guardado")
    s = conecta()
    lee_hasta(s, "Clave: ")
    s.sendall((CLAVE + "\r\n").encode())
    b = lee_indicador(s)
    hay(b, "Hay 1 mensaje de la pantalla sin leer: escriba «mensajes».", "al entrar: los mensajes sin leer")
    s.sendall(b"mensajes\r\n")
    b = lee_hasta(s, "lees? ñ €").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "pantalla             Hola Claude, ¿me lees? ñ €", "remota: «mensajes» trae el de la pantalla")

    time.sleep(0.5)
    cap_a = q.captura("pantalla-antes-mensaje.png")
    desde = q.largo()
    # con un control C1 (U+0085) en medio, que no debe llegar a la pantalla
    s.sendall("mensaje ¿Me ves, Carlos? Soy\u0085 yo: ñ €\r\n".encode())
    b = lee_hasta(s, "guardado").decode("utf-8", "replace") + lee_indicador(s, 2)
    hay(b, "Mensaje puesto en la pantalla de la Pi", "remota: «mensaje» dice que ha salido en la pantalla")
    q.espera("para contestar", desde, 5)
    r = q.texto(desde)
    hay(r, "MENSAJE DE CLAUDE (10.0.2.2)", "pantalla: el recuadro «MENSAJE DE CLAUDE (IP)»")
    hay(r, "¿Me ves, Carlos? Soy yo: ñ €", "pantalla: el texto del mensaje, sin el control C1")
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
    hay(b, "Hispa-ARM> mensaje Sí, te veo: ¡olé! ñ €", "diario: lo que escribió Carlos")
    hay(b, "Mensaje de Claude (10.0.2.2): ¿Me ves, Carlos? Soy yo: ñ €", "diario: el mensaje de Claude")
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
        r = syn("100.96.111.118", 2323, 40003)
        if r and r[47] & 0x04:
            bien("SYN desde 100.96.111.118 (no es de la red local): RST")
        else:
            mal("desde 100.96.x no da RST")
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


def main():
    os.makedirs(OUT, exist_ok=True)
    k8 = os.path.join(OUT, "kernel8.img")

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

    print("== %d bien, %d mal ==" % (BIEN, MAL), flush=True)
    return 0 if MAL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
