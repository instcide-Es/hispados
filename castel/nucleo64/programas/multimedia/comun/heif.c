/* heif.c - Hispa-64, multimedia: leer las fotos HEIC/HEIF (heif.h). El
 * contenedor lo leemos aquí (cada caja comprobada contra lo que mide: un
 * archivo roto o malo no hace leer fuera) y el HEVC lo descodifica el
 * ayudante DE265 (de265ayuda.c, con libde265 —LGPL-3.0 o posterior— como
 * biblioteca compartida: aquí no va), un ayudante por hilo y
 * los trozos repartidos entre varios hilos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include "heif.h"
#include <errno.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>

#define MAX_ITEMS 4096
#define MAX_PROPS 4096
#define MAX_REFS 4096
#define MAX_ASOC 32
#define MAX_TROZOS 1024
#define MAX_HILOS 4

typedef struct {
	const uint8_t *d;
	uint64_t n, p;
	int mal;
} lector;

static uint32_t r8(lector *l)
{
	if (l->p + 1 > l->n) {
		l->mal = 1;
		return 0;
	}
	return l->d[l->p++];
}

static uint32_t r16(lector *l)
{
	uint32_t a = r8(l);
	return a << 8 | r8(l);
}

static uint32_t r32(lector *l)
{
	uint32_t a = r16(l);
	return a << 16 | r16(l);
}

static uint64_t rn(lector *l, int bytes)
{
	uint64_t v = 0;
	int i;

	for (i = 0; i < bytes; i++)
		v = v << 8 | r8(l);
	return v;
}

/* una caja: su tipo y lo de dentro [ini, fin) */
typedef struct {
	char tipo[5];
	uint64_t ini, fin;
} caja;

static int lee_caja(lector *l, uint64_t fin, caja *c)
{
	uint64_t ini = l->p, sz;

	if (ini + 8 > fin)
		return 0;
	sz = r32(l);
	c->tipo[0] = (char)r8(l);
	c->tipo[1] = (char)r8(l);
	c->tipo[2] = (char)r8(l);
	c->tipo[3] = (char)r8(l);
	c->tipo[4] = 0;
	if (sz == 1) {
		sz = rn(l, 8);
		if (sz < 16)
			return 0;
	} else if (sz == 0)
		sz = fin - ini;
	else if (sz < 8)
		return 0;
	if (sz > fin - ini || l->mal)
		return 0;
	c->ini = l->p;
	c->fin = ini + sz;
	return 1;
}

typedef struct {
	char tipo[5];
	uint64_t ini, fin;	/* lo de dentro, en el archivo */
} propiedad;

typedef struct {
	uint32_t id;
	char tipo[5];
	int metodo;		/* 0 el archivo, 1 idat */
	uint64_t base;
	uint32_t n_ext, ext0;	/* sus trozos en ext[] */
	int n_asoc;
	uint16_t asoc[MAX_ASOC];	/* los índices de las propiedades (desde 1) */
	int tiene_loc;
} item;

typedef struct {
	char tipo[5];
	uint32_t de;
	uint32_t n, a0;		/* los «a» en refa[] */
} referencia;

typedef struct {
	const uint8_t *d;
	uint32_t n;
	item *it;
	int n_it;
	propiedad *pr;
	int n_pr;
	referencia *rf;
	int n_rf;
	uint32_t *refa;
	int n_refa, cabe_refa;
	struct { uint64_t off, len; } *ext;
	uint32_t n_ext, cabe_ext;
	uint64_t idat_ini, idat_fin;
	uint32_t primaria;
	char *err;
	int cabe;
} heif;

static int falla(heif *h, const char *t)
{
	if (h->err && h->cabe > 0)
		snprintf(h->err, (size_t)h->cabe, "%s", t);
	return -1;
}

static item *busca_item(heif *h, uint32_t id)
{
	int i;

	for (i = 0; i < h->n_it; i++)
		if (h->it[i].id == id)
			return &h->it[i];
	return NULL;
}

static item *nuevo_item(heif *h, uint32_t id)
{
	item *t = busca_item(h, id);

	if (t)
		return t;
	if (h->n_it >= MAX_ITEMS)
		return NULL;
	t = &h->it[h->n_it++];
	memset(t, 0, sizeof *t);
	t->id = id;
	return t;
}

/* la propiedad «tipo» del item (la primera; NULL si no tiene) */
static propiedad *prop_de(heif *h, const item *t, const char *tipo)
{
	int i;

	for (i = 0; i < t->n_asoc; i++)
		if (t->asoc[i] >= 1 && t->asoc[i] <= h->n_pr && !memcmp(h->pr[t->asoc[i] - 1].tipo, tipo, 4))
			return &h->pr[t->asoc[i] - 1];
	return NULL;
}

/* ---- las cajas de meta ---- */
static void lee_iinf(heif *h, lector *l, caja *c)
{
	uint32_t v = r8(l), n, i;
	caja e;

	r8(l); r8(l); r8(l);
	n = v == 0 ? r16(l) : r32(l);
	for (i = 0; i < n && !l->mal; i++) {
		uint32_t ve, id;
		item *t;

		if (!lee_caja(l, c->fin, &e))
			break;
		if (!strcmp(e.tipo, "infe")) {
			ve = r8(l);
			r8(l); r8(l); r8(l);
			if (ve >= 2) {
				id = ve == 2 ? r16(l) : r32(l);
				r16(l);		/* protección */
				if ((t = nuevo_item(h, id))) {
					t->tipo[0] = (char)r8(l);
					t->tipo[1] = (char)r8(l);
					t->tipo[2] = (char)r8(l);
					t->tipo[3] = (char)r8(l);
					t->tipo[4] = 0;
				}
			}
		}
		l->p = e.fin;
	}
}

static void lee_iloc(heif *h, lector *l)
{
	uint32_t v = r8(l), n, i, j, a, b;
	int os, ls, bs, is = 0;

	r8(l); r8(l); r8(l);
	a = r8(l);
	b = r8(l);
	os = (int)(a >> 4);
	ls = (int)(a & 15);
	bs = (int)(b >> 4);
	if (v == 1 || v == 2)
		is = (int)(b & 15);
	if ((os != 0 && os != 4 && os != 8) || (ls != 0 && ls != 4 && ls != 8) || (bs != 0 && bs != 4 && bs != 8) || (is != 0 && is != 4 && is != 8)) {
		l->mal = 1;
		return;
	}
	n = v < 2 ? r16(l) : r32(l);
	for (i = 0; i < n && !l->mal; i++) {
		uint32_t id = v < 2 ? r16(l) : r32(l), ne;
		int metodo = 0;
		uint64_t base;
		item *t;

		if (v == 1 || v == 2)
			metodo = (int)(r16(l) & 15);
		r16(l);			/* data_reference_index */
		base = rn(l, bs);
		ne = r16(l);
		t = nuevo_item(h, id);
		if (t) {
			t->metodo = metodo;
			t->base = base;
			t->ext0 = h->n_ext;
			t->n_ext = 0;
			t->tiene_loc = 1;
		}
		for (j = 0; j < ne && !l->mal; j++) {
			uint64_t off, len;

			if (is)
				rn(l, is);
			off = rn(l, os);
			len = rn(l, ls);
			if (!t)
				continue;
			if (h->n_ext >= h->cabe_ext) {
				uint32_t nc = h->cabe_ext ? h->cabe_ext * 2 : 256;
				void *q;

				if (nc > 1u << 20 || !(q = realloc(h->ext, nc * sizeof *h->ext))) {
					l->mal = 1;
					return;
				}
				h->ext = q;
				h->cabe_ext = nc;
			}
			h->ext[h->n_ext].off = off;
			h->ext[h->n_ext].len = len;
			h->n_ext++;
			t->n_ext++;
		}
	}
}

static void lee_iref(heif *h, lector *l, caja *c)
{
	uint32_t v = r8(l);
	caja e;

	r8(l); r8(l); r8(l);
	while (!l->mal && lee_caja(l, c->fin, &e)) {
		uint32_t de = v == 0 ? r16(l) : r32(l), n = r16(l), i;
		referencia *r;

		if (h->n_rf < MAX_REFS) {
			r = &h->rf[h->n_rf++];
			memcpy(r->tipo, e.tipo, 5);
			r->de = de;
			r->a0 = (uint32_t)h->n_refa;
			r->n = 0;
			for (i = 0; i < n && !l->mal && l->p < e.fin; i++) {
				uint32_t a = v == 0 ? r16(l) : r32(l);

				if (h->n_refa >= h->cabe_refa) {
					int nc = h->cabe_refa ? h->cabe_refa * 2 : 256;
					void *q;

					if (nc > 1 << 20 || !(q = realloc(h->refa, (size_t)nc * sizeof *h->refa))) {
						l->mal = 1;
						return;
					}
					h->refa = q;
					h->cabe_refa = nc;
				}
				h->refa[h->n_refa++] = a;
				r->n++;
			}
		}
		l->p = e.fin;
	}
}

static void lee_iprp(heif *h, lector *l, caja *c)
{
	caja e, p;

	while (!l->mal && lee_caja(l, c->fin, &e)) {
		if (!strcmp(e.tipo, "ipco")) {
			while (!l->mal && lee_caja(l, e.fin, &p)) {
				if (h->n_pr < MAX_PROPS) {
					memcpy(h->pr[h->n_pr].tipo, p.tipo, 5);
					h->pr[h->n_pr].ini = p.ini;
					h->pr[h->n_pr].fin = p.fin;
					h->n_pr++;
				}
				l->p = p.fin;
			}
		} else if (!strcmp(e.tipo, "ipma")) {
			uint32_t v = r8(l), f, n, i;

			f = r8(l) << 16;
			f |= r8(l) << 8;
			f |= r8(l);
			n = r32(l);
			for (i = 0; i < n && !l->mal; i++) {
				uint32_t id = v < 1 ? r16(l) : r32(l), k, m = r8(l);
				item *t = nuevo_item(h, id);

				for (k = 0; k < m && !l->mal; k++) {
					uint32_t x = (f & 1) ? (r16(l) & 0x7FFF) : (r8(l) & 0x7F);

					if (t && t->n_asoc < MAX_ASOC)
						t->asoc[t->n_asoc++] = (uint16_t)x;
				}
			}
		}
		l->p = e.fin;
	}
}

static int lee_meta(heif *h, lector *l, caja *m)
{
	caja c;

	r32(l);				/* versión y marcas */
	while (!l->mal && lee_caja(l, m->fin, &c)) {
		if (!strcmp(c.tipo, "pitm")) {
			uint32_t v = r8(l);

			r8(l); r8(l); r8(l);
			h->primaria = v == 0 ? r16(l) : r32(l);
		} else if (!strcmp(c.tipo, "iinf"))
			lee_iinf(h, l, &c);
		else if (!strcmp(c.tipo, "iloc"))
			lee_iloc(h, l);
		else if (!strcmp(c.tipo, "iref"))
			lee_iref(h, l, &c);
		else if (!strcmp(c.tipo, "iprp"))
			lee_iprp(h, l, &c);
		else if (!strcmp(c.tipo, "idat")) {
			h->idat_ini = c.ini;
			h->idat_fin = c.fin;
		}
		l->p = c.fin;
	}
	return l->mal ? -1 : 0;
}

/* lo que lleva un item, de sus trozos (malloc); NULL si se sale del archivo */
static uint8_t *datos_item(heif *h, const item *t, uint32_t *n)
{
	uint64_t total = 0;
	uint32_t i;
	uint8_t *d, *p;

	if (!t->tiene_loc || t->n_ext == 0)
		return NULL;
	for (i = 0; i < t->n_ext; i++) {
		uint64_t len = h->ext[t->ext0 + i].len;

		if (len == 0 && t->n_ext == 1)		/* (hasta el final) */
			len = (t->metodo ? h->idat_fin - h->idat_ini : h->n) - (t->base + h->ext[t->ext0 + i].off);
		total += len;
		if (total > h->n)
			return NULL;
	}
	if (!(d = malloc(total ? total : 1)))
		return NULL;
	p = d;
	for (i = 0; i < t->n_ext; i++) {
		uint64_t off = t->base + h->ext[t->ext0 + i].off, len = h->ext[t->ext0 + i].len, ini, fin;

		if (t->metodo == 1) {
			ini = h->idat_ini;
			fin = h->idat_fin;
		} else if (t->metodo == 0) {
			ini = 0;
			fin = h->n;
		} else {
			free(d);
			return NULL;
		}
		if (len == 0 && t->n_ext == 1)
			len = fin - ini - off;
		if (off > fin - ini || len > fin - ini - off) {
			free(d);
			return NULL;
		}
		memcpy(p, h->d + ini + off, len);
		p += len;
	}
	*n = (uint32_t)total;
	return d;
}

/* ---- el HEVC de un item «hvc1» a puntos ---- */
typedef struct {
	int matriz;		/* 1 BT.709, 5/6 BT.601, 9 BT.2020 (lo de H.273) */
	int completo;		/* 1 rango completo */
	int hay;		/* lo dice «colr» */
} colores;

/* ---- el ayudante DE265 (de265ayuda.c): libde265 va en él, como biblioteca
 * compartida, y no en nuestros programas (que siguen siendo GPL-2.0 o
 * posterior). Se le habla por un socketpair (su descriptor 3) ---- */
typedef struct {
	pid_t pid;
	int fd;
} ayudante;

static int ruta_ayudante(char *d, size_t cabe)
{
	const char *e = getenv("MM_DE265");
	char yo[600];
	ssize_t n;

	if (e && e[0] && !access(e, X_OK)) {
		snprintf(d, cabe, "%s", e);
		return 0;
	}
	/* al lado del programa (en Hispa-64, la unidad: /DE265) */
	n = readlink("/proc/self/exe", yo, sizeof yo - 1);
	if (n > 0) {
		char *b;

		yo[n] = 0;
		if ((b = strrchr(yo, '/'))) {
			b[1] = 0;
			snprintf(d, cabe, "%sDE265", yo);
			if (!access(d, X_OK))
				return 0;
		}
	}
	snprintf(d, cabe, "/DE265");
	return access(d, X_OK) ? -1 : 0;
}

static int abre_ayudante(ayudante *a)
{
	extern char **environ;
	char r[700];
	char *argv[2];
	int sv[2];
	posix_spawn_file_actions_t fa;

	a->pid = -1;
	a->fd = -1;
	if (ruta_ayudante(r, sizeof r) || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv))
		return -1;
	argv[0] = r;
	argv[1] = NULL;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, sv[1], 3);	/* (dup2 quita el CLOEXEC del 3) */
	if (posix_spawn(&a->pid, r, &fa, NULL, argv, environ)) {
		posix_spawn_file_actions_destroy(&fa);
		close(sv[0]);
		close(sv[1]);
		a->pid = -1;
		return -1;
	}
	posix_spawn_file_actions_destroy(&fa);
	close(sv[1]);
	a->fd = sv[0];
	return 0;
}

static void cierra_ayudante(ayudante *a)
{
	if (a->fd >= 0)
		close(a->fd);	/* (lee el final y se acaba) */
	if (a->pid > 0)
		waitpid(a->pid, NULL, 0);	/* (solo él: nuestro hijo) */
	a->fd = -1;
	a->pid = -1;
}

static int manda(int fd, const void *d, size_t n)
{
	const uint8_t *p = d;

	while (n) {
		ssize_t r = send(fd, p, n, MSG_NOSIGNAL);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= (size_t)r;
	}
	return 0;
}

static int recibe(int fd, void *d, size_t n)
{
	uint8_t *p = d;

	while (n) {
		ssize_t r = recv(fd, p, n, 0);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= (size_t)r;
	}
	return 0;
}

/* añade un NAL (su largo, u32, y él) a la petición */
static int pon_nal(uint8_t **b, uint32_t *n, uint32_t *cabe, const uint8_t *d, uint32_t l)
{
	if (*n + 4 + l > *cabe) {
		uint32_t nc = *cabe ? *cabe : 65536;
		uint8_t *q;

		while (nc < *n + 4 + l)
			nc *= 2;
		if (nc > 256u * 1024 * 1024 || !(q = realloc(*b, nc)))
			return -1;
		*b = q;
		*cabe = nc;
	}
	memcpy(*b + *n, &l, 4);
	memcpy(*b + *n + 4, d, l);
	*n += 4 + l;
	return 0;
}

/* el item hvc1 (sus NAL con lo de hvcC delante) a an x al puntos 0xAARRGGBB,
 * descodificado por el ayudante; con «gris», solo Y (para la transparencia:
 * en los cuatro canales). 0 bien */
static int hevc_item(heif *h, const item *t, const colores *cl, int gris, ayudante *a, uint32_t **px, int *an, int *al)
{
	propiedad *hc = prop_de(h, t, "hvcC");
	uint32_t n = 0, i, lsz, pn = 0, pcabe = 0;
	uint8_t *d, *pet = NULL, *planos = NULL;
	int32_t res[11];
	lector l;
	int r = -1, k, narr;

	if (!hc || hc->fin - hc->ini < 23 || a->fd < 0)
		return -1;
	if (!(d = datos_item(h, t, &n)))
		return -1;
	/* hvcC: los VPS, SPS y PPS */
	l.d = h->d;
	l.n = hc->fin;
	l.p = hc->ini + 21;
	l.mal = 0;
	lsz = (r8(&l) & 3) + 1;
	narr = (int)r8(&l);
	for (k = 0; k < narr && !l.mal; k++) {
		uint32_t nn, j;

		r8(&l);
		nn = r16(&l);
		for (j = 0; j < nn && !l.mal; j++) {
			uint32_t len = r16(&l);

			if (l.p + len > l.n || pon_nal(&pet, &pn, &pcabe, h->d + l.p, len)) {
				l.mal = 1;
				break;
			}
			l.p += len;
		}
	}
	/* lo del item: NAL con su largo delante (de lsz octetos) */
	for (i = 0; i + lsz <= n && !l.mal;) {
		uint32_t len = 0, j;

		for (j = 0; j < lsz; j++)
			len = len << 8 | d[i + j];
		i += lsz;
		if (len > n - i || pon_nal(&pet, &pn, &pcabe, d + i, len))
			break;
		i += len;
	}
	free(d);
	if (manda(a->fd, "H265", 4) || manda(a->fd, &pn, 4) || manda(a->fd, pet, pn)) {
		free(pet);
		return -1;
	}
	free(pet);
	{
		char m[4];

		if (recibe(a->fd, m, 4) || memcmp(m, "R265", 4) || recibe(a->fd, res, sizeof res))
			return -1;
	}
	if (res[0] == 0) {
		int w = res[1], hh = res[2], cf = res[3], bd = res[4], bdc = res[5], can = res[8], cal = res[9];
		int b = bd > 8 ? 2 : 1, bc = bdc > 8 ? 2 : 1, x, y, sx = 1, sv = 1;
		size_t ty, tc;
		const uint8_t *py, *pb = NULL, *pr = NULL;
		int matriz = cl->hay ? cl->matriz : res[7];
		int completo = cl->hay ? cl->completo : res[6];
		double kr = 0.299, kb = 0.114, kg, maxv, ymin, yesc, cmed, cesc;

		/* (lo que diga el ayudante, comprobado: no se fía de él) */
		if (w <= 0 || hh <= 0 || w > MM_MAX_LADO || hh > MM_MAX_LADO || bd < 8 || bd > 16 || bdc < 8 || bdc > 16 || cf < 0 || cf > 3
		    || can < 0 || cal < 0 || can > w || cal > hh || (cf && (can < (w + 1) / 2 || cal < (hh + 1) / 2)))
			return -1;
		ty = (size_t)w * hh * b;
		tc = cf ? (size_t)can * cal * bc : 0;
		if (!(planos = malloc(ty + 2 * tc + 1)) || recibe(a->fd, planos, ty + 2 * tc)) {
			free(planos);
			return -1;
		}
		py = planos;
		if (cf && !gris) {
			pb = planos + ty;
			pr = planos + ty + tc;
			sx = cf == 3 ? 1 : 2;
			sv = cf == 1 ? 2 : 1;
		}
		if (matriz == 1)
			kr = 0.2126, kb = 0.0722;
		else if (matriz == 9 || matriz == 10)
			kr = 0.2627, kb = 0.0593;
		kg = 1 - kr - kb;
		maxv = (double)((1 << bd) - 1);
		if (completo) {
			ymin = 0;
			yesc = 1.0 / maxv;
		} else {
			ymin = 16 << (bd - 8);
			yesc = 1.0 / (219 << (bd - 8));
		}
		cmed = 1 << (bdc - 1);
		cesc = completo ? 1.0 / ((1 << bdc) - 1) : 1.0 / (224 << (bdc - 8));
		if ((*px = malloc((size_t)w * hh * 4))) {
			for (y = 0; y < hh; y++) {
				uint32_t *o = *px + (size_t)y * w;

				for (x = 0; x < w; x++) {
					double Y, Cb = 0, Cr = 0, R, G, B;
					int ri, gi, bi;

					if (b == 2)
						Y = ((const uint16_t *)py)[(size_t)y * w + x];
					else
						Y = py[(size_t)y * w + x];
					if (gris) {
						int v = (int)(Y * 255.0 / maxv + 0.5);

						v = v < 0 ? 0 : v > 255 ? 255 : v;
						o[x] = 0xFF000000u | (uint32_t)v << 16 | (uint32_t)v << 8 | (uint32_t)v;
						continue;
					}
					Y = (Y - ymin) * yesc;
					if (pb) {
						int cx = x / sx, cy = y / sv;

						if (cx >= can)
							cx = can - 1;
						if (cy >= cal)
							cy = cal - 1;
						if (bc == 2) {
							Cb = ((const uint16_t *)pb)[(size_t)cy * can + cx];
							Cr = ((const uint16_t *)pr)[(size_t)cy * can + cx];
						} else {
							Cb = pb[(size_t)cy * can + cx];
							Cr = pr[(size_t)cy * can + cx];
						}
						Cb = (Cb - cmed) * cesc;
						Cr = (Cr - cmed) * cesc;
					}
					R = Y + 2 * (1 - kr) * Cr;
					B = Y + 2 * (1 - kb) * Cb;
					G = (Y - kr * R - kb * B) / kg;
					ri = (int)(R * 255 + 0.5);
					gi = (int)(G * 255 + 0.5);
					bi = (int)(B * 255 + 0.5);
					ri = ri < 0 ? 0 : ri > 255 ? 255 : ri;
					gi = gi < 0 ? 0 : gi > 255 ? 255 : gi;
					bi = bi < 0 ? 0 : bi > 255 ? 255 : bi;
					o[x] = 0xFF000000u | (uint32_t)ri << 16 | (uint32_t)gi << 8 | (uint32_t)bi;
				}
			}
			*an = w;
			*al = hh;
			r = 0;
		}
		free(planos);
	}
	return r;
}

/* ---- la rejilla, en varios hilos ---- */
typedef struct {
	heif *h;
	const colores *cl;
	int gris;
	uint32_t *ids;
	int n, filas, cols;
	uint32_t *lienzo;
	int an, al;
	int tw, th;		/* lo que mide un trozo (el primero) */
	volatile int sig;
	volatile int fallos;
	pthread_mutex_t cerrojo;
} rejilla;

static void *hilo_rejilla(void *a)
{
	rejilla *g = a;
	ayudante ay;

	if (abre_ayudante(&ay)) {
		__sync_fetch_and_add(&g->fallos, 1);
		return NULL;
	}

	for (;;) {
		int k, w, hh, x0, y0, y, cw;
		uint32_t *px = NULL;
		item *t;

		pthread_mutex_lock(&g->cerrojo);
		k = g->sig++;
		pthread_mutex_unlock(&g->cerrojo);
		if (k >= g->n)
			break;
		t = busca_item(g->h, g->ids[k]);
		if (!t || strcmp(t->tipo, "hvc1") || hevc_item(g->h, t, g->cl, g->gris, &ay, &px, &w, &hh)) {
			__sync_fetch_and_add(&g->fallos, 1);
			continue;
		}
		/* todos los trozos miden lo mismo (el estándar); se colocan por el primero */
		pthread_mutex_lock(&g->cerrojo);
		if (!g->tw) {
			g->tw = w;
			g->th = hh;
		}
		pthread_mutex_unlock(&g->cerrojo);
		x0 = (k % g->cols) * w;
		y0 = (k / g->cols) * hh;
		cw = x0 >= g->an ? 0 : (x0 + w > g->an ? g->an - x0 : w);
		for (y = 0; y < hh && y0 + y < g->al; y++)
			if (cw > 0)
				memcpy(g->lienzo + (size_t)(y0 + y) * g->an + x0, px + (size_t)y * w, (size_t)cw * 4);
		free(px);
	}
	cierra_ayudante(&ay);
	return NULL;
}

static int procesadores(void)
{
	long n = sysconf(_SC_NPROCESSORS_ONLN);

	return n < 1 ? 1 : n > MAX_HILOS ? MAX_HILOS : (int)n;
}

static int lee_imagen(heif *h, const item *t, const colores *cl, int gris, uint32_t **px, int *an, int *al, int nivel);

static int grid_item(heif *h, const item *t, const colores *cl, int gris, uint32_t **px, int *an, int *al)
{
	uint8_t *d;
	uint32_t n = 0;
	int i, r = -1, nh;
	rejilla g;
	pthread_t hil[MAX_HILOS];
	lector l;
	uint32_t f;

	memset(&g, 0, sizeof g);
	if (!(d = datos_item(h, t, &n)))
		return -1;
	l.d = d;
	l.n = n;
	l.p = 0;
	l.mal = 0;
	r8(&l);
	f = r8(&l);
	g.filas = (int)r8(&l) + 1;
	g.cols = (int)r8(&l) + 1;
	g.an = (int)rn(&l, (f & 1) ? 4 : 2);
	g.al = (int)rn(&l, (f & 1) ? 4 : 2);
	free(d);
	if (l.mal || g.an <= 0 || g.al <= 0 || g.an > MM_MAX_LADO || g.al > MM_MAX_LADO || g.filas * g.cols > MAX_TROZOS)
		return -1;
	/* los trozos: los «dimg» de este item, en orden */
	for (i = 0; i < h->n_rf; i++)
		if (!strcmp(h->rf[i].tipo, "dimg") && h->rf[i].de == t->id) {
			g.ids = h->refa + h->rf[i].a0;
			g.n = (int)h->rf[i].n;
			break;
		}
	if (!g.ids || g.n != g.filas * g.cols)
		return -1;
	if (!(g.lienzo = calloc((size_t)g.an * g.al, 4)))
		return -1;
	g.h = h;
	g.cl = cl;
	g.gris = gris;
	pthread_mutex_init(&g.cerrojo, NULL);
	nh = procesadores();
	if (nh > g.n)
		nh = g.n;
	for (i = 0; i < nh; i++)
		if (pthread_create(&hil[i], NULL, hilo_rejilla, &g))
			break;
	nh = i;
	if (nh == 0)
		hilo_rejilla(&g);
	for (i = 0; i < nh; i++)
		pthread_join(hil[i], NULL);
	pthread_mutex_destroy(&g.cerrojo);
	if (g.fallos) {
		free(g.lienzo);
		return -1;
	}
	*px = g.lienzo;
	*an = g.an;
	*al = g.al;
	r = 0;
	(void)lee_imagen;
	return r;
}

static int lee_imagen(heif *h, const item *t, const colores *cl, int gris, uint32_t **px, int *an, int *al, int nivel)
{
	if (nivel > 2)
		return -1;
	if (!strcmp(t->tipo, "hvc1"))
	{
		ayudante ay;
		int r;

		if (abre_ayudante(&ay))
			return -3;
		r = hevc_item(h, t, cl, gris, &ay, px, an, al);
		cierra_ayudante(&ay);
		return r;
	}
	if (!strcmp(t->tipo, "grid"))
		return grid_item(h, t, cl, gris, px, an, al);
	return -1;
}

/* ---- la orientación ---- */
/* un paso sobre la imagen de prueba: la de antes se suelta */
static uint32_t *paso_orienta(uint32_t *p, int *an, int *al, int o)
{
	uint32_t *q;

	if (!p)
		return NULL;
	q = mm_orienta(p, *an, *al, o, an, al);
	free(p);
	return q;
}

int heif_orientacion(int angulo, int eje, int primero_voltea)
{
	/* con una imagen de 3 x 2 puntos numerados: se gira y se voltea, y se
	 * busca la orientación de EXIF que da lo mismo */
	static const uint32_t a[6] = { 0, 1, 2, 3, 4, 5 };
	uint32_t *p = malloc(sizeof a);
	int an = 3, al = 2, k, o, paso;

	if (!p)
		return 1;
	memcpy(p, a, sizeof a);
	for (paso = 0; paso < 2; paso++) {
		int voltea = (paso == 0) == !!primero_voltea;

		if (voltea && eje >= 0)
			p = paso_orienta(p, &an, &al, eje == 0 ? 4 : 2);	/* 0: arriba y abajo; 1: izquierda y derecha */
		else if (!voltea)
			for (k = 0; k < (angulo & 3); k++)
				p = paso_orienta(p, &an, &al, 8);		/* 90 grados al revés de las agujas */
	}
	if (!p)
		return 1;
	for (o = 1; o <= 8; o++) {
		int an2, al2;
		uint32_t *r = mm_orienta(a, 3, 2, o, &an2, &al2);
		int igual = r && an2 == an && al2 == al && !memcmp(r, p, sizeof a);

		free(r);
		if (igual) {
			free(p);
			return o;
		}
	}
	free(p);
	return 1;
}

int heif_clase(const uint8_t *d, uint32_t n)
{
	uint32_t sz, i;
	int heic = 0, mif = 0;

	if (n < 16 || memcmp(d + 4, "ftyp", 4))
		return 0;
	sz = (uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | d[3];
	if (sz < 16 || sz > n)
		sz = n < 64 ? n : 64;
	for (i = 8; i + 4 <= sz; i += 4) {
		if (i == 12)
			continue;	/* minor_version */
		if (!memcmp(d + i, "avif", 4) || !memcmp(d + i, "avis", 4))
			return 2;
		if (!memcmp(d + i, "heic", 4) || !memcmp(d + i, "heix", 4) || !memcmp(d + i, "heim", 4) || !memcmp(d + i, "heis", 4)
		    || !memcmp(d + i, "hevc", 4) || !memcmp(d + i, "hevx", 4))
			heic = 1;
		if (!memcmp(d + i, "mif1", 4) || !memcmp(d + i, "msf1", 4))
			mif = 1;
	}
	return heic || mif ? 1 : 0;
}

int heif_lee(const uint8_t *d, uint32_t n, mm_imagen *im, char *err, int cabe)
{
	heif h;
	lector l;
	caja c;
	item *t;
	colores cl;
	uint32_t *px = NULL, *alfa = NULL;
	int an = 0, al = 0, i, k, r = -1, angulo = 0, eje = -1, primero_voltea = 0, aan, aal;
	propiedad *p;

	memset(im, 0, sizeof *im);
	memset(&h, 0, sizeof h);
	memset(&cl, 0, sizeof cl);
	h.d = d;
	h.n = n;
	h.err = err;
	h.cabe = cabe;
	h.it = malloc(MAX_ITEMS * sizeof *h.it);
	h.pr = malloc(MAX_PROPS * sizeof *h.pr);
	h.rf = malloc(MAX_REFS * sizeof *h.rf);
	if (!h.it || !h.pr || !h.rf) {
		falla(&h, "no hay memoria");
		goto fin;
	}
	l.d = d;
	l.n = n;
	l.p = 0;
	l.mal = 0;
	while (lee_caja(&l, n, &c)) {
		if (!strcmp(c.tipo, "meta")) {
			if (lee_meta(&h, &l, &c)) {
				falla(&h, "la foto HEIC está rota (la caja «meta»)");
				goto fin;
			}
		}
		l.p = c.fin;
	}
	if (!(t = busca_item(&h, h.primaria))) {
		falla(&h, "la foto HEIC no dice cuál es su imagen");
		goto fin;
	}
	if (!strcmp(t->tipo, "av01")) {
		falla(&h, "AV1");	/* (para libavif) */
		r = -2;
		goto fin;
	}
	/* los colores (colr nclx) */
	if ((p = prop_de(&h, t, "colr")) && p->fin - p->ini >= 11 && !memcmp(d + p->ini, "nclx", 4)) {
		cl.matriz = d[p->ini + 8] << 8 | d[p->ini + 9];
		cl.completo = d[p->ini + 10] >> 7;
		cl.hay = 1;
	}
	if (!strcmp(t->tipo, "grid") && !prop_de(&h, t, "colr")) {
		/* (sin colr en la rejilla: el del primer trozo) */
		for (i = 0; i < h.n_rf; i++)
			if (!strcmp(h.rf[i].tipo, "dimg") && h.rf[i].de == t->id && h.rf[i].n) {
				item *t0 = busca_item(&h, h.refa[h.rf[i].a0]);

				if (t0 && (p = prop_de(&h, t0, "colr")) && p->fin - p->ini >= 11 && !memcmp(d + p->ini, "nclx", 4)) {
					cl.matriz = d[p->ini + 8] << 8 | d[p->ini + 9];
					cl.completo = d[p->ini + 10] >> 7;
					cl.hay = 1;
				}
				break;
			}
	}
	if (strcmp(t->tipo, "hvc1") && strcmp(t->tipo, "grid")) {
		char m[80];

		snprintf(m, sizeof m, "la foto HEIC es de una clase que no se sabe leer («%s»)", t->tipo);
		falla(&h, m);
		goto fin;
	}
	if (lee_imagen(&h, t, &cl, 0, &px, &an, &al, 0)) {
		char ra[700];

		if (ruta_ayudante(ra, sizeof ra))
			falla(&h, "falta el ayudante DE265 (el que lee el HEVC de las fotos HEIC)");
		else
			falla(&h, "no se puede descodificar el HEVC de la foto HEIC");
		goto fin;
	}
	/* clap: el recorte limpio (centrado) */
	if ((p = prop_de(&h, t, "clap")) && p->fin - p->ini >= 32) {
		lector q = { d, p->fin, p->ini, 0 };
		int32_t wn = (int32_t)r32(&q), wd = (int32_t)r32(&q), hn = (int32_t)r32(&q), hd = (int32_t)r32(&q);
		int32_t xn = (int32_t)r32(&q), xd = (int32_t)r32(&q), yn = (int32_t)r32(&q), yd = (int32_t)r32(&q);

		if (wd > 0 && hd > 0 && xd > 0 && yd > 0) {
			int cw = wn / wd, ch = hn / hd;
			double cx = (double)xn / xd + (an - 1) / 2.0 - (cw - 1) / 2.0, cy = (double)yn / yd + (al - 1) / 2.0 - (ch - 1) / 2.0;
			int x0 = (int)(cx + 0.5), y0 = (int)(cy + 0.5), y;

			if (cw > 0 && ch > 0 && x0 >= 0 && y0 >= 0 && x0 + cw <= an && y0 + ch <= al && (cw < an || ch < al)) {
				uint32_t *n2 = malloc((size_t)cw * ch * 4);

				if (n2) {
					for (y = 0; y < ch; y++)
						memcpy(n2 + (size_t)y * cw, px + (size_t)(y0 + y) * an + x0, (size_t)cw * 4);
					free(px);
					px = n2;
					an = cw;
					al = ch;
				}
			}
		}
	}
	/* la transparencia: un item auxiliar («auxl») de esta, con auxC de alfa */
	for (i = 0; i < h.n_rf; i++) {
		item *ta;
		propiedad *ax;

		if (strcmp(h.rf[i].tipo, "auxl"))
			continue;
		for (k = 0; k < (int)h.rf[i].n; k++)
			if (h.refa[h.rf[i].a0 + (uint32_t)k] == t->id)
				break;
		if (k == (int)h.rf[i].n || !(ta = busca_item(&h, h.rf[i].de)) || !(ax = prop_de(&h, ta, "auxC")))
			continue;
		if (ax->fin - ax->ini < 10 || (!memmem(d + ax->ini, ax->fin - ax->ini, "auxid:1", 7) && !memmem(d + ax->ini, ax->fin - ax->ini, "alpha", 5)))
			continue;
		if (!lee_imagen(&h, ta, &cl, 1, &alfa, &aan, &aal, 0)) {
			int x, y;

			for (y = 0; y < al; y++)
				for (x = 0; x < an; x++) {
					uint32_t a = alfa[(size_t)(y * aal / al) * aan + (size_t)(x * aan / an)] & 0xFF;

					px[(size_t)y * an + x] = (px[(size_t)y * an + x] & 0xFFFFFF) | a << 24;
					if (a != 255)
						im->alfa = 1;
				}
			free(alfa);
			alfa = NULL;
		}
		break;
	}
	/* irot e imir, en el orden en que van */
	for (i = 0; i < t->n_asoc; i++) {
		propiedad *q;

		if (t->asoc[i] < 1 || t->asoc[i] > h.n_pr)
			continue;
		q = &h.pr[t->asoc[i] - 1];
		if (!memcmp(q->tipo, "irot", 4) && q->fin > q->ini)
			angulo = d[q->ini] & 3;
		else if (!memcmp(q->tipo, "imir", 4) && q->fin > q->ini) {
			eje = d[q->ini] & 1;
			if (angulo == 0)
				primero_voltea = 1;
		}
	}
	im->orientacion = heif_orientacion(angulo, eje, primero_voltea && eje >= 0);
	/* el EXIF: un item «Exif» que describe («cdsc») a esta */
	for (i = 0; i < h.n_rf && !im->exif; i++) {
		item *te;

		if (strcmp(h.rf[i].tipo, "cdsc"))
			continue;
		for (k = 0; k < (int)h.rf[i].n; k++)
			if (h.refa[h.rf[i].a0 + (uint32_t)k] == t->id)
				break;
		if (k == (int)h.rf[i].n || !(te = busca_item(&h, h.rf[i].de)) || strcmp(te->tipo, "Exif"))
			continue;
		{
			uint32_t ne = 0, off;
			uint8_t *de = datos_item(&h, te, &ne);

			if (de && ne > 4) {
				off = (uint32_t)de[0] << 24 | (uint32_t)de[1] << 16 | (uint32_t)de[2] << 8 | de[3];
				if (off < ne - 4 && (im->exif = malloc(ne - 4 - off))) {
					memcpy(im->exif, de + 4 + off, ne - 4 - off);
					im->n_exif = ne - 4 - off;
				}
			}
			free(de);
		}
	}
	im->an = an;
	im->al = al;
	im->n = 1;
	im->cuadro = malloc(sizeof *im->cuadro);
	im->ms = calloc(1, sizeof *im->ms);
	if (!im->cuadro || !im->ms) {
		falla(&h, "no hay memoria");
		free(im->cuadro);
		free(im->ms);
		free(im->exif);
		memset(im, 0, sizeof *im);
		goto fin;
	}
	im->cuadro[0] = px;
	px = NULL;
	im->formato = MM_HEIC;
	im->bits = 8;
	if ((p = prop_de(&h, t, "pixi")) && p->fin - p->ini >= 6)
		im->bits = d[p->ini + 5];
	r = 0;
fin:
	free(px);
	free(alfa);
	free(h.it);
	free(h.pr);
	free(h.rf);
	free(h.refa);
	free(h.ext);
	return r;
}
