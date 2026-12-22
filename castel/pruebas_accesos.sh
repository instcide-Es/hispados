# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_accesos.sh - (ACCESOS-MUCHOS) la parte 90 de pruebas.sh (SOLO=accesos),
# que lee este archivo («.»): la función parte_accesos, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, mirabuscas, sano) y sus carpetas ($AQUI, $P).
#
# El fallo (22/12/2026, el Dell Chromebook 11 de Carlos, instalado en el eMMC,
# con todos los grupos del catálogo puestos): instaló ClicGest desde
# «Programas y actualizaciones» («instalado clicgest 0.2.7») y su acceso no
# salió ni en el menú Inicio ni en el tapiz. El escritorio tenía sitio para 32
# accesos de programas (accesos.cas) y con todo el catálogo ya son 35: los
# últimos instalados se quedaban fuera sin que nadie lo dijera.
#
#   1. Con el escritorio, un sistema instalado con 40 accesos en \HISPA\MENU
#      (más de los 32 de antes): se instala un paquete que trae el 41 (su
#      .MNU con «escritorio=si» y su .ICP): PAQUETES no avisa de nada, el
#      acceso sale en el tapiz (también los de más allá del 32 que lo piden)
#      y en el menú Inicio (se busca por su nombre), y abre su programa.
#   2. En texto, en el mismo sistema: un paquete cuyo .MNU no dice
#      «programa=» y otro cuyo programa no está: PAQUETES avisa de cada uno
#      (quedan instalados); el bueno, sin aviso.
#   3. En texto, un sistema con 130 accesos (caben 128, lo dice el núcleo: la
#      llamada 68, 4): PAQUETES instala el paquete y AVISA de que su acceso no
#      cabe (el número 131 de 128) y de cómo abrirlo.
#   4. Con el escritorio, ese sistema de 130: el núcleo dice cuántos no caben;
#      desde la ventana «Programas y actualizaciones» se instala el paquete y
#      sale el cuadro con el aviso («Entendido»).

parte_accesos() {
echo "== (ACCESOS-MUCHOS) más de 32 accesos de programas: el del paquete recién instalado sale en el menú Inicio y en el tapiz; y si no puede salir, PAQUETES avisa =="
local X=$P/accesos F S hechos=1 i n p fu t e
local HPQ="python3 -I $AQUI/../tools/hpq.py"
rm -rf $X; mkdir -p $X/f/paq $X/mnu40 $X/mnu130
export MTOOLS_SKIP_CHECK=1
G=$X
F=$X/f
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || hechos=0
# (PAQUETES con la clave de prueba, como en la parte 24)
$HPQ clave $X/prueba.key > /dev/null 2>&1; $HPQ publica $X/prueba.key $X/clave.cas > /dev/null || hechos=0
cp $AQUI/nucleo32/upaquete.cas $X/upaquete.cas
for p in uordenes:ORDENES upaquete:PAQUETES uactual:ACTUALIZ uprogram:PROGRAMA uhola:HOLA uequipo:EQUIPO uconsola:CONSOLA; do
  fu=$AQUI/nucleo32/${p%%:*}.cas; [ ${p%%:*} = upaquete ] && fu=$X/upaquete.cas
  python3 -I $AQUI/ccastel.py $fu -o $X/${p%%:*}.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/${p%%:*}.asm -o $F/${p##*:}.BIN || hechos=0
done
# los paquetes: «clic» (su programa, su acceso con «escritorio=si» y su icono,
# rojo), «malo» (su .MNU no dice «programa=») y «roto» (su programa no está)
python3 -I - $X/rojo.png <<'PY'
import struct, sys, zlib
def trozo(t, d):
    return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
fila = b'\x00' + bytes((200, 40, 40, 255)) * 32
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + trozo(b'IHDR', struct.pack('>IIBBBBB', 32, 32, 8, 6, 0, 0, 0)) + trozo(b'IDAT', zlib.compress(fila * 32)) + trozo(b'IEND', b''))
PY
python3 -I $AQUI/../tools/hpicono.py $X/rojo.png $F/CLIC.ICP > /dev/null 2>&1 || hechos=0
printf 'nombre=Clic41\r\nprograma=\\HISPA\\CLIC.BIN\r\nicono=\\HISPA\\MENU\\CLIC.ICP\r\nescritorio=si\r\ntipo=Oficina\r\n' > $F/CLIC.MNU
printf 'nombre=Malo\r\nicono=\\HISPA\\MENU\\CLIC.ICP\r\nescritorio=si\r\n' > $F/MALO.MNU
printf 'nombre=Roto\r\nprograma=\\HISPA\\NOESTA.BIN\r\nescritorio=no\r\n' > $F/ROTO.MNU
printf 'un texto\r\n' > $F/T.TXT
( cd $F
  $HPQ crea BASE.HPQ --nombre base --version 0.8.4 --tipo sistema --descripcion 'El sistema base (de prueba)' ORDENES.BIN='\HISPA\ORDENES.BIN' PAQUETES.BIN='\HISPA\PAQUETES.BIN' \
    ACTUALIZ.BIN='\HISPA\ACTUALIZ.BIN' PROGRAMA.BIN='\HISPA\PROGRAMA.BIN' EQUIPO.BIN='\HISPA\EQUIPO.BIN'
  $HPQ registro BASE.HPQ BASE.PQI
  $HPQ crea paq/CLIC.HPQ --nombre clic --version 1.0 --tipo oficina --descripcion 'Un programa con su acceso' HOLA.BIN='\HISPA\CLIC.BIN' CLIC.MNU='\HISPA\MENU\CLIC.MNU' CLIC.ICP='\HISPA\MENU\CLIC.ICP'
  $HPQ crea paq/MALO.HPQ --nombre malo --version 1.0 --descripcion 'Su acceso no dice el programa' T.TXT='\HISPA\MALO.TXT' MALO.MNU='\HISPA\MENU\MALO.MNU'
  $HPQ crea paq/ROTO.HPQ --nombre roto --version 1.0 --descripcion 'Su acceso apunta a un programa que no trae' T.TXT='\HISPA\ROTO.TXT' ROTO.MNU='\HISPA\MENU\ROTO.MNU'
  $HPQ catalogo paq --clave $X/prueba.key ) > $X/hpq.txt 2>&1 || hechos=0
# los accesos de antes: 40 (P01...P40; el 34 y el 40, en el tapiz) y 130 (Q001...Q130)
for ((i = 1; i <= 40; i++)); do
  n=$(printf '%02d' $i); e=no; [ $i = 34 ] || [ $i = 40 ] && e=si
  case $((i % 4)) in 0) t=Oficina ;; 1) t=Herramientas ;; 2) t=Multimedia ;; *) t=Desarrollo ;; esac
  printf 'nombre=Prog %s\r\nprograma=\\HISPA\\HOLA.BIN\r\nescritorio=%s\r\ntipo=%s\r\n' $n $e $t > $X/mnu40/P$n.MNU
done
for ((i = 1; i <= 130; i++)); do
  n=$(printf '%03d' $i)
  case $((i % 5)) in 0) t=Oficina ;; 1) t=Herramientas ;; 2) t=Multimedia ;; 3) t=Seguridad ;; *) t=Desarrollo ;; esac
  printf 'nombre=Cosa %s\r\nprograma=\\HISPA\\HOLA.BIN\r\nescritorio=no\r\ntipo=%s\r\n' $n $t > $X/mnu130/Q$n.MNU
done
printf '[hispa]\r\nusuario=Ana\r\nequipo=PRUEBA\r\nteclado=es\r\nmodo=800x600\r\n' > $X/HISPA.INI
mkfs.fat -F 32 -s 1 -n HISPA -C $X/sis.img 65536 > /dev/null && mmd -i $X/sis.img ::HISPA ::HISPA/PAQUETES ::HISPA/MENU \
  && mcopy -i $X/sis.img $F/ORDENES.BIN $F/PAQUETES.BIN $F/ACTUALIZ.BIN $F/PROGRAMA.BIN $F/EQUIPO.BIN $F/HOLA.BIN $F/CONSOLA.BIN $X/HISPA.INI ::HISPA/ \
  && mcopy -i $X/sis.img $F/BASE.PQI ::HISPA/PAQUETES/ || hechos=0
cp $X/sis.img $X/a.img && mcopy -i $X/a.img $X/mnu40/*.MNU ::HISPA/MENU/ || hechos=0
cp $X/sis.img $X/b.img && mcopy -i $X/b.img $X/mnu130/*.MNU ::HISPA/MENU/ || hechos=0
mkfs.fat -F 16 -n MEMORIA -C $X/usb.img 16384 > /dev/null && mmd -i $X/usb.img ::PAQUETES && mcopy -i $X/usb.img $F/paq/* ::PAQUETES/ || hechos=0
if [ $hechos != 1 ]; then ko "(ACCESOS-MUCHOS) no se han podido hacer el núcleo, los programas, los paquetes o los discos:"; tail -3 $X/hpq.txt | sed 's/^/        /'; return; fi
local USB="-device usb-ehci,id=u -drive id=mu,file=$X/usb.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu"
lista_de() { mdir -/ -b -i $1 :: 2> /dev/null | sort; }

# ---- 1. con el escritorio: 40 accesos y se instala el 41 ----
cp $X/a.img $X/a1.img
CAPTURAS=$X ESCRIBE=1 SATA=$X/a1.img MEMORIA=64 MODULOS= ARRANQUE=escritorio QEMU_MAS="$USB" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 4" ":tecla meta_l-r" ":pausa 1" ":escribe consola" ":tecla ret" ":pausa 4" "paquetes instala clic" ":pausa 4" ":captura c0" ":tecla s" ":tecla ret" ":pausa 10" ":captura c1" "salir" ":pausa 2" \
  ":tecla meta_l" ":pausa 2" ":escribe Clic41" ":pausa 2" ":captura c2" ":tecla esc" ":pausa 1" ":tecla esc" ":pausa 2" ":raton 700 300" ":captura c3" \
  ":busca C 0 0 800 500 Clic41" ":doble @C" ":pausa 3" ":captura c4" > $X/uno.sal 2>&1
tr -d '\r' < $X/uno.sal > $X/uno.txt
S=$X/uno.txt
mirabuscas "(ACCESOS-MUCHOS) 40 accesos y el 41 recién instalado, con el escritorio"
miracap "(ACCESOS-MUCHOS) el núcleo pregunta si se le da el modo administrador a PAQUETES (Ana lo es, sin contraseña)" c0 texto 200 220 720 350 "PAQUETES.BIN pide el modo administrador"
miracap "(ACCESOS-MUCHOS) PAQUETES instala el paquete con su acceso (el 41) y no avisa de nada" c1 texto 90 100 780 560 "instalado clic 1.0" notexto 90 100 780 560 "aviso"
if grep -q "^escritorio: iconos (paquetes): .*Prog 34@.*Prog 40@.*Clic41@" $S && ! grep -q "^accesos: .*no cabe" $S; then
  ok "(ACCESOS-MUCHOS) el tapiz se rehace con el acceso nuevo, el 41 (y con el 34 y el 40, que antes de los 128 no cabían: eran 32), sin que sobre ninguno"
else ko "(ACCESOS-MUCHOS) el acceso 41 (o el 34 o el 40) no sale en el tapiz:"; grep "^escritorio: iconos\|^accesos:" $S | tail -3 | cut -c1-400 | sed 's/^/        /'; fi
miracap "(ACCESOS-MUCHOS) en el menú Inicio, al buscarlo por su nombre, sale «Clic41»" c2 texto 0 60 460 560 "Clic41"
miracap "(ACCESOS-MUCHOS) en el tapiz, su icono con su nombre (y «Prog 34» y «Prog 40»)" c3 texto 0 0 800 520 "Clic41" texto 0 0 800 520 "Prog 34" texto 0 0 800 520 "Prog 40"
mira "(ACCESOS-MUCHOS) dos clics en su icono abren su programa (\\HISPA\\CLIC.BIN)" "^escritorio: lanzo .HISPA.CLIC\.BIN"
if sano $X/a1.img && lista_de $X/a1.img | grep -q 'HISPA/MENU/CLIC.MNU' && lista_de $X/a1.img | grep -q 'HISPA/MENU/CLIC.ICP'; then ok "(ACCESOS-MUCHOS) en el disco: sano, con \\HISPA\\MENU\\CLIC.MNU y CLIC.ICP"
else ko "(ACCESOS-MUCHOS) el disco no queda bien tras instalar el paquete con su acceso"; fi

# ---- 2. en texto: un acceso que no vale y otro cuyo programa no está ----
cp $X/a.img $X/a2.img
ESCRIBE=1 SATA=$X/a2.img MEMORIA=64 MODULOS= ARRANQUE=ordenes QEMU_MAS="$USB" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" "paquetes instala malo" ":pausa 3" ":tecla s" ":pausa 5" "paquetes instala roto" ":pausa 3" ":tecla s" ":pausa 5" "paquetes instala clic" ":pausa 3" ":tecla s" ":pausa 5" "paquetes lista" ":pausa 1" > $X/dos.sal 2>&1
tr -d '\r' < $X/dos.sal > $X/dos.txt
S=$X/dos.txt
mira "(ACCESOS-MUCHOS) un paquete cuyo .MNU no dice «programa=»: queda instalado y PAQUETES avisa de que su acceso no saldrá" \
  "^  instalado malo 1\.0$" "^paquetes: aviso: el acceso de malo (C:.HISPA.MENU.MALO\.MNU) no dice «nombre=» o «programa=»: no saldrá en el menú Inicio ni en el escritorio\. El programa sí está instalado\.$"
mira "(ACCESOS-MUCHOS) un paquete cuyo acceso apunta a un programa que no está: PAQUETES avisa" \
  "^  instalado roto 1\.0$" "^paquetes: aviso: el acceso «Roto» apunta a C:.HISPA.NOESTA\.BIN, que no está: saldrá en el menú Inicio, pero no abrirá nada\.$"
if grep -q "^  instalado clic 1\.0$" $S && [ "$(grep -c '^paquetes: aviso: ' $S)" = 2 ] && grep -q "^  clic  *1\.0 " $S; then ok "(ACCESOS-MUCHOS) el paquete bueno (el acceso 43 de 128), sin ningún aviso"
else ko "(ACCESOS-MUCHOS) el paquete bueno da avisos (o no se instala):"; grep "aviso\|instalado" $S | cut -c1-200 | sed 's/^/        /'; fi

# ---- 3. en texto: 130 accesos (caben 128): el aviso de que no cabe ----
cp $X/b.img $X/b1.img
ESCRIBE=1 SATA=$X/b1.img MEMORIA=64 MODULOS= ARRANQUE=ordenes QEMU_MAS="$USB" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" "paquetes instala clic" ":pausa 3" ":tecla s" ":pausa 6" "paquetes lista" ":pausa 1" > $X/tres.sal 2>&1
tr -d '\r' < $X/tres.sal > $X/tres.txt
S=$X/tres.txt
mira "(ACCESOS-MUCHOS) con 130 accesos ya puestos (caben 128, lo dice el núcleo), el paquete se instala y PAQUETES AVISA: su acceso no cabe (es el 131) y cómo se abre" \
  "^  instalado clic 1\.0$" "^paquetes: aviso: «Clic41» está instalado, pero su acceso no cabe en el menú Inicio ni en el escritorio: es el número 131 y caben 128\. Se abre con Inicio, Ejecutar: C:.HISPA.CLIC\.BIN (o quite algún programa que no use y saldrá)\.$" \
  "^  clic  *1\.0 "

# ---- 4. con el escritorio y la ventana: el núcleo lo dice y la ventana enseña el aviso ----
cp $X/b.img $X/b2.img
CAPTURAS=$X ESCRIBE=1 SATA=$X/b2.img MEMORIA=64 MODULOS= ARRANQUE=escritorio QEMU_MAS="$USB" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 4" ":tecla meta_l" ":pausa 2" ":captura v0" ":tecla esc" ":pausa 1" ":tecla meta_l-r" ":pausa 1" ":escribe programa /sininstalar" ":tecla ret" ":pausa 6" ":captura v1" \
  ":tecla down" ":tecla ret" ":pausa 3" ":tecla s" ":tecla ret" ":pausa 10" ":raton 790 300" ":captura v2" ":tecla ret" ":pausa 1" ":captura v3" ":tecla esc" ":pausa 1" ":tecla meta_l" ":pausa 2" ":tecla esc" ":pausa 1" > $X/cuatro.sal 2>&1
tr -d '\r' < $X/cuatro.sal > $X/cuatro.txt
S=$X/cuatro.txt
mira "(ACCESOS-MUCHOS) el escritorio, con 130 accesos: salen 128 y dice los que no caben (2; y 3 tras instalar otro)" \
  "^accesos: .HISPA.MENU.Q129\.MNU no cabe (la tabla de accesos está llena)$" "^accesos: 2 accesos de programas no caben (caben 128): no salen ni en el menú Inicio ni en el tapiz$" \
  "^accesos: 3 accesos de programas no caben (caben 128)"
miracap "(ACCESOS-MUCHOS) el menú Inicio se abre con 128 accesos" v0 negrita 0 80 460 140 "Hola, Ana" negrita 0 480 460 530 "Todos los programas"
miracap "(ACCESOS-MUCHOS) la ventana «Programas y actualizaciones», en «Sin instalar»" v1 negrita 0 0 400 30 "Programas y actualizaciones"
miracap "(ACCESOS-MUCHOS) al instalar el paquete cuyo acceso no cabe, la ventana lo avisa en un cuadro con «Entendido»" v2 texto 100 150 700 450 "pero su acceso no cabe" negrita 300 250 700 450 "Entendido"
miracap "(ACCESOS-MUCHOS) «Entendido» cierra el cuadro" v3 notexto 100 150 700 450 "pero su acceso no cabe"
if sano $X/b2.img && lista_de $X/b2.img | grep -q 'HISPA/CLIC.BIN'; then ok "(ACCESOS-MUCHOS) y el programa queda instalado (\\HISPA\\CLIC.BIN); el disco, sano"
else ko "(ACCESOS-MUCHOS) el programa no queda instalado, o el disco no está sano"; fi
}
# sola: «bash pruebas_accesos.sh» (con P=carpeta, lo que hace se queda ahí)
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
  AQUI=$(dirname "$(readlink -f "$0")")
  export LC_ALL=C.UTF-8
  P=${P:-$(mktemp -d)}
  nok=0; fail=0
  ok() { echo "  OK   $1"; nok=$((nok + 1)); }
  ko() { echo "  FAIL $1"; fail=$((fail + 1)); }
  mira() {
    local que=$1 l; shift
    for l in "$@"; do
      if ! grep -q -- "$l" $S; then ko "$que: falta «$l»"; sed 's/^/        /' $S | grep -v '^ *$' | head -60 | tail -n 20; return; fi
    done
    ok "$que"
  }
  sano() { fsck.fat -n $1 > $P/fsck.txt 2>&1; }
  cap() { python3 -I $AQUI/nucleo32/mira_captura.py "$@" > $G/cap.txt 2>&1; }
  miracap() {
    local que=$1 c=$2; shift 2
    if [ -f $G/$c.ppm ] && cap $G/$c.ppm "$@"; then ok "$que"; else ko "$que:"; sed 's/^/        /' $G/cap.txt | head -6; [ -f $G/$c.ppm ] || echo "        (no hay captura $c)"; fi
  }
  mirabuscas() {
    if grep -q "^probar.sh: " $S; then ko "$1: no se ha encontrado en la pantalla lo que había que pulsar:"; grep "^probar.sh: " $S | head -6 | sed 's/^/        /'
    else ok "$1: todo lo que había que pulsar estaba en la pantalla (se busca por su nombre, no por puntos fijos)"; fi
  }
  parte_accesos
  echo "== $nok bien, $fail mal =="
  [ $fail = 0 ]
fi
