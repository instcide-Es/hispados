/* procesos.c - WIN32.BIN (HL-ANTOLOGÍA): los procesos que pedía el
 * steamclient del Half-Life 1 de Carlos y su cargador (steamclient_loader):
 * CreateProcessW (también CREATE_SUSPENDED: el nuevo espera a ResumeThread),
 * GetProcessId, TerminateProcess de un hijo, la memoria de un proceso (la
 * propia sí; la de otro proceso, no: el núcleo no deja tocar el espacio de
 * otro, ERROR_ACCESS_DENIED), FlushInstructionCache y la foto de los módulos
 * (CreateToolhelp32Snapshot, Module32FirstW/NextW).
 *
 * CREATE_SUSPENDED: el núcleo lanza un programa y ya corre. Para que el
 * nuevo no empiece hasta ResumeThread, el padre deja una «ficha» (un archivo
 * xxxxxxxx.ESP en la carpeta del usuario, la de WIN32.LOG) y se la
 * dice al hijo delante de sus argumentos («{HISPA-ESPERA:xxxxxxxx} »); el
 * WIN32.BIN del hijo la quita de su línea de órdenes y, antes de cargar el
 * .EXE y sus DLL, espera mientras la ficha esté. ResumeThread la borra.
 * Con la documentación pública de Win32 (sala limpia).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI

#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_NO_MORE_FILES 18
#define ERROR_BAD_LENGTH 24
#define ERROR_INVALID_PARAMETER 87
#define ERROR_PARTIAL_COPY 299

extern char carpeta_usuario[128];
HANDLE WINAPI CreateFileA(const char *n, u32 acceso, u32 comp, void *seg, u32 como, u32 fl, HANDLE plan);
BOOL WINAPI DeleteFileA(const char *n);
BOOL WINAPI CloseHandle(HANDLE h);
u32 WINAPI GetCurrentProcessId(void);
void *WINAPI VirtualAlloc(void *dir, u32 n, u32 tipo, u32 prot);
BOOL WINAPI VirtualFree(void *dir, u32 n, u32 tipo);
BOOL WINAPI VirtualProtect(void *d, u32 n, u32 p, u32 *antes);
u32 WINAPI VirtualQuery(const void *d, void *m, u32 n);
typedef struct { HANDLE proc, hilo; u32 pid, tid; } PROCESS_INFORMATION;
BOOL WINAPI CreateProcessA(const char *app, char *linea, void *a, void *b, BOOL her, u32 fl, void *ent, const char *dir, void *si, PROCESS_INFORMATION *pi);

/* ---------------------------------------------------------------------------
 *  La ficha de CREATE_SUSPENDED
 * ------------------------------------------------------------------------- */
void proceso_ruta_ficha(u32 f, char *d, u32 cabe)
{
	fmt(d, cabe, "%s%08X.ESP", carpeta_usuario[0] ? carpeta_usuario : carpeta_w32, f);   /* (un nombre 8.3) */
}
/* una ficha nueva (el archivo hecho), o 0 */
u32 proceso_ficha_nueva(void)
{
	static u32 n;
	u32 k;
	for (k = 0; k < 16; k++) {
		u32 f = ((sys_tarea() & 0xFFF) << 20) ^ (sys_tics() << 4) ^ ++n;
		char r[200];
		HANDLE h;
		if (!f)
			continue;
		proceso_ruta_ficha(f, r, sizeof r);
		h = CreateFileA(r, 0x40000000, 0, 0, 1, 0x80, 0);     /* CREATE_NEW */
		if (h != INVALID_HANDLE_VALUE) {
			CloseHandle(h);
			return f;
		}
	}
	return 0;
}
void proceso_ficha_quita(u32 f)
{
	char r[200];
	if (!f)
		return;
	proceso_ruta_ficha(f, r, sizeof r);
	DeleteFileA(r);
}
/* (principal.c, en el hijo) quita «{HISPA-ESPERA:xxxxxxxx} » del principio
 * de sus argumentos; da la ficha, o 0 */
u32 proceso_ficha_de_args(char *p)
{
	static const char m[] = "{HISPA-ESPERA:";
	u32 f = 0, k;
	if (strncmp(p, m, sizeof m - 1))
		return 0;
	for (k = 0; k < 8; k++) {
		char c = p[sizeof m - 1 + k];
		u32 v = c >= '0' && c <= '9' ? (u32)(c - '0') : c >= 'A' && c <= 'F' ? (u32)(c - 'A' + 10) : 99;
		if (v > 15)
			return 0;
		f = f << 4 | v;
	}
	k = sizeof m - 1 + 8;
	if (p[k] != '}')
		return 0;
	k++;
	if (p[k] == ' ')
		k++;
	memmove(p, p + k, strlen(p + k) + 1);
	return f;
}
/* (principal.c, en el hijo) esperar mientras esté la ficha */
void proceso_espera_ficha(u32 f)
{
	char r[200], c[200];
	u32 m;
	if (!f)
		return;
	proceso_ruta_ficha(f, r, sizeof r);
	a437(c, r, sizeof c);
	traza("CREATE_SUSPENDED: espera a ResumeThread (%s)", r);
	for (;;) {
		m = sys_abrir(c, 0);
		if (ES_ERROR(m))
			break;
		sys_cerrar(m);
		sys_dormir(2);
	}
	traza("CREATE_SUSPENDED: sigue");
}
/* el hilo principal de un proceso lanzado: espera como el proceso y, con
 * ficha, ResumeThread lo pone en marcha */
HANDLE proceso_hilo_de(u32 pid, u32 ficha)
{
	HANDLE h = nuevo_obj(O_HILO_FUERA);
	if (h) {
		obj(h)->a = pid;
		obj(h)->b = ficha;
	}
	return h;
}
/* el núcleo ha dado el código de un hijo (una vez): a todos sus HANDLE */
void proceso_acabado(u32 pid, u32 c)
{
	int k;
	for (k = 0; k < MAX_OBJ; k++)
		if ((objs_(k).tipo == O_PROCESO || objs_(k).tipo == O_HILO_FUERA) && objs_(k).a == pid && !objs_(k).hecho) {
			objs_(k).hecho = 1;
			objs_(k).codigo = c;
		}
}
/* ResumeThread de uno de esos (hilos.c): da la cuenta de antes */
u32 proceso_reanuda(Obj *o)
{
	if (!o->b)
		return 0;
	proceso_ficha_quita(o->b);
	o->b = 0;
	return 1;
}

/* ---------------------------------------------------------------------------
 *  CreateProcessW, GetProcessId, TerminateProcess de un hijo
 * ------------------------------------------------------------------------- */
API(BOOL) CreateProcessW(const WCHAR *app, WCHAR *linea, void *a, void *b, BOOL her, u32 fl, void *ent, const WCHAR *dir, void *si, PROCESS_INFORMATION *pi)
{
	char ap[260], li[600], di[260];
	if (!app && !linea) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (app) de_w(ap, app, sizeof ap);
	if (linea) de_w(li, linea, sizeof li);
	if (dir) de_w(di, dir, sizeof di);
	/* (el entorno en Unicode, CREATE_UNICODE_ENVIRONMENT: el hijo tiene el suyo) */
	return CreateProcessA(app ? ap : 0, linea ? li : 0, a, b, her, fl & ~0x400u, ent, dir ? di : 0, si, pi);
}
static int es_yo(HANDLE h, Obj **po)
{
	Obj *o;
	*po = 0;
	if (h == (HANDLE)-1)
		return 1;
	o = obj(h);
	*po = o;
	return o && o->tipo == O_PROCESO && o->a == GetCurrentProcessId();
}
API(u32) GetProcessId(HANDLE h)
{
	Obj *o;
	if (es_yo(h, &o))
		return GetCurrentProcessId();
	if (!o || o->tipo != O_PROCESO) {
		pon_error(ERROR_INVALID_HANDLE);
		return 0;
	}
	return o->a;
}
/* el de un hijo: lo acaba el núcleo (la 11 con ECX = 2: ella y lo que haya
 * lanzado), con el código que se pide */
BOOL proceso_acaba(HANDLE h, u32 c)
{
	Obj *o = obj(h);
	u32 r;
	if (!o || o->tipo != O_PROCESO) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	if (o->hecho)
		return TRUE;
	r = sc(11, o->a, 2, 0);
	if (ES_ERROR(r) && r != 0xFFFFFF00u) {
		pon_error(ERROR_ACCESS_DENIED);
		return FALSE;
	}
	proceso_acabado(o->a, c);
	/* (si esperaba a ResumeThread, su ficha sobra) */
	{
		int k;
		for (k = 0; k < MAX_OBJ; k++)
			if (objs_(k).tipo == O_HILO_FUERA && objs_(k).a == o->a && objs_(k).b) {
				proceso_ficha_quita(objs_(k).b);
				objs_(k).b = 0;
			}
	}
	return TRUE;
}

/* ---------------------------------------------------------------------------
 *  La memoria de un proceso: la propia, como VirtualAlloc...; la de otro, no
 * ------------------------------------------------------------------------- */
static int no_es_mio(HANDLE h)
{
	Obj *o;
	if (es_yo(h, &o))
		return 0;
	pon_error(o && o->tipo == O_PROCESO ? ERROR_ACCESS_DENIED : ERROR_INVALID_HANDLE);
	return 1;
}
API(void *) VirtualAllocEx(HANDLE h, void *dir, u32 n, u32 tipo, u32 prot)
{
	if (no_es_mio(h))
		return 0;
	return VirtualAlloc(dir, n, tipo, prot);
}
API(BOOL) VirtualFreeEx(HANDLE h, void *dir, u32 n, u32 tipo)
{
	if (no_es_mio(h))
		return FALSE;
	return VirtualFree(dir, n, tipo);
}
API(BOOL) VirtualProtectEx(HANDLE h, void *d, u32 n, u32 p, u32 *antes)
{
	if (no_es_mio(h))
		return FALSE;
	return VirtualProtect(d, n, p, antes);
}
API(u32) VirtualQueryEx(HANDLE h, const void *d, void *m, u32 n)
{
	if (no_es_mio(h))
		return 0;
	return VirtualQuery(d, m, n);
}
API(BOOL) ReadProcessMemory(HANDLE h, const void *de, void *a, u32 n, u32 *hechos)
{
	if (hechos)
		*hechos = 0;
	if (no_es_mio(h))
		return FALSE;
	if (n && (!de || !a || !v_hay((u32)de, n))) {
		pon_error(ERROR_PARTIAL_COPY);
		return FALSE;
	}
	memmove(a, de, n);
	if (hechos)
		*hechos = n;
	return TRUE;
}
API(BOOL) WriteProcessMemory(HANDLE h, void *a, const void *de, u32 n, u32 *hechos)
{
	if (hechos)
		*hechos = 0;
	if (no_es_mio(h))
		return FALSE;
	if (n && (!de || !a || !v_hay((u32)a, n))) {
		pon_error(ERROR_PARTIAL_COPY);
		return FALSE;
	}
	memmove(a, de, n);
	if (hechos)
		*hechos = n;
	return TRUE;
}
/* en x86 las cachés de instrucciones se ponen solas al día: no hay nada que
 * hacer, ni en el propio ni en un hijo */
API(BOOL) FlushInstructionCache(HANDLE h, const void *d, u32 n)
{
	Obj *o;
	(void)d; (void)n;
	if (!es_yo(h, &o) && (!o || o->tipo != O_PROCESO)) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	return TRUE;
}

/* ---------------------------------------------------------------------------
 *  La foto de los módulos (TH32CS_SNAPMODULE): los del propio proceso
 * ------------------------------------------------------------------------- */
#define TH32CS_SNAPMODULE 8
#define TH32CS_SNAPMODULE32 0x10
typedef struct { u32 base, tam; char nombre[32], ruta[160]; } FotoMod;
typedef struct { u32 n, sig, pid; FotoMod m[1]; } Foto;
API(HANDLE) CreateToolhelp32Snapshot(u32 fl, u32 pid)
{
	HANDLE h;
	Foto *f;
	Modulo *m;
	u32 n = 0;
	if (!(fl & (1 | 2 | 4 | TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32))) {
		pon_error(ERROR_INVALID_PARAMETER);
		return INVALID_HANDLE_VALUE;
	}
	if ((fl & (TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32)) && pid && pid != GetCurrentProcessId()) {
		/* (el espacio de otro proceso no se puede mirar) */
		pon_error(ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}
	for (m = modulos; m; m = m->sig)
		n++;
	f = m_cero(sizeof(Foto) + n * sizeof(FotoMod));
	if (!f) {
		pon_error(8);
		return INVALID_HANDLE_VALUE;
	}
	h = nuevo_obj(O_INSTANTANEA);
	if (!h) {
		m_soltar(f);
		return INVALID_HANDLE_VALUE;
	}
	f->pid = GetCurrentProcessId();
	if (fl & (TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32)) {
		/* (el .EXE primero, como Windows) */
		if (mod_exe) {
			f->m[f->n].base = mod_exe->base;
			f->m[f->n].tam = mod_exe->tam;
			copia_n(f->m[f->n].nombre, mod_exe->nombre, 32);
			copia_n(f->m[f->n].ruta, ruta_exe, 160);
			f->n++;
		}
		for (m = modulos; m; m = m->sig)
			if (m != mod_exe) {
				f->m[f->n].base = m->base;
				f->m[f->n].tam = m->tam ? m->tam : 256;
				copia_n(f->m[f->n].nombre, m->nombre, 32);
				copia_n(f->m[f->n].ruta, m->ruta, 160);
				f->n++;
			}
	}
	obj(h)->f = f;
	return h;
}
typedef struct { u32 tam, id, pid, glbl, proc; u32 base, mtam; HMODULE h; WCHAR modulo[256]; WCHAR ruta[260]; } MODULEENTRY32W;
typedef struct { u32 tam, id, pid, glbl, proc; u32 base, mtam; HMODULE h; char modulo[256]; char ruta[260]; } MODULEENTRY32;
static BOOL modulo_foto(HANDLE h, void *e, int ancho, int primero)
{
	Obj *o = obj(h);
	Foto *f;
	FotoMod *x;
	MODULEENTRY32W *w = e;
	MODULEENTRY32 *a = e;
	if (!o || o->tipo != O_INSTANTANEA) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	if (!e || w->tam < (ancho ? sizeof(MODULEENTRY32W) : sizeof(MODULEENTRY32))) {
		pon_error(ERROR_BAD_LENGTH);
		return FALSE;
	}
	f = o->f;
	if (primero)
		f->sig = 0;
	if (f->sig >= f->n) {
		pon_error(ERROR_NO_MORE_FILES);
		return FALSE;
	}
	x = &f->m[f->sig++];
	w->id = 1;
	w->pid = f->pid;
	w->glbl = w->proc = 0xFFFF;
	w->base = x->base;
	w->mtam = x->tam;
	w->h = (HMODULE)x->base;
	if (ancho) {
		a_w(w->modulo, x->nombre, 256);
		a_w(w->ruta, x->ruta, 260);
	} else {
		copia_n(a->modulo, x->nombre, 256);
		copia_n(a->ruta, x->ruta, 260);
	}
	return TRUE;
}
API(BOOL) Module32FirstW(HANDLE h, MODULEENTRY32W *e) { return modulo_foto(h, e, 1, 1); }
API(BOOL) Module32NextW(HANDLE h, MODULEENTRY32W *e) { return modulo_foto(h, e, 1, 0); }
API(BOOL) Module32First(HANDLE h, MODULEENTRY32 *e) { return modulo_foto(h, e, 0, 1); }
API(BOOL) Module32Next(HANDLE h, MODULEENTRY32 *e) { return modulo_foto(h, e, 0, 0); }
