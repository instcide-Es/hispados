/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/operar.c - Hispa-64, h64-discos: lo que hace
 * DISCOS (operar.h). Las tablas se leen con lee_tabla de INSTALAR (disco.c)
 * y se escriben con su escribe_gpt (la GPT con sus dos copias y su CRC-32;
 * las entradas de antes, tal cual) o con escribe_mbr_entera (aquí: las
 * cuatro primarias, las de antes con sus octetos). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/random.h>
#include "operar.h"

#define MB 2048ull		/* 1 MB, en sectores de 512 */

static uint32_t l32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

int op_es_disco(const op_lista *l, int i)
{
	return i >= 0 && i < l->n && l->f[i].clase != DK_CLASE_PARTE;
}

int op_lee(op_lista *l)
{
	const h_es *antes = disco_es;
	int i;

	memset(l, 0, sizeof *l);
	l->n = dk_info(l->f, DK_MAX);
	if (l->n < 0) {
		l->n = 0;
		return -1;
	}
	/* (MBR) la extendida, que no sale en las fichas (salen sus lógicas) */
	if (dk_admin()) {
		disco_es = &dk_es;
		for (i = 0; i < l->n; i++) {
			uint8_t s[512];
			int k;

			if (!op_es_disco(l, i) || l->f[i].tabla != 1 || l->f[i].sector != 512 || lee_sectores(l->f[i].nombre, 0, 1, s))
				continue;
			for (k = 0; k < 4; k++) {
				const uint8_t *e = s + 446 + k * 16;

				if (e[4] == 0x05 || e[4] == 0x0F || e[4] == 0x85) {
					l->ext_ini[i] = l32(e + 8);
					l->ext_n[i] = l32(e + 12);
				}
			}
		}
		disco_es = antes;
	}
	return 0;
}

const char *op_clase(const dk_ficha *f)
{
	switch (f->clase) {
	case DK_CLASE_NVME:
		return "Disco NVMe";
	case DK_CLASE_SATA:
		return "Disco SATA";
	case DK_CLASE_USB:
		return "Memoria USB";
	case DK_CLASE_VIRTIO:
		return "Disco virtual (virtio)";
	default:
		return "Partición";
	}
}

const char *op_tabla(int tabla)
{
	switch (tabla) {
	case 1:
		return "tabla MBR";
	case 2:
		return "tabla GPT";
	case 3:
		return "sin tabla (un volumen entero)";
	default:
		return "sin tabla de particiones";
	}
}

void op_tam(uint64_t sectores, uint32_t sector, char *d, int cabe)
{
	uint64_t o = sectores * (sector ? sector : 512);
	const char *u[] = { "octetos", "KB", "MB", "GB", "TB" };
	int k = 0;
	uint64_t ent = o, dec = 0;

	while (ent >= 1024 && k < 4) {
		dec = (ent % 1024) * 10 / 1024;
		ent /= 1024;
		k++;
	}
	if (k == 0)
		snprintf(d, cabe, "%llu octetos", (unsigned long long)o);
	else if (ent >= 100 || dec == 0)
		snprintf(d, cabe, "%llu %s", (unsigned long long)ent, u[k]);
	else
		snprintf(d, cabe, "%llu,%llu %s", (unsigned long long)ent, (unsigned long long)dec, u[k]);
}

int op_fs_para(uint64_t sectores)
{
	return sectores > 67108864ull || sectores > 0xFFFFFFFFull ? FMT_EXFAT : sectores >= fmt_minimo(FMT_FAT32) ? FMT_FAT32 : FMT_EXFAT;
}

static int por_base(const void *a, const void *b)
{
	const op_trozo *x = a, *y = b;

	return x->ini < y->ini ? -1 : x->ini > y->ini;
}

int op_mapa(const op_lista *l, int disco, op_trozo *t, int max)
{
	const dk_ficha *d;
	op_trozo p[OP_TROZOS];
	int np = 0, n = 0, i;
	uint64_t a, fin;

	if (!op_es_disco(l, disco) || max < 1)
		return 0;
	d = &l->f[disco];
	if (d->tabla == 0 || d->tabla == 3) {
		t[0].ini = 0;
		t[0].n = d->sectores;
		t[0].parte = d->tabla == 3 ? disco : -1;
		t[0].extendida = 0;
		return 1;
	}
	for (i = 0; i < l->n && np < OP_TROZOS; i++)
		if (l->f[i].clase == DK_CLASE_PARTE && (int)l->f[i].padre == disco) {
			p[np].ini = l->f[i].base;
			p[np].n = l->f[i].sectores;
			p[np].parte = i;
			p[np].extendida = 0;
			np++;
		}
	qsort(p, np, sizeof p[0], por_base);
	fin = d->sectores;
	if (d->tabla == 2)
		fin = d->sectores > 34 ? d->sectores - 34 : 0;
	if (d->tabla == 1 && fin > 0xFFFFFFFFull)
		fin = 0xFFFFFFFFull;
	a = MB;
	for (i = 0; i <= np && n < max; i++) {
		uint64_t b = i < np ? p[i].ini : fin, ia = (a + MB - 1) / MB * MB, fb = b / MB * MB;

		if (fb > ia && fb - ia >= MB && n < max) {
			t[n].ini = ia;
			t[n].n = fb - ia;
			t[n].parte = -1;
			t[n].extendida = l->ext_n[disco] && ia >= l->ext_ini[disco] && ia < l->ext_ini[disco] + l->ext_n[disco];
			n++;
		}
		if (i < np && n < max) {
			t[n++] = p[i];
			if (p[i].ini + p[i].n > a)
				a = p[i].ini + p[i].n;
		}
	}
	return n;
}

const char *op_por_que_no(const op_lista *l, int disco)
{
	const dk_ficha *d;

	if (!op_es_disco(l, disco))
		return "No es un disco.";
	d = &l->f[disco];
	if (d->marcas & (DM_ARRANQUE | DM_CASA | DM_SISTEMA))
		return "Es el disco del sistema: se puede mirar, pero no cambiar.";
	if (!dk_admin())
		return "Para cambiar algo hace falta el modo administrador.";
	if (d->marcas & DM_OCUPADO)
		return "Tiene archivos abiertos: ciérrelos antes de cambiarlo.";
	if (d->marcas & DM_ABIERTO)
		return "Lo está usando INSTALAR.";
	if (d->sector != 512)
		return "Sus sectores no son de 512 octetos: DISCOS aún no cambia estos discos.";
	return NULL;
}

/* ---- tomar y soltar ---- */
static int empieza(const op_lista *l, int disco, h_tabla *t, char *msj, int cabe)
{
	const char *no = op_por_que_no(l, disco);
	const dk_ficha *d = &l->f[disco];

	if (no) {
		snprintf(msj, cabe, "%s", no);
		return -1;
	}
	if (dk_toma(d->nombre)) {
		if (errno == EPERM)
			snprintf(msj, cabe, "El sistema no deja cambiar %s (es el del sistema, o hace falta el modo administrador).", d->nombre);
		else if (errno == EBUSY)
			snprintf(msj, cabe, "%s está ocupado (archivos abiertos, o lo está usando otro programa).", d->nombre);
		else
			snprintf(msj, cabe, "No se puede tomar %s (%s).", d->nombre, strerror(errno));
		return -1;
	}
	disco_es = &dk_es;
	if (t && lee_tabla(d->nombre, d->sectores, 512, t)) {
		memset(t, 0, sizeof *t);
		snprintf(t->disco, sizeof t->disco, "%s", d->nombre);
		t->sectores = d->sectores;
		t->sector = 512;
		t->tabla = -1;	/* (no se ha podido leer) */
	}
	return 0;
}

static int acaba(int r, char *msj, int cabe)
{
	if (dk_suelta() && r == 0) {
		snprintf(msj, cabe, "Hecho, pero el sistema no ha podido leer otra vez la tabla (%s).", strerror(errno));
		return -1;
	}
	return r;
}

/* la MBR con las cuatro primarias de t; las que ya estaban (el mismo
 * principio y tamaño), con sus octetos de antes (solo la activa y la clase,
 * de t). Con «nueva», una MBR de cero (con su firma de disco) */
static int escribe_mbr_entera(h_tabla *t, int nueva)
{
	uint8_t m[512], antes[512];
	int k, i;

	if (nueva) {
		uint32_t firma = 0;

		memset(m, 0, sizeof m);
		if (getrandom(&firma, sizeof firma, 0) != (ssize_t)sizeof firma)
			firma = 0x48363421;
		p32(m + 440, firma);
	} else if (lee_sectores(t->disco, 0, 1, m)) {
		return -1;
	}
	memcpy(antes, m, sizeof m);
	for (k = 1; k <= 4; k++) {
		uint8_t *e = m + 446 + (k - 1) * 16;
		const uint8_t *a = antes + 446 + (k - 1) * 16;
		h_parte *p = NULL;

		for (i = 0; i < t->n; i++)
			if (t->p[i].num == k)
				p = &t->p[i];
		if (!p) {
			memset(e, 0, 16);
			continue;
		}
		if (p->ini > 0xFFFFFFFFull || p->n > 0xFFFFFFFFull)
			return -1;
		if (nueva || l32(a + 8) != (uint32_t)p->ini || l32(a + 12) != (uint32_t)p->n) {
			memset(e, 0, 16);
			e[1] = 0xFE;
			e[2] = 0xFF;
			e[3] = 0xFF;
			e[5] = 0xFE;
			e[6] = 0xFF;
			e[7] = 0xFF;
			p32(e + 8, (uint32_t)p->ini);
			p32(e + 12, (uint32_t)p->n);
		}
		e[0] = p->activa ? 0x80 : 0x00;
		e[4] = (uint8_t)p->tipo_mbr;
	}
	m[510] = 0x55;
	m[511] = 0xAA;
	return escribe_sectores(0, 1, m);
}

static int escribe_tabla(h_tabla *t)
{
	return t->tabla == 2 ? escribe_gpt(t, NULL) : escribe_mbr_entera(t, 0);
}

static void nombre_gpt(const char *etiqueta, char *d)
{
	int i, q = 0;

	if (!etiqueta || !etiqueta[0])
		etiqueta = "Datos";
	for (i = 0; etiqueta[i] && q < 35; i++) {
		unsigned char c = (unsigned char)etiqueta[i];

		if (c >= 0x80) {
			if ((c & 0xC0) == 0xC0)
				d[q++] = '_';
			continue;
		}
		d[q++] = (char)c;
	}
	d[q] = 0;
}

static int mbr_tipo(int fs)
{
	return fs == FMT_FAT32 ? 0x0C : 0x07;
}

/* ¿está [ini, ini + n) en un trozo sin usar (y no en una extendida)? */
static int libre(const op_lista *l, int disco, uint64_t ini, uint64_t n)
{
	op_trozo t[OP_TROZOS];
	int k, m = op_mapa(l, disco, t, OP_TROZOS);

	for (k = 0; k < m; k++)
		if (t[k].parte == -1 && !t[k].extendida && ini >= t[k].ini && ini + n <= t[k].ini + t[k].n)
			return 1;
	return 0;
}

int op_crear(const op_lista *l, int disco, uint64_t ini, uint64_t n, int fs, const char *etiqueta, char *msj, int cabe)
{
	h_tabla *t = calloc(1, sizeof *t);
	h_parte *p;
	char et[48];
	int r = -1, k, i, num = 0;

	msj[0] = 0;
	if (!t) {
		snprintf(msj, cabe, "Sin memoria.");
		return -1;
	}
	if (!op_es_disco(l, disco)) {
		snprintf(msj, cabe, "No es un disco.");
		goto fuera;
	}
	ini = (ini + MB - 1) / MB * MB;
	n = n / MB * MB;
	if (n < MB) {
		snprintf(msj, cabe, "Una partición tiene que tener 1 MB o más.");
		goto fuera;
	}
	if (l->f[disco].tabla != 1 && l->f[disco].tabla != 2) {
		snprintf(msj, cabe, "El disco no tiene tabla de particiones: ponga antes una («Tabla nueva»).");
		goto fuera;
	}
	if (!libre(l, disco, ini, n)) {
		snprintf(msj, cabe, "Ese trozo no está libre.");
		goto fuera;
	}
	if (fs != FMT_NADA && !fmt_cabe(fs, n)) {
		snprintf(msj, cabe, "%s no cabe en %llu MB: %s pide al menos %llu MB.", fmt_nombre(fs), (unsigned long long)(n / MB),
			fmt_nombre(fs), (unsigned long long)((fmt_minimo(fs) + MB - 1) / MB));
		goto fuera;
	}
	if (empieza(l, disco, t, msj, cabe))
		goto fuera;
	if (t->tabla != 1 && t->tabla != 2) {
		snprintf(msj, cabe, "No se ha podido leer la tabla de %s.", l->f[disco].nombre);
		goto suelta;
	}
	/* el número: el primero libre */
	for (k = 1; k <= (t->tabla == 2 ? 128 : 4) && !num; k++) {
		for (i = 0; i < t->n && t->p[i].num != k; i++)
			;
		if (i == t->n)
			num = k;
	}
	if (!num) {
		snprintf(msj, cabe, t->tabla == 1 ? "La tabla MBR ya tiene sus 4 particiones: no caben más (con una tabla GPT caben 128)." : "La tabla GPT está llena.");
		goto suelta;
	}
	if (t->tabla == 1 && ini + n > 0xFFFFFFFFull) {
		snprintf(msj, cabe, "Con una tabla MBR no se puede pasar de 2 TB.");
		goto suelta;
	}
	if (t->n >= MAX_PARTES) {
		snprintf(msj, cabe, "La tabla está llena.");
		goto suelta;
	}
	p = &t->p[t->n++];
	memset(p, 0, sizeof *p);
	p->num = num;
	p->ini = ini;
	p->n = n;
	fmt_etiqueta(fs == FMT_NADA ? FMT_EXFAT : fs, etiqueta ? etiqueta : "", et, sizeof et);
	if (t->tabla == 2) {
		memcpy(p->tipo, TIPO_DATOS, 16);
		guid_azar(p->unica);
		nombre_gpt(et, p->nombre);
	} else {
		p->tipo_mbr = mbr_tipo(fs);
	}
	if (escribe_tabla(t)) {
		snprintf(msj, cabe, "No se ha podido escribir la tabla (%s).", strerror(errno));
		goto suelta;
	}
	if (fs == FMT_NADA) {
		/* (que no quede nada de antes que parezca un volumen) */
		if (ceros_sectores(ini, n < MB ? n : MB)) {
			snprintf(msj, cabe, "No se ha podido limpiar el principio (%s).", strerror(errno));
			goto suelta;
		}
		r = 0;
	} else {
		r = fmt_formatea(fs, ini, n, et, msj, cabe);
	}
suelta:
	r = acaba(r, msj, cabe);
fuera:
	free(t);
	return r;
}

/* la entrada de la tabla de la ficha «parte» (o NULL) */
static h_parte *de_la_tabla(h_tabla *t, const dk_ficha *f)
{
	int i;

	for (i = 0; i < t->n; i++)
		if (t->p[i].ini == f->base && t->p[i].n == f->sectores)
			return &t->p[i];
	return NULL;
}

int op_borrar(const op_lista *l, int parte, char *msj, int cabe)
{
	h_tabla *t = calloc(1, sizeof *t);
	h_parte *p;
	int r = -1, disco;

	msj[0] = 0;
	if (!t) {
		snprintf(msj, cabe, "Sin memoria.");
		return -1;
	}
	if (parte < 0 || parte >= l->n || l->f[parte].clase != DK_CLASE_PARTE) {
		snprintf(msj, cabe, "No es una partición.");
		goto fuera;
	}
	disco = (int)l->f[parte].padre;
	if (empieza(l, disco, t, msj, cabe))
		goto fuera;
	p = de_la_tabla(t, &l->f[parte]);
	if (!p || (t->tabla != 1 && t->tabla != 2)) {
		snprintf(msj, cabe, "%s es una partición lógica (dentro de una extendida): DISCOS no la borra.", l->f[parte].nombre);
		goto suelta;
	}
	*p = t->p[--t->n];
	if (escribe_tabla(t)) {
		snprintf(msj, cabe, "No se ha podido escribir la tabla (%s).", strerror(errno));
		goto suelta;
	}
	r = 0;
suelta:
	r = acaba(r, msj, cabe);
fuera:
	free(t);
	return r;
}

int op_formatear(const op_lista *l, int parte, int fs, const char *etiqueta, char *msj, int cabe)
{
	h_tabla *t = calloc(1, sizeof *t);
	const dk_ficha *f;
	h_parte *p = NULL;
	char et[48];
	uint64_t ini, n;
	int r = -1, disco, cambia = 0;

	msj[0] = 0;
	if (!t) {
		snprintf(msj, cabe, "Sin memoria.");
		return -1;
	}
	if (parte < 0 || parte >= l->n || fs == FMT_NADA) {
		snprintf(msj, cabe, "No se sabe qué formatear.");
		goto fuera;
	}
	f = &l->f[parte];
	if (f->clase == DK_CLASE_PARTE) {
		disco = (int)f->padre;
		ini = f->base;
		n = f->sectores;
	} else if (f->tabla == 3) {
		disco = parte;
		ini = 0;
		n = f->sectores;
	} else {
		snprintf(msj, cabe, "Elija una partición (o ponga antes una tabla).");
		goto fuera;
	}
	if (!fmt_cabe(fs, n)) {
		snprintf(msj, cabe, "%s no cabe aquí: pide al menos %llu MB%s.", fmt_nombre(fs), (unsigned long long)((fmt_minimo(fs) + MB - 1) / MB),
			fs == FMT_FAT32 && n > 0xFFFFFFFFull ? " y no más de 2 TB" : "");
		goto fuera;
	}
	if (empieza(l, disco, f->clase == DK_CLASE_PARTE ? t : NULL, msj, cabe))
		goto fuera;
	if (dk_permite(ini, n)) {
		snprintf(msj, cabe, "El sistema no deja escribir en %s (%s).", f->nombre, strerror(errno));
		goto suelta;
	}
	fmt_etiqueta(fs, etiqueta ? etiqueta : "", et, sizeof et);
	if (fmt_formatea(fs, ini, n, et, msj, cabe))
		goto suelta;
	/* la clase de la partición, la que va con el formato */
	if (f->clase == DK_CLASE_PARTE)
		p = de_la_tabla(t, f);
	if (p && t->tabla == 1 && p->tipo_mbr != 0xEF && p->tipo_mbr != mbr_tipo(fs)) {
		p->tipo_mbr = mbr_tipo(fs);
		cambia = 1;
	} else if (p && t->tabla == 2 && memcmp(p->tipo, TIPO_DATOS, 16) && memcmp(p->tipo, TIPO_EFI, 16)) {
		memcpy(p->tipo, TIPO_DATOS, 16);
		memcpy(p->crudo, TIPO_DATOS, 16);
		cambia = 1;
	}
	if (cambia && escribe_tabla(t)) {
		snprintf(msj, cabe, "Formateada, pero no se ha podido cambiar su clase en la tabla (%s).", strerror(errno));
		goto suelta;
	}
	r = 0;
suelta:
	r = acaba(r, msj, cabe);
fuera:
	free(t);
	return r;
}

int op_activa(const op_lista *l, int parte, char *msj, int cabe)
{
	h_tabla *t = calloc(1, sizeof *t);
	h_parte *p;
	int r = -1, i;

	msj[0] = 0;
	if (!t) {
		snprintf(msj, cabe, "Sin memoria.");
		return -1;
	}
	if (parte < 0 || parte >= l->n || l->f[parte].clase != DK_CLASE_PARTE) {
		snprintf(msj, cabe, "No es una partición.");
		goto fuera;
	}
	if (l->f[parte].tabla != 1) {
		snprintf(msj, cabe, "Solo en una tabla MBR hay partición activa (la de arrancar con la BIOS).");
		goto fuera;
	}
	if (empieza(l, (int)l->f[parte].padre, t, msj, cabe))
		goto fuera;
	p = de_la_tabla(t, &l->f[parte]);
	if (!p || t->tabla != 1) {
		snprintf(msj, cabe, "%s es una partición lógica: no puede ser la activa.", l->f[parte].nombre);
		goto suelta;
	}
	for (i = 0; i < t->n; i++)
		t->p[i].activa = &t->p[i] == p;
	if (escribe_mbr_entera(t, 0)) {
		snprintf(msj, cabe, "No se ha podido escribir la tabla (%s).", strerror(errno));
		goto suelta;
	}
	r = 0;
suelta:
	r = acaba(r, msj, cabe);
fuera:
	free(t);
	return r;
}

int op_tabla_nueva(const op_lista *l, int disco, int gpt, int fs, const char *etiqueta, char *msj, int cabe)
{
	h_tabla *t = calloc(1, sizeof *t);
	const dk_ficha *d;
	char et[48];
	uint64_t fin, ini = MB, n = 0;
	int r = -1, i;

	msj[0] = 0;
	if (!t) {
		snprintf(msj, cabe, "Sin memoria.");
		return -1;
	}
	if (!op_es_disco(l, disco)) {
		snprintf(msj, cabe, "No es un disco.");
		goto fuera;
	}
	d = &l->f[disco];
	if (d->sectores < 4 * MB) {
		snprintf(msj, cabe, "El disco es demasiado pequeño (hacen falta 4 MB).");
		goto fuera;
	}
	if (!gpt && d->sectores > 0xFFFFFFFFull)
		snprintf(msj, cabe, "Aviso: con MBR solo se usan los 2 TB primeros.");
	fin = gpt ? d->sectores - 34 : (d->sectores > 0xFFFFFFFFull ? 0xFFFFFFFFull : d->sectores);
	if (fs != FMT_NADA) {
		n = (fin - ini) / MB * MB;
		if (fs == FMT_FAT32 && n > 0xFFFFFFFFull)
			fs = FMT_EXFAT;
		if (!fmt_cabe(fs, n)) {
			snprintf(msj, cabe, "%s no cabe en este disco.", fmt_nombre(fs));
			goto fuera;
		}
	}
	if (empieza(l, disco, NULL, msj, cabe))
		goto fuera;
	/* todo lo de antes se va: cada partición (y el volumen sin tabla) */
	for (i = 0; i < l->n; i++)
		if (l->f[i].clase == DK_CLASE_PARTE && (int)l->f[i].padre == disco && dk_permite(l->f[i].base, l->f[i].sectores)) {
			snprintf(msj, cabe, "El sistema no deja borrar %s (%s).", l->f[i].nombre, strerror(errno));
			goto suelta;
		}
	if (d->tabla == 3 && dk_permite(0, d->sectores)) {
		snprintf(msj, cabe, "El sistema no deja borrar el volumen de %s (%s).", d->nombre, strerror(errno));
		goto suelta;
	}
	/* (MBR) la extendida de antes, entera */
	if (l->ext_n[disco])
		dk_permite(l->ext_ini[disco], l->ext_n[disco]);
	/* lo de delante y lo del final (la copia de la GPT), a cero */
	if (ceros_sectores(0, MB) || ceros_sectores(d->sectores - MB, MB)) {
		snprintf(msj, cabe, "No se ha podido borrar la tabla de antes (%s).", strerror(errno));
		goto suelta;
	}
	snprintf(t->disco, sizeof t->disco, "%s", d->nombre);
	t->sectores = d->sectores;
	t->sector = 512;
	t->tabla = gpt ? 2 : 1;
	fmt_etiqueta(fs == FMT_NADA ? FMT_EXFAT : fs, etiqueta ? etiqueta : "", et, sizeof et);
	if (fs != FMT_NADA) {
		h_parte *p = &t->p[t->n++];

		p->num = 1;
		p->ini = ini;
		p->n = n;
		if (gpt) {
			memcpy(p->tipo, TIPO_DATOS, 16);
			guid_azar(p->unica);
			nombre_gpt(et, p->nombre);
		} else {
			p->tipo_mbr = mbr_tipo(fs);
		}
	}
	if (gpt) {
		static const uint8_t sin_codigo[440];

		guid_azar(t->guid);
		if (escribe_gpt(t, sin_codigo)) {
			snprintf(msj, cabe, "No se ha podido escribir la tabla GPT (%s).", strerror(errno));
			goto suelta;
		}
	} else if (escribe_mbr_entera(t, 1)) {
		snprintf(msj, cabe, "No se ha podido escribir la tabla MBR (%s).", strerror(errno));
		goto suelta;
	}
	if (fs != FMT_NADA && fmt_formatea(fs, ini, n, et, msj, cabe))
		goto suelta;
	r = 0;
suelta:
	r = acaba(r, msj, cabe);
fuera:
	free(t);
	return r;
}
