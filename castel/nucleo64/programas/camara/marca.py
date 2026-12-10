#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/camara/marca.py IMAGEN.ppm [X Y AN AL] - Hispa-64, la
# cámara (docs/64/HISPA-64.md, sección 75): dónde está la marca del espejo.
# Las tramas de la cámara de mentira (MCAMARA tramas) llevan arriba a la
# izquierda un cuadrado magenta puro (255, 0, 255). Este programa busca sus
# puntos (rojo y azul de más de 230 y verde de menos de 60: ningún otro punto
# de esas tramas, ni del escritorio, es así) dentro del rectángulo dado (si
# no se da, la imagen entera) y dice en qué lado están:
#   «izquierda N X Y»  o  «derecha N X Y»  (N puntos; X e Y, su centro, en
#                                          tantos por ciento del rectángulo)
#   «nada 0»          (si hay menos de 50 puntos)
# Para una foto (JPEG), antes: ffmpeg -i FOTO.jpg -f image2 -c:v ppm F.ppm
import sys


def lee_ppm(ruta):
    d = open(ruta, 'rb').read()
    campos, o = [], 0
    while len(campos) < 4:
        while d[o:o + 1].isspace():
            o += 1
        if d[o:o + 1] == b'#':
            while d[o:o + 1] not in (b'\n', b''):
                o += 1
            continue
        i = o
        while not d[o:o + 1].isspace():
            o += 1
        campos.append(d[i:o])
    if campos[0] != b'P6' or int(campos[3]) != 255:
        raise SystemExit('marca.py: no es un PPM P6 de 8 bits')
    return int(campos[1]), int(campos[2]), d[o + 1:]


def main():
    an, al, px = lee_ppm(sys.argv[1])
    x0, y0, w, h = (int(v) for v in sys.argv[2:6]) if len(sys.argv) >= 6 else (0, 0, an, al)
    x0, y0 = max(0, x0), max(0, y0)
    w, h = min(w, an - x0), min(h, al - y0)
    n = sx = sy = 0
    for y in range(y0, y0 + h):
        f = px[3 * (y * an + x0):3 * (y * an + x0 + w)]
        for i in range(0, 3 * w, 3):
            if f[i] > 230 and f[i + 2] > 230 and f[i + 1] < 60:
                n += 1
                sx += i // 3
                sy += y - y0
    if n < 50:
        print('nada', n)
        return
    cx, cy = 100 * sx // n // w, 100 * sy // n // h
    print('izquierda' if cx < 50 else 'derecha', n, cx, cy)


main()
