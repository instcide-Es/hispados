#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# hazcasos.py - (CHROMEBOOK) hace casos.txt, lo que lee CBPRUEBA.BIN
# (nucleo32/ucbprue.cas) en castel/pruebas_chromebook.sh: tablas SMBIOS de
# ejemplo (un Chromebook con coreboot, tabletas, un portátil corriente,
# tablas rotas) e informes del touchpad de Elan hechos a mano con su
# protocolo (elan.cas). Uso: python3 hazcasos.py > casos.txt
import sys


def ficha(tipo, fijo, textos):
    """una ficha del SMBIOS: su parte fija (sin la cabecera) y sus textos"""
    c = bytes([tipo, 4 + len(fijo), tipo, 0]) + bytes(fijo)
    t = b''.join(x.encode('ascii') + b'\0' for x in textos)
    return c + (t if t else b'\0') + b'\0'


def tabla(bios, fabricante, producto, caja, final=True):
    t = b''
    if bios is not None:
        # la 0: el fabricante de la BIOS (texto 1), su versión (2)...
        t += ficha(0, [1, 2, 0, 0xE0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0], [bios, 'version', '01/01/2026'])
    # la 1: fabricante (1), producto (2), versión (3), serie (4)
    t += ficha(1, [1, 2, 3, 4] + [0] * 16 + [6, 0, 0], [fabricante, producto, '1.0', 'serie'])
    if caja is not None:
        # la 3: fabricante (1), la clase de la caja...
        t += ficha(3, [1, caja, 0, 0, 0, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0], [fabricante])
    if final:
        t += ficha(127, [], [])
    return t


def sale(titulo, t):
    print('# ' + titulo)
    print('-')
    for i in range(0, len(t), 32):
        print('s ' + ' '.join('%02X' % b for b in t[i:i + 32]))
    print('?')


def informe(dedos, boton=False, cerca=False, ident=0x5D):
    """dedos: lista de (ranura, x, y, ancho, alto, presión)"""
    p = bytearray(34)
    p[0] = 34
    p[2] = ident
    p[3] = 1 if boton else 0
    q = 4
    for (r, x, y, an, al, pr) in sorted(dedos):
        p[3] |= 8 << r
        p[q] = ((x >> 8) & 0x0F) << 4 | ((y >> 8) & 0x0F)
        p[q + 1] = x & 0xFF
        p[q + 2] = y & 0xFF
        p[q + 3] = (an & 15) << 4 | (al & 15)
        p[q + 4] = pr
        q += 5
    if cerca:
        p[30] |= 0x40
    return bytes(p)


def elan(titulo, p):
    print('# ' + titulo)
    print('e ' + ' '.join('%02X' % b for b in p))


sale('el Dell Chromebook 11 3120 «Candy» con el firmware de MrChromebox (coreboot)', tabla('coreboot', 'GOOGLE', 'Candy', 9))
sale('otro Chromebook: fabricante «Google» en minúsculas, BIOS de otro, caja de notebook', tabla('Insyde', 'Google', 'Banjo', 10))
sale('un portátil con coreboot que no es de Google', tabla('coreboot', 'Purism', 'Librem 13', 10))
sale('la tableta Acer One 10 (BIOS de Insyde): una tableta, como hasta ahora', tabla('INSYDE Corp.', 'Acer', 'One S1003', 32))
sale('una tableta Bay Trail cualquiera que dice ser un «notebook»: no es Chromebook', tabla('American Megatrends Inc.', 'Medion', 'S2217', 10))
sale('una tableta con coreboot (caja 30): tableta', tabla('coreboot', 'GOOGLE', 'Tableta', 30))
sale('sin la ficha de la BIOS ni la de la caja: vale el fabricante', tabla(None, 'GOOGLE', 'Candy', None))
t = tabla('coreboot', 'GOOGLE', 'Candy', 9)
sale('la tabla cortada a la mitad de la ficha del equipo: no se sale de ella', t[:40])
sale('una tabla vacía', b'')
sale('una ficha con el largo a cero (rota)', bytes([1, 0, 0, 0, 0, 0, 0, 0]))
sale('sin la ficha del final (127): se acaba con la tabla', tabla('coreboot', 'GOOGLE', 'Candy', 9, final=False))

print('# ---- el touchpad de Elan ----')
print('m 3052 1404')
elan('sin dedos ni botón', informe([]))
elan('un dedo en el centro', informe([(0, 1526, 702, 3, 3, 60)]))
elan('un dedo abajo a la izquierda (el origen) con el touchpad apretado', informe([(0, 0, 0, 2, 3, 80)], boton=True))
elan('un dedo arriba a la derecha (el tope)', informe([(0, 3052, 1404, 3, 2, 50)]))
elan('dos dedos (las ranuras 0 y 1)', informe([(0, 1000, 700, 3, 3, 60), (1, 2000, 800, 3, 3, 55)]))
elan('solo el segundo dedo (el primero se ha levantado): sus datos van los primeros', informe([(1, 2000, 800, 3, 3, 55)]))
elan('tres dedos', informe([(0, 500, 500, 3, 3, 60), (2, 1500, 600, 3, 3, 60), (4, 2500, 700, 3, 3, 60)]))
elan('cinco dedos', informe([(i, 300 + 500 * i, 400 + 100 * i, 2, 2, 40) for i in range(5)]))
elan('la palma (9 pistas de ancho)', informe([(0, 1500, 300, 9, 6, 120)]))
elan('un dedo cerca, sin tocar', informe([], cerca=True))
elan('X e Y de 12 bits (4095, 4095): se recortan a las medidas', informe([(0, 4095, 4095, 3, 3, 60)]))
elan('todo ceros: no había informe', bytes(34))
elan('todo FFh: no había informe', b'\xff' * 34)
elan('otro informe (5Eh): no se entiende', informe([(0, 100, 100, 3, 3, 60)], ident=0x5E))
elan('un informe corto (20 octetos)', informe([(0, 100, 100, 3, 3, 60)])[:20])
print('# ---- las órdenes ----')
for r in (0x0001, 0x0002, 0x0101, 0x0102, 0x0103, 0x0105, 0x0106, 0x0107, 0x0307):
    print('p %04X' % r)
print('w 0005 0100')
print('w 0300 0001')
print('w 0307 0000')
print('w 0005 0800')
