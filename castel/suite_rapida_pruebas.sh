#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# suite_rapida_pruebas.sh - las pruebas del propio lanzador de la suite rápida
# (castel/suite_rapida.sh), en lo que toca a borrar y parar como root:
#
#   SR-1  una carpeta con nombre raro («…/suite-rapida-x/../..», con espacios,
#         con comodines) se rechaza y no se borra nada;
#   SR-2  mata para lo de la suite (las sesiones apuntadas, lo que cuelga del
#         «corre», lo que trabaja dentro) y NO lo que solo mira (un «tail -f»
#         de un registro de la carpeta); KILL solo a lo suyo;
#   SR-3  viejas borra las carpetas que se quedaron (más de 12 h, con marca, sin
#         nadie dentro), pero no sigue un enlace con nombre de carpeta vieja;
#   SR-5  un apunte viejo de $R/pids cuyo número es ahora de otro proceso (otro
#         arranque) no para a nadie; al acabar una parte su apunte ya no está;
#   TUBERÍA  una parte que deja algo en segundo plano con la salida abierta no
#         cuelga «parte», y el plazo se respeta;
#   SR-6  la memoria de NASM: un enlace no se coge, con NASMENV no se usa, una
#         entrada estropeada se tira; y en el lanzador, una entrada cambiada a
#         propósito (un octeto, con su suma) da ROJO «la memoria de NASM no
#         coincide» y se tira, y la corrida normal dice la suma del núcleo;
#   SR-7  la memoria que guarda el lanzador entre corridas es SOLO el núcleo:
#         otra entrada puesta en ella (cambiada a propósito, con su suma) ni se
#         sube al PC ni se queda;
#   LANZADOR  el lanzador entero, de verdad (DONDE=aqui, la raíz de mentira,
#         SUITE_RAPIDA_PRUEBA=1 para no pedir tmpfs ni QEMU): crea su carpeta,
#         lleva el árbol, corre «errores» y acaba VERDE y limpio (solo dentro de
#         un repositorio git; corre de verdad pruebas.sh «errores», ~10 s);
#
# Corren en ESTE equipo (sin QEMU; unos segundos), con una raíz de mentira en
# /tmp (SUITE_RAPIDA_RAIZ) en vez de /mnt/castelpc, y con un «sudo» de mentira
# delante en el PATH: lo que en el PC haría root lo hace aquí el usuario de
# siempre, en sus propias carpetas y con sus propios procesos (así las pruebas
# no borran ni paran nada como root, y no hace falta sudo). Se pueden correr
# como un usuario cualquiera, también en el PC.
#
#   castel/suite_rapida_pruebas.sh        → «== N bien, M mal ==», código 0 si todo bien
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
L=$AQUI/suite_rapida.sh
bien=0 mal=0
ok() { echo "  OK   $*"; bien=$((bien + 1)); }
ko() { echo "  FAIL $*"; mal=$((mal + 1)); }
RAIZ=$(mktemp -d /tmp/srprueba.XXXXXX) || exit 3
BIN=$(mktemp -d /tmp/srprueba-bin.XXXXXX) || exit 3
export SUITE_RAPIDA_RAIZ=$RAIZ
# el sudo de mentira: «sudo -n VAR=x orden…» → «env VAR=x orden…», sin cambiar de usuario
printf '#!/bin/bash\n[ "${1:-}" = -n ] && shift\nexec env "$@"\n' > "$BIN/sudo"; chmod +x "$BIN/sudo"
export PATH=$BIN:$PATH
[ "$(sudo -n id -u)" = "$(id -u)" ] || { echo "el sudo de mentira no va"; exit 3; }
miron= grepon=
fin() {    # (también lo que la prueba de SR-2 haya dejado en marcha: solo lo suyo, por número o por su «sleep 777…»)
  [ -n "$miron$grepon" ] && kill $miron $grepon 2> /dev/null
  pkill -KILL -u "$(id -u)" -f '^sleep 777[1-9]0[1-4]$' 2> /dev/null
  rm -rf --one-file-system -- "$RAIZ" "$BIN"
}
trap fin EXIT
# las funciones del lanzador, sin lanzar nada
funciones() { sed -n "/^$1() {/,/^}/p" "$L"; }
eval "$(funciones carpeta_buena; funciones borra)"
eval "$(grep -E "^APUNTA(_YO)?='" "$L")"; export APUNTA APUNTA_YO
lista() { (cd "$RAIZ" && find . | LC_ALL=C sort); }

echo "== SR-1: las carpetas raras no se borran (raíz de mentira: $RAIZ) =="
mkdir -p "$RAIZ/suite-rapida-canario/base" "$RAIZ/suite-rapida-a b" "$RAIZ/fuera"
echo pío > "$RAIZ/suite-rapida-canario/canario"; echo pío > "$RAIZ/suite-rapida-a b/canario"; echo pío > "$RAIZ/fuera/canario"
antes=$(lista)
malas=("$RAIZ/suite-rapida-x/../.." "$RAIZ/suite-rapida-x/.." "$RAIZ/suite-rapida-a b" "$RAIZ/suite-rapida-*"
       "$RAIZ/suite-rapida-canario/../fuera" "$RAIZ/suite-rapida-canario/1/.." "$RAIZ/suite-rapida-" "$RAIZ/suite-rapida-canario/"
       "$RAIZ/suite-rapida-x;rm" "$RAIZ/../suite-rapida-x" "/tmp/suite-rapida-x" "" "$RAIZ/suite-rapida-canario/1 2")
for m in "${malas[@]}"; do
  carpeta_buena "$m" parte && ko "carpeta_buena acepta «$m»" || ok "carpeta_buena no acepta «$m»"
  borra "$m" 2> /dev/null && ko "borra «$m» dice que sí" || ok "borra «$m»: no"
  bash "$L" mata "$m" 2> /dev/null && ko "mata «$m» dice que sí" || ok "mata «$m»: no"
  bash "$L" corre "$m" 1 1 > /dev/null 2>&1 && ko "corre «$m» dice que sí" || ok "corre «$m»: no"
  bash "$L" parte "$m" 1 errores 60 0 7 > /dev/null 2>&1 && ko "parte «$m» dice que sí" || ok "parte «$m»: no"
done
# con la carpeta buena pero el resto malo: la parte («1/../..»), el nombre, el plazo
for a in "1 errores 60 0 1/../.." "1 errores 60 0 ../fuera" "1 ../x 60 0 7" "1 errores 6;0 0 7" "3 errores 60 0 7" "1 errores 60 x 7"; do
  bash "$L" parte "$RAIZ/suite-rapida-canario" $a > /dev/null 2>&1 && ko "parte con «$a» dice que sí" || ok "parte con «$a»: no"
done
[ "$(lista)" = "$antes" ] && ok "no se ha borrado ni creado nada en la raíz ($(echo "$antes" | wc -l) entradas, iguales)" || ko "algo ha cambiado en la raíz: $(diff <(echo "$antes") <(lista) | tr '\n' ' ')"
carpeta_buena "$RAIZ/suite-rapida-123456" && carpeta_buena "$RAIZ/suite-rapida-123456/12" parte && ! carpeta_buena "$RAIZ/suite-rapida-123456/12" \
  && ok "las buenas sí: suite-rapida-123456 y, como parte, suite-rapida-123456/12" || ko "carpeta_buena no acepta las buenas"
mkdir -p "$RAIZ/suite-rapida-borrable/1/t"; echo x > "$RAIZ/suite-rapida-borrable/1/t/x"
borra "$RAIZ/suite-rapida-borrable/1" && [ ! -e "$RAIZ/suite-rapida-borrable/1" ] && [ -d "$RAIZ/suite-rapida-borrable" ] && ok "borra una parte buena (y solo ella)" || ko "borra no borra una parte buena"
borra "$RAIZ/suite-rapida-borrable" && [ ! -e "$RAIZ/suite-rapida-borrable" ] && ok "borra una carpeta buena" || ko "borra no borra una carpeta buena"
if git -C "$AQUI" rev-parse > /dev/null 2>&1; then
  SUITE_RAPIDA_RAIZ="$RAIZ/x/../.." bash "$L" -j 1 errores > "$RAIZ/fuera/lanzador.txt" 2>&1; r=$?
  [ $r = 3 ] && grep -q 'SUITE_RAPIDA_RAIZ rara' "$RAIZ/fuera/lanzador.txt" && ok "el lanzador no acepta SUITE_RAPIDA_RAIZ=…/x/../.. (código 3)" || ko "el lanzador con una raíz rara: código $r: $(head -2 "$RAIZ/fuera/lanzador.txt")"
  rm -f "$RAIZ/fuera/lanzador.txt"
else
  echo "  (fuera del repositorio: sin la prueba del lanzador con una raíz rara)"
fi

echo "== SR-2: mata para lo de la suite y no lo que solo mira =="
R=$RAIZ/suite-rapida-matatest R2=$RAIZ/suite-rapida-otra
mkdir -p "$R/pids" "$R/res" "$R/1" "$R/2" "$R2/pids"
echo una línea > "$R/res/x.log"
vivo() { if [ "$1" = "sleep 777302" ]; then kill -0 "$(cut -d' ' -f1 "$R/pids/corre")" 2> /dev/null; else pgrep -u "$(id -u)" -f "^$1\$" > /dev/null; fi; }    # (777302 lleva otro argv[0]: por su número)
espera() { local i; for i in $(seq 50); do [ -s "$1" ] && return 0; sleep 0.1; done; return 1; }
# una parte (como en «parte»: su sesión, apuntada en pids/1): un hijo, un huérfano y uno que no hace caso a TERM
setsid -f bash -c 'bash -c "$APUNTA" > "$0/pids/1"; cd "$0/1"; sleep 777101 & (sleep 777102 &); bash -c "trap \"\" TERM; exec sleep 777103" & exec sleep 777104' "$R"
# otra parte (pids/2): mata de la parte 1 no la toca
setsid -f bash -c 'bash -c "$APUNTA" > "$0/pids/2"; cd "$0/2"; exec sleep 777201' "$R"
# el «corre» (apuntado en pids/corre, con su línea de órdenes de verdad) y un hijo suyo, en otra sesión
setsid -f bash -c 'bash -c "$APUNTA_YO" _ $$ > "$0/pids/corre"; sleep 777301 & exec -a "bash $0/corredor.sh corre $0 1 1" sleep 777302' "$R"
# un número de «corre» que ya es de otro (reutilizado): ese y su hijo, ni tocarlos
setsid -f bash -c 'bash -c "$APUNTA_YO" _ $$ > "$0/pids/corre"; sleep 777401 & exec sleep 777402' "$R2"
# huérfanos que trabajan dentro de la carpeta, sin sesión apuntada: uno normal y uno que no hace caso a TERM
setsid -f bash -c 'cd "$0"; exec sleep 777501' "$R"
setsid -f bash -c 'cd "$0"; trap "" TERM; exec sleep 777502' "$R"
# lo que solo mira: un «tail -f» del registro (desde fuera) y un grep que la nombra
( cd /tmp && exec tail -f "$R/res/x.log" > /dev/null ) & miron=$!
( cd /tmp && exec bash -c 'while sleep 1; do grep -q x "$0/res/x.log"; done' "$R" ) & grepon=$!
espera "$R/pids/1"; espera "$R/pids/2"; espera "$R/pids/corre"; espera "$R2/pids/corre"; sleep 0.5
todos=(777101 777102 777103 777104 777201 777301 777302 777401 777402 777501 777502)
n=0; for x in "${todos[@]}"; do vivo "sleep $x" && n=$((n + 1)); done
[ $n = ${#todos[@]} ] && ok "en marcha los ${#todos[@]} de la prueba" || ko "solo $n de ${#todos[@]} en marcha"
bash "$L" mata "$R/1"; r=$?
[ $r = 0 ] && ok "mata de la parte 1: código 0" || ko "mata de la parte 1: código $r"
for x in 777101 777102 777104; do vivo "sleep $x" && ko "mata de la parte 1: sleep $x sigue (es de su sesión)" || ok "mata de la parte 1: sleep $x (de su sesión) parado"; done
vivo "sleep 777103" && ko "el que no hace caso a TERM, de la sesión de la parte 1, sigue (le tocaba KILL)" || ok "el que no hace caso a TERM, de su sesión: parado con KILL"
vivo "sleep 777201" && ok "mata de la parte 1 no toca la parte 2" || ko "mata de la parte 1 ha parado la parte 2"
bash "$L" mata "$R"; r=$?
[ $r = 0 ] && ok "mata de la carpeta: código 0" || ko "mata de la carpeta: código $r"
for x in 777201 777301 777302 777501; do vivo "sleep $x" && ko "mata de la carpeta: sleep $x sigue" || ok "mata de la carpeta: sleep $x parado"; done
vivo "sleep 777502" && ok "el huérfano que trabaja dentro y no hace caso a TERM sigue: KILL solo a lo de la suite" || ko "al huérfano de dentro (no apuntado) le ha llegado KILL"
kill -0 $miron 2> /dev/null && ok "el «tail -f» del registro (solo mira) sigue vivo" || ko "mata ha parado el «tail -f» que solo miraba"
kill -0 $grepon 2> /dev/null && ok "el bucle con grep que nombra la carpeta sigue vivo" || ko "mata ha parado el grep que solo miraba"
bash "$L" mata "$R2"
vivo "sleep 777401" && vivo "sleep 777402" && ok "un «corre» apuntado que ya es otro proceso (número reutilizado): ni él ni su hijo se tocan" || ko "mata ha parado un proceso ajeno con el número del corre"
kill $miron $grepon 2> /dev/null; miron= grepon=
pkill -KILL -u "$(id -u)" -f '^sleep 777[1-5]0[1-4]$'
wait 2> /dev/null

echo "== SR-3: viejas no sigue enlaces =="
eval "$(funciones viejas)"
rm -rf --one-file-system -- "$RAIZ"/suite-rapida-*
mkdir -p "$RAIZ/fuera/objetivo" "$RAIZ/suite-rapida-vieja/res" "$RAIZ/suite-rapida-nueva" "$RAIZ/suite-rapida-ocupada" "$RAIZ/suite-rapida-marcaenlace"
for c in fuera/objetivo suite-rapida-vieja suite-rapida-nueva suite-rapida-ocupada; do echo x > "$RAIZ/$c/.suite-rapida"; done
echo pío > "$RAIZ/fuera/objetivo/canario"
touch -d '2 days ago' "$RAIZ/fuera/objetivo/.suite-rapida" "$RAIZ/suite-rapida-vieja/.suite-rapida" "$RAIZ/suite-rapida-ocupada/.suite-rapida"
ln -s "$RAIZ/fuera/objetivo" "$RAIZ/suite-rapida-enlace"                                  # el enlace con nombre de carpeta vieja
ln -s "$RAIZ/fuera/objetivo/.suite-rapida" "$RAIZ/suite-rapida-marcaenlace/.suite-rapida"  # una carpeta con la marca enlazada
( cd "$RAIZ/suite-rapida-ocupada" && exec sleep 777601 ) & ocupa=$!
sleep 0.3
viejas > "$RAIZ/fuera/viejas.txt" 2>&1
kill $ocupa 2> /dev/null; wait $ocupa 2> /dev/null
[ ! -e "$RAIZ/suite-rapida-vieja" ] && ok "la carpeta vieja de verdad (más de 12 h, sin nadie) se borra" || ko "la carpeta vieja no se ha borrado"
[ -L "$RAIZ/suite-rapida-enlace" ] && [ -f "$RAIZ/fuera/objetivo/canario" ] && [ -f "$RAIZ/fuera/objetivo/.suite-rapida" ] \
  && ok "el enlace con nombre de carpeta vieja: ni se sigue ni se borra lo de detrás (el canario sigue)" || ko "viejas ha seguido el enlace"
[ -d "$RAIZ/suite-rapida-marcaenlace" ] && ok "una carpeta con la marca enlazada (a una marca vieja) no se borra" || ko "viejas se ha fiado de una marca enlazada"
[ -d "$RAIZ/suite-rapida-nueva" ] && ok "la carpeta de menos de 12 h se queda" || ko "viejas ha borrado una carpeta nueva"
[ -d "$RAIZ/suite-rapida-ocupada" ] && ok "la carpeta vieja con alguien trabajando dentro se queda" || ko "viejas ha borrado una carpeta con alguien dentro"
borra "$RAIZ/suite-rapida-enlace" 2> /dev/null && ko "borra acepta un enlace" || { [ -L "$RAIZ/suite-rapida-enlace" ] && ok "borra no acepta un enlace (ni lo quita)"; }

echo "== SR-5: apuntes viejos con el número reutilizado, y el apunte se borra al acabar =="
R3=$RAIZ/suite-rapida-apuntes R4=$RAIZ/suite-rapida-parte
mkdir -p "$R3/pids" "$R4/pids" "$R4/res" "$R4/base/castel"
# otra sesión cualquiera (la «batería de otro», que también corre como el usuario de las partes)
setsid -f bash -c 'echo $$ > "$0/ajena"; exec sleep 777701' "$R3"
# y otro «corre» de mentira con la línea de órdenes buena (y un hijo)
setsid -f bash -c 'echo $$ > "$0/ajeno-corre"; sleep 777702 & exec -a "bash $0/corredor.sh corre $0 1 1" sleep 777703' "$R3"
espera "$R3/ajena"; espera "$R3/ajeno-corre"; sleep 0.3
a1=$(cat "$R3/ajena") a2=$(cat "$R3/ajeno-corre")
# los apuntes viejos: el número es el de ahora, el arranque el de otro proceso que ya no está
echo "$a1 1" > "$R3/pids/7"; echo "$a2 1" > "$R3/pids/corre"
# y uno sin arranque (de antes de SR-5): tampoco vale
echo "$a1" > "$R3/pids/8"
bash "$L" mata "$R3"
vivo "sleep 777701" && ok "la sesión con el número de un apunte viejo (otro arranque) no recibe nada" || ko "mata ha parado una sesión ajena por un apunte viejo"
kill -0 "$a2" 2> /dev/null && vivo "sleep 777702" && ok "el «corre» con el número de un apunte viejo (otro arranque), ni él ni su hijo" || ko "mata ha parado un corre ajeno por un apunte viejo"
# con el arranque bueno, sí (para ver que la prueba de arriba no pasa por no mirar)
bash -c "$APUNTA_YO" _ "$a1" > "$R3/pids/7"
bash "$L" mata "$R3"
vivo "sleep 777701" && ko "con el arranque bueno, la sesión apuntada sigue" || ok "con el arranque bueno, la sesión apuntada sí se para"
pkill -u "$(id -u)" -f '^sleep 77770[23]$'; kill "$a2" 2> /dev/null
# una parte de verdad («parte» del lanzador) con un pruebas.sh de mentira que
# deja un huérfano en su sesión y copia su apunte para verlo luego
cat > "$R4/base/castel/pruebas.sh" <<'PR'
#!/bin/bash
cp "$SUITE_RAPIDA_SESION" "${SUITE_RAPIDA_SESION%/pids/*}/res/apunte-visto"
(sleep 777801 > /dev/null 2>&1 &)    # (sin la salida: si no, «parte» espera a que cierre la tubería)
echo "  OK   de mentira"; echo "== 1 bien, 0 mal =="
PR
chmod +x "$R4/base/castel/pruebas.sh"
MEMORIA_NASM= bash "$L" parte "$R4" 1 errores 60 0 5 > "$RAIZ/fuera/parte.txt" 2>&1
grep -q '== 1 bien, 0 mal ==' "$RAIZ/fuera/parte.txt" && [ "$(cut -d' ' -f1 "$R4/res/errores.1.rc" 2> /dev/null)" = 0 ] && ok "la parte de mentira corre (código 0)" || ko "la parte de mentira no ha ido: $(cat "$RAIZ/fuera/parte.txt")"
[[ $(cat "$R4/res/apunte-visto" 2> /dev/null) =~ ^[0-9]+\ [0-9]+$ ]] && ok "mientras corría, su apunte («número arranque»: $(cat "$R4/res/apunte-visto")) estaba" || ko "la parte no tenía su apunte: «$(cat "$R4/res/apunte-visto" 2> /dev/null)»"
[ ! -e "$R4/pids/5" ] && ok "tras acabar la parte, su apunte ya no está" || ko "el apunte de la parte se ha quedado: $(cat "$R4/pids/5")"
[ ! -e "$R4/5" ] && ok "y su carpeta tampoco" || ko "la carpeta de la parte se ha quedado"
sleep 0.5; vivo "sleep 777801" && ko "el huérfano que dejó la parte en su sesión sigue" || ok "el huérfano que dejó la parte en su sesión, parado"

echo "== TUBERÍA: lo que se queda con la salida abierta no cuelga la parte =="
R5=$RAIZ/suite-rapida-tuberia
mkdir -p "$R5/pids" "$R5/res" "$R5/base/castel"
cat > "$R5/base/castel/pruebas.sh" <<'PR'
#!/bin/bash
case $SOLO in
  cuelga) sleep 777901 & echo "  OK   deja un sleep con la salida abierta"; echo "== 1 bien, 0 mal ==" ;;
  plazo) sleep 777902 & echo "empieza"; sleep 40; echo "== 1 bien, 0 mal ==" ;;
esac
PR
chmod +x "$R5/base/castel/pruebas.sh"
t0=$(date +%s); MEMORIA_NASM= timeout 120 bash "$L" parte "$R5" 1 cuelga 60 0 1 > "$RAIZ/fuera/cuelga.txt" 2>&1; r=$?; t=$(( $(date +%s) - t0 ))
[ $r = 0 ] && [ $t -lt 20 ] && ok "la parte que deja un «sleep» con la salida abierta acaba sola ($t s)" || ko "la parte se cuelga con un «sleep» de salida abierta (código $r, $t s)"
grep -q '== 1 bien, 0 mal ==' "$R5/res/cuelga.1.log" && grep -q '^[0-9]* == 1 bien, 0 mal ==$' "$R5/res/cuelga.1.tlog" && ok "su .log y su .tlog, completos" || ko "faltan líneas en el .log o el .tlog: $(cat "$R5/res/cuelga.1.tlog" 2> /dev/null | tr '\n' '|')"
sleep 0.5; vivo "sleep 777901" && ko "el «sleep» que se quedó con la salida sigue vivo" || ok "y el «sleep» que se quedó, parado (mata, por su sesión)"
t0=$(date +%s); MEMORIA_NASM= timeout 120 bash "$L" parte "$R5" 1 plazo 3 0 2 > "$RAIZ/fuera/plazo.txt" 2>&1; r=$?; t=$(( $(date +%s) - t0 ))
[ "$(cut -d' ' -f1 "$R5/res/plazo.1.rc" 2> /dev/null)" = 124 ] && grep -q 'NO ACABÓ (plazo de 3 s)' "$RAIZ/fuera/plazo.txt" && [ $t -lt 20 ] \
  && ok "con un «sleep» de salida abierta y el plazo de 3 s: NO ACABÓ, a los $t s (código 124)" || ko "el plazo no se respeta: $t s, $(cat "$R5/res/plazo.1.rc" 2> /dev/null), $(cat "$RAIZ/fuera/plazo.txt")"
sleep 0.5; vivo "sleep 777902" && ko "el «sleep» de la parte pasada de plazo sigue vivo" || ok "y lo de la parte pasada de plazo, parado"
[ -z "$(ls -A "$R5/pids")" ] && ok "sin apuntes que se queden en pids/" || ko "se han quedado apuntes: $(ls "$R5/pids")"

echo "== SR-6: la memoria de NASM (el envoltorio) =="
if command -v nasm > /dev/null; then
  M=$RAIZ/fuera/memoria; mkdir -p "$M" "$RAIZ/fuera/n"
  printf 'bits 16\nmov ax, bx\nfoo: jmp foo\ndb "hola"\n' > "$RAIZ/fuera/n/a.asm"
  nasm -f bin "$RAIZ/fuera/n/a.asm" -o "$RAIZ/fuera/n/bueno.bin"
  nv() { NASM_MEMORIA=$M NASM_MINIMO=1 NASM_TRAZA=$RAIZ/fuera/n/traza bash "$AQUI/suite_rapida_nasm.sh" -f bin "$RAIZ/fuera/n/a.asm" -o "$RAIZ/fuera/n/$1.bin" 2> /dev/null; }
  ultima() { grep -v '^tarda ' "$RAIZ/fuera/n/traza" | tail -n 1 | cut -d' ' -f1; }
  nv 1 && [ "$(ultima)" = nuevo ] && cmp -s "$RAIZ/fuera/n/1.bin" "$RAIZ/fuera/n/bueno.bin" && ok "la primera vez, nuevo (y sale lo mismo que NASM)" || ko "la primera vez no es «nuevo» o sale otra cosa"
  k=$(ls "$M"/*.bin | head -1); k=${k##*/}; k=${k%.bin}
  [ -f "$M/$k.sum" ] && [ "$(cat "$M/$k.sum")" = "$(sha256sum < "$RAIZ/fuera/n/bueno.bin" | cut -c1-64)" ] && ok "la entrada guarda su suma (.sum)" || ko "la entrada no guarda su suma"
  nv 2 && [ "$(ultima)" = hecho ] && cmp -s "$RAIZ/fuera/n/2.bin" "$RAIZ/fuera/n/bueno.bin" && ok "la segunda, hecho" || ko "la segunda no es «hecho»"
  NASMENV=-w+all nv 3 && [ "$(ultima)" = directo ] && ok "con NASMENV puesto, directo (no se usa la memoria)" || ko "con NASMENV se ha usado la memoria: $(ultima)"
  # un enlace en la memoria, a algo que no es lo de NASM: no se coge
  printf 'MALO' > "$RAIZ/fuera/n/malo.bin"; mv "$M/$k.bin" "$RAIZ/fuera/n/guardado.bin"; ln -s "$RAIZ/fuera/n/malo.bin" "$M/$k.bin"
  nv 4 && cmp -s "$RAIZ/fuera/n/4.bin" "$RAIZ/fuera/n/bueno.bin" && [ "$(ultima)" != hecho ] && ok "un enlace puesto en la memoria no se coge ($(ultima))" || ko "se ha cogido un enlace de la memoria"
  rm -f "$M"/*; nv 5 > /dev/null
  # una entrada estropeada (un octeto cambiado, la suma de antes): se tira y se ensambla de verdad
  printf '\xff' | dd of="$M/$k.bin" bs=1 seek=0 conv=notrunc 2> /dev/null
  nv 6 && cmp -s "$RAIZ/fuera/n/6.bin" "$RAIZ/fuera/n/bueno.bin" && grep -q '^estropeada ' "$RAIZ/fuera/n/traza" && ok "una entrada estropeada (su suma no cuadra) se tira y sale lo de NASM" || ko "se ha cogido una entrada estropeada"
else
  echo "  (sin nasm aquí: sin las pruebas del envoltorio)"
fi

echo "== LANZADOR: crea su carpeta, corre «errores» y acaba limpio (y SR-6: la suma del núcleo) =="
if git -C "$AQUI" rev-parse > /dev/null 2>&1 && [ -f "$AQUI/ccastel.py" ] && command -v nasm > /dev/null; then
  rm -rf --one-file-system -- "$RAIZ"/suite-rapida-*
  ML=$(git -C "$AQUI" rev-parse --show-toplevel)/build/suite-rapida/memoria-nasm
  # (un núcleo pequeño, para no esperar los 7-8 minutos del de verdad; ML: la memoria del lanzador, que se guarda aparte y se repone)
  [ -d "$ML" ] && mv "$ML" "$RAIZ/fuera/memoria-guardada"
  lanza() { local s=$1; shift; ( cd "$AQUI" && DONDE=aqui SUITE_RAPIDA_PRUEBA=1 SUITE_RAPIDA_NUCLEO=nucleo64/hola.cas SUITE_RAPIDA_NASM_MINIMO=1 \
              timeout 600 bash "$L" -j 1 --sin-repetir "$@" errores ) > "$RAIZ/fuera/$s" 2>&1; }
  lanza lanzador.txt; r=$?
  grep -q '^Llevo el árbol de ' "$RAIZ/fuera/lanzador.txt" && ok "el lanzador crea su carpeta y lleva el árbol" || ko "el lanzador no llega a crear su carpeta: $(grep -m 2 'PARO\|no puedo' "$RAIZ/fuera/lanzador.txt")"
  grep -qE 'errores +[0-9]+ s +== [0-9]+ bien, 0 mal ==' "$RAIZ/fuera/lanzador.txt" && ok "corre la parte «errores»: $(grep -oE '== [0-9]+ bien, 0 mal ==' "$RAIZ/fuera/lanzador.txt" | head -1)" || ko "la parte «errores» no ha ido bien en el lanzador"
  grep -q '^SUITE: .* · CORRIDA DE PRUEBA · VERDE$' "$RAIZ/fuera/lanzador.txt" && ok "la línea SUITE lleva «CORRIDA DE PRUEBA»" || ko "la corrida de prueba no lo dice en la línea SUITE: $(grep '^SUITE' "$RAIZ/fuera/lanzador.txt")"
  in=$(ls "$(git -C "$AQUI" rev-parse --show-toplevel)"/build/suite-rapida/*/informe.txt -t | head -1)
  grep -q '^CORRIDA DE PRUEBA (SUITE_RAPIDA_PRUEBA=1, núcleo nucleo64/hola.cas, NASM_MINIMO=1)' "$in" && ok "y el informe también, con lo que la hace de prueba" || ko "el informe no dice que es de prueba ($in)"
  [ $r = 0 ] && grep -q '^SUITE: .* VERDE$' "$RAIZ/fuera/lanzador.txt" && ok "acaba VERDE con código 0: $(grep '^SUITE:' "$RAIZ/fuera/lanzador.txt")" || ko "el lanzador acaba con el código $r: $(tail -n 3 "$RAIZ/fuera/lanzador.txt" | tr '\n' ' ')"
  [ -z "$(ls -d "$RAIZ"/suite-rapida-* 2> /dev/null)" ] && ok "y no deja su carpeta en la raíz" || ko "el lanzador ha dejado: $(ls -d "$RAIZ"/suite-rapida-*)"
  sv=$(grep -oE 'Núcleo probado \(SEMILLA.BIN\): sha256 [0-9a-f]{64}' "$RAIZ/fuera/lanzador.txt" | grep -oE '[0-9a-f]{64}')
  [ -n "$sv" ] && ok "dice la suma del núcleo probado (${sv:0:16}…) y que la memoria coincide" || ko "no dice la suma del núcleo: $(grep -i 'núcleo' "$RAIZ/fuera/lanzador.txt")"
  # SR-6: una entrada de la memoria del lanzador cambiada A PROPÓSITO (un octeto, y su suma puesta al día)
  e=$(grep -l . "$ML"/*.sum 2> /dev/null | while read -r x; do [ "$(cat "$x")" = "$sv" ] && echo "${x%.sum}"; done | head -1)
  if [ -n "$e" ]; then
    printf '\xff' | dd of="$e.bin" bs=1 seek=100 conv=notrunc 2> /dev/null; sha256sum < "$e.bin" | cut -c1-64 > "$e.sum"
    lanza lanzador2.txt; r=$?
    [ $r = 1 ] && grep -q '^SUITE: .* la memoria de NASM no coincide · .*ROJO$' "$RAIZ/fuera/lanzador2.txt" && ok "con una entrada cambiada a propósito: ROJO «la memoria de NASM no coincide» (código 1)" || ko "con una entrada cambiada: código $r, $(grep '^SUITE' "$RAIZ/fuera/lanzador2.txt")"
    [ ! -e "$e.bin" ] && ok "y esa entrada se tira (de la memoria del lanzador)" || ko "la entrada cambiada sigue en la memoria del lanzador"
    lanza lanzador3.txt; r=$?
    [ $r = 0 ] && grep -q "Núcleo probado (SEMILLA.BIN): sha256 $sv" "$RAIZ/fuera/lanzador3.txt" && ok "la siguiente, VERDE otra vez y con la misma suma" || ko "la siguiente corrida: código $r"
    # SR-7: otra entrada (no el núcleo), cambiada a propósito y con su suma, puesta en la memoria del lanzador
    x=$(printf 'otra' | sha256sum | cut -c1-64)
    printf 'MALO' > "$ML/$x.bin"; sha256sum < "$ML/$x.bin" | cut -c1-64 > "$ML/$x.sum"; : > "$ML/$x.err"
    lanza lanzador4.txt --conserva; r=$?
    cp4=$(ls -d "$RAIZ"/suite-rapida-* 2> /dev/null | head -1)
    [ $r = 0 ] && [ -n "$cp4" ] && [ ! -e "$cp4/nasm/$x.bin" ] && [ -n "$(ls "$cp4"/nasm/*.bin 2> /dev/null)" ] \
      && ok "SR-7: otra entrada puesta en la memoria del lanzador no se sube al PC (el núcleo sí)" || ko "SR-7: la otra entrada ha llegado al PC o no ha subido nada (código $r, «$cp4»)"
    [ ! -e "$ML/$x.bin" ] && [ ! -e "$ML/$x.sum" ] && ok "SR-7: y no se queda en la memoria del lanzador (solo el núcleo: $(ls "$ML" | tr '\n' ' '))" || ko "SR-7: la otra entrada sigue en la memoria del lanzador"
    grep -q 'cogida «hecha» 1 veces' "$RAIZ/fuera/lanzador4.txt" && ok "SR-7: el núcleo de la memoria sí se coge (hecho)" || ko "SR-7: el núcleo no se ha cogido de la memoria: $(grep -i núcleo "$RAIZ/fuera/lanzador4.txt")"
    [ -n "$cp4" ] && borra "$cp4"
  else
    ko "no encuentro en la memoria del lanzador la entrada del núcleo"
  fi
  rm -rf --one-file-system -- "$ML"; [ -d "$RAIZ/fuera/memoria-guardada" ] && mv "$RAIZ/fuera/memoria-guardada" "$ML"
else
  echo "  (fuera del repositorio: sin la prueba del lanzador entero)"
fi

echo "== $bien bien, $mal mal =="
exit $((mal > 0))
