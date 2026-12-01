#!/usr/bin/env python3
# Hispa-DOS - mide los tonos de lo grabado (el .WAV de «-audiodev wav» de
# QEMU): en trozos de un cuarto de segundo, la frecuencia de cada canal
# (por los pasos por cero, que en un seno puro es exacta) y su fuerza.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Uso: mide_tono.py GRABADO.WAV [440:660 523:784 ...]
#   Sin tonos: escribe los tramos (desde, hasta, Hz izquierdo, Hz derecho).
#   Con tonos (izq:der, en el orden en que tienen que sonar): dice «BIEN» si
#   cada pareja suena al menos un segundo, en ese orden, sin cambiar los
#   canales (±2 %), y sale con 0; si no, «MAL» y 1.
import struct
import sys
import wave


def tramos(ruta):
    w = wave.open(ruta, 'rb')
    hz = w.getframerate()
    canales = w.getnchannels()
    ancho = w.getsampwidth()
    datos = w.readframes(w.getnframes())
    if ancho != 2:
        sys.exit('mide_tono: solo WAV de 16 bits')
    n = len(datos) // (2 * canales)
    m = struct.unpack('<%dh' % (n * canales), datos[:n * 2 * canales])
    paso = hz // 4
    out = []
    for i in range(0, n - paso, paso):
        f = []
        for c in range(min(canales, 2)):
            x = m[i * canales + c:(i + paso) * canales:canales]
            fuerza = (sum(v * v for v in x) / len(x)) ** 0.5
            cruces = sum(1 for a, b in zip(x, x[1:]) if (a < 0) != (b < 0))
            f.append((cruces * hz / 2 / len(x), fuerza))
        if len(f) == 1:
            f.append(f[0])
        out.append((i / hz, (i + paso) / hz, f[0], f[1]))
    return out


def main():
    t = tramos(sys.argv[1])
    if len(sys.argv) == 2:
        for a, b, (fi, ui), (fd, ud) in t:
            print('%6.2f-%6.2f  %7.1f Hz (%5.0f)  %7.1f Hz (%5.0f)' % (a, b, fi, ui, fd, ud))
        return
    quiero = [tuple(float(x) for x in p.split(':')) for p in sys.argv[2:]]
    k = 0
    seguidos = 0
    visto = []
    for a, b, (fi, ui), (fd, ud) in t:
        if k >= len(quiero):
            break
        qi, qd = quiero[k]
        if ui > 500 and ud > 500 and abs(fi - qi) < qi * 0.02 and abs(fd - qd) < qd * 0.02:
            seguidos += 1
            if seguidos == 4:
                visto.append('%g|%g desde %.2f s' % (qi, qd, a - 0.75))
                k += 1
                seguidos = 0
        else:
            seguidos = 0
    if k == len(quiero):
        print('BIEN: ' + ', '.join(visto))
        return
    print('MAL: solo %s; faltan %s' % (', '.join(visto) or 'nada', ' '.join('%g:%g' % q for q in quiero[k:])))
    sys.exit(1)


if __name__ == '__main__':
    main()
