/* sys/device.h - (CAPA-BSD) autoconf(9) de OpenBSD visto desde un
 * controlador: struct device (lo primero de su «softc»), cfdriver y
 * cfattach (tamaño, match, attach, detach, activate). Los campos y su
 * orden, los de OpenBSD; la lista de dispositivos es una lista sencilla.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_DEVICE_H_
#define _HISPA_BSD_SYS_DEVICE_H_
#include <sys/types.h>

enum devclass { DV_DULL, DV_CPU, DV_DISK, DV_IFNET, DV_TAPE, DV_TTY };

#define DVACT_DEACTIVATE 1
#define DVACT_QUIESCE 2
#define DVACT_SUSPEND 3
#define DVACT_RESUME 4
#define DVACT_WAKEUP 5
#define DVACT_POWERDOWN 6

struct cfdata;
struct device {
	enum devclass dv_class;
	struct device *dv_sig;		/* (Hispa) el siguiente de todos */
	struct cfdata *dv_cfdata;
	int dv_unit;
	char dv_xname[16];
	struct device *dv_parent;
	int dv_flags;
	int dv_ref;
};
#define DVF_ACTIVE 0x0001

struct cfattach;
struct cfdriver;
struct cfdata {
	const struct cfattach *cf_attach;
	struct cfdriver *cf_driver;
	short cf_unit;
	short cf_fstate;
	long *cf_loc;
	int cf_flags;
	short *cf_parents;
	int cf_locnames;
	short cf_starunit1;
};

typedef int (*cfmatch_t)(struct device *, void *, void *);
typedef int (*cfprint_t)(void *, const char *);
#define QUIET 0
#define UNCONF 1
#define UNSUPP 2

struct cfattach {
	size_t ca_devsize;
	cfmatch_t ca_match;
	void (*ca_attach)(struct device *, struct device *, void *);
	int (*ca_detach)(struct device *, int);
	int (*ca_activate)(struct device *, int);
};
struct cfdriver {
	void **cd_devs;
	char *cd_name;
	enum devclass cd_class;
	int cd_mode;
	int cd_ndevs;
};

struct device *config_found_sm(struct device *, void *, cfprint_t, cfmatch_t);
#define config_found(d, a, p) config_found_sm((d), (a), (p), NULL)
int config_activate_children(struct device *, int);
int config_detach(struct device *, int);
void config_defer(struct device *, void (*)(struct device *));
void config_mountroot(struct device *, void (*)(struct device *));
#endif
