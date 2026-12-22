/* gestdesc/prueba_cola.c - (GESTOR) la prueba de la lista del gestor de
 * descargas en el anfitrión (Linux), con las llamadas al sistema de mentira
 * (las rutas C:\... van a una carpeta): las líneas pegadas (dirección y
 * huella), los nombres sin pisar otro (ni el .PAR de otra), los paquetes
 * juntos, subir y bajar en la cola, guardar y cargar la lista, las .ENT que
 * mandan los demás (dsc_al_gestor), comprobar al acabar (el tamaño y la
 * huella SHA-256), lo que no se puede lanzar y los textos.
 * Dice «BIEN ...» o «MAL ...» por cada cosa.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "cola.h"

static const char *raiz;
static int malos;
static unsigned reloj = 1000;
static void mira(int bien, const char *que, const char *tiene)
{
	if (bien) printf("BIEN %s\n", que);
	else { printf("MAL %s (da «%s»)\n", que, tiene ? tiene : ""); malos++; }
}
static void ruta(const char *r, char *d)
{
	int k;
	if (r[1] == ':') r += 2;
	sprintf(d, "%s%s", raiz, r);
	for (k = (int)strlen(raiz); d[k]; k++) if (d[k] == '\\') d[k] = '/';
}
unsigned dsc_sc_prueba(unsigned n, unsigned long a, unsigned long b, unsigned long c)
{
	char r[2048], r2[2048];
	int k;
	struct stat st;
	switch (n) {
	case 4: return reloj;
	case 15: return 100;
	case 200: return 0;			/* sin usuarios */
	case 7:
		ruta((const char *)a, r);
		k = open(r, b == 2 ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY, 0644);
		if (k < 0) return 0xFFFFFFFFu;
		return (unsigned)k + 1;
	case 8: { ssize_t x = read((int)a - 1, (void *)b, c); return x < 0 ? 0xFFFFFFFCu : (unsigned)x; }
	case 13: if (fstat((int)a - 1, &st)) return 0xFFFFFFFCu; return (unsigned)st.st_size;
	case 18: { ssize_t x = write((int)a - 1, (const void *)b, c); return x < 0 ? 0xFFFFFFFCu : (unsigned)x; }
	case 9: close((int)a - 1); return 0;
	case 21: ruta((const char *)a, r); return unlink(r) ? 0xFFFFFFFFu : 0;
	case 22: ruta((const char *)a, r); ruta((const char *)b, r2); return rename(r, r2) ? 0xFFFFFFFFu : 0;
	case 23: ruta((const char *)a, r); if (mkdir(r, 0755) == 0) return 0; return 0xFFFFFFF7u;
	case 239: return 0;			/* (el cerrojo: nadie lo tiene) */
	}
	return 0xFFFFFFF9u;			/* (lanzar, esperar...: no se puede) */
}

/* lo que da quien enlaza */
unsigned gd_tics(void) { return reloj; }
unsigned gd_hz(void) { return 100; }
void gd_duerme(void) { reloj += 5; }
/* Escudo, de mentira: -1 no está, -2 está y no se puede lanzar, o una tarea
 * (7) que acaba con el código escudo_codigo */
static int escudo_lanza = -1, escudo_codigo = 2;
int gd_escudo_lanza(const char *ruta8) { (void)ruta8; return escudo_lanza; }
int gd_escudo_acabado(int tarea) { (void)tarea; return escudo_codigo; }
static int en_disco(const char *r8) { char r[2048]; ruta(r8, r); return access(r, F_OK) == 0; }
static int lista_lleva(const char *que)
{
	char r[2048], d[16384];
	FILE *l;
	size_t m;
	snprintf(r, sizeof r, "%s/DESCARGA/TRABAJOS/GESTOR.LST", raiz);
	l = fopen(r, "rb");
	m = l ? fread(d, 1, sizeof d - 1, l) : 0;
	d[m] = 0;
	if (l) fclose(l);
	return strstr(d, que) != 0;
}
int gd_abre_leer(const char *ruta8) { char r[2048]; int k; ruta(ruta8, r); k = open(r, O_RDONLY); return k; }
int gd_lee(int m, void *d, int n) { return (int)read(m, d, (size_t)n); }
void gd_cierra_archivo(int m) { close(m); }
void gd_serie(const char *t8) { printf("  serie: %s\n", t8); }

static void escribe(const char *r8, const char *t)
{
	char r[2048];
	FILE *f;
	ruta(r8, r);
	f = fopen(r, "wb");
	if (f) { fputs(t, f); fclose(f); }
}
static int busca(const char *nombre)
{
	int i;
	for (i = 0; i < gd_n; i++) if (!strcmp(gd_nombre(gd[i]), nombre)) return i;
	return -1;
}
static void linea(const char *l, int esperado, const char *url, const char *sha)
{
	char u[DSC_URL], s[80], q[400];
	int r = gd_linea(l, u, sizeof u, s);
	snprintf(q, sizeof q, "gd_linea(«%s») = %d", l, esperado);
	mira(r == esperado && (!url || !strcmp(u, url)) && (!sha || !strcmp(s, sha)), q, u);
}

int main(int argc, char **argv)
{
	static const char *H = "9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08";	/* sha256("test") */
	char t[4096], r[600];
	int i, a, b, c, p, k;
	raiz = argc > 1 ? argv[1] : "/tmp/prueba_cola";
	mkdir(raiz, 0755);
	/* ---- las líneas ---- */
	linea("https://ejemplo.es/a.zip", 1, "https://ejemplo.es/a.zip", "");
	linea("  http://10.0.2.2:8000/x.bin\t\r", 1, "http://10.0.2.2:8000/x.bin", "");
	linea("https://ejemplo.es/a.zip  9F86D081884C7D659A2FEAA0C55AD015A3BF4F1B2B0B822CD15D6C15B0F00A08", 1, "https://ejemplo.es/a.zip", H);
	linea("https://ejemplo.es/a.zip sha256:9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08", 1, 0, H);
	linea("https://ejemplo.es/a.zip 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a0", -2, 0, "");
	linea("https://ejemplo.es/a.zip 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08 y algo", -2, 0, "");
	linea("ftp://ejemplo.es/a.zip", -1, "", 0);
	linea("file:///C:/HISPA/NUCLEO.BIN", -1, "", 0);
	linea("http://", -1, "", 0);
	linea("http:///camino", -1, "", 0);
	linea("", 0, "", 0);
	linea("   ", 0, "", 0);
	linea("# un comentario", 0, "", 0);
	/* ---- añadir: los nombres ---- */
	mira(gd_inicia() == 0, "gd_inicia: la carpeta del motor (sin usuarios, C:\\DESCARGA\\TRABAJOS)", gd_error);
	snprintf(r, sizeof r, "%s/DESCARGA", raiz);
	mkdir(r, 0755);
	escribe("C:\\DESCARGA\\ya.bin", "estaba");
	a = gd_anade("http://s/ya.bin", "C:\\DESCARGA", 0, 0, 0, 0, 0);
	mira(a >= 0 && !strcmp(gd[a]->destino, "C:\\DESCARGA\\ya (2).bin"), "con ya.bin en el disco, la nueva es «ya (2).bin»", a >= 0 ? gd[a]->destino : gd_error);
	b = gd_anade("http://otro/ya.bin", "C:\\DESCARGA\\", 0, 0, 0, 0, 0);
	mira(b >= 0 && !strcmp(gd[b]->destino, "C:\\DESCARGA\\ya (3).bin"), "y otra con el mismo nombre en la lista: «ya (3).bin» (y la barra del final no estorba)", b >= 0 ? gd[b]->destino : gd_error);
	c = gd_anade("http://s/ya%20(2).txt", "C:\\DESCARGA", 0, 0, 0, 0, 0);
	mira(c >= 0 && !strcmp(gd[c]->destino, "C:\\DESCARGA\\ya (2) (2).txt"), "«ya (2).txt» bajaría a «ya (2).PAR», el de otra: «ya (2) (2).txt»", c >= 0 ? gd[c]->destino : gd_error);
	mira(gd_anade("ftp://s/x", "C:\\DESCARGA", 0, 0, 0, 0, 0) < 0, "gd_anade no acepta ftp://", "");
	mira(gd_anade("http://s/x", "DESCARGA", 0, 0, 0, 0, 0) < 0, "gd_anade pide la carpeta con su unidad", "");
	mira(gd_anade("http://s/a\x01b", "C:\\DESCARGA", 0, 0, 0, 0, 0) < 0, "gd_anade no acepta letras de control en la dirección", "");
	i = gd_anade("http://s/programa.exe", "C:\\DESCARGA", 0, 0, 0, 0, 0);
	mira(i >= 0 && gd[i]->programa, "programa.exe: se apunta que es un programa (no se abre nunca)", "");
	/* ---- los paquetes, juntos ---- */
	p = gd_paquete_nuevo("Fotos\tde\nverano");
	mira(p > 0 && !strcmp(gd_paq[p].nombre, "Fotos de verano"), "un paquete nuevo, sin letras de control en el nombre", p ? gd_paq[p].nombre : gd_error);
	gd_anade("http://s/f1.jpg", "C:\\DESCARGA", 0, H, 0, 0, p);
	gd_anade("http://s/f2.jpg", "C:\\DESCARGA", 0, 0, 0, 0, p);
	gd_anade("http://s/suelta.zip", "C:\\DESCARGA", 0, 0, "sesion=1", 0, 0);
	k = gd_anade("http://s/f3.jpg", "C:\\DESCARGA", 0, 0, 0, 0, p);
	mira(k == busca("f2.jpg") + 1 && busca("suelta.zip") == k + 1, "la tercera del paquete va detrás de las suyas (el paquete, junto), no al final", "");
	/* ---- subir y bajar ---- */
	i = busca("suelta.zip");
	mira(gd_mueve(i, 0, 1) && busca("suelta.zip") == busca("f1.jpg") - 1 && busca("f3.jpg") == busca("suelta.zip") + 3,
	     "subir una suelta: salta el paquete entero (que sigue junto)", "");
	mira(gd_mueve(0, p, 1) && gd[busca("f1.jpg")]->paq == p && busca("f1.jpg") < busca("suelta.zip"), "subir el paquete: pasa delante de la suelta", "");
	i = busca("f2.jpg");
	mira(gd_mueve(i, 0, 0) && busca("f3.jpg") == i && busca("f2.jpg") == i + 1, "bajar una del paquete: dentro de su paquete", "");
	i = busca("f2.jpg");
	mira(!gd_mueve(i, 0, 0), "la última del paquete no sale de él al bajarla", "");
	mira(!gd_mueve(0, 0, 1), "la primera no sube más", "");
	/* ---- guardar y cargar ---- */
	gd_limite = 256;
	gd_simultaneas = 3;
	gd_vigila = 0;
	k = gd_n;
	snprintf(t, sizeof t, "%s|%s|%s", gd[0]->destino, gd[k - 1]->destino, gd[busca("f1.jpg")]->sha);
	mira(gd_guarda() == 0, "gd_guarda: GESTOR.LST", gd_error);
	for (i = 0; i < gd_n; i++) free(gd[i]->galleta), free(gd[i]);
	gd_n = 0;
	memset(gd_paq, 0, sizeof gd_paq);
	gd_limite = 0; gd_simultaneas = 2; gd_vigila = 1;
	mira(gd_carga() == 0 && gd_n == k, "gd_carga: las mismas descargas", gd_error);
	snprintf(r, sizeof r, "%s|%s|%s", gd[0]->destino, gd[gd_n - 1]->destino, busca("f1.jpg") >= 0 ? gd[busca("f1.jpg")]->sha : "");
	mira(!strcmp(t, r), "y en el mismo orden, con su huella", r);
	mira(gd_limite == 256 && gd_simultaneas == 3 && gd_vigila == 0, "y los ajustes: el límite, cuántas a la vez y el portapapeles", "");
	i = busca("f1.jpg");
	mira(i >= 0 && gd[i]->paq && !strcmp(gd_paq[gd[i]->paq].nombre, "Fotos de verano") && gd[busca("f3.jpg")]->paq == gd[i]->paq, "y el paquete, con su nombre", "");
	i = busca("suelta.zip");
	mira(i >= 0 && gd[i]->galleta && !strcmp(gd[i]->galleta, "sesion=1") && gd[i]->est == GD_COLA, "y la galleta de la suelta", "");
	/* ---- lo que manda otro: una .ENT ---- */
	mira(dsc_al_gestor("http://s/nav.bin", "C:\\DESCARGA\\nav.bin", 0, 0, "g=1", 0, 0) < 0, "dsc_al_gestor sin GESTDESC.BIN: -1 (quien llama la baja él)", "");
	snprintf(r, sizeof r, "%s/HISPA", raiz); mkdir(r, 0755);
	escribe("C:\\HISPA\\GESTDESC.BIN", "x");
	k = dsc_al_gestor("http://s/nav.bin", "C:\\DESCARGA\\nav.bin", 0, 5000, "g=1\r\nX: y", 0, "Del navegador");
	mira(k == 1, "dsc_al_gestor con el gestor instalado y sin escritorio: 1 (se deja; la bajará al abrirlo)", "");
	{
		FILE *l;
		char n[600] = "", d[4096];
		size_t m;
		snprintf(r, sizeof r, "ls %s/DESCARGA/TRABAJOS/G*.ENT 2>/dev/null", raiz);
		l = popen(r, "r");
		if (l && fgets(n, sizeof n, l)) n[strcspn(n, "\n")] = 0;
		if (l) pclose(l);
		l = fopen(n, "rb");
		m = l ? fread(d, 1, sizeof d - 1, l) : 0;
		d[m] = 0;
		if (l) fclose(l);
		mira(strstr(d, "url=http://s/nav.bin\r\n") && strstr(d, "destino=C:\\DESCARGA\\nav.bin\r\n") && strstr(d, "max=5000\r\n")
		     && strstr(d, "galleta=g=1X: y\r\n") && strstr(d, "paquete=Del navegador\r\n"), "la .ENT: la dirección, el destino, max=, la galleta sin saltos de línea y el paquete", d);
		k = gd_entrada(d);
		mira(k >= 0 && gd[k]->fijo && !strcmp(gd[k]->destino, "C:\\DESCARGA\\nav.bin") && gd[k]->max == 5000 && gd[k]->paq
		     && !strcmp(gd_paq[gd[k]->paq].nombre, "Del navegador"), "gd_entrada: con su destino (fijo), max= y en su paquete", k >= 0 ? gd[k]->destino : gd_error);
		k = gd_entrada("url=http://s/consola.txt\r\ncarpeta=C:\\DESCARGA\r\nsha=9F86D081884C7D659A2FEAA0C55AD015A3BF4F1B2B0B822CD15D6C15B0F00A08\r\n");
		mira(k >= 0 && !gd[k]->fijo && !strcmp(gd[k]->destino, "C:\\DESCARGA\\consola.txt") && !strcmp(gd[k]->sha, H), "gd_entrada: con carpeta (el nombre, de la dirección) y la huella", k >= 0 ? gd[k]->destino : gd_error);
	}
	/* ---- comprobar al acabar ---- */
	{
		int x, y, z;
		for (i = 0; i < gd_n; i++) gd[i]->est = GD_PAUSA;	/* (que no empiece nada) */
		x = gd_anade("http://s/bien.txt", "C:\\DESCARGA", 0, H, 0, 0, 0);
		y = gd_anade("http://s/mal.txt", "C:\\DESCARGA", 0, H, 0, 0, 0);
		z = gd_anade("http://s/corto.txt", "C:\\DESCARGA", 0, 0, 0, 0, 0);
		escribe(gd[x]->destino, "test");
		escribe(gd[y]->destino, "tesT");
		escribe(gd[z]->destino, "123");
		gd[x]->est = gd[y]->est = gd[z]->est = GD_COMPRUEBA;
		gd[x]->total = gd[y]->total = 4;
		gd[z]->total = 10;
		sha256_empieza(&gd[x]->c_sha);
		sha256_empieza(&gd[y]->c_sha);
		for (k = 0; k < 5; k++) gd_atiende();
		mira(gd[x]->est == GD_HECHA && gd[x]->res == GD_R_HUELLA_BIEN && gd[x]->escudo == GD_E_SIN, "comprobar: la huella SHA-256 que coincide (y sin Escudo, se dice)", "");
		/* (GD-1) la huella o el tamaño distintos: FALLIDA (no «hecha») y apartada como NOMBRE.MAL */
		mira(gd[y]->est == GD_FALLIDA && gd[y]->res == GD_R_HUELLA_MAL && strstr(gd[y]->error, "no coincide"), "(GD-1) la huella que no coincide: FALLIDA (ya no «hecha»), y se dice", gd[y]->error);
		mira(gd[z]->est == GD_FALLIDA && gd[z]->res == GD_R_TAMANO_MAL && strstr(gd[z]->error, "tamaño"), "(GD-1) el tamaño que no es el del servidor: FALLIDA, y se dice", gd[z]->error);
		mira(!en_disco("C:\\DESCARGA\\mal.txt") && en_disco("C:\\DESCARGA\\mal.MAL") && !strcmp(gd[y]->mal, "C:\\DESCARGA\\mal.MAL") && strstr(gd[y]->error, "apartado como mal.MAL"),
		     "(GD-1) y el archivo, apartado: ya no está con su nombre (mal.txt), está como mal.MAL, y se dice", gd[y]->error);
		mira(!en_disco("C:\\DESCARGA\\corto.txt") && en_disco("C:\\DESCARGA\\corto.MAL"), "(GD-1) lo mismo con el del tamaño: corto.MAL", gd[z]->mal);
		mira(en_disco("C:\\DESCARGA\\bien.txt"), "(la de la huella buena sigue con su nombre)", "");
		gd_texto_estado(gd[y], t, sizeof t);
		mira(!strcmp(t, "Fallida: huella distinta"), "(GD-1) el estado, en texto: «Fallida: huella distinta»", t);
		mira(gd_se_puede(y, 'i') && !gd_se_puede(x, 'i'), "se puede reintentar la de la huella mala (no la buena)", "");
		{
			int pq = gd_paquete_nuevo("Con una mala"), n, baj, col, hec, mal, w;
			unsigned h, tt, v;
			w = gd_anade("http://s/pmal.txt", "C:\\DESCARGA", 0, H, 0, 0, pq);
			escribe(gd[w]->destino, "otra cosa");
			gd[w]->est = GD_COMPRUEBA;
			for (k = 0; k < 5; k++) gd_atiende();
			gd_suma_paquete(pq, &n, &h, &tt, &v, &baj, &col, &hec, &mal);
			mira(n == 1 && hec == 0 && mal == 1 && gd[w]->est == GD_FALLIDA, "(GD-1) en su paquete no cuenta como hecha: 0 hechas, 1 mal (y sin haber empezado la huella a mano: se empieza al abrir)", "");
			/* otra vez con el .MAL ya puesto: no se pisa, «pmal (2).MAL» */
			gd[w]->est = GD_COMPRUEBA; gd[w]->mal[0] = 0;
			escribe(gd[w]->destino, "otra cosa más");
			for (k = 0; k < 5; k++) gd_atiende();
			mira(!strcmp(gd[w]->mal, "C:\\DESCARGA\\pmal (2).MAL") && en_disco("C:\\DESCARGA\\pmal.MAL"), "(GD-1) si ya hay un pmal.MAL no se pisa: «pmal (2).MAL»", gd[w]->mal);
			gd[w]->est = GD_PAUSA;
		}
		/* (GD-1) guardada y cargada sigue fallida, con lo apartado; «Reintentar» lo borra */
		gd_guarda();
		mira(lista_lleva("mal.MAL"), "(GD-1) GESTOR.LST apunta lo apartado", "");
		mira(gd_reintenta(z) == 0 && !en_disco("C:\\DESCARGA\\corto.MAL") && gd[z]->est == GD_COLA && !gd[z]->mal[0], "(GD-1) «Reintentar» borra lo apartado (corto.MAL) y la pone en la cola", "");
		gd[z]->est = GD_PAUSA;
		/* (GD-2, GD-4) Escudo: solo «limpio» con el código 0 */
		{
			static const int cod[] = { 3, 4, 5, 2, 77 };
			int w, j;
			escudo_lanza = 7;
			for (j = 0; j < 5; j++) {
				char u[80];
				snprintf(u, sizeof u, "http://s/esc%d.bin", j);
				w = gd_anade(u, "C:\\DESCARGA", 0, 0, "sesion=secreta", 0, 0);
				escribe(gd[w]->destino, "algo");
				gd[w]->est = GD_COMPRUEBA;
				escudo_codigo = cod[j];
				for (k = 0; k < 5; k++) gd_atiende();
				snprintf(u, sizeof u, "(GD-2) Escudo acaba con el código %d (%s): «no revisado», nunca «limpio»", cod[j],
					 cod[j] == 3 ? "no ha podido abrirlo" : cod[j] == 4 ? "no mirado entero" : cod[j] == 5 ? "apagado para las descargas" : "otro");
				mira(gd[w]->est == GD_HECHA && gd[w]->escudo == (cod[j] == 5 ? GD_E_APAGADO : GD_E_NO_REVISADO) && gd[w]->escudo != GD_E_LIMPIO, u, "");
				if (!j) mira(gd[w]->galleta == 0, "(GD-3) acabada: la galleta de la página, soltada", "");
			}
			w = gd_anade("http://s/limpio.bin", "C:\\DESCARGA", 0, 0, 0, 0, 0);
			escribe(gd[w]->destino, "algo");
			gd[w]->est = GD_COMPRUEBA;
			escudo_codigo = 0;
			for (k = 0; k < 5; k++) gd_atiende();
			mira(gd[w]->est == GD_HECHA && gd[w]->escudo == GD_E_LIMPIO, "(GD-2) y con el código 0, «limpio»", "");
			w = gd_anade("http://s/virus.bin", "C:\\DESCARGA", 0, 0, "sesion=secreta2", 0, 0);
			escribe(gd[w]->destino, "algo");
			gd[w]->est = GD_COMPRUEBA;
			escudo_codigo = 1;
			for (k = 0; k < 5; k++) gd_atiende();
			mira(gd[w]->est == GD_FALLIDA && gd[w]->res == GD_R_VIRUS && !gd[w]->galleta && !gd_se_puede(w, 'i'), "(GD-3) Escudo encuentra algo: fallida sin reintento, y la galleta soltada", "");
			escudo_lanza = -2;
			w = gd_anade("http://s/nolanza.bin", "C:\\DESCARGA", 0, 0, 0, 0, 0);
			escribe(gd[w]->destino, "algo");
			gd[w]->est = GD_COMPRUEBA;
			for (k = 0; k < 5; k++) gd_atiende();
			mira(gd[w]->est == GD_HECHA && gd[w]->escudo == GD_E_NO_REVISADO, "(GD-4) Escudo está pero no se puede lanzar: «no revisado» (no «no está instalado»)", "");
			escudo_lanza = -1;
			/* (GD-3) cancelar suelta la galleta; y en la lista guardada no queda ninguna de las acabadas */
			w = gd_anade("http://s/cancelada.bin", "C:\\DESCARGA", 0, 0, "sesion=secreta3", 0, 0);
			gd[w]->est = GD_PAUSA;
			mira(gd[w]->galleta != 0 && gd_cancela(w) == 0 && gd[w]->est == GD_CANCELADA && gd[w]->galleta == 0, "(GD-3) cancelada: la galleta, soltada", "");
			w = gd_anade("http://s/encola.bin", "C:\\DESCARGA", 0, 0, "sesion=hacefalta", 0, 0);
			gd[w]->est = GD_PAUSA;
			gd_guarda();
			mira(!lista_lleva("sesion=secreta") && lista_lleva("sesion=hacefalta"), "(GD-3) en GESTOR.LST no queda la galleta de lo acabado, lo cancelado ni lo que tenía algo malo; la de la que espera, sí", "");
		}
		/* (GD-5) la lista guardada: el destino se mira como al añadir */
		{
			char r2[2048], d[16384];
			FILE *l;
			size_t m;
			int antes = gd_n, j;
			snprintf(r2, sizeof r2, "%s/DESCARGA/TRABAJOS/GESTOR.LST", raiz);
			l = fopen(r2, "rb"); m = l ? fread(d, 1, sizeof d - 600, l) : 0; d[m] = 0; if (l) fclose(l);
			strcat(d, "D\t1\t0\t0\t0\t0\t0\t0\t0\t\tsinunidad.bin\thttp://s/a1\t\t\t\r\n");
			strcat(d, "D\t1\t0\t0\t0\t0\t0\t0\t0\t\tC:\\DESCARGA\\con\"comillas.bin\thttp://s/a2\t\t\t\r\n");
			strcat(d, "D\t1\t0\t0\t0\t0\t0\t0\t0\t\tC:\\DESCARGA\\con\x01" "control.bin\thttp://s/a3\t\t\t\r\n");
			strcat(d, "D\t7\t0\t0\t3\t0\t0\t0\t0\t\tC:\\DESCARGA\\vale.bin\thttp://s/a4\t\t\t..\\..\\HISPA\\NUCLEO.BIN\r\n");
			strcat(d, "D\t1\t0\t0\t0\t0\t0\t0\t0\t\tC:\\DESCARGA\\buena.bin\thttp://s/a5\t\t\t\r\n");
			/* (J-2) «mal» con otra ruta (no un .MAL, o de otra carpeta): la descarga se toma, lo apartado no */
			strcat(d, "D\t7\t0\t0\t3\t0\t0\t0\t0\t\tC:\\DESCARGA\\j2a.bin\thttp://s/j2a\t\t\tC:\\HISPA\\GESTDESC.BIN\r\n");
			strcat(d, "D\t7\t0\t0\t3\t0\t0\t0\t0\t\tC:\\DESCARGA\\j2b.bin\thttp://s/j2b\t\t\tC:\\HISPA\\j2b.MAL\r\n");
			strcat(d, "D\t7\t0\t0\t3\t0\t0\t0\t0\t\tC:\\DESCARGA\\j2c.bin\thttp://s/j2c\t\t\tC:\\DESCARGA\\ya.bin\r\n");
			strcat(d, "D\t7\t0\t0\t3\t0\t0\t0\t0\t\tC:\\DESCARGA\\j2d.bin\thttp://s/j2d\t\t\tC:\\DESCARGA\\j2d.MAL\r\n");
			escribe("C:\\HISPA\\j2b.MAL", "no se toca");
			escribe("C:\\DESCARGA\\j2d.MAL", "apartado de verdad");
			l = fopen(r2, "wb"); if (l) { fwrite(d, 1, strlen(d), l); fclose(l); }
			for (j = 0; j < gd_n; j++) free(gd[j]->galleta), free(gd[j]);
			gd_n = 0;
			memset(gd_paq, 0, sizeof gd_paq);
			mira(gd_carga() == 0 && gd_n == antes + 5 && busca("buena.bin") >= 0 && busca("sinunidad.bin") < 0 && busca("control.bin") < 0 && busca("vale.bin") < 0,
			     "(GD-5) gd_carga mira el destino como gd_anade: sin unidad, con comillas, con letras de control (o lo apartado sin unidad), fuera; la buena, sí", gd_error);
			{
				int a = busca("j2a.bin"), b = busca("j2b.bin"), c = busca("j2c.bin"), e = busca("j2d.bin");
				mira(a >= 0 && b >= 0 && c >= 0 && e >= 0 && !gd[a]->mal[0] && !gd[b]->mal[0] && !gd[c]->mal[0] && !strcmp(gd[e]->mal, "C:\\DESCARGA\\j2d.MAL"),
				     "(J-2) de la lista guardada, «lo apartado» solo si es un NOMBRE.MAL de la carpeta del destino: un programa del sistema, un .MAL de otra carpeta y un archivo que no es .MAL no se toman; el bueno, sí", "");
				gd_reintenta(a); gd_reintenta(b); gd_reintenta(c); gd_reintenta(e);
				mira(en_disco("C:\\HISPA\\GESTDESC.BIN") && en_disco("C:\\HISPA\\j2b.MAL") && en_disco("C:\\DESCARGA\\ya.bin") && !en_disco("C:\\DESCARGA\\j2d.MAL"),
				     "(J-2) y «Reintentar» no borra nada de eso (GESTDESC.BIN, el .MAL de otra carpeta y ya.bin siguen en el disco); el apartado de verdad, sí", "");
				gd[a]->est = gd[b]->est = gd[c]->est = gd[e]->est = GD_PAUSA;
			}
			mira(gd_destino_vale("C:\\DESCARGA\\x.bin") == 0 && gd_destino_vale("DESCARGA\\x.bin") && gd_destino_vale("C:\\a\"b"), "(GD-5) gd_destino_vale, la misma para los dos", "");
			j = busca("mal.txt");
			mira(j >= 0 && gd[j]->est == GD_FALLIDA && gd[j]->res == GD_R_HUELLA_MAL && !strcmp(gd[j]->mal, "C:\\DESCARGA\\mal.MAL"), "(GD-1) cargada, la de la huella mala sigue fallida y con lo apartado", "");
			y = j;
			x = busca("bien.txt");
			for (j = 0; j < gd_n; j++) if (gd[j]->est == GD_COLA) gd[j]->est = GD_PAUSA;
		}
		/* (GD-8) el nombre del paquete tiene tope, con su error */
		{
			char largo[140], e[400];
			memset(largo, 'p', 120); largo[120] = 0;
			snprintf(e, sizeof e, "url=http://s/pl.bin\r\ncarpeta=C:\\DESCARGA\r\npaquete=%s\r\n", largo);
			int r1 = gd_entrada(e), r2;
			mira(r1 < 0 && strstr(gd_error, "paquete"), "(GD-8) gd_entrada: un nombre de paquete que no cabe se rechaza, con su error (no se recorta)", gd_error);
			r2 = dsc_al_gestor("http://s/pl.bin", 0, "C:\\DESCARGA", 0, 0, 0, largo);
			mira(r2 < 0 && strstr(dsc_ultimo_error(), "paquete"), "(GD-8) dsc_al_gestor: lo mismo, arriba, antes de escribir la .ENT", dsc_ultimo_error());
		}
		/* empezar: DESCARGA no se puede lanzar (aquí) -> no se ha podido, con su porqué */
		gd[y]->est = GD_COLA;
		for (k = 0; k < 4; k++) { reloj += 30; gd_atiende(); }
		mira(gd[y]->est == GD_FALLIDA && strstr(gd[y]->error, "DESCARGA"), "sin DESCARGA.BIN: «no se ha podido», con su porqué", gd[y]->error);
		gd_texto_estado(gd[y], t, sizeof t);
		mira(!strncmp(t, "No se ha podido: ", 17), "y el estado lo dice en texto", t);
	}
	/* ---- quitar ---- */
	k = gd_n;
	i = busca("f1.jpg");
	p = gd[i]->paq;
	gd_quita_paquete(p);
	mira(gd_n == k - 3 && busca("f2.jpg") < 0 && !gd_paq[p].usado, "quitar el paquete: sus tres descargas fuera", "");
	/* ---- los textos ---- */
	gd_texto_tamano(1536 * 1024, t, sizeof t);
	mira(!strcmp(t, "1,5 MB"), "1,5 MB", t);
	gd_texto_tamano(700, t, sizeof t);
	mira(!strcmp(t, "0,7 KB"), "700 octetos: 0,7 KB (cabe en la columna)", t);
	gd_texto_tiempo(200, t, sizeof t);
	mira(!strcmp(t, "3 min 20 s"), "3 min 20 s", t);
	for (i = 0; i < gd_n; i++) free(gd[i]->galleta), free(gd[i]);
	printf("%s\n", malos ? "prueba_cola: hay fallos" : "prueba_cola: todo bien");
	return malos != 0;
}
