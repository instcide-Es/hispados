#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# casos_tapiz.py - (FONDOS) los casos de MINIAT /TAPIZ (tapiz.c) en el
# anfitrión, con prueba_tapiz (ASan y UBSan): hace las imágenes de prueba
# (con Pillow) en CARPETA y mira lo que sale. Escribe «BIEN: ...» o
# «MAL: ...» por cada caso (pruebas_fondos.sh los cuenta).
#
#   casos_tapiz.py PRUEBA_TAPIZ CARPETA [CARPETA_DE_LOS_FONDOS]
#
# Con CARPETA_DE_LOS_FONDOS (la del paquete: 169/, 1610/, 43/ y 54/), además
# los seis de verdad en las medidas de pantalla de 640 x 480 a 1600 x 1200.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import os
import struct
import subprocess
import sys
import zlib

from PIL import Image

BIN, D = sys.argv[1], sys.argv[2]
FONDOS = sys.argv[3] if len(sys.argv) > 3 else None
R = os.path.join(D, 'raiz')
SAL = os.path.join(D, 'sal.ppm')
malos = 0


def dice(bien, que):
    global malos
    print(('BIEN: ' if bien else 'MAL: ') + que)
    if not bien:
        malos += 1


def corre(args, pantalla='800x600', libres=64, niega=False, sinorigen=False):
    if os.path.exists(SAL):
        os.remove(SAL)
    c = [BIN, '-pantalla', pantalla, '-libres', str(libres)] + (['-niega'] if niega else []) + (['-sinorigen'] if sinorigen else []) + [R, SAL, args]
    # (tapiz.c no devuelve la memoria: en Hispa-Pentium crece hacia delante y se suelta al acabar)
    p = subprocess.run(c, capture_output=True, timeout=120, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
    t = p.stdout.decode('cp437', 'replace')
    err = p.stderr.decode('utf-8', 'replace')
    datos = dict(x.split('=', 1) for x in t.splitlines() if '=' in x and not x.startswith(' '))
    return p.returncode, t, err, datos


def ppm():
    with open(SAL, 'rb') as f:
        cab = f.readline(), f.readline(), f.readline()
        an, al = map(int, cab[1].split())
        return an, al, f.read()


def punto(im, x, y):
    an, al, b = im
    i = (y * an + x) * 3
    return b[i], b[i + 1], b[i + 2]


def cerca(c, d, tol=24):
    return all(abs(a - b) <= tol for a, b in zip(c, d))


def limpio(rc, err):
    return rc == 0 and 'ERROR: AddressSanitizer' not in err and 'runtime error' not in err


def png_bomba(ruta, w, h):
    def trozo(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
    c = zlib.compressobj(9)
    fila = bytes(1 + w * 4)
    z = b''.join(c.compress(fila) for _ in range(h)) + c.flush()
    with open(ruta, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + trozo(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + trozo(b'IDAT', z) + trozo(b'IEND', b''))


# ------------------------------------------------------------ las imágenes
os.makedirs(os.path.join(R, 'HISPA', 'FONDOS'), exist_ok=True)
COLOR = {'169': (220, 30, 30), '1610': (30, 200, 30), '43': (30, 30, 220), '54': (230, 220, 30)}
for d, c in COLOR.items():
    os.makedirs(os.path.join(R, 'HISPA', 'FONDOS', d), exist_ok=True)
    Image.new('RGB', (64, 48), c).save(os.path.join(R, 'HISPA', 'FONDOS', d, 'PRUEBA.JPG'), quality=95)
# solo en una carpeta (y la de 16:9 pedida cuando no está)
os.makedirs(os.path.join(R, 'HISPA', 'FONDOS', '43'), exist_ok=True)
Image.new('RGB', (64, 48), (200, 100, 0)).save(os.path.join(R, 'HISPA', 'FONDOS', '43', 'SOLO43.JPG'), quality=95)
# bandas: 400 x 100, roja, verde y azul (100, 200, 100 columnas)
im = Image.new('RGB', (400, 100), (0, 200, 0))
im.paste((200, 0, 0), (0, 0, 100, 100))
im.paste((0, 0, 200), (300, 0, 400, 100))
im.save(os.path.join(R, 'BANDAS.PNG'))
# alta: 100 x 400, arriba roja, en medio verde, abajo azul
im = Image.new('RGB', (100, 400), (0, 200, 0))
im.paste((200, 0, 0), (0, 0, 100, 100))
im.paste((0, 0, 200), (0, 300, 100, 400))
im.save(os.path.join(R, 'ALTA.PNG'))
# pequeña (para agrandar): 4 x 3 con las esquinas de colores
im = Image.new('RGB', (4, 3), (128, 128, 128))
for (x, y), c in {(0, 0): (255, 0, 0), (3, 0): (0, 255, 0), (0, 2): (0, 0, 255), (3, 2): (255, 255, 0)}.items():
    im.putpixel((x, y), c)
im.save(os.path.join(R, 'ESQUINAS.PNG'))
# con transparencia, en gris, con paleta, de 16 bits, entrelazada, JPEG progresivo, BMP de arriba abajo
Image.new('RGBA', (80, 60), (255, 0, 0, 128)).save(os.path.join(R, 'ALFA.PNG'))
Image.new('L', (80, 60), 90).save(os.path.join(R, 'GRIS.PNG'))
Image.new('RGB', (80, 60), (10, 120, 200)).convert('P').save(os.path.join(R, 'PALETA.PNG'))
Image.new('I;16', (80, 60), 30000).save(os.path.join(R, 'DIECISEIS.PNG'))
Image.new('RGB', (80, 60), (40, 50, 60)).save(os.path.join(R, 'ENTRELAZ.PNG'), interlace=1)
Image.new('RGB', (640, 480), (70, 140, 210)).save(os.path.join(R, 'PROGRES.JPG'), quality=90, progressive=True)
Image.new('RGB', (80, 60), (5, 6, 7)).save(os.path.join(R, 'NORMAL.BMP'))
with open(os.path.join(R, 'NORMAL.BMP'), 'rb') as f:
    b = bytearray(f.read())
struct.pack_into('<i', b, 22, -struct.unpack_from('<i', b, 22)[0])     # alto en negativo: de arriba abajo
with open(os.path.join(R, 'ARRIBA.BMP'), 'wb') as f:
    f.write(b)
# las malas
open(os.path.join(R, 'VACIA.JPG'), 'wb').close()
with open(os.path.join(R, 'TEXTO.JPG'), 'wb') as f:
    f.write(b'Esto no es una imagen.\r\n' * 10)
Image.new('RGB', (1920, 1080), (90, 90, 90)).save(os.path.join(R, 'ENTERA.JPG'), quality=90)
with open(os.path.join(R, 'ENTERA.JPG'), 'rb') as f:
    b = f.read()
with open(os.path.join(R, 'CORTADA.JPG'), 'wb') as f:
    f.write(b[:len(b) // 3])
with open(os.path.join(R, 'CABECERA.JPG'), 'wb') as f:
    f.write(b[:200])
png_bomba(os.path.join(R, 'GIGANTE.PNG'), 7000, 7000)      # 49 millones de puntos en unos 200 KB
png_bomba(os.path.join(R, 'ANCHA.PNG'), 9000, 4)           # más de 8192 de lado
png_bomba(os.path.join(R, 'GRANDE.PNG'), 4000, 4000)       # 16 millones: se admite, si hay memoria
with open(os.path.join(R, 'ENORME.BIN'), 'wb') as f:       # más de 16 MB
    f.truncate(17 * 1024 * 1024)

# ------------------------------------------------------------ los casos
rc, t, err, d = corre('\\BANDAS.PNG', '200x200')
im = ppm() if os.path.exists(SAL) else None
dice(limpio(rc, err) and d.get('codigo') == '0' and im and im[:2] == (200, 200) and all(cerca(punto(im, x, y), (0, 200, 0)) for x in (0, 100, 199) for y in (0, 199)),
     'más ancha que la pantalla (400 x 100 en 200 x 200): se cortan los lados por igual; solo queda la banda verde del centro')
rc, t, err, d = corre('\\BANDAS.PNG', '800x100')
im = ppm() if os.path.exists(SAL) else None
dice(limpio(rc, err) and im and cerca(punto(im, 10, 50), (200, 0, 0)) and cerca(punto(im, 400, 50), (0, 200, 0)) and cerca(punto(im, 790, 50), (0, 0, 200)),
     'más alta que la pantalla (400 x 100 en 800 x 100): se corta arriba y abajo; las tres bandas, a lo ancho')
rc, t, err, d = corre('\\ALTA.PNG', '400x400')
im = ppm() if os.path.exists(SAL) else None
dice(limpio(rc, err) and im and all(cerca(punto(im, x, y), (0, 200, 0)) for x in (0, 200, 399) for y in (0, 200, 399)),
     'alta (100 x 400) en 400 x 400: se agranda (bilineal) y se cortan arriba y abajo por igual: solo queda la verde del centro')
rc, t, err, d = corre('\\ALTA.PNG', '400x1200')
im = ppm() if os.path.exists(SAL) else None
dice(limpio(rc, err) and im and cerca(punto(im, 200, 40), (200, 0, 0)) and cerca(punto(im, 200, 600), (0, 200, 0)) and cerca(punto(im, 200, 1160), (0, 0, 200)),
     'y en 400 x 1200 (más alta todavía): agrandada cuatro veces, roja arriba, verde en medio y azul abajo (las bandas cortadas por igual)')
rc, t, err, d = corre('\\ESQUINAS.PNG', '800x600')
im = ppm() if os.path.exists(SAL) else None
dice(limpio(rc, err) and im and im[:2] == (800, 600) and cerca(punto(im, 0, 0), (255, 0, 0), 40) and cerca(punto(im, 799, 0), (0, 255, 0), 40)
     and cerca(punto(im, 0, 599), (0, 0, 255), 40) and cerca(punto(im, 799, 599), (255, 255, 0), 40) and cerca(punto(im, 400, 300), (128, 128, 128), 40),
     'una de 4 x 3 agrandada a 800 x 600 (bilineal): cada esquina con su color, gris en medio')
dice('Puesto de fondo: ESQUINAS.PNG (4 x 3, a 800 x 600).' in t, 'lo dice: «Puesto de fondo: ESQUINAS.PNG (4 x 3, a 800 x 600).»')
dice(d.get('origen') == '\\ESQUINAS.PNG', 'y le dice al núcleo de dónde ha salido (la 172 con a = 2): la ruta pedida')

# la proporción más parecida
for pant, prop in (('1024x768', '43'), ('1280x1024', '54'), ('1366x768', '169'), ('1280x800', '1610'), ('640x480', '43'), ('1920x1080', '169'), ('1680x1050', '1610'), ('1600x1200', '43')):
    rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\PRUEBA.JPG', pant)
    im = ppm() if os.path.exists(SAL) else None
    w, h = map(int, pant.split('x'))
    dice(limpio(rc, err) and im and im[:2] == (w, h) and cerca(punto(im, w // 2, h // 2), COLOR[prop]) and d.get('origen') == 'C:\\HISPA\\FONDOS\\169\\PRUEBA.JPG',
         'pedido el de 16:9 en una pantalla de %s: se pone el de la carpeta %s (y FONDO.ORI, el pedido)' % (pant.replace('x', ' x '), prop))
rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\SOLO43.JPG', '1920x1080')
im = ppm() if os.path.exists(SAL) else None
dice(limpio(rc, err) and im and cerca(punto(im, 960, 540), (200, 100, 0)), 'si solo está el de 4:3, se pone ese aunque la pantalla sea 16:9')
rc, t, err, d = corre('C:\\OTRA\\FONDOS\\43\\NOESTA.JPG', '1920x1080')
dice(d.get('codigo') == '1' and 'No se encuentra la imagen' in t and d.get('llamadas_172') == '0', 'uno que no está en ninguna proporción: «No se encuentra la imagen», sin tocar el fondo')

# las variantes que se saben leer
for n in ('ALFA.PNG', 'GRIS.PNG', 'PALETA.PNG', 'DIECISEIS.PNG', 'ENTRELAZ.PNG', 'PROGRES.JPG', 'NORMAL.BMP', 'ARRIBA.BMP'):
    rc, t, err, d = corre('\\' + n, '640x480')
    dice(limpio(rc, err) and d.get('codigo') == '0', 'se pone %s' % n)

# las malas: un código claro, el porqué en español, la 172 sin llamar y sin fallos de memoria
for n, cod, txt in (('VACIA.JPG', '1', 'vac'), ('TEXTO.JPG', '1', 'No es una imagen que se sepa leer'),
                    ('GIGANTE.PNG', '1', 'La imagen es demasiado grande (7000 x 7000'), ('ANCHA.PNG', '1', ''),
                    ('ENORME.BIN', '1', 'como mucho 16 MB'), ('NOESTA.JPG', '1', 'No se encuentra la imagen')):
    rc, t, err, d = corre('\\' + n, '800x600')
    dice(limpio(rc, err) and d.get('codigo') == cod and txt in t and d.get('llamadas_172') == '0' and int(d.get('pedido_mb', '999')) < 40,
         '%s: código %s («%s»), sin poner nada ni pedir más memoria de la cuenta' % (n, cod, (txt or 'no se puede leer')))
for n in ('CORTADA.JPG', 'CABECERA.JPG'):
    rc, t, err, d = corre('\\' + n, '800x600')
    dice(limpio(rc, err) and d.get('codigo') in ('0', '1'), '%s (un JPEG cortado): o se pone lo que hay (stb_image rellena lo que falta) o se dice que está estropeado, sin romperse' % n)
rc, t, err, d = corre('\\GRANDE.PNG', '1024x768', libres=40)
dice(limpio(rc, err) and d.get('codigo') == '4' and 'No hay memoria bastante para esta imagen (4000 x 4000): hacen falta unos 84 MB y hay 40 MB libres.' in t and d.get('llamadas_172') == '0',
     'una de 4000 x 4000 con 40 MB libres: «No hay memoria bastante para esta imagen (4000 x 4000): hacen falta unos 84 MB y hay 40 MB libres.», antes de descodificarla')
rc, t, err, d = corre('\\GRANDE.PNG', '1024x768', libres=88)
dice(limpio(rc, err) and d.get('codigo') == '4' and 'No hay memoria bastante para descodificar la imagen' in t and d.get('llamadas_172') == '0' and int(d.get('pedido_mb', '99')) <= 84,
     'con 88 MB pasa la cuenta, pero el PNG pide más a stb_image: llega al tope (lo libre menos 4 MB y lo de la pantalla) y para: «No hay memoria bastante para descodificar la imagen», sin pasar de 84 MB')
rc, t, err, d = corre('\\GRANDE.PNG', '1024x768', libres=200)
dice(limpio(rc, err) and d.get('codigo') == '0', 'y con 200 MB libres, sí (16 millones de puntos, el tope)')
rc, t, err, d = corre('\\ENTERA.JPG', '1600x1200', libres=12)
dice(limpio(rc, err) and d.get('codigo') == '4' and 'No hay memoria bastante' in t, 'con 12 MB libres, una de 1920 x 1080 en 1600 x 1200: no hay memoria (se dejan 4 MB a los demás)')
# (revisión) un nombre larguísimo (230 letras: la ruta, dentro de las 260): el mensaje no se sale
LARGO = 'N' * 226 + '.PNG'
Image.new('RGB', (40, 30), (1, 2, 3)).save(os.path.join(R, LARGO))
rc, t, err, d = corre('\\' + LARGO, '640x480')
dice(limpio(rc, err) and d.get('codigo') == '0' and ('Puesto de fondo: ' + LARGO + ' (40 x 30, a 640 x 480).') in t,
     'un nombre de 230 letras: se pone y el mensaje lo dice entero, sin salirse de su sitio (ASan)')
# la orden mal
for a, que in (('', 'sin ruta'), ('   ', 'solo espacios'), ('\\' + 'A' * 300 + '.JPG', 'una ruta de 300 letras'), ('\\MAL\x01.JPG', 'una ruta con un carácter de control')):
    rc, t, err, d = corre(a)
    dice(limpio(rc, err) and d.get('codigo') == '5' and d.get('llamadas_172') == '0', 'la orden mal escrita (%s): código 5, sin hacer nada' % que)
# el núcleo no la deja (la visita, otra sesión)
rc, t, err, d = corre('\\ESQUINAS.PNG', '800x600', niega=True)
dice(limpio(rc, err) and d.get('codigo') == '2' and 'la visita' in t and 'origen' not in d, 'si el núcleo no deja (la visita, otra sesión): código 2, lo dice, y no apunta de dónde')
rc, t, err, d = corre('\\ESQUINAS.PNG', '800x600', sinorigen=True)
dice(limpio(rc, err) and d.get('codigo') == '0' and 'No se ha podido apuntar de dónde ha salido' in t,
     'si no se puede apuntar de dónde ha salido (FONDO.ORI): el fondo queda puesto y lo dice (no se rehará con otra medida)')
# pantallas que no se admiten
for pant in ('32x32', '5000x600'):
    rc, t, err, d = corre('\\ESQUINAS.PNG', pant)
    dice(limpio(rc, err) and d.get('codigo') == '3' and d.get('llamadas_172') == '0', 'una pantalla de %s: no se admite (código 3)' % pant)

# los seis de verdad, en todas las medidas
if FONDOS:
    import shutil
    for d_ in ('169', '1610', '43', '54'):
        dst = os.path.join(R, 'HISPA', 'FONDOS', d_)
        for n in os.listdir(os.path.join(FONDOS, d_)):
            shutil.copy(os.path.join(FONDOS, d_, n), dst)
    for n in ('BRASA', 'CONSOLA', 'FAMILIA', 'REJILLA', 'CLARO', 'RESCOLDO'):
        bien = []
        for pant in ('640x480', '800x600', '1024x768', '1280x1024', '1280x800', '1366x768', '1600x1200', '1920x1080'):
            rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\%s.JPG' % n, pant, libres=24)
            w, h = map(int, pant.split('x'))
            # lo que pide: la imagen (3 por punto) y la pantalla (4 por punto) y lo de stb_image (como mucho otros 4 por punto: 4:2:0)
            bien.append(limpio(rc, err) and d.get('codigo') == '0' and int(d.get('pedido_mb', '99')) <= (w * h * 4 + 1920 * 1200 * 7) >> 20)
            if pant == '800x600':
                bien.append(int(d.get('pedido_mb', '99')) <= 11)
        dice(all(bien), '%s: se pone en las 8 medidas (de 640 x 480 a 1920 x 1080) con 24 MB libres; a 800 x 600 (la de un equipo de 32 MB), sin pedir más de 11 MB' % n)
        if n == 'FAMILIA':
            rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\FAMILIA.JPG', '1024x768', libres=24)
            Image.open(SAL).save(os.path.join(D, 'familia-1024x768.png'))
            rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\FAMILIA.JPG', '1366x768', libres=24)
            Image.open(SAL).save(os.path.join(D, 'familia-1366x768.png'))
    # (con 32 MB) si la de la proporción no cabe en la memoria, la siguiente (más pequeña), con la memoria devuelta
    rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\REJILLA.JPG', '1024x768', libres=14)
    dice(limpio(rc, err) and d.get('codigo') == '0' and 'Puesto de fondo: REJILLA.JPG (1280 x 1024, a 1024 x 768).' in t,
         'a 1024 x 768 con 14 MB libres: la de 4:3 (1600 x 1200) no cabe y se pone la de 5:4 (1280 x 1024), cortando un poco arriba y abajo')
    rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\REJILLA.JPG', '1024x768', libres=18)
    dice(limpio(rc, err) and d.get('codigo') == '0' and 'Puesto de fondo: REJILLA.JPG (1600 x 1200, a 1024 x 768).' in t,
         'y con 18 MB, la de 4:3')
    rc, t, err, d = corre('C:\\HISPA\\FONDOS\\169\\REJILLA.JPG', '1024x768', libres=9)
    dice(limpio(rc, err) and d.get('codigo') == '4' and 'No hay memoria bastante para esta imagen (1280 x 1024): hacen falta unos 14 MB y hay 9 MB libres.' in t
         and d.get('llamadas_172') == '0', 'con 9 MB, ninguna: lo dice con la que menos pide (1280 x 1024, unos 14 MB)')
print('casos_tapiz: %d mal' % malos)
sys.exit(1 if malos else 0)
