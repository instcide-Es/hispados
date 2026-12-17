/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ajustes/ajustes.c - Hispa-64: AJUSTES, los ajustes del
 * sistema en una sola ventana: el Panel de control de Hispa-Pentium
 * (castel/nucleo32/upanel.cas, con sus secciones de la fecha, el teclado, la
 * red, la energía y el aspecto) llevado a Hispa-64 y mejorado, con el estilo
 * de hoy de la Oficina 64:
 *
 *   - a la izquierda, Buscar (cualquier ajuste por su nombre o lo que hace,
 *     sin mirar mayúsculas ni tildes: «oscuro», «contraseña», «batería»...)
 *     y las secciones; a la derecha, la sección, en tarjetas: el nombre de
 *     cada ajuste, lo que hace (en gris) y su mando (un interruptor con «Sí»
 *     o «No» escrito, un deslizador con su número, botones de elegir con la
 *     marca ✓ en el elegido, un botón);
 *   - lo que se cambia se pone al momento (el tema, la letra, el brillo, el
 *     vol_act) y se guarda por usuario (en $HOME/.config); lo que pide ser
 *     administrador pasa por ADMIN, que pregunta la contraseña en su ventana;
 *   - las secciones: Pantalla y aspecto (la resolución, el tamaño de la
 *     letra, claro u oscuro, el brillo), Red y Wi-Fi (cada tarjeta con su IP,
 *     el Wi-Fi con su red y la señal en número; «Elegir red…» abre REDWIFI),
 *     Sonido (el vol_act general de /dev/mixer, silenciar, probar),
 *     Fecha y hora (la zona de Madrid con el horario de verano: cuándo
 *     cambia; poner en hora por Internet con NTP), Teclado (el español, con
 *     un sitio para probar la ñ, @, € y \), Usuarios (quién hay, cambiar la
 *     contraseña, una cuenta nueva), Energía y batería (lo que queda, si
 *     carga, suspender), Actualizaciones (la versión; ACTUALIZAR o
 *     INSTALAR; [h64-aviso-actualizar] «Mirar cada día si hay
 *     actualizaciones», el vigía de ACTUALIZAR, y lo que vio la última vez)
 *     y Acerca de (el procesador, la memoria, la pantalla, los discos; y
 *     [h64-acerca-de] «Acerca de Hispa-64…», el cuadro del sistema: ACERCA).
 * Nada se distingue solo por el color (Carlos es daltónico): la sección
 * elegida va en negrita con una raya, lo elegido con ✓, lo encendido con
 * «Sí» escrito, la señal y la batería con su número.
 *
 *   AJUSTES [SECCIÓN]     (pantalla, red, sonido, fecha, teclado, usuarios,
 *                          energia, actualizaciones, acerca)
 * Lo que pasa lo dice por la salida («ajustes: ...»: lo miran las pruebas).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "so.h"
#include "lienzo.h"
#include "letras.h"
#include "texto.h"
#include "ui.h"
#include "tema.h"
#include "hoy.h"
#include "piezas.h"
#include "ops.h"
#include "wifi64.h"

extern char **environ;
const char ofi_programa[] = "AJUSTES";
void cu_cuenta_de_(const char *v, char *d);

#ifndef SOUND_MIXER_READ_VOLUME
#define SOUND_MIXER_READ_VOLUME 0x80044D00
#define SOUND_MIXER_WRITE_VOLUME 0xC0044D00
#endif

/* ---- las secciones ---- */
enum { S_PANTALLA, S_RED, S_SONIDO, S_FECHA, S_TECLADO, S_USUARIOS, S_ENERGIA, S_ACTUALIZA, S_ACERCA, S_N };
static const char *SECC[S_N] = { "Pantalla y aspecto", "Red y Wi-Fi", "Sonido", "Fecha y hora", "Teclado", "Usuarios",
	"Energía y batería", "Actualizaciones", "Acerca de este equipo" };
static const char *SECC_ARG[S_N] = { "pantalla", "red", "sonido", "fecha", "teclado", "usuarios", "energia", "actualizaciones", "acerca" };
static const int SECC_IC[S_N] = { PI_PANTALLA, PI_WIFI, PI_SONIDO, PI_RELOJ, PI_TECLADO, PI_USUARIOS, PI_ENERGIA, PI_ACTUALIZA, PI_ACERCA };

/* ---- lo que se ve: las filas de una sección ---- */
enum { F_TITULO, F_INFO, F_INTERRUPTOR, F_DESLIZADOR, F_OPCIONES, F_BOTON, F_CAMPO, F_GRANDE };
enum {
	A_NADA, A_TEMA, A_LETRA, A_BRILLO, A_VOLUMEN, A_SILENCIO, A_PROBAR, A_WIFI_ELEGIR, A_WIFI_DESCONECTA,
	A_NTP, A_CLAVE, A_NUEVO_USUARIO, A_SUSPENDER, A_ACTUALIZAR, A_INSTALAR, A_TECLADO_PRUEBA, A_REDWIFI_RECARGA,
	A_COPIAR_INFO, A_ACERCA_SISTEMA, A_MIRAR, A_RESOLUCION, A_RES_CONSERVAR
};
typedef struct {
	int tipo, accion, sec;
	char titulo[120];
	char texto[400];	/* (lo de debajo, en gris; o el valor de F_INFO) */
	const char *opciones;	/* F_OPCIONES: «Claro|Oscuro» */
	const char *claves;	/* para buscar */
	int valor, max, apagado, debajo;
	const char *unidad;
	const char *boton;
} fila;
#define MAX_FILAS 64
static fila F[MAX_FILAS];
static int nf;

/* ---- el estado ---- */
static int V, AN, AL, sucio = 1, sec = S_PANTALLA;
static lienzo L;
static campo cbusca, prueba_teclado;
static int zona;		/* 0 la lista; 1 Buscar; 2 el campo de probar el teclado; 3 el contenido */
static int foco = -1;		/* la fila con el teclado (en el contenido) */
static int desp;		/* lo corrido del contenido */
static int alto_contenido;
static int encima_que, encima_cual, arrastra_fila = -1;
static char aviso[300];
static u32 aviso_t;
/* lo de fuera */
static int vol_act = -1, volumen_antes = 80, silencio;
static struct {
	int hay, baterias, pct, cable, cargando, minutos, brillo, suspender;
} en;
static pid_t hijo_admin;
static char hijo_que[80];

/* ---- las zonas (para el ratón) ---- */
#define MAX_Z 300
static struct {
	int x, y, an, al, que, cual;
} Z[MAX_Z];
static int nz;
enum { Z_NADA, Z_SECCION, Z_BUSCA, Z_FILA, Z_OPCION, Z_DESLIZA, Z_INTERRUPTOR, Z_BOTON, Z_CAMPO, Z_RESULTADO };

static void zona_pon(int x, int y, int an, int al, int que, int cual)
{
	if (nz < MAX_Z) {
		Z[nz].x = x;
		Z[nz].y = y;
		Z[nz].an = an;
		Z[nz].al = al;
		Z[nz].que = que;
		Z[nz].cual = cual;
		nz++;
	}
}

static int zona_en(int x, int y, int *cual)
{
	int i;

	for (i = nz - 1; i >= 0; i--)
		if (x >= Z[i].x && x < Z[i].x + Z[i].an && y >= Z[i].y && y < Z[i].y + Z[i].al) {
			*cual = Z[i].cual;
			return Z[i].que;
		}
	*cual = 0;
	return Z_NADA;
}

static void avisa(const char *t)
{
	copia(aviso, t, sizeof aviso);
	aviso_t = so_tics();
	sucio = 1;
	dice("ajustes: aviso: %s", t);
}

/* ---- lanzar programas ---- */
static int programa(const char *p, char *r, u32 cabe)
{
	const char *d = getenv("AJUSTES_PROGRAMAS");

	if (d && d[0])
		fmt(r, cabe, "%s/%s", d, p);
	else
		fmt(r, cabe, "/%s", p);
	return !access(r, X_OK);
}

static pid_t lanza(char *const *argv)
{
	char r[300];
	pid_t h;
	char *a[12];
	int i;

	dice("ajustes: lanza %s%s%s", argv[0], argv[1] ? " " : "", argv[1] ? argv[1] : "");
	if (!programa(argv[0], r, sizeof r))
		return -1;
	a[0] = r;
	for (i = 1; argv[i] && i < 11; i++)
		a[i] = argv[i];
	a[i] = NULL;
	if (posix_spawn(&h, r, NULL, NULL, a, environ))
		return -1;
	return h;
}

/* como administrador (ADMIN pregunta la contraseña en su ventanita); se
 * espera sin parar la ventana (lo mira cada_rato) */
static void como_admin(const char *que, char *const *argv)
{
	char *a[12];
	int i;

	if (hijo_admin > 0) {
		avisa("Espere: aún está abierto lo de antes.");
		return;
	}
	a[0] = "ADMIN";
	a[1] = "--ventana";
	for (i = 0; argv[i] && i < 9; i++)
		a[2 + i] = argv[i];
	a[2 + i] = NULL;
	hijo_admin = lanza(a);
	copia(hijo_que, que, sizeof hijo_que);
	if (hijo_admin < 0) {
		hijo_admin = 0;
		avisa("No está ADMIN en este sistema.");
	}
}

/* corre un programa con lo dado por su entrada y lo que dice en d (espera) */
static int corre(char *const *argv, const char *entrada, char *d, int cabe)
{
	char r[300];
	int pe[2], ps[2], st = 0, n = 0;
	pid_t h;
	posix_spawn_file_actions_t fa;
	char *a[12];
	int i;

	if (d)
		d[0] = 0;
	if (!programa(argv[0], r, sizeof r))
		return -1;
	if (pipe(pe) || pipe(ps))
		return -1;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, pe[0], 0);
	posix_spawn_file_actions_adddup2(&fa, ps[1], 1);
	posix_spawn_file_actions_adddup2(&fa, ps[1], 2);
	posix_spawn_file_actions_addclose(&fa, pe[1]);
	posix_spawn_file_actions_addclose(&fa, ps[0]);
	a[0] = r;
	for (i = 1; argv[i] && i < 11; i++)
		a[i] = argv[i];
	a[i] = NULL;
	if (posix_spawn(&h, r, &fa, NULL, a, environ)) {
		posix_spawn_file_actions_destroy(&fa);
		close(pe[0]);
		close(pe[1]);
		close(ps[0]);
		close(ps[1]);
		return -1;
	}
	posix_spawn_file_actions_destroy(&fa);
	close(pe[0]);
	close(ps[1]);
	if (entrada && write(pe[1], entrada, strlen(entrada)) < 0)
		dice("ajustes: no se puede escribir a %s", argv[0]);
	close(pe[1]);
	for (;;) {
		char b[512];
		ssize_t k = read(ps[0], b, sizeof b);

		if (k <= 0)
			break;
		if (d && n + k < cabe) {
			memcpy(d + n, b, (size_t)k);
			n += (int)k;
			d[n] = 0;
		}
	}
	close(ps[0]);
	waitpid(h, &st, 0);
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* ---- lo del sistema ---- */
static int valor_de(const char *t, const char *k)
{
	const char *p = t;
	size_t n = strlen(k);

	while ((p = strstr(p, k))) {
		if ((p == t || p[-1] == ' ') && p[n] == '=')
			return atoi(p + n + 1);
		p += n;
	}
	return -1;
}

static void lee_energia(void)
{
	char t[300];
	int fd = open("/dev/energia", O_RDONLY), n;

	en.hay = 0;
	if (fd < 0)
		return;
	n = (int)read(fd, t, sizeof t - 1);
	close(fd);
	if (n <= 0)
		return;
	t[n] = 0;
	en.hay = 1;
	en.baterias = valor_de(t, "baterias");
	en.pct = valor_de(t, "bateria");
	en.cable = valor_de(t, "cable");
	en.cargando = valor_de(t, "cargando");
	en.minutos = valor_de(t, "minutos");
	en.brillo = valor_de(t, "brillo");
	en.suspender = valor_de(t, "suspender");
}

static int orden_energia(const char *o)
{
	int fd = open("/dev/energia", O_WRONLY), r;

	if (fd < 0)
		return -1;
	r = write(fd, o, strlen(o)) == (ssize_t)strlen(o) ? 0 : -1;
	close(fd);
	return r;
}

static const char *conf_sonido(void)
{
	static char r[600];
	const char *h = getenv("HOME");

	fmt(r, sizeof r, "%s/.config/sonido.txt", h && h[0] ? h : "/tmp");
	return r;
}

static void lee_volumen(void)
{
	int fd = open("/dev/mixer", O_RDWR), v = 0;

	vol_act = -1;
	if (fd >= 0) {
		if (!ioctl(fd, SOUND_MIXER_READ_VOLUME, &v))
			vol_act = v & 0xFF;
		close(fd);
	}
	{
		FILE *f = fopen(conf_sonido(), "r");
		char l[80];

		if (f) {
			while (fgets(l, sizeof l, f)) {
				if (!strncmp(l, "silencio=", 9))
					silencio = atoi(l + 9);
				else if (!strncmp(l, "volumen=", 8))
					volumen_antes = atoi(l + 8);
			}
			fclose(f);
		}
	}
}

static void pon_volumen(int v, int guarda)
{
	int fd = open("/dev/mixer", O_RDWR), x;

	if (v < 0)
		v = 0;
	if (v > 100)
		v = 100;
	x = v | v << 8;
	if (fd >= 0) {
		if (ioctl(fd, SOUND_MIXER_WRITE_VOLUME, &x))
			dice("ajustes: el volumen no se deja poner (%s)", strerror(errno));
		close(fd);
	}
	vol_act = v;
	if (guarda) {
		char d[600];
		const char *h = getenv("HOME");
		FILE *f;

		fmt(d, sizeof d, "%s/.config", h && h[0] ? h : "/tmp");
		mkdir(d, 0700);
		f = fopen(conf_sonido(), "w");
		if (f) {
			fprintf(f, "volumen=%d\nsilencio=%d\n", silencio ? volumen_antes : v, silencio);
			fclose(f);
		}
	}
	dice("ajustes: volumen %d%s", v, silencio ? " (en silencio)" : "");
}

/* la zona: de TZ o de /etc/localtime */
static void zona_nombre(char *d, u32 cabe)
{
	char r[300];
	ssize_t n = readlink("/etc/localtime", r, sizeof r - 1);

	if (n > 0) {
		const char *p;

		r[n] = 0;
		p = strstr(r, "zoneinfo/");
		copia(d, p ? p + 9 : r, cabe);
	} else if (getenv("TZ"))
		copia(d, getenv("TZ"), cabe);
	else
		copia(d, "UTC", cabe);
	if (!strcmp(d, "Europe/Madrid"))
		copia(d, "Europa/Madrid (la península y Baleares)", cabe);
	else if (!strcmp(d, "Atlantic/Canary"))
		copia(d, "Atlántico/Canarias", cabe);
	else if (!strncmp(d, "CET-1CEST", 9))
		copia(d, "Europa/Madrid (la península y Baleares)", cabe);
}

static const char *DIAS[] = { "domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado" };
static const char *MESES[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre",
	"noviembre", "diciembre" };

/* el próximo cambio de hora (de verano a invierno o al revés) */
static void cambio_de_hora(char *d, u32 cabe)
{
	time_t t = time(NULL), k;
	struct tm a, b;

	localtime_r(&t, &a);
	for (k = t + 3600; k < t + 370 * 86400; k += 3600) {
		localtime_r(&k, &b);
		if (b.tm_isdst != a.tm_isdst) {
			fmt(d, cabe, "Pasa al horario de %s el %s %d de %s de %d (a las %d:00 serán las %d:00).", b.tm_isdst ? "verano" : "invierno",
			    DIAS[b.tm_wday], b.tm_mday, MESES[b.tm_mon], b.tm_year + 1900, b.tm_isdst ? 2 : 3, b.tm_isdst ? 3 : 2);
			return;
		}
	}
	copia(d, "En esta zona no se cambia la hora.", cabe);
}

/* las tarjetas de red (SIOCGIFCONF) */
static void redes_texto(char *d, u32 cabe)
{
	struct ifconf c;
	struct ifreq q[16];
	int s = socket(AF_INET, SOCK_DGRAM, 0), i, n;

	d[0] = 0;
	if (s < 0)
		return;
	c.ifc_len = sizeof q;
	c.ifc_req = q;
	if (ioctl(s, SIOCGIFCONF, &c)) {
		close(s);
		return;
	}
	n = c.ifc_len / (int)sizeof(struct ifreq);
	for (i = 0; i < n; i++) {
		struct ifreq r;
		char ip[32] = "", mac[32] = "", t[200];
		int fl = 0;

		if (!strcmp(q[i].ifr_name, "lo"))
			continue;
		copia(ip, inet_ntoa(((struct sockaddr_in *)&q[i].ifr_addr)->sin_addr), sizeof ip);
		memset(&r, 0, sizeof r);
		copia(r.ifr_name, q[i].ifr_name, sizeof r.ifr_name);
		if (!ioctl(s, SIOCGIFFLAGS, &r))
			fl = r.ifr_flags;
		memset(&r, 0, sizeof r);
		copia(r.ifr_name, q[i].ifr_name, sizeof r.ifr_name);
		if (!ioctl(s, SIOCGIFHWADDR, &r)) {
			const u8 *m = (const u8 *)r.ifr_hwaddr.sa_data;

			fmt(mac, sizeof mac, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
		}
		fmt(t, sizeof t, "%s%s: %s, IP %s%s%s", d[0] ? "\n" : "", q[i].ifr_name, (fl & IFF_RUNNING) ? "con enlace" : "sin enlace",
		    ip[0] ? ip : "(ninguna)", mac[0] ? ", MAC " : "", mac);
		anade(d, t, cabe);
	}
	close(s);
}

static int wifi_estado(struct w_estado_ui *e)
{
	unsigned n = 0;
	long r = hw_pide(WO_ESTADO, NULL, 0, NULL, 0, e, sizeof *e, &n);

	return r >= 0 && n >= sizeof *e - 200;
}

static void cpu_nombre(char *d, u32 cabe)
{
#if defined(__x86_64__)
	unsigned r[12], i;

	for (i = 0; i < 3; i++) {
		unsigned a = 0x80000002 + i, b, c, dd;

		__asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(dd));
		r[i * 4] = a;
		r[i * 4 + 1] = b;
		r[i * 4 + 2] = c;
		r[i * 4 + 3] = dd;
	}
	{
		char t[49], *p = t;

		memcpy(t, r, 48);
		t[48] = 0;
		while (*p == ' ')
			p++;
		copia(d, p[0] ? p : "(no lo dice)", cabe);
	}
#else
	copia(d, "(no se sabe)", cabe);
#endif
}

/* ---- las filas de cada sección ---- */
static fila *nueva(int s, int tipo, int accion, const char *titulo, const char *claves)
{
	fila *f;

	if (nf >= MAX_FILAS)
		return &F[MAX_FILAS - 1];
	f = &F[nf++];
	memset(f, 0, sizeof *f);
	f->sec = s;
	f->tipo = tipo;
	f->accion = accion;
	copia(f->titulo, titulo, sizeof f->titulo);
	f->claves = claves;
	return f;
}

/* [WDDM] La resolución, con el driver de gráficos del fabricante (el
 * servicio WDDMD; docs/64/HISPA-64.md, sección 75): la llamada 660 del
 * núcleo dice si lo hay, el modo puesto y los que ofrece (15), y le pide
 * otro (17). Sin driver, la pantalla es la del firmware y no se cambia. */
static long wddm660(long op, long a, long b, long c)
{
	long r;
	register long r10 __asm__("r10") = c;
	register long r8 __asm__("r8") = 0;

	__asm__ __volatile__("syscall" : "=a"(r) : "a"(660L), "D"(op), "S"(a), "d"(b), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
	return r;
}

#define RES_MAX 12
static struct {
	int hay;			/* hay driver con la pantalla */
	int an, al;			/* el modo puesto */
	int n, m[RES_MAX][2];		/* los que se ofrecen aquí (hasta 12, de menor a mayor) */
	char opciones[RES_MAX * 16];
	char driver[100];
	int antes_an, antes_al;		/* [conservar] el de antes del último cambio (0: nada pendiente) */
	u32 hasta;			/* cuándo se vuelve al de antes si no se conserva (en tics) */
} res;

static void lee_resolucion(void)
{
	static const int gusta[][2] = { { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 800 }, { 1280, 1024 }, { 1366, 768 },
		{ 1440, 900 }, { 1600, 900 }, { 1680, 1050 }, { 1920, 1080 }, { 1920, 1200 }, { 2560, 1440 } };
	unsigned long long e[8];
	unsigned int modos[128];
	char nom[96];
	int i, j, k, n, vuelta;
	u32 o = 0;

	res.hay = 0;
	res.n = 0;
	memset(e, 0, sizeof e);
	memset(nom, 0, sizeof nom);
	if (wddm660(15, (long)e, (long)modos, (long)nom) != 0 || !e[0] || !e[2])
		return;
	res.hay = 1;
	res.an = (int)e[2];
	res.al = (int)e[3];
	n = (int)e[4] > 64 ? 64 : (int)e[4];
	nom[95] = 0;
	copia(res.driver, nom, sizeof res.driver);
	/* primero los de siempre; luego, si queda sitio, los demás; y el puesto, seguro */
	for (vuelta = 0; vuelta < 3; vuelta++)
		for (i = 0; i < n && res.n < RES_MAX; i++) {
			int an = (int)modos[i * 2], al = (int)modos[i * 2 + 1], es = 0;

			for (j = 0; j < (int)(sizeof gusta / sizeof gusta[0]); j++)
				es |= gusta[j][0] == an && gusta[j][1] == al;
			if (vuelta == 0 ? !(an == res.an && al == res.al) : vuelta == 1 ? !es : es)
				continue;
			for (j = 0; j < res.n; j++)
				if (res.m[j][0] == an && res.m[j][1] == al)
					break;
			if (j < res.n)
				continue;
			res.m[res.n][0] = an;
			res.m[res.n][1] = al;
			res.n++;
		}
	for (i = 1; i < res.n; i++)		/* de menor a mayor */
		for (j = i; j > 0 && (res.m[j][0] < res.m[j - 1][0] || (res.m[j][0] == res.m[j - 1][0] && res.m[j][1] < res.m[j - 1][1])); j--) {
			k = res.m[j][0]; res.m[j][0] = res.m[j - 1][0]; res.m[j - 1][0] = k;
			k = res.m[j][1]; res.m[j][1] = res.m[j - 1][1]; res.m[j - 1][1] = k;
		}
	for (i = 0; i < res.n; i++)
		o += (u32)fmt(res.opciones + o, sizeof res.opciones - o, "%s%d \xc3\x97 %d", i ? "|" : "", res.m[i][0], res.m[i][1]);
}

/* pide el modo y dice cómo ha ido (0 bien) */
static int pon_resolucion(int an, int al)
{
	long r = wddm660(17, an, al, 0);

	dice("ajustes: resolución %dx%d: %s (%ld)", an, al, r ? "NO se ha podido" : "puesta", r);
	return r ? -1 : 0;
}

static void filas_pantalla(void)
{
	fila *f;
	int pan, pal, l = hoy_letra(), k;
	char t[100];

	so_pantalla_entera(&pan, &pal);
	lee_resolucion();
	if (res.hay && res.n > 1) {
		static char dichas[RES_MAX * 16];
		char lista[RES_MAX * 16];
		u32 o = 0;

		/* (lo primero, para que se vea sin correr la ventana) */
		if (res.antes_an) {
			f = nueva(S_PANTALLA, F_BOTON, A_RES_CONSERVAR, "\xc2\xbfSe ve bien?", "resolucion conservar");
			fmt(f->texto, sizeof f->texto, "Si no pulsa \xc2\xab" "Conservar\xc2\xbb, en unos segundos vuelve a %d \xc3\x97 %d.", res.antes_an, res.antes_al);
			f->boton = "Conservar";
		}
		lista[0] = 0;
		for (k = 0; k < res.n; k++)
			o += (u32)fmt(lista + o, sizeof lista - o, "%s%dx%d", k ? " " : "", res.m[k][0], res.m[k][1]);
		if (strcmp(lista, dichas)) {		/* (para las pruebas: el orden de las opciones) */
			copia(dichas, lista, sizeof dichas);
			dice("ajustes: resoluciones: %s", lista);
		}
		f = nueva(S_PANTALLA, F_OPCIONES, A_RESOLUCION, "Resolución", "resolucion pantalla monitor puntos tamaño modo driver");
		fmt(f->texto, sizeof f->texto, "Ahora: %d \xc3\x97 %d puntos. La pone el driver de gráficos del fabricante (%s).", res.an, res.al,
		    res.driver[0] ? res.driver : "WDDM");
		f->opciones = res.opciones;
		f->valor = -1;
		for (k = 0; k < res.n; k++)
			if (res.m[k][0] == res.an && res.m[k][1] == res.al)
				f->valor = k;
	} else {
		f = nueva(S_PANTALLA, F_INFO, A_NADA, "Resolución", "resolucion pantalla monitor puntos tamaño");
		if (res.hay)
			fmt(f->texto, sizeof f->texto, "%d \xc3\x97 %d puntos (el driver de gráficos solo ofrece esta)", pan, pal);
		else
			fmt(f->texto, sizeof f->texto, "%d \xc3\x97 %d puntos (la que da el firmware al arrancar; para cambiarla hace falta el driver de gráficos del fabricante)", pan, pal);
	}
	f = nueva(S_PANTALLA, F_OPCIONES, A_TEMA, "Aspecto", "tema claro oscuro noche colores aspecto modo");
	copia(f->texto, "Claro u oscuro. Lo usan Archivos, la oficina y los programas nuevos al abrirse.", sizeof f->texto);
	f->opciones = "Claro|Oscuro";
	f->valor = ui_t->oscuro ? 1 : 0;
	f = nueva(S_PANTALLA, F_OPCIONES, A_LETRA, "Tamaño de la letra (escala)", "escala letra tamaño grande pequeña zoom texto");
	fmt(t, sizeof t, "Automático: la que va con esta pantalla (%d). Ahora: %d.", ui_letra_para(pan, pal), hoy_letra_actual());
	copia(f->texto, t, sizeof f->texto);
	f->opciones = "Automática|Pequeña (14)|Normal (16)|Grande (20)|Muy grande (24)";
	k = l == 14 ? 1 : l == 16 ? 2 : l == 20 ? 3 : l == 24 ? 4 : 0;
	f->valor = k;
	lee_energia();
	f = nueva(S_PANTALLA, F_DESLIZADOR, A_BRILLO, "Brillo", "brillo luz pantalla");
	if (en.hay && en.brillo >= 0) {
		f->valor = en.brillo;
		copia(f->texto, "El de la pantalla del portátil (también con las teclas Fn).", sizeof f->texto);
	} else {
		f->apagado = 1;
		copia(f->texto, "Este equipo no deja cambiarlo desde aquí (un monitor aparte tiene sus botones).", sizeof f->texto);
	}
	f->max = 100;
	f->unidad = "%";
}

static void filas_red(void)
{
	fila *f;
	struct w_estado_ui w;
	char t[400];

	f = nueva(S_RED, F_INFO, A_NADA, "Las conexiones", "red cable ethernet ip mac internet conexion");
	redes_texto(t, sizeof t);
	copia(f->texto, t[0] ? t : "No hay ninguna tarjeta de red en marcha.", sizeof f->texto);
	memset(&w, 0, sizeof w);
	if (wifi_estado(&w)) {
		char ssid[40];
		int barras = w.senal >= -55 ? 4 : w.senal >= -65 ? 3 : w.senal >= -75 ? 2 : 1;

		memcpy(ssid, w.ssid, w.ssid_n < 33 ? w.ssid_n : 32);
		ssid[w.ssid_n < 33 ? w.ssid_n : 32] = 0;
		f = nueva(S_RED, F_INFO, A_NADA, "Wi-Fi", "wifi wi-fi inalambrica red señal contraseña");
		if (w.estado == WE_CONECTADO)
			fmt(f->texto, sizeof f->texto, "Conectado a «%s»: señal %d dBm (%d de 4 rayas), canal %u. Tarjeta: %s.", ssid, w.senal, barras,
			    w.canal, w.tarjeta);
		else
			fmt(f->texto, sizeof f->texto, "Sin conectar. Tarjeta: %s.%s%s", w.tarjeta[0] ? w.tarjeta : "?", w.aviso[0] ? " " : "", w.aviso);
		f = nueva(S_RED, F_BOTON, A_WIFI_ELEGIR, "Elegir una red Wi-Fi", "wifi conectar red contraseña buscar");
		copia(f->texto, "Abre la ventana del Wi-Fi: las redes que se ven, con su señal.", sizeof f->texto);
		f->boton = "Elegir red\xe2\x80\xa6";
		if (w.estado == WE_CONECTADO) {
			f = nueva(S_RED, F_BOTON, A_WIFI_DESCONECTA, "Desconectar el Wi-Fi", "wifi desconectar");
			fmt(f->texto, sizeof f->texto, "Deja la red «%s» (no la olvida).", ssid);
			f->boton = "Desconectar";
		}
	} else {
		f = nueva(S_RED, F_INFO, A_NADA, "Wi-Fi", "wifi wi-fi inalambrica");
		copia(f->texto, "No hay Wi-Fi en marcha (sin tarjeta, o sin el servicio WIFID).", sizeof f->texto);
	}
}

static void filas_sonido(void)
{
	fila *f;
	int dsp = open("/dev/dsp", O_WRONLY | O_NONBLOCK);

	if (dsp >= 0)
		close(dsp);
	lee_volumen();
	f = nueva(S_SONIDO, F_DESLIZADOR, A_VOLUMEN, "Volumen", "volumen sonido altavoces auriculares alto bajo");
	f->max = 100;
	f->unidad = "%";
	if (vol_act >= 0) {
		f->valor = silencio ? 0 : vol_act;
		copia(f->texto, "El de todo el sistema (cada programa tiene además el suyo).", sizeof f->texto);
	} else {
		f->apagado = 1;
		copia(f->texto, dsp < 0 && errno == ENXIO ? "No hay tarjeta de sonido." : "Sin el mezclador del núcleo (/dev/mixer).", sizeof f->texto);
	}
	f = nueva(S_SONIDO, F_INTERRUPTOR, A_SILENCIO, "Silencio", "silencio silenciar mudo callar");
	copia(f->texto, "Que no suene nada (vuelve al volumen de antes al quitarlo).", sizeof f->texto);
	f->valor = silencio;
	f->apagado = vol_act < 0;
	f = nueva(S_SONIDO, F_BOTON, A_PROBAR, "Probar el sonido", "probar sonido aviso");
	copia(f->texto, "Suena el aviso del sistema.", sizeof f->texto);
	f->boton = "Probar";
	f->apagado = vol_act < 0 && dsp < 0;
}

static void filas_fecha(void)
{
	fila *f;
	time_t t = time(NULL);
	struct tm a;
	char z[200], c[300];

	localtime_r(&t, &a);
	f = nueva(S_FECHA, F_GRANDE, A_NADA, "", "hora fecha reloj dia");
	fmt(f->titulo, sizeof f->titulo, "%d:%02d", a.tm_hour, a.tm_min);
	fmt(f->texto, sizeof f->texto, "%s, %d de %s de %d", DIAS[a.tm_wday], a.tm_mday, MESES[a.tm_mon], a.tm_year + 1900);
	zona_nombre(z, sizeof z);
	f = nueva(S_FECHA, F_INFO, A_NADA, "Zona horaria", "zona horaria madrid españa canarias utc verano invierno");
	{
		long gmt = a.tm_gmtoff / 3600;

		fmt(f->texto, sizeof f->texto, "%s. Ahora: horario de %s (UTC%s%ld).", z, a.tm_isdst ? "verano" : "invierno", gmt >= 0 ? "+" : "", gmt);
	}
	f = nueva(S_FECHA, F_INFO, A_NADA, "Horario de verano", "horario verano invierno cambio hora");
	cambio_de_hora(c, sizeof c);
	copia(f->texto, c, sizeof f->texto);
	f = nueva(S_FECHA, F_BOTON, A_NTP, "Poner en hora por Internet", "ntp internet sincronizar poner hora exacta");
	copia(f->texto, "Pregunta la hora a pool.ntp.org y pone el reloj (pide la contraseña de un administrador).", sizeof f->texto);
	f->boton = "Poner en hora";
}

static void filas_teclado(void)
{
	fila *f;

	f = nueva(S_TECLADO, F_INFO, A_NADA, "Distribución", "teclado distribucion español idioma ñ");
	copia(f->texto, "Español (España): la ñ, la ç, los acentos (´ y ` delante de la letra), la diéresis, AltGr para @ # € \\ [ ] { } |.", sizeof f->texto);
	f = nueva(S_TECLADO, F_CAMPO, A_TECLADO_PRUEBA, "Probar el teclado", "probar teclado escribir ñ arroba");
	copia(f->texto, "Escriba aquí para ver que sale lo que pulsa (ñ, @, €, \\).", sizeof f->texto);
}

static void filas_usuarios(void)
{
	fila *f;
	char sal[3000], t[400];
	char *a[] = { "USUARIOS", "lista", NULL };
	int r = corre(a, NULL, sal, sizeof sal);
	const char *u = getenv("USER");

	f = nueva(S_USUARIOS, F_INFO, A_NADA, "Las cuentas de este equipo", "usuarios cuentas administrador");
	if (r < 0)
		copia(f->texto, "(USUARIOS no está en este sistema)", sizeof f->texto);
	else {
		char *p = sal, *z;

		t[0] = 0;
		/* (las líneas de «  nombre   uid 1000, administrador, «Ana», ...») */
		while (p && *p) {
			z = strchr(p, '\n');
			if (z)
				*z = 0;
			if (p[0] == ' ' && p[1] == ' ' && largo(t) < sizeof t - 100) {
				char nom[64] = "", vis[80] = "";
				const char *q = p + 2, *v1, *v2;
				int k = 0, admin = strstr(p, "administrador") != NULL;

				while (*q && *q != ' ' && k < 63)
					nom[k++] = *q++;
				nom[k] = 0;
				v1 = strstr(p, "\xc2\xab");
				v2 = v1 ? strstr(v1, "\xc2\xbb") : NULL;
				if (v1 && v2)
					copia(vis, v1 + 2, (u32)(v2 - v1 - 2) + 1);
				fmt(t + largo(t), sizeof t - largo(t), "%s%s (%s)%s", t[0] ? "\n" : "", vis[0] ? vis : nom, nom, admin ? ": administrador" : "");
			}
			p = z ? z + 1 : NULL;
		}
		copia(f->texto, t[0] ? t : "Un solo usuario, sin cuentas (la casa de siempre).", sizeof f->texto);
	}
	f = nueva(S_USUARIOS, F_BOTON, A_CLAVE, "Cambiar mi contraseña", "contraseña clave cambiar seguridad");
	fmt(f->texto, sizeof f->texto, "La de %s: hay que escribir la de ahora y la nueva dos veces.", u && u[0] ? u : "esta cuenta");
	f->boton = "Cambiar\xe2\x80\xa6";
	f->apagado = r < 0;
	f = nueva(S_USUARIOS, F_BOTON, A_NUEVO_USUARIO, "Añadir una cuenta", "usuario nuevo cuenta añadir crear");
	copia(f->texto, "Para otra persona, con su casa y sus documentos (lo hace un administrador).", sizeof f->texto);
	f->boton = "Añadir\xe2\x80\xa6";
	f->apagado = r < 0;
}

static void filas_energia(void)
{
	fila *f;

	lee_energia();
	f = nueva(S_ENERGIA, F_INFO, A_NADA, "La batería", "bateria energia carga cargador cable autonomia");
	if (!en.hay)
		copia(f->texto, "No se sabe (sin ACPI).", sizeof f->texto);
	else if (en.baterias <= 0)
		copia(f->texto, en.cable == 1 ? "Este equipo no tiene batería: va con el cable." : "Este equipo no tiene batería.", sizeof f->texto);
	else {
		char m[80] = "";

		if (en.minutos > 0)
			fmt(m, sizeof m, "; quedan unas %d h %02d min", en.minutos / 60, en.minutos % 60);
		fmt(f->texto, sizeof f->texto, "%d %% %s%s. Al 10 %% avisa; al 3 %% se apaga en orden.", en.pct,
		    en.cargando ? "(cargando, con el cable)" : en.cable == 1 ? "(con el cable)" : "(sin el cable)", m);
	}
	f = nueva(S_ENERGIA, F_DESLIZADOR, A_BRILLO, "Brillo", "brillo pantalla luz ahorrar");
	f->max = 100;
	f->unidad = "%";
	if (en.hay && en.brillo >= 0) {
		f->valor = en.brillo;
		copia(f->texto, "Menos brillo, más batería.", sizeof f->texto);
	} else {
		f->apagado = 1;
		copia(f->texto, "Este equipo no deja cambiarlo desde aquí.", sizeof f->texto);
	}
	f = nueva(S_ENERGIA, F_BOTON, A_SUSPENDER, "Suspender ahora", "suspender dormir reposo apagar");
	copia(f->texto, en.suspender == 1 ? "Se queda dormido y vuelve donde estaba al pulsar una tecla o abrir la tapa."
		 : "Este equipo no sabe suspender (o se ha arrancado de una memoria USB).", sizeof f->texto);
	f->boton = "Suspender";
	f->apagado = en.suspender != 1;
}

/* [h64-aviso-actualizar] el vigía de ACTUALIZAR (instalar/vigia.c): encendido
 * o no (/sistema/ACTUALIZA.CFG, «mirar=no»: apagado) y lo que vio la última
 * vez (/sistema/ACTUALIZA.AVI). Cambiarlo es de administrador (ADMIN
 * ACTUALIZAR mirar si|no): es de todo el equipo, no de cada usuario */
static void lee_clave_de(const char *ruta, const char *clave, char *d, int cabe)
{
	char l[500];
	FILE *a = fopen(ruta, "r");
	size_t n = strlen(clave);

	d[0] = 0;
	if (!a)
		return;
	while (fgets(l, sizeof l, a))
		if (!strncmp(l, clave, n) && l[n] == '=') {
			l[strcspn(l, "\r\n")] = 0;
			copia(d, l + n + 1, cabe);
			break;
		}
	fclose(a);
}

static void filas_mirar(void)
{
	fila *f;
	char v[400], r[400];
	time_t m;

	lee_clave_de("/sistema/ACTUALIZA.CFG", "mirar", v, sizeof v);
	f = nueva(S_ACTUALIZA, F_INTERRUPTOR, A_MIRAR, "Mirar cada día si hay actualizaciones",
		  "mirar cada dia avisar aviso actualizaciones automaticas comprobar");
	copia(f->texto, "Una vez al día mira si hay algo nuevo y lo avisa. No baja ni instala nada hasta que usted lo diga.", sizeof f->texto);
	f->valor = strcmp(v, "no") != 0;
	lee_clave_de("/sistema/ACTUALIZA.AVI", "mirado", v, sizeof v);
	m = (time_t)strtoll(v, NULL, 10);
	f = nueva(S_ACTUALIZA, F_INFO, A_NADA, "La última vez que se miró", "ultima vez mirado actualizaciones");
	if (m > 0) {
		struct tm t;
		char cuando[40];

		localtime_r(&m, &t);
		strftime(cuando, sizeof cuando, "%d/%m/%Y a las %H:%M", &t);
		lee_clave_de("/sistema/ACTUALIZA.AVI", "resultado", r, sizeof r);
		if (!strcmp(r, "al día"))
			fmt(f->texto, sizeof f->texto, "%s: al día.", cuando);
		else if (!strncmp(r, "hay ", 4))
			fmt(f->texto, sizeof f->texto, "%s: hay actualizaciones (%s). Pulse «Buscar…» para verlas e instalarlas.", cuando,
			    strchr(r, ':') ? strchr(r, ':') + 2 : r);
		else
			fmt(f->texto, sizeof f->texto, "%s: %s.", cuando, r[0] ? r : "sin novedad");
	} else {
		copia(f->texto, "Todavía no se ha mirado.", sizeof f->texto);
	}
}

static void filas_actualiza(void)
{
	fila *f;
	struct utsname u;
	struct stat st;
	int instalado = !stat("/sistema", &st);

	uname(&u);
	f = nueva(S_ACTUALIZA, F_INFO, A_NADA, "La versión", "version actualizar hispa");
	fmt(f->texto, sizeof f->texto, "Hispa-64 %s (%s).%s", u.release, u.version, instalado ? " Instalado en el disco." : " Arrancado de una memoria o un CD.");
	if (instalado) {
		f = nueva(S_ACTUALIZA, F_BOTON, A_ACTUALIZAR, "Buscar actualizaciones", "actualizar actualizaciones nueva version descargar");
		copia(f->texto, "Mira en actualiza.hispados.es si hay una versión nueva y la pone (la de ahora se guarda por si acaso).", sizeof f->texto);
		f->boton = "Buscar\xe2\x80\xa6";
		filas_mirar();
	} else {
		f = nueva(S_ACTUALIZA, F_BOTON, A_INSTALAR, "Instalar en el disco", "instalar disco windows");
		copia(f->texto, "Pone Hispa-64 en el disco de este equipo (junto a Windows, si lo hay). Luego se actualiza desde aquí.", sizeof f->texto);
		f->boton = "Instalar\xe2\x80\xa6";
	}
}

static void filas_acerca(void)
{
	fila *f;
	struct utsname u;
	struct sysinfo si;
	char c[100], a[64], b[64], t[400];
	volumen v[32];
	int n, i, pan, pal;

	uname(&u);
	/* [h64-acerca-de] el «Acerca de Hispa-64» del sistema (ACERCA), lo primero */
	f = nueva(S_ACERCA, F_BOTON, A_ACERCA_SISTEMA, "Acerca de Hispa-64", "acerca hispa version derechos copyright licencia winver");
	copia(f->texto, "El cuadro de Hispa-64: la versión, el equipo y los derechos.", sizeof f->texto);
	f->boton = "Abrir\xe2\x80\xa6";
	f = nueva(S_ACERCA, F_INFO, A_NADA, "Sistema", "sistema version hispa nombre equipo");
	fmt(f->texto, sizeof f->texto, "Hispa-64 %s, el equipo «%s»", u.release, u.nodename);
	cpu_nombre(c, sizeof c);
	f = nueva(S_ACERCA, F_INFO, A_NADA, "Procesador", "procesador cpu nucleos");
	fmt(f->texto, sizeof f->texto, "%s (%ld procesadores en marcha)", c, sysconf(_SC_NPROCESSORS_ONLN));
	f = nueva(S_ACERCA, F_INFO, A_NADA, "Memoria", "memoria ram libre");
	if (!sysinfo(&si)) {
		pz_tamano((u64)si.totalram * si.mem_unit, a, sizeof a);
		pz_tamano((u64)si.freeram * si.mem_unit, b, sizeof b);
		fmt(f->texto, sizeof f->texto, "%s (libre: %s)", a, b);
	}
	so_pantalla_entera(&pan, &pal);
	f = nueva(S_ACERCA, F_INFO, A_NADA, "Pantalla", "pantalla resolucion");
	fmt(f->texto, sizeof f->texto, "%d \xc3\x97 %d puntos", pan, pal);
	f = nueva(S_ACERCA, F_INFO, A_NADA, "Discos", "discos memorias usb almacenamiento espacio libre");
	n = vo_lee(v, 32);
	t[0] = 0;
	for (i = 0; i < n; i++) {
		if (v[i].clase == VO_EFI)
			continue;
		pz_tamano(v[i].libre, a, sizeof a);
		pz_tamano(v[i].total, b, sizeof b);
		fmt(t + largo(t), sizeof t - largo(t), "%s%s (%s, %s): %s libres de %s", t[0] ? "\n" : "", v[i].nombre, v[i].fs, v[i].dispositivo, a, b);
	}
	copia(f->texto, t[0] ? t : "(ninguno montado)", sizeof f->texto);
	f = nueva(S_ACERCA, F_INFO, A_NADA, "Derechos", "licencia copyright gpl");
	copia(f->texto, "Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.", sizeof f->texto);
}

static void haz_filas(int s)
{
	switch (s) {
	case S_PANTALLA:
		filas_pantalla();
		break;
	case S_RED:
		filas_red();
		break;
	case S_SONIDO:
		filas_sonido();
		break;
	case S_FECHA:
		filas_fecha();
		break;
	case S_TECLADO:
		filas_teclado();
		break;
	case S_USUARIOS:
		filas_usuarios();
		break;
	case S_ENERGIA:
		filas_energia();
		break;
	case S_ACTUALIZA:
		filas_actualiza();
		break;
	case S_ACERCA:
		filas_acerca();
		break;
	}
}

/* (con algo en Buscar: las filas de todas las secciones que lo llevan) */
static int filas_buscadas;
static void rehace(void)
{
	nf = 0;
	filas_buscadas = 0;
	if (cbusca.t[0]) {
		int s, k;
		fila tmp[MAX_FILAS];
		int nt = 0;

		for (s = 0; s < S_N; s++) {
			int de = nf;

			if (s == S_USUARIOS && !op_contiene("usuarios cuentas contraseña clave administrador nueva", cbusca.t)
			    && !op_contiene(SECC[s], cbusca.t))
				continue;	/* (USUARIOS se corre solo si puede salir) */
			haz_filas(s);
			for (k = de; k < nf; k++)
				if (op_contiene(F[k].titulo, cbusca.t) || op_contiene(F[k].texto, cbusca.t) || (F[k].claves && op_contiene(F[k].claves, cbusca.t))
				    || op_contiene(SECC[s], cbusca.t))
					if (nt < MAX_FILAS)
						tmp[nt++] = F[k];
			nf = de;
		}
		memcpy(F, tmp, sizeof(fila) * (size_t)nt);
		nf = nt;
		filas_buscadas = 1;
	} else
		haz_filas(sec);
}

/* ---- el dibujo ---- */
static int W_LAT(void)
{
	int w = ui_esc(250);

	return w > AN / 3 ? AN / 3 : w;
}

/* un texto en varios renglones, partido por palabras; da lo alto */
static int parrafo(lienzo *l, int x, int y, int an, const char *t, u32 c, int pinta)
{
	int U = lz_ui_alto(), yy = y;
	char lin[400];
	const char *p = t;

	while (*p) {
		const char *z = strchr(p, '\n'), *fin = z ? z : p + strlen(p), *corte = NULL, *q;
		u32 k;

		/* lo que cabe en un renglón */
		for (q = p; q <= fin; q++) {
			if (q == fin || *q == ' ') {
				k = (u32)(q - p);
				if (k >= sizeof lin)
					k = sizeof lin - 1;
				memcpy(lin, p, k);
				lin[k] = 0;
				if (lz_ui_ancho(lin) > an && corte)
					break;
				corte = q;
			}
		}
		if (!corte)
			corte = fin;
		k = (u32)(corte - p);
		if (k >= sizeof lin)
			k = sizeof lin - 1;
		memcpy(lin, p, k);
		lin[k] = 0;
		if (pinta)
			lz_ui(l, x, yy + lz_ui_base(), lin, c);
		yy += U;
		p = corte;
		if (*p == ' ')
			p++;
		if (p == fin && z)
			p = z + 1;
		else if (p == fin)
			break;
	}
	return yy - y;
}

static int ancho_mando(const fila *f)
{
	switch (f->tipo) {
	case F_INTERRUPTOR:
		return pz_interruptor_ancho();
	case F_DESLIZADOR:
		return ui_esc(260);
	case F_BOTON:
		return pz_boton_ancho(-1, f->boton, lz_ui_alto() + ui_esc(14));
	case F_OPCIONES: {
		const char *o = f->opciones;
		int w = 0;
		char t[64];

		while (o && *o) {
			const char *z = strchr(o, '|');
			u32 k = z ? (u32)(z - o) : largo(o);

			copia(t, o, k + 1);
			w += lz_ui_ancho_negrita(t) + lz_ui_ancho_negrita("\xe2\x9c\x93 ") + ui_esc(24) + ui_esc(6);
			o = z ? z + 1 : o + k;
		}
		return w - ui_esc(6);
	}
	case F_CAMPO:
		return ui_esc(300);
	}
	return 0;
}

/* los botones de elegir; con «ancho», pasan al renglón de abajo si no caben.
 * Da cuántos renglones (sin pintar si l es NULL) */
static int pinta_opciones(lienzo *l, const fila *f, int k, int x, int y, int h, int ancho)
{
	const char *o = f->opciones;
	int i = 0, r = ui_esc(6), en, x0 = x, filas = 1;
	char t[64], e[80];

	while (o && *o) {
		const char *z = strchr(o, '|');
		u32 n = z ? (u32)(z - o) : largo(o);
		int w, sel = i == f->valor;

		copia(t, o, n + 1);
		if (sel)
			fmt(e, sizeof e, "\xe2\x9c\x93 %s", t);
		else
			copia(e, t, sizeof e);
		w = lz_ui_ancho_negrita(t) + lz_ui_ancho_negrita("\xe2\x9c\x93 ") + ui_esc(24);
		if (ancho && x > x0 && x + w > x0 + ancho) {
			x = x0;
			y += h + ui_esc(6);
			filas++;
		}
		if (!l) {
			x += w + ui_esc(6);
			i++;
			o = z ? z + 1 : o + n;
			continue;
		}
		en = encima_que == Z_OPCION && encima_cual == k * 16 + i;
		lz_redondeado(l, x, y, w, h, r, sel ? UI_PULSADO : en ? UI_ENCIMA : UI_BLANCO);
		lz_marco_redondeado(l, x, y, w, h, r, sel ? UI_ACENTO : UI_RAYA_FUERTE);
		if (sel) {
			lz_marco_redondeado(l, x + 1, y + 1, w - 2, h - 2, r, UI_ACENTO);
			lz_ui_negrita(l, x + (w - lz_ui_ancho_negrita(e)) / 2, y + (h - lz_ui_alto()) / 2 + lz_ui_base(), e, UI_TINTA);
		} else
			lz_ui(l, x + (w - lz_ui_ancho(e)) / 2, y + (h - lz_ui_alto()) / 2 + lz_ui_base(), e, UI_TINTA);
		zona_pon(x, y, w, h, Z_OPCION, k * 16 + i);
		x += w + ui_esc(6);
		i++;
		o = z ? z + 1 : o + n;
	}
	return filas;
}

static void pinta_fila(lienzo *l, int k, int x, int *py, int an, int pinta)
{
	fila *f = &F[k];
	int U = lz_ui_alto(), y = *py, mando = ancho_mando(f), tx = x + ui_esc(18), tan = an - ui_esc(36) - (mando ? mando + ui_esc(24) : 0);
	int h, h_txt, hm = U + ui_esc(14), cy;
	u32 gris = UI_TINTA_GRIS;

	if (f->tipo == F_GRANDE) {
		int fal, cara = letra_cara(FAM_SANS, 1, 0, &fal), tam = U * 4 * 3;

		h = U * 3 + U + ui_esc(30);
		if (pinta) {
			pz_tarjeta(l, x, y, an, h, 0, 0);
			lz_texto(l, cara, tam, fal, tx, y + ui_esc(14) + U * 3 - U / 2, f->titulo, UI_TINTA);
			lz_ui(l, tx, y + ui_esc(14) + U * 3 + lz_ui_base(), f->texto, UI_TINTA);
		}
		*py = y + h + ui_esc(10);
		return;
	}
	{
		/* (un mando ancho, como los botones de elegir con muchas opciones, va debajo del texto) */
		int debajo = f->tipo == F_CAMPO || (f->tipo == F_OPCIONES && mando > an * 45 / 100);

		if (debajo)
			tan = an - ui_esc(36);
		if (tan < ui_esc(120))
			tan = an - ui_esc(36);
		h_txt = U + (f->texto[0] ? parrafo(l, 0, 0, tan, f->texto, gris, 0) + ui_esc(4) : 0);
		h = h_txt + ui_esc(28);
		if (debajo)
			h += hm + ui_esc(10);
		if (debajo && f->tipo == F_OPCIONES)
			h += (pinta_opciones(NULL, f, k, 0, 0, hm, an - ui_esc(36)) - 1) * (hm + ui_esc(6));
		f->debajo = debajo;
	}
	if (h < hm + ui_esc(28))
		h = hm + ui_esc(28);
	if (!pinta) {
		*py = y + h + ui_esc(10);
		return;
	}
	pz_tarjeta(l, x, y, an, h, 0, encima_que == Z_FILA && encima_cual == k);
	if (k == foco && zona == 3)
		lz_marco_redondeado(l, x - 3, y - 3, an + 6, h + 6, ui_esc(10), UI_ACENTO);
	zona_pon(x, y, an, h, Z_FILA, k);
	{
		int ty = y + ui_esc(14);

		if (filas_buscadas) {
			char t[200];

			fmt(t, sizeof t, "%s \xe2\x80\xba ", SECC[f->sec]);
			lz_ui(l, tx, ty + lz_ui_base(), t, gris);
			lz_ui_negrita(l, tx + lz_ui_ancho(t), ty + lz_ui_base(), f->titulo, f->apagado ? gris : UI_TINTA);
		} else
			lz_ui_negrita(l, tx, ty + lz_ui_base(), f->titulo, f->apagado ? gris : UI_TINTA);
		if (f->texto[0])
			parrafo(l, tx, ty + U + ui_esc(4), f->tipo == F_INFO ? an - ui_esc(36) : tan, f->texto, f->tipo == F_INFO ? UI_TINTA : gris, 1);
	}
	cy = y + (h - hm) / 2;
	if (f->tipo == F_CAMPO || (f->tipo == F_OPCIONES && f->debajo))
		cy = y + h_txt + ui_esc(18);
	{
		int mx = x + an - ui_esc(18) - mando;

		if (f->tipo == F_OPCIONES && f->debajo)
			mx = tx;

		switch (f->tipo) {
		case F_INTERRUPTOR:
			pz_interruptor(l, mx, y + (h - ui_esc(24)) / 2, f->valor, k == foco && zona == 3, f->apagado);
			zona_pon(mx, y, mando, h, Z_INTERRUPTOR, k);
			break;
		case F_DESLIZADOR:
			if (f->apagado) {
				lz_ui(l, mx, y + (h - U) / 2 + lz_ui_base(), "\xe2\x80\x94", gris);
				break;
			}
			pz_deslizador(l, mx, y + (h - ui_esc(24)) / 2, mando, f->valor, f->max, f->unidad, 0);
			zona_pon(mx, y, mando, h, Z_DESLIZA, k);
			break;
		case F_OPCIONES:
			pinta_opciones(l, f, k, mx, cy, hm, f->debajo ? an - ui_esc(36) : 0);
			break;
		case F_BOTON:
			pz_boton(l, mx, cy, hm, -1, f->boton, 0, encima_que == Z_BOTON && encima_cual == k, f->apagado);
			if (!f->apagado)
				zona_pon(mx, cy, mando, hm, Z_BOTON, k);
			break;
		case F_CAMPO:
			prueba_teclado.foco = zona == 2;
			cm_pinta(l, &prueba_teclado, tx, cy, an - ui_esc(36), hm);
			zona_pon(tx, cy, an - ui_esc(36), hm, Z_CAMPO, k);
			break;
		}
	}
	*py = y + h + ui_esc(10);
}

static void pinta(void)
{
	lienzo *l = &L;
	int U = lz_ui_alto(), w = W_LAT(), x, y, s, k, g[4], hl = pz_alto_lateral(), cx, can;

	nz = 0;
	rehace();
	lz_rect(l, 0, 0, AN, AL, UI_FONDO2);
	/* la barra lateral */
	lz_rect(l, 0, 0, w, AL, UI_FONDO);
	lz_raya_v(l, w, 0, AL, UI_RAYA);
	cbusca.pista = "Buscar un ajuste";
	cbusca.foco = zona == 1;
	cm_pinta(l, &cbusca, ui_esc(12), ui_esc(14), w - ui_esc(24), U + ui_esc(14));
	if (!cbusca.t[0] && !cbusca.foco)
		pi_icono(l, PI_BUSCAR, w - ui_esc(12) - U - ui_esc(8), ui_esc(14) + ui_esc(7), U, 1, NULL);
	zona_pon(ui_esc(12), ui_esc(14), w - ui_esc(24), U + ui_esc(14), Z_BUSCA, 0);
	y = ui_esc(14) + U + ui_esc(28);
	for (s = 0; s < S_N; s++) {
		int el = !cbusca.t[0] && s == sec, en = encima_que == Z_SECCION && encima_cual == s;

		if (cbusca.t[0]) {
			/* (las que tienen algo de lo buscado, normales; las demás, aclaradas) */
			int hay = 0;

			for (k = 0; k < nf; k++)
				if (F[k].sec == s)
					hay++;
			if (!hay) {
				pz_lateral(l, 0, y, w, SECC_IC[s], SECC[s], 0, en, 0);
				lz_rect_a(l, 0, y, w, hl, UI_FONDO, 140);
			} else
				pz_lateral(l, 0, y, w, SECC_IC[s], SECC[s], 0, en, 0);
		} else
			pz_lateral(l, 0, y, w, SECC_IC[s], SECC[s], el, en, 0);
		zona_pon(0, y, w, hl, Z_SECCION, s);
		y += hl;
	}
	/* el contenido */
	cx = w + ui_esc(28);
	can = AN - cx - ui_esc(28);
	if (can > ui_esc(900))
		can = ui_esc(900);
	pz_recorta_zona(l, w + 1, 0, AN - w - 1, AL, g);
	y = ui_esc(22) - desp;
	if (cbusca.t[0]) {
		char t[300];

		fmt(t, sizeof t, "Buscar «%s»: %d %s", cbusca.t, nf, nf == 1 ? "ajuste" : "ajustes");
		lz_texto(l, letra_cara(FAM_SANS, 1, 0, &k), U * 4 * 3 / 2, k, cx, y + U * 3 / 2, t, UI_TINTA);
	} else {
		int ic = U * 3 / 2;

		pi_icono(l, SECC_IC[sec], cx, y, ic, 0, NULL);
		lz_texto(l, letra_cara(FAM_SANS, 1, 0, &k), U * 4 * 3 / 2, k, cx + ic + ui_esc(12), y + U * 5 / 4, SECC[sec], UI_TINTA);
	}
	y += U * 3 / 2 + ui_esc(22);
	if (aviso[0]) {
		int h = U + ui_esc(16);

		lz_redondeado(l, cx, y, can, h, ui_esc(6), ui_t->aviso);
		lz_rect(l, cx, y, ui_esc(4), h, UI_ACENTO);
		pi_icono(l, PI_ACERCA, cx + ui_esc(12), y + ui_esc(8), U, 0, NULL);
		lz_ui(l, cx + U + ui_esc(22), y + ui_esc(8) + lz_ui_base(), aviso, ui_t->oscuro ? 0xF1E6C8 : 0x2B2410);
		y += h + ui_esc(12);
	}
	if (cbusca.t[0] && !nf)
		lz_ui(l, cx, y + lz_ui_base(), "Ningún ajuste lleva eso. Pruebe con otra palabra («oscuro», «batería», «contraseña»...).", UI_TINTA_GRIS);
	for (k = 0; k < nf; k++)
		pinta_fila(l, k, cx, &y, can, 1);
	alto_contenido = y + desp + ui_esc(20);
	pz_recorte_vuelve(l, g);
	so_mapa(V, 0, 0, AN, AL, l->p, l->paso);
	sucio = 0;
	{
		static char antes[2000];
		char t[2000];
		int i;

		/* (para las pruebas: dónde están las secciones y los mandos) */
		t[0] = 0;
		for (i = 0; i < nz; i++) {
			const char *q = NULL;
			char b[200];

			if (Z[i].que == Z_SECCION)
				q = SECC[Z[i].cual];
			else if (Z[i].que == Z_BUSCA)
				q = "buscar";
			else if (Z[i].que == Z_BOTON || Z[i].que == Z_INTERRUPTOR || Z[i].que == Z_DESLIZA || Z[i].que == Z_CAMPO) {
				copia(b, F[Z[i].cual].titulo, sizeof b);
				q = b;
			} else if (Z[i].que == Z_OPCION) {
				fmt(b, sizeof b, "%s/%d", F[Z[i].cual / 16].titulo, Z[i].cual % 16);
				q = b;
			}
			if (q && largo(t) < sizeof t - 120)
				fmt(t + largo(t), sizeof t - largo(t), "%s%s=%d,%d", t[0] ? "; " : "", q, Z[i].x + Z[i].an / 2, Z[i].y + Z[i].al / 2);
		}
		if (strcmp(t, antes)) {
			copia(antes, t, sizeof antes);
			dice("ajustes: sitios: %s", t);
		}
	}
}

/* ---- lo que hacen los mandos ---- */
static ui_cuadro *cuadro;
static ui_cuadro Q;
static ui_control QC[12];
static void (*al_cerrar)(int);

static void abre_cuadro(void (*f)(int))
{
	Q.c = QC;
	Q.cerrado = -9999;
	Q.pulsado = -1;
	Q.menu_de = -1;
	Q.arrastra = -1;
	Q.foco = 1;
	cuadro = &Q;
	al_cerrar = f;
	sucio = 1;
	dice("ajustes: cuadro «%s»", Q.titulo);
}

/* ---- cambiar la contraseña: un cuadro propio, con los campos secretos ---- */
static struct {
	int abierto, foco;
	campo c[3];
	int bx[2], by, ban, bal;
} CL;

/* (lo secreto, a cero) */
static void borra_secreto(void *p, size_t n)
{
	volatile char *v = p;

	while (n--)
		*v++ = 0;
}

static void clave_cierra(int vale)
{
	char ent[3200], sal[2000];
	char *a[] = { "USUARIOS", "clave", NULL };
	int r;

	CL.abierto = 0;
	sucio = 1;
	if (vale) {
		if (strcmp(CL.c[1].t, CL.c[2].t))
			avisa("Las dos contraseñas nuevas no son iguales: no se ha cambiado.");
		else if (!CL.c[1].t[0])
			avisa("La contraseña nueva no puede estar vacía.");
		else {
			fmt(ent, sizeof ent, "%s\n%s\n%s\n", CL.c[0].t, CL.c[1].t, CL.c[2].t);
			r = corre(a, ent, sal, sizeof sal);
			borra_secreto(ent, sizeof ent);
			avisa(r == 0 ? "Contraseña cambiada." : "No se ha cambiado: la contraseña de ahora no es esa.");
			dice("ajustes: USUARIOS clave: código %d", r);
		}
	}
	borra_secreto(&CL, sizeof CL);
}

static void pide_clave(void)
{
	int i;

	memset(&CL, 0, sizeof CL);
	for (i = 0; i < 3; i++)
		CL.c[i].secreto = 1;
	CL.abierto = 1;
	sucio = 1;
	dice("ajustes: cuadro «Cambiar mi contraseña»");
}

static void pinta_clave(void)
{
	lienzo *l = &L;
	int U = lz_ui_alto(), hm = U + ui_esc(14), an = ui_esc(460);
	int h = U + ui_esc(26) + 3 * (U + ui_esc(4) + hm + ui_esc(12)) + ui_esc(8) + hm + ui_esc(16);
	int x = (AN - an) / 2, y = (AL - h) / 2, k;
	static const char *rot[3] = { "La contraseña de ahora:", "La nueva:", "La nueva, otra vez:" };

	for (k = 6; k >= 1; k--)
		lz_rect_a(l, x - k + 3, y - k + 5, an + 2 * k - 3, h + 2 * k - 3, 0x000000, ui_t->oscuro ? 22 : 10);
	lz_redondeado(l, x, y, an, h, 8, UI_FONDO2);
	lz_marco_redondeado(l, x, y, an, h, 8, ui_t->titulo_borde);
	lz_rect(l, x + 12, y + 8, 4, U + ui_esc(6), UI_ACENTO);
	lz_ui_negrita(l, x + 24, y + ui_esc(10) + lz_ui_base(), "Cambiar mi contraseña", UI_TINTA);
	y += U + ui_esc(26);
	for (k = 0; k < 3; k++) {
		lz_ui(l, x + ui_esc(16), y + lz_ui_base(), rot[k], UI_TINTA);
		y += U + ui_esc(4);
		CL.c[k].foco = CL.foco == k;
		cm_pinta(l, &CL.c[k], x + ui_esc(16), y, an - ui_esc(32), hm);
		y += hm + ui_esc(12);
	}
	y += ui_esc(8);
	CL.ban = ui_esc(130);
	CL.bal = hm;
	CL.by = y;
	CL.bx[0] = x + an - ui_esc(16) - CL.ban;
	CL.bx[1] = CL.bx[0] - ui_esc(10) - CL.ban;
	pz_boton(l, CL.bx[0], y, hm, -1, "Cambiar", 1, CL.foco == 3, 0);
	pz_boton(l, CL.bx[1], y, hm, -1, "Cancelar", 0, CL.foco == 4, 0);
	if (CL.foco == 3 || CL.foco == 4)
		lz_marco_grueso(l, CL.bx[CL.foco - 3] - 3, y - 3, CL.ban + 6, hm + 6, 2, UI_ACENTO);
}

static void suceso_clave(const so_suceso *s)
{
	sucio = 1;
	if (s->clase == SO_TECLA) {
		if (s->tecla == SO_ESC) {
			clave_cierra(0);
			return;
		}
		if (s->tecla == SO_TAB || s->tecla == SO_T_ABAJO) {
			CL.foco = (CL.foco + 1) % 5;
			return;
		}
		if (s->tecla == SO_T_MAYUS_TAB || s->tecla == SO_T_ARRIBA) {
			CL.foco = (CL.foco + 4) % 5;
			return;
		}
		if (s->tecla == SO_INTRO) {
			if (CL.foco < 2)
				CL.foco++;
			else
				clave_cierra(CL.foco != 4);
			return;
		}
		if (CL.foco < 3)
			cm_tecla(&CL.c[CL.foco], s);
		return;
	}
	if (s->clase == SO_BAJA) {
		int k;

		for (k = 0; k < 3; k++)
			if (cm_dentro(&CL.c[k], s->x, s->y))
				CL.foco = k;
		if (s->y >= CL.by && s->y < CL.by + CL.bal) {
			if (s->x >= CL.bx[0] && s->x < CL.bx[0] + CL.ban)
				clave_cierra(1);
			else if (s->x >= CL.bx[1] && s->x < CL.bx[1] + CL.ban)
				clave_cierra(0);
		}
	}
}

static void nuevo_hecho(int id)
{
	char cuenta[32], vis[80];
	char *a[8];
	int n = 0;

	if (id != 1 || !QC[1].valor[0])
		return;
	copia(vis, QC[1].valor, sizeof vis);
	cu_cuenta_de_(vis, cuenta);
	a[n++] = "USUARIOS";
	a[n++] = "crea";
	a[n++] = cuenta;
	a[n++] = "--visible";
	a[n++] = vis;
	if (QC[2].marcado)
		a[n++] = "--admin";
	a[n] = NULL;
	como_admin("la cuenta nueva", a);
	{
		char t[200];

		fmt(t, sizeof t, "La cuenta «%s» (%s): la contraseña la pone esa persona al entrar la primera vez.", vis, cuenta);
		avisa(t);
	}
}

/* «Ana María» -> «anamaria» (como cu_cuenta_de de usuarios/cuentas.c) */
void cu_cuenta_de_(const char *v, char *d)
{
	const u8 *p = (const u8 *)v;
	int k = 0;

	while (*p && k < 20) {
		u32 c;

		p += utf8_lee(p, 8, &c);
		c = minuscula(sin_tilde(c));
		if (c == 0xF1)
			c = 'n';
		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9' && k))
			d[k++] = (char)c;
	}
	if (!k)
		d[k++] = 'u';
	d[k] = 0;
}

static void pide_usuario(void)
{
	int U = lz_ui_alto(), H = ui_alto_control(), y = ui_esc(16);

	memset(&Q, 0, sizeof Q);
	memset(QC, 0, sizeof QC);
	Q.titulo = "Añadir una cuenta";
	Q.an = ui_esc(480);
	QC[0].tipo = UC_ROTULO;
	QC[0].x = ui_esc(16);
	QC[0].y = y;
	QC[0].rotulo = "El nombre de la persona (como se verá):";
	QC[1].tipo = UC_CAMPO;
	QC[1].id = 11;
	QC[1].x = ui_esc(16);
	QC[1].y = y + U + ui_esc(4);
	QC[1].an = Q.an - ui_esc(32);
	y += U + H + ui_esc(16);
	QC[2].tipo = UC_CASILLA;
	QC[2].id = 12;
	QC[2].x = ui_esc(16);
	QC[2].y = y;
	QC[2].an = Q.an - ui_esc(32);
	QC[2].rotulo = "Administrador (puede instalar, actualizar y crear cuentas)";
	y += H + ui_esc(20);
	QC[3].tipo = UC_BOTON;
	QC[3].id = 1;
	QC[3].rotulo = "Añadir";
	QC[3].principal = 1;
	QC[3].an = ui_esc(130);
	QC[3].x = Q.an - ui_esc(16) - QC[3].an;
	QC[3].y = y;
	QC[4].tipo = UC_BOTON;
	QC[4].id = -1;
	QC[4].rotulo = "Cancelar";
	QC[4].cancela = 1;
	QC[4].an = ui_esc(130);
	QC[4].x = QC[3].x - ui_esc(10) - QC[4].an;
	QC[4].y = y;
	Q.n = 5;
	Q.al = y + H + ui_esc(16);
	abre_cuadro(nuevo_hecho);
}

static void haz(int k, int valor)
{
	fila *f;

	if (k < 0 || k >= nf)
		return;
	f = &F[k];
	if (f->apagado)
		return;
	switch (f->accion) {
	case A_TEMA:
		hoy_pon_tema(valor ? TEMA_HOY_OSCURO : TEMA_HOY_CLARO);
		dice("ajustes: tema %s", valor ? "oscuro" : "claro");
		break;
	case A_LETRA: {
		static const int p[] = { 0, 14, 16, 20, 24 };

		hoy_pon_letra(p[valor < 0 ? 0 : valor > 4 ? 4 : valor]);
		dice("ajustes: letra %d (ahora %d)", p[valor], hoy_letra_actual());
		break;
	}
	case A_RESOLUCION: {	/* [WDDM] */
		int an0 = res.an, al0 = res.al;

		if (valor < 0 || valor >= res.n || (res.m[valor][0] == an0 && res.m[valor][1] == al0))
			break;
		if (pon_resolucion(res.m[valor][0], res.m[valor][1])) {
			avisa("El driver de gráficos no ha podido poner esa resolución.");
		} else {
			res.antes_an = an0;
			res.antes_al = al0;
			res.hasta = so_tics() + 15 * so_hz();
			avisa("Resolución cambiada. Pulse «Conservar» si se ve bien.");
		}
		rehace();
		break;
	}
	case A_RES_CONSERVAR:
		dice("ajustes: resolución %dx%d conservada", res.an, res.al);
		res.antes_an = 0;
		rehace();
		break;
	case A_BRILLO: {
		char o[32];

		fmt(o, sizeof o, "brillo=%d", valor);
		if (orden_energia(o))
			avisa("El brillo no se deja cambiar.");
		dice("ajustes: brillo %d", valor);
		break;
	}
	case A_VOLUMEN:
		silencio = 0;
		volumen_antes = valor;
		pon_volumen(valor, 1);
		break;
	case A_SILENCIO:
		if (f->valor) {
			silencio = 0;
			pon_volumen(volumen_antes, 1);
		} else {
			if (vol_act > 0)
				volumen_antes = vol_act;
			silencio = 1;
			pon_volumen(0, 1);
		}
		break;
	case A_PROBAR: {
		char *a[] = { "SONAR", "/AVISO.WAV", NULL };

		if (lanza(a) < 0)
			avisa("No está SONAR para probar el sonido.");
		break;
	}
	case A_WIFI_ELEGIR: {
		char *a[] = { "REDWIFI", NULL };

		if (lanza(a) < 0)
			avisa("No está la ventana del Wi-Fi (REDWIFI).");
		break;
	}
	case A_WIFI_DESCONECTA:
		hw_pide(WO_DESCONECTAR, NULL, 0, NULL, 0, NULL, 0, NULL);
		avisa("Wi-Fi desconectado.");
		break;
	case A_NTP: {
		char *a[] = { "NTP", NULL };

		como_admin("poner en hora", a);
		break;
	}
	case A_CLAVE:
		pide_clave();
		break;
	case A_NUEVO_USUARIO:
		pide_usuario();
		break;
	case A_ACERCA_SISTEMA:	/* [h64-acerca-de] */
		dice("ajustes: «Acerca de Hispa-64»");
		if (so_lanza("ACERCA", "") != 0)
			avisa("No se ha podido abrir «Acerca de Hispa-64».");
		break;
	case A_SUSPENDER:
		if (orden_energia("suspender"))
			avisa("No se ha podido suspender.");
		break;
	case A_ACTUALIZAR: {
		char *a[] = { "ACTUALIZAR", "--ventana", NULL };

		como_admin("actualizar", a);
		break;
	}
	case A_MIRAR: {
		/* [h64-aviso-actualizar] (de todo el equipo: como administrador) */
		char *a[] = { "ACTUALIZAR", "mirar", valor ? "si" : "no", NULL };

		como_admin(valor ? "mirar cada día si hay actualizaciones" : "no mirar cada día si hay actualizaciones", a);
		dice("ajustes: mirar cada día si hay actualizaciones: %s", valor ? "sí" : "no");
		break;
	}
	case A_INSTALAR: {
		char *a[] = { "INSTALAR", "--ventana", NULL };

		como_admin("instalar", a);
		break;
	}
	case A_TECLADO_PRUEBA:
		zona = 2;
		break;
	}
	sucio = 1;
}

static void a_seccion(int s)
{
	sec = s;
	desp = 0;
	foco = -1;
	cm_pon(&cbusca, "");
	if (zona == 1 || zona == 2)
		zona = 0;
	aviso[0] = 0;
	sucio = 1;
	dice("ajustes: sección %s", SECC[s]);
	{
		char t[200];

		fmt(t, sizeof t, "Ajustes \xe2\x80\x94 %s", SECC[s]);
		so_titulo(V, t);
	}
}

static int siguiente_foco(int de, int paso)
{
	int k;

	for (k = de + paso; k >= 0 && k < nf; k += paso)
		if (F[k].tipo != F_INFO && F[k].tipo != F_GRANDE && !F[k].apagado)
			return k;
	return de;
}

static int tecla(const so_suceso *s)
{
	u32 t = s->tecla;

	if (zona == 1) {
		int r;

		if (t == SO_ESC) {
			cm_pon(&cbusca, "");
			zona = 0;
		} else if (t == SO_INTRO || t == SO_TAB || t == SO_T_ABAJO) {
			zona = 3;
			rehace();
			foco = siguiente_foco(-1, 1);
		} else if ((r = cm_tecla(&cbusca, s)) == 1) {
			desp = 0;
			dice("ajustes: busca «%s»", cbusca.t);
		}
		sucio = 1;
		return 0;
	}
	if (zona == 2) {
		if (t == SO_ESC || t == SO_TAB)
			zona = 3;
		else if (cm_tecla(&prueba_teclado, s) == 1)
			dice("ajustes: probar el teclado: «%s»", prueba_teclado.t);
		sucio = 1;
		return 0;
	}
	if (t == 6 && (s->mods & SO_CON_CONTROL)) {	/* Ctrl+F */
		zona = 1;
		sucio = 1;
		return 0;
	}
	if (t == SO_ESC) {
		/* (del contenido a la lista; de la lista, se cierra) */
		if (zona == 3) {
			zona = 0;
			sucio = 1;
			return 0;
		}
		return 1;
	}
	if (zona == 0) {
		if (t == SO_T_ARRIBA && sec > 0)
			a_seccion(sec - 1);
		else if (t == SO_T_ABAJO && sec < S_N - 1)
			a_seccion(sec + 1);
		else if (t == SO_INTRO || t == SO_T_DERECHA || t == SO_TAB) {
			zona = 3;
			rehace();
			foco = siguiente_foco(-1, 1);
		} else if (t > 32 && t < SO_T_BASE) {
			zona = 1;
			cm_pon(&cbusca, "");
			cm_tecla(&cbusca, s);
		}
		sucio = 1;
		return 0;
	}
	/* el contenido */
	rehace();
	switch (t) {
	case SO_T_ARRIBA:
	case SO_T_MAYUS_TAB:
		foco = siguiente_foco(foco, -1);
		break;
	case SO_T_ABAJO:
	case SO_TAB:
		foco = siguiente_foco(foco, 1);
		break;
	case SO_T_IZQUIERDA:
	case SO_T_DERECHA:
		if (foco >= 0 && foco < nf) {
			fila *f = &F[foco];
			int d = t == SO_T_DERECHA ? 1 : -1;

			if (f->tipo == F_DESLIZADOR)
				haz(foco, f->valor + d * 5 < 0 ? 0 : f->valor + d * 5 > f->max ? f->max : f->valor + d * 5);
			else if (f->tipo == F_OPCIONES) {
				int n = 1;
				const char *o;

				for (o = f->opciones; *o; o++)
					n += *o == '|';
				if (f->valor + d >= 0 && f->valor + d < n)
					haz(foco, f->valor + d);
			} else if (t == SO_T_IZQUIERDA)
				zona = 0;
		} else if (t == SO_T_IZQUIERDA)
			zona = 0;
		break;
	case ' ':
	case SO_INTRO:
		if (foco >= 0 && foco < nf) {
			fila *f = &F[foco];

			if (f->tipo == F_INTERRUPTOR)
				haz(foco, !f->valor);
			else if (f->tipo == F_BOTON || f->tipo == F_CAMPO)
				haz(foco, 0);
		}
		break;
	}
	sucio = 1;
	return 0;
}

static void raton(const so_suceso *s)
{
	int cual, q = zona_en(s->x, s->y, &cual);

	if (s->clase == SO_MUEVE) {
		if (arrastra_fila >= 0 && (s->botones & SO_BOTON_IZQ)) {
			int i;

			for (i = 0; i < nz; i++)
				if (Z[i].que == Z_DESLIZA && Z[i].cual == arrastra_fila) {
					haz(arrastra_fila, pz_deslizador_valor(Z[i].x, Z[i].an, s->x, F[arrastra_fila].max));
					break;
				}
			return;
		}
		if (q == Z_FILA && zona != 3)
			q = Z_FILA;
		if (q != encima_que || cual != encima_cual) {
			encima_que = q;
			encima_cual = cual;
			sucio = 1;
		}
		return;
	}
	if (s->clase == SO_SUBE) {
		arrastra_fila = -1;
		return;
	}
	if (s->clase != SO_BAJA || !(s->botones & SO_BOTON_IZQ))
		return;
	sucio = 1;
	switch (q) {
	case Z_SECCION:
		a_seccion(cual);
		zona = 0;
		break;
	case Z_BUSCA:
		zona = 1;
		cm_raton(&cbusca, s->x, s->veces, 0);
		break;
	case Z_OPCION:
		foco = cual / 16;
		zona = 3;
		haz(cual / 16, cual % 16);
		break;
	case Z_INTERRUPTOR:
		foco = cual;
		zona = 3;
		haz(cual, !F[cual].valor);
		break;
	case Z_DESLIZA: {
		int i;

		foco = cual;
		zona = 3;
		arrastra_fila = cual;
		for (i = 0; i < nz; i++)
			if (Z[i].que == Z_DESLIZA && Z[i].cual == cual) {
				haz(cual, pz_deslizador_valor(Z[i].x, Z[i].an, s->x, F[cual].max));
				break;
			}
		break;
	}
	case Z_BOTON:
		foco = cual;
		zona = 3;
		haz(cual, 0);
		break;
	case Z_CAMPO:
		zona = 2;
		cm_raton(&prueba_teclado, s->x, s->veces, 0);
		break;
	case Z_FILA:
		foco = cual;
		zona = 3;
		break;
	default:
		if (zona == 1 || zona == 2)
			zona = 0;
	}
}

static void cada_rato(void)
{
	static u32 t_antes;
	u32 ahora = so_tics();

	if (hijo_admin > 0) {
		int st;
		pid_t r = waitpid(hijo_admin, &st, WNOHANG);

		if (r == hijo_admin) {
			char t[200];
			int c = WIFEXITED(st) ? WEXITSTATUS(st) : -1;

			fmt(t, sizeof t, c == 0 ? "Hecho: %s." : "No se ha hecho: %s (la contraseña o lo de fuera).", hijo_que);
			if (strcmp(hijo_que, "la cuenta nueva") || c != 0)
				avisa(t);
			dice("ajustes: %s: código %d", hijo_que, c);
			hijo_admin = 0;
			sucio = 1;
		} else if (r < 0 && errno == ECHILD) {
			/* [h64-aviso-actualizar] la capa «so» ignora SIGCHLD (sin zombis):
			 * el hijo ya no está y su código no se sabe. Antes se quedaba
			 * «aún está abierto lo de antes» para siempre; ahora se vuelve a
			 * leer lo de fuera (el interruptor, lo de ACTUALIZA.CFG) */
			dice("ajustes: %s: acabado", hijo_que);
			hijo_admin = 0;
			sucio = 1;
		}
	}
	/* (el reloj, la batería y el Wi-Fi: cada segundo, si se ven) */
	if (ahora - t_antes >= so_hz()) {
		t_antes = ahora;
		if (sec == S_FECHA || sec == S_ENERGIA || sec == S_RED || cbusca.t[0])
			sucio = 1;
	}
	if (aviso[0] && ahora - aviso_t > 15 * so_hz()) {
		aviso[0] = 0;
		sucio = 1;
	}
	/* [WDDM] la resolución nueva, sin conservar: a la de antes */
	if (res.antes_an && (int)(ahora - res.hasta) >= 0) {
		int an = res.antes_an, al = res.antes_al;

		res.antes_an = 0;
		pon_resolucion(an, al);
		avisa("No se ha pulsado «Conservar»: la resolución ha vuelto a la de antes.");
		dice("ajustes: resolución: vuelve a %dx%d", an, al);
		rehace();
	}
}

int ofi_principal(const char *args)
{
	int pan, pal, s;
	char a[200];

	copia(a, args ? args : "", sizeof a);
	if (!strncmp(a, "--oscuro", 8) || !strncmp(a, "--claro", 7)) {
		setenv("OFI_TEMA", a[2] == 'o' ? "oscuro" : "claro", 1);
		memmove(a, a + (a[2] == 'o' ? 8 : 7), largo(a + (a[2] == 'o' ? 8 : 7)) + 1);
		while (a[0] == ' ')
			memmove(a, a + 1, largo(a));
	}
	for (s = 0; s < S_N; s++)
		if (a[0] && iguales_sin_caja(a, SECC_ARG[s]))
			sec = s;
	letras_inicia();
	hoy_inicia("ajustes");
	so_pantalla(&pan, &pal);
	AN = pan * 3 / 4;
	AL = pal * 4 / 5;
	if (AN < 880)
		AN = pan < 880 ? pan : 880;
	if (AL < 600)
		AL = pal < 600 ? pal : 600;
#ifndef OFI_HISPA64
	if (getenv("OFI_VENTANA")) {
		AN = atoi(getenv("OFI_VENTANA"));
		if (strchr(getenv("OFI_VENTANA"), 'x'))
			AL = atoi(strchr(getenv("OFI_VENTANA"), 'x') + 1);
	}
#endif
	V = so_ventana("Ajustes", AN, AL);
	if (!V || !lz_nuevo(&L, AN, AL))
		return 1;
	so_centra(V);
	lee_volumen();
	a_seccion(sec);
	dice("ajustes: lista (tema %s, letra %d)", ui_t->nombre, hoy_letra_actual());
	for (;;) {
		so_suceso ev;

		if (sucio) {
			pinta();
			if (cuadro)
				ui_cuadro_pinta(&L, cuadro);
			if (CL.abierto)
				pinta_clave();
			if (cuadro || CL.abierto)
				so_mapa(V, 0, 0, AN, AL, L.p, L.paso);
		}
		if (!so_lee_suceso_plazo(V, &ev, 250)) {
			cada_rato();
			continue;
		}
		if (ev.clase == SO_SALE)
			break;
		if (ev.clase == SO_TAMANO && ev.x > 0 && ev.y > 0) {
			lz_suelta(&L);
			if (!lz_nuevo(&L, ev.x, ev.y))
				break;
			AN = ev.x;
			AL = ev.y;
			sucio = 1;
			continue;
		}
		if (CL.abierto) {
			if (ev.clase == SO_CERRAR)
				clave_cierra(0);
			else
				suceso_clave(&ev);
			continue;
		}
		if (cuadro) {
			if (ev.clase == SO_CERRAR)
				Q.cerrado = -1;
			else
				ui_cuadro_suceso(cuadro, V, &ev);
			if (Q.cerrado != -9999) {
				int id = Q.cerrado;
				void (*f)(int) = al_cerrar;

				cuadro = NULL;
				dice("ajustes: cuadro cerrado (%d)", id);
				if (f)
					f(id);
			}
			sucio = 1;
			continue;
		}
		switch (ev.clase) {
		case SO_CERRAR:
			goto fuera;
		case SO_TECLA:
			if (tecla(&ev))
				goto fuera;
			break;
		case SO_BAJA:
		case SO_MUEVE:
		case SO_SUBE:
			raton(&ev);
			break;
		case SO_RUEDA:
			desp -= ev.pasos * lz_ui_alto() * 3;
			if (desp > alto_contenido - AL)
				desp = alto_contenido - AL;
			if (desp < 0)
				desp = 0;
			sucio = 1;
			break;
		case SO_FOCO:
			sucio = 1;
			break;
		}
	}
fuera:
	dice("ajustes: adiós");
	so_cierra_ventana(V);
	return 0;
}
