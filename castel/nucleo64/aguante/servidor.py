#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/aguante/servidor.py - Hispa-Servidor, fase 0 (docs/64/SERVIDOR.md):
# la prueba de aguante del servidor. Arranca Hispa-64 con «servidor» por
# multiboot (con la casa en un NVMe, como pruebas_servidor.sh) y lo deja
# HORAS en marcha, con uso de servidor desde el anfitrión:
#   - cada pocos segundos, algo por SSH (SERVICIO, SERVICIO registro, MSERV
#     hora) o un eco de 100 KB por el puerto 7000 (MSERV tcp, abierto en el
#     cortafuegos);
#   - un servicio que se cae cada 3 minutos (y el gestor lo vuelve a arrancar);
#   - cada 10 minutos, SERVICIO reinicia eco; cada 5, una entrada con una llave
#     que no vale (sin llegar al veto: --veta 20/60);
#   - la hora: un SNTP del anfitrión (sin desfase): HORAD la mantiene.
# El núcleo dice su estado cada --cada s (estado=N: ESTADO y ESTADO-P). Al
# final, la recta por hora de cada cosa (sin los primeros 10 minutos: lo que
# se llena una vez) con su límite, la del gestor (SERVICIO) y la de SSHD (su
# memoria y sus descriptores), los fallos de SSH y lo que se va la hora del
# anfitrión. «AGUANTE-SERVIDOR bien|MAL» y servidor.json.
#   servidor.py T SALIDA [--horas H] [--cada S] [--smp N] [--mem MB]
# (T: la carpeta con HISPA64.BIN, HISPA64.SIM y prog/, la de la batería.)
# Todo lo que arranca, en su propio grupo de procesos; al acabar, fuera.
import argparse
import json
import os
import random
import re
import shutil
import signal
import socket
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import aguante as A  # noqa: E402  (estado, pendiente)

N64 = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GRUPOS = []


def di(*a):
    print(time.strftime('%H:%M:%S'), *a, flush=True)


def lanza(args, salida):
    p = subprocess.Popen(args, stdout=open(salida, 'wb'), stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
    GRUPOS.append(p.pid)
    return p


def para_todo():
    for g in GRUPOS:
        if g > 1:
            try:
                os.killpg(g, signal.SIGTERM)
            except OSError:
                pass


def haz_casa(q, prog, pn):
    d = os.path.join(q, 'disco.img')
    with open(d, 'wb') as f:
        f.truncate(256 << 20)
    subprocess.run(['sgdisk', '-n', '1:2048:0', '-t', '1:0700', '-c', '1:CASA', d], check=True, stdout=subprocess.DEVNULL)
    info = subprocess.run(['sgdisk', '-i', '1', d], check=True, capture_output=True, text=True).stdout
    ini = int(re.search(r'First sector: (\d+)', info).group(1))
    fin = int(re.search(r'Last sector: (\d+)', info).group(1))
    part = os.path.join(q, 'casa.part')
    if os.path.exists(part):
        os.remove(part)
    subprocess.run(['mkfs.fat', '-F', '32', '-s', '1', '-R', '32832', '-n', 'CASA', '-C', part, str((fin - ini + 1) // 2)], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([sys.executable, '-I', os.path.join(N64, 'programas', 'hazcasa.py'), part], check=True, stdout=subprocess.DEVNULL)
    c = os.path.join(q, 'c')
    shutil.rmtree(c, ignore_errors=True)
    os.makedirs(os.path.join(c, '.hispa', 'servicios'))
    os.makedirs(os.path.join(c, '.ssh'))
    subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', os.path.join(q, 'k'), '-C', 'aguante'], check=True)
    subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', os.path.join(q, 'mala'), '-C', 'mala'], check=True)
    shutil.copy(os.path.join(q, 'k.pub'), os.path.join(c, '.ssh', 'authorized_keys'))
    srv = os.path.join(c, '.hispa', 'servicios')

    def pon(nombre, texto):
        with open(os.path.join(srv, nombre + '.servicio'), 'w') as f:
            f.write(texto)
    pon('eco', 'descripcion=El eco\norden=MSERV eco 5 hola\nusuario=web\n')
    pon('caedor', 'descripcion=Se cae cada 3 minutos\norden=MSERV dura 180 1\nreinicio=siempre\nintentos=0\nespera=2\n')
    pon('eco7000', 'orden=MSERV tcp 7000\nusuario=nadie\n')
    pon('sshd', 'orden=SSHD --servicio --veta 20/60 --por-minuto 200\nnecesita=cortafuegos\nreinicio=siempre\nmatar=proceso\n')
    with open(os.path.join(c, '.hispa', 'hora.txt'), 'w') as f:
        f.write(f'servidores=10.0.2.2\npuerto={pn}\nsondeo_min=64\nsondeo_max=1024\n')
    with open(os.path.join(c, '.hispa', 'seguridad.txt'), 'w') as f:
        f.write('cf_abrir=7000/tcp:todos\n')
    subprocess.run(['mcopy', '-s', '-i', part, '.hispa', '.ssh', '::/'], check=True, cwd=c)
    subprocess.run(['dd', f'if={part}', f'of={d}', 'bs=512', f'seek={ini}', 'conv=notrunc', 'status=none'], check=True)
    return d


class Serie:
    """lo que dice el puerto serie, por líneas (con la hora del anfitrión)"""
    def __init__(self, ruta):
        self.ruta = ruta
        self.pos = 0
        self.resto = b''
        self.lineas = []

    def lee(self):
        try:
            with open(self.ruta, 'rb') as f:
                f.seek(self.pos)
                b = f.read()
        except OSError:
            return
        self.pos += len(b)
        b = self.resto + b
        *ls, self.resto = b.split(b'\n')
        t = time.time()
        for l in ls:
            self.lineas.append((t, l.decode('cp437', 'replace').rstrip('\r')))

    def busca(self, patron):
        r = re.compile(patron)
        return any(r.search(l) for _, l in self.lineas)


def main():
    a = argparse.ArgumentParser(description='Hispa-Servidor: la prueba de aguante')
    a.add_argument('t')
    a.add_argument('salida')
    a.add_argument('--horas', type=float, default=3)
    a.add_argument('--cada', type=int, default=60)
    a.add_argument('--smp', type=int, default=2)
    a.add_argument('--mem', type=int, default=1024)
    a.add_argument('--semilla', type=int, default=1)
    args = a.parse_args()
    random.seed(args.semilla)
    q = os.path.abspath(args.salida)
    os.makedirs(q, exist_ok=True)
    t_dir = os.path.abspath(args.t)
    prog = os.path.join(t_dir, 'prog')
    res = {'horas': args.horas, 'cada': args.cada, 'fallos': [], 'acciones': {}, 'hora': []}
    try:
        ntp_txt = os.path.join(q, 'ntp.txt')
        lanza([sys.executable, '-I', os.path.join(N64, 'programas', 'red', 'servidores.py'), 'ntp', '0', '0'], ntp_txt)
        pn = None
        for _ in range(50):
            time.sleep(0.2)
            m = re.search(r'^listo (\d+)', open(ntp_txt).read(), re.M) if os.path.exists(ntp_txt) else None
            if m:
                pn = int(m.group(1))
                break
        if not pn:
            di('MAL: el SNTP del anfitrión no arranca')
            return 2
        disco = haz_casa(q, prog, pn)
        p22 = 20000 + random.randrange(20000)
        p70 = p22 + 1
        mods = ','.join([os.path.join(t_dir, 'HISPA64.SIM')] + [os.path.join(prog, p) for p in ('SERVICIO', 'HORAD', 'MSERV', 'SSHD', 'SEGURIDAD', 'ORDENES', 'ENTRAR')])
        serie = os.path.join(q, 'serie.txt')
        kvm = ['-enable-kvm', '-cpu', 'host'] if os.access('/dev/kvm', os.W_OK) else []
        limite = int(args.horas * 3600) + 900
        qp = lanza(['timeout', str(limite), 'qemu-system-x86_64'] + kvm + ['-smp', str(args.smp), '-m', str(args.mem),
                   '-kernel', os.path.join(t_dir, 'HISPA64.BIN'), '-initrd', mods,
                   '-append', f'servidor rapido casa=nvme0p1 estado={args.cada}', '-display', 'none', '-serial', f'file:{serie}',
                   '-monitor', 'none', '-machine', 'q35', '-rtc', 'base=utc',
                   '-drive', f'file={disco},if=none,id=n0,format=raw', '-device', 'nvme,drive=n0,serial=casa',
                   '-nic', f'user,model=e1000,hostfwd=tcp:127.0.0.1:{p22}-:22,hostfwd=tcp:127.0.0.1:{p70}-:7000'], os.path.join(q, 'qemu.txt'))
        s = Serie(serie)
        so = ['-o', 'StrictHostKeyChecking=accept-new', '-o', f'UserKnownHostsFile={q}/kh', '-o', 'ConnectTimeout=20', '-o', 'BatchMode=yes',
              '-o', 'PasswordAuthentication=no', '-p', str(p22)]

        def ssh(orden, llave='k', plazo=60):
            try:
                r = subprocess.run(['ssh'] + so + ['-i', os.path.join(q, llave), 'root@127.0.0.1', orden], capture_output=True, text=True, timeout=plazo)
                return r.returncode, r.stdout
            except subprocess.TimeoutExpired:
                return -1, ''

        def eco7000():
            d = os.urandom(100 * 1024)
            try:
                c = socket.create_connection(('127.0.0.1', p70), timeout=20)
                c.settimeout(20)
                c.sendall(d)
                c.shutdown(socket.SHUT_WR)
                r = b''
                while True:
                    x = c.recv(65536)
                    if not x:
                        break
                    r += x
                c.close()
                return 0 if r == d else 1
            except OSError:
                return -1

        t0 = time.time()
        while time.time() - t0 < 300:
            s.lee()
            if s.busca(r'«sshd» arranca') and s.busca(r'«eco7000» arranca'):
                break
            if qp.poll() is not None:
                break
            time.sleep(1)
        time.sleep(3)
        if ssh('SERVICIO')[0] != 0:
            di('MAL: no se llega por SSH al servidor')
            res['fallos'].append((0, 'no se llega por SSH al empezar'))
        di(f'en marcha; {args.horas} h de aguante (estado cada {args.cada} s)')
        t_ini = time.time()
        fin = t_ini + args.horas * 3600
        prox_reinicia = t_ini + 600
        prox_mala = t_ini + 300
        prox_hora = t_ini + 60
        n = 0
        while time.time() < fin and qp.poll() is None:
            ahora = time.time()
            if ahora >= prox_reinicia:
                acc, (c, _) = 'reinicia', ssh('SERVICIO reinicia eco')
                prox_reinicia += 600
            elif ahora >= prox_mala:
                acc, (c, _) = 'mala', ssh('true', llave='mala')
                c = 0 if c != 0 else 1          # (tiene que NO entrar)
                prox_mala += 300
            elif ahora >= prox_hora:
                c, o = ssh('MSERV hora')
                m = re.search(r'hora: (\d+)\.(\d+)', o)
                if m:
                    d = (int(m.group(1)) + int(m.group(2)) / 1e9) - time.time()
                    res['hora'].append((round(time.time() - t_ini), round(d * 1000)))
                acc = 'hora'
                prox_hora += 60
            else:
                acc = random.choice(('estado', 'registro', 'eco7000'))
                if acc == 'estado':
                    c, o = ssh('SERVICIO')
                    if c == 0 and 'FALLIDO' in o:
                        res['fallos'].append((round(time.time() - t_ini), 'un servicio FALLIDO: ' + ' '.join(o.split())[:200]))
                elif acc == 'registro':
                    c, _ = ssh('SERVICIO registro eco 5')
                else:
                    c = eco7000()
            res['acciones'][acc] = res['acciones'].get(acc, 0) + 1
            if c != 0:
                res['fallos'].append((round(time.time() - t_ini), f'{acc}: {c}'))
            n += 1
            if n % 200 == 0:
                s.lee()
                di(f'{n} acciones, {len(res["fallos"])} fallos, {round((time.time() - t_ini) / 60)} min')
            time.sleep(random.uniform(2, 6))
        # apagar en orden
        ssh('SERVICIO apagar')
        for _ in range(240):
            if qp.poll() is not None:
                break
            time.sleep(0.5)
        s.lee()
    finally:
        para_todo()
    # ---- el juicio ----
    est = []
    procs = {}
    for t, l in s.lineas:
        e = A.estado(l)
        if e:
            est.append(e)
            continue
        m = A.R_ESTP.match(l)
        if m:
            procs.setdefault(m.group(3), []).append((int(m.group(1)), int(m.group(4)), int(m.group(5)), int(m.group(6))))
    res['estados'] = len(est)
    malo = []
    if len(est) >= 6:
        t_min = est[0]['t']
        vs = [e for e in est if e['t'] - t_min >= 600] or est
        xs = [(e['t'] - t_min) / 3600 for e in vs]
        rs = {}
        for k, lim in (('sin_cache_mb', 8.0), ('monton_kb', 512.0), ('hilos', 1.0), ('abiertos', 2.0), ('procesos', 0.5),
                       ('unix', 0.5), ('socks', 0.5), ('tubos', 0.5), ('pilas', 1.0), ('tablas', 64.0)):
            ys = [((e['usada_kb'] - e['cache_b'] * 4) / 1024) if k == 'sin_cache_mb' else e[k] for e in vs]
            p = A.pendiente(xs, ys)
            rs[k] = {'por_hora': round(p, 2), 'de': ys[0], 'a': ys[-1]}
            if p > lim and ys[-1] > ys[0] and len(vs) >= 6:
                malo.append(f'{k} sube {p:.1f}/h ({ys[0]} → {ys[-1]})')
        res['rectas'] = rs
        # el gestor y SSHD: su memoria y sus descriptores
        for nom in ('SERVICIO', 'SSHD', 'HORAD'):
            v = procs.get(nom)
            if not v or len(v) < 6:
                continue
            # (de cada vuelta, la suma de los de ese nombre: SSHD tiene hijos por conexión)
            por_n = {}
            for nn, rss, hil, fds in v:
                a_ = por_n.setdefault(nn, [0, 0])
                a_[0] = max(a_[0], rss)
                a_[1] = max(a_[1], fds)
            ns = sorted(por_n)
            # (sin lo del principio, como arriba: los registros y las tuberías se abren una vez)
            ini = min(600, (ns[-1] - ns[0]) * args.cada / 3)
            ns = [nn for nn in ns if (nn - ns[0]) * args.cada >= ini] or ns
            x2 = [(nn - ns[0]) * args.cada / 3600 for nn in ns]
            for i, (k, lim) in enumerate((('rss_kb', 256.0), ('fds', 1.0))):
                ys = [por_n[nn][i] for nn in ns]
                p = A.pendiente(x2, ys)
                rs[f'{nom}_{k}'] = {'por_hora': round(p, 2), 'de': ys[0], 'a': ys[-1]}
                if p > lim and ys[-1] > ys[0] and len(ns) >= 12:
                    malo.append(f'{nom}: {k} sube {p:.1f}/h')
    else:
        malo.append(f'pocas líneas ESTADO ({len(est)})')
    if res['hora']:
        ds = [d for _, d in res['hora'][3:]] or [d for _, d in res['hora']]
        res['hora_ms'] = (min(ds), max(ds))
        if max(abs(min(ds)), abs(max(ds))) > 1000:
            malo.append(f'la hora se va de la del anfitrión hasta {max(abs(min(ds)), abs(max(ds)))} ms')
    nacc = sum(res['acciones'].values())
    if len(res['fallos']) > max(3, nacc // 200):
        malo.append(f'{len(res["fallos"])} fallos en {nacc} acciones')
    v = '\n'.join(l for _, l in s.lineas)
    for pat, que in ((r'\*\*\* Hispa-64 se ha parado', 'el núcleo se ha parado'), (r'5 caídas en 10 minutos', 'el gestor, caído 5 veces')):
        if re.search(pat, v):
            malo.append(que)
    if not re.search(r'^Servidor: el gestor de servicios ha acabado \(código 0', v, re.M):
        malo.append('el gestor no ha acabado bien al apagar')
    if not re.search(r'^Casa: cerrada bien', v, re.M):
        malo.append('la casa no se ha cerrado bien')
    res['malo'] = malo
    res['bien'] = not malo
    with open(os.path.join(q, 'servidor.json'), 'w') as f:
        json.dump(res, f, ensure_ascii=False, indent=1)
    di(f'acciones: {res["acciones"]}; fallos: {len(res["fallos"])}; ESTADO: {res["estados"]}; la hora: {res.get("hora_ms")} ms')
    for k, r in sorted(res.get('rectas', {}).items()):
        di(f'  {k}: {r["de"]} → {r["a"]} ({r["por_hora"]}/h)')
    print('AGUANTE-SERVIDOR ' + ('bien' if res['bien'] else 'MAL: ' + '; '.join(malo)), flush=True)
    return 0 if res['bien'] else 1


if __name__ == '__main__':
    sys.exit(main())
