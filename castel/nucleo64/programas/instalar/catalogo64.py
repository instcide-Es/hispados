#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/catalogo64.py - Hispa-64, etapa 12
# (docs/64/HISPA-64.md, sección 29): hacer lo que se publica en
# http(s)://actualiza.hispados.es/64/ para ACTUALIZAR: el sistema (.H64), los
# paquetes (.H64P), el catálogo (CATALOGO.TXT) y sus DOS firmas
# (CATALOGO.FIR: Ed25519 como hpq.py de Hispa-Pentium, con la misma clave de
# la familia, y [Hispa-Servidor] la poscuántica ML-DSA-65, con FIRMAPQ:
# nucleo64/firma/firmapq.c; ACTUALIZAR quiere las dos). Las privadas NO
# están en el repositorio.
#
#   catalogo64.py clave PRIVADA          un par de claves nuevo (las pruebas): la
#                                        Ed25519 a PRIVADA y la ML-DSA-65 a
#                                        PRIVADA.mldsa65 (600 las dos); dice la
#                                        pública Ed25519
#   catalogo64.py publica PRIVADA        la pública Ed25519 (64 cifras)
#   catalogo64.py publicapq PRIVADA      la pública ML-DSA-65 (3904 cifras; de
#                                        PRIVADA.mldsa65, o de PRIVADA si ya lo es)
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
#   catalogo64.py firma CARPETA PRIVADA [PRIVADA_PQ] [--dias N]
#       CATALOGO.FIR, dos líneas: «ed25519 » y 128 cifras, y «mldsa65 » y 6618
#       (la «hedged»); PRIVADA_PQ, si no se dice, PRIVADA.mldsa65. Antes de
#       dejarlo, comprueba las dos. Antes de firmar pone en CATALOGO.TXT
#       «caduca=» (UTC: dentro de N días, 90 si no se dice; dice cuál y
#       cuándo volver a firmar): ACTUALIZAR avisa cuando le quedan menos de 30
#       días y no usa un catálogo caducado (con 7 días de margen) ni uno sin
#       ella. Hay que volver a firmar antes de que caduque (aunque no
#       cambie nada): si no, los equipos dejan de actualizar
#   catalogo64.py comprueba CARPETA PUBLICA [PUBLICA_PQ]
#       las dos firmas: PUBLICA, las 64 cifras o un clave.cas; PUBLICA_PQ, las
#       3904 cifras o un archivo con ellas (o una clave_mldsa65.h); si no se
#       dice y PUBLICA es un clave.cas, la de nucleo64/firma/clave_mldsa65.h
# El formato de la clave privada Ed25519: el de hpq.py (64 cifras
# hexadecimales: la semilla); el de la ML-DSA-65, el de FIRMAPQ («ML-DSA-65 »
# y 64 cifras: la semilla ξ). FIRMAPQ: el de la variable FIRMAPQ o, si no,
# se compila solo (gcc) en build/firmapq/FIRMAPQ.
import hashlib
import io
import os
import re
import subprocess
import sys
import tarfile
import time

RAIZ = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))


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


def firmapq():
    """la ruta de FIRMAPQ (se compila si no está o es más viejo que sus fuentes)"""
    if os.environ.get('FIRMAPQ'):
        return os.environ['FIRMAPQ']
    ssh = os.path.join(RAIZ, 'castel', 'nucleo32', 'ssh')
    fuentes = [os.path.join(RAIZ, 'castel', 'nucleo64', 'firma', 'firmapq.c')] + \
        [os.path.join(ssh, x) for x in ('mldsa65.c', 'mldsa65.h', 'keccak.h')]
    b = os.path.join(RAIZ, 'build', 'firmapq')
    x = os.path.join(b, 'FIRMAPQ')
    if not os.path.exists(x) or any(os.path.getmtime(f) > os.path.getmtime(x) for f in fuentes):
        os.makedirs(b, exist_ok=True)
        r = subprocess.run(['gcc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-I', ssh, '-o', x + '.nuevo', fuentes[0], fuentes[1]],
                           capture_output=True, text=True)
        if r.returncode:
            falla('no se puede compilar FIRMAPQ: ' + r.stderr.strip()[:400])
        os.replace(x + '.nuevo', x)
    return x


def pq(*a):
    r = subprocess.run([firmapq()] + list(a), capture_output=True, text=True)
    if r.returncode not in (0, 1) or (r.returncode == 1 and a[0] != 'comprueba'):
        falla('FIRMAPQ %s: %s' % (a[0], r.stderr.strip()))
    return r


def privada_pq(privada):
    """la privada ML-DSA-65 que va con PRIVADA (la Ed25519): PRIVADA.mldsa65, o PRIVADA si ya lo es"""
    try:
        if open(privada).read(10) == 'ML-DSA-65 ':
            return privada
    except OSError:
        pass
    return privada + '.mldsa65'


def publica_pq(x):
    """las 3904 cifras de la pública ML-DSA-65 (de cifras, de un archivo o de una privada)"""
    return pq('publica', x).stdout.strip()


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


CADUCA_DIAS = 90   # (decidido 07/12/2026: 90 días; ACTUALIZAR avisa cuando quedan 30, y da 7 de margen)


def pon_caduca(cat, dias):
    """«caduca=AAAA-MM-DDThh:mm:ssZ» (UTC, dentro de «dias») en CATALOGO.TXT,
    detrás de «serie=» (la de antes, si había, se quita): va dentro de lo
    firmado, y ACTUALIZAR no usa un catálogo que haya pasado de ella (con 7 días
    de margen) ni uno sin ella. Así, volver a firmar (aunque no cambie nada más)
    es lo que lo mantiene vivo"""
    filas = [x for x in re.split(r'\r?\n', open(cat, 'rb').read().decode('utf-8')) if x and not x.startswith('caduca=')]
    fecha = time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime(time.time() + dias * 86400))
    i = next((j + 1 for j, x in enumerate(filas) if x.startswith('serie=')), 1)
    filas.insert(i, 'caduca=' + fecha)
    with open(cat + '.nuevo', 'w', newline='') as f:
        f.write(''.join(x + '\r\n' for x in filas))
    os.replace(cat + '.nuevo', cat)
    return fecha


def firma(carpeta, privada, privada_q=None, dias=CADUCA_DIAS):
    k = lee_privada(privada)
    kq = privada_q or privada_pq(privada)
    if not os.path.isfile(kq):
        falla('falta la clave ML-DSA-65 (%s): hacen falta las dos firmas' % kq)
    if not 1 <= dias <= 366:
        falla('--dias: de 1 a 366')
    cat = os.path.join(carpeta, 'CATALOGO.TXT')
    fecha = pon_caduca(cat, dias)
    print('caduca=%s' % fecha)
    hasta = time.time() + dias * 86400
    print('calendario: ACTUALIZAR avisa desde el %s (quedan 30 días); vuelva a firmar ANTES del %s; '
          'después del %s (7 días de margen) los equipos dejan de usarlo'
          % (time.strftime('%Y-%m-%d', time.gmtime(hasta - 30 * 86400)), fecha[:10],
             time.strftime('%Y-%m-%d', time.gmtime(hasta + 7 * 86400))))
    d = open(cat, 'rb').read()
    fq = pq('firma', kq, cat).stdout.strip()
    if not re.fullmatch(r'[0-9a-f]{6618}', fq):
        falla('FIRMAPQ no ha dado una firma ML-DSA-65')
    fir = os.path.join(carpeta, 'CATALOGO.FIR')
    with open(fir + '.nuevo', 'wb') as f:
        # (la Ed25519 primero: el ACTUALIZAR de antes solo mira la primera línea)
        f.write(b'ed25519 ' + k.sign(d).hex().encode() + b'\r\n' + b'mldsa65 ' + fq.encode() + b'\r\n')
    os.replace(fir + '.nuevo', fir)
    bien_ed, bien_pq = comprueba(carpeta, publica_de(k).hex(), publica_pq(kq))
    if not (bien_ed and bien_pq):
        os.unlink(fir)
        falla('la firma recién hecha no se comprueba (Ed25519 %s, ML-DSA-65 %s): no se deja' % (bien_ed, bien_pq))


# [0.17, revisión de Claude 1] lo mismo que firmacat.c (FIRMACAT_MAX_FIR y
# FIRMACAT_MAX_LIN de firmacat.h): CATALOGO.FIR de 32768 octetos como mucho y,
# de cada firma, hasta 3 líneas (para cambiar de clave); vale la que case
MAX_FIR = 32768
MAX_LIN = 3
LARGO = {'ed25519': 128, 'mldsa65': 6618}


def lineas_fir(fir, nombre):
    """las cifras de las líneas «nombre ...» de CATALOGO.FIR: [] si no hay;
    None si alguna está mal hecha o hay más de MAX_LIN (como firmacat.c)"""
    v = []
    for x in fir.split(b'\n'):
        if x.endswith(b'\r'):
            x = x[:-1]
        if not x.startswith(nombre.encode() + b' ') or len(x) <= len(nombre) + 1:
            continue
        h = x[len(nombre) + 1:]
        if len(v) == MAX_LIN or len(h) != LARGO[nombre] or not re.fullmatch(rb'[0-9a-fA-F]+', h):
            return None
        v.append(h.decode())
    return v


def comprueba(carpeta, publica, publica_q=None):
    """(Ed25519 buena, ML-DSA-65 buena): de cada una, vale si alguna de sus
    líneas (hasta 3) casa con la clave, como ACTUALIZAR (firmacat.c)"""
    ed25519, _ = _ed()
    if os.path.isfile(publica):
        t = open(publica, encoding='utf-8').read()
        pub = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', t.split('pública')[-1])[:32])
        if publica_q is None:
            publica_q = os.path.join(RAIZ, 'castel', 'nucleo64', 'firma', 'clave_mldsa65.h')
    else:
        pub = bytes.fromhex(publica)
    cat = os.path.join(carpeta, 'CATALOGO.TXT')
    d = open(cat, 'rb').read()
    fir = open(os.path.join(carpeta, 'CATALOGO.FIR'), 'rb').read()
    if len(fir) > MAX_FIR:
        return False, False
    led, lpq = lineas_fir(fir, 'ed25519'), lineas_fir(fir, 'mldsa65')
    if led is None or lpq is None:
        return False, False
    bien_ed = False
    for h in led:
        try:
            ed25519.Ed25519PublicKey.from_public_bytes(pub).verify(bytes.fromhex(h), d)
            bien_ed = True
        except Exception:
            pass
    bien_pq = False
    if publica_q:
        import tempfile
        for h in lpq:
            # (fuera de la carpeta del catálogo: puede ser de solo leer, y lo
            # de dentro se publica)
            fd, t = tempfile.mkstemp(prefix='comprueba-pq-', suffix='.fir')
            try:
                with os.fdopen(fd, 'w') as f:
                    f.write('mldsa65 ' + h + '\n')
                if pq('comprueba', publica_q, cat, t).returncode == 0:
                    bien_pq = True
            finally:
                os.unlink(t)
    return bien_ed, bien_pq


def main(a):
    if len(a) < 2:
        print(open(__file__, encoding='utf-8').read().split('import hashlib')[0])
        return 2
    o = a[1]
    if o == 'clave':
        ed25519, s = _ed()
        if os.path.exists(a[2]):
            falla('%s ya existe: no se pisa una clave' % a[2])
        if os.path.exists(a[2] + '.mldsa65'):
            falla('%s ya existe: no se pisa una clave' % (a[2] + '.mldsa65'))
        k = ed25519.Ed25519PrivateKey.generate()
        fd = os.open(a[2], os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, 'w') as f:
            f.write(k.private_bytes(s.Encoding.Raw, s.PrivateFormat.Raw, s.NoEncryption()).hex() + '\n')
        pq('clave', a[2] + '.mldsa65')
        print(publica_de(k).hex())
    elif o == 'publica':
        print(publica_de(lee_privada(a[2])).hex())
    elif o == 'publicapq':
        print(publica_pq(privada_pq(a[2])))
    elif o == 'sistema':
        sistema(a[2], a[3], a[4], a[5], a[6])
    elif o == 'paquete':
        paquete(a[2], a[3], a[4], a[5], a[6:])
    elif o == 'catalogo':
        print('serie=%d' % catalogo(a[2], int(a[4]) if len(a) > 4 and a[3] == '--serie' else None))
    elif o == 'firma':
        dias = CADUCA_DIAS
        if '--dias' in a:
            i = a.index('--dias')
            if i + 1 >= len(a) or not a[i + 1].isdigit():
                falla('--dias N (los días que vale el catálogo)')
            dias = int(a[i + 1])
            a = a[:i] + a[i + 2:]
        firma(a[2], a[3], a[4] if len(a) > 4 else None, dias)
    elif o == 'comprueba':
        bien_ed, bien_pq = comprueba(a[2], a[3], a[4] if len(a) > 4 else None)
        print('las dos firmas son buenas (Ed25519 y ML-DSA-65)' if bien_ed and bien_pq else
              'la firma NO es buena (Ed25519 %s, ML-DSA-65 %s)' % ('buena' if bien_ed else 'MALA o no está',
                                                                   'buena' if bien_pq else 'MALA o no está'))
        return 0 if bien_ed and bien_pq else 1
    else:
        falla('no sé «%s»' % o)
    return 0


sys.exit(main(sys.argv))
