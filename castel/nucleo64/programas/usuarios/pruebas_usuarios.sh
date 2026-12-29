#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/usuarios/pruebas_usuarios.sh SALIDA - las cuentas de
# Hispa-64 (USUARIOS y ENTRAR, con cuentas.c) en el anfitrión (Linux, sin root):
# compilados con -DCU_PRUEBA y -DCU_CASA (la casa, en SALIDA/casa; sin núcleo;
# quién lo pide, de CU_PRUEBA_UID: sin ella, uid 0). Eso solo existe al
# compilar: los de verdad no miran el entorno.
#   - lo de siempre: lista, crea, clave, admin, borra (la casa a borrados), el
#     único administrador, la contraseña del que lo pide;
#   - (E0-a) el cerrojo de la base: una orden que espera la contraseña mientras
#     otra escribe no pisa lo de la otra (USUARIOS y ENTRAR), no resucita una
#     cuenta borrada, y doce «crea» a la vez dejan doce cuentas con doce uid;
#     con una pausa entre leer y escribir, una espera a la otra, y el mutante
#     sin flock pierde una; con el cerrojo ocupado, se espera y se dice;
#   - (E0-b) el nombre visible: ni saltos de línea, ni «:», ni caracteres de
#     control; y una base ya rota (líneas larguísimas, repetidas, de más) ni
#     da cuentas de regalo ni se pisa al escribir;
#   - (E0-c) al crear una cuenta se quita lo que el Panel guardaba a nombre de
#     una de antes con su nombre (2fa.txt, conocidas.txt).
# SALIDA no tiene que existir (no se borra nada de antes). Última línea:
# «usuarios-anfitrion: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
A=${1:?uso: pruebas_usuarios.sh SALIDA}
[ -e "$A" ] && { echo "pruebas_usuarios.sh: «$A» ya existe: otra carpeta (no se borra nada)" >&2; exit 2; }
mkdir -p "$A"; A=$(cd "$A" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
espera() { local i; for i in $(seq 1 $(($3 * 10))); do grep -aqE -- "$2" "$1" 2> /dev/null && return 0; sleep 0.1; done; return 1; }
corta() { tr '\n\r' '|~' | cut -c1-"${1:-300}"; }
echo "== las cuentas (USUARIOS y ENTRAR), en el anfitrión =="
MC=$R/terceros/monocypher
C=$A/casa; B=$C/.hispa/usuarios
mkdir -p "$A/bin" "$C/.hispa"
W="-Wall -Wextra -Wno-unused-parameter -Wno-unused-result -Wno-format-truncation"
haz() {   # SALIDA FUENTE [-D...]: con cuentas.c y monocypher
  local s=$1 f=$2; shift 2
  # shellcheck disable=SC2086
  gcc -std=gnu11 -O2 $W -DCU_PRUEBA -DCU_CASA="\"$C\"" "$@" -I"$AQUI" -I"$MC" -o "$A/bin/$s" "$f" "$AQUI/cuentas.c" "$MC/monocypher.c" 2>> "$A/cc.txt"
}
: > "$A/cc.txt"
if haz USUARIOS "$AQUI/usuarios.c" && haz ENTRAR "$AQUI/entrar.c" && haz haz_phc "$AQUI/../servidor/panel/pruebas/haz_phc.c" && haz prueba_cuentas "$AQUI/prueba_cuentas.c"; then
  if grep -q "usuarios/[a-z_]*\.[ch]:.*warning" "$A/cc.txt"; then ko "[compilar] avisos: $(grep 'warning' "$A/cc.txt" | head -3 | corta)"
  else ok "[compilar] USUARIOS, ENTRAR y cuentas.c sin avisos (gcc $W)"; fi
else ko "[compilar] $(grep -m3 error "$A/cc.txt" | corta)"; echo "usuarios-anfitrion: $BIEN bien, $MAL mal"; exit 1; fi
U() { "$A/bin/USUARIOS" "$@" 2>&1; }
pc=$("$A/bin/prueba_cuentas" 2>&1); x=$?
# (el mutante sin la defensa de fondo de cu_escribe: las piezas tienen que caer)
if haz prueba_cuentas-mutante "$AQUI/prueba_cuentas.c" -DCU_MUTANTE_SIN_DEFENSA; then pm=$("$A/bin/prueba_cuentas-mutante" 2>&1); xm=$?; else pm="no se compila"; xm=0; fi
if [ $x = 0 ] && [ $xm != 0 ] && [ "$(grep -c 'MAL: defensa de fondo' <<< "$pm")" -ge 25 ]; then
  ok "[piezas] $(tail -2 <<< "$pc" | paste -sd ';') (cu_visible_valido, cu_clave_valida, cu_lee_e, cu_olvida y la defensa de fondo al escribir: 31 cambios malos, ninguno llega a la base); el mutante sin la defensa deja pasar $(grep -c 'MAL: defensa de fondo' <<< "$pm"): la prueba lo caza"
else ko "[piezas] prueba_cuentas (código $x): $(corta <<< "$pc") // el mutante sin la defensa (código $xm): $(grep -c 'MAL' <<< "$pm") MAL"; fi
rm -f "$B" "$B.cerrojo"
CL='Clave-ñ€9x'; PHC=$("$A/bin/haz_phc" "$CL"); PHC2=$("$A/bin/haz_phc" "Otra-clave-2")
base() {   # la base de siempre: una administradora, una cuenta normal y una sin contraseña
  { echo "# Hispa-64: las cuentas (nombre:uid:administrador:nombre visible:contraseña, en Argon2id). Con USUARIOS, no a mano."
    echo "anamaria:1000:1:Ana María:$PHC"; echo "pepe:1001:0:Pepe:$PHC2"; echo "nueva:1002:0:Nueva:"; } > "$B"
  rm -f "$B.uid"   # (base nueva, contador nuevo: [E0-4] el último uid dado, que si no pasa de una prueba a otra)
  mkdir -p "$C/anamaria" "$C/pepe" "$C/nueva"
}
cuentas() { grep -c '^[a-z]' "$B"; }
campo() { sed -n "s/^$1://p" "$B" | cut -d: -f"$2"; }   # CUENTA N (1 uid, 2 admin, 3 visible, 4 contraseña)

# ---- lo de siempre ----
base
o1=$(U lista)
o2=$(printf 'Luis-clave-1\nLuis-clave-1\n' | U crea luis)
o3=$(printf '\n' | U crea "Carolina María" --visible Carolina)
o4=$(printf 'x\ny\nAdmin-clave-3\nAdmin-clave-3\n' | U crea jefa --admin)
if grep -q "^USUARIOS: 3 usuarios:$" <<< "$o1" && grep -q "^  anamaria  *uid 1000, administrador, «Ana María», con contraseña$" <<< "$o1" && grep -q "^  nueva  *uid 1002, «Nueva», sin contraseña (la pondrá al entrar)$" <<< "$o1" \
   && grep -q "USUARIOS: cuenta «luis» creada: uid 1003, su casa /casa/luis$" <<< "$o2" && [ -d "$C/luis/Documentos" ] && grep -q '^luis:1003:0:luis:\$argon2id\$v=19\$m=65536,t=3,p=1\$[A-Za-z0-9+/]\{22\}\$[A-Za-z0-9+/]\{43\}$' "$B" \
   && grep -q "USUARIOS: cuenta «carolinamaria» creada: uid 1004, su casa /casa/carolinamaria; sin contraseña (la pondrá al entrar)$" <<< "$o3" && grep -q "^carolinamaria:1004:0:Carolina:$" "$B" \
   && grep -q "no son iguales: otra vez" <<< "$o4" && grep -q "USUARIOS: cuenta «jefa» creada: uid 1005, administrador, su casa /casa/jefa$" <<< "$o4" && [ "$(campo jefa 2)" = 1 ] && [ "$(cuentas)" = 6 ]; then
  ok "[siempre] lista; crea luis (con su contraseña, en Argon2id PHC), «Carolina María» (cuenta carolinamaria, sin contraseña) y jefa --admin (dos contraseñas distintas: otra vez): uid 1003, 1004 y 1005, cada una con su casa"
else ko "[siempre] lista y crea: $(corta 200 <<< "$o1") // $(corta 200 <<< "$o2") // $(corta 200 <<< "$o3") // $(corta 300 <<< "$o4") // $(cut -c1-40 "$B" | corta 400)"; fi
o1=$(printf 'x\nx\n' | U crea luis); o2=$(U crea "9-_" < /dev/null); o3=$(U crea firmware < /dev/null); mkdir -p "$C/ocupada"; o4=$(U crea ocupada < /dev/null)
o5=$(printf 'mala\n' | CU_PRUEBA_UID=1000 U crea otra); o6=$(printf 'Otra-clave-2\n' | CU_PRUEBA_UID=1001 U crea otra); o7=$(printf '%s\n\n' "$CL" | CU_PRUEBA_UID=1000 U crea otra)
if grep -q "ya hay una cuenta «luis»" <<< "$o1" && grep -q "«9-_» no vale para una cuenta" <<< "$o2" && grep -q "«firmware» no vale" <<< "$o3" && grep -q "ya hay algo que se llama ocupada en /casa" <<< "$o4" \
   && grep -q "contraseña mala: no se hace nada" <<< "$o5" && grep -q "solo un administrador crea cuentas" <<< "$o6" && grep -q "cuenta «otra» creada: uid 1006" <<< "$o7" && [ "$(cuentas)" = 7 ]; then
  ok "[siempre] crea: una que ya está, un nombre que no vale, «firmware» y una carpeta que ya hay en /casa, no; con la contraseña mala del que lo pide (3 s) o sin ser administrador, no; con la buena de la administradora, sí"
else ko "[siempre] crea, lo que no: $(corta 120 <<< "$o1") // $(corta 120 <<< "$o2") // $(corta 120 <<< "$o3") // $(corta 120 <<< "$o4") // $(corta 160 <<< "$o5") // $(corta 160 <<< "$o6") // $(corta 200 <<< "$o7")"; fi
a=$(campo pepe 4)
o1=$(printf 'Pepe-nueva-4\nPepe-nueva-4\n' | U clave pepe); b=$(campo pepe 4)
o2=$(printf 'Otra-clave-2\nx\nx\n' | CU_PRUEBA_UID=1001 U clave); o3=$(printf 'Pepe-nueva-4\nPepe-5\nPepe-5\n' | CU_PRUEBA_UID=1001 U clave); c=$(campo pepe 4)
o4=$(printf 'Pepe-5\nx\nx\n' | CU_PRUEBA_UID=1001 U clave anamaria); o5=$(U clave nadie < /dev/null)
if grep -q "USUARIOS: la contraseña de «pepe», cambiada$" <<< "$o1" && [ "$a" != "$b" ] && grep -q "contraseña mala: no se hace nada" <<< "$o2" && grep -q "la contraseña de «pepe», cambiada" <<< "$o3" && [ "$b" != "$c" ] \
   && grep -q "solo un administrador cambia la contraseña de otro" <<< "$o4" && [ "$(campo anamaria 4)" = "$PHC" ] && grep -q "no hay ninguna cuenta «nadie»" <<< "$o5"; then
  ok "[siempre] clave: la de otro (uid 0), la propia con la de ahora (con la de antes, no), la de otro sin ser administrador, no; una cuenta que no hay, no"
else ko "[siempre] clave: $(corta 160 <<< "$o1") // $(corta 160 <<< "$o2") // $(corta 160 <<< "$o3") // $(corta 200 <<< "$o4") // $(corta 100 <<< "$o5")"; fi
o1=$(U admin pepe si); x1=$(campo pepe 2); o2=$(U admin pepe no); x2=$(campo pepe 2)
o3=$(U admin jefa no); o4=$(U admin anamaria no); o5=$(U borra anamaria); o6=$(printf '%s\n' "$CL" | CU_PRUEBA_UID=1000 U borra anamaria)
o7=$(U borra luis); o8=$(U borra otra --casa); g=$(ls -d "$C/.hispa/borrados/luis-"* 2> /dev/null | head -1)
if grep -q "^USUARIOS: «pepe» es administrador$" <<< "$o1" && [ "$x1" = 1 ] && grep -q "^USUARIOS: «pepe» ya no es administrador$" <<< "$o2" && [ "$x2" = 0 ] && grep -q "«jefa» ya no es administrador" <<< "$o3" \
   && grep -q "«anamaria» es el único administrador: hace falta otro antes" <<< "$o4" && grep -q "es el único administrador" <<< "$o5" && grep -q "no se puede borrar la cuenta propia" <<< "$o6" && [ "$(campo anamaria 2)" = 1 ] \
   && grep -q "^USUARIOS: cuenta «luis» borrada; su casa, guardada en .*/.hispa/borrados/luis-[0-9]* (solo la ve uid 0)$" <<< "$o7" && [ -n "$g" ] && [ -d "$g/Documentos" ] && [ ! -e "$C/luis" ] \
   && grep -q "^USUARIOS: cuenta «otra» borrada, con su casa$" <<< "$o8" && [ ! -e "$C/otra" ] && ! grep -q "^luis:\|^otra:" "$B" && [ "$(cuentas)" = 5 ]; then
  ok "[siempre] admin si y no; la única administradora ni deja de serlo ni se borra; la cuenta propia no se borra; borra (su casa, a .hispa/borrados) y borra --casa"
else ko "[siempre] admin y borra: $(corta 100 <<< "$o1") // $(corta 100 <<< "$o2") // $(corta 100 <<< "$o4") // $(corta 100 <<< "$o5") // $(corta 160 <<< "$o6") // $(corta 200 <<< "$o7") // $(corta 100 <<< "$o8") // quedan $(cuentas)"; fi

# ---- (E0-a) el cerrojo de la base ----
# 1. «USUARIOS clave pepe» esperando la contraseña; mientras, otra orden crea a luis
base; a=$(campo pepe 4)
mkfifo "$A/f1"; "$A/bin/USUARIOS" clave pepe < "$A/f1" > "$A/a1.txt" 2>&1 & h=$!; exec 9> "$A/f1"
espera "$A/a1.txt" "Contraseña nueva de pepe" 20; o=$(printf 'Luis-clave-1\nLuis-clave-1\n' | U crea luis)
printf 'Pepe-nueva-4\nPepe-nueva-4\n' >&9; exec 9>&-; wait $h; unlink "$A/f1"
if grep -q "cuenta «luis» creada" <<< "$o" && grep -q "la contraseña de «pepe», cambiada" "$A/a1.txt" && grep -q "^luis:1003:" "$B" && [ "$(campo pepe 4)" != "$a" ] && [ "$(cuentas)" = 4 ]; then
  ok "[E0-a] «USUARIOS clave pepe» espera la contraseña; mientras, otra orden crea a luis: al acabar, están las dos cosas (la contraseña nueva de pepe y la cuenta de luis)"
else ko "[E0-a] «clave» que espera y «crea» a la vez: se pierde lo de la otra: quedan $(cuentas) cuentas ($(cut -d: -f1 "$B" | grep '^[a-z]' | paste -sd ' ')); crea dijo «$(corta 100 <<< "$o")»"; fi
# 2. ENTRAR parado en «Usuario:» (como la consola de un servidor, días); mientras, USUARIOS
# crea a marta; luego, en ENTRAR, una cuenta sin contraseña pone la suya
base
mkfifo "$A/f2"; "$A/bin/ENTRAR" < "$A/f2" > "$A/a2.txt" 2>&1 & h=$!; exec 9> "$A/f2"
espera "$A/a2.txt" "Usuario: " 20; o=$(printf '\n' | U crea marta)
printf 'nueva\nNueva-clave-7\nNueva-clave-7\n' >&9; exec 9>&-; wait $h; unlink "$A/f2"
if grep -q "cuenta «marta» creada" <<< "$o" && grep -q "ENTRAR: la contraseña de «nueva», puesta$" "$A/a2.txt" && grep -q "^marta:1003:" "$B" && [ -n "$(campo nueva 4)" ] && [ "$(cuentas)" = 4 ]; then
  ok "[E0-a] ENTRAR parado en «Usuario:»; mientras, USUARIOS crea a marta; después, en ENTRAR, «nueva» pone su primera contraseña: marta sigue en la base"
else ko "[E0-a] ENTRAR con la base leída antes: al poner una contraseña pisa lo escrito después: quedan $(cuentas) cuentas ($(cut -d: -f1 "$B" | grep '^[a-z]' | paste -sd ' ')); ENTRAR: $(grep -ao 'ENTRAR: .*' "$A/a2.txt" | corta 200)"; fi
# 3. «USUARIOS clave pepe» esperando; mientras, pepe se borra: no resucita
base
mkfifo "$A/f3"; "$A/bin/USUARIOS" clave pepe < "$A/f3" > "$A/a3.txt" 2>&1 & h=$!; exec 9> "$A/f3"
espera "$A/a3.txt" "Contraseña nueva de pepe" 20; o=$(U borra pepe)
printf 'Pepe-nueva-4\nPepe-nueva-4\n' >&9; exec 9>&-; wait $h; x=$?; unlink "$A/f3"
if grep -q "cuenta «pepe» borrada" <<< "$o" && ! grep -q "^pepe:" "$B" && [ "$(cuentas)" = 2 ] && [ $x != 0 ] && ! grep -q "cambiada" "$A/a3.txt"; then
  ok "[E0-a] «USUARIOS clave pepe» espera; mientras, pepe se borra: la orden que esperaba lo dice («$(grep -ao 'USUARIOS: .*' "$A/a3.txt" | tail -1 | cut -c1-110)») y pepe no vuelve a la base"
else ko "[E0-a] una cuenta borrada mientras otra orden esperaba, resucita: $(cut -d: -f1 "$B" | grep '^[a-z]' | paste -sd ' '); la que esperaba (código $x): $(grep -ao 'USUARIOS: .*' "$A/a3.txt" | corta 160)"; fi
# 4. doce «crea» a la vez
base
for k in $(seq 1 12); do ( printf '\n' | "$A/bin/USUARIOS" crea "p$k" > "$A/a4-$k.txt" 2>&1 ) & done; wait
n=$(grep -c '^p[0-9]*:' "$B"); nu=$(grep '^[a-z]' "$B" | cut -d: -f2 | sort -u | wc -l); nc=$(cat "$A"/a4-*.txt | grep -c "creada")
if [ "$n" = 12 ] && [ "$nu" = 15 ] && [ "$nc" = 12 ]; then ok "[E0-a] doce «USUARIOS crea» a la vez: las doce cuentas en la base, cada una con su uid (15 uid distintos de 15)"
else ko "[E0-a] doce «USUARIOS crea» a la vez: $nc dicen «creada», pero en la base hay $n de las 12, y $nu uid distintos de $(cuentas) cuentas"; fi
for k in $(seq 1 12); do unlink "$A/a4-$k.txt"; done
# 5. dos a la vez con una pausa de 400 ms entre leer y escribir (CU_PRUEBA_PAUSA_MS: solo en
# los de prueba): con el cerrojo, una espera a la otra y están las dos; y el MUTANTE sin
# flock (-DCU_MUTANTE_SIN_CERROJO) pierde una: la prueba caza que falte el cerrojo
dos() {   # PROGRAMA: «crea m1» y «crea m2» a la vez; cuántas de las dos quedan
  base; local t0; t0=$(date +%s%N)
  ( printf '\n' | CU_PRUEBA_PAUSA_MS=400 "$1" crea m1 > "$A/a5-1.txt" 2>&1 ) & ( printf '\n' | CU_PRUEBA_PAUSA_MS=400 "$1" crea m2 > "$A/a5-2.txt" 2>&1 ) & wait
  echo $(( ($(date +%s%N) - t0) / 1000000 )) > "$A/a5-ms.txt"; grep -c '^m[12]:' "$B"
  for d in m1 m2; do [ -d "$C/$d" ] && { rmdir "$C/$d/Documentos" "$C/$d/Descargas" "$C/$d/.config" "$C/$d"; }; done
}
n=$(dos "$A/bin/USUARIOS"); ms=$(cat "$A/a5-ms.txt"); nu=$(grep '^m[12]:' "$B" | cut -d: -f2 | sort -u | wc -l)
if haz USUARIOS-mutante "$AQUI/usuarios.c" -DCU_MUTANTE_SIN_CERROJO; then nm=$(dos "$A/bin/USUARIOS-mutante"); msm=$(cat "$A/a5-ms.txt"); else nm="no se compila"; msm=0; fi
if [ "$n" = 2 ] && [ "$nu" = 2 ] && [ "$ms" -ge 800 ] && [ "$nm" = 1 ]; then
  ok "[E0-a] dos «crea» a la vez con 400 ms entre leer y escribir: una espera a la otra ($ms ms) y quedan las dos, con uid distintos; el mutante sin flock pierde una ($msm ms): la prueba lo caza"
else ko "[E0-a] dos «crea» a la vez con pausa: quedan $n de 2 (uid distintos $nu) en $ms ms; el mutante sin flock: $nm de 2 en $msm ms (tenía que perder una)"; fi
# 6. el cerrojo ocupado por otro mucho rato: la orden espera lo suyo y dice que no (no escribe)
base
if command -v flock > /dev/null; then
  ( flock -x 8; sleep 30 ) 8> "$B.cerrojo" & hf=$!; sleep 0.3
  t0=$(date +%s); o=$(U admin pepe si); t1=$(date +%s)
  kill $hf 2> /dev/null; wait $hf 2> /dev/null
  o2=$(U admin pepe si)
  if grep -q "no se puede escribir la base: la base de cuentas está ocupada por otra orden" <<< "$o" && [ $((t1 - t0)) -ge 19 ] && [ $((t1 - t0)) -le 23 ] && grep -q "«pepe» es administrador" <<< "$o2" && [ "$(campo pepe 2)" = 1 ]; then
    ok "[E0-a] con el cerrojo tomado por otro proceso y sin soltarlo, «USUARIOS admin» espera $((t1 - t0)) s y dice que la base está ocupada, sin escribir; suelto, a la primera"
  else ko "[E0-a] el cerrojo ocupado: tras $((t1 - t0)) s dijo «$(corta 160 <<< "$o")»; luego «$(corta 100 <<< "$o2")»"; fi
else echo "  (sin flock(1) en el anfitrión: la prueba del cerrojo ocupado no se hace)"; fi

# ---- (E0-b) el nombre visible y una base rota ----
# 1. un salto de línea en el nombre visible: una línea de regalo (administradora, sin contraseña)
base
o=$(printf 'Equis-clave-1\nEquis-clave-1\n' | U crea equis --visible "$(printf 'Equis\nmalo:1005:1::')"); l=$(U lista)
if ! grep -q "^malo:" "$B" && ! grep -q "malo .*administrador" <<< "$l" && [ "$(grep -c '^[a-z]' "$B")" -le 4 ] && [ "$(grep -vc '^[a-z#]' "$B")" = 0 ]; then
  ok "[E0-b] «USUARIOS crea equis --visible 'Equis⏎malo:1005:1::'»: no ($(head -1 <<< "$o" | cut -c1-110)); en la base no hay ninguna cuenta «malo»"
else ko "[E0-b] un salto de línea en el nombre visible mete una línea en la base: $(grep -a 'malo' <<< "$l" | corta 200) // la base: $(cut -c1-40 "$B" | grep -v '^#' | corta 300)"; fi
# 2. un retorno de carro: al leerla, la línea se corta ahí y la cuenta se queda «sin contraseña»
base
o=$(printf 'Erre-clave-1\nErre-clave-1\n' | U crea erre --visible "$(printf 'Erre\rque')"); l=$(U lista)
if ! grep -q "erre .*sin contraseña" <<< "$l" && ! grep -q "$(printf '\r')" "$B"; then
  ok "[E0-b] «--visible 'Erre\\rque'» (un retorno de carro): no ($(head -1 <<< "$o" | cut -c1-110)); ninguna cuenta se queda «sin contraseña» al leer la base"
else ko "[E0-b] un retorno de carro en el nombre visible: la cuenta, creada con contraseña, se lee «sin contraseña» (la pondría el primero que entrara): $(grep -a 'erre' <<< "$l" | corta 200)"; fi
# 3. otros caracteres de control, 0x7F, «:», UTF-8 roto y uno larguísimo: nada raro en la base
base
malos=0; cuales=""
while IFS= read -r v; do
  v=$(printf '%b' "$v"); printf '\n' | U crea rara --visible "$v" > "$A/b3.txt"
  if grep -q "^rara:" "$B"; then
    vis=$(sed -n 's/^rara:[0-9]*:[01]:\(.*\):[^:]*$/\1/p' "$B")
    if [ "$(sed -n '/^rara:/p' "$B" | tr -cd ':' | wc -c)" != 4 ] || [ "$vis" != "$v" ] || LC_ALL=C grep -q '[[:cntrl:]]' <<< "$vis" || ! iconv -f UTF-8 -t UTF-8 <<< "$vis" > /dev/null 2>&1 || [ ${#vis} -gt 63 ]; then malos=$((malos + 1)); cuales="$cuales «$(printf '%q' "$v" | cut -c1-30)»"; fi
    U borra rara --casa > /dev/null
  fi
done <<'E'
Tab\tulador
Esc\033[2Jape
Su\0177primir
Dos:puntos
Lat\0351n-1 suelto
Corta\0303
\0355\0240\0200 sustituto
\0300\0257 de más
C1 \0302\0205 siguiente línea
Separa\0342\0200\0250línea
Nombre larguísimo que no cabe en los sesenta y tres octetos del campo y se cortaría por la mitad de una letra con acento: ñandú
E
o1=$(printf '\n' | U crea buena --visible "José Ángel Ñandú-O'Hara (el 2.º)"); o2=$(printf '\n' | U crea china --visible "王小明 😀")
if [ "$malos" = 0 ] && grep -q "^buena:1003:0:José Ángel Ñandú-O'Hara (el 2.º):$" "$B" && grep -q "^china:1004:0:王小明 😀:$" "$B"; then
  ok "[E0-b] el nombre visible: tabulador, ESC, 0x7F, «:», Latin-1 suelto, UTF-8 cortado, un sustituto, una forma de más, un C1, U+2028 y uno de más de 63 octetos: ninguno llega a la base cambiado ni cortado (se niegan); «José Ángel Ñandú-O'Hara (el 2.º)» y «王小明 😀», sí"
else ko "[E0-b] el nombre visible: $malos llegan a la base cambiados, cortados o con lo que no debe:$cuales // buena: $(corta 100 <<< "$o1") // china: $(corta 100 <<< "$o2")"; fi
unlink "$A/b3.txt"
# 4. leer una base ya rota: una línea larguísima (el trozo que sobra no es otra cuenta), una
# cuenta repetida, un uid repetido, un uid que no es un número, campos de menos
{ echo "# Hispa-64: las cuentas"; echo "anamaria:1000:1:Ana María:$PHC"
  printf '# %s' "$(head -c 509 /dev/zero | tr '\0' 'x')"; echo "cola:1010:1::"
  echo "pepe:1001:0:Pepe:$PHC2"; echo "pepe:1011:1:Pepe el otro:"; echo "doble:1000:1:El uid de Ana:"; echo "letras:1012x:1:Uid raro:"; echo "corta:1013:1"; echo "nueva:1002:0:Nueva:"; } > "$B"
l=$(U lista)
if grep -q "anamaria .*uid 1000, administrador" <<< "$l" && grep -q "pepe  *uid 1001, «Pepe»" <<< "$l" && grep -q "nueva  *uid 1002" <<< "$l" && ! grep -q "cola\|uid 1011\|doble\|letras\|corta" <<< "$l" && grep -q "^USUARIOS: 3 usuarios" <<< "$l"; then
  ok "[E0-b] leer una base rota: el trozo que sobra de una línea de más de 511 octetos no es una cuenta; ni la segunda «pepe», ni otra con el uid de anamaria, ni un uid «1012x», ni una línea con campos de menos: las tres buenas, y nada más"
else ko "[E0-b] leer una base rota da cuentas que no debe: $(grep -a 'cola\|uid 1011\|doble\|letras\|corta\|usuarios' <<< "$l" | corta 400)"; fi
# 5. escribir sobre una base que no se ha leído entera (33 cuentas; o una línea que no se
# entiende): antes que perder lo que no se ha leído, no se escribe
base; for k in $(seq 1 30); do printf 'relleno%02d:%d:0:Relleno %d:\n' "$k" $((1100 + k)) "$k" >> "$B"; done
o=$(printf 'Pepe-nueva-4\nPepe-nueva-4\n' | U clave pepe); n1=$(cuentas)
x1=0; grep -q "^relleno30:1130:" "$B" && [ "$n1" = 33 ] && x1=1
base; echo "Esto:no:es:una:cuenta" >> "$B"; echo "tambien:1020:0:Vale:" >> "$B"; o2=$(U admin pepe si)
x2=0; grep -q "^Esto:no:es:una:cuenta$" "$B" && grep -q "^tambien:1020:" "$B" && x2=1
if [ $x1 = 1 ] && [ $x2 = 1 ]; then
  ok "[E0-b] con 33 cuentas en la base (caben 32) o con una línea que no se entiende, «clave» y «admin» no escriben (lo dicen: «$(grep -ao 'USUARIOS: .*' <<< "$o" | tail -1 | cut -c1-120)»): antes se perdía sin avisar lo que no se había leído"
else ko "[E0-b] escribir sobre una base no leída entera pierde lo no leído: con 33 cuentas, tras «clave pepe» quedan $n1 (¿la 33.ª sigue? $x1); con una línea rara, tras «admin pepe si», ¿sigue la línea? $x2 // $(corta 120 <<< "$o") // $(corta 120 <<< "$o2")"; fi

# ---- (E0-1) una base DAÑADA no es «equipo sin cuentas»: ni el intérprete sin contraseña (la
# edición de escritorio) ni «cree la cuenta del administrador» (el servidor). Sin archivo, sí ----
printf '#!/bin/sh\necho "INTERPRETE ABIERTO SIN CONTRASEÑA (HISPA_SIN_ENTRADA=$HISPA_SIN_ENTRADA)"\n' > "$A/bin/ordenes-prueba"; chmod +x "$A/bin/ordenes-prueba"
ent1() {   # EDICIÓN: lo que hace ENTRAR con la base que haya (sin teclear nada)
  CU_PRUEBA_EDICION=$1 CU_PRUEBA_ORDENES="$A/bin/ordenes-prueba" timeout 20 "$A/bin/ENTRAR" < /dev/null 2>&1 | tr -d '\r'
}
abre() { grep -q "INTERPRETE ABIERTO\|cree antes la del administrador\|Nombre (por ejemplo" <<< "$1"; }
dice_rota() { grep -q "ENTRAR: la base de cuentas está dañada" <<< "$1" && grep -q "no se entra" <<< "$1"; }
m1=""; d1=""
for caso in rara carpeta vacia soloadmin0 comentarios colgante; do
  rm -f "$B"; [ -d "$B" ] && rmdir "$B"
  case $caso in
    colgante) ln -s "$C/.hispa/no-existe" "$B" ;;   # (un enlace que no lleva a ningún sitio: fopen da ENOENT, pero «algo» hay)
    rara) echo "esto no es una cuenta" > "$B" ;;
    carpeta) mkdir "$B" ;;
    vacia) : > "$B" ;;
    soloadmin0) echo "pepe:1001:0:Pepe:$PHC2" > "$B"; echo "ana:x:1:Ana:" >> "$B" ;;   # (una buena que no administra y la administradora, rota)
    comentarios) printf '# Hispa-64: las cuentas\n\n' > "$B" ;;
  esac
  for ed in escritorio servidor; do
    o=$(ent1 $ed)
    if [ $caso = soloadmin0 ]; then
      # (queda una cuenta buena: se entra con ella, pero se avisa de que la base está tocada)
      { grep -q "Hispa-64: entrar. Cuentas: pepe" <<< "$o" && grep -q "ENTRAR: aviso: la base de cuentas tiene 1 línea" <<< "$o" && ! abre "$o"; } || m1="$m1 $caso/$ed"
    else
      { ! abre "$o" && dice_rota "$o"; } || { m1="$m1 $caso/$ed"; d1="$d1 [$caso/$ed: $(corta 110 <<< "$o")]"; }
    fi
  done
  [ -d "$B" ] && rmdir "$B"
done
# sin archivo (y sin la marca de que hubo cuentas): sin cuentas de verdad (lo de siempre)
rm -f "$B" "$B.hubo"; o=$(ent1 escritorio); o2=$(ent1 servidor); x0=0
grep -q "INTERPRETE ABIERTO SIN CONTRASEÑA (HISPA_SIN_ENTRADA=1)" <<< "$o" && grep -q "aún no hay ninguna cuenta" <<< "$o2" && ! dice_rota "$o" && ! dice_rota "$o2" && x0=1
# en el servidor, sin archivo pero con la primera entrada ya hecha (hubo cuentas): tampoco (como SSHD)
: > "$C/.hispa/primera-entrada.txt"; o3=$(ent1 servidor); o4=$(ent1 escritorio); unlink "$C/.hispa/primera-entrada.txt"; x3=0
! abre "$o3" && dice_rota "$o3" && grep -q "ha desaparecido" <<< "$o3" && grep -q "INTERPRETE ABIERTO" <<< "$o4" && x3=1
# «alta» no se da a una cuenta nueva (el Panel lo usa en 2fa.txt); una de antes que se llame así sigue entrando
base; oa=$(printf '\n' | U crea alta); xa=0; grep -q "«alta» no se puede dar a una cuenta nueva" <<< "$oa" && ! grep -q "^alta:" "$B" && xa=1
echo "alta:1003:0:Alta:" >> "$B"; mkdir -p "$C/alta"; ob=$(U lista); grep -q "alta" <<< "$ob" && [ "$(cuentas)" = 4 ] || xa=0; rmdir "$C/alta"
# USUARIOS, con la base dañada: lo dice (y «crea» no la da por «la casa de un solo usuario»)
echo "esto no es una cuenta" > "$B"; ou=$(U lista; printf '\n' | U crea intruso --admin); xu=0
grep -q "la base de cuentas está dañada" <<< "$ou" && ! grep -q "^intruso:" "$B" && grep -q "^esto no es una cuenta$" "$B" && xu=1
base
if [ -z "$m1" ] && [ $x0 = 1 ] && [ $xu = 1 ] && [ $x3 = 1 ] && [ $xa = 1 ]; then
  ok "[E0-1] una base de cuentas dañada (una sola línea que no se entiende, una carpeta en su sitio, vacía de 0 octetos, solo comentarios) no es «sin cuentas»: ENTRAR ni abre el intérprete sin contraseña (escritorio) ni ofrece crear la cuenta del administrador (servidor): lo dice y no entra nadie; con una cuenta buena y otra línea rota, se entra con la buena y se avisa; sin archivo, lo de siempre (pero en el servidor, con la primera entrada ya hecha, tampoco se ofrece la primera cuenta); USUARIOS también lo dice y no crea nada; y «alta» no se da a una cuenta nueva (una de antes con ese nombre sigue valiendo)"
else ko "[E0-1] una base dañada se toma por «equipo sin cuentas»: mal en:$m1 //$d1 // sin archivo, lo de siempre: $x0 // USUARIOS: $xu («$(corta 160 <<< "$ou")») // servidor sin archivo con la primera entrada hecha: $x3 («$(corta 120 <<< "$o3")») // «alta»: $xa («$(corta 100 <<< "$oa")»)"; fi

# ---- (E0) ENTRAR comprueba contra la base de ahora, no la que leyó al ponerse a esperar ----
# ENTRAR parado en «Usuario:»; mientras, a pepe le cambian la contraseña y «nueva» se borra
base
mkfifo "$A/f7"; "$A/bin/ENTRAR" < "$A/f7" > "$A/a7.txt" 2>&1 & h=$!; exec 9> "$A/f7"
espera "$A/a7.txt" "Usuario: " 20; o=$(printf 'Pepe-nueva-4\nPepe-nueva-4\n' | U clave pepe); o2=$(U borra nueva)
# con la contraseña de ANTES de pepe (no); la cuenta borrada, que no tenía contraseña (no: ni se la pone); con la de ahora (sí)
printf 'pepe\nOtra-clave-2\n' >&9; espera "$A/a7.txt" "ENTRAR: " 30; v1=$(grep -ao 'ENTRAR: .*' "$A/a7.txt" | head -1)
printf 'nueva\nX-clave-9\nX-clave-9\nX-clave-9\npepe\nPepe-nueva-4\n' >&9; exec 9>&-; wait $h; unlink "$A/f7"
if grep -q "la contraseña de «pepe», cambiada" <<< "$o" && grep -q "cuenta «nueva» borrada" <<< "$o2" && [ "$v1" = "ENTRAR: usuario o contraseña mala (1 seguida)" ] \
   && ! grep -q "contraseña de «nueva», puesta\|no se puede ser «nueva»" "$A/a7.txt" && ! grep -q "^nueva:" "$B" && [ "$(grep -ac 'usuario o contraseña mala' "$A/a7.txt")" = 3 ] \
   && grep -aq "ENTRAR: no se puede ser «pepe»" "$A/a7.txt"; then
  ok "[E0] ENTRAR parado en «Usuario:» mientras a pepe le cambian la contraseña y «nueva» se borra: con la contraseña de antes de pepe, no; la cuenta borrada ni entra ni se pone contraseña (ni vuelve a la base); con la de ahora, sí (en el anfitrión llega hasta «no se puede ser pepe»: no es root)"
else ko "[E0] ENTRAR comprueba contra la base que leyó antes de esperar: con la contraseña de ANTES de pepe dice «$v1»; todo: $(grep -ao 'ENTRAR: .*' "$A/a7.txt" | corta 300); ¿«nueva» en la base? $(grep -c '^nueva:' "$B")"; fi

# ---- (E0-c) una cuenta nueva no hereda lo que el Panel guardaba a nombre de una de antes ----
base; mkdir -p "$C/.hispa/panel"; F2=$C/.hispa/panel/2fa.txt; CO=$C/.hispa/panel/conocidas.txt
printf '# el 2FA\nanamaria:AAAABBBBCCCCDDDDEEEEFFFFGGGG2222:5:s$h\nvieja:HHHHIIIIJJJJKKKKLLLLMMMMNNNN3333:7:s$h,s$h\nalta:vieja:99999999999:s$h\n' > "$F2"
printf 'anamaria 203.0.113.1\nvieja 203.0.113.2\n' > "$CO"
o=$(printf 'Vieja-clave-1\nVieja-clave-1\n' | U crea vieja --admin)
x1=0; grep -q "cuenta «vieja» creada" <<< "$o" && ! grep -q "vieja" "$F2" "$CO" && grep -q "^anamaria:AAAA" "$F2" && grep -q "^anamaria 203.0.113.1$" "$CO" && [ "$(wc -l < "$F2")" = 2 ] && x1=1
# si lo de antes no se puede quitar (2fa.txt no es un archivo), la cuenta no se crea
rm -f "$F2"; mkdir "$F2"; o2=$(printf '\n' | U crea otra2); x2=0; grep -q "no se puede quitar lo que quedaba en el Panel a nombre de «otra2»" <<< "$o2" && ! grep -q "^otra2:" "$B" && x2=1
rmdir "$F2"
if [ $x1 = 1 ] && [ $x2 = 1 ]; then
  ok "[E0-c] «USUARIOS crea vieja --admin» habiendo en el Panel el 2FA, un código de alta y una IP de siempre de una «vieja» de antes: se quitan al crearla (lo de anamaria, no); y si no se pueden quitar, la cuenta no se crea"
else ko "[E0-c] una cuenta nueva hereda lo que el Panel guardaba a nombre de una de antes: ¿quitado al crear? $x1 (2fa.txt: $(grep -c vieja "$F2" 2> /dev/null) líneas de «vieja»; conocidas: $(grep -c vieja "$CO")); ¿no se crea si no se puede quitar? $x2 («$(corta 140 <<< "$o2")»)"; fi
# ---- (E0-c) «USUARIOS borra» quita en el momento lo que el Panel guardaba a su nombre (sin el ayudante) ----
base
printf '# el 2FA\nanamaria:AAAABBBBCCCCDDDDEEEEFFFFGGGG2222:5:s$h\npepe:HHHHIIIIJJJJKKKKLLLLMMMMNNNN3333:7:s$h,s$h\nalta:pepe:99999999999:s$h\n' > "$F2"
printf 'anamaria 203.0.113.1\npepe 203.0.113.2\npepe 203.0.113.3\n' > "$CO"
o=$(U borra pepe)
x1=0; grep -q "cuenta «pepe» borrada" <<< "$o" && ! grep -q "^pepe:" "$B" && ! grep -q "pepe" "$F2" "$CO" && grep -q "^anamaria:AAAA" "$F2" && grep -q "^anamaria 203.0.113.1$" "$CO" && [ "$(wc -l < "$F2")" = 2 ] && x1=1
q1="$(grep -c pepe "$F2") líneas en 2fa.txt, $(grep -c pepe "$CO") IP"
# [E0-3] el orden: primero la base, después el olvido. Si la base no se puede escribir (aquí,
# una carpeta donde va su archivo nuevo; en la vida, el disco lleno), la cuenta sigue Y SU 2FA
# TAMBIÉN (antes se quitaba primero: quedaba viva y sin 2FA)
base; printf '# el 2FA\nanamaria:AAAABBBBCCCCDDDDEEEEFFFFGGGG2222:5:s$h\npepe:HHHHIIIIJJJJKKKKLLLLMMMMNNNN3333:7:s$h,s$h\n' > "$F2"; printf 'pepe 203.0.113.2\n' > "$CO"
mkdir "$B.nue"; o3=$(U borra pepe); rmdir "$B.nue"; x3=0
grep -q "no se puede escribir la base" <<< "$o3" && grep -q "^pepe:" "$B" && grep -q "^pepe:HHHH" "$F2" && grep -q "^pepe 203.0.113.2$" "$CO" && x3=1
q3="¿pepe en la base? $(grep -c '^pepe:' "$B"); su 2FA: $(grep -c '^pepe:' "$F2") línea; su IP: $(grep -c '^pepe ' "$CO")"
# y si lo que no se puede es olvidar (2fa.txt no es un archivo): la cuenta se borra igual y se dice
# lo que ha quedado y cómo quitarlo (lo recoge también el repaso del ayudante)
rm -f "$F2"; mkdir "$F2"; o2=$(U borra nueva); x2=0; grep -q "cuenta «nueva» borrada" <<< "$o2" && grep -q "PANEL 2fa-quita nueva" <<< "$o2" && ! grep -q "^nueva:" "$B" && x2=1
rmdir "$F2"
if [ $x1 = 1 ] && [ $x2 = 1 ] && [ $x3 = 1 ]; then
  ok "[E0-c] «USUARIOS borra pepe» (sin ningún ayudante en marcha): su 2FA, su código de alta y sus IP de siempre se quitan en el momento, con la cuenta (lo de anamaria, no); [E0-3] primero la base y después el olvido: si la base no se puede escribir, la cuenta sigue con su 2FA; si lo que falla es el olvido, la cuenta se borra y se dice lo que ha quedado («PANEL 2fa-quita nueva»)"
else ko "[E0-c] al borrar una cuenta, lo que el Panel guardaba a su nombre se queda: ¿quitado al borrar? $x1 («$(corta 100 <<< "$o")»; quedan $q1); si el olvido falla, ¿se borra y lo dice? $x2 («$(corta 140 <<< "$o2")»); [E0-3] si la base no se escribe, ¿sigue la cuenta con su 2FA? $x3 ($q3; «$(corta 100 <<< "$o3")»)"; fi
rm -f "$CO"; rmdir "$C/.hispa/panel"
# ---- (E0-4) un uid no se da dos veces: borrar la última cuenta y crear otra no reutiliza su uid ----
base; rm -f "$B.uid"
o1=$(printf '\n' | U crea efimera); u1=$(campo efimera 1); o2=$(U borra efimera); o3=$(printf '\n' | U crea sucesora); u2=$(campo sucesora 1)
# (y sin el contador —una base de antes, o el archivo perdido—, lo de siempre: el mayor más uno)
rm -f "$B.uid"; o4=$(printf '\n' | U crea tercera); u3=$(campo tercera 1)
if [ "$u1" = 1003 ] && [ -n "$u2" ] && [ "$u2" -gt "$u1" ] && [ "$u3" -gt "$u2" ] && grep -q "cuenta «efimera» borrada" <<< "$o2"; then
  ok "[E0-4] «crea efimera» (uid $u1), «borra efimera», «crea sucesora»: uid $u2, no el de la borrada (lo que quedara de la primera fuera de su casa no pasa a ser de la nueva); sin el contador, el mayor de la base más uno ($u3)"
else ko "[E0-4] el uid de una cuenta borrada se da otra vez: efimera $u1, borrada, sucesora $u2 (tenía que ser mayor); sin contador, tercera $u3"; fi
for d in sucesora tercera; do [ -d "$C/$d" ] && rmdir "$C/$d/Documentos" "$C/$d/Descargas" "$C/$d/.config" "$C/$d"; done; rm -f "$B.uid"
# ---- (cuentas E0, menor a) «aquí hubo cuentas»: si la base DESAPARECE, no es «sin cuentas» ----
# La marca (usuarios.hubo) se pone al escribir la base y al leerla con cuentas. Con ella y sin
# la base: ENTRAR no abre el intérprete (escritorio) ni ofrece crear al administrador (servidor),
# y USUARIOS no crea «la primera». Sin la marca (nunca hubo cuentas), lo de siempre
# (quien escribe la base la pone antes: prueba_cuentas, en [piezas]; y quien la lee con cuentas, a las de antes)
base; rm -f "$B.hubo"; U lista > /dev/null; h1=0; [ -f "$B.hubo" ] && h1=1
rm -f "$B"; oh1=$(ent1 escritorio); oh2=$(ent1 servidor); oh3=$(U lista; printf '\n' | U crea intruso --admin); h2=0
! abre "$oh1" && dice_rota "$oh1" && grep -q "ha desaparecido, y aquí hubo cuentas" <<< "$oh1" && ! abre "$oh2" && dice_rota "$oh2" \
  && grep -q "la base de cuentas está dañada" <<< "$oh3" && [ ! -e "$B" ] && h2=1
rm -f "$B.hubo"; oh4=$(ent1 escritorio); h3=0; grep -q "INTERPRETE ABIERTO SIN CONTRASEÑA" <<< "$oh4" && h3=1
if [ $h1 = 1 ] && [ $h2 = 1 ] && [ $h3 = 1 ]; then
  ok "[E0, menor a] «aquí hubo cuentas» (usuarios.hubo, puesta al escribir la base y al leerla con cuentas): si la base desaparece, ENTRAR no abre el intérprete sin contraseña (escritorio) ni ofrece crear al administrador (servidor), y USUARIOS no crea «la primera»: «$(grep -o 'ENTRAR: la base[^:]*: no se entra' <<< "$oh1" | corta 150)»; sin la marca, lo de siempre"
else ko "[E0, menor a] la base desaparece y es «sin cuentas»: la marca, al leer con cuentas, $h1; sin base y con marca, ¿cerrado? $h2 (escritorio «$(corta 90 <<< "$oh1")»; servidor «$(corta 90 <<< "$oh2")»; USUARIOS «$(corta 90 <<< "$oh3")»); sin marca, abierto $h3"; fi
rm -f "$B.hubo"
[ -d "$C/intruso" ] && rmdir "$C/intruso/Documentos" "$C/intruso/Descargas" "$C/intruso/.config" "$C/intruso"
# ---- (cuentas E0, menores b y c) el contador de uid: lo que falla, se dice ----
# b) al borrar, si su uid no se puede apuntar (aquí, una carpeta donde va el archivo nuevo del
#    contador), la cuenta se borra y se avisa; c) un contador que no se entiende (basura, vacío) o
#    que no se puede leer (una carpeta) no es «no hay contador» en silencio: se avisa
base; mkdir "$B.uid.nue"; ob=$(U borra nueva); rmdir "$B.uid.nue"; b1=0
grep -q "cuenta «nueva» borrada" <<< "$ob" && ! grep -q "^nueva:" "$B" && grep -q "USUARIOS: aviso: no se ha podido apuntar el uid 1002 de «nueva» en el contador" <<< "$ob" && b1=1
base; echo "basura" > "$B.uid"; oc1=$(printf '\n' | U crea trasbasura); c1=0; grep -q "USUARIOS: aviso: el contador de uid (.*) no trae un uid" <<< "$oc1" && grep -q "^trasbasura:1003:" "$B" && [ "$(cat "$B.uid")" = 1003 ] && c1=1
base; : > "$B.uid"; oc2=$(U borra nueva); c2=0; grep -q "USUARIOS: aviso: el contador de uid (.*) no trae un uid" <<< "$oc2" && grep -q "cuenta «nueva» borrada" <<< "$oc2" && [ "$(cat "$B.uid")" = 1002 ] && c2=1
base; mkdir "$B.uid"; oc3=$(printf '\n' | U crea trascarpeta); rmdir "$B.uid"; c3=0
grep -q "USUARIOS: aviso: el contador de uid (.*) no se puede leer" <<< "$oc3" && grep -q "no se puede dar un uid nuevo" <<< "$oc3" && ! grep -q "^trascarpeta:" "$B" && c3=1
# (y con el contador bien, o sin él, ningún aviso)
base; oc4=$(printf '\n' | U crea calmada; U borra calmada); c4=0; ! grep -q "USUARIOS: aviso" <<< "$oc4" && grep -q "cuenta «calmada» borrada" <<< "$oc4" && c4=1
if [ $b1 = 1 ] && [ $c1 = 1 ] && [ $c2 = 1 ] && [ $c3 = 1 ] && [ $c4 = 1 ]; then
  ok "[E0, menores b y c] el contador de uid: si al borrar no se puede apuntar el uid, la cuenta se borra y se avisa («$(grep -o 'aviso: no se ha podido apuntar[^(]*' <<< "$ob" | corta 90)»); con el contador con basura o vacío, se avisa y se rehace; con una carpeta en su sitio, se avisa y la cuenta no se crea; con el contador bien, ningún aviso"
else ko "[E0, menores b y c] el contador de uid falla en silencio: al borrar sin poder apuntar $b1 («$(corta 120 <<< "$ob")»); basura $c1 («$(corta 100 <<< "$oc1")»); vacío $c2 («$(corta 100 <<< "$oc2")»); carpeta $c3 («$(corta 120 <<< "$oc3")»); sin avisos de más $c4 («$(corta 100 <<< "$oc4")»)"; fi
for d in trasbasura trascarpeta calmada; do [ -d "$C/$d" ] && rmdir "$C/$d/Documentos" "$C/$d/Descargas" "$C/$d/.config" "$C/$d"; done; rm -f "$B.uid"
echo "usuarios-anfitrion: $BIEN bien, $MAL mal"
[ "$MAL" = 0 ]
