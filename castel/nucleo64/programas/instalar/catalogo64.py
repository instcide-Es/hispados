#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/catalogo64.py - Hispa-64, etapa 12
# (docs/64/HISPA-64.md, sección 29): hacer lo que se publica en
# http(s)://actualiza.hispados.es/64/ para ACTUALIZAR: el sistema (.H64), los
# paquetes (.H64P), el catálogo (CATALOGO.TXT) y su firma (CATALOGO.FIR,
# Ed25519 como hpq.py de Hispa-Pentium: con la misma clave de la familia; la
# privada NO está en el repositorio).
#
#   catalogo64.py clave PRIVADA          una clave nueva (las pruebas): la privada
#                                        al archivo (600), y dice la pública
#   catalogo64.py publica PRIVADA        la pública (64 cifras)
#   catalogo64.py sistema SALIDA.H64 VERSIÓN HISPA64.BIN HISPA64.SIM CARPETA
#       el sistema: un tar (ustar) con VERSION, HISPA64.BIN, HISPA64.SIM,
#       prog/ (los archivos de CARPETA: los programas de la unidad, sin
#       HISPA64.SIM; los .xz, tal cual: GRUB los abre al cargarlos) y SUMAS.TXT
#       (la SHA-256 de cada uno); [etapa 13] de una imagen firmada, también
#       HISPA64.BIN.sig, HISPA64.SIM.sig y modulos-firmado.cfg (con su .sig),
#       si están al lado del núcleo (las prog/*.sig van con los programas)
#   catalogo64.py paquete SALIDA.H64P NOMBRE VERSIÓN "DESCRIPCIÓN" ARCHIVO...
#       un paquete: INFO.TXT, prog/ARCHIVO... y SUMAS.TXT
#   catalogo64.py catalogo CARPETA [--serie N]
#       CATALOGO.TXT con los .H64 (el más nuevo) y los .H64P de CARPETA;
#       «serie=»: N, o la de antes más uno (y como poco los segundos desde 1970)
#   catalogo64.py firma CARPETA PRIVADA  CATALOGO.FIR («ed25519 » y 128 cifras)
#   catalogo64.py comprueba CARPETA PUBLICA   (las 64 cifras, o un clave.cas)
# El formato de la clave privada: el de hpq.py (64 cifras hexadecimales: la
# semilla de Ed25519).
import hashlib
import io
import os
import re
import sys
import tarfile
import time


def falla(t):
    print('catalogo64.py: ' + t, file=sys.stderr)
    sys.exit(1)


def _ed():
    try:
        from cryptography.hazmat.primitives.asymmetric import ed25519
        from cryptography.hazmat.primitives import serialization
    except ImportError:
        falla('para firmar hace falta el módulo «cryptography» de Python')
    return ed25519, serialization


def lee_privada(ruta):
    ed25519, _ = _ed()
    t = open(ruta).read().strip()
    if not re.match(r'^[0-9a-f]{64}$', t):
        falla('%s no es una clave privada (64 cifras hexadecimales)' % ruta)
    return ed25519.Ed25519PrivateKey.from_private_bytes(bytes.fromhex(t))


def publica_de(k):
    _, s = _ed()
    return k.public_key().public_bytes(s.Encoding.Raw, s.PublicFormat.Raw)


def sha(d):
    return hashlib.sha256(d).hexdigest()


def tar_de(salida, archivos):
    """archivos: [(nombre en el tar, octetos)] y SUMAS.TXT detrás"""
    sumas = ''.join('%s  %s\n' % (sha(d), n) for n, d in archivos)
    with tarfile.open(salida, 'w', format=tarfile.USTAR_FORMAT) as t:
        for n, d in archivos + [('SUMAS.TXT', sumas.encode())]:
            i = tarfile.TarInfo(n)
            i.size = len(d)
            i.mode = 0o644
            i.mtime = 0
            t.addfile(i, io.BytesIO(d))


def sistema(salida, version, nucleo, sim, carpeta):
    a = [('VERSION', (version + '\n').encode()), ('HISPA64.BIN', open(nucleo, 'rb').read()),
         ('HISPA64.SIM', open(sim, 'rb').read().ljust(1052672, b'\0'))]   # ([0.13.0] relleno: como imagen.sh)
    # [etapa 13] de una imagen firmada (imagen.sh con FIRMA=): las firmas del
    # núcleo y de sus nombres, y la lista de los programas para el GRUB firmado
    d = os.path.dirname(os.path.abspath(nucleo))
    for x, r in (('HISPA64.BIN.sig', nucleo + '.sig'), ('HISPA64.SIM.sig', sim + '.sig'),
                 ('modulos-firmado.cfg', os.path.join(d, 'modulos-firmado.cfg')),
                 ('modulos-firmado.cfg.sig', os.path.join(d, 'modulos-firmado.cfg.sig'))):
        if os.path.isfile(r):
            a.append((x, open(r, 'rb').read()))
    # [0.13.0] sin firmas, los de menos de 1 MB juntos en HISPA64.PAQ (como
    # imagen.sh: GRUB 2.12 se pisaba el trampolín con muchos módulos pequeños)
    # (con firmas, o si ya trae su paquete, tal cual)
    firmado = any(n.endswith('.sig') or n == 'HISPA64.PAQ' for n in os.listdir(carpeta))
    pequeños = []
    for n in sorted(os.listdir(carpeta)):
        r = os.path.join(carpeta, n)
        if os.path.isfile(r) and n != 'HISPA64.SIM':
            x = open(r, 'rb').read()
            if not firmado and not n.endswith('.xz') and len(x) < 1024 * 1024 and len(n.encode()) <= 47:
                pequeños.append((n, x))
            else:
                a.append(('prog/' + n, x))
    if pequeños:
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
        import paquete
        a.append(('prog/HISPA64.PAQ', paquete.junta(pequeños)))
    tar_de(salida, a)


def paquete(salida, nombre, version, desc, archivos):
    if not re.match(r'^[a-z0-9_-]{1,15}$', nombre):
        falla('el nombre del paquete: de 1 a 15 letras (a-z, 0-9, - y _)')
    a = [('INFO.TXT', ('nombre=%s\nversion=%s\ndescripcion=%s\n' % (nombre, version, desc)).encode())]
    for r in archivos:
        a.append(('prog/' + os.path.basename(r), open(r, 'rb').read()))
    tar_de(salida, a)


def dentro(ruta, nombre):
    with tarfile.open(ruta) as t:
        return t.extractfile(nombre).read().decode()


def numeros(v):
    return [int(x) for x in v.split('.')]


def catalogo(carpeta, serie=None):
    filas = ['HISPA64-CATALOGO 1']
    ruta = os.path.join(carpeta, 'CATALOGO.TXT')
    vieja = 0
    if os.path.exists(ruta):
        m = re.search(r'^serie=(\d+)', open(ruta).read(), re.M)
        vieja = int(m.group(1)) if m else 0
    if serie is None:
        serie = max(vieja + 1, int(time.time()))
    filas.append('serie=%d' % serie)
    mejor = None
    paqs = []
    for n in sorted(os.listdir(carpeta)):
        r = os.path.join(carpeta, n)
        d = open(r, 'rb').read() if n.endswith(('.H64', '.H64P')) else None
        if n.endswith('.H64'):
            v = dentro(r, 'VERSION').strip()
            if mejor is None or numeros(v) > numeros(mejor[0]):
                mejor = (v, n, len(d), sha(d))
        elif n.endswith('.H64P'):
            info = dict(x.split('=', 1) for x in dentro(r, 'INFO.TXT').splitlines() if '=' in x)
            paqs.append('paquete=%s %s %s %d %s %s' % (info['nombre'], info['version'], n, len(d), sha(d), info.get('descripcion', '')))
    if mejor:
        filas.append('sistema=%s %s %d %s' % mejor)
    filas += paqs
    with open(ruta, 'w', newline='') as f:
        f.write(''.join(x + '\r\n' for x in filas))
    return serie


def firma(carpeta, privada):
    k = lee_privada(privada)
    d = open(os.path.join(carpeta, 'CATALOGO.TXT'), 'rb').read()
    with open(os.path.join(carpeta, 'CATALOGO.FIR'), 'wb') as f:
        f.write(b'ed25519 ' + k.sign(d).hex().encode() + b'\r\n')


def comprueba(carpeta, publica):
    ed25519, _ = _ed()
    if os.path.isfile(publica):
        t = open(publica, encoding='utf-8').read()
        pub = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', t.split('pública')[-1])[:32])
    else:
        pub = bytes.fromhex(publica)
    d = open(os.path.join(carpeta, 'CATALOGO.TXT'), 'rb').read()
    f = open(os.path.join(carpeta, 'CATALOGO.FIR'), 'rb').read().split()
    try:
        ed25519.Ed25519PublicKey.from_public_bytes(pub).verify(bytes.fromhex(f[1].decode()), d)
        return True
    except Exception:
        return False


def main(a):
    if len(a) < 2:
        print(open(__file__, encoding='utf-8').read().split('import hashlib')[0])
        return 2
    o = a[1]
    if o == 'clave':
        ed25519, s = _ed()
        if os.path.exists(a[2]):
            falla('%s ya existe: no se pisa una clave' % a[2])
        k = ed25519.Ed25519PrivateKey.generate()
        fd = os.open(a[2], os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, 'w') as f:
            f.write(k.private_bytes(s.Encoding.Raw, s.PrivateFormat.Raw, s.NoEncryption()).hex() + '\n')
        print(publica_de(k).hex())
    elif o == 'publica':
        print(publica_de(lee_privada(a[2])).hex())
    elif o == 'sistema':
        sistema(a[2], a[3], a[4], a[5], a[6])
    elif o == 'paquete':
        paquete(a[2], a[3], a[4], a[5], a[6:])
    elif o == 'catalogo':
        print('serie=%d' % catalogo(a[2], int(a[4]) if len(a) > 4 and a[3] == '--serie' else None))
    elif o == 'firma':
        firma(a[2], a[3])
    elif o == 'comprueba':
        bien = comprueba(a[2], a[3])
        print('la firma es buena' if bien else 'la firma NO es buena')
        return 0 if bien else 1
    else:
        falla('no sé «%s»' % o)
    return 0


sys.exit(main(sys.argv))
