#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/panel/pruebas/prueba_panel.py - el Panel Hispa
# de punta a punta (docs/64/PANEL.md): un navegador de mentira contra PANELD
# (y el ayudante, y el gestor) en el anfitrión, o contra Hispa-64 en QEMU.
#   prueba_panel.py anfitrion BASE CARPETA PANEL   (lo lanza pruebas_panel.sh)
#   prueba_panel.py qemu BASE                       (lo lanza pruebas_servidor.sh)
# Lo de en medio sale como «  bien: ...» o «  MAL:  ...».
import sys, os, shutil, socket, json, time, hmac, hashlib, base64, struct, subprocess, http.client, urllib.parse, re

modo, BASE = sys.argv[1], sys.argv[2]
A = sys.argv[3] if len(sys.argv) > 3 else ''
PANEL = sys.argv[4] if len(sys.argv) > 4 else ''
u = urllib.parse.urlparse(BASE)
HOST, PUERTO = u.hostname, u.port
ORIGEN = '%s://%s:%d' % (u.scheme, HOST, PUERTO)
bien = mal = 0


def ok(t):
    global bien
    bien += 1
    print('  bien: ' + t, flush=True)


def ko(t):
    global mal
    mal += 1
    print('  MAL:  ' + t, flush=True)


def mira(c, t, extra=''):
    (ok if c else ko)(t + ('' if c else ' | ' + str(extra)[:600]))


def totp(sec, t=None, d=0):
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    c = int((t if t is not None else time.time()) // 30) + d
    h = hmac.new(k, struct.pack('>Q', c), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


# [auditoría A1, M2] en el anfitrión, lo normal es llegar como el nginx del
# panel: por su socket de Unix (PANELD mira con SO_PEERCRED que sea su uid),
# con TLS (Origin https://) y la IP en X-Real-IP. Cada navegador con su IP
# (los fallos y los vetos van por IP); ip='tcp': directo por TCP (127.0.0.1).
SOCK = A + '/casa/.servicios/panel/nginx.sock' if modo == 'anfitrion' else ''
IP_A = '192.0.2.10'
_ips = [0]


def ip_nueva():
    _ips[0] += 1
    return '198.51.100.%d' % _ips[0]


class UConn(http.client.HTTPConnection):
    def __init__(self, ruta, timeout):
        super().__init__('localhost', timeout=timeout)
        self.ruta = ruta

    def connect(self):
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(self.timeout)
        s.connect(self.ruta)
        self.sock = s


class Nav:
    """un navegador: la galleta, el CSRF y Origin (y, en el anfitrión, su IP)"""
    def __init__(self, extra=None, ip=None):
        self.galleta = ''
        self.csrf = ''
        self.extra = extra or {}
        self.plazo = 120
        self.ip = ip if ip is not None else (IP_A if modo == 'anfitrion' else 'tcp')

    def conecta(self, ip=None):
        """la conexión, el Origin bueno y las cabeceras de nginx"""
        ip = ip or self.ip
        if ip != 'tcp' and SOCK:
            return UConn(SOCK, self.plazo), 'https://%s:%d' % (HOST, PUERTO), {'X-Real-IP': ip}
        return http.client.HTTPConnection(HOST, PUERTO, timeout=self.plazo), ORIGEN, {}

    def pide(self, metodo, ruta, cuerpo=None, cab=None, origen=True, tipo='application/x-www-form-urlencoded', ip=None):
        c, org, hn = self.conecta(ip)
        h = {'Host': '%s:%d' % (HOST, PUERTO), 'User-Agent': 'prueba-panel'}
        h.update(hn)
        if origen:
            h['Origin'] = org
        if self.galleta:
            h['Cookie'] = '__Host-hispa=' + self.galleta
        if self.csrf:
            h['X-Hispa-CSRF'] = self.csrf
        if cuerpo is not None:
            h['Content-Type'] = tipo
        h.update(self.extra)
        h.update(cab or {})
        c.request(metodo, ruta, body=cuerpo, headers=h)
        r = c.getresponse()
        d = r.read()
        sc = r.getheader('Set-Cookie') or ''
        m = re.match(r'__Host-hispa=([0-9a-f]*);', sc)
        if m:
            self.galleta = m.group(1)
        c.close()
        return r.status, dict((k.lower(), v) for k, v in r.getheaders()), d

    def api(self, accion, datos=None, **kw):
        s, h, d = self.pide('POST', '/api/' + accion, urllib.parse.urlencode(datos or {}).encode(), **kw)
        try:
            j = json.loads(d)
        except Exception:
            j = {'estado': '?', 'texto': d[:200].decode('utf-8', 'replace'), 'datos': {}}
        j['_http'] = s
        j['_cab'] = h
        return j


def entra(nav, usuario, clave, secreto=None, codigo=None):
    j = nav.api('entra', {'usuario': usuario, 'clave': clave})
    if j['estado'] != 'bien':
        return j
    if j['datos'].get('paso') != '2fa':
        return j
    # (un código que no se haya usado: si el de ahora ya se usó, el siguiente)
    j2 = nav.api('entra-2fa', {'pend': j['datos']['pend'], 'codigo': codigo or totp(secreto)})
    if j2['estado'] == 'bien':
        nav.csrf = j2['datos']['csrf']
    return j2


def espera_paso_nuevo():
    """a que empiece otro paso de 30 s (el código de ahora ya se ha usado)"""
    t = time.time()
    time.sleep(30 - t % 30 + 0.5)


CLAVE = 'Clave-ñ€9x'

# ---------------------------------------------------------------------------
n = Nav()
s, h, d = n.pide('GET', '/')
csp = h.get('content-security-policy', '')
mira(s == 200 and b'Panel Hispa' in d and "frame-ancestors 'none'" in csp and "script-src 'self'" in csp and h.get('x-frame-options') == 'DENY'
     and h.get('x-content-type-options') == 'nosniff' and h.get('referrer-policy') == 'no-referrer',
     'GET /: la página, con CSP (sin nada de fuera, frame-ancestors none), X-Frame-Options DENY, nosniff y no-referrer', (s, csp))
s, h, d = n.pide('GET', '/panel.js')
mira(s == 200 and h.get('content-type', '').startswith('text/javascript') and b'textContent' in d and b'.innerHTML' not in d and b'eval(' not in d, 'GET /panel.js: propio, sin innerHTML', s)
s, h, d = n.pide('GET', '/../../etc/passwd')
s2, h2, d2 = n.pide('GET', '/%2e%2e/casa')
mira(s == 400 and s2 == 400, 'GET con «..» (también %2e%2e): 400', (s, s2))
j = n.api('estado')
mira(j['_http'] == 401 and j['estado'] == 'entra', 'sin sesión, /api/estado: 401 «entra»', j)
j = n.api('entra', {'usuario': 'anamaria', 'clave': CLAVE}, origen=False)
mira(j['_http'] == 403, 'POST sin Origin ni Sec-Fetch-Site: 403', j)
j = n.api('entra', {'usuario': 'anamaria', 'clave': CLAVE}, cab={'Origin': 'https://malo.example'})
mira(j['_http'] == 403, 'POST desde otro sitio (Origin https://malo.example): 403', j)
j = n.api('entra', {'usuario': 'anamaria', 'clave': 'mala-mala'}, ip=ip_nueva() if SOCK else None)
mira(j['_http'] == 422 and 'no valen' in j['texto'], 'contraseña mala: 422 «no valen»', j)
# (en QEMU, cada fallo cuenta para 10.0.2.2, que con 5 queda vetada: lo justo)
if modo == 'anfitrion':
    j = n.api('entra', {'usuario': 'pepe', 'clave': CLAVE}, ip=ip_nueva())
    mira(j['_http'] == 422 and 'administrador' in j['texto'], 'una cuenta que no es de administrador, con su contraseña buena: no (el mismo mensaje)', j)
    j = n.api('entra', {'usuario': 'nadie-tal', 'clave': CLAVE}, ip=ip_nueva())
    mira(j['_http'] == 422 and 'no valen' in j['texto'], 'una cuenta que no existe: el mismo mensaje', j)
    # [auditoría M1] la marca de nginx ya no existe: ni por TCP ni por el socket
    j = Nav(ip='tcp').api('nginx-secreto')
    j2 = Nav().api('nginx-secreto')
    mira(j['estado'] == 'mal' and 'ninguna acción' in j['texto'] and 'secreto' not in json.dumps(j['datos']) and j2['estado'] == 'mal',
         'POST /api/nginx-secreto sin sesión (por TCP y por el socket de nginx): «no hay ninguna acción» (antes daba la marca de nginx)', (j, j2))

# el alta del 2FA: con un código de la consola (alta_web=codigo, lo de por omisión)
j = n.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
mira(j['estado'] == 'bien' and j['datos'].get('paso') == 'alta-codigo' and not n.galleta,
     'la contraseña buena, sin 2FA dado de alta: pide el código de alta de la consola (y aún no hay galleta)', j)
pend = j['datos'].get('pend', '')
j = n.api('alta-2fa', {'pend': pend, 'codigo': 'aaaaa-bbbbb'})
mira(j['estado'] == 'mal', 'un código de alta inventado: no', j)
if modo == 'anfitrion':
    o = subprocess.run([PANEL, 'alta', 'anamaria'], capture_output=True, text=True, env=os.environ).stdout
else:
    # (en QEMU, el que deja la consola: pruebas_servidor.sh lo pone en la casa)
    o = 'Código de alta del 2FA para «anamaria» (vale 15 minutos, una vez): ' + os.environ.get('PANEL_CODIGO_ALTA', '')
m = re.search(r'\(vale 15 minutos, una vez\): ([a-z0-9]{5}-[a-z0-9]{5})', o)
mira(m is not None, '«PANEL alta anamaria» (en la consola) da un código de alta', o)
codigo_alta = m.group(1) if m else ''
j = n.api('alta-2fa', {'pend': pend, 'codigo': codigo_alta})
sec = j['datos'].get('secreto', '')
mira(j['estado'] == 'bien' and j['datos'].get('paso') == 'alta' and len(sec) == 32 and j['datos'].get('uri', '').startswith('otpauth://totp/') and j.get('qr', '').startswith('<svg')
     and j['datos'].get('pend') == pend,
     'con el código de alta: el secreto (32 letras de base32: 160 bits), la dirección otpauth, el QR en SVG y el mismo «pend» (la página lo toma de aquí)', j)
if modo == 'anfitrion':
    # de un solo uso: otra entrada con el mismo código de alta, no
    nx = Nav(ip=ip_nueva())
    jx = nx.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
    jy = nx.api('alta-2fa', {'pend': jx['datos'].get('pend', ''), 'codigo': codigo_alta})
    al = open(A + '/casa/.hispa/panel/2fa.txt').read()
    mira(jx['datos'].get('paso') == 'alta-codigo' and jy['estado'] == 'mal' and 'ya se ha usado' in jy['texto'] and 'alta:anamaria' not in al,
         'el código de alta, de un solo uso: usado, se borra de 2fa.txt y otra vez no vale', (jy, al))
if j.get('qr') and modo == 'anfitrion' and shutil.which('zbarimg'):
    open(A + '/qr.svg', 'w').write(j['qr'])
    z = subprocess.run(['zbarimg', '-q', '--raw', A + '/qr.svg'], capture_output=True, text=True).stdout.strip()
    mira(z == j['datos']['uri'], 'el QR del panel lo lee zbarimg y dice lo mismo que la dirección otpauth', (z, j['datos'].get('uri')))
j2 = n.api('entra-2fa', {'pend': pend, 'codigo': '000000' if totp(sec) != '000000' else '111111'})
mira(j2['estado'] == 'mal' and not n.galleta, 'el alta con un código malo: no', j2)
codigo_entrada = totp(sec)
j2 = n.api('entra-2fa', {'pend': pend, 'codigo': codigo_entrada})
codigos = j2['datos'].get('codigos', [])
mira(j2['estado'] == 'bien' and len(codigos) == 10 and len(n.galleta) == 64 and j2['_http'] == 200, 'el alta con el código bueno: dentro; 10 códigos de recuperación; la galleta (256 bits)', j2)
sc = j2['_cab'].get('set-cookie', '')
mira('HttpOnly' in sc and 'SameSite=Strict' in sc and 'Path=/' in sc and 'Secure' in sc, 'la galleta: __Host-hispa, Secure, HttpOnly, SameSite=Strict, Path=/', sc)
n.csrf = j2['datos'].get('csrf', '')
j = n.api('sesion')
mira(j['estado'] == 'bien' and j['datos'].get('usuario') == 'anamaria' and j['datos'].get('csrf') == n.csrf, 'sesion: la cuenta y el CSRF', j)

# Inicio
j = n.api('estado')
d = j['datos']
mira(j['estado'] == 'bien' and d.get('mem_total', 0) > 0 and d.get('cpus', 0) >= 1 and d.get('discos') and isinstance(d.get('red'), list) and isinstance(d.get('servicios'), list) and d.get('gestor') == 1,
     'Inicio: memoria %s MB, %s procesadores, %d discos, %d interfaces, %d servicios%s' % (d.get('mem_total', 0) >> 20, d.get('cpus'), len(d.get('discos') or []), len(d.get('red') or []),
                                                                                       len(d.get('servicios') or []), ', CPU por /proc/stat' if 'cpu_total' in d else ''), j)
if modo == 'qemu':
    mira('cpu_total' in d and 'cpu_ocioso' in d, 'Inicio: el uso de la CPU (el núcleo da /proc/stat)', d)
    # lo de por omisión: el puerto del panel (8443), solo por Tailscale, aunque al instalar estuviera abierto a todos
    ab = [x for x in n.api('cortafuegos')['datos'].get('abiertos', []) if x['puerto'] == 8443]
    mira(len(ab) == 1 and ab[0]['desde'] == 'tunel', 'al arrancar, el puerto del panel (8443) queda solo para Tailscale o WireGuard (en la casa estaba «8443/tcp:todos»: arreglado)', ab)
    j = n.api('ajustes', {'desde': 'todos'})
    ab2 = [x for x in n.api('cortafuegos')['datos'].get('abiertos', []) if x['puerto'] == 8443]
    j2 = n.api('ajustes', {'desde': 'tunel'})
    ab3 = [x for x in n.api('cortafuegos')['datos'].get('abiertos', []) if x['puerto'] == 8443]
    mira(j['estado'] == 'bien' and 'INTERNET' in j['texto'] and ab2 and ab2[0]['desde'] == 'todos' and j2['estado'] == 'bien' and ab3 and ab3[0]['desde'] == 'tunel',
         'Seguridad: «abrir a Internet» (8443/tcp:todos) y volver a solo Tailscale', (j, ab2, j2, ab3))
    # (07/12/2026) la red de casa (8443/tcp:local): lo de una máquina virtual con reenvío de puertos
    j = n.api('ajustes', {'desde': 'local'})
    ab4 = [x for x in n.api('cortafuegos')['datos'].get('abiertos', []) if x['puerto'] == 8443]
    dl = n.api('dosf')['datos'].get('desde')
    j2 = n.api('ajustes', {'desde': 'tunel'})
    jm = n.api('ajustes', {'desde': 'casa'})
    mira(j['estado'] == 'bien' and 'red de casa' in j['texto'] and ab4 and ab4[0]['desde'] == 'local' and dl == 'local' and j2['estado'] == 'bien' and jm['estado'] != 'bien',
         'Seguridad: «solo desde la red de casa» (8443/tcp:local) y volver a solo Tailscale; «casa», no vale', (j, ab4, dl, j2, jm))

# Servicios: sin CSRF, no; con él, parar y arrancar
servs = {x['nombre']: x for x in d.get('servicios', [])}
NOMBRE = 'eco' if 'eco' in servs else (list(servs)[0] if servs else 'eco')
c = n.csrf
n.csrf = ''
j = n.api('servicio', {'nombre': NOMBRE, 'que': 'para'})
n.csrf = 'f' * 32
j2 = n.api('servicio', {'nombre': NOMBRE, 'que': 'para'})
n.csrf = c
mira(j['estado'] == 'mal' and 'CSRF' in j['texto'] and j2['estado'] == 'mal' and 'CSRF' in j2['texto'], 'parar un servicio sin el CSRF, o con otro: no', (j, j2))
j = n.api('servicio', {'nombre': NOMBRE, 'que': 'para'})
time.sleep(2)
e1 = {x['nombre']: x for x in n.api('servicios')['datos']['servicios']}.get(NOMBRE, {}).get('estado')
j2 = n.api('servicio', {'nombre': NOMBRE, 'que': 'arranca'})
time.sleep(2.5)
e2 = {x['nombre']: x for x in n.api('servicios')['datos']['servicios']}.get(NOMBRE, {}).get('estado')
mira(j['estado'] == 'bien' and e1 == 'parado' and j2['estado'] == 'bien' and e2 == 'en marcha', 'Servicios: parar «%s» (parado) y arrancarlo (en marcha)' % NOMBRE, (j, e1, j2, e2))
j = n.api('servicio', {'nombre': 'panel-ayudante', 'que': 'para'})
mira(j['estado'] == 'mal' and 'consola' in j['texto'], 'el panel no se para desde el panel', j)
j = n.api('servicio', {'nombre': 'eco; reboot', 'que': 'para'})
mira(j['estado'] == 'mal', 'un nombre de servicio con «; reboot»: no', j)
j = n.api('registro-servicio', {'nombre': NOMBRE, 'lineas': 5})
mira(j['estado'] == 'bien' and len(j['datos'].get('texto', '')) > 0, 'el registro de «%s» por el gestor' % NOMBRE, j)

# Registros
j = n.api('registros')
noms = [x['nombre'] for x in j['datos'].get('registros', [])]
mira(j['estado'] == 'bien' and any(x.startswith('panel') or x.startswith('servicios') or x.startswith(NOMBRE) for x in noms), 'Registros: la lista (%s)' % ' '.join(sorted(noms)[:8]), j)
r = noms[0] if noms else 'servicios.log'
j = n.api('registro', {'nombre': r, 'lineas': 20})
j2 = n.api('registro', {'nombre': '../usuarios', 'lineas': 20})
j3 = n.api('registro', {'nombre': '..%2fusuarios.log'})
mira(j['estado'] == 'bien' and j2['estado'] == 'mal' and j3['estado'] == 'mal', 'leer un registro; «../usuarios», no', (j, j2))

# Cortafuegos
j = n.api('cortafuegos')
mira(j['estado'] == 'bien' and isinstance(j['datos'].get('abiertos'), list) and 'activo' in j['datos'], 'Cortafuegos: encendido=%s, %d abiertos, %d vetadas' % (
    j['datos'].get('activo'), len(j['datos'].get('abiertos') or []), len(j['datos'].get('vetadas') or [])), j)
if modo == 'qemu':
    j = n.api('abre', {'puerto': 7000, 'proto': 'tcp', 'desde': 'local'})
    time.sleep(1)
    ab = [x for x in n.api('cortafuegos')['datos'].get('abiertos', []) if x['puerto'] == 7000]
    j2 = n.api('cierra', {'puerto': 7000, 'proto': 'tcp'})
    time.sleep(1)
    ab2 = [x for x in n.api('cortafuegos')['datos'].get('abiertos', []) if x['puerto'] == 7000]
    mira(j['estado'] == 'bien' and ab and ab[0]['desde'] == 'local' and j2['estado'] == 'bien' and not ab2, 'Cortafuegos: abrir 7000/tcp (desde la red de casa) y cerrarlo (con SEGURIDAD)', (j, ab, j2, ab2))
    j = n.api('cierra', {'puerto': 22, 'proto': 'tcp'})
    mira(j['estado'] == 'mal' and 'SSH' in j['texto'], 'el puerto de SSH no se cierra desde el panel', j)
j = n.api('veta', {'ip': '198.51.100.23', 'segundos': 3600})
j2 = n.api('veta', {'ip': '198.51.100.23:80\nperdona=todos', 'segundos': 3600})
j3 = n.api('veta', {'ip': '127.0.0.1', 'segundos': 3600})
time.sleep(0.5)
vet = [x['ip'] for x in n.api('cortafuegos')['datos'].get('vetadas', [])] if modo == 'qemu' else None
mira(j['estado'] == 'bien' and j2['estado'] == 'mal' and j3['estado'] == 'mal' and (vet is None or '198.51.100.23' in vet),
     'vetar una IP a mano%s; con un salto de línea dentro, no; 127.0.0.1, no' % (' (el núcleo la tiene)' if vet else ''), (j, j2, j3, vet))
j = n.api('perdona', {'ip': '198.51.100.23'})
mira(j['estado'] == 'bien', 'perdonarla', j)

# Webs y Archivos
j = n.api('web-crea', {'dominio': 'ejemplo.es', 'www': 'si', 'php': 'no'})
j2 = n.api('web-crea', {'dominio': 'mala.es;include /etc', 'www': 'si'})
j3 = n.api('web-crea', {'dominio': '_panel', 'www': 'si'})
mira(j['estado'] == 'bien' and j2['estado'] == 'mal' and j3['estado'] == 'mal', 'Webs: crear ejemplo.es; «mala.es;include /etc» y «_panel», no', (j, j2, j3))
j = n.api('web-cambia', {'dominio': 'ejemplo.es', 'redir': 'https://otra.es/a;}', 'php': 'si'})
j2 = n.api('web-cambia', {'dominio': 'ejemplo.es', 'redir': 'https://otra.es/nueva', 'php': 'si'})
mira(j['estado'] == 'mal' and j2['estado'] == 'bien', 'una redirección con «;}», no; una buena, sí', (j, j2))
j = n.api('webs')
w = [x for x in j['datos'].get('webs', []) if x['dominio'] == 'ejemplo.es']
mira(w and w[0]['php'] == 1 and w[0]['www'] == 1 and w[0]['redir'] == 'https://otra.es/nueva' and w[0]['cert'] == 0, 'la lista de webs: ejemplo.es con PHP, www y la redirección, sin certificado', j)
if modo == 'anfitrion':
    # (07/12/2026, lo abierto del P1) su «server», donde solo escribe uid 0
    SC = A + '/casa/.conf/nginx-webs/ejemplo.es.conf'
    sc = open(SC).read()
    mira('server_name ejemplo.es www.ejemplo.es;' in sc and 'return 301 https://otra.es/nueva;' in sc and 'fastcgi_pass 127.0.0.1:9000;' in sc and 'listen 443' not in sc
         and not os.path.exists(A + '/webs/ejemplo.es/sitio.conf'),
         'su «server» (.conf/nginx-webs/ejemplo.es.conf, no dentro de la web): server_name con www, la redirección, PHP por 127.0.0.1:9000 y sin 443 (sin certificado)', sc)
    # lo que ponga una web comprometida en su panel.txt ya no manda
    open(A + '/webs/ejemplo.es/panel.txt', 'w').write('php=no\nwww=no\nhttps=si\nredir=\n')
    j = n.api('webs')
    w = [x for x in j['datos'].get('webs', []) if x['dominio'] == 'ejemplo.es']
    mira(w and w[0]['php'] == 1 and w[0]['www'] == 1 and w[0]['redir'] == 'https://otra.es/nueva',
         'P1: un panel.txt cambiado dentro de la web (php=no, sin redirección) no cambia nada: valen los ajustes del ayudante', j)
    # un «server» cambiado (o uno de más) se rehace antes de recargar nginx
    open(SC, 'a').write('server { listen 8443; }\n')
    open(A + '/casa/.conf/nginx-webs/intruso.es.conf', 'w').write('server { listen 8443; }\n')
    j = n.api('web-cambia', {'dominio': 'ejemplo.es', 'php': 'si'})
    sc2 = open(SC).read()
    mira(j['estado'] == 'bien' and sc2 == sc and not os.path.exists(A + '/casa/.conf/nginx-webs/intruso.es.conf'),
         'P1: un «server» cambiado a mano (con «listen 8443») y otro de más: antes de recargar, se rehace el bueno y el de más, fuera', (j, sc2[-200:]))
j = n.api('archivo-escribe', {'ruta': 'ejemplo.es/publico/hola.txt', 'texto': 'hola, ñandú\n'})
j2 = n.api('archivo-lee', {'ruta': 'ejemplo.es/publico/hola.txt'})
mira(j['estado'] == 'bien' and j2['datos'].get('texto') == 'hola, ñandú\n', 'Archivos: escribir y leer un texto (con ñ)', (j, j2))
malos = ['ejemplo.es/../../.hispa/usuarios', '../usuarios', 'ejemplo.es/publico/../../../x', '_panel/sitio.conf', '_PANEL/sitio.conf', 'ejemplo.es//publico', 'ejemplo.es/./publico']
r = [n.api('archivo-lee', {'ruta': x})['estado'] for x in malos]
mira(all(x == 'mal' for x in r), 'Archivos: rutas con «..», «//», «.» o _panel: ninguna', list(zip(malos, r)))
j = n.api('archivos', {'ruta': '_Panel'})
mira(j['estado'] == 'mal' and 'ruta no vale' in j['texto'], '[auditoría B3] «_Panel» (con mayúsculas: la casa es FAT): reservado igual', j)
datos = bytes(range(256)) * 300 + 'ñ'.encode()
s, h, dd = n.pide('POST', '/api/archivo-sube?' + urllib.parse.urlencode({'ruta': 'ejemplo.es/publico', 'nombre': 'binario.bin'}), datos, tipo='application/octet-stream')
s2, h2, d2 = n.pide('POST', '/api/archivo-baja', urllib.parse.urlencode({'ruta': 'ejemplo.es/publico/binario.bin'}).encode())
mira(s == 200 and s2 == 200 and d2 == datos and 'attachment' in h2.get('content-disposition', ''), 'Archivos: subir %d octetos (binario) y bajarlos iguales' % len(datos), (s, s2, len(d2)))
j = n.api('archivos', {'ruta': 'ejemplo.es/publico'})
mira(j['estado'] == 'bien' and {'hola.txt', 'binario.bin', 'index.html'} <= {x['nombre'] for x in j['datos'].get('archivos', [])}, 'Archivos: la lista de la carpeta', j)
j = n.api('archivo-sube', {'ruta': 'ejemplo.es/publico', 'nombre': '../escapa.txt', 'datos': 'x'})
mira(j['estado'] == 'mal', 'subir con «../» en el nombre: no', j)
j = n.api('archivo-borra', {'ruta': 'ejemplo.es/publico/hola.txt'})
j2 = n.api('archivo-lee', {'ruta': 'ejemplo.es/publico/hola.txt'})
mira(j['estado'] == 'bien' and j2['estado'] == 'mal', 'Archivos: borrar', (j, j2))

# lo delicado pide el 2FA reciente (en las pruebas, 12 s)
if modo == 'anfitrion':
    time.sleep(13)
    j = n.api('tarea-pon', {'cuando': '* * * * *', 'usuario': 'root', 'orden': '/bin/true'})
    mira(j['_http'] == 403 and j['estado'] == '2fa', 'una tarea programada sin el 2FA reciente: 403 «2fa»', j)
    j = n.api('reconfirma', {'codigo': codigo_entrada}, ip=ip_nueva())
    mira(j['estado'] == 'mal', 'confirmar con el código ya usado al entrar: no (no se repite)', j)
    espera_paso_nuevo()
    j = n.api('reconfirma', {'codigo': totp(sec)})
    mira(j['estado'] == 'bien', 'confirmar con el código nuevo: sí', j)
    j = n.api('tarea-pon', {'cuando': '* * * * *', 'usuario': 'root', 'orden': '/usr/bin/touch ' + A + '/cron-hecho'})
    j2 = n.api('tarea-pon', {'cuando': '61 * * * *', 'usuario': 'root', 'orden': '/bin/true'})
    j3 = n.api('tarea-pon', {'cuando': '* * * * *', 'usuario': 'root', 'orden': '/bin/true\n* * * * * root /bin/sh'})
    j4 = n.api('tarea-pon', {'cuando': '* * * * *', 'usuario': 'Mal Usuario', 'orden': '/bin/true'})
    mira(j['estado'] == 'bien' and j2['estado'] == 'mal' and j3['estado'] == 'mal' and j4['estado'] == 'mal',
         'Tareas: una buena; minuto 61, una orden con salto de línea (otra tarea escondida) o un usuario raro: no', (j, j2, j3, j4))
    cr = open(A + '/cron.txt').read()
    mira(cr.count('\n* * * * * root') == 1, 'cron.txt: una sola tarea nueva', cr)

# la terminal (WebSocket): sin el 2FA reciente, no; con él, una orden y su salida
def ws_abre(nav, csrf, origen=None, en_url=False):
    """[auditoría B8] el CSRF, en Sec-WebSocket-Protocol (en_url: como antes, en la dirección)"""
    k = base64.b64encode(os.urandom(16)).decode()
    if nav.ip != 'tcp' and SOCK:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(15)
        s.connect(SOCK)
        org, xr = 'https://%s:%d' % (HOST, PUERTO), 'X-Real-IP: %s\r\n' % nav.ip
    else:
        s = socket.create_connection((HOST, PUERTO), timeout=15)
        org, xr = ORIGEN, ''
    pro = '' if en_url else 'Sec-WebSocket-Protocol: hispa-terminal, csrf-%s\r\n' % csrf
    s.sendall(('GET /api/terminal%s HTTP/1.1\r\nHost: %s:%d\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\n'
               'Sec-WebSocket-Version: 13\r\nOrigin: %s\r\nCookie: __Host-hispa=%s\r\n%s%s\r\n' % ('?csrf=' + csrf if en_url else '', HOST, PUERTO, k, origen or org, nav.galleta, pro, xr)).encode())
    d = b''
    while b'\r\n\r\n' not in d:
        x = s.recv(4096)
        if not x:
            break
        d += x
    acc = base64.b64encode(hashlib.sha1((k + '258EAFA5-E914-47DA-95CA-C5AB0DC11B65').encode()).digest()).decode()
    return s, d.split(b'\r\n')[0].decode('latin-1'), ('Sec-WebSocket-Accept: ' + acc).encode() in d


def ws_manda(s, t):
    b = t.encode()
    mk = os.urandom(4)
    s.sendall(bytes([0x81, 0x80 | len(b)]) + mk + bytes(c ^ mk[i & 3] for i, c in enumerate(b)))


def ws_lee(s, busca, plazo=20):
    s.settimeout(plazo)
    t = b''
    fin = time.time() + plazo
    try:
        while busca.encode() not in t and time.time() < fin:
            c = s.recv(2)
            if len(c) < 2:
                break
            n = c[1] & 127
            if n == 126:
                n = struct.unpack('>H', s.recv(2))[0]
            p = b''
            while len(p) < n:
                p += s.recv(n - len(p))
            t += p
    except Exception:
        pass
    return t.decode('utf-8', 'replace')


if modo == 'anfitrion':
    time.sleep(13)
    s, l1, _ = ws_abre(n, n.csrf)
    s.close()
    s, l2, _ = ws_abre(n, n.csrf, 'https://malo.example')
    s.close()
    mira(' 403 ' in l1 and ' 403 ' in l2, 'la terminal sin el 2FA reciente: 403; desde otro sitio: 403', (l1, l2))
    espera_paso_nuevo()
    j = n.api('reconfirma', {'codigo': totp(sec)})
    su, lu, _ = ws_abre(n, n.csrf, en_url=True)
    su.close()
    s, l, acc = ws_abre(n, n.csrf)
    ws_manda(s, 'echo hola-de-la-terminal-$((40+2))\n')
    t = ws_lee(s, 'hola-de-la-terminal-42')
    s.close()
    mira(j['estado'] == 'bien' and ' 101 ' in l and acc and 'hola-de-la-terminal-42' in t,
         'la terminal: con el 2FA reciente, 101 (WebSocket, Sec-WebSocket-Accept bueno; el CSRF en Sec-WebSocket-Protocol); una orden por el pty y su salida', (l, t[-300:]))
    mira(' 101 ' not in lu and ' 422 ' in lu, '[auditoría B8] el CSRF en la dirección (?csrf=, que queda en los registros): ya no vale', lu)
    # [E0-a, 29/12/2026] «cambiar mi contraseña» (con el 2FA reciente de ahora mismo) y el
    # cerrojo de la base de cuentas. USUARIOS, el de la prueba (pruebas_panel.sh lo compila)
    import fcntl
    ub = A + '/casa/.hispa/usuarios'
    USU = A + '/bin/USUARIOS'
    linea = lambda c: [x for x in open(ub, encoding='utf-8').read().split('\n') if x.startswith(c + ':')]
    a0, p0 = linea('anamaria'), linea('pepe')
    NUEVA = 'Otra-clave-ñ-7'
    # 1. con el cerrojo tomado por otro: espera lo suyo (2 s), dice que no y no escribe
    fc = open(ub + '.cerrojo', 'a')
    fcntl.flock(fc, fcntl.LOCK_EX)
    t0 = time.time()
    j2 = n.api('clave', {'actual': CLAVE, 'nueva': NUEVA, 'otra': NUEVA})
    t1 = time.time() - t0
    a1 = linea('anamaria')
    fcntl.flock(fc, fcntl.LOCK_UN)
    fc.close()
    mira(j2['estado'] == 'mal' and 'ocupada' in j2['texto'] and a1 == a0 and 1.5 < t1 < 8,
         '[E0-a] «cambiar mi contraseña» con el cerrojo de la base tomado por otra orden: el ayudante espera 2 s, dice que está ocupada y no escribe', (j2, t1, a1 == a0))
    # 2. «USUARIOS clave pepe» esperando la contraseña (con la base leída antes); mientras, el
    # panel cambia la de anamaria; al acabar USUARIOS, las dos están cambiadas
    us = subprocess.Popen([USU, 'clave', 'pepe'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    visto = b''
    while b'nueva de pepe' not in visto:
        x = us.stdout.read(1)
        if not x:
            break
        visto += x
    j3 = n.api('clave', {'actual': CLAVE, 'nueva': NUEVA, 'otra': NUEVA})
    a2 = linea('anamaria')
    sal = us.communicate(b'Pepe-nueva-4\nPepe-nueva-4\n', timeout=60)[0]
    a3, p3 = linea('anamaria'), linea('pepe')
    # (como estaban, para lo que sigue: la de anamaria por el panel, con la nueva; la de pepe, a mano)
    j4 = n.api('clave', {'actual': NUEVA, 'nueva': CLAVE, 'otra': CLAVE})
    j5 = Nav(ip=ip_nueva()).api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
    t = open(ub, encoding='utf-8').read()
    if p3 and p0:
        open(ub, 'w', encoding='utf-8').write(t.replace(p3[0], p0[0]))
    mira(j3['estado'] == 'bien' and len(a2) == 1 and a2 != a0 and a3 == a2 and len(p3) == 1 and p3 != p0 and 'cambiada' in sal.decode('utf-8', 'replace')
         and j4['estado'] == 'bien' and j5['estado'] == 'bien' and re.fullmatch(r'anamaria:1000:1:Ana María:\$argon2id\$v=19\$m=65536,t=3,p=1\$[A-Za-z0-9+/]{22}\$[A-Za-z0-9+/]{43}', a3[0]) is not None,
         '[E0-a] «USUARIOS clave pepe» esperando la contraseña y, mientras, «cambiar mi contraseña» en el panel: al acabar, las dos cambiadas (USUARIOS ya no pisa la del panel con la base que leyó antes); y se vuelve a la de antes con la nueva',
         (j3, a2 != a0, a3 == a2, p3 != p0, sal[-200:], j4, j5))
    # [auditoría B1] 5 terminales una tras otra (cada una, cerrada): antes, la 5.ª ya no se abría
    ls = []
    for _ in range(5):
        s, l, _ = ws_abre(n, n.csrf)
        ws_manda(s, 'exit\n')
        ws_lee(s, 'nada', 3)
        s.close()
        ls.append(l)
        time.sleep(0.5)
    mira(all(' 101 ' in x for x in ls), '[auditoría B1] 5 terminales seguidas (cada una cerrada): todas se abren (el sitio de la que acaba queda libre)', ls)
else:
    s, l, acc = ws_abre(n, n.csrf)
    ws_manda(s, 'MSERV yo\n')
    t = ws_lee(s, 'volver a uid 0', 40)
    ws_manda(s, '\x03')
    time.sleep(1)
    s.close()
    mira(' 101 ' in l and acc and re.search(r'yo: uid 1000/1000/1000', t) is not None and 'volver a uid 0: no' in t,
         'la terminal en Hispa-64 (WebSocket + pty): ORDENES como la cuenta que ha entrado («MSERV yo»: uid 1000, no puede volver a uid 0)', (l, t[-400:]))

# más de una sesión; cerrar las demás
n2 = Nav()
if modo == 'anfitrion':
    espera_paso_nuevo()
j = entra(n2, 'anamaria', CLAVE, codigo=codigos[0])
mira(j['estado'] == 'bien' and j['datos'].get('quedan') == 9, 'entrar con un código de recuperación: dentro (quedan 9)', j)
n3 = Nav(ip=ip_nueva() if SOCK else None)
j = entra(n3, 'anamaria', CLAVE, codigo=codigos[0])
mira(j['estado'] == 'mal', 'el mismo código de recuperación otra vez: no', j)
j = n.api('sesiones')
mira(j['estado'] == 'bien' and len(j['datos'].get('sesiones', [])) >= 2 and all('tok' not in json.dumps(x) for x in j['datos']['sesiones']), 'Seguridad: las sesiones abiertas (sin sus galletas)', j)
if modo == 'anfitrion':
    # [auditoría M6] la otra sesión (recién entrada: con el 2FA reciente) abre una terminal
    st, lt, _ = ws_abre(n2, n2.csrf)
    ws_manda(st, 'echo antes-de-cerrar\n')
    t1 = ws_lee(st, 'antes-de-cerrar', 10)
j = n.api('cierra-sesion', {'id': 'todas'})
j2 = n2.api('estado')
mira(j['estado'] == 'bien' and j2['_http'] == 401, 'cerrar las demás sesiones: la otra ya no entra', (j, j2))
if modo == 'anfitrion':
    try:
        ws_manda(st, 'echo sigue-viva\n')
    except Exception:
        pass
    t2 = ws_lee(st, 'sigue-viva', 5)
    st.close()
    mira(' 101 ' in lt and 'antes-de-cerrar' in t1 and 'sigue-viva' not in t2,
         '[auditoría M6] la terminal de una sesión cerrada desde otra (Seguridad → Cerrar): se cierra con ella (antes seguía abierta)', (lt, t1[-200:], t2[-200:]))

# salir
j = n.api('sal')
sc = j['_cab'].get('set-cookie', '')
j2 = n.api('estado')
mira(j['estado'] == 'bien' and 'Max-Age=0' in sc and j2['_http'] == 401, 'salir: la galleta, borrada; luego, 401', (j, sc))

# los vetos: 5 fallos desde la misma IP
if modo == 'anfitrion':
    cfl = lambda: open(A + '/cf.txt').read() if os.path.exists(A + '/cf.txt') else ''
    # [auditoría M2, M3] por TCP (cualquier proceso del equipo): X-Real-IP no se
    # cree; los fallos son de 127.0.0.1, que no se veta en el cortafuegos, pero
    # con 5 hay una espera en el ayudante (antes, intentos sin fin)
    falsa = Nav({'X-Real-IP': '203.0.113.9'}, ip='tcp')
    rs = [falsa.api('entra', {'usuario': 'nadie-local', 'clave': 'mala'}) for _ in range(6)]
    cf = cfl()
    mira('203.0.113.9' not in cf and '127.0.0.1' not in cf and rs[5]['estado'] == 'mal' and 'bloqueada' in rs[5]['texto'] and 'bloqueada' not in rs[3]['texto'],
         'por TCP, X-Real-IP no se cree; 5 fallos desde 127.0.0.1: sin veto en el cortafuegos, pero el 6.º espera («bloqueada»)', (cf, rs[5]))
    # por el socket del nginx del panel (SO_PEERCRED: su uid), la IP que dice nginx
    nx = Nav(ip='203.0.113.9')
    for i in range(5):
        j = nx.api('entra', {'usuario': 'anamaria', 'clave': 'mala-%d' % i})
    cf = cfl()
    j = nx.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
    mira('veta=203.0.113.9:600' in cf and j['estado'] == 'mal' and 'bloqueada' in j['texto'],
         'por el socket del nginx del panel, 5 fallos desde 203.0.113.9: vetada 600 s en el cortafuegos (veta=203.0.113.9:600) y ni con la contraseña buena', (cf, j))
    # IPv6: 3 direcciones vetadas del mismo /64, y se veta el /64 entero
    for x in ('a', 'b', 'c'):
        nv6 = Nav(ip='2001:db8:1:2::' + x)
        for i in range(5):
            nv6.api('entra', {'usuario': 'nadie-seis', 'clave': 'mala'})
    j = Nav(ip='2001:db8:1:2::d').api('entra', {'usuario': 'nadie-seis', 'clave': 'mala'})
    j2 = Nav(ip='2001:db8:1:3::a').api('entra', {'usuario': 'nadie-seis', 'clave': 'mala'})
    cf = cfl()
    mira(all('veta=[2001:db8:1:2::%s]:600' % x in cf for x in 'abc') and cf.count('veta=[2001:db8:1:2::]/64:600') == 1 and 'bloqueada' in j['texto'] and 'bloqueada' not in j2['texto'],
         'IPv6: 3 direcciones distintas del mismo /64 vetadas: «veta=[2001:db8:1:2::]/64:600» (una vez); una 4.ª del /64, bloqueada sin fallar; otro /64, no', (cf[-400:], j, j2))
    # y desde otra IP se entra igual (la cuenta no se bloquea; desde las IP de siempre, ni se frena)
    espera_paso_nuevo()
    nb = Nav()
    j = entra(nb, 'anamaria', CLAVE, secreto=sec)
    mira(j['estado'] == 'bien', 'desde otra IP (la de siempre de la cuenta), se entra igual', j)
    # [auditoría M4] 5 códigos malos al confirmar: la sesión se cierra
    rs = [nb.api('reconfirma', {'codigo': '000000' if totp(sec) != '000000' else '111111'}, ip=ip_nueva()) for _ in range(5)]
    j = nb.api('estado')
    mira(all(x['estado'] == 'mal' for x in rs[:4]) and rs[4]['_http'] == 401 and j['_http'] == 401,
         '[auditoría M4] 5 códigos malos en «reconfirma»: al 5.º la sesión se cierra (401; antes, sin tope)', (rs[4], j))
    # [auditoría B5] una cuenta que deja de ser de administrador: sus sesiones, fuera
    nc = Nav()
    j = entra(nc, 'anamaria', CLAVE, codigo=codigos[1])
    ub = A + '/casa/.hispa/usuarios'
    u0 = open(ub, encoding='utf-8').read()
    open(ub, 'w', encoding='utf-8').write(u0.replace('anamaria:1000:1:', 'anamaria:1000:0:'))
    j2 = nc.api('estado')
    open(ub, 'w', encoding='utf-8').write(u0)
    j3 = nc.api('estado')
    mira(j['estado'] == 'bien' and j2['_http'] == 401 and j3['_http'] == 401,
         '[auditoría B5] la cuenta deja de ser de administrador: su sesión se cierra (y no vuelve aunque lo sea otra vez)', (j, j2, j3))
    # el código de alta caduca (aquí, con la consola en modo prueba, a los 2 s; de verdad, 15 minutos)
    subprocess.run([PANEL, '2fa-quita', 'anamaria'], capture_output=True, env=os.environ)
    e2 = dict(os.environ, HISPA_PANEL_ALTA_S='2')
    o = subprocess.run([PANEL, 'alta', 'anamaria'], capture_output=True, text=True, env=e2).stdout
    m = re.search(r'\): ([a-z0-9]{5}-[a-z0-9]{5})', o)
    time.sleep(3)
    nx = Nav()
    jx = nx.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
    jy = nx.api('alta-2fa', {'pend': jx['datos'].get('pend', ''), 'codigo': m.group(1) if m else ''})
    mira(m and jx['datos'].get('paso') == 'alta-codigo' and jy['estado'] == 'mal' and 'caducado' in jy['texto'], 'el código de alta, pasado su tiempo, no vale', (o, jy))
else:
    # en QEMU: las conexiones llegan de 10.0.2.2 (directo): contraseñas malas
    # hasta llegar a 5 fallos en 10 minutos (con los de antes), y vetada de verdad
    vetada, k, j = False, 0, None
    while not vetada and k < 7:
        k += 1
        try:
            nv = Nav()
            nv.plazo = 10
            j = nv.api('entra', {'usuario': 'anamaria', 'clave': 'mala-%d' % k})
            vetada = j.get('estado') == 'mal' and 'bloqueada' in j.get('texto', '')
        except Exception as e:
            vetada, j = True, repr(e)
    try:
        nv = Nav()
        nv.plazo = 10
        j2 = nv.api('entra', {'usuario': 'anamaria', 'clave': CLAVE})
        cerrada = False
    except Exception as e:
        cerrada, j2 = True, repr(e)
    mira(vetada and cerrada, 'contraseñas malas desde 10.0.2.2 hasta 5 fallos (%d ahora): vetada en el cortafuegos del núcleo (ni con la buena: ya ni contesta)' % k, (j, j2))

print('panel: %d bien, %d mal' % (bien, mal))
sys.exit(1 if mal else 0)
