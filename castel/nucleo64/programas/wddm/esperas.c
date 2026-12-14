/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/esperas.c - Hispa-64, WDDMD: las esperas por
 * objeto y las vallas de la tarjeta (docs/64/HISPA-64.md, sección 75, W10).
 *
 * 1. LAS ESPERAS EN LOS OBJETOS DE WINDOWS (sucesos, mutantes, semáforos,
 *    relojes, hilos, cerrojos rápidos, recursos). Hasta la W9 había un
 *    cerrojo (ob_m) y UNA condición para todos: cada aviso (KeSetEvent,
 *    soltar un cerrojo, un reloj que vence...) despertaba a TODOS los hilos
 *    que esperaban algo, fuese lo que fuese, y cada uno volvía a mirar lo
 *    suyo y a dormirse. Con el driver de NVIDIA (decenas de hilos, cada uno
 *    esperando su suceso) eso es una estampida en cada aviso.
 *    Ahora cada hilo que espera se apunta, con SU condición, en el cubo de
 *    cada objeto que espera (64 cubos, por la dirección del objeto); avisar
 *    a un objeto mira solo su cubo y despierta solo a los apuntados a ese
 *    objeto. Un objeto repetido en la misma espera se apunta una vez. Se
 *    sigue usando el cerrojo ob_m (todo lo de aquí, con él tomado): lo que
 *    cambia es a quién se despierta.
 *
 * 2. LAS VALLAS (fences): un número de 64 bits que solo sube, lo que la
 *    tarjeta dice que ha acabado (el último trabajo de un motor, las
 *    presentaciones de un driver «solo pantalla»...). Se publica con un
 *    «suelo»: el valor nuevo se compara con el que hay y se pone con una
 *    sola operación atómica que no deja bajar (compara y cambia; si entre
 *    mirar y poner otro ha puesto uno mayor, se vuelve a mirar): un valor
 *    viejo que llegue tarde (otra interrupción, otro hilo) no puede hacer
 *    retroceder la valla, y se cuenta como retroceso. Los números de 32
 *    bits de las interrupciones (SubmissionFenceId) se alargan a 64 bits
 *    sabiendo dar la vuelta.
 *    Las esperas de una valla van en SU registro, ordenadas por el valor
 *    que esperan (de menor a mayor; a igual valor, por orden de llegada):
 *    al publicar, se despierta desde el principio y se para en la primera
 *    que espera más de lo publicado. El registro solo se hace cuando
 *    alguien espera de verdad: una valla a la que nadie espera no gasta
 *    más que sus números, y publicar en ella no toma ningún cerrojo.
 *    Esperar a varias vallas a la vez (todas): una valla repetida se
 *    espera una vez, al mayor de sus valores.
 *
 * Diseño y código nuestros. La idea de ordenar las esperas por objeto y
 * valor, de no dejar retroceder una valla entre mirar y poner, y de quitar
 * esperas repetidas se ha leído en la descripción de unos cambios de
 * LiberNT (GPL-3.0); su código no se ha mirado ni copiado.
 */
#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include "wd.h"
#include "nt.h"

/* ---- 1. las esperas por objeto ---- */
#define ES_CUBOS 64
#define ES_MAX 64                                       /* objetos en una espera (KeWaitForMultipleObjects: 64 como mucho) */
struct apunte { struct apunte *sig, *ant; const void *obj; struct esperador *quien; };
struct esperador { pthread_cond_t c; int lista; volatile int avisado; struct apunte a[ES_MAX]; };
static struct apunte cubos[ES_CUBOS];                  /* las cabezas (listas en anillo); con ob_m */
static int cubos_listos;
static __thread struct esperador yo_e;
struct es_cuentas es_cuentas;

static unsigned cubo_de(const void *o)
{
    uint64_t x = (uint64_t)(uintptr_t)o;
    x ^= x >> 31; x *= 0x9E3779B97F4A7C15ull; x ^= x >> 29;
    return (unsigned)(x >> 58) & (ES_CUBOS - 1);
}
static void cubos_prepara(void)
{
    for (int i = 0; i < ES_CUBOS; i++) cubos[i].sig = cubos[i].ant = &cubos[i];
    cubos_listos = 1;
}
static void cond_monotona(pthread_cond_t *c)
{
    pthread_condattr_t a; pthread_condattr_init(&a); pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(c, &a); pthread_condattr_destroy(&a);
}

/* (con ob_m) duerme hasta que avisen a alguno de los objetos o se pase «hasta» (NULL: sin plazo). 0 si le han
 * avisado; ETIMEDOUT si no. Quien llama vuelve a mirar si lo suyo está listo: un aviso no promete que lo siga estando
 * (otro hilo ha podido llevárselo antes). */
int ob_espera(const void *const *objs, int n, const struct timespec *hasta)
{
    struct esperador *e = &yo_e;
    if (!e->lista) { cond_monotona(&e->c); e->lista = 1; }
    if (!cubos_listos) cubos_prepara();
    int k = 0;
    for (int i = 0; i < n && k < ES_MAX; i++) {
        int rep = 0;
        for (int j = 0; j < k && !rep; j++) rep = e->a[j].obj == objs[i];
        if (rep) { es_cuentas.repetidos++; continue; }
        struct apunte *p = &e->a[k++], *h = &cubos[cubo_de(objs[i])];
        p->obj = objs[i]; p->quien = e;
        p->sig = h; p->ant = h->ant; h->ant->sig = p; h->ant = p;        /* al final: por orden de llegada */
    }
    e->avisado = 0; es_cuentas.esperas++;
    int r = 0;
    while (!e->avisado && r != ETIMEDOUT) r = hasta ? pthread_cond_timedwait(&e->c, &ob_m, hasta) : pthread_cond_wait(&e->c, &ob_m);
    for (int i = 0; i < k; i++) { struct apunte *p = &e->a[i]; p->ant->sig = p->sig; p->sig->ant = p->ant; }
    return e->avisado ? 0 : ETIMEDOUT;
}
/* (con ob_m) avisa a los que esperan ese objeto, y solo a ellos */
void ob_despierta(const void *obj)
{
    es_cuentas.avisos++;
    if (!cubos_listos) return;
    struct apunte *h = &cubos[cubo_de(obj)];
    for (struct apunte *p = h->sig; p != h; p = p->sig) {
        es_cuentas.miradas++;
        if (p->obj != obj || p->quien->avisado) continue;
        p->quien->avisado = 1; pthread_cond_signal(&p->quien->c); es_cuentas.despertados++;
    }
}

/* ---- 2. las vallas ---- */
struct v_espera { struct v_espera *sig; uint64_t objetivo; pthread_cond_t *c; int listo, quien; };
__thread int valla_quien;                               /* (las pruebas) quién espera: se ve en valla_lista */
struct v_registro { pthread_mutex_t m; struct v_espera *lista; };
static __thread pthread_cond_t v_c;
static __thread int v_c_lista;

static uint64_t v_lee(const struct valla *v) { return __atomic_load_n(&v->valor, __ATOMIC_ACQUIRE); }
uint64_t valla_valor(const struct valla *v) { return v_lee(v); }

/* el registro de la valla: se hace la primera vez que alguien espera (dos a la vez: se queda uno) */
static struct v_registro *v_registro(struct valla *v)
{
    struct v_registro *r = __atomic_load_n(&v->reg, __ATOMIC_ACQUIRE);
    if (r) return r;
    struct v_registro *n = calloc(1, sizeof *n);
    if (!n) return NULL;
    pthread_mutex_init(&n->m, NULL);
    struct v_registro *nada = NULL;
    if (__atomic_compare_exchange_n(&v->reg, &nada, n, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { __atomic_add_fetch(&v->registros, 1, __ATOMIC_RELAXED); return n; }
    pthread_mutex_destroy(&n->m); free(n);
    return nada;
}
/* despierta, desde el principio de la lista, a las que ya tienen su valor; se para en la primera que no */
static void v_despierta(struct valla *v)
{
    struct v_registro *r = __atomic_load_n(&v->reg, __ATOMIC_ACQUIRE);
    if (!r) return;
    pthread_mutex_lock(&r->m);
    uint64_t ya = v_lee(v);
    while (r->lista && r->lista->objetivo <= ya) {
        struct v_espera *e = r->lista; r->lista = e->sig; e->sig = NULL;
        e->listo = 1; pthread_cond_signal(e->c); v->despertadas++;
    }
    if (r->lista) v->siguen++;
    pthread_mutex_unlock(&r->m);
}
/* publica «nuevo» si es mayor que lo que hay: 1 si sube, 0 si es el mismo, -1 si es menor (no se pone: retroceso) */
int valla_publica(struct valla *v, uint64_t nuevo)
{
    uint64_t ant = v_lee(v);
    for (;;) {
        if (nuevo == ant) { __atomic_add_fetch(&v->iguales, 1, __ATOMIC_RELAXED); return 0; }
        if (nuevo < ant) { __atomic_add_fetch(&v->retrocesos, 1, __ATOMIC_RELAXED); return -1; }
        if (__atomic_compare_exchange_n(&v->valor, &ant, nuevo, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) break;
        /* (otro ha publicado entre mirar y poner: «ant» ya es el suyo; se vuelve a comparar con él) */
        __atomic_add_fetch(&v->carreras, 1, __ATOMIC_RELAXED);
    }
    __atomic_add_fetch(&v->subidas, 1, __ATOMIC_RELAXED);
    v_despierta(v);
    return 1;
}
/* lo mismo con un número de 32 bits que da la vuelta (los de las interrupciones de la tarjeta): se toma como
 * adelante si está a menos de media vuelta por delante de lo último; la primera vez, tal cual */
int valla_publica32(struct valla *v, uint32_t id)
{
    uint64_t ant = v_lee(v), nuevo;
    for (;;) {
        if (!__atomic_load_n(&v->con32, __ATOMIC_ACQUIRE) && ant == 0) nuevo = id;
        else {
            int32_t d = (int32_t)(id - (uint32_t)ant);
            if (d == 0) { __atomic_add_fetch(&v->iguales, 1, __ATOMIC_RELAXED); return 0; }
            if (d < 0) { __atomic_add_fetch(&v->retrocesos, 1, __ATOMIC_RELAXED); return -1; }
            nuevo = ant + (uint32_t)d;
        }
        if (nuevo == ant) { __atomic_store_n(&v->con32, 1, __ATOMIC_RELEASE); __atomic_add_fetch(&v->iguales, 1, __ATOMIC_RELAXED); return 0; }
        if (__atomic_compare_exchange_n(&v->valor, &ant, nuevo, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) break;
        __atomic_add_fetch(&v->carreras, 1, __ATOMIC_RELAXED);
    }
    __atomic_store_n(&v->con32, 1, __ATOMIC_RELEASE);
    __atomic_add_fetch(&v->subidas, 1, __ATOMIC_RELAXED);
    v_despierta(v);
    return 1;
}
/* uno más (un contador que solo sube: las vueltas de la pantalla, los avisos de una presentación acabada) */
uint64_t valla_avanza(struct valla *v)
{
    uint64_t n = __atomic_add_fetch(&v->valor, 1, __ATOMIC_ACQ_REL);
    __atomic_add_fetch(&v->subidas, 1, __ATOMIC_RELAXED);
    v_despierta(v);
    return n;
}
/* espera a que la valla llegue a «objetivo», como mucho «ms» milisegundos (0: sin plazo). 0 si llega; ETIMEDOUT si
 * no; ENOMEM si no hay memoria para el registro (entonces se mira cada milisegundo) */
int valla_espera(struct valla *v, uint64_t objetivo, unsigned ms)
{
    if (v_lee(v) >= objetivo) { __atomic_add_fetch(&v->sin_dormir, 1, __ATOMIC_RELAXED); return 0; }
    struct timespec hasta; clock_gettime(CLOCK_MONOTONIC, &hasta);
    hasta.tv_sec += ms / 1000; hasta.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (hasta.tv_nsec >= 1000000000L) { hasta.tv_sec++; hasta.tv_nsec -= 1000000000L; }
    struct v_registro *r = v_registro(v);
    if (!r) {
        for (unsigned t = 0; !ms || t < ms; t++) { if (v_lee(v) >= objetivo) return 0; usleep(1000); }
        return v_lee(v) >= objetivo ? 0 : ETIMEDOUT;
    }
    if (!v_c_lista) { cond_monotona(&v_c); v_c_lista = 1; }
    struct v_espera e = { NULL, objetivo, &v_c, 0, valla_quien };
    pthread_mutex_lock(&r->m);
    if (v_lee(v) >= objetivo) { pthread_mutex_unlock(&r->m); __atomic_add_fetch(&v->sin_dormir, 1, __ATOMIC_RELAXED); return 0; }
    /* en su sitio: detrás de todas las que esperan lo mismo o menos */
    struct v_espera **p = &r->lista;
    while (*p && (*p)->objetivo <= objetivo) p = &(*p)->sig;
    e.sig = *p; *p = &e;
    v->dormidas++;
    int q = 0;
    while (!e.listo && q != ETIMEDOUT) q = ms ? pthread_cond_timedwait(&v_c, &r->m, &hasta) : pthread_cond_wait(&v_c, &r->m);
    if (!e.listo) {                                     /* se acabó el plazo: fuera de la lista */
        for (p = &r->lista; *p; p = &(*p)->sig) if (*p == &e) { *p = e.sig; break; }
        v->plazos++;
    }
    pthread_mutex_unlock(&r->m);
    return e.listo ? 0 : ETIMEDOUT;
}
/* espera a que TODAS lleguen a lo suyo (una valla repetida, una vez: a lo mayor que se le pida). Como las vallas
 * solo suben, basta esperarlas una detrás de otra con lo que quede de plazo. */
int valla_espera_todas(struct valla *const *v, const uint64_t *objetivo, int n, unsigned ms)
{
    struct valla *u[ES_MAX]; uint64_t o[ES_MAX]; int k = 0;
    for (int i = 0; i < n; i++) {
        int j = 0; while (j < k && u[j] != v[i]) j++;
        if (j < k) { if (objetivo[i] > o[j]) o[j] = objetivo[i]; es_cuentas.repetidos++; continue; }
        if (k == ES_MAX) return EINVAL;
        u[k] = v[i]; o[k] = objetivo[i]; k++;
    }
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < k; i++) {
        unsigned queda = 0;
        if (ms) {
            struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
            long long pasados = (t.tv_sec - t0.tv_sec) * 1000LL + (t.tv_nsec - t0.tv_nsec) / 1000000L;
            queda = pasados >= ms ? 1 : ms - (unsigned)pasados;   /* (agotado: aún se mira, sin dormir más de 1 ms) */
        }
        int r = valla_espera(u[i], o[i], queda);
        if (r) return r;
    }
    return 0;
}
/* cuántas esperas quedan en su registro (las pruebas) */
int valla_esperan(struct valla *v)
{
    struct v_registro *r = __atomic_load_n(&v->reg, __ATOMIC_ACQUIRE);
    if (!r) return 0;
    int n = 0; pthread_mutex_lock(&r->m); for (struct v_espera *e = r->lista; e; e = e->sig) n++; pthread_mutex_unlock(&r->m);
    return n;
}
/* (las pruebas) las esperas del registro, por su orden: lo que esperan y quién */
int valla_lista(struct valla *v, uint64_t *objetivo, int *quien, int cabe)
{
    struct v_registro *r = __atomic_load_n(&v->reg, __ATOMIC_ACQUIRE);
    if (!r) return 0;
    int n = 0; pthread_mutex_lock(&r->m);
    for (struct v_espera *e = r->lista; e && n < cabe; e = e->sig, n++) { objetivo[n] = e->objetivo; quien[n] = e->quien; }
    pthread_mutex_unlock(&r->m);
    return n;
}
/* (sin nadie esperando) vuelve a cero y suelta el registro */
void valla_limpia(struct valla *v)
{
    struct v_registro *r = __atomic_exchange_n(&v->reg, NULL, __ATOMIC_ACQ_REL);
    if (r) { pthread_mutex_destroy(&r->m); free(r); }
    const char *nombre = v->nombre;
    memset(v, 0, sizeof *v); v->nombre = nombre;
}

/* ---- las pruebas (wddmd --prueba), sin driver ni tarjeta ---- */
static int pr_mal;
static void es_mira(int bien, const char *que) { if (!bien) { pr_mal++; wd_di("  MAL:  %s", que); } else wd_di("  bien: %s", que); }
static uint64_t pr_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }

/* 1. cada hilo espera SU suceso; los avisos a otro no los despiertan */
#define PR_H 16
static KEVENT pr_ev[PR_H], pr_otro;
static volatile int pr_vueltos;
static void *pr_espera_suyo(void *x)
{
    nt_hilo_prepara();
    LONGLONG plazo = -50000000;                         /* 5 s */
    if (KeWaitForSingleObject(&pr_ev[(intptr_t)x], 0, 0, 0, &plazo) == STATUS_SUCCESS) __atomic_add_fetch(&pr_vueltos, 1, __ATOMIC_ACQ_REL);
    if (nt_yo) nt_yo->acabado = 1;                      /* (que «dónde está cada hilo» no le pregunte: ya no está) */
    return NULL;
}
/* 3. las vallas: hilos que esperan un valor y dicen en qué orden les despiertan */
static struct valla pr_v;
static volatile int pr_n_orden;
struct pr_vh { int quien; uint64_t objetivo; int r; };
static void *pr_espera_valla(void *x)
{
    struct pr_vh *h = x;
    valla_quien = h->quien;
    h->r = valla_espera(&pr_v, h->objetivo, 3000);
    if (!h->r) __atomic_add_fetch(&pr_n_orden, 1, __ATOMIC_ACQ_REL);
    return NULL;
}
/* 4. la carrera al publicar: varios publican a la vez, valores viejos entre ellos; uno mira que nunca baja */
static struct valla pr_c;
static volatile int pr_c_fin, pr_c_bajada;
static void *pr_publica(void *x)
{
    unsigned s = (unsigned)(uintptr_t)x * 2654435761u;
    for (uint64_t i = 1; i <= 20000; i++) {
        s = s * 1103515245u + 12345u;
        uint64_t v = i * 4 + (uintptr_t)x;
        valla_publica(&pr_c, (s >> 16) % 3 || i == 20000 ? v : v / 2);   /* uno de cada tres, un valor viejo que llega tarde (el último, no) */
    }
    return NULL;
}
static void *pr_vigila(void *x)
{
    uint64_t ant = 0;
    while (!__atomic_load_n(&pr_c_fin, __ATOMIC_ACQUIRE)) { uint64_t v = valla_valor(&pr_c); if (v < ant) pr_c_bajada = 1; ant = v; }
    return NULL;
}
static void *pr_espera_c(void *x) { *(int *)x = valla_espera(&pr_c, 80000, 5000); return NULL; }

int es_prueba(void)
{
    pr_mal = 0;
    wd_di("esperas.c: las esperas por objeto y las vallas");
    {   /* 1 */
        pthread_t t[PR_H];
        KeInitializeEvent(&pr_otro, T_SINC, 0);
        for (int i = 0; i < PR_H; i++) KeInitializeEvent(&pr_ev[i], T_AVISO, 0);
        pr_vueltos = 0;
        for (intptr_t i = 0; i < PR_H; i++) pthread_create(&t[i], NULL, pr_espera_suyo, (void *)i);
        for (int k = 0; k < 400; k++) { pthread_mutex_lock(&ob_m); unsigned long long e = es_cuentas.esperas; pthread_mutex_unlock(&ob_m); if (e >= PR_H) break; usleep(1000); }
        usleep(20000);
        pthread_mutex_lock(&ob_m); struct es_cuentas a = es_cuentas; pthread_mutex_unlock(&ob_m);
        LONGLONG cero = 0;
        for (int i = 0; i < 1000; i++) { KeSetEvent(&pr_otro, 0, 0); KeWaitForSingleObject(&pr_otro, 0, 0, 0, &cero); }
        pthread_mutex_lock(&ob_m); struct es_cuentas b = es_cuentas; pthread_mutex_unlock(&ob_m);
        es_mira(b.despertados == a.despertados && pr_vueltos == 0,
                "con 16 hilos esperando cada uno su suceso, 1000 avisos a OTRO suceso no despiertan a ninguno (antes, cada aviso los despertaba a todos)");
        for (int i = 0; i < PR_H; i++) KeSetEvent(&pr_ev[i], 0, 0);
        for (int i = 0; i < PR_H; i++) pthread_join(t[i], NULL);
        pthread_mutex_lock(&ob_m); struct es_cuentas c = es_cuentas; pthread_mutex_unlock(&ob_m);
        es_mira(pr_vueltos == PR_H && c.despertados - b.despertados == PR_H, "y avisar a cada uno despierta a ese y a nadie más (16 avisos, 16 despertados)");
    }
    {   /* 2: un objeto repetido en la misma espera */
        struct semaforo s; PVOID dos[2] = { &s, &s };
        MS void (*ini)(struct semaforo *, LONG, LONG) = nt2_busca("KeInitializeSemaphore", NULL);
        MS NTSTATUS (*varios)(ULONG, PVOID *, int, int, int, BOOLEAN, LONGLONG *, PVOID) = nt2_busca("KeWaitForMultipleObjects", NULL);
        LONGLONG cero = 0;
        ini(&s, 1, 4);
        pthread_mutex_lock(&ob_m); unsigned long long rep = es_cuentas.repetidos; pthread_mutex_unlock(&ob_m);
        NTSTATUS r1 = varios(2, dos, 0, 0, 0, 0, &cero, NULL);
        int queda = s.c.SignalState;
        NTSTATUS r2 = varios(2, dos, 0, 0, 0, 0, &cero, NULL);
        pthread_mutex_lock(&ob_m); unsigned long long rep2 = es_cuentas.repetidos; pthread_mutex_unlock(&ob_m);
        es_mira(r1 == STATUS_SUCCESS && queda == 0 && r2 == STATUS_TIMEOUT && rep2 > rep,
                "un semáforo repetido en una espera de «todos» se toma una vez (de 1 queda 0, no -1) y se apunta una sola vez");
    }
    {   /* 3: orden por valor, a igual valor por llegada; registro solo con esperas */
        valla_limpia(&pr_v);
        valla_publica(&pr_v, 3); valla_publica(&pr_v, 4);
        es_mira(pr_v.reg == NULL && valla_espera(&pr_v, 4, 10) == 0 && pr_v.reg == NULL,
                "una valla sin esperas no hace registro (publicar no toma cerrojos) y esperar lo ya llegado no duerme");
        static struct pr_vh h[5]; static const uint64_t obj[5] = { 10, 5, 7, 7, 12 }; pthread_t t[5];
        pr_n_orden = 0;
        for (int i = 0; i < 5; i++) {
            h[i].quien = i; h[i].objetivo = obj[i]; h[i].r = -1;
            pthread_create(&t[i], NULL, pr_espera_valla, &h[i]);
            for (int k = 0; k < 400 && valla_esperan(&pr_v) < i + 1; k++) usleep(500);   /* uno detrás de otro: el orden de llegada */
        }
        uint64_t lo[8]; int qn[8], esperan = valla_lista(&pr_v, lo, qn, 8);
        int en_orden = esperan == 5 && lo[0] == 5 && lo[1] == 7 && lo[2] == 7 && lo[3] == 10 && lo[4] == 12 && qn[0] == 1 && qn[1] == 2 && qn[2] == 3 && qn[3] == 0 && qn[4] == 4;
        es_mira(en_orden, "cinco esperas que llegan en el orden 10, 5, 7, 7, 12 quedan en el registro por valor (5, 7, 7, 10, 12) y, a igual valor, por orden de llegada");
        valla_publica(&pr_v, 7);
        for (int k = 0; k < 400 && pr_n_orden < 3; k++) usleep(500);
        usleep(20000);
        int tras7 = pr_n_orden, quedan7 = valla_esperan(&pr_v);
        int r6 = valla_publica(&pr_v, 6);
        int n2 = valla_lista(&pr_v, lo, qn, 8);
        es_mira(pr_v.registros == 1 && tras7 == 3 && quedan7 == 2 && n2 == 2 && lo[0] == 10 && lo[1] == 12 && pr_v.despertadas == 3,
                "al publicar 7 despiertan las de 5, 7 y 7 (se deja de mirar en la de 10) y las de 10 y 12 siguen en el registro (uno solo, hecho con la primera espera)");
        es_mira(r6 == -1 && valla_valor(&pr_v) == 7 && pr_v.retrocesos == 1 && valla_esperan(&pr_v) == 2,
                "publicar 6 después de 7 no la hace retroceder: sigue en 7 y se cuenta un retroceso");
        valla_publica(&pr_v, 12);
        for (int i = 0; i < 5; i++) pthread_join(t[i], NULL);
        int bien = 1; for (int i = 0; i < 5; i++) bien &= h[i].r == 0;
        es_mira(bien && valla_esperan(&pr_v) == 0, "al publicar 12, las que quedan despiertan y el registro queda vacío");
        int r99 = valla_espera(&pr_v, 99, 30);
        es_mira(r99 == ETIMEDOUT && valla_esperan(&pr_v) == 0 && pr_v.plazos == 1, "una espera que se queda sin plazo sale del registro");
    }
    {   /* 4: la carrera (el caso «10 → 6»: un valor viejo entre mirar y poner) */
        valla_limpia(&pr_c);
        pr_c_fin = 0; pr_c_bajada = 0;
        pthread_t p[4], vg, es; int r_es = -1;
        pthread_create(&es, NULL, pr_espera_c, &r_es);
        pthread_create(&vg, NULL, pr_vigila, NULL);
        for (uintptr_t i = 0; i < 4; i++) pthread_create(&p[i], NULL, pr_publica, (void *)i);
        for (int i = 0; i < 4; i++) pthread_join(p[i], NULL);
        __atomic_store_n(&pr_c_fin, 1, __ATOMIC_RELEASE); pthread_join(vg, NULL); pthread_join(es, NULL);
        char t[260];
        snprintf(t, sizeof t, "4 hilos publican a la vez 80000 valores (uno de cada tres, viejo): nunca baja, acaba en el mayor (%llu), la espera a 80000 despierta; %llu retrocesos rechazados, %llu carreras",
                 (unsigned long long)valla_valor(&pr_c), pr_c.retrocesos, pr_c.carreras);
        es_mira(!pr_c_bajada && valla_valor(&pr_c) == 80003 && r_es == 0 && pr_c.retrocesos > 0, t);
    }
    {   /* 5: los números de 32 bits que dan la vuelta */
        struct valla v; memset(&v, 0, sizeof v);
        int a = valla_publica32(&v, 0xFFFFFFF0u), b = valla_publica32(&v, 5), c = valla_publica32(&v, 0xFFFFFFF8u), d = valla_publica32(&v, 5);
        es_mira(a == 1 && b == 1 && c == -1 && d == 0 && valla_valor(&v) == 0x100000005ull,
                "32 bits: FFFFFFF0h y luego 5 es dar la vuelta (100000005h); un FFFFFFF8h que llega tarde es un retroceso; 5 otra vez, igual");
    }
    {   /* 6: varias vallas, con repetidas */
        struct valla a, b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
        valla_publica(&a, 5); valla_publica(&b, 2);
        struct valla *const v[3] = { &a, &a, &b }; const uint64_t o[3] = { 3, 5, 2 }, o2[3] = { 3, 6, 2 };
        pthread_mutex_lock(&ob_m); unsigned long long rep = es_cuentas.repetidos; pthread_mutex_unlock(&ob_m);
        uint64_t t0 = pr_ms();
        int r1 = valla_espera_todas(v, o, 3, 1000), r2 = valla_espera_todas(v, o2, 3, 50);
        uint64_t t1 = pr_ms();
        pthread_mutex_lock(&ob_m); unsigned long long rep2 = es_cuentas.repetidos; pthread_mutex_unlock(&ob_m);
        es_mira(r1 == 0 && r2 == ETIMEDOUT && rep2 - rep == 2 && t1 - t0 < 1000 && valla_esperan(&a) == 0,
                "esperar a varias con una repetida (a 3 y a 5): se espera una vez, al mayor; con a 6, que no llega, se agota el plazo");
        valla_limpia(&a); valla_limpia(&b);
    }
    return pr_mal;
}
