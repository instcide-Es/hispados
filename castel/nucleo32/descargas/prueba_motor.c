/* descargas/prueba_motor.c - la prueba del motor de las descargas en el
 * anfitrión (Linux): los nombres saneados, lo que es un programa, la
 * extensión de un Content-Type, «foto (2).jpg» y el .TRA de un trabajo, con
 * las llamadas al sistema de mentira (las rutas C:\... van a una carpeta).
 * Dice «BIEN ...» o «MAL ...» por cada cosa.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "motor.h"

static const char *raiz;
static int malos;
static void mira(int bien, const char *que, const char *tiene)
{
	if (bien) printf("BIEN %s\n", que);
	else { printf("MAL %s (da «%s»)\n", que, tiene ? tiene : ""); malos++; }
}
/* «C:\A\B» -> raiz/A/B (los nombres, en la 437: se dejan tal cual) */
static void ruta(const char *r, char *d)
{
	int k;
	if (r[1] == ':') r += 2;
	sprintf(d, "%s%s", raiz, r);
	for (k = (int)strlen(raiz); d[k]; k++) if (d[k] == '\\') d[k] = '/';
}
static int fds[64];
unsigned dsc_sc_prueba(unsigned n, unsigned long a, unsigned long b, unsigned long c)
{
	char r[2048];
	int k;
	switch (n) {
	case 4: return 12345;
	case 15: return 100;
	case 200: return 0;			/* sin usuarios */
	case 7:
		ruta((const char *)a, r);
		k = open(r, b == 2 ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY, 0644);
		if (k < 0) return 0xFFFFFFFFu;
		return (unsigned)k + 1;
	case 8: { ssize_t x = read((int)a - 1, (void *)b, c); return x < 0 ? 0xFFFFFFFCu : (unsigned)x; }
	case 18: { ssize_t x = write((int)a - 1, (const void *)b, c); return x < 0 ? 0xFFFFFFFCu : (unsigned)x; }
	case 9: close((int)a - 1); return 0;
	case 21: ruta((const char *)a, r); return unlink(r) ? 0xFFFFFFFFu : 0;
	case 23: ruta((const char *)a, r); if (mkdir(r, 0755) == 0) return 0; return 0xFFFFFFF7u;
	}
	(void)fds;
	return 0xFFFFFFF9u;
}

static void nombre(const char *e, const char *esperado)
{
	char d[300], q[400];
	dsc_nombre_seguro(e, d, sizeof d);
	snprintf(q, sizeof q, "nombre seguro de «%s» es «%s»", e, esperado);
	mira(!strcmp(d, esperado), q, d);
}
static void de_url(const char *u, const char *esperado)
{
	char d[300], q[2600];
	dsc_nombre_de_url(u, d, sizeof d);
	snprintf(q, sizeof q, "el nombre de %s es «%s»", u, esperado);
	mira(!strcmp(d, esperado), q, d);
}

int main(int argc, char **argv)
{
	char d[300], r[600], t[4096];
	int n, k;
	FILE *f;
	raiz = argc > 1 ? argv[1] : "/tmp/prueba_motor";
	mkdir(raiz, 0755);
	nombre("foto.jpg", "foto.jpg");
	nombre("../../etc/passwd", "passwd");
	nombre("C:\\HISPA\\NUCLEO.BIN", "NUCLEO.BIN");
	nombre("..\\..\\AUTOEXEC.BAT", "AUTOEXEC.BAT");
	nombre("con", "_con");
	nombre("CON.txt", "_CON.txt");
	nombre("com1.jpg", "_com1.jpg");
	nombre("lpt9", "_lpt9");
	nombre("console.txt", "console.txt");
	nombre("  .oculto.  ", "oculto");
	nombre("a:b*c?d\"e<f>g|h", "a_b_c_d_e_f_g_h");
	nombre("Informe anual 2026.pdf", "Informe anual 2026.pdf");
	nombre("Peña y María.png", "Peña y María.png");
	nombre("linea\r\nnueva.txt", "linea_nueva.txt");
	nombre("factura\xe2\x80\xaegpj.exe", "factura_gpj.exe");	/* (el U+202E que da la vuelta al texto) */
	nombre("", "descarga");
	nombre("....", "descarga");
	nombre("\xff\xfe.txt", "txt");
	{
		char largo[400];
		memset(largo, 'a', 300); strcpy(largo + 300, ".jpg");
		dsc_nombre_seguro(largo, d, sizeof d);
		mira(strlen(d) <= 125, "un nombre de 304 letras se queda en 120 como mucho", d);
	}
	de_url("https://www.ejemplo.es/fotos/Pe%C3%B1a%20y%20Mar%C3%ADa.jpg?ancho=300#arriba", "Peña y María.jpg");
	de_url("http://10.0.2.2:8080/", "descarga");
	de_url("https://ejemplo.es", "descarga");
	de_url("https://ejemplo.es/a/%2e%2e%2f%2e%2e%2fNUCLEO.BIN", "NUCLEO.BIN");
	de_url("https://ejemplo.es/a/..%5C..%5Ccon", "_con");
	de_url("https://ejemplo.es/a/b%", "b%");
	mira(dsc_es_programa("virus.exe"), "virus.exe es un programa", "");
	mira(dsc_es_programa("FOTO.JPG.BAT"), "FOTO.JPG.BAT es un programa", "");
	mira(dsc_es_programa("NUCLEO.BIN"), "NUCLEO.BIN es un programa", "");
	mira(dsc_es_programa("malo.exe. . "), "«malo.exe. . » es un programa (el disco quita puntos y espacios del final)", "");
	mira(dsc_es_programa("x.hpq"), "x.hpq (un paquete) es un programa", "");
	mira(!dsc_es_programa("foto.jpg"), "foto.jpg no es un programa", "");
	mira(!dsc_es_programa("binario"), "«binario» no es un programa", "");
	mira(dsc_ext_de_tipo("image/png") && !strcmp(dsc_ext_de_tipo("image/png"), "png"), "image/png es .png", "");
	mira(dsc_ext_de_tipo("IMAGE/JPEG") && !strcmp(dsc_ext_de_tipo("IMAGE/JPEG"), "jpg"), "IMAGE/JPEG es .jpg", "");
	mira(!dsc_ext_de_tipo("application/x-desconocido"), "lo desconocido, sin extensión", "");
	mira(dsc_es_url("https://a.es/x") && dsc_es_url("  HTTP://a") && !dsc_es_url("file:///C:/x") && !dsc_es_url("C:\\x") && !dsc_es_url("ftp://x"),
	     "dsc_es_url: solo http:// y https://", "");
	/* foto (2).jpg */
	snprintf(r, sizeof r, "%s/foto.jpg", raiz); f = fopen(r, "w"); fclose(f);
	snprintf(r, sizeof r, "%s/foto (2).jpg", raiz); f = fopen(r, "w"); fclose(f);
	strcpy(d, "C:\\foto.jpg");
	mira(!dsc_unico(d, sizeof d) && !strcmp(d, "C:\\foto (3).jpg"), "con foto.jpg y foto (2).jpg, el siguiente es foto (3).jpg", d);
	strcpy(d, "C:\\nueva.png");
	mira(!dsc_unico(d, sizeof d) && !strcmp(d, "C:\\nueva.png"), "si no está, el mismo nombre", d);
	/* un trabajo: su .TRA */
	n = dsc_nueva("https://ejemplo.es/a b/ñ.png?x=1", "C:\\DESCARGA\\ñ.png", 1000, "sesion=abc\r\nX-Malo: 1", DSC_ESCUDO);
	mira(n >= 0, "dsc_nueva da un trabajo", dsc_ultimo_error());
	{
		char nombre_tra[600] = "";
		FILE *l;
		snprintf(r, sizeof r, "ls %s/DESCARGA/TRABAJOS/*.TRA 2>/dev/null", raiz);
		l = popen(r, "r");
		if (l && fgets(nombre_tra, sizeof nombre_tra, l)) nombre_tra[strcspn(nombre_tra, "\n")] = 0;
		if (l) pclose(l);
		f = fopen(nombre_tra, "rb");
		k = f ? (int)fread(t, 1, sizeof t - 1, f) : 0;
		t[k > 0 ? k : 0] = 0;
		if (f) fclose(f);
		mira(strstr(t, "url=https://ejemplo.es/a%20b/%C3%B1.png?x=1\r\n") != NULL, "el .TRA: la dirección, solo en ASCII (los espacios y la ñ, con %XX)", t);
		mira(strstr(t, "destino=C:\\DESCARGA\\\xa4.png\r\n") != NULL, "el .TRA: el destino, en la 437 (ñ es A4h)", t);
		mira(strstr(t, "max=1000\r\n") != NULL, "el .TRA: max=", t);
		mira(strstr(t, "escudo=1\r\n") != NULL, "el .TRA: escudo=1 (DSC_ESCUDO)", t);
		mira(strstr(t, "galleta=sesion=abcX-Malo: 1\r\n") != NULL && !strstr(t, "\r\nX-Malo"), "el .TRA: la galleta, sin saltos de línea (no cuela otra cabecera)", t);
	}
	mira(dsc_nueva("file:///C:/HISPA/NUCLEO.BIN", "C:\\x", 0, NULL, 0) < 0, "dsc_nueva no acepta file://", "");
	mira(dsc_nueva("ftp://x/y", "C:\\x", 0, NULL, 0) < 0, "dsc_nueva no acepta ftp://", "");
	printf("%s\n", malos ? "prueba_motor: hay fallos" : "prueba_motor: todo bien");
	return malos != 0;
}
