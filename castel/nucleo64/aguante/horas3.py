#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/aguante/horas3.py - Hispa-64: que la hora no se vaya al suspender
# (docs/64/HISPA-64.md, sección 53). En QEMU con KVM, por UEFI (OVMF), q35 con
# S3: el núcleo con «prueba=horas3 horas3=N» se suspende N veces seguidas y
# dice su hora real (en ms) antes de dormir y al volver; aquí se le despierta
# cada vez al cabo de un rato distinto (de 0,3 a 7,9 s: que la fase del
# segundo del CMOS no se repita) y se compara lo que dice con el reloj
# monótono del anfitrión.
#
#   horas3.py IMAGEN SALIDA [--veces N] [--linea "..."] [--smp N] [--limite MS]
#
# IMAGEN: una de «imagen.sh SALIDA prueba ...» (se copia y se le cambia la
# línea). El reloj de tiempo real de QEMU va con «clock=rt» (el monótono del
# anfitrión): así el CMOS del invitado no sigue los saltos de la hora del
# anfitrión (WSL2 la cambia de golpe a veces) y la medida solo ve lo de
# Hispa-64.
# Dice una línea por vuelta y al final «HORAS3 bien|MAL {json}»: bien si de una
# vuelta a la siguiente (la hora al volver, ya justa, frente al anfitrión) no
# se va más de --limite ms (150) y de la primera a la última tampoco. «se va»
# es de antes de dormir a después: lleva también lo que el reloj del invitado
# se haya separado del CMOS mientras estaba despierto (en el ThinkPad E14, con
# WSL2, el TSC del anfitrión va un 0,36 % lento respecto a su reloj corregido,
# y con él el reloj de cualquier invitado de KVM: 3,6 ms por segundo; al
# volver de suspender, Hispa-64 lo deja otra vez con el CMOS).
# Con «--linea hora=vieja» (como antes de la 0.14.1: sumar los segundos
# enteros del CMOS) se ve el fallo: hasta 1 s cada vez.
import argparse
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
import aguante  # noqa: E402  (prepara_imagen)

RATOS = (0.3, 1.1, 2.6, 5.7, 0.8, 3.3, 6.2, 1.9, 4.4, 0.5, 7.9, 2.2)


class Qmp:
    def __init__(self, ruta):
        for _ in range(100):
            try:
                s = socket.socket(socket.AF_UNIX)
                s.connect(ruta)
                break
            except OSError:
                time.sleep(0.1)
        self.f = s.makefile('rw')
        self.f.readline()
        self.orden('qmp_capabilities')

    def orden(self, o):
        self.f.write(json.dumps({'execute': o}) + '\n')
        self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if 'return' in r or 'error' in r:
                return r


def main():
    a = argparse.ArgumentParser(description='Hispa-64: la hora al suspender')
    a.add_argument('imagen')
    a.add_argument('salida')
    a.add_argument('--veces', type=int, default=8)
    a.add_argument('--linea', default='')
    a.add_argument('--smp', type=int, default=4)
    a.add_argument('--limite', type=int, default=150, help='ms')
    args = a.parse_args()
    sal = args.salida
    os.makedirs(sal, exist_ok=True)
    img = os.path.join(sal, 'disco.img')
    aguante.prepara_imagen(args.imagen, img, f'sinred prueba=horas3 horas3={args.veces} hora=traza apagar {args.linea}'.strip())
    serie = os.path.join(sal, 'serie.txt')
    qmps = os.path.join(sal, 'qmp.sock')
    for f in (serie, qmps):
        if os.path.exists(f):
            os.unlink(f)
    vars_ = os.path.join(sal, 'vars.fd')
    shutil.copy(aguante.OVMF_V, vars_)
    q = ['qemu-system-x86_64', '-machine', 'q35', '-global', 'ICH9-LPC.disable_s3=0', '-m', '1024', '-smp', str(args.smp),
         '-drive', f'if=pflash,format=raw,readonly=on,file={aguante.OVMF_C}', '-drive', f'if=pflash,format=raw,file={vars_}',
         '-drive', f'file={img},format=raw,if=none,id=d0', '-device', 'ide-hd,drive=d0,bus=ide.0',
         '-device', 'qemu-xhci,id=xhci', '-device', 'usb-kbd,bus=xhci.0', '-device', 'usb-tablet,bus=xhci.0',
         '-display', 'none', '-serial', f'file:{serie}', '-qmp', f'unix:{qmps},server,nowait', '-no-reboot', '-nic', 'none',
         '-rtc', 'base=localtime,clock=rt']
    if os.path.exists('/dev/kvm'):
        q[1:1] = ['-enable-kvm', '-cpu', 'host']
    p = subprocess.Popen(q, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    qmp = Qmp(qmps)
    r_antes = re.compile(r'HORA-S3 (\d+) antes: (\d+) ms')
    r_vuelta = re.compile(r'HORA-S3 (\d+) de vuelta: (\d+) ms(.*)$')
    r_borde = re.compile(r'Hora: el borde .*ahora, (\d+) ms de 1970')
    antes, vueltas, sin_borde, bordes = {}, [], 0, []
    pos, resto, fin, acabado = 0, b'', time.monotonic() + 120 + args.veces * 40, False
    while time.monotonic() < fin and not acabado:
        try:
            with open(serie, 'rb') as f:
                f.seek(pos)
                b = f.read()
        except FileNotFoundError:
            b = b''
        ahora = time.monotonic()
        if not b:
            if p.poll() is not None:
                break
            time.sleep(0.002)
            continue
        pos += len(b)
        partes = (resto + b).split(b'\n')
        resto = partes.pop()
        for l in partes:
            l = l.decode('cp437', 'replace').replace('\r', '')
            m = r_antes.search(l)
            if m:
                antes[int(m.group(1))] = int(m.group(2)) - ahora * 1000
                continue
            m = r_borde.search(l)
            if m:
                # (lo que dice el hilo «hora» al dejar justa la hora: va con el CMOS;
                # frente al anfitrión, lo que se va el reloj de QEMU —nada— y lo que
                # tarda la línea)
                bordes.append(round(int(m.group(1)) - ahora * 1000))
            m = r_vuelta.search(l)
            if m:
                i = int(m.group(1))
                d = int(m.group(2)) - ahora * 1000
                if not vueltas:
                    d0 = d
                if 'sin el borde' in m.group(3):
                    sin_borde += 1
                v = {'vuelta': i, 'dormido_s': RATOS[(i - 1) % len(RATOS)], 'se_va_ms': round(d - antes.get(i, d)),
                     'desde_la_primera_ms': round(d - d0)}
                vueltas.append(v)
                print(f'vuelta {i}: {v["dormido_s"]} s dormido; la hora se va {v["se_va_ms"]:+d} ms '
                      f'(desde la primera vuelta, {v["desde_la_primera_ms"]:+d} ms){m.group(3)}', flush=True)
                continue
            if 'Suspender: a dormir' in l:
                i = len(vueltas)
                t = time.monotonic() + 30
                while time.monotonic() < t and qmp.orden('query-status').get('return', {}).get('status') != 'suspended':
                    time.sleep(0.02)
                time.sleep(RATOS[i % len(RATOS)])
                qmp.orden('system_wakeup')
            elif 'HORA-S3 fin' in l:
                acabado = True
    # en total: lo que se ha ido la hora de la primera vuelta a la última (con lo
    # despierto entre medias), frente al anfitrión
    total = vueltas[-1]['desde_la_primera_ms'] if vueltas else None
    try:
        p.wait(60 if acabado else 1)
    except subprocess.TimeoutExpired:
        p.kill()
        p.wait()
    dl = [v['desde_la_primera_ms'] for v in vueltas]
    peor = max((abs(b - a) for a, b in zip(dl, dl[1:])), default=None)
    bien = (acabado and len(vueltas) == args.veces and sin_borde == 0 and peor is not None and peor <= args.limite
            and abs(total) <= args.limite)
    r = {'veces': len(vueltas), 'peor_ms': peor, 'total_ms': total, 'sin_borde': sin_borde, 'limite_ms': args.limite,
         'se_va_ms': [v['se_va_ms'] for v in vueltas], 'desde_la_primera_ms': [v['desde_la_primera_ms'] for v in vueltas],
         'bordes_ms': [x - bordes[0] for x in bordes]}
    with open(os.path.join(sal, 'horas3.json'), 'w') as f:
        json.dump(r, f)
    print(('HORAS3 bien ' if bien else 'HORAS3 MAL ') + json.dumps(r), flush=True)
    return 0 if bien else 1


if __name__ == '__main__':
    sys.exit(main())
