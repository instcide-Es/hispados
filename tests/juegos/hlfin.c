/* HLFIN.EXE - (0.8.30, HL) lo que pedía el Half-Life de Steam (2023) al
 * arrancar y no estaba (el «thread pool» de Vista y AreFileApisANSI, que la
 * biblioteca de C++ de Visual C++ 2015 en adelante pide por GetProcAddress),
 * y las maneras de acabar que WIN32.LOG tiene que decir: lo que lanza
 * (ShellExecute de «steam://run/70», CreateProcess de un STEAM.EXE que no
 * hay), la DLL que no carga, el MessageBox, y cómo se acaba: ExitProcess,
 * TerminateProcess, ExitThread del principal, una excepción que su filtro
 * decide acabar y __fastfail (int 29h). Una línea por cosa: la prueba
 * (parte 33) las mira, y mira WIN32.LOG.
 *   HLFIN            el thread pool, lo que lanza, y acaba volviendo de main (7)
 *   HLFIN /SALE      ExitProcess(41)
 *   HLFIN /TERMINA   TerminateProcess(GetCurrentProcess(), 42)
 *   HLFIN /HILO      ExitThread(43) en el principal
 *   HLFIN /FILTRO    un puntero nulo; su filtro dice que se acabe
 *   HLFIN /RAPIDO    __fastfail(7) con un filtro puesto (no se le llama)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "j.h"
#define TRUE 1
#define FALSE 0

/* lo del thread pool (con los nombres de la documentación pública) */
typedef struct { u32 lo, hi; } FILETIME_;
typedef void (WINAPI *TP_WORK_F)(void *inst, void *ctx, void *work);
typedef void (WINAPI *TP_SIMPLE_F)(void *inst, void *ctx);
void *WINAPI CreateThreadpoolWork(TP_WORK_F, void *, void *);
void WINAPI SubmitThreadpoolWork(void *);
void WINAPI WaitForThreadpoolWorkCallbacks(void *, BOOL);
void WINAPI CloseThreadpoolWork(void *);
void *WINAPI CreateThreadpoolTimer(TP_WORK_F, void *, void *);
void WINAPI SetThreadpoolTimer(void *, const FILETIME_ *, u32, u32);
BOOL WINAPI IsThreadpoolTimerSet(void *);
void WINAPI WaitForThreadpoolTimerCallbacks(void *, BOOL);
void WINAPI CloseThreadpoolTimer(void *);
BOOL WINAPI TrySubmitThreadpoolCallback(TP_SIMPLE_F, void *, void *);
void WINAPI SetEventWhenCallbackReturns(void *, HANDLE);
BOOL WINAPI AreFileApisANSI(void);
void WINAPI SetFileApisToOEM(void);
void WINAPI SetFileApisToANSI(void);
void WINAPI GetSystemTimeAsFileTime(FILETIME_ *);
HANDLE WINAPI GetCurrentProcess(void);
BOOL WINAPI TerminateProcess(HANDLE, u32);
typedef struct { HANDLE proc, hilo; u32 pid, tid; } PROCESS_INFORMATION;
typedef struct { u32 cb; char *r, *esc, *tit; u32 x, y, xs, ys, xc, yc, rel, fl; u16 show, cbr2; void *r2; HANDLE in, out, err; } STARTUPINFOA;
BOOL WINAPI CreateProcessA(const char *, char *, void *, void *, BOOL, u32, void *, const char *, STARTUPINFOA *, PROCESS_INFORMATION *);
HINSTANCE WINAPI ShellExecuteA(HWND, const char *, const char *, const char *, const char *, int);
int WINAPI MessageBoxA(HWND, const char *, const char *, u32);

static volatile i32 cuenta, lento;
static u32 tid_principal, tid_otro;
static HANDLE ev;

static void WINAPI suma(void *inst, void *ctx, void *w)
{
	(void)inst; (void)w;
	if (GetCurrentThreadId() != tid_principal)
		tid_otro = 1;
	InterlockedIncrement((volatile i32 *)ctx);
}
static void WINAPI despacio(void *inst, void *ctx, void *w)
{
	(void)inst; (void)ctx; (void)w;
	Sleep(60);
	InterlockedIncrement(&lento);
}
static void WINAPI con_evento(void *inst, void *ctx, void *w)
{
	(void)ctx; (void)w;
	SetEventWhenCallbackReturns(inst, ev);
}
static void WINAPI tic(void *inst, void *ctx, void *t)
{
	(void)inst; (void)t;
	InterlockedIncrement((volatile i32 *)ctx);
	SetEvent(ev);
}
static void WINAPI simple(void *inst, void *ctx)
{
	(void)inst;
	*(volatile i32 *)ctx = 99;
	SetEvent(ev);
}
static i32 WINAPI filtro_acaba(EXCEPTION_POINTERS *p)
{
	(void)p;
	return 1;                       /* EXCEPTION_EXECUTE_HANDLER: se acaba */
}
static i32 WINAPI filtro_no(EXCEPTION_POINTERS *p)
{
	(void)p;
	printf("MAL: el filtro con __fastfail\n");
	fflush(stdout);
	return 1;
}

int main(int argc, char **argv)
{
	void *w, *t;
	FILETIME_ ft;
	i32 n;
	tid_principal = GetCurrentThreadId();
	if (argc > 1) {
		printf("hlfin: %s\n", argv[1]);
		fflush(stdout);
		if (!strcmp(argv[1], "/SALE"))
			ExitProcess(41);
		if (!strcmp(argv[1], "/TERMINA"))
			TerminateProcess(GetCurrentProcess(), 42);
		if (!strcmp(argv[1], "/HILO"))
			ExitThread(43);
		if (!strcmp(argv[1], "/FILTRO")) {
			SetUnhandledExceptionFilter(filtro_acaba);
			*(volatile int *)0 = 1;
		}
		if (!strcmp(argv[1], "/RAPIDO")) {
			SetUnhandledExceptionFilter(filtro_no);
			__asm__ volatile("movl $7, %%ecx\n int $0x29" : : : "ecx");
		}
		printf("MAL: sigue\n");
		return 0;
	}
	ev = CreateEventA(0, FALSE, FALSE, 0);
	/* ---- los trabajos ---- */
	printf("gpa_threadpool: %s %s %s\n", GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "CreateThreadpoolWork") ? "si" : "no",
	       GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SubmitThreadpoolWork") ? "si" : "no",
	       GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "AreFileApisANSI") ? "si" : "no");
	w = CreateThreadpoolWork(suma, (void *)&cuenta, 0);
	for (n = 0; n < 5; n++)
		SubmitThreadpoolWork(w);
	WaitForThreadpoolWorkCallbacks(w, FALSE);
	printf("tp_trabajo: %d %s\n", cuenta, tid_otro ? "en otro hilo" : "en el principal");
	SubmitThreadpoolWork(w);
	WaitForThreadpoolWorkCallbacks(w, FALSE);
	printf("tp_otra_vez: %d\n", cuenta);
	CloseThreadpoolWork(w);
	w = CreateThreadpoolWork(despacio, 0, 0);
	for (n = 0; n < 6; n++)
		SubmitThreadpoolWork(w);
	Sleep(20);
	WaitForThreadpoolWorkCallbacks(w, TRUE);
	n = lento;
	Sleep(200);
	printf("tp_cancelar: %s %s\n", n >= 1 && n < 6 ? "algunos" : "MAL", lento == n ? "y ninguno despues" : "MAL siguen");
	CloseThreadpoolWork(w);
	w = CreateThreadpoolWork(con_evento, 0, 0);
	SubmitThreadpoolWork(w);
	printf("tp_evento_al_volver: %u\n", WaitForSingleObject(ev, 3000));
	WaitForThreadpoolWorkCallbacks(w, FALSE);
	CloseThreadpoolWork(w);
	/* ---- los temporizadores ---- */
	cuenta = 0;
	t = CreateThreadpoolTimer(tic, (void *)&cuenta, 0);
	printf("tp_reloj_puesto_antes: %d\n", IsThreadpoolTimerSet(t));
	ft.lo = (u32)-500000;           /* dentro de 50 ms */
	ft.hi = 0xFFFFFFFF;
	SetThreadpoolTimer(t, &ft, 0, 0);
	n = WaitForSingleObject(ev, 3000);
	printf("tp_reloj_una_vez: %u %d\n", n, cuenta);
	Sleep(30);
	printf("tp_reloj_puesto_despues: %d\n", IsThreadpoolTimerSet(t));
	cuenta = 0;
	ft.lo = (u32)-100000;
	SetThreadpoolTimer(t, &ft, 20, 0);
	Sleep(400);
	SetThreadpoolTimer(t, 0, 0, 0);
	WaitForThreadpoolTimerCallbacks(t, TRUE);
	n = cuenta;
	Sleep(150);
	printf("tp_reloj_periodico: %s %s\n", n >= 5 ? "varias" : "MAL pocas", cuenta == n ? "y parado" : "MAL sigue");
	/* a una hora (FILETIME absoluta): dentro de 80 ms */
	GetSystemTimeAsFileTime(&ft);
	{
		u64 v = ((u64)ft.hi << 32 | ft.lo) + 800000;
		ft.lo = (u32)v;
		ft.hi = (u32)(v >> 32);
	}
	SetThreadpoolTimer(t, &ft, 0, 0);
	printf("tp_reloj_hora: %u\n", WaitForSingleObject(ev, 3000));
	CloseThreadpoolTimer(t);
	n = 0;
	printf("tp_suelta: %d", TrySubmitThreadpoolCallback(simple, (void *)&n, 0));
	{
		u32 r = WaitForSingleObject(ev, 3000);
		printf(" %u %d\n", r, n);
	}
	/* ---- AreFileApisANSI ---- */
	printf("fileapis: %d", AreFileApisANSI());
	SetFileApisToOEM();
	printf(" %d", AreFileApisANSI());
	SetFileApisToANSI();
	printf(" %d\n", AreFileApisANSI());
	/* ---- lo que lanza (al registro) ---- */
	printf("shellexecute_steam: %u\n", (u32)ShellExecuteA(0, "open", "steam://run/70", 0, 0, 1));
	{
		PROCESS_INFORMATION pi;
		STARTUPINFOA si;
		char l[] = "STEAMNOHAY.EXE -applaunch 70";
		memset(&si, 0, sizeof si);
		si.cb = sizeof si;
		printf("createprocess_steam: %d\n", CreateProcessA(0, l, 0, 0, 0, 0, 0, 0, &si, &pi));
	}
	printf("loadlibrary_sdl: %s\n", LoadLibraryA("NOHAYSDL.DLL") ? "MAL" : "nulo");
	printf("getprocaddress_nohay: %s\n", GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "NoHayEnHispa") ? "MAL" : "nulo");
	MessageBoxA(0, "No se encuentra Steam.\nVuelva a intentarlo.", "Half-Life", 0x10);
	printf("FIN HLFIN\n");
	fflush(stdout);
	return 7;
}
