#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# red_hetzner.py SOCK_MIO SOCK_QEMU [121] [6] - (pruebas) la red de un VPS de
# Hetzner Cloud, imitada para QEMU (-netdev dgram por sockets de Unix): un
# servidor DHCP que da la IP en /32 (máscara 255.255.255.255) y la puerta
# 172.31.1.1, FUERA de la subred («on-link»), y los DNS 185.12.64.1 y .2;
# la puerta contesta al ARP. Con «121», además las rutas sin clase (RFC 3442:
# 172.31.1.1/32 en el enlace y 0.0.0.0/0 por 172.31.1.1) y una opción 3
# falsa (10.9.9.9), que el cliente debe no mirar.
# Cuando el invitado tiene la IP, «Internet» (1.1.1.1, por la MAC de la
# puerta) le manda pings: el invitado tiene que contestar a la MAC de la
# puerta (no a la de 1.1.1.1, que no está en su enlace), habiéndola
# preguntado por ARP. Con «6», también IPv6 fija (el invitado arranca con
# «ip6=2a01:4f8:1c1e:8f2a::1/64»): «Internet» (2a00:1450:4001::1, por la
# MAC de la puerta) le manda pings de IPv6, y tiene que contestar a la MAC
# de la puerta fe80::1, habiéndola preguntado por ND (NS; aquí el NA).
# Dice lo que ve, y al final una línea:
#   «red_hetzner: bien (...)» o «red_hetzner: MAL (...)».
import os
import socket
import struct
import sys
import time

MIO, QEMU = sys.argv[1], sys.argv[2]
CON121 = '121' in sys.argv[3:]
# «121sin»: la 121 solo con 172.31.1.1/32 (SIN ruta por omisión) y la 3 de verdad: el
# invitado no debe tener puerta (RFC 3442: con la 121, la 3 no se mira) ni contestar fuera
SIN121 = '121sin' in sys.argv[3:]
CON6 = '6' in sys.argv[3:]
IP6 = socket.inet_pton(socket.AF_INET6, '2a01:4f8:1c1e:8f2a::1')
FUERA6 = socket.inet_pton(socket.AF_INET6, '2a00:1450:4001::1')
GW6 = socket.inet_pton(socket.AF_INET6, 'fe80::1')
PLAZO = float(os.environ.get('PLAZO', '120'))
GW_MAC = bytes.fromhex('02c0ffee0001')
GW = socket.inet_aton('172.31.1.1')
IP = socket.inet_aton('178.105.79.33')
FUERA = socket.inet_aton('1.1.1.1')
DIF = b'\xff' * 6

try:
    os.unlink(MIO)
except FileNotFoundError:
    pass
s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
s.bind(MIO)
s.settimeout(0.5)


def manda(t):
    try:
        s.sendto(t, QEMU)
    except OSError:
        pass


def suma(b):
    if len(b) % 2:
        b += b'\0'
    x = sum(struct.unpack('!%dH' % (len(b) // 2), b))
    while x >> 16:
        x = (x & 0xFFFF) + (x >> 16)
    return (~x) & 0xFFFF


def ip4(src, dst, proto, datos, ident=1):
    h = struct.pack('!BBHHHBBH4s4s', 0x45, 0, 20 + len(datos), ident, 0, 64, proto, 0, src, dst)
    h = h[:10] + struct.pack('!H', suma(h)) + h[12:]
    return h + datos


def udp(src, dst, sp, dp, datos):
    l = 8 + len(datos)
    pseudo = src + dst + struct.pack('!BBH', 0, 17, l)
    u = struct.pack('!HHHH', sp, dp, l, 0) + datos
    c = suma(pseudo + u) or 0xFFFF
    return u[:6] + struct.pack('!H', c) + u[8:]


def ip6(src, dst, datos, hl=64):
    """IPv6 con ICMPv6 dentro (la suma con la pseudocabecera)"""
    pseudo = src + dst + struct.pack('!IxxxB', len(datos), 58)
    datos = datos[:2] + b'\0\0' + datos[4:]
    datos = datos[:2] + struct.pack('!H', suma(pseudo + datos)) + datos[4:]
    return struct.pack('!IHBB', 0x60000000, len(datos), 58, hl) + src + dst + datos


def dhcp_resp(peticion, clase, mac):
    xid = peticion[4:8]
    b = struct.pack('!BBBB', 2, 1, 6, 0) + xid + b'\0\0' + peticion[10:12]
    b += b'\0' * 4 + IP + GW + b'\0' * 4 + peticion[28:44] + b'\0' * 192 + b'\x63\x82\x53\x63'
    op = bytes([53, 1, clase]) + bytes([54, 4]) + GW + bytes([51, 4]) + struct.pack('!I', 86400)
    op += bytes([1, 4]) + b'\xff\xff\xff\xff'
    if SIN121:
        op += bytes([3, 4]) + GW
        r = bytes([32]) + GW + b'\0\0\0\0'
        op += bytes([121, len(r)]) + r
    elif CON121:
        op += bytes([3, 4]) + socket.inet_aton('10.9.9.9')
        r = bytes([32]) + GW + b'\0\0\0\0' + bytes([0]) + GW
        op += bytes([121, len(r)]) + r
    else:
        op += bytes([3, 4]) + GW
    op += bytes([6, 8]) + socket.inet_aton('185.12.64.1') + socket.inet_aton('185.12.64.2') + b'\xff'
    b += op
    paq = ip4(GW, b'\xff\xff\xff\xff', 17, udp(GW, b'\xff\xff\xff\xff', 67, 68, b))
    return DIF + GW_MAC + b'\x08\x00' + paq


def opciones(d):
    o, i = {}, 240
    while i < len(d):
        c = d[i]
        if c == 255:
            break
        if c == 0:
            i += 1
            continue
        if i + 1 >= len(d):
            break
        l = d[i + 1]
        o[c] = d[i + 2:i + 2 + l]
        i += 2 + l
    return o


guest_mac = None
con_ip = None
arp_puerta = 0
pings, ecos_bien, ecos_mal = 0, 0, []
pedidas = b''
ns_puerta, pings6, ecos6_bien, ecos6_mal = 0, 0, 0, []
prox_ping6 = 0
t0 = time.time()
prox_ping = 0
while time.time() - t0 < PLAZO:
    try:
        t = s.recv(4096)
    except socket.timeout:
        t = None
    ahora = time.time()
    if con_ip and ahora >= prox_ping and pings < 5:
        pings += 1
        prox_ping = ahora + 1
        icmp = struct.pack('!BBHHH', 8, 0, 0, 0x4853, pings) + b'Hetzner' * 8
        icmp = icmp[:2] + struct.pack('!H', suma(icmp)) + icmp[4:]
        manda(guest_mac + GW_MAC + b'\x08\x00' + ip4(FUERA, IP, 1, icmp, 100 + pings))
    if CON6 and con_ip and ecos_bien >= 3 and ahora >= prox_ping6 and pings6 < 5:
        pings6 += 1
        prox_ping6 = ahora + 1
        icmp = struct.pack('!BBHHH', 128, 0, 0, 0x4836, pings6) + b'Hetzner6' * 8
        manda(guest_mac + GW_MAC + b'\x86\xdd' + ip6(FUERA6, IP6, icmp))
    if ecos_bien >= 3 and (not CON6 or ecos6_bien >= 3):
        break
    if SIN121 and pings >= 5 and ahora > prox_ping + 3:
        break
    if not t or len(t) < 14:
        continue
    dst, src, tipo = t[0:6], t[6:12], struct.unpack('!H', t[12:14])[0]
    if tipo == 0x0806 and len(t) >= 42:
        op = struct.unpack('!H', t[20:22])[0]
        spa, tpa = t[28:32], t[38:42]
        if op == 1 and tpa == GW:
            arp_puerta += 1
            print('  ARP: «¿quién tiene 172.31.1.1?» de %s (dice ser %s)' % (src.hex(':'), socket.inet_ntoa(spa)), flush=True)
            r = t[6:12]
            manda(r + GW_MAC + b'\x08\x06' + struct.pack('!HHBBH', 1, 0x0800, 6, 4, 2) + GW_MAC + GW + t[22:28] + spa)
        continue
    if tipo == 0x86DD and len(t) >= 54 + 8 and t[20] == 58:
        s6, d6, ic = t[22:38], t[38:54], t[54:]
        if ic[0] == 135 and len(ic) >= 24 and ic[8:24] == GW6:
            ns_puerta += 1
            print('  ND: «¿quién tiene fe80::1?» de %s (desde %s)' % (src.hex(':'), socket.inet_ntop(socket.AF_INET6, s6)), flush=True)
            na = struct.pack('!BBHI', 136, 0, 0, 0xE0000000) + GW6 + bytes([2, 1]) + GW_MAC
            manda(src + GW_MAC + b'\x86\xdd' + ip6(GW6, s6, na, 255))
        elif ic[0] == 129:
            if dst == GW_MAC and s6 == IP6 and d6 == FUERA6:
                ecos6_bien += 1
                print('  eco IPv6 %d: de 2a01:4f8:1c1e:8f2a::1 a 2a00:1450:4001::1, por la MAC de fe80::1: bien' % struct.unpack('!H', ic[6:8])[0], flush=True)
            else:
                ecos6_mal.append('a la MAC %s, %s -> %s' % (dst.hex(':'), socket.inet_ntop(socket.AF_INET6, s6), socket.inet_ntop(socket.AF_INET6, d6)))
                print('  eco IPv6 a donde no es: ' + ecos6_mal[-1], flush=True)
        continue
    if tipo != 0x0800 or len(t) < 34:
        continue
    ih = (t[14] & 15) * 4
    proto = t[23]
    sip, dip = t[26:30], t[30:34]
    cuerpo = t[14 + ih:]
    if proto == 17 and len(cuerpo) >= 8 and struct.unpack('!H', cuerpo[2:4])[0] == 67:
        d = cuerpo[8:]
        o = opciones(d)
        clase = o.get(53, b'\0')[0]
        guest_mac = d[28:34]
        if 55 in o:
            pedidas = o[55]
        if clase == 1:
            print('  DHCP: DISCOVER de %s; pide las opciones %s' % (guest_mac.hex(':'), list(pedidas)), flush=True)
            manda(dhcp_resp(d, 2, guest_mac))
        elif clase == 3:
            print('  DHCP: REQUEST de %s' % guest_mac.hex(':'), flush=True)
            manda(dhcp_resp(d, 5, guest_mac))
            if not con_ip:
                con_ip = ahora
                prox_ping = ahora + 3
        continue
    if proto == 1 and len(cuerpo) >= 8 and cuerpo[0] == 0:
        if dst == GW_MAC and dip == FUERA and sip == IP:
            ecos_bien += 1
            print('  eco %d: de 178.105.79.33 a 1.1.1.1, por la MAC de la puerta: bien' % struct.unpack('!H', cuerpo[6:8])[0], flush=True)
        else:
            ecos_mal.append('a la MAC %s, %s -> %s' % (dst.hex(':'), socket.inet_ntoa(sip), socket.inet_ntoa(dip)))
            print('  eco a donde no es: ' + ecos_mal[-1], flush=True)

pide121 = 121 in pedidas
if SIN121:
    if con_ip and pings >= 5 and ecos_bien == 0 and not ecos_mal:
        print('red_hetzner: bien (la 121 sin ruta por omisión, con la 3: IP dada, sin puerta; %d pings de fuera sin respuesta)' % pings, flush=True)
        sys.exit(0)
    print('red_hetzner: MAL (121 sin ruta por omisión: DHCP %s, pings %d, ecos %d, mal %s)' % ('dado' if con_ip else 'sin acabar', pings, ecos_bien, ecos_mal[:3]), flush=True)
    sys.exit(1)
bien6 = not CON6 or (ecos6_bien >= 3 and not ecos6_mal and ns_puerta >= 1)
if ecos_bien >= 3 and not ecos_mal and arp_puerta >= 1 and bien6:
    print('red_hetzner: bien (IP en /32 y la puerta 172.31.1.1 fuera de la subred%s: %d ecos a 1.1.1.1 por la MAC de la puerta, %d ARP a la puerta; pide la 121: %s%s)'
          % (', con la 121 y una opción 3 falsa' if CON121 else '', ecos_bien, arp_puerta, 'sí' if pide121 else 'no',
             '; IPv6 fija: %d ecos a 2a00:1450:4001::1 por la MAC de fe80::1, %d NS a la puerta' % (ecos6_bien, ns_puerta) if CON6 else ''), flush=True)
    sys.exit(0)
print('red_hetzner: MAL (DHCP %s; ARP a la puerta: %d; ecos bien %d; mal: %s%s)' % ('dado' if con_ip else 'sin acabar', arp_puerta, ecos_bien, ecos_mal[:3],
      '; IPv6: NS a la puerta %d, ecos bien %d, mal %s' % (ns_puerta, ecos6_bien, ecos6_mal[:3]) if CON6 else ''), flush=True)
sys.exit(1)
