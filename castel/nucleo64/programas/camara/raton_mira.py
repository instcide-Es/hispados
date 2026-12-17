#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/camara/raton_mira.py MONITOR.sock CARPETA SEGUNDOS - para
# las pruebas de la cámara de Hispa-64 (capturas_camara64.sh): ¿se queda
# parado el escritorio mientras se graba vídeo? Mueve el ratón de QEMU (un
# ratón USB: «mouse_move» por el monitor) arriba y abajo por la izquierda de
# la pantalla durante SEGUNDOS y hace un pantallazo cada 0,4 s (en CARPETA,
# pNNN.ppm). Al final dice en cuántos el puntero se había movido (lo que
# cambia en la tira de 60 puntos de la izquierda, donde no hay ventana) y
# la parada más larga:
#   ratón: N pantallazos; el puntero se ha movido en M y estaba parado en P; la parada más larga, S s
import socket, sys, time, os
mon, carpeta, seg = sys.argv[1], sys.argv[2], float(sys.argv[3])
def orden(o, espera=0.0):
    s = socket.socket(socket.AF_UNIX)
    s.connect(mon)
    s.settimeout(3)
    b = b''
    try:
        while b'(qemu)' not in b:
            b += s.recv(4096)
        s.sendall(o.encode() + b'\n')
        b = b''
        t = time.time()
        while b.count(b'(qemu)') < 1 and time.time() - t < 5:
            b += s.recv(4096)
    except OSError:
        pass
    s.close()
# a la izquierda del todo y arriba
for _ in range(12):
    orden('mouse_move -200 -200')
orden('mouse_move 25 60')
t0 = time.time()
k, sentido, y, fotos = 0, 1, 0, []
sig = t0
while time.time() - t0 < seg:
    orden('mouse_move 0 %d' % (12 * sentido))
    y += 12 * sentido
    if y > 500 or y < 0:
        sentido = -sentido
    if time.time() >= sig:
        f = os.path.join(carpeta, 'p%03d.ppm' % k)
        orden('screendump ' + f)
        fotos.append((time.time() - t0, f))
        k += 1
        sig += 0.4
    time.sleep(0.03)
def tira(f):
    d = open(f, 'rb').read()
    # P6 ancho alto 255
    p = d.split(b'\n', 3)
    an, al = [int(x) for x in p[1].split()]
    px = p[3]
    return an, al, [px[r * an * 3:(r * an + 60) * 3] for r in range(al)]
def puntero(a, b):
    # la fila media de lo que cambia en la tira (o None)
    filas = [r for r in range(len(a)) if a[r] != b[r]]
    return (sum(filas) / len(filas)) if filas else None
movs, paradas, larga, racha, t_racha = 0, 0, 0.0, 0.0, None
ant = None
for t, f in fotos:
    try:
        an, al, tr = tira(f)
    except Exception:
        continue
    if ant is not None:
        if puntero(ant[1], tr) is not None:
            movs += 1
            t_racha = None
        else:
            paradas += 1
            if t_racha is None:
                t_racha = ant[0]
            larga = max(larga, t - t_racha)
    ant = (t, tr)
print('ratón: %d pantallazos; el puntero se ha movido en %d y estaba parado en %d; la parada más larga, %.1f s' % (len(fotos), movs, paradas, larga))
