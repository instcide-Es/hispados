/* tailscale/prueba_control.c - (0.8.30) control.c tal cual, en Linux, con el
 * servidor de control de mentira dentro (el arnés de Claude 1 del 16/12/2026,
 * ~/auditorias/tmp/sinsigno3/ts/t.c): los frames de HTTP/2 que manda un
 * servidor de control hostil. Lo hace y lo corre prueba_control.sh; dice
 * «bien: ...» o «mal: ...» por cada caso.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "control.c"
extern int printf(const char *, ...);
extern void *calloc(unsigned long, unsigned long);
extern void exit(int);
static u32 reloj, esperas;
static int da_101;
static const char r101[] = "HTTP/1.1 101 Switching Protocols\r\n\r\n";
u32 __wrap_h_tics(void) { return reloj; }
u32 __wrap_h_recibir(u32 s, void *d, u32 cabe, u32 espera)
{
	if (da_101) {
		da_101 = 0;
		memcpy(d, r101, sizeof r101 - 1);
		return sizeof r101 - 1;
	}
	reloj += espera ? espera : 1;
	if (++esperas > 200000) {
		printf("mal: RS-2: tras el 101, %u esperas (%u s de reloj) y ts_conecta sigue sin volver: sin plazo\n", esperas, reloj / 100);
		exit(0);
	}
	return TIEMPO;
}
u32 __wrap_h_enviar(u32 s, const void *d, u32 n) { return n; }
u32 __wrap_h_resolver(const char *n, u32 *ip) { *ip = 1; return 0; }
u32 __wrap_h_conectar(u32 a, u32 b, u32 c) { return 5; }
u32 __wrap_h_conectar_seguro(const char *h, u32 a, u32 b, u32 c) { return 5; }
void __wrap_h_cerrar_red(u32 s) {}
void __wrap_h_azar(void *d, u32 n) { memset(d, 7, n); }
void __wrap_h_apunta(const char *f, ...) {}
const char *__wrap_h_texto_error_red(u32 e) { return "x"; }
u32 sc(u32 a, u32 b, u32 c, u32 d) { return 0; }
/* (formatear, el de la libc de Linux: el de tls/libc.c chocaría con ella) */
#include <stdarg.h>
extern int vsnprintf(char *, unsigned long, const char *, va_list);
int vformatear(char *d, int cabe, const char *p, va_list va) { return vsnprintf(d, cabe, p, va); }
int formatear(char *d, int cabe, const char *p, ...) { va_list va; int n; va_start(va, p); n = vsnprintf(d, cabe, p, va); va_end(va); return n; }
char ts_servidor[200];
u8 ts_maquina[32], ts_maquina_pub[32], ts_nodo[32], ts_nodo_pub[32], ts_disco[32], ts_disco_pub[32], ts_control_pub[32];

/* un frame en claro: largo, tipo, banderas, flujo 1 y lo de dentro */
static void pon_frame(u32 l, u8 tipo, u8 band, const u8 *d, u32 n)
{
	memset(claro, 0, 64);
	claro[0] = l >> 16; claro[1] = l >> 8; claro[2] = l; claro[3] = tipo; claro[4] = band; claro[8] = 1;
	memcpy(claro + 9, d, n);
	n_claro = 9 + n;
	conectado = 1; temprano = 0; flujo = 1; codigo_flujo = 0;
}

int main(void)
{
	int r;
	u8 d[32];
	h_hz = 100;
	cabe_cuerpo = 1 << 20;
	cuerpo = calloc(1, cabe_cuerpo);
	/* U1: DATA con relleno (banderas 8) cuyo largo de relleno pasa de lo que hay */
	memset(d, 'x', sizeof d); d[0] = 200;
	pon_frame(10, H2_DATA, 8, d, 10); estado_flujo = 2; n_cuerpo = 300;
	r = frames();
	if (r < 0 && !conectado && n_cuerpo == 300) printf("bien: U1: DATA de 10 octetos con un relleno de 200: se desconecta (antes, «l - 1 - p[0]» daba la vuelta y se copiaban casi 4 GB)\n");
	else printf("mal: U1: DATA con relleno imposible: frames %d, conectado %d, cuerpo %u\n", r, conectado, n_cuerpo);
	/* U1: un DATA bueno con relleno sigue entrando */
	memset(d, 'y', sizeof d); d[0] = 3;
	pon_frame(12, H2_DATA, 8, d, 12); estado_flujo = 2; n_cuerpo = 0;
	r = frames();
	if (r >= 0 && conectado && n_cuerpo == 8 && cuerpo[0] == 'y') printf("bien: U1: un DATA bueno con 3 de relleno: entran sus 8 octetos\n");
	else printf("mal: U1: DATA bueno con relleno: frames %d, conectado %d, cuerpo %u\n", r, conectado, n_cuerpo);
	/* RS-4: HEADERS de 0 octetos con relleno y prioridad */
	memset(d, 0, sizeof d);
	pon_frame(0, H2_HEADERS, 8 | 0x20 | 4, d, 0); estado_flujo = 1;
	r = frames();
	if (r < 0 && !conectado) printf("bien: RS-4: HEADERS de 0 octetos con relleno y prioridad: se desconecta (antes, «l - i» daba la vuelta)\n");
	else printf("mal: RS-4: HEADERS de 0 octetos: frames %d, conectado %d, código %d\n", r, conectado, codigo_flujo);
	/* RS-4: un PING que no mide 8 */
	pon_frame(3, H2_PING, 0, d, 3); estado_flujo = 2;
	r = frames();
	if (r < 0 && !conectado) printf("bien: RS-4: un PING de 3 octetos: se desconecta (antes se contestaba con 8 de lo que hubiera detrás)\n");
	else printf("mal: RS-4: PING de 3: frames %d, conectado %d\n", r, conectado);
	/* RS-2: tras el 101, el servidor no manda nada más */
	h_copia(ts_servidor, "https://c.prueba", 60);
	da_101 = 1; esperas = 0; reloj = 0;
	r = ts_conecta();
	if (r < 0 && reloj <= 2200) printf("bien: RS-2: tras el 101, nada: ts_conecta lo deja a los %u s (antes esperaba para siempre)\n", reloj / 100);
	else printf("mal: RS-2: ts_conecta da %d a los %u s\n", r, reloj / 100);
	/* RS-3: un frame de más de 16384 (lo que no hemos subido) */
	pon_frame(20000, H2_DATA, 0, d, 0); estado_flujo = 2;
	r = frames();
	if (r < 0 && !conectado) printf("bien: RS-3: un frame que dice medir 20000: se desconecta\n");
	else printf("mal: RS-3: frame de 20000: frames %d, conectado %d\n", r, conectado);
	return 0;
}
