/* INOLE.EXE - (INSTALADOR) prueba de lo de COM que pedía el SETUP.EXE de
 * Carlos (un instalador de Delphi; Asistente de compatibilidad, 11/12/2026):
 * OLE32 (los GUID en texto, los ProgID del registro, IMalloc, lo que no
 * hace nada, y el acceso directo: CLSID_ShellLink con IShellLinkW,
 * IShellLinkA e IPersistFile, el .LNK y el acceso de Hispa-Pentium) y
 * OLEAUT32 (SAFEARRAY, VariantChangeType, VariantCopyInd, IErrorInfo, los
 * objetos activos y las bibliotecas de tipos). Una línea por cosa: la
 * prueba (parte 33) las mira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hla.h"
typedef i32 HRESULT;
typedef struct { u32 d1; u16 d2, d3; u8 d4[8]; } GUID_;
typedef struct { u16 vt, r1, r2, r3; union { u32 v32; u64 v64; double r8; float r4; i16 i2; WCHAR *b; void *p; } u; } V;
typedef struct { u32 n; i32 lb; } SAB;
typedef struct { u16 dims, fl; u32 tam, locks; void *datos; SAB b[1]; } SA;
/* OLE32 */
HRESULT WINAPI CoInitialize(void *);
void WINAPI CoUninitialize(void);
HRESULT WINAPI CLSIDFromString(const WCHAR *, GUID_ *);
HRESULT WINAPI IIDFromString(const WCHAR *, GUID_ *);
HRESULT WINAPI StringFromCLSID(const GUID_ *, WCHAR **);
int WINAPI StringFromGUID2(const GUID_ *, WCHAR *, int);
HRESULT WINAPI CLSIDFromProgID(const WCHAR *, GUID_ *);
HRESULT WINAPI ProgIDFromCLSID(const GUID_ *, WCHAR **);
void WINAPI CoFreeUnusedLibraries(void);
void WINAPI CoFreeUnusedLibrariesEx(u32, u32);
HRESULT WINAPI CoDisconnectObject(void *, u32);
BOOL WINAPI IsEqualGUID(const GUID_ *, const GUID_ *);
HRESULT WINAPI CoGetMalloc(u32, void **);
HRESULT WINAPI CoCreateInstance(const GUID_ *, void *, u32, const GUID_ *, void **);
HRESULT WINAPI CoGetClassObject(const GUID_ *, u32, void *, const GUID_ *, void **);
void WINAPI CoTaskMemFree(void *);
/* OLEAUT32 */
SA *WINAPI SafeArrayCreate(u16, u32, const SAB *);
SA *WINAPI SafeArrayCreateVector(u16, i32, u32);
HRESULT WINAPI SafeArrayDestroy(SA *);
u32 WINAPI SafeArrayGetDim(SA *);
u32 WINAPI SafeArrayGetElemsize(SA *);
HRESULT WINAPI SafeArrayGetLBound(SA *, u32, i32 *);
HRESULT WINAPI SafeArrayGetUBound(SA *, u32, i32 *);
HRESULT WINAPI SafeArrayGetElement(SA *, const i32 *, void *);
HRESULT WINAPI SafeArrayPutElement(SA *, const i32 *, void *);
HRESULT WINAPI SafeArrayPtrOfIndex(SA *, const i32 *, void **);
HRESULT WINAPI SafeArrayAccessData(SA *, void **);
HRESULT WINAPI SafeArrayUnaccessData(SA *);
HRESULT WINAPI SafeArrayLock(SA *);
HRESULT WINAPI SafeArrayUnlock(SA *);
HRESULT WINAPI SafeArrayCopy(SA *, SA **);
HRESULT WINAPI SafeArrayRedim(SA *, const SAB *);
HRESULT WINAPI SafeArrayGetVartype(SA *, u16 *);
HRESULT WINAPI VariantChangeType(V *, const V *, u16, u16);
HRESULT WINAPI VariantChangeTypeEx(V *, const V *, u32, u16, u16);
HRESULT WINAPI VariantCopyInd(V *, const V *);
#define VariantClear(x) VariantClear((VARIANT *)(x))   /* (hla.h: con su VARIANT) */
WCHAR *WINAPI SysAllocString(const WCHAR *);
void WINAPI SysFreeString(WCHAR *);
u32 WINAPI SysStringLen(WCHAR *);
HRESULT WINAPI CreateErrorInfo(void **);
HRESULT WINAPI SetErrorInfo(u32, void *);
HRESULT WINAPI GetErrorInfo(u32, void **);
HRESULT WINAPI GetActiveObject(const GUID_ *, void *, void **);
HRESULT WINAPI RegisterActiveObject(void *, const GUID_ *, u32, u32 *);
HRESULT WINAPI RevokeActiveObject(u32, void *);
HRESULT WINAPI LoadTypeLib(const WCHAR *, void **);
HRESULT WINAPI LoadTypeLibEx(const WCHAR *, u32, void **);
HRESULT WINAPI RegisterTypeLib(void *, const WCHAR *, const WCHAR *);
HRESULT WINAPI UnRegisterTypeLib(const GUID_ *, u16, u16, u32, u32);
HRESULT WINAPI QueryPathOfRegTypeLib(const GUID_ *, u16, u16, u32, WCHAR **);
HRESULT WINAPI LoadRegTypeLib(const GUID_ *, u16, u16, u32, void **);
char *strcat(char *, const char *);
int strncmp(const char *, const char *, u32);
BOOL WINAPI CreateDirectoryA(const char *, void *);
typedef struct { u32 at; u32 t[6]; u32 alto, bajo, r0, r1; char nombre[260]; char corto[14]; } FDA;
HANDLE WINAPI FindFirstFileA(const char *, FDA *);
u32 WINAPI GetFileSize(HANDLE, u32 *);

/* las llamadas de una interfaz por su número en la tabla */
#define VT(o, n) (((void **)*(void **)(o))[n])
typedef HRESULT (WINAPI *F1)(void *);
typedef HRESULT (WINAPI *F2)(void *, void *);
typedef HRESULT (WINAPI *F3)(void *, void *, void *);
typedef HRESULT (WINAPI *F4)(void *, void *, void *, void *);
typedef HRESULT (WINAPI *F5)(void *, void *, void *, void *, void *);
#define QI(o, i, p) ((F3)VT(o, 0))(o, (void *)(i), (void *)(p))
#define REL(o) ((F1)VT(o, 2))(o)
static const GUID_ CLSID_ShellLink = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IShellLinkW = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IShellLinkA = { 0x000214EE, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IPersistFile = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IUnknown = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IClassFactory = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IErrorInfo = { 0x1CF2B120, 0x547D, 0x101B, { 0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19 } };

/* un objeto de COM de prueba (para la tabla de activos y los SAFEARRAY de interfaces) */
static int refs = 1;
static HRESULT WINAPI ob_qi(void *o, const GUID_ *i, void **p) { (void)i; *p = o; refs++; return 0; }
static u32 WINAPI ob_ref(void *o) { (void)o; return ++refs; }
static u32 WINAPI ob_rel(void *o) { (void)o; return --refs; }
static void *ob_vt[] = { ob_qi, ob_ref, ob_rel };
static void *ob_ = ob_vt;
#define ob ((void *)&ob_)          /* el objeto: un puntero a su tabla */
static void ver(const char *t, HRESULT h) { printf("%s%08x", t, (u32)h); }

int main(void)
{
	GUID_ g, g2;
	WCHAR *w = 0, b[300];
	HRESULT h;
	int n;
	CoInitialize(0);
	/* ---- OLE32: los GUID ---- */
	h = CLSIDFromString(W("{00021401-0000-0000-c000-000000000046}"), &g);
	printf("clsidfromstring: %08x %d", (u32)h, IsEqualGUID(&g, &CLSID_ShellLink));
	ver(" | mal: ", CLSIDFromString(W("{00021401-0000-0000-C000-00000000004}"), &g2));
	ver(" ", CLSIDFromString(W("{00021401-0000-0000-C000-00000000004G}"), &g2));
	h = CLSIDFromString(0, &g2);
	printf(" | nulo: %08x %d\n", (u32)h, g2.d1 == 0 && g2.d4[7] == 0);
	h = StringFromCLSID(&IID_IErrorInfo, &w);
	printf("stringfromclsid: %08x %s", (u32)h, aa(w));
	CoTaskMemFree(w);
	n = StringFromGUID2(&CLSID_ShellLink, b, 39);
	printf(" | guid2: %d %s %d\n", n, aa(b), StringFromGUID2(&CLSID_ShellLink, b, 38));
	h = IIDFromString(W("{1CF2B120-547D-101B-8E65-08002B2BD119}"), &g);
	printf("iidfromstring: %08x %d", (u32)h, IsEqualGUID(&g, &IID_IErrorInfo));
	ver(" | mal: ", IIDFromString(W("1CF2B120"), &g));
	printf(" | isequalguid: %d %d\n", IsEqualGUID(&IID_IShellLinkA, &IID_IShellLinkA), IsEqualGUID(&IID_IShellLinkA, &IID_IShellLinkW));
	/* el ProgID, en el registro de WIN32 (HKCR) */
	{
		HKEY k;
		const char *v = "{12345678-9ABC-DEF0-1234-56789ABCDEF0}";
		RegCreateKeyExA(HKEY_CLASSES_ROOT, "Hispa.Prueba.1\\CLSID", 0, 0, 0, 0xF003F, 0, &k, 0);
		RegSetValueExA(k, 0, 0, 1, (const u8 *)v, strlen(v) + 1);
		RegCloseKey(k);
		RegCreateKeyExA(HKEY_CLASSES_ROOT, "CLSID\\{12345678-9ABC-DEF0-1234-56789ABCDEF0}\\ProgID", 0, 0, 0, 0xF003F, 0, &k, 0);
		RegSetValueExA(k, 0, 0, 1, (const u8 *)"Hispa.Prueba.1", 15);
		RegCloseKey(k);
	}
	h = CLSIDFromProgID(W("Hispa.Prueba.1"), &g);
	printf("clsidfromprogid: %08x %08x %02x", (u32)h, g.d1, g.d4[7]);
	ver(" | nohay: ", CLSIDFromProgID(W("Hispa.NoHay"), &g2));
	h = CLSIDFromString(W("Hispa.Prueba.1"), &g2);
	printf(" | por_clsidfromstring: %08x %d", (u32)h, IsEqualGUID(&g, &g2));
	h = ProgIDFromCLSID(&g, &w);
	printf(" | progidfromclsid: %08x %s", (u32)h, h ? "" : aa(w));
	if (!h) CoTaskMemFree(w);
	ver(" ", ProgIDFromCLSID(&CLSID_ShellLink, &w));
	printf("\n");
	CoFreeUnusedLibraries();
	CoFreeUnusedLibrariesEx(0, 0);
	printf("cofreeunused: si | codisconnect: %08x %08x\n", (u32)CoDisconnectObject(ob, 0), (u32)CoDisconnectObject(0, 0));
	{
		void *m = 0;
		void *p;
		h = CoGetMalloc(1, &m);
		p = ((void *(WINAPI *)(void *, u32))VT(m, 3))(m, 100);
		printf("cogetmalloc: %08x %s %d", (u32)h, p ? "pide" : "nulo", ((u32 (WINAPI *)(void *, void *))VT(m, 6))(m, p) >= 100);
		p = ((void *(WINAPI *)(void *, void *, u32))VT(m, 4))(m, p, 5000);
		printf(" %d", ((u32 (WINAPI *)(void *, void *))VT(m, 6))(m, p) >= 5000);
		((void (WINAPI *)(void *, void *))VT(m, 5))(m, p);
		ver(" | otro_contexto: ", CoGetMalloc(2, &m));
		printf("\n");
	}
	/* ---- el acceso directo ---- */
	{
		void *sl = 0, *pf = 0, *sa = 0, *fab = 0;
		WCHAR prog[300], lnk[300];
		char a[300], ra[300];
		u16 tecla = 0;
		int ic = 0, sw = 0;
		h = CoCreateInstance(&CLSID_ShellLink, 0, 1, &IID_IShellLinkW, &sl);
		printf("cocreateinstance: %08x %s", (u32)h, sl ? "objeto" : "nulo");
		ver(" | otra_clase: ", CoCreateInstance(&IID_IErrorInfo, 0, 1, &IID_IUnknown, &pf));
		h = CoGetClassObject(&CLSID_ShellLink, 1, 0, &IID_IClassFactory, &fab);
		printf(" | fabrica: %08x", (u32)h);
		if (!h) {
			void *o2 = 0;
			h = ((F5)VT(fab, 3))(fab, 0, (void *)&IID_IShellLinkA, &o2, 0);
			printf(" %08x %s", (u32)h, o2 ? "objeto" : "nulo");
			if (o2) REL(o2);
		}
		printf("\n");
		if (!sl) return 1;
		((F2)VT(sl, 20))(sl, (void *)W("C:\\PROGRAMAS\\HOLA\\HOLA.EXE"));             /* SetPath */
		((F2)VT(sl, 11))(sl, (void *)W("/saluda \"a todos\""));                         /* SetArguments */
		((F2)VT(sl, 9))(sl, (void *)W("C:\\PROGRAMAS\\HOLA"));                         /* SetWorkingDirectory */
		((F2)VT(sl, 7))(sl, (void *)W("Hola, programa de prueba"));                    /* SetDescription */
		((F3)VT(sl, 17))(sl, (void *)W("C:\\PROGRAMAS\\HOLA\\HOLA.EXE"), (void *)2);   /* SetIconLocation */
		((F2)VT(sl, 15))(sl, (void *)7);                                              /* SetShowCmd: SW_SHOWMINNOACTIVE */
		((F2)VT(sl, 13))(sl, (void *)0x0648);                                         /* SetHotkey: Ctrl+Alt+H */
		h = ((F5)VT(sl, 3))(sl, prog, (void *)300, 0, 0);                            /* GetPath */
		printf("shelllinkw: %08x %s", (u32)h, aa(prog));
		((F3)VT(sl, 10))(sl, b, (void *)300);
		printf(" | args: %s", aa(b));
		((F4)VT(sl, 16))(sl, b, (void *)300, &ic);
		((F2)VT(sl, 12))(sl, &tecla);
		((F2)VT(sl, 14))(sl, &sw);
		printf(" | icono: %s %d | tecla: %04x | mostrar: %d\n", aa(b), ic, tecla, sw);
		/* la otra cara, en la página de siempre */
		h = QI(sl, &IID_IShellLinkA, &sa);
		((F5)VT(sa, 3))(sa, a, (void *)300, 0, 0);
		printf("shelllinka: %08x %s", (u32)h, a);
		((F3)VT(sa, 6))(sa, a, (void *)300);
		printf(" | desc: %s", a);
		((F3)VT(sa, 8))(sa, a, (void *)300);
		printf(" | dir: %s\n", a);
		REL(sa);
		/* el menú Inicio del usuario: su carpeta de Programas */
		h = (HRESULT)SHGetFolderPathW(0, 0x8002, 0, 0, prog);              /* CSIDL_PROGRAMS | CSIDL_FLAG_CREATE */
		printf("programas: %08x %s\n", (u32)h, h ? "" : "C:\\...");
		{
			int k = 0, j;
			for (j = 0; prog[j]; j++) lnk[k++] = prog[j];
			for (j = 0; "\\HOLA"[j]; j++) lnk[k++] = (u8)"\\HOLA"[j];
			lnk[k] = 0;
			for (j = 0; lnk[j]; j++) a[j] = (char)lnk[j];
			a[j] = 0;
			CreateDirectoryA(a, 0);
			for (j = 0; "\\Hola.lnk"[j]; j++) lnk[k++] = (u8)"\\Hola.lnk"[j];
			lnk[k] = 0;
			for (j = 0; lnk[j]; j++) ra[j] = (char)lnk[j];
			ra[j] = 0;
		}
		h = QI(sl, &IID_IPersistFile, &pf);
		printf("persistfile: %08x", (u32)h);
		{
			GUID_ c;
			((F2)VT(pf, 3))(pf, &c);
			printf(" classid: %d | sucio: %d", IsEqualGUID(&c, &CLSID_ShellLink), ((F1)VT(pf, 4))(pf));
		}
		h = ((F3)VT(pf, 6))(pf, lnk, (void *)1);                         /* Save */
		printf(" | save: %08x | sucio: %d", (u32)h, ((F1)VT(pf, 4))(pf));
		h = ((F2)VT(pf, 8))(pf, &w);                                    /* GetCurFile */
		{
			int j = 0;
			while (w && w[j] && w[j] == lnk[j]) j++;
			printf(" | curfile: %08x %s\n", (u32)h, w && !w[j] && !lnk[j] ? "el_suyo" : "otro");
		}
		if (w) CoTaskMemFree(w);
		REL(pf);
		REL(sl);
		/* el .LNK: su cabecera */
		{
			HANDLE f = CreateFileA(ra, 0x80000000, 1, 0, 3, 0x80, 0);
			u8 d[600];
			u32 l = 0;
			if (f != (HANDLE)-1) {
				ReadFile(f, d, sizeof d, &l, 0);
				CloseHandle(f);
			}
			printf("lnk: %u %02x %d %08x", l, d[0], IsEqualGUID((GUID_ *)(d + 4), &CLSID_ShellLink), *(u32 *)(d + 0x14));
			{
				u32 o = 0x4C + *(u32 *)(d + 0x4C);          /* tras LinkInfo */
				u32 base = 0x4C + *(u32 *)(d + 0x4C + 0x10);
				printf(" | ruta: %s | nombre: %u %c%c\n", (char *)d + base, *(u16 *)(d + o), d[o + 2], d[o + 4]);
			}
		}
		/* leerlo de vuelta con otro objeto */
		sl = 0;
		CoCreateInstance(&CLSID_ShellLink, 0, 1, &IID_IPersistFile, &pf);
		h = ((F3)VT(pf, 5))(pf, lnk, 0);                                /* Load */
		QI(pf, &IID_IShellLinkW, &sl);
		((F5)VT(sl, 3))(sl, prog, (void *)300, 0, 0);
		printf("load: %08x %s", (u32)h, aa(prog));
		((F3)VT(sl, 10))(sl, b, (void *)300);
		printf(" | %s", aa(b));
		((F3)VT(sl, 6))(sl, b, (void *)300);
		printf(" | %s", aa(b));
		((F4)VT(sl, 16))(sl, b, (void *)300, &ic);
		((F2)VT(sl, 12))(sl, &tecla);
		((F2)VT(sl, 14))(sl, &sw);
		printf(" | %d %04x %d", ic, tecla, sw);
		ver(" | nohay: ", ((F3)VT(pf, 5))(pf, (void *)W("C:\\NOHAY.LNK"), 0));
		printf("\n");
		REL(sl);
		REL(pf);
		/* y el acceso de Hispa-Pentium (.MNU) en la carpeta MENU del usuario */
		h = (HRESULT)SHGetFolderPathW(0, 0x28, 0, 0, prog);                /* CSIDL_PROFILE */
		{
			char c[300], t[700];
			int j;
			int hay = 0;
			for (j = 0; prog[j]; j++) c[j] = (char)prog[j];
			c[j] = 0;
			strcat(c, "\\MENU\\W*.MNU");
			{
				FDA e;
				HANDLE q = FindFirstFileA(c, &e);
				if (q != (HANDLE)-1) {
					char r[300];
					HANDLE f;
					u32 l = 0;
					for (j = 0; prog[j]; j++) r[j] = (char)prog[j];
					r[j] = 0;
					strcat(r, "\\MENU\\");
					strcat(r, e.nombre);
					f = CreateFileA(r, 0x80000000, 1, 0, 3, 0x80, 0);
					if (f != (HANDLE)-1) {
						ReadFile(f, t, sizeof t - 1, &l, 0);
						CloseHandle(f);
					}
					t[l] = 0;
					hay = 1;
					FindClose(q);
				}
			}
			printf("mnu: %s", hay ? "hay" : "no");
			if (hay) {
				char *p = t, *s;
				while ((s = strstr(p, "\r\n"))) {
					*s = 0;
					if (strncmp(p, "lnk=", 4)) printf(" | %s", p);
					else printf(" | lnk=%s", strstr(p, "Hola.lnk") ? "el_suyo" : p);
					p = s + 2;
				}
			}
			printf("\n");
		}
	}
	/* ---- OLEAUT32: las SAFEARRAY ---- */
	{
		SAB bb[2] = { { 3, 1 }, { 4, -2 } };          /* (1..3, -2..1) */
		SA *a = SafeArrayCreate(3 /* VT_I4 */, 2, bb), *c = 0;
		i32 ix[2], lb, ub, v;
		u16 vt = 0;
		void *p;
		printf("safearray: %s %u %u", a ? "si" : "no", SafeArrayGetDim(a), SafeArrayGetElemsize(a));
		SafeArrayGetLBound(a, 1, &lb);
		SafeArrayGetUBound(a, 1, &ub);
		printf(" | dim1: %d %d", lb, ub);
		SafeArrayGetLBound(a, 2, &lb);
		SafeArrayGetUBound(a, 2, &ub);
		printf(" | dim2: %d %d", lb, ub);
		ver(" | dim3: ", SafeArrayGetLBound(a, 3, &lb));
		SafeArrayGetVartype(a, &vt);
		printf(" | vt: %u\n", vt);
		for (ix[0] = 1; ix[0] <= 3; ix[0]++)
			for (ix[1] = -2; ix[1] <= 1; ix[1]++) {
				v = ix[0] * 10 + ix[1];
				SafeArrayPutElement(a, ix, &v);
			}
		ix[0] = 2; ix[1] = 1;
		SafeArrayGetElement(a, ix, &v);
		SafeArrayPtrOfIndex(a, ix, &p);
		printf("elementos: %d %d", v, (int)(((i32 *)p) - (i32 *)a->datos));      /* (por columnas: 1 + 3 * 3 = 10) */
		ix[0] = 4;
		ver(" | fuera: ", SafeArrayGetElement(a, ix, &v));
		SafeArrayAccessData(a, &p);
		printf(" | access: %d %u", ((i32 *)p)[0], a->locks);
		ver(" | destroy_bloqueado: ", SafeArrayDestroy(a));
		SafeArrayUnaccessData(a);
		ver(" | unlock_de_mas: ", SafeArrayUnlock(a));
		SafeArrayCopy(a, &c);
		ix[0] = 3; ix[1] = 0;
		SafeArrayGetElement(c, ix, &v);
		printf(" | copia: %d", v);
		{
			SAB nb = { 2, 5 };
			ver(" | redim: ", SafeArrayRedim(c, &nb));
			SafeArrayGetLBound(c, 2, &lb);
			SafeArrayGetUBound(c, 2, &ub);
			ix[0] = 1; ix[1] = 6;
			SafeArrayGetElement(c, ix, &v);
			printf(" %d %d %d", lb, ub, v);
		}
		printf(" | destroy: %08x %08x\n", (u32)SafeArrayDestroy(a), (u32)SafeArrayDestroy(c));
		/* de BSTR, de VARIANT y de interfaces: se copian como en Windows */
		a = SafeArrayCreateVector(8 /* VT_BSTR */, 0, 2);
		{
			WCHAR *s = SysAllocString(W("hola")), *s2 = 0;
			ix[0] = 1;
			SafeArrayPutElement(a, ix, s);
			SysFreeString(s);
			SafeArrayGetElement(a, ix, &s2);
			printf("bstr: %s %u %s", aa(s2), SysStringLen(s2), s2 != ((WCHAR **)a->datos)[1] ? "copia" : "la_misma");
			SysFreeString(s2);
			ix[0] = 0;
			SafeArrayGetElement(a, ix, &s2);
			printf(" | vacio: %s", s2 ? "no" : "nulo");
			SafeArrayDestroy(a);
		}
		a = SafeArrayCreateVector(12 /* VT_VARIANT */, 0, 1);
		{
			V x = { 0 }, y = { 0 };
			x.vt = 8;
			x.u.b = SysAllocString(W("dentro"));
			ix[0] = 0;
			SafeArrayPutElement(a, ix, &x);
			VariantClear(&x);
			SafeArrayGetElement(a, ix, &y);
			printf(" | variant: %u %s", y.vt, aa(y.u.b));
			VariantClear(&y);
			/* un VARIANT con la matriz dentro (VT_ARRAY|VT_VARIANT): VariantCopy y VariantClear */
			x.vt = 0x2000 | 12;
			x.u.p = a;
			y.vt = 0;
			printf(" | variant_matriz: %08x %s", (u32)VariantCopyInd(&y, &x), y.u.p && y.u.p != a ? "copia" : "mal");
			printf(" %08x %08x\n", VariantClear(&y), VariantClear(&x));
		}
		a = SafeArrayCreateVector(13 /* VT_UNKNOWN */, 0, 1);
		ix[0] = 0;
		refs = 1;
		SafeArrayPutElement(a, ix, ob);
		printf("unknown: %d", refs);
		{
			void *o = 0;
			SafeArrayGetElement(a, ix, &o);
			printf(" %d", refs);
			REL(o);
		}
		SafeArrayDestroy(a);
		printf(" %d | malo: %s\n", refs, SafeArrayCreate(99, 1, bb) ? "si" : "nulo");
	}
	/* ---- VariantChangeType ---- */
	{
		V s = { 0 }, d = { 0 };
		s.vt = 8; s.u.b = SysAllocString(W("1.234,5"));
		h = VariantChangeType(&d, &s, 0, 5 /* VT_R8 */);
		printf("changetype: bstr_r8 %08x %d", (u32)h, (int)(d.u.r8 * 10));
		h = VariantChangeType(&d, &s, 0, 3 /* VT_I4 */);
		printf(" | i4 %08x %d", (u32)h, (i32)d.u.v32);                  /* 1234,5: al par, 1234 */
		VariantClear(&s);
		s.vt = 8; s.u.b = SysAllocString(W("70000"));
		h = VariantChangeType(&d, &s, 0, 2 /* VT_I2 */);
		printf(" | i2_desborda %08x", (u32)h);
		VariantClear(&s);
		s.vt = 8; s.u.b = SysAllocString(W("hola"));
		h = VariantChangeType(&d, &s, 0, 3);
		printf(" | no_numero %08x", (u32)h);
		VariantClear(&s);
		s.vt = 5; s.u.r8 = 2.5;
		h = VariantChangeType(&d, &s, 0, 3);
		printf(" | r8_i4 %08x %d", (u32)h, (i32)d.u.v32);              /* 2,5: al par, 2 */
		h = VariantChangeType(&d, &s, 0, 8);
		printf(" | r8_bstr %08x %s", (u32)h, aa(d.u.b));
		VariantClear(&d);
		s.vt = 5; s.u.r8 = -0.000125;
		VariantChangeType(&d, &s, 0, 8);
		printf(" %s", aa(d.u.b));
		VariantClear(&d);
		s.vt = 3; s.u.v32 = (u32)-42;
		VariantChangeType(&d, &s, 0, 8);
		printf(" | i4_bstr %s", aa(d.u.b));
		VariantClear(&d);
		h = VariantChangeType(&d, &s, 0, 17 /* VT_UI1 */);
		printf(" | ui1_desborda %08x", (u32)h);
		h = VariantChangeType(&d, &s, 0, 11 /* VT_BOOL */);
		printf(" | bool %08x %d", (u32)h, d.u.i2);
		VariantChangeType(&d, &d, 0, 8);
		printf(" %s", aa(d.u.b));
		VariantClear(&d);
		s.vt = 11; s.u.i2 = 0;
		VariantChangeTypeEx(&d, &s, 0x0C0A, 0x10 /* VARIANT_LOCALBOOL */, 8);
		printf(" %s\n", aa(d.u.b));
		VariantClear(&d);
		s.vt = 7; s.u.r8 = 46367.75;                                     /* 11/12/2026 18:00 */
		VariantChangeType(&d, &s, 0, 8);
		printf("fecha: %s", aa(d.u.b));
		VariantClear(&d);
		s.vt = 8; s.u.b = SysAllocString(W("06/12/2026 9:05:07"));
		h = VariantChangeType(&d, &s, 0, 7);
		printf(" | %08x %d", (u32)h, (int)((d.u.r8 - 46362.0) * 86400.0 + 0.5));
		VariantClear(&s);
		s.vt = 1;                                                        /* VT_NULL */
		ver(" | null: ", VariantChangeType(&d, &s, 0, 3));
		s.vt = 0;                                                        /* VT_EMPTY */
		h = VariantChangeType(&d, &s, 0, 3);
		printf(" | empty: %08x %u %d", (u32)h, d.vt, (i32)d.u.v32);
		s.vt = 6; s.u.v64 = 123456;                                      /* VT_CY: 12,3456 */
		VariantChangeType(&d, &s, 0, 8);
		printf(" | cy: %s", aa(d.u.b));
		VariantClear(&d);
		s.vt = 13; s.u.p = ob;
		ver(" | objeto: ", VariantChangeType(&d, &s, 0, 3));
		printf("\n");
	}
	/* ---- VariantCopyInd ---- */
	{
		i32 x = 77;
		WCHAR *bs = SysAllocString(W("por referencia"));
		V r = { 0 }, d = { 0 }, dentro = { 0 };
		r.vt = 0x4000 | 3; r.u.p = &x;
		h = VariantCopyInd(&d, &r);
		printf("copyind: %08x %u %d", (u32)h, d.vt, (i32)d.u.v32);
		r.vt = 0x4000 | 8; r.u.p = &bs;
		VariantCopyInd(&d, &r);
		printf(" | %u %s %s", d.vt, aa(d.u.b), d.u.b != bs ? "copia" : "la_misma");
		VariantClear(&d);
		dentro.vt = 5; dentro.u.r8 = 1.5;
		r.vt = 0x4000 | 12; r.u.p = &dentro;
		VariantCopyInd(&d, &r);
		printf(" | variant: %u %d", d.vt, (int)(d.u.r8 * 2));
		r.vt = 0x4000 | 3; r.u.p = &x;
		h = VariantCopyInd(&r, &r);
		printf(" | en_si: %08x %u %d", (u32)h, r.vt, (i32)r.u.v32);
		r.vt = 0x4000 | 3; r.u.p = &x;
		h = VariantChangeType(&d, &r, 0, 8);
		printf(" | changetype_byref: %08x %s\n", (u32)h, aa(d.u.b));
		VariantClear(&d);
		SysFreeString(bs);
	}
	/* ---- IErrorInfo ---- */
	{
		void *ce = 0, *ei = 0, *ei2 = 0;
		WCHAR *s = 0;
		GUID_ gg;
		u32 ctx = 0;
		h = CreateErrorInfo(&ce);
		((F2)VT(ce, 3))(ce, (void *)&IID_IErrorInfo);
		((F2)VT(ce, 4))(ce, (void *)W("Instalador"));
		((F2)VT(ce, 5))(ce, (void *)W("No se puede copiar"));
		((F2)VT(ce, 7))(ce, (void *)42);
		QI(ce, &IID_IErrorInfo, &ei);
		printf("errorinfo: %08x %s", (u32)h, ei ? "si" : "no");
		h = SetErrorInfo(0, ei);
		REL(ei);
		REL(ce);
		printf(" | set: %08x", (u32)h);
		h = GetErrorInfo(0, &ei2);
		printf(" | get: %08x", (u32)h);
		if (ei2) {
			((F2)VT(ei2, 3))(ei2, &gg);
			((F2)VT(ei2, 5))(ei2, &s);
			printf(" %d %s", IsEqualGUID(&gg, &IID_IErrorInfo), aa(s));
			SysFreeString(s);
			((F2)VT(ei2, 4))(ei2, &s);
			((F2)VT(ei2, 7))(ei2, &ctx);
			printf(" %s %u", aa(s), ctx);
			SysFreeString(s);
			printf(" | suelto: %u", (u32)REL(ei2));
		}
		ei2 = (void *)1;
		h = GetErrorInfo(0, &ei2);
		printf(" | otra_vez: %08x %s", (u32)h, ei2 ? "algo" : "nulo");
		ver(" | reservado: ", GetErrorInfo(1, &ei2));
		printf("\n");
	}
	/* ---- los objetos activos ---- */
	{
		static const GUID_ c = { 0xCAFE0001, 1, 2, { 3, 4, 5, 6, 7, 8, 9, 10 } };
		u32 reg = 0;
		void *o = 0;
		ver("activeobject: ", GetActiveObject(&c, 0, &o));
		refs = 1;
		h = RegisterActiveObject(ob, &c, 0, &reg);
		printf(" | register: %08x %u %d", (u32)h, reg, refs);
		h = GetActiveObject(&c, 0, &o);
		printf(" | get: %08x %s %d", (u32)h, o == ob ? "el_suyo" : "otro", refs);
		if (o) REL(o);
		h = RevokeActiveObject(reg, 0);
		printf(" | revoke: %08x %d", (u32)h, refs);
		ver(" ", RevokeActiveObject(reg, 0));
		ver(" | ya_no: ", GetActiveObject(&c, 0, &o));
		printf("\n");
	}
	/* ---- las bibliotecas de tipos ---- */
	{
		static const GUID_ t = { 0xCAFE0002, 1, 2, { 3, 4, 5, 6, 7, 8, 9, 10 } };
		void *tl = (void *)1;
		WCHAR *p = 0;
		h = LoadTypeLib(W("C:\\NOHAY\\NOHAY.TLB"), &tl);
		printf("loadtypelib: %08x %s", (u32)h, tl ? "algo" : "nulo");
		ver(" | existe: ", LoadTypeLib(W("C:\\JUEGOS\\INOLE.EXE"), &tl));
		ver(" | ex: ", LoadTypeLibEx(W("C:\\JUEGOS\\INOLE.EXE"), 2, &tl));
		ver(" | register_nulo: ", RegisterTypeLib(0, W("C:\\X.TLB"), 0));
		ver(" | query: ", QueryPathOfRegTypeLib(&t, 1, 0, 0, &p));
		ver(" | loadreg: ", LoadRegTypeLib(&t, 1, 0, 0, &tl));
		ver(" | unregister: ", UnRegisterTypeLib(&t, 1, 0, 0, 1));
		/* una apuntada a mano en el registro: su ruta, y quitarla */
		{
			HKEY k;
			RegCreateKeyExA(HKEY_CLASSES_ROOT, "TypeLib\\{CAFE0002-0001-0002-0304-05060708090A}\\1.0\\0\\win32", 0, 0, 0, 0xF003F, 0, &k, 0);
			RegSetValueExA(k, 0, 0, 1, (const u8 *)"C:\\PROGRAMAS\\HOLA\\HOLA.TLB", 26);
			RegCloseKey(k);
		}
		h = QueryPathOfRegTypeLib(&t, 1, 0, 0, &p);
		printf(" | apuntada: %08x %s", (u32)h, aa(p));
		SysFreeString(p);
		ver(" ", LoadRegTypeLib(&t, 1, 0, 0, &tl));
		ver(" | quitada: ", UnRegisterTypeLib(&t, 1, 0, 0, 1));
		ver(" ", QueryPathOfRegTypeLib(&t, 1, 0, 0, &p));
		printf("\n");
	}
	CoUninitialize();
	printf("FIN INOLE\n");
	return 0;
}
