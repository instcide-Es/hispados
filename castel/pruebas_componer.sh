# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_componer.sh - (COMPONER-FIRMA) la parte 85 de pruebas.sh
# (SOLO=componer), que lee este archivo («.»): la función parte_componer, con
# los ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# El compositor que repinta solo lo necesario (ventanas.cas), en QEMU:
#   1. La lista de lo sucio («componerprueba»): 10.000 secuencias al azar de
#      1 a 48 rectángulos; siempre cubre lo pedido, nunca pasa de 32, la
#      pantalla entera más un trozo tardío sigue siendo la pantalla entera (el
#      caso de LiberNT) y compone menos de más que la de antes.
#   2. «comprueba»: con 5 programas abiertos, moverlos, cambiarlos de tamaño,
#      maximizar, minimizar, Logo+D, Alt+Tab, el menú Inicio y el
#      Administrador de tareas: lo de la pantalla es siempre, punto a punto,
#      lo que sale de componerla entera otra vez (0 mal). Igual con la firma
#      apagada («sinfirma») y con lo sucio de antes («suciosviejos»).
#   3. El banco: los mismos 5 programas y 30 s de ratón (por encima de las
#      ventanas, los títulos y la barra, con Alt+Tab de vez en cuando), con
#      lo de antes («suciosviejos sinfirma») y con lo de ahora: menos trozos
#      grandes (de más del 60 % de la pantalla), menos puntos compuestos y
#      menos tiempo componiendo. Las cifras, en el registro.

# abre los 5 programas: el Bloc, la Consola y Mi equipo (sus iconos), LARGA (Logo+R)
# y el Administrador de tareas (Ctrl+Alt+Supr), que se queda delante
cmp_abre=(":pausa 3" ":doble 60 110" ":pausa 3" ":doble 60 190" ":pausa 3" ":doble 60 40" ":pausa 3"
  ":tecla meta_l-r" ":pausa 1" ":escribe larga" ":tecla ret" ":pausa 2"
  ":tecla ctrl-alt-delete" ":pausa 2")

parte_componer() {
echo "== Hispa-Pentium: el compositor que repinta solo lo necesario (lo sucio, «comprueba» y la firma) (COMPONER-FIRMA) =="
local X=$P/componer S n m a d v
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/ularga.cas -o $X/x.asm > /dev/null && nasm -f bin $X/x.asm -o $X/LARGA.BIN || { ko "ularga.cas no compila"; return; }
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
mcopy -i $X/d.img $X/LARGA.BIN ::
ok "el núcleo con la lista de lo sucio nueva, «comprueba» y la firma compila"

# ---- 1. la lista de lo sucio, al azar ----
MODULOS= MEMORIA=128 ARRANQUE="escritorio componerprueba" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 600 1 componer: prueba de lo sucio: celdas" > $X/p.sal 2>&1
tr -d '\r' < $X/p.sal > $X/p.txt
S=$X/p.txt
mira "(COMPONER-FIRMA) lo sucio, 10.000 secuencias al azar: siempre cubre lo pedido, nunca pasa del tope (32; la de antes, 8), la pantalla entera con un trozo tardío sigue entera (LiberNT) y nada fuera de la pantalla" \
  "^componer: prueba de lo sucio: 10000 secuencias; sin cubrir 0, de más del tope 0, entera perdida 0, fuera de la pantalla 0; la lista más larga, [0-9]* (la de antes, [1-8])$"
d=$(sed -n 's/^componer: prueba de lo sucio: celdas pedidas \([0-9]*\); compuestas con la lista de ahora \([0-9]*\) y con la de antes \([0-9]*\)$/\1 \2 \3/p' $S)
# shellcheck disable=SC2086
set -- $d
if [ $# = 3 ] && [ "$2" -lt "$3" ] && [ "$2" -ge "$1" ]; then
  ok "(COMPONER-FIRMA) y compone menos de más: lo pedido, $1 celdas de 8 x 8; la lista de ahora, $2 (un $(( ($2 - $1) * 100 / $1 )) % de más); la de antes, $3 (un $(( ($3 - $1) * 100 / $1 )) % de más)"
else ko "(COMPONER-FIRMA) lo compuesto de más: $(grep -a '^componer: prueba' $S | tr '\n' ' ')"; fi

# ---- 2. «comprueba» con 5 programas y todo lo que mueve ventanas ----
for v in ahora sinfirma viejos; do
  a="escritorio comprueba"
  case $v in sinfirma) a="$a sinfirma" ;; viejos) a="$a suciosviejos sinfirma" ;; esac
  DISCO=$X/d.img MODULOS= MEMORIA=128 ARRANQUE="$a" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${cmp_abre[@]}" \
    ":arrastra 300 75 420 160" ":pausa 1" ":tecla alt-spc" ":pausa 1" ":tecla down" ":tecla down" ":tecla ret" ":tecla right" ":tecla right" ":tecla down" ":tecla ret" ":pausa 1" \
    ":tecla alt-spc" ":pausa 1" ":tecla down" ":tecla ret" ":tecla left" ":tecla left" ":tecla up" ":tecla ret" ":pausa 1" \
    ":tecla alt-tab" ":pausa 1" ":tecla alt-tab" ":pausa 1" ":tecla meta_l-d" ":pausa 1" ":tecla meta_l-d" ":pausa 1" \
    ":tecla alt-spc" ":pausa 1" ":tecla up" ":tecla up" ":tecla ret" ":pausa 1" ":tecla alt-spc" ":pausa 1" ":tecla ret" ":pausa 1" \
    ":tecla alt-spc" ":pausa 1" ":tecla up" ":tecla up" ":tecla up" ":tecla ret" ":pausa 1" ":tecla alt-tab" ":pausa 1" \
    ":clic 40 585" ":pausa 1" ":raton 100 502" ":pausa 1" ":tecla esc" ":tecla esc" ":pausa 1" \
    ":raton 200 200" ":raton 500 300" ":raton 700 100" ":raton 100 550" ":pausa 1" ":arrastra 500 160 260 300" ":pausa 6" > $X/c$v.sal 2>&1
  tr -d '\r' < $X/c$v.sal > $X/c$v.txt
  S=$X/c$v.txt
  n=$(grep -a "^componer: comprueba: [0-9]* comprobaciones" $S | tail -1)
  if [ "$(grep -ac '^componer: comprueba: MAL' $S)" = 0 ] && echo "$n" | grep -q "^componer: comprueba: [1-9][0-9]* comprobaciones, 0 mal, 0 sin memoria$" \
     && [ "$(grep -ac 'escritorio: lanzo' $S)" -ge 4 ] && grep -aq "^escritorio: lanzo .LARGA.BIN" $S; then
    ok "(COMPONER-FIRMA, $v) «comprueba» con 5 programas, moviendo, estirando, maximizando, minimizando, Logo+D, Alt+Tab y el menú: la pantalla, punto a punto como compuesta entera (${n#componer: comprueba: })"
  else ko "(COMPONER-FIRMA, $v) «comprueba»: $(grep -a '^componer: comprueba' $S | tail -3 | tr '\n' ' ') ($(grep -ac 'escritorio: lanzo' $S) programas lanzados)"; fi
  if ! grep -aq "excepción\|\*\*\*" $S; then ok "(COMPONER-FIRMA, $v) ni una excepción ni una queja del núcleo"; else ko "(COMPONER-FIRMA, $v): $(grep -a "excepción\|\*\*\*" $S | head -2 | tr '\n' ' ')"; fi
done

# ---- 3. el banco: 30 s de ratón con 5 programas, antes y ahora ----
local mov=() i x y
for i in $(seq 0 59); do
  x=$(( (i * 137) % 760 + 20 )); y=$(( (i * 91) % 560 + 20 ))
  [ $((i % 10)) = 3 ] && y=75                     # (por los títulos)
  [ $((i % 10)) = 7 ] && y=585                    # (por la barra de tareas)
  mov+=(":raton $x $y" ":pausa 0.4")
  [ $((i % 15)) = 14 ] && mov+=(":tecla alt-tab")
done
for v in antes ahora; do
  a="escritorio componercuenta"
  [ $v = antes ] && a="$a suciosviejos sinfirma"
  DISCO=$X/d.img MODULOS= MEMORIA=128 ARRANQUE="$a" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${cmp_abre[@]}" ":pausa 2" ":reloj b0" "${mov[@]}" ":pausa 1" > $X/b$v.sal 2>&1
  tr -d '\r' < $X/b$v.sal > $X/b$v.txt
done
banco() {   # el registro, el tic en que empieza el ratón (aprox.): las cuentas de esos ~30 s
  python3 -I - "$1" <<'PY'
import re, sys
l = [list(map(int, re.findall(r'\d+', x))) for x in open(sys.argv[1], errors='replace') if x.startswith('componer: cuenta: ')]
# el ratón empieza cuando los 5 programas ya están (la cuenta de antes de la
# última pausa de 2 s): se toman los últimos 30 segundos
if len(l) < 35: print('pocas'); sys.exit()
a, b = l[-31], l[-1]
d = [b[k] - a[k] for k in range(1, 8)]
v = max(d[0], 1)
print(d[0], d[1], d[2], d[3], d[4] // v, d[5])
PY
}
a=$(banco $X/bantes.txt); n=$(banco $X/bahora.txt)
echo "  (banco, 30 s de ratón con 5 programas; vueltas trozos completas kpuntos kciclos/vuelta desbordes) antes: $a; ahora: $n"
# shellcheck disable=SC2086
set -- $a $n
if [ $# = 12 ] && [ "$9" -le $(( $3 / 2 )) ] && [ "${10}" -lt "$4" ] && [ "${11}" -lt "$5" ]; then
  ok "(COMPONER-FIRMA) el banco: 30 s de ratón con 5 programas: trozos de más del 60 % de la pantalla, de $3 a $9; puntos compuestos, de $4 K a ${10} K; vuelta media, de $5 K ciclos a ${11} K"
else ko "(COMPONER-FIRMA) el banco: antes «$a», ahora «$n» (vueltas trozos completas kpuntos kciclos/vuelta desbordes)"; fi
}
