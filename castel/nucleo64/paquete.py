#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquete.py - Hispa-64 0.13.0 (docs/64/HISPA-64.md, sección 33):
# junta los programas pequeños de una carpeta en un solo módulo, HISPA64.PAQ,
# que el núcleo abre en la unidad en memoria (hispa64.cas, añade_paquete).
#   paquete.py CARPETA [LÍMITE]
#   paquete.py --saca HISPA64.PAQ NOMBRE   (lo de NOMBRE, por la salida)
#   paquete.py --lista HISPA64.PAQ         (los nombres, uno por línea)
# Los de menos de LÍMITE octetos (1 MB si no se dice; nunca los .sig) pasan
# al paquete y se borran de la carpeta. GRUB 2.12 pone los módulos de
# multiboot2 desde la dirección 0: con muchos pequeños llenaba lo de debajo
# de 640 KB, y allí quiere luego su trampolín (el CD por UEFI paraba en «#UD»
# en 0x1014). El paquete pasa siempre de 1 MB (con ceros al final, si hace
# falta): no cabe ahí.
# La forma: «H64PAQ1\n», el número de archivos (32 bits), 4 ceros; de cada
# uno, 64 octetos: el nombre (hasta 47, con su 0 en 48), dónde empieza desde
# el principio del paquete y cuánto ocupa (64 bits cada uno, little endian);
# los datos, cada uno desde el principio de una página de 4 KB.
import os
import struct
import sys

PAG = 4096
MIN = 1024 * 1024 + PAG


def saca(paq, nombre):
    b = open(paq, 'rb').read()
    if b[:8] != b'H64PAQ1\n':
        return 1
    n = struct.unpack_from('<I', b, 8)[0]
    for i in range(n):
        e = b[16 + 64 * i:16 + 64 * (i + 1)]
        if e[:48].rstrip(b'\0').decode('utf-8') == nombre:
            ini, lon = struct.unpack_from('<QQ', e, 48)
            sys.stdout.buffer.write(b[ini:ini + lon])
            return 0
    return 1


def nombres_de(paq):
    b = open(paq, 'rb').read()
    if b[:8] != b'H64PAQ1\n':
        return 1
    n = struct.unpack_from('<I', b, 8)[0]
    for i in range(n):
        print(b[16 + 64 * i:16 + 64 * i + 48].rstrip(b'\0').decode('utf-8'))
    return 0


def main():
    if len(sys.argv) == 4 and sys.argv[1] == '--saca':
        return saca(sys.argv[2], sys.argv[3])
    if len(sys.argv) == 3 and sys.argv[1] == '--lista':
        return nombres_de(sys.argv[2])
    if len(sys.argv) < 2:
        print(__doc__ or 'uso: paquete.py CARPETA [LÍMITE]', file=sys.stderr)
        return 2
    d = sys.argv[1]
    lim = int(sys.argv[2]) if len(sys.argv) > 2 else 1024 * 1024
    salida = os.path.join(d, 'HISPA64.PAQ')
    if os.path.exists(salida):
        os.remove(salida)
    nombres = []
    for n in sorted(os.listdir(d)):
        r = os.path.join(d, n)
        if n.endswith('.sig') or n.endswith('.xz') or not os.path.isfile(r):
            continue
        if os.path.getsize(r) >= lim:
            continue
        b = n.encode('utf-8')
        if len(b) > 47:
            print(f'paquete.py: «{n}»: el nombre es largo (más de 47 octetos): se queda suelto', file=sys.stderr)
            continue
        nombres.append(n)
    if not nombres:
        return 0
    lista = []
    for n in nombres:
        with open(os.path.join(d, n), 'rb') as f:
            lista.append((n, f.read()))
    buf = junta(lista)
    with open(salida, 'wb') as f:
        f.write(buf)
    for n in nombres:
        os.remove(os.path.join(d, n))
    print(f'paquete.py: {len(nombres)} programas en HISPA64.PAQ ({len(buf) // 1024} KB)')
    return 0


def junta(lista):
    """[(nombre, octetos)] -> el paquete (también lo usa catalogo64.py sistema)"""
    cab = 16 + 64 * len(lista)
    pos = (cab + PAG - 1) // PAG * PAG
    entradas = []
    datos = []
    for n, x in lista:
        entradas.append(n.encode('utf-8').ljust(48, b'\0') + struct.pack('<QQ', pos, len(x)))
        datos.append((pos, x))
        pos = (pos + len(x) + PAG - 1) // PAG * PAG
    buf = bytearray(max(pos, MIN))
    buf[0:16] = b'H64PAQ1\n' + struct.pack('<II', len(lista), 0)
    for i, e in enumerate(entradas):
        buf[16 + 64 * i:16 + 64 * (i + 1)] = e
    for p, x in datos:
        buf[p:p + len(x)] = x
    return bytes(buf)


if __name__ == '__main__':
    sys.exit(main())
