# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_latencia.sh - (LATENCIA) la parte 86 de pruebas.sh (SOLO=latencia),
# que lee este archivo («.»): la función parte_latencia, con los ayudantes de
# pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# ESCRITORIO LATENCIA (latencia.cas), en QEMU, con «latenciaprueba»:
#   1. En la Consola: «ESCRITORIO LATENCIA BORRA», luego «ESCRITORIO LATENCIA
#      PARON 100» (el parón provocado: el intérprete de la Consola tiene el
#      procesador 100 ms con las interrupciones tapadas) y «ESCRITORIO
#      LATENCIA»: la vuelta más larga, de 80 ms o más, «esperando el
#      procesador» (o «sin que le llegue el turno», si dormía), «mientras, el
#      procesador lo usó ORDENES» y la última tecla, en la Consola.
#   2. La pestaña «Latencia» del Administrador de tareas (Ctrl+Alt+Supr y 4).
#   3. Sin «latenciaprueba», el parón no se hace (y lo dice).

parte_latencia() {
echo "== Hispa-Pentium: ESCRITORIO LATENCIA, qué causó un parón del escritorio (LATENCIA) =="
local X=$P/latencia S L ms
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
ok "(LATENCIA) el núcleo con latencia.cas compila"
local abre=(":pausa 3" ":doble 60 190" ":pausa 3")
DISCO=$X/d.img MODULOS= MEMORIA=128 ARRANQUE="escritorio latenciaprueba" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${abre[@]}" \
  ":escribe ESCRITORIO LATENCIA BORRA" ":tecla ret" ":pausa 2" ":raton 300 300" ":raton 400 320" ":pausa 1" \
  ":escribe ESCRITORIO LATENCIA PARON 100" ":tecla ret" ":pausa 2" \
  ":escribe ESCRITORIO LATENCIA" ":tecla ret" ":pausa 2" \
  ":tecla ctrl-alt-delete" ":pausa 2" ":tecla 4" ":pausa 2" > $X/p.sal 2>&1
tr -d '\r' < $X/p.sal > $X/p.txt
S=$X/p.txt
L=$(grep -a "^latencia: ESCRITORIO LATENCIA: " $S | tail -1)
ms=$(sed -n 's/.*La más larga (\([0-9]*\),[0-9] ms).*/\1/p' <<< "$L")
if grep -aq "^latencia: parón de prueba de 100 ms" $S && [ "${ms:-0}" -ge 80 ] && grep -Eq "(esperando el procesador|sin que le llegue el turno) [0-9,]* ms" <<< "$L" \
   && grep -q "mientras, el procesador lo usó ORDENES[A-Z.]* (tarea [0-9]*): [0-9,]* ms" <<< "$L" && grep -q "lo último que llegó antes: la tecla [0-9]* en «" <<< "$L"; then
  ok "(LATENCIA) el parón provocado (ESCRITORIO LATENCIA PARON 100, en la Consola): ESCRITORIO LATENCIA lo nombra: «${L#latencia: }»"
else ko "(LATENCIA) el parón provocado: «$L» $(grep -a '^latencia:' $S | head -4 | tr '\n' '|')"; fi
if grep -aq "^latencia: de cero" $S && [ "$(grep -ac '^latencia: ESCRITORIO LATENCIA: [0-9]* vueltas; p95 [0-9]* ms; de más de 16 ms: [0-9]*; de más de 50 ms: [0-9]*\.' $S)" -ge 2 ]; then
  ok "(LATENCIA) ESCRITORIO LATENCIA BORRA empieza de cero; el informe dice las vueltas, el p95 y las de más de 16 y de 50 ms"
else ko "(LATENCIA) BORRA y el histograma: $(grep -a '^latencia:' $S | head -3 | tr '\n' '|')"; fi
mira "(LATENCIA) la pestaña «Latencia» del Administrador de tareas (Ctrl+Alt+Supr, 4)" "^tareas: la pestaña 3 del administrador"
if ! grep -aq "excepción\|\*\*\*" $S; then ok "(LATENCIA) ni una excepción ni una queja del núcleo"; else ko "(LATENCIA): $(grep -a "excepción\|\*\*\*" $S | head -2 | tr '\n' ' ')"; fi
# 3. sin «latenciaprueba», el parón no se hace
DISCO=$X/d.img MODULOS= MEMORIA=128 ARRANQUE="escritorio" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${abre[@]}" \
  ":escribe ESCRITORIO LATENCIA PARON 100" ":tecla ret" ":pausa 2" ":escribe ESCRITORIO LATENCIA" ":tecla ret" ":pausa 2" > $X/q.sal 2>&1
tr -d '\r' < $X/q.sal > $X/q.txt
if ! grep -aq "^latencia: parón de prueba" $X/q.txt && grep -aq "^latencia: ESCRITORIO LATENCIA: " $X/q.txt; then
  ok "(LATENCIA) sin «latenciaprueba» el parón de prueba no se hace; ESCRITORIO LATENCIA, sí"
else ko "(LATENCIA) sin «latenciaprueba»: $(grep -a '^latencia:' $X/q.txt | head -3 | tr '\n' '|')"; fi
}
