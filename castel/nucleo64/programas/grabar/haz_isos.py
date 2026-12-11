#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/grabar/haz_isos.py CARPETA - las imágenes de prueba del
# lector de discos de datos (discofs.c; docs/64/HISPA-64.md, sección 78), con
# genisoimage: iso9660.iso (ISO 9660 a secas, 8.3), joliet.iso (con Joliet,
# nombres largos con ñ) y udf.iso (UDF 1.02 con su ISO 9660 al lado). Y
# prueba.iso, la de grabar (unos 60 MB: un CD-R de verdad tarda ~1 minuto).
import os, subprocess, sys, tempfile
sal = os.path.abspath(sys.argv[1]); os.makedirs(sal, exist_ok=True)
grande = bytes(((k * 7 + k // 4096) & 0xFF) for k in range(1 << 20))
def arbol(d, iso):
    if iso:
        os.makedirs(os.path.join(d, 'CARPETA'))
        open(os.path.join(d, 'CARPETA', 'LEEME.TXT'), 'wb').write('Hola desde Hispa-64 ñ\n'.encode())
        open(os.path.join(d, 'GRANDE.BIN'), 'wb').write(grande)
    else:
        c = os.path.join(d, 'Carpeta con ñ'); os.makedirs(c)
        open(os.path.join(c, 'LEEME.txt'), 'wb').write('Hola desde Hispa-64 ñ\n'.encode())
        open(os.path.join(c, 'Señales y acentos áéíóú.txt'), 'wb').write(b'x' * 5000)
        open(os.path.join(d, 'grande.bin'), 'wb').write(grande)
for nombre, op, iso in (('iso9660.iso', [], True), ('joliet.iso', ['-J', '-joliet-long'], False), ('udf.iso', ['-udf'], False)):
    with tempfile.TemporaryDirectory() as t:
        arbol(t, iso)
        subprocess.run(['genisoimage', '-quiet', '-input-charset', 'utf-8', '-V', 'PRUEBA_' + nombre[:3].upper()] + op + ['-o', os.path.join(sal, nombre), t], check=True)
if len(sys.argv) > 2:
    # la imagen de grabar: un LEEME, una foto de bytes conocidos y relleno
    with tempfile.TemporaryDirectory() as t:
        open(os.path.join(t, 'LEEME.TXT'), 'wb').write(('Disco de prueba de Hispa-64: «Grabar disco».\r\n'
            'Si lee esto en otro ordenador, el disco se grabó bien.\r\nCopyright (C) 2026 Carlos Sanz y contribuidores.\r\n').encode('utf-8'))
        r = bytearray(); x = 12345
        while len(r) < int(sys.argv[2]) * 1048576:
            x = (x * 1103515245 + 12345) & 0xFFFFFFFF; r += x.to_bytes(4, 'little')
        open(os.path.join(t, 'relleno.bin'), 'wb').write(bytes(r))
        subprocess.run(['genisoimage', '-quiet', '-input-charset', 'utf-8', '-V', 'HISPA64 PRUEBA', '-J', '-joliet-long', '-r',
                        '-o', os.path.join(sal, 'prueba.iso'), t], check=True)
print('hechas en', sal)
