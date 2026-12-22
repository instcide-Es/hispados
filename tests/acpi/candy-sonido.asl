/*
 * candy-sonido.asl - (CHROMEBOOK-SONIDO) lo del sonido del Dell Chromebook 11
 * 3120 «Candy» (Celeron N2840, Bay Trail; firmware coreboot de MrChromebox),
 * para probar acpi/pentium/lpe.c y todos.c con acpi_sim
 * (castel/pruebas_sonidobt.sh). No es su DSDT ni sale de ella: está escrita
 * aquí con lo que dice el informe de dispositivos del equipo de verdad
 * (21/12/2026: el _HID, el _STA y el _CRS de cada aparato):
 *   - \_SB.PCI0.LPEA (80860F28): tres zonas (FDA00000h, 2 MB; FD8E1000h;
 *     20000000h, 1 MB), seis interrupciones (24 a 29), las patillas 14 y 15
 *     de \_SB.GPSC y la 28 de \_SB.GPSS (interrupción por flanco);
 *   - \_SB.PCI0.I2C2 (80860F41, _UID 2, en FD8DB000h, IRQ 33) y, en ella,
 *     CODC (193C9890, «Maxim 98090 Codec»): 10h a 400 kHz, la IRQ 67 y las
 *     patillas 14 y 15 de \_SB.GPSC;
 *   - \_SB.GPSC (INT33FC, _UID 1, FED0C000h) y \_SB.GPSS (_UID 3, FED0E000h).
 *
 * Se hace con: iasl -p candy-sonido tests/acpi/candy-sonido.asl
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
DefinitionBlock ("", "SSDT", 2, "HISPA ", "CANDYSON", 0x00000001)
{
    External (\_SB.PCI0, DeviceObj)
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
        Device (GPSS)
        {
            Name (_HID, "INT33FC")
            Name (_UID, 0x03)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0xFED0E000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Shared, ,, ) {0x00000032}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }
    }
    Scope (\_SB.PCI0)
    {
        Device (LPEA)
        {
            Name (_HID, "80860F28")
            Name (_CID, "80860F28")
            Name (_UID, One)
            Name (_DDN, "Low Power Audio Controller")
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0xFDA00000, 0x00200000, )
                Memory32Fixed (ReadWrite, 0xFD8E1000, 0x00001000, )
                Memory32Fixed (ReadWrite, 0x20000000, 0x00100000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000018}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000019}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001A}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001B}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001C}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001D}
                GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionNone,
                    "\\_SB.GPSC", 0x00, ResourceConsumer, , ) { 0x000E }
                GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionNone,
                    "\\_SB.GPSC", 0x00, ResourceConsumer, , ) { 0x000F }
                GpioInt (Edge, ActiveHigh, Exclusive, PullNone, 0x0000,
                    "\\_SB.GPSS", 0x00, ResourceConsumer, , ) { 0x001C }
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }
        Device (I2C2)
        {
            Name (_HID, "80860F41")
            Name (_CID, "80860F41")
            Name (_UID, 0x02)
            Name (_DDN, "I2C Controller #2")
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0xFD8DB000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000021}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Device (CODC)
            {
                Name (_HID, "193C9890")
                Name (_UID, One)
                Name (_DDN, "Maxim 98090 Codec")
                Name (_CRS, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x0010, ControllerInitiated, 0x00061A80,
                        AddressingMode7Bit, "\\_SB.PCI0.I2C2", 0x00, ResourceConsumer, , Exclusive, )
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
}
