/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/cam_cliente.c - Hispa-64, la cámara: lo que usan
 * los programas (la Cámara, la prueba) para hablar con el servicio CAMARAD
 * por su enchufe de Unix (cam64.h). */
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "cam64.h"

const char *cam_error_texto(int estado)
{
    switch (estado) {
    case CE_BIEN: return "bien";
    case CE_SIN_CAMARA: return "No hay ninguna cámara.";
    case CE_DENEGADO: return "No se ha dado permiso para usar la cámara.";
    case CE_OCUPADA: return "Otro programa está usando la cámara.";
    case CE_FALLO: return "La cámara no responde.";
    case CE_SIN_RESPUESTA: return "Nadie ha contestado a la pregunta del permiso.";
    case CE_APAGADA: return "La cámara se ha apagado.";
    case CE_PEDIDO: return "El servicio de la cámara no ha entendido lo pedido.";
    case -100: return "El servicio de la cámara no está en marcha.";
    }
    return "La cámara ha fallado.";
}

int cam_conecta(void)
{
    struct sockaddr_un d;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    if (connect(fd, (struct sockaddr *)&d, cam_enchufe(&d)) < 0) { close(fd); return -1; }
    return fd;
}

/* el nombre del enchufe del servicio (abstracto), en d; da su largo. (Las
 * pruebas en Linux: otro nombre, con CAM_ENCHUFE_PRUEBA.) */
unsigned cam_enchufe(void *donde)
{
    struct sockaddr_un *d = donde;
    const char *n = CAM_ENCHUFE;
#ifdef CAM_ANFITRION
    if (getenv("CAM_ENCHUFE_PRUEBA")) n = getenv("CAM_ENCHUFE_PRUEBA");
#endif
    size_t l = strlen(n);
    if (l > sizeof d->sun_path - 2) l = sizeof d->sun_path - 2;
    memset(d, 0, sizeof *d);
    d->sun_family = AF_UNIX;
    memcpy(d->sun_path + 1, n, l);
    return (unsigned)(offsetof(struct sockaddr_un, sun_path) + 1 + l);
}

static int todo(int fd, void *b, size_t n, int escribe)
{
    uint8_t *p = b;
    while (n) {
        ssize_t r = escribe ? write(fd, p, n) : read(fd, p, n);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return -1;
        p += r; n -= (size_t)r;
    }
    return 0;
}

static int tira(int fd, uint32_t n)
{
    uint8_t b[512];
    while (n) {
        uint32_t m = n > sizeof b ? (uint32_t)sizeof b : n;
        if (todo(fd, b, m, 0)) return -1;
        n -= m;
    }
    return 0;
}

int cam_pide(int fd, uint32_t orden, uint32_t a, uint32_t b, uint32_t c, void *resp, uint32_t cabe, uint32_t *largo)
{
    struct cs_pedido p = { orden, a, b, c };
    struct cs_respuesta r;
    if (largo) *largo = 0;
    if (todo(fd, &p, sizeof p, 1) || todo(fd, &r, sizeof r, 0)) return -100;
    uint32_t n = r.largo < cabe ? r.largo : cabe;
    if (n && todo(fd, resp, n, 0)) return -100;
    if (r.largo > n && tira(fd, r.largo - n)) return -100;
    if (largo) *largo = n;
    return r.estado;
}

int cam_trama(int fd, uint32_t vista, uint32_t ms, struct cs_trama *t, uint8_t **d, uint32_t *cabe)
{
    struct cs_pedido p = { CO_TRAMA, vista, ms, 0 };
    struct cs_respuesta r;
    if (todo(fd, &p, sizeof p, 1) || todo(fd, &r, sizeof r, 0)) return -100;
    if (r.estado != 1 || r.largo < sizeof *t) {
        if (r.largo && tira(fd, r.largo)) return -100;
        return r.estado == 1 ? CE_PEDIDO : r.estado;
    }
    if (todo(fd, t, sizeof *t, 0)) return -100;
    uint32_t n = r.largo - (uint32_t)sizeof *t;
    if (n > *cabe || !*d) {
        if (n > 64u << 20) { tira(fd, n); return CE_PEDIDO; }
        uint8_t *x = realloc(*d, n + 16);
        if (!x) { tira(fd, n); return CE_FALLO; }
        *d = x; *cabe = n + 16;
    }
    if (n && todo(fd, *d, n, 0)) return -100;
    t->reserva = n;                 /* (aquí, lo que mide la imagen) */
    return 1;
}
