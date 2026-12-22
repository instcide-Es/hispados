# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_gestor.sh - la parte 90 (SOLO=gestor) de pruebas.sh, que lee este
# archivo («.»): (GESTOR, 22/12/2026) Descargas, el gestor de descargas por
# dirección web (nucleo32/gestdesc), con los ayudantes de pruebas.sh (ok, ko,
# mira, miracap, saca, sano, mirabuscas) y sus carpetas ($AQUI, $P, $G).
#
# Carlos: «Necesitamos en Hispa-Pentium un gestor de descargas por dirección
# web. Algo parecido a JDownloader.» Sin internet: el servidor de
# nucleo32/gestdesc/servidor_pruebas.py (archivos grandes con freno, Range,
# un corte a mitad, un 404, una redirección con Content-Disposition, un
# programa y el archivo de prueba EICAR). Se prueba:
#   0. la lista (gestdesc/cola.c) en el anfitrión, con ASan y UBSan
#      (gestdesc/prueba_cola.c): la cola, los paquetes, los nombres, la huella
#      SHA-256, guardar y cargar, subir y bajar;
#   1. a 1366 x 768, con Escudo: un paquete pegado de siete direcciones (dos
#      con su huella: una buena y otra mala), lo grande (pausar con Espacio y
#      seguir), el límite de velocidad, cancelar, reintentar y quitar (Supr),
#      Tab entre la lista y los botones; los archivos, iguales que los del
#      servidor; lo que Escudo aparta; GESTOR.LST;
#   2. la orden DESCARGA de la consola (sin escritorio): a la cola del gestor;
#   3. a 1024 x 768: el gestor la recoge y baja; se cierra a mitad (se para);
#   4. otro arranque (el equipo «reiniciado»): sigue donde iba, con Range;
#   5. el Navegador (MotorDesde=1): lo grande va al gestor, que se abre solo.

parte_gestor() {
echo "== (GESTOR) Hispa-Pentium: Descargas, el gestor de descargas por dirección web =="
local K=$P/gestor S HP SPID n t
rm -rf $K; mkdir -p $K $G
export MTOOLS_SKIP_CHECK=1
# ---- 0. la lista en el anfitrión ----
if gcc -g -fsanitize=address,undefined -DDSC_ANFITRION -Wall $AQUI/nucleo32/descargas/motor.c $AQUI/nucleo32/gestdesc/cola.c \
     $AQUI/nucleo32/gestdesc/sha256.c $AQUI/nucleo32/gestdesc/prueba_cola.c -o $K/pc > $K/pc_gcc.txt 2>&1; then
  $K/pc $K/pcd > $K/pc.txt 2>&1
  n=$(grep -c "^BIEN " $K/pc.txt)
  if ! grep -q "^MAL " $K/pc.txt && [ "$n" -ge 40 ] && grep -q "^prueba_cola: todo bien" $K/pc.txt; then
    ok "la lista del gestor (gestdesc/cola.c) en el anfitrión, con ASan y UBSan: $n comprobaciones bien (SHA-256, la cola, paquetes, nombres, guardar y cargar)"
  else ko "gestdesc/prueba_cola.c: $(grep '^MAL ' $K/pc.txt | head -3 | tr '\n' ' ') $(tail -n 2 $K/pc.txt | tr '\n' ' ')"; fi
else ko "gestdesc/prueba_cola.c no compila: $(grep -m 2 -i error $K/pc_gcc.txt | tr '\n' ' ')"; fi

# ---- el disco: la red, TLS, el Navegador, Escudo y el gestor ----
python3 -I $AQUI/nucleo32/gestdesc/servidor_pruebas.py $K/srv > $K/srv.txt 2>&1 &
SPID=$!
for _ in $(seq 300); do [ -s $K/srv/puertos ] && break; sleep 0.1; done
HP=$(sed -n 's/^http=//p' $K/srv/puertos 2> /dev/null)
if [ -z "$HP" ] || ! bash $AQUI/nucleo32/gestdesc/hacer.sh $K/bin > $K/hacer.txt 2>&1 \
   || ! $AQUI/nucleo32/disco.sh $K/d.img 32 red tls navegador escudo > $K/disco.txt 2>&1; then
  ko "no se puede poner en marcha el servidor, hacer el gestor o el disco: $(tail -n 1 $K/srv.txt) $(tail -n 2 $K/hacer.txt) $(tail -n 2 $K/disco.txt)"
  kill $SPID 2> /dev/null; wait $SPID 2> /dev/null
  return
fi
# (el acceso del menú, con el programa en la raíz, como en el disco de prueba)
sed 's/^programa=.*/programa=\\GESTDESC.BIN/; s/^icono=.*/icono=\\MENU\\GESTDESC.ICP/' $K/GESTDESC.MNU > $K/G.MNU
mcopy -o -i $K/d.img $K/bin/GESTDESC.BIN ::/ && mcopy -o -i $K/d.img $K/G.MNU ::MENU/GESTDESC.MNU && mcopy -o -i $K/d.img $K/GESTDESC.ICP ::MENU/ \
  || { ko "no se copia el gestor al disco"; kill $SPID 2> /dev/null; return; }
ok "GESTDESC.BIN ($(stat -c %s $K/bin/GESTDESC.BIN) octetos), su acceso «Descargas» (de una sola ventana) y su icono; el disco con la red, el Navegador y Escudo"
local SHA_CHICO U="http://10.0.2.2:$HP"
SHA_CHICO=$(sed -n 's/^chico.txt //p' $K/srv/huellas.txt)

# ---- 1. a 1366 x 768 (1360 en QEMU: su VBE no da 1366): un paquete pegado, lo grande, el límite, cancelar ----
cp $K/d.img $K/a.img
CAPTURAS=$G ESCRIBE=1 DISCO=$K/a.img ARRANQUE="escritorio modo=1360x768" PANTALLA=1360x768 MODULOS= MEMORIA=256 QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh "" ":pausa 4" ":tecla meta_l-r" ":pausa 1" ":escribe gestdesc" ":tecla ret" ":hasta 40 1 gestdesc: lista" ":pausa 2" ":captura gd1" \
  ":tecla ctrl-n" ":pausa 1.5" \
  ":escribe $U/chico.txt  $SHA_CHICO" ":tecla ret" ":escribe $U/otro.txt  $SHA_CHICO" ":tecla ret" \
  ":escribe $U/redir" ":tecla ret" ":escribe $U/prog.exe" ":tecla ret" ":escribe $U/nohay" ":tecla ret" \
  ":escribe $U/corte.bin" ":tecla ret" ":escribe $U/eicar.com" ":tecla tab" ":escribe Prueba uno" ":pausa 1" ":captura gd2" ":tecla ret" \
  ":hasta 120 1 gestdesc: hecha C:.DESCARGA.corte.bin" ":hasta 60 1 gestdesc: Escudo ha encontrado algo" ":pausa 3" ":captura gd3" \
  ":tecla ctrl-n" ":pausa 1.5" ":escribe $U/grande.bin" ":tecla tab" ":tecla ret" ":hasta 30 1 gestdesc: empieza C:.DESCARGA.grande.bin" ":pausa 4" ":captura gd4" \
  ":tecla spc" ":hasta 20 1 gestdesc: en pausa C:.DESCARGA.grande.bin" ":pausa 2" ":captura gd5" ":tecla spc" ":hasta 20 1 gestdesc: reanudada C:.DESCARGA.grande.bin" \
  ":hasta 90 1 gestdesc: hecha C:.DESCARGA.grande.bin" ":pausa 1" \
  ":busca L 0 0 1360 260 Sin l" ":clic @L" ":pausa 1.5" ":captura gd6" ":busca M 0 0 1360 768 128 KB/s" ":clic @M" ":pausa 1" \
  ":tecla ctrl-n" ":pausa 1.5" ":escribe $U/mediano.bin" ":tecla tab" ":tecla ret" ":hasta 30 1 gestdesc: empieza C:.DESCARGA.mediano.bin" ":pausa 5" ":captura gd7" \
  ":hasta 60 1 gestdesc: hecha C:.DESCARGA.mediano.bin" \
  ":tecla ctrl-n" ":pausa 1.5" ":escribe $U/lento.bin" ":tecla tab" ":tecla ret" ":hasta 30 1 gestdesc: empieza C:.DESCARGA.lento.bin" ":pausa 3" \
  ":busca C 0 0 1360 260 Cancelar" ":clic @C" ":hasta 20 1 gestdesc: cancelada C:.DESCARGA.lento.bin" ":pausa 1" ":captura gd8" \
  ":busca R 0 0 1360 260 Reintentar" ":clic @R" ":hasta 20 1 gestdesc: otra vez C:.DESCARGA.lento.bin" ":hasta 30 2 gestdesc: empieza C:.DESCARGA.lento.bin" ":pausa 2" \
  ":clic @C" ":hasta 20 2 gestdesc: cancelada C:.DESCARGA.lento.bin" ":pausa 1" ":tecla delete" ":hasta 10 1 gestdesc: quitada de la lista C:.DESCARGA.lento.bin" \
  ":tecla tab" ":pausa 0.5" ":tecla tab" ":pausa 1" ":captura gd9" ":tecla shift-tab" ":tecla shift-tab" ":pausa 0.5" \
  ":tecla up" ":tecla up" ":pausa 1" ":captura gd10" ":tecla alt-f4" ":hasta 20 1 gestdesc: adi" ":pausa 2" > $K/a.sal 2>&1
tr -d '\r' < $K/a.sal  > $K/a.txt
S=$K/a.txt
mirabuscas "(GESTOR) a 1360 x 768"
mira "(GESTOR) Ejecutar «gestdesc»: la ventana, de 1180 x 660 a 1360 x 768" "^gestdesc: lista (1180 x 660)$"
miracap "(GESTOR) la ventana vacía: los botones, el límite, «Vigilar el portapapeles» y las columnas, en español" gd1 \
  texto 0 0 1360 300 "Añadir enlaces" texto 0 0 1360 300 "Reintentar" texto 0 0 1360 300 "Abrir la carpeta" texto 0 0 1360 300 "Sin límite" \
  texto 0 0 1360 300 "Vigilar el portapapeles" texto 0 0 1360 400 "Velocidad" texto 0 0 1360 400 "Estado"
miracap "(GESTOR) «Añadir enlaces» (Ctrl+N): cuenta las siete y las dos huellas, y el nombre del paquete" gd2 \
  texto 0 0 1360 768 "7 direcciones, con huellas SHA-256 (irán juntas, en un paquete)." texto 0 0 1360 768 "Prueba uno"
mira "(GESTOR) las siete, a la cola, en el paquete «Prueba uno», en C:\\DESCARGA (sin usuarios)" "^gestdesc: paquete añadido$" \
  "^gestdesc: a la cola $U/chico.txt -> C:.DESCARGA.chico.txt$" "^gestdesc: a la cola $U/eicar.com -> C:.DESCARGA.eicar.com$"
mira "(GESTOR) chico.txt con su huella buena: «huella bien»" "^gestdesc: huella bien C:.DESCARGA.chico.txt$"
mira "(GESTOR) otro.txt con una huella que no es la suya: «huella mal», y lo que da" "^gestdesc: huella mal C:.DESCARGA.otro.txt (da "
mira "(GESTOR) el 404: «no se ha podido», con el porqué" "^gestdesc: no se ha podido C:.DESCARGA.nohay: "
mira "(GESTOR) la redirección: con el nombre que da el servidor (Content-Disposition)" "^gestdesc: con el nombre del servidor: C:.DESCARGA.redir -> C:.DESCARGA.Final del servidor.txt$"
mira "(GESTOR) Escudo revisa cada una al acabar, sin esperarla: limpio, y aparta EICAR" "^gestdesc: hecha C:.DESCARGA.chico.txt (Escudo: limpio)$" \
  "^gestdesc: Escudo ha encontrado algo en C:.DESCARGA.eicar.com$"
if [ "$(grep -c "^/corte.bin range=- .* cortado$" $K/srv/pedidos.txt)" = 1 ] && grep -q "^/corte.bin range=bytes=614400- .* bien$" $K/srv/pedidos.txt; then
  ok "(GESTOR) corte.bin: el servidor corta a los 600 KB y DESCARGA sigue con Range (bytes=614400-)"
else ko "(GESTOR) corte.bin: $(grep '^/corte' $K/srv/pedidos.txt | tr '\n' '|')"; fi
miracap "(GESTOR) la lista: el paquete con su total y los estados con palabras (nunca solo un color)" gd3 \
  texto 0 0 1360 768 "Prueba uno (7)" texto 0 0 1360 768 "Hecha: huella correcta" texto 0 0 1360 768 "¡Huella SHA-256 distinta!" \
  texto 0 0 1360 768 "No se ha podido" texto 0 0 1360 768 "Hecha (programa: no se abre)" texto 0 0 1360 768 "¡Escudo: algo malo!"
miracap "(GESTOR) lo grande, bajando: el estado, la barra y el %" gd4 texto 0 0 1360 768 "grande.bin" texto 0 0 1360 768 "Bajando"
mira "(GESTOR) Espacio la pausa y otra vez Espacio sigue" "^gestdesc: en pausa C:.DESCARGA.grande.bin$" "^gestdesc: reanudada C:.DESCARGA.grande.bin$"
miracap "(GESTOR) «En pausa», con palabras" gd5 texto 0 0 1360 768 "En pausa"
if grep -q "^/grande.bin range=bytes=[1-9][0-9]*- .* bien$" $K/srv/pedidos.txt; then ok "(GESTOR) y sigue donde iba: el segundo pedido de grande.bin, con Range"
else ko "(GESTOR) grande.bin no sigue con Range: $(grep '^/grande' $K/srv/pedidos.txt | tr '\n' '|')"; fi
miracap "(GESTOR) el menú del límite de velocidad" gd6 texto 0 0 1360 768 "128 KB/s" texto 0 0 1360 768 "1 MB/s"
mira "(GESTOR) límite de 128 KB/s" "^gestdesc: límite 128 KB/s$"
t=$(sed -n 's/^\/mediano.bin range=- enviado=1572864 t=\([0-9]*\)\..*bien$/\1/p' $K/srv/pedidos.txt | head -1)
if [ -n "$t" ] && [ "$t" -ge 8 ]; then ok "(GESTOR) con el límite de 128 KB/s, mediano.bin (1,5 MB, sin freno en el servidor) tarda $t s (DESCARGA lee NOMBRE.VEL)"
else ko "(GESTOR) el límite no frena: mediano.bin en «$t» s: $(grep '^/mediano' $K/srv/pedidos.txt | tr '\n' '|')"; fi
miracap "(GESTOR) bajando con el límite: lo dice abajo" gd7 texto 0 0 1360 768 "mediano.bin"
mira "(GESTOR) Cancelar, Reintentar (empieza otra vez) y Supr la quita de la lista" "^gestdesc: cancelada C:.DESCARGA.lento.bin$" \
  "^gestdesc: otra vez C:.DESCARGA.lento.bin$" "^gestdesc: quitada de la lista C:.DESCARGA.lento.bin$"
miracap "(GESTOR) «Cancelada», con palabras" gd8 texto 0 0 1360 768 "Cancelada"
mira "(GESTOR) al cerrar se guarda la lista" "^gestdesc: adiós$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "(GESTOR) ni una excepción ni una queja del núcleo"; else ko "(GESTOR) el núcleo se ha quejado:"; grep "excepción\|\*\*\*" $S | head -3 | sed 's/^/        /'; fi
sano $K/a.img
if grep -q "^$K/a.img: [0-9]* files" $P/fsck.txt; then ok "(GESTOR) el disco queda sano"; else ko "(GESTOR) el disco no queda sano:"; sed 's/^/        /' $P/fsck.txt | head -4; fi
local f mal=
for f in chico.txt otro.txt prog.exe corte.bin grande.bin mediano.bin; do
  saca $K/a.img "DESCARGA/$f" $K/x.bin && cmp -s $K/x.bin $K/srv/$f || mal="$mal $f"
done
saca $K/a.img "DESCARGA/Final del servidor.txt" $K/x.bin && cmp -s $K/x.bin $K/srv/destino.txt || mal="$mal «Final del servidor.txt»"
if [ -z "$mal" ]; then ok "(GESTOR) lo bajado, en C:\\DESCARGA, igual octeto a octeto que lo del servidor (y «Final del servidor.txt» con su nombre largo)"
else ko "(GESTOR) no está o no es igual:$mal ($(mdir -i $K/a.img ::DESCARGA 2>&1 | tr -s ' ' | tr '\n' '|' | cut -c1-300))"; fi
if ! saca $K/a.img DESCARGA/eicar.com $K/x.bin && ! saca $K/a.img DESCARGA/nohay $K/x.bin && ! saca $K/a.img DESCARGA/lento.bin $K/x.bin \
   && ! mdir -i $K/a.img ::DESCARGA 2> /dev/null | grep -qi "\.par"; then ok "(GESTOR) EICAR, apartado por Escudo; el 404 y lo cancelado, sin restos"
else ko "(GESTOR) lo que queda: $(mdir -i $K/a.img ::DESCARGA 2>&1 | tr -s ' ' | tr '\n' '|' | cut -c1-300)"; fi
if saca $K/a.img DESCARGA/TRABAJOS/GESTOR.LST $K/a.lst && head -1 $K/a.lst | grep -q "^GESTDESC 1" && grep -q "^limite=128" $K/a.lst \
   && grep -q "^P.*Prueba uno" $K/a.lst && [ "$(grep -c '^D' $K/a.lst)" = 9 ]; then ok "(GESTOR) GESTOR.LST (en C:\\DESCARGA\\TRABAJOS): el límite, el paquete y las nueve que quedan"
else ko "(GESTOR) GESTOR.LST: $(tr '\r\n\t' '|| ' < $K/a.lst 2> /dev/null | cut -c1-400)"; fi

# ---- 2. la orden DESCARGA de la consola (sin escritorio) ----
cp $K/d.img $K/b.img
ESCRIBE=1 DISCO=$K/b.img ARRANQUE=ordenes MODULOS= QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" \
  "md otra" ":pausa 1" "descarga $U/lento.bin c:\\otra" ":pausa 3" "descarga $U/chico.txt c:\\nohay\\x" ":pausa 3" "descarga" ":pausa 2" "apagar" > $K/b.sal 2>&1
tr -d '\r' < $K/b.sal  > $K/b.txt
S=$K/b.txt
mira "(GESTOR) consola: «DESCARGA dirección carpeta» la pone en la cola del gestor" "^Puesta en la cola del gestor de descargas: $U/lento.bin$" "^  -> C:.OTRA.lento.bin$" "^(El gestor no está abierto"
if mdir -i $K/b.img ::DESCARGA/TRABAJOS 2> /dev/null | grep -q "ENT"; then ok "(GESTOR) sin escritorio, se deja para cuando se abra el gestor (una .ENT en C:\\DESCARGA\\TRABAJOS)"
else ko "(GESTOR) no hay .ENT: $(mdir -i $K/b.img ::DESCARGA/TRABAJOS 2>&1 | tr -s ' ' | tr '\n' '|' | cut -c1-300)"; fi
if grep -q "no existe" $S && ! grep -q "chico.txt -> C:.NOHAY" $S; then ok "(GESTOR) consola: una carpeta que no existe se dice (y no se pone en la cola)"
else ko "(GESTOR) consola, carpeta que no existe: $(grep -i 'nohay\|existe' $S | head -3 | tr '\n' '|')"; fi
mira "(GESTOR) «DESCARGA» sola: cómo se usa" "^Uso: DESCARGA http.s.://servidor/camino .carpeta.$"

# ---- 3. a 1024 x 768: el gestor la recoge y baja; se cierra a mitad ----
CAPTURAS=$G ESCRIBE=1 DISCO=$K/b.img ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 MODULOS= MEMORIA=256 QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh "" ":pausa 4" ":tecla meta_l-r" ":pausa 1" ":escribe gestdesc" ":tecla ret" ":hasta 40 1 gestdesc: lista" \
  ":hasta 30 1 gestdesc: empieza C:.OTRA.lento.bin" ":pausa 10" ":captura gd11" ":tecla alt-f4" ":hasta 20 1 gestdesc: adi" ":pausa 2" > $K/c.sal 2>&1
tr -d '\r' < $K/c.sal  > $K/c.txt
S=$K/c.txt
mira "(GESTOR) a 1024 x 768: la ventana cabe (984 de ancho) y recoge lo de la consola" "^gestdesc: lista (984 x " "^gestdesc: a la cola $U/lento.bin -> C:.OTRA.lento.bin$" "^gestdesc: empieza C:.OTRA.lento.bin$"
miracap "(GESTOR) a 1024 x 768 se ven todas las columnas y los botones" gd11 texto 0 0 1024 768 "lento.bin" texto 0 0 1024 768 "Bajando" \
  texto 0 0 1024 768 "Bajar" texto 0 0 1024 768 "Carpeta"
mira "(GESTOR) al cerrar a mitad, se para (y se guarda)" "^gestdesc: parada al cerrar C:.OTRA.lento.bin$\|^gestdesc: adiós$"

# ---- 4. otro arranque: sigue donde iba ----
CAPTURAS=$G ESCRIBE=1 DISCO=$K/b.img ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 MODULOS= MEMORIA=256 QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh "" ":pausa 4" ":tecla meta_l-r" ":pausa 1" ":escribe gestdesc" ":tecla ret" ":hasta 40 1 gestdesc: lista" \
  ":hasta 60 1 gestdesc: hecha C:.OTRA.lento.bin" ":pausa 2" ":captura gd12" ":tecla alt-f4" ":hasta 20 1 gestdesc: adi" ":pausa 2" > $K/e.sal 2>&1
tr -d '\r' < $K/e.sal  > $K/e.txt
S=$K/e.txt
mira "(GESTOR) tras «reiniciar», la lista guardada sigue" "^gestdesc: lista cargada, 1 descargas$" "^gestdesc: empieza C:.OTRA.lento.bin$" "^gestdesc: hecha C:.OTRA.lento.bin"
if grep -q "^/lento.bin range=bytes=[1-9][0-9]*- .* bien$" $K/srv/pedidos.txt; then ok "(GESTOR) y sigue donde iba: lento.bin, con Range ($(grep -o '^/lento.bin range=bytes=[0-9]*-' $K/srv/pedidos.txt | tail -1 | cut -d= -f3))"
else ko "(GESTOR) lento.bin no sigue con Range: $(grep '^/lento' $K/srv/pedidos.txt | tr '\n' '|')"; fi
if saca $K/b.img OTRA/lento.bin $K/x.bin && cmp -s $K/x.bin $K/srv/lento.bin; then ok "(GESTOR) lento.bin (3 MB, en dos arranques), igual que el del servidor"
else ko "(GESTOR) lento.bin no está o no es igual ($(stat -c %s $K/x.bin 2> /dev/null) octetos)"; fi
if ! grep -q "excepción\|\*\*\*" $K/c.txt $K/e.txt; then ok "(GESTOR) ni una excepción (a 1024 x 768)"; else ko "(GESTOR) el núcleo se ha quejado:"; grep -h "excepción\|\*\*\*" $K/c.txt $K/e.txt | head -3 | sed 's/^/        /'; fi
sano $K/b.img
if grep -q "^$K/b.img: [0-9]* files" $P/fsck.txt; then ok "(GESTOR) el disco queda sano"; else ko "(GESTOR) el disco no queda sano:"; sed 's/^/        /' $P/fsck.txt | head -4; fi

# ---- 5. el Navegador: lo grande va al gestor ----
cp $K/d.img $K/n.img
printf 'Inicio=%s/pagina.html\r\nMotorDesde=1\r\n' "$U" > $K/NAVEGA.INI
mcopy -o -i $K/n.img $K/NAVEGA.INI ::NAVEGA/
CAPTURAS=$G ESCRIBE=1 DISCO=$K/n.img ARRANQUE=escritorio MODULOS= MEMORIA=192 QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" \
  ":pausa 3" ":doble 62 260" ":hasta 40 1 navega: " ":pausa 12" ":clic 400 350" ":hasta 30 1 gestdesc: lista" \
  ":hasta 60 1 gestdesc: hecha C:.DESCARGA.navgrande.bin" ":pausa 2" ":captura gd13" > $K/n.sal 2>&1
tr -d '\r' < $K/n.sal  > $K/n.txt
S=$K/n.txt
mira "(GESTOR) Navegador: lo grande (más de MotorDesde) va al gestor, que se abre solo y lo baja" \
  "^navega: descarga: al gestor $U/navgrande.bin -> C:.DESCARGA.navgrande.bin (2097152 octetos)$" "^gestdesc: lista (" \
  "^gestdesc: a la cola $U/navgrande.bin -> C:.DESCARGA.navgrande.bin$" "^gestdesc: hecha C:.DESCARGA.navgrande.bin"
if grep -q "^navega: descarga: al motor\|^navega: descarga: hecha C:.DESCARGA.navgrande" $S; then ko "(GESTOR) el Navegador no se lo ha dado al gestor"; fi
if saca $K/n.img DESCARGA/navgrande.bin $K/x.bin && cmp -s $K/x.bin $K/srv/navgrande.bin; then ok "(GESTOR) navgrande.bin (2 MB), bajado por el gestor, igual que el del servidor"
else ko "(GESTOR) navgrande.bin no está o no es igual ($(stat -c %s $K/x.bin 2> /dev/null) octetos)"; fi
miracap "(GESTOR) la ventana del gestor, delante del Navegador" gd13 texto 0 0 800 600 "navgrande.bin"
if ! grep -q "excepción\|\*\*\*" $S; then ok "(GESTOR) ni una excepción (con el Navegador)"; else ko "(GESTOR) el núcleo se ha quejado:"; grep "excepción\|\*\*\*" $S | head -3 | sed 's/^/        /'; fi
[ -n "${GUARDA_CAPTURAS:-}" ] && mkdir -p "$GUARDA_CAPTURAS" && cp $G/gd*.ppm "$GUARDA_CAPTURAS/"
kill $SPID 2> /dev/null; wait $SPID 2> /dev/null
}
