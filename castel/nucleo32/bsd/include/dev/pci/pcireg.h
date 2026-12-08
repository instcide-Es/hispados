/* dev/pci/pcireg.h - (CAPA-BSD) los registros de configuración de PCI con
 * los nombres que usan los controladores de BSD. Los números son los de la
 * norma PCI. Escrito para Hispa-Pentium: el pcireg.h de OpenBSD/NetBSD lleva
 * la licencia BSD de 4 cláusulas (la de la «publicidad»), que no casa con la
 * GPL, y por eso NO se ha traído.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_DEV_PCI_PCIREG_H_
#define _HISPA_BSD_DEV_PCI_PCIREG_H_
#include <sys/types.h>

typedef u_int16_t pci_vendor_id_t;
typedef u_int16_t pci_product_id_t;
typedef u_int8_t pci_class_t;
typedef u_int8_t pci_subclass_t;
typedef u_int8_t pci_interface_t;
typedef u_int8_t pci_revision_t;
typedef u_int8_t pci_intr_pin_t;
typedef u_int8_t pci_intr_line_t;

/* 00h: quién es */
#define PCI_ID_REG 0x00
#define PCI_VENDOR(id) ((id) & 0xffff)
#define PCI_PRODUCT(id) (((id) >> 16) & 0xffff)
#define PCI_ID_CODE(v, p) (((v) & 0xffff) | (((p) & 0xffff) << 16))

/* 04h: la orden (abajo) y el estado (arriba) */
#define PCI_COMMAND_STATUS_REG 0x04
#define PCI_COMMAND_IO_ENABLE 0x00000001
#define PCI_COMMAND_MEM_ENABLE 0x00000002
#define PCI_COMMAND_MASTER_ENABLE 0x00000004
#define PCI_COMMAND_INVALIDATE_ENABLE 0x00000010
#define PCI_COMMAND_PARITY_ENABLE 0x00000040
#define PCI_COMMAND_SERR_ENABLE 0x00000100
#define PCI_COMMAND_BACKTOBACK_ENABLE 0x00000200
#define PCI_COMMAND_INTERRUPT_DISABLE 0x00000400
#define PCI_STATUS_CAPLIST_SUPPORT 0x00100000

/* 08h: la clase y la revisión */
#define PCI_CLASS_REG 0x08
#define PCI_CLASS(d) (((d) >> 24) & 0xff)
#define PCI_SUBCLASS(d) (((d) >> 16) & 0xff)
#define PCI_INTERFACE(d) (((d) >> 8) & 0xff)
#define PCI_REVISION(d) ((d) & 0xff)
#define PCI_CLASS_PREHISTORIC 0x00
#define PCI_CLASS_MASS_STORAGE 0x01
#define PCI_CLASS_NETWORK 0x02
#define PCI_CLASS_DISPLAY 0x03
#define PCI_CLASS_MULTIMEDIA 0x04
#define PCI_CLASS_MEMORY 0x05
#define PCI_CLASS_BRIDGE 0x06
#define PCI_CLASS_COMMUNICATIONS 0x07
#define PCI_CLASS_SYSTEM 0x08
#define PCI_CLASS_INPUT 0x09
#define PCI_CLASS_SERIALBUS 0x0c
#define PCI_CLASS_WIRELESS 0x0d
#define PCI_SUBCLASS_NETWORK_ETHERNET 0x00
#define PCI_SUBCLASS_MULTIMEDIA_VIDEO 0x00
#define PCI_SUBCLASS_MULTIMEDIA_AUDIO 0x01
#define PCI_SUBCLASS_MULTIMEDIA_HDAUDIO 0x03

/* 0Ch: la cabecera */
#define PCI_BHLC_REG 0x0c
#define PCI_HDRTYPE(b) (((b) >> 16) & 0xff)
#define PCI_HDRTYPE_TYPE(b) (PCI_HDRTYPE(b) & 0x7f)
#define PCI_HDRTYPE_MULTIFN(b) ((PCI_HDRTYPE(b) & 0x80) != 0)

/* 10h-24h: los registros base */
#define PCI_MAPREG_START 0x10
#define PCI_MAPREG_END 0x28
#define PCI_MAPREG_TYPE(mr) ((mr) & 0x00000001)
#define PCI_MAPREG_TYPE_MEM 0x00000000
#define PCI_MAPREG_TYPE_IO 0x00000001
#define PCI_MAPREG_MEM_TYPE(mr) ((mr) & 0x00000006)
#define PCI_MAPREG_MEM_TYPE_32BIT 0x00000000
#define PCI_MAPREG_MEM_TYPE_32BIT_1M 0x00000002
#define PCI_MAPREG_MEM_TYPE_64BIT 0x00000004
#define PCI_MAPREG_MEM_PREFETCHABLE(mr) (((mr) & 0x00000008) != 0)
#define PCI_MAPREG_MEM_ADDR(mr) ((mr) & 0xfffffff0)
#define PCI_MAPREG_IO_ADDR(mr) ((mr) & 0xfffffffc)

/* 2Ch: el subsistema; 34h: la lista de capacidades; 3Ch: la interrupción */
#define PCI_SUBSYS_ID_REG 0x2c
#define PCI_CAPLISTPTR_REG 0x34
#define PCI_CAPLIST_PTR(cpr) ((cpr) & 0xfc)
#define PCI_CAPLIST_NEXT(cr) (((cr) >> 8) & 0xfc)
#define PCI_CAPLIST_CAP(cr) ((cr) & 0xff)
#define PCI_CAP_PWRMGMT 0x01
#define PCI_CAP_AGP 0x02
#define PCI_CAP_MSI 0x05
#define PCI_CAP_PCIEXPRESS 0x10
#define PCI_CAP_MSIX 0x11
#define PCI_PMCSR 0x04
#define PCI_PMCSR_STATE_MASK 0x03
#define PCI_PMCSR_STATE_D0 0x00
#define PCI_PMCSR_STATE_D1 0x01
#define PCI_PMCSR_STATE_D2 0x02
#define PCI_PMCSR_STATE_D3 0x03
#define PCI_INTERRUPT_REG 0x3c
#define PCI_INTERRUPT_PIN(icr) (((icr) >> 8) & 0xff)
#define PCI_INTERRUPT_LINE(icr) ((icr) & 0xff)
#define PCI_INTERRUPT_PIN_NONE 0x00
#define PCI_INTERRUPT_PIN_A 0x01
#endif
