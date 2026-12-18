/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/vigia.c - Hispa-64: el vigía de las
 * actualizaciones (rama h64-aviso-actualizar; docs/64/HISPA-64.md, sección
 * 77). Con Hispa-64 instalado, VENTANAS arranca «ACTUALIZAR --vigia», que
 *
 *  - una vez al día (y al arrancar, si hace más de un día de la última vez)
 *    baja SOLO el catálogo, CATALOGO.TXT y CATALOGO.FIR, de donde lo baja
 *    ACTUALIZAR (https://actualiza.hispados.es/64/, o /sistema/ACTUALIZA.URL);
 *  - comprueba las firmas ([0.17] las dos: Ed25519 y ML-DSA-65, con
 *    «caduca=»; catalogo_de de actualizar.c) con las claves de la familia: las mismas de
 *    ACTUALIZAR) y la serie (que no sea más vieja que la conocida: la de
 *    /sistema/ACTUALIZA.SER y la última que ha visto él), y lo compara con
 *    lo instalado (la versión de la copia en marcha y los paquetes);
 *  - si hay algo nuevo, lo aconseja con un aviso del escritorio («Hay N
 *    actualizaciones», con «Instalar ahora», que abre ACTUALIZAR como
 *    «Actualizar…» del menú Inicio, y «Más tarde»). Nunca baja ni instala
 *    nada más: eso lo hace ACTUALIZAR cuando el usuario dice que sí;
 *  - no repite el mismo aviso: apunta de qué ha avisado (el sistema y los
 *    paquetes, con sus versiones) y solo vuelve a avisar si sale algo más
 *    nuevo;
 *  - sin red (o con «sinred»), con el servidor caído o sin respuesta, se
 *    calla (solo al registro) y lo intenta otra vez dentro de una hora; con
 *    la firma mala, la serie vieja o algo que no es un catálogo, no avisa de
 *    nada y lo apunta en el registro con la razón;
 *  - con «Mirar cada día si hay actualizaciones» apagado (Ajustes ›
 *    Actualizaciones: «ACTUALIZAR mirar no»), no mira nada.
 *
 * Los privilegios, separados: el vigía empieza como uid 0 (lo arranca
 * VENTANAS) porque lee el estado de lo instalado (la llamada 600) y apunta
 * en /sistema; lo de la red (curl y TLS, lo que lee lo que manda otro) lo
 * hace un hijo que antes deja de ser nadie con privilegios (setgroups,
 * setresgid y setresuid a 65534, y comprueba que no puede volver) y le pasa
 * al padre, por una tubería, solo los octetos del catálogo y de la firma.
 * La firma la mira el padre, antes de leer nada de lo que dice el catálogo.
 *
 * Lo guardado, en /sistema (solo lo escribe uid 0):
 *   ACTUALIZA.CFG   «mirar=si|no» (sin el archivo: sí)
 *   ACTUALIZA.AVI   el estado: cuándo se miró, la serie, de qué se avisó y
 *                   cuándo, y lo último que se vio (lo enseña Ajustes)
 *   ACTUALIZA.REG   el registro (con la fecha; a los 64 KB pasa a .RE1)
 * Lo que hace, también por la salida («ACTUALIZAR: vigía: ...»).
 *
 *   ACTUALIZAR --vigia           el vigía (uno solo: flock de /casa/.hispa/actualizar-vigia.lck)
 *   ACTUALIZAR --vigia --una     mirar una vez, ahora, y acabar
 *   ACTUALIZAR mirar [si|no]     (administrador) encender o apagar el vigía
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stddef.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <curl/curl.h>
#include "disco.h"
#include "ui.h"
#include "avisa.h"
#include "actualizar.h"

#define CFG SIS "/ACTUALIZA.CFG"
#define AVI SIS "/ACTUALIZA.AVI"
#define REG SIS "/ACTUALIZA.REG"
#define REG_VIEJO SIS "/ACTUALIZA.RE1"
#define REG_MAX (64 * 1024)
#define UID_NADIE 65534
#define DIA (24 * 3600)
#define RATO 600		/* cada cuánto mira si toca (s) */
#define REINTENTO 3600		/* sin red o sin servidor: otra vez dentro de una hora */
#define PLAZO_HIJO 240		/* lo más que puede tardar el hijo en bajar el catálogo (s) */
#define CAT_MAX TOPE_CATALOGO
#define CANDADO "/casa/.hispa/actualizar-vigia.lck"	/* [B6] (solo uid 0, con cuentas) */

static int candado = -1;		/* el socket de «uno solo» (el hijo lo cierra) */
static struct {
	time_t mirado, avisado_t;
	uint64_t serie;
	char avisado[400];	/* de qué se avisó: «sistema 0.17.0;hola 1.1» */
	char resultado[400];	/* lo último que se vio, para Ajustes */
} est;

/* ---- el registro ---- */
static void apunta(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void apunta(const char *f, ...)
{
	char t[700], l[760];
	va_list a;
	time_t ahora = time(NULL);
	struct tm tm;
	struct stat st;
	int fd;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	fprintf(stderr, "ACTUALIZAR: vigía: %s\n", t);
	localtime_r(&ahora, &tm);
	snprintf(l, sizeof l, "%04d-%02d-%02d %02d:%02d:%02d %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec,
		 t);
	if (!stat(REG, &st) && st.st_size > REG_MAX) {
		unlink(REG_VIEJO);
		rename(REG, REG_VIEJO);
	}
	fd = open(REG, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd >= 0) {
		if (write(fd, l, strlen(l)) < 0)
			fprintf(stderr, "ACTUALIZAR: vigía: no se puede apuntar en %s (%s)\n", REG, strerror(errno));
		close(fd);
	}
}

/* lo mismo, pero solo si ha cambiado (lo que se repite cada rato: sin red, apagado) */
static char ultimo_[300];

static void apunta_si_cambia(const char *t)
{
	if (strcmp(ultimo_, t)) {
		snprintf(ultimo_, sizeof ultimo_, "%s", t);
		apunta("%s", t);
	}
}

/* ---- lo guardado ---- */
static void lee_valor(const char *txt, const char *clave, char *d, size_t cabe)
{
	size_t l = strlen(clave);
	const char *p;

	d[0] = 0;
	for (p = txt; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL)
		if (!strncmp(p, clave, l) && p[l] == '=') {
			size_t k = strcspn(p + l + 1, "\r\n");

			if (k >= cabe)
				k = cabe - 1;
			memcpy(d, p + l + 1, k);
			d[k] = 0;
			return;
		}
}

static void lee_est(void)
{
	size_t n;
	uint8_t *d = lee_todo(AVI, &n);
	char v[64];

	/* ([B5] renombrar encima no es atómico en Hispa-64: si se fue la luz
	 * entre borrar ACTUALIZA.AVI y renombrar, está el .nue, entero) */
	if (!d)
		d = lee_todo(AVI ".nue", &n);
	memset(&est, 0, sizeof est);
	if (!d)
		return;
	lee_valor((char *)d, "mirado", v, sizeof v);
	est.mirado = (time_t)strtoll(v, NULL, 10);
	lee_valor((char *)d, "avisado_cuando", v, sizeof v);
	est.avisado_t = (time_t)strtoll(v, NULL, 10);
	lee_valor((char *)d, "serie", v, sizeof v);
	est.serie = strtoull(v, NULL, 10);
	lee_valor((char *)d, "avisado", est.avisado, sizeof est.avisado);
	lee_valor((char *)d, "resultado", est.resultado, sizeof est.resultado);
	free(d);
}

static void guarda_est(void)
{
	char t[1200];
	int n;

	n = snprintf(t, sizeof t, "mirado=%lld\nserie=%llu\navisado=%s\navisado_cuando=%lld\nresultado=%s\n", (long long)est.mirado,
		     (unsigned long long)est.serie, est.avisado, (long long)est.avisado_t, est.resultado);
	if (n > 0 && (escribe_todo(AVI ".nue", t, (size_t)n) || rename(AVI ".nue", AVI)))
		fprintf(stderr, "ACTUALIZAR: vigía: no se puede guardar %s (%s)\n", AVI, strerror(errno));
	sync();		/* (que llegue al disco aunque se vaya la luz) */
}

/* «mirar=no» en ACTUALIZA.CFG: apagado (sin el archivo, encendido) */
static int mirar_encendido(void)
{
	size_t n;
	uint8_t *d = lee_todo(CFG, &n);
	char v[16];

	if (!d)
		return 1;
	lee_valor((char *)d, "mirar", v, sizeof v);
	free(d);
	return strcmp(v, "no") != 0;
}

/* ---- la red: ¿hay algo por donde salir? ---- */
/* 0: ninguna tarjeta (solo «lo»: sin tarjetas o con «sinred»); 1: alguna,
 * pero sin IP ni puerta de enlace todavía; 2: con salida (una ruta por omisión) */
static int hay_red(void)
{
	size_t n;
	uint8_t *d = lee_todo("/proc/net/dev", &n);
	char *p;
	int tarjetas = 0, ruta = 0;

	if (d) {
		for (p = strchr((char *)d, '\n'); p; p = strchr(p + 1, '\n')) {
			char nombre[32];

			if (sscanf(p + 1, " %31[^:]:", nombre) == 1 && strcmp(nombre, "lo") && !strchr(nombre, '|'))
				tarjetas++;
		}
		free(d);
	}
	if (!tarjetas)
		return 0;
	d = lee_todo("/proc/net/route", &n);
	if (d) {
		for (p = strchr((char *)d, '\n'); p; p = strchr(p + 1, '\n')) {
			char nombre[32], dest[16];

			if (sscanf(p + 1, "%31s %15s", nombre, dest) == 2 && strcmp(nombre, "lo") && !strcmp(dest, "00000000"))
				ruta = 1;
		}
		free(d);
	}
	return ruta ? 2 : 1;
}

/* ---- el hijo sin privilegios: baja el catálogo y su firma ---- */
static int escribe_fd(int fd, const void *d, size_t n)
{
	size_t h = 0;

	while (h < n) {
		ssize_t r = write(fd, (const char *)d + h, n - h);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		h += (size_t)r;
	}
	return 0;
}

static void __attribute__((noreturn)) hijo(int fd)
{
	uint8_t *cat, *fir;
	size_t n = 0, nf = 0;
	char t[160];
	uid_t r, e, s;

	gid_t gr, ge, gs, gg[4];
	int k;

	/* [informativo] nada abierto de más (el candado, lo heredado de
	 * VENTANAS...): solo 0, 1, 2 y la tubería */
	for (k = 3; k < 1024; k++)
		if (k != fd)
			close(k);
	/* fuera los privilegios, y que no se puedan recuperar (y [informativo]
	 * comprobado también el gid y que no quedan grupos) */
	if (setgroups(0, NULL) || setresgid(UID_NADIE, UID_NADIE, UID_NADIE) || setresuid(UID_NADIE, UID_NADIE, UID_NADIE) ||
	    getresuid(&r, &e, &s) || r != UID_NADIE || e != UID_NADIE || s != UID_NADIE || getresgid(&gr, &ge, &gs) || gr != UID_NADIE ||
	    ge != UID_NADIE || gs != UID_NADIE || getgroups(4, gg) != 0 || setresuid(0, 0, 0) == 0 || setuid(0) == 0) {
		snprintf(t, sizeof t, "E otro no se pueden quitar los privilegios (%s)\n", strerror(errno));
		escribe_fd(fd, t, strlen(t));
		_exit(1);
	}
	fprintf(stderr, "ACTUALIZAR: vigía: el catálogo lo baja un proceso sin privilegios (uid %d, gid %d)\n", (int)getuid(), (int)getgid());
	if (chdir("/") < 0)
		_exit(1);
	/* [B4] lo que puede gastar (en Linux; el núcleo de Hispa-64 acepta
	 * RLIMIT_AS sin aplicarlo todavía: el tope de verdad es el de al_escribir)
	 * y pocos descriptores (ese sí lo aplica) */
	{
		struct rlimit rl = { 256UL << 20, 256UL << 20 }, rf = { 64, 64 };

		setrlimit(RLIMIT_AS, &rl);
		setrlimit(RLIMIT_NOFILE, &rf);
	}
	curl_global_init(CURL_GLOBAL_DEFAULT);
	cat = baja_mem("CATALOGO.TXT", &n);
	fir = cat ? baja_mem("CATALOGO.FIR", &nf) : NULL;
	if (!cat || !fir) {
		if (ultimo_fallo == 3)
			snprintf(t, sizeof t, "E otro %s pasa del tope (%d octetos)\n", cat ? "CATALOGO.FIR" : "CATALOGO.TXT", cat ? TOPE_FIRMA : TOPE_CATALOGO);
		else if (ultimo_fallo == 2)
			snprintf(t, sizeof t, "E servidor el servidor contesta %ld a %s\n", ultimo_codigo, cat ? "CATALOGO.FIR" : "CATALOGO.TXT");
		else
			snprintf(t, sizeof t, "E red no se llega al servidor\n");
		escribe_fd(fd, t, strlen(t));
		_exit(1);
	}
	if (n > CAT_MAX || nf > TOPE_FIRMA) {
		snprintf(t, sizeof t, "E otro el catálogo es demasiado grande (%zu octetos)\n", n);
		escribe_fd(fd, t, strlen(t));
		_exit(1);
	}
	snprintf(t, sizeof t, "C %zu %zu\n", n, nf);
	if (escribe_fd(fd, t, strlen(t)) || escribe_fd(fd, cat, n) || escribe_fd(fd, fir, nf))
		_exit(1);
	_exit(0);
}

/* [B3] recoger al hijo con plazo: si ha cerrado la tubería pero no acaba
 * (o no la cierra), a los 10 s SIGKILL, y otros 5 s como mucho; sin esto, el
 * vigía se quedaba colgado con el candado cogido. 0 recogido, -1 no */
static int espera_hijo(pid_t h, int *st)
{
	int i;

	for (i = 0; i < 150; i++) {
		pid_t r = waitpid(h, st, WNOHANG);

		if (r == h)
			return 0;
		if (r < 0 && errno != EINTR)
			return -1;
		if (i == 100) {
			apunta("el que baja no acaba: se le para (SIGKILL)");
			kill(h, SIGKILL);
		}
		usleep(100000);
	}
	apunta("el que baja no se ha podido recoger (proceso %d)", (int)h);
	*st = -1;
	return -1;
}

/* [B1, B2] la razón que manda el hijo: hasta n octetos (y como mucho 200),
 * sin caracteres de control (un salto de línea metería líneas falsas en el
 * registro); lo que no se ve, «?» */
static void razon_limpia(char *d, size_t cabe, const char *o, size_t n)
{
	size_t k = 0, i;

	if (!cabe)
		return;
	if (n > 200)
		n = 200;
	for (i = 0; i < n && o[i] && k + 1 < cabe; i++) {
		unsigned char c = (unsigned char)o[i];

		d[k++] = (c < 0x20 || c == 0x7f) ? '?' : (char)c;
	}
	d[k] = 0;
	if (!k)
		snprintf(d, cabe, "sin razón");
}

/* lo que manda el hijo, con su plazo. 0 bien (cat y fir, con un 0 detrás);
 * -1 sin red o el servidor (por_que); -2 otro fallo */
static int baja_catalogo(uint8_t **cat, size_t *n, uint8_t **fir, size_t *nf, char *por_que, size_t cabe)
{
	int p[2], st = 0, r = -2;
	pid_t h;
	uint8_t *b = NULL;
	size_t lleva = 0, tiene = 0;
	time_t hasta = time(NULL) + PLAZO_HIJO;

	*cat = *fir = NULL;
	snprintf(por_que, cabe, "sin respuesta");
	if (pipe2(p, O_CLOEXEC))
		return -2;
	fflush(stderr);
	h = fork();
	if (h < 0) {
		close(p[0]);
		close(p[1]);
		snprintf(por_que, cabe, "no se puede arrancar el que baja (%s)", strerror(errno));
		return -2;
	}
	if (h == 0) {
		close(p[0]);
		hijo(p[1]);
	}
	close(p[1]);
	for (;;) {
		struct pollfd pf = { p[0], POLLIN, 0 };
		time_t ahora = time(NULL);
		ssize_t k;

		if (ahora >= hasta) {
			snprintf(por_que, cabe, "el que baja no ha acabado en %d s: se le para", PLAZO_HIJO);
			kill(h, SIGKILL);
			break;
		}
		if (poll(&pf, 1, (int)(hasta - ahora) * 1000) <= 0)
			continue;
		if (tiene - lleva < 65536) {
			uint8_t *x;

			if (tiene > CAT_MAX + TOPE_FIRMA + 64)	/* [0.17, H17-2] el catálogo, la firma y la cabecera «C n nf» */
				break;
			x = realloc(b, tiene + 65536 + 1);
			if (!x)
				break;
			b = x;
			tiene += 65536;
		}
		k = read(p[0], b + lleva, tiene - lleva);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			break;
		lleva += (size_t)k;
	}
	close(p[0]);
	espera_hijo(h, &st);
	if (b && lleva > 2) {
		size_t a, f;
		char *nl;

		b[lleva] = 0;
		nl = memchr(b, '\n', lleva);
		if (b[0] == 'E' && nl) {
			/* [B1, B2] solo «E red », «E servidor » y «E otro », hasta el
			 * salto de línea, con largo máximo y sin caracteres de control:
			 * ni leer más allá del final ni meter líneas en ACTUALIZA.REG */
			size_t pre = !strncmp((char *)b, "E red ", 6) ? 6 : !strncmp((char *)b, "E servidor ", 11) ? 11 : !strncmp((char *)b, "E otro ", 7) ? 7 : 0;

			*nl = 0;
			if (!pre) {
				snprintf(por_que, cabe, "lo que ha mandado el que baja no se entiende");
			} else {
				razon_limpia(por_que, cabe, (char *)b + pre, (size_t)(nl - (char *)b) - pre);
				if (pre != 7)
					r = -1;
			}
		} else if (b[0] == 'C' && nl && sscanf((char *)b, "C %zu %zu", &a, &f) == 2 && a <= CAT_MAX && f <= TOPE_FIRMA &&
			   (size_t)(nl - (char *)b) + 1 + a + f == lleva && WIFEXITED(st) && WEXITSTATUS(st) == 0) {
			uint8_t *c = malloc(a + 1), *g = malloc(f + 1);

			if (c && g) {
				memcpy(c, nl + 1, a);
				c[a] = 0;
				memcpy(g, nl + 1 + a, f);
				g[f] = 0;
				*cat = c;
				*n = a;
				*fir = g;
				*nf = f;
				r = 0;
			} else {
				free(c);
				free(g);
			}
		} else {
			snprintf(por_que, cabe, "lo que ha mandado el que baja no se entiende");
		}
	}
	free(b);
	return r;
}

/* ---- lo instalado frente al catálogo ---- */
static void anade(char *d, size_t cabe, const char *sep, const char *t)
{
	size_t l = strlen(d);

	snprintf(d + l, cabe - l, "%s%s", l ? sep : "", t);
}

/* cuántas hay; «lista» (para no repetir: «sistema 0.17.0;hola 1.1») y el texto del aviso */
static int pendientes(char *lista, size_t cl, char *texto, size_t ct)
{
	char ranura[8] = "", otra[4], r[300], ahora[32] = "?", t[200], paqs[300] = "";
	size_t k;
	uint8_t *v;
	int n = 0, np = 0, i, sistema = 0;

	lista[0] = texto[0] = 0;
	estado_de("ranura", ranura, sizeof ranura);
	snprintf(otra, sizeof otra, "%s", !strcmp(ranura, "A") ? "B" : "A");
	snprintf(r, sizeof r, SIS "/boot/%s/VERSION", ranura);
	v = lee_todo(r, &k);
	if (v) {
		snprintf(ahora, sizeof ahora, "%s", (char *)v);
		ahora[strcspn(ahora, "\r\n")] = 0;
		free(v);
	}
	if (sis_ver[0] && compara_versiones(sis_ver, ahora) > 0) {
		char probar[8] = "", nueva[8] = "", en_otra[32] = "";

		/* ¿ya está escrita en la otra copia, a la espera de reiniciar? */
		grubenv_lee(SIS "/boot/grubenv", "probar", probar, sizeof probar);
		grubenv_lee(SIS "/boot/grubenv", "nueva", nueva, sizeof nueva);
		snprintf(r, sizeof r, SIS "/boot/%s/VERSION", otra);
		v = lee_todo(r, &k);
		if (v) {
			snprintf(en_otra, sizeof en_otra, "%s", (char *)v);
			en_otra[strcspn(en_otra, "\r\n")] = 0;
			free(v);
		}
		if (!strcmp(probar, "1") && !strcmp(nueva, otra) && !strcmp(en_otra, sis_ver)) {
			apunta("Hispa-64 %s ya está en la copia %s, a la espera de reiniciar: no se cuenta", sis_ver, otra);
		} else {
			sistema = 1;
			n++;
			snprintf(t, sizeof t, "sistema %s", sis_ver);
			anade(lista, cl, ";", t);
		}
	}
	for (i = 0; i < n_paq; i++) {
		char ver[24];

		if (instalado(paq[i].nombre, ver, sizeof ver) && compara_versiones(paq[i].version, ver) > 0) {
			n++;
			np++;
			snprintf(t, sizeof t, "%s %s", paq[i].nombre, paq[i].version);
			anade(lista, cl, ";", t);
			anade(paqs, sizeof paqs, ", ", t);
		}
	}
	if (sistema)
		snprintf(texto, ct, "Hispa-64 %s (ahora tiene la %s)", sis_ver, ahora);
	if (np) {
		snprintf(t, sizeof t, "%s%d %s (%s)", sistema ? " y " : "", np, np == 1 ? "paquete" : "paquetes", paqs);
		anade(texto, ct, "", t);
	}
	if (n)
		anade(texto, ct, "", ". No se baja ni se instala nada hasta que lo diga.");
	return n;
}

/* ---- el aviso ---- */
static int avisa_de(int n, const char *texto)
{
	char titulo[80];
	avisa_dato d;

	snprintf(titulo, sizeof titulo, n == 1 ? "Hay 1 actualización" : "Hay %d actualizaciones", n);
	memset(&d, 0, sizeof d);
	d.programa = "Actualizaciones";
	d.icono = AV_DESCARGA;
	d.titulo = titulo;
	d.texto = texto;
	d.boton[0] = "Instalar ahora";
	d.boton[1] = "Más tarde";
	d.orden[0] = "/ACTUALIZAR=--ventana";	/* (VENTANAS: «Actualizar…» del menú Inicio) */
	d.orden[2] = "/AJUSTES=actualizaciones";	/* (un clic en el aviso: dónde mirarlo, sin instalar nada) */
	d.clave = "actualizaciones";
	d.sesion = 1;
	return avisa_envia(&d, 0);
}

/* ---- mirar una vez ---- */
static int n_por_avisar;	/* lo visto que aún no se ha podido avisar (sin escritorio) */
static char texto_por_avisar[400], lista_por_avisar[400];

/* 0 mirado (con o sin novedades); 1 sin red o sin servidor (otra vez dentro
 * de una hora); 2 otro fallo; 3 [informativo de la revisión] un catálogo que
 * no vale (la firma, la serie): no cuenta como mirado, otra vez dentro de una
 * hora (por si lo arreglan en el servidor) */
static int mira(void)
{
	uint8_t *cat, *fir;
	size_t n, nf;
	char por_que[300], lista[400], texto[400];
	uint64_t vista = 0, ser_sis = 0;
	int r, k;

	r = hay_red();
	if (r == 0) {
		apunta_si_cambia("sin tarjetas de red (o arrancado con «sinred»): no se mira");
		return 1;
	}
	if (r == 1) {
		apunta_si_cambia("sin red todavía (ninguna tarjeta con salida): no se mira");
		return 1;
	}
	pon_base(NULL);
	apunta("se mira el catálogo de %s", base);
	r = baja_catalogo(&cat, &n, &fir, &nf, por_que, sizeof por_que);
	if (r == -1) {
		apunta("no se ha podido mirar (%s): callado; otra vez dentro de una hora", por_que);
		return 1;
	}
	if (r) {
		apunta("no se ha podido mirar (%s): callado; otra vez dentro de una hora", por_que);
		return 2;
	}
	k = catalogo_de(cat, n, fir, nf);
	free(cat);
	free(fir);
	if (k == -1) {
		apunta("MAL: la firma del catálogo no es buena (con %s: %s): no se avisa de nada", nombre_clave, cat_corto);
		snprintf(est.resultado, sizeof est.resultado, "el catálogo no tenía las firmas buenas: no se ha usado");
		return 3;
	}
	if (k == -3) {
		/* [0.17] caducado (o sin «caduca=»): alguien sirve un catálogo viejo
		 * para esconder las actualizaciones, o no se ha vuelto a firmar */
		apunta("MAL: el catálogo no vale (%s): no se avisa de nada", cat_corto);
		snprintf(est.resultado, sizeof est.resultado, "el catálogo estaba caducado: no se ha usado");
		return 3;
	}
	if (k == -2) {
		apunta("MAL: con las firmas buenas, pero no es un catálogo de Hispa-64: no se avisa de nada");
		snprintf(est.resultado, sizeof est.resultado, "lo bajado no era un catálogo de Hispa-64");
		return 3;
	}
	/* la serie: ni más baja que la de ACTUALIZAR ni que la última vista aquí */
	ser_sis = lee_serie();	/* ([B5] la mayor de ACTUALIZA.SER y ACTUALIZA.SNU) */
	vista = ser_sis > est.serie ? ser_sis : est.serie;
	if (serie < vista) {
		apunta("MAL: la serie del catálogo baja (%llu < %llu): no se avisa de nada (¿alguien quiere volver a versiones viejas?)",
		       (unsigned long long)serie, (unsigned long long)vista);
		snprintf(est.resultado, sizeof est.resultado, "el catálogo era más viejo que el último: no se ha usado");
		return 3;
	}
	est.serie = serie;
	if (serie > ser_sis && escribe_serie(serie))
		apunta("MAL: no se puede apuntar la serie %llu en ACTUALIZA.SER (%s): sigue la de ACTUALIZA.AVI", (unsigned long long)serie,
		       strerror(errno));
	if (cat_vigencia)
		apunta("aviso: %s", cat_corto[0] ? cat_corto : cat_por);
	apunta("el catálogo, con sus dos firmas buenas (Ed25519 y ML-DSA-65, %s): serie %llu; el sistema %s; %d paquetes", nombre_clave,
	       (unsigned long long)serie, sis_ver[0] ? sis_ver : "(ninguno)", n_paq);
	k = pendientes(lista, sizeof lista, texto, sizeof texto);
	n_por_avisar = 0;
	if (k == 0) {
		apunta("al día: nada que avisar");
		snprintf(est.resultado, sizeof est.resultado, "al día");
		est.avisado[0] = 0;
		return 0;
	}
	snprintf(est.resultado, sizeof est.resultado, "hay %d: %s", k, lista);
	if (!strcmp(lista, est.avisado)) {
		char f[32] = "";
		struct tm tm;

		localtime_r(&est.avisado_t, &tm);
		strftime(f, sizeof f, "%d/%m/%Y a las %H:%M", &tm);
		apunta("hay %d (%s), las mismas de las que se avisó el %s: no se repite", k, lista, f);
		return 0;
	}
	n_por_avisar = k;
	snprintf(texto_por_avisar, sizeof texto_por_avisar, "%s", texto);
	snprintf(lista_por_avisar, sizeof lista_por_avisar, "%s", lista);
	return 0;
}

/* el aviso pendiente, si lo hay: 1 avisado, 0 nada que avisar, -1 sin escritorio */
static int avisa_pendiente(void)
{
	if (!n_por_avisar)
		return 0;
	if (avisa_de(n_por_avisar, texto_por_avisar)) {
		apunta_si_cambia("sin escritorio para avisar: se intenta luego");
		return -1;
	}
	if (n_por_avisar == 1)
		apunta("avisado: «Hay 1 actualización» — %s (%s)", texto_por_avisar, lista_por_avisar);
	else
		apunta("avisado: «Hay %d actualizaciones» — %s (%s)", n_por_avisar, texto_por_avisar, lista_por_avisar);
	snprintf(est.avisado, sizeof est.avisado, "%s", lista_por_avisar);
	est.avisado_t = time(NULL);
	n_por_avisar = 0;
	ultimo_[0] = 0;
	guarda_est();
	return 1;
}

/* ---- ACTUALIZAR mirar [si|no] ---- */
int orden_mirar(const char *si_no)
{
	if (!si_no || !si_no[0]) {
		lee_est();
		printf("Mirar cada día si hay actualizaciones: %s.\n", mirar_encendido() ? "sí" : "no");
		if (est.mirado) {
			char f[32];
			struct tm tm;

			localtime_r(&est.mirado, &tm);
			strftime(f, sizeof f, "%d/%m/%Y a las %H:%M", &tm);
			printf("La última vez que se miró: %s (%s).\n", f, est.resultado[0] ? est.resultado : "-");
		}
		return 0;
	}
	if (strcmp(si_no, "si") && strcmp(si_no, "no")) {
		printf("ACTUALIZAR mirar si | mirar no\n");
		return 2;
	}
	{
		char t[32];

		snprintf(t, sizeof t, "mirar=%s\n", si_no);
		if (escribe_todo(CFG ".nue", t, strlen(t)) || rename(CFG ".nue", CFG)) {
			printf("No se puede guardar %s (%s).\n", CFG, strerror(errno));
			return 1;
		}
	}
	sync();
	apunta("mirar cada día si hay actualizaciones: %s (lo ha cambiado el administrador)", strcmp(si_no, "si") ? "no" : "sí");
	printf("Mirar cada día si hay actualizaciones: %s.\n", strcmp(si_no, "si") ? "no" : "sí");
	return 0;
}

/* ---- el vigía ---- */
int vigia_principal(const char *args)
{
	int una = strstr(args, "--una") != NULL, dicho = 0;
	char sistema[64];
	time_t proximo = 0, inicio = time(NULL);

	ui_inicia("ACTUALIZAR", "Actualizar Hispa-64", 0);
	pon_clave();
	/* (main de la capa «so» ignora SIGCHLD: aquí hay que esperar al hijo) */
	signal(SIGCHLD, SIG_DFL);
	signal(SIGPIPE, SIG_IGN);
	/* [h64-prioridad-foco] (docs/64/HISPA-64.md, sección 85) el vigía, de
	 * fondo (nice 19: FONDO en el núcleo; lo hereda el hijo de la red) */
	setpriority(PRIO_PROCESS, 0, 19);
	if (geteuid() != 0) {
		fprintf(stderr, "ACTUALIZAR: vigía: hace falta empezar como uid 0 (lo arranca VENTANAS); la red la usa un hijo sin privilegios\n");
		return 1;
	}
	if (estado_de("sistema", sistema, sizeof sistema) || !strcmp(sistema, "-")) {
		fprintf(stderr, "ACTUALIZAR: vigía: Hispa-64 no está instalado en este equipo: nada que vigilar\n");
		return 0;
	}
	if (una) {
		int r;

		lee_est();
		if (!mirar_encendido()) {
			apunta("«Mirar cada día si hay actualizaciones» está apagado: no se mira");
			return 0;
		}
		r = mira();
		if (r == 0)
			est.mirado = time(NULL);
		guarda_est();
		if (r == 3)
			r = 0;
		if (r == 0 && n_por_avisar)
			avisa_pendiente();
		return r;
	}
	/* uno solo (aunque VENTANAS arranque otra vez). [B6] Con flock en un
	 * archivo de /casa/.hispa, que con cuentas solo abre uid 0: el socket
	 * abstracto de antes lo podía coger cualquiera (un usuario que lo
	 * atase antes dejaba el equipo sin vigía). El cerrojo se suelta solo
	 * si el vigía muere */
	haz_carpetas("/casa/.hispa");
	candado = open(CANDADO, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (candado < 0) {
		fprintf(stderr, "ACTUALIZAR: vigía: no se puede abrir %s (%s)\n", CANDADO, strerror(errno));
		return 1;
	}
	if (flock(candado, LOCK_EX | LOCK_NB)) {
		fprintf(stderr, "ACTUALIZAR: vigía: ya hay otro en marcha (%s)\n", CANDADO);
		return 0;
	}
	setsid();
	setpriority(PRIO_PROCESS, 0, 10);
	apunta("en marcha (proceso %d): una vez al día mira si hay actualizaciones", (int)getpid());
	sleep(20);		/* (que la red se ponga en marcha: DHCP) */
	for (;;) {
		time_t ahora;
		int dormir = RATO;

		lee_est();
		ahora = time(NULL);
		if (!mirar_encendido()) {
			apunta_si_cambia("«Mirar cada día si hay actualizaciones» está apagado (Ajustes › Actualizaciones): no se mira");
			n_por_avisar = 0;
		} else {
			int toca = !est.mirado || ahora - est.mirado >= DIA;

			if (est.mirado && ahora + 3600 < est.mirado) {
				apunta("el reloj va antes de la última vez que se miró: se mira otra vez");
				toca = 1;
			}
			if (toca && ahora >= proximo) {
				int r = mira();

				if (r == 0) {
					est.mirado = ahora;
					ultimo_[0] = 0;
					dicho = 0;
					guarda_est();
				} else if (r == 3) {
					guarda_est();	/* (lo que se vio, para Ajustes; sin «mirado») */
					proximo = ahora + REINTENTO;
				} else if (r == 2 || hay_red() == 2) {
					proximo = ahora + REINTENTO;	/* (se ha intentado de verdad: dentro de una hora) */
				} else if (ahora - inicio < 15 * 60) {
					dormir = 60;	/* (al arrancar, la red puede tardar: el Wi-Fi) */
				}
			} else if (!toca && !dicho) {
				apunta("mirado hace %lld min: la próxima vez, dentro de %lld h", (long long)((ahora - est.mirado) / 60),
				       (long long)((est.mirado + DIA - ahora + 3599) / 3600));
				dicho = 1;
			}
			avisa_pendiente();
		}
		sleep((unsigned)dormir);
	}
	return 0;
}
