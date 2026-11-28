#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/firma/efivar.py - Hispa-64, etapa 13 (docs/64/HISPA-64.md, sección 32):
# las listas de firmas de UEFI (.esl) y las variables autenticadas (.auth) para
# inscribir la clave propia en el firmware, sin efitools (solo openssl):
#   efivar.py esl CERT.der GUID SALIDA.esl
#       EFI_SIGNATURE_LIST con un EFI_CERT_X509 (el certificado en DER) cuyo
#       dueño (SignatureOwner) es GUID
#   efivar.py auth VARIABLE ENTRADA.esl FIRMANTE.crt FIRMANTE.key SALIDA.auth [--anade]
#       EFI_VARIABLE_AUTHENTICATION_2 (la hora de ahora, en UTC, y la firma
#       PKCS#7 de openssl, solo el SignedData, como sign-efi-sig-list) delante
#       de la lista; VARIABLE es PK, KEK, db o dbx. Con --anade, para añadir a
#       lo que hay (EFI_VARIABLE_APPEND_WRITE). Con ENTRADA.esl vacía (un
#       archivo de 0 octetos) y PK, la que borra la PK (volver al modo de
#       configuración, «Setup Mode»)
#   efivar.py comprueba ARCHIVO.auth VARIABLE FIRMANTE.crt
#       comprueba con openssl la firma de la variable (con lo firmado: el
#       nombre, el GUID, los atributos, la hora y la lista)
#   efivar.py mira ARCHIVO.esl|ARCHIVO.auth
#       dice lo que hay dentro (las listas, los certificados, la firma)
import datetime
import os
import struct
import subprocess
import sys
import tempfile
import uuid

EFI_CERT_X509 = uuid.UUID("a5c059a1-94e4-4aa7-87b5-ab155c2bf072")
EFI_CERT_SHA256 = uuid.UUID("c1c41626-504c-4092-aca9-41f936934328")
EFI_CERT_TYPE_PKCS7 = uuid.UUID("4aafd29d-68df-49ee-8aa9-347d375665a7")
EFI_GLOBAL_VARIABLE = uuid.UUID("8be4df61-93ca-11d2-aa0d-00e098032b8c")
EFI_IMAGE_SECURITY_DATABASE = uuid.UUID("d719b2cb-3d3a-4596-a3bc-dad00e67656f")
# NON_VOLATILE | BOOTSERVICE_ACCESS | RUNTIME_ACCESS | TIME_BASED_AUTHENTICATED_WRITE_ACCESS
ATRIBUTOS = 0x01 | 0x02 | 0x04 | 0x20
APPEND_WRITE = 0x40


def mal(m):
    sys.stderr.write("efivar.py: " + m + "\n")
    sys.exit(1)


def esl(cert, dueno):
    # EFI_SIGNATURE_LIST: el tipo, el largo de la lista, el de la cabecera (0),
    # el de cada firma (el dueño y el certificado) y la firma
    firma = dueno.bytes_le + cert
    return EFI_CERT_X509.bytes_le + struct.pack("<III", 28 + len(firma), 0, len(firma)) + firma


def der_largo(d, i):
    # (el largo de un TLV de DER en d[i:], y dónde empieza su contenido)
    n = d[i]
    i += 1
    if n < 0x80:
        return n, i
    k = n & 0x7F
    return int.from_bytes(d[i:i + k], "big"), i + k


def solo_signeddata(p7):
    # ContentInfo ::= SEQUENCE { contentType OID, [0] EXPLICIT SignedData }:
    # el firmware quiere el SignedData (como sign-efi-sig-list; EDK2 acepta los dos)
    if p7[0] != 0x30:
        mal("la firma PKCS#7 no es un SEQUENCE")
    _, i = der_largo(p7, 1)
    if p7[i] != 0x06:
        mal("la firma PKCS#7 no empieza por el OID")
    n, j = der_largo(p7, i + 1)
    if p7[j:j + n] != bytes.fromhex("2a864886f70d010702"):
        mal("la firma PKCS#7 no es signedData")
    i = j + n
    if p7[i] != 0xA0:
        mal("la firma PKCS#7 no tiene el [0]")
    n, j = der_largo(p7, i + 1)
    return p7[j:j + n]


def efi_time(t):
    # EFI_TIME: año, mes, día, hora, minuto, segundo, Pad1, nanosegundo, zona, luz, Pad2
    return struct.pack("<HBBBBBBIhBB", t.year, t.month, t.day, t.hour, t.minute, t.second, 0, 0, 0, 0, 0)


def auth(var, lista, crt, key, anade):
    vendedor = EFI_GLOBAL_VARIABLE if var in ("PK", "KEK") else EFI_IMAGE_SECURITY_DATABASE
    if var not in ("PK", "KEK", "db", "dbx"):
        mal("la variable es PK, KEK, db o dbx")
    atr = ATRIBUTOS | (APPEND_WRITE if anade else 0)
    hora = efi_time(datetime.datetime.now(datetime.timezone.utc))
    datos = var.encode("utf-16-le") + vendedor.bytes_le + struct.pack("<I", atr) + hora + lista
    with tempfile.TemporaryDirectory() as d:
        e = os.path.join(d, "datos")
        s = os.path.join(d, "firma")
        with open(e, "wb") as f:
            f.write(datos)
        subprocess.run(["openssl", "smime", "-sign", "-binary", "-noattr", "-md", "sha256",
                        "-in", e, "-signer", crt, "-inkey", key, "-outform", "DER", "-out", s],
                       check=True)
        with open(s, "rb") as f:
            p7 = solo_signeddata(f.read())
    # WIN_CERTIFICATE_UEFI_GUID: dwLength, wRevision (0x0200), wCertificateType
    # (WIN_CERT_TYPE_EFI_GUID, 0x0EF1), CertType (PKCS7) y la firma
    win = struct.pack("<IHH", 24 + len(p7), 0x0200, 0x0EF1) + EFI_CERT_TYPE_PKCS7.bytes_le + p7
    return hora + win + lista


def comprueba(d, var, crt):
    vendedor = EFI_GLOBAL_VARIABLE if var in ("PK", "KEK") else EFI_IMAGE_SECURITY_DATABASE
    hora = d[:16]
    ln, rev, tipo = struct.unpack("<IHH", d[16:24])
    if rev != 0x0200 or tipo != 0x0EF1 or uuid.UUID(bytes_le=d[24:40]) != EFI_CERT_TYPE_PKCS7:
        mal("no es una EFI_VARIABLE_AUTHENTICATION_2 con PKCS#7")
    sd = d[40:16 + ln]
    lista = d[16 + ln:]
    oid = bytes.fromhex("06092a864886f70d010702")

    def tlv(t, c):
        n = len(c)
        if n < 0x80:
            return bytes([t, n]) + c
        b = n.to_bytes((n.bit_length() + 7) // 8, "big")
        return bytes([t, 0x80 | len(b)]) + b + c
    ci = tlv(0x30, oid + tlv(0xA0, sd))
    for anade in (False, True):
        atr = ATRIBUTOS | (APPEND_WRITE if anade else 0)
        datos = var.encode("utf-16-le") + vendedor.bytes_le + struct.pack("<I", atr) + hora + lista
        with tempfile.TemporaryDirectory() as t:
            e = os.path.join(t, "datos")
            s = os.path.join(t, "firma")
            with open(e, "wb") as f:
                f.write(datos)
            with open(s, "wb") as f:
                f.write(ci)
            r = subprocess.run(["openssl", "smime", "-verify", "-binary", "-inform", "DER", "-in", s,
                                "-content", e, "-certfile", crt, "-nointern", "-noverify",
                                "-out", os.path.join(t, "sal")], capture_output=True)
            if r.returncode == 0:
                print("bien: %s firmada por %s%s" % (var, crt, " (para añadir)" if anade else ""))
                return
    mal("la firma de %s no es de %s" % (var, crt))


def mira_listas(d, i=0):
    while i + 28 <= len(d):
        t = uuid.UUID(bytes_le=d[i:i + 16])
        ln, cab, tf = struct.unpack("<III", d[i + 16:i + 28])
        if ln < 28 or tf < 16 or i + ln > len(d):
            mal("lista mal hecha en %d" % i)
        nombre = {EFI_CERT_X509: "X509", EFI_CERT_SHA256: "SHA256"}.get(t, str(t))
        j = i + 28 + cab
        while j + tf <= i + ln:
            dueno = uuid.UUID(bytes_le=d[j:j + 16])
            print("  %s, dueño %s, %d octetos" % (nombre, dueno, tf - 16))
            if t == EFI_CERT_X509:
                r = subprocess.run(["openssl", "x509", "-inform", "DER", "-noout", "-subject"],
                                   input=d[j + 16:j + tf], capture_output=True)
                print("    " + r.stdout.decode().strip())
            j += tf
        i += ln
    if i != len(d):
        mal("sobran %d octetos" % (len(d) - i))


def main(a):
    if len(a) == 4 and a[0] == "esl":
        with open(a[1], "rb") as f:
            c = f.read()
        if c[:1] != b"\x30":
            mal("%s no es un certificado en DER" % a[1])
        with open(a[3], "wb") as f:
            f.write(esl(c, uuid.UUID(a[2])))
    elif len(a) in (6, 7) and a[0] == "auth":
        with open(a[2], "rb") as f:
            lista = f.read()
        r = auth(a[1], lista, a[3], a[4], len(a) == 7 and a[6] == "--anade")
        with open(a[5], "wb") as f:
            f.write(r)
    elif len(a) == 4 and a[0] == "comprueba":
        with open(a[1], "rb") as f:
            comprueba(f.read(), a[2], a[3])
    elif len(a) == 2 and a[0] == "mira":
        with open(a[1], "rb") as f:
            d = f.read()
        if a[1].endswith(".auth"):
            y, mes, dia, h, m, s = struct.unpack("<HBBBBB", d[:7])
            ln, rev, tipo = struct.unpack("<IHH", d[16:24])
            print("auth: %04d-%02d-%02d %02d:%02d:%02d UTC; WIN_CERTIFICATE de %d octetos (revisión %#x, tipo %#x, %s)"
                  % (y, mes, dia, h, m, s, ln, rev, tipo, uuid.UUID(bytes_le=d[24:40])))
            d = d[16 + ln:]
            if not d:
                print("  (sin lista: borra la variable)")
        mira_listas(d)
    else:
        sys.stderr.write(open(__file__, encoding="utf-8").read().split("import ")[0])
        sys.exit(2)


main(sys.argv[1:])
