#!/usr/bin/env python3
# =============================================================================
#  opciones_ip.py - Hispa-64 0.15.1: la prueba de la auditoría del 02/12/2026
#  (CRÍTICO 1). Desde el anfitrión, por un «-net socket,udp=» de QEMU (en el
#  mismo concentrador que la red de usuario: el invitado tiene su IP por DHCP),
#  manda al invitado tramas de Ethernet hechas a mano: UDP con la cabecera de
#  IP más larga (IHL 15: 40 octetos de opciones) a un puerto cerrado, y mira
#  que el invitado conteste «puerto inalcanzable» (ICMP 3/3) con los 68
#  octetos (la cabecera entera y 8 más) y que, después, siga vivo (un eco de
#  ICMP con respuesta).
#  Uso: opciones_ip.py PUERTO_QEMU PUERTO_NUESTRO [PLAZO_S]
#  Dice «OPCIONES_IP: bien (N respuestas de 68 octetos; el eco, contestado)»
#  o «OPCIONES_IP: MAL (...)».
#  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# =============================================================================
import socket
import struct
import sys
import time

MAC_INV = bytes.fromhex("525400123456")      # la del invitado (macaddr= en QEMU)
MAC_NOS = bytes.fromhex("5254009a0b0c")
IP_INV = socket.inet_aton("10.0.2.15")       # la primera del DHCP de la red de usuario
IP_NOS = socket.inet_aton("10.0.2.99")


def suma(d):
    if len(d) % 2:
        d += b"\0"
    s = sum(struct.unpack("!%dH" % (len(d) // 2), d))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return (~s) & 0xFFFF


def ip(proto, cuerpo, opciones=b"", ident=1):
    ihl = 5 + len(opciones) // 4
    c = struct.pack("!BBHHHBBH4s4s", 0x40 | ihl, 0, ihl * 4 + len(cuerpo), ident, 0, 64, proto, 0, IP_NOS, IP_INV) + opciones
    c = c[:10] + struct.pack("!H", suma(c)) + c[12:]
    return MAC_INV + MAC_NOS + b"\x08\x00" + c + cuerpo


def udp_cerrado(ident):
    datos = b"hispa64-0151"
    u = struct.pack("!HHHH", 40000, 9, 8 + len(datos), 0) + datos   # (sin suma: vale en IPv4)
    return ip(17, u, b"\x01" * 39 + b"\x00", ident)                  # 39 NOP y el fin: 40 octetos


def eco(ident):
    c = struct.pack("!BBHHH", 8, 0, 0, 0x4864, ident) + b"sigue-vivo"
    c = c[:2] + struct.pack("!H", suma(c)) + c[4:]
    return ip(1, c, b"", 1000 + ident)


def arp_respuesta(t):
    # (t: la pregunta del invitado) «10.0.2.99 está en MAC_NOS»
    return t[6:12] + MAC_NOS + b"\x08\x06" + struct.pack("!HHBBH", 1, 0x0800, 6, 4, 2) + MAC_NOS + IP_NOS + t[22:28] + t[28:32]


def main():
    pq, pn = int(sys.argv[1]), int(sys.argv[2])
    plazo = time.time() + (float(sys.argv[3]) if len(sys.argv) > 3 else 120)
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", pn))
    s.settimeout(0.2)
    destino = ("127.0.0.1", pq)
    largos, ecos, mandados, malos, vistas = [], 0, 0, [], 0
    siguiente = 0.0
    while time.time() < plazo:
        ahora = time.time()
        if ahora >= siguiente:
            if len(largos) < 5:
                mandados += 1
                s.sendto(udp_cerrado(mandados), destino)
            else:
                s.sendto(eco(mandados), destino)
                mandados += 1
            siguiente = ahora + 0.5
        try:
            t = s.recv(4096)
        except socket.timeout:
            continue
        if len(t) < 14 or t[6:12] != MAC_INV:
            continue
        vistas += 1
        tipo = t[12:14]
        if tipo == b"\x08\x06" and len(t) >= 42 and t[20:22] == b"\x00\x01" and t[38:42] == IP_NOS:
            s.sendto(arp_respuesta(t), destino)
            continue
        if tipo != b"\x08\x00" or len(t) < 34 or t[23] != 1 or t[30:34] != IP_NOS:
            continue
        lh = (t[14] & 15) * 4
        icmp = t[14 + lh:14 + struct.unpack("!H", t[16:18])[0]]   # (sin el relleno de Ethernet)
        if icmp[0] == 3 and icmp[1] == 3:
            dentro = icmp[8:]
            if len(dentro) == 68 and dentro[0] == 0x4F:
                largos.append(len(dentro))
            else:
                malos.append(len(dentro))
        elif icmp[0] == 0 and icmp[8:] == b"sigue-vivo":
            ecos += 1
            break
    if len(largos) >= 1 and ecos and not malos:
        print("OPCIONES_IP: bien (%d respuestas de 68 octetos; el eco, contestado)" % len(largos))
        return 0
    print("OPCIONES_IP: MAL (%d mandados, %d tramas del invitado, %d respuestas de 68 octetos, otras: %s; el eco: %s)" % (mandados, vistas, len(largos), malos[:5], "sí" if ecos else "no"))
    return 1


sys.exit(main())
