#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""prueba/zx_haz.py PROGRAMA.bin MODELO SALIDA.ext [-u] [-v2]

(CONSOLAS) Empaqueta un programa nuestro de Z80 (ensamblado para 8000h) para
Hispa-Spectrum, en los formatos públicos de las instantáneas y las cintas:
  MODELO 48:  .Z80 (versión 1, comprimido; con -u, sin comprimir; con -v2 o -v3,
              la versión 2 o la 3), .SNA (48K), .TAP (cabecera de CODE en 8000h y
              el bloque) o .TZX (los mismos bloques, como bloques 10h);
  MODELO 128: .Z80 (versión 3, comprimido; con -u, sin comprimir; con -v2,
              la versión 2) o .SNA (128K, con 7FFDh = 10h).
Todos empiezan igual: PC = 8000h, SP = BDFEh, DI, IM 1, el borde blanco, la
memoria a cero salvo el programa. Sin bibliotecas de fuera.
"""
import struct
import sys


def comprime(d):
    """el ED ED n v del .Z80 (las corridas de 5 o más, y las de ED desde 2)"""
    o = bytearray()
    i = 0
    while i < len(d):
        b = d[i]
        n = 1
        while i + n < len(d) and d[i + n] == b and n < 255:
            n += 1
        if n >= 5 or (b == 0xED and n >= 2):
            o += bytes((0xED, 0xED, n, b))
            i += n
        elif b == 0xED:
            # un ED suelto: lo que va detrás, tal cual (no puede empezar una corrida)
            o.append(0xED)
            i += 1
            if i < len(d):
                o.append(d[i])
                i += 1
        else:
            o.append(b)
            i += 1
    return bytes(o)


def cabecera30(pc, comprimido):
    h = bytearray(30)
    h[0] = 0        # A
    h[1] = 0        # F
    struct.pack_into('<HHHH', h, 2, 0, 0, pc, 0xBDFE)    # BC HL PC SP
    h[10] = 0x3F    # I
    h[11] = 0       # R
    h[12] = (7 << 1) | (0x20 if comprimido else 0)       # el borde blanco
    h[29] = 1       # IM 1
    return h


def main():
    a = sys.argv[1:]
    if len(a) < 3:
        sys.exit('uso: zx_haz.py PROGRAMA.bin 48|128 SALIDA.ext [-u]')
    prog = open(a[0], 'rb').read()
    modelo = int(a[1])
    sal = a[2]
    sin = '-u' in a
    v2 = '-v2' in a
    v3 = '-v3' in a          # (el 48K en la versión 3)
    ext = sal.rsplit('.', 1)[-1].upper()
    bancos = [bytearray(16384) for _ in range(8)]
    bancos[2][0:len(prog)] = prog           # 8000h es el banco 2
    if ext in ('TAP', 'TZX'):
        def bloque(d):
            x = 0
            for c in d:
                x ^= c
            return d + bytes((x,))
        cab = bytes((0, 3)) + b'PRUEBA    ' + struct.pack('<HHH', len(prog), 0x8000, 0x8000)
        bl = [bloque(cab), bloque(b'\xff' + prog)]
        if ext == 'TAP':
            out = b''.join(struct.pack('<H', len(b)) + b for b in bl)
        else:
            # la cabecera de TZX 1.20, un bloque 30h (texto) y los dos como 10h
            out = b'ZXTape!\x1a' + bytes((1, 20)) + bytes((0x30, 6)) + b'Prueba'
            out += b''.join(bytes((0x10,)) + struct.pack('<HH', 1000, len(b)) + b for b in bl)
    elif ext == 'Z80' and modelo == 48 and not v2 and not v3:
        mem = bytes(bancos[5] + bancos[2] + bancos[0])
        if sin:
            out = bytes(cabecera30(0x8000, False)) + mem
        else:
            out = bytes(cabecera30(0x8000, True)) + comprime(mem) + b'\x00\xED\xED\x00'
    elif ext == 'Z80':
        h = cabecera30(0, not sin)
        h[12] &= ~0x20
        largo = 23 if v2 else 54
        extra = bytearray(largo)
        struct.pack_into('<H', extra, 0, 0x8000)
        if modelo == 128:
            extra[2] = 3 if v2 else 4   # el 128K (en la versión 2 es el 3; en la 3, el 4)
            extra[3] = 0x10             # 7FFDh: la ROM 1, el banco 0
        else:
            extra[2] = 0                # el 48K
        out = bytes(h) + struct.pack('<H', largo) + bytes(extra)
        paginas = range(8) if modelo == 128 else ((5, 8), (2, 4), (0, 5))
        for n in paginas:
            if modelo != 128:
                d = bytes(bancos[n[0]])
                pg = n[1]
                if sin:
                    out += struct.pack('<HB', 0xFFFF, pg) + d
                else:
                    c = comprime(d)
                    out += struct.pack('<HB', len(c), pg) + c
                continue
            d = bytes(bancos[n])
            if sin:
                out += struct.pack('<HB', 0xFFFF, n + 3) + d
            else:
                c = comprime(d)
                out += struct.pack('<HB', len(c), n + 3) + c
    elif ext == 'SNA':
        h = bytearray(27)
        h[0] = 0x3F
        struct.pack_into('<H', h, 15, 0x5C3A)   # IY (como lo deja la ROM)
        h[25] = 1
        h[26] = 7
        if modelo == 48:
            sp = 0xBDFE - 2
            struct.pack_into('<H', h, 23, sp)
            mem = bytearray(bancos[5] + bancos[2] + bancos[0])
            mem[sp - 0x4000:sp - 0x4000 + 2] = struct.pack('<H', 0x8000)
            out = bytes(h) + bytes(mem)
        else:
            struct.pack_into('<H', h, 23, 0xBDFE)
            out = bytes(h) + bytes(bancos[5] + bancos[2] + bancos[0]) + struct.pack('<HBB', 0x8000, 0x10, 0)
            for n in (1, 3, 4, 6, 7):
                out += bytes(bancos[n])
    else:
        sys.exit('zx_haz.py: no sé hacer %s de %d' % (ext, modelo))
    open(sal, 'wb').write(out)
    print('%s: %d octetos' % (sal, len(out)))


if __name__ == '__main__':
    main()
