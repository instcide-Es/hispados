# Las partes de la prueba de VELOCIDA (las carga prueba.sh): la velocidad
# real del equipo. QEMU no tiene 8088 ni 286: aquí se mira en un 486 y en un
# Pentium; el 8088, el 8087 y el 286 se han mirado en PCjs (docs/8086/
# VELOCIDAD.md). Lo que sí se comprueba entero son las cuentas: el 8088 de
# prueba/velocidad_xt.py ejecuta las mismas rutinas que QEMU y tiene que dar
# lo mismo, bit a bit; y las referencias del XT que lleva VELOCIDA tienen que
# ser las que salen de ese 8088.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

p_velocidad() {
echo "== Hispa-8086: VELOCIDA, la velocidad real del equipo =="
if grep -q "^\s*cpu 8086" ordenes/velocida.asm; then ok "ordenes/velocida.asm se ensambla con «cpu 8086»"; else ko "ordenes/velocida.asm no lleva «cpu 8086»"; fi
local tam=$(stat -c %s build/VELOCIDA.COM)
if [ $tam -lt 10240 ]; then ok "VELOCIDA.COM ocupa $tam octetos"; else ko "VELOCIDA.COM ha crecido a $tam octetos"; fi
if mdir -b -i $IMG/hispa8086-360.img :: | grep -q VELOCIDA.COM; then ok "VELOCIDA.COM va en el disquete del sistema (también en el de 360 K)"; else ko "VELOCIDA.COM no está en el disquete del sistema"; fi
# el 8088 de prueba, con el programa ensamblado con su mapa de símbolos
mkdir -p $T/vx
python3 ../tools/cp437.py ordenes/velocida.asm $T/vx/v.asm
(cd $T/vx && nasm -DMAPA -f bin -o v.com v.asm)
if cmp -s $T/vx/v.com build/VELOCIDA.COM; then ok "el que mide el 8088 de prueba es el mismo VELOCIDA.COM del disquete"; else ko "VELOCIDA.COM con el mapa no es el mismo"; fi
python3 prueba/velocidad_xt.py $T/vx/v.com $T/vx/velocida.map /C > $T/vx/c_xt.txt
python3 prueba/velocidad_xt.py $T/vx/v.com $T/vx/velocida.map > $T/vx/ref.txt
local nombre ref_asm ref_xt
for nombre in ENT FLO MEM; do
  ref_asm=$(grep -o "dd [0-9.]* *; REF_$nombre" ordenes/velocida.asm | awk '{print $2}')
  ref_xt=$(awk -v n=REF_$nombre '$1 == n {print $2}' $T/vx/ref.txt)
  if [ -n "$ref_asm" ] && [ -n "$ref_xt" ] && python3 -c "import sys; a, b = float(sys.argv[1]), float(sys.argv[2]); sys.exit(abs(a - b) > b * 0.002)" $ref_asm $ref_xt
  then ok "la referencia del XT, REF_$nombre = $ref_asm, es la que da el 8088 de prueba ($ref_xt)"
  else ko "REF_$nombre: VELOCIDA lleva «$ref_asm» y el 8088 de prueba da «$ref_xt» (prueba/velocidad_xt.py)"; fi
done

# 1. en un 486: lo que reconoce, lo que mide y cómo lo enseña
cp $IMG/hispa8086-360.img $T/a.img
arranca $T/a.img 486
escribe "limpiar"; escribe "velocida"
if espera v1 "VELOCIDA /L lo guarda en VELOCIDA.TXT." 90; then ok "VELOCIDA acaba y deja el resultado en la pantalla"; else ko "VELOCIDA no acaba"; fi
esta v1 "VELOCIDAD 1.0 · Hispa-8086 · la velocidad real de este equipo" ""
esta v1 "Procesador     80486 (o compatible): de 32 bits" "el procesador: "
esta v1 "Coprocesador   dentro del procesador" "el coprocesador del 486: "
if grep -qE "Reloj          [0-9]+,[0-9] MHz(, medidos con el temporizador| \(emulado o muy rápido\))" $T/v1.txt; then ok "los MHz, con una cifra decimal (en QEMU no son los de un 486 de verdad: si pasan de 150, «emulado o muy rápido»)"; else ko "no salen los MHz"; fi
esta v1 "Vídeo VGA" "el vídeo: "
if grep -qE "Memoria        6[0-9][0-9] K" $T/v1.txt; then ok "la memoria (INT 12h)"; else ko "la memoria"; fi
esta v1 "Comparado con un IBM PC-XT (8088 a 4,77 MHz) = 1,00" ""
local f
for f in "Enteros" "Coma flotante" "Memoria"; do
  if grep -qE "^  $f +[0-9]+,[0-9][0-9] █+░*$" $T/v1.txt; then ok "la barra de «$f», con las veces el XT"; else ko "la barra de «$f»"; fi
done
if grep -qE "^ +└─+┴─+┴─+┴─+┴$" $T/v1.txt && grep -qE "^ +0 +[0-9]+ +[0-9]+ +[0-9]+ +[0-9]+ +veces$" $T/v1.txt; then ok "la regla de las barras, con su escala"; else ko "la regla de las barras"; fi
if grep -qE "Enteros: +[0-9]+ vueltas por segundo$" $T/v1.txt; then ok "las cifras de los enteros"; else ko "las cifras de los enteros"; fi
if grep -qE "Coma flotante: +[0-9]+ vueltas por segundo \(con el coprocesador\)$" $T/v1.txt; then ok "la coma flotante, con el coprocesador"; else ko "la coma flotante con el coprocesador"; fi
if grep -qE "Memoria: +[0-9]+,[0-9] K por segundo, copiando$" $T/v1.txt; then ok "la memoria, en K por segundo"; else ko "la memoria en K por segundo"; fi
if grep -qE "Vídeo: +[0-9]+,[0-9] K por segundo, escribiendo$" $T/v1.txt; then ok "el vídeo, en K por segundo"; else ko "el vídeo en K por segundo"; fi
if grep -qE "Disco A: +[0-9]+,[0-9] K por segundo, leyendo$" $T/v1.txt; then ok "el disco (A:, solo leyendo), en K por segundo"; else ko "el disco"; fi
noesta v1 "Midiendo" "la línea de «Midiendo...» ya no está: "
# 2. /S: la coma flotante por programa aunque haya coprocesador
escribe "cls"; escribe "velocida /s"
espera v2 "VELOCIDA /L lo guarda en VELOCIDA.TXT." 90
esta v2 "Coprocesador   dentro del procesador (sin usar: /S)" "/S: "
if grep -qE "Coma flotante: +[0-9]+ vueltas por segundo \(por programa\)$" $T/v2.txt; then ok "/S: la coma flotante, por programa"; else ko "/S: la coma flotante por programa"; fi
# 3. /C: las mismas cuentas que el 8088 de prueba, bit a bit
escribe "cls"; escribe "velocida /c"; sleep 2
pantalla v3
esta v3 "VELOCIDA /C 08 03" "/C: el procesador (486) y el coprocesador (387): "
local l
for l in "Enteros:" "Programa:"; do
  if [ -n "$(grep "^$l" $T/vx/c_xt.txt)" ] && grep -qxF "$(grep "^$l" $T/vx/c_xt.txt)" $T/v3.txt; then ok "/C: «$l» da lo mismo en QEMU que en el 8088 de prueba"; else ko "/C: «$l» no da lo mismo en QEMU que en el 8088 de prueba"; grep "^$l" $T/vx/c_xt.txt; fi
done
esta v3 "Sueltas: 40E00000 BF800000 41400000 3F400000 4991A6F0 001234DE" "/C: 3+4, 3-4, 3*4, 3/4 y 1193182 de entero a coma flotante y vuelta: "
# la coma flotante por programa, con el coprocesador y en Python: casi lo
# mismo (la de programa corta la mantisa; el coprocesador tiene más precisión)
if python3 - $T/v3.txt <<'PY'
import struct, sys
t = open(sys.argv[1]).read().split('\n')
def valores(c):
    l = [x for x in t if x.startswith(c)][0].split()[1:]
    return [struct.unpack('>f', bytes.fromhex(h))[0] for h in l]
x = [1.0, -1.0, -1.0, -1.0]
tt, t2 = 0.499975, 2.0
for _ in range(4):
    x[0] = (x[0] + x[1] + x[2] - x[3]) * tt
    x[1] = (x[0] + x[1] - x[2] + x[3]) * tt
    x[2] = (x[0] - x[1] + x[2] + x[3]) * tt
    x[3] = (x[1] + x[2] + x[3] - x[0]) / t2
for c in ('Programa:', 'Copro:'):
    v = valores(c)
    for a, b in zip(v, x):
        if abs(a - b) > 1e-5 * max(1, abs(b)):
            print(c, v, x); sys.exit(1)
PY
then ok "/C: la coma flotante, por programa y con el coprocesador, da lo que da Python"; else ko "/C: la coma flotante no da lo que debe"; fi
# 4. /?
escribe "cls"; teclea "velocida /"; tecla shift-slash ret; sleep 1
pantalla v4
esta v4 "VELOCIDA /L   y lo añade al final de VELOCIDA.TXT" "/?: "
apaga

# 5. /L, con el teclado español (la «/» es Mayúsculas+7): dos veces seguidas,
# las dos al final de VELOCIDA.TXT, en texto sin acentos
cp $IMG_REAL/hispa8086-360.img $T/a.img
arranca $T/a.img 486
escribe "limpiar"; teclea "velocida "; tecla shift-7; escribe "l"
if espera v5 "Guardado al final de VELOCIDA.TXT." 90; then ok "VELOCIDA /L lo guarda (tecleado con el español: la «/» es Mayúsculas+7)"; else ko "VELOCIDA /L no lo guarda"; fi
escribe "cls"; teclea "velocida "; tecla shift-7; escribe "l"
espera v6 "Guardado al final de VELOCIDA.TXT." 90
apaga
mtype -i $T/a.img ::VELOCIDA.TXT > $T/velo.txt 2> /dev/null
if [ "$(grep -c '^--- VELOCIDA 1.0, [0-9][0-9]/[0-9][0-9]/20[0-9][0-9] [0-9][0-9]:[0-9][0-9] ---' $T/velo.txt)" = 2 ]; then ok "VELOCIDA.TXT: las dos medidas, una detrás de otra, con la fecha y la hora"; else ko "VELOCIDA.TXT no tiene las dos medidas"; head -3 $T/velo.txt; fi
if LC_ALL=C grep -q '[^ -~]' <(tr -d '\r\n' < $T/velo.txt); then ko "VELOCIDA.TXT lleva letras que no son ASCII"; else ok "VELOCIDA.TXT, solo con letras ASCII (se lee en cualquier sitio)"; fi
if [ "$(grep -c $'\r$' $T/velo.txt)" = "$(wc -l < $T/velo.txt)" ]; then ok "VELOCIDA.TXT, con los saltos de línea de DOS"; else ko "VELOCIDA.TXT: los saltos de línea"; fi
esta velo "Procesador     80486 (o compatible): de 32 bits" "VELOCIDA.TXT: "
esta velo "Video VGA" "VELOCIDA.TXT, sin acentos: "
if grep -qE "^  Enteros +[0-9]+,[0-9][0-9] #+\.*.$" $T/velo.txt; then ok "VELOCIDA.TXT: las barras, con # y ."; else ko "VELOCIDA.TXT: las barras"; fi
if [ "$(grep -cE '^Datos:( [0-9]+/[0-9]+){5} Reloj:( [0-9]+){4}.$' $T/velo.txt)" = 2 ]; then ok "VELOCIDA.TXT: las cifras de las medidas, tal cual (vueltas/tics y el reloj)"; else ko "VELOCIDA.TXT: la línea de «Datos:»"; grep Datos $T/velo.txt; fi

# 6. en un Pentium
cp $IMG/hispa8086-360.img $T/a.img
arranca $T/a.img pentium
escribe "limpiar"; escribe "velocida"
espera v7 "VELOCIDA /L lo guarda en VELOCIDA.TXT." 90
esta v7 "Procesador     Pentium o posterior: de 32 bits" "en un Pentium: "
apaga

# 7. los MHz, con la cuenta exacta: con «-icount shift=7» QEMU hace cada
# instrucción en 128 ns de su reloj (7,8125 millones por segundo) y el
# temporizador va con ese reloj. En el 486 los bucles de los MHz son de AAM
# (15 ciclos): 7,8125 x 15 = 117,2 MHz. En el Pentium cuenta el TSC, que en
# QEMU va a 1 GHz. Con «shift=3» (125 millones por segundo), el 486 sale a
# 1875 MHz: no es de verdad, y lo dice
QMAS="-icount shift=7" arranca $T/a.img 486
escribe "limpiar"; escribe "velocida"
espera v8 "VELOCIDA /L lo guarda en VELOCIDA.TXT." 120
if grep -qE "Reloj          117,[123] MHz, medidos con el temporizador" $T/v8.txt; then ok "486 a 7,8125 MIPS, con AAM de 15 ciclos: 117,2 MHz"; else ko "los MHz del 486 con -icount: $(grep Reloj $T/v8.txt)"; fi
apaga
QMAS="-icount shift=7" arranca $T/a.img pentium
escribe "limpiar"; escribe "velocida"
espera v9 "VELOCIDA /L lo guarda en VELOCIDA.TXT." 120
if grep -qE "Reloj          (999,[89]|1000,[012]) MHz, medidos con el temporizador" $T/v9.txt; then ok "Pentium: los MHz con el TSC (1 GHz en QEMU)"; else ko "los MHz del Pentium con TSC: $(grep Reloj $T/v9.txt)"; fi
apaga
QMAS="-icount shift=3" arranca $T/a.img 486
escribe "limpiar"; escribe "velocida"
espera v10 "VELOCIDA /L lo guarda en VELOCIDA.TXT." 120
if grep -qE "Reloj          187[45],[0-9] MHz \(emulado o muy rápido\)" $T/v10.txt; then ok "un 486 a 1875 MHz no es de verdad: «emulado o muy rápido»"; else ko "486 a 125 MIPS: $(grep Reloj $T/v10.txt)"; fi
apaga
}
