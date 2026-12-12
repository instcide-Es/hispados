#!/bin/bash
# Pruebas de PCMCIA (docs/PCMCIA.md): HSPPCM.SYS, PCMCIA.COM y el arranque
# desde la tarjeta CF (PCMBOOT.SYS y su disquete).
#  1) El simulador (tests/pcmcia/pcic_sim.py, KVM): un PCIC (Intel 82365SL,
#     Cirrus Logic PD6710/PD6722) y tarjetas simuladas (CF con su CIS, un
#     módem): detección, CIS, tensiones, configuración, leer y escribir (con
#     la ñ, comprobado con mtools), meter y sacar en caliente, «quitar con
#     seguridad», el informe; y PCMBOOT entero desde el disquete (su INT 13h,
#     el disco interno corrido a 81h, y cuando no puede, al disquete).
#     Y la tarjeta de RED (Accton EN2216, NE2000): HSPPCM la configura
#     (puertos, IRQ que llega, COR, MAC de los atributos) y HSPRED la usa
#     (envía y recibe, 16 y 8 bits, sin IRQ por sondeo). De punta a punta, con
#     DHCP, PING y DESCARGAR: tests/run_red_tests.sh (ne2k_isa de QEMU).
#     Y los puentes CARDBUS por PCI (un TI PCI1250 como el del HP OmniBook
#     4100): prepararlos (BAR0, 44h, IRQ por ISA), la CF a 3,3 o 5 V por el
#     zócalo, leer y escribir con la ñ, quitarla en caliente, la NE2000 con
#     HSPRED, una CardBus de 32 bits (no se enciende), modo V86 y PCMBOOT.
#     Y la Wi-Fi Lucent WaveLAN (Hermes, tests/pcmcia/wl_sim.py): HSPPCM la
#     prepara (COR en 3E0h, 64 puertos, sin IRQ), HSPRED no la toma y
#     HSPWIFI /AUTO la ve (lo de dentro: tests/run_hermes_tests.sh).
#     Y la 3Com 3C589D (EtherLink III, tests/pcmcia/el3_sim.py): HSPPCM la
#     configura (COR en 10000h, 16 puertos, IRQ con una interrupción de
#     mentira, la MAC de su EEPROM), HSPRED la usa (envía, recibe, la
#     interrupción de flanco, sin IRQ, /INFO con el enlace, /U), por los
#     puentes del ThinkPad 380XD (TI PCI1131 o PCI1250) y de punta a punta:
#     CONFRED (DHCP), PING y DESCARGAR con una «red de casa» simulada.
#  2) QEMU, el disquete PCMCIA en un equipo sin PCMCIA: PCMBOOT lo dice y
#     arranca Hispa-DOS del disquete; HSPPCM no se queda; PCMCIA /INFORME
#     deja A:\PCMCIA.TXT con lo que contestan los puertos; teclado español.
#  3) QEMU, con la imagen de la CF (build/hispa486-cf.img: make
#     pcmcia-medios) en el IDE secundario y el disquete con PCMBIDE.SYS (el
#     PCMBOOT de prueba: la «tarjeta» es ese disco, ya configurado): arranca
#     Hispa-486 desde la «tarjeta» por la INT 13h de PCMBOOT, con el núcleo,
#     Hispa Ventanas y todo lo de verdad: C: es la tarjeta y D: el disco
#     interno; PCMCIA dice PCMBOOT; el informe C:\PCMCIA.TXT; escribir en la
#     C: con la ñ (mtools lo lee en la imagen); teclado español (ñ, \, @).
#  4) La imagen de la CF arranca sola como disco IDE (el escritorio) y sin
#     PCMCIA no deja informe.
#  Sin /dev/kvm se salta la 1; sin la imagen de la CF (ni gcc -m32 para
#  hacerla), la 3 y la 4.
#  5) QEMU, el disquete de la red PCMCIA (tools/mkred_pcmcia.sh) en la CF
#     instalada: A:\INSTALA (dos veces) y el arranque con la «tarjeta» (la
#     ne2k_isa con HSPPCMR.SYS): HSPRED desde AUTOEXEC.BAT, PRUEBRED (DHCP),
#     los registros en C:\ y el teclado español.
# PCMCIA tests: simulator, boot floppy and the CF image.
set -u
cd "$(dirname "$0")/.."
B=${B:-build}
make -s B=$B pcmcia $B/HSPRED.COM $B/HSPWIFI.COM $B/BUSCAR.COM $B/CONFRED.COM $B/PING.COM $B/DESCARGAR.COM $B/KERNEL.SYS $B/COMMAND.COM $B/KEYB.COM $B/UNIDADES.COM $B/EDIT.COM > /dev/null || { echo "make pcmcia falla"; exit 1; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export MTOOLS_SKIP_CHECK=1
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() { if grep -qF -- "$2" "$1"; then ok "$2"; else ko "$2"; fi; }
checkn() { if grep -qF -- "$2" "$1"; then ko "(no debe salir) $2"; else ok "no sale: $2"; fi; }
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.3}"; }
tecla() { local k; for k in "$@"; do mon "sendkey $k" 0.25; done; }
send() { printf '%s\r' "$1"; sleep "${2:-1.5}"; }
txt() { tr -d '\r' < $1 | iconv -f CP437 -t UTF-8 -c > $1.txt; }
salir() { tecla ctrl-esc; sleep 1; tecla up; sleep 0.4; tecla ret; sleep 2; tecla down down; sleep 0.4; tecla ret; sleep 5; }
maquina() {
  local n=$1 tmo=$2; shift 2
  rm -f $T/mon
  setsid timeout $tmo qemu-system-i386 -vga std -display none -serial stdio -monitor unix:$T/mon,server,nowait \
    -parallel none -m 32 -no-reboot "$@" > $T/l$n 2>&1
  txt $T/l$n
}
# el teclado español: REM y ñ, \ (AltGr+º) y @ (AltGr+2)
espanol() { tecla shift-r shift-e shift-m spc semicolon alt_r-grave_accent alt_r-2 shift-semicolon ret; sleep 1.5; }

echo "== PCMCIA =="
echo "-- 1) el simulador (KVM) --"
if [ -r /dev/kvm ] && [ -w /dev/kvm ]; then
  if timeout 900 python3 -I tests/pcmcia/pcic_sim.py $B/HSPPCM.SYS $B/PCMBOOT.SYS $B/PCMCIA.COM $B/bootpcm.bin $B/boot.bin $B/HSPRED.COM > $T/sim.txt 2>&1 \
     && tail -n 1 $T/sim.txt | grep -q '^BIEN'; then
    grep -c '^  ok ' $T/sim.txt | sed 's/^/  OK   el simulador: /; s/$/ comprobaciones/'
  else
    cat $T/sim.txt; ko "el simulador"
  fi
  if timeout 900 python3 -I tests/pcmcia/el3_sim.py $B/HSPPCM.SYS $B/PCMCIA.COM $B/HSPRED.COM $B/CONFRED.COM $B/PING.COM $B/DESCARGAR.COM > $T/el3.txt 2>&1 \
     && tail -n 1 $T/el3.txt | grep -q '^BIEN'; then
    grep -c '^  ok ' $T/el3.txt | sed 's/^/  OK   la 3Com 3C589D (el3_sim): /; s/$/ comprobaciones/'
  else
    cat $T/el3.txt; ko "la 3Com 3C589D (el3_sim)"
  fi
  if timeout 900 python3 -I tests/pcmcia/wl_sim.py $B/HSPPCM.SYS $B/PCMCIA.COM $B/HSPRED.COM $B/HSPWIFI.COM > $T/wl.txt 2>&1 \
     && tail -n 1 $T/wl.txt | grep -q '^BIEN'; then
    grep -c '^  ok ' $T/wl.txt | sed 's/^/  OK   la Wi-Fi Lucent WaveLAN (wl_sim): /; s/$/ comprobaciones/'
  else
    cat $T/wl.txt; ko "la Wi-Fi Lucent WaveLAN (wl_sim)"
  fi
else
  echo "  (sin /dev/kvm: se salta)"
fi

echo "-- 2) el disquete PCMCIA en un equipo sin PCMCIA (QEMU) --"
tools/mkpcmcia.sh disquete > $T/mk.txt 2>&1 || { cat $T/mk.txt; ko "mkpcmcia.sh disquete"; }
cp $B/pcmcia-disquete.img $T/d.img
{ sleep 6; tecla ret            # PCMBOOT: «pulse una tecla» (sin esperar los 15 s)
  sleep 12
  espanol
  send 'ECHO =FIN2=' 1
  mon quit; } | maquina 2 90 -drive file=$T/d.img,format=raw,if=floppy -boot a
check $T/l2.txt "PCMCIA: no hay controlador PCMCIA (82365 o compatible) en 3E0h ni en"
check $T/l2.txt "Informe guardado en A:\\PCMCIA.TXT"
check $T/l2.txt "Prueba de PCMCIA: un momento..."
check $T/l2.txt "Hecho: mande A:\\PCMCIA.TXT"
check $T/l2.txt "REM ñ\\@Ñ"
check $T/l2.txt "=FIN2="
mtype -i $T/d.img ::PCMCIA.TXT 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/inf2.txt
check $T/inf2.txt "No hay controlador de PCMCIA cargado"
check $T/inf2.txt "03E0h: FF FF FF FF"

CF=$B/hispa486-cf.img
if [ ! -s "$CF" ]; then
  if make -s B=$B pcmcia-medios > $T/mkcf.txt 2>&1; then :; else
    echo "  (sin la imagen de la CF: make pcmcia-medios no se puede aquí; se saltan la 3 y la 4)"
    tail -3 $T/mkcf.txt
    rm -rf "$T"; trap - EXIT
    exit $fail
  fi
fi
# el menú de CONFIG.SYS de la CF, sin esperar (la opción por omisión)
sinmenu_cf() {
  mtype -i $T/cf.img@@$OFF ::CONFIG.SYS | sed "s/^MENUDEFAULT=\([A-Z]*\),.*/MENUDEFAULT=\1,0\r/" > $T/c.sys
  mcopy -o -i $T/cf.img@@$OFF $T/c.sys ::CONFIG.SYS
}
OFF=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 0x1C6)[0]*512)' "$CF")

echo "-- 3) arrancar Hispa-486 desde la «tarjeta» con el disquete (PCMBIDE, QEMU) --"
cp $B/pcmcia-disquete.img $T/d.img
mcopy -o -i $T/d.img $B/PCMBIDE.SYS ::PCMBOOT.SYS
cp --sparse=always "$CF" $T/cf.img
sinmenu_cf
# el disco interno: 32 MB con una partición FAT16 y INTERNO.TXT
python3 -I - $T/hd.img <<'EOF'
import struct, sys
n = 32 * 2048
with open(sys.argv[1], 'wb') as o:
    o.truncate(n * 512)
mbr = bytearray(512)
mbr[0x1BE:0x1CE] = struct.pack('<B3sB3sII', 0x80, b'\x01\x01\x00', 0x06, b'\xfe\xff\xff', 63, n - 63)
mbr[510:512] = b'\x55\xaa'
with open(sys.argv[1], 'r+b') as o:
    o.write(mbr)
EOF
mformat -i $T/hd.img@@32256 -T $((32*2048-63)) -h 16 -s 63 -H 63 -v INTERNO :: 2>/dev/null
printf 'El disco interno del equipo.\r\n' > $T/interno.txt
mcopy -i $T/hd.img@@32256 $T/interno.txt ::INTERNO.TXT
{ sleep 40; salir
  send 'ECHO =I3=' 1
  send 'PCMCIA' 2
  send 'UNIDADES' 2
  send 'TYPE D:\INTERNO.TXT' 1.5
  send "$(printf 'ECHO \xa4and\xa3, ca\xa4\xa2n y @> C:\\A\xa5O.TXT')" 2
  send 'DIR C:\ /W' 2
  espanol
  send 'ECHO =FIN3=' 1
  mon quit; } | maquina 3 180 -drive file=$T/d.img,format=raw,if=floppy -drive file=$T/hd.img,format=raw,if=ide,index=0 \
     -drive file=$T/cf.img,format=raw,if=ide,index=2 -boot a
check $T/l3.txt "Hispa Ventanas ha terminado."
check $T/l3.txt "(arranque desde la tarjeta, PCMBOOT)"
check $T/l3.txt "La tarjeta de disco es la unidad C: (ranura 1): el disco del sistema"
check $T/l3.txt "<- de aquí ha arrancado Hispa-DOS"
check $T/l3.txt "El disco interno del equipo."
check $T/l3.txt "REM ñ\\@Ñ"
check $T/l3.txt "=FIN3="
if grep -F "C:  Disco duro interno (disco 1)" $T/l3.txt | grep -qF "de aquí ha arrancado"; then ok "UNIDADES: C: es la tarjeta (disco 1, el de arranque)"; else ko "UNIDADES: C: no es la tarjeta"; fi
check $T/l3.txt "D:  Disco duro (disco 2)"
mtype -i $T/cf.img@@$OFF ::AÑO.TXT 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/ano.txt
check $T/ano.txt "ñandú, cañón y @"
mtype -i $T/cf.img@@$OFF ::PCMCIA.TXT 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/inf3.txt
check $T/inf3.txt "(arranque desde la tarjeta, PCMBOOT)"
check $T/inf3.txt "[PRUEBA] la tarjeta es el disco IDE secundario (170h)."
check $T/inf3.txt "Leídos: "

echo "-- 4) la imagen de la CF, sola como disco IDE --"
cp --sparse=always "$CF" $T/cf.img
sinmenu_cf
{ sleep 35; salir
  send 'ECHO =FIN4=' 1
  mon quit; } | maquina 4 120 -drive file=$T/cf.img,format=raw,if=ide,index=0 -boot c
check $T/l4.txt "Hispa Ventanas ha terminado."
check $T/l4.txt "=FIN4="
if mdir -i $T/cf.img@@$OFF ::PCMCIA.TXT > /dev/null 2>&1; then ko "sin PCMCIA no debe haber C:\\PCMCIA.TXT"; else ok "sin PCMCIA, sin informe (/CALLA)"; fi

echo "-- 5) el disquete de la red PCMCIA (INSTALA.BAT) en Hispa-486 instalado (QEMU) --"
# a) A:\INSTALA en la CF instalada: copia, CONFIG.SYS y AUTOEXEC.BAT con copia;
#    dos veces (la segunda no añade nada). b) Arranque con la «tarjeta»: QEMU
#    no tiene PCMCIA, así que C:\HISPADOS\HSPPCM.SYS se cambia por HSPPCMR.SYS
#    (la ne2k_isa en 300h, IRQ 10, publicada como la de la ranura 1) y el
#    resto es lo del disquete: HSPRED /AUTO desde AUTOEXEC.BAT, PRUEBRED
#    (DHCP de la red de usuario de QEMU) y el teclado español.
tools/mkred_pcmcia.sh $T/red.img > $T/mkred.txt 2>&1 || { cat $T/mkred.txt; ko "mkred_pcmcia.sh"; }
cp --sparse=always "$CF" $T/cf.img
sinmenu_cf
mtype -i $T/cf.img@@$OFF ::CONFIG.SYS > $T/config0.sys
mtype -i $T/cf.img@@$OFF ::AUTOEXEC.BAT > $T/autoexec0.bat
{ sleep 35; salir
  send 'A:\INSTALA' 6
  send 'A:\INSTALA' 6
  send 'ECHO =FIN5A=' 1
  mon quit; } | maquina 5a 150 -drive file=$T/cf.img,format=raw,if=ide,index=0 -drive file=$T/red.img,format=raw,if=floppy -boot c
check $T/l5a.txt "Instalando la red PCMCIA en C:\\HISPADOS ..."
check $T/l5a.txt "CONFIG.SYS: DEVICE=C:\\HISPADOS\\HSPPCM.SYS (copia en C:\\CONFIG.ANT)"
check $T/l5a.txt "AUTOEXEC.BAT: HSPRED al arrancar (copia en C:\\AUTOEXEC.ANT)"
check $T/l5a.txt "Hecho. Saque el disquete, apague el equipo, meta la tarjeta con el cable"
check $T/l5a.txt "=FIN5A="
n=$(grep -c "CONFIG.SYS: DEVICE=" $T/l5a.txt)
if [ "$n" -eq 1 ]; then ok "la segunda vez no vuelve a añadir nada"; else ko "CONFIG.SYS añadido $n veces"; fi
for f in HSPPCM.SYS PCMCIA.COM HSPRED.COM; do
  mcopy -o -i $T/cf.img@@$OFF ::HISPADOS/$f $T/c_$f 2>/dev/null
  if cmp -s $T/c_$f $B/$f; then ok "C:\\HISPADOS\\$f, el nuevo"; else ko "C:\\HISPADOS\\$f no es el nuevo"; fi
done
if mdir -i $T/cf.img@@$OFF ::HISPADOS/HSPRED.ANT > /dev/null 2>&1 && mdir -i $T/cf.img@@$OFF ::HISPADOS/HSPPCM.ANT > /dev/null 2>&1; then ok "los de antes, en .ANT"; else ko "faltan los .ANT"; fi
mtype -i $T/cf.img@@$OFF ::CONFIG.ANT > $T/config1.ant 2>/dev/null
mtype -i $T/cf.img@@$OFF ::AUTOEXEC.ANT > $T/autoexec1.ant 2>/dev/null
if cmp -s $T/config0.sys $T/config1.ant && cmp -s $T/autoexec0.bat $T/autoexec1.ant; then ok "CONFIG.ANT y AUTOEXEC.ANT: los de antes, tal cual"; else ko "las copias .ANT no son los de antes"; fi
mtype -i $T/cf.img@@$OFF ::CONFIG.SYS | tr -d '\r' > $T/config1.sys
if [ "$(tail -1 $T/config1.sys)" = 'DEVICE=C:\HISPADOS\HSPPCM.SYS' ] && [ "$(grep -c HSPPCM.SYS $T/config1.sys)" -eq 1 ]; then ok "CONFIG.SYS: una línea más, al final"; else ko "CONFIG.SYS: $(tail -2 $T/config1.sys)"; fi
mtype -i $T/cf.img@@$OFF ::AUTOEXEC.BAT | tr -d '\r' > $T/autoexec1.bat
if head -1 $T/autoexec1.bat | grep -qF '[RED-PCMCIA]' && [ "$(sed -n 4,\$p $T/autoexec1.bat)" = "$(tr -d '\r' < $T/autoexec0.bat)" ]; then ok "AUTOEXEC.BAT: tres líneas delante y lo de antes igual"; else ko "AUTOEXEC.BAT"; fi
# b) con la «tarjeta» (ne2k_isa) y la red de usuario de QEMU
mcopy -o -i $T/cf.img@@$OFF $B/HSPPCMR.SYS ::HISPADOS/HSPPCM.SYS
{ sleep 40; salir
  send 'PRUEBRED' 25
  espanol
  send 'ECHO =FIN5B=' 1
  mon quit; } | maquina 5b 150 -drive file=$T/cf.img,format=raw,if=ide,index=0 -boot c \
     -netdev user,id=n0,restrict=on -device ne2k_isa,netdev=n0,iobase=0x300,irq=10
check $T/l5b.txt "PCMCIA: red NE2000 (QEMU ne2k_isa) en E/S 0300h, IRQ 10; la usará HSPRED."
check $T/l5b.txt "Tarjeta NE2000 PCMCIA (QEMU ne2k_isa), MAC 52:54:00:12:34:56, IRQ 10"
check $T/l5b.txt "Hispa Ventanas ha terminado."
check $T/l5b.txt "Dirección IP  . . . . : 10.0.2.15"
check $T/l5b.txt "Guardado en C:\\RED.TXT"
check $T/l5b.txt "REM ñ\\@Ñ"
check $T/l5b.txt "=FIN5B="
checkn $T/l5b.txt "[RED-PCMCIA]"
mtype -i $T/cf.img@@$OFF ::RED.TXT 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/red.txt
check $T/red.txt "Bus:             PCMCIA (HSPPCM, ranura 1)"
check $T/red.txt "Dirección IP  . . . . : 10.0.2.15"
mtype -i $T/cf.img@@$OFF ::RED.LOG 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/redlog.txt
check $T/redlog.txt "Tarjeta NE2000 PCMCIA (QEMU ne2k_isa)"
if mdir -i $T/cf.img@@$OFF ::PCMCIA.TXT > /dev/null 2>&1; then ok "C:\\PCMCIA.TXT, el informe"; else ko "sin C:\\PCMCIA.TXT"; fi
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then tail -c 3000 $T/l5a.txt; tail -c 4000 $T/l5b.txt; fi
exit $fail
