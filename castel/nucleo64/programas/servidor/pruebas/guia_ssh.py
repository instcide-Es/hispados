#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/guia_ssh.py - Hispa-Servidor en un VPS
# (docs/64/SERVIDOR.md, «Hispa-Servidor en un VPS»): la primera entrada
# guiada POR SSH, en la imagen ya instalada sin cuentas, con la llave que se
# dejó en /casa/.ssh/authorized_keys desde el sistema de rescate. Lo usa
# pruebas_vps64.sh. Habla con «ssh -tt» por una pseudoterminal (pty, sin
# pexpect) y contesta como una persona:
#   guia_ssh.py PUERTO LLAVE CONOCIDOS NOMBRE CLAVE EQUIPO
# ENTRAR (la sesión de SSHD sin cuentas) crea la cuenta NOMBRE con CLAVE; la
# guía: el 2FA (el código, calculado aquí del secreto que enseña), la llave
# (la de antes, que ya tiene: «3»), solo con llave, el equipo EQUIPO, sin
# dominio, nginx y php del CD, el Panel desde la red de casa («2»), «¿Lo
# hago?» y reiniciar (con PANEL_DESDE=3, el Panel desde Internet: «3» y «SI»). [H-3] Con SIN_PAQ=1, SSH también con contraseña («n»: el
# aviso de que no lleva segundo factor), nginx y php no: no se reinicia, y
# ENTRAR tiene que cerrar la sesión (sin «Hispa-64: entrar» ni «Usuario:»).
# Todo lo que llega, a la salida; la última línea:
# «guia_ssh: bien» o «guia_ssh: MAL (en qué paso)».
import os, pty, re, select, sys, time, base64, hmac, hashlib, struct

PUERTO, LLAVE, CONOCIDOS, NOMBRE, CLAVE, EQUIPO = sys.argv[1:7]
SIN_PAQ = os.environ.get("SIN_PAQ") == "1"   # [H-3] sin paquetes: no se reinicia
PANEL_DESDE = os.environ.get("PANEL_DESDE", "2")   # (VPS) 1: solo Tailscale (como el cx23); 3: desde Internet


def totp(sec):
    t = time.time()
    if 30 - t % 30 < 4:
        time.sleep(30 - t % 30 + 0.5)
    sec = sec.replace(' ', '').upper()
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    h = hmac.new(k, struct.pack('>Q', int(time.time() // 30)), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


pid, fd = pty.fork()
if pid == 0:
    os.execvp('ssh', ['ssh', '-tt', '-p', PUERTO, '-i', LLAVE, '-o', 'StrictHostKeyChecking=accept-new',
                      '-o', 'UserKnownHostsFile=' + CONOCIDOS, '-o', 'ConnectTimeout=20', '-o', 'BatchMode=yes',
                      '-o', 'PasswordAuthentication=no', 'admin@127.0.0.1'])
todo = b''
visto = 0


def lee(plazo):
    global todo
    r, _, _ = select.select([fd], [], [], plazo)
    if not r:
        return False
    try:
        d = os.read(fd, 4096)
    except OSError:
        return None
    if not d:
        return None
    sys.stdout.write(d.decode('utf-8', 'replace'))
    sys.stdout.flush()
    todo += d
    return True


def espera(patron, plazo=60):
    """espera a que salga «patron» (regex) después de lo ya visto; la coincidencia"""
    global visto
    fin = time.time() + plazo
    while True:
        m = re.search(patron.encode(), todo[visto:])
        if m:
            visto += m.end()
            return m
        if time.time() > fin:
            return None
        if lee(min(1.0, max(0.05, fin - time.time()))) is None:
            m = re.search(patron.encode(), todo[visto:])
            if m:
                visto += m.end()
            return m


def di(t):
    time.sleep(0.4)
    os.write(fd, t.encode() + b'\r')


def mal(paso):
    print('\nguia_ssh: MAL (%s)' % paso, flush=True)
    try:
        os.kill(pid, 9)
    except OSError:
        pass
    sys.exit(1)


PASOS = [
    ('Bienvenido a Hispa-Servidor', None, 60),
    (r'Nombre \(por ejemplo', NOMBRE, 20),
    (r'Contraseña nueva', CLAVE, 20),
    (r'Otra vez', CLAVE, 20),
]
for p, r, t in PASOS:
    if not espera(p, t):
        mal('no sale «%s»' % p)
    if r is not None:
        di(r)
m = espera(r'O escriba a mano este secreto: ([A-Z2-7 ]+)', 120)
if not m:
    mal('sin el secreto del 2FA')
sec = m.group(1).decode().strip()
if not espera(r'Escriba el código de 6 cifras', 20):
    mal('no pide el código')
di(totp(sec))
PASOS = [
    ('Pulse Intro cuando los tenga apuntados', '', 30),
    (r'ya tiene 1 llave', None, 20),
    (r'Escriba 1, 2 o 3 \[3\]: ', '', 10),
    (r'¿Solo con llave\?', 'n' if SIN_PAQ else '', 10),   # (SIN_PAQ: también con contraseña: el aviso)
    (r'Nombre del equipo', EQUIPO, 20),
    (r'Dominio de la web', '', 10),
    (r'  nginx [^,]*, el servidor web', 'n' if SIN_PAQ else '', 30),
    (r'  php [^,]*, PHP para las webs', 'n' if SIN_PAQ else '', 10),
]
for p, r, t in PASOS:
    if not espera(p, t):
        mal('no sale «%s»' % p)
    if r is not None:
        di(r)
# (mariadb, si viene en el CD: no)
m = espera(r'(  mariadb [^,]*, la base de datos|Paso 6 de 7)', 900)
if not m:
    mal('no acaban los paquetes')
if b'mariadb' in m.group(1):
    di('')
    if not espera('Paso 6 de 7', 900):
        mal('no llega al paso 6')
if PANEL_DESDE == '3':
    # (pruebas_vps_panel.sh) el Panel desde Internet: la 3 y «SI»
    PASOS = [
        (r'Escriba 1, 2 o 3 \[1\]', '3', 10),
        (r'escriba SI \(en mayúsculas\)', 'SI', 10),
        (r'¿Lo hago\?', '', 20),
    ]
else:
    PASOS = [
        (r'Escriba 1, 2 o 3 \[1\]', '1' if PANEL_DESDE == '1' else '2', 10),
        (r'¿Lo hago\?', '', 20),
    ]
for p, r, t in PASOS:
    if not espera(p, t):
        mal('no sale «%s»' % p)
    if r is not None:
        di(r)
if SIN_PAQ:
    # [H-3] sin paquetes no se reinicia: ENTRAR acaba la sesión (nunca el
    # «Usuario/Contraseña» de la consola por SSH)
    if not espera(r'ENTRAR: la primera entrada está hecha', 180):
        mal('sin paquetes: no acaba la sesión')
    fin = time.time() + 30
    cerrada = False
    while time.time() < fin:
        r = lee(1.0)
        if r is None:
            cerrada = True
            break
    if b'Hispa-64: entrar' in todo or b'Usuario:' in todo:
        mal('sin paquetes: sale la entrada de la consola por SSH')
    if not cerrada:
        mal('sin paquetes: la sesión no se cierra')
    print('\nguia_ssh: bien (sin paquetes: la sesión se cierra)', flush=True)
    sys.exit(0)
PASOS = [
    (r'Todo se puede cambiar después', None, 120),
    (r'Pulse Intro para reiniciar', '', 60),
]
for p, r, t in PASOS:
    if not espera(p, t):
        mal('no sale «%s»' % p)
    if r is not None:
        di(r)
# se reinicia: la conexión se corta
fin = time.time() + 60
while time.time() < fin and lee(1.0) is not None:
    pass
print('\nguia_ssh: bien', flush=True)
