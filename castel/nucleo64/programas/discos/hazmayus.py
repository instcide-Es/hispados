#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/discos/hazmayus.py SALIDA.h - Hispa-64, h64-discos: la
# tabla de mayúsculas de exFAT que pone DISCOS al formatear («exFAT file
# system specification», 7.2: la de cada letra del plano básico de Unicode, la
# suya si es una sola letra del plano; si no, ella misma), comprimida como la
# de Windows: 0xFFFF y N para cada tramo de N letras que son su propia
# mayúscula. Se hace al compilar con la tabla de Unicode de Python.
import sys


def mayus(u):
    if 0xD800 <= u <= 0xDFFF:
        return u
    m = chr(u).upper()
    if len(m) != 1 or ord(m) > 0xFFFF:
        return u
    return ord(m)


def main():
    t = []
    u = 0
    while u < 0x10000:
        n = 0
        while u + n < 0x10000 and mayus(u + n) == u + n:
            n += 1
        if n >= 3:
            t += [0xFFFF, n]
            u += n
        else:
            t.append(mayus(u))
            u += 1
    with open(sys.argv[1], 'w') as f:
        f.write('/* hecho por hazmayus.py: la tabla de mayúsculas de exFAT, comprimida */\n')
        f.write('static const unsigned short MAYUS_EXFAT[%d] = {\n' % len(t))
        for i in range(0, len(t), 12):
            f.write('\t' + ', '.join('0x%04X' % x for x in t[i:i + 12]) + ',\n')
        f.write('};\n')


if __name__ == '__main__':
    main()
