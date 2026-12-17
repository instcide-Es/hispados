/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/uvc.c - Hispa-64, la cámara: la lógica de las
 * cámaras USB (ver uvc.h: qué es, de qué normas sale y qué se estudió).
 * Los apartados entre corchetes son de «USB Device Class Definition for
 * Video Devices» 1.5 y de sus anexos de formatos. */
#include "uvc.h"

/* ------------------------------------------------------------ menudencias */
static uint32_t de16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t de32(const uint8_t *p) { return de16(p) | (de16(p + 2) << 16); }
static void a16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void a32(uint8_t *p, uint32_t v) { a16(p, v); a16(p + 2, v >> 16); }
static void borra(void *sitio, size_t n)
{
    uint8_t *p = sitio;
    while (n--) *p++ = 0;
}
static void lleva_a(uint8_t *a, const uint8_t *de, size_t n)
{
    while (n--) *a++ = *de++;
}

/* ------------------------------------------------------------ 1. el descriptor */
/* los tipos de descriptor de USB y los subtipos de la clase de vídeo [A.4 a A.6] */
#define D_INTERFAZ 0x04
#define D_EXTREMO 0x05
#define D_DE_CLASE 0x24
#define CLASE_VIDEO 0x0E
#define SUB_CONTROL 1
#define SUB_VIDEO 2
#define VC_CABECERA 0x01
#define VC_TERMINAL_ENTRADA 0x02
#define VC_UNIDAD_PROCESO 0x05
#define TT_CAMARA 0x0201
#define VS_FORMATO_CRUDO 0x04
#define VS_TAMANO_CRUDO 0x05
#define VS_FORMATO_MJPEG 0x06
#define VS_TAMANO_MJPEG 0x07

/* por dónde va la lectura */
struct lectura {
    int video;                      /* 0: fuera de la clase de vídeo; SUB_CONTROL; SUB_VIDEO */
    uint8_t interfaz, variante;
    /* el formato del que cuelgan los tamaños que vengan */
    uint8_t clase, formato, bits;
    char letras[5];
};

/* un formato sin comprimir [Uncompressed Payload, 3.1.1] o MJPEG [Motion-JPEG Payload, 3.1.1] */
static void formato_nuevo(struct lectura *l, const uint8_t *p, uint32_t largo, uint8_t subtipo)
{
    l->clase = 0;
    if (subtipo == VS_FORMATO_MJPEG && largo >= 11) {
        l->clase = CAM_MJPEG; l->formato = p[3]; l->bits = 0;
        l->letras[0] = 'M'; l->letras[1] = 'J'; l->letras[2] = 'P'; l->letras[3] = 'G'; l->letras[4] = 0;
    } else if (subtipo == VS_FORMATO_CRUDO && largo >= 27) {
        l->clase = CAM_CRUDO; l->formato = p[3]; l->bits = p[21];
        for (int i = 0; i < 4; i++) {           /* las cuatro primeras letras del identificador */
            uint8_t x = p[5 + i];
            l->letras[i] = (x >= 0x20 && x < 0x7F) ? (char)x : '?';
        }
        l->letras[4] = 0;
    }
}

/* un tamaño [3.2.1 de los dos anexos: la misma forma] */
static void tamano_nuevo(struct cam_camara *c, const struct lectura *l, const uint8_t *p, uint32_t largo)
{
    if (largo < 26) return;
    uint32_t ancho = de16(p + 5), alto = de16(p + 7);
    if (!ancho || !alto) return;
    if (c->n_modos >= CAM_MAX_MODOS) { if (c->modos_fuera < 0xFFFF) c->modos_fuera++; return; }
    struct cam_modo *m = &c->modos[c->n_modos];
    borra(m, sizeof *m);
    m->interfaz = l->interfaz; m->clase = l->clase; m->formato = l->formato; m->tamano = p[3]; m->bits = l->bits;
    for (int i = 0; i < 5; i++) m->letras[i] = l->letras[i];
    m->ancho = (uint16_t)ancho; m->alto = (uint16_t)alto;
    m->trama_max = de32(p + 17);
    m->ritmo_serie = de32(p + 21);
    uint32_t cuantos = p[25];
    if (cuantos == 0) {                         /* continuo: mínimo, máximo y paso */
        if (largo >= 38) { m->ritmo_min = de32(p + 26); m->ritmo_max = de32(p + 30); m->ritmo_paso = de32(p + 34); }
        if (!m->ritmo_min || m->ritmo_max < m->ritmo_min) { m->ritmo_min = m->ritmo_max = m->ritmo_serie; m->ritmo_paso = 0; }
    } else {
        for (uint32_t i = 0; i < cuantos && 26 + 4 * i + 4 <= largo; i++) {
            uint32_t r = de32(p + 26 + 4 * i);
            if (!r) continue;
            if (!m->ritmo_min || r < m->ritmo_min) m->ritmo_min = r;
            if (r > m->ritmo_max) m->ritmo_max = r;
            if (m->n_ritmos < CAM_MAX_RITMOS) m->ritmos[m->n_ritmos++] = r;
        }
        if (!m->n_ritmos) m->ritmo_min = m->ritmo_max = m->ritmo_serie;
    }
    if (!m->ritmo_serie) m->ritmo_serie = m->ritmo_min;
    if (!m->ritmo_serie) return;                /* ni un ritmo que valga: no se apunta */
    c->n_modos++;
}

/* un extremo de la interfaz de vídeo: solo los de entrada, isócronos (en las variantes 1 en adelante) o a granel */
static void extremo_nuevo(struct cam_camara *c, const struct lectura *l, const uint8_t *p, uint32_t largo)
{
    if (largo < 7 || !(p[2] & 0x80)) return;
    uint32_t tipo = p[3] & 3, paquete = de16(p + 4);
    if (tipo != 1 && tipo != 2) return;
    if (tipo == 1 && l->variante == 0) return;
    if (c->n_caminos >= CAM_MAX_CAMINOS) { if (c->caminos_fuera < 0xFFFF) c->caminos_fuera++; return; }
    struct cam_camino *k = &c->caminos[c->n_caminos++];
    borra(k, sizeof *k);
    k->interfaz = l->interfaz; k->variante = l->variante; k->extremo = p[2];
    k->granel = tipo == 2; k->intervalo = p[6]; k->paquete = (uint16_t)paquete;
    /* en alta velocidad, los bits 11 y 12 dicen cuántas transacciones más por microtrama [USB 2.0, 9.6.6] */
    k->octetos = k->granel ? paquete : (paquete & 0x7FF) * (1 + ((paquete >> 11) & 3));
}

int cam_lee_descriptor(const uint8_t *d, size_t n, struct cam_camara *c)
{
    struct lectura l;
    size_t por = 0;
    borra(c, sizeof *c);
    borra(&l, sizeof l);
    while (n - por >= 2) {
        const uint8_t *p = d + por;
        uint32_t largo = p[0], tipo = p[1];
        if (largo < 2 || largo > n - por) break;            /* roto: hasta aquí */
        if (tipo == D_INTERFAZ) {
            l.video = 0; l.clase = 0;
            if (largo >= 9 && p[5] == CLASE_VIDEO && (p[6] == SUB_CONTROL || p[6] == SUB_VIDEO)) {
                l.video = p[6]; l.interfaz = p[2]; l.variante = p[3];
                if (l.video == SUB_CONTROL && !c->hay_control) { c->hay_control = 1; c->interfaz_control = p[2]; }
            }
        } else if (tipo == D_DE_CLASE && largo >= 3 && l.video == SUB_CONTROL) {
            if (p[2] == VC_CABECERA && largo >= 5 && !c->version) c->version = (uint16_t)de16(p + 3);
            else if (p[2] == VC_TERMINAL_ENTRADA && largo >= 15 && de16(p + 4) == TT_CAMARA && !c->terminal_camara && p[3]) {
                /* [3.7.2.3] bControlSize octetos de bmControls desde el 15 */
                uint32_t k, n_m = p[14];
                c->terminal_camara = p[3];
                for (k = 0; k < n_m && k < 4 && 15 + k < largo; k++) c->mandos_camara |= (uint32_t)p[15 + k] << (8 * k);
            } else if (p[2] == VC_UNIDAD_PROCESO && largo >= 9 && !c->unidad_proceso && p[3]) {
                /* [3.7.2.5] bControlSize (el octavo) octetos de bmControls desde el noveno */
                uint32_t k, n_m = p[7];
                c->unidad_proceso = p[3];
                for (k = 0; k < n_m && k < 4 && 8 + k < largo; k++) c->mandos_proceso |= (uint32_t)p[8 + k] << (8 * k);
            }
        } else if (tipo == D_DE_CLASE && largo >= 3 && l.video == SUB_VIDEO) {
            uint8_t subtipo = p[2];
            if (subtipo == VS_FORMATO_CRUDO || subtipo == VS_FORMATO_MJPEG) formato_nuevo(&l, p, largo, subtipo);
            else if ((subtipo == VS_TAMANO_CRUDO && l.clase == CAM_CRUDO) || (subtipo == VS_TAMANO_MJPEG && l.clase == CAM_MJPEG))
                tamano_nuevo(c, &l, p, largo);
            else if (subtipo > VS_TAMANO_MJPEG && subtipo != 0x0D) l.clase = 0;     /* otro formato (H.264...): sus tamaños no son nuestros */
        } else if (tipo == D_EXTREMO && l.video == SUB_VIDEO) {
            extremo_nuevo(c, &l, p, largo);
        }
        por += largo;
    }
    return c->n_modos;
}

/* ------------------------------------------------------------ 2. qué pedir */
static uint64_t lejos(uint64_t a, uint64_t b) { return a > b ? a - b : b - a; }

static uint32_t ritmo_de(const struct cam_modo *m, uint32_t querido)
{
    if (!querido) return m->ritmo_serie;
    if (m->n_ritmos) {
        uint32_t mejor = m->ritmos[0];
        for (int i = 1; i < m->n_ritmos; i++) {
            uint64_t a = lejos(m->ritmos[i], querido), b = lejos(mejor, querido);
            if (a < b || (a == b && m->ritmos[i] < mejor)) mejor = m->ritmos[i];    /* a igual distancia, el más rápido */
        }
        return mejor;
    }
    if (querido <= m->ritmo_min) return m->ritmo_min;
    if (querido >= m->ritmo_max) return m->ritmo_max;
    if (!m->ritmo_paso) return m->ritmo_min;
    return m->ritmo_min + (querido - m->ritmo_min) / m->ritmo_paso * m->ritmo_paso;
}

static int es_yuy2(const struct cam_modo *m)
{
    return m->letras[0] == 'Y' && m->letras[1] == 'U' && m->letras[2] == 'Y' && m->letras[3] == '2';
}

int cam_elige(const struct cam_camara *c, const struct cam_pedido *p, struct cam_eleccion *e)
{
    uint64_t pedida = (uint64_t)p->ancho * p->alto;
    /* primero entre los MJPEG (si se admiten); si no sale nada, entre los crudos (si se admiten) */
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        int clase = vuelta == 0 ? CAM_MJPEG : CAM_CRUDO, mejor = -1;
        uint64_t distancia = 0;
        if (clase == CAM_MJPEG && p->crudo == CAM_SOLO_CRUDO) continue;
        if (clase == CAM_CRUDO && p->crudo == CAM_SOLO_MJPEG) continue;
        for (int i = 0; i < c->n_modos; i++) {
            const struct cam_modo *m = &c->modos[i];
            if (m->clase != clase || (clase == CAM_CRUDO && !es_yuy2(m))) continue;
            uint64_t esta = (uint64_t)m->ancho * m->alto;
            uint64_t dist = lejos(esta, pedida);
            if (m->ancho == p->ancho && m->alto == p->alto) dist = 0;
            else dist++;                                    /* solo el tamaño exacto vale cero */
            if (mejor < 0 || dist < distancia
                || (dist == distancia && esta > (uint64_t)c->modos[mejor].ancho * c->modos[mejor].alto)) {   /* a igual distancia, el mayor */
                mejor = i; distancia = dist;
            }
        }
        if (mejor >= 0) {
            e->modo = mejor;
            e->ritmo = ritmo_de(&c->modos[mejor], p->por_segundo ? 10000000u / p->por_segundo : 0);
            return 0;
        }
    }
    return -1;
}

/* el bloque del trato [4.3.1.1, tabla 4-75]: 26 octetos en la 1.0, 34 en la 1.1 y 48 en la 1.5 */
size_t cam_trato_largo(uint16_t version)
{
    if (version >= 0x0150) return 48;
    if (version >= 0x0110) return 34;
    return 26;
}

size_t cam_trato_escribe(uint8_t *b, size_t cabe, uint16_t version, const struct cam_trato *t)
{
    size_t largo = cam_trato_largo(version);
    if (cabe < largo) return 0;
    borra(b, largo);
    a16(b, 0x0001);                 /* bmHint: el ritmo es lo que no se toca */
    b[2] = t->formato;
    b[3] = t->tamano;
    a32(b + 4, t->ritmo);
    a32(b + 18, t->trama_max);
    a32(b + 22, t->paquete_max);
    return largo;
}

int cam_trato_lee(const uint8_t *b, size_t n, struct cam_trato *t)
{
    if (n < 26) return -1;
    t->formato = b[2];
    t->tamano = b[3];
    t->ritmo = de32(b + 4);
    t->trama_max = de32(b + 18);
    t->paquete_max = de32(b + 22);
    return 0;
}

int cam_camino_para(const struct cam_camara *c, uint8_t interfaz, uint32_t octetos)
{
    int justo = -1, mayor = -1;
    for (int i = 0; i < c->n_caminos; i++) {
        const struct cam_camino *k = &c->caminos[i];
        if (k->interfaz != interfaz || k->granel) continue;
        if (mayor < 0 || k->octetos > c->caminos[mayor].octetos) mayor = i;
        if (k->octetos >= octetos && (justo < 0 || k->octetos < c->caminos[justo].octetos)) justo = i;
    }
    return justo >= 0 ? justo : mayor;
}

/* ------------------------------------------------------------ 3. las tramas */
/* la cabecera de cada paquete [2.4.3.3]: su largo y sus bits */
#define CAB_FID 0x01                /* cambia con cada trama */
#define CAB_FIN 0x02                /* el último paquete de la trama */
#define CAB_PTS 0x04                /* lleva la hora de la imagen (4 octetos) */
#define CAB_SCR 0x08                /* lleva el reloj de origen (6 octetos) */
#define CAB_ERROR 0x40

void cam_juntador_prepara(struct cam_juntador *j, uint8_t *sitio_a, uint8_t *sitio_b, uint32_t cabe, uint32_t esperado)
{
    borra(j, sizeof *j);
    j->sitio[0] = sitio_a; j->sitio[1] = sitio_b;
    j->cabe = cabe; j->esperado = esperado;
}

/* se acaba la trama que se estaba juntando: o queda entera o se tira */
static int cierra(struct cam_juntador *j)
{
    int que = CAM_NADA;
    if (j->empezada && (j->lleva || j->rota)) {
        int buena = !j->rota && j->lleva > 0;
        if (buena && j->esperado) {
            if (j->lleva < j->esperado) { buena = 0; j->cuenta.cortas++; }
        } else if (buena && !cam_mjpeg_entera(j->sitio[j->en], j->lleva)) {
            buena = 0; j->cuenta.cortas++;
        }
        if (buena) {
            j->trama = j->sitio[j->en]; j->largo = j->lleva;
            j->en = !j->en;
            j->cuenta.tramas++;
            que = CAM_TRAMA;
        } else {
            j->cuenta.rotas++;
            que = CAM_ROTA;
        }
    }
    j->empezada = 0; j->rota = 0; j->lleva = 0;
    return que;
}

int cam_juntador_paquete(struct cam_juntador *j, const uint8_t *p, size_t n)
{
    int que = CAM_NADA, otra;
    j->cuenta.paquetes++;
    if (n == 0) { j->cuenta.vacios++; return CAM_NADA; }    /* una microtrama sin nada: normal */
    uint32_t cabecera = p[0], bits = n >= 2 ? p[1] : 0;
    uint32_t minima = 2 + ((bits & CAB_PTS) ? 4 : 0) + ((bits & CAB_SCR) ? 6 : 0);
    if (n < 2 || cabecera < minima || cabecera > n) {
        j->cuenta.cabeceras_malas++;
        if (j->empezada) j->rota = 1;                       /* no se sabe de qué trama era: la que hay, a tirar */
        return CAM_NADA;
    }
    uint8_t fid = bits & CAB_FID;
    if (j->empezada && fid != j->fid) que = cierra(j);      /* ha cambiado de trama sin avisar del final */
    if (!j->empezada) { j->empezada = 1; j->fid = fid; }
    if (bits & CAB_ERROR) { j->cuenta.con_error++; j->rota = 1; }
    size_t datos = n - cabecera;
    if (datos == 0 && !(bits & CAB_FIN)) {
        j->cuenta.vacios++;
        if (!j->lleva && !j->rota) j->empezada = 0;         /* solo cabecera, sin trama a medias: como si no hubiera llegado */
        return que;
    }
    if (datos && !j->rota) {
        uint32_t tope = j->esperado && j->esperado < j->cabe ? j->esperado : j->cabe;
        if (datos > tope - j->lleva) { j->cuenta.largas++; j->rota = 1; }
        else { lleva_a(j->sitio[j->en] + j->lleva, p + cabecera, datos); j->lleva += (uint32_t)datos; }
    }
    if ((bits & CAB_FIN) || (j->esperado && !j->rota && j->lleva == j->esperado)) {
        otra = cierra(j);
        if (otra != CAM_NADA) que = otra;
    }
    return que;
}

/* ------------------------------------------------------------ 4. para verla */
/* los marcadores de JPEG que hacen falta [T.81, tabla B.1] */
#define M_SOI 0xD8
#define M_EOI 0xD9
#define M_SOS 0xDA
#define M_DHT 0xC4

int cam_mjpeg_entera(const uint8_t *d, size_t n)
{
    if (n < 4 || d[0] != 0xFF || d[1] != M_SOI) return 0;
    while (n > 4 && d[n - 1] == 0x00) n--;                  /* hay cámaras que rellenan con ceros al final */
    return d[n - 2] == 0xFF && d[n - 1] == M_EOI;
}

/* Las tablas de Huffman «típicas» de T.81 (anexo K.3.3): cuántos códigos hay
 * de cada largo (de 1 a 16 bits) y los valores, en orden. Son las que usa
 * todo MJPEG que no trae las suyas. */
struct tabla {
    uint8_t cual;                   /* clase (0: DC; 1: AC) << 4 | número (0: luminancia; 1: color) */
    uint8_t n_valores;
    uint8_t largos[16];
    const uint8_t *valores;
};
static const uint8_t V_DC[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
static const uint8_t V_AC_LUZ[162] = {
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71,
    0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72,
    0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37,
    0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
    0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83,
    0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3,
    0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3,
    0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA
};
static const uint8_t V_AC_COLOR[162] = {
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22,
    0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1,
    0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x35, 0x36,
    0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
    0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A,
    0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A,
    0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA,
    0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
    0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA
};
static const struct tabla TABLAS[4] = {
    { 0x00, 12, { 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0 }, V_DC },                 /* K.3: DC de la luminancia */
    { 0x01, 12, { 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0 }, V_DC },                 /* K.4: DC del color */
    { 0x10, 162, { 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 125 }, V_AC_LUZ },          /* K.5: AC de la luminancia */
    { 0x11, 162, { 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 119 }, V_AC_COLOR },        /* K.6: AC del color */
};

size_t cam_tablas_huffman(uint8_t *s)
{
    size_t por = 0;
    for (int i = 0; i < 4; i++) {
        const struct tabla *t = &TABLAS[i];
        uint32_t largo = 2 + 1 + 16 + t->n_valores;         /* el segmento, sin el marcador [T.81, B.2.4.2] */
        s[por++] = 0xFF; s[por++] = M_DHT;
        s[por++] = (uint8_t)(largo >> 8); s[por++] = (uint8_t)largo;
        s[por++] = t->cual;
        lleva_a(s + por, t->largos, 16); por += 16;
        lleva_a(s + por, t->valores, t->n_valores); por += t->n_valores;
    }
    return por;
}

long cam_mjpeg_con_tablas(const uint8_t *e, size_t n, uint8_t *s, size_t cabe)
{
    size_t por = 2, barrido = 0;
    int con_tablas = 0;
    if (n < 4 || e[0] != 0xFF || e[1] != M_SOI) return -1;
    /* los segmentos de antes del barrido (SOS): ¿hay alguno de tablas de Huffman? */
    while (!barrido) {
        if (n - por < 2 || e[por] != 0xFF) return -1;
        uint8_t m = e[por + 1];
        if (m == 0xFF) { por++; continue; }                 /* relleno */
        if (m == M_SOS) { barrido = por; break; }
        if (m == M_EOI) return -1;                          /* se acaba sin imagen */
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { por += 2; continue; }      /* sin largo */
        if (n - por < 4) return -1;
        size_t largo = ((size_t)e[por + 2] << 8) | e[por + 3];
        if (largo < 2 || largo > n - por - 2) return -1;
        if (m == M_DHT) con_tablas = 1;
        por += 2 + largo;
    }
    if (con_tablas) {
        if (n > cabe) return -2;
        lleva_a(s, e, n);
        return (long)n;
    }
    if (cabe < CAM_TABLAS_LARGO || n > cabe - CAM_TABLAS_LARGO) return -2;
    lleva_a(s, e, barrido);
    size_t puestas = cam_tablas_huffman(s + barrido);
    lleva_a(s + barrido + puestas, e + barrido, n - barrido);
    return (long)(n + puestas);
}

/* YUY2 [Uncompressed Payload, 2.2]: cada cuatro octetos, dos puntos: Y0 U Y1 V.
 * A RGB con los números de JPEG (BT.601 de rango entero), en coma fija de 16 bits. */
static uint32_t entre_0_y_255(int32_t v) { return v < 0 ? 0u : v > 255 ? 255u : (uint32_t)v; }
static uint32_t punto(int32_t y, int32_t u, int32_t v)
{
    int32_t r = y + ((91881 * v + 32768) >> 16);
    int32_t g = y - ((22554 * u + 46802 * v + 32768) >> 16);
    int32_t b = y + ((116130 * u + 32768) >> 16);
    return entre_0_y_255(r) << 16 | entre_0_y_255(g) << 8 | entre_0_y_255(b);
}

void cam_yuy2_a_rgb(const uint8_t *yuy, uint32_t ancho, uint32_t alto, uint32_t *puntos, uint32_t paso)
{
    for (uint32_t fila = 0; fila < alto; fila++) {
        const uint8_t *e = yuy + (size_t)fila * ancho * 2;
        uint32_t *s = puntos + (size_t)fila * paso;
        for (uint32_t x = 0; x + 1 < ancho; x += 2, e += 4) {
            int32_t u = e[1] - 128, v = e[3] - 128;
            s[x] = punto(e[0], u, v);
            s[x + 1] = punto(e[2], u, v);
        }
        if (ancho & 1) s[ancho - 1] = punto(e[0], e[1] - 128, 0);      /* ancho impar: el último, sin su pareja */
    }
}
