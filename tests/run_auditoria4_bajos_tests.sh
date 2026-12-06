#!/bin/bash
# Hallazgos BAJOS de la auditoría del 02/12/2026 (Hispa-486), los que se han
# arreglado (los ALTOS y MEDIOS, en run_auditoria3_nucleo_tests.sh y
# run_auditoria4_nucleo_tests.sh):
#  HSPEMM) lo que el monitor escribe en la memoria del programa no pasa de
#      FFFF:FFFF (más allá, el directorio de páginas y las tablas del
#      monitor): INT 67h DD04h, DD03h, 5B01h (y 5B00h) e INT 4Bh 8103h (VDS)
#      con ES:DI al final de la HMA, error (antes lo hacían); XMS 12h con
#      BX = 0 sobre un bloque de memoria superior, error B2h (antes lo dejaba
#      en uso con 0 párrafos y su memoria libre para otro).
#  DEL) «DEL ????????.???», «DEL *.???» y «DEL ?*.*» preguntan, como «DEL *.*»
#      y como MS-DOS 6.22 (antes borraban todo sin preguntar); «DEL *.TXT»,
#      como siempre, sin preguntar.
#  FOR) un FOR en el DO de otro: «FOR no se puede anidar», como MS-DOS 6.22
#      (antes pisaba el conjunto del de fuera y podía escribir más allá de
#      for_set); en un lote llamado con CALL desde un FOR, sí vale; «FOR %» al
#      final de la línea: error de sintaxis (antes leía lo que hubiera detrás).
#  REN) «REN *.* *.OLD» no renombra las carpetas (antes, sí); «REN DIRX DIRY»,
#      por su nombre, sí.
#  XCOPIAR) /S con carpetas más hondas de lo que deja abrir el DOS (hechas
#      en otro sistema: aquí, con mtools, 13 una dentro de otra; el DOS ya no
#      abre la 7.ª): lo dice («Ruta demasiado larga o no válida») y
#      ERRORLEVEL 5 (antes se las saltaba calladas, con lo de dentro).
# (HSPPCM, INT 2Fh DDh con AL de 03h en adelante, y PCMBOOT con una CF de
# menos de un cilindro: en tests/pcmcia/pcic_sim.py)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
Q="qemu-system-i386 -display none -serial stdio -monitor none -parallel none"
conv() { tr -d '\r' < "$1" | iconv -f CP437 -t UTF-8 -c > "$1.txt"; }
check() { if grep -qF -- "$2" "$1.txt"; then echo "  OK   $2"; else echo "  FAIL $2"; fail=1; fi; }
show() { if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for f in "$@"; do echo "--- $f ---"; cat "$f.txt"; done; fi; }

echo "== Hispa-DOS, auditoría del 02/12 (BAJOS): HSPEMM, sin escribir más allá de FFFF:FFFF; XMS 12h con BX = 0 =="
nasm -f bin -o $T/EMMBAJO.COM tests/progs/emmbajo.asm || exit 1
cp "$IMG" $T/e.img
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/e.img $T/CONFIG.SYS $T/EMMBAJO.COM ::
{ sleep 7; for c in 'A:\EMMBAJO' 'ECHO sigue-vivo'; do printf '%s\r' "$c"; sleep 3; done; sleep 1; } \
  | timeout 30 $Q -m 32 -drive file=$T/e.img,format=raw,if=floppy,index=0 -boot a -no-reboot > $T/l1 2>&1
conv $T/l1
check $T/l1 "HSPEMM 0.1: EMS 4.0 y VCPI, "
check $T/l1 "EMMBAJO: dd04=A3 dd03=A3 vds=1,07 5b01=A3 5b00=00 x12=0,B2 x11=1"
check $T/l1 "sigue-vivo"
show $T/l1

echo "== Hispa-DOS, auditoría del 02/12 (BAJOS): DEL con «????????.???» y parecidos pregunta =="
mformat -C -i $T/b.img -f 1440 ::
printf 'a' > $T/A.TXT; printf 'b' > $T/B.DAT; printf 'c' > $T/C.TXT
mcopy -i $T/b.img $T/A.TXT $T/B.DAT $T/C.TXT ::
{ sleep 6
  for c in 'B:' 'DEL ????????.???' 'N' 'DEL *.???' 'N' 'DEL ?*.*' 'N' 'ECHO tras-no' 'DEL *.TXT' 'ECHO tras-txt'; do printf '%s\r' "$c"; sleep 1.5; done
  sleep 1
} | timeout 35 $Q -drive file="$IMG",format=raw,if=floppy,index=0,snapshot=on -drive file=$T/b.img,format=raw,if=floppy,index=1 \
      -boot a -no-reboot > $T/l2 2>&1
conv $T/l2
n=$(grep -c 'Se borrarán todos los archivos del directorio' $T/l2.txt)
if [ "$n" = 3 ]; then echo "  OK   «????????.???», «*.???» y «?*.*» preguntan (3 veces)"; else echo "  FAIL han preguntado $n veces (tenían que ser 3)"; fail=1; fi
check $T/l2 "tras-no"
v=$(mdir -b -i $T/b.img :: 2>/dev/null | tr -d ' ' | tr '\n' ' ')
if [ "$v" = "::/B.DAT " ]; then echo "  OK   con «N», nada borrado; «DEL *.TXT», sin preguntar, solo los .TXT (queda B.DAT)"
else echo "  FAIL en B: queda «$v» (tenía que quedar solo B.DAT)"; fail=1; fi
check $T/l2 "tras-txt"
show $T/l2

echo "== Hispa-DOS, auditoría del 02/12 (BAJOS): FOR anidado, «FOR %», REN con comodines y XCOPIAR /S muy hondo =="
mformat -C -i $T/c.img -f 1440 ::
printf 'x' > $T/F.TXT; printf 'FOR %%%%B IN (q) DO ECHO interior-%%%%B\r\n' > $T/IN.BAT
mcopy -i $T/c.img $T/F.TXT $T/IN.BAT ::
mmd -i $T/c.img ::DIRX
# 13 carpetas una dentro de otra (B:\NIVEL001\...\NIVEL013: 120 letras), con
# un archivo arriba y otro en la última (REN *.* *.OLD no las toca)
p=; for i in $(seq -w 1 13); do p="$p/NIVEL0$i"; mmd -i $T/c.img "::$p"; done
printf 'hondo' > $T/HONDO.TXT; mcopy -i $T/c.img $T/HONDO.TXT "::$p/HONDO.TXT"; mcopy -i $T/c.img $T/F.TXT ::NIVEL001/ARRIBA.TXT
{ sleep 6
  for c in 'B:' 'MD A:\XC' 'XCOPIAR B:\NIVEL001 A:\XC /S' 'IF ERRORLEVEL 5 ECHO nivel-5' 'ECHO tras-xc' \
           'FOR %A IN (1) DO FOR %B IN (2) DO ECHO anidado-%A%B' 'ECHO tras-anidado' 'FOR %' 'ECHO tras-for' \
           'FOR %A IN (1) DO CALL B:\IN.BAT' 'REN *.* *.OLD' 'REN DIRX DIRY' 'ECHO tras-ren'; do printf '%s\r' "$c"; sleep 2; done
  sleep 2
} | timeout 50 $Q -drive file="$IMG",format=raw,if=floppy,index=0,snapshot=on -drive file=$T/c.img,format=raw,if=floppy,index=1 \
      -boot a -no-reboot > $T/l3 2>&1
conv $T/l3
check $T/l3 "FOR no se puede anidar"
if grep -q '^anidado-' $T/l3.txt; then echo "  FAIL el FOR de dentro se ha ejecutado"; fail=1; else echo "  OK   el FOR de dentro no se ejecuta"; fi
check $T/l3 "tras-anidado"
if grep -A1 -x -F 'B:\>FOR %' $T/l3.txt | grep -qF 'Error de sintaxis'; then echo "  OK   «FOR %» al final: error de sintaxis"; else echo "  FAIL «FOR %» al final: sin «Error de sintaxis»"; fail=1; fi
check $T/l3 "tras-for"
check $T/l3 "interior-q"
v=$(mdir -b -i $T/c.img :: 2>/dev/null | tr -d ' ' | sort | tr '\n' ' ')
if [ "$v" = "::/DIRY/ ::/F.OLD ::/IN.OLD ::/NIVEL001/ " ]; then echo "  OK   REN *.* *.OLD: los archivos sí, las carpetas no; REN DIRX DIRY, sí"
else echo "  FAIL en B: «$v»"; fail=1; fi
check $T/l3 "Ruta demasiado larga o no válida; no se copia B:\\NIVEL001\\NIVEL002\\NIVEL003\\NIVEL004\\NIVEL005\\NIVEL006\\NIVEL007\\"
check $T/l3 "1 archivo(s) copiado(s)"
if grep -qx 'nivel-5' $T/l3.txt; then echo "  OK   y ERRORLEVEL 5"; else echo "  FAIL sin ERRORLEVEL 5"; fail=1; fi
check $T/l3 "tras-xc"
show $T/l3
exit $fail
