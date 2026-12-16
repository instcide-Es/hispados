/* colas.c - WIN32.BIN (HL-ANTOLOGÍA): lo de los hilos que pedía el
 * steamclient del Half-Life 1 de Carlos: las colas de temporizadores
 * (CreateTimerQueue, CreateTimerQueueTimer, ChangeTimerQueueTimer,
 * DeleteTimerQueueTimer, DeleteTimerQueue/Ex), las esperas con aviso
 * (RegisterWaitForSingleObject, UnregisterWait/Ex), QueueUserWorkItem y las
 * listas sin cerrojo (SList: InterlockedPushEntrySList, InterlockedPop...,
 * InterlockedFlushSList, QueryDepthSList).
 *
 * Windows hace lo de las colas con su «thread pool». Aquí, cada cola de
 * temporizadores tiene su hilo, que los lleva todos (sus funciones van una
 * detrás de otra, como con WT_EXECUTEINTIMERTHREAD); cada espera, el suyo; y
 * cada trabajo de QueueUserWorkItem, uno nuevo. Esos hilos son de verdad
 * (hilos.c): toman el cerrojo grande para tocar lo de aquí y lo sueltan
 * para esperar y para llamar a las funciones del programa. Sin hilos de
 * verdad (un núcleo de antes de la 183), ERROR_NOT_SUPPORTED.
 * Con la documentación pública de Win32 (sala limpia).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI

#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_SUPPORTED 50
#define ERROR_INVALID_PARAMETER 87
#define ERROR_IO_PENDING 997
#define WT_EXECUTEONLYONCE 8
#define INFINITO 0xFFFFFFFFu

typedef void (WINAPI *AVISO)(void *, u8);        /* WAITORTIMERCALLBACK */
typedef u32 (WINAPI *TRABAJO)(void *);           /* LPTHREAD_START_ROUTINE */
HANDLE WINAPI CreateThread(void *s, u32 pila, TRABAJO f, void *arg, u32 fl, u32 *id);
HANDLE WINAPI CreateEventA(void *s, BOOL manual, BOOL ini, const char *n);
BOOL WINAPI SetEvent(HANDLE h);
BOOL WINAPI CloseHandle(HANDLE h);
void WINAPI Sleep(u32 ms);
u32 WINAPI GetCurrentThreadId(void);
u32 espera_objetos(u32 n, const HANDLE *hs, BOOL todos, u32 ms);   /* hilos.c */

static int sin_hilos(void)
{
	if (k_hilos)
		return 0;
	pon_error(ERROR_NOT_SUPPORTED);
	return 1;
}
/* llamar a una función del programa sin el cerrojo grande */
static void llama_aviso(AVISO f, void *arg, u8 fuera_de_tiempo)
{
	u32 n = gc_suelta_todo();
	f(arg, fuera_de_tiempo);
	gc_retoma(n);
}
/* esperar (sin el cerrojo) a que «*v» deje de ser distinto de 0 */
static void espera_cero(volatile int *v)
{
	while (*v)
		Sleep(2);
}

/* =========================================================================
 *  Las colas de temporizadores
 * ========================================================================= */
typedef struct Temp {
	u32 magia;
	AVISO f;
	void *arg;
	u32 cuando, periodo;     /* el próximo (tics_ms) y cada cuánto (0: una vez) */
	int activo, borrado;
	volatile int corriendo;
	int lo_espera;           /* (DeleteTimerQueueTimer esperando: lo suelta él) */
	HANDLE avisa_fin;        /* (DeleteTimerQueueTimer con un evento) */
	struct Cola *cola;
	struct Temp *sig;
} Temp;
#define MAGIA_TEMP 0x504D4554
typedef struct Cola {
	u32 magia;
	Temp *temps;
	HANDLE despierta;        /* (algo ha cambiado: mirar otra vez) */
	HANDLE hilo;
	u32 tid;
	int acabar;
	volatile int vivo;
	HANDLE avisa_fin;
} Cola;
#define MAGIA_COLA 0x414C4F43
static Cola *por_defecto;

static void suelta_temp(Cola *c, Temp *t)
{
	Temp **p;
	for (p = &c->temps; *p; p = &(*p)->sig)
		if (*p == t) {
			*p = t->sig;
			break;
		}
	if (t->avisa_fin && t->avisa_fin != INVALID_HANDLE_VALUE)
		SetEvent(t->avisa_fin);
	t->magia = 0;
	m_soltar(t);
}
static u32 WINAPI hilo_cola(void *v)
{
	Cola *c = v;
	gc_toma();
	c->tid = GetCurrentThreadId();
	while (!c->acabar) {
		Temp *t, *sig;
		u32 ahora = tics_ms(), espera = INFINITO;
		/* los que tocan */
		for (t = c->temps; t; t = sig) {
			sig = t->sig;
			if (t->borrado && !t->corriendo && !t->lo_espera) {
				suelta_temp(c, t);
				continue;
			}
			if (!t->activo || t->borrado)
				continue;
			if ((i32)(t->cuando - ahora) <= 0) {
				t->corriendo = 1;
				if (t->periodo)
					t->cuando += t->periodo;
				else
					t->activo = 0;
				if (t->periodo && (i32)(t->cuando - ahora) < 0)
					t->cuando = ahora + t->periodo;   /* (no se recupera lo perdido de golpe) */
				llama_aviso(t->f, t->arg, 1);
				t->corriendo = 0;
				if (c->acabar)
					break;                              /* (han borrado la cola mientras tanto) */
				sig = c->temps;                         /* (la lista ha podido cambiar) */
				ahora = tics_ms();
				continue;
			}
		}
		for (t = c->temps; t; t = t->sig)
			if (t->activo && !t->borrado) {
				u32 q = (i32)(t->cuando - ahora) > 0 ? t->cuando - ahora : 0;
				if (q < espera)
					espera = q;
			}
		espera_objetos(1, &c->despierta, FALSE, espera);
	}
	/* se acaba la cola: los que quedan */
	{
		Temp *t, *sig;
		for (t = c->temps; t; t = sig) {
			sig = t->sig;
			if (!t->lo_espera)
				suelta_temp(c, t);
		}
	}
	if (c->avisa_fin && c->avisa_fin != INVALID_HANDLE_VALUE)
		SetEvent(c->avisa_fin);
	CloseHandle(c->despierta);
	c->magia = 0;
	c->vivo = 0;
	gc_suelta_todo();
	return 0;
}
static Cola *cola_nueva(void)
{
	Cola *c = m_cero(sizeof *c);
	if (!c) {
		pon_error(8);
		return 0;
	}
	c->magia = MAGIA_COLA;
	c->despierta = CreateEventA(0, FALSE, FALSE, 0);
	c->vivo = 1;
	c->hilo = c->despierta ? CreateThread(0, 0x10000, hilo_cola, c, 0, 0) : 0;
	if (!c->hilo) {
		if (c->despierta)
			CloseHandle(c->despierta);
		m_soltar(c);
		pon_error(8);
		return 0;
	}
	return c;
}
static Cola *cola_de(HANDLE h, int crear)
{
	Obj *o;
	if (!h) {
		if (!por_defecto && crear)
			por_defecto = cola_nueva();
		return por_defecto;
	}
	o = obj(h);
	if (!o || o->tipo != O_COLA_TEMP || !o->f || ((Cola *)o->f)->magia != MAGIA_COLA)
		return 0;
	return o->f;
}
API(HANDLE) CreateTimerQueue(void)
{
	HANDLE h;
	Cola *c;
	if (sin_hilos())
		return 0;
	c = cola_nueva();
	if (!c)
		return 0;
	h = nuevo_obj(O_COLA_TEMP);
	if (!h) {
		c->acabar = 1;
		SetEvent(c->despierta);
		return 0;
	}
	obj(h)->f = c;
	return h;
}
API(BOOL) CreateTimerQueueTimer(HANDLE *r, HANDLE cola, AVISO f, void *arg, u32 cuando, u32 periodo, u32 fl)
{
	Cola *c;
	Temp *t;
	if (!r || !f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	*r = 0;
	if (sin_hilos())
		return FALSE;
	c = cola_de(cola, 1);
	if (!c) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	t = m_cero(sizeof *t);
	if (!t) {
		pon_error(8);
		return FALSE;
	}
	t->magia = MAGIA_TEMP;
	t->f = f;
	t->arg = arg;
	t->cuando = tics_ms() + cuando;
	t->periodo = (fl & WT_EXECUTEONLYONCE) ? 0 : periodo;
	t->activo = 1;
	t->cola = c;
	t->sig = c->temps;
	c->temps = t;
	SetEvent(c->despierta);
	*r = (HANDLE)t;
	return TRUE;
}
static Temp *temp_de(Cola *c, HANDLE h)
{
	Temp *t;
	if (!c)
		return 0;
	for (t = c->temps; t; t = t->sig)
		if ((HANDLE)t == h && t->magia == MAGIA_TEMP && !t->borrado)
			return t;
	return 0;
}
API(BOOL) ChangeTimerQueueTimer(HANDLE cola, HANDLE h, u32 cuando, u32 periodo)
{
	Cola *c = cola_de(cola, 0);
	Temp *t = temp_de(c, h);
	if (!t) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	t->cuando = tics_ms() + cuando;
	t->periodo = periodo;
	t->activo = 1;
	SetEvent(c->despierta);
	return TRUE;
}
/* fin: nulo (no se espera: si está corriendo, ERROR_IO_PENDING),
 * INVALID_HANDLE_VALUE (se espera a que acabe) o un evento (se pone al
 * acabar) */
API(BOOL) DeleteTimerQueueTimer(HANDLE cola, HANDLE h, HANDLE fin)
{
	Cola *c = cola_de(cola, 0);
	Temp *t = temp_de(c, h);
	int corre;
	if (!t) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	corre = t->corriendo;
	t->borrado = 1;
	t->activo = 0;
	if (fin && fin != INVALID_HANDLE_VALUE)
		t->avisa_fin = fin;
	if (corre && fin == INVALID_HANDLE_VALUE && c->tid != GetCurrentThreadId()) {
		/* (el hilo de la cola no lo suelta mientras se espera aquí: lo suelta este) */
		t->lo_espera = 1;
		espera_cero(&t->corriendo);
		suelta_temp(c, t);
		if (c->magia == MAGIA_COLA)
			SetEvent(c->despierta);
		return TRUE;
	}
	SetEvent(c->despierta);
	if (corre && !fin) {
		pon_error(ERROR_IO_PENDING);
		return FALSE;
	}
	return TRUE;
}
API(BOOL) DeleteTimerQueueEx(HANDLE cola, HANDLE fin)
{
	Cola *c = cola_de(cola, 0);
	Obj *o = obj(cola);
	if (!c || !cola) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	o->f = 0;
	o->tipo = 0;
	c->acabar = 1;
	if (fin && fin != INVALID_HANDLE_VALUE)
		c->avisa_fin = fin;
	SetEvent(c->despierta);
	if (fin == INVALID_HANDLE_VALUE && c->tid != GetCurrentThreadId())
		espera_cero(&c->vivo);
	return TRUE;
}
API(BOOL) DeleteTimerQueue(HANDLE cola) { return DeleteTimerQueueEx(cola, 0); }
/* las de antes de Windows 2000 (CreateTimerQueueTimer con la de por defecto) */
API(BOOL) DeleteTimerQueueTimerEx(HANDLE h, HANDLE fin) { return DeleteTimerQueueTimer(0, h, fin); }

/* =========================================================================
 *  Las esperas con aviso (RegisterWaitForSingleObject)
 * ========================================================================= */
typedef struct Espera {
	u32 magia;
	HANDLE que, quita;       /* lo que se espera y el evento para dejarlo */
	AVISO f;
	void *arg;
	u32 ms, fl;
	u32 tid;
	volatile int corriendo, vivo;
	int quitada;
	u32 serie;               /* (para saber que sigue siendo la misma) */
	HANDLE avisa_fin;
	struct Espera *sig;
} Espera;
#define MAGIA_ESPERA 0x41505345
static Espera *esperas;
static void suelta_espera(Espera *e)
{
	Espera **p;
	for (p = &esperas; *p; p = &(*p)->sig)
		if (*p == e) {
			*p = e->sig;
			break;
		}
	e->magia = 0;
	m_soltar(e);
}
static u32 WINAPI hilo_espera(void *v)
{
	Espera *e = v;
	HANDLE hs[2];
	gc_toma();
	e->tid = GetCurrentThreadId();
	hs[0] = e->que;
	hs[1] = e->quita;
	for (;;) {
		u32 r = espera_objetos(2, hs, FALSE, e->ms);
		if (e->quitada || r == 1)
			break;
		if (r != 0 && r != 258) {
			/* el objeto ya no vale (lo han cerrado): no se puede seguir */
			break;
		}
		e->corriendo = 1;
		llama_aviso(e->f, e->arg, r == 258);
		e->corriendo = 0;
		if ((e->fl & WT_EXECUTEONLYONCE) || e->quitada)
			break;
	}
	e->vivo = 0;
	/* se suelta cuando ya la han quitado (UnregisterWait): si no, la quita el que la quite */
	if (e->quitada) {
		if (e->avisa_fin && e->avisa_fin != INVALID_HANDLE_VALUE)
			SetEvent(e->avisa_fin);
		CloseHandle(e->quita);
		suelta_espera(e);
	}
	gc_suelta_todo();
	return 0;
}
API(BOOL) RegisterWaitForSingleObject(HANDLE *r, HANDLE que, AVISO f, void *arg, u32 ms, u32 fl)
{
	Espera *e;
	HANDLE h;
	if (!r || !f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	*r = 0;
	if (sin_hilos())
		return FALSE;
	if (que != (HANDLE)-1 && que != (HANDLE)-2 && !obj(que)) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	e = m_cero(sizeof *e);
	if (!e) {
		pon_error(8);
		return FALSE;
	}
	static u32 series;
	e->magia = MAGIA_ESPERA;
	e->serie = ++series;
	e->que = que;
	e->f = f;
	e->arg = arg;
	e->ms = ms;
	e->fl = fl;
	e->vivo = 1;
	e->quita = CreateEventA(0, TRUE, FALSE, 0);
	e->sig = esperas;
	esperas = e;
	h = e->quita ? CreateThread(0, 0x10000, hilo_espera, e, 0, 0) : 0;
	if (!h) {
		if (e->quita)
			CloseHandle(e->quita);
		suelta_espera(e);
		pon_error(8);
		return FALSE;
	}
	CloseHandle(h);
	*r = (HANDLE)e;
	return TRUE;
}
static Espera *espera_de(HANDLE h)
{
	Espera *e;
	for (e = esperas; e; e = e->sig)
		if ((HANDLE)e == h && e->magia == MAGIA_ESPERA && !e->quitada)
			return e;
	return 0;
}
/* ¿sigue en la lista? (su hilo la suelta al acabar) */
static int espera_de_viva(Espera *e, u32 serie)
{
	Espera *x;
	for (x = esperas; x; x = x->sig)
		if (x == e && x->serie == serie)
			return 1;
	return 0;
}
API(BOOL) UnregisterWaitEx(HANDLE h, HANDLE fin)
{
	Espera *e = espera_de(h);
	int corre, desde_dentro;
	if (!e) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	corre = e->corriendo;
	desde_dentro = e->tid == GetCurrentThreadId();
	e->quitada = 1;
	if (fin && fin != INVALID_HANDLE_VALUE)
		e->avisa_fin = fin;
	if (!e->vivo) {
		/* (su hilo ya había acabado: WT_EXECUTEONLYONCE) */
		if (e->avisa_fin)
			SetEvent(e->avisa_fin);
		CloseHandle(e->quita);
		suelta_espera(e);
		return TRUE;
	}
	SetEvent(e->quita);
	if (fin == INVALID_HANDLE_VALUE && !desde_dentro) {
		u32 serie = e->serie;
		while (espera_de_viva(e, serie))
			Sleep(2);
		return TRUE;
	}
	if (corre && !fin) {
		pon_error(ERROR_IO_PENDING);
		return FALSE;
	}
	return TRUE;
}
API(BOOL) UnregisterWait(HANDLE h) { return UnregisterWaitEx(h, 0); }

/* =========================================================================
 *  QueueUserWorkItem: cada trabajo, un hilo
 * ========================================================================= */
API(BOOL) QueueUserWorkItem(TRABAJO f, void *arg, u32 fl)
{
	HANDLE h;
	(void)fl;
	if (!f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (sin_hilos())
		return FALSE;
	h = CreateThread(0, 0, f, arg, 0, 0);
	if (!h)
		return FALSE;
	CloseHandle(h);
	return TRUE;
}

/* =========================================================================
 *  (0.8.30, HL) El «thread pool» de Vista: los trabajos (CreateThreadpoolWork,
 *  SubmitThreadpoolWork, WaitForThreadpoolWorkCallbacks, CloseThreadpool-
 *  Work), los temporizadores (CreateThreadpoolTimer, SetThreadpoolTimer,
 *  IsThreadpoolTimerSet, WaitForThreadpoolTimerCallbacks, CloseThreadpool-
 *  Timer) y TrySubmitThreadpoolCallback. La biblioteca de C++ de Visual C++
 *  2015 en adelante (std::async, las tareas de PPL) los pide por
 *  GetProcAddress; sin ellos, Half-Life (el de 2023) se cerraba sin decir
 *  nada. Como lo de arriba: cada trabajo tiene un hilo mientras tiene algo
 *  pendiente (sus llamadas van una detrás de otra; en Windows pueden ir a
 *  la vez, pero ningún programa puede contar con eso) y cada temporizador,
 *  el suyo. Lo de «cuando acabe la función» de la instancia
 *  (SetEventWhenCallbackReturns...) se hace al volver la función. El
 *  entorno (TP_CALLBACK_ENVIRON: el grupo, la prioridad) no se usa.
 * ========================================================================= */
typedef struct {
	HANDLE evento, semaforo, mutex;
	u32 semaforo_n;
	void *seccion;
	HMODULE dll;
} Instancia;
BOOL WINAPI ReleaseSemaphore(HANDLE h, i32 n, i32 *antes);
BOOL WINAPI ReleaseMutex(HANDLE h);
void WINAPI LeaveCriticalSection(void *c);
BOOL WINAPI FreeLibrary(HMODULE h);
/* llama a la función del programa (sin el cerrojo grande) y, al volver, lo
 * que haya pedido su instancia */
typedef void (WINAPI *TP_SIMPLE)(Instancia *, void *);
static void llama_tp_x(void (WINAPI *f)(Instancia *, void *, void *), TP_SIMPLE s, void *ctx, void *obj)
{
	Instancia in;
	u32 n;
	memset(&in, 0, sizeof in);
	n = gc_suelta_todo();
	/* (stdcall: la que quita dos argumentos se llama con dos) */
	if (s)
		s(&in, ctx);
	else
		f(&in, ctx, obj);
	gc_retoma(n);
	if (in.seccion)
		LeaveCriticalSection(in.seccion);
	if (in.mutex)
		ReleaseMutex(in.mutex);
	if (in.semaforo)
		ReleaseSemaphore(in.semaforo, in.semaforo_n, 0);
	if (in.evento)
		SetEvent(in.evento);
	if (in.dll)
		FreeLibrary(in.dll);
}
static void llama_tp(void (WINAPI *f)(Instancia *, void *, void *), void *ctx, void *obj) { llama_tp_x(f, 0, ctx, obj); }
API(void) SetEventWhenCallbackReturns(Instancia *i, HANDLE e) { if (i) i->evento = e; }
API(void) ReleaseSemaphoreWhenCallbackReturns(Instancia *i, HANDLE s, u32 n) { if (i) { i->semaforo = s; i->semaforo_n = n; } }
API(void) ReleaseMutexWhenCallbackReturns(Instancia *i, HANDLE m) { if (i) i->mutex = m; }
API(void) LeaveCriticalSectionWhenCallbackReturns(Instancia *i, void *c) { if (i) i->seccion = c; }
API(void) FreeLibraryWhenCallbackReturns(Instancia *i, HMODULE m) { if (i) i->dll = m; }
API(BOOL) CallbackMayRunLong(Instancia *i) { (void)i; return TRUE; }
API(void) DisassociateCurrentThreadFromCallback(Instancia *i) { (void)i; }

/* ---- los trabajos ---- */
typedef void (WINAPI *TP_TRABAJO)(Instancia *, void *, void *);
typedef struct Trabajo {
	u32 magia;
	TP_TRABAJO f;
	void *ctx;
	volatile int pendientes, corriendo;   /* (corriendo: tiene hilo) */
	u32 tid;
	int cerrado;
} Trabajo;
#define MAGIA_TRABAJO 0x4B524F57
static Trabajo *trabajo_de(void *p)
{
	Trabajo *w = p;
	return w && w->magia == MAGIA_TRABAJO ? w : 0;
}
static void trabajo_suelta(Trabajo *w)
{
	w->magia = 0;
	m_soltar(w);
}
static u32 WINAPI hilo_trabajo(void *v)
{
	Trabajo *w = v;
	gc_toma();
	w->tid = GetCurrentThreadId();
	while (w->pendientes > 0) {
		w->pendientes--;
		llama_tp(w->f, w->ctx, w);
	}
	w->corriendo = 0;
	w->tid = 0;
	if (w->cerrado)
		trabajo_suelta(w);
	gc_suelta_todo();
	return 0;
}
API(void *) CreateThreadpoolWork(TP_TRABAJO f, void *ctx, void *entorno)
{
	Trabajo *w;
	(void)entorno;
	if (!f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (sin_hilos())
		return 0;
	w = m_cero(sizeof *w);
	if (!w) {
		pon_error(8);
		return 0;
	}
	w->magia = MAGIA_TRABAJO;
	w->f = f;
	w->ctx = ctx;
	return w;
}
API(void) SubmitThreadpoolWork(void *p)
{
	Trabajo *w = trabajo_de(p);
	HANDLE h;
	if (!w || w->cerrado)
		return;
	w->pendientes++;
	if (w->corriendo)
		return;                 /* (su hilo lo verá al acabar el de ahora) */
	w->corriendo = 1;
	h = CreateThread(0, 0x10000, hilo_trabajo, w, 0, 0);
	if (!h) {
		/* sin hilos libres: aquí mismo, como último remedio (el programa
		 * no tiene cómo saber que no se ha podido) */
		while (w->pendientes > 0) {
			w->pendientes--;
			llama_tp(w->f, w->ctx, w);
		}
		w->corriendo = 0;
		return;
	}
	CloseHandle(h);
}
/* espera a que acaben (con «cancelar», los que no han empezado, fuera) */
API(void) WaitForThreadpoolWorkCallbacks(void *p, BOOL cancelar)
{
	Trabajo *w = trabajo_de(p);
	if (!w)
		return;
	if (cancelar)
		w->pendientes = 0;
	if (w->tid == GetCurrentThreadId())
		return;                 /* (desde su propia función: se quedaría esperando siempre) */
	espera_cero(&w->corriendo);
}
/* se suelta ya, o cuando acaben los que quedan (como Windows) */
API(void) CloseThreadpoolWork(void *p)
{
	Trabajo *w = trabajo_de(p);
	if (!w || w->cerrado)
		return;
	w->cerrado = 1;
	if (!w->corriendo)
		trabajo_suelta(w);
}
/* una función suelta, en su hilo */
typedef struct { TP_SIMPLE f; void *ctx; } Suelta;
static u32 WINAPI hilo_suelta(void *v)
{
	Suelta s = *(Suelta *)v;
	gc_toma();
	m_soltar(v);
	llama_tp_x(0, s.f, s.ctx, 0);
	gc_suelta_todo();
	return 0;
}
API(BOOL) TrySubmitThreadpoolCallback(TP_SIMPLE f, void *ctx, void *entorno)
{
	Suelta *s;
	HANDLE h;
	(void)entorno;
	if (!f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (sin_hilos())
		return FALSE;
	s = m_pedir(sizeof *s);
	if (!s) {
		pon_error(8);
		return FALSE;
	}
	s->f = f;
	s->ctx = ctx;
	h = CreateThread(0, 0x10000, hilo_suelta, s, 0, 0);
	if (!h) {
		m_soltar(s);
		return FALSE;
	}
	CloseHandle(h);
	return TRUE;
}

/* ---- los temporizadores ---- */
typedef struct { u32 lo, hi; } FT;
void WINAPI GetSystemTimeAsFileTime(FT *f);
typedef struct Reloj {
	u32 magia;
	TP_TRABAJO f;
	void *ctx;
	HANDLE despierta;
	u32 cuando, periodo;     /* tics_ms */
	int puesto, cerrado;
	volatile int corriendo, vivo;
	u32 tid;
} Reloj;
#define MAGIA_RELOJ 0x4A4F4C52
static Reloj *reloj_de(void *p)
{
	Reloj *t = p;
	return t && t->magia == MAGIA_RELOJ ? t : 0;
}
static u32 WINAPI hilo_reloj(void *v)
{
	Reloj *t = v;
	gc_toma();
	t->tid = GetCurrentThreadId();
	while (!t->cerrado) {
		u32 espera = INFINITO, ahora = tics_ms();
		if (t->puesto) {
			if ((i32)(t->cuando - ahora) <= 0) {
				if (t->periodo) {
					t->cuando += t->periodo;
					if ((i32)(t->cuando - ahora) < 0)
						t->cuando = ahora + t->periodo;
				} else
					t->puesto = 0;
				t->corriendo = 1;
				llama_tp(t->f, t->ctx, t);
				t->corriendo = 0;
				continue;
			}
			espera = t->cuando - ahora;
		}
		espera_objetos(1, &t->despierta, FALSE, espera);
	}
	CloseHandle(t->despierta);
	t->magia = 0;
	t->vivo = 0;
	m_soltar(t);
	gc_suelta_todo();
	return 0;
}
API(void *) CreateThreadpoolTimer(TP_TRABAJO f, void *ctx, void *entorno)
{
	Reloj *t;
	HANDLE h;
	(void)entorno;
	if (!f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (sin_hilos())
		return 0;
	t = m_cero(sizeof *t);
	if (!t) {
		pon_error(8);
		return 0;
	}
	t->magia = MAGIA_RELOJ;
	t->f = f;
	t->ctx = ctx;
	t->vivo = 1;
	t->despierta = CreateEventA(0, FALSE, FALSE, 0);
	h = t->despierta ? CreateThread(0, 0x10000, hilo_reloj, t, 0, 0) : 0;
	if (!h) {
		if (t->despierta)
			CloseHandle(t->despierta);
		m_soltar(t);
		pon_error(8);
		return 0;
	}
	CloseHandle(h);
	return t;
}
/* cuándo: nulo (se quita), negativo (dentro de tanto, en centenas de ns),
 * positivo (a esa hora, FILETIME) o cero (ya); cada «periodo» ms (0: una vez) */
API(void) SetThreadpoolTimer(void *p, const FT *cuando, u32 periodo, u32 ventana)
{
	Reloj *t = reloj_de(p);
	(void)ventana;
	if (!t || t->cerrado)
		return;
	if (!cuando) {
		t->puesto = 0;
	} else {
		i64 v = (i64)(((u64)cuando->hi << 32) | cuando->lo), ms;
		if (v < 0)
			ms = -v / 10000;
		else if (v == 0)
			ms = 0;
		else {
			FT a;
			i64 ya;
			GetSystemTimeAsFileTime(&a);
			ya = (i64)(((u64)a.hi << 32) | a.lo);
			ms = v > ya ? (v - ya) / 10000 : 0;
		}
		if (ms > 0x7FFFFFFF)
			ms = 0x7FFFFFFF;
		t->cuando = tics_ms() + (u32)ms;
		t->periodo = periodo;
		t->puesto = 1;
	}
	SetEvent(t->despierta);
}
API(BOOL) IsThreadpoolTimerSet(void *p)
{
	Reloj *t = reloj_de(p);
	return t && t->puesto;
}
API(void) WaitForThreadpoolTimerCallbacks(void *p, BOOL cancelar)
{
	Reloj *t = reloj_de(p);
	if (!t)
		return;
	if (cancelar)
		t->puesto = 0;
	if (t->tid == GetCurrentThreadId())
		return;
	espera_cero(&t->corriendo);
}
/* su hilo lo suelta (en cuanto acabe la función, si está corriendo) */
API(void) CloseThreadpoolTimer(void *p)
{
	Reloj *t = reloj_de(p);
	if (!t || t->cerrado)
		return;
	t->cerrado = 1;
	t->puesto = 0;
	SetEvent(t->despierta);
}

/* =========================================================================
 *  Las listas sin cerrojo (SList): la cabeza son 8 octetos (el primero, la
 *  profundidad y el número de cambios), cambiados de una vez con cmpxchg8b
 * ========================================================================= */
typedef struct SE { struct SE *sig; } SE;
typedef union { u64 v; struct { SE *prim; u16 prof, serie; } c; } Cabeza;
static inline int cambia8(volatile u64 *p, u64 *antes, u64 nuevo)
{
	u32 lo = (u32)nuevo, hi = (u32)(nuevo >> 32);
	u64 a = *antes;
	u8 ok;
	__asm__ volatile("lock cmpxchg8b %1\n sete %0" : "=q"(ok), "+m"(*p), "+A"(a) : "b"(lo), "c"(hi) : "memory", "cc");
	*antes = a;
	return ok;
}
API(SE *) InterlockedPushEntrySList(volatile u64 *cab, SE *e)
{
	Cabeza a, n;
	a.v = *cab;
	do {
		e->sig = a.c.prim;
		n.c.prim = e;
		n.c.prof = a.c.prof + 1;
		n.c.serie = a.c.serie + 1;
	} while (!cambia8(cab, &a.v, n.v));
	return a.c.prim;
}
API(SE *) InterlockedPopEntrySList(volatile u64 *cab)
{
	Cabeza a, n;
	a.v = *cab;
	do {
		if (!a.c.prim)
			return 0;
		n.c.prim = a.c.prim->sig;
		n.c.prof = a.c.prof - 1;
		n.c.serie = a.c.serie + 1;
	} while (!cambia8(cab, &a.v, n.v));
	return a.c.prim;
}
API(SE *) InterlockedFlushSList(volatile u64 *cab)
{
	Cabeza a, n;
	a.v = *cab;
	do {
		if (!a.c.prim)
			return 0;
		n.c.prim = 0;
		n.c.prof = 0;
		n.c.serie = a.c.serie + 1;
	} while (!cambia8(cab, &a.v, n.v));
	return a.c.prim;
}
API(u16) QueryDepthSList(volatile u64 *cab) { Cabeza a; a.v = *cab; return a.c.prof; }
API(SE *) RtlFirstEntrySList(const u64 *cab) { Cabeza a; a.v = *cab; return a.c.prim; }
