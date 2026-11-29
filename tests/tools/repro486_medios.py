#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# repro486_medios.py CARPETA - lo que toca la prueba del Reproductor de
# Hispa-486 (tests/run_reproductor486_tests.sh), todo hecho aquí (tonos: nada
# de música de nadie):
#   TONO440.WAV   4 s de un la (440 Hz), estéreo de 16 bits a 44,1 kHz
#   TONO660.MP3   4 s de un mi (660 Hz), MP3 de 128 kb/s (lo codifica el ffmpeg
#                 del anfitrión, solo como herramienta)
#   LARGO.MP3     30 s de un acorde (para medir lo que cuesta decodificar)
#   LISTA.M3U     la lista tal como la escribe el Reproductor de Hispa-Pentium
#                 (lista_guarda: #EXTM3U, #EXTINF, rutas relativas a la
#                 carpeta de la lista con «\», en UTF-8, renglones con CR LF),
#                 con un nombre con eñe (MAÑANA.WAV: en el disco, en la
#                 página 437) para ver que se traduce igual
#   MANANA.WAV    (la del nombre con eñe, que la prueba copia como MAÑANA.WAV:
#                 un do de 523 Hz, 2 s)
#   CD.BIN        una imagen de CD de música en crudo (2352 por sector) con
#                 tres pistas de tonos (330, 550 y 880 Hz, 3 s cada una) y
#                 CD.TOC con sus lba (para el simulador CDSIMW.COM)
import math, os, struct, subprocess, sys

D = sys.argv[1]
os.makedirs(D, exist_ok=True)
HZ = 44100


def tono(hz, seg, amp=12000, hz2=None):
    n = int(seg * HZ)
    out = bytearray()
    for i in range(n):
        v = amp * math.sin(2 * math.pi * hz * i / HZ)
        if hz2:
            v = 0.5 * v + 0.5 * amp * math.sin(2 * math.pi * hz2 * i / HZ)
        s = max(-32768, min(32767, int(round(v))))
        out += struct.pack('<hh', s, s)
    return bytes(out)


def wav(ruta, datos):
    with open(ruta, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(datos)) + b'WAVEfmt ')
        f.write(struct.pack('<IHHIIHH', 16, 1, 2, HZ, HZ * 4, 4, 16))
        f.write(b'data' + struct.pack('<I', len(datos)) + datos)


wav(os.path.join(D, 'TONO440.WAV'), tono(440, 4))
wav(os.path.join(D, 'MANANA.WAV'), tono(523.25, 2))
wav(os.path.join(D, 't660.wav'), tono(660, 4))
wav(os.path.join(D, 'tlargo.wav'), tono(440, 30, hz2=554.37))
for src, dst in (('t660.wav', 'TONO660.MP3'), ('tlargo.wav', 'LARGO.MP3')):
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', os.path.join(D, src), '-c:a', 'libmp3lame', '-b:a', '128k',
                    os.path.join(D, dst)], check=True)
    os.remove(os.path.join(D, src))
# la lista, como la deja el de Hispa-Pentium (en C:\MUSICA\LISTA.M3U)
with open(os.path.join(D, 'LISTA.M3U'), 'wb') as f:
    f.write(b'#EXTM3U\r\n')
    f.write(b'#EXTINF:4,La de 440 Hz\r\nTONO440.WAV\r\n')
    f.write(b'#EXTINF:4,Mi de 660 Hz\r\nTONO660.MP3\r\n')
    f.write('#EXTINF:2,Do de mañana\r\nMAÑANA.WAV\r\n'.encode('utf-8'))
# el CD: tres pistas de 3 s (225 sectores), con 2 s de silencio delante de la
# primera (como un CD de verdad: la pista 1 en el lba 0 es 00:02:00)
pistas = (330, 550, 880)
lba = [0]
cd = bytearray()
for hz in pistas:
    d = tono(hz, 3)
    d += bytes((-len(d)) % 2352)
    cd += d
    lba.append(len(cd) // 2352)
with open(os.path.join(D, 'CD.BIN'), 'wb') as f:
    f.write(cd)
with open(os.path.join(D, 'CD.TOC'), 'w') as f:
    f.write(','.join(str(x) for x in lba) + '\n')
print(D)
