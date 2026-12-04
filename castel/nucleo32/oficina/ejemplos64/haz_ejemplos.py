#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# haz_ejemplos.py SALIDA: los documentos de ejemplo de las pruebas de la
# Oficina 64 (pruebas_letras.sh), hechos aquí, con Python y sin nada más
# (zipfile y el XML a mano, como los guarda Word y LibreOffice):
#   carta.docx, carta.odt   una circular con Calibri, Cambria, Times New
#                           Roman, Arial y Courier New (las letras que no
#                           están y se ven con las de las mismas medidas), una
#                           tabla con bordes, fondo y una celda de dos líneas,
#                           el encabezado y el pie con el número de página
#   cuotas.xlsx, cuotas.ods dos hojas: Socios (los datos) y Resumen (34
#                           fórmulas de las de siempre: SUMA, SI, BUSCARV,
#                           CONTAR.SI, SUMAR.SI.CONJUNTO, BUSCARX, UNIRCADENAS,
#                           fechas, texto, redondeo, PAGO, VF, VNA...)
#   cuotas.esperado         lo que tiene que dar cada fórmula (B1..B34 de
#                           Resumen), calculado a mano
# Las fórmulas del .XLSX llevan su valor guardado (<v>) como Excel; la prueba
# borra ese valor de su cabeza: Cuentas las calcula.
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


# ---------------------------------------------------------------- la hoja
SOCIOS = [("Carmen Ruiz", "Centro", 24, 43525), ("José Martín", "Playa", 12, 44362), ("Lucía Pérez", "Centro", 30, 42024),
          ("Àngel Puig", "Huerta", 18, 45178), ("Núria Bellver", "Playa", 22.5, 44165)]
# (qué, la fórmula en inglés con «,» -la de los .XLSX-, lo esperado)
F = [
    ("Suma", "SUM(Socios!C2:C6)", 106.5),
    ("Promedio", "AVERAGE(Socios!C2:C6)", 21.3),
    ("Si", 'IF(Socios!C2>20,"alta","baja")', "alta"),
    ("Buscarv", 'VLOOKUP("Playa",Socios!B2:C6,2,0)', 12),
    ("Contar.si", 'COUNTIF(Socios!B2:B6,"Centro")', 2),
    ("Sumar.si", 'SUMIF(Socios!B2:B6,"Centro",Socios!C2:C6)', 54),
    ("Sumar.si.conjunto", 'SUMIFS(Socios!C2:C6,Socios!B2:B6,"Playa",Socios!C2:C6,">15")', 22.5),
    ("Promedio.si.conjunto", 'AVERAGEIFS(Socios!C2:C6,Socios!B2:B6,"Centro")', 27),
    ("Max.si.conjunto", '_xlfn.MAXIFS(Socios!C2:C6,Socios!B2:B6,"Playa")', 22.5),
    ("Min.si.conjunto", '_xlfn.MINIFS(Socios!C2:C6,Socios!B2:B6,"Centro")', 24),
    ("Unircadenas", '_xlfn.TEXTJOIN(", ",TRUE,Socios!B2:B4)', "Centro, Playa, Centro"),
    ("Redondear", "ROUND(PI(),2)", 3.14),
    ("Redondear.mas", "ROUNDUP(2.341,1)", 2.4),
    ("Entero", "INT(-3.5)", -4),
    ("Año", "YEAR(Socios!D2)", 2019),
    ("Mes", "MONTH(Socios!D3)", 6),
    ("Diasem", "WEEKDAY(DATE(2026,12,4),2)", 5),
    ("Fin.mes", "EOMONTH(DATE(2026,2,10),0)-DATE(2026,1,1)", 58),
    ("Mayusc", "UPPER(Socios!A3)", "JOSÉ MARTÍN"),
    ("Izquierda", "LEFT(Socios!A5,5)", "Àngel"),
    ("Largo", "LEN(Socios!A6)", 13),
    ("Concatenar", 'CONCATENATE(Socios!A2," (",Socios!B2,")")', "Carmen Ruiz (Centro)"),
    ("Espacios", 'TRIM("  hola   mundo ")', "hola mundo"),
    ("Pago", "ROUND(PMT(0.05/12,12,-1000),2)", 85.61),
    ("Vf", "ROUND(FV(0.03,5,-100),2)", 530.91),
    ("Vna", "ROUND(NPV(0.1,100,200,300),2)", 481.59),
    ("Si.error", 'IFERROR(1/0,"sin dato")', "sin dato"),
    ("Indice y coincidir", "INDEX(Socios!A2:A6,MATCH(30,Socios!C2:C6,0))", "Lucía Pérez"),
    ("Max menos min", "MAX(Socios!C2:C6)-MIN(Socios!C2:C6)", 18),
    ("Contar.blanco", "COUNTBLANK(Socios!E1:E6)", 6),
    ("Buscarx", '_xlfn.XLOOKUP("Huerta",Socios!B2:B6,Socios!A2:A6,"no está")', "Àngel Puig"),
    ("Buscarx sin estar", '_xlfn.XLOOKUP("Mar",Socios!B2:B6,Socios!A2:A6,"no está")', "no está"),
    ("Buscarx el menor", '_xlfn.XLOOKUP(25,Socios!C2:C6,Socios!A2:A6,"",-1)', "Carmen Ruiz"),
    ("Buscarx el último", '_xlfn.XLOOKUP("Playa",Socios!B2:B6,Socios!C2:C6,"",0,-1)', 22.5),
]


def num(v):
    return ('%.10g' % v)


def esperado_txt(v):
    if isinstance(v, str):
        return v
    s = num(v)
    return s.replace('.', ',')


def xlsx():
    ss = []

    def si(t):
        if t not in ss:
            ss.append(t)
        return ss.index(t)

    def fila(r, celdas):
        return '<row r="%d">%s</row>' % (r, ''.join(celdas))

    def cs(ref, t):
        return '<c r="%s" t="s"><v>%d</v></c>' % (ref, si(t))

    def cn(ref, v, s=0):
        return '<c r="%s"%s><v>%s</v></c>' % (ref, ' s="1"' if s else '', num(v))

    hoja1 = [fila(1, [cs('A1', 'Nombre'), cs('B1', 'Barrio'), cs('C1', 'Cuota'), cs('D1', 'Alta')])]
    for i, (n, b, c, d) in enumerate(SOCIOS):
        r = i + 2
        hoja1.append(fila(r, [cs('A%d' % r, n), cs('B%d' % r, b), cn('C%d' % r, c), cn('D%d' % r, d, 1)]))
    hoja2 = [fila(1, [cs('A1', 'Qué'), cs('B1', 'Resultado')])]
    for i, (q, f, v) in enumerate(F):
        r = i + 2
        if isinstance(v, str):
            cel = '<c r="B%d" t="str"><f>%s</f><v>%s</v></c>' % (r, escape(f), escape(v))
        else:
            cel = '<c r="B%d"><f>%s</f><v>%s</v></c>' % (r, escape(f), num(v))
        hoja2.append(fila(r, [cs('A%d' % r, q), cel]))
    ws = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheetData>%s</sheetData></worksheet>'
    sst = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" count="%d" uniqueCount="%d">%s</sst>' % (
        len(ss), len(ss), ''.join('<si><t xml:space="preserve">%s</t></si>' % escape(t) for t in ss))
    estilos = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
               '<numFmts count="1"><numFmt numFmtId="164" formatCode="dd/mm/yyyy"/></numFmts>'
               '<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>'
               '<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>'
               '<borders count="1"><border/></borders><cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>'
               '<cellXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/><xf numFmtId="164" fontId="0" fillId="0" borderId="0" xfId="0" applyNumberFormat="1"/></cellXfs>'
               '</styleSheet>')
    libro = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
             '<sheets><sheet name="Socios" sheetId="1" r:id="rId1"/><sheet name="Resumen" sheetId="2" r:id="rId2"/></sheets></workbook>')
    rel_l = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
             '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
             '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet2.xml"/>'
             '<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>'
             '<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings" Target="sharedStrings.xml"/>'
             '</Relationships>')
    tipos = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/>'
             '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
             '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
             '<Override PartName="/xl/worksheets/sheet2.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
             '<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>'
             '<Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/></Types>')
    rel = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
           '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>')
    a = [('[Content_Types].xml', tipos), ('_rels/.rels', rel), ('xl/workbook.xml', libro), ('xl/_rels/workbook.xml.rels', rel_l),
         ('xl/styles.xml', estilos), ('xl/worksheets/sheet1.xml', ws % ''.join(hoja1)), ('xl/worksheets/sheet2.xml', ws % ''.join(hoja2))]
    a.append(('xl/sharedStrings.xml', sst))
    zip_(os.path.join(SAL, 'cuotas.xlsx'), a)


def a_of(f):
    """de la fórmula de Excel a OpenFormula (lo justo para estas)"""
    import re
    f = f.replace('_xlfn.', 'COM.MICROSOFT.').replace('COM.MICROSOFT.TEXTJOIN(", ",TRUE', 'COM.MICROSOFT.TEXTJOIN(", ";1')
    f = re.sub(r'Socios!([A-Z]+\d+):([A-Z]+\d+)', r'[$Socios.\1:.\2]', f)
    f = re.sub(r'Socios!([A-Z]+\d+)', r'[$Socios.\1]', f)
    # las comas de los argumentos (fuera de las comillas) pasan a «;»
    o, dentro = '', False
    for ch in f:
        if ch == '"':
            dentro = not dentro
        o += ';' if ch == ',' and not dentro else ch
    return o


ODF_NS = ('xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" '
          'xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" '
          'xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" '
          'xmlns:number="urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0" xmlns:of="urn:oasis:names:tc:opendocument:xmlns:of:1.2"')


def manifiesto(tipo):
    return ('<?xml version="1.0" encoding="UTF-8"?>\n<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.3">'
            '<manifest:file-entry manifest:full-path="/" manifest:media-type="%s"/>'
            '<manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>'
            '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/></manifest:manifest>' % tipo)


def ods():
    import datetime

    def cs(t):
        return '<table:table-cell office:value-type="string"><text:p>%s</text:p></table:table-cell>' % escape(t)

    def cn(v):
        return '<table:table-cell office:value-type="float" office:value="%s"><text:p>%s</text:p></table:table-cell>' % (num(v), num(v))

    def cd(serie):
        d = datetime.date(1899, 12, 30) + datetime.timedelta(days=serie)
        return '<table:table-cell table:style-name="ce1" office:value-type="date" office:date-value="%s"><text:p>%s</text:p></table:table-cell>' % (d.isoformat(), d.strftime('%d/%m/%Y'))

    h1 = ['<table:table-row>%s</table:table-row>' % ''.join(cs(x) for x in ('Nombre', 'Barrio', 'Cuota', 'Alta'))]
    for n, b, c, d in SOCIOS:
        h1.append('<table:table-row>%s%s%s%s</table:table-row>' % (cs(n), cs(b), cn(c), cd(d)))
    h2 = ['<table:table-row>%s%s</table:table-row>' % (cs('Qué'), cs('Resultado'))]
    for q, f, v in F:
        h2.append('<table:table-row>%s<table:table-cell table:formula="of:=%s"><text:p></text:p></table:table-cell></table:table-row>' % (cs(q), escape(a_of(f), {'"': '&quot;'})))
    contenido = ('<?xml version="1.0" encoding="UTF-8"?>\n<office:document-content %s office:version="1.3"><office:automatic-styles>'
                 '<number:date-style style:name="N37"><number:day number:style="long"/><number:text>/</number:text><number:month number:style="long"/>'
                 '<number:text>/</number:text><number:year number:style="long"/></number:date-style>'
                 '<style:style style:name="ce1" style:family="table-cell" style:data-style-name="N37"/></office:automatic-styles>'
                 '<office:body><office:spreadsheet><table:table table:name="Socios">%s</table:table><table:table table:name="Resumen">%s</table:table>'
                 '</office:spreadsheet></office:body></office:document-content>') % (ODF_NS, ''.join(h1), ''.join(h2))
    estilos = '<?xml version="1.0" encoding="UTF-8"?>\n<office:document-styles %s office:version="1.3"/>' % ODF_NS
    zip_(os.path.join(SAL, 'cuotas.ods'), [('mimetype', 'application/vnd.oasis.opendocument.spreadsheet'),
                                           ('META-INF/manifest.xml', manifiesto('application/vnd.oasis.opendocument.spreadsheet')),
                                           ('content.xml', contenido), ('styles.xml', estilos)])


# ---------------------------------------------------------------- la carta
PARRAFOS = [
    ("Cambria", 32, True, "Convocatoria de la asamblea"),
    ("Calibri", 22, False, "Querida socia, querido socio: el veloz murciélago hindú comía feliz cardillo y kiwi. Este párrafo va en Calibri. "
     "¿Vendrás? ¡Te esperamos! La cuota es de 25 €; el col·legi, la plaça i l’Ajuntament."),
    ("Times New Roman", 24, False, "Este va en Times New Roman: Ñandú, cigüeña y pingüino."),
    ("Arial", 22, False, "Y este en Arial: la reunión será el martes 15 a las 18:30 en el local social."),
    ("Courier New", 20, False, "Courier New: código 1234-ABCD."),
]
TABLA = [["Socio", "Barrio", "Cuota"], ["Carmen Ruiz\n(socia desde 1998)", "Centro", "24,00 €"], ["José Martín", "Playa", "12,00 €"]]


def docx():
    def run(fam, tam, neg, t):
        rpr = '<w:rPr><w:rFonts w:ascii="%s" w:hAnsi="%s" w:cs="%s"/>%s<w:sz w:val="%d"/></w:rPr>' % (fam, fam, fam, '<w:b/>' if neg else '', tam)
        return '<w:r>%s<w:t xml:space="preserve">%s</w:t></w:r>' % (rpr, escape(t))

    cuerpo = []
    for fam, tam, neg, t in PARRAFOS[:4]:
        cuerpo.append('<w:p>%s%s</w:p>' % ('<w:pPr><w:pStyle w:val="Ttulo1"/></w:pPr>' if neg else '', run(fam, tam, neg, t)))
    filas = []
    for i, fila in enumerate(TABLA):
        celdas = []
        for t in fila:
            sh = '<w:shd w:val="clear" w:color="auto" w:fill="D9E2F3"/>' if i == 0 else ''
            ps = ''.join('<w:p>%s</w:p>' % run("Calibri", 22, i == 0, x) for x in t.split('\n'))
            celdas.append('<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/>%s</w:tcPr>%s</w:tc>' % (sh, ps))
        filas.append('<w:tr>%s</w:tr>' % ''.join(celdas))
    b = '<w:top w:val="single" w:sz="4" w:color="000000"/><w:left w:val="single" w:sz="4" w:color="000000"/><w:bottom w:val="single" w:sz="4" w:color="000000"/><w:right w:val="single" w:sz="4" w:color="000000"/><w:insideH w:val="single" w:sz="4" w:color="000000"/><w:insideV w:val="single" w:sz="4" w:color="000000"/>'
    cuerpo.append('<w:tbl><w:tblPr><w:tblW w:w="9000" w:type="dxa"/><w:tblBorders>%s</w:tblBorders></w:tblPr><w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>%s</w:tbl>' % (b, ''.join(filas)))
    fam, tam, neg, t = PARRAFOS[4]
    cuerpo.append('<w:p>%s</w:p>' % run(fam, tam, neg, t))
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'
    sect = ('<w:sectPr><w:headerReference w:type="default" r:id="rId2"/><w:footerReference w:type="default" r:id="rId3"/>'
            '<w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1134" w:right="1417" w:bottom="1134" w:left="1417" w:header="709" w:footer="709" w:gutter="0"/></w:sectPr>')
    doc = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<w:document %s><w:body>%s%s</w:body></w:document>' % (W, ''.join(cuerpo), sect)
    cab = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<w:hdr %s><w:p><w:pPr><w:jc w:val="center"/></w:pPr>%s</w:p></w:hdr>' % (W, run("Arial", 18, False, "Asociación de Vecinos · Circular de diciembre"))
    pie = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<w:ftr %s><w:p><w:pPr><w:jc w:val="center"/></w:pPr>%s'
           '<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r>'
           '<w:r><w:t>1</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p></w:ftr>') % (W, run("Arial", 18, False, "Página "))
    estilos = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<w:styles %s><w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri"/>'
               '<w:sz w:val="22"/></w:rPr></w:rPrDefault></w:docDefaults><w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>'
               '<w:style w:type="paragraph" w:styleId="Ttulo1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:pPr><w:outlineLvl w:val="0"/></w:pPr>'
               '<w:rPr><w:b/><w:color w:val="1F3864"/><w:sz w:val="32"/></w:rPr></w:style></w:styles>') % W
    rels = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="header1.xml"/>'
            '<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer" Target="footer1.xml"/></Relationships>')
    tipos = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/>'
             '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
             '<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>'
             '<Override PartName="/word/header1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>'
             '<Override PartName="/word/footer1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"/></Types>')
    rel = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
           '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>')
    zip_(os.path.join(SAL, 'carta.docx'), [('[Content_Types].xml', tipos), ('_rels/.rels', rel), ('word/document.xml', doc), ('word/styles.xml', estilos),
                                           ('word/_rels/document.xml.rels', rels), ('word/header1.xml', cab), ('word/footer1.xml', pie)])


def odt():
    caras = ''.join('<style:font-face style:name="%s" svg:font-family="&apos;%s&apos;"/>' % (f, f) for f in ("Calibri", "Cambria", "Times New Roman", "Arial", "Courier New"))
    auto = []
    for i, (fam, tam, neg, t) in enumerate(PARRAFOS):
        auto.append('<style:style style:name="P%d" style:family="paragraph"><style:text-properties style:font-name="%s" fo:font-size="%spt"%s/></style:style>'
                    % (i, fam, num(tam / 2), ' fo:font-weight="bold"' if neg else ''))
    auto.append('<style:style style:name="Cab" style:family="table-cell"><style:table-cell-properties fo:background-color="#d9e2f3" fo:padding="0.1cm" fo:border="0.5pt solid #000000"/></style:style>')
    auto.append('<style:style style:name="Cel" style:family="table-cell"><style:table-cell-properties fo:padding="0.1cm" fo:border="0.5pt solid #000000"/></style:style>')
    cuerpo = ['<text:h text:style-name="P0" text:outline-level="1">%s</text:h>' % escape(PARRAFOS[0][3])]
    for i in range(1, 4):
        cuerpo.append('<text:p text:style-name="P%d">%s</text:p>' % (i, escape(PARRAFOS[i][3])))
    filas = []
    for k, fila in enumerate(TABLA):
        filas.append('<table:table-row>%s</table:table-row>' % ''.join(
            '<table:table-cell table:style-name="%s" office:value-type="string">%s</table:table-cell>' % ("Cab" if k == 0 else "Cel", ''.join('<text:p text:style-name="P1">%s</text:p>' % escape(x) for x in t.split('\n')))
            for t in fila))
    cuerpo.append('<table:table table:name="Cuotas"><table:table-column table:number-columns-repeated="3"/>%s</table:table>' % ''.join(filas))
    cuerpo.append('<text:p text:style-name="P4">%s</text:p>' % escape(PARRAFOS[4][3]))
    contenido = ('<?xml version="1.0" encoding="UTF-8"?>\n<office:document-content %s office:version="1.3"><office:font-face-decls>%s</office:font-face-decls>'
                 '<office:automatic-styles>%s</office:automatic-styles><office:body><office:text>%s</office:text></office:body></office:document-content>') % (ODF_NS, caras, ''.join(auto), ''.join(cuerpo))
    estilos = ('<?xml version="1.0" encoding="UTF-8"?>\n<office:document-styles %s office:version="1.3"><office:font-face-decls>%s</office:font-face-decls>'
               '<office:styles><style:style style:name="Standard" style:family="paragraph"><style:text-properties style:font-name="Calibri" fo:font-size="11pt"/></style:style>'
               '<style:style style:name="Cabecera" style:family="paragraph"><style:paragraph-properties fo:text-align="center"/><style:text-properties style:font-name="Arial" fo:font-size="9pt"/></style:style></office:styles>'
               '<office:automatic-styles><style:page-layout style:name="pm1"><style:page-layout-properties fo:page-width="21cm" fo:page-height="29.7cm" fo:margin-top="2cm" fo:margin-bottom="2cm" fo:margin-left="2.5cm" fo:margin-right="2.5cm"/>'
               '<style:header-style><style:header-footer-properties fo:min-height="0.6cm"/></style:header-style><style:footer-style><style:header-footer-properties fo:min-height="0.6cm"/></style:footer-style></style:page-layout></office:automatic-styles>'
               '<office:master-styles><style:master-page style:name="Standard" style:page-layout-name="pm1"><style:header><text:p text:style-name="Cabecera">Asociación de Vecinos · Circular de diciembre</text:p></style:header>'
               '<style:footer><text:p text:style-name="Cabecera">Página <text:page-number text:select-page="current">1</text:page-number></text:p></style:footer></style:master-page></office:master-styles></office:document-styles>') % (ODF_NS, caras)
    zip_(os.path.join(SAL, 'carta.odt'), [('mimetype', 'application/vnd.oasis.opendocument.text'),
                                          ('META-INF/manifest.xml', manifiesto('application/vnd.oasis.opendocument.text')),
                                          ('content.xml', contenido), ('styles.xml', estilos)])


def informe():
    """informe.docx: tres títulos (dos de nivel 1 y uno de nivel 2) en tres páginas, para el índice"""
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"'
    def tit(t, n):
        return '<w:p><w:pPr><w:pStyle w:val="Ttulo%d"/></w:pPr><w:r><w:t>%s</w:t></w:r></w:p>' % (n, escape(t))
    def par(t):
        return '<w:p><w:r><w:t>%s</w:t></w:r></w:p>' % escape(t)
    salto = '<w:p><w:r><w:br w:type="page"/></w:r></w:p>'
    cuerpo = (par("Informe de la junta, diciembre de 2026.") + tit("Las cuentas del año", 1) + par("Las cuotas y la caja.") + salto +
              tit("Las cuotas de los socios", 2) + par("Lo cobrado por barrios.") + salto + tit("Las actividades", 1) + par("Las excursiones y el bingo."))
    doc = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<w:document %s><w:body>%s<w:sectPr><w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1134" w:right="1417" w:bottom="1134" w:left="1417"/></w:sectPr></w:body></w:document>' % (W, cuerpo)
    estilos = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<w:styles %s><w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>'
               '<w:style w:type="paragraph" w:styleId="Ttulo1"><w:name w:val="heading 1"/><w:pPr><w:outlineLvl w:val="0"/></w:pPr><w:rPr><w:b/><w:sz w:val="32"/></w:rPr></w:style>'
               '<w:style w:type="paragraph" w:styleId="Ttulo2"><w:name w:val="heading 2"/><w:pPr><w:outlineLvl w:val="1"/></w:pPr><w:rPr><w:b/><w:sz w:val="26"/></w:rPr></w:style></w:styles>') % W
    rels = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>')
    tipos = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/>'
             '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
             '<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/></Types>')
    rel = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
           '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>')
    zip_(os.path.join(SAL, 'informe.docx'), [('[Content_Types].xml', tipos), ('_rels/.rels', rel), ('word/document.xml', doc), ('word/styles.xml', estilos),
                                             ('word/_rels/document.xml.rels', rels)])


xlsx()
ods()
docx()
odt()
informe()
with open(os.path.join(SAL, 'cuotas.esperado'), 'w', encoding='utf-8') as f:
    for i, (q, _, v) in enumerate(F):
        f.write('B%d=%s\n' % (i + 2, esperado_txt(v)))
print('haz_ejemplos: carta.docx, carta.odt, informe.docx, cuotas.xlsx, cuotas.ods, cuotas.esperado (%d fórmulas)' % len(F))
