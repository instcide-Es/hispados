/* dev/pci/pcivar.h - (CAPA-BSD) pci(9) de OpenBSD visto desde un
 * controlador: lo que recibe en attach (pci_attach_args), la configuración,
 * los registros base (BAR) y la interrupción. La etiqueta de un aparato es
 * la de Hispa: bus << 16 | aparato << 11 | función << 8.
 * La interrupción NO se engancha a la línea: pci_intr_establish apunta la
 * función y la capa la llama por sondeo (bsd_tic), con la línea INTx del
 * aparato apagada en su orden PCI (bit 10) si el aparato lo admite, para no
 * molestar a quien comparta la IRQ (como wifi/compat/).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_DEV_PCI_PCIVAR_H_
#define _HISPA_BSD_DEV_PCI_PCIVAR_H_
#include <sys/types.h>
#include <sys/device.h>
#include <machine/bus.h>
#include <machine/intr.h>
#include <dev/pci/pcireg.h>

typedef u_int32_t pcireg_t;
typedef u_int32_t pcitag_t;
struct hispa_pci_chipset { int relleno; };
typedef struct hispa_pci_chipset *pci_chipset_tag_t;
typedef struct { pcitag_t ih_tag; int ih_linea; int ih_patilla; } pci_intr_handle_t;

struct pci_attach_args {
	bus_space_tag_t pa_iot;
	bus_space_tag_t pa_memt;
	bus_dma_tag_t pa_dmat;
	pci_chipset_tag_t pa_pc;
	int pa_flags;
	u_int pa_domain;
	u_int pa_bus;
	u_int pa_device;
	u_int pa_function;
	pcitag_t pa_tag;
	pcireg_t pa_id, pa_class;
	pcitag_t *pa_bridgetag;
	u_int pa_intrswiz;
	pcitag_t pa_intrtag;
	u_char pa_intrpin;
	u_char pa_intrline;
	u_char pa_rawintrpin;
};
#define PCI_FLAGS_IO_ENABLED 0x01
#define PCI_FLAGS_MEM_ENABLED 0x02
#define PCI_FLAGS_MRL_OKAY 0x04
#define PCI_FLAGS_MRM_OKAY 0x08
#define PCI_FLAGS_MWI_OKAY 0x10
#define PCI_FLAGS_MSI_ENABLED 0x20

struct pci_matchid {
	pci_vendor_id_t pm_vid;
	pci_product_id_t pm_pid;
};

pcireg_t pci_conf_read(pci_chipset_tag_t, pcitag_t, int);
void pci_conf_write(pci_chipset_tag_t, pcitag_t, int, pcireg_t);
pcitag_t pci_make_tag(pci_chipset_tag_t, int, int, int);
void pci_decompose_tag(pci_chipset_tag_t, pcitag_t, int *, int *, int *);
int pci_mapreg_probe(pci_chipset_tag_t, pcitag_t, int, pcireg_t *);
pcireg_t pci_mapreg_type(pci_chipset_tag_t, pcitag_t, int);
int pci_mapreg_info(pci_chipset_tag_t, pcitag_t, int, pcireg_t, bus_addr_t *, bus_size_t *, int *);
int pci_mapreg_map(struct pci_attach_args *, int, pcireg_t, int, bus_space_tag_t *, bus_space_handle_t *,
	bus_addr_t *, bus_size_t *, bus_size_t);
int pci_get_capability(pci_chipset_tag_t, pcitag_t, int, int *, pcireg_t *);
int pci_matchbyid(struct pci_attach_args *, const struct pci_matchid *, int);
int pci_set_powerstate(pci_chipset_tag_t, pcitag_t, int);
int pci_intr_map(struct pci_attach_args *, pci_intr_handle_t *);
int pci_intr_map_msi(struct pci_attach_args *, pci_intr_handle_t *);
const char *pci_intr_string(pci_chipset_tag_t, pci_intr_handle_t);
void *pci_intr_establish(pci_chipset_tag_t, pci_intr_handle_t, int, int (*)(void *), void *, const char *);
void pci_intr_disestablish(pci_chipset_tag_t, void *);
int pci_find_device(struct pci_attach_args *, int (*)(struct pci_attach_args *));
const char *pci_findvendor(pcireg_t);
#endif
