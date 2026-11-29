#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/lista.py - Hispa-64 0.13.0, SB-2 (docs/64/HISPA-64.md, sección 33):
# escribe dentro de HISPA64.BIN la lista de la unidad (el nombre y el SHA-256
# de cada archivo), para que el núcleo no deje entrar lo que no está o no es
# igual (hispa64.cas, en_la_lista).
#   lista.py HISPA64.BIN CARPETA [ARCHIVO...]
# Van los archivos de CARPETA (menos los .sig, HISPA64.INS, FIRMAS.TAR y
# HISPA64.PAQ) y los ARCHIVO que se den (HISPA64.SIM), con su nombre.
# imagen.sh lo hace con FIRMA=, antes de hacer HISPA64.INS y de firmar el
# núcleo: la lista va dentro de lo firmado.
import hashlib
import os
import struct
import sys

MARCA = b'HISPA64: LA LISTA DE LA UNIDAD\0\0'
MAX = 400
FUERA = {'HISPA64.INS', 'FIRMAS.TAR', 'HISPA64.PAQ'}


def main():
    if len(sys.argv) < 3:
        print('uso: lista.py HISPA64.BIN CARPETA [ARCHIVO...]', file=sys.stderr)
        return 2
    nucleo, carpeta = sys.argv[1], sys.argv[2]
    rutas = []
    for n in sorted(os.listdir(carpeta)):
        if n.endswith('.sig') or n in FUERA or n.endswith('.xz'):
            continue
        r = os.path.join(carpeta, n)
        if os.path.isfile(r):
            rutas.append((n, r))
    for r in sys.argv[3:]:
        rutas.append((os.path.basename(r), r))
    if len(rutas) > MAX:
        print(f'lista.py: {len(rutas)} archivos: caben {MAX}', file=sys.stderr)
        return 1
    ent = b''
    for n, r in rutas:
        b = n.encode('utf-8')
        if len(b) > 47:
            print(f'lista.py: «{n}»: el nombre pasa de 47 octetos', file=sys.stderr)
            return 1
        with open(r, 'rb') as f:
            h = hashlib.sha256(f.read()).digest()
        ent += b.ljust(48, b'\0') + h
    k = open(nucleo, 'rb').read()
    i = k.find(MARCA)
    if i < 0 or k.find(MARCA, i + 1) >= 0:
        print(f'lista.py: {nucleo}: no tiene la marca de la lista (o la tiene dos veces)', file=sys.stderr)
        return 1
    hueco = k[i + 32:i + 64 + MAX * 80]
    if hueco.strip(b'\0'):
        print(f'lista.py: {nucleo}: ya lleva una lista', file=sys.stderr)
        return 1
    nuevo = struct.pack('<I', len(rutas)) + b'\0' * 28 + ent
    k = k[:i + 32] + nuevo + k[i + 32 + len(nuevo):]
    with open(nucleo, 'wb') as f:
        f.write(k)
    print(f'lista.py: {len(rutas)} archivos en la lista de {nucleo}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
