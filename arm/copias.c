/* copias.c - el arranque con dos copias sobre el FAT de la tarjeta, sin tocar
 * el hierro: leer y escribir el estado (ARRANQUE.EST), guardar un paquete en
 * la ranura que no es la estable, confirmar, quitar el aviso, y la elección
 * del eslabón (con su escritura del estado). Lo usan el núcleo (tarjeta.c) y
 * el eslabón (eslabon.c) sobre la micro-SD, y pruebas_tarjeta.c sobre una
 * imagen en memoria: allí se corta la luz en CADA escritura de la secuencia
 * y se comprueba que lo que queda siempre arranca.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "copias.h"
#include "firma.h"

static int iguales_n(const void *a, const void *b, usize n)
{
	const u8 *x = a, *y = b;
	u8 d = 0;
	for (usize i = 0; i < n; i++)
		d |= (u8)(x[i] ^ y[i]);
	return d == 0;
}

int copias_lee_estado(Fat *f, Estado *e, int *copia)
{
	static u8 b[EST_LARGO];
	FatEntrada fe;
	if (fat_busca(f, EST_ARCHIVO, &fe) != 1 || fe.tam != EST_LARGO)	/* (H4) justo ese tamaño */
		return 0;
	if (fat_lee(f, &fe, 0, b, EST_LARGO) != (int)EST_LARGO)
		return 0;
	return estado_elige(b, b + 512, e, copia);
}

/* el estado nuevo, en el sector «sector» de ARRANQUE.EST (la copia que NO es
 * la buena): UNA escritura de un sector */
int copias_escribe_estado(Fat *f, const Estado *n, int sector, char *m, int tam)
{
	FatEntrada fe;
	u8 b[512];
	if (fat_busca(f, EST_ARCHIVO, &fe) != 1 || fe.tam != EST_LARGO) {	/* (H4) justo ese tamaño */
		formato(m, tam, "no está %s", EST_ARCHIVO);
		return 0;
	}
	estado_escribe(b, n);
	if (fat_escribe_sector(f, &fe, (u32)sector, b)) {
		formato(m, tam, "no se puede escribir el estado: %s", f->motivo);
		return 0;
	}
	return 1;
}

/* escribe y comprueba que al releer es ESE el que vale */
static int cambia_estado(Fat *f, Estado *n, int copia, char *m, int tam)
{
	Estado x;
	int c2;
	if (!copias_escribe_estado(f, n, 1 - copia, m, tam))
		return 0;
	if (!copias_lee_estado(f, &x, &c2) || c2 != 1 - copia || x.secuencia != n->secuencia) {
		formato(m, tam, "el estado escrito no se lee bien");
		return 0;
	}
	return 1;
}

typedef struct {
	const u8 *paq;
	u32 pos, tam;
	int distinto;
	Sha512 s;
} Compara;

static void compara_trozo(void *dato, const u8 *d, u32 n)
{
	Compara *c = dato;
	u32 ini = c->pos;
	for (u32 i = 0; i < n; i++, c->pos++)
		if (c->pos >= c->tam || d[i] != c->paq[c->pos])
			c->distinto = 1;
	if (c->pos > PAQ_CABECERA) {
		u32 desde = ini < PAQ_CABECERA ? PAQ_CABECERA - ini : 0;
		sha512_mas(&c->s, d + desde, n - desde);
	}
}

/* ---- ¿está sana la ranura r EN LA TARJETA? (sin búfer: la imagen se va
 * leyendo por trozos y se le hace el SHA-512) ---- */

#define PRINCIPIO (PAQ_CABECERA + SELLO_DESPLAZAMIENTO + SELLO_LARGO)

typedef struct {
	u32 pos;
	Sha512 s;
} Suma;

static void suma_trozo(void *dato, const u8 *d, u32 n)
{
	Suma *c = dato;
	u32 ini = c->pos;
	c->pos += n;
	if (c->pos > PAQ_CABECERA) {
		u32 desde = ini < PAQ_CABECERA ? PAQ_CABECERA - ini : 0;
		sha512_mas(&c->s, d + desde, n - desde);
	}
}

const char *copias_ranura_sana(Fat *f, int r, RanuraInfo *i)
{
	static u8 p[PRINCIPIO];
	FatEntrada fe;
	Paquete k;
	Sello sl;
	int x = fat_busca(f, ranura_archivo[r], &fe);
	if (x != 1)
		return x < 0 ? "la raíz de la tarjeta no se lee" : "no está en la tarjeta";
	if (fe.tam < PAQ_CABECERA + PAQ_IMAGEN_MIN || fe.tam > PAQ_CABECERA + PAQ_IMAGEN_MAX)
		return "no tiene el tamaño de un paquete";
	if (fat_lee(f, &fe, 0, p, PRINCIPIO) != (int)PRINCIPIO)
		return "no se lee (la cadena del archivo o la tarjeta)";
	if (paquete_cabecera(p, 0, &k) != PAQ_BIEN)
		return "la cabecera del paquete no vale";
	if (k.tam + PAQ_CABECERA != fe.tam)
		return "el tamaño del archivo no es el de su cabecera";
	/* el sello solo mira sus 64 octetos: con el tamaño de la imagen basta */
	if (!sello_lee(p + PAQ_CABECERA, k.tam, &sl) || sello_cuadra(&sl, &k))
		return "el sello de la imagen no cuadra con la cabecera";
	if (sl.protocolo != HISPA_ARM_PROTOCOLO_TRASPASO)
		return "pide otro protocolo de traspaso";
	Suma c;
	u8 h[64];
	memset(&c, 0, sizeof c);
	sha512_inicia(&c.s);
	if (fat_recorre(f, &fe, suma_trozo, &c) || c.pos != fe.tam)
		return "no se lee entera (la cadena del archivo o la tarjeta)";
	sha512_fin(&c.s, h);
	if (!iguales_n(h, p + PAQ_O_SHA512, 64))
		return "la suma (SHA-512) de la imagen no cuadra: está estropeada";
	if (i) {
		memset(i, 0, sizeof *i);
		i->serie = k.serie;
		i->mayor = k.mayor;
		i->menor = k.menor;
		i->parche = k.parche;
		i->tam = fe.tam;
		memcpy(i->sha, h, 64);
	}
	return 0;
}

/* I-2: 1 si la cabecera de la ranura lleva firma (vino por la red), 0 si
 * va a cero (la de la imagen grabada), -1 si no se puede leer. No se
 * COMPRUEBA la firma: solo se dice si la hay */
int copias_ranura_firmada(Fat *f, int r)
{
	FatEntrada fe;
	u8 c[PAQ_CABECERA];
	if (fat_busca(f, ranura_archivo[r], &fe) != 1 || fe.tam < PAQ_CABECERA ||
	    fat_lee(f, &fe, 0, c, PAQ_CABECERA) != (int)PAQ_CABECERA)
		return -1;
	u8 o = 0;
	for (u32 i = PAQ_O_FIRMA; i < PAQ_O_FIRMA + 64; i++)
		o |= c[i];
	return o != 0;
}

/* sana en la tarjeta Y la misma que dice el estado */
static const char *estable_sana(Fat *f, const Estado *e, int r)
{
	RanuraInfo i;
	const char *q = copias_ranura_sana(f, r, &i);
	if (q)
		return q;
	if (!ranura_misma(&i, &e->r[r]))
		return "no es la que dice el estado (otra serie, tamaño o suma)";
	return 0;
}

/* G-1 (segunda vuelta): «guarda» escribe en la ranura que NO es la estable,
 * pero antes comprueba EN LA TARJETA que la estable está sana y es la del
 * estado. Si no lo está y la otra sí, primero se apunta la otra como estable
 * (una escritura del estado) y se escribe encima de la rota. Si ninguna está
 * sana, no se escribe nada. Y después de escribir se vuelve a mirar la
 * estable: si ya no está sana, el estado NO se cambia (y se dice). */
int copias_guarda(Fat *f, const u8 *paq, u32 tam, char *m, int n, int *ranura,
		  int (*remonta)(Fat *f, void *ctx), void *ctx)
{
	Estado e, nue;
	int copia;
	FatEntrada fe;
	RanuraInfo inf;
	*ranura = -1;
	if (!copias_lee_estado(f, &e, &copia)) {
		formato(m, n, "la tarjeta no tiene el arranque con dos copias (falta %s o no vale): grábela una vez con la imagen de la 0.0.9 o una más nueva", EST_ARCHIVO);
		return 0;
	}
	if (e.estable == RAN_NINGUNA) {
		formato(m, n, "el estado de la tarjeta no dice cuál es la copia estable");
		return 0;
	}
	const char *q = ranura_paquete_vale(paq, tam, &inf);
	if (q) {
		formato(m, n, "el paquete en memoria no vale: %s", q);
		return 0;
	}
	const char *qs = estable_sana(f, &e, e.estable);
	if (qs) {
		int s = e.estable, o = 1 - s;
		RanuraInfo io;
		const char *qo = copias_ranura_sana(f, o, &io);
		if (qo) {
			formato(m, n, "NINGUNA COPIA DE LA TARJETA ESTÁ SANA (la estable %c: %s; la %c: %s): no se escribe nada",
				ranura_letra(s), qs, ranura_letra(o), qo);
			return 0;
		}
		/* la otra pasa a ser la estable (la única sana) y la rota queda
		 * vacía: es la que se va a escribir */
		nue = e;
		nue.estable = (u8)o;
		nue.nueva = RAN_NINGUNA;
		nue.intentos = 0;
		nue.r[o] = io;
		memset(&nue.r[s], 0, sizeof nue.r[s]);
		nue.secuencia = e.secuencia + 1;
		if (!cambia_estado(f, &nue, copia, m, n))
			return 0;
		e = nue;
		copia = 1 - copia;
	}
	if (inf.serie <= e.r[e.estable].serie) {
		formato(m, n, "la copia estable de la tarjeta ya es la serie %u (esta es la %u): no se baja de serie",
			(u32)e.r[e.estable].serie, (u32)inf.serie);
		return 0;
	}
	int x = 1 - e.estable;		/* SOLO la otra: la estable no se toca */
	*ranura = x;
	if (e.nueva == x || e.r[x].serie) {
		/* la ranura pasa a «vacía» en el estado ANTES de escribirla: así un
		 * corte a mitad no se toma por «la nueva está estropeada» */
		nue = e;
		if (nue.nueva == x) {
			nue.nueva = RAN_NINGUNA;
			nue.intentos = 0;
		}
		memset(&nue.r[x], 0, sizeof nue.r[x]);
		nue.secuencia = e.secuencia + 1;
		if (!cambia_estado(f, &nue, copia, m, n))
			return 0;
		e = nue;
		copia = 1 - copia;
	}
	if (fat_escribe(f, ranura_archivo[x], paq, tam, 1)) {
		formato(m, n, "no se puede escribir %s: %s", ranura_archivo[x], f->motivo);
		return 0;
	}
	/* releer DESDE LA TARJETA (montada de nuevo) y comparar octeto a octeto y
	 * el SHA-512 con el de la cabecera firmada */
	if (!remonta(f, ctx)) {
		formato(m, n, "no se puede volver a leer la tarjeta: %s", f->motivo);
		return 0;
	}
	if (fat_busca(f, ranura_archivo[x], &fe) != 1 || fe.tam != tam) {
		formato(m, n, "%s no se lee con el tamaño escrito", ranura_archivo[x]);
		return 0;
	}
	Compara c;
	memset(&c, 0, sizeof c);
	c.paq = paq;
	c.tam = tam;
	sha512_inicia(&c.s);
	int r = fat_recorre(f, &fe, compara_trozo, &c);
	u8 h[64];
	sha512_fin(&c.s, h);
	if (r || c.distinto || c.pos != tam || !iguales_n(h, inf.sha, 64) || !iguales_n(h, paq + PAQ_O_SHA512, 64)) {
		formato(m, n, "lo escrito en %s no se lee igual (o su SHA-512 no es el del paquete firmado): la estable sigue",
			ranura_archivo[x]);
		return 0;
	}
	/* EL CAMBIO: un sector, el estado, en la copia que no es la buena */
	if (!copias_lee_estado(f, &e, &copia)) {
		formato(m, n, "el estado de la tarjeta ya no se lee");
		return 0;
	}
	/* y la estable, ¿sigue sana? (si escribir la otra la hubiera tocado,
	 * la nueva no se apunta: al arrancar, el eslabón cogerá la sana) */
	if ((qs = estable_sana(f, &e, e.estable))) {
		formato(m, n, "OJO: LA COPIA ESTABLE (ranura %c) YA NO ESTÁ SANA TRAS ESCRIBIR LA %c (%s): el estado NO se cambia",
			ranura_letra(e.estable), ranura_letra(x), qs);
		return 0;
	}
	nue = e;
	nue.nueva = (u8)x;
	nue.intentos = 1;
	nue.r[x] = inf;
	nue.secuencia = e.secuencia + 1;
	return cambia_estado(f, &nue, copia, m, n);
}

int copias_confirma(Fat *f, int ranura, char *m, int n)
{
	Estado e, nue;
	int copia;
	if (!copias_lee_estado(f, &e, &copia)) {
		formato(m, n, "el estado de la tarjeta no se lee");
		return 0;
	}
	if (e.estable == ranura && e.nueva == RAN_NINGUNA && !e.aviso)
		return 1;
	if (e.nueva != ranura && e.estable != ranura) {
		formato(m, n, "el estado de la tarjeta no tiene la ranura %c como nueva", ranura_letra(ranura));
		return 0;
	}
	nue = e;
	nue.estable = (u8)ranura;
	nue.nueva = RAN_NINGUNA;
	nue.intentos = 0;
	nue.aviso = AV_NADA;
	nue.aviso_serie = 0;
	nue.secuencia = e.secuencia + 1;
	return cambia_estado(f, &nue, copia, m, n);
}

/* MODO_OTRA (la estable estaba rota y el eslabón arrancó la otra): la
 * arrancada pasa a ser la estable si está sana en la tarjeta; la rota se
 * olvida en el estado (la próxima «guarda» escribirá encima de ella) */
int copias_adopta(Fat *f, int ranura, char *m, int n)
{
	Estado e, nue;
	int copia;
	RanuraInfo i;
	if (!copias_lee_estado(f, &e, &copia)) {
		formato(m, n, "el estado de la tarjeta no se lee");
		return 0;
	}
	const char *q = copias_ranura_sana(f, ranura, &i);
	if (q) {
		formato(m, n, "la ranura %c no está sana en la tarjeta: %s", ranura_letra(ranura), q);
		return 0;
	}
	int o = 1 - ranura;
	nue = e;
	nue.estable = (u8)ranura;
	nue.nueva = RAN_NINGUNA;
	nue.intentos = 0;
	nue.r[ranura] = i;
	if (estable_sana(f, &e, o))
		memset(&nue.r[o], 0, sizeof nue.r[o]);
	nue.aviso = AV_NADA;
	nue.aviso_serie = 0;
	nue.secuencia = e.secuencia + 1;
	return cambia_estado(f, &nue, copia, m, n);
}

int copias_aviso_visto(Fat *f, char *m, int n)
{
	Estado e, nue;
	int copia;
	if (!copias_lee_estado(f, &e, &copia)) {
		formato(m, n, "el estado de la tarjeta no se lee");
		return 0;
	}
	if (!e.aviso)
		return 1;
	nue = e;
	nue.aviso = AV_NADA;
	nue.aviso_serie = 0;
	nue.secuencia = e.secuencia + 1;
	return cambia_estado(f, &nue, copia, m, n);
}

/* ---- la elección del eslabón ---- */

typedef struct {
	Fat *f;
	u8 *bufer;
	int cargada;
	void (*dice)(const char *t);
	const char *mot[RANURAS];
} Elige;

static void di(Elige *g, const char *fm, ...)
{
	char b[200];
	va_list a;
	if (!g->dice)
		return;
	__builtin_va_start(a, fm);
	formato_v(b, sizeof b, fm, a);
	__builtin_va_end(a);
	g->dice(b);
}

static int verifica(void *ctx, int r, RanuraInfo *i)
{
	Elige *g = ctx;
	FatEntrada e;
	g->cargada = -1;
	int k = fat_busca(g->f, ranura_archivo[r], &e);
	if (k != 1) {
		g->mot[r] = k < 0 ? "la raíz de la tarjeta no se lee" : "no está en la tarjeta";
		di(g, "Ranura %c (%s): %s.", ranura_letra(r), ranura_archivo[r], g->mot[r]);
		return 0;
	}
	if (e.tam < PAQ_CABECERA + PAQ_IMAGEN_MIN || e.tam > PAQ_CABECERA + PAQ_IMAGEN_MAX) {
		g->mot[r] = "no tiene el tamaño de un paquete";
		di(g, "Ranura %c: %s (%u octetos).", ranura_letra(r), g->mot[r], e.tam);
		return 0;
	}
	int n = fat_lee(g->f, &e, 0, g->bufer, e.tam);
	if (n != (int)e.tam) {
		g->mot[r] = "no se lee entera (la cadena del archivo o la tarjeta)";
		di(g, "Ranura %c: %s: %s.", ranura_letra(r), g->mot[r], g->f->motivo);
		return 0;
	}
	const char *m = ranura_paquete_vale(g->bufer, e.tam, i);
	if (m) {
		g->mot[r] = m;
		di(g, "Ranura %c: %s.", ranura_letra(r), m);
		return 0;
	}
	g->cargada = r;
	di(g, "Ranura %c: Hispa-ARM %u.%u.%u, serie %u, %u octetos: sana (SHA-512 bueno).",
	   ranura_letra(r), i->mayor, i->menor, i->parche, (u32)i->serie, e.tam);
	return 1;
}

int copias_elige(Fat *f, u8 *bufer, Decision *d, void (*dice)(const char *t), const char **por)
{
	Estado e;
	int copia = 0, vale;
	char m[160];
	Elige g;
	memset(&g, 0, sizeof g);
	g.f = f;
	g.bufer = bufer;
	g.cargada = -1;
	g.dice = dice;
	vale = copias_lee_estado(f, &e, &copia);
	if (vale)
		di(&g, "Estado (copia %u, secuencia %u): estable %c, nueva %c (%u intentos), aviso %u.",
		   (u32)copia, e.secuencia, ranura_letra(e.estable == RAN_NINGUNA ? -1 : e.estable),
		   ranura_letra(e.nueva == RAN_NINGUNA ? -1 : e.nueva), e.intentos, e.aviso);
	else {
		memset(&e, 0, sizeof e);
		di(&g, "Estado: %s no está o ninguna de sus dos copias vale.", EST_ARCHIVO);
	}
	ranura_decide(&e, vale, verifica, &g, d);
	if (d->ranura >= 0 && d->escribe) {
		d->nuevo.secuencia = vale ? e.secuencia + 1 : 1;
		/* en la copia que NO es la buena (si el estado no valía, en la 0) */
		if (!copias_escribe_estado(f, &d->nuevo, vale ? 1 - copia : 0, m, sizeof m)) {
			di(&g, "Estado: NO SE PUEDE ESCRIBIR (%s).", m);
			if (d->escribe_es_intento) {
				Estado base = vale ? e : d->nuevo;	/* sin estado: el que se iba a escribir */
				ranura_sin_intento(&base, verifica, &g, d);
				di(&g, "No se prueba la versión nueva sin poder apuntar el intento.");
			}
		} else
			di(&g, "Estado escrito (secuencia %u).", d->nuevo.secuencia);
	}
	if (d->ranura < 0) {
		if (por)
			*por = g.mot[0] ? g.mot[0] : g.mot[1] ? g.mot[1] : "no hay copias";
		return 0;
	}
	if (g.cargada != d->ranura) {
		RanuraInfo i;
		if (!verifica(&g, d->ranura, &i)) {
			if (por)
				*por = g.mot[d->ranura];
			d->ranura = -1;
			return 0;
		}
	}
	return 1;
}
