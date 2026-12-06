#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# haz_estatico.py CARPETA SALIDA.c - el Panel Hispa: la interfaz (estatico/)
# dentro del programa, como arreglos de C (la tabla ESTATICO de paneld.c).
import sys, os
d, sal = sys.argv[1], sys.argv[2]
TIPOS = {'.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.svg': 'image/svg+xml'}
arch = sorted(f for f in os.listdir(d) if os.path.splitext(f)[1] in TIPOS)
o = ['/* hecho por haz_estatico.py: no se cambia a mano */', 'struct estatico { const char *ruta, *tipo; const unsigned char *d; unsigned n; };']
for i, f in enumerate(arch):
    b = open(os.path.join(d, f), 'rb').read()
    o.append('static const unsigned char e%d[%d] = {' % (i, len(b) + 1))
    for k in range(0, len(b), 24):
        o.append(','.join(str(x) for x in b[k:k + 24]) + ',')
    o.append('0};')
o.append('const struct estatico ESTATICO[] = {')
for i, f in enumerate(arch):
    n = len(open(os.path.join(d, f), 'rb').read())
    rutas = ['/' + f] + (['/'] if f == 'index.html' else [])
    for r in rutas:
        o.append('\t{ "%s", "%s", e%d, %d },' % (r, TIPOS[os.path.splitext(f)[1]], i, n))
o.append('\t{ 0, 0, 0, 0 },\n};')
open(sal, 'w').write('\n'.join(o) + '\n')
