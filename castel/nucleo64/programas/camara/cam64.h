/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/cam64.h - La cámara de Hispa-64
 * (docs/64/HISPA-64.md, sección 75): las llamadas 640 a 649 del núcleo
 * (castel/nucleo64/usbcam64.cas), que usa el servicio (CAMARAD, camarad.c);
 * la 648 y la 649, el escritorio (VENTANAS: el permiso y el aviso); y lo
 * que se dicen el servicio y los programas (la Cámara, camara.c; la prueba,
 * mcamsrv.c) por el enchufe de Unix «\0hispa-camara». */
#ifndef HISPA64_CAM64_H
#define HISPA64_CAM64_H
#include <stdint.h>

/* ---------------------------------------------------------------- el núcleo */
#define SYS_CAM_APUNTA 640      /* (CAMARAD) soy el servicio -> 0 */
#define SYS_CAM_INFO 641        /* la cámara, struct cam_info * -> cuántas hay */
#define SYS_CAM_DESCRIPTOR 642  /* la cámara, adónde, cuánto cabe -> lo que mide */
#define SYS_CAM_CONTROL 643     /* cámara | tipo << 8 | petición << 16; valor | índice << 16 | largo << 32; los datos */
#define SYS_CAM_ENCENDER 644    /* cámara | variante << 8 | extremo << 16 | paquete << 24 | intervalo << 40 | ráfaga << 48 | mult << 56; octetos por intervalo (USB 3); para qué proceso */
#define SYS_CAM_RECIBE 645      /* adónde, cuánto cabe, ms -> los octetos ([largo de 16 bits][paquete]...; 0xFFFF: algo perdido) */
#define SYS_CAM_APAGAR 646
#define SYS_CAM_PERMISO 647     /* (CAMARAD) el proceso, ms -> 1 lo tiene; -13 no; -110 nadie contesta */
#define SYS_CAM_ESCRITORIO 648  /* (VENTANAS) 0, struct cam_pide * -> 1 hay quien pide; 1, el proceso, sí o no */
#define SYS_CAM_ESTADO 649      /* (cualquiera) struct cam_nucleo *, el nombre de quien la usa (32) */

static inline long cam_sc(long n, long a, long b, long c)
{
    long r;
    __asm__ __volatile__("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return r;
}

struct cam_info {
    uint16_t fabricante, producto, version, aparato;
    uint32_t cambios;
    uint8_t velocidad;          /* 1 plena, 3 alta, 4 súper (las del xHCI) */
    uint8_t control, flujo;     /* sus interfaces */
    uint8_t granel;             /* su extremo a granel (0: no tiene) */
    uint32_t descriptor;        /* lo que mide */
    uint32_t reserva;
    char nombre[40];
};

struct cam_pide {               /* quién pide permiso para usar la cámara */
    uint64_t proceso, usuario;
    char nombre[32];
    char ruta[256];
};

struct cam_nucleo {
    uint64_t servicio, camaras, encendida, para, paquetes, perdidos, pide, encendida_ns;
};

/* ---------------------------------------------------------------- el servicio */
#define CAM_ENCHUFE "hispa-camara"      /* (abstracto: con un 0 delante) */

#define CO_ESTADO 1             /* -> struct cs_estado */
#define CO_ENCENDER 2           /* a: ancho | alto << 16; b: por segundo (0: lo de serie); c: CAM_MEJOR_MJPEG... -> struct cs_encendida */
#define CO_APAGAR 3
#define CO_TRAMA 4              /* a: la última vista; b: ms de espera (hasta 2000) -> struct cs_trama y la imagen */
#define CO_POCA_LUZ 5           /* (quien la tiene encendida) con poca luz: a = 1, más clara (la cámara baja el ritmo para
                                 * dar más luz a cada imagen); 0, más fluida (el ritmo no baja); 2, solo preguntar
                                 * -> uint32_t: lo que queda (1 o 0). CE_PEDIDO si la cámara no deja elegir */
#define CO_CAMARAS 6            /* las cámaras enchufadas -> struct cs_camaras */
#define CO_ELIGE 7              /* a: la cámara (su «indice» en cs_camaras) con la que se trabaja desde ahora -> nada.
                                 * CE_OCUPADA si está encendida (apagarla antes); CE_SIN_CAMARA si no está */
#define CO_MANDOS 8             /* (quien la tiene encendida) los mandos de la imagen -> struct cs_mandos */
#define CO_MANDO 9              /* (quien la tiene encendida) a: CM_BRILLO...; b: el valor (int32_t) -> struct cs_mandos.
                                 * CE_PEDIDO si la cámara no tiene ese mando */

#define CE_BIEN 0
#define CE_SIN_CAMARA -1        /* no hay cámara */
#define CE_DENEGADO -2          /* el usuario ha dicho que no */
#define CE_OCUPADA -3           /* la está usando otro programa */
#define CE_FALLO -4             /* la cámara no se deja */
#define CE_SIN_RESPUESTA -5     /* nadie ha contestado a la pregunta del permiso */
#define CE_APAGADA -6           /* ya no está encendida (se ha quitado el permiso o la cámara) */
#define CE_PEDIDO -7            /* no se entiende lo pedido */

#define CF_MJPEG 1              /* una imagen JPEG entera (con sus tablas de Huffman) */
#define CF_YUY2 2               /* sin comprimir: dos octetos por punto */

struct cs_pedido { uint32_t orden, a, b, c; };
struct cs_respuesta { uint32_t orden; int32_t estado; uint32_t largo, reserva; };

#define CS_MAX_MODOS 48
struct cs_modo { uint16_t ancho, alto; uint8_t formato, por_segundo; uint16_t reserva; };
struct cs_estado {
    uint32_t hay;               /* cámaras */
    uint16_t fabricante, producto;
    char nombre[40];
    uint32_t encendida;         /* 1: la tiene alguien */
    uint32_t tuya;              /* 1: la tiene quien pregunta */
    uint32_t n_modos;
    struct cs_modo modos[CS_MAX_MODOS];
    uint32_t usuario;           /* con qué usuario corre el servicio (no el administrador) */
    uint32_t elegida;           /* el «indice» de la cámara de la que se habla (cs_camaras) */
};
struct cs_encendida { uint32_t ancho, alto, formato, por_segundo; };

/* las cámaras enchufadas (el núcleo lleva dos a la vez) */
#define CS_MAX_CAMARAS 4
struct cs_camara { uint16_t fabricante, producto; uint32_t indice; char nombre[40]; };
struct cs_camaras { uint32_t n, elegida; struct cs_camara c[CS_MAX_CAMARAS]; };

/* los mandos de la imagen: los de la unidad de proceso de la propia cámara [UVC 1.5, 4.2.2.3], así no se gasta
 * procesador en retocar cada imagen. Solo los que ofrece la cámara (hay = 1); los valores, como ella los cuenta */
#define CM_BRILLO 0
#define CM_CONTRASTE 1
#define CM_SATURACION 2
#define CM_N 3
struct cs_mando { int32_t min, max, serie, paso, ahora; uint32_t hay; };
struct cs_mandos { struct cs_mando m[CM_N]; };
struct cs_trama {
    uint32_t numero, ancho, alto, formato;
    uint64_t ns;                /* cuándo llegó (el reloj que no retrocede) */
    uint32_t rotas, reserva;    /* las tramas tiradas desde que se encendió */
};

const char *cam_error_texto(int estado);
/* (los programas) cam_cliente.c */
unsigned cam_enchufe(void *sockaddr_un);                                /* el nombre del enchufe; da su largo */
int cam_conecta(void);                                                  /* el descriptor, o -1 */
int cam_pide(int fd, uint32_t orden, uint32_t a, uint32_t b, uint32_t c,
             void *resp, uint32_t cabe, uint32_t *largo);               /* el estado de la respuesta (CE_...); -100 si se corta */
/* una trama nueva: en *d (de malloc; crece si hace falta) y *cabe. 1 hay; 0 aún no; < 0 CE_... */
int cam_trama(int fd, uint32_t vista, uint32_t ms, struct cs_trama *t, uint8_t **d, uint32_t *cabe);
#endif
