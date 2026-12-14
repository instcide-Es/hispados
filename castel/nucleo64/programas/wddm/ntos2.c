/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntos2.c - WDDMD, etapa W2: lo de ntoskrnl.exe y
 * HAL.dll que pide un driver grande (nvlddmkm.sys pide 336 funciones), la
 * parte «de núcleo»: la hora, los relojes (KTIMER y EX_TIMER), los DPC, los
 * trabajos (work items), los cerrojos que faltaban (mutantes, semáforos,
 * «fast mutex», recursos de lectores y escritor, listas sin cerrojo) y la
 * página de datos compartidos de Windows (KUSER_SHARED_DATA), que los
 * drivers leen sin llamar a nadie.
 * Todo escrito de cero desde la documentación pública (Microsoft Learn).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <unistd.h>
#include <sched.h>
#include <ucontext.h>
#include <sys/mman.h>
#include "nt.h"

/* ---- la hora ---- */
LONGLONG nt_ahora_1601(void)
{
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    return ((LONGLONG)t.tv_sec + 11644473600LL) * 10000000LL + t.tv_nsec / 100;
}
ULONGLONG nt_tiempo_100ns(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (ULONGLONG)t.tv_sec * 10000000ull + (ULONGLONG)t.tv_nsec / 100;
}
static MS LONGLONG KeQueryPerformanceCounter(LONGLONG *frec) { if (frec) *frec = 10000000; return (LONGLONG)nt_tiempo_100ns(); }
static MS void KeQuerySystemTimePrecise(LONGLONG *t) { *t = nt_ahora_1601(); }
static MS ULONGLONG KeQueryUnbiasedInterruptTime(void) { return nt_tiempo_100ns(); }
static MS ULONG KeQueryTimeIncrement(void) { return 156250; }
static MS void ExSystemTimeToLocalTime(const LONGLONG *s, LONGLONG *l) { *l = *s; }
static MS void ExQueryTimerResolution(ULONG *mx, ULONG *mn, ULONG *ahora) { *mx = 156250; *mn = 5000; *ahora = 156250; }
static MS ULONG ExSetTimerResolution(ULONG d, BOOLEAN pon) { return 156250; }

/* ---- la página de datos compartidos (KUSER_SHARED_DATA, en Windows en
 * FFFFF78000000000h): el código de un driver la lee sin llamar a nadie (el
 * contador de tics, la hora, la versión de Windows). Aquí no se puede poner
 * memoria en esa dirección: hay una copia en otra, y cuando el driver
 * tropieza al leer la de Windows se le cambia el registro que la apunta por
 * la nuestra y repite la instrucción (no se mira qué instrucción es). ---- */
#define KUSER 0xFFFFF78000000000ull
static unsigned char *kuser;
static volatile int kuser_usada;
static void kuser_pon_hora(void)
{
    ULONGLONG t = nt_tiempo_100ns(), tics = t / 156250; LONGLONG h = nt_ahora_1601();
    uint32_t v;
    /* cada hora son tres palabras (baja, alta, alta otra vez): se escribe la alta repetida lo primero */
    v = (uint32_t)(t >> 32); memcpy(kuser + 0x10, &v, 4); v = (uint32_t)t; memcpy(kuser + 0x08, &v, 4); v = (uint32_t)(t >> 32); memcpy(kuser + 0x0C, &v, 4);
    v = (uint32_t)((ULONGLONG)h >> 32); memcpy(kuser + 0x1C, &v, 4); v = (uint32_t)h; memcpy(kuser + 0x14, &v, 4); v = (uint32_t)((ULONGLONG)h >> 32); memcpy(kuser + 0x18, &v, 4);
    v = (uint32_t)(tics >> 32); memcpy(kuser + 0x328, &v, 4); v = (uint32_t)tics; memcpy(kuser + 0x320, &v, 4); v = (uint32_t)(tics >> 32); memcpy(kuser + 0x324, &v, 4);
}
static void *kuser_hilo(void *x) { for (;;) { usleep(4000); kuser_pon_hora(); } return NULL; }
void nt_kuser_prepara(void)
{
    if (kuser) return;
    kuser = mmap(NULL, 0x2000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (kuser == MAP_FAILED) { kuser = NULL; return; }
    uint32_t v;
    v = 0x0FA00000; memcpy(kuser + 0x004, &v, 4);                  /* TickCountMultiplier: 15,625 ms por tic */
    static const char raiz[] = "C:\\Windows";
    for (size_t i = 0; i < sizeof raiz; i++) kuser[0x30 + 2 * i] = (unsigned char)raiz[i];   /* NtSystemRoot */
    v = 19045; memcpy(kuser + 0x260, &v, 4);                        /* NtBuildNumber: Windows 10 22H2 */
    v = 1; memcpy(kuser + 0x264, &v, 4);                            /* NtProductType: de escritorio */
    kuser[0x268] = 1;                                               /* ProductTypeIsValid */
    v = 9; memcpy(kuser + 0x26A, &v, 2);                            /* NativeProcessorArchitecture: AMD64 */
    v = 10; memcpy(kuser + 0x26C, &v, 4);                           /* NtMajorVersion */
    v = 0; memcpy(kuser + 0x270, &v, 4);
    /* ProcessorFeatures: lo que tiene cualquier x86-64 (MMX, SSE, SSE2, NX, CMPXCHG16B, SSE3, RDTSC, PAE, XSAVE) */
    static const unsigned char rasgos[] = { 3, 6, 8, 9, 10, 12, 13, 14, 17 };
    for (size_t i = 0; i < sizeof rasgos; i++) kuser[0x274 + rasgos[i]] = 1;
    v = 0x110; memcpy(kuser + 0x2D0, &v, 4);                        /* SuiteMask: un Windows de un solo usuario */
    v = (uint32_t)((maq && maq->memoria ? maq->memoria : (8ull << 30)) >> 12); memcpy(kuser + 0x2E8, &v, 4);   /* NumberOfPhysicalPages */
    uint64_t q = 10000000; memcpy(kuser + 0x300, &q, 8);            /* QpcFrequency */
    v = 1; memcpy(kuser + 0x3C0, &v, 4);                            /* ActiveProcessorCount */
    v = 1; memcpy(kuser + 0x3C4, &v, 2);                            /* ActiveGroupCount */
    kuser_pon_hora();
    nt_vigila(kuser, 0x1000, "los datos compartidos de Windows (KUSER_SHARED_DATA)");
}
int nt_kuser_arregla(void *gregs)
{
    greg_t *g = gregs; int n = 0;
    /* la otra forma de leerla: con la dirección entera dentro de la instrucción («mov al/ax/eax/rax, [dirección
     * de 64 bits]»: A0h o A1h, con 66h o REX delante). Ahí no hay registro que cambiar: se hace la lectura. Solo se
     * mira la instrucción en la que el procesador se ha parado. */
    if (kuser) {
        const unsigned char *p = (const unsigned char *)g[REG_RIP]; int dieciseis = 0, rex = 0;
        if (*p == 0x66) { dieciseis = 1; p++; }
        if ((*p & 0xF0) == 0x40) rex = *p++;
        if (*p == 0xA0 || *p == 0xA1) {
            uint64_t d; memcpy(&d, p + 1, 8);
            if (d >= KUSER && d < KUSER + 0x1000 - 8) {
                const unsigned char *o = kuser + (d - KUSER); uint64_t v = 0;
                int tam = *p == 0xA0 ? 1 : (rex & 8) ? 8 : dieciseis ? 2 : 4;
                memcpy(&v, o, (size_t)tam);
                if (tam == 8 || tam == 4) g[REG_RAX] = (greg_t)v;
                else if (tam == 2) g[REG_RAX] = (greg_t)(((uint64_t)g[REG_RAX] & ~0xFFFFull) | v);
                else g[REG_RAX] = (greg_t)(((uint64_t)g[REG_RAX] & ~0xFFull) | v);
                g[REG_RIP] = (greg_t)(p + 9);
                if (!__atomic_exchange_n(&kuser_usada, 1, __ATOMIC_ACQ_REL)) { pthread_t t; pthread_create(&t, NULL, kuser_hilo, NULL); }
                return 1;
            }
        }
    }
    static const int r[15] = { REG_RAX, REG_RCX, REG_RDX, REG_RBX, REG_RBP, REG_RSI, REG_RDI, REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15 };
    if (!kuser) return 0;
    for (int i = 0; i < 15; i++) {
        uint64_t v = (uint64_t)g[r[i]];
        if (v >= KUSER && v < KUSER + 0x1000) { g[r[i]] = (greg_t)((uint64_t)(uintptr_t)kuser + (v - KUSER)); n++; }
    }
    if (n && !__atomic_exchange_n(&kuser_usada, 1, __ATOMIC_ACQ_REL)) {
        pthread_t t; pthread_create(&t, NULL, kuser_hilo, NULL);
    }
    return n;
}

/* ---- los DPC: una cola y un hilo que los corre con el IRQL en 2 ---- */
static pthread_mutex_t dpc_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t dpc_c = PTHREAD_COND_INITIALIZER, dpc_vacio = PTHREAD_COND_INITIALIZER;
static struct dpc *dpc_pri, *dpc_ult; static int dpc_corre, dpc_hilo_va;
static char dpc_marca;                                  /* su dirección en «datos» = está en la cola */
static void *dpc_hilo(void *x)
{
    nt_hilo_prepara(); nt_hilo_clase("el de los DPC (KeInsertQueueDpc)");
    pthread_mutex_lock(&dpc_m);
    for (;;) {
        while (!dpc_pri) { pthread_cond_broadcast(&dpc_vacio); pthread_cond_wait(&dpc_c, &dpc_m); }
        struct dpc *d = dpc_pri; dpc_pri = d->sig; if (!dpc_pri) dpc_ult = NULL;
        d->datos = NULL; d->sig = NULL;
        PVOID ctx = d->ctx, a1 = d->a1, a2 = d->a2;
        dpc_corre = 1; pthread_mutex_unlock(&dpc_m);
        nt_pon_irql(2); d->rutina(d, ctx, a1, a2); nt_pon_irql(0);
        pthread_mutex_lock(&dpc_m); dpc_corre = 0;
    }
    return NULL;
}
static MS void KeInitializeDpc(struct dpc *d, PVOID rutina, PVOID ctx)
{ memset(d, 0, sizeof *d); d->info = 0x13; d->rutina = rutina; d->ctx = ctx; }
static MS void KeInitializeThreadedDpc(struct dpc *d, PVOID rutina, PVOID ctx)
{ memset(d, 0, sizeof *d); d->info = 0x1A; d->rutina = rutina; d->ctx = ctx; }
static MS BOOLEAN KeInsertQueueDpc(struct dpc *d, PVOID a1, PVOID a2)
{
    pthread_mutex_lock(&dpc_m);
    if (d->datos) { pthread_mutex_unlock(&dpc_m); return 0; }
    if (!dpc_hilo_va) { dpc_hilo_va = 1; pthread_t t; pthread_create(&t, NULL, dpc_hilo, NULL); }
    d->datos = &dpc_marca; d->a1 = a1; d->a2 = a2; d->sig = NULL;
    if (dpc_ult) dpc_ult->sig = d; else dpc_pri = d;
    dpc_ult = d;
    pthread_cond_signal(&dpc_c); pthread_mutex_unlock(&dpc_m);
    return 1;
}
static MS BOOLEAN KeRemoveQueueDpc(struct dpc *d)
{
    BOOLEAN r = 0;
    pthread_mutex_lock(&dpc_m);
    for (struct dpc **p = &dpc_pri, *ant = NULL; *p; ant = *p, p = (struct dpc **)&(*p)->sig) if (*p == d) {
        *p = d->sig; if (dpc_ult == d) dpc_ult = ant;
        d->datos = NULL; d->sig = NULL; r = 1; break;
    }
    pthread_mutex_unlock(&dpc_m);
    return r;
}
static MS void KeSetImportanceDpc(struct dpc *d, int imp) { }
void nt2_espera_dpc(void)
{
    if (irql_ >= 2) return;                             /* desde un DPC no se puede esperar a los DPC */
    NT_ESPERA("KeFlushQueuedDpcs (a que acaben los DPC en cola)", NULL, 1);
    pthread_mutex_lock(&dpc_m);
    while (dpc_pri || dpc_corre) pthread_cond_wait(&dpc_vacio, &dpc_m);
    pthread_mutex_unlock(&dpc_m);
    NT_ESPERA_FIN();
}

/* ---- los relojes (KTIMER): la lista de los armados y un hilo ---- */
static pthread_mutex_t rel_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t rel_c;
static struct reloj **rel; static int rel_n, rel_cabe, rel_hilo_va;
static void rel_quita(struct reloj *r)
{ for (int i = 0; i < rel_n; i++) if (rel[i] == r) { rel[i] = rel[--rel_n]; break; } r->c.r2 = 0; }
static void *rel_hilo(void *x)
{
    nt_hilo_prepara(); nt_hilo_clase("el de los relojes (KeSetTimer)");
    pthread_mutex_lock(&rel_m);
    for (;;) {
        ULONGLONG ahora = nt_tiempo_100ns(), prox = ~0ull; struct reloj *toca = NULL;
        for (int i = 0; i < rel_n; i++) { if (rel[i]->vence <= ahora) { toca = rel[i]; break; } if (rel[i]->vence < prox) prox = rel[i]->vence; }
        if (toca) {
            struct dpc *d = toca->dpc;
            if (toca->periodo) toca->vence = ahora + (ULONGLONG)toca->periodo * 10000; else rel_quita(toca);
            pthread_mutex_unlock(&rel_m);
            pthread_mutex_lock(&ob_m); toca->c.SignalState = 1; ob_despierta(&toca->c); pthread_mutex_unlock(&ob_m);
            if (d) KeInsertQueueDpc(d, NULL, NULL);
            pthread_mutex_lock(&rel_m);
            continue;
        }
        if (prox == ~0ull) pthread_cond_wait(&rel_c, &rel_m);
        else {
            struct timespec t = { (time_t)(prox / 10000000), (long)(prox % 10000000) * 100 };
            pthread_cond_timedwait(&rel_c, &rel_m, &t);
        }
    }
    return NULL;
}
static MS void KeInitializeTimerEx(struct reloj *r, int tipo)
{ memset(r, 0, sizeof *r); r->c.Type = tipo ? T_RELOJ_SINC : T_RELOJ; r->c.Size = sizeof *r / 4; r->c.Espera.Flink = r->c.Espera.Blink = &r->c.Espera; }
static MS void KeInitializeTimer(struct reloj *r) { KeInitializeTimerEx(r, 0); }
static MS BOOLEAN KeSetTimerEx(struct reloj *r, LONGLONG cuando, LONG periodo_ms, struct dpc *d)
{
    LONGLONG falta = cuando < 0 ? -cuando : cuando - nt_ahora_1601();
    if (falta < 0) falta = 0;
    pthread_mutex_lock(&rel_m);
    BOOLEAN estaba = r->c.r2 != 0;
    if (!estaba) {
        if (rel_n >= rel_cabe) { int c = rel_cabe ? rel_cabe * 2 : 64; struct reloj **t = realloc(rel, (size_t)c * sizeof *t); if (!t) { pthread_mutex_unlock(&rel_m); return 0; } rel = t; rel_cabe = c; }
        rel[rel_n++] = r; r->c.r2 = 1;
    }
    r->vence = nt_tiempo_100ns() + (ULONGLONG)falta; r->dpc = d; r->periodo = periodo_ms > 0 ? (ULONG)periodo_ms : 0;
    pthread_mutex_lock(&ob_m); r->c.SignalState = 0; pthread_mutex_unlock(&ob_m);
    if (!rel_hilo_va) { rel_hilo_va = 1; pthread_t t; pthread_create(&t, NULL, rel_hilo, NULL); }
    pthread_cond_signal(&rel_c); pthread_mutex_unlock(&rel_m);
    return estaba;
}
static MS BOOLEAN KeSetTimer(struct reloj *r, LONGLONG cuando, struct dpc *d) { return KeSetTimerEx(r, cuando, 0, d); }
static MS BOOLEAN KeCancelTimer(struct reloj *r)
{
    pthread_mutex_lock(&rel_m); BOOLEAN estaba = r->c.r2 != 0; if (estaba) rel_quita(r); pthread_mutex_unlock(&rel_m);
    return estaba;
}
/* los relojes «EX_TIMER» (los de Windows 8.1 en adelante): un KTIMER con su DPC, que llama a la rutina */
struct ex_reloj { struct reloj r; struct dpc d; MS void (*rutina)(PVOID, PVOID); PVOID ctx; };
static MS void ex_reloj_dpc(struct dpc *d, PVOID ctx, PVOID a1, PVOID a2) { struct ex_reloj *e = ctx; if (e->rutina) e->rutina(e, e->ctx); }
static MS PVOID ExAllocateTimer(PVOID rutina, PVOID ctx, ULONG atributos)
{
    struct ex_reloj *e = calloc(1, sizeof *e); if (!e) return NULL;
    KeInitializeTimerEx(&e->r, 0); KeInitializeDpc(&e->d, ex_reloj_dpc, e); e->rutina = rutina; e->ctx = ctx;
    return e;
}
static MS BOOLEAN ExSetTimer(struct ex_reloj *e, LONGLONG cuando, LONGLONG periodo, PVOID param)
{ return KeSetTimerEx(&e->r, cuando, (LONG)(periodo / 10000), &e->d); }
static MS BOOLEAN ExCancelTimer(struct ex_reloj *e, PVOID param) { return KeCancelTimer(&e->r); }
static MS BOOLEAN ExDeleteTimer(struct ex_reloj *e, BOOLEAN cancela, BOOLEAN espera, PVOID param)
{ BOOLEAN r = KeCancelTimer(&e->r); KeRemoveQueueDpc(&e->d); if (espera) nt2_espera_dpc(); free(e); return r; }

/* ---- los trabajos (work items): una cola y dos hilos, con el IRQL en 0 ---- */
struct trabajo { struct trabajo *sig; int clase; PVOID rutina, a, b, c; };
static pthread_mutex_t tra_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t tra_c = PTHREAD_COND_INITIALIZER;
static struct trabajo *tra_pri, *tra_ult; static int tra_hilos;
static void *tra_hilo(void *x)
{
    nt_hilo_prepara(); nt_hilo_clase("uno de los de trabajos en cola (IoQueueWorkItem)");
    pthread_mutex_lock(&tra_m);
    for (;;) {
        while (!tra_pri) pthread_cond_wait(&tra_c, &tra_m);
        struct trabajo *t = tra_pri; tra_pri = t->sig; if (!tra_pri) tra_ult = NULL;
        pthread_mutex_unlock(&tra_m);
        if (t->clase == 0) ((MS void (*)(PVOID))t->rutina)(t->a);
        else if (t->clase == 1) ((MS void (*)(PVOID, PVOID))t->rutina)(t->a, t->b);
        else ((MS void (*)(PVOID, PVOID, PVOID))t->rutina)(t->a, t->b, t->c);
        free(t);
        pthread_mutex_lock(&tra_m);
    }
    return NULL;
}
static void trabajo(int clase, PVOID rutina, PVOID a, PVOID b, PVOID c)
{
    struct trabajo *t = calloc(1, sizeof *t); if (!t) return;
    t->clase = clase; t->rutina = rutina; t->a = a; t->b = b; t->c = c;
    pthread_mutex_lock(&tra_m);
    while (tra_hilos < 2) { tra_hilos++; pthread_t h; pthread_create(&h, NULL, tra_hilo, NULL); }
    if (tra_ult) tra_ult->sig = t; else tra_pri = t;
    tra_ult = t;
    pthread_cond_signal(&tra_c); pthread_mutex_unlock(&tra_m);
}
struct item_ex { LIST_ENTRY l; PVOID rutina, param; };                  /* WORK_QUEUE_ITEM */
static MS void ExQueueWorkItem(struct item_ex *i, int cola) { trabajo(0, i->rutina, i->param, NULL, NULL); }
struct item_io { PVOID objeto; PVOID r_[7]; };                          /* IO_WORKITEM: es opaco; aquí, 64 octetos */
static MS ULONG IoSizeofWorkItem(void) { return sizeof(struct item_io); }
static MS void IoInitializeWorkItem(PVOID objeto, struct item_io *i) { memset(i, 0, sizeof *i); i->objeto = objeto; }
static MS void IoUninitializeWorkItem(struct item_io *i) { }
static MS PVOID IoAllocateWorkItem(PVOID aparato) { struct item_io *i = calloc(1, sizeof *i); if (i) i->objeto = aparato; return i; }
static MS void IoFreeWorkItem(PVOID i) { free(i); }
static MS void IoQueueWorkItem(struct item_io *i, PVOID rutina, int cola, PVOID ctx) { trabajo(1, rutina, i->objeto, ctx, NULL); }
static MS void IoQueueWorkItemEx(struct item_io *i, PVOID rutina, int cola, PVOID ctx) { trabajo(2, rutina, i->objeto, ctx, i); }

/* ---- sucesos, mutantes y semáforos ---- */
static MS LONG KeReadStateEvent(KEVENT *e) { return e->SignalState; }
static MS LONG KeResetEvent(KEVENT *e) { pthread_mutex_lock(&ob_m); LONG a = e->SignalState; e->SignalState = 0; pthread_mutex_unlock(&ob_m); return a; }
static MS void KeInitializeMutex(struct mutante *m, ULONG nivel)
{ memset(m, 0, sizeof *m); m->c.Type = T_MUTANTE; m->c.Size = sizeof *m / 4; m->c.SignalState = 1; m->c.Espera.Flink = m->c.Espera.Blink = &m->c.Espera; }
static MS LONG KeReleaseMutex(struct mutante *m, BOOLEAN espera)
{
    pthread_mutex_lock(&ob_m); LONG a = m->c.SignalState;
    if (m->c.SignalState < 1) m->c.SignalState++;
    if (m->c.SignalState == 1) { m->dueno = NULL; ob_despierta(m); }
    pthread_mutex_unlock(&ob_m); return a;
}
static MS void KeInitializeSemaphore(struct semaforo *s, LONG cuenta, LONG limite)
{ memset(s, 0, sizeof *s); s->c.Type = T_SEMAFORO; s->c.Size = sizeof *s / 4; s->c.SignalState = cuenta; s->limite = limite; s->c.Espera.Flink = s->c.Espera.Blink = &s->c.Espera; }
static MS LONG KeReleaseSemaphore(struct semaforo *s, LONG inc, LONG cuanto, BOOLEAN espera)
{
    pthread_mutex_lock(&ob_m); LONG a = s->c.SignalState;
    if (a + cuanto <= s->limite && cuanto > 0) { s->c.SignalState = a + cuanto; ob_despierta(s); }
    pthread_mutex_unlock(&ob_m); return a;
}
static MS LONG KeReadStateSemaphore(struct semaforo *s) { return s->c.SignalState; }
/* (con ob_m) ¿se cumple la espera de varios? Si sí, se toman y se pone el resultado. Un objeto repetido cuenta y se
 * toma UNA vez (un semáforo repetido en «todos» no se gasta dos veces; un suceso repetido no hace falta dos veces). */
static int mira_varios(ULONG n, PVOID *o, int clase, NTSTATUS *r)
{
    int uno = -1, todos = 1;
    for (ULONG i = 0; i < n; i++) { if (ob_listo(o[i])) { if (uno < 0) uno = (int)i; } else todos = 0; }
    if (clase == 1) {                                   /* WaitAny: el primero listo */
        if (uno < 0) return 0;
        ob_toma(o[uno]); *r = (NTSTATUS)uno; return 1;
    }
    if (!todos) return 0;                               /* WaitAll */
    for (ULONG i = 0; i < n; i++) {
        int antes = 0; for (ULONG j = 0; j < i && !antes; j++) antes = o[j] == o[i];
        if (!antes) ob_toma(o[i]);
    }
    *r = STATUS_SUCCESS; return 1;
}
static MS NTSTATUS KeWaitForMultipleObjects(ULONG n, PVOID *o, int clase, int razon, int modo, BOOLEAN alerta, LONGLONG *plazo, PVOID bloques)
{
    NTSTATUS r = STATUS_TIMEOUT; struct timespec hasta;
    if (!n || n > 64) return STATUS_INVALID_PARAMETER;
    if (plazo) ob_fecha(&hasta, plazo);
    NT_ESPERA("KeWaitForMultipleObjects (el primero)", o[0], !plazo);
    pthread_mutex_lock(&ob_m);
    for (int vez = 0;; vez++) {
        int hecho = mira_varios(n, o, clase, &r);
        if (hecho) break;
        if (vez) es_cuentas.en_balde++;
        if (ob_espera((const void *const *)o, (int)n, plazo ? &hasta : NULL) == ETIMEDOUT) {
            mira_varios(n, o, clase, &r);               /* una última mirada y, si no, se acabó el plazo */
            break;
        }
    }
    pthread_mutex_unlock(&ob_m);
    NT_ESPERA_FIN();
    return r;
}

/* ---- «fast mutex» y «guarded mutex» (la misma forma: Count a 1 es libre) ---- */
struct fmutex { LONG cuenta; ULONG r_; PVOID dueno; ULONG disputas; ULONG r2; KEVENT suceso; ULONG irql_antes; ULONG r3; };   /* 56 */
static void fm_toma(struct fmutex *m)
{
    NT_ESPERA("un cerrojo rápido (fast o guarded mutex)", m, 1);
    pthread_mutex_lock(&ob_m);
    for (int vez = 0; m->cuenta != 1; vez++) { if (vez) es_cuentas.en_balde++; ob_espera1(m, NULL); }
    m->cuenta = 0; m->dueno = nt_hilo_actual();
    pthread_mutex_unlock(&ob_m);
    NT_ESPERA_FIN();
}
static void fm_suelta(struct fmutex *m)
{ pthread_mutex_lock(&ob_m); m->cuenta = 1; m->dueno = NULL; ob_despierta(m); pthread_mutex_unlock(&ob_m); }
static MS void ExAcquireFastMutex(struct fmutex *m) { KIRQL a = irql_; fm_toma(m); m->irql_antes = a; if (irql_ < 1) nt_pon_irql(1); }
static MS void ExReleaseFastMutex(struct fmutex *m) { KIRQL a = (KIRQL)m->irql_antes; fm_suelta(m); nt_pon_irql(a); }
static MS void ExAcquireFastMutexUnsafe(struct fmutex *m) { fm_toma(m); }
static MS void ExReleaseFastMutexUnsafe(struct fmutex *m) { fm_suelta(m); }
static MS void KeInitializeGuardedMutex(struct fmutex *m)
{ memset(m, 0, sizeof *m); m->cuenta = 1; KeInitializeEvent(&m->suceso, T_SINC, 0); }
static MS void KeAcquireGuardedMutex(struct fmutex *m) { fm_toma(m); }
static MS void KeReleaseGuardedMutex(struct fmutex *m) { fm_suelta(m); }

/* ---- los recursos (ERESOURCE): un escritor (que puede repetir) o varios
 * lectores. ERESOURCE es opaco para el driver (104 octetos): lo de dentro es nuestro ---- */
struct recurso { ULONG marca; LONG escritor; PVOID dueno; LONG lectores; };
static MS NTSTATUS ExInitializeResourceLite(struct recurso *r) { memset(r, 0, 0x68); r->marca = 0x52454355; return STATUS_SUCCESS; }
static MS NTSTATUS ExDeleteResourceLite(struct recurso *r) { r->marca = 0; return STATUS_SUCCESS; }
static MS BOOLEAN ExAcquireResourceExclusiveLite(struct recurso *r, BOOLEAN espera)
{
    PVOID yo = nt_hilo_actual(); BOOLEAN bien = 1;
    NT_ESPERA("un recurso (ERESOURCE), para él solo", r, 1);
    pthread_mutex_lock(&ob_m);
    while (!((r->escritor == 0 && r->lectores == 0) || r->dueno == yo)) {
        if (!espera) { bien = 0; break; }
        ob_espera1(r, NULL);
    }
    if (bien) { r->escritor++; r->dueno = yo; }
    pthread_mutex_unlock(&ob_m);
    NT_ESPERA_FIN();
    return bien;
}
static MS BOOLEAN ExAcquireResourceSharedLite(struct recurso *r, BOOLEAN espera)
{
    PVOID yo = nt_hilo_actual(); BOOLEAN bien = 1;
    NT_ESPERA("un recurso (ERESOURCE), compartido", r, 1);
    pthread_mutex_lock(&ob_m);
    while (r->escritor && r->dueno != yo) {
        if (!espera) { bien = 0; break; }
        ob_espera1(r, NULL);
    }
    if (bien) { if (r->escritor) r->escritor++; else r->lectores++; }
    pthread_mutex_unlock(&ob_m);
    NT_ESPERA_FIN();
    return bien;
}
static MS void ExReleaseResourceLite(struct recurso *r)
{
    pthread_mutex_lock(&ob_m);
    if (r->escritor > 0 && r->dueno == nt_hilo_actual()) { if (!--r->escritor) r->dueno = NULL; }
    else if (r->lectores > 0) r->lectores--;
    ob_despierta(r); pthread_mutex_unlock(&ob_m);
}
static MS BOOLEAN ExIsResourceAcquiredExclusiveLite(struct recurso *r) { return r->escritor > 0 && r->dueno == nt_hilo_actual(); }
static MS ULONG ExIsResourceAcquiredSharedLite(struct recurso *r) { return r->escritor > 0 && r->dueno == nt_hilo_actual() ? (ULONG)r->escritor : (ULONG)r->lectores; }
static MS void ExConvertExclusiveToSharedLite(struct recurso *r)
{ pthread_mutex_lock(&ob_m); r->escritor = 0; r->dueno = NULL; r->lectores = 1; ob_despierta(r); pthread_mutex_unlock(&ob_m); }
static MS PVOID ExEnterCriticalRegionAndAcquireResourceExclusive(struct recurso *r) { ExAcquireResourceExclusiveLite(r, 1); return NULL; }
static MS void ExReleaseResourceAndLeaveCriticalRegion(struct recurso *r) { ExReleaseResourceLite(r); }
static MS void KeEnterCriticalRegion(void) { }
static MS void KeLeaveCriticalRegion(void) { }

/* ---- el IRQL y más cerrojos de espera activa ---- */
static MS KIRQL KfRaiseIrql(KIRQL q) { KIRQL a = irql_; nt_pon_irql(q); return a; }
static MS void KeLowerIrql(KIRQL q) { nt_pon_irql(q); }
static MS BOOLEAN KeTryToAcquireSpinLockAtDpcLevel(ULONG_PTR *c) { return !__atomic_exchange_n(c, 1, __ATOMIC_ACQUIRE); }
struct asa_cola { PVOID sig; ULONG_PTR *cerrojo; KIRQL antes; };        /* KLOCK_QUEUE_HANDLE */
static MS void KeAcquireInStackQueuedSpinLock(ULONG_PTR *c, struct asa_cola *a) { a->sig = NULL; a->cerrojo = c; a->antes = irql_; nt_pon_irql(2); nt_toma(c); }
static MS void KeReleaseInStackQueuedSpinLock(struct asa_cola *a) { __atomic_store_n(a->cerrojo, 0, __ATOMIC_RELEASE); nt_pon_irql(a->antes); }

/* ---- las listas «sin cerrojo» (SLIST): la cabecera, 16 octetos: cuántos
 * (16 bits) y el primero; aquí, con un cerrojo corto para todas ---- */
struct slist { ULONGLONG cuantos; PVOID primero; };
static ULONG_PTR sl_c;
static MS void InitializeSListHead(struct slist *l) { l->cuantos = 0; l->primero = NULL; }
static MS PVOID ExpInterlockedPushEntrySList(struct slist *l, PVOID *e)
{ nt_toma(&sl_c); PVOID a = l->primero; *e = a; l->primero = e; l->cuantos = (l->cuantos & ~0xFFFFull) | ((l->cuantos + 1) & 0xFFFF); __atomic_store_n(&sl_c, 0, __ATOMIC_RELEASE); return a; }
static MS PVOID ExpInterlockedPopEntrySList(struct slist *l)
{ nt_toma(&sl_c); PVOID *e = l->primero; if (e) { l->primero = *e; l->cuantos = (l->cuantos & ~0xFFFFull) | ((l->cuantos - 1) & 0xFFFF); } __atomic_store_n(&sl_c, 0, __ATOMIC_RELEASE); return e; }
static MS USHORT ExQueryDepthSList(struct slist *l) { return (USHORT)(l->cuantos & 0xFFFF); }

/* ---- los procesadores: uno (el servicio corre el código del driver con
 * hilos normales; decirle «un procesador» le ahorra repartir por núcleos) ---- */
static MS ULONG_PTR KeQueryActiveProcessors(void) { return 1; }
static MS ULONG KeQueryMaximumProcessorCount(void) { return 1; }
static MS ULONG KeQueryMaximumProcessorCountEx(USHORT grupo) { wd_traza("nt: KeQueryMaximumProcessorCountEx(%u)", grupo); return 1; }
static MS NTSTATUS KeQueryLogicalProcessorRelationship(PVOID proc, int relacion, unsigned char *b, ULONG *largo)
{
    /* SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX: un núcleo, un paquete, un nodo, un grupo y sus cachés (L1 de datos y de
     * código, L2 y L3: las medidas de un procesador corriente; no se miran las de verdad) */
    unsigned char t[8][80]; ULONG n[8], total = 0; int k = 0;
    static const struct { int rel; int nivel, tipo; ULONG tam; int vias; } e_[8] = {
        { 0, 0, 0, 0, 0 }, { 3, 0, 0, 0, 0 }, { 1, 0, 0, 0, 0 }, { 4, 0, 0, 0, 0 },
        { 2, 1, 2, 32u << 10, 8 }, { 2, 1, 1, 32u << 10, 8 }, { 2, 2, 0, 256u << 10, 4 }, { 2, 3, 0, 6u << 20, 12 } };
    for (int i = 0; i < 8; i++) {
        int rel = e_[i].rel;
        if (relacion != 0xFFFF && relacion != rel) continue;
        unsigned char *e = t[k]; memset(e, 0, 80);
        ULONG tam = rel == 4 ? 80 : rel == 2 ? 56 : 48; uint32_t r32 = (uint32_t)rel;
        memcpy(e, &r32, 4); memcpy(e + 4, &tam, 4);
        if (rel == 0 || rel == 3) { e[8 + 22] = 1; e[8 + 24] = 1; }                 /* GroupCount = 1; GroupMask[0].Mask = 1 */
        else if (rel == 1) { e[8 + 24] = 1; }                                       /* nodo 0; GroupMask.Mask = 1 */
        else if (rel == 2) {                                                        /* nivel, vías, línea de 64, tamaño, tipo; GroupCount; máscara */
            e[8] = (unsigned char)e_[i].nivel; e[9] = (unsigned char)e_[i].vias; e[10] = 64; memcpy(e + 12, &e_[i].tam, 4);
            uint32_t tp = (uint32_t)e_[i].tipo; memcpy(e + 16, &tp, 4); e[8 + 30] = 1; e[8 + 32] = 1;
        }
        else { e[8] = 1; e[8 + 2] = 1; e[8 + 24] = 1; e[8 + 25] = 1; e[8 + 24 + 40] = 1; }   /* 1 grupo: 1 procesador, máscara 1 */
        n[k] = tam; total += tam; k++;
    }
    wd_traza("nt: KeQueryLogicalProcessorRelationship(procesador %p, relación %d, sitio para %u): hacen falta %u", proc, relacion, b && largo ? *largo : 0, total);
    if (!k) return STATUS_INVALID_PARAMETER;
    if (!b || *largo < total) { *largo = total; return (NTSTATUS)0xC0000004; }      /* STATUS_INFO_LENGTH_MISMATCH */
    ULONG d = 0; for (int i = 0; i < k; i++) { memcpy(b + d, t[i], n[i]); d += n[i]; }
    *largo = total; return STATUS_SUCCESS;
}

/* lo mismo, con «grupos» de procesadores (lo de Windows 7 en adelante; un driver de hoy las busca por su nombre) */
struct numero_proc { USHORT grupo; UCHAR numero, r_; };
struct afinidad { ULONG_PTR mascara; USHORT grupo; USHORT r_[3]; };
static MS ULONG KeGetCurrentProcessorNumberEx(struct numero_proc *p) { if (p) { p->grupo = 0; p->numero = 0; p->r_ = 0; } return 0; }
static MS USHORT KeQueryActiveGroupCount(void) { return 1; }
static MS USHORT KeQueryMaximumGroupCount(void) { return 1; }
static MS ULONG_PTR KeQueryGroupAffinity(USHORT grupo) { return grupo ? 0 : 1; }
static MS ULONG KeQueryActiveProcessorCountEx(USHORT grupo) { return grupo == 0 || grupo == 0xFFFF ? 1 : 0; }
static MS ULONG KeQueryActiveProcessorCount(ULONG_PTR *m) { if (m) *m = 1; return 1; }
static MS NTSTATUS KeGetProcessorNumberFromIndex(ULONG i, struct numero_proc *p) { if (i) return STATUS_INVALID_PARAMETER; p->grupo = 0; p->numero = 0; p->r_ = 0; return STATUS_SUCCESS; }
static MS ULONG KeGetProcessorIndexFromNumber(struct numero_proc *p) { return p->grupo == 0 && p->numero == 0 ? 0 : 0xFFFFFFFF; }
static MS void KeSetSystemGroupAffinityThread(struct afinidad *a, struct afinidad *antes) { if (antes) { memset(antes, 0, sizeof *antes); antes->mascara = 1; } }
static MS void KeRevertToUserGroupAffinityThread(struct afinidad *antes) { }
static MS ULONG_PTR KeSetSystemAffinityThreadEx(ULONG_PTR m) { return 1; }
static MS void KeSetSystemAffinityThread(ULONG_PTR m) { }
static MS void KeRevertToUserAffinityThreadEx(ULONG_PTR m) { }
static MS void KeRevertToUserAffinityThread(void) { }
static MS USHORT KeQueryHighestNodeNumber(void) { return 0; }
static MS USHORT KeGetCurrentNodeNumber(void) { return 0; }
static MS void KeQueryNodeActiveAffinity(USHORT nodo, struct afinidad *a, USHORT *n) { if (a) { memset(a, 0, sizeof *a); a->mascara = nodo ? 0 : 1; } if (n) *n = nodo ? 0 : 1; }
static MS NTSTATUS KeSetTargetProcessorDpcEx(struct dpc *d, struct numero_proc *p) { return STATUS_SUCCESS; }
static MS void KeSetTargetProcessorDpc(struct dpc *d, char n) { }
static MS ULONG KeGetCurrentProcessorNumber(void) { return 0; }
static MS BOOLEAN KeAreApcsDisabled(void) { return irql_ >= 1; }
static MS BOOLEAN KeAreAllApcsDisabled(void) { return irql_ >= 1; }
static MS PVOID KeGetCurrentThread_(void) { return nt_hilo_actual(); }

/* ---- la tabla ---- */
static int dichas_n; static const char *dichas[256];
void nt_una_vez(const char *nombre)
{
    for (int i = 0; i < dichas_n; i++) if (dichas[i] == nombre) return;
    if (dichas_n < 256) dichas[dichas_n++] = nombre;
    wd_di("  (el driver usa %s, que aquí es de compromiso: contesta sin hacer lo que hace Windows)", nombre);
}
#define F(x) { #x, (void *)x, 0, NULL }
const struct exporta nt2_tabla[] = {
    F(KeQueryPerformanceCounter), F(KeQuerySystemTimePrecise), F(KeQueryUnbiasedInterruptTime), F(KeQueryTimeIncrement),
    F(ExSystemTimeToLocalTime), F(ExQueryTimerResolution), F(ExSetTimerResolution),
    F(KeInitializeDpc), F(KeInitializeThreadedDpc), F(KeInsertQueueDpc), F(KeRemoveQueueDpc), F(KeSetImportanceDpc),
    F(KeInitializeTimer), F(KeInitializeTimerEx), F(KeSetTimer), F(KeSetTimerEx), F(KeCancelTimer),
    F(ExAllocateTimer), F(ExSetTimer), F(ExCancelTimer), F(ExDeleteTimer),
    F(ExQueueWorkItem), F(IoSizeofWorkItem), F(IoInitializeWorkItem), F(IoUninitializeWorkItem), F(IoAllocateWorkItem),
    F(IoFreeWorkItem), F(IoQueueWorkItem), F(IoQueueWorkItemEx),
    F(KeReadStateEvent), F(KeResetEvent), F(KeInitializeMutex), F(KeReleaseMutex), F(KeInitializeSemaphore),
    F(KeReleaseSemaphore), F(KeReadStateSemaphore), F(KeWaitForMultipleObjects),
    F(ExAcquireFastMutex), F(ExReleaseFastMutex), F(ExAcquireFastMutexUnsafe), F(ExReleaseFastMutexUnsafe),
    F(KeInitializeGuardedMutex), F(KeAcquireGuardedMutex), F(KeReleaseGuardedMutex),
    F(ExInitializeResourceLite), F(ExDeleteResourceLite), F(ExAcquireResourceExclusiveLite), F(ExAcquireResourceSharedLite),
    { "ExAcquireSharedStarveExclusive", (void *)ExAcquireResourceSharedLite, 0, NULL },
    F(ExReleaseResourceLite), F(ExIsResourceAcquiredExclusiveLite), F(ExIsResourceAcquiredSharedLite), F(ExConvertExclusiveToSharedLite),
    F(ExEnterCriticalRegionAndAcquireResourceExclusive), F(ExReleaseResourceAndLeaveCriticalRegion),
    F(KeEnterCriticalRegion), F(KeLeaveCriticalRegion),
    F(KfRaiseIrql), F(KeLowerIrql), F(KeTryToAcquireSpinLockAtDpcLevel), F(KeAcquireInStackQueuedSpinLock), F(KeReleaseInStackQueuedSpinLock),
    F(InitializeSListHead), F(ExpInterlockedPushEntrySList), F(ExpInterlockedPopEntrySList), F(ExQueryDepthSList),
    F(KeQueryActiveProcessors), F(KeQueryMaximumProcessorCount), F(KeQueryMaximumProcessorCountEx), F(KeQueryLogicalProcessorRelationship),
    F(KeGetCurrentProcessorNumberEx), F(KeQueryActiveGroupCount), F(KeQueryMaximumGroupCount), F(KeQueryGroupAffinity), F(KeQueryActiveProcessorCountEx),
    F(KeQueryActiveProcessorCount), F(KeGetProcessorNumberFromIndex), F(KeGetProcessorIndexFromNumber), F(KeSetSystemGroupAffinityThread),
    F(KeRevertToUserGroupAffinityThread), F(KeSetSystemAffinityThreadEx), F(KeSetSystemAffinityThread), F(KeRevertToUserAffinityThreadEx),
    F(KeRevertToUserAffinityThread), F(KeQueryHighestNodeNumber), F(KeGetCurrentNodeNumber), F(KeQueryNodeActiveAffinity),
    F(KeSetTargetProcessorDpcEx), F(KeSetTargetProcessorDpc), F(KeGetCurrentProcessorNumber), F(KeAreApcsDisabled), F(KeAreAllApcsDisabled),
    { "KeGetCurrentThread", (void *)KeGetCurrentThread_, 0, NULL }, { "PsGetCurrentThread", (void *)KeGetCurrentThread_, 0, NULL },
};
const int nt2_n = (int)(sizeof nt2_tabla / sizeof nt2_tabla[0]);
#undef F

static const struct exporta *en_tablas(const char *nombre, const char *dll)
{
    const struct exporta *t[4] = { nt2_tabla, nt3_tabla, ntreg_tabla, ntio_tabla }; const int n[4] = { nt2_n, nt3_n, ntreg_n, ntio_n };
    for (int k = 0; k < 4; k++) for (int i = 0; i < n[k]; i++) if (!strcmp(t[k][i].n, nombre)) {
        /* cada una, solo de su biblioteca: las de NETIO.SYS o ksecdd.sys no se dan como de ntoskrnl, ni al revés */
        if ((t[k][i].dll == NULL) != (dll == NULL)) continue;
        if (dll && strcasecmp(dll, t[k][i].dll)) continue;
        return &t[k][i];
    }
    return NULL;
}
void *nt2_busca(const char *nombre, const char *dll) { const struct exporta *e = en_tablas(nombre, dll); return e ? e->p : NULL; }
int nt_compromiso(const char *nombre)
{
    const struct exporta *e = en_tablas(nombre, NULL);
    if (!e) { e = en_tablas(nombre, "netio.sys"); if (!e) e = en_tablas(nombre, "ksecdd.sys"); }
    return e ? e->compromiso : 0;
}
void nt2_inicia(void)
{
    pthread_condattr_t a; pthread_condattr_init(&a); pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(&rel_c, &a);
    nt_kuser_prepara();
}
