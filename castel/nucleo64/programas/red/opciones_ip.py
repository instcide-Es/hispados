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
#  [0.16.3] Y los BAJOS n.º 3 y 4 de esa auditoría: después, 4 paquetes con un
#  origen que no puede venir de fuera (127.0.0.1, 224.0.0.5, 255.255.255.255
#  y la difusión de la subred: el invitado los tira y los cuenta como malos;
#  pruebas.sh lo mira en «Después de la red»), un eco y un UDP a un puerto
#  cerrado a la difusión de la subred (10.0.2.255), que no tienen respuesta, y
#  otro eco al invitado, que sí.
#  Uso: opciones_ip.py PUERTO_QEMU PUERTO_NUESTRO [PLAZO_S]
#  Dice «OPCIONES_IP: bien (N respuestas de 68 octetos; el eco, contestado;
#  4 orígenes falsos; a la difusión, sin respuesta)» o «OPCIONES_IP: MAL (...)».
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


def ip(proto, cuerpo, opciones=b"", ident=1, de=IP_NOS, a=IP_INV, mac=MAC_INV):
    ihl = 5 + len(opciones) // 4
    c = struct.pack("!BBHHHBBH4s4s", 0x40 | ihl, 0, ihl * 4 + len(cuerpo), ident, 0, 64, proto, 0, de, a) + opciones
    c = c[:10] + struct.pack("!H", suma(c)) + c[12:]
    return mac + MAC_NOS + b"\x08\x00" + c + cuerpo


# [0.16.3] los BAJOS n.º 3 y 4 de la auditoría del 02/12/2026
DIF_SUBRED = socket.inet_aton("10.0.2.255")
TODOS = b"\xff" * 6


def udp_de(de, puerto, a=IP_INV, mac=MAC_INV):
    datos = b"origen-falso"
    u = struct.pack("!HHHH", 40001, puerto, 8 + len(datos), 0) + datos
    return ip(17, u, b"", 2000, de, a, mac)


def eco_a(a, mac, ident, datos):
    c = struct.pack("!BBHHH", 8, 0, 0, 0x4864, ident) + datos
    c = c[:2] + struct.pack("!H", suma(c)) + c[4:]
    return ip(1, c, b"", 3000 + ident, IP_NOS, a, mac)


def falsos(s, destino):
    """los 4 orígenes falsos, el eco y el UDP a la difusión de la subred y,
    1 s después, un eco al invitado; lo que contesta: (a la difusión, el eco final)"""
    for de in ("127.0.0.1", "224.0.0.5", "255.255.255.255", "10.0.2.255"):
        s.sendto(udp_de(socket.inet_aton(de), 9), destino)
    s.sendto(eco_a(DIF_SUBRED, TODOS, 1, b"a-la-difusion"), destino)
    s.sendto(udp_de(IP_NOS, 9, DIF_SUBRED, TODOS), destino)
    a_la_dif, final = [], False
    fin = time.time() + 6
    otro = time.time() + 1
    while time.time() < fin:
        if otro and time.time() >= otro:
            s.sendto(eco_a(IP_INV, MAC_INV, 2, b"despues"), destino)
            otro = 0
        try:
            t = s.recv(4096)
        except socket.timeout:
            continue
        if len(t) < 14 or t[6:12] != MAC_INV:
            continue
        if t[12:14] == b"\x08\x06" and len(t) >= 42 and t[20:22] == b"\x00\x01" and t[38:42] == IP_NOS:
            s.sendto(arp_respuesta(t), destino)
            continue
        if t[12:14] != b"\x08\x00" or len(t) < 34 or t[23] != 1 or t[30:34] != IP_NOS:
            continue
        lh = (t[14] & 15) * 4
        icmp = t[14 + lh:14 + struct.unpack("!H", t[16:18])[0]]
        if icmp[0] == 0 and icmp[8:] == b"a-la-difusion":
            a_la_dif.append("el eco")
        elif icmp[0] == 3 and icmp[8 + 16:8 + 20] == DIF_SUBRED:
            a_la_dif.append("inalcanzable")
        elif icmp[0] == 0 and icmp[8:] == b"despues":
            final = True
            if time.time() < fin - 3:
                fin = time.time() + 2       # (lo que llegue tarde de lo de la difusión)
    return a_la_dif, final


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
    a_la_dif, final = falsos(s, destino) if ecos else ([], False)
    if len(largos) >= 1 and ecos and not malos and not a_la_dif and final:
        print("OPCIONES_IP: bien (%d respuestas de 68 octetos; el eco, contestado; 4 orígenes falsos; a la difusión, sin respuesta)" % len(largos))
        return 0
    print("OPCIONES_IP: MAL (%d mandados, %d tramas del invitado, %d respuestas de 68 octetos, otras: %s; el eco: %s; a la difusión de la subred contesta: %s; el eco de después: %s)"
          % (mandados, vistas, len(largos), malos[:5], "sí" if ecos else "no", ", ".join(a_la_dif) or "nada", "sí" if final else "no"))
    return 1


sys.exit(main())
