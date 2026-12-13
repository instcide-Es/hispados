/* anfitrion/hnd.c - (AUDITORÍA 0.8.26, [3], [4] y [5]) los HANDLE de
 * KERNEL32 (kernel32.c y archivos.c) en Linux, con ASan y UBSan:
 * DuplicateHandle (cerrar el duplicado no cierra el original; d nulo;
 * DUPLICATE_CLOSE_SOURCE), SetStdHandle y cerrar el original (la salida
 * sigue con su fd, abierto), y la tabla de 15360 llena: CreateProcessA y
 * FindFirstChangeNotificationA sin escribir en nulo ni dar 0. Se incluyen
 * kernel32.c y archivos.c; el núcleo, de mentira (los fd, una tabla).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../archivos.c"
/* (kernel32.c va aparte: prueba.sh lo compila y lo enlaza con este) */
BOOL WINAPI DuplicateHandle(HANDLE p1, HANDLE h, HANDLE p2, HANDLE *d, u32 a, BOOL her, u32 op);
typedef struct { HANDLE proc, hilo; u32 pid, tid; } PROCESS_INFORMATION;
BOOL WINAPI CreateProcessA(const char *app, char *linea, void *a, void *b, BOOL her, u32 fl, void *ent, const char *dir, void *si, PROCESS_INFORMATION *pi);

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void free(void *);

void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
void traza(const char *f, ...) { (void)f; }
/* (la de kernel32.c guarda el error en el TEB, por FS: aquí, en una variable;
 * con --allow-multiple-definition vale la primera, esta) */
static u32 error_puesto;
void pon_error(u32 e) { error_puesto = e; }
int vsnprintf(char *, unsigned long, const char *, __builtin_va_list);
int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int stricmp_(const char *a, const char *b) { while (*a && mayus((u8)*a) == mayus((u8)*b)) a++, b++; return mayus((u8)*a) - mayus((u8)*b); }
void copia_n(char *d, const char *s, u32 cabe) { u32 k; for (k = 0; s[k] && k + 1 < cabe; k++) d[k] = s[k]; if (cabe) d[k] = 0; }
int fmt(char *d, u32 cabe, const char *f, ...) { __builtin_va_list a; int r; __builtin_va_start(a, f); r = vsnprintf(d, cabe, f, a); __builtin_va_end(a); return r; }
void diag_apunta(const char *f, ...) { (void)f; }
void ruta_entera(const char *n, char *d, u32 cabe) { u32 k; for (k = 0; n[k] && k + 1 < cabe; k++) d[k] = n[k]; d[k] = 0; }
int entrada_de(const char *ruta, Entrada *en, char *largo) { (void)ruta; (void)largo; memset(en, 0, sizeof *en); return ruta[strlen(ruta) - 1] != 'Z'; }
int sinc_cierra(Obj *o) { (void)o; return 1; }
void hilo_cierra(Obj *o) { (void)o; }
void proceso_ficha_quita(u32 f) { (void)f; }
u32 proceso_ficha_nueva(void) { return 1; }

/* los fd del núcleo: abiertos o no */
static int abierto[64], lanzados;
u32 sys_abrir(const char *n, u32 modo) { int k; (void)n; (void)modo; for (k = 5; k < 64; k++) if (!abierto[k]) { abierto[k] = 1; return k; } return E_LLENO; }
void sys_cerrar(u32 fd) { if (fd < 64) abierto[fd] = 0; }
u32 sys_lanzar(const char *p, const char *a, int b) { (void)p; (void)a; (void)b; lanzados++; return 77; }
u32 sys_largo(u32 fd) { (void)fd; return 0; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}

int main(void)
{
	HANDLE h, d = 0, h2;
	u32 fd;
	PROCESS_INFORMATION pi;
	/* [3] DuplicateHandle y cerrar el duplicado */
	h = CreateFileA("C:\\DATOS\\SECRETO.TXT", 0x80000000, 0, 0, 3, 0, 0);
	fd = obj(h)->fd;
	dice(DuplicateHandle((HANDLE)-1, h, (HANDLE)-1, &d, 0, 0, 2) && d, "[3] DuplicateHandle de un archivo");
	CloseHandle(d);
	dice(obj(h) && abierto[fd], "[3] cerrar el duplicado no cierra el original (ni su fd)");
	h2 = CreateFileA("C:\\OTRO\\DISTINTO.BIN", 0x80000000, 0, 0, 3, 0, 0);
	dice(h2 != h, "[3] ... ni da su número a otro archivo");
	CloseHandle(h);
	dice(!obj(h) && !abierto[fd], "[3] y el original, al cerrarlo, sí");
	dice(DuplicateHandle((HANDLE)-1, h2, (HANDLE)-1, 0, 0, 0, 0), "[3] DuplicateHandle con d nulo: no escribe en nulo");
	d = 0;
	dice(DuplicateHandle((HANDLE)-1, h2, (HANDLE)-1, &d, 0, 0, 1) && d == h2 && obj(h2), "[3] DUPLICATE_CLOSE_SOURCE: el nuevo vale");
	CloseHandle(d);
	dice(!obj(h2), "[3] ... y cerrándolo se va");
	dice(!DuplicateHandle((HANDLE)-1, (HANDLE)0x5000, (HANDLE)-1, &d, 0, 0, 0), "[3] DuplicateHandle de uno que no hay: FALSE");
	/* [4] SetStdHandle y cerrar el original */
	h = CreateFileA("C:\\A.TXT", 0x40000000, 0, 0, 2, 0, 0);
	fd = obj(h)->fd;
	dice(SetStdHandle((u32)-11, h), "[4] SetStdHandle(STD_OUTPUT_HANDLE, archivo)");
	CloseHandle(h);
	dice(obj((HANDLE)-11) && obj((HANDLE)-11)->fd == fd && abierto[fd], "[4] cerrar el original deja la salida con su fd abierto");
	h2 = CreateFileA("C:\\B.TXT", 0x40000000, 0, 0, 2, 0, 0);
	dice(obj(h2)->fd != fd, "[4] ... y nadie más toma ese fd");
	SetStdHandle((u32)-11, h2);
	dice(!abierto[fd], "[4] otro SetStdHandle suelta el fd de antes (era el último)");
	CloseHandle(h2);
	/* [5] la tabla llena */
	while (nuevo_obj(O_EVENTO))
		;
	memset(&pi, 0, sizeof pi);
	dice(!CreateProcessA("C:\\HOLA.EXE", 0, 0, 0, 0, 0, 0, 0, 0, &pi) && lanzados == 0, "[5] CreateProcessA con la tabla llena: FALSE, sin lanzar nada ni escribir en nulo");
	dice(FindFirstChangeNotificationA("C:\\", 0, 1) == INVALID_HANDLE_VALUE, "[5] FindFirstChangeNotificationA con la tabla llena: INVALID_HANDLE_VALUE (no 0)");
	dice(CreateFileA("C:\\C.TXT", 0x80000000, 0, 0, 3, 0, 0) == INVALID_HANDLE_VALUE, "[5] CreateFileA con la tabla llena: INVALID_HANDLE_VALUE");
	printf("hnd: %d mal\n", mal);
	return mal != 0;
}
