#!/usr/bin/env python3
# Hispa-DOS - la 3Com EtherLink III de PC Card (3C589D) sin la tarjeta: un
# modelo de la tarjeta (CIS, COR en 10000h, ventanas, orden y estado, EEPROM,
# FIFO de envío y de recepción, interrupción) metido en el PCIC simulado de
# tests/pcmcia/pcic_sim.py, para probar HSPPCM.SYS, PCMCIA.COM y HSPRED.COM
# con ella; y de punta a punta, CONFRED (DHCP), PING y DESCARGAR, con «la
# red de casa» hecha aquí (ARP, DHCP, eco ICMP y un servidor HTTP con su
# TCP), como en el ThinkPad 380XD con su 3C589D.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# El modelo está hecho con la documentación pública de la familia
# EtherLink III y lo que hace 3c589_cs.c de Linux (GPL-2.0, solo leído):
# vigila lo que hace el controlador (órdenes con la tarjeta ocupada, la
# ventana equivocada, tramas mal rellenas, FIFO de más o de menos, accesos
# de 8 bits a registros de 16...). La interrupción es la más estricta que
# cabe: la «interrupción pendiente» (IntLatch) se pone cuando SUBE una causa
# con permiso, la línea solo con IntLatch y su permiso, y en la ventana 0 la
# tarjeta no interrumpe. NO demuestra que la 3C589D de Carlos se porte así:
# eso, en el 380XD (los informes C:\RED.LOG y C:\PCMCIA.TXT).
#
# Uso: el3_sim.py HSPPCM.SYS PCMCIA.COM HSPRED.COM [CONFRED.COM PING.COM DESCARGAR.COM]
import os
import struct
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.path.insert(0, os.path.dirname(AQUI))
import pcic_sim as P  # noqa: E402
import yukon_sim as Y  # noqa: E402

comprueba = P.comprueba
tupla = P.tupla
trama = P.trama

MAC_3C = bytes.fromhex('00600812ABCD')         # 3Com (00:60:08), en su EEPROM
PROD_3C589D = 0x9058


def cis_3c589(cor=0x10000, io=0x64, rango=None, irqmask=0xDEB8, lan_tech=True):
    """Un CIS como el de una 3C589D: VERS_1 «3Com Corporation» «3C589D»...,
    MANFID 0101h/0589h, FUNCID red, las FUNCE de red (tecnología Ethernet:
    01 01, que NO es «ATA»), CONFIG con el COR en 10000h (3 octetos) y la
    entrada 1 con 16 puertos de 8/16 bits, la IRQ por nivel con máscara."""
    c = b''
    c += tupla(0x01, [0x00, 0xFF])                               # DEVICE: ninguno
    c += tupla(0x15, [0x04, 0x01] + list(b'3Com Corporation') + [0] + list(b'3C589D') + [0]
               + list(b'TP/BNC LAN Card Ver. 2a') + [0] + list(b'000002') + [0, 0xFF])
    c += tupla(0x20, [0x01, 0x01, 0x89, 0x05])                   # MANFID 3Com 3C589
    c += tupla(0x21, [0x06, 0x00])                               # FUNCID: red
    if lan_tech:
        c += tupla(0x22, [0x01, 0x01])                           # FUNCE: Ethernet
        c += tupla(0x22, [0x02, 0x80, 0x96, 0x98, 0x00])         # 10 Mbit/s
        c += tupla(0x22, [0x04, 0x06] + list(MAC_3C))            # (el nodo)
    if cor > 0xFFFF:
        c += tupla(0x1A, [0x02, 0x03, cor & 0xFF, (cor >> 8) & 0xFF, cor >> 16, 0x03])
    else:
        c += tupla(0x1A, [0x01, 0x03, cor & 0xFF, cor >> 8, 0x03])
    e = [0xC1, 0x01, 0x19, 0x01, 0x55]                          # 1, por omisión, E/S; Vcc 5 V
    if rango is None:
        e += [io]
    else:
        e += [io | 0x80, 0x61, rango & 0xFF, rango >> 8, 0x0F]
    e += [0x30, irqmask & 0xFF, irqmask >> 8]                    # IRQ por nivel, máscara
    c += tupla(0x1B, e)
    c += bytes([0x14, 0x00, 0xFF])
    return c


class Tarjeta3C589:
    """La EtherLink III de la 3C589D. Ventanas 0 (configuración y EEPROM),
    1 (trabajo: FIFO, estado de la recepción, pila del envío, libre), 2 (la
    dirección), 4 (diagnóstico y medio), 6 (contadores). La orden y el
    estado en +0Eh de todas."""

    def __init__(self, vm, cis=None, mac=MAC_3C, cable=True, contesta=True, eeprom_choque=False, linea_o=False):
        self.vm = vm
        self.linea_o = linea_o          # la otra lectura: la línea, con cualquier causa con permiso
        self.cis = cis if cis is not None else cis_3c589()
        self.cor_dir = 0x10000
        for i in range(len(self.cis) - 1):     # (de la tupla CONFIG)
            if self.cis[i] == 0x1A:
                n = (self.cis[i + 2] & 3) + 1
                self.cor_dir = int.from_bytes(self.cis[i + 4:i + 4 + n], 'little')
                break
        self.mac = mac
        self.cable = cable
        self.contesta = contesta
        self.listo_ms = 30
        self.voltios = (50,)
        self.pcic = None
        self.ranura = 0
        self.linea = None
        self.enviadas = []
        self.al_enviar = None           # la red: se llama con cada trama que sale
        self.ee = [0] * 64
        w = [int.from_bytes(mac[i:i + 2], 'big') for i in (0, 2, 4)]
        self.ee[0:3] = [0x6060, 0x6060, 0x6060] if eeprom_choque else w
        self.ee[3] = PROD_3C589D
        self.ee[7] = 0x6D50
        self.ee[8] = 0x0000
        self.ee[9] = 0x3F00
        self.ee[10:13] = w
        self.ordenes = []
        self.en_camino = []             # tramas que llegan justo antes de dar el permiso
        self.cor = 0
        self.reinicia()

    def reinicia(self):
        self.cor = 0
        self.ventana = 0
        self.ocupada_hasta = 0.0
        self.st = 0                     # bits 0-7 del estado
        self.stenb = 0
        self.intenb = 0
        self.filtro = 0
        self.rx_on = self.tx_on = False
        self.activa = 0
        self.dircfg = 0xC000            # (al encenderse, BNC: como una TP/BNC que no se configura)
        self.recursos = 0
        self.medio = 0
        self.estacion = bytearray(6)
        self.ee_hasta = 0.0
        self.ee_dato = 0xFFFF
        self.tx = []                    # lo que se va metiendo en el FIFO
        self.tx_pila = []
        self.rx = []                    # [trama, error]
        self.rx_pos = 0
        self.diag = 0
        self.fallidas = 0
        self.irq_vistas = 0
        self.desbordes = 0
        self.irq()

    def io_modo(self):
        return (self.cor & 0x3F) != 0

    def atrib(self, a, v=None):
        if a & 1:
            return 0xFF
        if a == self.cor_dir:
            if v is None:
                return self.cor
            self.cor = v
            self.vm.marca('COR=%02X' % v)
            self.irq()
            return None
        if v is not None:
            self.vm.aviso('escritura en la memoria de atributos fuera del COR (%Xh)' % a)
            return None
        i = a // 2
        return self.cis[i] if i < len(self.cis) else 0xFF

    # ---- el estado y la interrupción ----
    def causas(self):
        v = self.st & 0xEE
        if self.rx and self.rx_on:
            v |= 0x10                   # RxComplete: hay una entera
        if self.tx_pila:
            v |= 0x04                   # TxComplete
        return v

    def pon(self, bits):
        antes = self.causas()
        self.st |= bits
        self.sube(antes)

    def sube(self, antes):
        """IntLatch, al subir una causa con permiso."""
        if (self.causas() & ~antes) & self.intenb & 0xFE:
            self.st |= 0x01
        self.irq()

    def estado(self):
        v = (self.causas() | (self.st & 0x01)) & self.stenb
        if self.vm.ms < self.ocupada_hasta:
            v |= 0x1000
        return v | self.ventana << 13

    def irq(self):
        if self.linea_o:
            on = bool((self.causas() | self.st & 0x41) & self.intenb)
        else:
            on = bool(self.st & 0x01 and self.intenb & 0x01)
        on = on and self.io_modo() and self.ventana != 0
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
            self.irq_vistas += 1

    # ---- las órdenes ----
    def orden(self, v):
        c, p = v >> 11, v & 0x7FF
        self.ordenes.append(v)
        if self.vm.ms < self.ocupada_hasta and c in (5, 8, 11):
            self.vm.aviso('orden %04Xh con la tarjeta ocupada (CmdBusy)' % v)
        antes = self.causas()
        if c == 0:
            self.reinicia()
            self.cor = 0x41
            return
        if c == 1:
            if p not in (0, 1, 2, 3, 4, 5, 6):
                self.vm.aviso('ventana %d' % p)
            self.ventana = p & 7
        elif c == 3:
            self.rx_on = False
        elif c == 4:
            self.rx_on = True
        elif c == 5:
            self.rx = []
            self.rx_pos = 0
            self.rx_on = False
            self.ocupada_hasta = self.vm.ms + 0.02
        elif c == 8:
            if not self.rx:
                self.vm.aviso('RxDiscard sin trama')
            else:
                self.rx.pop(0)
            self.rx_pos = 0
            self.ocupada_hasta = self.vm.ms + 0.01
        elif c == 9:
            self.tx_on = True
        elif c == 10:
            self.tx_on = False
        elif c == 11:
            self.tx = []
            self.tx_pila = []
            self.tx_on = False
            self.ocupada_hasta = self.vm.ms + 0.02
        elif c == 12:
            self.st |= 0x40             # IntReq
        elif c == 13:
            self.st &= ~(p & 0xEF)      # (RxComplete y TxComplete no se borran así)
        elif c == 14:
            if p and self.en_camino:    # (llega una con la interrupción sin permiso)
                self.recibe(self.en_camino.pop(0))
                antes = self.causas()
            self.intenb = p & 0xFF
        elif c == 15:
            self.stenb = p & 0xFF
        elif c == 16:
            self.filtro = p & 0x0F
        elif c in (2, 17, 18, 19, 21, 22, 23):
            pass
        else:
            self.vm.aviso('orden desconocida %04Xh' % v)
        self.sube(antes)

    # ---- envío y recepción ----
    def fifo_tx(self, n, v):
        if self.ventana != 1:
            self.vm.aviso('FIFO de envío fuera de la ventana 1')
        if n != 2:
            self.vm.aviso('FIFO de envío con un acceso de %d octetos' % n)
        self.tx += list(v.to_bytes(n, 'little'))
        if len(self.tx) >= 4:
            largo = (self.tx[0] | self.tx[1] << 8) & 0x7FF
            total = 4 + ((largo + 3) & ~3)
            if len(self.tx) >= total:
                t = bytes(self.tx[4:4 + largo])
                if len(self.tx) > total:
                    self.vm.aviso('FIFO de envío: %d octetos de más' % (len(self.tx) - total))
                self.tx = []
                if not self.tx_on:
                    self.vm.aviso('trama enviada con el envío parado')
                    return
                if largo < 60:
                    self.vm.aviso('trama de %d octetos (sin rellenar a 60)' % largo)
                if largo > 1514:
                    self.vm.aviso('trama de %d octetos' % largo)
                if self.dircfg >> 14 != 0:
                    # por el BNC sin coaxial: 16 colisiones (la trama no sale)
                    antes = self.causas()
                    self.tx_pila.append(0x88)
                    self.sube(antes)
                    self.fallidas += 1
                    return
                self.enviadas.append(t)
                if self.al_enviar:
                    self.al_enviar(t)

    def recibe(self, t, error=False):
        """Una trama del cable (sin CRC) -> True si la tarjeta la guarda."""
        if not self.rx_on or not self.cable or self.dircfg >> 14 != 0:
            return False
        dst = t[:6]
        f = self.filtro
        if not ((f & 1 and dst == bytes(self.estacion)) or (f & 4 and dst == b'\xff' * 6)
                or (f & 2 and dst[0] & 1 and dst != b'\xff' * 6) or f & 8):
            return False
        if len(t) < 60:
            t = t + bytes(60 - len(t))
        if sum(len(x[0]) + 8 for x in self.rx) + len(t) > 6 * 1024:
            self.desbordes += 1
            return False
        antes = self.causas()
        self.rx.append([t, error])
        self.sube(antes)
        return True

    def fifo_rx(self, n):
        if self.ventana != 1:
            self.vm.aviso('FIFO de recepción fuera de la ventana 1')
        if not self.rx:
            self.vm.aviso('FIFO de recepción leído sin trama')
            return 0xFFFF
        t = self.rx[0][0]
        lim = (len(t) + 3) & ~3
        if self.rx_pos + n > lim:
            self.vm.aviso('FIFO de recepción: leído más allá de la trama')
        r = 0
        for k in range(n):
            i = self.rx_pos + k
            r |= (t[i] if i < len(t) else 0) << (8 * k)
        self.rx_pos += n
        return r

    # ---- los puertos (0-0Fh) ----
    def io(self, off, n, v=None):
        if not self.io_modo():
            self.vm.aviso('E/S a la tarjeta de red sin configurar (COR=0)')
            return 0xFFFF if v is None else None
        if not self.contesta:
            return 0xFFFF if v is None else None
        if off == 0x0E:
            if n != 2:
                self.vm.aviso('orden o estado con un acceso de %d octeto' % n)
            if v is None:
                return self.estado()
            self.orden(v)
            return None
        w = self.ventana
        if w == 1 and off == 0 and n != 1:
            if v is None:
                return self.fifo_rx(n)
            self.fifo_tx(n, v)
            return None
        if v is not None and n == 2:
            v &= 0xFFFF
        if w == 0:
            if v is None:
                if off == 0:
                    return 0x6D50
                if off == 2:
                    return PROD_3C589D
                if off == 4:
                    return self.activa
                if off == 6:
                    return self.dircfg
                if off == 8:
                    return self.recursos
                if off == 0x0A:
                    return 0x8000 if self.vm.ms < self.ee_hasta else 0
                if off == 0x0C:
                    if self.vm.ms < self.ee_hasta:
                        self.vm.aviso('EEPROM leída antes de acabar')
                    return self.ee_dato
                return 0
            if off == 4:
                self.activa = v
            elif off == 6:
                self.dircfg = v
            elif off == 8:
                self.recursos = v
                if (v & 0x0FFF) != 0x0F00 and v != 0x3F00:
                    self.vm.aviso('registro de recursos %04Xh (en la PC Card: 3F00h)' % v)
            elif off == 0x0A:
                if n != 2:
                    self.vm.aviso('orden de la EEPROM con un acceso de 8 bits')
                if v & 0xC0 != 0x80:
                    self.vm.aviso('orden de la EEPROM %04Xh' % v)
                if self.vm.ms < self.ee_hasta:
                    self.vm.aviso('orden a la EEPROM ocupada')
                self.ee_dato = self.ee[v & 0x3F]
                self.ee_hasta = self.vm.ms + 0.162
            return None
        if w == 1:
            if v is None:
                if off == 8:
                    if n != 2:
                        self.vm.aviso('estado de la recepción con un acceso de 8 bits')
                    if not self.rx or not self.rx_on:
                        return 0x8000
                    t, err = self.rx[0]
                    return (0x4000 | 0x2800 if err else 0) | len(t)
                if off == 0x0B:
                    return self.tx_pila[0] if self.tx_pila else 0
                if off == 0x0C:
                    return 2044
                return 0
            if off == 0x0B:
                antes = self.causas()
                if self.tx_pila:
                    self.tx_pila.pop(0)
                self.sube(antes)
            return None
        if w == 2:
            if 0 <= off < 6:
                if v is None:
                    return self.estacion[off]
                if n != 1:
                    self.vm.aviso('la dirección con accesos de 16 bits')
                self.estacion[off] = v & 0xFF
            return None if v is not None else 0
        if w == 4:
            if v is None:
                if off == 0x04:
                    return self.diag
                if off == 0x0A:
                    x = self.medio & 0x00FF
                    if self.dircfg >> 14 == 0:
                        if self.medio & 0x80:
                            x |= 0x8000         # 10BASE-T con el pulso del enlace
                            if self.cable:
                                x |= 0x0800     # y el pulso, visto
                    elif self.dircfg >> 14 == 3:
                        x |= 0x4000             # BNC
                    return x
                return 0
            if off == 0x0A:
                self.medio = v
            return None
        return 0 if v is None else None


def ranura_red(vm):
    """INT 2Fh AX=DD00h -> la ranura RE_RED (con R_CHIP) o None."""
    r, c, es = vm.int2f(0xDD00)
    if r['bx'] != 0x4850:
        return None
    base = es * 16 + r['di']
    nran = vm.rmem(base + 11, 1)[0]
    ran, rtam = struct.unpack('<HH', vm.rmem(base + 18, 4))
    for i in range(nran):
        d = vm.rmem(es * 16 + ran + i * rtam, rtam)
        if d[0] == 6:
            return dict(io=struct.unpack_from('<H', d, 8)[0], irq=d[366], ancho=d[367], mac=bytes(d[368:374]),
                        nombre=d[374:398].split(b'\0')[0], num=d[25], chip=d[399], cor=d[10])
    return None


# -----------------------------------------------------------------------------
#  HSPRED con la 3C589: envía, recibe, /INFO, /U
# -----------------------------------------------------------------------------
def hspred_3c(vm, red, nic, irq, ranura=1, io=0x300, sondeo=False):
    P.reloj_en_marcha(vm)
    reloj = vm.rmem(8 * 4, 4)
    fin, txt = vm.programa(red, '', seg=0x3000)
    comprueba(fin == 'residente', 'HSPRED se queda residente (%s)' % fin)
    if fin != 'residente':
        print(txt)
        return None
    macs = ':'.join('%02X' % b for b in MAC_3C)
    linea = 'Tarjeta EtherLink III PCMCIA (3Com 3C589D), MAC %s, IRQ %s' % (macs, irq if irq else 'ninguna (por sondeo)')
    comprueba(linea in txt, 'HSPRED la toma de HSPPCM: «%s» (%r)' % (linea, txt[-200:]))
    comprueba(bytes(nic.estacion) == MAC_3C, 'la MAC, en la ventana 2 de la tarjeta')
    comprueba(nic.ventana == 1 and nic.rx_on and nic.tx_on and nic.filtro == 0x05 and nic.stenb == 0xFF,
              'en marcha: ventana 1, recepción y envío, filtro «la nuestra y difusión», estado a la vista')
    comprueba(nic.intenb == (0 if sondeo else 0x53), 'permiso de interrupción %02Xh (%s)' %
              (nic.intenb, 'sin IRQ' if sondeo else 'IntLatch, AdapterFailure, RxComplete, IntReq'))
    comprueba(nic.medio == 0x00C1 and nic.dircfg == 0 and nic.recursos == 0x3F00 and nic.activa == 1,
              '10BASE-T: el pulso del enlace y la luz (00C1h), sin BNC; recursos 3F00h, encendida')
    if sondeo:
        comprueba(vm.rmem(8 * 4, 4) != reloj, 'sin IRQ: se engancha al reloj (INT 08h)')
    r, cf = vm.pkt(ax=0x0201, bx=0xFFFF, cx=0, dx=0, si=0, di=0x0100, ds=0x5000, es=0x5000)
    h = r['ax']
    comprueba(cf == 0, 'access_type (todos los tipos)')
    vm.wmem(0x52000, bytes(16))
    r, cf = vm.pkt(ax=0x0600, bx=h, cx=6, di=0x2000)
    comprueba(cf == 0 and vm.rmem(0x52000, 6) == MAC_3C, 'get_address da la MAC')
    arp = trama(b'\xff' * 6, MAC_3C, 0x0806, 42)
    vm.wmem(0x53000, arp)
    r, cf = vm.pkt(ax=0x0400, cx=len(arp), si=0x3000)
    comprueba(cf == 0 and nic.enviadas and nic.enviadas[-1] == arp + bytes(18),
              'send_pkt: la trama sale, rellena a 60 octetos')
    bien = True
    for i in range(14):
        t = trama(b'\x02\x00\x00\x00\x00\x01', MAC_3C, 0x0800, 61 + i * 111)
        vm.wmem(0x53000, t)
        r, cf = vm.pkt(ax=0x0400, cx=len(t), si=0x3000)
        if cf or nic.enviadas[-1] != t:
            bien = False
    comprueba(bien, '14 envíos más, de 61 a 1504 octetos (impares y pares, con su relleno a 4)')
    esperadas = []
    for i in range(40):
        dst = MAC_3C if i % 3 else b'\xff' * 6
        t = trama(dst, b'\x02\x00\x00\x00\x00\x02', 0x0800, [60, 64, 591, 1514, 101][i % 5])
        if nic.recibe(t):
            esperadas.append(t)
        if i % 3 == 2 or i < 6:
            P.espera_tramas(vm, len(esperadas))
    P.espera_tramas(vm, len(esperadas))
    comprueba(len(esperadas) == 40 and vm.recibidas == esperadas,
              'recepción: %d de 40 tramas entregadas enteras y en orden (de una en una y a ráfagas)'
              % len(vm.recibidas))
    n = len(vm.recibidas)
    nic.recibe(trama(MAC_3C, b'\x02\x00\x00\x00\x00\x02', 0x0800, 200), error=True)
    nic.recibe(trama(b'\x02\x00\x00\x00\x00\x09', b'\x02\x00\x00\x00\x00\x02', 0x0800, 80))
    t = trama(MAC_3C, b'\x02\x00\x00\x00\x00\x02', 0x0806, 60)
    nic.recibe(t)
    P.espera_tramas(vm, n + 1)
    comprueba(len(vm.recibidas) == n + 1 and vm.recibidas[-1] == t and not nic.rx,
              'una trama con error se descarta, una para otro ni llega; la siguiente, sí')
    # tramas que llegan mientras se atiende la interrupción (sin permiso): la
    # de mentira (FakeIntr) hace que se atiendan sin esperar a otra
    if not sondeo:
        n = len(vm.recibidas)
        en = [trama(MAC_3C, b'\x02\x00\x00\x00\x00\x03', 0x0800, 100 + i) for i in range(6)]
        nic.en_camino = list(en[1:])
        nic.recibe(en[0])
        P.espera_tramas(vm, n + 6)
        comprueba(vm.recibidas[n:] == en and not nic.en_camino,
                  'las que llegan mientras se atiende la interrupción, entregadas sin esperar a otra (%d de 6)'
                  % len(vm.recibidas[n:]))
    n = len(vm.recibidas)
    # «fallo del adaptador» (Rx underrun): RxReset, el filtro y en marcha otra vez
    antes = len(nic.ordenes)
    nic.diag = 0x2000
    nic.pon(0x02)
    P.espera_tramas(vm, n + 1, plazo=0.5)
    oo = nic.ordenes[antes:]
    comprueba(0x2800 in oo and 0x8005 in oo and 0x2000 in oo and nic.rx_on and not nic.st & 0x02,
              'fallo del adaptador (FIFO de recepción): RxReset, el filtro y RxEnable, y visto')
    nic.diag = 0
    t = trama(MAC_3C, b'\x02\x00\x00\x00\x00\x02', 0x0800, 300)
    nic.recibe(t)
    P.espera_tramas(vm, n + 1)
    comprueba(vm.recibidas[-1] == t, 'y recibe después')
    nic.cable = True
    fin, info = vm.programa(red, '/INFO', seg=0x7000)
    comprueba('Bus:             PCMCIA (HSPPCM, ranura %d)' % ranura in info and
              'Puertos:         %04Xh, 16 bits' % io in info,
              '/INFO: el bus PCMCIA, la ranura, los puertos y el ancho')
    comprueba('Transceptor:     10BASE-T (TP, RJ-45) (ventana 0 +06h: 0000h); medio (ventana 4 +0Ah) 88C1h' in info
              and 'Envío (3Com):    último estado con error 00h; «jabber» 0, «underrun» 0, 16 colisiones 0, FIFO sin vaciarse 0' in info,
              '/INFO: el transceptor (10BASE-T, aunque la tarjeta se encienda en BNC), el medio y los errores de envío (%r)'
              % [x for x in info.split('\r\n') if 'Transceptor' in x or 'Envío' in x])
    comprueba('Enlace:          sí, 10 Mbit/s' in info and nic.ventana == 1,
              '/INFO: el enlace (el pulso del 10BASE-T, ventana 4) y vuelve a la 1 (%r)'
              % [x for x in info.split('\r\n') if 'Enlace' in x])
    if sondeo:
        comprueba('sin IRQ: se mira la tarjeta en cada tic del reloj' in info, '/INFO: sin IRQ, por sondeo')
    nic.cable = False
    fin, info = vm.programa(red, '/INFO', seg=0x7000)
    comprueba('Enlace:          no' in info, '/INFO sin el cable: «no»')
    nic.cable = True
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    vm.pkt(ax=0x0300, bx=h)
    return h


def prueba_tarjeta(sys_, com, red):
    print('-- la 3Com 3C589D en un CL-PD6722: HSPPCM la configura (COR en 10000h, 16 puertos, IRQ, EEPROM) --')
    vm = P.nueva_vm('pd6722')
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(0, nic)
    r, txt, gancho = P.init_drv(vm, sys_)
    comprueba(r[0x0D] == 1 and gancho, 'HSPPCM se carga (sin disco por ahora) y engancha INT 2Fh')
    comprueba('"3Com Corporation 3C589D TP/BNC LAN Card Ver. 2a 000002"' in txt and 'función 06h' in txt
              and 'ATA' not in txt,
              'el CIS: VERS_1, FUNCID red y la FUNCE «Ethernet» (01 01) no se toma por ATA')
    comprueba('Ranura 1: red 3Com EtherLink III (3Com 3C589D): configuración 01h (COR 41h en 010000h), '
              'E/S 0300h-030Fh, 16 bits.' in txt,
              'la configuración 1, el COR (interrupción por nivel) en 10000h y 16 puertos en 300h (%r)'
              % [x for x in txt.split('\r\n') if 'configuración' in x])
    comprueba('Ranura 1: IRQ 10, MAC 00:60:08:12:AB:CD (de su EEPROM).' in txt,
              'la IRQ 10 (la primera libre que llega) y la MAC de la EEPROM')
    comprueba('Ranura 1: 3Com: fabricante 6D50h (EEPROM 6D50h), producto 9058h; estado 0000h en la ventana 0 y 2000h en la 1.'
              in txt, 'el registro: el fabricante, el producto y las ventanas (%r)'
              % [x for x in txt.split('\r\n') if '3Com:' in x])
    comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
              'la línea para Carlos: «red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10»')
    p = vm.pcic.r[0]
    comprueba(p[3] == 0x6A and p[6] == 0x40 and p[7] & 0x0F == 0x01 and
              p[8] | p[9] << 8 == 0x300 and p[10] | p[11] << 8 == 0x30F,
              'PCIC: IRQ 10 y tarjeta de E/S (03h = 6Ah), ventana 0 en 300h-30Fh, de 16 bits (07h = 01h)')
    comprueba(nic.cor == 0x41 and 'COR=41' in vm.marcas, 'el COR en 10000h: entrada 1 con la interrupción por nivel (41h)')
    comprueba(nic.irq_vistas >= 1 and nic.intenb == 0 and not nic.st & 0x41,
              'la prueba de la IRQ con una interrupción de mentira (FakeIntr); después, callada')
    comprueba(vm.rmem(0x72 * 4, 4) == struct.pack('<HH', 0x920, Y.STUB), 'el vector de la IRQ 10, como estaba')
    info = ranura_red(vm)
    comprueba(info and info['io'] == 0x300 and info['irq'] == 10 and info['ancho'] == 16 and info['chip'] == 1
              and info['mac'] == MAC_3C and info['nombre'] == b'3Com 3C589D',
              'INT 2Fh AX=DD00h: RE_RED con R_CHIP = 1 (EtherLink III), E/S, IRQ, MAC y nombre (%s)' % info)
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('tarjeta de red 3Com EtherLink III lista (para HSPRED), 3Com 3C589D, E/S 0300h, IRQ 10' in out,
              'PCMCIA la enseña: «tarjeta de red 3Com EtherLink III lista..., E/S 0300h, IRQ 10» (%r)'
              % out.replace('\r\n', ' | ')[:300])
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x7000, args='/INFORME C:\\P.TXT')
    inf = vm.archivos.get('C:\\P.TXT', b'').decode('cp437')
    comprueba('red 3Com EtherLink III' in inf and '20 04 01 01 89 05' in inf.upper(),
              '/INFORME: el registro y el CIS (MANFID 0101h/0589h)')
    comprueba('Puertos: 0300h-030Fh; configuración (COR) 41h, en la dirección 010000h de atributos; IRQ 10' in inf
              and 'Ranura 1: 3Com: EEPROM 0060 0812 ABCD 9058 0000 0000 0000 6D50 0000 3F00 0060 0812 ABCD' in inf,
              '/INFORME: 16 puertos, el COR en 010000h, la IRQ 10 y las 16 palabras de la EEPROM (%r)'
              % [x for x in inf.split('\r\n') if 'COR' in x or 'EEPROM 0' in x])
    if red:
        hspred_3c(vm, red, nic, 10)
        fin, t2 = vm.programa(red, '/U', seg=0x7000)
        comprueba('HSPRED descargado' in t2 and nic.intenb == 0 and not nic.rx_on and not nic.tx_on
                  and nic.ventana == 0 and nic.recursos == 0x0F00 and nic.medio == 0,
                  'HSPRED /U: la tarjeta parada (sin interrupciones, ni recibir ni enviar, ventana 0)')
        P.reloj_en_marcha(vm)
        fin, t2 = vm.programa(red, '', seg=0x3000)
        comprueba(fin == 'residente' and nic.rx_on and nic.ventana == 1, 'y se vuelve a cargar')
        fin, t2 = vm.programa(red, '/U', seg=0x7000)

    print('-- 3C589: HSPRED /MEDIO:BNC (sin coaxial: 16 colisiones) y lo dice /INFO --')
    vm = P.nueva_vm('pd6722')
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(0, nic)
    P.init_drv(vm, sys_)
    if red:
        P.reloj_en_marcha(vm)
        fin, t = vm.programa(red, '/MEDIO:BNC', seg=0x3000)
        comprueba(fin == 'residente' and nic.dircfg == 0xC000 and nic.medio == 0x0001,
                  '/MEDIO:BNC: ventana 0 +06h = C000h y sin el pulso del enlace (%04Xh, %04Xh)' % (nic.dircfg, nic.medio))
        vm.pkt(ax=0x0201, bx=0xFFFF, cx=0, dx=0, si=0, di=0x0100, ds=0x5000, es=0x5000)
        arp = trama(b'\xff' * 6, MAC_3C, 0x0806, 42)
        vm.wmem(0x53000, arp)
        for i in range(3):
            vm.pkt(ax=0x0400, cx=len(arp), si=0x3000)
        P.espera_tramas(vm, 1, plazo=0.3)
        fin, info = vm.programa(red, '/INFO', seg=0x7000)
        comprueba('Transceptor:     10BASE2 (BNC, coaxial) (ventana 0 +06h: C000h)' in info and
                  'último estado con error 88h' in info and nic.fallidas == 3 and 'Enlace:          no' in info,
                  '/INFO: BNC, el último estado 88h (16 colisiones) y sin enlace (%r)'
                  % [x for x in info.split('\r\n') if 'Transceptor' in x or 'Envío' in x or 'Enlace' in x])
        vm.programa(red, '/U', seg=0x7000)

    print('-- 3C589: la IRQ 10 la tiene una tarjeta PCI y la 11 no está cableada: la 9; en la ranura 2 --')
    vm = P.nueva_vm('pd6722')
    vm.pci = {0x0008: (0x12345678, 10)}
    vm.pcic.cables -= {11}
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(1, nic)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('Ranura 2: la IRQ 11 no llega (se prueba otra).' in txt and 'Ranura 2: IRQ 9, MAC 00:60:08:12:AB:CD' in txt
              and vm.pcic.r[1][3] == 0x69, 'se salta la 10 (PCI), la 11 no llega y se queda la 9')
    if red:
        hspred_3c(vm, red, nic, 9, ranura=2)

    print('-- 3C589: /IRQ:0 (sin IRQ): HSPRED por sondeo, desde el reloj --')
    vm = P.nueva_vm('pd6722')
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(0, nic)
    r, txt, g = P.init_drv(vm, sys_, b'HSPPCM.SYS /IRQ:0 /Q')
    comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ ninguna (por sondeo); la usará HSPRED.' in txt
              and vm.pcic.r[0][3] == 0x60, '/IRQ:0: sin IRQ en el PCIC (03h = 60h)')
    if red:
        hspred_3c(vm, red, nic, 0, sondeo=True)

    print('-- 3C589: la otra lectura de la línea (cualquier causa con permiso la levanta, sin IntLatch) --')
    vm = P.nueva_vm('pd6722')
    nic = Tarjeta3C589(vm, linea_o=True)
    vm.pcic.meter(0, nic)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
              'HSPPCM: la IRQ 10 llega igual')
    if red:
        hspred_3c(vm, red, nic, 10)

    print('-- 3C589 en un 82365SL con una CF en la otra ranura y 300h-30Fh de otro: 310h --')
    vm = P.nueva_vm('82365b')
    f, tgt = P.imagen_mbr(32)
    vm.pcic.meter(0, P.Tarjeta(vm, P.carga_img(f)))
    nic = Tarjeta3C589(vm, cis=cis_3c589(cor=0x800, io=0x6A, rango=0x340))
    vm.pcic.meter(1, nic)
    vm.ocupado_io[0x30C] = 0x00
    r, txt, g = P.init_drv(vm, sys_, b'HSPPCM.SYS /P:100')
    comprueba(r[0x0D] == 1 and 'la tarjeta es la unidad X:' in txt, 'la CF de la ranura 1 es la unidad X: (en 100h)')
    comprueba('configuración 01h (COR 41h en 0800h), E/S 0340h-034Fh, 16 bits.' in txt and nic.cor == 0x41,
              'un CIS con el COR en 800h y la E/S en 340h (10 líneas, con rango): ahí (%r)'
              % [x for x in txt.split('\r\n') if 'configuración' in x])
    vm = P.nueva_vm('82365b')
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(1, nic)
    vm.ocupado_io[0x30C] = 0x00
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('E/S 0310h-031Fh, 16 bits.' in txt, 'con 300h-30Fh ocupados, 310h')
    if red:
        hspred_3c(vm, red, nic, 10, ranura=2, io=0x310)

    print('-- 3C589: la EEPROM dice 6060h (los puertos chocan) y una que no contesta --')
    vm = P.nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta3C589(vm, eeprom_choque=True))
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('Ranura 1: la EEPROM de la 3Com dice 6060h: sus puertos chocan con otro aparato.' in txt
              and vm.pcic.r[0][2] == 0 and ranura_red(vm) is None, 'lo dice, la apaga y no la publica')
    vm = P.nueva_vm('pd6722')
    vm.pcic.meter(0, Tarjeta3C589(vm, contesta=False))
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('Ranura 1: la tarjeta de red 3Com no contesta en sus puertos' in txt and ranura_red(vm) is None,
              'la que no contesta: lo dice y no la publica')
    if red:
        P.reloj_en_marcha(vm)
        fin, t2 = vm.programa(red, '', seg=0x3000)
        comprueba(fin == 'fin' and 'No se ha encontrado ninguna tarjeta de red' in t2, 'HSPRED: sin tarjeta')

    print('-- 380XD: arrancado de la CF POR LA BIOS (ranura 1, en 1F0h) y la 3C589 en la 2 --')
    f, tgt = P.imagen_mbr(32)

    def cf_de_la_bios(vm, base):
        cf = P.Tarjeta(vm, P.carga_img(f))
        vm.pcic.meter(0, cf)
        r = vm.pcic.r[0]
        r[2] = 0xD0                         # (la encendió la BIOS)
        r[3] = 0x60
        r[6] = 0x40
        r[7] = 0x01
        r[8:12] = bytes([base & 0xFF, base >> 8, (base + 15) & 0xFF, (base + 15) >> 8])
        r[0x0C:0x10] = bytes([0xF6, 0x03, 0xF7, 0x03])
        vm.pcic.suelta[0] = 0
        vm.pcic.voltios[0] = 50
        cf.cor = 0x01
        return cf
    vm = P.nueva_vm('pd6722')
    cf = cf_de_la_bios(vm, 0x1F0)
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(1, nic)
    ant = bytes(vm.pcic.r[0])
    r, txt, g = P.init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and g and 'Ranura 1: tarjeta preparada por la BIOS (E/S 01F0h): se ha arrancado de ella' in txt
              and 'arrancado desde la tarjeta (por la BIOS); HSPPCM se' in txt,
              'la CF que dejó la BIOS (1F0h): «el disco del sistema», sin unidad y solo para la red (%r)'
              % txt.replace('\r\n', ' | ')[-400:])
    comprueba(bytes(vm.pcic.r[0]) == ant and cf.cor == 0x01 and not cf.ordenes,
              'su ranura, intacta: los registros del PCIC (también la ventana 1, la de 3F6h), el COR y el disco')
    comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
              'y la 3C589D de la ranura 2, lista')
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('por la BIOS' in out and 'tarjeta de red 3Com EtherLink III lista' in out,
              'PCMCIA: «arranque desde la tarjeta, por la BIOS» y la de red (%r)' % out.replace('\r\n', ' | ')[:300])
    fin, out = vm.programa(com, seg=0x7000, args='/QUITAR')
    comprueba(bytes(vm.pcic.r[0]) == ant and 'disco del sistema' in out, 'PCMCIA /QUITAR no la quita: es el disco del sistema')
    if red:
        hspred_3c(vm, red, nic, 10, ranura=2)
    vm = P.nueva_vm('pd6722')
    cf_de_la_bios(vm, 0x1F0)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba(r[0x0D] == 0 and not g and 'por la BIOS) y no hay' in txt, 'sin tarjeta de red, no se queda')
    vm = P.nueva_vm('pd6722')
    cf = cf_de_la_bios(vm, 0x100)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba(r[0x0D] == 1 and 'la tarjeta es la unidad X:' in txt and 'BIOS' not in txt,
              'una CF que dejó HSPPCM (100h, reinicio en caliente) se prepara como siempre')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    print('-- 3C589 y la NE2000 (Accton EN2216) a la vez: cada una con lo suyo, sin repetir puertos ni IRQ --')
    vm = P.nueva_vm('pd6722')
    ne = P.TarjetaRed(vm)
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(0, ne)
    vm.pcic.meter(1, nic)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('PCMCIA: red NE2000 (Accton EN2216) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt and
              'PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0320h, IRQ 11; la usará HSPRED.' in txt,
              'la NE2000 en 300h-31Fh (IRQ 10) y la 3Com en 320h (IRQ 11)')
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])


# -----------------------------------------------------------------------------
#  El puente del ThinkPad 380XD: TI PCI1131 (104C:AC15) o PCI1250A (AC16)
# -----------------------------------------------------------------------------
# Un PCI1131 como lo podría dejar la BIOS del 380XD: las IRQ de 16 bits por
# PCI (91h bit 4) y el modo de las IRQ «ISA» (92h = 02h, de las paralelas).
CFG_1131 = bytearray(P.CFG_OMNIBOOK)
CFG_1131[2:4] = struct.pack('<H', 0xAC15)
CFG_1131[0x91] = 0x30
CFG_1131[0x92] = 0x02
CFG_1131[0x93] = 0x00
CFG_1131 = bytes(CFG_1131)


class PuenteTI113x(P.PuenteCB):
    """El TI PCI1130/1131: la IREQ de las tarjetas va a PCI con el bit 4 del
    control de la tarjeta (91h), no con el 93h del PCI1250."""
    @property
    def cables(self):
        ok = all(struct.unpack_from('<H', c, 0x3E)[0] & 0x80 and c[0x92] & 0x06 and not c[0x91] & 0x10
                 for c in self.cfg)
        return self._cables if ok else set()

    @cables.setter
    def cables(self, v):
        self._cables = set(v)


def prueba_380xd(sys_, com, red):
    for nombre, cfg, clase, idtxt in (('TI PCI1131', CFG_1131, PuenteTI113x, '104C:AC15'),
                                      ('TI PCI1250', P.CFG_OMNIBOOK, P.PuenteCB, '104C:AC16')):
        print('-- 380XD: la 3C589D por el puente CardBus %s (%s) --' % (nombre, idtxt))
        vm = P.VM()
        vm.pci = {}
        vm.e820 = P.E820_OMNIBOOK
        vm.pcic = clase(vm, cfg)
        for fn, bdf in enumerate(P.PuenteCB.BDF):
            vm.pcidev[bdf] = (vm.pcic, fn)
        nic = Tarjeta3C589(vm)
        vm.pcic.meter(0, nic)
        r, txt, g = P.init_drv(vm, sys_)
        comprueba('PCMCIA: puente CardBus %s (%s) (id. 84h) en 03E0h, 2 ranuras.' % (nombre, idtxt) in txt,
                  'HSPPCM conoce el puente: «%s (%s)»' % (nombre, idtxt))
        if clase is PuenteTI113x:
            comprueba(vm.pcic.cfg[0][0x91] == 0x00 and vm.pcic.cfg[0][0x92] == 0x02,
                      'PCI1131: 91h sin la IRQ ni los cambios por PCI (30h -> 00h); 92h como estaba (02h)')
        comprueba('Ranura 1: tarjeta metida; encendida a 5 V, lista' in txt and vm.pcic.voltios[0] == 50,
                  'la 3C589D (solo 5 V) a 5 V por el zócalo')
        comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
                  'la 3Com en 300h con la IRQ 10 (llega por ISA) (%r)' % [x for x in txt.split('\r\n') if 'IRQ' in x][:4])
        if red:
            hspred_3c(vm, red, nic, 10)
        comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])


# -----------------------------------------------------------------------------
#  De punta a punta: CONFRED (DHCP), PING y DESCARGAR con «la red de casa»
# -----------------------------------------------------------------------------
IP_PC = bytes([10, 0, 2, 15])
IP_GW = bytes([10, 0, 2, 2])
IP_DNS = bytes([10, 0, 2, 3])
MAC_GW = bytes.fromhex('525400123502')


def csum(b):
    if len(b) & 1:
        b += b'\0'
    s = sum(struct.unpack('>%dH' % (len(b) // 2), b))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return ~s & 0xFFFF


def ip_pkt(src, dst, proto, datos, ident=[0]):
    ident[0] += 1
    h = struct.pack('>BBHHHBBH4s4s', 0x45, 0, 20 + len(datos), ident[0] & 0xFFFF, 0, 64, proto, 0, src, dst)
    h = h[:10] + struct.pack('>H', csum(h)) + h[12:]
    return h + datos


def tcp_seg(src, dst, sp, dp, seq, ack, flags, datos=b'', win=8192):
    h = struct.pack('>HHIIBBHHH', sp, dp, seq & 0xFFFFFFFF, ack & 0xFFFFFFFF, 5 << 4, flags, win, 0, 0)
    ps = src + dst + struct.pack('>BBH', 0, 6, len(h) + len(datos))
    c = csum(ps + h + datos)
    return h[:16] + struct.pack('>H', c) + h[18:] + datos


class RedDeCasa:
    """El router de casa (10.0.2.2): ARP, DHCP, eco ICMP y un servidor HTTP
    con un TCP sencillo (ventana del cliente, retransmisión si no llega el
    ACK). Contesta en el mismo momento en que la tarjeta envía."""

    def __init__(self, nic, archivos):
        self.nic = nic
        self.archivos = archivos
        self.dhcp = []
        self.ecos = 0
        self.mal = []
        self.con = {}
        self.cuenta_tcp = 0
        nic.al_enviar = self.llega

    def manda(self, dst_mac, tipo, datos):
        self.nic.recibe(dst_mac + MAC_GW + struct.pack('>H', tipo) + datos)

    def manda_ip(self, dst_mac, dst_ip, proto, datos, src=IP_GW):
        self.manda(dst_mac, 0x0800, ip_pkt(src, dst_ip, proto, datos))

    def llega(self, t):
        tipo = struct.unpack('>H', t[12:14])[0]
        src_mac = t[6:12]
        d = t[14:]
        if tipo == 0x0806:
            op = struct.unpack('>H', d[6:8])[0]
            spa, tpa = d[14:18], d[24:28]
            if op == 1 and tpa in (IP_GW, IP_DNS):
                self.manda(src_mac, 0x0806, struct.pack('>HHBBH', 1, 0x0800, 6, 4, 2) + MAC_GW + tpa + src_mac + spa)
            return
        if tipo != 0x0800:
            return
        ihl = (d[0] & 0x0F) * 4
        if csum(d[:ihl]) != 0:
            self.mal.append('suma de la cabecera IP')
        largo = struct.unpack('>H', d[2:4])[0]
        proto, sip, dip = d[9], d[12:16], d[16:20]
        p = d[ihl:largo]
        if proto == 17:
            sp, dp = struct.unpack('>HH', p[:4])
            if dp == 67:
                self.dhcp_pide(src_mac, p[8:])
        elif proto == 1 and p[0] == 8 and dip == IP_GW:
            if csum(p) != 0:
                self.mal.append('suma ICMP')
            self.ecos += 1
            r = b'\x00\x00\x00\x00' + p[4:]
            r = r[:2] + struct.pack('>H', csum(r)) + r[4:]
            self.manda_ip(src_mac, sip, 1, r)
        elif proto == 6 and dip == IP_GW:
            self.tcp(src_mac, sip, p)

    # ---- DHCP ----
    def dhcp_pide(self, mac, b):
        xid = b[4:8]
        opts = b[240:]
        tipo = None
        i = 0
        while i < len(opts) and opts[i] != 255:
            if opts[i] == 0:
                i += 1
                continue
            if opts[i] == 53:
                tipo = opts[i + 2]
            i += 2 + opts[i + 1]
        self.dhcp.append(tipo)
        resp = {1: 2, 3: 5}.get(tipo)
        if resp is None:
            return
        o = bytes([53, 1, resp, 54, 4]) + IP_GW + bytes([51, 4, 0, 1, 0x51, 0x80, 1, 4, 255, 255, 255, 0, 3, 4]) \
            + IP_GW + bytes([6, 4]) + IP_DNS + b'\xff'
        bootp = struct.pack('>BBBB4sHH4s4s4s4s16s64s128s4s', 2, 1, 6, 0, xid, 0, 0x8000, bytes(4), IP_PC,
                            IP_GW, bytes(4), mac.ljust(16, b'\0'), b'', b'', b'\x63\x82\x53\x63') + o
        udp = struct.pack('>HHHH', 67, 68, 8 + len(bootp), 0) + bootp
        self.manda(b'\xff' * 6, 0x0800, ip_pkt(IP_GW, b'\xff' * 4, 17, udp))

    # ---- TCP (servidor HTTP en el 80) ----
    def tcp(self, mac, ip, p):
        sp, dp, seq, ack, off, fl, win = struct.unpack('>HHIIBBH', p[:16])
        datos = p[(off >> 4) * 4:]
        ps = ip + IP_GW + struct.pack('>BBH', 0, 6, len(p))
        if csum(ps + p) != 0:
            self.mal.append('suma TCP')
        k = (sp, dp)
        c = self.con.get(k)
        if fl & 0x04:                   # RST
            self.con.pop(k, None)
            return
        if fl & 0x02:                   # SYN
            if dp != 80:
                self.manda_ip(mac, ip, 6, tcp_seg(IP_GW, ip, dp, sp, 0, seq + 1, 0x14))
                return
            self.cuenta_tcp += 1
            c = dict(mac=mac, ip=ip, iss=1000 * self.cuenta_tcp, rcv=seq + 1, peticion=b'', resp=None,
                     una=0, nxt=0, win=win, fin_env=False, cerrada=False)
            self.con[k] = c
            self.manda_ip(mac, ip, 6, tcp_seg(IP_GW, ip, dp, sp, c['iss'], c['rcv'], 0x12))
            return
        if c is None:
            return
        base = c['iss'] + 1
        if fl & 0x10:
            a = (ack - base) & 0xFFFFFFFF
            if a <= (c['nxt'] + (1 if c['fin_env'] else 0)) and a > c['una']:
                c['una'] = a
            c['win'] = win
        if datos and seq == c['rcv']:
            c['rcv'] += len(datos)
            c['peticion'] += datos
        if fl & 0x01 and seq + len(datos) == c['rcv']:
            c['rcv'] += 1
            c['cerrada'] = True
        if c['resp'] is None and b'\r\n\r\n' in c['peticion']:
            c['resp'] = self.http(c['peticion'])
        self.envia_tcp(k, c, ack_solo=bool(datos) or bool(fl & 0x01))
        if c['cerrada'] and c['fin_env'] and c['una'] > len(c['resp'] or b''):
            self.con.pop(k, None)

    def envia_tcp(self, k, c, ack_solo):
        sp, dp = k
        r = c['resp'] or b''
        base = c['iss'] + 1
        mandado = False
        # retransmitir desde lo no reconocido: lo que quepa en su ventana
        c['nxt'] = max(c['nxt'], c['una'])
        while c['resp'] is not None and c['nxt'] < len(r) and c['nxt'] - c['una'] < c['win']:
            n = min(1460, len(r) - c['nxt'], c['win'] - (c['nxt'] - c['una']))
            self.manda_ip(c['mac'], c['ip'], 6, tcp_seg(IP_GW, c['ip'], dp, sp, base + c['nxt'], c['rcv'], 0x18,
                                                       r[c['nxt']:c['nxt'] + n]))
            c['nxt'] += n
            mandado = True
        if c['resp'] is not None and c['nxt'] >= len(r) and not c['fin_env'] and c['una'] >= len(r):
            self.manda_ip(c['mac'], c['ip'], 6, tcp_seg(IP_GW, c['ip'], dp, sp, base + len(r), c['rcv'], 0x11))
            c['fin_env'] = True
            mandado = True
        if not mandado and ack_solo:
            self.manda_ip(c['mac'], c['ip'], 6, tcp_seg(IP_GW, c['ip'], dp, sp, base + c['nxt'], c['rcv'], 0x10))

    def http(self, pet):
        linea = pet.split(b'\r\n')[0].split(b' ')
        ruta = linea[1] if len(linea) > 1 else b'/'
        d = self.archivos.get(ruta.decode('latin-1'))
        if d is None:
            cuerpo = b'<html>no existe</html>'
            return b'HTTP/1.0 404 Not Found\r\nContent-Length: %d\r\n\r\n' % len(cuerpo) + cuerpo
        return b'HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %d\r\n\r\n' % len(d) + d


class VMRed(P.VM):
    """La máquina de pcic_sim con lo que piden CONFRED, PING y DESCARGAR al
    DOS (archivos en self.archivos, en la memoria) y el reloj en marcha."""

    def __init__(self):
        super().__init__()
        self.desconocidos = []
        self.reloj_libre = False

    def pasa(self, ms):
        self.ms += ms
        if not getattr(self, 'reloj_libre', False):
            super().pasa(0)

    def servicio(self, n, r, s):
        R = Y.ROFF
        pila = self.seg(s, 'ss') * 16 + (r[R['sp']] & 0xFFFF)
        ax = struct.unpack('<H', self.rmem(pila, 2))[0]
        ah, al = ax >> 8, ax & 0xFF
        fa = pila + 6
        bx, cx, dx = (r[R[k]] & 0xFFFF for k in ('bx', 'cx', 'dx'))

        def setr(k, v):
            if k == 'ax':
                self.wmem(pila, struct.pack('<H', v & 0xFFFF))
            else:
                r[R[k]] = (r[R[k]] & ~0xFFFF) | (v & 0xFFFF)

        def cf(c):
            self.wmem(fa, struct.pack('<H', (struct.unpack('<H', self.rmem(fa, 2))[0] & ~1) | c))

        ds = self.seg(s, 'ds')
        if n == 0x21:
            if ah == 0x3F:
                h = self.abiertos.get(bx)
                if h is None:
                    cf(1)
                    setr('ax', 6)
                    return None
                nombre, pos = h if isinstance(h, tuple) else (h, 0)
                d = self.archivos[nombre][pos:pos + cx]
                self.wmem(ds * 16 + dx, d)
                self.abiertos[bx] = (nombre, pos + len(d))
                setr('ax', len(d))
                cf(0)
                return None
            if ah == 0x40 and bx not in (1, 2):
                h = self.abiertos.get(bx)
                nombre = h[0] if isinstance(h, tuple) else h
                if nombre is None:
                    cf(1)
                    setr('ax', 6)
                    return None
                self.archivos[nombre] += self.rmem(ds * 16 + dx, cx)
                setr('ax', cx)
                cf(0)
                return None
            if ah in (0x3C, 0x3D):
                nombre = self.cadena(ds, dx).upper()
                if ah == 0x3D and nombre not in self.archivos:
                    cf(1)
                    setr('ax', 2)
                    return None
                if ah == 0x3C:
                    self.archivos[nombre] = bytearray()
                h = 5
                while h in self.abiertos:
                    h += 1
                self.abiertos[h] = (nombre, 0)
                setr('ax', h)
                cf(0)
                return None
            if ah == 0x42:
                h = self.abiertos.get(bx)
                if h is None:
                    cf(1)
                    setr('ax', 6)
                    return None
                nombre, pos = h
                d = struct.unpack('<i', struct.pack('<HH', dx, cx))[0]
                pos = [d, pos + d, len(self.archivos[nombre]) + d][al] if al < 3 else pos
                self.abiertos[bx] = (nombre, pos)
                setr('ax', pos & 0xFFFF)
                setr('dx', pos >> 16)
                cf(0)
                return None
            if ah == 0x3E:
                self.abiertos.pop(bx, None)
                cf(0)
                return None
            if ah == 0x41:
                nombre = self.cadena(ds, dx).upper()
                if self.archivos.pop(nombre, None) is None:
                    cf(1)
                    setr('ax', 2)
                else:
                    cf(0)
                return None
            if ah == 0x43:
                nombre = self.cadena(ds, dx).upper()
                if nombre in self.archivos:
                    setr('cx', 0x20)
                    cf(0)
                else:
                    cf(1)
                    setr('ax', 2)
                return None
            if ah == 0x56:
                a = self.cadena(ds, dx).upper()
                b = self.cadena(self.seg(s, 'es'), r[R['di']] & 0xFFFF).upper()
                if a not in self.archivos:
                    cf(1)
                    setr('ax', 2)
                    return None
                self.archivos[b] = self.archivos.pop(a)
                cf(0)
                return None
            if ah in (0x0B, 0x06, 0x0C, 0x44, 0x19, 0x47, 0x0E):
                if ah == 0x0B:
                    setr('ax', 0x0B00)
                elif ah == 0x06:
                    setr('ax', 0x0600)
                    self.wmem(fa, struct.pack('<H', struct.unpack('<H', self.rmem(fa, 2))[0] | 0x40))
                elif ah == 0x19:
                    setr('ax', 0x1902)
                elif ah == 0x44:
                    setr('dx', 0x80 if bx < 3 else 0)
                    cf(0)
                elif ah == 0x47:
                    self.wmem(ds * 16 + (r[R['si']] & 0xFFFF), b'\0')
                    cf(0)
                return None
            if ah not in (0x02, 0x09, 0x25, 0x35, 0x30, 0x31, 0x4C, 0x49, 0x58, 0x48, 0x4A, 0x42, 0x2A, 0x2C,
                          0x33, 0x0D):
                self.desconocidos.append('INT 21h AX=%04Xh' % ax)
        if n == 0x16:
            if ah in (0x01, 0x11):
                self.wmem(fa, struct.pack('<H', struct.unpack('<H', self.rmem(fa, 2))[0] | 0x40))
                setr('ax', 0)
                return None
            if ah in (0x02, 0x12):
                setr('ax', 0)
                return None
        return super().servicio(n, r, s)


def prueba_punta_a_punta(sys_, red, confred, ping, descargar):
    print('-- de punta a punta: HSPPCM + HSPRED con la 3C589D; CONFRED (DHCP), PING y DESCARGAR --')
    vm = VMRed()
    vm.pcic = P.PCIC(vm, 'pd6722', 2, False)
    nic = Tarjeta3C589(vm)
    vm.pcic.meter(0, nic)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt,
              'HSPPCM la deja lista (300h, IRQ 10)')
    grande = bytes((i * 31 + (i >> 8)) & 0xFF for i in range(150000))
    casa = RedDeCasa(nic, {'/PRUEBA.BIN': grande})
    vm.reloj_libre = True
    P.reloj_en_marcha(vm)
    fin, t = vm.programa(red, '', seg=0x3000)
    comprueba(fin == 'residente', 'HSPRED residente')
    vm.archivos = {}
    fin, t = vm.programa(confred, '', seg=0x7000)
    comprueba(fin == 'fin' and '10.0.2.15' in t and casa.dhcp[:2] == [1, 3],
              'CONFRED: DHCP (DISCOVER, REQUEST) da 10.0.2.15 (%r; %r)' % (t.replace('\r\n', ' | ')[-300:], casa.dhcp))
    fin, t = vm.programa(ping, '10.0.2.2 /N:3', seg=0x7000)
    comprueba(fin == 'fin' and casa.ecos == 3 and t.count('10.0.2.2') >= 3,
              'PING 10.0.2.2 /N:3: 3 ecos y sus respuestas (%r)' % t.replace('\r\n', ' | ')[-300:])
    fin, t = vm.programa(descargar, '/Y http://10.0.2.2/PRUEBA.BIN', seg=0x7000)
    d = bytes(vm.archivos.get('PRUEBA.BIN', b''))
    comprueba(fin == 'fin' and d == grande,
              'DESCARGAR de 150.000 octetos por HTTP, idéntico al original (%d octetos; %r)'
              % (len(d), t.replace('\r\n', ' | ')[-200:]))
    fin, t = vm.programa(descargar, '/Y http://10.0.2.2/no-existe.txt', seg=0x7000)
    comprueba('404' in t, 'DESCARGAR de algo que no existe: el 404 (%r)' % t.replace('\r\n', ' | ')[-160:])
    comprueba(not casa.mal, 'las sumas de IP, ICMP y TCP de lo que envía, bien (%s)' % casa.mal[:3])
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    comprueba(not nic.desbordes, 'sin tramas perdidas por FIFO lleno (%d)' % nic.desbordes)
    if vm.desconocidos:
        print('     (servicios del DOS sin hacer en la prueba: %s)' % sorted(set(vm.desconocidos)))


def main():
    hsppcm, com, red = sys.argv[1:4]
    sys_ = open(hsppcm, 'rb').read()
    c = open(com, 'rb').read()
    r = open(red, 'rb').read()
    print('3Com 3C589D simulada (KVM; tests/pcmcia/el3_sim.py):')
    prueba_tarjeta(sys_, c, r)
    prueba_380xd(sys_, c, r)
    if len(sys.argv) > 6:
        prueba_punta_a_punta(sys_, r, *(open(x, 'rb').read() for x in sys.argv[4:7]))
    print('%s' % ('BIEN' if not P.FALLOS else 'MAL: %d' % P.FALLOS))
    P.subprocess.run(['rm', '-rf', P.TMP])
    sys.exit(1 if P.FALLOS else 0)


if __name__ == '__main__':
    main()
