# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_tab.sh - (TAB) (NOMBRES-LARGOS) la parte 69 de pruebas.sh (SOLO=tab),
# que lee este archivo («.»): la función parte_tab, con los ayudantes de
# pruebas.sh (ok, ko, mira, sano, saca) y sus carpetas ($AQUI, $P).
#
# La Consola y el intérprete de órdenes (ORDENES.BIN, uordenes.cas y
# completa.cas) en la 0.8.19, en QEMU (pantalla de texto, teclado español):
#   1. el tabulador completa: una carpeta con espacios (entre comillas), otra
#      dentro de ella, unas comillas ya abiertas, una ñ y tildes, varias
#      que encajan (Tab, Tab, Tab y Mayús+Tab, por orden alfabético y sin
#      distinguir mayúsculas), otra unidad (D:), la primera palabra (una
#      orden del intérprete y un programa del PATH), lo que no encaja (la
#      línea no cambia), y la historia y la edición de siempre siguen;
#   2. los nombres largos en todas las órdenes: MD, CD, ECHO >, COPY (uno y
#      con comodines), REN, TYPE, DIR (con comodines), DEL (uno y con
#      comodines), RD; con espacios entre comillas, ñ y tildes; los cortos
#      (MISJUE~1) siguen valiendo; lanzar un programa de una carpeta de
#      nombre largo; y lo escrito, sano para fsck.fat y con sus nombres
#      largos para mtools;
#   3. en la ventana de la Consola del escritorio: Tab y Mayús+Tab;
#   4. (con WIN32.BIN, si se puede hacer: gcc -m32) un .EXE de una carpeta
#      con espacios: su ruta le llega entera (GetCommandLine, entre comillas).
parte_tab() {
echo "== Hispa-Pentium: el tabulador en la Consola y los nombres largos en las órdenes (TAB, NOMBRES-LARGOS) =="
local X=$P/tab C D U r corto bien
rm -rf $X; mkdir -p $X/f
export MTOOLS_SKIP_CHECK=1
if ! bash $AQUI/nucleo32/disco.sh $X/c.img 32 > $X/disco.txt 2>&1; then ko "disco.sh no hace el disco: $(tail -3 $X/disco.txt)"; return; fi
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/ueco.cas -o $X/ueco.asm > /dev/null 2>&1 && nasm -f bin $X/ueco.asm -o $X/ECO.BIN
C=$X/c.img
# lo de C: carpetas y archivos con nombres largos (los pone mtools, como Windows)
U=$X/f
printf 'gamedir valve\r\n' > $U/liblist.gam
printf 'primera carta\r\n' > "$U/carta 1.txt"; printf 'segunda carta\r\n' > "$U/Carta 2.txt"; printf 'tercera carta\r\n' > $U/carta3.txt
printf 'Duerme, ni\xa4o.\r\n' > "$U/cuna.txt"
printf 'Fotos del \xa4and\xa3\r\n' > "$U/fotos.txt"
mmd -i $C "::Mis juegos" "::Mis juegos/Half-Life" "::Mis juegos/Half-Life/valve" "::Año nuevo"
mcopy -i $C $U/liblist.gam "::Mis juegos/Half-Life/valve/liblist.gam"
mcopy -i $C "$U/carta 1.txt" "$U/Carta 2.txt" $U/carta3.txt ::
mcopy -i $C $U/cuna.txt "::Canción de cuna.txt"
mcopy -i $C $U/fotos.txt "::Año nuevo/Fotos de ñandú.txt"
mcopy -i $C $X/ECO.BIN "::Mis juegos/Programa de prueba.bin"
corto=$(mdir -i $C :: 2> /dev/null | grep "Mis juegos$" | awk '{print $1}')
# y D: (SATA), con lo suyo
D=$X/d.img
mkfs.fat -F 16 -n DATOS -C $D 16384 > /dev/null
mmd -i $D ::Half-Life ::Half-Life/valve "::Juegos viejos"
printf 'otra unidad\r\n' > $U/config.cfg; mcopy -i $D $U/config.cfg ::Half-Life/valve/config.cfg

# ---- 1. el tabulador ----
local O=(
  ":escribe cd mis" ":tecla tab" ":texto t1" ":tecla ret" "cd"
  ":escribe cd hal" ":tecla tab" ":escribe val" ":tecla tab" ":texto t2" ":tecla ret" "cd"
  "cd \\"
  ":escribe type \"c:\\Mis juegos\\Half-Life\\val" ":tecla tab" ":escribe lib" ":tecla tab" ":texto t3" ":tecla ret"
  ":escribe type car" ":tecla tab" ":texto t4a" ":tecla tab" ":texto t4b" ":tecla tab" ":texto t4c" ":tecla tab" ":texto t4d" ":tecla shift-tab" ":texto t4e" ":tecla shift-tab" ":texto t4f" ":tecla ret"
  ":escribe type CAN" ":tecla tab" ":texto t5" ":tecla ret"
  ":escribe type año" ":tecla tab" ":escribe fo" ":tecla tab" ":texto t6" ":tecla ret"
  ":escribe cd d:\\hal" ":tecla tab" ":escribe v" ":tecla tab" ":tecla ret" "d:" "cd" "type config.cfg" "c:" "cd \\"
  ":escribe ayu" ":tecla tab" ":texto t7" ":tecla ret"
  ":escribe eco" ":tecla tab" ":escribe  desde el path" ":texto t8" ":tecla ret"
  ":escribe type zzz" ":tecla tab" ":texto t9" ":tecla ret"
  ":escribe echo uno" ":tecla tab" ":tecla left" ":escribe X" ":tecla end" ":tecla ret"
  ":tecla up" ":texto t10" ":tecla ret"
  salir apagar)
ESCRIBE=1 CAPTURAS=$X DISCO=$C SATA=$D ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${O[@]}" > $X/tab.sal 2>&1
S=$X/tab.sal
linea() { grep -a -i -- "$2" $X/$1.txt > /dev/null 2>&1; }     # (la pantalla ya viene en UTF-8)
bien=1
linea t1 '^|C:\\>cd "Mis juegos\\"$' || { bien=0; echo "        t1: $(grep -a 'C:' $X/t1.txt | tail -1)"; }
linea t2 '^|C:\\Mis juegos>cd Half-Life\\valve\\$' || { bien=0; echo "        t2: $(grep -a '>' $X/t2.txt | tail -1)"; }
[ $bien = 1 ] && mira "Tab completa una carpeta con espacios (entre comillas y con la barra detrás) y, dentro, otra («hal» y «val»)" \
  "^C:.Mis juegos$" "^C:.Mis juegos.Half-Life.\(valve\|VALVE\)$" || ko "Tab no completa las carpetas como debe (lo de la pantalla, arriba)"
if linea t3 '^|C:\\>type "c:\\Mis juegos\\Half-Life\\valve\\liblist.gam"$' && grep -q "^gamedir valve$" $S; then
  ok "Tab respeta unas comillas ya abiertas («\"c:\\Mis juegos\\Half-Life\\val» + Tab: valve\\, y luego liblist.gam): TYPE lo enseña"
else ko "Tab con comillas abiertas: $(grep -a 'C:' $X/t3.txt | tail -1)"; fi
if linea t4a '>type "carta 1.txt"$' && linea t4b '>type "Carta 2.txt"$' && linea t4c '>type carta3.txt$' && linea t4d '>type "carta 1.txt"$' \
   && linea t4e '>type carta3.txt$' && linea t4f '>type "Carta 2.txt"$' && grep -q "^segunda carta$" $S; then
  ok "varias que encajan: Tab, Tab, Tab (por orden alfabético, sin distinguir mayúsculas: carta 1, Carta 2, carta3) y vuelta a empezar; Mayús+Tab, la de antes (y otra vez, la de antes de esa)"
else ko "varias que encajan:"; for f in t4a t4b t4c t4d t4e t4f; do echo "        $f: $(grep -a '>type' $X/$f.txt | tail -1)"; done; fi
if linea t5 '>type "Canción de cuna.txt"$' && grep -q "^Duerme, niño\.$" $S; then ok "con tildes: «CAN» + Tab da «\"Canción de cuna.txt\"» (sin distinguir mayúsculas)"
else ko "con tildes: $(grep -a '>type' $X/t5.txt | tail -1)"; fi
if linea t6 '>type "Año nuevo\\Fotos de ñandú.txt"$' && grep -q "^Fotos del ñandú$" $S; then ok "con ñ: «año» + Tab da «\"Año nuevo\\\"», y detrás «fo» + Tab, «Fotos de ñandú.txt»"
else ko "con ñ: $(grep -a '>type' $X/t6.txt | tail -1)"; fi
mira "otra unidad: «cd d:\\hal» + Tab y «v» + Tab: D:\\Half-Life\\valve" "^D:.Half-Life.\(valve\|VALVE\)$" "^otra unidad$"
if linea t7 '^|C:\\>AYUDA$' && grep -q "^Las órdenes de Hispa-Pentium:$" $S && linea t8 '^|C:\\>ECO desde el path$' && grep -q "^desde el path$" $S; then
  ok "la primera palabra: las órdenes del intérprete («ayu» + Tab: AYUDA) y los programas del PATH («ec» + Tab: ECO)"
else ko "la primera palabra: t7 $(grep -a 'C:' $X/t7.txt | tail -1); t8 $(grep -a 'C:' $X/t8.txt | tail -1)"; fi
if linea t9 '^|C:\\>type zzz$' && grep -q "^No puedo abrir zzz: no existe\.$" $S; then ok "si no encaja nada, la línea no cambia"
else ko "lo que no encaja: $(grep -a 'C:' $X/t9.txt | tail -1)"; fi
if grep -q "^unXo$" $S && linea t10 '^|C:\\>echo unXo$' && [ "$(grep -c '^unXo$' $S)" = 2 ]; then
  ok "Tab sin nada que completar no estorba; las flechas, la edición y la historia (arriba) siguen como siempre"
else ko "la edición y la historia, con el tabulador: $(grep -a 'un.*o$' $S | head -3 | tr '\n' ' ')"; fi
if sano $C && sano $D; then ok "los dos discos quedan sanos (fsck.fat)"; else ko "algún disco queda mal:"; sed 's/^/        /' $P/fsck.txt | head -6; fi

# ---- 2. los nombres largos en las órdenes ----
O=(
  "md \"Carpeta de prueba con nombre largo\"" "cd \"Carpeta de prueba con nombre largo\"" "cd"
  "echo hola desde un nombre largo > \"Informe de diciembre.txt\"" "copy \"Informe de diciembre.txt\" \"Copia del informe.txt\""
  "ren \"Copia del informe.txt\" \"Otra copia más.txt\"" "type \"Otra copia más.txt\"" "echo canción > Canción.txt" "type canción.txt"
  "md Subcarpeta de fotos" "cd Subcarpeta de fotos" "cd" "cd .." "rd \"Subcarpeta de fotos\""
  "copy c:\\carta*.txt ." "dir *.txt" "del \"Informe de diciembre.txt\"" "del *3.txt"
  "md \"Año 2026 ñandú\"" "dir" "cd \\" "cd $corto" "cd" "cd Half-Life" "cd" "type valve\\liblist.gam"
  "echo @echo lote desde una carpeta larga > \"lote largo.bat\"" "\"lote largo\"" "cd .." "cd .." "cd" "cd \\Mis juegos\\Half-Life" "cd \\"
  "\"c:\\Mis juegos\\Programa de prueba\" uno \"dos tres\"" "cd Mis juegos" "\"Programa de prueba\" cuatro" "cd \\"
  "copy \"Canción de cuna.txt\" \"c:\\Mis juegos\\Half-Life\\Canción copiada al juego.txt\"" "type \"c:\\Mis juegos\\Half-Life\\Canción copiada al juego.txt\""
  "echo \"a > b\" > \"Con comillas.txt\"" "echo una \" suelta > suelta.txt"
  "md nombre/malo" "md \"con:dos puntos\"" "md \"con<menor\"" salir apagar)
ESCRIBE=1 CAPTURAS=$X DISCO=$C ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${O[@]}" > $X/largos.sal 2>&1
S=$X/largos.sal
mira "MD y CD con un nombre largo entre comillas; ECHO > a un archivo de nombre largo; COPY y REN con nombres largos (y con tilde); TYPE" \
  "^C:.Carpeta de prueba con nombre largo$" "^ *1 archivo(s) copiado(s)\.$" "^hola desde un nombre largo$" "^canción$"
mira "CD sin comillas con espacios (como en Windows); RD con un nombre largo" "^C:.Carpeta de prueba con nombre largo.Subcarpeta de fotos$"
mira "COPY con comodines por el nombre largo (y la copia lo lleva); DIR *.txt los enseña con su nombre largo" \
  "^ *3 archivo(s) copiado(s)\.$" "  carta 1\.txt$" "  Carta 2\.txt$" "  Otra copia más\.txt$" "  Informe de diciembre\.txt$" "  Canción\.txt$"
mira "los nombres cortos siguen valiendo (CD $corto), y la carpeta de trabajo se ve con su nombre de verdad: C:\\Mis juegos" "^C:.Mis juegos$"
mira "dentro de una carpeta larga: CD relativo (C:\\Mis juegos\\Half-Life), TYPE relativo, un .BAT de nombre largo, CD .. dos veces (la raíz) y CD \\" \
  "^C:.Mis juegos.Half-Life$" "^gamedir valve$" "^lote desde una carpeta larga$" "^C:.$"
mira "lanzar un programa de una carpeta de nombre largo, con la ruta entre comillas (y sin ellas) y argumentos entre comillas" "^uno \"dos tres\"$" "^cuatro$"
mira "COPY de un nombre largo a otra carpeta con un nombre largo nuevo, y TYPE de ahí" "^Duerme, niño\.$"
mira "lo que no vale como nombre, no: una barra, dos puntos, «<»" "^No puedo hacer la carpeta nombre/malo: " "^No puedo hacer la carpeta con:dos puntos: el nombre no vale" "^No puedo hacer la carpeta con<menor: el nombre no vale"
mdir -i $C "::Carpeta de prueba con nombre largo" > $X/mdir.txt 2>&1
bien=1
for n in "Otra copia más.txt" "Canción.txt" "carta 1.txt" "Carta 2.txt" "Año 2026 ñandú"; do grep -q " $n$" $X/mdir.txt || { bien=0; echo "        falta: $n"; }; done
grep -q "Informe de diciembre\|carta3\|Subcarpeta" $X/mdir.txt && { bien=0; echo "        sobra lo borrado"; }
saca $C "Carpeta de prueba con nombre largo/Otra copia más.txt" $X/x.txt && [ "$(cat $X/x.txt | tr -d '\r')" = "hola desde un nombre largo" ] || { bien=0; echo "        lo copiado no es lo escrito"; }
saca $C "Mis juegos/Half-Life/Canción copiada al juego.txt" $X/y.txt && cmp -s $X/y.txt $U/cuna.txt || { bien=0; echo "        la canción copiada no es igual"; }
saca $C "Con comillas.txt" $X/q.txt && [ "$(tr -d '\r' < $X/q.txt)" = '"a > b"' ] || { bien=0; echo "        el «>» entre comillas: $(cat $X/q.txt 2> /dev/null)"; }
saca $C SUELTA.TXT $X/q2.txt && [ "$(tr -d '\r' < $X/q2.txt)" = 'una " suelta' ] || { bien=0; echo "        una comilla suelta: $(cat $X/q2.txt 2> /dev/null)"; }
if [ $bien = 1 ] && sano $C; then ok "el «>» entre comillas es del texto y una comilla suelta no estorba; lo escrito con nombres largos: mtools los ve (Otra copia más.txt, Canción.txt, Año 2026 ñandú...), lo borrado se ha ido entero y fsck.fat lo da por sano"
else ko "los nombres largos escritos no quedan bien:"; sed 's/^/        /' $X/mdir.txt | head -12; sed 's/^/        /' $P/fsck.txt | head -6; fi

# ---- 3. en la Consola del escritorio (la ventana: Tab y Mayús+Tab llegan por el terminal) ----
O=(":pausa 3" ":doble 60 186" ":pausa 4" ":escribe cd mis" ":tecla tab" ":tecla ret" ":pausa 1" "cd > c:\\c1.txt" ":pausa 1" "cd \\"
   ":escribe type cart" ":tecla tab" ":tecla tab" ":tecla shift-tab" ":escribe  > c:\\c2.txt" ":tecla ret" ":pausa 1" ":captura tabcon")
ESCRIBE=1 CAPTURAS=$X DISCO=$C ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${O[@]}" > $X/consola.sal 2>&1
S=$X/consola.sal
if grep -q "escritorio: lanzo .CONSOLA.BIN" $S && saca $C C1.TXT $X/c1.txt && [ "$(tr -d '\r' < $X/c1.txt)" = 'C:\Mis juegos' ] \
   && saca $C C2.TXT $X/c2.txt && [ "$(tr -d '\r' < $X/c2.txt)" = "primera carta" ]; then
  ok "en la ventana de la Consola: Tab completa («cd mis»: C:\\Mis juegos) y Mayús+Tab vuelve al de antes («type cart», Tab, Tab, Mayús+Tab: carta 1)"
else ko "en la Consola del escritorio: c1 «$(cat $X/c1.txt 2> /dev/null)» c2 «$(cat $X/c2.txt 2> /dev/null)»; $(grep -c 'lanzo .CONSOLA' $S) consolas"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "en la Consola, ni una excepción ni una queja del núcleo"; else ko "el núcleo se ha quejado: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 4. un .EXE de una carpeta con espacios ----
if bash $AQUI/nucleo32/win32/disco.sh $X/w.img > $X/w32.txt 2>&1; then
  mmd -i $X/w.img "::Mis juegos" "::Mis juegos/Half-Life"
  mcopy -n -i $X/w.img ::PRUEBAS/PEHOLA.EXE $X/PEHOLA.EXE && mcopy -i $X/w.img $X/PEHOLA.EXE "::Mis juegos/Half-Life/hl.exe"
  O=("\"c:\\Mis juegos\\Half-Life\\hl\" uno dos" ":pausa 3" "cd \"\\Mis juegos\\Half-Life\"" "hl tres" ":pausa 3" salir apagar)
  ESCRIBE=1 DISCO=$X/w.img ARRANQUE=ordenes MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${O[@]}" > $X/exe.sal 2>&1
  S=$X/exe.sal
  mira "un .EXE de Windows en una carpeta con espacios: se lanza (con la ruta entre comillas, y por su nombre desde su carpeta) y su línea de órdenes lleva la ruta entera" \
    "^Linea: \"C:.MIS JUEGOS.HALF-LIFE.HL.EXE\" uno dos$" "^Linea: \"C:.Mis juegos.Half-Life.HL.EXE\" tres$"
else
  echo "  (sin WIN32.BIN: no se prueba el .EXE: $(tail -1 $X/w32.txt))"
fi
}
