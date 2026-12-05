#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pasa_seguro.py ORIGEN DESTINO [BASE]
# Copia (como root) un archivo que ha subido otro usuario a una carpeta que ese
# usuario puede tocar, SIN SEGUIR NUNCA un enlace (auditoría 04/12/2026): cada
# trozo de la ruta POR DEBAJO DE BASE se abre desde el anterior con O_NOFOLLOW
# (si alguien cambia una carpeta o el archivo por un enlace a mitad, falla en
# vez de seguirlo); BASE (la carpeta de las subidas, que pone root) se resuelve
# entera, así que un enlace de administración en ella (/www -> /srv/www) vale.
# Sin BASE, desde «/». El archivo tiene que ser normal y con un solo nombre.
# (Auditoría 05/12/2026, tras DeepSeek) Se copia desde ESE descriptor a un
# temporal en la carpeta de destino (comprobando cada escritura, con fsync),
# se le da su nombre sin pisar nada (link; si ya hay uno, DESTINO.1, .2...: una
# re-subida o dos informes el mismo día ya no se atascan) y solo entonces se
# borra el original; si algo falla a mitad, el temporal se borra y el original
# se queda para la vez siguiente. (El destino es de root: no lo toca nadie más.)
# Sale 0 si lo ha pasado, 2 si lo ha rechazado, 3 si ha fallado la copia.
import os, stat, sys


def abre_ruta(ruta, base):
    ruta = os.path.abspath(ruta)
    if base:
        # (lo que sigue a la base, tal como viene o ya resuelta; luego se abre
        # la base resuelta y, desde ella, el resto sin seguir enlaces)
        resto = None
        for b in (os.path.abspath(base).rstrip('/'), os.path.realpath(base).rstrip('/')):
            if ruta.startswith(b + '/'):
                resto = ruta[len(b):]
                break
        if resto is None:
            raise OSError(0, 'fuera de la base')
        d = os.open(os.path.realpath(base), os.O_RDONLY | os.O_DIRECTORY)
    else:
        d = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
        resto = ruta
    partes = [p for p in resto.split('/') if p]
    if not partes or '..' in partes:
        os.close(d)
        raise OSError(0, 'ruta rara')
    for p in partes[:-1]:
        n = os.open(p, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=d)
        os.close(d)
        d = n
    return d, partes[-1]


def escribe_todo(g, b):
    v = memoryview(b)
    while v:
        n = os.write(g, v)
        if n <= 0:
            raise OSError(0, 'escritura corta')
        v = v[n:]


def main():
    if len(sys.argv) not in (3, 4):
        print('uso: pasa_seguro.py ORIGEN DESTINO [BASE]')
        return 2
    origen, destino = sys.argv[1], sys.argv[2]
    base = sys.argv[3] if len(sys.argv) == 4 else ''
    try:
        d, nombre = abre_ruta(origen, base)
    except OSError as e:
        print('RECHAZADO (enlace o ruta rara): %s (%s)' % (origen, e.strerror))
        return 2
    try:
        f = os.open(nombre, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=d)
    except OSError as e:
        print('RECHAZADO (enlace o ruta rara): %s (%s)' % (origen, e.strerror))
        os.close(d)
        return 2
    st = os.fstat(f)
    if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1:
        print('RECHAZADO (no es un archivo normal o tiene más de un nombre): %s' % origen)
        os.close(f); os.close(d)
        return 2
    dd = os.open(os.path.dirname(os.path.abspath(destino)), os.O_RDONLY | os.O_DIRECTORY)
    final = os.path.basename(destino)
    tmp = '.pasa-%d-%s' % (os.getpid(), os.urandom(4).hex())
    g = None
    puesto = None
    try:
        g = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=dd)
        while True:
            b = os.read(f, 1 << 16)
            if not b:
                break
            escribe_todo(g, b)
        if os.geteuid() == 0:
            os.fchown(g, 0, 0)                  # (en las pruebas sin root, de quien las corre)
        os.fchmod(g, 0o644)
        os.fsync(g)
        os.close(g)
        g = None
        for i in range(100):
            n = final if i == 0 else '%s.%d' % (final, i)
            try:
                os.link(tmp, n, src_dir_fd=dd, dst_dir_fd=dd, follow_symlinks=False)
                puesto = n
                break
            except FileExistsError:
                continue
        if puesto is None:
            raise OSError(0, 'ya están %s y de %s.1 a %s.99' % (final, final, final))
        os.fsync(dd)
    except OSError as e:
        print('NO SE HA PODIDO PASAR: %s (%s); el original se queda' % (origen, e.strerror or e))
        if g is not None:
            os.close(g)
        try:
            os.unlink(tmp, dir_fd=dd)
        except OSError:
            pass
        os.close(dd); os.close(f); os.close(d)
        return 3
    os.unlink(tmp, dir_fd=dd)
    os.close(dd); os.close(f)
    if puesto != final:
        print('(ya había %s: queda como %s)' % (destino, puesto))
    os.unlink(nombre, dir_fd=d)
    os.close(d)
    return 0


if __name__ == '__main__':
    sys.exit(main())
