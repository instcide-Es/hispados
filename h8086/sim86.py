#!/usr/bin/env python3
# sim86.py MAPA SALIDA - (0.17) del mapa de NASM de NUCLEO86.SYS («[map symbols]»)
# saca, para CONFIG86.BIN, «NOMBRE equ VALOR» de cada símbolo del núcleo: las
# constantes y las etiquetas (también las de la memoria sin valor, resb).
# Así config86.asm llama a las rutinas y usa las variables del núcleo por su
# nombre, y si el núcleo cambia, se rehace sola.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import re, sys
vistos = {}
for l in open(sys.argv[1], encoding='latin-1'):
    m = re.match(r'^\s*([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+([A-Za-z_.][\w.@$#~?]*)\s*$', l)   # real, virtual, nombre
    if not m:
        m = re.match(r'^([0-9A-Fa-f]{8})\s+([A-Za-z_.][\w.@$#~?]*)\s*$', l)                 # valor, nombre (las equ)
        if m:
            vistos.setdefault(m.group(2), int(m.group(1), 16))
        continue
    vistos.setdefault(m.group(3), int(m.group(2), 16))
with open(sys.argv[2], 'w', encoding='utf-8') as s:
    s.write('; nucleo_sim.inc - los símbolos de NUCLEO86.SYS (sim86.py: no se toca a mano)\n')
    for n, v in vistos.items():
        if n.startswith('.') or n.startswith('..'):
            continue
        s.write(f'{n} equ 0x{v:X}\n')
