/* INSK32.EXE - (INSTALA) prueba de lo que pedía el instalador de Carlos (Inno
 * Setup 5 en Unicode) y no necesita ventana: KERNEL32 (las W, los perfiles,
 * los átomos, el mutex con «Global\», las carpetas, los calendarios,
 * SetThreadLocale, OVERLAPPED y GetOverlappedResult, las tuberías con nombre
 * que no hay), ADVAPI32 (las W), VERSION (su propio recurso de versión, el
 * de las DLL de dentro, lo que no tiene o no existe), MPR (sin red de
 * Windows), SHELL32 (ShellExecute(Ex)W, SHGetFileInfoW, ExtractIconW, las
 * PIDL, SHGetMalloc), SHFOLDER y la versión de Windows (un programa de
 * consola en ANSI: el 98; con __COMPAT_LAYER=WINXPSP3, un XP SP3). Una línea
 * por cosa: la prueba (parte 33) las mira.
 *   INSK32         todo
 *   INSK32 /HIJO   (lo lanza ShellExecuteExW: acaba con el código 7)
 *   INSK32 /XP     la versión, con __COMPAT_LAYER=WINXPSP3
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ins.h"

static int n_cal;
static char cal_primero[64];
static BOOL WINAPI cal_w(WCHAR *s) { if (!n_cal++) strcpy(cal_primero, aa(s)); return TRUE; }
static BOOL WINAPI cal_a(char *s) { if (!n_cal++) strcpy(cal_primero, s); return TRUE; }

static void version(void)
{
	u32 v = GetVersion();
	u8 ex[284];
	memset(ex, 0, sizeof ex);
	*(u32 *)ex = sizeof ex;
	printf("getversion: %u.%u %s %u", v & 0xFF, (v >> 8) & 0xFF, v & 0x80000000u ? "9x" : "nt", v & 0x80000000u ? 0 : v >> 16);
	if (GetVersionExW(ex))
		printf(" | ex: %u.%u %u %u [%s] %u.%u %x %u\n", *(u32 *)(ex + 4), *(u32 *)(ex + 8), *(u32 *)(ex + 12), *(u32 *)(ex + 16),
		       aa((WCHAR *)(ex + 20)), *(u16 *)(ex + 20 + 256), *(u16 *)(ex + 22 + 256), *(u16 *)(ex + 24 + 256), ex[26 + 256]);
	else
		printf(" | ex: 0 %u\n", GetLastError());
}

int main(int argc, char **argv)
{
	WCHAR w[300], w2[300];
	char b[300];
	u32 n, r, e;
	HANDLE h;
	if (argc > 1 && !strcmp(argv[1], "/HIJO"))
		return 7;
	if (argc > 1 && !strcmp(argv[1], "/XP")) {
		SetEnvironmentVariableA("__COMPAT_LAYER", "WinXPSp3");
		version();
		printf("FIN INSK32 /XP\n");
		return 0;
	}
	version();
	/* ---- KERNEL32 ---- */
	{
		WCHAR *p = lstrcpynW(w, W("Hola mundo"), 5);
		printf("lstrcpynw: [%s] %d %s\n", aa(w), p == w, lstrcpynW(w, 0, 5) ? "algo" : "nulo");
	}
	DeleteFileA("C:\\JUEGOS\\INS.INI");
	r = WritePrivateProfileStringW(W("Instalación"), W("Señal"), W("Año €"), W("C:\\JUEGOS\\INS.INI"));
	n = GetPrivateProfileStringW(W("Instalación"), W("Señal"), W("no"), w, 300, W("C:\\JUEGOS\\INS.INI"));
	printf("privateprofilew: %u %u %s", r, n, hx(w, 8));
	WritePrivateProfileStringW(W("Instalación"), W("Señal"), 0, W("C:\\JUEGOS\\INS.INI"));
	n = GetPrivateProfileStringW(W("Instalación"), W("Señal"), W("borrada"), w, 300, W("C:\\JUEGOS\\INS.INI"));
	printf(" | borrar: %u [%s]\n", n, aa(w));
	r = WriteProfileStringW(W("HispaIns"), W("clave"), W("valor"));
	n = GetProfileStringW(W("HispaIns"), W("clave"), W("no"), w, 300);
	printf("profilew: %u %u [%s]", r, n, aa(w));
	WriteProfileStringW(W("HispaIns"), 0, 0);
	n = GetProfileStringW(W("HispaIns"), W("clave"), W("sin"), w, 300);
	printf(" | seccion_borrada: [%s]\n", aa(w));
	SetLastError(0);
	h = OpenMutexW(0x1F0001, FALSE, W("Global\\HispaInsNoHay"));
	e = GetLastError();
	{
		HANDLE m = CreateMutexW(0, FALSE, W("Global\\HispaInsMutex")), o = OpenMutexW(0x1F0001, FALSE, W("Global\\HispaInsMutex"));
		printf("openmutexw: %s %u | creado: %s %s\n", h ? "algo" : "nulo", e, m ? "si" : "no", o ? "abre" : "no_abre");
	}
	{
		u16 a = GlobalAddAtomW(W("Átomo de instalación")), f = GlobalFindAtomW(W("átomo de instalación"));
		n = GlobalGetAtomNameW(a, w, 300);
		printf("globalatomw: %s %s %u %s\n", a >= 0xC000 ? "si" : "no", a == f ? "igual" : "distinto", n, hx(w, 2));
	}
	n = GetWindowsDirectoryW(w, 300);
	r = GetWindowsDirectoryW(w2, 3);
	printf("windowsdirectoryw: %u [%s] | corto: %u\n", n, aa(w), r);
	n = GetShortPathNameW(W("C:\\JUEGOS\\INSK32.EXE"), w, 300);
	r = GetShortPathNameW(W("C:\\JUEGOS\\NOHAY.EXE"), w2, 300);
	e = GetLastError();
	printf("shortpathnamew: %u [%s] | nohay: %u %u\n", n, aa(w), r, e);
	{
		u32 spc = 0, bps = 0, li = 0, to = 0;
		r = GetDiskFreeSpaceW(W("C:\\"), &spc, &bps, &li, &to);
		printf("diskfreespacew: %u %u %s\n", r, bps, to ? "con_total" : "sin_total");
	}
	n = 2;
	r = GetComputerNameW(w, &n);
	e = GetLastError();
	printf("computernamew: corto %u %u %s", r, e, n > 2 ? "pide_mas" : "no");
	n = 300;
	r = GetComputerNameW(w, &n);
	printf(" | %u %s\n", r, n == strlen(aa(w)) && n ? "su_largo" : "mal");
	/* los calendarios */
	n_cal = 0;
	r = EnumCalendarInfoW(cal_w, 0x0C0A, 0xFFFFFFFF, 4);
	printf("enumcalendarinfow: era %u %d [%s]", r, n_cal, cal_primero);
	n_cal = 0;
	r = EnumCalendarInfoW(cal_w, 0x0C0A, 1, 5);
	printf(" | corta %u %d [%s]", r, n_cal, cal_primero);
	n_cal = 0;
	r = EnumCalendarInfoW(cal_w, 0x0C0A, 1, 7);
	printf(" | dia1 %u [%s]", r, cal_primero);
	n_cal = 0;
	r = EnumCalendarInfoW(cal_w, 0x0C0A, 1, 999);
	e = GetLastError();
	printf(" | malo %u %u", r, e);
	n_cal = 0;
	r = EnumCalendarInfoA(cal_a, 0x0C0A, 1, 32);
	printf(" | a %u [%s]", r, cal_primero);
	{
		u32 v = 0;
		r = GetCalendarInfoW(0x0C0A, 1, 48 | 0x20000000, 0, 0, &v);
		printf(" | twodigit %u %u\n", r, v);
	}
	r = SetThreadLocale(0x0409);
	n = GetThreadLocale();
	SetLastError(0);
	printf("setthreadlocale: %u %04x", r, n);
	r = SetThreadLocale(0);
	e = GetLastError();
	SetThreadLocale(0x0C0A);
	printf(" | malo %u %u | vuelve %04x\n", r, e, GetThreadLocale());
	/* OVERLAPPED: escribir en el 10, leer de ahí, pasarse del final */
	{
		OVERLAPPED ov;
		HANDLE ev = CreateEventA(0, TRUE, FALSE, 0);
		char t[32];
		u32 hecho = 0;
		h = CreateFileA("C:\\JUEGOS\\OVER.DAT", 0xC0000000, 0, 0, 2, 0x80, 0);
		WriteFile(h, "0123456789", 10, &n, 0);
		memset(&ov, 0, sizeof ov);
		ov.desp = 10;
		ov.evento = ev;
		r = WriteFile(h, "ABCDE", 5, &n, &ov);
		printf("overlapped_escribe: %u %u %u", r, WaitForSingleObject(ev, 0), GetOverlappedResult(h, &ov, &hecho, FALSE));
		printf(" %u", hecho);
		memset(&ov, 0, sizeof ov);
		ov.desp = 8;
		memset(t, 0, sizeof t);
		r = ReadFile(h, t, 4, &n, &ov);
		GetOverlappedResult(h, &ov, &hecho, TRUE);
		printf(" | lee %u %u [%s]", r, hecho, t);
		memset(&ov, 0, sizeof ov);
		ov.desp = 100;
		r = ReadFile(h, t, 4, &n, &ov);
		e = GetLastError();
		printf(" | fin %u %u", r, e);
		r = GetOverlappedResult(h, &ov, &hecho, FALSE);
		e = GetLastError();
		printf(" %u %u", r, e);
		ov.interno = 0x103;
		r = GetOverlappedResult(h, &ov, &hecho, FALSE);
		e = GetLastError();
		printf(" | pendiente %u %u\n", r, e);
		/* las tuberías con nombre: no las hay */
		{
			HANDLE p = CreateNamedPipeW(W("\\\\.\\pipe\\HispaIns"), 3, 0, 1, 512, 512, 0, 0);
			u32 e1 = GetLastError(), e2, e3, e4, e5;
			HANDLE p2 = CreateNamedPipeW(W("C:\\tuberia"), 3, 0, 1, 512, 512, 0, 0);
			e2 = GetLastError();
			r = TransactNamedPipe(h, t, 4, t, 4, &n, 0);
			e3 = GetLastError();
			n = SetNamedPipeHandleState((HANDLE)0x7777, 0, 0, 0);
			e4 = GetLastError();
			e5 = WaitNamedPipeW(W("\\\\.\\pipe\\HispaIns"), 100);
			printf("namedpipe: %s %u | nombre_malo: %s %u | transact: %u %u | setstate: %u %u | wait: %u %u", p == (HANDLE)-1 ? "invalido" : "algo", e1,
			       p2 == (HANDLE)-1 ? "invalido" : "algo", e2, r, e3, n, e4, e5, GetLastError());
			r = CallNamedPipeA("\\\\.\\pipe\\HispaIns", t, 4, t, 4, &n, 0);
			printf(" | call: %u %u\n", r, GetLastError());
		}
		CloseHandle(h);
		DeleteFileA("C:\\JUEGOS\\OVER.DAT");
	}
	/* ---- ADVAPI32 ---- */
	{
		u32 luid[2] = { 0, 0 };
		r = LookupPrivilegeValueW(0, W("SeShutdownPrivilege"), luid);
		printf("lookupprivilegevaluew: %u %u", r, luid[0]);
		n = 2;
		r = GetUserNameW(w, &n);
		e = GetLastError();
		printf(" | getusernamew: corto %u %u %s", r, e, n > 2 ? "pide_mas" : "no");
		n = 300;
		r = GetUserNameW(w, &n);
		printf(" | %u %s\n", r, n == strlen(aa(w)) + 1 ? "con_el_0" : "mal");
	}
	/* ---- VERSION ---- */
	{
		u32 t = GetFileVersionInfoSizeW(W("C:\\JUEGOS\\INSK32.EXE"), &n), l;
		static u8 blq[4096];
		void *p;
		r = GetFileVersionInfoW(W("C:\\JUEGOS\\INSK32.EXE"), 0, sizeof blq, blq);
		printf("versioninfo: %s %u", t > 100 ? "tam" : "sin", r);
		if (VerQueryValueW(blq, W("\\"), &p, &l))
			printf(" | fija %08x %08x %08x %u", ((u32 *)p)[0], ((u32 *)p)[2], ((u32 *)p)[3], l);
		if (VerQueryValueW(blq, W("\\VarFileInfo\\Translation"), &p, &l))
			printf(" | traduccion %04x %04x %u", ((u16 *)p)[0], ((u16 *)p)[1], l);
		if (VerQueryValueW(blq, W("\\StringFileInfo\\0c0a04b0\\FileDescription"), &p, &l))
			printf(" | texto [%s] %u", aa(p), l);
		r = VerQueryValueW(blq, W("\\StringFileInfo\\0C0A04B0\\NoHay"), &p, &l);
		printf(" | nohay %u %u\n", r, GetLastError());
		t = GetFileVersionInfoSizeA("C:\\JUEGOS\\INSK32.EXE", &n);
		memset(blq, 0, sizeof blq);
		GetFileVersionInfoA("C:\\JUEGOS\\INSK32.EXE", 0, t, blq);
		if (VerQueryValueA(blq, "\\StringFileInfo\\0C0A04B0\\ProductName", &p, &l))
			printf("versioninfo_a: [%s] %u", (char *)p, l);
		if (VerQueryValueA(blq, "\\StringFileInfo\\0C0A04B0\\FileVersion", &p, &l))
			printf(" [%s]", (char *)p);
		t = GetFileVersionInfoSizeW(W("C:\\JUEGOS\\HILOS.EXE"), &n);
		e = GetLastError();
		printf(" | sin_recurso: %u %u", t, e);
		t = GetFileVersionInfoSizeW(W("C:\\JUEGOS\\NOHAY.EXE"), &n);
		e = GetLastError();
		printf(" | nohay: %u %u\n", t, e);
		/* las de dentro: en la carpeta del sistema */
		GetWindowsDirectoryA(b, sizeof b);
		strcat(b, "\\shfolder.dll");
		memset(blq, 0, sizeof blq);
		r = GetFileVersionInfoA(b, 0, sizeof blq, blq);
		if (r && VerQueryValueA(blq, "\\", &p, &l))
			printf("shfolder: %u %08x %08x", r, ((u32 *)p)[2], ((u32 *)p)[3]);
		else
			printf("shfolder: %u %u", r, GetLastError());
		GetWindowsDirectoryA(b, sizeof b);
		strcat(b, "\\KERNEL32.DLL");
		memset(blq, 0, sizeof blq);
		if (GetFileVersionInfoA(b, 0, sizeof blq, blq) && VerQueryValueA(blq, "\\", &p, &l))
			printf(" | kernel32 %08x %08x", ((u32 *)p)[2], ((u32 *)p)[3]);
		r = GetFileVersionInfoA("C:\\JUEGOS\\KERNEL32.DLL", 0, sizeof blq, blq);
		printf(" | fuera_del_sistema %u %u", r, GetLastError());
		{
			HMODULE m;
			GetWindowsDirectoryA(b, sizeof b);
			strcat(b, "\\SHFOLDER.DLL");
			m = LoadLibraryA(b);
			p = m ? GetProcAddress(m, "SHGetFolderPathW") : 0;
			printf(" | loadlibrary %s %s", m ? "si" : "no", p ? "SHGetFolderPathW" : "nulo");
			if (p) {
				r = ((int (WINAPI *)(HWND, int, HANDLE, u32, WCHAR *))p)(0, 2 | 0x8000, 0, 0, w);   /* CSIDL_PROGRAMS, que la haga */
				printf(" | programas %u %s\n", r, GetFileAttributesW(w) & 0x10 ? "existe" : "no");
			} else
				printf("\n");
		}
	}
	/* ---- MPR: sin red de Windows ---- */
	n = 300;
	printf("wnetgetconnectionw: %u", WNetGetConnectionW(W("C:"), w, &n));
	printf(" | nohay %u", WNetGetConnectionW(W("Q:"), w, &n));
	printf(" | universal %u", WNetGetUniversalNameW(W("C:\\JUEGOS\\INSK32.EXE"), 1, w, &n));
	{
		HANDLE en = (HANDLE)1;
		u32 c = 5;
		printf(" | openenum %u %s", WNetOpenEnumW(2, 0, 0, 0, &en), en ? "algo" : "nulo");
		printf(" | enum %u %u | close %u\n", WNetEnumResourceW(0, &c, w, &n), c, WNetCloseEnum(0));
	}
	/* ---- SHELL32 ---- */
	{
		void *l = 0, *ma = 0;
		SHELLEXECUTEINFOW se;
		SHFILEINFOW fi;
		HANDLE ic;
		r = SHGetSpecialFolderLocation(0, 2, &l);
		w[0] = 0;
		n = SHGetPathFromIDListW(l, w);
		printf("pidl: %d %u %s", r, n, w[0] ? "con_ruta" : "sin");
		r = SHGetMalloc(&ma);
		if (!r && ma) {
			void **vt = *(void ***)ma;
			void *x = ((void *(WINAPI *)(void *, u32))vt[3])(ma, 40);
			u32 tam = ((u32 (WINAPI *)(void *, void *))vt[6])(ma, x);
			((void (WINAPI *)(void *, void *))vt[5])(ma, l);
			((void (WINAPI *)(void *, void *))vt[5])(ma, x);
			printf(" | shgetmalloc %d %s %s\n", r, x ? "alloc" : "nulo", tam >= 40 ? "su_tam" : "mal");
		} else
			printf(" | shgetmalloc %d\n", r);
		memset(&se, 0, sizeof se);
		se.tam = sizeof se;
		se.mask = 0x40;                  /* SEE_MASK_NOCLOSEPROCESS */
		se.f = W("C:\\JUEGOS\\INSK32.EXE");
		se.p = W("/HIJO");
		se.show = 1;
		r = ShellExecuteExW(&se);
		n = 0;
		if (r && se.proc) {
			WaitForSingleObject(se.proc, 20000);
			GetExitCodeProcess(se.proc, &n);
		}
		printf("shellexecuteexw: %u %s %s %u", r, (u32)se.inst > 32 ? "inst" : "error", se.proc ? "proceso" : "sin", n);
		r = (u32)ShellExecuteW(0, W("open"), W("C:\\JUEGOS\\NOHAY.EXE"), 0, 0, 1);
		printf(" | nohay %u", r);
		{
			HANDLE f = CreateFileA("C:\\JUEGOS\\RARO.XYZ", 0x40000000, 0, 0, 2, 0x80, 0);
			CloseHandle(f);
		}
		r = (u32)ShellExecuteW(0, 0, W("C:\\JUEGOS\\RARO.XYZ"), 0, 0, 1);
		printf(" | sin_asociacion %u", r);
		r = (u32)ShellExecuteW(0, W("print"), W("C:\\JUEGOS\\RARO.XYZ"), 0, 0, 1);
		printf(" | verbo %u\n", r);
		DeleteFileA("C:\\JUEGOS\\RARO.XYZ");
		memset(&fi, 0, sizeof fi);
		r = SHGetFileInfoW(W("C:\\JUEGOS\\INSK32.EXE"), 0, &fi, sizeof fi, 0x200 | 0x400 | 0x800);
		printf("shgetfileinfow: %u [%s] [%s] %08x", r, aa(fi.nombre), aa(fi.tipo), fi.at);
		r = SHGetFileInfoW(W("C:\\JUEGOS"), 0, &fi, sizeof fi, 0x400);
		printf(" | carpeta %u [%s]", r, aa(fi.tipo));
		r = SHGetFileInfoW(W("nada.txt"), 0x80, &fi, sizeof fi, 0x400 | 0x10);
		printf(" | atributos %u [%s]", r, aa(fi.tipo));
		r = SHGetFileInfoW(W("C:\\JUEGOS\\NOHAY.EXE"), 0, &fi, sizeof fi, 0x400);
		printf(" | nohay %u", r);
		r = SHGetFileInfoW(W("C:\\JUEGOS\\INSK32.EXE"), 0, &fi, sizeof fi, 0x100);
		printf(" | icono %u %s\n", r, fi.ic ? "si" : "no");
		n = (u32)ExtractIconW(0, W("C:\\JUEGOS\\INSK32.EXE"), 0xFFFFFFFF);
		ic = ExtractIconW(0, W("C:\\JUEGOS\\INSK32.EXE"), 0);
		printf("extracticonw: %u %s", n, ic && (u32)ic != 1 ? "icono" : "nada");
		printf(" | otro %s", ExtractIconW(0, W("C:\\JUEGOS\\INSK32.EXE"), 5) ? "algo" : "nulo");
		printf(" | sin_iconos %u", (u32)ExtractIconW(0, W("C:\\JUEGOS\\HILOS.EXE"), 0xFFFFFFFF));
		printf(" | texto %u\n", (u32)ExtractIconW(0, W("C:\\JUEGOS\\INS.INI"), 0));
	}
	printf("FIN INSK32\n");
	return 0;
}
