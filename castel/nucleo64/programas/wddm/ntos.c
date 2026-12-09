/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntos.c - WDDMD: lo que el driver pide de
 * ntoskrnl.exe y HAL.dll, escrito de cero para un programa normal (anillo
 * 3): memoria, cerrojos, sucesos, hilos, el registro, las cadenas. Cada
 * función es la interfaz pública documentada en Microsoft Learn (WDK); lo
 * de dentro es nuestro. Lo que un driver hace «de núcleo» y aquí no se
 * puede (CR8 = el IRQL, cli/sti, hlt, rdmsr) se atrapa y se simula.
 *
 * Lo que hay hoy es lo que pide viogpudo.sys (54 funciones) y poco más. La
 * tabla del final dice cuáles: el informe «pide N, faltan estas» sale de
 * ahí.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <signal.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <ucontext.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include "wd.h"
#define LONG_PTR_ int64_t

/* ---- el IRQL de cada hilo y el KPCR de mentira (GS) ---- */
static __thread KIRQL irql_;
KIRQL nt_irql(void) { return irql_; }
void nt_pon_irql(KIRQL q) { irql_ = q; }

void nt_hilo_prepara(void)
{
    /* Lo que el código de un driver lee por GS sin llamar a nadie: el
     * hilo actual (GS:188h), el número de procesador (GS:184h), el propio
     * bloque (GS:18h) y el del procesador (GS:20h). Está en wdm.h. */
    unsigned char *b = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (b == MAP_FAILED) wd_muere("sin memoria para el bloque del procesador");
    uint64_t yo = (uint64_t)(uintptr_t)b, prcb = yo + 0x180, hilo = yo + 0x8000;
    memcpy(b + 0x18, &yo, 8); memcpy(b + 0x20, &prcb, 8); memcpy(b + 0x188, &hilo, 8);
#ifdef SYS_arch_prctl
    if (syscall(SYS_arch_prctl, 0x1001 /* ARCH_SET_GS */, yo) != 0)
        wd_muere("no se puede poner GS (arch_prctl): %s", strerror(errno));
#endif
}

/* Las instrucciones de núcleo: se simulan. Solo se mira la instrucción en
 * la que el procesador se ha parado (como hace cualquier máquina virtual). */
/* para decir dónde ha sido: dentro del driver (y a cuánto de su principio) o fuera */
static unsigned char *im_base; static size_t im_tam;
void nt_imagen(void *base, size_t tam) { im_base = base; im_tam = tam; }
static const char *nt_donde(const unsigned char *p)
{
    static char t[64];
    if (p >= im_base && p < im_base + im_tam) snprintf(t, sizeof t, "dentro del driver, +%zXh", (size_t)(p - im_base));
    else snprintf(t, sizeof t, "fuera del driver");
    return t;
}
static int reg_de(int n)
{
    static const int t[16] = { REG_RAX, REG_RCX, REG_RDX, REG_RBX, REG_RSP, REG_RBP, REG_RSI, REG_RDI,
                               REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15 };
    return t[n & 15];
}
static void al_tropezar(int s, siginfo_t *si, void *uc_)
{
    ucontext_t *uc = uc_;
    greg_t *g = uc->uc_mcontext.gregs;
    unsigned char *p = (unsigned char *)g[REG_RIP];
    if (s == SIGTRAP) { wd_di("el driver ha pasado por un punto de ruptura (int 3) en %p: se sigue", (void *)p); return; }
    if (s == SIGSEGV && (si->si_code == SEGV_MAPERR || si->si_code == SEGV_ACCERR)) goto fuera;   /* un acceso a memoria de verdad */
    {
        unsigned char *q = p; int rex = 0, candado = 0;
        if (*q == 0xF0) { candado = 1; q++; }
        if ((*q & 0xF0) == 0x40) rex = *q++;
        if (q[0] == 0x0F && (q[1] == 0x20 || q[1] == 0x22) && (q[2] & 0xC0) == 0xC0) {
            int cr = ((q[2] >> 3) & 7) | ((rex & 4) ? 8 : 0), r = (q[2] & 7) | ((rex & 1) ? 8 : 0);
            if (candado && cr == 0) cr = 8;
            if (q[1] == 0x20) g[reg_de(r)] = cr == 8 ? irql_ : cr == 0 ? 0x80050033 : cr == 4 ? 0x3506F8 : 0;
            else if (cr == 8) irql_ = (KIRQL)(g[reg_de(r)] & 15);
            g[REG_RIP] = (greg_t)(q + 3); return;
        }
        if (!rex && !candado && (*q == 0xFA || *q == 0xFB || *q == 0xF4)) { g[REG_RIP] = (greg_t)(q + 1); return; }  /* cli, sti, hlt */
        if (!rex && !candado && q[0] == 0xCD && q[1] == 0x29)                        /* int 29h: el driver se para él mismo */
            wd_muere("el driver se ha parado él mismo por una comprobación suya (fastfail %llu) en %s", (unsigned long long)g[REG_RCX], nt_donde(p));
        if (q[0] == 0x0F && q[1] == 0x32) { g[REG_RAX] = 0; g[REG_RDX] = 0; g[REG_RIP] = (greg_t)(q + 2); return; }   /* rdmsr */
        if (q[0] == 0x0F && q[1] == 0x30) { g[REG_RIP] = (greg_t)(q + 2); return; }                                 /* wrmsr */
    }
fuera:
    if (wd_charla >= 2)
        wd_di("  parada: señal %d, código %d; la instrucción: %02X %02X %02X %02X %02X %02X %02X %02X; rax=%llX rcx=%llX rdx=%llX",
              s, si->si_code, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7],
              (unsigned long long)g[REG_RAX], (unsigned long long)g[REG_RCX], (unsigned long long)g[REG_RDX]);
    wd_muere("fallo %s en %p (%s; dirección %p): %s", s == SIGSEGV ? "de memoria" : s == SIGILL ? "de instrucción" : "de bus",
             (void *)p, nt_donde(p), si->si_addr, "el driver, o lo que le hemos dado, está mal");
}

/* ---- sucesos, hilos y esperas: un cerrojo y una condición para todos ---- */
static pthread_mutex_t ob_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ob_c;
#define T_AVISO 0       /* NotificationEvent */
#define T_SINC  1       /* SynchronizationEvent */
#define T_HILO  6
struct hilo { CABECERA c; pthread_t t; MS void (*rutina)(PVOID); PVOID ctx; };

static MS void KeInitializeEvent(KEVENT *e, int tipo, BOOLEAN puesto)
{
    memset(e, 0, sizeof *e); e->Type = (UCHAR)tipo; e->Size = sizeof *e / 4; e->SignalState = puesto;
    e->Espera.Flink = e->Espera.Blink = &e->Espera;
}
static MS LONG KeSetEvent(KEVENT *e, LONG inc, BOOLEAN espera)
{
    pthread_mutex_lock(&ob_m); LONG a = e->SignalState; e->SignalState = 1;
    pthread_cond_broadcast(&ob_c); pthread_mutex_unlock(&ob_m); return a;
}
static MS void KeClearEvent(KEVENT *e) { pthread_mutex_lock(&ob_m); e->SignalState = 0; pthread_mutex_unlock(&ob_m); }
static MS NTSTATUS KeWaitForSingleObject(PVOID o, int razon, int modo, BOOLEAN alerta, LONGLONG *plazo)
{
    CABECERA *c = o; NTSTATUS r = STATUS_SUCCESS;
    struct timespec hasta;
    if (plazo) {
        LONGLONG cien = *plazo < 0 ? -*plazo : 0;       /* negativo: desde ahora, en 100 ns */
        clock_gettime(CLOCK_MONOTONIC, &hasta);
        hasta.tv_sec += cien / 10000000; hasta.tv_nsec += (long)(cien % 10000000) * 100;
        if (hasta.tv_nsec >= 1000000000L) { hasta.tv_sec++; hasta.tv_nsec -= 1000000000L; }
    }
    pthread_mutex_lock(&ob_m);
    while (c->SignalState <= 0) {
        if (!plazo) pthread_cond_wait(&ob_c, &ob_m);
        else if (pthread_cond_timedwait(&ob_c, &ob_m, &hasta) == ETIMEDOUT && c->SignalState <= 0) { r = STATUS_TIMEOUT; break; }
    }
    if (r == STATUS_SUCCESS && c->Type == T_SINC) c->SignalState = 0;
    pthread_mutex_unlock(&ob_m);
    return r;
}
static MS NTSTATUS KeDelayExecutionThread(int modo, BOOLEAN alerta, LONGLONG *plazo)
{
    LONGLONG cien = plazo && *plazo < 0 ? -*plazo : 0;
    struct timespec t = { cien / 10000000, (long)(cien % 10000000) * 100 };
    nanosleep(&t, NULL); return STATUS_SUCCESS;
}
static MS void KeStallExecutionProcessor(ULONG micro)
{
    struct timespec t = { micro / 1000000, (long)(micro % 1000000) * 1000 }; nanosleep(&t, NULL);
}
static void *hilo_entra(void *v)
{
    struct hilo *h = v;
    nt_hilo_prepara();
    h->rutina(h->ctx);
    pthread_mutex_lock(&ob_m); h->c.SignalState = 1; pthread_cond_broadcast(&ob_c); pthread_mutex_unlock(&ob_m);
    return NULL;
}
static __thread struct hilo *este_hilo;
static void *hilo_entra2(void *v) { este_hilo = v; return hilo_entra(v); }
static MS NTSTATUS PsCreateSystemThread(HANDLE *h, ULONG acceso, PVOID atr, HANDLE proc, PVOID id, MS void (*rutina)(PVOID), PVOID ctx)
{
    struct hilo *n = calloc(1, sizeof *n);
    if (!n) return STATUS_NO_MEMORY;
    n->c.Type = T_HILO; n->rutina = rutina; n->ctx = ctx;
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 20);
    if (pthread_create(&n->t, &a, hilo_entra2, n)) { free(n); return STATUS_UNSUCCESSFUL; }
    *h = n; wd_traza("nt: hilo del driver %p", (void *)n);
    return STATUS_SUCCESS;
}
static MS NTSTATUS PsTerminateSystemThread(NTSTATUS s)
{
    struct hilo *h = este_hilo;
    if (h) { pthread_mutex_lock(&ob_m); h->c.SignalState = 1; pthread_cond_broadcast(&ob_c); pthread_mutex_unlock(&ob_m); }
    pthread_exit(NULL);
}
static MS LONG KeSetPriorityThread(PVOID hilo, LONG p) { return 8; }
static MS NTSTATUS ObReferenceObjectByHandle(HANDLE h, ULONG acc, PVOID tipo, int modo, PVOID *o, PVOID info)
{
    if (!h) return STATUS_INVALID_PARAMETER;
    *o = h; return STATUS_SUCCESS;                       /* nuestros «handles» son el objeto mismo */
}
static MS LONG_PTR_ ObfDereferenceObject(PVOID o);
static MS NTSTATUS ZwClose(HANDLE h) { return STATUS_SUCCESS; }

/* ---- IRQL y cerrojos de espera activa ---- */
static MS KIRQL KeGetCurrentIrql(void) { return irql_; }
static MS void KeInitializeSpinLock(ULONG_PTR *c) { *c = 0; }
static void toma(ULONG_PTR *c) { while (__atomic_exchange_n(c, 1, __ATOMIC_ACQUIRE)) sched_yield(); }
static MS KIRQL KeAcquireSpinLockRaiseToDpc(ULONG_PTR *c) { KIRQL a = irql_; irql_ = 2; toma(c); return a; }
static MS void KeReleaseSpinLock(ULONG_PTR *c, KIRQL q) { __atomic_store_n(c, 0, __ATOMIC_RELEASE); irql_ = q; }
static MS void KeAcquireSpinLockAtDpcLevel(ULONG_PTR *c) { toma(c); }
static MS void KeReleaseSpinLockFromDpcLevel(ULONG_PTR *c) { __atomic_store_n(c, 0, __ATOMIC_RELEASE); }
static MS LIST_ENTRY *ExInterlockedInsertTailList(LIST_ENTRY *cab, LIST_ENTRY *e, ULONG_PTR *c)
{
    toma(c);
    LIST_ENTRY *ult = cab->Blink, *r = ult == cab ? NULL : ult;
    e->Flink = cab; e->Blink = ult; ult->Flink = e; cab->Blink = e;
    __atomic_store_n(c, 0, __ATOMIC_RELEASE); return r;
}
static MS LIST_ENTRY *ExInterlockedRemoveHeadList(LIST_ENTRY *cab, ULONG_PTR *c)
{
    toma(c);
    LIST_ENTRY *e = cab->Flink;
    if (e == cab) e = NULL; else { cab->Flink = e->Flink; e->Flink->Blink = cab; }
    __atomic_store_n(c, 0, __ATOMIC_RELEASE); return e;
}
void dx_espera_dpc(void);
static MS void KeFlushQueuedDpcs(void) { dx_espera_dpc(); }
static MS void KeBugCheck(ULONG c) { wd_muere("el driver ha pedido parar el sistema (KeBugCheck %08X)", c); }
static MS void KeBugCheckEx(ULONG c, ULONG_PTR a, ULONG_PTR b, ULONG_PTR d, ULONG_PTR e)
{ wd_muere("el driver ha pedido parar el sistema (KeBugCheckEx %08X: %llX %llX %llX %llX)", c, (unsigned long long)a, (unsigned long long)b, (unsigned long long)d, (unsigned long long)e); }

/* ---- memoria ---- */
static MS PVOID ExAllocatePoolWithTag(int tipo, SIZE_T n, ULONG marca) { return ar_pide(n ? n : 1, n >= 4096 ? 4096 : 16, 0); }
static MS void ExFreePoolWithTag(PVOID p, ULONG marca) { ar_suelta(p); }
static MS PVOID ExAllocatePool2(ULONGLONG fl, SIZE_T n, ULONG marca) { return ar_pide(n ? n : 1, n >= 4096 ? 4096 : 16, 0); }
static MS void ExFreePool(PVOID p) { ar_suelta(p); }
static MS PVOID MmAllocateContiguousMemory(SIZE_T n, FISICA tope) { return ar_pide(n, 4096, 1); }
static MS void MmFreeContiguousMemory(PVOID p) { ar_suelta(p); }
/* Lo físico solo de la arena. Fuera de ella no hay dirección que dar, y
 * darle 0 al driver sería que la tarjeta escribiera por DMA en el marco
 * físico 0 del equipo: se para el driver con su porqué. */
static MS FISICA MmGetPhysicalAddress(PVOID v)
{
    FISICA f = maq ? maq->fisica(v) : 0;
    if (!f) wd_muere("MmGetPhysicalAddress(%p): no es memoria dada al driver (no tiene dirección física que dar)", v);
    return f;
}
static MS BOOLEAN MmIsAddressValid(PVOID v) { return v != NULL; }
static MS PVOID MmMapIoSpace(FISICA f, SIZE_T n, int cache)
{
    PVOID v = maq->mapea(f, n);
    wd_traza("nt: MmMapIoSpace(%llX, %llu) = %p", (unsigned long long)f, (unsigned long long)n, v);
    return v;
}
static MS void MmUnmapIoSpace(PVOID v, SIZE_T n) { }
static MS MDL *IoAllocateMdl(PVOID v, ULONG n, BOOLEAN segundo, BOOLEAN cuota, PVOID irp)
{
    uint64_t ini = (uint64_t)(uintptr_t)v & ~0xFFFull, pags = (((uint64_t)(uintptr_t)v & 0xFFF) + n + 0xFFF) >> 12;
    MDL *m = calloc(1, sizeof *m + pags * 8);
    if (!m) return NULL;
    m->Size = (int16_t)(sizeof *m + pags * 8); m->StartVa = (PVOID)(uintptr_t)ini;
    m->ByteOffset = (ULONG)((uintptr_t)v & 0xFFF); m->ByteCount = n; m->MappedSystemVa = v;
    return m;
}
static MS void IoFreeMdl(MDL *m) { free(m); }
static MS void MmProbeAndLockPages(MDL *m, int modo, int op)
{
    uint64_t pags = ((uint64_t)m->ByteOffset + m->ByteCount + 0xFFF) >> 12, *marco = (uint64_t *)(m + 1);
    /* todas las páginas, de la arena; si una no lo es, no se sujeta nada
     * (Windows lanzaría una excepción; aquí se para el driver) y la MDL no
     * se queda con marcos 0 */
    for (uint64_t i = 0; i < pags; i++) {
        FISICA f = maq ? maq->fisica((unsigned char *)m->StartVa + (i << 12)) : 0;
        if (!f) wd_muere("MmProbeAndLockPages: la página %llu de %llu (%p) no es memoria dada al driver",
                         (unsigned long long)i, (unsigned long long)pags, (void *)((unsigned char *)m->StartVa + (i << 12)));
        marco[i] = f >> 12;
    }
    m->MdlFlags |= 0x0001 | 0x0002;                      /* a la vista del sistema y sujeta */
}
static MS void MmUnlockPages(MDL *m) { m->MdlFlags &= ~0x0002; }
static MS void MmBuildMdlForNonPagedPool(MDL *m) { MmProbeAndLockPages(m, 0, 0); m->MdlFlags |= 0x0004; }

/* ---- cadenas ---- */
static size_t wlargo(const WCHAR *w) { size_t n = 0; while (w && w[n]) n++; return n; }
static MS void RtlInitUnicodeString(UNICODE_STRING *u, const WCHAR *w)
{ size_t n = wlargo(w) * 2; u->Buffer = (WCHAR *)w; u->Length = (USHORT)n; u->MaximumLength = (USHORT)(w ? n + 2 : 0); }
static MS void RtlInitAnsiString(ANSI_STRING *a, const char *s)
{ size_t n = s ? strlen(s) : 0; a->Buffer = (char *)s; a->Length = (USHORT)n; a->MaximumLength = (USHORT)(s ? n + 1 : 0); }
static MS NTSTATUS RtlAnsiStringToUnicodeString(UNICODE_STRING *u, const ANSI_STRING *a, BOOLEAN pide)
{
    size_t n = a->Length;
    if (pide) { u->Buffer = ar_pide(n * 2 + 2, 16, 0); if (!u->Buffer) return STATUS_NO_MEMORY; u->MaximumLength = (USHORT)(n * 2 + 2); }
    else if (u->MaximumLength < n * 2) return STATUS_BUFFER_OVERFLOW;
    for (size_t i = 0; i < n; i++) u->Buffer[i] = (unsigned char)a->Buffer[i];
    u->Length = (USHORT)(n * 2);
    if (u->MaximumLength >= n * 2 + 2) u->Buffer[n] = 0;
    return STATUS_SUCCESS;
}
static MS void RtlFreeUnicodeString(UNICODE_STRING *u) { ar_suelta(u->Buffer); u->Buffer = NULL; u->Length = u->MaximumLength = 0; }
static MS NTSTATUS RtlIntegerToUnicodeString(ULONG v, ULONG base, UNICODE_STRING *u)
{
    char t[40]; int n = 0; if (!base) base = 10;
    do { unsigned c = v % base; t[n++] = (char)(c < 10 ? '0' + c : 'A' + c - 10); v /= base; } while (v && n < 39);
    if (u->MaximumLength < n * 2) return STATUS_BUFFER_OVERFLOW;
    for (int i = 0; i < n; i++) u->Buffer[i] = (WCHAR)t[n - 1 - i];
    u->Length = (USHORT)(n * 2);
    if (u->MaximumLength >= n * 2 + 2) u->Buffer[n] = 0;
    return STATUS_SUCCESS;
}
static void de_u(char *d, size_t cabe, const UNICODE_STRING *u) { wd_letras(d, cabe, u ? u->Buffer : NULL, u ? u->Length / 2u : 0); }

/* el «printf» de Windows: una sola vuelta para el de letras anchas y el
 * estrecho. Saca caracteres por «pon». */
struct sal { WCHAR *w; char *c; size_t cabe, n; };
static void pon(struct sal *s, unsigned ch)
{
    if (s->n + 1 < s->cabe) { if (s->w) s->w[s->n] = (WCHAR)ch; else s->c[s->n] = (char)ch; }
    s->n++;
}
static void formato(struct sal *s, int ancho, const void *fmt_, __builtin_ms_va_list ap)
{
    const WCHAR *fw = ancho ? fmt_ : NULL; const char *fc = ancho ? NULL : fmt_;
    #define SIG() (ancho ? (unsigned)*fw++ : (unsigned)(unsigned char)*fc++)
    for (unsigned ch; (ch = SIG());) {
        if (ch != '%') { pon(s, ch); continue; }
        int cero = 0, izq = 0, an = 0, largo = 0, w_ = 0, prec = -1;
        ch = SIG();
        for (; ch == '0' || ch == '-' || ch == '#' || ch == '+' || ch == ' '; ch = SIG()) { if (ch == '0') cero = 1; if (ch == '-') izq = 1; }
        if (ch == '*') { an = __builtin_va_arg(ap, int); ch = SIG(); }
        for (; ch >= '0' && ch <= '9'; ch = SIG()) an = an * 10 + (int)(ch - '0');
        if (ch == '.') { prec = 0; ch = SIG(); if (ch == '*') { prec = __builtin_va_arg(ap, int); ch = SIG(); } for (; ch >= '0' && ch <= '9'; ch = SIG()) prec = prec * 10 + (int)(ch - '0'); }
        for (;; ch = SIG()) {
            if (ch == 'l') largo++; else if (ch == 'h') largo--; else if (ch == 'w') w_ = 1; else if (ch == 'z') largo = 2;
            else if (ch == 'I') { unsigned a = SIG(), b = SIG(); if (a == '6' && b == '4') largo = 2; else largo = 0; }
            else break;
        }
        char t[72]; int n = 0; const char *cs = NULL; const WCHAR *ws = NULL; size_t ln = 0;
        switch (ch) {
        case 0: return;
        case '%': pon(s, '%'); continue;
        case 'c': case 'C': pon(s, (unsigned)__builtin_va_arg(ap, int)); continue;
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'p': {
            unsigned long long v; int neg = 0, base = (ch == 'x' || ch == 'X' || ch == 'p') ? 16 : 10;
            if (ch == 'p') { v = (unsigned long long)(uintptr_t)__builtin_va_arg(ap, void *); cero = 1; if (!an) an = 16; }
            else if (largo >= 2) v = __builtin_va_arg(ap, unsigned long long);
            else v = __builtin_va_arg(ap, unsigned);
            if (ch == 'd' || ch == 'i') { long long sv = largo >= 2 ? (long long)v : (int)v; if (sv < 0) { neg = 1; v = (unsigned long long)-sv; } }
            do { unsigned c = (unsigned)(v % (unsigned)base); t[n++] = (char)(c < 10 ? '0' + c : (ch == 'x' ? 'a' : 'A') + c - 10); v /= (unsigned)base; } while (v && n < 70);
            if (neg) t[n++] = '-';
            int puestos = n;
            for (int i = n; i < an && !izq; i++) pon(s, cero ? '0' : ' ');
            while (n) pon(s, (unsigned char)t[--n]);
            for (int i = puestos; i < an && izq; i++) pon(s, ' ');
            continue; }
        case 'Z': {                                       /* %wZ: UNICODE_STRING; %Z: ANSI_STRING */
            if (w_) { UNICODE_STRING *u = __builtin_va_arg(ap, UNICODE_STRING *); if (u) { ws = u->Buffer; ln = u->Length / 2u; } }
            else { ANSI_STRING *a = __builtin_va_arg(ap, ANSI_STRING *); if (a) { cs = a->Buffer; ln = a->Length; } }
            break; }
        case 's': case 'S': {
            int es_ancha = w_ || largo > 0 || (ancho ? ch == 's' : ch == 'S');
            if (largo < 0) es_ancha = 0;
            if (es_ancha) { ws = __builtin_va_arg(ap, const WCHAR *); ln = ws ? wlargo(ws) : 0; }
            else { cs = __builtin_va_arg(ap, const char *); ln = cs ? strlen(cs) : 0; }
            if (!ws && !cs) { cs = "(nada)"; ln = 6; }
            break; }
        default: pon(s, '%'); pon(s, ch); continue;
        }
        if (prec >= 0 && ln > (size_t)prec) ln = (size_t)prec;
        for (size_t i = ln; i < (size_t)an && !izq; i++) pon(s, ' ');
        for (size_t i = 0; i < ln; i++) pon(s, ws ? ws[i] : (unsigned char)cs[i]);
        for (size_t i = ln; i < (size_t)an && izq; i++) pon(s, ' ');
    }
    #undef SIG
}
static MS int ms_vsnwprintf(WCHAR *d, size_t cabe, const WCHAR *fmt, __builtin_ms_va_list ap)
{
    struct sal s = { d, NULL, cabe + 1, 0 }; formato(&s, 1, fmt, ap);
    if (s.n < cabe) d[s.n] = 0;
    return s.n <= cabe ? (int)s.n : -1;
}
static MS int ms_vsnprintf(char *d, size_t cabe, const char *fmt, __builtin_ms_va_list ap)
{
    struct sal s = { NULL, d, cabe + 1, 0 }; formato(&s, 0, fmt, ap);
    if (s.n < cabe) d[s.n] = 0;
    return s.n <= cabe ? (int)s.n : -1;
}
static void dice_driver(const char *fmt, __builtin_ms_va_list ap)
{
    if (wd_charla < 2) return;
    char l[512]; struct sal s = { NULL, l, sizeof l, 0 }; formato(&s, 0, fmt, ap);
    l[s.n < sizeof l ? s.n : sizeof l - 1] = 0;
    for (char *p = l + strlen(l); p > l && (p[-1] == '\n' || p[-1] == '\r');) *--p = 0;
    wd_di("  [driver] %s", l);
}
static MS ULONG vDbgPrintEx(ULONG id, ULONG nivel, const char *fmt, __builtin_ms_va_list ap) { dice_driver(fmt, ap); return 0; }
static MS ULONG vDbgPrintExWithPrefix(const char *pre, ULONG id, ULONG nivel, const char *fmt, __builtin_ms_va_list ap) { dice_driver(fmt, ap); return 0; }
static MS ULONG DbgPrint(const char *fmt, ...) { __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt); dice_driver(fmt, ap); __builtin_ms_va_end(ap); return 0; }
static MS ULONG DbgPrintEx(ULONG id, ULONG nivel, const char *fmt, ...) { __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt); dice_driver(fmt, ap); __builtin_ms_va_end(ap); return 0; }
static MS void RtlAssert(PVOID que, PVOID archivo, ULONG linea, char *msj)
{ wd_di("el driver avisa de una comprobación suya que no se cumple: %s (%s, línea %u): se sigue", (char *)que, (char *)archivo, linea); }
static MS void purecall_(void) { wd_muere("el driver ha llamado a una función virtual sin poner (_purecall)"); }
static BOOLEAN kd_no = 0, kd_si_no_esta = 1;

/* ---- excepciones: de momento no se levantan; si el driver llega aquí, se dice ---- */
static MS int c_specific_handler(PVOID a, PVOID b, PVOID c, PVOID d)
{ wd_muere("el driver ha levantado una excepción (__C_specific_handler): aún no se despachan"); }
/* __chkstk: «toca» la pila que se va a usar. La nuestra ya está puesta: nada
 * (y sin tocar ningún registro, que es lo que exige). */
__asm__(".text\n.globl wd_chkstk\nwd_chkstk:\n ret\n");
extern void wd_chkstk(void);

/* ---- el registro: las claves del driver (HKR), sacadas de su .inf ---- */
struct valor { char nombre[64]; ULONG tipo; ULONG n; unsigned char dato[64]; };
static struct valor reg[256]; static int reg_n;
static char reg_clave;                                   /* su dirección es el «handle» de la clave */
void nt_registro_pon(const char *nombre, ULONG v)
{
    for (int i = 0; i < reg_n; i++) if (!strcasecmp(reg[i].nombre, nombre)) { memcpy(reg[i].dato, &v, 4); reg[i].tipo = 4; reg[i].n = 4; return; }
    if (reg_n >= 256) return;
    snprintf(reg[reg_n].nombre, 64, "%s", nombre); reg[reg_n].tipo = 4; reg[reg_n].n = 4; memcpy(reg[reg_n].dato, &v, 4); reg_n++;
}
int nt_registro_inf(const char *ruta)
{
    /* Lo justo: las líneas «HKR,, Nombre, %REG_DWORD%, valor» (o 0x00010001).
     * El lector de .inf de verdad (secciones, cadenas, AddReg por nombre)
     * es de la etapa W2. */
    FILE *f = fopen(ruta, "r"); if (!f) return -1;
    char l[512]; int n = 0;
    while (fgets(l, sizeof l, f)) {
        char *p = l; while (*p == ' ' || *p == '\t') p++;
        if (strncasecmp(p, "HKR", 3)) continue;
        char *c[5] = { 0 }; int k = 0;
        for (char *q = p; k < 5 && q; k++) { c[k] = q; q = strchr(q, ','); if (q) *q++ = 0; }
        if (k < 5) continue;
        for (int i = 0; i < 5; i++) { while (*c[i] == ' ' || *c[i] == '\t' || *c[i] == '"') c[i]++; char *e = c[i] + strlen(c[i]); while (e > c[i] && strchr(" \t\r\n\"", e[-1])) *--e = 0; }
        if (*c[1] || !*c[2]) continue;                     /* solo las de la clave misma */
        if (strcasecmp(c[3], "%REG_DWORD%") && strcasecmp(c[3], "0x00010001")) continue;
        nt_registro_pon(c[2], (ULONG)strtoul(c[4], NULL, 0)); n++;
    }
    fclose(f); return n;
}
static MS NTSTATUS IoOpenDeviceRegistryKey(PVOID pdo, ULONG cual, ULONG acceso, HANDLE *h) { *h = &reg_clave; return STATUS_SUCCESS; }
static MS NTSTATUS ZwQueryValueKey(HANDLE h, UNICODE_STRING *nombre, int clase, PVOID b, ULONG cabe, ULONG *hace_falta)
{
    char n[96]; de_u(n, sizeof n, nombre);
    for (int i = 0; i < reg_n; i++) if (!strcasecmp(reg[i].nombre, n)) {
        if (clase != 2) { wd_di("nt: ZwQueryValueKey clase %d sin hacer", clase); return STATUS_NOT_IMPLEMENTED; }
        ULONG total = 12 + reg[i].n; if (hace_falta) *hace_falta = total;
        if (cabe < total) return cabe < 12 ? STATUS_BUFFER_TOO_SMALL : STATUS_BUFFER_OVERFLOW;
        ULONG *o = b; o[0] = 0; o[1] = reg[i].tipo; o[2] = reg[i].n; memcpy(o + 3, reg[i].dato, reg[i].n);
        wd_traza("nt: registro: lee %s = %u", n, *(ULONG *)reg[i].dato);
        return STATUS_SUCCESS;
    }
    wd_traza("nt: registro: %s no está", n);
    return STATUS_OBJECT_NAME_NOT_FOUND;
}
static MS NTSTATUS ZwSetValueKey(HANDLE h, UNICODE_STRING *nombre, ULONG ti, ULONG tipo, PVOID dato, ULONG n)
{
    char nn[64]; de_u(nn, sizeof nn, nombre);
    int i; for (i = 0; i < reg_n; i++) if (!strcasecmp(reg[i].nombre, nn)) break;
    if (i == reg_n) { if (reg_n >= 256) return STATUS_NO_MEMORY; snprintf(reg[i].nombre, 64, "%s", nn); reg_n++; }
    reg[i].tipo = tipo; reg[i].n = n > 64 ? 64 : n; memcpy(reg[i].dato, dato, reg[i].n);
    if (tipo == 1) { char t[96]; wd_letras(t, sizeof t, dato, n / 2); wd_traza("nt: registro: pone %s = «%s»", nn, t); }
    else wd_traza("nt: registro: pone %s (tipo %u, %u octetos)", nn, tipo, n);
    return STATUS_SUCCESS;
}

/* ---- E/S: lo único que hace un driver de gráficos con esto es hablar con
 * \Device\DxgKrnl al arrancar (lo lleva dentro: la biblioteca displib) ---- */
struct pedido { ULONG codigo; PVOID sal; ULONG cabe; KEVENT *suceso; IO_STATUS_BLOCK *estado; };
static char dxg_aparato[0x200], dxg_archivo[0x100];
static MS NTSTATUS ZwLoadDriver(UNICODE_STRING *u) { char n[160]; de_u(n, sizeof n, u); wd_traza("nt: ZwLoadDriver(%s)", n); return STATUS_SUCCESS; }
static MS NTSTATUS ZwUnloadDriver(UNICODE_STRING *u) { return STATUS_SUCCESS; }
static MS NTSTATUS IoGetDeviceObjectPointer(UNICODE_STRING *u, ULONG acceso, PVOID *archivo, PVOID *aparato)
{
    char n[160]; de_u(n, sizeof n, u); wd_traza("nt: IoGetDeviceObjectPointer(%s)", n);
    if (strcasecmp(n, "\\Device\\DxgKrnl")) return STATUS_OBJECT_NAME_NOT_FOUND;
    *archivo = dxg_archivo; *aparato = dxg_aparato; return STATUS_SUCCESS;
}
static MS PVOID IoBuildDeviceIoControlRequest(ULONG codigo, PVOID aparato, PVOID ent, ULONG nent, PVOID sal, ULONG nsal, BOOLEAN interno, KEVENT *suceso, IO_STATUS_BLOCK *estado)
{
    struct pedido *p = calloc(1, 0x400);                 /* con sitio por si el driver mira dentro */
    if (!p) return NULL;
    p->codigo = codigo; p->sal = sal; p->cabe = nsal; p->suceso = suceso; p->estado = estado;
    return p;
}
static MS NTSTATUS IofCallDriver(PVOID aparato, PVOID irp)
{
    struct pedido *p = irp; ULONG_PTR puesto = 0;
    NTSTATUS r = aparato == dxg_aparato ? dx_control(p->codigo, p->sal, p->cabe, &puesto) : STATUS_NOT_SUPPORTED;
    if (p->estado) { p->estado->Status = r; p->estado->Information = puesto; }
    if (p->suceso) KeSetEvent(p->suceso, 0, 0);
    free(p); return r;
}
static MS LONG_PTR_ ObfReferenceObject(PVOID o);
static MS KEVENT *IoCreateNotificationEvent(UNICODE_STRING *u, HANDLE *h)
{
    char n[160]; de_u(n, sizeof n, u); wd_traza("nt: suceso con nombre %s", n);
    KEVENT *e = calloc(1, sizeof *e); if (!e) return NULL;
    KeInitializeEvent(e, T_AVISO, 1); *h = e; return e;
}
static MS NTSTATUS IoWMIRegistrationControl(PVOID aparato, ULONG que) { return STATUS_SUCCESS; }
static MS PVOID MmGetSystemRoutineAddress(UNICODE_STRING *u)
{
    char n[96]; de_u(n, sizeof n, u); PVOID p = nt_busca("ntoskrnl.exe", n);
    wd_traza("nt: MmGetSystemRoutineAddress(%s): %s", n, p ? "la hay" : "no la hay"); return p;
}

/* ---- la tabla de lo que exportamos ---- */
static MS LONG_PTR_ ObfDereferenceObject(PVOID o) { return 1; }
static MS LONG_PTR_ ObfReferenceObject(PVOID o) { return 2; }
static const struct { const char *n; void *p; } tabla[] = {
#define F(x) { #x, (void *)x }
    F(ExAllocatePoolWithTag), F(ExFreePoolWithTag), F(ExAllocatePool2), F(ExFreePool),
    F(ExInterlockedInsertTailList), F(ExInterlockedRemoveHeadList),
    F(IoAllocateMdl), F(IoFreeMdl), F(IoBuildDeviceIoControlRequest), F(IoCreateNotificationEvent),
    F(IoGetDeviceObjectPointer), F(IoOpenDeviceRegistryKey), F(IoWMIRegistrationControl), F(IofCallDriver),
    F(KeAcquireSpinLockAtDpcLevel), F(KeAcquireSpinLockRaiseToDpc), F(KeBugCheck), F(KeBugCheckEx), F(KeClearEvent),
    F(KeDelayExecutionThread), F(KeFlushQueuedDpcs), F(KeGetCurrentIrql), F(KeInitializeEvent),
    F(KeInitializeSpinLock), F(KeReleaseSpinLock), F(KeReleaseSpinLockFromDpcLevel), F(KeSetEvent),
    F(KeSetPriorityThread), F(KeWaitForSingleObject), F(KeStallExecutionProcessor),
    F(MmAllocateContiguousMemory), F(MmFreeContiguousMemory), F(MmGetPhysicalAddress),
    F(MmGetSystemRoutineAddress), F(MmIsAddressValid), F(MmMapIoSpace), F(MmProbeAndLockPages),
    F(MmUnlockPages), F(MmUnmapIoSpace), F(MmBuildMdlForNonPagedPool),
    F(ObReferenceObjectByHandle), F(ObfDereferenceObject), F(ObfReferenceObject),
    F(PsCreateSystemThread), F(PsTerminateSystemThread),
    F(RtlAnsiStringToUnicodeString), F(RtlFreeUnicodeString), F(RtlInitAnsiString), F(RtlInitUnicodeString),
    F(RtlIntegerToUnicodeString), F(RtlAssert),
    F(ZwClose), F(ZwLoadDriver), F(ZwQueryValueKey), F(ZwSetValueKey), F(ZwUnloadDriver),
    F(DbgPrint), F(DbgPrintEx), F(vDbgPrintEx), F(vDbgPrintExWithPrefix),
#undef F
    { "__C_specific_handler", (void *)c_specific_handler }, { "__chkstk", (void *)wd_chkstk },
    { "_vsnwprintf", (void *)ms_vsnwprintf }, { "_vsnprintf", (void *)ms_vsnprintf }, { "_purecall", (void *)purecall_ },
    { "KdDebuggerEnabled", &kd_no }, { "KdDebuggerNotPresent", &kd_si_no_esta },
};
int nt_n_exporta = (int)(sizeof tabla / sizeof tabla[0]);
/* Solo para lo que imitamos: ntoskrnl.exe y HAL.dll (sin distinguir
 * mayúsculas, como Windows). Lo que el driver pida a otra biblioteca no se
 * da por nuestro aunque se llame igual: se queda en un tropiezo. */
void *nt_busca(const char *dll, const char *nombre)
{
    if (!dll || (strcasecmp(dll, "ntoskrnl.exe") && strcasecmp(dll, "hal.dll"))) return NULL;
    for (size_t i = 0; i < sizeof tabla / sizeof tabla[0]; i++) if (!strcmp(tabla[i].n, nombre)) return tabla[i].p;
    return NULL;
}
void nt_inicia(void)
{
    pthread_condattr_t a; pthread_condattr_init(&a); pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(&ob_c, &a);
    struct sigaction sa; memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = al_tropezar; sa.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &sa, NULL); sigaction(SIGILL, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGTRAP, &sa, NULL);
    nt_hilo_prepara();
}

/* ---- las pruebas de lo de aquí, sin driver ni tarjeta (wddmd --prueba) ---- */
static MS int pr_w(WCHAR *d, size_t n, const WCHAR *fmt, ...)
{ __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt); int r = ms_vsnwprintf(d, n, fmt, ap); __builtin_ms_va_end(ap); return r; }
static MS int pr_c(char *d, size_t n, const char *fmt, ...)
{ __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt); int r = ms_vsnprintf(d, n, fmt, ap); __builtin_ms_va_end(ap); return r; }
static int pr_mal;
static void mira(int bien, const char *que) { if (!bien) { pr_mal++; wd_di("  MAL:  %s", que); } else wd_di("  bien: %s", que); }
int nt_prueba(void)
{
    static const WCHAR f1[] = { '%','s','=','%','d',' ','%','0','4','X',' ','%','w','Z',' ','%','I','6','4','u',' ','%','S',0 };
    static const WCHAR hola[] = { 'h','o','l','a',0 }, clave[] = { 'C','l','a','v','e',0 };
    WCHAR w[96]; char t[160]; UNICODE_STRING u;
    /* el IRQL por CR8 (instrucción de núcleo, atrapada) y lo que se lee por GS */
    uint64_t q = 99;
    __asm__ volatile("mov %%cr8, %0" : "=r"(q));
    mira(q == 0, "leer CR8 (el IRQL) da 0 al empezar");
    q = 2; __asm__ volatile("mov %0, %%cr8" : : "r"(q));
    mira(KeGetCurrentIrql() == 2, "escribir CR8 sube el IRQL a 2");
    __asm__ volatile("mov %%cr8, %%r11; mov %%r11, %0" : "=r"(q) : : "r11");
    mira(q == 2, "CR8 se lee también con los registros r8 a r15");
    q = 0; __asm__ volatile("mov %0, %%cr8" : : "r"(q));
    __asm__ volatile("cli; sti");
    mira(KeGetCurrentIrql() == 0, "cli y sti se pasan por alto y el IRQL vuelve a 0");
    uint64_t hilo = 0, yo = 0;
    __asm__ volatile("mov %%gs:0x188, %0" : "=r"(hilo)); __asm__ volatile("mov %%gs:0x18, %0" : "=r"(yo));
    mira(hilo && yo && hilo == yo + 0x8000, "por GS se ven el hilo actual y el bloque del procesador");
    /* cadenas y el printf de Windows */
    RtlInitUnicodeString(&u, clave);
    int n = pr_w(w, 96, f1, hola, -7, 0xBEEF, &u, 12345678901234ull, "ancha");
    wd_letras(t, sizeof t, w, 96);
    if (wd_charla) wd_di("    «%s» (%d)", t, n);
    mira(n == 39 && !strcmp(t, "hola=-7 BEEF Clave 12345678901234 ancha"), "_vsnwprintf: %s, %d, %04X, %wZ, %I64u y %S");
    n = pr_c(t, sizeof t, "%s|%ws|%5u|%-4d|%p|%c|%.2s", "uno", hola, 42u, 7, (void *)0x1234, 'z', "abcdef");
    if (wd_charla) wd_di("    «%s» (%d)", t, n);
    mira(!strcmp(t, "uno|hola|   42|7   |0000000000001234|z|ab"), "_vsnprintf: %s, %ws, anchos, %p, %c y %.2s");
    n = pr_c(t, 4, "%s", "demasiado");
    mira(n == -1, "_vsnprintf dice que no cabe");
    WCHAR num[12]; UNICODE_STRING un = { 0, sizeof num, 0, num };
    mira(RtlIntegerToUnicodeString(255, 16, &un) == STATUS_SUCCESS && un.Length == 4 && num[0] == 'F' && num[1] == 'F', "RtlIntegerToUnicodeString en base 16");
    /* sucesos */
    KEVENT e; LONGLONG diez_ms = -100000;
    KeInitializeEvent(&e, T_SINC, 0);
    mira(KeWaitForSingleObject(&e, 0, 0, 0, &diez_ms) == STATUS_TIMEOUT, "esperar un suceso sin poner se agota");
    KeSetEvent(&e, 0, 0);
    mira(KeWaitForSingleObject(&e, 0, 0, 0, &diez_ms) == STATUS_SUCCESS && KeWaitForSingleObject(&e, 0, 0, 0, &diez_ms) == STATUS_TIMEOUT, "un suceso de sincronizar se quita solo al cogerlo");
    KeInitializeEvent(&e, T_AVISO, 1);
    mira(KeWaitForSingleObject(&e, 0, 0, 0, NULL) == STATUS_SUCCESS && KeWaitForSingleObject(&e, 0, 0, 0, NULL) == STATUS_SUCCESS, "un suceso de aviso se queda puesto");
    /* listas con cerrojo */
    LIST_ENTRY cab = { &cab, &cab }, a, b; ULONG_PTR c; KeInitializeSpinLock(&c);
    mira(ExInterlockedInsertTailList(&cab, &a, &c) == NULL && ExInterlockedInsertTailList(&cab, &b, &c) == &a
         && ExInterlockedRemoveHeadList(&cab, &c) == &a && ExInterlockedRemoveHeadList(&cab, &c) == &b && ExInterlockedRemoveHeadList(&cab, &c) == NULL,
         "la lista con cerrojo: entran por el final y salen por el principio");
    KIRQL antes = KeAcquireSpinLockRaiseToDpc(&c);
    mira(antes == 0 && KeGetCurrentIrql() == 2, "tomar un cerrojo sube el IRQL a 2");
    KeReleaseSpinLock(&c, antes);
    /* el registro */
    nt_registro_pon("Prueba", 77);
    static const WCHAR wp[] = { 'p','r','u','e','b','a',0 }, wn[] = { 'N','o',0 };
    ULONG buf[8], hace; HANDLE h;
    IoOpenDeviceRegistryKey(NULL, 2, 0, &h); RtlInitUnicodeString(&u, wp);
    mira(ZwQueryValueKey(h, &u, 2, buf, sizeof buf, &hace) == STATUS_SUCCESS && buf[1] == 4 && buf[2] == 4 && buf[3] == 77 && hace == 16, "el registro: leer un valor (sin distinguir mayúsculas)");
    RtlInitUnicodeString(&u, wn);
    mira(ZwQueryValueKey(h, &u, 2, buf, sizeof buf, &hace) == STATUS_OBJECT_NAME_NOT_FOUND, "el registro: un valor que no está");
    mira(nt_busca("NTOSKRNL.EXE", "KeSetEvent") && nt_busca("hal.dll", "KeStallExecutionProcessor") && !nt_busca("otra.dll", "KeSetEvent"),
         "las importaciones se dan solo de ntoskrnl.exe y HAL.dll (sin distinguir mayúsculas)");
    /* la arena */
    static struct maquina m; size_t tam = 8u << 20;
    m.arena = malloc(tam); m.arena_n = tam; m.trozo_seguido = 2u << 20; m.nombre = "de prueba"; maq = &m;
    unsigned char *p1 = ar_pide((1u << 20) + 4096, 4096, 1), *p2 = ar_pide(1u << 20, 4096, 1), *p3 = ar_pide(100, 16, 0);
    size_t d2 = (size_t)(p2 - m.arena);
    mira(p1 == m.arena && p2 && d2 == (2u << 20) && p3 && p3 > p1 && p3 < p2, "la arena: lo «seguido» no cruza de un trozo de 2 MB a otro, y el hueco se aprovecha");
    ar_suelta(p1); unsigned char *p4 = ar_pide(4096, 4096, 0);
    mira(p4 == m.arena && ar_usado() == (1u << 20) + 112 + 4096, "la arena: lo soltado se vuelve a dar");
    mira(ar_pide(3u << 20, 4096, 1) == NULL, "la arena: no da «seguido» más de lo que va seguido de verdad");
    ar_suelta(p2); ar_suelta(p3); ar_suelta(p4);
    mira(ar_usado() == 0, "la arena: al soltarlo todo queda vacía");
    free(m.arena); maq = NULL;
    return pr_mal;
}
