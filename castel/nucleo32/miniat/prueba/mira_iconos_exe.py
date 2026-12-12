#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo32/miniat/prueba/mira_iconos_exe.py CAPTURA.ppm DONDE.txt LADO NOMBRE:DX:DY:RRGGBB[:TOL]...

(ICONOS-EXE) Mira en una captura de Mi equipo el icono de cada archivo: su
rótulo lo ha encontrado mira_captura.py -d (DONDE.txt: «NOMBRE» en (x,y),
la esquina de arriba a la izquierda del texto); el icono está encima,
centrado: en la vista de iconos (LADO 32), 35 puntos por encima del rótulo;
en la de lista (LADO 16), a su izquierda (23 puntos antes y 2 más abajo).
El punto (DX, DY) del icono debe ser de ese color (con TOL de margen por
componente; 40 si no se dice). Da 0 si todos lo son."""
import re, sys

def lee_ppm(r):
    d = open(r, 'rb').read()
    campos = []
    i = 0
    while len(campos) < 4:
        while d[i:i + 1].isspace():
            i += 1
        if d[i:i + 1] == b'#':
            while d[i:i + 1] != b'\n':
                i += 1
            continue
        j = i
        while not d[j:j + 1].isspace():
            j += 1
        campos.append(d[i:j])
        i = j
    an, al = int(campos[1]), int(campos[2])
    return an, al, d[i + 1:]

def main():
    an, al, px = lee_ppm(sys.argv[1])
    lado = int(sys.argv[3])
    donde = {}
    for l in open(sys.argv[2], encoding='utf-8'):
        m = re.match(r'«(.*)» en \((\d+),(\d+)\)', l)
        if m:
            donde[m.group(1)] = (int(m.group(2)), int(m.group(3)))
    mal = []
    for e in sys.argv[4:]:
        p = e.split(':')
        nombre, dx, dy, col = p[0], int(p[1]), int(p[2]), int(p[3], 16)
        tol = int(p[4]) if len(p) > 4 else 40
        if nombre not in donde:
            mal.append('%s: no se ha encontrado su rótulo' % nombre)
            continue
        x, y = donde[nombre]
        if lado == 32:
            ix, iy = x + 4 * len(nombre) - 16, y - 35
        else:
            ix, iy = x - 23, y + 1
        qx, qy = ix + dx, iy + dy
        if not (0 <= qx < an and 0 <= qy < al):
            mal.append('%s: (%d,%d) fuera de la captura' % (nombre, qx, qy))
            continue
        k = (qy * an + qx) * 3
        r, g, b = px[k], px[k + 1], px[k + 2]
        if abs(r - (col >> 16)) > tol or abs(g - (col >> 8 & 255)) > tol or abs(b - (col & 255)) > tol:
            mal.append('%s: en (%d,%d) del icono hay %02X%02X%02X y debía ser %06X' % (nombre, dx, dy, r, g, b, col))
    print('\n'.join(mal) if mal else 'bien')
    sys.exit(1 if mal else 0)

main()
