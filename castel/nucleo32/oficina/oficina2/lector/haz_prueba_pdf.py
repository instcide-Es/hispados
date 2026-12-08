#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/lector/haz_prueba_pdf.py SALIDA.pdf [xref-flujo]
# Un PDF de prueba para el Lector de Hispa-64 (pruebas_accesorios.sh): dos
# páginas A4 con texto («Solicitud de alta en la asociación», «cuota»...),
# un índice (/Outlines: «Datos» en la 1 y «Cuota» en la 2) y un formulario
# (/AcroForm): el campo de texto «nombre», la casilla «socio» (con su
# aspecto /Si y /Off) y los botones de opción «cuota» (anual y mensual).
# Con «xref-flujo», la tabla de los objetos va en un flujo (PDF 1.5), como
# los que hacen los programas de hoy. Escrito a mano: sin nada de fuera.
import sys
import zlib

sal = sys.argv[1]
flujo = len(sys.argv) > 2 and sys.argv[2] == 'xref-flujo'
obj = {}


def st(dic, datos):
    return dic.replace('LEN', str(len(datos))).encode('latin-1') + b'\nstream\n' + datos + b'\nendstream'


cont1 = (b'BT /F1 20 Tf 60 780 Td (Solicitud de alta en la asociaci\\363n) Tj ET\n'
         b'BT /F1 12 Tf 60 740 Td (Nombre y apellidos:) Tj ET\n'
         b'BT /F1 12 Tf 60 700 Td (Ya era socio antes:) Tj ET\n'
         b'0.5 w 180 735 m 520 735 l S\n')
cont2 = (b'BT /F1 20 Tf 60 780 Td (La cuota) Tj ET\n'
         b'BT /F1 12 Tf 60 740 Td (Anual: 30 euros. Mensual: 3 euros. La cuota se paga en caja.) Tj ET\n'
         b'BT /F1 12 Tf 80 700 Td (anual) Tj ET BT /F1 12 Tf 80 680 Td (mensual) Tj ET\n')
caja_si = b'q 0 g 2 2 m 6 6 l 12 0 l 4 w S Q'
caja_off = b''
punto_si = b'q 0 g 3 3 6 6 re f Q'

obj[1] = b'<</Type/Catalog/Pages 2 0 R/Outlines 20 0 R/AcroForm 30 0 R>>'
obj[2] = b'<</Type/Pages/Kids[3 0 R 4 0 R]/Count 2>>'
obj[3] = b'<</Type/Page/Parent 2 0 R/MediaBox[0 0 595 842]/Resources<</Font<</F1 5 0 R>>>>/Contents 6 0 R/Annots[31 0 R 32 0 R]>>'
obj[4] = b'<</Type/Page/Parent 2 0 R/MediaBox[0 0 595 842]/Resources<</Font<</F1 5 0 R>>>>/Contents 7 0 R/Annots[34 0 R 35 0 R]>>'
obj[5] = b'<</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>'
obj[6] = st('<</Length LEN>>', cont1)
obj[7] = st('<</Length LEN>>', cont2)
obj[20] = b'<</Type/Outlines/First 21 0 R/Last 22 0 R/Count 2>>'
obj[21] = b'<</Title(Datos)/Parent 20 0 R/Next 22 0 R/Dest[3 0 R/XYZ 0 842 0]>>'
obj[22] = b'<</Title(Cuota)/Parent 20 0 R/Prev 21 0 R/A<</S/GoTo/D[4 0 R/Fit]>>>>'
obj[30] = b'<</Fields[31 0 R 32 0 R 33 0 R]/DA(/Helv 0 Tf 0 g)/DR<</Font<</Helv 5 0 R>>>>>>'
obj[31] = b'<</Type/Annot/Subtype/Widget/FT/Tx/T(nombre)/Rect[180 733 520 751]/P 3 0 R/DA(/Helv 11 Tf 0 g)/F 4>>'
obj[32] = b'<</Type/Annot/Subtype/Widget/FT/Btn/T(socio)/Rect[180 696 194 710]/P 3 0 R/V/Off/AS/Off/AP<</N<</Si 40 0 R/Off 41 0 R>>>>/F 4>>'
obj[33] = b'<</FT/Btn/Ff 49152/T(cuota)/V/Off/Kids[34 0 R 35 0 R]>>'
obj[34] = b'<</Type/Annot/Subtype/Widget/Parent 33 0 R/Rect[62 697 74 709]/P 4 0 R/AS/Off/AP<</N<</anual 42 0 R/Off 41 0 R>>>>/F 4>>'
obj[35] = b'<</Type/Annot/Subtype/Widget/Parent 33 0 R/Rect[62 677 74 689]/P 4 0 R/AS/Off/AP<</N<</mensual 42 0 R/Off 41 0 R>>>>/F 4>>'
obj[40] = st('<</Type/XObject/Subtype/Form/BBox[0 0 14 14]/Length LEN>>', caja_si)
obj[41] = st('<</Type/XObject/Subtype/Form/BBox[0 0 14 14]/Length LEN>>', caja_off)
obj[42] = st('<</Type/XObject/Subtype/Form/BBox[0 0 12 12]/Length LEN>>', punto_si)
obj[50] = b'<</Title(Solicitud de alta)/Producer(haz_prueba_pdf.py)>>'

nmax = max(obj) + 1
out = bytearray(b'%PDF-1.5\n%\xe2\xe3\xcf\xd3\n')
pos = {}
for n in sorted(obj):
    pos[n] = len(out)
    out += b'%d 0 obj\n' % n + obj[n] + b'\nendobj\n'
xpos = len(out)
if not flujo:
    out += b'xref\n0 %d\n' % nmax
    out += b'0000000000 65535 f\r\n'
    for n in range(1, nmax):
        out += (b'%010d 00000 n\r\n' % pos[n]) if n in pos else b'0000000000 65535 f\r\n'
    out += b'trailer\n<</Size %d/Root 1 0 R/Info 50 0 R/ID[<0123456789ABCDEF0123456789ABCDEF><0123456789ABCDEF0123456789ABCDEF>]>>\n' % nmax
else:
    filas = b''
    for n in range(0, nmax + 1):
        if n == nmax:
            filas += bytes([1]) + xpos.to_bytes(4, 'big') + bytes([0])
        elif n in pos:
            filas += bytes([1]) + pos[n].to_bytes(4, 'big') + bytes([0])
        else:
            filas += bytes([0, 0, 0, 0, 0, 0])
    z = zlib.compress(filas)
    out += b'%d 0 obj\n<</Type/XRef/Size %d/W[1 4 1]/Root 1 0 R/Info 50 0 R/Filter/FlateDecode/Length %d/ID[<0123456789ABCDEF0123456789ABCDEF><0123456789ABCDEF0123456789ABCDEF>]>>\nstream\n' % (nmax, nmax + 1, len(z))
    out += z + b'\nendstream\nendobj\n'
out += b'startxref\n%d\n%%%%EOF\n' % xpos
open(sal, 'wb').write(out)
