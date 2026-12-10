/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntos.c - WDDMD: lo que el driver pide de
 * ntoskrnl.exe y HAL.dll, escrito de cero para un programa normal (anillo
 * 3): memoria, cerrojos, sucesos, hilos, el registro, las cadenas. Cada
 * función es la interfaz pública documentada en Microsoft Learn (WDK); lo
 * de dentro es nuestro. Lo que un driver hace «de núcleo» y aquí no se
 * puede (CR8 = el IRQL, cli/sti, hlt, rdmsr) se atrapa y se simula.
 *
 * Aquí está lo que pide viogpudo.sys (54 funciones), la memoria vigilada y
 * lo atrapado; lo que pide de más un driver grande, en ntos2.c, ntos3.c,
 * ntreg.c y ntio.c. De las tablas de todos sale el informe «pide N, faltan
 * estas».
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
#include "nt.h"

/* ---- el IRQL de cada hilo y el KPCR de mentira (GS) ---- */
__thread KIRQL irql_;
KIRQL nt_irql(void) { return irql_; }
/* Al driver se le dice que hay UN procesador. En Windows, con uno solo, lo que corre con el IRQL en 2 o más (un DPC,
 * una interrupción, quien tiene un cerrojo de giro) corre SOLO: nada más del driver puede estar a esa altura a la vez.
 * Aquí el driver corre en varios hilos de verdad (el del arranque, el de los DPC, el de las interrupciones): sin esto,
 * dos podían estar «en el procesador 0» con el IRQL alto a la vez. (Visto en el Asus GL553V: el driver de NVIDIA lleva
 * una cuenta por procesador de «estoy dentro de una interrupción o un DPC»; el hilo del arranque la veía a 1 por culpa
 * del otro hilo, buscaba su estado de interrupción, no lo había y leía de la dirección 0.) Quien sube a 2 o más toma «el
 * procesador» y lo suelta al bajar: todo cambio de IRQL pasa por aquí. */
static pthread_mutex_t cpu_m = PTHREAD_MUTEX_INITIALIZER; static __thread int cpu_mio;
__thread struct nt_hilo_dato *nt_yo;
void nt_pon_irql(KIRQL q)
{
    if (q >= 2 && !cpu_mio) {
        if (nt_yo) { nt_yo->cpu = 1; nt_yo->espera_desde = nt_tiempo_100ns(); }
        pthread_mutex_lock(&cpu_m); cpu_mio = 1;
        if (nt_yo) nt_yo->cpu = 2;
    }
    irql_ = q; if (nt_yo) nt_yo->irql = q;
    if (q < 2 && cpu_mio) { cpu_mio = 0; if (nt_yo) nt_yo->cpu = 0; pthread_mutex_unlock(&cpu_m); }
}

/* ---- los hilos, apuntados (para decir dónde está cada uno si un paso no acaba) ---- */
static struct nt_hilo_dato hilos_[48]; static int n_hilos_; static pthread_mutex_t hilos_m = PTHREAD_MUTEX_INITIALIZER;
static void hilo_apunta(void)
{
    if (nt_yo) return;
    pthread_mutex_lock(&hilos_m);
    if (n_hilos_ < 48) { nt_yo = &hilos_[n_hilos_]; nt_yo->t = pthread_self(); nt_yo->tid = (int)syscall(SYS_gettid); nt_yo->clase = "un hilo del servicio"; n_hilos_++; }
    pthread_mutex_unlock(&hilos_m);
}
void nt_hilo_clase(const char *clase) { hilo_apunta(); if (nt_yo) nt_yo->clase = clase; }
static const char *nt_donde(const unsigned char *p);
static unsigned char *im_base; static size_t im_tam;
static volatile int foto_hecha;
/* (la señal de «dime dónde estás»: cada hilo dice en qué instrucción está y lo que hay del driver en su pila) */
static void foto(int s, siginfo_t *si, void *uc)
{
    greg_t *g = ((ucontext_t *)uc)->uc_mcontext.gregs; const unsigned char *p = (const unsigned char *)g[REG_RIP];
    char l[360]; size_t k = 0; uint64_t *pila = (uint64_t *)g[REG_RSP];
    for (int i = 0; i < 512 && k < 300; i++) {
        uint64_t v = pila[i];
        if (v >= (uint64_t)(uintptr_t)im_base && v < (uint64_t)(uintptr_t)im_base + im_tam) k += (size_t)snprintf(l + k, sizeof l - k, " +%llXh", (unsigned long long)(v - (uint64_t)(uintptr_t)im_base));
        if (((uint64_t)(uintptr_t)&pila[i + 1] & 0xFFF) == 0 && i > 64) break;
    }
    l[k] = 0;
    wd_di("      ahora mismo está en %p (%s); en su pila, del driver (de dentro afuera):%s", (void *)p, nt_donde(p), k ? l : " nada");
    foto_hecha = 1;
}
void nt_hilos_dice(void)
{
    static const char *const tipos[] = { "un suceso de aviso", "un suceso de sincronizar", "un cerrojo (mutante)", "?", "?", "un semáforo", "un hilo (a que acabe)", "?", "un reloj", "un reloj de sincronizar" };
    struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = foto; a.sa_flags = SA_SIGINFO | SA_RESTART; sigemptyset(&a.sa_mask);
    int con_foto = sigaction(SIGUSR2, &a, NULL) == 0;
    unsigned long long ahora = nt_tiempo_100ns();
    wd_di("  los %d hilos en los que corre el driver, ahora:", n_hilos_);
    for (int i = 0; i < n_hilos_; i++) {
        struct nt_hilo_dato *h = &hilos_[i]; char e[300] = "sin esperar nada nuestro (corriendo, o dentro del driver)";
        const char *que = (const char *)h->espera;
        if (h->cpu == 1) snprintf(e, sizeof e, "ESPERA «el procesador» (subir el IRQL a 2 o más) desde hace %llu ms: lo tiene otro hilo", (ahora - h->espera_desde) / 10000);
        else if (que) {
            const CABECERA *c = h->espera_que; char obj[120] = "";
            if (c && (!strcmp(que, "KeWaitForSingleObject") || !strcmp(que, "KeWaitForMultipleObjects (el primero)")))
                snprintf(obj, sizeof obj, " a %s (clase %u, estado %d)", c->Type < 10 ? tipos[c->Type] : "un objeto que no se conoce", c->Type, (int)c->SignalState);
            const unsigned char *v = h->espera_vuelta;
            snprintf(e, sizeof e, "ESPERA en %s%s, objeto %p, %s, desde hace %llu ms; llamado desde %s", que, obj, (void *)h->espera_que, h->espera_sin_plazo ? "SIN plazo" : "con plazo",
                     (ahora - h->espera_desde) / 10000, v ? nt_donde(v) : "?");
        }
        if (h->acabado) { wd_di("    - %s (n.º %d): ya ha ACABADO", h->clase, h->tid); continue; }
        wd_di("    - %s (n.º %d): IRQL %d%s; %s", h->clase, h->tid, h->irql, h->cpu == 2 ? ", TIENE «el procesador»" : "", e);
        if (con_foto && !pthread_equal(h->t, pthread_self())) {
            foto_hecha = 0;
            if (pthread_kill(h->t, SIGUSR2) == 0) for (int k = 0; k < 300 && !foto_hecha; k++) usleep(1000);
            if (!foto_hecha) wd_di("      (no contesta a «dime dónde estás» en 300 ms)");
        }
    }
}

/* ---- la memoria vigilada (decisión de Carlos del 09/12/2026: se puede
 * mirar QUÉ toca el driver mientras corre, sin desensamblarlo) ----
 * Un trozo de memoria que se le da al driver «sin permiso»: cada vez que lo
 * toca, el procesador se para; se apunta qué desplazamiento ha tocado (y si
 * ha sido leer o escribir), se le deja pasar esa instrucción sola (paso a
 * paso) y se vuelve a cerrar. Así se sabe qué campos mira de las cosas de
 * Windows que no están documentadas (el hilo, el proceso...) o qué
 * registros de la tarjeta toca y en qué orden. Con «--vigila». */
int wd_vigila;
static unsigned char *im_base; static size_t im_tam;
static const char *nt_donde(const unsigned char *p);
#define VIG_MAX 96
static struct { unsigned char *p; size_t n; const char *nombre; unsigned vistos; uint32_t visto[64]; } vig[VIG_MAX]; static int n_vig;
static __thread int vig_pendiente = -1; static __thread unsigned char *vig_pagina;
void nt_vigila(void *p, size_t n, const char *nombre)
{
    if (!wd_vigila || n_vig >= VIG_MAX || ((uintptr_t)p & 0xFFF)) return;
    n = (n + 0xFFF) & ~(size_t)0xFFF;
    if (mprotect(p, n, PROT_NONE)) return;
    vig[n_vig].p = p; vig[n_vig].n = n; vig[n_vig].nombre = nombre; n_vig++;
}
/* en un fallo de memoria: 1 si era de un trozo vigilado (y se deja pasar esa instrucción) */
static int vig_fallo(void *dir, greg_t *g, const char *donde)
{
    for (int i = 0; i < n_vig; i++) {
        unsigned char *a = dir;
        if (a < vig[i].p || a >= vig[i].p + vig[i].n) continue;
        uint32_t d = (uint32_t)(a - vig[i].p); int escribe = (g[REG_ERR] & 2) != 0, nuevo = 1;
        uint32_t clave = d << 1 | (uint32_t)escribe;
        for (unsigned k = 0; k < vig[i].vistos && k < 64; k++) if (vig[i].visto[k] == clave) nuevo = 0;
        if (wd_vigila >= 3) nuevo = 1;                    /* todos los accesos, por orden (para seguir una tabla) */
        if (nuevo && !((unsigned char *)g[REG_RIP] >= im_base && (unsigned char *)g[REG_RIP] < im_base + im_tam)) nuevo = 0;   /* solo lo que toca el driver, no lo nuestro */
        if (nuevo) {
            if (vig[i].vistos < 64) vig[i].visto[vig[i].vistos] = clave;
            vig[i].vistos++;
            if (vig[i].vistos <= 64 || wd_vigila >= 3) wd_di("  [vigilado] el driver %s %s+%Xh (%s)", escribe ? "escribe en" : "lee", vig[i].nombre, d, donde);
        }
        vig_pagina = (unsigned char *)((uintptr_t)a & ~(uintptr_t)0xFFF);
        mprotect(vig_pagina, 0x2000 <= (size_t)(vig[i].p + vig[i].n - vig_pagina) ? 0x2000 : 0x1000, PROT_READ | PROT_WRITE);
        vig_pendiente = i;
        g[REG_EFL] |= 0x100;                              /* una instrucción, y a pararse otra vez */
        return 1;
    }
    return 0;
}
static int vig_paso(greg_t *g)
{
    if (vig_pendiente < 0) return 0;
    int i = vig_pendiente; vig_pendiente = -1;
    mprotect(vig_pagina, 0x2000 <= (size_t)(vig[i].p + vig[i].n - vig_pagina) ? 0x2000 : 0x1000, PROT_NONE);
    g[REG_EFL] &= ~0x100ll;
    return 1;
}

static __thread unsigned char *bloque_dado;            /* el bloque de GS ya hecho para este hilo (los que crea el driver) */
static unsigned char *hilo_bloque(void);
void nt_hilo_prepara(void)
{
    /* Lo que el código de un driver lee por GS sin llamar a nadie: el
     * hilo actual (GS:188h), el número de procesador (GS:184h), el propio
     * bloque (GS:18h) y el del procesador (GS:20h). Está en wdm.h. */
    hilo_apunta();
    unsigned char *b = bloque_dado ? bloque_dado : hilo_bloque();
    if (!b) wd_muere("sin memoria para el bloque del procesador");
    uint64_t yo = (uint64_t)(uintptr_t)b;
    nt_vigila(b + 0x8000, 0x8000, "el hilo (KTHREAD)");
    if (wd_vigila > 1) nt_vigila(b, 0x8000, "el bloque del procesador (KPCR; el KPRCB, en +180h)");
#ifdef SYS_arch_prctl
    if (syscall(SYS_arch_prctl, 0x1001 /* ARCH_SET_GS */, yo) != 0)
        wd_muere("no se puede poner GS (arch_prctl): %s", strerror(errno));
#endif
}

/* Las instrucciones de núcleo: se simulan. Solo se mira la instrucción en
 * la que el procesador se ha parado (como hace cualquier máquina virtual). */
/* para decir dónde ha sido: dentro del driver (y a cuánto de su principio) o fuera */
static struct imagen *im_actual;
void nt_imagen(void *base, size_t tam) { im_base = base; im_tam = tam; }
void nt_imagen2(struct imagen *im) { im_actual = im; nt_imagen(im->base, im->tam); }
const char *nt_imagen_donde(unsigned char **base, size_t *tam) { *base = im_base; *tam = im_tam; return im_actual ? im_actual->nombre : NULL; }
static const char *nt_donde(const unsigned char *p)
{
    static char t[64];
    if (p >= im_base && p < im_base + im_tam) snprintf(t, sizeof t, "dentro del driver, +%zXh", (size_t)(p - im_base));
    else snprintf(t, sizeof t, "fuera del driver");
    return t;
}
/* Lo «de núcleo» que hace el driver y aquí se simula, dicho (las primeras
 * veces de cada cosa): qué registro del procesador o qué puerto toca. */
static void priv_dice(const char *que, unsigned cual, int escribe, uint64_t v, const unsigned char *ip)
{
    static struct { const char *que; unsigned cual; int escribe; unsigned veces; } vistos[96]; static int n;
    if (wd_charla < 1) return;
    for (int i = 0; i < n; i++) if (vistos[i].que == que && vistos[i].cual == cual && vistos[i].escribe == escribe) { vistos[i].veces++; return; }
    if (n >= 96) return;
    vistos[n].que = que; vistos[n].cual = cual; vistos[n].escribe = escribe; vistos[n].veces = 1; n++;
    wd_di("  [de núcleo] el driver %s %s %Xh%s%llXh", escribe ? "escribe" : "lee", que, cual, escribe ? " <- " : " = ", (unsigned long long)v);
}
/* Los registros «de modelo» (MSR) que lee un driver: se le da lo que diría un PC corriente, sin leer los de verdad
 * (un programa no puede). Lo que no se conoce, cero. */
static uint64_t msr_lee(uint32_t n)
{
    switch (n) {
    case 0x1B: return 0xFEE00900;                         /* IA32_APIC_BASE: el APIC, encendido, en su sitio; procesador de arranque */
    case 0xC0000080: return 0xD01;                        /* EFER: 64 bits, NX y SYSCALL */
    case 0x10: { uint32_t a, d; __asm__ volatile("rdtsc" : "=a"(a), "=d"(d)); return (uint64_t)d << 32 | a; }   /* el contador de tiempo */
    case 0x277: return 0x0007040600070406ull;             /* PAT: el de serie */
    case 0x2FF: return 0xC06;                             /* MTRR por omisión: encendidos, caché normal */
    case 0xFE: return 0x508;                              /* MTRRCAP */
    }
    return 0;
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
    if (s == SIGTRAP && vig_paso(g)) return;
    if (s == SIGTRAP) { wd_di("el driver ha pasado por un punto de ruptura (int 3) en %p: se sigue", (void *)p); return; }
    if (s == SIGSEGV && n_vig && vig_fallo(si->si_addr, g, nt_donde(p))) return;
    /* la página de datos compartidos de Windows (FFFFF78000000000h): a la copia nuestra, y se repite la instrucción */
    if (s == SIGSEGV && nt_kuser_arregla(g)) return;
    if (s == SIGSEGV && (si->si_code == SEGV_MAPERR || si->si_code == SEGV_ACCERR)) goto fuera;   /* un acceso a memoria de verdad */
    {
        unsigned char *q = p; int rex = 0, candado = 0;
        if (*q == 0xF0) { candado = 1; q++; }
        if ((*q & 0xF0) == 0x40) rex = *q++;
        if (q[0] == 0x0F && (q[1] == 0x20 || q[1] == 0x22) && (q[2] & 0xC0) == 0xC0) {
            int cr = ((q[2] >> 3) & 7) | ((rex & 4) ? 8 : 0), r = (q[2] & 7) | ((rex & 1) ? 8 : 0);
            if (candado && cr == 0) cr = 8;
            if (q[1] == 0x20) g[reg_de(r)] = cr == 8 ? irql_ : cr == 0 ? 0x80050033 : cr == 4 ? 0x3506F8 : 0;
            else if (cr == 8) nt_pon_irql((KIRQL)(g[reg_de(r)] & 15));
            if (cr != 8) priv_dice("CR", (unsigned)cr, q[1] == 0x22, q[1] == 0x22 ? (uint64_t)g[reg_de(r)] : (uint64_t)g[reg_de(r)], p);
            g[REG_RIP] = (greg_t)(q + 3); return;
        }
        if (!rex && !candado && (*q == 0xFA || *q == 0xFB || *q == 0xF4)) { g[REG_RIP] = (greg_t)(q + 1); return; }  /* cli, sti, hlt */
        if (!rex && !candado && q[0] == 0xCD && q[1] == 0x29)                        /* int 29h: el driver se para él mismo */
            wd_muere("el driver se ha parado él mismo por una comprobación suya (fastfail %llu) en %s", (unsigned long long)g[REG_RCX], nt_donde(p));
        /* in y out (E4 a E7 con el puerto detrás; EC a EF con el puerto en DX;
         * con 66h delante, de 16 bits): por el núcleo, que solo deja los de la tarjeta */
        if (maq && maq->puerto && !rex && !candado) {
            unsigned char *o = q; int dieciseis = 0;
            if (*o == 0x66) { dieciseis = 1; o++; }
            if ((*o & 0xF4) == 0xE4) {
                int con_dx = *o & 8, sale = *o & 2, tam = (*o & 1) ? (dieciseis ? 2 : 4) : 1;
                unsigned puerto = con_dx ? (unsigned)(g[REG_RDX] & 0xFFFF) : o[1];
                uint64_t masc = tam == 1 ? 0xFF : tam == 2 ? 0xFFFF : 0xFFFFFFFFull;
                long v = maq->puerto(puerto, tam, sale != 0, (uint32_t)(g[REG_RAX] & masc));
                priv_dice("puerto", puerto, sale != 0, sale ? (uint64_t)g[REG_RAX] & masc : (uint64_t)v & masc, p);
                if (v < 0 && v > -4096) { wd_traza("nt: el puerto %Xh no es de la tarjeta: no se toca (%s; se le da todo unos)", puerto, sale ? "escribir" : "leer"); v = (long)masc; }
                if (!sale) g[REG_RAX] = tam == 4 ? (greg_t)((uint64_t)v & masc) : (greg_t)(((uint64_t)g[REG_RAX] & ~masc) | ((uint64_t)v & masc));
                g[REG_RIP] = (greg_t)(o + (con_dx ? 1 : 2)); return;
            }
        }
        if (q[0] == 0x0F && q[1] == 0x32) {                                             /* rdmsr */
            uint64_t v = msr_lee((uint32_t)g[REG_RCX]);
            priv_dice("MSR", (unsigned)g[REG_RCX], 0, v, p);
            g[REG_RAX] = (greg_t)(v & 0xFFFFFFFF); g[REG_RDX] = (greg_t)(v >> 32); g[REG_RIP] = (greg_t)(q + 2); return;
        }
        if (q[0] == 0x0F && q[1] == 0x30) {                                             /* wrmsr: no se escribe nada */
            priv_dice("MSR", (unsigned)g[REG_RCX], 1, (uint64_t)(g[REG_RAX] & 0xFFFFFFFF) | (uint64_t)g[REG_RDX] << 32, p);
            g[REG_RIP] = (greg_t)(q + 2); return;
        }
        if (q[0] == 0x0F && q[1] == 0x01 && q[2] == 0xD0) {                             /* xgetbv como instrucción de núcleo (no debería pararse) */
            g[REG_RAX] = 7; g[REG_RDX] = 0; g[REG_RIP] = (greg_t)(q + 3); return;
        }
    }
fuera:
    if (im_actual) {
        /* dónde iba: la última función de Windows que llamó, y las direcciones de vuelta de la pila que caen dentro del driver */
        pe_ultimas(im_actual, 24);
        char l[400]; size_t k = 0; uint64_t *pila = (uint64_t *)g[REG_RSP];
        for (int i = 0; i < 512 && k < 340; i++) {
            uint64_t v = pila[i];
            if (v >= (uint64_t)(uintptr_t)im_base && v < (uint64_t)(uintptr_t)im_base + im_tam) k += (size_t)snprintf(l + k, sizeof l - k, " +%llXh", (unsigned long long)(v - (uint64_t)(uintptr_t)im_base));
            if (((uint64_t)(uintptr_t)&pila[i + 1] & 0xFFF) == 0 && i > 64) break;       /* sin pasar a otra página a ciegas */
        }
        if (k) wd_di("  en la pila, direcciones del driver (de dentro afuera):%s", l);
wd_di("  el hilo: %s, con el IRQL en %u", getpid() == (pid_t)syscall(SYS_gettid) ? "el del arranque (el que llamó al driver)" : "otro (un DPC, una interrupción, un reloj o un hilo del propio driver)", irql_);
                wd_di("  registros: rax=%llX rbx=%llX rcx=%llX rdx=%llX rsi=%llX rdi=%llX r8=%llX r9=%llX", (unsigned long long)g[REG_RAX], (unsigned long long)g[REG_RBX],
              (unsigned long long)g[REG_RCX], (unsigned long long)g[REG_RDX], (unsigned long long)g[REG_RSI], (unsigned long long)g[REG_RDI], (unsigned long long)g[REG_R8], (unsigned long long)g[REG_R9]);
    }
    if (wd_charla >= 2)
        wd_di("  parada: señal %d, código %d; la instrucción: %02X %02X %02X %02X %02X %02X %02X %02X; rax=%llX rcx=%llX rdx=%llX",
              s, si->si_code, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7],
              (unsigned long long)g[REG_RAX], (unsigned long long)g[REG_RCX], (unsigned long long)g[REG_RDX]);
    wd_muere("fallo %s en %p (%s; dirección %p): %s", s == SIGSEGV ? "de memoria" : s == SIGILL ? "de instrucción" : "de bus",
             (void *)p, nt_donde(p), si->si_addr, "el driver, o lo que le hemos dado, está mal");
}

/* ---- sucesos, hilos y esperas: un cerrojo y una condición para todos ---- */
pthread_mutex_t ob_m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t ob_c;
/* Cada hilo tiene UN solo «objeto hilo» (KTHREAD): el que el driver lee por GS:188h sin llamar a nadie, que es también
 * el que dan KeGetCurrentThread y ObReferenceObjectByHandle con el asa de PsCreateSystemThread, y el que se señala
 * cuando el hilo acaba. Empieza por una cabecera de objeto de la clase «hilo», como en Windows: se puede esperar a que
 * acabe. (Visto en el Asus GL553V: el driver de NVIDIA guarda el hilo leído por GS y, para pararlo, le avisa y espera
 * a ese objeto; aquí el que se señalaba al acabar era OTRO, uno nuestro, y StopDevice no volvía nunca.) */
struct hilo { unsigned char *bloque; pthread_t t; MS void (*rutina)(PVOID); PVOID ctx; };
PVOID nt_hilo_actual(void)
{
    PVOID h; __asm__ volatile("mov %%gs:0x188, %0" : "=r"(h)); return h;
}
/* el bloque de GS de un hilo (KPCR de mentira): en +8000h, su objeto hilo */
static unsigned char *hilo_bloque(void)
{
    unsigned char *b = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (b == MAP_FAILED) return NULL;
    uint64_t yo = (uint64_t)(uintptr_t)b, prcb = yo + 0x180, hilo = yo + 0x8000;
    memcpy(b + 0x18, &yo, 8); memcpy(b + 0x20, &prcb, 8); memcpy(b + 0x188, &hilo, 8);
    ((CABECERA *)(b + 0x8000))->Type = T_HILO;
    return b;
}
/* el hilo acaba: su objeto queda señalado (quien esperaba a que acabase, sigue) */
static void hilo_acabado(void)
{
    CABECERA *c = nt_hilo_actual();
    if (nt_yo) nt_yo->acabado = 1;
    pthread_mutex_lock(&ob_m); c->SignalState = 1; pthread_cond_broadcast(&ob_c); pthread_mutex_unlock(&ob_m);
}
/* ¿está «señalado» para el que espera? (con ob_m tomado) */
int ob_listo(CABECERA *c)
{
    if (c->Type == T_MUTANTE) return c->SignalState == 1 || ((struct mutante *)c)->dueno == nt_hilo_actual();
    return c->SignalState > 0;
}
/* el que esperaba se lo lleva (con ob_m tomado) */
void ob_toma(CABECERA *c)
{
    switch (c->Type) {
    case T_SINC: case T_RELOJ_SINC: c->SignalState = 0; break;
    case T_MUTANTE: c->SignalState--; ((struct mutante *)c)->dueno = nt_hilo_actual(); break;
    case T_SEMAFORO: c->SignalState--; break;
    }
}
void ob_fecha(struct timespec *hasta, const LONGLONG *plazo)
{
    /* negativo: desde ahora, en unidades de 100 ns; positivo: una hora
     * absoluta (desde 1601): lo que falte desde ahora */
    LONGLONG cien = *plazo < 0 ? -*plazo : *plazo - nt_ahora_1601();
    if (cien < 0) cien = 0;
    clock_gettime(CLOCK_MONOTONIC, hasta);
    hasta->tv_sec += cien / 10000000; hasta->tv_nsec += (long)(cien % 10000000) * 100;
    if (hasta->tv_nsec >= 1000000000L) { hasta->tv_sec++; hasta->tv_nsec -= 1000000000L; }
}

MS void KeInitializeEvent(KEVENT *e, int tipo, BOOLEAN puesto)
{
    memset(e, 0, sizeof *e); e->Type = (UCHAR)tipo; e->Size = sizeof *e / 4; e->SignalState = puesto;
    e->Espera.Flink = e->Espera.Blink = &e->Espera;
}
MS LONG KeSetEvent(KEVENT *e, LONG inc, BOOLEAN espera)
{
    pthread_mutex_lock(&ob_m); LONG a = e->SignalState; e->SignalState = 1;
    pthread_cond_broadcast(&ob_c); pthread_mutex_unlock(&ob_m); return a;
}
static MS void KeClearEvent(KEVENT *e) { pthread_mutex_lock(&ob_m); e->SignalState = 0; pthread_mutex_unlock(&ob_m); }
MS NTSTATUS KeWaitForSingleObject(PVOID o, int razon, int modo, BOOLEAN alerta, LONGLONG *plazo)
{
    CABECERA *c = o; NTSTATUS r = STATUS_SUCCESS;
    struct timespec hasta;
    if (plazo) ob_fecha(&hasta, plazo);
    NT_ESPERA("KeWaitForSingleObject", o, !plazo);
    pthread_mutex_lock(&ob_m);
    while (!ob_listo(c)) {
        if (!plazo) pthread_cond_wait(&ob_c, &ob_m);
        else if (pthread_cond_timedwait(&ob_c, &ob_m, &hasta) == ETIMEDOUT && !ob_listo(c)) { r = STATUS_TIMEOUT; break; }
    }
    if (r == STATUS_SUCCESS) ob_toma(c);
    pthread_mutex_unlock(&ob_m);
    NT_ESPERA_FIN();
    return r;
}
static MS NTSTATUS KeDelayExecutionThread(int modo, BOOLEAN alerta, LONGLONG *plazo)
{
    LONGLONG cien = plazo ? (*plazo < 0 ? -*plazo : *plazo - nt_ahora_1601()) : 0;
    if (cien < 0) cien = 0;
    struct timespec t = { cien / 10000000, (long)(cien % 10000000) * 100 };
    NT_ESPERA("KeDelayExecutionThread (dormir)", NULL, 0);
    nanosleep(&t, NULL); NT_ESPERA_FIN(); return STATUS_SUCCESS;
}
static MS void KeStallExecutionProcessor(ULONG micro)
{
    struct timespec t = { micro / 1000000, (long)(micro % 1000000) * 1000 }; nanosleep(&t, NULL);
}
static void *hilo_entra(void *v)
{
    struct hilo *h = v;
    bloque_dado = h->bloque;
    nt_hilo_prepara(); nt_hilo_clase("un hilo del propio driver (PsCreateSystemThread)");
    h->rutina(h->ctx);
    hilo_acabado();
    return NULL;
}
static MS NTSTATUS PsCreateSystemThread(HANDLE *h, ULONG acceso, PVOID atr, HANDLE proc, PVOID id, MS void (*rutina)(PVOID), PVOID ctx)
{
    struct hilo *n = calloc(1, sizeof *n);
    if (!n) return STATUS_NO_MEMORY;
    n->rutina = rutina; n->ctx = ctx; n->bloque = hilo_bloque();
    if (!n->bloque) { free(n); return STATUS_NO_MEMORY; }
    PVOID objeto = n->bloque + 0x8000;                   /* el asa es el objeto mismo: su KTHREAD */
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 20);
    if (pthread_create(&n->t, &a, hilo_entra, n)) { free(n); return STATUS_UNSUCCESSFUL; }
    *h = objeto; wd_traza("nt: hilo del driver %p", objeto);
    return STATUS_SUCCESS;
}
static MS NTSTATUS PsTerminateSystemThread(NTSTATUS s)
{
    hilo_acabado();
    pthread_exit(NULL);
}
static MS LONG KeSetPriorityThread(PVOID hilo, LONG p) { return 8; }
static MS NTSTATUS ObReferenceObjectByHandle(HANDLE h, ULONG acc, PVOID tipo, int modo, PVOID *o, PVOID info)
{
    if (!h) return STATUS_INVALID_PARAMETER;
    *o = h; return STATUS_SUCCESS;                       /* nuestros «handles» son el objeto mismo */
}
static MS LONG_PTR_ ObfDereferenceObject(PVOID o);

/* ---- IRQL y cerrojos de espera activa ---- */
static MS KIRQL KeGetCurrentIrql(void) { return irql_; }
static MS void KeInitializeSpinLock(ULONG_PTR *c) { *c = 0; }
void nt_toma(ULONG_PTR *c)
{
    if (!__atomic_exchange_n(c, 1, __ATOMIC_ACQUIRE)) return;
    NT_ESPERA("un cerrojo de giro (lo tiene otro)", c, 1);
    while (__atomic_exchange_n(c, 1, __ATOMIC_ACQUIRE)) sched_yield();
    NT_ESPERA_FIN();
}
static MS KIRQL KeAcquireSpinLockRaiseToDpc(ULONG_PTR *c) { KIRQL a = irql_; nt_pon_irql(2); nt_toma(c); return a; }
static MS void KeReleaseSpinLock(ULONG_PTR *c, KIRQL q) { __atomic_store_n(c, 0, __ATOMIC_RELEASE); nt_pon_irql(q); }
static MS void KeAcquireSpinLockAtDpcLevel(ULONG_PTR *c) { nt_toma(c); }
static MS void KeReleaseSpinLockFromDpcLevel(ULONG_PTR *c) { __atomic_store_n(c, 0, __ATOMIC_RELEASE); }
static MS LIST_ENTRY *ExInterlockedInsertTailList(LIST_ENTRY *cab, LIST_ENTRY *e, ULONG_PTR *c)
{
    nt_toma(c);
    LIST_ENTRY *ult = cab->Blink, *r = ult == cab ? NULL : ult;
    e->Flink = cab; e->Blink = ult; ult->Flink = e; cab->Blink = e;
    __atomic_store_n(c, 0, __ATOMIC_RELEASE); return r;
}
static MS LIST_ENTRY *ExInterlockedRemoveHeadList(LIST_ENTRY *cab, ULONG_PTR *c)
{
    nt_toma(c);
    LIST_ENTRY *e = cab->Flink;
    if (e == cab) e = NULL; else { cab->Flink = e->Flink; e->Flink->Blink = cab; }
    __atomic_store_n(c, 0, __ATOMIC_RELEASE); return e;
}
void dx_espera_dpc(void);
static MS void KeFlushQueuedDpcs(void) { dx_espera_dpc(); nt2_espera_dpc(); }
static MS void KeBugCheck(ULONG c) { wd_muere("el driver ha pedido parar el sistema (KeBugCheck %08X)", c); }
static MS void KeBugCheckEx(ULONG c, ULONG_PTR a, ULONG_PTR b, ULONG_PTR d, ULONG_PTR e)
{ wd_muere("el driver ha pedido parar el sistema (KeBugCheckEx %08X: %llX %llX %llX %llX)", c, (unsigned long long)a, (unsigned long long)b, (unsigned long long)d, (unsigned long long)e); }

/* ---- memoria ---- */
MS PVOID ExAllocatePoolWithTag(int tipo, SIZE_T n, ULONG marca) { return ar_pide(n ? n : 1, n >= 4096 ? 4096 : 16, 0); }
MS void ExFreePoolWithTag(PVOID p, ULONG marca)
{
    if (wd_charla >= 3) wd_di("nt: ExFreePoolWithTag(%p: %zu octetos)", p, ar_mide(p));
    ar_suelta(p);
}
static MS PVOID ExAllocatePool2(ULONGLONG fl, SIZE_T n, ULONG marca)
{
    PVOID p = ar_pide(n ? n : 1, n >= 4096 ? 4096 : 16, 0);
    if (wd_charla >= 3) wd_di("nt: ExAllocatePool2(%llXh, %llu, «%.4s») = %p (IRQL %u)", (unsigned long long)fl, (unsigned long long)n, (const char *)&marca, p, irql_);
    return p;
}
static MS void ExFreePool(PVOID p) { ar_suelta(p); }
static MS PVOID MmAllocateContiguousMemory(SIZE_T n, FISICA tope) { return ar_pide(n, 4096, 1); }
static MS void MmFreeContiguousMemory(PVOID p) { ar_suelta(p); }
/* Lo físico solo de la arena. Fuera de ella no hay dirección que dar, y
 * darle 0 al driver sería que la tarjeta escribiera por DMA en el marco
 * físico 0 del equipo: se para el driver con su porqué. */
MS FISICA MmGetPhysicalAddress(PVOID v)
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
size_t wlargo(const WCHAR *w) { size_t n = 0; while (w && w[n]) n++; return n; }
MS void RtlInitUnicodeString(UNICODE_STRING *u, const WCHAR *w)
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
void de_u(char *d, size_t cabe, const UNICODE_STRING *u) { wd_letras(d, cabe, u ? u->Buffer : NULL, u ? u->Length / 2u : 0); }

/* el «printf» de Windows: una sola vuelta para el de letras anchas y el
 * estrecho. Saca caracteres por «pon». */
static void pon(struct sal *s, unsigned ch)
{
    if (s->n + 1 < s->cabe) { if (s->w) s->w[s->n] = (WCHAR)ch; else s->c[s->n] = (char)ch; }
    s->n++;
}
void nt_formato(struct sal *s, int ancho, const void *fmt_, __builtin_ms_va_list ap)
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
MS int ms_vsnwprintf(WCHAR *d, size_t cabe, const WCHAR *fmt, __builtin_ms_va_list ap)
{
    struct sal s = { d, NULL, cabe + 1, 0 }; nt_formato(&s, 1, fmt, ap);
    if (s.n < cabe) d[s.n] = 0;
    return s.n <= cabe ? (int)s.n : -1;
}
MS int ms_vsnprintf(char *d, size_t cabe, const char *fmt, __builtin_ms_va_list ap)
{
    struct sal s = { NULL, d, cabe + 1, 0 }; nt_formato(&s, 0, fmt, ap);
    if (s.n < cabe) d[s.n] = 0;
    return s.n <= cabe ? (int)s.n : -1;
}
static void dice_driver(const char *fmt, __builtin_ms_va_list ap)
{
    if (wd_charla < 2) return;
    char l[512]; struct sal s = { NULL, l, sizeof l, 0 }; nt_formato(&s, 0, fmt, ap);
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

/* ---- E/S: lo único que hace un driver de gráficos con esto es hablar con
 * \Device\DxgKrnl al arrancar (lo lleva dentro: la biblioteca displib) ---- */
/* (los pedidos de E/S, los IRP, están en ntio.c: para \\Device\\DxgKrnl y para el aparato del bus) */
char dxg_aparato[0x200], dxg_archivo[0x100];
static MS NTSTATUS ZwLoadDriver(UNICODE_STRING *u) { char n[160]; de_u(n, sizeof n, u); wd_traza("nt: ZwLoadDriver(%s)", n); return STATUS_SUCCESS; }
static MS NTSTATUS ZwUnloadDriver(UNICODE_STRING *u) { return STATUS_SUCCESS; }
static MS NTSTATUS IoGetDeviceObjectPointer(UNICODE_STRING *u, ULONG acceso, PVOID *archivo, PVOID *aparato)
{
    char n[160]; de_u(n, sizeof n, u);
    /* Un driver grande recorre «\\Device\\NTPNP_PCI0000» a «...9999», los nombres que Windows da a los aparatos del
     * bus PCI, y se los apunta (luego manda pedidos de ACPI a su tarjeta y al puente del que cuelga). El 0000 es su
     * tarjeta; los demás aparatos del equipo, del 0001 en adelante (ntio.c). */
    static unsigned pnp; int es_pnp = !strncasecmp(n, "\\Device\\NTPNP_PCI", 17);
    if (!es_pnp || !pnp++) wd_traza("nt: IoGetDeviceObjectPointer(%s)%s", n, es_pnp ? " (su tarjeta; y así con los demás aparatos del bus PCI)" : "");
    if (es_pnp) return ntio_pnp_nombre((unsigned)atoi(n + 17), archivo, aparato) ? STATUS_OBJECT_NAME_NOT_FOUND : STATUS_SUCCESS;
    if (strcasecmp(n, "\\Device\\DxgKrnl")) return STATUS_OBJECT_NAME_NOT_FOUND;
    { PVOID p = dxg_aparato; dxg_archivo[0] = 5; dxg_archivo[2] = (char)0xD8; memcpy(dxg_archivo + 8, &p, 8); dxg_aparato[0] = 3; dxg_aparato[2] = 0x50; dxg_aparato[3] = 1; }
    *archivo = dxg_archivo; *aparato = dxg_aparato; return STATUS_SUCCESS;
}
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
    /* (las Nt... y las Zw... del núcleo son las mismas para un driver) */
    if (!p && n[0] == 'N' && n[1] == 't') { char z[96]; snprintf(z, sizeof z, "Zw%s", n + 2); p = nt_busca("ntoskrnl.exe", z); }
    if (p && nt_compromiso(n)) nt_una_vez("(por su nombre) una función de compromiso");
    /* las que pide por su nombre y no hay, se dicen siempre: son las que faltan sin que lo diga el informe de importaciones */
    if (p) { wd_traza("nt: MmGetSystemRoutineAddress(%s): la hay", n); p = pe_paso_nombre(n, p); } else wd_di("nt: el driver busca por su nombre la función «%s» de Windows: no la tenemos", n);
    return p;
}

/* ---- la tabla de lo que exportamos ---- */
static MS LONG_PTR_ ObfDereferenceObject(PVOID o) { if (wd_charla >= 2) wd_di("nt: ObfDereferenceObject(%s)", nt_cual(o)); return 1; }
const char *nt_cual(PVOID o)
{
    extern char dx_pdo[], dx_fdo[], dx_objeto_driver[], dx_bus_driver[];
    return !o ? "NADA (nulo)" : o == (PVOID)dx_pdo ? "el aparato del bus" : o == (PVOID)dx_fdo ? "el aparato de función" : o == (PVOID)dxg_aparato ? "dxgkrnl" :
           o == (PVOID)dx_objeto_driver ? "su objeto de driver" : o == (PVOID)dx_bus_driver ? "el driver del bus" : o == (PVOID)dxg_archivo ? "el archivo de dxgkrnl" : ntio_cual(o);
}
static MS LONG_PTR_ ObfReferenceObject(PVOID o) { if (wd_charla >= 2) wd_di("nt: ObfReferenceObject(%s)", nt_cual(o)); return 2; }
static const struct { const char *n; void *p; } tabla[] = {
#define F(x) { #x, (void *)x }
    F(ExAllocatePoolWithTag), F(ExFreePoolWithTag), F(ExAllocatePool2), F(ExFreePool),
    F(ExInterlockedInsertTailList), F(ExInterlockedRemoveHeadList),
    F(IoAllocateMdl), F(IoFreeMdl), F(IoCreateNotificationEvent),
    F(IoGetDeviceObjectPointer), F(IoWMIRegistrationControl),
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
    F(ZwLoadDriver), F(ZwUnloadDriver),
    F(DbgPrint), F(DbgPrintEx), F(vDbgPrintEx), F(vDbgPrintExWithPrefix),
#undef F
    { "__C_specific_handler", (void *)c_specific_handler }, { "__chkstk", (void *)wd_chkstk },
    { "_vsnwprintf", (void *)ms_vsnwprintf }, { "_vsnprintf", (void *)ms_vsnprintf }, { "_purecall", (void *)purecall_ },
    { "KdDebuggerEnabled", &kd_no }, { "KdDebuggerNotPresent", &kd_si_no_esta },
};
int nt_n_exporta = (int)(sizeof tabla / sizeof tabla[0]);
int nt_es_dato(const char *n)
{
    static const char *const datos[] = { "KdDebuggerEnabled", "KdDebuggerNotPresent", "SeExports", "KiBugCheckData", "MmHighestUserAddress",
        "MmUserProbeAddress", "ExEventObjectType", "IoDeviceObjectType", "PsThreadType", "PsProcessType", "IoFileObjectType", "NlsMbCodePageTag", "InitSafeBootMode" };
    for (size_t i = 0; i < sizeof datos / sizeof datos[0]; i++) if (!strcmp(datos[i], n)) return 1;
    return 0;
}
/* Solo para lo que imitamos: ntoskrnl.exe y HAL.dll (sin distinguir
 * mayúsculas, como Windows). Lo que el driver pida a otra biblioteca no se
 * da por nuestro aunque se llame igual: se queda en un tropiezo. */
void *nt_busca(const char *dll, const char *nombre)
{
    if (!dll) return NULL;
    /* lo de otras bibliotecas del núcleo que piden los drivers grandes (la red, el azar): solo lo suyo */
    if (!strcasecmp(dll, "netio.sys") || !strcasecmp(dll, "ksecdd.sys") || !strcasecmp(dll, "cng.sys")) return nt2_busca(nombre, dll);
    if (strcasecmp(dll, "ntoskrnl.exe") && strcasecmp(dll, "hal.dll")) return NULL;
    for (size_t i = 0; i < sizeof tabla / sizeof tabla[0]; i++) if (!strcmp(tabla[i].n, nombre)) return tabla[i].p;
    return nt2_busca(nombre, NULL);
}
void nt_inicia(void)
{
    pthread_condattr_t a; pthread_condattr_init(&a); pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(&ob_c, &a);
    struct sigaction sa; memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = al_tropezar; sa.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &sa, NULL); sigaction(SIGILL, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGTRAP, &sa, NULL);
    nt_hilo_prepara();
    nt2_inicia(); nt3_inicia(); ntio_inicia();
}

/* ---- las pruebas de lo de aquí, sin driver ni tarjeta (wddmd --prueba) ---- */
static MS int pr_w(WCHAR *d, size_t n, const WCHAR *fmt, ...)
{ __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt); int r = ms_vsnwprintf(d, n, fmt, ap); __builtin_ms_va_end(ap); return r; }
static MS int pr_c(char *d, size_t n, const char *fmt, ...)
{ __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt); int r = ms_vsnprintf(d, n, fmt, ap); __builtin_ms_va_end(ap); return r; }
static int pr_mal;
static void mira(int bien, const char *que) { if (!bien) { pr_mal++; wd_di("  MAL:  %s", que); } else wd_di("  bien: %s", que); }
/* (--prueba) un hilo como los del driver de NVIDIA: guarda su objeto hilo leído por GS:188h, espera un aviso y acaba */
static PVOID pr_hilo_gs, pr_hilo_ke; static KEVENT pr_hilo_aviso;
static MS void pr_hilo_driver(PVOID x)
{
    __asm__ volatile("mov %%gs:0x188, %0" : "=r"(pr_hilo_gs));
    pr_hilo_ke = nt_hilo_actual();
    KeSetEvent(x, 0, 0);
    KeWaitForSingleObject(&pr_hilo_aviso, 0, 0, 0, NULL);
}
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
    nt_pr_abre(&h); RtlInitUnicodeString(&u, wp);
    mira(nt_pr_lee(h, &u, 2, buf, sizeof buf, &hace) == STATUS_SUCCESS && buf[1] == 4 && buf[2] == 4 && buf[3] == 77 && hace == 16, "el registro: leer un valor (sin distinguir mayúsculas)");
    RtlInitUnicodeString(&u, wn);
    mira(nt_pr_lee(h, &u, 2, buf, sizeof buf, &hace) == STATUS_OBJECT_NAME_NOT_FOUND, "el registro: un valor que no está");
    mira(nt_busca("NTOSKRNL.EXE", "KeSetEvent") && nt_busca("hal.dll", "KeStallExecutionProcessor") && !nt_busca("otra.dll", "KeSetEvent"),
         "las importaciones se dan solo de ntoskrnl.exe y HAL.dll (sin distinguir mayúsculas)");
    {   /* parar un hilo como lo hace el driver de NVIDIA: avisarle y esperar a SU objeto hilo (el de GS:188h) */
        KEVENT listo; KeInitializeEvent(&listo, T_AVISO, 0); KeInitializeEvent(&pr_hilo_aviso, T_AVISO, 0);
        HANDLE asa = NULL; LONGLONG plazo = -50000000;                                   /* 5 s */
        NTSTATUS r1 = PsCreateSystemThread(&asa, 0, NULL, NULL, NULL, pr_hilo_driver, &listo);
        NTSTATUS r2 = r1 == STATUS_SUCCESS ? KeWaitForSingleObject(&listo, 0, 0, 0, &plazo) : -1;
        PVOID objeto = NULL; NTSTATUS r3 = asa ? ObReferenceObjectByHandle(asa, 0, NULL, 0, &objeto, NULL) : -1;
        LONGLONG cero = 0; NTSTATUS antes = pr_hilo_gs ? KeWaitForSingleObject(pr_hilo_gs, 0, 0, 0, &cero) : -1;
        KeSetEvent(&pr_hilo_aviso, 0, 0);
        NTSTATUS r4 = pr_hilo_gs ? KeWaitForSingleObject(pr_hilo_gs, 0, 0, 0, &plazo) : -1;
        mira(r1 == STATUS_SUCCESS && r2 == STATUS_SUCCESS && r3 == STATUS_SUCCESS && pr_hilo_gs && objeto == pr_hilo_gs && pr_hilo_ke == pr_hilo_gs && pr_hilo_gs != nt_hilo_actual(),
             "un hilo del driver: su objeto hilo es uno solo (el de GS:188h, el de KeGetCurrentThread y el del asa de PsCreateSystemThread)");
        mira(antes == STATUS_TIMEOUT && r4 == STATUS_SUCCESS, "parar un hilo como el driver de NVIDIA: se le avisa y se espera a su objeto hilo; mientras corre no está señalado y, al acabar, sí");
    }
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
