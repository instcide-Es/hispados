#!/usr/bin/env python3
# arm_paquete.py - los paquetes de la carga por red firmada de Hispa-ARM (0.0.7).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Python 3 estándar, sin nada que instalar (lleva su propia Ed25519, la de
# referencia de la RFC 8032: lenta, pero aquí da igual).
#
# El paquete (Hispa-ARM-<versión>-RPi3.nucleo) = cabecera de 256 octetos + la
# imagen (kernel8.img, octeto a octeto). Lo firmado, con Ed25519 «pura»:
#
#     mensaje = "Hispa-ARM nucleo 1\0" (19) ‖ cabecera[0..192) ‖ imagen
#
# La firma se hace EN OTRA MÁQUINA (la Pi de las firmas), que no tiene este
# repositorio ni hace falta que lo tenga. Los pasos:
#
#   1. arma    kernel8.img --publica <pública principal>
#              -> Hispa-ARM-X-RPi3.sinfirma  (el paquete con la firma a cero)
#              -> Hispa-ARM-X-RPi3.mensaje   (LO QUE HAY QUE FIRMAR: 211 + t octetos)
#   2. en la Pi de las firmas, con el .mensaje ENTERO (Ed25519 pura firma el
#      mensaje, no un resumen):   revisa X.mensaje   (lo que se va a firmar)
#      y la firma, de 64 octetos (por ejemplo con OpenSSL 3:
#        openssl pkeyutl -sign -inkey privada.pem -rawin -in X.mensaje -out X.firma)
#   3. pega    X.sinfirma X.firma --publica <pública> [--apunta]
#              comprueba la firma y escribe Hispa-ARM-X-RPi3.nucleo
#   comprueba  X.nucleo [--publica …]      muestra  X.nucleo
#   pedido     X.mensaje --publica <la que va a firmar> --otra-huella <huella>
#              lo que ejecuta la Pi de las firmas ANTES de preguntar: «revisa»
#              y, además, que el núcleo lleva DENTRO esa pública (el núcleo que
#              se firma se fía de quien lo firma) y la otra clave apuntada. Si
#              algo no cuadra sale con 1 y no hay nada que preguntar; si
#              cuadra, escribe el texto que tiene que decir el Telegram.
#
# «arma», «revisa», «pedido» y «pega» SE NIEGAN con un núcleo que no vale para
# la placa (A-1 de la auditoría): las mismas negativas que «arm_clave.py
# comprueba-imagen» y «make imagen», en una sola función (no_vale_para_placa).
# Un núcleo de QEMU (claves de pruebas, vigilante simulado…) no llega nunca a
# la firma de verdad. Para QEMU, «firma-pruebas».
#   firma-pruebas kernel8.img --privada arm/pruebas/clave_pruebas_principal.privada
#              (SOLO con una clave marcada «DE PRUEBAS»: para QEMU)
import argparse
import base64
import hashlib
import os
import re
import struct
import sys
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
ARM = os.path.join(os.path.dirname(AQUI), "arm")
CLAVES_PLACA = os.path.join(ARM, "claves_placa.h")

MAGIA = b"HISPAARM"
ETIQUETA = b"Hispa-ARM nucleo 1\0"
CABECERA = 256
FIRMADO = 192
IMAGEN_MIN = 1024
IMAGEN_MAX = 1 << 20
MEMORIA_MAX = 8 << 20
CARGA = 0x00080000
PLACA_RPI3 = 0x00283700
SELLO_EN = 0x40
SELLO_MAGIA = b"HISPASELLO"
FIN_IMAGEN = b"HSPA-FIN" + bytes(8)
# el bloque de las claves del núcleo (actualiza.c): la marca (16 octetos) y,
# detrás, la pública principal (32) y la de reserva (32)
MARCA_CLAVES = b"HISPA-CLAVES-1\0\0"
# lo que deja en el núcleo cada cosa que no puede ir a la placa (hispa.h)
MARCA_NO_PLACA = b"HISPA-NO-PLACA:"
# las públicas DE PRUEBAS (arm/pruebas/claves_pruebas.h; sus privadas están en
# el repositorio). Van también aquí para que esta herramienta, copiada sola a
# la Pi de las firmas, las reconozca; pruebas_herramientas.py mira que son las
# mismas que las del .h.
CLAVES_DE_PRUEBAS = {
    "principal": bytes.fromhex("d5b35a000802cb567e72d4befa72ef7b30057346d2c4ed12287a75d855fe0d07"),
    "reserva": bytes.fromhex("77ca944e762ecf411d09792b2815ac15ce9b047c5972244521ce441ce75d039b"),
}


class Mal(Exception):
    pass


# ---------------------------------------------------------------------------
# Ed25519 (RFC 8032, apartado 6: el código de referencia, de dominio público)
# ---------------------------------------------------------------------------
_p = 2**255 - 19
_L = 2**252 + 27742317777372353535851937790883648493
_d = -121665 * pow(121666, _p - 2, _p) % _p
_raiz = pow(2, (_p - 1) // 4, _p)


def _suma(P, Q):
    A, B = (P[1] - P[0]) * (Q[1] - Q[0]) % _p, (P[1] + P[0]) * (Q[1] + Q[0]) % _p
    C, D = 2 * P[3] * Q[3] * _d % _p, 2 * P[2] * Q[2] % _p
    E, F, G, H = B - A, D - C, D + C, B + A
    return (E * F % _p, G * H % _p, F * G % _p, E * H % _p)


def _por(s, P):
    Q = (0, 1, 1, 0)
    while s > 0:
        if s & 1:
            Q = _suma(Q, P)
        P = _suma(P, P)
        s >>= 1
    return Q


def _iguales(P, Q):
    return (P[0] * Q[2] - Q[0] * P[2]) % _p == 0 and (P[1] * Q[2] - Q[1] * P[2]) % _p == 0


def _x_de(y, signo):
    if y >= _p:
        return None
    x2 = (y * y - 1) * pow(_d * y * y + 1, _p - 2, _p) % _p
    if x2 == 0:
        return None if signo else 0
    x = pow(x2, (_p + 3) // 8, _p)
    if (x * x - x2) % _p != 0:
        x = x * _raiz % _p
    if (x * x - x2) % _p != 0:
        return None
    if (x & 1) != signo:
        x = _p - x
    return x


_gy = 4 * pow(5, _p - 2, _p) % _p
_G = (_x_de(_gy, 0), _gy, 1, _x_de(_gy, 0) * _gy % _p)


def _comprime(P):
    zi = pow(P[2], _p - 2, _p)
    x, y = P[0] * zi % _p, P[1] * zi % _p
    return int.to_bytes(y | ((x & 1) << 255), 32, "little")


def _descomprime(s):
    if len(s) != 32:
        return None
    y = int.from_bytes(s, "little")
    signo = y >> 255
    y &= (1 << 255) - 1
    x = _x_de(y, signo)
    if x is None:
        return None
    return (x, y, 1, x * y % _p)


def _expande(semilla):
    h = hashlib.sha512(semilla).digest()
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    return a, h[32:]


def ed_publica(semilla):
    a, _ = _expande(semilla)
    return _comprime(_por(a, _G))


def ed_firma(semilla, mensaje):
    a, prefijo = _expande(semilla)
    A = _comprime(_por(a, _G))
    r = int.from_bytes(hashlib.sha512(prefijo + mensaje).digest(), "little") % _L
    R = _comprime(_por(r, _G))
    h = int.from_bytes(hashlib.sha512(R + A + mensaje).digest(), "little") % _L
    return R + int.to_bytes((r + h * a) % _L, 32, "little")


def ed_comprueba(publica, mensaje, firma):
    """lo mismo que comprueba la placa: S < L, codificaciones canónicas, sin cofactor"""
    if len(publica) != 32 or len(firma) != 64:
        return False
    A = _descomprime(publica)
    if A is None:
        return False
    s = int.from_bytes(firma[32:], "little")
    if s >= _L:
        return False
    h = int.from_bytes(hashlib.sha512(firma[:32] + publica + mensaje).digest(), "little") % _L
    R = _suma(_por(s, _G), _por(h, (_p - A[0], A[1], A[2], _p - A[3])))   # [S]B - [h]A
    return _comprime(R) == firma[:32]


# ---------------------------------------------------------------------------
# Las claves
# ---------------------------------------------------------------------------
_DER_PUBLICA = bytes.fromhex("302a300506032b6570032100")


def huella(publica):
    return hashlib.sha512(publica).digest()[:8]


def lee_publica(que):
    """64 cifras hexadecimales, o un fichero con los 32 octetos, con el hex o un .pem «PUBLIC KEY»"""
    t = que.strip()
    if re.fullmatch(r"[0-9a-fA-F]{64}", t):
        return bytes.fromhex(t)
    if not os.path.isfile(que):
        raise Mal("«%s» no es una clave pública (64 cifras hexadecimales) ni un fichero." % que)
    with open(que, "rb") as f:
        d = f.read(4096)
    if len(d) == 32:
        return d
    try:
        txt = d.decode("ascii")
    except UnicodeDecodeError:
        raise Mal("%s: no es una clave pública Ed25519 (32 octetos, hex o PEM)." % que)
    if "PRIVATE" in txt:
        raise Mal("%s es una clave PRIVADA: aquí solo se da la pública." % que)
    m = re.search(r"-----BEGIN PUBLIC KEY-----(.*?)-----END PUBLIC KEY-----", txt, re.S)
    if m:
        der = base64.b64decode("".join(m.group(1).split()))
        if len(der) == 44 and der[:12] == _DER_PUBLICA:
            return der[12:]
        raise Mal("%s: el PEM no es una clave pública Ed25519." % que)
    if re.fullmatch(r"[0-9a-fA-F]{64}", txt.strip()):
        return bytes.fromhex(txt.strip())
    raise Mal("%s: no es una clave pública Ed25519 (32 octetos, hex o PEM)." % que)


def lee_privada_de_pruebas(fichero):
    with open(fichero, encoding="utf-8") as f:
        txt = f.read()
    if not txt.startswith("# CLAVE PRIVADA **DE PRUEBAS**"):
        raise Mal("%s no es una clave «DE PRUEBAS»: esta herramienta no firma con claves de verdad "
                  "(la firma de verdad se hace en la Pi de las firmas; mire «arma» y «pega»)." % fichero)
    m = re.search(r"^DE-PRUEBAS ed25519 semilla ([0-9a-f]{64})$", txt, re.M)
    if not m:
        raise Mal("%s: no encuentro la semilla." % fichero)
    return bytes.fromhex(m.group(1))


def claves_de_cabecera(fichero):
    """las dos públicas de un claves_*.h: {'principal': b, 'reserva': b}"""
    with open(fichero, encoding="utf-8") as f:
        txt = f.read()
    r = {}
    for nombre, macro in (("principal", "CLAVE_PRINCIPAL"), ("reserva", "CLAVE_RESERVA")):
        m = re.search(r"#define %s \{(.*?)\}" % macro, txt, re.S)
        if not m:
            raise Mal("%s: falta %s." % (fichero, macro))
        oct_ = re.findall(r"0x([0-9a-fA-F]{2})", m.group(1))
        if len(oct_) != 32:
            raise Mal("%s: %s no tiene 32 octetos." % (fichero, macro))
        r[nombre] = bytes(int(x, 16) for x in oct_)
    return r


def claves_de_pruebas():
    return dict(CLAVES_DE_PRUEBAS)


def revisa_publica(pub, nombre):
    """una pública que puede ir en la placa: un punto de la curva, canónico, que
    no es de orden pequeño ni una clave de pruebas"""
    if not any(pub):
        raise Mal("la clave %s es todo ceros." % nombre)
    if _descomprime(pub) is None:
        raise Mal("la clave %s no es un punto de la curva Ed25519 (¿está bien copiada?)." % nombre)
    if int.from_bytes(pub, "little") & ((1 << 255) - 1) >= _p:
        raise Mal("la clave %s no viene en su codificación canónica." % nombre)
    # las de orden pequeño (8 puntos): con ellas cualquier firma «vale»
    if _iguales(_por(8, _descomprime(pub)), (0, 1, 1, 0)):
        raise Mal("la clave %s es un punto de orden pequeño: no vale como clave." % nombre)
    if pub in CLAVES_DE_PRUEBAS.values():
        raise Mal("la clave %s es una CLAVE DE PRUEBAS (su privada está en el repositorio): "
                  "no vale para la placa." % nombre)


# ---------------------------------------------------------------------------
# El sello y la cabecera
# ---------------------------------------------------------------------------
def lee_sello(imagen):
    if len(imagen) < SELLO_EN + 64 or imagen[SELLO_EN:SELLO_EN + 10] != SELLO_MAGIA:
        raise Mal("la imagen no lleva el sello de Hispa-ARM en 0x40 (¿es un kernel8.img de la 0.0.7 o posterior?).")
    protocolo, placa, serie, ma, me, pa, arq, memoria, tam = struct.unpack_from("<HIQHHHHII", imagen, SELLO_EN + 10)
    if imagen[SELLO_EN + 40:SELLO_EN + 64] != bytes(24):
        raise Mal("el sello trae algo en su parte reservada.")
    return dict(protocolo=protocolo, placa=placa, serie=serie, version=(ma, me, pa), arq=arq,
                memoria=memoria, imagen=tam)


def nombre_campo(nombre):
    b = nombre.encode("utf-8")
    if len(b) > 32:
        raise Mal("el nombre de la versión no cabe en 32 octetos.")
    if any(c < 0x20 or c == 0x7F for c in b):
        raise Mal("el nombre de la versión tiene letras que no se ven.")
    return b + bytes(32 - len(b))


def haz_cabecera(imagen, publica, nombre=None, **cambia):
    """la cabecera (256 octetos, con la firma a cero) de esta imagen; «cambia» es
    para las pruebas (un campo a propósito mal)"""
    s = lee_sello(imagen)
    c = dict(formato=1, tipo=1, placa=s["placa"], arq=s["arq"], algoritmo=1, version=s["version"],
             serie=s["serie"], tam=len(imagen), carga=CARGA, memoria=s["memoria"],
             huella=huella(publica), sha512=hashlib.sha512(imagen).digest(),
             nombre=nombre if nombre is not None else "%d.%d.%d" % s["version"],
             res1=bytes(6), res2=bytes(4), res3=bytes(32))
    c.update(cambia)
    nom = c["nombre"] if isinstance(c["nombre"], bytes) else nombre_campo(c["nombre"])
    cab = (MAGIA + struct.pack("<HHIHH", c["formato"], c["tipo"], c["placa"], c["arq"], c["algoritmo"]) +
           struct.pack("<HHH", *c["version"]) + c["res1"] + struct.pack("<QIII", c["serie"], c["tam"],
                                                                          c["carga"], c["memoria"]) +
           c["res2"] + c["huella"] + c["sha512"] + nom + c["res3"])
    assert len(cab) == FIRMADO, len(cab)
    return cab + bytes(64)


def revisa_imagen(imagen):
    """lo que tiene que cumplir un kernel8.img para ir en un paquete; devuelve el sello"""
    if not IMAGEN_MIN <= len(imagen) <= IMAGEN_MAX:
        raise Mal("la imagen mide %d octetos: tiene que ir de %d a %d (1 MiB)." % (len(imagen), IMAGEN_MIN, IMAGEN_MAX))
    s = lee_sello(imagen)
    if s["imagen"] != len(imagen):
        raise Mal("el sello dice que la imagen mide %d octetos y mide %d." % (s["imagen"], len(imagen)))
    if imagen[-16:] != FIN_IMAGEN:
        raise Mal("la imagen no acaba en la marca «HSPA-FIN» (¿está cortada?).")
    if s["placa"] != PLACA_RPI3 or s["arq"] != 1:
        raise Mal("el sello no es de una Raspberry Pi 3 en aarch64.")
    if not len(imagen) <= s["memoria"] <= MEMORIA_MAX:
        raise Mal("el tamaño en memoria del sello (%d) no vale." % s["memoria"])
    if s["serie"] < 1:
        raise Mal("la serie del sello es 0.")
    return s


def claves_de_dentro(imagen):
    """las dos públicas que lleva DENTRO un kernel8.img, de su bloque de claves:
    {'principal': b, 'reserva': b}"""
    n = imagen.count(MARCA_CLAVES)
    if n != 1:
        raise Mal("la imagen %s (¿es un kernel8.img de la 0.0.7?)." %
                  ("no lleva el bloque de las claves" if n == 0 else "lleva %d bloques de claves" % n))
    i = imagen.index(MARCA_CLAVES) + len(MARCA_CLAVES)
    if i + 64 > len(imagen):
        raise Mal("el bloque de las claves está cortado.")
    return dict(principal=imagen[i:i + 32], reserva=imagen[i + 32:i + 64])


_MARCAS_DE_PRUEBA = (b"PRUEBA_SIN_CMDLINE", b"Prueba: cargado en caliente, me cuelgo", b"Prueba: leo de una direcci")


def no_vale_para_placa(imagen, esperadas=None, de="claves_placa.h"):
    """LA comprobación «este kernel8.img vale para la placa» (K-8 y A-1), la
    misma para «make imagen» (arm_clave.py comprueba-imagen) y para todo lo
    que lleva a una firma de verdad (arma, revisa, pedido, pega). Devuelve la
    lista de motivos por los que NO vale (vacía si vale). «esperadas», si se
    da, son las dos públicas que tiene que llevar dentro (las de «de»)."""
    mal = []
    for n, k in CLAVES_DE_PRUEBAS.items():
        if k in imagen:
            mal.append("lleva la clave DE PRUEBAS (%s): es un núcleo de QEMU" % n)
    if b"#VIG " in imagen:
        mal.append("lleva el vigilante SIMULADO: es un núcleo de QEMU")
    i = imagen.find(MARCA_NO_PLACA)
    while i >= 0:
        fin = imagen.find(b"\0", i)
        mal.append("lleva algo que no es para la placa (%s)" %
                   imagen[i + len(MARCA_NO_PLACA):fin if 0 <= fin < i + 60 else i + 60].decode("utf-8", "replace"))
        i = imagen.find(MARCA_NO_PLACA, i + 1)
    for marca in _MARCAS_DE_PRUEBA:
        if marca in imagen:
            mal.append("es una construcción de prueba (%s)" % marca.decode("utf-8", "replace"))
    try:
        dentro = claves_de_dentro(imagen)
    except Mal as e:
        return mal + [str(e).rstrip(".")]
    for n in ("principal", "reserva"):
        if not any(dentro[n]):
            mal.append("no lleva clave %s (está a cero: falta incrustar las claves de verdad)" % n)
            continue
        try:
            revisa_publica(dentro[n], n)
        except Mal as e:
            mal.append("dentro, " + str(e).rstrip("."))
        if esperadas is not None and dentro[n] != esperadas[n]:
            if not any(esperadas[n]):
                mal.append("falta la clave %s de verdad en %s (está a cero)" % (n, de))
            else:
                mal.append("la clave %s de dentro (huella %s) no es la de %s (huella %s): "
                           "¿se construyó antes de incrustarla?" %
                           (n, huella(dentro[n]).hex(), de, huella(esperadas[n]).hex()))
    if any(dentro["principal"]) and dentro["principal"] == dentro["reserva"]:
        mal.append("la principal y la de reserva son la misma clave")
    return mal


def exige_placa(imagen, esperadas=None, de="claves_placa.h"):
    """se niega (Mal) si el núcleo no vale para la placa; devuelve sus claves de dentro"""
    mal = no_vale_para_placa(imagen, esperadas, de)
    if mal:
        raise Mal("este núcleo NO VALE PARA LA PLACA y no se prepara ni se firma:\n  - " + "\n  - ".join(mal))
    return claves_de_dentro(imagen)


def claves_esperadas(fichero):
    """las de un claves_placa.h, para comparar con las de dentro (None si no se da)"""
    return claves_de_cabecera(fichero) if fichero else None


def lee_cabecera(cab):
    if len(cab) < CABECERA or cab[:8] != MAGIA:
        raise Mal("no empieza por HISPAARM: no es un paquete de Hispa-ARM.")
    formato, tipo, placa, arq, alg = struct.unpack_from("<HHIHH", cab, 8)
    ma, me, pa = struct.unpack_from("<HHH", cab, 20)
    serie, tam, carga, memoria = struct.unpack_from("<QIII", cab, 32)
    nombre = cab[128:160].rstrip(b"\0").decode("utf-8", "replace")
    return dict(formato=formato, tipo=tipo, placa=placa, arq=arq, algoritmo=alg, version=(ma, me, pa),
                serie=serie, tam=tam, carga=carga, memoria=memoria, huella=cab[56:64],
                sha512=cab[64:128], nombre=nombre, firma=cab[192:256],
                reservado=cab[26:32] + cab[52:56] + cab[160:192])


def revisa_paquete(paquete):
    """las mismas reglas que la placa (salvo la serie y la firma); devuelve (cabecera, imagen)"""
    c = lee_cabecera(paquete)
    if c["formato"] != 1 or c["tipo"] != 1 or c["algoritmo"] != 1:
        raise Mal("formato, tipo o algoritmo que esta versión no entiende.")
    if c["placa"] != PLACA_RPI3 or c["arq"] != 1 or c["carga"] != CARGA:
        raise Mal("no es un núcleo de Raspberry Pi 3 (aarch64, cargado en 0x80000).")
    if any(c["reservado"]):
        raise Mal("hay algo en un campo reservado.")
    imagen = paquete[CABECERA:]
    if len(imagen) != c["tam"]:
        raise Mal("la cabecera dice %d octetos de imagen y hay %d." % (c["tam"], len(imagen)))
    s = revisa_imagen(imagen)
    if hashlib.sha512(imagen).digest() != c["sha512"]:
        raise Mal("el SHA-512 de la cabecera no es el de la imagen.")
    if (s["serie"], s["version"], s["memoria"]) != (c["serie"], c["version"], c["memoria"]):
        raise Mal("el sello de la imagen y la cabecera no dicen lo mismo.")
    return c, imagen


def mensaje_de(paquete):
    """los octetos que se firman"""
    return ETIQUETA + paquete[:FIRMADO] + paquete[CABECERA:]


def empaqueta(imagen, semilla, nombre=None, publica=None, **cambia):
    """un paquete firmado con una semilla (las pruebas)"""
    pub = publica if publica is not None else ed_publica(semilla)
    cab = haz_cabecera(imagen, pub, nombre, **cambia)
    firma = ed_firma(semilla, ETIQUETA + cab[:FIRMADO] + imagen)
    return cab[:FIRMADO] + firma + imagen


def describe(c, imagen):
    return ("Hispa-ARM %d.%d.%d «%s», serie %d: imagen de %d octetos (en memoria, %d)\n"
            "  SHA-256 de la imagen (kernel8.img): %s\n"
            "  clave que firma (huella): %s" %
            (c["version"] + (c["nombre"], c["serie"], c["tam"], c["memoria"],
                             hashlib.sha256(imagen).hexdigest(), c["huella"].hex())))


# ---------------------------------------------------------------------------
# Las series firmadas (K-8)
# ---------------------------------------------------------------------------
SERIES = os.path.join(ARM, "series_firmadas.txt")


def series_firmadas(fichero=SERIES):
    r = []
    if os.path.exists(fichero):
        with open(fichero, encoding="utf-8") as f:
            for l in f:
                l = l.split("#")[0].split()
                if len(l) >= 3 and l[0].isdigit():
                    r.append((int(l[0]), l[1], l[2]))
    return r


# ---------------------------------------------------------------------------
# Las órdenes
# ---------------------------------------------------------------------------
def base_de(c):
    return "Hispa-ARM-%d.%d.%d-RPi3" % c["version"]


def o_arma(a):
    with open(a.imagen, "rb") as f:
        imagen = f.read()
    revisa_imagen(imagen)
    pub = lee_publica(a.publica)
    revisa_publica(pub, "que va a firmar")
    # A-1: lo mismo que «make imagen», y además las claves de dentro tienen que
    # ser las de claves_placa.h y la que firma, una de ellas
    dentro = exige_placa(imagen, claves_esperadas(a.claves), os.path.basename(a.claves))
    if pub not in dentro.values():
        raise Mal("este núcleo no lleva DENTRO la clave con la que se va a firmar (huella %s): lleva la "
                  "principal %s y la de reserva %s." %
                  (huella(pub).hex(), huella(dentro["principal"]).hex(), huella(dentro["reserva"]).hex()))
    paquete = haz_cabecera(imagen, pub, a.nombre) + imagen
    c, _ = revisa_paquete(paquete)
    base = a.salida or base_de(c)
    with open(base + ".sinfirma", "wb") as f:
        f.write(paquete)
    m = mensaje_de(paquete)
    with open(base + ".mensaje", "wb") as f:
        f.write(m)
    print(describe(c, imagen))
    print(describe_dentro(dentro))
    print("Escrito %s.sinfirma (%d octetos: el paquete con la firma a cero)." % (base, len(paquete)))
    print("Escrito %s.mensaje (%d octetos = 19 + 192 + %d): ESO es lo que se firma, entero," %
          (base, len(m), len(imagen)))
    print("  con Ed25519 pura (RFC 8032). SHA-256 del mensaje: %s" % hashlib.sha256(m).hexdigest())
    print("La firma son 64 octetos (o 128 cifras hexadecimales). Luego: «pega».")


def describe_dentro(dentro):
    return "  claves de dentro: principal %s, reserva %s" % (huella(dentro["principal"]).hex(),
                                                            huella(dentro["reserva"]).hex())


def revisa_mensaje(m, series=None, esperadas=None, de="claves_placa.h"):
    """lo que tiene que cumplir un «.mensaje» para firmarlo de verdad: que es un
    mensaje de Hispa-ARM entero y que cuadra (cabecera, sello, SHA-512), que el
    núcleo VALE PARA LA PLACA (A-1), que la clave de la cabecera es una de las
    de dentro y que la serie sube. Devuelve (cabecera, imagen, claves de dentro)."""
    if m[:19] != ETIQUETA:
        raise Mal("no empieza por la etiqueta «Hispa-ARM nucleo 1»: no es un mensaje de Hispa-ARM.")
    if len(m) < 19 + FIRMADO + IMAGEN_MIN:
        raise Mal("es demasiado corto.")
    paquete = m[19:19 + FIRMADO] + bytes(64) + m[19 + FIRMADO:]
    c, imagen = revisa_paquete(paquete)
    dentro = exige_placa(imagen, esperadas, de)
    if c["huella"] not in (huella(dentro["principal"]), huella(dentro["reserva"])):
        raise Mal("la cabecera dice que firma la clave %s y el núcleo lleva dentro la principal %s y la de "
                  "reserva %s." % (c["huella"].hex(), huella(dentro["principal"]).hex(),
                                   huella(dentro["reserva"]).hex()))
    fir = series_firmadas(series) if series else []
    if fir and c["serie"] <= max(s for s, _, _ in fir):
        raise Mal("la serie %d NO SUBE: la última firmada es la %d." % (c["serie"], max(s for s, _, _ in fir)))
    return c, imagen, dentro


def o_revisa(a):
    with open(a.mensaje, "rb") as f:
        m = f.read()
    c, imagen, dentro = revisa_mensaje(m, a.series, claves_esperadas(a.claves),
                                       os.path.basename(a.claves) if a.claves else "")
    print("Lo que se va a firmar (%d octetos, SHA-256 %s):" % (len(m), hashlib.sha256(m).hexdigest()))
    print(describe(c, imagen))
    print(describe_dentro(dentro))
    print("La cabecera, el sello y la imagen cuadran, y el núcleo vale para la placa.")


def o_pedido(a):
    """El pedido «arm-nucleo» de la Pi de las firmas (A-1): se ejecuta ANTES de
    preguntar por Telegram, con el «.mensaje» y la PÚBLICA de la clave con la
    que se va a firmar. Si sale con 1, no se pregunta ni se firma. Si sale con
    0, lo que escribe por la salida normal es, tal cual, lo que tiene que
    decir el Telegram."""
    with open(a.mensaje, "rb") as f:
        m = f.read()
    lineas, _ = pedido_revisa(m, lee_publica(a.publica), a.otra_huella, a.con_la_reserva, a.series)
    for l in lineas:
        print(l)


def pedido_revisa(m, pub, otra_huella, con_la_reserva=False, series=None):
    """Lo que hace «pedido», sobre los OCTETOS del mensaje (no sobre un fichero):
    así hispa-firma (tools/firma-pi) revisa y firma exactamente los mismos
    octetos, sin volver a leerlos de ningún sitio. «pub» es la pública de la
    clave que va a firmar (32 octetos; hispa-firma la saca de su privada en
    el momento). Devuelve (las líneas del Telegram, la cabecera) o levanta Mal."""
    revisa_publica(pub, "que va a firmar")
    c, imagen, dentro = revisa_mensaje(m, series)
    yo, otra = ("reserva", "principal") if con_la_reserva else ("principal", "reserva")
    if dentro[yo] != pub:
        raise Mal("NO SE FIRMA: este núcleo no lleva DENTRO, como %s, la clave con la que se va a firmar "
                  "(huella %s): lleva %s. El núcleo que se firma tiene que fiarse de quien lo firma." %
                  (yo, huella(pub).hex(), huella(dentro[yo]).hex()))
    if c["huella"] != huella(pub):
        raise Mal("NO SE FIRMA: el mensaje se armó para la clave %s, no para esta (%s)." %
                  (c["huella"].hex(), huella(pub).hex()))
    t = otra_huella.strip().lower()
    if not re.fullmatch(r"[0-9a-f]{16}", t):
        raise Mal("--otra-huella son las 16 cifras de la huella de la clave %s." % otra)
    if huella(dentro[otra]).hex() != t:
        raise Mal("NO SE FIRMA: la clave %s de dentro tiene la huella %s y la apuntada es la %s." %
                  (otra, huella(dentro[otra]).hex(), t))
    c = dict(c, sha256_imagen=hashlib.sha256(imagen).hexdigest(), sha256_mensaje=hashlib.sha256(m).hexdigest())
    return ["Firmar Hispa-ARM %d.%d.%d «%s», serie %d" % (c["version"] + (c["nombre"], c["serie"])),
            "SHA-256 del mensaje (%d octetos): %s" % (len(m), c["sha256_mensaje"]),
            "SHA-256 de kernel8.img (%d octetos): %s" % (len(imagen), c["sha256_imagen"]),
            "claves de dentro: principal %s, reserva %s" % (huella(dentro["principal"]).hex(),
                                                            huella(dentro["reserva"]).hex()),
            "firma la clave %s (%s)%s" % (yo, huella(pub).hex(),
                                          " — OJO: LA DE RESERVA" if con_la_reserva else "")], c


def lee_firma(que):
    t = que.strip()
    if re.fullmatch(r"[0-9a-fA-F]{128}", t):
        return bytes.fromhex(t)
    with open(que, "rb") as f:
        d = f.read(1024)
    if len(d) == 64:
        return d
    try:
        t = d.decode("ascii").strip()
    except UnicodeDecodeError:
        t = ""
    if re.fullmatch(r"[0-9a-fA-F]{128}", t):
        return bytes.fromhex(t)
    try:
        b = base64.b64decode(t, validate=True)
        if len(b) == 64:
            return b
    except Exception:
        pass
    raise Mal("%s: la firma tienen que ser 64 octetos (en crudo, en hex o en base64)." % que)


def o_pega(a):
    with open(a.sinfirma, "rb") as f:
        paquete = f.read()
    c, imagen = revisa_paquete(paquete)
    pub = lee_publica(a.publica)
    if huella(pub) != c["huella"]:
        raise Mal("el paquete se armó para la clave %s y esa pública es la %s." % (c["huella"].hex(), huella(pub).hex()))
    firma = lee_firma(a.firma)
    if not ed_comprueba(pub, mensaje_de(paquete), firma):
        raise Mal("LA FIRMA NO ES BUENA para ese paquete con esa clave. No se escribe nada.")
    de_pruebas = pub in claves_de_pruebas().values()
    if not de_pruebas:
        # A-1: una firma de verdad solo se pega a un núcleo que vale para la placa
        dentro = exige_placa(imagen, claves_esperadas(a.claves), os.path.basename(a.claves))
        if pub not in dentro.values():
            raise Mal("ese núcleo no lleva DENTRO la clave que lo firma (huella %s)." % huella(pub).hex())
    fir = series_firmadas()
    if not de_pruebas and fir and c["serie"] <= max(s for s, _, _ in fir):
        raise Mal("la serie %d NO SUBE: la última firmada es la %d (arm/series_firmadas.txt)." %
                  (c["serie"], max(s for s, _, _ in fir)))
    final = paquete[:FIRMADO] + firma + imagen
    sale = a.salida or base_de(c) + ".nucleo"
    with open(sale, "wb") as f:
        f.write(final)
    print(describe(c, imagen))
    print("FIRMA BUENA%s. Escrito %s (%d octetos, SHA-256 %s)." %
          (" (CLAVE DE PRUEBAS)" if de_pruebas else "", sale, len(final), hashlib.sha256(final).hexdigest()))
    linea = "%d  %d.%d.%d  %s  %s  %s" % ((c["serie"],) + c["version"] + (
        hashlib.sha256(imagen).hexdigest(), time.strftime("%d/%m/%Y"), c["huella"].hex()))
    if de_pruebas:
        return
    if a.apunta:
        with open(SERIES, "a", encoding="utf-8") as f:
            f.write(linea + "\n")
        print("Apuntada en arm/series_firmadas.txt. Póngala también en docs/ARM.md («Series firmadas»):")
    else:
        print("Para apuntarla (K-8), en arm/series_firmadas.txt y en docs/ARM.md («Series firmadas»):")
    print("  " + linea)


def o_comprueba(a):
    with open(a.paquete, "rb") as f:
        paquete = f.read()
    c, imagen = revisa_paquete(paquete)
    print(describe(c, imagen))
    candidatas = []
    for p in a.publica or []:
        candidatas.append(("la dada", lee_publica(p)))
    if not candidatas:
        try:
            for n, k in claves_de_cabecera(os.path.join(ARM, "claves_placa.h")).items():
                if any(k):
                    candidatas.append((n + " (claves_placa.h)", k))
        except (OSError, Mal):
            pass
        for n, k in claves_de_pruebas().items():
            candidatas.append((n + " DE PRUEBAS", k))
    for n, k in candidatas:
        if huella(k) == c["huella"]:
            if ed_comprueba(k, mensaje_de(paquete), c["firma"]):
                print("FIRMA BUENA con la clave %s (huella %s)." % (n, huella(k).hex()))
                return
            raise Mal("la firma NO ES BUENA con la clave %s." % n)
    raise Mal("el paquete va firmado con una clave que no conozco (huella %s)." % c["huella"].hex())


def o_muestra(a):
    with open(a.paquete, "rb") as f:
        paquete = f.read()
    c = lee_cabecera(paquete)
    for k in ("formato", "tipo", "placa", "arq", "algoritmo", "version", "serie", "tam", "carga", "memoria", "nombre"):
        v = c[k]
        print("%-10s %s" % (k, "0x%08x" % v if k in ("placa", "carga") else v))
    for k in ("huella", "sha512", "firma"):
        print("%-10s %s" % (k, c[k].hex()))


def o_firma_pruebas(a):
    semilla = lee_privada_de_pruebas(a.privada)
    with open(a.imagen, "rb") as f:
        imagen = f.read()
    revisa_imagen(imagen)
    if ed_publica(semilla) not in claves_de_pruebas().values():
        raise Mal("esa semilla no es la de ninguna clave de arm/pruebas/claves_pruebas.h.")
    paquete = empaqueta(imagen, semilla, a.nombre)
    c, _ = revisa_paquete(paquete)
    sale = a.salida or base_de(c) + "-PRUEBAS.nucleo"
    with open(sale, "wb") as f:
        f.write(paquete)
    print(describe(c, imagen))
    print("Firmado con una CLAVE DE PRUEBAS (solo lo acepta un núcleo de QEMU). Escrito %s." % sale)


def main():
    p = argparse.ArgumentParser(description="Paquetes de la carga por red firmada de Hispa-ARM.")
    s = p.add_subparsers(dest="orden", required=True)
    q = s.add_parser("arma", help="de kernel8.img, el paquete sin firmar y el mensaje que hay que firmar")
    q.add_argument("imagen")
    q.add_argument("--publica", required=True, help="la clave pública que va a firmar (hex, fichero o PEM)")
    q.add_argument("--nombre", help="el nombre de la versión (por omisión, «X.Y.Z»)")
    q.add_argument("--salida", help="el nombre sin extensión (por omisión, Hispa-ARM-X.Y.Z-RPi3)")
    q.add_argument("--claves", default=CLAVES_PLACA, help="el claves_placa.h con el que se compara lo de dentro")
    q.set_defaults(f=o_arma)
    q = s.add_parser("revisa", help="enseña y comprueba un .mensaje antes de firmarlo (en la Pi de las firmas)")
    q.add_argument("mensaje")
    q.add_argument("--series", help="un series_firmadas.txt: la serie tiene que subir")
    q.add_argument("--claves", help="un claves_placa.h: las claves de dentro tienen que ser esas")
    q.set_defaults(f=o_revisa)
    q = s.add_parser("pedido", help="(la Pi de las firmas) revisa el .mensaje, exige que el núcleo lleve dentro "
                                    "la clave que firma y escribe el texto del Telegram")
    q.add_argument("mensaje")
    q.add_argument("--publica", required=True, help="la pública de la clave con la que se va a firmar")
    q.add_argument("--otra-huella", required=True, help="la huella apuntada de la otra clave (la de reserva)")
    q.add_argument("--con-la-reserva", action="store_true",
                   help="se firma con la de RESERVA (entonces --otra-huella es la de la principal)")
    q.add_argument("--series", help="un series_firmadas.txt: la serie tiene que subir")
    q.set_defaults(f=o_pedido)
    q = s.add_parser("pega", help="pega una firma hecha fuera en el paquete sin firmar (y la comprueba)")
    q.add_argument("sinfirma")
    q.add_argument("firma", help="los 64 octetos de la firma: fichero (crudo, hex o base64) o 128 cifras hex")
    q.add_argument("--publica", required=True)
    q.add_argument("--salida")
    q.add_argument("--apunta", action="store_true", help="apunta la serie en arm/series_firmadas.txt")
    q.add_argument("--claves", default=CLAVES_PLACA, help="el claves_placa.h con el que se compara lo de dentro")
    q.set_defaults(f=o_pega)
    q = s.add_parser("comprueba", help="comprueba un .nucleo entero, con su firma")
    q.add_argument("paquete")
    q.add_argument("--publica", action="append")
    q.set_defaults(f=o_comprueba)
    q = s.add_parser("muestra", help="los campos de la cabecera de un paquete")
    q.add_argument("paquete")
    q.set_defaults(f=o_muestra)
    q = s.add_parser("firma-pruebas", help="firma con una clave DE PRUEBAS (para QEMU)")
    q.add_argument("imagen")
    q.add_argument("--privada", required=True)
    q.add_argument("--nombre")
    q.add_argument("--salida")
    q.set_defaults(f=o_firma_pruebas)
    a = p.parse_args()
    try:
        a.f(a)
    except Mal as e:
        sys.stderr.write("arm_paquete: %s\n" % e)
        return 1
    except OSError as e:
        sys.stderr.write("arm_paquete: %s\n" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
