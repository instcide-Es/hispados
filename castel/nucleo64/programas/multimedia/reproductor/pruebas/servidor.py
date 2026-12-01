#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# servidor.py PUERTO CARPETA - las pruebas del Reproductor de Hispa-64: una
# emisora y un podcast de mentira en 127.0.0.1 (solo para las pruebas del
# anfitrión), con lo que hace haz_pruebas.py en CARPETA:
#   /mp3        una emisora MP3 (escala.mp3 en bucle, al doble de su paso),
#               con «icy-metaint» y «StreamTitle» si se pide «Icy-MetaData: 1»
#   /ogg        una emisora Ogg Vorbis (escala.ogg en bucle: un flujo lógico
#               detrás de otro, como las de verdad al cambiar de canción)
#   /emisora.pls  una lista .PLS que lleva a /mp3
#   /rss.xml    un podcast con dos episodios (con entidades y CDATA)
#   /ep1.mp3, /ep2.mp3  los episodios (escala.mp3 y seno_a.mp3), con su largo
#   lo demás    404
# Se para con una señal (quien lo lanza lo hace con setsid y kill -- -PGID).
import os, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PUERTO = int(sys.argv[1])
D = sys.argv[2]
URL = 'http://127.0.0.1:%d' % PUERTO
TITULO = 'Hispa-64 – la escala de ñandú'.encode('utf-8')

RSS = ('<?xml version="1.0" encoding="UTF-8"?>\n'
       '<rss version="2.0" xmlns:itunes="http://www.itunes.com/dtds/podcast-1.0.dtd"><channel>\n'
       '<title>Podcast de prueba &amp; tonos</title><link>%s</link>\n'
       '<item><title><![CDATA[Episodio 1: la escala]]></title><pubDate>Mon, 30 Nov 2026 10:00:00 +0100</pubDate>'
       '<itunes:duration>00:00:10</itunes:duration><enclosure url="%s/ep1.mp3" length="1" type="audio/mpeg"/></item>\n'
       '<item><title>Episodio 2: el seno &#233;l solo</title><pubDate>Sun, 29 Nov 2026 09:00:00 +0100</pubDate>'
       '<itunes:duration>6</itunes:duration><enclosure type="audio/mpeg" url="%s/ep2.mp3" length="1"/></item>\n'
       '</channel></rss>\n') % (URL, URL, URL)


class Manejador(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.0'

    def log_message(self, *a):
        pass

    def emisora(self, archivo, tipo):
        datos = open(os.path.join(D, archivo), 'rb').read()
        icy = self.headers.get('Icy-MetaData') == '1'
        metaint = 8192
        self.send_response(200)
        self.send_header('Content-Type', tipo)
        self.send_header('icy-name', 'Emisora de prueba')
        self.send_header('icy-br', '192')
        if icy:
            self.send_header('icy-metaint', str(metaint))
        self.end_headers()
        meta = b"StreamTitle='" + TITULO + b"';"
        meta += b'\0' * ((16 - len(meta) % 16) % 16)
        hasta = metaint
        t0 = time.time()
        enviado = 0
        try:
            for _ in range(6):
                p = 0
                while p < len(datos):
                    k = min(4096, len(datos) - p, hasta if icy else 4096)
                    self.wfile.write(datos[p:p + k])
                    p += k
                    enviado += k
                    if icy:
                        hasta -= k
                        if hasta == 0:
                            self.wfile.write(bytes([len(meta) // 16]) + meta)
                            hasta = metaint
                    # al doble de su paso (unos 48 KB/s)
                    espera = enviado / 48000.0 - (time.time() - t0)
                    if espera > 0:
                        time.sleep(espera)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def do_GET(self):
        r = self.path.split('?')[0]
        if r == '/mp3':
            return self.emisora('escala.mp3', 'audio/mpeg')
        if r == '/ogg':
            return self.emisora('escala.ogg', 'application/ogg')
        if r == '/emisora.pls':
            c = ('[playlist]\nFile1=%s/mp3\nTitle1=De prueba\nNumberOfEntries=1\nVersion=2\n' % URL).encode()
            tipo = 'audio/x-scpls'
        elif r == '/rss.xml':
            c = RSS.encode('utf-8')
            tipo = 'application/rss+xml'
        elif r in ('/ep1.mp3', '/ep2.mp3'):
            c = open(os.path.join(D, 'escala.mp3' if r == '/ep1.mp3' else 'seno_a.mp3'), 'rb').read()
            tipo = 'audio/mpeg'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', tipo)
        self.send_header('Content-Length', str(len(c)))
        self.end_headers()
        self.wfile.write(c)


ThreadingHTTPServer(('127.0.0.1', PUERTO), Manejador).serve_forever()
