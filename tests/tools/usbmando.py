#!/usr/bin/env python3
"""Un mando USB de mentira para las pruebas: QEMU no trae ningún mando de
juegos USB, pero sí el dispositivo «usb-redir», que pasa a un programa de
fuera todo lo que el sistema invitado le pide a un dispositivo USB (protocolo
usbredir, público: usb-redirection-protocol.txt). Este guion hace de ese
programa: se presenta como un mando con los descriptores de uno real y manda
los informes que se le digan. Así HSPUSB lo enumera por el xHCI de QEMU como
haría con el de verdad (descriptores, descriptor de informe HID, endpoint de
interrupción, informes).

uso: usbmando.py SOCKET PERFIL orden...
  PERFIL: ds4, dsense, luna, stadia, swpro (HID, con el descriptor de informe
          real de tests/mandos/descriptores.json), x360 (tipo Xbox 360) o ptp
          (un touchpad de precisión, como el de la base de la Acer One 10),
          receptor (RATÓN-USB: el receptor de un ratón inalámbrico, de baja
          velocidad, interfaz de ratón de arranque con identificadores en su
          descriptor: el 2 el ratón, el 3 el consumo, el 4 el sistema) o
          receptor0 (el mismo, sin protocolo de arranque: subclase 0, protocolo 0)
          o pantalla (TOUCHPAD-TÁCTIL: una pantalla táctil USB de dos dedos)
          o acer (TECLADO-NUMÉRICO: el teclado de la funda del Acer One 10, ITE
          06CB:2968, con su descriptor de verdad: las teclas en el informe 1
          y las luces también; sin teclado numérico aparte: con la luz de
          Bloq Num encendida, U I O J K L M 7 8 9 dan las teclas del numérico;
          empieza con ella encendida, como lo deja el firmware, y solo hace
          caso de las luces bien mandadas: el informe 1, dos octetos) o
          tecladopc (un teclado USB de sobremesa, sin identificadores)
          o vbox (TABLETA-USB: la «Tableta USB» de VirtualBox, 80EE:0021, la
          que pone por omisión, con su descriptor de verdad (UsbMouse.cpp):
          interfaz 3/0/0, sin protocolo de arranque, X e Y ABSOLUTOS de 16
          bits (0 a 7FFFh), 5 botones, rueda y rueda horizontal; como la de
          verdad, a las peticiones de la clase HID (SET_IDLE, SET_PROTOCOL...)
          contesta STALL)
          Con USBMANDO_SORDO=1, el de la Acer no hace caso de ninguna luz (se
          queda con el numérico incrustado puesto: para «numincrustado»).
  teclas TEXTO   (acer, tecladopc) pulsa y suelta cada letra (a-z, 0-9, el
                 espacio; «+» es Intro)
  uso HH         (acer, tecladopc) pulsa y suelta la tecla de ese uso HID (53:
                 Bloq Num; 5C: el 4 del numérico)
  dedos X Y N T  (pantalla) N dedos en X, Y (de 0 a 4095; N = 0: levantados)
                 y espera T segundos
  raton DX DY B  (receptor) un movimiento del ratón, en el formato que toque:
                 el de arranque (3 octetos) tras SET_PROTOCOL 0; si no, el
                 informe 2 (identificador, 16 botones, X e Y de 12 bits, rueda)
  tableta X Y B  (vbox) la flecha al punto X, Y (de 0 a 32767) con los
                 botones B (bit 0, el izquierdo), como manda VirtualBox
  rep HEX        manda un informe (bytes en hexadecimal)
  wait SEGUNDOS
  espera TEXTO   espera a que TEXTO salga (otra vez) en el registro de la
                 consola del invitado: el fichero de la variable USBMANDO_VE
                 (así los informes salen cuando el programa de DOS que los
                 mira ya está en marcha, tarde lo que tarde en arrancar)
  fin            desconecta el mando
QEMU:  -chardev socket,id=rd,path=SOCKET,server=on,wait=off
       -device usb-redir,chardev=rd,bus=xhci.0
Al acabar las órdenes sigue atendiendo a QEMU hasta que este cierra.

A fake USB gamepad for the tests (usbredir host side for QEMU's usb-redir).
"""
import json, os, select, socket, struct, sys, time

HELLO, DEV_CONNECT, DEV_DISCONNECT, RESET, IF_INFO, EP_INFO = 0, 1, 2, 3, 4, 5
SET_CONF, GET_CONF, CONF_STATUS, SET_ALT, GET_ALT, ALT_STATUS = 6, 7, 8, 9, 10, 11
START_INT, STOP_INT, INT_STATUS = 15, 16, 17
CONTROL, INTERRUPT = 100, 103
CAP_CONNECT_VERSION, CAP_EP_MAXPKT, CAP_ID64, CAP_BULK32 = 1, 4, 5, 6
OK, STALL = 0, 4
T_CONTROL, T_INTERRUPT, T_INVALID = 0, 3, 255

AQUI = os.path.dirname(os.path.abspath(__file__))


def perfil(nombre):
    """-> dict con los descriptores del mando"""
    if nombre == 'x360':
        # Mando de Xbox 360 con cable (045E:028E): la configuración entera,
        # como la da el mando (4 interfaces; la del mando es la 0, FF/5D/01)
        cfg = bytes.fromhex(
            '09029900040100a0fa'
            '0904000002ff5d0100' '1121000101258114000000001301080000'
            '0705810320000407050103200008'
            '0904010004ff5d0300' '1b2100010101824001022016830000000000001603000000000000'
            '0705820320000207050203200004' '0705830320004007050303200010'
            '0904020001ff5d0200' '092100010122840700' '07058403200010'
            '0904030000fffd1304' '064100010103')
        assert len(cfg) == 0x99, len(cfg)
        dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x200, 0xFF, 0xFF, 0xFF, 8,
                          0x045E, 0x028E, 0x0114, 1, 2, 3, 1)
        return {'dev': dev, 'cfg': cfg, 'informe': b'', 'ep': 0x81,
                'ifs': [(0, 0xFF, 0x5D, 1), (1, 0xFF, 0x5D, 3), (2, 0xFF, 0x5D, 2), (3, 0xFF, 0xFD, 0x13)],
                'eps': [(0x81, 4, 0, 32), (0x01, 8, 0, 32), (0x82, 2, 1, 32), (0x02, 4, 1, 32),
                        (0x83, 64, 1, 32), (0x03, 16, 1, 32), (0x84, 16, 2, 32)]}
    if nombre == 'ptp':
        # (TABLETA-4) el touchpad de precisión de la base de la Acer One 10
        # (Synaptics 06CB:2968, interfaz 1, de ratón de arranque): el informe 2,
        # de ratón relativo; el 3, los dedos (X de 0 a 1051, Y de 0 a 571)
        # el de verdad (el ARRANQUE.TXT de la Acer: los 256 primeros octetos de sus
        # 379; aquí se cierran sus dos colecciones). Los dedos, en el informe 3:
        # 03 TT XXXX YYYY SSSS NN BB (TT: bit 0 confianza, bit 1 tocando, 2-4 el
        # número de dedo; S, el tiempo de escaneo; N, cuántos; B, el botón); el
        # modo de entrada (0D:52), en la característica 4; el 8, «Contact Count
        # Maximum» y «Pad Type»
        rd = bytes.fromhex(
            '05010902A10185020901A10005091901290215002501750195028102950681010501093009311581257F750895028106'
            'C0C0050D0905A10185030922A10215002501094709429502750181029501750325050951810275019503810305011500'
            '261B047510550E651109303500466C039501810246DB01263B0209318102050DC0550C66011047FFFF000027FFFF0000'
            '75109501095681020954257F95017508810205090901250175019501810295078103050D85080955095975049502250F'
            'B102850D09607501950115002501B1029507B10385070600FF09C5150026FF007508960001B102C0050D090EA1018504'
            '0922A10209521500250A75089501B102'
            'c0c0')
        cfg = struct.pack('<BBHBBBBB', 9, 2, 9 + 9 + 9 + 7, 1, 1, 0, 0x80, 250)
        cfg += struct.pack('<BBBBBBBBB', 9, 4, 1, 0, 1, 3, 1, 2, 0)
        cfg += struct.pack('<BBHBBBH', 9, 0x21, 0x111, 0, 1, 0x22, len(rd))
        cfg += struct.pack('<BBBBHB', 7, 5, 0x81, 3, 16, 8)
        dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x200, 0, 0, 0, 64, 0x06CB, 0x2968, 0x100, 0, 0, 0, 1)
        return {'dev': dev, 'cfg': cfg, 'informe': rd, 'ep': 0x81,
                'ifs': [(1, 3, 1, 2)], 'eps': [(0x81, 8, 1, 16)]}
    if nombre == 'pantalla':
        # (TOUCHPAD-TÁCTIL) una pantalla táctil USB de dos dedos (como las de
        # los 2 en 1; QEMU solo tiene la usb-tablet, de un puntero): un
        # digitalizador 0D:04 con el informe 1: 01 TT ID XXXX YYYY CC (TT, bit
        # 0 tocando; ID, el dedo; X e Y de 0 a 4095; CC, cuántos dedos)
        rd = bytes.fromhex(
            '050D0904A1018501'
            '0922A102' '0942150025017501950181029507810309511500250A7508950181020501'
            '150026FF0F751095010930810209318102' 'C0'
            '050D0954150025047508950181 02'.replace(' ', '') + 'C0')
        cfg = struct.pack('<BBHBBBBB', 9, 2, 9 + 9 + 9 + 7, 1, 1, 0, 0x80, 100)
        cfg += struct.pack('<BBBBBBBBB', 9, 4, 0, 0, 1, 3, 0, 0, 0)
        cfg += struct.pack('<BBHBBBH', 9, 0x21, 0x111, 0, 1, 0x22, len(rd))
        cfg += struct.pack('<BBBBHB', 7, 5, 0x81, 3, 16, 5)
        dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x200, 0, 0, 0, 64, 0x1209, 0x7A7A, 0x100, 0, 0, 0, 1)
        return {'dev': dev, 'cfg': cfg, 'informe': rd, 'ep': 0x81,
                'ifs': [(0, 3, 0, 0)], 'eps': [(0x81, 5, 0, 16)]}
    if nombre in ('acer', 'tecladopc'):
        if nombre == 'acer':
            # (TECLADO-NUMÉRICO) el de verdad (el ARRANQUE.TXT del Acer One
            # 10, aparato 06CB:2968, interfaz 0, 188 octetos): uno del
            # fabricante (5Ah), el teclado (el 1: modificadores, luces, seis
            # teclas), el consumo (2), la radio (3), el sistema (4) y otro (5)
            rd = bytes.fromhex(
                '0689FF0910A101855A0901150026FF0075089510B100C005010906A1018501 75'
                '019508050719E029E7150025018102950175088103950575010508190129 0591'
                '029501750391039506750815 0026FF000507190 02AFF008100C0050C0901A101'
                '850219002A3C021500263C02751095018100C00501090CA1018503150025 0109'
                'C6950175018106750781 03C005010980A10185041981298315002501950875 01'
                '8102C005880901A101850519002AFFFF150026FFFF750895028102C0'.replace(' ', ''))
            assert len(rd) == 188, len(rd)
            ids = (0x06CB, 0x2968)
        else:
            # un teclado de sobremesa: el descriptor de arranque de siempre
            rd = bytes.fromhex(
                '05010906A101050719E029E715002501750195088102950175088101'
                '95057501050819012905910295017503910195067508150025650507'
                '19002965 8100C0'.replace(' ', ''))
            ids = (0x046D, 0xC31C)
        cfg = struct.pack('<BBHBBBBB', 9, 2, 9 + 9 + 9 + 7, 1, 1, 0, 0xA0, 49)
        cfg += struct.pack('<BBBBBBBBB', 9, 4, 0, 0, 1, 3, 1, 1, 0)
        cfg += struct.pack('<BBHBBBH', 9, 0x21, 0x111, 0, 1, 0x22, len(rd))
        cfg += struct.pack('<BBBBHB', 7, 5, 0x81, 3, 16, 10)
        dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x200, 0, 0, 0, 64, ids[0], ids[1], 0x004, 0, 0, 0, 1)
        return {'dev': dev, 'cfg': cfg, 'informe': rd, 'ep': 0x81, 'teclado': nombre,
                'ifs': [(0, 3, 1, 1)], 'eps': [(0x81, 10, 0, 16)]}
    if nombre == 'vbox':
        # (TABLETA-USB) g_UsbHidTReportDesc de VirtualBox (src/VBox/Devices/
        # Input/UsbMouse.cpp): el informe, 8 octetos sin identificador: BB ZZ
        # WW 00 XXXX YYYY (botones, rueda, rueda horizontal, relleno, X e Y)
        rd = bytes.fromhex(
            '05010902A1010901A100'
            '050919012905150025019505750181029501750381 03'
            '050109381581257F750895018106'
            '050C0A38029501810675089501 8103'
            '0501093009311500 26FF7F350046FF7F75109502 8102'
            'C0C0'.replace(' ', ''))
        cfg = struct.pack('<BBHBBBBB', 9, 2, 9 + 9 + 9 + 7, 1, 1, 0, 0x80, 50)
        cfg += struct.pack('<BBBBBBBBB', 9, 4, 0, 0, 1, 3, 0, 0, 0)
        cfg += struct.pack('<BBHBBBH', 9, 0x21, 0x110, 0, 1, 0x22, len(rd))
        cfg += struct.pack('<BBBBHB', 7, 5, 0x81, 3, 8, 10)
        dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x110, 0, 0, 0, 8, 0x80EE, 0x0021, 0x100, 0, 0, 0, 1)
        return {'dev': dev, 'cfg': cfg, 'informe': rd, 'ep': 0x81, 'vbox': True,
                'ifs': [(0, 3, 0, 0)], 'eps': [(0x81, 8, 0, 8)]}
    if nombre in ('receptor', 'receptor0'):
        # (RATÓN-USB) el receptor de un ratón inalámbrico («2.4G Receiver», como
        # el Logitech Unifying), lo del HP Mini 5103 de la biblioteca: el ratón,
        # el informe 2 (16 botones, X e Y de 12 bits, rueda, AC Pan); el
        # consumo, el 3; el control del sistema, el 4; uno del fabricante, el 10h
        rd = bytes.fromhex(
            '05010902A10185020901A10005091901291015002501951075018102050116'
            '01F826FF07750C95020930093181061581257F750895010938810605 0C0A3802'
            '95018106C0C0050C0901A1018503751095021501 26FF0219012AFF028100C0'
            '05010980A10185047502950115012503098209810983816075068103C0'
            '0600FF0901A101851075089506150026FF000901810009019100C0'.replace(' ', ''))
        sub, pro = (1, 2) if nombre == 'receptor' else (0, 0)
        cfg = struct.pack('<BBHBBBBB', 9, 2, 9 + 9 + 9 + 7, 1, 1, 0, 0xA0, 49)
        cfg += struct.pack('<BBBBBBBBB', 9, 4, 0, 0, 1, 3, sub, pro, 0)
        cfg += struct.pack('<BBHBBBH', 9, 0x21, 0x111, 0, 1, 0x22, len(rd))
        cfg += struct.pack('<BBBBHB', 7, 5, 0x81, 3, 8, 10)
        dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x110, 0, 0, 0, 8, 0x046D, 0xC52B, 0x1211, 0, 0, 0, 1)
        return {'dev': dev, 'cfg': cfg, 'informe': rd, 'ep': 0x81, 'receptor': True,
                'ifs': [(0, 3, sub, pro)], 'eps': [(0x81, 10, 0, 8)]}
    datos = json.load(open(os.path.join(AQUI, '..', 'mandos', 'descriptores.json')))
    rd = bytes.fromhex(datos[nombre]['informe'])
    ids = {'ds4': (0x054C, 0x09CC), 'dsense': (0x054C, 0x0CE6), 'swpro': (0x057E, 0x2009),
           'luna': (0x1949, 0x0419), 'stadia': (0x18D1, 0x9400)}[nombre]
    # la interfaz HID y su endpoint, con los números del mando de verdad en
    # el DualShock 4 (interfaz 3, endpoint 84h, 64 bytes cada 5 ms)
    ifn, ep = (3, 0x84) if nombre == 'ds4' else (0, 0x81)
    cfg = struct.pack('<BBHBBBBB', 9, 2, 9 + 9 + 9 + 7, 1, 1, 0, 0x80, 250)
    cfg += struct.pack('<BBBBBBBBB', 9, 4, ifn, 0, 1, 3, 0, 0, 0)
    cfg += struct.pack('<BBHBBBH', 9, 0x21, 0x111, 0, 1, 0x22, len(rd))
    cfg += struct.pack('<BBBBHB', 7, 5, ep, 3, 64, 5)
    dev = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x200, 0, 0, 0, 64, ids[0], ids[1], 0x100, 0, 0, 0, 1)
    return {'dev': dev, 'cfg': cfg, 'informe': rd, 'ep': ep,
            'ifs': [(ifn, 3, 0, 0)], 'eps': [(ep, 5, ifn, 64)]}


class Mando:
    def __init__(self, path, p):
        self.p = p
        for _ in range(100):
            try:
                self.s = socket.socket(socket.AF_UNIX)
                self.s.connect(path)
                break
            except OSError:
                time.sleep(0.1)
        else:
            raise SystemExit('no se puede conectar con ' + path)
        self.buf = b''
        self.arranque = False           # (receptor) SET_PROTOCOL 0: el de arranque
        # (TECLADO-NUMÉRICO) las luces que tiene el teclado: el de la Acer
        # empieza con Bloq Num encendido (así lo deja su firmware)
        self.luces = 1 if p.get('teclado') == 'acer' else 0
        self.hello = False
        self.recibiendo = False
        self.pend = None
        self.nid = 1
        self.log = []
        # (el xHCI de QEMU exige los identificadores de 64 bits y las longitudes
        # de 32 en los paquetes bulk, aunque aquí no haya ninguno)
        caps = (1 << CAP_CONNECT_VERSION) | (1 << CAP_EP_MAXPKT) | (1 << CAP_ID64) | (1 << CAP_BULK32)
        self.send(HELLO, 0, b'usbmando (pruebas de Hispa-DOS)'.ljust(64, b'\0') + struct.pack('<I', caps))

    def send(self, tipo, ident, datos):
        # la cabecera lleva el identificador en 32 bits hasta que los dos
        # lados han dicho (en su saludo) que entienden los de 64
        fmt = '<IIQ' if self.hello else '<III'
        try:
            self.s.sendall(struct.pack(fmt, tipo, len(datos), ident) + datos)
        except OSError:
            pass                        # QEMU ya ha cerrado (se ve al atender)

    def info(self):
        ifs = self.p['ifs']
        d = struct.pack('<I', len(ifs))
        for k in range(4):
            d += bytes(x[k] for x in ifs).ljust(32, b'\0')
        self.send(IF_INFO, 0, d)
        tipo = [T_INVALID] * 32
        ival = [0] * 32
        ifn = [0] * 32
        mps = [0] * 32
        tipo[0] = tipo[16] = T_CONTROL
        for ep, iv, i, m in self.p['eps']:
            k = (ep & 15) + (16 if ep & 0x80 else 0)
            tipo[k], ival[k], ifn[k], mps[k] = T_INTERRUPT, iv, i, m
        self.send(EP_INFO, 0, bytes(tipo) + bytes(ival) + bytes(ifn) + struct.pack('<32H', *mps))

    def conectar(self):
        self.info()
        dev = self.p['dev']
        vid, pid, ver = struct.unpack_from('<HHH', dev, 8)
        # velocidad: 1 plena (lo normal en un mando); USBMANDO_VEL=2, alta (para
        # un EHCI sin controladoras compañeras, que solo admite esa)
        vel = int(os.environ.get('USBMANDO_VEL', '1'))
        self.send(DEV_CONNECT, 0, struct.pack('<BBBBHHH', vel, dev[4], dev[5], dev[6], vid, pid, ver))

    def control(self, ident, d):
        ep, req, rt, st, val, idx, ln = struct.unpack_from('<BBBBHHH', d)
        out = None
        if rt == 0x80 and req == 6:                 # GET_DESCRIPTOR
            t = val >> 8
            if t == 1:
                out = self.p['dev']
            elif t == 2:
                out = self.p['cfg']
        elif rt == 0x81 and req == 6:               # descriptores de la interfaz HID
            if val >> 8 == 0x22 and self.p['informe']:
                out = self.p['informe']
        elif rt in (0x80, 0x81, 0x82) and req == 0:   # GET_STATUS
            out = b'\0\0'
        elif rt == 0x21 and self.p.get('vbox'):
            out = None                          # (vbox) las de la clase HID: STALL, como la de verdad
        elif rt == 0x21 and req in (0x09, 0x0A, 0x0B):   # SET_REPORT, SET_IDLE, SET_PROTOCOL
            out = b''
            if self.p.get('teclado'):
                datos = d[10:10 + ln]
                if req == 0x0B:
                    self.arranque = val == 0
                elif req == 0x09:
                    # las luces: en el protocolo de arranque (o sin
                    # identificadores), un octeto y el informe 0; el de la
                    # Acer en el de informes, el informe 1: 01 y las luces.
                    # Lo que no viene así se acepta y no se le hace caso
                    con_id = self.p['teclado'] == 'acer' and not self.arranque
                    if os.environ.get('USBMANDO_SORDO'):
                        # (un teclado que no hace caso de la luz: se queda como estaba)
                        vale = 'sordo (no se le hace caso)'
                    elif con_id and val == 0x0201 and len(datos) == 2 and datos[0] == 1:
                        self.luces = datos[1]
                        vale = 'bien'
                    elif not con_id and val == 0x0200 and len(datos) == 1:
                        self.luces = datos[0]
                        vale = 'bien'
                    else:
                        vale = 'NO VALE (no se le hace caso)'
                    self.log.append('luces: wValue %04x, datos %s: %s; ahora %02x' % (val, datos.hex(), vale, self.luces))
            if req == 0x0B and self.p.get('receptor'):
                if self.p['ifs'][0][1:] == (3, 0, 0):
                    out = None                  # (receptor0) sin protocolo de arranque: STALL
                else:
                    self.arranque = val == 0
        elif rt == 0xA1 and req == 0x01 and val == 0x0308:   # (ptp) GET_REPORT de la característica 8
            out = bytes([8, 0x05])          # 5 dedos como mucho; clickpad
        self.log.append('control %02x %02x %04x %04x %d -> %s' % (rt, req, val, idx, ln,
                        'STALL' if out is None else len(out[:ln])))
        if out is None:
            self.send(CONTROL, ident, struct.pack('<BBBBHHH', ep, req, rt, STALL, val, idx, 0))
        else:
            out = out[:ln] if rt & 0x80 else b''
            self.send(CONTROL, ident, struct.pack('<BBBBHHH', ep, req, rt, OK, val, idx, len(out)) + out)

    def paquete(self, tipo, ident, d):
        if tipo == HELLO:
            self.hello = True
            self.conectar()
        elif tipo == CONTROL:
            self.control(ident, d)
        elif tipo == SET_CONF:
            self.info()
            self.send(CONF_STATUS, ident, struct.pack('<BB', OK, d[0]))
            self.log.append('set_configuration %d' % d[0])
        elif tipo == GET_CONF:
            self.send(CONF_STATUS, ident, struct.pack('<BB', OK, 1))
        elif tipo == SET_ALT:
            self.send(ALT_STATUS, ident, struct.pack('<BBB', OK, d[0], d[1]))
        elif tipo == GET_ALT:
            self.send(ALT_STATUS, ident, struct.pack('<BBB', OK, d[0], 0))
        elif tipo == START_INT:
            self.send(INT_STATUS, ident, struct.pack('<BB', OK, d[0]))
            self.log.append('start_interrupt_receiving %02x' % d[0])
            if d[0] == self.p['ep']:
                self.recibiendo = True
                if self.pend is not None:
                    self.informe(self.pend)
        elif tipo == STOP_INT:
            self.send(INT_STATUS, ident, struct.pack('<BB', OK, d[0]))
            if d[0] == self.p['ep']:
                self.recibiendo = False
        # lo demás (reset, cancelar, filtros) no pide respuesta

    def informe(self, datos):
        if not self.recibiendo:
            self.pend = datos           # aún no lo ha pedido nadie: el último, al empezar
            return
        self.pend = None
        self.nid += 1
        self.send(INTERRUPT, self.nid, struct.pack('<BBH', self.p['ep'], OK, len(datos)) + datos)

    def atender(self, segundos):
        """atiende a QEMU durante ese tiempo; False si ha cerrado"""
        fin = time.time() + segundos
        while True:
            falta = fin - time.time()
            if falta <= 0:
                return True
            r, _, _ = select.select([self.s], [], [], falta)
            if not r:
                continue
            try:
                d = self.s.recv(65536)
            except OSError:
                return False
            if not d:
                return False
            self.buf += d
            while True:
                fmt = '<IIQ' if self.hello else '<III'
                cab = struct.calcsize(fmt)
                if len(self.buf) < cab:
                    break
                tipo, ln, ident = struct.unpack_from(fmt, self.buf)
                if len(self.buf) < cab + ln:
                    break
                cuerpo = self.buf[cab:cab + ln]
                self.buf = self.buf[cab + ln:]
                self.paquete(tipo, ident, cuerpo)


def main():
    m = Mando(sys.argv[1], perfil(sys.argv[2]))
    a = sys.argv[3:]
    i = 0
    vivo = True
    visto = 0
    while i < len(a) and vivo:
        if a[i] == 'rep':
            m.informe(bytes.fromhex(a[i + 1]))
            vivo = m.atender(0.02)
            i += 2
        elif a[i] == 'raton':
            dx, dy, b = int(a[i + 1]), int(a[i + 2]), int(a[i + 3])
            if m.arranque:
                m.informe(bytes([b & 0xFF, dx & 0xFF, dy & 0xFF]))
            else:
                xy = (dx & 0xFFF) | ((dy & 0xFFF) << 12)
                m.informe(bytes([2, b & 0xFF, b >> 8]) + xy.to_bytes(3, 'little') + bytes([0, 0]))
            vivo = m.atender(0.02)
            i += 4
        elif a[i] == 'tableta':
            # (vbox) TABLETA X Y B: la flecha al punto X, Y (de 0 a 32767), botones B
            x, y, b = int(a[i + 1]), int(a[i + 2]), int(a[i + 3])
            m.informe(bytes([b & 0x1F, 0, 0, 0]) + struct.pack('<HH', x & 0x7FFF, y & 0x7FFF))
            vivo = m.atender(0.3)
            i += 4
        elif a[i] == 'dedos':
            # (pantalla) DEDOS X Y N T: N dedos (0: ninguno) en el punto X, Y
            # (de 0 a 4095), y espera T segundos
            x, y, n, t = int(a[i + 1]), int(a[i + 2]), int(a[i + 3]), float(a[i + 4])
            m.informe(bytes([1, 1 if n else 0, 0]) + struct.pack('<HH', x, y) + bytes([n]))
            vivo = m.atender(t)
            i += 5
        elif a[i] in ('teclas', 'uso'):
            # (TECLADO-NUMÉRICO) las teclas: su uso HID; en la Acer, con la
            # luz de Bloq Num encendida, las del numérico incrustado
            if a[i] == 'uso':
                usos = [int(a[i + 1], 16)]
            else:
                usos = []
                for c in a[i + 1]:
                    if c == ' ':
                        u = 0x2C
                    elif c == '+':
                        u = 0x28
                    elif c == '0':
                        u = 0x27
                    elif c.isdigit():
                        u = 0x1E + int(c) - 1
                    else:
                        u = 4 + ord(c) - ord('a')
                    usos.append(u)
            incr = {0x10: 0x62, 0x0D: 0x59, 0x0E: 0x5A, 0x0F: 0x5B, 0x18: 0x5C, 0x0C: 0x5D, 0x12: 0x5E,
                    0x24: 0x5F, 0x25: 0x60, 0x26: 0x61}
            for u in usos:
                if not vivo:
                    break
                if m.p['teclado'] == 'acer' and m.luces & 1:
                    u = incr.get(u, u)
                pre = b'' if (m.arranque or m.p['teclado'] != 'acer') else b'\x01'
                m.informe(pre + bytes([0, 0, u, 0, 0, 0, 0, 0]))
                vivo = m.atender(0.06)
                m.informe(pre + bytes(8))
                vivo = vivo and m.atender(0.06)
                m.log.append('tecla: uso %02x (luces %02x)' % (u, m.luces))
            i += 2
        elif a[i] == 'wait':
            vivo = m.atender(float(a[i + 1]))
            i += 2
        elif a[i] == 'espera':
            texto = a[i + 1].encode()
            fin = time.time() + 120
            while vivo and time.time() < fin:
                try:
                    d = open(os.environ['USBMANDO_VE'], 'rb').read()
                except OSError:
                    d = b''
                k = d.find(texto, visto)
                if k >= 0:
                    visto = k + len(texto)
                    break
                vivo = m.atender(0.05)
            i += 2
        elif a[i] == 'fin':
            m.send(DEV_DISCONNECT, 0, b'')
            vivo = m.atender(0.2)
            i += 1
        else:
            raise SystemExit('orden desconocida: ' + a[i])
    while vivo:
        vivo = m.atender(1)
    if os.environ.get('USBMANDO_LOG'):
        open(os.environ['USBMANDO_LOG'], 'w').write('\n'.join(m.log) + '\n')


if __name__ == '__main__':
    main()
