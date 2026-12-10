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
	/* (las gamas de antes) las cifras del número: 0 o 4, «2026-0001»; las
	 * series que vienen de Facturas de Hispa-386 llevan 3 («2026-001») y
	 * siguen con las suyas: no se renumera nada */
	int cifras;
	/* (las gamas de antes) una serie HISTÓRICA: las facturas que en Hispa-386
	 * llevaban un número puesto a mano (sin serie, o repetido). Se conservan
	 * tal cual, con su número de entonces; no admite facturas nuevas y no se
	 * le piden números correlativos */
	int historica;
} fa_serie;

typedef struct {
	char desc[200];
	long long cant;		/* milésimas */
	fa_cent precio;		/* el de una, sin IVA */
	int dto;		/* centésimas de % */
	int iva;		/* centésimas de % */
	char exento[120];	/* (IVA 0) el porqué: «Exenta por el art. 20.Uno.9.º LIVA» */
} fa_linea;

/* (auditoría 06/12/2026) el estado de una factura (RD 1619/2012, art. 6):
 * nace en BORRADOR (sin número: numero vacío y num 0; se cambia y se quita
 * libremente); al EMITIRLA (fa_emite) se le pone el número, el siguiente
 * de su serie, y desde entonces no se cambia ni se quita: solo su cobro
 * (cobrada, cobro). Se corrige con una rectificativa. En el archivo,
 * «estado=borrador» o «estado=emitida»; sin estado (un .FAC de antes), emitida */
typedef struct {
	int emitida;		/* 0 borrador, 1 emitida */
	char numero[40];	/* «2026-0001» (el borrador, vacío) */
	int serie, num;
	/* (auditoría 06/12/2026) la fecha de EXPEDICIÓN: la del día en que se
	 * emite (fa_emite la pone; no se escribe a mano). En el borrador, la del
	 * día en que se hizo (provisional) */
	char fecha[11];		/* «2026-11-22» */
	/* (auditoría 06/12/2026) la fecha de la OPERACIÓN (art. 6.1.n): vacía, la
	 * misma que la de expedición; si no, anterior o igual, nunca posterior */
	char operacion[11];
	int cliente;		/* el id (los datos, copiados abajo: lo emitido no cambia) */
	char c_nombre[160], c_nif[24], c_direccion[200], c_poblacion[160];
	int recargo;		/* con recargo de equivalencia */
	int irpf;
	char rectifica[40];	/* (rectificativa) el número de la original */
	char motivo[200];
	int cobrada;
	char cobro[11];
	char pago[120];
	char nota[260];		/* (sale en el PDF: de una emitida, tampoco se cambia) */
	/* (las gamas de antes) los precios de las líneas llevan el IVA dentro
	 * (Facturas de Hispa-386: «la luz, 65,70»): la suma de los importes es lo
	 * que se paga; la base es la suma entre (1 + tipo), y la cuota, el resto.
	 * Así sus importes salen al céntimo como en el programa de entonces */
	int iva_incluido;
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
	/* (las gamas de antes) las facturas RECIBIDAS (los gastos: la luz, el
	 * taller...) de Facturas de Hispa-386: no son de ninguna serie; su
	 * «numero» es el que les puso quien las mandó, «c_nombre»... el
	 * proveedor, «cobrada» que está pagada. Van aparte de las emitidas: ni
	 * se numeran ni se emiten ni salen en el libro de emitidas */
	fa_factura *r;
	int nr;
} fa_libro;

#define FA_TRAMOS 8
typedef struct {
	int iva, rrec;		/* el tipo y el del recargo (centésimas) */
	fa_cent base, cuota, recargo;
} fa_tramo;

/* (auditoría 06/12/2026) los topes de una línea, para que las cuentas no se
 * salgan de 64 bits: hasta 10 millones de unidades (en milésimas), precios
 * de hasta 1.000 millones de euros (en céntimos) y el descuento de 0 a
 * 100 %; y la base, hasta 10^17 céntimos */
#define FA_CANT_MAX 10000000000LL
#define FA_PRECIO_MAX 100000000000LL
#define FA_BASE_MAX 100000000000000000LL
typedef struct {
	fa_cent base;
	fa_tramo t[FA_TRAMOS];
	int nt;
	fa_cent iva, recargo, irpf, total;
	int mal;	/* 1: una línea fuera de los topes (cuenta 0) o la base
			 * pasa del suyo; 2: más de FA_TRAMOS tipos de IVA (la
			 * cuota no sería la buena). Una así no se emite */
} fa_totales;

/* ---- el libro ---- */
void fa_libro_nuevo(fa_libro *b, int ano);	/* vacío, con las series «AÑO-» y «RAÑO-» */
void fa_libro_suelta(fa_libro *b);
/* el archivo: a texto (en *t, de malloc; da el largo) y de texto (0 si va
 * bien; en *error, por qué). (auditoría 06/12/2026) fa_lee no abre (y no
 * arregla a ciegas) un libro con dos series del mismo prefijo, una factura
 * de una serie que no está, una emitida cuyo número no casa con el prefijo
 * y el num de su serie, dos emitidas con el mismo número, un borrador con
 * número o una emitida con la fecha de la operación posterior a la suya.
 * (auditoría 06/12/2026) se escribe «HISPA-FACTURAS 2»; se leen la 1 (sin
 * estado: emitida; sin fecha de operación: la misma) y la 2; una más nueva
 * (3, 4...) no se abre */
#define FA_VERSION 2
/* (las gamas de antes) la versión 3 es la 2 con lo que traen los libros de
 * Facturas de Hispa-386: series con otras cifras o históricas, facturas con
 * el IVA incluido y las recibidas. Solo se escribe «3» si el libro lleva
 * algo de eso (un programa de antes, que no lo entendería, no lo abre); si
 * no, se sigue escribiendo «2» */
#define FA_VERSION_MAX 3
/* el número de la factura «num» de la serie: su prefijo y sus cifras */
void fa_numero_de(const fa_libro *b, int serie, int num, char *d, u32 cabe);
/* una factura recibida más (vacía); NULL si no hay memoria */
fa_factura *fa_recibida_nueva(fa_libro *b);
/* las recibidas, en CSV (con «;» y la coma decimal; del año, o todas con 0) */
u32 fa_csv_recibidas(const fa_libro *b, int ano, char **t);
u32 fa_escribe(const fa_libro *b, char **t);
int fa_lee(fa_libro *b, const char *t, u32 n, const char **error);
int fa_lee_archivo(fa_libro *b, const char *ruta, const char **error);

/* ---- el archivo de Facturas de Hispa-386 y Hispa-486 (FACTURAS.DAT:
 * facturas_386.c) ---- */
int fa_es_386(const u8 *d, u32 n);
/* lo lee en un libro nuevo: nada se pierde ni se renumera (cada emitida, con
 * su número y sus importes de entonces; las recibidas, a b->r). «ano», el de
 * hoy (para la serie de los borradores y de las nuevas). En «resumen», lo
 * que traía («12 emitidas, 1 borradores y 7 recibidas»). 0 si va bien */
int fa_lee_386(fa_libro *b, const u8 *d, u32 n, int ano, char *resumen, u32 cabe, const char **error);

/* ---- lo de dentro ---- */
fa_cliente *fa_cliente_id(fa_libro *b, int id);
fa_producto *fa_producto_id(fa_libro *b, int id);
int fa_factura_num(const fa_libro *b, const char *numero);	/* el índice (de una emitida), o -1 */
fa_cliente *fa_cliente_nuevo(fa_libro *b);
fa_producto *fa_producto_nuevo(fa_libro *b);
/* (auditoría 06/12/2026) una factura nueva en la serie, en BORRADOR (sin
 * número: se lo pone fa_emite; «fecha», la de hoy, provisional): da su
 * índice (o -1) */
int fa_factura_nueva(fa_libro *b, int serie, const char *fecha, int cliente);
/* (auditoría 06/12/2026) emitir el borrador i HOY («hoy», «2026-11-22»: la
 * fecha de expedición es la del día en que se emite): le pone esa fecha y
 * el número siguiente de las emitidas de su serie (sin huecos) y lo deja
 * fijo. No se emite (da -1 y en *por, por qué, en español llano) si ya está
 * emitida, si no tiene líneas, si hoy es anterior a la fecha de la última
 * emitida de la serie (el reloj atrasado), si la fecha de la operación es
 * posterior a hoy, o si es una rectificativa sin la original emitida o sin
 * motivo. 0 si va bien */
int fa_emite(fa_libro *b, int i, const char *hoy, const char **por);
/* el número que le tocaría al emitir en la serie (num: 1, 2...) y la última
 * emitida de la serie (su índice, o -1) */
int fa_siguiente(const fa_libro *b, int serie);
int fa_ultima_emitida(const fa_libro *b, int serie);
/* ¿se puede cambiar? (solo los borradores; de una emitida, solo el cobro) */
#define fa_editable(f) (!(f)->emitida)
/* (auditoría 06/12/2026) la rectificativa de la factura i, que tiene que
 * estar emitida: un BORRADOR en la serie rectificativa «R» + la de la
 * original (o la primera rectificativa; si no hay, se crea), que la cita
 * (rectifica) con su motivo; con las líneas en negativo (anula el total:
 * se cambian si solo se rectifica una parte). Da su índice, o -1 */
int fa_rectificativa(fa_libro *b, int i, const char *fecha, const char *motivo);
/* (auditoría 06/12/2026) quitar la factura i: solo un borrador (no tiene
 * número: no deja hueco). Una emitida no se quita nunca (-1) */
int fa_factura_quita(fa_libro *b, int i);
fa_linea *fa_linea_nueva(fa_factura *f);	/* (NULL si está emitida) */
void fa_linea_quita(fa_factura *f, int k);	/* (nada si está emitida) */
/* los datos del cliente, copiados a la factura (nada si está emitida) */
void fa_factura_cliente(fa_libro *b, fa_factura *f, int cliente);
/* ¿la numeración de las emitidas de cada serie es correlativa, sin huecos,
 * y las fechas van en orden? 0 si todo bien; si no, en d lo que pasa */
int fa_comprueba(const fa_libro *b, char *d, u32 cabe);

/* ---- las cuentas ---- */
/* a × b × c / den, redondeado y exacto (sin __int128: vale en 32 bits) */
fa_cent fa_muldiv(long long a, long long b, long long c, long long den);
int fa_linea_cabe(const fa_linea *l);	/* (auditoría 06/12/2026) dentro de los topes */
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
 * decimal; del año, o todas con 0; solo las emitidas) ---- */
u32 fa_csv(const fa_libro *b, int ano, char **t);
/* un texto de un CSV (con «;»): entre comillas si hace falta y, si empieza
 * por = + - @ (o un tabulador o un retorno), con un apóstrofo delante: así la
 * hoja de cálculo no lo toma por una fórmula */
void fa_csv_campo(bufer *b, const char *s);

/* ---- el PDF de una factura (facturas_pdf.c): 0 si va bien. (auditoría
 * 06/12/2026) el de un borrador lleva en cada página, bien visible,
 * «BORRADOR — sin validez como factura» ---- */
int fa_pdf(const fa_libro *b, int i, bufer *sal);

#endif
