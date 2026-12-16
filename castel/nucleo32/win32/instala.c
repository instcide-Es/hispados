/* instala.c - WIN32.BIN (INSTALA): lo que pedía el instalador de Carlos.
 *
 * El 11/12/2026 Carlos pasó por el Asistente de compatibilidad el SETUP.EXE
 * de su Half-Life: un instalador de Inno Setup 5 en Unicode (el Setup.e32,
 * hecho con Delphi 2009, junto a sus setup-0.bin y setup-1.bin). Faltaban
 * 105 funciones y dos DLL enteras. Aquí, las de KERNEL32, ADVAPI32,
 * VERSION, SHELL32, SHFOLDER y COMDLG32 (las de USER32, en unicode.c; las
 * de GDI32 y MSIMG32, en msimg32.c; MPR, en mpr.c):
 *   - las W que faltaban, sobre las A de siempre (la 1252 por dentro);
 *   - la versión de Windows: un programa en Unicode no puede correr en un
 *     Windows 98, así que a él se le dice que es un Windows XP SP3 (5.1.2600,
 *     NT); a los demás, el 98 de siempre; y, como en Windows, la variable
 *     __COMPAT_LAYER (WIN98, WIN2000, WINXPSP3...) lo cambia;
 *   - VERSION de verdad: GetFileVersionInfo lee el recurso de versión
 *     (RT_VERSION) del archivo, y VerQueryValue busca en él; las DLL de
 *     dentro de WIN32.BIN (KERNEL32, SHFOLDER...) dan una versión propia;
 *   - las tuberías con nombre: no las hay; CreateNamedPipe dice
 *     ERROR_NOT_SUPPORTED y lo demás, lo que dice Windows con lo que no es
 *     una tubería o con una que no existe;
 *   - E/S con OVERLAPPED: aquí acaba siempre al momento (GetOverlappedResult);
 *   - SHELL32: ShellExecute(Ex) con las asociaciones de Hispa (ASOCIA.TXT),
 *     SHGetFileInfo, ExtractIcon de un .EXE, las listas de identificadores
 *     (PIDL: aquí, una ruta), SHGetMalloc y SHBrowseForFolder (un cuadro
 *     propio, en español);
 *   - COMDLG32: GetOpenFileNameW y GetSaveFileNameW sobre el cuadro de
 *     siempre (comdlg32.c).
 * Sala limpia: de la documentación pública de Win32 (Wine y ReactOS, solo
 * para saber cómo se porta Windows; nada copiado).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ventanas.h"
#include "k32.h"
#include "../hispac/letra_sistema.h"    /* (0.8.29) la letra del sistema, la 43: hl_letra_sistema() */

#define API(t) t WINAPI
u32 WINAPI GetPrivateProfileStringA(const char *sec, const char *clave, const char *def, char *d, u32 cabe, const char *archivo);
BOOL WINAPI WritePrivateProfileStringA(const char *sec, const char *clave, const char *val, const char *archivo);
HANDLE WINAPI OpenMutexA(u32 a, BOOL her, const char *n);
u16 WINAPI GlobalAddAtomA(const char *n);
u16 WINAPI GlobalFindAtomA(const char *n);
u32 WINAPI GetWindowsDirectoryA(char *d, u32 n);
u32 WINAPI GetSystemDirectoryA(char *d, u32 n);
BOOL WINAPI GetDiskFreeSpaceA(const char *r, u32 *spc, u32 *bps, u32 *libres, u32 *total);
BOOL WINAPI GetComputerNameA(char *d, u32 *n);
BOOL WINAPI GetUserNameA(char *d, u32 *n);
BOOL WINAPI LookupPrivilegeValueA(const char *sis, const char *n, u32 *luid);
u32 WINAPI GetFileAttributesA(const char *n);
BOOL WINAPI SetEvent(HANDLE h);
u32 WINAPI WaitForSingleObject(HANDLE h, u32 ms);
BOOL WINAPI CloseHandle(HANDLE h);
HANDLE WINAPI CreateFileA(const char *n, u32 acceso, u32 comp, void *seg, u32 como, u32 fl, HANDLE plan);
HMODULE WINAPI LoadLibraryExA(const char *n, HANDLE f, u32 fl);
LRESULT WINAPI SendMessageA(HWND h, u32 m, WPARAM wp, LPARAM lp);
LRESULT WINAPI DefWindowProcA(HWND h, u32 m, WPARAM wp, LPARAM lp);
HWND WINAPI CreateWindowExA(u32 ex, const char *cn, const char *nombre, u32 estilo, i32 x, i32 y, i32 an, i32 al, HWND hp, HMENU hmenu, HINSTANCE inst, void *param);
BOOL WINAPI DestroyWindow(HWND h);
BOOL WINAPI ShowWindow(HWND h, i32 c);
HWND WINAPI SetFocus(HWND h);
BOOL WINAPI SetWindowTextA(HWND h, const char *t);
HWND WINAPI GetDlgItem(HWND h, i32 id);
BOOL WINAPI EnableWindow(HWND h, BOOL e);
i32 WINAPI MessageBoxA(HWND h, const char *t, const char *ti, u32 tipo);
void bucle_modal(Wnd *w, i32 *fin);
i32 WINAPI GetWindowTextA(HWND h, char *d, i32 n);
HICON WINAPI LoadIconA(HINSTANCE inst, const char *n);
BOOL WINAPI CreateDirectoryA(const char *n, void *s);
void *WINAPI CoTaskMemAlloc_(u32 n);
extern char carpeta_usuario[128];
typedef struct { HANDLE proc, hilo; u32 pid, tid; } PROCESS_INFORMATION;
BOOL WINAPI CreateProcessA(const char *app, char *linea, void *a, void *b, BOOL her, u32 fl, void *ent, const char *dir, void *si, PROCESS_INFORMATION *pi);

/* ===========================================================================
 *  La versión de Windows (GetVersion, GetVersionEx, VerifyVersionInfo)
 * ========================================================================= */
/* lo importa el programa (del .EXE)? */
static int exe_importa(const char *dll, const char *fn)
{
	/* (0.8.29, N2) con el directorio que apuntó el cargador y todo dentro
	 * de la imagen: antes, de la cabecera en memoria y sin topes */
	return mod_importa(mod_exe, dll, fn);
}
/* 0: Windows 98; 1: Windows XP SP3; 2: Windows 2000 SP4; 3: Windows 95 */
static int modo_v = -1;
static int strstr_(const char *a, const char *b)
{
	u32 l = strlen(b);
	for (; *a; a++)
		if (!strncmp(a, b, l))
			return 1;
	return 0;
}
int modo_version(void)
{
	char c[64];
	extern u32 WINAPI GetEnvironmentVariableA(const char *n, char *d, u32 cabe);
	if (modo_v >= 0)
		return modo_v;
	c[0] = 0;
	if (GetEnvironmentVariableA("__COMPAT_LAYER", c, sizeof c) && c[0]) {
		u32 k;
		for (k = 0; c[k]; k++)
			c[k] = (char)mayus(c[k]);
		if (strstr_(c, "WIN95")) modo_v = 3;
		else if (strstr_(c, "WIN98") || strstr_(c, "WIN4SP5")) modo_v = 0;
		else if (strstr_(c, "WIN2000") || strstr_(c, "NT4SP5")) modo_v = 2;
		else if (strstr_(c, "WINXP") || strstr_(c, "VISTA") || strstr_(c, "WIN7") || strstr_(c, "WIN8")) modo_v = 1;
	}
	if (modo_v < 0)
		/* un programa en Unicode no corre en el 98: será un XP */
		modo_v = exe_importa("USER32.DLL", "RegisterClassW") || exe_importa("USER32.DLL", "RegisterClassExW") ||
			 exe_importa("USER32.DLL", "CreateWindowExW") ? 1 : 0;
	traza("la versión de Windows que se dice: %s", modo_v == 1 ? "XP SP3" : modo_v == 2 ? "2000 SP4" : modo_v == 3 ? "95" : "98");
	return modo_v;
}
/* mayor, menor, compilación, plataforma, service pack (mayor, menor) y su texto */
void version_win(u32 *v, const char **csd)
{
	switch (modo_version()) {
	case 1: v[0] = 5; v[1] = 1; v[2] = 2600; v[3] = 2; v[4] = 3; v[5] = 0; *csd = "Service Pack 3"; break;
	case 2: v[0] = 5; v[1] = 0; v[2] = 2195; v[3] = 2; v[4] = 4; v[5] = 0; *csd = "Service Pack 4"; break;
	case 3: v[0] = 4; v[1] = 0; v[2] = 950; v[3] = 1; v[4] = 0; v[5] = 0; *csd = ""; break;
	default: v[0] = 4; v[1] = 10; v[2] = 1998; v[3] = 1; v[4] = 0; v[5] = 0; *csd = " A "; break;
	}
}

/* ===========================================================================
 *  KERNEL32
 * ========================================================================= */
API(WCHAR *) lstrcpynW(WCHAR *d, const WCHAR *s, i32 n)
{
	i32 k;
	if (!d || !s)
		return 0;
	if (n <= 0)
		return d;
	for (k = 0; k + 1 < n && s[k]; k++)
		d[k] = s[k];
	d[k] = 0;
	return d;
}
/* ---- los perfiles (.INI): WIN.INI es el de la carpeta de Windows ---- */
API(u32) GetProfileStringW(const WCHAR *s, const WCHAR *k, const WCHAR *d, WCHAR *b, u32 n)
{
	extern u32 WINAPI GetPrivateProfileStringW(const WCHAR *, const WCHAR *, const WCHAR *, WCHAR *, u32, const WCHAR *);
	static const WCHAR win_ini[] = { 'W', 'I', 'N', '.', 'I', 'N', 'I', 0 };
	return GetPrivateProfileStringW(s, k, d, b, n, win_ini);
}
API(u32) GetProfileIntW(const WCHAR *s, const WCHAR *k, i32 d)
{
	extern u32 WINAPI GetProfileIntA(const char *s, const char *k, i32 d);
	char *a = a_dup(s), *b = a_dup(k);
	u32 r = GetProfileIntA(a, b, d);
	m_soltar(a);
	m_soltar(b);
	return r;
}
API(BOOL) WritePrivateProfileStringW(const WCHAR *s, const WCHAR *k, const WCHAR *v, const WCHAR *f)
{
	char *a = s ? a_dup(s) : 0, *b = k ? a_dup(k) : 0, *c = v ? a_dup(v) : 0, *d = f ? a_dup(f) : 0;
	BOOL r = WritePrivateProfileStringA(a, b, c, d);
	m_soltar(a); m_soltar(b); m_soltar(c); m_soltar(d);
	return r;
}
API(BOOL) WriteProfileStringW(const WCHAR *s, const WCHAR *k, const WCHAR *v)
{
	static const WCHAR win_ini[] = { 'W', 'I', 'N', '.', 'I', 'N', 'I', 0 };
	return WritePrivateProfileStringW(s, k, v, win_ini);
}
/* ---- los objetos con nombre y los átomos ---- */
API(HANDLE) OpenMutexW(u32 a, BOOL her, const WCHAR *n)
{
	char b[260];
	if (!n) {
		pon_error(87);
		return 0;
	}
	de_w(b, n, sizeof b);
	return OpenMutexA(a, her, b);
}
static const char *atomo_a(const WCHAR *n, char *b, u32 cabe)
{
	if ((u32)n < 0x10000)
		return (const char *)n;
	de_w(b, n, cabe);
	return b;
}
API(u16) GlobalAddAtomW(const WCHAR *n) { char b[256]; return GlobalAddAtomA(atomo_a(n, b, sizeof b)); }
API(u16) GlobalFindAtomW(const WCHAR *n) { char b[256]; return GlobalFindAtomA(atomo_a(n, b, sizeof b)); }
API(u32) GlobalGetAtomNameW(u16 a, WCHAR *d, i32 n)
{
	extern u32 WINAPI GlobalGetAtomNameA(u16 a, char *d, i32 n);
	char b[256];
	u32 r;
	if (!d || n <= 0)
		return 0;
	r = GlobalGetAtomNameA(a, b, sizeof b);
	if (!r)
		return 0;
	a_w(d, b, n);
	return wlen(d);
}
/* ---- carpetas, discos y el nombre del equipo ---- */
/* lo de las A que dan la longitud (sin el 0) o, si no cabe, lo que hace falta (con el 0) */
static u32 a_w_largo(u32 r, const char *b, WCHAR *d, u32 n)
{
	u32 l = strlen(b);
	if (!r)
		return 0;
	if (!d || n <= l)
		return l + 1;
	a_w(d, b, n);
	return l;
}
API(u32) GetWindowsDirectoryW(WCHAR *d, u32 n) { char b[260]; u32 r = GetWindowsDirectoryA(b, sizeof b); return a_w_largo(r, b, d, n); }
API(u32) GetSystemWindowsDirectoryW(WCHAR *d, u32 n) { return GetWindowsDirectoryW(d, n); }
/* GetShortPathName: los nombres de Hispa ya son cortos (8.3) o se usan tal
 * cual; si no existe, ERROR_FILE_NOT_FOUND, como Windows */
API(u32) GetShortPathNameW(const WCHAR *a, WCHAR *b, u32 n)
{
	char t[300];
	u32 l;
	if (!a) {
		pon_error(87);
		return 0;
	}
	de_w(t, a, sizeof t);
	if (GetFileAttributesA(t) == 0xFFFFFFFF) {
		pon_error(2);
		return 0;
	}
	l = strlen(t);
	if (!b || n <= l)
		return l + 1;
	a_w(b, t, n);
	return l;
}
API(BOOL) GetDiskFreeSpaceW(const WCHAR *r, u32 *spc, u32 *bps, u32 *libres, u32 *total)
{
	char b[300];
	if (r)
		de_w(b, r, sizeof b);
	return GetDiskFreeSpaceA(r ? b : 0, spc, bps, libres, total);
}
/* GetComputerNameW: si no cabe, ERROR_BUFFER_OVERFLOW y lo que hace falta (con el 0) */
API(BOOL) GetComputerNameW(WCHAR *d, u32 *n)
{
	char b[64];
	u32 cabe = sizeof b, l;
	if (!n) {
		pon_error(87);
		return FALSE;
	}
	GetComputerNameA(b, &cabe);
	l = strlen(b);
	if (!d || *n <= l) {
		*n = l + 1;
		pon_error(111);
		return FALSE;
	}
	a_w(d, b, *n);
	*n = l;
	return TRUE;
}
/* ---- el idioma del hilo y los calendarios ---- */
static u32 locale_hilo = 0x0C0A;
API(BOOL) SetThreadLocale(u32 lc)
{
	/* un LCID: el idioma (10 bits de primario y 6 de sub) y el orden (4 bits) */
	if (lc == 0x400 || lc == 0x800)       /* LOCALE_USER_DEFAULT, LOCALE_SYSTEM_DEFAULT */
		lc = 0x0C0A;
	if (!(lc & 0x3FF) || (lc >> 20)) {
		pon_error(87);
		return FALSE;
	}
	locale_hilo = lc;
	return TRUE;
}
u32 locale_del_hilo(void) { return locale_hilo; }
/* lo de cada calendario (CAL_*): el gregoriano, en español */
static const char *const dias[7] = { "lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo" };
static const char *const dias_c[7] = { "lun", "mar", "mié", "jue", "vie", "sáb", "dom" };
static const char *const meses[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
static const char *const meses_c[12] = { "ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic" };
/* da los valores de ese tipo (pueden ser varios: los formatos), separados por \1 */
static int dato_calendario(u32 tipo, char *d, u32 cabe)
{
	tipo &= 0xFFFF;                        /* (sin CAL_NOUSEROVERRIDE, CAL_RETURN_NUMBER...) */
	if (tipo >= 7 && tipo <= 13) { copia_n(d, dias[tipo - 7], cabe); return 1; }
	if (tipo >= 14 && tipo <= 20) { copia_n(d, dias_c[tipo - 14], cabe); return 1; }
	if (tipo >= 21 && tipo <= 33) { copia_n(d, tipo == 33 ? "" : meses[tipo - 21], cabe); return 1; }
	if (tipo >= 34 && tipo <= 46) { copia_n(d, tipo == 46 ? "" : meses_c[tipo - 34], cabe); return 1; }
	switch (tipo) {
	case 1: copia_n(d, "1", cabe); return 1;                        /* CAL_ICALINTVALUE: gregoriano */
	case 2: copia_n(d, "Calendario gregoriano", cabe); return 1;    /* CAL_SCALNAME */
	case 3: copia_n(d, "0", cabe); return 1;                        /* CAL_IYEAROFFSETRANGE */
	case 4: copia_n(d, "d. C.", cabe); return 1;                    /* CAL_SERASTRING */
	case 5: copia_n(d, "dd/MM/yyyy\1dd/MM/yy\1d/M/yy\1dd-MM-yy\1yyyy-MM-dd", cabe); return 1;   /* CAL_SSHORTDATE */
	case 6: copia_n(d, "dddd, d' de 'MMMM' de 'yyyy\1d' de 'MMMM' de 'yyyy", cabe); return 1;  /* CAL_SLONGDATE */
	case 47: copia_n(d, "MMMM' de 'yyyy", cabe); return 1;          /* CAL_SYEARMONTH */
	case 48: copia_n(d, "2049", cabe); return 1;                    /* CAL_ITWODIGITYEARMAX */
	case 49: copia_n(d, "", cabe); return 1;                        /* CAL_SSHORTESTDAYNAME */
	}
	return 0;
}
typedef BOOL (WINAPI *CALPROC)(void *s);
typedef BOOL (WINAPI *CALPROCEX)(void *s, u32 cal);
static BOOL enum_calendario(void *f, u32 lc, u32 cal, u32 tipo, int ancho, int ex)
{
	char t[300], *p, *q;
	(void)lc;
	if (!f) {
		pon_error(87);
		return FALSE;
	}
	/* solo el gregoriano (1); ENUM_ALL_CALENDARS es 0xFFFFFFFF */
	if (cal != 1 && cal != 0xFFFFFFFFu)
		return TRUE;
	if (!dato_calendario(tipo, t, sizeof t)) {
		pon_error(1004);                    /* ERROR_INVALID_FLAGS */
		return FALSE;
	}
	for (p = t; p; p = q) {
		q = strchr(p, 1);
		if (q)
			*q++ = 0;
		if (ancho) {
			WCHAR w[200];
			a_w(w, p, 200);
			if (!(ex ? ((CALPROCEX)f)(w, 1) : ((CALPROC)f)(w)))
				break;
		} else if (!(ex ? ((CALPROCEX)f)(p, 1) : ((CALPROC)f)(p)))
			break;
	}
	return TRUE;
}
API(BOOL) EnumCalendarInfoA(void *f, u32 lc, u32 cal, u32 tipo) { return enum_calendario(f, lc, cal, tipo, 0, 0); }
API(BOOL) EnumCalendarInfoW(void *f, u32 lc, u32 cal, u32 tipo) { return enum_calendario(f, lc, cal, tipo, 1, 0); }
API(BOOL) EnumCalendarInfoExA(void *f, u32 lc, u32 cal, u32 tipo) { return enum_calendario(f, lc, cal, tipo, 0, 1); }
API(BOOL) EnumCalendarInfoExW(void *f, u32 lc, u32 cal, u32 tipo) { return enum_calendario(f, lc, cal, tipo, 1, 1); }
API(i32) GetCalendarInfoA(u32 lc, u32 cal, u32 tipo, char *d, i32 n, u32 *v)
{
	char t[300], *q;
	(void)lc;
	if (cal != 1 || !dato_calendario(tipo, t, sizeof t)) {
		pon_error(87);
		return 0;
	}
	if ((q = strchr(t, 1)))
		*q = 0;
	if ((tipo & 0x20000000) && v) {       /* CAL_RETURN_NUMBER */
		u32 x = 0, k;
		for (k = 0; t[k] >= '0' && t[k] <= '9'; k++)
			x = x * 10 + (t[k] - '0');
		*v = x;
		return 2;
	}
	if (!n)
		return strlen(t) + 1;
	if ((u32)n <= strlen(t)) {
		pon_error(122);
		return 0;
	}
	strcpy(d, t);
	return strlen(t) + 1;
}
API(i32) GetCalendarInfoW(u32 lc, u32 cal, u32 tipo, WCHAR *d, i32 n, u32 *v)
{
	char t[300];
	i32 r = GetCalendarInfoA(lc, cal, tipo, (tipo & 0x20000000) ? 0 : t, (tipo & 0x20000000) ? 0 : sizeof t, v);
	if (!r || (tipo & 0x20000000))
		return r;
	if (!n)
		return r;
	if (n < r) {
		pon_error(122);
		return 0;
	}
	a_w(d, t, n);
	return r;
}

/* ---- E/S con OVERLAPPED: aquí siempre acaba al momento ---- */
typedef struct { u32 interno, interno_alto, desp, desp_alto; HANDLE evento; } OVERLAPPED;
/* lo apunta ReadFile/WriteFile (archivos.c) al acabar: el estado y lo hecho */
void overlapped_hecho(void *ov, u32 hecho, u32 error)
{
	OVERLAPPED *o = ov;
	if (!o)
		return;
	o->interno = error ? (error == 38 ? 0xC0000011u : 0xC0000001u) : 0;   /* STATUS_END_OF_FILE, STATUS_UNSUCCESSFUL */
	o->interno_alto = hecho;
	if (o->evento && (u32)o->evento != 0xFFFFFFFF)
		SetEvent((HANDLE)((u32)o->evento & ~1u));
}
API(BOOL) GetOverlappedResult(HANDLE h, void *ov, u32 *hecho, BOOL esperar)
{
	OVERLAPPED *o = ov;
	if (!o) {
		pon_error(87);
		return FALSE;
	}
	if (o->interno == 0x103) {             /* STATUS_PENDING */
		if (!esperar) {
			pon_error(996);                /* ERROR_IO_INCOMPLETE */
			return FALSE;
		}
		WaitForSingleObject(o->evento ? (HANDLE)((u32)o->evento & ~1u) : h, 0xFFFFFFFF);
	}
	if (hecho)
		*hecho = o->interno_alto;
	if (o->interno == 0)
		return TRUE;
	pon_error(o->interno == 0xC0000011u ? 38 : o->interno == 0xC0000120u ? 995 : 31);   /* HANDLE_EOF, OPERATION_ABORTED, GEN_FAILURE */
	return FALSE;
}
API(BOOL) GetOverlappedResultEx(HANDLE h, void *ov, u32 *hecho, u32 ms, BOOL alerta) { (void)alerta; return GetOverlappedResult(h, ov, hecho, ms != 0); }
API(BOOL) CancelIo(HANDLE h) { if (!obj(h)) { pon_error(6); return FALSE; } return TRUE; }   /* (nada pendiente) */
API(BOOL) HasOverlappedIoCompleted_(void *ov) { return ov && ((OVERLAPPED *)ov)->interno != 0x103; }

/* ---- las tuberías con nombre: Hispa-Pentium no las tiene ----
 * Crear una: ERROR_NOT_SUPPORTED. Abrir o esperar una («\\.\pipe\...»):
 * no existe (ERROR_FILE_NOT_FOUND, lo que da Windows cuando no hay
 * ninguna con ese nombre). Las operaciones de tubería con un manejador que
 * no lo es: ERROR_INVALID_FUNCTION; con uno que no vale, ERROR_INVALID_HANDLE */
static BOOL no_es_tuberia(HANDLE h)
{
	pon_error(obj(h) ? 1 : 6);
	return FALSE;
}
API(HANDLE) CreateNamedPipeA(const char *n, u32 modo, u32 tipo, u32 max, u32 sal, u32 ent, u32 ms, void *seg)
{
	(void)modo; (void)tipo; (void)sal; (void)ent; (void)ms; (void)seg;
	if (!n || strnicmp_(n, "\\\\.\\pipe\\", 9) || !max || max > 255) {
		pon_error(n ? 123 : 87);           /* ERROR_INVALID_NAME */
		return INVALID_HANDLE_VALUE;
	}
	traza("CreateNamedPipe(%s): no hay tuberías con nombre", n);
	pon_error(50);                         /* ERROR_NOT_SUPPORTED */
	return INVALID_HANDLE_VALUE;
}
API(HANDLE) CreateNamedPipeW(const WCHAR *n, u32 modo, u32 tipo, u32 max, u32 sal, u32 ent, u32 ms, void *seg)
{
	char b[260];
	if (n)
		de_w(b, n, sizeof b);
	return CreateNamedPipeA(n ? b : 0, modo, tipo, max, sal, ent, ms, seg);
}
API(BOOL) ConnectNamedPipe(HANDLE h, void *ov) { (void)ov; return no_es_tuberia(h); }
API(BOOL) DisconnectNamedPipe(HANDLE h) { return no_es_tuberia(h); }
API(BOOL) SetNamedPipeHandleState(HANDLE h, u32 *modo, u32 *max, u32 *ms) { (void)modo; (void)max; (void)ms; return no_es_tuberia(h); }
API(BOOL) GetNamedPipeInfo(HANDLE h, u32 *t, u32 *s, u32 *e, u32 *m) { (void)t; (void)s; (void)e; (void)m; return no_es_tuberia(h); }
API(BOOL) GetNamedPipeHandleStateA(HANDLE h, u32 *e, u32 *i, u32 *mx, u32 *ms, char *u, u32 n) { (void)e; (void)i; (void)mx; (void)ms; (void)u; (void)n; return no_es_tuberia(h); }
API(BOOL) TransactNamedPipe(HANDLE h, void *a, u32 na, void *b, u32 nb, u32 *leidos, void *ov)
{
	(void)a; (void)na; (void)b; (void)nb; (void)ov;
	if (leidos)
		*leidos = 0;
	return no_es_tuberia(h);
}
API(BOOL) WaitNamedPipeA(const char *n, u32 ms)
{
	(void)ms;
	pon_error(n ? 2 : 87);
	return FALSE;
}
API(BOOL) WaitNamedPipeW(const WCHAR *n, u32 ms) { (void)ms; pon_error(n ? 2 : 87); return FALSE; }
API(BOOL) CallNamedPipeA(const char *n, void *a, u32 na, void *b, u32 nb, u32 *leidos, u32 ms)
{
	(void)a; (void)na; (void)b; (void)nb; (void)ms;
	if (leidos)
		*leidos = 0;
	pon_error(n ? 2 : 87);
	return FALSE;
}
API(BOOL) CallNamedPipeW(const WCHAR *n, void *a, u32 na, void *b, u32 nb, u32 *leidos, u32 ms) { return CallNamedPipeA(n ? "x" : 0, a, na, b, nb, leidos, ms); }

/* ===========================================================================
 *  ADVAPI32
 * ========================================================================= */
/* == ADVAPI32 == */
API(BOOL) LookupPrivilegeValueW(const WCHAR *sis, const WCHAR *n, u32 *luid)
{
	char b[64];
	(void)sis;
	if (!n || !luid) {
		pon_error(87);
		return FALSE;
	}
	de_w(b, n, sizeof b);
	return LookupPrivilegeValueA(0, b, luid);
}
API(BOOL) LookupPrivilegeNameW(const WCHAR *sis, const u32 *luid, WCHAR *d, u32 *n)
{
	extern BOOL WINAPI LookupPrivilegeNameA(const char *sis, const u32 *luid, char *d, u32 *n);
	char b[64];
	u32 c = sizeof b, l;
	(void)sis;
	if (!LookupPrivilegeNameA(0, luid, b, &c))
		return FALSE;
	l = strlen(b);
	if (!d || *n < l + 1) {
		*n = l + 1;
		pon_error(122);
		return FALSE;
	}
	a_w(d, b, *n);
	*n = l;
	return TRUE;
}
/* GetUserNameW: con el 0 en lo que dice; si no cabe, ERROR_INSUFFICIENT_BUFFER */
API(BOOL) GetUserNameW(WCHAR *d, u32 *n)
{
	char b[64];
	u32 c = sizeof b, l;
	if (!n) {
		pon_error(87);
		return FALSE;
	}
	GetUserNameA(b, &c);
	l = strlen(b);
	if (!d || *n < l + 1) {
		*n = l + 1;
		pon_error(122);
		return FALSE;
	}
	a_w(d, b, *n);
	*n = l + 1;
	return TRUE;
}

/* ===========================================================================
 *  VERSION: el recurso de versión de un archivo
 * ========================================================================= */
/* == VERSION == */
/* lee n octetos en la posición «en» (0 si no puede) */
static int leer_en(u32 fd, u32 en, void *d, u32 n)
{
	u32 r;
	if (ES_ERROR(sys_mover_a(fd, en)))
		return 0;
	r = sys_leer(fd, d, n);
	return !ES_ERROR(r) && r == n;
}
/* ---- los recursos de un PE del disco (sin cargarlo: nada se ejecuta) ---- */
typedef struct { u8 *sec; u32 tam, raiz, rva; } Rsrc;
static int rsrc_abre(const char *ruta, Rsrc *R, u32 *error)
{
	char r[300];
	u32 fd, pe, nsec, opt, rva_rsrc, k;
	u8 cab[264];
	memset(R, 0, sizeof *R);
	*error = 1813;                          /* ERROR_RESOURCE_TYPE_NOT_FOUND */
	a437(r, ruta, sizeof r);
	fd = sys_abrir(r, 0);
	if (ES_ERROR(fd)) {
		*error = 2;
		return 0;
	}
	if (!leer_en(fd, 0, cab, 64) || *(u16 *)cab != 0x5A4D) {
		sys_cerrar(fd);
		return 0;
	}
	pe = *(u32 *)(cab + 0x3C);
	if (pe > 0x10000 || !leer_en(fd, pe, cab, 24 + 240) || *(u32 *)cab != 0x4550) {
		sys_cerrar(fd);
		return 0;
	}
	nsec = *(u16 *)(cab + 6);
	opt = *(u16 *)(cab + 20);
	rva_rsrc = *(u16 *)(cab + 24) == 0x10B ? *(u32 *)(cab + 24 + 96 + 16) : *(u16 *)(cab + 24) == 0x20B ? *(u32 *)(cab + 24 + 112 + 16) : 0;
	if (!rva_rsrc || nsec > 96) {
		sys_cerrar(fd);
		return 0;
	}
	for (k = 0; k < nsec; k++) {
		u8 x[40];
		u32 va, vt, rt, rp;
		if (!leer_en(fd, pe + 24 + opt + 40 * k, x, 40))
			break;
		va = *(u32 *)(x + 12); vt = *(u32 *)(x + 8); rt = *(u32 *)(x + 16); rp = *(u32 *)(x + 20);
		if (rva_rsrc >= va && rva_rsrc - va < (vt > rt ? vt : rt)) {      /* (AUDITORÍA 0.8.25, B5) restando */
			if (!rt || rt > (64u << 20) || !(R->sec = m_pedir(rt)) || !leer_en(fd, rp, R->sec, rt)) {
				m_soltar(R->sec);
				R->sec = 0;
				break;
			}
			R->tam = rt;
			R->rva = va;
			R->raiz = rva_rsrc - va;
			/* (AUDITORÍA 0.8.25, B5) la raíz, dentro de lo leído (con un
			 * VirtualSize mayor que lo que hay en el archivo, se salía) */
			if (R->raiz >= R->tam) {
				m_soltar(R->sec);
				R->sec = 0;
			}
			break;
		}
	}
	sys_cerrar(fd);
	return R->sec != 0;
}
static void rsrc_cierra(Rsrc *R) { m_soltar(R->sec); R->sec = 0; }
/* en el directorio «dir», la entrada con ese número (o la «n»-ésima si por_n) */
static u32 rsrc_entrada(Rsrc *R, u32 dir, u32 id, int por_n, u32 n)
{
	u16 nn, ni;
	u32 j, e = dir + 16;
	/* (AUDITORÍA 0.8.25, B5) restando: «dir + 16» daba la vuelta (0xFFFFFFF0) */
	if (dir > R->tam || R->tam - dir < 16)
		return 0;
	nn = *(u16 *)(R->sec + dir + 12);
	ni = *(u16 *)(R->sec + dir + 14);
	for (j = 0; j < (u32)nn + ni && e + 8 * j + 8 <= R->tam; j++) {
		u32 x = *(u32 *)(R->sec + e + 8 * j), off = *(u32 *)(R->sec + e + 8 * j + 4);
		if (por_n ? j == n : (!(x & 0x80000000u) && x == id))
			return off ? off : 0xFFFFFFFF;
	}
	return 0;
}
/* el recurso (tipo, número o n-ésimo): el primer idioma; da un puntero dentro de R */
static u8 *rsrc_busca(Rsrc *R, u32 tipo, u32 id, int por_n, u32 n, u32 *tam)
{
	u32 e = rsrc_entrada(R, R->raiz, tipo, 0, 0), d, rva, t;
	if (!e || !(e & 0x80000000u))
		return 0;
	e = rsrc_entrada(R, R->raiz + (e & 0x7FFFFFFF), id, por_n, n);
	if (!e || !(e & 0x80000000u))
		return 0;
	e = rsrc_entrada(R, R->raiz + (e & 0x7FFFFFFF), 0, 1, 0);
	if (!e || (e & 0x80000000u))
		return 0;
	d = R->raiz + e;
	/* (AUDITORÍA 0.8.25, B5) restando: las sumas daban la vuelta (un tamaño
	 * de 0xFFFFFF00 pasaba y daba un puntero con ese tamaño) */
	if (d < R->raiz || d > R->tam || R->tam - d < 16)
		return 0;
	rva = *(u32 *)(R->sec + d);
	t = *(u32 *)(R->sec + d + 4);
	if (rva < R->rva || rva - R->rva > R->tam || t > R->tam - (rva - R->rva))
		return 0;
	*tam = t;
	return R->sec + rva - R->rva;
}
/* cuántos de ese tipo */
static u32 rsrc_cuantos(Rsrc *R, u32 tipo)
{
	u32 e = rsrc_entrada(R, R->raiz, tipo, 0, 0), d;
	if (!e || !(e & 0x80000000u))
		return 0;
	d = R->raiz + (e & 0x7FFFFFFF);
	if (d < R->raiz || d > R->tam || R->tam - d < 16)      /* (AUDITORÍA 0.8.25, B5) restando */
		return 0;
	return (u32)*(u16 *)(R->sec + d + 12) + *(u16 *)(R->sec + d + 14);
}
/* el recurso RT_VERSION de un PE: lo copia (m_pedir) y da su tamaño */
static u8 *version_de_pe(const char *ruta, u32 *tam, u32 *error)
{
	Rsrc R;
	u8 *v, *d = 0;
	u32 t;
	if (!rsrc_abre(ruta, &R, error))
		return 0;
	v = rsrc_busca(&R, 16, 0, 1, 0, &t);
	if (v && t >= 6 && (d = m_pedir(t))) {
		memcpy(d, v, t);
		*tam = t;
		*error = 0;
	}
	rsrc_cierra(&R);
	return d;
}
/* ---- una versión de las DLL de dentro (no están en el disco) ---- */
typedef struct { u8 *d; u32 n, cabe; } Blq;
static void b_pon(Blq *b, const void *p, u32 n)
{
	if (b->n + n > b->cabe)
		return;
	memcpy(b->d + b->n, p, n);
	b->n += n;
}
static void b_alinea(Blq *b) { while (b->n & 3) { u8 z = 0; b_pon(b, &z, 1); } }
static void b_w(Blq *b, const char *s) { u32 k; for (k = 0;; k++) { WCHAR w = a_uni((u8)s[k]); b_pon(b, &w, 2); if (!s[k]) break; } }
/* abre un nodo: wLength (se pone al cerrarlo), wValueLength, wType, la clave */
static u32 b_abre(Blq *b, const char *clave, u16 vl, u16 tipo)
{
	u32 en = b->n;
	u16 z = 0;
	b_pon(b, &z, 2);
	b_pon(b, &vl, 2);
	b_pon(b, &tipo, 2);
	b_w(b, clave);
	b_alinea(b);
	return en;
}
static void b_cierra(Blq *b, u32 en) { *(u16 *)(b->d + en) = (u16)(b->n - en); }
static void b_texto(Blq *b, const char *clave, const char *v)
{
	u32 en = b_abre(b, clave, (u16)(strlen(v) + 1), 1);
	b_w(b, v);
	b_alinea(b);
	b_cierra(b, en);
}
static const char *const de_dentro[] = { "KERNEL32.DLL", "USER32.DLL", "GDI32.DLL", "COMDLG32.DLL", "ADVAPI32.DLL", "SHELL32.DLL",
	"WSOCK32.DLL", "WS2_32.DLL", "VERSION.DLL", "WINSPOOL.DRV", "WININET.DLL", "SHLWAPI.DLL", "IMM32.DLL", "OLEAUT32.DLL",
	"IPHLPAPI.DLL", "DWMAPI.DLL", "MSIMG32.DLL", "MPR.DLL", "SHFOLDER.DLL", "RICHED20.DLL", "RICHED32.DLL", "MSFTEDIT.DLL", 0 };
static u8 *version_propia(const char *ruta, u32 *tam)
{
	const char *n = strrchr(ruta, '\\'), *desc = "Biblioteca de WIN32.BIN (Hispa-Pentium)";
	char sis[160], nom[32];
	u32 k, l, raiz, sfi, tabla, vfi, var, mayor = 5, menor = 1, comp = 2600, rev = 5512;
	Blq b;
	n = n ? n + 1 : ruta;
	copia_n(nom, n, sizeof nom);
	for (k = 0; nom[k]; k++)
		nom[k] = (char)mayus(nom[k]);
	for (k = 0; de_dentro[k] && strcmp(de_dentro[k], nom); k++)
		;
	if (!de_dentro[k])
		return 0;
	/* solo en la carpeta del sistema (o sin carpeta) */
	GetSystemDirectoryA(sis, sizeof sis);
	l = strlen(sis);
	if (n != ruta && ((u32)(n - ruta) != l + 1 || strnicmp_(ruta, sis, l)))
		return 0;
	if (!strcmp(nom, "SHFOLDER.DLL") || !strcmp(nom, "SHELL32.DLL") || !strcmp(nom, "SHLWAPI.DLL") || !strcmp(nom, "MSFTEDIT.DLL")) {
		mayor = 6; menor = 0; comp = 2900;
	}
	b.cabe = 2048;
	b.n = 0;
	b.d = m_cero(b.cabe);
	if (!b.d)
		return 0;
	raiz = b_abre(&b, "VS_VERSION_INFO", 52, 0);
	{
		u32 f[13] = { 0xFEEF04BD, 0x00010000, (mayor << 16) | menor, (comp << 16) | rev, (mayor << 16) | menor, (comp << 16) | rev,
			0x3F, 0, 0x40004, 2, 0, 0, 0 };   /* VOS_NT_WINDOWS32, VFT_DLL */
		b_pon(&b, f, 52);
	}
	b_alinea(&b);
	sfi = b_abre(&b, "StringFileInfo", 0, 1);
	tabla = b_abre(&b, "0C0A04B0", 0, 1);
	{
		char v[32];
		fmt(v, sizeof v, "%u.%u.%u.%u", mayor, menor, comp, rev);
		b_texto(&b, "CompanyName", "Hispa-DOS");
		b_texto(&b, "FileDescription", desc);
		b_texto(&b, "FileVersion", v);
		b_texto(&b, "InternalName", nom);
		b_texto(&b, "LegalCopyright", "Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.");
		b_texto(&b, "OriginalFilename", nom);
		b_texto(&b, "ProductName", "Hispa-Pentium");
		b_texto(&b, "ProductVersion", v);
	}
	b_cierra(&b, tabla);
	b_cierra(&b, sfi);
	vfi = b_abre(&b, "VarFileInfo", 0, 1);
	var = b_abre(&b, "Translation", 4, 0);
	{
		u16 t[2] = { 0x0C0A, 1200 };
		b_pon(&b, t, 4);
	}
	b_cierra(&b, var);
	b_cierra(&b, vfi);
	b_cierra(&b, raiz);
	*tam = b.n;
	return b.d;
}
static u8 *version_de(const char *ruta, u32 *tam)
{
	u32 e;
	u8 *v;
	char r[300];
	if (!ruta || !ruta[0]) {
		pon_error(87);
		return 0;
	}
	ruta_entera(ruta, r, sizeof r);
	v = version_de_pe(r, tam, &e);
	if (!v && e == 2 && (v = version_propia(r, tam)))
		e = 0;
	if (!v)
		pon_error(e);
	return v;
}
/* el tamaño: el del recurso, con sitio detrás para los textos en ANSI (VerQueryValueA) */
API(u32) GetFileVersionInfoSizeA(const char *f, u32 *h)
{
	u32 t = 0;
	u8 *v = version_de(f, &t);
	if (h)
		*h = 0;
	if (!v)
		return 0;
	m_soltar(v);
	return ((t + 3) & ~3u) * 2 + 8;
}
API(u32) GetFileVersionInfoSizeW(const WCHAR *f, u32 *h)
{
	char b[300];
	if (!f) {
		pon_error(87);
		return 0;
	}
	de_w(b, f, sizeof b);
	return GetFileVersionInfoSizeA(b, h);
}
/* (AUDITORÍA 0.8.25, M2) Los búferes que ha llenado GetFileVersionInfoA (y
 * su tamaño): VerQueryValueA pone la copia en ANSI de un texto detrás del
 * árbol solo en uno de estos y si cabe; en otro (el recurso de LockResource,
 * un bloque hecho a mano), en una copia suya (ver_copias). Antes se fiaba del
 * wLength del archivo y de lo que hubiera detrás: con un wLength de 0xFFFC,
 * escribía 64 K fuera del búfer. */
#define VER_BUFERES 16
static struct { const u8 *d; u32 n, l; } ver_bufs[VER_BUFERES];   /* (l: el largo de su raíz, por si el búfer ya es otro) */
static u32 ver_sig;
static u32 ver_tam_de(const void *d)
{
	u32 k;
	for (k = 0; k < VER_BUFERES; k++)
		if (ver_bufs[k].d == d)
			return ver_bufs[k].l == *(const u16 *)d ? ver_bufs[k].n : 0;
	return 0;
}
static void ver_apunta(const void *d, u32 n)
{
	u32 k;
	for (k = 0; k < VER_BUFERES; k++)
		if (ver_bufs[k].d == d) {
			ver_bufs[k].n = n;
			ver_bufs[k].l = *(const u16 *)d;
			return;
		}
	ver_bufs[ver_sig].d = d;
	ver_bufs[ver_sig].n = n;
	ver_bufs[ver_sig].l = *(const u16 *)d;
	ver_sig = (ver_sig + 1) % VER_BUFERES;
}
static int nodo_vale(const u8 *n, const u8 *fin, u32 *off, u32 *vb);
/* (AUDITORÍA 0.8.26) Las copias en ANSI de los textos se hacen aquí, una vez,
 * en GetFileVersionInfoA (dentro de los «n» octetos que da el programa, que
 * son suyos): detrás del árbol, la marca «FE2X» (como Windows) y cada texto
 * en la mitad de su posición. VerQueryValueA ya solo las lee (antes las
 * escribía él, y reconocía el búfer por su dirección: uno más pequeño puesto
 * en el mismo sitio con el mismo árbol hacía que escribiese detrás) */
/* (AUDITORÍA rel-0828, R2) como mucho VER_HONDO niveles: un recurso de 64 K
 * con nodos de 8 octetos uno dentro de otro daba 8191 llamadas seguidas, y
 * con la pila de 256 K de un hilo se caía el programa que miraba la versión
 * de un .EXE ajeno (el árbol de verdad tiene 4: raíz, StringFileInfo, la
 * tabla y cada texto) */
#define VER_HONDO 16
static void ver_ansi(u8 *d, u32 n, const u8 *nodo, const u8 *fin, u32 hondo)
{
	u32 tot = (*(const u16 *)d + 3) & ~3u, off, vb, k, en;
	const u8 *h, *nfin;
	if (hondo > VER_HONDO || !nodo_vale(nodo, fin, &off, &vb))
		return;
	nfin = nodo + *(const u16 *)nodo;
	if (*(const u16 *)(nodo + 4) == 1 && vb) {
		const WCHAR *w = (const WCHAR *)(nodo + off);
		en = tot + (u32)(nodo + off - d) / 2;
		for (k = 0; k < vb / 2 && en + k + 1 < n && w[k]; k++)
			d[en + k] = (u8)de_uni(w[k]);
		if (en + k < n)
			d[en + k] = 0;
	}
	/* las hijas */
	k = off + ((vb + 3) & ~3u);
	for (h = nodo + k; k + 6 <= (u32)(nfin - nodo); h = nodo + k) {
		u32 hl = *(const u16 *)h;
		if (hl < 6 || hl > (u32)(nfin - h))
			break;
		ver_ansi(d, n, h, nfin, hondo + 1);
		k += (hl + 3) & ~3u;
	}
}
/* el bloque v (t octetos, de version_de) al búfer del programa (d, n) */
static BOOL ver_copia(const u8 *v, u32 t, u32 n, void *d)
{
	u32 l, o, vb;
	/* (AUDITORÍA 0.8.25, M2) la raíz, como mucho lo leído y lo que cabe; y
	 * que valga (su clave dentro de ella): si no, como si no tuviera */
	l = t >= 6 ? *(const u16 *)v : 0;
	if (l > t)
		l = t;
	if (l > n)
		l = n;
	memset(d, 0, n);
	if (l < 6) {
		pon_error(1813);
		return FALSE;
	}
	memcpy(d, v, MIN(t, n));
	*(u16 *)d = (u16)l;                  /* (cortado: hasta donde cabe) */
	if (!nodo_vale(d, (u8 *)d + l, &o, &vb)) {
		memset(d, 0, n);
		pon_error(1813);
		return FALSE;
	}
	{
		u32 tot = (l + 3) & ~3u;
		if (tot + 4 <= n) {
			memcpy((u8 *)d + tot, "FE2X", 4);
			ver_ansi(d, n, d, (u8 *)d + l, 0);
		}
	}
	ver_apunta(d, n);
	return TRUE;
}
API(BOOL) GetFileVersionInfoA(const char *f, u32 h, u32 n, void *d)
{
	u32 t = 0;
	u8 *v;
	BOOL r;
	(void)h;
	if (!d || !n) {
		pon_error(87);
		return FALSE;
	}
	v = version_de(f, &t);
	if (!v)
		return FALSE;
	r = ver_copia(v, t, n, d);
	m_soltar(v);
	return r;
}
API(BOOL) GetFileVersionInfoW(const WCHAR *f, u32 h, u32 n, void *d)
{
	char b[300];
	if (!f) {
		pon_error(87);
		return FALSE;
	}
	de_w(b, f, sizeof b);
	return GetFileVersionInfoA(b, h, n, d);
}
API(BOOL) GetFileVersionInfoExW(u32 fl, const WCHAR *f, u32 h, u32 n, void *d) { (void)fl; return GetFileVersionInfoW(f, h, n, d); }
API(u32) GetFileVersionInfoSizeExW(u32 fl, const WCHAR *f, u32 *h) { (void)fl; return GetFileVersionInfoSizeW(f, h); }
/* (AUDITORÍA 0.8.25, M2) ¿vale el nodo n, que tiene que acabar antes de
 * «fin»? Su largo (al menos la cabecera), su clave (acaba dentro) y dónde
 * empieza su valor (off) y cuánto mide de verdad (vb, en octetos: lo que
 * dice wValueLength, como mucho hasta el final del nodo) */
static int nodo_vale(const u8 *n, const u8 *fin, u32 *off, u32 *vb)
{
	u32 disp, largo, vlen, kl;
	if (n >= fin)
		return 0;
	disp = (u32)(fin - n);
	if (disp < 6)
		return 0;
	largo = *(const u16 *)n;
	vlen = *(const u16 *)(n + 2);
	if (largo < 6 || largo > disp)
		return 0;
	for (kl = 0; 6 + 2 * kl + 2 <= largo && *(const u16 *)(n + 6 + 2 * kl); kl++)
		;
	if (6 + 2 * kl + 2 > largo)
		return 0;
	*off = (6 + 2 * (kl + 1) + 3) & ~3u;
	if (*off > largo)
		*off = largo;
	*vb = *(const u16 *)(n + 4) == 1 ? vlen * 2 : vlen;
	if (*vb > largo - *off)
		*vb = largo - *off;
	return 1;
}
/* buscar en el bloque: «\», «\VarFileInfo\Translation», «\StringFileInfo\0C0A04B0\FileVersion».
 * (AUDITORÍA 0.8.25, M2) Cada nodo, dentro del de arriba (fin): antes se
 * fiaba de los largos del archivo y leía y daba punteros fuera */
static const u8 *nodo_busca(const u8 *n, const u8 *fin, const char *camino, u32 *vl, u16 *tipo, const u8 **val)
{
	while (*camino == '\\')
		camino++;
	for (;;) {
		u32 off, vb, k;
		u16 ty;
		const u8 *h, *nfin;
		char parte[64];
		int esta = 0;
		if (!nodo_vale(n, fin, &off, &vb))
			return 0;
		ty = *(const u16 *)(n + 4);
		nfin = n + *(const u16 *)n;
		if (!*camino) {
			*vl = ty == 1 ? vb / 2 : vb;
			*tipo = ty;
			*val = n + off;
			return n;
		}
		for (k = 0; camino[k] && camino[k] != '\\' && k + 1 < sizeof parte; k++)
			parte[k] = camino[k];
		parte[k] = 0;
		camino += k;
		while (*camino == '\\')
			camino++;
		/* las hijas, tras el valor (en caracteres si es texto), dentro de este nodo */
		k = off + ((vb + 3) & ~3u);
		h = n + k;
		while (k + 6 <= (u32)(nfin - n)) {
			u32 hl = *(const u16 *)h, j, cabe;
			char hc[64];
			if (hl < 6 || hl > (u32)(nfin - h))
				break;
			cabe = (hl - 6) / 2;
			for (j = 0; j < cabe && j + 1 < sizeof hc && ((const u16 *)(h + 6))[j]; j++)
				hc[j] = (char)de_uni(((const u16 *)(h + 6))[j]);
			hc[j] = 0;
			if (!stricmp_(hc, parte)) {
				esta = 1;
				break;
			}
			k += (hl + 3) & ~3u;
			h = n + k;
		}
		if (!esta)
			return 0;
		fin = nfin;
		n = h;
	}
}
/* el final del bloque: lo que dice su raíz */
static const u8 *ver_fin(const void *b) { return (const u8 *)b + *(const u16 *)b; }
API(BOOL) VerQueryValueW(const void *b, const WCHAR *sub, void **d, u32 *n)
{
	char c[200];
	u32 vl;
	u16 ty;
	const u8 *val;
	if (!b || !sub || !d) {
		pon_error(87);
		return FALSE;
	}
	de_w(c, sub, sizeof c);
	if (!nodo_busca(b, ver_fin(b), c, &vl, &ty, &val) || (!vl && strcmp(c, "\\") && *c)) {
		*d = 0;
		if (n)
			*n = 0;
		pon_error(1813);
		return FALSE;
	}
	*d = (void *)val;
	if (n)
		*n = vl;                          /* (los textos: en caracteres, con el 0) */
	return TRUE;
}
/* (AUDITORÍA 0.8.25, M2) las copias en ANSI de los textos de un bloque que
 * no ha llenado GetFileVersionInfoA: aquí (un anillo; valen hasta que se
 * han pedido otros 8 K) */
static char ver_copias[8192];
static u32 ver_copias_n;
API(BOOL) VerQueryValueA(const void *b, const char *sub, void **d, u32 *n)
{
	u32 vl, k, tb;
	u16 ty;
	const u8 *val;
	if (!b || !sub || !d) {
		pon_error(87);
		return FALSE;
	}
	if (!nodo_busca(b, ver_fin(b), sub, &vl, &ty, &val) || (!vl && strcmp(sub, "\\") && *sub)) {
		*d = 0;
		if (n)
			*n = 0;
		pon_error(1813);
		return FALSE;
	}
	if (ty == 1) {
		/* un texto: su copia en ANSI, la que dejó GetFileVersionInfoA detrás
		 * del árbol (la mitad de su posición en el bloque), si el búfer es
		 * uno de los suyos, lleva la marca y la copia es la de este texto
		 * (solo se lee); si no, en ver_copias */
		u32 tot = (*(const u16 *)b + 3) & ~3u, en = tot + (u32)(val - (const u8 *)b) / 2;
		const WCHAR *w = (const WCHAR *)val;
		char *a = 0;
		tb = ver_tam_de(b);
		if (tb && tot + 4 <= tb && en < tb && vl < tb - en && !memcmp((const u8 *)b + tot, "FE2X", 4)) {
			const char *c = (const char *)b + en;
			for (k = 0; k < vl && w[k] && c[k] == (char)de_uni(w[k]); k++)
				;
			if ((k == vl || !w[k]) && !c[k])
				a = (char *)c;
		}
		if (a) {
			*d = a;
			if (n)
				*n = vl;
			return TRUE;
		} else {
			if (vl >= sizeof ver_copias / 2)
				vl = sizeof ver_copias / 2 - 1;
			if (ver_copias_n + vl + 1 > sizeof ver_copias)
				ver_copias_n = 0;
			a = ver_copias + ver_copias_n;
			ver_copias_n += vl + 1;
		}
		for (k = 0; k < vl && w[k]; k++)
			a[k] = (char)de_uni(w[k]);
		a[k] = 0;
		*d = a;
		if (n)
			*n = vl;
		return TRUE;
	}
	*d = (void *)val;
	if (n)
		*n = vl;
	return TRUE;
}
API(u32) VerLanguageNameA(u32 l, char *d, u32 n)
{
	const char *t = (l & 0x3FF) == 0x0A ? "Español (España)" : (l & 0x3FF) == 0x09 ? "Inglés (Estados Unidos)" : (l & 0x3FF) == 0x03 ? "Catalán" : "Idioma neutral";
	if (!d || !n)
		return strlen(t);
	copia_n(d, t, n);
	return strlen(d);
}
API(u32) VerLanguageNameW(u32 l, WCHAR *d, u32 n)
{
	char b[64];
	u32 r = VerLanguageNameA(l, b, sizeof b);
	if (!d || !n)
		return r;
	a_w(d, b, n);
	return wlen(d);
}

/* ===========================================================================
 *  SHELL32
 * ========================================================================= */
/* == SHELL32 == */
/* ---- abrir un archivo con lo que diga Hispa (ASOCIA.TXT) ---- */
static int asociado(const char *ext, char *prog, u32 cp, char *plantilla, u32 cpl)
{
	/* lo de siempre, por si no hay ASOCIA.TXT */
	static const char *const siempre = "TXT=\\BLOC.BIN|%1\nINI=\\BLOC.BIN|%1\nLOG=\\BLOC.BIN|%1\nBAT=\\BLOC.BIN|%1\nMNU=\\BLOC.BIN|%1\n"
		"PDF=\\LECTOR.BIN|%1\nBMP=\\MIRADOR.BIN|%1\nPNG=\\MIRADOR.BIN|%1\nJPG=\\MIRADOR.BIN|%1\nGIF=\\MIRADOR.BIN|%1\n"
		"MP3=\\REPRODUC.BIN|%1\nWAV=\\REPRODUC.BIN|%1\nOGG=\\REPRODUC.BIN|%1\n";
	char r[40], t[4096];
	u32 fd, n = 0, el = strlen(ext), k;
	const char *texto = siempre;
	/* (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1) el ASOCIA.TXT del SISTEMA:
	 * con la letra de la carpeta de Win32 (que puede ser la del programa,
	 * en una memoria USB) se leía el de la memoria */
	char u = hl_letra_sistema();
	fmt(r, sizeof r, "%c:\\HISPA\\ASOCIA.TXT", u);
	fd = sys_abrir(r, 0);
	if (ES_ERROR(fd)) {
		fmt(r, sizeof r, "%c:\\ASOCIA.TXT", u);
		fd = sys_abrir(r, 0);
	}
	if (!ES_ERROR(fd)) {
		n = sys_leer(fd, t, sizeof t - 1);
		sys_cerrar(fd);
		if (ES_ERROR(n))
			n = 0;
		t[n] = 0;
	}
	for (k = 0; k < 2; k++) {
		const char *p = k == 0 && n ? t : siempre;
		if (k == 1 && texto == siempre && n == 0 && k == 0)
			continue;
		while (*p) {
			if (!strnicmp_(p, ext, el) && p[el] == '=') {
				const char *q = p + el + 1, *b = strchr(q, '|');
				u32 l1, l2 = 0;
				const char *e = q;
				while (*e && *e != '\r' && *e != '\n')
					e++;
				if (!b || b > e)
					b = e;
				l1 = (u32)(b - q);
				if (l1 >= cp) l1 = cp - 1;
				memcpy(prog, q, l1);
				prog[l1] = 0;
				if (*b == '|') {
					l2 = (u32)(e - b - 1);
					if (l2 >= cpl) l2 = cpl - 1;
					memcpy(plantilla, b + 1, l2);
				}
				plantilla[l2] = 0;
				return 1;
			}
			while (*p && *p != '\n')
				p++;
			if (*p)
				p++;
		}
	}
	(void)texto;
	return 0;
}
/* el programa de Hispa: en \HISPA o en la raíz de la unidad del sistema */
static int busca_programa(const char *p, char *d, u32 cabe)
{
	char u = hl_letra_sistema();	/* (0.8.29) la del sistema (antes la de Win32, que puede ser la del programa: un BLOC.BIN de la memoria) */
	fmt(d, cabe, "%c:\\HISPA%s", u, p);
	if (GetFileAttributesA(d) != 0xFFFFFFFF)
		return 1;
	fmt(d, cabe, "%c:%s", u, p);
	return GetFileAttributesA(d) != 0xFFFFFFFF;
}
/* ShellExecute: un programa (.EXE, .COM, .BAT, .BIN) se lanza; lo demás,
 * con lo que diga ASOCIA.TXT. Da un HINSTANCE > 32 si va bien; si no, el
 * número de error (2 no está, 31 sin asociación, 8 sin memoria) */
/* (0.8.30) «esquema:...» (dos letras o más: «C:» es una unidad) */
static int es_esquema(const char *f)
{
	u32 k;
	if (!((f[0] | 32) >= 'a' && (f[0] | 32) <= 'z'))
		return 0;
	for (k = 1; f[k] && f[k] != ':'; k++) {
		char c = f[k];
		if (!((c | 32) >= 'a' && (c | 32) <= 'z') && !(c >= '0' && c <= '9') && c != '+' && c != '-' && c != '.')
			return 0;
	}
	return f[k] == ':' && k >= 2 && k < 15;
}
static u32 ejecuta(const char *op, const char *f, const char *p, const char *dir, PROCESS_INFORMATION *pi_)
{
	char r[300], l[700], ext[16], prog[160], pl[160];
	const char *e;
	PROCESS_INFORMATION pi;
	u32 at;
	if (!f || !f[0])
		return 2;
	if (op && *op && stricmp_(op, "open") && stricmp_(op, "runas") && stricmp_(op, "edit") && stricmp_(op, "explore")) {
		traza("ShellExecute: «%s» no se sabe hacer", op);
		return 31;                            /* SE_ERR_NOASSOC */
	}
	if (!strnicmp_(f, "http:", 5) || !strnicmp_(f, "https:", 6) || !strnicmp_(f, "mailto:", 7)) {
		if (!asociado(f[0] == 'm' || f[0] == 'M' ? "MAILTO" : "HTTP", prog, sizeof prog, pl, sizeof pl))
			return 31;
		copia_n(r, f, sizeof r);
		at = 0;
	} else if (es_esquema(f)) {
		/* (0.8.30, HL) «steam://run/70» y otros esquemas de URL que no son
		 * de la web: con lo que diga ASOCIA.TXT (STEAM=...); si no, no hay
		 * programa para eso (SE_ERR_NOASSOC), como un Windows sin Steam.
		 * Antes se tomaba por un archivo («steam:\run\70.EXE») */
		char esq[16];
		u32 k;
		for (k = 0; f[k] != ':' && k + 1 < sizeof esq; k++)
			esq[k] = (char)mayus((u8)f[k]);
		esq[k] = 0;
		if (!asociado(esq, prog, sizeof prog, pl, sizeof pl))
			return 31;
		copia_n(r, f, sizeof r);
		at = 0;
	} else {
		if (dir && dir[0] && f[1] != ':' && f[0] != '\\') {
			char t[300];
			fmt(t, sizeof t, "%s%s%s", dir, dir[strlen(dir) - 1] == '\\' ? "" : "\\", f);
			ruta_entera(t, r, sizeof r);
		} else
			ruta_entera(f, r, sizeof r);
		at = GetFileAttributesA(r);
		if (at == 0xFFFFFFFF) {
			/* sin carpeta: también por el PATH (CreateProcess lo busca) */
			if (!strchr(f, '\\')) {
				copia_n(r, f, sizeof r);
				at = 0;
			} else
				return 2;                   /* ERROR_FILE_NOT_FOUND */
		}
		if (at != 0xFFFFFFFF && (at & 0x10)) {
			/* una carpeta: con Mi equipo, si está */
			if (!busca_programa("\\EQUIPO.BIN", prog, sizeof prog))
				return 31;
			fmt(l, sizeof l, "\"%s\" \"%s\"", prog, r);
			memset(&pi, 0, sizeof pi);
			if (!CreateProcessA(0, l, 0, 0, 0, 0, 0, 0, 0, &pi))
				return 31;
			if (pi_) *pi_ = pi; else { CloseHandle(pi.proc); CloseHandle(pi.hilo); }
			return 42;
		}
		e = strrchr(r, '.');
		if (e && strchr(e, '\\'))
			e = 0;
		copia_n(ext, e ? e + 1 : "", sizeof ext);
		if (!stricmp_(ext, "EXE") || !stricmp_(ext, "COM") || !stricmp_(ext, "BAT") || !stricmp_(ext, "BIN") || !ext[0]) {
			fmt(l, sizeof l, "\"%s\"%s%s", r, p && p[0] ? " " : "", p ? p : "");
			memset(&pi, 0, sizeof pi);
			if (!CreateProcessA(0, l, 0, 0, 0, 0, 0, dir && dir[0] ? dir : 0, 0, &pi))
				return ultimo_error == 8 ? 8 : 2;
			if (pi_) *pi_ = pi; else { CloseHandle(pi.proc); CloseHandle(pi.hilo); }
			return 42;
		}
		if (!asociado(ext, prog, sizeof prog, pl, sizeof pl))
			return 31;
	}
	{
		/* el programa de la asociación, con %1 = el archivo */
		char pr[200], args[500];
		u32 k, o = 0;
		if (!strcmp(prog, "%1"))
			copia_n(pr, r, sizeof pr);
		else if (!busca_programa(prog, pr, sizeof pr))
			return 31;
		for (k = 0; pl[k] && o + 1 < sizeof args; k++) {
			if (pl[k] == '%' && pl[k + 1] == '1') {
				u32 j;
				for (j = 0; r[j] && o + 1 < sizeof args; j++)
					args[o++] = r[j];
				k++;
			} else
				args[o++] = pl[k];
		}
		args[o] = 0;
		fmt(l, sizeof l, "\"%s\" %s", pr, args);
		memset(&pi, 0, sizeof pi);
		if (!CreateProcessA(0, l, 0, 0, 0, 0, 0, dir && dir[0] ? dir : 0, 0, &pi))
			return 31;
		if (pi_) *pi_ = pi; else { CloseHandle(pi.proc); CloseHandle(pi.hilo); }
		return 42;
	}
}
/* (0.8.30, HL) lo mismo, con una línea en WIN32.LOG: qué ha pedido abrir el
 * programa y qué ha pasado (un juego que pide «steam://run/70» y se cierra) */
static u32 ejecuta_y_apunta(const char *op, const char *f, const char *p, const char *dir, PROCESS_INFORMATION *pi)
{
	void diag_apunta(const char *f, ...);
	u32 r = ejecuta(op, f, p, dir, pi);
	diag_apunta("ShellExecute(%s, %s%s%s): %s (%u)", op && *op ? op : "open", f ? f : "", p && *p ? " " : "", p ? p : "",
		    r > 32 ? "abierto" : r == 2 ? "no se encuentra" : r == 31 ? "no hay programa para eso" : r == 8 ? "no hay memoria" : "no se ha podido", r);
	return r;
}
API(HINSTANCE) ShellExecuteA(HWND h, const char *op, const char *f, const char *p, const char *dir, i32 v)
{
	(void)h; (void)v;
	traza("ShellExecuteA(%s, %s)", op ? op : "", f ? f : "");
	return (HINSTANCE)ejecuta_y_apunta(op, f, p, dir, 0);
}
API(HINSTANCE) ShellExecuteW(HWND h, const WCHAR *op, const WCHAR *f, const WCHAR *p, const WCHAR *dir, i32 v)
{
	char *a = op ? a_dup(op) : 0, *b = f ? a_dup(f) : 0, *c = p ? a_dup(p) : 0, *d = dir ? a_dup(dir) : 0;
	HINSTANCE r = ShellExecuteA(h, a, b, c, d, v);
	m_soltar(a); m_soltar(b); m_soltar(c); m_soltar(d);
	return r;
}
/* SHELLEXECUTEINFO: cbSize, fMask, hwnd, verbo, archivo, parámetros, carpeta, nShow, hInstApp, ..., hProcess (el 15.º) */
typedef struct { u32 tam, mask; HWND h; const void *op, *f, *p, *dir; i32 show; HINSTANCE inst; void *idl; const void *clase; HKEY k; u32 tecla; HANDLE icono; HANDLE proc; } SEI;
static BOOL sei(SEI *s, int ancho)
{
	char *a = 0, *b = 0, *c = 0, *d = 0;
	PROCESS_INFORMATION pi;
	u32 r;
	if (!s || s->tam < 60) {
		pon_error(87);
		return FALSE;
	}
	if (ancho) {
		a = s->op ? a_dup(s->op) : 0; b = s->f ? a_dup(s->f) : 0; c = s->p ? a_dup(s->p) : 0; d = s->dir ? a_dup(s->dir) : 0;
	}
	memset(&pi, 0, sizeof pi);
	/* SEE_MASK_IDLIST: el archivo es la lista (aquí, una ruta) */
	if ((s->mask & 4) && s->idl && !s->f) {
		extern BOOL WINAPI SHGetPathFromIDListA(const void *l, char *d);
		char t[300];
		if (SHGetPathFromIDListA(s->idl, t)) {
			m_soltar(b);
			b = m_pedir(strlen(t) + 1);
			strcpy(b, t);
		}
	}
	r = ejecuta_y_apunta(ancho ? a : (const char *)s->op, ancho || ((s->mask & 4) && b) ? b : (const char *)s->f, ancho ? c : (const char *)s->p,
		ancho ? d : (const char *)s->dir, &pi);
	m_soltar(a); m_soltar(b); m_soltar(c); m_soltar(d);
	s->inst = (HINSTANCE)r;
	if (r <= 32) {
		s->proc = 0;
		pon_error(r == 31 ? 1155 : r);   /* ERROR_NO_ASSOCIATION */
		return FALSE;
	}
	if (s->mask & 0x40)                  /* SEE_MASK_NOCLOSEPROCESS */
		s->proc = pi.proc;
	else if (pi.proc)
		CloseHandle(pi.proc);
	if (pi.hilo)
		CloseHandle(pi.hilo);
	return TRUE;
}
API(BOOL) ShellExecuteExA(SEI *s) { return sei(s, 0); }
API(BOOL) ShellExecuteExW(SEI *s) { return sei(s, 1); }

/* ---- las listas de identificadores (PIDL): aquí, un elemento con la ruta ----
 * [u16 tamaño][«HSP1»][la ruta en la 1252, con su 0] y un u16 0 al final.
 * La del escritorio (la raíz) es la vacía. */
static void *pidl_de(const char *ruta)
{
	u32 l = strlen(ruta) + 1, n = 2 + 4 + l;
	u8 *p = CoTaskMemAlloc_(n + 2);
	if (!p)
		return 0;
	*(u16 *)p = (u16)n;
	memcpy(p + 2, "HSP1", 4);
	memcpy(p + 6, ruta, l);
	*(u16 *)(p + n) = 0;
	return p;
}
static const char *ruta_de_pidl(const void *l)
{
	const u8 *p = l;
	if (!p || *(const u16 *)p < 7 || memcmp(p + 2, "HSP1", 4))
		return 0;
	return (const char *)(p + 6);
}
API(BOOL) SHGetPathFromIDListA(const void *l, char *d)
{
	const char *r = ruta_de_pidl(l);
	if (!d)
		return FALSE;
	d[0] = 0;
	if (!r)
		return FALSE;
	copia_n(d, r, 260);
	return TRUE;
}
API(BOOL) SHGetPathFromIDListW(const void *l, WCHAR *d)
{
	char b[260];
	if (!d)
		return FALSE;
	d[0] = 0;
	if (!SHGetPathFromIDListA(l, b))
		return FALSE;
	a_w(d, b, 260);
	return TRUE;
}
/* la carpeta especial, como lista */
API(i32) SHGetSpecialFolderLocation(HWND h, i32 csidl, void **l)
{
	extern i32 WINAPI SHGetFolderPathA(HWND h, i32 c, HANDLE t, u32 f, char *d);
	char b[260];
	i32 r;
	if (!l)
		return 0x80070057;
	*l = 0;
	if ((csidl & 0xFF) == 0) {              /* el escritorio: la raíz, vacía */
		u8 *p = CoTaskMemAlloc_(2);
		if (!p)
			return 0x8007000E;
		*(u16 *)p = 0;
		*l = p;
		return 0;
	}
	r = SHGetFolderPathA(h, csidl, 0, 0, b);
	if (r)
		return r;
	*l = pidl_de(b);
	return *l ? 0 : 0x8007000E;
}
API(i32) SHGetFolderLocation(HWND h, i32 csidl, HANDLE t, u32 r, void **l) { (void)t; (void)r; return SHGetSpecialFolderLocation(h, csidl, l); }
API(void *) SHSimpleIDListFromPath(const WCHAR *r) { char b[300]; if (!r) return 0; de_w(b, r, sizeof b); return pidl_de(b); }
API(i32) SHParseDisplayName(const WCHAR *r, void *bc, void **l, u32 q, u32 *at)
{
	char b[300];
	(void)bc; (void)q;
	if (at) *at = 0;
	if (!r || !l)
		return 0x80070057;
	de_w(b, r, sizeof b);
	if (GetFileAttributesA(b) == 0xFFFFFFFF) {
		*l = 0;
		return 0x80070002;
	}
	*l = pidl_de(b);
	return *l ? 0 : 0x8007000E;
}
API(void) ILFree(void *l) { extern void WINAPI CoTaskMemFree_(void *p); CoTaskMemFree_(l); }
API(void) SHFree(void *p) { extern void WINAPI CoTaskMemFree_(void *p); CoTaskMemFree_(p); }
API(void *) SHAlloc(u32 n) { return CoTaskMemAlloc_(n); }
API(u32) ILGetSize(const void *l)
{
	const u8 *p = l;
	u32 n = 0;
	if (!p)
		return 0;
	while (*(const u16 *)(p + n))
		n += *(const u16 *)(p + n);
	return n + 2;
}
API(void *) ILClone(const void *l)
{
	u32 n = ILGetSize(l);
	void *d;
	if (!n)
		return 0;
	d = CoTaskMemAlloc_(n);
	if (d)
		memcpy(d, l, n);
	return d;
}
API(BOOL) ILIsEqual(const void *a, const void *b) { u32 n = ILGetSize(a); return n && n == ILGetSize(b) && !memcmp(a, b, n); }

/* ---- IMalloc (SHGetMalloc): sobre la memoria de COM de siempre ---- */
typedef struct { void *vt; } Malloc;
static i32 WINAPI ma_qi(Malloc *m, const u32 *iid, void **o)
{
	/* IUnknown {00000000-...-46} e IMalloc {00000002-0000-0000-C000-000000000046} */
	if (o && iid && (iid[0] == 0 || iid[0] == 2) && iid[1] == 0 && iid[2] == 0xC0 && iid[3] == 0x46000000) {
		*o = m;
		return 0;
	}
	if (o)
		*o = 0;
	return 0x80004002;                       /* E_NOINTERFACE */
}
static u32 WINAPI ma_ref(Malloc *m) { (void)m; return 1; }
static void *WINAPI ma_alloc(Malloc *m, u32 n) { (void)m; return CoTaskMemAlloc_(n); }
static void *WINAPI ma_realloc(Malloc *m, void *p, u32 n)
{
	extern void *WINAPI CoTaskMemRealloc_(void *p, u32 n);
	(void)m;
	return CoTaskMemRealloc_(p, n);
}
static void WINAPI ma_free(Malloc *m, void *p) { extern void WINAPI CoTaskMemFree_(void *p); (void)m; CoTaskMemFree_(p); }
static u32 WINAPI ma_size(Malloc *m, void *p) { (void)m; return p ? m_tam(p) : 0xFFFFFFFF; }
static i32 WINAPI ma_did(Malloc *m, void *p) { (void)m; return p ? 1 : -1; }
static void WINAPI ma_min(Malloc *m) { (void)m; }
static void *const ma_vt[] = { ma_qi, ma_ref, ma_ref, ma_alloc, ma_realloc, ma_free, ma_size, ma_did, ma_min };
static Malloc el_malloc = { (void *)ma_vt };
API(i32) SHGetMalloc(void **m)
{
	if (!m)
		return 0x80070057;
	*m = &el_malloc;
	return 0;
}

/* ---- (REPACK) IShellFolder (SHGetDesktopFolder, el de ISDone.dll): una
 * carpeta, con su ruta («» la del escritorio, la raíz); sus elementos, las
 * listas de aquí (una ruta entera). Lo que no se puede sin el Explorador
 * (EnumObjects, la vista, los menús), E_NOTIMPL ---- */
typedef struct { void *vt; u32 refs; char ruta[260]; } Carpeta;
static const void *const ca_vt[];
static Carpeta *carpeta_nueva(const char *ruta)
{
	Carpeta *c = m_cero(sizeof *c);
	if (!c)
		return 0;
	c->vt = (void *)ca_vt;
	c->refs = 1;
	copia_n(c->ruta, ruta, sizeof c->ruta);
	return c;
}
/* la ruta entera de un elemento relativo a la carpeta «c» (las listas de
 * aquí llevan ya la ruta entera; la vacía es la propia carpeta) */
static int ruta_en(Carpeta *c, const void *l, char *d)
{
	const char *r = l ? ruta_de_pidl(l) : 0;
	if (r) {
		copia_n(d, r, 260);
		return 1;
	}
	if (l && *(const u16 *)l == 0 && c->ruta[0]) {
		copia_n(d, c->ruta, 260);
		return 1;
	}
	return 0;
}
static i32 WINAPI ca_qi(Carpeta *c, const u32 *iid, void **o)
{
	/* IUnknown y IShellFolder {000214E6-0000-0000-C000-000000000046} */
	if (o && iid && (iid[0] == 0 || iid[0] == 0x000214E6) && iid[1] == 0 && iid[2] == 0xC0 && iid[3] == 0x46000000) {
		c->refs++;
		*o = c;
		return 0;
	}
	if (o)
		*o = 0;
	return 0x80004002;
}
static u32 WINAPI ca_addref(Carpeta *c) { return ++c->refs; }
static u32 WINAPI ca_release(Carpeta *c)
{
	u32 r = --c->refs;
	if (!r)
		m_soltar(c);
	return r;
}
static i32 WINAPI ca_parse(Carpeta *c, HWND h, void *bc, const WCHAR *n, u32 *comidos, void **l, u32 *at)
{
	char b[300], t[300];
	u32 a;
	(void)h; (void)bc;
	if (!n || !l)
		return 0x80070057;
	*l = 0;
	de_w(b, n, sizeof b);
	if (c->ruta[0] && !strchr(b, ':') && b[0] != '\\')
		fmt(t, sizeof t, "%s%s%s", c->ruta, c->ruta[strlen(c->ruta) - 1] == '\\' ? "" : "\\", b);
	else
		copia_n(t, b, sizeof t);
	a = GetFileAttributesA(t);
	if (a == 0xFFFFFFFF)
		return 0x80070002;                   /* HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) */
	if (comidos) {
		u32 k;
		for (k = 0; n[k]; k++)
			;
		*comidos = k;
	}
	if (at)
		*at &= 0x40000000 | 0x20000000 | (a & 0x10 ? 0x80000000u : 0);   /* SFGAO_FILESYSTEM, FOLDER, FILESYSANCESTOR... */
	*l = pidl_de(t);
	return *l ? 0 : 0x8007000E;
}
static i32 WINAPI ca_enum(Carpeta *c, HWND h, u32 f, void **e) { (void)c; (void)h; (void)f; if (e) *e = 0; return 0x80004001; }
static i32 WINAPI ca_bind(Carpeta *c, const void *l, void *bc, const u32 *iid, void **o)
{
	char r[260];
	Carpeta *n;
	i32 v;
	(void)bc;
	if (!o)
		return 0x80070057;
	*o = 0;
	if (!ruta_en(c, l, r) || GetFileAttributesA(r) == 0xFFFFFFFF || !(GetFileAttributesA(r) & 0x10))
		return 0x80070057;
	n = carpeta_nueva(r);
	if (!n)
		return 0x8007000E;
	v = ca_qi(n, iid, o);
	ca_release(n);
	return v;
}
static i32 WINAPI ca_bind2(Carpeta *c, const void *l, void *bc, const u32 *iid, void **o) { (void)c; (void)l; (void)bc; (void)iid; if (o) *o = 0; return 0x80004001; }
static i32 WINAPI ca_compare(Carpeta *c, u32 lp, const void *a, const void *b)
{
	char x[260], y[260];
	int r;
	(void)lp;
	if (!ruta_en(c, a, x))
		x[0] = 0;
	if (!ruta_en(c, b, y))
		y[0] = 0;
	r = stricmp_(x, y);
	return r < 0 ? 0xFFFF : r > 0 ? 1 : 0;   /* (en la parte baja: -1, 0, 1) */
}
static i32 WINAPI ca_vista(Carpeta *c, HWND h, const u32 *iid, void **o) { (void)c; (void)h; (void)iid; if (o) *o = 0; return 0x80004001; }
static i32 WINAPI ca_atributos(Carpeta *c, u32 n, const void **l, u32 *at)
{
	u32 k, todas = 0xFFFFFFFF;
	if (!at)
		return 0x80070057;
	for (k = 0; k < n; k++) {
		char r[260];
		u32 a, e;
		if (!l || !ruta_en(c, l[k], r) || (a = GetFileAttributesA(r)) == 0xFFFFFFFF)
			return 0x80070057;
		e = 0x40000000 | 0x10 | 0x20 | 0x10000000;     /* SFGAO_FILESYSTEM, CANRENAME, CANDELETE, FILESYSANCESTOR */
		if (a & 0x10)
			e |= 0x20000000 | 0x80000000u;             /* SFGAO_FOLDER, HASSUBFOLDER */
		else
			e = (e & ~0x10000000u) | 0x00400000;       /* SFGAO_STREAM */
		if (a & 1)
			e |= 0x00040000;                           /* SFGAO_READONLY */
		todas &= e;
	}
	*at &= todas;
	return 0;
}
static i32 WINAPI ca_ui(Carpeta *c, HWND h, u32 n, const void **l, const u32 *iid, u32 *r, void **o) { (void)c; (void)h; (void)n; (void)l; (void)iid; (void)r; if (o) *o = 0; return 0x80004001; }
/* STRRET: uType (STRRET_WSTR 0, STRRET_CSTR 2) y la unión de 260 */
static i32 WINAPI ca_nombre(Carpeta *c, const void *l, u32 fl, u32 *st)
{
	char r[260];
	const char *n;
	WCHAR *w;
	if (!st)
		return 0x80070057;
	if (!ruta_en(c, l, r)) {
		if (!l || *(const u16 *)l)
			return 0x80070057;
		copia_n(r, "Escritorio", sizeof r);          /* (el escritorio, la raíz) */
	}
	n = r;
	if ((fl & 0x8000) == 0 && (fl & 1)) {               /* SHGDN_INFOLDER sin FORPARSING: solo el nombre */
		const char *p = strrchr(r, '\\');
		if (p && p[1])
			n = p + 1;
	}
	w = CoTaskMemAlloc_((strlen(n) + 1) * 2);
	if (!w)
		return 0x8007000E;
	a_w(w, n, strlen(n) + 1);
	st[0] = 0;
	st[1] = (u32)w;
	return 0;
}
static i32 WINAPI ca_ponnombre(Carpeta *c, HWND h, const void *l, const WCHAR *n, u32 fl, void **o) { (void)c; (void)h; (void)l; (void)n; (void)fl; if (o) *o = 0; return 0x80004001; }
static const void *const ca_vt[] = { ca_qi, ca_addref, ca_release, ca_parse, ca_enum, ca_bind, ca_bind2, ca_compare, ca_vista, ca_atributos, ca_ui, ca_nombre, ca_ponnombre };
API(i32) SHGetDesktopFolder(void **o)
{
	if (!o)
		return 0x80070057;
	*o = carpeta_nueva("");
	return *o ? 0 : 0x8007000E;
}
/* (REPACK) lo que se sabe de un elemento: SHGDFIL_FINDDATA (1, el
 * WIN32_FIND_DATA de FindFirstFile) y SHGDFIL_DESCRIPTIONID (3: archivo o
 * carpeta); SHGDFIL_NETRESOURCE (2), no (no hay red de Windows) */
static i32 datos_de_lista(void *sf, const void *l, i32 que, void *d, i32 n, int ancho)
{
	extern HANDLE WINAPI FindFirstFileA(const char *r, void *d);
	extern HANDLE WINAPI FindFirstFileW(const WCHAR *r, void *d);
	extern BOOL WINAPI FindClose(HANDLE h);
	Carpeta *c = sf;
	char r[260];
	u32 a;
	if (!d || !l || !c || c->vt != (void *)ca_vt || !ruta_en(c, l, r))
		return 0x80070057;
	a = GetFileAttributesA(r);
	if (a == 0xFFFFFFFF)
		return 0x80070002;
	if (que == 1) {
		HANDLE h;
		if (n < (ancho ? 592 : 320))
			return 0x80070057;
		if (ancho) {
			WCHAR w[260];
			a_w(w, r, 260);
			h = FindFirstFileW(w, d);
		} else
			h = FindFirstFileA(r, d);
		if (h == INVALID_HANDLE_VALUE)
			return 0x80004005;                  /* E_FAIL */
		FindClose(h);
		return 0;
	}
	if (que == 3) {
		if (n < 20)
			return 0x80070057;
		memset(d, 0, 20);
		*(u32 *)d = a & 0x10 ? 3 : 2;          /* SHDID_FS_DIRECTORY, SHDID_FS_FILE */
		return 0;
	}
	return 0x80004001;
}
API(i32) SHGetDataFromIDListA(void *sf, const void *l, i32 que, void *d, i32 n) { return datos_de_lista(sf, l, que, d, n, 0); }
API(i32) SHGetDataFromIDListW(void *sf, const void *l, i32 que, void *d, i32 n) { return datos_de_lista(sf, l, que, d, n, 1); }
/* la memoria de COM: la de OLE32.DLL si se puede (la misma que libera el
 * programa con CoTaskMemFree), y si no, la del montón */
static void *(WINAPI *co_alloc)(u32);
static void *(WINAPI *co_realloc)(void *, u32);
static void (WINAPI *co_free)(void *);
static void co_prepara(void)
{
	static int hecho;
	extern void *WINAPI GetProcAddress(HMODULE h, const char *n);
	extern HMODULE WINAPI LoadLibraryA(const char *n);
	HMODULE o;
	if (hecho)
		return;
	hecho = 1;
	o = LoadLibraryA("OLE32.DLL");
	if (o) {
		co_alloc = GetProcAddress(o, "CoTaskMemAlloc");
		co_realloc = GetProcAddress(o, "CoTaskMemRealloc");
		co_free = GetProcAddress(o, "CoTaskMemFree");
	}
}
void *WINAPI CoTaskMemAlloc_(u32 n) { co_prepara(); return co_alloc ? co_alloc(n) : m_pedir(n ? n : 1); }
void *WINAPI CoTaskMemRealloc_(void *p, u32 n) { co_prepara(); return co_realloc ? co_realloc(p, n) : m_cambiar(p, n); }
void WINAPI CoTaskMemFree_(void *p) { co_prepara(); if (co_free) co_free(p); else m_soltar(p); }

/* ---- SHGetFileInfo ---- */
/* SHFILEINFOA: hIcon, iIcon, dwAttributes, szDisplayName[260], szTypeName[80] */
typedef struct { HICON ic; i32 i; u32 at; char nombre[260]; char tipo[80]; } SFIA;
typedef struct { HICON ic; i32 i; u32 at; WCHAR nombre[260]; WCHAR tipo[80]; } SFIW;
static u32 info_archivo(const char *ruta, u32 at_dado, SFIA *s, u32 fl)
{
	u32 at;
	const char *nom, *e;
	char r[300];
	if (fl & 8) {                            /* SHGFI_PIDL */
		const char *p = ruta_de_pidl(ruta);
		if (!p)
			return 0;
		ruta = p;
	}
	copia_n(r, ruta, sizeof r);
	if (fl & 0x10)                           /* SHGFI_USEFILEATTRIBUTES: no se mira el disco */
		at = at_dado;
	else {
		at = GetFileAttributesA(r);
		if (at == 0xFFFFFFFF)
			return 0;
	}
	nom = strrchr(r, '\\');
	nom = nom && nom[1] ? nom + 1 : r;
	e = strrchr(nom, '.');
	if (fl & 0x200)                          /* SHGFI_DISPLAYNAME */
		copia_n(s->nombre, nom, sizeof s->nombre);
	if (fl & 0x400) {                        /* SHGFI_TYPENAME */
		if (at & 0x10)
			copia_n(s->tipo, strlen(r) <= 3 ? "Disco local" : "Carpeta de archivos", sizeof s->tipo);
		else if (e && (!stricmp_(e, ".EXE") || !stricmp_(e, ".COM")))
			copia_n(s->tipo, "Aplicación", sizeof s->tipo);
		else if (e && !stricmp_(e, ".DLL"))
			copia_n(s->tipo, "Extensión de la aplicación", sizeof s->tipo);
		else if (e && !stricmp_(e, ".TXT"))
			copia_n(s->tipo, "Documento de texto", sizeof s->tipo);
		else if (e && e[1]) {
			char x[16];
			u32 k;
			copia_n(x, e + 1, sizeof x);
			for (k = 0; x[k]; k++)
				x[k] = (char)mayus(x[k]);
			fmt(s->tipo, sizeof s->tipo, "Archivo %s", x);
		} else
			copia_n(s->tipo, "Archivo", sizeof s->tipo);
	}
	if (fl & 0x800)                          /* SHGFI_ATTRIBUTES: los SFGAO_ */
		s->at = (at & 0x10 ? 0x20000000u | 0x80000000u : 0x40000000u) | 0x00000004 | 0x00000010 | 0x00000020;   /* FOLDER|HASSUBFOLDER o FILESYSTEM; CANCOPY, CANRENAME, CANDELETE */
	if (fl & 0x100) {                        /* SHGFI_ICON: el del programa, o uno de los del sistema */
		extern HICON WINAPI ExtractIconA(HINSTANCE i, const char *f, u32 n);
		HICON ic = 0;
		if (!(at & 0x10) && e && !stricmp_(e, ".EXE"))
			ic = ExtractIconA(0, r, 0);
		if (!ic || (u32)ic == 1)
			ic = LoadIconA(0, (const char *)(at & 0x10 ? 32516 : 32512));   /* IDI_INFORMATION (carpeta) o IDI_APPLICATION */
		s->ic = ic;
		s->i = at & 0x10 ? 3 : 2;
	}
	if (fl & 0x4000)                         /* SHGFI_SYSICONINDEX: no hay lista del sistema */
		return 0;
	return 1;
}
API(u32) SHGetFileInfoA(const char *p, u32 at, void *i, u32 n, u32 f)
{
	SFIA s;
	u32 r;
	memset(&s, 0, sizeof s);
	if (!p)
		return 0;
	r = info_archivo(p, at, &s, f);
	if (i && n >= sizeof s && r)
		memcpy(i, &s, sizeof s);
	return r;
}
API(u32) SHGetFileInfoW(const WCHAR *p, u32 at, void *i, u32 n, u32 f)
{
	SFIA s;
	SFIW *w = i;
	char b[300];
	u32 r;
	memset(&s, 0, sizeof s);
	if (!p)
		return 0;
	if (f & 8)
		r = info_archivo((const char *)p, at, &s, f);
	else {
		de_w(b, p, sizeof b);
		r = info_archivo(b, at, &s, f);
	}
	if (w && n >= sizeof *w && r) {
		w->ic = s.ic;
		w->i = s.i;
		w->at = s.at;
		a_w(w->nombre, s.nombre, 260);
		a_w(w->tipo, s.tipo, 80);
	}
	return r;
}
/* ---- ExtractIcon: el icono número n de un .EXE o .DLL (n = -1: cuántos
 * hay), de sus recursos en el disco (sin cargarlo); un .ICO, su primero ---- */
API(HICON) ExtractIconA(HINSTANCE i, const char *f, u32 n)
{
	extern HICON WINAPI CreateIconFromResourceEx(const u8 *p, u32 tam, BOOL icono_, u32 v, i32 an, i32 al, u32 fl);
	extern HICON WINAPI LookupIconIdFromDirectory(const u8 *p, BOOL icono_);
	Rsrc R;
	u32 at, e, t, tg;
	u8 *g, *ic;
	HICON h = 0;
	const char *x;
	(void)i;
	if (!f)
		return 0;
	at = GetFileAttributesA(f);
	if (at == 0xFFFFFFFF || (at & 0x10))
		return 0;
	x = strrchr(f, '.');
	if (!x || (stricmp_(x, ".EXE") && stricmp_(x, ".DLL") && stricmp_(x, ".ICO") && stricmp_(x, ".CPL") && stricmp_(x, ".SCR")))
		return (HICON)1;                     /* (no es un ejecutable ni un icono) */
	if (!stricmp_(x, ".ICO")) {
		/* un .ICO: el directorio y la imagen del primero */
		char r[300];
		u32 fd, tam;
		u8 *b;
		if (n == 0xFFFFFFFF)
			return (HICON)1;
		if (n)
			return 0;
		a437(r, f, sizeof r);
		fd = sys_abrir(r, 0);
		if (ES_ERROR(fd))
			return 0;
		tam = sys_largo(fd);
		b = tam > 22 && tam < (1u << 20) ? m_pedir(tam) : 0;
		if (b && leer_en(fd, 0, b, tam) && *(u16 *)(b + 2) == 1) {
			u32 bt = *(u32 *)(b + 6 + 8), bo = *(u32 *)(b + 6 + 12);
			if (bo <= tam && bt <= tam - bo)      /* (AUDITORÍA 0.8.25, B5) restando: «bo + bt» daba la vuelta */
				h = CreateIconFromResourceEx(b + bo, bt, TRUE, 0x30000, 32, 32, 0);
		}
		m_soltar(b);
		sys_cerrar(fd);
		return h;
	}
	if (!rsrc_abre(f, &R, &e))
		return n == 0xFFFFFFFF ? 0 : (HICON)1;
	if (n == 0xFFFFFFFF) {
		h = (HICON)rsrc_cuantos(&R, 14);     /* RT_GROUP_ICON */
		rsrc_cierra(&R);
		return h;
	}
	g = rsrc_busca(&R, 14, 0, 1, n, &tg);
	if (g && tg >= 6 + 14) {
		u32 id = (u32)LookupIconIdFromDirectory(g, TRUE);
		ic = rsrc_busca(&R, 3, id, 0, 0, &t);  /* RT_ICON */
		if (ic)
			h = CreateIconFromResourceEx(ic, t, TRUE, 0x30000, 32, 32, 0);
	}
	rsrc_cierra(&R);
	return h;
}
API(HICON) ExtractIconW(HINSTANCE i, const WCHAR *f, u32 n)
{
	char b[300];
	if (!f)
		return 0;
	de_w(b, f, sizeof b);
	return ExtractIconA(i, b, n);
}
API(u32) ExtractIconExA(const char *f, i32 n, HICON *gr, HICON *pq, u32 cuantos)
{
	u32 k, hechos = 0;
	if (n == -1)
		return (u32)ExtractIconA(0, f, 0xFFFFFFFF);
	for (k = 0; k < cuantos; k++) {
		HICON ic = ExtractIconA(0, f, n + k);
		if (!ic || (u32)ic == 1)
			break;
		if (gr) gr[k] = ic;
		if (pq) pq[k] = ic;
		hechos++;
	}
	return hechos;
}
API(u32) ExtractIconExW(const WCHAR *f, i32 n, HICON *gr, HICON *pq, u32 cuantos)
{
	char b[300];
	if (!f)
		return 0;
	de_w(b, f, sizeof b);
	return ExtractIconExA(b, n, gr, pq, cuantos);
}

/* ---- SHBrowseForFolder: un cuadro propio para elegir carpeta ---- */
/* BROWSEINFOA: el dueño, la raíz, pszDisplayName, el título, las banderas, el aviso, lParam, iImage */
typedef struct { HWND dueno; const void *raiz; void *nombre; const void *titulo; u32 fl; void *f; LPARAM lp; i32 im; } BI;
typedef i32 (WINAPI *BFFCB)(HWND, u32, LPARAM, LPARAM);
#define ID_C_LISTA 1201
#define ID_C_RUTA 1202
#define ID_C_TEXTO 1203
typedef struct { BI *bi; int ancho; char carpeta[260]; i32 fin, res; } Elige;
static Elige *elige;
static void c_llenar(HWND h)
{
	char t[300];
	HWND l = GetDlgItem(h, ID_C_LISTA);
	u32 n = strlen(elige->carpeta);
	SendMessageA(l, 0x184, 0, 0);                         /* LB_RESETCONTENT */
	fmt(t, sizeof t, "%s%s*.*", elige->carpeta, n && elige->carpeta[n - 1] == '\\' ? "" : "\\");
	SendMessageA(l, 0x18D, 0x8010, (LPARAM)t);            /* LB_DIR: las carpetas */
	SendMessageA(l, 0x18D, 0xC000, (LPARAM)"");           /* y las unidades */
	SetWindowTextA(GetDlgItem(h, ID_C_RUTA), elige->carpeta);
	if (elige->bi->f)
		((BFFCB)elige->bi->f)(h, 2, (LPARAM)pidl_de(elige->carpeta), elige->bi->lp);   /* BFFM_SELCHANGED */
}
static void c_entrar(HWND h, const char *n)
{
	char t[300];
	u32 l = strlen(n);
	if (n[0] == '[' && n[1] == '-') {
		fmt(elige->carpeta, sizeof elige->carpeta, "%c:\\", mayus(n[2]));
	} else if (n[0] == '[') {
		char nom[260];
		copia_n(nom, n + 1, sizeof nom);
		if (l >= 2)
			nom[l - 2] = 0;
		if (!strcmp(nom, "..")) {
			char *b = strrchr(elige->carpeta, '\\');
			if (b && b > elige->carpeta + 2)
				*b = 0;
			else if (b)
				b[1] = 0;
		} else {
			fmt(t, sizeof t, "%s%s%s", elige->carpeta, elige->carpeta[strlen(elige->carpeta) - 1] == '\\' ? "" : "\\", nom);
			copia_n(elige->carpeta, t, sizeof elige->carpeta);
		}
	}
	c_llenar(h);
}
static LRESULT WINAPI proc_elige(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	switch (m) {
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case 1: {
			char t[300];
			GetWindowTextA(GetDlgItem(h, ID_C_RUTA), t, sizeof t);
			if (t[0]) {
				char r[300];
				u32 at;
				ruta_entera(t, r, sizeof r);
				at = GetFileAttributesA(r);
				if (at == 0xFFFFFFFF || !(at & 0x10)) {
					if (elige->bi->fl & 0x20) {      /* BIF_EDITBOX/NEWDIALOGSTYLE: crearla */
						if (!CreateDirectoryA(r, 0)) {
							MessageBoxA(h, "No se puede crear esa carpeta.", "Buscar carpeta", 0x30);
							return 0;
						}
					} else {
						MessageBoxA(h, "Esa carpeta no existe.", "Buscar carpeta", 0x30);
						return 0;
					}
				}
				copia_n(elige->carpeta, r, sizeof elige->carpeta);
			}
			elige->res = 1;
			elige->fin = 1;
			return 0;
		}
		case 2:
			elige->res = 0;
			elige->fin = 1;
			return 0;
		case ID_C_LISTA:
			if (HIWORD(wp) == 2 || HIWORD(wp) == 1) {          /* LBN_DBLCLK, LBN_SELCHANGE */
				char t[280];
				i32 k = SendMessageA((HWND)lp, 0x188, 0, 0);
				if (k < 0)
					return 0;
				SendMessageA((HWND)lp, 0x189, k, (LPARAM)t);
				if (HIWORD(wp) == 2)
					c_entrar(h, t);
			}
			return 0;
		}
		return 0;
	case WM_CLOSE:
		elige->res = 0;
		elige->fin = 1;
		return 0;
	/* lo que le manda el programa desde su aviso */
	case 0x466: case 0x467: {                /* BFFM_SETSELECTIONA / W */
		char t[300];
		const char *r = 0;
		if (!lp)
			return 0;
		if (wp) {
			if (m == 0x467) {
				de_w(t, (const WCHAR *)lp, sizeof t);
				r = t;
			} else
				r = (const char *)lp;
		} else
			r = ruta_de_pidl((const void *)lp);
		if (r && GetFileAttributesA(r) != 0xFFFFFFFF) {
			ruta_entera(r, elige->carpeta, sizeof elige->carpeta);
			c_llenar(h);
		}
		return 0;
	}
	case 0x464: case 0x468: {                /* BFFM_SETSTATUSTEXTA / W */
		char t[300];
		if (m == 0x468 && lp)
			de_w(t, (const WCHAR *)lp, sizeof t);
		else
			copia_n(t, lp ? (const char *)lp : "", sizeof t);
		SetWindowTextA(GetDlgItem(h, ID_C_TEXTO), t);
		return 0;
	}
	case 0x465:                               /* BFFM_ENABLEOK */
		EnableWindow(GetDlgItem(h, 1), lp != 0);
		return 0;
	}
	return DefWindowProcA(h, m, wp, lp);
}
static void *elegir_carpeta(BI *bi, int ancho)
{
	Elige e;
	HWND h, l;
	Wnd *w, *dueno;
	i32 an = 420, al = 380;
	RECT v = { 0, 0, an, al };
	char titulo[300];
	if (!bi)
		return 0;
	dueno = bi->dueno ? raiz_de(wnd(bi->dueno)) : 0;
	prepara_user();
	memset(&e, 0, sizeof e);
	e.bi = bi;
	e.ancho = ancho;
	{
		extern u32 WINAPI GetCurrentDirectoryA(u32 n, char *d);
		GetCurrentDirectoryA(sizeof e.carpeta, e.carpeta);
	}
	if (bi->raiz && ruta_de_pidl(bi->raiz))
		copia_n(e.carpeta, ruta_de_pidl(bi->raiz), sizeof e.carpeta);
	titulo[0] = 0;
	if (bi->titulo) {
		if (ancho)
			de_w(titulo, bi->titulo, sizeof titulo);
		else
			copia_n(titulo, bi->titulo, sizeof titulo);
	}
	elige = &e;
	AdjustWindowRectEx_(&v);
	h = CreateWindowExA(WS_EX_DLGMODALFRAME, "#32770", "Buscar carpeta", WS_POPUP | WS_CAPTION | WS_SYSMENU,
		(pantalla_an - (v.right - v.left)) / 2, (pantalla_al - 36 - (v.bottom - v.top)) / 2, v.right - v.left, v.bottom - v.top,
		(HWND)dueno, 0, 0, 0);
	w = wnd(h);
	if (!w) {
		elige = 0;
		return 0;
	}
	w->proc = proc_elige;
	w->es_dialogo = 1;
	CreateWindowExA(0, "STATIC", titulo[0] ? titulo : "Elija una carpeta:", WS_CHILD | WS_VISIBLE, 12, 10, an - 24, 36, h, (HMENU)0xFFFF, 0, 0);
	CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, 12, 48, an - 24, 18, h, (HMENU)ID_C_TEXTO, 0, 0);
	l = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | 1 | 2, 12, 70, an - 24, 214, h, (HMENU)ID_C_LISTA, 0, 0);
	CreateWindowExA(0, "STATIC", "&Carpeta:", WS_CHILD | WS_VISIBLE, 12, 296, 72, 18, h, (HMENU)0xFFFF, 0, 0);
	CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | 0x80, 88, 292, an - 100, 24, h, (HMENU)ID_C_RUTA, 0, 0);
	CreateWindowExA(0, "BUTTON", "Aceptar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | 1, an - 212, al - 40, 96, 28, h, (HMENU)1, 0, 0);
	CreateWindowExA(0, "BUTTON", "Cancelar", WS_CHILD | WS_VISIBLE | WS_TABSTOP, an - 108, al - 40, 96, 28, h, (HMENU)2, 0, 0);
	c_llenar(h);
	w->dlg_foco = wnd(l);
	if (dueno)
		dueno->modal++;
	ShowWindow(h, 5);
	SetFocus(l);
	if (bi->f)
		((BFFCB)bi->f)(h, 1, 0, bi->lp);      /* BFFM_INITIALIZED */
	bucle_modal(w, &e.fin);
	if (dueno && wnd((HWND)dueno))
		dueno->modal--;
	if (wnd(h))
		DestroyWindow(h);
	elige = 0;
	if (!e.res)
		return 0;
	if (bi->nombre) {
		const char *n = strrchr(e.carpeta, '\\');
		n = n && n[1] ? n + 1 : e.carpeta;
		if (ancho)
			a_w(bi->nombre, n, 260);
		else
			copia_n(bi->nombre, n, 260);
	}
	return pidl_de(e.carpeta);
}
API(void *) SHBrowseForFolderA(void *b) { return elegir_carpeta(b, 0); }
API(void *) SHBrowseForFolderW(void *b) { return elegir_carpeta(b, 1); }

/* ===========================================================================
 *  SHFOLDER: las mismas de SHELL32 (Inno Setup la busca en la carpeta del
 *  sistema, con su versión: version_propia)
 * ========================================================================= */
/* == SHFOLDER == */
/* EXPORTA SHGetFolderPathA=SHGetFolderPathA */
/* EXPORTA SHGetFolderPathW=SHGetFolderPathW */

/* ===========================================================================
 *  COMDLG32: abrir y guardar en W, sobre el cuadro de siempre
 * ========================================================================= */
/* == COMDLG32 == */
typedef struct {
	u32 tam;
	HWND dueno;
	HINSTANCE inst;
	const void *filtro;
	void *filtro_prop;
	u32 max_prop, indice;
	void *archivo;
	u32 max_archivo;
	void *titulo_arch;
	u32 max_titulo;
	const void *carpeta_ini, *titulo;
	u32 fl;
	u16 desp_nombre, desp_ext;
	const void *ext_def;
	LPARAM dato;
	void *gancho;
	const void *plantilla;
} OFNX;
BOOL WINAPI GetOpenFileNameA(OFNX *o);
BOOL WINAPI GetSaveFileNameA(OFNX *o);
/* una lista de textos que acaba en dos ceros (el filtro) */
static char *lista_a(const WCHAR *w)
{
	u32 n = 0, k;
	char *d;
	if (!w)
		return 0;
	while (w[n] || w[n + 1])
		n++;
	d = m_pedir(n + 2);
	for (k = 0; k < n + 2; k++)
		d[k] = (char)de_uni(w[k]);
	return d;
}
static BOOL archivo_w(OFNX *o, int guardar)
{
	OFNX a;
	char *filtro = 0, *arch = 0, *tit_arch = 0, *ini = 0, *tit = 0, *ext = 0;
	BOOL r;
	u32 k;
	if (!o || (o->tam != 76 && o->tam != 88)) {
		pon_error(87);
		return FALSE;
	}
	a = *o;
	filtro = lista_a(o->filtro);
	a.filtro = filtro;
	a.filtro_prop = 0;
	a.max_prop = 0;
	arch = m_cero(o->max_archivo + 2);
	if (o->archivo)
		de_w(arch, o->archivo, o->max_archivo + 1);
	a.archivo = arch;
	if (o->titulo_arch && o->max_titulo) {
		tit_arch = m_cero(o->max_titulo + 2);
		a.titulo_arch = tit_arch;
	} else
		a.titulo_arch = 0;
	a.carpeta_ini = ini = o->carpeta_ini ? a_dup(o->carpeta_ini) : 0;
	a.titulo = tit = o->titulo ? a_dup(o->titulo) : 0;
	a.ext_def = ext = o->ext_def ? a_dup(o->ext_def) : 0;
	a.gancho = 0;                              /* (sin gancho ni plantilla propia) */
	a.fl &= ~(0x20 | 0x40);                    /* OFN_ENABLEHOOK, OFN_ENABLETEMPLATE */
	r = guardar ? GetSaveFileNameA(&a) : GetOpenFileNameA(&a);
	if (r) {
		if (o->archivo)
			a_w(o->archivo, arch, o->max_archivo);
		if (o->titulo_arch && o->max_titulo)
			a_w(o->titulo_arch, tit_arch, o->max_titulo);
		o->desp_nombre = a.desp_nombre;
		o->desp_ext = a.desp_ext;
		o->indice = a.indice;
		o->fl = (o->fl & (0x20 | 0x40)) | (a.fl & ~(0x20 | 0x40));
	}
	(void)k;
	m_soltar(filtro); m_soltar(arch); m_soltar(tit_arch); m_soltar(ini); m_soltar(tit); m_soltar(ext);
	return r;
}
API(BOOL) GetOpenFileNameW(OFNX *o) { return archivo_w(o, 0); }
API(BOOL) GetSaveFileNameW(OFNX *o) { return archivo_w(o, 1); }
API(i16) GetFileTitleW(const WCHAR *a, WCHAR *b, u16 n)
{
	const WCHAR *p = a, *q;
	u32 l;
	if (!a)
		return -1;
	for (q = a; *q; q++)
		if (*q == '\\' || *q == '/' || *q == ':')
			p = q + 1;
	l = wlen(p);
	if (!b || n <= l)
		return (i16)(l + 1);
	lstrcpynW(b, p, n);
	return 0;
}

/* ===========================================================================
 *  (INSTALA) lo que el SetupLdr de Inno Setup busca con GetProcAddress (un
 *  XP SP3 las tiene)
 * ========================================================================= */
/* == KERNEL32 == */
API(BOOL) GetDiskFreeSpaceExW(const WCHAR *r, u64 *a, u64 *t, u64 *l)
{
	extern BOOL WINAPI GetDiskFreeSpaceExA(const char *r, u64 *a, u64 *t, u64 *l);
	char b[300];
	if (r)
		de_w(b, r, sizeof b);
	return GetDiskFreeSpaceExA(r ? b : 0, a, t, l);
}
/* SetDllDirectory: se apunta (GetDllDirectory la da); el cargador busca las
 * DLL como siempre (la carpeta del .EXE, la de trabajo, \WIN32 y el PATH) */
static char dll_dir[260];
static int hay_dll_dir;
API(BOOL) SetDllDirectoryA(const char *d)
{
	if (d && strlen(d) >= sizeof dll_dir) {
		pon_error(206);                     /* ERROR_FILENAME_EXCED_RANGE */
		return FALSE;
	}
	hay_dll_dir = d != 0;
	copia_n(dll_dir, d ? d : "", sizeof dll_dir);
	return TRUE;
}
API(BOOL) SetDllDirectoryW(const WCHAR *d)
{
	char b[300];
	if (d)
		de_w(b, d, sizeof b);
	return SetDllDirectoryA(d ? b : 0);
}
API(u32) GetDllDirectoryA(u32 n, char *d)
{
	u32 l = strlen(dll_dir);
	if (!d || n <= l)
		return l + 1;
	strcpy(d, dll_dir);
	return l;
}
API(u32) GetDllDirectoryW(u32 n, WCHAR *d)
{
	u32 l = strlen(dll_dir);
	if (!d || n <= l)
		return l + 1;
	a_w(d, dll_dir, n);
	return l;
}
/* SetProcessDEPPolicy (XP SP3): aquí la memoria no se marca como no
 * ejecutable; se acepta lo que se pide (PROCESS_DEP_ENABLE 1, y el 2) */
API(BOOL) SetProcessDEPPolicy(u32 f)
{
	if (f & ~3u) {
		pon_error(87);
		return FALSE;
	}
	return TRUE;
}
API(BOOL) GetProcessDEPPolicy(HANDLE p, u32 *f, BOOL *fijo) { (void)p; if (f) *f = 0; if (fijo) *fijo = FALSE; return TRUE; }
