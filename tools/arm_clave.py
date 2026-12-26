#!/usr/bin/env python3
# arm_clave.py - las claves públicas de la carga por red firmada de Hispa-ARM.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   arm_clave.py incrusta --principal <pública> --reserva <pública>
#       escribe arm/claves_placa.h (el ÚNICO sitio donde van las dos claves
#       públicas de verdad). Cada pública: 64 cifras hexadecimales, un fichero
#       con los 32 octetos o con el hex, o un .pem «PUBLIC KEY».
#   arm_clave.py huella <pública>
#       la huella (los 8 primeros octetos de SHA-512 de la pública).
#   arm_clave.py comprueba-imagen kernel8.img
#       lo que mira «make imagen» antes de hacer la imagen para la placa:
#       que kernel8.img lleva DENTRO (en su bloque de claves) las DOS claves
#       de claves_placa.h, que no son cero ni iguales, y que NO lleva las
#       claves de pruebas, ni el vigilante simulado, ni nada marcado «no es
#       para la placa». Sale con 1 si no. Es la misma comprobación
#       (arm_paquete.no_vale_para_placa) que hacen «arma», «revisa», «pedido»
#       y «pega» de arm_paquete.py.
#
# Aquí NUNCA entra una clave privada (se rechaza si se da una).
import argparse
import hashlib
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
import arm_paquete as P  # noqa: E402

CLAVES_PLACA = P.CLAVES_PLACA


def en_c(pub):
    def fila(b):
        return ", ".join("0x%02x" % x for x in b)
    return "\t%s, \\\n\t%s }" % (fila(pub[:16]), fila(pub[16:]))


revisa_publica = P.revisa_publica


def o_incrusta(a):
    pri, res = P.lee_publica(a.principal), P.lee_publica(a.reserva)
    revisa_publica(pri, "principal")
    revisa_publica(res, "de reserva")
    if pri == res:
        raise P.Mal("la principal y la de reserva son la misma clave.")
    with open(a.fichero, encoding="utf-8") as f:
        txt = f.read()
    corte = txt.index("/* huella")
    nuevo = (txt[:corte] +
             "/* huella %s */\n#define CLAVE_PRINCIPAL { \\\n%s\n" % (P.huella(pri).hex(), en_c(pri)) +
             "/* huella %s */\n#define CLAVE_RESERVA { \\\n%s\n" % (P.huella(res).hex(), en_c(res)))
    with open(a.fichero, "w", encoding="utf-8") as f:
        f.write(nuevo)
    print("Escrito %s:" % a.fichero)
    print("  principal: huella %s" % P.huella(pri).hex())
    print("  reserva:   huella %s" % P.huella(res).hex())
    print("Apunte las dos huellas en docs/ARM.md. Ahora: «make» y «make imagen».")


def o_huella(a):
    print(P.huella(P.lee_publica(a.publica)).hex())


def o_comprueba_imagen(a):
    with open(a.imagen, "rb") as f:
        img = f.read()
    s = P.revisa_imagen(img)
    cl = P.claves_de_cabecera(a.claves)
    # la MISMA función que usan «arma», «revisa», «pedido» y «pega» (A-1)
    mal = P.no_vale_para_placa(img, cl, os.path.basename(a.claves))
    if mal:
        sys.stderr.write("NO se hace la imagen para la placa con este kernel8.img:\n")
        for m in mal:
            sys.stderr.write("  - %s\n" % m)
        return 1
    print("kernel8.img vale para la placa: Hispa-ARM %d.%d.%d, serie %d; claves principal %s y reserva %s." %
          (s["version"] + (s["serie"], P.huella(cl["principal"]).hex(), P.huella(cl["reserva"]).hex())))
    print("SHA-256 de kernel8.img: %s" % hashlib.sha256(img).hexdigest())
    return 0


def main():
    p = argparse.ArgumentParser(description="Las claves públicas de Hispa-ARM.")
    s = p.add_subparsers(dest="orden", required=True)
    q = s.add_parser("incrusta", help="escribe las dos públicas de verdad en arm/claves_placa.h")
    q.add_argument("--principal", required=True)
    q.add_argument("--reserva", required=True)
    q.add_argument("--fichero", default=CLAVES_PLACA)
    q.set_defaults(f=o_incrusta)
    q = s.add_parser("huella", help="la huella de una pública")
    q.add_argument("publica")
    q.set_defaults(f=o_huella)
    q = s.add_parser("comprueba-imagen", help="¿vale este kernel8.img para la placa?")
    q.add_argument("imagen")
    q.add_argument("--claves", default=CLAVES_PLACA)
    q.set_defaults(f=o_comprueba_imagen)
    a = p.parse_args()
    try:
        return a.f(a) or 0
    except (P.Mal, OSError) as e:
        sys.stderr.write("arm_clave: %s\n" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main())
