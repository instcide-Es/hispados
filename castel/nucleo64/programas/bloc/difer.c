/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/difer.c - comparar por líneas (difer.h). */
#include <stdlib.h>
#include <string.h>
#include "difer.h"

uint32_t dif_hash(const char *s, int n)
{
	uint32_t h = 2166136261u;
	int i;

	for (i = 0; i < n; i++)
		h = (h ^ (unsigned char)s[i]) * 16777619u;
	return h;
}

typedef struct {
	dif_trozo *v;
	int n, cabe, mal;
} lista;

static void pon(lista *l, int clase, int a0, int an, int b0, int bn)
{
	if (!an && !bn)
		return;
	if (l->n && l->v[l->n - 1].clase == clase) {
		dif_trozo *t = &l->v[l->n - 1];

		if (t->a0 + t->an == a0 && t->b0 + t->bn == b0) {
			t->an += an;
			t->bn += bn;
			return;
		}
	}
	if (l->n >= l->cabe) {
		int c = l->cabe ? l->cabe * 2 : 64;
		dif_trozo *x = realloc(l->v, (size_t)c * sizeof *x);

		if (!x) {
			l->mal = 1;
			return;
		}
		l->v = x;
		l->cabe = c;
	}
	l->v[l->n].clase = clase;
	l->v[l->n].a0 = a0;
	l->v[l->n].an = an;
	l->v[l->n].b0 = b0;
	l->v[l->n].bn = bn;
	l->n++;
}

int dif_compara(const uint32_t *a, int na, const uint32_t *b, int nb, int tope, dif_trozo **tr, int *n_tr)
{
	lista l = { 0 };
	int pre = 0, suf = 0, N, M, d, k, ok = 1;
	int **traza = NULL, D = -1;
	const uint32_t *A, *B;

	while (pre < na && pre < nb && a[pre] == b[pre])
		pre++;
	while (suf < na - pre && suf < nb - pre && a[na - 1 - suf] == b[nb - 1 - suf])
		suf++;
	pon(&l, D_IGUAL, 0, pre, 0, pre);
	A = a + pre;
	B = b + pre;
	N = na - pre - suf;
	M = nb - pre - suf;
	if (N == 0 || M == 0) {
		pon(&l, D_QUITADO, pre, N, pre, 0);
		pon(&l, D_ANADIDO, pre + N, 0, pre, M);
		goto fin;
	}
	traza = calloc((size_t)tope + 2, sizeof *traza);
	if (!traza) {
		ok = -1;
		goto fin;
	}
	/* hacia delante: V[k] (k de -d a d) en traza[d] */
	for (d = 0; d <= tope && D < 0; d++) {
		int *v = malloc(sizeof(int) * (size_t)(2 * d + 1)), *ant = d ? traza[d - 1] : NULL;

		if (!v) {
			ok = -1;
			break;
		}
		traza[d] = v;
		for (k = -d; k <= d; k += 2) {
			int x, y;

			if (d == 0)
				x = 0;
			else if (k == -d || (k != d && ant[k - 1 + (d - 1)] < ant[k + 1 + (d - 1)]))
				x = ant[k + 1 + (d - 1)];	/* bajando: una de B */
			else
				x = ant[k - 1 + (d - 1)] + 1;	/* a la derecha: una de A */
			y = x - k;
			while (x < N && y < M && A[x] == B[y]) {
				x++;
				y++;
			}
			v[k + d] = x;
			if (x >= N && y >= M) {
				D = d;
				break;
			}
		}
	}
	if (D < 0) {
		/* demasiados cambios: lo de en medio, entero */
		if (ok > 0)
			ok = 0;
		pon(&l, D_QUITADO, pre, N, pre, 0);
		pon(&l, D_ANADIDO, pre + N, 0, pre, M);
	} else {
		/* hacia atrás: los pasos, del final al principio */
		int x = N, y = M, n_p = 0;
		struct paso { int clase, x, y, n; } *p = malloc(sizeof *p * (size_t)(2 * D + 2));

		if (!p) {
			ok = -1;
			goto fin;
		}
		for (d = D; d > 0; d--) {
			int *ant = traza[d - 1], kk = x - y, kprev, xp, yp, xs, ys;

			if (kk == -d || (kk != d && ant[kk - 1 + (d - 1)] < ant[kk + 1 + (d - 1)]))
				kprev = kk + 1;
			else
				kprev = kk - 1;
			xp = ant[kprev + (d - 1)];
			yp = xp - kprev;
			xs = kprev == kk + 1 ? xp : xp + 1;
			ys = xs - kk;
			/* la diagonal de (xs, ys) a (x, y): iguales */
			p[n_p].clase = D_IGUAL;
			p[n_p].x = xs;
			p[n_p].y = ys;
			p[n_p].n = x - xs;
			n_p++;
			p[n_p].clase = kprev == kk + 1 ? D_ANADIDO : D_QUITADO;
			p[n_p].x = xp;
			p[n_p].y = yp;
			p[n_p].n = 1;
			n_p++;
			x = xp;
			y = yp;
		}
		/* lo igual del principio (la diagonal de d = 0) */
		p[n_p].clase = D_IGUAL;
		p[n_p].x = 0;
		p[n_p].y = 0;
		p[n_p].n = x;
		n_p++;
		for (k = n_p - 1; k >= 0; k--) {
			if (p[k].clase == D_IGUAL)
				pon(&l, D_IGUAL, pre + p[k].x, p[k].n, pre + p[k].y, p[k].n);
			else if (p[k].clase == D_QUITADO)
				pon(&l, D_QUITADO, pre + p[k].x, 1, pre + p[k].y, 0);
			else
				pon(&l, D_ANADIDO, pre + p[k].x, 0, pre + p[k].y, 1);
		}
		free(p);
	}
fin:
	pon(&l, D_IGUAL, na - suf, suf, nb - suf, suf);
	if (traza) {
		for (d = 0; d <= tope + 1; d++)
			free(traza[d]);
		free(traza);
	}
	if (l.mal) {
		free(l.v);
		return -1;
	}
	*tr = l.v;
	*n_tr = l.n;
	return ok;
}
