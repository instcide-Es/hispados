#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# haz_apoyo.py - escribe compilador/apoyo.cas (el módulo Apoyo del compilador
# de Castel escrito en Castel) a partir de las rutinas de apoyo de ccastel.py
# (APOYO): así los dos compiladores llevan exactamente el mismo texto. Hay que
# volver a ejecutarlo si se toca APOYO en ccastel.py:
#     python3 -I compilador/haz_apoyo.py
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(AQUI))
import ccastel


def literal(texto):
    """El texto como literal de Castel: lo que no es ASCII, octeto a octeto (UTF-8)."""
    sal = ''
    for b in texto.encode('utf-8'):
        if b == 10:
            sal += '\\n'
        elif b in (34, 39, 92):
            sal += '\\' + chr(b)
        elif 32 <= b < 127:
            sal += chr(b)
        else:
            sal += '\\x%02X' % b
    return sal


# (CASTEL16-AIRE) Los textos de las rutinas (y el arranque de 32 bits) van en
# el módulo Apoyotx, que hay de dos maneras: compilador/apoyotx.cas, la del
# CASTEL de 16 bits, con los textos en su SEGMENTO DE CÓDIGO (bloques
# «ensamblador» con «db»: no gastan el segmento de datos, que comparte sitio
# con la pila) y texto_de(i), que copia el texto i a un búfer y lo da; y
# compilador/32/apoyotx.cas, la de CASTEL32, CASTELW y CASTEL64 (la buscan
# antes, como Medidas), con los textos de siempre. Apoyo da los nombres y, por
# su número, los textos (texto_de).
NUCLEO = dict(ccastel.APOYO32)
NUCLEO.update(ccastel.APOYO_NUCLEO)
HISPA32 = dict(ccastel.APOYO32)
HISPA32.update(ccastel.APOYO_HISPA32)
USUARIO = dict(ccastel.APOYO32)
USUARIO.update(ccastel.APOYO_USUARIO)
CLAVES = {'núcleo': 'NUCLEO', 'núcleo2': 'NUCLEO2', 'hispa32': 'HISPA32', 'hispa32_2': 'HISPA32_2',
          'hispa32_imp': 'HISPA32_IMP', 'usuario': 'USUARIO', 'usuario2': 'USUARIO2'}
# los textos, por su número: los de 16 bits, los del núcleo, los de hispa32,
# los del usuario y el arranque de 32 bits
TEXTOS = []
for tabla in (ccastel.APOYO, NUCLEO, HISPA32, USUARIO):
    TEXTOS += [txt.strip('\n') + '\n' for txt in tabla.values()]
B_NUCLEO = len(ccastel.APOYO)
B_HISPA32 = B_NUCLEO + len(NUCLEO)
B_USUARIO = B_HISPA32 + len(HISPA32)
B_ARRANQUE = B_USUARIO + len(USUARIO)
ARRANQUES = []
for nombre, txt in ccastel.ARRANQUE32.items():
    ARRANQUES.append((CLAVES[nombre], len(TEXTOS)))
    TEXTOS.append(txt.strip('\n') + '\n')
MAYOR = max(len(t.encode('utf-8')) for t in TEXTOS)

lineas = [
    "; =============================================================================",
    ";  apoyo.cas - las rutinas de apoyo en ensamblador que el compilador añade a",
    ";  los programas (solo las que se usan): escribir números y textos, y",
    ";  multiplicar, dividir y desplazar en 32 bits; y las de los programas de",
    ";  32 bits (modelo núcleo, hispa32 y usuario), con su arranque. NO editar a mano: lo escribe",
    ";  compilador/haz_apoyo.py con el texto de APOYO de ccastel.py, para que los",
    ";  dos compiladores pongan lo mismo, letra a letra. (CASTEL16-AIRE) Aquí, los",
    ";  nombres; los textos, en Apoyotx (apoyotx.cas: en el CASTEL de 16 bits, en",
    ";  su segmento de código; 32/apoyotx.cas: en 32 y 64 bits), por su número.",
    ";  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.",
    "; =============================================================================",
    "módulo Apoyo",
    "",
    "    importar Apoyotx",
    "",
    "    público constante N_APOYO = %d" % len(ccastel.APOYO),
    "",
]
for i, nombre in enumerate(ccastel.APOYO):
    lineas.append('    constante N_%d = "%s"' % (i, nombre))
lineas.append("    público constante N_APOYO_NÚCLEO = %d" % len(NUCLEO))
lineas.append("    público constante N_APOYO_HISPA32 = %d" % len(HISPA32))
lineas.append("    público constante N_APOYO_USUARIO = %d" % len(USUARIO))
for letra, tabla in (('N', NUCLEO), ('H', HISPA32), ('U', USUARIO)):
    for i, nombre in enumerate(tabla):
        lineas.append('    constante %sN_%d = "%s"' % (letra, i, nombre))
lineas.append("    ; el arranque de 32 bits (lo que va delante del programa, y la tabla de lo")
lineas.append("    ; que importa un programa hispa32): el número de su texto, para texto_apoyo()")
for clave, n in ARRANQUES:
    lineas.append('    público constante ARRANQUE_%s = %d' % (clave, n))
lineas += [
    "",
    "    variable nombres_n: arreglo [N_APOYO_NÚCLEO] de puntero a byte = (%s)" % ', '.join('NN_%d' % i for i in range(len(NUCLEO))),
    "    variable nombres_h: arreglo [N_APOYO_HISPA32] de puntero a byte = (%s)" % ', '.join('HN_%d' % i for i in range(len(HISPA32))),
    "    variable nombres_u: arreglo [N_APOYO_USUARIO] de puntero a byte = (%s)" % ', '.join('UN_%d' % i for i in range(len(USUARIO))),
    "",
    "    ; las de 32 bits: las del modelo núcleo (núcleo = cierto), las del usuario",
    "    ; (usuario = cierto) o las del hispa32",
    "    público función apoyo32_nombre(núcleo: bool, usuario: bool, i: nat16): puntero a byte",
    "        si núcleo entonces devolver nombres_n[i] fin",
    "        si usuario entonces devolver nombres_u[i] fin",
    "        devolver nombres_h[i]",
    "    fin",
    "",
    "    ; (su texto: lo da Apoyotx en un búfer, que vale hasta el siguiente)",
    "    público función apoyo32_texto(núcleo: bool, usuario: bool, i: nat16): puntero a byte",
    "        si núcleo entonces devolver texto_de(%d + i) fin" % B_NUCLEO,
    "        si usuario entonces devolver texto_de(%d + i) fin" % B_USUARIO,
    "        devolver texto_de(%d + i)" % B_HISPA32,
    "    fin",
    "",
    "    variable nombres: arreglo [N_APOYO] de puntero a byte = (%s)" % ', '.join('N_%d' % i for i in range(len(ccastel.APOYO))),
    "",
    "    ; el nombre de la rutina número i (desde 0)",
    "    público función apoyo_nombre(i: nat16): puntero a byte",
    "        devolver nombres[i]",
    "    fin",
    "",
    "    ; su texto: sus líneas, cada una acabada en un salto de línea (en un",
    "    ; búfer de Apoyotx, que vale hasta el siguiente)",
    "    público función apoyo_texto(i: nat16): puntero a byte",
    "        devolver texto_de(i)",
    "    fin",
    "",
    "    ; un texto de Apoyotx por su número (los ARRANQUE_...)",
    "    público función texto_apoyo(n: nat16): puntero a byte",
    "        devolver texto_de(n)",
    "    fin",
    "",
    "fin Apoyo.",
    "",
]
with open(os.path.join(AQUI, 'apoyo.cas'), 'w', encoding='utf-8') as f:
    f.write('\n'.join(lineas))

CAB = [
    "; =============================================================================",
    ";  apoyotx.cas - (CASTEL16-AIRE) los textos de las rutinas de apoyo y del",
    ";  arranque de 32 bits, por su número (Apoyo). NO editar a mano: lo escribe",
    ";  compilador/haz_apoyo.py con los textos de ccastel.py.",
]
# la de 16 bits: los textos en el segmento de código, con «db»
DIF = 'APTX_aqui'
únicos = []
for x in TEXTOS:
    if x not in únicos:
        únicos.append(x)
TABLA = ['        dw ' + ', '.join('APTX_%d-%s' % (únicos.index(x), DIF) for x in TEXTOS[i:i + 8]) for i in range(0, len(TEXTOS), 8)]
t16 = CAB + [
    ";  Esta es la del CASTEL de 16 bits: los textos van en el segmento de código",
    ";  de este módulo (modelo grande), no en el de datos, que comparte sus 64 K",
    ";  con la pila y va muy justo (CASTEL32.md, «riesgo conocido»). texto_de(i)",
    ";  copia el texto i (acabado en 0) a un búfer y lo da. Dónde está cada uno:",
    ";  una tabla (APTX_tabla) de lo que hay de APTX_aqui a cada texto, y CS:BX en",
    ";  APTX_aqui (un call y un pop), así no hace falta saber el número del segmento.",
    ";  La de 32 y 64 bits es compilador/32/apoyotx.cas.",
    ";  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.",
    "; =============================================================================",
    "módulo Apoyotx",
    "",
    "    público constante N_TEXTOS = %d" % len(TEXTOS),
    "    variable búfer: arreglo [%d] de byte       ; (el texto mayor, y su 0)" % (MAYOR + 1),
    "",
    "    ; (la tabla; en texto_de, sus cuentas con etiquetas van solo en un «mov di,»",
    "    ; y en «dw», que no tienen forma corta: NASM y ENSAMBLA ponen lo mismo)",
    "    ensamblador",
    "    APTX_tabla:",
] + TABLA + [
    "    fin",
    "",
    "    ; el texto número n, acabado en 0, en el búfer (vale hasta la siguiente vez)",
    "    público función texto_de(n: nat16): puntero a byte",
    "        variable p: puntero a byte",
    "        p := dirección(búfer[0])",
    "        ensamblador",
    "            call %s" % DIF,
    "        %s:" % DIF,
    "            pop bx",
    "            mov si, {n}",
    "            shl si, 1",
    "            add si, bx",
    "            mov di, APTX_tabla-%s" % DIF,
    "            add si, di",
    "            mov si, [cs:si]",
    "            add si, bx",
    "            mov di, {p}",
    "        .otro:",
    "            mov al, [cs:si]",
    "            mov [di], al",
    "            inc si",
    "            inc di",
    "            or al, al",
    "            jnz .otro",
    "        fin",
    "        devolver p",
    "    fin",
    "",
]


def piezas_db(datos, ancho=72):
    """los octetos en líneas «db»: lo imprimible entre comillas (así ocupa poco
    en la tabla de los textos del compilador, que guarda cada bloque
    «ensamblador» como un texto) y lo demás (y las comillas, «;», «{», «}»,
    la barra y «_») como números. El «_», porque los dos compiladores ponen en
    el programa las rutinas de apoyo cuyo nombre aparece en el ensamblador
    (palabra a palabra): partidos por él, «escribir_num» y los demás no se
    leen en los textos, y no se añaden a CASTEL.EXE sin hacer falta"""
    filas, fila, actual, n = [], [], '', 0
    def cierra_texto():
        nonlocal actual
        if actual:
            fila.append('"%s"' % actual)
            actual = ''
    for b in datos:
        if 32 <= b < 127 and chr(b) not in '"\'\\;{}_':
            actual += chr(b)
            n += 1
        else:
            cierra_texto()
            fila.append(str(b))
            n += len(str(b)) + 1
        if n >= ancho:
            cierra_texto()
            filas.append('        db ' + ', '.join(fila))
            fila, n = [], 0
    cierra_texto()
    if fila:
        filas.append('        db ' + ', '.join(fila))
    return filas


def bloques(s, etiqueta, datos, largo=5000):
    """los octetos en «db», en bloques «ensamblador» que no pasen de «largo»
    letras (CASTEL no admite un bloque de más de 6000)"""
    n = largo
    primero = True
    for l in piezas_db(datos):
        if n + len(l) + 1 > largo:
            if not primero:
                s.append('    fin')
            s.append('    ensamblador')
            if primero:
                s.append('    %s:' % etiqueta)
            primero = False
            n = 0
        s.append(l)
        n += len(l) + 1
    s.append('    fin')


# los textos (uno repetido va una sola vez)
for i, t in enumerate(únicos):
    bloques(t16, 'APTX_%d' % i, list(t.encode('utf-8')) + [0])
t16 += ["", "fin Apoyotx.", ""]
with open(os.path.join(AQUI, 'apoyotx.cas'), 'w', encoding='utf-8') as f:
    f.write('\n'.join(t16))

# la de 32 y 64 bits: los textos de siempre
t32 = CAB + [
    ";  Esta es la de CASTEL32, CASTELW y CASTEL64 (la buscan antes que la de",
    ";  compilador/, como Medidas): los textos, como siempre, en los datos. La del",
    ";  CASTEL de 16 bits es compilador/apoyotx.cas.",
    ";  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.",
    "; =============================================================================",
    "módulo Apoyotx",
    "",
    "    público constante N_TEXTOS = %d" % len(TEXTOS),
]
for i, t in enumerate(TEXTOS):
    t32.append('    constante X_%d = "%s"' % (i, literal(t)))
t32 += [
    "",
    "    variable textos: arreglo [N_TEXTOS] de puntero a byte = (%s)" % ', '.join('X_%d' % i for i in range(len(TEXTOS))),
    "",
    "    ; el texto número n",
    "    público función texto_de(n: nat16): puntero a byte",
    "        devolver textos[n]",
    "    fin",
    "",
    "fin Apoyotx.",
    "",
]
with open(os.path.join(AQUI, '32', 'apoyotx.cas'), 'w', encoding='utf-8') as f:
    f.write('\n'.join(t32))

# [CASTEL64] las de 64 bits van aparte, en compilador/32/apoyo64.cas (el módulo
# Apoyo64, que solo importa la parte de atrás de 64 bits de verdad,
# compilador/32/gen64.cas): el CASTEL de 16 bits no las lleva (CASTEL64.md)
LINUX64 = dict(ccastel.APOYO64)
LINUX64.update(ccastel.APOYO_LINUX64)
NUCLEO64 = dict(ccastel.APOYO64)
NUCLEO64.update(ccastel.APOYO_NUCLEO64)
l64 = [
    "; =============================================================================",
    ";  apoyo64.cas - [CASTEL64] las rutinas de apoyo de los programas de 64 bits",
    ";  (modelo linux64 y núcleo64, CASTEL64.md) y su arranque. NO editar a mano: lo",
    ";  escribe compilador/haz_apoyo.py con el texto de APOYO64, APOYO_LINUX64,",
    ";  APOYO_NUCLEO64 y ARRANQUE64 de ccastel.py, para que los dos compiladores",
    ";  pongan lo mismo, letra a letra.",
    ";  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.",
    "; =============================================================================",
    "módulo Apoyo64",
    "",
    "    público constante N_APOYO_LINUX64 = %d" % len(LINUX64),
    "    público constante N_APOYO_NÚCLEO64 = %d" % len(NUCLEO64),
]
for letra, tabla in (('L', LINUX64), ('N', NUCLEO64)):
    for i, (nombre, txt) in enumerate(tabla.items()):
        l64.append('    constante %sN_%d = "%s"' % (letra, i, nombre))
        l64.append('    constante %sT_%d = "%s"' % (letra, i, literal(txt.strip('\n') + '\n')))
for nombre, txt in ccastel.ARRANQUE64.items():
    clave = {'linux64': 'LINUX64', 'linux64_datos': 'LINUX64_DATOS', 'núcleo64': 'NUCLEO64',
             'núcleo64_datos': 'NUCLEO64_DATOS'}[nombre]
    l64.append('    público constante ARRANQUE_%s = "%s"' % (clave, literal(txt.strip('\n') + '\n')))
l64 += [
    "",
    "    variable nombres_l: arreglo [N_APOYO_LINUX64] de puntero a byte = (%s)" % ', '.join('LN_%d' % i for i in range(len(LINUX64))),
    "    variable textos_l: arreglo [N_APOYO_LINUX64] de puntero a byte = (%s)" % ', '.join('LT_%d' % i for i in range(len(LINUX64))),
    "    variable nombres_n: arreglo [N_APOYO_NÚCLEO64] de puntero a byte = (%s)" % ', '.join('NN_%d' % i for i in range(len(NUCLEO64))),
    "    variable textos_n: arreglo [N_APOYO_NÚCLEO64] de puntero a byte = (%s)" % ', '.join('NT_%d' % i for i in range(len(NUCLEO64))),
    "",
    "    ; las de linux64 (linux = cierto) o las de núcleo64",
    "    público función apoyo64_nombre(linux: bool, i: nat16): puntero a byte",
    "        si linux entonces devolver nombres_l[i] fin",
    "        devolver nombres_n[i]",
    "    fin",
    "",
    "    público función apoyo64_texto(linux: bool, i: nat16): puntero a byte",
    "        si linux entonces devolver textos_l[i] fin",
    "        devolver textos_n[i]",
    "    fin",
    "",
    "fin Apoyo64.",
    "",
]
with open(os.path.join(AQUI, '32', 'apoyo64.cas'), 'w', encoding='utf-8') as f:
    f.write('\n'.join(l64))
