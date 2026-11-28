#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# ssh/pruebas/huella_ppm.py CAPTURA.ppm - (REMOTA-SEGURA) la huella de la
# llave del equipo, GRANDE, de la ventana «Dejar entrar a Claude»
# (ssh/remota.c, huella_linea): el recuadro de color HU_FONDO y, dentro, las
# letras de la huella al doble, en grupos de 4, en dos líneas. Las letras se
# comparan con las de remota.c (letras_huella: la misma tabla). Escribe la
# huella («SHA256:...»), o nada (y sale con 1) si no la ve entera: para las
# pruebas (castel/pruebas_remota.sh).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import os
import re
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'
FONDO = bytes((0xFF, 0xF8, 0xDC))
ESC, AN, GRUPO, FILAS = 2, 16, 8, 12


def letras():
    c = open(os.path.join(AQUI, '..', 'remota.c'), encoding='utf-8').read()
    t = c[c.index('letras_huella[64][16] = {'):]
    t = t[:t.index('};')]
    filas = [[int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', l)] for l in t.splitlines()[1:] if '0x' in l]
    assert len(filas) == 64
    t = {tuple(f[3:3 + FILAS]): B64[i] for i, f in enumerate(filas)}
    assert len(t) == 64, 'dos letras iguales en letras_huella'
    return t


def lee(ruta):
    d = open(ruta, 'rb').read()
    campos, i = [], 0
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
    return int(campos[1]), int(campos[2]), d[i + 1:]


def main(ruta):
    tabla = letras()
    an, al, p = lee(ruta)
    px = lambda x, y: p[(y * an + x) * 3:(y * an + x) * 3 + 3]
    for y in range(al - 70):
        f = p[y * an * 3:(y + 1) * an * 3]
        k = f.find(FONDO * 560)
        while k >= 0 and k % 3:
            k = f.find(FONDO * 560, k + 1)
        if k < 0:
            continue
        x0 = k // 3
        # el recuadro empieza 6 puntos por encima de la primera línea; las
        # letras, 72 a la derecha de su borde (88 - 16 en la ventana)
        huella = ''
        for linea in range(2):
            ly = y + 6 + linea * (FILAS * ESC + 8)
            for i in range(24):
                cx = x0 + 72 + i * AN + (i // 4) * GRUPO
                g = tuple(sum(1 << (7 - c) for c in range(8) if px(cx + c * ESC, ly + r * ESC) != FONDO) for r in range(FILAS))
                if not any(g):
                    break
                if g not in tabla:
                    return 1
                huella += tabla[g]
        if len(huella) == 43:
            print('SHA256:' + huella)
            return 0
        return 1
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
