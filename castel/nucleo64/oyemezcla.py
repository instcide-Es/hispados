#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/oyemezcla.py GRABACION.WAV
# Hispa-64, la mezcla del sonido (docs/64/HISPA-64.md, sección 28): mira en
# lo que ha grabado QEMU (-audiodev wav) las dos últimas ráfagas, las de
# MMEZCLA (programas/musl/mmezcla.c), como oye.py (ventanas de 3 ms; una
# ráfaga acaba con un cuarto de segundo de silencio):
#   la de la mezcla (2 s): el la de 440 Hz siempre; los 1000 Hz del hijo
#   (al 80 %) y el aviso del sistema (AVISO.WAV: 880 y 698 Hz) a la vez que
#   él; sin cortes;
#   la de la saturación (0,4 s): donde las dos cuadradas de 25.000
#   coinciden, 32.767 o -32.768; nunca lo que daría la vuelta (±15.536).
# Escribe una línea por cosa mirada y, al final, «bien» o «mal» (y sale con 0
# o 1). Las amplitudes, por el algoritmo de Goertzel (2|X|/N), en la escala
# de las muestras.
import math
import struct
import sys
import wave


def goertzel(x, hz, fs):
    n = len(x)
    if n == 0:
        return 0.0
    k = 2 * math.cos(2 * math.pi * hz / fs)
    s1 = s2 = 0.0
    for v in x:
        s0 = v + k * s1 - s2
        s2, s1 = s1, s0
    re = s1 - s2 * math.cos(2 * math.pi * hz / fs)
    im = s2 * math.sin(2 * math.pi * hz / fs)
    return 2 * math.hypot(re, im) / n


def principal():
    w = wave.open(sys.argv[1], 'rb')
    ch, fs, n = w.getnchannels(), w.getframerate(), w.getnframes()
    d = w.readframes(n)
    v = struct.unpack('<%dh' % (len(d) // 2), d)
    izq = v[0::ch]
    der = v[1::ch] if ch > 1 else izq
    ven = fs // 1000 * 3
    activa = []
    for i in range(0, len(izq) - ven, ven):
        activa.append(max(max(abs(x) for x in izq[i:i + ven]), max(abs(x) for x in der[i:i + ven])) > 200)
    rafagas, ini, ultima = [], None, None
    hueco = 250 // 3
    for k, a in enumerate(activa + [False] * (hueco + 1)):
        if a:
            if ini is None:
                ini = k
            ultima = k
        elif ini is not None and k - ultima > hueco:
            rafagas.append((ini, ultima + 1))
            ini = None
    bien = True

    def mira(c, texto):
        nonlocal bien
        print(('bien: ' if c else 'MAL: ') + texto)
        bien = bien and c

    mira(len(rafagas) >= 2, '%d ráfagas (las dos últimas, de MMEZCLA)' % len(rafagas))
    if len(rafagas) < 2:
        print('mal')
        return 1
    (a1, b1), (a2, b2) = rafagas[-2], rafagas[-1]
    # ---- la mezcla ----
    i0, i1 = a1 * ven, b1 * ven
    dura = (i1 - i0) * 1000 // fs
    cortes = sum(1 for k in range(a1, b1) if not activa[k])
    mira(1900 <= dura <= 2300, 'la mezcla dura %d ms (2 s)' % dura)
    mira(cortes == 0, 'la mezcla, sin cortes (%d ventanas de 3 ms en silencio)' % cortes)
    mono = [(izq[i] + der[i]) / 2 for i in range(i0, i1)]

    def trozo(desde, hasta):
        return mono[desde * fs // 1000:hasta * fs // 1000]

    def amp(desde, hasta, hz):
        return goertzel(trozo(desde, hasta), hz, fs)
    a440 = amp(100, 400, 440)
    a1000 = amp(100, 400, 1000)
    mira(8000 <= a440 <= 10000 and a1000 < 600, 'al principio, solo el la: 440 Hz a %.0f, 1000 Hz a %.0f' % (a440, a1000))
    # (el hijo empieza hacia los 0,55 s y acaba hacia los 1,55; el aviso, de 0,45 a 1,05)
    a440 = amp(700, 1000, 440)
    a1000 = amp(700, 1000, 1000)
    aviso = max(amp(450, 1050, 880), amp(450, 1050, 698))
    mira(8000 <= a440 <= 10000, 'con los tres, el la sigue igual: 440 Hz a %.0f' % a440)
    mira(6400 <= a1000 <= 8000, 'con los tres, el hijo al 80 %%: 1000 Hz a %.0f (7.200)' % a1000)
    mira(aviso > 1500, 'con los tres, el aviso del sistema (AVISO.WAV): %.0f' % aviso)
    a440 = amp(1700, 1900, 440)
    a1000 = amp(1700, 1900, 1000)
    mira(8000 <= a440 <= 10000 and a1000 < 600, 'al final, solo el la otra vez: 440 Hz a %.0f, 1000 Hz a %.0f' % (a440, a1000))
    # ---- la saturación ----
    i0, i1 = a2 * ven, b2 * ven
    dura = (i1 - i0) * 1000 // fs
    m = list(izq[i0:i1]) + list(der[i0:i1])
    tope = sum(1 for x in m if x >= 32700 or x <= -32700)
    vuelta = sum(1 for x in m if 12000 < abs(x) < 20000)
    mira(380 <= dura <= 480, 'la saturación dura %d ms (0,4 s)' % dura)
    mira(tope >= len(m) * 15 // 100, 'saturadas (32.767 o -32.768): %d de %d muestras' % (tope, len(m)))
    mira(vuelta <= len(m) // 100, 'sin dar la vuelta (entre 12.000 y 20.000): %d muestras' % vuelta)
    mira(max(m) <= 32767 and min(m) >= -32768, 'el pico: %d y %d' % (max(m), min(m)))
    print('bien' if bien else 'mal')
    return 0 if bien else 1


if __name__ == '__main__':
    sys.exit(principal())
