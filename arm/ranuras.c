/* ranuras.c - el arranque con dos copias: el sector de estado, la decisión
 * del eslabón y el bloque que deja al núcleo. No toca el hierro: se prueba
 * en el anfitrión (pruebas_tarjeta.c), con ASan, también con estados y
 * paquetes estropeados a propósito.
 *
 * La regla, en corto (docs/ARM.md, «Arranque con dos copias»):
 *  - hay una ranura ESTABLE (la última confirmada) y, a veces, una NUEVA «por
 *    probar» con un intento;
 *  - el eslabón gasta el intento (lo apunta en la tarjeta ANTES de arrancarla)
 *    y la arranca EN PRUEBA con el vigilante armado; solo «actualiza
 *    confirma» la hace estable. Si se cuelga, si nadie confirma o si está
 *    estropeada, al volver a arrancar ya no le quedan intentos: arranca la
 *    estable, y el estado lo dice (el aviso);
 *  - si la estable está estropeada, arranca la otra (y se avisa);
 *  - si el estado no vale, la buena de serie mayor (y se avisa).
 * Nunca se escribe la ranura estable: solo la otra.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ranuras.h"
#include "firma.h"

const char *const ranura_archivo[RANURAS] = { "NUCLEO_A.PAQ", "NUCLEO_B.PAQ" };

const char *aviso_texto(int a)
{
	switch (a) {
	case AV_NADA: return "ninguno";
	case AV_NUEVA_SIN_CONFIRMAR: return "la versión nueva arrancó en prueba y no se confirmó (o se colgó): ha vuelto la estable";
	case AV_NUEVA_ROTA: return "la versión nueva está estropeada en la tarjeta (su suma no cuadra): ha arrancado la estable";
	case AV_ESTABLE_ROTA: return "la versión estable está estropeada en la tarjeta: ha arrancado la otra copia";
	case AV_ESTADO_PERDIDO: return "el estado del arranque (ARRANQUE.EST) no valía: se ha rehecho con lo que hay sano en las ranuras";
	case AV_NO_SE_APUNTA: return "no se pudo apuntar el intento en la tarjeta: no se ha probado la nueva";
	case AV_OTRA_SIN_CONFIRMAR: return "la estable está estropeada y la única copia sana no se confirmó en su prueba: se arranca igual (sin prueba) y se queda";
	default: return "desconocido";
	}
}

static void w16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void w32(u8 *p, u32 v) { w16(p, v); w16(p + 2, v >> 16); }
static void w64(u8 *p, u64 v) { w32(p, (u32)v); w32(p + 4, (u32)(v >> 32)); }

static int todo_cero(const u8 *p, int n)
{
	u8 d = 0;
	for (int i = 0; i < n; i++)
		d |= p[i];
	return d == 0;
}

static int iguales_n(const void *a, const void *b, int n)
{
	const u8 *x = a, *y = b;
	u8 d = 0;
	for (int i = 0; i < n; i++)
		d |= (u8)(x[i] ^ y[i]);
	return d == 0;
}

static int igual64(const u8 *a, const u8 *b)
{
	u8 d = 0;
	for (int i = 0; i < 64; i++)
		d |= (u8)(a[i] ^ b[i]);
	return d == 0;
}

/* ---- el sector de estado ----
 *   0  8   «HISPAEST»          20  8  la serie del aviso
 *   8  2   formato: 1          28  4  el suceso
 *  10  2   largo: 512          32 96  la ranura A; 128 96 la B
 *  12  4   secuencia           224..507 ceros
 *  16  1   estable  17 nueva   508  4  CRC-32 de 0..507
 *  18  1   intentos 19 aviso
 * Cada ranura: serie (8), versión (3 x 2), 2 de ceros, tamaño (4), 4 de
 * ceros, SHA-512 (64), 8 de ceros. */
#define EST_FORMATO 1
static void ranura_escribe(u8 *p, const RanuraInfo *r)
{
	memset(p, 0, 96);
	w64(p, r->serie);
	w16(p + 8, r->mayor);
	w16(p + 10, r->menor);
	w16(p + 12, r->parche);
	w32(p + 16, r->tam);
	memcpy(p + 24, r->sha, 64);
}

void estado_escribe(u8 *b, const Estado *e)
{
	memset(b, 0, 512);
	memcpy(b, EST_MAGIA, 8);
	w16(b + 8, EST_FORMATO);
	w16(b + 10, 512);
	w32(b + 12, e->secuencia);
	b[16] = e->estable;
	b[17] = e->nueva;
	b[18] = e->intentos;
	b[19] = e->aviso;
	w64(b + 20, e->aviso_serie);
	w32(b + 28, e->suceso);
	ranura_escribe(b + 32, &e->r[0]);
	ranura_escribe(b + 128, &e->r[1]);
	w32(b + 508, crc32_calcula(b, 508));
}

int estado_lee(const u8 *b, Estado *e)
{
	if (!iguales_n(b, EST_MAGIA, 8) || le16(b + 8) != EST_FORMATO || le16(b + 10) != 512)
		return 0;
	if (le32(b + 508) != crc32_calcula(b, 508))
		return 0;
	if (!todo_cero(b + 224, 508 - 224))
		return 0;
	Estado x;
	memset(&x, 0, sizeof x);
	x.secuencia = le32(b + 12);
	x.estable = b[16];
	x.nueva = b[17];
	x.intentos = b[18];
	x.aviso = b[19];
	x.aviso_serie = le64(b + 20);
	x.suceso = le32(b + 28);
	if ((x.estable > 1 && x.estable != RAN_NINGUNA) || (x.nueva > 1 && x.nueva != RAN_NINGUNA))
		return 0;
	if (x.nueva != RAN_NINGUNA && x.nueva == x.estable)
		return 0;
	if (x.intentos > 3 || x.aviso >= AV_MAX)
		return 0;
	for (int i = 0; i < RANURAS; i++) {
		const u8 *p = b + 32 + 96 * i;
		if (!todo_cero(p + 14, 2) || !todo_cero(p + 20, 4) || !todo_cero(p + 88, 8))
			return 0;
		x.r[i].serie = le64(p);
		x.r[i].mayor = le16(p + 8);
		x.r[i].menor = le16(p + 10);
		x.r[i].parche = le16(p + 12);
		x.r[i].tam = le32(p + 16);
		memcpy(x.r[i].sha, p + 24, 64);
		if (x.r[i].tam > PAQ_CABECERA + PAQ_IMAGEN_MAX)
			return 0;
	}
	*e = x;
	return 1;
}

int estado_elige(const u8 *c0, const u8 *c1, Estado *e, int *copia)
{
	Estado a, b;
	int va = c0 && estado_lee(c0, &a), vb = c1 && estado_lee(c1, &b);
	/* la secuencia puede dar la vuelta: se compara la diferencia con signo
	 * (como los números de secuencia de TCP) */
	if (va && (!vb || (int)(a.secuencia - b.secuencia) >= 0)) {
		*e = a;
		*copia = 0;
		return 1;
	}
	if (vb) {
		*e = b;
		*copia = 1;
		return 1;
	}
	return 0;
}

void estado_avisa(Estado *e, int aviso, u64 serie)
{
	if (e->aviso != aviso || e->aviso_serie != serie) {
		e->aviso = (u8)aviso;
		e->aviso_serie = serie;
		e->suceso++;
	}
}

/* ---- un paquete de una ranura ---- */

const char *ranura_paquete_vale(const u8 *p, u32 tam, RanuraInfo *i)
{
	Paquete k;
	Sello s;
	u8 h[64];
	Sha512 c;
	if (tam < PAQ_CABECERA + PAQ_IMAGEN_MIN || tam > PAQ_CABECERA + PAQ_IMAGEN_MAX)
		return "el archivo no tiene el tamaño de un paquete";
	if (paquete_cabecera(p, 0, &k) != PAQ_BIEN)
		return "la cabecera del paquete no vale";
	if (k.tam + PAQ_CABECERA != tam)
		return "el tamaño del archivo no es el de su cabecera";
	sha512_inicia(&c);
	sha512_mas(&c, p + PAQ_CABECERA, k.tam);
	sha512_fin(&c, h);
	if (!igual64(h, p + PAQ_O_SHA512))
		return "la suma (SHA-512) de la imagen no cuadra: está estropeada";
	if (!sello_lee(p + PAQ_CABECERA, k.tam, &s) || sello_cuadra(&s, &k))
		return "el sello de la imagen no cuadra con la cabecera";
	if (s.protocolo != HISPA_ARM_PROTOCOLO_TRASPASO)
		return "pide otro protocolo de traspaso";
	if (i) {
		memset(i, 0, sizeof *i);
		i->serie = k.serie;
		i->mayor = k.mayor;
		i->menor = k.menor;
		i->parche = k.parche;
		i->tam = tam;
		memcpy(i->sha, h, 64);
	}
	return 0;
}

/* ---- la decisión ---- */

int ranura_misma(const RanuraInfo *a, const RanuraInfo *b)
{
	return a->serie == b->serie && a->tam == b->tam && igual64(a->sha, b->sha);
}

static int mira(Decision *d, const Estado *e, int r, int exige_misma,
		int (*verifica)(void *ctx, int r, RanuraInfo *i), void *ctx)
{
	d->vale[r] = verifica(ctx, r, &d->info[r]) ? 1 : 0;
	if (d->vale[r] && exige_misma && e && !ranura_misma(&d->info[r], &e->r[r]))
		d->vale[r] = 0;
	return d->vale[r];
}

/* la estable o, si está rota, la otra. R-1: si el estado conoce la otra
 * (fue la estable antes, o es la misma que la estable), se arranca sin más
 * (MODO_OTRA); si no la conoce (nunca se confirmó arrancando de la
 * tarjeta: p. ej. la que «guarda» acababa de escribir cuando se estropeó la
 * estable), se PRUEBA con el vigilante UNA vez (un plazo): pasa a «nueva»
 * con INTENTOS_OTRA intentos y «actualiza confirma» la adopta. Si nadie la
 * confirma, al reiniciar se arranca igual SIN prueba y se queda (ver abajo:
 * que el equipo no se pare va antes que el vigilante; y no es un núcleo
 * desconocido: «guarda» solo guarda uno confirmado por una persona).
 * «puede_escribir» = 0 (no se puede apuntar nada): sin prueba, con aviso. */
static void estable_u_otra(Decision *d, int (*verifica)(void *ctx, int r, RanuraInfo *i), void *ctx,
			   int puede_escribir)
{
	Estado *n = &d->nuevo;
	int s = n->estable;
	if (s != RAN_NINGUNA && mira(d, n, s, 1, verifica, ctx)) {
		d->ranura = s;
		d->modo = MODO_NORMAL;
		return;
	}
	for (int o = 0; o < RANURAS; o++) {
		if (o == s)
			continue;
		/* si el estado conoce la otra, tiene que ser ESA; si no la conoce
		 * (serie 0), vale cualquier paquete sano */
		/* la nueva sin confirmar NO cuenta como conocida (aún apuntada si no
		 * se pudo escribir el intento) */
		int exige = n->r[o].serie != 0, conocida = exige && o != n->nueva;
		if (mira(d, n, o, exige, verifica, ctx)) {
			u32 antes = n->suceso;
			estado_avisa(n, AV_ESTABLE_ROTA, s != RAN_NINGUNA ? n->r[s].serie : 0);
			if (n->suceso != antes)
				d->escribe = 1;
			d->ranura = o;
			if (conocida) {
				d->modo = MODO_OTRA;
				return;
			}
			/* R-1: nunca confirmada desde la tarjeta: EN PRUEBA (una vez) */
			if (!puede_escribir) {	/* sin poder apuntar el intento, nunca un bucle de pruebas */
				d->modo = MODO_OTRA;
				return;
			}
			d->modo = MODO_PRUEBA;
			n->r[o] = d->info[o];
			n->nueva = (u8)o;
			n->intentos = INTENTOS_OTRA - 1;	/* el que se gasta ahora */
			d->escribe = 1;
			d->escribe_es_intento = 1;
			return;
		}
	}
	d->ranura = -1;
}

void ranura_decide(const Estado *e, int estado_vale, int (*verifica)(void *ctx, int r, RanuraInfo *i),
		   void *ctx, Decision *d)
{
	memset(d, 0, sizeof *d);
	d->ranura = -1;
	d->vale[0] = d->vale[1] = -1;
	if (!estado_vale) {
		int mejor = -1;
		for (int r = 0; r < RANURAS; r++)
			if (mira(d, 0, r, 0, verifica, ctx) && (mejor < 0 || d->info[r].serie > d->info[mejor].serie))
				mejor = r;
		if (mejor < 0)
			return;
		Estado *n = &d->nuevo;
		n->estable = (u8)mejor;
		n->nueva = RAN_NINGUNA;
		for (int r = 0; r < RANURAS; r++)
			if (d->vale[r] == 1)
				n->r[r] = d->info[r];
		n->aviso = AV_ESTADO_PERDIDO;
		n->aviso_serie = 0;
		n->suceso = 1;
		d->escribe = 1;
		d->ranura = mejor;
		d->modo = MODO_NORMAL;
		/* las dos sanas: no se sabe si la de serie mayor llegó a confirmarse.
		 * La menor queda de estable y la mayor se PRUEBA (con el vigilante):
		 * si no se confirma, vuelve la menor. Así nunca arranca sin red una
		 * versión que quizá nunca arrancó bien. */
		int otra = 1 - mejor;
		if (d->vale[otra] == 1 && d->info[otra].serie != d->info[mejor].serie) {
			n->estable = (u8)otra;
			n->nueva = (u8)mejor;
			n->intentos = 0;	/* el que se gasta ahora */
			d->escribe_es_intento = 1;
			d->modo = MODO_PRUEBA;
		}
		return;
	}
	d->nuevo = *e;
	Estado *n = &d->nuevo;
	if (n->nueva != RAN_NINGUNA) {
		int x = n->nueva;
		if (n->intentos > 0) {
			if (mira(d, n, x, 1, verifica, ctx)) {
				n->intentos--;
				d->escribe = 1;
				d->escribe_es_intento = 1;
				d->ranura = x;
				d->modo = MODO_PRUEBA;
				return;
			}
			estado_avisa(n, AV_NUEVA_ROTA, n->r[x].serie);
		} else {
			/* R-1: gastó su prueba sin confirmarse. Si la estable está rota
			 * y la nueva es lo único sano, se arranca SIN prueba y se queda
			 * (con aviso: pantalla, diario y vigía). Como mucho UN reinicio
			 * (el del plazo); nunca «prueba, plazo, reinicio, prueba…» */
			int s = n->estable;
			if (s != RAN_NINGUNA && s != x && !mira(d, n, s, 1, verifica, ctx) && mira(d, n, x, 1, verifica, ctx)) {
				u32 antes = n->suceso;
				estado_avisa(n, AV_OTRA_SIN_CONFIRMAR, n->r[x].serie);
				d->escribe = n->suceso != antes;
				d->ranura = x;
				d->modo = MODO_OTRA;
				return;
			}
			estado_avisa(n, AV_NUEVA_SIN_CONFIRMAR, n->r[x].serie);
		}
		/* la que no se confirmó (o está rota) se olvida en el estado: si un
		 * día es lo único sano, se probará con el vigilante (R-1) */
		memset(&n->r[x], 0, sizeof n->r[x]);
		n->nueva = RAN_NINGUNA;
		n->intentos = 0;
		d->escribe = 1;
	}
	estable_u_otra(d, verifica, ctx, 1);
}

void ranura_sin_intento(const Estado *e, int (*verifica)(void *ctx, int r, RanuraInfo *i), void *ctx, Decision *d)
{
	memset(d, 0, sizeof *d);
	d->ranura = -1;
	d->vale[0] = d->vale[1] = -1;
	d->nuevo = *e;
	estado_avisa(&d->nuevo, AV_NO_SE_APUNTA, e->nueva < RANURAS ? e->r[e->nueva].serie : 0);
	estable_u_otra(d, verifica, ctx, 0);
	d->escribe = 0;		/* no se puede escribir: solo se dice */
}

/* ---- el bloque del eslabón ----
 *   0 8 magia   8 2 protocolo  10 2 largo (96)  12 ranura 13 modo 14 aviso
 *  16 8 serie del aviso  24 4 suceso  28 4 secuencia  32 8 serie A  40 8 serie B
 *  48 vale A  49 vale B  56 8 árbol  64 4 versión del eslabón  92 4 CRC-32 */
void esl_escribe(u8 *b, const EslBloque *e)
{
	memset(b, 0, ESL_LARGO);
	w64(b, ESL_MAGIA);
	w16(b + 8, HISPA_ARM_PROTOCOLO_TRASPASO);
	w16(b + 10, ESL_LARGO);
	b[12] = (u8)e->ranura;
	b[13] = (u8)e->modo;
	b[14] = (u8)e->aviso;
	w64(b + 16, e->aviso_serie);
	w32(b + 24, e->suceso);
	w32(b + 28, e->secuencia);
	w64(b + 32, e->serie[0]);
	w64(b + 40, e->serie[1]);
	b[48] = (u8)(e->vale[0] == 1);
	b[49] = (u8)(e->vale[1] == 1);
	w64(b + 56, e->dtb);
	w32(b + 64, e->eslabon_version);
	w32(b + 92, crc32_calcula(b, 92));
}

int esl_lee(const u8 *b, EslBloque *e)
{
	memset(e, 0, sizeof *e);
	if (!b || le64(b) != ESL_MAGIA || le16(b + 8) != HISPA_ARM_PROTOCOLO_TRASPASO || le16(b + 10) != ESL_LARGO)
		return 0;
	if (le32(b + 92) != crc32_calcula(b, 92))
		return 0;
	if (b[12] > 1 || b[13] < MODO_NORMAL || b[13] > MODO_OTRA || b[14] >= AV_MAX || b[48] > 1 || b[49] > 1)
		return 0;
	e->ranura = b[12];
	e->modo = b[13];
	e->aviso = b[14];
	e->aviso_serie = le64(b + 16);
	e->suceso = le32(b + 24);
	e->secuencia = le32(b + 28);
	e->serie[0] = le64(b + 32);
	e->serie[1] = le64(b + 40);
	e->vale[0] = b[48];
	e->vale[1] = b[49];
	e->dtb = le64(b + 56);
	e->eslabon_version = le32(b + 64);
	return 1;
}
