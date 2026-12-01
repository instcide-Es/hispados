#!/usr/bin/env python3
# Hispa-DOS - HSPCD.SYS con un lector de CD de MÚSICA simulado (QEMU no tiene
# CD de música): las órdenes de sonido de los controladores de CD (IOCTL,
# READ LONG, PLAY/STOP/RESUME AUDIO) y la interfaz de MSCDEX (INT 2Fh, 15xxh).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# HSPCD.SYS corre tal cual, en modo real, en la máquina mínima de KVM de
# tests/yukon_sim.py (su clase VM: el DOS y la BIOS los contesta Python). El
# lector es un ATAPI en el canal IDE primario (1F0h, maestro), modelado aquí
# por sus registros (PIO: IDENTIFY PACKET DEVICE y PACKET con sus fases de
# orden, datos y estado); las órdenes MMC las contesta
# lector_iscsi.orden_scsi con la imagen de haz_cd.py, como en la prueba de
# Hispa-Pentium. El núcleo de verdad no está: las letras las da la AX=3369h
# simulada (el CD es la R:).
#
# EL TIEMPO ES DE LA PRUEBA. El reloj de la BIOS (0:46Ch), por el que HSPCD
# guarda la tabla dos segundos y mide sus plazos, y el reloj del lector (por
# dónde va lo que toca) los lleva vm.pasa(segundos); no el reloj de verdad.
# La vCPU solo corre mientras dura cada llamada: con la IRQ 0 del PIT de KVM,
# tras un time.sleep(1) al huésped le llegaban uno o dos tics, no los que
# tocaban (cada tic sale tras el EOI del anterior y solo con la vCPU en
# marcha), según planificara el anfitrión: «han pasado dos segundos» era
# verdad unas pasadas sí y otras no, y la prueba fallaba a ratos. Aquí la
# IRQ 0 va enmascarada y cada pasada es igual que la anterior.
#
# Sirve para cazar los fallos del ensamblador (registros, pila, la forma de
# los bloques de MSCDEX); NO demuestra que un lector de verdad se porte como
# el modelo: eso, en el ASUS.
#
# Uso: hspcd_sim.py build/HSPCD.SYS TONOS.BIN [--sin-cdda]
import os
import struct
import sys
from fractions import Fraction

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.path.insert(0, os.path.dirname(AQUI))
import lector_iscsi as L  # noqa: E402
import yukon_sim as Y  # noqa: E402

FALLOS = 0
SEG = 0x1000                    # HSPCD
REQ = 0x5000 * 16 + 0x0800      # la petición
BUF = 0x6000                    # los datos (segmento)
LETRA = 17                      # R:


def comprueba(cond, texto):
    global FALLOS
    print('  %s  %s' % ('ok ' if cond else 'MAL', texto))
    if not cond:
        FALLOS += 1


class Atapi:
    """Un lector ATAPI en 1F0h (maestro)."""
    def __init__(self, disco, reg):
        self.d = disco
        self.reg = reg
        self.cfg = bytearray(256)       # (sin PCI: la BIOS PCI no encuentra nada)
        self.sel = 0xA0
        self.r = bytearray(8)
        self.estado = 0x50
        self.error = 0
        self.dentro = b''               # lo que el lector da (datos)
        self.fuera = bytearray()        # lo que recibe (paquete o datos)
        self.espera = None              # 'paquete' o ('datos', cdb, n)
        self.aviso = None               # «atención» pendiente (disco cambiado)
        self.sin_disco = False          # la bandeja, abierta
        self.limite = 0
        self.r[4], self.r[5] = 0x14, 0xEB

    def ident(self):
        w = bytearray(512)
        struct.pack_into('<H', w, 0, 0x85C0)       # ATAPI, CD-ROM, paquete de 12
        modelo = b'HISPA   CD MUSICA PRUEBA'.ljust(40)
        for i in range(0, 40, 2):
            w[54 + i] = modelo[i + 1]
            w[55 + i] = modelo[i]
        return bytes(w)

    def da(self, datos):
        """Fase de datos de entrada (o el final, si no hay)."""
        self.dentro = datos
        self.trozo()

    def trozo(self):
        if not self.dentro:
            self.estado = 0x50
            self.r[2] = 3
            return
        n = min(len(self.dentro), self.limite or 0xFFFE) & ~1 or len(self.dentro)
        self.cuenta = n
        self.r[4], self.r[5] = n & 0xFF, n >> 8
        self.r[2] = 2
        self.estado = 0x58

    def disco_cambiado(self):
        """Otro disco en la bandeja: el lector contesta «atención» (06/28)
        a la primera orden que no sea INQUIRY ni REQUEST SENSE."""
        self.sin_disco = False
        self.aviso = (6, 0x28, 0)

    def bandeja_abierta(self):
        """Sin disco: «no preparado» (02/3A) a todo, hasta que entre otro."""
        self.sin_disco = True

    def orden(self, cdb, salida=b''):
        try:
            if cdb[0] not in (0x03, 0x12):
                if self.sin_disco:
                    raise L.Orden((2, 0x3A, 0))
                if self.aviso:
                    aviso, self.aviso = self.aviso, None
                    raise L.Orden(aviso)
            r = L.orden_scsi(self.d, bytearray(cdb), salida, self.reg) or b''
        except L.Orden as e:
            self.d.sentido = e.args[0]
            self.reg('  -> CHECK CONDITION %X/%02X/%02X' % e.args[0])
            self.estado = 0x51
            self.error = e.args[0][0] << 4
            self.r[2] = 3
            self.dentro = b''
            return
        self.error = 0
        self.da(r)

    def io(self, port, n, v=None):
        p = port - 0x1F0
        if not 0 <= p < 8:
            return 0xFF if v is None else None
        if self.sel & 0x10:             # el esclavo: no hay
            if v is not None and p == 6:
                self.sel = v
            return 0xFF if v is None else None
        if v is None:
            if p == 0:
                if self.estado & 8 and self.dentro:
                    b = self.dentro[:n]
                    self.dentro = self.dentro[n:]
                    self.cuenta -= n
                    if self.cuenta <= 0:
                        self.trozo()
                    return int.from_bytes(b.ljust(n, b'\0'), 'little')
                return 0
            if p == 1:
                return self.error
            if p == 7:
                return self.estado
            if p == 6:
                return self.sel
            return self.r[p]
        if p == 0:
            if self.espera:
                self.fuera += int(v).to_bytes(n, 'little')
                if self.espera == 'paquete' and len(self.fuera) >= 12:
                    cdb = bytes(self.fuera[:12])
                    self.fuera = bytearray()
                    self.espera = None
                    op = cdb[0]
                    if op in (0x55, 0x15):
                        largo = (cdb[7] << 8 | cdb[8]) if op == 0x55 else cdb[4]
                        self.espera = ('datos', cdb, largo)
                        self.r[4], self.r[5] = largo & 0xFF, largo >> 8
                        self.r[2] = 0
                        self.estado = 0x58
                    else:
                        self.orden(cdb)
                elif isinstance(self.espera, tuple) and len(self.fuera) >= self.espera[2]:
                    _, cdb, largo = self.espera
                    datos = bytes(self.fuera[:largo])
                    self.fuera = bytearray()
                    self.espera = None
                    self.orden(cdb, datos)
            return None
        if p == 6:
            self.sel = v
            return None
        if p == 7:
            if v == 0xA1:
                self.error = 0
                self.limite = 512
                self.da(self.ident())
            elif v == 0xA0:
                self.limite = self.r[4] | self.r[5] << 8
                self.espera = 'paquete'
                self.fuera = bytearray()
                self.r[2] = 1
                self.estado = 0x58
            else:
                self.estado = 0x51
                self.error = 0x04
            return None
        self.r[p] = v & 0xFF
        return None


class VM(Y.VM):
    def __init__(self):
        super().__init__()
        # el reloj es de la prueba: la IRQ 0 enmascarada (mov al, F9h; out
        # 21h, al; out EFh, al) y 0:46Ch lo mueve pasa()
        self.wmem(0x50500, bytes.fromhex('b0f9 e621 e6ef'))
        self.set_state(0x5000, 0x0500, 0x5000, 0xFF00)
        self.go({0xEF})
        self.ms = 0                 # el tiempo de la prueba, en milésimas (entero: sin redondeos)
        self.tic0 = struct.unpack('<I', self.rmem(0x46C, 4))[0]

    def tics(self):
        return struct.unpack('<I', self.rmem(0x46C, 4))[0]

    def pasa(self, segundos):
        """Pasan «segundos»: el reloj de la BIOS (18,2 tics por segundo) y
        el del lector."""
        self.ms += round(segundos * 1000)
        self.wmem(0x46C, struct.pack('<I', (self.tic0 + self.ms * 1193182 // 65536000) & 0xFFFFFFFF))

    def servicio(self, n, r, s):
        if n == 0x21:
            pila = self.seg(s, 'ss') * 16 + (r[Y.ROFF['sp']] & 0xFFFF)
            ax = struct.unpack('<H', self.rmem(pila, 2))[0]
            if ax == 0x3369:
                dl = r[Y.ROFF['dx']] & 0xFF
                self.wmem(pila, struct.pack('<H', 3 if dl == LETRA else (1 if dl < 2 else 0)))
                r[Y.ROFF['bx']] = (r[Y.ROFF['bx']] & ~0xFFFF) | 0x4448   # 'HD'
                return None
        return super().servicio(n, r, s)

    def _go(self, marcas):
        run = self.run
        while True:
            Y.fcntl.ioctl(self.vcpu, Y.KVM_RUN, 0)
            reason = struct.unpack_from('<I', run, 8)[0]
            if reason == Y.EXIT_IO:
                d, size, port, count, off = struct.unpack_from('<BBHIQ', run, 32)
                if 0x170 <= port <= 0x177 or 0x1F0 <= port <= 0x1F7 or port in (0x376, 0x3F6):
                    for k in range(count):
                        o = off + k * size
                        if d == 1:
                            self.chip.io(port, size, int.from_bytes(run[o:o + size], 'little'))
                        else:
                            v = self.chip.io(port, size)
                            run[o:o + size] = (v & ((1 << (8 * size)) - 1)).to_bytes(size, 'little')
                    continue
                if d == 0:
                    for k in range(count):
                        run[off + k * size:off + (k + 1) * size] = b'\xff' * size
                    continue
                if port in marcas:
                    return port
                r = self.regs()
                s = self.sregs()
                if port == 0xE6 and self.seg(s, 'cs') == Y.STUB:
                    fin = self.servicio(r[0] & 0xFF, r, s)
                    self.set_regs(r)
                    Y.fcntl.ioctl(self.vcpu, Y.KVM_SET_SREGS, bytes(s))
                    if fin:
                        return fin
                continue
            if reason == Y.EXIT_MMIO:
                addr, data, ln, wr = struct.unpack_from('<Q8sIB', run, 32)
                if not wr:
                    run[40:40 + ln] = b'\xff' * ln
                continue
            if reason == Y.EXIT_HLT:
                continue
            r = self.regs()
            raise Y.Fallo('KVM sale con %d en %04X:%04X' % (reason, self.seg(self.sregs(), 'cs'), r[Y.ROFF['ip']] & 0xFFFF))

    # ---- llamar a HSPCD ----
    def carga(self, sys_):
        self.wmem(SEG * 16, sys_)
        self.estr, self.inte = struct.unpack('<HH', sys_[6:10])
        # 5000:0400: call far estrategia; call far interrupción; out E4h
        self.wmem(0x50400, bytes([0x9A]) + struct.pack('<HH', self.estr, SEG) +
                  bytes([0x9A]) + struct.pack('<HH', self.inte, SEG) + bytes([0xE6, 0xE4]))
        # 5000:0300: INT 2Fh; out E4h (ya está)

    def peticion(self, cmd, cuerpo, unidad=0, largo=0x1A):
        p = bytearray(max(largo, 0x20))
        p[0] = largo
        p[1] = unidad
        p[2] = cmd
        for o, b in cuerpo.items():
            p[o:o + len(b)] = b
        self.wmem(REQ, p)
        self.set_state(0x5000, 0x0400, 0x5000, 0xFF00, es=0x5000, bx=0x0800, ax=0, cx=0, dx=0, si=0, di=0, bp=0)
        self.go({0xE4})
        return self.rmem(REQ, largo + 0x10)

    def int2f(self, ax, **kw):
        z = dict(ax=ax, bx=0, cx=0, dx=0, si=0, di=0, bp=0)
        es = kw.pop('es', 0x5000)
        z.update(kw)
        self.set_state(0x5000, 0x0300, 0x5000, 0xFF00, es=es, **z)
        self.go({0xE4})
        r = self.regs()
        return {k: r[Y.ROFF[k]] & 0xFFFF for k in Y.REGS}, r[Y.ROFF['fl']] & 1

    # una petición por INT 2Fh AX=1510h, como un programa de la época
    def mscdex(self, cmd, cuerpo, largo=0x1A):
        p = bytearray(max(largo, 0x20))
        p[0] = largo
        p[2] = cmd
        for o, b in cuerpo.items():
            p[o:o + len(b)] = b
        self.wmem(REQ, p)
        self.int2f(0x1510, cx=LETRA, bx=0x0800)
        return self.rmem(REQ, largo + 0x10)


def lejos(seg, off):
    return struct.pack('<HH', off, seg)


def rb(lba):
    lba += 150
    return struct.pack('<BBBB', lba % 75, (lba // 75) % 60, lba // 4500, 0)


def ioctl_in(vm, bloque):
    vm.wmem(BUF * 16, bloque)
    r = vm.mscdex(3, {0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', len(bloque))})
    return struct.unpack('<H', r[3:5])[0], vm.rmem(BUF * 16, len(bloque))


def ioctl_out(vm, bloque):
    vm.wmem(BUF * 16, bloque)
    r = vm.mscdex(12, {0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', len(bloque))})
    return struct.unpack('<H', r[3:5])[0]


def main():
    sys_ = open(sys.argv[1], 'rb').read()
    sin_cdda = '--sin-cdda' in sys.argv
    disco = L.Disco(sys.argv[2], sin_cdda)
    img = disco.datos
    registro = []

    def reg(t):
        registro.append(t)
    vm = VM()
    disco.reloj = lambda: Fraction(vm.ms, 1000)
    vm.chip = Atapi(disco, reg)
    vm.carga(sys_)
    print('HSPCD con un CD de música simulado%s:' % (' (un lector sin la clase CD-DA)' if sin_cdda else ''))
    # ---- arrancar (DEVICE=) ----
    vm.wmem(0x50900, b'HSPCD.SYS\r\n')
    vm.salida = bytearray()
    r = vm.peticion(0, {0x12: lejos(0x5000, 0x0900), 0x16: bytes([LETRA])})
    txt = vm.salida.decode('cp437')
    comprueba(r[0x0D] == 1 and 'HISPA   CD MUSICA PRUEBA' in txt and 'R:' in txt,
              'se carga: un lector, «HISPA CD MUSICA PRUEBA», la R: (%r)' % txt.replace('\r\n', ' | ')[-140:])
    # ---- MSCDEX ----
    g, _ = vm.int2f(0x1500)
    comprueba(g['bx'] == 1 and g['cx'] == LETRA, 'INT 2Fh 1500h: un CD, el primero la R: (BX=%d CX=%d)' % (g['bx'], g['cx']))
    g, _ = vm.int2f(0x150B, cx=LETRA)
    g2, _ = vm.int2f(0x150B, cx=2)
    comprueba(g['ax'] != 0 and g['bx'] == 0xADAD and g2['ax'] == 0, '150Bh: la R: es un CD y la C: no (BX=ADADh)')
    g, _ = vm.int2f(0x150C)
    comprueba(g['bx'] == 0x0217, '150Ch: la versión 2.23')
    vm.wmem(BUF * 16, b'\xff' * 8)
    vm.int2f(0x150D, es=BUF, bx=0)
    comprueba(vm.rmem(BUF * 16, 2) == bytes([LETRA, 0xFF]), '150Dh: la lista de letras (R:)')
    vm.int2f(0x1501, es=BUF, bx=0)
    u = vm.rmem(BUF * 16, 5)
    comprueba(u[0] == 0 and struct.unpack('<HH', u[1:5]) == (0, SEG), '1501h: la subunidad 0 y la cabecera de HSPCD')
    # ---- la tabla ----
    fin = disco.sectores
    p2 = disco.pistas[1][1]
    p3 = disco.pistas[2][1]
    est, b = ioctl_in(vm, bytes([10]) + bytes(6))
    comprueba(est == 0x0100 and b[1:3] == b'\x01\x03' and b[3:7] == rb(fin),
              'IOCTL 10 (el disco): pistas 1 a 3, el final en %s (estado %04X, %s)' % (rb(fin).hex(), est, b.hex()))
    bien = True
    for n, lba in disco.pistas:
        est, b = ioctl_in(vm, bytes([11, n]) + bytes(5))
        bien &= est == 0x0100 and b[2:6] == rb(lba) and b[6] & 0x40 == 0
    comprueba(bien, 'IOCTL 11 (cada pista): su principio en Red Book y de sonido (el bit 6 del control a 0)')
    # la tabla se guarda dos segundos (36 tics del reloj de la BIOS): dentro
    # del plazo sale de la memoria, sin preguntar al lector; pasado, se relee
    disco.pistas_datos = {3}
    n = len(registro)
    vm.pasa(1.5)
    est, b = ioctl_in(vm, bytes([11, 3]) + bytes(5))
    comprueba(est == 0x0100 and b[6] & 0x40 == 0 and len(registro) == n,
              'la tabla guardada vale dos segundos: al segundo y medio, la de antes y sin una orden al lector (%02X, %d órdenes)' % (b[6], len(registro) - n))
    vm.pasa(0.6)
    est, b = ioctl_in(vm, bytes([11, 3]) + bytes(5))
    comprueba(b[6] & 0x40 != 0 and sum(t.startswith('READ TOC') for t in registro[n:]) == 1,
              'IOCTL 11 de una pista de datos (control 4), pasados los dos segundos: se relee y el bit 6 (datos) puesto (%02X)' % b[6])
    # otro disco (todo de sonido): el lector avisa («atención», 06/28) a la
    # primera orden y HSPCD tira la tabla guardada, sin esperar al reloj
    disco.pistas_datos = set()
    vm.chip.disco_cambiado()
    n = len(registro)
    est, b = ioctl_in(vm, bytes([12]) + bytes(10))
    est2, b2 = ioctl_in(vm, bytes([11, 3]) + bytes(5))
    comprueba(est == 0x0100 and est2 == 0x0100 and b2[6] & 0x40 == 0 and any('6/28/00' in t for t in registro[n:]) and
              sum(t.startswith('READ TOC') for t in registro[n:]) == 1,
              'disco cambiado (el lector avisa, 06/28): la orden se repite y la tabla es la del disco nuevo sin esperar los dos segundos (%04X, %02X)' % (est, b2[6]))
    # la bandeja abierta («no preparado», 02/3A, a todo): la tabla guardada
    # (de hace nada) no se da por buena: no hay disco. Y al entrar otro (con
    # la pista 2 de datos), la suya, sin esperar
    vm.chip.bandeja_abierta()
    n = len(registro)
    est, b = ioctl_in(vm, bytes([12]) + bytes(10))
    est2, b2 = ioctl_in(vm, bytes([11, 3]) + bytes(5))
    comprueba(est == 0x8102 and est2 == 0x8102 and any('2/3A/00' in t for t in registro[n:]),
              'la bandeja abierta (02/3A): «no preparado», y la tabla guardada ya no se da (%04X, %04X)' % (est, est2))
    disco.pistas_datos = {2}
    vm.chip.disco_cambiado()
    n = len(registro)
    est, b = ioctl_in(vm, bytes([11, 2]) + bytes(5))
    comprueba(est == 0x0100 and b[6] & 0x40 != 0 and sum(t.startswith('READ TOC') for t in registro[n:]) == 1,
              'y al entrar otro disco, su tabla (la pista 2, de datos) (%04X, %02X)' % (est, b[6]))
    disco.pistas_datos = set()
    vm.pasa(2.1)
    est, b = ioctl_in(vm, bytes([11, 9]) + bytes(5))
    comprueba(est & 0x8000 != 0, 'IOCTL 11 de una pista que no está: error (%04X)' % est)
    est, b = ioctl_in(vm, bytes([6]) + bytes(4))
    comprueba(est == 0x0100 and struct.unpack('<I', b[1:5])[0] == 0x316, 'IOCTL 6 (el estado): toca sonido, crudo, Red Book, canales (%s)' % b[1:5].hex())
    est, b = ioctl_in(vm, bytes([7, 1, 0, 0]))
    comprueba(struct.unpack('<H', b[2:4])[0] == 2352, 'IOCTL 7: el sector crudo mide 2352')
    est, b = ioctl_in(vm, bytes([8]) + bytes(4))
    comprueba(struct.unpack('<I', b[1:5])[0] == fin, 'IOCTL 8: el disco mide %d sectores' % fin)
    est, b = ioctl_in(vm, bytes([5]) + bytes(42))
    comprueba(b[1] == 40 and b[2:26] == b'HISPA   CD MUSICA PRUEBA', 'IOCTL 5: el modelo del lector (%r)' % b[2:42].rstrip())
    # ---- la extracción digital (READ LONG en crudo) ----
    bien = True
    for lba, n in ((0, 27), (27, 30), (p2, 5), (fin - 5, 5)):
        vm.wmem(BUF * 16, bytes(n * 2352))
        r = vm.mscdex(128, {0x0D: b'\0', 0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', n), 0x14: struct.pack('<I', lba), 0x18: b'\x01'}, largo=0x1B)
        est = struct.unpack('<H', r[3:5])[0]
        got = vm.rmem(BUF * 16, n * 2352)
        if est != 0x0100 or got != img[lba * 2352:(lba + n) * 2352]:
            bien = False
            print('     READ LONG %d+%d: estado %04X, %s' % (lba, n, est, 'iguales' if got == img[lba * 2352:(lba + n) * 2352] else 'distintos'))
    comprueba(bien, 'READ LONG en crudo (HSG): 27, 30 (en dos órdenes), 5 y los 5 últimos sectores, octeto a octeto como la imagen')
    vm.wmem(BUF * 16, bytes(3 * 2352))
    r = vm.mscdex(128, {0x0D: b'\x01', 0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', 3), 0x14: rb(p2), 0x18: b'\x01'}, largo=0x1B)
    comprueba(vm.rmem(BUF * 16, 3 * 2352) == img[p2 * 2352:(p2 + 3) * 2352], 'READ LONG con la dirección en Red Book (la pista 2)')
    lr = [t for t in registro if t.startswith('READ CD')]
    if sin_cdda:
        comprueba(any('5/24/00' in t for t in registro) and 'clase=0 campos=F8' in lr[-1], 'sin la clase CD-DA: lo pide otra vez en crudo (%s)' % lr[-1])
    else:
        comprueba(all('clase=1 campos=10' in t for t in lr), 'READ CD con la clase CD-DA y lo de dentro (%s)' % lr[0])
    r = vm.mscdex(128, {0x0D: b'\0', 0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', 1), 0x14: struct.pack('<I', 16), 0x18: b'\x00'}, largo=0x1B)
    est = struct.unpack('<H', r[3:5])[0]
    comprueba(est & 0x8000 != 0, 'READ LONG cocido de un sector de sonido: error, como un lector de verdad (%04X)' % est)
    g, cf = vm.int2f(0x1508, cx=LETRA, es=BUF, bx=0, si=0, di=16, dx=1)
    comprueba(cf == 1 and g['ax'] == 21, '1508h (leer de 2048) en un CD de música: «no preparado» (CF=%d AX=%d)' % (cf, g['ax']))
    # ---- tocar por la salida analógica ----
    del registro[:]
    r = vm.mscdex(132, {0x0D: b'\x01', 0x0E: rb(p2), 0x12: struct.pack('<I', p3 - p2)}, largo=0x16)
    est = struct.unpack('<H', r[3:5])[0]
    comprueba(est == 0x0300 and 'PLAY AUDIO desde=%d hasta=%d' % (p2, p3) in registro,
              'PLAY AUDIO (la pista 2 entera, en Red Book): PLAY AUDIO MSF y el bit de ocupado (%04X; %s)' % (est, registro[:1]))
    vm.pasa(1.2)
    est, b = ioctl_in(vm, bytes([12]) + bytes(10))
    comprueba(est == 0x0300 and b[2] == 0x02 and b[3] == 0x01 and b[1] == 0x01 and b[4:7] == bytes([0, 1, 15]) and b[8:11] == rb(p2 + 90)[2::-1],
              'IOCTL 12 (el canal Q): la pista 2 (BCD), índice 1, sonido, a 1,2 s (00:01:15) de la pista y lo suyo del disco (%s)' % b.hex())
    r = vm.mscdex(133, {}, largo=0x0D)
    est = struct.unpack('<H', r[3:5])[0]
    est2, b = ioctl_in(vm, bytes([15]) + bytes(10))
    comprueba(est == 0x0100 and est2 == 0x0100 and b[1] == 1 and b[7:11] == rb(p3) and 'PAUSE/RESUME reanudar=0' in registro,
              'STOP AUDIO: pausa (sin ocupado; IOCTL 15: en pausa, hasta el final de la pista 2) (%04X %s)' % (est, b.hex()))
    r = vm.mscdex(136, {}, largo=0x0D)
    est = struct.unpack('<H', r[3:5])[0]
    comprueba(est == 0x0300 and 'PAUSE/RESUME reanudar=1' in registro, 'RESUME AUDIO: sigue (ocupado) (%04X)' % est)
    vm.mscdex(133, {}, largo=0x0D)
    r = vm.mscdex(133, {}, largo=0x0D)
    est = struct.unpack('<H', r[3:5])[0]
    est2, b = ioctl_in(vm, bytes([15]) + bytes(10))
    comprueba(est == 0x0100 and b[1] == 0 and 'STOP PLAY/SCAN' in registro, 'STOP AUDIO dos veces: parado del todo (%04X)' % est)
    # ---- el volumen ----
    est = ioctl_out(vm, bytes([3, 0, 200, 1, 100, 2, 0, 3, 0]))
    est2, b = ioctl_in(vm, bytes([4]) + bytes(8))
    comprueba(est == 0x0100 and 'VOLUMEN 200 100' in registro and b[1:5] == bytes([0, 200, 1, 100]),
              'IOCTL de salida 3 (el volumen): MODE SELECT de la página 0Eh, y la 4 lo lee (%s)' % b.hex())
    est = ioctl_out(vm, bytes([0]))
    comprueba(est == 0x0100 and 'START STOP UNIT' in registro, 'IOCTL de salida 0: expulsar (START STOP UNIT)')
    print('%s' % ('BIEN' if not FALLOS else 'MAL: %d' % FALLOS))
    sys.exit(1 if FALLOS else 0)


if __name__ == '__main__':
    main()
