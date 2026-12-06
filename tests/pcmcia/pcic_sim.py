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
# Y un puente CardBus por PCI (TI PCI1250, el del HP OmniBook 4100): su
# espacio de configuración (la BIOS PCI simulada), los registros del zócalo
# en su BAR0 (por encima de la RAM: modo «irreal» o INT 15h AH=87h) y sus
# ExCA, que son los del mismo modelo del 82365 (en el puerto del 44h).
#
# Uso: pcic_sim.py HSPPCM.SYS PCMBOOT.SYS PCMCIA.COM bootpcm.bin boot.bin [HSPRED.COM]
# (con HSPRED, también la tarjeta de red NE2000: la Accton EN2216)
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
#  Una tarjeta de red NE2000 PC Card de 16 bits: la Accton EN2216
# -----------------------------------------------------------------------------
MAC_EN = bytes.fromhex('0000E8123456')      # Accton (00:00:E8): en la memoria de atributos
MAC_PROM = bytes.fromhex('0000E8ABCDEF')    # (la de la PROM, distinta: así se ve cuál se usa)


def cis_en2216(irqmask=0xDEB8, lineas=5):
    """El CIS de una NE2000 PC Card como la Accton EN2216 (lo que lee pcnet_cs:
    VERS_1 «ACCTON» «EN2216-PCMCIA-ETHERNET», FUNCID red, el COR en 3F8h y
    las entradas 20h-23h con 32 puertos de 8/16 bits en 300h, 320h, 340h y
    360h, 5 líneas de dirección y la IRQ por máscara)."""
    c = b''
    c += tupla(0x01, [0x00, 0xFF])                               # DEVICE: ninguno
    c += tupla(0x15, [0x04, 0x01] + list(b'ACCTON') + [0] + list(b'EN2216-PCMCIA-ETHERNET') + [0, 0, 0, 0xFF])
    c += tupla(0x21, [0x06, 0x00])                               # FUNCID: red
    c += tupla(0x1A, [0x01, 0x23, 0xF8, 0x03, 0x01])             # CONFIG: COR en 3F8h
    io = 0x60 | lineas | 0x80
    c += tupla(0x1B, [0xE0, 0x01, 0x19, 0x01, 0x55, io, 0x60, 0x00, 0x03, 0x1F,
                      0x30, irqmask & 0xFF, irqmask >> 8])       # 20h, por omisión
    for i, base in ((0x21, 0x320), (0x22, 0x340), (0x23, 0x360)):
        c += tupla(0x1B, [i, 0x08, io, 0x60, base & 0xFF, base >> 8, 0x1F])
    c += bytes([0xFF])
    return c


class TarjetaRed:
    """La NE2000 (DP8390) de la tarjeta: registros de las páginas 0 y 1, la
    memoria de 16 KB (4000h-7FFFh; en la de 8 bits, 8 KB en 2000h-3FFFh), la
    PROM, el DMA remoto, el envío, el anillo de recepción y la interrupción
    (IREQ, por nivel) que el PCIC lleva a la IRQ de su registro 03h."""

    def __init__(self, vm, cis=None, mac_atrib=MAC_EN, mac_prom=MAC_PROM, ocho=False, contesta=True):
        self.vm = vm
        self.cis = cis if cis is not None else cis_en2216()
        self.mac_atrib = mac_atrib
        self.mac_prom = mac_prom
        self.ocho = ocho                # una NE1000 de 8 bits de verdad
        self.contesta = contesta
        self.listo_ms = 30
        self.voltios = (50,)
        self.pcic = None
        self.ranura = 0
        self.linea = None               # la IRQ que tiene levantada
        self.enviadas = []
        self.cor = 0
        self.reinicia()

    def reinicia(self):
        self.cor = 0
        self.cr = 0x21
        self.isr = 0x80
        self.imr = 0
        self.dcr = 0
        self.rcr = 0
        self.tcr = 0
        self.pstart, self.pstop, self.bnry, self.tpsr = 0x46, 0x80, 0x46, 0x40
        self.tbcr = 0
        self.rsar = 0
        self.rbcr = 0
        self.par = bytearray(6)
        self.curr = 0x47
        self.mar = bytearray(8)
        self.mem = bytearray(0x8000)
        prom = bytearray(32)
        if self.ocho:
            prom[0:6] = self.mac_prom
            prom[14] = prom[15] = 0x42
        else:
            for i, b in enumerate(self.mac_prom):
                prom[2 * i] = prom[2 * i + 1] = b
            prom[28:32] = b'\x57' * 4
        self.mem[0:32] = prom
        self.irq()

    def io_modo(self):
        return (self.cor & 0x3F) != 0

    def atrib(self, a, v=None):
        if a & 1:
            return 0xFF
        if a == 0x3F8:
            if v is None:
                return self.cor
            self.cor = v
            self.vm.marca('COR=%02X' % v)
            self.irq()
            return None
        if v is not None:
            self.vm.aviso('escritura en la memoria de atributos fuera del COR (%Xh)' % a)
            return None
        if 0xFF0 <= a < 0xFFC and self.mac_atrib:
            return self.mac_atrib[(a - 0xFF0) // 2]
        i = a // 2
        return self.cis[i] if i < len(self.cis) else 0xFF

    # ---- la interrupción ----
    def irq(self):
        on = bool(self.isr & self.imr & 0x7F) and self.io_modo()
        n = None
        if self.pcic is not None:
            r3 = self.pcic.r[self.ranura][3]
            if r3 & 0x0F and r3 & 0x20:
                n = r3 & 0x0F
                if n not in self.pcic.cables:
                    n = None
        if self.linea is not None and (n != self.linea or not on):
            self.vm.irq_line(self.linea, 0)
            self.linea = None
        if on and n is not None and self.linea is None:
            self.vm.irq_line(n, 1)
            self.linea = n

    # ---- la memoria de la tarjeta ----
    def _mem_ok(self, a):
        if a < 32:
            return True
        return (0x2000 <= a < 0x4000) if self.ocho else (0x4000 <= a < 0x8000)

    def _rd(self, a):
        a &= 0x7FFF
        return self.mem[a] if self._mem_ok(a) else 0xFF

    def _wr(self, a, b):
        a &= 0x7FFF
        if self._mem_ok(a) and a >= 32:
            self.mem[a] = b
        elif a >= 32:
            self.vm.aviso('DMA remoto fuera de la memoria de la tarjeta (%04Xh)' % a)

    def _dato(self, n, v):
        if (self.cr & 0x38) not in (0x08, 0x10):
            self.vm.aviso('dato sin DMA remoto en marcha')
            return 0xFFFF if v is None else None
        palabra = self.dcr & 1
        if n == 2 and not palabra:
            self.vm.aviso('acceso de 16 bits al dato en modo de 8 bits (DCR)')
        if n == 1 and palabra:
            self.vm.aviso('acceso de 8 bits al dato en modo de 16 bits (DCR)')
        if self.ocho and n == 2:
            self.vm.aviso('acceso de 16 bits a una NE1000 de 8 bits')
        r = 0
        for k in range(n):
            if self.rbcr == 0:
                self.vm.aviso('dato de más (el DMA remoto ya ha acabado)')
                break
            if v is None:
                r |= self._rd(self.rsar) << (8 * k)
            else:
                self._wr(self.rsar, (v >> (8 * k)) & 0xFF)
            self.rsar = (self.rsar + 1) & 0xFFFF
            if self.rsar == self.pstop << 8:    # el DMA remoto da la vuelta al anillo
                self.rsar = self.pstart << 8
            self.rbcr -= 1
            if self.rbcr == 0:
                self.isr |= 0x40
                self.irq()
        return r if v is None else None

    # ---- envío y recepción ----
    def enviar(self):
        a = self.tpsr << 8
        t = bytes(self._rd(a + i) for i in range(self.tbcr))
        if not self.tcr & 0x06:         # (en bucle no sale nada)
            self.enviadas.append(t)
        self.cr &= ~0x04
        self.isr |= 0x02
        self.irq()

    def recibe(self, t):
        """Una trama del cable (sin CRC) -> True si cabe y se guarda."""
        if self.cr & 0x01 or not self.cr & 0x02 or self.rcr & 0x20:
            return False
        dst = t[:6]
        if not (dst == bytes(self.par) or (dst == b'\xff' * 6 and self.rcr & 0x04)
                or self.rcr & 0x10):
            return False
        if len(t) < 60:
            t = t + bytes(60 - len(t))
        n = len(t) + 4
        pags = (n + 4 + 255) // 256
        libres = (self.bnry - self.curr) % (self.pstop - self.pstart)
        if libres == 0:
            libres = self.pstop - self.pstart
        if pags >= libres:
            self.isr |= 0x10
            self.irq()
            return False
        sig = self.curr + pags
        if sig >= self.pstop:
            sig -= self.pstop - self.pstart
        datos = bytes([0x01, sig, n & 0xFF, n >> 8]) + t + bytes(4)
        a = self.curr << 8
        for b in datos:
            self.mem[a] = b
            a += 1
            if a >= self.pstop << 8:
                a = self.pstart << 8
        self.curr = sig
        self.isr |= 0x01
        self.irq()
        return True

    # ---- los puertos (0-1Fh desde el principio de la ventana) ----
    def io(self, off, n, v=None):
        if not self.io_modo():
            self.vm.aviso('E/S a la tarjeta de red sin configurar (COR=0)')
            return 0xFF
        if not self.contesta:
            return 0xFF if v is None else None
        if 0x10 <= off < 0x18:
            return self._dato(n, v)
        if off == 0x1F:                 # reinicio: leer y escribir
            if v is None:
                self.cr = 0x21
                self.isr |= 0x80
                self.irq()
                return 0
            return None
        if off >= 0x10:
            return 0xFF if v is None else None
        if n != 1:
            self.vm.aviso('acceso de 16 bits a un registro del DP8390 (%02Xh)' % off)
        pag = self.cr >> 6
        if off == 0:
            if v is None:
                return self.cr
            self.cr = v & ~0x04
            if (v & 0x38) in (0x08, 0x10) and self.rbcr == 0:
                self.isr |= 0x40
                self.irq()
            if v & 0x04 and not v & 0x01:
                self.enviar()
            return None
        if pag == 1:
            if 1 <= off <= 6:
                if v is None:
                    return self.par[off - 1]
                self.par[off - 1] = v
            elif off == 7:
                if v is None:
                    return self.curr
                self.curr = v
            else:
                if v is None:
                    return self.mar[off - 8]
                self.mar[off - 8] = v
            return None
        if v is None:
            if off == 3:
                return self.bnry
            if off == 7:
                return self.isr
            if off == 4:
                return 0x01             # TSR: enviada
            return 0x00
        if off == 1:
            self.pstart = v
        elif off == 2:
            self.pstop = v
        elif off == 3:
            self.bnry = v
        elif off == 4:
            self.tpsr = v
        elif off == 5:
            self.tbcr = (self.tbcr & 0xFF00) | v
        elif off == 6:
            self.tbcr = (self.tbcr & 0xFF) | v << 8
        elif off == 7:
            self.isr &= ~v
            self.irq()
        elif off == 8:
            self.rsar = (self.rsar & 0xFF00) | v
        elif off == 9:
            self.rsar = (self.rsar & 0xFF) | v << 8
        elif off == 0x0A:
            self.rbcr = (self.rbcr & 0xFF00) | v
        elif off == 0x0B:
            self.rbcr = (self.rbcr & 0xFF) | v << 8
        elif off == 0x0C:
            self.rcr = v
        elif off == 0x0D:
            self.tcr = v
        elif off == 0x0E:
            self.dcr = v
        elif off == 0x0F:
            self.imr = v
            self.irq()
        return None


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
        self.cables = {3, 4, 5, 7, 9, 10, 11, 12, 14, 15}   # las IRQ cableadas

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
            if t and hasattr(t, 'irq'):
                t.irq()

    # ---- meter y sacar ----
    def meter(self, s, t):
        t.pcic, t.ranura = self, s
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
                x = t.io(port - ini, n, v)
                return 'hecho' if v is not None else x
        return None


# -----------------------------------------------------------------------------
#  Un puente CardBus por PCI: el TI PCI1250 (104C:AC16) del HP OmniBook 4100
# -----------------------------------------------------------------------------
# El espacio de configuración de 00:04.0 tal como lo deja su BIOS (EQUIPO01,
# PCI\00_04_0.BIN): orden 0007h, sin BAR0, buses 0/0/0, sin IRQ (FFh),
# control del puente 03C0h, 44h = 03E1h (los ExCA ya en 3E0h), 92h = 66h
# (IRQ todas en serie), 93h = 61h (la IREQ de las tarjetas a PCI).
CFG_OMNIBOOK = bytes.fromhex(
    '4c1016ac07001002020007060840820000000000a00000020000002000000000'
    '00000000000000000000000000000000000000000000000000000000ff01c003'
    '3c100200e1030000000000000000000000000000000000000000000000000000'
    '0000000000000000000000000000000000000000000000000000000000000000'
    '6090440800000000000001817529cbfec0026661000000000000000000000000'
    '0100217e00008000').ljust(256, b'\0')
# lo mismo, con una BIOS que no deja nada: sin orden, sin 44h, el reinicio
# de CardBus puesto, las IRQ de 16 bits a PCI y el modo «solo PCI» (92h)
CFG_PELADO = bytearray(CFG_OMNIBOOK)
CFG_PELADO[0x04:0x06] = b'\0\0'
CFG_PELADO[0x3E:0x40] = struct.pack('<H', 0x0340)
CFG_PELADO[0x44:0x48] = struct.pack('<I', 1)
CFG_PELADO[0x92] = 0x60
CFG_PELADO = bytes(CFG_PELADO)
E820_OMNIBOOK = [(0, 0x9F800, 1), (0x9F800, 0x800, 2), (0xF0000, 0x10000, 2), (0x100000, 0x3FE8800, 1),
                 (0x40E8800, 0x7400, 3), (0x40EFC00, 0x10000, 4), (0x40FFC00, 0x5F00400, 1), (0xFFFF0000, 0x10000, 2)]
CB_IRQ = {3, 4, 5, 7, 9, 10, 11, 12, 14, 15}


class TarjetaCB32:
    """Una tarjeta CardBus de 32 bits (una Wi-Fi): el puente la reconoce
    (estado del zócalo, bit 5) y en DOS no se enciende."""
    cardbus = True
    voltios = (33,)

    def __init__(self, vm):
        self.vm = vm

    def reinicia(self):
        pass

    def io_modo(self):
        return False

    def atrib(self, a, v=None):
        self.vm.aviso('memoria de atributos de una tarjeta CardBus')
        return 0xFF

    def io(self, off, n, v=None):
        self.vm.aviso('E/S a una tarjeta CardBus')
        return 0xFF


class OtroPCI:
    """Otra función PCI (cabecera 0) con una BAR de memoria."""
    def __init__(self, bar, vid=0x00048086):
        self.cfg = [bytearray(256)]
        struct.pack_into('<I', self.cfg[0], 0, vid)
        struct.pack_into('<I', self.cfg[0], 0x08, 0x03000001)
        struct.pack_into('<I', self.cfg[0], 0x10, bar)

    def cfg_rd(self, fn, reg, n):
        return int.from_bytes(self.cfg[fn][reg:reg + n], 'little')

    def cfg_wr(self, fn, reg, n, v):
        pass

    def mmio(self, addr, n, v=None):
        return None


class PuenteCB(PCIC):
    """El TI PCI1250: dos funciones (00:04.0 y 00:04.1), una ranura cada una.
    Los ExCA son los del 82365 de PCIC (r, las ventanas, las tarjetas), que
    contestan en el puerto del registro 44h (compartido por las dos
    funciones; la 1 en el índice 40h) y en la memoria, BAR0 + 800h (con las
    páginas altas de las ventanas, 40h-44h). Los registros del zócalo, en
    BAR0. La corriente la dan a la par el control del zócalo (10h: Vcc en
    los bits 6-4) y el 02h de los ExCA (bits 4-3: 10 = 5 V, 11 = 3,3 V).
    Las IRQ de las tarjetas de 16 bits solo salen por ISA si el puente las
    manda allí (3Eh bit 7), el modo de 92h no es «solo PCI» y 93h no las
    lleva a PCI (bit 6). La memoria y la E/S de las ventanas, solo con la
    orden PCI (bits 1 y 0)."""
    BDF = (0x0020, 0x0021)

    def __init__(self, vm, cfg=CFG_OMNIBOOK, sin_legacy=False, auto_vs=True, bar_muda=False):
        super().__init__(vm, '82365b', 2, False, 0)
        for s in range(4):
            self.r[s][0] = 0x84
        self.cfg = [bytearray(cfg), bytearray(cfg)]
        self.cfg[1][0x3D] = 2
        self.sin_legacy = sin_legacy
        self.auto_vs = auto_vs
        self.bar_muda = bar_muda
        self.ctl = [0, 0]
        self.evento = [0, 0]
        self.mascara = [0, 0]
        self.vs = [False, False]        # tensiones de la tarjeta ya miradas
        self.pag = [bytearray(5), bytearray(5)]
        self.n87 = 0
        self.mmio_n = 0

    # el puerto de los ExCA: el del registro 44h (si no, ninguno)
    @property
    def base(self):
        v = struct.unpack_from('<I', self.cfg[0], 0x44)[0] & 0xFFFE
        return v if v else 0x10000

    @base.setter
    def base(self, v):
        pass

    @property
    def cables(self):
        ok = all(struct.unpack_from('<H', c, 0x3E)[0] & 0x80 and c[0x92] & 0x06 and not c[0x93] & 0x40
                 for c in self.cfg)
        return self._cables if ok else set()

    @cables.setter
    def cables(self, v):
        self._cables = set(v)

    # ---- PCI ----
    def cfg_rd(self, fn, reg, n):
        return int.from_bytes(self.cfg[fn][reg:reg + n], 'little')

    def cfg_wr(self, fn, reg, n, v):
        for i in range(n):
            a, b = reg + i, (v >> (8 * i)) & 0xFF
            if a < 4 or 8 <= a < 0x0C or a == 0x0E or a == 0x3D:
                continue
            if a == 0x10:
                b = 0
            elif a == 0x11:
                b &= 0xF0
            if 0x44 <= a < 0x48:
                if self.sin_legacy:
                    continue
                if a == 0x44:
                    b |= 1
                for c in self.cfg:          # (de las dos funciones)
                    c[a] = b
                continue
            self.cfg[fn][a] = b

    def bar(self, fn):
        if not self.cfg[fn][4] & 0x02 or self.bar_muda:
            return None
        return struct.unpack_from('<I', self.cfg[fn], 0x10)[0] & 0xFFFFF000 or None

    # ---- el zócalo ----
    def zestado(self, s):
        t = self.tarjetas[s]
        v = 0x30000000
        if t is None:
            return v | 0x06
        if getattr(t, 'cardbus', False):
            v |= 0x20 | 0x800
        else:
            v |= 0x10
            if self.vs[s]:
                v |= (0x400 if 50 in t.voltios else 0) | (0x800 if 33 in t.voltios else 0)
        if self.voltios[s]:
            v |= 0x08
        return v

    def tension(self, s, vcc):
        t = self.tarjetas[s]
        if vcc and t is not None:
            if getattr(t, 'cardbus', False):
                self.vm.aviso('una tarjeta CardBus encendida como de 16 bits')
            elif vcc not in t.voltios:
                self.vm.aviso('la tarjeta, a una tensión que no admite (%d)' % vcc)
        if self.voltios[s] and vcc and vcc != self.voltios[s]:
            self.vm.aviso('cambio de tensión con la tarjeta encendida')
        if not vcc:
            self.voltios[s] = 0
            self.suelta[s] = None
            if t:
                t.reinicia()
        else:
            self.voltios[s] = vcc
        self.ctl[s] = (self.ctl[s] & ~0x70) | {50: 0x20, 33: 0x30}.get(vcc, 0)
        self.r[s][2] = (self.r[s][2] & ~0x18) | {50: 0x10, 33: 0x18}.get(vcc, 0)

    def wr(self, s, reg, v):
        if reg == 0x02:
            self.r[s][2] = v
            if v & 0x03:
                self.vm.aviso('Vpp encendida (no hace falta para un disco)')
            self.tension(s, {0x10: 50, 0x18: 33}.get(v & 0x18, 0))
            return
        super().wr(s, reg, v)

    def lista(self, s):
        if self.cfg[s][0x3E] & 0x40:
            return False                    # el reinicio de CardBus, puesto
        return super().lista(s)

    def meter(self, s, t):
        super().meter(s, t)
        self.vs[s] = self.auto_vs
        self.evento[s] |= 0x06

    def sacar(self, s):
        super().sacar(s)
        self.vs[s] = False
        self.evento[s] |= 0x06
        self.tension(s, 0)

    def mem(self, addr, n, v=None):
        if not all(c[4] & 0x02 for c in self.cfg):
            return None if v is not None else 0xFF
        for s in range(2):
            if any(self.pag[s]) and self.r[s][6] & 0x1F:
                self.vm.aviso('ventana de memoria con la página alta (40h-44h) puesta')
        return super().mem(addr, n, v)

    def io_tarjeta(self, port, n, v=None):
        if not all(c[4] & 0x01 for c in self.cfg):
            return None
        return super().io_tarjeta(port, n, v)

    def mmio(self, addr, n, v=None):
        for s in range(2):
            b = self.bar(s)
            if b is None or not b <= addr < b + 0x1000:
                continue
            self.mmio_n += 1
            off = addr - b
            if off >= 0x800:
                x = 0
                for i in range(n):
                    reg = off - 0x800 + i
                    if reg < 0x40:
                        if v is None:
                            x |= self.rd(s, reg) << (8 * i)
                        else:
                            self.wr(s, reg, (v >> (8 * i)) & 0xFF)
                    elif reg < 0x45:
                        if v is None:
                            x |= self.pag[s][reg - 0x40] << (8 * i)
                        else:
                            self.pag[s][reg - 0x40] = (v >> (8 * i)) & 0xFF
                return x if v is None else 'hecho'
            if n != 4 or off & 3:
                self.vm.aviso('registro del zócalo con un acceso de %d octetos' % n)
            if off == 0x00:
                if v is None:
                    return self.evento[s]
                self.evento[s] &= ~v
            elif off == 0x04:
                if v is None:
                    return self.mascara[s]
                self.mascara[s] = v
            elif off == 0x08:
                if v is None:
                    return self.zestado(s)
            elif off == 0x0C:
                if v is not None and v & 0x4000:
                    self.vs[s] = self.tarjetas[s] is not None
            elif off == 0x10:
                if v is None:
                    return self.ctl[s]
                if v & 0x07:
                    self.vm.aviso('Vpp por el control del zócalo')
                self.tension(s, {0x20: 50, 0x30: 33}.get(v & 0x70, 0))
            elif v is None:
                return 0
            return 'hecho' if v is not None else 0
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
        self.pcmboot_info = None
        self.ocupado_io = {}        # puertos de otro aparato (no FFh)
        self.ocupado_mem = set()    # páginas de 4 KB con ROM o memoria
        self.arranque = 3           # INT 21h AX=3305h: C:
        self.wmem(0x413, struct.pack('<H', 640))
        self.wmem(0x50300, bytes.fromhex('cd2f e6e4'))       # INT 2Fh
        self.wmem(0x50600, bytes.fromhex('cd13 e6e4'))       # INT 13h
        self.wmem(0x475, bytes([1]))
        self.chip = None
        self.pci = None             # sin BIOS PCI (o {bdf: (id, IRQ)})
        self.pcidev = {}            # bdf -> (objeto con cfg_rd/cfg_wr, función)
        self.e820 = None            # INT 15h E820h: [(base, largo, tipo)]
        self.e801 = None            # INT 15h E801h: (KB 1-16 MB, bloques de 64 KB)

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
            elif ax == 0xE820 and self.e820 and (r[R['dx']] & 0xFFFFFFFF) == 0x534D4150:
                i = r[R['bx']] & 0xFFFFFFFF
                base, largo, tipo = self.e820[i]
                es = self.seg(s, 'es')
                self.wmem(es * 16 + (r[R['di']] & 0xFFFF), struct.pack('<QQI', base, largo, tipo))
                r[R['ax']] = 0x534D4150
                setr('ax', 0x4150)
                r[R['cx']] = 20
                r[R['bx']] = i + 1 if i + 1 < len(self.e820) else 0
                cf(0)
            elif ax == 0xE801 and self.e801:
                setr('ax', self.e801[0])
                setr('bx', self.e801[1])
                setr('cx', self.e801[0])
                setr('dx', self.e801[1])
                cf(0)
            elif ah == 0x87:
                # copiar CX palabras (descriptores en ES:SI: origen +10h, destino +18h)
                es = self.seg(s, 'es')
                g = self.rmem(es * 16 + (r[R['si']] & 0xFFFF), 48)

                def base(d):
                    return g[d + 2] | g[d + 3] << 8 | g[d + 4] << 16 | g[d + 7] << 24
                src, dst, n = base(0x10), base(0x18), cx * 2
                if self.pcic and hasattr(self.pcic, 'n87'):
                    self.pcic.n87 += 1
                datos = self.mmio_lee(src, n)
                self.mmio_escribe(dst, datos)
                setr('ax', 0)
                cf(0)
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
        if n == 0x1A and ah == 0xB1:
            # una BIOS PCI mínima: self.pci = {bdf: (fabricante:modelo, IRQ)}
            if self.pci is None:
                setr('ax', 0x8100 | al)
                cf(1)
                return None
            di = r[R['di']] & 0xFFFF
            cf(0)
            setr('ax', al)
            if al == 0x01:
                r[R['dx']] = 0x20494350
                setr('bx', 0x0210)
                setr('cx', 0)
            elif al in (0x02, 0x03):
                setr('ax', 0x8600 | al)
                cf(1)
            elif al in (0x08, 0x09, 0x0A) and bx in self.pcidev:
                o, fn = self.pcidev[bx]
                v = o.cfg_rd(fn, di, {8: 1, 9: 2, 0x0A: 4}[al])
                if al == 0x0A:
                    r[R['cx']] = v
                else:
                    setr('cx', v)
            elif al in (0x0B, 0x0C, 0x0D):
                if bx in self.pcidev:
                    o, fn = self.pcidev[bx]
                    n = {0x0B: 1, 0x0C: 2, 0x0D: 4}[al]
                    o.cfg_wr(fn, di, n, r[R['cx']] & ((1 << (8 * n)) - 1))
            elif al in (0x08, 0x09, 0x0A):
                d = self.pci.get(bx)
                if d is None:
                    v = 0xFFFFFFFF
                elif di == 0:
                    v = d[0]
                elif di == 0x3C:
                    v = d[1]
                else:
                    v = 0
                if al == 0x0A:
                    r[R['cx']] = v
                else:
                    setr('cx', v & (0xFF if al == 8 else 0xFFFF))
            return None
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
                if self.pcmboot_info is not None:     # ES:DI = su información
                    self.wmem(0x98000, self.pcmboot_info)
                    self.set_seg(s, 'es', 0x9800)
                    r[R['di']] = r[R['di']] & ~0xFFFF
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
                if port == 0xE3:    # el receptor de la prueba (packet driver)
                    r = self.regs()
                    s = self.sregs()
                    if r[0] & 0xFFFF == 0:
                        self.rx_len = r[Y.ROFF['cx']] & 0xFFFF
                        self.set_seg(s, 'es', 0x5000)
                        Y.fcntl.ioctl(self.vcpu, Y.KVM_SET_SREGS, bytes(s))
                        r[Y.ROFF['di']] = (r[Y.ROFF['di']] & ~0xFFFF) | 0x1000
                        self.set_regs(r)
                    else:
                        a = self.seg(s, 'ds') * 16 + (r[Y.ROFF['si']] & 0xFFFF)
                        self.recibidas.append(self.rmem(a, r[Y.ROFF['cx']] & 0xFFFF))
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
                if addr >= Y.MEM:
                    x = self.mmio_alto(addr, ln, v)
                    if not wr:
                        run[40:40 + ln] = ((0xFFFFFFFF if x is None else x) & ((1 << (8 * ln)) - 1)).to_bytes(ln, 'little')
                    continue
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

    # ---- la memoria por encima de la RAM (las BAR de los puentes) ----
    def mmio_alto(self, addr, n, v=None):
        for o, fn in list(self.pcidev.values()):
            x = o.mmio(addr, n, v)
            if x is not None:
                return x if v is None else None
        if v is not None:
            self.aviso('escritura en %08Xh, donde no hay nada' % addr)
        return None

    def mmio_lee(self, a, n):
        if a + n <= Y.MEM:
            return bytes(self.rmem(a, n))
        out = b''
        for i in range(0, n, 4):
            x = self.mmio_alto(a + i, 4)
            out += (0xFFFFFFFF if x is None else x).to_bytes(4, 'little')
        return out[:n]

    def mmio_escribe(self, a, d):
        if a + len(d) <= Y.MEM:
            self.wmem(a, d)
            return
        for i in range(0, len(d), 4):
            self.mmio_alto(a + i, 4, int.from_bytes(d[i:i + 4].ljust(4, b'\0'), 'little'))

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
    # (auditoría 02/12/2026) AL=03h o más no es de HSPPCM: al manejador de
    # antes, con AX como estaba (antes hacía lo de AL=02h y ponía AX a 0 o 1)
    g, c, es = vm.int2f(0xDD07)
    comprueba(g['ax'] == 0xDD07, 'INT 2Fh AX=DD07h: no es suya, sigue al de antes (AX=%04X)' % g['ax'])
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
    comprueba(kb == 632 and seg13 == kb * 64 and vm.rmem(0x475, 1)[0] == 2,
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
    # (auditoría 02/12/2026) una CF de 4 MB con 0 cabezas en la BPB: la
    # geometría de omisión (255 x 63) no llega a un cilindro; AH=08h tiene que
    # decir 1 (antes, 0 cilindros: decía 1024)
    vm = nueva_vm('pd6722')
    f4, tgt4 = imagen_mbr(4, mbr_codigo=bytes.fromhex('e6e0f4ebfd'))
    i4 = carga_img(f4)
    i4[63 * 512 + 0x1A:63 * 512 + 0x1C] = b'\0\0'
    vm.pcic.meter(0, Tarjeta(vm, i4))
    m = arranca(vm, flop)
    g, c = vm.int13v(0x0800)
    cil = (g['cx'] >> 8) | ((g['cx'] & 0xC0) << 2)
    comprueba(m == 0xE0 and c == 0 and cil + 1 == 1 and g['dx'] >> 8 == 254 and g['cx'] & 0x3F == 63,
              'una CF de 4 MB sin cabezas en la BPB: AH=08h, 255 x 63 y 1 cilindro (dice %d)' % (cil + 1))


# -----------------------------------------------------------------------------
#  La tarjeta de red: HSPPCM la configura y HSPRED la usa (lo del Armada)
# -----------------------------------------------------------------------------
def trama(dst, src, tipo, n):
    return dst + src + struct.pack('>H', tipo) + bytes((i * 7 + n) & 0xFF for i in range(n - 14))


def ranura_info(vm):
    """INT 2Fh AX=DD00h -> la ranura de red (R_* de lib/pcic_def.inc) o None."""
    r, c, es = vm.int2f(0xDD00)
    if r['bx'] != 0x4850:
        return None
    base = es * 16 + r['di']
    nran = vm.rmem(base + 11, 1)[0]
    ran, rtam = struct.unpack('<HH', vm.rmem(base + 18, 4))
    for i in range(nran):
        a = es * 16 + ran + i * rtam
        d = vm.rmem(a, rtam)
        if d[0] == 6:
            return dict(io=struct.unpack_from('<H', d, 8)[0], irq=d[366], ancho=d[367],
                        mac=bytes(d[368:374]), nombre=d[374:398].split(b'\0')[0], num=d[25])
    return None


def reloj_en_marcha(vm):
    """La IRQ 0 (el reloj de tests/yukon_sim.py, que cuenta en 0:46Ch), sin
    máscara: HSPRED espera tics al poner la tarjeta en marcha."""
    vm.wmem(0x50700, bytes.fromhex('e421 24fe e621 e6e4'))
    vm.set_state(0x5000, 0x0700, 0x5000, 0xFF00)
    vm.go({0xE4})


def espera_tramas(vm, n, plazo=3.0):
    import time
    t0 = time.time()
    while len(vm.recibidas) < n and time.time() - t0 < plazo:
        vm.espera(5)


def hspred_en_marcha(vm, red, nic, mac, nombre, irq, ocho=False, sondeo=False, ranura=1, io=0x300):
    """HSPRED con la tarjeta que dejó HSPPCM: envía, recibe, /INFO."""
    reloj_en_marcha(vm)
    reloj = vm.rmem(8 * 4, 4)
    fin, txt = vm.programa(red, '', seg=0x3000)
    comprueba(fin == 'residente', 'HSPRED se queda residente (%s)' % fin)
    if fin != 'residente':
        print(txt)
        return
    macs = ':'.join('%02X' % b for b in mac)
    linea = 'Tarjeta NE2000 PCMCIA (%s), MAC %s, IRQ %s' % (nombre, macs, irq if irq else 'ninguna (por sondeo)')
    comprueba(linea in txt, 'HSPRED la toma de HSPPCM: «%s»' % linea)
    comprueba(nic.par == bytearray(mac), 'la MAC, en los registros PAR de la tarjeta')
    comprueba(nic.dcr == (0x48 if ocho else 0x49), 'DCR %02Xh: %s' % (nic.dcr, '8 bits' if ocho else '16 bits'))
    comprueba(nic.imr == 0x15 and nic.cr & 0x03 == 0x02 and nic.tcr == 0 and nic.rcr == 0x04,
              'en marcha: IMR 15h, CR en marcha, TCR normal, RCR con difusión')
    if ocho:
        comprueba(nic.pstart == 0x26 and nic.pstop == 0x40 and nic.tpsr == 0x20,
                  'NE1000: el anillo en 26h-40h y el envío en 20h (su memoria de 8 KB)')
    else:
        comprueba(nic.pstart == 0x46 and nic.pstop == 0x80, 'el anillo en 46h-80h')
    if sondeo:
        comprueba(vm.rmem(8 * 4, 4) != reloj, 'sin IRQ: se engancha al reloj (INT 08h)')
    r, cf = vm.pkt(ax=0x0201, bx=0xFFFF, cx=0, dx=0, si=0, di=0x0100, ds=0x5000, es=0x5000)
    h = r['ax']
    comprueba(cf == 0, 'access_type (todos los tipos)')
    vm.wmem(0x52000, bytes(16))
    r, cf = vm.pkt(ax=0x0600, bx=h, cx=6, di=0x2000)
    comprueba(cf == 0 and vm.rmem(0x52000, 6) == mac, 'get_address da la MAC')
    arp = trama(b'\xff' * 6, mac, 0x0806, 42)
    vm.wmem(0x53000, arp)
    r, cf = vm.pkt(ax=0x0400, cx=len(arp), si=0x3000)
    comprueba(cf == 0 and nic.enviadas and nic.enviadas[-1] == arp + bytes(18),
              'send_pkt: la trama sale, rellena a 60 octetos')
    bien = True
    for i in range(12):
        t = trama(b'\x02\x00\x00\x00\x00\x01', mac, 0x0800, 61 + i * 121)
        vm.wmem(0x53000, t)
        r, cf = vm.pkt(ax=0x0400, cx=len(t), si=0x3000)
        if cf or nic.enviadas[-1] != t + bytes(len(t) & 1):
            bien = False
    comprueba(bien, '12 envíos más, de longitud par e impar (la impar sale con un octeto más)')
    esperadas = []
    for i in range(36):
        dst = mac if i % 3 else b'\xff' * 6
        t = trama(dst, b'\x02\x00\x00\x00\x00\x02', 0x0800, [60, 64, 591, 1514, 101][i % 5])
        if nic.recibe(t):
            esperadas.append(t)
        if i % 3 == 2 or i < 6:
            espera_tramas(vm, len(esperadas))
    espera_tramas(vm, len(esperadas))
    comprueba(len(esperadas) == 36 and vm.recibidas == esperadas,
              'recepción: %d de 36 tramas entregadas enteras y en orden (el anillo da la vuelta)'
              % len(vm.recibidas))
    n = len(vm.recibidas)
    nic.recibe(trama(b'\x02\x00\x00\x00\x00\x09', b'\x02\x00\x00\x00\x00\x02', 0x0800, 80))
    t = trama(mac, b'\x02\x00\x00\x00\x00\x02', 0x0806, 60)
    nic.recibe(t)
    espera_tramas(vm, n + 1)
    comprueba(len(vm.recibidas) == n + 1 and vm.recibidas[-1] == t,
              'una trama para otro no llega a la tarjeta; la siguiente sí se entrega')
    fin, info = vm.programa(red, '/INFO', seg=0x7000)
    comprueba('Bus:             PCMCIA (HSPPCM, ranura %d)' % ranura in info and
              'Puertos:         %04Xh, %d bits' % (io, 8 if ocho else 16) in info,
              '/INFO: el bus PCMCIA, la ranura, los puertos y el ancho')
    if sondeo:
        comprueba('sin IRQ: se mira la tarjeta en cada tic del reloj' in info, '/INFO: sin IRQ, por sondeo')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    vm.pkt(ax=0x0300, bx=h)         # release_type


def prueba_red(sys_, com, red):
    f, tgt = imagen_mbr(32)
    print('-- la tarjeta de red: Accton EN2216 (NE2000 PC Card) en un CL-PD6722 --')
    vm = nueva_vm('pd6722')
    nic = TarjetaRed(vm)
    vm.pcic.meter(0, nic)
    r, txt, gancho = init_drv(vm, sys_)
    comprueba(r[0x0D] == 1 and gancho, 'HSPPCM se carga (sin disco por ahora) y engancha INT 2Fh')
    comprueba('"ACCTON EN2216-PCMCIA-ETHERNET"' in txt and 'función 06h' in txt, 'el CIS: VERS_1 y FUNCID red')
    comprueba('Ranura 1: red NE2000 (Accton EN2216): configuración 20h (COR 60h en 03F8h), '
              'E/S 0300h-031Fh, 16 bits.' in txt,
              'la configuración 20h, el COR (con la IRQ por nivel) en 3F8h, 300h-31Fh de 16 bits')
    comprueba('Ranura 1: IRQ 10, MAC 00:00:E8:12:34:56 (de la memoria de atributos).' in txt,
              'la IRQ 10 (la primera libre que llega) y la MAC de los atributos (0FF0h)')
    comprueba('PCMCIA: red NE2000 (Accton EN2216) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
              'la línea para Carlos: «red NE2000 en E/S 0300h, IRQ 10»')
    p = vm.pcic.r[0]
    comprueba(p[3] == 0x6A and p[6] == 0x40 and p[7] & 0x0F == 0x02 and
              p[8] | p[9] << 8 == 0x300 and p[10] | p[11] << 8 == 0x31F,
              'PCIC: IRQ 10 y tarjeta de E/S (03h = 6Ah), ventana 0 en 300h-31Fh, 16 bits por IOIS16')
    comprueba(nic.cor == 0x60, 'el COR: entrada 20h con la interrupción por nivel (60h)')
    comprueba(vm.rmem(0x72 * 4, 4) == struct.pack('<HH', 0x920, Y.STUB), 'el vector de la IRQ 10, como estaba tras la prueba')
    info = ranura_info(vm)
    comprueba(info and info['io'] == 0x300 and info['irq'] == 10 and info['ancho'] == 16 and
              info['mac'] == MAC_EN and info['nombre'] == b'Accton EN2216',
              'INT 2Fh AX=DD00h: la ranura RE_RED con E/S, IRQ, ancho, MAC y nombre (%s)' % info)
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('tarjeta de red NE2000 lista (para HSPRED), Accton EN2216, E/S 0300h, IRQ 10' in out,
              'PCMCIA la enseña: «tarjeta de red NE2000 lista..., E/S 0300h, IRQ 10»')
    hspred_en_marcha(vm, red, nic, MAC_EN, 'Accton EN2216', 10)
    fin, txt = vm.programa(red, '/U', seg=0x7000)
    comprueba('HSPRED descargado' in txt and nic.imr == 0 and nic.cr & 0x01,
              'HSPRED /U: la tarjeta parada (CR STP, IMR 0)')

    print('-- red: la IRQ 10 la tiene una tarjeta PCI y la 11 no está cableada: la 9 --')
    vm = nueva_vm('pd6722')
    vm.pci = {0x0008: (0x12345678, 10)}
    vm.pcic.cables -= {11}
    nic = TarjetaRed(vm, mac_atrib=None)
    vm.pcic.meter(1, nic)
    r, txt, g = init_drv(vm, sys_)
    comprueba('Ranura 2: la IRQ 11 no llega (se prueba otra).' in txt and
              'Ranura 2: IRQ 9, MAC la de su PROM (la lee HSPRED).' in txt,
              'se salta la 10 (PCI), la 11 no llega y se queda la 9; sin MAC en los atributos')
    comprueba(vm.pcic.r[1][3] == 0x69, 'PCIC: IRQ 9 (03h = 69h)')
    hspred_en_marcha(vm, red, nic, MAC_PROM, 'Accton EN2216', 9, ranura=2)

    print('-- red: /IRQ:0 (sin IRQ): HSPRED por sondeo, desde el reloj --')
    vm = nueva_vm('pd6722')
    nic = TarjetaRed(vm)
    vm.pcic.meter(0, nic)
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /IRQ:0 /Q')
    comprueba('PCMCIA: red NE2000 (Accton EN2216) en E/S 0300h, IRQ ninguna (por sondeo); la usará HSPRED.' in txt
              and 'Ranura 1:' not in txt and vm.pcic.r[0][3] == 0x60,
              '/IRQ:0: sin IRQ en el PCIC (03h = 60h); /Q: solo las líneas finales')
    hspred_en_marcha(vm, red, nic, MAC_EN, 'Accton EN2216', 0, sondeo=True)

    print('-- red: una NE1000 de 8 bits (el CIS solo dice 8 bits) en un 82365SL, con una CF en la otra ranura --')
    vm = nueva_vm('82365b')
    f, tgt = imagen_mbr(32)
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    nic = TarjetaRed(vm, cis=cis_en2216(lineas=5).replace(bytes([0xE5]), bytes([0xA5])), ocho=True)
    vm.pcic.meter(1, nic)
    vm.ocupado_io[0x310] = 0x00     # otro aparato en 300h-31Fh
    r, txt, g = init_drv(vm, sys_, b'HSPPCM.SYS /P:340')
    comprueba(r[0x0D] == 1 and 'la tarjeta es la unidad X:' in txt and 'puertos 0340h' in txt,
              'la CF de la ranura 1 es la unidad X: (en 340h, /P:)')
    comprueba('E/S 0320h-033Fh, 8 bits.' in txt and vm.pcic.r[1][7] & 0x0F == 0x00,
              'la de red, en 320h (300h tiene a otro; 340h, la CF) y de 8 bits (07h = 00h)')
    comprueba('PCMCIA: red NE2000 (Accton EN2216) en E/S 0320h, IRQ 10' in txt, 'y su línea')
    reloj_en_marcha(vm)
    fin, t2 = vm.programa(red, '', seg=0x3000)
    comprueba(fin == 'residente' and 'Tarjeta NE2000 PCMCIA (Accton EN2216), MAC 00:00:E8:12:34:56, IRQ 10' in t2
              and nic.dcr == 0x48 and nic.pstart == 0x26, 'HSPRED: la NE1000 de 8 bits (DCR 48h, anillo 26h-40h)')
    if fin == 'residente':
        arp = trama(b'\xff' * 6, MAC_EN, 0x0806, 43)
        vm.wmem(0x53000, arp)
        vm.pkt(ax=0x0201, bx=0xFFFF, cx=0, dx=0, si=0, di=0x0100, ds=0x5000, es=0x5000)
        r, cf = vm.pkt(ax=0x0400, cx=len(arp), si=0x3000)
        t = trama(MAC_EN, b'\x02\x00\x00\x00\x00\x02', 0x0800, 591)
        nic.recibe(t)
        espera_tramas(vm, 1)
        comprueba(cf == 0 and nic.enviadas[-1] == arp + bytes(17) and vm.recibidas == [t],
                  'de 8 bits: envía (impar, rellena) y recibe')
        comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- red: arrancado desde la CF (PCMBOOT, ranura 1) y la de red en la ranura 2 --')
    vm = nueva_vm('pd6722')
    vm.pcmboot_falso = True
    inf = bytearray(32 + 2 * 368)               # (un PCMBOOT de antes: R_TAM 368)
    inf[0:6] = b'HPCM\x01\x01'
    struct.pack_into('<HHH', inf, 18, 32, 368, 0)
    inf[11] = 2
    inf[22] = 0                                 # el disco: la ranura 1
    inf[32 + 0] = 2                             # RE_LISTA
    inf[32 + 25] = 0
    inf[32 + 40:32 + 50] = b'SMART CF  '
    inf[32 + 368 + 25] = 1
    vm.pcmboot_info = bytes(inf)
    cf = Tarjeta(vm, carga_img(f))
    vm.pcic.meter(0, cf)
    vm.pcic.r[0][2] = 0xD0                      # (la encendió PCMBOOT)
    vm.pcic.r[0][3] = 0x60
    vm.pcic.suelta[0] = 0
    vm.pcic.voltios[0] = 50
    cf.cor = 0x01
    nic = TarjetaRed(vm)
    vm.pcic.meter(1, nic)
    ant = bytes(vm.pcic.r[0])
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and r[0x0E] | r[0x0F] << 8 > 0 and g,
              'se queda sin unidad (el disco es de PCMBOOT) y con INT 2Fh (%r)' % txt.replace('\r\n', ' | ')[-300:])
    comprueba('Ranura 1: el disco del sistema (PCMBOOT): no se toca.' in txt and
              'HSPPCM se queda' in txt and 'Ranura 2: red NE2000 (Accton EN2216)' in txt,
              'lo dice; la ranura 1 sin tocar, la de red en la 2')
    comprueba(bytes(vm.pcic.r[0]) == ant and cf.cor == 0x01 and not [o for o in cf.ordenes],
              'la ranura de PCMBOOT: sus registros, su COR y su disco, intactos')
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('PCMBOOT' in out and 'tarjeta de red NE2000 lista' in out,
              'PCMCIA: «arranque desde la tarjeta» y la de red en la otra ranura (%r)' % out[-300:])
    hspred_en_marcha(vm, red, nic, MAC_EN, 'Accton EN2216', 10, ranura=2)
    vm = nueva_vm('pd6722')
    vm.pcmboot_falso = True
    vm.pcmboot_info = bytes(inf)
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f)))
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and r[0x0E] | r[0x0F] << 8 == 0 and 'no hay tarjeta' in txt and not g,
              'con PCMBOOT y sin tarjeta de red, no se queda')

    print('-- red: la tarjeta no contesta --')
    vm = nueva_vm('pd6722')
    vm.pcic.meter(0, TarjetaRed(vm, contesta=False))
    r, txt, g = init_drv(vm, sys_)
    comprueba('Ranura 1: la tarjeta de red no contesta en sus puertos' in txt and vm.pcic.r[0][2] == 0
              and ranura_info(vm) is None, 'lo dice, la apaga y no la publica')
    reloj_en_marcha(vm)
    fin, t2 = vm.programa(red, '', seg=0x3000)
    comprueba(fin == 'fin' and 'No se ha encontrado ninguna tarjeta de red' in t2, 'HSPRED: sin tarjeta')


# -----------------------------------------------------------------------------
#  Los puentes CardBus (el TI PCI1250 del HP OmniBook 4100)
# -----------------------------------------------------------------------------
def vm_cb(cfg=CFG_OMNIBOOK, **kw):
    vm = VM()
    vm.pci = {}
    vm.e820 = E820_OMNIBOOK
    vm.pcic = PuenteCB(vm, cfg, **kw)
    for fn, bdf in enumerate(PuenteCB.BDF):
        vm.pcidev[bdf] = (vm.pcic, fn)
    return vm


def v86(vm, sys_, seg=SEG):
    """Hace que el programa cargado en seg vaya como en modo V86 (INT 15h AH=87h)."""
    i = sys_.find(b'CBV86')
    vm.wmem(seg * 16 + i + 5, b'\x01')


def cfgw(vm, fn, reg):
    return struct.unpack_from('<H', vm.pcic.cfg[fn], reg)[0]


def cfgd(vm, fn, reg):
    return struct.unpack_from('<I', vm.pcic.cfg[fn], reg)[0]


def prueba_cardbus(sys_, com, pb, bootpcm, red):
    print('-- CardBus: el TI PCI1250 del HP OmniBook 4100 (como lo deja su BIOS) y una CF --')
    vm = vm_cb()
    f, tgt = imagen_mbr(64)
    pon_archivos(tgt)
    img = carga_img(f)
    cf = Tarjeta(vm, img)
    vm.pcic.meter(0, cf)
    r, txt, gancho = init_drv(vm, sys_)
    lin = txt.replace('\r\n', ' | ')
    comprueba(r[0x0D] == 1 and gancho, 'HSPPCM se carga con una unidad (%r)' % lin[-160:])
    comprueba('Puente CardBus 00:04.0 TI PCI1250 (104C:AC16): orden 0007h, control 03C0h->0380h, TI 92h=66h, 93h=61h->01h, '
              'ExCA por 03E0h+00h, BAR0 0B000000h (puesta).' in txt,
              'la función 0: el puente, sin reinicio de CardBus, IRQ de 16 bits por ISA (93h), ExCA en 3E0h (de la BIOS), BAR0 (%r)'
              % [x for x in txt.split('\r\n') if '00:04.0' in x])
    comprueba('Puente CardBus 00:04.1 TI PCI1250 (104C:AC16)' in txt and 'ExCA por 03E0h+40h, BAR0 0B001000h (puesta).' in txt,
              'la función 1: la ranura B en el índice 40h y su BAR0 a continuación')
    comprueba('PCMCIA: puente CardBus TI PCI1250 (104C:AC16) (id. 84h) en 03E0h, 2 ranuras.' in txt,
              'la línea del controlador: «puente CardBus TI PCI1250 (104C:AC16)», 2 ranuras')
    comprueba(cfgd(vm, 0, 0x10) == 0x0B000000 and cfgd(vm, 1, 0x10) == 0x0B001000 and cfgw(vm, 0, 4) & 7 == 7,
              'BAR0 por encima de la memoria (160 MB por E820h): 0B000000h y 0B001000h, con la orden PCI')
    comprueba(cfgw(vm, 0, 0x3E) == 0x0380 and vm.pcic.cfg[0][0x93] == 0x01 and vm.pcic.cfg[0][0x92] == 0x66,
              'control del puente 0380h (ISA, sin CRST), 93h = 01h, 92h como estaba (66h: en serie)')
    comprueba(vm.pcic.mascara == [0, 0] and not any(vm.pcic.pag[0]), 'el zócalo sin interrupciones y las páginas altas a 0')
    comprueba('Ranura 1: tarjeta metida; encendida a 3,3 V, lista' in txt and vm.pcic.ctl[0] == 0x30 and
              vm.pcic.voltios[0] == 33 and vm.pcic.r[0][2] == 0xD8,
              'la CF (dice 3,3 V y 5 V en VS) a 3,3 V: control del zócalo 30h y 02h = D8h')
    comprueba('disco SMART CF 1GB PRUEBA, 64 MB (131072 sectores)' in txt and 'la tarjeta es la unidad X:' in txt,
              'el disco (IDENTIFY) y la unidad X:')
    comprueba('Ranura 2: vacía.' in txt and vm.pcic.ctl[1] == 0, 'la ranura 2 vacía, sin corriente')

    def leer(sec, n):
        e, h, d = lee(vm, sec, n)
        return d
    ent, bs = dir_raiz(leer)
    nombres = [e[0:11] for e in ent]
    comprueba(b'A\xa5O     TXT' in nombres, 'la raíz por el puente: AÑO.TXT')
    e = [x for x in ent if x[0:11] == b'A\xa5O     TXT'][0]
    clus = struct.unpack_from('<H', e, 26)[0]
    rsv, nf, raiz, spf, spc = struct.unpack_from('<H', bs, 0x0E)[0], bs[0x10], struct.unpack_from('<H', bs, 0x11)[0], \
        struct.unpack_from('<H', bs, 0x16)[0], bs[0x0D]
    s0 = rsv + nf * spf + raiz * 32 // 512 + (clus - 2) * spc
    est, hechos, d = lee(vm, s0, 1)
    comprueba(est == 0x0100 and d[:len(TEXTO_ANO)] == TEXTO_ANO, 'AÑO.TXT, con la ñ')
    nuevo = 'CardBus: «año», «niño», ¿qué tal? @ \\.\r\n'.encode('cp437')
    nuevo = nuevo[:len(TEXTO_ANO)].ljust(len(TEXTO_ANO), b'.')
    sec = bytearray(d)
    sec[:len(nuevo)] = nuevo
    est = escribe(vm, s0, bytes(sec[:512]))
    with open(f, 'wb') as o:
        o.write(cf.img)
    comprueba(est == 0x0100 and lee_archivo(tgt, 'AÑO.TXT') == nuevo,
              'escribir con la ñ por el puente, y mtools lo lee: %r' % lee_archivo(tgt, 'AÑO.TXT')[:30])
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    # PCMCIA.COM
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('PCMCIA: puente CardBus TI PCI1250 (104C:AC16) en 03E0h' in out and 'tarjeta de disco lista' in out,
              'PCMCIA: el puente y la tarjeta (%r)' % out.replace('\r\n', ' | ')[:120])
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x7000, args='/INFORME C:\\CB.TXT')
    inf = vm.archivos.get('C:\\CB.TXT', b'').decode('cp437')
    comprueba('Puente CardBus: función 00:04.0, BAR0 0B000000h (puesta por HSPPCM/PCMBOOT); zócalo: estado (08h) 30000C18h, control (10h) 00000030h' in inf,
              'el informe, por ranura: la función, la BAR0 y el zócalo ahora (%r)' % [x for x in inf.split('\r\n') if 'función 00' in x])
    comprueba('Puente CardBus 00:04.1 TI PCI1250 (104C:AC16), espacio de configuración PCI:' in inf and
              '      00: 4C 10 16 AC 07 00' in inf and '      40: 3C 10 02 00 E1 03' in inf and
              '0800: 60D86F84 -------- 010F0100' in inf,
              'el informe: el espacio de configuración de las dos funciones y los registros del zócalo y los ExCA')
    # en caliente: sacarla
    vm.pcic.sacar(0)
    m, est = media(vm)
    comprueba(m == 0xFF and vm.pcic.ctl[0] == 0 and vm.pcic.r[0][2] == 0, 'sacada: «cambiada» y la ranura sin corriente')
    # una CardBus de 32 bits en la ranura 2, y la CF en la 1 otra vez
    vm.pcic.meter(1, TarjetaCB32(vm))
    vm.pcic.meter(0, Tarjeta(vm, img))
    est, b = bpb(vm)
    comprueba(est == 0x0100 and vm.pcic.voltios[1] == 0 and vm.pcic.ctl[1] == 0,
              'metidas: la CF vuelve a ser la unidad; la CardBus de 32 bits, sin corriente')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- CardBus: al cargarse, una CardBus de 32 bits y una CF solo de 5 V --')
    vm = vm_cb()
    vm.pcic.meter(0, TarjetaCB32(vm))
    f2, tgt2 = imagen_mbr(32)
    vm.pcic.meter(1, Tarjeta(vm, carga_img(f2), voltios=(50,)))
    r, txt, g = init_drv(vm, sys_)
    comprueba('Ranura 1: tarjeta metida; tarjeta CardBus de 32 bits: la maneja Hispa-Pentium' in txt and vm.pcic.ctl[0] == 0,
              'la de 32 bits: «tarjeta CardBus de 32 bits: la maneja Hispa-Pentium», sin corriente')
    comprueba('Ranura 2: tarjeta metida; encendida a 5 V, lista' in txt and vm.pcic.ctl[1] == 0x20 and vm.pcic.r[1][2] == 0xD0
              and 'Ranura 2: disco' in txt,
              'la CF solo de 5 V (VS): a 5 V, control 20h y 02h = D0h, y es el disco')
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('tarjeta CardBus de 32 bits (la maneja Hispa-Pentium)' in out, 'PCMCIA lo dice también')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- CardBus: una BIOS que no deja nada (sin 44h, sin orden, CRST, solo PCI) y otra BAR en 0B000000h --')
    vm = vm_cb(CFG_PELADO, auto_vs=False)
    vm.pcidev[0x0010] = (OtroPCI(0x0B000000), 0)
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f2)))
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 1 and 'Ranura 1: disco' in txt, 'la CF, lista (%r)' % txt.replace('\r\n', ' | ')[:300])
    comprueba(cfgd(vm, 0, 0x44) == 0x3E1 and cfgw(vm, 0, 4) & 7 == 7 and cfgw(vm, 0, 0x3E) & 0xC0 == 0x80
              and vm.pcic.cfg[0][0x92] == 0x64,
              'pone 44h = 3E1h, la orden, el control (ISA, sin CRST) y 92h a «ISA en serie» (64h)')
    comprueba(cfgd(vm, 0, 0x10) == 0x1B000000, 'la BAR0 lejos de la otra (1B000000h: %08Xh)' % cfgd(vm, 0, 0x10))
    comprueba(vm.pcic.voltios[0] == 33, 'sin tensiones al principio: se le pide al puente que las mire (CVSTEST) y 3,3 V')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- CardBus: modo V86 (los registros del zócalo por INT 15h AH=87h) --')
    vm = vm_cb()
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f2)))
    vm.carga(sys_)
    v86(vm, sys_)
    vm.wmem(0x50900, b'HSPPCM.SYS\r\n')
    vm.salida = bytearray()
    rr = vm.peticion(0, {0x12: lejos(0x5000, 0x0900), 0x16: bytes([LETRA])})
    txt = vm.salida.decode('cp437')
    comprueba(rr[0x0D] == 1 and 'Ranura 1: disco' in txt and vm.pcic.n87 >= 5 and vm.pcic.ctl[0] == 0x30,
              'todo igual, con %d llamadas a INT 15h AH=87h' % vm.pcic.n87)
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- CardBus: una BAR0 que no contesta y un puente sin 44h --')
    vm = vm_cb(bar_muda=True)
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f2)))
    r, txt, g = init_drv(vm, sys_)
    comprueba('no contesta: sin registros del zócalo' in txt and cfgd(vm, 0, 0x10) == 0 and 'Ranura 1: disco' in txt
              and vm.pcic.voltios[0] == 50,
              'la BAR0 no contesta: vuelve a 0 y la tarjeta va igual, a 5 V por los ExCA')
    vm = vm_cb(CFG_PELADO, sin_legacy=True)
    vm.pcic.meter(0, Tarjeta(vm, carga_img(f2)))
    r, txt, g = init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and 'sin ExCA por puertos' in txt and 'no hay controlador PCMCIA' in txt,
              'sin 44h: lo dice y no se carga')

    print('-- CardBus: la NE2000 (Accton EN2216) por el TI PCI1250, con su IRQ por ISA --')
    vm = vm_cb()
    nic = TarjetaRed(vm)
    vm.pcic.meter(1, nic)
    r, txt, g = init_drv(vm, sys_)
    comprueba('Ranura 2: IRQ 10, MAC 00:00:E8:12:34:56' in txt and
              'PCMCIA: red NE2000 (Accton EN2216) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
              'la de red en la ranura 2: E/S 300h, la IRQ 10 llega (93h sin IREQ a PCI)')
    if red:
        hspred_en_marcha(vm, red, nic, MAC_EN, 'Accton EN2216', 10, ranura=2)
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- CardBus: PCMBOOT arranca desde la CF del TI PCI1250 --')
    vm = vm_cb()
    f3, tgt3 = imagen_mbr(64, mbr_codigo=bytes.fromhex('e6e0f4ebfd'))
    img3 = carga_img(f3)
    cf3 = Tarjeta(vm, img3)
    vm.pcic.meter(0, cf3)
    flop = disquete(bootpcm, pb)
    m = arranca(vm, flop)
    txt = vm.salida.decode('cp437')
    rg = vm.regs()
    comprueba(m == 0xE0 and rg[Y.ROFF['dx']] & 0xFF == 0x80 and 'puente CardBus TI PCI1250' in txt
              and 'Ranura 1: disco SMART CF 1GB PRUEBA, 64 MB' in txt,
              'su sector 0 en 0:7C00h con DL=80h (%r)' % txt.replace('\r\n', ' | ')[-200:])
    vm.wmem(0x70000, bytes(512))
    g2, c = vm.int13v(0x0201, cx=0x0002, dx=0x0180, es=0x7000, bx=0)
    comprueba(c == 0 and vm.rmem(0x70000, 512) == bytes(img3[64 * 512:65 * 512]), 'y su INT 13h lee la tarjeta')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])


def main():
    hsppcm, pcmboot, com, bootpcm, bootbin = sys.argv[1:6]
    sys_ = open(hsppcm, 'rb').read()
    pb = open(pcmboot, 'rb').read()
    c = open(com, 'rb').read()
    print('PCMCIA simulado (KVM; tests/pcmcia/pcic_sim.py):')
    prueba_driver(sys_, c)
    prueba_casos(sys_, c)
    prueba_pcmboot(pb, bootpcm, c)
    red = open(sys.argv[6], 'rb').read() if len(sys.argv) > 6 else None
    if red:
        prueba_red(sys_, c, red)
    prueba_cardbus(sys_, c, pb, bootpcm, red)
    print('%s' % ('BIEN' if not FALLOS else 'MAL: %d' % FALLOS))
    subprocess.run(['rm', '-rf', TMP])
    sys.exit(1 if FALLOS else 0)


if __name__ == '__main__':
    main()
