/* ntfsprb.c - Hispa-64, h64-discos (docs/64/HISPA-64.md, sección 49): las
 * pruebas de NTFS desde un programa (ELF64 estático sin biblioteca, con las
 * llamadas de Linux, que corre igual en Linux). Sin argumentos lee lo que ha
 * de hacer de /NTFSPRB.ORD (una orden por línea), porque el núcleo lo
 * arranca con «programa=/NTFSPRB»:
 *
 *   auto          cada montaje NTFS (statfs: NTFS_SB_MAGIC) con su motivo de
 *                 solo leer (f_spare[0]); en los de solo leer, que nada se
 *                 escribe (EROFS); en los de prueba (HISPA64.PRB) en los que
 *                 se puede escribir, la prueba entera en «Prueba NTFS»: 300
 *                 nombres largos con ñ y acentos (y la mitad, borrados),
 *                 crear, añadir, cortar, alargar con hueco (disperso), uno de
 *                 6 GB (posiciones de más de 4 GB), escribir más allá de 4 GB
 *                 en enorme.bin, carpetas, renombrar (también solo las
 *                 mayúsculas), borrar uno abierto, los errores;
 *   arbol RUTA    «A \ruta|tamaño|CRC» de cada archivo (como ntfsmira.py
 *                 --arbol; los de más de 256 MB, sin CRC: «-»);
 *   ordenes RUTA ARCHIVO  las órdenes de azarntfs.py (pon, añade, corta,
 *                 hueco, borra, ren, md, rd; las fuentes, de «/»);
 *   copia RUTA N [medias K | entre K]  N archivos de 64 KB en RUTA/Copia
 *                 (cada uno cerrado dice «NTFSPRB: cerrado K»: las pruebas
 *                 del corte de luz). Con «medias K», al llegar al archivo K
 *                 escribe su primera mitad, dice «NTFSPRB: a medias K» y se
 *                 queda ahí parado, con el archivo abierto (el volumen ha
 *                 de estar sucio); con «entre K», tras cerrar el K dice
 *                 «NTFSPRB: parado tras K» y se queda parado (nada abierto:
 *                 el volumen ha de estar limpio y entero). Así el corte cae
 *                 en un punto que se sabe, no en uno al azar;
 *   ro RUTA       que nada se escribe en él (EROFS) y su motivo.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sis.h"

enum { S_STAT = 4, S_FSTAT = 5, S_PREAD = 17, S_PWRITE = 18, S_FSYNC = 74, S_TRUNCATE = 76,
       S_FTRUNCATE = 77, S_RENAME = 82, S_MKDIR = 83, S_RMDIR = 84, S_UNLINK = 87, S_STATFS = 137,
       S_SYNC = 162, S_GETDENTS64 = 217 };
enum { EEXIST_ = 17, ENOTDIR_ = 20, EISDIR_ = 21, ENOTEMPTY_ = 39, ENAMETOOLONG_ = 36, EACCES_ = 13 };
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 0x40
#define O_EXCL 0x80
#define O_TRUNC 0x200
#define O_APPEND 0x400
#define O_DIRECTORY 0x10000
#define NTFS_MAGIC 0x5346544E
#define GB (1024LL * 1024 * 1024)

struct estado { u64 dev, ino, nlink; unsigned modo, uid, gid, nada; u64 rdev; i64 tamaño, blksize, bloques;
		u64 atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns; i64 res[3]; };
struct estfs { i64 tipo, bsize, bloques, libres, disp, archivos, alibres, fsid, nlargo, frsize, marcas, spare[4]; };

static char buf[1 << 17], buf2[1 << 16];
static int memcmp_(const void *a, const void *b, u64 n);
static char ruta[1024], r2[1024], base[512];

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
static unsigned char patrón(u64 i) { return (unsigned char)(i * 131 + (i >> 8)); }
static unsigned char patrón2(u64 i, u64 k) { return (unsigned char)(i * 7 + k * 13 + (i >> 9)); }
static i64 abre(const char *r, i64 m) { return sis(S_OPEN, r, m, 0644); }
static i64 pwrite(i64 fd, const void *p, i64 n, i64 pos) { return sis6(S_PWRITE, fd, (i64)p, n, pos, 0, 0); }
static i64 pread(i64 fd, void *p, i64 n, i64 pos) { return sis6(S_PREAD, fd, (i64)p, n, pos, 0, 0); }
static i64 tamaño_de(const char *r)
{
	struct estado e;
	if (sis(S_STAT, r, &e, 0) != 0) return -1;
	return e.tamaño;
}
static int pon_archivo(const char *r, const char *t, u64 n)
{
	i64 fd = abre(r, O_CREAT | O_WRONLY | O_TRUNC);
	if (fd < 0) return (int)fd;
	if (sis(S_WRITE, fd, t, n) != (i64)n) { sis(S_CLOSE, fd, 0, 0); return -5; }
	return (int)sis(S_CLOSE, fd, 0, 0);
}
static int dice(const char *r, const char *t)
{
	i64 fd = abre(r, O_RDONLY), n;
	if (fd < 0) return 0;
	n = sis(S_READ, fd, buf2, sizeof buf2);
	sis(S_CLOSE, fd, 0, 0);
	return n == (i64)largo(t) && memcmp_(buf2, t, (u64)n) == 0;
}
static int memcmp_(const void *a, const void *b, u64 n)
{
	const unsigned char *p = a, *q = b;
	while (n--) { if (*p != *q) return *p - *q; p++; q++; }
	return 0;
}
static int todo_cero(const char *p, u64 n) { while (n--) if (*p++) return 0; return 1; }

/* ---- el CRC32 (el de zlib) ---- */
static unsigned crc_t[256];
static unsigned crc32(unsigned c, const unsigned char *p, u64 n)
{
	unsigned k, j;
	if (!crc_t[1]) for (k = 0; k < 256; k++) { unsigned x = k; for (j = 0; j < 8; j++) x = x & 1 ? 0xEDB88320 ^ (x >> 1) : x >> 1; crc_t[k] = x; }
	c = ~c;
	while (n--) c = crc_t[(c ^ *p++) & 255] ^ (c >> 8);
	return ~c;
}
static void pon_hex8(unsigned v)
{
	char t[9]; int i;
	t[8] = 0;
	for (i = 0; i < 8; i++) t[7 - i] = "0123456789ABCDEF"[(v >> (4 * i)) & 15];
	pon(t);
}

/* ---- las entradas de una carpeta ---- */
static int cuenta(const char *r, const char *nombre, int *está)
{
	i64 fd = sis(S_OPEN, r, O_RDONLY | O_DIRECTORY, 0), n, k;
	int c = 0, puntos = 0;
	if (está) *está = 0;
	if (fd < 0) return (int)fd;
	while ((n = sis(S_GETDENTS64, fd, buf2, 4096)) > 0) {
		for (k = 0; k < n; ) {
			unsigned short rec = *(unsigned short *)(buf2 + k + 16);
			char *nom = buf2 + k + 19;
			if (igual(nom, ".") || igual(nom, "..")) puntos++;
			else { c++; if (está && nombre && igual(nom, nombre)) *está = 1; }
			k += rec;
		}
	}
	sis(S_CLOSE, fd, 0, 0);
	if (puntos != 2) return -1000;
	return c;
}

/* las rutas, con los octetos de fuera de ASCII como %XX (la consola los pasaría a la 437) */
static void pon_esc(const char *t)
{
	char x[4];
	for (; *t; t++) {
		unsigned char c = (unsigned char)*t;
		if (c < 0x80 && c != '%') { x[0] = (char)c; x[1] = 0; }
		else { x[0] = '%'; x[1] = "0123456789ABCDEF"[c >> 4]; x[2] = "0123456789ABCDEF"[c & 15]; x[3] = 0; }
		pon(x);
	}
}

/* ---- arbol: «A \ruta|tamaño|CRC» (la ruta, con %XX) ---- */
static char dbuf[8][4096];
static void árbol(const char *r, const char *rel, int hondo)
{
	i64 fd = sis(S_OPEN, r, O_RDONLY | O_DIRECTORY, 0), n, k;
	char sub[1024], srel[1024];
	if (fd < 0 || hondo > 7) { pon("ERROR no se abre "); pon(r); pon("\n"); return; }
	while ((n = sis(S_GETDENTS64, fd, dbuf[hondo], 4096)) > 0) {
		for (k = 0; k < n; k += *(unsigned short *)(dbuf[hondo] + k + 16)) {
			unsigned char tipo = (unsigned char)dbuf[hondo][k + 18];
			char *nom = dbuf[hondo] + k + 19;
			if (igual(nom, ".") || igual(nom, "..")) continue;
			junta(sub, r, nom);
			{ u64 i = 0, j = 0; while (rel[i]) { srel[i] = rel[i]; i++; } srel[i++] = '\\'; while (nom[j]) srel[i++] = nom[j++]; srel[i] = 0; }
			if (tipo == 4) { árbol(sub, srel, hondo + 1); continue; }
			{
				i64 f = abre(sub, O_RDONLY), t = 0, m;
				unsigned c = 0;
				i64 tam = tamaño_de(sub);
				pon("A "); pon_esc(srel); pon("|");
				if (f < 0) { pon("ERROR "); pon_n(-f); pon("\n"); continue; }
				if (tam > 256LL * 1024 * 1024) { pon_n(tam); pon("|-\n"); sis(S_CLOSE, f, 0, 0); continue; }
				while ((m = sis(S_READ, f, buf, sizeof buf)) > 0) { c = crc32(c, (unsigned char *)buf, (u64)m); t += m; }
				sis(S_CLOSE, f, 0, 0);
				if (m < 0) { pon("ERROR "); pon_n(-m); pon("\n"); continue; }
				pon_n(t); pon("|"); pon_hex8(c); pon("\n");
			}
		}
	}
	sis(S_CLOSE, fd, 0, 0);
}

/* ---- ro: nada se escribe ---- */
static void solo_leer(const char *m)
{
	i64 fd;
	junta(ruta, m, "escribir.prb");
	fd = abre(ruta, O_CREAT | O_WRONLY);
	mira(fd == -EROFS, "crear en uno de solo leer: EROFS");
	if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	mira(sis(S_MKDIR, ruta, 0755, 0) == -EROFS, "mkdir: EROFS");
	junta(ruta, m, "Año nuevo.txt");
	fd = abre(ruta, O_WRONLY);
	mira(fd == -EROFS, "abrir para escribir: EROFS");
	if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	mira(sis(S_UNLINK, ruta, 0, 0) == -EROFS, "unlink: EROFS");
	junta(r2, m, "otro nombre.txt");
	mira(sis(S_RENAME, ruta, r2, 0) == -EROFS, "rename: EROFS");
	mira(sis(S_TRUNCATE, ruta, 0, 0) == -EROFS, "truncate: EROFS");
	mira(dice(ruta, "Feliz a\xc3\xb1o, se\xc3\xb1ora\r\n"), "y se lee");
	pon("  de solo leer (EROFS): no se escribe; se lee\n");
}

/* ---- la prueba de escribir ---- */
static void nombre_largo(char *d, int i)
{
	/* «Nombre largo número 042 con eñe ñ y acentos áéíóú, para ver el índice.txt» */
	const char *a = "Nombre largo n\xc3\xbamero ", *b = " con e\xc3\xb1""e \xc3\xb1 y acentos \xc3\xa1\xc3\xa9\xc3\xad\xc3\xb3\xc3\xba, para ver el \xc3\xadndice.txt";
	u64 k = 0;
	while (*a) d[k++] = *a++;
	d[k++] = '0' + i / 100; d[k++] = '0' + i / 10 % 10; d[k++] = '0' + i % 10;
	while (*b) d[k++] = *b++;
	d[k] = 0;
}

static void prueba(const char *m)
{
	i64 fd, fd2, n, i;
	int bien, está;
	struct estado e;
	char nom[300], c[8];
	junta(base, m, "Prueba NTFS");
	mira(sis(S_MKDIR, base, 0755, 0) == 0, "mkdir Prueba NTFS");
	mira(sis(S_MKDIR, base, 0755, 0) == -EEXIST_, "mkdir otra vez: EEXIST");
	/* 1. 300 nombres largos con ñ y acentos; la mitad, fuera */
	junta(ruta, base, "Nombres");
	mira(sis(S_MKDIR, ruta, 0755, 0) == 0, "mkdir Nombres");
	bien = 1;
	for (i = 0; i < 300; i++) {
		nombre_largo(nom, (int)i);
		junta(r2, ruta, nom);
		c[0] = '0' + (char)(i / 100); c[1] = '0' + (char)(i / 10 % 10); c[2] = '0' + (char)(i % 10); c[3] = '\n';
		if (pon_archivo(r2, c, 4) != 0) bien = 0;
	}
	mira(bien, "300 archivos con nombre largo, e\xc3\xb1""e y acentos");
	mira(cuenta(ruta, 0, 0) == 300, "getdents64: los 300");
	bien = 1;
	for (i = 0; i < 300; i += 2) { nombre_largo(nom, (int)i); junta(r2, ruta, nom); if (sis(S_UNLINK, r2, 0, 0) != 0) bien = 0; }
	mira(bien, "150 borrados (el \xc3\xadndice se rehace)");
	nombre_largo(nom, 7); junta(r2, ruta, nom);
	mira(cuenta(ruta, nom, &está) == 150 && está, "quedan 150 (y el 007)");
	mira(dice(r2, "007\n"), "el 007 dice lo suyo");
	/* en mayúsculas (sin mirar mayúsculas, con $UpCase: Ñ, Á...) */
	junta(r2, ruta, "NOMBRE LARGO N\xc3\x9aMERO 009 CON E\xc3\x91""E \xc3\x91 Y ACENTOS \xc3\x81\xc3\x89\xc3\x8d\xc3\x93\xc3\x9a, PARA VER EL \xc3\x8dNDICE.TXT");
	mira(dice(r2, "009\n"), "el 009, en may\xc3\xbasculas");
	/* 2. crear, añadir, cortar, alargar con hueco */
	junta(ruta, base, "datos.bin");
	fd = abre(ruta, O_CREAT | O_RDWR | O_EXCL);
	mira(fd >= 0, "crear datos.bin");
	for (i = 0; i < 100000; i++) buf[i] = (char)patrón((u64)i);
	mira(sis(S_WRITE, fd, buf, 100000) == 100000, "escribir 100000");
	sis(S_CLOSE, fd, 0, 0);
	fd = abre(ruta, O_WRONLY | O_APPEND);
	for (i = 0; i < 50000; i++) buf[i] = (char)patrón((u64)(100000 + i));
	mira(sis(S_WRITE, fd, buf, 50000) == 50000, "a\xc3\xb1""adir 50000 (O_APPEND)");
	sis(S_CLOSE, fd, 0, 0);
	mira(tamaño_de(ruta) == 150000, "mide 150000");
	mira(sis(S_TRUNCATE, ruta, 70000, 0) == 0 && tamaño_de(ruta) == 70000, "cortar a 70000");
	fd = abre(ruta, O_RDWR);
	mira(pwrite(fd, "X", 1, 3000000) == 1, "pwrite en 3000000 (un hueco de casi 3 MB: disperso)");
	bien = pread(fd, buf, 70000, 0) == 70000;
	for (i = 0; i < 70000; i++) if ((unsigned char)buf[i] != patrón((u64)i)) bien = 0;
	mira(bien, "lo de antes del hueco, igual");
	bien = 1;
	for (i = 70000; i < 3000000; i += 65536) {
		n = 3000000 - i; if (n > 65536) n = 65536;
		if (pread(fd, buf, n, i) != n || !todo_cero(buf, (u64)n)) bien = 0;
	}
	mira(bien, "el hueco se lee a cero");
	mira(pread(fd, buf, 10, 3000000) == 1 && buf[0] == 'X', "y lo de despu\xc3\xa9s del hueco");
	mira(sis(S_FSTAT, fd, &e, 0) == 0 && e.tamaño == 3000001, "fstat: 3000001");
	sis(S_CLOSE, fd, 0, 0);
	/* 3. uno de 6 GB (nuevo: los huecos, dispersos) */
	junta(ruta, base, "grande de 6 GB.bin");
	fd = abre(ruta, O_CREAT | O_RDWR);
	for (i = 0; i < 65536; i++) buf[i] = (char)patrón2((u64)i, 1);
	mira(pwrite(fd, buf, 65536, 4 * GB - 32768) == 65536, "pwrite de 64 KB que cruza los 4 GB");
	mira(pwrite(fd, "FIN", 3, 6 * GB - 3) == 3, "pwrite al final de 6 GB");
	mira(sis(S_FSTAT, fd, &e, 0) == 0 && e.tamaño == 6 * GB, "fstat: 6 GB");
	bien = pread(fd, buf2, 65536, 4 * GB - 32768) == 65536;
	for (i = 0; i < 65536; i++) if ((unsigned char)buf2[i] != patrón2((u64)i, 1)) bien = 0;
	mira(bien, "se lee lo que cruza los 4 GB");
	mira(pread(fd, buf2, 4096, 5 * GB) == 4096 && todo_cero(buf2, 4096), "en 5 GB, ceros");
	mira(pread(fd, buf2, 100, 6 * GB - 3) == 3 && memcmp_(buf2, "FIN", 3) == 0, "y al final, FIN");
	mira(sis(S_FTRUNCATE, fd, 5 * GB + 12345, 0) == 0 && sis(S_FSTAT, fd, &e, 0) == 0 && e.tamaño == 5 * GB + 12345, "ftruncate a 5 GB + 12345");
	mira(sis(S_FTRUNCATE, fd, 7 * GB, 0) == 0 && sis(S_FSTAT, fd, &e, 0) == 0 && e.tamaño == 7 * GB, "ftruncate a 7 GB (alargar)");
	mira(pread(fd, buf2, 4096, 6 * GB - 3) == 4096 && todo_cero(buf2, 4096), "lo alargado, a cero (el FIN cortado no vuelve)");
	mira(pwrite(fd, "MAS ALLA DE 6 GB", 16, 6 * GB + 100) == 16, "pwrite en 6 GB + 100");
	sis(S_CLOSE, fd, 0, 0);
	mira(tamaño_de(ruta) == 7 * GB, "stat: 7 GB");
	/* enorme.bin (de 5 GB, disperso, lo hizo el anfitrión): escribir más allá de 4 GB */
	junta(ruta, m, "enorme.bin");
	if (tamaño_de(ruta) == 5 * GB) {
		fd = abre(ruta, O_RDWR);
		mira(pread(fd, buf2, 32, 0xFFFFFFE0LL) == 32 && memcmp_(buf2, "CERCA DE 4 GB!!!MAS ALLA DE 4 GB", 32) == 0, "enorme.bin: lo de los 4 GB, del anfitri\xc3\xb3n");
		mira(pwrite(fd, "HISPA-64 ESCRIBE AQUI", 21, 4 * GB + GB / 2) == 21, "enorme.bin: pwrite en 4,5 GB");
		mira(pwrite(fd, "CAMBIADO", 8, 0xFFFFFFE0LL + 16) == 8, "enorme.bin: pwrite en 4 GB - 16");
		mira(pread(fd, buf2, 32, 0xFFFFFFE0LL) == 32 && memcmp_(buf2, "CERCA DE 4 GB!!!CAMBIADO DE 4 GB", 32) == 0, "enorme.bin: se lee lo cambiado");
		sis(S_CLOSE, fd, 0, 0);
		fd = abre(ruta, O_WRONLY | O_APPEND);
		mira(sis(S_WRITE, fd, "+COLA", 5) == 5, "enorme.bin: a\xc3\xb1""adir al final");
		sis(S_CLOSE, fd, 0, 0);
		mira(tamaño_de(ruta) == 5 * GB + 5, "enorme.bin: 5 GB + 5");
		pon("  enorme.bin: escrito m\xc3\xa1s all\xc3\xa1 de 4 GB\n");
	}
	/* 4. carpetas, renombrar */
	junta(ruta, base, "Carpeta \xc3\xb1");
	mira(sis(S_MKDIR, ruta, 0755, 0) == 0, "mkdir Carpeta \xc3\xb1");
	junta(r2, ruta, "Sub");
	mira(sis(S_MKDIR, r2, 0755, 0) == 0, "mkdir Sub");
	junta(ruta, base, "datos.bin");
	junta(r2, base, "Carpeta \xc3\xb1/Sub/movido.bin");
	mira(sis(S_RENAME, ruta, r2, 0) == 0 && tamaño_de(r2) == 3000001 && tamaño_de(ruta) == -1, "rename a otra carpeta");
	junta(ruta, base, "Carpeta \xc3\xb1");
	mira(sis(S_RMDIR, ruta, 0, 0) == -ENOTEMPTY_, "rmdir de una que no est\xc3\xa1 vac\xc3\xad""a: ENOTEMPTY");
	junta(r2, base, "Carpeta renombrada \xc3\xa1\xc3\xa9");
	mira(sis(S_RENAME, ruta, r2, 0) == 0, "rename de una carpeta");
	junta(ruta, base, "Carpeta renombrada \xc3\xa1\xc3\xa9/Sub/movido.bin");
	junta(r2, base, "Carpeta renombrada \xc3\xa1\xc3\xa9/Sub/MOVIDO.BIN");
	mira(sis(S_RENAME, ruta, r2, 0) == 0, "rename que solo cambia las may\xc3\xbasculas");
	junta(ruta, base, "Carpeta renombrada \xc3\xa1\xc3\xa9/Sub");
	mira(cuenta(ruta, "MOVIDO.BIN", &está) == 1 && está, "y se ve as\xc3\xad, MOVIDO.BIN");
	junta(ruta, base, "Carpeta renombrada \xc3\xa1\xc3\xa9/Sub/MOVIDO.BIN");
	fd = abre(ruta, O_RDONLY);
	mira(pread(fd, buf, 10, 3000000) == 1 && buf[0] == 'X', "se lee igual");
	sis(S_CLOSE, fd, 0, 0);
	junta(ruta, base, "Carpeta renombrada \xc3\xa1\xc3\xa9");
	junta(r2, base, "Carpeta renombrada \xc3\xa1\xc3\xa9/Sub/Dentro");
	mira(sis(S_RENAME, ruta, r2, 0) == -22, "una carpeta dentro de s\xc3\xad misma: EINVAL");
	/* 5. borrar uno abierto: se sigue leyendo; su registro, al cerrarlo */
	junta(ruta, base, "abierto.txt");
	mira(pon_archivo(ruta, "sigo aqu\xc3\xad", 10) == 0, "crear abierto.txt");
	fd = abre(ruta, O_RDONLY);
	mira(sis(S_UNLINK, ruta, 0, 0) == 0 && tamaño_de(ruta) == -1, "unlink de uno abierto");
	mira(sis(S_READ, fd, buf, 100) == 10 && memcmp_(buf, "sigo aqu\xc3\xad", 10) == 0, "se sigue leyendo");
	sis(S_CLOSE, fd, 0, 0);
	/* 6. los errores */
	junta(ruta, base, "mal:nombre.txt");
	mira(abre(ruta, O_CREAT | O_WRONLY) == -22, "un nombre con \xc2\xab:\xc2\xbb: EINVAL");
	junta(ruta, base, "acaba en punto.");
	mira(abre(ruta, O_CREAT | O_WRONLY) == -22, "acabado en punto: EINVAL (como Windows)");
	junta(ruta, base, "CON");
	mira(abre(ruta, O_CREAT | O_WRONLY) == -22, "CON: EINVAL");
	for (i = 0; i < 256; i++) nom[i] = 'a';
	nom[256] = 0;
	junta(ruta, base, nom);
	mira(abre(ruta, O_CREAT | O_WRONLY) == -ENAMETOOLONG_, "256 letras: ENAMETOOLONG");
	nom[255] = 0;
	junta(ruta, base, nom);
	fd = abre(ruta, O_CREAT | O_WRONLY);
	mira(fd >= 0, "255 letras: bien");
	sis(S_CLOSE, fd, 0, 0);
	mira(sis(S_UNLINK, ruta, 0, 0) == 0, "y fuera");
	junta(ruta, m, "$MFT");
	mira(sis(S_UNLINK, ruta, 0, 0) == -EPERM, "unlink de $MFT: EPERM");
	junta(ruta, m, "secreto cifrado.txt");
	if (tamaño_de(ruta) >= 0) {
		fd = abre(ruta, O_RDONLY);
		mira(fd < 0 || sis(S_READ, fd, buf, 10) == -EACCES_, "el cifrado no se lee (EACCES)");
		if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
		mira(abre(ruta, O_WRONLY) == -EACCES_ || pwrite(abre(ruta, O_WRONLY), "x", 1, 0) == -EACCES_, "ni se escribe");
	}
	junta(ruta, m, "Comprimidos/texto.txt");
	if (tamaño_de(ruta) >= 0) {
		fd = abre(ruta, O_WRONLY);
		mira(fd >= 0 && pwrite(fd, "x", 1, 0) == -EPERM, "un comprimido no se cambia (EPERM)");
		if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	}
	/* un ULTIMO, escrito sin cerrar: el sync de apagar lo pone al día */
	sis(S_SYNC, 0, 0, 0);
	pon("  la prueba en "); pon(base); pon(": 300 nombres largos (150 borrados), crear, a\xc3\xb1""adir, cortar, un hueco disperso, 6 GB, enorme.bin, carpetas, rename (tambi\xc3\xa9n las may\xc3\xbasculas), unlink abierto, los errores\n");
}

/* ---- ordenes de azarntfs.py ---- */
static void ruta_de(char *d, const char *m, const char *p)
{
	u64 i = 0, j = 0;
	while (m[i]) { d[i] = m[i]; i++; }
	while (p[j]) { d[i++] = p[j] == '\\' ? '/' : p[j]; j++; }
	d[i] = 0;
}
static int copia_de(const char *src, const char *dst, int añade)
{
	i64 f = abre(src, O_RDONLY), g, n = 0;
	/* (az0.bin, vacío, no llega a la unidad en memoria: un módulo vacío no se carga) */
	if (f == -ENOENT && igual(src, "/az0.bin")) {
		g = abre(dst, O_CREAT | O_WRONLY | (añade ? O_APPEND : O_TRUNC));
		if (g < 0) return (int)g;
		sis(S_CLOSE, g, 0, 0);
		return 0;
	}
	if (f < 0) return (int)f;
	g = abre(dst, O_CREAT | O_WRONLY | (añade ? O_APPEND : O_TRUNC));
	if (g < 0) { sis(S_CLOSE, f, 0, 0); return (int)g; }
	while ((n = sis(S_READ, f, buf, sizeof buf)) > 0) if (sis(S_WRITE, g, buf, n) != n) { n = -5; break; }
	sis(S_CLOSE, f, 0, 0);
	sis(S_CLOSE, g, 0, 0);
	return n < 0 ? (int)n : 0;
}
static i64 num(const char *t) { i64 v = 0; while (*t >= '0' && *t <= '9') v = v * 10 + (*t++ - '0'); return v; }
static char ord[1 << 16];
static void órdenes(const char *m, const char *archivo)
{
	i64 fd = abre(archivo, O_RDONLY), n, k = 0, hechas = 0, mal_ = 0;
	if (fd < 0) { pon("NTFSPRB: no est\xc3\xa1 "); pon(archivo); pon("\n"); fallos++; return; }
	n = sis(S_READ, fd, ord, sizeof ord - 1);
	sis(S_CLOSE, fd, 0, 0);
	if (n < 0) n = 0;
	ord[n] = 0;
	while (k < n) {
		char *l = ord + k, *eq, *dp;
		i64 r = 0, f;
		while (k < n && ord[k] != '\n') k++;
		ord[k++] = 0;
		dp = l; while (*dp && *dp != ':') dp++;
		if (!*dp) continue;
		*dp++ = 0;
		eq = dp; while (*eq && *eq != '=') eq++;
		if (*eq) *eq++ = 0;
		ruta_de(ruta, m, dp);
		if (igual(l, "pon") || igual(l, "a\xc3\xb1""ade")) { junta(r2, "/", eq); r = copia_de(r2, ruta, igual(l, "a\xc3\xb1""ade")); }
		else if (igual(l, "corta")) r = sis(S_TRUNCATE, ruta, num(eq), 0);
		else if (igual(l, "hueco")) { f = abre(ruta, O_WRONLY); r = f < 0 ? f : (pwrite(f, "X", 1, num(eq)) == 1 ? 0 : -5); if (f >= 0) sis(S_CLOSE, f, 0, 0); }
		else if (igual(l, "borra")) r = sis(S_UNLINK, ruta, 0, 0);
		else if (igual(l, "ren")) { ruta_de(r2, m, eq); r = sis(S_RENAME, ruta, r2, 0); }
		else if (igual(l, "md")) r = sis(S_MKDIR, ruta, 0755, 0);
		else if (igual(l, "rd")) r = sis(S_RMDIR, ruta, 0, 0);
		hechas++;
		if (r != 0) { mal_++; pon("  MAL: "); pon(l); pon(":"); pon(dp); pon(" -> "); pon_n(r); pon("\n"); }
	}
	sis(S_SYNC, 0, 0, 0);
	pon("NTFSPRB: "); pon_n(hechas); pon(" \xc3\xb3rdenes, "); pon_n(mal_); pon(" mal\n");
	fallos += (int)mal_;
}

/* ---- copia: N archivos de 64 KB (el corte de luz) ---- */
static void parado(void)
{
	i64 t[2] = { 3600, 0 };
	for (;;) sis(35 /* nanosleep */, t, 0, 0);
}
static void copia(const char *m, i64 total, int modo, i64 para)
{
	i64 k, i, fd;
	junta(base, m, "Copia");
	sis(S_MKDIR, base, 0755, 0);
	for (k = 0; k < total; k++) {
		char nom[32] = "archivo 0000.bin";
		nom[8] = '0' + (char)(k / 1000 % 10); nom[9] = '0' + (char)(k / 100 % 10); nom[10] = '0' + (char)(k / 10 % 10); nom[11] = '0' + (char)(k % 10);
		junta(ruta, base, nom);
		fd = abre(ruta, O_CREAT | O_WRONLY | O_TRUNC);
		if (fd < 0) { pon("NTFSPRB: no se crea "); pon(nom); pon("\n"); fallos++; return; }
		for (i = 0; i < 65536; i++) buf[i] = (char)patrón2((u64)i, (u64)k);
		for (i = 0; i < 4; i++) {
			if (modo == 1 && k == para && i == 2) { pon("NTFSPRB: a medias "); pon_n(k); pon("\n"); parado(); }
			sis(S_WRITE, fd, buf + i * 16384, 16384);
		}
		sis(S_CLOSE, fd, 0, 0);
		pon("NTFSPRB: cerrado "); pon_n(k); pon("\n");
		if (modo == 2 && k == para) { pon("NTFSPRB: parado tras "); pon_n(k); pon("\n"); parado(); }
	}
}

/* ---- auto ---- */
static void automático(void)
{
	i64 fd, n, k;
	static char montajes[24][64];
	int nm = 0, i, ntfs = 0;
	struct estfs s;
	fd = sis(S_OPEN, "/", O_RDONLY | O_DIRECTORY, 0);
	while (fd >= 0 && (n = sis(S_GETDENTS64, fd, buf2, 4096)) > 0)
		for (k = 0; k < n; k += *(unsigned short *)(buf2 + k + 16))
			if (buf2[k + 18] == 4 && !igual(buf2 + k + 19, ".") && !igual(buf2 + k + 19, "..") && nm < 24)
				junta(montajes[nm++], "/", buf2 + k + 19);
	sis(S_CLOSE, fd, 0, 0);
	for (i = 0; i < nm; i++) {
		if (sis(S_STATFS, montajes[i], &s, 0) != 0 || s.tipo != NTFS_MAGIC) continue;
		ntfs++;
		pon("NTFSPRB: "); pon(montajes[i]); pon(": NTFS, motivo "); pon_n(s.spare[0]);
		pon(s.marcas & 1 ? " (de solo leer)" : " (de leer y escribir)"); pon(", "); pon_n(s.libres); pon(" clusters libres de "); pon_n(s.bloques); pon("\n");
		junta(ruta, montajes[i], "HISPA64.PRB");
		if (tamaño_de(ruta) < 0) continue;
		if (s.marcas & 1) solo_leer(montajes[i]);
		else prueba(montajes[i]);
	}
	pon("NTFSPRB: "); pon_n(ntfs); pon(" vol\xc3\xbamenes NTFS\n");
}

static void haz(int argc, char **argv)
{
	if (argc >= 2 && igual(argv[1], "auto")) automático();
	else if (argc >= 3 && igual(argv[1], "arbol")) { pon("ARBOL "); pon(argv[2]); pon("\n"); árbol(argv[2], "", 0); pon("FIN ARBOL\n"); }
	else if (argc >= 4 && igual(argv[1], "ordenes")) órdenes(argv[2], argv[3]);
	else if (argc >= 6 && igual(argv[1], "copia")) copia(argv[2], num(argv[3]), igual(argv[4], "medias") ? 1 : igual(argv[4], "entre") ? 2 : 0, num(argv[5]));
	else if (argc >= 4 && igual(argv[1], "copia")) copia(argv[2], num(argv[3]), 0, 0);
	else if (argc >= 3 && igual(argv[1], "ro")) { struct estfs s; if (sis(S_STATFS, argv[2], &s, 0) == 0) { pon("NTFSPRB: "); pon(argv[2]); pon(": motivo "); pon_n(s.spare[0]); pon("\n"); } solo_leer(argv[2]); }
	else { pon("NTFSPRB: no s\xc3\xa9 qu\xc3\xa9 es «"); pon(argc >= 2 ? argv[1] : ""); pon("»\n"); fallos++; }
}

int principal(i64 *sp)
{
	i64 argc = sp[0], fd, n, k;
	char **argv = (char **)(sp + 1);
	static char lin[4096];
	if (argc >= 2) haz((int)argc, argv);
	else {
		/* las órdenes, de /NTFSPRB.ORD (una por línea; las palabras, por espacios: «\ » es un espacio) */
		fd = abre("/NTFSPRB.ORD", O_RDONLY);
		n = fd >= 0 ? sis(S_READ, fd, lin, sizeof lin - 1) : 0;
		if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
		if (n < 0) n = 0;
		lin[n] = 0;
		k = 0;
		while (k < n) {
			char *a[8], *l = lin + k, *w;
			int na = 1;
			a[0] = "NTFSPRB";
			while (k < n && lin[k] != '\n') k++;
			lin[k++] = 0;
			w = l;
			while (*w && na < 8) {
				char *d;
				while (*w == ' ') w++;
				if (!*w) break;
				a[na++] = w; d = w;
				while (*w && *w != ' ') { if (*w == '\\' && w[1] == ' ') w++; *d++ = *w++; }
				if (*w) w++;
				*d = 0;
			}
			if (na > 1) haz(na, a);
		}
	}
	if (fallos == 0) { pon("NTFSPRB: todo bien ("); pon_n(pruebas); pon(" pruebas)\n"); }
	else { pon("NTFSPRB: "); pon_n(fallos); pon(" MAL de "); pon_n(pruebas); pon("\n"); }
	return fallos;
}
