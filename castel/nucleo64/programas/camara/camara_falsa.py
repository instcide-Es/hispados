#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo64/programas/camara/camara_falsa.py - Hispa-64, la cámara: una cámara
USB de mentira para QEMU (docs/64/HISPA-64.md, sección 75).

QEMU no trae una cámara USB emulada, pero sí «usb-redir»: un aparato USB cuyo
otro lado está en un programa de fuera, hablando el protocolo usbredir (el de
SPICE, público: usbredirproto.h). Este guion es ese otro lado: una cámara de
clase vídeo (UVC 1.10) como las de los portátiles, entera:

  - sus descriptores (el de configuración es el de MCAMARA vuelca: MJPEG y
    YUY2, siete variantes isócronas de 192 a 3 x 1.024 octetos por
    microtrama; con --granel, una sola variante con un extremo a granel);
  - el trato (las peticiones «probe» y «commit» a la interfaz de flujo);
  - el vídeo: las tramas MJPEG sin tablas de Huffman de MCAMARA tramas
    (tNN.sin), una tras otra, troceadas en paquetes con su cabecera de 12
    octetos, a su ritmo (8.000 paquetes por segundo, casi todos vacíos, como
    una cámara de verdad), por el extremo isócrono 0x81 o a granel;
  - con --fallos, como las cámaras de verdad cuando van mal: cada 7 tramas
    una con el bit de error, y cada 11 una con un paquete que llega mal (un
    error de transacción: la controladora lo da por perdido);
  - la resolución del trato: las tramas de 640 x 480 (tNN.sin), de 320 x 240
    (qNN.sin) o de 1280 x 720 (gNN.sin), si las hay; a 320 x 240 pide menos
    octetos por microtrama (800: otra variante, como las de verdad);
  - los mandos de la imagen de su unidad de proceso (el brillo, el contraste
    y la saturación: GET_INFO, GET_MIN, GET_MAX, GET_RES, GET_DEF, GET_CUR y
    SET_CUR), que apunta («MANDO brillo 10»);
  - --nombre y --producto: otra cámara (para probar con dos enchufadas).

Y apunta en --registro todo lo que le piden, con su hora: así las pruebas
comprueban desde fuera que la cámara solo ha estado «encendida» (mandando)
cuando tenía que estarlo, y nunca sin el permiso del usuario.

  camara_falsa.py --enchufe RUTA --descriptor camara.bin --tramas CARPETA
                  [--registro ARCHIVO] [--carga 3072] [--por-segundo 30]
                  [--granel] [--fallos] [--plena]

QEMU: -chardev socket,id=cam,path=RUTA -device usb-redir,chardev=cam,bus=xhci.0
El guion espera a QEMU (escucha en RUTA, un enchufe de Unix) y acaba cuando
QEMU cierra. No usa nada de fuera de la biblioteca de Python.
"""
import argparse
import glob
import os
import socket
import struct
import sys
import threading
import time

# ---- el protocolo usbredir (usbredirproto.h) ----
HOLA, CONECTA, DESCONECTA, REINICIA, INTERFACES, EXTREMOS = 0, 1, 2, 3, 4, 5
PON_CONF, PIDE_CONF, CONF_ESTADO, PON_VARIANTE, PIDE_VARIANTE, VARIANTE_ESTADO = 6, 7, 8, 9, 10, 11
EMPIEZA_ISO, PARA_ISO, ISO_ESTADO, EMPIEZA_INT, PARA_INT, INT_ESTADO = 12, 13, 14, 15, 16, 17
CANCELA = 21
P_CONTROL, P_GRANEL, P_ISO, P_INT = 100, 101, 102, 103
BIEN, CANCELADO, NO_VALE, ERROR_ES, PARADA = 0, 1, 2, 3, 4
CAP_VERSION, CAP_PAQUETE, CAP_ID64, CAP_GRANEL32 = 1, 4, 5, 6
T_ISO, T_GRANEL, T_INT, T_NADA = 1, 2, 3, 255


class Camara:
    def __init__(self, a):
        self.a = a
        self.s = None
        self.id64 = False
        self.cerrojo = threading.Lock()
        self.t0 = time.monotonic()
        self.reg = open(a.registro, 'w', buffering=1) if a.registro else None
        self.conf = open(a.descriptor, 'rb').read()
        if a.granel:
            self.conf = self.a_granel(self.conf)
        # las tramas de cada tamaño del MJPEG (tamaño 2: 640 x 480; 3: 320 x 240; 1: 1280 x 720)
        self.juegos = {}
        for tam, letra in ((2, 't'), (3, 'q'), (1, 'g')):
            j = [open(f, 'rb').read() for f in sorted(glob.glob(os.path.join(a.tramas, letra + '[0-9]*.sin')))]
            if j and a.gorda:
                # tramas tan grandes como las de una cámara de verdad con algo delante (unos 60 KB a 640 x 480): la
                # misma imagen, con segmentos de comentario (FFFE) detrás del principio (FFD8) hasta «gorda» octetos
                j = [self.engorda(t, a.gorda, k) for k, t in enumerate(j)]
            if j:
                self.juegos[tam] = j
        if 2 not in self.juegos:
            sys.exit('camara_falsa.py: no hay tramas (t*.sin) en ' + a.tramas)
        self.tramas = self.juegos[2]
        self.variante = 0
        self.iso = False            # el extremo isócrono está mandando
        self.trato = bytearray(34)  # lo último acordado («probe»)
        self.firme = False          # ha habido «commit»
        self.cola = []              # los paquetes de la trama a medias
        self.n_trama = 0
        self.fid = 0
        self.mandadas = 0
        self.paquetes = 0
        self.granel_pide = []       # (id, largo) que esperan datos
        self.vivo = True
        # con poca luz («--poca-luz»): como las cámaras de verdad, con la prioridad de la exposición automática a 1
        # (lo de serie) da la cuarta parte de las tramas que dijo; con 0, todas
        self.prioridad = 1
        # los tamaños del MJPEG y del YUY2 de la cámara de mentira: (formato, tamaño) -> lo más de una trama
        self.maximos = {(1, 1): 1843200, (1, 2): 614400, (1, 3): 153600, (2, 1): 614400, (2, 2): 1843200}
        # los mandos de la imagen (selector: nombre, mínimo, máximo, de serie, con signo)
        self.mandos = {2: ['brillo', -64, 64, 0, True], 3: ['contraste', 0, 95, 32, False], 7: ['saturación', 0, 100, 64, False]}
        self.mando = {k: v[3] for k, v in self.mandos.items()}

    @staticmethod
    def engorda(t, hasta, k):
        if t[:2] != b'\xff\xd8' or len(t) >= hasta:
            return t
        falta, relleno = hasta - len(t), b''
        x = (k * 2654435761 + 12345) & 0xFFFFFFFF
        while falta > 4:
            n = min(falta - 4, 65533)
            cuerpo = bytearray(n)
            for i in range(0, n, 4):
                x = (x * 1103515245 + 12345) & 0xFFFFFFFF
                cuerpo[i:i + 4] = struct.pack('<I', x)[:n - i]
            relleno += b'\xff\xfe' + struct.pack('>H', n + 2) + bytes(cuerpo)
            falta -= n + 4
        return t[:2] + relleno + t[2:]

    def apunta(self, *t):
        linea = '%9.3f %s' % (time.monotonic() - self.t0, ' '.join(str(x) for x in t))
        if self.reg:
            self.reg.write(linea + '\n')
        if self.a.verboso:
            print(linea, flush=True)

    # el descriptor de MCAMARA, con el vídeo a granel: sin las variantes 1 a 7
    # y con un extremo a granel de entrada en la variante 0 de la interfaz 1
    @staticmethod
    def a_granel(d):
        sale, o, dentro = bytearray(), 0, True
        while o + 2 <= len(d) and d[o] >= 2:
            x = bytearray(d[o:o + d[o]])
            if x[1] == 4:
                dentro = x[3] == 0
                if dentro and x[2] == 1:
                    x[4] = 1
            if dentro:
                sale += x
            o += d[o]
        sale += bytes([7, 5, 0x81, 2, 0x00, 0x02, 0])
        struct.pack_into('<H', sale, 2, len(sale))
        return bytes(sale)

    # ---- mandar ----
    def manda(self, tipo, cuerpo=b'', ident=0, hola=False):
        if hola or not self.id64:
            cab = struct.pack('<III', tipo, len(cuerpo), ident & 0xFFFFFFFF)
        else:
            cab = struct.pack('<IIQ', tipo, len(cuerpo), ident)
        with self.cerrojo:
            try:
                self.s.sendall(cab + cuerpo)
            except OSError:
                self.vivo = False

    def lee(self, n):
        b = b''
        while len(b) < n:
            x = self.s.recv(n - len(b))
            if not x:
                raise EOFError
            b += x
        return b

    def extremos(self):
        tipo, intervalo, interfaz, paquete = [T_NADA] * 32, [0] * 32, [0] * 32, [0] * 32
        tipo[0] = 0
        paquete[0] = 64
        # 0x83: el de interrupción de la interfaz de control
        tipo[0x13], intervalo[0x13], interfaz[0x13], paquete[0x13] = T_INT, 6, 0, 16
        if self.a.granel:
            tipo[0x11], intervalo[0x11], interfaz[0x11], paquete[0x11] = T_GRANEL, 0, 1, 512
        elif self.variante:
            tipo[0x11], intervalo[0x11], interfaz[0x11], paquete[0x11] = T_ISO, 1, 1, self.paquete_de(self.variante)
        return bytes(tipo) + bytes(intervalo) + bytes(interfaz) + struct.pack('<32H', *paquete)

    def paquete_de(self, variante):
        o, v = 0, -1
        d = self.conf
        while o + 2 <= len(d) and d[o] >= 2:
            if d[o + 1] == 4:
                v = d[o + 3] if d[o + 2] == 1 else -1
            elif d[o + 1] == 5 and v == variante:
                return struct.unpack_from('<H', d, o + 4)[0]
            o += d[o]
        return 0

    def octetos_de(self, variante):
        p = self.paquete_de(variante)
        return (p & 0x7FF) * (((p >> 11) & 3) + 1)

    def interfaces(self):
        n = [0, 1] + [0] * 30
        clase = [14, 14] + [0] * 30
        sub = [1, 2] + [0] * 30
        return struct.pack('<I', 2) + bytes(n) + bytes(clase) + bytes(sub) + bytes(32)

    # ---- las peticiones de control ----
    def control(self, ident, cab, datos):
        extremo, peticion, tipo, _estado, valor, indice, largo = struct.unpack('<BBBBHHH', cab)
        resp, estado = b'', BIEN
        if tipo == 0x80 and peticion == 6:
            clase, k = valor >> 8, valor & 255
            if clase == 1:
                velocidad = 0x0110 if self.a.plena else 0x0200
                resp = struct.pack('<BBHBBBBHHHBBBB', 18, 1, velocidad, 0xEF, 2, 1, 64, 0x13D3, self.a.producto, 0x0100, 1, 2, 0, 1)
            elif clase == 2 and k == 0:
                resp = self.conf
            elif clase == 3:
                if k == 0:
                    resp = bytes([4, 3, 0x0A, 0x0C])
                else:
                    t = {1: 'Hispa', 2: self.a.nombre}.get(k)
                    if t is None:
                        estado = PARADA
                    else:
                        u = t.encode('utf-16-le')
                        resp = bytes([2 + len(u), 3]) + u
            else:
                estado = PARADA
        elif tipo in (0x21, 0xA1) and (indice & 255) == 1 and (valor >> 8) in (1, 2):
            # el trato con la interfaz de flujo: «probe» (1) y «commit» (2)
            cual = valor >> 8
            if tipo == 0x21 and peticion == 0x01:
                if len(datos) < 26:
                    estado = PARADA
                else:
                    t = bytearray(34)
                    t[:min(34, len(datos))] = datos[:34]
                    formato, tam = t[2], t[3]
                    if (formato, tam) not in self.maximos:
                        formato, tam = 1, 2
                        t[2], t[3] = formato, tam
                    if struct.unpack_from('<I', t, 4)[0] == 0:
                        struct.pack_into('<I', t, 4, 333333)
                    struct.pack_into('<I', t, 18, self.maximos[(formato, tam)])
                    struct.pack_into('<I', t, 22, min(self.a.carga, 800) if (formato, tam) == (1, 3) else self.a.carga)
                    if cual == 1:
                        self.trato = t
                        self.apunta('TRATO probe formato', formato, 'tamaño', tam, 'ritmo', struct.unpack_from('<I', t, 4)[0])
                    else:
                        self.trato = t
                        self.firme = True
                        self.apunta('TRATO commit formato', formato, 'tamaño', tam, 'ritmo', struct.unpack_from('<I', t, 4)[0])
                        self.tramas = self.juegos.get(tam if formato == 1 else 2, self.juegos[2])
                        self.n_trama = 0
            elif tipo == 0xA1 and peticion in (0x81, 0x82, 0x83, 0x87):
                resp = bytes(self.trato)
            elif tipo == 0xA1 and peticion == 0x85:
                resp = struct.pack('<H', 34)
            elif tipo == 0xA1 and peticion == 0x86:
                resp = b'\x03'
            else:
                estado = PARADA
        elif tipo in (0x21, 0xA1) and (indice & 255) == 0 and (indice >> 8) == self.terminal_camara() and (valor >> 8) == 3 and self.terminal_camara():
            # la prioridad de la exposición automática (el terminal de la cámara, mando 3): un octeto
            if tipo == 0x21 and peticion == 0x01 and len(datos) >= 1:
                self.prioridad = 1 if datos[0] else 0
                self.apunta('PRIORIDAD de exposición', self.prioridad)
            elif tipo == 0xA1 and peticion in (0x81, 0x87):
                resp = bytes([self.prioridad if peticion == 0x81 else 1])
            elif tipo == 0xA1 and peticion == 0x86:
                resp = b'\x03'
            else:
                estado = PARADA
        elif tipo in (0x21, 0xA1) and (indice & 255) == 0 and (indice >> 8) == self.unidad_proceso() and (valor >> 8) in self.mandos:
            # los mandos de la imagen de la unidad de proceso: dos octetos (el brillo, con signo)
            sel = valor >> 8
            nombre, mn, mx, serie, signo = self.mandos[sel]
            f = '<h' if signo else '<H'
            if tipo == 0x21 and peticion == 0x01 and len(datos) >= 2:
                v = struct.unpack_from(f, datos)[0]
                if mn <= v <= mx:
                    self.mando[sel] = v
                    self.apunta('MANDO', nombre, v)
                else:
                    estado = PARADA
            elif tipo == 0xA1 and peticion == 0x86:
                resp = b'\x03'
            elif tipo == 0xA1 and peticion in (0x81, 0x82, 0x83, 0x84, 0x87):
                v = {0x81: self.mando[sel], 0x82: mn, 0x83: mx, 0x84: 1, 0x87: serie}[peticion]
                resp = struct.pack(f, v)
            else:
                estado = PARADA
        else:
            # (lo demás: no se sabe)
            self.apunta('CONTROL sin atender tipo %02x petición %02x valor %04x índice %04x' % (tipo, peticion, valor, indice))
            estado = PARADA
        resp = resp[:largo]
        self.manda(P_CONTROL, struct.pack('<BBBBHHH', extremo, peticion, tipo, estado, valor, indice, len(resp)) + resp, ident)

    def terminal_camara(self):
        """El número del terminal de entrada de tipo cámara del descriptor, si dice tener la prioridad de la
        exposición automática (bmControls, bit 2); si no, 0."""
        o, d = 0, self.conf
        while o + 2 <= len(d) and d[o] >= 2:
            if d[o + 1] == 0x24 and d[o] >= 16 and d[o + 2] == 0x02 and d[o + 4] == 0x01 and d[o + 5] == 0x02 and d[o + 14] >= 1 and d[o + 15] & 4:
                return d[o + 3]
            o += d[o]
        return 0

    def unidad_proceso(self):
        """El número de la unidad de proceso del descriptor (0 si no la hay)."""
        o, d = 0, self.conf
        while o + 2 <= len(d) and d[o] >= 2:
            if d[o + 1] == 0x24 and d[o] >= 9 and d[o + 2] == 0x05:
                return d[o + 3]
            o += d[o]
        return 0

    def periodo(self):
        lento = 4 if self.a.poca_luz and self.prioridad else 1
        return lento / self.a.por_segundo

    # ---- el vídeo ----
    def siguiente_trama(self):
        t = self.tramas[self.n_trama % len(self.tramas)]
        k = self.n_trama
        self.n_trama += 1
        if self.a.granel:
            carga = self.a.carga - 12
        else:
            carga = min(self.a.carga, self.octetos_de(self.variante)) - 12
        if carga < 16:
            carga = 16
        con_error = self.a.fallos and k % 7 == 6
        pierde = self.a.fallos and k % 11 == 10
        trozos = [t[o:o + carga] for o in range(0, len(t), carga)]
        for i, x in enumerate(trozos):
            ultimo = i == len(trozos) - 1
            cab = bytearray(12)
            cab[0] = 12
            cab[1] = 0x80 | 0x0C | self.fid | (2 if ultimo else 0) | (0x40 if con_error and i == 0 else 0)
            struct.pack_into('<I', cab, 2, (k * 3000) & 0xFFFFFFFF)
            if pierde and i == len(trozos) // 2 and not ultimo:
                self.cola.append(None)      # (este llega mal: sin datos y con error)
                continue
            self.cola.append(bytes(cab) + x)
        self.fid ^= 1
        self.mandadas += 1
        if con_error or pierde:
            self.apunta('TRAMA', k, 'mala a propósito:', 'bit de error' if con_error else 'un paquete con error')

    def hilo_iso(self):
        # 8 paquetes por milésima (alta velocidad; 1 en velocidad plena): los de la trama y, si no hay, vacíos
        por_ms = 1 if self.a.plena else 8
        sig_trama = time.monotonic()
        sig = time.monotonic()
        vacio = struct.pack('<BBH', 0x81, BIEN, 0)
        while self.vivo:
            ahora = time.monotonic()
            if not self.iso:
                time.sleep(0.002)
                sig = sig_trama = time.monotonic()
                continue
            if ahora < sig:
                time.sleep(min(0.001, sig - ahora))
                continue
            if ahora - sig > 0.05:      # (muy retrasado: no se recupera de golpe)
                sig = ahora
            sig += 0.001
            if ahora >= sig_trama and not self.cola:
                self.siguiente_trama()
                periodo = self.periodo()
                sig_trama += periodo
                if ahora - sig_trama > periodo:
                    sig_trama = ahora
            lote = b''
            for _ in range(por_ms):
                if self.cola:
                    p = self.cola.pop(0)
                    if p is None:
                        cuerpo = struct.pack('<BBH', 0x81, ERROR_ES, 0)
                    else:
                        cuerpo = struct.pack('<BBH', 0x81, BIEN, len(p)) + p
                    self.paquetes += 1
                else:
                    cuerpo = vacio
                if self.id64:
                    lote += struct.pack('<IIQ', P_ISO, len(cuerpo), 0) + cuerpo
                else:
                    lote += struct.pack('<III', P_ISO, len(cuerpo), 0) + cuerpo
            with self.cerrojo:
                try:
                    self.s.sendall(lote)
                except OSError:
                    self.vivo = False

    def hilo_granel(self):
        # a granel: cada pedido de QEMU se lleva un envío (la cabecera y hasta «carga» octetos), a su ritmo
        sig_trama = time.monotonic()
        while self.vivo:
            if not self.granel_pide:
                time.sleep(0.001)
                continue
            if not self.cola:
                ahora = time.monotonic()
                if ahora < sig_trama:
                    time.sleep(min(0.002, sig_trama - ahora))
                    continue
                self.siguiente_trama()
                periodo = self.periodo()
                sig_trama += periodo
                if ahora - sig_trama > periodo:
                    sig_trama = ahora
                if not self.iso:
                    self.iso = True
                    self.apunta('ENCENDIDA a granel (primer pedido de datos)')
            ident, largo = self.granel_pide.pop(0)
            p = self.cola.pop(0)
            if p is None:                   # (a granel no se pierde nada: el USB lo repite)
                continue
            p = p[:largo]
            self.paquetes += 1
            self.manda(P_GRANEL, struct.pack('<BBHIH', 0x81, BIEN, len(p) & 0xFFFF, 0, len(p) >> 16) + p, ident)

    def para(self, por):
        if self.iso:
            self.apunta('APAGADA', por, 'tramas', self.mandadas, 'paquetes', self.paquetes)
        self.iso = False
        self.cola = []

    # ---- el bucle ----
    def atiende(self):
        self.manda(HOLA, b'camara_falsa.py de Hispa-64'.ljust(64, b'\0') + struct.pack('<I', 1 << CAP_VERSION | 1 << CAP_PAQUETE | 1 << CAP_ID64 | 1 << CAP_GRANEL32), hola=True)
        tipo, largo, _ = struct.unpack('<III', self.lee(12))
        cuerpo = self.lee(largo)
        if tipo != HOLA:
            sys.exit('camara_falsa.py: QEMU no saluda')
        caps = struct.unpack_from('<I', cuerpo, 64)[0] if len(cuerpo) >= 68 else 0
        self.id64 = bool(caps & (1 << CAP_ID64))
        if not (caps & (1 << CAP_PAQUETE)) or not (caps & (1 << CAP_GRANEL32)) or not (caps & (1 << CAP_VERSION)):
            sys.exit('camara_falsa.py: este QEMU es demasiado viejo (usbredir sin lo que hace falta)')
        self.apunta('QEMU', cuerpo[:64].split(b'\0')[0].decode('ascii', 'replace'))
        self.manda(INTERFACES, self.interfaces())
        self.manda(EXTREMOS, self.extremos())
        self.manda(CONECTA, struct.pack('<BBBBHHH', 1 if self.a.plena else 2, 0xEF, 2, 1, 0x13D3, self.a.producto, 0x0100))
        threading.Thread(target=self.hilo_granel if self.a.granel else self.hilo_iso, daemon=True).start()
        lcab = 16 if self.id64 else 12
        while self.vivo:
            c = self.lee(lcab)
            if self.id64:
                tipo, largo, ident = struct.unpack('<IIQ', c)
            else:
                tipo, largo, ident = struct.unpack('<III', c)
            cuerpo = self.lee(largo) if largo else b''
            if tipo == P_CONTROL:
                self.control(ident, cuerpo[:10], cuerpo[10:])
            elif tipo == PON_CONF:
                self.apunta('CONFIGURACIÓN', cuerpo[0])
                self.variante = 0
                self.para('otra configuración')
                self.manda(EXTREMOS, self.extremos())
                self.manda(CONF_ESTADO, bytes([BIEN, cuerpo[0]]), ident)
            elif tipo == PIDE_CONF:
                self.manda(CONF_ESTADO, bytes([BIEN, 1]), ident)
            elif tipo == PON_VARIANTE:
                interfaz, variante = cuerpo[0], cuerpo[1]
                bien = interfaz == 0 and variante == 0 or interfaz == 1 and (variante == 0 or (not self.a.granel and 1 <= variante <= 7))
                if bien and interfaz == 1:
                    if variante == 0:
                        self.para('variante 0')
                    self.variante = variante
                    self.apunta('VARIANTE', variante, '(%d octetos por microtrama)' % self.octetos_de(variante) if variante else '(sin vídeo)',
                                '' if self.firme or not variante else 'SIN TRATO')
                    self.manda(EXTREMOS, self.extremos())
                self.manda(VARIANTE_ESTADO, bytes([BIEN if bien else PARADA, interfaz, variante]), ident)
            elif tipo == PIDE_VARIANTE:
                self.manda(VARIANTE_ESTADO, bytes([BIEN, cuerpo[0], self.variante if cuerpo[0] == 1 else 0]), ident)
            elif tipo == EMPIEZA_ISO:
                if cuerpo[0] == 0x81 and self.variante:
                    self.manda(ISO_ESTADO, bytes([BIEN, cuerpo[0]]), ident)
                    if not self.iso:
                        self.apunta('ENCENDIDA variante', self.variante)
                    self.iso = True
                else:
                    self.manda(ISO_ESTADO, bytes([PARADA, cuerpo[0]]), ident)
            elif tipo == PARA_ISO:
                self.para('QEMU deja de pedir')
                self.manda(ISO_ESTADO, bytes([CANCELADO, cuerpo[0]]), ident)
            elif tipo == EMPIEZA_INT:
                self.manda(INT_ESTADO, bytes([BIEN, cuerpo[0]]), ident)
            elif tipo == PARA_INT:
                self.manda(INT_ESTADO, bytes([CANCELADO, cuerpo[0]]), ident)
            elif tipo == P_GRANEL:
                extremo, _e, largo16, _flujo, alto = struct.unpack('<BBHIH', cuerpo[:10])
                if extremo == 0x81 and self.a.granel:
                    self.granel_pide.append((ident, largo16 | alto << 16))
                else:
                    self.manda(P_GRANEL, struct.pack('<BBHIH', extremo, PARADA, 0, 0, 0), ident)
            elif tipo == CANCELA:
                for x in list(self.granel_pide):
                    if x[0] == ident:
                        self.granel_pide.remove(x)
                        self.manda(P_GRANEL, struct.pack('<BBHIH', 0x81, CANCELADO, 0, 0, 0), ident)
                if self.a.granel and not self.granel_pide:
                    self.para('QEMU deja de pedir')
            elif tipo == REINICIA:
                self.apunta('REINICIO')
                self.variante = 0
                self.firme = False
                self.para('reinicio')
            # (lo demás: filtros y avisos que no van con una cámara)


def main():
    p = argparse.ArgumentParser(description='Una cámara USB de mentira para QEMU (usb-redir)')
    p.add_argument('--enchufe', required=True, help='el enchufe de Unix donde se espera a QEMU')
    p.add_argument('--descriptor', required=True, help='el descriptor de configuración (MCAMARA vuelca)')
    p.add_argument('--tramas', required=True, help='la carpeta con las tramas tNN.sin (MCAMARA tramas)')
    p.add_argument('--registro', help='dónde apuntar lo que pasa')
    p.add_argument('--carga', type=int, default=3072, help='octetos por microtrama (o por envío a granel) que dice en el trato')
    p.add_argument('--por-segundo', type=float, default=30.0, dest='por_segundo')
    p.add_argument('--granel', action='store_true', help='el vídeo, a granel')
    p.add_argument('--gorda', type=int, default=0, help='cada trama, de al menos tantos octetos (con comentarios JPEG de relleno)')
    p.add_argument('--poca-luz', action='store_true', dest='poca_luz',
                   help='como con poca luz: con la prioridad de exposición a 1 (lo de serie) da la cuarta parte de las tramas')
    p.add_argument('--fallos', action='store_true', help='con tramas malas de vez en cuando')
    p.add_argument('--plena', action='store_true', help='de velocidad plena (USB 1.1)')
    p.add_argument('--nombre', default='Camara de mentira', help='su nombre (el del aparato USB)')
    p.add_argument('--producto', type=lambda x: int(x, 0), default=0x5654, help='su número de producto (de serie 0x5654)')
    p.add_argument('--verboso', action='store_true')
    a = p.parse_args()
    try:
        os.unlink(a.enchufe)
    except FileNotFoundError:
        pass
    e = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    e.bind(a.enchufe)
    e.listen(1)
    c = Camara(a)
    c.apunta('ESPERA a QEMU en', a.enchufe)
    c.s, _ = e.accept()
    c.apunta('QEMU conectado')
    try:
        c.atiende()
    except (EOFError, OSError):
        pass
    c.para('QEMU ha cerrado')
    c.apunta('FIN tramas', c.mandadas, 'paquetes', c.paquetes)


if __name__ == '__main__':
    main()
