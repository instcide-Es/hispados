#!/usr/bin/env python3
# Hispa-DOS - (COPIAR-CD) un servidor de CDDB (CDDBP, el protocolo de
# gnudb.org por TCP) de mentira, para las pruebas de «Copiar el CD» sin
# salir a Internet. Contesta «cddb hello», «proto», «cddb query» y «cddb read»
# con un disco: el de --disco («Artista / Disco|Año|Género|T1|T2|...»).
# Comprueba el identificador que manda el Reproductor: lo calcula otra vez
# con las posiciones de la consulta (el algoritmo de FreeDB) y apunta en el
# registro «discid bien» o «discid MAL».
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Uso: cddb_falso.py --puerto N --disco "..." [--registro ARCHIVO]
#      cddb_falso.py --stdio --disco "..." [--registro ARCHIVO]
#   (con --stdio, una sola conversación por la entrada y la salida: para el
#   «guestfwd=...-cmd:» de la red de QEMU, que lo lanza en cada conexión)
import argparse
import socketserver
import sys
import time


def discid(offsets, segundos):
    def cifras(n):
        return sum(int(c) for c in str(n))
    n = sum(cifras(o // 75) for o in offsets)
    t = segundos - offsets[0] // 75
    return ((n % 255) << 24) | (t << 8) | len(offsets)


class Sesion(socketserver.StreamRequestHandler):
    def manda(self, t):
        if getattr(self, 'stdio', False):
            sys.stdout.buffer.write((t + '\r\n').encode('utf-8'))
            sys.stdout.buffer.flush()
            return
        self.wfile.write((t + '\r\n').encode('utf-8'))

    def handle(self):
        reg = self.server.reg
        partes = self.server.disco.split('|')
        dtitulo, anyo, genero, titulos = partes[0], partes[1], partes[2], partes[3:]
        self.manda('201 cddb_falso CDDBP server v1.0 ready')
        ident = None
        for lin in self.rfile:
            lin = lin.decode('utf-8', 'replace').strip()
            reg('<- ' + lin)
            p = lin.split()
            if not p:
                continue
            if p[0] == 'quit':
                self.manda('230 Bye')
                return
            if p[:2] == ['cddb', 'hello']:
                self.manda('200 Hello and welcome %s@%s' % (p[2], p[3]))
            elif p[0] == 'proto':
                self.manda('201 OK, CDDB protocol level now: %s' % p[1])
            elif p[:2] == ['cddb', 'query']:
                ident = p[2]
                n = int(p[3])
                offs = [int(x) for x in p[4:4 + n]]
                seg = int(p[4 + n])
                bueno = '%08x' % discid(offs, seg)
                reg('discid %s (%s calculado aquí)' % ('bien' if bueno == ident else 'MAL', bueno))
                self.manda('200 misc %s %s' % (ident, dtitulo))
            elif p[:2] == ['cddb', 'read']:
                self.manda('210 %s %s CD database entry follows' % (p[2], p[3]))
                self.manda('# xmcd')
                self.manda('DISCID=%s' % p[3])
                # (el título largo, partido en dos líneas: como lo hace gnudb)
                self.manda('DTITLE=%s' % dtitulo[:10])
                self.manda('DTITLE=%s' % dtitulo[10:])
                self.manda('DYEAR=%s' % anyo)
                self.manda('DGENRE=%s' % genero)
                for i, t in enumerate(titulos):
                    self.manda('TTITLE%d=%s' % (i, t))
                self.manda('EXTD=')
                self.manda('.')
            else:
                self.manda('500 Unrecognized command')


class Servidor(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main():
    a = argparse.ArgumentParser()
    a.add_argument('--puerto', type=int)
    a.add_argument('--stdio', action='store_true')
    a.add_argument('--disco', required=True)
    a.add_argument('--registro')
    o = a.parse_args()
    f = open(o.registro, 'a', buffering=1) if o.registro else sys.stderr

    def reg(t):
        f.write('%.2f %s\n' % (time.monotonic(), t))
    if o.stdio:
        class Falso:
            pass
        h = Sesion.__new__(Sesion)
        h.stdio = True
        h.rfile = sys.stdin.buffer
        h.server = Falso()
        h.server.disco = o.disco
        h.server.reg = reg
        reg('cddb_falso: por la entrada y la salida')
        h.handle()
        return
    s = Servidor(('0.0.0.0', o.puerto), Sesion)
    s.disco = o.disco
    s.reg = reg
    reg('cddb_falso: en el puerto %d' % o.puerto)
    s.serve_forever()


if __name__ == '__main__':
    main()
