#!/usr/bin/env python3
# Hispa-DOS - un lector de CD con un CD de MÚSICA puesto, para las pruebas
# (QEMU no tiene CD de música: su lector IDE/AHCI solo sabe de CD de datos).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Es un «objetivo» iSCSI mínimo (RFC 7143, sin resúmenes ni recuperación de
# errores) con un solo lector (tipo 5, MMC) que contesta las órdenes de un
# lector de verdad con la imagen en crudo de haz_cd.py (2352 octetos por
# sector, todas las pistas de sonido). QEMU lo abre con su controlador iscsi
# (libiscsi) y lo pasa tal cual al sistema invitado con scsi-generic, que
# va colgado de una memoria USB (usb-bot): el invitado ve un lector de CD por
# USB y le manda las órdenes de MMC que quiera; aquí se contestan:
#   TEST UNIT READY, REQUEST SENSE, INQUIRY, MODE SENSE/SELECT (6 y 10),
#   READ CAPACITY, READ(10)/(12) (en un sector de sonido: «modo no válido
#   para esta pista», 05/64/00, como un lector de verdad), READ TOC (formatos
#   0, 1 y 2, en LBA y en MSF), READ SUB-CHANNEL (la posición, con la
#   reproducción «analógica» simulada por el reloj), PLAY AUDIO (10) y MSF,
#   PAUSE/RESUME, STOP PLAY/SCAN, READ CD (BEh: la clase esperada y lo que se
#   pide de cada sector), GET CONFIGURATION, GET EVENT STATUS NOTIFICATION,
#   READ DISC INFORMATION, START STOP UNIT, PREVENT ALLOW, SEEK, SET CD
#   SPEED y REPORT LUNS. Lo demás, «orden no válida» (05/20/00).
# Cada orden queda apuntada en el registro (--registro), una línea por orden,
# para que la prueba sepa qué ha pedido el invitado.
#
# Con --sin-cdda el lector no acepta READ CD con la clase «CD-DA» (05/24/00),
# como algunos lectores de verdad: así se prueba la vuelta en crudo.
#
# (COPIAR-CD) Para «Copiar el CD» del Reproductor:
#   --cdtext "Disco|Artista|Título 1|Título 2|..."  el disco lleva CD-Text
#       (READ TOC formato 5: los paquetes de 18 octetos, con su CRC); sin
#       esto, READ TOC formato 5 dice «campo no válido» (05/24), como un
#       lector con un disco sin CD-Text;
#   --rayas "lba:veces,..."  esos sectores fallan (03/11/05, «no se puede
#       leer», un rayón) las primeras «veces» que se piden;
#   --ruido "lba:veces,..."  esos sectores salen con otros octetos las
#       primeras «veces», sin decir nada (lo que tapan los lectores de verdad:
#       solo se ve leyendo dos veces).
#
# Uso: lector_iscsi.py IMAGEN.BIN --puerto N [--registro ARCHIVO] [--sin-cdda]
#                      [--cdtext ...] [--rayas ...] [--ruido ...]
#   QEMU: -drive file=iscsi://127.0.0.1:N/iqn.2026-11.es.hispados:cd/0,if=none,id=cdm
#         -device usb-bot,id=bot -device scsi-generic,bus=bot.0,drive=cdm
import argparse
import socket
import socketserver
import struct
import sys
import threading
import time

SECTOR = 2352
IQN = 'iqn.2026-11.es.hispados:cd'


def crc_cdtext(d):
    c = 0
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c ^ 0xFFFF


def haz_cdtext(texto):
    """«Disco|Artista|T1|T2...» -> los paquetes de CD-Text (bloque 0, ISO-8859-1)"""
    partes = texto.split('|')
    disco, artista, titulos = partes[0], partes[1], partes[2:]
    paquetes = []
    sec = 0
    for tipo, textos in ((0x80, [disco] + titulos), (0x81, [artista] + [artista] * len(titulos))):
        flujo = b''
        empieza = []   # (posición en el flujo, pista)
        for pista, t in enumerate(textos):
            empieza.append((len(flujo), pista))
            flujo += t.encode('latin-1', 'replace') + b'\0'
        for i in range(0, len(flujo), 12):
            trozo = flujo[i:i + 12].ljust(12, b'\0')
            # la pista del primer texto que hay en el paquete (o del que sigue), y la posición en él
            pista = max(p for (q, p) in empieza if q <= i)
            pos = min(i - max(q for (q, p) in empieza if q <= i), 15)
            cab = bytes([tipo, pista, sec & 0xFF, pos])
            cuerpo = cab + trozo
            c = crc_cdtext(cuerpo)
            paquetes.append(cuerpo + bytes([c >> 8, c & 0xFF]))
            sec += 1
    # el de los tamaños (8F): el juego de letras ISO-8859-1 (0), la primera y la última pista
    info = bytes([0, 1, len(titulos)]) + bytes(33)
    for k in range(3):
        cuerpo = bytes([0x8F, k, sec & 0xFF, 0]) + info[k * 12:k * 12 + 12]
        c = crc_cdtext(cuerpo)
        paquetes.append(cuerpo + bytes([c >> 8, c & 0xFF]))
        sec += 1
    return b''.join(paquetes)


def lee_veces(t):
    r = {}
    for x in (t or '').split(','):
        if ':' in x:
            a, b = x.split(':')
            r[int(a)] = int(b)
    return r


class Disco:
    def __init__(self, ruta, sin_cdda, cdtext=None, rayas=None, ruido=None):
        self.cdtext = haz_cdtext(cdtext) if cdtext else b''
        self.rayas = lee_veces(rayas)
        self.ruido = lee_veces(ruido)
        with open(ruta, 'rb') as f:
            self.datos = f.read()
        self.sectores = len(self.datos) // SECTOR
        self.sin_cdda = sin_cdda
        # las pistas: de la hoja .TOC de haz_cd.py, si está; si no, una sola
        self.pistas = []
        try:
            with open(ruta[:-4] + '.TOC') as f:
                for lin in f:
                    n, lba, sec = [int(x) for x in lin.split()[:3]]
                    self.pistas.append((n, lba))
        except OSError:
            self.pistas = [(1, 0)]
        self.sentido = (0, 0, 0)
        self.vol = bytes([0x0E, 0x0E, 0x04, 0, 0, 0, 0, 0, 1, 0xFF, 2, 0xFF, 0, 0, 0, 0])
        # la reproducción «analógica» (PLAY AUDIO): desde, hasta, cuándo empezó
        self.tocando = None
        self.pausa = None
        self.acabado = False
        self.cerrojo = threading.Lock()


def msf(lba):
    lba += 150
    return lba // 4500, (lba // 75) % 60, lba % 75


def de_msf(m, s, f):
    return m * 4500 + s * 75 + f - 150


class Orden(Exception):
    pass


def falla(clave, asc, ascq=0):
    raise Orden((clave, asc, ascq))


def posicion(d):
    """(estado de sonido, lba actual) de la reproducción simulada"""
    if d.tocando:
        desde, hasta, t0 = d.tocando
        lba = desde + int((time.monotonic() - t0) * 75)
        if lba >= hasta:
            d.tocando = None
            d.acabado = True
            return 0x13, hasta
        return 0x11, lba
    if d.pausa is not None:
        return 0x12, d.pausa[0]
    if d.acabado:
        d.acabado = False
        return 0x13, 0
    return 0x15, 0


def pista_de(d, lba):
    n = d.pistas[0][0]
    ini = d.pistas[0][1]
    for p, l in d.pistas:
        if lba >= l:
            n, ini = p, l
    return n, ini


def orden_scsi(d, cdb, datos_salida, reg):
    op = cdb[0]
    lon = lambda: (cdb[7] << 8) | cdb[8]
    if op == 0x00:
        reg('TEST UNIT READY')
        return b''
    if op == 0x03:
        c, a, q = d.sentido
        d.sentido = (0, 0, 0)
        reg('REQUEST SENSE')
        s = bytearray(18)
        s[0] = 0x70
        s[2] = c
        s[7] = 10
        s[12] = a
        s[13] = q
        return bytes(s[:cdb[4] or 18])
    if op == 0x12:
        reg('INQUIRY evpd=%d pagina=%02X' % (cdb[1] & 1, cdb[2]))
        largo = (cdb[3] << 8) | cdb[4]
        if cdb[1] & 1:
            if cdb[2] == 0x00:
                r = bytes([5, 0, 0, 3, 0x00, 0x80, 0x83])
            elif cdb[2] == 0x80:
                r = bytes([5, 0x80, 0, 8]) + b'HISPA001'
            elif cdb[2] == 0x83:
                ident = b'HISPA   CDMUSICA'
                r = bytes([5, 0x83, 0, 4 + len(ident), 2, 1, 0, len(ident)]) + ident
            else:
                falla(5, 0x24)
        else:
            r = bytes([5, 0x80, 5, 2, 31, 0, 0, 0]) + b'HISPA   ' + b'CD MUSICA PRUEBA' + b'1.0 '
        return r[:largo]
    if op in (0x1A, 0x5A):
        pag = cdb[2] & 0x3F
        reg('MODE SENSE pagina=%02X' % pag)
        cuerpo = b''
        if pag in (0x0E, 0x3F):
            cuerpo += d.vol
        if pag in (0x2A, 0x3F):
            # capacidades: lee CD-DA (byte 5, bit 0) con precisión (bit 1), toca sonido (byte 4, bit 0)
            cuerpo += bytes([0x2A, 0x12, 0, 0, 0x01, 0x03, 0x28, 0, 0x02, 0xC0, 0, 0xFF, 0, 0, 0x02, 0xC0, 0, 0, 0, 0])
        if not cuerpo and pag not in (0x01, 0x0D, 0x1A, 0x1D):
            falla(5, 0x24)
        if op == 0x1A:
            r = bytes([3 + len(cuerpo), 0, 0, 0]) + cuerpo
            return r[:cdb[4]]
        r = struct.pack('>H', 6 + len(cuerpo)) + bytes(6) + cuerpo
        return r[:lon()]
    if op in (0x15, 0x55):
        reg('MODE SELECT %d octetos' % len(datos_salida))
        cab = 4 if op == 0x15 else 8
        p = datos_salida[cab:]
        if len(p) >= 16 and p[0] & 0x3F == 0x0E:
            d.vol = bytes([0x0E, 0x0E]) + bytes(p[2:16])
            reg('VOLUMEN %d %d' % (d.vol[9], d.vol[11]))
        return b''
    if op == 0x25:
        reg('READ CAPACITY')
        return struct.pack('>II', d.sectores - 1, 2048)
    if op in (0x28, 0xA8):
        lba = struct.unpack('>I', bytes(cdb[2:6]))[0]
        reg('READ lba=%d' % lba)
        falla(5, 0x64, 0)       # un sector de sonido no se lee como de datos
    if op == 0x43:
        en_msf = (cdb[1] >> 1) & 1
        fmt = cdb[2] & 0x0F
        if fmt == 0 and cdb[9] >> 6:
            fmt = cdb[9] >> 6
        desde = cdb[6]
        reg('READ TOC formato=%d msf=%d desde=%d largo=%d' % (fmt, en_msf, desde, lon()))

        def dire(lba):
            if en_msf:
                m, s, f = msf(lba)
                return bytes([0, m, s, f])
            return struct.pack('>I', lba)
        primera, ultima = d.pistas[0][0], d.pistas[-1][0]
        if fmt == 0:
            cuerpo = b''
            for n, l in d.pistas:
                if n >= desde or desde == 0:
                    cuerpo += bytes([0, 0x10, n, 0]) + dire(l)
            if desde <= 0xAA:
                cuerpo += bytes([0, 0x10, 0xAA, 0]) + dire(d.sectores)
            if desde > ultima and desde != 0xAA:
                falla(5, 0x24)
            r = struct.pack('>H', 2 + len(cuerpo)) + bytes([primera, ultima]) + cuerpo
        elif fmt == 1:
            r = struct.pack('>H', 10) + bytes([1, 1, 0, 0x10, primera, 0]) + dire(d.pistas[0][1])
        elif fmt == 2:
            cuerpo = b''
            m, s, f = msf(d.sectores)
            cuerpo += bytes([1, 0x10, 0, 0xA0, 0, 0, 0, 0, primera, 0, 0])
            cuerpo += bytes([1, 0x10, 0, 0xA1, 0, 0, 0, 0, ultima, 0, 0])
            cuerpo += bytes([1, 0x10, 0, 0xA2, 0, 0, 0, 0, m, s, f])
            for n, l in d.pistas:
                m, s, f = msf(l)
                cuerpo += bytes([1, 0x10, 0, n, 0, 0, 0, 0, m, s, f])
            r = struct.pack('>H', 2 + len(cuerpo)) + bytes([1, 1]) + cuerpo
        elif fmt == 5 and d.cdtext:
            # (COPIAR-CD) el CD-Text
            r = struct.pack('>H', 2 + len(d.cdtext)) + bytes([0, 0]) + d.cdtext
        else:
            falla(5, 0x24)
        return r[:lon()]
    if op == 0x42:
        en_msf = (cdb[1] >> 1) & 1
        estado, lba = posicion(d)
        n, ini = pista_de(d, lba)
        reg('READ SUB-CHANNEL estado=%02X lba=%d' % (estado, lba))
        if not (cdb[2] & 0x40):
            return bytes([0, estado, 0, 0])[:lon()]

        def dire(x, relativa=False):
            if en_msf:
                if relativa:
                    x += 0 - 150 + 150
                    m, s, f = x // 4500, (x // 75) % 60, x % 75
                else:
                    m, s, f = msf(x)
                return bytes([0, m, s, f])
            return struct.pack('>I', x)
        r = bytes([0, estado, 0, 12, 1, 0x10, n, 1]) + dire(lba) + dire(lba - ini, True)
        return r[:lon()]
    if op in (0x45, 0x47, 0xA5):
        if op == 0x47:
            desde = de_msf(cdb[3], cdb[4], cdb[5])
            hasta = de_msf(cdb[6], cdb[7], cdb[8])
        elif op == 0x45:
            desde = struct.unpack('>I', bytes(cdb[2:6]))[0]
            hasta = desde + ((cdb[7] << 8) | cdb[8])
        else:
            desde = struct.unpack('>I', bytes(cdb[2:6]))[0]
            hasta = desde + struct.unpack('>I', bytes(cdb[6:10]))[0]
        reg('PLAY AUDIO desde=%d hasta=%d' % (desde, hasta))
        if desde < 0 or hasta > d.sectores or hasta < desde:
            falla(5, 0x21)
        d.pausa = None
        d.acabado = False
        d.tocando = (desde, hasta, time.monotonic()) if hasta > desde else None
        return b''
    if op == 0x4B:
        reanuda = cdb[8] & 1
        reg('PAUSE/RESUME reanudar=%d' % reanuda)
        if reanuda:
            if d.pausa is None:
                falla(5, 0x2C)
            lba, hasta = d.pausa
            d.pausa = None
            d.tocando = (lba, hasta, time.monotonic())
        else:
            if not d.tocando:
                falla(5, 0x2C)
            _, lba = posicion(d)
            hasta = d.tocando[1] if d.tocando else lba
            d.tocando = None
            d.pausa = (lba, hasta)
        return b''
    if op == 0x4E:
        reg('STOP PLAY/SCAN')
        d.tocando = None
        d.pausa = None
        return b''
    if op == 0xBE:
        clase = (cdb[1] >> 2) & 7
        lba = struct.unpack('>I', bytes(cdb[2:6]))[0]
        n = (cdb[6] << 16) | (cdb[7] << 8) | cdb[8]
        que = cdb[9]
        reg('READ CD lba=%d n=%d clase=%d campos=%02X' % (lba, n, clase, que))
        if clase == 1 and d.sin_cdda:
            falla(5, 0x24)
        if clase not in (0, 1):
            falla(5, 0x64)
        if lba + n > d.sectores:
            falla(5, 0x21)
        if not (que & 0xF8):
            return b''
        # (COPIAR-CD) los rayones y el ruido de mentira
        for x in range(lba, lba + n):
            if d.rayas.get(x, 0) > 0:
                d.rayas[x] -= 1
                reg('  RAYA en %d (quedan %d)' % (x, d.rayas[x]))
                falla(3, 0x11, 5)
        r = bytearray(d.datos[lba * SECTOR:(lba + n) * SECTOR])
        for x in range(lba, lba + n):
            if d.ruido.get(x, 0) > 0:
                d.ruido[x] -= 1
                reg('  RUIDO en %d (quedan %d)' % (x, d.ruido[x]))
                o = (x - lba) * SECTOR
                for j in range(0, SECTOR, 7):
                    r[o + j] ^= (0x55 + d.ruido[x] + j) & 0xFF
        return bytes(r)
    if op == 0x46:
        reg('GET CONFIGURATION')
        return (struct.pack('>IHH', 4, 0, 0x0008))[:lon()]
    if op == 0x4A:
        reg('GET EVENT STATUS')
        return bytes([0, 6, 4, 0x10, 0, 2, 0, 0])[:lon()]
    if op == 0x51:
        reg('READ DISC INFORMATION')
        r = bytearray(34)
        r[1] = 32
        r[2] = 0x0E
        r[3] = 1
        r[4] = 1
        r[5] = d.pistas[0][0]
        r[6] = d.pistas[-1][0]
        return bytes(r[:lon()])
    if op in (0x1B, 0x1E, 0x2B, 0xBB, 0x35):
        reg({0x1B: 'START STOP UNIT', 0x1E: 'PREVENT ALLOW', 0x2B: 'SEEK', 0xBB: 'SET CD SPEED', 0x35: 'SYNCHRONIZE CACHE'}[op])
        return b''
    if op == 0xA0:
        reg('REPORT LUNS')
        return struct.pack('>II', 8, 0) + bytes(8)
    reg('orden %02X: no la conoce' % op)
    falla(5, 0x20)


class Sesion(socketserver.BaseRequestHandler):
    def lee(self, n):
        b = b''
        while len(b) < n:
            t = self.request.recv(n - len(b))
            if not t:
                raise EOFError
            b += t
        return b

    def manda(self, bhs, datos=b''):
        bhs = bytearray(bhs)
        bhs[5:8] = struct.pack('>I', len(datos))[1:]
        relleno = (-len(datos)) % 4
        self.request.sendall(bytes(bhs) + datos + bytes(relleno))

    def handle(self):
        d = self.server.disco
        reg = self.server.reg
        self.statsn = 0
        self.max_seg = 8192
        try:
            while True:
                bhs = self.lee(48)
                ahs = bhs[4] * 4
                largo = struct.unpack('>I', b'\0' + bhs[5:8])[0]
                if ahs:
                    self.lee(ahs)
                datos = self.lee(largo + ((-largo) % 4))[:largo]
                op = bhs[0] & 0x3F
                cmdsn = struct.unpack('>I', bhs[24:28])[0]
                self.expcmd = cmdsn + (0 if bhs[0] & 0x40 else 1)
                if op == 0x03:
                    self.login(bhs, datos)
                elif op == 0x01:
                    self.scsi(bhs, datos, d, reg)
                elif op == 0x00:
                    if bhs[16:20] != b'\xff\xff\xff\xff':
                        r = bytearray(48)
                        r[0] = 0x20
                        r[1] = 0x80
                        r[8:16] = bhs[8:16]
                        r[16:20] = bhs[16:20]
                        r[20:24] = b'\xff\xff\xff\xff'
                        self.pon_sn(r)
                        self.manda(r, datos)
                elif op == 0x04:
                    texto = b''
                    if b'SendTargets' in datos:
                        texto = ('TargetName=%s\0TargetAddress=127.0.0.1:%d,1\0' % (IQN, self.server.server_address[1])).encode()
                    r = bytearray(48)
                    r[0] = 0x24
                    r[1] = 0x80
                    r[16:20] = bhs[16:20]
                    r[20:24] = b'\xff\xff\xff\xff'
                    self.pon_sn(r)
                    self.manda(r, texto)
                elif op == 0x02:
                    r = bytearray(48)
                    r[0] = 0x22
                    r[1] = 0x80
                    r[16:20] = bhs[16:20]
                    self.pon_sn(r)
                    self.manda(r)
                elif op == 0x06:
                    r = bytearray(48)
                    r[0] = 0x26
                    r[1] = 0x80
                    r[16:20] = bhs[16:20]
                    self.pon_sn(r)
                    self.manda(r)
                    return
                else:
                    reg('iSCSI: PDU %02X sin atender' % op)
        except (EOFError, ConnectionError):
            return

    def pon_sn(self, r, con_estado=True):
        if con_estado:
            r[24:28] = struct.pack('>I', self.statsn)
            self.statsn += 1
        r[28:32] = struct.pack('>I', self.expcmd)
        r[32:36] = struct.pack('>I', self.expcmd + 32)

    def login(self, bhs, datos):
        claves = {}
        for kv in datos.split(b'\0'):
            if b'=' in kv:
                k, v = kv.split(b'=', 1)
                claves[k.decode()] = v.decode()
        if 'MaxRecvDataSegmentLength' in claves:
            self.max_seg = int(claves['MaxRecvDataSegmentLength'])
        csg = (bhs[1] >> 2) & 3
        trans = bhs[1] & 0x80
        nsg = bhs[1] & 3
        resp = {}
        if csg == 0:
            resp['TargetPortalGroupTag'] = '1'
            if 'AuthMethod' in claves:
                resp['AuthMethod'] = 'None'
        fijas = {'HeaderDigest': 'None', 'DataDigest': 'None', 'InitialR2T': 'Yes', 'ImmediateData': 'Yes',
                 'MaxBurstLength': '262144', 'FirstBurstLength': '65536', 'DefaultTime2Wait': '0',
                 'DefaultTime2Retain': '0', 'MaxOutstandingR2T': '1', 'DataPDUInOrder': 'Yes',
                 'DataSequenceInOrder': 'Yes', 'ErrorRecoveryLevel': '0', 'MaxConnections': '1',
                 'IFMarker': 'No', 'OFMarker': 'No'}
        for k in claves:
            if k in fijas:
                resp[k] = fijas[k]
        if 'MaxRecvDataSegmentLength' in claves or csg == 1:
            resp['MaxRecvDataSegmentLength'] = '262144'
        texto = b''.join(('%s=%s' % kv).encode() + b'\0' for kv in resp.items())
        r = bytearray(48)
        r[0] = 0x23
        r[1] = (trans | (csg << 2) | nsg) if trans else (csg << 2)
        r[8:14] = bhs[8:14]
        if trans and nsg == 3:
            r[14:16] = b'\x00\x01'
        r[16:20] = bhs[16:20]
        self.statsn = struct.unpack('>I', bhs[28:32])[0]
        self.pon_sn(r)
        self.manda(r, texto)

    def scsi(self, bhs, datos, d, reg):
        cdb = bytearray(bhs[32:48])
        itt = bhs[16:20]
        edtl = struct.unpack('>I', bhs[20:24])[0]
        with d.cerrojo:
            if cdb[0] == 0xBE and self.server.ver_largo:
                reg('  (el iniciador espera %d octetos)' % edtl)
            try:
                r = orden_scsi(d, cdb, datos, reg)
                estado = 0
            except Orden as e:
                d.sentido = e.args[0]
                reg('  -> CHECK CONDITION %X/%02X/%02X' % e.args[0])
                r = None
                estado = 2
        if estado == 0 and r and (bhs[1] & 0x40):
            r = r[:edtl]
            off = 0
            dsn = 0
            while off < len(r):
                trozo = r[off:off + self.max_seg]
                ultimo = off + len(trozo) >= len(r)
                p = bytearray(48)
                p[0] = 0x25
                p[1] = 0x80 if ultimo else 0
                p[8:16] = bhs[8:16]
                p[16:20] = itt
                p[20:24] = b'\xff\xff\xff\xff'
                if ultimo:
                    p[1] |= 0x01
                    p[3] = 0
                    resid = edtl - len(r)
                    if resid > 0:
                        p[1] |= 0x02
                        p[44:48] = struct.pack('>I', resid)
                    self.pon_sn(p)
                else:
                    self.pon_sn(p, False)
                p[36:40] = struct.pack('>I', dsn)
                p[40:44] = struct.pack('>I', off)
                self.manda(p, trozo)
                off += len(trozo)
                dsn += 1
            return
        p = bytearray(48)
        p[0] = 0x21
        p[1] = 0x80
        p[3] = estado
        p[16:20] = itt
        sentido = b''
        if estado == 2:
            c, a, q = d.sentido
            s = bytearray(18)
            s[0] = 0x70
            s[2] = c
            s[7] = 10
            s[12] = a
            s[13] = q
            sentido = struct.pack('>H', 18) + bytes(s)
        if edtl and (bhs[1] & 0x40):
            p[1] |= 0x02
            p[44:48] = struct.pack('>I', edtl)
        self.pon_sn(p)
        self.manda(p, sentido)


class Servidor(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main():
    a = argparse.ArgumentParser()
    a.add_argument('imagen')
    a.add_argument('--puerto', type=int, default=3260)
    a.add_argument('--registro')
    a.add_argument('--sin-cdda', action='store_true')
    a.add_argument('--cdtext')
    a.add_argument('--rayas')
    a.add_argument('--ruido')
    o = a.parse_args()
    d = Disco(o.imagen, o.sin_cdda, o.cdtext, o.rayas, o.ruido)
    f = open(o.registro, 'a', buffering=1) if o.registro else sys.stderr
    cerrojo = threading.Lock()

    def reg(t):
        with cerrojo:
            f.write('%.2f %s\n' % (time.monotonic(), t))
    s = Servidor(('127.0.0.1', o.puerto), Sesion)
    s.disco = d
    s.ver_largo = True
    s.reg = reg
    reg('lector_iscsi: %d sectores, %d pistas, en 127.0.0.1:%d' % (d.sectores, len(d.pistas), o.puerto))
    s.serve_forever()


if __name__ == '__main__':
    main()
