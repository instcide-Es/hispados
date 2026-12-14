/* (AUDITORÍA 0.8.28: de las mutaciones de Claude 1, traído al árbol para CO1 y CO2.)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * arnes_red.c - el servidor hostil: lo que «dice» el servidor es la entrada (un bufer en memoria, so_fz.c).
 * -DMODO=1 IMAP por el motor entero (motor.c, imap.c, almacen.c, cuentas.c)   -DMODO=2 POP3 (motor_pop3)
 * -DMODO=3 SMTP (smtp_envia)   -DMODO=4 HTTP + XML de autoconfiguracion + DNS SRV   -DMODO=5 imap_prueba_respuestas (el del proyecto) */
#include "fz.h"
#include "comun.h"
static void lee_todo(Sesion *s, int max)
{
	u32 i;
	for (i = 0; i < s->buz.n && (int)i < max; i++) {
		u32 n; u8 *d = motor_mensaje(s, &s->buz.f[i], &n);
		if (d) { Mensaje *m = mime_analiza(d, n); if (m) mime_libera(m); so_suelta(d); }
	}
}
#if MODO == 1
int objetivo(const unsigned char *d, size_t n)
{
	Sesion *s = calloc(1, sizeof *s);
	int k, pasada, banderas = n ? d[0] : 0;
	if (!s || !n) return 1;
	fz_prepara(CT_IMAP, (banderas & 1) ? SO_STARTTLS_IMAP : SO_TLS);
	fz_red = d + 1; fz_red_n = n - 1; fz_red_p = 0;
	if (banderas & 2) cuentas[0].max_kb = 1;
	for (pasada = 0; pasada < 2; pasada++) {
		motor_abre(s, 0);
		strcpy(s->clave, "secreto");
		if (pasada == 1) fz_red_n = fz_red_p;	/* la segunda vez, sin red: lo guardado */
		if (motor_conecta(s) == 0) {
			motor_carpetas(s);
			for (k = 0; k < s->n_car && k < 3; k++) {
				Ficha *v[2], **r; int nr;
				if (motor_elige(s, k, 1) < 0 && !s->buz_abierto) continue;
				lee_todo(s, 3);
				if (s->buz.n) { v[0] = &s->buz.f[0]; motor_marca(s, v, 1, B_LEIDO | B_DESTACADO, 1); }
				if (s->buz.n > 1) { v[0] = &s->buz.f[1]; motor_mueve(s, v, 1, (k + 1) % s->n_car); }
				if (s->buz.n > 2) { v[0] = &s->buz.f[s->buz.n - 1]; motor_borra(s, v, 1); }
				r = NULL; if (motor_busca(s, "a\xc3\xb1o \"x\"", 0, &r, &nr) == 0) so_suelta(r);
				r = NULL; if (motor_busca(s, "hola", 2, &r, &nr) == 0) so_suelta(r);
				r = NULL; if (motor_busca_local(s, "hola", &r, &nr) == 0) so_suelta(r);
				motor_mira(s, 0);
				motor_mira(s, 0);
			}
			{
				Redactado r; u32 viejo = 0;
				memset(&r, 0, sizeof r);
				strcpy(r.de.nombre, "Ana"); strcpy(r.de.dir, "ana@prueba.test");
				r.para = "luis@prueba.test"; r.asunto = "borrador"; r.texto = "hola\n"; r.fecha = 1795341900; r.zona = 60; r.programa = "x";
				if (s->n_car) motor_borrador(s, &r, &viejo);
			}
		} else {
			for (k = 0; k < s->n_car && k < 3; k++) { motor_elige(s, k, 0); lee_todo(s, 50); if (s->buz_abierto) buzon_compacta(&s->buz, 0); }
		}
		motor_cierra(s);
	}
	free(s);
	return 0;
}
#elif MODO == 2
int objetivo(const unsigned char *d, size_t n)
{
	Sesion *s = calloc(1, sizeof *s);
	int pasada, banderas = n ? d[0] : 0;
	if (!s || !n) return 1;
	fz_prepara(CT_POP3, (banderas & 1) ? SO_STARTTLS_POP3 : SO_TLS);
	if (banderas & 2) cuentas[0].dejar_en_servidor = 1;
	if (banderas & 4) cuentas[0].max_kb = 1;
	fz_red = d + 1; fz_red_n = n - 1; fz_red_p = 0;
	for (pasada = 0; pasada < 2; pasada++) {
		motor_abre(s, 0);
		strcpy(s->clave, "secreto");
		motor_elige(s, 0, 1);
		lee_todo(s, 5);
		motor_cierra(s);
	}
	free(s);
	return 0;
}
#elif MODO == 3
int objetivo(const unsigned char *d, size_t n)
{
	static const char msj[] = "From: ana@prueba.test\r\nTo: luis@prueba.test\r\nSubject: x\r\n\r\n.hola\r\n..\r\n.\r\nfin";
	char err[300]; int banderas = n ? d[0] : 0;
	if (!n) return 1;
	fz_prepara(CT_IMAP, SO_TLS);
	if (banderas & 1) cuentas[0].modo_salida = SO_STARTTLS_SMTP;
	fz_red = d + 1; fz_red_n = n - 1; fz_red_p = 0;
	smtp_envia(&cuentas[0], (banderas & 2) ? "" : "secreto", "ana@prueba.test", "luis@prueba.test, eva@prueba.test,,x", (const u8 *)msj, sizeof msj - 1, err, sizeof err);
	if (getenv("FZ_VER")) fprintf(stderr, "smtp: %s\n", err);
	return 0;
}
#elif MODO == 4
int objetivo(const unsigned char *d, size_t n)
{
	u8 *c = NULL; u32 l = 0; char err[300], serv[128]; u32 puerto; Cuenta *cu = calloc(1, sizeof *cu); int r;
	char *x = so_pide(n + 1);
	if (!x || !cu) return 1;
	fz_prepara(CT_IMAP, SO_TLS);
	fz_red = d; fz_red_n = n; fz_red_p = 0;
	r = http_get("https://autoconfig.prueba.test/mail/config-v1.1.xml?emailaddress=ana@prueba.test", &c, &l, 256 * 1024, 1, err, sizeof err);
	if (getenv("FZ_VER")) fprintf(stderr, "http: %d %u %s\n", r, (unsigned)l, err);
	if (c) autocfg_xml((char *)c, l, "ana@prueba.test", cu);
	so_suelta(c);
	fz_red_p = 0; c = NULL;
	r = http_get("http://imagenes.prueba.test/a.png", &c, &l, 3u << 20, 0, err, sizeof err);
	so_suelta(c);
	memcpy(x, d, n); x[n] = 0;
	autocfg_xml(x, (u32)n, "ana@prueba.test", cu);
	dns_lee_srv(d, (u32)n, n > 1 ? (u16)(d[0] << 8 | d[1]) : 0, serv, sizeof serv, &puerto);
	dns_lee_srv(d, (u32)n, 0x1234, serv, 8, &puerto);
	free(x); free(cu);
	return 0;
}
#elif MODO == 5
int objetivo(const unsigned char *d, size_t n)
{
	ajustes.max_mensaje_kb = 25 * 1024;
	imap_prueba_respuestas(d, (u32)n);
	return 0;
}
#endif
