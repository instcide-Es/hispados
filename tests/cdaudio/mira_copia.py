#!/usr/bin/env python3
# Hispa-DOS - (COPIAR-CD) mira lo que ha copiado «Copiar el CD» del
# Reproductor (REPRODUCE /COPIAR o la ventana): cada pista copiada se
# decodifica con nuestro decodificador (el Reproductor del anfitrión:
# «repro decodifica», el mismo C que en Hispa-Pentium) y con ffmpeg (si
# está; no se instala) y se compara con lo que hay en la imagen del CD:
#   - FLAC y WAV: idénticos, octeto a octeto;
#   - MP3 y OGG: la relación señal/ruido (SNR, en dB, alineando hasta ±2000
#     tramas) y la duración;
#   - las etiquetas (título, artista, disco, número): las que lee nuestro
#     Reproductor y las que lee ffprobe.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Uso: mira_copia.py IMAGEN.BIN IMAGEN.TOC CARPETA --repro REPRO [--pistas 1,2,3]
#                    [--titulos "A|B|C"] [--artista X] [--disco Y]
#   Una línea por pista y comprobación: «pista N ffmpeg: idéntico» o
#   «pista N propio: snr=31.2 dur=+0ms»; «etiquetas N propio: ...». Sale con
#   0 siempre: quien lo llama mira los números.
import array
import glob
import os
import shutil
import subprocess
import sys
import tempfile

SECTOR = 2352


def lee_wav(ruta):
    d = open(ruta, 'rb').read()
    p = 12
    while p + 8 <= len(d):
        k = d[p:p + 4]
        n = int.from_bytes(d[p + 4:p + 8], 'little')
        if k == b'data':
            return d[p + 8:p + 8 + n]
        p += 8 + n + (n & 1)
    return b''


def snr(ref, dec, max_d=2000):
    """la mejor SNR (en dB) alineando, y el desfase"""
    a = array.array('h')
    a.frombytes(ref[:len(ref) // 2 * 2])
    b = array.array('h')
    b.frombytes(dec[:len(dec) // 2 * 2])
    import math
    # el desfase: con un trozo (cada 4 muestras del canal izquierdo)
    ini = min(len(a), 2 * 44100 // 2)
    largo = 2 * 8192
    mejor = None
    for d in range(-max_d, max_d + 1):
        s = 0
        e = 0
        for i in range(ini, ini + largo, 8):
            j = i + 2 * d
            if j < 0 or j >= len(b) or i >= len(a):
                continue
            x = a[i] - b[j]
            s += x * x
        if mejor is None or s < mejor[0]:
            mejor = (s, d)
    d = mejor[1]
    sen = ruido = 0
    for i in range(0, len(a)):
        j = i + 2 * d
        if 0 <= j < len(b):
            sen += a[i] * a[i]
            x = a[i] - b[j]
            ruido += x * x
    if ruido == 0:
        return 999.0, d
    return 10 * math.log10(sen / ruido), d


def main():
    args = sys.argv[1:]
    opc = {}
    pos = []
    i = 0
    while i < len(args):
        if args[i].startswith('--'):
            opc[args[i][2:]] = args[i + 1]
            i += 2
        else:
            pos.append(args[i])
            i += 1
    imagen, toc, carpeta = pos[:3]
    repro = opc.get('repro')
    img = open(imagen, 'rb').read()
    pistas = []
    for l in open(toc):
        n, lba, sect = [int(x) for x in l.split()[:3]]
        pistas.append((n, lba, sect))
    quiero = [int(x) for x in opc['pistas'].split(',')] if 'pistas' in opc else [p[0] for p in pistas]
    titulos = opc['titulos'].split('|') if 'titulos' in opc else None
    ffmpeg = shutil.which('ffmpeg')
    ffprobe = shutil.which('ffprobe')
    tmp = tempfile.mkdtemp(prefix='mira_copia')
    try:
        for n, lba, sect in pistas:
            if n not in quiero:
                continue
            # «01 - Título.mp3», o en 8+3 («01TITULO.MP3»: el FAT de Hispa-Pentium aún no crea nombres largos)
            arch = sorted(a for a in glob.glob(os.path.join(carpeta, '*'))
                          if os.path.basename(a)[:2] == '%02d' % n and not a.lower().endswith('.m3u'))
            if not arch:
                print('pista %d: NO ESTÁ' % n)
                continue
            a = arch[0]
            ext = os.path.splitext(a)[1].lower()
            ref = img[lba * SECTOR:(lba + sect) * SECTOR]
            print('pista %d archivo: %s (%d octetos)' % (n, os.path.basename(a), os.path.getsize(a)))
            sal = {}
            if repro:
                w = os.path.join(tmp, 'p%d.wav' % n)
                r = subprocess.run([repro, 'decodifica', a, w], capture_output=True, text=True)
                if r.returncode == 0 and os.path.exists(w):
                    sal['propio'] = lee_wav(w)
                else:
                    print('pista %d propio: NO SE DECODIFICA %s' % (n, r.stderr.strip()[:200]))
            if ffmpeg:
                r = subprocess.run([ffmpeg, '-v', 'error', '-i', a, '-f', 's16le', '-acodec', 'pcm_s16le', '-ar', '44100', '-ac', '2', '-'],
                                   capture_output=True)
                if r.returncode == 0:
                    sal['ffmpeg'] = r.stdout
                else:
                    print('pista %d ffmpeg: NO SE DECODIFICA' % n)
            for quien, d in sal.items():
                dur = (len(d) - len(ref)) // 4 * 1000 // 44100
                if d == ref:
                    print('pista %d %s: idéntico' % (n, quien))
                elif ext in ('.flac', '.fla', '.wav'):
                    print('pista %d %s: DISTINTO (%d frente a %d octetos)' % (n, quien, len(d), len(ref)))
                else:
                    s, desf = snr(ref, d)
                    print('pista %d %s: snr=%.1f desfase=%d dur=%+dms' % (n, quien, s, desf, dur))
            # las etiquetas
            esperado = {}
            if titulos and n - 1 < len(titulos):
                esperado['titulo'] = titulos[n - 1]
            if 'artista' in opc:
                esperado['artista'] = opc['artista']
            if 'disco' in opc:
                esperado['album'] = opc['disco']
            if repro:
                r = subprocess.run([repro, 'etiquetas', a], capture_output=True, text=True)
                et = {}
                for l in r.stdout.splitlines():
                    if '=' in l:
                        k, v = l.split('=', 1)
                        et[k.strip()] = v.strip()
                mal = [k for k, v in esperado.items() if et.get(k) != v]
                print('etiquetas %d propio: titulo=%s artista=%s album=%s pista=%s %s' % (
                    n, et.get('titulo'), et.get('artista'), et.get('album'), et.get('pista'), 'BIEN' if not mal else 'MAL ' + ','.join(mal)))
            if ffprobe:
                r = subprocess.run([ffprobe, '-v', 'error', '-show_entries', 'format_tags:stream_tags', '-of', 'default=nw=1', a],
                                   capture_output=True, text=True)
                et = {}
                for l in r.stdout.splitlines():
                    if '=' in l:
                        k, v = l.split('=', 1)
                        et[k.split(':')[-1].lower()] = v
                f = {'titulo': et.get('title'), 'artista': et.get('artist'), 'album': et.get('album')}
                mal = [k for k, v in esperado.items() if f.get(k) != v]
                print('etiquetas %d ffprobe: titulo=%s artista=%s album=%s pista=%s %s' % (
                    n, f['titulo'], f['artista'], f['album'], et.get('track') or et.get('tracknumber'), 'BIEN' if not mal else 'MAL ' + ','.join(mal)))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main()
