#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/aguante/servidor30.py - Hispa-Servidor, fase 4 (docs/64/SERVIDOR.md,
# «El aguante de 30 días»): el aguante de un Hispa-Servidor DE VERDAD (un PC del
# taller), medido desde OTRO equipo (Linux o WSL) por la red, durante días.
#
#   servidor30.py CONFIG SALIDA [--dias D | --horas H] [--rapido]
#   servidor30.py CONFIG SALIDA --informe        (el juicio de lo que haya, sin tocar nada)
#   servidor30.py --ejemplo                      (un CONFIG de ejemplo)
#
# CONFIG («clave=valor»): la IP del servidor, su cuenta de prueba (usuario,
# contraseña y el secreto del 2FA del Panel), la llave SSH y el dominio de
# prueba. SALIDA: la carpeta de lo medido; si ya tiene algo, se SIGUE (tras un
# corte de luz del equipo que mide, se vuelve a lanzar igual).
#
# Lo que hace, sin parar:
#   - HTTP y HTTPS a una web estática (index.html y grande.txt, con su sha256)
#     y a un PHP que escribe y lee en MariaDB (unas filas por minuto: la tabla
#     crece despacio; lo confirmado tiene que seguir ahí, también tras una
#     caída o un reinicio);
#   - de vez en cuando, una ráfaga de 100 a 300 conexiones a la vez;
#   - SSH cada pocos minutos, con ADMIN (la contraseña por su entrada):
#     «SERVICIO lista» (una cuenta sin ADMIN no llega hoy al socket de mirar
#     del gestor) y LUA con un guioncito (aguante30.lua, subido por SFTP) que
#     saca /proc/hispa/estado
#     (lo de la línea ESTADO del núcleo: la memoria, el montón, las tablas y
#     cada proceso con su memoria y sus descriptores), /proc/stat y
#     /proc/net/dev (con su columna «drop»);
#   - SFTP: subir y bajar un archivo al azar, con su sha256;
#   - el Panel: entrar con la contraseña y el TOTP, leer Inicio (la memoria,
#     los discos, los servicios) y las copias, y salir;
#   - una copia programada de la base con el CRON del Panel (copia-pon), y
#     que se haga a su hora;
#   - PHP-FPM que se cae (cae.php lo mata con SIGKILL) y el gestor lo levanta;
#   - la hora del servidor frente a la de este equipo (microtime de PHP).
# Guarda: medidas.jsonl (cada medida), horas/AAAAMMDD-HH.json (cada hora: las
# peticiones con su mediana y su p99, los fallos, las ráfagas, SSH, SFTP, el
# Panel, las copias, las caídas, la hora), dias/AAAAMMDD.json y resumen.txt
# (una línea por día), sucesos.jsonl (los cortes, los reinicios, las caídas)
# y registro.txt. Aguanta cortes: si el servidor no contesta, lo apunta y lo
# sigue intentando; un reinicio del servidor se nota (cambia su hora de
# arranque) y se apunta. Para pararlo: Ctrl+C o el archivo SALIDA/PARAR.
# Al final (o con --informe): «AGUANTE-30 bien|MAL» y el porqué.
#
# Solo python3 (sin nada instalado aparte), ssh, sftp y openssl.
import argparse
import base64
import concurrent.futures as cf
import hashlib
import hmac
import http.client
import json
import os
import random
import re
import signal
import socket
import ssl
import statistics
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse

AQUI = os.path.dirname(os.path.abspath(__file__))

EJEMPLO = """# servidor30.py: lo del Hispa-Servidor que se mide (este archivo lleva una
# contraseña y el secreto del 2FA: que solo lo lea usted, chmod 600)
equipo=192.168.1.50            # la IP del servidor (la de casa o la de Tailscale)
usuario=prueba                 # la cuenta de prueba (administrador)
# su contraseña (para ADMIN y para el Panel), sola en su línea, tal cual:
clave=una-contraseña-larga
# el secreto del 2FA del Panel (el que sale en la primera entrada, en grupos de 4: los espacios dan igual)
totp=ABCD EFGH IJKL MNOP QRST UVWX YZ23 4567
llave=~/.ssh/id_ed25519        # la llave SSH de la cuenta (la pública, en el servidor)
dominio=aguante.prueba         # el dominio de prueba (no hace falta que exista en el DNS)
panel=https://192.168.1.50:8443   # el Panel (con nginx delante); por Tailscale, su IP
# lo de por omisión (no hace falta tocarlo):
# puerto_ssh=22
# puerto_http=80
# puerto_https=443
# casa_remota=/casa/USUARIO    # la casa de la cuenta (lo que SFTP llama «/»)
# filas_por_minuto=4
# certificado=propio           # propio: lo hace el guion para el dominio; sistema: uno de verdad
"""

# ---------------------------------------------------------------- los tiempos
NORMAL = dict(web=2.0, filas_min=4, hora=60, mide=300, sftp=900, panel=1800, caida=6 * 3600, caida_1=3 * 3600,
              rafaga=2 * 3600, rafaga_1=1800, copia_cron='17 */4 * * *', copia_s=4 * 3600, calienta=24 * 3600,
              flush=300)
RAPIDO = dict(web=1.0, filas_min=12, hora=20, mide=60, sftp=180, panel=300, caida=12 * 60, caida_1=6 * 60,
              rafaga=7 * 60, rafaga_1=3 * 60, copia_cron='*/5 * * * *', copia_s=300, calienta=600,
              flush=60)

# los límites de lo que puede crecer: (por día, en una prueba de días; por hora, en una --rapido)
# (los de por hora, los de aguante.py y servidor.py; los de por día, más finos:
# en 30 días, 24 MB al día son 720 MB)
LIMITES = {
    'sin_cache_mb': (24.0, 8.0), 'monton_kb': (2048.0, 512.0), 'hilos': (2.0, 1.0), 'abiertos': (4.0, 2.0),
    'procesos': (1.0, 0.5), 'unix': (1.0, 0.5), 'socks': (2.0, 0.5), 'tubos': (1.0, 0.5), 'pilas': (2.0, 1.0),
    'tablas': (128.0, 64.0), 'zona_kb': (65536.0, 32768.0),
}
LIM_PROC = {'rss_kb': (4096.0, 1024.0), 'fds': (2.0, 1.0)}
PROCS = ('SERVICIO', 'SSHD', 'HORAD', 'NGINX', 'PHP-FPM', 'MARIADBD', 'PANEL')

PARADA = threading.Event()


def ahora():
    return time.time()


def hora_txt(t=None):
    return time.strftime('%d/%m %H:%M:%S', time.localtime(t if t is not None else ahora()))


# ---------------------------------------------------------------- la configuración
def lee_config(ruta):
    c = {}
    with open(ruta, encoding='utf-8') as f:
        for l in f:
            l = l.strip()
            if l.startswith('#') or '=' not in l:
                continue
            k, v = l.split('=', 1)
            k, v = k.strip(), v.strip()
            if k != 'clave':            # (la contraseña, entera: puede llevar «#»)
                v = re.sub(r'\s+#.*$', '', v)
            c[k] = v
    falta = [k for k in ('equipo', 'usuario', 'clave', 'totp', 'llave', 'dominio') if not c.get(k)]
    if falta:
        raise SystemExit(f'{ruta}: falta {", ".join(falta)} (mire --ejemplo)')
    c.setdefault('puerto_ssh', '22')
    c.setdefault('puerto_http', '80')
    c.setdefault('puerto_https', '443')
    c.setdefault('casa_remota', '/casa/' + c['usuario'])
    c.setdefault('filas_por_minuto', '')
    c.setdefault('certificado', 'propio')
    c.setdefault('puertos_rafaga', c['puerto_http'])     # (en QEMU, varios reenvíos al 80: slirp los deja entrar de uno en uno)
    c.setdefault('panel', f'https://{c["equipo"]}:8443')
    c['llave'] = os.path.expanduser(c['llave'])
    c['totp'] = c['totp'].replace(' ', '').upper()
    return c


# ---------------------------------------------------------------- lo guardado
class Salida:
    def __init__(self, d):
        self.d = os.path.abspath(d)
        for s in ('horas', 'dias'):
            os.makedirs(os.path.join(self.d, s), exist_ok=True)
        self.m = threading.Lock()
        self.ruta_estado = os.path.join(self.d, 'estado.json')
        try:
            with open(self.ruta_estado) as f:
                self.estado = json.load(f)
        except (OSError, ValueError):
            self.estado = {}

    def p(self, *a):
        return os.path.join(self.d, *a)

    def guarda_estado(self):
        with self.m:
            t = self.ruta_estado + '.nuevo'
            with open(t, 'w') as f:
                json.dump(self.estado, f, ensure_ascii=False, indent=1)
                f.flush()
                os.fsync(f.fileno())
            os.replace(t, self.ruta_estado)

    def añade(self, nombre, d):
        with self.m:
            with open(self.p(nombre), 'a', encoding='utf-8') as f:
                f.write(json.dumps(d, ensure_ascii=False, separators=(',', ':')) + '\n')
                f.flush()
                os.fsync(f.fileno())

    def di(self, *a):
        l = time.strftime('%d/%m %H:%M:%S') + ' ' + ' '.join(str(x) for x in a)
        print(l, flush=True)
        with self.m:
            with open(self.p('registro.txt'), 'a', encoding='utf-8') as f:
                f.write(l + '\n')

    def suceso(self, tipo, **k):
        d = {'t': round(ahora(), 3), 'tipo': tipo}
        d.update(k)
        self.añade('sucesos.jsonl', d)
        self.di(f'[{tipo}]', ' '.join(f'{a}={b}' for a, b in k.items()))


def lee_jsonl(ruta):
    r = []
    try:
        with open(ruta, encoding='utf-8') as f:
            for l in f:
                try:
                    r.append(json.loads(l))
                except ValueError:
                    pass            # (la última, cortada por un apagón)
    except OSError:
        pass
    return r


# ---------------------------------------------------------------- la hora de cada hora
class Hora:
    """lo de una hora (de este equipo): se guarda en horas/AAAAMMDD-HH[-N].json"""
    def __init__(self, sal, clave):
        self.sal = sal
        self.clave = clave
        self.m = threading.Lock()
        n = 1
        self.ruta = sal.p('horas', clave + '.json')
        while os.path.exists(self.ruta):          # (otro tramo de la misma hora: el guion se volvió a lanzar)
            n += 1
            self.ruta = sal.p('horas', f'{clave}-{n}.json')
        self.d = {'hora': clave, 'desde': round(ahora()), 'lat_ms': {}, 'n': {}, 'fallos': {}, 'esperados': {},
                  'fallos_t': [], 'errores': [], 'rafagas': [], 'sftp_distintos': 0,
                  'copias': [], 'caidas': [], 'hora_ms': [], 'medidas': 0}

    def peticion(self, cat, ms, bien, error='', esperado=False):
        with self.m:
            self.d['n'][cat] = self.d['n'].get(cat, 0) + 1
            if bien:
                self.d['lat_ms'].setdefault(cat, []).append(int(round(ms)))
            elif esperado:
                self.d['esperados'][cat] = self.d['esperados'].get(cat, 0) + 1
            else:
                self.d['fallos'][cat] = self.d['fallos'].get(cat, 0) + 1
                # (con su hora: el juicio aparta los de un corte o un reinicio)
                if len(self.d['fallos_t']) < 5000:
                    self.d['fallos_t'].append([round(ahora(), 1), cat])
                if len(self.d['errores']) < 40:
                    self.d['errores'].append([round(ahora()), cat, str(error)[:200]])

    def pon(self, k, v):
        with self.m:
            if isinstance(self.d[k], list) and not isinstance(v, tuple):
                self.d[k].append(v)

    def suma(self, k, n=1):
        with self.m:
            self.d[k] += n

    def guarda(self, final=False):
        with self.m:
            d = dict(self.d)
            d['hasta'] = round(ahora())
            d['resumen'] = {c: resume_lat(v, d['n'].get(c, 0), d['fallos'].get(c, 0)) for c, v in d['lat_ms'].items()}
            for c in d['n']:
                d['resumen'].setdefault(c, resume_lat([], d['n'][c], d['fallos'].get(c, 0)))
            t = self.ruta + '.nuevo'
            with open(t, 'w') as f:
                json.dump(d, f, ensure_ascii=False, separators=(',', ':'))
            os.replace(t, self.ruta)


def pct(v, p):
    if not v:
        return None
    s = sorted(v)
    return s[min(len(s) - 1, int(round(p / 100 * (len(s) - 1))))]


def resume_lat(v, n, fallos):
    return {'n': n, 'fallos': fallos, 'mediana': pct(v, 50), 'p99': pct(v, 99), 'max': max(v) if v else None}


# ---------------------------------------------------------------- el 2FA (RFC 6238)
def totp(sec, paso):
    k = base64.b32decode(sec + '=' * (-len(sec) % 8))
    h = hmac.new(k, struct.pack('>Q', paso), hashlib.sha1).digest()
    o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)


# ---------------------------------------------------------------- el Panel
class Panel:
    def __init__(self, base, usuario, clave):
        self.u = urllib.parse.urlparse(base)
        self.origen = '%s://%s:%d' % (self.u.scheme, self.u.hostname, self.u.port or (443 if self.u.scheme == 'https' else 80))
        self.usuario, self.clave = usuario, clave
        self.galleta = self.csrf = ''

    def pide(self, metodo, ruta, cuerpo=None, plazo=60):
        if self.u.scheme == 'https':
            c = http.client.HTTPSConnection(self.u.hostname, self.u.port or 443, timeout=plazo, context=ssl._create_unverified_context())
        else:
            c = http.client.HTTPConnection(self.u.hostname, self.u.port or 80, timeout=plazo)
        h = {'Host': self.u.netloc, 'Origin': self.origen, 'User-Agent': 'servidor30'}
        if self.galleta:
            h['Cookie'] = '__Host-hispa=' + self.galleta
        if self.csrf:
            h['X-Hispa-CSRF'] = self.csrf
        if cuerpo is not None:
            h['Content-Type'] = 'application/x-www-form-urlencoded'
        try:
            c.request(metodo, ruta, body=cuerpo, headers=h)
            r = c.getresponse()
            d = r.read()
            m = re.match(r'__Host-hispa=([0-9a-f]*);', r.getheader('Set-Cookie') or '')
            if m:
                self.galleta = m.group(1)
            return r.status, d
        finally:
            c.close()

    def api(self, acc, datos=None, plazo=60):
        s, d = self.pide('POST', '/api/' + acc, urllib.parse.urlencode(datos or {}).encode(), plazo)
        try:
            j = json.loads(d)
        except ValueError:
            j = {'estado': '?', 'texto': d[:200].decode('utf-8', 'replace'), 'datos': {}}
        j.setdefault('datos', {})
        j['_http'] = s
        return j

    def entra(self, codigo):
        j = self.api('entra', {'usuario': self.usuario, 'clave': self.clave})
        if j.get('estado') != 'bien':
            return j
        j = self.api('entra-2fa', {'pend': j['datos'].get('pend', ''), 'codigo': codigo})
        if j.get('estado') == 'bien':
            self.csrf = j['datos'].get('csrf', '')
        return j

    def sal(self):
        try:
            self.api('sal', plazo=20)
        except (OSError, http.client.HTTPException):
            pass


# ---------------------------------------------------------------- lo que se mide por SSH
LUA = r'''-- aguante30.lua: lo sube servidor30.py (el aguante de 30 días) y lo corre con ADMIN LUA
-- Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
local function sale(r)
  local f = io.open(r, 'rb')
  if not f then io.write('== ', r, ' (no hay)\n') return end
  local t = f:read('a') or ''
  f:close()
  io.write('== ', r, '\n', t)
  if t:sub(-1) ~= '\n' then io.write('\n') end
end
io.write('\n')
for _, r in ipairs({'/proc/hispa/estado', '/proc/stat', '/proc/net/dev', '/proc/meminfo', '/proc/loadavg'}) do sale(r) end
io.write('== fin\n')
'''

R_EST = re.compile(r'^ESTADO n=(\d+) (.*)$')
R_ESTP = re.compile(r'^ESTADO-P n=(\d+) pid=(\d+) nombre=(\S*) rss=(\d+)KB hilos=(\d+) fds=(\d+)')


def lee_estado(l):
    """la línea ESTADO de /proc/hispa/estado (la misma forma que la del puerto serie)"""
    m = R_EST.match(l)
    if not m:
        return None
    d = dict(re.findall(r'(\w+)=(\S+)', m.group(2)))
    try:
        r = {'t': int(d['t']), 'real': int(d['real']), 'realms': int(d.get('realms', 0))}
        r['libres_kb'] = int(d['libres'].rstrip('KB'))
        m2 = re.search(r'libres=\d+KB de (\d+)KB', l)
        r['total_kb'] = int(m2.group(1)) if m2 else 0
        b, kb, pg = d['monton'].split('/')
        r['monton_kb'] = int(kb[:-2])
        for k in ('tablas', 'pilas', 'espacios', 'tablas_us', 'hilos', 'abiertos', 'tubos', 'unix', 'socks', 'desdichas', 'cpus'):
            r[k] = int(d.get(k, '0'))
        r['procesos'] = int(d['procesos'].split('/')[1])
        r['cache_b'] = int(d['caché'].split('/')[0]) if 'caché' in d else 0
        z = d.get('zona', '0KB/0').split('/')
        r['zona_kb'] = int(z[0][:-2])
        r['usada_kb'] = r['total_kb'] - r['libres_kb']
        r['sin_cache_mb'] = round((r['usada_kb'] - r['cache_b'] * 4) / 1024, 1)
        return r
    except (KeyError, ValueError, IndexError):
        return None


def lee_medida(texto):
    """lo que saca aguante30.lua: {estado, procs, cpu, red, meminfo, loadavg}"""
    partes, cur = {}, None
    # (ADMIN deja su pregunta sin salto de línea: lo primero de LUA va detrás)
    texto = re.sub(r'(?<=[^\n])== /', '\n== /', texto)
    for l in texto.splitlines():
        if l.startswith('== '):
            cur = l[3:].split(' (')[0].strip()
            partes[cur] = [] if '(no hay)' not in l else None
            continue
        if cur and partes.get(cur) is not None:
            partes[cur].append(l)
    r = {}
    est = partes.get('/proc/hispa/estado')
    if est:
        procs = {}
        for l in est:
            e = lee_estado(l)
            if e:
                r['estado'] = e
                continue
            m = R_ESTP.match(l)
            if m:
                n = m.group(3).upper()
                p = procs.setdefault(n, {'n': 0, 'rss_kb': 0, 'fds': 0, 'hilos': 0, 'pids': []})
                p['n'] += 1
                p['rss_kb'] += int(m.group(4))
                p['hilos'] += int(m.group(5))
                p['fds'] += int(m.group(6))
                p['pids'].append([int(m.group(2)), int(m.group(4)), int(m.group(6))])
        # (de SSHD, aparte el principal, el de menor pid: los hijos son las conexiones, también la nuestra)
        for p in procs.values():
            p['pids'].sort()
            p['primero'] = p['pids'][0]
            del p['pids']
        r['procs'] = procs
    st = partes.get('/proc/stat')
    if st:
        for l in st:
            if l.startswith('cpu '):
                v = [int(x) for x in l.split()[1:]]
                r['cpu'] = [sum(v) - v[3] - (v[4] if len(v) > 4 else 0), sum(v)]
    nd = partes.get('/proc/net/dev')
    if nd:
        red = {}
        for l in nd[2:]:
            if ':' not in l:
                continue
            n, v = l.split(':', 1)
            v = v.split()
            if len(v) >= 9:
                red[n.strip()] = {'rx': int(v[0]), 'rx_paq': int(v[1]), 'rx_err': int(v[2]), 'rx_drop': int(v[3]), 'tx': int(v[8])}
        r['red'] = red
    mi = partes.get('/proc/meminfo')
    if mi:
        r['meminfo'] = {k: int(v.split()[0]) for k, v in (l.split(':', 1) for l in mi if ':' in l) if v.split() and v.split()[0].isdigit()}
    la = partes.get('/proc/loadavg')
    if la:
        try:
            r['carga'] = [float(x) for x in la[0].split()[:3]]
        except (ValueError, IndexError):
            pass
    r['hay'] = {k: v is not None for k, v in partes.items() if k != 'fin'}
    return r


# ---------------------------------------------------------------- el aguante
class Aguante:
    def __init__(self, cfg, sal, rapido, fin):
        self.c, self.sal, self.rapido, self.fin = cfg, sal, rapido, fin
        self.T = dict(RAPIDO if rapido else NORMAL)
        if cfg['filas_por_minuto']:
            self.T['filas_min'] = float(cfg['filas_por_minuto'])
        self.ip = cfg['equipo']
        self.dom = cfg['dominio']
        self.hm = threading.Lock()
        self.hora = None
        self.esperado_hasta = 0.0           # (la caída de PHP-FPM: hasta cuándo los fallos de PHP son esperados)
        self.ssh_veces = []                 # (las conexiones SSH del último minuto: SSHD deja 10)
        self.ssh_m = threading.Lock()
        self.ult_ok = ahora()
        self.en_corte = None
        self.ult_id = sal.estado.get('ult_id', 0)
        self.ctx = None
        self.ult_medida = None
        self.lua_subido = False

    # ---- la hora en curso
    def h(self):
        clave = time.strftime('%Y%m%d-%H')
        with self.hm:
            if self.hora is None or self.hora.clave != clave:
                if self.hora is not None:
                    self.hora.guarda(final=True)
                    vieja = self.hora.clave
                    self.hora = Hora(self.sal, clave)
                    if vieja[:8] != clave[:8]:
                        threading.Thread(target=resumen_dia, args=(self.sal, vieja[:8], self.rapido), daemon=True).start()
                else:
                    self.hora = Hora(self.sal, clave)
            return self.hora

    # ---- SSH (con su tope por minuto)
    def _turno_ssh(self):
        while not PARADA.is_set():
            with self.ssh_m:
                t = ahora()
                self.ssh_veces = [x for x in self.ssh_veces if t - x < 62]
                if len(self.ssh_veces) < 6:
                    self.ssh_veces.append(t)
                    return
            time.sleep(1)

    def opciones_ssh(self, p='-p'):
        return ['-o', 'BatchMode=yes', '-o', 'ConnectTimeout=20', '-o', 'ServerAliveInterval=15', '-o', 'ServerAliveCountMax=4',
                '-o', 'StrictHostKeyChecking=accept-new', '-o', f'UserKnownHostsFile={self.sal.p("known_hosts")}',
                '-o', 'PasswordAuthentication=no', '-o', 'LogLevel=ERROR', '-i', self.c['llave'], p, self.c['puerto_ssh']]

    def ssh(self, orden, entrada=None, plazo=90, cuenta='ssh'):
        self._turno_ssh()
        t0 = ahora()
        try:
            # (lo que dice ADMIN puede no ser UTF-8: los bytes, y lo que no se entienda, «?»)
            r = subprocess.run(['ssh'] + self.opciones_ssh() + [f'{self.c["usuario"]}@{self.ip}', orden],
                               input=entrada.encode() if entrada is not None else None, capture_output=True, timeout=plazo, start_new_session=True)
            c, o, e = r.returncode, r.stdout.decode('utf-8', 'replace'), r.stderr.decode('utf-8', 'replace')
        except subprocess.TimeoutExpired:
            c, o, e = -1, '', 'se pasa el plazo'
        ms = (ahora() - t0) * 1000
        self.h().peticion(cuenta, ms, c == 0, f'{orden[:40]}: {c} {e.strip()[:120]}')
        return c, o, e

    # ---- HTTP y HTTPS
    def contexto(self):
        if self.ctx is None:
            if self.c['certificado'] == 'propio':
                self.ctx = ssl.create_default_context(cafile=self.sal.p('cert.pem'))
            else:
                self.ctx = ssl.create_default_context()
        return self.ctx

    def http(self, ruta, https=False, plazo=30, cuerpo=None):
        if https:
            # (la conexión, a la IP; el SNI y la comprobación del certificado, con el dominio)
            c = http.client.HTTPConnection(self.ip, int(self.c['puerto_https']), timeout=plazo)
            sock = socket.create_connection((self.ip, int(self.c['puerto_https'])), timeout=plazo)
            try:
                c.sock = self.contexto().wrap_socket(sock, server_hostname=self.dom)
            except (OSError, ssl.SSLError):
                sock.close()
                raise
        else:
            c = http.client.HTTPConnection(self.ip, int(self.c['puerto_http']), timeout=plazo)
        try:
            c.request('GET' if cuerpo is None else 'POST', ruta, body=cuerpo, headers={'Host': self.dom, 'User-Agent': 'servidor30', 'Connection': 'close'})
            r = c.getresponse()
            return r.status, r.read()
        finally:
            c.close()

    def una(self, cat, ruta, https, comprueba):
        t0 = ahora()
        try:
            s, d = self.http(ruta, https)
            ms = (ahora() - t0) * 1000
            err = comprueba(s, d)
        except (OSError, http.client.HTTPException, ssl.SSLError, ValueError) as e:
            ms, err, d = (ahora() - t0) * 1000, f'{type(e).__name__}: {e}', b''
        esperado = cat.startswith('php') and ahora() < self.esperado_hasta
        self.h().peticion(cat, ms, not err, err, esperado=esperado)
        if not err:
            self.ult_ok = ahora()
        return err, d

    # ---- la preparación (una vez; si ya está, no hace nada)
    def prepara(self):
        e = self.sal.estado
        c = self.c
        self.sal.di(f'preparando {self.ip} ({self.dom}): la web, PHP, la base, el certificado, la copia programada y aguante30.lua')
        if c['certificado'] == 'propio' and not os.path.exists(self.sal.p('cert.pem')):
            subprocess.run(['openssl', 'req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256', '-nodes', '-days', '3650',
                            '-subj', f'/CN={self.dom}', '-addext', f'subjectAltName=DNS:{self.dom}',
                            '-keyout', self.sal.p('clave.pem'), '-out', self.sal.p('cert.pem')], check=True, capture_output=True)
            os.chmod(self.sal.p('clave.pem'), 0o600)
        e.setdefault('token', os.urandom(16).hex())
        e.setdefault('base', 'aguante30')
        p = self.entra_panel()
        if p is None:
            raise RuntimeError('no se puede entrar al Panel')

        def webs():
            return {w['dominio']: w for w in p.api('webs')['datos'].get('webs', [])}

        def con_nginx(acc, datos):
            # (web-crea y web-cambia reinician nginx: con el Panel detrás de nginx, la
            # respuesta se pierde con la conexión; se entra otra vez y se mira lo hecho)
            nonlocal p
            try:
                j = p.api(acc, datos, plazo=120)
                if j.get('estado') != 'bien':
                    raise RuntimeError(f'{acc}: {j.get("texto")}')
            except (ConnectionError, http.client.HTTPException, socket.timeout) as x:
                self.sal.di(f'{acc}: {type(x).__name__} (nginx se reinicia con la respuesta dentro); se entra otra vez y se mira')
                time.sleep(8)
                p = self.entra_panel()
                if p is None:
                    raise RuntimeError('no se puede entrar al Panel otra vez')
        try:
            if self.dom not in webs():
                con_nginx('web-crea', {'dominio': self.dom, 'php': 'si', 'www': 'no'})
                if self.dom not in webs():
                    raise RuntimeError('web-crea: la web no está')
            if not e.get('clave_base'):
                j = p.api('base-crea', {'nombre': e['base'], 'usuario': e['base']}, plazo=120)
                if j.get('estado') != 'bien':
                    raise RuntimeError(f'base-crea: {j.get("texto")} (si la base ya estaba de otra vez, bórrela en el Panel o use otra SALIDA)')
                e['clave_base'] = j['datos']['clave']
                self.sal.guarda_estado()
            r = random.Random(30)
            pal = 'casa árbol río montaña ciudad camino libro ventana agua fuego tierra pueblo calle plaza mercado escuela ñu'.split()
            indice = '<!doctype html><html lang="es"><head><meta charset="utf-8"><title>Aguante de 30 días</title></head><body><h1>Aguante de 30 días</h1>\n' + \
                '\n'.join('<p>' + ' '.join(r.choice(pal) for _ in range(40)) + '</p>' for _ in range(60)) + '\n</body></html>\n'
            grande = ''.join(' '.join(r.choice(pal) for _ in range(16)) + '\n' for _ in range(2000))
            php = PHP_AGUANTE.replace('@BASE@', e['base']).replace('@CLAVE@', e['clave_base'])
            cae = PHP_CAE.replace('@TOKEN@', e['token'])
            fich = {'publico/index.html': indice, 'publico/grande.txt': grande, 'publico/aguante.php': php, 'publico/cae.php': cae}
            if c['certificado'] == 'propio':
                fich['certificado/fullchain.pem'] = open(self.sal.p('cert.pem')).read()
                fich['certificado/clave.pem'] = open(self.sal.p('clave.pem')).read()
            for ru, t in fich.items():
                # (archivo-sube: la petición puede pasar de 64 KB; con «sobre», si ya estaba, se cambia)
                dr, nom = ru.rsplit('/', 1)
                j = p.api('archivo-sube', {'ruta': f'{self.dom}/{dr}', 'nombre': nom, 'datos': t, 'sobre': 'si'}, plazo=120)
                if j.get('estado') != 'bien':
                    raise RuntimeError(f'archivo-sube {ru}: {j.get("texto")}')
            e['sha_indice'] = hashlib.sha256(indice.encode()).hexdigest()
            e['sha_grande'] = hashlib.sha256(grande.encode()).hexdigest()
            con_nginx('web-cambia', {'dominio': self.dom, 'php': 'si'})
            w = webs().get(self.dom, {})
            if not w.get('php') or (c['certificado'] == 'propio' and not w.get('cert')):
                raise RuntimeError(f'web-cambia: la web queda así: {w}')
            # (los del servidor, 80 y 443: puerto_http y puerto_https son por dónde se llega desde aquí)
            for pu in ('80', '443'):
                j = p.api('abre', {'puerto': pu, 'proto': 'tcp', 'desde': 'todos'})
                if j.get('estado') != 'bien':
                    raise RuntimeError(f'abrir el {pu}: {j.get("texto")}')
            j = p.api('copia-pon', {'nombre': 'aguante30', 'que': 'base:' + e['base'], 'cuando': self.T['copia_cron'], 'guardar': '7'})
            if j.get('estado') != 'bien':
                raise RuntimeError(f'copia-pon: {j.get("texto")}')
            e['copia_cron'] = self.T['copia_cron']
        finally:
            p.sal()
        time.sleep(3)
        err, d = self.una('php', '/aguante.php?q=crea', True, lambda s, d: '' if s == 200 and b'"bien":true' in d else f'{s} {d[:150]!r}')
        if err:
            raise RuntimeError(f'aguante.php no va: {err}')
        e['preparado'] = round(ahora())
        e['preparado_con'] = {'cron': self.T['copia_cron'], 'rapido': self.rapido}
        self.sal.guarda_estado()
        self.sal.di('preparado')

    # ---- el Panel (con su TOTP: un paso, una vez)
    def entra_panel(self):
        e = self.sal.estado
        paso = int(ahora() // 30)
        if paso <= e.get('ult_paso', 0):
            time.sleep(max(0, (e['ult_paso'] + 1) * 30 - ahora()) + 1)
            paso = int(ahora() // 30)
        p = Panel(self.c['panel'], self.c['usuario'], self.c['clave'])
        e['ult_paso'] = paso
        self.sal.guarda_estado()
        j = p.entra(totp(self.c['totp'], paso))
        if j.get('estado') != 'bien':
            self.sal.di(f'el Panel no deja entrar: {j.get("texto", "")[:200]}')
            return None
        return p

    # ---- los hilos
    def hilo_web(self):
        sig_fila = sig_hora = ahora()
        e = self.sal.estado
        while not PARADA.is_set() and ahora() < self.fin:
            t = ahora()
            if t >= sig_fila:
                sig_fila = t + 60.0 / self.T['filas_min']
                err, d = self.una('php_escribe', '/aguante.php?q=escribe', True,
                                  lambda s, d: '' if s == 200 and b'"bien":true' in d else f'{s} {d[:150]!r}')
                if not err:
                    try:
                        self.ult_id = max(self.ult_id, int(json.loads(d)['id']))
                        e['ult_id'] = self.ult_id
                    except (ValueError, KeyError):
                        pass
            elif t >= sig_hora:
                sig_hora = t + self.T['hora']
                self.mira_hora()
            else:
                cat = random.choice(('http', 'https', 'http_grande', 'php'))
                if cat == 'http':
                    self.una('http', '/', False, lambda s, d: '' if s == 200 and hashlib.sha256(d).hexdigest() == e['sha_indice'] else f'{s}, {len(d)} octetos')
                elif cat == 'https':
                    self.una('https', '/', True, lambda s, d: '' if s == 200 and hashlib.sha256(d).hexdigest() == e['sha_indice'] else f'{s}, {len(d)} octetos')
                elif cat == 'http_grande':
                    self.una('https_grande', '/grande.txt', True, lambda s, d: '' if s == 200 and hashlib.sha256(d).hexdigest() == e['sha_grande'] else f'{s}, {len(d)} octetos')
                else:
                    u = self.ult_id

                    def mira(s, d, u=u):
                        if s != 200:
                            return f'{s} {d[:150]!r}'
                        j = json.loads(d)
                        if not j.get('bien'):
                            return f'{d[:150]!r}'
                        if int(j.get('max') or 0) < u:
                            # (una fila confirmada que ya no está: lo peor que puede pasar)
                            self.sal.suceso('fila_perdida', confirmada=u, max=j.get('max'))
                            return f'falta la fila {u} (la última es {j.get("max")})'
                        return ''
                    self.una('php', '/aguante.php?q=lee', True, mira)
            self.vigila_corte()
            PARADA.wait(self.T['web'] * random.uniform(0.6, 1.4))

    def mira_hora(self):
        t0 = ahora()
        try:
            s, d = self.http('/aguante.php?q=hora', True, plazo=10)
            t1 = ahora()
            if s == 200:
                ts = json.loads(d)['t']
                rtt = (t1 - t0) * 1000
                if rtt < 1000:
                    self.h().pon('hora_ms', [round(t1), round((ts - (t0 + t1) / 2) * 1000), round(rtt), round((time.time() - time.monotonic()) * 1000)])
        except (OSError, http.client.HTTPException, ssl.SSLError, ValueError, KeyError):
            pass

    def vigila_corte(self):
        """sin respuesta de nada desde hace 60 s: un corte (hasta que vuelva)"""
        t = ahora()
        if self.en_corte is None and t - self.ult_ok > 60:
            self.en_corte = self.ult_ok
            self.sal.suceso('corte', desde=hora_txt(self.ult_ok), desde_t=round(self.ult_ok))
        elif self.en_corte is not None and t - self.ult_ok < 5:
            self.sal.suceso('vuelve', desde=hora_txt(self.en_corte), segundos=round(self.ult_ok - self.en_corte), desde_t=round(self.en_corte))
            self.en_corte = None

    def hilo_rafagas(self):
        sig = ahora() + self.T['rafaga_1']
        while not PARADA.is_set() and ahora() < self.fin:
            if ahora() >= sig:
                sig = ahora() + self.T['rafaga'] * random.uniform(0.8, 1.2)
                if self.en_corte is None:
                    self.rafaga(random.randint(100, 300))
            PARADA.wait(5)

    def rafaga(self, n):
        bar = threading.Barrier(n, timeout=60)
        e = self.sal.estado

        pus = [int(x) for x in self.c['puertos_rafaga'].split(',') if x.strip()]

        def una(i):
            try:
                s = socket.create_connection((self.ip, pus[i % len(pus)]), timeout=30)
            except OSError as x:
                try:
                    bar.abort()
                except threading.BrokenBarrierError:
                    pass
                return None, f'conectar: {x}'
            try:
                try:
                    bar.wait()
                except threading.BrokenBarrierError:
                    pass
                t0 = ahora()
                s.settimeout(30)
                s.sendall(f'GET / HTTP/1.1\r\nHost: {self.dom}\r\nConnection: close\r\nUser-Agent: servidor30\r\n\r\n'.encode())
                d = b''
                while True:
                    x = s.recv(65536)
                    if not x:
                        break
                    d += x
                ms = (ahora() - t0) * 1000
                cab, _, cuerpo = d.partition(b'\r\n\r\n')
                if not cab.startswith(b'HTTP/1.1 200') or hashlib.sha256(cuerpo).hexdigest() != e['sha_indice']:
                    return ms, f'{cab[:40]!r}, {len(cuerpo)} octetos'
                return ms, ''
            except OSError as x:
                return None, f'{type(x).__name__}: {x}'
            finally:
                s.close()
        t0 = ahora()
        with cf.ThreadPoolExecutor(max_workers=n) as ex:
            rs = list(ex.map(una, range(n)))
        lat = [ms for ms, err in rs if not err and ms is not None]
        mal = [err for _, err in rs if err]
        d = {'t': round(t0), 'n': n, 'bien': len(lat), 'mal': len(mal), 'mediana': pct(lat, 50), 'p99': pct(lat, 99),
             'max': round(max(lat)) if lat else None, 'segundos': round(ahora() - t0, 2), 'errores': sorted(set(mal))[:5]}
        self.h().pon('rafagas', d)
        self.sal.di(f'ráfaga de {n}: {len(lat)} bien, {len(mal)} mal, mediana {d["mediana"] and round(d["mediana"])} ms, p99 {d["p99"] and round(d["p99"])} ms, {d["segundos"]} s')
        if lat:
            self.ult_ok = ahora()

    # ---- la medida por SSH
    def mide(self):
        h = self.h()
        # (con ADMIN: una cuenta, sin ser uid 0, no llega hoy al socket de mirar del gestor)
        c, o, _ = self.servicios_lista()
        servicios = {}
        if c == 0:
            for l in o.splitlines():
                p = l.split('\t')
                if len(p) >= 4:
                    servicios[p[0]] = {'estado': p[1], 'en_marcha_s': int(p[2]) if p[2].lstrip('-').isdigit() else -1, 'arranque': p[3]}
            mal = {k: v['estado'] for k, v in servicios.items() if v['estado'].upper() == 'FALLIDO'}
            if mal:
                self.sal.suceso('fallido', servicios=mal)
        if not self.lua_subido:
            self.lua_subido = self.sube_lua()
        c2, o2, e2 = self.ssh(f'ADMIN LUA {self.c["casa_remota"]}/aguante30.lua', entrada=self.c['clave'] + '\n', plazo=120, cuenta='admin')
        m = lee_medida(o2) if c2 == 0 else {}
        if c2 == 0 and 'estado' not in m:
            if not m.get('hay', {}).get('/proc/hispa/estado'):
                self.sal.di('sin /proc/hispa/estado (un núcleo sin la fase 4): solo /proc/stat y /proc/net/dev')
            if not m:
                self.lua_subido = False         # (otra vez la próxima: ¿se ha borrado?)
        if not servicios and not m:
            return
        r = {'t': round(ahora(), 1), 'servicios': servicios}
        r.update({k: v for k, v in m.items() if k != 'hay'})
        e = m.get('estado')
        if e:
            arranque = e['real'] - e['t']
            prev = self.sal.estado.get('arranque')
            if prev is not None and abs(arranque - prev) > 60:
                self.sal.suceso('reinicio', antes=hora_txt(prev), ahora=hora_txt(arranque), arranque_t=arranque,
                                lleva_s=e['t'])
                r['reinicio'] = True
            self.sal.estado['arranque'] = arranque
            self.sal.guarda_estado()
        self.sal.añade('medidas.jsonl', r)
        h.suma('medidas')
        self.ult_medida = r
        if e:
            self.ult_ok = ahora()

    def servicios_lista(self):
        return self.ssh('ADMIN SERVICIO lista', entrada=self.c['clave'] + '\n', plazo=90)

    def sube_lua(self):
        f = self.sal.p('aguante30.lua')
        with open(f, 'w') as x:
            x.write(LUA)
        return self.sftp_lote(f'put {f} aguante30.lua\n')[0] == 0

    def sftp_lote(self, lote, plazo=180):
        self._turno_ssh()
        with tempfile.NamedTemporaryFile('w', suffix='.txt', delete=False, dir=self.sal.d) as b:
            b.write(lote)
        try:
            r = subprocess.run(['sftp'] + self.opciones_ssh('-P') + ['-b', b.name, f'{self.c["usuario"]}@{self.ip}'],
                               capture_output=True, text=True, errors='replace', timeout=plazo, start_new_session=True)
            return r.returncode, r.stdout + r.stderr
        except subprocess.TimeoutExpired:
            return -1, 'se pasa el plazo'
        finally:
            os.unlink(b.name)

    def sftp(self):
        d = os.urandom(random.randint(64, 512) * 1024)
        sha = hashlib.sha256(d).hexdigest()
        ida, vuelta = self.sal.p('sftp-ida.bin'), self.sal.p('sftp-vuelta.bin')
        with open(ida, 'wb') as f:
            f.write(d)
        if os.path.exists(vuelta):
            os.unlink(vuelta)
        t0 = ahora()
        c, o = self.sftp_lote(f'put {ida} aguante30-sftp.bin\nget aguante30-sftp.bin {vuelta}\nrm aguante30-sftp.bin\n')
        ms = (ahora() - t0) * 1000
        h = self.h()
        bien = False
        if c == 0:
            try:
                with open(vuelta, 'rb') as f:
                    bien = hashlib.sha256(f.read()).hexdigest() == sha
            except OSError:
                pass
            if not bien:
                h.suma('sftp_distintos')            # (llega, pero no igual: grave)
                self.sal.suceso('sftp_distinto', octetos=len(d))
        h.peticion('sftp', ms, bien, o.strip()[-150:])

    # ---- el Panel: Inicio y las copias
    def panel(self):
        h = self.h()
        t0 = ahora()
        try:
            p = self.entra_panel()
            if p is None:
                raise RuntimeError('no entra')
            try:
                j = p.api('estado')
                j2 = p.api('copias')
            finally:
                p.sal()
            if j.get('estado') != 'bien':
                raise RuntimeError('Inicio: ' + str(j.get('texto'))[:100])
            d = j['datos']
            ms = (ahora() - t0) * 1000
            h.peticion('panel', ms, True)
            r = {'t': round(ahora()), 'srv_hora': d.get('hora'), 'mem_total': d.get('mem_total'), 'mem_libre': d.get('mem_libre'),
                 'encendido': d.get('encendido'), 'procesos': d.get('procesos'), 'discos': d.get('discos'), 'fallidos': d.get('fallidos')}
            hechas = [x for x in j2['datos'].get('hechas', []) if x.get('nombre', '').startswith('aguante30-')]
            r['copias'] = sorted([x['nombre'], x['octetos'], x['cambiado']] for x in hechas)
            self.sal.añade('panel.jsonl', r)
            vistas = self.sal.estado.setdefault('copias_vistas', {})
            nuevas = 0
            for n, o, c in r['copias']:
                if n not in vistas:
                    vistas[n] = [o, c]
                    nuevas += 1
            self.sal.guarda_estado()
            h.pon('copias', {'t': r['t'], 'hechas': len(hechas), 'nuevas': nuevas,
                             'ultima': max((c for _, _, c in r['copias']), default=None), 'srv_hora': d.get('hora')})
            self.ult_ok = ahora()
        except (OSError, http.client.HTTPException, ssl.SSLError, RuntimeError, ValueError, KeyError) as e:
            h.peticion('panel', (ahora() - t0) * 1000, False, f'{type(e).__name__}: {e}')

    # ---- PHP-FPM se cae
    def caida(self):
        antes = (self.ult_medida or {}).get('servicios', {}).get('php-fpm', {})
        self.esperado_hasta = ahora() + 120
        t0 = ahora()
        try:
            self.http(f'/cae.php?t={self.sal.estado["token"]}', True, plazo=10)
        except (OSError, http.client.HTTPException, ssl.SSLError):
            pass
        vuelta = None
        while ahora() - t0 < 120 and not PARADA.is_set():
            time.sleep(0.5)
            try:
                s, d = self.http('/aguante.php?q=lee', True, plazo=5)
                if s == 200 and b'"bien":true' in d:
                    vuelta = ahora() - t0
                    break
            except (OSError, http.client.HTTPException, ssl.SSLError):
                pass
        self.esperado_hasta = ahora() + 3
        c, o, _ = self.servicios_lista()
        ahora_ = {}
        for l in o.splitlines():
            p = l.split('\t')
            if p[0] == 'php-fpm' and len(p) >= 3:
                ahora_ = {'estado': p[1], 'en_marcha_s': int(p[2]) if p[2].lstrip('-').isdigit() else -1}
        cayo = bool(ahora_) and 0 <= ahora_.get('en_marcha_s', -1) < (ahora() - t0) + 5
        d = {'t': round(t0), 'vuelve_s': round(vuelta, 1) if vuelta is not None else None, 'estado': ahora_.get('estado'),
             'se_cayo': cayo, 'antes_s': antes.get('en_marcha_s')}
        self.h().pon('caidas', d)
        self.sal.suceso('caida_php', **d)

    # ---- el bucle
    def corre(self):
        e = self.sal.estado
        e.setdefault('inicio', round(ahora()))
        e.setdefault('rapido', self.rapido)
        e['fin_previsto'] = round(self.fin)
        self.sal.guarda_estado()
        while not e.get('preparado') and not PARADA.is_set():
            try:
                self.prepara()
            except (OSError, http.client.HTTPException, ssl.SSLError, RuntimeError, subprocess.CalledProcessError, ValueError, KeyError) as x:
                # (no antes: 5 entradas malas al Panel en 10 minutos vetan la IP de este equipo)
                es = 90 if self.rapido else 300
                self.sal.di(f'no se puede preparar todavía: {type(x).__name__}: {x}; otra vez en {es // 60} minutos')
                PARADA.wait(es)
        if PARADA.is_set():
            return
        self.sal.di(f'en marcha hasta {hora_txt(self.fin)} ({"rápido" if self.rapido else "normal"}); para pararlo: Ctrl+C o el archivo {self.sal.p("PARAR")}')
        hilos = [threading.Thread(target=self.hilo_web, daemon=True), threading.Thread(target=self.hilo_rafagas, daemon=True)]
        for x in hilos:
            x.start()
        t = ahora()
        sig = {'mide': t, 'sftp': t + 30, 'panel': t + 60, 'caida': t + self.T['caida_1'], 'guarda': t + self.T['flush']}
        while not PARADA.is_set() and ahora() < self.fin:
            if os.path.exists(self.sal.p('PARAR')):
                self.sal.di('PARAR: se para')
                os.unlink(self.sal.p('PARAR'))
                break
            t = ahora()
            hecho = False
            for k in ('mide', 'sftp', 'panel', 'caida'):
                if t >= sig[k]:
                    sig[k] = t + self.T[k] * (random.uniform(0.9, 1.1) if k != 'mide' else 1)
                    if k != 'mide' and self.en_corte is not None:
                        continue
                    try:
                        getattr(self, k)()
                    except Exception as x:          # (nada de lo de una vuelta para el guion)
                        self.sal.di(f'{k}: {type(x).__name__}: {x}')
                    hecho = True
                    break
            if t >= sig['guarda']:
                sig['guarda'] = t + self.T['flush']
                self.h().guarda()
                self.sal.guarda_estado()
            if not hecho:
                PARADA.wait(2)
        PARADA.set()
        for x in hilos:
            x.join(timeout=120)
        self.h().guarda(final=True)
        self.sal.guarda_estado()
        resumen_dia(self.sal, time.strftime('%Y%m%d'), self.rapido)


PHP_AGUANTE = r'''<?php
// aguante.php: lo pone servidor30.py (el aguante de 30 días de Hispa-Servidor).
// Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
header('Content-Type: application/json; charset=utf-8');
header('Cache-Control: no-store');
$q = $_GET['q'] ?? 'lee';
if ($q === 'hora') { echo json_encode(['t' => microtime(true)]); exit; }
mysqli_report(MYSQLI_REPORT_ERROR | MYSQLI_REPORT_STRICT);
try {
  $db = new mysqli('127.0.0.1', '@BASE@', '@CLAVE@', '@BASE@', 3306);
  $db->set_charset('utf8mb4');
  if ($q === 'crea') {
    $db->query("CREATE TABLE IF NOT EXISTS filas (id BIGINT AUTO_INCREMENT PRIMARY KEY, cuando DATETIME(3) NOT NULL, texto VARCHAR(200) NOT NULL, relleno VARBINARY(600) NOT NULL) ENGINE=InnoDB");
    echo json_encode(['bien' => true]);
  } elseif ($q === 'escribe') {
    $t = 'fila año ñandú ' . bin2hex(random_bytes(8));
    $r = random_bytes(500);
    $st = $db->prepare("INSERT INTO filas (cuando, texto, relleno) VALUES (NOW(3), ?, ?)");
    $st->bind_param('ss', $t, $r);
    $st->execute();
    echo json_encode(['bien' => true, 'id' => $db->insert_id]);
  } else {
    $m = $db->query("SELECT MAX(id) AS m FROM filas")->fetch_assoc();
    $u = $db->query("SELECT id, texto FROM filas ORDER BY id DESC LIMIT 5")->fetch_all(MYSQLI_ASSOC);
    echo json_encode(['bien' => true, 'max' => (int)$m['m'], 'ultimas' => $u]);
  }
} catch (Throwable $e) {
  http_response_code(500);
  echo json_encode(['bien' => false, 'error' => $e->getMessage()]);
}
'''

PHP_CAE = r'''<?php
// cae.php: lo pone servidor30.py: mata a PHP-FPM (su proceso principal) para ver que el gestor lo levanta.
// Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
if (!hash_equals('@TOKEN@', (string)($_GET['t'] ?? ''))) { http_response_code(404); exit; }
echo "se cae\n";
if (function_exists('fastcgi_finish_request')) fastcgi_finish_request();
posix_kill(posix_getppid(), 9);
'''


# ---------------------------------------------------------------- los resúmenes
WEB = ('http', 'https', 'https_grande', 'php', 'php_escribe')         # (se admite el 0,1 % de fallos)
OTROS = {'ssh': 'SSH', 'admin': 'la medida (ADMIN LUA)', 'sftp': 'SFTP', 'panel': 'el Panel (contraseña y TOTP)'}   # (el 1 %)
def horas_de(sal, prefijo=''):
    r = []
    for n in sorted(os.listdir(sal.p('horas'))):
        if n.endswith('.json') and n.startswith(prefijo):
            try:
                with open(sal.p('horas', n)) as f:
                    r.append(json.load(f))
            except (OSError, ValueError):
                pass
    return r


def junta(hs):
    """lo de varias horas, junto"""
    j = {'lat': {}, 'n': {}, 'fallos': {}, 'esperados': {}, 'rafagas': [], 'sftp_distintos': 0,
         'copias': [], 'caidas': [], 'hora_ms': [], 'medidas': 0, 'errores': [], 'fallos_t': []}
    for h in hs:
        for c, v in h.get('lat_ms', {}).items():
            j['lat'].setdefault(c, []).extend(v)
        for k in ('n', 'fallos', 'esperados'):
            for c, v in h.get(k, {}).items():
                j[k][c] = j[k].get(c, 0) + v
        for k in ('rafagas', 'copias', 'caidas', 'hora_ms', 'errores', 'fallos_t'):
            j[k].extend(h.get(k, []))
        j['medidas'] += h.get('medidas', 0)
        j['sftp_distintos'] += h.get('sftp_distintos', 0)
    return j


def coma(x, d=2):
    return f'{x:.{d}f}'.replace('.', ',')


def miles(n):
    return f'{n:,}'.replace(',', '.')


def resumen_dia(sal, dia, rapido):
    hs = horas_de(sal, dia)
    if not hs:
        return
    j = junta(hs)
    d = {'dia': dia, 'horas': len(hs), 'categorias': {c: resume_lat(j['lat'].get(c, []), j['n'][c], j['fallos'].get(c, 0)) for c in j['n']},
         'esperados': j['esperados'], 'rafagas': {'n': len(j['rafagas']), 'conexiones': sum(r['n'] for r in j['rafagas']),
                                                  'mal': sum(r['mal'] for r in j['rafagas'])},
         'sftp_distintos': j['sftp_distintos'], 'caidas': j['caidas'],
         'copias_nuevas': sum(c['nuevas'] for c in j['copias']), 'medidas': j['medidas']}
    if j['hora_ms']:
        ds = [x[1] for x in j['hora_ms']]
        d['hora_ms'] = [min(ds), max(ds)]
    ms = [m for m in lee_jsonl(sal.p('medidas.jsonl')) if time.strftime('%Y%m%d', time.localtime(m['t'])) == dia and 'estado' in m]
    if ms:
        d['sin_cache_mb'] = [round(ms[0]['estado']['sin_cache_mb']), round(ms[-1]['estado']['sin_cache_mb'])]
        d['monton_kb'] = [ms[0]['estado']['monton_kb'], ms[-1]['estado']['monton_kb']]
    sus = [s for s in lee_jsonl(sal.p('sucesos.jsonl')) if time.strftime('%Y%m%d', time.localtime(s['t'])) == dia]
    d['reinicios'] = sum(1 for s in sus if s['tipo'] == 'reinicio')
    d['cortes'] = sum(1 for s in sus if s['tipo'] == 'corte')
    with open(sal.p('dias', dia + '.json'), 'w') as f:
        json.dump(d, f, ensure_ascii=False, indent=1)
    tot = sum(v for c, v in j['n'].items() if c in WEB)
    fal = sum(v for c, v in j['fallos'].items() if c in WEB)

    def bn(c):
        return f'{j["n"].get(c, 0) - j["fallos"].get(c, 0)}/{j["n"].get(c, 0)}'
    est = d['categorias'].get('http', {})
    php = d['categorias'].get('php', {})
    lin = (f'{dia[6:8]}/{dia[4:6]}: {miles(tot)} peticiones, {fal} fallos; estática mediana {est.get("mediana")} ms, p99 {est.get("p99")} ms; '
           f'PHP+MariaDB mediana {php.get("mediana")} ms, p99 {php.get("p99")} ms; ráfagas {d["rafagas"]["n"]} ({miles(d["rafagas"]["conexiones"])} conexiones, '
           f'{d["rafagas"]["mal"]} mal); SSH {bn("ssh")}; medida {bn("admin")}; SFTP {bn("sftp")}; '
           f'Panel {bn("panel")}; copias nuevas {d["copias_nuevas"]}; caídas de PHP {len(j["caidas"])} '
           f'(vuelve en {", ".join(str(c.get("vuelve_s")) for c in j["caidas"][:6])} s); hora {d.get("hora_ms")} ms; '
           f'memoria sin caché {d.get("sin_cache_mb")} MB; reinicios {d["reinicios"]}; cortes {d["cortes"]}')
    lineas = []
    try:
        with open(sal.p('resumen.txt'), encoding='utf-8') as f:
            lineas = [l for l in f.read().splitlines() if not l.startswith(lin[:6])]
    except OSError:
        pass
    lineas.append(lin)
    with open(sal.p('resumen.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(lineas) + '\n')


# ---------------------------------------------------------------- el juicio
def pendiente(xs, ys):
    n = len(xs)
    if n < 2:
        return 0.0
    mx, my = sum(xs) / n, sum(ys) / n
    sxx = sum((x - mx) ** 2 for x in xs)
    return sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sxx if sxx else 0.0


def crece(ts, ys, lim, por, k):
    """¿crece sin parar? la recta (por día o por hora) por encima de su límite,
    el final por encima del principio y la media del último tercio por encima
    de la del primero (no un salto que se queda)"""
    if len(ys) < 6:
        return None
    xs = [(t - ts[0]) / por for t in ts]
    p = pendiente(xs, ys)
    t3 = max(1, len(ys) // 3)
    sube = sum(ys[-t3:]) / t3 - sum(ys[:t3]) / t3
    return {'por': round(p, 2), 'de': ys[0], 'a': ys[-1], 'malo': p > lim and ys[-1] > ys[0] and sube > lim * (xs[-1] - xs[0]) / 3}


def explicados(sal):
    """SALIDA/explicados.txt: «AAAA-MM-DD HH:MM lo que pasó» (un corte de luz, un reinicio a mano...)"""
    r = []
    try:
        with open(sal.p('explicados.txt'), encoding='utf-8') as f:
            for l in f:
                m = re.match(r'\s*(\d{4}-\d\d-\d\d \d\d:\d\d)\s*(.*)', l)
                if m:
                    r.append((time.mktime(time.strptime(m.group(1), '%Y-%m-%d %H:%M')), m.group(2)))
    except OSError:
        pass
    return r


def juicio(sal, rapido=None, objetivo_s=None):
    e = sal.estado
    if rapido is None:
        rapido = e.get('rapido', False)
    T = RAPIDO if rapido else NORMAL
    hs = horas_de(sal)
    j = junta(hs)
    meds = lee_jsonl(sal.p('medidas.jsonl'))
    sus = lee_jsonl(sal.p('sucesos.jsonl'))
    exp = explicados(sal)
    malo, bien, notas = [], [], []
    r = {'rapido': rapido}
    ini = e.get('inicio')
    if not ini or not hs:
        return {'bien': False, 'malo': ['no hay nada medido'], 'bien_txt': [], 'notas': []}
    ult = max([m['t'] for m in meds] + [h.get('hasta', 0) for h in hs])
    dur = ult - ini
    r['dias'] = round(dur / 86400, 2)
    if objetivo_s is None:
        objetivo_s = (e.get('fin_previsto') or ult) - ini
    falta = objetivo_s - dur > 600
    # 1. las peticiones: los fallos, sin los de un corte, un reinicio (desde un
    # poco antes de arrancar otra vez hasta que están los servicios) o la caída
    # de PHP-FPM a propósito
    ventanas = [(s['desde_t'] - 5, s['desde_t'] + s['segundos'] + 5) for s in sus if s['tipo'] == 'vuelve']
    ventanas += [(s['arranque_t'] - 240, s['arranque_t'] + 300) for s in sus if s['tipo'] == 'reinicio' and 'arranque_t' in s]
    ventanas += [(s['desde_t'], ahora() + 1) for s in sus[-1:] if s['tipo'] == 'corte']
    v_php = [(c['t'], c['t'] + (c.get('vuelve_s') or 120) + 5) for c in j['caidas']]
    en = lambda t, vs: any(a <= t <= b for a, b in vs)
    r['categorias'] = {}
    for c in sorted(j['n']):
        n = j['n'][c]
        ft = [t for t, c_ in j['fallos_t'] if c_ == c]
        f = sum(1 for t in ft if not en(t, ventanas) and not (c.startswith('php') and en(t, v_php)))
        lat = j['lat'].get(c, [])
        r['categorias'][c] = {'n': n, 'fallos': f, 'esperados': j['esperados'].get(c, 0) + len(ft) - f, 'mediana': pct(lat, 50), 'p99': pct(lat, 99), 'max': max(lat) if lat else None}
        if c in WEB and n >= 20 and f > max(2, n * 0.001):
            malo.append(f'{c}: {f} fallos de {miles(n)} ({coma(100 * f / n)} %; se admite el 0,1 %)')
        elif c in OTROS and f > max(1, n * 0.01):
            malo.append(f'{OTROS[c]}: {f} fallos de {n}')
        elif c in OTROS and n:
            bien.append(f'{OTROS[c]}: {n - f} de {n}' + (', todos con el mismo sha256' if c == 'sftp' and not j['sftp_distintos'] else ''))
    # la latencia por hora: la mediana y el p99 de la estática y de PHP
    lim_lat = {'http': (200, 2000), 'https': (300, 2000), 'php': (500, 3000), 'php_escribe': (800, 4000)}
    for c, (lm, lp) in lim_lat.items():
        por_h = [(h['hora'], pct(h['lat_ms'][c], 50), pct(h['lat_ms'][c], 99)) for h in hs if len(h.get('lat_ms', {}).get(c, [])) >= 10]
        if not por_h:
            continue
        malas_m = [x for x in por_h if x[1] > lm]
        malas_p = [x for x in por_h if x[2] > lp]
        if malas_m:
            malo.append(f'{c}: la mediana de {len(malas_m)} horas pasa de {lm} ms (la peor, {max(x[1] for x in malas_m)} ms a las {malas_m[0][0]})')
        if len(malas_p) > max(0, len(por_h) // 100):
            malo.append(f'{c}: el p99 de {len(malas_p)} de {len(por_h)} horas pasa de {lp} ms (se admite el 1 %)')
        # que no vaya a peor: lo del final frente a lo del principio (sin el rato de calentar)
        if len(por_h) >= (6 if rapido else 72):
            t3 = len(por_h) // 3
            a = statistics.median(x[1] for x in por_h[:t3])
            b = statistics.median(x[1] for x in por_h[-t3:])
            r['categorias'][c]['mediana_principio_final'] = [a, b]
            if b > 2 * a + 20:
                malo.append(f'{c}: va a peor: la mediana por hora, de {a} ms al principio a {b} ms al final')
    # 2. las ráfagas
    rf = j['rafagas']
    if rf:
        n = sum(x['n'] for x in rf)
        m = sum(x['mal'] for x in rf)
        r['rafagas'] = {'veces': len(rf), 'conexiones': n, 'mal': m, 'p99_max': max((x['p99'] or 0) for x in rf)}
        if m > n * 0.001:
            malo.append(f'ráfagas: {m} conexiones mal de {miles(n)} (se admite el 0,1 %)')
        else:
            bien.append(f'ráfagas: {len(rf)}, {miles(n)} conexiones, {m} mal')
    # 3. SFTP: lo que llega distinto
    if j['sftp_distintos']:
        malo.append(f'SFTP: {j["sftp_distintos"]} archivos llegan distintos (sha256)')
    # 4. las copias programadas
    vistas = e.get('copias_vistas', {})
    per = T['copia_s']
    pc = [x for x in lee_jsonl(sal.p('panel.jsonl')) if x.get('srv_hora')]
    if pc:
        espan = pc[-1]['srv_hora'] - max(pc[0]['srv_hora'], (e.get('preparado') or ini))
        esperadas = int(espan // per)
        hechas = sum(1 for n_, (o, c) in vistas.items() if c >= (e.get('preparado') or ini) - 60)
        vacias = [n_ for n_, (o, c) in vistas.items() if o <= 0]
        r['copias'] = {'esperadas': esperadas, 'vistas': hechas, 'vacias': len(vacias)}
        # (la última, ¿a su hora?)
        ult_c = max((c for _, (o, c) in vistas.items()), default=0)
        tarde = pc[-1]['srv_hora'] - ult_c if ult_c else None
        if vacias:
            malo.append(f'copias: {len(vacias)} vacías')
        if esperadas >= 2 and hechas < esperadas * 0.9 - 1:
            malo.append(f'copias: se han visto {hechas} de las {esperadas} que tocaban (CRON cada {per // 60} min)')
        elif tarde is not None and tarde > 2 * per + 900:
            malo.append(f'copias: la última es de hace {round(tarde / 60)} min (tocan cada {per // 60})')
        elif esperadas:
            bien.append(f'copias de la base por CRON: {hechas} (tocaban unas {esperadas})')
    # 5. las caídas de PHP-FPM
    cs = j['caidas']
    if cs:
        lentas = [c for c in cs if c.get('vuelve_s') is None or c['vuelve_s'] > 60]
        nocae = [c for c in cs if not c.get('se_cayo')]
        r['caidas'] = {'veces': len(cs), 'vuelve_s': sorted(c['vuelve_s'] for c in cs if c.get('vuelve_s') is not None)}
        if lentas:
            malo.append(f'PHP-FPM caído: {len(lentas)} de {len(cs)} veces no vuelve en 60 s')
        else:
            bien.append(f'PHP-FPM caído {len(cs)} veces; el gestor lo levanta en {min(r["caidas"]["vuelve_s"])}-{max(r["caidas"]["vuelve_s"])} s')
        if nocae:
            notas.append(f'{len(nocae)} veces cae.php no tiró PHP-FPM (o no se pudo ver)')
    # 6. los servicios FALLIDO, las filas perdidas, los cortes y los reinicios
    fall = [s for s in sus if s['tipo'] == 'fallido']
    if fall:
        malo.append(f'servicios FALLIDO {len(fall)} veces: {fall[0].get("servicios")}')
    perd = [s for s in sus if s['tipo'] == 'fila_perdida']
    if perd:
        malo.append(f'MariaDB: {len(perd)} veces falta una fila ya confirmada')
    reis = [s for s in sus if s['tipo'] == 'reinicio']
    sin_exp = [s for s in reis if not any(abs(s.get('arranque_t', s['t']) - t) < 1800 or 0 <= s['t'] - t < 1800 for t, _ in exp)]
    cortes = [s for s in sus if s['tipo'] == 'vuelve']
    r['reinicios'] = len(reis)
    r['cortes'] = [[s['desde'], s['segundos']] for s in cortes]
    if sin_exp:
        malo.append(f'{len(sin_exp)} reinicios del servidor sin explicar (el primero, {sin_exp[0].get("ahora")}; si fue la luz o a mano, apúntelo en explicados.txt)')
    elif reis:
        notas.append(f'{len(reis)} reinicios, explicados ({"; ".join(t for _, t in exp)[:200]})')
    cortes_largos = [c for c in cortes if c['segundos'] > 600 and not any(abs(c.get('desde_t', 0) - t) < 1800 for t, _ in exp)]
    if cortes_largos:
        malo.append(f'{len(cortes_largos)} cortes de más de 10 minutos sin explicar')
    # 7. la hora
    hm = [x for x in j['hora_ms']]
    if hm:
        ds = [x[1] for x in hm]
        r['hora_ms'] = {'min': min(ds), 'max': max(ds), 'n': len(ds), 'mediana': statistics.median(ds)}
        # (el reloj de este equipo, ¿salta? lo que se separan su reloj y el monótono)
        sep = [x[3] for x in hm if len(x) > 3]
        r['hora_ms']['este_equipo_salta_ms'] = (max(sep) - min(sep)) if sep else None
        fuera = [d for d in ds if abs(d) > 1000]
        if len(fuera) > max(1, len(ds) // 100) or max(abs(d) for d in ds) > 5000:
            malo.append(f'la hora del servidor se separa de la de este equipo: {len(fuera)} de {len(ds)} veces más de 1 s (hasta {max(ds, key=abs)} ms)')
        else:
            bien.append(f'la hora: entre {min(ds)} y {max(ds)} ms de la de este equipo ({len(ds)} veces)')
    # 8. lo que crece: con las medidas, por tramos entre reinicios, sin el rato de calentar
    tramos, cur = [], []
    for m in meds:
        if 'estado' not in m:
            continue
        if m.get('reinicio') and cur:
            tramos.append(cur)
            cur = []
        cur.append(m)
    if cur:
        tramos.append(cur)
    r['medidas'] = sum(len(t) for t in tramos)
    if not tramos:
        malo.append('no hay medidas de /proc/hispa/estado (¿el núcleo de la fase 4? ¿ADMIN con la contraseña?)')
    else:
        tr = max(tramos, key=lambda t: t[-1]['t'] - t[0]['t'])
        cal = T['calienta']
        vs = [m for m in tr if m['t'] - tr[0]['t'] >= cal] or tr
        por, idx = (3600.0, 1) if rapido else (86400.0, 0)
        unidad = 'h' if rapido else 'día'
        r['rectas'] = {}
        # (con poco tiempo tras calentar —30 min en --rapido, 3 días si no—, la recta
        # dice poco: lo que crece se apunta como nota, no como MAL)
        corto = vs[-1]['t'] - vs[0]['t'] < (1800 if rapido else 3 * 86400)
        if corto:
            notas.append(f'poco tiempo para ver si algo crece ({round((vs[-1]["t"] - vs[0]["t"]) / 60)} min tras calentar, en el tramo más largo entre reinicios): lo que sube, solo como nota')
        malo_c = notas if corto else malo
        ts = [m['t'] for m in vs]
        for k, lims in LIMITES.items():
            x = crece(ts, [m['estado'][k] for m in vs], lims[idx], por, k)
            if x:
                r['rectas'][k] = x
                if x['malo']:
                    malo_c.append(f'{k} crece sin parar: {x["por"]}/{unidad} ({x["de"]} → {x["a"]}; límite {lims[idx]})')
        for p in PROCS:
            pv = [m for m in vs if p in m.get('procs', {})]
            if len(pv) < 6:
                continue
            for k, lims in LIM_PROC.items():
                ys = [(m['procs'][p]['primero'][1 if k == 'rss_kb' else 2] if p == 'SSHD' else m['procs'][p][k]) for m in pv]
                x = crece([m['t'] for m in pv], ys, lims[idx], por, k)
                if x:
                    r['rectas'][f'{p}_{k}'] = x
                    if x['malo']:
                        malo_c.append(f'{p}: {k} crece sin parar: {x["por"]}/{unidad} ({x["de"]} → {x["a"]})')
        # la red: lo que tira la tarjeta (drop) y los errores
        rd = [m for m in vs if m.get('red')]
        if len(rd) >= 2:
            dr = {}
            for i in rd[-1]['red']:
                if i == 'lo' or i not in rd[0]['red']:
                    continue
                dr[i] = {'drop': rd[-1]['red'][i]['rx_drop'] - rd[0]['red'][i]['rx_drop'], 'err': rd[-1]['red'][i]['rx_err'] - rd[0]['red'][i]['rx_err']}
            r['red'] = dr
            dias = max(1 / 24, (rd[-1]['t'] - rd[0]['t']) / 86400)
            for i, v in dr.items():
                if v['drop'] < 0:
                    continue        # (un reinicio en medio)
                if v['drop'] / dias > 1000:
                    malo.append(f'{i}: la tarjeta tira {v["drop"]} tramas ({round(v["drop"] / dias)} al día)')
        # el procesador: lo de media
        cp = [m for m in vs if m.get('cpu')]
        if len(cp) >= 2 and cp[-1]['cpu'][1] > cp[0]['cpu'][1]:
            r['cpu_media_pct'] = round(100 * (cp[-1]['cpu'][0] - cp[0]['cpu'][0]) / (cp[-1]['cpu'][1] - cp[0]['cpu'][1]), 1)
        u = vs[-1]
        r['ultima'] = {'sin_cache_mb': u['estado']['sin_cache_mb'], 'total_mb': round(u['estado']['total_kb'] / 1024),
                       'procesos': u['estado']['procesos'], 'procs': {p: {'n': v['n'], 'rss_kb': v['rss_kb'], 'fds': v['fds']} for p, v in u.get('procs', {}).items() if p in PROCS}}
    # 9. la casa: el espacio libre (del Panel)
    if pc:
        dk = [(x['t'], d_) for x in pc for d_ in (x.get('discos') or []) if 'casa' in d_.get('nombre', '').lower()]
        if dk:
            libre = [d_['libre'] for _, d_ in dk]
            tot = dk[-1][1]['total']
            r['casa'] = {'libre_mb': [round(libre[0] / 2**20), round(libre[-1] / 2**20)], 'total_mb': round(tot / 2**20)}
            if min(libre) < 0.1 * tot:
                malo.append(f'la casa, con menos del 10 % libre ({round(min(libre) / 2**20)} MB)')
            dt = (dk[-1][0] - dk[0][0]) / 86400
            if dt > 1 and libre[-1] < libre[0]:
                al_dia = (libre[0] - libre[-1]) / dt
                r['casa']['gasta_mb_dia'] = round(al_dia / 2**20, 1)
                if libre[-1] / al_dia < 30:
                    notas.append(f'la casa se llenaría en {round(libre[-1] / al_dia)} días a este paso (la base crece a propósito)')
    if falta:
        if not malo:
            notas.append(f'aún no ha acabado: {r["dias"]} de {round(objetivo_s / 86400, 2)} días')
    r['bien'] = not malo
    r['malo'] = malo
    r['bien_txt'] = bien
    r['notas'] = notas
    r['falta'] = falta
    return r


def informe(sal, rapido=None, objetivo_s=None):
    r = juicio(sal, rapido, objetivo_s)
    with open(sal.p('juicio.json'), 'w') as f:
        json.dump(r, f, ensure_ascii=False, indent=1)
    print(f'== El aguante de 30 días: {sal.d}')
    if 'dias' in r:
        print(f'   {r["dias"]} días medidos; {r.get("medidas", 0)} medidas; reinicios: {r.get("reinicios", 0)}; cortes: {len(r.get("cortes", []))}')
    for c, v in sorted(r.get('categorias', {}).items()):
        print(f'   {c:13} {miles(v["n"]):>9} peticiones, {v["fallos"]} fallos ({v["esperados"]} esperados), mediana {v["mediana"]} ms, p99 {v["p99"]} ms, máx {v["max"]} ms')
    for k, x in sorted(r.get('rectas', {}).items()):
        print(f'   {k:22} {x["de"]} → {x["a"]} ({x["por"]}/{"h" if r.get("rapido") else "día"}){"  ← CRECE" if x["malo"] else ""}')
    for k in ('rafagas', 'copias', 'caidas', 'hora_ms', 'red', 'cpu_media_pct', 'casa', 'ultima'):
        if k in r:
            print(f'   {k}: {r[k]}')
    for b in r.get('bien_txt', []):
        print(f'   bien: {b}')
    for n in r.get('notas', []):
        print(f'   nota: {n}')
    for m in r.get('malo', []):
        print(f'   MAL:  {m}')
    if r['bien']:
        v = 'AGUANTE-30 bien' + (f' (de momento: {r["dias"]} días)' if r.get('falta') else '')
    else:
        v = 'AGUANTE-30 MAL: ' + '; '.join(r['malo'])
    print(v, flush=True)
    return 0 if r['bien'] else 1


def main():
    a = argparse.ArgumentParser(description='Hispa-Servidor: el aguante de 30 días (desde otro equipo, por la red)')
    a.add_argument('config', nargs='?')
    a.add_argument('salida', nargs='?')
    a.add_argument('--dias', type=float, default=None)
    a.add_argument('--horas', type=float, default=None)
    a.add_argument('--rapido', action='store_true', help='los tiempos acortados (para probar el guion en minutos)')
    a.add_argument('--informe', action='store_true', help='el juicio de lo medido hasta ahora (sin medir nada)')
    a.add_argument('--ejemplo', action='store_true', help='un archivo de configuración de ejemplo')
    args = a.parse_args()
    if args.ejemplo:
        print(EJEMPLO, end='')
        return 0
    if not args.config or not args.salida:
        a.error('hacen falta CONFIG y SALIDA')
    sal = Salida(args.salida)
    if args.informe:
        return informe(sal)
    cfg = lee_config(args.config)
    for p in ('ssh', 'sftp', 'openssl'):
        if subprocess.run(['sh', '-c', f'command -v {p}'], capture_output=True).returncode:
            raise SystemExit(f'falta «{p}» en este equipo')
    if not os.path.exists(cfg['llave']):
        raise SystemExit(f'no está la llave {cfg["llave"]}')
    e = sal.estado
    if e.get('inicio'):
        rapido = e.get('rapido', False) if not args.rapido else True
        dur = args.horas * 3600 if args.horas else (args.dias * 86400 if args.dias else None)
        fin = e['inicio'] + dur if dur else e.get('fin_previsto', e['inicio'] + 30 * 86400)
        sal.di(f'se sigue con lo de {hora_txt(e["inicio"])} (en {sal.d})')
    else:
        rapido = args.rapido
        dur = args.horas * 3600 if args.horas else (args.dias or 30) * 86400
        fin = ahora() + dur
    def para(*_):
        if not PARADA.is_set():
            print('\n(se para: un momento, se guarda todo)', flush=True)
        PARADA.set()
    signal.signal(signal.SIGINT, para)
    signal.signal(signal.SIGTERM, para)
    ag = Aguante(cfg, sal, rapido, fin)
    ag.corre()
    return informe(sal, rapido, fin - e['inicio'])


if __name__ == '__main__':
    sys.exit(main())
