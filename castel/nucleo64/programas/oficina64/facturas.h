/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/facturas.h - Facturas de la Oficina 64: el
 * libro de facturas (la empresa, los clientes, los productos, las series y
 * las facturas), sus cuentas (en céntimos, sin coma flotante), el archivo
 * .FAC (texto UTF-8, legible: «clave=valor» por secciones), el NIF, el CSV
 * del libro de facturas emitidas y el PDF de una factura.
 *
 * Las cantidades: los importes en céntimos (fa_cent); las cantidades de las
 * líneas en milésimas (1,5 kg = 1500); los porcentajes (IVA, descuento,
 * IRPF, recargo) en centésimas (21 % = 2100). Redondeo de los céntimos: el
 * medio, hacia fuera (0,005 → 0,01; −0,005 → −0,01).
 */
#ifndef FACTURAS_H
#define FACTURAS_H
#include "so.h"
#include "texto.h"

typedef long long fa_cent;

typedef struct {
	char nombre[160], nif[24], direccion[200], poblacion[160], telefono[40], correo[120];
	char iban[48], pago[120], pie[260], logo[600];
	int irpf;		/* la retención de serie (centésimas; 0 sin) */
} fa_empresa;

typedef struct {
	int id;
	char nombre[160], nif[24], direccion[200], poblacion[160], correo[120];
	int recargo;		/* en recargo de equivalencia */
} fa_cliente;

typedef struct {
	int id;
	char nombre[200];
	fa_cent precio;		/* sin IVA */
	int iva;
} fa_producto;

#define FA_SERIES 16
typedef struct {
	char prefijo[24];	/* «2026-», «R2026-» */
	char nombre[80];
	int rectificativa;
} fa_serie;

typedef struct {
	char desc[200];
	long long cant;		/* milésimas */
	fa_cent precio;		/* el de una, sin IVA */
	int dto;		/* centésimas de % */
	int iva;		/* centésimas de % */
	char exento[120];	/* (IVA 0) el porqué: «Exenta por el art. 20.Uno.9.º LIVA» */
} fa_linea;

typedef struct {
	char numero[40];	/* «2026-0001» */
	int serie, num;
	char fecha[11];		/* «2026-11-22» */
	int cliente;		/* el id (los datos, copiados abajo: lo emitido no cambia) */
	char c_nombre[160], c_nif[24], c_direccion[200], c_poblacion[160];
	int recargo;		/* con recargo de equivalencia */
	int irpf;
	char rectifica[40];	/* (rectificativa) el número de la original */
	char motivo[200];
	int cobrada;
	char cobro[11];
	char pago[120];
	char nota[260];
	fa_linea *l;
	int nl;
} fa_factura;

typedef struct {
	fa_empresa e;
	fa_cliente *c;
	int nc;
	fa_producto *p;
	int np;
	fa_serie s[FA_SERIES];
	int ns;
	fa_factura *f;
	int nf;
} fa_libro;

#define FA_TRAMOS 8
typedef struct {
	int iva, rrec;		/* el tipo y el del recargo (centésimas) */
	fa_cent base, cuota, recargo;
} fa_tramo;

typedef struct {
	fa_cent base;
	fa_tramo t[FA_TRAMOS];
	int nt;
	fa_cent iva, recargo, irpf, total;
} fa_totales;

/* ---- el libro ---- */
void fa_libro_nuevo(fa_libro *b, int ano);	/* vacío, con las series «AÑO-» y «RAÑO-» */
void fa_libro_suelta(fa_libro *b);
/* el archivo: a texto (en *t, de malloc; da el largo) y de texto (0 si va
 * bien; en *error, por qué) */
u32 fa_escribe(const fa_libro *b, char **t);
int fa_lee(fa_libro *b, const char *t, u32 n, const char **error);
int fa_lee_archivo(fa_libro *b, const char *ruta, const char **error);

/* ---- lo de dentro ---- */
fa_cliente *fa_cliente_id(fa_libro *b, int id);
fa_producto *fa_producto_id(fa_libro *b, int id);
int fa_factura_num(const fa_libro *b, const char *numero);	/* el índice, o -1 */
fa_cliente *fa_cliente_nuevo(fa_libro *b);
fa_producto *fa_producto_nuevo(fa_libro *b);
/* una factura nueva en la serie, la siguiente de su numeración (sin huecos):
 * da su índice (o -1). Si la fecha es anterior a la de la última de la
 * serie, *aviso lo dice (no se impide: se avisa) */
int fa_factura_nueva(fa_libro *b, int serie, const char *fecha, int cliente, const char **aviso);
/* la rectificativa de la factura i (en la primera serie rectificativa;
 * si no hay, se crea «R» + la de la original): con las líneas en negativo */
int fa_rectificativa(fa_libro *b, int i, const char *fecha, const char *motivo);
/* quitar la factura i: solo la última de su serie (si no, quedaría un
 * hueco). 0 si se ha quitado */
int fa_factura_quita(fa_libro *b, int i);
fa_linea *fa_linea_nueva(fa_factura *f);
void fa_linea_quita(fa_factura *f, int k);
/* los datos del cliente, copiados a la factura */
void fa_factura_cliente(fa_libro *b, fa_factura *f, int cliente);
/* ¿la numeración de cada serie es correlativa, sin huecos, y las fechas
 * van en orden? 0 si todo bien; si no, en d lo que pasa */
int fa_comprueba(const fa_libro *b, char *d, u32 cabe);

/* ---- las cuentas ---- */
fa_cent fa_redondea(__int128 num, __int128 den);
fa_cent fa_linea_importe(const fa_linea *l);
int fa_recargo_de(int iva);	/* el recargo de equivalencia de un tipo de IVA */
void fa_totales_de(const fa_factura *f, fa_totales *t);
/* «1.234,56» (con los puntos de los millares si «miles»); en d */
void fa_importe(fa_cent c, char *d, u32 cabe, int miles);
/* «21», «5,2», «1,5» (centésimas, sin ceros de más) */
void fa_pct(int c, char *d, u32 cabe);
/* «1,5» (milésimas) */
void fa_cant(long long m, char *d, u32 cabe);
/* lo escrito a centésimas / milésimas («1.234,5» «12,50 €» «21 %»); 0 si vale */
int fa_lee_importe(const char *s, fa_cent *c);
int fa_lee_pct(const char *s, int *c);
int fa_lee_cant(const char *s, long long *m);
/* «22/11/2026» ↔ «2026-11-22»; 0 si la fecha vale */
int fa_fecha_lee(const char *s, char *iso);
void fa_fecha_txt(const char *iso, char *d, u32 cabe);

/* ---- el NIF ---- */
/* 0 si vale (DNI, NIE o CIF, con su letra o su dígito de control); si
 * no, en *por, qué le pasa. Con «ES» delante también vale */
int fa_nif_valido(const char *nif, const char **por);

/* ---- el libro de facturas emitidas, en CSV (con «;» y la coma
 * decimal; del año, o todas con 0) ---- */
u32 fa_csv(const fa_libro *b, int ano, char **t);

/* ---- el PDF de una factura (facturas_pdf.c): 0 si va bien ---- */
int fa_pdf(const fa_libro *b, int i, bufer *sal);

#endif
