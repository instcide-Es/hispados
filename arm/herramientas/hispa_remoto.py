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
#
# En modo interactivo, los mensajes que se escriben en la pantalla de la Pi
# («mensaje …») salen al momento en un recuadro, con un pitido.
#
# En lote, escribe lo que contesta cada orden (sin el eco ni el indicador) y
# sale con 0 si todo fue bien, 2 si la clave no vale, 3 si no se puede
# conectar o se corta.
import argparse
import os
import re
import select
import socket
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
    a = p.parse_args()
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
