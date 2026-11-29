/*
 * acer-bt.asl - (BT-UART) una SSDT de prueba sacada de la DSDT de verdad del
 * Acer One 10 S1002 (la de EQUIPO\DSDT.BIN del 28/11/2026, desensamblada con
 * iasl): la HSUART 1 de LPSS en modo ACPI (URT1, 80860F0A _UID 1: su _CRS con
 * la zona, la Interrupt 39 y sus FixedDMA 2 y 3; su _PS0, que pone en D0 el
 * PSAT de su región KEYS, en U11A + 84h) y lo que cuelga de ella: el
 * Bluetooth de la Realtek RTL8723BS (BTH1, OBDA8723, con WIBT = 1: su
 * UartSerialBusV2 a 115200 baudios, paridad par y RTS/CTS; las patillas 25 y
 * 24 de GPO1 —«device-wake» y «enable», por ese orden— y la GpioInt 17 de
 * GPO2, «host-wake») y el Broadcom que no lleva (BTH0, BCM2E67, WIBT = 2).
 * Va con acer-real.aml (que pone GPO1); aquí, GPO2 (SUS). Las direcciones de
 * la UART (U10A, U11A) son de mentira: las de verdad las pone la BIOS en la
 * GNVS y las dirá el \UART.TXT del Acer. La DSDT de verdad no va en el
 * repositorio (ni la MSDM).
 *
 * Se hace con: iasl -p acer-bt tests/acpi/acer-bt.asl (tests/acpi/acer-bt.aml)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
DefinitionBlock ("", "SSDT", 2, "HISPA ", "ACERBT", 0x00000001)
{
    Name (\WIBT, One)               // el Bluetooth que lleva: el de la Realtek (BTH1)
    Name (\U10A, 0x9090C000)        // (de mentira) la zona de la HSUART 1
    Name (\U10L, 0x00001000)
    Name (\U11A, 0x9090D000)        // (de mentira) su configuración PCI (la región KEYS)
    Name (\L13D, Zero)
    Scope (\_SB)
    {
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

        Device (URT1)
        {
            Name (_ADR, Zero)
            Name (_HID, "80860F0A")
            Name (_CID, "80860F0A")
            Name (_DDN, "Intel(R) HS-UART Controller #1 - 80860F0A")
            Name (_UID, One)
            Name (RBUF, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x00000000, 0x00001000, _Y13)
                Interrupt (ResourceConsumer, Level, ActiveLow, Exclusive, ,, ) {0x00000027}
                FixedDMA (0x0002, 0x0002, Width32bit, )
                FixedDMA (0x0003, 0x0003, Width32bit, )
            })
            Method (_CRS, 0, NotSerialized)
            {
                CreateDWordField (RBUF, \_SB.URT1._Y13._BAS, B0BA)
                CreateDWordField (RBUF, \_SB.URT1._Y13._LEN, B0LN)
                B0BA = U10A
                B0LN = U10L
                Return (RBUF)
            }
            Method (_STA, 0, NotSerialized)
            {
                If (((U10A == Zero) || (L13D == One)))
                {
                    Return (Zero)
                }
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
            }
            OperationRegion (KEYS, SystemMemory, U11A, 0x0100)
            Field (KEYS, DWordAcc, NoLock, WriteAsZeros)
            {
                Offset (0x84),
                PSAT,   32
            }

            Device (BTH1)
            {
                Name (_HID, "OBDA8723")
                Method (_STA, 0, NotSerialized)
                {
                    If ((WIBT == One))
                    {
                        Return (0x0F)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }
                Method (_CRS, 0, NotSerialized)
                {
                    Name (WBUF, ResourceTemplate ()
                    {
                        UartSerialBusV2 (0x0001C200, DataBitsEight, StopBitsOne,
                            0xC0, LittleEndian, ParityTypeEven, FlowControlHardware,
                            0x0020, 0x0020, "\\_SB.URT1",
                            0x00, ResourceConsumer, , Exclusive,
                            )
                        GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionOutputOnly,
                            "\\_SB.GPO1", 0x00, ResourceConsumer, ,
                            )
                            {   // Pin list
                                0x0019
                            }
                        GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionOutputOnly,
                            "\\_SB.GPO1", 0x00, ResourceConsumer, ,
                            )
                            {   // Pin list
                                0x0018
                            }
                        GpioInt (Edge, ActiveHigh, Exclusive, PullNone, 0x0000,
                            "\\_SB.GPO2", 0x00, ResourceConsumer, ,
                            )
                            {   // Pin list
                                0x0011
                            }
                    })
                    Return (WBUF)
                }
            }

            Device (BTH0)
            {
                Name (_HID, "BCM2E67")
                Method (_STA, 0, NotSerialized)
                {
                    If ((WIBT == 0x02))
                    {
                        Return (0x0F)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }
                Method (_CRS, 0, NotSerialized)
                {
                    Name (CBUF, ResourceTemplate ()
                    {
                        UartSerialBusV2 (0x0001C200, DataBitsEight, StopBitsOne,
                            0xFC, LittleEndian, ParityTypeNone, FlowControlHardware,
                            0x0020, 0x0020, "\\_SB.URT1",
                            0x00, ResourceConsumer, , Exclusive,
                            )
                        GpioInt (Edge, ActiveLow, Exclusive, PullNone, 0x0000,
                            "\\_SB.GPO2", 0x00, ResourceConsumer, ,
                            )
                            {   // Pin list
                                0x0011
                            }
                        GpioIo (Exclusive, PullDefault, 0x0000, 0x0000, IoRestrictionOutputOnly,
                            "\\_SB.GPO1", 0x00, ResourceConsumer, ,
                            )
                            {   // Pin list
                                0x0018
                            }
                    })
                    Return (CBUF)
                }
            }
        }
    }
}
