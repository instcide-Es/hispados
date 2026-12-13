/* anfitrion/pp.c - (AUDITORÍA 0.8.26, [9]) el portapapeles de USER32
 * (user32.c: SetClipboardData, GetClipboardData) en Linux, con ASan: un
 * texto de más de 64 K que el núcleo no toma (antes, SetClipboardData daba
 * éxito igual), lo normal en CF_TEXT y CF_UNICODETEXT, y sin memoria.
 * Se incluye user32.c; el núcleo (la llamada 40), de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../user32.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void free(void *);
static int sin_memoria;
void *m_pedir(u32 n) { return sin_memoria || n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
static u32 error_puesto;
void pon_error(u32 e) { error_puesto = e; }
void traza(const char *f, ...) { (void)f; }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }
u16 a_uni(u8 c) { return c; }
u32 pp_cambios_propios;
const u8 t1252_437[128], t437_1252[128];
/* la llamada 40: hasta 64 K */
static char pp[65536];
static u32 pp_n;
u32 sys_portapapeles(u32 que, void *p, u32 n)
{
	if (que == 0) {
		if (n > 65536)
			return E_MAL;
		memcpy(pp, p, n);
		pp_n = n;
		return 0;
	}
	if (que == 2)
		return pp_n;
	if (n > pp_n)
		n = pp_n;
	memcpy(p, pp, n);
	return n;
}

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}

int main(void)
{
	char *g = malloc(70001);
	WCHAR *w = malloc(2 * 70001);
	u32 k;
	const char *r;
	dice(SetClipboardData(1, "hola\r\nadios") != 0, "pp: SetClipboardData(CF_TEXT) lo normal");
	r = GetClipboardData(1);
	dice(r && !strcmp(r, "hola\r\nadios"), "pp: y GetClipboardData lo devuelve con CR LF");
	memset(g, 'x', 70000);
	g[70000] = 0;
	pp_cambios_propios = 0;
	dice(SetClipboardData(1, g) == 0 && error_puesto == 8 && !pp_cambios_propios, "pp: CF_TEXT de 70.000 letras que el núcleo no toma: NULL (antes, éxito)");
	for (k = 0; k < 70000; k++)
		w[k] = 'y';
	w[70000] = 0;
	dice(SetClipboardData(13, w) == 0, "pp: CF_UNICODETEXT de 70.000: NULL");
	r = GetClipboardData(1);
	dice(r && !strcmp(r, "hola\r\nadios"), "pp: ... y lo de antes sigue en el portapapeles");
	sin_memoria = 1;
	dice(SetClipboardData(1, "abc") == 0 && GetClipboardData(1) == 0 && GetClipboardData(13) == 0, "pp: sin memoria: NULL, sin escribir en nulo");
	sin_memoria = 0;
	printf("pp: %d mal\n", mal);
	return mal != 0;
}
