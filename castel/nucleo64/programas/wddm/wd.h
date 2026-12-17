/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/wd.h - Hispa-64, WDDMD: el servicio que carga un
 * driver de gráficos de Windows 10/11 (WDDM) del fabricante, tal cual lo
 * instala el usuario, y le da lo que pide de Windows.
 * (docs/64/HISPA-64.md, sección 75; el estudio:
 *  FTP Estudios/Drivers-graficos-fabricante.md)
 *
 * Todo lo de aquí está ESCRITO DE CERO. Las interfaces de Windows (nombres
 * de funciones, forma de las estructuras) se han tomado de la documentación
 * pública de Microsoft Learn; para contrastar la forma se han MIRADO, sin
 * copiar, cabeceras con licencia libre: dispmprt.h y d3dkmddi.h de ReactOS
 * (MIT), d3dkmdt.h y d3dukmdt.h de Microsoft (MIT) y wdm.h de ReactOS/
 * MinGW-w64 (sin copyright). El código de viogpudo (Red Hat, BSD-3) se ha
 * leído para saber qué pide. De LiberNT (GPL-3.0), nada.
 */
#ifndef WD_H
#define WD_H
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>

/* La convención de llamadas de Windows x64: todo lo que el driver llama y
 * todo lo que le llamamos va con ella. */
#define MS __attribute__((ms_abi))

typedef uint8_t  UCHAR, BOOLEAN, KIRQL;
typedef uint16_t USHORT, WCHAR;
typedef int32_t  LONG, NTSTATUS, INT;
typedef uint32_t ULONG, UINT;
typedef int64_t  LONGLONG;
typedef uint64_t ULONGLONG, ULONG_PTR, SIZE_T, FISICA;
typedef void    *PVOID, *HANDLE;

#define STATUS_SUCCESS            ((NTSTATUS)0)
#define STATUS_TIMEOUT            ((NTSTATUS)0x00000102)
#define STATUS_PENDING            ((NTSTATUS)0x00000103)
#define STATUS_UNSUCCESSFUL       ((NTSTATUS)0xC0000001)
#define STATUS_NOT_IMPLEMENTED    ((NTSTATUS)0xC0000002)
#define STATUS_INVALID_PARAMETER  ((NTSTATUS)0xC000000D)
#define STATUS_NO_MEMORY          ((NTSTATUS)0xC0000017)
#define STATUS_BUFFER_TOO_SMALL   ((NTSTATUS)0xC0000023)
#define STATUS_OBJECT_NAME_NOT_FOUND ((NTSTATUS)0xC0000034)
#define STATUS_NOT_SUPPORTED      ((NTSTATUS)0xC00000BB)
#define STATUS_BUFFER_OVERFLOW    ((NTSTATUS)0x80000005)
#define STATUS_GRAPHICS_MODE_ALREADY_IN_MODESET       ((NTSTATUS)0xC01E0314)
#define STATUS_GRAPHICS_DATASET_IS_EMPTY              ((NTSTATUS)0x401E034B)
#define STATUS_GRAPHICS_NO_MORE_ELEMENTS_IN_DATASET   ((NTSTATUS)0x401E034C)
#define NT_BIEN(s) ((NTSTATUS)(s) >= 0)

/* ---- lo básico del núcleo NT (forma de x64) ---- */
typedef struct { USHORT Length, MaximumLength; uint32_t r_; WCHAR *Buffer; } UNICODE_STRING;
typedef struct { USHORT Length, MaximumLength; uint32_t r_; char  *Buffer; } ANSI_STRING;
typedef struct LISTA { struct LISTA *Flink, *Blink; } LIST_ENTRY;
typedef struct { UCHAR Type, r1, Size, r2; LONG SignalState; LIST_ENTRY Espera; } CABECERA; /* 24 */
typedef CABECERA KEVENT;
typedef struct { union { NTSTATUS Status; PVOID p; }; ULONG_PTR Information; } IO_STATUS_BLOCK;
typedef struct MDL_ {
    struct MDL_ *Next; int16_t Size, MdlFlags; uint32_t r_; PVOID Process;
    PVOID MappedSystemVa, StartVa; ULONG ByteCount, ByteOffset;   /* y detrás, los marcos */
} MDL;
typedef struct { ULONG Data1; USHORT Data2, Data3; UCHAR Data4[8]; } GUID;
typedef struct { ULONG LowPart; LONG HighPart; } LUID;
typedef struct { LONG left, top, right, bottom; } RECT;

/* la lista de recursos que el PnP le da al driver (empaquetada a 4) */
#pragma pack(push, 4)
typedef struct {
    UCHAR Type, ShareDisposition; USHORT Flags;
    union {
        struct { FISICA Start; ULONG Length; } Memory;
        struct { ULONG Level, Vector; ULONG_PTR Affinity; } Interrupt;
    } u;
} RECURSO;                                             /* 20 octetos */
typedef struct {
    ULONG Count;                                       /* 1 */
    ULONG InterfaceType, BusNumber;                    /* PCIBus = 5 */
    USHORT Version, Revision; ULONG N;
    RECURSO r[8];
} LISTA_RECURSOS;
#pragma pack(pop)
#define REC_PUERTO 1
#define REC_INTERRUPCION 2
#define REC_MEMORIA 3

/* ---- la «máquina»: de dónde salen el PCI, las BAR y la memoria de DMA.
 * Hay dos: Linux (el banco de pruebas: /sys y hugepages) y Hispa-64 (la
 * llamada del núcleo; etapa W1). ---- */
struct maquina {
    const char *nombre;
    int   (*conf_lee)(unsigned despl, void *b, unsigned n);
    int   (*conf_pon)(unsigned despl, const void *b, unsigned n);
    void *(*mapea)(FISICA f, uint64_t n);              /* registros de una BAR, sin caché */
    FISICA (*fisica)(const void *v);                   /* la dirección física de memoria nuestra */
    int nbar; struct { FISICA f; uint64_t n; int es_io; } bar[6];
    unsigned char *arena; size_t arena_n;              /* memoria fija y con física conocida */
    size_t trozo_seguido;                              /* lo que va seguido de verdad (2 MB) */
    struct { unsigned ancho, alto, paso; FISICA f; } arranque;  /* la pantalla del firmware, si la lleva esta tarjeta */
    unsigned pantalla_an, pantalla_al;                 /* lo que mide la pantalla del sistema ahora (0: no se sabe) */
    uint64_t memoria;                                  /* la del equipo, en octetos (0: no se sabe) */
    int   (*pci_lee)(unsigned bus, unsigned df, unsigned despl, void *b, unsigned n);   /* la configuración PCI de cualquier aparato (NULL: solo la de la tarjeta) */
    long  (*puerto)(unsigned puerto, int tam, int escribe, uint32_t v);   /* un puerto de E/S por el núcleo (NULL: directo) */
    int   (*guarda)(const char *nombre, const void *d, size_t n);         /* un archivo en la memoria de pruebas (NULL: no hay) */
    long  (*ints)(int cuantos);                         /* [W3] poner las interrupciones por mensaje de la tarjeta (hasta «cuantos» mensajes; 0: quitarlas): modo << 8 | cuántos (modo 1 MSI, 2 MSI-X), 0 si no hay (NULL: no hay) */
    long  (*int_espera)(unsigned ms);                   /* [W3] esperar una interrupción: qué mensajes han llegado (un bit cada uno), 0 si se acaba el plazo, < 0 si falla */
    int   (*estado)(const char *texto);                 /* [W3] publicar el estado (un texto), para quien lo pida (NULL: no hay) */
    int   (*acpi)(void *pedido, unsigned n);            /* [W2] un pedido al ACPI de la tarjeta (acpi/hispa64/wddm_acpi.h), por el núcleo (NULL: no hay); 0 bien */
};
extern struct maquina *maq;
int  maq_linux(unsigned fabricante, unsigned aparato);  /* 0 bien */
int  maq_seca(unsigned fab, unsigned apa, unsigned subsis, unsigned rev, size_t arena);   /* una tarjeta de mentira, sin nada detrás */
void maq_seca_acpi(void);                              /* y con aparato en ACPI (\_SB.PCI0.PEG0.PEGP), _ROM y _DSM de mentira */
/* lo de la tarjeta al registro y al PnP: del .inf, los valores de su modelo (ntreg.c); devuelve cuántos */
int  wd_tarjeta(const char *servicio, const char *inf, unsigned bus, unsigned df);
/* Hispa-64 (la llamada 660): apuntarse (y quedar enjaulado), las tarjetas
 * de pantalla que hay, y tomar una con «arena» octetos de memoria seguida */
long wd660(long op, long a, long b, long c, long d);
int  maq_hispa_apunta(void);
int  maq_hispa_guarda(const char *nombre, const void *d, size_t n);
int  maq_hispa_tarjeta(int k, unsigned *fab, unsigned *apa, unsigned *clase);   /* bus << 8 | df, o -1 */
int  maq_hispa(int bdf, size_t arena);
/* los archivos leídos antes de enjaularse (el .sys, el .inf...): wd_abre los
 * da de la memoria; si no están, del disco (el banco de pruebas) */
int  wd_precarga(const char *ruta);                     /* 0 bien */
FILE *wd_abre(const char *ruta);
const unsigned char *wd_octetos(const char *ruta, size_t *n);   /* NULL si no está precargado */
const unsigned char *wd_octetos_nombre(const char *nombre, size_t *n);   /* por su nombre sin carpeta, sin distinguir mayúsculas */
void wd_azar(void *d, size_t n);
/* [W2] el ACPI de la tarjeta para el driver (ntacpi.c) */
NTSTATUS nt_acpi(ULONG codigo, unsigned char *t, ULONG nent, ULONG cabe, ULONG_PTR *puesto);
NTSTATUS nt_acpi_pedido(ULONG codigo, const void *ent, ULONG nent, void *sal, ULONG cabe, ULONG_PTR *puesto, const char *por);   /* como lo manda el driver: entrada y salida aparte */
int  nt_acpi_aparato(void);
void nt_acpi_resumen(void);
extern int dx_sin_msi, dx_sondeo;                       /* [W3] sin interrupciones por mensaje (se sondea, como antes); y sondear además por si acaso */
extern volatile int dx_pide_parar; extern char dx_tarjeta[160];
const char *dx_interrupciones(void);                    /* [W3] lo de las interrupciones, en una frase */
const char *dx_vallas(void);                            /* [W10] las vallas (lo que la tarjeta dice que ha acabado) y las esperas, en una frase */
int  dx_estado(char *t, size_t cabe, int decir);       /* [W3] lo que el driver cuenta de la tarjeta ahora (temperatura...), en una línea; 0 si no dice nada */
int  wd_completo_sigue(const char *tarjeta, unsigned segundos);   /* [W3] el driver completo se queda en marcha (0: hasta que se pida parar) */
void dx_memoria_resumen(void);                         /* la memoria que el driver ha pedido por dxgkrnl, en una línea */
int  dx_prueba(void);                                  /* (--prueba) las de dxgkrnl sin driver: cuántas mal */
void nt_reg_resumen(void);
void nt_acpi_prueba(void);
/* lo dicho, guardado en memoria; wd_guarda lo deja en WDDM.TXT (maq->guarda) */
void wd_guarda(void);

/* ---- el registro de lo que pasa ---- */
extern int wd_vigila;                                   /* 1: con la memoria vigilada (qué toca el driver de lo que se le da) */
void nt_vigila(void *p, size_t n, const char *nombre);
extern int wd_charla;                                   /* 0 lo justo, 1 todo, 2 y lo que dice el driver */
void wd_di(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void wd_traza(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void wd_muere(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void wd_letras(char *d, size_t cabe, const WCHAR *w, size_t n);   /* UTF-16 a texto */

/* ---- la arena ---- */
void *ar_pide(size_t n, size_t alin, int seguido);
void  ar_suelta(void *p);
size_t ar_usado(void);
size_t ar_mide(const void *p);

/* ---- el cargador de PE ---- */
struct imagen {
    unsigned char *base; size_t tam; uint64_t base_pedida;
    PVOID entrada;
    int n_imp, n_faltan, n_compromiso;
    char nombre[64];
    void **imp_dinamica; int n_dinamicas;               /* las pedidas por su nombre al correr (MmGetSystemRoutineAddress) */
    char **imp_nombre; unsigned *imp_cuenta;           /* de cada importación: su nombre y las veces que el driver la ha llamado */
};
extern int wd_ultimas;                                 /* cuántas de las últimas llamadas se dicen al acabar */
extern volatile int pe_ultima;                         /* la última importación llamada (su índice), o -1 */
void pe_ultimas(struct imagen *im, int cuantas);       /* las últimas llamadas, por orden */
extern struct imagen *pe_im; void pe_ultimas_ya(int cuantas);
void *pe_paso_nombre(const char *nombre, void *destino);
void pe_usadas(struct imagen *im);                     /* dice cuáles ha usado el driver */
int  nt_compromiso(const char *nombre);                /* 1 si la que damos es «de compromiso» */
int  nt_es_dato(const char *nombre);                   /* 1 si lo que se exporta con ese nombre es un dato, no una función */
typedef void *(*busca_fn)(const char *dll, const char *nombre);
int  pe_carga(const char *ruta, struct imagen *im, busca_fn busca, int solo_mirar);
extern const char *pe_error;

/* ---- ntoskrnl y HAL ---- */
void *nt_busca(const char *dll, const char *nombre);
void  nt_hilo_prepara(void);                            /* GS: el KPCR de mentira, en cada hilo */
void  nt_inicia(void);
void  nt_imagen(void *base, size_t tam);
void  nt_imagen2(struct imagen *im);                    /* y con sus importaciones: para decir en cuál iba si falla */
int   nt_registro_inf(const char *ruta_inf);            /* las claves HKR del .inf */
void  nt_registro_pon(const char *nombre, ULONG v);
extern int nt_n_exporta;
int   nt_prueba(void);                                  /* las pruebas sin driver: cuántas mal */
/* lo que el driver pide por \Device\DxgKrnl (displib): lo atiende dxgk.c */
NTSTATUS dx_control(ULONG codigo, PVOID sal, ULONG cabe, ULONG_PTR *puesto);
KIRQL nt_irql(void); void nt_pon_irql(KIRQL q);

/* ---- dxgkrnl mínimo: solo pantalla ---- */
struct modo { unsigned ancho, alto, paso; };
int  dx_arranca(struct imagen *im, const char *servicio);        /* DriverEntry … StartDevice; 0 bien, 1 es un driver completo, -1 mal */
int  dx_modos(struct modo *m, int cabe);                         /* los que ofrece el driver */
int  dx_pon_modo(unsigned ancho, unsigned alto);                 /* CommitVidPn */
int  dx_pinta(const void *px, unsigned ancho, unsigned alto, unsigned paso,
              int x0, int y0, int x1, int y1);                   /* PresentDisplayOnly */
void dx_para(void);
extern char dx_resumen[512];
extern const char *wd_paso;                             /* en qué paso va (para decirlo si se pasa el tiempo) */
void wd_completo_para(void);
extern NTSTATUS dx_entrada;                              /* lo que devolvió DriverEntry */
int  wd_completo(struct imagen *im, const char *servicio, const char *inf);   /* un driver completo (W2) */
#endif
