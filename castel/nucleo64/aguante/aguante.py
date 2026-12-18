#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/aguante/aguante.py - Hispa-64: las medidas de la ligereza y la prueba
# de aguante (docs/64/HISPA-64.md, sección 37). En QEMU (con KVM si hay), por
# UEFI (OVMF), con la imagen del usuario (WEB=1 imagen.sh) y el núcleo con
# «estado=N» (Estado64: la memoria, el montón, los procesos, los hilos, los
# descriptores y el reposo de cada procesador, por el puerto serie).
#
#   aguante.py medir  IMAGEN SALIDA [--mem MB] [--smp N] [--linea "..."]
#       el arranque hasta el escritorio, la memoria en reposo, con Pluma y
#       Cuentas abiertos y con el Navegador en una página pesada; el procesador
#       en reposo (el de QEMU en el anfitrión y el de Hispa-64); una línea
#       «MEDIDA {json}» al final y medidas.json en SALIDA.
#   aguante.py u2     IMAGEN SALIDA
#       [U2] desde el intérprete, VENTANAS con NOTAS y MVENTANAS (un programa
#       «malo»): que no vea nada de la ventana de NOTAS («U2 bien»).
#   aguante.py soak   IMAGEN SALIDA [--mem MB] [--smp N] [--minutos M] [--semilla S]
#       uso simulado durante M minutos: Pluma, Cuentas y el Navegador (con la
#       red: las páginas las da el anfitrión, 10.0.2.2), la consola con SONAR
#       (el sonido), CURL y PING, el escritorio otra vez, y suspender y
#       reanudar (S3, si QEMU lo deja); vigila las fugas (la memoria y el
#       montón del núcleo después de cada vuelta, con todo cerrado), los
#       descriptores y los hilos de cada programa, que nada se quede colgado
#       (cada paso con su plazo) y la hora (la de Hispa-64 frente a la del
#       anfitrión). Al final, «AGUANTE bien|MAL ...» y aguante.json.
# Lo de la imagen no se toca: se copia (sin huecos) y se le cambia el
# grub.cfg (una entrada, sin esperar, con la línea dicha), con mtools.
# Sin nada instalado: python3, qemu-system-x86_64, OVMF y mtools.
import argparse
import http.server
import json
import os
import random
import re
import shutil
import socket
import subprocess
import sys
import threading
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
N64 = os.path.dirname(AQUI)
TECLAS = os.path.join(N64, 'programas', 'teclas.py')
OVMF_C = '/usr/share/OVMF/OVMF_CODE_4M.fd'
OVMF_V = '/usr/share/OVMF/OVMF_VARS_4M.fd'
AN, AL = 1280, 800
HZ = os.sysconf('SC_CLK_TCK')
CADA = 5                    # (estado=N: lo cambia main)


def di(*a):
    print(time.strftime('%H:%M:%S'), *a, flush=True)


# ---------------------------------------------------------------- la imagen
def particion_efi(img):
    """el primer octeto de la primera partición de la GPT"""
    with open(img, 'rb') as f:
        f.seek(512)
        h = f.read(92)
        if h[:8] != b'EFI PART':
            raise SystemExit(f'{img}: sin GPT')
        lba = int.from_bytes(h[72:80], 'little')
        f.seek(lba * 512)
        e = f.read(128)
        return int.from_bytes(e[32:40], 'little') * 512


def prepara_imagen(src, dst, linea):
    subprocess.run(['cp', '--sparse=always', src, dst], check=True)
    of = particion_efi(dst)
    cfg = subprocess.run(['mtype', '-i', f'{dst}@@{of}', '::boot/grub/grub.cfg'], check=True,
                         capture_output=True, text=True).stdout
    m = re.search(r'menuentry "[^"]*" \{\n(.*?)\n\s*\}', cfg, re.S)
    if not m:
        raise SystemExit('grub.cfg: sin entradas')
    cuerpo = m.group(1).splitlines()
    nuevo = ['set timeout=0', 'set default=0', 'insmod xzio', 'serial --unit=0 --speed=115200',
             'terminal_output serial', 'set gfxpayload=keep', 'menuentry "Hispa-64 (aguante)" {']
    for l in cuerpo:
        l = l.strip()
        if l.startswith('multiboot2 '):
            # [revisión de Claude 1] con los títulos en el registro (la depuración: los espera)
            l = 'multiboot2 ' + l.split()[1] + ' ' + linea + ('' if 'ventanas=' in linea else ' ventanas=titulos')
        nuevo.append('  ' + l)
    nuevo.append('}')
    t = dst + '.cfg'
    with open(t, 'w') as f:
        f.write('\n'.join(nuevo) + '\n')
    subprocess.run(['mcopy', '-o', '-i', f'{dst}@@{of}', t, '::boot/grub/grub.cfg'], check=True)
    os.unlink(t)


# ---------------------------------------------------------------- las páginas
def pagina_pesada():
    """una página de las de hoy, pesada: mucho texto, tablas, SVG, CSS de rejilla y algo de JS"""
    r = random.Random(7)
    pal = ('casa árbol río montaña ciudad niño camino libro ventana mesa agua fuego tierra aire '
           'pueblo calle plaza mercado escuela trabajo familia amigo cuento canción').split()
    p = ['<!doctype html><html lang="es"><head><meta charset="utf-8"><title>Página pesada</title><style>',
         'body{font-family:sans-serif;margin:0;background:#fafafa}header{background:#234;color:#fff;padding:12px}',
         '.rej{display:grid;grid-template-columns:repeat(auto-fill,minmax(220px,1fr));gap:10px;padding:10px}',
         '.tar{background:#fff;border:1px solid #ccc;border-radius:6px;padding:8px;box-shadow:0 1px 3px #0003}',
         'table{border-collapse:collapse;margin:10px}td,th{border:1px solid #999;padding:2px 6px}',
         'tr:nth-child(even){background:#eef}h2{color:#345}</style></head><body>',
         '<header><h1>Una página pesada para medir</h1></header><div class="rej">']
    for i in range(400):
        txt = ' '.join(r.choice(pal) for _ in range(60))
        c = '#%06x' % r.randrange(0x1000000)
        p.append(f'<div class="tar"><h2>Tarjeta {i}</h2><svg width="200" height="60"><rect width="200" height="60" '
                 f'fill="{c}"/><circle cx="{30 + i % 140}" cy="30" r="20" fill="#fff8"/></svg><p>{txt}</p></div>')
    p.append('</div><table><tr>' + ''.join(f'<th>Col {j}</th>' for j in range(10)) + '</tr>')
    for i in range(1500):
        p.append('<tr>' + ''.join(f'<td>{r.randrange(100000)}</td>' for _ in range(10)) + '</tr>')
    p.append('</table><div id="js"></div><script>let d=document.getElementById("js");'
             'for(let i=0;i<3000;i++){let e=document.createElement("p");e.textContent="Línea "+i+" hecha con JS";d.appendChild(e);}'
             'document.title="Página pesada (lista)";</script></body></html>')
    return '\n'.join(p)


def pagina_otra():
    return ('<!doctype html><html><head><meta charset="utf-8"><title>Otra</title></head><body style="background:#e6f0ff">'
            '<h1>Otra página</h1>' + ''.join(f'<p>Párrafo {i}: ñandú y pingüino.</p>' for i in range(200)) + '</body></html>')


class Servidor:
    def __init__(self, carpeta):
        os.makedirs(carpeta, exist_ok=True)
        with open(os.path.join(carpeta, 'pesada.html'), 'w') as f:
            f.write(pagina_pesada())
        with open(os.path.join(carpeta, 'otra.html'), 'w') as f:
            f.write(pagina_otra())
        with open(os.path.join(carpeta, 'datos.bin'), 'wb') as f:
            f.write(random.Random(3).randbytes(2 * 1024 * 1024))

        class H(http.server.SimpleHTTPRequestHandler):
            def __init__(s, *a, **k):
                super().__init__(*a, directory=carpeta, **k)

            def log_message(s, *a):
                pass
        self.srv = http.server.ThreadingHTTPServer(('0.0.0.0', 0), H)
        self.puerto = self.srv.server_address[1]
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def para(self):
        self.srv.shutdown()


# ---------------------------------------------------------------- QEMU
class Qemu:
    def __init__(self, img, sal, mem, smp, kvm=True, red=True, s3=True):
        self.sal = sal
        self.serie = os.path.join(sal, 'serie.txt')
        self.mon = os.path.join(sal, 'mon.sock')
        self.qmps = os.path.join(sal, 'qmp.sock')
        for f in (self.serie, self.mon, self.qmps):
            if os.path.exists(f):
                os.unlink(f)
        vars_ = os.path.join(sal, 'vars.fd')
        shutil.copy(OVMF_V, vars_)
        a = ['qemu-system-x86_64', '-machine', 'q35', '-m', str(mem), '-smp', str(smp),
             '-drive', f'if=pflash,format=raw,readonly=on,file={OVMF_C}', '-drive', f'if=pflash,format=raw,file={vars_}',
             '-drive', f'file={img},format=raw,if=none,id=d0', '-device', 'ide-hd,drive=d0,bus=ide.0',
             '-device', 'qemu-xhci,id=xhci', '-device', 'usb-tablet,bus=xhci.0',
             '-audiodev', 'none,id=snd', '-device', 'ich9-intel-hda', '-device', 'hda-duplex,audiodev=snd',
             '-display', 'none', '-serial', f'file:{self.serie}', '-monitor', f'unix:{self.mon},server,nowait',
             '-qmp', f'unix:{self.qmps},server,nowait', '-no-reboot',
             # (el reloj de tiempo real de QEMU, con el monótono del anfitrión: la
             # hora del anfitrión salta a veces —WSL2—, y el CMOS del invitado
             # saltaba con ella: la prueba lo contaba como deriva de Hispa-64)
             '-rtc', 'base=utc,clock=rt']
        if kvm and os.path.exists('/dev/kvm'):
            a[1:1] = ['-enable-kvm', '-cpu', 'host']
        if s3:
            a += ['-global', 'ICH9-LPC.disable_s3=0']
        a += ['-nic', 'user,model=virtio-net-pci'] if red else ['-nic', 'none']
        self.t0 = time.time()
        self.m0 = time.monotonic()
        self.c0 = time.clock_gettime(time.CLOCK_MONOTONIC_RAW)
        self.p = subprocess.Popen(a, stdout=subprocess.DEVNULL, stderr=open(os.path.join(sal, 'qemu.txt'), 'w'))
        self.lineas = []            # (segundos desde t0, texto)
        self._pos = 0
        self._resto = b''
        self._q = None
        self._cerrojo = threading.Lock()
        self.vivo = True
        threading.Thread(target=self._lee, daemon=True).start()

    def _lee(self):
        while self.vivo:
            try:
                with open(self.serie, 'rb') as f:
                    f.seek(self._pos)
                    b = f.read()
            except FileNotFoundError:
                b = b''
            if b:
                self._pos += len(b)
                b = self._resto + b
                partes = b.split(b'\n')
                self._resto = partes.pop()
                t = time.monotonic() - self.m0
                with self._cerrojo:
                    for l in partes:
                        self.lineas.append((t, l.decode('cp437', 'replace').replace('\r', '')))
            if self.p.poll() is not None:
                time.sleep(0.3)
                self.vivo = False
            time.sleep(0.05)

    def texto(self, desde=0):
        with self._cerrojo:
            return [l for l in self.lineas[desde:]]

    def n(self):
        with self._cerrojo:
            return len(self.lineas)

    def reloj(self, t=None):
        """la hora del anfitrión sin sus saltos: la de cuando arrancó QEMU más lo
        que ha andado el monótono (ahora, o a los t segundos de arrancar: lo
        que lleva cada línea del puerto serie)"""
        return self.t0 + ((time.monotonic() - self.m0) if t is None else t)

    def desajuste_ms(self):
        """lo que el reloj crudo del anfitrión (el de su TSC: con el que va el reloj
        de un invitado de KVM) se ha separado del corregido desde que arrancó
        QEMU, en ms. En un equipo normal, casi nada; en el ThinkPad E14 con
        WSL2, 3,6 ms por segundo (el TSC, mal medido: lo corrige Hyper-V)."""
        return round(((time.clock_gettime(time.CLOCK_MONOTONIC_RAW) - self.c0) - (time.monotonic() - self.m0)) * 1000)

    def espera(self, patron, plazo, desde=0):
        """(segundos, línea) de la primera que case desde la línea «desde», o None"""
        r = re.compile(patron)
        fin = time.time() + plazo
        i = desde
        while time.time() < fin:
            with self._cerrojo:
                ls = self.lineas[i:]
            for t, l in ls:
                if r.search(l):
                    return t, l
            i += len(ls)
            if not self.vivo:
                return None
            time.sleep(0.1)
        return None

    def qmp(self, orden, args=None):
        if self._q is None:
            for _ in range(50):
                try:
                    s = socket.socket(socket.AF_UNIX)
                    s.connect(self.qmps)
                    break
                except OSError:
                    time.sleep(0.2)
            self._q = s.makefile('rw')
            self._q.readline()
            self._q.write('{"execute": "qmp_capabilities"}\n')
            self._q.flush()
            self._q.readline()
        m = {'execute': orden}
        if args:
            m['arguments'] = args
        self._q.write(json.dumps(m) + '\n')
        self._q.flush()
        while True:
            r = json.loads(self._q.readline())
            if 'return' in r or 'error' in r:
                return r

    def raton(self, x, y, clic=False, rueda=0):
        ev = [{'type': 'abs', 'data': {'axis': 'x', 'value': (x * 32767 + AN - 2) // (AN - 1)}},
              {'type': 'abs', 'data': {'axis': 'y', 'value': (y * 32767 + AL - 2) // (AL - 1)}}]
        self.qmp('input-send-event', {'events': ev})
        time.sleep(0.2)
        if clic:
            for d in (True, False):
                self.qmp('input-send-event', {'events': [{'type': 'btn', 'data': {'button': 'left', 'down': d}}]})
                time.sleep(0.15)
        b = 'wheel-down' if rueda > 0 else 'wheel-up'
        for _ in range(abs(rueda)):
            for d in (True, False):
                self.qmp('input-send-event', {'events': [{'type': 'btn', 'data': {'button': b, 'down': d}}]})
                time.sleep(0.05)
            time.sleep(0.1)
        time.sleep(0.3)

    def teclas(self, *t):
        subprocess.run([sys.executable, '-I', TECLAS, self.mon, *t], stderr=subprocess.DEVNULL)
        time.sleep(0.3)

    def foto(self, ppm):
        self.qmp('screendump', {'filename': ppm})

    def cpu_s(self):
        """el tiempo de procesador de QEMU (todos sus hilos) en el anfitrión, en s"""
        try:
            c = open(f'/proc/{self.p.pid}/stat').read().rsplit(')', 1)[1].split()
            return (int(c[11]) + int(c[12])) / HZ
        except (OSError, IndexError):
            return 0.0

    def rss_mb(self):
        try:
            for l in open(f'/proc/{self.p.pid}/status'):
                if l.startswith('VmRSS:'):
                    return int(l.split()[1]) // 1024
        except OSError:
            pass
        return 0

    def para(self):
        try:
            self.qmp('quit')
        except Exception:
            pass
        try:
            self.p.wait(10)
        except subprocess.TimeoutExpired:
            self.p.kill()
            self.p.wait()
        time.sleep(0.3)
        self.vivo = False
        # (cada línea con su segundo, desde que arrancó QEMU)
        with open(os.path.join(self.sal, 'serie-t.txt'), 'w') as f:
            for t, l in self.texto():
                f.write(f'{t:8.2f} {l}\n')


# ---------------------------------------------------------------- lo que dice Estado64
R_EST = re.compile(r'^ESTADO n=(\d+) (.*)$')
R_ESTP = re.compile(r'^ESTADO-P n=(\d+) pid=(\d+) nombre=(\S*) rss=(\d+)KB hilos=(\d+) fds=(\d+)')


def estado(l):
    """lo de una línea ESTADO, o None si no lo es o viene estropeada (mezclada
    con otra cosa del puerto serie)"""
    try:
        return estado_(l)
    except (KeyError, ValueError, IndexError):
        return None


def estado_(l):
    m = R_EST.match(l)
    if not m:
        return None
    d = {'n': int(m.group(1))}
    for k, v in re.findall(r'(\w+)=(\S+)', m.group(2)):
        d[k] = v
    r = {'n': d['n'], 't': int(d['t']), 'real': int(d['real'])}
    r['real_ms'] = int(d['realms']) if 'realms' in d else None       # (desde la 0.14.1)
    r['desdichas'] = int(d['desdichas']) if 'desdichas' in d else None
    r['libres_kb'] = int(d['libres'].rstrip('KB'))
    m2 = re.search(r'libres=\d+KB de (\d+)KB', l)
    r['total_kb'] = int(m2.group(1)) if m2 else 0
    b, kb, pg = d['monton'].split('/')
    r['monton_b'], r['monton_kb'], r['monton_p'] = int(b[:-1]), int(kb[:-2]), int(pg[:-1])
    for k in ('tablas', 'pilas', 'espacios', 'tablas_us', 'hilos', 'abiertos', 'tubos', 'unix', 'socks', 'cambios', 'futex', 'sondeo', 'sucesos', 'sonido'):
        r[k] = int(d.get(k, '0'))
    vp, tb = d['procesos'].split('/')
    r['procesos'] = int(tb)
    sv, sp = d['shm'].split('/')
    r['shm'], r['shm_p'] = int(sv), int(sp.rstrip('p'))
    r['tmp_p'] = int(d['tmp'].rstrip('p'))
    if 'sonido' not in d:
        r['sonido'] = None
    r['cache_b'] = int(d['caché'].split('/')[0]) if 'caché' in d else 0
    # las tablas de páginas del núcleo por zonas (el mapa directo, los
    # dispositivos, los grandes del montón, los descriptores, las pilas, lo
    # demás) y la zona de los grandes: lo gastado (KB), los pedidos, los que
    # han ido a un sitio ya usado, los sitios libres y los perdidos
    r['tz'] = [int(x) for x in d['tz'].split('/')] if 'tz' in d else None
    z = d.get('zona', '0KB/0/0/0/0').split('/')
    r['zona_kb'], r['grandes'], r['sitios_usados'] = int(z[0][:-2]), int(z[1]), int(z[2]) if len(z) > 2 else 0
    r['disp_gb'] = int(d.get('disp', '0G').rstrip('G'))
    oc = d.get('ocioso', '-')
    if '/' not in oc and oc.count(',') > 1:
        # (la primera Estado64 los separaba con comas: «99,7,99,8»: de dos en dos)
        p = oc.split(',')
        oc = '/'.join(f'{p[i]},{p[i + 1]}' for i in range(0, len(p) - 1, 2))
    r['ocioso'] = [None if x == '-' else float(x.replace(',', '.')) for x in oc.split('/')]
    r['cambios_s'] = None
    r['usada_kb'] = r['total_kb'] - r['libres_kb']
    return r


def ultimo_estado(q, desde=0):
    e = None
    for _, l in q.texto(desde):
        x = estado(l)
        if x:
            e = x
    return e


def procesos_de(q, n):
    """los procesos de la vuelta n de Estado64: {nombre: [(pid, rss, hilos, fds)]}"""
    r = {}
    for _, l in q.texto():
        m = R_ESTP.match(l)
        if m and int(m.group(1)) == n:
            r.setdefault(m.group(3), []).append((int(m.group(2)), int(m.group(4)), int(m.group(5)), int(m.group(6))))
    return r


def espera_estado(q, plazo=30):
    """el primer ESTADO que llegue después de ahora (y sus ESTADO-P)"""
    desde = q.n()
    r = q.espera(r'^ESTADO n=', plazo, desde)
    if not r:
        return None
    time.sleep(0.5)
    e = estado(r[1])
    if e:
        e['llegada'] = r[0]         # (los segundos desde que arrancó QEMU en que llegó la línea)
    return e


def reposo(q, segundos):
    """el procesador en reposo durante «segundos»: el de QEMU en el anfitrión (%)
    y el ocioso de Hispa-64 (la media de los procesadores, %)"""
    c0 = q.cpu_s()
    t0 = time.time()
    desde = q.n()
    time.sleep(segundos)
    c1 = q.cpu_s()
    t1 = time.time()
    oc, ca, fu = [], [], []
    for _, l in q.texto(desde):
        e = estado(l)
        if e and e['ocioso'] and e['ocioso'][0] is not None:
            oc.append(sum(e['ocioso']) / len(e['ocioso']))
            ca.append(e['cambios'] / CADA)
            fu.append(e['futex'] / CADA)
    return {'qemu_pct': round(100 * (c1 - c0) / (t1 - t0), 2),
            'ocioso_pct': round(sum(oc) / len(oc), 2) if oc else None,
            'cambios_s': round(sum(ca) / len(ca)) if ca else None,
            'futex_s': round(sum(fu) / len(fu)) if fu else None}


# ---------------------------------------------------------------- el escritorio
class Escritorio:
    def __init__(self, q, puerto):
        self.q = q
        self.puerto = puerto
        self.url = f'http://10.0.2.2:{puerto}'

    def menu(self, opcion, plazo=15):
        d = self.q.n()
        self.q.raton(50, 783, clic=True)
        # ([h64-menu-inicio] el menú tiene columnas: dice «en y=Y x=X»)
        r = self.q.espera(rf'^VENTANAS: menú Inicio: la opción «{re.escape(opcion)}» en y=(\d+) x=(\d+)', plazo, d)
        if not r:
            raise Fallo(f'el menú Inicio no da «{opcion}»')
        m = re.search(r'y=(\d+) x=(\d+)', r[1])
        time.sleep(0.4)
        self.q.raton(int(m.group(2)), int(m.group(1)), clic=True)

    def paso(self, patron, plazo, desde, que):
        r = self.q.espera(patron, plazo, desde)
        if not r:
            raise Fallo(f'{que}: no llega «{patron}» en {plazo} s')
        return r

    def cierra_con_pregunta(self, prog, desde):
        """Alt+F4; si pregunta «¿Guardar los cambios...?», «No guardar» (Tab e Intro)"""
        self.q.teclas('{alt-f4}')
        t = time.time() + 20
        while time.time() < t:
            if self.q.espera(r'^VENTANAS: ventana fuera «', 0.5, desde):
                return
            if self.q.espera(rf'^{prog}: cuadro «', 0.1, desde):
                time.sleep(0.5)
                self.q.teclas('{tab}{intro}')
                desde = self.q.n()
                self.paso(r'^VENTANAS: ventana fuera «', 20, desde, f'{prog} no se cierra')
                return
        raise Fallo(f'{prog} no se cierra con Alt+F4')

    def guarda(self, prog, nombre):
        """Ctrl+G: el cuadro «Guardar como», el nombre (nuevo: no pregunta si se
        cambia el de antes) y que lo diga guardado (en la casa, en el disco)"""
        d = self.q.n()
        self.q.teclas('{ctrl-g}')
        self.paso(rf'^{prog}: cuadro «Guardar como»', 20, d, f'{prog}: guardar')
        time.sleep(1)
        self.q.teclas(nombre + '{intro}')
        self.paso(rf'^{prog}: guardado ', 30, d, f'{prog}: guardar')
        time.sleep(0.5)

    def pluma(self, texto, nombre=None):
        d = self.q.n()
        self.menu('PLUMA')
        self.paso(r'ventana nueva «(.* - )?Pluma»', 60, d, 'Pluma')
        self.paso(r'^pluma: lista', 30, d, 'Pluma')
        time.sleep(1)
        self.q.teclas(texto)
        time.sleep(1)
        if nombre:
            self.guarda('pluma', nombre)
        self.cierra_con_pregunta('pluma', d)

    def cuentas(self, nombre=None):
        d = self.q.n()
        self.menu('CUENTAS')
        self.paso(r'ventana nueva «(.* - )?Cuentas»', 60, d, 'Cuentas')
        self.paso(r'^cuentas: lista', 30, d, 'Cuentas')
        time.sleep(1)
        self.q.teclas('12{intro}30{intro}=A1*A2+1{intro}=SUMA(A1:A3){intro}')
        time.sleep(1)
        if nombre:
            self.guarda('cuentas', nombre)
        self.cierra_con_pregunta('cuentas', d)

    def navegador(self, abrir=True):
        d = self.q.n()
        if abrir:
            self.menu('NAVEGADOR')
            self.paso(r'ventana nueva «.*Navegador', 90, d, 'el Navegador')
            self.paso(r'^NAVEGADOR: cargada ', 120, d, 'el Navegador (su página de inicio)')
            time.sleep(1)
        # (Ctrl+L y la dirección; si el Ctrl+L no llega —QEMU con el servidor
        # cargado: a veces se pierde— lo tecleado va a la página, y con «/»
        # abre «buscar»: Esc y otra vez, hasta 3)
        for intento in range(3):
            d = self.q.n()
            # (Ctrl+T: la pestaña nueva tiene la barra con el foco, como en la
            # prueba de la 10 h; si no, Ctrl+L)
            self.q.teclas('{ctrl-t}' if intento == 0 else '{ctrl-l}')
            time.sleep(1.2)
            self.q.teclas(f'{self.url}/pesada.html{{intro}}')
            if self.q.espera(rf'^NAVEGADOR: cargada {re.escape(self.url)}/pesada.html', 120 if intento == 2 else 60, d):
                return
            self.q.teclas('{esc}')
            self.q.teclas('{esc}')
            time.sleep(1)
        raise Fallo('la página pesada no llega (tres veces)')

    def navega_mas(self):
        self.q.raton(640, 450, rueda=8)
        self.q.raton(640, 450, rueda=-4)
        d = self.q.n()
        self.q.teclas('{ctrl-t}')
        time.sleep(1)
        self.q.teclas(f'{self.url}/otra.html{{intro}}')
        self.paso(rf'^NAVEGADOR: cargada {re.escape(self.url)}/otra.html', 90, d, 'la otra página (pestaña nueva)')
        time.sleep(1)
        self.q.teclas('{ctrl-w}')
        time.sleep(1)

    def cierra_navegador(self):
        d = self.q.n()
        self.q.teclas('{alt-f4}')
        self.paso(r'^VENTANAS: ventana fuera «', 30, d, 'el Navegador no se cierra')

    def consola(self):
        """sale a las órdenes: SONAR (el sonido: lo que llega a la tarjeta,
        de Estado64), CURL y PING (la red: lo que dice PING); y el escritorio
        otra vez. (El eco de lo tecleado lo puede partir una línea ESTADO: no
        se espera a él, sino a lo que hace cada orden)"""
        d = self.q.n()
        self.menu('Consola')
        self.paso(r'fuera; la pantalla vuelve a la consola', 30, d, 'salir del escritorio')
        time.sleep(4)
        e0 = espera_estado(self.q)
        self.q.teclas('SONAR /AVISO.WAV{intro}')
        time.sleep(4)
        d = self.q.n()
        self.q.teclas(f'CURL -s -o /tmp/datos.bin {self.url}/datos.bin{{intro}}')
        time.sleep(6)
        self.q.teclas('PING -c 3 10.0.2.2{intro}')
        self.paso(r'PING 10\.0\.2\.2: 3 enviados, 3 recibidos', 30, d, 'PING')
        e1 = espera_estado(self.q)
        if e0 and e1 and e0['sonido'] is not None and e1['sonido'] <= e0['sonido']:
            raise Fallo('SONAR: a la tarjeta de sonido no ha llegado nada')
        time.sleep(1)
        d = self.q.n()
        self.q.teclas('VENTANAS{intro}')
        self.paso(r'^VENTANAS: en marcha', 60, d, 'el escritorio otra vez')
        time.sleep(2)

    def limpia(self):
        """(tras un fallo) Esc y Alt+F4 hasta que no quede nada abierto más que
        VENTANAS (y el intérprete); cierto si se ha quedado limpio"""
        self.q.teclas('{esc}')
        for _ in range(6):
            e = espera_estado(self.q)
            if not e:
                return False
            otros = [n for n in procesos_de(self.q, e['n']) if n not in ('VENTANAS', 'ORDENES')]
            if not otros:
                return True
            self.q.teclas('{alt-f4}')
            time.sleep(4)
        return False

    def asegura_escritorio(self):
        """(tras un fallo) si VENTANAS no está, se arranca otra vez desde el intérprete"""
        e = espera_estado(self.q)
        if e and 'VENTANAS' not in procesos_de(self.q, e['n']):
            d = self.q.n()
            self.q.teclas('{ctrl-c}')
            time.sleep(1)
            self.q.teclas('VENTANAS{intro}')
            self.q.espera(r'^VENTANAS: en marcha', 60, d)
            time.sleep(2)

    def suspende(self):
        """«Suspender», abajo en el menú Inicio (si el equipo sabe)"""
        d = self.q.n()
        self.q.raton(50, 783, clic=True)
        r = self.q.espera(r'^VENTANAS: menú Inicio: la opción «Suspender» en y=(\d+) x=(\d+)', 15, d)
        if not r:
            raise Fallo('el menú Inicio no se abre (o no tiene «Suspender»)')
        m = re.search(r'y=(\d+) x=(\d+)', r[1])
        time.sleep(0.4)
        self.q.raton(int(m.group(2)), int(m.group(1)), clic=True)
        self.paso(r'^VENTANAS: suspender el equipo', 10, d, 'suspender')
        time.sleep(6)
        r = self.q.qmp('query-status')
        estado_q = r.get('return', {}).get('status', '?')
        self.q.qmp('system_wakeup')
        self.paso(r'(?i)(reanuda|de vuelta|despierta)', 60, d, 'reanudar')
        # todo en marcha y, si el USB se ha enumerado otra vez (la tableta: «se ha
        # desenchufado» y luego «se ha enchufado»), ya de vuelta. Sin esperarla, lo
        # que se manda al ratón a medias se pierde en QEMU (al reiniciarse la
        # tableta, QEMU olvida su posición: el clic llegaba en 0,0 y el menú no
        # se abría; se vio en el PC, más rápido que el servidor).
        # Lo que escribe el núcleo al volver sale a veces mezclado letra a letra
        # con una línea ESTADO (dos hilos a la vez por el puerto serie; una de
        # cada 30): vale también que Estado64 haya dicho dos líneas enteras
        # después (el sistema, en marcha); solo es un fallo si no hay ni lo uno
        # ni lo otro en 60 s
        d2 = self.q.n()
        fin = time.time() + 60
        while time.time() < fin:
            if self.q.espera(r'Suspender: todo en marcha otra vez', 0.5, d):
                break
            with self.q._cerrojo:
                ls = [l for _, l in self.q.lineas[d2:]]
            if sum(1 for l in ls if estado(l)) >= 2:
                break
        else:
            raise Fallo('reanudar del todo: ni «todo en marcha otra vez» ni Estado64 en 60 s')
        if self.q.espera(r'USB: se ha desenchufado', 2, d):
            self.q.espera(r'USB: se ha enchufado', 30, d)
        time.sleep(3)
        return estado_q


class Fallo(Exception):
    pass


# ---------------------------------------------------------------- medir
def arranca(args, sal, linea):
    os.makedirs(sal, exist_ok=True)
    img = os.path.join(sal, 'disco.img')
    prepara_imagen(args.imagen, img, linea)
    return Qemu(img, sal, args.mem, args.smp, red=not args.sinred)


def medir(args):
    sal = args.salida
    srv = Servidor(os.path.join(sal, 'web'))
    linea = f'escritorio estado={args.cada} {args.linea}'.strip()
    q = arranca(args, sal, linea)
    m = {'mem_mb': args.mem, 'smp': args.smp, 'linea': linea}
    esc = Escritorio(q, srv.puerto)
    try:
        r0 = q.espera(r'Hispa-64', 120)
        r1 = q.espera(r'^VENTANAS: en marcha', 300)
        if not r1:
            raise Fallo('el escritorio no llega')
        m['nucleo_s'] = round(r0[0], 2) if r0 else None
        m['escritorio_s'] = round(r1[0], 2)
        m['nucleo_a_escritorio_s'] = round(r1[0] - r0[0], 2) if r0 else None
        di(f'el escritorio a los {r1[0]:.1f} s (el núcleo dice algo a los {m["nucleo_s"]} s)')
        time.sleep(args.asiento)
        e = espera_estado(q)
        m['reposo'] = reposo(q, args.reposo)
        e = espera_estado(q)
        m['usada_reposo_mb'] = round(e['usada_kb'] / 1024, 1)
        m['monton_kb_reposo'] = e['monton_kb']
        m['procesos_reposo'] = procesos_de(q, e['n'])
        di(f'en reposo: {m["usada_reposo_mb"]} MB usados; QEMU {m["reposo"]["qemu_pct"]} %, ocioso {m["reposo"]["ocioso_pct"]} %')
        # Pluma y Cuentas abiertos
        d = q.n()
        esc.menu('PLUMA')
        esc.paso(r'^pluma: lista', 60, d, 'Pluma')
        time.sleep(2)
        d = q.n()
        esc.menu('CUENTAS')
        esc.paso(r'^cuentas: lista', 60, d, 'Cuentas')
        time.sleep(3)
        e = espera_estado(q)
        m['usada_oficina_mb'] = round(e['usada_kb'] / 1024, 1)
        m['procesos_oficina'] = procesos_de(q, e['n'])
        m['reposo_oficina'] = reposo(q, 20)
        di(f'con Pluma y Cuentas: {m["usada_oficina_mb"]} MB; QEMU {m["reposo_oficina"]["qemu_pct"]} %')
        esc.cierra_con_pregunta('cuentas', q.n())
        esc.cierra_con_pregunta('pluma', q.n())
        # el Navegador con la página pesada
        t = time.time()
        esc.navegador()
        m['pesada_s'] = round(time.time() - t, 1)
        time.sleep(5)
        e = espera_estado(q)
        m['usada_navegador_mb'] = round(e['usada_kb'] / 1024, 1)
        m['procesos_navegador'] = procesos_de(q, e['n'])
        m['reposo_navegador'] = reposo(q, 20)
        q.foto(os.path.join(sal, 'navegador.ppm'))
        di(f'con el Navegador en la página pesada: {m["usada_navegador_mb"]} MB; QEMU {m["reposo_navegador"]["qemu_pct"]} %')
        esc.cierra_navegador()
        time.sleep(5)
        e = espera_estado(q)
        m['usada_despues_mb'] = round(e['usada_kb'] / 1024, 1)
        m['qemu_rss_mb'] = q.rss_mb()
        m['bien'] = True
    except Fallo as x:
        m['bien'] = False
        m['fallo'] = str(x)
        di('MAL:', x)
        q.foto(os.path.join(sal, 'fallo.ppm'))
    finally:
        q.para()
        srv.para()
    with open(os.path.join(sal, 'medidas.json'), 'w') as f:
        json.dump(m, f, indent=1, ensure_ascii=False)
    print('MEDIDA ' + json.dumps(m, ensure_ascii=False))
    return 0 if m['bien'] else 1


# ---------------------------------------------------------------- aguante
def soak(args):
    sal = args.salida
    srv = Servidor(os.path.join(sal, 'web'))
    # (con «traza=senales»: el núcleo dice cómo acaba cada programa —su código y su
    # señal—; un programa del Navegador que acaba mal, o cualquiera cerrado por una
    # señal, es un fallo aunque ningún paso lo note: mal_acabados)
    linea = f'escritorio estado={args.cada} traza=senales {args.linea}'.strip()
    q = arranca(args, sal, linea)
    esc = Escritorio(q, srv.puerto)
    rnd = random.Random(args.semilla)
    res = {'mem_mb': args.mem, 'smp': args.smp, 'minutos': args.minutos, 'vueltas': [], 'fallos': []}
    fin = time.time() + args.minutos * 60
    try:
        if not q.espera(r'^VENTANAS: en marcha', 300):
            raise Fallo('el escritorio no llega')
        time.sleep(args.asiento)
        base = espera_estado(q)
        res['base'] = base
        vuelta = 0
        # (hasta la hora dicha y, si se pide, al menos tantas vueltas: el juicio
        # necesita cuatro después de la primera con la consola, la tercera)
        while time.time() < fin or vuelta < args.vueltas:
            vuelta += 1
            pasos = ['pluma', 'cuentas', 'navegador']
            if vuelta % 3 == 0:
                pasos.append('consola')
            if vuelta % 4 == 2 and not args.sins3:
                pasos.append('suspende')
            if args.solo:
                # (--solo: para perseguir un fallo de un paso; «suspende» y
                # «consola», con su cadencia de siempre si se piden)
                pasos = [x for x in pasos if x in args.solo.split(',')]
            rnd.shuffle(pasos)
            t0 = time.time()
            hecho = []
            for p in pasos:
                try:
                    if p == 'pluma':
                        esc.pluma(f'Vuelta {vuelta}: ñandú, pingüino y cigüeña.{{intro}}' * rnd.randint(1, 3), f'carta{vuelta}')
                    elif p == 'cuentas':
                        esc.cuentas(f'libro{vuelta}')
                    elif p == 'navegador':
                        esc.navegador()
                        esc.navega_mas()
                        esc.cierra_navegador()
                    elif p == 'consola':
                        esc.consola()
                    elif p == 'suspende':
                        hecho.append('qemu:' + esc.suspende())
                    hecho.append(p)
                except Fallo as x:
                    res['fallos'].append({'vuelta': vuelta, 'paso': p, 'que': str(x), 't': round(time.time() - q.t0)})
                    di(f'vuelta {vuelta}: MAL en {p}: {x}')
                    q.foto(os.path.join(sal, f'fallo-{vuelta}-{p}.ppm'))
                    if not q.vivo or q.espera(r'se ha parado|\*\*\* Hispa-64', 0.1):
                        raise
                    # (lo que quede abierto, fuera: Esc y Alt+F4; y el escritorio, si no está)
                    esc.asegura_escritorio()
                    if not esc.limpia():
                        res['fallos'].append({'vuelta': vuelta, 'paso': 'limpiar', 'que': 'queda algo abierto tras Alt+F4',
                                              't': round(time.time() - q.t0)})
            # todo cerrado: el estado (lo que queda)
            time.sleep(4)
            e = espera_estado(q, 40)
            if not e:
                raise Fallo('Estado64 no dice nada (¿colgado?)')
            pr = procesos_de(q, e['n'])
            # la hora de Hispa-64 frente a la del anfitrión (sin sus saltos: Qemu.reloj),
            # en el momento en que llegó la línea; en ms si el núcleo los da (realms)
            deriva_ms = None
            if e.get('real_ms') is not None and e.get('llegada') is not None:
                deriva_ms = round(e['real_ms'] - q.reloj(e['llegada']) * 1000)
                deriva = round(deriva_ms / 1000)
            else:
                deriva = (e['real'] - int(q.reloj())) if e.get('real') else None
            v = {'vuelta': vuelta, 'pasos': hecho, 's': round(time.time() - t0, 1), 't': round(time.time() - q.t0),
                 'usada_mb': round(e['usada_kb'] / 1024, 1), 'monton_kb': e['monton_kb'], 'monton_b': e['monton_b'],
                 'cache_mb': round(e['cache_b'] * 4 / 1024, 1),
                 'sin_cache_mb': round((e['usada_kb'] - e['cache_b'] * 4) / 1024, 1),
                 'hilos': e['hilos'], 'abiertos': e['abiertos'], 'procesos': e['procesos'], 'pilas': e['pilas'],
                 'tablas': e['tablas'], 'tablas_us': e['tablas_us'], 'tz': e['tz'], 'zona_kb': e['zona_kb'],
                 'grandes': e['grandes'], 'sitios_usados': e['sitios_usados'], 'disp_gb': e['disp_gb'],
                 'shm': e['shm'], 'unix': e['unix'], 'socks': e['socks'], 'tubos': e['tubos'], 'tmp_p': e['tmp_p'],
                 'hora_deriva_s': deriva, 'hora_deriva_ms': deriva_ms, 'anfitrion_desajuste_ms': q.desajuste_ms(),
                 'qemu_rss_mb': q.rss_mb(),
                 'programas': {k: [(x[1], x[2], x[3]) for x in v] for k, v in pr.items()}}
            res['vueltas'].append(v)
            di(f'vuelta {vuelta} ({v["s"]} s, {"+".join(hecho)}): {v["usada_mb"]} MB ({v["cache_mb"]} de la caché), montón {v["monton_kb"]} KB/{v["monton_b"]} b, '
               f'hilos {v["hilos"]}, abiertos {v["abiertos"]}, procesos {v["procesos"]}, shm {v["shm"]}, '
               + (f'hora {deriva_ms:+d} ms; ' if deriva_ms is not None else f'hora {deriva:+d} s; ') +
               f'tablas {v["tablas"]} {v["tz"]}, zona {v["zona_kb"] // 1024} MB ({v["grandes"]} grandes, {v["sitios_usados"]} en sitios usados), disp {v["disp_gb"]} G')
            with open(os.path.join(sal, 'aguante.json'), 'w') as f:
                json.dump(res, f, indent=1, ensure_ascii=False)
    except Fallo as x:
        res['fallos'].append({'vuelta': -1, 'paso': 'todo', 'que': str(x), 't': round(time.time() - q.t0)})
        di('MAL:', x)
    finally:
        q.foto(os.path.join(sal, 'final.ppm'))
        q.para()
        srv.para()
    for t, que in mal_acabados(q.texto()):
        res['fallos'].append({'vuelta': 0, 'paso': 'programa', 'que': que, 't': round(t)})
        di('MAL:', que)
    e = ultimo_estado(q)
    res['desdichas'] = e.get('desdichas') if e else None
    juicio(res)
    with open(os.path.join(sal, 'aguante.json'), 'w') as f:
        json.dump(res, f, indent=1, ensure_ascii=False)
    print(('AGUANTE bien ' if res['bien'] else 'AGUANTE MAL ') + json.dumps(res['resumen'], ensure_ascii=False))
    return 0 if res['bien'] else 1


R_ACABA = re.compile(r'^\[señales\] acaba (\S+) \((\d+), de \d+; el hilo \d+\): código (\d+), señal (\d+)(, en la llamada .*)?$')
DEL_NAVEGADOR = ('NAVEGADOR', 'HUB', 'WEBCONTENT', 'REQUESTSERVER', 'IMAGEDECODER', 'COMPOSITOR', 'SYSTEMPROBE')


def mal_acabados(lineas):
    """(con «traza=senales») los programas que no acaban como deben: cualquiera
    cerrado por una señal, y los del Navegador con un código que no es 0 (el
    127 de un HUB es normal: un hijo de posix_spawn cuyo execve no encuentra
    una de las rutas que Ladybird prueba para cada ayudante). Así se ve el
    Navegador que «se cierra solo»: el Hub acababa con el código 1 sin decir
    nada (sección 53)."""
    r = []
    for t, l in lineas:
        m = R_ACABA.match(l)
        if not m:
            continue
        nombre, pid, cod, sen = m.group(1), m.group(2), int(m.group(3)), int(m.group(4))
        if sen != 0:
            r.append((t, f'{nombre} ({pid}) acaba cerrado por la señal {sen}'))
        elif cod != 0 and nombre in DEL_NAVEGADOR and not (nombre == 'HUB' and cod == 127):
            r.append((t, f'{nombre} ({pid}) acaba con el código {cod}'))
    return r


def pendiente(xs, ys):
    """la pendiente de la recta de mínimos cuadrados"""
    n = len(xs)
    if n < 2:
        return 0.0
    mx, my = sum(xs) / n, sum(ys) / n
    sxx = sum((x - mx) ** 2 for x in xs)
    return sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sxx if sxx else 0.0


def juicio(res):
    """¿hay fugas? (con lo de la primera vuelta fuera: cachés que se llenan una vez)"""
    # (desde la vuelta de después de la primera con la consola: desde entonces
    # el escritorio es hijo del intérprete, uno más de los procesos y los
    # hilos, y no una fuga; si no la hay, sin la primera: lo que se llena una vez)
    vs = res['vueltas'][1:]
    for i, v in enumerate(res['vueltas']):
        if 'consola' in v['pasos']:
            if len(res['vueltas']) - i - 1 >= 4:
                vs = res['vueltas'][i + 1:]
            break
    r = {'vueltas': len(res['vueltas']), 'fallos': len(res['fallos'])}
    if res.get('desdichas') is not None:
        # (las veces que una espera habría contestado «no hay señal» después de «sí»:
        # la carrera del Navegador que se cerraba solo, ya sin efecto)
        r['desdichas'] = res['desdichas']
    malo = []
    if len(vs) >= 4:
        xs = [v['t'] / 3600 for v in vs]
        # (la memoria, sin la caché de bloques: crece con lo que se lee y se guarda, hasta su tope)
        for k, lim in (('sin_cache_mb', 8.0), ('monton_kb', 512.0), ('hilos', 1.0), ('abiertos', 2.0), ('procesos', 0.5),
                       ('shm', 0.5), ('unix', 0.5), ('socks', 0.5), ('tubos', 0.5), ('pilas', 1.0),
                       # las tablas de páginas del núcleo (4 KB cada una) y la zona de los
                       # grandes del montón (y la de los dispositivos, de GB en GB): con el
                       # mismo uso una vuelta tras otra, no crecen (la fuga de la 0.13.2:
                       # 7.000 tablas por hora, y la zona, 14 GB por hora)
                       ('tablas', 64.0), ('zona_kb', 32768.0), ('disp_gb', 0.5)):
            p = pendiente(xs, [v[k] for v in vs])
            r[k + '_por_hora'] = round(p, 2)
            r[k] = (vs[0][k], vs[-1][k])
            if p > lim and vs[-1][k] > vs[0][k]:
                # (la memoria baila unos MB de una vuelta a otra —lo que aún no ha
                # devuelto el navegador al medir—: en una corrida de minutos la
                # recta sola no dice nada; además, que el último tercio esté de
                # media 4 MB por encima del primero)
                if k == 'sin_cache_mb':
                    t3 = max(1, len(vs) // 3)
                    ys = [v[k] for v in vs]
                    if sum(ys[-t3:]) / t3 - sum(ys[:t3]) / t3 <= 4.0:
                        continue
                malo.append(f'{k} sube {p:.1f}/h')
        # la hora, en ms si el núcleo los da (0.14.1): que no se vaya más de 2 s en
        # toda la prueba, con sus suspensiones (antes, hasta 1 s en cada una: 6 s
        # en 34). Lo fino (150 ms de una suspensión a otra) lo mira horas3.py:
        # aquí, con el equipo despierto, el reloj del invitado va con el TSC como
        # lo cuenta el anfitrión, y en el ThinkPad E14 (WSL2) eso se separa del
        # reloj del anfitrión 1 ms por segundo o más (al suspender, vuelve)
        dms = [v.get('hora_deriva_ms') for v in vs]
        der = [v['hora_deriva_s'] for v in vs if v['hora_deriva_s'] is not None]
        if dms and all(x is not None for x in dms):
            r['hora_deriva_ms'] = (min(dms), max(dms))
            # (lo que el propio anfitrión se separa de sí mismo —su reloj crudo del
            # corregido— no es de Hispa-64: se suma al margen. La prueba fina de la
            # hora al suspender es horas3.py)
            des = [abs(v.get('anfitrion_desajuste_ms') or 0) for v in vs]
            r['anfitrion_desajuste_ms'] = max(des) - min(des)
            if max(dms) - min(dms) > 2000 + r['anfitrion_desajuste_ms']:
                malo.append(f'la hora se va {max(dms) - min(dms)} ms (el anfitrión, {r["anfitrion_desajuste_ms"]} ms)')
        elif der:
            r['hora_deriva_s'] = (min(der), max(der))
            if max(der) - min(der) > 2:
                malo.append(f'la hora se va {max(der) - min(der)} s')
    if res['fallos']:
        malo.append(f'{len(res["fallos"])} pasos mal')
    r['malo'] = malo
    res['resumen'] = r
    res['bien'] = not malo and len(res['vueltas']) > 0


# ---------------------------------------------------------------- U2
def u2(args):
    """[estable, U2] desde el intérprete: VENTANAS con NOTAS y MVENTANAS (el
    «malo»: mira los huecos del bloque común y los búferes de los demás)"""
    sal = args.salida
    q = arranca(args, sal, f'estado={args.cada} {args.linea}'.strip())
    r = {'bien': False}
    try:
        if not q.espera(r'^/[^ ]*> ', 240):
            raise Fallo('el intérprete no llega')
        time.sleep(2)
        d = q.n()
        q.teclas('VENTANAS NOTAS MVENTANAS=6{intro}')
        if not q.espera(r'^VENTANAS: ventana nueva «Notas', 60, d):
            raise Fallo('NOTAS no abre su ventana')
        x = q.espera(r'^MVENTANAS: ', 60, d)
        if not x:
            raise Fallo('MVENTANAS no dice nada')
        r['dice'] = x[1]
        r['notas'] = q.espera(r'^VENTANAS: ventana nueva «Notas', 1, d)[1]
        r['bien'] = ('huecos de otros en lo común: 0;' in x[1] and 'búferes de otros abiertos: 0;' in x[1]
                     and '(por su socket: solo suya)' in r['notas'])
    except Fallo as e:
        r['fallo'] = str(e)
    finally:
        q.para()
    print(('U2 bien ' if r['bien'] else 'U2 MAL ') + json.dumps(r, ensure_ascii=False))
    return 0 if r['bien'] else 1


def main():
    a = argparse.ArgumentParser(description='Hispa-64: medidas y prueba de aguante')
    a.add_argument('modo', choices=('medir', 'soak', 'u2'))
    a.add_argument('imagen')
    a.add_argument('salida')
    a.add_argument('--mem', type=int, default=2048)
    a.add_argument('--smp', type=int, default=4)
    a.add_argument('--linea', default='')
    a.add_argument('--cada', type=int, default=5, help='estado=N (s)')
    a.add_argument('--asiento', type=float, default=20, help='s de espera tras el escritorio')
    a.add_argument('--reposo', type=float, default=60, help='s midiendo el reposo')
    a.add_argument('--minutos', type=float, default=20)
    a.add_argument('--vueltas', type=int, default=0, help='al menos tantas vueltas, aunque pase el tiempo')
    a.add_argument('--semilla', type=int, default=1)
    a.add_argument('--sinred', action='store_true')
    a.add_argument('--sins3', action='store_true')
    a.add_argument('--solo', default='', help='soak: solo estos pasos (pluma,cuentas,navegador,consola,suspende)')
    args = a.parse_args()
    global CADA
    CADA = args.cada
    os.makedirs(args.salida, exist_ok=True)
    return {'medir': medir, 'soak': soak, 'u2': u2}[args.modo](args)


if __name__ == '__main__':
    sys.exit(main())
