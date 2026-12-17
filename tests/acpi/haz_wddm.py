#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# haz_wddm.py SALIDA [NOMBRE] - hace wddm-qemu.aml a mano, sin iasl (como
# haz_brillo.py): el aparato de ACPI de una tarjeta de gráficos de portátil
# con dos gráficas, de mentira, para QEMU (-acpitable), en 00:01.0. Para
# probar lo que el núcleo de Hispa-64 le evalúa al driver del fabricante
# (WDDM, etapa W2: acpi/hispa64/wddm_acpi.c y castel/nucleo64/programas/wddm/
# ntacpi.c):
#   Scope (\_SB.PCI0) {
#     Device (WGPU) {                       // o Scope (\_SB.PCI0.NOMBRE), si QEMU ya tiene ese aparato
#       Name (_ADR, 0x00010000)
#       Name (RBUF, Buffer (6000) { 0x55, 0xAA, 0x30, 1, 2, 3... })   // «la ROM»
#       Method (_ROM, 2) { Return (Mid (RBUF, Arg0, Arg1)) }
#       Method (_DOD, 0) { Return (Package (2) { 0x0100, 0x0110 }) }
#       Method (WDSM, 4) / Method (_DSM, 4) { Return (Buffer (4) { 0x73, Arg2, 0x05, 0x00 }) }
#       Method (_INI, 0) { }                // (no se le deja al driver)
#       Device (DD01) { Name (_ADR, 0x0100)  Method (_DCS, 0) { Return (0x1F) } }
#     }
#   }
import sys

def pkglen(n):
    if n + 1 < 0x40:
        return bytes([n + 1])
    t = n + 2
    if t < 0x1000:
        return bytes([0x40 | (t & 0xF), t >> 4])
    t = n + 3
    return bytes([0x80 | (t & 0xF), (t >> 4) & 0xFF, t >> 12])

def paquete(op, cuerpo):
    return op + pkglen(len(cuerpo)) + cuerpo

def entero(v):
    if v == 0:
        return b'\x00'
    if v == 1:
        return b'\x01'
    if v < 256:
        return bytes([0x0A, v])
    if v < 65536:
        return bytes([0x0B, v & 0xFF, v >> 8])
    return b'\x0C' + v.to_bytes(4, 'little')

def metodo(nombre, nargs, cuerpo):
    return paquete(b'\x14', nombre + bytes([nargs]) + cuerpo)

def bufer(datos, tam=None):
    return paquete(b'\x11', entero(tam if tam is not None else len(datos)) + bytes(datos))

rom = bytes([0x55, 0xAA, 0x30]) + bytes((i * 7 + 3) & 0xFF for i in range(3, 6000))
dentro = b'\x08RBUF' + bufer(rom)
dentro += metodo(b'_ROM', 2, b'\xA4' + b'\x9E' + b'RBUF' + b'\x68' + b'\x69' + b'\x00')        # Return (Mid (RBUF, Arg0, Arg1))
dentro += metodo(b'_DOD', 0, b'\xA4' + paquete(b'\x12', bytes([2]) + entero(0x100) + entero(0x110)))
# Return (Buffer (4) { 0x73, 0, 5, 0 }) con el segundo octeto puesto a la función pedida: Local0 = Buffer; Local0[1] = Arg2
dsm = b'\x70' + bufer([0x73, 0, 5, 0]) + b'\x60' + b'\x70' + b'\x6A' + b'\x88' + b'\x60' + b'\x01' + b'\x00' + b'\xA4' + b'\x60'
dentro += metodo(b'_DSM', 4, dsm)
dentro += metodo(b'_INI', 0, b'')
dentro += paquete(b'\x5B\x82', b'DD01' + b'\x08_ADR' + entero(0x100) + metodo(b'_DCS', 0, b'\xA4' + entero(0x1F)))
if len(sys.argv) > 2:
    cuerpo = paquete(b'\x10', b'\\\x2F\x03_SB_PCI0' + sys.argv[2].encode().ljust(4, b'_') + dentro)
else:
    cuerpo = paquete(b'\x10', b'\\\x2E_SB_PCI0' + paquete(b'\x5B\x82', b'WGPU' + b'\x08_ADR' + entero(0x10000) + dentro))
largo = 36 + len(cuerpo)
cab = bytearray(b'SSDT' + largo.to_bytes(4, 'little') + b'\x01\x00' + b'HISPA ' + b'WDDMGPU ' + (1).to_bytes(4, 'little') + b'HISP' + (1).to_bytes(4, 'little'))
t = cab + cuerpo
t[9] = (-sum(t)) & 0xFF
open(sys.argv[1], 'wb').write(bytes(t))
