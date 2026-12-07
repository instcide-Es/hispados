#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/panel/pruebas/prueba_panel_pila.py - el Panel Hispa
# con la pila de verdad (docs/64/PANEL.md), en QEMU: nginx delante (la acción
# panel-nginx, TLS en 8443) y MariaDB (crear, copia, borrar, restaurar).
#   prueba_panel_pila.py DIRECTO HTTPS CODIGO_ALTA
# Lo de en medio sale como «  bien: ...» o «  MAL:  ...».
import sys, json, time, hmac, hashlib, base64, struct, http.client, urllib.parse, re, ssl

DIR, TLS, ALTA = sys.argv[1], sys.argv[2], sys.argv[3]
bien = mal = 0
CLAVE = 'Clave-ñ€9x'


def mira(c, t, extra=''):
    global bien, mal
    if c:
        bien += 1
        print('  bien: ' + t, flush=True)
    else:
        mal += 1
        print('  MAL:  ' + t + ' | ' + str(extra)[:700], flush=True)


def totp(sec, d=0):
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    c = int(time.time() // 30) + d
    h = hmac.new(k, struct.pack('>Q', c), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


class Nav:
    def __init__(self, base, extra=None):
        self.u = urllib.parse.urlparse(base)
        self.origen = '%s://%s:%d' % (self.u.scheme, self.u.hostname, self.u.port)
        self.galleta = self.csrf = ''
        self.extra = extra or {}

    def pide(self, metodo, ruta, cuerpo=None, cab=None):
        if self.u.scheme == 'https':
            c = http.client.HTTPSConnection(self.u.hostname, self.u.port, timeout=180, context=ssl._create_unverified_context())
        else:
            c = http.client.HTTPConnection(self.u.hostname, self.u.port, timeout=180)
        h = {'Host': '%s:%d' % (self.u.hostname, self.u.port), 'Origin': self.origen, 'User-Agent': 'prueba-pila'}
        if self.galleta:
            h['Cookie'] = '__Host-hispa=' + self.galleta
        if self.csrf:
            h['X-Hispa-CSRF'] = self.csrf
        if cuerpo is not None:
            h['Content-Type'] = 'application/x-www-form-urlencoded'
        h.update(self.extra)
        h.update(cab or {})
        c.request(metodo, ruta, body=cuerpo, headers=h)
        r = c.getresponse()
        d = r.read()
        m = re.match(r'__Host-hispa=([0-9a-f]*);', r.getheader('Set-Cookie') or '')
        if m:
            self.galleta = m.group(1)
        c.close()
        return r.status, dict((k.lower(), v) for k, v in r.getheaders()), d

    def api(self, acc, datos=None):
        s, h, d = self.pide('POST', '/api/' + acc, urllib.parse.urlencode(datos or {}).encode())
        try:
            j = json.loads(d)
        except Exception:
            j = {'estado': '?', 'texto': d[:200], 'datos': {}}
        j['_http'] = s
        return j

    def entra(self, codigo):
        j = self.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
        if j['estado'] != 'bien':
            return j
        j = self.api('entra-2fa', {'pend': j['datos']['pend'], 'codigo': codigo})
        if j['estado'] == 'bien':
            self.csrf = j['datos']['csrf']
        return j


def nuevo_paso():
    time.sleep(30 - time.time() % 30 + 0.5)


def espera_tarea(n, num, plazo=300):
    t0 = time.time()
    while time.time() - t0 < plazo:
        j = n.api('tarea-mira', {'num': num})
        ts = j['datos'].get('tareas', [])
        if ts and not ts[0]['en_marcha']:
            return ts[0]
        time.sleep(2)
    return {'codigo': -2, 'texto': 'no acaba'}


# 1. entrar directo (el alta del 2FA) y poner nginx delante
d = Nav(DIR)
j = d.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
pend = j['datos'].get('pend', '')
j = d.api('alta-2fa', {'pend': pend, 'codigo': ALTA})
sec = j['datos'].get('secreto', '')
if sec:
    j = d.api('entra-2fa', {'pend': pend, 'codigo': totp(sec)})
mira(sec and j['estado'] == 'bien', 'directo: entrar (alta del 2FA con el código de la consola y TOTP)', j)
codigos = j['datos'].get('codigos', [])
d.csrf = j['datos'].get('csrf', '')
j = d.api('panel-nginx')
huella = j['datos'].get('huella', '')
open(sys.argv[4], 'w').write(huella)
mira(j['estado'] == 'bien' and '8443' in j['texto'] and 'el nginx del panel' in j['texto'] and 'solo por Tailscale' in j['texto'] and re.fullmatch(r'([0-9A-F]{2}:){31}[0-9A-F]{2}', huella),
     'panel-nginx: el nginx del panel aparte (servicio nginx-panel, uid «panel»; /casa/.conf/nginx-panel/nginx.conf), el certificado propio (OPENSSL del paquete acme, como «panel»), NGINX -t; solo por Tailscale; y la huella SHA-256', j)
time.sleep(3)
# lo de por omisión: desde fuera de Tailscale (la red de QEMU), el 8443 ni contesta
try:
    c = http.client.HTTPSConnection(urllib.parse.urlparse(TLS).hostname, urllib.parse.urlparse(TLS).port, timeout=8, context=ssl._create_unverified_context())
    c.request('GET', '/')
    c.getresponse().read()
    cerrado = False
except Exception:
    cerrado = True
mira(cerrado, 'por omisión, el 8443 no se ve desde fuera de Tailscale (el cortafuegos: 8443/tcp:tunel)')
j = d.api('ajustes', {'desde': 'todos'})
mira(j['estado'] == 'bien' and 'INTERNET' in j['texto'], 'Seguridad: abrir el panel a Internet (con el 2FA reciente)', j)
time.sleep(2)

# 2. por nginx con TLS
n = Nav(TLS)
s, h, b = n.pide('GET', '/')
mira(s == 200 and b'Panel Hispa' in b and 'max-age' in h.get('strict-transport-security', '') and "frame-ancestors 'none'" in h.get('content-security-policy', ''),
     'https://…:8443/: la página por nginx (con HSTS y la CSP del panel)', (s, h))
nuevo_paso()
j = n.entra(totp(sec))
mira(j['estado'] == 'bien' and len(n.galleta) == 64, 'por nginx (TLS): entrar con contraseña y TOTP; la galleta', j)
# 3. X-Real-IP: la de nginx (la de verdad); la que diga el cliente, no
n2 = Nav(TLS, {'X-Real-IP': '203.0.113.50', 'X-Hispa-Nginx': '0' * 64})
j2 = n2.entra(codigos[0] if codigos else '')
n3 = Nav(DIR, {'X-Real-IP': '203.0.113.51', 'X-Hispa-Nginx': '0' * 64})
j3 = n3.entra(codigos[1] if len(codigos) > 1 else '')
ss = n.api('sesiones')['datos'].get('sesiones', [])
ips = sorted(x['ip'] for x in ss)
mira(j2['estado'] == 'bien' and j3['estado'] == 'bien' and ips and all(x == '10.0.2.2' for x in ips) and len(ips) >= 3,
     'X-Real-IP: por nginx, la que pone nginx (10.0.2.2), aunque el cliente mande la suya y una marca falsa; directo, igual (sin la marca no se cree): %s' % ' '.join(ips), (j2, j3, ss))
j = n.api('estado')
mira(j['estado'] == 'bien' and 'cpu_total' in j['datos'] and any(x['nombre'] == 'nginx' and x['estado'] == 'en marcha' for x in j['datos'].get('servicios', [])),
     'Inicio por nginx: la CPU y «nginx» en marcha', j)

# 4. MariaDB de verdad
t0 = time.time()
while time.time() - t0 < 400:
    j = n.api('bases')
    if j['estado'] == 'bien' and j['datos'].get('mariadb') and 'bases' in j['datos']:
        break
    time.sleep(5)
mira(j['estado'] == 'bien' and 'bases' in j['datos'], 'Bases de datos: MariaDB contesta (el cliente como «datos», con su root.cnf)', j)
j = n.api('base-crea', {'nombre': 'tienda', 'usuario': 'tendero'})
pw = j['datos'].get('clave', '')
j2 = n.api('bases')
mira(j['estado'] == 'bien' and len(pw) == 32 and 'tienda' in [x['nombre'] for x in j2['datos'].get('bases', [])] and 'tendero' in j2['datos'].get('usuarios', []),
     'crear la base «tienda» con el usuario «tendero» (contraseña al azar): están', (j, j2))
j = n.api('base-copia', {'nombre': 'tienda'})
t = espera_tarea(n, j['datos'].get('tarea', 0)) if j['estado'] == 'bien' else {'codigo': -1}
j2 = n.api('bases')
cop = [x for x in j2['datos'].get('copias', []) if x.startswith('tienda-')]
mira(t.get('codigo') == 0 and cop, 'la copia (mariadb-dump, una tarea como «datos»): %s' % (cop[:1]), (j, t))
j = n.api('base-borra', {'nombre': 'tienda', 'confirma': 'tienda'})
j2 = n.api('bases')
mira(j['estado'] == 'bien' and 'tienda' not in [x['nombre'] for x in j2['datos'].get('bases', [])], 'borrar la base (escribiendo su nombre): ya no está', (j, j2))
j = n.api('base-restaura', {'copia': cop[0] if cop else 'x.sql'})
t = espera_tarea(n, j['datos'].get('tarea', 0)) if j['estado'] == 'bien' else {'codigo': -1}
j2 = n.api('bases')
mira(t.get('codigo') == 0 and 'tienda' in [x['nombre'] for x in j2['datos'].get('bases', [])], 'restaurar la copia: la base vuelve', (j, t, j2))
print('panel-pila: %d bien, %d mal' % (bien, mal))
sys.exit(1 if mal else 0)
