#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# haz_tapa_qemu.py - (TAPA) hace tapa-qemu.aml, una tapa de portátil de
# mentira para probar en QEMU (-acpitable file=tapa-qemu.aml) que ACPI.BIN
# la mira por sondeo y el escritorio apaga la pantalla al cerrarla
# (castel/pruebas_chromebook.sh). Como bateria-qemu.asl, lee la CMOS: el
# octeto 63h distinto de cero es la tapa CERRADA (la prueba lo cambia con el
# monitor de QEMU). Se hace a mano (sin iasl) para no depender de él; es esto:
#
#   DefinitionBlock ("", "SSDT", 1, "HISPA ", "TAPAPRUE", 1)
#   {
#       Scope (\_SB)
#       {
#           OperationRegion (TCMS, SystemIO, 0x70, 0x02)
#           Field (TCMS, ByteAcc, NoLock, Preserve) { TIDX, 8, TDAT, 8 }
#           IndexField (TIDX, TDAT, ByteAcc, NoLock, Preserve) { Offset (0x63), TLID, 8 }
#           Device (LID0)
#           {
#               Name (_HID, EisaId ("PNP0C0D"))
#               Method (_LID, 0, NotSerialized)
#               {
#                   If (TLID) { Return (Zero) }
#                   Return (One)
#               }
#           }
#       }
#   }
#
# Uso: python3 haz_tapa_qemu.py > tapa-qemu.aml
import struct
import sys


def largo(n):
    """PkgLength de un cuerpo de n octetos (el largo se cuenta a sí mismo)"""
    if n + 1 < 0x40:
        return bytes([n + 1])
    t = n + 2
    assert t < 0x1000
    return bytes([0x40 | (t & 0x0F), t >> 4])


def paquete(op, cuerpo):
    return op + largo(len(cuerpo)) + cuerpo


def campo(nombre, bits):
    return nombre + bytes([bits])


region = b'\x5B\x80' + b'TCMS' + b'\x01' + b'\x0A\x70' + b'\x0A\x02'
campos = paquete(b'\x5B\x81', b'TCMS' + b'\x01' + campo(b'TIDX', 8) + campo(b'TDAT', 8))
salto = 0x63 * 8            # los bits que se saltan: un PkgLength sin contarse
assert 0x40 <= salto < 0x1000
indice = paquete(b'\x5B\x86', b'TIDX' + b'TDAT' + b'\x01' + b'\x00' + bytes([0x40 | (salto & 0x0F), salto >> 4]) + campo(b'TLID', 8))
si = paquete(b'\xA0', b'TLID' + b'\xA4\x00')
metodo = paquete(b'\x14', b'_LID' + b'\x00' + si + b'\xA4\x01')
tapa = paquete(b'\x5B\x82', b'LID0' + b'\x08_HID' + b'\x0C\x41\xD0\x0C\x0D' + metodo)
cuerpo = paquete(b'\x10', b'\\_SB_' + region + campos + indice + tapa)
t = bytearray(b'SSDT' + struct.pack('<IBB', 36 + len(cuerpo), 1, 0) + b'HISPA ' + b'TAPAPRUE' + struct.pack('<I', 1) + b'HISP' + struct.pack('<I', 1) + cuerpo)
t[9] = (-sum(t)) & 0xFF
sys.stdout.buffer.write(bytes(t))
