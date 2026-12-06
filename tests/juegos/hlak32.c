/* HLAK32.EXE - (HL-ANTOLOGÍA) prueba de lo de KERNEL32 (y SystemFunction036
 * de ADVAPI32) que pedía el Half-Life 1 «Anthology» de Carlos: los tiempos
 * del proceso y de los hilos, FoldStringW, Encode/DecodePointer,
 * DeviceIoControl, HeapWalk, Get/SetThreadContext, GetModuleHandleExW,
 * GetSystemPowerStatus, FormatMessageW, lo del procesador, FindFirstFileExW,
 * las fechas en W, SystemTimeToTzSpecificLocalTime, PeekNamedPipe, los mapas
 * en W, VerSetConditionMask y VerifyVersionInfoW, GetProcessId, la foto de
 * los módulos, GetSystemDirectoryW, GetPrivateProfileStringW, la memoria del
 * propio proceso (y la de otro, no), CreateProcessW con CREATE_SUSPENDED y
 * TerminateProcess de un hijo, las colas de temporizadores, las esperas con
 * aviso, QueueUserWorkItem, las SList y FreeLibraryAndExitThread. Con
 * «/HIJO», el hijo de la prueba de CREATE_SUSPENDED. Una línea por cosa: la
 * prueba (parte 33) las mira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hla.h"

static volatile i32 cuenta, fuera_tiempo, sl_hechos;
static HANDLE ev;
static u64 v64(FILETIME f) { return (u64)f.hi << 32 | f.lo; }
static u32 WINAPI ocupado(void *a) { u32 t = GetTickCount(); (void)a; while (GetTickCount() - t < 150) ; return 5; }
static u32 WINAPI espera_ev(void *a) { WaitForSingleObject((HANDLE)a, INFINITE); return 0; }
static void WINAPI tic(void *a, u8 f) { (void)f; InterlockedIncrement((volatile i32 *)a); }
static void WINAPI una_vez(void *a, u8 f) { (void)f; SetEvent((HANDLE)a); }
static void WINAPI aviso(void *a, u8 f) { (void)a; if (f) InterlockedIncrement(&fuera_tiempo); else InterlockedIncrement(&cuenta); }
static u32 WINAPI trabajo(void *a) { SetEvent((HANDLE)a); return 0; }
static u32 WINAPI libera(void *a) { FreeLibraryAndExitThread((HMODULE)a, 77); return 0; }
static SLIST_HEADER pila_sl;
static u32 WINAPI empuja(void *a)
{
	SLIST_ENTRY *e = a;
	int k;
	for (k = 0; k < 1000; k++)
		InterlockedPushEntrySList(&pila_sl, &e[k]);
	InterlockedIncrement(&sl_hechos);
	return 0;
}

int main(int argc, char **argv)
{
	FILETIME c, e, k, u, c2, e2, k2, u2;
	WCHAR wb[128];
	char b[300];
	int n, r;
	if (argc > 1 && !strcmp(argv[1], "/HIJO")) {
		FILE *f = fopen("C:\\JUEGOS\\HLAHIJO.TXT", "w");
		fprintf(f, "el hijo ha corrido\n");
		fclose(f);
		return 42;
	}
	/* ---- los tiempos ---- */
	r = GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
	{ u32 t = GetTickCount(); while (GetTickCount() - t < 400) ; }
	GetProcessTimes(GetCurrentProcess(), &c2, &e2, &k2, &u2);
	printf("processtimes: %d %s %s %s\n", r, v64(c) && v64(c) == v64(c2) ? "creado" : "MAL", !v64(e) && !v64(k) ? "nucleo0" : "MAL", v64(u2) >= v64(u) + 2000000 ? "usuario_sube" : "MAL");
	r = GetProcessTimes((HANDLE)0x5555, &c, &e, &k, &u);
	printf("processtimes_malo: %d %u\n", r, GetLastError());
	r = GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u);
	printf("threadtimes: %d %s\n", r, v64(u) >= 2000000 ? "sube" : "MAL");
	{
		HANDLE h = CreateThread(0, 0, ocupado, 0, 0, 0);
		WaitForSingleObject(h, INFINITE);
		r = GetThreadTimes(h, &c, &e, &k, &u);
		printf("threadtimes_acabado: %d %s %s\n", r, v64(e) >= v64(c) && v64(e) ? "con_fin" : "MAL", v64(u) >= 500000 ? "corrio" : "MAL");
		CloseHandle(h);
	}
	/* ---- FoldStringW ---- */
	{
		WCHAR d[16];
		int a1, a2, a3, a4, a5, a6, a7, a8, i;
		char t1[8];
		a1 = FoldStringW(0x80, W("\u00B2\u00B3\u0663"), 3, d, 16);          /* MAP_FOLDDIGITS */
		for (i = 0; i < a1; i++) t1[i] = (char)d[i];
		t1[a1] = 0;
		a2 = FoldStringW(0x40, W("\u00E1"), 1, d, 16);                      /* MAP_COMPOSITE */
		printf("foldstring: %s | %d %x %x", t1, a2, d[0], d[1]);
		a3 = FoldStringW(0x20, d, 2, d + 4, 8);                              /* MAP_PRECOMPOSED */
		printf(" | %d %x", a3, d[4]);
		a4 = FoldStringW(0x2000, W("\u00E6\u00DF"), 2, d, 16);              /* MAP_EXPAND_LIGATURES */
		d[a4] = 0;
		printf(" | %s", aa(d));
		a5 = FoldStringW(0x10, W("\uFF21\uFF22"), 2, d, 16);                /* MAP_FOLDCZONE */
		d[a5] = 0;
		printf(" | %s", aa(d));
		a6 = FoldStringW(0x60, W("a"), 1, d, 16);
		printf(" | %d %u", a6, GetLastError());
		a7 = FoldStringW(0x2000, W("\u00E6\u00E6"), 2, d, 3);
		printf(" | %d %u", a7, GetLastError());
		a8 = FoldStringW(0x80, W("hola"), -1, 0, 0);
		printf(" | %d\n", a8);
	}
	/* ---- EncodePointer y DecodePointer ---- */
	{
		void *p = (void *)&cuenta, *x = EncodePointer(p);
		printf("encodepointer: %s %s %s\n", x != p ? "distinto" : "MAL", DecodePointer(x) == p ? "vuelve" : "MAL", EncodePointer(0) ? "nulo_tambien" : "MAL");
	}
	/* ---- DeviceIoControl ---- */
	{
		HANDLE f = CreateFileA("C:\\JUEGOS\\HLAK32.EXE", 0x80000000, 1, 0, 3, 0, 0);
		u32 h = 99;
		r = DeviceIoControl(f, 0x70000, 0, 0, b, 64, &h, 0);
		printf("deviceiocontrol: %d %u %u", r, GetLastError(), h);
		r = DeviceIoControl((HANDLE)0x5555, 0x70000, 0, 0, b, 64, &h, 0);
		printf(" | %d %u\n", r, GetLastError());
		CloseHandle(f);
	}
	/* ---- HeapWalk ---- */
	{
		void *p = HeapAlloc(GetProcessHeap(), 0, 1234);
		PROCESS_HEAP_ENTRY he;
		int region = 0, visto = 0, vueltas = 0;
		memset(&he, 0, sizeof he);
		while (HeapWalk(GetProcessHeap(), &he) && vueltas++ < 100000) {
			if (he.banderas & 1)
				region = 1;
			if (he.dato == p && (he.banderas & 4) && he.tam == 1234)
				visto = 1;
		}
		printf("heapwalk: %s %s %u\n", region ? "region" : "MAL", visto ? "encontrado" : "MAL", GetLastError());
		HeapFree(GetProcessHeap(), 0, p);
	}
	/* ---- Get/SetThreadContext ---- */
	{
		CONTEXT x;
		HANDLE h;
		memset(&x, 0, sizeof x);
		x.ContextFlags = 0x10007;
		r = GetThreadContext(GetCurrentThread(), &x);
		printf("threadcontext: %d %x %s", r, x.SegCs, x.Esp && x.Eip ? "con_pila" : "MAL");
		ev = CreateEventA(0, TRUE, FALSE, 0);
		h = CreateThread(0, 0, espera_ev, ev, 0, 0);
		r = GetThreadContext(h, &x);
		printf(" | otro: %d %u", r, GetLastError());
		r = SetThreadContext(GetCurrentThread(), &x);
		printf(" | set: %d %u\n", r, GetLastError());
		SetEvent(ev);
		WaitForSingleObject(h, INFINITE);
		CloseHandle(h);
	}
	/* ---- GetModuleHandleExW, OutputDebugStringW ---- */
	{
		HMODULE m = 0;
		r = GetModuleHandleExW(0, W("KERNEL32.DLL"), &m);
		printf("getmodulehandleex: %d %s", r, m == GetModuleHandleA("KERNEL32.DLL") ? "la_misma" : "MAL");
		r = GetModuleHandleExW(4 | 2, (const WCHAR *)(void *)main, &m);
		printf(" | direccion: %d %s", r, m == GetModuleHandleA(0) ? "el_exe" : "MAL");
		r = GetModuleHandleExW(0, W("NOHAY.DLL"), &m);
		printf(" | %d %u %s", r, GetLastError(), m ? "MAL" : "nulo");
		r = GetModuleHandleExW(3, 0, &m);
		printf(" | %d %u\n", r, GetLastError());
		OutputDebugStringW(W("depuración en Unicode"));
		printf("outputdebugstringw: si\n");
	}
	/* ---- GetSystemPowerStatus ---- */
	{
		SYSTEM_POWER_STATUS s;
		memset(&s, 0x77, sizeof s);
		r = GetSystemPowerStatus(&s);
		printf("powerstatus: %d %u %u %u %u\n", r, s.ca, s.bandera, s.pct, s.sistema);
	}
	/* ---- FormatMessageW ---- */
	{
		u32 args[2] = { (u32)W("uno"), 7 };
		WCHAR *pp = 0;
		n = FormatMessageW(0x1000 | 0x200, 0, 2, 0, wb, 128, 0);
		{ int i; for (i = 0; wb[i]; i++) if (wb[i] == '\r' || wb[i] == '\n') { wb[i] = 0; break; } }
		printf("formatmessagew: %d [%s]", n, aa(wb));
		n = FormatMessageW(0x400 | 0x2000, W("%1 y %2!d!%%"), 0, 0, wb, 128, args);
		printf(" | %d [%s]", n, aa(wb));
		n = FormatMessageW(0x400 | 0x200, W("%1 sin"), 0, 0, wb, 128, 0);
		printf(" | %d [%s]", n, aa(wb));
		n = FormatMessageW(0x1000 | 0x100 | 0x200, 0, 5, 0, (WCHAR *)&pp, 0, 0);
		printf(" | %d %s\n", n, pp && pp[0] ? "reservado" : "MAL");
		LocalFree(pp);
	}
	/* ---- el procesador ---- */
	{
		u32 nodo = 9, t = 0, bl[18];
		r = GetNumaHighestNodeNumber(&nodo);
		printf("numa: %d %u", r, nodo);
		r = GetLogicalProcessorInformation(0, &t);
		printf(" | lpi: %d %u %u", r, GetLastError(), t);
		r = GetLogicalProcessorInformation(bl, &t);
		printf(" | %d %u %u %u\n", r, t, bl[0], bl[1]);
	}
	/* ---- FindFirstFileExW ---- */
	{
		WIN32_FIND_DATAW d;
		HANDLE h = FindFirstFileExW(W("C:\\JUEGOS\\HLAK32.EXE"), 1, &d, 0, 0, 0);
		printf("findfirstfileex: %s %s %s", h != (HANDLE)-1 ? "si" : "MAL", aa(d.nombre), d.corto[0] ? "MAL" : "sin_corto");
		if (h != (HANDLE)-1)
			FindClose(h);
		h = FindFirstFileExW(W("C:\\JUEGOS\\*"), 0, &d, 2, 0, 0);
		printf(" | aparatos: %s %u\n", h == (HANDLE)-1 ? "no" : "MAL", GetLastError());
	}
	/* ---- las fechas y horas en W ---- */
	{
		SYSTEMTIME s = { 2026, 12, 0, 6, 9, 5, 7, 0 };
		n = GetDateFormatW(0x400, 0, &s, W("yyyy'-'MM'-'dd"), wb, 128);
		printf("dateformatw: %d [%s]", n, aa(wb));
		n = GetDateFormatW(0x400, 2, &s, 0, wb, 128);
		printf(" [%s]", aa(wb));
		n = GetDateFormatW(0x400, 0, &s, W("ddd d MMM yy"), wb, 128);
		printf(" [%s]", aa(wb));
		n = GetDateFormatW(0x400, 0, &s, W("dd/MM/yyyy"), wb, 5);
		printf(" | %d %u\n", n, GetLastError());
		n = GetTimeFormatW(0x400, 0, &s, W("HH':'mm"), wb, 128);
		printf("timeformatw: %d [%s]", n, aa(wb));
		n = GetTimeFormatW(0x400, 2, &s, 0, wb, 128);
		printf(" [%s]", aa(wb));
		n = GetTimeFormatW(0x400, 0, &s, W("h:mm:ss tt"), wb, 128);
		printf(" [%s] %d\n", aa(wb), GetTimeFormatW(0x400, 0, &s, 0, 0, 0));
	}
	/* ---- SystemTimeToTzSpecificLocalTime: Madrid (UTC+1, verano UTC+2) ---- */
	{
		TIME_ZONE_INFORMATION z;
		SYSTEMTIME ver = { 2026, 7, 0, 1, 10, 0, 0, 0 }, inv = { 2026, 12, 0, 6, 10, 0, 0, 0 }, l;
		memset(&z, 0, sizeof z);
		z.bias = -60;
		z.f1.m = 10; z.f1.ds = 0; z.f1.d = 5; z.f1.h = 3;   /* acaba el verano: el último domingo de octubre, a las 3 */
		z.f2.m = 3; z.f2.ds = 0; z.f2.d = 5; z.f2.h = 2;    /* empieza: el último domingo de marzo, a las 2 */
		z.b2 = -60;
		r = SystemTimeToTzSpecificLocalTime(&z, &ver, &l);
		printf("tzlocal: %d %u:%02u", r, l.h, l.mi);
		SystemTimeToTzSpecificLocalTime(&z, &inv, &l);
		printf(" %u:%02u", l.h, l.mi);
		SystemTimeToTzSpecificLocalTime(0, &inv, &l);
		printf(" sin_zona %u:%02u\n", l.h, l.mi);
	}
	/* ---- PeekNamedPipe ---- */
	{
		HANDLE f = CreateFileA("C:\\JUEGOS\\HLAK32.EXE", 0x80000000, 1, 0, 3, 0, 0);
		u32 hay = 9;
		r = PeekNamedPipe(f, 0, 0, 0, &hay, 0);
		printf("peeknamedpipe: %d %u %u\n", r, GetLastError(), hay);
		CloseHandle(f);
	}
	/* ---- los mapas en W ---- */
	{
		HANDLE m = CreateFileMappingW((HANDLE)-1, 0, 4, 0, 4096, W("HLAMAPA"));
		char *p = MapViewOfFileEx(m, 2, 0, 0, 0, 0), *q;
		strcpy(p, "en el mapa");
		q = MapViewOfFileEx(m, 2, 0, 0, 0, (void *)0x12340000);
		printf("filemappingw: %s %s", m ? "si" : "MAL", p ? p : "MAL");
		printf(" | otro_sitio: %s %u\n", q ? "MAL" : "nulo", GetLastError());
	}
	/* ---- la versión ---- */
	{
		OSVERSIONINFOEXW v;
		u64 m = VerSetConditionMask(0, 2, 3);
		m = VerSetConditionMask(m, 1, 3);
		printf("versetconditionmask: %x", (u32)m);
		memset(&v, 0, sizeof v);
		v.tam = sizeof v;
		v.mayor = 4; v.menor = 10;
		r = VerifyVersionInfoW(&v, 3, m);
		printf(" | 4.10: %d", r);
		v.mayor = 6; v.menor = 1;
		r = VerifyVersionInfoW(&v, 3, m);
		printf(" | 6.1: %d %u\n", r, GetLastError());
	}
	/* ---- GetProcessId, la foto de los módulos ---- */
	{
		HANDLE s;
		MODULEENTRY32W me;
		int cuantos = 0, k32 = 0, crt = 0;
		char primero[64] = "";
		printf("processid: %s", GetProcessId(GetCurrentProcess()) == GetCurrentProcessId() ? "igual" : "MAL");
		n = (int)GetProcessId((HANDLE)0x5555);
		printf(" | %u %u\n", (u32)n, GetLastError());
		s = CreateToolhelp32Snapshot(8, 0);
		me.tam = sizeof me;
		for (r = Module32FirstW(s, &me); r; r = Module32NextW(s, &me)) {
			if (!cuantos)
				strcpy(primero, aa(me.modulo));
			if (!strcmp(aa(me.modulo), "KERNEL32.DLL")) k32 = 1;
			if (!strcmp(aa(me.modulo), "MSVCRT.DLL") && me.h == GetModuleHandleA("MSVCRT.DLL")) crt = 1;
			cuantos++;
		}
		printf("toolhelp: %s %s %s %s %u", primero, cuantos >= 3 ? "varios" : "MAL", k32 ? "kernel32" : "MAL", crt ? "msvcrt" : "MAL", GetLastError());
		CloseHandle(s);
		s = CreateToolhelp32Snapshot(8, 9999);
		printf(" | otro: %s %u\n", s == (HANDLE)-1 ? "no" : "MAL", GetLastError());
	}
	/* ---- GetSystemDirectoryW, GetPrivateProfileStringW ---- */
	{
		char a[200];
		GetSystemDirectoryA(a, sizeof a);
		n = GetSystemDirectoryW(wb, 128);
		printf("systemdirectoryw: %s %d", !strcmp(aa(wb), a) ? "igual" : "MAL", n == (int)strlen(a));
		printf(" | %u\n", GetSystemDirectoryW(wb, 2));
		WritePrivateProfileStringA("seccion", "clave", "valor", "C:\\JUEGOS\\HLA.INI");
		n = GetPrivateProfileStringW(W("seccion"), W("clave"), W("nada"), wb, 128, W("C:\\JUEGOS\\HLA.INI"));
		printf("privateprofilestringw: %d [%s]", n, aa(wb));
		n = GetPrivateProfileStringW(W("seccion"), W("otra"), W("defecto"), wb, 128, W("C:\\JUEGOS\\HLA.INI"));
		printf(" [%s]", aa(wb));
		n = GetPrivateProfileStringW(0, 0, W(""), wb, 128, W("C:\\JUEGOS\\HLA.INI"));
		printf(" secciones %d [%s] %u\n", n, aa(wb), wb[n + 1]);
	}
	/* ---- la memoria del propio proceso (y la de otro, no) ---- */
	{
		char *p = VirtualAllocEx(GetCurrentProcess(), 0, 4096, 0x3000, 4), t[8];
		u32 h = 0;
		MEMORY_BASIC_INFORMATION mi;
		r = WriteProcessMemory(GetCurrentProcess(), p, "hola", 5, &h);
		printf("processmemory: %s %d %u", p ? "si" : "MAL", r, h);
		r = ReadProcessMemory(GetCurrentProcess(), p, t, 5, &h);
		printf(" [%s] %d", t, r);
		r = ReadProcessMemory(GetCurrentProcess(), (void *)0x6FFF0000, t, 5, &h);
		printf(" | sin_memoria: %d %u %u", r, GetLastError(), h);
		VirtualQueryEx(GetCurrentProcess(), p, &mi, sizeof mi);
		printf(" | %x %d\n", mi.estado, FlushInstructionCache(GetCurrentProcess(), p, 5));
	}
	/* ---- CreateProcessW con CREATE_SUSPENDED, y TerminateProcess de un hijo ---- */
	{
		PROCESS_INFORMATION pi;
		STARTUPINFOW si;
		WCHAR l[80];
		u32 cod = 0;
		const WCHAR *o = W("C:\\JUEGOS\\HLAK32.EXE /HIJO");
		int i;
		for (i = 0; o[i]; i++) l[i] = o[i];
		l[i] = 0;
		remove("C:\\JUEGOS\\HLAHIJO.TXT");
		memset(&si, 0, sizeof si);
		si.cb = sizeof si;
		memset(&pi, 0, sizeof pi);
		r = CreateProcessW(0, l, 0, 0, FALSE, 4, 0, 0, &si, &pi);
		if (!r)
			printf("createprocessw_error: %u\n", GetLastError());
		Sleep(1500);
		printf("createprocessw: %d %s", r, GetFileAttributesA("C:\\JUEGOS\\HLAHIJO.TXT") == 0xFFFFFFFF ? "espera" : "MAL_YA_HA_CORRIDO");
		r = ReadProcessMemory(pi.proc, (void *)0x400000, l, 2, 0);
		printf(" | memoria_del_hijo: %d %u", r, GetLastError());
		printf(" | pid: %s", GetProcessId(pi.proc) == pi.pid ? "el_suyo" : "MAL");
		printf(" | resume: %u", ResumeThread(pi.hilo));
		r = WaitForSingleObject(pi.proc, 20000);
		GetExitCodeProcess(pi.proc, &cod);
		printf(" | %d %u %s %u\n", r, cod, GetFileAttributesA("C:\\JUEGOS\\HLAHIJO.TXT") != 0xFFFFFFFF ? "ha_corrido" : "MAL", WaitForSingleObject(pi.hilo, 0));
		CloseHandle(pi.proc);
		CloseHandle(pi.hilo);
		for (i = 0; o[i]; i++) l[i] = o[i];
		l[i] = 0;
		remove("C:\\JUEGOS\\HLAHIJO.TXT");
		r = CreateProcessW(0, l, 0, 0, FALSE, 4, 0, 0, &si, &pi);
		Sleep(500);
		r = TerminateProcess(pi.proc, 7);
		GetExitCodeProcess(pi.proc, &cod);
		{
			u32 w = WaitForSingleObject(pi.proc, 5000);
			Sleep(1000);
			/* (el núcleo escribe «^C» en la consola al acabar al hijo: la línea, aparte) */
			printf("\nterminateprocess: %d %u %u %s\n", r, cod, w, GetFileAttributesA("C:\\JUEGOS\\HLAHIJO.TXT") == 0xFFFFFFFF ? "no_corrio" : "MAL");
		}
		CloseHandle(pi.proc);
		CloseHandle(pi.hilo);
	}
	/* ---- las colas de temporizadores ---- */
	{
		HANDLE q = CreateTimerQueue(), t, t1, e1 = CreateEventA(0, FALSE, FALSE, 0);
		volatile i32 n1 = 0;
		i32 antes;
		r = CreateTimerQueueTimer(&t, q, tic, (void *)&n1, 50, 50, 0);
		Sleep(700);
		antes = n1;
		printf("timerqueue: %d %s", r, antes >= 5 && antes <= 20 ? "periodico" : "MAL");
		r = ChangeTimerQueueTimer(q, t, 1000, 1000);
		Sleep(300);
		printf(" | change: %d %s", r, n1 <= antes + 1 ? "parado" : "MAL");
		r = DeleteTimerQueueTimer(q, t, (HANDLE)-1);
		antes = n1;
		Sleep(1200);
		printf(" | delete: %d %s", r, n1 == antes ? "ya_no" : "MAL");
		r = CreateTimerQueueTimer(&t1, 0, una_vez, e1, 100, 0, 0);
		printf(" | por_defecto: %d %u", r, WaitForSingleObject(e1, 3000));
		printf(" | deletequeue: %d", DeleteTimerQueueEx(q, (HANDLE)-1));
		r = DeleteTimerQueueTimer(q, t, 0);
		printf(" | otra_vez: %d %u\n", r, GetLastError());
	}
	/* ---- las esperas con aviso ---- */
	{
		HANDLE e1 = CreateEventA(0, FALSE, FALSE, 0), e2 = CreateEventA(0, TRUE, FALSE, 0), w1, w2;
		r = RegisterWaitForSingleObject(&w1, e1, aviso, 0, INFINITE, 0);
		SetEvent(e1);
		Sleep(200);
		SetEvent(e1);
		Sleep(200);
		printf("registerwait: %d %d %d", r, cuenta, fuera_tiempo);
		r = RegisterWaitForSingleObject(&w2, e2, aviso, 0, 100, 8);    /* WT_EXECUTEONLYONCE */
		Sleep(500);
		printf(" | una_vez: %d %d %d", r, cuenta, fuera_tiempo);
		printf(" | unregister: %d %d", UnregisterWaitEx(w1, (HANDLE)-1), UnregisterWait(w2));
		SetEvent(e1);
		Sleep(200);
		printf(" | ya_no: %d\n", cuenta);
	}
	/* ---- QueueUserWorkItem ---- */
	{
		HANDLE e1 = CreateEventA(0, FALSE, FALSE, 0);
		r = QueueUserWorkItem(trabajo, e1, 0);
		printf("queueuserworkitem: %d %u\n", r, WaitForSingleObject(e1, 3000));
	}
	/* ---- las SList ---- */
	{
		SLIST_ENTRY a[3], *x;
		SLIST_ENTRY *mu = malloc(4000 * sizeof(SLIST_ENTRY));
		HANDLE h[4];
		int i, sacados = 0;
		InitializeSListHead(&pila_sl);
		for (i = 0; i < 3; i++)
			InterlockedPushEntrySList(&pila_sl, &a[i]);
		printf("slist: %u", QueryDepthSList(&pila_sl));
		x = InterlockedPopEntrySList(&pila_sl);
		printf(" %s %u", x == &a[2] ? "el_ultimo" : "MAL", QueryDepthSList(&pila_sl));
		x = InterlockedFlushSList(&pila_sl);
		printf(" %s %u %s", x == &a[1] && x->sig == &a[0] ? "la_lista" : "MAL", QueryDepthSList(&pila_sl), InterlockedPopEntrySList(&pila_sl) ? "MAL" : "vacia");
		for (i = 0; i < 4; i++)
			h[i] = CreateThread(0, 0, empuja, mu + 1000 * i, 0, 0);
		WaitForMultipleObjects(4, h, TRUE, INFINITE);
		printf(" | cuatro_hilos: %u", QueryDepthSList(&pila_sl));
		while (InterlockedPopEntrySList(&pila_sl))
			sacados++;
		printf(" %d\n", sacados);
	}
	/* ---- SystemFunction036 ---- */
	{
		u8 az[32];
		int i, ceros = 0;
		memset(az, 0, sizeof az);
		r = SystemFunction036(az, sizeof az);
		for (i = 0; i < 32; i++) if (!az[i]) ceros++;
		printf("rtlgenrandom: %d %s\n", r, ceros < 8 ? "azar" : "MAL");
	}
	/* ---- FreeLibraryAndExitThread ---- */
	{
		HANDLE h = CreateThread(0, 0, libera, LoadLibraryA("WINMM.DLL"), 0, 0);
		u32 cod = 0;
		WaitForSingleObject(h, 5000);
		GetExitCodeThread(h, &cod);
		printf("freelibraryandexitthread: %u\n", cod);
	}
	printf("FIN HLAK32\n");
	return 0;
}
