#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/teclas.py - para las pruebas de Hispa-64, etapa 6
# (pruebas.sh): escribe un texto en el teclado de QEMU (sendkey por el
# monitor), con el mapa español, como lo teclearía una persona: las
# mayúsculas con Mayús, AltGr para @ # | ~ [ ] { } \ €, los acentos con la
# tecla muerta (´ ` ¨ ^) y luego la vocal, la ñ y la ç en su sitio.
# Las teclas especiales, entre llaves: {intro} {retro} {supr} {izq} {der}
# {arriba} {abajo} {inicio} {fin} {tab} {esc} {ctrl-c} {ctrl-d} {ctrl-u}
# {bloqmayus} {bloqnum} {f1}... {pausa} (medio segundo sin teclas); [etapa 8] {ctrl-LETRA}, {alt-f4},
# {logo}, {ctrl-esc}; [etapa 10 i] {ctrl-mas}, {ctrl-menos}, {ctrl-0}. Va igual para el teclado PS/2
# y para uno USB (QEMU manda sendkey al teclado que haya).
# [etapa 11] {indicador}: espera a que el intérprete vuelva a dar su
# indicador (una línea más que empiece por «/...> » en la salida del puerto
# serie, --serie SALIDA) antes de seguir: como una persona, que no escribe
# la orden siguiente hasta ver acabada la de antes. Sin eso, lo tecleado
# mientras un programa aún escribía salía (con el eco de la terminal, como
# en Linux) en medio de su salida, a veces.
#   teclas.py [--serie SALIDA] MONITOR.sock TEXTO...    (los textos, seguidos)
#   teclas.py -n TEXTO...              dice las teclas, sin mandarlas
import re
import socket
import sys
import time

# las teclas de QEMU (por su sitio en el teclado de EE. UU.) de cada letra en el mapa español
SIMPLES = {' ': 'spc', '\n': 'ret', '\t': 'tab', '.': 'dot', ',': 'comma', '-': 'slash', "'": 'minus',
           '<': 'less', '+': 'bracket_right', 'ñ': 'semicolon', 'ç': 'backslash', 'º': 'grave_accent',
           '¡': 'equal'}
CON_MAYÚS = {'!': '1', '"': '2', '·': '3', '$': '4', '%': '5', '&': '6', '/': '7', '(': '8', ')': '9',
             '=': '0', '?': 'minus', '¿': 'equal', '*': 'bracket_right', ';': 'comma', ':': 'dot',
             '_': 'slash', '>': 'less', 'Ñ': 'semicolon', 'Ç': 'backslash', 'ª': 'grave_accent',
             }
CON_ALTGR = {'|': '1', '@': '2', '#': '3', '~': '4', '€': 'e', '¬': '6', '[': 'bracket_left',
             ']': 'bracket_right', '{': 'apostrophe', '}': 'backslash', '\\': 'grave_accent'}
# los acentos: la tecla muerta y la vocal
MUERTAS = {'´': 'apostrophe', '`': 'bracket_left', '¨': 'shift-apostrophe', '^': 'shift-bracket_left'}
ACENTOS = {'á': '´a', 'é': '´e', 'í': '´i', 'ó': '´o', 'ú': '´u', 'Á': '´A', 'É': '´E', 'Í': '´I',
           'Ó': '´O', 'Ú': '´U', 'à': '`a', 'è': '`e', 'ì': '`i', 'ò': '`o', 'ù': '`u', 'ü': '¨u',
           'Ü': '¨U', 'ï': '¨i', 'â': '^a', 'ê': '^e', 'î': '^i', 'ô': '^o', 'û': '^u'}
ESPECIALES = {'intro': 'ret', 'retro': 'backspace', 'supr': 'delete', 'izq': 'left', 'der': 'right',
              'arriba': 'up', 'abajo': 'down', 'inicio': 'home', 'fin': 'end', 'tab': 'tab', 'esc': 'esc',
              'ctrl-c': 'ctrl-c', 'ctrl-d': 'ctrl-d', 'ctrl-u': 'ctrl-u', 'bloqmayus': 'caps_lock',
              'bloqnum': 'num_lock', 'pausa': None, 'indicador': 'INDICADOR'}
for i in range(1, 13):
    ESPECIALES[f'f{i}'] = f'f{i}'
# [etapa 8] Control con cualquier letra ({ctrl-g}, {ctrl-s}...), Alt+F4, la tecla del logo
for c in 'abefghijklmnopqrstvwxyz':
    ESPECIALES[f'ctrl-{c}'] = f'ctrl-{c}'
ESPECIALES['alt-f4'] = 'alt-f4'
ESPECIALES['logo'] = 'meta_l'
ESPECIALES['ctrl-esc'] = 'ctrl-esc'
# [etapa 10 i] el zoom del Navegador: Ctrl con «+», «-» y «0» (en el mapa español, «+» y «-» van
# en las teclas de «]» y «/» del de EE. UU.); y las flechas del menú emergente
ESPECIALES['ctrl-mas'] = 'ctrl-bracket_right'
ESPECIALES['ctrl-menos'] = 'ctrl-slash'
ESPECIALES['ctrl-0'] = 'ctrl-0'
# [h64-terminal] los atajos del Terminal (Control y Mayús con una letra), Impr Pant
# (sola, con Alt y con Mayús) y las de mover por lo guardado
for c in 'abcdefghijklmnopqrstuvwxyz':
    ESPECIALES[f'ctrl-mayus-{c}'] = f'ctrl-shift-{c}'
ESPECIALES['impr'] = 'print'
ESPECIALES['alt-impr'] = 'alt-print'
ESPECIALES['mayus-impr'] = 'shift-print'
ESPECIALES['mayus-repag'] = 'shift-pgup'
ESPECIALES['mayus-avpag'] = 'shift-pgdn'
ESPECIALES['ctrl-tab'] = 'ctrl-tab'


def una(c):
    if c in MUERTAS:
        return [MUERTAS[c], 'spc']
    if c in ACENTOS:
        m, v = ACENTOS[c]
        return [MUERTAS[m]] + una(v)
    if 'a' <= c <= 'z' or '0' <= c <= '9':
        return [c]
    if 'A' <= c <= 'Z':
        return ['shift-' + c.lower()]
    if c in SIMPLES:
        return [SIMPLES[c]]
    if c in CON_MAYÚS:
        return ['shift-' + CON_MAYÚS[c]]
    if c in CON_ALTGR:
        return ['alt_r-' + CON_ALTGR[c]]
    raise SystemExit(f'teclas.py: no sé teclear «{c}»')


def teclas(texto):
    t = []
    i = 0
    while i < len(texto):
        if texto[i] == '{':
            j = texto.index('}', i)
            n = texto[i + 1:j]
            if n not in ESPECIALES:
                raise SystemExit(f'teclas.py: no sé qué tecla es «{{{n}}}»')
            t.append(ESPECIALES[n])
            i = j + 1
            continue
        t += una(texto[i])
        i += 1
    return t


INDICADOR = re.compile(rb'^/[^ \r\n]*> ', re.M)


def indicadores(serie):
    try:
        with open(serie, 'rb') as f:
            return len(INDICADOR.findall(f.read()))
    except OSError:
        return 0


def aviso(s, plazo=5.0):
    """Espera el aviso «(qemu) » del monitor de QEMU: lo escribe al conectarse
    alguien y después de hacer cada orden. Hay que esperarlo antes de escribir
    y antes de cerrar: si se cierra el socket nada más mandar la orden, QEMU
    la pierde a veces (1 de cada 12, sin carga: ve el cierre antes de haber
    leído lo que quedaba). Así se «perdía» el botón de encendido en las
    pruebas (docs/64/HISPA-64.md, sección 53). Falso si no llega en «plazo»
    (se sigue igual: como antes, con las esperas a ojo)."""
    fin = time.time() + plazo
    b = b''
    s.settimeout(0.2)
    try:
        while time.time() < fin:
            try:
                x = s.recv(65536)
            except socket.timeout:
                continue
            except OSError:
                return False
            if not x:
                return False
            b += x
            if b.rstrip().endswith(b'(qemu)'):
                return True
        return False
    finally:
        s.settimeout(5)


def manda(sock, lista, serie=None):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(sock)
    s.settimeout(5)
    con_aviso = aviso(s)
    if not con_aviso:
        time.sleep(0.3)
    visto = indicadores(serie) if serie else 0
    for k in lista:
        if k is None:
            time.sleep(0.5)
            continue
        if k == 'INDICADOR':
            if not serie:
                raise SystemExit('teclas.py: {indicador} sin --serie')
            visto += 1
            hasta = time.time() + 60
            while indicadores(serie) < visto and time.time() < hasta:
                time.sleep(0.05)
            continue
        s.sendall(f'sendkey {k} 30\n'.encode())
        # (la orden, hecha: su aviso; y lo que dura la tecla pulsada, como antes)
        if con_aviso:
            con_aviso = aviso(s)
        time.sleep(0.07)
    if not con_aviso:
        time.sleep(0.3)
    s.close()


if __name__ == '__main__':
    a = sys.argv[1:]
    serie = None
    if len(a) >= 2 and a[0] == '--serie':
        serie = a[1]
        a = a[2:]
    if len(a) < 2:
        raise SystemExit('uso: teclas.py [--serie SALIDA] MONITOR.sock TEXTO...  (o -n TEXTO...)')
    lista = teclas(''.join(a[1:]))
    if a[0] == '-n':
        print(' '.join('(pausa)' if k is None else k for k in lista if k != 'INDICADOR'))
    else:
        manda(a[0], lista, serie)
