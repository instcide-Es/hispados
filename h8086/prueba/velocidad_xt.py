#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""Las referencias de VELOCIDA: cuánto da un IBM PC-XT (8088 a 4,77 MHz).

Ejecuta el propio VELOCIDA.COM (sus rutinas de prueba y su banco, tal cual)
en un 8088 de mentira que cuenta los ciclos como el de verdad:

  - el tiempo de cada instrucción, el del manual de Intel del 8086 (el de
    las direcciones, EA, aparte), con 4 ciclos más por cada palabra que lee o
    escribe en la memoria: el 8088 la pasa en dos veces por su bus de 8 bits;
  - la cola: el 8088 lee por delante hasta 4 octetos del programa, uno cada
    4 ciclos, cuando el bus está libre. Si la instrucción siguiente aún no ha
    llegado, se espera: en el 8088 las instrucciones cortas van al paso del
    bus, no al de sus ciclos (lo que PCjs, por ejemplo, no cuenta);
  - un salto vacía la cola;
  - el refresco de la memoria del XT: el canal 0 del DMA se lleva el bus
    REFRESCO ciclos cada 72 (el canal 1 del 8253 lo pide cada 18 tics);
  - la interrupción del reloj (18,2 veces por segundo): IRQ_CICLOS ciclos.

uso:  velocidad_xt.py VELOCIDA.COM VELOCIDA.MAP        las referencias
      velocidad_xt.py VELOCIDA.COM VELOCIDA.MAP /C     lo de «VELOCIDA /C»
"""
import sys

REFRESCO = 5            # ciclos del bus que se lleva cada refresco (4 + el relevo)
IRQ_CICLOS = 650        # la INT 8 de la BIOS del XT (y la 1Ch vacía)
COLA = 4                # octetos de la cola del 8088
SEG = 0x1000            # donde se carga el .COM


class Fallo(Exception):
    pass


def popcount(x):
    return bin(x).count('1')


class CPU:
    def __init__(self, com, mapa):
        self.m = bytearray(1 << 20)
        self.m[SEG * 16 + 0x100:SEG * 16 + 0x100 + len(com)] = com
        self.sim = mapa
        self.r = [0] * 8            # AX CX DX BX SP BP SI DI
        self.s = [SEG, SEG, SEG, SEG]  # ES CS SS DS
        self.ip = 0x100
        self.f = dict(C=0, P=0, A=0, Z=0, S=0, T=0, I=1, D=0, O=0)
        # el tiempo
        self.t = 0              # el de la unidad de ejecución
        self.q = []             # cuándo llegó cada octeto que hay en la cola
        self.bus = 0            # cuándo queda libre el bus
        self.puede = 0          # desde cuándo puede leer por delante
        self.dma = 0            # cuándo se pide el refresco siguiente
        self.irq_sig = 4 * 65536
        self.irq_pend = False
        self.latch = None
        self.n_instr = 0

    # ---- la memoria ----
    def fis(self, seg, off):
        return (self.s[seg] * 16 + (off & 0xFFFF)) & 0xFFFFF

    def lb(self, seg, off):
        return self.m[self.fis(seg, off)]

    def lw(self, seg, off):
        return self.m[self.fis(seg, off)] | (self.m[self.fis(seg, off + 1)] << 8)

    def eb(self, seg, off, v):
        self.m[self.fis(seg, off)] = v & 0xFF

    def ew(self, seg, off, v):
        self.m[self.fis(seg, off)] = v & 0xFF
        self.m[self.fis(seg, off + 1)] = (v >> 8) & 0xFF

    # ---- el bus y la cola ----
    def bus_op(self, s, largo):
        """un ciclo de bus de `largo` ciclos que se pide en `s`: cuándo
        empieza. Antes van los refrescos que se hayan pedido (el DMA manda)"""
        while True:
            ini = max(s, self.bus)
            if self.dma <= ini:
                self.bus = max(self.bus, self.dma) + REFRESCO
                self.dma += 72
                continue
            self.bus = ini + largo
            return ini

    def llena(self, hasta):
        """las lecturas por delante que pueden empezar antes de `hasta`"""
        while len(self.q) < COLA:
            ini = max(self.bus, self.puede)
            if ini >= hasta:
                return
            ini = self.bus_op(ini, 4)
            self.q.append(ini + 4)

    def toma(self):
        """la unidad de ejecución toma el octeto siguiente de la cola:
        cuándo lo tiene"""
        self.llena(self.t + 1)
        if not self.q:
            ini = self.bus_op(max(self.bus, self.puede), 4)
            self.q.append(ini + 4)
        llena = len(self.q) == COLA
        t = max(self.t, self.q.pop(0))
        if llena:
            self.puede = max(self.puede, t)   # (ahora hay hueco)
        self.t = t
        return t

    def transfiere(self, cuando, octetos):
        """la unidad de ejecución usa el bus desde `cuando`: cuándo acaba"""
        self.llena(cuando)
        for _ in range(octetos):
            cuando = self.bus_op(cuando, 4) + 4
        return cuando

    def vacia(self, cuando):
        self.q = []
        self.puede = max(self.puede, cuando)

    # ---- las banderas ----
    def logicas(self, v, w):
        m = 0xFFFF if w else 0xFF
        v &= m
        self.f['C'] = 0
        self.f['O'] = 0
        self.szp(v, w)
        return v

    def szp(self, v, w):
        m = 0xFFFF if w else 0xFF
        v &= m
        self.f['Z'] = int(v == 0)
        self.f['S'] = int(bool(v & (0x8000 if w else 0x80)))
        self.f['P'] = int(popcount(v & 0xFF) % 2 == 0)

    def suma(self, a, b, c, w):
        m = 0xFFFF if w else 0xFF
        sb = 0x8000 if w else 0x80
        r = a + b + c
        self.f['C'] = int(r > m)
        self.f['A'] = int(((a & 0xF) + (b & 0xF) + c) > 0xF)
        self.f['O'] = int(bool((~(a ^ b) & (a ^ r)) & sb))
        self.szp(r, w)
        return r & m

    def resta(self, a, b, c, w):
        m = 0xFFFF if w else 0xFF
        sb = 0x8000 if w else 0x80
        r = a - b - c
        self.f['C'] = int(r < 0)
        self.f['A'] = int(((a & 0xF) - (b & 0xF) - c) < 0)
        self.f['O'] = int(bool(((a ^ b) & (a ^ r)) & sb))
        self.szp(r, w)
        return r & m

    def alu(self, op, a, b, w):
        if op == 0: return self.suma(a, b, 0, w)
        if op == 1: return self.logicas(a | b, w)
        if op == 2: return self.suma(a, b, self.f['C'], w)
        if op == 3: return self.resta(a, b, self.f['C'], w)
        if op == 4: return self.logicas(a & b, w)
        if op == 5: return self.resta(a, b, 0, w)
        if op == 6: return self.logicas(a ^ b, w)
        if op == 7:
            self.resta(a, b, 0, w)
            return None
        raise Fallo('alu')

    def banderas(self):
        f = self.f
        return (f['C'] | 2 | (f['P'] << 2) | (f['A'] << 4) | (f['Z'] << 6) | (f['S'] << 7) |
                (f['T'] << 8) | (f['I'] << 9) | (f['D'] << 10) | (f['O'] << 11) | 0xF000)

    def pon_banderas(self, v):
        for k, b in (('C', 0), ('P', 2), ('A', 4), ('Z', 6), ('S', 7), ('T', 8), ('I', 9), ('D', 10), ('O', 11)):
            self.f[k] = (v >> b) & 1

    # ---- registros ----
    def r8(self, i):
        return (self.r[i & 3] >> (8 if i & 4 else 0)) & 0xFF

    def p8(self, i, v):
        j = i & 3
        if i & 4:
            self.r[j] = (self.r[j] & 0x00FF) | ((v & 0xFF) << 8)
        else:
            self.r[j] = (self.r[j] & 0xFF00) | (v & 0xFF)

    def rr(self, i, w):
        return self.r[i] if w else self.r8(i)

    def pr(self, i, v, w):
        if w:
            self.r[i] = v & 0xFFFF
        else:
            self.p8(i, v)

    # ---- el programa ----
    def lee_ip(self):
        v = self.lb(1, self.ip)
        self.ip = (self.ip + 1) & 0xFFFF
        self.nbytes += 1
        return v

    def lee_ipw(self):
        v = self.lee_ip()
        return v | (self.lee_ip() << 8)

    def modrm(self):
        b = self.lee_ip()
        mod, reg, rm = b >> 6, (b >> 3) & 7, b & 7
        if mod == 3:
            return mod, reg, rm, None, 0
        r = self.r
        bases = [(r[3] + r[6], 7), (r[3] + r[7], 8), (r[5] + r[6], 8), (r[5] + r[7], 7),
                 (r[6], 5), (r[7], 5), (r[5], 5), (r[3], 5)]
        seg = 2 if rm in (2, 3, 6) else 3
        if mod == 0 and rm == 6:
            off = self.lee_ipw()
            ea = 6
            seg = 3
        else:
            off, ea = bases[rm]
            if mod == 1:
                d = self.lee_ip()
                off += d - 256 if d & 0x80 else d
                ea += 4 if rm in (4, 5, 6, 7) else 4
            elif mod == 2:
                off += self.lee_ipw()
                ea += 4
        if self.sobre is not None:
            seg = self.sobre
            ea += 2
        return mod, reg, rm, (seg, off & 0xFFFF), ea

    def lee_rm(self, mrm, w):
        mod, reg, rm, dir, ea = mrm
        if dir is None:
            return self.rr(rm, w)
        return self.lw(*dir) if w else self.lb(*dir)

    def esc_rm(self, mrm, v, w):
        mod, reg, rm, dir, ea = mrm
        if dir is None:
            self.pr(rm, v, w)
        elif w:
            self.ew(*dir, v)
        else:
            self.eb(*dir, v)

    def push(self, v):
        self.r[4] = (self.r[4] - 2) & 0xFFFF
        self.ew(2, self.r[4], v)

    def pop(self):
        v = self.lw(2, self.r[4])
        self.r[4] = (self.r[4] + 2) & 0xFFFF
        return v

    def cond(self, c):
        f = self.f
        v = [f['O'], f['C'], f['Z'], f['C'] | f['Z'], f['S'], f['P'],
             int(f['S'] != f['O']), int(f['Z'] or f['S'] != f['O'])][c >> 1]
        return bool(v) ^ bool(c & 1)

    # ---- los puertos (8253 y 8259) ----
    def pit_cuenta(self):
        return (-(self.t // 4)) & 0xFFFF

    def puerto_in(self, p):
        if p == 0x40:
            if self.latch is None:
                self.latch = [self.pit_cuenta() & 0xFF, self.pit_cuenta() >> 8]
            v = self.latch.pop(0)
            if not self.latch:
                self.latch = None
            return v
        if p == 0x20:
            return 1 if self.irq_pend else 0
        raise Fallo('IN %X' % p)

    def puerto_out(self, p, v):
        if p == 0x43:
            if v == 0:
                c = self.pit_cuenta()
                self.latch = [c & 0xFF, c >> 8]
            return
        if p in (0x40, 0x20):
            return
        raise Fallo('OUT %X' % p)

    # ---- una instrucción ----
    def paso(self):
        # la interrupción del reloj
        if self.t >= self.irq_sig:
            self.irq_sig += 4 * 65536
            self.irq_pend = True
        if self.irq_pend and self.f['I']:
            self.irq_pend = False
            self.t += IRQ_CICLOS
            self.vacia(self.t)
            ticks = self.m[0x46C] | (self.m[0x46D] << 8)
            ticks = (ticks + 1) & 0xFFFF
            self.m[0x46C] = ticks & 0xFF
            self.m[0x46D] = ticks >> 8
        self.n_instr += 1
        self.sobre = None
        self.nbytes = 0
        rep = None
        t_ini = None
        ip0 = self.ip
        # los prefijos
        while True:
            op = self.lee_ip()
            if op in (0x26, 0x2E, 0x36, 0x3E):
                self.sobre = (op >> 3) & 3
                continue
            if op in (0xF2, 0xF3):
                rep = op
                continue
            break
        res = self.ejecuta(op, rep)
        return res

    def tiempo(self, nbytes, ciclos, lecturas=0, escrituras=0, salto=False, tras_lect=None):
        """lleva el tiempo de la instrucción que se acaba de ejecutar:
        nbytes del programa, `ciclos` los del 8088 (con lo de sus
        transferencias), y cuántos octetos lee y escribe en la memoria"""
        t0 = None
        for i in range(nbytes):
            t = self.toma()
            if t0 is None:
                t0 = t
        tb = self.t
        fin = max(t0 + ciclos, tb + 1)
        trans = lecturas + escrituras
        if trans:
            # las lecturas, en cuanto están las direcciones; las escrituras,
            # al final
            cuerpo = ciclos - 4 * trans
            pide = max(tb, t0 + max(0, (tras_lect if tras_lect is not None else cuerpo // 2)))
            fin_t = pide
            if lecturas:
                fin_t = self.transfiere(pide, lecturas)
            if escrituras:
                pide_e = max(fin_t, t0 + ciclos - 4 * escrituras)
                fin_t = self.transfiere(pide_e, escrituras)
            fin = max(fin, fin_t)
        if salto:
            # la cola se vacía; se empieza a leer el destino 4 ciclos antes
            # del final (el manual cuenta esa primera lectura en el salto)
            self.vacia(max(fin - 4, tb))
        self.t = fin

    def iteracion(self, ciclos, lecturas, escrituras):
        """una vuelta de una instrucción de cadena con REP (sin octetos)"""
        t0 = self.t
        fin = t0 + ciclos
        pide = t0 + 2
        fin_t = pide
        if lecturas:
            fin_t = self.transfiere(pide, lecturas)
        if escrituras:
            fin_t = self.transfiere(max(fin_t, fin - 4 * escrituras), escrituras)
        self.t = max(fin, fin_t)

    def ejecuta(self, op, rep):
        r = self.r
        nb = lambda: self.nbytes
        w = op & 1
        # ALU r/m,r y r,r/m
        if op < 0x40 and (op & 7) < 4:
            k = op >> 3
            mrm = self.modrm()
            d = (op >> 1) & 1
            a = self.lee_rm(mrm, w)
            b = self.rr(mrm[1], w)
            if d:
                a, b = b, a
            v = self.alu(k, a, b, w)
            mem = mrm[3] is not None
            n = 2 if w else 1
            if v is not None:
                if d:
                    self.pr(mrm[1], v, w)
                else:
                    self.esc_rm(mrm, v, w)
            if not mem:
                self.tiempo(nb(), 3)
            elif d or k == 7:
                self.tiempo(nb(), 9 + mrm[4] + 4 * (w), lecturas=n)
            else:
                self.tiempo(nb(), 16 + mrm[4] + 8 * w, lecturas=n, escrituras=n)
            return
        if op < 0x40 and (op & 7) in (4, 5):
            k = op >> 3
            if w:
                b = self.lee_ipw()
                v = self.alu(k, r[0], b, 1)
                if v is not None:
                    r[0] = v
            else:
                b = self.lee_ip()
                v = self.alu(k, r[0] & 0xFF, b, 0)
                if v is not None:
                    self.p8(0, v)
            self.tiempo(nb(), 4)
            return
        if op in (0x06, 0x0E, 0x16, 0x1E):
            self.push(self.s[op >> 3])
            self.tiempo(nb(), 14, escrituras=2)
            return
        if op in (0x07, 0x17, 0x1F):
            self.s[op >> 3] = self.pop()
            self.tiempo(nb(), 12, lecturas=2)
            return
        if 0x40 <= op <= 0x4F:
            i = op & 7
            c = self.f['C']
            if op < 0x48:
                r[i] = self.suma(r[i], 1, 0, 1)
            else:
                r[i] = self.resta(r[i], 1, 0, 1)
            self.f['C'] = c
            self.tiempo(nb(), 2)
            return
        if 0x50 <= op <= 0x57:
            v = r[op & 7]
            if op == 0x54:
                v = (v - 2) & 0xFFFF
            self.push(v)
            self.tiempo(nb(), 15, escrituras=2)
            return
        if 0x58 <= op <= 0x5F:
            r[op & 7] = self.pop()
            self.tiempo(nb(), 12, lecturas=2)
            return
        if 0x70 <= op <= 0x7F:
            d = self.lee_ip()
            if self.cond(op & 15):
                self.ip = (self.ip + (d - 256 if d & 0x80 else d)) & 0xFFFF
                self.tiempo(nb(), 16, salto=True)
            else:
                self.tiempo(nb(), 4)
            return
        if op in (0x80, 0x81, 0x83):
            mrm = self.modrm()
            k = mrm[1]
            if op == 0x81:
                b = self.lee_ipw()
            else:
                b = self.lee_ip()
                if op == 0x83 and b & 0x80:
                    b |= 0xFF00
            a = self.lee_rm(mrm, w)
            v = self.alu(k, a, b, w)
            if v is not None:
                self.esc_rm(mrm, v, w)
            n = 2 if w else 1
            if mrm[3] is None:
                self.tiempo(nb(), 4)
            elif k == 7:
                self.tiempo(nb(), 10 + mrm[4] + 4 * w, lecturas=n)
            else:
                self.tiempo(nb(), 17 + mrm[4] + 8 * w, lecturas=n, escrituras=n)
            return
        if op in (0x84, 0x85):
            mrm = self.modrm()
            self.logicas(self.lee_rm(mrm, w) & self.rr(mrm[1], w), w)
            if mrm[3] is None:
                self.tiempo(nb(), 3)
            else:
                self.tiempo(nb(), 9 + mrm[4] + 4 * w, lecturas=2 if w else 1)
            return
        if op in (0x86, 0x87):
            mrm = self.modrm()
            a = self.lee_rm(mrm, w)
            b = self.rr(mrm[1], w)
            self.esc_rm(mrm, b, w)
            self.pr(mrm[1], a, w)
            if mrm[3] is None:
                self.tiempo(nb(), 4)
            else:
                n = 2 if w else 1
                self.tiempo(nb(), 17 + mrm[4] + 8 * w, lecturas=n, escrituras=n)
            return
        if 0x88 <= op <= 0x8B:
            mrm = self.modrm()
            n = 2 if w else 1
            if op & 2:
                self.pr(mrm[1], self.lee_rm(mrm, w), w)
                if mrm[3] is None:
                    self.tiempo(nb(), 2)
                else:
                    self.tiempo(nb(), 8 + mrm[4] + 4 * w, lecturas=n)
            else:
                self.esc_rm(mrm, self.rr(mrm[1], w), w)
                if mrm[3] is None:
                    self.tiempo(nb(), 2)
                else:
                    self.tiempo(nb(), 9 + mrm[4] + 4 * w, escrituras=n)
            return
        if op == 0x8C:
            mrm = self.modrm()
            self.esc_rm(mrm, self.s[mrm[1] & 3], 1)
            self.tiempo(nb(), 2 if mrm[3] is None else 13 + mrm[4], escrituras=0 if mrm[3] is None else 2)
            return
        if op == 0x8E:
            mrm = self.modrm()
            self.s[mrm[1] & 3] = self.lee_rm(mrm, 1)
            self.tiempo(nb(), 2 if mrm[3] is None else 12 + mrm[4], lecturas=0 if mrm[3] is None else 2)
            return
        if op == 0x8D:
            mrm = self.modrm()
            r[mrm[1]] = mrm[3][1]
            self.tiempo(nb(), 2 + mrm[4])
            return
        if op == 0x90:
            self.tiempo(nb(), 3)
            return
        if 0x91 <= op <= 0x97:
            i = op & 7
            r[0], r[i] = r[i], r[0]
            self.tiempo(nb(), 3)
            return
        if op == 0x98:
            r[0] = (r[0] & 0xFF) | (0xFF00 if r[0] & 0x80 else 0)
            self.tiempo(nb(), 2)
            return
        if op == 0x99:
            r[2] = 0xFFFF if r[0] & 0x8000 else 0
            self.tiempo(nb(), 5)
            return
        if op == 0x9C:
            self.push(self.banderas())
            self.tiempo(nb(), 14, escrituras=2)
            return
        if op == 0x9D:
            self.pon_banderas(self.pop())
            self.tiempo(nb(), 12, lecturas=2)
            return
        if op in (0xA0, 0xA1):
            a = self.lee_ipw()
            seg = 3 if self.sobre is None else self.sobre
            if w:
                r[0] = self.lw(seg, a)
            else:
                self.p8(0, self.lb(seg, a))
            self.tiempo(nb(), 10 + 4 * w, lecturas=2 if w else 1)
            return
        if op in (0xA2, 0xA3):
            a = self.lee_ipw()
            seg = 3 if self.sobre is None else self.sobre
            if w:
                self.ew(seg, a, r[0])
            else:
                self.eb(seg, a, r[0])
            self.tiempo(nb(), 10 + 4 * w, escrituras=2 if w else 1)
            return
        if op in (0xA8, 0xA9):
            b = self.lee_ipw() if w else self.lee_ip()
            self.logicas(self.rr(0, w) & b, w)
            self.tiempo(nb(), 4)
            return
        if 0xA4 <= op <= 0xAF and op not in (0xA8, 0xA9):
            return self.cadena(op, rep)
        if 0xB0 <= op <= 0xBF:
            if op < 0xB8:
                self.p8(op & 7, self.lee_ip())
            else:
                r[op & 7] = self.lee_ipw()
            self.tiempo(nb(), 4)
            return
        if op == 0xC3:
            self.ip = self.pop()
            self.tiempo(nb(), 12, lecturas=2, salto=True)
            return
        if op in (0xC6, 0xC7):
            mrm = self.modrm()
            v = self.lee_ipw() if w else self.lee_ip()
            self.esc_rm(mrm, v, w)
            if mrm[3] is None:
                self.tiempo(nb(), 4)
            else:
                self.tiempo(nb(), 10 + mrm[4] + 4 * w, escrituras=2 if w else 1)
            return
        if 0xD0 <= op <= 0xD3:
            mrm = self.modrm()
            k = mrm[1]
            n = r[1] & 0xFF if op & 2 else 1
            v = self.lee_rm(mrm, w)
            v = self.desplaza(k, v, n, w)
            self.esc_rm(mrm, v, w)
            if mrm[3] is None:
                self.tiempo(nb(), 8 + 4 * n if op & 2 else 2)
            else:
                b = 2 if w else 1
                self.tiempo(nb(), (20 + 4 * n if op & 2 else 15) + mrm[4] + 8 * w, lecturas=b, escrituras=b)
            return
        if op == 0xD7:
            seg = 3 if self.sobre is None else self.sobre
            self.p8(0, self.lb(seg, r[3] + (r[0] & 0xFF)))
            self.tiempo(nb(), 11, lecturas=1)
            return
        if op in (0xE0, 0xE1, 0xE2, 0xE3):
            d = self.lee_ip()
            d = d - 256 if d & 0x80 else d
            if op == 0xE3:
                salta = r[1] == 0
                ciclos = (18, 6)
            else:
                r[1] = (r[1] - 1) & 0xFFFF
                salta = r[1] != 0
                if op == 0xE0:
                    salta = salta and not self.f['Z']
                elif op == 0xE1:
                    salta = salta and self.f['Z']
                ciclos = (17, 5) if op == 0xE2 else (18, 6)
            if salta:
                self.ip = (self.ip + d) & 0xFFFF
                self.tiempo(nb(), ciclos[0], salto=True)
            else:
                self.tiempo(nb(), ciclos[1])
            return
        if op in (0xE4, 0xE5):
            p = self.lee_ip()
            self.p8(0, self.puerto_in(p))
            self.tiempo(nb(), 11)
            return
        if op in (0xE6, 0xE7):
            p = self.lee_ip()
            self.puerto_out(p, r[0] & 0xFF)
            self.tiempo(nb(), 11)
            return
        if op == 0xEC:
            self.p8(0, self.puerto_in(r[2]))
            self.tiempo(nb(), 9)
            return
        if op == 0xEE:
            self.puerto_out(r[2], r[0] & 0xFF)
            self.tiempo(nb(), 9)
            return
        if op == 0xE8:
            d = self.lee_ipw()
            self.push(self.ip)
            self.ip = (self.ip + d) & 0xFFFF
            self.tiempo(nb(), 23, escrituras=2, salto=True)
            return
        if op == 0xE9:
            d = self.lee_ipw()
            self.ip = (self.ip + d) & 0xFFFF
            self.tiempo(nb(), 15, salto=True)
            return
        if op == 0xEB:
            d = self.lee_ip()
            self.ip = (self.ip + (d - 256 if d & 0x80 else d)) & 0xFFFF
            self.tiempo(nb(), 15, salto=True)
            return
        if op in (0xF6, 0xF7):
            return self.grupo3(w)
        if op in (0xF8, 0xF9):
            self.f['C'] = op & 1
            self.tiempo(nb(), 2)
            return
        if op in (0xFA, 0xFB):
            self.f['I'] = op & 1
            self.tiempo(nb(), 2)
            return
        if op in (0xFC, 0xFD):
            self.f['D'] = op & 1
            self.tiempo(nb(), 2)
            return
        if op == 0xFE:
            mrm = self.modrm()
            v = self.lee_rm(mrm, 0)
            c = self.f['C']
            v = self.suma(v, 1, 0, 0) if mrm[1] == 0 else self.resta(v, 1, 0, 0)
            self.f['C'] = c
            self.esc_rm(mrm, v, 0)
            if mrm[3] is None:
                self.tiempo(nb(), 3)
            else:
                self.tiempo(nb(), 15 + mrm[4], lecturas=1, escrituras=1)
            return
        if op == 0xFF:
            mrm = self.modrm()
            k = mrm[1]
            mem = mrm[3] is not None
            if k in (0, 1):
                v = self.lee_rm(mrm, 1)
                c = self.f['C']
                v = self.suma(v, 1, 0, 1) if k == 0 else self.resta(v, 1, 0, 1)
                self.f['C'] = c
                self.esc_rm(mrm, v, 1)
                if mem:
                    self.tiempo(nb(), 23 + mrm[4], lecturas=2, escrituras=2)
                else:
                    self.tiempo(nb(), 2)
                return
            if k == 2:
                dest = self.lee_rm(mrm, 1)
                self.push(self.ip)
                self.ip = dest
                if mem:
                    self.tiempo(nb(), 29 + mrm[4], lecturas=2, escrituras=2, salto=True)
                else:
                    self.tiempo(nb(), 20, escrituras=2, salto=True)
                return
            if k == 4:
                self.ip = self.lee_rm(mrm, 1)
                if mem:
                    self.tiempo(nb(), 22 + mrm[4], lecturas=2, salto=True)
                else:
                    self.tiempo(nb(), 11, salto=True)
                return
            if k == 6:
                self.push(self.lee_rm(mrm, 1))
                self.tiempo(nb(), 24 + mrm[4] if mem else 15, lecturas=2 if mem else 0, escrituras=2)
                return
        if op == 0x9E:  # SAHF
            self.pon_banderas((self.banderas() & 0xFF00) | ((r[0] >> 8) & 0xD5))
            self.tiempo(nb(), 4)
            return
        if op == 0x9F:  # LAHF
            self.p8(4, self.banderas() & 0xFF)
            self.tiempo(nb(), 4)
            return
        raise Fallo('instrucción %02X en %04X' % (op, self.ip - 1))

    def desplaza(self, k, v, n, w):
        bits = 16 if w else 8
        m = (1 << bits) - 1
        if n == 0:
            return v
        c = self.f['C']
        for _ in range(n):
            if k == 4 or k == 6:   # SHL
                c = (v >> (bits - 1)) & 1
                v = (v << 1) & m
            elif k == 5:           # SHR
                c = v & 1
                v >>= 1
            elif k == 7:           # SAR
                c = v & 1
                v = (v >> 1) | (v & (1 << (bits - 1)))
            elif k == 0:           # ROL
                c = (v >> (bits - 1)) & 1
                v = ((v << 1) | c) & m
            elif k == 1:           # ROR
                c = v & 1
                v = (v >> 1) | (c << (bits - 1))
            elif k == 2:           # RCL
                nc = (v >> (bits - 1)) & 1
                v = ((v << 1) | c) & m
                c = nc
            elif k == 3:           # RCR
                nc = v & 1
                v = (v >> 1) | (c << (bits - 1))
                c = nc
        self.f['C'] = c
        if k >= 4:
            self.szp(v, w)
        return v

    def grupo3(self, w):
        r = self.r
        mrm = self.modrm()
        k = mrm[1]
        mem = mrm[3] is not None
        ea = mrm[4]
        nb = self.nbytes
        b = 2 if w else 1
        if k == 0:
            v = self.lee_ipw() if w else self.lee_ip()
            self.logicas(self.lee_rm(mrm, w) & v, w)
            self.tiempo(self.nbytes, 11 + ea + 4 * w if mem else 5, lecturas=b if mem else 0)
            return
        v = self.lee_rm(mrm, w)
        if k in (2, 3):
            if k == 2:
                self.esc_rm(mrm, ~v, w)
            else:
                self.esc_rm(mrm, self.resta(0, v, 0, w), w)
            self.tiempo(nb, 16 + ea + 8 * w if mem else 3, lecturas=b if mem else 0, escrituras=b if mem else 0)
            return
        if k == 4:   # MUL
            if w:
                p = r[0] * v
                r[0] = p & 0xFFFF
                r[2] = p >> 16
                self.f['C'] = self.f['O'] = int(r[2] != 0)
                ciclos = 118 + popcount(v)
            else:
                p = (r[0] & 0xFF) * v
                r[0] = p & 0xFFFF
                self.f['C'] = self.f['O'] = int((p >> 8) != 0)
                ciclos = 70 + popcount(v)
            if mem:
                ciclos += 6 + ea + 4 * w
            self.tiempo(nb, ciclos, lecturas=b if mem else 0)
            return
        if k == 6:   # DIV
            if v == 0:
                raise Fallo('división por cero')
            if w:
                n = (r[2] << 16) | r[0]
                q, rr = divmod(n, v)
                if q > 0xFFFF:
                    raise Fallo('desborda DIV')
                r[0], r[2] = q, rr
                ciclos = 144 + popcount(q) + 2
            else:
                n = r[0]
                q, rr = divmod(n, v)
                if q > 0xFF:
                    raise Fallo('desborda DIV')
                r[0] = q | (rr << 8)
                ciclos = 80 + popcount(q) + 1
            if mem:
                ciclos += 6 + ea + 4 * w
            self.tiempo(nb, ciclos, lecturas=b if mem else 0)
            return
        raise Fallo('grupo 3: %d' % k)

    def cadena(self, op, rep):
        r = self.r
        w = op & 1
        n = 2 if w else 1
        paso = -n if self.f['D'] else n
        seg = 3 if self.sobre is None else self.sobre
        k = op & 0xFE
        # (MOVS, CMPS, STOS, LODS, SCAS): ciclos sueltos, con REP, y lo que
        # lee y escribe cada vez (el 8088: +4 por palabra transferida)
        tabla = {0xA4: (18, 17, n, n), 0xA6: (22, 22, 2 * n, 0), 0xAA: (11, 10, 0, n),
                 0xAC: (12, 13, n, 0), 0xAE: (15, 15, n, 0)}
        suelto, conrep, lee, esc = tabla[k]
        extra = 4 * w * ((lee + esc) // n)
        if rep is None:
            self.una_cadena(k, w, seg, paso)
            self.tiempo(self.nbytes, suelto + extra, lecturas=lee, escrituras=esc, tras_lect=2)
            return
        # con REP: la instrucción se toma una vez (9 ciclos), y cada vuelta va
        # aparte (la cola, mientras, se llena)
        self.tiempo(self.nbytes, 9)
        while r[1]:
            self.una_cadena(k, w, seg, paso)
            r[1] = (r[1] - 1) & 0xFFFF
            self.iteracion(conrep + extra, lee, esc)
            if k in (0xA6, 0xAE):
                if rep == 0xF3 and not self.f['Z']:
                    break
                if rep == 0xF2 and self.f['Z']:
                    break

    def una_cadena(self, k, w, seg, paso):
        r = self.r
        if k == 0xA4:
            v = self.lw(seg, r[6]) if w else self.lb(seg, r[6])
            (self.ew if w else self.eb)(0, r[7], v)
            r[6] = (r[6] + paso) & 0xFFFF
            r[7] = (r[7] + paso) & 0xFFFF
        elif k == 0xA6:
            a = self.lw(seg, r[6]) if w else self.lb(seg, r[6])
            b = self.lw(0, r[7]) if w else self.lb(0, r[7])
            self.resta(a, b, 0, w)
            r[6] = (r[6] + paso) & 0xFFFF
            r[7] = (r[7] + paso) & 0xFFFF
        elif k == 0xAA:
            (self.ew if w else self.eb)(0, r[7], self.rr(0, w))
            r[7] = (r[7] + paso) & 0xFFFF
        elif k == 0xAC:
            self.pr(0, self.lw(seg, r[6]) if w else self.lb(seg, r[6]), w)
            r[6] = (r[6] + paso) & 0xFFFF
        elif k == 0xAE:
            b = self.lw(0, r[7]) if w else self.lb(0, r[7])
            self.resta(self.rr(0, w), b, 0, w)
            r[7] = (r[7] + paso) & 0xFFFF

    # ---- llamar a una rutina del programa ----
    def llama(self, nombre, ax=0, bx=0, dx=0, limite=10 ** 8):
        self.r[0], self.r[3], self.r[2] = ax, bx, dx
        self.push(0xFFF0)          # la vuelta: aquí se para
        self.ip = self.sim[nombre]
        self.vacia(self.t)
        while self.ip != 0xFFF0:
            self.paso()
            if self.n_instr > limite:
                raise Fallo('no acaba')


def lee_mapa(f):
    sim = {}
    for l in open(f, encoding='latin-1'):
        p = l.split()
        if len(p) == 3 and all(c in '0123456789ABCDEFabcdef' for c in p[0] + p[1]):
            try:
                sim[p[2]] = int(p[1], 16) & 0xFFFF
            except ValueError:
                pass
    return sim


def nueva(com, sim):
    c = CPU(com, sim)
    # lo que hace el principio del programa: lo que no va en el archivo, a
    # cero, la pila y crudo_i
    a, b = sim['bss_ini'], sim['pila_fin']
    c.m[SEG * 16 + a:SEG * 16 + b] = bytes(b - a)
    c.r[4] = b
    c.ew(3, sim['crudo_i'], sim['crudo'])
    return c


def mide(com, sim, rutina, dur):
    c = nueva(com, sim)
    c.llama('banco', ax=dur & 0xFFFF, dx=dur >> 16, bx=sim[rutina])
    n = c.lw(3, sim['b_n']) | (c.lw(3, sim['b_n'] + 2) << 16)
    t = c.lw(3, sim['b_t']) | (c.lw(3, sim['b_t'] + 2) << 16)
    return n, t, c


def main():
    com = open(sys.argv[1], 'rb').read()
    sim = lee_mapa(sys.argv[2])
    if len(sys.argv) > 3 and sys.argv[3].upper() == '/C':
        # como «VELOCIDA /C» (sin coprocesador): para comparar con QEMU
        c = nueva(com, sim)
        for _ in range(100):
            c.llama('ent_vuelta')
        w = lambda a, n: ' '.join('%04X' % c.lw(3, a + 2 * i) for i in range(n))
        print('Enteros:', w(sim['e_c'], 7), w(sim['e_reg'], 4))
        c.llama('flo_vuelta_prog')
        fl = lambda a, n: ' '.join('%04X%04X' % (c.lw(3, a + 4 * i + 2), c.lw(3, a + 4 * i)) for i in range(n))
        print('Programa:', fl(sim['x1'], 4))
        return
    total = {}
    for nombre, rutina, dur in (('ENT', 'ent_vuelta', 1193182), ('FLO', 'flo_vuelta_prog', 1193182),
                                ('MEM', 'mem_vuelta', 596591)):
        n, t, c = mide(com, sim, rutina, dur)
        ritmo = n * 1193182 / t
        total[nombre] = ritmo
        print('REF_%s %.3f   (%d vueltas en %d tics; %d instrucciones, %.0f ciclos por vuelta)'
              % (nombre, ritmo, n, t, c.n_instr, c.t / n))


if __name__ == '__main__':
    main()
