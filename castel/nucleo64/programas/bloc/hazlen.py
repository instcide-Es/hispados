#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/bloc/hazlen.py CARPETA SALIDA.c - las tablas de los
# lenguajes del Bloc de notas (los .LEN de Hispa-Pentium, nucleo32/bloc/
# lenguajes: su formato, en CASTEL.LEN), dentro del programa: el Bloc de
# Hispa-64 las lee igual que las que se pongan en $HOME/.config/bloc/lenguajes.
import os
import sys

d, sal = sys.argv[1], sys.argv[2]
nombres = sorted(n for n in os.listdir(d) if n.upper().endswith('.LEN'))


def c_texto(s):
    return '"' + ''.join('\\%03o' % b if b < 32 or b > 126 or b in (34, 92, 63) else chr(b) for b in s.encode('utf-8')) + '"'


with open(sal, 'w') as f:
    f.write('/* hecho por nucleo64/programas/bloc/hazlen.py con %s */\n' % ', '.join(nombres))
    f.write('const int len_n_dentro = %d;\n' % len(nombres))
    f.write('const char *const len_dentro[] = {\n')
    for n in nombres:
        t = open(os.path.join(d, n), encoding='utf-8').read()
        # (sin los comentarios: lo que pesa es la cabecera)
        t = '\n'.join(l for l in t.split('\n') if l.strip() and not l.lstrip().startswith(';'))
        f.write('\t%s,\n' % c_texto(t + '\n'))
    f.write('};\n')
