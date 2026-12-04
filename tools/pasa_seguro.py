#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pasa_seguro.py ORIGEN DESTINO
# Copia (como root) un archivo que ha subido otro usuario a una carpeta que ese
# usuario puede tocar, SIN SEGUIR NUNCA un enlace (auditoría 04/12/2026): cada
# trozo de la ruta se abre desde el anterior con O_NOFOLLOW (si alguien cambia
# una carpeta o el archivo por un enlace a mitad, falla en vez de seguirlo), el
# archivo tiene que ser normal y con un solo nombre, se copia desde ESE
# descriptor al destino (de root, 0644, sin pisar nada) y se borra el original.
# Sale 0 si lo ha pasado, 2 si lo ha rechazado.
import os, stat, sys

def abre_ruta(ruta):
    partes = [p for p in os.path.abspath(ruta).split('/') if p]
    d = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    for p in partes[:-1]:
        n = os.open(p, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=d)
        os.close(d)
        d = n
    return d, partes[-1]

def main():
    origen, destino = sys.argv[1], sys.argv[2]
    try:
        d, nombre = abre_ruta(origen)
        f = os.open(nombre, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=d)
    except OSError as e:
        print('RECHAZADO (enlace o ruta rara): %s (%s)' % (origen, e.strerror))
        return 2
    st = os.fstat(f)
    if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1:
        print('RECHAZADO (no es un archivo normal o tiene más de un nombre): %s' % origen)
        os.close(f); os.close(d)
        return 2
    try:
        g = os.open(destino, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o644)
    except FileExistsError:
        print('se deja (el destino ya existe): %s' % destino)
        os.close(f); os.close(d)
        return 2
    while True:
        b = os.read(f, 1 << 16)
        if not b:
            break
        os.write(g, b)
    if os.geteuid() == 0:
        os.fchown(g, 0, 0)                  # (en las pruebas sin root, de quien las corre)
    os.fchmod(g, 0o644)
    os.close(g); os.close(f)
    os.unlink(nombre, dir_fd=d)
    os.close(d)
    return 0

if __name__ == '__main__':
    sys.exit(main())
