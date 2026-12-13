/* k32.h - WIN32.BIN: lo que comparten las partes de KERNEL32 (kernel32.c,
 * archivos.c): los objetos (HANDLE) y unas pocas funciones.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef K32_H
#define K32_H
enum { O_LIBRE, O_ARCHIVO, O_CONSOLA_ENT, O_CONSOLA_SAL, O_BUSQUEDA, O_EVENTO, O_MUTEX, O_SEMAFORO, O_HILO, O_PROCESO, O_MAPA, O_CAMBIOS,
	O_HILO_FUERA,           /* (HL-ANTOLOGÍA) el hilo principal de un proceso lanzado (CreateProcess) */
	O_INSTANTANEA,          /* (HL-ANTOLOGÍA) CreateToolhelp32Snapshot */
	O_COLA_TEMP };          /* (HL-ANTOLOGÍA) CreateTimerQueue */
typedef struct {
	int tipo;
	u32 fd;                 /* el manejador del núcleo */
	u32 a, b;               /* según el tipo */
	u32 codigo, hecho;
	void *f, *arg;
	char patron[64];        /* (búsquedas) */
	u32 escribe;            /* abierto para escribir */
	char *ruta;             /* (REPACK) los archivos: la ruta entera con la que se abrieron (en el montón) */
	/* (AUDITORÍA 0.8.26, [3] y [4]) DuplicateHandle da el mismo número con
	 * una cuenta más (dups): CloseHandle lo cierra de verdad con la última.
	 * Un archivo puesto como entrada o salida (SetStdHandle) comparte su fd
	 * con el original: «usos» cuenta los dos, y el fd se cierra con el último */
	u32 dups;
	u32 *usos;
	volatile u32 uso;       /* (0.8.29) el cerrojo de la E/S del archivo: 0 libre, 1 tomado, 2 y alguien espera */
} Obj;
/* (REPACK) Eran 96, en una tabla fija: unarc.dll de FreeArc pide más de
 * 200 semáforos para los búferes de cada método de un archivo .arc (y los
 * «repack» encadenan varios), y al quedarse sin HANDLE la extracción fallaba.
 * Ahora, hasta 15360 (los HANDLE, de 0x1000 a 0xF000: por debajo de 0x10000),
 * en trozos de 256 que se piden al montón según hacen falta */
#define MAX_OBJ 15360
#define OBJ_TROZO 256
extern Obj *obj_trozos[MAX_OBJ / OBJ_TROZO];
extern Obj obj_vacio;
/* el objeto número i (uno vacío, si su trozo aún no se ha pedido) */
static inline Obj *obj_n(u32 i) { Obj *t = obj_trozos[i / OBJ_TROZO]; return t ? &t[i % OBJ_TROZO] : &obj_vacio; }
#define objs_(i) (*obj_n(i))
HANDLE nuevo_obj(int tipo);
int obj_suelta_fd(Obj *o);     /* (0.8.28) archivos.c */
Obj *obj(HANDLE h);
void cerrar_todo(void);
void hilo_cierra(Obj *o);      /* (JUEGOS) hilos.c */
int sinc_cierra(Obj *o);
extern int hilo_n;
extern u32 tls_usados[2];
int entrada_de(const char *ruta, Entrada *en, char *largo);
BOOL WINAPI SetCurrentDirectoryA(const char *d);
void *recurso(HMODULE h, const char *tipo, const char *nombre, u32 *tam);
void de_w(char *d, const WCHAR *s, u32 cabe);
void a_w(WCHAR *d, const char *s, u32 cabe);
u16 a_uni(u8 c);
u8 de_uni(u16 w);
#endif
