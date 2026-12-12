#!/usr/bin/env python3
# Hispa-DOS - la Wi-Fi de PC Card con el chip Hermes (Lucent WaveLAN/IEEE,
# ORiNOCO Silver/Gold, PC24E-H-ET) sin la tarjeta: lo que ve HSPPCM.SYS (el
# CIS de una Lucent, el COR en 3E0h, los 64 puertos de 16 bits y SWSUPPORT0)
# en el PCIC simulado de tests/pcmcia/pcic_sim.py; PCMCIA.COM la enseña;
# HSPRED NO la toma (es de HSPWIFI); y HSPWIFI /AUTO sí la ve (por INT 2Fh
# AX=DD00h). Lo de dentro de la tarjeta (el firmware: buscar, WEP, enviar)
# se prueba aparte, con el controlador de verdad contra el modelo del Hermes
# (tests/wifi/hermes_prueba.c y, en QEMU, tests/run_hermes_tests.sh).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Uso: wl_sim.py HSPPCM.SYS PCMCIA.COM HSPRED.COM [HSPWIFI.COM]
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.path.insert(0, os.path.dirname(AQUI))
import pcic_sim as P  # noqa: E402
import el3_sim as E  # noqa: E402

comprueba = P.comprueba
tupla = P.tupla


def cis_wavelan(cor=0x3E0, io=0x66, irqmask=0xDEB8, manfid=True):
    """Un CIS como el de una Lucent WaveLAN/IEEE (ORiNOCO): VERS_1 «Lucent
    Technologies» «WaveLAN/IEEE» «Version 01.01», MANFID 0156h/0002h,
    FUNCID red, CONFIG con el COR en 3E0h y la entrada 1 con 64 puertos (6
    líneas) de 8/16 bits y la IRQ por nivel."""
    c = b''
    c += tupla(0x01, [0x03, 0x00, 0x00, 0xFF])                   # DEVICE
    c += tupla(0x15, [0x07, 0x00] + list(b'Lucent Technologies') + [0] + list(b'WaveLAN/IEEE') + [0]
               + list(b'Version 01.01') + [0] + [0, 0xFF])
    if manfid:
        c += tupla(0x20, [0x56, 0x01, 0x02, 0x00])               # MANFID Lucent/Agere
    c += tupla(0x21, [0x06, 0x00])                               # FUNCID: red
    c += tupla(0x22, [0x01, 0x07])                               # FUNCE: tecnología inalámbrica
    c += tupla(0x1A, [0x01, 0x03, cor & 0xFF, cor >> 8, 0x03])   # CONFIG
    e = [0xC1, 0x01, 0x19, 0x01, 0x55, io, 0x30, irqmask & 0xFF, irqmask >> 8]
    c += tupla(0x1B, e)
    c += bytes([0x14, 0x00, 0xFF])
    return c


class TarjetaHermes:
    """Lo que se ve desde HSPPCM: la memoria de atributos (CIS y COR) y los
    64 puertos del Hermes, solo de 16 bits: el registro de órdenes, los
    sucesos y SWSUPPORT0 (guarda lo que se le escribe)."""

    def __init__(self, vm, cis=None, contesta=True):
        self.vm = vm
        self.cis = cis if cis is not None else cis_wavelan()
        self.cor_dir = 0x3E0
        self.contesta = contesta
        self.listo_ms = 30
        self.voltios = (50,)
        self.pcic = None
        self.ranura = 0
        self.linea = None
        self.cor = 0
        self.sw0 = 0
        self.inten = None
        self.evack = None
        self.accesos8 = 0

    def reinicia(self):
        self.cor = 0
        self.sw0 = 0

    def irq(self):
        pass

    def atrib(self, a, v=None):
        if a & 1:
            return 0xFF
        if a == self.cor_dir:
            if v is None:
                return self.cor
            self.cor = v
            self.vm.marca('COR=%02X' % v)
            return None
        if v is not None:
            self.vm.aviso('escritura en la memoria de atributos fuera del COR (%Xh)' % a)
            return None
        i = a // 2
        return self.cis[i] if i < len(self.cis) else 0xFF

    def io(self, off, n, v=None):
        if (self.cor & 0x3F) == 0:
            self.vm.aviso('E/S a la Hermes sin configurar (COR=0)')
            return 0xFFFF if v is None else None
        if not self.contesta:
            return 0xFFFF if v is None else None
        if n != 2:
            self.accesos8 += 1
            self.vm.aviso('acceso de %d octeto(s) al Hermes en +%02Xh (solo habla por palabras)' % (n, off))
        if off >= 0x40:
            self.vm.aviso('E/S fuera de los 64 puertos (+%Xh)' % off)
            return 0xFFFF if v is None else None
        if v is None:
            if off == 0x28:
                return self.sw0
            return 0                    # la orden libre, sin sucesos
        if off == 0x28:
            self.sw0 = v
        elif off == 0x32:
            self.inten = v
        elif off == 0x34:
            self.evack = v
        return None


def linea(txt, que):
    return [x for x in txt.split('\r\n') if que in x]


def prueba(sys_, com, red, wifi):
    print('-- la Lucent WaveLAN (Hermes) en un CL-PD6722: HSPPCM la prepara (COR en 3E0h, 64 puertos, sin IRQ) --')
    vm = P.nueva_vm('pd6722')
    wl = TarjetaHermes(vm)
    vm.pcic.meter(0, wl)
    r, txt, gancho = P.init_drv(vm, sys_)
    comprueba(r[0x0D] == 1 and gancho, 'HSPPCM se carga (sin disco por ahora) y engancha INT 2Fh')
    comprueba('"Lucent Technologies WaveLAN/IEEE Version 01.01' in txt and 'función 06h' in txt,
              'el CIS: VERS_1 y FUNCID red (%r)' % linea(txt, 'CIS'))
    comprueba('Ranura 1: Wi-Fi Hermes (Lucent WaveLAN/IEEE): configuración 01h (COR 41h en 03E0h), '
              'E/S 0100h-013Fh, 16 bits.' in txt,
              'la configuración 1, el COR en 3E0h y 64 puertos en 100h (%r)' % linea(txt, 'configuración'))
    comprueba('Ranura 1: IRQ ninguna (el núcleo Wi-Fi, HSPWIFI, mirará la tarjeta en cada tic del reloj), '
              'MAC la de su firmware (la lee HSPWIFI).' in txt,
              'sin IRQ y la MAC, del firmware (%r)' % linea(txt, 'IRQ'))
    comprueba('Ranura 1: Hermes: registro de órdenes 0000h, sucesos 0000h, SWSUPPORT0 7D1Fh (contesta); COR leído 41h.'
              in txt, 'el registro: cómo ha contestado (%r)' % linea(txt, 'Hermes:'))
    comprueba('PCMCIA: Wi-Fi Hermes (Lucent WaveLAN/IEEE) en E/S 0100h, IRQ ninguna (por sondeo); '
              'la usará HSPWIFI (WIFI REDES).' in txt,
              'la línea para Carlos (%r)' % linea(txt, 'PCMCIA: Wi-Fi'))
    p = vm.pcic.r[0]
    comprueba(p[3] == 0x60 and p[6] == 0x40 and p[7] & 0x0F == 0x01 and
              p[8] | p[9] << 8 == 0x100 and p[10] | p[11] << 8 == 0x13F,
              'PCIC: tarjeta de E/S sin IRQ (03h = 60h), ventana 0 en 100h-13Fh, de 16 bits (07h = 01h)')
    comprueba(wl.cor == 0x41 and wl.sw0 == 0x7D1F and wl.inten == 0 and wl.evack == 0xFFFF,
              'el COR (41h), SWSUPPORT0 con la marca, sin interrupciones y todo visto')
    comprueba(wl.accesos8 == 0, 'solo accesos de 16 bits')
    info = E.ranura_red(vm)
    comprueba(info and info['io'] == 0x100 and info['irq'] == 0 and info['chip'] == 2 and info['ancho'] == 16
              and info['nombre'] == b'Lucent WaveLAN/IEEE' and info['mac'] == bytes(6),
              'INT 2Fh AX=DD00h: RE_RED con R_CHIP = 2 (Hermes), E/S 100h, sin IRQ (%s)' % info)
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
    fin, out = vm.programa(com, seg=0x7000, args='')
    comprueba('tarjeta Wi-Fi Hermes lista (para HSPWIFI), Lucent WaveLAN/IEEE, E/S 0100h' in out,
              'PCMCIA la enseña (%r)' % out.replace('\r\n', ' | ')[:300])
    vm.archivos = {}
    fin, out = vm.programa(com, seg=0x7000, args='/INFORME C:\\P.TXT')
    inf = vm.archivos.get('C:\\P.TXT', b'').decode('cp437')
    comprueba('Puertos: 0100h-013Fh; configuración (COR) 41h, en la dirección 03E0h de atributos' in inf
              and '20h MANFID (4)' in inf,
              '/INFORME: los 64 puertos, el COR y el CIS (MANFID 0156h/0002h) (%r)' % linea(inf, 'Puertos'))
    if red:
        P.reloj_en_marcha(vm)
        fin, t = vm.programa(red, '', seg=0x3000)
        comprueba(fin == 'fin' and 'No se ha encontrado ninguna tarjeta de red' in t,
                  'HSPRED no la toma: es Wi-Fi, de HSPWIFI (%r)' % t.replace('\r\n', ' | ')[:200])
    if wifi:
        fin, t = vm.programa(wifi, '/AUTO', seg=0x3000)
        comprueba(fin == 'fin' and 'HSPWIFI' in t,
                  'HSPWIFI /AUTO la ve por HSPPCM y sigue (aquí, sin memoria extendida, se para) (%r)'
                  % t.replace('\r\n', ' | ')[:200])


    print('-- una Hermes sin MANFID (VERS_1 «WaveLAN»), con el COR en 3E0h --')
    vm = P.nueva_vm('pd6722')
    wl = TarjetaHermes(vm, cis=cis_wavelan(manfid=False))
    vm.pcic.meter(1, wl)
    r, txt, g = P.init_drv(vm, sys_)
    i = E.ranura_red(vm)
    comprueba('PCMCIA: Wi-Fi Hermes (Lucent WaveLAN/IEEE) en E/S 0100h' in txt and i and i['chip'] == 2,
              'se reconoce por el nombre (ranura 2) (%r)' % txt.replace('\r\n', ' | ')[-600:])

    print('-- una que no contesta --')
    vm = P.nueva_vm('pd6722')
    vm.pcic.meter(0, TarjetaHermes(vm, contesta=False))
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('Ranura 1: la tarjeta Wi-Fi Hermes no contesta en sus puertos' in txt and E.ranura_red(vm) is None
              and vm.pcic.r[0][2] == 0, 'lo dice, la apaga y no la publica')

    print('-- la 3Com 3C589D y la WaveLAN a la vez --')
    vm = P.nueva_vm('pd6722')
    nic = E.Tarjeta3C589(vm)
    wl = TarjetaHermes(vm)
    vm.pcic.meter(0, nic)
    vm.pcic.meter(1, wl)
    r, txt, g = P.init_drv(vm, sys_)
    comprueba('PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.' in txt and
              'PCMCIA: Wi-Fi Hermes (Lucent WaveLAN/IEEE) en E/S 0100h, IRQ ninguna' in txt,
              'cada una con lo suyo (%r)' % linea(txt, 'PCMCIA:'))
    if red:
        P.reloj_en_marcha(vm)
        fin, t = vm.programa(red, '', seg=0x3000)
        comprueba(fin == 'residente' and 'EtherLink III' in t, 'HSPRED toma la 3Com, no la Wi-Fi (%r)'
                  % t.replace('\r\n', ' | ')[:200])
        vm.programa(red, '/U', seg=0x7000)
    comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])

    for nombre, cfg, clase, idtxt in (('TI PCI1250', P.CFG_OMNIBOOK, P.PuenteCB, '104C:AC16'),
                                      ('TI PCI1131', E.CFG_1131, E.PuenteTI113x, '104C:AC15')):
        print('-- 380XD (%s): la CF de arranque que dejó la BIOS en la ranura 2 (170h) y la WaveLAN en la 1 --' % nombre)
        vm = P.VM()
        vm.pci = {}
        vm.e820 = P.E820_OMNIBOOK
        vm.pcic = clase(vm, cfg)
        for fn, bdf in enumerate(P.PuenteCB.BDF):
            vm.pcidev[bdf] = (vm.pcic, fn)
        f, tgt = P.imagen_mbr(32)
        cf = P.Tarjeta(vm, P.carga_img(f))
        vm.pcic.meter(1, cf)
        rr = vm.pcic.r[1]
        rr[2] = 0xD0
        rr[3] = 0x60
        rr[6] = 0x40
        rr[7] = 0x01
        rr[8:12] = bytes([0x70, 0x01, 0x77, 0x01])
        # la ventana 1 (el puerto de control, 376h) como la dejó la BIOS del 380XD
        # de Carlos (su PCMCIA.TXT: 0Fh = 00h)
        rr[0x0C:0x10] = bytes([0x76, 0x03, 0x77, 0x00])
        vm.pcic.suelta[1] = 0
        vm.pcic.voltios[1] = 50
        cf.cor = 0x01
        ant = bytes(vm.pcic.r[1])
        wl = TarjetaHermes(vm)
        vm.pcic.meter(0, wl)
        r, txt, g = P.init_drv(vm, sys_)
        comprueba(g and 'Ranura 2: tarjeta preparada por la BIOS (E/S 0170h): se ha arrancado de ella' in txt,
                  'la CF de la BIOS (170h, como en el 380XD de Carlos): no se toca (%r)'
                  % txt.replace('\r\n', ' | ')[-300:])
        comprueba(bytes(vm.pcic.r[1]) == ant and cf.cor == 0x01, 'su ranura, intacta (%s)' %
                  [(hex(i), ant[i], vm.pcic.r[1][i]) for i in range(len(ant)) if ant[i] != vm.pcic.r[1][i]])
        comprueba('PCMCIA: Wi-Fi Hermes (Lucent WaveLAN/IEEE) en E/S 0100h, IRQ ninguna' in txt and
                  vm.pcic.voltios[0] == 50, 'la WaveLAN, a 5 V por el zócalo, en 100h (%r)' % linea(txt, 'Ranura 1'))
        comprueba(not vm.avisos, 'sin quejas del modelo (%s)' % vm.avisos[:5])
        if wifi and clase is P.PuenteCB:
            fin, t = vm.programa(wifi, '/AUTO', seg=0x3000)
            comprueba(fin == 'fin' and 'HSPWIFI' in t, 'HSPWIFI /AUTO la ve (con BIOS del PCI) (%r)' % t[:120])
            vm.pcic.sacar(0) if hasattr(vm.pcic, 'sacar') else None
    if wifi:
        print('-- sin la WaveLAN, con BIOS del PCI: HSPWIFI /AUTO sale callado --')
        vm = P.VM()
        vm.pci = {}
        vm.e820 = P.E820_OMNIBOOK
        vm.pcic = P.PuenteCB(vm, P.CFG_OMNIBOOK)
        for fn, bdf in enumerate(P.PuenteCB.BDF):
            vm.pcidev[bdf] = (vm.pcic, fn)
        vm.pcic.meter(0, E.Tarjeta3C589(vm))
        P.init_drv(vm, sys_)
        fin, t = vm.programa(wifi, '/AUTO', seg=0x3000)
        comprueba(fin == 'fin' and t.strip() == '', 'con solo la 3Com, HSPWIFI /AUTO no dice nada (%r)' % t[:200])


def main():
    hsppcm, com, red = sys.argv[1:4]
    wifi = open(sys.argv[4], 'rb').read() if len(sys.argv) > 4 else None
    print('Lucent WaveLAN (Hermes) simulada (KVM; tests/pcmcia/wl_sim.py):')
    prueba(open(hsppcm, 'rb').read(), open(com, 'rb').read(), open(red, 'rb').read(), wifi)
    print('%s' % ('BIEN' if not P.FALLOS else 'MAL: %d' % P.FALLOS))
    P.subprocess.run(['rm', '-rf', P.TMP])
    sys.exit(1 if P.FALLOS else 0)


if __name__ == '__main__':
    main()
