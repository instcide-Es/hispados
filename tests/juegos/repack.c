/* REPACK.EXE - (REPACK) lo que piden los instaladores «repack» (Inno Setup
 * con ISDone.dll, unarc.dll de FreeArc y sus códecs cls-*.dll) y que faltaba
 * en WIN32.BIN (el SETUP.EXE del Half-Life de Carlos, 12/12/2026):
 *   REPACK            las funciones nuevas, una a una (KERNEL32, NTDLL,
 *                     USER32, ADVAPI32, SHELL32, OLEAUT32 y MSVCRT) y 400
 *                     HANDLE a la vez;
 *   REPACK /DLLMAIN   el cargador, con DllMain que se portan mal (DMxxxx.DLL);
 *   REPACK /ARC carpeta archivo destino
 *                     como Inno con ISDone: carga carpeta\ISDPRUE.DLL con
 *                     LoadLibraryEx (LOAD_WITH_ALTERED_SEARCH_PATH) y ella,
 *                     su unarc.dll, para extraer «archivo» en «destino».
 * Con los nombres y los números de la documentación pública de Microsoft.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "j.h"
char *strcat(char *, const char *);
int strncmp(const char *, const char *, u32);
typedef u16 WCHAR;
#define TRUE 1
typedef WCHAR *BSTR;
/* KERNEL32 y NTDLL */
void WINAPI RtlMoveMemory(void *, const void *, u32);
void WINAPI RtlFillMemory(void *, u32, u8);
void WINAPI RtlZeroMemory(void *, u32);
BOOL WINAPI SetConsoleTitleW(const WCHAR *);
u32 WINAPI GetConsoleTitleW(WCHAR *, u32);
BOOL WINAPI GetProcessWorkingSetSize(HANDLE, u32 *, u32 *);
HANDLE WINAPI GetCurrentProcess(void);
u32 WINAPI ExpandEnvironmentStringsW(const WCHAR *, WCHAR *, u32);
u32 WINAPI ExpandEnvironmentStringsA(const char *, char *, u32);
u32 WINAPI SearchPathW(const WCHAR *, const WCHAR *, const WCHAR *, u32, WCHAR *, WCHAR **);
u32 WINAPI GetTempFileNameW(const WCHAR *, const WCHAR *, u32, WCHAR *);
BOOL WINAPI DeleteFileW(const WCHAR *);
u32 WINAPI GetFileAttributesW(const WCHAR *);
BOOL WINAPI SetSearchPathMode(u32);
typedef struct { u16 arq, res; u32 pag; void *min, *max; u32 masc, ncpu, tipo, gran; u16 nivel, rev; } SYSTEM_INFO;
void WINAPI GetNativeSystemInfo(SYSTEM_INFO *);
typedef BOOL (WINAPI *ENUM_T)(HMODULE, void *, i32);
typedef BOOL (WINAPI *ENUM_N)(HMODULE, const void *, void *, i32);
typedef BOOL (WINAPI *ENUM_I)(HMODULE, const void *, const void *, u16, i32);
BOOL WINAPI EnumResourceTypesW(HMODULE, ENUM_T, i32);
BOOL WINAPI EnumResourceNamesW(HMODULE, const WCHAR *, ENUM_N, i32);
BOOL WINAPI EnumResourceNamesA(HMODULE, const char *, ENUM_N, i32);
BOOL WINAPI EnumResourceLanguagesW(HMODULE, const WCHAR *, const WCHAR *, ENUM_I, i32);
HANDLE WINAPI FindResourceExW(HMODULE, const WCHAR *, const WCHAR *, u16);
HANDLE WINAPI CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
BOOL WINAPI WriteFile(HANDLE, const void *, u32, u32 *, void *);
BOOL WINAPI DeleteFileA(const char *);
u32 WINAPI NtQueryInformationFile(HANDLE, u32 *, void *, u32, u32);
u32 WINAPI NtQuerySystemInformation(u32, void *, u32, u32 *);
HMODULE WINAPI LoadLibraryExA(const char *, HANDLE, u32);
HANDLE WINAPI CreateSemaphoreW(void *, i32, i32, const WCHAR *);
/* USER32 */
BOOL WINAPI CharToOemW(const WCHAR *, char *);
BOOL WINAPI OemToCharW(const char *, WCHAR *);
HANDLE WINAPI GetProcessWindowStation(void);
BOOL WINAPI GetUserObjectInformationW(HANDLE, i32, void *, u32, u32 *);
HWND WINAPI GetClipboardViewer(void);
HWND WINAPI GetOpenClipboardWindow(void);
/* ADVAPI32 */
BOOL WINAPI AllocateAndInitializeSid(const u8 *, u8, u32, u32, u32, u32, u32, u32, u32, u32, void **);
void *WINAPI FreeSid(void *);
BOOL WINAPI LookupAccountSidW(const WCHAR *, void *, WCHAR *, u32 *, WCHAR *, u32 *, u32 *);
BOOL WINAPI InitializeAcl(u8 *, u32, u32);
BOOL WINAPI AddAccessAllowedAce(u8 *, u32, u32, void *);
BOOL WINAPI GetAce(u8 *, u32, void **);
/* SHELL32 */
i32 WINAPI SHGetDesktopFolder(void **);
i32 WINAPI SHGetDataFromIDListA(void *, const void *, i32, void *, i32);
BOOL WINAPI SHGetPathFromIDListA(const void *, char *);
void WINAPI ILFree(void *);
/* MSVCRT */
unsigned long _lrotr(unsigned long, int);
unsigned long _lrotl(unsigned long, int);
int _wmkdir(const WCHAR *);
int _wrmdir(const WCHAR *);

static int igual_w(const WCHAR *a, const char *b)
{
	while (*a && *a == (u8)*b)
		a++, b++;
	return !*a && !*b;
}
static void pon_w(WCHAR *d, const char *s) { while ((*d++ = (u8)*s++)) ; }
static void a_texto(char *d, const WCHAR *s) { while ((*d++ = (char)*s++)) ; }

/* ---- los recursos ---- */
static char lista[200];
static void apunta(const void *n, int ancho)
{
	char b[64];
	if ((u32)n < 0x10000)
		sprintf(b, "%u ", (u32)n);
	else if (ancho) {
		a_texto(b, n);
		strcat(b, " ");
	} else
		sprintf(b, "%s ", (const char *)n);
	strcat(lista, b);
}
static BOOL WINAPI tipo_w(HMODULE h, void *t, i32 lp) { (void)h; (void)lp; apunta(t, 1); return TRUE; }
static BOOL WINAPI nombre_w(HMODULE h, const void *t, void *n, i32 lp) { (void)h; (void)t; (void)lp; apunta(n, 1); return TRUE; }
static BOOL WINAPI nombre_a(HMODULE h, const void *t, void *n, i32 lp) { (void)h; (void)t; (void)lp; apunta(n, 0); return TRUE; }
static BOOL WINAPI idioma_w(HMODULE h, const void *t, const void *n, u16 l, i32 lp) { char b[16]; (void)h; (void)t; (void)n; (void)lp; sprintf(b, "%x ", l); strcat(lista, b); return TRUE; }

/* ---- OLEAUT32, como la unidad Variants de Delphi: por GetProcAddress ---- */
typedef struct { u16 vt, r1, r2, r3; union { u32 v32; i16 i2; double r8; BSTR b; u64 v64; } u; } VARIANT;
typedef i32 (WINAPI *VAR2)(const VARIANT *, const VARIANT *, VARIANT *);
typedef i32 (WINAPI *VAR1)(const VARIANT *, VARIANT *);
typedef i32 (WINAPI *VARCMP)(const VARIANT *, const VARIANT *, u32, u32);
typedef i32 (WINAPI *DESTR)(const WCHAR *, u32, u32, void *);
typedef i32 (WINAPI *BSTRBOOL)(i16, u32, u32, BSTR *);
static void variantes(void)
{
	HMODULE o = LoadLibraryA("OLEAUT32.DLL");
	VAR2 add = (VAR2)GetProcAddress(o, "VarAdd"), dv = (VAR2)GetProcAddress(o, "VarDiv"), idv = (VAR2)GetProcAddress(o, "VarIdiv"),
	     md = (VAR2)GetProcAddress(o, "VarMod"), sub = (VAR2)GetProcAddress(o, "VarSub"), mul = (VAR2)GetProcAddress(o, "VarMul"),
	     yy = (VAR2)GetProcAddress(o, "VarAnd"), oo = (VAR2)GetProcAddress(o, "VarOr"), xo = (VAR2)GetProcAddress(o, "VarXor");
	VAR1 neg = (VAR1)GetProcAddress(o, "VarNeg"), no = (VAR1)GetProcAddress(o, "VarNot");
	VARCMP cmp = (VARCMP)GetProcAddress(o, "VarCmp");
	DESTR i4s = (DESTR)GetProcAddress(o, "VarI4FromStr"), bools = (DESTR)GetProcAddress(o, "VarBoolFromStr"), r8s = (DESTR)GetProcAddress(o, "VarR8FromStr");
	BSTRBOOL bb = (BSTRBOOL)GetProcAddress(o, "VarBstrFromBool");
	BSTR (WINAPI *alloc)(const WCHAR *) = (BSTR (WINAPI *)(const WCHAR *))GetProcAddress(o, "SysAllocString");
	VARIANT a, b, r;
	WCHAR w[32];
	char t[64];
	i32 i4 = 0;
	i16 bo = 0;
	double d = 0;
	BSTR s = 0;
	int todas = add && dv && idv && md && sub && mul && yy && oo && xo && neg && no && cmp && i4s && bools && r8s && bb && GetProcAddress(o, "VarR4FromStr")
		&& GetProcAddress(o, "VarDateFromStr") && GetProcAddress(o, "VarCyFromStr") && GetProcAddress(o, "VarBstrFromCy") && GetProcAddress(o, "VarBstrFromDate");
	printf("var_todas: %s\n", todas ? "si" : "no");
	if (!todas)
		return;
	memset(&a, 0, sizeof a); memset(&b, 0, sizeof b); memset(&r, 0, sizeof r);
	a.vt = 3; a.u.v32 = 2; b.vt = 3; b.u.v32 = 3;
	add(&a, &b, &r);
	printf("var_add: %u %d", r.vt, (i32)r.u.v32);
	b.vt = 5; b.u.r8 = 2.5;
	add(&a, &b, &r);
	printf(" | %u %d\n", r.vt, (int)(r.u.r8 * 10));
	printf("var_cmp: %d %d", cmp(&a, &b, 0x400, 0), cmp(&b, &a, 0x400, 0));
	b.vt = 3; b.u.v32 = 2;
	printf(" %d\n", cmp(&a, &b, 0x400, 0));
	a.vt = 3; a.u.v32 = 7; b.u.v32 = 2;
	dv(&a, &b, &r); printf("var_div: %u %d", r.vt, (int)(r.u.r8 * 10));
	idv(&a, &b, &r); printf(" | %d", (i32)r.u.v32);
	md(&a, &b, &r); printf(" | %d", (i32)r.u.v32);
	sub(&a, &b, &r); printf(" | %d", (i32)r.u.v32);
	mul(&a, &b, &r); printf(" | %d", (i32)r.u.v32);
	b.u.v32 = 0;
	printf(" | cero %x\n", (u32)dv(&a, &b, &r));
	a.u.v32 = 12; b.u.v32 = 10;
	yy(&a, &b, &r); printf("var_bits: %d", (i32)r.u.v32);
	oo(&a, &b, &r); printf(" %d", (i32)r.u.v32);
	xo(&a, &b, &r); printf(" %d", (i32)r.u.v32);
	neg(&a, &r); printf(" neg %d", (i32)r.u.v32);
	a.vt = 11; a.u.v64 = 0; a.u.i2 = -1;
	no(&a, &r); printf(" not %u %d\n", r.vt, r.u.i2);
	pon_w(w, "ab"); a.vt = 8; a.u.b = alloc(w);
	pon_w(w, "cd"); b.vt = 8; b.u.b = alloc(w);
	add(&a, &b, &r);
	a_texto(t, r.u.b);
	printf("var_texto: %u %s %d\n", r.vt, t, cmp(&a, &b, 0x400, 0));
	pon_w(w, "123"); i4s(w, 0x400, 0, &i4);
	pon_w(w, "True"); bools(w, 0x400, 0, &bo);
	pon_w(w, "2,5"); r8s(w, 0x400, 0, &d);       /* (en español, la coma) */
	bb(-1, 0x400, 0, &s);
	a_texto(t, s);
	printf("var_de_texto: %d %d %d %s\n", i4, bo, (int)(d * 10), t);
}

/* ---- SHELL32: IShellFolder ---- */
typedef struct { i32 (WINAPI **vt)(); } UNK;
static void carpetas(void)
{
	void *sf = 0, *l = 0, *sub = 0, *l2 = 0;
	WCHAR w[64];
	u32 com = 0, at = 0x40000000 | 0x20000000;
	char b[300];
	struct { u32 at; u32 t[6]; u32 alto, bajo, r0, r1; char nombre[260]; char corto[14]; } fd;
	u32 st[66];
	i32 r;
	static const u32 iid_sf[4] = { 0x000214E6, 0, 0xC0, 0x46000000 };
	r = SHGetDesktopFolder(&sf);
	printf("shgetdesktopfolder: %x %s\n", (u32)r, sf ? "si" : "no");
	if (!sf)
		return;
	pon_w(w, "C:\\JUEGOS");
	/* ParseDisplayName (3), GetDisplayNameOf (11), GetAttributesOf (9), BindToObject (5), Release (2) */
	r = ((i32 (WINAPI *)(void *, HWND, void *, const WCHAR *, u32 *, void **, u32 *))(*(void ***)sf)[3])(sf, 0, 0, w, &com, &l, &at);
	printf("parsedisplayname: %x %u %x\n", (u32)r, com, at);
	memset(&fd, 0, sizeof fd);
	r = SHGetDataFromIDListA(sf, l, 1, &fd, sizeof fd);
	printf("shgetdatafromidlist: %x %s %x\n", (u32)r, fd.nombre, fd.at & 0x10);
	r = ((i32 (WINAPI *)(void *, const void *, u32, u32 *))(*(void ***)sf)[11])(sf, l, 0x8000, st);
	a_texto(b, (WCHAR *)st[1]);
	printf("getdisplaynameof: %x %u %s\n", (u32)r, st[0], b);
	r = ((i32 (WINAPI *)(void *, const void *, void *, const u32 *, void **))(*(void ***)sf)[5])(sf, l, 0, iid_sf, &sub);
	printf("bindtoobject: %x %s\n", (u32)r, sub ? "si" : "no");
	if (sub) {
		pon_w(w, "REPACK.EXE");
		r = ((i32 (WINAPI *)(void *, HWND, void *, const WCHAR *, u32 *, void **, u32 *))(*(void ***)sub)[3])(sub, 0, 0, w, 0, &l2, 0);
		b[0] = 0;
		SHGetPathFromIDListA(l2, b);
		printf("relativo: %x %s\n", (u32)r, b);
		ILFree(l2);
		((u32 (WINAPI *)(void *))(*(void ***)sub)[2])(sub);
	}
	pon_w(w, "C:\\NOHAY.XYZ");
	l2 = 0;
	r = ((i32 (WINAPI *)(void *, HWND, void *, const WCHAR *, u32 *, void **, u32 *))(*(void ***)sf)[3])(sf, 0, 0, w, 0, &l2, 0);
	printf("nohay: %x %s\n", (u32)r, l2 ? "lista" : "nula");
	ILFree(l);
	((u32 (WINAPI *)(void *))(*(void ***)sf)[2])(sf);
}

static int todo(void)
{
	char b[300], o[32];
	WCHAR w[300], w2[300], *p = 0;
	u32 mn = 0, mx = 0, n, io[2], k;
	u8 m[600];
	HANDLE h;
	/* RtlMoveMemory y las otras: importadas de KERNEL32 y en NTDLL */
	memset(b, 0, 16);
	RtlFillMemory(b, 6, 'x');
	RtlMoveMemory(b + 2, b, 6);
	RtlZeroMemory(b, 1);
	printf("rtl: %d%s %s\n", b[0], b + 1, GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "RtlMoveMemory") ? "ntdll" : "-");
	/* la consola */
	pon_w(w, "T\xedtulo de prueba");
	SetConsoleTitleW(w);
	n = GetConsoleTitleW(w2, 300);
	printf("titulo_w: %u %s\n", n, !memcmp(w, w2, (n + 1) * 2) ? "igual" : "distinto");
	/* CharToOemW / OemToCharW: ñ es A4 en la 437 */
	pon_w(w, "A\xf1o \xe9");
	CharToOemW(w, o);
	OemToCharW(o, w2);
	printf("oem: %02x%02x%02x%02x%02x %s\n", (u8)o[0], (u8)o[1], (u8)o[2], (u8)o[3], (u8)o[4], !memcmp(w, w2, 12) ? "ida_y_vuelta" : "distinto");
	k = GetProcessWorkingSetSize(GetCurrentProcess(), &mn, &mx);
	printf("workingset: %u %u %u\n", k, mn, mx);
	h = GetProcessWindowStation();
	w[0] = 0;
	n = 0;
	printf("estacion: %s %d", h ? "si" : "no", GetUserObjectInformationW(h, 2, w, sizeof w, &n));
	a_texto(b, w);
	printf(" %s %u\n", b, n);
	printf("portapapeles: %x %x\n", (u32)GetClipboardViewer(), (u32)GetOpenClipboardWindow());
	/* las de Unicode que ya estaban en ANSI */
	pon_w(w, "%TEMP%\\x");
	n = ExpandEnvironmentStringsW(w, w2, 300);
	ExpandEnvironmentStringsA("%TEMP%\\x", b, sizeof b);
	{
		char c[300];
		a_texto(c, w2);
		printf("expand_w: %s %s\n", n == strlen(b) + 1 ? "largo_bien" : "largo_mal", !strcmp(c, b) ? "igual" : c);
	}
	pon_w(w, "REPACK.EXE");
	n = SearchPathW(0, w, 0, 300, w2, &p);
	a_texto(b, w2);
	printf("searchpath_w: %u %s ", n, b);
	a_texto(b, p ? p : w);
	printf("%s\n", b);
	pon_w(w, "C:\\JUEGOS");
	pon_w(w2, "RPK");
	n = GetTempFileNameW(w, w2, 0, w2);
	printf("tempfile_w: %s %s", n ? "num" : "cero", GetFileAttributesW(w2) != 0xFFFFFFFF ? "existe" : "no_existe");
	a_texto(b, w2);
	printf(" %s\n", !strncmp(b, "C:\\JUEGOS\\RPK", 13) && strstr(b, ".TMP") ? "C:\\JUEGOS\\RPKxxxx.TMP" : b);
	DeleteFileW(w2);
	k = SetSearchPathMode(1);
	n = SetSearchPathMode(5);
	printf("searchpathmode: %u %u %u\n", k, n, GetLastError());
	{
		SYSTEM_INFO si;
		GetNativeSystemInfo(&si);
		printf("nativesysteminfo: %u %u\n", si.pag, si.ncpu);
	}
	/* los recursos de REPACK.EXE (repack.rc), en español (0C0A) */
	lista[0] = 0;
	EnumResourceTypesW(0, tipo_w, 0);
	printf("recursos_tipos: %s\n", lista);
	lista[0] = 0;
	EnumResourceNamesW(0, (const WCHAR *)4, nombre_w, 0);
	EnumResourceNamesA(0, (const char *)6, nombre_a, 0);
	printf("recursos_nombres: %s\n", lista);
	lista[0] = 0;
	EnumResourceLanguagesW(0, (const WCHAR *)6, (const WCHAR *)1, idioma_w, 0);
	printf("recursos_idiomas: %s\n", lista);
	pon_w(w, "principal");
	printf("findresourceexw: %s", FindResourceExW(0, (const WCHAR *)6, (const WCHAR *)1, 0x0C0A) ? "es" : "-");
	printf(" %s", FindResourceExW(0, (const WCHAR *)6, (const WCHAR *)1, 0) ? "neutro" : "-");
	h = FindResourceExW(0, (const WCHAR *)6, (const WCHAR *)1, 0x0409);
	printf(" %s %u", h ? "en" : "-", GetLastError());
	printf(" %s\n", FindResourceExW(0, (const WCHAR *)4, w, 0) ? "menu" : "-");
	/* NTDLL: de qué archivo es un HANDLE, y lo del sistema */
	h = CreateFileA("C:\\JUEGOS\\REPACK.TXT", 0xC0000000, 0, 0, 2, 0, 0);
	WriteFile(h, "0123456789", 10, &n, 0);
	{
		u32 r1 = NtQueryInformationFile(h, io, m, sizeof m, 9), r2, r3, r4, r5;
		u32 l = *(u32 *)m;
		char t[200];
		for (k = 0; k < l / 2 && k < 199; k++)
			t[k] = (char)((u16 *)(m + 4))[k];
		t[k] = 0;
		printf("ntfile_nombre: %x %u %s\n", r1, io[1], t);
		r2 = NtQueryInformationFile(h, io, m, sizeof m, 5);
		printf("ntfile_estandar: %x %u %u", r2, *(u32 *)(m + 8), m[21]);
		r3 = NtQueryInformationFile(h, io, m, sizeof m, 14);
		printf(" | posicion %x %u", r3, *(u32 *)m);
		r4 = NtQueryInformationFile(h, io, m, 6, 9);
		printf(" | corto %x %u", r4, *(u32 *)m);
		r5 = NtQueryInformationFile(h, io, m, sizeof m, 99);
		printf(" | clase %x\n", r5);
	}
	{
		u32 dev = 0, r1 = NtQuerySystemInformation(0, m, 44, &dev), r2, r3, tam = 16, cuenta = 0;
		u8 *buf;
		printf("ntsys_basica: %x %u %u %u", r1, dev, *(u32 *)(m + 8), m[40]);
		r2 = NtQuerySystemInformation(0, m, 10, &dev);
		printf(" | corto %x %u", r2, dev);
		/* SystemHandleInformation, como ISDone: agranda el búfer hasta que quepa */
		for (;;) {
			buf = malloc(tam);
			r3 = NtQuerySystemInformation(16, buf, tam, 0);
			if (r3 != 0xC0000004)
				break;
			free(buf);
			tam *= 2;
		}
		for (k = 0; r3 == 0 && k < *(u32 *)buf; k++)
			if (((u32 *)(buf + 4))[k * 4 + 1] >> 16 == (u32)h)
				cuenta++;
		printf(" | handles %x %s\n", r3, cuenta == 1 ? "el_suyo" : "no_esta");
		free(buf);
		printf("ntsys_clase: %x\n", NtQuerySystemInformation(77, m, sizeof m, 0));
	}
	CloseHandle(h);
	DeleteFileA("C:\\JUEGOS\\REPACK.TXT");
	/* ADVAPI32: LookupAccountSidW y GetAce */
	{
		static const u8 nt[6] = { 0, 0, 0, 0, 0, 5 };
		void *sid = 0;
		WCHAR nom[64], dom[64];
		u32 cn = 2, cd = 2, uso = 0;
		char a1[64], a2[64];
		AllocateAndInitializeSid(nt, 2, 32, 544, 0, 0, 0, 0, 0, 0, &sid);
		k = LookupAccountSidW(0, sid, nom, &cn, dom, &cd, &uso);
		printf("lookupaccountsid: %u %u %u %u", k, GetLastError(), cn, cd);
		cn = cd = 64;
		LookupAccountSidW(0, sid, nom, &cn, dom, &cd, &uso);
		a_texto(a1, nom);
		a_texto(a2, dom);
		printf(" | %s %s %u\n", a1, a2, uso);
		{
			u8 acl[64];
			void *ace = 0;
			InitializeAcl(acl, sizeof acl, 2);
			AddAccessAllowedAce(acl, 2, 0x1F01FF, sid);
			u32 a1 = GetAce(acl, 0, &ace), m1 = ace ? ((u32 *)ace)[1] : 0, a2 = GetAce(acl, 1, &ace);
			printf("getace: %u %x %u %u\n", a1, m1, a2, GetLastError());
		}
		FreeSid(sid);
	}
	carpetas();
	variantes();
	/* MSVCRT */
	pon_w(w, "C:\\JUEGOS\\RPKDIR");
	printf("msvcrt: %08x %08x %d", (u32)_lrotr(0x12345678, 8), (u32)_lrotl(0x12345678, 8), _wmkdir(w));
	k = _wrmdir(w);
	printf(" %d %s\n", (int)k, GetFileAttributesW(w) == 0xFFFFFFFF ? "borrada" : "sigue");
	/* 400 HANDLE a la vez (eran 96) */
	{
		static HANDLE s[400];
		u32 bien = 0;
		for (k = 0; k < 400; k++)
			if ((s[k] = CreateSemaphoreW(0, 0, 1, 0)))
				bien++;
		for (k = 0; k < 400; k++)
			if (s[k])
				CloseHandle(s[k]);
		printf("handles: %u de 400\n", bien);
	}
	printf("FIN REPACK\n");
	return 0;
}

/* el cargador, con DllMain que se portan mal */
static int dllmain(void)
{
	static const char *const n[] = { "DMCDECL", "DMRET", "DMCOGE", "DMFALLA", "DMNO" };
	int k;
	for (k = 0; k < 5; k++) {
		char r[64];
		HMODULE h;
		int (*hola)(void);
		u32 e;
		sprintf(r, "C:\\JUEGOS\\DM\\%s.DLL", n[k]);
		SetLastError(0);
		h = LoadLibraryA(r);
		e = GetLastError();
		hola = h ? (int (*)(void))GetProcAddress(h, "Hola") : 0;
		printf("dllmain_%s: %s %u %d", n[k], h ? "cargada" : "nula", h ? 0 : e, hola ? hola() : 0);
		if (h && k == 2) {
			u32 (*c)(void) = (u32 (*)(void))GetProcAddress(h, "Cogida");
			printf(" %x", c ? c() : 0);
		}
		printf("\n");
		fflush(stdout);
	}
	printf("FIN DLLMAIN\n");
	return 0;
}

/* como Inno Setup con ISDone: la DLL desde la carpeta temporal */
static int arc(const char *carpeta, const char *archivo, const char *dest)
{
	char r[300];
	HMODULE h;
	int (WINAPI *ex)(const char *, const char *);
	int x;
	sprintf(r, "%s\\ISDPRUE.DLL", carpeta);
	h = LoadLibraryExA(r, 0, 8);           /* LOAD_WITH_ALTERED_SEARCH_PATH */
	ex = h ? (int (WINAPI *)(const char *, const char *))GetProcAddress(h, "Extrae") : 0;
	printf("arc_isdprue: %s\n", ex ? "si" : "no");
	if (!ex)
		return 1;
	x = ex(archivo, dest);
	printf("arc_resultado: %d\n", x);
	FreeLibrary(h);
	printf("FIN ARC\n");
	return 0;
}

int main(int argc, char **argv)
{
	int r;
	if (argc > 1 && !strcmp(argv[1], "/DLLMAIN"))
		r = dllmain();
	else if (argc > 4 && !strcmp(argv[1], "/ARC"))
		r = arc(argv[2], argv[3], argv[4]);
	else
		r = todo();
	fflush(stdout);
	return r;
}
