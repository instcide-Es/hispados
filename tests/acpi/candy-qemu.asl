/*
 * candy-qemu.asl - (CHROMEBOOK-SONIDO) lo del sonido del Dell Chromebook 11
 * «Candy» (candy-sonido.asl) puesto para QEMU: el LPE (LPEA, 80860F28, con
 * seis interrupciones) en direcciones libres de QEMU (las de acer-sonido.asl)
 * y el códec MAX98090 (CODC, 193C9890, 10h a 400 kHz, con sus dos GpioIo: la
 * 14 y la 15 de GPSC) colgando de la I2C2 de acer-real.asl. Para probar en
 * QEMU el camino entero de un portátil con ACPI en marcha («tabletasim
 * equipo=portatil tactilsim lpesim=max»: castel/pruebas_sonidobt.sh).
 *
 * Se hace con: iasl -p candy-qemu tests/acpi/candy-qemu.asl
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
DefinitionBlock ("", "SSDT", 2, "HISPA ", "CANDYQEM", 0x00000001)
{
    External (\_SB.I2C2, DeviceObj)
    Scope (\_SB)
    {
        Device (GPSC)
        {
            Name (_HID, "INT33FC")
            Name (_UID, One)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0xFED0C000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Shared, ,, ) {0x00000031}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }
        Device (LPEA)
        {
            Name (_HID, "80860F28")
            Name (_CID, "80860F28")
            Name (_UID, One)
            Name (_DDN, "Low Power Audio Controller")
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x90A00000, 0x00200000, )
                Memory32Fixed (ReadWrite, 0x9094B000, 0x00001000, )
                Memory32Fixed (ReadWrite, 0x7C200000, 0x00100000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000018}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000019}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001A}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001B}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001C}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001D}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }
    }
    Scope (\_SB.I2C2)
    {
        Device (CODC)
        {
            Name (_HID, "193C9890")
            Name (_UID, One)
            Name (_DDN, "Maxim 98090 Codec")
            Name (_CRS, ResourceTemplate ()
            {
                I2cSerialBusV2 (0x0010, ControllerInitiated, 0x00061A80,
                    AddressingMode7Bit, "\\_SB.I2C2", 0x00, ResourceConsumer, , Exclusive, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000043}
                GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionNone,
                    "\\_SB.GPSC", 0x00, ResourceConsumer, , ) { 0x000E }
                GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionNone,
                    "\\_SB.GPSC", 0x00, ResourceConsumer, , ) { 0x000F }
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }
    }
}
