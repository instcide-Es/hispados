#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo64/programas/agenda64/pruebas/servidor_dav.py CARPETA

El servidor CalDAV y CardDAV de pruebas para la Agenda 64 (Hispa-64): hace
de «la nube del móvil» sin ningún servidor de verdad. Solo la biblioteca
estándar de Python 3 y openssl en la línea de órdenes.

Hace con openssl, en CARPETA, una autoridad raíz de prueba (raiz.pem) y el
certificado del servidor (para «10.0.2.2», «localhost» y 127.0.0.1: el SAN
lleva también DNS:10.0.2.2 porque BearSSL no mira las IP), y otro de una
raíz que no conoce nadie (para probar «Confiar en este certificado»).

Escucha en 127.0.0.1 (desde QEMU con -netdev user, el anfitrión es
10.0.2.2), en puertos libres, y cuando todo escucha deja CARPETA/puertos:
  https            el bueno
  https_extrano    con el certificado de la raíz desconocida
  http             sin cifrar (para ver que la Agenda se niega fuera de casa)

Usuario: ana, clave «secreta-dav» (Basic). Lo que hay:
  /.well-known/caldav, /.well-known/carddav  -> 301 a /dav/
  /dav/                       current-user-principal = /dav/principals/ana/
  /dav/principals/ana/        calendar-home-set = /dav/calendars/ana/,
                              addressbook-home-set = /dav/addressbooks/ana/
  /dav/calendars/ana/personal/  y  /dav/calendars/ana/trabajo/  (calendarios)
  /dav/addressbooks/ana/contactos/                              (libreta)
PROPFIND (Depth 0 y 1), REPORT (calendar-query, addressbook-query,
calendar-multiget, addressbook-multiget), GET, PUT (If-Match, If-None-Match:
* -> 412 si no casa), DELETE (If-Match). Las ETag, el sha1 del contenido;
getctag sube con cada cambio. El estado, en memoria; con --semilla, empieza
con una cita y un contacto «del móvil».

CARPETA/registro.txt: un renglón por petición (método, ruta, estado), sin la
contraseña (Authorization no se apunta). Se para con SIGTERM (acaba con 0).
"""
import argparse
import base64
import hashlib
import os
import re
import signal
import socket
import ssl
import subprocess
import sys
import threading
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from xml.etree import ElementTree as ET

USUARIO, CLAVE = 'ana', 'secreta-dav'
NS = {'d': 'DAV:', 'c': 'urn:ietf:params:xml:ns:caldav', 'card': 'urn:ietf:params:xml:ns:carddav',
      'cs': 'http://calendarserver.org/ns/', 'ic': 'http://apple.com/ns/ical/'}
CAL_HOME = '/dav/calendars/ana/'
LIB_HOME = '/dav/addressbooks/ana/'
PRINCIPAL = '/dav/principals/ana/'

cerrojo = threading.Lock()
# colección -> {'tipo', 'nombre', 'color', 'ctag', 'items': {nombre: datos}}
cols = {
    CAL_HOME + 'personal/': {'tipo': 'cal', 'nombre': 'Personal', 'color': '#1F5FC4FF', 'ctag': 1, 'items': {}},
    CAL_HOME + 'trabajo/': {'tipo': 'cal', 'nombre': 'Trabajo', 'color': '#B3261EFF', 'ctag': 1, 'items': {}},
    LIB_HOME + 'contactos/': {'tipo': 'lib', 'nombre': 'Contactos', 'color': '', 'ctag': 1, 'items': {}},
}
registro = None


def apunta(t):
    with cerrojo:
        registro.write(t + '\n')
        registro.flush()


def etag(d):
    return '"' + hashlib.sha1(d).hexdigest()[:16] + '"'


def ossl(*a):
    subprocess.run(['openssl'] + list(a), check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def certificados(c):
    def raiz(n, cn):
        ossl('req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256', '-nodes', '-days', '3650',
             '-subj', '/CN=' + cn, '-keyout', f'{c}/{n}.key', '-out', f'{c}/{n}.pem',
             '-addext', 'basicConstraints=critical,CA:TRUE', '-addext', 'keyUsage=critical,keyCertSign,cRLSign')

    def hoja(n, ca):
        ossl('req', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256', '-nodes', '-subj', '/CN=10.0.2.2',
             '-keyout', f'{c}/{n}.key', '-out', f'{c}/{n}.csr')
        with open(f'{c}/{n}.ext', 'w') as f:
            f.write('subjectAltName=DNS:10.0.2.2,IP:10.0.2.2,DNS:localhost,IP:127.0.0.1\n'
                    'basicConstraints=CA:FALSE\nkeyUsage=digitalSignature\nextendedKeyUsage=serverAuth\n')
        ossl('x509', '-req', '-in', f'{c}/{n}.csr', '-CA', f'{c}/{ca}.pem', '-CAkey', f'{c}/{ca}.key',
             '-CAcreateserial', '-days', '825', '-out', f'{c}/{n}.pem', '-extfile', f'{c}/{n}.ext')
    if not os.path.exists(f'{c}/raiz.pem'):
        raiz('raiz', 'Raiz de pruebas DAV de Hispa-64')
        raiz('otra', 'Una raiz que no conoce nadie')
        hoja('bueno', 'raiz')
        hoja('extrano', 'otra')


SEMILLA_ICS = ('BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Movil de pruebas//ES\r\nBEGIN:VEVENT\r\n'
               'UID:movil-1@prueba\r\nDTSTAMP:20261101T100000Z\r\nLAST-MODIFIED:20261101T100000Z\r\n'
               'DTSTART;TZID=Europe/Madrid:20261203T170000\r\nDTEND;TZID=Europe/Madrid:20261203T180000\r\n'
               'SUMMARY:Médico (del móvil)\r\nLOCATION:Centro de salud\r\nX-MOVIL-COLOR:verde\r\n'
               'BEGIN:VALARM\r\nACTION:DISPLAY\r\nTRIGGER:-PT1H\r\nEND:VALARM\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n')
SEMILLA_VCF = ('BEGIN:VCARD\r\nVERSION:3.0\r\nUID:movil-contacto-1\r\nFN:Rosa Martí\r\nN:Martí;Rosa;;;\r\n'
               'EMAIL;TYPE=INTERNET:rosa@prueba.test\r\nTEL;TYPE=CELL:+34 600 111 222\r\nBDAY:1948-12-05\r\n'
               'PHOTO;ENCODING=b;TYPE=JPEG:/9j/4AAQSkZJRgABAQAAAQABAAD\r\nEND:VCARD\r\n')


def es(nodo, nombre):
    return nodo.tag.split('}')[-1] == nombre


def props_pedidas(cuerpo):
    if not cuerpo:
        return None
    try:
        x = ET.fromstring(cuerpo)
    except ET.ParseError:
        return None
    for n in x.iter():
        if es(n, 'prop'):
            return [h.tag for h in n]
    return None


def q(tag):
    pre, local = tag[1:].split('}') if tag.startswith('{') else ('DAV:', tag)
    return pre, local


class Manejador(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def responde(self, estado, cuerpo=b'', tipo='application/xml; charset=utf-8', cab=None):
        self.send_response(estado)
        if cuerpo or estado not in (204, 304):
            self.send_header('Content-Type', tipo)
        self.send_header('Content-Length', str(len(cuerpo)))
        for k, v in (cab or {}).items():
            self.send_header(k, v)
        self.send_header('Connection', 'close')
        self.end_headers()
        if cuerpo and self.command != 'HEAD':
            self.wfile.write(cuerpo)
        apunta(f'[{self.server.nombre}] {self.command} {self.path} -> {estado}')
        self.close_connection = True

    def cuerpo(self):
        n = int(self.headers.get('Content-Length') or 0)
        return self.rfile.read(n) if n else b''

    def autorizado(self):
        a = self.headers.get('Authorization', '')
        if not a.startswith('Basic '):
            return False
        try:
            u, c = base64.b64decode(a[6:]).decode().split(':', 1)
        except Exception:
            return False
        return u == USUARIO and c == CLAVE

    def manda(self):
        ruta = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path)
        if ruta in ('/.well-known/caldav', '/.well-known/carddav'):
            self.cuerpo()
            return self.responde(301, b'', cab={'Location': '/dav/'})
        if not self.autorizado():
            self.cuerpo()
            return self.responde(401, b'', cab={'WWW-Authenticate': 'Basic realm="pruebas"'})
        m = getattr(self, 'h_' + self.command, None)
        if not m:
            self.cuerpo()
            return self.responde(405)
        return m(ruta)

    do_GET = do_PUT = do_DELETE = do_PROPFIND = do_REPORT = do_OPTIONS = do_HEAD = manda

    def h_OPTIONS(self, ruta):
        self.cuerpo()
        self.responde(200, cab={'DAV': '1, 3, calendar-access, addressbook', 'Allow': 'OPTIONS, GET, PUT, DELETE, PROPFIND, REPORT'})

    def donde(self, ruta):
        for c in cols:
            if ruta == c or ruta == c.rstrip('/'):
                return c, None
            if ruta.startswith(c) and '/' not in ruta[len(c):]:
                return c, ruta[len(c):]
        return None, None

    def h_GET(self, ruta):
        self.cuerpo()
        c, n = self.donde(ruta)
        with cerrojo:
            d = cols[c]['items'].get(n) if c and n else None
        if d is None:
            return self.responde(404)
        tipo = 'text/calendar; charset=utf-8' if cols[c]['tipo'] == 'cal' else 'text/vcard; charset=utf-8'
        self.responde(200, d, tipo, {'ETag': etag(d)})
    h_HEAD = h_GET

    def h_PUT(self, ruta):
        d = self.cuerpo()
        c, n = self.donde(ruta)
        if not c or not n:
            return self.responde(409)
        esperado = b'BEGIN:VCALENDAR' if cols[c]['tipo'] == 'cal' else b'BEGIN:VCARD'
        if esperado not in d:
            return self.responde(415)
        with cerrojo:
            viejo = cols[c]['items'].get(n)
            im, inm = self.headers.get('If-Match'), self.headers.get('If-None-Match')
            if inm == '*' and viejo is not None:
                fallo = True
            elif im and (viejo is None or etag(viejo) != im):
                fallo = True
            else:
                fallo = False
                cols[c]['items'][n] = d
                cols[c]['ctag'] += 1
        if fallo:
            return self.responde(412)
        self.responde(204 if viejo is not None else 201, b'', cab={'ETag': etag(d)})

    def h_DELETE(self, ruta):
        self.cuerpo()
        c, n = self.donde(ruta)
        with cerrojo:
            d = cols[c]['items'].get(n) if c and n else None
            if d is None:
                fallo = 404
            elif self.headers.get('If-Match') and self.headers.get('If-Match') != etag(d):
                fallo = 412
            else:
                fallo = 0
                del cols[c]['items'][n]
                cols[c]['ctag'] += 1
        self.responde(fallo or 204)

    # ---- el XML de las respuestas ----
    def multistatus(self, respuestas):
        ET.register_namespace('d', 'DAV:')
        for k, v in NS.items():
            ET.register_namespace(k, v)
        ms = ET.Element('{DAV:}multistatus')
        for href, bien, mal in respuestas:
            r = ET.SubElement(ms, '{DAV:}response')
            ET.SubElement(r, '{DAV:}href').text = urllib.parse.quote(href)
            for props, estado in ((bien, '200 OK'), (mal, '404 Not Found')):
                if not props:
                    continue
                ps = ET.SubElement(r, '{DAV:}propstat')
                p = ET.SubElement(ps, '{DAV:}prop')
                for e in props:
                    p.append(e)
                ET.SubElement(ps, '{DAV:}status').text = 'HTTP/1.1 ' + estado
        return b'<?xml version="1.0" encoding="utf-8"?>\n' + ET.tostring(ms)

    def prop(self, ruta, tag):
        """el elemento de esa propiedad para esa ruta, o None si no la tiene"""
        e = ET.Element(tag)
        pre, local = q(tag)
        c, n = self.donde(ruta)
        if local == 'current-user-principal':
            ET.SubElement(e, '{DAV:}href').text = PRINCIPAL
        elif local == 'calendar-home-set' and ruta.startswith('/dav/principals'):
            ET.SubElement(e, '{DAV:}href').text = CAL_HOME
        elif local == 'addressbook-home-set' and ruta.startswith('/dav/principals'):
            ET.SubElement(e, '{DAV:}href').text = LIB_HOME
        elif local == 'resourcetype':
            if c and not n:
                ET.SubElement(e, '{DAV:}collection')
                ET.SubElement(e, '{urn:ietf:params:xml:ns:caldav}calendar' if cols[c]['tipo'] == 'cal'
                              else '{urn:ietf:params:xml:ns:carddav}addressbook')
            elif not n:
                ET.SubElement(e, '{DAV:}collection')
        elif local == 'displayname' and c and not n:
            e.text = cols[c]['nombre']
        elif local == 'getctag' and c and not n:
            e.text = str(cols[c]['ctag'])
        elif local == 'calendar-color' and c and not n and cols[c]['color']:
            e.text = cols[c]['color']
        elif local == 'getetag' and c and n:
            d = cols[c]['items'].get(n)
            if d is None:
                return None
            e.text = etag(d)
        elif local in ('calendar-data', 'address-data') and c and n:
            d = cols[c]['items'].get(n)
            if d is None:
                return None
            e.text = d.decode('utf-8', 'replace')
        else:
            return None
        return e

    def respuesta_de(self, ruta, tags):
        bien, mal = [], []
        for t in tags:
            e = self.prop(ruta, t)
            (bien if e is not None else mal).append(e if e is not None else ET.Element(t))
        return (ruta, bien, mal)

    def h_PROPFIND(self, ruta):
        tags = props_pedidas(self.cuerpo()) or ['{DAV:}resourcetype', '{DAV:}getetag', '{DAV:}displayname']
        hondo = self.headers.get('Depth', '1')
        if not ruta.endswith('/') and not self.donde(ruta)[1]:
            ruta += '/'
        conocidas = ['/dav/', PRINCIPAL, CAL_HOME, LIB_HOME] + list(cols)
        c, n = self.donde(ruta)
        if ruta not in conocidas and not (c and n and n in cols[c]['items']):
            return self.responde(404)
        with cerrojo:
            rs = [self.respuesta_de(ruta, tags)]
            if hondo == '1':
                if ruta in (CAL_HOME, LIB_HOME):
                    rs += [self.respuesta_de(k, tags) for k in cols if k.startswith(ruta)]
                elif c and not n:
                    rs += [self.respuesta_de(c + i, tags) for i in sorted(cols[c]['items'])]
            cuerpo = self.multistatus(rs)
        self.responde(207, cuerpo)

    def h_REPORT(self, ruta):
        d = self.cuerpo()
        try:
            x = ET.fromstring(d)
        except ET.ParseError:
            return self.responde(400)
        if not ruta.endswith('/'):
            ruta += '/'
        c = ruta if ruta in cols else None
        if not c:
            return self.responde(404)
        tags = props_pedidas(d) or ['{DAV:}getetag']
        with cerrojo:
            if es(x, 'calendar-multiget') or es(x, 'addressbook-multiget'):
                hrefs = [urllib.parse.unquote(urllib.parse.urlsplit(h.text.strip()).path) for h in x.iter() if es(h, 'href') and h.text]
                rs = []
                for h in hrefs:
                    cc, n = self.donde(h)
                    if cc == c and n in cols[c]['items']:
                        rs.append(self.respuesta_de(h, tags))
                    else:
                        rs.append((h, [], [ET.Element(t) for t in tags]))
            elif es(x, 'calendar-query') or es(x, 'addressbook-query'):
                rs = [self.respuesta_de(c + i, tags) for i in sorted(cols[c]['items'])]
            else:
                return self.responde(501)
            cuerpo = self.multistatus(rs)
        self.responde(207, cuerpo)


class Servidor(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True


def principal():
    global registro
    ap = argparse.ArgumentParser()
    ap.add_argument('carpeta')
    ap.add_argument('--semilla', action='store_true')
    a = ap.parse_args()
    c = os.path.abspath(a.carpeta)
    os.makedirs(c, exist_ok=True)
    certificados(c)
    registro = open(os.path.join(c, 'registro.txt'), 'a')
    if a.semilla:
        cols[CAL_HOME + 'personal/']['items']['movil-1.ics'] = SEMILLA_ICS.encode()
        cols[LIB_HOME + 'contactos/']['items']['movil-contacto-1.vcf'] = SEMILLA_VCF.encode()
    servidores = []
    for nombre, cert in (('https', 'bueno'), ('https_extrano', 'extrano'), ('http', None)):
        s = Servidor(('127.0.0.1', 0), Manejador)
        s.nombre = nombre
        if cert:
            ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            ctx.minimum_version = ssl.TLSVersion.TLSv1_2
            ctx.load_cert_chain(f'{c}/{cert}.pem', f'{c}/{cert}.key')
            s.socket = ctx.wrap_socket(s.socket, server_side=True)
        servidores.append(s)
        threading.Thread(target=s.serve_forever, daemon=True).start()
    with open(os.path.join(c, 'puertos.nuevo'), 'w') as f:
        for s in servidores:
            f.write(f'{s.nombre}={s.server_address[1]}\n')
    os.replace(os.path.join(c, 'puertos.nuevo'), os.path.join(c, 'puertos'))
    fin = threading.Event()
    signal.signal(signal.SIGTERM, lambda *x: fin.set())
    signal.signal(signal.SIGINT, lambda *x: fin.set())
    print('listo', servidores[0].server_address[1], flush=True)
    fin.wait()
    for s in servidores:
        s.shutdown()
    registro.close()
    return 0


if __name__ == '__main__':
    sys.exit(principal())
