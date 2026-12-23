#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/admin_ssh.py - una orden con ADMIN por
# SSH, contestando la contraseña como una persona (por una pseudoterminal,
# «ssh -tt», sin pexpect). Lo usa pruebas_vps64.sh (8: ACTUALIZAR local) y
# sirve igual contra un servidor de verdad:
#   admin_ssh.py PUERTO LLAVE CONOCIDOS CUENTA@EQUIPO ORDEN...
# La contraseña de la cuenta, en la variable HISPA_CLAVE (no en la línea de
# órdenes: se vería en la lista de procesos). Todo lo que llega, a la
# salida; acaba cuando se cierra la sesión (o a los ADMIN_PLAZO segundos,
# 600 si no se dice). Código: 0 si se ha contestado la contraseña y la
# sesión ha acabado; 1 si no.
import os, pty, select, sys, time

PUERTO, LLAVE, CONOCIDOS, DESTINO = sys.argv[1:5]
ORDEN = ' '.join(['ADMIN'] + sys.argv[5:])
CLAVE = os.environ.get('HISPA_CLAVE', '')
PLAZO = float(os.environ.get('ADMIN_PLAZO', '600'))
if not CLAVE:
    sys.exit('admin_ssh: falta HISPA_CLAVE (la contraseña de la cuenta)')

pid, fd = pty.fork()
if pid == 0:
    os.execvp('ssh', ['ssh', '-tt', '-p', PUERTO, '-i', LLAVE, '-o', 'StrictHostKeyChecking=accept-new',
                      '-o', 'UserKnownHostsFile=' + CONOCIDOS, '-o', 'ConnectTimeout=20', '-o', 'BatchMode=yes',
                      '-o', 'PasswordAuthentication=no', DESTINO, ORDEN])
todo = b''
dicha = False
fin = time.time() + PLAZO
while time.time() < fin:
    r, _, _ = select.select([fd], [], [], 1.0)
    if not r:
        continue
    try:
        d = os.read(fd, 4096)
    except OSError:
        break
    if not d:
        break
    sys.stdout.write(d.decode('utf-8', 'replace'))
    sys.stdout.flush()
    todo += d
    if not dicha and b'La contrase\xc3\xb1a de ' in todo:
        time.sleep(0.4)
        os.write(fd, CLAVE.encode() + b'\r')
        dicha = True
try:
    os.kill(pid, 9)
except OSError:
    pass
print('\nadmin_ssh: %s' % ('acabado' if dicha else 'MAL (no pide la contraseña)'), flush=True)
sys.exit(0 if dicha else 1)
