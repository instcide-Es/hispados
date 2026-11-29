#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo32/consolas/hazicono.py nes|sms|zx SALIDA.ICP

(CONSOLAS) Los iconos de 32 x 32 de Hispa-Nes y de Hispa-System para el menú
Inicio (un .ICP: «HPIC», el ancho, el alto y los puntos 0xAARRGGBB; ver
tools/hpicono.py). Dibujo propio, sin marcas: un mando con su cruceta y sus
dos botones. Hispa-Nes, gris claro con los botones granates redondos y la
franja oscura; Hispa-System, negro con los botones cuadrados «1» y «2»
(se distinguen también por la forma, no solo por el color). Hispa-Spectrum:
un teclado negro con una cinta de casete delante.
"""
import struct
import sys

N = 32


class Lienzo:
    def __init__(self):
        self.p = [[0] * N for _ in range(N)]

    def punto(self, x, y, c):
        if 0 <= x < N and 0 <= y < N:
            self.p[y][x] = 0xFF000000 | c

    def rect(self, x, y, an, al, c):
        for j in range(y, y + al):
            for i in range(x, x + an):
                self.punto(i, j, c)

    def circulo(self, cx, cy, r, c):
        for j in range(N):
            for i in range(N):
                if (i + 0.5 - cx) ** 2 + (j + 0.5 - cy) ** 2 <= r * r:
                    self.punto(i, j, c)

    def redondo(self, x, y, an, al, c):
        self.rect(x + 1, y, an - 2, al, c)
        self.rect(x, y + 1, an, al - 2, c)


def cruceta(z, cx, cy, c, luz):
    z.rect(cx - 1, cy - 4, 3, 9, c)
    z.rect(cx - 4, cy - 1, 9, 3, c)
    z.punto(cx, cy - 3, luz)
    z.punto(cx - 3, cy, luz)


def nes():
    z = Lienzo()
    z.redondo(1, 9, 30, 15, 0x3A3A40)          # el borde
    z.redondo(2, 10, 28, 13, 0xC9C6C0)         # el cuerpo, gris claro
    z.rect(11, 13, 10, 7, 0x2B2B30)            # la franja oscura del medio
    z.rect(12, 17, 3, 1, 0x8A8A90)             # Select y Start
    z.rect(17, 17, 3, 1, 0x8A8A90)
    z.rect(4, 12, 9, 9, 0xC9C6C0)
    cruceta(z, 7, 16, 0x1E1E22, 0x55555C)
    z.circulo(23.5, 17.5, 2.3, 0x9E1B22)      # B
    z.circulo(28.0, 16.0, 2.3, 0x9E1B22)      # A
    z.punto(23, 16, 0xE06060)
    z.punto(27, 15, 0xE06060)
    return z.p


def sms():
    z = Lienzo()
    z.redondo(1, 9, 30, 15, 0x6A6A72)          # el borde
    z.redondo(2, 10, 28, 13, 0x1C1C22)         # el cuerpo, negro
    z.rect(3, 11, 26, 1, 0x34343C)
    cruceta(z, 8, 16, 0x50505A, 0x7A7A86)
    z.redondo(18, 14, 5, 5, 0xD0D0D8)          # el botón 1, cuadrado
    z.redondo(24, 14, 5, 5, 0xD0D0D8)          # el botón 2
    # «1» y «2», en pequeño
    for x, y in ((20, 15), (20, 16), (20, 17), (19, 15)):
        z.punto(x, y, 0x1C1C22)
    for x, y in ((25, 15), (26, 15), (27, 16), (26, 17), (25, 17), (27, 17)):
        z.punto(x, y, 0x1C1C22)
    z.rect(4, 20, 6, 1, 0xB03030)              # la franja roja de abajo
    return z.p


def zx():
    """Hispa-Spectrum: un ordenador de teclado de goma (negro, teclas grises)
    con una cinta de casete delante (las de cargar los juegos)."""
    z = Lienzo()
    z.redondo(1, 6, 30, 14, 0x5A5A62)          # el borde
    z.redondo(2, 7, 28, 12, 0x18181C)          # el cuerpo, negro
    for f in range(4):                         # cuatro filas de teclas
        for k in range(9 if f < 3 else 8):
            z.rect(4 + k * 3 + (f % 2), 9 + f * 2 + f, 2, 2, 0xA8A8B0)
    z.rect(25, 18, 4, 1, 0xA8A8B0)             # el espacio
    z.redondo(7, 21, 18, 10, 0x2B2B30)         # la cinta
    z.rect(8, 22, 16, 5, 0xE8E2D0)             # su etiqueta
    z.circulo(12.5, 24.5, 1.6, 0x2B2B30)       # las dos ruedas
    z.circulo(19.5, 24.5, 1.6, 0x2B2B30)
    z.rect(11, 28, 10, 2, 0x8A8A90)
    return z.p


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ('nes', 'sms', 'zx'):
        sys.exit('uso: hazicono.py nes|sms|zx SALIDA.ICP')
    p = {'nes': nes, 'sms': sms, 'zx': zx}[sys.argv[1]]()
    d = b'HPIC' + struct.pack('<II', N, N) + b''.join(struct.pack('<I', p[y][x]) for y in range(N) for x in range(N))
    with open(sys.argv[2], 'wb') as f:
        f.write(d)


if __name__ == '__main__':
    main()
