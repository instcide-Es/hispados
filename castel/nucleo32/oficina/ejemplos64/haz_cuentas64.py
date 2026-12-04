#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# haz_cuentas64.py SALIDA: los libros de ejemplo de pruebas_cuentas64.sh
# (Cuentas de la Oficina 64: las matrices que se desbordan y los gráficos),
# hechos aquí con Python y sin nada más (zipfile y el XML a mano), como los
# guardan Excel 365 y LibreOffice:
#   matrices.xlsx   FILTER, SORT y UNIQUE como las guarda Excel 365: la fórmula
#                   con cm="1" y <f t="array" ref="...">, xl/metadata.xml, y
#                   las celdas de la matriz con sus valores detrás (aquí, a
#                   propósito, viejos: Cuentas los tiene que calcular)
#   matrices.ods    lo mismo como LibreOffice: COM.MICROSOFT.FILTER... con
#                   table:number-matrix-columns-spanned/rows-spanned
import os
import sys
import zipfile
from xml.sax.saxutils import escape

SAL = sys.argv[1]
os.makedirs(SAL, exist_ok=True)
FIJA = (2026, 12, 4, 12, 0, 0)


def zip_(ruta, archivos):
    with zipfile.ZipFile(ruta, 'w') as z:
        for n, d in archivos:
            zi = zipfile.ZipInfo(n, FIJA)
            zi.compress_type = zipfile.ZIP_STORED if n == 'mimetype' else zipfile.ZIP_DEFLATED
            z.writestr(zi, d)


SOCIOS = [("Carmen Ruiz", "Centro", 24), ("José Martín", "Playa", 12), ("Lucía Pérez", "Centro", 30),
          ("Àngel Puig", "Huerta", 18), ("Núria Bellver", "Playa", 22.5)]
CT = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
      '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
      '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
      '<Default Extension="xml" ContentType="application/xml"/>'
      '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
      '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
      '%s</Types>')
RELS = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>'
        '</Relationships>')
LIBRO = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
         '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
         'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
         '<sheets><sheet name="%s" sheetId="1" r:id="rId1"/></sheets></workbook>')
LIBRO_RELS = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
              '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
              '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
              '%s</Relationships>')


def ref(f, c):
    return '%s%d' % (chr(65 + c), f + 1)


def celda_x(f, c, v, extra=''):
    if isinstance(v, str):
        return '<c r="%s" t="inlineStr"%s><is><t>%s</t></is></c>' % (ref(f, c), extra, escape(v))
    return '<c r="%s"%s><v>%s</v></c>' % (ref(f, c), extra, v)


def datos_x():
    filas = {0: [celda_x(0, 0, "Socio"), celda_x(0, 1, "Barrio"), celda_x(0, 2, "Cuota")]}
    for i, (n, b, q) in enumerate(SOCIOS):
        filas[i + 1] = [celda_x(i + 1, 0, n), celda_x(i + 1, 1, b), celda_x(i + 1, 2, q)]
    return filas


def matrices_xlsx():
    filas = datos_x()
    # E2: FILTER (los de Centro), con lo de la matriz viejo; H2: SORT por la
    # cuota, de más a menos; J2: UNIQUE de los barrios
    filas[1].append('<c r="E2" t="str" cm="1"><f t="array" ref="E2:F3">_xlfn._xlws.FILTER(A2:B6,B2:B6=&quot;Centro&quot;)</f><v>viejo</v></c>')
    filas[1].append('<c r="F2"><v>999</v></c>')
    filas[2].append('<c r="E3" t="inlineStr"><is><t>viejo</t></is></c>')
    filas[2].append('<c r="F3"><v>999</v></c>')
    filas[1].append('<c r="H2" cm="1"><f t="array" ref="H2:H6">_xlfn._xlws.SORT(C2:C6,1,-1)</f><v>0</v></c>')
    for i in range(2, 6):
        filas[i].append('<c r="H%d"><v>0</v></c>' % (i + 1))
    filas[1].append('<c r="J2" t="str" cm="1"><f t="array" ref="J2:J4">_xlfn.UNIQUE(B2:B6)</f><v>x</v></c>')
    for i in range(2, 4):
        filas[i].append('<c r="J%d" t="inlineStr"><is><t>x</t></is></c>' % (i + 1))
    hoja = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
            '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>%s</sheetData></worksheet>'
            % ''.join('<row r="%d">%s</row>' % (f + 1, ''.join(filas[f])) for f in sorted(filas)))
    meta = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
            '<metadata xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
            'xmlns:xda="http://schemas.microsoft.com/office/spreadsheetml/2017/dynamicarray">'
            '<metadataTypes count="1"><metadataType name="XLDAPR" minSupportedVersion="120000" copy="1" pasteAll="1" '
            'pasteValues="1" merge="1" splitFirst="1" rowColShift="1" clearFormats="1" clearComments="1" assign="1" '
            'coerce="1" cellMeta="1"/></metadataTypes><futureMetadata name="XLDAPR" count="1"><bk><extLst>'
            '<ext uri="{bdbb8cdc-fa1e-496e-a857-3c3f30c029c3}"><xda:dynamicArrayProperties fDynamic="1" fCollapsed="0"/>'
            '</ext></extLst></bk></futureMetadata><cellMetadata count="1"><bk><rc t="1" v="0"/></bk></cellMetadata></metadata>')
    zip_(os.path.join(SAL, 'matrices.xlsx'), [
        ('[Content_Types].xml', CT % '<Override PartName="/xl/metadata.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheetMetadata+xml"/>'),
        ('_rels/.rels', RELS), ('xl/workbook.xml', LIBRO % 'Socios'),
        ('xl/_rels/workbook.xml.rels', LIBRO_RELS % '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/sheetMetadata" Target="metadata.xml"/>'),
        ('xl/worksheets/sheet1.xml', hoja), ('xl/metadata.xml', meta)])


NS_ODS = ('xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" '
          'xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" '
          'xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" '
          'xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" '
          'xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" '
          'xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" '
          'xmlns:xlink="http://www.w3.org/1999/xlink" '
          'xmlns:chart="urn:oasis:names:tc:opendocument:xmlns:chart:1.0" '
          'xmlns:of="urn:oasis:names:tc:opendocument:xmlns:of:1.2" office:version="1.3"')


def celda_o(v, extra=''):
    if v is None:
        return '<table:table-cell/>'
    if isinstance(v, str):
        return '<table:table-cell office:value-type="string"%s><text:p>%s</text:p></table:table-cell>' % (extra, escape(v))
    return '<table:table-cell office:value-type="float" office:value="%s"%s><text:p>%s</text:p></table:table-cell>' % (v, extra, v)


def manifiesto(extra=''):
    return ('<?xml version="1.0" encoding="UTF-8"?>\n'
            '<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.3">'
            '<manifest:file-entry manifest:full-path="/" manifest:media-type="application/vnd.oasis.opendocument.spreadsheet"/>'
            '<manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>%s</manifest:manifest>' % extra)


def matrices_ods():
    # A-C los datos; E2 FILTER (2 x 2, con lo de la matriz viejo); H2 SORT (5 x 1)
    fil = ' table:formula="of:=COM.MICROSOFT.FILTER([.A2:.B6];[.B2:.B6]=&quot;Centro&quot;)" ' \
          'table:number-matrix-columns-spanned="2" table:number-matrix-rows-spanned="2"'
    srt = ' table:formula="of:=COM.MICROSOFT.SORT([.C2:.C6];1;-1)" ' \
          'table:number-matrix-columns-spanned="1" table:number-matrix-rows-spanned="5"'
    filas = [["Socio", "Barrio", "Cuota"]] + [list(t) for t in SOCIOS]
    x = []
    for i, fl in enumerate(filas):
        cs = [celda_o(v) for v in fl] + [celda_o(None)]
        if i == 1:
            cs += [celda_o("viejo", fil), celda_o(999), celda_o(None), celda_o(0, srt)]
        elif i == 2:
            cs += [celda_o("viejo"), celda_o(999), celda_o(None), celda_o(0)]
        elif i >= 3:
            cs += [celda_o(None), celda_o(None), celda_o(None), celda_o(0)]
        x.append('<table:table-row>%s</table:table-row>' % ''.join(cs))
    cont = ('<?xml version="1.0" encoding="UTF-8"?>\n<office:document-content %s><office:body><office:spreadsheet>'
            '<table:table table:name="Socios">%s</table:table></office:spreadsheet></office:body></office:document-content>'
            % (NS_ODS, ''.join(x)))
    zip_(os.path.join(SAL, 'matrices.ods'), [('mimetype', 'application/vnd.oasis.opendocument.spreadsheet'),
                                             ('META-INF/manifest.xml', manifiesto()), ('content.xml', cont)])


matrices_xlsx()
matrices_ods()
