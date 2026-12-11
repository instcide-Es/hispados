/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/uvc.h - Hispa-64, la cámara: lo que hay que
 * saber de las cámaras USB (la clase de vídeo de USB, «UVC»), sin nada del
 * sistema: ni reserva memoria ni llama a nadie, para poder probarlo entero
 * fuera (pruebas_camara64.sh) y usarlo luego en el servicio de la cámara.
 *
 * Escrito desde cero para Hispa según las normas públicas: «USB Device
 * Class Definition for Video Devices» 1.5 (USB-IF; lo mismo vale para las
 * 1.0 y 1.1), sus anexos de formatos («Uncompressed Payload» y «Motion-JPEG
 * Payload») e ITU-T T.81 (JPEG; las tablas de Huffman de su anexo K).
 * Estudiado antes: cómo lo resuelve SOMA (github.com/mlalejandre/x86-soma,
 * src/core/uvc.c, MIT), del que se ha aprendido el orden del trabajo y qué
 * fallos de las cámaras hay que aguantar; no lleva código suyo.
 *
 * Las cuatro cosas que hace:
 *   1. cam_lee_descriptor   qué ofrece la cámara: sus modos (formato, tamaño
 *                           y ritmos) y sus caminos (por dónde manda el
 *                           vídeo: los ajustes isócronos, o a granel)
 *   2. cam_elige, cam_trato_*, cam_camino_para   qué pedirle y cómo
 *   3. cam_juntador_*       hacer tramas con los paquetes que van llegando
 *   4. cam_mjpeg_*, cam_yuy2_a_rgb   dejar la trama lista para verse */
#ifndef HISPA_CAMARA_UVC_H
#define HISPA_CAMARA_UVC_H
#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------ 1. lo que ofrece */
#define CAM_MAX_MODOS 48
#define CAM_MAX_RITMOS 8
#define CAM_MAX_CAMINOS 24

#define CAM_MJPEG 1                 /* comprimido, una imagen JPEG por trama */
#define CAM_CRUDO 2                 /* sin comprimir (YUY2, NV12...) */

/* Un modo: un formato con un tamaño. Los ritmos, en unidades de 100 ns entre
 * imagen e imagen (333.333 = 30 por segundo). */
struct cam_modo {
    uint8_t interfaz;               /* la interfaz de vídeo que lo da */
    uint8_t clase;                  /* CAM_MJPEG o CAM_CRUDO */
    uint8_t formato, tamano;        /* los números con los que lo conoce la cámara */
    uint8_t bits;                   /* por punto (solo los crudos) */
    char letras[5];                 /* «MJPG», «YUY2», «NV12»... */
    uint16_t ancho, alto;
    uint32_t trama_max;             /* lo más que ocupa una trama, según la cámara */
    uint32_t ritmo_serie;
    uint8_t n_ritmos;               /* 0: cualquiera entre ritmo_min y ritmo_max, de ritmo_paso en ritmo_paso */
    uint32_t ritmos[CAM_MAX_RITMOS];
    uint32_t ritmo_min, ritmo_max, ritmo_paso;
};

/* Un camino: una variante de la interfaz de vídeo con su extremo de entrada. */
struct cam_camino {
    uint8_t interfaz, variante, extremo;
    uint8_t granel;                 /* 1: a granel; 0: isócrono */
    uint8_t intervalo;
    uint16_t paquete;               /* el tamaño de paquete tal como lo declara */
    uint32_t octetos;               /* lo que cabe por microtrama (el paquete por sus transacciones) */
};

struct cam_camara {
    uint16_t version;               /* 0x0100, 0x0110, 0x0150 */
    uint8_t hay_control, interfaz_control;
    /* la «cámara» de dentro (el terminal de entrada de tipo cámara [3.7.2.3]): su número y los mandos que
     * dice tener (bmControls: el bit 1, el modo de exposición; el 2, la prioridad de la exposición automática;
     * el 3, el tiempo de exposición...). 0 si no lo hay */
    uint8_t terminal_camara;
    uint32_t mandos_camara;
    /* la unidad de proceso [3.7.2.5]: su número y los mandos de la imagen que dice tener (bmControls: el bit 0, el
     * brillo; el 1, el contraste; el 3, la saturación...). 0 si no la hay */
    uint8_t unidad_proceso;
    uint32_t mandos_proceso;
    uint16_t n_modos, n_caminos;
    uint16_t modos_fuera, caminos_fuera;        /* los que no han cabido en las listas */
    struct cam_modo modos[CAM_MAX_MODOS];
    struct cam_camino caminos[CAM_MAX_CAMINOS];
};

/* Lee el descriptor de configuración entero (n octetos). Devuelve cuántos
 * modos ha encontrado: 0 es que ahí no hay cámara. Nunca lee fuera de d. */
int cam_lee_descriptor(const uint8_t *d, size_t n, struct cam_camara *c);

/* ------------------------------------------------------------ 2. qué pedir */
#define CAM_SOLO_MJPEG 0
#define CAM_MEJOR_MJPEG 1           /* y si no hay, crudo */
#define CAM_SOLO_CRUDO 2

struct cam_pedido {
    uint16_t ancho, alto;
    uint16_t por_segundo;           /* 0: el ritmo de serie del modo */
    uint8_t crudo;                  /* CAM_SOLO_MJPEG, CAM_MEJOR_MJPEG o CAM_SOLO_CRUDO */
};
struct cam_eleccion {
    int modo;                       /* el índice en cam_camara.modos */
    uint32_t ritmo;
};
/* El modo que más se parece a lo pedido (de los crudos, solo YUY2, que es el
 * que se sabe pintar). 0 si hay; -1 si ninguno vale. */
int cam_elige(const struct cam_camara *c, const struct cam_pedido *p, struct cam_eleccion *e);

/* El trato con la cámara (las peticiones «probe» y «commit» de la norma):
 * se le escribe lo que se quiere, ella contesta con lo que da. */
struct cam_trato {
    uint8_t formato, tamano;
    uint32_t ritmo;
    uint32_t trama_max;             /* (contesta la cámara) */
    uint32_t paquete_max;           /* (contesta la cámara) octetos por microtrama o por envío */
};
size_t cam_trato_largo(uint16_t version);       /* 26, 34 o 48 octetos, según la norma de la cámara */
/* Escribe el trato en b; devuelve su largo, o 0 si no cabe. */
size_t cam_trato_escribe(uint8_t *b, size_t cabe, uint16_t version, const struct cam_trato *t);
/* Lee lo que contesta la cámara. 0 bien; -1 si es demasiado corto. */
int cam_trato_lee(const uint8_t *b, size_t n, struct cam_trato *t);
/* El camino isócrono de esa interfaz que menos ocupa de los que dan
 * «octetos» por microtrama; si ninguno llega, el mayor. -1 si no hay. */
int cam_camino_para(const struct cam_camara *c, uint8_t interfaz, uint32_t octetos);

/* ------------------------------------------------------------ 3. las tramas */
#define CAM_NADA 0                  /* la trama sigue a medias */
#define CAM_TRAMA 1                 /* hay una trama entera en j->trama (j->largo octetos) */
#define CAM_ROTA 2                  /* una trama se ha tenido que tirar */

struct cam_juntador {
    uint8_t *sitio[2];              /* dos sitios: en uno se junta y en el otro queda la última entera */
    uint32_t cabe;
    uint32_t esperado;              /* crudo: lo que mide una trama; 0: MJPEG (se mira que empiece y acabe) */
    int en;                         /* el sitio en el que se junta */
    uint32_t lleva;
    uint8_t fid, empezada, rota;
    const uint8_t *trama;           /* la última entera; vale hasta la siguiente */
    uint32_t largo;
    struct {
        uint32_t paquetes, vacios, cabeceras_malas, con_error;
        uint32_t tramas, rotas, cortas, largas;
    } cuenta;
};
void cam_juntador_prepara(struct cam_juntador *j, uint8_t *sitio_a, uint8_t *sitio_b, uint32_t cabe, uint32_t esperado);
/* Un paquete tal como llega del extremo (con su cabecera). */
int cam_juntador_paquete(struct cam_juntador *j, const uint8_t *p, size_t n);

/* ------------------------------------------------------------ 4. para verla */
#define CAM_TABLAS_LARGO 432        /* lo que ocupan las cuatro tablas de Huffman de serie */

/* ¿Es una imagen JPEG entera (empieza y acaba como debe)? */
int cam_mjpeg_entera(const uint8_t *d, size_t n);
/* Las cuatro tablas de Huffman de serie (T.81, anexo K), cada una en su
 * segmento. s tiene que tener CAM_TABLAS_LARGO octetos. Devuelve lo escrito. */
size_t cam_tablas_huffman(uint8_t *s);
/* Las cámaras mandan el MJPEG sin tablas de Huffman: copia la imagen en s
 * poniéndoselas (si ya las trae, la copia igual). Devuelve lo que ocupa en
 * s; -1 si no es un JPEG; -2 si no cabe. */
long cam_mjpeg_con_tablas(const uint8_t *e, size_t n, uint8_t *s, size_t cabe);
/* YUY2 a puntos 0x00RRGGBB. paso: los puntos de cada fila de la salida. */
void cam_yuy2_a_rgb(const uint8_t *yuy, uint32_t ancho, uint32_t alto, uint32_t *puntos, uint32_t paso);

#endif
