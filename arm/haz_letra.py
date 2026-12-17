#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""arm/haz_letra.py: hace arm/letra.h, la letra de Hispa-ARM. Es la misma
«Hispa 8x16» de la familia (diseño propio de Hispa Ventanas,
ventanas/fuente.txt, en la página 437 con Á, Í, Ó, Ú, €... de
tools/hispa437.py), más la tabla de Unicode a código para pintar texto UTF-8
(los mensajes del núcleo se escriben en UTF-8, con sus tildes y eñes).

uso: python3 -I arm/haz_letra.py          (desde la raíz del repositorio)
"""
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.join(AQUI, '..')
sys.path.insert(0, os.path.join(RAIZ, 'castel', 'nucleo32'))
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import hazletra   # noqa: E402
import hispa437   # noqa: E402

filas = hazletra.tabla()
s = ['/* letra.h - la letra de Hispa-ARM: la «Hispa 8x16» de la familia (256 letras',
     ' * de 8x16, una fila por octeto, el punto de la izquierda en el bit alto) y la',
     ' * tabla de Unicode a código (página 437 de Hispa Ventanas).',
     ' * NO SE EDITA: lo hace arm/haz_letra.py.',
     ' * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */',
     '#ifndef HISPA_ARM_LETRA_H', '#define HISPA_ARM_LETRA_H',
     'static const unsigned char letra8x16[256][16] = {']
for f in filas:
    s.append('\t{ ' + ', '.join('0x%02X' % v for v in f) + ' },')
s.append('};')
pares = []
for c in range(0x80, 0x100):
    ch = hispa437.letra(c)
    if hispa437.codigo(ch) == c:
        pares.append((ord(ch), c))
pares.sort()
s.append('/* de Unicode (de 0x80 en adelante) a código, ordenada para buscar a saltos */')
s.append('static const struct { unsigned short u; unsigned char c; } letra_unicode[%d] = {' % len(pares))
for u, c in pares:
    s.append('\t{ 0x%04X, 0x%02X },' % (u, c))
s.append('};')
s.append('#endif')
open(os.path.join(AQUI, 'letra.h'), 'w').write('\n'.join(s) + '\n')
print('arm/letra.h: 256 letras, %d de Unicode' % len(pares))
