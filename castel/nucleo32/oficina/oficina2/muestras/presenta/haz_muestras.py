#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# muestras/presenta/haz_muestras.py CARPETA: una presentación de muestra en
# OpenDocument plano (.fodp, escrito aquí a mano: diapositivas con título,
# viñetas con niveles, una elipse con texto, una línea, una imagen PNG hecha
# aquí, notas del orador, transiciones y un fondo de color). Con LibreOffice
# (libre) se pasa a muestra.odp y muestra.pptx: así las muestras son de una
# herramienta libre, no de Presentaciones (pruebas_presenta.sh las lee).
import base64, struct, sys, zlib, os

def png(an, al):
    filas = b''
    for y in range(al):
        filas += b'\x00' + b''.join(bytes(((x * 255) // an, (y * 255) // al, 160)) for x in range(an))
    def trozo(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    return b'\x89PNG\r\n\x1a\n' + trozo(b'IHDR', struct.pack('>IIBBBBB', an, al, 8, 2, 0, 0, 0)) + trozo(b'IDAT', zlib.compress(filas)) + trozo(b'IEND', b'')

img = base64.b64encode(png(64, 48)).decode()
NS = ('xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" '
      'xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" '
      'xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" xmlns:xlink="http://www.w3.org/1999/xlink" '
      'xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" xmlns:presentation="urn:oasis:names:tc:opendocument:xmlns:presentation:1.0" '
      'xmlns:smil="urn:oasis:names:tc:opendocument:xmlns:smil-compatible:1.0" office:version="1.2" office:mimetype="application/vnd.oasis.opendocument.presentation"')
fodp = f'''<?xml version="1.0" encoding="UTF-8"?>
<office:document {NS}>
<office:styles/>
<office:automatic-styles>
 <style:page-layout style:name="PM1"><style:page-layout-properties fo:page-width="28cm" fo:page-height="15.75cm" style:print-orientation="landscape"/></style:page-layout>
 <style:style style:name="dp1" style:family="drawing-page"><style:drawing-page-properties draw:fill="solid" draw:fill-color="#fff7e6" presentation:background-visible="true" smil:type="fade" smil:subtype="crossfade"/></style:style>
 <style:style style:name="dp2" style:family="drawing-page"><style:drawing-page-properties draw:fill="solid" draw:fill-color="#e8f1f8" presentation:background-visible="true" smil:type="barWipe" smil:subtype="leftToRight"/></style:style>
 <style:style style:name="gr1" style:family="graphic"><style:graphic-properties draw:fill="solid" draw:fill-color="#2f7d46" draw:stroke="solid" svg:stroke-color="#1d4d2b" svg:stroke-width="0.1cm" draw:textarea-vertical-align="middle"/></style:style>
 <style:style style:name="gr2" style:family="graphic"><style:graphic-properties draw:stroke="solid" svg:stroke-color="#c8102e" svg:stroke-width="0.15cm"/></style:style>
 <style:style style:name="gr3" style:family="graphic"><style:graphic-properties draw:fill="none" draw:stroke="none"/></style:style>
 <style:style style:name="P1" style:family="paragraph"><style:paragraph-properties fo:text-align="center"/></style:style>
 <style:style style:name="T1" style:family="text"><style:text-properties fo:font-size="40pt" fo:font-weight="bold" fo:color="#5a3a12"/></style:style>
 <style:style style:name="T2" style:family="text"><style:text-properties fo:font-size="24pt" fo:color="#3d2a14"/></style:style>
 <style:style style:name="T3" style:family="text"><style:text-properties fo:font-size="20pt" fo:color="#ffffff" fo:font-style="italic"/></style:style>
</office:automatic-styles>
<office:master-styles><style:master-page style:name="Normal" style:page-layout-name="PM1"/></office:master-styles>
<office:body><office:presentation>
 <draw:page draw:name="p1" draw:style-name="dp1" draw:master-page-name="Normal">
  <draw:frame presentation:class="title" draw:style-name="gr3" svg:x="2cm" svg:y="4cm" svg:width="24cm" svg:height="3cm"><draw:text-box><text:p text:style-name="P1"><text:span text:style-name="T1">Excursión a Peñíscola</text:span></text:p></draw:text-box></draw:frame>
  <draw:frame draw:style-name="gr3" svg:x="2cm" svg:y="8cm" svg:width="24cm" svg:height="2cm"><draw:text-box><text:p text:style-name="P1"><text:span text:style-name="T2">Asociación · sábado 13 de junio</text:span></text:p></draw:text-box></draw:frame>
  <presentation:notes><draw:frame presentation:class="notes" svg:x="2cm" svg:y="14cm" svg:width="17cm" svg:height="10cm"><draw:text-box><text:p>Saludar y contar el horario del autobús.</text:p></draw:text-box></draw:frame></presentation:notes>
 </draw:page>
 <draw:page draw:name="p2" draw:style-name="dp2" draw:master-page-name="Normal">
  <draw:frame presentation:class="title" draw:style-name="gr3" svg:x="1.5cm" svg:y="0.8cm" svg:width="25cm" svg:height="2.2cm"><draw:text-box><text:p><text:span text:style-name="T1">El programa</text:span></text:p></draw:text-box></draw:frame>
  <draw:frame presentation:class="outline" draw:style-name="gr3" svg:x="1.5cm" svg:y="3.5cm" svg:width="14cm" svg:height="10cm"><draw:text-box>
   <text:list><text:list-item><text:p><text:span text:style-name="T2">Salida a las 8:00</text:span></text:p>
     <text:list><text:list-item><text:p><text:span text:style-name="T2">desde la plaza</text:span></text:p></text:list-item></text:list></text:list-item>
   <text:list-item><text:p><text:span text:style-name="T2">Comida en el puerto</text:span></text:p></text:list-item>
   <text:list-item><text:p><text:span text:style-name="T2">Vuelta a las 19:00</text:span></text:p></text:list-item></text:list></draw:text-box></draw:frame>
  <draw:custom-shape draw:style-name="gr1" svg:x="17cm" svg:y="3.5cm" svg:width="8cm" svg:height="4cm"><text:p text:style-name="P1"><text:span text:style-name="T3">¡Apúntate!</text:span></text:p><draw:enhanced-geometry svg:viewBox="0 0 21600 21600" draw:type="ellipse"/></draw:custom-shape>
  <draw:line draw:style-name="gr2" svg:x1="17cm" svg:y1="9cm" svg:x2="25cm" svg:y2="9cm"/>
  <draw:frame draw:style-name="gr3" svg:x="18cm" svg:y="9.8cm" svg:width="6.4cm" svg:height="4.8cm"><draw:image><office:binary-data>{img}</office:binary-data></draw:image></draw:frame>
  <presentation:notes><draw:frame presentation:class="notes" svg:x="2cm" svg:y="14cm" svg:width="17cm" svg:height="10cm"><draw:text-box><text:p>Recordar que hay que llevar agua.</text:p></draw:text-box></draw:frame></presentation:notes>
 </draw:page>
</office:presentation></office:body></office:document>
'''
d = sys.argv[1]
open(os.path.join(d, 'muestra.fodp'), 'w').write(fodp)
