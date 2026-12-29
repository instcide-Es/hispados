/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/pruebas/prueba_unidad.c - el Panel Hispa:
 * las piezas, en el anfitrión, con los vectores de las normas:
 *   SHA-1 (FIPS 180-2, apéndice A), HMAC-SHA1 (RFC 2202), base32 (RFC 4648,
 *   sección 10), TOTP (RFC 6238, apéndice B: SHA-1), la ventana y la
 *   repetición; el analizador de HTTP con peticiones malas; las rutas de
 *   Archivos; el crontab; los dominios.
 * Cada prueba: «bien: ...» o «MAL: ...»; al final, «unidad: N bien, M mal». */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "comun.h"

static int bien, mal;
#define MIRA(c, ...) do { if (c) { bien++; } else { mal++; printf("  MAL:  "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void hex(const uint8_t *d, int n, char *s)
{
	int i;
	for (i = 0; i < n; i++)
		sprintf(s + 2 * i, "%02x", d[i]);
}

static int http(const char *t, size_t max)
{
	http_pet p;
	return http_analiza(t, strlen(t), &p, max);
}

int main(void)
{
	uint8_t h[20];
	char s[200];
	int i;
	/* SHA-1 */
	sha1("abc", 3, h);
	hex(h, 20, s);
	MIRA(!strcmp(s, "a9993e364706816aba3e25717850c26c9cd0d89d"), "SHA-1(abc) = %s", s);
	sha1("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, h);
	hex(h, 20, s);
	MIRA(!strcmp(s, "84983e441c3bd26ebaae4aa1f95129e5e54670f1"), "SHA-1(448 bits) = %s", s);
	{
		char *m = malloc(1000000);
		memset(m, 'a', 1000000);
		sha1(m, 1000000, h);
		free(m);
		hex(h, 20, s);
		MIRA(!strcmp(s, "34aa973cd4c4daa4f61eeb2bdbad27316534016f"), "SHA-1(un millón de a) = %s", s);
	}
	/* SHA-256 (FIPS 180-2, apéndice B) */
	{
		uint8_t h2[32];
		char t[80];
		char *m = malloc(1000000);
		sha256("abc", 3, h2);
		hex(h2, 32, t);
		MIRA(!strcmp(t, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), "SHA-256(abc) = %s", t);
		sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, h2);
		hex(h2, 32, t);
		MIRA(!strcmp(t, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"), "SHA-256(448 bits) = %s", t);
		memset(m, 'a', 1000000);
		sha256(m, 1000000, h2);
		free(m);
		hex(h2, 32, t);
		MIRA(!strcmp(t, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"), "SHA-256(un millón de a) = %s", t);
	}
	/* HMAC-SHA1 (RFC 2202: casos 1, 2, 6) */
	{
		uint8_t k[80];
		memset(k, 0x0b, 20);
		hmac_sha1(k, 20, "Hi There", 8, h);
		hex(h, 20, s);
		MIRA(!strcmp(s, "b617318655057264e28bc0b6fb378c8ef146be00"), "HMAC-SHA1 caso 1 = %s", s);
		hmac_sha1((const uint8_t *)"Jefe", 4, "what do ya want for nothing?", 28, h);
		hex(h, 20, s);
		MIRA(!strcmp(s, "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"), "HMAC-SHA1 caso 2 = %s", s);
		memset(k, 0xaa, 80);
		hmac_sha1(k, 80, "Test Using Larger Than Block-Size Key - Hash Key First", 54, h);
		hex(h, 20, s);
		MIRA(!strcmp(s, "aa4ae5e15272d00e95705637ce8a3b55ed402112"), "HMAC-SHA1 caso 6 (clave de 80) = %s", s);
	}
	/* base32 (RFC 4648, sección 10, sin «=») */
	{
		static const char *in[] = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
		static const char *out[] = { "", "MY", "MZXQ", "MZXW6", "MZXW6YQ", "MZXW6YTB", "MZXW6YTBOI" };
		uint8_t d[16];
		int ok = 1;
		for (i = 0; i < 7; i++) {
			base32_cod((const uint8_t *)in[i], strlen(in[i]), s, sizeof s);
			if (strcmp(s, out[i]))
				ok = 0;
			if (base32_dec(out[i], d, sizeof d) != (int)strlen(in[i]) || memcmp(d, in[i], strlen(in[i])))
				ok = 0;
		}
		MIRA(ok, "base32 (RFC 4648)");
		MIRA(base32_dec("mzxw 6ytb-oi", d, sizeof d) == 6 && !memcmp(d, "foobar", 6), "base32 con minúsculas, espacios y «-»");
		MIRA(base32_dec("MZX1", d, sizeof d) < 0, "base32 con un «1»: no");
	}
	/* TOTP (RFC 6238, apéndice B, SHA-1, 8 cifras) */
	{
		static const long long t[] = { 59, 1111111109, 1111111111, 1234567890, 2000000000, 20000000000LL };
		static const unsigned v[] = { 94287082, 7081804, 14050471, 89005924, 69279037, 65353130 };
		const uint8_t *k = (const uint8_t *)"12345678901234567890";
		int ok = 1;
		for (i = 0; i < 6; i++)
			if (totp(k, 20, t[i], 30, 8) != v[i]) {
				ok = 0;
				printf("  (T=%lld: %u, no %u)\n", t[i], totp(k, 20, t[i], 30, 8), v[i]);
			}
		MIRA(ok, "TOTP: los 6 vectores del RFC 6238 (SHA-1)");
		/* la ventana: el de antes, el de ahora y el de después; dos pasos, no; ni repetido */
		{
			int64_t T = 1111111109, c = T / 30;
			char co[8];
			snprintf(co, sizeof co, "%06u", totp(k, 20, T, 30, 6));
			MIRA(totp_comprueba(k, 20, co, T, -1) == c, "TOTP: el de ahora vale");
			MIRA(totp_comprueba(k, 20, co, T, c) < 0, "TOTP: el mismo código otra vez (ya usado), no");
			snprintf(co, sizeof co, "%06u", totp(k, 20, T - 30, 30, 6));
			MIRA(totp_comprueba(k, 20, co, T, -1) == c - 1, "TOTP: el de hace 30 s vale");
			snprintf(co, sizeof co, "%06u", totp(k, 20, T + 30, 30, 6));
			MIRA(totp_comprueba(k, 20, co, T, -1) == c + 1, "TOTP: el de dentro de 30 s vale");
			snprintf(co, sizeof co, "%06u", totp(k, 20, T - 60, 30, 6));
			MIRA(totp_comprueba(k, 20, co, T, -1) < 0, "TOTP: el de hace 60 s, no");
			snprintf(co, sizeof co, "%06u", totp(k, 20, T + 60, 30, 6));
			MIRA(totp_comprueba(k, 20, co, T, -1) < 0, "TOTP: el de dentro de 60 s, no");
			MIRA(totp_comprueba(k, 20, "12345", T, -1) < 0 && totp_comprueba(k, 20, "1234567", T, -1) < 0 && totp_comprueba(k, 20, "12a456", T, -1) < 0,
			     "TOTP: 5 cifras, 7 cifras o una letra, no");
		}
	}
	/* HTTP: lo bueno y lo malo */
	{
		static const struct { const char *t; int r; } C[] = {
			{ "GET / HTTP/1.1\r\nHost: a\r\n\r\n", 0 },
			{ "GET /panel.js?x=1 HTTP/1.1\r\nHost: a\r\nCookie: x=1; __Host-hispa=abc\r\n\r\n", 0 },
			{ "POST /api/entra HTTP/1.1\r\nHost: a\r\nContent-Length: 10\r\n\r\n", 0 },
			{ "GET / HTTP/1.0\r\n\r\n", 0 },
			{ "GET / HTTP/1.1\r\n\r\n", 400 },					/* sin Host */
			{ "POST /api/entra HTTP/1.1\r\nHost: a\r\n\r\n", 411 },			/* sin Content-Length */
			{ "POST /api/x HTTP/1.1\r\nHost: a\r\nContent-Length: 5\r\nContent-Length: 6\r\n\r\n", 400 },	/* dos */
			{ "POST /api/x HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\n\r\n", 501 },
			{ "POST /api/x HTTP/1.1\r\nHost: a\r\nContent-Length: 999999999\r\n\r\n", 413 },
			{ "POST /api/x HTTP/1.1\r\nHost: a\r\nContent-Length: -1\r\n\r\n", 400 },
			{ "POST /api/x HTTP/1.1\r\nHost: a\r\nContent-Length: 1x\r\n\r\n", 400 },
			{ "GET /../casa HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET /%2e%2e/casa HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET /a%00b HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET /a%zz HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET /a%2 HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET a HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "DELETE / HTTP/1.1\r\nHost: a\r\n\r\n", 405 },
			{ "get / HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET / HTTP/2.0\r\nHost: a\r\n\r\n", 505 },
			{ "GET / FTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET / HTTP/1.1\r\nHost: a\r\n x: plegada\r\n\r\n", 400 },
			{ "GET / HTTP/1.1\r\nHost: a\r\nMala cabecera: x\r\n\r\n", 400 },
			{ "GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n", 400 },
			{ "GET / HTTP/1.1\r\nHost: a\r\nX-Hispa-CSRF: a\x01" "b\r\n\r\n", 400 },
			{ "GET / HTTP/1.1\r\nHost: a\r\nCookie: __Host-hispa=a\x7f\r\n\r\n", 400 },
			{ "GET /a b HTTP/1.1\r\nHost: a\r\n\r\n", 400 },
			{ "GET / HTTP/1.1\r\nHost: a\r\nContent-Length: 3\r\n\r\n", 400 },	/* GET con cuerpo */
			{ "", 400 },
			{ "GET", 400 },
		};
		int ok = 1;
		for (i = 0; i < (int)(sizeof C / sizeof *C); i++) {
			int r = http(C[i].t, 1 << 20);
			if (r != C[i].r) {
				ok = 0;
				printf("  (HTTP %d: %d, no %d: %.60s)\n", i, r, C[i].r, C[i].t);
			}
		}
		MIRA(ok, "HTTP: %d peticiones (4 buenas; sin Host, sin o con dos Content-Length, chunked, demasiado grande, «..» también codificado, NUL, %%zz, método raro, HTTP/2, cabecera plegada o mal escrita, dos Host, letras de control...)", (int)(sizeof C / sizeof *C));
		{
			char big[20000];
			int k = snprintf(big, sizeof big, "GET / HTTP/1.1\r\nHost: a\r\n");
			for (i = 0; i < 70; i++)
				k += snprintf(big + k, sizeof big - k, "X-A%d: b\r\n", i);
			snprintf(big + k, sizeof big - k, "\r\n");
			MIRA(http(big, 100) == 431, "HTTP: 70 cabeceras, 431");
		}
		{
			http_pet p;
			const char *t = "POST /api/entra HTTP/1.1\r\nHost: panel:8443\r\nCookie: a=b; __Host-hispa=TOK; c=d\r\nX-Hispa-CSRF: CS\r\nOrigin: https://panel:8443\r\nX-Real-IP: 1.2.3.4\r\nContent-Length: 2\r\n\r\n";
			MIRA(!http_analiza(t, strlen(t), &p, 100) && !strcmp(p.galleta, "TOK") && !strcmp(p.csrf, "CS") && !strcmp(p.origen, "https://panel:8443") && !strcmp(p.real_ip, "1.2.3.4") && p.largo == 2,
			     "HTTP: la galleta, el CSRF, Origin, X-Real-IP y el largo");
		}
	}
	/* los formularios */
	{
		char d[64];
		MIRA(form_val("a=1&clave=h%C3%B1+x&b=", 22, "clave", d, sizeof d) && !strcmp(d, "hñ x"), "formulario: %%C3%%B1 y +");
		MIRA(!form_val("a=1", 3, "clave", d, sizeof d), "formulario: lo que no está");
		MIRA(url_dec("a%00", 4, d, sizeof d) < 0, "formulario: %%00, no");
	}
	/* las rutas de Archivos */
	{
		char d[600];
		MIRA(!ruta_dentro("/w", "ej.es/publico/a.txt", d, sizeof d) && !strcmp(d, "/w/ej.es/publico/a.txt"), "ruta: normal");
		MIRA(!ruta_dentro("/w", "", d, sizeof d) && !strcmp(d, "/w"), "ruta: la base");
		MIRA(!ruta_dentro("/w", "ej.es/", d, sizeof d) && !strcmp(d, "/w/ej.es"), "ruta: con «/» al final");
		MIRA(ruta_dentro("/w", "ej.es/../../casa", d, sizeof d) < 0, "ruta: «..», no");
		MIRA(ruta_dentro("/w", "..", d, sizeof d) < 0 && ruta_dentro("/w", "a/./b", d, sizeof d) < 0 && ruta_dentro("/w", "a//b", d, sizeof d) < 0, "ruta: «..», «.» y «//», no");
		MIRA(ruta_dentro("/w", "a\\b", d, sizeof d) < 0 && ruta_dentro("/w", "a\nb", d, sizeof d) < 0, "ruta: «\\» y el salto de línea, no");
	}
	/* el crontab */
	{
		cron_cuando c;
		const char *r;
		MIRA(!cron_analiza("*/15 3 * * 1-5 web orden", &c, &r) && !strcmp(r, "web orden") && cron_toca(&c, 30, 3, 9, 12, 3) && !cron_toca(&c, 31, 3, 9, 12, 3) && !cron_toca(&c, 30, 3, 6, 12, 0),
		     "cron: */15 3 * * 1-5");
		MIRA(!cron_analiza("0 0 1,15 * 7 root x", &c, &r) && cron_toca(&c, 0, 0, 15, 6, 2) && cron_toca(&c, 0, 0, 7, 6, 0) && !cron_toca(&c, 0, 0, 8, 6, 1),
		     "cron: día del mes o de la semana (los dos restringidos: cualquiera), y el 7 es el domingo");
		MIRA(cron_analiza("60 * * * * root x", &c, &r) < 0 && cron_analiza("* 24 * * * root x", &c, &r) < 0 && cron_analiza("* * 0 * * root x", &c, &r) < 0
		     && cron_analiza("* * * 13 * root x", &c, &r) < 0 && cron_analiza("*/0 * * * * root x", &c, &r) < 0 && cron_analiza("5-1 * * * * root x", &c, &r) < 0
		     && cron_analiza("* * * *", &c, &r) < 0 && cron_analiza("a * * * * root x", &c, &r) < 0,
		     "cron: 60, 24, día 0, mes 13, */0, 5-1, cuatro campos y letras: no");
	}
	/* los dominios */
	MIRA(dominio_valido("ejemplo.es") && dominio_valido("a-b.c.ejemplo.com") && !dominio_valido("-a.es") && !dominio_valido("a-.es") && !dominio_valido("es")
	     && !dominio_valido("a..es") && !dominio_valido("A.es") && !dominio_valido("a_b.es") && !dominio_valido("a.es;") && !dominio_valido("a.es\n") && !dominio_valido("a b.es")
	     && !dominio_valido(".a.es") && !dominio_valido("a.es."),
	     "dominios: los buenos sí; con «-» al principio o al final de una parte, sin punto, «..», mayúsculas, «_», «;», salto de línea, espacio: no");
	MIRA(nombre_valido("web-1_a", 31) && !nombre_valido("Web", 31) && !nombre_valido("a/b", 31) && !nombre_valido("", 31), "nombres de servicio");
	/* (mTLS) lo que pone el nginx del panel en X-Hispa-Cliente, y el aparato */
	{
		char se[72], cu[24], ap[24];
		MIRA(cliente_valido("00A1B2;CN=anamaria.movil", se, sizeof se, cu, sizeof cu, ap, sizeof ap) && !strcmp(se, "A1B2") && !strcmp(cu, "anamaria") && !strcmp(ap, "movil"),
		     "mTLS: «00A1B2;CN=anamaria.movil»: la serie sin ceros, la cuenta y el aparato");
		MIRA(!cliente_valido("", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=anamaria", 0, 0, 0, 0, 0, 0) && !cliente_valido("a1;CN=ana.movil", 0, 0, 0, 0, 0, 0)
		     && !cliente_valido("A1;CN=ana.movil,O=x", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;O=x,CN=ana.movil", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=Ana.movil", 0, 0, 0, 0, 0, 0)
		     && !cliente_valido("A1;CN=ana.mo vil", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=ana.-movil", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=ana.movil.x", 0, 0, 0, 0, 0, 0)
		     && !cliente_valido("A;CN=ana.movil", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1 ;CN=ana.movil", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=.movil", 0, 0, 0, 0, 0, 0)
		     && !cliente_valido("A1;CN=ana.", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=ana.12345678901234567", 0, 0, 0, 0, 0, 0)
		     && !cliente_valido("A1;CN=ana.movil\"", 0, 0, 0, 0, 0, 0) && !cliente_valido("A1;CN=ana;CN=b.c", 0, 0, 0, 0, 0, 0),
		     "mTLS: sin serie, sin aparato, serie en minúsculas o de una cifra, otros campos del sujeto, mayúsculas, espacios, «-» al principio, dos puntos, comillas, de más de 16: no");
		MIRA(aparato_valido("movil") && aparato_valido("portatil-2") && !aparato_valido("-x") && !aparato_valido("") && !aparato_valido("a_b") && !aparato_valido("a.b")
		     && !aparato_valido("móvil") && !aparato_valido("12345678901234567"),
		     "mTLS: el aparato, a-z 0-9 y «-» (no al principio), hasta 16");
	}
	{
		const char *t = "POST /api/entra HTTP/1.1\r\nHost: p\r\nX-Hispa-Cliente: A1;CN=a.b\r\nX-Hispa-Cliente: B2;CN=c.d\r\nContent-Length: 0\r\n\r\n";
		const char *t2 = "POST /api/entra HTTP/1.1\r\nHost: p\r\nX-Hispa-Cliente: A1;CN=a.b\r\nContent-Length: 0\r\n\r\n";
		http_pet q;
		MIRA(http_analiza(t, strlen(t), &q, 100) == 400 && http_analiza(t2, strlen(t2), &q, 100) == 0 && !strcmp(q.cliente, "A1;CN=a.b"),
		     "mTLS: X-Hispa-Cliente dos veces, 400; una, se lee");
	}
	/* el QR: lo lee zbarimg en pruebas_panel.sh; aquí, el tamaño */
	{
		static uint8_t m[QR_MAX][QR_MAX];
		char t[300];
		memset(t, 'x', 213);
		t[213] = 0;
		MIRA(qr_haz("hola", m) == 21 && qr_haz(t, m) == 57, "QR: «hola» en la versión 1 (21), 213 octetos en la 10 (57)");
		t[214] = 0;
		t[213] = 'x';
		MIRA(qr_haz(t, m) == 0, "QR: 214 octetos no caben (0)");
	}
	printf("unidad: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
