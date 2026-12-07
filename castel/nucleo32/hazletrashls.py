#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/hazletrashls.py SALIDA [--mira]
#
# (LETRAS-FUERA) Hace LETRAS.HLS, el archivo de las letras suavizadas del modo
# tableta, con las caras de letrasuave.cas (las 4: renglones de 24 y 32,
# normal y negrita) y de letragrande.cas (las 2: renglón de 44). Las lee de
# esos dos módulos (los hace hazletrasuave.py): así no hay dos fuentes de
# verdad. El núcleo (caras.cas) lo lee al entrar en el modo tableta, en vez
# de llevar las letras dentro (eran ~700 K de bloques «ensamblador» que
# CASTEL32 guarda como textos: la tabla de los textos, al 92 %); y
# (LETRAS-ANILLO3) se lo deja ver a los programas (controles.cas, la llamada
# 264), que tampoco las llevan ya dentro.
#
# La forma (todo en palabras de 32 bits, el octeto bajo primero):
#     0  «HLS1»
#     4  el número de caras (6)
#     8  lo que mide el archivo entero
#    12  la suma de comprobación de lo que va desde el octeto 16 hasta el
#        final: a := a + octeto; b := b + a (las dos de 32 bits, dando la
#        vuelta); la suma es b * 65536 + a, de 32 bits (dando la vuelta)
#    16  por cada cara, 10 palabras: dónde empiezan (desde el principio del
#        archivo) y cuánto miden la tabla, el comienzo del kerning, los pares
#        y los puntos, el alto del renglón y dónde va la línea de base
#        (el orden: dónde de la tabla, cuánto de la tabla, dónde del
#        comienzo, cuánto del comienzo, dónde de los pares, cuánto de los
#        pares, dónde de los puntos, cuánto de los puntos, renglón, base)
#    y detrás, los datos de cada cara, tal cual (los de letrasuave.cas).
# Caras: 0-3, las de letrasuave.cas (cara_suave(n)); 4 y 5, las de
# letragrande.cas (cara_grande(0) y (1)).
# Con --mira, además comprueba lo mismo que comprueba el núcleo al leerlo.
import os
import re
import struct
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
CARAS = 6
CABEZA = 16 + CARAS * 40


def lee_modulo(nombre, pre, n):
    """las caras de un módulo: [(tabla, comienzo, pares, puntos, renglón, base)]"""
    secciones = {}
    caras = None
    actual = None
    for l in open(os.path.join(AQUI, nombre), encoding='utf-8'):
        s = l.strip()
        m = re.match(r'^(%s_(?:caras|[tikp]\d+)):$' % pre, s)
        if m:
            actual = m.group(1)
            secciones[actual] = []
            continue
        if s.startswith('db ') and actual is not None and actual != pre + '_caras':
            secciones[actual] += [int(v) for v in s[3:].split(',')]
            continue
        if s.startswith('dd ') and actual == pre + '_caras':
            v = [x.strip() for x in s[3:].split(',')]
            caras = (caras or []) + [(int(v[4]), int(v[5]))]
            continue
        if s.startswith('público función') or s.startswith('función'):
            actual = None
    assert caras is not None and len(caras) == n, nombre
    r = []
    for i in range(n):
        d = [bytes(secciones['%s_%s%d' % (pre, k, i)]) for k in 'tikp']
        r.append((d[0], d[1], d[2], d[3], caras[i][0], caras[i][1]))
    return r


def suma(datos):
    a = b = 0
    for x in datos:
        a = (a + x) & 0xFFFFFFFF
        b = (b + a) & 0xFFFFFFFF
    return ((b << 16) + a) & 0xFFFFFFFF


def hace():
    caras = lee_modulo('letrasuave.cas', 'LS', 4) + lee_modulo('letragrande.cas', 'LG', 2)
    cab = []
    datos = bytearray()
    for c in caras:
        f = []
        for parte in c[:4]:
            f += [CABEZA + len(datos), len(parte)]
            datos += parte
            while len(datos) % 4:
                datos.append(0)
        cab += f + [c[4], c[5]]
    cuerpo = struct.pack('<%dI' % len(cab), *cab) + bytes(datos)
    total = 16 + len(cuerpo)
    return b'HLS1' + struct.pack('<III', CARAS, total, suma(cuerpo)) + cuerpo


def mira(d):
    """lo mismo que mira el núcleo (hls.cas, hls_mira()): da el motivo, o None"""
    if len(d) < CABEZA or d[:4] != b'HLS1':
        return 'no empieza por HLS1'
    n, total, s = struct.unpack('<III', d[4:16])
    if n != CARAS or total != len(d):
        return 'el número de caras o lo que mide'
    if suma(d[16:]) != s:
        return 'la suma'
    for i in range(CARAS):
        w = struct.unpack('<10I', d[16 + 40 * i:56 + 40 * i])
        for k in range(4):
            if w[2 * k] < CABEZA or w[2 * k] > len(d) or w[2 * k + 1] > len(d) - w[2 * k]:
                return 'cara %d, parte %d: fuera del archivo' % (i, k)
        t, nt, ini, ni, pa, npa, pu, npu = w[:8]
        if nt != 224 * 8 or ni != 225 * 2 or npa % 2:
            return 'cara %d: las medidas de sus partes' % i
        prev = 0
        for c in range(225):
            v = d[ini + 2 * c] | d[ini + 2 * c + 1] << 8
            if v < prev or v > npa // 2:
                return 'cara %d: el kerning' % i
            prev = v
        for c in range(224):
            f = d[t + 8 * c:t + 8 * c + 8]
            off = f[6] | f[7] << 8
            if off + f[4] * ((f[3] + 1) // 2) > npu:
                return 'cara %d, letra %d: los puntos' % (i, c + 32)
    return None


def main():
    if len(sys.argv) < 2:
        print('uso: hazletrashls.py SALIDA [--mira]')
        sys.exit(2)
    d = hace()
    m = mira(d)
    if m:
        print('hazletrashls.py: LETRAS.HLS mal hecho: ' + m)
        sys.exit(1)
    open(sys.argv[1], 'wb').write(d)
    if '--mira' in sys.argv[2:]:
        print('%s: %d octetos, %d caras, bien' % (sys.argv[1], len(d), CARAS))


if __name__ == '__main__':
    main()
