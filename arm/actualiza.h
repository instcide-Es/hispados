/* actualiza.h - la carga por red firmada de Hispa-ARM (0.0.7): el formato
 * del paquete, el sello del núcleo, el mapa de memoria fijo, el bloque de
 * traspaso (paquete.c: no toca el hierro, se prueba en el anfitrión) y lo que
 * sí lo toca (actualiza.c: recibir, comprobar, el vigilante y el salto).
 * El diseño, en docs/ARM.md («Carga por red firmada»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_ACTUALIZA_H
#define HISPA_ACTUALIZA_H
#include "hispa.h"

/* ---- El mapa de memoria FIJO (sin MMU) ----
 * K-6: no es de palabra. enlace.ld lleva ASSERT(__pila_cima <= 0x00880000);
 * el receptor cuenta los octetos contra PAQ_CABECERA + PAQ_IMAGEN_MAX; el
 * trampolín vuelve a mirar destino + tamaño en memoria <= MAPA_NUCLEO_FIN
 * aunque venga firmado.
 *   0x00000000-0x0007FFFF  el armstub del firmware y donde esperan los
 *                          núcleos 1-3: Hispa-ARM no escribe aquí (la pila
 *                          está ENCIMA del BSS, no debajo de 0x80000)
 *   0x00080000-0x0087FFFF  el núcleo (imagen + BSS + pila): 8 MiB como mucho
 *   0x00F00000-0x00F00FFF  el bloque de traspaso
 *   0x00F01000-0x00F01FFF  el trampolín
 *   0x01000000-0x01100FFF  el búfer de recepción (cabecera + 1 MiB) */
#define MAPA_NUCLEO      0x00080000u
#define MAPA_NUCLEO_FIN  0x00880000u
#define MAPA_TRASPASO    0x00F00000u
#define MAPA_TRAMPOLIN   0x00F01000u
#define MAPA_TRAMPOLIN_FIN 0x00F02000u
#define MAPA_BUFER       0x01000000u
#define MAPA_BUFER_FIN   0x01101000u

/* ---- El paquete: cabecera de 256 octetos + la imagen (kernel8.img) ---- */
#define PAQ_CABECERA    256u
#define PAQ_FIRMADO     192u		/* lo de la cabecera que va firmado */
#define PAQ_IMAGEN_MIN  1024u
#define PAQ_IMAGEN_MAX  (1u << 20)
#define PAQ_MEMORIA_MAX (MAPA_NUCLEO_FIN - MAPA_NUCLEO)	/* 8 MiB */
#define PAQ_FORMATO     1
#define PAQ_TIPO_NUCLEO 1
#define PAQ_PLACA_RPI3  0x00283700u	/* BCM2837: Pi 3B y 3B+ */
#define PAQ_ARQ_AARCH64 1
#define PAQ_ALG_ED25519 1
/* lo que se firma: esta etiqueta (con su cero) ‖ cabecera[0..192) ‖ imagen */
#define PAQ_ETIQUETA    "Hispa-ARM nucleo 1"
#define PAQ_ETIQUETA_N  19u

/* desplazamientos de la cabecera (todo en «pequeño», el orden de ARM) */
#define PAQ_O_MAGIA     0	/* 8: "HISPAARM" */
#define PAQ_O_FORMATO   8	/* u16 */
#define PAQ_O_TIPO      10	/* u16 */
#define PAQ_O_PLACA     12	/* u32 */
#define PAQ_O_ARQ       16	/* u16 */
#define PAQ_O_ALG       18	/* u16 */
#define PAQ_O_VERSION   20	/* 3 x u16 */
#define PAQ_O_RES1      26	/* 6: ceros */
#define PAQ_O_SERIE     32	/* u64 */
#define PAQ_O_TAM       40	/* u32 */
#define PAQ_O_CARGA     44	/* u32 */
#define PAQ_O_MEMORIA   48	/* u32 */
#define PAQ_O_RES2      52	/* 4: ceros */
#define PAQ_O_HUELLA    56	/* 8 */
#define PAQ_O_SHA512    64	/* 64 */
#define PAQ_O_NOMBRE    128	/* 32 */
#define PAQ_O_RES3      160	/* 32: ceros */
#define PAQ_O_FIRMA     192	/* 64 */

typedef struct {
	u16 mayor, menor, parche;
	u64 serie;
	u32 tam, memoria;
	u8 huella[8];
	char nombre[33];	/* ya filtrado: solo letras visibles */
} Paquete;

/* por qué se rechaza una cabecera */
enum {
	PAQ_BIEN = 0, PAQ_MAL_MAGIA, PAQ_MAL_FORMATO, PAQ_MAL_TIPO, PAQ_MAL_PLACA,
	PAQ_MAL_ARQ, PAQ_MAL_ALG, PAQ_MAL_RESERVADO, PAQ_MAL_PEQUENA, PAQ_MAL_GRANDE,
	PAQ_MAL_CARGA, PAQ_MAL_MEMORIA, PAQ_MAL_NOMBRE, PAQ_MAL_SERIE,
};
/* valida la cabecera ENTERA salvo la huella de la clave y la firma (eso es de
 * quien tiene las claves); serie_mia: la del núcleo en marcha. Rellena *p solo
 * si devuelve PAQ_BIEN. No lee más allá de c[0..256). */
int paquete_cabecera(const u8 *c, u64 serie_mia, Paquete *p);
/* el motivo, en español, para decírselo al cliente (c: la cabecera rechazada) */
void paquete_motivo(char *b, int n, int motivo, const u8 *c, u64 serie_mia, const char *version_mia);

/* ---- El sello: en la imagen, en SELLO_DESPLAZAMIENTO (0x80040 ya cargada) ---- */
#define SELLO_DESPLAZAMIENTO 0x40u
#define SELLO_LARGO          64u
typedef struct {
	u16 protocolo;		/* el de traspaso que pide para entrar en caliente */
	u32 placa;
	u64 serie;
	u16 mayor, menor, parche, arq;
	u32 memoria, imagen;	/* lo que ocupa en memoria y lo que mide la imagen */
} Sello;
int sello_lee(const u8 *imagen, u32 tam, Sello *s);		/* 1 si está */
/* 0 si el sello y la cabecera dicen lo mismo; si no, qué no cuadra (texto) */
const char *sello_cuadra(const Sello *s, const Paquete *p);

/* ---- El bloque de traspaso (K-7: quien lo lee no se lo cree a ciegas) ---- */
#define TRASPASO_MAGIA  0x58454B4150534948ULL	/* "HISPAKEX", leído en «pequeño» */
#define TRASPASO_LARGO  96u
#define PLAZO_OMISION   300u			/* segundos para «actualiza confirma» */
#define PLAZO_MIN       60u
#define PLAZO_MAX       900u
typedef struct {
	u64 serie_de;			/* el núcleo que saltó */
	u16 de_mayor, de_menor, de_parche;
	u64 serie_a;			/* el que entra */
	u16 a_mayor, a_menor, a_parche;
	u32 ip;				/* quién pidió «actualiza arranca» */
	u32 plazo;			/* segundos para confirmar */
	u64 dtb;			/* el árbol de dispositivos (0: no hay) */
	u32 dtb_tam;
	int en_prueba;			/* con el vigilante armado, sin confirmar */
} Traspaso;
void traspaso_escribe(u8 *b, const Traspaso *t);	/* TRASPASO_LARGO octetos */
/* 1 si el bloque es bueno (magia, protocolo, largo y CRC; que la serie «a» sea
 * la del núcleo que lo lee lo mira quien llama). Aun siendo bueno: el plazo se
 * recorta a 60-900 y un árbol que no cabe en la RAM (ram_fin) se deja en 0.
 * Si no es bueno (o b es 0), *t queda con el plazo por omisión y EN PRUEBA
 * (nunca «no pasa nada»: el vigilante ya está armado). */
int traspaso_lee(const u8 *b, Traspaso *t, u64 ram_fin);

u32 crc32_calcula(const u8 *d, usize n);		/* el de zlib/Ethernet */
u32 plazo_recorta(u32 s);				/* a 60-900; 0 = por omisión */
/* S-6: ¿[dir, dir+tam) pisa alguna zona del mapa fijo? Devuelve su nombre o 0 */
const char *mapa_pisa(u64 dir, u64 tam);
/* el tamaño de un árbol de dispositivos (su «totalsize»), o 0 si no lo es */
u32 dtb_tamano(const u8 *dtb);
void hex_texto(char *b, int n, const u8 *d, int cuantos);
static inline u16 le16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static inline u32 le32(const u8 *p) { return p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static inline u64 le64(const u8 *p) { return le32(p) | ((u64)le32(p + 4) << 32); }

/* ---- actualiza.c: lo que toca el hierro ---- */
const char *dwc2_para_del_todo(void);	/* dwc2.c (K-5): 0 si el USB queda parado de verdad; si no, el motivo */
/* remoto.c: lo que el receptor necesita de la sesión */
void remoto_dice(const char *f, ...);	/* a quien está dentro, y que salga ya */
void remoto_echa(void);			/* cerrar la sesión (K-2) */
void remoto_despide(void);		/* cerrarla y esperar a que salga el FIN (antes de saltar) */
void remoto_tira_entrada(void);		/* lo llegado y sin leer, fuera */
int  remoto_pendientes(void);		/* octetos llegados y sin leer */
void remoto_toca(void);			/* la inactividad cuenta desde ahora */
u32  remoto_ip_num(void);		/* la dirección de quien está dentro (0: nadie) */
void actualiza_inicia(u64 magia, u64 bloque, u64 dtb);	/* al arrancar (principal) */
void actualiza_configura(void);		/* tras la serie y cmdline.txt: lo dice; hispa.actualiza, .prueba, .vigilante */
void actualiza_orden(int narg, char **arg);		/* «actualiza …» */
void actualiza_vigilante_orden(int narg, char **arg);	/* «vigilante [sí|no]» */
void actualiza_segundo(u64 seg);	/* cada segundo, DESDE EL BUCLE PRINCIPAL: el vigilante y los plazos */
void actualiza_paso_arranque(const char *donde);	/* los puntos FIJOS del arranque (K-1) */
void actualiza_paso_tarjeta(void);		/* mientras se lee la tarjeta (K-1, T-1) */
int  actualiza_binario(void);		/* 1: lo que llega por la remota va al receptor */
int  actualiza_octetos(const u8 *d, int n);	/* lo llegado en modo binario; devuelve lo gastado */
int  actualiza_por_rematar(void);	/* han llegado los t octetos justos: falta comprobar */
void actualiza_remata(void);		/* comprobar lo recibido (o cerrar si sobran octetos) */
void actualiza_sesion_cerrada(void);	/* la remota se ha ido */
void actualiza_antes_de_parar(void);	/* «apaga»: parar el vigilante (K-10) */
int  actualiza_en_prueba(u32 *quedan);
int  actualiza_en_caliente(void);
int  actualiza_claves_de_pruebas(void);
int  actualiza_respaldo(void);		/* (etapa 2) corre la copia que NO es la estable (la estable, estropeada), con aviso */
int  actualiza_aviso(void);		/* (etapa 2) hay un aviso del arranque con dos copias sin quitar */

/* claves.c: las dos claves públicas, juntas detrás de su marca (A-1) */
#define N_CLAVES 2
typedef struct {
	char marca[16];			/* «HISPA-CLAVES-1» y dos ceros */
	u8 publica[N_CLAVES][32];	/* la principal y la de reserva */
} BloqueClaves;
extern const BloqueClaves bloque_claves;
extern const int claves_son_de_pruebas;
u64  actualiza_dtb(void);		/* el árbol que vale (el de x0, o el del traspaso comprobado) */
void actualiza_linea(char *b, int n);	/* para la pantalla: «0.0.7, serie 7 (de la tarjeta)» */

#endif
