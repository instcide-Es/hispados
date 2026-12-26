#!/usr/bin/env python3
# pruebas_herramientas.py - prueba tools/arm_paquete.py y tools/arm_clave.py
# (los paquetes y las claves de la carga por red firmada de Hispa-ARM) sin
# placa ni QEMU: con una imagen de mentira que lleva su sello.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   python3 -I pruebas_herramientas.py construido
import hashlib
import os
import struct
import subprocess
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(AQUI, "..", "tools")
sys.path.insert(0, TOOLS)
import arm_paquete as P  # noqa: E402

# la serie de las imágenes de mentira: una MÁS que la última firmada de verdad
# (arm/series_firmadas.txt), porque «pega» exige que la serie suba; así las
# pruebas no se rompen cada vez que se apunta una serie firmada
_firmadas = P.series_firmadas()
SIG = (max(s for s, _, _ in _firmadas) + 1) if _firmadas else 8

bien = mal = 0


def mira(ok, que):
    global bien, mal
    if ok:
        bien += 1
        print("  bien:", que)
    else:
        mal += 1
        print("  MAL: ", que)


def imagen_de_mentira(serie=SIG, parche=8, tam=4096, relleno=0x5A, claves=None, mas=()):
    """un «kernel8.img» de mentira: el sello, la marca del final y, si se dan,
    el bloque de las claves (la marca y las dos públicas) y más trozos detrás"""
    im = bytearray([relleno]) * tam
    sello = (P.SELLO_MAGIA + struct.pack("<HIQHHHHII", 1, P.PLACA_RPI3, serie, 0, 0, parche, 1, tam + 70000, tam) +
             bytes(24))
    im[0x40:0x80] = sello
    pos = 0x100
    if claves:
        bloque = P.MARCA_CLAVES + claves[0] + claves[1]
        im[pos:pos + len(bloque)] = bloque
        pos += len(bloque) + 8
    for x in mas:
        im[pos:pos + len(x)] = x
        pos += len(x) + 8
    im[-16:] = P.FIN_IMAGEN
    return bytes(im)


def corre(*args):
    r = subprocess.run([sys.executable, "-I"] + list(args), capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def main():
    fuera = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "construido")
    os.makedirs(fuera, exist_ok=True)
    d = tempfile.mkdtemp(prefix="herramientas.", dir=fuera)
    paq = os.path.join(TOOLS, "arm_paquete.py")
    cla = os.path.join(TOOLS, "arm_clave.py")

    # ---- la Ed25519 de la herramienta, contra los vectores de la RFC 8032 ----
    n = 0
    with open(os.path.join(AQUI, "pruebas", "rfc8032.txt"), encoding="utf-8") as f:
        for lin in f:
            t = lin.split()
            if len(t) >= 5 and t[0] == "ed":
                pub, fir = bytes.fromhex(t[1]), bytes.fromhex(t[2])
                m = b"" if t[3] == "-" else bytes.fromhex(t[3])
                if P.ed_comprueba(pub, m, fir) and not P.ed_comprueba(pub, m + b"x", fir):
                    n += 1
    mira(n == 5, "la Ed25519 de arm_paquete.py comprueba los 5 vectores de la RFC 8032 (7.1)")
    semilla = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    mira(P.ed_publica(semilla).hex() == "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a" and
         P.ed_firma(semilla, b"").hex().startswith("e5564300c360ac729086e2cc806e828a"),
         "y firma como dice el TEST 1 (misma pública, misma firma)")
    f1 = P.ed_firma(semilla, b"hola")
    s = int.from_bytes(f1[32:], "little")
    mira(P.ed_comprueba(P.ed_publica(semilla), b"hola", f1) and
         not P.ed_comprueba(P.ed_publica(semilla), b"hola", f1[:32] + (s + P._L).to_bytes(32, "little")),
         "S + L no vale (S < L)")

    # ---- las claves de estas pruebas ----
    # Las DE PRUEBAS (las de QEMU) y dos «de verdad» de usar y tirar (k1, k2),
    # con su claves_placa.h de mentira (plantilla): así se prueba el camino de
    # la placa sin tocar el claves_placa.h del repositorio.
    pruebas = P.claves_de_pruebas()
    mira(pruebas == P.claves_de_cabecera(os.path.join(AQUI, "pruebas", "claves_pruebas.h")),
         "las claves de pruebas que lleva dentro arm_paquete.py son las de pruebas/claves_pruebas.h")
    priv = os.path.join(AQUI, "pruebas", "clave_pruebas_principal.privada")
    sem = P.lee_privada_de_pruebas(priv)
    mira(P.ed_publica(sem) == pruebas["principal"] and
         P.ed_publica(P.lee_privada_de_pruebas(os.path.join(AQUI, "pruebas", "clave_pruebas_reserva.privada"))) ==
         pruebas["reserva"], "las privadas DE PRUEBAS son las de pruebas/claves_pruebas.h")
    sem1, sem2 = b"\x01" * 32, b"\x02" * 32
    k1, k2, k3 = P.ed_publica(sem1), P.ed_publica(sem2), P.ed_publica(b"\x03" * 32)
    plantilla = os.path.join(d, "claves_placa.h")
    with open(os.path.join(AQUI, "claves_placa.h"), encoding="utf-8") as f:
        original = f.read()
    with open(plantilla, "w", encoding="utf-8") as f:
        f.write(original)

    def incrusta(a, b):
        return corre(cla, "incrusta", "--principal", a, "--reserva", b, "--fichero", plantilla)[0]

    mira(incrusta(pruebas["principal"].hex(), k2.hex()) == 1 and incrusta(k1.hex(), pruebas["reserva"].hex()) == 1,
         "incrusta: una clave DE PRUEBAS no se incrusta para la placa")
    mira(incrusta("00" * 32, k2.hex()) == 1, "incrusta: una clave a cero, no")
    mira(incrusta(k1.hex(), k1.hex()) == 1, "incrusta: la principal y la de reserva iguales, no")
    mira(incrusta((1).to_bytes(32, "little").hex(), k2.hex()) == 1 and
         incrusta(bytes.fromhex("ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f").hex(), k2.hex()) == 1,
         "incrusta: un punto de orden pequeño (con él vale cualquier firma), no")
    mira(incrusta((2).to_bytes(32, "little").hex(), k2.hex()) == 1, "incrusta: algo que no es un punto de la curva, no")
    pem_priv = os.path.join(d, "privada.pem")
    with open(pem_priv, "w") as f:
        f.write("-----BEGIN PRIVATE KEY-----\nMC4CAQAwBQYDK2VwBCIEIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n-----END PRIVATE KEY-----\n")
    mira(incrusta(pem_priv, k2.hex()) == 1, "incrusta: si se le da una PRIVADA, se niega")
    with open(plantilla, encoding="utf-8") as f:
        mira(f.read() == original, "y tras todos esos intentos el fichero de claves sigue como estaba")
    import base64
    pem = os.path.join(d, "publica.pem")
    with open(pem, "w") as f:
        f.write("-----BEGIN PUBLIC KEY-----\n%s\n-----END PUBLIC KEY-----\n" %
                base64.b64encode(bytes.fromhex("302a300506032b6570032100") + k1).decode())
    crudo = os.path.join(d, "reserva.bin")
    with open(crudo, "wb") as f:
        f.write(k2)
    mira(incrusta(pem, crudo) == 0 and P.claves_de_cabecera(plantilla) == dict(principal=k1, reserva=k2),
         "incrusta: dos públicas buenas (una en PEM, otra en crudo) quedan en el fichero")
    with open(plantilla, encoding="utf-8") as f:
        t = f.read()
    mira(t.startswith(original[:original.index("/* huella")]) and P.huella(k1).hex() in t and P.huella(k2).hex() in t,
         "y con sus huellas apuntadas, sin tocar el comentario de arriba")
    c, sale = corre(cla, "huella", k1.hex())
    mira(c == 0 and sale.strip() == hashlib.sha512(k1).hexdigest()[:16], "huella: los 8 primeros octetos de SHA-512 de la pública")
    h1, h2 = P.huella(k1).hex(), P.huella(k2).hex()

    # ---- el paquete: armar, firmar fuera, pegar, comprobar ----
    im = imagen_de_mentira(claves=(k1, k2))
    fim = os.path.join(d, "kernel8.img")
    with open(fim, "wb") as f:
        f.write(im)
    base = os.path.join(d, "paquete")
    c, sale = corre(paq, "arma", fim, "--publica", k1.hex(), "--salida", base, "--claves", plantilla)
    mira(c == 0 and os.path.getsize(base + ".mensaje") == 19 + 192 + len(im) and
         os.path.getsize(base + ".sinfirma") == 256 + len(im), "arma: el .sinfirma (256 + t) y el .mensaje (211 + t)")
    mira("claves de dentro: principal %s, reserva %s" % (h1, h2) in sale and hashlib.sha256(im).hexdigest() in sale,
         "arma: dice el SHA-256 de kernel8.img y las claves que lleva dentro")
    with open(base + ".mensaje", "rb") as f:
        mensaje = f.read()
    with open(base + ".sinfirma", "rb") as f:
        sinfirma = f.read()
    mira(mensaje == b"Hispa-ARM nucleo 1\0" + sinfirma[:192] + im and sinfirma[192:256] == bytes(64) and
         sinfirma[64:128] == hashlib.sha512(im).digest() and sinfirma[56:64] == hashlib.sha512(k1).digest()[:8],
         "el mensaje es etiqueta + cabecera[0..192) + imagen; la huella y el SHA-512, en su sitio")
    c, sale = corre(paq, "revisa", base + ".mensaje")
    mira(c == 0 and "serie %d" % SIG in sale and hashlib.sha256(mensaje).hexdigest() in sale and
         "claves de dentro: principal %s, reserva %s" % (h1, h2) in sale, "revisa: enseña lo que se va a firmar y las claves de dentro")
    roto = bytearray(mensaje)
    roto[300] ^= 1
    with open(base + ".roto", "wb") as f:
        f.write(roto)
    c, sale = corre(paq, "revisa", base + ".roto")
    mira(c == 1, "revisa: con un bit de la imagen cambiado, se niega (el SHA-512 no cuadra)")
    firma = P.ed_firma(sem1, mensaje)
    for forma, dato in (("cruda", firma), ("hex", firma.hex().encode()), ):
        with open(base + ".firma", "wb") as f:
            f.write(dato)
        c, sale = corre(paq, "pega", base + ".sinfirma", base + ".firma", "--publica", k1.hex(),
                        "--salida", base + ".nucleo", "--claves", plantilla)
        mira(c == 0 and "FIRMA BUENA." in sale and "PRUEBAS" not in sale and "series_firmadas.txt" in sale,
             "pega: la firma hecha fuera (%s) se comprueba y se pega, y dice qué apuntar" % forma)
    with open(base + ".nucleo", "rb") as f:
        nucleo = f.read()
    mira(nucleo == sinfirma[:192] + firma + im and nucleo == P.empaqueta(im, sem1), "el .nucleo es cabecera + firma + imagen (y es el mismo que hace «empaqueta»)")
    c, sale = corre(paq, "comprueba", base + ".nucleo", "--publica", k1.hex())
    mira(c == 0 and "FIRMA BUENA" in sale, "comprueba --publica: lo da por bueno")
    mira(corre(paq, "comprueba", base + ".nucleo")[0] == 1,
         "comprueba, sin decirle la pública (no es de claves_placa.h ni de pruebas): no lo conoce")
    mala = bytearray(firma)
    mala[40] ^= 1
    with open(base + ".mala", "wb") as f:
        f.write(mala)
    c, sale = corre(paq, "pega", base + ".sinfirma", base + ".mala", "--publica", k1.hex(),
                    "--salida", base + ".no", "--claves", plantilla)
    mira(c == 1 and not os.path.exists(base + ".no"), "pega: una firma mala NO se pega (no se escribe nada)")
    c, sale = corre(paq, "pega", base + ".sinfirma", base + ".firma", "--publica", k2.hex(),
                    "--salida", base + ".no", "--claves", plantilla)
    mira(c == 1 and not os.path.exists(base + ".no"), "pega: con otra pública que la del «arma», no")
    for i, que in ((100, "la cabecera"), (192 + 5, "la firma"), (256 + 700, "la imagen")):
        t = bytearray(nucleo)
        t[i] ^= 4
        with open(base + ".t", "wb") as f:
            f.write(t)
        c, sale = corre(paq, "comprueba", base + ".t", "--publica", k1.hex())
        mira(c == 1, "comprueba: con un bit cambiado en %s, no" % que)
    with open(base + ".t", "wb") as f:
        f.write(nucleo + b"\0")
    mira(corre(paq, "comprueba", base + ".t", "--publica", k1.hex())[0] == 1, "comprueba: con un octeto de más, no")
    with open(base + ".t", "wb") as f:
        f.write(nucleo[:-1])
    mira(corre(paq, "comprueba", base + ".t", "--publica", k1.hex())[0] == 1, "comprueba: con un octeto de menos, no")

    # las claves DE PRUEBAS: solo «firma-pruebas» (para QEMU)
    imq = imagen_de_mentira(claves=(pruebas["principal"], pruebas["reserva"]), mas=(b"\n#VIG arma\n",))
    fq = os.path.join(d, "kernel8-qemu.img")
    with open(fq, "wb") as f:
        f.write(imq)
    c, sale = corre(paq, "firma-pruebas", fq, "--privada", priv, "--salida", base + ".fp")
    with open(base + ".fp", "rb") as f:
        mira(c == 0 and f.read() == P.empaqueta(imq, sem), "firma-pruebas: firma un núcleo de QEMU con la clave de pruebas")
    c, sale = corre(paq, "comprueba", base + ".fp")
    mira(c == 0 and "FIRMA BUENA" in sale and "DE PRUEBAS" in sale, "comprueba: lo reconoce firmado con la clave de pruebas")
    falsa = os.path.join(d, "de_verdad.privada")
    with open(falsa, "w") as f:
        f.write("ed25519 semilla " + "11" * 32 + "\n")
    c, sale = corre(paq, "firma-pruebas", fim, "--privada", falsa, "--salida", base + ".no")
    mira(c == 1 and not os.path.exists(base + ".no"), "firma-pruebas: con una clave que no dice «DE PRUEBAS», se niega")

    def arma(imagen, publica=None, claves=plantilla):
        with open(fim + ".x", "wb") as f:
            f.write(imagen)
        for e in (".sinfirma", ".mensaje"):
            if os.path.exists(base + ".x" + e):
                os.unlink(base + ".x" + e)
        c, sale = corre(paq, "arma", fim + ".x", "--publica", (publica or k1).hex(), "--salida", base + ".x", "--claves", claves)
        return c, sale, os.path.exists(base + ".x.mensaje") or os.path.exists(base + ".x.sinfirma")

    for cambio, que in ((dict(tam=1000), "demasiado pequeña"), (dict(tam=(1 << 20) + 16), "de más de 1 MiB")):
        mira(arma(imagen_de_mentira(claves=(k1, k2), **cambio))[0] == 1, "arma: una imagen %s, no" % que)
    mira(arma(im[:-16] + bytes(16))[0] == 1, "arma: una imagen sin la marca del final (cortada), no")
    mira(arma(bytes(64) + im[64:])[0] == 0, "arma: lo de antes del sello no importa")
    mira(arma(im[:0x40] + b"h" + im[0x41:])[0] == 1, "arma: una imagen sin sello (una 0.0.6), no")

    # ---- A-1: la clave de verdad NO firma un núcleo que no vale para la placa ----
    # «arma», «revisa», «pedido» y «pega» aplican las mismas negativas que
    # «comprueba-imagen» (una sola función: no_vale_para_placa)
    def no_arma(imagen, que, dice, publica=None, claves=plantilla):
        c, sale, hay = arma(imagen, publica, claves)
        mira(c == 1 and dice in sale and not hay, "A-1: arma: %s, SE NIEGA (y no escribe nada)" % que)

    no_arma(imq, "un núcleo de QEMU (claves de pruebas y vigilante simulado), pidiendo firmar con la clave de verdad",
            "NO VALE PARA LA PLACA")
    no_arma(imq, "un núcleo de QEMU, pidiendo firmar con la clave de pruebas", "PRUEBAS", publica=pruebas["principal"])
    no_arma(imagen_de_mentira(), "un núcleo sin el bloque de las claves", "no lleva el bloque de las claves")
    no_arma(imagen_de_mentira(claves=(k1, k2), mas=(P.MARCA_CLAVES + k1 + k2,)), "un núcleo con dos bloques de claves",
            "2 bloques de claves")
    no_arma(imagen_de_mentira(claves=(k1, k2), mas=(pruebas["reserva"],)), "las claves de verdad Y una de pruebas en otro sitio", "PRUEBAS")
    no_arma(imagen_de_mentira(claves=(k1, k2), mas=(b"\n#VIG refresca\n",)), "las claves de verdad y el vigilante simulado", "SIMULADO")
    no_arma(imagen_de_mentira(claves=(k1, k2), mas=("HISPA-NO-PLACA:apaño para el DWC2 de QEMU\0".encode(),)),
            "las claves de verdad y el apaño del DWC2 de QEMU (un dwc2.o viejo)", "apaño para el DWC2 de QEMU")
    no_arma(imagen_de_mentira(claves=(k1, k2), mas=(b"Prueba: cargado en caliente, me cuelgo",)), "una construcción de prueba", "prueba")
    no_arma(imagen_de_mentira(claves=(bytes(32), bytes(32))), "un núcleo con las claves a cero", "a cero")
    no_arma(imagen_de_mentira(claves=(k1, bytes(32))), "un núcleo sin la clave de reserva", "no lleva clave reserva")
    no_arma(imagen_de_mentira(claves=(k1, k1)), "la principal y la de reserva iguales", "la misma clave")
    no_arma(imagen_de_mentira(claves=(k1, (1).to_bytes(32, "little"))), "una clave de dentro de orden pequeño", "orden pequeño")
    no_arma(imagen_de_mentira(claves=(k3, k2)), "un núcleo construido con otra principal que la de claves_placa.h",
            "no es la de claves_placa.h")
    no_arma(imagen_de_mentira(claves=(k2, k1)), "las dos claves cambiadas de sitio", "no es la de claves_placa.h")
    no_arma(im, "firmar con una clave que el núcleo NO lleva dentro", "no lleva DENTRO", publica=k3)
    cero = not any(P.claves_de_cabecera(os.path.join(AQUI, "claves_placa.h"))["principal"])
    if cero:
        no_arma(im, "con claves_placa.h a cero (como está en el repositorio)", "a cero", claves=os.path.join(AQUI, "claves_placa.h"))
    c, sale, hay = arma(im, publica=k2)
    mira(c == 0 and hay, "arma: con la de RESERVA (que también va dentro), sí")
    with open(base + ".x.mensaje", "rb") as f:
        mensaje_r = f.read()

    def mensaje_a_mano(imagen, publica):
        """un «.mensaje» hecho sin pasar por «arma» (lo que podría llegarle a la Pi)"""
        m = P.mensaje_de(P.haz_cabecera(imagen, publica) + imagen)
        with open(base + ".mm", "wb") as f:
            f.write(m)
        return base + ".mm", m

    fm, mq = mensaje_a_mano(imq, k1)
    c, sale = corre(paq, "revisa", fm)
    mira(c == 1 and "NO VALE PARA LA PLACA" in sale, "A-1: revisa: el mensaje de un núcleo de QEMU, SE NIEGA")
    fm, _ = mensaje_a_mano(im, k3)
    c, sale = corre(paq, "revisa", fm)
    mira(c == 1 and "lleva dentro" in sale, "A-1: revisa: un mensaje armado para una clave que el núcleo no lleva dentro, se niega")
    mira(corre(paq, "revisa", base + ".mensaje", "--claves", plantilla)[0] == 0 and
         corre(paq, "revisa", base + ".mensaje", "--claves", os.path.join(AQUI, "claves_placa.h"))[0] == 1,
         "revisa --claves: las de dentro tienen que ser las de ese claves_placa.h (el del repositorio, a cero "
         "o con las claves de verdad, no es el de este núcleo de mentira: se niega)")
    # una firma BUENA de la clave de verdad sobre un núcleo que no vale: «pega» no la pega
    malo = imagen_de_mentira(claves=(k1, k2), mas=(b"\n#VIG arma\n",))
    paqm = P.haz_cabecera(malo, k1) + malo
    with open(base + ".malo.sinfirma", "wb") as f:
        f.write(paqm)
    with open(base + ".malo.firma", "wb") as f:
        f.write(P.ed_firma(sem1, P.mensaje_de(paqm)))
    c, sale = corre(paq, "pega", base + ".malo.sinfirma", base + ".malo.firma", "--publica", k1.hex(),
                    "--salida", base + ".no", "--claves", plantilla)
    mira(c == 1 and "NO VALE PARA LA PLACA" in sale and not os.path.exists(base + ".no"),
         "A-1: pega: una firma buena de la clave de verdad sobre un núcleo con el vigilante simulado NO se pega")

    # ---- A-1: el pedido «arm-nucleo» de la Pi de las firmas ----
    def pedido(mensaje, *args):
        r = subprocess.run([sys.executable, "-I", paq, "pedido", mensaje] + list(args), capture_output=True, text=True)
        return r.returncode, r.stdout, r.stderr

    c, o, e = pedido(base + ".mensaje", "--publica", k1.hex(), "--otra-huella", h2)
    esperado = ["Firmar Hispa-ARM 0.0.8 «0.0.8», serie %d" % SIG,
                "SHA-256 del mensaje (%d octetos): %s" % (len(mensaje), hashlib.sha256(mensaje).hexdigest()),
                "SHA-256 de kernel8.img (%d octetos): %s" % (len(im), hashlib.sha256(im).hexdigest()),
                "claves de dentro: principal %s, reserva %s" % (h1, h2),
                "firma la clave principal (%s)" % h1]
    mira(c == 0 and o.splitlines() == esperado and e == "",
         "pedido: con todo en su sitio, escribe el texto del Telegram (versión, serie, SHA-256 del mensaje y de "
         "kernel8.img, «claves de dentro: principal X, reserva Y») y nada más")
    c, o, e = pedido(base + ".mensaje", "--publica", pem, "--otra-huella", h2.upper())
    mira(c == 0 and o.splitlines() == esperado, "pedido: la pública también en .pem, y la huella en mayúsculas")

    def no_pedido(que, dice, mensaje, *args):
        c, o, e = pedido(mensaje, *args)
        mira(c == 1 and o == "" and dice in e, "A-1: pedido: %s, SE NIEGA (sin texto para el Telegram)" % que)

    fm, _ = mensaje_a_mano(imq, k1)
    no_pedido("el mensaje de un núcleo de QEMU", "NO VALE PARA LA PLACA", fm, "--publica", k1.hex(), "--otra-huella", h2)
    fm, _ = mensaje_a_mano(imq, pruebas["principal"])
    no_pedido("un núcleo de QEMU con la pública de pruebas", "PRUEBAS", fm, "--publica", pruebas["principal"].hex(),
              "--otra-huella", P.huella(pruebas["reserva"]).hex())
    no_pedido("la clave que firma no va dentro como principal (es otra)", "no lleva DENTRO, como principal",
              base + ".mensaje", "--publica", k3.hex(), "--otra-huella", h2)
    no_pedido("la clave que firma va dentro, pero como RESERVA", "no lleva DENTRO, como principal",
              base + ".x.mensaje", "--publica", k2.hex(), "--otra-huella", h1)
    no_pedido("la huella apuntada de la reserva no es la de dentro", "la apuntada es",
              base + ".mensaje", "--publica", k1.hex(), "--otra-huella", P.huella(k3).hex())
    no_pedido("un mensaje armado para la reserva, firmando con la principal", "se armó para la clave",
              base + ".x.mensaje", "--publica", k1.hex(), "--otra-huella", h2)
    no_pedido("un mensaje con un bit cambiado", "SHA-512", base + ".roto", "--publica", k1.hex(), "--otra-huella", h2)
    no_pedido("una huella mal escrita", "16 cifras", base + ".mensaje", "--publica", k1.hex(), "--otra-huella", "xyz")
    no_pedido("si se le da una clave PRIVADA", "PRIVADA", base + ".mensaje", "--publica", pem_priv, "--otra-huella", h2)
    c, o, e = pedido(base + ".x.mensaje", "--publica", k2.hex(), "--otra-huella", h1, "--con-la-reserva")
    mira(c == 0 and "firma la clave reserva (%s) — OJO: LA DE RESERVA" % h2 in o and
         hashlib.sha256(mensaje_r).hexdigest() in o,
         "pedido --con-la-reserva: firmar con la de reserva hay que pedirlo aposta, y el texto lo avisa")

    # la serie tiene que subir (K-8)
    ser = os.path.join(d, "series.txt")
    with open(ser, "w") as f:
        f.write("# serie versión sha fecha\n%d  0.0.7  %s  22/12/2026  aa\n%d  0.0.8  %s  23/12/2026  aa\n"
                % (SIG - 1, "0" * 64, SIG, "1" * 64))
    mira(corre(paq, "revisa", base + ".mensaje", "--series", ser)[0] == 1,
         "revisa --series: una serie ya firmada (%d) no se vuelve a firmar" % SIG)
    no_pedido("una serie ya firmada", "NO SUBE", base + ".mensaje", "--publica", k1.hex(), "--otra-huella", h2, "--series", ser)
    with open(ser, "w") as f:
        f.write("%d  0.0.7  %s  22/12/2026  aa\n" % (SIG - 1, "0" * 64))
    mira(corre(paq, "revisa", base + ".mensaje", "--series", ser)[0] == 0,
         "revisa --series: la %d tras la %d, sí" % (SIG, SIG - 1))
    mira(pedido(base + ".mensaje", "--publica", k1.hex(), "--otra-huella", h2, "--series", ser)[0] == 0,
         "pedido --series: la %d tras la %d, sí" % (SIG, SIG - 1))

    # ---- comprobar la imagen para la placa (la misma función) ----
    def vale(imagen, claves):
        with open(fim + ".c", "wb") as f:
            f.write(imagen)
        return corre(cla, "comprueba-imagen", fim + ".c", "--claves", claves)

    def con(a, b, *mas):
        return imagen_de_mentira(claves=(a, b), mas=mas)

    c, sale = vale(con(k1, k2), plantilla)
    mira(c == 0 and "vale para la placa" in sale and hashlib.sha256(con(k1, k2)).hexdigest() in sale,
         "comprueba-imagen: un núcleo con las dos claves de verdad vale (y dice su SHA-256)")
    c, sale = vale(con(k1, k2), os.path.join(AQUI, "claves_placa.h"))
    mira(c == 1 if cero else True, "comprueba-imagen: con claves_placa.h a cero (como está en el repositorio), NO hay imagen")
    c, sale = vale(con(pruebas["principal"], pruebas["reserva"]), plantilla)
    mira(c == 1 and "PRUEBAS" in sale, "comprueba-imagen: un núcleo con las claves DE PRUEBAS, no")
    c, sale = vale(con(k1, k2, pruebas["reserva"]), plantilla)
    mira(c == 1, "comprueba-imagen: con las de verdad Y una de pruebas, tampoco")
    c, sale = vale(con(k1, bytes(32)), plantilla)
    mira(c == 1, "comprueba-imagen: si falta la de reserva, no")
    c, sale = vale(imagen_de_mentira(mas=(k1, k2)), plantilla)
    mira(c == 1 and "bloque" in sale, "comprueba-imagen: las dos claves sueltas, sin su bloque, no")
    c, sale = vale(con(k1, k2, b"#VIG arma"), plantilla)
    mira(c == 1, "comprueba-imagen: con el vigilante simulado, no")
    c, sale = vale(con(k1, k2, b"HISPA-NO-PLACA:PRUEBA_FIRMA_LENTA\0"), plantilla)
    mira(c == 1 and "PRUEBA_FIRMA_LENTA" in sale, "comprueba-imagen: con una marca «no es para la placa», no (y dice cuál)")
    c, sale = vale(con(k1, k2, b"Prueba: cargado en caliente, me cuelgo"), plantilla)
    mira(c == 1, "comprueba-imagen: una construcción de prueba (PRUEBA_CUELGUE), no")

    # ---- el procedimiento de verdad, con OpenSSL y claves de usar y tirar ----
    # (lo mismo que se hará en la Pi de las firmas: la privada no sale de allí;
    # aquí se generan, se usan y se borran)
    import shutil
    if shutil.which("openssl"):
        kp, kpub = os.path.join(d, "tirar.pem"), os.path.join(d, "tirar.pub.pem")
        kr, krpub = os.path.join(d, "tirar-r.pem"), os.path.join(d, "tirar-r.pub.pem")
        r1 = subprocess.run(["openssl", "genpkey", "-algorithm", "ed25519", "-out", kp], capture_output=True)
        r2 = subprocess.run(["openssl", "pkey", "-in", kp, "-pubout", "-out", kpub], capture_output=True)
        subprocess.run(["openssl", "genpkey", "-algorithm", "ed25519", "-out", kr], capture_output=True)
        subprocess.run(["openssl", "pkey", "-in", kr, "-pubout", "-out", krpub], capture_output=True)
        try:
            os.remove(kr)
        except OSError:
            pass
        b2 = os.path.join(d, "verdad")
        pl2 = os.path.join(d, "claves_verdad.h")
        with open(pl2, "w", encoding="utf-8") as f:
            f.write(original)
        ok = r1.returncode == 0 and r2.returncode == 0
        if ok:
            ci, _ = corre(cla, "incrusta", "--principal", kpub, "--reserva", krpub, "--fichero", pl2)
            cl2 = P.claves_de_cabecera(pl2)
            with open(fim + ".v", "wb") as f:
                f.write(imagen_de_mentira(claves=(cl2["principal"], cl2["reserva"])))
            c1, sale1 = corre(paq, "arma", fim + ".v", "--publica", kpub, "--salida", b2, "--claves", pl2)
            c0, o0, e0 = pedido(b2 + ".mensaje", "--publica", kpub, "--otra-huella", P.huella(cl2["reserva"]).hex())
            r3 = subprocess.run(["openssl", "pkeyutl", "-sign", "-inkey", kp, "-rawin", "-in", b2 + ".mensaje",
                                 "-out", b2 + ".firma"], capture_output=True)
            ok = r3.returncode == 0
        try:
            os.remove(kp)
        except OSError:
            pass
        if not ok:
            print("  (este openssl no firma Ed25519 con -rawin: no se prueba el procedimiento con OpenSSL)")
        else:
            c2, sale2 = corre(paq, "pega", b2 + ".sinfirma", b2 + ".firma", "--publica", kpub, "--salida", b2 + ".nucleo",
                              "--claves", pl2)
            mira(ci == 0 and c1 == 0 and c0 == 0 and "claves de dentro" in o0 and c2 == 0 and
                 os.path.getsize(b2 + ".firma") == 64 and "FIRMA BUENA." in sale2 and
                 "PRUEBAS" not in sale2 and "series_firmadas.txt" in sale2,
                 "el procedimiento de verdad: claves con «openssl genpkey», «incrusta», «arma», «pedido», firma del "
                 ".mensaje con «openssl pkeyutl -sign -rawin» (64 octetos) y «pega»: FIRMA BUENA, y dice qué apuntar")
            c3, sale3 = corre(paq, "comprueba", b2 + ".nucleo", "--publica", kpub)
            mira(c3 == 0 and "FIRMA BUENA" in sale3, "y «comprueba --publica» lo da por bueno")
    else:
        print("  (no hay openssl: no se prueba el procedimiento con OpenSSL)")

    print("== herramientas: %d bien, %d mal == (lo usado queda en %s)" % (bien, mal, d))
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
