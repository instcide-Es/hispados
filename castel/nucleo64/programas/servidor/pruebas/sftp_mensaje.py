#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/sftp_mensaje.py - [H-4] el texto que
# manda SFTPD con un error (el que enseñan FileZilla o WinSCP; el sftp de
# OpenSSH dice el suyo por el código): habla SFTP 3 a pelo por «ssh -s sftp»,
# abre para leer una ruta que no está y escribe el código y el texto del
# STATUS que vuelve.
#   sftp_mensaje.py RUTA SSH-OPCIONES... CUENTA@EQUIPO
import struct, subprocess, sys

ruta = sys.argv[1].encode()
p = subprocess.Popen(['ssh'] + sys.argv[2:] + ['-s', 'sftp'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)


def manda(tipo, cuerpo):
    p.stdin.write(struct.pack('>IB', len(cuerpo) + 1, tipo) + cuerpo)
    p.stdin.flush()


def lee():
    n = p.stdout.read(4)
    if len(n) < 4:
        sys.exit('sftp_mensaje: se cierra sin contestar')
    d = p.stdout.read(struct.unpack('>I', n)[0])
    return d[0], d[1:]


def texto(b, i):
    n = struct.unpack('>I', b[i:i + 4])[0]
    return b[i + 4:i + 4 + n], i + 4 + n


manda(1, struct.pack('>I', 3))                       # INIT, versión 3
t, _ = lee()
if t != 2:
    sys.exit('sftp_mensaje: sin VERSION (%d)' % t)
manda(3, struct.pack('>I', 7) + struct.pack('>I', len(ruta)) + ruta + struct.pack('>II', 1, 0))   # OPEN, leer
t, c = lee()
if t != 101:
    sys.exit('sftp_mensaje: no es un STATUS (%d)' % t)
cod = struct.unpack('>I', c[4:8])[0]
msg, _ = texto(c, 8)
print('sftp_mensaje: código %d, «%s»' % (cod, msg.decode('utf-8', 'replace')))
p.stdin.close()
p.wait(timeout=20)
