/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/dxgk.c - WDDMD: un dxgkrnl mínimo, «solo
 * pantalla». Es lo que en Windows hace dxgkrnl.sys con un driver de
 * gráficos del tipo «display only» (KMDOD): recoger sus funciones
 * (DxgkDdi*), arrancarlo (AddDevice, StartDevice), darle las que él llama
 * (DxgkCb*), preguntarle los monitores y los modos (VidPN), poner uno
 * (CommitVidPn) y mandarle la imagen (PresentDisplayOnly).
 *
 * Escrito de cero desde la documentación pública de WDDM (Microsoft
 * Learn). La forma de las estructuras se ha contrastado con cabeceras de
 * licencia libre que se han mirado sin copiar (ver wd.h). Lo que falta para
 * un driver completo (memoria de vídeo, turnos de la GPU, D3DKMT) es de la
 * etapa W3.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include "wd.h"
#include "nt.h"

/* ---- la forma de lo que se cruza con el driver ---- */
enum {  /* el orden de las funciones del driver «solo pantalla» (KMDDOD_INITIALIZATION_DATA) */
    D_AddDevice, D_StartDevice, D_StopDevice, D_RemoveDevice, D_DispatchIoRequest, D_InterruptRoutine,
    D_DpcRoutine, D_QueryChildRelations, D_QueryChildStatus, D_QueryDeviceDescriptor, D_SetPowerState,
    D_NotifyAcpiEvent, D_ResetDevice, D_Unload, D_QueryInterface, D_ControlEtwLogging, D_QueryAdapterInfo,
    D_SetPalette, D_SetPointerPosition, D_SetPointerShape, D_Escape, D_CollectDbgInfo, D_IsSupportedVidPn,
    D_RecommendFunctionalVidPn, D_EnumVidPnCofuncModality, D_SetVidPnSourceVisibility, D_CommitVidPn,
    D_UpdateActiveVidPnPresentPath, D_RecommendMonitorModes, D_GetScanLine, D_QueryVidPnHWCapability,
    D_PresentDisplayOnly, D_StopDeviceAndReleasePostDisplayOwnership, D_SystemDisplayEnable,
    D_SystemDisplayWrite, D_GetChildContainerId, D_ControlInterrupt, D_SetPowerComponentFState,
    D_PowerRuntimeControlRequest, D_NotifySurpriseRemoval, D_PowerRuntimeSetDeviceHandle, D_CUANTAS
};
struct inicio_dod { ULONG Version; ULONG r_; PVOID f[D_CUANTAS]; };

struct info_aparato {                /* DXGK_DEVICE_INFO */
    PVOID ctx, pdo_; UNICODE_STRING clave; LISTA_RECURSOS *recursos;
    LONGLONG memoria; FISICA mas_alta, agp_base; SIZE_T agp_n; ULONG muelle;
};
struct inicio_info { ULONG cola_dma; GUID guid; LUID luid; };       /* DXGK_START_INFO */
struct hijo_desc { ULONG tipo; ULONG tecnologia, orientacion; BOOLEAN sdtv; UCHAR r_[3]; ULONG hpd; ULONG acpi, uid; }; /* 28 */
struct hijo_estado { ULONG tipo, uid; BOOLEAN conectado; UCHAR r_[3]; ULONG r2; };
struct descriptor { ULONG despl, largo; PVOID b; };
struct pantalla_info { UINT ancho, alto, paso, formato; FISICA f; UINT destino, acpi; };  /* DXGK_DISPLAY_INFORMATION */
struct pide_info { ULONG tipo; ULONG r_; PVOID ent; UINT nent; UINT r2; PVOID sal; UINT nsal; UINT fl; HANDLE proc; };

struct region { UINT cx, cy; };
struct modo_fuente {                 /* D3DKMDT_VIDPN_SOURCE_MODE: 40 */
    UINT id, tipo; struct region sup, visible; UINT paso, formato, base_color, acceso;
};
struct senal { UINT norma; struct region total, activo; UINT vn, vd, hn, hd; UINT r_; SIZE_T reloj; UINT barrido; UINT r2; }; /* 56 */
struct modo_destino { UINT id; UINT r_; struct senal s; UINT preferido; UINT r2[7]; };  /* 72 u 80 según versión: se deja sitio */
struct camino {                      /* D3DKMDT_VIDPN_PRESENT_PATH: 360 */
    UINT fuente, destino, importancia;
    UINT escala, escala_vale, giro, giro_vale;
    struct region tl, br;
    UINT base_color; UINT rangos[4]; UINT contenido;
    UINT cp_tipo, cp_aps; UCHAR cp_oem[256]; UINT cp_vale;
    UINT gamma_tipo; UINT r_; SIZE_T gamma_n; PVOID gamma;
};
_Static_assert(sizeof(struct modo_fuente) == 40, "modo de fuente");
_Static_assert(sizeof(struct senal) == 56, "señal");
_Static_assert(offsetof(struct modo_destino, preferido) == 64, "modo de destino");
_Static_assert(sizeof(struct camino) == 360 && offsetof(struct camino, gamma_tipo) == 336, "camino");
_Static_assert(sizeof(struct hijo_desc) == 28 && offsetof(struct hijo_desc, hpd) == 16, "hijo");
_Static_assert(sizeof(struct info_aparato) == 80, "DXGK_DEVICE_INFO");
_Static_assert(sizeof(RECURSO) == 20, "recurso");

struct arg_admite { HANDLE vidpn; BOOLEAN vale; };
struct arg_enumera { HANDLE vidpn; UINT pivote; UINT fuente, destino; };
struct arg_pon { HANDLE vidpn; UINT fuente; UINT monitores; HANDLE primaria; UINT fl; };
struct arg_visible { UINT fuente; BOOLEAN visible; };
struct arg_pinta { UINT fuente; UINT r_; const void *px; ULONG octetos_px; LONG paso; UINT fl; ULONG nmov; PVOID mov; ULONG nsucio; UINT r2; RECT *sucio; PVOID progreso; };
_Static_assert(sizeof(struct arg_pinta) == 64, "DXGKARG_PRESENT_DISPLAYONLY");

/* ---- el VidPN: una fuente, sus destinos, y los modos de cada uno ---- */
#define MODOS 128
struct conj { int es_destino; UINT de; int n, fijado; void *m[MODOS]; UINT sig; };
struct vidpn { struct camino cam[4]; int ncam; struct conj *fuente[4], *destino[4]; };

static struct conj *conj_nuevo(int es_destino, UINT de)
{ struct conj *c = calloc(1, sizeof *c); if (c) { c->es_destino = es_destino; c->de = de; c->fijado = -1; c->sig = 1; } return c; }
static size_t modo_tam(struct conj *c) { return c->es_destino ? 128 : sizeof(struct modo_fuente) + 24; }

static MS NTSTATUS mc_cuantos(struct conj *c, SIZE_T *n) { *n = (SIZE_T)c->n; return STATUS_SUCCESS; }
static MS NTSTATUS mc_primero(struct conj *c, void **m)
{ if (!c->n) { *m = NULL; return STATUS_GRAPHICS_DATASET_IS_EMPTY; } *m = c->m[0]; return STATUS_SUCCESS; }
static MS NTSTATUS mc_siguiente(struct conj *c, void *act, void **m)
{
    for (int i = 0; i < c->n; i++) if (c->m[i] == act) {
        if (i + 1 >= c->n) { *m = NULL; return STATUS_GRAPHICS_NO_MORE_ELEMENTS_IN_DATASET; }
        *m = c->m[i + 1]; return STATUS_SUCCESS;
    }
    *m = NULL; return STATUS_INVALID_PARAMETER;
}
static MS NTSTATUS mc_fijado(struct conj *c, void **m) { *m = c->fijado >= 0 ? c->m[c->fijado] : NULL; return STATUS_SUCCESS; }
static MS NTSTATUS mc_suelta(struct conj *c, void *m)
{
    for (int i = 0; i < c->n; i++) if (c->m[i] == m) return STATUS_SUCCESS;   /* está en el conjunto: se queda */
    free(m); return STATUS_SUCCESS;                                          /* era uno nuevo sin añadir */
}
static MS NTSTATUS mc_nuevo(struct conj *c, void **m)
{
    UINT *n = calloc(1, modo_tam(c)); if (!n) return STATUS_NO_MEMORY;
    n[0] = c->sig++; *m = n; return STATUS_SUCCESS;
}
static MS NTSTATUS mc_anade(struct conj *c, void *m)
{
    if (c->n >= MODOS) return STATUS_NO_MEMORY;
    if (!c->es_destino) {
        struct modo_fuente *a = m;
        for (int i = 0; i < c->n; i++) { struct modo_fuente *b = c->m[i]; if (a->sup.cx == b->sup.cx && a->sup.cy == b->sup.cy && a->formato == b->formato) return STATUS_GRAPHICS_MODE_ALREADY_IN_MODESET; }
    }
    c->m[c->n++] = m; return STATUS_SUCCESS;
}
static MS NTSTATUS mc_fija(struct conj *c, UINT id)
{
    for (int i = 0; i < c->n; i++) if (*(UINT *)c->m[i] == id) { c->fijado = i; return STATUS_SUCCESS; }
    return STATUS_INVALID_PARAMETER;
}
static const PVOID iface_conj[8] = { mc_cuantos, mc_primero, mc_siguiente, mc_fijado, mc_suelta, mc_nuevo, mc_anade, mc_fija };

static MS NTSTATUS to_cuantos(struct vidpn *v, SIZE_T *n) { *n = (SIZE_T)v->ncam; return STATUS_SUCCESS; }
static MS NTSTATUS to_cuantos_de(struct vidpn *v, UINT f, SIZE_T *n)
{ SIZE_T k = 0; for (int i = 0; i < v->ncam; i++) k += v->cam[i].fuente == f; *n = k; return STATUS_SUCCESS; }
static MS NTSTATUS to_destino_de(struct vidpn *v, UINT f, SIZE_T cual, UINT *d)
{
    for (int i = 0; i < v->ncam; i++) if (v->cam[i].fuente == f && !cual--) { *d = v->cam[i].destino; return STATUS_SUCCESS; }
    return STATUS_INVALID_PARAMETER;
}
static MS NTSTATUS to_fuente_de(struct vidpn *v, UINT d, UINT *f)
{
    for (int i = 0; i < v->ncam; i++) if (v->cam[i].destino == d) { *f = v->cam[i].fuente; return STATUS_SUCCESS; }
    return STATUS_INVALID_PARAMETER;
}
static MS NTSTATUS to_camino(struct vidpn *v, UINT f, UINT d, struct camino **c)
{
    for (int i = 0; i < v->ncam; i++) if (v->cam[i].fuente == f && v->cam[i].destino == d) { *c = &v->cam[i]; return STATUS_SUCCESS; }
    *c = NULL; return STATUS_INVALID_PARAMETER;
}
static MS NTSTATUS to_primero(struct vidpn *v, struct camino **c)
{ if (!v->ncam) { *c = NULL; return STATUS_GRAPHICS_DATASET_IS_EMPTY; } *c = &v->cam[0]; return STATUS_SUCCESS; }
static MS NTSTATUS to_siguiente(struct vidpn *v, struct camino *act, struct camino **c)
{
    int i = (int)(act - v->cam);
    if (i < 0 || i + 1 >= v->ncam) { *c = NULL; return STATUS_GRAPHICS_NO_MORE_ELEMENTS_IN_DATASET; }
    *c = &v->cam[i + 1]; return STATUS_SUCCESS;
}
static MS NTSTATUS to_actualiza(struct vidpn *v, const struct camino *c)
{
    for (int i = 0; i < v->ncam; i++) if (v->cam[i].fuente == c->fuente && v->cam[i].destino == c->destino) {
        v->cam[i].escala_vale = c->escala_vale; v->cam[i].giro_vale = c->giro_vale; v->cam[i].cp_vale = c->cp_vale; return STATUS_SUCCESS;
    }
    return STATUS_INVALID_PARAMETER;
}
static MS NTSTATUS to_suelta(struct vidpn *v, const struct camino *c) { return STATUS_SUCCESS; }
static MS NTSTATUS to_nuevo(struct vidpn *v, struct camino **c) { *c = calloc(1, sizeof **c); return *c ? STATUS_SUCCESS : STATUS_NO_MEMORY; }
static MS NTSTATUS to_anade(struct vidpn *v, struct camino *c)
{ if (v->ncam >= 4) return STATUS_NO_MEMORY; v->cam[v->ncam++] = *c; free(c); return STATUS_SUCCESS; }
static MS NTSTATUS to_quita(struct vidpn *v, UINT f, UINT d)
{
    for (int i = 0; i < v->ncam; i++) if (v->cam[i].fuente == f && v->cam[i].destino == d) { memmove(&v->cam[i], &v->cam[i + 1], (size_t)(v->ncam - i - 1) * sizeof v->cam[0]); v->ncam--; return STATUS_SUCCESS; }
    return STATUS_INVALID_PARAMETER;
}
static const PVOID iface_topo[12] = { to_cuantos, to_cuantos_de, to_destino_de, to_fuente_de, to_camino, to_primero, to_siguiente, to_actualiza, to_suelta, to_nuevo, to_anade, to_quita };

static MS NTSTATUS vp_topo(struct vidpn *v, HANDLE *h, const PVOID **i) { *h = v; *i = iface_topo; return STATUS_SUCCESS; }
static MS NTSTATUS vp_toma_f(struct vidpn *v, UINT de, HANDLE *h, const PVOID **i)
{ if (de >= 4) return STATUS_INVALID_PARAMETER; if (!v->fuente[de]) v->fuente[de] = conj_nuevo(0, de); *h = v->fuente[de]; *i = iface_conj; return STATUS_SUCCESS; }
static MS NTSTATUS vp_suelta_c(struct vidpn *v, struct conj *c)
{
    for (int k = 0; k < 4; k++) if (v->fuente[k] == c || v->destino[k] == c) return STATUS_SUCCESS;
    free(c); return STATUS_SUCCESS;                      /* uno nuevo que no se llegó a poner */
}
static MS NTSTATUS vp_nuevo_f(struct vidpn *v, UINT de, HANDLE *h, const PVOID **i) { *h = conj_nuevo(0, de); *i = iface_conj; return *h ? STATUS_SUCCESS : STATUS_NO_MEMORY; }
static MS NTSTATUS vp_pon_f(struct vidpn *v, UINT de, struct conj *c) { if (de >= 4) return STATUS_INVALID_PARAMETER; v->fuente[de] = c; return STATUS_SUCCESS; }
static MS NTSTATUS vp_muestreo(struct vidpn *v, UINT de, SIZE_T n, PVOID m) { return STATUS_SUCCESS; }
static MS NTSTATUS vp_toma_d(struct vidpn *v, UINT de, HANDLE *h, const PVOID **i)
{ if (de >= 4) return STATUS_INVALID_PARAMETER; if (!v->destino[de]) v->destino[de] = conj_nuevo(1, de); *h = v->destino[de]; *i = iface_conj; return STATUS_SUCCESS; }
static MS NTSTATUS vp_nuevo_d(struct vidpn *v, UINT de, HANDLE *h, const PVOID **i) { *h = conj_nuevo(1, de); *i = iface_conj; return *h ? STATUS_SUCCESS : STATUS_NO_MEMORY; }
static MS NTSTATUS vp_pon_d(struct vidpn *v, UINT de, struct conj *c) { if (de >= 4) return STATUS_INVALID_PARAMETER; v->destino[de] = c; return STATUS_SUCCESS; }
static const struct { ULONG version; ULONG r_; PVOID f[10]; } iface_vidpn = { 1, 0,
    { vp_topo, vp_toma_f, vp_suelta_c, vp_nuevo_f, vp_pon_f, vp_muestreo, vp_toma_d, vp_suelta_c, vp_nuevo_d, vp_pon_d } };

/* ---- el estado ---- */
static struct inicio_dod dd;                 /* las funciones del driver */
static int dd_puesto;
static PVOID ctx;                            /* el «contexto» que da el driver en AddDevice */
char dx_objeto_driver[0x1000] __attribute__((aligned(4096)));
#define objeto_driver dx_objeto_driver
char dx_pdo[0x1000] __attribute__((aligned(4096))), dx_fdo[0x1000] __attribute__((aligned(4096)));
char dx_bus_driver[0x1000] __attribute__((aligned(4096))), dx_dxg_driver[0x1000] __attribute__((aligned(4096)));             /* los «drivers» de mentira dueños del aparato del bus (pci) y del de función (dxgkrnl) */
#define bus_driver dx_bus_driver
#define dxg_driver dx_dxg_driver
#define pdo dx_pdo
static char extension[0x1000] __attribute__((aligned(4096)));
static UNICODE_STRING clave_u, clave_ap_u; static WCHAR clave_w[200], clave_ap_w[300];
static int es_completo;
static LISTA_RECURSOS recursos;
static ULONG n_fuentes, n_hijos;
static struct hijo_desc hijos[8];
static struct vidpn *vp_actual;
static unsigned modo_ancho, modo_alto;
char dx_resumen[512];
char dx_tarjeta[160];                                   /* lo que el driver ha dicho que es la tarjeta («NVIDIA GeForce GTX 1050, 2048 MB») */
static char driver_nombre[64];
static const char *dx_nombre_driver(void) { return driver_nombre[0] ? driver_nombre : "?"; }
NTSTATUS dx_entrada;

#define LLAMA(i, tipo) ((tipo)dd.f[i])
typedef MS NTSTATUS (*f_pp)(PVOID, PVOID);

/* ---- las interrupciones: no hay línea de verdad; se le pregunta al driver
 * cada milisegundo (su rutina dice «no es mía» si no hay nada, como con
 * una interrupción compartida). El DPC, detrás, fuera del cerrojo. ---- */
static pthread_mutex_t int_m = PTHREAD_MUTEX_INITIALIZER, dpc_m = PTHREAD_MUTEX_INITIALIZER;
static volatile int dpc_pide, vigila, int_veces, dpc_veces;
static pthread_t vigia_t;
/* [W3] Las interrupciones de verdad. Si la tarjeta las tiene por mensaje (MSI o MSI-X), el núcleo se las pone a
 * vectores suyos, las recibe y despierta a este hilo (maq->ints, maq->int_espera), que llama a la rutina de
 * interrupción del driver con el número del mensaje, como hace dxgkrnl. Al driver se le dice la verdad en su lista
 * de recursos (una interrupción «por mensaje» por cada uno): hay tarjetas, como las de NVIDIA, que con MSI tienen
 * que «rearmar» el aviso después de cada una, y solo lo hacen si saben que van por mensaje.
 * Sin interrupciones por mensaje (o con «sinmsi»): lo de antes, se llama a la rutina cada milisegundo, como si la
 * línea fuese compartida. Con «sondeo»: además de las de verdad, cada cuarto de segundo se llama a la rutina por si
 * acaso (si tenía trabajo y no había llegado ningún mensaje, se cuenta aparte: algo no avisa). */
int dx_sin_msi, dx_sondeo;
static int int_modo, int_mensajes;                      /* 0: se sondea; 1 MSI, 2 MSI-X; cuántos mensajes */
static volatile int int_reales, int_sondeos, int_sondeo_suyas;
static BOOLEAN llama_int(ULONG mensaje)
{
    /* (primero «el procesador», nt_pon_irql, y luego el cerrojo: siempre en ese orden) */
    nt_pon_irql(5);
    pthread_mutex_lock(&int_m);
    BOOLEAN mia = LLAMA(D_InterruptRoutine, MS BOOLEAN (*)(PVOID, ULONG))(ctx, mensaje);
    pthread_mutex_unlock(&int_m);
    nt_pon_irql(0);
    return mia;
}
/* (antes de arrancar el driver) pide al núcleo las interrupciones por mensaje; cuántos mensajes hay (0: se sondea) */
static int int_prepara(void)
{
    int_modo = 0; int_mensajes = 0;
    if (dx_sin_msi || !maq || !maq->ints || !maq->int_espera) return 0;
    long r = maq->ints(4);
    if (r > 0 && (r & 0xFF)) { int_modo = (int)(r >> 8); int_mensajes = (int)(r & 0xFF); if (int_mensajes > 4) int_mensajes = 4; }
    return int_mensajes;
}
/* lo de las interrupciones, en una frase (para StopDevice y el resumen) */
static const char *int_dice(void)
{
    static char t[300];
    if (!int_mensajes) snprintf(t, sizeof t, "interrupciones: sin avisos de verdad (se llama a la rutina del driver cada milisegundo); con trabajo, %d", int_veces);
    else {
        int k = snprintf(t, sizeof t, "interrupciones DE VERDAD (%s, %d mensaje%s): %d; de ellas, del driver, %d", int_modo == 2 ? "MSI-X" : "MSI", int_mensajes, int_mensajes == 1 ? "" : "s",
                         int_reales, int_veces - int_sondeo_suyas);
        if (dx_sondeo) snprintf(t + k, sizeof t - (size_t)k, "; al sondear por si acaso %d veces, %d tenían trabajo sin haber llegado aviso", int_sondeos, int_sondeo_suyas);
    }
    return t;
}
const char *dx_interrupciones(void) { return int_dice(); }
static void *vigia(void *x)
{
    nt_hilo_prepara(); nt_hilo_clase("el de dxgkrnl que llama a su rutina de interrupción (cuando llega una, o cada milisegundo), y a su DPC");
    unsigned sin_aviso_ms = 0;
    while (vigila) {
        if (int_mensajes) {
            long m = maq->int_espera(20);
            if (!vigila) break;
            if (!ctx || !dd.f[D_InterruptRoutine]) continue;
            if (m > 0) {
                for (int k = 0; k < 4; k++) if (m & (1L << k)) { int_reales++; if (llama_int((ULONG)k)) int_veces++; }
                sin_aviso_ms = 0;
            } else {
                if (m < 0) usleep(20000);                /* (no debería: que no gire si el núcleo dice que no) */
                sin_aviso_ms += 20;
                if (dx_sondeo && sin_aviso_ms >= 250) { sin_aviso_ms = 0; int_sondeos++; if (llama_int(0)) { int_veces++; int_sondeo_suyas++; } }
            }
        } else {
            usleep(1000);
            if (!ctx || !dd.f[D_InterruptRoutine]) continue;
            if (llama_int(0)) int_veces++;
        }
        if (__atomic_exchange_n(&dpc_pide, 0, __ATOMIC_ACQ_REL) && dd.f[D_DpcRoutine]) {
            nt_pon_irql(2);
            pthread_mutex_lock(&dpc_m);
            LLAMA(D_DpcRoutine, MS void (*)(PVOID))(ctx);
            dpc_veces++;
            pthread_mutex_unlock(&dpc_m);
            nt_pon_irql(0);
        }
    }
    return NULL;
}
void dx_espera_dpc(void)
{
    NT_ESPERA("KeFlushQueuedDpcs (a que acabe el DPC de dxgkrnl)", NULL, 0);
    for (int i = 0; i < 2000 && dpc_pide; i++) usleep(500);
    pthread_mutex_lock(&dpc_m); pthread_mutex_unlock(&dpc_m);
    NT_ESPERA_FIN();
}

/* ---- lo que el driver nos llama (DxgkCb*) ---- */
/* El «DeviceHandle» que dxgkrnl da al driver: en Windows es un puntero a algo suyo, de dentro, sin documentar. Aquí,
 * dos páginas a ceros (vigiladas con «--vigila»: así se ve si un driver mira dentro, y en qué desplazamiento). */
static char asa_[0x2000] __attribute__((aligned(4096)));
static MS NTSTATUS cb_info(HANDLE h, struct info_aparato *i)
{
    memset(i, 0, sizeof *i);
    i->ctx = ctx; i->pdo_ = pdo; i->clave = es_completo ? clave_ap_u : clave_u; i->recursos = &recursos;
    i->memoria = maq->memoria ? (LONGLONG)maq->memoria : (LONGLONG)sysconf(_SC_PHYS_PAGES) * 4096; i->mas_alta = 0xFFFFFFFFFFull;
    wd_traza("dxgk: el driver pide sus datos (DxgkCbGetDeviceInformation)");
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_hijo(HANDLE h, struct hijo_estado *e)
{
    if (wd_charla >= 2) { const unsigned char *q = (const unsigned char *)e; wd_di("dxgk: DxgkCbIndicateChildStatus(asa %p, %p: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X)", h, (void *)e, q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7], q[8], q[9], q[10], q[11]); }
    wd_traza("dxgk: el driver avisa: hijo %u %s", e->uid, e->conectado ? "conectado" : "desconectado");
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_mapea(HANDLE h, FISICA f, ULONG n, BOOLEAN es_io, BOOLEAN a_usuario, int cache, PVOID *v)
{
    if (es_io) { *v = (PVOID)(uintptr_t)f; return STATUS_SUCCESS; }
    *v = maq->mapea(f, n);
    wd_traza("dxgk: DxgkCbMapMemory(%llX, %u) = %p", (unsigned long long)f, n, *v);
    return *v ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}
static MS NTSTATUS cb_desmapea(HANDLE h, PVOID v) { return STATUS_SUCCESS; }
static MS BOOLEAN cb_dpc(HANDLE h) { dpc_pide = 1; return 1; }
static MS NTSTATUS cb_conf_lee(HANDLE h, ULONG cual, PVOID b, ULONG despl, ULONG n, ULONG *leidos)
{
    if (wd_charla >= 2) wd_di("dxgk: DxgkCbReadDeviceSpace(asa %p, espacio %u, a %p, registro %Xh, %u octetos, leídos en %p)", h, cual, b, despl, n, (void *)leidos);
    *leidos = 0;
    if (cual != 0) return STATUS_NOT_SUPPORTED;       /* 0: la configuración PCI */
    if (maq->conf_lee(despl, b, n)) return STATUS_UNSUCCESSFUL;
    *leidos = n; return STATUS_SUCCESS;
}
static MS NTSTATUS cb_conf_pon(HANDLE h, ULONG cual, PVOID b, ULONG despl, ULONG n, ULONG *puestos)
{
    *puestos = 0;
    if (cual != 0) return STATUS_NOT_SUPPORTED;
    if (maq->conf_pon(despl, b, n)) return STATUS_UNSUCCESSFUL;
    *puestos = n; return STATUS_SUCCESS;
}
static MS NTSTATUS cb_sincroniza(HANDLE h, MS BOOLEAN (*rutina)(PVOID), PVOID c, ULONG msj, BOOLEAN *r)
{
    KIRQL a = nt_irql(); nt_pon_irql(5); pthread_mutex_lock(&int_m);
    BOOLEAN x = rutina(c);
    pthread_mutex_unlock(&int_m); nt_pon_irql(a);
    if (r) *r = x;
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_arranque(HANDLE h, struct pantalla_info *p)
{
    /* DxgkCbAcquirePostDisplayOwnership: la pantalla que dejó el firmware,
     * si es de esta tarjeta. Sin ella, ceros (el driver pone la suya). */
    memset(p, 0, sizeof *p);
    if (maq->arranque.ancho) {
        p->ancho = maq->arranque.ancho; p->alto = maq->arranque.alto; p->paso = maq->arranque.paso;
        p->formato = 22 /* X8R8G8B8 */; p->f = maq->arranque.f;
    }
    wd_traza("dxgk: el driver toma la pantalla del arranque (%ux%u)", p->ancho, p->alto);
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_arranque2(HANDLE h, struct pantalla_info *p, ULONG *marcas)
{ if (marcas) *marcas = 0; return cb_arranque(h, p); }
static MS NTSTATUS cb_vidpn(HANDLE vidpn, ULONG version, const void **i) { *i = &iface_vidpn; return STATUS_SUCCESS; }
/* ---- [W10] lo que el driver cuenta por DxgkCbNotifyInterrupt (desde su rutina de interrupción): las vallas ----
 * DXGKARGCB_NOTIFY_INTERRUPT_DATA: el tipo (4 octetos) y, en +8, lo de cada tipo. Lo que la tarjeta dice que ha acabado
 * de cada motor (el «nodo») va a SU valla, que solo sube: un número viejo que llegue tarde no la hace retroceder (se
 * cuenta). Las presentaciones de un driver «solo pantalla» que acaban más tarde (STATUS_PENDING) se cuentan en otra:
 * antes de mandar otra se espera a que acabe la anterior. Las vueltas de la pantalla (vsync), en otra. */
#define NODOS 8
static struct valla v_nodo[NODOS], v_pres, v_vsync;
static volatile unsigned long avisos_tipo[16], avisos_nodo_fuera, dma_fallos, pres_fallidas, pres_pendientes, pres_plazos;
static volatile uint32_t dma_fallo_valla; static volatile NTSTATUS dma_fallo_estado;
static uint64_t pres_espera;                            /* la presentación pendiente: hasta dónde tiene que llegar v_pres (0: ninguna) */
static const char *const tipo_nombre[16] = { "?", "DMA acabado", "DMA desalojado", "vuelta de pantalla", "DMA con fallo", "vuelta de pantalla (solo pantalla)",
    "progreso de una presentación", "vuelta con planos", "Miracast", "fallo de página", "vuelta con planos 2", "valla vigilada", "fallo de página de cola",
    "cambio de contextos", "valla vigilada periódica", "vuelta con planos 3" };
static MS void cb_avisa_int(HANDLE h, PVOID datos)
{
    if (!datos) return;
    const unsigned char *d = datos; uint32_t tipo, a, b, c;
    memcpy(&tipo, d, 4); memcpy(&a, d + 8, 4); memcpy(&b, d + 12, 4); memcpy(&c, d + 16, 4);
    unsigned long n = __atomic_add_fetch(&avisos_tipo[tipo < 16 ? tipo : 0], 1, __ATOMIC_RELAXED);
    if (n <= 3) wd_traza("dxgk: el driver avisa desde su interrupción: %s (tipo %u; %08X %08X %08X)", tipo_nombre[tipo < 16 ? tipo : 0], tipo, a, b, c);
    switch (tipo) {
    case 1:                                             /* DMA_COMPLETED: SubmissionFenceId, NodeOrdinal, EngineOrdinal */
        if (b < NODOS) valla_publica32(&v_nodo[b], a); else __atomic_add_fetch(&avisos_nodo_fuera, 1, __ATOMIC_RELAXED);
        break;
    case 2:                                             /* DMA_PREEMPTED: PreemptionFenceId, LastCompletedFenceId, NodeOrdinal */
        if (c < NODOS) valla_publica32(&v_nodo[c], b); else __atomic_add_fetch(&avisos_nodo_fuera, 1, __ATOMIC_RELAXED);
        break;
    case 4:                                             /* DMA_FAULTED: FaultedFenceId, Status, NodeOrdinal */
        __atomic_add_fetch(&dma_fallos, 1, __ATOMIC_RELAXED); dma_fallo_valla = a; dma_fallo_estado = (NTSTATUS)b;
        break;
    case 3: case 5:                                     /* CRTC_VSYNC, DISPLAYONLY_VSYNC */
        valla_avanza(&v_vsync);
        break;
    case 6:                                             /* DISPLAYONLY_PRESENT_PROGRESS: VidPnSourceId, ProgressId (0 acabada, 1 fallida) */
        if (a == 0) { if (b == 1) __atomic_add_fetch(&pres_fallidas, 1, __ATOMIC_RELAXED); valla_avanza(&v_pres); }
        break;
    }
}
/* las vallas y las esperas, en una frase (para el estado, StopDevice y el resumen) */
const char *dx_vallas(void)
{
    static char t[600]; size_t k = 0; unsigned long total = 0;
    for (int i = 0; i < 16; i++) total += avisos_tipo[i];
    k += (size_t)snprintf(t + k, sizeof t - k, "avisos del driver desde su interrupción: %lu", total);
    for (int i = 0, uno = 0; i < 16 && k < sizeof t; i++) if (avisos_tipo[i]) { k += (size_t)snprintf(t + k, sizeof t - k, "%s %s %lu", uno ? "," : " (", tipo_nombre[i], avisos_tipo[i]); uno = 1; }
    if (total && k < sizeof t) k += (size_t)snprintf(t + k, sizeof t - k, ")");
    for (int i = 0; i < NODOS && k < sizeof t; i++) if (v_nodo[i].subidas || v_nodo[i].retrocesos)
        k += (size_t)snprintf(t + k, sizeof t - k, "; valla del motor %d en %llu (%llu subidas, %llu retrocesos rechazados)", i, (unsigned long long)valla_valor(&v_nodo[i]), v_nodo[i].subidas, v_nodo[i].retrocesos);
    if (k < sizeof t && (pres_pendientes || v_pres.subidas))
        k += (size_t)snprintf(t + k, sizeof t - k, "; presentaciones que acaban después: %lu (avisos de acabada %llu, fallidas %lu, sin acabar en 1 s %lu)", pres_pendientes, v_pres.subidas, pres_fallidas, pres_plazos);
    if (k < sizeof t && dma_fallos) k += (size_t)snprintf(t + k, sizeof t - k, "; trabajos con fallo %lu (el último, valla %u: %08X)", dma_fallos, dma_fallo_valla, (unsigned)dma_fallo_estado);
    pthread_mutex_lock(&ob_m); struct es_cuentas e = es_cuentas; pthread_mutex_unlock(&ob_m);
    if (k < sizeof t) snprintf(t + k, sizeof t - k, "; esperas en objetos de Windows: %llu (avisos %llu, despertados %llu, despertados en balde %llu)", e.esperas, e.avisos, e.despertados, e.en_balde);
    return t;
}
static MS void cb_avisa_dpc(HANDLE h) { }
static MS BOOLEAN cb_esta(HANDLE h, PVOID req, ULONG fl) { return 1; }
static MS void cb_etw(PVOID guid, UCHAR tipo, USHORT n, PVOID d) { }
/* los «servicios» de dxgkrnl que pide un driver completo (DxgkCbQueryServices). Cada uno es una tabla: tamaño,
 * versión, contexto, dos funciones de contar (que no hacen nada) y las suyas */
struct operacion { USHORT tam; USHORT r_[3]; ULONG_PTR marca; BOOLEAN del_so, vencida; UCHAR r2[6]; LONGLONG plazo, empezo; };   /* DXGK_TIMED_OPERATION: 40 */
static MS void sv_cuenta(PVOID c) { }
/* las operaciones con plazo: el driver dice cuánto puede tardar algo y luego espera «dentro» de ese plazo */
static MS NTSTATUS op_empieza(struct operacion *o, const LONGLONG *plazo, BOOLEAN del_so)
{ o->del_so = del_so; o->vencida = 0; o->plazo = plazo ? (*plazo < 0 ? -*plazo : *plazo) : 0; o->empezo = (LONGLONG)nt_tiempo_100ns(); return STATUS_SUCCESS; }
static int op_vencida(struct operacion *o) { return o->plazo && (LONGLONG)nt_tiempo_100ns() - o->empezo > o->plazo; }
static MS NTSTATUS op_espera_un_rato(struct operacion *o, int modo, BOOLEAN alerta, const LONGLONG *rato)
{
    if (op_vencida(o)) { o->vencida = 1; return STATUS_TIMEOUT; }
    LONGLONG cien = rato ? (*rato < 0 ? -*rato : 0) : 0;
    struct timespec t = { cien / 10000000, (long)(cien % 10000000) * 100 }; nanosleep(&t, NULL);
    return STATUS_SUCCESS;
}
static MS NTSTATUS op_espera(struct operacion *o, PVOID objeto, int razon, int modo, BOOLEAN alerta, const LONGLONG *plazo)
{
    if (op_vencida(o)) { o->vencida = 1; return STATUS_TIMEOUT; }
    LONGLONG queda = o->plazo ? -(o->plazo - ((LONGLONG)nt_tiempo_100ns() - o->empezo)) : 0, p = plazo ? *plazo : 0;
    if (queda && (!plazo || (p < 0 && p < queda))) p = queda;
    NTSTATUS r = KeWaitForSingleObject(objeto, razon, modo, alerta, (plazo || queda) ? &p : NULL);
    if (r == STATUS_TIMEOUT && op_vencida(o)) o->vencida = 1;
    return r;
}
/* las tablas del firmware (ACPI, SMBIOS): todavía no se le pasan las de Hispa-64; se dice cuál pide */
static MS NTSTATUS fw_lista(PVOID c, ULONG proveedor, ULONG cabe, PVOID b, ULONG *hace_falta)
{ wd_di("dxgk: el driver pide la lista de tablas del firmware «%.4s»: sin hacer todavía (ninguna)", (const char *)&proveedor); if (hace_falta) *hace_falta = 0; return STATUS_SUCCESS; }
static MS NTSTATUS fw_lee(PVOID c, ULONG proveedor, ULONG tabla, ULONG cabe, PVOID b, ULONG *hace_falta)
{
    char p[5] = "", t[5] = ""; for (int i = 0; i < 4; i++) { p[i] = (char)(proveedor >> (24 - 8 * i)); t[i] = (char)(tabla >> (8 * i)); if (p[i] < 0x20) p[i] = '?'; if (t[i] < 0x20) t[i] = '?'; }
    wd_di("dxgk: el driver pide la tabla «%s» del firmware (%s): sin hacer todavía, se le dice que no está", t, p);
    if (hace_falta) *hace_falta = 0;
    return (NTSTATUS)0xC0000225;                                                        /* STATUS_NOT_FOUND */
}
static MS NTSTATUS cb_servicios(HANDLE h, ULONG cual, PVOID iface)
{
    unsigned char *o = iface; USHORT tam = 0; if (o) memcpy(&tam, o, 2);
    if (cual == 2 && o && tam >= 56) {
        PVOID f[5] = { (PVOID)sv_cuenta, (PVOID)sv_cuenta, (PVOID)op_empieza, (PVOID)op_espera_un_rato, (PVOID)op_espera }; USHORT v = 1;
        memcpy(o + 2, &v, 2); memset(o + 8, 0, 8); memcpy(o + 16, f, sizeof f);
        wd_traza("dxgk: el driver pide el servicio de operaciones con plazo: se le da"); return STATUS_SUCCESS;
    }
    if (cual == 5 && o && tam >= 48) {
        PVOID f[4] = { (PVOID)sv_cuenta, (PVOID)sv_cuenta, (PVOID)fw_lista, (PVOID)fw_lee }; USHORT v = 1;
        memcpy(o + 2, &v, 2); memset(o + 8, 0, 8); memcpy(o + 16, f, sizeof f);
        wd_traza("dxgk: el driver pide el servicio de las tablas del firmware: se le da (de momento, sin tablas)"); return STATUS_SUCCESS;
    }
    static const char *const n[] = { "AGP", "informes de depuración", "operaciones con plazo", "el bus de periféricos (SPB)", "la pantalla básica", "las tablas del firmware", "la pantalla indirecta" };
    wd_di("dxgk: el driver pide el servicio de %s (%u; su tabla mide %u): no lo hay todavía", cual < 7 ? n[cual] : "?", cual, tam); return STATUS_NOT_SUPPORTED;
}
/* DxgkCbEvalAcpiMethod: un método de ACPI de la tarjeta (uid FFFFFFFFh) o de una de sus salidas, por dxgkrnl. La
 * entrada es la de IOCTL_ACPI_EVAL_METHOD (la firma «AeiB/I/S/C», el nombre del método en 4 letras y sus argumentos;
 * o las de la ruta entera) y la salida va aparte: a ntacpi.c, como el pedido al bus. De una salida (otro uid) todavía
 * no se sabe cuál es su aparato de ACPI: se dice y se contesta «no está» */
static MS NTSTATUS cb_acpi(HANDLE h, ULONG uid, unsigned char *ent, ULONG nent, PVOID sal, ULONG nsal)
{
    char m[5] = "????"; uint32_t firma = 0;
    if (ent && nent >= 8) { memcpy(&firma, ent, 4); for (int i = 0; i < 4; i++) m[i] = ent[4 + i] >= 0x20 && ent[4 + i] < 0x7F ? (char)ent[4 + i] : '?'; }
    if (!ent || nent < 8) { wd_di("dxgk: el driver llama a un método de ACPI (DxgkCbEvalAcpiMethod) sin decir cuál (%u octetos)", nent); return STATUS_INVALID_PARAMETER; }
    if (uid != 0xFFFFFFFF) {
        wd_di("dxgk: el driver llama al método de ACPI «%s» de la salida %Xh (DxgkCbEvalAcpiMethod; pedido %08X, %u octetos): de las salidas todavía no, se le dice que no está", m, uid, firma, nent);
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    int ex = ent[3] == 'A' || ent[3] == 'D' || ent[3] == 'E' || ent[3] == 'F';
    ULONG_PTR puesto = 0;
    return nt_acpi_pedido(ex ? 0x32C018 : 0x32C004, ent, nent, sal, nsal, &puesto, "DxgkCbEvalAcpiMethod");
}
static MS NTSTATUS cb_bien(void) { return STATUS_SUCCESS; }
/* ¿está encendida tal «característica» de Windows? (la planificación de la GPU por hardware y otras de Windows de hoy): ninguna */
struct arg_rasgo { HANDLE h; ULONG cual; BOOLEAN encendida; };
static MS NTSTATUS cb_rasgo(struct arg_rasgo *a) { if (a) { wd_traza("dxgk: el driver pregunta si está encendida la característica n.º %u de Windows: no", a->cual); a->encendida = 0; } return STATUS_SUCCESS; }

/* La memoria que el driver pide por dxgkrnl (WDDM 2.4 en adelante; en Windows, además, queda puesta en el IOMMU):
 * DxgkCbAllocateContiguousMemory es MmAllocateContiguousMemory y DxgkCbAllocatePagesForMdl, MmAllocatePagesForMdlEx.
 * Aquí salen de la arena: memoria fija, seguida y con su dirección física (la que da MmGetPhysicalAddress). El «asa»
 * que se devuelve para soltarla es la propia memoria (o su MDL). Sin IOMMU: «ponerla en el IOMMU» es no hacer nada.
 * (Visto en el Asus GL553V: tras leer la ROM, el driver de NVIDIA pide dos trozos seguidos; sin ellos, C000009A.) */
struct arg_seguida { SIZE_T n; FISICA baja, alta, borde; ULONG cache; ULONG r_; HANDLE asa; PVOID memoria; };          /* DXGKARGCB_ALLOCATECONTIGUOUSMEMORY: 56 */
struct arg_mdl_pide { FISICA baja, alta, salta; SIZE_T n; ULONG cache, marcas; HANDLE asa; MDL *mdl; };               /* DXGKARGCB_ALLOCATEPAGESFORMDL: 56 */
struct arg_mdl_iommu { MDL *mdl; HANDLE asa; };                                                                       /* DXGKARGCB_MAPMDLTOIOMMU */
_Static_assert(sizeof(struct arg_seguida) == 56 && offsetof(struct arg_seguida, asa) == 40, "DXGKARGCB_ALLOCATECONTIGUOUSMEMORY");
_Static_assert(sizeof(struct arg_mdl_pide) == 56 && offsetof(struct arg_mdl_pide, asa) == 40, "DXGKARGCB_ALLOCATEPAGESFORMDL");
static unsigned mem_dichas; static uint64_t mem_seguida_total, mem_mdl_total; static unsigned mem_seguida_n, mem_mdl_n;
static MS NTSTATUS cb_seguida(HANDLE h, struct arg_seguida *a)
{
    if (!a) return STATUS_INVALID_PARAMETER;
    a->asa = NULL; a->memoria = NULL;
    if (!a->n) return STATUS_INVALID_PARAMETER;
    SIZE_T n = (a->n + 0xFFF) & ~(SIZE_T)0xFFF;
    unsigned char *p = nt_mem_seguida(n, a->baja, a->alta);
    if (mem_dichas < 24 || !p) {
        mem_dichas++;
        wd_di("dxgk: el driver pide %llu octetos de memoria seguida (DxgkCbAllocateContiguousMemory; física entre %llXh y %llXh, sin cruzar %llXh, caché %u): %s%llXh",
              (unsigned long long)a->n, (unsigned long long)a->baja, (unsigned long long)a->alta, (unsigned long long)a->borde, a->cache,
              p ? "se le da, en la física " : "NO HAY: ", p ? (unsigned long long)maq->fisica(p) : 0ull);
    }
    if (!p) return STATUS_NO_MEMORY;
    memset(p, 0, n);
    mem_seguida_total += n; mem_seguida_n++;
    a->asa = p; a->memoria = p;
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_seguida_suelta(HANDLE h, HANDLE *a)
{
    if (!a || !*a) return STATUS_INVALID_PARAMETER;
    if (wd_charla >= 2) wd_di("dxgk: el driver suelta memoria seguida (DxgkCbFreeContiguousMemory, %p)", *a);
    nt_mem_seguida_suelta(*a);
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_mdl_pide(HANDLE h, struct arg_mdl_pide *a)
{
    if (!a) return STATUS_INVALID_PARAMETER;
    a->asa = NULL; a->mdl = NULL;
    MDL *m = a->n ? nt_mdl_pide(a->baja, a->alta, a->n) : NULL;
    if (mem_dichas < 24 || !m) {
        mem_dichas++;
        wd_di("dxgk: el driver pide %llu octetos en páginas con su lista (DxgkCbAllocatePagesForMdl; física entre %llXh y %llXh, marcas %Xh): %s",
              (unsigned long long)a->n, (unsigned long long)a->baja, (unsigned long long)a->alta, a->marcas, m ? "se le dan" : "NO HAY");
    }
    if (!m) return STATUS_NO_MEMORY;
    mem_mdl_total += m->ByteCount; mem_mdl_n++;
    a->asa = m; a->mdl = m;
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_mdl_suelta(HANDLE h, HANDLE *a)
{
    if (!a || !*a) return STATUS_INVALID_PARAMETER;
    if (wd_charla >= 2 || mem_dichas < 24) { mem_dichas++; wd_di("dxgk: el driver devuelve las páginas de una lista (DxgkCbFreePagesFromMdl, %u octetos)", ((MDL *)*a)->ByteCount); }
    nt_mdl_suelta(*a);
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_mdl_iommu(HANDLE h, struct arg_mdl_iommu *a)
{
    if (!a || !a->mdl) return STATUS_INVALID_PARAMETER;
    static int dicho; if (!dicho++) wd_di("dxgk: el driver pide poner una lista de páginas en el IOMMU (DxgkCbMapMdlToIoMmu): aquí no lo hay; las direcciones de la tarjeta son las físicas");
    a->asa = a->mdl;
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_mdl_iommu_quita(HANDLE h, HANDLE *a) { return STATUS_SUCCESS; }
/* DxgkCbReportDiagnostic: el driver manda un informe para el diagnóstico de Windows; no hay quien lo guarde: «recibido» */
static MS NTSTATUS cb_informe(HANDLE h, ULONG *cabecera)
{
    static int veces; if (veces++ < 3) wd_di("dxgk: el driver manda un informe de diagnóstico (DxgkCbReportDiagnostic, de la clase %u): no hay quien lo guarde; se le da por recibido", cabecera ? cabecera[0] : 0);
    return STATUS_SUCCESS;
}
/* cuánta memoria ha pedido el driver por dxgkrnl, para el resumen */
void dx_memoria_resumen(void)
{
    if (mem_seguida_n || mem_mdl_n)
        wd_di("dxgk: memoria pedida por el driver a dxgkrnl: %u trozos seguidos (%llu KB) y %u listas de páginas (%llu KB)", mem_seguida_n,
              (unsigned long long)(mem_seguida_total >> 10), mem_mdl_n, (unsigned long long)(mem_mdl_total >> 10));
}
/* (wddmd --prueba) otro hilo «con el IRQL en 2» un rato: mientras, nadie más puede subir a 2 (un solo procesador) */
static volatile int pr_dentro;
static void *pr_hilo_alto(void *x)
{
    nt_hilo_prepara();
    nt_pon_irql(2); pr_dentro = 1; usleep(60000); pr_dentro = 2; nt_pon_irql(0);
    return NULL;
}
/* (wddmd --prueba) un hilo que espera un suceso sin plazo: para ver que «dónde está cada hilo» lo dice */
static KEVENT pr_suceso; static struct nt_hilo_dato *pr_dato;
static void *pr_hilo_espera(void *x)
{
    nt_hilo_prepara(); nt_hilo_clase("el de la prueba, que espera un suceso"); pr_dato = nt_yo;
    KeWaitForSingleObject(&pr_suceso, 0, 0, 0, NULL);
    return NULL;
}
/* (wddmd --prueba) lo de arriba, sin driver: con una arena de mentira de física conocida */
static FISICA pr_fisica(const void *v) { return 0x19C00000ull + (FISICA)((const unsigned char *)v - maq->arena); }
int dx_prueba(void)
{
    static struct maquina m; size_t tam = 8u << 20; int mal = 0;
    m.arena = aligned_alloc(4096, tam); if (!m.arena) return 1;
    memset(m.arena, 0xEE, tam); m.arena_n = tam; m.trozo_seguido = tam; m.fisica = pr_fisica; m.nombre = "de prueba"; maq = &m;
#define MIRA(c, t) do { if (c) wd_di("  bien: %s", t); else { wd_di("  MAL: %s", t); mal++; } } while (0)
    struct arg_seguida a = { .n = 0x12345, .alta = 0xFFFFFFFFull, .cache = 1 };
    NTSTATUS r = cb_seguida(asa_, &a); unsigned char *p = a.memoria;
    MIRA(r == STATUS_SUCCESS && p && a.asa == p && !((uintptr_t)p & 0xFFF) && p >= m.arena && p + 0x13000 <= m.arena + tam && p[0] == 0 && p[0x12FFF] == 0 && MmGetPhysicalAddress(p) == 0x19C00000ull + (FISICA)(p - m.arena),
         "DxgkCbAllocateContiguousMemory: memoria de la arena, en páginas enteras, a ceros y con su dirección física");
    struct arg_seguida b = { .n = 4096, .alta = 0xFFFFFFFFull }; r = cb_seguida(asa_, &b);
    MIRA(r == STATUS_SUCCESS && b.memoria && b.memoria != a.memoria, "DxgkCbAllocateContiguousMemory: un segundo trozo, distinto");
    struct arg_seguida c = { .n = 4096, .alta = 0xFFFFFFull }; r = cb_seguida(asa_, &c);
    MIRA(r == STATUS_NO_MEMORY && !c.memoria && !c.asa, "DxgkCbAllocateContiguousMemory: por debajo de 16 MB no hay (la arena está más arriba): se le dice que no hay memoria");
    struct arg_seguida d = { .n = 64u << 20 }; r = cb_seguida(asa_, &d);
    MIRA(r == STATUS_NO_MEMORY && !d.memoria, "DxgkCbAllocateContiguousMemory: más de lo que queda: que no hay memoria");
    size_t usado = ar_usado();
    struct arg_mdl_pide e = { .alta = 0xFFFFFFFFull, .n = 3 * 4096 + 1 }; r = cb_mdl_pide(asa_, &e);
    MIRA(r == STATUS_SUCCESS && e.mdl && e.asa == e.mdl && e.mdl->ByteCount == 4 * 4096 && ((uint64_t *)(e.mdl + 1))[1] == ((uint64_t *)(e.mdl + 1))[0] + 1 && ((uint64_t *)(e.mdl + 1))[0] >= 0x19C00,
         "DxgkCbAllocatePagesForMdl: 4 páginas con su lista de marcos físicos");
    struct arg_mdl_iommu f = { .mdl = e.mdl }; r = cb_mdl_iommu(asa_, &f);
    MIRA(r == STATUS_SUCCESS && f.asa, "DxgkCbMapMdlToIoMmu: sin IOMMU, bien sin hacer nada");
    HANDLE q = e.asa; r = cb_mdl_suelta(asa_, &q); NTSTATUS r3 = cb_mdl_suelta(asa_, &q);
    size_t queda = ar_usado(); ar_suelta(e.mdl);
    MIRA(r == STATUS_SUCCESS && r3 == STATUS_SUCCESS && queda > usado && queda < usado + 4096 && ar_usado() == usado,
         "DxgkCbFreePagesFromMdl: las páginas, devueltas a la arena (dos veces no hace daño); la lista es de la arena y la suelta el driver (ExFreePool)");
    q = a.asa; r = cb_seguida_suelta(asa_, &q); q = b.asa; NTSTATUS r2 = cb_seguida_suelta(asa_, &q);
    MIRA(r == STATUS_SUCCESS && r2 == STATUS_SUCCESS && ar_usado() == 0, "DxgkCbFreeContiguousMemory: devuelta, y la arena queda vacía");
    {   /* un solo procesador: con otro hilo a IRQL 2, subir a 2 espera a que baje */
        pthread_t t; pthread_create(&t, NULL, pr_hilo_alto, NULL);
        while (!pr_dentro) usleep(500);
        nt_pon_irql(2); int visto = pr_dentro; nt_pon_irql(5); nt_pon_irql(2); nt_pon_irql(0); nt_pon_irql(0);
        pthread_join(t, NULL);
        MIRA(visto == 2 && nt_irql() == 0, "un solo procesador: mientras un hilo está con el IRQL en 2, otro que sube a 2 espera a que baje");
    }
    {   /* [W3] en marcha sin driver que conteste: 2 s, sin tropezar; y la frase de las interrupciones */
        char linea[200] = "x"; int n = dx_estado(linea, sizeof linea, 0);
        int veces = wd_completo_sigue("una tarjeta de prueba", 2);
        MIRA(n == 0 && veces == 0 && strstr(int_dice(), "sin avisos de verdad"), "en marcha: si el driver no dice el estado de la tarjeta, se dice que no lo dice (y sin interrupciones por mensaje, que se sondea)");

    }
    {   /* si un paso no acaba: dónde está cada hilo */
        MS void (*inicia)(KEVENT *, int, BOOLEAN) = nt_busca("ntoskrnl.exe", "KeInitializeEvent");
        if (inicia) inicia(&pr_suceso, T_AVISO, 0);
        pthread_t t; pthread_create(&t, NULL, pr_hilo_espera, NULL);
        for (int k = 0; k < 400 && !(pr_dato && pr_dato->espera); k++) usleep(500);
        int espera = pr_dato && pr_dato->espera && pr_dato->espera_que == (PVOID)&pr_suceso && pr_dato->espera_sin_plazo;
        nt_hilos_dice();
        KeSetEvent(&pr_suceso, 0, 0); pthread_join(t, NULL);
        MIRA(espera && pr_dato && !pr_dato->espera, "si un paso no acaba: de cada hilo se sabe a qué espera (un suceso, sin plazo) y deja de esperar cuando llega");
    }
    {   /* la lista de módulos (la información de la clase 11): primero sin sitio, luego con lo que hace falta */
        MS NTSTATUS (*pide)(int, unsigned char *, ULONG, ULONG *) = nt_busca("ntoskrnl.exe", "ZwQuerySystemInformation");
        static unsigned char imagen[4096]; nt_imagen(imagen, sizeof imagen);
        ULONG hace = 0; NTSTATUS r1 = pide ? pide(11, NULL, 0, &hace) : -1;
        unsigned char *b = calloc(1, hace + 16); if (b) memset(b + hace, 0xEE, 16);
        ULONG hace2 = 0; NTSTATUS r4 = pide && b ? pide(11, b, hace, &hace2) : -1;
        uint32_t cuantos = 0; if (b && hace >= 8) memcpy(&cuantos, b, 4);
        int bien = r1 == (NTSTATUS)0xC0000004 && hace == 8 + cuantos * 296 && cuantos >= 3 && r4 == STATUS_SUCCESS && hace2 == hace && b[hace] == 0xEE;
        if (bien) {
            const unsigned char *e = b + 8; uint64_t base; uint32_t tam; uint16_t nom; memcpy(&base, e + 16, 8); memcpy(&tam, e + 24, 4); memcpy(&nom, e + 38, 2);
            bien = base && tam && !strcmp((const char *)e + 40 + nom, "ntoskrnl.exe") && *(volatile unsigned char *)(uintptr_t)base == 0;
            e = b + 8 + (cuantos - 1) * 296; memcpy(&base, e + 16, 8); memcpy(&tam, e + 24, 4);
            bien = bien && (cuantos == 3 || (base == (uint64_t)(uintptr_t)imagen && tam == sizeof imagen));
        }
        MIRA(bien, "la lista de módulos (NtQuerySystemInformation, clase 11): sin sitio dice cuánto hace falta; luego, el núcleo (ntoskrnl.exe, que se puede leer) y lo demás, de 296 en 296");
        free(b); nt_imagen(NULL, 0);
    }
    {   /* [W10] lo que el driver avisa desde su interrupción: a las vallas, sin dejarlas retroceder */
        unsigned char d[64]; uint32_t v;
        #define AVISA(tipo_, a_, b_, c_) do { memset(d, 0, sizeof d); v = (tipo_); memcpy(d, &v, 4); v = (a_); memcpy(d + 8, &v, 4); v = (b_); memcpy(d + 12, &v, 4); v = (c_); memcpy(d + 16, &v, 4); cb_avisa_int(asa_, d); } while (0)
        for (int i = 0; i < NODOS; i++) valla_limpia(&v_nodo[i]);
        valla_limpia(&v_pres); valla_limpia(&v_vsync); memset((void *)avisos_tipo, 0, sizeof avisos_tipo); avisos_nodo_fuera = 0;
        AVISA(1, 100, 0, 0); AVISA(1, 101, 0, 0); AVISA(1, 103, 0, 0); AVISA(1, 102, 0, 0);     /* el 102 llega tarde */
        AVISA(2, 110, 104, 0);                                                                    /* desalojado: lo acabado, 104 */
        AVISA(1, 7, 1, 0); AVISA(1, 5, 1, 0);                                                   /* el motor 1, con un retroceso */
        AVISA(1, 1, 9, 0);                                                                        /* un motor que no hay */
        AVISA(6, 0, 0, 0); AVISA(6, 0, 1, 0); AVISA(3, 0, 0, 0);
        #undef AVISA
        MIRA(valla_valor(&v_nodo[0]) == 104 && v_nodo[0].retrocesos == 1 && valla_valor(&v_nodo[1]) == 7 && v_nodo[1].retrocesos == 1 && avisos_nodo_fuera == 1
             && valla_valor(&v_pres) == 2 && pres_fallidas == 1 && valla_valor(&v_vsync) == 1 && strstr(dx_vallas(), "valla del motor 0 en 104 (4 subidas, 1 retrocesos rechazados)"),
             "DxgkCbNotifyInterrupt: lo acabado de cada motor, a su valla (100, 101, 103, 102 tarde, 104 al desalojar: queda en 104 y un retroceso); presentaciones y vueltas de pantalla, contadas");
        if (wd_charla) wd_di("    %s", dx_vallas());
        for (int i = 0; i < NODOS; i++) valla_limpia(&v_nodo[i]);
        valla_limpia(&v_pres); valla_limpia(&v_vsync); memset((void *)avisos_tipo, 0, sizeof avisos_tipo); avisos_nodo_fuera = 0; pres_fallidas = 0;
    }
#undef MIRA
    mem_dichas = 0; mem_seguida_total = mem_mdl_total = 0; mem_seguida_n = mem_mdl_n = 0;
    free(m.arena); maq = NULL;
    return mal;
}

/* Lo demás de la tabla: cada hueco, un tropiezo con su número, para saber
 * cuál pide un driver nuevo. */
static const char *const cb_nombre[] = { "EvalAcpiMethod", "GetDeviceInformation", "IndicateChildStatus", "MapMemory", "QueueDpc", "QueryServices",
    "ReadDeviceSpace", "SynchronizeExecution", "UnmapMemory", "WriteDeviceSpace", "IsDevicePresent", "GetHandleData", "GetHandleParent",
    "EnumHandleChildren", "NotifyInterrupt", "NotifyDpc", "QueryVidPnInterface", "QueryMonitorInterface", "GetCaptureAddress", "LogEtwEvent",
    "ExcludeAdapterAccess", "CreateContextAllocation", "DestroyContextAllocation", "SetPowerComponentActive", "SetPowerComponentIdle",
    "AcquirePostDisplayOwnership", "PowerRuntimeControlRequest", "SetPowerComponentLatency", "SetPowerComponentResiliency",
    "CompleteFStateTransition", "CompletePStateTransition", "MapContextAllocation", "UpdateContextAllocation", "ReserveGpuVirtualAddressRange",
    "AcquireHandleData", "ReleaseHandleData", "HardwareContentProtectionTeardown", "MultiPlaneOverlayDisabled", "MitigatedRangeUpdate",
    "InvalidateHwContext", "IndicateConnectorChange", "UnblockUEFIFrameBufferRanges", "AcquirePostDisplayOwnership2", "SetProtectedSessionStatus",
    "AllocateContiguousMemory", "FreeContiguousMemory", "AllocatePagesForMdl", "FreePagesFromMdl", "PinFrameBufferForSave", "UnpinFrameBufferForSave",
    "MapFrameBufferPointer", "UnmapFrameBufferPointer", "MapMdlToIoMmu", "UnmapMdlFromIoMmu", "ReportDiagnostic", "SignalEvent", "IsFeatureEnabled",
    "SaveMemoryForHotUpdate", "NotifyCursorSupportChange", "QueryFeatureSupport" };
static unsigned hueco_veces[72];
static NTSTATUS hueco(int n)
{
    if (n >= 0 && n < 72 && hueco_veces[n]++ < 3)
        wd_di("dxgk: el driver llama a DxgkCb%s (la n.º %d de dxgkrnl), sin hacer: se le dice que no", n < (int)(sizeof cb_nombre / sizeof cb_nombre[0]) ? cb_nombre[n] : "?", n);
    return STATUS_NOT_SUPPORTED;
}
#define H(a, b) static MS NTSTATUS hueco_##a##b(void) { return hueco(a * 8 + b); }
#define H8(a) H(a, 0) H(a, 1) H(a, 2) H(a, 3) H(a, 4) H(a, 5) H(a, 6) H(a, 7)
H8(0) H8(1) H8(2) H8(3) H8(4) H8(5) H8(6) H8(7) H8(8)
#undef H
#define H(a, b) (PVOID)hueco_##a##b,
static const PVOID huecos[72] = { H8(0) H8(1) H8(2) H8(3) H8(4) H8(5) H8(6) H8(7) H8(8) };

/* (en su propia página: con «--vigila» se ve cómo la lee el driver) */
static struct { ULONG tam, version; HANDLE asa; PVOID f[72]; char relleno[0x1000 - 16 - 72 * 8]; } nucleo __attribute__((aligned(4096)));
static void prepara_interfaz(ULONG version)
{
    for (int i = 0; i < 72; i++) nucleo.f[i] = huecos[i];
    nucleo.f[0] = cb_acpi;      nucleo.f[1] = cb_info;     nucleo.f[2] = cb_hijo;      nucleo.f[3] = cb_mapea;
    nucleo.f[4] = cb_dpc;       nucleo.f[5] = cb_servicios; nucleo.f[6] = cb_conf_lee;  nucleo.f[7] = cb_sincroniza;
    nucleo.f[8] = cb_desmapea;  nucleo.f[9] = cb_conf_pon; nucleo.f[10] = cb_esta;
    nucleo.f[14] = cb_avisa_int; nucleo.f[15] = cb_avisa_dpc; nucleo.f[16] = cb_vidpn;
    nucleo.f[19] = cb_etw;      nucleo.f[25] = cb_arranque;
    nucleo.f[42] = cb_arranque2; nucleo.f[56] = cb_rasgo;
    nucleo.f[44] = cb_seguida;  nucleo.f[45] = cb_seguida_suelta; nucleo.f[46] = cb_mdl_pide; nucleo.f[47] = cb_mdl_suelta;
    nucleo.f[52] = cb_mdl_iommu; nucleo.f[53] = cb_mdl_iommu_quita; nucleo.f[54] = cb_informe;
    nucleo.f[23] = cb_bien;     nucleo.f[24] = cb_bien;     nucleo.f[27] = cb_bien;     nucleo.f[28] = cb_bien;   /* la energía por componentes: «vale» */
    /* cuánta tabla se enseña, según la versión de la interfaz del driver */
    int n = version < 0x300E ? 21 : version < 0x4002 ? 30 : version < 0x5023 ? 31 : version < 0x6003 ? 37 : version < 0x700A ? 39 :
            version < 0x8001 ? 40 : version < 0x9006 ? 43 : version < 0xA00B ? 44 : version < 0xB004 ? 55 : version < 0xC004 ? 56 : version < 0xD001 ? 58 : 72;
    nucleo.tam = (ULONG)(16 + 8 * n); nucleo.version = version; nucleo.asa = asa_;
}

/* ---- el arranque: lo que el driver pide por \Device\DxgKrnl ---- */
static MS NTSTATUS inicia_dod(PVOID objeto, UNICODE_STRING *clave, struct inicio_dod *d)
{
    memcpy(&dd, d, sizeof dd); dd_puesto = 1;
    int n = 0; for (int i = 0; i < D_CUANTAS; i++) n += dd.f[i] != NULL;
    wd_di("el driver se apunta como «solo pantalla»: interfaz %Xh, %d funciones", dd.Version, n);
    return STATUS_SUCCESS;
}
/* un driver completo (con 3D): su tabla es mucho mayor (DRIVER_INITIALIZATION_DATA); las 17 primeras funciones son
 * las mismas que las del de solo pantalla (de AddDevice a QueryAdapterInfo), y son las que hacen falta para arrancarlo */
static PVOID dc[72]; ULONG dx_version;
static MS NTSTATUS inicia_completo(PVOID objeto, UNICODE_STRING *clave, ULONG *d)
{
    if (!d) return STATUS_INVALID_PARAMETER;
    ULONG v = d[0];
    static const struct { ULONG v; const char *n; } vs[] = { { 0x1052, "Vista" }, { 0x2005, "Windows 7" }, { 0x300E, "Windows 8" }, { 0x4002, "WDDM 1.3" },
        { 0x5023, "WDDM 2.0" }, { 0x6003, "WDDM 2.1" }, { 0x700A, "WDDM 2.2" }, { 0x8001, "WDDM 2.3" }, { 0x9006, "WDDM 2.4" }, { 0xA00B, "WDDM 2.5" },
        { 0xB004, "WDDM 2.6" }, { 0xC004, "WDDM 2.7" }, { 0xD001, "WDDM 2.8" }, { 0xE003, "WDDM 2.9" }, { 0xF003, "WDDM 3.0" }, { 0x10004, "WDDM 3.1" }, { 0x11007, "WDDM 3.2" } };
    const char *nom = "?"; for (size_t i = 0; i < sizeof vs / sizeof vs[0]; i++) if (vs[i].v <= v) nom = vs[i].n;
    /* Decimos ser Windows 10 22H2, cuyo dxgkrnl llega a WDDM 2.7. Un driver hecho para una interfaz más nueva vale
     * igual (el mismo .sys sirve para Windows 10 y 11: Windows usa de su tabla lo que conoce, y el driver mira qué
     * versión le damos nosotros al arrancarlo): se le atiende como WDDM 2.7. (Visto: decirle «esa versión no» no le
     * hace probar con otra: se da por vencido.) */
    es_completo = 1; dx_version = v > 0xC004 ? 0xC004 : v;
    memset(&dd, 0, sizeof dd); dd.Version = dx_version; memcpy(dd.f, d + 2, 17 * 8); dd_puesto = 1;
    memcpy(dc, d + 2, 70 * 8);
    int n = 0; for (int i = 0; i < 70; i++) n += dc[i] != NULL;
    wd_di("el driver se apunta como driver COMPLETO (con 3D): su interfaz es la %Xh (%s)%s; de sus 70 primeras funciones da %d", v, nom, v > 0xC004 ? ", se le atiende como WDDM 2.7" : "", n);
    return STATUS_SUCCESS;
}
NTSTATUS dx_control(ULONG codigo, PVOID sal, ULONG cabe, ULONG_PTR *puesto)
{
    /* Lo que manda la biblioteca que el driver lleva dentro (displib): pide
     * la función con la que apuntarse. Los códigos se han visto por caja
     * negra (lo que el driver manda al arrancar): 230043h el de solo
     * pantalla (viogpudo); 230047h (nvlddmkm 582.78) y 23003Fh (el de
     * siempre), el driver completo. */
    PVOID f = NULL;
    if (codigo == 0x23003F || codigo == 0x230047) f = (PVOID)inicia_completo;
    else if (codigo == 0x230043) f = (PVOID)inicia_dod;
    wd_traza("dxgk: el driver manda el pedido %Xh a \\Device\\DxgKrnl (sitio para %u octetos)%s", codigo, cabe, f ? "" : ": NO SE CONOCE");
    if (!f) { wd_di("dxgk: pedido %Xh a \\Device\\DxgKrnl que no se conoce", codigo); return STATUS_NOT_SUPPORTED; }
    if (!sal) return STATUS_INVALID_PARAMETER;
    memcpy(sal, &f, 8); *puesto = 8;
    return STATUS_SUCCESS;
}

static void recursos_prepara(void)
{
    memset(&recursos, 0, sizeof recursos);
    recursos.Count = 1; recursos.InterfaceType = 5; recursos.Version = 1; recursos.Revision = 1;
    int n = 0;
    for (int i = 0; i < maq->nbar && n < 6; i++) {
        if (!maq->bar[i].n) continue;
        RECURSO *r = &recursos.r[n++];
        r->Type = maq->bar[i].es_io ? REC_PUERTO : REC_MEMORIA; r->ShareDisposition = 1;
        r->Flags = maq->bar[i].es_io ? 1 : 0;
        r->u.Memory.Start = maq->bar[i].f; r->u.Memory.Length = (ULONG)maq->bar[i].n;
    }
    int mensajes = int_prepara();
    if (mensajes) {
        /* por mensaje (MSI o MSI-X): una interrupción por cada mensaje, «de flanco» y «por mensaje», para él solo */
        for (int k = 0; k < mensajes && n < 8; k++) {
            RECURSO *r = &recursos.r[n++];
            r->Type = REC_INTERRUPCION; r->ShareDisposition = 1; r->Flags = 1 | 2;         /* LATCHED | MESSAGE */
            r->u.Interrupt.Level = 9; r->u.Interrupt.Vector = 0x51 + (ULONG)k; r->u.Interrupt.Affinity = 1;
        }
        wd_di("dxgk: las interrupciones de la tarjeta llegan de verdad: por mensaje (%s, %d mensaje%s), puestas y recibidas por el núcleo", int_modo == 2 ? "MSI-X" : "MSI", mensajes, mensajes == 1 ? "" : "s");
    } else {
        RECURSO *r = &recursos.r[n++];                   /* una interrupción de línea (no MSI): se sondea */
        r->Type = REC_INTERRUPCION; r->ShareDisposition = 3; r->Flags = 0;
        r->u.Interrupt.Level = 11; r->u.Interrupt.Vector = 11; r->u.Interrupt.Affinity = 1;
        if (maq && maq->ints && !dx_sin_msi) wd_di("dxgk: la tarjeta no tiene interrupciones por mensaje (ni MSI ni MSI-X): se llama a la rutina del driver cada milisegundo");
    }
    recursos.N = (ULONG)n;
}

int dx_arranca(struct imagen *im, const char *servicio)
{
    char t[200]; snprintf(t, sizeof t, "\\Registry\\Machine\\System\\CurrentControlSet\\Services\\%s", servicio);
    size_t k; for (k = 0; t[k] && k < 199; k++) clave_w[k] = (WCHAR)(unsigned char)t[k];
    clave_u.Buffer = clave_w; clave_u.Length = (USHORT)(k * 2); clave_u.MaximumLength = (USHORT)(k * 2 + 2);
    /* un DRIVER_OBJECT y un aparato (el del bus, que en Windows hace pci.sys) con su forma pública: tipo, tamaño, dónde
     * está cargado el driver, su nombre, su extensión */
    objeto_driver[0] = 4; objeto_driver[2] = 0x50; objeto_driver[3] = 0x01;
    PVOID e = extension; memcpy(objeto_driver + 0x30, &e, 8); PVOID o = objeto_driver; memcpy(extension, &o, 8);
    static char seccion[0x1000] __attribute__((aligned(4096))), pdo_ext[0x100]; static WCHAR nombre_w[80], base_w[] = { '\\','R','E','G','I','S','T','R','Y','\\','M','A','C','H','I','N','E','\\','H','A','R','D','W','A','R','E','\\','D','E','S','C','R','I','P','T','I','O','N','\\','S','Y','S','T','E','M',0 };
    static UNICODE_STRING base_u;
    PVOID p8 = im->base; uint32_t t32 = (uint32_t)im->tam; memcpy(objeto_driver + 0x18, &p8, 8); memcpy(objeto_driver + 0x20, &t32, 4);
    memcpy(seccion + 0x30, &p8, 8); memcpy(seccion + 0x40, &t32, 4); p8 = seccion; memcpy(objeto_driver + 0x28, &p8, 8);
    char nd[80]; snprintf(nd, sizeof nd, "\\Driver\\%s", servicio); size_t nn = 0; for (; nd[nn] && nn < 79; nn++) nombre_w[nn] = (WCHAR)(unsigned char)nd[nn];
    UNICODE_STRING un = { (USHORT)(nn * 2), (USHORT)(nn * 2 + 2), 0, nombre_w }; memcpy(objeto_driver + 0x38, &un, 16);
    base_u.Buffer = base_w; base_u.Length = (USHORT)(sizeof base_w - 2); base_u.MaximumLength = (USHORT)sizeof base_w; p8 = &base_u; memcpy(objeto_driver + 0x48, &p8, 8);
    memcpy(extension + 0x18, &clave_u, 16);                                              /* ServiceKeyName (vale el nombre entero) */
    pdo[0] = 3; pdo[2] = 0x50; pdo[3] = 0x01;
    bus_driver[0] = 4; bus_driver[2] = 0x50; bus_driver[3] = 0x01; p8 = bus_driver; memcpy(pdo + 8, &p8, 8);
    uint32_t marcas = 0x1000 | 0x2000; memcpy(pdo + 0x30, &marcas, 4); pdo[0x4C] = 2; p8 = pdo_ext; memcpy(pdo + 0x138, &p8, 8);
    /* y encima, el aparato «de función» (el que en Windows pone dxgkrnl para esta tarjeta): lo que se le manda baja al del bus */
    static char fdo_ext[0x100];
    dx_fdo[0] = 3; dx_fdo[2] = 0x50; dx_fdo[3] = 0x01; dxg_driver[0] = 4; dxg_driver[2] = 0x50; dxg_driver[3] = 0x01;
    p8 = dxg_driver; memcpy(dx_fdo + 8, &p8, 8); dx_fdo[0x4C] = 3; p8 = fdo_ext; memcpy(dx_fdo + 0x138, &p8, 8); marcas = 0x2000; memcpy(dx_fdo + 0x30, &marcas, 4);
    p8 = dx_fdo; memcpy(pdo + 0x18, &p8, 8);
    /* el registro: el del servicio y el del aparato (su clave «de programas», la que da DxgkCbGetDeviceInformation) */
    if (!reg_driver) reg_prepara(servicio);
    { const char *r = reg_ruta(reg_driver); size_t q = 0; for (; r[q] && q < 299; q++) clave_ap_w[q] = (WCHAR)(unsigned char)r[q];
      clave_ap_u.Buffer = clave_ap_w; clave_ap_u.Length = (USHORT)(q * 2); clave_ap_u.MaximumLength = (USHORT)(q * 2 + 2); }
    recursos_prepara();

    nt_vigila(asa_, 0x2000, "lo que hay detrás del DeviceHandle de dxgkrnl (sin documentar)");
    nt_vigila(objeto_driver, 0x1000, "el objeto del driver (DRIVER_OBJECT)"); nt_vigila(extension, 0x1000, "la extensión del driver (DRIVER_EXTENSION)");
    nt_vigila(seccion, 0x1000, "la ficha de carga del driver (DriverSection)"); nt_vigila(pdo, 0x1000, "el aparato del bus (el PDO)");
    nt_vigila(dx_fdo, 0x1000, "el aparato de función (el FDO)"); nt_vigila(dx_bus_driver, 0x1000, "el driver del bus"); nt_vigila(dx_dxg_driver, 0x1000, "el driver dxgkrnl");
    wd_di("paso 1: DriverEntry");
    NTSTATUS r = ((MS NTSTATUS (*)(PVOID, UNICODE_STRING *))im->entrada)(objeto_driver, &clave_u);
    dx_entrada = r;
    if (es_completo && NT_BIEN(r)) { wd_di("DriverEntry: bien (%08X)", (unsigned)r); return 1; }
    if (!NT_BIEN(r) || !dd_puesto) {
        snprintf(dx_resumen, sizeof dx_resumen, "DriverEntry: mal (%08X)%s", (unsigned)r, dd_puesto ? "" : "; el driver no ha llegado a apuntarse en dxgkrnl");
        wd_di("DriverEntry: %08X%s", (unsigned)r, dd_puesto ? "" : "; el driver no se ha apuntado");
        return -1;
    }
    wd_di("paso 2: AddDevice");
    r = LLAMA(D_AddDevice, f_pp)(pdo, &ctx);
    if (!NT_BIEN(r) || !ctx) { snprintf(dx_resumen, sizeof dx_resumen, "AddDevice: mal (%08X)", (unsigned)r); wd_di("AddDevice: %08X", (unsigned)r); return -1; }

    vigila = 1; pthread_create(&vigia_t, NULL, vigia, NULL);
    prepara_interfaz(dd.Version);
    struct inicio_info ii; memset(&ii, 0, sizeof ii);
    ii.guid.Data1 = 0x48495350; ii.guid.Data2 = 0x4136; ii.guid.Data3 = 0x3634; ii.luid.LowPart = 0x1001;
    wd_di("paso 3: StartDevice");
    r = LLAMA(D_StartDevice, MS NTSTATUS (*)(PVOID, PVOID, PVOID, ULONG *, ULONG *))(ctx, &ii, &nucleo, &n_fuentes, &n_hijos);
    if (!NT_BIEN(r)) { snprintf(dx_resumen, sizeof dx_resumen, "StartDevice: mal (%08X)", (unsigned)r); wd_di("StartDevice: %08X", (unsigned)r); return -1; }
    wd_di("StartDevice: bien; %u fuente(s) de imagen, %u salida(s)", n_fuentes, n_hijos);

    if (n_hijos > 7) n_hijos = 7;
    memset(hijos, 0, sizeof hijos);
    r = LLAMA(D_QueryChildRelations, MS NTSTATUS (*)(PVOID, PVOID, ULONG))(ctx, hijos, (ULONG)((n_hijos + 1) * sizeof hijos[0]));
    wd_di("paso 4: las salidas (QueryChildRelations): %08X", (unsigned)r);
    int conectadas = 0; char monitor[32] = "";
    for (ULONG i = 0; i < n_hijos && NT_BIEN(r); i++) {
        struct hijo_estado he = { 1 /* conexión */, hijos[i].uid, 0, { 0 }, 0 };
        NTSTATUS q = dd.f[D_QueryChildStatus] ? LLAMA(D_QueryChildStatus, MS NTSTATUS (*)(PVOID, PVOID, BOOLEAN))(ctx, &he, 0) : STATUS_NOT_SUPPORTED;
        unsigned char edid[128]; memset(edid, 0, sizeof edid);
        struct descriptor de = { 0, 128, edid };
        NTSTATUS q2 = dd.f[D_QueryDeviceDescriptor] ? LLAMA(D_QueryDeviceDescriptor, MS NTSTATUS (*)(PVOID, ULONG, PVOID))(ctx, hijos[i].uid, &de) : STATUS_NOT_SUPPORTED;
        char nombre[16] = "";
        if (NT_BIEN(q2) && edid[0] == 0 && edid[1] == 0xFF)
            for (int d = 54; d + 18 <= 126; d += 18) if (!edid[d] && !edid[d + 1] && edid[d + 3] == 0xFC) {
                memcpy(nombre, edid + d + 5, 13); nombre[13] = 0;
                for (char *p = nombre; *p; p++) if (*p == '\n' || *p == '\r') *p = 0;
            }
        wd_di("  salida %u: tipo %u, técnica %d, %s%s%s%s", hijos[i].uid, hijos[i].tipo, (int)hijos[i].tecnologia,
              NT_BIEN(q) ? (he.conectado ? "conectada" : "sin conectar") : "no dice", NT_BIEN(q2) ? "; con EDID" : "", *nombre ? ": monitor " : "", nombre);
        if (NT_BIEN(q) && he.conectado) { conectadas++; if (*nombre && !*monitor) snprintf(monitor, sizeof monitor, "%s", nombre); }
    }
    snprintf(dx_resumen, sizeof dx_resumen, "arrancado; %u salida(s), %d conectada(s)%s%s", n_hijos, conectadas, *monitor ? "; monitor " : "", monitor);
    return 0;
}

static struct vidpn *vidpn_base(void)
{
    struct vidpn *v = calloc(1, sizeof *v); if (!v) return NULL;
    struct camino *c = &v->cam[0]; v->ncam = 1;
    c->fuente = 0; c->destino = hijos[0].uid; c->importancia = 1 /* primario */;
    c->escala = 1 /* identidad */; c->giro = 1 /* sin girar */; c->base_color = 3 /* scRGB */;
    c->contenido = 1; c->cp_tipo = 1; c->gamma_tipo = 1 /* la de serie */;
    return v;
}
static NTSTATUS enumera(struct vidpn *v)
{
    struct arg_enumera a = { v, 5 /* sin pivote */, 0, 0 };
    return LLAMA(D_EnumVidPnCofuncModality, f_pp)(ctx, &a);
}
int dx_modos(struct modo *m, int cabe)
{
    if (!ctx) return 0;
    struct vidpn *v = vidpn_base(); if (!v) return 0;
    NTSTATUS r = enumera(v);
    if (!NT_BIEN(r)) { wd_di("EnumVidPnCofuncModality: %08X", (unsigned)r); return 0; }
    struct conj *c = v->fuente[0]; int n = 0;
    for (int i = 0; c && i < c->n && n < cabe; i++) {
        struct modo_fuente *f = c->m[i];
        m[n].ancho = f->sup.cx; m[n].alto = f->sup.cy; m[n].paso = f->paso; n++;
    }
    return n;
}
int dx_pon_modo(unsigned ancho, unsigned alto)
{
    struct vidpn *v = vidpn_base(); if (!v) return -1;
    NTSTATUS r = enumera(v);
    if (!NT_BIEN(r)) { wd_di("EnumVidPnCofuncModality: %08X", (unsigned)r); return -1; }
    struct conj *c = v->fuente[0], *d = v->destino[hijos[0].uid < 4 ? hijos[0].uid : 0];
    if (!c) { wd_di("el driver no ha dado modos"); return -1; }
    c->fijado = -1;
    for (int i = 0; i < c->n; i++) { struct modo_fuente *f = c->m[i]; if (f->sup.cx == ancho && f->sup.cy == alto) c->fijado = i; }
    if (c->fijado < 0) { wd_di("el driver no ofrece %ux%u", ancho, alto); return -1; }
    if (d) for (int i = 0; i < d->n && d->fijado < 0; i++) { struct modo_destino *t = d->m[i]; if (t->s.activo.cx == ancho && t->s.activo.cy == alto) d->fijado = i; }
    if (d && d->fijado < 0 && d->n) d->fijado = 0;
    struct arg_admite ad = { v, 0 };
    r = LLAMA(D_IsSupportedVidPn, f_pp)(ctx, &ad);
    wd_traza("dxgk: IsSupportedVidPn: %08X, %s", (unsigned)r, ad.vale ? "lo admite" : "no lo admite");
    if (!NT_BIEN(r) || !ad.vale) { wd_di("el driver no admite %ux%u (IsSupportedVidPn %08X)", ancho, alto, (unsigned)r); return -1; }
    struct arg_pon ap = { v, 0, 1 /* sin mirar los monitores */, NULL, 0 };
    r = LLAMA(D_CommitVidPn, f_pp)(ctx, &ap);
    if (!NT_BIEN(r)) { wd_di("CommitVidPn(%ux%u): %08X", ancho, alto, (unsigned)r); return -1; }
    struct arg_visible av = { 0, 1 };
    r = LLAMA(D_SetVidPnSourceVisibility, f_pp)(ctx, &av);
    if (!NT_BIEN(r)) { wd_di("SetVidPnSourceVisibility: %08X", (unsigned)r); return -1; }
    vp_actual = v; modo_ancho = ancho; modo_alto = alto;
    return 0;
}
int dx_pinta(const void *px, unsigned ancho, unsigned alto, unsigned paso, int x0, int y0, int x1, int y1)
{
    if (!vp_actual || ancho != modo_ancho || alto != modo_alto) return -1;
    RECT s = { x0, y0, x1, y1 };
    struct arg_pinta a; memset(&a, 0, sizeof a);
    a.fuente = 0; a.px = px; a.octetos_px = 4; a.paso = (LONG)paso; a.nsucio = 1; a.sucio = &s;
    /* [W10] si la anterior se quedó pendiente (el driver dijo STATUS_PENDING y avisa al acabar), se espera a que acabe
     * antes de mandar otra: como mucho 1 s; si no acaba, es un fallo de la salida */
    if (pres_espera) {
        uint64_t hasta = pres_espera; pres_espera = 0;
        if (valla_espera(&v_pres, hasta, 1000)) { pres_plazos++; wd_di("PresentDisplayOnly: la anterior no ha acabado en 1 s"); return -1; }
    }
    unsigned long fallidas = pres_fallidas;
    uint64_t antes = valla_valor(&v_pres);
    NTSTATUS r = LLAMA(D_PresentDisplayOnly, f_pp)(ctx, &a);
    if (!NT_BIEN(r)) { wd_di("PresentDisplayOnly: %08X", (unsigned)r); return -1; }
    if (r == STATUS_PENDING) { pres_pendientes++; pres_espera = antes + 1; }
    if (pres_fallidas != fallidas) { wd_di("PresentDisplayOnly: el driver dice que una presentación ha fallado"); return -1; }
    return 0;
}
void dx_para(void)
{
    if (ctx && dd.f[D_StopDevice]) {
        NTSTATUS r = LLAMA(D_StopDevice, MS NTSTATUS (*)(PVOID))(ctx);
        wd_di("StopDevice: %08X (%s; DPC %d)", (unsigned)r, int_dice(), dpc_veces);
    }
    vigila = 0; if (vigia_t) pthread_join(vigia_t, NULL);
    if (ctx && dd.f[D_RemoveDevice]) LLAMA(D_RemoveDevice, MS NTSTATUS (*)(PVOID))(ctx);
    ctx = NULL;
    if (dd.f[D_Unload]) LLAMA(D_Unload, MS void (*)(void))();
}

/* ---- un driver completo (con 3D), etapa W2: solo arrancarlo. AddDevice,
 * StartDevice, lo que el driver deja dicho de la tarjeta en el registro
 * (su nombre, su memoria) y sus salidas. No se le pide pintar ni se toca
 * la pantalla (en un portátil con dos gráficas la lleva la otra). ---- */
const char *wd_paso = "";
int wd_completo(struct imagen *im, const char *servicio, const char *inf)
{
    NTSTATUS r;
    wd_paso = "AddDevice"; wd_di("paso 2: AddDevice");
    r = LLAMA(D_AddDevice, f_pp)(pdo, &ctx);
    if (!NT_BIEN(r) || !ctx) { snprintf(dx_resumen, sizeof dx_resumen, "DriverEntry: bien; AddDevice: mal (%08X)", (unsigned)r); wd_di("AddDevice: %08X", (unsigned)r); return -1; }
    wd_di("AddDevice: bien");
    wd_guarda();
    vigila = 1; pthread_create(&vigia_t, NULL, vigia, NULL);
    prepara_interfaz(dd.Version);
    nt_vigila(&nucleo, 0x1000, "la tabla de dxgkrnl (DXGKRNL_INTERFACE)");
    struct inicio_info ii; memset(&ii, 0, sizeof ii);
    ii.guid.Data1 = 0x48495350; ii.guid.Data2 = 0x4136; ii.guid.Data3 = 0x3634; ii.luid.LowPart = 0x1001;
    wd_paso = "StartDevice"; wd_di("paso 3: StartDevice (el driver enciende y reconoce la tarjeta)");
    wd_guarda();
    ULONGLONG t_ini = nt_tiempo_100ns();
    r = LLAMA(D_StartDevice, MS NTSTATUS (*)(PVOID, PVOID, PVOID, ULONG *, ULONG *))(ctx, &ii, &nucleo, &n_fuentes, &n_hijos);
    unsigned ms_ini = (unsigned)((nt_tiempo_100ns() - t_ini) / 10000);
    /* lo que haya dejado dicho de la tarjeta, vaya bien o mal */
    reg_resumen();
    char nombre[120] = "", mem[40] = ""; ULONG tipo, n; const void *d;
    if ((d = reg_lee(reg_driver, "HardwareInformation.AdapterString", &tipo, &n))) wd_letras(nombre, sizeof nombre, d, n / 2);
    if ((d = reg_lee(reg_driver, "HardwareInformation.qwMemorySize", &tipo, &n)) && n == 8) { unsigned long long q; memcpy(&q, d, 8); snprintf(mem, sizeof mem, ", %llu MB", q >> 20); }
    else if ((d = reg_lee(reg_driver, "HardwareInformation.MemorySize", &tipo, &n)) && n == 4) { ULONG q; memcpy(&q, d, 4); snprintf(mem, sizeof mem, ", %u MB", q >> 20); }
    if (!NT_BIEN(r)) {
        snprintf(dx_resumen, sizeof dx_resumen, "DriverEntry: bien; AddDevice: bien; StartDevice: MAL (%08X)%s%s%s", (unsigned)r, *nombre ? "; llegó a decir: " : "", nombre, mem);
        wd_di("StartDevice: %08X", (unsigned)r);
        return -1;
    }
    /* Sin fuentes de imagen ni salidas: no es un fallo. En un portátil con dos gráficas (Optimus) la pantalla y los
     * conectores van por la gráfica de Intel; la de NVIDIA no tiene ninguna salida (es un aparato PCI de la clase
     * 0302, «3D», no 0300, «de pantalla», y en ACPI no tiene _DOD ni aparatos de salida dentro): solo calcula, y lo
     * calculado lo enseña la otra. */
    snprintf(dx_tarjeta, sizeof dx_tarjeta, "%s%s", *nombre ? nombre : "la tarjeta de gráficos", mem);
    snprintf(driver_nombre, sizeof driver_nombre, "%s", im->nombre);
    const char *sin = !n_fuentes && !n_hijos ? " (lo normal en un portátil con dos gráficas: la pantalla va por la de Intel; esta tarjeta no tiene salidas, solo calcula)" : "";
    wd_di("StartDevice: bien; %u fuente(s) de imagen, %u salida(s)%s", n_fuentes, n_hijos, sin);
    wd_di("StartDevice ha tardado %u ms; %s", ms_ini, dx_vallas());
    snprintf(dx_resumen, sizeof dx_resumen, "DriverEntry: bien; AddDevice: bien; StartDevice: bien; %s%s; %u fuente(s) de imagen, %u salida(s)%s",
             *nombre ? nombre : "(la tarjeta no ha dicho su nombre)", mem, n_fuentes, n_hijos, sin);
    wd_guarda();
    /* las salidas, si las dice */
    wd_paso = "QueryChildRelations";
    if (n_hijos > 7) n_hijos = 7;
    if (n_hijos && dd.f[D_QueryChildRelations]) {
        memset(hijos, 0, sizeof hijos);
        r = LLAMA(D_QueryChildRelations, MS NTSTATUS (*)(PVOID, PVOID, ULONG))(ctx, hijos, (ULONG)((n_hijos + 1) * sizeof hijos[0]));
        wd_di("paso 4: las salidas (QueryChildRelations): %08X", (unsigned)r);
        static const char *const tec[] = { "VGA", "S-Video", "vídeo compuesto", "vídeo por componentes", "DVI", "HDMI", "LVDS (el panel)", "?", "D-Jpn", "SDI", "DisplayPort", "DisplayPort del panel", "UDI", "UDI del panel", "SDTV", "Miracast", "indirecta" };
        for (ULONG i = 0; i < n_hijos && NT_BIEN(r); i++) {
            int t = (int)hijos[i].tecnologia;
            wd_di("  salida %Xh: tipo %u, %s", hijos[i].uid, hijos[i].tipo, t >= 0 && t < 17 ? tec[t] : t == (int)0x80000000 ? "interna (el panel)" : "otra");
        }
    }
    wd_paso = "";
    return 0;
}
/* ---- [W3] el driver en marcha: lo que cuenta de la tarjeta ----
 * Lo que Windows pregunta al driver para el Administrador de tareas (DxgkDdiQueryAdapterInfo, WDDM 2.4): la versión
 * de la BIOS de vídeo y de la GPU (clase 27), los topes (26: la temperatura a la que se frena y la máxima, el
 * ventilador) y lo de ahora (25: la temperatura en décimas de grado, el ventilador, el gasto, el reloj de la
 * memoria; y 24: el reloj y la tensión de un motor). Las estructuras son de la documentación pública; se dice
 * también lo devuelto en crudo. */
static NTSTATUS qai(ULONG tipo, void *ent, UINT nent, void *sal, UINT nsal)
{
    if (!ctx || !dd.f[D_QueryAdapterInfo]) return STATUS_NOT_SUPPORTED;
    struct pide_info p; memset(&p, 0, sizeof p);
    p.tipo = tipo; p.ent = ent; p.nent = nent; p.sal = sal; p.nsal = nsal;
    return LLAMA(D_QueryAdapterInfo, MS NTSTATUS (*)(PVOID, struct pide_info *))(ctx, &p);
}
/* Pregunta de la clase «tipo» probando tamaños de la respuesta, del más ajustado al más holgado: cuál vale (0:
 * ninguno). Las estructuras de Windows para esto van EMPAQUETADAS, sin relleno al final: el driver de NVIDIA exige el
 * tamaño exacto (53 octetos el estado, 28 los topes, 128 la versión, 44 lo de un motor) y con cualquier otro dice
 * C000000D (visto en el Asus GL553V con 56 y 32). Los campos caen en el mismo sitio con relleno o sin él. El índice
 * del adaptador físico no va delante de la respuesta: es la ENTRADA (4 octetos; aquí, 0). Los demás tamaños, por si
 * otro driver los quiere con relleno o con el índice delante. */
static UINT qai_n(ULONG tipo, void *ent, UINT nent, unsigned char *b, const UINT *tam, int cuantos, NTSTATUS *r)
{
    for (int k = 0; k < cuantos; k++) {
        memset(b, 0, 160); *r = qai(tipo, ent, nent, b, tam[k]);
        if (NT_BIEN(*r)) return tam[k];
    }
    return 0;
}
static char est_fijo[220]; static int est_fijo_hecho; static unsigned est_veces;
static void en_crudo(char *d, size_t cabe, const unsigned char *b, UINT n)
{ size_t k; for (k = 0, d[0] = 0; k < n && k * 3 + 4 < cabe; k++) snprintf(d + k * 3, 4, "%02X ", b[k]); }
/* el estado de ahora, en una línea; 0 si el driver no dice nada. «decir»: además, a WDDM.TXT con lo crudo */
int dx_estado(char *t, size_t cabe, int decir)
{
    static const UINT t27[] = { 128, 132 }, t26[] = { 28, 32, 40 }, t25[] = { 53, 56, 64 }, t24[] = { 44, 48 };
    unsigned char b[160]; NTSTATUS r; UINT n; char crudo[220]; uint32_t cero = 0;
    if (!est_fijo_hecho) {
        est_fijo_hecho = 1; est_fijo[0] = 0; size_t q = 0;
        n = qai_n(27, &cero, 4, b, t27, 2, &r);                                          /* DXGK_GPUVERSION: dos textos de 32 letras */
        if (n) {
            char bios[40], gpu[40]; const WCHAR *w = (const WCHAR *)(b + (n == 132 ? 4 : 0));
            wd_letras(bios, sizeof bios, w, 32); wd_letras(gpu, sizeof gpu, w + 32, 32);
            q += (size_t)snprintf(est_fijo + q, sizeof est_fijo - q, "; BIOS de vídeo %s; GPU %s", *bios ? bios : "?", *gpu ? gpu : "?");
            wd_di("dxgk: el driver dice de la tarjeta (QueryAdapterInfo 27): BIOS de vídeo «%s», GPU «%s»", bios, gpu);
        } else wd_di("dxgk: el driver no dice la versión de la GPU (QueryAdapterInfo 27: %08X)", (unsigned)r);
        n = qai_n(26, &cero, 4, b, t26, 3, &r);                                          /* DXGK_ADAPTER_PERFDATACAPS */
        if (n) {
            const unsigned char *c = b + (n == 40 ? 8 : 0); uint64_t mem, pcie; uint32_t vent, tmax, taviso;
            memcpy(&mem, c, 8); memcpy(&pcie, c + 8, 8); memcpy(&vent, c + 16, 4); memcpy(&tmax, c + 20, 4); memcpy(&taviso, c + 24, 4);
            en_crudo(crudo, sizeof crudo, b, n);
            wd_di("dxgk: los topes de la tarjeta, según el driver (QueryAdapterInfo 26, %u octetos): se frena a %u,%u °C y lo más son %u,%u °C; ventilador hasta %u vueltas por minuto (en crudo: %s)",
                  n, taviso / 10, taviso % 10, tmax / 10, tmax % 10, vent, crudo);
            if (taviso) q += (size_t)snprintf(est_fijo + q, sizeof est_fijo - q, "; se frena a %u °C", taviso / 10);
        } else wd_di("dxgk: el driver no dice los topes de la tarjeta (QueryAdapterInfo 26: %08X)", (unsigned)r);
    }
    est_veces++;
    /* lo de un motor (el 0, el de calcular): DXGK_NODE_PERFDATA. La entrada: el motor y el adaptador (dos de 16 bits) */
    char motor[120] = "";
    n = qai_n(24, &cero, 4, b, t24, 2, &r);
    if (n) {
        uint64_t f, fmax; uint32_t v, vmax; memcpy(&f, b, 8); memcpy(&fmax, b + 8, 8); memcpy(&v, b + 24, 4); memcpy(&vmax, b + 28, 4);
        snprintf(motor, sizeof motor, "reloj de la GPU %llu MHz (de %llu), a %u mV", (unsigned long long)(f / 1000000), (unsigned long long)(fmax / 1000000), v);
        if (decir) { en_crudo(crudo, sizeof crudo, b, n); wd_di("dxgk: el motor 0 de la tarjeta, según el driver (QueryAdapterInfo 24, %u octetos): %s (en crudo: %s)", n, motor, crudo); }
    } else if (decir && est_veces == 1) wd_di("dxgk: el driver no dice lo de su motor 0 (QueryAdapterInfo 24: %08X)", (unsigned)r);
    n = qai_n(25, &cero, 4, b, t25, 3, &r);                                              /* DXGK_ADAPTER_PERFDATA */
    if (!n) {
        if (decir) wd_di("dxgk: el driver no dice el estado de la tarjeta (QueryAdapterInfo 25: %08X)", (unsigned)r);
        if (t && cabe) snprintf(t, cabe, "%s%s%s", motor, motor[0] && est_fijo[0] ? "; " : "", est_fijo[0] ? est_fijo + 2 : "");
        return motor[0] != 0;
    }
    const unsigned char *c = b + (n == 64 ? 8 : 0); uint64_t frec, frec_max; uint32_t vent, gasto, temp;
    memcpy(&frec, c, 8); memcpy(&frec_max, c + 8, 8); memcpy(&vent, c + 40, 4); memcpy(&gasto, c + 44, 4); memcpy(&temp, c + 48, 4);
    if (t && cabe) snprintf(t, cabe, "temperatura %u,%u °C; ventilador %u vueltas por minuto; gasto %u,%u %%; %s%sreloj de la memoria %llu MHz (de %llu); %s%s",
                            temp / 10, temp % 10, vent, gasto / 10, gasto % 10, motor, motor[0] ? "; " : "", (unsigned long long)(frec / 1000000), (unsigned long long)(frec_max / 1000000),
                            c[52] ? "encendida" : "apagada (dormida)", est_fijo);
    if (decir) {
        en_crudo(crudo, sizeof crudo, b, n);
        wd_di("dxgk: el estado de la tarjeta, según el driver (QueryAdapterInfo 25, %u octetos): %s (en crudo: %s)", n, t && cabe ? t : "", crudo);
    }
    return 1;
}
/* El driver se queda en marcha «segundos» (0: hasta que se pida parar con una señal): cada 10 s se pregunta el
 * estado, se dice y se publica (maq->estado: lo lee el programa GPU). Devuelve cuántas veces ha contestado el driver. */
volatile int dx_pide_parar;                                   /* (una señal) se ha pedido parar */
int wd_completo_sigue(const char *tarjeta, unsigned segundos)
{
    int bien = 0; char linea[400], todo[512];
    wd_paso = "en marcha";
    wd_di("el driver se queda en marcha %s: cada 10 s se le pregunta por la tarjeta", segundos ? "un rato" : "hasta que se apague el equipo");
    for (unsigned s = 0; !dx_pide_parar && (!segundos || s < segundos); s++) {
        if (s % 10 == 0) {
            linea[0] = 0; bien += dx_estado(linea, sizeof linea, 1);
            snprintf(todo, sizeof todo, "%s (driver de Windows %s, en marcha desde hace %u s): %s; %s", tarjeta && *tarjeta ? tarjeta : "la tarjeta de gráficos", dx_nombre_driver(), s,
                     linea[0] ? linea : "el driver no dice su estado", int_dice());
            if (maq && maq->estado) maq->estado(todo);
            wd_di("en marcha, %u s: %s", s, int_dice());
            wd_di("en marcha, %u s: %s", s, dx_vallas());
            wd_guarda();
        }
        sleep(1);
    }
    wd_di("fin de la espera en marcha: el driver ha contestado por la tarjeta %d veces de %u; %s", bien, est_veces, int_dice());
    return bien;
}
void wd_completo_para(void)
{
    wd_di("antes de parar: %s", dx_vallas());
    wd_paso = "StopDevice";
    if (ctx && dd.f[D_StopDevice]) {
        ULONGLONG t0 = nt_tiempo_100ns();
        NTSTATUS r = LLAMA(D_StopDevice, MS NTSTATUS (*)(PVOID))(ctx);
        wd_di("StopDevice: %08X (%s; DPC %d)", (unsigned)r, int_dice(), dpc_veces);
        wd_di("StopDevice ha tardado %u ms; %s", (unsigned)((nt_tiempo_100ns() - t0) / 10000), dx_vallas());
    }
    vigila = 0; if (vigia_t) pthread_join(vigia_t, NULL);
    wd_paso = "";
}
