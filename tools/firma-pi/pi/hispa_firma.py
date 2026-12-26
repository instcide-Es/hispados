#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# =============================================================================
#  tools/firma-pi/pi/hispa_firma.py - el firmador de las actualizaciones de la
#  familia Hispa-DOS, en la Raspberry Pi pequeña (la Pi de las firmas).
#
#  Las llaves privadas viven SOLO aquí (/var/lib/hispa-firma/llaves, del
#  usuario de sistema «hispafirma», 700/600). El VPS que publica no las tiene:
#  deja pedidos en /srv/hispa-firma/pedidos (sftp encerrado, usuario
#  «hispafirma» del VPS) y esta Pi, conectándose HACIA FUERA por Tailscale,
#  los recoge, COMPRUEBA qué le piden firmar, firma y deja la respuesta.
#
#  Tipos de pedido (PEDIDO.TXT, «tipo=»):
#   AUTOMÁTICOS (los firma sola, con reglas estrictas):
#    pentium-escudo     el catálogo de Hispa-Pentium con los paquetes de Escudo
#                       del día (ESCBASE/ESCMES/ESCDIA.HPQ). La Pi parte del
#                       catálogo PUBLICADO (ANTES.TXT/.FIR, con firma buena de
#                       la familia), abre cada paquete ESC*.HPQ (nombre,
#                       versión que no baja, descripción, «necesita», SOLO sus
#                       archivos de \HISPA\ESCUDO\FIRMAS\ y la SHA-256 de cada
#                       uno), rehace ELLA sus líneas y cambia solo esas (y la
#                       serie). Lo demás no lo puede tocar el VPS.
#    versiones-refirma  versiones.txt (Hispa-386/486) con «firmado=» de ahora:
#                       lo mismo que el publicado (firma buena), solo cambia esa
#                       línea y la firma.
#    h64-refirma        el catálogo de Hispa-64 con «caduca=» nueva (90 días):
#                       lo mismo que el publicado (firma buena), dos firmas.
#   CON PERMISO (los deja esperando hasta «sudo hispa-firma aprueba ID»):
#    pentium            un catálogo de Hispa-Pentium nuevo (publicar versión)
#    versiones          un versiones.txt nuevo
#    h64                un catálogo de Hispa-64 nuevo
#    arm-nucleo         la firma de un núcleo de Hispa-ARM (la carga por red
#                       firmada, docs/ARM.md): llega el «.mensaje» ENTERO (lo
#                       que se firma, Ed25519 pura) y la Pi, con la clave
#                       PRINCIPAL de Hispa-ARM (otra clave, solo de esto),
#                       hace el «pedido» de tools/arm_paquete.py: el núcleo
#                       vale para la placa, lleva DENTRO como principal la
#                       pública de ESTA clave (sacada de la privada en el
#                       momento, F-1) y la de reserva apuntada en la conf, y
#                       la serie SUBE respecto de la lista que guarda la Pi
#                       (F-2). Si no, ni se pregunta. La firma son 64 octetos
#                       sobre exactamente los octetos revisados (F-3).
#
#  Órdenes:
#    hispa_firma.py ronda            (el temporizador: recoge, firma, responde)
#    hispa_firma.py estado           (lo que hay: esperando, últimas firmas)
#    hispa_firma.py aprueba ID [--si](root: da permiso a un pedido que espera;
#                                     sin --si solo enseña el resumen)
#    hispa_firma.py rechaza ID       (root)
#    hispa_firma.py publicas         (las públicas y huellas de las llaves)
# =============================================================================

import difflib
import fcntl
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

VERSION = '1.2'
# BASE, CONF y FIRMAPQ se pueden cambiar por variable de entorno SOLO para las
# pruebas (tools/firma-pi/pruebas): así se corren sin la Pi ni las llaves de verdad.
BASE = os.environ.get('HISPA_FIRMA_BASE', '/var/lib/hispa-firma')
CONF = os.environ.get('HISPA_FIRMA_CONF', '/etc/hispa-firma.conf')
LLAVE_ED = os.path.join(BASE, 'llaves', 'familia-ed25519.key')
LLAVE_PQ = os.path.join(BASE, 'llaves', 'hispa64-catalogo.mldsa65')
FIRMAPQ = os.environ.get('FIRMAPQ', '/usr/local/lib/hispa-firma/FIRMAPQ')
# Hispa-ARM: la clave PRINCIPAL (la de reserva NUNCA está en esta Pi: solo su
# huella, en la conf) y arm_paquete.py, instalado al lado de este programa
# (HISPA_FIRMA_ARM, como BASE y CONF, solo para las pruebas)
LLAVE_ARM = os.path.join(BASE, 'llaves', 'hispa-arm-principal.pem')
ARM_HERRAMIENTA = os.environ.get('HISPA_FIRMA_ARM', os.path.dirname(os.path.abspath(__file__)))
TRABAJO = os.path.join(BASE, 'trabajo')
ESTADO = os.path.join(BASE, 'estado')
APROBADOS = os.path.join(BASE, 'aprobados')
PENDIENTES = os.path.join(ESTADO, 'pendientes')
HECHOS = os.path.join(ESTADO, 'hechos')
FIRMADOS = os.path.join(ESTADO, 'firmados')
USADOS = os.path.join(ESTADO, 'usados')        # (F-3) permisos ya gastados
REGISTRO = os.path.join(ESTADO, 'registro.log')
# (F-2 de Hispa-ARM) las series de núcleo firmadas: la lista vive AQUÍ, la
# escribe esta Pi tras firmar, y es la que hace cumplir «la serie solo sube»
ARM_SERIES = os.path.join(ESTADO, 'arm-series-firmadas.txt')
ID_MAX_HORAS = 48                              # (F-3) un pedido con fecha de más de esto, fuera

AUTOMATICOS = {'pentium-escudo', 'versiones-refirma', 'h64-refirma'}
CON_PERMISO = {'pentium', 'versiones', 'h64', 'arm-nucleo'}
ID_RE = re.compile(r'^[0-9]{8}-[0-9]{6}-[a-z0-9]{6}$')
NOMBRE_RE = re.compile(r'^[A-Z0-9][A-Z0-9_.-]{0,31}$')
MAX_TEXTO = 256 * 1024
MAX_HPQ = 48 * 1024 * 1024
MAX_MENSAJE_ARM = 19 + 192 + (1 << 20)   # etiqueta + cabecera firmada + una imagen de 1 MiB
ESPERA_MAX = 24 * 3600          # un pedido con permiso que nadie aprueba, fuera
CADUCA_DIAS = 90
CTX_PQ = 'hispa64-catalogo-v1'  # (lo pone FIRMAPQ; aquí solo como recordatorio)

ARCHIVOS = {   # los archivos que puede traer cada tipo de pedido (y si son obligatorios)
    'pentium-escudo': {'ANTES.TXT': 1, 'ANTES.FIR': 1, 'ESCBASE.HPQ': 0, 'ESCMES.HPQ': 0, 'ESCDIA.HPQ': 0},
    'pentium': {'ANTES.TXT': 1, 'ANTES.FIR': 1, 'CATALOGO.TXT': 1},
    'versiones-refirma': {'ANTES.TXT': 1},
    'versiones': {'ANTES.TXT': 1, 'NUEVO.TXT': 1},
    'h64-refirma': {'ANTES.TXT': 1, 'ANTES.FIR': 1},
    'h64': {'ANTES.TXT': 0, 'ANTES.FIR': 0, 'CATALOGO.TXT': 1},
    'arm-nucleo': {'NUCLEO.MENSAJE': 1},
}


def tope_de(nombre):
    """lo más que puede ocupar un archivo de un pedido"""
    if nombre.endswith('.HPQ'):
        return MAX_HPQ
    return MAX_MENSAJE_ARM if nombre == 'NUCLEO.MENSAJE' else MAX_TEXTO

# (F-7) las únicas claves de la cabecera de un .HPQ (como tools/hpq.py)
HPQ_CLAVES = {b'nombre', b'version', b'descripcion', b'tipo', b'necesita', b'choca', b'archivo'}

# Escudo: lo único que puede llevar cada paquete de firmas (tools/escudo_firmas.py)
ESC_DEST = '\\HISPA\\ESCUDO\\FIRMAS\\'
ESC = {
    'ESCBASE.HPQ': ('escbase', {'BASE.ESC', 'COPYING.TXT'}, 'Escudo: las firmas de ClamAV, la base (main.cvd %s)'),
    'ESCMES.HPQ': ('escmes', {'MES.ESC'}, 'Escudo: las firmas de ClamAV del mes (daily.cvd %s)'),
    'ESCDIA.HPQ': ('escdia', {'DIA.ESC', 'ORIGEN.TXT'}, 'Escudo: las firmas de ClamAV del día (daily.cvd %s)'),
}


class Rechazo(Exception):
    pass


# (F-1) para que nadie pinte el terminal de Carlos con lo que mete en un pedido
# (secuencias de escape, saltos de línea invertidos, octetos 0x80-0x9F...): al
# enseñar algo en «estado»/«aprueba» se deja SOLO lo imprimible (ASCII visible,
# tabulador y fin de línea, y las letras del español); lo demás, «?».
ESPANOL = set('áéíóúüñÁÉÍÓÚÜÑ¿¡€ºª·«»')      # (las comillas « »: el resumen de Hispa-ARM las lleva)
CONTROL = re.compile(r'[\x00-\x08\x0b-\x1f\x7f-\x9f  ‪-‮⁦-⁩]')


def limpio(texto):
    if isinstance(texto, bytes):
        texto = texto.decode('utf-8', 'replace')
    return ''.join(c if (c in '\t\n' or 0x20 <= ord(c) < 0x7f or c in ESPANOL) else '?' for c in texto)


def tiene_control(datos):
    """True si lleva caracteres de control o de reordenar texto (bidi)"""
    if isinstance(datos, bytes):
        try:
            datos = datos.decode('utf-8')
        except UnicodeDecodeError:
            return True
    return bool(CONTROL.search(datos))


def diff_en_orden(viejas, nuevas, solo):
    """(F-4b) las líneas que cambian EN ORDEN (no por conjuntos: en versiones.txt
    el orden de las secciones importa). viejas/nuevas: listas de str ya decodificadas.
    Devuelve [«- ...», «+ ...»] limpio, o un aviso si no cambia nada (solo «solo=»)."""
    r = []
    for l in difflib.ndiff(viejas, nuevas):
        if l[:1] in ('-', '+'):
            r.append(limpio(l[0] + ' ' + l[2:]))
    return r or ['  (ninguna línea cambia, solo %s)' % solo]


def reloj_ok():
    """(F-6) ¿el reloj de la Pi está en hora? Devuelve 'si' | 'no' | 'nose'.
    Primero el fichero de systemd-timesyncd (existe solo si está sincronizado; no
    necesita D-Bus, funciona dentro del servicio cerrado); si no hay timesyncd,
    timedatectl. Si de ninguna forma se puede saber, 'nose': NO se bloquea por eso
    (reloj_contra sigue cazando un reloj groseramente mal), pero se dice en el estado."""
    marca = '/run/systemd/timesync/synchronized'
    if os.path.isdir('/run/systemd/timesync'):
        return 'si' if os.path.exists(marca) else 'no'
    try:
        r = subprocess.run(['timedatectl', 'show', '-p', 'NTPSynchronized', '--value'],
                           capture_output=True, text=True, timeout=10)
        v = r.stdout.strip()
        return 'si' if v == 'yes' else ('no' if v in ('no', 'false') else 'nose')
    except (OSError, subprocess.SubprocessError):
        return 'nose'


def reloj_contra(serie_antes):
    """(F-6) si lo publicado dice una serie/firmado MUY por delante del reloj de
    la Pi (más de un día), el reloj va atrasado: no firmamos a ciegas"""
    if serie_antes and ahora() < serie_antes - 86400:
        raise Rechazo('el reloj de la Pi (%d) va más de un día por detrás de la serie publicada (%d): '
                      'no se firma hasta que esté en hora' % (ahora(), serie_antes))


# ------------------------------------------------------------------ utilidades
def lee_conf():
    # la dirección del VPS NO va aquí (repositorio público): la pone el
    # /etc/hispa-firma.conf instalado en la Pi (ver tools/firma-pi/pi/hispa-firma.conf).
    c = {'servidor': '', 'puerto': '22', 'usuario': 'hispafirma',
         'llave_ssh': os.path.join(BASE, 'ssh', 'id_ed25519'),
         'known_hosts': os.path.join(BASE, 'ssh', 'known_hosts'),
         'publica_ed': '', 'huella_pq': ''}
    if os.path.exists(CONF):
        for l in open(CONF, encoding='utf-8'):
            l = l.strip()
            if l and not l.startswith('#') and '=' in l:
                k, v = l.split('=', 1)
                c[k.strip()] = v.strip()
    if not c['servidor']:
        raise SystemExit('falta «servidor=» en %s (la dirección del VPS)' % CONF)
    return c


def ahora():
    return int(time.time())


def id_fecha(ident):
    try:
        return int(time.mktime(time.strptime(ident[:15], '%Y%m%d-%H%M%S')))
    except ValueError:
        return None


def id_viejo(ident):
    """(F-3) la fecha del ID (del VPS) tiene más de ID_MAX_HORAS, o no se entiende"""
    f = id_fecha(ident)
    return f is None or ahora() - f > ID_MAX_HORAS * 3600 or f > ahora() + 86400


def hora(t=None):
    return time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(t or time.time()))


def plazo_de(ident):
    """hasta cuándo se puede contestar un pedido que espera permiso (lo primero
    que llegue: ESPERA_MAX desde que se recogió o ID_MAX_HORAS desde que se
    pidió); None si no se sabe. Es la misma cuenta que hace la ronda."""
    try:
        t = os.path.getmtime(os.path.join(PENDIENTES, ident, 'PEDIDO.TXT')) + ESPERA_MAX
    except OSError:
        return None
    f = id_fecha(ident)
    return int(t if f is None else min(t, f + ID_MAX_HORAS * 3600))


def registra(texto):
    with open(REGISTRO, 'a', encoding='utf-8') as f:
        f.write('%s %s\n' % (hora(), limpio(texto)))      # (F-1) el registro se enseña


def sha(d):
    return hashlib.sha256(d).hexdigest()


def escribe(ruta, datos, modo=0o600):
    tmp = ruta + '.nuevo'
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC | os.O_NOFOLLOW, modo)
    with os.fdopen(fd, 'wb') as f:
        f.write(datos)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, ruta)


def lee_num(nombre, defecto=0):
    try:
        return int(open(os.path.join(ESTADO, nombre)).read().strip())
    except (OSError, ValueError):
        return defecto


def pon_num(nombre, n):
    escribe(os.path.join(ESTADO, nombre), b'%d\n' % n)


def _ed():
    from cryptography.hazmat.primitives.asymmetric import ed25519
    from cryptography.hazmat.primitives import serialization
    return ed25519, serialization


def privada_ed():
    ed25519, _ = _ed()
    t = open(LLAVE_ED).read().strip()
    if not re.fullmatch(r'[0-9a-f]{64}', t):
        raise SystemExit('la llave Ed25519 no tiene el formato de hpq.py')
    return ed25519.Ed25519PrivateKey.from_private_bytes(bytes.fromhex(t))


def publica_ed(k):
    _, s = _ed()
    return k.public_key().public_bytes(s.Encoding.Raw, s.PublicFormat.Raw)


def comprueba_ed(pub, firma, datos):
    ed25519, _ = _ed()
    try:
        ed25519.Ed25519PublicKey.from_public_bytes(pub).verify(firma, datos)
        return True
    except Exception:
        return False


def pq(*a):
    return subprocess.run([FIRMAPQ] + list(a), capture_output=True, text=True)


def publica_pq_hex():
    r = pq('publica', LLAVE_PQ)
    if r.returncode:
        raise SystemExit('FIRMAPQ publica: ' + r.stderr.strip())
    return r.stdout.strip()


def huella_pq():
    r = pq('huella', LLAVE_PQ)
    return r.stdout.strip()


# ------------------------------------------------------------- sftp con el VPS
class VPS:
    def __init__(self, c):
        self.c = c

    def sftp(self, ordenes, cwd=None):
        """ordenes: lista de líneas de sftp (las que empiezan por «-» pueden fallar)"""
        r = subprocess.run(['sftp', '-q', '-b', '-', '-i', self.c['llave_ssh'],
                            '-o', 'BatchMode=yes', '-o', 'IdentitiesOnly=yes',
                            '-o', 'UserKnownHostsFile=' + self.c['known_hosts'],
                            '-o', 'GlobalKnownHostsFile=/dev/null',
                            '-o', 'StrictHostKeyChecking=yes', '-o', 'ConnectTimeout=25',
                            '-o', 'ServerAliveInterval=20', '-P', self.c['puerto'],
                            '%s@%s' % (self.c['usuario'], self.c['servidor'])],
                           input='\n'.join(ordenes) + '\n', capture_output=True, text=True,
                           cwd=cwd or TRABAJO, timeout=1800)
        if r.returncode:
            raise OSError('sftp: %s' % (r.stderr.strip() or r.stdout.strip())[-500:])
        return [l for l in r.stdout.splitlines() if not l.startswith('sftp>')]

    def lista(self, carpeta):
        """{nombre: tamaño} (solo archivos y carpetas con nombre de los nuestros)"""
        sale = {}
        for l in self.sftp(['ls -ln ' + carpeta]):
            p = l.split()
            if len(p) < 9:
                continue
            nombre = p[-1].split('/')[-1]
            try:
                sale[nombre] = (p[0][0], int(p[4]))
            except ValueError:
                pass
        return sale


# ------------------------------------------------------------------ catálogos
def lineas_crlf(datos, que):
    if len(datos) > MAX_TEXTO:
        raise Rechazo('%s: demasiado grande (%d octetos)' % (que, len(datos)))
    if not datos.endswith(b'\r\n'):
        raise Rechazo('%s: no acaba en CR LF' % que)
    filas = datos.split(b'\r\n')
    if filas[-1] != b'':
        raise Rechazo('%s: mal acabado' % que)
    filas = filas[:-1]
    for x in filas:
        if re.search(rb'[\x00-\x1f\x7f]', x):
            raise Rechazo('%s: lleva caracteres de control' % que)
    return filas


PENTIUM_LINEA = re.compile(
    rb'^(?:serie=[0-9]{1,10}'
    rb'|paquete=[a-z0-9_-]{1,8} [0-9]+(?:\.[0-9]+)* [A-Z0-9_$~!#%&@^(){}\'`-]{1,8}(?:\.[A-Z0-9_$~!#%&@^(){}\'`-]{1,3})? [0-9]{1,10} [0-9a-f]{64} [\x20-\xff]{0,200}'
    rb'|tipo=[a-z0-9_-]{1,8} [a-z0-9_-]{1,16}'
    rb'|sistema=[a-z0-9_-]{1,8}'
    rb'|grupo=[a-z0-9_-]{1,16} [a-z0-9_,-]{1,300} [\x20-\xff]{1,400})$')


def catalogo_pentium(datos, que, con_serie):
    filas = lineas_crlf(datos, que)
    if not filas or filas[0] != b'HPQ-CATALOGO 1':
        raise Rechazo('%s: no es un catálogo de Hispa-Pentium (HPQ-CATALOGO 1)' % que)
    if len(filas) > 1000:
        raise Rechazo('%s: demasiadas líneas' % que)
    series = [x for x in filas if x.startswith(b'serie=')]
    if con_serie and (len(series) != 1 or filas[1] != series[0]):
        raise Rechazo('%s: sin «serie=» en la segunda línea' % que)
    if len(series) > 1:
        raise Rechazo('%s: más de una «serie=»' % que)
    vistos = set()
    for x in filas[1:]:
        if not PENTIUM_LINEA.match(x):
            raise Rechazo('%s: línea que no se entiende: %r' % (que, x[:80]))
        if x.startswith(b'paquete='):
            p = x.split(b' ')
            arch = p[2]
            nombre = p[0][len(b'paquete='):]
            if arch in vistos or nombre in vistos:
                raise Rechazo('%s: %s sale dos veces' % (que, arch.decode()))
            vistos.add(arch)
            vistos.add(nombre)
    return filas


def serie_de(filas):
    for x in filas:
        if x.startswith(b'serie='):
            return int(x[6:])
    return 0


def pon_serie_pentium(filas, serie):
    """como hpq.py pon_serie: fuera las «serie=», y la nueva detrás de la primera"""
    f = [x for x in filas if not x.startswith(b'serie=')]
    f.insert(1, b'serie=%d' % serie)
    return b'\r\n'.join(f) + b'\r\n'


def fir_ed(datos_fir, que):
    m = re.fullmatch(rb'ed25519 ([0-9a-f]{128})\r\n', datos_fir)
    if not m:
        raise Rechazo('%s: no es un CATALOGO.FIR de una línea Ed25519' % que)
    return bytes.fromhex(m.group(1).decode())


def antes_pentium(p, pub, minimo):
    filas = catalogo_pentium(p['ANTES.TXT'], 'ANTES.TXT', True)
    if not comprueba_ed(pub, fir_ed(p['ANTES.FIR'], 'ANTES.FIR'), p['ANTES.TXT']):
        raise Rechazo('el catálogo publicado (ANTES) NO tiene firma buena de la familia')
    s = serie_de(filas)
    if s < minimo:
        raise Rechazo('el catálogo publicado (ANTES, serie %d) es más viejo que uno ya visto (serie %d): '
                      '¿reenvío de un catálogo viejo?' % (s, minimo))
    reloj_contra(s)
    return filas, s


def nueva_serie(antes, minimo, pedida=None):
    s = max(antes + 1, minimo + 1, ahora())
    if pedida:
        if pedida < s - 600 or pedida > ahora() + 86400:
            raise Rechazo('la serie pedida (%d) no vale (como poco %d, y no del futuro)' % (pedida, s))
        s = max(pedida, antes + 1, minimo + 1)
    if s > 0xFFFFFFFF:
        raise Rechazo('serie fuera de rango')
    return s


# --------------------------------------------------------- paquetes de Escudo
def lee_hpq(datos, que):
    fin = datos.find(b'\r\nfin\r\n')
    if not datos.startswith(b'HPQ 1\r\n') or fin < 0 or fin > 16384:
        raise Rechazo('%s: no es un paquete .HPQ' % que)
    largo = fin + 7
    campos, archivos = {}, []
    for l in datos[:fin].split(b'\r\n')[1:]:
        if re.search(rb'[\x00-\x1f\x7f]', l):
            raise Rechazo('%s: cabecera con caracteres de control' % que)
        if b'=' not in l:
            raise Rechazo('%s: línea de cabecera sin «=»: %r' % (que, l[:40]))
        k, _, v = l.partition(b'=')
        if k not in HPQ_CLAVES:     # (F-7) lista cerrada: nada de claves desconocidas
            raise Rechazo('%s: clave de cabecera que no vale: %r' % (que, k[:40]))
        if k == b'archivo':
            m = re.fullmatch(rb'(\\[A-Z0-9_\\.-]{1,78}) ([0-9]{1,10}) ([0-9a-f]{64})', v)
            if not m:
                raise Rechazo('%s: «archivo=» mal hecho' % que)
            archivos.append((m.group(1).decode(), int(m.group(2)), m.group(3).decode()))
        elif k in campos:
            raise Rechazo('%s: «%s» dos veces' % (que, k.decode('ascii', 'replace')))
        else:
            campos[k] = v
    p = largo
    for d, t, s in archivos:
        if p + t > len(datos) or sha(datos[p:p + t]) != s:
            raise Rechazo('%s: %s no es lo que dice su cabecera' % (que, d))
        p += t
    if p != len(datos):
        raise Rechazo('%s: sobran o faltan octetos' % que)
    return campos, archivos


def linea_esc(arch, datos, antes_lineas, mes_version):
    """la línea del catálogo de un ESC*.HPQ, comprobado entero (o Rechazo)"""
    nombre, permitidos, plantilla = ESC[arch]
    campos, archivos = lee_hpq(datos, arch)
    if campos.get(b'nombre') != nombre.encode():
        raise Rechazo('%s: se llama %r y tiene que ser %s' % (arch, campos.get(b'nombre'), nombre))
    v = campos.get(b'version', b'')
    if not re.fullmatch(rb'[0-9]{1,9}', v):
        raise Rechazo('%s: versión «%s» (tiene que ser un número: el de main.cvd o daily.cvd)' % (arch, v.decode('ascii', 'replace')))
    desc = campos.get(b'descripcion', b'')
    if desc.decode('cp437') != plantilla % v.decode():
        raise Rechazo('%s: descripción que no es la de Escudo: %r' % (arch, desc[:80]))
    if campos.get(b'choca', b'') != b'' or campos.get(b'tipo', b'seguridad') != b'seguridad':
        raise Rechazo('%s: «choca» o «tipo» que no son los de Escudo' % arch)
    nec = campos.get(b'necesita', b'')
    esperado = {'escbase': b'escudo >= 0.2', 'escmes': b'escudo >= 0.2, escbase',
                'escdia': b'escudo >= 0.2, escmes = %d' % mes_version}[nombre]
    if nec != esperado:
        raise Rechazo('%s: «necesita=%s» (tenía que ser «%s»)' % (arch, nec.decode('ascii', 'replace'), esperado.decode()))
    rutas = {d for d, _, _ in archivos}
    if len(rutas) != len(archivos) or rutas != {ESC_DEST + x for x in permitidos}:
        raise Rechazo('%s: archivos que no son los suyos (%s)' % (arch, ', '.join(sorted(rutas))))
    vieja = [x for x in antes_lineas if x.startswith(b'paquete=') and x.split(b' ')[2] == arch.encode()]
    if len(vieja) != 1:
        raise Rechazo('%s no estaba en el catálogo publicado: uno nuevo, con permiso (tipo pentium)' % arch)
    if vieja[0].split(b' ')[0] != b'paquete=' + nombre.encode():
        raise Rechazo('%s: en el catálogo publicado es de otro paquete' % arch)
    if int(v) < int(vieja[0].split(b' ')[1]):
        raise Rechazo('%s: la versión %s es MÁS VIEJA que la publicada (%s)' % (arch, v.decode(), vieja[0].split(b' ')[1].decode()))
    return b'paquete=%s %s %s %d %s %s' % (nombre.encode(), v, arch.encode(), len(datos), sha(datos).encode(), desc)


# --------------------------------------------------------- los tipos de pedido
def firma_pentium_escudo(p, k, pub, cab):
    minimo = lee_num('visto-pentium')
    filas, s_antes = antes_pentium(p, pub, minimo)
    traidos = [a for a in ('ESCBASE.HPQ', 'ESCMES.HPQ', 'ESCDIA.HPQ') if a in p]
    # la versión de escmes que valdrá (la nueva si viene, si no la publicada)
    if 'ESCMES.HPQ' in p:
        c, _ = lee_hpq(p['ESCMES.HPQ'], 'ESCMES.HPQ')
        if not re.fullmatch(rb'[0-9]{1,9}', c.get(b'version', b'')):
            raise Rechazo('ESCMES.HPQ: versión mala')
        mes_v = int(c[b'version'])
    else:
        m = [x for x in filas if x.startswith(b'paquete=escmes ')]
        if len(m) != 1:
            raise Rechazo('el catálogo publicado no tiene escmes')
        mes_v = int(m[0].split(b' ')[1])
    nuevas = {a.encode(): linea_esc(a, p[a], filas, mes_v) for a in traidos}
    if 'ESCDIA.HPQ' not in p and 'ESCMES.HPQ' in p:
        raise Rechazo('un escmes nuevo sin su escdia (que necesita escmes = %d)' % mes_v)
    sale, cambios = [], []
    for x in filas:
        if x.startswith(b'paquete=') and x.split(b' ')[2] in nuevas:
            n = nuevas[x.split(b' ')[2]]
            if n != x:
                cambios.append(n.split(b' ')[0][8:].decode() + ' ' + n.split(b' ')[1].decode())
            x = n
        sale.append(x)
    pon_num('visto-pentium', s_antes)
    if not cambios:
        return {'estado': 'igual', 'motivo': 'los paquetes de Escudo son los publicados: nada que firmar'}, {}
    s = nueva_serie(s_antes, max(minimo, lee_num('serie-pentium')))
    txt = pon_serie_pentium(sale, s)
    catalogo_pentium(txt, 'CATALOGO.TXT (el nuevo)', True)
    fir = b'ed25519 ' + k.sign(txt).hex().encode() + b'\r\n'
    assert comprueba_ed(pub, fir_ed(fir, 'nuevo'), txt)
    pon_num('serie-pentium', s)
    return ({'estado': 'firmado', 'serie': str(s), 'motivo': 'Escudo: ' + ', '.join(cambios)},
            {'CATALOGO.TXT': txt, 'CATALOGO.FIR': fir})


def resumen_pentium(p, pub):
    # (F-4) todas las líneas que cambian, enteras; (F-4b) EN ORDEN; (F-1) limpias;
    # (menor 1) el catálogo de Pentium es cp437, no UTF-8: así las tildes no salen «?»
    filas, s_antes = antes_pentium(p, pub, lee_num('visto-pentium'))
    nuevo = catalogo_pentium(p['CATALOGO.TXT'], 'CATALOGO.TXT', False)
    a = [x.decode('cp437') for x in filas[1:] if not x.startswith(b'serie=')]
    n = [x.decode('cp437') for x in nuevo[1:] if not x.startswith(b'serie=')]
    np = sum(x.startswith('paquete=') for x in a), sum(x.startswith('paquete=') for x in n)
    r = ['Catálogo de Hispa-Pentium nuevo (publicado: serie %d, %d paquetes; nuevo: %d paquetes)' % (s_antes, np[0], np[1])]
    return '\n'.join(r + diff_en_orden(a, n, 'la serie'))


def firma_pentium(p, k, pub, cab):
    minimo = lee_num('visto-pentium')
    filas, s_antes = antes_pentium(p, pub, minimo)
    nuevo = catalogo_pentium(p['CATALOGO.TXT'], 'CATALOGO.TXT', False)
    pedida = int(cab['serie']) if re.fullmatch(r'[0-9]{1,10}', cab.get('serie', '')) else None
    s = nueva_serie(s_antes, max(minimo, lee_num('serie-pentium')), pedida)
    txt = pon_serie_pentium(nuevo, s)
    fir = b'ed25519 ' + k.sign(txt).hex().encode() + b'\r\n'
    assert comprueba_ed(pub, fir_ed(fir, 'nuevo'), txt)
    # (F-2) lo que acabamos de firmar ES lo que va a quedar publicado (serie s):
    # a partir de ahora el ANTES tiene que ser >= s (nada de reenviar el viejo)
    pon_num('visto-pentium', s)
    pon_num('serie-pentium', s)
    return {'estado': 'firmado', 'serie': str(s), 'motivo': 'catálogo de Hispa-Pentium (con permiso)'}, \
        {'CATALOGO.TXT': txt, 'CATALOGO.FIR': fir}


# --- versiones.txt (Hispa-386/486; como tools/firma_versiones.py)
ETIQUETA_V = b'HISPADOS-VERSIONES 1\n'


def clave_v(l):
    m = re.match(rb'^[ \t]*([A-Za-z0-9_]+)[ \t]*=', l)
    return m.group(1).lower().decode() if m else None


def versiones_partes(datos, que):
    if len(datos) > 4095:
        raise Rechazo('%s: más de 4095 octetos' % que)
    if re.search(rb'[\x00-\x08\x0b\x0c\x0e-\x1f\x7f]', datos):
        raise Rechazo('%s: caracteres de control' % que)
    pos = 0
    for l in datos.splitlines(keepends=True):
        if clave_v(l) == 'firma':
            v = l.split(b'=', 1)[1].strip().split()
            if len(v) != 2 or v[0].lower() != b'ed25519' or not re.fullmatch(rb'[0-9A-Fa-f]{128}', v[1]):
                raise Rechazo('%s: línea firma= mal hecha' % que)
            return datos[:pos], bytes.fromhex(v[1].decode())
        pos += len(l)
    return datos, None


def versiones_firma(cuerpo, k, pub, cuando):
    fin = b'\r\n' if b'\r\n' in cuerpo else b'\n'
    resto = [l if l.endswith(b'\n') else l + fin for l in cuerpo.splitlines(keepends=True)
             if clave_v(l) not in ('firmado', 'firma')]
    c = b'firmado=%d' % cuando + fin + b''.join(resto)
    # cada sección con paquete= lleva sus sumas (las pone el VPS con firma_versiones.py)
    secc = []
    for l in c.splitlines() + [b'[fin]']:
        if l.strip().startswith(b'['):
            if 'paquete' in secc and not ('sha256' in secc and 'octetos' in secc):
                raise Rechazo('versiones.txt: una sección con paquete= sin sha256= u octetos=')
            secc = []
        elif clave_v(l):
            secc.append(clave_v(l))
    f = k.sign(ETIQUETA_V + c)
    todo = c + b'firma=ed25519 ' + f.hex().encode() + fin
    if len(todo) > 4095:
        raise Rechazo('versiones.txt firmado ocuparía %d octetos (ACTUALIZAR lee 4095)' % len(todo))
    assert comprueba_ed(pub, f, ETIQUETA_V + c)
    return todo


def antes_versiones(p, pub):
    cuerpo, f = versiones_partes(p['ANTES.TXT'], 'ANTES.TXT')
    if f is None or not comprueba_ed(pub, f, ETIQUETA_V + cuerpo):
        raise Rechazo('el versiones.txt publicado (ANTES) NO tiene firma buena de la familia')
    m = re.match(rb'firmado=([0-9]{1,10})\r?\n', cuerpo)
    firmado = int(m.group(1)) if m else 0
    visto = lee_num('visto-versiones')
    if firmado < visto:
        raise Rechazo('el versiones.txt publicado (firmado=%d) es más viejo que uno ya visto (%d)' % (firmado, visto))
    reloj_contra(firmado)
    return cuerpo, firmado


def firma_versiones_refirma(p, k, pub, cab):
    cuerpo, firmado = antes_versiones(p, pub)
    cuando = max(ahora(), firmado + 1, lee_num('firmado-versiones') + 1)
    todo = versiones_firma(cuerpo, k, pub, cuando)
    pon_num('visto-versiones', firmado)
    pon_num('firmado-versiones', cuando)
    return {'estado': 'firmado', 'serie': str(cuando), 'motivo': 'versiones.txt: firmado= nuevo, lo demás igual'}, \
        {'VERSIONES.TXT': todo}


def resumen_versiones(p, pub):
    # (F-4) cualquier línea que cambie (menos firmado=/firma=), entera; (F-4b) EN
    # ORDEN (en versiones.txt el orden de las secciones [386]/[486] importa); (F-1) limpia
    cuerpo, firmado = antes_versiones(p, pub)
    nuevo, _ = versiones_partes(p['NUEVO.TXT'], 'NUEVO.TXT')
    a = [l.rstrip(b'\r\n').decode('latin-1') for l in cuerpo.splitlines() if clave_v(l) not in ('firmado', 'firma')]
    n = [l.rstrip(b'\r\n').decode('latin-1') for l in nuevo.splitlines() if clave_v(l) not in ('firmado', 'firma')]
    r = ['versiones.txt nuevo (publicado: firmado=%d)' % firmado]
    return '\n'.join(r + diff_en_orden(a, n, 'firmado='))


def firma_versiones_nuevo(p, k, pub, cab):
    _, firmado = antes_versiones(p, pub)
    nuevo, _ = versiones_partes(p['NUEVO.TXT'], 'NUEVO.TXT')
    cuando = max(ahora(), firmado + 1, lee_num('firmado-versiones') + 1)
    todo = versiones_firma(nuevo, k, pub, cuando)
    # (F-2) a partir de aquí el ANTES tiene que llevar firmado= >= el nuevo
    pon_num('visto-versiones', cuando)
    pon_num('firmado-versiones', cuando)
    return {'estado': 'firmado', 'serie': str(cuando), 'motivo': 'versiones.txt nuevo (con permiso)'}, {'VERSIONES.TXT': todo}


# --- Hispa-64 (como castel/nucleo64/programas/instalar/catalogo64.py)
H64_LINEA = re.compile(
    r'^(?:serie=[0-9]{1,10}|caduca=[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z'
    r'|sistema=[0-9]+(?:\.[0-9]+)* [A-Za-z0-9_.-]{1,64} [0-9]{1,12} [0-9a-f]{64}'
    r'|paquete=[a-z0-9_-]{1,32} [0-9]+(?:\.[0-9]+)* [A-Za-z0-9_.-]{1,64} [0-9]{1,12} [0-9a-f]{64}(?: [^\x00-\x1f\x7f]{0,300})?)$')


def catalogo_h64(datos, que):
    if len(datos) > MAX_TEXTO:
        raise Rechazo('%s: demasiado grande' % que)
    try:
        t = datos.decode('utf-8')
    except UnicodeDecodeError:
        raise Rechazo('%s: no es UTF-8' % que)
    filas = [x for x in re.split(r'\r?\n', t) if x]
    if not filas or filas[0] != 'HISPA64-CATALOGO 1':
        raise Rechazo('%s: no es un catálogo de Hispa-64' % que)
    if len(filas) < 2 or not filas[1].startswith('serie='):
        raise Rechazo('%s: sin «serie=» en la segunda línea' % que)
    for x in filas[1:]:
        if not H64_LINEA.match(x):
            raise Rechazo('%s: línea que no se entiende: %r' % (que, x[:80]))
    if sum(x.startswith('serie=') for x in filas) != 1 or sum(x.startswith('caduca=') for x in filas) > 1:
        raise Rechazo('%s: serie= o caduca= repetidas' % que)
    return filas


def h64_fir_lineas(fir, nombre, largo):
    v = []
    for x in fir.split(b'\n'):
        x = x[:-1] if x.endswith(b'\r') else x
        if x.startswith(nombre + b' '):
            h = x[len(nombre) + 1:]
            if len(h) != largo or not re.fullmatch(rb'[0-9a-fA-F]+', h) or len(v) == 3:
                return None
            v.append(h.decode())
    return v


def h64_comprueba(txt, fir, pub, pq_pub_ruta):
    """(Ed25519 buena, ML-DSA-65 buena o None si no hay línea)"""
    if len(fir) > 32768:
        return False, False
    led = h64_fir_lineas(fir, b'ed25519', 128)
    lpq = h64_fir_lineas(fir, b'mldsa65', 6618)
    if led is None or lpq is None:
        return False, False
    bien_ed = any(comprueba_ed(pub, bytes.fromhex(h), txt) for h in led)
    if not lpq:
        return bien_ed, None
    bien_pq = False
    with tempfile.TemporaryDirectory(dir=TRABAJO) as d:
        open(os.path.join(d, 'c'), 'wb').write(txt)
        for h in lpq:
            open(os.path.join(d, 'f'), 'w').write('mldsa65 ' + h + '\n')
            if pq('comprueba', pq_pub_ruta, os.path.join(d, 'c'), os.path.join(d, 'f')).returncode == 0:
                bien_pq = True
    return bien_ed, bien_pq


def pon_caduca(filas, dias):
    f = [x for x in filas if not x.startswith('caduca=')]
    fecha = time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime(time.time() + dias * 86400))
    i = next((j + 1 for j, x in enumerate(f) if x.startswith('serie=')), 1)
    f.insert(i, 'caduca=' + fecha)
    return ''.join(x + '\r\n' for x in f).encode('utf-8'), fecha


def firma_h64_texto(txt, k, pub):
    with tempfile.TemporaryDirectory(dir=TRABAJO) as d:
        c = os.path.join(d, 'CATALOGO.TXT')
        open(c, 'wb').write(txt)
        r = pq('firma', LLAVE_PQ, c)
        fq = r.stdout.strip()
        if r.returncode or not re.fullmatch(r'[0-9a-f]{6618}', fq):
            raise Rechazo('FIRMAPQ no ha dado una firma ML-DSA-65: ' + r.stderr.strip()[:200])
    fir = b'ed25519 ' + k.sign(txt).hex().encode() + b'\r\n' + b'mldsa65 ' + fq.encode() + b'\r\n'
    pub_pq = os.path.join(BASE, 'hispa64-catalogo.mldsa65.pub')
    bien_ed, bien_pq = h64_comprueba(txt, fir, pub, pub_pq)
    if not (bien_ed and bien_pq):
        raise Rechazo('la firma recién hecha no se comprueba (Ed25519 %s, ML-DSA-65 %s)' % (bien_ed, bien_pq))
    return fir


def antes_h64(p, pub):
    if 'ANTES.TXT' not in p:
        return None, 0
    filas = catalogo_h64(p['ANTES.TXT'], 'ANTES.TXT')
    bien_ed, bien_pq = h64_comprueba(p['ANTES.TXT'], p.get('ANTES.FIR', b''), pub,
                                     os.path.join(BASE, 'hispa64-catalogo.mldsa65.pub'))
    if not bien_ed or bien_pq is False:
        raise Rechazo('el catálogo de Hispa-64 publicado (ANTES) NO tiene firma buena (Ed25519 %s, ML-DSA-65 %s)' % (bien_ed, bien_pq))
    s = int(filas[1][6:])
    if s < lee_num('visto-h64'):
        raise Rechazo('el catálogo de Hispa-64 publicado (serie %d) es más viejo que uno ya visto (%d)' % (s, lee_num('visto-h64')))
    reloj_contra(s)
    return filas, s


def dias_de(cab):
    d = cab.get('dias', str(CADUCA_DIAS))
    if not re.fullmatch(r'[0-9]{1,3}', d) or not 1 <= int(d) <= 366:
        raise Rechazo('dias= de 1 a 366')
    return int(d)


def firma_h64_refirma(p, k, pub, cab):
    filas, s = antes_h64(p, pub)
    if filas is None:
        raise Rechazo('falta el catálogo publicado')
    # (F-2) no volver a firmar un catálogo MÁS VIEJO que el último publicado: si
    # ya hay una serie mayor (p. ej. la 0.18), re-firmar la 0.17 sería un downgrade
    ultima = lee_num('serie-h64')
    if s < ultima:
        raise Rechazo('refirma de un catálogo de Hispa-64 (serie %d) más viejo que el último publicado (serie %d): '
                      'volver a firmar el nuevo, no el viejo' % (s, ultima))
    txt, fecha = pon_caduca(filas, dias_de(cab))
    fir = firma_h64_texto(txt, k, pub)
    pon_num('visto-h64', s)
    return {'estado': 'firmado', 'serie': str(s), 'motivo': 'Hispa-64: caduca=%s, lo demás igual' % fecha}, \
        {'CATALOGO.TXT': txt, 'CATALOGO.FIR': fir}


def resumen_h64(p, pub):
    # (F-4) todas las líneas que cambian (menos caduca=), enteras; (F-4b) EN ORDEN;
    # (F-1) limpias. El catálogo de Hispa-64 ya viene en str (UTF-8).
    filas, s = antes_h64(p, pub)
    nuevo = catalogo_h64(p['CATALOGO.TXT'], 'CATALOGO.TXT')
    r = ['Catálogo de Hispa-64 nuevo (publicado: serie %s; nuevo: %s)' % (s if filas else '(ninguno)', limpio(nuevo[1]))]
    a = [x for x in (filas or []) if not x.startswith(('caduca=', 'HISPA64'))]
    n = [x for x in nuevo if not x.startswith(('caduca=', 'HISPA64'))]
    return '\n'.join(r + diff_en_orden(a, n, 'caduca='))


def firma_h64(p, k, pub, cab):
    filas, s_antes = antes_h64(p, pub)
    nuevo = catalogo_h64(p['CATALOGO.TXT'], 'CATALOGO.TXT')
    s = int(nuevo[1][6:])
    minimo = max(s_antes, lee_num('serie-h64'))
    if s <= minimo:
        raise Rechazo('la serie del catálogo nuevo (%d) no es mayor que la publicada (%d)' % (s, minimo))
    txt, fecha = pon_caduca(nuevo, dias_de(cab))
    fir = firma_h64_texto(txt, k, pub)
    # (F-2) lo nuevo es lo que queda publicado: el ANTES futuro tiene que ser >= s
    pon_num('visto-h64', s)
    pon_num('serie-h64', s)
    return {'estado': 'firmado', 'serie': str(s), 'motivo': 'catálogo de Hispa-64 (con permiso), caduca=%s' % fecha}, \
        {'CATALOGO.TXT': txt, 'CATALOGO.FIR': fir}


# --- Hispa-ARM: la firma de un núcleo (docs/ARM.md, «Para firmar»)
def arm_herramienta():
    """tools/arm_paquete.py, instalado al lado (Python estándar, sin dependencias)"""
    if ARM_HERRAMIENTA not in sys.path:
        sys.path.insert(0, ARM_HERRAMIENTA)
    try:
        import arm_paquete
    except ImportError:
        raise Rechazo('esta Pi no tiene arm_paquete.py instalado: no firma núcleos de Hispa-ARM')
    return arm_paquete


def arm_privada():
    """(F-1) la clave PRINCIPAL de Hispa-ARM y SU pública, sacada de la privada
    ahora mismo (lo que da «openssl pkey -pubout»): nadie de fuera dice con qué
    pública se firma. Es el PEM que hace «openssl genpkey -algorithm ed25519»."""
    ed25519, s = _ed()
    try:
        datos = open(LLAVE_ARM, 'rb').read(8192)
    except OSError:
        raise Rechazo('esta Pi no tiene la clave de Hispa-ARM (llaves/hispa-arm-principal.pem): no firma núcleos')
    try:
        k = s.load_pem_private_key(datos, password=None)
    except Exception:
        raise Rechazo('la clave de Hispa-ARM no se entiende (tiene que ser un PEM Ed25519 sin contraseña)')
    if not isinstance(k, ed25519.Ed25519PrivateKey):
        raise Rechazo('la clave de Hispa-ARM no es Ed25519')
    return k, k.public_key().public_bytes(s.Encoding.Raw, s.PublicFormat.Raw)


def arm_revisa(mensaje):
    """El «pedido» de arm_paquete.py sobre ESTOS octetos, con todo lo que pone la
    Pi y nadie de fuera: la pública (de su privada, F-1), la huella de la clave
    de reserva (de la conf: esa clave no está aquí) y la lista de series
    firmadas (la suya, F-2). Devuelve (A, k, pub, líneas del resumen, cabecera)
    o levanta Rechazo con el motivo: entonces ni se pregunta ni se firma."""
    A = arm_herramienta()
    conf = lee_conf()
    otra = conf.get('arm_reserva_huella', '').strip().lower()
    if not re.fullmatch(r'[0-9a-f]{16}', otra):
        raise Rechazo('falta «arm_reserva_huella=» (16 cifras: la huella de la clave de RESERVA de Hispa-ARM) en %s' % CONF)
    k, pub = arm_privada()
    fijada = conf.get('arm_principal_huella', '').strip().lower()
    if fijada and A.huella(pub).hex() != fijada:
        raise Rechazo('la clave de Hispa-ARM de esta Pi (huella %s) no es la apuntada en la conf (%s)'
                      % (A.huella(pub).hex(), limpio(fijada)[:16]))
    if len(mensaje) > MAX_MENSAJE_ARM:
        raise Rechazo('NUCLEO.MENSAJE demasiado grande (%d octetos)' % len(mensaje))
    try:
        lineas, c = A.pedido_revisa(mensaje, pub, otra, False, ARM_SERIES)
    except A.Mal as x:
        raise Rechazo('Hispa-ARM: ' + ' '.join(str(x).split()))     # en un renglón (registro y respuesta)
    # (F-2) además de la lista, el número de la última serie firmada (por si la
    # lista se perdiera): la serie tiene que ser MAYOR que los dos
    if c['serie'] <= lee_num('serie-arm'):
        raise Rechazo('Hispa-ARM: la serie %d NO SUBE: la última que firmó esta Pi es la %d' % (c['serie'], lee_num('serie-arm')))
    return A, k, pub, lineas, c


def resumen_arm_nucleo(p, pub):
    # lo que se enseña (consola y Telegram) es, tal cual, lo que dice «pedido»
    return '\n'.join(arm_revisa(p['NUCLEO.MENSAJE'])[3])


def firma_arm_nucleo(p, k_familia, pub_familia, cab):
    """Firma los octetos de p['NUCLEO.MENSAJE']: los mismos que se revisaron al
    preguntar (el permiso va atado a su huella) y que se VUELVEN a revisar aquí,
    en memoria, justo antes de firmar (F-3: no se relee nada de ningún sitio
    entre la revisión y la firma). La clave de la familia no pinta nada aquí."""
    m = p['NUCLEO.MENSAJE']
    A, k, pub, lineas, c = arm_revisa(m)
    firma = k.sign(m)
    # con OTRA implementación (la de arm_paquete.py, la misma regla que la placa)
    if len(firma) != 64 or not A.ed_comprueba(pub, m, firma):
        raise Rechazo('Hispa-ARM: la firma recién hecha no se comprueba: no se entrega')
    # (F-2) la serie queda apuntada ANTES de entregar la firma: la lista y el número
    linea = '%d  %d.%d.%d  %s  %s  %s\n' % ((c['serie'],) + tuple(c['version']) + (
        c['sha256_imagen'], time.strftime('%d/%m/%Y'), A.huella(pub).hex()))
    fd = os.open(ARM_SERIES, os.O_WRONLY | os.O_CREAT | os.O_APPEND | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, 'w', encoding='utf-8') as f:
        f.write(linea)
        f.flush()
        os.fsync(f.fileno())
    pon_num('serie-arm', c['serie'])
    return ({'estado': 'firmado', 'serie': str(c['serie']), 'sha256-mensaje': c['sha256_mensaje'],
             'motivo': 'núcleo de Hispa-ARM %d.%d.%d (con permiso); SHA-256 del mensaje firmado %s; '
                       'de kernel8.img %s; clave %s' % (tuple(c['version']) + (
                           c['sha256_mensaje'], c['sha256_imagen'], A.huella(pub).hex()))},
            {'NUCLEO.FIRMA': firma})


FIRMA = {'pentium-escudo': firma_pentium_escudo, 'pentium': firma_pentium,
         'versiones-refirma': firma_versiones_refirma, 'versiones': firma_versiones_nuevo,
         'h64-refirma': firma_h64_refirma, 'h64': firma_h64, 'arm-nucleo': firma_arm_nucleo}
RESUMEN = {'pentium': resumen_pentium, 'versiones': resumen_versiones, 'h64': resumen_h64,
           'arm-nucleo': resumen_arm_nucleo}


# ------------------------------------------------------------ pedidos
def lee_cabecera(datos):
    if len(datos) > 4096:
        raise Rechazo('PEDIDO.TXT demasiado grande')
    try:
        t = datos.decode('utf-8')
    except UnicodeDecodeError:
        raise Rechazo('PEDIDO.TXT no es UTF-8')
    filas = t.splitlines()
    if not filas or filas[0] != 'HISPA-FIRMA-PEDIDO 1':
        raise Rechazo('PEDIDO.TXT sin cabecera')
    cab = {}
    for l in filas[1:]:
        if '=' in l:
            k, v = l.split('=', 1)
            if k in ('tipo', 'hecho', 'nota', 'serie', 'dias'):
                cab[k] = v[:300]
    if cab.get('tipo') not in FIRMA:
        raise Rechazo('tipo de pedido desconocido: %r' % limpio(str(cab.get('tipo')))[:40])
    # (F-1) la nota se enseña en el terminal de Carlos: nada de control ni de bidi
    if tiene_control(cab.get('nota', '')):
        raise Rechazo('la nota del pedido lleva caracteres de control')
    return cab


def huella_pedido(p, cab):
    h = hashlib.sha256()
    for k in sorted(cab):
        h.update(('%s=%s\n' % (k, cab[k])).encode('utf-8'))
    for n in sorted(p):
        h.update(n.encode() + b'\0' + sha(p[n]).encode() + b'\n')
    return h.hexdigest()


def baja_pedido(vps, ident):
    """los archivos del pedido, comprobados antes de bajarlos (nombres y tamaños)"""
    l = vps.lista('pedidos/' + ident)
    if 'PEDIDO.TXT' not in l:
        return None                                    # (aún a medio dejar)
    d = os.path.join(TRABAJO, ident)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d, mode=0o700)
    if l['PEDIDO.TXT'][1] > 4096:
        raise Rechazo('PEDIDO.TXT demasiado grande')
    vps.sftp(['get pedidos/%s/PEDIDO.TXT PEDIDO.TXT' % ident], cwd=d)
    cab = lee_cabecera(open(os.path.join(d, 'PEDIDO.TXT'), 'rb').read())
    permitidos = ARCHIVOS[cab['tipo']]
    for n, (tipo, t) in l.items():
        if n in ('.', '..', 'PEDIDO.TXT'):
            continue
        if tipo != '-' or n not in permitidos or not NOMBRE_RE.match(n):
            raise Rechazo('archivo que no toca en un pedido %s: %s' % (cab['tipo'], n))
        if t > tope_de(n):
            raise Rechazo('%s demasiado grande (%d octetos)' % (n, t))
    for n, obl in permitidos.items():
        if obl and n not in l:
            raise Rechazo('falta %s en un pedido %s' % (n, cab['tipo']))
    nombres = [n for n in l if n in permitidos]
    if nombres:
        vps.sftp(['get pedidos/%s/%s %s' % (ident, n, n) for n in nombres], cwd=d)
    p = {}
    for n in nombres:
        # (F-5) el tamaño en el disco, ANTES de leerlo a memoria: ni más del tope
        # ni distinto de lo que decía la lista (por si creció durante el get)
        r = os.path.join(d, n)
        tope = tope_de(n)
        tam = os.path.getsize(r)
        if tam > tope or tam != l[n][1]:
            raise Rechazo('%s ha cambiado de tamaño mientras se bajaba (%d octetos)' % (n, tam))
        p[n] = open(r, 'rb').read()
    shutil.rmtree(d, ignore_errors=True)
    return cab, p


def responde(vps, ident, info, archivos):
    d = os.path.join(TRABAJO, 'r-' + ident)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d, mode=0o700)
    txt = ['HISPA-FIRMA-RESPUESTA 1', 'id=' + ident, 'hora=%d' % ahora(), 'firmador=' + VERSION]
    txt += ['%s=%s' % (k, str(v).replace('\n', ' ')[:500]) for k, v in info.items()]
    archivos = dict(archivos)
    archivos['RESPUESTA.TXT'] = ('\n'.join(txt) + '\n').encode('utf-8')
    for n, datos in archivos.items():
        open(os.path.join(d, n), 'wb').write(datos)
    t = '.t-' + ident
    o = ['-rm respuestas/%s/*' % t, '-rmdir respuestas/%s' % t, 'mkdir respuestas/' + t]
    o += ['put %s respuestas/%s/%s' % (n, t, n) for n in archivos if n != 'RESPUESTA.TXT']
    o += ['put RESPUESTA.TXT respuestas/%s/RESPUESTA.TXT' % t, 'rename respuestas/%s respuestas/%s' % (t, ident)]
    vps.sftp(o, cwd=d)
    shutil.rmtree(d, ignore_errors=True)
    open(os.path.join(HECHOS, ident), 'w').write(info.get('estado', '?') + '\n')


def guarda_respuesta(ident, info, archivos):
    """(F-9) deja lo firmado y su info en firmados/ID, para poder REENVIARLO si el
    envío al VPS falla justo después de firmar (si no, la ronda volvería a firmar y,
    con la serie ya subida, se rechazaría a sí misma). Guarda los 200 últimos."""
    d = os.path.join(FIRMADOS, ident)
    os.makedirs(d, mode=0o700, exist_ok=True)
    for n, b in archivos.items():
        escribe(os.path.join(d, n), b)
    meta = dict(info, _archivos=sorted(archivos))
    escribe(os.path.join(d, 'META.json'), json.dumps(meta).encode('utf-8'))
    dirs = sorted((x for x in os.listdir(FIRMADOS) if os.path.isdir(os.path.join(FIRMADOS, x))),
                  key=lambda x: os.path.getmtime(os.path.join(FIRMADOS, x)))
    for x in dirs[:-200]:
        shutil.rmtree(os.path.join(FIRMADOS, x), ignore_errors=True)


def recupera_respuesta(ident, tipo, huella):
    """(F-9) la (info, archivos) ya firmada de ese ID si está y es de este mismo
    pedido (tipo y huella); si no, None (y se firma de nuevo)."""
    d = os.path.join(FIRMADOS, ident)
    meta = os.path.join(d, 'META.json')
    if not os.path.isfile(meta):
        return None
    try:
        m = json.load(open(meta, encoding='utf-8'))
    except (OSError, ValueError):
        return None
    if m.get('tipo') != tipo or m.get('estado') != 'firmado' or m.get('huella-pedido') != huella:
        return None
    archivos = {}
    for n in m.get('_archivos', []):
        r = os.path.join(d, n)
        if not os.path.isfile(r):
            return None
        archivos[n] = open(r, 'rb').read()
    if not archivos:
        return None
    return {k: v for k, v in m.items() if k != '_archivos'}, archivos


def procesa(ident, cab, p, k, pub):
    try:
        info, archivos = FIRMA[cab['tipo']](p, k, pub, cab)
    except Rechazo as x:
        info, archivos = {'estado': 'rechazado', 'motivo': str(x)}, {}
    info['tipo'] = cab['tipo']
    info['huella-pedido'] = huella_pedido(p, cab)
    if archivos:
        info['sha256'] = ' '.join('%s:%s' % (n, sha(d)) for n, d in sorted(archivos.items()))
        guarda_respuesta(ident, info, archivos)      # (F-9) durable ANTES de enviar
    registra('%s %s %s %s%s' % (ident, cab['tipo'], info['estado'], info.get('serie', '-'), ' ' + info.get('motivo', '')))
    return info, archivos


def firma_o_recupera(ident, cab, p, k, pub):
    """(F-9) si ese ID ya se firmó antes (envío que no llegó), NO se firma otra vez:
    se reenvía lo guardado. Si no, se firma."""
    g = recupera_respuesta(ident, cab['tipo'], huella_pedido(p, cab))
    if g is not None:
        registra('%s %s ya estaba firmado: reenvío lo guardado (no se firma otra vez)' % (ident, cab['tipo']))
        return g
    return procesa(ident, cab, p, k, pub)


def ronda():
    c = lee_conf()
    os.umask(0o077)
    for x in (PENDIENTES, HECHOS, FIRMADOS, USADOS):
        os.makedirs(x, mode=0o700, exist_ok=True)
    cerrojo = open(os.path.join(ESTADO, '.cerrojo'), 'w')
    try:
        fcntl.flock(cerrojo, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        return 0
    k = privada_ed()
    pub = publica_ed(k)
    if c.get('publica_ed') and pub.hex() != c['publica_ed']:
        raise SystemExit('la llave Ed25519 no es la de la familia (%s...)' % pub.hex()[:16])
    vps = VPS(c)
    errores, ultimos, avisos = [], [], []     # avisos: salen en el estado pero NO son fallo (rc 0)
    reloj = reloj_ok()          # (F-6) 'si' | 'no' | 'nose'
    if reloj == 'no':           # el reloj NO está en hora: no se firma nada esta ronda
        errores.append('RELOJ: la Pi no tiene el reloj en hora (NTP sin sincronizar): NO se firma nada hasta que se ponga en hora')
        escribe_estado(vps, pub, errores, ultimos)
        return 1
    if reloj == 'nose':         # no se pudo saber: no se bloquea, ni es fallo del servicio; solo se avisa
        avisos.append('RELOJ: no se ha podido comprobar que el reloj de la Pi esté en hora (ni timesyncd ni timedatectl): se firma, pero conviene revisarlo')
    pedidos = sorted(n for n, (t, _) in vps.lista('pedidos').items() if t == 'd' and ID_RE.match(n))
    respondidos = {n for n in vps.lista('respuestas') if ID_RE.match(n)}
    for ident in pedidos:
        if ident in respondidos or os.path.exists(os.path.join(HECHOS, ident)):
            continue
        try:
            pend = os.path.join(PENDIENTES, ident)
            if os.path.isdir(pend):                    # esperando permiso
                cab = lee_cabecera(open(os.path.join(pend, 'PEDIDO.TXT'), 'rb').read())
                p = {n: open(os.path.join(pend, n), 'rb').read() for n in os.listdir(pend)
                     if n in ARCHIVOS[cab['tipo']]}
                ap = os.path.join(APROBADOS, ident)
                motivo = None
                tg_rechaza = os.path.join(ESTADO, 'tg-rechaza-' + ident)
                if os.path.exists(os.path.join(USADOS, ident)):
                    motivo = 'este permiso ya se gastó una vez (no se firma dos veces lo mismo)'
                elif os.path.exists(os.path.join(pend, 'RECHAZADO')):
                    motivo = 'rechazado en la Pi'
                elif os.path.exists(tg_rechaza):      # (T-8) «No» por Telegram deja la orden en estado/
                    motivo = 'rechazado por Telegram'
                elif id_viejo(ident):
                    motivo = 'el pedido tiene fecha de más de %d horas' % ID_MAX_HORAS
                elif ahora() - os.path.getmtime(os.path.join(pend, 'PEDIDO.TXT')) > ESPERA_MAX:
                    motivo = 'nadie lo ha aprobado en 24 horas'
                caducado = motivo is not None and not motivo.startswith(('este permiso', 'rechazado'))
                dado = None             # la huella del permiso, si lo hay y está entero
                if not motivo and os.path.exists(ap):
                    t = open(ap).read()
                    if t.endswith('\n') and t.split():
                        dado = t.split()[0]
                        if dado != huella_pedido(p, cab):
                            # el permiso se dio para OTRO contenido: lo que hay ahora
                            # en pendientes/ no es lo que se enseñó. No se firma.
                            motivo = 'el pedido no es el que se aprobó (ha cambiado desde el permiso): NO se firma'
                if motivo:
                    registra('%s %s rechazado - %s' % (ident, cab['tipo'], motivo))
                    if caducado:
                        # para que quien avisó (Telegram) diga que ha caducado sin respuesta
                        try:
                            escribe(os.path.join(ESTADO, 'tg-caducado-' + ident),
                                    ('%s\n%s\n' % (cab['tipo'], motivo)).encode('utf-8'), 0o644)
                        except OSError:
                            pass
                    responde(vps, ident, {'estado': 'rechazado', 'tipo': cab['tipo'], 'motivo': motivo}, {})
                    try:
                        os.unlink(ap)
                    except OSError:
                        pass
                    shutil.rmtree(pend)
                elif dado is not None:
                    info, archivos = firma_o_recupera(ident, cab, p, k, pub)   # (F-9)
                    info['aprobado'] = limpio(open(ap).read().strip()[65:][:200])
                    responde(vps, ident, info, archivos)
                    # (F-3) permiso de un solo uso: lo marcamos gastado y lo borramos
                    open(os.path.join(USADOS, ident), 'w').close()
                    try:
                        os.unlink(ap)
                    except OSError:
                        pass
                    shutil.rmtree(pend)
                    ultimos.append('%s %s %s' % (ident, cab['tipo'], info['estado']))
                continue
            if id_viejo(ident):     # (F-3) un pedido nuevo con fecha vieja: fuera
                registra('%s rechazado - pedido con fecha de más de %d horas' % (ident, ID_MAX_HORAS))
                responde(vps, ident, {'estado': 'rechazado', 'motivo': 'el pedido tiene fecha de más de %d horas' % ID_MAX_HORAS}, {})
                continue
            try:
                r = baja_pedido(vps, ident)
            finally:
                shutil.rmtree(os.path.join(TRABAJO, ident), ignore_errors=True)
            if r is None:
                continue
            cab, p = r
            if cab['tipo'] in AUTOMATICOS:
                info, archivos = firma_o_recupera(ident, cab, p, k, pub)   # (F-9)
                responde(vps, ident, info, archivos)
                ultimos.append('%s %s %s' % (ident, cab['tipo'], info['estado']))
            else:
                try:
                    res = RESUMEN[cab['tipo']](p, pub)
                except Rechazo as x:
                    registra('%s %s rechazado %s' % (ident, cab['tipo'], x))
                    responde(vps, ident, {'estado': 'rechazado', 'tipo': cab['tipo'], 'motivo': str(x)}, {})
                    continue
                os.makedirs(pend, mode=0o700)
                for n, d in p.items():
                    escribe(os.path.join(pend, n), d)
                escribe(os.path.join(pend, 'RESUMEN.TXT'), limpio(res + '\nhuella del pedido: %s\nnota: %s\n'
                                                            % (huella_pedido(p, cab), cab.get('nota', ''))).encode('utf-8'))
                escribe(os.path.join(pend, 'PEDIDO.TXT'), lee_cab_bytes(cab))
                # (F-3 de Hispa-ARM) queda escrito QUÉ se va a preguntar: la huella del
                # pedido (a la que va atado el permiso) y el SHA-256 de cada archivo de
                # la copia propia (pendientes/ID, solo de esta Pi)
                registra('%s %s espera permiso; huella del pedido %s; %s' % (
                    ident, cab['tipo'], huella_pedido(p, cab),
                    ' '.join('SHA-256 de %s %s' % (n, sha(p[n])) for n in sorted(p))))
        except Rechazo as x:
            registra('%s rechazado %s' % (ident, x))
            try:
                responde(vps, ident, {'estado': 'rechazado', 'motivo': str(x)}, {})
            except OSError as y:
                errores.append('%s: %s' % (ident, y))
        except OSError as x:
            errores.append('%s: %s' % (ident, x))
    # limpieza: lo hecho que el VPS ya ha recogido
    for n in os.listdir(HECHOS):
        if n not in pedidos and ahora() - os.path.getmtime(os.path.join(HECHOS, n)) > 3600:
            os.unlink(os.path.join(HECHOS, n))
    for n in os.listdir(PENDIENTES):
        if n not in pedidos:
            shutil.rmtree(os.path.join(PENDIENTES, n), ignore_errors=True)
    # (F-3) permisos gastados: se guardan más que ID_MAX_HORAS (por si el pedido
    # sigue en el VPS) y luego se tiran; los aprobados sueltos de pedidos que ya
    # no están, también
    for n in os.listdir(USADOS):
        f = id_fecha(n)
        if n not in pedidos and (f is None or ahora() - f > 7 * 86400):
            os.unlink(os.path.join(USADOS, n))
    # aprobados/ lo escribe root (aprueba) y es 750: hispafirma puede que no
    # pueda borrar ahí. Lo intenta, pero sin reventar si no puede (la reutilización
    # ya la corta el marcador de «usados»); la poda de verdad la hace «aprueba».
    for n in os.listdir(APROBADOS):
        if n not in pedidos and id_viejo(n):
            try:
                os.unlink(os.path.join(APROBADOS, n))
            except OSError:
                pass
    # (T-8) marcas de Telegram (tg-rechaza-ID, tg-avisado-ID) de pedidos que ya no
    # están. Mientras haya un «tg-caducado-ID» sin decir, su «avisado» se queda (lo
    # necesita el servicio de Telegram para decir que caducó; los borra él); si
    # nadie lo dice en dos días, fuera los dos.
    for n in os.listdir(ESTADO):
        r = os.path.join(ESTADO, n)
        try:
            if n.startswith('tg-caducado-'):
                if ahora() - os.path.getmtime(r) > 2 * 86400:
                    os.unlink(r)
            elif n.startswith(('tg-rechaza-', 'tg-avisado-')) and n.split('-', 2)[-1] not in pedidos:
                c2 = os.path.join(ESTADO, 'tg-caducado-' + n.split('-', 2)[-1])
                if not (n.startswith('tg-avisado-') and os.path.exists(c2)):
                    os.unlink(r)
        except OSError:
            pass
    # el estado (y la vigía) ven errores y avisos; el código de salida SOLO depende
    # de los errores de verdad: un reloj «nose» no debe dejar el servicio «failed»
    escribe_estado(vps, pub, errores + avisos, ultimos)
    return 1 if errores else 0


def lee_cab_bytes(cab):
    return ('HISPA-FIRMA-PEDIDO 1\n' + ''.join('%s=%s\n' % kv for kv in sorted(cab.items()))).encode('utf-8')


def escribe_estado(vps, pub, errores, ultimos):
    l = ['HISPA-FIRMA-ESTADO 1', 'hora=%d' % ahora(), 'firmador=' + VERSION,
         'ed25519=' + pub.hex(), 'mldsa65=' + huella_pq()]
    for n in sorted(os.listdir(PENDIENTES)):
        try:
            cab = lee_cabecera(open(os.path.join(PENDIENTES, n, 'PEDIDO.TXT'), 'rb').read())
            l.append('espera=%s %s %d' % (n, cab['tipo'], int(os.path.getmtime(os.path.join(PENDIENTES, n, 'PEDIDO.TXT')))))
        except (OSError, Rechazo):
            pass
    l += ['hecho=' + limpio(x) for x in ultimos]
    l += ['error=' + limpio(x.replace('\n', ' ')[:300]) for x in errores]
    escribe(os.path.join(ESTADO, 'ESTADO.TXT'), ('\n'.join(l) + '\n').encode())
    vps.sftp(['put %s estado/.ESTADO.TXT' % os.path.join(ESTADO, 'ESTADO.TXT'),
              'rename estado/.ESTADO.TXT estado/ESTADO.TXT'])


# ------------------------------------------------------------ órdenes de root
def aprueba(ident, si):
    if os.geteuid() != 0:
        raise SystemExit('aprobar es solo de root (sudo hispa-firma aprueba ID)')
    if not ID_RE.match(ident):
        raise SystemExit('ID mal escrito')
    # (F-3) poda (como root) de permisos y marcas viejas, que la ronda no puede borrar
    for n in list(os.listdir(APROBADOS)):
        if id_viejo(n):
            try:
                os.unlink(os.path.join(APROBADOS, n))
            except OSError:
                pass
    if id_viejo(ident):     # (F-3)
        raise SystemExit('el pedido %s tiene fecha de más de %d horas: pídelo otra vez' % (ident, ID_MAX_HORAS))
    if os.path.exists(os.path.join(USADOS, ident)):
        raise SystemExit('el permiso de %s ya se gastó: pídelo otra vez' % ident)
    pend = os.path.join(PENDIENTES, ident)
    if not os.path.isdir(pend):
        raise SystemExit('no hay ningún pedido %s esperando (hispa-firma estado)' % ident)
    print(limpio(open(os.path.join(pend, 'RESUMEN.TXT'), encoding='utf-8').read()))      # (F-1)
    cab = lee_cabecera(open(os.path.join(pend, 'PEDIDO.TXT'), 'rb').read())
    p = {n: open(os.path.join(pend, n), 'rb').read() for n in os.listdir(pend) if n in ARCHIVOS[cab['tipo']]}
    if not si:
        print('Para firmarlo: sudo hispa-firma aprueba %s --si' % ident)
        return 0
    quien = os.environ.get('SUDO_USER', 'root')
    fd = os.open(os.path.join(APROBADOS, ident), os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o640)
    with os.fdopen(fd, 'w') as f:
        f.write('%s %s %s\n' % (huella_pedido(p, cab), quien, hora()))
    import grp
    os.chown(os.path.join(APROBADOS, ident), 0, grp.getgrnam('hispafirma').gr_gid)
    registra('%s %s APROBADO por %s' % (ident, cab['tipo'], quien))
    print('aprobado: se firma ahora (systemctl start hispa-firma.service)')
    subprocess.run(['systemctl', 'start', '--no-block', 'hispa-firma.service'])
    return 0


def rechaza(ident):
    if os.geteuid() != 0:
        raise SystemExit('solo root')
    pend = os.path.join(PENDIENTES, ident)
    if not ID_RE.match(ident) or not os.path.isdir(pend):
        raise SystemExit('no hay ningún pedido %s esperando' % ident)
    open(os.path.join(pend, 'RECHAZADO'), 'w').close()
    subprocess.run(['systemctl', 'start', '--no-block', 'hispa-firma.service'])
    print('rechazado')
    return 0


def estado():       # (F-1) todo lo que se enseña, limpio
    print(limpio(open(os.path.join(ESTADO, 'ESTADO.TXT')).read()) if os.path.exists(os.path.join(ESTADO, 'ESTADO.TXT')) else '(sin estado aún)')
    if os.path.isdir(PENDIENTES):
        for n in sorted(os.listdir(PENDIENTES)):
            if ID_RE.match(n):
                print('--- esperando permiso: %s' % n)
                print(limpio(open(os.path.join(PENDIENTES, n, 'RESUMEN.TXT'), encoding='utf-8').read()))
    if os.path.exists(REGISTRO):
        print('--- últimas líneas del registro')
        print(limpio(''.join(open(REGISTRO, encoding='utf-8').readlines()[-15:])))
    return 0


def publicas():
    k = privada_ed()
    print('ed25519 %s' % publica_ed(k).hex())
    print('mldsa65 huella %s' % huella_pq())
    if os.path.exists(LLAVE_ARM):       # la principal de Hispa-ARM (para incrustar y apuntar)
        try:
            _, pa = arm_privada()
            print('arm-principal %s huella %s' % (pa.hex(), arm_herramienta().huella(pa).hex()))
        except Rechazo as x:
            print('arm-principal: %s' % x)
    return 0


def main(a):
    if len(a) < 2:
        print(open(__file__, encoding='utf-8').read().split('import fcntl')[0])
        return 2
    o = a[1]
    if o == 'ronda':
        if os.geteuid() == 0:
            raise SystemExit('la ronda la hace el usuario hispafirma: systemctl start hispa-firma.service')
        return ronda()
    if o == 'estado':
        return estado()
    if o == 'aprueba' and len(a) > 2:
        return aprueba(a[2], '--si' in a[3:])
    if o == 'rechaza' and len(a) > 2:
        return rechaza(a[2])
    if o == 'publicas':
        return publicas()
    print('no sé «%s»' % o)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
