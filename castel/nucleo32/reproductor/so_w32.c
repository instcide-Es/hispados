/* so_w32.c - el Reproductor como programa de Win32 (Hispa-486, y un Windows
 * de verdad, del 95 en adelante): lo de so.h con el API de Win32 (KERNEL32,
 * USER32, GDI32, WINMM, SHELL32) y lo de la biblioteca de C que no está en
 * MSVCRT.DLL (o que tiene que ser igual que en Hispa-Pentium: los textos con
 * formato, el azar). Todo lo demás del Reproductor (motor, decodificadores,
 * lista, ecualizador, vista) es el mismo código de castel/nucleo32/reproductor,
 * sin cambiar nada: los mismos archivos (REPRODUC.INI, ECUALIZA.TXT,
 * LISTA.M3U), las mismas teclas y la misma pantalla.
 *
 *  - La ventana: un lienzo de 32 bits que se lleva a la ventana con
 *    SetDIBitsToDevice (Hispa Ventanas lo pasa a sus 256 colores). Los
 *    sucesos salen de los mensajes (teclas, ratón, rueda, tamaño, lo soltado
 *    con WM_DROPFILES, los menús con TrackPopupMenu).
 *  - El sonido: waveOut con 64 cabeceras de 1.024 tramas (1,5 s a 44,1 kHz),
 *    estéreo de 16 bits, a la frecuencia de la mezcla de WINMM.
 *  - El CD de música: como en Windows, CreateFileA("\\.\D:") y
 *    DeviceIoControl con IOCTL_CDROM_READ_TOC e IOCTL_CDROM_RAW_READ (en
 *    Hispa-486, KERNEL32 lo lleva a MSCDEX: HSPCD y las funciones de 2Fh 1510h).
 *  - Los nombres: en Hispa-486 en la página 437 (la de los discos de
 *    Hispa-DOS, la misma que en Hispa-Pentium); en un Windows, en la 1252.
 *  - Lo suyo, en X:\HISPADOS\REPRODUC\ (o al lado del programa, REPRODUC\).
 * Sala limpia: hecho a partir de la documentación pública del API Win32.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <sys/stat.h>
#include "so.h"
#include "util.h"

/* ======================================================= lo justo de Win32 */
#define WINAPI __attribute__((stdcall))
typedef void *HANDLE;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { int x, y; } POINT;
typedef struct { HANDLE hwnd; u32 message, wParam, lParam, time; POINT pt; } MSG;
typedef int WINAPI (*WNDPROC)(HANDLE, u32, u32, u32);
typedef struct {
	u32 style; WNDPROC proc; int cls, wnd; HANDLE inst, icono, cursor, fondo;
	const char *menu, *clase;
} WNDCLASSA;
typedef struct { HANDLE hdc; int borrar; RECT r; int x1, x2; char res[32]; } PAINTSTRUCT;
typedef struct {
	u32 tam; int an, al; u16 planos, bits; u32 comp, tam_img; int xpm, ypm; u32 usados, importantes;
	u32 colores[3];
} BMI;
typedef struct {
	u32 atr, c[2], a[2], e[2], tam_alto, tam_bajo, r0, r1;
	char nombre[260];
	char corto[14];
} FINDDATA;
typedef struct { u16 fmt, canales; u32 hz, octetos_s; u16 bloque, bits, extra; } WAVEFMT;
typedef struct {
	char *datos; u32 largo, grabados, usuario, flags, vueltas;
	void *sig; u32 reservado;
} WAVEHDR;
typedef struct { u32 tipo; u32 u[2]; } MMTIME;
typedef struct { u32 size, mask, type, state, statemask; char *texto; u32 cch; int img; u32 param; } MENUITEM;

HANDLE WINAPI GetModuleHandleA(const char *);
void *WINAPI GetProcAddress(HANDLE, const char *);
u32 WINAPI GetModuleFileNameA(HANDLE, char *, u32);
char *WINAPI GetCommandLineA(void);
void WINAPI ExitProcess(u32);
HANDLE WINAPI GetProcessHeap(void);
void *WINAPI HeapAlloc(HANDLE, u32, u32);
void *WINAPI HeapReAlloc(HANDLE, u32, void *, u32);
int WINAPI HeapFree(HANDLE, u32, void *);
HANDLE WINAPI CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
int WINAPI ReadFile(HANDLE, void *, u32, u32 *, void *);
int WINAPI WriteFile(HANDLE, const void *, u32, u32 *, void *);
u32 WINAPI SetFilePointer(HANDLE, int, int *, u32);
u32 WINAPI GetFileSize(HANDLE, u32 *);
int WINAPI CloseHandle(HANDLE);
int WINAPI DeleteFileA(const char *);
int WINAPI CreateDirectoryA(const char *, void *);
u32 WINAPI GetFileAttributesA(const char *);
HANDLE WINAPI FindFirstFileA(const char *, FINDDATA *);
int WINAPI FindNextFileA(HANDLE, FINDDATA *);
int WINAPI FindClose(HANDLE);
u32 WINAPI GetLogicalDrives(void);
u32 WINAPI GetDriveTypeA(const char *);
u32 WINAPI GetTickCount(void);
void WINAPI Sleep(u32);
int WINAPI QueryPerformanceCounter(u64 *);
int WINAPI QueryPerformanceFrequency(u64 *);
int WINAPI DeviceIoControl(HANDLE, u32, void *, u32, void *, u32, u32 *, void *);
u32 WINAPI GetLastError(void);
void WINAPI OutputDebugStringA(const char *);
u32 WINAPI SetErrorMode(u32);

int WINAPI RegisterClassA(const WNDCLASSA *);
HANDLE WINAPI CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
int WINAPI DefWindowProcA(HANDLE, u32, u32, u32);
int WINAPI PeekMessageA(MSG *, HANDLE, u32, u32, u32);
int WINAPI TranslateMessage(const MSG *);
int WINAPI DispatchMessageA(const MSG *);
int WINAPI ShowWindow(HANDLE, int);
int WINAPI SetForegroundWindow(HANDLE);
int WINAPI SetWindowTextA(HANDLE, const char *);
int WINAPI SetWindowPos(HANDLE, HANDLE, int, int, int, int, u32);
int WINAPI GetWindowRect(HANDLE, RECT *);
int WINAPI AdjustWindowRect(RECT *, u32, int);
int WINAPI GetSystemMetrics(int);
int WINAPI SystemParametersInfoA(u32, u32, void *, u32);
HANDLE WINAPI GetDC(HANDLE);
int WINAPI ReleaseDC(HANDLE, HANDLE);
HANDLE WINAPI BeginPaint(HANDLE, PAINTSTRUCT *);
int WINAPI EndPaint(HANDLE, const PAINTSTRUCT *);
int WINAPI SetDIBitsToDevice(HANDLE, int, int, u32, u32, int, int, u32, u32, const void *, const BMI *, u32);
short WINAPI GetKeyState(int);
HANDLE WINAPI SetCapture(HANDLE);
int WINAPI ReleaseCapture(void);
int WINAPI ScreenToClient(HANDLE, POINT *);
HANDLE WINAPI CreatePopupMenu(void);
int WINAPI AppendMenuA(HANDLE, u32, u32, const char *);
int WINAPI TrackPopupMenu(HANDLE, u32, int, int, int, HANDLE, const RECT *);
int WINAPI DestroyMenu(HANDLE);
int WINAPI ClientToScreen(HANDLE, POINT *);
HANDLE WINAPI LoadCursorA(HANDLE, const char *);
int WINAPI IsIconic(HANDLE);
int WINAPI OpenClipboard(HANDLE);
int WINAPI EmptyClipboard(void);
HANDLE WINAPI SetClipboardData(u32, HANDLE);
int WINAPI CloseClipboard(void);
HANDLE WINAPI GlobalAlloc(u32, u32);
void *WINAPI GlobalLock(HANDLE);
int WINAPI GlobalUnlock(HANDLE);
void WINAPI DragAcceptFiles(HANDLE, int);
u32 WINAPI DragQueryFileA(HANDLE, u32, char *, u32);
void WINAPI DragFinish(HANDLE);
HANDLE WINAPI ShellExecuteA(HANDLE, const char *, const char *, const char *, const char *, int);

u32 WINAPI waveOutOpen(HANDLE *, u32, const WAVEFMT *, u32, u32, u32);
u32 WINAPI waveOutPrepareHeader(HANDLE, WAVEHDR *, u32);
u32 WINAPI waveOutUnprepareHeader(HANDLE, WAVEHDR *, u32);
u32 WINAPI waveOutWrite(HANDLE, WAVEHDR *, u32);
u32 WINAPI waveOutReset(HANDLE);
u32 WINAPI waveOutPause(HANDLE);
u32 WINAPI waveOutRestart(HANDLE);
u32 WINAPI waveOutClose(HANDLE);
u32 WINAPI waveOutSetVolume(HANDLE, u32);
u32 WINAPI timeGetTime(void);
u32 WINAPI timeBeginPeriod(u32);

#define MALO ((HANDLE)-1)
#define WM_SIZE 0x0005
#define WM_PAINT 0x000F
#define WM_CLOSE 0x0010
#define WM_ERASEBKGND 0x0014
#define WM_KEYDOWN 0x0100
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_COMMAND 0x0111
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_LBUTTONDBLCLK 0x0203
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define WM_RBUTTONDBLCLK 0x0206
#define WM_MOUSEWHEEL 0x020A
#define WM_DEVICECHANGE 0x0219
#define WM_DROPFILES 0x0233
#define WS_VENTANA 0x00CF0000		/* WS_OVERLAPPEDWINDOW */
#define WS_VISIBLE 0x10000000
#define MENU_PRIMERO 1000

/* ======================================================= la biblioteca de C */
/* (lo que no trae MSVCRT.DLL de Windows, o lo que tiene que dar lo mismo que
 * en Hispa-Pentium) */
static int caja(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int strcasecmp(const char *a, const char *b)
{
	while (*a && caja((u8)*a) == caja((u8)*b))
		a++, b++;
	return caja((u8)*a) - caja((u8)*b);
}
int strncasecmp(const char *a, const char *b, size_t n)
{
	for (; n; n--, a++, b++) {
		int d = caja((u8)*a) - caja((u8)*b);

		if (d || !*a)
			return d;
	}
	return 0;
}
char *strdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = malloc(n);

	if (d)
		memcpy(d, s, n);
	return d;
}
int rand(void) { return (int)(azar() & 0x7FFFFFFF); }
void srand(unsigned s) { siembra(s); }
float sqrtf(float x) { return (float)sqrt(x); }
float floorf(float x) { return (float)floor(x); }
float ceilf(float x) { return (float)ceil(x); }
float fabsf(float x) { return x < 0 ? -x : x; }
long lrintf(float x)
{
	long r;

	__asm__("fistpl %0" : "=m"(r) : "t"(x) : "st");
	return r;
}
double round(double x) { return x < 0 ? -floor(-x + 0.5) : floor(x + 0.5); }
float logf(float x) { return (float)log(x); }
float expf(float x) { return (float)exp(x); }
float powf(float x, float y) { return (float)pow(x, y); }
float cosf(float x) { return (float)cos(x); }
float sinf(float x) { return (float)sin(x); }
float ldexpf(float x, int e) { return (float)ldexp(x, e); }

/* (libxmp y stb_image llevan lo de cargar de un archivo: aquí nunca se usa,
 * como en Hispa-Pentium) */
FILE *fopen(const char *n, const char *m) { (void)n; (void)m; return NULL; }
int fclose(FILE *f) { (void)f; return 0; }
size_t fread(void *p, size_t a, size_t b, FILE *f) { (void)p; (void)a; (void)b; (void)f; return 0; }
size_t fwrite(const void *p, size_t a, size_t b, FILE *f) { (void)p; (void)a; (void)b; (void)f; return 0; }
int fseek(FILE *f, long o, int w) { (void)f; (void)o; (void)w; return -1; }
long ftell(FILE *f) { (void)f; return -1; }
int fgetc(FILE *f) { (void)f; return -1; }
int fputc(int c, FILE *f) { (void)c; (void)f; return -1; }
int ferror(FILE *f) { (void)f; return 1; }
int feof(FILE *f) { (void)f; return 1; }
int fflush(FILE *f) { (void)f; return 0; }
int fprintf(FILE *f, const char *x, ...) { (void)f; (void)x; return 0; }
int fputs(const char *s, FILE *f) { (void)s; (void)f; return 0; }
FILE *stderr, *stdout;
int errno;
int vsnprintf(char *d, size_t n, const char *f, va_list va) { return vfmt(d, (int)n, f, va); }
int snprintf(char *d, size_t n, const char *f, ...)
{
	va_list va;
	int k;

	va_start(va, f);
	k = vfmt(d, (int)n, f, va);
	va_end(va);
	return k;
}
int sprintf(char *d, const char *f, ...)
{
	va_list va;
	int k;

	va_start(va, f);
	k = vfmt(d, 4096, f, va);
	va_end(va);
	return k;
}
int printf(const char *f, ...) { (void)f; return 0; }
int remove(const char *r) { return DeleteFileA(r) ? 0 : -1; }
int fileno(FILE *f) { (void)f; return -1; }
void abort(void) { ExitProcess(255); for (;;) ; }
void exit(int c) { ExitProcess((u32)c); for (;;) ; }
long time(long *t) { if (t) *t = 0; return 0; }
int stat(const char *r, struct stat *e) { (void)r; (void)e; return -1; }
int fstat(int f, struct stat *e) { (void)f; (void)e; return -1; }

/* ---- las cuentas de 64 bits (las de libgcc: no se enlaza con ella) ---- */
u64 __udivmoddi4(u64 n, u64 d, u64 *r)
{
	u64 q = 0;
	int k;

	if (!d)
		return 0;
	if (!(d >> 32) && !(n >> 32)) {
		if (r)
			*r = (u32)n % (u32)d;
		return (u32)n / (u32)d;
	}
	for (k = 63; k >= 0; k--)
		if ((n >> k) >= d) {
			n -= d << k;
			q |= 1ull << k;
		}
	if (r)
		*r = n;
	return q;
}
u64 __udivdi3(u64 n, u64 d) { return __udivmoddi4(n, d, 0); }
u64 __umoddi3(u64 n, u64 d) { u64 r; __udivmoddi4(n, d, &r); return r; }
i64 __divdi3(i64 n, i64 d)
{
	int neg = (n < 0) ^ (d < 0);
	u64 q = __udivmoddi4(n < 0 ? -(u64)n : (u64)n, d < 0 ? -(u64)d : (u64)d, 0);

	return neg ? -(i64)q : (i64)q;
}
i64 __moddi3(i64 n, i64 d)
{
	u64 r;

	__udivmoddi4(n < 0 ? -(u64)n : (u64)n, d < 0 ? -(u64)d : (u64)d, &r);
	return n < 0 ? -(i64)r : (i64)r;
}
i64 __divmoddi4(i64 n, i64 d, i64 *r)
{
	i64 q = __divdi3(n, d);

	if (r)
		*r = n - q * d;
	return q;
}
u64 __fixunsdfdi(double x)
{
	if (x <= 0)
		return 0;
	if (x >= 9223372036854775808.0)
		return (u64)(i64)(x - 9223372036854775808.0) + 0x8000000000000000ull;
	return (u64)(i64)x;
}
u64 __fixunssfdi(float x) { return __fixunsdfdi(x); }
double __floatundidf(u64 x) { return (double)(u32)(x >> 32) * 4294967296.0 + (double)(u32)x; }
float __floatundisf(u64 x) { return (float)__floatundidf(x); }
int __popcountsi2(u32 x) { int n = 0; while (x) { n += x & 1; x >>= 1; } return n; }
int __clzsi2(u32 x) { int n = 0; if (!x) return 32; while (!(x & 0x80000000u)) { x <<= 1; n++; } return n; }
int __ctzsi2(u32 x) { int n = 0; if (!x) return 32; while (!(x & 1)) { x >>= 1; n++; } return n; }
int __clzdi2(u64 x) { return (x >> 32) ? __clzsi2((u32)(x >> 32)) : 32 + __clzsi2((u32)x); }
int __ctzdi2(u64 x) { return (u32)x ? __ctzsi2((u32)x) : 32 + __ctzsi2((u32)(x >> 32)); }

/* ======================================================= la memoria */
/* (del montón del proceso, con 16 octetos delante: lo que mide) */
static HANDLE monton;
static u32 pedido;

void *so_pide(size_t n)
{
	u32 *p;

	if (n > 0x30000000u)
		return NULL;
	if (!monton)
		monton = GetProcessHeap();
	p = HeapAlloc(monton, 0, (u32)n + 16);
	if (!p)
		return NULL;
	p[0] = (u32)n;
	pedido += (u32)n;
	return p + 4;
}
void so_suelta(void *q)
{
	u32 *p = q;

	if (!p)
		return;
	p -= 4;
	pedido -= p[0];
	HeapFree(monton, 0, p);
}
void *so_repide(void *q, size_t n)
{
	u32 *p = q, antes;

	if (!p)
		return so_pide(n);
	if (n > 0x30000000u)
		return NULL;
	p -= 4;
	antes = p[0];
	p = HeapReAlloc(monton, 0, p, (u32)n + 16);
	if (!p)
		return NULL;
	p[0] = (u32)n;
	pedido += (u32)n - antes;
	return p + 4;
}
u32 so_memoria_usada(void) { return pedido; }
void *malloc(size_t n) { return so_pide(n); }
void free(void *p) { so_suelta(p); }
void *realloc(void *p, size_t n) { return so_repide(p, n); }
void *calloc(size_t a, size_t b)
{
	void *p;

	if (b && a > 0x30000000u / b)
		return NULL;
	p = so_pide(a * b);
	if (p)
		memset(p, 0, a * b);
	return p;
}

/* ======================================================= los archivos */
struct so_archivo { HANDLE h; u64 pos, largo; };

static so_archivo *nuevo_archivo(HANDLE h, u64 largo)
{
	so_archivo *a = so_pide(sizeof *a);

	if (!a) {
		CloseHandle(h);
		return NULL;
	}
	a->h = h;
	a->pos = 0;
	a->largo = largo;
	return a;
}

so_archivo *so_abre(const char *ruta)
{
	HANDLE h = CreateFileA(ruta, 0x80000000u, 1, NULL, 3, 0x80, NULL);	/* GENERIC_READ, compartido, OPEN_EXISTING */
	u32 alto = 0, n;

	if (h == MALO)
		return NULL;
	n = GetFileSize(h, &alto);
	if (n == 0xFFFFFFFFu && GetLastError()) {
		CloseHandle(h);
		return NULL;
	}
	return nuevo_archivo(h, (u64)alto << 32 | n);
}

int so_lee(so_archivo *a, void *d, u32 n)
{
	u32 hecho = 0;

	while (hecho < n) {
		u32 k = 0, vez = n - hecho;

		if (vez > 0x10000)
			vez = 0x10000;
		if (!ReadFile(a->h, (u8 *)d + hecho, vez, &k, NULL))
			return hecho ? (int)hecho : -1;
		if (!k)
			break;
		hecho += k;
	}
	a->pos += hecho;
	return (int)hecho;
}

int so_salta_a(so_archivo *a, u64 pos)
{
	u32 r;

	if (pos > 0x7FFFFFFFu)
		return -1;
	if (pos == a->pos)
		return 0;
	r = SetFilePointer(a->h, (int)pos, NULL, 0);
	if (r == 0xFFFFFFFFu)
		return -1;
	a->pos = r;
	return r == pos ? 0 : -1;
}

u64 so_largo(so_archivo *a) { return a->largo; }
u64 so_donde(so_archivo *a) { return a->pos; }

void so_cierra(so_archivo *a)
{
	if (!a)
		return;
	CloseHandle(a->h);
	so_suelta(a);
}

so_archivo *so_crea(const char *ruta)
{
	HANDLE h = CreateFileA(ruta, 0x40000000u, 0, NULL, 2, 0x80, NULL);	/* GENERIC_WRITE, CREATE_ALWAYS */

	if (h == MALO)
		return NULL;
	return nuevo_archivo(h, 0);
}

int so_escribe(so_archivo *a, const void *d, u32 n)
{
	u32 k = 0;

	if (!WriteFile(a->h, d, n, &k, NULL) || k != n)
		return -1;
	a->pos += n;
	return 0;
}

int so_borra(const char *ruta) { return DeleteFileA(ruta) ? 0 : -1; }

int so_haz_carpeta(const char *ruta)
{
	char r[MAX_RUTA];
	int n;

	/* (sin la barra del final, que DOS no quiere) */
	copia(r, sizeof r, ruta);
	n = (int)strlen(r);
	if (n > 3 && r[n - 1] == '\\')
		r[n - 1] = 0;
	return CreateDirectoryA(r, NULL) ? 0 : -1;
}

int so_existe(const char *ruta, int *c)
{
	char r[MAX_RUTA];
	u32 a;
	int n;

	copia(r, sizeof r, ruta);
	n = (int)strlen(r);
	if (n > 3 && r[n - 1] == '\\')
		r[n - 1] = 0;
	if (n == 2 && r[1] == ':')
		anade(r, sizeof r, "\\");
	if (strlen(r) == 3 && r[1] == ':') {
		/* (la raíz de una unidad: ¿hay disco?) */
		u32 t = GetDriveTypeA(r);

		if (c)
			*c = 1;
		return t >= 2;
	}
	a = GetFileAttributesA(r);
	if (a == 0xFFFFFFFFu)
		return 0;
	if (c)
		*c = (a & 0x10) != 0;
	return 1;
}

u8 *so_lee_todo(const char *ruta, u32 *largo, u32 max)
{
	so_archivo *a = so_abre(ruta);
	u8 *d;
	int k;

	if (!a)
		return NULL;
	if (a->largo > max) {
		so_cierra(a);
		return NULL;
	}
	d = so_pide((u32)a->largo + 1);
	if (!d) {
		so_cierra(a);
		return NULL;
	}
	k = so_lee(a, d, (u32)a->largo);
	so_cierra(a);
	if (k < 0) {
		so_suelta(d);
		return NULL;
	}
	*largo = (u32)k;
	d[k] = 0;
	return d;
}

/* ---- las carpetas ---- */
typedef struct { HANDLE h; int primera; FINDDATA f; } carpeta;

void *so_abre_carpeta(const char *ruta)
{
	char r[MAX_RUTA];
	carpeta *c;
	int n;

	copia(r, sizeof r, ruta);
	n = (int)strlen(r);
	if (n && r[n - 1] != '\\')
		anade(r, sizeof r, "\\");
	anade(r, sizeof r, "*.*");
	c = so_pide(sizeof *c);
	if (!c)
		return NULL;
	c->h = FindFirstFileA(r, &c->f);
	if (c->h == MALO) {
		/* (vacía, o no está: si la carpeta está, se abre vacía) */
		int es = 0;

		if (!so_existe(ruta, &es) || !es) {
			so_suelta(c);
			return NULL;
		}
	}
	c->primera = 1;
	return c;
}

int so_siguiente(void *cc, so_entrada *s)
{
	carpeta *c = cc;

	if (c->h == MALO)
		return 0;
	for (;;) {
		if (!c->primera && !FindNextFileA(c->h, &c->f))
			return 0;
		c->primera = 0;
		c->f.nombre[259] = 0;
		if (!c->f.nombre[0] || c->f.atr & 0x08)
			continue;	/* (el volumen) */
		if (c->f.nombre[0] == '.' && (!c->f.nombre[1] || (c->f.nombre[1] == '.' && !c->f.nombre[2])))
			continue;
		if (c->f.atr & 0x02)
			continue;	/* (las ocultas: la Papelera...) */
		memset(s, 0, sizeof *s);
		copia(s->nombre, sizeof s->nombre, c->f.nombre);
		so_a_utf8(c->f.nombre, s->visto, sizeof s->visto);
		s->carpeta = (c->f.atr & 0x10) != 0;
		s->tam = (u64)c->f.tam_alto << 32 | c->f.tam_bajo;
		return 1;
	}
}

void so_cierra_carpeta(void *cc)
{
	carpeta *c = cc;

	if (!c)
		return;
	if (c->h != MALO)
		FindClose(c->h);
	so_suelta(c);
}

/* las unidades: de la C: a la Z: (A: y B:, las disqueteras, no: mirarlas
 * hace girar el disquete) */
int so_unidades(char *letras, char *que, int cabe)
{
	u32 hay = GetLogicalDrives();
	int i, n = 0;

	for (i = 2; i < 26 && n < cabe; i++) {
		char r[4] = { (char)('A' + i), ':', '\\', 0 };
		u32 t;

		if (!(hay >> i & 1))
			continue;
		t = GetDriveTypeA(r);
		if (t < 2)
			continue;
		letras[n] = r[0];
		que[n] = t == 5 ? 'D' : t == 2 ? 'U' : t == 6 ? 'M' : 'C';
		n++;
	}
	return n;
}

char so_separador(void) { return '\\'; }

/* la carpeta del programa (con la barra detrás) */
static void carpeta_programa(char *d, int cabe)
{
	char r[MAX_RUTA];
	char *b;

	r[0] = 0;
	GetModuleFileNameA(NULL, r, sizeof r);
	r[sizeof r - 1] = 0;
	b = strrchr(r, '\\');
	if (b)
		b[1] = 0;
	else
		copia(r, sizeof r, "C:\\");
	copia(d, cabe, r);
}

/* la unidad de Hispa-DOS: la del programa si tiene \HISPADOS; si no, 0 */
static char letra_sistema(void)
{
	char r[MAX_RUTA], h[16];
	int c = 0;

	carpeta_programa(r, sizeof r);
	if (r[1] != ':')
		return 0;
	fmt(h, sizeof h, "%c:\\HISPADOS", r[0]);
	return so_existe(h, &c) && c ? r[0] : 0;
}

void so_carpeta_propia(char *d, int cabe)
{
	char l = letra_sistema();

	if (l)
		fmt(d, cabe, "%c:\\HISPADOS\\REPRODUC\\", l);
	else {
		carpeta_programa(d, cabe);
		anade(d, cabe, "REPRODUC\\");
	}
}

void so_carpeta_musica(char *d, int cabe)
{
	static const char *probar[] = { "MUSICA", "MÚSICA", "MUSIC", "DOCUMENT\\MUSICA", 0 };
	char r[MAX_RUTA], p[MAX_RUTA];
	int i, c = 0;
	char l = letra_sistema();

	if (!l) {
		carpeta_programa(p, sizeof p);
		l = p[1] == ':' ? p[0] : 'C';
	}
	for (i = 0; probar[i]; i++) {
		char s[48];

		so_de_utf8(probar[i], s, sizeof s);
		fmt(r, sizeof r, "%c:\\%s", l, s);
		if (so_existe(r, &c) && c) {
			copia(d, cabe, r);
			return;
		}
	}
	fmt(d, cabe, "%c:\\", l);
}

/* ---- los nombres: la página 437 (Hispa-486) o la 1252 (Windows) ---- */
static const u16 alto437[128] = { 0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC,
	0xC4, 0xC5, 0xC9, 0xE6, 0xC6, 0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x20A7, 0x192,
	0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xAA, 0xBA, 0xBF, 0x2310, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB, 0x2591, 0x2592,
	0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550,
	0x256C, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588,
	0x2584, 0x258C, 0x2590, 0x2580, 0x3B1, 0xDF, 0x393, 0x3C0, 0x3A3, 0x3C3, 0xB5, 0x3C4, 0x3A6, 0x398, 0x3A9, 0x3B4,
	0x221E, 0x3C6, 0x3B5, 0x2229, 0x2261, 0xB1, 0x2265, 0x2264, 0x2320, 0x2321, 0xF7, 0x2248, 0xB0, 0x2219, 0xB7,
	0x221A, 0x207F, 0xB2, 0x25A0, 0xA0 };
/* (de la 1252, lo de 80h a 9Fh: lo demás es Latin-1) */
static const u16 alto1252[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160,
	0x2039, 0x152, 0x8D, 0x17D, 0x8F, 0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122,
	0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
static int pagina;			/* 437 o 1252 */

/* ¿es Hispa-486? (su KERNEL32 tiene las llamadas de la red de Hispa32) */
static int es_hispa(void)
{
	static int r = -1;

	if (r < 0) {
		HANDLE k = GetModuleHandleA("KERNEL32.DLL");

		r = k && GetProcAddress(k, "HispaRedAbrir") ? 1 : 0;
	}
	return r;
}

static u32 de_pagina(u8 c)
{
	if (!pagina)
		pagina = es_hispa() ? 437 : 1252;
	if (c < 128)
		return c;
	if (pagina == 437)
		return alto437[c - 128];
	return c < 0xA0 ? alto1252[c - 128] : c;
}

void so_a_utf8(const char *s, char *d, int cabe)
{
	int k = 0;

	for (; *s && k + 4 < cabe; s++)
		k += utf8_pon(de_pagina((u8)*s), d + k);
	d[k] = 0;
}

static int a_pagina(u32 u)
{
	int i;

	if (u < 128)
		return (int)u;
	if (!pagina)
		de_pagina(0);
	for (i = 0; i < 128; i++)
		if (de_pagina((u8)(128 + i)) == u)
			return 128 + i;
	if (u == 0x2013 || u == 0x2014)
		return '-';
	if (u == 0x2018 || u == 0x2019)
		return '\'';
	if (u == 0x201C || u == 0x201D)
		return '"';
	if (u == 0x2026)
		return '.';
	u = llana(u);
	return u < 128 ? (int)u : '_';
}

/* los textos de las ventanas (el título, los menús, el portapapeles): en la
 * 1252 siempre, la de Windows (Hispa Ventanas los pasa él a su letra); los
 * nombres de los archivos, en la del sistema (so_de_utf8) */
static void a_ventana(const char *s, char *d, int cabe)
{
	int k = 0, i;

	while (*s && k < cabe - 1) {
		u32 u = utf8_sig(&s);
		int c = '_';

		if (u < 128 || (u >= 0xA0 && u < 0x100))
			c = (int)u;
		else {
			for (i = 0; i < 32; i++)
				if (alto1252[i] == u)
					c = 128 + i;
			if (c == '_') {
				u = llana(u);
				if (u < 128)
					c = (int)u;
			}
		}
		d[k++] = (char)c;
	}
	d[k] = 0;
}

void so_de_utf8(const char *s, char *d, int cabe)
{
	int k = 0;

	while (*s && k < cabe - 1)
		d[k++] = (char)a_pagina(utf8_sig(&s));
	d[k] = 0;
}

/* ======================================================= el tiempo */
u32 so_ms(void) { return timeGetTime(); }	/* (en Hispa-486, mirar la hora también mueve la mezcla) */

void so_duerme(u32 ms)
{
	timeGetTime();
	Sleep(ms ? ms : 1);
}

u32 so_ms_propios(void) { return 0; }

/* los ciclos: con RDTSC si el procesador lo tiene (Pentium); en un 486, no:
 * QueryPerformanceCounter (o las milésimas) */
static int tsc = -1;
static int con_tsc(void)
{
	u32 a, b, d;

	__asm__ volatile("pushfl; popl %0; movl %0, %1; xorl $0x200000, %0; pushl %0; popfl; pushfl; popl %0; pushl %1; popfl"
			 : "=&r"(a), "=&r"(b));
	if (!((a ^ b) & 0x200000))
		return 0;	/* sin CPUID: un 386 o un 486 de los primeros */
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(d), "=d"(d) : "a"(0));
	if (a < 1)
		return 0;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(d), "=d"(d) : "a"(1));
	return (d >> 4) & 1;
}
u32 so_ciclos(void)
{
	u32 a, d;
	u64 c;

	if (tsc < 0)
		tsc = con_tsc();
	if (tsc) {
		__asm__ volatile("rdtsc" : "=a"(a), "=d"(d));
		(void)d;
		return a;
	}
	if (QueryPerformanceCounter(&c))
		return (u32)c;
	return timeGetTime() * 1000;
}

/* ======================================================= lo que dice */
/* (no hay consola: lo que dice va a SALIDA.TXT de su carpeta, y el registro
 * a REGISTRO.TXT; los dos, también a OutputDebugString) */
static void al_archivo(const char *nombre, const char *t)
{
	char r[MAX_RUTA], b[700];
	HANDLE h;
	u32 k;

	so_carpeta_propia(r, sizeof r);
	anade(r, sizeof r, nombre);
	so_de_utf8(t, b, sizeof b);
	OutputDebugStringA(b);
	h = CreateFileA(r, 0x40000000u, 1, NULL, 4, 0x80, NULL);	/* OPEN_ALWAYS */
	if (h == MALO) {
		/* (la carpeta, la primera vez) */
		char c[MAX_RUTA];

		so_carpeta_propia(c, sizeof c);
		so_haz_carpeta(c);
		h = CreateFileA(r, 0x40000000u, 1, NULL, 4, 0x80, NULL);
		if (h == MALO)
			return;
	}
	SetFilePointer(h, 0, NULL, 2);
	WriteFile(h, b, (u32)strlen(b), &k, NULL);
	CloseHandle(h);
}

static int registro_listo;

void so_dice(const char *t)
{
	char b[700];
	int k = 0;

	/* (los «\n», con CR LF) */
	for (; *t && k < (int)sizeof b - 2; t++) {
		if (*t == '\n')
			b[k++] = '\r';
		b[k++] = *t;
	}
	b[k] = 0;
	al_archivo("SALIDA.TXT", b);
}

void so_registro(const char *t)
{
	char b[700];

	if (!registro_listo) {
		char r[MAX_RUTA];

		/* (cada vez, desde el principio) */
		so_carpeta_propia(r, sizeof r);
		so_haz_carpeta(r);
		anade(r, sizeof r, "REGISTRO.TXT");
		DeleteFileA(r);
		registro_listo = 1;
	}
	/* (con CR LF: el «\n» de reg() se cambia) */
	copia(b, sizeof b, t);
	if (b[0] && b[strlen(b) - 1] == '\n')
		b[strlen(b) - 1] = 0;
	anade(b, sizeof b, "\r\n");
	al_archivo("REGISTRO.TXT", b);
}

static char linea[1100];

int so_argumentos(char *d, int cabe)
{
	const char *p = GetCommandLineA();
	int n;

	/* sin el nombre del programa (entre comillas, o hasta el espacio) */
	if (*p == '"') {
		p++;
		while (*p && *p != '"')
			p++;
		if (*p)
			p++;
	} else
		while (*p && *p != ' ')
			p++;
	while (*p == ' ')
		p++;
	copia(d, cabe, p);
	n = (int)strlen(d);
	while (n > 0 && (d[n - 1] == ' ' || d[n - 1] == '\r' || d[n - 1] == '\n'))
		d[--n] = 0;
	return n;
}

int so_hay_escritorio(void) { return 1; }
int so_en_consola(void) { return 0; }
int so_tecla(void) { return 0; }

/* ======================================================= el sonido */
#define N_CAB 64
#define TRAMAS_CAB 1024
static HANDLE wo;
static WAVEHDR cab[N_CAB];
static i16 *muestras;
static int cab_llenando;		/* la que se está llenando (sin mandar) */
static u32 en_llenando;			/* las tramas que ya tiene */
static u8 mandada[N_CAB];
static u64 escritas;			/* las mandadas (enteras) */

u32 so_hz_tarjeta(void)
{
	HANDLE w = GetModuleHandleA("WINMM.DLL");
	u32 (WINAPI *mez)(void) = w ? (u32 (WINAPI *)(void))GetProcAddress(w, "HispaMezHz") : NULL;
	u32 hz = mez ? mez() : 0;

	return hz >= 8000 && hz <= 96000 ? hz : 44100;
}

int so_sonido_abre(u32 hz)
{
	WAVEFMT f;
	int i;

	f.fmt = 1;
	f.canales = 2;
	f.hz = hz;
	f.bits = 16;
	f.bloque = 4;
	f.octetos_s = hz * 4;
	f.extra = 0;
	if (waveOutOpen(&wo, 0xFFFFFFFFu, &f, 0, 0, 0)) {
		wo = NULL;
		return 0;
	}
	muestras = so_pide(N_CAB * TRAMAS_CAB * 4);
	if (!muestras) {
		waveOutClose(wo);
		wo = NULL;
		return 0;
	}
	for (i = 0; i < N_CAB; i++) {
		memset(&cab[i], 0, sizeof cab[i]);
		cab[i].datos = (char *)(muestras + i * TRAMAS_CAB * 2);
		cab[i].largo = TRAMAS_CAB * 4;
		waveOutPrepareHeader(wo, &cab[i], sizeof cab[i]);
		mandada[i] = 0;
	}
	cab_llenando = 0;
	en_llenando = 0;
	escritas = 0;
	timeBeginPeriod(1);
	return 1;
}

/* las que han acabado, libres otra vez */
static int en_vuelo(void)
{
	int i, n = 0;

	for (i = 0; i < N_CAB; i++)
		if (mandada[i]) {
			if (cab[i].flags & 1)	/* WHDR_DONE */
				mandada[i] = 0;
			else
				n++;
		}
	return n;
}

static void manda_llenando(void)
{
	WAVEHDR *w = &cab[cab_llenando];

	w->largo = en_llenando * 4;
	w->flags &= ~1u;
	mandada[cab_llenando] = 1;
	waveOutWrite(wo, w, sizeof *w);
	escritas += en_llenando;
	cab_llenando = (cab_llenando + 1) % N_CAB;
	en_llenando = 0;
}

u32 so_sonido_da(const i16 *d, u32 n)
{
	u32 dadas = 0;

	if (!wo)
		return n;
	en_vuelo();
	while (dadas < n) {
		u32 k;

		if (mandada[cab_llenando])
			break;	/* (todas en la cola) */
		k = TRAMAS_CAB - en_llenando;
		if (k > n - dadas)
			k = n - dadas;
		memcpy(cab[cab_llenando].datos + en_llenando * 4, d + 2 * dadas, k * 4);
		en_llenando += k;
		dadas += k;
		if (en_llenando == TRAMAS_CAB)
			manda_llenando();
	}
	return dadas;
}

u32 so_sonido_en_cola(void)
{
	int i;
	u32 n = en_llenando;

	if (!wo)
		return 0;
	en_vuelo();
	for (i = 0; i < N_CAB; i++)
		if (mandada[i])
			n += cab[i].largo / 4;
	/* (lo que se está llenando, si la cola se queda sin nada, sale ya) */
	if (en_llenando && n == en_llenando)
		manda_llenando();
	return n;
}

u64 so_sonido_tocadas(void)
{
	int i;
	u64 n = escritas;

	if (!wo)
		return 0;
	en_vuelo();
	for (i = 0; i < N_CAB; i++)
		if (mandada[i])
			n -= cab[i].largo / 4;
	return n;
}

void so_sonido_vacia(void)
{
	if (!wo)
		return;
	waveOutReset(wo);
	en_vuelo();
	en_llenando = 0;
}

void so_sonido_pausa(int si)
{
	if (wo)
		si ? waveOutPause(wo) : waveOutRestart(wo);
}

void so_sonido_volumen(int v)
{
	u32 x;

	if (!wo)
		return;
	if (v < 0)
		v = 0;
	if (v > 100)
		v = 100;
	x = (u32)v * 0xFFFF / 100;
	waveOutSetVolume(wo, x | x << 16);
}

int so_sonido_volumen_general(int v) { return v < 0 ? 80 : v; }

void so_sonido_cierra(void)
{
	int i;

	if (!wo)
		return;
	waveOutReset(wo);
	for (i = 0; i < N_CAB; i++)
		waveOutUnprepareHeader(wo, &cab[i], sizeof cab[i]);
	waveOutClose(wo);
	wo = NULL;
	so_suelta(muestras);
	muestras = NULL;
}

/* ======================================================= el CD de música */
/* IOCTL_CDROM_READ_TOC (CDROM_TOC, en MSF) e IOCTL_CDROM_RAW_READ
 * (RAW_READ_INFO: el sector * 2048, cuántos y CDDA) */
#define IOCTL_CDROM_READ_TOC 0x24000
#define IOCTL_CDROM_RAW_READ 0x2403E
#define IOCTL_STORAGE_EJECT_MEDIA 0x2D4808

static HANDLE abre_lector(char letra)
{
	char r[8] = { '\\', '\\', '.', '\\', letra, ':', 0 };

	return CreateFileA(r, 0x80000000u, 3, NULL, 3, 0, NULL);	/* GENERIC_READ, compartido, OPEN_EXISTING */
}

int so_lectores_cd(char *letras, int cabe)
{
	char l[32], q[32];
	int n = so_unidades(l, q, 32), i, k = 0;

	for (i = 0; i < n && k < cabe; i++)
		if (q[i] == 'D')
			letras[k++] = l[i];
	return k;
}

int so_cd_toc(char letra, so_toc *t)
{
	static u8 toc[804];
	HANDLE h = abre_lector(letra);
	u32 n = 0, i, k;
	int bien;

	memset(t, 0, sizeof *t);
	if (h == MALO)
		return -1;
	memset(toc, 0, sizeof toc);
	bien = DeviceIoControl(h, IOCTL_CDROM_READ_TOC, NULL, 0, toc, sizeof toc, &n, NULL);
	CloseHandle(h);
	if (!bien || n < 12)
		return -1;
	n = ((u32)toc[0] << 8 | toc[1]) + 2;
	if (n > sizeof toc)
		n = sizeof toc;
	k = 0;
	for (i = 4; i + 8 <= n && k < 100; i += 8) {
		const u8 *e = toc + i;
		u32 lba = (u32)e[5] * 4500 + (u32)e[6] * 75 + e[7];

		t->pista[k].lba = lba >= 150 ? lba - 150 : 0;
		t->pista[k].control = e[1] & 0x0F;
		t->pista[k].numero = e[2];
		if (e[2] == 0xAA) {
			t->pistas = (int)k;
			t->primera = toc[2];
			return k ? 0 : -1;
		}
		k++;
	}
	return -1;
}

int so_cd_lee(char letra, u32 lba, u32 n, void *d)
{
	struct { u32 bajo, alto, sectores, modo; } p;
	HANDLE h = abre_lector(letra);
	u32 hecho = 0;
	int bien;

	if (h == MALO)
		return -1;
	p.bajo = lba << 11;
	p.alto = lba >> 21;
	p.sectores = n;
	p.modo = 2;	/* CDDA */
	bien = DeviceIoControl(h, IOCTL_CDROM_RAW_READ, &p, sizeof p, d, n * 2352, &hecho, NULL);
	CloseHandle(h);
	return bien && hecho == n * 2352 ? 0 : -1;
}

/* (lo de /PRUEBACD: igual, en crudo) */
int so_cd_lee_crudo(char letra, u32 lba, u32 n, void *d) { return so_cd_lee(letra, lba, n, d); }

int so_cd_expulsa(char letra)
{
	HANDLE h = abre_lector(letra);
	u32 n = 0;
	int bien;

	if (h == MALO)
		return -1;
	bien = DeviceIoControl(h, IOCTL_STORAGE_EJECT_MEDIA, NULL, 0, NULL, 0, &n, NULL);
	CloseHandle(h);
	return bien ? 0 : -1;
}

/* ======================================================= la ventana */
#define MAX_SUCESOS 128
static so_suceso cola[MAX_SUCESOS];
static int cola_ini, cola_n;
static HANDLE ven;
static const lienzo *ultimo;		/* el lienzo del último vuelco (para WM_PAINT) */
static int botones;
static u32 baja_t, baja_veces;
static int baja_x, baja_y;
static char soltado[MAX_RUTA];
static int menu_etiqueta, menu_abierto;
static u32 *trozo;
static u32 cabe_trozo;

static void pon(u32 clase, u32 a, u32 b, u32 c)
{
	so_suceso *s;

	if (cola_n == MAX_SUCESOS)
		return;
	s = &cola[(cola_ini + cola_n++) % MAX_SUCESOS];
	s->clase = clase;
	s->a = a;
	s->b = b;
	s->c = c;
}

static u32 cambios(void)
{
	u32 c = 0;

	if (GetKeyState(0x10) < 0)
		c |= CON_MAYUS;
	if (GetKeyState(0x11) < 0)
		c |= CON_CONTROL;
	return c;
}

/* la tecla especial de VK (como las da Hispa-Pentium: 0x100 + la de la BIOS) */
static u32 especial(u32 vk)
{
	switch (vk) {
	case 0x26: return T_ARRIBA;
	case 0x28: return T_ABAJO;
	case 0x25: return T_IZQUIERDA;
	case 0x27: return T_DERECHA;
	case 0x24: return T_INICIO;
	case 0x23: return T_FIN;
	case 0x2E: return T_SUPR;
	case 0x21: return T_RE_PAG;
	case 0x22: return T_AV_PAG;
	case 0x2D: return T_INSERT;
	}
	if (vk >= 0x70 && vk <= 0x79)
		return T_F1 + (vk - 0x70);	/* F1 a F10 */
	return 0;
}

static void pinta_entero(HANDLE dc);

static int WINAPI proc(HANDLE w, u32 m, u32 wp, u32 lp)
{
	int x = (short)(lp & 0xFFFF), y = (short)(lp >> 16);

	switch (m) {
	case WM_CLOSE:
		pon(EV_CERRAR, 0, 0, 0);
		return 0;
	case WM_SIZE:
		if (wp != 1 && (lp & 0xFFFF) && (lp >> 16))	/* (no minimizada) */
			pon(EV_TAMANO, lp & 0xFFFF, lp >> 16, 0);
		return 0;
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HANDLE dc = BeginPaint(w, &ps);

		pinta_entero(dc);
		EndPaint(w, &ps);
		return 0;
	}
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN: {
		u32 k = especial(wp);

		if (k) {
			pon(EV_TECLA, k, cambios(), 0);
			return 0;
		}
		break;
	}
	case WM_CHAR: {
		u32 c = wp & 0xFF, mods = cambios();

		/* (INTRO es '\n' en Hispa-Pentium; el 13 es Ctrl+M) */
		if (c == 13 && !(mods & CON_CONTROL))
			c = '\n';
		pon(EV_TECLA, c, mods, 0);
		return 0;
	}
	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDOWN:
	case WM_RBUTTONDBLCLK: {
		u32 b = m <= WM_LBUTTONDBLCLK ? B_IZQUIERDO : B_DERECHO, ahora = GetTickCount();

		/* (los dos clics, por la hora y el sitio: igual con CS_DBLCLKS o sin él) */
		if (b == B_IZQUIERDO && ahora - baja_t < 500 && abs(x - baja_x) < 5 && abs(y - baja_y) < 5)
			baja_veces = baja_veces >= 3 ? 1 : baja_veces + 1;
		else
			baja_veces = 1;
		if (b == B_IZQUIERDO) {
			baja_t = ahora;
			baja_x = x;
			baja_y = y;
		}
		botones |= (int)b;
		SetCapture(w);
		pon(EV_BAJA, (u32)x, (u32)y, b | cambios() | (baja_veces > 1 ? baja_veces << 16 : 0));
		return 0;
	}
	case WM_LBUTTONUP:
	case WM_RBUTTONUP: {
		u32 b = m == WM_LBUTTONUP ? B_IZQUIERDO : B_DERECHO;

		botones &= ~(int)b;
		if (!botones)
			ReleaseCapture();
		pon(EV_SUBE, (u32)x, (u32)y, b | cambios());
		return 0;
	}
	case WM_MOUSEMOVE:
		/* (seguidos: solo el último) */
		if (cola_n && cola[(cola_ini + cola_n - 1) % MAX_SUCESOS].clase == EV_MUEVE)
			cola_n--;
		pon(EV_MUEVE, (u32)x, (u32)y, (u32)botones | cambios());
		return 0;
	case WM_MOUSEWHEEL: {
		POINT p = { x, y };
		int pasos = (short)(wp >> 16) / 120;

		ScreenToClient(w, &p);
		if (!pasos)
			pasos = (short)(wp >> 16) > 0 ? 1 : -1;
		pon(EV_RUEDA, (u32)p.x, (u32)p.y, ((u32)pasos & 0xFF) | cambios());
		return 0;
	}
	case WM_COMMAND:
		if ((wp & 0xFFFF) >= MENU_PRIMERO && (wp & 0xFFFF) < MENU_PRIMERO + 64 && menu_abierto) {
			pon(EV_MENU, (wp & 0xFFFF) - MENU_PRIMERO, (u32)menu_etiqueta, 0);
			menu_abierto = 0;
		}
		return 0;
	case WM_DROPFILES: {
		HANDLE d = (HANDLE)wp;

		soltado[0] = 0;
		if (DragQueryFileA(d, 0, soltado, sizeof soltado))
			pon(EV_SOLTADO, 0, 0, 0);
		DragFinish(d);
		return 0;
	}
	case WM_DEVICECHANGE:
		pon(EV_UNIDADES, 0, 0, 0);
		break;
	}
	return DefWindowProcA(w, m, wp, lp);
}

static void mensajes(void)
{
	MSG m;

	while (PeekMessageA(&m, NULL, 0, 0, 1)) {
		TranslateMessage(&m);
		DispatchMessageA(&m);
	}
}

void so_cabe_ventana(int *an, int *al)
{
	RECT t, r = { 0, 0, 100, 100 };

	if (!SystemParametersInfoA(0x30, 0, &t, 0) || t.right <= t.left) {	/* SPI_GETWORKAREA */
		t.left = t.top = 0;
		t.right = GetSystemMetrics(0);
		t.bottom = GetSystemMetrics(1);
	}
	AdjustWindowRect(&r, WS_VENTANA, 0);
	*an = (t.right - t.left) - ((r.right - r.left) - 100);
	*al = (t.bottom - t.top) - ((r.bottom - r.top) - 100);
	if (*an < 320)
		*an = 640;
	if (*al < 200)
		*al = 440;
}

u32 so_ventana(const char *titulo, int an, int al)
{
	WNDCLASSA c;
	RECT r = { 0, 0, an, al }, t;
	char tt[100];
	int x, y;

	memset(&c, 0, sizeof c);
	c.proc = proc;
	c.style = 3 | 8;	/* CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS */
	c.inst = GetModuleHandleA(NULL);
	c.cursor = LoadCursorA(NULL, (const char *)32512);	/* IDC_ARROW */
	c.clase = "ReproductorHispa";
	RegisterClassA(&c);
	AdjustWindowRect(&r, WS_VENTANA, 0);
	if (!SystemParametersInfoA(0x30, 0, &t, 0) || t.right <= t.left) {
		t.left = t.top = 0;
		t.right = GetSystemMetrics(0);
		t.bottom = GetSystemMetrics(1);
	}
	/* (en el centro de lo que se ve) */
	x = t.left + ((t.right - t.left) - (r.right - r.left)) / 2;
	y = t.top + ((t.bottom - t.top) - (r.bottom - r.top)) / 2;
	if (x < t.left)
		x = t.left;
	if (y < t.top)
		y = t.top;
	a_ventana(titulo, tt, sizeof tt);
	ven = CreateWindowExA(0, c.clase, tt, WS_VENTANA | WS_VISIBLE, x, y, r.right - r.left, r.bottom - r.top, NULL, NULL,
			      c.inst, NULL);
	if (!ven)
		return 0;
	DragAcceptFiles(ven, 1);
	mensajes();
	return (u32)ven;
}

void so_titulo(u32 v, const char *t)
{
	char b[100];

	a_ventana(t, b, sizeof b);
	SetWindowTextA((HANDLE)v, b);
}

static void vuelca_en(HANDLE dc, const lienzo *l, int x, int y, int an, int al)
{
	BMI b;
	const u32 *p;
	int f;

	if (an <= 0 || al <= 0 || x < 0 || y < 0 || x + an > l->an || y + al > l->al)
		return;
	if (x == 0 && an == l->an)
		p = l->p + y * l->an;
	else {
		/* (un trozo: seguido, en un búfer aparte) */
		if ((u32)(an * al) > cabe_trozo) {
			so_suelta(trozo);
			cabe_trozo = (u32)(an * al);
			trozo = so_pide(cabe_trozo * 4);
			if (!trozo) {
				cabe_trozo = 0;
				return;
			}
		}
		for (f = 0; f < al; f++)
			memcpy(trozo + f * an, l->p + (y + f) * l->an + x, (size_t)an * 4);
		p = trozo;
	}
	memset(&b, 0, sizeof b);
	b.tam = 40;
	b.an = an;
	b.al = -al;	/* (de arriba abajo) */
	b.planos = 1;
	b.bits = 32;
	SetDIBitsToDevice(dc, x, y, (u32)an, (u32)al, 0, 0, 0, (u32)al, p, &b, 0);
}

static void pinta_entero(HANDLE dc)
{
	if (ultimo && ultimo->p)
		vuelca_en(dc, ultimo, 0, 0, ultimo->an, ultimo->al);
}

void so_vuelca(u32 v, const lienzo *l, int x, int y, int an, int al)
{
	HANDLE dc;

	ultimo = l;
	if (IsIconic((HANDLE)v))
		return;
	dc = GetDC((HANDLE)v);
	if (!dc)
		return;
	vuelca_en(dc, l, x, y, an, al);
	ReleaseDC((HANDLE)v, dc);
}

int so_suceso_de(u32 v, so_suceso *s)
{
	(void)v;
	if (!cola_n)
		mensajes();
	if (!cola_n)
		return 0;
	*s = cola[cola_ini];
	cola_ini = (cola_ini + 1) % MAX_SUCESOS;
	cola_n--;
	return 1;
}

void so_cambia_tamano(u32 v, int an, int al)
{
	RECT r = { 0, 0, an, al };

	AdjustWindowRect(&r, WS_VENTANA, 0);
	SetWindowPos((HANDLE)v, NULL, 0, 0, r.right - r.left, r.bottom - r.top, 0x0002 | 0x0004 | 0x0010);	/* SWP_NOMOVE | NOZORDER | NOACTIVATE */
}

void so_trae(u32 v)
{
	if (IsIconic((HANDLE)v))
		ShowWindow((HANDLE)v, 9);	/* SW_RESTORE */
	SetForegroundWindow((HANDLE)v);
}

int so_menu(u32 v, int x, int y, const char *opciones, u32 grises, u32 etiqueta)
{
	HANDLE m = CreatePopupMenu();
	char b[768], *p, *q;
	POINT pt = { x, y };
	int i = 0, r;

	if (!m)
		return -1;
	a_ventana(opciones, b, sizeof b);
	for (p = b; p; p = q, i++) {
		q = strchr(p, '|');
		if (q)
			*q++ = 0;
		if (p[0] == '-' && !p[1])
			AppendMenuA(m, 0x800, 0, NULL);	/* MF_SEPARATOR */
		else
			AppendMenuA(m, (grises >> i & 1) ? 1 : 0, (u32)(MENU_PRIMERO + i), p);	/* MF_GRAYED */
	}
	ClientToScreen((HANDLE)v, &pt);
	menu_etiqueta = (int)etiqueta;
	menu_abierto = 1;
	/* TPM_RETURNCMD: lo elegido vuelve aquí (y si el sistema manda además
	 * WM_COMMAND, ya no cuenta) */
	r = TrackPopupMenu(m, 0x100 | 0x2, pt.x, pt.y, 0, (HANDLE)v, NULL);
	mensajes();
	if (menu_abierto) {
		pon(EV_MENU, r >= MENU_PRIMERO ? (u32)(r - MENU_PRIMERO) : SIN_ELEGIR, etiqueta, 0);
		menu_abierto = 0;
	}
	DestroyMenu(m);
	return 0;
}

int so_soltado(char *ruta, int cabe)
{
	if (!soltado[0]) {
		ruta[0] = 0;
		return 0;
	}
	copia(ruta, cabe, soltado);
	soltado[0] = 0;
	return 1;
}

/* (la bandeja: en Hispa Ventanas, la ventana minimizada ya está en la barra
 * de tareas; aquí no se pone icono) */
void so_bandeja(u32 v, const u32 *icono, const char *ayuda, const char *opciones)
{
	(void)v;
	(void)icono;
	(void)ayuda;
	(void)opciones;
}

void so_al_portapapeles(const char *t)
{
	char b[1024];
	HANDLE g;
	char *p;
	u32 n;

	a_ventana(t, b, sizeof b);
	n = (u32)strlen(b) + 1;
	if (!OpenClipboard(ven))
		return;
	EmptyClipboard();
	g = GlobalAlloc(2, n);	/* GMEM_MOVEABLE */
	if (g && (p = GlobalLock(g))) {
		memcpy(p, b, n);
		GlobalUnlock(g);
		SetClipboardData(1, g);	/* CF_TEXT */
	}
	CloseClipboard();
}

void so_lanza(const char *programa, const char *args)
{
	ShellExecuteA(ven, "open", programa, args, NULL, 1);
}

/* ======================================================= una sola copia */
/* Como en Hispa-Pentium: el que está en marcha tiene REPRODUC.LCK abierto
 * para escribir sin compartir; el que llega deja lo pedido en REPRODUC.BUZ
 * y se acaba; el que está mira el buzón cada medio segundo. */
static HANDLE cerrojo;

int so_otro_en_marcha(const char *pedido)
{
	char c[MAX_RUTA], r[MAX_RUTA];
	so_archivo *a;
	HANDLE h;

	so_carpeta_propia(c, sizeof c);
	if (!so_existe(c, NULL))
		so_haz_carpeta(c);
	copia(r, sizeof r, c);
	anade(r, sizeof r, "REPRODUC.LCK");
	h = CreateFileA(r, 0xC0000000u, 0, NULL, 4, 0x80, NULL);	/* lectura y escritura, sin compartir, OPEN_ALWAYS */
	if (h != MALO) {
		cerrojo = h;
		return 0;
	}
	if (GetLastError() != 32)	/* ERROR_SHARING_VIOLATION */
		return 0;
	if (!pedido || !pedido[0])
		pedido = "/MOSTRAR";
	copia(r, sizeof r, c);
	anade(r, sizeof r, "REPRODUC.BUZ");
	a = so_crea(r);
	if (!a)
		return 0;
	so_escribe(a, pedido, (u32)strlen(pedido));
	so_cierra(a);
	return 1;
}

int so_pedido_nuevo(char *d, int cabe)
{
	char r[MAX_RUTA];
	u32 n;
	u8 *t;

	so_carpeta_propia(r, sizeof r);
	anade(r, sizeof r, "REPRODUC.BUZ");
	t = so_lee_todo(r, &n, (u32)cabe - 1);
	if (!t)
		return 0;
	copia(d, cabe, (char *)t);
	so_suelta(t);
	so_borra(r);
	return 1;
}

/* ======================================================= la entrada */
int principal(void);

void inicio(void)
{
	int r;

	__asm__ volatile("fninit");
	SetErrorMode(1);	/* SEM_FAILCRITICALERRORS: sin «Abortar, Reintentar» al mirar un lector vacío */
	(void)linea;
	r = principal();
	if (cerrojo)
		CloseHandle(cerrojo);
	ExitProcess((u32)r);
}
