#!/usr/bin/env python3
# pruebas_firma.py - los casos para pruebas_firma (la firma de Hispa-ARM en el
# anfitrión): SHA-512 contra hashlib y firmas Ed25519 al azar, buenas y
# estropeadas, más los casos de borde de la RFC 8032 (5.1.7).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Las firmas se hacen con la biblioteca «cryptography» si está (otra
# implementación, independiente); si no, con la de referencia de la RFC que
# lleva tools/arm_paquete.py (más lenta). HISPA_FIRMAS = cuántas firmas al azar
# (por omisión 400; de cada una salen 5 casos: buena y con un bit cambiado
# en R, en S, en el mensaje y en la clave pública).
#
#   python3 -I pruebas_firma.py | construido/pruebas_firma -
import hashlib
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import arm_paquete as P  # noqa: E402

try:
    from cryptography.hazmat.primitives.asymmetric import ed25519
    from cryptography.hazmat.primitives import serialization

    def par(semilla):
        k = ed25519.Ed25519PrivateKey.from_private_bytes(semilla)
        pub = k.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
        return pub, k.sign
    CON = "cryptography"
except ImportError:
    def par(semilla):
        return P.ed_publica(semilla), lambda m: P.ed_firma(semilla, m)
    CON = "la Ed25519 de referencia de tools/arm_paquete.py"

R = random.Random(8032)
N = int(os.environ.get("HISPA_FIRMAS", "400"))
L = P._L
p = P._p


def hx(b):
    return b.hex() if b else "-"


def rb(n):
    return bytes(R.getrandbits(8) for _ in range(n))


def ed(pub, firma, m, quiere, estricta=False):
    print("ed", pub.hex(), firma.hex(), hx(m), quiere, "estricta" if estricta else "")


print("# firmas hechas con", CON)

# ---- SHA-512: FIPS 180-4 y todas las longitudes de 0 a 300, en trozos ----
print("sha", hx(b""), "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
      "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e")
print("sha", hx(b"abc"), "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
      "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f")
m896 = (b"abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
        b"ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu")
print("sha", hx(m896), "8e959b75dae313da8cf4f72814fc143f8f7779c6eb9f7fa17299aeadb6889018"
      "501d289e4900f7e4331b99dec4b5433ac7d329eeb6dd26545e96e55b874be909")
print("sha", hx(b"a" * 1000000), "e718483d0ce769644e2e42c7bc15b4638e1f98b13b2044285632a803afa973eb"
      "de0ff244877ea60a4cb0432ce577c31beb009c5c2c49aa2e4eadb217ad8cc09b", 4096)
for n in range(0, 301):
    d = rb(n)
    for trozo in (n or 1, 1, 7, 128, 129):
        print("sha", hx(d), hashlib.sha512(d).hexdigest(), trozo)
for n in (1023, 1024, 4095, 4096, 4097, 70000):
    d = rb(n)
    for trozo in (n, 333, 128, 1024):
        print("sha", hx(d), hashlib.sha512(d).hexdigest(), trozo)

# ---- firmas al azar: buena, y con un bit cambiado ----
for i in range(N):
    pub, firma_con = par(rb(32))
    m = rb(R.choice([0, 1, 2, 31, 32, 64, 111, 112, 127, 128, 200, 211, 1500]))
    f = firma_con(m)
    ed(pub, f, m, 1)
    ff = bytearray(f)
    ff[R.randrange(32)] ^= 1 << R.randrange(8)
    ed(pub, bytes(ff), m, 0)				# un bit de R
    ff = bytearray(f)
    ff[32 + R.randrange(32)] ^= 1 << R.randrange(8)
    ed(pub, bytes(ff), m, 0)				# un bit de S
    if m:
        mm = bytearray(m)
        mm[R.randrange(len(m))] ^= 1 << R.randrange(8)
        ed(pub, f, bytes(mm), 0)			# un bit del mensaje
    else:
        ed(pub, f, b"\0", 0)				# otro mensaje
    kk = bytearray(pub)
    kk[R.randrange(32)] ^= 1 << R.randrange(8)
    # con un bit de la clave cambiado nunca vale; si además deja de ser
    # canónica, firma.c la rechaza antes (da 0 igual)
    ed(bytes(kk), f, m, 0)

# ---- los bordes ----
for i in range(200):
    pub, firma_con = par(rb(32))
    m = rb(R.choice([0, 5, 64, 300]))
    f = firma_con(m)
    s = int.from_bytes(f[32:], "little")
    # S + L (la «maleable»): la cuenta saldría igual, pero S >= L no vale
    if s + L < 2**256:
        ed(pub, f[:32] + (s + L).to_bytes(32, "little"), m, 0)
    ed(pub, f[:32] + L.to_bytes(32, "little"), m, 0)			# S = L
    ed(pub, f[:32] + (L + 1).to_bytes(32, "little"), m, 0)		# S = L + 1
    ed(pub, f[:32] + (L - 1).to_bytes(32, "little"), m, 0)		# S = L - 1: en regla, pero no es la firma
    ed(pub, f[:32] + (2**253 + R.getrandbits(250)).to_bytes(32, "little"), m, 0)	# S >= 2^253
    ed(pub, f[:32] + (2**256 - 1).to_bytes(32, "little"), m, 0)
    otra, _ = par(rb(32))
    ed(otra, f, m, 0)							# otra clave

# la clave «identidad» (0, 1): con ella [S]B = R vale para cualquier mensaje.
# No es una clave que se vaya a usar (arm_clave.py rechaza las de orden
# pequeño), pero sirve para probar las codificaciones:
identidad = (1).to_bytes(32, "little")
identidad_no_canonica = (1 + p).to_bytes(32, "little")		# y = 1 + p: la misma, mal escrita
identidad_signo = (1 | (1 << 255)).to_bytes(32, "little")	# x = 0 con el bit de signo
for i in range(20):
    s = R.randrange(1, L)
    Rp = P._comprime(P._por(s, P._G))
    m = rb(R.choice([0, 9, 100]))
    f = Rp + s.to_bytes(32, "little")
    ed(identidad, f, m, 1)					# vale: es lo que dice la ecuación
    ed(identidad_no_canonica, f, m, 0, True)			# la clave no canónica: firma.c, no
    ed(identidad_signo, f, m, 0, True)				# x = 0 con signo: firma.c, no
# R = identidad con S = 0: vale si R viene canónica; no, si viene como y = 1 + p
ed(identidad, identidad + bytes(32), b"", 1)
ed(identidad, identidad_no_canonica + bytes(32), b"", 0)
ed(identidad, identidad_signo + bytes(32), b"", 0)
# claves que no son puntos de la curva
for y in (2, 7, 2**255 - 20):
    k = y.to_bytes(32, "little")
    if P._descomprime(k) is None:
        ed(k, bytes(64), b"", 0)
        ed(k, rb(32) + (R.randrange(L)).to_bytes(32, "little"), b"abc", 0)
# y >= p en la clave (no canónica), con x cualquiera
for y in range(p, p + 19):
    for signo in (0, 1):
        k = (y | (signo << 255)).to_bytes(32, "little")
        ed(k, rb(32) + (R.randrange(L)).to_bytes(32, "little"), b"x", 0, True)
