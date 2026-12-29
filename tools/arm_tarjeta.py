#!/usr/bin/env python3
# arm_tarjeta.py - los archivos del ARRANQUE CON DOS COPIAS de Hispa-ARM en la
# tarjeta (etapa 2): el paquete de una ranura (NUCLEO_A.PAQ / NUCLEO_B.PAQ) y
# el estado (ARRANQUE.EST). El kernel8.img de esa tarjeta es el primer
# eslabón (arm/eslabon.c), que elige la ranura.
#
#   arm_tarjeta.py ranura KERNEL8.IMG SALIDA.PAQ
#       el paquete de una ranura: la cabecera de 256 + la imagen. La firma va
#       a cero (el eslabón no la mira: comprueba la cabecera, el SHA-512 y el
#       sello). Si se tiene el paquete FIRMADO (.paq de arm_paquete.py), se
#       puede poner ese tal cual en la ranura.
#   arm_tarjeta.py estado SALIDA A.PAQ [B.PAQ] [--estable A|B] [--nueva A|B] [--intentos N]
#       ARRANQUE.EST (1024 octetos: dos copias de un sector; la 2.ª, vacía)
#   arm_tarjeta.py fabrica KERNEL8.IMG CARPETA
#       lo de la tarjeta recién grabada (I-1, lo usa haz_imagen.sh): el MISMO
#       paquete en NUCLEO_A.PAQ y NUCLEO_B.PAQ y ARRANQUE.EST con la A
#       estable y la B apuntada (la misma): dos copias desde el primer día
#   arm_tarjeta.py mira ARRANQUE.EST
#       lo que dice (las dos copias)
#
# El formato del estado es el de arm/ranuras.c (estado_escribe); las pruebas
# comprueban que las dos partes leen lo mismo.
#
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import argparse
import hashlib
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import arm_paquete as ap  # noqa: E402

AVISOS = ["ninguno", "la nueva no se confirmó", "la nueva está estropeada", "la estable está estropeada",
          "el estado se había perdido", "no se pudo apuntar el intento",
          "la estable está estropeada y la única sana nunca se confirmó"]


def paquete_ranura(imagen):
    ap.revisa_imagen(imagen)
    pub = ap.claves_de_dentro(imagen)["principal"]
    return ap.haz_cabecera(imagen, pub) + imagen


def info_paquete(paq):
    if len(paq) < 256 + 1024 or paq[:8] != b"HISPAARM":
        raise ap.Mal("no es un paquete de Hispa-ARM")
    ma, me, pa = struct.unpack_from("<HHH", paq, 20)
    serie, tam = struct.unpack_from("<QI", paq, 32)
    if tam + 256 != len(paq):
        raise ap.Mal("el tamaño del paquete no es el de su cabecera")
    sha = hashlib.sha512(paq[256:]).digest()
    if sha != paq[64:128]:
        raise ap.Mal("el SHA-512 de la imagen no cuadra con la cabecera")
    return dict(serie=serie, version=(ma, me, pa), tam=len(paq), sha=sha)


def ranura_bytes(i):
    if not i:
        return bytes(96)
    b = struct.pack("<QHHH", i["serie"], *i["version"]) + bytes(2) + struct.pack("<I", i["tam"]) + bytes(4) + i["sha"]
    return b + bytes(96 - len(b))


def sector_estado(secuencia, estable, nueva, intentos, aviso=0, aviso_serie=0, suceso=0, ranuras=(None, None)):
    b = (b"HISPAEST" + struct.pack("<HHI", 1, 512, secuencia) + bytes([estable, nueva, intentos, aviso]) +
         struct.pack("<QI", aviso_serie, suceso) + ranura_bytes(ranuras[0]) + ranura_bytes(ranuras[1]))
    b += bytes(508 - len(b))
    return b + struct.pack("<I", zlib.crc32(b) & 0xFFFFFFFF)


def lee_sector(b):
    if len(b) != 512 or b[:8] != b"HISPAEST" or struct.unpack_from("<HH", b, 8) != (1, 512):
        return None
    if struct.unpack_from("<I", b, 508)[0] != zlib.crc32(b[:508]) & 0xFFFFFFFF or any(b[224:508]):
        return None
    sec, = struct.unpack_from("<I", b, 12)
    e = dict(secuencia=sec, estable=b[16], nueva=b[17], intentos=b[18], aviso=b[19],
             aviso_serie=struct.unpack_from("<Q", b, 20)[0], suceso=struct.unpack_from("<I", b, 28)[0], ranuras=[])
    for o in (32, 128):
        serie, ma, me, pa = struct.unpack_from("<QHHH", b, o)
        tam, = struct.unpack_from("<I", b, o + 16)
        e["ranuras"].append(dict(serie=serie, version=(ma, me, pa), tam=tam, sha=b[o + 24:o + 88]))
    return e


def letra(x):
    return {0: "A", 1: "B", 0xFF: "-"}.get(x, "?%d" % x)


def main(argv=None):
    a = argparse.ArgumentParser(description="El arranque con dos copias de Hispa-ARM en la tarjeta.")
    s = a.add_subparsers(dest="orden", required=True)
    r = s.add_parser("ranura")
    r.add_argument("kernel")
    r.add_argument("salida")
    e = s.add_parser("estado")
    e.add_argument("salida")
    e.add_argument("a")
    e.add_argument("b", nargs="?")
    e.add_argument("--estable", default="A", choices="AB")
    e.add_argument("--nueva", choices="AB")
    e.add_argument("--intentos", type=int, default=1)
    fb = s.add_parser("fabrica", help="las dos copias de la tarjeta recién grabada (I-1): el mismo paquete en A y B")
    fb.add_argument("kernel")
    fb.add_argument("carpeta")
    m = s.add_parser("mira")
    m.add_argument("archivo")
    o = a.parse_args(argv)
    try:
        if o.orden == "ranura":
            with open(o.kernel, "rb") as f:
                p = paquete_ranura(f.read())
            with open(o.salida, "wb") as f:
                f.write(p)
            i = info_paquete(p)
            print("%s: Hispa-ARM %d.%d.%d, serie %d, %d octetos" % ((o.salida,) + i["version"] + (i["serie"], i["tam"])))
        elif o.orden == "fabrica":
            # I-1: «mínimo dos copias» desde el primer arranque: el MISMO
            # paquete en las dos ranuras y las dos apuntadas en el estado
            # (estable A; la B, la misma). Si la A se estropea, el eslabón
            # arranca la B (la otra) y avisa.
            with open(o.kernel, "rb") as f:
                p = paquete_ranura(f.read())
            i = info_paquete(p)
            for n in ("NUCLEO_A.PAQ", "NUCLEO_B.PAQ"):
                with open(os.path.join(o.carpeta, n), "wb") as f:
                    f.write(p)
            with open(os.path.join(o.carpeta, "ARRANQUE.EST"), "wb") as f:
                f.write(sector_estado(1, 0, 0xFF, 0, ranuras=(i, i)) + bytes(512))
            print("%s: NUCLEO_A.PAQ y NUCLEO_B.PAQ (Hispa-ARM %d.%d.%d, serie %d, las dos iguales) y ARRANQUE.EST (estable A)"
                  % ((o.carpeta,) + i["version"] + (i["serie"],)))
        elif o.orden == "estado":
            infos = []
            for ruta in (o.a, o.b):
                if ruta:
                    with open(ruta, "rb") as f:
                        infos.append(info_paquete(f.read()))
                else:
                    infos.append(None)
            est = "AB".index(o.estable)
            nue = "AB".index(o.nueva) if o.nueva else 0xFF
            if nue == est or infos[est] is None or (nue != 0xFF and infos[nue] is None):
                raise ap.Mal("la estable y la nueva tienen que ser ranuras distintas y con paquete")
            if not 0 <= o.intentos <= 3:
                raise ap.Mal("intentos: de 0 a 3")
            b = sector_estado(1, est, nue, o.intentos if nue != 0xFF else 0, ranuras=infos)
            with open(o.salida, "wb") as f:
                f.write(b + bytes(512))
            print("%s: estable %s, nueva %s" % (o.salida, o.estable, o.nueva or "-"))
        else:
            with open(o.archivo, "rb") as f:
                d = f.read()
            for c in (0, 1):
                e = lee_sector(d[c * 512:(c + 1) * 512])
                if not e:
                    print("copia %d: no vale" % c)
                    continue
                print("copia %d: secuencia %d, estable %s, nueva %s, intentos %d, aviso %d (%s), suceso %d" %
                      (c, e["secuencia"], letra(e["estable"]), letra(e["nueva"]), e["intentos"], e["aviso"],
                       AVISOS[e["aviso"]] if e["aviso"] < len(AVISOS) else "?", e["suceso"]))
                for n, i in zip("AB", e["ranuras"]):
                    print("  ranura %s: %s" % (n, "serie %d, %d.%d.%d, %d octetos" % ((i["serie"],) + i["version"] + (i["tam"],))
                                              if i["serie"] else "sin apuntar en el estado"))
                a_, b_ = e["ranuras"]
                if a_["serie"] and a_ == b_:
                    print("  las dos ranuras son la MISMA versión (la tarjeta recién grabada: dos copias iguales)")
    except (ap.Mal, OSError) as x:
        print("arm_tarjeta: %s" % x, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
