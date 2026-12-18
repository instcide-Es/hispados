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
#   3. Sin «latenciaprueba», el parón no se hace (y lo dice); LATMIRA, un
#      programa cualquiera, no puede BORRA (NO_VALE) ni escribir en el
#      registro con el bit 30.
#   4. (L-1, Claude 1) Con Ana (administradora con contraseña): la contraseña
#      en la pantalla de entrada; LATMIRA (sin permisos) espera, hace el parón
#      mientras se teclea en la ventana de la contraseña del núcleo (ADMIN en
#      la Consola) y pide la 250, 11: ni un número de tecla ni «Modo
#      administrador»; tampoco el informe de ORDENES (con títulos) dice el de
#      esa ventana. En todo el registro, ni rastro de «la tecla N».

parte_latencia() {
echo "== Hispa-Pentium: ESCRITORIO LATENCIA, qué causó un parón del escritorio (LATENCIA) =="
local X=$P/latencia S L ms HC=$AQUI/nucleo32/hispac clave f
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
# (L-1) LATMIRA: un programa cualquiera (ni del sistema ni con el modo
# administrador) que pide el informe. Sin nada: espera 14 s, hace el parón de
# 100 ms, espera 3 s, pide el informe (lo escribe) y luego BORRA. Con
# «registro»: lo pide 5 veces con el bit 30 (al registro) y BORRA una
cat > $X/ulatmira.cas <<'CAS'
módulo ULatmira
    modelo usuario
    importar Llamadas, Textos32
    variable texto: arreglo [1100] de byte
    variable args: arreglo [64] de byte
    función principal(): byte
        variable r, hz, i: nat32
        argumentos(args, 64)
        hz := dato(DATO_HZ)
        si hz = 0 entonces hz := 100 fin
        si iguales(args, "registro") entonces
            para i desde 1 hasta 5 hacer r := latencia_escritorio(texto, 1024, falso, cierto) fin
            r := latencia_escritorio(texto, 1024, cierto, cierto)
            si es_error(r) entonces escribir("latmira: registro hecho; borra: no\n") sino escribir("latmira: registro hecho; borra: SE PUEDE\n") fin
            devolver 0
        fin
        dormir(14 * hz)
        r := parón_de_prueba(100)
        dormir(3 * hz)
        texto[0] := 0
        r := latencia_escritorio(texto, 1024, falso, falso)
        si es_error(r) entonces escribir("latmira: no se puede saber\n") sino escribir("latmira: ", texto, "\n") fin
        r := latencia_escritorio(texto, 1024, cierto, falso)
        si es_error(r) entonces escribir("latmira: borra: no\n") sino escribir("latmira: borra: SE PUEDE\n") fin
        devolver 0
    fin
fin ULatmira.
CAS
python3 -I $AQUI/ccastel.py $X/ulatmira.cas -o $X/ulatmira.asm -I $AQUI/nucleo32 > $X/ulatmira.txt 2>&1 && nasm -f bin $X/ulatmira.asm -o $X/LATMIRA.BIN >> $X/ulatmira.txt 2>&1 || { ko "(L-1) LATMIRA no compila: $(tail -3 $X/ulatmira.txt)"; return; }
mcopy -i $X/d.img $X/LATMIRA.BIN ::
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
   && grep -q "mientras, el procesador lo usó ORDENES[A-Z.]* (tarea [0-9]*): [0-9,]* ms" <<< "$L" && grep -q "lo último que llegó antes: una tecla en «[^»]*»" <<< "$L" && ! grep -aq "la tecla [0-9]" $S; then
  ok "(LATENCIA) el parón provocado (ESCRITORIO LATENCIA PARON 100, en la Consola): ESCRITORIO LATENCIA lo nombra: «${L#latencia: }»"
else ko "(LATENCIA) el parón provocado: «$L» $(grep -a '^latencia:' $S | head -4 | tr '\n' '|')"; fi
if grep -aq "^latencia: de cero" $S && [ "$(grep -ac '^latencia: ESCRITORIO LATENCIA: [0-9]* vueltas; p95 [0-9]* ms; de más de 16 ms: [0-9]*; de más de 50 ms: [0-9]*\.' $S)" -ge 2 ]; then
  ok "(LATENCIA) ESCRITORIO LATENCIA BORRA empieza de cero; el informe dice las vueltas, el p95 y las de más de 16 y de 50 ms"
else ko "(LATENCIA) BORRA y el histograma: $(grep -a '^latencia:' $S | head -3 | tr '\n' '|')"; fi
mira "(LATENCIA) la pestaña «Latencia» del Administrador de tareas (Ctrl+Alt+Supr, 4)" "^tareas: la pestaña 3 del administrador"
if ! grep -aq "excepción\|\*\*\*" $S; then ok "(LATENCIA) ni una excepción ni una queja del núcleo"; else ko "(LATENCIA): $(grep -a "excepción\|\*\*\*" $S | head -2 | tr '\n' ' ')"; fi
# 3. sin «latenciaprueba», el parón no se hace; (L-1) LATMIRA registro: ni
# BORRA ni el registro (solo la línea de ORDENES, que va después)
DISCO=$X/d.img MODULOS= MEMORIA=128 ARRANQUE="escritorio" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${abre[@]}" \
  ":escribe ESCRITORIO LATENCIA PARON 100" ":tecla ret" ":pausa 2" ":tecla meta_l-r" ":pausa 1" ":escribe latmira registro" ":tecla ret" ":pausa 4" \
  ":doble 60 190" ":pausa 3" ":escribe ESCRITORIO LATENCIA" ":tecla ret" ":pausa 2" > $X/q.sal 2>&1
tr -d '\r' < $X/q.sal > $X/q.txt
if ! grep -aq "^latencia: parón de prueba" $X/q.txt && grep -aq "^latencia: ESCRITORIO LATENCIA: " $X/q.txt; then
  ok "(LATENCIA) sin «latenciaprueba» el parón de prueba no se hace; ESCRITORIO LATENCIA, sí"
else ko "(LATENCIA) sin «latenciaprueba»: $(grep -a '^latencia:' $X/q.txt | head -3 | tr '\n' '|')"; fi
if grep -aq "^latmira: registro hecho; borra: no$" $X/q.txt && [ "$(grep -ac '^latencia: ESCRITORIO LATENCIA' $X/q.txt)" = 1 ] && ! grep -aq "^latencia: de cero" $X/q.txt; then
  ok "(L-1) un programa cualquiera (LATMIRA): BORRA no (NO_VALE) y con el bit 30 no escribe en el registro (5 consultas, 0 líneas; la de ORDENES, sí)"
else ko "(L-1) LATMIRA registro: $(grep -a '^latmira:' $X/q.txt | head -2 | tr '\n' '|') líneas del registro: $(grep -ac '^latencia: ESCRITORIO LATENCIA' $X/q.txt)"; fi

# 4. (L-1) la pantalla de entrada y la ventana de la contraseña del núcleo:
# Ana, administradora, con la contraseña «uno2tres» (Argon2id hecho aquí,
# con argon2.c y Monocypher: argon2_prueba --resume). La vuelta de la entrada
# (Argon2id, unos 800 ms) la quita BORRA desde la Consola (ORDENES, del
# sistema); luego LATMIRA (desde Ejecutar) y ADMIN en la Consola
{ echo '#include <stdint.h>'; echo 'typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;'
  sed -n '/^static const u16 alta437/,/^};/p' $HC/hispa.c; sed -n '/^int h_utf8_de_437/,/^}/p' $HC/hispa.c; } > $X/utf437.c
if ! gcc -O2 -DARGON2_LINUX -I$HC -I$AQUI/../terceros/monocypher $HC/argon2_prueba.c $HC/argon2.c $AQUI/../terceros/monocypher/monocypher.c $X/utf437.c -o $X/argon2_prueba > $X/gcc.txt 2>&1 \
   || ! clave=$($X/argon2_prueba --resume uno2tres 00112233445566778899aabbccddeeff 12288 3) || ! bash $HC/hacer.sh $X/hc > $X/hc.txt 2>&1; then
  ko "(L-1) no se ha podido hacer la contraseña de Ana o ARGON2.BIN: $(grep -m 2 error $X/gcc.txt) $(tail -2 $X/hc.txt)"; return
fi
mkdir -p $X/v
mcopy -n -i $X/d.img ::ORDENES.BIN ::CONSOLA.BIN ::BLOC.BIN ::EQUIPO.BIN $X/v/ 2> /dev/null
printf 'HISPA-USUARIOS 1\r\nu=1|A|0|0|ANA|Ana|%s\r\n' "$clave" > $X/USUARIOS.TXT
if ! { mkfs.fat -F 32 -s 1 -n HISPA -C $X/u.img 65536 > /dev/null && mmd -i $X/u.img ::HISPA ::DOCUMENT && mcopy -i $X/u.img $X/v/*.BIN $X/hc/ARGON2.BIN $X/USUARIOS.TXT ::HISPA/ \
       && mcopy -i $X/u.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN && mcopy -i $X/u.img $X/LATMIRA.BIN ::; }; then ko "(L-1) no se ha podido hacer el disco con Ana"; return; fi
ESCRIBE=1 DISCO=$X/u.img MODULOS= MEMORIA=128 ARRANQUE="escritorio latenciaprueba" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" ":escribe uno2tres" ":tecla ret" ":pausa 8" \
  ":doble 60 190" ":pausa 3" ":escribe ESCRITORIO LATENCIA BORRA" ":tecla ret" ":pausa 2" \
  ":tecla meta_l-r" ":pausa 1" ":escribe latmira" ":tecla ret" ":pausa 2" \
  ":escribe admin" ":tecla ret" ":pausa 2" ":escribe un" ":pausa 3" ":escribe o" ":pausa 3" ":escribe d" ":pausa 3" ":escribe o" ":pausa 3" ":pausa 3" \
  ":tecla esc" ":pausa 2" ":escribe ESCRITORIO LATENCIA" ":tecla ret" ":pausa 3" > $X/u.sal 2>&1
tr -d '\r' < $X/u.sal > $X/u.txt
S=$X/u.txt
L=$(grep -a "^latmira: ESCRITORIO LATENCIA: " $S | tail -1)
mira "(L-1) con Ana: la pantalla de entrada, ADMIN en la Consola (la ventana de la contraseña del núcleo) y el parón de prueba de LATMIRA" \
  "^cuentas: entra Ana (el usuario 1)$" "^permisos: la contraseña, en la ventana segura del núcleo" "^latencia: parón de prueba de 100 ms"
if [ -n "$L" ] && grep -Eq "(lo último que llegó antes:|durante la vuelta llegó) una tecla" <<< "$L" && ! grep -q "tecla [0-9]\|«" <<< "$L" \
   && grep -q "mientras, el procesador lo usó LATMIRA" <<< "$L"; then
  ok "(L-1) LATMIRA (sin permisos) tras teclear en la ventana de la contraseña: «${L#latmira: }» (ni el número de la tecla ni ningún título)"
else ko "(L-1) LATMIRA: «$L» $(grep -a '^latmira:\|^latencia:' $S | head -4 | tr '\n' '|')"; fi
f=$(grep -a "^latencia: ESCRITORIO LATENCIA: " $S | tail -1)
if grep -aq "^latmira: borra: no$" $S && [ -n "$f" ] && grep -Eq "(lo último que llegó antes:|durante la vuelta llegó) una tecla[.,]" <<< "$f" && ! grep -aq "la tecla [0-9]\|Modo administrador»\|pantalla de entrada»" $S; then
  ok "(L-1) LATMIRA no puede BORRA; y el informe de ORDENES (con títulos) dice «una tecla» sin la ventana de la contraseña: «${f#latencia: }»; en todo el registro, ni «la tecla N» ni ese título"
else ko "(L-1) BORRA o el informe con títulos: $(grep -a '^latmira: borra' $S) «$f» $(grep -a 'la tecla [0-9]\|Modo administrador»' $S | head -2 | tr '\n' '|')"; fi
if ! grep -aq "excepción\|\*\*\*" $S; then ok "(L-1) con Ana: ni una excepción ni una queja del núcleo"; else ko "(L-1) con Ana: $(grep -a "excepción\|\*\*\*" $S | head -2 | tr '\n' ' ')"; fi
}
