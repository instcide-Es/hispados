#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/juegos/guion.py - Hispa-64, los juegos (las pruebas):
# el guion de una consola para frontal_sdl.c (--guion: «N HEX» con los
# botones CB_* de consola.h desde el cuadro N, y «N suma») y el mismo, cuadro
# a cuadro, para nes_nativo (castel/nucleo32/consolas/prueba: un octeto por
# cuadro, bit 0 A, 1 B, 2 Select, 3 Start, 4 arriba, 5 abajo, 6 izquierda, 7
# derecha). Así lo que dibuja Hispa-Nes en Hispa-64 se compara con lo que
# dibuja la misma consola en el anfitrión.
#   guion.py [--nes|--sms|--zx] SALIDA.GUI SALIDA.BIN CUADROS "DESDE-HASTA:HEX ..." "SUMA,SUMA,..."
import sys

# de los CB_* al octeto del guion de cada programa del anfitrión
CB = {
    'nes': {0x01: 4, 0x02: 5, 0x04: 6, 0x08: 7, 0x10: 0, 0x20: 1, 0x40: 2, 0x80: 3},
    'sms': {0x01: 0, 0x02: 1, 0x04: 2, 0x08: 3, 0x20: 4, 0x10: 5, 0x80: 7},     # sms_nativo: 4 botón 1 (CB_B), 5 botón 2 (CB_A), 7 pausa
    'zx': {0x01: 0, 0x02: 1, 0x04: 2, 0x08: 3, 0x10: 4},                       # zx_nativo: 4 el fuego (CB_A)
}
consola = 'nes'


def nes(b):
    v = 0
    for cb, bit in CB[consola].items():
        if b & cb:
            v |= 1 << bit
    return v


def main():
    global consola
    if sys.argv[1].startswith('--'):
        consola = sys.argv.pop(1)[2:]
    gui, binario, cuadros = sys.argv[1], sys.argv[2], int(sys.argv[3])
    por_cuadro = [0] * cuadros
    for trozo in sys.argv[4].split():
        r, h = trozo.split(':')
        a, b = (int(x) for x in r.split('-'))
        for i in range(a, min(b, cuadros)):
            por_cuadro[i] |= int(h, 16)
    sumas = [int(x) for x in sys.argv[5].split(',') if x]
    lineas = ['; el guion de las pruebas (guion.py): los botones desde ese cuadro, y las sumas']
    antes = None
    for i, b in enumerate(por_cuadro):
        if b != antes:
            lineas.append(f'{i} {b:02X}')
            antes = b
    for s in sumas:
        lineas.append(f'{s} suma')
    open(gui, 'w').write('\n'.join(lineas) + '\n')
    open(binario, 'wb').write(bytes(nes(b) for b in por_cuadro))
    print(' '.join(str(s) for s in sumas))


main()
