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
int gd_escudo_lanza(const char *ruta8) { (void)ruta8; return -1; }	/* (sin Escudo) */
int gd_escudo_acabado(int tarea) { (void)tarea; return 2; }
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
		mira(gd[y]->est == GD_HECHA && gd[y]->res == GD_R_HUELLA_MAL && strstr(gd[y]->error, "no coincide"), "comprobar: la huella que no coincide se dice", gd[y]->error);
		mira(gd[z]->est == GD_HECHA && gd[z]->res == GD_R_TAMANO_MAL && strstr(gd[z]->error, "tamaño"), "comprobar: el tamaño que no es el del servidor se dice", gd[z]->error);
		gd_texto_estado(gd[y], t, sizeof t);
		mira(strstr(t, "distinta") != 0, "el estado, en texto: «¡Huella SHA-256 distinta!»", t);
		mira(gd_se_puede(y, 'i') && !gd_se_puede(x, 'i'), "se puede reintentar la de la huella mala (no la buena)", "");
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
