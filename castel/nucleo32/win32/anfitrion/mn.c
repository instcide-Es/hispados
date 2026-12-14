/* anfitrion/mn.c - (AUDITORÍA rel-0828, C5) los menús de un recurso (menus.c:
 * LoadMenu, MENU y MENUEX) en Linux, con ASan: un recurso cortado (sin la
 * marca del último y un texto sin acabar, justo al final de sus octetos) y
 * diez mil submenús uno dentro de otro (en un hilo con 128 K de pila).
 * Se incluye menus.c; lo demás, de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../menus.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
void *realloc(void *, unsigned long);
void *m_cambiar(void *p, u32 n) { return realloc(p, n); }
int m_de_monton(const void *p, u32 n) { (void)p; (void)n; return 1; }
void pon_error(u32 e) { (void)e; }
void traza(const char *f, ...) { (void)f; }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }
typedef union { char c[64]; long a; } HILO_ATR;
int pthread_attr_init(HILO_ATR *);
int pthread_attr_setstacksize(HILO_ATR *, unsigned long);
int pthread_create(unsigned long *, HILO_ATR *, void *(*)(void *), void *);
int pthread_join(unsigned long, void **);
/* el recurso: lo que pida LoadMenuA */
static u8 *rec;
static u32 rec_tam;
void *recurso(HMODULE h, const char *tipo, const char *nombre, u32 *tam) { (void)h; (void)tipo; (void)nombre; *tam = rec_tam; return rec; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
static HMENU hondo_r;
static void *hondo_hilo(void *a) { (void)a; hondo_r = LoadMenuA(0, (const char *)1); return 0; }

int main(void)
{
	HMENU m;
	u32 k;
	/* 1. lo normal: «&Archivo» con «Salir» (id 9), el último */
	{
		static const u16 bien[] = { 0, 0, MF_POPUP | 0x80, '&', 'A', 0, 0x80, 9, 'S', 'a', 'l', 'i', 'r', 0 };
		rec = malloc(sizeof bien); memcpy(rec, bien, sizeof bien); rec_tam = sizeof bien;
		m = LoadMenuA(0, (const char *)1);
		/* (menu() no da por buenos los punteros altos del montón de ASan: se mira por dentro) */
		dice(m && ((Menu *)m)->n == 1 && (((Menu *)m)->it[0].fl & MF_POPUP) && !strcmp(((Menu *)m)->it[0].texto, "&A"), "mn: lo normal, el submenú «&A» (con «Salir»)");
		free(rec);
	}
	/* 2. cortado: un elemento sin la marca del último y su texto sin acabar,
	 * pegado al final de los octetos del recurso (ASan: lo de detrás) */
	{
		static const u16 corto[] = { 0, 0, 0, 5, 'X', 'Y', 'Z' };
		rec = malloc(sizeof corto); memcpy(rec, corto, sizeof corto); rec_tam = sizeof corto;
		m = LoadMenuA(0, (const char *)1);
		dice(m != 0, "mn: (C5) un MENU cortado (sin la marca del último y el texto sin acabar): sin leer detrás del recurso");
		free(rec);
	}
	/* 3. MENUEX cortado igual */
	{
		u8 *e = calloc(1, 4 + 16);
		*(u16 *)e = 1; *(u16 *)(e + 2) = 0;
		*(u32 *)(e + 4 + 8) = 7; *(u16 *)(e + 4 + 12) = 0;   /* (sin la marca 0x80) */
		*(u16 *)(e + 4 + 14) = 'Q';                          /* (y el texto sin acabar) */
		rec = e; rec_tam = 4 + 16;
		m = LoadMenuA(0, (const char *)1);
		dice(m != 0, "mn: (C5) un MENUEX cortado: sin leer detrás del recurso");
		free(e);
	}
	/* 4. diez mil submenús uno dentro de otro, en un hilo de 128 K de pila */
	{
		u32 n = 10000;
		u16 *h = calloc(n * 2 + 8, 2);
		h[0] = 0; h[1] = 0;
		for (k = 0; k < n; k++) {
			h[2 + 2 * k] = MF_POPUP | 0x80;
			h[3 + 2 * k] = 0;
		}
		rec = (u8 *)h; rec_tam = (n * 2 + 8) * 2;
		{
			unsigned long t;
			HILO_ATR at;
			pthread_attr_init(&at);
			pthread_attr_setstacksize(&at, 128 * 1024);
			if (!pthread_create(&t, &at, hondo_hilo, 0))
				pthread_join(t, 0);
		}
		dice(hondo_r != 0, "mn: (C5) 10.000 submenús uno dentro de otro (en 128 K de pila): sin caerse (tope de 16)");
		free(h);
	}
	printf("mn: %d mal\n", mal);
	return mal != 0;
}
