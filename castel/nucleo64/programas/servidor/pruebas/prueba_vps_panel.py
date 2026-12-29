#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/prueba_vps_panel.py - Hispa-Servidor en un
# VPS con el Panel a la vista de Internet (docs/64/PANEL.md, «El Panel en un
# VPS»): lo que mira pruebas_vps_panel.sh por HTTPS, como lo vería alguien de
# fuera, contra el nginx del panel (el 8443, por el hostfwd de QEMU):
#   prueba_vps_panel.py completo URL SECRETO CLAVE CUENTA
#       la página y sus cabeceras; entrar (contraseña y 2FA; antes, un código
#       malo); la galleta; dentro; otro Origin y sin CSRF, no; los topes de
#       nginx: el cuerpo (413), las cabeceras y el saludo de TLS a medias (se
#       cierra), las conexiones a la vez por IP y las entradas por minuto (429)
#   prueba_vps_panel.py entra URL SECRETO CLAVE CUENTA
#       la página, entrar con la contraseña y el 2FA, y dentro
#   prueba_vps_panel.py topes URL
#       solo los dos topes por IP (429): las conexiones a la vez y las entradas
#       por minuto (tras recargar nginx: sus zonas de memoria compartida siguen)
#   prueba_vps_panel.py veto URL CLAVE CUENTA
#       contraseñas malas hasta que la IP queda vetada en el cortafuegos (el
#       puerto ya no contesta). Lo último: luego esta IP ya no llega.
# Lo de en medio sale como «  bien: ...» o «  MAL:  ...»; la última línea,
# «vps-panel: N bien, M mal».
import base64, hashlib, hmac, http.client, json, re, socket, ssl, struct, sys, time, urllib.parse

MODO = sys.argv[1]
URL = sys.argv[2]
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


def acaba():
    print('vps-panel: %d bien, %d mal' % (bien, mal), flush=True)
    sys.exit(0 if mal == 0 else 1)


def totp(sec, d=0):
    t = time.time()
    if d == 0 and 30 - t % 30 < 4:
        time.sleep(30 - t % 30 + 0.5)
        t = time.time()
    sec = sec.replace(' ', '').upper()
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    h = hmac.new(k, struct.pack('>Q', int(t // 30) + d), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


class Nav:
    def __init__(self):
        self.galleta = ''
        self.csrf = ''
        self.ultima_galleta = ''

    def pide(self, metodo, ruta, cuerpo=None, origen=ORIGEN, csrf=True):
        c = http.client.HTTPSConnection(HOST, PUERTO, timeout=60, context=CTX)
        h = {'Host': '%s:%d' % (HOST, PUERTO), 'User-Agent': 'prueba-vps-panel'}
        if origen:
            h['Origin'] = origen
        if self.galleta:
            h['Cookie'] = '__Host-hispa=' + self.galleta
        if self.csrf and csrf:
            h['X-Hispa-CSRF'] = self.csrf
        if cuerpo is not None:
            h['Content-Type'] = 'application/x-www-form-urlencoded'
        c.request(metodo, ruta, body=cuerpo, headers=h)
        r = c.getresponse()
        d = r.read()
        sc = r.getheader('Set-Cookie') or ''
        if sc:
            self.ultima_galleta = sc
        m = re.match(r'__Host-hispa=([0-9a-f]*);', sc)
        if m:
            self.galleta = m.group(1)
        cab = dict((k.lower(), v) for k, v in r.getheaders())
        v = c.sock.version() if c.sock else '?'
        c.close()
        return r.status, d, v, cab

    def api(self, accion, datos=None, **kw):
        s, d, v, cab = self.pide('POST', '/api/' + accion, urllib.parse.urlencode(datos or {}).encode(), **kw)
        try:
            j = json.loads(d)
        except Exception:
            j = {'estado': '?', 'texto': d[:200].decode('utf-8', 'replace'), 'datos': {}}
        if not isinstance(j.get('datos'), dict):
            j['datos'] = {}
        j['_http'] = s
        return j


def tls_socket(plazo=20):
    s = socket.create_connection((HOST, PUERTO), plazo)
    s = CTX.wrap_socket(s, server_hostname=HOST)
    s.settimeout(plazo)
    return s


def cerrado_en(s, plazo):
    """segundos hasta que el servidor cierra (o contesta algo); None si sigue abierto pasado el plazo"""
    t0 = time.time()
    s.settimeout(plazo)
    try:
        while True:
            d = s.recv(4096)
            if not d:
                return time.time() - t0
            # (una respuesta, p. ej. 408: también vale; sigue hasta que cierre)
    except socket.timeout:
        return None
    except (OSError, ssl.SSLError):
        return time.time() - t0


def entra(n, secreto, clave, cuenta, con_malo):
    s, d, v, cab = n.pide('GET', '/')
    mira(s == 200 and b'Panel Hispa' in d and v == 'TLSv1.3',
         'el Panel desde fuera, por la IP (como en el VPS): HTTPS %s en el %d, la página' % (v, PUERTO), (s, v, d[:100]))
    if con_malo:
        j = n.api('entra', {'usuario': cuenta, 'clave': clave})
        pend = j['datos'].get('pend', '')
        malo = '%06d' % ((int(totp(secreto)) + 500000) % 1000000)
        j2 = n.api('entra-2fa', {'pend': pend, 'codigo': malo})
        mira(j['estado'] == 'bien' and j['datos'].get('paso') == '2fa' and j2['estado'] != 'bien' and not n.galleta,
             'la contraseña buena pide el 2FA; con un código malo, no se entra (sin galleta)', (j, j2))
    j = n.api('entra', {'usuario': cuenta, 'clave': clave})
    pend = j['datos'].get('pend', '')
    j = n.api('entra-2fa', {'pend': pend, 'codigo': totp(secreto)})
    ok = j['estado'] == 'bien' and bool(n.galleta)
    if ok:
        n.csrf = j['datos'].get('csrf', '')
    mira(ok, 'contraseña y código del 2FA (el secreto de la primera entrada): dentro', j)
    j = n.api('estado')
    mira(j['estado'] == 'bien' and j['_http'] == 200, 'dentro: Inicio (/api/estado)', j)
    if con_malo:
        # (28/12/2026, visto en el cx23: 4 GB y el panel decía 6.048 MB) la máquina tiene 4 GB
        # (q35: 2 GB por debajo del hueco de PCI y 2 GB por encima de 4 GB): la memoria total es la
        # RAM de verdad, no la dirección más alta
        mt = j.get('datos', {}).get('mem_total', 0)
        mira(3584 << 20 <= mt <= 4096 << 20 and 0 < j['datos'].get('mem_libre', 0) <= mt,
             'la memoria total que da el panel: %d MB, la RAM de la máquina (4096 MB con -m 4096), sin el hueco de PCI' % (mt >> 20), j.get('datos', {}).get('mem_total'))
        # (29/12/2026, visto en el cx23) «El sistema» es /sistema (las copias A/B), con su tamaño;
        # «/» (la unidad en memoria, 0 bloques) no sale como disco
        ds = j.get('datos', {}).get('discos', [])
        si = [d for d in ds if d.get('nombre') == 'El sistema']
        mira(len(si) == 1 and si[0].get('ruta') == '/sistema' and si[0].get('total', 0) > (256 << 20) and 0 < si[0].get('libre', 0) <= si[0]['total']
             and all(d.get('total', 0) > 0 for d in ds),
             'los discos del panel: «El sistema» es /sistema (%d MB, %d libres), ninguno con total 0' % ((si[0]['total'] >> 20, si[0]['libre'] >> 20) if si else (0, 0)), ds)
    return ok


def topes():
    """los topes por IP de nginx (sus zonas de memoria compartida: limit_conn y limit_req), con 429"""
    # conexiones a la vez desde una IP: 20 (las demás, 429 enseguida)
    socks, codigos = [], []
    for i in range(26):
        try:
            s = tls_socket()
            s.sendall(('POST /api/estado HTTP/1.1\r\nHost: %s:%d\r\nOrigin: %s\r\nContent-Length: 100\r\n\r\n' % (HOST, PUERTO, ORIGEN)).encode())
            socks.append(s)
        except Exception as e:
            codigos.append('error %s' % e)
    time.sleep(1.5)
    n429 = 0
    for s in socks:
        s.settimeout(0.5)
        try:
            d = s.recv(200)
            if d.startswith(b'HTTP/1.1 429'):
                n429 += 1
            elif d:
                codigos.append(d[:15])
        except (socket.timeout, ssl.SSLError, OSError):
            pass
    for s in socks:
        try:
            s.close()
        except OSError:
            pass
    mira(n429 == 6 and not codigos, 'conexiones a la vez desde una IP: de 26 peticiones a medias, 20 esperan y %d reciben 429 enseguida (limit_conn 20)' % n429, (n429, codigos))
    time.sleep(2)
    # entradas por minuto desde una IP: pocas (estas, con el Origin de otro sitio: PANELD las rechaza
    # sin contarlas como fallos, así que no vetan; lo que se mira es el 429 de nginx)
    cods = []
    for i in range(15):
        st, d, v, cab = Nav().pide('POST', '/api/entra', b'usuario=x&clave=y', origen='https://malo.example')
        cods.append(st)
    n429 = cods.count(429)
    mira(n429 >= 6 and 200 not in cods, 'entrar, muchas veces seguidas desde una IP: %d de 15 con 429 de nginx (limit_req, 12 por minuto); las otras, rechazadas por PANELD (otro sitio)' % n429, cods)


if MODO in ('completo', 'entra'):
    SECRETO, CLAVE, CUENTA = sys.argv[3], sys.argv[4], sys.argv[5]
    n = Nav()
    try:
        s, d, v, cab = n.pide('GET', '/')
    except Exception as e:
        mira(False, 'el Panel por HTTPS en %s' % URL, e)
        acaba()
    if MODO == 'completo':
        csp = cab.get('content-security-policy', '')
        mira("frame-ancestors 'none'" in csp and cab.get('x-frame-options') == 'DENY' and cab.get('x-content-type-options') == 'nosniff'
             and 'max-age=' in cab.get('strict-transport-security', '') and cab.get('referrer-policy') == 'no-referrer'
             and re.fullmatch(r'nginx', cab.get('server', 'nginx')),
             'las cabeceras de la página: CSP (frame-ancestors \'none\'), X-Frame-Options DENY, nosniff, HSTS, Referrer-Policy; «Server: %s» sin versión' % cab.get('server', '-'), cab)
    ok = entra(n, SECRETO, CLAVE, CUENTA, MODO == 'completo')
    if MODO == 'entra' or not ok:
        acaba()
    g = n.ultima_galleta
    mira(g.startswith('__Host-hispa=') and '; Secure' in g and '; HttpOnly' in g and 'SameSite=Strict' in g and 'Path=/' in g and 'Domain' not in g,
         'la galleta de la sesión: __Host-hispa, Secure, HttpOnly, SameSite=Strict, Path=/, sin Domain', g)
    # otro sitio (Origin), con la sesión buena: no
    j = n.api('estado', origen='https://malo.example')
    mira(j['estado'] != 'bien' and j['_http'] in (403, 400), 'con la sesión buena, un POST con el Origin de otro sitio: no (HTTP %d)' % j['_http'], j)
    # sin el CSRF, lo que cambia algo: no (y la sesión sigue)
    j = n.api('sal', csrf=False)
    j2 = n.api('estado')
    mira(j['estado'] != 'bien' and j2['estado'] == 'bien', 'salir sin la cabecera X-Hispa-CSRF: no se hace (HTTP %d) y la sesión sigue' % j['_http'], (j, j2))
    # el cuerpo: 64 KB salvo las dos subidas (lo corta nginx, antes de PANELD)
    def cuerpo_grande(ruta, octetos, manda):
        s = tls_socket()
        s.sendall(('POST %s HTTP/1.1\r\nHost: %s:%d\r\nOrigin: %s\r\nContent-Type: application/x-www-form-urlencoded\r\n'
                   'Content-Length: %d\r\nConnection: close\r\n\r\n' % (ruta, HOST, PUERTO, ORIGEN, octetos)).encode())
        if manda:
            try:
                s.sendall(b'x' * octetos)
            except OSError:
                pass
        d = b''
        try:
            while len(d) < 300:
                x = s.recv(4096)
                if not x:
                    break
                d += x
        except (OSError, ssl.SSLError):
            pass
        s.close()
        m = re.match(rb'HTTP/1\.1 (\d+)', d)
        return int(m.group(1)) if m else 0
    c1 = cuerpo_grande('/api/entra', 200000, False)
    c2 = cuerpo_grande('/api/importaXYZ', 200000, False)
    mira(c1 == 413 and c2 == 413,
         'el cuerpo: 200 KB a /api/entra, 413 (nginx, sin leerlo); a /api/importaXYZ, 413', (c1, c2))
    # (PV-5) las dos subidas: antes de leer el cuerpo, nginx pregunta a PANELD
    # (auth_request): sin sesión, 401; con sesión y sin CSRF, 403; y enseguida,
    # sin esperar a los 30 MB que dice la cabecera (no se manda ni uno)
    def solo_cabeceras(ruta, octetos, galleta='', csrf='', cuerpo=b''):
        s = tls_socket()
        t0 = time.time()
        h = ('POST %s HTTP/1.1\r\nHost: %s:%d\r\nOrigin: %s\r\nContent-Type: application/octet-stream\r\n'
             'Content-Length: %d\r\nConnection: close\r\n' % (ruta, HOST, PUERTO, ORIGEN, octetos))
        if galleta:
            h += 'Cookie: __Host-hispa=%s\r\n' % galleta
        if csrf:
            h += 'X-Hispa-CSRF: %s\r\n' % csrf
        s.sendall((h + '\r\n').encode() + cuerpo)
        d = b''
        t1 = None
        s.settimeout(8)
        try:
            while True:
                x = s.recv(4096)
                if not x:
                    break
                if t1 is None:
                    t1 = time.time() - t0
                d += x
                if b'\r\n\r\n' in d:
                    cl = re.search(rb'(?i)\r\ncontent-length: *(\d+)', d)
                    if cl and len(d.split(b'\r\n\r\n', 1)[1]) >= int(cl.group(1)):
                        break
        except (OSError, ssl.SSLError):
            pass
        s.close()
        m = re.match(rb'HTTP/1\.1 (\d+)', d)
        cu = d.split(b'\r\n\r\n', 1)[1] if b'\r\n\r\n' in d else b''
        try:
            j = json.loads(cu)
        except Exception:
            j = {}
        # (el tiempo: hasta la respuesta; nginx luego aún espera unos segundos antes de cerrar)
        return (int(m.group(1)) if m else 0), j, (t1 if t1 is not None else 99)
    a1 = solo_cabeceras('/api/archivo-sube?ruta=x&nombre=y.bin', 30000000)
    a2 = solo_cabeceras('/api/importa', 30000000)
    a3 = solo_cabeceras('/api/archivo-sube?ruta=x&nombre=y.bin', 30000000, galleta=n.galleta)
    mira(a1[0] == 401 and a1[1].get('estado') == 'entra' and a1[2] < 5 and a2[0] == 401 and a2[2] < 5
         and a3[0] == 403 and a3[1].get('estado') == 'mal' and a3[2] < 5,
         'PV-5: una subida (Content-Length: 30 MB, sin mandar el cuerpo) sin sesión: 401 «entra» en %.1f s (archivo-sube) y %.1f s (importa); con la sesión y sin CSRF: 403 en %.1f s: nginx no lee el cuerpo (auth_request a PANELD)' % (a1[2], a2[2], a3[2]), (a1, a2, a3))
    a4 = solo_cabeceras('/api/archivo-sube?ruta=no-hay.example%2Fpublico&nombre=y.bin', 10, galleta=n.galleta, csrf=n.csrf, cuerpo=b'0123456789')
    mira(a4[0] in (200, 422) and a4[1].get('estado') in ('bien', 'mal') and 'CSRF' not in a4[1].get('texto', '') and 'entrar' not in a4[1].get('texto', ''),
         'PV-5: con la sesión y el CSRF, la subida pasa a PANELD (contesta él: HTTP %d, «%s»)' % (a4[0], a4[1].get('texto', '')[:60]), a4)
    # (y la de importar: con sesión y CSRF también pasa; PANELD contesta lo suyo
    # —«2fa» si el código no es reciente, o «mal» con algo que no es una copia—,
    # no el 401/403 de nginx)
    a5 = solo_cabeceras('/api/importa', 10, galleta=n.galleta, csrf=n.csrf, cuerpo=b'0123456789')
    mira(a5[0] in (200, 403, 422) and a5[1].get('estado') in ('bien', 'mal', '2fa') and 'No se puede subir' not in a5[1].get('texto', '')
         and 'entrar' not in a5[1].get('texto', ''),
         'PV-5: /api/importa con la sesión y el CSRF también pasa a PANELD (contesta él: HTTP %d, «%s», «%s»)' % (a5[0], a5[1].get('estado'), a5[1].get('texto', '')[:60]), a5)
    # (28/12/2026, visto en el cx23) por encima de lo que lee PANELD (32 MB + 1 KB), nginx ya no lo pasa:
    # 413 en JSON enseguida, sin leer el cuerpo (antes, 33m: entre los dos topes, PANELD cortaba y nginx daba 502)
    g1 = solo_cabeceras('/api/archivo-sube?ruta=no-hay.example%2Fpublico&nombre=g.bin', (32 << 20) + 1025, galleta=n.galleta, csrf=n.csrf)
    g2 = solo_cabeceras('/api/importa', (32 << 20) + 1025, galleta=n.galleta, csrf=n.csrf)
    mira(all(g[0] == 413 and g[1].get('estado') == 'mal' and 'Demasiado grande' in g[1].get('texto', '') and g[2] < 5 for g in (g1, g2)),
         'el tope de las subidas (con sesión y CSRF): 32 MB + 1025 octetos anunciados, 413 «Demasiado grande» en JSON en %.1f s (archivo-sube) y %.1f s (importa), sin leer el cuerpo' % (g1[2], g2[2]), (g1, g2))
    # (junta PV-5 + K-1) las subidas siguen bajo los topes del server (limit_req de la API, 10 por
    # segundo con ráfaga de 40, y limit_conn 20), y cada una son dos peticiones: la de permiso
    # (auth_request, una subpetición) y la de verdad. nginx cuenta los topes una vez por petición
    # principal: aquí se mide que la interna no cuenta doble y que las subidas normales no se cortan
    import threading
    def sube_bien(r):
        return r[0] in (200, 422) and r[1].get('estado') in ('bien', 'mal') and r[0] != 429
    time.sleep(5)    # (la ráfaga de la API, llena otra vez: a 10 por segundo)
    rs = [solo_cabeceras('/api/archivo-sube?ruta=no-hay.example%%2Fpublico&nombre=y%d.bin' % i, 10, galleta=n.galleta, csrf=n.csrf, cuerpo=b'0123456789') for i in range(20)]
    mira(all(sube_bien(r) for r in rs),
         'subidas: 20 pequeñas seguidas con sesión y CSRF, todas pasan a PANELD (ningún 429 del tope de la API: %s)' % sorted(set(r[0] for r in rs)), [r[:1] for r in rs])
    time.sleep(5)
    rr, cerrojo = [], threading.Lock()
    def hilo(k):
        for i in range(k * 5, k * 5 + 5):
            r = solo_cabeceras('/api/archivo-sube?ruta=no-hay.example%%2Fpublico&nombre=z%d.bin' % i, 10, galleta=n.galleta, csrf=n.csrf, cuerpo=b'0123456789')
            with cerrojo:
                rr.append(r)
    t0 = time.time()
    hs = [threading.Thread(target=hilo, args=(k,)) for k in range(6)]
    for h in hs:
        h.start()
    for h in hs:
        h.join()
    tt = time.time() - t0
    # en t segundos el tope de la API deja pasar 41 + 10·t (la ráfaga de 40, más una, y 10 por
    # segundo): 30 subidas caben contadas una vez; si la interna contara doble (60 peticiones),
    # con t < 1,9 s alguna sería 429. (La 1.ª medida, con 45 en 0,1 s: 4 con 429, justo las
    # 45 − 41 de una cuenta por subida; contando doble habrían sido 49)
    mira(len(rr) == 30 and all(sube_bien(r) for r in rr) and tt < 1.5,
         'subidas: 30 a la vez (6 conexiones) en %.1f s, todas pasan (%d con 429): la interna de auth_request no cuenta en limit_req (contando doble, 60 peticiones, %d no cabrían en la ráfaga)' % (
             tt, len([r for r in rr if r[0] == 429]), max(0, 60 - int(41 + 10 * tt))), (tt, sorted(set(r[0] for r in rr))))
    time.sleep(5)
    # limit_conn 20: 19 peticiones a medias de esta IP y una subida: si la interna contara, serían 21
    socks = []
    for i in range(19):
        x = tls_socket()
        x.sendall(('POST /api/estado HTTP/1.1\r\nHost: %s:%d\r\nOrigin: %s\r\nContent-Length: 100\r\n\r\n' % (HOST, PUERTO, ORIGEN)).encode())
        socks.append(x)
    time.sleep(1)
    r20 = solo_cabeceras('/api/archivo-sube?ruta=no-hay.example%2Fpublico&nombre=c.bin', 10, galleta=n.galleta, csrf=n.csrf, cuerpo=b'0123456789')
    x = tls_socket()
    x.sendall(('POST /api/estado HTTP/1.1\r\nHost: %s:%d\r\nOrigin: %s\r\nContent-Length: 100\r\n\r\n' % (HOST, PUERTO, ORIGEN)).encode())
    socks.append(x)
    time.sleep(1)
    r21 = solo_cabeceras('/api/archivo-sube?ruta=no-hay.example%2Fpublico&nombre=d.bin', 10, galleta=n.galleta, csrf=n.csrf, cuerpo=b'0123456789')
    for x in socks:
        try:
            x.close()
        except OSError:
            pass
    mira(sube_bien(r20) and r21[0] == 429,
         'subidas y limit_conn 20: con 19 peticiones a medias de esta IP, la subida pasa (HTTP %d: la interna de auth_request no cuenta como otra conexión); con 20, la siguiente, 429 (HTTP %d)' % (r20[0], r21[0]), (r20, r21))
    time.sleep(3)
    # cabeceras a medias: nginx cierra (client_header_timeout 10 s)
    s = tls_socket()
    s.sendall(('GET / HTTP/1.1\r\nHost: %s:%d\r\n' % (HOST, PUERTO)).encode())
    t1 = cerrado_en(s, 25)
    s.close()
    # el saludo de TLS sin empezar: se cierra (client_header_timeout 10 s: este nginx no sabe ssl_handshake_timeout)
    s = socket.create_connection((HOST, PUERTO), 20)
    t2 = cerrado_en(s, 25)
    s.close()
    mira(t1 is not None and t1 < 16 and t2 is not None and t2 < 16,
         'lo que se queda a medias se cierra: las cabeceras sin acabar, a los %s s; la conexión sin saludo de TLS, a los %s s (antes, 60 s)' % (
             '%.1f' % t1 if t1 is not None else '?', '%.1f' % t2 if t2 is not None else '?'), (t1, t2))
    topes()
    # y la sesión de antes sigue valiendo (los topes no echan a nadie)
    time.sleep(1)
    j = n.api('estado')
    mira(j['estado'] == 'bien', 'tras los topes, la sesión de antes sigue dentro', j)
    acaba()

if MODO in ('llena', 'sigue'):
    # [K-1] ¿los topes limitan ENTRE procesos de nginx? La cuenta de entradas de esta IP está en la zona
    # de memoria compartida de limit_req. «llena»: entradas (con el Origin de otro sitio: no cuentan como
    # fallos) hasta que nginx contesta 429 tres veces seguidas: la cuenta, llena, la ha escrito el proceso
    # de nginx de ahora. Se recarga nginx (otro proceso, nuevo) y, enseguida, «sigue SEGUNDOS»: 7 entradas
    # seguidas. Si el proceso nuevo ve la cuenta que dejó el otro, casi todas son 429 (se vacía a una cada
    # 5 s); si cada proceso llevara la suya (K-1, callado), el nuevo dejaría pasar las 7 (la ráfaga de 6 y una)
    cods = []
    if MODO == 'llena':
        seguidas = 0
        for i in range(40):
            st = Nav().pide('POST', '/api/entra', b'usuario=x&clave=y', origen='https://malo.example')[0]
            cods.append(st)
            seguidas = seguidas + 1 if st == 429 else 0
            if seguidas == 3:
                break
        mira(seguidas == 3, 'antes de recargar: entradas seguidas hasta llenar la cuenta de esta IP (429 de nginx tres veces seguidas, tras %d)' % (len(cods) - 3), cods)
    else:
        pasados = float(sys.argv[3])
        t0 = time.time()
        for i in range(7):
            cods.append(Nav().pide('POST', '/api/entra', b'usuario=x&clave=y', origen='https://malo.example')[0])
        pasados += time.time() - t0
        pasan = len([c for c in cods if c != 429])
        tope = int(pasados / 5) + 2
        mira(pasan <= tope and pasan < 7 and 200 not in cods,
             'el nginx recargado (otro proceso) sigue la cuenta que llenó el de antes: de 7 entradas seguidas, %d pasan y %d reciben 429 (%.0f s después: se vacía a una cada 5 s; con una cuenta por proceso pasarían las 7)' % (pasan, 7 - pasan, pasados), (cods, pasados))
    acaba()
if MODO == 'topes':
    topes()
    acaba()

if MODO == 'veto':
    CLAVE, CUENTA = sys.argv[3], sys.argv[4]
    vetada = False
    k = 0
    for k in range(1, 9):
        try:
            j = Nav().api('entra', {'usuario': CUENTA, 'clave': CLAVE + '-mala'})
        except Exception:
            vetada = True
            break
        time.sleep(1)
    # (pasado el veto, el puerto ni contesta: ni el saludo de TLS)
    seguro = False
    if vetada:
        try:
            tls_socket(8).close()
        except Exception:
            seguro = True
    mira(vetada and seguro and k <= 7, 'contraseñas malas desde una IP: a la %d.ª conexión la IP ya está vetada (el 8443 ni contesta: el veto, en el cortafuegos del núcleo)' % k, (vetada, seguro, k))
    acaba()

print('uso: prueba_vps_panel.py completo|entra|topes|veto ...')
sys.exit(2)
