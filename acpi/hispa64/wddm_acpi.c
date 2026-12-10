/* wddm_acpi.c - ACPICA64.BIN (Hispa-64, WDDM etapa W2): el ACPI de la
 * tarjeta de gráficos para el driver del fabricante (wddm_acpi.h).
 *
 * En un portátil con dos gráficas (Optimus) el driver de NVIDIA no puede
 * arrancar sin ACPI: la ROM de la tarjeta no está en la tarjeta, se lee con
 * el método _ROM de su aparato de ACPI, y lo demás (_DSM, _DOD, _PS0, _PS3)
 * también. Aquí:
 *  - se busca el aparato de ACPI de la tarjeta: desde el puente raíz
 *    (PNP0A03 o PNP0A08), bajando por los _ADR que da el núcleo (el puente
 *    PCI-PCI y la tarjeta);
 *  - se evalúa un método SUYO o de un hijo suyo, y solo de la lista
 *    «dejados»; los argumentos y lo devuelto van en el formato de los
 *    «argumentos» de Windows (ACPI_METHOD_ARGUMENT), que es lo que habla
 *    el driver: un tipo, un largo y los datos;
 *  - se listan sus hijos: él mismo y todos los objetos con nombre de dentro
 *    (aparatos, métodos...), cada uno con la marca de si tiene cosas dentro.
 * Lo que llega viene de un programa enjaulado (y, detrás, de un driver que
 * no es nuestro): todo se mide antes de usarlo.
 * Vale también para el equipo de compilación (tests/acpi/anfitrion.c -wddm).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "acpi.h"
#include "accommon.h"
#include "wddm_acpi.h"

#define MAX_OBJ 40		/* objetos de ACPICA en los argumentos (con los de dentro de los paquetes) */
#define HONDO 4

static const char dejados[][5] = {
	"_ROM", "_DSM", "_DOD", "_PS0", "_PS3", "_PSC", "_STA", "_ADR", "_DCS", "_DGS", "_DDC", "_BCL", "_BQC",
	"_HID", "_CID", "_UID", "_SUB", "_S0W",
};

static ACPI_HANDLE hallado;
static unsigned hallado_n, hallado_c[6];

static void *copia(void *d, const void *o, unsigned n)
{
	unsigned char *a = d;
	const unsigned char *b = o;

	while (n--)
		*a++ = *b++;
	return d;
}

static unsigned lee32(const unsigned char *p)
{
	return p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24;
}

static void pon32(unsigned char *p, unsigned v)
{
	p[0] = (unsigned char)v;
	p[1] = (unsigned char)(v >> 8);
	p[2] = (unsigned char)(v >> 16);
	p[3] = (unsigned char)(v >> 24);
}

/* ---- el aparato ---- */
static ACPI_STATUS raiz_vista(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	ACPI_HANDLE *r = ctx;

	if (!*r)
		*r = h;
	return AE_OK;
}

struct busca {
	unsigned adr;
	ACPI_HANDLE h;
};

static ACPI_STATUS hijo_visto(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	struct busca *b = ctx;
	ACPI_BUFFER r = { ACPI_ALLOCATE_BUFFER, NULL };

	if (b->h)
		return AE_OK;
	if (ACPI_SUCCESS(AcpiEvaluateObjectTyped(h, "_ADR", NULL, &r, ACPI_TYPE_INTEGER))) {
		if ((unsigned)((ACPI_OBJECT *)r.Pointer)->Integer.Value == b->adr)
			b->h = h;
		AcpiOsFree(r.Pointer);
	}
	return AE_OK;
}

static ACPI_HANDLE aparato(const struct wa_pedido *p)
{
	ACPI_HANDLE h = NULL;
	unsigned i;

	if (p->n_cadena == 0 || p->n_cadena > 6)
		return NULL;
	if (hallado && hallado_n == p->n_cadena) {
		for (i = 0; i < hallado_n && hallado_c[i] == p->cadena[i]; i++)
			;
		if (i == hallado_n)
			return hallado;
	}
	AcpiGetDevices("PNP0A08", raiz_vista, &h, NULL);
	if (!h)
		AcpiGetDevices("PNP0A03", raiz_vista, &h, NULL);
	for (i = 0; h && i < p->n_cadena; i++) {
		struct busca b = { p->cadena[i], NULL };

		AcpiWalkNamespace(ACPI_TYPE_DEVICE, h, 1, hijo_visto, NULL, &b, NULL);
		h = b.h;
	}
	if (h) {
		hallado = h;
		hallado_n = p->n_cadena;
		for (i = 0; i < hallado_n; i++)
			hallado_c[i] = p->cadena[i];
	}
	return h;
}

/* el aparato, o el hijo de «ruta» (solo letras, cifras, «_» y puntos: nada de «\» ni «^») */
static ACPI_HANDLE destino(const struct wa_pedido *p, ACPI_HANDLE ap)
{
	char r[20];
	ACPI_HANDLE h = NULL;
	unsigned i;

	if (!p->ruta[0])
		return ap;
	for (i = 0; i < sizeof r - 1 && p->ruta[i]; i++) {
		char c = p->ruta[i];

		if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.'))
			return NULL;
		r[i] = c;
	}
	r[i] = 0;
	if (ACPI_FAILURE(AcpiGetHandle(ap, r, &h)))
		return NULL;
	return h;
}

/* ---- los argumentos: de la lista a objetos de ACPICA ---- */
static ACPI_OBJECT obj[MAX_OBJ];
static unsigned n_obj;
static int crudo;	/* el argumento (de los de fuera) que, si es un «paquete», son octetos sueltos sin mirar más: el cuarto de _DSM; -1, ninguno */

/* ¿son [d, d + largo) argumentos bien hechos, uno detrás de otro y hasta el final? (para saber si lo de dentro de un
 * «paquete» es de verdad una lista de argumentos) */
static int es_lista(const unsigned char *d, unsigned largo, int hondo)
{
	unsigned pos = 0;

	if (hondo > HONDO)
		return 0;
	while (pos < largo) {
		unsigned tipo, l, ocupa;

		if (largo - pos < 8)
			return 0;
		tipo = d[pos] | (unsigned)d[pos + 1] << 8;
		l = d[pos + 2] | (unsigned)d[pos + 3] << 8;
		ocupa = l + 4 < 8 ? 8 : l + 4;
		if (ocupa > largo - pos)
			return 0;
		if (tipo == 0 ? (l != 4 && l != 8) : tipo == 1 ? (l == 0 || d[pos + 4 + l - 1] != 0) : tipo > 3)
			return 0;
		pos += ocupa;
	}
	return 1;
}

/* «n» argumentos en [d, d + largo): los deja en o[0..n); 0 si están mal */
static int a_objetos(const unsigned char *d, unsigned largo, unsigned n, ACPI_OBJECT *o, int hondo)
{
	unsigned i, pos = 0;

	for (i = 0; i < n; i++) {
		unsigned tipo, l, ocupa;

		if (largo - pos < 8)
			return 0;
		tipo = d[pos] | (unsigned)d[pos + 1] << 8;
		l = d[pos + 2] | (unsigned)d[pos + 3] << 8;
		ocupa = l + 4 < 8 ? 8 : l + 4;
		if (ocupa > largo - pos)
			return 0;
		switch (tipo) {
		case 0:
			if (l != 4 && l != 8)
				return 0;
			o[i].Type = ACPI_TYPE_INTEGER;
			o[i].Integer.Value = lee32(d + pos + 4);
			if (l == 8)
				o[i].Integer.Value |= (UINT64)lee32(d + pos + 8) << 32;
			break;
		case 1:
			if (l == 0 || d[pos + 4 + l - 1] != 0)
				return 0;
			o[i].Type = ACPI_TYPE_STRING;
			o[i].String.Length = l - 1;
			o[i].String.Pointer = (char *)(d + pos + 4);
			break;
		case 2:
			o[i].Type = ACPI_TYPE_BUFFER;
			o[i].Buffer.Length = l;
			o[i].Buffer.Pointer = (UINT8 *)(d + pos + 4);
			break;
		case 3: {
			/* dentro, más argumentos: se cuentan y se convierten */
			unsigned q = 0, cuantos = 0;
			ACPI_OBJECT *dentro;

			/* Un «paquete» cuyo contenido NO es una lista de argumentos: octetos sueltos. Así manda el
			 * driver de NVIDIA el cuarto argumento de _DSM (tipo 3, largo 4 y los 4 octetos: lo que hace
			 * el ejemplo de Microsoft para _DSM), y los _DSM de los portátiles lo leen como un búfer
			 * (CreateField, ToInteger). Se da como búfer. (Visto en el Asus GL553V: los 10 _DSM del
			 * driver daban «el pedido no vale».)
			 * En el cuarto de _DSM, siempre: 8 octetos sueltos pueden parecer por casualidad un entero
			 * bien hecho (el driver manda ahí 4 u 8 octetos según el identificador). */
			if (l && ((hondo == 0 && (int)i == crudo) || !es_lista(d + pos + 4, l, hondo + 1))) {
				o[i].Type = ACPI_TYPE_BUFFER;
				o[i].Buffer.Length = l;
				o[i].Buffer.Pointer = (UINT8 *)(d + pos + 4);
				break;
			}
			if (hondo >= HONDO)
				return 0;
			while (q < l) {
				unsigned l2, oc2;

				if (l - q < 8)
					return 0;
				l2 = d[pos + 4 + q + 2] | (unsigned)d[pos + 4 + q + 3] << 8;
				oc2 = l2 + 4 < 8 ? 8 : l2 + 4;
				if (oc2 > l - q)
					return 0;
				q += oc2;
				cuantos++;
			}
			if (cuantos > MAX_OBJ - n_obj)
				return 0;
			dentro = obj + n_obj;
			n_obj += cuantos;
			if (!a_objetos(d + pos + 4, l, cuantos, dentro, hondo + 1))
				return 0;
			o[i].Type = ACPI_TYPE_PACKAGE;
			o[i].Package.Count = cuantos;
			o[i].Package.Elements = dentro;
			break;
		}
		default:
			return 0;
		}
		pos += ocupa;
	}
	return 1;
}

/* ---- lo devuelto: de un objeto de ACPICA a la lista ---- */
/* lo que ocupa (0: no se sabe poner); si d no es NULL, lo escribe */
static unsigned a_lista(const ACPI_OBJECT *o, unsigned char *d, int hondo)
{
	unsigned l, i;

	switch (o->Type) {
	case ACPI_TYPE_INTEGER:
		if (d) {
			d[0] = 0; d[1] = 0; d[2] = 4; d[3] = 0;
			pon32(d + 4, (unsigned)o->Integer.Value);
		}
		return 8;
	case ACPI_TYPE_STRING:
		l = o->String.Length + 1;
		if (l > 0xFFFF)
			return 0;
		if (d) {
			d[0] = 1; d[1] = 0; d[2] = (unsigned char)l; d[3] = (unsigned char)(l >> 8);
			pon32(d + 4, 0);
			copia(d + 4, o->String.Pointer, l - 1);
			d[4 + l - 1] = 0;
		}
		return l + 4 < 8 ? 8 : l + 4;
	case ACPI_TYPE_BUFFER:
		l = o->Buffer.Length;
		if (l > 0xFFFF)
			return 0;
		if (d) {
			d[0] = 2; d[1] = 0; d[2] = (unsigned char)l; d[3] = (unsigned char)(l >> 8);
			pon32(d + 4, 0);
			copia(d + 4, o->Buffer.Pointer, l);
		}
		return l + 4 < 8 ? 8 : l + 4;
	case ACPI_TYPE_PACKAGE:
		if (hondo >= HONDO)
			return 0;
		l = 0;
		for (i = 0; i < o->Package.Count; i++) {
			unsigned u = a_lista(&o->Package.Elements[i], d ? d + 4 + l : NULL, hondo + 1);

			if (!u)
				return 0;
			l += u;
			if (l > 0xFFFF)
				return 0;
		}
		if (d) {
			d[0] = 3; d[1] = 0; d[2] = (unsigned char)l; d[3] = (unsigned char)(l >> 8);
			if (l < 4)
				pon32(d + 4, 0);
		}
		return l + 4 < 8 ? 8 : l + 4;
	default:
		/* (una referencia, un aparato...: Windows da un entero 0; aquí igual) */
		if (d) {
			d[0] = 0; d[1] = 0; d[2] = 4; d[3] = 0;
			pon32(d + 4, 0);
		}
		return 8;
	}
}

static int se_deja(const char *m)
{
	unsigned i, k;

	for (i = 0; i < sizeof dejados / sizeof dejados[0]; i++) {
		for (k = 0; k < 4 && dejados[i][k] == m[k]; k++)
			;
		if (k == 4)
			return 1;
	}
	return 0;
}

static void metodo(struct wa_pedido *p, unsigned cabe, ACPI_HANDLE ap)
{
	unsigned char *d = (unsigned char *)(p + 1);
	ACPI_OBJECT args[7];
	ACPI_OBJECT_LIST lista = { 0, args };
	ACPI_BUFFER r = { ACPI_ALLOCATE_BUFFER, NULL };
	ACPI_HANDLE dest, h;
	ACPI_STATUS s;
	char m[5];

	copia(m, p->metodo, 4);
	m[4] = 0;
	if (!se_deja(m)) {
		p->estado = WA_NO_SE_DEJA;
		return;
	}
	dest = destino(p, ap);
	if (!dest || ACPI_FAILURE(AcpiGetHandle(dest, m, &h))) {
		p->estado = WA_NO_ESTA;
		return;
	}
	n_obj = 0;
	crudo = (m[0] == '_' && m[1] == 'D' && m[2] == 'S' && m[3] == 'M' && p->n_args == 4) ? 3 : -1;
	if (p->n_args > 7 || p->n_ent > cabe - sizeof *p || !a_objetos(d, p->n_ent, p->n_args, args, 0)) {
		p->estado = WA_MAL;
		return;
	}
	lista.Count = p->n_args;
	s = AcpiEvaluateObject(dest, m, &lista, &r);
	AcpiOsWaitEventsComplete();
	if (ACPI_FAILURE(s)) {
		p->estado = WA_FALLO;
		p->cuenta = s;
		return;
	}
	p->estado = WA_BIEN;
	if (r.Pointer && r.Length) {
		unsigned u = a_lista(r.Pointer, NULL, 0);

		if (!u) {
			p->estado = WA_FALLO;
			p->cuenta = AE_TYPE;
		} else if (u > cabe - sizeof *p) {
			p->estado = WA_NO_CABE;
			p->n_sal = u;
		} else {
			a_lista(r.Pointer, d, 0);
			p->n_sal = u;
			p->cuenta = 1;
		}
		AcpiOsFree(r.Pointer);
	}
}

/* ---- los hijos ---- */
struct lista_hijos {
	struct wa_pedido *p;
	unsigned cabe, pos;
	char filtro[4];
	int con_filtro;
};

static void apunta(struct lista_hijos *l, ACPI_HANDLE h)
{
	char nombre[160];
	ACPI_BUFFER n = { sizeof nombre, nombre };
	ACPI_HANDLE dentro;
	unsigned largo, marcas;
	unsigned char *d = (unsigned char *)(l->p + 1);

	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &n)))
		return;
	for (largo = 0; largo < sizeof nombre - 1 && nombre[largo]; largo++)
		;
	largo++;
	marcas = ACPI_SUCCESS(AcpiGetNextObject(ACPI_TYPE_ANY, h, NULL, &dentro)) ? 1 : 0;
	if (l->pos + 8 + largo <= l->cabe) {
		pon32(d + l->pos, marcas);
		pon32(d + l->pos + 4, largo);
		copia(d + l->pos + 8, nombre, largo - 1);
		d[l->pos + 8 + largo - 1] = 0;
	}
	l->pos += 8 + largo;
	l->p->cuenta++;
}

static ACPI_STATUS hijo_listado(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	struct lista_hijos *l = ctx;

	/* Sin filtro: TODOS los objetos con nombre de dentro (aparatos, métodos, nombres...), no solo los aparatos. Es
	 * lo que hace Windows aunque su documentación diga «child devices»: el driver de NVIDIA reserva sitio para
	 * (cuántos - 1) hijos y se queda con los que llevan la marca «tiene cosas dentro» (los aparatos de las salidas,
	 * a los que luego pide _ADR); si solo se le da el propio aparato (una tarjeta de portátil sin salidas, como la
	 * del Asus GL553V: dentro de PEGP solo hay métodos), pide 0 octetos, no se los da ni a sí mismo y deja
	 * StartDevice con C000009A. */
	if (l->con_filtro) {
		char seg[8];
		ACPI_BUFFER n = { sizeof seg, seg };

		if (ACPI_FAILURE(AcpiGetName(h, ACPI_SINGLE_NAME, &n)) || seg[0] != l->filtro[0] || seg[1] != l->filtro[1] ||
		    seg[2] != l->filtro[2] || seg[3] != l->filtro[3])
			return AE_OK;
	}
	apunta(l, h);
	return AE_OK;
}

static void hijos(struct wa_pedido *p, unsigned cabe, ACPI_HANDLE ap)
{
	struct lista_hijos l = { p, cabe - sizeof *p, 0, { 0 }, 0 };
	ACPI_HANDLE dest = destino(p, ap);

	if (!dest) {
		p->estado = WA_NO_ESTA;
		return;
	}
	if (p->marcas & WA_H_FILTRO) {
		l.con_filtro = 1;
		copia(l.filtro, p->metodo, 4);
	} else
		apunta(&l, dest);	/* el primero, él mismo (como Windows) */
	AcpiWalkNamespace(ACPI_TYPE_ANY, dest, (p->marcas & WA_H_TODOS) ? 8 : 1, hijo_listado, NULL, &l, NULL);
	p->n_sal = l.pos;
	p->estado = l.pos > l.cabe ? WA_NO_CABE : WA_BIEN;
}

long wddm_acpi(struct wa_pedido *p, unsigned cabe)
{
	ACPI_HANDLE ap;

	if (!p || cabe < sizeof *p)
		return -1;
	p->estado = WA_MAL;
	p->n_sal = 0;
	p->cuenta = 0;
	ap = aparato(p);
	if (!ap) {
		p->estado = WA_SIN_APARATO;
		return 0;
	}
	switch (p->que) {
	case WA_INFO: {
		ACPI_BUFFER n = { cabe - sizeof *p, p + 1 };

		if (ACPI_SUCCESS(AcpiGetName(ap, ACPI_FULL_PATHNAME, &n))) {
			const char *t = (const char *)(p + 1);
			unsigned i;

			for (i = 0; i < cabe - sizeof *p && t[i]; i++)
				;
			p->n_sal = i + 1;
			p->estado = WA_BIEN;
		} else
			p->estado = WA_NO_CABE;
		break;
	}
	case WA_METODO:
		metodo(p, cabe, ap);
		break;
	case WA_HIJOS:
		hijos(p, cabe, ap);
		break;
	}
	return 0;
}
