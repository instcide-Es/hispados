# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_unica.sh - la parte 60 (SOLO=unica) de pruebas.sh, que lee este
# archivo («.»): (VENTANA-ÚNICA, 28/11/2026) los programas de una sola
# ventana, el tope de ventanas y los cerrojos con nombre (nucleo32/unica.cas),
# con los ayudantes de pruebas.sh (ok, ko, mira, miracap) y sus carpetas
# ($AQUI, $P, $G).
#
# Carlos, en la tableta: «He abierto 20 ventanas de Wi-Fi y no sé cuántas de
# antivirus. No hay límite.» Aquí, a 800 x 600:
#   1. el Wi-Fi (el icono de la red de la bandeja, en (698, 581), con la radio
#      simulada), el Escudo (su icono, en (721, 581), y «Escudo (antivirus)»
#      de los más usados del menú Inicio, en (110, 257)), «Programas y
#      actualizaciones» (el dock, en (426, 528), y «Actualizar» y «Programas
#      instalados» del menú) y el Administrador de dispositivos (del menú),
#      abiertos cinco veces (o tres) cada uno: una sola ventana, delante; y
#      la del Wi-Fi, minimizada, vuelve con otro clic en su icono;
#   2. 30 Blocs de notas (Logo+R, «bloc»): se abren 16 (TOPE_VENTANAS) y el
#      resto, el aviso «Hay demasiadas ventanas abiertas (16)...»; cerrando
#      uno, se puede abrir otro;
#   3. dos PAQUETES a la vez (un programa de prueba, DOBLE, los lanza sin
#      esperar: «QUITA lento /LENTO», que tarda, y «LISTA»): el segundo dice
#      «ya se está actualizando» y espera a que acabe el primero; y si el
#      primero se acaba a la fuerza, el cerrojo deja de ser suyo (el segundo
#      no espera: no queda un cerrojo viejo).

parte_unica() {
echo "== (VENTANA-ÚNICA) Hispa-Pentium: los programas de una sola ventana, el tope de ventanas y PAQUETES de uno en uno =="
local K=$P/unica S n
rm -rf $K; mkdir -p $K/f $G
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $K/semilla.asm > /dev/null && nasm -f bin $K/semilla.asm -o $K/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for p in upaquete:PAQUETES uactual:ACTUALIZ uprogram:PROGRAMA udisposi:DISPOSIT; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${p%%:*}.cas -o $K/${p%%:*}.asm > /dev/null && nasm -f bin $K/${p%%:*}.asm -o $K/f/${p##*:}.BIN || { ko "${p%%:*}.cas no compila"; return; }
done
$AQUI/nucleo32/disco.sh $K/d.img 32 red wifisim escudo > $K/disco.txt 2>&1 || { ko "disco.sh no hace el disco: $(tail -n 2 $K/disco.txt)"; return; }
# (PROGRAMA también en \HISPA: ACTUALIZ abre \HISPA\PROGRAMA.BIN, como en un
# sistema instalado; y con \HISPA, la red lee de ahí su RED.INI: el Wi-Fi simulado)
mmd -i $K/d.img ::HISPA && mcopy -o -i $K/d.img $K/f/PAQUETES.BIN $K/f/ACTUALIZ.BIN $K/f/PROGRAMA.BIN $K/f/DISPOSIT.BIN ::/ \
  && mcopy -n -i $K/d.img ::RED.INI $K/RED.INI && mcopy -o -i $K/d.img $K/f/PROGRAMA.BIN $K/RED.INI ::HISPA/ || { ko "no se copian los programas al disco"; return; }
ok "el núcleo (con unica.cas y la llamada 239), PAQUETES, ACTUALIZ, PROGRAMA y DISPOSIT compilan; el disco lleva la red con el Wi-Fi simulado y el Escudo"

# 1. una sola ventana: el Wi-Fi, el Escudo, Programas y actualizaciones y el
# Administrador de dispositivos, desde la bandeja, el menú y el dock
CAPTURAS=$G DISCO=$K/d.img ARRANQUE="escritorio conred" MEMORIA=256 MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 60 1 la red va por el Wi-Fi" ":pausa 4" \
  ":clic 698 581" ":pausa 0.3" ":clic 698 581" ":pausa 0.3" ":clic 698 581" ":pausa 4" ":clic 698 581" ":pausa 1" ":clic 698 581" ":pausa 2" ":captura un1" \
  ":clic 180 583" ":pausa 1.5" ":captura un2" ":clic 698 581" ":pausa 2" ":captura un3" ":tecla alt-f4" ":pausa 2" \
  ":clic 721 581" ":pausa 0.3" ":clic 721 581" ":pausa 4" ":clic 721 581" ":pausa 1" ":clic 40 585" ":pausa 1" ":escribe escudo" ":pausa 1" ":tecla ret" ":pausa 1.5" \
  ":clic 40 585" ":pausa 1" ":escribe escudo" ":pausa 1" ":tecla ret" ":pausa 2" ":captura un4" ":tecla alt-f4" ":pausa 2" \
  ":clic 426 528" ":pausa 0.3" ":clic 426 528" ":pausa 5" ":clic 40 585" ":pausa 1" ":clic 300 338" ":pausa 1.5" ":clic 40 585" ":pausa 1" ":clic 300 338" ":pausa 1.5" \
  ":clic 40 585" ":pausa 1" ":clic 330 308" ":pausa 2" ":captura un5" ":tecla alt-f4" ":pausa 2" \
  ":clic 40 585" ":pausa 1" ":clic 310 270" ":pausa 0.5" ":clic 40 585" ":pausa 1" ":clic 310 270" ":pausa 4" ":clic 40 585" ":pausa 1" ":clic 310 270" ":pausa 2" ":captura un6" \
  > $K/a.sal 2>&1
tr -d '\r' < $K/a.sal > $K/a.txt
S=$K/a.txt
cuenta() { grep -c -- "$1" $S; }
if [ "$(cuenta 'escritorio: lanzo .REDWIFI.BIN')" = 1 ] && [ "$(cuenta '^unica: REDWIFI.BIN \(ya está abierto\|se está abriendo\)')" = 5 ] && [ "$(cuenta '^unica: en marcha REDWIFI.BIN')" = 1 ]; then
  ok "el icono del Wi-Fi de la bandeja, cinco veces (tres seguidas, antes de que salga la ventana): se lanza REDWIFI una vez; las demás, «se está abriendo» o su ventana, delante"
else ko "el Wi-Fi se ha lanzado $(cuenta 'unica: en marcha REDWIFI.BIN') veces ($(cuenta '^unica: REDWIFI.BIN') veces «ya abierto»)"; grep "REDWIFI" $S | head -10 | sed 's/^/        /'; fi
miracap "una sola ventana del Wi-Fi, con un solo botón en la barra de tareas" un1 negrita 80 0 720 80 "Wi-Fi" texto 108 572 264 594 "Wi-Fi" notexto 268 572 640 594 "Wi-Fi"
miracap "minimizada con su botón de la barra de tareas, no se ve" un2 notexto 80 0 720 80 "Wi-Fi"
miracap "y otro clic en el icono de la bandeja la saca otra vez, delante (no abre otra)" un3 negrita 80 0 720 80 "Wi-Fi" notexto 268 572 640 594 "Wi-Fi"
if [ "$(cuenta 'escritorio: lanzo .*ESCUDO.BIN')" = 1 ] && [ "$(cuenta '^unica: ESCUDO.BIN \(ya está abierto\|se está abriendo\)')" = 4 ]; then
  ok "el Escudo, tres veces desde la bandeja y dos desde el menú Inicio («Escudo (antivirus)», con /VENTANA): una sola ventana"
else ko "el Escudo se ha lanzado $(cuenta 'escritorio: lanzo .*ESCUDO.BIN') veces"; grep "ESCUDO" $S | head -10 | sed 's/^/        /'; fi
miracap "y se ve una sola, delante, con un solo botón en la barra" un4 negrita 80 0 720 80 Escudo texto 108 572 264 594 Escudo notexto 268 572 640 594 Escudo
if [ "$(cuenta '^unica: en marcha PROGRAMA.BIN')" = 1 ] && [ "$(cuenta '^unica: en marcha ACTUALIZ.BIN')" = 1 ] && [ "$(cuenta '^unica: \(ACTUALIZ\|PROGRAMA\).BIN \(ya está abierto\|se está abriendo\)')" -ge 3 ]; then
  ok "«Programas y actualizaciones», desde el dock (dos clics seguidos: el dock puede tomarlos por uno), dos con «Actualizar» del menú y una con «Programas instalados»: ACTUALIZ una vez, que abre PROGRAMA (por la llamada 41) una vez; las demás, la misma ventana delante"
else ko "PROGRAMA se ha lanzado $(cuenta 'unica: en marcha PROGRAMA.BIN') veces y ACTUALIZ $(cuenta 'unica: en marcha ACTUALIZ.BIN')"; grep "ACTUALIZ\|PROGRAMA" $S | head -12 | sed 's/^/        /'; fi
miracap "y es una sola ventana" un5 negrita 0 0 500 40 "Programas y actualizaciones" texto 108 572 264 594 "Programas" notexto 268 572 640 594 "Programas"
if [ "$(cuenta '^unica: en marcha DISPOSIT.BIN')" = 1 ] && [ "$(cuenta '^unica: DISPOSIT.BIN \(ya está abierto\|se está abriendo\)')" = 2 ]; then
  ok "el Administrador de dispositivos, tres veces desde el menú: una sola ventana"
else ko "el Administrador de dispositivos se ha lanzado $(cuenta 'unica: en marcha DISPOSIT.BIN') veces"; grep "DISPOSIT" $S | head -8 | sed 's/^/        /'; fi
miracap "con un solo botón en la barra" un6 texto 108 572 264 594 "Administrador" notexto 268 572 640 594 "Administrador"

# 2. el tope: 30 Blocs de notas (Logo+R, «bloc»)
local tecl=() i
for i in $(seq 30); do tecl+=(":tecla meta_l-r" ":pausa 0.6" ":tecla backspace" ":tecla backspace" ":tecla backspace" ":tecla backspace" ":escribe bloc" ":tecla ret" ":pausa 1.2"); done
CAPTURAS=$G DISCO=$K/d.img ARRANQUE=escritorio MEMORIA=256 MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 8" "${tecl[@]}" ":pausa 1" ":captura un7" \
  ":tecla ret" ":pausa 1" ":tecla alt-f4" ":pausa 1.5" ":tecla alt-f4" ":pausa 2" ":tecla meta_l-r" ":pausa 0.6" ":tecla backspace" ":tecla backspace" ":tecla backspace" ":tecla backspace" ":escribe bloc" ":tecla ret" ":pausa 3" ":captura un8" > $K/b.sal 2>&1
tr -d '\r' < $K/b.sal > $K/b.txt
S=$K/b.txt
n=$(cuenta 'escritorio: lanzo .BLOC.BIN')
if [ "$n" = 17 ] && [ "$(cuenta '^unica: tope: Hay demasiadas ventanas abiertas (16)\. Cierre alguna para abrir otra\.$')" = 14 ] && ! grep -q "No se puede abrir\|sin memoria\|excepción\|\*\*\*" $S; then
  ok "30 Blocs de notas: se abren 16 (el tope), los otros 14 dicen «Hay demasiadas ventanas abiertas (16). Cierre alguna para abrir otra.» (ni «No se puede abrir», ni sin memoria, ni una excepción); y al cerrar uno, se abre otro"
else ko "30 Blocs: $n lanzados, $(cuenta '^unica: tope') topes"; grep "tope\|No se puede\|excepción\|\*\*\*" $S | head -6 | sed 's/^/        /'; fi
miracap "el aviso, en español y claro" un7 texto 100 200 700 360 "Hay demasiadas ventanas abiertas (16). Cierre alguna para abrir otra."
miracap "y con uno cerrado, el nuevo (sin aviso)" un8 notexto 100 200 700 360 "Hay demasiadas ventanas"

# 3. PAQUETES, de uno en uno (en un sistema «instalado»: C:\HISPA, con el
# paquete «lento» de 12 archivos, puesto a mano con su registro)
cat > $K/udoble.cas <<'CAS'
módulo UDoble
    modelo usuario
    importar Llamadas, Textos32
    variable a: arreglo [64] de byte
    función principal(): byte
        variable t1, t2: nat32
        argumentos(a, 64)
        t1 := lanzar("\\HISPA\\PAQUETES.BIN", "quita lento /lento")
        dormir(150)
        si iguales_sin_caja(a, "matar") entonces
            acabar_hija(t1)
            esperar(t1)
            escribir("doble: la primera, acabada a la fuerza\n")
        fin
        t2 := lanzar("\\HISPA\\PAQUETES.BIN", "lista")
        esperar(t2)
        escribir("doble: la segunda ha acabado\n")
        si no iguales_sin_caja(a, "matar") entonces
            esperar(t1)
            escribir("doble: la primera ha acabado\n")
        fin
        devolver 0
    fin
fin UDoble.
CAS
python3 -I $AQUI/ccastel.py $K/udoble.cas -o $K/udoble.asm -I $AQUI/nucleo32 > /dev/null && nasm -f bin $K/udoble.asm -o $K/f/DOBLE.BIN || { ko "el programa de prueba (DOBLE) no compila"; return; }
local F=$K/f args=() k
mkdir -p $F/l
for k in $(seq -w 1 12); do printf 'el archivo %s del paquete lento\r\n' $k > $F/l/L$k.TXT; args+=("$F/l/L$k.TXT=\\LENTO\\L$k.TXT"); done
python3 -I $AQUI/../tools/hpq.py crea $F/LENTO.HPQ --nombre lento --version 1.0 --descripcion 'Un paquete que tarda en quitarse' "${args[@]}" > $K/hpq.txt 2>&1 \
  && python3 -I $AQUI/../tools/hpq.py registro $F/LENTO.HPQ $F/LENTO.PQI >> $K/hpq.txt 2>&1 || { ko "hpq.py no hace el paquete lento: $(tail -n 2 $K/hpq.txt)"; return; }
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uordenes.cas -o $K/uordenes.asm > /dev/null && nasm -f bin $K/uordenes.asm -o $F/ORDENES.BIN || { ko "uordenes.cas no compila"; return; }
mkfs.fat -F 32 -s 1 -n HISPA -C $K/sis.img 65536 > /dev/null && mmd -i $K/sis.img ::HISPA ::HISPA/PAQUETES ::LENTO \
  && mcopy -i $K/sis.img $F/ORDENES.BIN $F/PAQUETES.BIN ::HISPA/ && mcopy -i $K/sis.img $F/DOBLE.BIN ::/ && mcopy -i $K/sis.img $F/LENTO.PQI ::HISPA/PAQUETES/ \
  && mcopy -i $K/sis.img $F/l/*.TXT ::LENTO/ || { ko "no se hace el disco del sistema"; return; }
cp $K/sis.img $K/s2.img
ESCRIBE=1 SATA=$K/sis.img MEMORIA=64 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "doble" ":hasta 60 1 doble: la primera ha acabado" ":pausa 1" > $K/c.sal 2>&1
tr -d '\r' < $K/c.sal > $K/c.txt
S=$K/c.txt
mira "dos PAQUETES a la vez: la segunda (LISTA) dice que ya se está actualizando y espera; cuando acaba la primera (QUITA lento, despacio), sigue; y LISTA ya no ve «lento»" \
  "^unica: el cerrojo PAQUETES, para la tarea [0-9]*$" "^unica: el cerrojo PAQUETES es de la tarea [0-9]*: la [0-9]* espera$" \
  "^paquetes: ya se está actualizando (lo hace la tarea [0-9]*): espero a que acabe\.\.\.$" "^paquetes: ya ha acabado la otra; sigo$" "^doble: la segunda ha acabado$" "^doble: la primera ha acabado$"
if [ "$(grep -n '^paquetes: ya ha acabado la otra; sigo$' $S | cut -d: -f1)" -gt "$(grep -n 'quitado lento\|lento quitado\|^Hecho\.' $S | head -1 | cut -d: -f1)" ] 2> /dev/null \
  && ! sed -n "$(grep -n '^paquetes: ya ha acabado la otra; sigo$' $S | cut -d: -f1),\$p" $S | grep -q '^  lento '; then
  ok "y en orden: la segunda sigue después de que la primera haya quitado el paquete (no lo ve en su lista)"
else ko "el orden de las dos no es el bueno:"; grep -n "paquetes\|lento\|Hecho\|doble" $S | head -16 | sed 's/^/        /'; fi
if ! mdir -i $K/sis.img ::LENTO 2> /dev/null | grep -q 'L01 *TXT' && fsck.fat -n $K/sis.img > /dev/null 2>&1; then ok "el paquete lento se ha quitado entero y el disco está sano (fsck.fat)"
else ko "el paquete lento no se ha quitado bien (o el disco no está sano)"; fi
ESCRIBE=1 SATA=$K/s2.img MEMORIA=64 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "doble matar" ":hasta 60 1 doble: la segunda ha acabado" ":pausa 1" > $K/d.sal 2>&1
tr -d '\r' < $K/d.sal > $K/d.txt
S=$K/d.txt
if grep -q '^doble: la primera, acabada a la fuerza$' $S && grep -q '^doble: la segunda ha acabado$' $S && ! grep -q 'ya se está actualizando' $S \
  && [ "$(grep -c '^unica: el cerrojo PAQUETES, para la tarea' $S)" = 2 ]; then
  ok "con la primera acabada a la fuerza (a media tarea), el cerrojo deja de ser suyo: la segunda lo toma sin esperar (no queda un cerrojo viejo)"
else ko "con la primera acabada a la fuerza, la segunda no lo toma bien:"; grep "unica\|paquetes\|doble" $S | head -10 | sed 's/^/        /'; fi
if ! grep -q "excepción\|\*\*\*" $K/a.txt $K/c.txt $K/d.txt; then ok "en esas sesiones, ni una excepción ni una queja del núcleo"
else ko "el núcleo se ha quejado:"; grep -h "excepción\|\*\*\*" $K/a.txt $K/c.txt $K/d.txt | head -4 | sed 's/^/        /'; fi
}
