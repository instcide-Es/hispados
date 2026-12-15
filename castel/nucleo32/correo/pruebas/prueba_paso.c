/* prueba_paso.c - (0.8.29) dónde saca Correo los adjuntos que se abren (la
 * carpeta de paso, so_carpeta_paso de correo/so_pentium.c), en el anfitrión:
 * la función se saca de so_pentium.c (sed, en pruebas_correo.sh) a
 * «paso.inc» y se compila aquí con un núcleo de mentira: la unidad del
 * SISTEMA es C:, y hay una memoria USB con la letra X: en la que también se
 * puede escribir.
 * (COMPROBACIÓN 0.8.28 de Claude 1, C4) Con la 0.8.28 se probaba primero
 * «X:\CORREO.TMP» con la letra fija: si una memoria USB recibía la X:, los
 * adjuntos acababan en ella. Y con usuarios, en la raíz del sistema (los
 * leía cualquiera). Ahora: sin usuarios, C:\CORREO.TMP; con usuarios, la
 * carpeta TEMP del suyo; y si no se puede, ninguna (se falla cerrado).
 * Dice «BIEN ...» o «MAL ...» por cada cosa, y acaba con 1 si algo está mal.
 *   gcc -m32 -I<carpeta de paso.inc> prueba_paso.c -o prueba_paso
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

typedef uint32_t u32;
typedef uint8_t u8;
#define RUTA 260
#define SC_USUARIOS 200
#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFF0u)

static int usuarios;			/* cuántas cuentas hay */
static int falla_usuario;		/* su carpeta no se puede hacer */
static char hechas[16][RUTA];
static int n_hechas;

static u32 sc(u32 n, u32 a, u32 b, u32 c)
{
	if (n == SC_USUARIOS && a == 0)
		return (u32)usuarios;
	if (n == SC_USUARIOS && a == 4) {		/* la carpeta del que corre Correo */
		static const char t[] = "\\USUARIOS\\ANA";
		if (c < sizeof t)
			return 0xFFFFFFF5u;
		memcpy((char *)b, t, sizeof t);
		return (u32)(sizeof t - 1);
	}
	return 0xFFFFFFF1u;
}
static char hl_letra_sistema(void) { return 'C'; }
static void de437(const char *t, char *d, u32 cabe) { snprintf(d, cabe, "%s", t); }
/* hacer una carpeta: C: (el sistema) y X: (la memoria) se dejan escribir */
static int so_haz_carpeta(const char *r)
{
	if (r[0] != 'C' && r[0] != 'X')
		return -1;
	if (falla_usuario && strstr(r, "\\USUARIOS\\"))
		return -1;
	if (n_hechas < 16)
		snprintf(hechas[n_hechas++], RUTA, "%s", r);
	return 0;
}

#include "paso.inc"

static int malos;
static void mira(const char *que, int bien, const char *sale)
{
	printf("%s %s: %s\n", bien ? "BIEN" : "MAL", que, sale);
	malos += !bien;
}

int main(void)
{
	char d[RUTA];
	int r, k, en_x;

	(void)hl_letra_sistema;
	(void)de437;
	usuarios = 0;
	r = so_carpeta_paso(d, sizeof d);
	mira("sin usuarios, en la raíz del SISTEMA (C:), no en la memoria X:", r == 0 && !strcmp(d, "C:\\CORREO.TMP"), d);
	usuarios = 2;
	n_hechas = 0;
	r = so_carpeta_paso(d, sizeof d);
	mira("con usuarios, en la carpeta TEMP del suyo, en el sistema", r == 0 && !strcmp(d, "C:\\USUARIOS\\ANA\\TEMP\\CORREO.TMP"), d);
	falla_usuario = 1;
	n_hechas = 0;
	r = so_carpeta_paso(d, sizeof d);
	for (k = en_x = 0; k < n_hechas; k++)
		en_x |= hechas[k][0] != 'C' || !strncmp(hechas[k], "C:\\CORREO", 9);
	mira("con usuarios y sin poder hacer la suya: ninguna (ni la raíz, de todos, ni la memoria)", r != 0 && !en_x, d);
	return malos != 0;
}
