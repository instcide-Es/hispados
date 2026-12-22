#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo32/wifi/servidor_fw.py CARPETA

El «kernel.org» de mentira de las pruebas de «Descargar el firmware de la
Wi-Fi» (castel/pruebas_wififw.sh, FWINTEL.BIN y el WIFI.BIN «fwprueba»): un
servidor HTTPS en 127.0.0.1 (desde QEMU, 10.0.2.2), con una raíz de prueba
(CARPETA/RAIZ.CER, en DER: va al disco, a \\RAICES) y un certificado para
«10.0.2.2». NUNCA sirve el firmware de verdad: hace un .ucode DE MENTIRA (la
cabecera TLV de iwlwifi, «IWL\\n», con una imagen RT de octetos al azar: lo
lee el lector de WIFI.BIN, pero no es de Intel ni hace nada) y una licencia
de mentira, y deja en CARPETA:

  FALSO.UCO, LICENCIA.TXT     lo que sirve (para comparar)
  FWPRUEBA.TXT                para el disco (\\FWPRUEBA.TXT): la base de las
                              direcciones, el nombre, los tamaños y las huellas
  puertos                     «fw=PUERTO»
  pedidos                     cada pedido: «MODO | RUTA | User-Agent | cabeceras»

Lo que sirve, en las rutas de linux-firmware (…/plain/intel/iwlwifi/NOMBRE y
…/plain/LICENSES/LICENCE.iwlwifi-firmware), según el modo: CARPETA/modos,
una lista («bueno licmala html ...»: cada intento de FWINTEL empieza por la
licencia, y cada pedido de la licencia pasa al modo siguiente de la lista; el
.ucode, con el de la última licencia; sin lista, «bueno»):
  bueno     los dos, tal cual
  huella    el .ucode con el mismo tamaño pero un octeto cambiado
  grande    el .ucode con 3 MB (Content-Length de 3 MB)
  trozos    el .ucode de 3 MB en trozos (sin Content-Length)
  html      una página web (200, text/html) en vez del .ucode
  licmala   la licencia con una letra cambiada
"""
import hashlib
import http.server
import os
import random
import socketserver
import ssl
import struct
import subprocess
import sys
import threading

CARPETA = sys.argv[1]
NOMBRE = 'iwlwifi-7260-17.ucode'
CAMINO = '/pub/scm/linux/kernel/git/firmware/linux-firmware.git/plain/'
rnd = random.Random(20261222)

# el .ucode de mentira: 0, «IWL\n», un texto de 64, versión y build; un TLV
# 19 (la imagen RT) con su dirección y octetos al azar
texto = b'FW DE MENTIRA de las pruebas de Hispa-DOS (no es de Intel)'.ljust(64, b'\0')
imagen = bytes(rnd.getrandbits(8) for _ in range(300000))
UCODE = struct.pack('<II', 0, 0x0a4c5749) + texto + struct.pack('<II', 17, 1) + b'\0' * 8 + struct.pack('<II', 19, 4 + len(imagen)) + struct.pack('<I', 0x00800000) + imagen
LICENCIA = ('LICENCIA DE MENTIRA de las pruebas de Hispa-DOS.\n\n'
            'Esto no es la licencia de Intel: es un texto para probar que FWINTEL\n'
            'la baja, la comprueba con su huella SHA-256 y solo entonces la ensena.\n\n'
            + ''.join('Linea %02d de la licencia de mentira: se puede pasar con la rueda.\n' % i for i in range(1, 41))).encode()
open(os.path.join(CARPETA, 'FALSO.UCO'), 'wb').write(UCODE)
open(os.path.join(CARPETA, 'LICENCIA.TXT'), 'wb').write(LICENCIA)


def ossl(*a):
    subprocess.run(['openssl'] + list(a), cwd=CARPETA, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


ossl('ecparam', '-name', 'prime256v1', '-genkey', '-noout', '-out', 'raiz.key')
ossl('req', '-x509', '-new', '-key', 'raiz.key', '-sha256', '-days', '3650', '-subj', '/O=Hispa-DOS pruebas/CN=Raiz de prueba del firmware',
     '-addext', 'basicConstraints=critical,CA:TRUE', '-addext', 'keyUsage=critical,keyCertSign,cRLSign', '-out', 'raiz.pem')
ossl('x509', '-in', 'raiz.pem', '-outform', 'der', '-out', 'RAIZ.CER')
ossl('ecparam', '-name', 'prime256v1', '-genkey', '-noout', '-out', 'fw.key')
ossl('req', '-new', '-key', 'fw.key', '-subj', '/CN=10.0.2.2', '-out', 'fw.csr')
open(os.path.join(CARPETA, 'fw.ext'), 'w').write(
    'subjectAltName=DNS:10.0.2.2,IP:10.0.2.2\nbasicConstraints=CA:FALSE\nkeyUsage=critical,digitalSignature,keyEncipherment\nextendedKeyUsage=serverAuth\n')
ossl('x509', '-req', '-in', 'fw.csr', '-CA', 'raiz.pem', '-CAkey', 'raiz.key', '-CAcreateserial', '-days', '3650', '-sha256', '-extfile', 'fw.ext', '-out', 'fw.pem')

cerrojo = threading.Lock()


actual = ['bueno']


def siguiente():
    try:
        l = open(os.path.join(CARPETA, 'modos')).read().split()
    except OSError:
        l = []
    actual[0] = l[0] if l else 'bueno'
    open(os.path.join(CARPETA, 'modos'), 'w').write(' '.join(l[1:]))


class Atiende(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def setup(self):
        try:
            if isinstance(self.request, ssl.SSLSocket):
                self.request.do_handshake()
        except (ssl.SSLError, OSError):
            pass
        super().setup()

    def manda(self, codigo, d, tipo, largo=True):
        self.send_response(codigo)
        self.send_header('Content-Type', tipo)
        if largo:
            self.send_header('Content-Length', str(len(d)))
            self.end_headers()
            self.wfile.write(d)
            return
        self.send_header('Transfer-Encoding', 'chunked')
        self.end_headers()
        for i in range(0, len(d), 16384):
            t = d[i:i + 16384]
            try:
                self.wfile.write(b'%x\r\n' % len(t) + t + b'\r\n')
            except OSError:
                return
        self.wfile.write(b'0\r\n\r\n')

    def do_GET(self):
        ruta = self.path.split('?')[0]
        with cerrojo:
            if ruta == CAMINO + 'LICENSES/LICENCE.iwlwifi-firmware':
                siguiente()
            m = actual[0]
            open(os.path.join(CARPETA, 'pedidos'), 'a').write('%s | %s | %s | %s\n' % (
                m, self.path, self.headers.get('User-Agent', ''), ','.join(sorted(k.lower() for k in self.headers.keys()))))
        if ruta == CAMINO + 'LICENSES/LICENCE.iwlwifi-firmware':
            d = LICENCIA
            if m == 'licmala':
                d = d.replace(b'rueda', b'ruedA', 1)
            self.manda(200, d, 'text/plain; charset=UTF-8', largo=False)
        elif ruta == CAMINO + 'intel/iwlwifi/' + NOMBRE:
            if m == 'huella':
                self.manda(200, UCODE[:5000] + bytes([UCODE[5000] ^ 1]) + UCODE[5001:], 'application/octet-stream')
            elif m == 'grande':
                self.manda(200, UCODE + bytes(3 * 1024 * 1024 - len(UCODE)), 'application/octet-stream')
            elif m == 'trozos':
                self.manda(200, UCODE + bytes(3 * 1024 * 1024 - len(UCODE)), 'application/octet-stream', largo=False)
            elif m == 'html':
                self.manda(200, b'<!DOCTYPE html><html><body>Esto es una pagina, no el firmware</body></html>\n', 'text/html; charset=UTF-8')
            else:
                self.manda(200, UCODE, 'application/octet-stream')
        else:
            self.manda(404, b'<html>no existe</html>\n', 'text/html')


class Servidor(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True


s = Servidor(('127.0.0.1', 0), Atiende)
ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
ctx.minimum_version = ssl.TLSVersion.TLSv1_2
ctx.load_cert_chain(os.path.join(CARPETA, 'fw.pem'), os.path.join(CARPETA, 'fw.key'))
s.socket = ctx.wrap_socket(s.socket, server_side=True, do_handshake_on_connect=False)
puerto = s.server_address[1]
open(os.path.join(CARPETA, 'FWPRUEBA.TXT'), 'w').write(
    'Base=https://10.0.2.2:%d%s\r\nNombre=%s\r\nTam=%d\r\nHuella=%s\r\nLicTam=%d\r\nLicHuella=%s\r\n' % (
        puerto, CAMINO, NOMBRE, len(UCODE), hashlib.sha256(UCODE).hexdigest(), len(LICENCIA), hashlib.sha256(LICENCIA).hexdigest()))
threading.Thread(target=s.serve_forever, daemon=True).start()
open(os.path.join(CARPETA, 'puertos.tmp'), 'w').write('fw=%d\n' % puerto)
os.rename(os.path.join(CARPETA, 'puertos.tmp'), os.path.join(CARPETA, 'puertos'))
threading.Event().wait()
