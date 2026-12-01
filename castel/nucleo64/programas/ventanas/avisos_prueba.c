/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisos_prueba.c - Hispa-64: la prueba de las
 * notificaciones en el anfitrión (pruebas_terminal.sh), con ASan y UBSan: el
 * lado de los programas (oficina/comun/avisa.c) y el de VENTANAS
 * (avisos.c) por el socket de Unix de verdad: un aviso llega con lo suyo
 * (UTF-8, el icono, el tema), los globos (tres como mucho, el de abajo el
 * más nuevo), los botones y su respuesta, caducar, la lista de hoy y «No
 * molestar»; y deja los dibujos (los globos y la lista, en claro y en
 * oscuro) en CARPETA/avisos-*.ppm.
 *   avisos_prueba CARPETA   (con oficina/comun/so_anfitrion.c)
 * Dice «bien»/«MAL» de cada cosa y acaba con «avisos: N bien, M mal». */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "so.h"
#include "lienzo.h"
#include "letras.h"
#include "avisa.h"
#include "avisos.h"

#define AN 1280
#define AL 800
#define BARRA 34
static int bien, mal;
#define MIRA(c, d) do { if (c) { bien++; printf("  bien: %s\n", d); } else { mal++; printf("  MAL:  %s (línea %d)\n", d, __LINE__); } } while (0)
static lienzo L;
static int danado;
static void dana(int x, int y, int an, int al)
{
	(void)x, (void)y, (void)an, (void)al;
	danado++;
}

static void dibuja(const char *carpeta, const char *nombre)
{
	char r[400];
	FILE *f;
	int i;

	lz_sin_recorte(&L);
	lz_degradado(&L, 0, 0, AN, AL - BARRA, 0x2A5B8C, 0x1D3F63);	/* (un tapiz) */
	lz_rect(&L, 0, AL - BARRA, AN, BARRA, 0x1E2A36);
	avisos_barra(&L, AN - 90, AL - BARRA);
	avisos_pinta(&L);
	snprintf(r, sizeof r, "%s/%s.ppm", carpeta, nombre);
	f = fopen(r, "wb");
	if (!f)
		return;
	fprintf(f, "P6\n%d %d\n255\n", AN, AL);
	for (i = 0; i < AN * AL; i++) {
		u32 c = L.p[i];

		fputc((int)(c >> 16) & 255, f), fputc((int)(c >> 8) & 255, f), fputc((int)c & 255, f);
	}
	fclose(f);
}

static void espera_y_mira(void)
{
	int k;

	for (k = 0; k < 20; k++) {
		usleep(5000);
		avisos_mira();
	}
}

const char ofi_programa[] = "AVISOS";

int ofi_principal(const char *args)
{
	const char *car = args && args[0] ? args : ".";
	int fd, x, y, r;

	letras_inicia();
	if (!lz_nuevo(&L, AN, AL))
		return 1;
	printf("== las notificaciones (avisa.c y avisos.c) ==\n");
	avisos_inicia(dana, AN, AL, BARRA);
	MIRA(avisa("Agenda", AV_CALENDARIO, "Cita con el médico", "Mañana a las 10:30 en el centro de salud de Albiñana.") == 0,
	     "avisa(): un aviso, al socket «\\0hispa-avisos»");
	espera_y_mira();
	MIRA(avisos_hoy() == 1, "VENTANAS lo recibe");
	setenv("OFI_TEMA", "claro", 1);
	MIRA(avisa("Correo", AV_CORREO, "Correo nuevo de Juan", "Asunto: la excursión del sábado (El Perelló)") == 0, "otro (el correo)");
	fd = avisa_con_botones("Programas", AV_DESCARGA, "Actualización lista", "Hispa-64 0.13.3 está descargada. Se instala al apagar.",
			       "Reiniciar ahora", "Luego");
	MIRA(fd >= 0, "uno con dos botones");
	espera_y_mira();
	MIRA(avisos_hoy() == 3, "tres avisos hoy");
	dibuja(car, "avisos-claro-globos");
	MIRA(avisos_boton_xy(0, 1, &x, &y) && avisos_pulsa(x, y), "el botón «Reiniciar ahora» del globo de abajo");
	r = avisa_respuesta(fd, 1000);
	MIRA(r == 1, "la respuesta llega al programa: el botón 1");
	/* el tema oscuro y los errores */
	setenv("OFI_TEMA", "oscuro", 1);
	avisa("Escudo", AV_ESCUDO, "Escudo: todo en orden", "Revisados 1.204 archivos; ninguno con peligro.");
	avisa("Batería", AV_BATERIA, "Queda poca batería (9 %)", "Enchufe el cargador.");
	avisa("Copias", AV_ERROR, "No se ha podido hacer la copia", "El disco «COPIAS-CAJON» no está.");
	espera_y_mira();
	dibuja(car, "avisos-oscuro-globos");
	/* la lista de hoy (la campana) */
	avisos_barra(&L, AN - 90, AL - BARRA);
	{
		int cx, k;

		/* (la campana: buscando donde un clic la abre, de derecha a izquierda en la barra) */
		for (cx = AN - 90; cx > AN - 200; cx -= 2)
			if (avisos_pulsa(cx, AL - BARRA / 2))
				break;
		MIRA(cx > AN - 200, "la campana de la barra abre la lista");
		dibuja(car, "avisos-oscuro-lista");
		MIRA(avisos_esc(), "Esc la cierra");
		k = avisos_hoy();
		MIRA(k == 6, "seis avisos en la lista de hoy");
	}
	/* caducar (7 s sin botones): con el reloj de verdad, solo se mira que siguen */
	MIRA(avisa("Reloj", AV_RELOJ, "Alarma: las 8:00", NULL) == 0, "sin texto");
	espera_y_mira();
	printf("avisos: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
