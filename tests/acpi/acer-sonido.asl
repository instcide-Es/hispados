/*
 * acer-sonido.asl - (SONIDO-BT) lo del sonido de la DSDT de verdad del Acer
 * One 10 S1002 (Atom Z3735F, Bay Trail-CR), para probar acpi/pentium/lpe.c y
 * todos.c con acpi_sim (castel/pruebas_sonidobt.sh), junto a acer-real.asl
 * (que trae la I2C2): el LPE (LPEA, 80860F28: sus tres zonas y sus
 * interrupciones; en la DSDT las zonas salen de la GNVS, aquí son fijas, de
 * mentira), el códec que lleva (RTEK, 10EC5640: el Realtek RT5640 en 1Ch de
 * la I2C2 a 400 kHz, con su GpioInt en la patilla 9 de la GPO2) y el que no
 * lleva (RTE0, 10EC5645, _STA 0), el AMCR0F28 (las patillas 4 y 27 de la
 * GPO2: los auriculares y el botón) y la GPO2 (GPSUS, FED0E000h). El _PS0
 * del códec enciende el reloj PLT_CLK3 del PMC (CKC3, en FED0306Ch).
 * La DSDT de verdad no va en el repositorio.
 *
 * Se hace con: iasl -p acer-sonido tests/acpi/acer-sonido.asl
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
DefinitionBlock ("", "SSDT", 2, "HISPA ", "ACERSONI", 0x00000001)
{
    External (\_SB.I2C2, DeviceObj)
    Scope (\_SB)
    {
        OperationRegion (CLKC, SystemMemory, 0xFED03060, 0x18)
        Field (CLKC, DWordAcc, Lock, Preserve)
        {
            Offset (0x0C),
            CKC3,   2,
            CKF3,   1
        }
        Device (GPO2)
        {
            Name (_ADR, Zero)
            Name (_HID, "INT33FC")
            Name (_CID, "INT33FC")
            Name (_DDN, "ValleyView GPSUS controller")
            Name (_UID, 0x03)
            Method (_CRS, 0, NotSerialized)
            {
                Name (RBUF, ResourceTemplate ()
                {
                    Memory32Fixed (ReadWrite, 0xFED0E000, 0x00001000, )
                    Interrupt (ResourceConsumer, Level, ActiveLow, Shared, ,, ) {0x00000032}
                })
                Return (RBUF)
            }
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }
        Device (LPEA)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F28")
            Name (_CID, "80860F28")
            Name (_DDN, "Intel(R) Low Power Audio Controller - 80860F28")
            Name (_SUB, "80867270")
            Name (_UID, One)
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Name (RBUF, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x90A00000, 0x00200000, )
                Memory32Fixed (ReadWrite, 0x9094B000, 0x00001000, )
                Memory32Fixed (ReadWrite, 0x7C200000, 0x00200000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001D}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000018}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000019}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001A}
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x0000001B}
            })
            Method (_CRS, 0, NotSerialized)
            {
                Return (RBUF)
            }
        }
        Device (AMCR)
        {
            Name (_ADR, Zero)
            Name (_HID, "AMCR0F28")
            Name (_CID, "AMCR0F28")
            Name (_DDN, "Intel(R) Audio Machine Driver - AMCR0F28")
            Name (_UID, One)
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_CRS, 0, NotSerialized)
            {
                Name (RBUF, ResourceTemplate ()
                {
                    GpioInt (Edge, ActiveHigh, ExclusiveAndWake, PullNone, 0x0000,
                        "\\_SB.GPO2", 0x00, ResourceConsumer, , ) { 0x0004 }
                    GpioInt (Edge, ActiveHigh, ExclusiveAndWake, PullNone, 0x0000,
                        "\\_SB.GPO2", 0x00, ResourceConsumer, , ) { 0x001B }
                })
                Return (RBUF)
            }
        }
    }
    Scope (\_SB.I2C2)
    {
        Device (RTEK)
        {
            Name (_ADR, Zero)
            Name (_HID, "10EC5640")
            Name (_CID, "10EC5640")
            Name (_DDN, "RTEK Codec Controller ")
            Name (_UID, One)
            Method (_CRS, 0, NotSerialized)
            {
                Name (SBUF, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x001C, ControllerInitiated, 0x00061A80,
                        AddressingMode7Bit, "\\_SB.I2C2", 0x00, ResourceConsumer, , Exclusive, )
                    GpioInt (Edge, ActiveHigh, ExclusiveAndWake, PullNone, 0x0000,
                        "\\_SB.GPO2", 0x00, ResourceConsumer, , ) { 0x0009 }
                })
                Return (SBUF)
            }
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_PS3, 0, NotSerialized)
            {
                CKC3 = Zero
            }
            Method (_PS0, 0, NotSerialized)
            {
                CKC3 = One
            }
        }
        Device (RTE0)
        {
            Name (_ADR, Zero)
            Name (_HID, "10EC5645")
            Name (_CID, "10EC5645")
            Name (_DDN, "RTEK Codec Controller ")
            Name (_UID, One)
            Method (_CRS, 0, NotSerialized)
            {
                Name (SBUF, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x001A, ControllerInitiated, 0x00061A80,
                        AddressingMode7Bit, "\\_SB.I2C2", 0x00, ResourceConsumer, , Exclusive, )
                })
                Return (SBUF)
            }
            Method (_STA, 0, NotSerialized)
            {
                Return (Zero)
            }
        }
    }
}
