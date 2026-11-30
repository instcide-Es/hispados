#!/usr/bin/env python3
# Hispa-DOS - un lector de CD por USB con un CD de MÚSICA puesto, para las
# pruebas, enchufado a QEMU por «usbredir» (el protocolo de la redirección de
# USB de QEMU y SPICE: QEMU hace de anfitrión del USB del invitado y este
# programa, de aparato).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Por qué no con lector_iscsi.py: QEMU, en la capa SCSI que pasa las órdenes
# tal cual (scsi-generic y scsi-block), cuenta lo que trae READ CD en
# sectores y no en octetos (hw/scsi/scsi-bus.c, scsi_req_xfer: «case READ_CD:
# xfer = buf[8] | buf[7] << 8 | buf[6] << 16», sin multiplicar por 2352): al
# invitado le llega un octeto por sector. Por usbredir, QEMU no mira las
# órdenes: le llegan al aparato los paquetes USB del invitado tal cual.
#
# El aparato: almacenamiento masivo USB (clase 08, SCSI transparente 06,
# «solo a granel» 50: BOT), un lector de CD (tipo 5), alta velocidad, dos
# extremos a granel (81 de entrada y 02 de salida, de 512). Las órdenes SCSI
# las contesta lector_iscsi.orden_scsi (las mismas, con la misma imagen).
#
# Uso: lector_usb.py IMAGEN.BIN --puerto N [--registro ARCHIVO] [--sin-cdda]
#                    [--cdtext ...] [--rayas ...] [--ruido ...] (COPIAR-CD: los
#                    de lector_iscsi.py)
#   QEMU: -chardev socket,id=cdu,host=127.0.0.1,port=N
#         -device qemu-xhci,id=u -device usb-redir,chardev=cdu,bus=u.0
import argparse
import os
import socket
import struct
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lector_iscsi as L  # noqa: E402

# tipos de paquete de usbredir (usbredirproto.h)
HELLO, CONNECT, RESET, IFACE_INFO, EP_INFO = 0, 1, 3, 4, 5
SET_CONFIG, GET_CONFIG, CONFIG_STATUS = 6, 7, 8
SET_ALT, GET_ALT, ALT_STATUS = 9, 10, 11
START_INT, STOP_INT, INT_STATUS = 15, 16, 17
CANCEL = 21
CONTROL, BULK = 100, 101
CAP_CONNECT_VERSION, CAP_EP_MAX_PACKET, CAP_64BITS_IDS, CAP_32BITS_BULK = 1, 4, 5, 6
OK, STALL = 0, 4

DISP = bytes([18, 1, 0x00, 0x02, 0, 0, 0, 64]) + struct.pack('<HHH', 0x1209, 0xCD01, 0x0100) + bytes([1, 2, 3, 1])
CONF = (bytes([9, 2]) + struct.pack('<H', 32) + bytes([1, 1, 0, 0x80, 50]) +
        bytes([9, 4, 0, 0, 2, 0x08, 0x06, 0x50, 0]) +
        bytes([7, 5, 0x81, 2]) + struct.pack('<H', 512) + bytes([0]) +
        bytes([7, 5, 0x02, 2]) + struct.pack('<H', 512) + bytes([0]))
TEXTOS = {0: bytes([4, 3, 0x09, 0x04]), 1: 'Hispa-DOS', 2: 'Lector de CD de prueba', 3: 'HISPA0001'}


class Aparato:
    def __init__(self, s, disco, reg):
        self.s = s
        self.d = disco
        self.reg = reg
        self.config = 0
        self.salida = b''           # lo que falta por dar por el extremo de entrada
        self.csw = None
        self.cbw_datos = None       # (CBW, octetos que faltan por recibir) de una orden con datos de salida
        self.cerrojo = threading.Lock()
        self.ids64 = False          # (lo que mandamos tras el saludo, y lo que nos llega tras el suyo)
        self.ids64_llega = False

    def manda(self, tipo, id_, cab, datos=b''):
        with self.cerrojo:
            if self.ids64:
                cabecera = struct.pack('<IIQ', tipo, len(cab) + len(datos), id_)
            else:
                cabecera = struct.pack('<III', tipo, len(cab) + len(datos), id_)
            if os.environ.get('LECTOR_USB_TRAZA'):
                self.reg('usbredir: -> %d (%d octetos) %s' % (tipo, len(cab) + len(datos), (cab + datos)[:16].hex()))
            self.s.sendall(cabecera + cab + datos)

    def lee(self, n):
        b = b''
        while len(b) < n:
            t = self.s.recv(n - len(b))
            if not t:
                raise EOFError
            b += t
        return b

    def arranca(self):
        # (con xHCI, QEMU pide las tres: el largo de cada extremo, los
        # números de 64 bits y los largos de 32 bits a granel)
        hola = b'hispados lector_usb 1.0'.ljust(64, b'\0') + struct.pack('<I', (1 << CAP_CONNECT_VERSION) | (1 << CAP_EP_MAX_PACKET) | (1 << CAP_64BITS_IDS) | (1 << CAP_32BITS_BULK))
        self.manda(HELLO, 0, hola)
        self.ids64 = True
        # las interfaces y los extremos, y luego «enchufado»
        n = 1
        iface = struct.pack('<I', n) + bytes([0] + [0] * 31) + bytes([8] + [0] * 31) + bytes([6] + [0] * 31) + bytes([0x50] + [0] * 31)
        self.manda(IFACE_INFO, 0, iface)
        tipo = [255] * 32
        intervalo = [0] * 32
        interfaz = [0] * 32
        maxp = [0] * 32
        tipo[0] = 0
        maxp[0] = 64
        tipo[16] = 0
        maxp[16] = 64
        tipo[17] = 2               # 0x81
        maxp[17] = 512
        tipo[2] = 2                # 0x02
        maxp[2] = 512
        self.manda(EP_INFO, 0, bytes(tipo) + bytes(intervalo) + bytes(interfaz) + struct.pack('<32H', *maxp))
        self.manda(CONNECT, 0, struct.pack('<BBBBHHH', 2, 0, 0, 0, 0x1209, 0xCD01, 0x0100))

    def bucle(self):
        while True:
            if self.ids64_llega:
                tipo, largo, id_ = struct.unpack('<IIQ', self.lee(16))
            else:
                tipo, largo, id_ = struct.unpack('<III', self.lee(12))
            cuerpo = self.lee(largo)
            if tipo == HELLO:
                caps = struct.unpack('<I', cuerpo[64:68])[0] if len(cuerpo) >= 68 else 0
                self.ids64_llega = bool(caps & (1 << CAP_64BITS_IDS))
            if os.environ.get('LECTOR_USB_TRAZA'):
                self.reg('usbredir: <- %d (%d octetos) %s' % (tipo, largo, cuerpo[:16].hex()))
            if tipo == HELLO:
                continue
            if tipo == RESET:
                self.salida = b''
                self.csw = None
                self.cbw_datos = None
                continue
            if tipo == SET_CONFIG:
                self.config = cuerpo[0]
                self.manda(CONFIG_STATUS, id_, bytes([OK, self.config]))
                continue
            if tipo == GET_CONFIG:
                self.manda(CONFIG_STATUS, id_, bytes([OK, self.config]))
                continue
            if tipo in (SET_ALT, GET_ALT):
                self.manda(ALT_STATUS, id_, bytes([OK, cuerpo[0], 0]))
                continue
            if tipo == CANCEL:
                continue
            if tipo == CONTROL:
                self.control(id_, cuerpo)
                continue
            if tipo == BULK:
                self.granel(id_, cuerpo)
                continue
            self.reg('usbredir: paquete %d sin atender' % tipo)

    def control(self, id_, cuerpo):
        ep, req, rt, _, valor, indice, largo = struct.unpack('<BBBBHHH', cuerpo[:10])
        datos = cuerpo[10:]
        resp = b''
        estado = OK
        if rt == 0x80 and req == 6:
            t, i = valor >> 8, valor & 0xFF
            if t == 1:
                resp = DISP
            elif t == 2:
                resp = CONF
            elif t == 3:
                x = TEXTOS.get(i)
                if x is None:
                    estado = STALL
                elif isinstance(x, bytes):
                    resp = x
                else:
                    u = x.encode('utf-16-le')
                    resp = bytes([2 + len(u), 3]) + u
            elif t == 6:
                estado = STALL      # (sin «device qualifier»: solo alta velocidad)
            else:
                estado = STALL
        elif rt == 0x80 and req == 0:
            resp = b'\x00\x00'
        elif rt == 0xA1 and req == 0xFE:
            resp = b'\x00'          # GET MAX LUN: una
        elif rt == 0x21 and req == 0xFF:
            self.salida = b''       # reinicio del almacenamiento masivo
            self.csw = None
        elif rt in (0x00, 0x01, 0x02) and req in (1, 3, 9, 11):
            pass                    # CLEAR/SET FEATURE, SET CONFIGURATION/INTERFACE
        else:
            self.reg('usbredir: control %02X %02X %04X sin atender' % (rt, req, valor))
            estado = STALL
        resp = resp[:largo]
        cab = struct.pack('<BBBBHHH', ep, req, rt, estado, valor, indice, len(resp) if ep & 0x80 else len(datos))
        self.manda(CONTROL, id_, cab, resp if ep & 0x80 else b'')

    def responde_granel(self, id_, ep, estado, datos=b'', n=None):
        # (a la salida, sin datos: el largo es lo que se ha recibido)
        if n is None:
            n = len(datos)
        self.manda(BULK, id_, struct.pack('<BBHIH', ep, estado, n & 0xFFFF, 0, n >> 16), datos)

    def granel(self, id_, cuerpo):
        ep, _, largo, _, alto = struct.unpack('<BBHIH', cuerpo[:10])
        largo |= alto << 16
        datos = cuerpo[10:]
        if ep & 0x80:
            # entrada: los datos de la orden y, al final, el CSW
            if self.salida:
                trozo = self.salida[:largo]
                self.salida = self.salida[len(trozo):]
                self.responde_granel(id_, ep, OK, trozo)
                return
            if self.csw is not None:
                c = self.csw
                self.csw = None
                self.responde_granel(id_, ep, OK, c)
                return
            self.responde_granel(id_, ep, OK, b'')
            return
        # salida: un CBW, o los datos de una orden de escritura (MODE SELECT)
        if self.cbw_datos:
            cbw, falta, junto = self.cbw_datos
            junto += datos
            if len(junto) < falta:
                self.cbw_datos = (cbw, falta, junto)
                self.responde_granel(id_, ep, OK, n=len(datos))
                return
            self.cbw_datos = None
            self.responde_granel(id_, ep, OK, n=len(datos))
            self.ejecuta(cbw, junto)
            return
        if len(datos) != 31 or datos[:4] != b'USBC':
            self.reg('usbredir: CBW raro (%d octetos)' % len(datos))
            self.responde_granel(id_, ep, STALL)
            return
        self.responde_granel(id_, ep, OK, n=len(datos))
        n = struct.unpack('<I', datos[8:12])[0]
        if n and not (datos[12] & 0x80):
            self.cbw_datos = (datos, n, b'')
            return
        self.ejecuta(datos, b'')

    def ejecuta(self, cbw, de_salida):
        etiqueta = cbw[4:8]
        n = struct.unpack('<I', cbw[8:12])[0]
        entra = cbw[12] & 0x80
        cdb = bytearray(cbw[15:31])
        with self.d.cerrojo:
            try:
                r = L.orden_scsi(self.d, cdb, de_salida, self.reg) or b''
                estado = 0
            except L.Orden as e:
                self.d.sentido = e.args[0]
                self.reg('  -> CHECK CONDITION %X/%02X/%02X' % e.args[0])
                r = b''
                estado = 1
        if entra:
            r = r[:n]
            self.salida = r
        resto = n - (len(r) if entra else len(de_salida))
        self.csw = b'USBS' + etiqueta + struct.pack('<I', max(resto, 0)) + bytes([estado])


def main():
    a = argparse.ArgumentParser()
    a.add_argument('imagen')
    a.add_argument('--puerto', type=int, required=True)
    a.add_argument('--registro')
    a.add_argument('--sin-cdda', action='store_true')
    a.add_argument('--cdtext')
    a.add_argument('--rayas')
    a.add_argument('--ruido')
    o = a.parse_args()
    d = L.Disco(o.imagen, o.sin_cdda, o.cdtext, o.rayas, o.ruido)
    f = open(o.registro, 'a', buffering=1) if o.registro else sys.stderr
    cerrojo = threading.Lock()

    def reg(t):
        with cerrojo:
            f.write('%.2f %s\n' % (time.monotonic(), t))
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(('127.0.0.1', o.puerto))
    srv.listen(1)
    reg('lector_usb: %d sectores, %d pistas, en 127.0.0.1:%d' % (d.sectores, len(d.pistas), o.puerto))
    while True:
        c, _ = srv.accept()
        c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        ap = Aparato(c, d, reg)
        try:
            ap.arranca()
            ap.bucle()
        except (EOFError, ConnectionError):
            reg('lector_usb: QEMU se ha ido')
        c.close()


if __name__ == '__main__':
    main()
