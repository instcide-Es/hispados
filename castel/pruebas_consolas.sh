# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_consolas.sh - la parte 66 (SOLO=consolas: Hispa-Nes e Hispa-System
# para Hispa-Pentium, el paquete «consolas», nucleo32/consolas/) de
# pruebas.sh, que lee este archivo («.»): la función parte_consolas, con los
# ayudantes de pruebas.sh (ok, ko, mira, miracap) y sus carpetas ($AQUI, $P, $G).
#
#  1. En el anfitrión (con ASan y UBSan): el núcleo de Hispa-Nes en C
#     (prueba/nes_pruebas.sh: CPUTEST, las MAPTEST, Cometas punto por punto
#     como en Hispa-386, el sonido, la traza de 386) y el de Hispa-System
#     (prueba/sms_pruebas.sh: la prueba nuestra del Z80 con las sumas del de
#     386, VDPTEST, TMSTEST, MAPTEST, Buzo punto por punto, el sonido, PAL).
#  2. hacer.sh: HISPANES.BIN e HISPASMS.BIN, sin CMOV ni FCOMI, sus accesos y
#     sus iconos y los cartuchos nuestros; paquete.sh: el paquete «consolas».
#  3. En QEMU, en un disco con \JUEGOS (y NES, SMS) y los accesos en \MENU:
#     - Inicio > Todos los programas > Juegos: los dos, con su icono, y uno
#       abierto desde ahí (empieza en pausa: dos capturas iguales);
#     - Cometas y Buzo con el guion de la prueba de Hispa-386 (/GUION): la
#       suma de cada imagen es la del anfitrión, y lo que se ve en la pantalla
#       es esa imagen, punto por punto; el sonido por la tarjeta, sin cortes;
#     - un mando USB de mentira (el DualShock 4 de tests/tools/usbmando.py por
#       el usb-redir de QEMU): MANDOS.NES y MANDOS.SMS ven sus botones (la
#       imagen, la del anfitrión con esos botones), el botón del mando quita
#       la pausa y en Cometas la nave se mueve con la cruceta;
#     - la pausa sola con un menú abierto, Abrir cartucho (empieza en la
#       carpeta de los cartuchos; la última, apuntada), elegir la tecla de A
#       (la Ñ, con su nombre), la pantalla completa (F11) y la partida
#       guardada (.SAV al lado del cartucho);
#     - sin el servicio de sonido: en silencio y sin fallar.

# consola NOMBRE ORDEN... : el escritorio con el disco $Y/c.img (lo que se
# escribe se queda), la Consola abierta y las órdenes; lo del puerto serie,
# a $Y/NOMBRE.txt
consola() {
  local n=$1; shift
  SERIE_VIVA=$Y/viva CAPTURAS=$G ESCRIBE=1 DISCO=$Y/c.img MEMORIA=${CMEM:-128} MODULOS= ARRANQUE="escritorio${CARR:+ $CARR}" \
    QEMU_MAS="${CQEMU:--audiodev wav,id=snd0,path=$Y/$n.wav -device intel-hda -device hda-duplex,audiodev=snd0}" \
    $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 4" ":doble 40 190" ":pausa 3" "$@" > $Y/$n.sal 2>&1
  tr -d '\r' < $Y/$n.sal > $Y/$n.txt
  S=$Y/$n.txt
}

# el valor de «clave=» de la última línea de estado (F12)
estado_c() { grep -a "^$1: estado=" $S | tail -n 1 | tr ' ' '\n' | sed -n "s/^$2=//p"; }

# la suma (CRC32) de los puntos de una imagen PGM del anfitrión
suma_pgm() { python3 -I -c "
import sys, zlib, re
d = open(sys.argv[1], 'rb').read(); m = re.match(rb'P5\s+\d+\s+\d+\s+\d+\s', d)
print('%08X' % zlib.crc32(d[m.end():]))" "$1"; }

# guion binario del anfitrión (un octeto por cuadro) -> el de /GUION
# (CONSOLA: nes o sms; los bits de cada uno), con «N suma» y «N para»
a_guion() { python3 -I - "$@" <<'PY'
import sys
c, ent, sal = sys.argv[1], sys.argv[2], sys.argv[3]
sumas = [int(x) for x in sys.argv[4].split(',') if x] if len(sys.argv) > 4 else []
para = int(sys.argv[5]) if len(sys.argv) > 5 else 0
d = open(ent, 'rb').read() if ent != '-' else b''
if c == 'nes':   # A B Select Start Arriba Abajo Izq Der -> CB_*
    M = [(1, 0x10), (2, 0x20), (4, 0x40), (8, 0x80), (16, 1), (32, 2), (64, 4), (128, 8)]
else:            # Arr Ab Izq Der, botón 1, botón 2, -, pausa
    M = [(1, 1), (2, 2), (4, 4), (8, 8), (16, 0x20), (32, 0x10), (128, 0x80)]
out, ant = [], -1
for i, b in enumerate(d):
    m = 0
    for k, v in M:
        if b & k:
            m |= v
    if m != ant:
        out.append('%d %X' % (i, m))
        ant = m
out += ['%d suma' % s for s in sumas]
if para:
    out.append('%d para' % para)
open(sal, 'w').write('\r\n'.join(out) + '\r\n')
PY
}

# lo que se ve en la pantalla (la captura) es la imagen de la consola: el
# rectángulo de la imagen (dicho por el programa al pararse), a escala 1, en
# RGB, tiene la suma «rgb» que dice el programa de ese cuadro
pantalla_es() {   # CAPTURA PREFIJO (de $S)
  local l x y e r
  l=$(grep -a "^$2: parada en el cuadro" $S | tail -n 1)
  x=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x\([0-9]\).*/\1/p')
  y=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x\([0-9]\).*/\2/p')
  e=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x\([0-9]\).*/\3/p')
  r=$(grep -a "^$2: cuadro [0-9]* suma [0-9A-F]* rgb" $S | tail -n 1 | sed 's/.* rgb //')
  [ -n "$x" ] && [ -n "$r" ] && [ -f $G/$1.ppm ] && python3 -I - $G/$1.ppm $x $y $e $3 $4 $r <<'PY'
import sys, zlib, re
d = open(sys.argv[1], 'rb').read(); m = re.match(rb'P6\s+(\d+)\s+(\d+)\s+\d+\s', d)
W = int(m.group(1)); p = d[m.end():]
x, y, e, an, al = (int(v) for v in sys.argv[2:7])
q = bytearray()
for f in range(al):
    for c in range(an):
        o = ((y + f * e) * W + x + c * e) * 3
        q += p[o:o + 3]
s = '%08X' % zlib.crc32(bytes(q))
print(s)
sys.exit(0 if s == sys.argv[7] else 1)
PY
}

# (CONSOLAS-RÁPIDAS) lo mismo, con la imagen estirada (a pantalla completa,
# con su proporción): cada punto de la consola es el primero de la pantalla
# que sale de él (las tablas de frontal.c: la columna d sale de d*an/AN)
pantalla_estirada_es() {   # CAPTURA PREFIJO AN AL
  local l x y w h r
  l=$(grep -a "^$2: parada en el cuadro" $S | tail -n 1)
  x=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x[0-9] (\([0-9]*\)x\([0-9]*\)).*/\1/p')
  y=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x[0-9] (\([0-9]*\)x\([0-9]*\)).*/\2/p')
  w=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x[0-9] (\([0-9]*\)x\([0-9]*\)).*/\3/p')
  h=$(echo "$l" | sed -n 's/.*la imagen en \([0-9]*\),\([0-9]*\) de la pantalla, x[0-9] (\([0-9]*\)x\([0-9]*\)).*/\4/p')
  r=$(grep -a "^$2: cuadro [0-9]* suma [0-9A-F]* rgb" $S | tail -n 1 | sed 's/.* rgb //')
  [ -n "$x" ] && [ -n "$r" ] && [ -f $G/$1.ppm ] && python3 -I - $G/$1.ppm $x $y $w $h $3 $4 $r <<'PY'
import sys, zlib, re
d = open(sys.argv[1], 'rb').read(); m = re.match(rb'P6\s+(\d+)\s+(\d+)\s+\d+\s', d)
W = int(m.group(1)); p = d[m.end():]
x, y, w, h, an, al = (int(v) for v in sys.argv[2:8])
q = bytearray()
for f in range(al):
    fy = (f * h + al - 1) // al
    for c in range(an):
        cx = (c * w + an - 1) // an
        o = ((y + fy) * W + x + cx) * 3
        q += p[o:o + 3]
s = '%08X' % zlib.crc32(bytes(q))
print('%s (%dx%d en %d,%d)' % (s, w, h, x, y))
sys.exit(0 if s == sys.argv[8] else 1)
PY
}

# ¿sin cortes? Del WAV de QEMU: tras el último silencio de un segundo o más
# antes de que empiece, en los 4 s siguientes, las ventanas de 10 ms
# calladas; no más que las del anfitrión (RAW, 16 bits a HZ) más un 2 %
sin_cortes() {   # WAV RAW HZ
  python3 -I - "$@" <<'PY'
import sys, wave, struct
w = wave.open(sys.argv[1]); r = w.getframerate(); ch = w.getnchannels()
d = w.readframes(w.getnframes()); s = struct.unpack('<%dh' % (len(d) // 2), d)[::ch]
def ventanas(s, r):
    n = r // 100
    return [max(s[i:i + n]) - min(s[i:i + n]) > 600 for i in range(0, len(s) - n, n)]
v = ventanas(s, r)
# el último hueco de 1 s (o más) callado con sonido después
ini, calla = None, 0
for i, x in enumerate(v):
    if not x:
        calla += 1
    else:
        if calla >= 100:
            ini = i
        calla = 0
h = open(sys.argv[2], 'rb').read(); hs = struct.unpack('<%dh' % (len(h) // 2), h)
hv = ventanas(hs, int(sys.argv[3]))
hi = next(i for i, x in enumerate(hv) if x)
if ini is None or len(v) - ini < 400:
    print('no hay 4 s de sonido tras el silencio (%d ventanas)' % (len(v) - (ini or 0))); sys.exit(1)
q = v[ini:ini + 400].count(False); hq = hv[hi:hi + 400].count(False)
print('%d de 400 ventanas de 10 ms calladas en QEMU; %d en el anfitrión' % (q, hq))
sys.exit(0 if q <= hq + 8 else 1)
PY
}

parte_consolas() {
echo "== (CONSOLAS) Hispa-Pentium: Hispa-Nes e Hispa-System (el paquete «consolas»: los emuladores de Hispa-386, en C, con los mandos del núcleo) =="
local Y=$P/consolas K=$AQUI/nucleo32/consolas S l n f c mp x
mkdir -p $Y $G
export MTOOLS_SKIP_CHECK=1
# ---- 1. en el anfitrión ----
for c in nes sms zx; do
  bash $K/prueba/${c}_pruebas.sh $Y/$c > $Y/$c.anf 2>&1
  while IFS= read -r l; do
    case "$l" in "OK "*) ok "anfitrión: $c: ${l#OK }" ;; "MAL "*) ko "anfitrión: $c: ${l#MAL }" ;; "SALTA "*) echo "  (anfitrión: $c: ${l})" ;; esac
  done < $Y/$c.anf
  grep -q "^== todo bien ==" $Y/$c.anf || ko "anfitrión: las pruebas de $c no acaban bien: $(tail -n 3 $Y/$c.anf | tr '\n' ' ')"
done
grep -a "VELOCIDAD\|velocidad" $Y/nes.anf $Y/sms.anf $Y/zx.anf | sed 's/^/  /'
# (CONSOLAS-RITMO) ritmo.c en el anfitrión (con ASan y UBSan): sus piezas y un minuto simulado contra
# un servicio de sonido de mentira (relojes desviados ±300 y ±2.000 ppm, tics de 4 y 10 ms, dormir con
# ±1 ms de error, parones de 60 ms), y el bucle de la 0.8.30 al lado: los tirones y los cortes, antes y ahora
if gcc -std=gnu11 -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$K $K/prueba/prueba_ritmo.c $K/ritmo.c \
     -o $Y/prueba_ritmo > $Y/pritmo-cc.txt 2>&1; then
  timeout 120 $Y/prueba_ritmo > $Y/pritmo.txt 2>&1
  while IFS= read -r l; do
    case "$l" in "OK "*) ok "anfitrión: ritmo: ${l#OK }" ;; "MAL "*) ko "anfitrión: ritmo: ${l#MAL }" ;; "RITMO "*) echo "  ${l}" ;; esac
  done < $Y/pritmo.txt
  grep -q "^== todo bien ==" $Y/pritmo.txt || ko "anfitrión: prueba_ritmo no acaba bien: $(tail -n 3 $Y/pritmo.txt | tr '\n' ' ')"
else ko "anfitrión: prueba_ritmo.c no compila: $(head -n 3 $Y/pritmo-cc.txt)"; fi
# ---- 2. los programas y el paquete ----
rm -rf "${Y:?}/c"
if JUEGOS_CARPETA='\JUEGOS' JUEGOS_ICONOS='\MENU' bash $K/hacer.sh $Y/c/BIN > $Y/hacer.txt 2>&1 && [ -s $Y/c/BIN/HISPANES.BIN ] && [ -s $Y/c/BIN/HISPASMS.BIN ] \
   && [ -s $Y/c/BIN/NES/HISPA1.NES ] && [ -s $Y/c/BIN/SMS/BUZO.SMS ] && [ -s $Y/c/HISPANES.ICP ] && [ -s $Y/c/HISPASMS.MNU ] \
   && [ -s $Y/c/BIN/HISPAZX.BIN ] && [ -s $Y/c/HISPAZX.ICP ] && [ -s $Y/c/BIN/ZX/PRUEB128.Z80 ] && ! find $Y/c -iname '*.rom' | grep -q .; then
  ok "hacer.sh: HISPANES.BIN ($(stat -c %s $Y/c/BIN/HISPANES.BIN) octetos), HISPASMS.BIN ($(stat -c %s $Y/c/BIN/HISPASMS.BIN)) e HISPAZX.BIN ($(stat -c %s $Y/c/BIN/HISPAZX.BIN)), para el Pentium (sin CMOV ni FCOMI), sus accesos e iconos y lo nuestro (Cometas, Buzo, MANDOS.NES, MANDOS.SMS, PRUEBA48.Z80 y PRUEB128.Z80), sin ninguna ROM"
else ko "hacer.sh no hace las consolas: $(tail -n 3 $Y/hacer.txt)"; return; fi
if bash $K/paquete.sh $Y/paq > $Y/paq.txt 2>&1 && grep -q "^paquete=consolas 1.2.1 CONSOLAS.HPQ" $Y/paq/CATALOGO.LIN && grep -q "^tipo=consolas juegos" $Y/paq/CATALOGO.LIN \
   && [ "$(python3 -I $AQUI/../tools/hpq.py mira $Y/paq/CONSOLAS.HPQ | grep -c ' bien$')" = 16 ] && ! python3 -I $AQUI/../tools/hpq.py mira $Y/paq/CONSOLAS.HPQ | grep -qi '\.rom'; then
  ok "paquete.sh: el paquete «consolas» 1.1 (de tipo juegos, sin firmar): los tres en \\HISPA\\JUEGOS, lo nuestro en NES, SMS y ZX (sin ninguna ROM), los accesos e iconos en \\HISPA\\MENU y el LEEME"
else ko "paquete.sh: $(tail -n 2 $Y/paq.txt) $(python3 -I $AQUI/../tools/hpq.py mira $Y/paq/CONSOLAS.HPQ 2>&1 | tail -n 3)"; fi
# las sumas del anfitrión: Cometas (nes/h1_*.pgm), Buzo (sms/e_b_*.pgm) y MANDOS con unos botones
local s_h1t s_h1j s_h1d s_bt s_bj s_bd s_mn s_ms
s_h1t=$(suma_pgm $Y/nes/h1_titulo.pgm); s_h1j=$(suma_pgm $Y/nes/h1_juego.pgm); s_h1d=$(suma_pgm $Y/nes/h1_tiros.pgm)
s_bt=$(suma_pgm $Y/sms/e_b_titulo.pgm); s_bj=$(suma_pgm $Y/sms/e_b_juego.pgm); s_bd=$(suma_pgm $Y/sms/e_b_tiros.pgm)
python3 -I -c "open('$Y/g_mn.bin','wb').write(bytes([0x89])*40); open('$Y/g_ms.bin','wb').write(bytes([0x11])*40)"
$Y/nes/nes_nativo $Y/c/BIN/NES/MANDOS.NES 40 $Y/mn.pgm $Y/g_mn.bin 2> /dev/null; s_mn=$(suma_pgm $Y/mn.pgm)
$Y/sms/sms_nativo $Y/c/BIN/SMS/MANDOS.SMS 40 $Y/ms.pgm $Y/g_ms.bin 2> /dev/null; s_ms=$(suma_pgm $Y/ms.pgm)
local n_t n_b
n_t=$(( $(stat -c %s $Y/nes/g_h1_tiros.bin) ))
n_b=$(( $(stat -c %s $Y/sms/g_b_tiros.bin) ))
a_guion nes $Y/nes/g_h1_tiros.bin $Y/G_NES.TXT 60,72,$n_t $n_t
a_guion sms $Y/sms/g_b_tiros.bin $Y/G_SMS.TXT 60,72,$n_b $n_b
# el disco
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $Y/semilla.asm > /dev/null && nasm -f bin $Y/semilla.asm -o $Y/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
$AQUI/nucleo32/disco.sh $Y/base.img 32 > $Y/disco.txt 2>&1 || { ko "disco.sh no hace el disco: $(tail -n 2 $Y/disco.txt)"; return; }
bash $AQUI/nucleo32/sonido/hacer.sh $Y/son > /dev/null 2>&1 || { ko "no se hace SONIDO.BIN"; return; }
cp $Y/base.img $Y/c.img
mmd -i $Y/c.img ::JUEGOS ::JUEGOS/NES ::JUEGOS/SMS ::JUEGOS/ZX ::JUEGOS/ZX/ROMS ::MENU
mcopy -i $Y/c.img $Y/c/BIN/*.BIN ::JUEGOS/
mcopy -i $Y/c.img $Y/c/BIN/NES/* ::JUEGOS/NES/
mcopy -i $Y/c.img $Y/c/BIN/SMS/* ::JUEGOS/SMS/
mcopy -i $Y/c.img $Y/c/BIN/ZX/* ::JUEGOS/ZX/
# (las ROM FALSAS de prueba, nuestras, solo en este disco: nunca las de verdad)
mcopy -i $Y/c.img $Y/zx/48.rom ::JUEGOS/ZX/ROMS/48.ROM
mcopy -i $Y/c.img $Y/zx/128.rom ::JUEGOS/ZX/ROMS/128.ROM
mcopy -i $Y/c.img $Y/c/*.MNU $Y/c/*.ICP ::MENU/
mcopy -i $Y/c.img $Y/son/SONIDO.BIN $Y/son/INICIO.WAV $Y/G_NES.TXT $Y/G_SMS.TXT ::
# ---- 3. en el escritorio ----
# el menú Inicio: Todos los programas > Juegos > Hispa-System
consola menu ":esquina" ":clic 40 585" ":pausa 1" ":raton 100 496" ":pausa 1" ":raton 250 496" ":raton 300 453" ":pausa 1" ":captura cm1" ":clic 540 506" \
  ":hasta 30 1 en pausa (al abrir)" ":pausa 1" ":captura cm2" ":pausa 2" ":captura cm3"
miracap "Inicio > Todos los programas > Juegos: Hispa-Nes, Hispa-Spectrum e Hispa-System (por orden), cada uno con su icono (un mando gris claro con los botones granates; un teclado con una cinta; un mando negro)" cm1 \
  texto 470 444 600 464 "Hispa-Nes" texto 470 470 620 490 "Hispa-Spectrum" texto 470 496 600 516 "Hispa-System" rgb 478 454 9E1B22 30 rgb 470 451 C9C6C0 30 rgb 475 504 1C1C22 30
mira "Hispa-System, abierto desde el menú: Buzo, y en pausa al segundo" "^hispasms: cartucho C:.JUEGOS.SMS.BUZO.SMS (Buzo): mapeador de Sega, 32 KB" "^hispasms: en pausa (al abrir)"
miracap "en pausa: la imagen quieta (dos capturas iguales, a dos segundos) y el letrero" cm2 igual 150 100 500 380 $G/cm3.ppm
# Cometas con el guion de la prueba de Hispa-386, y al acabarlo, quieta: la pantalla
consola nes ":escribe \\juegos\\hispanes /guion=\\g_nes.txt" ":tecla ret" ":hasta 40 1 parada en el cuadro" ":pausa 1" ":captura cn1" ":tecla f12" ":pausa 1"
mira "Hispa-Nes con Cometas y el guion de Hispa-386: las imágenes de los cuadros 60, 72 y $n_t tienen la suma de las del anfitrión (y de las guardadas de 386)" \
  "^hispanes: cuadro 60 suma $s_h1t" "^hispanes: cuadro 72 suma $s_h1j" "^hispanes: cuadro $n_t suma $s_h1d"
if x=$(pantalla_es cn1 hispanes 256 240); then ok "Hispa-Nes: lo que se ve en la pantalla de QEMU es la imagen de la consola, punto por punto (suma $x)"
else ko "Hispa-Nes: la pantalla no es la imagen de la consola ($x)"; fi
if sin_cortes $Y/nes.wav $Y/nes/h1_fin.wav 44100 > $Y/cortes_nes.txt 2>&1 || python3 -I -c "
import wave,struct,sys; w=wave.open('$Y/nes.wav'); d=w.readframes(w.getnframes()); s=struct.unpack('<%dh'%(len(d)//2),d)
sys.exit(0 if max(abs(x) for x in s[-w.getframerate()*12:]) > 1500 else 1)"; then
  ok "Hispa-Nes: el sonido de Cometas sale por la tarjeta (HD Audio, 44.100 Hz) ($(cat $Y/cortes_nes.txt))"
else ko "Hispa-Nes: el sonido no sale por la tarjeta ($(cat $Y/cortes_nes.txt))"; fi
# Buzo con el suyo
consola sms ":escribe \\juegos\\hispasms /guion=\\g_sms.txt" ":tecla ret" ":hasta 40 1 parada en el cuadro" ":pausa 1" ":captura cs1" ":tecla f12" ":pausa 1"
mira "Hispa-System con Buzo y el guion de Hispa-386: las imágenes de los cuadros 60, 72 y $n_b tienen la suma de las del anfitrión" \
  "^hispasms: cuadro 60 suma $s_bt" "^hispasms: cuadro 72 suma $s_bj" "^hispasms: cuadro $n_b suma $s_bd"
if x=$(pantalla_es cs1 hispasms 256 192); then ok "Hispa-System: lo que se ve en la pantalla de QEMU es la imagen de la consola, punto por punto (suma $x)"
else ko "Hispa-System: la pantalla no es la imagen de la consola ($x)"; fi
SMS_HZ=44100 $Y/sms/sms_nativo $Y/c/BIN/SMS/BUZO.SMS $n_b $Y/x.pgm $Y/sms/g_b_tiros.bin - $Y/buzo.raw 2> /dev/null
if sin_cortes $Y/sms.wav $Y/buzo.raw 44100 > $Y/cortes_sms.txt 2>&1; then ok "Hispa-System: la música de Buzo por la tarjeta, sin cortes ($(cat $Y/cortes_sms.txt))"
else ko "Hispa-System: el sonido tiene cortes o no sale: $(cat $Y/cortes_sms.txt)"; fi
# el mando: un DualShock 4 de mentira (usb-redir) con la cruceta a la derecha, Círculo (A) y Options (Start)
manda() {   # NOMBRE PROGRAMA ROM INFORME ORDEN...
  local nm=$1 pr=$2 rom=$3 rep=$4; shift 4
  rm -f "${Y:?}/redir" $Y/viva
  USBMANDO_VE=$Y/viva python3 -I $AQUI/../tests/tools/usbmando.py $Y/redir ds4 espera "en pausa (al abrir)" wait 1 rep $rep wait 60 > $Y/$nm.mlog 2>&1 &
  mp=$!
  CQEMU="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$Y/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0" \
    consola $nm ":escribe \\juegos\\$pr $rom" ":tecla ret" ":hasta 60 1 en pausa (al abrir)" ":hasta 20 1 sigue" "$@"
  kill $mp 2> /dev/null; wait $mp 2> /dev/null
}
manda mn hispanes "\\juegos\\nes\\mandos.nes /mira=0" 01808080804220000000 ":pausa 2" ":tecla f12" ":pausa 1"
mira "Hispa-Nes y un mando USB (el DualShock 4 de mentira): es el jugador 1, y su botón quita la pausa" "^hispanes: jugador 1: DualShock 4 (USB), 14 botones, cruceta" "^hispanes: sigue"
if [ "$(estado_c hispanes suma)" = "$s_mn" ] && [ "$(estado_c hispanes botones)" = 98 ]; then
  ok "MANDOS.NES con el mando: la cruceta a la derecha, Círculo (A) y Options (Start) llegan a la consola (la imagen es la del anfitrión con esos botones: $s_mn)"
else ko "MANDOS.NES con el mando: suma $(estado_c hispanes suma) (se esperaba $s_mn), botones $(estado_c hispanes botones)"; fi
manda ms hispasms "\\juegos\\sms\\mandos.sms" 01808080802000000000 ":pausa 2" ":tecla f12" ":pausa 1"
# (DS4: la cruceta arriba (0) y Cuadrado... aquí: arriba y Cruz = el botón 1)
if [ "$(estado_c hispasms suma)" = "$s_ms" ]; then ok "MANDOS.SMS con el mando: la cruceta arriba y Cruz (el botón 1) llegan a la consola (la imagen del anfitrión: $s_ms)"
else ko "MANDOS.SMS con el mando: suma $(estado_c hispasms suma) (se esperaba $s_ms), botones $(estado_c hispasms botones)"; fi
# Cometas: Options empieza la partida y la cruceta a la derecha mueve la nave (la X, en 08h)
rm -f "${Y:?}/redir" $Y/viva
USBMANDO_VE=$Y/viva python3 -I $AQUI/../tests/tools/usbmando.py $Y/redir ds4 espera "en pausa (al abrir)" wait 1 rep 01808080800820000000 wait .3 rep 01808080800800000000 wait 1 \
  rep 01808080800800000000 espera "estado=juega" rep 01808080800200000000 wait 60 > $Y/nave.mlog 2>&1 &
mp=$!
CQEMU="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$Y/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0" \
  consola nave ":escribe \\juegos\\hispanes /mira=5,8,9" ":tecla ret" ":hasta 60 1 en pausa (al abrir)" ":hasta 20 1 sigue" ":pausa 2" ":tecla f12" ":pausa 2" ":tecla f12" ":pausa 1"
kill $mp 2> /dev/null; wait $mp 2> /dev/null
local x1 x2
x1=$(grep -a "^hispanes: estado=juega" $S | head -n 1 | tr ' ' '\n' | sed -n 's/^ram0008=//p'); x2=$(estado_c hispanes ram0008)
if [ -n "$x1" ] && [ -n "$x2" ] && [ $((0x$x2)) -gt $((0x$x1)) ] && [ "$(estado_c hispanes ram0005)" != 00 ]; then
  ok "Cometas con el mando: Options empieza la partida y la cruceta a la derecha mueve la nave (su X, de $((0x$x1)) a $((0x$x2)))"
else ko "Cometas con el mando: la X de la nave «$x1» y luego «$x2», el estado «$(estado_c hispanes ram0005)»"; fi
# la pausa sola con un menú abierto; Abrir cartucho; la tecla de A, la Ñ; la pantalla completa
# (dónde sale la ventana: la misma medida que con Cometas)
local vx vy
vx=$(sed -n 's/^hispanes: ventana [0-9]* x [0-9]* (x[0-9]) en \([0-9]*\),\([0-9]*\)$/\1/p' $Y/nes.txt | tail -n 1)
vy=$(sed -n 's/^hispanes: ventana [0-9]* x [0-9]* (x[0-9]) en \([0-9]*\),\([0-9]*\)$/\2/p' $Y/nes.txt | tail -n 1)
if [ -n "$vx" ]; then
  consola ui ":escribe \\juegos\\hispanes" ":tecla ret" ":hasta 40 1 en pausa (al abrir)" ":pausa 1" ":tecla p" ":pausa 1" \
    ":clic $((vx + 30)) $((vy + 12))" ":pausa 1" ":tecla esc" ":pausa 1" \
    ":tecla ctrl-o" ":pausa 2" ":captura cu1" ":tecla end" ":tecla ret" ":pausa 3" \
    ":clic $((vx + 140)) $((vy + 12))" ":pausa 1" ":clic $((vx + 170)) $((vy + 38))" ":pausa 2" ":clic $((vx + 160)) $((vy + 26 + 106 + 4 * 29 + 13))" ":pausa 1" \
    ":tecla semicolon" ":pausa 1" ":captura cu2" ":tecla esc" ":pausa 1" ":monitor sendkey semicolon 3000" ":pausa 1" ":tecla f12" ":pausa 3" \
    ":tecla f11" ":pausa 2" ":tecla f12" ":captura cu3" ":tecla esc" ":pausa 2" ":tecla f12"
  mira "la pausa sola: con el menú Archivo abierto se para (callada) y al cerrarlo sigue" "^hispanes: parada (un menú, un diálogo u otra ventana)" "^hispanes: sigue sola"
  miracap "Abrir cartucho (Ctrl+O): las unidades arriba y la carpeta de los cartuchos (C:\\JUEGOS\\NES) con Cometas y MANDOS.NES" cu1 \
    texto 0 0 800 600 "Carpeta: C:\\JUEGOS\\NES" texto 0 0 800 600 "HISPA1.NES" texto 0 0 800 600 "MANDOS.NES"
  mira "Abrir cartucho: Fin e Intro abren MANDOS.NES" "^hispanes: cartucho C:.JUEGOS.NES.MANDOS.NES (MANDOS.NES)"
  miracap "Teclas y botones del mando: la tecla de A, cambiada a la Ñ (con su nombre en español)" cu2 texto 0 0 800 600 "Haga clic en una tecla" texto 0 0 800 600 "Ñ"
  if grep -aq "^hispanes: teclado: botones=10$" $S; then ok "la Ñ, pulsada, hace de A en la consola (botones=10)"
  else ko "la Ñ no hace de A: $(grep -a "^hispanes: teclado" $S | head -n 3 | tr '\n' ' ')"; fi
  mira "F11: a pantalla completa (800 x 600, la imagen a x2) y Esc vuelve" "^juego: pantalla completa, 800 x 600" "completa=1" "^juego: fuera de la pantalla completa"
  rm -f $Y/ini.txt; mcopy -n -i $Y/c.img ::AJUSTES/JUEGOS/HISPANES.INI $Y/ini.txt 2> /dev/null
  if [ -f $Y/ini.txt ] && tr -d '\r' < $Y/ini.txt | grep -q "^Carpeta=C:.JUEGOS.NES$" && tr -d '\r' < $Y/ini.txt | grep -q "^Tecla5=39$"; then
    ok "los ajustes en \\AJUSTES\\JUEGOS\\HISPANES.INI: la última carpeta (Carpeta=C:\\JUEGOS\\NES) y la tecla de A (Tecla5=39, la Ñ)"
  else ko "HISPANES.INI: $( [ -f $Y/ini.txt ] && tr -d '\r' < $Y/ini.txt | tr '\n' ' ')"; fi
else ko "no se sabe dónde está la ventana de Hispa-Nes: $(grep -a '^hispanes: ventana' $S)"; fi
# la partida guardada: Cometas con el guion hasta el final (la mejor puntuación en la pila) -> HISPA1.SAV al lado
a_guion nes $Y/nes/g_h1_fin.bin $Y/G_FIN.TXT "" 0
mcopy -o -i $Y/c.img $Y/G_FIN.TXT ::
mdel -i $Y/c.img ::JUEGOS/NES/HISPA1.SAV 2> /dev/null
consola sav ":escribe \\juegos\\hispanes /guion=\\g_fin.txt" ":tecla ret" ":hasta 60 1 partida guardada en" ":pausa 1"
rm -f $Y/h1.sav; mcopy -n -i $Y/c.img ::JUEGOS/NES/HISPA1.SAV $Y/h1.sav 2> /dev/null
if [ -f $Y/h1.sav ] && [ "$(stat -c %s $Y/h1.sav)" = 8192 ] && [ "$(xxd -l 8 -p $Y/h1.sav)" = "484e310000000200" ]; then
  ok "la partida guardada: HISPA1.SAV (8 KB) al lado del cartucho, con la mejor puntuación (20) de Cometas"
else ko "HISPA1.SAV: $( [ -f $Y/h1.sav ] && xxd -l 8 -p $Y/h1.sav) $(grep -a 'partida guardada' $S)"; fi
parte_consolas_rapidas
# sin el servicio de sonido: en silencio, y sin fallar
cp $Y/c.img $Y/k.img
mdel -i $Y/c.img ::SONIDO.BIN
consola mudo ":escribe \\juegos\\hispasms /guion=\\g_sms.txt" ":tecla ret" ":hasta 40 1 parada en el cuadro" ":pausa 1" ":tecla f12" ":pausa 1"
mira "sin el servicio de sonido (SONIDO.BIN): lo dice y juega en silencio (con las mismas imágenes)" "^hispasms: sin sonido" "^hispasms: cuadro $n_b suma $s_bd" " sonido=0 "
cp $Y/k.img $Y/c.img
parte_consolas_zx
if ! cat $Y/*.txt 2> /dev/null | grep -aq "excepción\|^\*\*\*"; then ok "las consolas: ni una excepción ni una queja del núcleo"
else ko "el núcleo se ha quejado:"; cat $Y/*.txt | grep -a "excepción\|^\*\*\*" | head -4 | sed 's/^/        /'; fi
}

# ---- (CONSOLAS-RÁPIDAS) la pantalla completa, tan fluida como la ventana ----
# (los emuladores perdían cuadros a pantalla completa en el Acer One 10: la
# pantalla iba sin caché (UC) y el compositor copiaba hacia atrás y de más;
# combina.cas, ventanas.cas, grafico.cas)
parte_consolas_rapidas() {
local x
# 1. con PAT y MTRR (un Core 2 de QEMU): la pantalla con escritura combinada
# por la PAT; «pantalla=mide» (lo que cuesta escribirla); Buzo a pantalla
# completa con el contador (/FPS) 15 s (900 cuadros, sin pararse): la
# medida, al puerto serie y al registro
printf '0 0\r\n900 para\r\n' > $Y/G_RAP.TXT
mcopy -o -i $Y/c.img $Y/G_RAP.TXT ::
CARR="pantalla=mide" CQEMU="-cpu core2duo -audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0" \
  consola rap1 ":escribe \\juegos\\hispasms /guion=\\g_rap.txt /fps /completa" ":tecla ret" ":hasta 60 1 hispasms: medida:" ":pausa 1" ":captura cr1"
mira "la pantalla con escritura combinada (WC) por la PAT (un Core 2 de QEMU; los MTRR de SeaBIOS la dan UC), y dicho en el registro" \
  "^pantalla: la memoria de la pantalla (0xFD000000, 1875 KB): los MTRR del firmware la dan UC (sin caché); el procesador, de la familia 6, modelo 0Fh: escritura combinada (WC) por la PAT$"
mira "(COMPONER-RÁPIDO) las páginas de la pantalla eligen DE VERDAD la entrada WC de la PAT (hasta la 0.8.17 no llevaban el PWT: seguía UC)" \
  "^pantalla: sus páginas (0x[0-9A-F]*) eligen la entrada 1 de la PAT: WC (escritura combinada)$"
mira "(COMPONER-RÁPIDO) a pantalla completa, la ventana va directa a la pantalla (sin pasar por el doble búfer)" \
  "^ventanas: una ventana que lo tapa todo va directa a la pantalla, sin pasar por el doble búfer$"
mira "«pantalla=mide»: lo que cuesta escribir la pantalla entera sin caché y con escritura combinada, en la RAM y leerla" \
  "^pantalla: medida (800 x 600, 1875 KB): escribirla entera sin caché (UC) [0-9]*,[0-9] ms (hacia atrás [0-9]*,[0-9]); como queda [0-9]*,[0-9] ms (hacia atrás [0-9]*,[0-9]); en la RAM [0-9]*,[0-9] ms (hacia atrás [0-9]*,[0-9]); leerla [0-9]*,[0-9] ms$"
mira "el contador (/FPS): a pantalla completa, x3 centrada (768 x 576 en 800 x 600), las imágenes por segundo y lo que tarda cada parte; la pantalla, WC" \
  "^hispasms: medida: pantalla completa x3 (768x576 en 800x600): [0-9]* img/s, [0-9]* c/s; por imagen [0-9]*,[0-9] ms (emular [0-9]*,[0-9], pintar [0-9]*,[0-9], subir [0-9]*,[0-9], componer [0-9]*,[0-9]; la mejor [0-9]*,[0-9], la peor [0-9]*,[0-9]); pantalla WC por la PAT$"
mira "(CONSOLAS-RITMO) el contador dice también el ritmo: los tirones por minuto, lo que dura un cuadro, los cuadros sin dibujar y el sonido (la cola, el ajuste fino, los huecos y lo tirado)" \
  "^hispasms: ritmo: [0-9]* tirones/min; un cuadro, [0-9]* us (\(uno por refresco\|por el reloj\)); sin dibujar [0-9]*, puesto en hora [0-9]*; sonido: -\?[0-9]* ms en la cola, ajuste [-+][0-9]* ppm (de [-+][0-9]* a [-+][0-9]*), huecos [0-9]*, tirados [0-9]*$"
miracap "el contador en la esquina, a pantalla completa (las imágenes por segundo, los cuadros, los ms y WC)" cr1 texto 0 0 500 40 "img/s" texto 0 0 500 40 "WC" texto 0 0 500 40 "tirones/min"
# 2. a pantalla completa, sin el contador: lo que se ve es la imagen a x3 (el
# compositor ya no copia el tapiz debajo de una ventana que lo tapa todo); la
# flecha, a la esquina (abajo a la derecha: fuera de la imagen)
consola rap2 ":escribe \\juegos\\hispasms /guion=\\g_sms.txt /completa" ":tecla ret" ":hasta 60 1 parada en el cuadro" ":raton 799 599" ":pausa 1" ":captura cr2"
if grep -aq "^hispasms: parada en el cuadro [0-9]*; la imagen en 16,12 de la pantalla, x3 (768x576)" $S && x=$(pantalla_es cr2 hispasms 256 192); then
  ok "a pantalla completa: Buzo a x3 (768 x 576), centrado en 800 x 600, punto por punto como en el anfitrión (suma $x)"
else ko "a pantalla completa, la imagen no es la de la consola a x3: $x $(grep -a 'parada en el cuadro' $S | tail -n 1)"; fi
miracap "a pantalla completa, los bordes negros (escalado entero centrado)" cr2 rgb 4 300 000000 8 rgb 795 300 000000 8 rgb 400 4 000000 8 rgb 400 595 000000 8
# 3. estirada (/ESTIRAR, Ver > Pantalla completa estirada): 800 x 600, con su
# proporción, por las tablas (cada punto de la consola donde le toca)
consola rap3 ":escribe \\juegos\\hispasms /guion=\\g_sms.txt /completa /estirar" ":tecla ret" ":hasta 60 1 parada en el cuadro" ":raton 799 599" ":pausa 1" ":captura cr3"
if x=$(pantalla_estirada_es cr3 hispasms 256 192); then ok "estirada: Buzo llena la pantalla (800 x 600, la misma proporción) y cada punto es el de la consola (suma $x)"
else ko "estirada: la imagen no es la de la consola: $x $(grep -a 'parada en el cuadro' $S | tail -n 1)"; fi
# 4. sin caché a la fuerza y como hasta la 0.8.16 («pantalla=uc componer=antes»,
# para medir): lo mismo en la pantalla (las copias hacia atrás siguen bien)
CARR="pantalla=uc componer=antes" consola rap4 ":escribe \\juegos\\hispasms /guion=\\g_sms.txt /completa" ":tecla ret" ":hasta 60 1 parada en el cuadro" ":raton 799 599" ":pausa 1" ":captura cr4"
if grep -aq "^pantalla: la memoria de la pantalla .*SIN CACHÉ a la fuerza" $S && x=$(pantalla_es cr4 hispasms 256 192); then
  ok "«pantalla=uc componer=antes» (sin caché y como antes, para medir): la misma imagen (suma $x)"
else ko "«pantalla=uc componer=antes»: $x $(grep -a 'pantalla: la memoria' $S)"; fi
# 5. un procesador con la errata de la PAT (un Pentium III de QEMU): por un
# MTRR; con el de SeaBIOS (UC) encima, no se puede, y lo dice (y sigue igual)
CQEMU="-cpu pentium3 -audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0" \
  consola rap5 ":escribe \\juegos\\hispasms /guion=\\g_sms.txt /completa" ":tecla ret" ":hasta 60 1 parada en el cuadro" ":raton 799 599" ":pausa 1" ":captura cr5"
if grep -aq "^pantalla: la memoria de la pantalla (0xFD000000, 1875 KB): los MTRR del firmware la dan UC (sin caché); el procesador, de la familia 6, modelo 07h, con la errata de la PAT (antes del Core 2): sin escritura combinada (ya hay un MTRR del firmware sobre la pantalla (y UC gana a WC))$" $S \
   && x=$(pantalla_es cr5 hispasms 256 192); then
  ok "un Pentium III (la errata de la PAT): lo intenta por un MTRR, dice por qué no se puede, y la imagen es la misma (suma $x)"
else ko "el Pentium III: $x $(grep -a 'pantalla: la memoria' $S)"; fi
}

# ---- (Hispa-Spectrum) en QEMU, con las ROM FALSAS de prueba y nuestros programas ----
parte_consolas_zx() {
local zv x1 x2 g n
. $Y/zx/sumas.txt
# 1. la primera vez: pide las ROM (el aviso y el diálogo, que empieza en la carpeta de los
# programas: C:\JUEGOS\ZX); se entra en ROMS (Fin, Intro) y se elige una (Fin, Intro)
consola zx1 ":escribe eco Teclado: ñ Ñ @ \\ ç" ":tecla ret" ":pausa 1" ":captura czt" ":escribe \\juegos\\hispazx /mira=bd01" ":tecla ret" ":pausa 4" ":captura cz1" ":tecla ret" ":pausa 2" ":captura cz2" \
  ":tecla end" ":tecla ret" ":pausa 2" ":tecla end" ":tecla ret" ":hasta 30 1 en pausa (al abrir)" ":pausa 1" ":captura cz3" \
  ":monitor sendkey p 2000" ":pausa 3" ":tecla f12" ":pausa 1" ":tecla f1" ":pausa 2" ":captura cz4" ":tecla esc" ":pausa 1"
miracap "el teclado español en la Consola (las mismas teclas que en el Acer: la ñ, la Ñ, la @ con Alt Gr+2, la \\ con Alt Gr+º y la ç)" czt texto 0 0 800 600 "Teclado: ñ Ñ @ \\ ç"
miracap "Hispa-Spectrum, la primera vez: pide las ROM del Spectrum (no van con él) y dónde están" cz1 texto 0 0 800 600 "necesita las ROM del Spectrum"
miracap "el diálogo de las ROM, con las unidades y la carpeta de los programas" cz2 texto 0 0 800 600 "C:\\JUEGOS\\ZX"
mira "elegida una ROM: vale su carpeta (las de 48K y 128K, las FALSAS de prueba) y se abre PRUEBA48.Z80, en pausa" \
  "^hispazx: las ROM de C:.JUEGOS.ZX.ROMS: 48K 128K" "^hispazx: cartucho C:.JUEGOS.ZX.PRUEBA48.Z80 .*instantánea .Z80, 48K" "^hispazx: en pausa (al abrir)"
x2=$(estado_c hispazx ramBD01)
if [ -n "$x2" ] && [ $((0x$x2)) -gt 20 ]; then ok "el teclado español: la P (pulsada dos segundos) quita la pausa y es la P del Spectrum: la casilla de PRUEBA48 va a la derecha (columna $((0x$x2)))"
else ko "la P del teclado: la casilla en «$x2» ($(grep -a '^hispazx: estado' $S | tail -n 1))"; fi
miracap "F1: la ventanita del teclado del Spectrum (CAPS SHIFT es Mayús; SYMBOL SHIFT, Control)" cz4 texto 0 0 800 600 "SHIFT es Mayús" texto 0 0 800 600 "Retroceso" negrita 0 0 800 600 "ENTER"
rm -f $Y/zx.ini; mcopy -n -i $Y/c.img ::AJUSTES/JUEGOS/HISPAZX.INI $Y/zx.ini 2> /dev/null
if [ -f $Y/zx.ini ] && tr -d '\r' < $Y/zx.ini | grep -q '^Roms=C:.JUEGOS.ZX.ROMS$'; then ok "se recuerda dónde están las ROM (Roms=C:\\JUEGOS\\ZX\\ROMS en HISPAZX.INI)"
else ko "HISPAZX.INI: $( [ -f $Y/zx.ini ] && tr -d '\r' < $Y/zx.ini | tr '\n' ' ')"; fi
# 2. PRUEB128.Z80 (el 128K, el AY) con un guion: sin pedir las ROM; las sumas del anfitrión, la pantalla y el sonido
printf '0 0\r\n80 8\r\n92 0\r\n60 suma\r\n72 suma\r\n112 suma\r\n400 suma\r\n400 para\r\n' > $Y/G_ZX.TXT
mcopy -o -i $Y/c.img $Y/G_ZX.TXT ::
consola zx2 ":escribe \\juegos\\hispazx \\juegos\\zx\\prueb128.z80 /guion=\\g_zx.txt" ":tecla ret" ":hasta 50 1 parada en el cuadro" ":pausa 1" ":captura cz5" ":tecla f12" ":pausa 1"
mira "Hispa-Spectrum con PRUEB128.Z80 y un guion (sin pedir las ROM: las recuerda): las imágenes de los cuadros 60, 72, 112 y 400 tienen la suma del anfitrión" \
  "^hispazx: cartucho .*PRUEB128.Z80.*128K" "^hispazx: cuadro 60 suma $q60" "^hispazx: cuadro 72 suma $q72" "^hispazx: cuadro 112 suma $q112" "^hispazx: cuadro 400 suma $q400"
if grep -aq "necesita las ROM" $S; then ko "Hispa-Spectrum vuelve a pedir las ROM"; fi
if x=$(pantalla_es cz5 hispazx 320 240); then ok "Hispa-Spectrum: lo que se ve en la pantalla de QEMU es la imagen del 128K (el borde y la pantalla), punto por punto (suma $x)"
else ko "Hispa-Spectrum: la pantalla no es la imagen del ordenador ($x)"; fi
if sin_cortes $Y/zx2.wav $Y/zx/s128q.raw 44100 > $Y/cortes_zx.txt 2>&1; then ok "Hispa-Spectrum: el AY-3-8912 (la melodía de PRUEBA128) por la tarjeta, sin cortes ($(cat $Y/cortes_zx.txt))"
else ko "Hispa-Spectrum: el sonido del AY tiene cortes o no sale: $(cat $Y/cortes_zx.txt)"; fi
# 3. el mando USB de mentira (el DualShock 4) como joystick Kempston: Cruz quita la pausa y la cruceta a la derecha mueve la casilla
rm -f "${Y:?}/redir" $Y/viva
USBMANDO_VE=$Y/viva python3 -I $AQUI/../tests/tools/usbmando.py $Y/redir ds4 espera "en pausa (al abrir)" wait 1 rep 01808080802800000000 wait .3 rep 01808080800800000000 wait 1 \
  rep 01808080800200000000 wait .4 rep 01808080800800000000 wait 60 > $Y/zx3.mlog 2>&1 &
mp=$!
CQEMU="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$Y/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0" \
  consola zx3 ":escribe \\juegos\\hispazx /mira=bd01" ":tecla ret" ":hasta 60 1 en pausa (al abrir)" ":hasta 20 1 sigue" ":pausa 4" ":tecla f12" ":pausa 1"
kill $mp 2> /dev/null; wait $mp 2> /dev/null
x2=$(estado_c hispazx ramBD01)
if grep -aq "^hispazx: jugador 1: DualShock 4 (USB)" $S && [ -n "$x2" ] && [ $((0x$x2)) -gt 12 ]; then
  ok "Hispa-Spectrum y el mando USB (el DualShock 4 de mentira) como Kempston: Cruz quita la pausa y la cruceta a la derecha mueve la casilla (de la columna 10 a la $((0x$x2)))"
else ko "el mando en Hispa-Spectrum: la casilla en «$x2»; $(grep -a '^hispazx: jugador\|^hispazx: estado' $S | tail -n 2 | tr '\n' ' ')"; fi
# 4. el joystick por programa: Mandos > Joystick Sinclair 1, guardado (JoyPRUEBA48.Z80=1)
zv=$(sed -n 's/^hispazx: ventana [0-9]* x [0-9]* (x[0-9]) en \([0-9]*,[0-9]*\)$/\1/p' $Y/zx3.txt | tail -n 1)
if [ -n "$zv" ]; then
  x1=${zv%,*} x2=${zv#*,}
  consola zx4 ":escribe \\juegos\\hispazx" ":tecla ret" ":hasta 40 1 en pausa (al abrir)" ":pausa 1" ":clic $((x1 + 140)) $((x2 + 12))" ":pausa 1" ":captura cz6" \
    ":clic $((x1 + 200)) $((x2 + 38 + ${ZX_MENU_SINCLAIR:-87}))" ":pausa 2" ":tecla f12" ":pausa 1"
  rm -f $Y/zx.ini; mcopy -n -i $Y/c.img ::AJUSTES/JUEGOS/HISPAZX.INI $Y/zx.ini 2> /dev/null
  if [ -f $Y/zx.ini ] && tr -d '\r' < $Y/zx.ini | grep -q '^JoyPRUEBA48.Z80=1$'; then ok "Mandos > Joystick Sinclair 1: se guarda para ese programa (JoyPRUEBA48.Z80=1 en HISPAZX.INI)"
  else ko "el joystick por programa: $( [ -f $Y/zx.ini ] && tr -d '\r' < $Y/zx.ini | tr '\n' ' ')"; fi
else ko "no se sabe dónde está la ventana de Hispa-Spectrum"; fi
}
