#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/servidor.py - Hispa-64, etapa 12: el servidor
# de prueba de ACTUALIZAR (el actualiza.hispados.es/64/ de mentira), en el
# anfitrión (solo la biblioteca estándar de Python 3):
#   servidor.py PUERTO CARPETA [--corta ARCHIVO OCTETOS]
# HTTP/1.1 con los archivos de CARPETA: ETag y Last-Modified, Range
# («bytes=N-» y «bytes=N-M»: 206 con Content-Range; 416 si no cabe) e
# If-Range (si no casa con la ETag o la fecha, el archivo entero: 200). Con
# --corta, la primera vez que se pide ARCHIVO se manda la cabecera entera y
# solo OCTETOS octetos, y se cierra la conexión (la descarga cortada). Dice
# cada petición por la salida («GET /ARCHIVO rango=... si=... -> 206 ...»).
# PUERTO 0: el que dé el sistema; escribe «listo PUERTO» y se para solo a
# los 900 s.
import email.utils
import hashlib
import os
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

corta = {}


def main(a):
    puerto, carpeta = int(a[1]), a[2]
    if len(a) > 5 and a[3] == '--corta':
        corta[a[4]] = int(a[5])

    class H(BaseHTTPRequestHandler):
        protocol_version = 'HTTP/1.1'

        def log_message(self, *x):
            pass

        def dice(self, t):
            print(t, flush=True)

        def do_GET(self):
            # (la carpeta de la dirección no importa: /64/CATALOGO.TXT es CATALOGO.TXT)
            n = os.path.basename(self.path.split('?')[0])
            r = os.path.join(carpeta, n)
            rango = self.headers.get('Range', '')
            si = self.headers.get('If-Range', '')
            if not n or n.startswith('.') or not os.path.isfile(r):
                self.dice('GET /%s -> 404' % n)
                self.send_response(404)
                self.send_header('Content-Length', '0')
                self.end_headers()
                return
            d = open(r, 'rb').read()
            st = os.stat(r)
            etag = '"%s"' % hashlib.sha1(d).hexdigest()[:16]
            fecha = email.utils.formatdate(st.st_mtime, usegmt=True)
            ini, fin = 0, len(d) - 1
            codigo = 200
            if rango.startswith('bytes=') and (not si or si in (etag, fecha)):
                x, _, y = rango[6:].partition('-')
                ini = int(x or 0)
                fin = int(y) if y else len(d) - 1
                codigo = 206
                if ini >= len(d):
                    self.dice('GET /%s rango=%s si=%s -> 416' % (n, rango, si))
                    self.send_response(416)
                    self.send_header('Content-Range', 'bytes */%d' % len(d))
                    self.send_header('Content-Length', '0')
                    self.end_headers()
                    return
            cuerpo = d[ini:fin + 1]
            manda = len(cuerpo)
            if n in corta:
                manda = min(manda, corta.pop(n))
            self.dice('GET /%s rango=%s si=%s -> %d (%d octetos de %d%s)' % (n, rango or '-', si or '-', codigo, manda, len(cuerpo),
                                                                              '; CORTADA' if manda < len(cuerpo) else ''))
            self.send_response(codigo)
            self.send_header('Content-Length', str(len(cuerpo)))
            self.send_header('ETag', etag)
            self.send_header('Last-Modified', fecha)
            self.send_header('Accept-Ranges', 'bytes')
            if codigo == 206:
                self.send_header('Content-Range', 'bytes %d-%d/%d' % (ini, fin, len(d)))
            self.end_headers()
            self.wfile.write(cuerpo[:manda])
            self.wfile.flush()
            if manda < len(cuerpo):
                self.close_connection = True
                try:
                    self.connection.shutdown(2)
                except OSError:
                    pass

    s = ThreadingHTTPServer(('127.0.0.1', puerto), H)
    print('listo %d' % s.server_address[1], flush=True)
    t = threading.Timer(900, lambda: os._exit(0))
    t.daemon = True
    t.start()
    s.serve_forever()


main(sys.argv)
