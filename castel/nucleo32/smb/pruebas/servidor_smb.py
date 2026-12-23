#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# servidor_smb.py - un servidor SMB 2/3 MÍNIMO, solo para las pruebas de
# SMB.BIN (el cliente de las unidades de red de Hispa-Pentium). No es Samba
# ni lo pretende: en el PC de pruebas no hay smbd y no se instala nada. Está
# escrito aquí, de las especificaciones públicas ([MS-SMB2], [MS-NLMP],
# [MS-SPNG], [MS-SRVS], [MS-RPCE] / C706), aparte del cliente en C, para que
# un fallo de entender la norma en uno no se tape con el mismo fallo en el
# otro. AES-CMAC, AES-CCM y AES-GCM, del paquete «cryptography»; MD4 y RC4,
# escritos aquí (OpenSSL 3 ya no da MD4).
#
#   python3 servidor_smb.py CARPETA_DE_CONTROL [opciones]
#     --puerto N           (0: uno libre; se escribe en CARPETA/puerto)
#     --escucha IP         dónde escucha: 127.0.0.1 si no se dice (solo este
#                          equipo; QEMU llega igual, por 10.0.2.2). Nunca en
#                          toda la red: lleva recursos con escritura y
#                          usuarios de mentira
#     --recurso NOMBRE=DIR (los que hagan falta)
#     --usuario U:CLAVE    (los que hagan falta)
#     --dialecto 202|210|300|302|311   el más alto que acepta
#     --exige-firma        SecurityMode con SIGNING_REQUIRED
#     --cifra              exige cifrado (SessionFlags ENCRYPT_DATA). Como
#                          Samba 4.23 con «server smb encrypt = required»: a
#                          la sesión que no va a poder cifrar (2.0.2, 2.1, sin
#                          algoritmo en común, o sin usuario) le contesta
#                          STATUS_ACCESS_DENIED al final del SESSION_SETUP
#     --cifra-deseada      cifra «si se puede» (Samba, «server smb encrypt =
#                          desired»): pone ENCRYPT_DATA en todas las sesiones
#                          (también en 2.x y a los invitados) y atiende igual
#                          lo que llegue sin cifrar
#     --cifra-recurso      el recurso exige cifrado (ShareFlags ENCRYPT_DATA);
#                          a la sesión que no puede cifrar, ACCESS_DENIED
#     --invitado           los usuarios que no existen entran como invitado
#     --todos-invitados    (pruebas) a todos, con usuario bueno o no, se les
#                          contesta con una sesión de invitado (lo que haría
#                          alguien en medio para dejar la sesión sin firma)
#     --cifrado ccm|gcm    (3.1.1) el que prefiere
#     --corta N            corta la conexión al pedido número N (una vez)
#     --mal-firma          (pruebas) firma mal las respuestas
#     --mal-validar        (pruebas) VALIDATE_NEGOTIATE dice otro dialecto
#     --sin-validar        no sabe VALIDATE_NEGOTIATE (error firmado)
#     --niega-validar      contesta STATUS_ACCESS_DENIED a VALIDATE_NEGOTIATE
#     --rebaja D           (pruebas) como si alguien en medio hubiera quitado
#                          del NEGOTIATE los dialectos mayores que D: el
#                          servidor solo «ve» esos, elige entre ellos, y al
#                          comprobar ve que la lista firmada es otra y corta
#     --solo-smb1          contesta como un servidor que solo sabe SMB1
# En CARPETA/registro: una línea por pedido («orden estado ...»).
import re
import os, sys, socket, struct, threading, hmac, hashlib, time, argparse, uuid, errno
from cryptography.hazmat.primitives import cmac
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms
from cryptography.hazmat.primitives.ciphers.aead import AESCCM, AESGCM

# ---------------------------------------------------------------- cripto
def md4(m):
    m = bytearray(m)
    n = len(m) * 8
    m.append(0x80)
    while len(m) % 64 != 56:
        m.append(0)
    m += struct.pack('<Q', n)
    h = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476]
    rl = lambda x, s: ((x << s) | (x >> (32 - s))) & 0xffffffff
    for i in range(0, len(m), 64):
        x = struct.unpack('<16I', m[i:i + 64])
        a, b, c, d = h
        for j in range(16):
            k = j
            a = rl((a + ((b & c) | (~b & d)) + x[k]) & 0xffffffff, (3, 7, 11, 19)[j % 4])
            a, b, c, d = d, a, b, c
        for j in range(16):
            k = (j % 4) * 4 + j // 4
            a = rl((a + ((b & c) | (b & d) | (c & d)) + x[k] + 0x5a827999) & 0xffffffff, (3, 5, 9, 13)[j % 4])
            a, b, c, d = d, a, b, c
        for j in range(16):
            k = (0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15)[j]
            a = rl((a + (b ^ c ^ d) + x[k] + 0x6ed9eba1) & 0xffffffff, (3, 9, 11, 15)[j % 4])
            a, b, c, d = d, a, b, c
        h = [(h[0] + a) & 0xffffffff, (h[1] + b) & 0xffffffff, (h[2] + c) & 0xffffffff, (h[3] + d) & 0xffffffff]
    return struct.pack('<4I', *h)

def rc4(k, d):
    s = list(range(256)); j = 0
    for i in range(256):
        j = (j + s[i] + k[i % len(k)]) & 255; s[i], s[j] = s[j], s[i]
    i = j = 0; o = bytearray()
    for c in d:
        i = (i + 1) & 255; j = (j + s[i]) & 255; s[i], s[j] = s[j], s[i]
        o.append(c ^ s[(s[i] + s[j]) & 255])
    return bytes(o)

def hmd5(k, *d):
    return hmac.new(k, b''.join(d), hashlib.md5).digest()

def acmac(k, d):
    c = cmac.CMAC(algorithms.AES(k)); c.update(d); return c.finalize()

def kdf(k, etiqueta, contexto):
    return hmac.new(k, struct.pack('>I', 1) + etiqueta + b'\0' + contexto + struct.pack('>I', 128), hashlib.sha256).digest()[:16]

# ---------------------------------------------------------------- DER/SPNEGO
def der_lee(b, i):
    t = b[i]; l = b[i + 1]; i += 2
    if l & 0x80:
        n = l & 0x7f; l = int.from_bytes(b[i:i + n], 'big'); i += n
    return t, b[i:i + l], i + l

def der(t, d):
    l = len(d)
    if l < 0x80: h = bytes([l])
    elif l < 0x100: h = bytes([0x81, l])
    else: h = bytes([0x82, l >> 8, l & 255])
    return bytes([t]) + h + d

OID_NTLM = bytes.fromhex('2b06010401823702020a')
MECHS = der(0x30, der(0x06, OID_NTLM))

def spnego_token(b):
    # NegTokenInit (60...) o NegTokenResp (a1...): da (mechToken/responseToken, mechListMIC, mechTypes)
    tok = mic = mechs = None
    t, d, _ = der_lee(b, 0)
    if t == 0x60:
        _, _, i = der_lee(d, 0)           # el OID de SPNEGO
        t, d, _ = der_lee(d, i)           # a0
        t, d, _ = der_lee(d, 0)           # 30
    elif t == 0xa1:
        t, d, _ = der_lee(d, 0)
    i = 0
    while i < len(d):
        t, x, i = der_lee(d, i)
        tt, y, _ = der_lee(x, 0)
        if t == 0xa0 and tt == 0x30: mechs = der(0x30, y)
        if t == 0xa2: tok = y
        if t == 0xa3: mic = y
    return tok, mic, mechs

# ---------------------------------------------------------------- NTSTATUS
OK, PEND, MAS, NO_MAS, FIN = 0, 0x103, 0xC0000016, 0x80000006, 0xC0000011
NO_ARCHIVO = 0xC000000F     # STATUS_NO_SUCH_FILE


_PATRONES = {}


def casa_fsa(nombre, patron):
    """¿Casa el nombre con el patrón? [MS-FSA] 2.1.4.4, sin distinguir mayúsculas:
    «*» cero o más letras; «?» una; «<» (DOS_STAR) cero o más hasta el último punto;
    «>» (DOS_QM) una letra, o nada ante un punto o el final; «"» (DOS_DOT) un punto,
    o nada al final. Por unidades de UTF-16, como un servidor de verdad."""
    if not any(x in patron for x in '?<>"'):
        # (solo «*»: lo mismo, deprisa; las carpetas de las pruebas tienen miles de nombres)
        r = _PATRONES.get(patron)
        if r is None:
            r = _PATRONES[patron] = re.compile('.*'.join(re.escape(x) for x in patron.upper().split('*')), re.S)
        return r.fullmatch(nombre.upper()) is not None
    n = nombre.upper().encode('utf-16-le'); e = patron.upper().encode('utf-16-le')
    n = [n[i:i + 2] for i in range(0, len(n), 2)]; e = [e[i:i + 2] for i in range(0, len(e), 2)]
    c = lambda x: x.encode('utf-16-le')
    if e in ([c('*')], [c('*'), c('.'), c('*')]): return True
    ultimo = max([i for i, x in enumerate(n) if x == c('.')], default=-1)
    visto = {}

    def va(i, j):
        k = (i, j)
        if k in visto: return visto[k]
        if j == len(e): r = i == len(n)
        elif e[j] == c('*'): r = any(va(q, j + 1) for q in range(i, len(n) + 1))
        elif e[j] == c('<'): r = any(va(q, j + 1) for q in range(i, (ultimo if ultimo >= i else len(n)) + 1))
        elif e[j] == c('?'): r = i < len(n) and va(i + 1, j + 1)
        elif e[j] == c('>'): r = (i < len(n) and n[i] != c('.') and va(i + 1, j + 1)) or ((i == len(n) or n[i] == c('.')) and va(i, j + 1))
        elif e[j] == c('"'): r = (i < len(n) and n[i] == c('.') and va(i + 1, j + 1)) or (i == len(n) and va(i, j + 1))
        else: r = i < len(n) and n[i] == e[j] and va(i + 1, j + 1)
        visto[k] = r
        return r
    return va(0, 0)
LOGON, DENEG, NO_HAY, SIN_CAMINO, YA, NO_VACIA = 0xC000006D, 0xC0000022, 0xC0000034, 0xC000003A, 0xC0000035, 0xC0000101
ES_CARP, NO_CARP, MAL_RECURSO, MAL_PAR, NO_SOP, CERRADO = 0xC00000BA, 0xC0000103, 0xC00000CC, 0xC000000D, 0xC00000BB, 0xC0000128
DESBORDA = 0x80000005

# (SM-9) los nombres que da el servidor con --nombres-malos: ninguno debe
# llegar a un programa de Hispa (todos llevan «MALO», para buscarlos)
MALOS = ['..\\MALO1.TXT', '..\\..\\MALO2.TXT', 'a/MALO3.TXT', 'c:MALO4.TXT', 'MALO5 con espacio final ', 'MALO6.', 'MALO7*.TXT',
         'MALO8?.TXT', '"MALO9".TXT', '<MALO10>.TXT', 'MALO|11.TXT', '\\MALO12.TXT', 'MALO\x0113.TXT', '..\\MALODIR', 'MALODIR2\\..\\..', 'MALO14\x00.TXT']


class Fallo(Exception):
    def __init__(self, st): self.st = st

def ft(t):  # segundos de Unix a FILETIME
    return int(t * 10000000) + 116444736000000000

# ---------------------------------------------------------------- RPC (srvsvc)
def ndr_cadena(s):
    u = (s + '\0').encode('utf-16-le'); n = len(s) + 1
    b = struct.pack('<III', n, 0, n) + u
    while len(b) % 4: b += b'\0'
    return b

def srvsvc_lista(recursos):
    # NetrShareEnum respuesta, nivel 1 ([MS-SRVS] 3.1.4.8, 2.2.4.23)
    n = len(recursos)
    b = struct.pack('<II', 1, 1)                     # InfoStruct: Level 1, unión nivel 1
    b += struct.pack('<I', 0x20000)                  # puntero al SHARE_INFO_1_CONTAINER
    b += struct.pack('<II', n, 0x20004)              # EntriesRead, puntero al arreglo
    b += struct.pack('<I', n)                        # (el tamaño del arreglo conformado)
    for k, (nom, tipo, com) in enumerate(recursos):
        b += struct.pack('<III', 0x20008 + 8 * k, tipo, 0x2000c + 8 * k)
    for nom, tipo, com in recursos:
        b += ndr_cadena(nom) + ndr_cadena(com)
    b += struct.pack('<I', n)                        # TotalEntries
    b += struct.pack('<I', 0)                        # ResumeHandle (nulo)
    b += struct.pack('<I', 0)                        # WERROR
    return b

# ---------------------------------------------------------------- el servidor
class Conexion:
    def __init__(self, srv, s):
        self.srv, self.s = srv, s
        self.dialecto = 0; self.preauth = b'\0' * 64; self.sesiones = {}; self.cifra = 0
        self.arboles = {}; self.abiertos = {}; self.n_pedidos = 0; self.neg_req = b''
        self.guid = uuid.uuid4().bytes

    def lee(self, n):
        b = b''
        while len(b) < n:
            x = self.s.recv(n - len(b))
            if not x: raise EOFError
            b += x
        return b

    def manda(self, m, ses=None, cifrar=False):
        if cifrar and ses:
            nonce = os.urandom(16)
            if self.cifra == 2: nonce = nonce[:12] + b'\0' * 4
            else: nonce = nonce[:11] + b'\0' * 5
            th = nonce + struct.pack('<IHHQ', len(m), 0, 1, ses['id'])
            if self.cifra == 2: ct = AESGCM(ses['s2c']).encrypt(nonce[:12], m, th)
            else: ct = AESCCM(ses['s2c'], tag_length=16).encrypt(nonce[:11], m, th)
            m = b'\xfdSMB' + ct[-16:] + th + ct[:-16]
        self.s.sendall(struct.pack('>I', len(m)) + m)

    def firma(self, ses, m):
        m = m[:48] + b'\0' * 16 + m[64:]
        if self.dialecto >= 0x300: f = acmac(ses['firma'], m)
        else: f = hmac.new(ses['firma'], m, hashlib.sha256).digest()[:16]
        if self.srv.a.mal_firma: f = bytes([f[0] ^ 1]) + f[1:]
        return f

    def bucle(self):
        while True:
            l = struct.unpack('>I', self.lee(4))[0]
            if l > 0x1000000: return
            m = self.lee(l & 0xffffff)
            cifrada = False
            if m[:4] == b'\xfdSMB':
                th = m[20:52]; orig, _, fl, sid = struct.unpack('<IHHQ', th[16:])
                ses = self.sesiones.get(sid)
                if not ses or 'c2s' not in ses: return
                ct = m[52:] + m[4:20]
                # (SM-19) el nonce del cliente: un contador puro que solo sube
                # (8 octetos, el bajo primero) y el resto del campo a cero; nunca repetido
                n16 = th[:16]; cuenta = struct.unpack('<Q', n16[:8])[0]
                vistos = ses.setdefault('nonces', set())
                if n16 in vistos: self.srv.apunta('nonce REPETIDO del cliente: %s' % n16.hex())
                elif n16[8:] != b'\0' * 8 or cuenta <= ses.get('nonce_max', 0): self.srv.apunta('nonce que no es un contador que sube: %s' % n16.hex())
                else:
                    ses['nonce_max'] = cuenta
                    if len(vistos) in (0, 9): self.srv.apunta('nonce del cliente: contador %d' % cuenta)
                vistos.add(n16)
                if self.cifra == 2: m = AESGCM(ses['c2s']).decrypt(th[:12], ct, th)
                else: m = AESCCM(ses['c2s'], tag_length=16).decrypt(th[:11], ct, th)
                cifrada = True
            if m[:4] == b'\xffSMB':
                self.srv.apunta('smb1 (no se contesta en SMB2)')
                if self.srv.a.solo_smb1: return
            self.n_pedidos += 1
            if self.srv.a.corta and self.n_pedidos == self.srv.a.corta and not self.srv.cortado:
                self.srv.cortado = True
                self.srv.apunta('corte: la conexión se cierra al pedido %d' % self.n_pedidos)
                return
            self.atiende(m, cifrada)

    def atiende(self, m, cifrada):
        if self.srv.a.solo_smb1:
            # como un servidor viejo: contesta en SMB1 (STATUS_NOT_SUPPORTED) y nada más
            self.s.sendall(struct.pack('>I', 35) + b'\xffSMBr' + struct.pack('<I', NO_SOP) + b'\0' * 24 + b'\0\0\0')
            return
        (prot, tam, coste, st, orden, cred, fl, sig, mid, pid, tid, sid) = struct.unpack('<4sHHIHHIIQIIQ', m[:48])
        ses = self.sesiones.get(sid)
        firmada = bool(fl & 8)
        if firmada and ses and 'firma' in ses and not cifrada:
            if self.firma_ok(ses, m) is False:
                self.srv.apunta('firma mala del cliente en la orden %d' % orden)
                return
        if ses and ses.get('cifrar') and not cifrada and orden not in (0, 1):
            self.srv.apunta('sin cifrar en una sesión cifrada: orden %d' % orden)
            return
        cuerpo = m[64:]
        try:
            st, r, tid2, sid2 = self.orden(orden, cuerpo, m, tid, sid, ses)
        except Fallo as e:
            st, r, tid2, sid2 = e.st, struct.pack('<HHI', 9, 0, 0) + b'\0', tid, sid
        except (IndexError, struct.error, ValueError, KeyError, UnicodeDecodeError) as e:
            self.srv.apunta('pedido malo: %r' % e)
            st, r, tid2, sid2 = MAL_PAR, struct.pack('<HHI', 9, 0, 0) + b'\0', tid, sid
        self.srv.apunta('%d %08x' % (orden, st))
        ses = self.sesiones.get(sid2)
        hfl = 1
        cab = struct.pack('<4sHHIHHIIQIIQ', b'\xfeSMB', 64, coste, st, orden, 64, hfl, 0, mid, pid, tid2, sid2) + b'\0' * 16
        resp = cab + r
        firmar = ses and 'firma' in ses and (firmada or self.srv.a.exige_firma or orden == 1 and st == 0) and not ((ses.get('cifrar') or cifrada) and orden not in (0, 1))
        if firmar and not ses.get('invitado'):
            resp = resp[:16] + struct.pack('<I', hfl | 8) + resp[20:]
            resp = resp[:48] + self.firma(ses, resp) + resp[64:]
        if orden == 0:
            self.preauth = hashlib.sha512(self.preauth + resp).digest()
        if orden == 1 and st == MAS and ses:
            ses['preauth'] = hashlib.sha512(ses['preauth'] + resp).digest()
        self.manda(resp, ses, bool(ses and (ses.get('cifrar') or cifrada) and orden not in (0, 1)))

    def firma_ok(self, ses, m):
        f = m[48:64]
        mm = m[:48] + b'\0' * 16 + m[64:]
        if self.dialecto >= 0x300: g = acmac(ses['firma'], mm)
        else: g = hmac.new(ses['firma'], mm, hashlib.sha256).digest()[:16]
        return f == g

    # ------------------------------------------------------------ órdenes
    def orden(self, o, b, m, tid, sid, ses):
        a = self.srv.a
        if o == 0: return self.negocia(b, m) + (0, 0)
        if o == 1: return self.sesion(b, m, sid)
        if not ses or not ses.get('hecha'): raise Fallo(0xC0000203)
        if a.exige_firma and not ses.get('invitado') and not (m[16] & 8) and not ses.get('cifrar'):
            self.srv.apunta('pedido sin firmar con la firma exigida'); raise Fallo(DENEG)
        if o == 2:
            del self.sesiones[sid]; return OK, struct.pack('<HH', 4, 0), tid, sid
        if o == 13: return OK, struct.pack('<HH', 4, 0), tid, sid
        if o == 3:
            off, n = struct.unpack('<HH', b[4:8])
            ruta = m[off:off + n].decode('utf-16-le')
            nom = ruta.split('\\')[-1].upper()
            if nom == 'IPC$': tipo, d = 2, None
            elif nom in self.srv.recursos: tipo, d = 1, self.srv.recursos[nom]
            else: raise Fallo(MAL_RECURSO)
            t = len(self.arboles) + 1 + int(time.time()) % 1000 * 16
            self.arboles[t] = (tipo, d, nom)
            fl = 0x8000 if (a.cifra_recurso and tipo == 1) else 0
            if fl and 'c2s' not in ses:
                self.srv.apunta('recurso cifrado y la sesión no puede cifrar: denegado'); raise Fallo(DENEG)
            return OK, struct.pack('<HBBIII', 16, tipo, 0, fl, 0, 0x1f01ff), t, sid
        if tid not in self.arboles: raise Fallo(0xC00000C9)
        tipo, raiz, nomr = self.arboles[tid]
        if o == 4:
            del self.arboles[tid]; return OK, struct.pack('<HH', 4, 0), tid, sid
        if o == 5: return self.crea(b, m, tipo, raiz) + (tid, sid)
        if o == 6:
            fid = b[8:24]; x = self.abiertos.pop(fid, None)
            if not x: raise Fallo(CERRADO)
            if x.get('f'): x['f'].close()
            if x.get('borrar'):
                try:
                    if os.path.isdir(x['ruta']): os.rmdir(x['ruta'])
                    else: os.unlink(x['ruta'])
                except OSError as e:
                    if e.errno == errno.ENOTEMPTY: raise Fallo(NO_VACIA)
            if struct.unpack('<H', b[2:4])[0] & 1 and os.path.exists(x['ruta']):
                return OK, struct.pack('<HHI', 60, 1, 0) + self.atr(x['ruta']), tid, sid
            return OK, struct.pack('<HHI', 60, 0, 0) + b'\0' * 52, tid, sid
        if o == 8:
            n, pos = struct.unpack('<IQ', b[4:16]); x = self.fid(b[16:32])
            if n > 65536: raise Fallo(MAL_PAR)
            if x.get('tuberia') is not None:
                d = x['tuberia'][:n]; x['tuberia'] = x['tuberia'][n:]
            else:
                x['f'].seek(pos); d = x['f'].read(n)
                if not d and n: raise Fallo(FIN)
            return OK, struct.pack('<HBBII', 17, 80, 0, len(d), 0) + b'\0' * 4 + d, tid, sid
        if o == 9:
            off, n, pos = struct.unpack('<HIQ', b[2:16]); x = self.fid(b[16:32])
            d = m[off:off + n]
            if x.get('tuberia') is not None:
                x['tuberia'] = self.rpc(d); return OK, struct.pack('<HHII', 17, 0, len(d), 0) + b'\0' * 4, tid, sid
            if not x.get('w'): raise Fallo(DENEG)
            x['f'].seek(pos); x['f'].write(d); x['f'].flush()
            return OK, struct.pack('<HHII', 17, 0, len(d), 0) + b'\0' * 4, tid, sid
        if o == 14: return self.lista(b, m) + (tid, sid)
        if o == 16:
            tipo_i, clase = b[2], b[3]
            if tipo_i == 2 and clase == 7:
                d = struct.pack('<QQQII', 262144, 131072, 131072, 8, 512)
                return OK, struct.pack('<HHI', 9, 72, len(d)) + d, tid, sid
            raise Fallo(NO_SOP)
        if o == 17: return self.pon(b, m, raiz) + (tid, sid)
        if o == 11: return self.ioctl(b, m) + (tid, sid)
        raise Fallo(NO_SOP)

    def fid(self, f):
        x = self.abiertos.get(f)
        if not x: raise Fallo(CERRADO)
        return x

    def negocia(self, b, m):
        a = self.srv.a
        n = struct.unpack('<H', b[2:4])[0]
        ofrece = [struct.unpack('<H', b[36 + 2 * i:38 + 2 * i])[0] for i in range(n)]
        self.cguid = b[12:28]; self.cmodo = struct.unpack('<H', b[4:6])[0]; self.ccap = struct.unpack('<I', b[8:12])[0]
        if a.rebaja: ofrece = [x for x in ofrece if x <= a.rebaja]
        self.cofrece = ofrece
        d = max([x for x in ofrece if x <= a.dialecto] or [0])
        if not d: raise Fallo(NO_SOP)
        self.dialecto = d
        # (SM-16) lo que dice el cliente de la firma: 1 la sabe, 3 la exige
        self.srv.apunta('negocia: modo de seguridad del cliente %d' % struct.unpack('<H', b[4:6])[0])
        self.preauth = hashlib.sha512(b'\0' * 64 + m).digest()
        ctx = b''; nctx = 0
        if d == 0x311:
            off = struct.unpack('<I', b[28:32])[0]; nc = struct.unpack('<H', b[32:34])[0]
            cifras = []
            for _ in range(nc):
                off = (off + 7) & ~7
                t, l = struct.unpack('<HH', m[off:off + 4]); x = m[off + 8:off + 8 + l]
                if t == 2: cifras = [struct.unpack('<H', x[2 + 2 * i:4 + 2 * i])[0] for i in range(struct.unpack('<H', x[:2])[0])]
                off += 8 + l
            pref = [2, 1] if a.cifrado == 'gcm' else [1, 2]
            self.cifra = next((c for c in pref if c in cifras), 0)
            sal = os.urandom(32)
            c1 = struct.pack('<HHI', 1, 38, 0) + struct.pack('<HHH', 1, 32, 1) + sal
            c1 += b'\0' * ((8 - len(c1) % 8) % 8)
            c2 = struct.pack('<HHI', 2, 4, 0) + struct.pack('<HH', 1, self.cifra)
            ctx = c1 + c2; nctx = 2
        elif d >= 0x300:
            self.cifra = 1 if self.ccap & 0x40 else 0
        modo = 3 if a.exige_firma else 1
        caps = 0x44 if d >= 0x300 else 0x4
        self.scaps, self.smodo = caps, modo
        segtok = der(0x60, der(0x06, bytes.fromhex('2b0601050502')) + der(0xa0, der(0x30, der(0xa0, MECHS))))
        boff = 64 + 64
        fijo = struct.pack('<HHHH16sIIIIQQHHI', 65, modo, d, nctx, self.guid, caps, 65536, 65536, 65536, ft(time.time()), 0, boff, len(segtok), 0)
        cuerpo = fijo + segtok
        if nctx:
            pad = (8 - (64 + len(cuerpo)) % 8) % 8
            cuerpo += b'\0' * pad
            off = 64 + len(cuerpo)
            cuerpo = cuerpo[:60] + struct.pack('<I', off) + cuerpo[64:] + ctx
        return OK, cuerpo

    def sesion(self, b, m, sid):
        a = self.srv.a
        off, n = struct.unpack('<HH', b[12:16])
        tok, mic, mechs = spnego_token(m[off:off + n])
        if not sid:
            sid = int.from_bytes(os.urandom(6), 'little') | 1
            self.sesiones[sid] = {'id': sid, 'preauth': self.preauth}
        ses = self.sesiones.get(sid)
        if not ses: raise Fallo(0xC0000203)
        ses['preauth'] = hashlib.sha512(ses['preauth'] + m).digest()
        if tok[8:12] == b'\x01\0\0\0':
            ses['neg'] = tok
            reto = os.urandom(8); ses['reto'] = reto
            def av(i, s): u = s.encode('utf-16-le'); return struct.pack('<HH', i, len(u)) + u
            info = av(2, 'PRUEBAS') + av(1, 'SERVIDOR') + av(4, 'pruebas.local') + av(3, 'servidor.pruebas.local')
            info += struct.pack('<HHQ', 7, 8, ft(time.time())) + struct.pack('<HH', 0, 0)
            nom = 'PRUEBAS'.encode('utf-16-le')
            fl = struct.unpack('<I', tok[12:16])[0] & 0xE2088215 | 0x00800000 | 0x00020000
            msg = b'NTLMSSP\0' + struct.pack('<IHHII', 2, len(nom), len(nom), 56, fl) + reto + b'\0' * 8
            msg += struct.pack('<HHI', len(info), len(info), 56 + len(nom)) + bytes([10, 0, 0, 0, 0, 0, 0, 15]) + nom + info
            ses['ret'] = msg
            r = der(0xa1, der(0x30, der(0xa0, der(0x0a, b'\x01')) + der(0xa1, der(0x06, OID_NTLM)) + der(0xa2, der(0x04, msg))))
            return MAS, struct.pack('<HHHH', 9, 0, 72, len(r)) + r, 0, sid
        if tok[8:12] != b'\x03\0\0\0': raise Fallo(LOGON)
        def campo(k):
            l, _, o = struct.unpack('<HHI', tok[k:k + 8]); return tok[o:o + l]
        lm, ntr, dom, usu, est, ekey = campo(12), campo(20), campo(28), campo(36), campo(44), campo(52)
        fl = struct.unpack('<I', tok[60:64])[0]
        usuario = usu.decode('utf-16-le'); dominio = dom.decode('utf-16-le')
        ses['usuario'] = usuario
        invitado = False; clave = None
        if not usuario and len(ntr) == 0:
            if not a.invitado: raise Fallo(LOGON)
            invitado = True; sflags = 2
        elif a.todos_invitados:
            invitado = True; sflags = 1
        elif usuario.lower() not in self.srv.usuarios:
            if not a.invitado: raise Fallo(LOGON)
            invitado = True; sflags = 1
        else:
            if len(ntr) < 48 or lm not in (b'\0' * 24,) and len(lm) != 24: raise Fallo(LOGON)
            if fl & 0x00080000 == 0 and False: pass
            h = md4(self.srv.usuarios[usuario.lower()].encode('utf-16-le'))
            owf = hmd5(h, (usuario.upper() + dominio).encode('utf-16-le'))
            prueba = hmd5(owf, ses['reto'], ntr[16:])
            if prueba != ntr[:16]:
                self.srv.apunta('ntlm: la respuesta NTLMv2 no vale (usuario %s)' % usuario)
                raise Fallo(LOGON)
            base = hmd5(owf, prueba)
            # (SM-19) el reto del cliente (8 octetos de su azar: [MS-NLMP] 2.2.2.7)
            self.srv.apunta('ntlm: reto del cliente %s' % ntr[32:40].hex())
            clave = rc4(base, ekey) if fl & 0x40000000 else base
            # el MIC, si viene (MsvAvFlags & 2)
            temp = ntr[16:]; i = 28; con_mic = False
            while i + 4 <= len(temp):
                t, l = struct.unpack('<HH', temp[i:i + 4])
                if t == 0: break
                if t == 6 and struct.unpack('<I', temp[i + 4:i + 8])[0] & 2: con_mic = True
                i += 4 + l
            if con_mic:
                t0 = tok[:72] + b'\0' * 16 + tok[88:]
                if hmd5(clave, ses['neg'], ses['ret'], t0) != tok[72:88]:
                    self.srv.apunta('ntlm: el MIC no vale'); raise Fallo(LOGON)
            if lm != b'\0' * 24: self.srv.apunta('ntlm: LMv2 con la hora del servidor (debía ir a cero)')
            # el mechListMIC del cliente ([MS-NLMP] 3.4.4.2 con ESS y KEY_EXCH)
            def mac(cliente, d):
                lado = b'client-to-server' if cliente else b'server-to-client'
                kf = hashlib.md5(clave + b'session key to ' + lado + b' signing key magic constant\0').digest()
                ks = hashlib.md5(clave + b'session key to ' + lado + b' sealing key magic constant\0').digest()
                c = hmd5(kf, b'\0\0\0\0', d)[:8]
                if fl & 0x40000000: c = rc4(ks, c)
                return b'\x01\0\0\0' + c + b'\0\0\0\0'
            if mic is not None and mic != mac(True, MECHS):
                self.srv.apunta('spnego: el mechListMIC del cliente no vale'); raise Fallo(LOGON)
            self.srv.apunta('ntlm: %s entra (mechListMIC %s, MIC %s)' % (usuario, 'sí' if mic else 'no', 'sí' if con_mic else 'no'))
            sflags = 0
        if a.cifra and (not clave or self.dialecto < 0x300 or not self.cifra):
            self.srv.apunta('se exige cifrado y esta sesión no puede cifrar (dialecto %x): denegada' % self.dialecto); raise Fallo(DENEG)
        ses['hecha'] = True; ses['invitado'] = invitado
        resp_extra = b''
        if clave:
            d = self.dialecto
            if d >= 0x311:
                ses['firma'] = kdf(clave, b'SMBSigningKey\0', ses['preauth'])
                ses['c2s'] = kdf(clave, b'SMBC2SCipherKey\0', ses['preauth'])
                ses['s2c'] = kdf(clave, b'SMBS2CCipherKey\0', ses['preauth'])
            elif d >= 0x300:
                ses['firma'] = kdf(clave, b'SMB2AESCMAC\0', b'SmbSign\0')
                ses['c2s'] = kdf(clave, b'SMB2AESCCM\0', b'ServerIn \0')
                ses['s2c'] = kdf(clave, b'SMB2AESCCM\0', b'ServerOut\0')
            else:
                ses['firma'] = clave
            if a.cifra: sflags |= 4; ses['cifrar_luego'] = True
            resp_extra = der(0xa3, der(0x04, mac(False, MECHS)))
        if a.cifra_deseada: sflags |= 4
        r = der(0xa1, der(0x30, der(0xa0, der(0x0a, b'\x00')) + resp_extra))
        if ses.pop('cifrar_luego', False): ses['cifrar'] = True
        return OK, struct.pack('<HHHH', 9, sflags, 72, len(r)) + r, 0, sid

    def ruta(self, raiz, nombre):
        nombre = nombre.replace('\\', '/').strip('/')
        partes = [p for p in nombre.split('/') if p]
        if any(p in ('.', '..') for p in partes): raise Fallo(0xC0000033)
        # sin distinguir mayúsculas, como Samba por omisión («case sensitive =
        # auto») y Windows: cada parte, la que ya haya con otra caja
        r = raiz
        for p in partes:
            c = os.path.join(r, p)
            if not os.path.exists(c) and os.path.isdir(r):
                for e in os.listdir(r):
                    if e.lower() == p.lower():
                        c = os.path.join(r, e); break
            r = c
        return r

    def atr(self, r):
        s = os.stat(r)
        at = 0x10 if os.path.isdir(r) else 0x20
        tam = 0 if os.path.isdir(r) else s.st_size
        return struct.pack('<QQQQQQII', ft(s.st_mtime), ft(s.st_atime), ft(s.st_mtime), ft(s.st_mtime), (tam + 4095) & ~4095, tam, at, 0)

    def crea(self, b, m, tipo, raiz):
        acc, atr, comp, disp, opc, noff, nlen = struct.unpack('<IIIIIHH', b[24:48])
        nombre = m[noff:noff + nlen].decode('utf-16-le')
        fid = os.urandom(16)
        if tipo == 2:
            if nombre.lower() != 'srvsvc': raise Fallo(NO_HAY)
            self.abiertos[fid] = {'ruta': '', 'tuberia': b''}
            return OK, struct.pack('<HBBIQQQQQQII', 89, 0, 0, 1, 0, 0, 0, 0, 4096, 0, 0x80, 0) + fid + b'\0' * 8
        if self.srv.a.nombres_malos and any(p in MALOS or 'MALO' in p for p in [nombre, nombre.split('\\')[-1]]):
            # (el cliente no tendría que pedir nunca uno de esos nombres)
            self.srv.apunta('nombre malo pedido: %r' % nombre)
            if 'DIR' in nombre and opc & 1:
                return OK, struct.pack('<HBBI', 89, 0, 0, 1) + self.atr(raiz)[:56] + self.pon_abierto({'ruta': raiz, 'w': False, 'lista': None}) + b'\0' * 8
            raise Fallo(NO_HAY)
        r = self.ruta(raiz, nombre)
        existe = os.path.exists(r)
        # (SM-20) lo que se llama «prohibido...» no deja escribir ni borrar: un permiso, no un nombre ambiguo
        if existe and os.path.basename(r).lower().startswith('prohibido') and acc & 0x00010002:
            self.srv.apunta('prohibido: acceso denegado'); raise Fallo(DENEG)
        if disp == 1 and not existe: raise Fallo(NO_HAY if os.path.isdir(os.path.dirname(r)) else SIN_CAMINO)
        if disp == 2 and existe: raise Fallo(YA)
        if not os.path.isdir(os.path.dirname(r) or '/'): raise Fallo(SIN_CAMINO)
        if opc & 1:
            if existe and not os.path.isdir(r): raise Fallo(NO_CARP)
            if not existe: os.mkdir(r)
        elif opc & 0x40 and existe and os.path.isdir(r): raise Fallo(ES_CARP)
        x = {'ruta': r, 'w': bool(acc & 0x2)}
        if not os.path.isdir(r):
            if acc & 0x2:
                modo = 'r+b' if existe and disp in (1, 3) else 'w+b'
                x['f'] = open(r, modo)
            else:
                if not existe: open(r, 'wb').close()
                x['f'] = open(r, 'rb')
        else:
            x['lista'] = None
        self.abiertos[fid] = x
        return OK, struct.pack('<HBBI', 89, 0, 0, 2 if not existe else 1) + self.atr(r)[:56] + fid + b'\0' * 8

    def pon_abierto(self, x):
        fid = os.urandom(16); self.abiertos[fid] = x; return fid

    def lista(self, b, m):
        clase, flags, idx = b[2], b[3], struct.unpack('<I', b[4:8])[0]
        x = self.fid(b[8:24]); cabe = struct.unpack('<I', b[28:32])[0]
        if 'lista' not in x: raise Fallo(NO_CARP)
        if clase != 1: raise Fallo(NO_SOP)
        if flags & 1 or x['lista'] is None:
            # (SM-21) el patrón ([MS-SMB2] 2.2.33): vale desde la primera lista del abierto
            # ([MS-FSA] 2.1.5.6.3, Open.QueryPattern); se casa como dice [MS-FSA] 2.1.4.4,
            # sin distinguir mayúsculas. --sin-patron: un servidor que no filtra
            poff, plen = struct.unpack('<HH', b[24:28])
            pat = m[poff:poff + plen].decode('utf-16-le') or '*'
            if self.srv.a.sin_patron: pat = '*'
            x['primera'] = True
            todos = sorted(os.listdir(x['ruta']))
            x['lista'] = [n for n in ['.', '..'] + todos if casa_fsa(n, pat)]
            self.srv.apunta('lista: patrón %s: %d de %d' % (pat, len(x['lista']), len(todos) + 2))
            # (SM-9) un servidor malo: en la carpeta que lleve «trampa.txt»,
            # entre las entradas de verdad, nombres que un disco no puede traer
            if self.srv.a.nombres_malos and os.path.exists(os.path.join(x['ruta'], 'trampa.txt')):
                x['lista'] = x['lista'][:3] + MALOS + x['lista'][3:]
                self.srv.apunta('lista con nombres malos: %d' % len(MALOS))
        out = b''; prev = -1; cuantas = 0
        while x['lista']:
            nom = x['lista'][0]
            r = os.path.join(x['ruta'], nom)
            u = nom.encode('utf-16-le')
            if nom in MALOS:
                s = os.stat(x['ruta']); at = 0x10 if 'DIR' in nom else 0x20; tam = 0 if at == 0x10 else 5
            else:
                s = os.stat(r)
                at = 0x10 if os.path.isdir(r) else 0x20
                tam = 0 if os.path.isdir(r) else s.st_size
            e = struct.pack('<IIQQQQQQII', 0, 0, ft(s.st_ctime), ft(s.st_atime), ft(s.st_mtime), ft(s.st_mtime), tam, (tam + 4095) & ~4095, at, len(u)) + u
            e += b'\0' * ((8 - len(e) % 8) % 8)
            if len(out) + len(e) > cabe: break
            if self.srv.a.lista_corta and cuantas >= self.srv.a.lista_corta: break
            cuantas += 1
            if prev >= 0: out = out[:prev] + struct.pack('<I', len(out) - prev) + out[prev + 4:]
            prev = len(out); out += e
            x['lista'].pop(0)
        # (si nada casa: la primera vez STATUS_NO_SUCH_FILE; luego, STATUS_NO_MORE_FILES)
        primera = x.get('primera'); x['primera'] = False
        if not out: raise Fallo(NO_ARCHIVO if primera else NO_MAS)
        return OK, struct.pack('<HHI', 9, 72, len(out)) + out

    def pon(self, b, m, raiz):
        tipo, clase, n, off = b[2], b[3], struct.unpack('<I', b[4:8])[0], struct.unpack('<H', b[8:10])[0]
        x = self.fid(b[16:32]); d = m[off:off + n]
        if clase == 13:
            x['borrar'] = bool(d[0])
            if x['borrar'] and os.path.isdir(x['ruta']) and os.listdir(x['ruta']): x['borrar'] = False; raise Fallo(NO_VACIA)
            return OK, struct.pack('<H', 2)
        if clase == 10:
            rep, l = d[0], struct.unpack('<I', d[16:20])[0]
            nuevo = self.ruta(raiz, d[20:20 + l].decode('utf-16-le'))
            if os.path.exists(nuevo) and not rep: raise Fallo(YA)
            os.rename(x['ruta'], nuevo); x['ruta'] = nuevo
            return OK, struct.pack('<H', 2)
        if clase == 20:
            x['f'].truncate(struct.unpack('<Q', d[:8])[0]); return OK, struct.pack('<H', 2)
        if clase == 4:
            mt = struct.unpack('<Q', d[16:24])[0]
            if mt not in (0, 0xFFFFFFFFFFFFFFFF):
                t = (mt - 116444736000000000) / 10000000; os.utime(x['ruta'], (t, t))
            return OK, struct.pack('<H', 2)
        raise Fallo(NO_SOP)

    def ioctl(self, b, m):
        ctl = struct.unpack('<I', b[4:8])[0]; fid = b[8:24]
        ioff, ilen = struct.unpack('<II', b[24:32]); ent = m[ioff:ioff + ilen]
        if ctl == 0x00140204:
            if self.srv.a.sin_validar: raise Fallo(NO_SOP)
            if self.srv.a.niega_validar: raise Fallo(DENEG)
            caps, guid, modo, nd = struct.unpack('<I16sHH', ent[:24])
            ds = [struct.unpack('<H', ent[24 + 2 * i:26 + 2 * i])[0] for i in range(nd)]
            if guid != self.cguid or modo != self.cmodo or caps != self.ccap or ds != self.cofrece:
                # [MS-SMB2] 3.3.5.15.12: se corta la conexión
                self.srv.apunta('validar: lo del cliente no cuadra'); raise EOFError
            out = struct.pack('<I16sHH', self.scaps, self.guid, self.smodo, self.dialecto)
            if self.srv.a.mal_validar: out = struct.pack('<I16sHH', self.scaps, self.guid, self.smodo, 0x302 if self.dialecto < 0x300 else 0x202)
            self.srv.apunta('validar: contestado (dialecto %x)' % self.dialecto)
            return OK, struct.pack('<HHI16sIIIIII', 49, 0, ctl, fid, 112, 0, 112, len(out), 0, 0) + out
        if ctl == 0x0011C017:
            x = self.fid(fid); r = self.rpc(ent)
            return OK, struct.pack('<HHI16sIIIIII', 49, 0, ctl, fid, 112, 0, 112, len(r), 0, 0) + r
        raise Fallo(NO_SOP)

    def rpc(self, d):
        # DCE/RPC orientado a conexión (C706 12.6): bind -> bind_ack; request -> response
        ver, verm, tipo, fl, rep, flen, alen, cid = struct.unpack('<BBBB4sHHI', d[:16])
        if tipo == 11:
            r = struct.pack('<HHI', 4280, 4280, 0x12345)
            sec = b'\\PIPE\\srvsvc\0'
            r += struct.pack('<H', len(sec)) + sec
            while (16 + len(r)) % 4: r += b'\0'
            r += struct.pack('<BBH', 1, 0, 0) + struct.pack('<HH', 0, 0) + bytes.fromhex('045d888aeb1cc9119fe808002b104860') + struct.pack('<I', 2)
            return struct.pack('<BBBB4sHHI', 5, 0, 12, 3, b'\x10\0\0\0', 16 + len(r), 0, cid) + r
        if tipo == 0:
            alloc, ctxid, opnum = struct.unpack('<IHH', d[16:24])
            if opnum != 15: return b''
            recs = [(k, 0, 'Recurso de pruebas') for k in sorted(self.srv.recursos)] + [('IPC$', 0x80000003, 'IPC remota')]
            st = srvsvc_lista(recs)
            r = struct.pack('<IHBB', len(st), 0, 0, 0) + st
            return struct.pack('<BBBB4sHHI', 5, 0, 2, 3, b'\x10\0\0\0', 16 + len(r), 0, cid) + r
        return b''

class Servidor:
    def __init__(self, a):
        self.a = a; self.cortado = False
        self.recursos = {}
        for r in a.recurso:
            k, v = r.split('=', 1); self.recursos[k.upper()] = v
        self.usuarios = {}
        for u in a.usuario:
            k, v = u.split(':', 1); self.usuarios[k.lower()] = v
        self.reg = open(os.path.join(a.control, 'registro'), 'a', buffering=1)
        self.cerrojo = threading.Lock()

    def apunta(self, t):
        with self.cerrojo: self.reg.write(t + '\n')

    def sirve(self):
        s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        s.bind((self.a.escucha, self.a.puerto)); s.listen(8)
        open(os.path.join(self.a.control, 'puerto'), 'w').write('%d\n' % s.getsockname()[1])
        while True:
            c, _ = s.accept()
            self.apunta('conexión nueva')
            threading.Thread(target=self.una, args=(c,), daemon=True).start()

    def una(self, c):
        try: Conexion(self, c).bucle()
        except (EOFError, ConnectionError, OSError): pass
        except Exception as e: self.apunta('el servidor falla: %r' % e)
        finally: c.close()

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('control')
    p.add_argument('--puerto', type=int, default=0)
    p.add_argument('--escucha', default='127.0.0.1')
    p.add_argument('--recurso', action='append', default=[])
    p.add_argument('--usuario', action='append', default=[])
    p.add_argument('--dialecto', type=lambda x: int(x, 16), default=0x311)
    p.add_argument('--exige-firma', action='store_true')
    p.add_argument('--cifra', action='store_true')
    p.add_argument('--cifra-recurso', action='store_true')
    p.add_argument('--cifra-deseada', action='store_true')
    p.add_argument('--invitado', action='store_true')
    p.add_argument('--todos-invitados', action='store_true')
    p.add_argument('--cifrado', default='gcm')
    p.add_argument('--corta', type=int, default=0)
    p.add_argument('--mal-firma', action='store_true')
    p.add_argument('--mal-validar', action='store_true')
    p.add_argument('--sin-validar', action='store_true')
    p.add_argument('--niega-validar', action='store_true')
    p.add_argument('--rebaja', type=lambda x: int(x, 16), default=0)
    p.add_argument('--solo-smb1', action='store_true')
    p.add_argument('--nombres-malos', action='store_true')
    p.add_argument('--sin-patron', action='store_true')        # (SM-21) no filtra las listas por el patrón: lo da todo
    p.add_argument('--lista-corta', type=int, default=0)       # (SM-21) como mucho tantas entradas en cada lista
    Servidor(p.parse_args()).sirve()
