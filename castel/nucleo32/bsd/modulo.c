/* modulo.c - (CAPA-BSD) los MÓDULOS DE CONTROLADOR (.HBD): buscarlos en la
 * carpeta de controladores, leer su ficha y, cuando hay un aparato suyo,
 * cargarlos (bsd/LEEME.md, «El paquete de un controlador»).
 *
 * Un .HBD es un ELF de 32 bits reubicable (i386, lo que deja «ld -r»): el
 * código del controlador tal como lo compila gcc, con sus nombres sin
 * resolver (malloc, printf, bus_space_read_4, pci_conf_read...). Cargarlo es:
 *   1. poner en memoria sus secciones (código, datos, datos a cero);
 *   2. resolver cada nombre sin definir contra la tabla de la capa
 *      (exporta.c); si falta uno, el módulo no se carga y se dice cuál;
 *   3. aplicar las reubicaciones (R_386_32, R_386_PC32 y R_386_PLT32);
 *   4. leer su ficha (hispa/modulo.h), ya con sus punteros a cfdriver y
 *      cfattach.
 * La ficha lleva los identificadores PCI: se lee SIN cargar el módulo, y
 * solo se carga el que tiene un aparato delante.
 *
 * Dónde se buscan: \HISPA\DRIVERS de la unidad del sistema (donde los deja
 * un paquete) y, si no existe (el CD sin instalar: todo va en la raíz de M:),
 * la carpeta del sistema.
 * El microcódigo que pida un controlador (loadfirmware) se lee de
 * \HISPA\FIRMWARE: lo pone el usuario; Hispa no lo lleva.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/malloc.h>
#include "hispa.h"
#include "capa.h"

#define SC_ENTRADA 12
struct entrada_fat {
	char nombre[13];
	u8 atributos;
	u16 reservado;
	u32 tam;
	u16 fecha, hora;
	u32 cluster, libre;
};

/* ---- ELF de 32 bits ---- */
struct elf_cab {
	u8 ident[16];
	u16 tipo, maquina;
	u32 version, entrada, phoff, shoff, banderas;
	u16 ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};
struct elf_sec {
	u32 nombre, tipo, banderas, dir, desde, largo, enlace, info, alineado, entsize;
};
struct elf_sim {
	u32 nombre, valor, largo;
	u8 info, otro;
	u16 seccion;
};
struct elf_rel {
	u32 donde, info;
};
#define ET_REL 1
#define EM_386 3
#define SHT_PROGBITS 1
#define SHT_SYMTAB 2
#define SHT_STRTAB 3
#define SHT_NOBITS 8
#define SHT_REL 9
#define SHF_ALLOC 2
#define SHN_UNDEF 0
#define SHN_ABS 0xFFF1
#define SHN_COMMON 0xFFF2
#define R_386_32 1
#define R_386_PC32 2
#define R_386_PLT32 4
#define MAX_SECCIONES 64
#define MAX_MODULO (512 * 1024)

static u8 *temp;			/* el archivo, entero (el mismo sitio para todos) */

static int lee_modulo(const char *ruta, u32 *n)
{
	int r;

	if (!temp && !(temp = h_memoria(MAX_MODULO)))
		return 0;
	r = h_lee_archivo(ruta, temp, MAX_MODULO);
	if (r < (int)sizeof(struct elf_cab) || r >= MAX_MODULO)
		return 0;
	*n = (u32)r;
	return 1;
}

/* la cabecera y la tabla de secciones, comprobadas contra el tamaño del
 * archivo (un .HBD lo puede haber puesto cualquiera con permiso de
 * administrador, pero que uno roto no tumbe el servicio) */
static struct elf_sec *secciones(u32 n, u32 *cuantas, const char **nombres)
{
	struct elf_cab *c = (struct elf_cab *)temp;
	struct elf_sec *s;
	u32 i;

	if (c->ident[0] != 0x7F || c->ident[1] != 'E' || c->ident[2] != 'L' || c->ident[3] != 'F' || c->ident[4] != 1 || c->ident[5] != 1 ||
	    c->tipo != ET_REL || c->maquina != EM_386 || c->shentsize != sizeof(struct elf_sec) || !c->shnum || c->shnum > MAX_SECCIONES ||
	    c->shoff > n || (u32)c->shnum * sizeof(struct elf_sec) > n - c->shoff || c->shstrndx >= c->shnum)
		return 0;
	s = (struct elf_sec *)(temp + c->shoff);
	for (i = 0; i < c->shnum; i++)
		if (s[i].tipo != SHT_NOBITS && (s[i].desde > n || s[i].largo > n - s[i].desde))
			return 0;
	if (s[c->shstrndx].tipo != SHT_STRTAB || !s[c->shstrndx].largo || temp[s[c->shstrndx].desde + s[c->shstrndx].largo - 1])
		return 0;
	for (i = 0; i < c->shnum; i++)
		if (s[i].nombre >= s[c->shstrndx].largo)
			return 0;
	*cuantas = c->shnum;
	*nombres = (const char *)temp + s[c->shstrndx].desde;
	return s;
}

static int busca_seccion(struct elf_sec *s, u32 cuantas, const char *nombres, const char *cual)
{
	u32 i;

	for (i = 1; i < cuantas; i++)
		if (!strcmp(nombres + s[i].nombre, cual))
			return (int)i;
	return -1;
}

/* la ficha de un .HBD, sin cargarlo; 1 si es un módulo que esta capa lleva */
static int lee_ficha(const char *ruta, struct hbd_ficha *f)
{
	struct elf_sec *s;
	const char *nombres;
	u32 n, cuantas;
	int k;

	if (!lee_modulo(ruta, &n) || !(s = secciones(n, &cuantas, &nombres)))
		return 0;
	k = busca_seccion(s, cuantas, nombres, ".hispa.modulo");
	if (k < 0 || s[k].tipo != SHT_PROGBITS || s[k].largo < sizeof *f)
		return 0;
	memcpy(f, temp + s[k].desde, sizeof *f);
	f->cd = 0;
	f->ca = 0;
	f->posicion = 0;
	f->nombre[sizeof f->nombre - 1] = 0;
	f->origen[sizeof f->origen - 1] = 0;
	f->licencia[sizeof f->licencia - 1] = 0;
	f->firmware[sizeof f->firmware - 1] = 0;
	if (f->magia != HBD_MAGIA || f->n_ids > HBD_MAX_IDS)
		return 0;
	if (f->abi != HBD_ABI) {
		bsd_printf("capa: %s es para otra version de la capa (la %u; esta es la %u): no se usa\n", ruta, (unsigned)f->abi, HBD_ABI);
		return 0;
	}
	return 1;
}

static int en_carpeta(const char *carpeta)
{
	struct entrada_fat e;
	struct bsd_candidato *c;
	struct hbd_ficha f;
	char ruta[80];
	u32 m;
	int n = 0;

	m = sc(SC_ABRIR, (u32)carpeta, 0, 0);
	if (ES_ERROR(m))
		return -1;
	while (sc(SC_ENTRADA, m, (u32)&e, 0) == 1) {
		u32 l;

		e.nombre[12] = 0;
		l = strlen(e.nombre);
		if (l <= 4 || strcmp(e.nombre + l - 4, ".HBD") || (e.atributos & 0x10))
			continue;
		l = strlen(carpeta);
		formatear(ruta, sizeof ruta, "%s%s%s", carpeta, l && carpeta[l - 1] == '\\' ? "" : "\\", e.nombre);
		if (!lee_ficha(ruta, &f)) {
			bsd_printf("capa: %s no es un modulo de controlador que valga\n", ruta);
			continue;
		}
		c = bsd_candidato_nuevo();
		if (!c)
			break;
		c->ficha = f;
		h_copia(c->ruta, ruta, sizeof c->ruta);
		n++;
	}
	sc(SC_CERRAR, m, 0, 0);
	return n;
}

int bsd_modulos_busca(void)
{
	char d[64];
	int n;
	u32 l;

	h_ruta(d, sizeof d, "DRIVERS");
	n = en_carpeta(d);
	if (n < 0) {
		/* (sin \HISPA\DRIVERS: la carpeta del sistema, sin la barra del final;
		 * la raíz, «M:\», con ella) */
		h_ruta(d, sizeof d, "");
		l = strlen(d);
		if (l > 3 && d[l - 1] == '\\')
			d[l - 1] = 0;
		n = en_carpeta(d);
	}
	return n < 0 ? 0 : n;
}

static int dentro(const u8 *base, u32 total, const void *p, u32 n)
{
	return (u32)p >= (u32)base && (u32)p - (u32)base < total && n <= total - ((u32)p - (u32)base);
}

int bsd_modulo_carga(struct bsd_candidato *c)
{
	struct elf_sec *s;
	struct elf_sim *sim = 0;
	const char *nombres, *textos = 0;
	u32 n, cuantas, i, j, total = 0, n_sim = 0, largo_textos = 0, faltan = 0;
	u32 dir[MAX_SECCIONES];
	u8 *base;
	int k;

	if (!lee_modulo(c->ruta, &n) || !(s = secciones(n, &cuantas, &nombres)))
		return 0;
	/* 1. cuánto ocupa lo que se queda en memoria, y dónde va cada sección */
	for (i = 1; i < cuantas; i++) {
		u32 al = s[i].alineado ? s[i].alineado : 1;

		dir[i] = 0;
		if (!(s[i].banderas & SHF_ALLOC) || !s[i].largo)
			continue;
		if (al > 4096 || (al & (al - 1)) || s[i].largo > MAX_MODULO)
			return 0;
		total = (total + al - 1) & ~(al - 1);
		dir[i] = total | 0x80000000u;	/* (por ahora, el desplazamiento) */
		total += s[i].largo;
		if (total > 4 * MAX_MODULO)
			return 0;
	}
	if (!total || !(base = h_memoria(total + 4096)))
		return 0;
	base = (u8 *)(((u32)base + 4095) & ~4095u);
	for (i = 1; i < cuantas; i++) {
		if (!dir[i])
			continue;
		dir[i] = (u32)base + (dir[i] & 0x7FFFFFFF);
		if (s[i].tipo != SHT_NOBITS)
			memcpy((void *)dir[i], temp + s[i].desde, s[i].largo);
		/* (lo de SHT_NOBITS ya está a cero: la memoria viene a cero) */
	}
	/* 2. los símbolos */
	for (i = 1; i < cuantas; i++)
		if (s[i].tipo == SHT_SYMTAB && s[i].entsize == sizeof(struct elf_sim) && s[i].enlace < cuantas && s[s[i].enlace].tipo == SHT_STRTAB) {
			sim = (struct elf_sim *)(temp + s[i].desde);
			n_sim = s[i].largo / sizeof(struct elf_sim);
			textos = (const char *)temp + s[s[i].enlace].desde;
			largo_textos = s[s[i].enlace].largo;
		}
	if (!sim || !largo_textos || textos[largo_textos - 1])
		return 0;
	for (j = 0; j < n_sim; j++) {
		if (sim[j].nombre >= largo_textos)
			return 0;
		if (sim[j].seccion == SHN_UNDEF) {
			void *p = j && textos[sim[j].nombre] ? bsd_exportado(textos + sim[j].nombre) : 0;

			if (!p && j && textos[sim[j].nombre] && (sim[j].info >> 4) != 2) {	/* (2: débil, puede faltar) */
				bsd_printf("capa: %s pide «%s», que la capa no tiene\n", c->ficha.nombre, textos + sim[j].nombre);
				faltan++;
			}
			sim[j].valor = (u32)p;
		} else if (sim[j].seccion == SHN_ABS)
			;
		else if (sim[j].seccion == SHN_COMMON || sim[j].seccion >= cuantas) {
			bsd_printf("capa: %s: el simbolo «%s» no se sabe poner\n", c->ficha.nombre, textos + sim[j].nombre);
			return 0;
		} else {
			/* (de una sección que no se queda en memoria: sin uso) */
			if (sim[j].valor > s[sim[j].seccion].largo)
				return 0;
			sim[j].valor += dir[sim[j].seccion];
		}
	}
	if (faltan)
		return 0;
	/* 3. las reubicaciones */
	for (i = 1; i < cuantas; i++) {
		struct elf_rel *r;
		u32 nr, d;

		if (s[i].tipo != SHT_REL || s[i].info >= cuantas || !dir[s[i].info])
			continue;
		if (s[i].entsize != sizeof(struct elf_rel))
			return 0;
		r = (struct elf_rel *)(temp + s[i].desde);
		nr = s[i].largo / sizeof(struct elf_rel);
		d = s[i].info;
		for (j = 0; j < nr; j++) {
			u32 cual = r[j].info >> 8, tipo = r[j].info & 0xFF, *p, v;

			if (cual >= n_sim || r[j].donde > s[d].largo || s[d].largo - r[j].donde < 4 || s[d].tipo == SHT_NOBITS)
				return 0;
			p = (u32 *)(dir[d] + r[j].donde);
			v = sim[cual].valor;
			if (tipo == 0)
				continue;		/* (R_386_NONE) */
			if (tipo == R_386_32)
				*p += v;
			else if (tipo == R_386_PC32 || tipo == R_386_PLT32)
				*p += v - (u32)p;
			else {
				bsd_printf("capa: %s: una reubicacion de clase %u, que no se lleva\n", c->ficha.nombre, (unsigned)tipo);
				return 0;
			}
		}
	}
	/* 4. la ficha, ya con sus punteros */
	k = busca_seccion(s, cuantas, nombres, ".hispa.modulo");
	if (k < 0 || !dir[k] || s[k].largo < sizeof(struct hbd_ficha))
		return 0;
	c->ficha.cd = ((struct hbd_ficha *)dir[k])->cd;
	c->ficha.ca = ((struct hbd_ficha *)dir[k])->ca;
	c->ficha.posicion = ((struct hbd_ficha *)dir[k])->posicion;
	/* cfdriver, cfattach y sus funciones: enteros dentro del módulo */
	if (!dentro(base, total, c->ficha.cd, sizeof *c->ficha.cd) || !dentro(base, total, c->ficha.ca, sizeof *c->ficha.ca) ||
	    !dentro(base, total, c->ficha.ca->ca_match, 1) || !dentro(base, total, c->ficha.ca->ca_attach, 1) ||
	    (c->ficha.posicion && !dentro(base, total, c->ficha.posicion, 1)) ||
	    (c->ficha.cd->cd_name && !dentro(base, total, c->ficha.cd->cd_name, 1))) {
		bsd_printf("capa: %s: su ficha apunta fuera del modulo\n", c->ruta);
		c->ficha.cd = 0;
		c->ficha.ca = 0;
		c->ficha.posicion = 0;
		return 0;
	}
	bsd_printf("capa: %s: %u K en %x\n", c->ruta, (unsigned)((total + 1023) / 1024), (unsigned)(u32)base);
	return 1;
}

/* ---- el microcódigo del fabricante ---- */
int bsd_loadfirmware(const char *nombre, u_char **d, size_t *n)
{
	char ruta[96], corto[64];
	u_char *p;
	u32 m, largo;
	int r;

	/* (solo de la carpeta del sistema: la protege el núcleo; el nombre, sin
	 * rutas) */
	for (r = 0; nombre[r]; r++)
		if (nombre[r] == '\\' || nombre[r] == '/' || nombre[r] == ':' || r >= 40)
			return EINVAL;
	if (!r || nombre[0] == '.')
		return EINVAL;
	formatear(corto, sizeof corto, "FIRMWARE\\%s", nombre);
	h_ruta(ruta, sizeof ruta, corto);
	m = sc(SC_ABRIR, (u32)ruta, 0, 0);
	if (ES_ERROR(m)) {
		bsd_printf("capa: falta el microcodigo %s (se pone en la carpeta FIRMWARE del sistema; Hispa no lo trae)\n", nombre);
		return ENOENT;
	}
	largo = sc(SC_LARGO, m, 0, 0);
	sc(SC_CERRAR, m, 0, 0);
	if (ES_ERROR(largo) || !largo || largo > 0x20000 - 64)
		return EFBIG;		/* (lo que cabe en un malloc de la capa: 128 K) */
	p = bsd_malloc(largo, M_DEVBUF, M_NOWAIT);
	if (!p)
		return ENOMEM;
	r = h_lee_archivo(ruta, p, largo);
	if (r != (int)largo) {
		bsd_free(p, M_DEVBUF, largo);
		return EIO;
	}
	*d = p;
	*n = largo;
	return 0;
}
