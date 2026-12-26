#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# =============================================================================
#  tools/firma-pi/pruebas/arm_nucleo.py - el pedido «arm-nucleo» (la firma de un
#  núcleo de Hispa-ARM) de punta a punta, SIN la Pi, SIN red y SIN las claves de
#  verdad. Monta un estado de prueba (HISPA_FIRMA_BASE), un «VPS» que es una
#  carpeta (se sustituye el sftp), la API de Telegram por un grabador, y unas
#  claves DE PRUEBAS de usar y tirar (se hacen aquí; una con «openssl genpkey»,
#  como se hará la de verdad). Corre la ronda de verdad (hispa_firma.ronda) y
#  el servicio de Telegram de verdad (avisa_pendientes, maneja_callback…).
#
#  Qué prueba (lo que pidió la auditoría):
#    Sí      -> firma, y la firma VERIFICA (arm_paquete.py, openssl y «pega»)
#    No      -> no firma
#    caduca  -> no firma y sale el segundo mensaje («ha caducado»)
#    la serie no sube; un núcleo de QEMU; la pública que no está dentro
#            -> ni se pregunta ni se firma, y el registro dice por qué
#    el .mensaje cambia entre la pregunta y la firma -> no se firma
#    F-1 la pública sale de la privada de la Pi; F-2 la lista de series es la
#    de la Pi; F-3 se firma lo revisado y su SHA-256 queda en el registro.
#
#    python3 -I arm_nucleo.py [--nucleo-qemu construido/qemu/kernel8.img]
#  (con --nucleo-qemu, además del núcleo «de QEMU» de mentira prueba uno de verdad)
# =============================================================================
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.normpath(os.path.join(AQUI, '..', '..'))
OK, MAL = [], []


def comp(n, c):
    (OK if c else MAL).append(n)
    print(('BIEN ' if c else 'MAL  ') + n)
    sys.stdout.flush()


class VPSdeMentira:
    """el «VPS»: una carpeta. Entiende las órdenes de sftp que usa hispa_firma."""
    raiz = None

    def __init__(self, c):
        self.c = c

    def _r(self, ruta):
        return os.path.join(self.raiz, ruta)

    def sftp(self, ordenes, cwd=None):
        cwd = cwd or H.TRABAJO
        sale = []
        for o in ordenes:
            puede_fallar = o.startswith('-')
            p = o.lstrip('-').split()
            try:
                if p[0] == 'ls':
                    d = self._r(p[2])
                    for n in sorted(os.listdir(d)):
                        st = os.lstat(os.path.join(d, n))
                        sale.append('%srw-r-----    1 0        0        %8d Dec 22 12:00 %s/%s'
                                    % ('d' if os.path.isdir(os.path.join(d, n)) else '-', st.st_size, p[2], n))
                elif p[0] == 'get':
                    shutil.copyfile(self._r(p[1]), os.path.join(cwd, p[2]))
                elif p[0] == 'put':
                    shutil.copyfile(os.path.join(cwd, p[1]), self._r(p[2]))
                elif p[0] == 'mkdir':
                    os.mkdir(self._r(p[1]))
                elif p[0] == 'rename':
                    os.replace(self._r(p[1]), self._r(p[2]))
                elif p[0] == 'rm':
                    d = os.path.dirname(self._r(p[1]))
                    for n in os.listdir(d):
                        os.unlink(os.path.join(d, n))
                elif p[0] == 'rmdir':
                    os.rmdir(self._r(p[1]))
                else:
                    raise OSError('orden de sftp que la prueba no sabe: ' + o)
            except OSError:
                if not puede_fallar:
                    raise
        return sale


def imagen(P, serie, parche, claves, mas=(), tam=8192):
    """un «kernel8.img» de mentira que vale para la placa: el sello, el bloque
    de las claves de dentro y la marca del final (como arm/pruebas_herramientas.py)"""
    im = bytearray([0x5A]) * tam
    im[0x40:0x80] = (P.SELLO_MAGIA + struct.pack('<HIQHHHHII', 1, P.PLACA_RPI3, serie, 0, 0, parche, 1,
                                                 tam + 70000, tam) + bytes(24))
    pos = 0x100
    for x in (P.MARCA_CLAVES + claves[0] + claves[1],) + tuple(mas):
        im[pos:pos + len(x)] = x
        pos += len(x) + 8
    im[-16:] = P.FIN_IMAGEN
    return bytes(im)


def mensaje(P, im, pub):
    """(el .mensaje, el paquete sin firmar) de una imagen, para la clave «pub»"""
    cab = P.haz_cabecera(im, pub)
    return P.ETIQUETA + cab[:P.FIRMADO] + im, cab[:P.FIRMADO] + bytes(64) + im


N_ID = [0]


def pide(m, extra=None, mas_archivos=None, cuando=None):
    """deja un pedido arm-nucleo en el «VPS», como vps/pide_firma.py"""
    N_ID[0] += 1
    ident = time.strftime('%Y%m%d-%H%M%S', time.localtime(cuando or time.time())) + '-arm%03d' % N_ID[0]
    d = os.path.join(VPSdeMentira.raiz, 'pedidos', ident)
    os.mkdir(d)
    cab = ['HISPA-FIRMA-PEDIDO 1', 'tipo=arm-nucleo', 'hecho=%d' % time.time()]
    cab += ['%s=%s' % kv for kv in (extra or {}).items()]
    arch = {'PEDIDO.TXT': ('\n'.join(cab) + '\n').encode(), 'NUCLEO.MENSAJE': m}
    arch.update(mas_archivos or {})
    for n, datos in arch.items():
        if datos is not None:
            open(os.path.join(d, n), 'wb').write(datos)
    return ident


def respuesta(ident):
    """(info, archivos) de lo que la Pi ha dejado en el «VPS», o (None, {})"""
    d = os.path.join(VPSdeMentira.raiz, 'respuestas', ident)
    if not os.path.isdir(d):
        return None, {}
    arch = {n: open(os.path.join(d, n), 'rb').read() for n in os.listdir(d)}
    info = dict(l.split('=', 1) for l in arch.pop('RESPUESTA.TXT').decode().splitlines()[1:] if '=' in l)
    return info, arch


def registro():
    try:
        return open(H.REGISTRO, encoding='utf-8').read()
    except OSError:
        return ''


def espera(ident):
    return os.path.isdir(os.path.join(H.PENDIENTES, ident))


def main():
    global H
    base = tempfile.mkdtemp(prefix='hf-arm-')
    try:
        return pruebas(base)
    finally:
        shutil.rmtree(base, ignore_errors=True)


def pruebas(base):
    global H
    from cryptography.hazmat.primitives.asymmetric import ed25519
    from cryptography.hazmat.primitives import serialization as s
    os.environ['HISPA_FIRMA_BASE'] = base
    os.environ['HISPA_FIRMA_CONF'] = os.path.join(base, 'hispa-firma.conf')
    os.environ['HISPA_FIRMA_ARM'] = TOOLS            # arm_paquete.py, el del repositorio
    os.environ['HISPA_TG_CONF'] = os.path.join(base, 'tg.conf')
    for d in ('llaves', 'estado', 'trabajo', 'aprobados', 'vps/pedidos', 'vps/respuestas', 'vps/estado', 'fuera'):
        os.makedirs(os.path.join(base, d))
    sys.path.insert(0, TOOLS)
    sys.path.insert(0, os.path.join(AQUI, '..', 'pi'))
    import arm_paquete as P
    import telegram_firma as T
    H = T.H

    # ---- las claves DE PRUEBAS (de usar y tirar; nada de verdad) ----
    # la de la familia (la ronda la pide al empezar; aquí no firma nada)
    kf = ed25519.Ed25519PrivateKey.generate()
    open(os.path.join(base, 'llaves', 'familia-ed25519.key'), 'w').write(
        kf.private_bytes(s.Encoding.Raw, s.PrivateFormat.Raw, s.NoEncryption()).hex() + '\n')
    # la PRINCIPAL de Hispa-ARM: hecha con openssl, como se hará la de verdad en la Pi
    pem = os.path.join(base, 'llaves', 'hispa-arm-principal.pem')
    subprocess.run(['openssl', 'genpkey', '-algorithm', 'ed25519', '-out', pem], check=True, capture_output=True)
    os.chmod(pem, 0o600)
    pub_pem = os.path.join(base, 'fuera', 'principal.pub.pem')
    subprocess.run(['openssl', 'pkey', '-in', pem, '-pubout', '-out', pub_pem], check=True, capture_output=True)
    principal = P.lee_publica(pub_pem)               # lo que dice «openssl pkey -pubout»
    # la de RESERVA: su privada NO está en la «Pi» (ni en ningún fichero): solo la huella
    reserva = P.ed_publica(b'\x52' * 32)
    otra_sem = b'\x07' * 32                          # una clave AJENA (un atacante)
    otra = P.ed_publica(otra_sem)
    open(os.environ['HISPA_FIRMA_CONF'], 'w').write(
        'servidor=vps.de.mentira\narm_reserva_huella=%s\n' % P.huella(reserva).hex())
    tok = os.path.join(base, 'tok')
    open(tok, 'w').write('123:FALSO')
    open(os.environ['HISPA_TG_CONF'], 'w').write('chat_id=424242\ntoken_fichero=%s\nsegundo_factor=no\n' % tok)

    # ---- nada de red, ni de systemd, ni de FIRMAPQ ----
    VPSdeMentira.raiz = os.path.join(base, 'vps')
    VPSdeMentira.lista = H.VPS.lista          # la lista se saca del «ls -ln», como con el sftp de verdad
    H.VPS = VPSdeMentira
    H.reloj_ok = lambda: 'si'
    H.huella_pq = lambda: '0' * 16
    enviados = []

    def api_de_mentira(c, metodo, params=None):
        enviados.append((metodo, params or {}))
        return {'message_id': 700 + len(enviados)}
    T.api = api_de_mentira
    disparos = []
    T.firma_ya = lambda: (disparos.append(1), H.ronda(), (True, ''))[2]   # «Sí» lanza la ronda, como systemd
    c = T.lee_conf()

    def pulsa(dato):
        return T.maneja_callback(c, {'id': 'cb%d' % len(enviados), 'data': dato, 'from': {'id': 424242},
                                     'message': {'message_id': 9, 'text': 'x', 'chat': {'id': 424242}}})

    def botones():
        """el callback_data de «Sí» y de «No» del último aviso"""
        import json
        for m, p in reversed(enviados):
            if 'reply_markup' in p and 'callback_data' in p['reply_markup']:
                f = json.loads(p['reply_markup'])['inline_keyboard'][0]
                return f[0]['callback_data'], f[1]['callback_data']
        return None, None

    def textos():
        return '\n'.join(p.get('text', '') for m, p in enviados if m == 'sendMessage')

    def series():
        return P.series_firmadas(H.ARM_SERIES)

    claves = (principal, reserva)

    # =================================================================== 1. SÍ
    print('--- 1. Sí: se firma y la firma verifica')
    im1 = imagen(P, 8, 8, claves)
    m1, sinfirma1 = mensaje(P, im1, principal)
    sha1 = hashlib.sha256(m1).hexdigest()
    id1 = pide(m1, {'nota': 'prueba'})
    H.ronda()
    comp('1 el pedido bueno queda esperando permiso (no se firma solo)', espera(id1) and respuesta(id1)[0] is None)
    copia = os.path.join(H.PENDIENTES, id1, 'NUCLEO.MENSAJE')
    comp('1 F-3 la Pi guarda SU copia del mensaje, en un directorio solo suyo (700) y fichero 600',
         open(copia, 'rb').read() == m1 and os.stat(os.path.dirname(copia)).st_mode & 0o777 == 0o700
         and os.stat(copia).st_mode & 0o777 == 0o600)
    comp('1 F-3 el SHA-256 del mensaje queda en el registro al preguntar',
         ('%s arm-nucleo espera permiso' % id1) in registro() and ('SHA-256 de NUCLEO.MENSAJE ' + sha1) in registro())
    lineas_pedido = subprocess.run(
        [sys.executable, '-I', os.path.join(TOOLS, 'arm_paquete.py'), 'pedido', copia, '--publica', pub_pem,
         '--otra-huella', P.huella(reserva).hex()], capture_output=True, text=True)
    res1 = open(os.path.join(H.PENDIENTES, id1, 'RESUMEN.TXT'), encoding='utf-8').read()
    comp('1 el resumen es, tal cual, lo que dice «arm_paquete.py pedido» (las 5 líneas)',
         lineas_pedido.returncode == 0 and res1.startswith(lineas_pedido.stdout)
         and len(lineas_pedido.stdout.splitlines()) == 5)
    enviados.clear()
    T.avisa_pendientes(c)
    t = textos()
    comp('1 el Telegram dice qué se firma: versión, serie, SHA-256 del mensaje y de kernel8.img, claves de dentro',
         'Firmar Hispa-ARM 0.0.8' in t and 'serie 8' in t and sha1 in t and hashlib.sha256(im1).hexdigest() in t
         and ('principal %s, reserva %s' % (P.huella(principal).hex(), P.huella(reserva).hex())) in t)
    comp('1 el Telegram dice el PLAZO para contestar (hasta cuándo y cuánto queda)',
         'Tienes hasta el ' in t and ' a las ' in t and ('(23 h 59 min)' in t or '(24 h 00 min)' in t) and 'caduca' in t)
    si, no = botones()
    comp('1 hay botones Sí/No (callback_data de <= 64 octetos)',
         bool(si) and si.startswith('f:' + id1) and no == 'n:' + id1 and len(si) <= 64)
    comp('1 antes del Sí no hay nada firmado ni serie apuntada', series() == [] and H.lee_num('serie-arm') == 0)
    # el pedido en el «VPS» cambia DESPUÉS de recogido: a la Pi le da igual (firma su copia)
    open(os.path.join(VPSdeMentira.raiz, 'pedidos', id1, 'NUCLEO.MENSAJE'), 'wb').write(
        mensaje(P, imagen(P, 8, 8, claves, mas=(b'CAMBIADO-EN-EL-VPS',)), principal)[0])
    est = pulsa(si)
    info, arch = respuesta(id1)
    firma1 = arch.get('NUCLEO.FIRMA', b'')
    comp('1 Sí -> firmado, con NUCLEO.FIRMA de 64 octetos', est == 'firmado' and info and info.get('estado') == 'firmado'
         and len(firma1) == 64 and sorted(arch) == ['NUCLEO.FIRMA'])
    comp('1 la firma VERIFICA con la pública principal sobre el mensaje que se enseñó (arm_paquete.py)',
         P.ed_comprueba(principal, m1, firma1))
    comp('1 F-3 lo firmado es lo revisado: no vale para el mensaje cambiado en el VPS ni con un bit de menos',
         not P.ed_comprueba(principal, open(os.path.join(VPSdeMentira.raiz, 'pedidos', id1, 'NUCLEO.MENSAJE'), 'rb').read(), firma1)
         and not P.ed_comprueba(principal, m1[:-1] + bytes([m1[-1] ^ 1]), firma1))
    fm, ff = os.path.join(base, 'fuera', 'm1'), os.path.join(base, 'fuera', 'f1')
    open(fm, 'wb').write(m1)
    open(ff, 'wb').write(firma1)
    r = subprocess.run(['openssl', 'pkeyutl', '-verify', '-pubin', '-inkey', pub_pem, '-rawin', '-in', fm, '-sigfile', ff],
                       capture_output=True, text=True)
    comp('1 la firma VERIFICA también con openssl (otra implementación)', r.returncode == 0)
    comp('1 la respuesta dice el SHA-256 del mensaje firmado (el del Telegram)', info.get('sha256-mensaje') == sha1)
    comp('1 F-3 el SHA-256 de lo firmado queda en el registro de la Pi',
         ('%s arm-nucleo firmado 8' % id1) in registro() and ('SHA-256 del mensaje firmado ' + sha1) in registro())
    comp('1 F-2 la Pi apunta la serie en SU lista tras firmar (serie, versión, SHA-256 de kernel8.img)',
         series() == [(8, '0.0.8', hashlib.sha256(im1).hexdigest())] and H.lee_num('serie-arm') == 8)
    comp('1 el pedido deja de esperar y el permiso queda gastado',
         not espera(id1) and os.path.exists(os.path.join(H.USADOS, id1)))
    # «pega» (lo que se hace después en el PC) acepta la firma y el paquete se comprueba
    fs = os.path.join(base, 'fuera', 'n1.sinfirma')
    fn = os.path.join(base, 'fuera', 'n1.nucleo')
    fc = os.path.join(base, 'fuera', 'claves_placa.h')
    open(fs, 'wb').write(sinfirma1)
    open(fc, 'w').write('#define CLAVE_PRINCIPAL { %s }\n#define CLAVE_RESERVA { %s }\n'
                        % (', '.join('0x%02x' % x for x in principal), ', '.join('0x%02x' % x for x in reserva)))
    r1 = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'arm_paquete.py'), 'pega', fs, ff,
                         '--publica', pub_pem, '--salida', fn, '--claves', fc], capture_output=True, text=True)
    r2 = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'arm_paquete.py'), 'comprueba', fn,
                         '--publica', pub_pem], capture_output=True, text=True)
    comp('1 «arm_paquete.py pega» acepta la firma de la Pi y «comprueba» da el paquete por bueno',
         r1.returncode == 0 and r2.returncode == 0)
    if r1.returncode or r2.returncode:
        print(r1.stdout, r1.stderr, r2.stdout, r2.stderr)
    # el mismo ID no se firma dos veces aunque el VPS borre la respuesta
    shutil.rmtree(os.path.join(VPSdeMentira.raiz, 'respuestas', id1))
    os.unlink(os.path.join(H.HECHOS, id1))
    H.ronda()
    comp('1 el mismo pedido otra vez: NO se firma de nuevo ni queda esperando (un permiso, una firma)',
         not espera(id1) and len(series()) == 1 and respuesta(id1)[1] == {})

    # =================================================================== 2. NO
    print('--- 2. No: no se firma')
    im2 = imagen(P, 9, 9, claves)
    m2, _ = mensaje(P, im2, principal)
    id2 = pide(m2)
    H.ronda()
    enviados.clear()
    T.avisa_pendientes(c)
    si, no = botones()
    est = pulsa(no)
    info, arch = respuesta(id2)
    comp('2 No -> rechazado por Telegram, sin firma', est == 'no' and info and info.get('estado') == 'rechazado'
         and 'rechazado por Telegram' in info.get('motivo', '') and arch == {})
    comp('2 No -> la serie NO se apunta y el pedido deja de esperar',
         len(series()) == 1 and H.lee_num('serie-arm') == 8 and not espera(id2))
    comp('2 el registro dice por qué', ('%s arm-nucleo rechazado - rechazado por Telegram' % id2) in registro())
    est = pulsa(si)
    comp('2 un Sí después del No ya no firma nada', est == 'no-esta' and len(series()) == 1)

    # ============================================================== 3. CADUCADO
    print('--- 3. caduca sin respuesta: no se firma y sale el segundo mensaje')
    id3 = pide(m2)
    H.ronda()
    enviados.clear()
    T.avisa_pendientes(c)
    si, no = botones()
    T.avisa_caducados(c)
    comp('3 mientras espera, no se dice que haya caducado', 'CADUCADO' not in textos())
    viejo = time.time() - 25 * 3600
    os.utime(os.path.join(H.PENDIENTES, id3, 'PEDIDO.TXT'), (viejo, viejo))
    H.ronda()
    info, arch = respuesta(id3)
    comp('3 pasado el plazo: rechazado, sin firma, y el registro dice por qué',
         info and info.get('estado') == 'rechazado' and 'nadie lo ha aprobado en 24 horas' in info.get('motivo', '')
         and arch == {} and ('%s arm-nucleo rechazado - nadie lo ha aprobado' % id3) in registro())
    enviados.clear()
    T.avisa_caducados(c)
    t = textos()
    comp('3 el SEGUNDO mensaje: «el pedido … ha CADUCADO sin respuesta: NO se ha firmado nada»',
         id3 in t and 'CADUCADO sin respuesta' in t and 'NO se ha firmado nada' in t and 'Hispa-ARM' in t)
    comp('3 y se quitan los botones del aviso viejo', any(m == 'editMessageReplyMarkup' for m, _ in enviados))
    enviados.clear()
    T.avisa_caducados(c)
    H.ronda()
    T.avisa_caducados(c)
    comp('3 el aviso de caducado se dice UNA vez (no se repite en cada vuelta)', not enviados)
    est = pulsa(si)
    comp('3 un Sí tardío (el botón viejo) no firma nada', est == 'no-esta' and len(series()) == 1
         and respuesta(id3)[1] == {})
    # el caducado de un «No» o de una firma no se anuncia como caducado
    comp('3 ni el Sí (1) ni el No (2) dejaron aviso de caducado',
         not [n for n in os.listdir(H.ESTADO) if n.startswith('tg-caducado-')])
    # si Telegram falla al decirlo, se reintenta en la vuelta siguiente
    id3b = pide(m2)
    H.ronda()
    T.avisa_pendientes(c)
    os.utime(os.path.join(H.PENDIENTES, id3b, 'PEDIDO.TXT'), (viejo, viejo))
    H.ronda()

    def api_caida(c, metodo, params=None):
        raise OSError('sin red')
    T.api = api_caida
    T.avisa_caducados(c)
    T.api = api_de_mentira
    H.ronda()                   # la limpieza de la ronda no borra lo que falta por decir
    enviados.clear()
    T.avisa_caducados(c)
    comp('3 si Telegram no va, el aviso de caducado se reintenta (no se pierde)', id3b in textos())

    # ===================================================== 4. LA SERIE NO SUBE
    print('--- 4. la serie no sube: ni se pregunta ni se firma')

    def rechazado_sin_preguntar(nombre, m, trozo, **mas):
        ident = pide(m, **mas)
        antes = len(series())
        enviados.clear()
        H.ronda()
        T.avisa_pendientes(c)
        info, arch = respuesta(ident)
        bien = (info is not None and info.get('estado') == 'rechazado' and arch == {} and not espera(ident)
                and not enviados and len(series()) == antes and trozo in info.get('motivo', '')
                and any(ident in l and 'rechazado' in l and trozo in l for l in registro().splitlines()))
        comp('%s -> ni pregunta ni firma; motivo en el registro: «%s»'
             % (nombre, ' '.join((info or {}).get('motivo', 'SIN RESPUESTA').split())[:110]), bien)
        return ident

    rechazado_sin_preguntar('4 la MISMA serie ya firmada (8)', m1, 'NO SUBE')
    rechazado_sin_preguntar('4 una serie MENOR (7)', mensaje(P, imagen(P, 7, 7, claves), principal)[0], 'NO SUBE')
    # F-2: la lista es la de la Pi. Una lista «del pedido» no existe: no hay sitio para darla
    rechazado_sin_preguntar('4 F-2 un pedido que trae SU lista de series (archivo de más)', m1,
                            'archivo que no toca', mas_archivos={'SERIES.TXT': b''})
    guardada = open(H.ARM_SERIES).read()
    os.unlink(H.ARM_SERIES)
    rechazado_sin_preguntar('4 F-2 aunque la lista se pierda, la Pi recuerda la última serie firmada', m1, 'NO SUBE')
    open(H.ARM_SERIES, 'w').write(guardada)

    # ===================================================== 5. NÚCLEO DE QEMU
    print('--- 5. un núcleo de QEMU: ni se pregunta ni se firma')
    rechazado_sin_preguntar('5 núcleo con la marca «no es para la placa» (vigilante simulado)',
                            mensaje(P, imagen(P, 9, 9, claves, mas=(b'HISPA-NO-PLACA:vigilante simulado\0',)), principal)[0],
                            'NO VALE PARA LA PLACA')
    kp = list(P.CLAVES_DE_PRUEBAS.values())
    rechazado_sin_preguntar('5 núcleo con las claves DE PRUEBAS del repositorio dentro',
                            mensaje(P, imagen(P, 9, 9, (kp[0], kp[1])), kp[0])[0], 'NO VALE PARA LA PLACA')
    rechazado_sin_preguntar('5 núcleo con las claves a cero (sin incrustar)',
                            mensaje(P, imagen(P, 9, 9, (bytes(32), bytes(32))), principal)[0], 'NO VALE PARA LA PLACA')
    if '--nucleo-qemu' in sys.argv:
        q = open(sys.argv[sys.argv.index('--nucleo-qemu') + 1], 'rb').read()
        rechazado_sin_preguntar('5 el kernel8.img de QEMU DE VERDAD (%d octetos)' % len(q),
                                mensaje(P, q, kp[0])[0], 'NO VALE PARA LA PLACA')

    # ============================================= 6. LA PÚBLICA NO ESTÁ DENTRO
    print('--- 6. la pública de la Pi no está dentro: ni se pregunta ni se firma')
    rechazado_sin_preguntar('6 el núcleo lleva de principal OTRA clave (la de un atacante)',
                            mensaje(P, imagen(P, 9, 9, (otra, reserva)), otra)[0], 'no lleva DENTRO')
    rechazado_sin_preguntar('6 la principal de la Pi va dentro, pero como RESERVA',
                            mensaje(P, imagen(P, 9, 9, (otra, principal)), principal)[0], 'no lleva DENTRO')
    rechazado_sin_preguntar('6 la reserva de dentro no es la apuntada en la conf de la Pi',
                            mensaje(P, imagen(P, 9, 9, (principal, otra)), principal)[0], 'la apuntada es la')
    rechazado_sin_preguntar('6 el mensaje se armó para la clave de reserva (no para la que firma)',
                            mensaje(P, imagen(P, 9, 9, claves), reserva)[0], 'se armó para la clave')
    # F-1: no hay forma de decirle a la Pi con qué pública firmar
    rechazado_sin_preguntar('6 F-1 un pedido que trae SU pública (archivo PUBLICA)', m2,
                            'archivo que no toca', mas_archivos={'PUBLICA': otra.hex().encode()})
    idp = pide(m2, {'publica': otra.hex(), 'series': '/dev/null', 'otra-huella': P.huella(otra).hex()})
    H.ronda()
    comp('6 F-1/F-2 «publica=», «series=» y «otra-huella=» en la cabecera del pedido NO pintan nada (se revisa con lo de la Pi)',
         espera(idp) and P.huella(principal).hex() in open(os.path.join(H.PENDIENTES, idp, 'RESUMEN.TXT'), encoding='utf-8').read()
         and 'publica' not in open(os.path.join(H.PENDIENTES, idp, 'PEDIDO.TXT')).read())
    enviados.clear()
    T.avisa_pendientes(c)
    pulsa(botones()[1])        # No: fuera
    # mensajes rotos
    rechazado_sin_preguntar('6 un mensaje que no es de Hispa-ARM', b'hola' * 2000, 'no empieza por la etiqueta')
    rechazado_sin_preguntar('6 un mensaje con la imagen retocada (el SHA-512 de la cabecera no cuadra)',
                            m2[:-40] + b'X' + m2[-39:], 'Hispa-ARM:')
    rechazado_sin_preguntar('6 un mensaje más grande que el tope', m2 + bytes(H.MAX_MENSAJE_ARM), 'demasiado grande')

    # ============================ 7. EL MENSAJE CAMBIA ENTRE PREGUNTA Y FIRMA
    print('--- 7. el .mensaje cambia entre la pregunta y la firma: no se firma')
    m3, _ = mensaje(P, imagen(P, 10, 10, claves, mas=(b'OTRO-NUCLEO',)), principal)     # otro núcleo, también «bueno»
    # (a) cambia tras el aviso; se pulsa el Sí del aviso viejo
    ida = pide(m2)
    H.ronda()
    enviados.clear()
    T.avisa_pendientes(c)
    si, no = botones()
    open(os.path.join(H.PENDIENTES, ida, 'NUCLEO.MENSAJE'), 'wb').write(m3)
    est = pulsa(si)
    comp('7a cambia tras el aviso: el Sí NO aprueba («ha cambiado desde el aviso»)',
         est == 'cambiado' and not os.path.exists(os.path.join(H.APROBADOS, ida)) and len(series()) == 1)
    H.ronda()
    comp('7a y la ronda no firma nada', respuesta(ida)[0] is None and len(series()) == 1)
    pulsa(no)
    # (b) cambia DESPUÉS del Sí y antes de que la ronda firme (la carrera de verdad)
    idb = pide(m2)
    H.ronda()
    enviados.clear()
    T.avisa_pendientes(c)
    si, no = botones()
    ronda_de_verdad = T.firma_ya
    T.firma_ya = lambda: (True, '')                 # el Sí queda dado, pero la ronda aún no ha corrido
    est = pulsa(si)
    T.firma_ya = ronda_de_verdad
    comp('7b el Sí queda dado (aprobados/ID) para el mensaje que se enseñó',
         est == 'firmado' and os.path.exists(os.path.join(H.APROBADOS, idb)))
    open(os.path.join(H.PENDIENTES, idb, 'NUCLEO.MENSAJE'), 'wb').write(m3)
    H.ronda()
    info, arch = respuesta(idb)
    comp('7b cambia entre el Sí y la firma: NO se firma (rechazado: «no es el que se aprobó»)',
         info and info.get('estado') == 'rechazado' and 'no es el que se aprobó' in info.get('motivo', '')
         and arch == {} and len(series()) == 1 and H.lee_num('serie-arm') == 8)
    comp('7b queda en el registro, y el permiso no sirve para otra vez',
         ('%s arm-nucleo rechazado - el pedido no es el que se aprobó' % idb) in registro()
         and not os.path.exists(os.path.join(H.APROBADOS, idb)) and not espera(idb))
    # (c) cambia entre la revisión y el aviso: no se ofrece botón
    idc = pide(m2)
    H.ronda()
    open(os.path.join(H.PENDIENTES, idc, 'NUCLEO.MENSAJE'), 'wb').write(m3)
    enviados.clear()
    T.avisa_pendientes(c)
    comp('7c cambia antes del aviso: Telegram NO ofrece botón («no es el que se revisó»)',
         botones() == (None, None) and 'no es el que se revisó' in textos())
    open(os.path.join(H.PENDIENTES, idc, 'RECHAZADO'), 'w').close()
    H.ronda()
    # (d) la CLAVE de la Pi cambia entre el Sí y la firma: lo revisado ya no vale
    idd = pide(m2)
    H.ronda()
    enviados.clear()
    T.avisa_pendientes(c)
    si, no = botones()
    T.firma_ya = lambda: (True, '')
    pulsa(si)
    T.firma_ya = ronda_de_verdad
    os.rename(pem, pem + '.buena')
    ka = ed25519.Ed25519PrivateKey.from_private_bytes(otra_sem)
    open(pem, 'wb').write(ka.private_bytes(s.Encoding.PEM, s.PrivateFormat.PKCS8, s.NoEncryption()))
    H.ronda()
    info, arch = respuesta(idd)
    comp('7d F-1 si la clave de la Pi ya no es la de dentro al ir a firmar: NO se firma (se revisa otra vez, con la clave del momento)',
         info and info.get('estado') == 'rechazado' and 'no lleva DENTRO' in info.get('motivo', '') and arch == {}
         and len(series()) == 1)
    # con la conf apuntando la huella de la principal, la clave cambiada se nota antes
    open(os.environ['HISPA_FIRMA_CONF'], 'a').write('arm_principal_huella=%s\n' % P.huella(principal).hex())
    rechazado_sin_preguntar('7d con «arm_principal_huella=» en la conf, una clave que no es la apuntada no firma',
                            mensaje(P, imagen(P, 9, 9, (otra, reserva)), otra)[0], 'no es la apuntada en la conf')
    os.replace(pem + '.buena', pem)
    # (e) dos pedidos de la misma serie, los dos con Sí: solo se firma uno
    ide1, ide2 = pide(m2), pide(mensaje(P, imagen(P, 9, 9, claves, mas=(b'GEMELO',)), principal)[0])
    H.ronda()
    for ident in (ide1, ide2):
        r = T.lee_pendiente(ident)
        T.escribe_aprobado(ident, r[1], r[0], 'prueba')
    H.ronda()
    e1, e2 = respuesta(ide1)[0], respuesta(ide2)[0]
    comp('7e dos pedidos de la MISMA serie aprobados a la vez: se firma UNO y el otro «NO SUBE»',
         e1.get('estado') == 'firmado' and e2.get('estado') == 'rechazado' and 'NO SUBE' in e2.get('motivo', '')
         and [x[0] for x in series()] == [8, 9])

    # ============================================ 8. LA PI SIN CLAVE O SIN CONF
    print('--- 8. una Pi sin la clave, sin la huella de la reserva o sin la herramienta')
    m4, _ = mensaje(P, imagen(P, 11, 11, claves), principal)
    conf = open(os.environ['HISPA_FIRMA_CONF']).read()
    open(os.environ['HISPA_FIRMA_CONF'], 'w').write('servidor=vps.de.mentira\n')
    rechazado_sin_preguntar('8 sin «arm_reserva_huella=» en la conf', m4, 'arm_reserva_huella')
    open(os.environ['HISPA_FIRMA_CONF'], 'w').write(conf)
    os.rename(pem, pem + '.quita')
    rechazado_sin_preguntar('8 sin la clave de Hispa-ARM', m4, 'no tiene la clave de Hispa-ARM')
    open(pem, 'w').write(kf.private_bytes(s.Encoding.Raw, s.PrivateFormat.Raw, s.NoEncryption()).hex() + '\n')
    rechazado_sin_preguntar('8 con una clave que no es un PEM', m4, 'no se entiende')
    os.replace(pem + '.quita', pem)
    H.ARM_HERRAMIENTA = os.path.join(base, 'no-hay')
    sys.path.remove(TOOLS)
    del sys.modules['arm_paquete']
    rechazado_sin_preguntar('8 sin arm_paquete.py instalado', m4, 'no tiene arm_paquete.py')
    H.ARM_HERRAMIENTA = TOOLS
    # la clave de RESERVA no está en la «Pi»: en llaves/ solo hay la de la familia y la principal
    comp('8 en llaves/ de la Pi solo están la de la familia y la PRINCIPAL de Hispa-ARM (la de reserva, nunca)',
         sorted(os.listdir(os.path.join(base, 'llaves'))) == ['familia-ed25519.key', 'hispa-arm-principal.pem'])
    # y al final sigue firmando lo bueno
    id9 = pide(m4)
    H.ronda()
    enviados.clear()
    T.avisa_pendientes(c)
    pulsa(botones()[0])
    info, arch = respuesta(id9)
    comp('8 después de todo, un pedido bueno (serie 11) se firma y verifica',
         info.get('estado') == 'firmado' and P.ed_comprueba(principal, m4, arch['NUCLEO.FIRMA'])
         and [x[0] for x in series()] == [8, 9, 11])
    comp('8 el registro no lleva nada secreto (ni la privada ni el PEM)',
         'PRIVATE' not in registro() and otra_sem.hex() not in registro())

    # =============================================== 9. EL LADO DEL VPS (pide_firma.py)
    print('--- 9. el lado del que pide: «pide_firma.py arm-nucleo» comprueba lo que vuelve')
    sys.path.insert(0, os.path.join(AQUI, '..', 'vps'))
    sys.path.insert(0, TOOLS)
    import pide_firma as V
    V.PEDIDOS = os.path.join(VPSdeMentira.raiz, 'pedidos')
    V.RESPUESTAS = os.path.join(VPSdeMentira.raiz, 'respuestas')
    V.RECIBIDO = os.path.join(base, 'fuera', 'recibido')
    contesta = ['si']

    def pide_de_mentira(tipo, archivos, extra=None, espera=900):
        # como V.pide, sin root ni el grupo hispafirma: deja el pedido, corre la Pi y contesta por Telegram
        ident = pide(archivos['NUCLEO.MENSAJE'], extra)
        H.ronda()
        if espera_pend(ident):
            enviados.clear()
            T.avisa_pendientes(c)
            pulsa(botones()[0 if contesta[0] == 'si' else 1])
        return V.espera_respuesta(ident, tipo, 5)
    espera_pend = espera
    V.pide = pide_de_mentira
    m5, _ = mensaje(P, imagen(P, 12, 12, claves), principal)
    f5 = os.path.join(base, 'fuera', 'm5.mensaje')
    open(f5, 'wb').write(m5)
    sal = os.path.join(base, 'fuera', 'sal')

    def orden(*a):
        try:
            return V.orden_arm_nucleo(list(a)) or 0
        except SystemExit as x:
            return x.code
    contesta[0] = 'no'
    comp('9 con un No: sale 3 (rechazado) y no deja nada',
         orden('--mensaje', f5, '--publica', pub_pem, '--sal', sal) == 3 and not os.path.exists(os.path.join(sal, 'NUCLEO.FIRMA')))
    contesta[0] = 'si'
    otra_pub = os.path.join(base, 'fuera', 'otra.hex')
    open(otra_pub, 'w').write(otra.hex() + '\n')
    m6, _ = mensaje(P, imagen(P, 13, 13, claves), principal)
    f6 = os.path.join(base, 'fuera', 'm6.mensaje')
    open(f6, 'wb').write(m6)
    comp('9 si la firma que vuelve no es de la pública que se espera: sale 1 y NO deja nada',
         orden('--mensaje', f6, '--publica', otra_pub, '--sal', sal) == 1 and not os.path.exists(os.path.join(sal, 'NUCLEO.FIRMA')))
    m7, _ = mensaje(P, imagen(P, 14, 14, claves), principal)
    f7 = os.path.join(base, 'fuera', 'm7.mensaje')
    open(f7, 'wb').write(m7)
    r = orden('--mensaje', f7, '--publica', pub_pem, '--sal', sal)
    fsal = os.path.join(sal, 'NUCLEO.FIRMA')
    comp('9 con un Sí: sale 0 y deja NUCLEO.FIRMA, que verifica sobre el mensaje pedido',
         r == 0 and os.path.exists(fsal) and P.ed_comprueba(principal, m7, open(fsal, 'rb').read()))
    comp('9 la «--publica» del que pide solo COMPRUEBA lo que vuelve: al pedido no viaja (solo PEDIDO.TXT y NUCLEO.MENSAJE)',
         all(sorted(os.listdir(os.path.join(V.PEDIDOS, n))) == ['NUCLEO.MENSAJE', 'PEDIDO.TXT']
             for n in os.listdir(V.PEDIDOS) if n.endswith(('arm%03d' % N_ID[0],))))

    print('\n== arm-nucleo: %d bien, %d mal' % (len(OK), len(MAL)))
    for n in MAL:
        print('   MAL: ' + n)
    return 1 if MAL else 0


if __name__ == '__main__':
    sys.exit(main())
