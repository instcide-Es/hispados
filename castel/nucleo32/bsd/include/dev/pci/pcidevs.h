/* dev/pci/pcidevs.h - (CAPA-BSD) los fabricantes y productos de PCI con los
 * nombres que usan los controladores de BSD traídos: SOLO los que piden
 * esos controladores (al traer otro, se añaden los suyos). Los números son
 * los identificadores PCI de cada aparato. Escrito para Hispa-Pentium: el
 * pcidevs.h de OpenBSD/NetBSD lleva la licencia BSD de 4 cláusulas (la de
 * la «publicidad»), que no casa con la GPL, y por eso NO se ha traído.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_DEV_PCI_PCIDEVS_H_
#define _HISPA_BSD_DEV_PCI_PCIDEVS_H_

#define PCI_VENDOR_AMD 0x1022
#define PCI_VENDOR_TRIDENT 0x1023
#define PCI_VENDOR_SIS 0x1039
#define PCI_VENDOR_ALI 0x10b9
#define PCI_VENDOR_NVIDIA 0x10de
#define PCI_VENDOR_INTEL 0x8086

/* autri: Trident 4DWave, SiS 7018, ALi M5451 */
#define PCI_PRODUCT_TRIDENT_4DWAVE_DX 0x2000
#define PCI_PRODUCT_TRIDENT_4DWAVE_NX 0x2001
#define PCI_PRODUCT_SIS_7018 0x7018
#define PCI_PRODUCT_ALI_M5451 0x5451

/* auich: el AC'97 de los puentes sur de Intel y los compatibles */
#define PCI_PRODUCT_INTEL_82801AA_ACA 0x2415
#define PCI_PRODUCT_INTEL_82801AB_ACA 0x2425
#define PCI_PRODUCT_INTEL_82801BA_ACA 0x2445
#define PCI_PRODUCT_INTEL_82801CA_ACA 0x2485
#define PCI_PRODUCT_INTEL_82801DB_ACA 0x24c5
#define PCI_PRODUCT_INTEL_82801EB_ACA 0x24d5
#define PCI_PRODUCT_INTEL_6300ESB_ACA 0x25a6
#define PCI_PRODUCT_INTEL_82801FB_ACA 0x266e
#define PCI_PRODUCT_INTEL_6321ESB_ACA 0x2698
#define PCI_PRODUCT_INTEL_82801GB_ACA 0x27de
#define PCI_PRODUCT_INTEL_82440MX_ACA 0x7195
#define PCI_PRODUCT_SIS_7012_ACA 0x7012
#define PCI_PRODUCT_NVIDIA_NFORCE_ACA 0x01b1
#define PCI_PRODUCT_NVIDIA_NFORCE2_ACA 0x006a
#define PCI_PRODUCT_NVIDIA_NFORCE2_400_ACA 0x008a
#define PCI_PRODUCT_NVIDIA_NFORCE3_ACA 0x00da
#define PCI_PRODUCT_NVIDIA_NFORCE3_250_ACA 0x00ea
#define PCI_PRODUCT_NVIDIA_NFORCE4_AC 0x0059
#define PCI_PRODUCT_NVIDIA_MCP04_AC97 0x003a
#define PCI_PRODUCT_NVIDIA_MCP51_ACA 0x026b
#define PCI_PRODUCT_AMD_PBC768_ACA 0x7445
#define PCI_PRODUCT_AMD_8111_ACA 0x746d
#endif
