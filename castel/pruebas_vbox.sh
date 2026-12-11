# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_vbox.sh - (TABLETA-USB) la parte 77 de pruebas.sh (SOLO=vbox), que
# lee este archivo («.»): la función parte_vbox, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap) y sus carpetas ($AQUI, $P, $G).
#
# El fallo de Carlos (11/12/2026): «Hispa-Pentium en VirtualBox: el ratón ha
# dejado de funcionar». VirtualBox pone por omisión la «Tableta USB» como
# dispositivo apuntador (80EE:0021: un ratón ABSOLUTO, interfaz HID 3/0/0, sin
# protocolo de arranque) y, en cuanto el sistema la configura al enumerarla
# (SET_CONFIGURATION), le manda a ella el ratón y no al PS/2. El núcleo la
# enumeraba y no la atendía (ni teclado, ni ratón relativo, ni mando): la
# flecha no se movía. Con «Ratón PS/2» en VirtualBox, sí. En QEMU no se veía:
# su usb-tablet solo se queda con el ratón cuando el sistema la lee, y las
# pruebas mueven el ratón PS/2 (mouse_move).
#
#   1. La Tableta USB de VirtualBox con su descriptor de verdad
#      (tests/tools/usbmando.py, perfil «vbox», por el usb-redir de QEMU; a
#      las peticiones de la clase HID contesta STALL, como la de verdad), sin
#      nada más que mueva la flecha: el registro la da como «tableta» y el
#      botón secundario en (300, 200), solo por ella, saca el menú del tapiz
#      ahí; un movimiento a la esquina de abajo a la derecha deja la flecha
#      allí (el menú del tapiz se abre en el punto).
#   2. La usb-tablet de QEMU en una OHCI (la de VirtualBox con USB 1.1), una
#      EHCI (USB 2.0) y una xHCI (USB 3.0): solo por la tableta (QMP), el botón
#      secundario saca el menú en su punto, (300, 200). (Con la tableta sin
#      atender, QEMU le da el botón al ratón PS/2: el menú sale en el centro,
#      (400, 300), y no vale: por eso se mira el sitio, no solo el menú.)
#   3. «sintableta» (la reserva): como antes, sin controlador.

parte_vbox() {
echo "== Hispa-Pentium: el ratón en VirtualBox, la Tableta USB (un ratón absoluto) (TABLETA-USB) =="
local X=$P/vbox mp k hc u
rm -rf $X; mkdir -p $X
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
ok "el núcleo (usbhid.cas, hiddesc.cas, raton.cas) compila"

# ---- 1. la Tableta USB de VirtualBox (usbmando.py, perfil vbox) ----
rm -f $X/redir $X/vivo $X/vb.mlog
# 300 x 200 de 800 x 600 en 0-32767: 12288 x 10922; abajo a la derecha: 790 x 590
USBMANDO_LOG=$X/vb.mlog USBMANDO_VE=$X/vivo python3 -I $AQUI/../tests/tools/usbmando.py $X/redir vbox \
  espera "escritorio: en marcha" wait 4 tableta 12288 10922 0 tableta 12288 10922 2 tableta 12288 10922 0 wait 2 > $X/vb.err 2>&1 &
mp=$!
CAPTURAS=$G SERIE_VIVA=$X/vivo MODULOS= MEMORIA=128 ARRANQUE="escritorio" \
  QEMU_MAS="-device qemu-xhci,id=u -chardev socket,id=rd,path=$X/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=u.0" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 90 1 escritorio: en marcha" ":pausa 7" ":captura vb1" ":pausa 1" > $X/vb.sal 2>&1
for k in $(seq 50); do kill -0 "$mp" 2> /dev/null || break; sleep .1; done
[ "$mp" -gt 1 ] && kill "$mp" 2> /dev/null
wait "$mp" 2> /dev/null
tr -d '\r' < $X/vb.sal > $X/vb.txt; S=$X/vb.txt
mira "la Tableta USB de VirtualBox (80EE:0021, 3/0/0): el núcleo la lleva como un ratón absoluto (X e Y de 0 a 32767, 5 botones y la rueda)" \
  "usb: aparato [0-9]*, 80EE:0021, " "^usb: tableta (aparato [0-9]*): un ratón absoluto, X hasta 32767 e Y hasta 32767, 5 botones, rueda de 8 bits" \
  "^usb: la tableta (aparato [0-9]*) dice: x 12288, y 10922, botones 2, rueda 0$"
miracap "y lo que manda llega: el botón secundario en (300, 200), solo por la tableta, saca el menú del tapiz ahí (antes, la flecha ni se movía)" vb1 \
  texto 300 200 450 230 "Configuración" texto 300 225 460 255 "Cambiar el tapiz"
if ! grep -q "excepción\|\*\*\*" $S; then ok "ni una excepción del núcleo (la tableta contesta STALL a SET_IDLE, como la de VirtualBox)"
else ko "hay excepciones:"; grep "excepción\|\*\*\*" $S | head -3 | sed 's/^/        /'; fi

# ---- 2. la usb-tablet de QEMU en OHCI, EHCI y xHCI, solo por QMP ----
for hc in ohci ehci xhci; do
  case $hc in ohci) u="-device pci-ohci,id=u" ;; ehci) u="-device usb-ehci,id=u" ;; xhci) u="-device qemu-xhci,id=u" ;; esac
  CAPTURAS=$G MODULOS= MEMORIA=128 ARRANQUE="escritorio" QEMU_MAS="$u -device usb-tablet,bus=u.0" \
    $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 90 1 escritorio: en marcha" ":pausa 4" ":clicdtab 300 200" ":pausa 1" ":captura vt$hc" > $X/$hc.sal 2>&1
  tr -d '\r' < $X/$hc.sal > $X/$hc.txt; S=$X/$hc.txt
  mira "la usb-tablet de QEMU en una ${hc^^}: la lleva el núcleo" "^usb: tableta (aparato [0-9]*): un ratón absoluto, X hasta 32767 e Y hasta 32767"
  miracap "y solo por ella (${hc^^}), el botón secundario en (300, 200): el menú del tapiz" vt$hc texto 300 200 450 230 "Configuración" texto 300 225 460 255 "Cambiar el tapiz"
done

# ---- 3. «sintableta»: como antes ----
MODULOS= MEMORIA=128 ARRANQUE="escritorio sintableta" QEMU_MAS="-device pci-ohci,id=u -device usb-tablet,bus=u.0" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 90 1 escritorio: en marcha" ":pausa 3" > $X/sin.sal 2>&1
tr -d '\r' < $X/sin.sal > $X/sin.txt; S=$X/sin.txt
if grep -q "usb: aparato [0-9]*, 0627:0001" $S && grep -q "escritorio: en marcha" $S && ! grep -q "^usb: tableta" $S; then
  ok "con «sintableta» en la línea del cargador, la tableta se enumera y se deja sin controlador (como hasta la 0.8.23)"
else ko "«sintableta» no la deja como antes"; grep "usb: \|escritorio: en marcha" $S | head -6 | sed 's/^/        /'; fi
}
