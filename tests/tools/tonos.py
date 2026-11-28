#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tonos.py GRABADO.WAV HZ1 HZ2 ... - ¿suenan esos tonos, en ese orden? Mide
# la frecuencia de cada trozo de 50 ms del canal izquierdo (por los pasos por
# cero, con interpolación: los tonos de las pruebas son senos puros), junta
# los trozos seguidos con la misma (±3 %) en tramos de 300 ms o más y mira
# que los pedidos salgan en ese orden (sin otros entre medias). Dice los
# tramos; sale con 0 si están.
import struct, sys, wave


def tramos(ruta):
    w = wave.open(ruta, 'rb')
    ch, sw, hz, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
    raw = w.readframes(n)
    if sw != 2:
        sys.exit('tonos.py: solo 16 bits')
    s = struct.unpack('<%dh' % (len(raw) // 2), raw)[::ch]
    paso = hz // 20
    fr = []
    for i in range(0, len(s) - paso, paso):
        t = s[i:i + paso]
        if max(abs(x) for x in t) < 800:
            fr.append(0)
            continue
        cruces = []
        for k in range(1, len(t)):
            if t[k - 1] < 0 <= t[k]:
                cruces.append(k - 1 + (-t[k - 1]) / (t[k] - t[k - 1]))
        if len(cruces) < 3:
            fr.append(0)
            continue
        fr.append(hz * (len(cruces) - 1) / (cruces[-1] - cruces[0]))
    out = []
    i = 0
    while i < len(fr):
        j = i
        while j + 1 < len(fr) and fr[i] and fr[j + 1] and abs(fr[j + 1] - fr[i]) < fr[i] * 0.03:
            j += 1
        if fr[i] and j - i + 1 >= 6:
            f = sum(fr[i:j + 1]) / (j - i + 1)
            if out and abs(out[-1][0] - f) < f * 0.03:
                out[-1] = (out[-1][0], out[-1][1] + (j - i + 1) * 50)
            else:
                out.append((f, (j - i + 1) * 50))
        i = j + 1
    return out


def main():
    t = tramos(sys.argv[1])
    pedidos = [float(x) for x in sys.argv[2:]]
    print('tramos: ' + ', '.join('%.0f Hz %d ms' % x for x in t))
    vistos = [f for f, ms in t]
    k = 0
    for f in vistos:
        if k < len(pedidos) and abs(f - pedidos[k]) < pedidos[k] * 0.03:
            k += 1
        elif k and abs(f - pedidos[k - 1]) < pedidos[k - 1] * 0.03:
            continue
        elif k:
            break
    sys.exit(0 if k == len(pedidos) else 1)


main()
