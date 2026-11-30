#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/oyejuegos.py GRABACION.WAV [HZ] [AMPLITUD]
# Hispa-64, los juegos (docs/64/HISPA-64.md, «Los juegos»): mira en lo que ha
# grabado QEMU (-audiodev wav) el la de MSDL (440 Hz, 6.000 de amplitud, por
# SDL y /dev/dsp) mientras dura: desde que empieza a sonar hasta que acaba
# (el primer silencio de más de 1,5 s: MJUEGOS los deja entre programa y programa),
# sin el primer segundo ni el último (arrancar y cerrar), en ventanas de 5 ms, cuántas se quedan casi en silencio (menos de la
# cuarta parte de lo que debe: un corte, la tarjeta sin datos) y el corte
# más largo. Escribe «sonando N s; cortes: K (el más largo, M ms)» y sale
# con 0 si no hay cortes, 1 si los hay.
import math
import struct
import sys
import wave


def principal():
    w = wave.open(sys.argv[1], 'rb')
    hz = float(sys.argv[2]) if len(sys.argv) > 2 else 440.0
    amp = float(sys.argv[3]) if len(sys.argv) > 3 else 6000.0
    ch, fs, n = w.getnchannels(), w.getframerate(), w.getnframes()
    d = w.readframes(n)
    v = struct.unpack('<%dh' % (len(d) // 2), d)
    if ch == 2:
        v = v[0::2]
    ven = max(1, fs // 200)                    # 5 ms
    rms = []
    for i in range(0, len(v) - ven, ven):
        s = sum(x * x for x in v[i:i + ven])
        rms.append(math.sqrt(s / ven))
    # (lo que debe dar un seno de esa amplitud: amp / raíz de 2)
    debe = amp / math.sqrt(2)
    suena = [r > debe / 4 for r in rms]
    if True not in suena:
        print('no suena nada')
        return 1
    a = suena.index(True)
    # (hasta el primer silencio de más de 1,5 s: lo que viene después es de otro programa)
    b = a
    callado = 0
    for i in range(a, len(suena)):
        if suena[i]:
            b = i
            callado = 0
        else:
            callado += 1
            if callado > 300:
                break
    # (sin el primer segundo ni el último: lo de arrancar y cerrar el sonido)
    cortes, largo, mas_largo = 0, 0, 0
    for i in range(a + 200, b + 1 - 200):
        if not suena[i]:
            largo += 1
            if largo == 1:
                cortes += 1
            mas_largo = max(mas_largo, largo)
        else:
            largo = 0
    print('sonando %.1f s (%.0f Hz); cortes: %d (el más largo, %d ms)' % ((b - a + 1) * 5 / 1000, hz, cortes, mas_largo * 5))
    return 0 if cortes == 0 else 1


sys.exit(principal())
