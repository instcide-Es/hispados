#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/prueba_mtls.py - el Panel Hispa con
# certificado de cliente (mTLS, docs/64/PANEL.md §16): UNA petición por HTTPS
# al nginx del panel, como la haría un navegador con (o sin) su certificado.
# La usan panel/pruebas/pruebas_mtls.sh (anfitrión, con el NGINX del paquete) y
# pruebas_vps_panel.sh (la parte C, en QEMU). Dice una línea:
#   «http CÓDIGO ESTADO TEXTO»  si el panel contesta
#   «cerrada ...»               si se cierra sin contestar nada (444 de nginx, o
#                               el saludo de TLS no acaba: alerta, protocolo...)
# Órdenes (URL = https://EQUIPO:PUERTO):
#   prueba_mtls.py URL pagina                         GET /
#   prueba_mtls.py URL entra CUENTA CLAVE             el primer paso (contraseña)
#   prueba_mtls.py URL sesion CUENTA CLAVE SECRETO SES  entrar entero (contraseña y
#                                                     TOTP; un paso del TOTP nuevo); la
#                                                     galleta y el CSRF, en SES
#   prueba_mtls.py URL api SES ACCION [clave=valor...]  una acción con esa sesión
#   prueba_mtls.py URL sube SES RUTA NOMBRE           archivo-sube (por el auth_request)
# Opciones (antes de la orden): --cert C --clave K (el certificado de cliente,
# PEM), --forja VALOR (manda X-Hispa-Cliente: VALOR, como haría un atacante),
# --desde IP (la dirección de origen), --tls12 (solo TLS 1.2).
import base64, hashlib, hmac, http.client, json, os, socket, ssl, struct, sys, time, urllib.parse

a = sys.argv[1:]
URL = a.pop(0)
op = {'cert': None, 'clave': None, 'forja': None, 'desde': None, 'tls12': False}
while a and a[0].startswith('--'):
    k = a.pop(0)[2:]
    op[k] = True if k == 'tls12' else a.pop(0)
ORDEN = a.pop(0)
u = urllib.parse.urlparse(URL)
HOST, PUERTO = u.hostname, u.port
ORIGEN = 'https://%s:%d' % (HOST, PUERTO)
CTX = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
CTX.check_hostname = False
CTX.verify_mode = ssl.CERT_NONE
if op['tls12']:
    CTX.minimum_version = CTX.maximum_version = ssl.TLSVersion.TLSv1_2
if op['cert']:
    CTX.load_cert_chain(op['cert'], op['clave'])


def pide(metodo, ruta, cuerpo=None, galleta='', csrf='', tipo='application/x-www-form-urlencoded'):
    c = http.client.HTTPSConnection(HOST, PUERTO, timeout=30, context=CTX, source_address=(op['desde'], 0) if op['desde'] else None)
    h = {'Host': '%s:%d' % (HOST, PUERTO), 'User-Agent': 'prueba-mtls', 'Origin': ORIGEN}
    if galleta:
        h['Cookie'] = '__Host-hispa=' + galleta
    if csrf:
        h['X-Hispa-CSRF'] = csrf
    if op['forja']:
        h['X-Hispa-Cliente'] = op['forja']
    if cuerpo is not None:
        h['Content-Type'] = tipo
    try:
        c.request(metodo, ruta, body=cuerpo, headers=h)
        r = c.getresponse()
        d = r.read()
    except (ssl.SSLError, ConnectionError, http.client.HTTPException, socket.timeout, OSError) as e:
        c.close()
        return None, ('cerrada %s: %s' % (type(e).__name__, e)).replace('\n', ' ')[:300], ''
    sc = r.getheader('Set-Cookie') or ''
    c.close()
    return r.status, d, sc


def json_de(d):
    try:
        j = json.loads(d)
    except Exception:
        j = {'estado': '?', 'texto': d[:200].decode('utf-8', 'replace'), 'datos': {}}
    return j


def linea(s, d):
    if s is None:
        print(d)
        return
    j = json_de(d) if d[:1] == b'{' else {'estado': '-', 'texto': '%d octetos' % len(d)}
    print('http %d %s %s' % (s, j.get('estado'), str(j.get('texto')).replace('\n', ' ')[:300]))


def totp(sec, paso):
    sec = sec.replace(' ', '').upper()
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    h = hmac.new(k, struct.pack('>Q', paso), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


def lee_ses(f):
    try:
        return json.load(open(f))
    except Exception:
        return {}


if ORDEN == 'pagina':
    s, d, _ = pide('GET', '/')
    if s is None:
        print(d)
    else:
        print('http %d - %s' % (s, 'la página del panel' if b'Panel Hispa' in d else '%d octetos' % len(d)))
elif ORDEN == 'entra':
    s, d, _ = pide('POST', '/api/entra', urllib.parse.urlencode({'usuario': a[0], 'clave': a[1]}).encode())
    linea(s, d)
elif ORDEN == 'sesion':
    cuenta, clave, secreto, f = a[0], a[1], a[2], a[3]
    s, d, _ = pide('POST', '/api/entra', urllib.parse.urlencode({'usuario': cuenta, 'clave': clave}).encode())
    if s is None or json_de(d).get('estado') != 'bien':
        print('sesion mal (entra):', d if s is None else d[:300].decode('utf-8', 'replace'))
        sys.exit(1)
    pend = json_de(d)['datos'].get('pend', '')
    # un paso del TOTP que no se haya usado aún (el panel no deja repetir)
    pasos = f + '.pasos'
    ya = int(open(pasos).read()) if os.path.exists(pasos) else 0
    while True:
        p = int(time.time() // 30)
        if p > ya and 30 - time.time() % 30 > 3:
            break
        time.sleep(1)
    open(pasos, 'w').write(str(p))
    s, d, sc = pide('POST', '/api/entra-2fa', urllib.parse.urlencode({'pend': pend, 'codigo': totp(secreto, p)}).encode())
    j = json_de(d) if s is not None else {}
    g = sc.split('__Host-hispa=')[1].split(';')[0] if '__Host-hispa=' in sc else ''
    if s is None or j.get('estado') != 'bien' or not g:
        print('sesion mal (2fa):', d if s is None else d[:300].decode('utf-8', 'replace'))
        sys.exit(1)
    json.dump({'galleta': g, 'csrf': j['datos'].get('csrf', '')}, open(f, 'w'))
    print('sesion bien')
elif ORDEN == 'api':
    ses = lee_ses(a[0])
    s, d, _ = pide('POST', '/api/' + a[1], urllib.parse.urlencode(dict(x.split('=', 1) for x in a[2:])).encode(), ses.get('galleta', ''), ses.get('csrf', ''))
    linea(s, d)
elif ORDEN == 'sube':
    ses = lee_ses(a[0])
    s, d, _ = pide('POST', '/api/archivo-sube?' + urllib.parse.urlencode({'ruta': a[1], 'nombre': a[2], 'sobre': 'si'}), b'hola mtls\n', ses.get('galleta', ''), ses.get('csrf', ''),
                   tipo='application/octet-stream')
    linea(s, d)
else:
    print('prueba_mtls: no sé «%s»' % ORDEN)
    sys.exit(2)
