#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# hazacer.py SALIDA.aml - (TÁCTIL) una SSDT de prueba como la del Acer One 10
# (Atom Z3735F, Bay Trail), en AML escrito a mano (no hay iasl en el equipo):
# lo que miran acpi/pentium/lpss.c e i2chid.c (ACPI.BIN) con acpi_sim y con
# QEMU (-acpitable), en castel/pruebas_tactil.sh. En ASL:
#
#   Scope (\_SB) {
#     Device (GPO0) {                         // las patillas SCORE de Bay Trail
#       Name (_HID, "INT33FC") Name (_UID, 1)
#       Name (_CRS, ResourceTemplate () { Memory32Fixed (ReadWrite, 0xFED0C000, 0x1000) })
#       OperationRegion (GPOP, GeneralPurposeIo, 0, 1)
#       Field (GPOP, ByteAcc, NoLock, Preserve) {
#         Connection (GpioIo (Exclusive, PullDefault, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPO0") {60}),
#         TRST, 1 }                           // el reinicio de la pantalla táctil
#     }
#     Device (I2C4) {                         // la I2C de la pantalla, en modo ACPI
#       Name (_HID, "80860F41") Name (_CID, "80860F41") Name (_UID, 4)
#       Name (_CRS, ResourceTemplate () {
#         Memory32Fixed (ReadWrite, 0x90950000, 0x1000)     // los registros
#         Memory32Fixed (ReadWrite, 0x90951000, 0x1000)     // la configuración PCI (BAR1)
#         Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive) {36} })
#       Name (SSCN, Package () {0x200, 0x200, 6})
#       Name (FMCN, Package () {0x55, 0x99, 6})
#       Name (PSOK, 0)
#       Method (_STA) { Return (0x0F) }
#       Method (_PS0) { Store (One, PSOK) }
#       Device (TCS7) {                       // la FocalTech
#         Name (_HID, "FTSC9999") Name (_CID, "PNP0C50")
#         Method (_STA) { Return (0x0F) }
#         Name (_CRS, ResourceTemplate () {
#           I2cSerialBusV2 (0x38, ControllerInitiated, 400000, AddressingMode7Bit, "\\_SB.I2C4")
#           GpioInt (Level, ActiveLow, Exclusive, PullDefault, 0, "\\_SB.GPO0") {28} })
#         Method (_DSM, 4) { If (LEqual (Arg2, One)) { Return (One) } Return (Buffer () {0}) }
#         Method (_PS0) { Store (Zero, \_SB.GPO0.TRST) Sleep (10) Store (One, \_SB.GPO0.TRST) }
#       }
#       Device (TCS2) {                       // la que no lleva (_STA 0: su _PS0 no se ejecuta)
#         Name (_HID, "ATML1000") Name (_CID, "PNP0C50")
#         Method (_STA) { Return (Zero) }
#         Name (_CRS, ResourceTemplate () { I2cSerialBusV2 (0x4A, ..., 400000, ..., "\\_SB.I2C4") })
#         Method (_PS0) { Store (Zero, \_SB.GPO0.TRST) }
#       }
#       Device (ACCL) {                       // un acelerómetro
#         Name (_HID, "BMA250E") Method (_STA) { Return (0x0F) }
#         Name (_CRS, ResourceTemplate () { I2cSerialBusV2 (0x18, ..., 400000, ..., "\\_SB.I2C4") })
#       }
#     }
#     Device (I2C1) {                         // la de la batería
#       Name (_HID, "80860F41") Name (_UID, 1)
#       Name (_CRS, ResourceTemplate () { Memory32Fixed (0x90940000, 0x1000) Memory32Fixed (0x90941000, 0x1000)
#                                         Interrupt (...) {32} })
#       Method (_STA) { Return (0x0F) }
#       Device (BATC) {                       // el medidor (FGCP), por GenericSerialBus
#         Name (_HID, "PNP0C0A") Name (_UID, One)
#         Method (_STA) { Return (0x1F) }
#         OperationRegion (FGCP, GenericSerialBus, 0, 0x100)
#         Field (FGCP, BufferAcc, NoLock, Preserve) {
#           Connection (I2cSerialBusV2 (0x36, ControllerInitiated, 400000, AddressingMode7Bit, "\\_SB.I2C1")),
#           Offset (0x0D), AccessAs (BufferAcc, AttribWord), RSOC, 8 }   // el % que queda
#         Name (BUF0, Buffer (4) {})
#         CreateWordField (BUF0, 2, PCT)
#         Name (BIFP, Package (13) {1, 3000, 3000, 1, 3800, 300, 100, 1, 1, "BATC", "1", "LiP", "Hispa"})
#         Name (BSTP, Package (4) {1, 500, 0, 3800})
#         Method (_BIF) { Return (BIFP) }
#         Method (_BST) { Store (RSOC, BUF0) Store (Multiply (PCT, 30), Index (BSTP, 2)) Return (BSTP) }
#       }
#     }
#     Device (I2C7) {                         // la del PMIC, compartida con la PUNIT
#       Name (_HID, "80860F41") Name (_UID, 7) Name (_SEM, One)
#       Name (_CRS, ResourceTemplate () { Memory32Fixed (0x90958000, 0x1000) })
#       Device (PMIC) { Name (_HID, "INT33FD") Name (_CRS, ResourceTemplate () { I2cSerialBusV2 (0x6E, ..., "\\_SB.I2C7") }) }
#     }
#   }
import struct
import sys


def pkg(cuerpo):
    n = len(cuerpo)
    if n + 1 <= 63:
        return bytes([n + 1]) + cuerpo
    if n + 2 < 1 << 12:
        t = n + 2
        return bytes([0x40 | (t & 0xF), t >> 4]) + cuerpo
    t = n + 3
    return bytes([0x80 | (t & 0xF), (t >> 4) & 0xFF, t >> 12]) + cuerpo


def largo_campo(n):
    # (en las listas de campos, el largo en bits, sin contarse a sí mismo)
    if n <= 63:
        return bytes([n])
    return bytes([0x40 | (n & 0xF), n >> 4])


def seg(n):
    return n.ljust(4, '_').encode()


def nombre(n, v):
    return b'\x08' + seg(n) + v


def cadena(s):
    return b'\x0D' + s.encode() + b'\0'


def entero(v):
    if v == 0:
        return b'\x00'
    if v == 1:
        return b'\x01'
    if v < 256:
        return b'\x0A' + bytes([v])
    if v < 65536:
        return b'\x0B' + struct.pack('<H', v)
    return b'\x0C' + struct.pack('<I', v)


def buffer(datos):
    return b'\x11' + pkg(entero(len(datos)) + datos)


def paquete(elems):
    return b'\x12' + pkg(bytes([len(elems)]) + b''.join(elems))


def metodo(n, cuerpo, args=0):
    return b'\x14' + pkg(seg(n) + bytes([args]) + cuerpo)


def dispositivo(n, cuerpo):
    return b'\x5B\x82' + pkg(seg(n) + cuerpo)


def plantilla(*d):
    return buffer(b''.join(d) + b'\x79\x00')


def mem32fija(base, largo):
    return b'\x86\x09\x00\x01' + struct.pack('<II', base, largo)


def interrupcion(n):
    return b'\x89\x06\x00\x05\x01' + struct.pack('<I', n)


def i2c(direccion, hz, fuente):
    f = fuente.encode() + b'\0'
    cuerpo = bytes([2, 0, 1, 0x02]) + struct.pack('<H', 0) + bytes([1]) + struct.pack('<H', 6) + struct.pack('<IH', hz, direccion) + f
    return bytes([0x8E]) + struct.pack('<H', len(cuerpo)) + cuerpo


def gpioio(pin, fuente):
    f = fuente.encode() + b'\0'
    largo = 23 + 2 + len(f)
    return bytes([0x8C]) + struct.pack('<H', largo - 3) + bytes([1, 1]) + struct.pack('<HH', 1, 2) + bytes([0]) \
        + struct.pack('<HHH', 0, 0, 23) + bytes([0]) + struct.pack('<HHH', 25, largo, 0) + struct.pack('<H', pin) + f


def gpioint(pin, fuente):
    f = fuente.encode() + b'\0'
    pines = struct.pack('<H', pin)
    off_p = 23
    off_n = off_p + len(pines)
    off_v = off_n + len(f)
    d = bytes([1, 0]) + struct.pack('<HHBHH', 1, 0x02, 0, 0, 0) + struct.pack('<HBHHH', off_p, 0, off_n, off_v, 0) + pines + f
    return b'\x8C' + struct.pack('<H', len(d)) + d


def sta(v):
    return metodo('_STA', b'\xA4' + entero(v))


TRST = b'\x5C\x2F\x03' + seg('_SB') + seg('GPO0') + seg('TRST')
ARG2 = b'\x6A'

campo_gpio = b'\x5B\x81' + pkg(seg('GPOP') + b'\x01' + b'\x02' + plantilla(gpioio(60, '\\_SB.GPO0')) + seg('TRST') + b'\x01')
gpo0 = dispositivo('GPO0', nombre('_HID', cadena('INT33FC')) + nombre('_UID', entero(1))
                   + nombre('_CRS', plantilla(mem32fija(0xFED0C000, 0x1000)))
                   + b'\x5B\x80' + seg('GPOP') + b'\x08' + b'\x00' + b'\x01' + campo_gpio)
tcs7 = dispositivo('TCS7', nombre('_HID', cadena('FTSC9999')) + nombre('_CID', cadena('PNP0C50')) + sta(0x0F)
                   + nombre('_CRS', plantilla(i2c(0x38, 400000, '\\_SB.I2C4'), gpioint(28, '\\_SB.GPO0')))
                   + metodo('_DSM', b'\xA0' + pkg(b'\x93' + ARG2 + b'\x01' + b'\xA4\x01') + b'\xA4' + buffer(b'\x00'), 4)
                   + metodo('_PS0', b'\x70\x00' + TRST + b'\x5B\x22' + entero(10) + b'\x70\x01' + TRST))
tcs2 = dispositivo('TCS2', nombre('_HID', cadena('ATML1000')) + nombre('_CID', cadena('PNP0C50')) + sta(0)
                   + nombre('_CRS', plantilla(i2c(0x4A, 400000, '\\_SB.I2C4')))
                   + metodo('_PS0', b'\x70\x00' + TRST))
accl = dispositivo('ACCL', nombre('_HID', cadena('BMA250E')) + sta(0x0F)
                   + nombre('_CRS', plantilla(i2c(0x18, 400000, '\\_SB.I2C4'))))
i2c4 = dispositivo('I2C4', nombre('_HID', cadena('80860F41')) + nombre('_CID', cadena('80860F41')) + nombre('_UID', entero(4))
                   + nombre('_CRS', plantilla(mem32fija(0x90950000, 0x1000), mem32fija(0x90951000, 0x1000), interrupcion(36)))
                   + nombre('SSCN', paquete([entero(0x200), entero(0x200), entero(6)]))
                   + nombre('FMCN', paquete([entero(0x55), entero(0x99), entero(6)]))
                   + nombre('PSOK', b'\x00') + sta(0x0F) + metodo('_PS0', b'\x70\x01' + seg('PSOK'))
                   + tcs7 + tcs2 + accl)
# la batería: GenericSerialBus (09), BufferAcc (5); Connection (02 + el búfer),
# Offset (0x0D: 13 * 8 bits, reservados: 00), AccessAs (BufferAcc, AttribWord: 01 05 08), RSOC de 8 bits
campo_gsb = b'\x5B\x81' + pkg(seg('FGCP') + b'\x05' + b'\x02' + plantilla(i2c(0x36, 400000, '\\_SB.I2C1'))
                              + b'\x00' + largo_campo(0x0D * 8) + b'\x01\x05\x08' + seg('RSOC') + largo_campo(8))
bifp = paquete([entero(1), entero(3000), entero(3000), entero(1), entero(3800), entero(300), entero(100), entero(1), entero(1),
                cadena('BATC'), cadena('1'), cadena('LiP'), cadena('Hispa')])
bstp = paquete([entero(1), entero(500), entero(0), entero(3800)])
batc = dispositivo('BATC', nombre('_HID', cadena('PNP0C0A')) + nombre('_UID', entero(1)) + sta(0x1F)
                   + b'\x5B\x80' + seg('FGCP') + b'\x09' + entero(0) + entero(0x100) + campo_gsb
                   + nombre('BUF0', buffer(bytes(4)))
                   + b'\x8B' + seg('BUF0') + entero(2) + seg('PCT')
                   + nombre('BIFP', bifp) + nombre('BSTP', bstp)
                   + metodo('_BIF', b'\xA4' + seg('BIFP'))
                   + metodo('_BST', b'\x70' + seg('RSOC') + seg('BUF0')
                            + b'\x70' + b'\x77' + seg('PCT') + entero(30) + b'\x00' + b'\x88' + seg('BSTP') + entero(2) + b'\x00'
                            + b'\xA4' + seg('BSTP')))
i2c1 = dispositivo('I2C1', nombre('_HID', cadena('80860F41')) + nombre('_UID', entero(1))
                   + nombre('_CRS', plantilla(mem32fija(0x90940000, 0x1000), mem32fija(0x90941000, 0x1000), interrupcion(32)))
                   + sta(0x0F) + batc)
pmic = dispositivo('PMIC', nombre('_HID', cadena('INT33FD')) + nombre('_CRS', plantilla(i2c(0x6E, 400000, '\\_SB.I2C7'))))
i2c7 = dispositivo('I2C7', nombre('_HID', cadena('80860F41')) + nombre('_UID', entero(7)) + nombre('_SEM', entero(1))
                   + nombre('_CRS', plantilla(mem32fija(0x90958000, 0x1000))) + pmic)
cuerpo = b'\x10' + pkg(b'\x5C' + seg('_SB') + gpo0 + i2c4 + i2c1 + i2c7)
cab = b'SSDT' + struct.pack('<I', 36 + len(cuerpo)) + bytes([2, 0]) + b'HISPA ' + b'ACERTACT' + struct.pack('<I', 1) \
    + b'HSPA' + struct.pack('<I', 1)
t = bytearray(cab + cuerpo)
t[9] = (-sum(t)) & 0xFF
open(sys.argv[1] if len(sys.argv) > 1 else 'acer-tactil.aml', 'wb').write(bytes(t))
