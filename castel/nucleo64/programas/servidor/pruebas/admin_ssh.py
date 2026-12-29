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
# [L-1] Con ADMIN_ELIGE=N, a la primera pregunta de elegir («Escriba el
# número») contesta N; y antes, si se da ADMIN_ANTES, corre esa orden aquí
# (sh -c; p. ej. cambiar el archivo entre la comprobación y el uso). Luego,
# a «Pulse Intro», Intro.
# [E0] Con ADMIN_TRAS=TEXTO, cuando (dicha ya la contraseña) sale ese texto
# —la orden se ha parado a preguntar algo—, corre ADMIN_ANTES si la hay
# (otra orden mientras esta espera) y contesta las líneas de ADMIN_DICE
# (separadas por «|»; sin nada, un Intro).
import os, pty, select, subprocess, sys, time

PUERTO, LLAVE, CONOCIDOS, DESTINO = sys.argv[1:5]
ORDEN = ' '.join(['ADMIN'] + sys.argv[5:])
CLAVE = os.environ.get('HISPA_CLAVE', '')
PLAZO = float(os.environ.get('ADMIN_PLAZO', '600'))
ELIGE = os.environ.get('ADMIN_ELIGE', '')
ANTES = os.environ.get('ADMIN_ANTES', '')
TRAS = os.environ.get('ADMIN_TRAS', '').encode()
DICE = os.environ.get('ADMIN_DICE', '')
if not CLAVE:
    sys.exit('admin_ssh: falta HISPA_CLAVE (la contraseña de la cuenta)')

pid, fd = pty.fork()
if pid == 0:
    os.execvp('ssh', ['ssh', '-tt', '-p', PUERTO, '-i', LLAVE, '-o', 'StrictHostKeyChecking=accept-new',
                      '-o', 'UserKnownHostsFile=' + CONOCIDOS, '-o', 'ConnectTimeout=20', '-o', 'BatchMode=yes',
                      '-o', 'PasswordAuthentication=no', DESTINO, ORDEN])
todo = b''
dicha = False
elegido = False
tras = False
visto = 0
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
    if dicha and ELIGE and not elegido and b'Escriba el n\xc3\xbamero' in todo:
        elegido = True
        if ANTES:
            a = subprocess.run(['sh', '-c', ANTES], capture_output=True, text=True)
            print('\nadmin_ssh: antes de elegir, «%s»: código %d' % (ANTES[:120], a.returncode), flush=True)
        time.sleep(0.3)
        os.write(fd, ELIGE.encode() + b'\r')
        visto = len(todo)
    if dicha and TRAS and not tras and TRAS in todo:
        tras = True
        if ANTES:
            a = subprocess.run(['sh', '-c', ANTES], capture_output=True, text=True)
            print('\nadmin_ssh: mientras espera, «%s»: código %d\n%s' % (ANTES[:120], a.returncode, a.stdout[-1500:]), flush=True)
        for l in DICE.split('|'):
            time.sleep(0.5)
            os.write(fd, l.encode() + b'\r')
    # (sin --si, al acabar espera un Intro)
    if elegido and b'Pulse Intro' in todo[visto:]:
        time.sleep(0.3)
        os.write(fd, b'\r')
        visto = len(todo)
try:
    os.kill(pid, 9)
except OSError:
    pass
print('\nadmin_ssh: %s' % ('acabado' if dicha else 'MAL (no pide la contraseña)'), flush=True)
sys.exit(0 if dicha else 1)
