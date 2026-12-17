/* ext4prb.c - Hispa-64, h64-ext4 (docs/64/HISPA-64.md, sección 76): las
 * pruebas de los discos de Linux (ext2, ext3 y ext4, de solo leer) desde un
 * programa (ELF64 estático sin biblioteca, con las llamadas de Linux, que
 * corre igual en Linux). Sin argumentos lee lo que ha de hacer de
 * /EXT4PRB.ORD (una orden por línea), porque el núcleo lo arranca con
 * «programa=/EXT4PRB»:
 *
 *   auto          cada montaje ext (statfs: 0xEF53): qué es (ext2, 3 o 4:
 *                 f_spare[1]), si avisa de que no se cerró bien
 *                 (f_spare[0]), que es de solo leer, y que nada se escribe
 *                 en él: crear, abrir para escribir, cortar, borrar,
 *                 renombrar, carpetas y enlaces dan EROFS; y «hola.txt»
 *                 sigue diciendo lo mismo;
 *   arbol RUTA    el árbol entero como «E4MIRA imagen arbol» (las mismas
 *                 líneas, con los octetos de fuera de ASCII como \xHH):
 *                 C carpeta, A archivo con su tamaño y su CRC-32, E enlace
 *                 (lstat, readlink y a qué lleva) y O lo que no se lee;
 *                 getdents64 se pide de poco en poco (600 octetos) para
 *                 pasar muchas veces por la galleta.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sis.h"

enum { S_STAT = 4, S_LSTAT = 6, S_PREAD = 17, S_TRUNCATE = 76, S_RENAME = 82, S_MKDIR = 83, S_RMDIR = 84,
       S_LINK = 86, S_UNLINK = 87, S_SYMLINK = 88, S_READLINK = 89, S_STATFS = 137, S_GETDENTS64 = 217 };
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 0x40
#define O_TRUNC 0x200
#define O_DIRECTORY 0x10000
#define EXT_MAGIC 0xEF53
#define EACCES_ 13

struct estado { u64 dev, ino, nlink; unsigned modo, uid, gid, nada; u64 rdev; i64 tamaño, blksize, bloques;
		u64 atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns; i64 res[3]; };
struct estfs { i64 tipo, bsize, bloques, libres, disp, archivos, alibres, fsid, nlargo, frsize, marcas, spare[4]; };

static char buf[1 << 17];
static char ruta[4200], otra[4200], dice[1100];
static unsigned tabla[256];
#define mal fallos

static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int empieza(const char *a, const char *b) { while (*b && *a == *b) { a++; b++; } return *b == 0; }
static void junta(char *d, const char *a, const char *b)
{
	u64 i = 0, j = 0;
	while (a[i]) { d[i] = a[i]; i++; }
	if (i > 0 && d[i - 1] != '/') d[i++] = '/';
	while (b[j]) d[i++] = b[j++];
	d[i] = 0;
}
static void pon_esc(const char *t)
{
	char x[5];
	for (; *t; t++) {
		unsigned char c = (unsigned char)*t;
		if (c >= 0x20 && c < 0x7F && c != '\\') { x[0] = (char)c; x[1] = 0; }
		else { x[0] = '\\'; x[1] = 'x'; x[2] = "0123456789abcdef"[c >> 4]; x[3] = "0123456789abcdef"[c & 15]; x[4] = 0; }
		pon(x);
	}
}

/* el tamaño y el CRC-32 del archivo; 0 bien, -EACCES si no es de leer, otro
 * negativo si falla */
static i64 suma(const char *r, i64 *tam, unsigned *crc)
{
	i64 fd = sis(S_OPEN, r, O_RDONLY, 0), n, total = 0;
	unsigned c = 0xFFFFFFFF;
	if (fd < 0) return fd;
	for (;;) {
		n = sis(S_READ, fd, buf, sizeof buf);
		if (n < 0) { sis(S_CLOSE, fd, 0, 0); return n; }
		if (n == 0) break;
		for (i64 i = 0; i < n; i++) c = tabla[(c ^ (unsigned char)buf[i]) & 0xFF] ^ (c >> 8);
		total += n;
	}
	sis(S_CLOSE, fd, 0, 0);
	*tam = total;
	*crc = c ^ 0xFFFFFFFF;
	return 0;
}

static void pon_archivo(const char *r, const struct estado *e)
{
	i64 tam = 0;
	unsigned crc = 0;
	i64 x = suma(r, &tam, &crc);
	if (x) { pon("?"); pon_n(x); mal++; return; }
	if (tam != e->tamaño) { pon("MAL tamaño "); mal++; }
	pon_n(tam); pon("\t"); pon_n((i64)crc);
}

/* ¿es de los que no se leen (un tubo, un dispositivo)? */
static int no_se_lee(const char *r)
{
	i64 fd = sis(S_OPEN, r, O_RDONLY, 0), n;
	char c;
	if (fd == -EACCES_) return 1;
	if (fd < 0) return 0;
	n = sis(S_READ, fd, &c, 1);
	sis(S_CLOSE, fd, 0, 0);
	return n == -EACCES_;
}

static void anda(u64 largo_base, int hondo)
{
	static char d[40][600];
	u64 l = largo(ruta);
	i64 fd, n, pos;
	struct estado e, f;

	if (hondo >= 40) return;
	fd = sis(S_OPEN, ruta, O_RDONLY | O_DIRECTORY, 0);
	if (fd < 0) { pon("MAL: no se abre la carpeta "); pon_esc(ruta); pon("\n"); mal++; return; }
	while ((n = sis(S_GETDENTS64, fd, d[hondo], sizeof d[hondo])) > 0) {
		for (pos = 0; pos < n;) {
			char *p = d[hondo] + pos;
			unsigned short rec = *(unsigned short *)(p + 16);
			unsigned char clase = (unsigned char)p[18];
			char *nombre = p + 19;
			pos += rec;
			if (igual(nombre, ".") || igual(nombre, "..")) continue;
			ruta[l] = 0;
			junta(ruta, ruta, nombre);
			if (sis(S_LSTAT, ruta, &e, 0)) { pon("MAL: lstat de "); pon_esc(ruta); pon("\n"); mal++; continue; }
			if ((e.modo & 0xF000) == 0xA000) {
				i64 k = sis(S_READLINK, ruta, dice, sizeof dice - 1);
				if (clase != 10) { pon("MAL: un enlace sin DT_LNK: "); pon_esc(ruta); pon("\n"); mal++; }
				pon("E\t"); pon_esc(ruta + largo_base); pon("\t");
				if (sis(S_STAT, ruta, &f, 0)) pon("N");
				else if ((f.modo & 0xF000) == 0x4000) pon("C");
				else if (no_se_lee(ruta)) pon("O");
				else { pon("A\t"); pon_archivo(ruta, &f); }
				pon("\t-> ");
				if (k < 0) { pon("?"); mal++; } else { dice[k] = 0; pon_esc(dice); }
				pon("\n");
			} else if ((e.modo & 0xF000) == 0x4000) {
				if (clase != 4) { pon("MAL: una carpeta sin DT_DIR: "); pon_esc(ruta); pon("\n"); mal++; }
				pon("C\t"); pon_esc(ruta + largo_base); pon("\n");
				anda(largo_base, hondo + 1);
			} else if (no_se_lee(ruta)) {
				pon("O\t"); pon_esc(ruta + largo_base); pon("\n");
			} else {
				pon("A\t"); pon_esc(ruta + largo_base); pon("\t"); pon_archivo(ruta, &e); pon("\n");
			}
		}
	}
	if (n < 0) { pon("MAL: getdents64 en "); pon_esc(ruta); pon("\n"); mal++; }
	sis(S_CLOSE, fd, 0, 0);
	ruta[l] = 0;
}

static void arbol(const char *r)
{
	u64 i = 0;
	while (r[i]) { ruta[i] = r[i]; i++; }
	ruta[i] = 0;
	pon("EXT4PRB: arbol "); pon(r); pon(" empieza\n");
	anda(i, 0);
	pon("EXT4PRB: arbol "); pon(r); pon(" acaba\n");
}

static void solo_leer(const char *r)
{
	static const char hola[] = "Hola desde Linux\n";
	i64 fd, n;
	int antes = mal;

	junta(ruta, r, "nueva carpeta");
	mira(sis(S_MKDIR, ruta, 0755, 0) == -EROFS, "mkdir no da EROFS");
	junta(ruta, r, "nuevo.txt");
	mira(sis(S_OPEN, ruta, O_CREAT | O_WRONLY, 0644) == -EROFS, "crear un archivo no da EROFS");
	junta(ruta, r, "hola.txt");
	mira(sis(S_OPEN, ruta, O_WRONLY, 0) == -EROFS, "abrir para escribir no da EROFS");
	mira(sis(S_OPEN, ruta, O_RDWR, 0) == -EROFS, "abrir para leer y escribir no da EROFS");
	mira(sis(S_OPEN, ruta, O_RDONLY | O_TRUNC, 0) == -EROFS, "abrir cortando no da EROFS");
	mira(sis(S_TRUNCATE, ruta, 0, 0) == -EROFS, "truncate no da EROFS");
	mira(sis(S_UNLINK, ruta, 0, 0) == -EROFS, "borrar un archivo no da EROFS");
	junta(otra, r, "adios.txt");
	mira(sis(S_RENAME, ruta, otra, 0) == -EROFS, "renombrar no da EROFS");
	n = sis(S_LINK, ruta, otra, 0);
	mira(n == -EROFS || n == -EPERM || n == -ENOSYS, "un enlace duro nuevo no falla como debe");
	n = sis(S_SYMLINK, "hola.txt", otra, 0);
	mira(n == -EROFS || n == -EPERM, "un enlace simbólico nuevo no falla como debe");
	junta(otra, r, "carpeta vac\xc3\xad" "a");
	mira(sis(S_RMDIR, otra, 0, 0) == -EROFS, "borrar una carpeta no da EROFS");
	/* y sigue ahí, igual */
	fd = sis(S_OPEN, ruta, O_RDONLY, 0);
	n = fd < 0 ? fd : sis(S_READ, fd, buf, 100);
	if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	buf[n > 0 ? n : 0] = 0;
	mira(n == (i64)sizeof hola - 1 && igual(buf, hola), "hola.txt ya no dice lo mismo");
	/* leer a trozos sueltos (pread) de uno con huecos: el final */
	junta(ruta, r, "disperso.bin");
	fd = sis(S_OPEN, ruta, O_RDONLY, 0);
	n = fd < 0 ? fd : sis6(S_PREAD, fd, (i64)buf, 100, 66 * 1024 * 1024 + 5, 0, 0);
	if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	buf[n > 0 ? n : 0] = 0;
	mira(n == 8 && igual(buf, "el final"), "pread al final de disperso.bin");
	pon("EXT4PRB: "); pon(r);
	pon(mal == antes ? ": nada se escribe (EROFS) y se lee bien\n" : ": MAL\n");
}

static void automático(void)
{
	static char d[4096];
	struct estfs s;
	i64 fd = sis(S_OPEN, "/", O_RDONLY | O_DIRECTORY, 0), n, pos;
	int cuántos = 0;
	char r[300];

	while (fd >= 0 && (n = sis(S_GETDENTS64, fd, d, sizeof d)) > 0)
		for (pos = 0; pos < n;) {
			char *p = d + pos;
			pos += *(unsigned short *)(p + 16);
			if (p[19] == '.' || largo(p + 19) > 200) continue;
			junta(r, "/", p + 19);
			if (sis(S_STATFS, r, &s, 0) || (unsigned)s.tipo != EXT_MAGIC) continue;
			cuántos++;
			pon("EXT4PRB: "); pon(r); pon(": ext"); pon_n(s.spare[1]); pon(", aviso "); pon_n(s.spare[0]);
			pon((s.marcas & 1) ? ", de solo leer, " : ", ¡DE ESCRIBIR!, "); pon_n(s.bloques); pon(" bloques de "); pon_n(s.bsize); pon("\n");
			mira((s.marcas & 1) != 0, "un disco de Linux que no es de solo leer");
			solo_leer(r);
		}
	if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	pon("EXT4PRB: "); pon_n(cuántos); pon(" discos de Linux\n");
}

int principal(i64 *sp)
{
	static char ord[4096];
	i64 fd, n;
	char *p, *q;
	(void)sp;
	for (unsigned i = 0; i < 256; i++) {
		unsigned c = i;
		for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320 : c >> 1;
		tabla[i] = c;
	}
	fd = sis(S_OPEN, "/EXT4PRB.ORD", O_RDONLY, 0);
	n = fd < 0 ? 0 : sis(S_READ, fd, ord, sizeof ord - 1);
	if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	if (n <= 0) { pon("EXT4PRB: no hay /EXT4PRB.ORD\n"); return 2; }
	ord[n] = 0;
	for (p = ord; *p; p = q) {
		for (q = p; *q && *q != '\n'; q++) ;
		if (*q) *q++ = 0;
		if (igual(p, "auto")) automático();
		else if (empieza(p, "arbol ")) arbol(p + 6);
	}
	if (mal) { pon("EXT4PRB: "); pon_n(mal); pon(" MAL\n"); return 1; }
	pon("EXT4PRB: todo bien ("); pon_n(pruebas); pon(" pruebas)\n");
	return 0;
}
