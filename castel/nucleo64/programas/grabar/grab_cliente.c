/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/grab_cliente.c - lo que usan los programas para
 * hablar con el servicio GRABAD (graba64.h; docs/64/HISPA-64.md, sección 78). */
#define _GNU_SOURCE
#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "graba64.h"

const char *gr_error_texto(int e)
{
    switch (e) {
    case GE_BIEN: return "Hecho";
    case GE_SIN_UNIDAD: return "No hay ninguna grabadora de CD o DVD en este equipo.";
    case GE_DENEGADO: return "No se ha dado permiso para grabar.";
    case GE_OCUPADA: return "La grabadora está ocupada con otro trabajo.";
    case GE_FALLO: return "No se puede.";
    case GE_SIN_RESPUESTA: return "Nadie ha contestado a la pregunta de grabar.";
    case GE_PEDIDO: return "Petición no válida.";
    case -100: return "El servicio de la grabadora (GRABAD) no contesta.";
    }
    return "Error desconocido.";
}

int gr_conecta(void)
{
    struct sockaddr_un d;
    socklen_t n;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    memset(&d, 0, sizeof d);
    d.sun_family = AF_UNIX;
    memcpy(d.sun_path + 1, GRABA_ENCHUFE, sizeof GRABA_ENCHUFE - 1);
    n = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + sizeof GRABA_ENCHUFE - 1);
    if (connect(fd, (struct sockaddr *)&d, n) < 0) { close(fd); return -1; }
    return fd;
}

static int todo(int fd, void *d, size_t n)
{
    uint8_t *p = d;
    while (n) {
        ssize_t r = read(fd, p, n);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

int gr_pide(int fd, uint32_t orden, uint32_t a, uint32_t b, const void *datos, uint32_t n, int fd_pasa,
            void *resp, uint32_t cabe, uint32_t *largo)
{
    struct gs_pedido p = { orden, a, b, n };
    struct gs_respuesta r;
    struct iovec v[2];
    struct msghdr m;
    union { struct cmsghdr c; char b[CMSG_SPACE(sizeof(int))]; } ctl;
    uint32_t resto;
    if (largo) *largo = 0;
    memset(&m, 0, sizeof m);
    v[0].iov_base = &p; v[0].iov_len = sizeof p;
    v[1].iov_base = (void *)datos; v[1].iov_len = n;
    m.msg_iov = v;
    m.msg_iovlen = n ? 2 : 1;
    if (fd_pasa >= 0) {
        memset(&ctl, 0, sizeof ctl);
        m.msg_control = ctl.b;
        m.msg_controllen = sizeof ctl.b;
        ctl.c.cmsg_level = SOL_SOCKET;
        ctl.c.cmsg_type = SCM_RIGHTS;
        ctl.c.cmsg_len = CMSG_LEN(sizeof(int));
        memcpy(CMSG_DATA(&ctl.c), &fd_pasa, sizeof(int));
    }
    if (sendmsg(fd, &m, MSG_NOSIGNAL) != (ssize_t)(sizeof p + n)) return -100;
    if (todo(fd, &r, sizeof r)) return -100;
    if (r.largo > 64u << 20) return -100;
    resto = r.largo;
    if (resp && cabe) {
        uint32_t k = resto < cabe ? resto : cabe;
        if (todo(fd, resp, k)) return -100;
        resto -= k;
        if (largo) *largo = k;
    }
    while (resto) {
        char basura[512];
        uint32_t k = resto < sizeof basura ? resto : (uint32_t)sizeof basura;
        if (todo(fd, basura, k)) return -100;
        resto -= k;
    }
    return r.estado;
}
