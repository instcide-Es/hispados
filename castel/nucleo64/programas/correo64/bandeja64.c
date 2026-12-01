/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/bandeja64.c - Correo 64: CORREO --bandeja,
 * sin ventana: mira si hay correo nuevo en la entrada de cada cuenta que lo
 * tenga pedido («Avisar del correo nuevo», con la contraseña recordada) y
 * avisa con una notificación del escritorio (oficina/comun/avisa.c): «Correo de
 * Ana Pérez» y el asunto (o «3 mensajes nuevos» y quiénes), con «Leer»,
 * que abre el Correo. Con IDLE, en cuanto llega (una cuenta); si no, o con
 * varias, cada «cada_min» minutos (los ajustes). Lo que trae queda en el
 * almacén: la ventana lo tiene ya al abrirse, también sin red.
 * Lo lanza el escritorio al entrar (ventanas.c, de_fondo); se acaba con la
 * sesión. CORREO_BANDEJA_VUELTAS=n (las pruebas): n vueltas y fuera.
 * Se compila con renombra.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "motor.h"
#include "correo64.h"
#include "avisa.h"

typedef struct {
	Sesion *s;
	int entrada;		/* la carpeta de entrada (en s->car) */
	u32 visto;		/* el UID más alto ya avisado */
	u32 reintento;		/* (tics) cuándo volver a probar si no conecta */
} Vigilada;

static void avisa_nuevos(Vigilada *v)
{
	Sesion *s = v->s;
	u32 i, n = 0, max = v->visto;
	Ficha *ult = NULL;
	char tit[160], tex[240], clave[32];
	int k = 0;
	avisa_dato d;

	tex[0] = 0;
	for (i = 0; i < s->buz.n; i++) {
		Ficha *f = &s->buz.f[i];

		if (f->uid <= v->visto)
			continue;
		if (f->uid > max)
			max = f->uid;
		if (f->banderas & (B_LEIDO | B_BORRADO))
			continue;
		n++;
		ult = f;
		if (k < (int)sizeof tex - 60)
			k += snprintf(tex + k, sizeof tex - (size_t)k, "%s%s", k ? ", " : "", f->de[0] ? f->de : f->dir);
	}
	v->visto = max;
	if (!n)
		return;
	memset(&d, 0, sizeof d);
	if (n == 1) {
		snprintf(tit, sizeof tit, "Correo de %s", ult->de[0] ? ult->de : ult->dir);
		snprintf(tex, sizeof tex, "%s%s", ult->asunto[0] ? ult->asunto : "(sin asunto)",
			 (ult->banderas & B_SUPLANTA) ? " · ¡Ojo!: el remitente no cuadra" : "");
	} else
		snprintf(tit, sizeof tit, "%u mensajes nuevos en %s", (unsigned)n, s->c->nombre);
	snprintf(clave, sizeof clave, "correo-%d", s->c->num);
	d.programa = "Correo";
	d.clave = clave;
	d.titulo = tit;
	d.texto = tex;
	d.icono = AV_CORREO;
	d.boton[0] = "Leer";
	d.orden[0] = "/CORREO";
	d.orden[2] = "/CORREO";
	avisa_envia(&d, 0);
	so_apunta("bandeja: %s: %u nuevos (avisado: «%s»)", s->c->nombre, (unsigned)n, tit);
}

static int pon_al_dia(Vigilada *v)
{
	Sesion *s = v->s;
	int k;

	if (s->c->tipo == CT_POP3) {
		if (motor_pop3(s))
			return -1;
		motor_elige(s, v->entrada, 0);
		return 0;
	}
	if (!s->conectada) {
		if ((u32)(so_tics() - v->reintento) < 60u * so_hz() && v->reintento)
			return -1;
		v->reintento = so_tics();
		if (motor_conecta(s))
			return -1;
		if (!s->n_car)
			motor_carpetas(s);
	}
	for (k = 0; k < s->n_car; k++)
		if (s->car[k].marcas & CM_ENTRADA)
			break;
	if (k == s->n_car)
		return -1;
	v->entrada = k;
	return motor_elige(s, k, 1);
}

int c64_bandeja(void)
{
	static Vigilada v[MAX_CUENTAS];
	int i, n = 0, vueltas = getenv("CORREO_BANDEJA_VUELTAS") ? atoi(getenv("CORREO_BANDEJA_VUELTAS")) : -1;

	for (i = 0; i < n_cuentas; i++) {
		Cuenta *c = &cuentas[i];
		int k;

		if (!c->avisar || !c->guardar_clave || !c->clave[0])
			continue;
		v[n].s = calloc(1, sizeof(Sesion));
		if (!v[n].s)
			break;
		motor_abre(v[n].s, i);
		/* lo que ya se sabía: lo guardado de la entrada */
		for (k = 0; k < v[n].s->n_car; k++)
			if (v[n].s->car[k].marcas & CM_ENTRADA) {
				v[n].entrada = k;
				if (!motor_elige(v[n].s, k, 0))
					v[n].visto = buzon_max_uid(&v[n].s->buz);
				break;
			}
		n++;
	}
	if (!n) {
		so_apunta("bandeja: ninguna cuenta avisa del correo nuevo");
		return 0;
	}
	so_apunta("bandeja: mirando %d cuentas", n);
	for (;;) {
		for (i = 0; i < n; i++) {
			int primera = v[i].visto == 0 && v[i].s->buz.n == 0;

			if (pon_al_dia(&v[i]))
				continue;
			if (primera)	/* (la primera vez de una cuenta: lo que hay no es nuevo) */
				v[i].visto = buzon_max_uid(&v[i].s->buz);
			else
				avisa_nuevos(&v[i]);
		}
		if (vueltas > 0 && !--vueltas)
			break;
		/* esperar: con una cuenta y su IDLE, hasta que el servidor avise
		 * (CORREO_BANDEJA_ESPERA=s: tantos segundos, para las pruebas) */
		if (getenv("CORREO_BANDEJA_ESPERA"))
			so_duerme((u32)atoi(getenv("CORREO_BANDEJA_ESPERA")) * 1000u);
		else if (n == 1 && v[0].s->conectada && (v[0].s->imap.caps & IC_IDLE)) {
			u32 t0 = so_tics();

			while ((u32)(so_tics() - t0) < (ajustes.cada_min ? ajustes.cada_min : 10) * 60u * so_hz())
				if (motor_mira(v[0].s, 30000)) {
					avisa_nuevos(&v[0]);
					t0 = so_tics();
				} else if (!v[0].s->conectada)
					break;
		} else {
			for (i = 0; i < n; i++)
				if (v[i].s->conectada && v[i].s->imap.en_idle)
					motor_mira(v[i].s, 0);
			so_duerme((ajustes.cada_min ? ajustes.cada_min : 10) * 60000u);
		}
	}
	for (i = 0; i < n; i++) {
		motor_cierra(v[i].s);
		free(v[i].s);
	}
	return 0;
}
