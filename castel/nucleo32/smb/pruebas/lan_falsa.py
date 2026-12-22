#!/usr/bin/env python3
# lan_falsa.py - una red local de mentira para probar «buscar equipos» de
# SMB.BIN: contesta a las preguntas de mDNS (RFC 6762/6763), de NetBIOS
# (NBSTAT, RFC 1002 4.2.17-18) y de WS-Discovery (el Probe, [MS-WSD] y
# WS-Discovery 1.1) como lo haría una Raspberry con Samba, una impresora y
# un portátil con Windows. Escucha en 127.0.0.1 (QEMU, con la red de
# usuario, la ve como 10.0.2.2), en los puertos que se le digan o en unos
# libres, y los apunta en CARPETA/puertos («mdns=...», «nbns=...»,
# «wsd=...»); lo que le llega, en CARPETA/registro.
# Escrito aquí a partir de las normas; nada de otro programa.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import os
import select
import socket
import struct
import sys


def nombre_dns(n):
    b = b''
    for p in n.split('.'):
        if p:
            b += bytes([len(p)]) + p.encode()
    return b + b'\0'


def rr(nombre, tipo, datos, clase=1):
    return nombre_dns(nombre) + struct.pack('>HHIH', tipo, clase, 120, len(datos)) + datos


def respuesta_mdns(pregunta):
    rid = pregunta[:2] if len(pregunta) >= 2 else b'\0\0'
    rrs = [
        rr('_smb._tcp.local', 12, nombre_dns('Raspberry._smb._tcp.local')),
        rr('Raspberry._smb._tcp.local', 33, struct.pack('>HHH', 0, 0, 445) + nombre_dns('raspberry.local'), 0x8001),
        rr('Raspberry._device-info._tcp.local', 16, bytes([12]) + b'model=RPi3,1'),
        rr('_ipp._tcp.local', 12, nombre_dns('Impresora del salon._ipp._tcp.local')),
        rr('raspberry.local', 1, bytes([10, 0, 2, 2]), 0x8001),
    ]
    cab = rid + struct.pack('>HHHHH', 0x8400, 0, len(rrs), 0, 0)
    return cab + b''.join(rrs)


def respuesta_nbns(pregunta):
    if len(pregunta) < 50:
        return None
    rid = pregunta[:2]
    nombres = [(b'RASPBERRY      ', 0x00, 0x0400), (b'RASPBERRY      ', 0x20, 0x0400), (b'WORKGROUP      ', 0x00, 0x8400)]
    datos = bytes([len(nombres)])
    for n, s, f in nombres:
        datos += n + bytes([s]) + struct.pack('>H', f)
    datos += b'\0' * 46
    return rid + struct.pack('>HHHHH', 0x8400, 0, 1, 0, 0) + pregunta[12:46] + struct.pack('>HHIH', 0x21, 1, 0, len(datos)) + datos


def respuesta_wsd(pregunta):
    t = pregunta.decode('utf-8', 'replace')
    mid = 'urn:uuid:0'
    i = t.find('MessageID>')
    if i >= 0:
        j = t.find('<', i)
        mid = t[i + 10:j]
    return ('<?xml version="1.0" encoding="utf-8"?><soap:Envelope xmlns:soap="http://www.w3.org/2003/05/soap-envelope" '
            'xmlns:wsa="http://schemas.xmlsoap.org/ws/2004/08/addressing" xmlns:wsd="http://schemas.xmlsoap.org/ws/2005/04/discovery" '
            'xmlns:wsdp="http://schemas.xmlsoap.org/ws/2006/02/devprof" xmlns:pub="http://schemas.microsoft.com/windows/pub/2005/07">'
            '<soap:Header><wsa:To>http://schemas.xmlsoap.org/ws/2004/08/addressing/role/anonymous</wsa:To>'
            '<wsa:Action>http://schemas.xmlsoap.org/ws/2005/04/discovery/ProbeMatches</wsa:Action>'
            '<wsa:MessageID>urn:uuid:5f0e0b1c-0000-4000-8000-000000000001</wsa:MessageID>'
            '<wsa:RelatesTo>%s</wsa:RelatesTo></soap:Header><soap:Body><wsd:ProbeMatches><wsd:ProbeMatch>'
            '<wsa:EndpointReference><wsa:Address>urn:uuid:5f0e0b1c-0000-4000-8000-000000000002</wsa:Address></wsa:EndpointReference>'
            '<wsd:Types>wsdp:Device pub:Computer</wsd:Types><wsd:XAddrs>http://10.0.2.2:5357/x</wsd:XAddrs>'
            '<wsd:MetadataVersion>1</wsd:MetadataVersion><pub:Computer>RASPBERRY/Workgroup:WORKGROUP</pub:Computer>'
            '</wsd:ProbeMatch></wsd:ProbeMatches></soap:Body></soap:Envelope>' % mid).encode()


def main():
    carpeta = sys.argv[1]
    os.makedirs(carpeta, exist_ok=True)
    pedidos = {}
    for a in sys.argv[2:]:
        k, v = a.split('=')
        pedidos[k] = int(v)
    socks = {}
    for k in ('mdns', 'nbns', 'wsd'):
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.bind(('127.0.0.1', pedidos.get(k, 0)))
        socks[s] = k
    with open(os.path.join(carpeta, 'puertos.nue'), 'w') as f:
        for s, k in socks.items():
            f.write('%s=%d\n' % (k, s.getsockname()[1]))
    os.rename(os.path.join(carpeta, 'puertos.nue'), os.path.join(carpeta, 'puertos'))
    reg = open(os.path.join(carpeta, 'registro'), 'a', buffering=1)
    while True:
        r, _, _ = select.select(list(socks), [], [], 1)
        for s in r:
            d, de = s.recvfrom(4096)
            k = socks[s]
            reg.write('%s: %d octetos de %s:%d\n' % (k, len(d), de[0], de[1]))
            if k == 'mdns':
                c = respuesta_mdns(d)
            elif k == 'nbns':
                c = respuesta_nbns(d)
            else:
                c = respuesta_wsd(d)
                reg.write('wsd: %s\n' % d[:2000].decode('utf-8', 'replace').replace('\n', ' '))
            if c:
                s.sendto(c, de)


if __name__ == '__main__':
    main()
