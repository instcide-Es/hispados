#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# =============================================================================
#  tools/firma-pi/vps/pide_firma.py - el lado del VPS de la firma en la Pi.
#  El VPS NO tiene las llaves privadas: deja un pedido en
#  /srv/hispa-firma/pedidos/<ID>/, la Pi (la Pi de las firmas) lo recoge por sftp,
#  lo comprueba, lo firma y deja la respuesta en /srv/hispa-firma/respuestas/<ID>/.
#  Este programa espera la respuesta y COMPRUEBA la firma con las públicas de
#  la familia y que lo firmado es lo pedido antes de dejarlo en --sal.
#
#  Uso (como root):
#    pide_firma.py pentium-escudo --publicada DIR --paquetes DIR --sal DIR
#    pide_firma.py escudo-publica --publica DIR --paquetes DIR --hpq tools/hpq.py [--prueba DIR]
#        (el del cron de Escudo: lo mismo que publica_seguro de escudo_firmas.py,
#         pero firmando en la Pi; con --prueba deja todo en DIR y no publica)
#    pide_firma.py pentium --catalogo CATALOGO.TXT --publicada DIR --sal DIR [--serie N] [--nota T]
#    pide_firma.py versiones-refirma --publicada versiones.txt --sal DIR
#    pide_firma.py versiones --nuevo VERSIONES.TXT --publicada versiones.txt --sal DIR [--nota T]
#    pide_firma.py h64-refirma --publicada DIR --sal DIR [--dias N]
#    pide_firma.py h64 --catalogo CATALOGO.TXT [--publicada DIR] --sal DIR [--dias N] [--nota T]
#    pide_firma.py arm-nucleo --mensaje X.mensaje --publica P --sal DIR [--nota T]
#        (la firma de un núcleo de Hispa-ARM, docs/ARM.md: manda el «.mensaje» de
#         «make para-firmar»; P es la pública PRINCIPAL, la de arm/claves_placa.h,
#         solo para COMPROBAR aquí lo que vuelve: con qué clave se firma lo decide
#         la Pi. Deja NUCLEO.FIRMA (64 octetos) en --sal. El plazo para contestar
#         en Telegram es de 24 h: si este programa deja de esperar antes,
#         «arm-nucleo --recoge ID --mensaje … --publica … --sal DIR» la recoge.)
#    pide_firma.py estado            (lo último que ha dicho la Pi)
#    pide_firma.py vigia             (cron: avisa por Telegram si la Pi calla o algo espera)
#  Opción común: --espera SEGUNDOS (de fábrica 900; los que piden permiso, 7200).
#  Salida: 0 firmado (en --sal), 4 «igual» (nada que firmar), 3 rechazado,
#  5 sin respuesta a tiempo, 1 otro fallo.
# =============================================================================

import hashlib
import os
import re
import secrets
import shutil
import stat
import subprocess
import sys
import time

RAIZ = '/srv/hispa-firma'
PEDIDOS = os.path.join(RAIZ, 'pedidos')
RESPUESTAS = os.path.join(RAIZ, 'respuestas')
ESTADO = os.path.join(RAIZ, 'estado', 'ESTADO.TXT')
AQUI = os.path.dirname(os.path.abspath(__file__))
PUB_ED = '3ae4b4b9447dc1c4cc04a7576337569a3059a5b9b519591009f9f6206eaf5fa3'   # castel/nucleo32/clave.cas
PUB_PQ = os.path.join(AQUI, 'hispa64-catalogo.mldsa65.pub')                   # (FIRMAPQ publica)
FIRMAPQ = os.path.join(AQUI, 'FIRMAPQ')
AVISA = '/root/.claude/herramientas/avisa.sh'
VIGIA = os.path.join(AQUI, 'vigia.estado')
# (F-2) lo que la Pi firma se guarda aquí ANTES de publicar: si la publicación
# falla a mitad (o hay que repetirla), la firma buena no se pierde y se puede
# copiar a mano sin volver a pedirla a la Pi (que ya subió la serie).
RECIBIDO = '/root/hispados-tareas/firma-pi/ultima-firma'
ESCUDO_ULTIMO = '/root/hispados-tareas/escudo-ultimo'
ETIQUETA_V = b'HISPADOS-VERSIONES 1\n'
ESC = ('ESCBASE.HPQ', 'ESCMES.HPQ', 'ESCDIA.HPQ')


def falla(t, codigo=1):
    sys.stderr.write('pide_firma: %s\n' % t)
    sys.exit(codigo)


def sha(d):
    return hashlib.sha256(d).hexdigest()


def lee_seguro(ruta, maximo=64 << 20):
    """un archivo normal, sin seguir enlaces, con un solo nombre"""
    fd = os.open(ruta, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        st = os.fstat(fd)
        if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1 or st.st_size > maximo:
            raise OSError('%s: no es un archivo normal, tiene más de un nombre o es demasiado grande' % ruta)
        partes = []
        while True:
            b = os.read(fd, 1 << 20)
            if not b:
                break
            partes.append(b)
        return b''.join(partes)
    finally:
        os.close(fd)


def escribe_publico(carpeta, nombre, datos, modo=0o644):
    """escribir junto al destino y cambiar de nombre (os.replace no sigue un enlace)"""
    tmp = os.path.join(carpeta, '.%s.%d.nuevo' % (nombre, os.getpid()))
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, modo)
    os.fchmod(fd, modo)     # (sin la máscara 027 de este programa: lo lee la web)
    with os.fdopen(fd, 'wb') as g:
        g.write(datos)
        g.flush()
        os.fsync(g.fileno())
    os.replace(tmp, os.path.join(carpeta, nombre))


def comprueba_ed(firma, datos):
    from cryptography.hazmat.primitives.asymmetric import ed25519
    try:
        ed25519.Ed25519PublicKey.from_public_bytes(bytes.fromhex(PUB_ED)).verify(firma, datos)
        return True
    except Exception:
        return False


def fir_pentium(fir):
    m = re.fullmatch(rb'ed25519 ([0-9a-f]{128})\r\n', fir)
    return bytes.fromhex(m.group(1).decode()) if m else None


def comprueba_pentium(txt, fir):
    f = fir_pentium(fir)
    return f is not None and comprueba_ed(f, txt)


def comprueba_h64(txt, fir):
    """(Ed25519 buena, ML-DSA-65 buena)"""
    led, lpq = [], []
    for x in fir.split(b'\n'):
        x = x.rstrip(b'\r')
        if x.startswith(b'ed25519 ') and re.fullmatch(rb'[0-9a-f]{128}', x[8:]):
            led.append(bytes.fromhex(x[8:].decode()))
        elif x.startswith(b'mldsa65 ') and re.fullmatch(rb'[0-9a-f]{6618}', x[8:]):
            lpq.append(x[8:].decode())
    bien_ed = any(comprueba_ed(f, txt) for f in led)
    bien_pq = False
    if lpq and os.path.exists(FIRMAPQ) and os.path.exists(PUB_PQ):
        import tempfile
        with tempfile.TemporaryDirectory(prefix='pide-firma-') as d:
            open(os.path.join(d, 'c'), 'wb').write(txt)
            for h in lpq:
                open(os.path.join(d, 'f'), 'w').write('mldsa65 ' + h + '\n')
                if subprocess.run([FIRMAPQ, 'comprueba', PUB_PQ, os.path.join(d, 'c'), os.path.join(d, 'f')],
                                  capture_output=True).returncode == 0:
                    bien_pq = True
    return bien_ed, bien_pq


def sin_serie(txt):
    return [x for x in txt.split(b'\r\n') if not x.startswith(b'serie=')]


# ------------------------------------------------------------- pedido y espera
def pide(tipo, archivos, extra=None, espera=900):
    import grp
    gid = grp.getgrnam('hispafirma').gr_gid
    ident = time.strftime('%Y%m%d-%H%M%S') + '-' + ''.join(secrets.choice('abcdefghijklmnopqrstuvwxyz0123456789') for _ in range(6))
    tmp = os.path.join(PEDIDOS, '.t-' + ident)
    os.mkdir(tmp, 0o750)
    os.chown(tmp, 0, gid)
    cab = ['HISPA-FIRMA-PEDIDO 1', 'tipo=' + tipo, 'hecho=%d' % time.time()]
    cab += ['%s=%s' % (k, str(v).replace('\n', ' ')[:300]) for k, v in (extra or {}).items()]
    archivos = dict(archivos)
    archivos['PEDIDO.TXT'] = ('\n'.join(cab) + '\n').encode('utf-8')
    for n, d in archivos.items():
        r = os.path.join(tmp, n)
        fd = os.open(r, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o640)
        with os.fdopen(fd, 'wb') as f:
            f.write(d)
        os.chown(r, 0, gid)
    os.rename(tmp, os.path.join(PEDIDOS, ident))
    print('pide_firma: pedido %s (%s) dejado; espero a la Pi (hasta %d s)' % (ident, tipo, espera))
    sys.stdout.flush()
    return espera_respuesta(ident, tipo, espera)


def espera_respuesta(ident, tipo, espera):
    """espera la respuesta de la Pi al pedido «ident» y la lee: (ident, info, archivos)"""
    fin = time.time() + espera
    dicho = False
    resp = os.path.join(RESPUESTAS, ident)
    while time.time() < fin:
        if os.path.isfile(os.path.join(resp, 'RESPUESTA.TXT')) and not os.path.islink(resp):
            break
        if not dicho and tipo in ('pentium', 'versiones', 'h64', 'arm-nucleo') and os.path.exists(ESTADO):
            try:
                if ('espera=' + ident) in open(ESTADO).read():
                    print('pide_firma: la Pi lo tiene ESPERANDO PERMISO. En la Pi: sudo hispa-firma aprueba %s --si' % ident)
                    sys.stdout.flush()
                    dicho = True
            except OSError:
                pass
        time.sleep(5)
    else:
        if tipo == 'arm-nucleo':
            print('pide_firma: la Pi no ha respondido a tiempo. El pedido %s se queda; si se firma luego, '
                  'recoge la firma con: arm-nucleo --recoge %s --mensaje … --publica … --sal DIR' % (ident, ident))
        else:
            print('pide_firma: la Pi no ha respondido a tiempo (el pedido %s se queda: si responde luego, se ignora)' % ident)
        return ident, None, {}
    time.sleep(1)
    info, sale = {}, {}
    for n in os.listdir(resp):
        if not re.fullmatch(r'[A-Z0-9][A-Z0-9_.-]{0,31}', n):
            continue
        sale[n] = lee_seguro(os.path.join(resp, n), 1 << 20)
    for l in sale.pop('RESPUESTA.TXT', b'').decode('utf-8', 'replace').splitlines()[1:]:
        if '=' in l:
            k, v = l.split('=', 1)
            info[k] = v
    if info.get('id') != ident:
        falla('la respuesta no es de este pedido')
    shutil.rmtree(resp, ignore_errors=True)
    shutil.rmtree(os.path.join(PEDIDOS, ident), ignore_errors=True)
    print('pide_firma: la Pi dice: %s%s%s' % (info.get('estado'), (' (serie %s)' % info['serie']) if info.get('serie') else '',
                                              (': ' + info['motivo']) if info.get('motivo') else ''))
    return ident, info, sale


def guarda_recibido(tipo, sale):
    """(F-2) copia durable de lo firmado, antes de publicar/dejar en --sal"""
    d = os.path.join(RECIBIDO, '%s-%s' % (time.strftime('%Y%m%d-%H%M%S'), tipo))
    try:
        os.makedirs(d, mode=0o700, exist_ok=True)
        for n, datos in sale.items():
            with open(os.path.join(d, n), 'wb') as f:
                f.write(datos)
        # deja solo las 30 últimas
        viejas = sorted(x for x in os.listdir(RECIBIDO) if os.path.isdir(os.path.join(RECIBIDO, x)))
        for x in viejas[:-30]:
            shutil.rmtree(os.path.join(RECIBIDO, x), ignore_errors=True)
    except OSError:
        return None
    return d


def termina(info, sale, comprueba, sal, nombres, tipo='firma'):
    if info is None:
        sys.exit(5)
    e = info.get('estado')
    if e == 'igual':
        sys.exit(4)
    if e != 'firmado':
        sys.exit(3)
    for n in nombres:
        if n not in sale:
            falla('la respuesta no trae %s' % n)
    error = comprueba(sale)
    if error:
        falla('LO QUE HA DEVUELTO LA PI NO VALE: %s (no se deja nada)' % error)
    guardado = guarda_recibido(tipo, {n: sale[n] for n in nombres})
    try:
        os.makedirs(sal, exist_ok=True)
        for n in nombres:
            escribe_publico(sal, n, sale[n])
    except OSError as x:
        falla('la firma es BUENA pero no se ha podido dejar en %s (%s); está guardada en %s: cópiala de ahí'
              % (sal, x, guardado or '(no se pudo guardar)'))
    print('pide_firma: comprobado (firma buena de la familia y lo pedido); en %s: %s%s'
          % (sal, ', '.join(nombres), ' (copia en %s)' % guardado if guardado else ''))
    return 0


def args(a, *nombres):
    o = {}
    i = 0
    while i < len(a):
        if a[i].startswith('--') and a[i][2:] in nombres and i + 1 < len(a):
            o[a[i][2:]] = a[i + 1]
            i += 2
        else:
            falla('no entiendo «%s»' % a[i])
    return o


# ------------------------------------------------------------------ Pentium
def lineas_esc_de(paquetes, antes_txt):
    """los ESC*.HPQ de la carpeta que no son ya los del catálogo publicado"""
    antes = {x.split(b' ')[2]: x for x in antes_txt.split(b'\r\n') if x.startswith(b'paquete=')}
    sale = {}
    for n in ESC:
        r = os.path.join(paquetes, n)
        if not os.path.exists(r):
            continue
        d = lee_seguro(r)
        vieja = antes.get(n.encode())
        if vieja and vieja.split(b' ')[3] == str(len(d)).encode() and vieja.split(b' ')[4] == sha(d).encode():
            continue
        sale[n] = d
    return sale


def comprueba_escudo(antes_txt, mandados):
    def c(sale):
        txt, fir = sale['CATALOGO.TXT'], sale['CATALOGO.FIR']
        if not comprueba_pentium(txt, fir):
            return 'la firma no es buena con la clave de la familia'
        a, n = sin_serie(antes_txt), sin_serie(txt)
        if len(a) != len(n):
            return 'el catálogo firmado no tiene las mismas líneas que el publicado'
        for x, y in zip(a, n):
            if x == y:
                continue
            arch = y.split(b' ')[2].decode() if y.startswith(b'paquete=') and len(y.split(b' ')) > 4 else ''
            if arch not in mandados or x.split(b' ')[2:3] != y.split(b' ')[2:3]:
                return 'cambia una línea que no es de Escudo: %r' % y[:60]
            d = mandados[arch]
            if y.split(b' ')[3] != str(len(d)).encode() or y.split(b' ')[4] != sha(d).encode():
                return '%s: la línea firmada no es la del paquete mandado' % arch
        if not re.search(rb'\r\nserie=[0-9]+\r\n', txt):
            return 'sin serie'
        return None
    return c


def orden_pentium_escudo(a):
    o = args(a, 'publicada', 'paquetes', 'sal', 'espera')
    antes = {n: lee_seguro(os.path.join(o['publicada'], n), 1 << 20) for n in ('CATALOGO.TXT', 'CATALOGO.FIR')}
    mandados = lineas_esc_de(o['paquetes'], antes['CATALOGO.TXT'])
    p = {'ANTES.TXT': antes['CATALOGO.TXT'], 'ANTES.FIR': antes['CATALOGO.FIR']}
    p.update(mandados)
    _, info, sale = pide('pentium-escudo', p, espera=int(o.get('espera', 900)))
    return termina(info, sale, comprueba_escudo(antes['CATALOGO.TXT'], mandados), o['sal'], ['CATALOGO.TXT', 'CATALOGO.FIR'], tipo='pentium-escudo')


def orden_escudo_publica(a):
    """el cron de Escudo (fase 2): como publica_seguro() de escudo_firmas.py"""
    import tempfile
    o = args(a, 'publica', 'paquetes', 'hpq', 'prueba', 'espera')
    pub = o['publica']
    trabajo = tempfile.mkdtemp(prefix='escudo-pi-', dir='/root/hispados-tareas')
    try:
        # 1) copia sin enlaces a una carpeta solo de root
        try:
            dfd = os.open(pub, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                nombres = [n for n in sorted(os.listdir(dfd)) if n.upper().endswith('.HPQ') or n in ('CATALOGO.TXT', 'CATALOGO.FIR')]
            finally:
                os.close(dfd)
            for n in nombres:
                with open(os.path.join(trabajo, n), 'wb') as f:
                    f.write(lee_seguro(os.path.join(pub, n)))
        except OSError as x:
            falla('NO SE FIRMA (%s): un archivo es un enlace o no es normal (%s)' % (pub, x), 3)
        antes_txt = open(os.path.join(trabajo, 'CATALOGO.TXT'), 'rb').read()
        antes_fir = open(os.path.join(trabajo, 'CATALOGO.FIR'), 'rb').read()
        # 2) el catálogo de antes: firma buena y el mismo que publicó este cron
        if not comprueba_pentium(antes_txt, antes_fir):
            falla('NO SE FIRMA: la firma del CATALOGO.TXT publicado es MALA', 3)
        ult = os.path.join(ESCUDO_ULTIMO, 'CATALOGO.TXT')
        if os.path.exists(ult) and open(ult, 'rb').read() != antes_txt:
            falla('NO SE FIRMA: el CATALOGO.TXT publicado no es el último que publicó este cron '
                  '(tras publicar a mano, copiar CATALOGO.TXT/.FIR a %s)' % ESCUDO_ULTIMO, 3)
        # 3) los paquetes que no son de Escudo: tal cual en el catálogo, y que no falte ninguno
        lin_antes = {x for x in antes_txt.split(b'\r\n') if x.startswith(b'paquete=')}
        ajenos = [n for n in os.listdir(trabajo) if n.upper().endswith('.HPQ') and n.upper() not in ESC]
        malos = []
        for n in ajenos:
            lin = subprocess.run([sys.executable, '-I', o['hpq'], 'linea', os.path.join(trabajo, n)],
                                 check=True, capture_output=True).stdout.split(b'\r\n')[0].rstrip(b'\n')
            if lin not in lin_antes:
                malos.append(n)
        en_cat = {x.split(b' ')[2].decode('ascii', 'replace').upper() for x in lin_antes}
        quitados = sorted(en_cat - {n.upper() for n in ajenos} - set(ESC))
        if malos or quitados:
            falla('NO SE FIRMA: hay paquetes que no son de Escudo y no están tal cual en el catálogo firmado (%s)%s'
                  % (', '.join(malos) or 'ninguno', '; faltan: ' + ', '.join(quitados) if quitados else ''), 3)
        # 4) pedir la firma a la Pi (solo los ESC que cambian)
        mandados = lineas_esc_de(o['paquetes'], antes_txt)
        if not mandados:
            print('pide_firma: los paquetes de Escudo son los publicados: nada que firmar')
            return 0
        p = {'ANTES.TXT': antes_txt, 'ANTES.FIR': antes_fir}
        p.update(mandados)
        _, info, sale = pide('pentium-escudo', p, espera=int(o.get('espera', 1800)))
        if info is None:
            falla('la Pi no ha respondido a tiempo: NO se ha publicado nada', 5)
        if info.get('estado') == 'igual':
            return 0
        if info.get('estado') != 'firmado':
            falla('la Pi NO lo ha firmado: %s' % info.get('motivo'), 3)
        error = comprueba_escudo(antes_txt, mandados)(sale)
        if error:
            falla('LO QUE HA DEVUELTO LA PI NO VALE: %s (no se publica nada)' % error)
        # (F-2) copia durable de lo firmado ANTES de tocar lo publicado
        guardado = guarda_recibido('pentium-escudo', dict(sale, **mandados))
        # 5) publicar: primero los paquetes, al final el catálogo
        destino = o.get('prueba') or pub
        try:
            if o.get('prueba'):
                os.makedirs(destino, exist_ok=True)
            for n, d in mandados.items():
                escribe_publico(destino, n, d)
            escribe_publico(destino, 'CATALOGO.TXT', sale['CATALOGO.TXT'])
            escribe_publico(destino, 'CATALOGO.FIR', sale['CATALOGO.FIR'])
        except OSError as x:
            falla('la firma es BUENA pero falló al publicar en %s (%s); está en %s: cópiala a mano '
                  '(los ESC*.HPQ, luego CATALOGO.TXT y CATALOGO.FIR) y actualiza %s'
                  % (destino, x, guardado, ESCUDO_ULTIMO))
        if not o.get('prueba'):
            os.makedirs(ESCUDO_ULTIMO, mode=0o700, exist_ok=True)
            for n in ('CATALOGO.TXT', 'CATALOGO.FIR'):
                with open(os.path.join(ESCUDO_ULTIMO, n), 'wb') as f:
                    f.write(sale[n])
        print('pide_firma: publicados en %s (%s), con el catálogo firmado en la Pi'
              % (destino, ', '.join(sorted(mandados))))
        return 0
    finally:
        shutil.rmtree(trabajo, ignore_errors=True)


def orden_pentium(a):
    o = args(a, 'catalogo', 'publicada', 'sal', 'serie', 'nota', 'espera')
    nuevo = lee_seguro(o['catalogo'], 1 << 20)
    antes = {n: lee_seguro(os.path.join(o['publicada'], n), 1 << 20) for n in ('CATALOGO.TXT', 'CATALOGO.FIR')}
    extra = {k: o[k] for k in ('serie', 'nota') if k in o}

    def c(sale):
        if not comprueba_pentium(sale['CATALOGO.TXT'], sale['CATALOGO.FIR']):
            return 'la firma no es buena con la clave de la familia'
        if sin_serie(sale['CATALOGO.TXT']) != sin_serie(nuevo):
            return 'el catálogo firmado no es el pedido (aparte de la serie)'
        return None
    _, info, sale = pide('pentium', {'CATALOGO.TXT': nuevo, 'ANTES.TXT': antes['CATALOGO.TXT'], 'ANTES.FIR': antes['CATALOGO.FIR']},
                         extra, int(o.get('espera', 7200)))
    return termina(info, sale, c, o['sal'], ['CATALOGO.TXT', 'CATALOGO.FIR'], tipo='pentium')


# ------------------------------------------------------------------ Hispa-ARM
def arm_paquete():
    """tools/arm_paquete.py (Python estándar): al lado de este programa o en tools/"""
    for d in (AQUI, os.path.normpath(os.path.join(AQUI, '..', '..'))):
        if os.path.isfile(os.path.join(d, 'arm_paquete.py')):
            if d not in sys.path:
                sys.path.insert(0, d)
            import arm_paquete
            return arm_paquete
    falla('no encuentro arm_paquete.py (tiene que estar al lado de pide_firma.py o en tools/)')


def orden_arm_nucleo(a):
    o = args(a, 'mensaje', 'publica', 'sal', 'nota', 'espera', 'recoge')
    for k in ('mensaje', 'publica', 'sal'):
        if k not in o:
            falla('falta --%s' % k)
    A = arm_paquete()
    m = lee_seguro(o['mensaje'], 19 + 192 + (1 << 20))
    try:
        pub = A.lee_publica(o['publica'])
        A.revisa_publica(pub, 'principal')
    except A.Mal as x:
        falla(str(x))

    def c(sale):
        f = sale['NUCLEO.FIRMA']
        if len(f) != 64 or not A.ed_comprueba(pub, m, f):
            return 'la firma no es buena con la clave principal de Hispa-ARM (%s) sobre ESTE mensaje' % A.huella(pub).hex()
        return None
    if 'recoge' in o:       # la respuesta de un pedido de antes (se dejó de esperar)
        if not re.fullmatch(r'[0-9]{8}-[0-9]{6}-[a-z0-9]{6}', o['recoge']):
            falla('ID mal escrito')
        _, info, sale = espera_respuesta(o['recoge'], 'arm-nucleo', int(o.get('espera', 10)))
    else:
        print('pide_firma: SHA-256 del mensaje (%d octetos): %s  (es el que tiene que salir en el Telegram)'
              % (len(m), hashlib.sha256(m).hexdigest()))
        _, info, sale = pide('arm-nucleo', {'NUCLEO.MENSAJE': m}, {k: o[k] for k in ('nota',) if k in o},
                             int(o.get('espera', 7200)))
    if info is not None and info.get('estado') == 'firmado' and info.get('sha256-mensaje') != hashlib.sha256(m).hexdigest():
        falla('la Pi dice que ha firmado OTRO mensaje (%s): no se deja nada' % info.get('sha256-mensaje'))
    return termina(info, sale, c, o['sal'], ['NUCLEO.FIRMA'], tipo='arm-nucleo')


# --------------------------------------------------------------- versiones.txt
def clave_v(l):
    m = re.match(rb'^[ \t]*([A-Za-z0-9_]+)[ \t]*=', l)
    return m.group(1).lower().decode() if m else None


def cuerpo_v(datos):
    return [l.rstrip(b'\r\n') for l in datos.splitlines(keepends=True) if clave_v(l) not in ('firmado', 'firma')]


def comprueba_versiones(base):
    def c(sale):
        d = sale['VERSIONES.TXT']
        pos = d.rfind(b'firma=ed25519 ')
        m = re.fullmatch(rb'firma=ed25519 ([0-9a-f]{128})\r?\n', d[pos:])
        if pos < 0 or not m or not comprueba_ed(bytes.fromhex(m.group(1).decode()), ETIQUETA_V + d[:pos]):
            return 'la firma no es buena con la clave de la familia'
        if not re.match(rb'firmado=[0-9]+\r?\n', d):
            return 'sin firmado= en la primera línea'
        if cuerpo_v(d) != cuerpo_v(base):
            return 'lo firmado no es lo pedido (aparte de firmado=)'
        return None
    return c


def orden_versiones_refirma(a):
    o = args(a, 'publicada', 'sal', 'espera')
    antes = lee_seguro(o['publicada'], 8192)
    _, info, sale = pide('versiones-refirma', {'ANTES.TXT': antes}, espera=int(o.get('espera', 900)))
    return termina(info, sale, comprueba_versiones(antes), o['sal'], ['VERSIONES.TXT'], tipo='versiones-refirma')


def orden_versiones(a):
    o = args(a, 'nuevo', 'publicada', 'sal', 'nota', 'espera')
    nuevo = lee_seguro(o['nuevo'], 8192)
    antes = lee_seguro(o['publicada'], 8192)
    _, info, sale = pide('versiones', {'NUEVO.TXT': nuevo, 'ANTES.TXT': antes}, {'nota': o['nota']} if 'nota' in o else None,
                         int(o.get('espera', 7200)))
    return termina(info, sale, comprueba_versiones(nuevo), o['sal'], ['VERSIONES.TXT'], tipo='versiones')


# --------------------------------------------------------------------- Hispa-64
def sin_caduca(txt):
    return [x for x in re.split(rb'\r?\n', txt) if x and not x.startswith(b'caduca=')]


def comprueba_h64_resp(base):
    def c(sale):
        bien_ed, bien_pq = comprueba_h64(sale['CATALOGO.TXT'], sale['CATALOGO.FIR'])
        if not (bien_ed and bien_pq):
            return 'las firmas no son buenas (Ed25519 %s, ML-DSA-65 %s)' % (bien_ed, bien_pq)
        if sin_caduca(sale['CATALOGO.TXT']) != sin_caduca(base):
            return 'lo firmado no es lo pedido (aparte de caduca=)'
        if not re.search(rb'\r\ncaduca=[0-9T:Z-]+\r\n', sale['CATALOGO.TXT']):
            return 'sin caduca='
        return None
    return c


def orden_h64_refirma(a):
    o = args(a, 'publicada', 'sal', 'dias', 'espera')
    antes = {n: lee_seguro(os.path.join(o['publicada'], n), 1 << 20) for n in ('CATALOGO.TXT', 'CATALOGO.FIR')}
    _, info, sale = pide('h64-refirma', {'ANTES.TXT': antes['CATALOGO.TXT'], 'ANTES.FIR': antes['CATALOGO.FIR']},
                         {'dias': o['dias']} if 'dias' in o else None, int(o.get('espera', 900)))
    return termina(info, sale, comprueba_h64_resp(antes['CATALOGO.TXT']), o['sal'], ['CATALOGO.TXT', 'CATALOGO.FIR'], tipo='h64-refirma')


def orden_h64(a):
    o = args(a, 'catalogo', 'publicada', 'sal', 'dias', 'nota', 'espera')
    nuevo = lee_seguro(o['catalogo'], 1 << 20)
    p = {'CATALOGO.TXT': nuevo}
    if 'publicada' in o:
        p['ANTES.TXT'] = lee_seguro(os.path.join(o['publicada'], 'CATALOGO.TXT'), 1 << 20)
        p['ANTES.FIR'] = lee_seguro(os.path.join(o['publicada'], 'CATALOGO.FIR'), 1 << 20)
    _, info, sale = pide('h64', p, {k: o[k] for k in ('dias', 'nota') if k in o}, int(o.get('espera', 7200)))
    return termina(info, sale, comprueba_h64_resp(nuevo), o['sal'], ['CATALOGO.TXT', 'CATALOGO.FIR'], tipo='h64')


# ---------------------------------------------------------- estado y vigía
def lee_estado():
    try:
        t = lee_seguro(ESTADO, 65536).decode('utf-8', 'replace')
    except OSError:
        return None
    e = {'espera': [], 'error': [], 'hecho': []}
    for l in t.splitlines()[1:]:
        if '=' in l:
            k, v = l.split('=', 1)
            if k in e:
                e[k].append(v)
            else:
                e[k] = v
    return e


def orden_estado(a):
    e = lee_estado()
    if e is None:
        print('la Pi aún no ha dejado su estado')
        return 1
    h = _int(e.get('hora'))
    print('la Pi pasó por última vez: %s (hace %d s); firmador %s' % (time.strftime('%F %T', time.localtime(h)), time.time() - h, e.get('firmador')))
    print('ed25519 %s / mldsa65 %s' % (e.get('ed25519'), e.get('mldsa65')))
    for x in e['espera']:
        print('ESPERANDO PERMISO: %s  (en la Pi: sudo hispa-firma aprueba ID --si)' % x)
    for x in e['error']:
        print('error: %s' % x)
    return 0


def avisa(t):
    subprocess.run(['bash', AVISA, t], capture_output=True)


def _int(x, d=0):
    try:
        return int(x)
    except (TypeError, ValueError):
        return d


def orden_vigia(a):
    """(cron cada 15 min) avisa una vez de cada cosa: la Pi calla, un pedido espera
    permiso, un error, un pedido sin recoger; y limpia lo viejo. Un ESTADO.TXT raro
    NO puede tumbar el vigía (si no, deja de avisar justo cuando algo va mal)."""
    import json
    try:
        v = json.load(open(VIGIA))
    except (OSError, ValueError):
        v = {}
    nuevo = {}
    ahora = time.time()
    try:
        e = lee_estado()
        if e is None or ahora - _int(e.get('hora')) > 40 * 60:
            nuevo['calla'] = 1
            if not v.get('calla'):
                avisa('Firma de Hispa: la Pi de las firmas no da señales desde %s. '
                      'Mientras calle, lo que se pida firmar en la Pi no sale.'
                      % (time.strftime('%d/%m %H:%M', time.localtime(_int(e.get('hora')))) if e else 'nunca'))
        elif v.get('calla'):
            avisa('Firma de Hispa: la Pi de las firmas vuelve a dar señales.')
        if e:
            for x in e['espera']:
                p = x.split()
                if len(p) == 3 and ahora - _int(p[2]) > 30 * 60:
                    nuevo['espera-' + p[0]] = 1
                    if not v.get('espera-' + p[0]):
                        avisa('Firma de Hispa: el pedido %s (%s) espera PERMISO en la Pi desde hace más de 30 min. '
                              'En la Pi: sudo hispa-firma aprueba %s --si' % (p[0], p[1], p[0]))
            for x in e['error']:
                h = 'error-' + sha(x.encode())[:12]
                nuevo[h] = 1
                if not v.get(h):
                    if x.startswith('RELOJ'):     # (menor 2) el reloj, aparte y con el texto real
                        avisa('Firma de Hispa — RELOJ de la Pi: %s' % x.split(':', 1)[-1].strip()[:280])
                    else:
                        avisa('Firma de Hispa: la Pi dice «%s»' % x[:300])
    except Exception as x:
        # un estado ilegible NO debe dejar al vigía sin avisar: se avisa una vez
        nuevo['ilegible'] = 1
        if not v.get('ilegible'):
            avisa('Firma de Hispa: el estado de la Pi no se entiende (%s): revisa a mano que sigue firmando' % str(x)[:150])
    for d in (PEDIDOS, RESPUESTAS):
        for n in os.listdir(d):
            r = os.path.join(d, n)
            edad = ahora - os.lstat(r).st_mtime
            if d == PEDIDOS and re.fullmatch(r'[0-9]{8}-[0-9]{6}-[a-z0-9]{6}', n) and 3600 < edad:
                nuevo['viejo-' + n] = 1
                if not v.get('viejo-' + n) and edad < 2 * 86400:
                    avisa('Firma de Hispa: el pedido %s lleva más de una hora sin recoger' % n)
            if edad > 2 * 86400:
                shutil.rmtree(r, ignore_errors=True) if os.path.isdir(r) and not os.path.islink(r) else os.unlink(r)
    with open(VIGIA + '.nuevo', 'w') as f:
        json.dump(nuevo, f)
    os.replace(VIGIA + '.nuevo', VIGIA)
    return 0


ORDENES = {'pentium-escudo': orden_pentium_escudo, 'escudo-publica': orden_escudo_publica, 'pentium': orden_pentium,
           'versiones-refirma': orden_versiones_refirma, 'versiones': orden_versiones,
           'h64-refirma': orden_h64_refirma, 'h64': orden_h64, 'arm-nucleo': orden_arm_nucleo,
           'estado': orden_estado, 'vigia': orden_vigia}

if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1] not in ORDENES:
        print(open(__file__, encoding='utf-8').read().split('import hashlib')[0])
        sys.exit(2)
    if os.geteuid() != 0:
        falla('como root')
    os.umask(0o027)
    sys.exit(ORDENES[sys.argv[1]](sys.argv[2:]) or 0)
