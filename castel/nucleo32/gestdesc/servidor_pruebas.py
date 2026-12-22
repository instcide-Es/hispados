#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo32/gestdesc/servidor_pruebas.py CARPETA

(GESTOR, 22/12/2026) El servidor HTTP de prueba del gestor de descargas de
Hispa-Pentium (GESTDESC.BIN), para castel/pruebas_gestor.sh, sin internet.
Escucha en 127.0.0.1 (desde QEMU con «-netdev user», 10.0.2.2), con un hilo
por pedido (se baja más de una a la vez), y deja el puerto en
CARPETA/puertos («http=...»). Apunta cada pedido en CARPETA/pedidos.txt (una
línea: el camino, lo que pide Range, lo que ha mandado, cuánto ha tardado y
cómo ha acabado) y deja en CARPETA una copia de cada archivo (para compararlo
con lo bajado) y sus huellas en CARPETA/huellas.txt.

Lo que sirve (todos con «Accept-Ranges: bytes», su ETag, y Range bytes=N-):
  /grande.bin    6 MB a unos 400 KB/s (para verlo bajar y pausarlo)
  /lento.bin     3 MB a unos 100 KB/s (para cerrar el gestor a mitad y seguir)
  /mediano.bin   1,5 MB sin freno (para el límite de velocidad del gestor)
  /corte.bin     2 MB: el primer pedido entero se corta a los 600 KB (cierra
                 la conexión): DESCARGA sigue con Range
  /chico.txt     un texto pequeño (con su huella SHA-256 buena)
  /otro.txt      otro (se pega con una huella mala)
  /prog.exe      un programa de Windows de mentira (empieza por MZ)
  /eicar.com     el archivo de prueba de los antivirus (Escudo lo aparta)
  /redir         302 a «sub/destino.txt» (relativa), que manda
                 Content-Disposition con «Final del servidor.txt»
  /nohay         404
  /navgrande.bin 2 MB (lo grande del Navegador, con MotorDesde=1: al gestor)
  /pagina.html   una página que es entera un enlace a /navgrande.bin
"""
import hashlib
import http.server
import os
import random
import socketserver
import sys
import threading
import time

CARPETA = sys.argv[1]
os.makedirs(CARPETA, exist_ok=True)
azar = random.Random(20261222)


def datos(n):
    return azar.randbytes(n)


ARCHIVOS = {
    '/grande.bin': (datos(6 * 1024 * 1024), 400 * 1024, 'application/octet-stream'),
    '/lento.bin': (datos(3 * 1024 * 1024), 100 * 1024, 'application/octet-stream'),
    '/mediano.bin': (datos(1536 * 1024), 0, 'application/octet-stream'),
    '/corte.bin': (datos(2 * 1024 * 1024), 0, 'application/octet-stream'),
    '/navgrande.bin': (datos(2 * 1024 * 1024), 600 * 1024, 'application/octet-stream'),
    '/chico.txt': (('Hola desde el servidor de pruebas del gestor de descargas.\r\n' * 40).encode(), 0, 'text/plain'),
    '/otro.txt': (('Otro texto, que se pega con una huella que no es la suya.\r\n' * 30).encode(), 0, 'text/plain'),
    '/prog.exe': (b'MZ' + b'\x90' * 4000, 0, 'application/octet-stream'),
    # (el archivo de prueba de los antivirus, EICAR: Escudo lo reconoce sin firmas)
    '/eicar.com': (b'X5O!P%@AP[4\\PZX54(P^)7CC)7}$EICAR-STANDARD-ANTIVIRUS-TEST-FILE!$H+H*', 0, 'application/octet-stream'),
    '/sub/destino.txt': ('Lo de la redirección, con el nombre que da el servidor.\r\n'.encode() * 10, 0, 'text/plain'),
}
PAGINA = (b'<!DOCTYPE html><html><head><meta charset="utf-8"><title>Gestor</title></head>'
          b'<body style="margin:0"><a href="/navgrande.bin" style="display:block;width:100%;height:3000px;'
          b'background:#2060c0;color:#fff;font-size:40px">Bajar lo grande</a></body></html>')
cortado = set()
cerrojo = threading.Lock()

with open(os.path.join(CARPETA, 'huellas.txt'), 'w') as f:
    for camino, (d, _, _) in ARCHIVOS.items():
        nombre = camino.rsplit('/', 1)[1]
        with open(os.path.join(CARPETA, nombre), 'wb') as g:
            g.write(d)
        f.write('%s %s\n' % (nombre, hashlib.sha256(d).hexdigest()))


def apunta(t):
    with cerrojo:
        with open(os.path.join(CARPETA, 'pedidos.txt'), 'a') as f:
            f.write(t + '\n')


class Servidor(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True


class Pedido(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def do_GET(self):
        t0 = time.time()
        camino = self.path.split('?', 1)[0]
        rango = self.headers.get('Range', '')
        enviado = 0
        fin = 'bien'
        try:
            if camino == '/pagina.html':
                self.send_response(200)
                self.send_header('Content-Type', 'text/html; charset=utf-8')
                self.send_header('Content-Length', str(len(PAGINA)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(PAGINA)
                enviado = len(PAGINA)
            elif camino == '/redir':
                self.send_response(302)
                self.send_header('Location', 'sub/destino.txt')
                self.send_header('Content-Length', '0')
                self.send_header('Connection', 'close')
                self.end_headers()
            elif camino in ARCHIVOS:
                d, ritmo, tipo = ARCHIVOS[camino]
                desde = 0
                if rango.startswith('bytes=') and rango[6:].split('-')[0].isdigit():
                    desde = int(rango[6:].split('-')[0])
                if desde >= len(d):
                    self.send_response(416)
                    self.send_header('Content-Length', '0')
                    self.send_header('Connection', 'close')
                    self.end_headers()
                    fin = '416'
                    return
                self.send_response(206 if desde else 200)
                self.send_header('Content-Type', tipo)
                self.send_header('Accept-Ranges', 'bytes')
                self.send_header('ETag', '"%s"' % hashlib.sha256(d).hexdigest()[:16])
                self.send_header('Content-Length', str(len(d) - desde))
                if desde:
                    self.send_header('Content-Range', 'bytes %d-%d/%d' % (desde, len(d) - 1, len(d)))
                if camino == '/sub/destino.txt':
                    self.send_header('Content-Disposition', 'attachment; filename="Final del servidor.txt"')
                self.send_header('Connection', 'close')
                self.end_headers()
                corta = camino == '/corte.bin' and not desde and camino not in cortado
                if corta:
                    cortado.add(camino)
                trozo = 16384
                i = desde
                while i < len(d):
                    n = min(trozo, len(d) - i)
                    if corta and i + n > 600 * 1024:
                        n = 600 * 1024 - i
                        if n > 0:
                            self.wfile.write(d[i:i + n])
                            enviado += n
                        fin = 'cortado'
                        self.wfile.flush()
                        self.connection.shutdown(2)
                        return
                    self.wfile.write(d[i:i + n])
                    enviado += n
                    i += n
                    if ritmo:
                        time.sleep(n / ritmo)
            else:
                cuerpo = b'No existe'
                self.send_response(404)
                self.send_header('Content-Type', 'text/plain')
                self.send_header('Content-Length', str(len(cuerpo)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(cuerpo)
                fin = '404'
        except (BrokenPipeError, ConnectionResetError, OSError):
            fin = 'cortado-por-el-otro'
        finally:
            apunta('%s range=%s enviado=%d t=%.2f %s' % (camino, rango or '-', enviado, time.time() - t0, fin))


s = Servidor(('127.0.0.1', 0), Pedido)
with open(os.path.join(CARPETA, 'puertos.tmp'), 'w') as f:
    f.write('http=%d\n' % s.server_address[1])
os.rename(os.path.join(CARPETA, 'puertos.tmp'), os.path.join(CARPETA, 'puertos'))
s.serve_forever()
