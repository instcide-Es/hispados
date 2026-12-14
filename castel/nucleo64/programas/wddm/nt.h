/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/nt.h - WDDMD: lo que comparten entre sí los
 * archivos que hacen de ntoskrnl.exe y HAL.dll (ntos.c, ntos2.c, ntos3.c,
 * ntreg.c, ntio.c). Las formas de Windows que hay aquí (cabeceras de los
 * objetos, DEVICE_OBJECT, KDPC, KTIMER...) son las públicas del WDK
 * (wdm.h), escritas de la documentación de Microsoft Learn.
 */
#ifndef NT_H
#define NT_H
#include <pthread.h>
#include <time.h>
#include "wd.h"
#define LONG_PTR_ int64_t

/* los tipos de objeto de la cabecera (DISPATCHER_HEADER.Type) */
#define T_AVISO 0           /* NotificationEvent */
#define T_SINC  1           /* SynchronizationEvent */
#define T_MUTANTE 2
#define T_SEMAFORO 5
#define T_HILO  6
#define T_RELOJ 8           /* TimerNotificationObject */
#define T_RELOJ_SINC 9

struct mutante { CABECERA c; LIST_ENTRY lista; PVOID dueno; UCHAR abandonado, apc; UCHAR r_[6]; };   /* KMUTANT: 56 */
struct semaforo { CABECERA c; LONG limite; };                                                        /* KSEMAPHORE: 32 */
struct dpc {                                                                                         /* KDPC: 64 */
    ULONG info; ULONG r_; PVOID sig; ULONG_PTR historia;
    MS void (*rutina)(struct dpc *, PVOID, PVOID, PVOID); PVOID ctx, a1, a2; PVOID datos;
};
struct reloj {                                                                                       /* KTIMER: 64 */
    CABECERA c; ULONGLONG vence; LIST_ENTRY lista; struct dpc *dpc; USHORT procesador, tipo; ULONG periodo;
};
_Static_assert(sizeof(struct dpc) == 64 && sizeof(struct reloj) == 64 && sizeof(struct mutante) == 56, "objetos de NT");

typedef struct {                                        /* OBJECT_ATTRIBUTES: 48 */
    ULONG Length; ULONG r_; HANDLE RootDirectory; UNICODE_STRING *ObjectName; ULONG Attributes; ULONG r2; PVOID sd, sqos;
} ATRIBUTOS;

struct sal { WCHAR *w; char *c; size_t cabe, n; };
void nt_formato(struct sal *s, int ancho, const void *fmt_, __builtin_ms_va_list ap);
MS int ms_vsnwprintf(WCHAR *d, size_t cabe, const WCHAR *fmt, __builtin_ms_va_list ap);
MS int ms_vsnprintf(char *d, size_t cabe, const char *fmt, __builtin_ms_va_list ap);

extern pthread_mutex_t ob_m;                            /* el cerrojo de todos los objetos en los que se espera */
/* [W10] las esperas por objeto (esperas.c): con ob_m tomado. ob_espera duerme hasta que avisen a alguno de esos
 * objetos (0) o se pase el plazo (ETIMEDOUT); ob_despierta avisa solo a los que esperan ESE objeto */
int   ob_espera(const void *const *objs, int n, const struct timespec *hasta);
void  ob_despierta(const void *obj);
static inline int ob_espera1(const void *obj, const struct timespec *hasta) { return ob_espera(&obj, 1, hasta); }
struct es_cuentas {                                     /* (con ob_m) lo que se ha hecho, para medir */
    unsigned long long esperas, avisos, despertados, miradas, en_balde, repetidos;
};
extern struct es_cuentas es_cuentas;
/* [W10] las vallas (esperas.c): un número que solo sube; las esperas, en su registro, por orden de valor */
struct v_registro;
struct valla {
    volatile uint64_t valor;
    struct v_registro *volatile reg;                    /* se hace con la primera espera de verdad */
    volatile int con32;                                 /* ya tiene un número de 32 bits (valla_publica32) */
    const char *nombre;
    volatile unsigned long long subidas, iguales, retrocesos, carreras, registros;
    unsigned long long despertadas, siguen, dormidas, plazos, sin_dormir;   /* (las cuatro primeras, con el cerrojo del registro) */
};
uint64_t valla_valor(const struct valla *v);
int   valla_publica(struct valla *v, uint64_t nuevo);   /* 1 sube, 0 igual, -1 retroceso (no se pone) */
int   valla_publica32(struct valla *v, uint32_t id);    /* lo mismo con un número de 32 bits que da la vuelta */
uint64_t valla_avanza(struct valla *v);                 /* uno más */
int   valla_espera(struct valla *v, uint64_t objetivo, unsigned ms);   /* 0 llega; ETIMEDOUT */
int   valla_espera_todas(struct valla *const *v, const uint64_t *objetivo, int n, unsigned ms);
int   valla_esperan(struct valla *v);
int   valla_lista(struct valla *v, uint64_t *objetivo, int *quien, int cabe);
extern __thread int valla_quien;
void  valla_limpia(struct valla *v);
int   es_prueba(void);                                  /* las pruebas de esperas.c (wddmd --prueba) */
extern __thread KIRQL irql_;
int   ob_listo(CABECERA *c);
void  ob_toma(CABECERA *c);
void  ob_fecha(struct timespec *hasta, const LONGLONG *plazo);
PVOID nt_hilo_actual(void);
const char *ntio_cual(PVOID o);
int   ntio_pnp_nombre(unsigned n, PVOID *archivo, PVOID *aparato);
const char *nt_cual(PVOID o);                           /* qué objeto de los nuestros es (para decirlo) */
void  nt_toma(ULONG_PTR *c);
/* Los hilos en los que corre código del driver, apuntados para poder decir, si un paso no acaba, dónde está cada uno:
 * qué es, su IRQL, si tiene «el procesador» o lo espera, y a qué está esperando (y desde dónde del driver). */
struct nt_hilo_dato {
    pthread_t t; int tid; const char *clase;
    volatile int irql, cpu;                     /* cpu: 0 no, 1 lo espera, 2 lo tiene */
    volatile int acabado;                       /* el hilo ya ha acabado */
    volatile const char *espera; volatile PVOID espera_que; volatile int espera_sin_plazo; volatile unsigned long long espera_desde;
    volatile PVOID espera_vuelta;               /* la dirección del driver desde la que se llamó */
};
extern __thread struct nt_hilo_dato *nt_yo;
void  nt_hilo_clase(const char *clase);         /* dice qué hilo es este (tras nt_hilo_prepara) */
void  nt_hilos_dice(void);                      /* dónde está cada hilo, ahora */
#define NT_ESPERA(que_es, objeto, sin_plazo) do { if (nt_yo) { nt_yo->espera_que = (PVOID)(objeto); nt_yo->espera_sin_plazo = (sin_plazo); \
    nt_yo->espera_vuelta = __builtin_return_address(0); nt_yo->espera_desde = nt_tiempo_100ns(); nt_yo->espera = (que_es); } } while (0)
#define NT_ESPERA_FIN() do { if (nt_yo) nt_yo->espera = NULL; } while (0)
size_t wlargo(const WCHAR *w);
void  de_u(char *d, size_t cabe, const UNICODE_STRING *u);
LONGLONG nt_ahora_1601(void);                           /* la hora, en unidades de 100 ns desde 1601 */
ULONGLONG nt_tiempo_100ns(void);                        /* desde que arrancó, en unidades de 100 ns */

MS void RtlInitUnicodeString(UNICODE_STRING *u, const WCHAR *w);
MS void KeInitializeEvent(KEVENT *e, int tipo, BOOLEAN puesto);
MS LONG KeSetEvent(KEVENT *e, LONG inc, BOOLEAN espera);
MS NTSTATUS KeWaitForSingleObject(PVOID o, int razon, int modo, BOOLEAN alerta, LONGLONG *plazo);
MS PVOID ExAllocatePoolWithTag(int tipo, SIZE_T n, ULONG marca);
MS void ExFreePoolWithTag(PVOID p, ULONG marca);
MS FISICA MmGetPhysicalAddress(PVOID v);
const char *nt_imagen_donde(unsigned char **base, size_t *tam);   /* dónde está cargado el driver y cuánto mide; su nombre (NULL: no hay) */
PVOID nt_mem_seguida(SIZE_T n, FISICA baja, FISICA alta);   /* memoria seguida de la arena, con su física entre esas dos (0: da igual); NULL si no hay */
void nt_mem_seguida_suelta(PVOID p);
MDL *nt_mdl_pide(FISICA baja, FISICA alta, SIZE_T n);       /* páginas (seguidas) con su MDL */
void nt_mdl_suelta(MDL *m);

/* las tablas de lo que exporta cada archivo: nombre, función y si es «de
 * compromiso» (contesta algo inofensivo sin hacer de verdad lo que hace
 * Windows; el informe las cuenta aparte) */
struct exporta { const char *n; void *p; int compromiso; const char *dll; };
extern const struct exporta nt2_tabla[], nt3_tabla[], ntreg_tabla[], ntio_tabla[];
extern const int nt2_n, nt3_n, ntreg_n, ntio_n;
void *nt2_busca(const char *nombre, const char *dll);
int   nt_compromiso(const char *nombre);                /* 1 si la que se da es de compromiso */
void  nt_una_vez(const char *nombre);                   /* dice (una vez) que el driver ha llamado a una de compromiso */

/* el registro (ntreg.c) */
struct clave;
struct clave *reg_clave(const char *ruta, int crea);    /* por su ruta entera (\Registry\Machine\...) */
const char *reg_ruta(struct clave *k);
int   reg_pon(struct clave *k, const char *nombre, ULONG tipo, const void *d, ULONG n);
const void *reg_lee(struct clave *k, const char *nombre, ULONG *tipo, ULONG *n);
extern struct clave *reg_driver, *reg_aparato, *reg_servicio;   /* la clave «de programas» del driver, la del aparato y la del servicio */
void  reg_prepara(const char *servicio);
int   reg_inf(const char *ruta_inf, unsigned fab, unsigned apa, unsigned subsis, char *modelo, size_t cabe);   /* valores puestos, o -1 */
void  reg_resumen(void);                                /* dice lo que el driver ha dejado escrito de sí mismo */

/* E/S, aparatos y archivos (ntio.c) */
extern unsigned char *nt_proceso;                       /* el «proceso» de mentira (System) */
void  ntio_inicia(void);
void  ntio_bus_explora(void);                           /* los demás aparatos PCI del equipo, para la lista del «driver del bus» */
void  ntio_pci(unsigned bus, unsigned df, unsigned fab, unsigned apa, unsigned subsis, unsigned rev, unsigned clase);
int   maq_pci_lee(unsigned bus, unsigned df, unsigned despl, void *b, unsigned n);   /* la configuración de cualquier aparato (0 bien) */

/* relojes, DPC y trabajos (ntos2.c) */
void  nt2_inicia(void);
void  nt3_inicia(void);
void  dx_espera_dpc(void);
MS NTSTATUS nt_pr_abre(HANDLE *h);
MS NTSTATUS nt_pr_lee(HANDLE h, UNICODE_STRING *n, int clase, PVOID b, ULONG cabe, ULONG *hf);
MS NTSTATUS ZwClose(HANDLE h);
void  nt2_espera_dpc(void);
void  nt_kuser_prepara(void);                           /* la página de datos compartidos de Windows (KUSER_SHARED_DATA) */
int   nt_kuser_arregla(void *gregs);                    /* en un fallo: 1 si era un acceso a esa página y se ha arreglado */
#endif
