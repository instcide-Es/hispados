/*
 * acer-real.asl - (TÁCTIL 2) una SSDT de prueba sacada de la DSDT de verdad
 * del Acer One 10 S1002 (Atom Z3735F, Bay Trail; la que mandó Carlos el
 * 28/11/2026 en EQUIPO\DSDT.BIN, desensamblada con iasl): lo que miran
 * acpi/pentium/lpss.c e i2chid.c (ACPI.BIN) con acpi_sim y QEMU en
 * castel/pruebas_tactil.sh. De la DSDT se ha dejado lo que hace falta, tal
 * cual: la GPO1 (NCORE) con su _REG y la patilla 26 (TCD3, el reinicio de la
 * pantalla); las I2C1 a I2C5 de modo ACPI (80860F41) con sus _PS0 (el PSAT de
 * su configuración PCI, la región KEYS, y en la I2C1 los MPC3/MPC4 de
 * FED030B8h); la FocalTech FTSC9999 (TCS7) con su _PS0, su _CRS (38h a 400
 * kHz, la Interrupt 68 directa al IOAPIC y el GpioIo del reinicio) y su _DSM
 * de HID sobre I2C, que en la función 1 devuelve Zero: el descriptor HID está
 * en el registro 0000h; la Goodix (TCS6) que no lleva; el acelerómetro
 * SMO8500 (SPBF: el Kionix KXCJ9, 0Fh a 400 kHz, en la I2C3); el PMIC
 * INT33FD de la I2C5 (su _SEM, con Crystal Cove, 0); y la batería BATC de
 * la I2C1, que lee el medidor (FGCP: 55h, órdenes de dos octetos) y el
 * cargador (DVBQ: 6Bh) por GenericSerialBus (sus _BIX y _BST, abreviados:
 * sin PSRC ni XXFG). Las direcciones de las I2C son las que vio ACPI.TXT en
 * el Acer; las de sus KEYS (I11A...), de mentira. La DSDT de verdad no va en
 * el repositorio; tampoco la MSDM (la clave de Windows), que ni se guarda.
 *
 * Se hace con: iasl -p acer-real tests/acpi/acer-real.asl (tests/acpi/acer-real.aml)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
DefinitionBlock ("", "SSDT", 2, "HISPA ", "ACERREAL", 0x00000001)
{
    Name (\C4TP, 0x07)          // la pantalla que lleva: la FocalTech (TCS7)
    Name (\C3GS, 0x02)          // el acelerómetro que lleva: el SMO8500 (SPBF)
    Scope (\_SB)
    {
        Device (GPO1)
        {
            Name (_ADR, Zero)
            Name (_HID, "INT33FC")
            Name (_CID, "INT33FC")
            Name (_DDN, "ValleyView GPNCORE controller")
            Name (_UID, 0x02)
            Method (_CRS, 0, NotSerialized)
            {
                Name (RBUF, ResourceTemplate ()
                {
                    Memory32Fixed (ReadWrite, 0xFED0D000, 0x00001000, )
                    Interrupt (ResourceConsumer, Level, ActiveLow, Shared, ,, ) {0x00000030}
                })
                Return (RBUF)
            }
            Name (AVBL, Zero)
            Method (_REG, 2, NotSerialized)
            {
                If ((Arg0 == 0x08))
                {
                    AVBL = Arg1
                }
            }
            OperationRegion (GPOP, GeneralPurposeIo, Zero, 0x0C)
            Field (GPOP, ByteAcc, NoLock, Preserve)
            {
                Connection (
                    GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionOutputOnly,
                        "\\_SB.GPO1", 0x00, ResourceConsumer, ,
                        )
                        {   // Pin list
                            0x000F
                        }
                ),
                BST5,   1,
                Connection (
                    GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionOutputOnly,
                        "\\_SB.GPO1", 0x00, ResourceConsumer, ,
                        )
                        {   // Pin list
                            0x001A
                        }
                ),
                TCD3,   1
            }
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
        }

        Device (I2C1)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F41")
            Name (_CID, "80860F41")
            Name (_DDN, "Intel(R) I2C Controller #1 - 80860F41")
            Name (_UID, One)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x90914000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000020}
                FixedDMA (0x0010, 0x0000, Width32bit, )
                FixedDMA (0x0011, 0x0001, Width32bit, )
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_PS3, 0, NotSerialized)
            {
                PSAT |= 0x03
                Local0 = PSAT
            }
            Method (_PS0, 0, NotSerialized)
            {
                If ((MPC3 != 0xC2))
                {
                    MPC3 &= 0xFFFFFF07
                    MPC3 |= 0xC0
                }
                If ((MPC4 != 0x06))
                {
                    MPC4 &= 0xFFFFFFF9
                    MPC4 |= 0x06
                }
                PSAT &= 0xFFFFFFFC
                Local0 = PSAT
                Notify (BATC, 0x80)
                Notify (BATC, 0x81)
            }
            OperationRegion (KEYS, SystemMemory, 0x90915000, 0x0100)
            Field (KEYS, DWordAcc, NoLock, WriteAsZeros)
            {
                Offset (0x84),
                PSAT,   32
            }
            OperationRegion (CSS9, SystemMemory, 0xFED03000, 0x0100)
            Field (CSS9, DWordAcc, NoLock, WriteAsZeros)
            {
                Offset (0xB8),
                MPC3,   32,
                MPC4,   32
            }
            // el medidor de la batería (un TI bq27xxx) en 55h
            Name (BQFG, ResourceTemplate ()
            {
                I2cSerialBusV2 (0x0055, ControllerInitiated, 0x00061A80,
                    AddressingMode7Bit, "\\_SB.I2C1",
                    0x00, ResourceConsumer, , Exclusive,
                    )
            })
            OperationRegion (FGCP, GenericSerialBus, Zero, 0x0100)
            Field (FGCP, BufferAcc, NoLock, Preserve)
            {
                Connection (BQFG),
                Offset (0x04),
                AccessAs (BufferAcc, AttribBytes (0x02)),
                FG04,   8
            }
            Field (FGCP, BufferAcc, NoLock, Preserve)
            {
                Connection (BQFG),
                Offset (0x0C),
                AccessAs (BufferAcc, AttribBytes (0x02)),
                FG0C,   8
            }
            Field (FGCP, BufferAcc, NoLock, Preserve)
            {
                Connection (BQFG),
                Offset (0x0E),
                AccessAs (BufferAcc, AttribBytes (0x02)),
                FG0E,   8
            }
            Field (FGCP, BufferAcc, NoLock, Preserve)
            {
                Connection (BQFG),
                Offset (0x10),
                AccessAs (BufferAcc, AttribBytes (0x02)),
                FG10,   8
            }
            Field (FGCP, BufferAcc, NoLock, Preserve)
            {
                Connection (BQFG),
                Offset (0x1C),
                AccessAs (BufferAcc, AttribBytes (0x02)),
                FG1C,   8
            }
            Field (FGCP, BufferAcc, NoLock, Preserve)
            {
                Connection (BQFG),
                Offset (0x3C),
                AccessAs (BufferAcc, AttribBytes (0x02)),
                FG3C,   8
            }
            // el cargador (bq24296) en 6Bh
            Name (BQBC, ResourceTemplate ()
            {
                I2cSerialBusV2 (0x006B, ControllerInitiated, 0x00061A80,
                    AddressingMode7Bit, "\\_SB.I2C1",
                    0x00, ResourceConsumer, , Exclusive,
                    )
            })
            OperationRegion (DVBQ, GenericSerialBus, Zero, 0x20)
            Field (DVBQ, BufferAcc, NoLock, Preserve)
            {
                Connection (BQBC),
                AccessAs (BufferAcc, AttribByte),
                BQ00,   8,
                BQ01,   8,
                BQ02,   8,
                BQ03,   8,
                BQ04,   8,
                BQ05,   8,
                BQ06,   8,
                BQ07,   8,
                BQ08,   8
            }
            Device (BATC)
            {
                Name (_HID, EisaId ("PNP0C0A"))
                Name (_UID, One)
                Name (BUF4, Buffer (0x04) {0xFF})
                CreateByteField (BUF4, Zero, STA4)
                CreateWordField (BUF4, 0x02, VOLT)
                Name (BUFC, Buffer (0x04) {0xFF})
                CreateByteField (BUFC, Zero, STAC)
                CreateWordField (BUFC, 0x02, RECT)
                Name (BU0E, Buffer (0x04) {0xFF})
                CreateByteField (BU0E, Zero, ST0E)
                CreateWordField (BU0E, 0x02, FUEC)
                Name (BU10, Buffer (0x04) {0xFF})
                CreateByteField (BU10, Zero, ST10)
                CreateWordField (BU10, 0x02, AVCU)
                Name (BU1C, Buffer (0x04) {0xFF})
                CreateByteField (BU1C, Zero, ST1C)
                CreateWordField (BU1C, 0x02, PERC)
                Name (BU3C, Buffer (0x04) {0xFF})
                CreateByteField (BU3C, Zero, ST3C)
                CreateWordField (BU3C, 0x02, DECC)
                Name (TES2, Buffer (0x03) {0xFF})
                CreateByteField (TES2, Zero, STA2)
                Name (BIXP, Package (0x14)
                {
                    Zero, One, 0x053C, 0x053C, One, 0x0E74, 0x86, 0x35, 0x0100, 0x40,
                    0x0320, 0x251C, Zero, Zero, 0x64, 0x64, "Battery", "Battery", "LION", "LION"
                })
                Name (BSTP, Package (0x04) {Zero, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF})
                Method (_BIX, 0, NotSerialized)
                {
                    BU3C = FG3C
                    BU0E = FG0E
                    BIXP [0x02] = DECC
                    BIXP [0x03] = FUEC
                    Divide (FUEC, 0x10, Local1, Local0)
                    BIXP [0x06] = Local0
                    Divide (FUEC, 0x19, Local1, Local0)
                    BIXP [0x07] = Local0
                    Return (BIXP)
                }
                Method (_BST, 0, NotSerialized)
                {
                    BU10 = FG10
                    BUFC = FG0C
                    BUF4 = FG04
                    BU1C = FG1C
                    TES2 = BQ08
                    BU0E = FG0E
                    Local1 = AVCU
                    If ((Local1 & 0x8000))
                    {
                        BSTP [Zero] = One
                        Local1 = (0xFFFF - Local1)
                    }
                    Else
                    {
                        BSTP [Zero] = 0x02
                    }
                    BSTP [One] = Local1
                    BSTP [0x02] = RECT
                    BSTP [0x03] = VOLT
                    Return (BSTP)
                }
                Method (_STA, 0, NotSerialized)
                {
                    Return (0x1F)
                }
            }
        }

        Device (I2C2)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F41")
            Name (_CID, "80860F41")
            Name (_UID, 0x02)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x9091A000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000021}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_PS0, 0, NotSerialized)
            {
                PSAT &= 0xFFFFFFFC
                Local0 = PSAT
            }
            OperationRegion (KEYS, SystemMemory, 0x9091B000, 0x0100)
            Field (KEYS, DWordAcc, NoLock, WriteAsZeros)
            {
                Offset (0x84),
                PSAT,   32
            }
        }

        Device (I2C3)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F41")
            Name (_CID, "80860F41")
            Name (_UID, 0x03)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x90920000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000022}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_PS0, 0, NotSerialized)
            {
                PSAT &= 0xFFFFFFFC
                Local0 = PSAT
            }
            OperationRegion (KEYS, SystemMemory, 0x90921000, 0x0100)
            Field (KEYS, DWordAcc, NoLock, WriteAsZeros)
            {
                Offset (0x84),
                PSAT,   32
            }
            Device (SPBF)
            {
                Name (_ADR, Zero)
                Name (_HID, "SMO8500")
                Name (_CID, "SMO8500")
                Name (_UID, One)
                Method (_STA, 0, NotSerialized)
                {
                    If ((C3GS == 0x02))
                    {
                        Return (0x0F)
                    }
                    Return (Zero)
                }
                Method (_CRS, 0, NotSerialized)
                {
                    Name (SBUF, ResourceTemplate ()
                    {
                        I2cSerialBusV2 (0x000F, ControllerInitiated, 0x00061A80,
                            AddressingMode7Bit, "\\_SB.I2C3",
                            0x00, ResourceConsumer, , Exclusive,
                            )
                    })
                    Return (SBUF)
                }
            }
            Device (SPBB)
            {
                Name (_ADR, Zero)
                Name (_HID, "BSBA0150")
                Name (_CID, "INTACCL")
                Method (_STA, 0, NotSerialized)
                {
                    If ((C3GS == 0x05))
                    {
                        Return (0x0F)
                    }
                    Return (Zero)
                }
                Name (_CRS, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x0010, ControllerInitiated, 0x00061A80,
                        AddressingMode7Bit, "\\_SB.I2C3",
                        0x00, ResourceConsumer, , Exclusive,
                        )
                })
            }
        }

        Device (I2C4)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F41")
            Name (_CID, "80860F41")
            Name (_DDN, "Intel(R) I2C Controller #4 - 80860F44")
            Name (_UID, 0x04)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x90926000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000023}
                FixedDMA (0x0016, 0x0006, Width32bit, )
                FixedDMA (0x0017, 0x0007, Width32bit, )
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_PS3, 0, NotSerialized)
            {
                PSAT |= 0x03
                Local0 = PSAT
            }
            Method (_PS0, 0, NotSerialized)
            {
                PSAT &= 0xFFFFFFFC
                Local0 = PSAT
                Notify (^^I2C1.BATC, 0x80)
                Notify (^^I2C1.BATC, 0x81)
            }
            OperationRegion (KEYS, SystemMemory, 0x90927000, 0x0100)
            Field (KEYS, DWordAcc, NoLock, WriteAsZeros)
            {
                Offset (0x84),
                PSAT,   32
            }
            Device (TCS7)
            {
                Name (_ADR, Zero)
                Name (_HID, "FTSC9999")
                Name (_CID, "PNP0C50")
                Name (_HRV, One)
                Name (_S0W, Zero)
                Method (_PS3, 0, Serialized)
                {
                }
                Method (_PS0, 0, Serialized)
                {
                    If ((^^^GPO1.AVBL == One))
                    {
                        ^^^GPO1.TCD3 = Zero
                    }
                    Sleep (0x05)
                    Sleep (0x1E)
                    If ((^^^GPO1.AVBL == One))
                    {
                        ^^^GPO1.TCD3 = One
                    }
                    Sleep (0x78)
                }
                Method (_CRS, 0, NotSerialized)
                {
                    Name (RBUF, ResourceTemplate ()
                    {
                        I2cSerialBusV2 (0x0038, ControllerInitiated, 0x00061A80,
                            AddressingMode7Bit, "\\_SB.I2C4",
                            0x00, ResourceConsumer, , Exclusive,
                            )
                        Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive, ,, ) {0x00000044}
                        GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionOutputOnly,
                            "\\_SB.GPO1", 0x00, ResourceConsumer, ,
                            )
                            {   // Pin list
                                0x001A
                            }
                    })
                    Return (RBUF)
                }
                Method (_DSM, 4, Serialized)
                {
                    If ((Arg0 == ToUUID ("3cdff6f7-4267-4555-ad05-b30a3d8938de")))
                    {
                        Switch (ToInteger (Arg2))
                        {
                            Case (Zero)
                            {
                                Switch (ToInteger (Arg1))
                                {
                                    Case (One)
                                    {
                                        Return (Buffer (One) {0x03})
                                    }
                                    Default
                                    {
                                        Return (Buffer (One) {0x00})
                                    }
                                }
                            }
                            Case (One)
                            {
                                Return (Zero)
                            }
                            Default
                            {
                                Return (Zero)
                            }
                        }
                    }
                    Else
                    {
                        Return (Buffer (One) {0x00})
                    }
                }
                Method (_STA, 0, NotSerialized)
                {
                    If ((C4TP == 0x07))
                    {
                        Return (0x0F)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }
            }
            Device (TCS6)
            {
                Name (_ADR, Zero)
                Name (_HID, "GDIX1001")
                Name (_CID, "GDIX1001")
                Method (_STA, 0, NotSerialized)
                {
                    If ((C4TP == 0x06))
                    {
                        Return (0x0F)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }
                Name (_CRS, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x0014, ControllerInitiated, 0x00061A80,
                        AddressingMode7Bit, "\\_SB.I2C4",
                        0x00, ResourceConsumer, , Exclusive,
                        )
                    Interrupt (ResourceConsumer, Edge, ActiveHigh, Exclusive, ,, ) {0x00000044}
                })
            }
        }

        Device (I2C5)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F41")
            Name (_CID, "80860F41")
            Name (_DDN, "Intel(R) I2C Controller #5 - 80860F45")
            Name (_UID, 0x05)
            Method (_SEM, 0, NotSerialized)
            {
                Return (Zero)           // Crystal Cove («CCOVE»): no la comparte con la PUNIT
            }
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x9092C000, 0x00001000, )
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000024}
            })
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Device (PMIC)
            {
                Name (_ADR, Zero)
                Name (_HID, "INT33FD")
                Name (_CID, "INT33FD")
                Name (_UID, One)
                Method (_STA, 0, NotSerialized)
                {
                    Return (0x0F)
                }
                Name (_CRS, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x005E, ControllerInitiated, 0x000F4240,
                        AddressingMode7Bit, "\\_SB.I2C5",
                        0x00, ResourceConsumer, , Exclusive,
                        )
                })
            }
        }
    }
}
