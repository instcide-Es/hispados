# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_multimedia.sh - la parte 63 (SOLO=multimedia: la API multimedia de
# Hispa-Pentium, docs/MULTIMEDIA.md) de pruebas.sh, que lee este archivo («.»):
# la función parte_multimedia, con los ayudantes de pruebas.sh (ok, ko, mira) y
# sus carpetas ($AQUI, $P, $G).
#
# MMPRUEBA.EXE (tests/progs/mmprueba.c), un programa de Windows, mide y lo dice
# por el puerto serie («MM ...», con HISPA32=TRAZA). Se corre dos veces:
#  1. con HD Audio y la VGA de QEMU con «retrace=precise» (el bit 3 de 3DAh
#     sigue al refresco de verdad): el núcleo ve el retrazo y lo usa;
#  2. con AC'97 y la VGA de siempre (el bit cambia en cada lectura: no vale):
#     el núcleo presenta a ritmo fijo (60 Hz) y lo dice.
# En las dos: el reloj (QueryPerformanceCounter a 1 MHz, sin ir hacia atrás y
# con GetTickCount), Sleep(1) y Sleep(3) con timeBeginPeriod(1) (y de tic en
# tic sin él), el cursor de DirectSound al ritmo de lo que suena (44.100
# octetos por segundo), Flip y WaitForVerticalBlank esperando al refresco, y
# las teclas que se pulsan mientras el programa no mira (lee cada segundo):
# por DirectInput y por GetMessageTime llegan con la hora en que se pulsaron
# (crecen, no pasan de ahora, y entre una y otra va lo que hubo de verdad:
# lo que dice el reloj de aquí al mandarlas, «:reloj» de probar.sh).
# Y 3. un mando USB HID (el DualShock 4 de mentira de tests/tools/usbmando.py
# por el usb-redir de QEMU, en el xHCI): el núcleo lo reconoce por su
# descriptor de informe (usbhid.cas, hiddesc.cas), joyGetPosEx (WINMM) ve sus
# ejes, sus botones y su cruceta, y sus cambios llegan a la cola de sucesos con
# hora (MMPRUEBA /MANDO).

# mm_corre NOMBRE VGA DISPOSITIVOS: MMPRUEBA en el escritorio; lo del puerto
# serie a $Y/NOMBRE.txt y las horas de las teclas a $Y/NOMBRE.reloj
mm_corre() {
  local n=$1 vga=$2 dev=$3
  rm -f "${Y:?}/$n.reloj" "$Y/$n.wav"
  CAPTURAS=$G DISCO=$Y/mm.img ARRANQUE=escritorio MODULOS= MEMORIA=128 VGA="$vga" RELOJ_A=$Y/$n.reloj \
    QEMU_MAS="-audiodev wav,id=snd0,path=$Y/$n.wav $dev" \
    $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 6" ":doble 60 186" ":pausa 4" ":escribe \\PRUEBAS\\MMPRUEBA" ":tecla ret" \
    ":hasta 90 1 MM teclas: listo" ":pausa 1.5" \
    ":reloj t1" ":tecla a" ":pausa 0.2" ":reloj t2" ":tecla s" ":pausa 0.2" ":reloj t3" ":tecla d" ":pausa 0.6" \
    ":reloj t4" ":tecla f" ":pausa 0.9" ":reloj t5" ":tecla g" ":pausa 0.5" \
    ":monitor mouse_move 20 0" ":pausa 0.3" ":monitor mouse_move 20 0" ":pausa 0.3" ":monitor mouse_move 0 15" ":hasta 40 1 MM fin" ":pausa 1" > $Y/$n.sal 2>&1
  tr -d '\r' < $Y/$n.sal > $Y/$n.txt
  S=$Y/$n.txt
}

# el valor de «clave=» en la línea «MM qué: ...»
mm_valor() { grep -a "MM $1: " $S | tail -n 1 | tr ' ' '\n' | sed -n "s/^$2=//p" | tr -d ','; }
mm_lista() { grep -a "MM $1: " $S | tail -n 1 | tr ' ' '\n' | sed -n "s/^$2=//p"; }

# mm_mira NOMBRE «de qué» VERDAD(1/0): lo que tiene que decir cada corrida
mm_mira() {
  local n=$1 que=$2 verdad=$3 v a b c d hz per esp fm tt dd mm i ok_t mal
  if ! grep -aq "MM fin" $S; then
    ko "$que: MMPRUEBA no ha acabado: $(grep -a "MM \|excepción\|\*\*\*\|LLAMA A" $S | tail -n 3 | tr '\n' ' ')"
    return
  fi
  # 1. el reloj
  a=$(mm_valor reloj frecuencia); b=$(mm_valor reloj atras); c=$(mm_valor reloj qpc_ms); d=$(mm_valor reloj tick_ms)
  if [ "$a" = 1000000 ] && [ "$b" = 0 ] && [ -n "$c" ] && [ $((c > d ? c - d : d - c)) -le 20 ]; then
    ok "$que: el reloj en µs (QueryPerformanceCounter a 1 MHz): 20.000 lecturas sin ir hacia atrás; 300 ms son $c ms (GetTickCount: $d)"
  else ko "$que: el reloj: frecuencia $a, $b veces hacia atrás, $c ms frente a $d ms de GetTickCount"; fi
  # 2. dormir
  a=$(mm_valor dormir s1_media); b=$(mm_valor dormir s1_max); c=$(mm_valor dormir s3_media); d=$(mm_valor dormir grueso_media)
  if [ -n "$a" ] && [ $a -ge 900 ] && [ $a -le 2500 ] && [ $b -le 6000 ] && [ $c -ge 2900 ] && [ $c -le 4500 ] && [ $d -ge 8000 ]; then
    ok "$que: dormir fino: con timeBeginPeriod(1), Sleep(1) duerme $a µs de media (como mucho $b) y Sleep(3), $c µs; sin pedirlo, de tic en tic ($d µs)"
  else ko "$que: dormir: Sleep(1) $a µs (máx. $b), Sleep(3) $c µs, sin timeBeginPeriod $d µs"; fi
  # 3. el sonido
  a=$(mm_valor sonido ritmo); b=$(mm_valor sonido atras); c=$(mm_valor sonido adelanto_min_ms); d=$(mm_valor sonido adelanto_max_ms)
  if [ -n "$a" ] && [ $a -ge 41000 ] && [ $a -le 47500 ] && [ "$b" = 0 ] && [ $c -ge 5 ] && [ $d -le 400 ]; then
    ok "$que: DirectSound: el cursor de lectura (lo que sale por el DAC) avanza a $a octetos por segundo (44.100 los de verdad), sin ir hacia atrás; el de escritura, de $c a $d ms por delante"
  else ko "$que: DirectSound: $a octetos por segundo (44.100), $b veces hacia atrás (la primera, $(mm_valor sonido atras_oct) octetos a los $(mm_valor sonido atras_ms) ms), el de escritura de $c a $d ms por delante"; fi
  # 4. el refresco
  v=$(mm_valor refresco verdad); per=$(mm_valor refresco periodo_us); esp=$(mm_valor refresco espera_media_us)
  fm=$(mm_valor refresco flip_media_us); hz=$(mm_valor refresco hz)
  if [ "$verdad" = 1 ]; then
    if [ "$v" = 1 ] && [ -n "$per" ] && [ $per -ge 8000 ] && [ $per -le 50000 ] && [ $((esp * 100)) -ge $((per * 85)) ] && [ $((esp * 100)) -le $((per * 115)) ] \
       && [ $((fm * 100)) -ge $((per * 85)) ]; then
      ok "$que: el refresco de verdad (el retrazo de la VGA, 3DAh): $hz Hz (un cuadro: $per µs); WaitForVerticalBlank espera $esp µs y Flip, $fm µs de media"
    else ko "$que: el refresco de verdad: verdad=$v, periodo $per µs, WaitForVerticalBlank $esp µs, Flip $fm µs, $hz Hz"; fi
    mira "$que: el núcleo dice en el registro que usa el retrazo de verdad" "multimedia: el refresco, con el retrazo de verdad de la VGA (3DAh)"
  else
    if [ "$v" = 0 ] && [ "$per" = 16667 ] && [ -n "$esp" ] && [ $esp -ge 15000 ] && [ $esp -le 19500 ] && [ "$hz" = 60 ] && [ $fm -ge 14000 ]; then
      ok "$que: sin retrazo que valga, a ritmo fijo de 60 Hz (y lo dice: «sin vsync real»): WaitForVerticalBlank espera $esp µs y Flip, $fm µs de media"
    else ko "$que: a ritmo fijo: verdad=$v, periodo $per µs, WaitForVerticalBlank $esp µs, Flip $fm µs, $hz Hz"; fi
    mira "$que: el núcleo dice en el registro que presenta a ritmo fijo" "multimedia: el refresco, a ritmo fijo (60 Hz): la VGA no da un retrazo que valga"
  fi
  # 5. la hora de las teclas: lo que hubo entre una y otra, según el reloj de aquí
  a=$(mm_valor teclas di_n); b=$(mm_valor teclas crecen); c=$(mm_valor teclas cuadran)
  dd=$(mm_lista teclas di_dif); mm=$(mm_lista teclas msg_dif)
  tt=$(awk '$1 ~ /^t[0-9]$/ { if (k++) printf "%d,", ($2 - p) * 1000 + 0.5; p = $2 }' $Y/$n.reloj 2> /dev/null)
  mal=$(awk -v a="$dd" -v b="$tt" -v m="$mm" 'BEGIN { n = split(a, x, ","); split(b, y, ","); k = split(m, z, ",");
      if (n != 5 || k != 5) { print "faltan"; exit }
      for (i = 1; i < n; i++) { if (x[i] - y[i] > 90 || y[i] - x[i] > 90) print "dif" i; if (x[i] - z[i] > 25 || z[i] - x[i] > 25) print "msg" i } }')
  if [ "$a" = 5 ] && [ "$b" = 1 ] && [ "$c" = 1 ] && [ -z "$mal" ]; then
    ok "$que: la hora de los sucesos: cinco teclas pulsadas sin que el programa mire (lee cada segundo) llegan por DirectInput con su hora, que crece y no pasa de ahora; entre una y otra, ${dd%,} ms (al mandarlas: ${tt%,} ms), y GetMessageTime lo mismo (${mm%,})"
  else ko "$que: la hora de los sucesos: $a teclas, crecen=$b, cuadran=$c; DirectInput ${dd%,}, GetMessageTime ${mm%,}; al mandarlas ${tt%,} ms ($mal)"; fi
  a=$(mm_valor raton n); b=$(mm_valor raton crecen); c=$(mm_valor raton cuadran); d=$(mm_valor raton dx); v=$(mm_valor raton dy)
  if [ -n "$a" ] && [ $a -ge 2 ] && [ "$b" = 1 ] && [ "$c" = 1 ] && [ $d -gt 0 ] && [ $v -gt 0 ]; then
    ok "$que: el ratón por DirectInput (relativo, por búfer): $a sucesos con su hora, que crece y no pasa de ahora; lo movido, $d y $v"
  else ko "$que: el ratón por DirectInput: $a sucesos, crecen=$b, cuadran=$c, movido $d y $v"; fi
  if ! grep -aq "excepción\|\*\*\*" $S; then ok "$que: ni una excepción ni una queja del núcleo"
  else ko "$que: el núcleo se ha quejado:"; grep -a "excepción\|\*\*\*" $S | head -4 | sed 's/^/        /'; fi
}

# 3. el mando USB
mm_mando() {
  local r="" i mp
  S=$Y/mando.txt
  for i in $(seq 48); do
    r="$r rep 01808080800800000000 wait .25 rep 01008080800800000000 wait .25 rep 01ff8080800800000000 wait .25 rep 01800080800800000000 wait .25 rep 01808080801200000000 wait .25"
  done
  rm -f "${Y:?}/redir"
  # shellcheck disable=SC2086
  python3 -I $AQUI/../tests/tools/usbmando.py $Y/redir ds4 wait 3 $r > $Y/mando.mlog 2>&1 &
  mp=$!
  CAPTURAS=$G DISCO=$Y/mm.img ARRANQUE=escritorio MODULOS= MEMORIA=128 \
    QEMU_MAS="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$Y/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0" \
    $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 6" ":doble 60 186" ":pausa 4" ":escribe \\PRUEBAS\\MMPRUEBA /MANDO" ":tecla ret" \
    ":hasta 60 1 MM fin" ":pausa 1" > $Y/mando.sal 2>&1
  kill $mp 2> /dev/null
  wait $mp 2> /dev/null
  tr -d '\r' < $Y/mando.sal > $S
  mira "un mando USB HID (DualShock 4 por usb-redir): el núcleo lo reconoce por su descriptor de informe" \
    "^usb: mando de juegos 1 (aparato [0-9]*, 054C:09CC): 6 ejes, 14 botones, con cruceta"
  local l=$(grep -a "MM mando: xmin" $S | tail -n 1)
  # (0.8.16, MANDOS-1) el DualShock 4 va configurado de fábrica, en el orden de dentro (tipo
  # Xbox): su Cuadrado (10h del octeto 5) es la X, el tercer botón (botones=4)
  if echo "$l" | grep -q "xmin=0 xmax=65535 ymin=0 ymax=[0-9]* botones=4 cruceta=4 sucesos=[1-9][0-9]* crecen=1 cuadran=1"; then
    ok "el mando: joyGetPosEx (WINMM, por HispaDXEntrada 2) ve la palanca a los dos lados y arriba, el Cuadrado del DualShock 4 como la X (el tercer botón: de fábrica, en el orden tipo Xbox) y la cruceta a la derecha; y sus cambios, a la cola de sucesos con hora (${l##*sucesos=})"
  else ko "el mando: ${l:-MMPRUEBA /MANDO no dice nada} $(grep -a "MM mando: no hay" $S)"; fi
}

parte_multimedia() {
echo "== (MULTIMEDIA) Hispa-Pentium: la API multimedia (la 250: el reloj en µs, dormir fino, el refresco; los sucesos con hora; lo ya sonado por el DAC) =="
# (MEZCLA-80) sonada.h en el anfitrión: el cursor de lo que suena no va hacia atrás por el
# redondeo, y en bucle un avance de más de media vuelta no se queda clavado (R-3 de Claude 1)
if gcc -std=gnu11 -O1 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined $AQUI/../w32/dx/prueba_sonada.c -o $P/prueba_sonada > $P/psonada-cc.txt 2>&1 \
   && $P/prueba_sonada > $P/psonada.txt 2>&1; then
  ok "(MEZCLA-80) el cursor de lo que suena (WINMM, sonada.h) en el anfitrión con ASan y UBSan: $(tail -n 1 $P/psonada.txt | sed 's/^prueba_sonada: //') (sin retroceder por el redondeo; en bucle, sin quedarse clavado)"
else ko "(MEZCLA-80) prueba_sonada: $(grep -m 3 'MAL\|runtime\|error' $P/psonada-cc.txt $P/psonada.txt | tr '\n' ' ')"; fi
local Y=$P/mm S
mkdir -p $Y $G
export MTOOLS_SKIP_CHECK=1
if ! { python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $Y/semilla.asm > /dev/null && nasm -f bin $Y/semilla.asm -o $Y/SEMILLA.BIN; }; then
  ko "no se compila el núcleo (semilla.cas)"; return
fi
if ! bash $AQUI/nucleo32/sonido/hacer.sh $Y > $Y/hacer.txt 2>&1; then
  ko "nucleo32/sonido/hacer.sh no hace SONIDO.BIN: $(tail -n 2 $Y/hacer.txt)"; return
fi
if ! { bash $AQUI/nucleo32/win32/disco.sh $Y/mm.img > $Y/disco.txt 2>&1 && make -s -C $AQUI/.. build/MMPRUEBA.EXE > $Y/make.txt 2>&1; }; then
  ko "no se puede hacer el disco de los programas de Windows o MMPRUEBA.EXE: $(tail -n 2 $Y/disco.txt $Y/make.txt)"; return
fi
mcopy -o -i $Y/mm.img $AQUI/../build/MMPRUEBA.EXE ::PRUEBAS/
mcopy -o -i $Y/mm.img $Y/SONIDO.BIN $Y/INICIO.WAV $Y/APAGAR.WAV $Y/AVISO.WAV $Y/ERROR.WAV ::
printf 'HISPA32=TRAZA\r\n' > $Y/ENTORNO.TXT
mcopy -o -i $Y/mm.img $Y/ENTORNO.TXT ::WIN32/ENTORNO.TXT
mm_corre hda "std,retrace=precise" "-device intel-hda -device hda-duplex,audiodev=snd0"
mm_mira hda "HD Audio y VGA con retrazo" 1
mm_corre ac97 "std" "-device AC97,audiodev=snd0"
mm_mira ac97 "AC'97 y VGA sin retrazo" 0
mm_mando
}
