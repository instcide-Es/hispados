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
#include "wd.h"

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
    PVOID ctx, pdo; UNICODE_STRING clave; LISTA_RECURSOS *recursos;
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
static int dd_puesto, es_completo;
static PVOID ctx;                            /* el «contexto» que da el driver en AddDevice */
static char pdo[0x400], objeto_driver[0x200], extension[0x80];
static UNICODE_STRING clave_u; static WCHAR clave_w[200];
static LISTA_RECURSOS recursos;
static ULONG n_fuentes, n_hijos;
static struct hijo_desc hijos[8];
static struct vidpn *vp_actual;
static unsigned modo_ancho, modo_alto;
char dx_resumen[512];

#define LLAMA(i, tipo) ((tipo)dd.f[i])
typedef MS NTSTATUS (*f_pp)(PVOID, PVOID);

/* ---- las interrupciones: no hay línea de verdad; se le pregunta al driver
 * cada milisegundo (su rutina dice «no es mía» si no hay nada, como con
 * una interrupción compartida). El DPC, detrás, fuera del cerrojo. ---- */
static pthread_mutex_t int_m = PTHREAD_MUTEX_INITIALIZER, dpc_m = PTHREAD_MUTEX_INITIALIZER;
static volatile int dpc_pide, vigila, int_veces, dpc_veces;
static pthread_t vigia_t;
static void *vigia(void *x)
{
    nt_hilo_prepara();
    while (vigila) {
        usleep(1000);
        if (!ctx || !dd.f[D_InterruptRoutine]) continue;
        pthread_mutex_lock(&int_m);
        nt_pon_irql(5);
        BOOLEAN mia = LLAMA(D_InterruptRoutine, MS BOOLEAN (*)(PVOID, ULONG))(ctx, 0);
        nt_pon_irql(0);
        pthread_mutex_unlock(&int_m);
        if (mia) int_veces++;
        if (__atomic_exchange_n(&dpc_pide, 0, __ATOMIC_ACQ_REL) && dd.f[D_DpcRoutine]) {
            pthread_mutex_lock(&dpc_m);
            nt_pon_irql(2); LLAMA(D_DpcRoutine, MS void (*)(PVOID))(ctx); nt_pon_irql(0);
            dpc_veces++;
            pthread_mutex_unlock(&dpc_m);
        }
    }
    return NULL;
}
void dx_espera_dpc(void)
{
    for (int i = 0; i < 2000 && dpc_pide; i++) usleep(500);
    pthread_mutex_lock(&dpc_m); pthread_mutex_unlock(&dpc_m);
}

/* ---- lo que el driver nos llama (DxgkCb*) ---- */
static char asa;                             /* su dirección es el DeviceHandle */
static MS NTSTATUS cb_info(HANDLE h, struct info_aparato *i)
{
    memset(i, 0, sizeof *i);
    i->ctx = ctx; i->pdo = pdo; i->clave = clave_u; i->recursos = &recursos;
    i->memoria = (LONGLONG)sysconf(_SC_PHYS_PAGES) * 4096; i->mas_alta = 0xFFFFFFFFFFull;
    wd_traza("dxgk: el driver pide sus datos (DxgkCbGetDeviceInformation)");
    return STATUS_SUCCESS;
}
static MS NTSTATUS cb_hijo(HANDLE h, struct hijo_estado *e)
{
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
    pthread_mutex_lock(&int_m); KIRQL a = nt_irql(); nt_pon_irql(5);
    BOOLEAN x = rutina(c);
    nt_pon_irql(a); pthread_mutex_unlock(&int_m);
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
static MS NTSTATUS cb_vidpn(HANDLE vidpn, ULONG version, const void **i) { *i = &iface_vidpn; return STATUS_SUCCESS; }
static MS void cb_avisa_int(HANDLE h, PVOID datos) { }
static MS void cb_avisa_dpc(HANDLE h) { }
static MS BOOLEAN cb_esta(HANDLE h, PVOID req, ULONG fl) { return 1; }
static MS void cb_etw(PVOID guid, UCHAR tipo, USHORT n, PVOID d) { }
static MS NTSTATUS cb_servicios(HANDLE h, ULONG cual, PVOID iface)
{ wd_traza("dxgk: el driver pide el servicio %u (no lo hay)", cual); return STATUS_NOT_SUPPORTED; }
static MS NTSTATUS cb_acpi(HANDLE h, ULONG uid, PVOID ent, ULONG nent, PVOID sal, ULONG nsal)
{ wd_traza("dxgk: el driver llama a un método ACPI (sin hacer: W2)"); return STATUS_NOT_SUPPORTED; }

/* Lo demás de la tabla: cada hueco, un tropiezo con su número, para saber
 * cuál pide un driver nuevo. */
static NTSTATUS hueco(int n) { wd_di("dxgk: el driver llama a la función n.º %d de dxgkrnl (desplazamiento %Xh), sin hacer: se le dice que no", n, 0x10 + 8 * n); return STATUS_NOT_SUPPORTED; }
#define H(a, b) static MS NTSTATUS hueco_##a##b(void) { return hueco(a * 8 + b); }
#define H8(a) H(a, 0) H(a, 1) H(a, 2) H(a, 3) H(a, 4) H(a, 5) H(a, 6) H(a, 7)
H8(0) H8(1) H8(2) H8(3) H8(4) H8(5) H8(6) H8(7) H8(8)
#undef H
#define H(a, b) (PVOID)hueco_##a##b,
static const PVOID huecos[72] = { H8(0) H8(1) H8(2) H8(3) H8(4) H8(5) H8(6) H8(7) H8(8) };

static struct { ULONG tam, version; HANDLE asa; PVOID f[72]; } nucleo;
static void prepara_interfaz(ULONG version)
{
    for (int i = 0; i < 72; i++) nucleo.f[i] = huecos[i];
    nucleo.f[0] = cb_acpi;      nucleo.f[1] = cb_info;     nucleo.f[2] = cb_hijo;      nucleo.f[3] = cb_mapea;
    nucleo.f[4] = cb_dpc;       nucleo.f[5] = cb_servicios; nucleo.f[6] = cb_conf_lee;  nucleo.f[7] = cb_sincroniza;
    nucleo.f[8] = cb_desmapea;  nucleo.f[9] = cb_conf_pon; nucleo.f[10] = cb_esta;
    nucleo.f[14] = cb_avisa_int; nucleo.f[15] = cb_avisa_dpc; nucleo.f[16] = cb_vidpn;
    nucleo.f[19] = cb_etw;      nucleo.f[25] = cb_arranque;
    /* cuánta tabla se enseña, según la versión de la interfaz del driver */
    int n = version < 0x300E ? 21 : version < 0x4002 ? 30 : version < 0x5023 ? 31 : version < 0x6003 ? 37 : 72;
    nucleo.tam = (ULONG)(16 + 8 * n); nucleo.version = version; nucleo.asa = &asa;
}

/* ---- el arranque: lo que el driver pide por \Device\DxgKrnl ---- */
static MS NTSTATUS inicia_dod(PVOID objeto, UNICODE_STRING *clave, struct inicio_dod *d)
{
    memcpy(&dd, d, sizeof dd); dd_puesto = 1;
    int n = 0; for (int i = 0; i < D_CUANTAS; i++) n += dd.f[i] != NULL;
    wd_di("el driver se apunta como «solo pantalla»: interfaz %Xh, %d funciones", dd.Version, n);
    return STATUS_SUCCESS;
}
static MS NTSTATUS inicia_completo(PVOID objeto, UNICODE_STRING *clave, ULONG *d)
{
    es_completo = 1;
    wd_di("el driver se apunta como driver COMPLETO (con 3D): interfaz %Xh. Eso es de la etapa W3: hoy solo se sabe con los «solo pantalla»", d ? *d : 0);
    return STATUS_NOT_SUPPORTED;
}
NTSTATUS dx_control(ULONG codigo, PVOID sal, ULONG cabe, ULONG_PTR *puesto)
{
    /* Lo que manda la biblioteca que el driver lleva dentro (displib): pide
     * la función con la que apuntarse. Los códigos se han visto por caja
     * negra (lo que el driver manda al arrancar): 23003Fh el driver
     * completo, 230047h el de solo pantalla. */
    PVOID f = NULL;
    if (codigo == 0x23003F) f = (PVOID)inicia_completo;
    else if (codigo == 0x230047 || codigo == 0x230043) f = (PVOID)inicia_dod;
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
    RECURSO *r = &recursos.r[n++];                       /* una interrupción de línea (no MSI): se sondea */
    r->Type = REC_INTERRUPCION; r->ShareDisposition = 3; r->Flags = 0;
    r->u.Interrupt.Level = 11; r->u.Interrupt.Vector = 11; r->u.Interrupt.Affinity = 1;
    recursos.N = (ULONG)n;
}

int dx_arranca(struct imagen *im, const char *servicio)
{
    char t[200]; snprintf(t, sizeof t, "\\Registry\\Machine\\System\\CurrentControlSet\\Services\\%s", servicio);
    size_t k; for (k = 0; t[k] && k < 199; k++) clave_w[k] = (WCHAR)(unsigned char)t[k];
    clave_u.Buffer = clave_w; clave_u.Length = (USHORT)(k * 2); clave_u.MaximumLength = (USHORT)(k * 2 + 2);
    /* un DRIVER_OBJECT y un aparato con la forma justa: tipo y tamaño */
    objeto_driver[0] = 4; objeto_driver[2] = 0x50; objeto_driver[3] = 0x01;
    PVOID e = extension; memcpy(objeto_driver + 0x30, &e, 8); PVOID o = objeto_driver; memcpy(extension, &o, 8);
    pdo[0] = 3; pdo[2] = 0x50; pdo[3] = 0x01;
    recursos_prepara();

    wd_di("paso 1: DriverEntry");
    NTSTATUS r = ((MS NTSTATUS (*)(PVOID, UNICODE_STRING *))im->entrada)(objeto_driver, &clave_u);
    if (!NT_BIEN(r) || !dd_puesto) {
        snprintf(dx_resumen, sizeof dx_resumen, "DriverEntry: %s (%08X)", es_completo ? "es un driver completo: etapa W3" : "mal", (unsigned)r);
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
    NTSTATUS r = LLAMA(D_PresentDisplayOnly, f_pp)(ctx, &a);
    if (!NT_BIEN(r)) { wd_di("PresentDisplayOnly: %08X", (unsigned)r); return -1; }
    return 0;
}
void dx_para(void)
{
    if (ctx && dd.f[D_StopDevice]) {
        NTSTATUS r = LLAMA(D_StopDevice, MS NTSTATUS (*)(PVOID))(ctx);
        wd_di("StopDevice: %08X (interrupciones atendidas %d, DPC %d)", (unsigned)r, int_veces, dpc_veces);
    }
    vigila = 0; if (vigia_t) pthread_join(vigia_t, NULL);
    if (ctx && dd.f[D_RemoveDevice]) LLAMA(D_RemoveDevice, MS NTSTATUS (*)(PVOID))(ctx);
    ctx = NULL;
    if (dd.f[D_Unload]) LLAMA(D_Unload, MS void (*)(void))();
}
