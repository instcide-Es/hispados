#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/prueba_edicion.py - Hispa-Servidor, fase 3
# (docs/64/SERVIDOR.md, apartado 16): lo que necesita pruebas_servidor.sh
# (PARTES «edicion») de Python:
#   prueba_edicion.py totp SECRETO            el código TOTP de ahora (RFC 6238)
#   prueba_edicion.py dhcp RED.pcap           los nombres de equipo (la opción
#                                              12) que ha dicho por DHCP, en
#                                              orden y sin repetir seguidos
#   prueba_edicion.py panel URL SECRETO CLAVE  entrar en el Panel (por nginx,
#                                              HTTPS) con la contraseña y el
#                                              2FA; antes, con un código malo
# Lo de en medio sale como «  bien: ...» o «  MAL:  ...».
import base64, hashlib, hmac, http.client, json, re, ssl, struct, sys, time, urllib.parse


def totp(sec, t=None, d=0):
    sec = sec.replace(' ', '').upper()
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    c = int((t if t is not None else time.time()) // 30) + d
    h = hmac.new(k, struct.pack('>Q', c), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


if sys.argv[1] == 'totp':
    # (si quedan menos de 4 s del paso, el siguiente: no se pasa mientras se teclea)
    t = time.time()
    if 30 - t % 30 < 4:
        time.sleep(30 - t % 30 + 0.5)
    print(totp(sys.argv[2]))
    sys.exit(0)

if sys.argv[1] == 'dhcp':
    # el pcap de filter-dump de QEMU: cabecera de 24 y, de cada trama, 16 y sus octetos
    b = open(sys.argv[2], 'rb').read()
    orden = '<' if b[:4] == b'\xd4\xc3\xb2\xa1' else '>'
    p, nombres = 24, []
    while p + 16 <= len(b):
        n = struct.unpack_from(orden + 'I', b, p + 8)[0]
        t = b[p + 16:p + 16 + n]
        p += 16 + n
        # Ethernet (IPv4), IP (UDP), UDP del 68 al 67, BOOTP (236) y la galleta de DHCP
        if len(t) < 14 + 20 + 8 + 240 or t[12:14] != b'\x08\x00' or t[23] != 17:
            continue
        ip = 14 + (t[14] & 15) * 4
        if struct.unpack_from('>HH', t, ip) != (68, 67) or t[ip + 8 + 236:ip + 8 + 240] != b'\x63\x82\x53\x63':
            continue
        o = ip + 8 + 240
        while o + 1 < len(t) and t[o] != 255:
            if t[o] == 0:
                o += 1
                continue
            if t[o] == 12:
                x = t[o + 2:o + 2 + t[o + 1]].decode('ascii', 'replace')
                if not nombres or nombres[-1] != x:
                    nombres.append(x)
            o += 2 + t[o + 1]
    print(' '.join(nombres))
    sys.exit(0)

URL, SECRETO, CLAVE = sys.argv[2], sys.argv[3], sys.argv[4]
u = urllib.parse.urlparse(URL)
HOST, PUERTO = u.hostname, u.port
ORIGEN = 'https://%s:%d' % (HOST, PUERTO)
CTX = ssl.create_default_context()
CTX.check_hostname = False
CTX.verify_mode = ssl.CERT_NONE
bien = mal = 0


def mira(c, t, extra=''):
    global bien, mal
    if c:
        bien += 1
        print('  bien: ' + t, flush=True)
    else:
        mal += 1
        print('  MAL:  ' + t + ' | ' + str(extra)[:600], flush=True)


class Nav:
    def __init__(self):
        self.galleta = ''
        self.csrf = ''

    def pide(self, metodo, ruta, cuerpo=None):
        c = http.client.HTTPSConnection(HOST, PUERTO, timeout=120, context=CTX)
        h = {'Host': '%s:%d' % (HOST, PUERTO), 'User-Agent': 'prueba-edicion', 'Origin': ORIGEN}
        if self.galleta:
            h['Cookie'] = '__Host-hispa=' + self.galleta
        if self.csrf:
            h['X-Hispa-CSRF'] = self.csrf
        if cuerpo is not None:
            h['Content-Type'] = 'application/x-www-form-urlencoded'
        c.request(metodo, ruta, body=cuerpo, headers=h)
        r = c.getresponse()
        d = r.read()
        m = re.match(r'__Host-hispa=([0-9a-f]*);', r.getheader('Set-Cookie') or '')
        if m:
            self.galleta = m.group(1)
        v = c.sock.version() if c.sock else '?'
        c.close()
        return r.status, d, v

    def api(self, accion, datos=None):
        s, d, v = self.pide('POST', '/api/' + accion, urllib.parse.urlencode(datos or {}).encode())
        try:
            j = json.loads(d)
        except Exception:
            j = {'estado': '?', 'texto': d[:200].decode('utf-8', 'replace'), 'datos': {}}
        j['_http'] = s
        j['_tls'] = v
        return j


n = Nav()
try:
    s, d, v = n.pide('GET', '/')
except Exception as e:
    mira(False, 'el Panel por nginx (HTTPS)', e)
    print('edicion-panel: %d bien, %d mal' % (bien, mal))
    sys.exit(1)
mira(s == 200 and b'Panel Hispa' in d and v == 'TLSv1.3', 'el Panel por nginx: HTTPS (%s, el certificado propio) en el puerto %d: la página' % (v, PUERTO), (s, v, d[:100]))
j = n.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
mira(j['estado'] == 'bien' and j['datos'].get('paso') == '2fa' and not n.galleta,
     'la contraseña buena: pide el 2FA (dado de alta en la primera entrada; aún no hay galleta)', j)
pend = j['datos'].get('pend', '')
malo = '%06d' % ((int(totp(SECRETO)) + 1) % 1000000)
j = n.api('entra-2fa', {'pend': pend, 'codigo': malo})
mira(j['estado'] != 'bien' and not n.galleta, 'con un código del 2FA malo, no se entra', j)
j = n.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
pend = j['datos'].get('pend', '')
j = n.api('entra-2fa', {'pend': pend, 'codigo': totp(SECRETO)})
ok = j['estado'] == 'bien' and n.galleta
if ok:
    n.csrf = j['datos'].get('csrf', '')
mira(ok, 'con el código del 2FA (el secreto de la primera entrada): dentro', j)
j = n.api('estado')
mira(j['estado'] == 'bien' and j['_http'] == 200, 'dentro: Inicio (/api/estado)', j)
j = n.api('webs')
ws = [w.get('dominio') for w in j.get('datos', {}).get('webs', [])]
mira(j['estado'] == 'bien' and 'prueba.hispa' in ws and j['datos'].get('nginx') == 1,
     'Webs: la de la primera entrada (prueba.hispa), con nginx', j)
print('edicion-panel: %d bien, %d mal' % (bien, mal))
