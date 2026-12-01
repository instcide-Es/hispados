#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/accesorios/haznombres.py DEJAVU.TTF SALIDA.c
# Lo que sabe el Mapa de caracteres de Hispa-64 (caracteres.c) de cada
# letra que dibuja la DejaVu Sans entera (las de su tabla cmap): su nombre en
# español (las letras con sus signos, la puntuación, el griego, el cirílico,
# los símbolos de uso: hecho aquí, como hazcaract.py de Hispa-Pentium) y el
# de Unicode (en inglés, de unicodedata: también se busca por él), y los
# bloques de Unicode con su nombre en español. Sin nada de fuera: la cmap se
# lee a mano (los formatos 4 y 12).
import struct
import sys
import unicodedata

NOMBRES = {
    ' ': 'espacio', '!': 'cierra exclamación', '"': 'comillas', '#': 'almohadilla',
    '$': 'dólar', '%': 'por ciento', '&': 'et (y)', "'": 'apóstrofo',
    '(': 'abre paréntesis', ')': 'cierra paréntesis', '*': 'asterisco', '+': 'más',
    ',': 'coma', '-': 'guion (menos)', '.': 'punto', '/': 'barra',
    ':': 'dos puntos', ';': 'punto y coma', '<': 'menor que', '=': 'igual',
    '>': 'mayor que', '?': 'cierra interrogación', '@': 'arroba', '[': 'abre corchete',
    '\\': 'barra invertida', ']': 'cierra corchete', '^': 'circunflejo', '_': 'guion bajo',
    '`': 'acento grave', '{': 'abre llave', '|': 'barra vertical', '}': 'cierra llave',
    '~': 'virgulilla', 'ª': 'ordinal femenino', 'º': 'ordinal masculino',
    '¿': 'abre interrogación', '¡': 'abre exclamación',
    '«': 'comillas latinas (abre)', '»': 'comillas latinas (cierra)',
    '“': 'comillas inglesas (abre)', '”': 'comillas inglesas (cierra)',
    '‘': 'comilla simple (abre)', '’': 'comilla simple (cierra)',
    '‹': 'comilla latina simple (abre)', '›': 'comilla latina simple (cierra)',
    'ß': 'ese doble alemana', 'Œ': 'OE ligadas (mayúscula)', 'œ': 'oe ligadas (minúscula)',
    'Æ': 'AE ligadas (mayúscula)', 'æ': 'ae ligadas (minúscula)',
    'µ': 'micro', '©': 'derechos de autor (copyright)', '®': 'marca registrada', '™': 'marca (trade mark)',
    '±': 'más o menos', '€': 'euro', '£': 'libra', '¥': 'yen', '¢': 'centavo', '¤': 'moneda',
    '…': 'puntos suspensivos', '÷': 'dividido entre', '×': 'por (multiplicar)',
    '°': 'grado', '·': 'punto medio', '•': 'viñeta (punto gordo)', '§': 'párrafo (sección)', '¶': 'calderón (fin de párrafo)',
    '†': 'cruz (obelisco)', '‡': 'cruz doble', '‰': 'por mil', '′': 'prima (minutos, pies)', '″': 'doble prima (segundos, pulgadas)',
    '–': 'raya corta (semirraya)', '—': 'raya', '−': 'menos (el signo)', '¬': 'no (negación)', '¦': 'barra vertical partida',
    '¨': 'diéresis', '´': 'acento agudo', '¸': 'cedilla', '¯': 'macrón', ' ': 'espacio duro (sin salto)',
    '­': 'guion blando', '¹': 'uno volado', '²': 'dos volado (al cuadrado)', '³': 'tres volado (al cubo)',
    '¼': 'un cuarto', '½': 'un medio', '¾': 'tres cuartos', '√': 'raíz cuadrada', '∞': 'infinito',
    '≈': 'aproximadamente igual', '≠': 'distinto de', '≤': 'menor o igual', '≥': 'mayor o igual', '≡': 'idéntico a',
    '∑': 'sumatorio', '∏': 'productorio', '∫': 'integral', '∂': 'derivada parcial', '∆': 'incremento',
    '∈': 'pertenece a', '∉': 'no pertenece a', '∩': 'intersección', '∪': 'unión', '⊂': 'incluido en',
    '∀': 'para todo', '∃': 'existe', '∅': 'conjunto vacío', '∧': 'y lógico', '∨': 'o lógico', '∴': 'por tanto',
    '←': 'flecha a la izquierda', '→': 'flecha a la derecha', '↑': 'flecha arriba', '↓': 'flecha abajo',
    '↔': 'flecha doble horizontal', '↕': 'flecha doble vertical', '⇐': 'flecha doble a la izquierda', '⇒': 'implica (flecha doble a la derecha)',
    '⇔': 'si y solo si', '✓': 'marca de visto', '✔': 'marca de visto gruesa', '✗': 'aspa', '✘': 'aspa gruesa',
    '★': 'estrella negra', '☆': 'estrella blanca', '♥': 'corazón', '♦': 'diamante', '♣': 'trébol', '♠': 'pica',
    '☺': 'cara sonriente', '☻': 'cara sonriente negra', '☹': 'cara triste', '☀': 'sol', '☁': 'nube', '☂': 'paraguas',
    '☃': 'muñeco de nieve', '☎': 'teléfono', '☕': 'bebida caliente (café)', '♪': 'nota musical', '♫': 'notas musicales',
    '☐': 'casilla', '☑': 'casilla marcada', '☒': 'casilla con aspa', '⌫': 'borrar a la izquierda', '⌘': 'tecla de orden',
    '☰': 'menú (tres rayas)', '♀': 'femenino', '♂': 'masculino', '☮': 'paz', '☯': 'yin y yang', '⚠': 'atención (aviso)',
    '⚡': 'alta tensión (rayo)', '♻': 'reciclaje', '⌚': 'reloj', '⌛': 'reloj de arena', '✉': 'sobre (correo)', '✂': 'tijeras',
    '✈': 'avión', '☘': 'trébol (planta)', '❤': 'corazón negro', '■': 'cuadrado negro', '□': 'cuadrado blanco',
    '●': 'círculo negro', '○': 'círculo blanco', '▲': 'triángulo negro arriba', '▼': 'triángulo negro abajo',
    '◆': 'rombo negro', '◇': 'rombo blanco', '‰': 'por mil', 'ℓ': 'litro (ele cursiva)', '№': 'número', '℃': 'grado Celsius',
    '℉': 'grado Fahrenheit', 'Ω': 'omega mayúscula (griega)', 'ƒ': 'florín (efe con gancho)', '₿': 'bitcóin',
    '₤': 'lira', '₹': 'rupia', '₽': 'rublo', '₩': 'won', '₪': 'nuevo séquel', '₺': 'lira turca', '฿': 'bat',
}
SIGNOS = {'́': 'con tilde', '̀': 'con acento grave', '̂': 'con circunflejo', '̈': 'con diéresis',
          '̃': 'con virgulilla', '̧': 'con cedilla', '̊': 'con anillo', '̌': 'con carón',
          '̄': 'con macrón', '̆': 'con breve', '̨': 'con ogonek', '̇': 'con punto encima',
          '̋': 'con doble tilde', '̣': 'con punto debajo', '̱': 'con raya debajo'}
CIFRAS = ['cero', 'uno', 'dos', 'tres', 'cuatro', 'cinco', 'seis', 'siete', 'ocho', 'nueve']
GRIEGO = {'ALPHA': 'alfa', 'BETA': 'beta', 'GAMMA': 'gamma', 'DELTA': 'delta', 'EPSILON': 'épsilon', 'ZETA': 'dseta',
          'ETA': 'eta', 'THETA': 'zeta (theta)', 'IOTA': 'iota', 'KAPPA': 'kappa', 'LAMDA': 'lambda', 'MU': 'mi', 'NU': 'ni',
          'XI': 'xi', 'OMICRON': 'ómicron', 'PI': 'pi', 'RHO': 'ro', 'SIGMA': 'sigma', 'FINAL SIGMA': 'sigma final',
          'TAU': 'tau', 'UPSILON': 'ípsilon', 'PHI': 'fi', 'CHI': 'ji', 'PSI': 'psi', 'OMEGA': 'omega'}
# los bloques de Unicode (los que tiene la DejaVu Sans), con su nombre en español
BLOQUES = [
    (0x0020, 0x007F, 'Latín básico'), (0x00A0, 0x00FF, 'Latín-1 (acentos)'),
    (0x0100, 0x017F, 'Latín ampliado A'), (0x0180, 0x024F, 'Latín ampliado B'), (0x0250, 0x02AF, 'Alfabeto fonético (AFI)'),
    (0x02B0, 0x02FF, 'Modificadores'), (0x0300, 0x036F, 'Signos que se combinan'), (0x0370, 0x03FF, 'Griego'),
    (0x0400, 0x052F, 'Cirílico'), (0x0530, 0x058F, 'Armenio'), (0x0590, 0x05FF, 'Hebreo'), (0x0600, 0x06FF, 'Árabe'),
    (0x07C0, 0x07FF, 'N\'Ko'), (0x0E00, 0x0E7F, 'Tailandés'), (0x10A0, 0x10FF, 'Georgiano'), (0x1400, 0x167F, 'Silabario canadiense'),
    (0x1D00, 0x1DBF, 'Fonética ampliada'), (0x1E00, 0x1EFF, 'Latín ampliado adicional'), (0x1F00, 0x1FFF, 'Griego ampliado'),
    (0x2000, 0x206F, 'Puntuación'), (0x2070, 0x209F, 'Volados y bajados'), (0x20A0, 0x20CF, 'Monedas'),
    (0x20D0, 0x20FF, 'Signos que se combinan con símbolos'), (0x2100, 0x214F, 'Letras-símbolo'), (0x2150, 0x218F, 'Números (fracciones, romanos)'),
    (0x2190, 0x21FF, 'Flechas'), (0x2200, 0x22FF, 'Matemáticas'), (0x2300, 0x23FF, 'Técnicos'), (0x2400, 0x243F, 'Imágenes de control'),
    (0x2460, 0x24FF, 'Números y letras en círculo'), (0x2500, 0x257F, 'Cuadros (líneas)'), (0x2580, 0x259F, 'Bloques'),
    (0x25A0, 0x25FF, 'Figuras geométricas'), (0x2600, 0x26FF, 'Símbolos variados (y emoji sencillos)'), (0x2700, 0x27BF, 'Adornos (dingbats)'),
    (0x27C0, 0x27EF, 'Matemáticas variadas A'), (0x27F0, 0x27FF, 'Flechas B'), (0x2800, 0x28FF, 'Braille'),
    (0x2900, 0x297F, 'Flechas C'), (0x2980, 0x29FF, 'Matemáticas variadas B'), (0x2A00, 0x2AFF, 'Operadores matemáticos'),
    (0x2B00, 0x2BFF, 'Símbolos y flechas variados'), (0x2C60, 0x2C7F, 'Latín ampliado C'), (0x2C80, 0x2CFF, 'Copto'),
    (0x2D00, 0x2D2F, 'Georgiano suplementario'), (0x2D30, 0x2D7F, 'Tifinag'), (0x2E00, 0x2E7F, 'Puntuación suplementaria'),
    (0xA640, 0xA69F, 'Cirílico ampliado B'), (0xA700, 0xA71F, 'Tonos'), (0xA720, 0xA7FF, 'Latín ampliado D'),
    (0xFB00, 0xFB4F, 'Ligaduras'), (0xFE00, 0xFE0F, 'Selectores de variante'), (0xFE20, 0xFE2F, 'Medios signos'),
    (0xFFF0, 0xFFFF, 'Especiales'), (0x1D400, 0x1D7FF, 'Letras matemáticas'), (0x1F000, 0x1F0FF, 'Fichas y naipes'),
    (0x1F600, 0x1F64F, 'Emoji (caras)'), (0x1F300, 0x1F5FF, 'Pictogramas variados'),
]


def cmap(path):
    b = open(path, 'rb').read()
    n = struct.unpack('>H', b[4:6])[0]
    tabs = {}
    for i in range(n):
        tag, _, off, ln = struct.unpack('>4sIII', b[12 + 16 * i:28 + 16 * i])
        tabs[tag] = (off, ln)
    off = tabs[b'cmap'][0]
    nt = struct.unpack('>H', b[off + 2:off + 4])[0]
    best = None
    for i in range(nt):
        pid, eid, so = struct.unpack('>HHI', b[off + 4 + 8 * i:off + 12 + 8 * i])
        f = struct.unpack('>H', b[off + so:off + so + 2])[0]
        if f == 12:
            best = (off + so, 12)
        elif f == 4 and best is None:
            best = (off + so, 4)
    o, f = best
    s = set()
    if f == 12:
        ng = struct.unpack('>I', b[o + 12:o + 16])[0]
        for i in range(ng):
            a, z, _ = struct.unpack('>III', b[o + 16 + 12 * i:o + 28 + 12 * i])
            s.update(range(a, z + 1))
    else:
        sc = struct.unpack('>H', b[o + 6:o + 8])[0] // 2
        ends = struct.unpack('>%dH' % sc, b[o + 14:o + 14 + 2 * sc])
        st = struct.unpack('>%dH' % sc, b[o + 16 + 2 * sc:o + 16 + 4 * sc])
        for a, z in zip(st, ends):
            if a != 0xFFFF:
                s.update(range(a, z + 1))
    return s


def nombre(ch):
    if ch in NOMBRES:
        return NOMBRES[ch]
    if ch.isdigit() and ch.isascii():
        return 'cifra %s (%s)' % (ch, CIFRAS[int(ch)])
    try:
        un = unicodedata.name(ch)
    except ValueError:
        return ''
    d = unicodedata.normalize('NFD', ch)
    base = d[0]
    if base.isalpha() and base.isascii():
        caja = 'mayúscula' if base.isupper() else 'minúscula'
        if ch == 'ñ' or ch == 'Ñ':
            return 'eñe %s' % caja
        if len(d) > 1:
            signos = ' y '.join(SIGNOS[x][4:] for x in d[1:] if x in SIGNOS)
            if signos:
                return '%s con %s (%s)' % (base, signos, caja)
        return '%s %s' % (base, caja)
    if un.startswith('GREEK '):
        for k in sorted(GRIEGO, key=len, reverse=True):
            if un.endswith(' LETTER ' + k):
                caja = 'mayúscula' if 'CAPITAL' in un else 'minúscula'
                extra = ' con signos' if 'WITH' in un else ''
                return '%s %s (griega)%s' % (GRIEGO[k], caja, extra)
    if un.startswith('CYRILLIC ') and ' LETTER ' in un:
        caja = 'mayúscula' if 'CAPITAL' in un else 'minúscula'
        return '%s %s (cirílica)' % (un.split(' LETTER ')[1].lower(), caja)
    if un.startswith('SUPERSCRIPT '):
        return 'volado: ' + un[12:].lower()
    if un.startswith('SUBSCRIPT '):
        return 'bajado: ' + un[10:].lower()
    if un.startswith('BOX DRAWINGS '):
        return 'línea de cuadro'
    if un.startswith('BRAILLE PATTERN DOTS-'):
        return 'braille, puntos ' + un[21:]
    if un.startswith('ROMAN NUMERAL '):
        return 'número romano'
    if un.startswith('CIRCLED DIGIT ') or un.startswith('CIRCLED NUMBER '):
        return 'número en círculo'
    return ''


def c_texto(s):
    return '"' + ''.join('\\%03o' % b if b < 32 or b > 126 or b in (34, 92) else chr(b) for b in s.encode('utf-8')) + '"'


def main():
    tiene = cmap(sys.argv[1])
    cps = sorted(c for c in tiene if c >= 0x20 and not (0x7F <= c < 0xA0) and unicodedata.category(chr(c)) not in ('Cc', 'Cs', 'Co'))
    with open(sys.argv[2], 'w') as f:
        f.write('/* hecho por nucleo64/programas/accesorios/haznombres.py con la DejaVu Sans\n')
        f.write(' * entera: %d letras (nombres de Unicode %s) */\n' % (len(cps), unicodedata.unidata_version))
        f.write('#include "caracteres.h"\n')
        f.write('const unsigned car_n = %d;\n' % len(cps))
        f.write('const car_t car_tabla[] = {\n')
        for c in cps:
            ch = chr(c)
            try:
                un = unicodedata.name(ch).lower()
            except ValueError:
                un = ''
            f.write('\t{ 0x%X, %s, %s },\n' % (c, c_texto(nombre(ch)), c_texto(un)))
        f.write('};\n')
        f.write('const unsigned car_n_bloques = %d;\n' % len(BLOQUES))
        f.write('const car_bloque car_bloques[] = {\n')
        for a, z, n in BLOQUES:
            f.write('\t{ 0x%X, 0x%X, %s },\n' % (a, z, c_texto(n)))
        f.write('};\n')


main()
