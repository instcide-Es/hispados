#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/haz_iconos.py [CARPETA]: los iconos de 32 x 32 de los
# programas de la oficina 2 de Hispa-Pentium (presenta32.png, publica32.png,
# facturas32.png, datos32.png, lector32.png), con el estilo de los de Pluma
# 2 y Cuentas 2 (el borde azul oscuro, la hoja blanca). Cada uno, con su
# forma: no se distinguen solo por el color. Pide Pillow; los PNG van en el
# repositorio (esto es para rehacerlos).
import sys, os
from PIL import Image, ImageDraw

B = (36, 50, 71, 255)        # el borde
H = (255, 255, 255, 255)     # la hoja
G = (150, 162, 180, 255)     # las líneas de texto
AZ = (59, 116, 214, 255)
NA = (232, 138, 44, 255)
VE = (52, 150, 83, 255)
AM = (242, 193, 78, 255)
RO = (203, 62, 62, 255)
MO = (122, 88, 190, 255)


def nuevo():
    i = Image.new('RGBA', (32, 32), (0, 0, 0, 0))
    return i, ImageDraw.Draw(i)


def hoja(d, x0=5, y0=2, x1=26, y1=29, pico=6):
    # una hoja con la esquina doblada
    d.polygon([(x0, y0), (x1 - pico, y0), (x1, y0 + pico), (x1, y1), (x0, y1)], fill=H, outline=B)
    d.line([(x0, y0), (x1 - pico, y0), (x1, y0 + pico), (x1, y1), (x0, y1), (x0, y0)], fill=B, width=2)
    d.polygon([(x1 - pico, y0), (x1 - pico, y0 + pico), (x1, y0 + pico)], fill=(214, 221, 232, 255), outline=B)


def presenta():
    i, d = nuevo()
    # la pantalla de proyectar, con su pie
    d.rectangle([2, 3, 29, 22], fill=H, outline=B, width=2)
    d.rectangle([2, 3, 29, 6], fill=NA, outline=B)
    d.rectangle([6, 9, 17, 10], fill=B)                       # el título
    d.rectangle([6, 13, 9, 19], fill=AZ); d.rectangle([11, 15, 14, 19], fill=NA); d.rectangle([16, 12, 19, 19], fill=VE)
    d.ellipse([21, 10, 27, 16], fill=AM, outline=B)           # un gráfico de tarta
    d.line([(15, 23), (15, 27)], fill=B, width=2)
    d.line([(15, 26), (8, 30)], fill=B, width=2); d.line([(16, 26), (23, 30)], fill=B, width=2)
    return i


def publica():
    i, d = nuevo()
    # un cartel: la foto arriba y dos columnas debajo, y un tríptico detrás
    d.polygon([(9, 1), (29, 4), (29, 27), (9, 24)], fill=(214, 221, 232, 255), outline=B)
    d.rectangle([2, 5, 22, 30], fill=H, outline=B, width=2)
    d.rectangle([5, 8, 19, 16], fill=MO, outline=B)
    d.polygon([(6, 15), (10, 11), (13, 14), (15, 12), (18, 15)], fill=AM)   # unas montañas
    d.ellipse([15, 9, 17, 11], fill=H)
    for y in (19, 22, 25):
        d.line([(5, y), (11, y)], fill=G); d.line([(13, y), (19, y)], fill=G)
    d.line([(5, 27), (9, 27)], fill=G); d.line([(13, 27), (17, 27)], fill=G)
    return i


def facturas():
    i, d = nuevo()
    hoja(d)
    # el euro, las líneas y el total recuadrado
    d.arc([8, 6, 18, 16], 40, 320, fill=VE, width=2)
    d.line([(7, 10), (14, 10)], fill=VE, width=1); d.line([(7, 12), (14, 12)], fill=VE, width=1)
    for y in (19, 22):
        d.line([(8, y), (16, y)], fill=G); d.line([(19, y), (23, y)], fill=G)
    d.rectangle([17, 24, 24, 27], fill=VE, outline=B)
    d.line([(8, 26), (14, 26)], fill=B)
    return i


def datos():
    i, d = nuevo()
    # el cilindro de la base de datos, de tres pisos, y una tabla delante
    for k, y in enumerate((17, 10, 3)):
        d.rectangle([4, y + 3, 21, y + 8], fill=AZ)
        d.line([(4, y + 3), (4, y + 8)], fill=B, width=2); d.line([(21, y + 3), (21, y + 8)], fill=B, width=2)
        d.ellipse([4, y + 5, 21, y + 11], fill=AZ, outline=B, width=2)
        d.ellipse([4, y, 21, y + 6], fill=(140, 180, 240, 255), outline=B, width=2)
    d.rectangle([4, 20, 21, 22], fill=AZ)
    d.line([(4, 20), (4, 24)], fill=B, width=2); d.line([(21, 20), (21, 24)], fill=B, width=2)
    d.rectangle([15, 16, 30, 30], fill=H, outline=B, width=2)
    d.rectangle([15, 16, 30, 20], fill=AM, outline=B)
    d.line([(15, 25), (30, 25)], fill=B); d.line([(22, 16), (22, 30)], fill=B)
    return i


def lector():
    i, d = nuevo()
    hoja(d, 3, 2, 22, 29)
    for y in (9, 12, 15, 18, 21, 24):
        d.line([(6, y), (17 if y != 24 else 12, y)], fill=G)
    d.rectangle([6, 5, 13, 6], fill=RO)
    # la lupa
    d.ellipse([13, 11, 27, 25], fill=(210, 230, 250, 255), outline=B, width=3)
    d.line([(25, 24), (30, 29)], fill=B, width=4)
    d.arc([16, 14, 24, 22], 180, 270, fill=H, width=1)
    return i


if __name__ == '__main__':
    c = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    for n, f in (('presenta', presenta), ('publica', publica), ('facturas', facturas), ('datos', datos), ('lector', lector)):
        f().save(os.path.join(c, n + '32.png'))
