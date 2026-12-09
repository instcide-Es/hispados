/* retro.h - la oficina de la familia Hispa: lo de las gamas de antes.
 *
 * Cada gama abre los documentos de todas las anteriores (Hispa-8086 →
 * Hispa-386 → Hispa-486 → Hispa-Pentium → Hispa-64): aquí está lo que
 * comparten los lectores de esos formatos viejos, una sola vez para
 * Hispa-Pentium y para Hispa-64 (los mismos fuentes):
 *   - conocer un formato viejo por lo de dentro (su firma), no por la
 *     extensión, y decir su nombre para los mensajes;
 *   - las letras de entonces: la página 858 (Pluma de Hispa-8086) a
 *     Unicode (la 437 está en texto.h: de437);
 *   - los colores de Hispa Ventanas (los 16 suyos, el cubo de 6x6x6 y los
 *     grises) y los tipos y cuerpos de letra de la oficina de Hispa-386;
 *   - leer números de 16 y 32 bits sin salirse del archivo.
 * Los lectores, cada uno con su programa: pluma/f_plu86.c (.PLU de 8086),
 * cuentas/f_cta.c (.CTA y .DIF de 8086), y con la oficina 2/Oficina 64,
 * lamina_386.c (.PRE y .PUB), datos_bdd.c (.BDD) y facturas_386.c
 * (FACTURAS.DAT). Se lee sin fiarse: con topes, y un archivo cortado o
 * malformado da un error en español, nunca un cuelgue.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_RETRO_H
#define OFI_RETRO_H
#include "so.h"

enum {
	RETRO_NADA,
	RETRO_PLU86,	/* Pluma de Hispa-8086: «PLUMA86», 26 */
	RETRO_PLU386,	/* Pluma de Hispa-386/486: «PLUMA1», 26 */
	RETRO_CTA86,	/* Cuentas de Hispa-8086: «HCTA» */
	RETRO_DIF,	/* el DIF de VisiCalc (Cuentas de Hispa-8086 lo escribe) */
	RETRO_HOJ386,	/* Cuentas de Hispa-386/486: «HOJA » */
	RETRO_PRE386,	/* Presentaciones de Hispa-386/486: «PRESENT», 26 */
	RETRO_PUB386,	/* Publicaciones de Hispa-386/486: «PUBLICA», 26 */
	RETRO_BDD386,	/* Datos de Hispa-386/486: «HBDD» */
	RETRO_FAC386,	/* Facturas de Hispa-386/486 (FACTURAS.DAT): «HFAC» */
	RETRO_N
};

/* qué formato viejo es (por su firma); RETRO_NADA si ninguno */
int retro_clase(const u8 *d, u32 n);
/* «una presentación de Hispa-386 (.PRE)»: para los mensajes */
const char *retro_nombre(int clase);
/* la gama de la que viene: «Hispa-8086», «Hispa-386» */
const char *retro_gama(int clase);

/* la página 858 (la 850 con el €) a Unicode */
u32 retro_de858(u8 c);
/* n letras de la 858 (pag = 858) o de la 437 (pag = 437) a UTF-8, acabado
 * en 0; da lo que ocupa. Los códigos de control (menos el 9 y el 10) se
 * quedan fuera */
u32 retro_a_utf8(const u8 *s, u32 n, int pag, char *d, u32 cabe);

/* ¿un texto de DOS (sin ser UTF-8) está en la 858 y no en la 437? Sí, si
 * lleva letras que solo tiene la 858 (Á, Í, Ó, Ú, À, È, Ò, Ï, €...) y
 * ninguna raya de recuadro de las que comparten las dos páginas */
int retro_es_858(const u8 *d, u32 n);

/* un color de la paleta de Hispa Ventanas (0-255), en 0xRRGGBB */
u32 retro_color(u8 indice);
/* el tipo de letra n (0-19) de la oficina de Hispa-386, por su nombre
 * («Hispa», «Roble»...: letras.c sabe con cuál de hoy se pinta) */
const char *retro_tipo(int n);
/* ¿es un tipo que va siempre en negrita? («Roble negra», «Llano negra») */
int retro_tipo_negrita(int n);
/* el cuerpo n (0-5) de aquellos tipos, en puntos: 12, 9, 18, 24, 36, 48 */
int retro_cuerpo(int n);

static inline u32 retro_16(const u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}
static inline u32 retro_32(const u8 *p)
{
	return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

/* una imagen de un octeto por punto (colores de Hispa Ventanas; an x al,
 * por filas) como un .BMP de 24 bits, en memoria (de so_pide: se suelta con so_suelta; en *n lo que
 * mide): así la guarda cualquier programa de hoy. NULL si no hay memoria */
u8 *retro_bmp(const u8 *puntos, int an, int al, u32 *n);

#endif
