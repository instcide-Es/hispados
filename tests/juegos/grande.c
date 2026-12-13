/* GRANDE.EXE - (0.8.29, ARCHIVOS GRANDES) los archivos de más de 2 GB desde
 * un programa de Windows: lo que hace la unarc.dll de FreeArc con el .arc de
 * 2,6 GB de un «repack» (el Half-Life de Carlos, 13/12/2026: «Unable to read
 * data!» y luego 0xc0000005 en UNARC.DLL, porque _filelengthi64 decía que
 * medía -1.488.802.914). Uso: GRANDE ARCHIVO TAMAÑO
 *
 * El archivo (lo hace castel/pruebas_grandes.sh, a trozos sueltos: el resto
 * son ceros) lleva marcas de 16 octetos, «HISPA@» y su propia posición en 10
 * cifras hexadecimales, en: 0, 0x7FFFFFF0 (la última antes de 2 GB),
 * 0x80000000, 0x80001000, 0xA0000000 si cabe y al final (TAMAÑO - 16). Se
 * llega a ellas por cada camino (KERNEL32: SetFilePointer con su parte alta y
 * sin ella, SetFilePointerEx, desde el principio, desde donde está y desde el
 * final, ReadFile con OVERLAPPED; MSVCRT: _lseeki64, _filelengthi64,
 * _telli64, _fseeki64, _ftelli64, fgetpos/fsetpos, _stati64, _fstati64,
 * _findfirsti64) y se mira que cada una dice lo que debe. Cada línea,
 * «grande: nombre bien|MAL (lo visto)»; al final «grande: N bien, M mal».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "j.h"
i64 _atoi64(const char *);
int _open(const char *, int, ...);
int _close(int);
int _read(int, void *, unsigned);
i64 _lseeki64(int, i64, int);
i32 _lseek(int, i32, int);
i64 _telli64(int);
i64 _filelengthi64(int);
i32 _filelength(int);
int _fseeki64(FILE *, i64, int);
i64 _ftelli64(FILE *);
int fgetpos(FILE *, i64 *);
int fsetpos(FILE *, const i64 *);
int *_errno(void);
struct stati64_ms { u32 dev; u16 ino, mode; short nlink, uid, gid; u32 rdev; i64 size __attribute__((aligned(8))); i32 atime, mtime, ctime; } __attribute__((aligned(8)));
int _stati64(const char *, struct stati64_ms *);
int _fstati64(int, struct stati64_ms *);
struct finddatai64_ms { u32 attrib; i32 c, a, e; i64 size __attribute__((aligned(8))); char name[260]; } __attribute__((aligned(8)));
i32 _findfirsti64(const char *, struct finddatai64_ms *);
int _findclose(i32);
u32 WINAPI SetFilePointer(HANDLE, i32, i32 *, u32);
BOOL WINAPI SetFilePointerEx(HANDLE, i64, i64 *, u32);
u32 WINAPI GetFileSize(HANDLE, u32 *);
BOOL WINAPI GetFileSizeEx(HANDLE, i64 *);
typedef struct { u32 atrib; u32 c[2], a[2], e[2]; u32 tam_hi, tam_lo, r0, r1; char nombre[260]; char alt[14]; } FINDA;
HANDLE WINAPI FindFirstFileA(const char *, FINDA *);
BOOL WINAPI FindClose(HANDLE);
void WINAPI SetLastError(u32);

static int bien, mal;
static void mira(const char *n, int ok, const char *visto)
{
	printf("grande: %s %s (%s)\n", n, ok ? "bien" : "MAL", visto);
	fflush(stdout);
	if (ok)
		bien++;
	else
		mal++;
}
static void marca(char *b, u64 pos)
{
	sprintf(b, "HISPA@%010I64x", pos);
}
/* ¿lo de b (16 octetos) es la marca de pos? */
static int es_marca(const char *b, u64 pos)
{
	char m[24];
	marca(m, pos);
	return !memcmp(b, m, 16);
}
static void texto16(char *d, const char *b)
{
	int k;
	for (k = 0; k < 16; k++)
		d[k] = b[k] >= 32 && b[k] < 127 ? b[k] : '.';
	d[16] = 0;
}

int main(int argc, char **argv)
{
	const char *ruta;
	u64 tam, pos;
	HANDLE h;
	char b[64], v[160], t[20];
	static char gordo[1 << 20];
	u32 lo, hi, r, e;
	i32 alto;
	i64 x, y;
	int fd, k;
	FILE *f;
	struct stati64_ms st;
	struct finddatai64_ms fdd;
	FINDA fa;
	u64 marcas[6];
	int nm = 0;
	if (argc < 3) {
		printf("uso: GRANDE ARCHIVO TAMAÑO\n");
		return 1;
	}
	ruta = argv[1];
	tam = (u64)_atoi64(argv[2]);
	marcas[nm++] = 0;
	marcas[nm++] = 0x7FFFFFF0ull;
	marcas[nm++] = 0x80000000ull;
	marcas[nm++] = 0x80001000ull;
	if (tam >= 0xA0000010ull)
		marcas[nm++] = 0xA0000000ull;
	marcas[nm++] = tam - 16;

	h = CreateFileA(ruta, 0x80000000, 1, 0, 3, 0x80, 0);
	if (h == (HANDLE)-1) {
		printf("grande: no se abre %s (%u)\n", ruta, GetLastError());
		return 1;
	}
	/* ---- el tamaño ---- */
	SetLastError(1234);
	lo = GetFileSize(h, &hi);
	e = GetLastError();
	sprintf(v, "%08x:%08x, error %u", hi, lo, e);
	mira("GetFileSize", (((u64)hi << 32) | lo) == tam && e == 0, v);
	x = 0;
	k = GetFileSizeEx(h, &x);
	sprintf(v, "%d %I64u", k, x);
	mira("GetFileSizeEx", k && (u64)x == tam, v);
	/* ---- SetFilePointer con su parte alta, desde el principio, a cada marca ---- */
	for (k = 0; k < nm; k++) {
		u32 n = 0;
		pos = marcas[k];
		alto = (i32)(pos >> 32);
		r = SetFilePointer(h, (i32)(u32)pos, &alto, 0);
		ReadFile(h, b, 16, &n, 0);
		texto16(t, b);
		sprintf(v, "%08x %08x -> %08x:%08x, %u octetos: %s", (u32)(pos >> 32), (u32)pos, (u32)alto, r, n, t);
		mira("SetFilePointer(alto)+ReadFile", r == (u32)pos && (u32)alto == (u32)(pos >> 32) && n == 16 && es_marca(b, pos), v);
	}
	/* sin la parte alta, desde el principio: 0x80000000 son -2 GB (antes del principio) */
	SetLastError(0);
	r = SetFilePointer(h, (i32)0x80000000u, 0, 0);
	e = GetLastError();
	sprintf(v, "%08x, error %u", r, e);
	mira("SetFilePointer(-2 GB desde el principio, sin alto) falla", r == 0xFFFFFFFF && e == 131, v);
	/* desde el final, -16, sin la parte alta (el resultado cabe en 32 bits sin signo) */
	if (tam < 0x100000000ull) {
		u32 n = 0;
		SetLastError(1234);
		r = SetFilePointer(h, -16, 0, 2);
		e = GetLastError();
		ReadFile(h, b, 16, &n, 0);
		texto16(t, b);
		sprintf(v, "%08x, error %u: %s", r, e, t);
		mira("SetFilePointer(-16 desde el final, sin alto)", r == (u32)(tam - 16) && e == 0 && n == 16 && es_marca(b, tam - 16), v);
	}
	/* desde el final con alto = -1 (64 bits negativo) */
	{
		u32 n = 0;
		alto = -1;
		r = SetFilePointer(h, -16, &alto, 2);
		ReadFile(h, b, 16, &n, 0);
		texto16(t, b);
		sprintf(v, "%08x:%08x: %s", (u32)alto, r, t);
		mira("SetFilePointer(-16 con alto -1, desde el final)", (((u64)(u32)alto << 32) | r) == tam - 16 && es_marca(b, tam - 16), v);
	}
	/* desde donde está, cruzando los 2 GB: de 0x7FFFFFF0 + 16 a 0x80000000 + 16 */
	{
		u32 n = 0;
		x = -1;
		SetFilePointerEx(h, 0x7FFFFFF0ll, &x, 0);
		ReadFile(h, b, 16, &n, 0);
		y = -1;
		k = SetFilePointerEx(h, 0x80000000ll - 0x7FFFFFF0ll - 16, &y, 1);
		ReadFile(h, b + 16, 16, &n, 0);
		texto16(t, b + 16);
		sprintf(v, "%I64x, %I64x: %s", x, y, t);
		mira("SetFilePointerEx desde el principio y desde donde está", k && x == 0x7FFFFFF0ll && y == 0x80000000ll && es_marca(b, 0x7FFFFFF0ull) && es_marca(b + 16, 0x80000000ull), v);
	}
	/* un ReadFile de 1 MB que cruza los 2 GB */
	{
		u32 n = 0;
		alto = 0;
		SetFilePointer(h, 0x7FFF8000, &alto, 0);
		k = ReadFile(h, gordo, sizeof gordo, &n, 0);
		texto16(t, gordo + 0x7FF0);
		sprintf(v, "%d, %u octetos: %s", k, n, t);
		mira("ReadFile de 1 MB que cruza los 2 GB", k && n == sizeof gordo && es_marca(gordo + 0x7FF0, 0x7FFFFFF0ull) && es_marca(gordo + 0x8000, 0x80000000ull) && es_marca(gordo + 0x9000, 0x80001000ull), v);
	}
	/* ReadFile con OVERLAPPED (Offset, OffsetHigh) más allá de 2 GB */
	{
		u32 ov[5] = { 0, 0, 0x80001000u, 0, 0 }, n = 0;
		k = ReadFile(h, b, 16, &n, ov);
		texto16(t, b);
		sprintf(v, "%d, %u octetos: %s", k, n, t);
		mira("ReadFile con OVERLAPPED en 0x80001000", k && n == 16 && es_marca(b, 0x80001000ull), v);
	}
	/* más allá de lo que lleva el núcleo (4 GB): falla con ERROR_INVALID_PARAMETER, sin mover */
	{
		alto = 1;
		SetLastError(0);
		r = SetFilePointer(h, 0x100, &alto, 0);
		e = GetLastError();
		sprintf(v, "%08x, error %u", r, e);
		mira("SetFilePointer a más de 4 GB: INVALID_SET_FILE_POINTER", r == 0xFFFFFFFF && e == 87, v);
	}
	CloseHandle(h);

	/* ---- MSVCRT ---- */
	fd = _open(ruta, 0x8000);   /* _O_RDONLY | _O_BINARY */
	x = _filelengthi64(fd);
	sprintf(v, "%I64d", x);
	mira("_filelengthi64", (u64)x == tam, v);
	{
		i32 l = _filelength(fd);
		sprintf(v, "%d", l);
		mira("_filelength (de 32 bits: -1 si no cabe)", tam > 0x7FFFFFFFull ? l == -1 : (u64)l == tam, v);
	}
	/* lo que hace unarc con el pie: ir al final menos 4 K y leer 4 K */
	x = _lseeki64(fd, (i64)tam - 4096, 0);
	k = _read(fd, gordo, 4096);
	texto16(t, gordo + 4080);
	sprintf(v, "%I64x, %d octetos: %s", x, k, t);
	mira("_lseeki64(final - 4 K) y _read de 4 K (el pie del .arc)", (u64)x == tam - 4096 && k == 4096 && es_marca(gordo + 4080, tam - 16), v);
	x = _lseeki64(fd, 0x80000000ll, 0);
	k = _read(fd, b, 16);
	y = _telli64(fd);
	sprintf(v, "%I64x, %d, %I64x", x, k, y);
	mira("_lseeki64(2 GB), _read y _telli64", x == 0x80000000ll && k == 16 && es_marca(b, 0x80000000ull) && y == 0x80000010ll, v);
	x = _lseeki64(fd, -16, 2);
	sprintf(v, "%I64x", x);
	mira("_lseeki64(-16 desde el final)", (u64)x == tam - 16, v);
	{
		i32 l = _lseek(fd, 0, 1);
		sprintf(v, "%d, errno %d", l, *_errno());
		mira("_lseek (de 32 bits) más allá de 2 GB: -1 y EINVAL", tam - 16 > 0x7FFFFFFFull ? l == -1 && *_errno() == 22 : (u64)l == tam - 16, v);
	}
	k = _fstati64(fd, &st);
	sprintf(v, "%d %I64d", k, st.size);
	mira("_fstati64", k == 0 && (u64)st.size == tam, v);
	_close(fd);
	k = _stati64(ruta, &st);
	sprintf(v, "%d %I64d", k, st.size);
	mira("_stati64", k == 0 && (u64)st.size == tam, v);
	{
		i32 fh = _findfirsti64(ruta, &fdd);
		sprintf(v, "%d %I64d", fh != -1, fdd.size);
		mira("_findfirsti64", fh != -1 && (u64)fdd.size == tam, v);
		if (fh != -1)
			_findclose(fh);
	}
	h = FindFirstFileA(ruta, &fa);
	sprintf(v, "%08x:%08x", fa.tam_hi, fa.tam_lo);
	mira("FindFirstFileA", h != (HANDLE)-1 && (((u64)fa.tam_hi << 32) | fa.tam_lo) == tam, v);
	if (h != (HANDLE)-1)
		FindClose(h);
	f = fopen(ruta, "rb");
	k = _fseeki64(f, 0xA0000000ll <= (i64)tam - 16 ? 0xA0000000ll : 0x80001000ll, 0);
	pos = 0xA0000000ull <= tam - 16 ? 0xA0000000ull : 0x80001000ull;
	fread(b, 1, 16, f);
	x = _ftelli64(f);
	sprintf(v, "%d, %I64x", k, x);
	mira("_fseeki64, fread y _ftelli64", k == 0 && es_marca(b, pos) && (u64)x == pos + 16, v);
	{
		i64 p = 0;
		fgetpos(f, &p);
		_fseeki64(f, 0, 0);
		fread(b, 1, 16, f);
		k = fsetpos(f, &p);
		fread(b + 16, 1, 16, f);
		x = _ftelli64(f);
		sprintf(v, "%I64x, %d, %I64x", p, k, x);
		mira("fgetpos y fsetpos (64 bits)", (u64)p == pos + 16 && k == 0 && es_marca(b, 0) && (u64)x == pos + 32, v);
	}
	{
		i32 l = ftell(f);
		mira("ftell (de 32 bits) más allá de 2 GB: -1", l == -1, "");
	}
	fclose(f);
	printf("grande: %d bien, %d mal\n", bien, mal);
	fflush(stdout);
	return mal ? 2 : 0;
}
