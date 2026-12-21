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
#  4) el núcleo de prueba de la excepción (kernel8-excepcion.img).
#
# Cada QEMU va en su propia sesión (setsid) con «timeout», y al acabar se
# mata su grupo entero (kill -- -PGID): nunca nada de más arriba.
#
#   python3 -I pruebas_qemu.py [carpeta]        (por omisión, construido/)
import os
import re
import signal
import socket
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
        orden = ["timeout", "-k", "5", "180", QEMU, "-M", "raspi3b",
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
        hay(r, "Hispa-ARM 0.0.2 «de pruebas» (etapa 1: la consola)", "saludo por la serie")
        hay(r, "Entró en EL2; ahora en EL1.", "baja de EL2 a EL1")
        hay(r, "Placa: Raspberry Pi 3 Model B", "modelo de la placa por el buzón")
        hay(r, "se lee de la mini-UART", "la consola es la mini-UART (la de la Pi 3B)")
        hay(r, "Frecuencia del ARM: estaba a", "pone la frecuencia")
        hay(r, "Pantalla: 640 x 480", "pantalla a 640 x 480 (la señal de QEMU)")
        hay(r, "Escriba «ayuda» para ver las órdenes.", "dice cómo seguir")
        time.sleep(1)
        cap1 = q.captura("pantalla-arranque.png")

        ok, r = q.orden("ayuda", "apaga")
        hay(r, "Órdenes de Hispa-ARM 0.0.2", "ayuda")
        for o in ("placa", "memoria", "hora", "temperatura", "frecuencia",
                  "pantalla", "led", "reinicia", "apaga", "eco"):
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
        hay(r, "Hispa-ARM 0.0.2 «de pruebas» (etapa 1: la consola)", "«VERSIÓN» (mayúsculas y tilde)")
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
        hay(r, "Hispa-ARM 0.0.2 «de pruebas»", "historial: tres arriba = «VERSIÓN»")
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

    print("== %d bien, %d mal ==" % (BIEN, MAL), flush=True)
    return 0 if MAL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
