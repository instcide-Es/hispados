#!/usr/bin/env python3
# Hispa-DOS - PCMCIA sin el equipo: un controlador «PCIC» (Intel 82365SL o
# Cirrus Logic CL-PD6710/672x) y tarjetas PC Card simuladas (una CompactFlash
# con su adaptador, PC Card ATA; un módem), para probar HSPPCM.SYS,
# PCMBOOT.SYS (con el sector de arranque del disquete) y PCMCIA.COM.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# QEMU no tiene PCMCIA. Los programas corren tal cual, en modo real, en la
# máquina mínima de KVM de tests/yukon_sim.py (su clase VM: el DOS y la
# BIOS los contesta Python), con la memoria superior (C0000h-EFFFFh) sin
# memoria: lo que se lee o escribe ahí sale aquí y lo contestan las ventanas
# de memoria del PCIC (la memoria de atributos de la tarjeta: su CIS y sus
# registros de configuración). Los puertos 3E0h-3E3h son el PCIC y los de
# sus ventanas de E/S, la tarjeta (el disco ATA, por E/S programada).
#
# El modelo vigila lo que hace el controlador: tocar la memoria de
# atributos sin corriente o en reinicio, accesos de 16 bits por una ventana
# de 8, órdenes ATA con el disco ocupado, la tarjeta a 3,3 V si no los
# admite...
#
# EL TIEMPO ES DE LA PRUEBA: INT 15h AH=86h (las esperas) y cada acceso a
# un puerto lo hacen pasar (y el reloj de la BIOS, 0:46Ch, con él); la IRQ 0
# va enmascarada.
#
# Sirve para cazar los fallos del ensamblador y del orden de las cosas; NO
# demuestra que el PCIC del Armada (ni la tarjeta) se porte como el modelo:
# eso, en el Armada (el informe PCMCIA.TXT).
#
# Uso: pcic_sim.py HSPPCM.SYS PCMBOOT.SYS PCMCIA.COM bootpcm.bin boot.bin
import os
import struct
import subprocess
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(AQUI))
import yukon_sim as Y  # noqa: E402

FALLOS = 0
SEG = 0x1000                    # HSPPCM
REQ = 0x5000 * 16 + 0x0800      # la petición
BUF = 0x6000                    # los datos (segmento)
LETRA = 23                      # X:


def comprueba(cond, texto):
    global FALLOS
    print('  %s  %s' % ('ok ' if cond else 'MAL', texto))
    if not cond:
        FALLOS += 1


# -----------------------------------------------------------------------------
#  Las tarjetas
# -----------------------------------------------------------------------------
def tupla(cod, datos):
    return bytes([cod, len(datos)]) + bytes(datos)


def cis_cf(marca=b'SMART Modular', modelo=b'CF 1GB PRUEBA'):
    """El CIS de una CompactFlash como las de verdad (PC Card ATA)."""
    c = b''
    c += tupla(0x01, [0x03, 0xD9, 0x01, 0xFF])                   # DEVICE
    c += tupla(0x1C, [0x03, 0xD9, 0x01, 0xFF])                   # DEVICE_OC
    c += tupla(0x18, [0xDF, 0x01])                               # JEDEC_C
    c += tupla(0x20, [0x45, 0x00, 0x01, 0x04])                   # MANFID
    c += tupla(0x15, [0x04, 0x01] + list(marca) + [0] + list(modelo) + [0, 0, 0xFF])  # VERS_1
    c += tupla(0x21, [0x04, 0x01])                               # FUNCID: disco
    c += tupla(0x22, [0x01, 0x01])                               # FUNCE: ATA
    c += tupla(0x22, [0x02, 0x0C, 0x0F])                         # FUNCE: lo de ATA
    c += tupla(0x1A, [0x01, 0x03, 0x00, 0x02, 0x0F])             # CONFIG: COR en 200h
    # entrada 0 (por omisión, memoria): energía, 2 KB de memoria, misc
    c += tupla(0x1B, [0xC0, 0xC0, 0xA1, 0x27, 0x55, 0x4D, 0x5D, 0x75, 0x08, 0x00, 0x21])
    # entrada 1: E/S de 16 puertos en cualquier sitio (4 líneas), IRQ, misc
    c += tupla(0x1B, [0xC1, 0x41, 0x99, 0x27, 0x55, 0x4D, 0x5D, 0x75, 0x64, 0xF0, 0xFF, 0xFF, 0x21])
    # entrada 2: la primaria de IDE (1F0h-1F7h y 3F6h-3F7h)
    c += tupla(0x1B, [0xC2, 0x41, 0x99, 0x27, 0x55, 0x4D, 0x5D, 0x75, 0xEA, 0x61, 0xF0, 0x01, 0x07,
                      0xF6, 0x03, 0x01, 0xEE, 0x21])
    # entrada 3: la secundaria (170h)
    c += tupla(0x1B, [0xC3, 0x41, 0x99, 0x27, 0x55, 0x4D, 0x5D, 0x75, 0xEA, 0x61, 0x70, 0x01, 0x07,
                      0x76, 0x03, 0x01, 0xEE, 0x21])
    c += bytes([0x14, 0x00])                                      # NO_LINK
    c += bytes([0xFF])
    return c


def cis_modem():
    c = b''
    c += tupla(0x01, [0x00, 0xFF])
    c += tupla(0x15, [0x04, 0x01] + list(b'HISPA') + [0] + list(b'MODEM 56K') + [0, 0xFF])
    c += tupla(0x21, [0x02, 0x00])                               # FUNCID: serie
    c += tupla(0x1A, [0x01, 0x03, 0x00, 0x01, 0x03])
    c += tupla(0x1B, [0xE0, 0x01, 0x19, 0x01, 0x55, 0x08])
    c += bytes([0xFF])
    return c


class Tarjeta:
    def __init__(self, vm, imagen=None, cis=None, modelo='SMART CF 1GB PRUEBA', listo_ms=30,
                 voltios=(50, 33), serie='HISPA0001'):
        self.vm = vm
        self.img = imagen
        self.sect = len(imagen) // 512 if imagen is not None else 0
        self.cis = cis if cis is not None else cis_cf()
        self.modelo = modelo
        self.serie = serie
        self.listo_ms = listo_ms
        self.voltios = voltios
        self.ordenes = []
        self.reinicia()

    def reinicia(self):
        self.cor = 0
        self.r = bytearray(16)
        self.estado = 0x50
        self.error = 0
        self.ocupado = 0            # lecturas del estado con BSY
        self.dentro = b''           # lo que da el disco
        self.fuera = None           # (lba, cuántos, recibido) al escribir
        self.devctl = 0

    def io_modo(self):
        return (self.cor & 0x3F) != 0

    # ---- memoria de atributos ----
    def atrib(self, a, v=None):
        if a & 1:
            return 0xFF
        if 0x200 <= a < 0x208:
            i = (a - 0x200) // 2
            if v is None:
                return self.cor if i == 0 else 0
            if i == 0:
                self.cor = v
                self.vm.marca('COR=%02X' % v)
            return None
        if v is not None:
            self.vm.aviso('escritura en la memoria de atributos fuera del COR (%Xh)' % a)
            return None
        i = a // 2
        return self.cis[i] if i < len(self.cis) else 0xFF

    # ---- el disco (E/S, «contigua»: los 16 puertos) ----
    def ident(self):
        w = bytearray(512)
        struct.pack_into('<H', w, 0, 0x848A)
        h, s = 16, 63
        c = min(self.sect // (h * s), 16383)
        struct.pack_into('<HHHHHH', w, 2, c, 0, h, 0, 0, s)
        for campo, txt, n in ((20, self.serie, 20), (46, 'HDX 1.0', 8), (54, self.modelo, 40)):
            t = txt.encode().ljust(n)
            for i in range(0, n, 2):
                w[campo + i] = t[i + 1]
                w[campo + i + 1] = t[i]
        struct.pack_into('<H', w, 98, 0x0200)          # LBA
        struct.pack_into('<I', w, 120, self.sect)
        return bytes(w)

    def lba(self):
        if not self.r[6] & 0x40:
            self.vm.aviso('orden ATA sin el bit LBA')
        return self.r[3] | self.r[4] << 8 | self.r[5] << 16 | (self.r[6] & 0x0F) << 24

    def orden(self, cmd):
        if self.ocupado or self.estado & 0x80:
            self.vm.aviso('orden ATA %02Xh con el disco ocupado' % cmd)
        n = self.r[2] or 256
        self.ordenes.append(cmd)
        self.error = 0
        self.estado = 0x50
        self.ocupado = 2
        if self.r[6] & 0x10:            # esclavo: no hay
            self.estado = 0x00
            return
        if cmd == 0xEC:
            self.dentro = self.ident()
        elif cmd == 0x20:
            lba = self.lba()
            if lba + n > self.sect:
                self.estado, self.error = 0x51, 0x10
                return
            self.dentro = bytes(self.img[lba * 512:(lba + n) * 512])
        elif cmd == 0x30:
            lba = self.lba()
            if lba + n > self.sect:
                self.estado, self.error = 0x51, 0x10
                return
            self.fuera = [lba, n, bytearray()]
        elif cmd in (0xE7, 0xE0, 0xE1, 0xEF):
            pass
        else:
            self.estado, self.error = 0x51, 0x04
            return
        if self.dentro or self.fuera:
            self.estado = 0x58

    def io(self, off, n, v=None):
        if not self.io_modo():
            self.vm.aviso('E/S a la tarjeta sin configurar (COR=0)')
            return 0xFF
        if off in (0, 8):
            if n == 1:
                self.vm.aviso('acceso de 8 bits al dato del disco')
            if v is None:
                if not self.dentro:
                    self.vm.aviso('lectura del dato sin DRQ')
                    return 0xFFFF
                b, self.dentro = self.dentro[:2], self.dentro[2:]
                if len(self.dentro) % 512 == 0:
                    self.ocupado = 1 if self.dentro else 0
                    self.estado = 0x58 if self.dentro else 0x50
                return int.from_bytes(b, 'little')
            if not self.fuera:
                self.vm.aviso('escritura del dato sin DRQ')
                return None
            f = self.fuera
            f[2] += (v & 0xFFFF).to_bytes(2, 'little')
            if len(f[2]) % 512 == 0:
                k = len(f[2]) // 512 - 1
                lba = f[0] + k
                self.img[lba * 512:(lba + 1) * 512] = f[2][k * 512:]
                self.ocupado = 2
                if k + 1 == f[1]:
                    self.fuera = None
                    self.estado = 0x50
                else:
                    self.estado = 0x58
            return None
        if off in (7, 0x0E):
            if v is None:
                if off == 7 and self.ocupado:
                    self.ocupado -= 1
                    return 0xD0 | (self.estado & 0x08)
                if self.ocupado:
                    return 0x80
                return self.estado
            if off == 7:
                self.orden(v)
            else:
                self.devctl = v
            return None
        if off in (1, 0x0D):
            if v is None:
                return self.error
            self.r[1] = v
            return None
        if 2 <= off <= 6:
            if v is None:
                return self.r[off]
            self.r[off] = v
            return None
        return 0xFF if v is None else None


# -----------------------------------------------------------------------------
#  El controlador (82365SL / Cirrus Logic)
# -----------------------------------------------------------------------------
class PCIC:
    def __init__(self, vm, tipo='pd6722', ranuras=2, espejo=False, base=0x3E0):
        self.vm = vm
        self.tipo = tipo
        self.n = ranuras
        self.espejo = espejo
        self.base = base
        self.idx = 0
        self.r = [bytearray(64) for _ in range(4)]
        ident = 0x82 if tipo == '82365a' else 0x83
        for s in range(4):
            self.r[s][0] = ident
        self.cirrus = tipo.startswith('pd')
        self.info = (0x20 if tipo == 'pd6722' else 0) | (2 << 2)     # dos ranuras, revisión 2
        self.vuelta = 0
        self.csc = [0] * 4
        self.tarjetas = [None] * 4
        self.suelta = [None] * 4     # cuándo se soltó el reinicio
        self.voltios = [0] * 4

    def sock(self, i):
        s = i >> 6
        if self.espejo and s == 1:
            s = 0
        return s

    def io(self, port, n, v=None):
        if port == self.base:
            if v is None:
                return self.idx
            self.idx = v & 0xFF
            return None
        if port == self.base + 1:
            s = self.sock(self.idx)
            reg = self.idx & 0x3F
            if s >= self.n:
                return 0xFF if v is None else None
            if v is None:
                return self.rd(s, reg)
            self.wr(s, reg, v & 0xFF)
            return None
        return 0xFF if v is None else None

    def lista(self, s):
        t = self.tarjetas[s]
        p = self.r[s][2]
        if t is None or not p & 0x10 or not p & 0x80 or self.suelta[s] is None:
            return False
        if self.voltios[s] not in t.voltios:
            return False
        return self.vm.ms - self.suelta[s] >= t.listo_ms

    def estado(self, s):
        t = self.tarjetas[s]
        if t is None:
            return 0x00
        v = 0x0C | 0x03
        if self.r[s][2] & 0x10:
            v |= 0x40
        if self.lista(s):
            v |= 0x20
        return v

    def rd(self, s, reg):
        if reg == 0x01:
            return self.estado(s)
        if reg == 0x04:
            v, self.csc[s] = self.csc[s], 0
            return v
        if reg == 0x1F:
            if not self.cirrus:
                return 0x00
            v = (0xC0 if self.vuelta == 0 else 0x00) | self.info
            self.vuelta ^= 1
            return v
        return self.r[s][reg]

    def wr(self, s, reg, v):
        if reg == 0x1F:
            self.vuelta = 0
            return
        if reg in (0x00, 0x01, 0x04):
            return
        viejo = self.r[s][reg]
        self.r[s][reg] = v
        t = self.tarjetas[s]
        if reg == 0x02:
            if v & 0x10:
                vv = 33 if (self.cirrus and self.r[s][0x16] & 0x02) else 50
                if self.voltios[s] and vv != self.voltios[s]:
                    self.vm.aviso('cambio de tensión con la tarjeta encendida')
                self.voltios[s] = vv
                if v & 0x03:
                    self.vm.aviso('Vpp encendida (no hace falta para un disco)')
            else:
                self.voltios[s] = 0
                self.suelta[s] = None
                if t:
                    t.reinicia()
        if reg == 0x16 and self.r[s][2] & 0x10 and (viejo ^ v) & 0x02:
            self.vm.aviso('3,3/5 V cambiado con la tarjeta encendida')
        if reg == 0x03:
            if not v & 0x40:
                self.suelta[s] = None
                if t:
                    t.reinicia()
            elif not viejo & 0x40 or self.suelta[s] is None:
                if self.r[s][2] & 0x10:
                    self.suelta[s] = self.vm.ms

    # ---- meter y sacar ----
    def meter(self, s, t):
        self.tarjetas[s] = t
        self.suelta[s] = None
        t.reinicia()
        if self.r[s][5] & 0x08:
            self.csc[s] |= 0x08

    def sacar(self, s):
        self.tarjetas[s] = None
        self.suelta[s] = None
        if self.r[s][5] & 0x08:
            self.csc[s] |= 0x08

    # ---- las ventanas ----
    def mem(self, addr, n, v=None):
        pag = addr >> 12
        for s in range(self.n):
            r = self.r[s]
            for w in range(5):
                if not r[6] & (1 << w):
                    continue
                b = 0x10 + 8 * w
                ini = r[b] | (r[b + 1] & 0x0F) << 8
                fin = r[b + 2] | (r[b + 3] & 0x0F) << 8
                if not ini <= pag <= fin:
                    continue
                t = self.tarjetas[s]
                if t is None:
                    return 0xFF if v is None else None
                if not self.lista(s):
                    self.vm.aviso('memoria de la tarjeta sin corriente o en reinicio')
                    return 0xFF if v is None else None
                off = r[b + 4] | (r[b + 5] & 0x3F) << 8
                if off & 0x2000:
                    off -= 0x4000
                ca = (addr + (off << 12)) & 0x3FFFFFF
                if not r[b + 5] & 0x40:
                    return 0xFF if v is None else None   # memoria común: nada
                if r[b + 1] & 0x80:
                    self.vm.aviso('memoria de atributos por una ventana de 16 bits')
                if n != 1:
                    self.vm.aviso('acceso de %d octetos a la memoria de atributos' % n)
                return t.atrib(ca, v)
        return None if v is not None else 0xFF

    def io_tarjeta(self, port, n, v=None):
        for s in range(self.n):
            r = self.r[s]
            for w in range(2):
                if not r[6] & (0x40 << w):
                    continue
                b = 0x08 + 4 * w
                ini = r[b] | r[b + 1] << 8
                fin = r[b + 2] | r[b + 3] << 8
                if not ini <= port <= fin:
                    continue
                t = self.tarjetas[s]
                if t is None or not self.lista(s) and not (t and t.io_modo() and r[2] & 0x10):
                    return 0xFF if v is None else 'hecho'
                ctl = (r[7] >> (4 * w)) & 0x0F
                if n == 2 and not ctl & 0x03:
                    self.vm.aviso('acceso de 16 bits por una ventana de E/S de 8 bits')
                if not r[3] & 0x20:
                    self.vm.aviso('E/S a la tarjeta sin el bit «tarjeta de E/S» (03h)')
                x = t.io(port & 0x0F, n, v)
                return 'hecho' if v is not None else x
        return None


# -----------------------------------------------------------------------------
#  La máquina
# -----------------------------------------------------------------------------
class VM(Y.VM):
    def __init__(self):
        super().__init__()
        # la memoria superior (C0000h-EFFFFh), fuera: sale aquí (MMIO)
        fd = self.vmfd
        base = Y.ctypes.addressof(Y.ctypes.c_char.from_buffer(self.mem))
        Y.fcntl.ioctl(fd, Y.KVM_SET_USER_MEMORY_REGION, struct.pack('<IIQQQ', 0, 0, 0, 0, base))
        Y.fcntl.ioctl(fd, Y.KVM_SET_USER_MEMORY_REGION, struct.pack('<IIQQQ', 0, 0, 0, 0xC0000, base))
        Y.fcntl.ioctl(fd, Y.KVM_SET_USER_MEMORY_REGION,
                      struct.pack('<IIQQQ', 1, 0, 0xF0000, Y.MEM - 0xF0000, base + 0xF0000))
        # el reloj es de la prueba: todas las IRQ enmascaradas
        self.wmem(0x50500, bytes.fromhex('b0ff e621 e6a1 e6ef'))
        self.set_state(0x5000, 0x0500, 0x5000, 0xFF00)
        self.go({0xEF})
        self.ms = 0.0
        self.tic0 = 0
        self.pasa(0)
        self.pcic = None
        self.avisos = []
        self.marcas = []
        self.teclas = []
        self.discos = {}            # unidad de la BIOS -> bytearray
        self.pcmboot_falso = False
        self.ocupado_io = {}        # puertos de otro aparato (no FFh)
        self.ocupado_mem = set()    # páginas de 4 KB con ROM o memoria
        self.arranque = 3           # INT 21h AX=3305h: C:
        self.wmem(0x413, struct.pack('<H', 640))
        self.wmem(0x50300, bytes.fromhex('cd2f e6e4'))       # INT 2Fh
        self.wmem(0x50600, bytes.fromhex('cd13 e6e4'))       # INT 13h
        self.wmem(0x475, bytes([1]))
        self.chip = None

    def aviso(self, t):
        if len(self.avisos) < 50:
            self.avisos.append(t)

    def marca(self, t):
        self.marcas.append(t)

    def pasa(self, ms):
        self.ms += ms
        self.wmem(0x46C, struct.pack('<I', int(self.tic0 + self.ms * 1193182 / 65536000) & 0xFFFFFFFF))

    # ---- la BIOS y el DOS ----
    def servicio(self, n, r, s):
        R = Y.ROFF
        pila = self.seg(s, 'ss') * 16 + (r[R['sp']] & 0xFFFF)
        ax = struct.unpack('<H', self.rmem(pila, 2))[0]
        ah, al = ax >> 8, ax & 0xFF
        fa = pila + 6
        fl = struct.unpack('<H', self.rmem(fa, 2))[0]
        bx, cx, dx = (r[R[k]] & 0xFFFF for k in ('bx', 'cx', 'dx'))

        def setr(k, v):
            if k == 'ax':
                self.wmem(pila, struct.pack('<H', v & 0xFFFF))
            else:
                r[R[k]] = (r[R[k]] & ~0xFFFF) | (v & 0xFFFF)

        def cf(c):
            self.wmem(fa, struct.pack('<H', (struct.unpack('<H', self.rmem(fa, 2))[0] & ~1) | c))

        def zf(z):
            self.wmem(fa, struct.pack('<H', (struct.unpack('<H', self.rmem(fa, 2))[0] & ~0x40) | (0x40 if z else 0)))

        if n == 0x15:
            if ah == 0x86:
                self.pasa(((cx << 16) | dx) / 1000)
                cf(0)
                setr('ax', 0)
            else:
                cf(1)
                setr('ax', 0x8600)
            return None
        if n == 0x10:
            if ah == 0x0E:
                self.salida.append(al)
            return None
        if n == 0x16:
            if ah in (0x00, 0x10):
                setr('ax', self.teclas.pop(0) if self.teclas else 0x1C0D)
            elif ah in (0x01, 0x11):
                if self.teclas:
                    setr('ax', self.teclas[0])
                zf(not self.teclas)
            return None
        if n == 0x12:
            setr('ax', struct.unpack('<H', self.rmem(0x413, 2))[0])
            return None
        if n == 0x1A and ah == 0:
            t = struct.unpack('<I', self.rmem(0x46C, 4))[0]
            setr('cx', t >> 16)
            setr('dx', t & 0xFFFF)
            return None
        if n == 0x13:
            return self.int13(ah, al, r, s, setr, cf, pila)
        if n == 0x21:
            if ah == 0x40 and bx in (1, 2):
                self.salida += self.rmem(self.seg(s, 'ds') * 16 + dx, cx)
                setr('ax', cx)
                cf(0)
                return None
            if ax == 0x3305:
                setr('dx', (dx & 0xFF00) | self.arranque)
                return None
            if ah == 0x0D:
                self.marca('INT 21h 0Dh')
                return None
            if ah == 0x2A:
                setr('cx', 2026)
                setr('dx', 0x0C01)
                setr('ax', 0x2A02)
                return None
            if ah == 0x2C:
                setr('cx', 0x0915)
                setr('dx', 0)
                return None
        return super().servicio(n, r, s)

    def int13(self, ah, al, r, s, setr, cf, pila):
        R = Y.ROFF
        dl = r[R['dx']] & 0xFF
        dh = (r[R['dx']] >> 8) & 0xFF
        cx = r[R['cx']] & 0xFFFF
        bx = r[R['bx']] & 0xFFFF
        if ah == 0xDD and dl == 0x80:
            if self.pcmboot_falso and bx == 0x5043:
                setr('bx', 0x4850)
                cf(0)
            else:
                setr('ax', 0x0100)
                cf(1)
            return None
        d = self.discos.get(dl)
        if d is None:
            setr('ax', 0x0100 if ah != 0x15 else 0)
            cf(1 if ah != 0x15 else 0)
            return None
        if dl < 0x80:
            h, spt = 2, 18
        else:
            h, spt = 16, 63
        tot = len(d) // 512
        es = self.seg(s, 'es')
        if ah == 0x00:
            setr('ax', 0)
            cf(0)
        elif ah in (0x02, 0x03):
            c = ch_cl = cx
            cil = (ch_cl >> 8) | ((ch_cl & 0xC0) << 2)
            sec = ch_cl & 0x3F
            lba = (cil * h + dh) * spt + sec - 1
            a = es * 16 + bx
            if ah == 0x02:
                self.wmem(a, d[lba * 512:(lba + al) * 512])
            else:
                d[lba * 512:(lba + al) * 512] = self.rmem(a, al * 512)
            setr('ax', al)
            cf(0)
            del c
        elif ah == 0x08:
            cil = min(tot // (h * spt), 1024) - 1
            setr('cx', ((cil & 0xFF) << 8) | ((cil >> 2) & 0xC0) | spt)
            setr('dx', ((h - 1) << 8) | (1 if dl < 0x80 else self.rmem(0x475, 1)[0]))
            setr('ax', 0)
            cf(0)
        elif ah == 0x15:
            setr('ax', 0x0300)
            setr('cx', tot >> 16)
            setr('dx', tot & 0xFFFF)
            cf(0)
        elif ah == 0x41 and bx == 0x55AA:
            setr('bx', 0xAA55)
            setr('ax', 0x2100)
            setr('cx', 1)
            cf(0)
        elif ah in (0x42, 0x43):
            ds = self.seg(s, 'ds')
            p = ds * 16 + (r[R['si']] & 0xFFFF)
            n, off, sg, lba = struct.unpack('<2xHHHQ', self.rmem(p, 16))
            a = sg * 16 + off
            if ah == 0x42:
                self.wmem(a, d[lba * 512:(lba + n) * 512])
            else:
                d[lba * 512:(lba + n) * 512] = self.rmem(a, n * 512)
            setr('ax', 0)
            cf(0)
        else:
            setr('ax', 0x0100)
            cf(1)
        return None

    def _go(self, marcas):
        run = self.run
        while True:
            Y.fcntl.ioctl(self.vcpu, Y.KVM_RUN, 0)
            reason = struct.unpack_from('<I', run, 8)[0]
            if reason == Y.EXIT_IO:
                d, size, port, count, off = struct.unpack_from('<BBHIQ', run, 32)
                if port in marcas:
                    return port
                p = self.pcic
                atendido = False
                for k in range(count):
                    o = off + k * size
                    self.pasa(0.002)
                    v = None if d == 0 else int.from_bytes(run[o:o + size], 'little')
                    x = None
                    if p and p.base <= port <= p.base + 3:
                        x = p.io(port, size, v)
                        atendido = True
                    elif p:
                        x = p.io_tarjeta(port, size, v)
                        atendido = x is not None
                    if not atendido and port in self.ocupado_io:
                        x = self.ocupado_io[port]
                        atendido = True
                    if d == 0:
                        if not atendido or x is None or x == 'hecho':
                            x = (1 << (8 * size)) - 1
                        run[o:o + size] = (x & ((1 << (8 * size)) - 1)).to_bytes(size, 'little')
                if atendido or d == 0:
                    continue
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
                v = int.from_bytes(data[:ln], 'little') if wr else None
                x = None
                if (addr >> 12) in self.ocupado_mem:
                    x = 0x00
                elif self.pcic and 0xC0000 <= addr < 0xF0000:
                    x = self.pcic.mem(addr, ln, v)
                if not wr:
                    if x is None:
                        x = 0xFF
                    run[40:40 + ln] = bytes([x & 0xFF]) * ln
                continue
            if reason == Y.EXIT_HLT:
                continue
            r = self.regs()
            raise Y.Fallo('KVM sale con %d en %04X:%04X' % (reason, self.seg(self.sregs(), 'cs'), r[Y.ROFF['ip']] & 0xFFFF))

    # ---- llamar a HSPPCM ----
    def carga(self, sys_):
        self.wmem(SEG * 16, sys_)
        self.estr, self.inte = struct.unpack('<HH', sys_[6:10])
        self.wmem(0x50400, bytes([0x9A]) + struct.pack('<HH', self.estr, SEG) +
                  bytes([0x9A]) + struct.pack('<HH', self.inte, SEG) + bytes([0xE6, 0xE4]))
        self.wmem(0x50300, bytes.fromhex('cd2f e6e4'))
        self.wmem(0x50600, bytes.fromhex('cd13 e6e4'))

    def peticion(self, cmd, cuerpo, unidad=0, largo=0x1A):
        p = bytearray(max(largo, 0x20))
        p[0] = largo
        p[1] = unidad
        p[2] = cmd
        for o, b in cuerpo.items():
            p[o:o + len(b)] = b
        self.wmem(REQ, p)
        self.set_state(0x5000, 0x0400, 0x5000, 0xFF00, es=0x5000, bx=0x0800, ax=0, cx=0, dx=0, si=0, di=0, bp=0)
        self.go({0xE4}, plazo=120)
        return self.rmem(REQ, largo + 0x10)

    def int2f(self, ax, **kw):
        z = dict(ax=ax, bx=0, cx=0, dx=0, si=0, di=0, bp=0)
        es = kw.pop('es', 0x5000)
        z.update(kw)
        self.set_state(0x5000, 0x0300, 0x5000, 0xFF00, es=es, **z)
        self.go({0xE4}, plazo=60)
        r = self.regs()
        return {k: r[Y.ROFF[k]] & 0xFFFF for k in Y.REGS}, r[Y.ROFF['fl']] & 1, self.seg(self.sregs(), 'es')

    def int13v(self, ax, ds=0x5000, es=0x5000, **kw):
        z = dict(ax=ax, bx=0, cx=0, dx=0x80, si=0, di=0, bp=0)
        z.update(kw)
        self.set_state(0x5000, 0x0600, 0x5000, 0xFF00, ds=ds, es=es, **z)
        self.go({0xE4}, plazo=60)
        r = self.regs()
        return {k: r[Y.ROFF[k]] & 0xFFFF for k in Y.REGS}, r[Y.ROFF['fl']] & 1


def lejos(seg, off):
    return struct.pack('<HH', off, seg)


# -----------------------------------------------------------------------------
#  Las imágenes de las tarjetas (mtools)
# -----------------------------------------------------------------------------
TMP = tempfile.mkdtemp(prefix='pcic_sim_')
ENV = dict(os.environ, MTOOLS_SKIP_CHECK='1', LC_ALL='C.UTF-8')
TEXTO_ANO = 'Año de la tarjeta: España, niño, señal, cañón.\r\n'.encode('cp437')


def mt(*a):
    subprocess.run(a, check=True, env=ENV, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def imagen_mbr(mb=64, fat32=False, etiqueta='TARJETACF', mbr_codigo=None):
    """Una tarjeta con tabla de particiones: una FAT16 (o FAT32) desde el
    sector 63, con \\AÑO.TXT y \\CARPETA.ÑÑ\\LEEME.TXT."""
    sect = mb * 2048
    f = os.path.join(TMP, 'cf%d.img' % len(os.listdir(TMP)))
    with open(f, 'wb') as o:
        o.truncate(sect * 512)
    n = sect - 63
    mbr = bytearray(512)
    if mbr_codigo:
        mbr[:len(mbr_codigo)] = mbr_codigo
    mbr[0x1BE:0x1CE] = struct.pack('<B3sB3sII', 0x80, b'\x01\x01\x00', 0x0C if fat32 else 0x06,
                                   b'\xfe\xff\xff', 63, n)
    mbr[510:512] = b'\x55\xaa'
    with open(f, 'r+b') as o:
        o.write(mbr)
    tgt = f + '@@32256'
    mt('mformat', '-i', tgt, '-T', str(n), '-h', '16', '-s', '63', '-H', '63',
       *(['-F'] if fat32 else []), '-v', etiqueta, '::')
    return f, tgt


def pon_archivos(tgt):
    a = os.path.join(TMP, 'ano.txt')
    with open(a, 'wb') as o:
        o.write(TEXTO_ANO)
    mt('mcopy', '-i', tgt, a, '::AÑO.TXT')
    mt('mmd', '-i', tgt, '::CARPETA.ÑÑ')
    b = os.path.join(TMP, 'leeme.txt')
    with open(b, 'wb') as o:
        o.write(b'Hola desde la tarjeta\r\n' * 200)
    mt('mcopy', '-i', tgt, b, '::CARPETA.ÑÑ/LEEME.TXT')


def lee_archivo(tgt, nombre):
    r = subprocess.run(['mtype', '-i', tgt, '::' + nombre], env=ENV, capture_output=True)
    return r.stdout


def carga_img(f):
    return bytearray(open(f, 'rb').read())


# -----------------------------------------------------------------------------
#  FAT16 mínima (para leer por el controlador lo que ha puesto mtools)
# -----------------------------------------------------------------------------
def dir_raiz(leer):
    """leer(sector, n) -> bytes (relativo a la unidad): las entradas de la raíz."""
    b = leer(0, 1)
    rsv, nf, raiz, spf = struct.unpack_from('<HBHH', b, 0x0E)[0], b[0x10], struct.unpack_from('<H', b, 0x11)[0], \
        struct.unpack_from('<H', b, 0x16)[0]
    ini = rsv + nf * spf
    d = leer(ini, raiz * 32 // 512)
    return [d[i:i + 32] for i in range(0, len(d), 32) if d[i] not in (0, 0xE5)], b


# -----------------------------------------------------------------------------
#  Las pruebas
# -----------------------------------------------------------------------------
def nueva_vm(tipo='pd6722', ranuras=2, espejo=False):
    vm = VM()
    vm.pcic = PCIC(vm, tipo, ranuras, espejo)
    return vm


def init_drv(vm, sys_, linea=b'HSPPCM.SYS'):
    vm.carga(sys_)
    vm.wmem(0x50900, linea + b'\r\n')
    vm.salida = bytearray()
    v2f = vm.rmem(0x2F * 4, 4)
    r = vm.peticion(0, {0x12: lejos(0x5000, 0x0900), 0x16: bytes([LETRA])})
    txt = vm.salida.decode('cp437')
    return r, txt, vm.rmem(0x2F * 4, 4) != v2f


def lee(vm, lba, n, unidad=0):
    vm.wmem(BUF * 16, b'\xAA' * (n * 512))
    if lba < 0xFFFF:
        c = {0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', n), 0x14: struct.pack('<H', lba)}
    else:
        c = {0x0E: lejos(BUF, 0), 0x12: struct.pack('<H', n), 0x14: b'\xff\xff', 0x1A: struct.pack('<I', lba)}
    r = vm.peticion(4, c, unidad, largo=0x1E)
    return struct.unpack('<H', r[3:5])[0], struct.unpack('<H', r[0x12:0x14])[0], vm.rmem(BUF * 16, n * 512)


def escribe(vm, lba, datos, seg=BUF, off=0):
    vm.wmem(seg * 16 + off, datos)
    n = len(datos) // 512
    r = vm.peticion(8, {0x0E: lejos(seg, off), 0x12: struct.pack('<H', n), 0x14: struct.pack('<H', lba)}, largo=0x1E)
    return struct.unpack('<H', r[3:5])[0]


def media(vm):
    r = vm.peticion(1, {0x0D: b'\xf8'}, largo=0x0F)
    return r[0x0E], struct.unpack('<H', r[3:5])[0]


def bpb(vm):
    r = vm.peticion(2, {0x0D: b'\xf8', 0x0E: lejos(BUF, 0)}, largo=0x16)
    est = struct.unpack('<H', r[3:5])[0]
    off, sg = struct.unpack('<HH', r[0x12:0x16])
    return est, vm.rmem(sg * 16 + off, 25) if est == 0x0100 else b''


def prueba_driver(sys_, com):
    print('-- HSPPCM.SYS con un Cirrus Logic CL-PD6722 (dos ranuras) y una CF de 64 MB (FAT16) --')
    vm = nueva_vm('pd6722')
    f, tgt = imagen_mbr(64)
    pon_archivos(tgt)
    img = carga_img(f)
    cf = Tarjeta(vm, img)
    vm.pcic.meter(0, cf)
    r, txt, gancho = init_drv(vm, sys_)
    lin = txt.replace('\r\n', ' | ')
    comprueba(r[0x0D] == 1, 'se carga con una unidad (%r)' % lin[-200:])
    comprueba('Cirrus Logic CL-PD672x' in txt and '03E0h, 2 ranuras' in txt, 've el Cirrus Logic CL-PD672x en 3E0h con dos ranuras')
    comprueba('Ranura 1: tarjeta metida; encendida a 5 V, lista' in txt, 'ranura 1: la tarjeta, a 5 V y lista')
    comprueba('"SMART Modular CF 1GB PRUEBA"' in txt and 'función 04h, disco ATA' in txt,
              'el CIS: VERS_1 «SMART Modular CF 1GB PRUEBA», FUNCID disco, FUNCE ATA')
    comprueba('configuración 01h, puertos 0100h (COR en 0200h), sin IRQ' in txt,
              'la configuración 1 (E/S contigua) en 100h, el COR en 200h, sin IRQ')
    comprueba('disco SMART CF 1GB PRUEBA, 64 MB (131072 sectores)' in txt, 'IDENTIFY: el modelo y 64 MB')
    comprueba('Ranura 2: vacía.' in txt, 'ranura 2: vacía')
    comprueba('la tarjeta es la unidad X:' in txt, 'dice su letra (X:) y cómo sacarla')
    comprueba(gancho, 'INT 2Fh, enganchada')
    comprueba(vm.pcic.voltios[0] == 50 and vm.pcic.r[0][2] == 0xD0, 'la ranura 1, a 5 V con las salidas (02h = D0h)')
    comprueba(vm.pcic.r[0][3] == 0x60 and vm.pcic.r[0][6] == 0x40 and vm.pcic.r[0][7] & 0x0F == 0x02,
              'tarjeta de E/S sin IRQ (03h = 60h), solo la ventana de E/S 0 (06h = 40h), 16 bits por IOIS16 (07h)')
    comprueba(cf.cor == 0x01, 'el COR con la configuración 1')
    comprueba(vm.pcic.r[1][2] == 0, 'la ranura vacía, sin corriente')
    est, b = bpb(vm)
    comprueba(est == 0x0100 and b == bytes(img[63 * 512 + 0x0B:63 * 512 + 0x0B + 25]),
              'BUILD BPB: la de la partición (sector 63)')
    # leer: la raíz y \AÑO.TXT
    def leer(sec, n):
        e, h, d = lee(vm, sec, n)
        return d
    ent, bs = dir_raiz(leer)
    nombres = [e[0:11] for e in ent]
    comprueba(b'A\xa5O     TXT' in nombres, 'la raíz por el controlador: AÑO.TXT (la Ñ, A5h en CP437) %r' % nombres)
    e = [x for x in ent if x[0:11] == b'A\xa5O     TXT'][0]
    clus = struct.unpack_from('<H', e, 26)[0]
    rsv, nf, raiz, spf, spc = struct.unpack_from('<H', bs, 0x0E)[0], bs[0x10], struct.unpack_from('<H', bs, 0x11)[0], \
        struct.unpack_from('<H', bs, 0x16)[0], bs[0x0D]
    datos = rsv + nf * spf + raiz * 32 // 512
    s0 = datos + (clus - 2) * spc
    est, hechos, d = lee(vm, s0, 1)
    comprueba(est == 0x0100 and d[:len(TEXTO_ANO)] == TEXTO_ANO,
              'el contenido de AÑO.TXT, con la ñ (%r)' % d[:30])
    # leer mucho de una vez: 300 sectores (tres órdenes), desde un desplazamiento
    # que no está alineado
    est, hechos, d = lee(vm, 100, 300)
    comprueba(est == 0x0100 and hechos == 300 and d == bytes(img[(63 + 100) * 512:(63 + 400) * 512]),
              'leer 300 sectores de una vez (128+128+44): iguales a la imagen')
    # escribir: el contenido de AÑO.TXT, cambiado (mismo tamaño), por el controlador
    nuevo = 'Escrito en la tarjeta: «mañana», ¿qué tal?, @ y \\.\r\n'.encode('cp437')
    nuevo = nuevo[:len(TEXTO_ANO)].ljust(len(TEXTO_ANO), b'.')
    sec = bytearray(d[:0]) + bytearray(lee(vm, s0, 1)[2])
    sec[:len(nuevo)] = nuevo
    est = escribe(vm, s0, bytes(sec), seg=0x7000, off=0x0FF0)
    with open(f, 'wb') as o:
        o.write(cf.img)
    comprueba(est == 0x0100 and lee_archivo(tgt, 'AÑO.TXT') == nuevo,
              'escribir por el controlador (desde 7000:0FF0) y mtools lo lee: %r' % lee_archivo(tgt, 'AÑO.TXT')[:40])
    est = escribe(vm, 2000, bytes(range(256)) * 2 * 150)
    comprueba(est == 0x0100 and cf.img[(63 + 2000) * 512:(63 + 2150) * 512] == bytes(range(256)) * 300,
              'escribir 150 sectores de una vez (dos órdenes)')
    # fuera de la partición
    est, hechos, d = lee(vm, 131072 - 63 - 2, 5)
    comprueba(est == 0x8108, 'leer pasado el final de la tarjeta: «sector no encontrado» (%04X)' % est)
    # ---- en caliente ----
    m, est = media(vm)
    comprueba(m == 1, 'MEDIA CHECK con la misma tarjeta: «la misma» (%d)' % m)
    vm.pcic.sacar(0)
    m, est = media(vm)
    comprueba(m == 0xFF, 'sacada: MEDIA CHECK dice «cambiada» (%02X)' % m)
    est, hechos, d = lee(vm, 0, 1)
    comprueba(est == 0x8102, 'sin tarjeta: leer da «no preparada» (%04X)' % est)
    comprueba(vm.pcic.r[0][2] == 0, 'y la ranura, apagada')
    # otra tarjeta, ahora en la ranura 2: FAT32 sin tabla de particiones
    f2 = os.path.join(TMP, 'sinmbr.img')
    with open(f2, 'wb') as o:
        o.truncate(80 * 1024 * 1024)
    mt('mformat', '-i', f2, '-F', '-h', '16', '-s', '63', '-v', 'SINTABLA', '::')
    mt('mmd', '-i', f2, '::ÑANDU')
    img2 = carga_img(f2)
    cf2 = Tarjeta(vm, img2, modelo='TRANSCEND CF 80', serie='T2')
    vm.pcic.meter(1, cf2)
    est, b = bpb(vm)
    comprueba(est == 0x0100 and b == bytes(img2[0x0B:0x0B + 25]),
              'otra tarjeta en la ranura 2 (FAT32, sin tabla): BUILD BPB la prepara y da su BPB')
    est, hechos, d = lee(vm, 0, 1)
    comprueba(est == 0x0100 and d == bytes(img2[:512]), 'y se lee su sector 0 (sin desplazamiento de partición)')
    # sacar y meter otra vez la primera entre dos accesos (sin que se vea vacía)
    vm.pcic.sacar(1)
    vm.pcic.meter(1, Tarjeta(vm, img, modelo='OTRA CF'))
    m, est = media(vm)
    comprueba(m == 0xFF, 'sacada y metida otra entre dos accesos: «cambiada» (el aviso del registro 04h)')
    est, b = bpb(vm)
    comprueba(est == 0x0100 and b == bytes(img[63 * 512 + 0x0B:63 * 512 + 0x0B + 25]), 'y la nueva (con tabla), su BPB')
    # (auditoría 02/12/2026) otra tarjeta entre dos accesos y el núcleo SIN
    # pasar por MEDIA CHECK (en medio de una misma llamada): escribir no puede
    # ir a la nueva con los sectores de la vieja; «no preparada», y MEDIA
    # CHECK dirá «cambiada»
    vm.pcic.sacar(1)
    cf3 = Tarjeta(vm, bytearray(img), modelo='OTRA CF')
    vm.pcic.meter(1, cf3)
    copia = bytes(cf3.img)
    est = escribe(vm, 2000, bytes(512))
    comprueba(est == 0x8102 and bytes(cf3.img) == copia,
              'otra tarjeta sin MEDIA CHECK en medio: escribir da «no preparada» (%04X) y la nueva no se toca' % est)
    m, est = media(vm)
    comprueba(m == 0xFF, 'y MEDIA CHECK, después, dice «cambiada» (%02X)' % m)
    est, b = bpb(vm)
    est = escribe(vm, 2000, bytes(512))
    comprueba(est == 0x0100, 'tras BUILD BPB, ya se escribe en la nueva (%04X)' % est)
    # ---- quitar con seguridad ----
    t = vm.pcic.tarjetas[1]
    g, c, es = vm.int2f(0xDD01)
    comprueba(g['ax'] == 0 and t.ordenes[-2:] == [0xE7, 0xE0] and vm.pcic.r[1][2] == 0,
              'INT 2Fh AX=DD01h (quitar): FLUSH CACHE, STANDBY y la ranura sin corriente (%s)' % ['%02X' % x for x in t.ordenes[-3:]])
    m, est = media(vm)
    est2, hechos, d = lee(vm, 0, 1)
    comprueba(m == 0xFF and est2 == 0x8102, 'quitada (aún metida): «cambiada» y no se lee (%04X)' % est2)
    g, c, es = vm.int2f(0xDD01)
    comprueba(g['ax'] == 1, 'quitar otra vez: «no hay tarjeta» (AX=1)')
    vm.pcic.sacar(1)
    vm.pcic.meter(1, t)
    est, hechos, d = lee(vm, 0, 1)
    comprueba(est == 0x0100 and d == bytes(img[63 * 512:64 * 512]), 'sacada y metida otra vez: se vuelve a leer')
    # ---- PCMCIA.COM ----
    g, c, es = vm.int2f(0xDD00)
    comprueba(g['ax'] & 0xFF == 0xFF and g['bx'] == 0x4850 and vm.rmem(es * 16 + g['di'], 4) == b'HPCM',
              'INT 2Fh AX=DD00h: AL=FFh, BX=4850h, ES:DI = la información («HPCM»)')
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x2000, args='')
    comprueba('Ranura 1: vacía' in out and 'Ranura 2: tarjeta de disco lista, OTRA CF, 64 MB, a 5 V' in out
              and 'La tarjeta de disco es la unidad X: (ranura 2)' in out,
              'PCMCIA: el resumen (%r)' % out.replace('\r\n', ' | ')[:300])
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x2000, args='/INFORME')
    inf = vm.archivos.get('X:\\PCMCIA.TXT', b'').decode('cp437')
    comprueba('Informe guardado en X:\\PCMCIA.TXT' in out and 'Cirrus Logic CL-PD672x' in inf,
              'PCMCIA /INFORME: guardado en X:\\PCMCIA.TXT (%d octetos)' % len(inf))
    comprueba('Vcc: 5 V' in inf and 'Puertos: 0100h-010Fh' in inf and 'configuración (COR) 01h' in inf,
              'el informe: la tensión, los puertos y el COR')
    if os.environ.get('VER_INFORME'):
        print(inf)
    comprueba('0000: 01 04 03 D9 01 FF 1C 04' in inf and '15h VERS_1' in inf and '"SMART Modular" "CF 1GB PRUEBA"' in inf,
              'el informe: el CIS en hexadecimal y sus tuplas (VERS_1 con las cadenas)')
    comprueba('Registro del controlador:' in inf and 'quitada con seguridad' in inf,
              'el informe: el registro del controlador, con lo de «quitar»')
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x2000, args='/QUITAR')
    comprueba('ya puede sacar la tarjeta de la ranura 2' in out and 'INT 21h 0Dh' in vm.marcas,
              'PCMCIA /QUITAR: vacía lo del DOS (INT 21h 0Dh) y la quita (%r)' % out.strip()[:80])
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    return vm


def prueba_casos(sys_, com):
    print('-- otros controladores y casos --')
    # Intel 82365SL, una CF; /3V no vale (sin Cirrus): 5 V
    vm = nueva_vm('82365b')
    f, tgt = imagen_mbr(32)
    cf = Tarjeta(vm, carga_img(f))
    vm.pcic.meter(1, cf)
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /3V')
    comprueba(r[0x0D] == 1 and 'controlador 82365 (o compatible)' in txt and 'Ranura 2: disco' in txt and vm.pcic.voltios[1] == 50,
              'Intel 82365SL: la CF en la ranura 2, a 5 V aunque se pida /3V (no es Cirrus)')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    # Cirrus con /3V: 3,3 V
    vm = nueva_vm('pd6722')
    cf = Tarjeta(vm, carga_img(f))
    vm.pcic.meter(0, cf)
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /3V /Q')
    comprueba(r[0x0D] == 1 and vm.pcic.voltios[0] == 33 and vm.pcic.r[0][0x16] & 0x02 and 'Ranura' not in txt
              and 'la tarjeta es la unidad X:' in txt,
              'Cirrus con /3V: la tarjeta a 3,3 V (control 1, bit 1); /Q: solo la línea final')
    # una tarjeta solo de 5 V con /3V: no llega a «lista»
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f), voltios=(50,)))
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /3V')
    comprueba(r[0x0D] == 1 and 'no dice «lista» en 5 segundos' in txt and 'sin tarjeta de disco por ahora' in txt,
              'una tarjeta de 5 V a 3,3 V: «no dice lista en 5 segundos», y espera otra (%.1f s simulados)' % (vm.ms / 1000))
    # PD6710 (una ranura) que repite la ranura A en la B
    vm = nueva_vm('pd6710', ranuras=2, espejo=True)
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    r, txt, g = init_drv(vm, sys_)
    comprueba('Cirrus Logic CL-PD6710' in txt and '1 ranura.' in txt and 'Ranura 2' not in txt,
              'CL-PD6710 que repite la ranura: una sola ranura')
    # un módem en la 1 y la CF en la 2
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta(vm, None, cis=cis_modem()))
    vm.pcic.meter(1, Tarjeta(vm, carga_img(f)))
    r, txt, g = init_drv(vm, sys_)
    comprueba('"HISPA MODEM 56K"' in txt and 'no es una tarjeta de disco' in txt and 'Ranura 2: disco' in txt
              and vm.pcic.r[0][2] == 0,
              'un módem en la ranura 1 (no es disco: apagada) y la CF en la 2')
    # sin tarjeta al arrancar; se mete después
    vm = nueva_vm('pd6722')
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 1 and 'sin tarjeta de disco por ahora; al meterla será la unidad X:' in txt,
              'sin tarjeta al arrancar: se queda y dice la letra que tendrá')
    img = carga_img(f)
    vm.pcic.meter(0, Tarjeta(vm, img))
    est, hechos, d = lee(vm, 0, 1)
    comprueba(est == 0x0100 and d == bytes(img[63 * 512:64 * 512]), 'metida después: se lee')
    # puertos 100h-10Fh y D000h ocupados: otros
    vm = nueva_vm('pd6722')
    vm.ocupado_io = {0x105: 0x00}
    vm.ocupado_mem = {0xD0}
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    r, txt, g = init_drv(vm, sys_)
    comprueba('puertos 0120h' in txt and struct.unpack('<H', vm.pcic.r[0][8:10])[0] == 0x120,
              'con 100h ocupado, los puertos en 120h; con D000h ocupado, la ventana del CIS en otro sitio')
    # /P: y /M:
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /P:300 /M:CC00')
    comprueba('puertos 0300h' in txt, '/P:300 y /M:CC00')
    # una tarjeta lenta (2 s hasta «lista»)
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f), listo_ms=2000))
    r, txt, g = init_drv(vm, sys_)
    comprueba('Ranura 1: disco' in txt, 'una tarjeta que tarda 2 s en estar lista')
    # sin PCIC
    vm = VM()
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and 'no hay controlador PCMCIA' in txt and not g, 'sin controlador: no se carga (%r)' % txt.strip()[:60])
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x2000, args='/CALLA')
    fin2, out2 = vm.programa(com, seg=0x2000, args='')
    comprueba(out == '' and 'No hay PCMCIA' in out2, 'PCMCIA sin nada: /CALLA no dice nada; sin /CALLA, que no hay')
    # arrancado desde la tarjeta (PCMBOOT): no se carga
    vm = nueva_vm('pd6722')
    vm.pcmboot_falso = True
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and 'PCMBOOT' in txt and vm.pcic.r[0][2] == 0, 'arrancado desde la tarjeta (PCMBOOT): no toca nada')
    # sin FAT en la tarjeta (sin formato)
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta(vm, bytearray(8 * 1024 * 1024)))
    r, txt, g = init_drv(vm, sys_)
    comprueba('no tiene ninguna partición FAT' in txt, 'una tarjeta sin formato: lo dice')
    # /?
    vm = nueva_vm('pd6722')
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /?')
    comprueba(r[0x0D] == 0 and 'DEVICE=C:\\HISPADOS\\HSPPCM.SYS' in txt, '/?: la ayuda, y no se carga')


# ---- PCMBOOT: el disquete que arranca de la tarjeta ----
def disquete(bootpcm, pcmboot, kernel=b'\xe6\xe1\xf4\xeb\xfd'):
    f = os.path.join(TMP, 'disq%d.img' % len(os.listdir(TMP)))
    mt('mformat', '-C', '-f', '1440', '-v', 'PCMCIA', '-B', bootpcm, '-i', f, '::')
    p = os.path.join(TMP, 'PCMBOOT.SYS')
    with open(p, 'wb') as o:
        o.write(pcmboot)
    k = os.path.join(TMP, 'KERNEL.SYS')
    with open(k, 'wb') as o:
        o.write(kernel)
    mt('mcopy', '-i', f, p, '::PCMBOOT.SYS')
    mt('mcopy', '-i', f, k, '::KERNEL.SYS')
    return carga_img(f)


def arranca(vm, flop):
    """La BIOS: el sector 0 del disquete en 0:7C00h, DL = 0."""
    vm.discos[0x00] = flop
    vm.wmem(0x7C00, flop[:512])
    vm.salida = bytearray()
    vm.set_state(0x0000, 0x7C00, 0x0000, 0x7C00, ax=0, bx=0, cx=0, dx=0x00, si=0, di=0, bp=0)
    return vm.go({0xE0, 0xE1}, plazo=180)


def prueba_pcmboot(pcmboot, bootpcm, com):
    print('-- PCMBOOT.SYS: arrancar desde la tarjeta --')
    vm = nueva_vm('pd6722')
    # la tarjeta: su sector 0 («out E0h») lo señala; y una partición FAT16
    f, tgt = imagen_mbr(64, mbr_codigo=bytes.fromhex('e6e0f4ebfd'))
    pon_archivos(tgt)
    img = carga_img(f)
    cf = Tarjeta(vm, img)
    vm.pcic.meter(0, cf)
    interno = bytearray(20 * 1024 * 1024)
    interno[510:512] = b'\x55\xaa'
    interno[0:7] = b'INTERNO'
    vm.discos[0x80] = interno
    flop = disquete(bootpcm, pcmboot)
    m = arranca(vm, flop)
    txt = vm.salida.decode('cp437')
    lin = txt.replace('\r\n', ' | ')
    r = vm.regs()
    comprueba(m == 0xE0 and r[Y.ROFF['dx']] & 0xFF == 0x80, 'el disquete carga PCMBOOT y este arranca la tarjeta: su sector 0 en 0:7C00h con DL=80h (%r)' % lin[-160:])
    comprueba('Cirrus Logic CL-PD672x' in txt and 'Ranura 1: disco SMART CF 1GB PRUEBA, 64 MB' in txt,
              'en pantalla: el controlador y la tarjeta')
    kb = struct.unpack('<H', vm.rmem(0x413, 2))[0]
    seg13, = struct.unpack('<H', vm.rmem(0x13 * 4 + 2, 2))
    comprueba(kb == 633 and seg13 == kb * 64 and vm.rmem(0x475, 1)[0] == 2,
              'se queda arriba (0:413h = %d KB, INT 13h en %04Xh) y la BIOS cuenta dos discos' % (kb, seg13))
    # INT 13h del disco 80h (la tarjeta)
    g, c = vm.int13v(0x0800)
    cil = (g['cx'] >> 8) | ((g['cx'] & 0xC0) << 2)
    comprueba(c == 0 and g['cx'] & 0x3F == 63 and g['dx'] >> 8 == 15 and g['dx'] & 0xFF == 2,
              'AH=08h: la geometría de la BPB (16 cabezas, 63 sectores; %d cilindros) y 2 discos' % (cil + 1))
    g, c = vm.int13v(0x4100, bx=0x55AA)
    comprueba(c == 0 and g['bx'] == 0xAA55 and g['ax'] >> 8 == 0x21 and g['cx'] & 1, 'AH=41h: EDD 1.1, acceso por paquetes')
    g, c = vm.int13v(0x1500)
    comprueba(c == 0 and g['ax'] >> 8 == 3 and (g['cx'] << 16 | g['dx']) == 131072, 'AH=15h: disco fijo de 131072 sectores')
    vm.wmem(0x7000 * 16, bytes(512))
    g, c = vm.int13v(0x0201, cx=0x0002, dx=0x0180, es=0x7000, bx=0)   # C0 H1 S2 = 63+62 = LBA 64
    comprueba(c == 0 and g['ax'] == 0x0001 and vm.rmem(0x70000, 512) == bytes(img[64 * 512:65 * 512]),
              'AH=02h (CHS 0/1/2 = sector 64): leído')
    dap = struct.pack('<BBHHHQ', 16, 0, 40, 0x0000, 0x7000, 63)
    vm.wmem(0x50000 + 0x700, dap)
    g, c = vm.int13v(0x4200, si=0x700)
    comprueba(c == 0 and vm.rmem(0x70000, 40 * 512) == bytes(img[63 * 512:103 * 512]),
              'AH=42h: 40 sectores desde el 63 (la partición)')
    datos = 'Escrito por INT 13h: ñandú, @, \\.'.encode('cp437').ljust(1024, b'#')
    vm.wmem(0x70000, datos)
    dap = struct.pack('<BBHHHQ', 16, 0, 2, 0x0000, 0x7000, 5000)
    vm.wmem(0x50700, dap)
    g, c = vm.int13v(0x4300, si=0x700)
    comprueba(c == 0 and bytes(cf.img[5000 * 512:5002 * 512]) == datos, 'AH=43h: escribir 2 sectores (con la ñ)')
    vm.wmem(0x50700, struct.pack('<H', 30) + bytes(28))
    g, c = vm.int13v(0x4800, si=0x700)
    e = vm.rmem(0x50700, 26)
    fl, = struct.unpack_from('<H', e, 2)
    comprueba(c == 0 and struct.unpack_from('<I', e, 16)[0] == 131072 and fl & 4 == 0 and struct.unpack_from('<H', e, 24)[0] == 512,
              'AH=48h: 131072 sectores de 512, no extraíble (es el disco del sistema)')
    g, c = vm.int13v(0xDD00, bx=0x5043)
    comprueba(c == 0 and g['bx'] == 0x4850 and vm.rmem(vm.seg(vm.sregs(), 'es') * 16 + g['di'], 4) == b'HPCM',
              'AX=DD00h: la información, para PCMCIA.COM')
    # el disco de la BIOS, ahora 81h
    vm.wmem(0x70000, bytes(512))
    g, c = vm.int13v(0x0201, cx=0x0001, dx=0x0081, es=0x7000, bx=0)
    comprueba(c == 0 and vm.rmem(0x70000, 7) == b'INTERNO', 'el disco interno, ahora 81h (la BIOS lo lee como 80h)')
    g, c = vm.int13v(0x0800, dx=0x0081)
    comprueba(c == 0 and g['dx'] & 0xFF == 2, 'AH=08h del 81h: también dice 2 discos')
    g, c = vm.int13v(0x0201, cx=0x0001, dx=0x0082, es=0x7000, bx=0)
    comprueba(c == 1, 'el 82h no existe')
    g, c = vm.int13v(0x0201, cx=0x0001, dx=0x0000, es=0x7000, bx=0)
    comprueba(c == 0 and vm.rmem(0x70000, 512) == bytes(flop[:512]), 'el disquete, sin tocar')
    # PCMCIA.COM, con el sistema arrancado de la tarjeta
    vm.archivos = {}
    vm.arranque = 3
    fin, out = vm.programa(com, seg=0x2000, args='/INFORME')
    inf = vm.archivos.get('C:\\PCMCIA.TXT', b'').decode('cp437')
    comprueba('arranque desde la tarjeta, PCMBOOT' in out and 'C: (ranura 1): el disco del sistema' in out and 'Leídos' in inf,
              'PCMCIA /INFORME tras arrancar de la tarjeta: C:\\PCMCIA.TXT (%r)' % out.replace('\r\n', ' | ')[:200])
    fin, out = vm.programa(com, seg=0x2000, args='/QUITAR')
    comprueba('disco del sistema' in out, 'PCMCIA /QUITAR: no (es el disco del sistema)')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- PCMBOOT.SYS: cuando no se puede, Hispa-DOS del disquete --')
    vm = nueva_vm('pd6722')
    m = arranca(vm, flop)
    txt = vm.salida.decode('cp437')
    r = vm.regs()
    comprueba(m == 0xE1 and 'No hay ninguna tarjeta de disco' in txt and 'Arrancando Hispa-DOS desde el disquete' in txt
              and r[Y.ROFF['dx']] & 0xFF == 0 and struct.unpack('<H', vm.rmem(0x413, 2))[0] == 640,
              'sin tarjeta: lo dice, espera y arranca KERNEL.SYS del disquete (sin quedarse) (%r)' % txt.replace('\r\n', ' | ')[-150:])
    vm = VM()
    m = arranca(vm, flop)
    txt = vm.salida.decode('cp437')
    comprueba(m == 0xE1 and 'no hay controlador PCMCIA' in txt, 'sin controlador: igual, al disquete')
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    vm.teclas = [0x011B]
    m = arranca(vm, flop)
    txt = vm.salida.decode('cp437')
    comprueba(m == 0xE1 and 'Esc: no se arranca desde la tarjeta' in txt and vm.pcic.r[0][2] == 0,
              'Esc: al disquete, con la tarjeta apagada')
    vm = nueva_vm('pd6722')
    f3, tgt3 = imagen_mbr(32)
    i3 = carga_img(f3)
    i3[510:512] = b'\0\0'
    vm.pcic.meter(0, Tarjeta(vm, i3))
    vm.teclas = [0x1C0D]
    m = arranca(vm, flop)
    txt = vm.salida.decode('cp437')
    comprueba(m == 0xE1 and ('no tiene sector de arranque' in txt or 'partición FAT' in txt),
              'una tarjeta sin sector de arranque: lo dice y al disquete (con una tecla)')


def main():
    hsppcm, pcmboot, com, bootpcm, bootbin = sys.argv[1:6]
    sys_ = open(hsppcm, 'rb').read()
    pb = open(pcmboot, 'rb').read()
    c = open(com, 'rb').read()
    print('PCMCIA simulado (KVM; tests/pcmcia/pcic_sim.py):')
    prueba_driver(sys_, c)
    prueba_casos(sys_, c)
    prueba_pcmboot(pb, bootpcm, c)
    print('%s' % ('BIEN' if not FALLOS else 'MAL: %d' % FALLOS))
    subprocess.run(['rm', '-rf', TMP])
    sys.exit(1 if FALLOS else 0)


if __name__ == '__main__':
    main()
