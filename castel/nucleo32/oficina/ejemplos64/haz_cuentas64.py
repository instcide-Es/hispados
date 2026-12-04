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
#   graficos.xlsx   dos gráficos como los guarda Excel (xl/drawings con
#                   twoCellAnchor, xl/charts/chartN.xml con mc:AlternateContent,
#                   cachés...): columnas apiladas con título y título del eje,
#                   y el combinado (columnas y la línea en el eje secundario)
#   graficos.ods    el combinado como LibreOffice: un draw:frame en la celda F2
#                   (table:end-cell-address) con «Object 1» (chart:class bar,
#                   una serie chart:line en el eje secundario-y)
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


GRAF = [("Mes", "Ventas", "Gastos", "Margen"), ("Ene", 1200, 800, 33), ("Feb", 1500, 900, 40), ("Mar", 1300, 1000, 23), ("Abr", 1800, 1100, 39)]


def graficos_xlsx():
    filas = {}
    for f, fl in enumerate(GRAF):
        filas[f] = [celda_x(f, c, v) for c, v in enumerate(fl)]
    hoja = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
            '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheetData>%s</sheetData>'
            '<pageMargins left="0.7" right="0.7" top="0.75" bottom="0.75" header="0.3" footer="0.3"/><drawing r:id="rId1"/></worksheet>'
            % ''.join('<row r="%d">%s</row>' % (f + 1, ''.join(filas[f])) for f in sorted(filas)))
    hoja_rels = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
                 '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                 '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing" Target="../drawings/drawing1.xml"/>'
                 '</Relationships>')

    def ancla(c0, co0, f0, fo0, c1, co1, f1, fo1, n):
        return ('<xdr:twoCellAnchor editAs="oneCell"><xdr:from><xdr:col>%d</xdr:col><xdr:colOff>%d</xdr:colOff><xdr:row>%d</xdr:row>'
                '<xdr:rowOff>%d</xdr:rowOff></xdr:from><xdr:to><xdr:col>%d</xdr:col><xdr:colOff>%d</xdr:colOff><xdr:row>%d</xdr:row>'
                '<xdr:rowOff>%d</xdr:rowOff></xdr:to><xdr:graphicFrame macro=""><xdr:nvGraphicFramePr><xdr:cNvPr id="%d" name="Gráfico %d">'
                '<a:extLst><a:ext uri="{FF2B5EF4-FFF2-40B4-BE49-F238E27FC236}"><a16:creationId xmlns:a16="http://schemas.microsoft.com/office/drawing/2014/main" id="{00000000-0000-0000-0000-00000000000%d}"/></a:ext></a:extLst>'
                '</xdr:cNvPr><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/></xdr:xfrm>'
                '<a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/chart"><c:chart '
                'xmlns:c="http://schemas.openxmlformats.org/drawingml/2006/chart" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
                'r:id="rId%d"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor>'
                % (c0, co0, f0, fo0, c1, co1, f1, fo1, n + 1, n, n, n))
    dib = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
           '<xdr:wsDr xmlns:xdr="http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing" '
           'xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">'
           + ancla(5, 152400, 1, 76200, 12, 0, 16, 0, 1) + ancla(5, 0, 18, 0, 13, 0, 33, 0, 2) + '</xdr:wsDr>')
    dib_rels = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
                '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart" Target="../charts/chart2.xml"/>'
                '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart" Target="../charts/chart1.xml"/>'
                '</Relationships>')

    def serie(i, col):
        n = len(GRAF) - 1
        return ('<c:ser><c:idx val="%d"/><c:order val="%d"/><c:tx><c:strRef><c:f>Hoja1!$%s$1</c:f><c:strCache><c:ptCount val="1"/>'
                '<c:pt idx="0"><c:v>%s</c:v></c:pt></c:strCache></c:strRef></c:tx><c:spPr><a:solidFill><a:schemeClr val="accent%d"/></a:solidFill></c:spPr>'
                '<c:cat><c:strRef><c:f>Hoja1!$A$2:$A$%d</c:f></c:strRef></c:cat><c:val><c:numRef><c:f>Hoja1!$%s$2:$%s$%d</c:f>'
                '<c:numCache><c:formatCode>General</c:formatCode><c:ptCount val="%d"/></c:numCache></c:numRef></c:val></c:ser>'
                % (i, i, col, GRAF[0]["ABCD".index(col)], i + 1, n + 1, col, col, n + 1, n))

    def eje(cat, id_, cruza, pos, extra=''):
        t = 'catAx' if cat else 'valAx'
        return ('<c:%s><c:axId val="%d"/><c:scaling><c:orientation val="minMax"/></c:scaling><c:delete val="0"/><c:axPos val="%s"/>%s'
                '<c:numFmt formatCode="General" sourceLinked="1"/><c:majorTickMark val="none"/><c:minorTickMark val="none"/>'
                '<c:tickLblPos val="nextTo"/><c:crossAx val="%d"/><c:crosses val="%s"/>%s</c:%s>'
                % (t, id_, pos, extra, cruza, 'max' if pos == 'r' else 'autoZero',
                   '<c:auto val="1"/><c:lblAlgn val="ctr"/><c:lblOffset val="100"/><c:noMultiLvlLbl val="0"/>' if cat else '<c:crossBetween val="between"/>', t))
    cab = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
           '<c:chartSpace xmlns:c="http://schemas.openxmlformats.org/drawingml/2006/chart" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
           'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:c16r2="http://schemas.microsoft.com/office/drawing/2015/06/chart">'
           '<c:date1904 val="0"/><c:lang val="es-ES"/><c:roundedCorners val="0"/>'
           '<mc:AlternateContent xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006"><mc:Choice Requires="c14" '
           'xmlns:c14="http://schemas.microsoft.com/office/drawing/2007/8/2/chart"><c14:style val="102"/></mc:Choice><mc:Fallback><c:style val="2"/>'
           '</mc:Fallback></mc:AlternateContent><c:chart>')
    tit = ('<c:title><c:tx><c:rich><a:bodyPr rot="0" spcFirstLastPara="1" vertOverflow="ellipsis" wrap="square" anchor="ctr" anchorCtr="1"/>'
           '<a:lstStyle/><a:p><a:pPr><a:defRPr sz="1400" b="0"/></a:pPr><a:r><a:rPr lang="es-ES"/><a:t>%s</a:t></a:r>'
           '<a:r><a:rPr lang="es-ES"/><a:t>%s</a:t></a:r></a:p></c:rich></c:tx><c:overlay val="0"/></c:title>')
    pie = ('<c:legend><c:legendPos val="%s"/><c:overlay val="0"/></c:legend><c:plotVisOnly val="1"/><c:dispBlanksAs val="gap"/></c:chart>'
           '<c:txPr><a:bodyPr/><a:lstStyle/><a:p><a:pPr><a:defRPr/></a:pPr><a:endParaRPr lang="es-ES"/></a:p></c:txPr></c:chartSpace>')
    g1 = (cab + tit % ("Ventas y ", "gastos") + '<c:autoTitleDeleted val="0"/><c:plotArea><c:layout/><c:barChart><c:barDir val="col"/>'
          '<c:grouping val="stacked"/><c:varyColors val="0"/>' + serie(0, "B") + serie(1, "C") +
          '<c:gapWidth val="150"/><c:overlap val="100"/><c:axId val="123"/><c:axId val="456"/></c:barChart>'
          + eje(1, 123, 456, "b", tit.replace('<c:title>', '<c:title>') % ("Mes", "es")) + eje(0, 456, 123, "l", '<c:majorGridlines/>')
          + '</c:plotArea>' + pie % "b")
    g2 = (cab + '<c:autoTitleDeleted val="1"/><c:plotArea><c:layout/><c:barChart><c:barDir val="col"/><c:grouping val="clustered"/>'
          '<c:varyColors val="0"/>' + serie(0, "B") + '<c:gapWidth val="219"/><c:axId val="11"/><c:axId val="22"/></c:barChart>'
          '<c:lineChart><c:grouping val="standard"/><c:varyColors val="0"/>' + serie(1, "D") +
          '<c:marker val="1"/><c:axId val="33"/><c:axId val="44"/></c:lineChart>'
          + eje(1, 11, 22, "b") + eje(0, 22, 11, "l", '<c:majorGridlines/>') + eje(1, 33, 44, "b").replace('<c:delete val="0"/>', '<c:delete val="1"/>')
          + eje(0, 44, 33, "r") + '</c:plotArea>' + pie % "r")
    ct = CT % ('<Override PartName="/xl/drawings/drawing1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawing+xml"/>'
               '<Override PartName="/xl/charts/chart1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.chart+xml"/>'
               '<Override PartName="/xl/charts/chart2.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.chart+xml"/>')
    zip_(os.path.join(SAL, 'graficos.xlsx'), [
        ('[Content_Types].xml', ct), ('_rels/.rels', RELS), ('xl/workbook.xml', LIBRO % 'Hoja1'),
        ('xl/_rels/workbook.xml.rels', LIBRO_RELS % ''), ('xl/worksheets/sheet1.xml', hoja),
        ('xl/worksheets/_rels/sheet1.xml.rels', hoja_rels), ('xl/drawings/drawing1.xml', dib),
        ('xl/drawings/_rels/drawing1.xml.rels', dib_rels), ('xl/charts/chart1.xml', g1), ('xl/charts/chart2.xml', g2)])


def graficos_ods():
    x = []
    for i, fl in enumerate(GRAF):
        cs = [celda_o(v) for v in fl]
        if i == 1:
            cs += [celda_o(None), '<table:table-cell><draw:frame draw:z-index="0" draw:name="Object 1" svg:width="12cm" svg:height="7cm" '
                   'svg:x="0.2cm" svg:y="0.1cm" table:end-cell-address="Hoja1.L16" table:end-x="0.1cm" table:end-y="0.1cm">'
                   '<draw:object draw:notify-on-update-of-ranges="Hoja1.A1:Hoja1.D5" xlink:href="./Object 1" xlink:type="simple" '
                   'xlink:show="embed" xlink:actuate="onLoad"><loext:p xmlns:loext="urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0"/>'
                   '</draw:object><draw:image xlink:href="./ObjectReplacements/Object 1" xlink:type="simple" xlink:show="embed" '
                   'xlink:actuate="onLoad"/></draw:frame></table:table-cell>']
        x.append('<table:table-row>%s</table:table-row>' % ''.join(cs))
    cont = ('<?xml version="1.0" encoding="UTF-8"?>\n<office:document-content %s><office:body><office:spreadsheet>'
            '<table:table table:name="Hoja1">%s</table:table></office:spreadsheet></office:body></office:document-content>'
            % (NS_ODS, ''.join(x)))
    obj = ('<?xml version="1.0" encoding="UTF-8"?>\n<office:document-content %s><office:automatic-styles>'
           '<style:style style:name="ch1" style:family="chart"><style:graphic-properties draw:stroke="none"/></style:style>'
           '<style:style style:name="ch3" style:family="chart"><style:chart-properties chart:include-hidden-cells="false" '
           'chart:auto-position="true" chart:auto-size="true" chart:vertical="false" chart:stacked="false" chart:right-angled-axes="true"/>'
           '</style:style></office:automatic-styles><office:body><office:chart>'
           '<chart:chart svg:width="12cm" svg:height="7cm" xlink:href=".." xlink:type="simple" chart:class="chart:bar" chart:style-name="ch1">'
           '<chart:title svg:x="4cm" svg:y="0.2cm"><text:p>Ventas y margen</text:p></chart:title>'
           '<chart:legend chart:legend-position="bottom" svg:x="3cm" svg:y="6.4cm" style:legend-expansion="wide"/>'
           '<chart:plot-area chart:style-name="ch3" table:cell-range-address="Hoja1.A1:Hoja1.A5 Hoja1.B1:Hoja1.B5 Hoja1.D1:Hoja1.D5" '
           'chart:data-source-has-labels="both">'
           '<chart:axis chart:dimension="x" chart:name="primary-x"><chart:title><text:p>Meses</text:p></chart:title>'
           '<chart:categories table:cell-range-address="Hoja1.A2:Hoja1.A5"/></chart:axis>'
           '<chart:axis chart:dimension="y" chart:name="primary-y"><chart:grid chart:class="major"/></chart:axis>'
           '<chart:axis chart:dimension="y" chart:name="secondary-y"/>'
           '<chart:series chart:values-cell-range-address="Hoja1.B2:Hoja1.B5" chart:label-cell-address="Hoja1.B1" chart:class="chart:bar">'
           '<chart:data-point chart:repeated="4"/></chart:series>'
           '<chart:series chart:values-cell-range-address="Hoja1.D2:Hoja1.D5" chart:label-cell-address="Hoja1.D1" chart:class="chart:line" '
           'chart:attached-axis="secondary-y"><chart:data-point chart:repeated="4"/></chart:series>'
           '<chart:wall/><chart:floor/></chart:plot-area>'
           '<table:table table:name="local-table"><table:table-header-columns><table:table-column/></table:table-header-columns></table:table>'
           '</chart:chart></office:chart></office:body></office:document-content>' % NS_ODS)
    man = manifiesto('<manifest:file-entry manifest:full-path="Object 1/" manifest:version="1.3" '
                     'manifest:media-type="application/vnd.oasis.opendocument.chart"/>'
                     '<manifest:file-entry manifest:full-path="Object 1/content.xml" manifest:media-type="text/xml"/>')
    zip_(os.path.join(SAL, 'graficos.ods'), [('mimetype', 'application/vnd.oasis.opendocument.spreadsheet'),
                                             ('META-INF/manifest.xml', man), ('content.xml', cont), ('Object 1/content.xml', obj)])


matrices_xlsx()
matrices_ods()
graficos_xlsx()
graficos_ods()
