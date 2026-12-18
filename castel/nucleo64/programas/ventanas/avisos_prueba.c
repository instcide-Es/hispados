/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisos_prueba.c - Hispa-64: la prueba de las
 * notificaciones en el anfitrión (pruebas_terminal.sh), con ASan y UBSan: el
 * lado de los programas (oficina/comun/avisa.c) y el de VENTANAS
 * (avisos.c) por el socket de Unix de verdad: un aviso llega con lo suyo
 * (UTF-8, el icono, el tema), los globos (tres como mucho, el de abajo el
 * más nuevo), los botones y su respuesta, caducar, la lista de hoy y «No
 * molestar»; [h64-aviso-actualizar] el aviso de las actualizaciones: su
 * orden («/ACTUALIZAR=--ventana») va a «Actualizar…» del menú Inicio solo
 * si lo manda uid 0, y con la pantalla de entrada espera a que entre
 * alguien; y deja los dibujos (los globos y la lista, en claro y en
 * oscuro) en CARPETA/avisos-*.ppm.
 *   avisos_prueba CARPETA   (con oficina/comun/so_anfitrion.c)
 * Dice «bien»/«MAL» de cada cosa y acaba con «avisos: N bien, M mal». */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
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

/* [arranque seguro] lo que haría el núcleo (la llamada 681, op 1) */
static char reactivado[32];
static int reactiva_prueba(const char *n)
{
	snprintf(reactivado, sizeof reactivado, "%s", n);
	return 0;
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

/* [0.14] lo que VENTANAS lanzaría y lo que haría sonar */
static char lanzado[200];
static int sonidos;

static void lanza_prueba(const char *o)
{
	snprintf(lanzado, sizeof lanzado, "%s", o);
}

static void suena_prueba(const char *w)
{
	sonidos++;
}

/* [h64-aviso-actualizar] «Actualizar…» del menú Inicio */
static int sistemas;

static void sistema_prueba(void)
{
	sistemas++;
}

/* el aviso de las actualizaciones (el del vigía de ACTUALIZAR) */
static void aviso_actualizar(int sesion)
{
	avisa_dato d;

	memset(&d, 0, sizeof d);
	d.programa = "Actualizaciones";
	d.icono = AV_DESCARGA;
	d.titulo = "Hay 2 actualizaciones";
	d.texto = "Hispa-64 0.99.1 (ahora tiene la 0.16.4) y 1 paquete (hola 1.1). No se baja ni se instala nada hasta que lo diga.";
	d.boton[0] = "Instalar ahora";
	d.boton[1] = "Más tarde";
	d.orden[0] = "/ACTUALIZAR=--ventana";
	d.orden[2] = "/AJUSTES=actualizaciones";
	d.clave = "actualizaciones";
	d.sesion = sesion;
	avisa_envia(&d, 0);
}

int ofi_principal(const char *args)
{
	const char *car = args && args[0] ? args : ".";
	int fd, x, y, r;

	letras_inicia();
	if (!lz_nuevo(&L, AN, AL))
		return 1;
	printf("== las notificaciones (avisa.c y avisos.c) ==\n");
	{
		char n[64];

		/* (un nombre propio: que no choque con otro VENTANAS ni con otra prueba) */
		snprintf(n, sizeof n, "hispa-avisos-prueba-%d", (int)getpid());
		setenv("AVISA_NOMBRE", n, 1);
	}
	avisos_inicia(dana, AN, AL, BARRA);
	avisos_ayudas(lanza_prueba, suena_prueba);
	avisos_sistema(sistema_prueba);
	MIRA(avisa("Agenda", AV_CALENDARIO, "Cita con el médico", "Mañana a las 10:30 en el centro de salud de Albiñana.") == 0,
	     "avisa(): un aviso, al socket «\\0hispa-avisos»");
	espera_y_mira();
	MIRA(avisos_hoy() == 1, "VENTANAS lo recibe");
	setenv("OFI_TEMA", "claro", 1);
	MIRA(avisa("Correo", AV_CORREO, "Correo nuevo de Juan", "Asunto: la excursión del sábado (El Perelló)") == 0, "otro (el correo)");
	fd = avisa_con_botones("Programas", AV_DESCARGA, "Actualización lista", "Hispa-64 0.17 está descargada. Se instala al apagar.",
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
	/* [0.14] lo que traía el de Correo y Agenda: fijos, la clave, quitar y las órdenes */
	{
		avisa_dato d;
		int n0, k;

		memset(&d, 0, sizeof d);
		d.programa = "Agenda";
		d.icono = AV_CALENDARIO;
		d.titulo = "Dentista";
		d.texto = "Hoy a las 09:20";
		d.clave = "agenda-1";
		d.fijo = 1;
		d.boton[0] = "Posponer 10 min";
		d.boton[1] = "Hecho";
		d.orden[0] = "/AGENDA=--pospon=uid1=17=10";
		d.orden[1] = "/AGENDA=--hecho=uid1=17";
		d.orden[2] = "/AGENDA";
		sonidos = 0;
		n0 = avisos_hoy();
		MIRA(avisa_envia(&d, 0) == 0, "avisa_envia: uno fijo, con clave y órdenes");
		espera_y_mira();
		MIRA(avisos_hoy() == n0 + 1 && sonidos == 1, "llega y suena (AVISO.WAV)");
		d.texto = "Hoy a las 09:20 (otra vez)";
		avisa_envia(&d, 0);
		espera_y_mira();
		MIRA(avisos_hoy() == n0 + 1, "otro con la misma clave sustituye al de antes");
		MIRA(avisos_boton_xy(0, 2, &x, &y) && avisos_pulsa(x, y) && !strcmp(lanzado, "/AGENDA=--hecho=uid1=17"),
		     "el botón «Hecho» lanza su orden (/AGENDA=--hecho=...)");
		avisa_envia(&d, 0);
		espera_y_mira();
		k = avisos_hoy();
		MIRA(avisa_quita_clave("agenda-1") == 0, "avisa_quita_clave");
		espera_y_mira();
		MIRA(avisos_hoy() == k - 1, "quitado el de esa clave");
		lanzado[0] = 0;
		memset(&d, 0, sizeof d);
		d.programa = "Raro";
		d.titulo = "Un clic aquí";
		d.orden[2] = "/ADMIN=--ventana=INSTALAR";
		avisa_envia(&d, 0);
		espera_y_mira();
		MIRA(avisos_pulsa(AN - 200, AL - BARRA - 30) && !lanzado[0], "una orden que no es de la lista no se lanza (/ADMIN)");
	}
	/* [h64-aviso-actualizar] el aviso de las actualizaciones. [0.17] Lo de
	 * los avisos «del sistema» (de uid 0) solo se puede probar siendo uid 0
	 * (el servidor como root); sin serlo (el PC de la batería), se dice y se
	 * salta: no es un fallo */
	if (geteuid() != 0)
		printf("  (sin ser uid 0: el aviso del sistema de ACTUALIZAR no se prueba aquí; con root, sí)\n");
	else {
		int n0;
		pid_t h;

		avisos_sesion(-1);
		lanzado[0] = 0;
		sistemas = 0;
		aviso_actualizar(1);
		espera_y_mira();
		MIRA(avisos_hoy() == 1, "el aviso de las actualizaciones llega (sin cuentas: enseguida)");
		dibuja(car, "avisos-actualizar");
		MIRA(avisos_boton_xy(0, 1, &x, &y) && avisos_pulsa(x, y) && sistemas == 1 && !lanzado[0],
		     "«Instalar ahora» (de uid 0): «Actualizar…» del menú Inicio, no la orden tal cual");
		aviso_actualizar(1);
		espera_y_mira();
		MIRA(avisos_boton_xy(0, 2, &x, &y) && avisos_pulsa(x, y) && sistemas == 1 && !lanzado[0], "«Más tarde»: nada");
		/* el mismo, de otro usuario (no del sistema): su orden no se lanza */
		avisos_sesion(-1);
		h = fork();
		if (h == 0) {
			if (setgid(65534) || setuid(65534))
				_exit(2);
			aviso_actualizar(0);
			_exit(0);
		}
		waitpid(h, NULL, 0);
		espera_y_mira();
		MIRA(avisos_hoy() == 1 && avisos_boton_xy(0, 1, &x, &y) && avisos_pulsa(x, y) && sistemas == 1 && !lanzado[0],
		     "el mismo aviso, de otro uid (65534): «Instalar ahora» no hace nada");
		/* con la pantalla de entrada: espera a que entre alguien */
		avisos_sesion(-2);
		aviso_actualizar(1);
		espera_y_mira();
		n0 = avisos_hoy();
		MIRA(n0 == 0, "con la pantalla de entrada, el del sistema con «sesion=1» no sale (espera)");
		avisos_sesion(1000);
		espera_y_mira();
		MIRA(avisos_hoy() == 1 && avisos_boton_xy(0, 1, &x, &y), "al entrar alguien, sale (con sus botones)");
		dibuja(car, "avisos-actualizar-al-entrar");
		avisos_sesion(-2);
		avisa("Escudo", AV_ESCUDO, "Escudo: todo en orden", NULL);
		espera_y_mira();
		MIRA(avisos_hoy() == 1, "con la pantalla de entrada, uno sin «sesion=1» sale como antes");
	}
	/* [arranque seguro] el aviso del driver desactivado (lo hace VENTANAS con
	 * lo que dice el núcleo): fijo, del sistema; «Volver a activarlo» se lo
	 * pide al núcleo (aquí, a reactiva_prueba); con la entrada, espera */
	avisos_sesion(-1);
	reactivado[0] = 0;
	lanzado[0] = 0;
	avisos_arranque("WIFID", "el Wi-Fi", 1, reactiva_prueba);
	MIRA(avisos_hoy() == 1, "[arranque seguro] el aviso del driver desactivado llega (sin cuentas: enseguida)");
	dibuja(car, "avisos-arranque-seguro");
	MIRA(avisos_boton_xy(0, 1, &x, &y) && avisos_pulsa(x, y) && !strcmp(reactivado, "WIFID") && !lanzado[0],
	     "[arranque seguro] «Volver a activarlo»: se le pide al núcleo con el nombre del driver (no se lanza ninguna orden)");
	avisos_sesion(-2);
	reactivado[0] = 0;
	avisos_arranque("WDDMD", "el driver de gráficos del fabricante", 0, reactiva_prueba);
	MIRA(avisos_hoy() == 0, "[arranque seguro] con la pantalla de entrada, espera");
	avisos_sesion(1000);
	MIRA(avisos_hoy() == 1 && avisos_boton_xy(0, 2, &x, &y) && avisos_pulsa(x, y) && !reactivado[0],
	     "[arranque seguro] al entrar alguien, sale; «Aceptar» no vuelve a activar nada");
	printf("avisos: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
