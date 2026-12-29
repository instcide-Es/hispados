/* aviso.c - el aviso del arranque con dos copias (la placa está en la COPIA
 * DE RESPALDO, o ha vuelto a la estable porque la nueva falló): que se sepa,
 * y que llegue por correo o Telegram.
 *
 * La placa no lleva correo, ni TLS, ni contraseñas: manda un datagrama UDP,
 * corto y sin secretos, al «vigía» de la red local (hispa.vigia=IP[:puerto]
 * en cmdline.txt; puerto 7300 por omisión), desde su puerto 7301, cada 10 s
 * hasta que el vigía acusa recibo; luego, cada hora, que sigue igual, para
 * que el vigía pueda recordarlo una vez al día. El vigía
 * (tools/hispa_vigia.py, en otro ordenador de la red) lo convierte en correo y
 * Telegram con una orden suya. Lo de fuera de la red local no se acepta.
 *
 * El datagrama (UTF-8, una cosa por línea, como mucho 700 octetos):
 *   HISPA-ARM AVISO 1
 *   placa: XXXX            (los 4 últimos del número de serie)
 *   suceso: N              (sube con cada aviso nuevo)
 *   estado: respaldo | sigue
 *   version: 0.0.9 serie 9 ranura A
 *   motivo: …
 * El acuse: «HISPA-ARM ACUSE XXXX N» (por UDP, al puerto 7301).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ranuras.h"
#include "red.h"

static u32 vigia_ip;
static u16 vigia_puerto = AVISO_PUERTO_VIGIA;
static int pendiente, acusado;
static u32 suceso;
static char motivo_txt[400];
static u64 ultimo_envio;
static u32 enviados;
static int sin_vigia_dicho;

void aviso_configura(void)
{
	char b[32];
	if (!arranque_valor("hispa.vigia", b, sizeof b))
		return;
	char *dos = 0;
	for (char *p = b; *p; p++)
		if (*p == ':') {
			*p = 0;
			dos = p + 1;
		}
	u32 ip;
	int pref;
	if (!ip_lee(b, &ip, &pref) || pref != -1 || !ip_privada(ip)) {
		serie_dice("Vigía: «hispa.vigia=» no es una dirección privada de la red local: no se usa.");
		return;
	}
	if (dos) {
		u32 x = 0;
		for (const char *p = dos; *p >= '0' && *p <= '9' && x < 70000; p++)
			x = x * 10 + (u32)(*p - '0');
		if (x < 1 || x > 65535) {
			serie_dice("Vigía: el puerto de «hispa.vigia=» no vale: no se usa.");
			return;
		}
		vigia_puerto = (u16)x;
	}
	vigia_ip = ip;
	char t[20];
	ip_texto(t, sizeof t, ip);
	serie_dice("Vigía: %s, puerto %u (los avisos del arranque con dos copias van ahí).", t, vigia_puerto);
}

void aviso_pon(u32 s, const char *t)
{
	suceso = s;
	formato(motivo_txt, sizeof motivo_txt, "%s", t);
	pendiente = 1;
	acusado = 0;
	ultimo_envio = 0;
	enviados = 0;
}

void aviso_resuelto(void)
{
	pendiente = 0;
}

static void manda(void)
{
	char d[720], v[128];	/* la línea de la versión: la pantalla usa 96; aquí, de sobra (el vigía acepta hasta 300 por campo) */
	actualiza_linea(v, sizeof v);
	int n = formato(d, sizeof d, "HISPA-ARM AVISO 1\nplaca: %04X\nsuceso: %u\nestado: %s\nversion: %s\nmotivo: %s\n",
			placa.serie_lo & 0xFFFF, suceso, acusado ? "sigue" : "respaldo", v, motivo_txt);
	udp_envia(vigia_ip, AVISO_PUERTO_PLACA, vigia_puerto, (const u8 *)d, n);
	enviados++;
}

void aviso_segundo(u64 seg)
{
	if (!pendiente)
		return;
	if (!vigia_ip) {
		if (!sin_vigia_dicho) {
			sin_vigia_dicho = 1;
			serie_dice("Vigía: no hay «hispa.vigia=» en cmdline.txt: el aviso solo sale en la pantalla.");
		}
		return;
	}
	if (!red_con_ip())
		return;
	u64 cada = acusado ? 3600 : 10;
	if (!ultimo_envio || seg >= ultimo_envio + cada) {
		ultimo_envio = seg ? seg : 1;
		manda();
	}
}

void aviso_recibe(u32 origen, u16 puerto, const u8 *d, int n)
{
	char esp[48];
	if (!pendiente || origen != vigia_ip || puerto != vigia_puerto)
		return;
	int k = formato(esp, sizeof esp, "HISPA-ARM ACUSE %04X %u", placa.serie_lo & 0xFFFF, suceso);
	if (n < k || n > k + 2 || !iguales(d, esp, (usize)k))
		return;
	for (int i = k; i < n; i++)
		if (d[i] != '\n' && d[i] != '\r')
			return;
	if (!acusado) {
		acusado = 1;
		char b[96];
		formato(b, sizeof b, "Vigía: ha acusado recibo del aviso (suceso %u).", suceso);
		consola_aviso(b);
	}
}

void aviso_estado(void)
{
	if (!pendiente) {
		con_dice("Aviso al vigía: ninguno (no hay aviso pendiente).");
		return;
	}
	if (!vigia_ip)
		con_dice("Aviso al vigía: HAY AVISO (suceso %u) pero no hay «hispa.vigia=» en cmdline.txt.", suceso);
	else
		con_dice("Aviso al vigía: suceso %u, %s (%u envíos).", suceso,
			 acusado ? "ACUSADO (se repite cada hora)" : "SIN ACUSE (se repite cada 10 s)", enviados);
}
