# La parte de la prueba de MHZ (la carga prueba.sh): qué procesador hay y a
# cuántos MHz va. QEMU no emula nada anterior al 486, así que aquí se
# comprueba la parte de 486 y Pentium, y la cuenta: con «-icount shift=7»
# QEMU hace cada instrucción en 128 ns de su reloj (7,8125 millones por
# segundo) y el temporizador va con ese reloj, así que un 486 «va» a
# 7,8125 x 15 (los ciclos de un AAM en el 486) = 117,2 MHz justos, y en el
# Pentium el TSC de QEMU cuenta a 1 GHz. Sin -icount la cifra es la que
# salga (la de un emulador): se mira que no se cuelgue y que diga algo.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

p_mhz() {
echo "== Hispa-8086: MHZ, el procesador y su frecuencia =="
if grep -q "^        cpu 8086" ordenes/mhz.asm; then ok "ordenes/mhz.asm se ensambla con «cpu 8086»"; else ko "ordenes/mhz.asm no lleva «cpu 8086»"; fi
tam=$(stat -c %s build/MHZ.COM)
if [ $tam -lt 2048 ]; then ok "MHZ.COM ocupa $tam octetos"; else ko "MHZ.COM ha crecido a $tam octetos"; fi
if mdir -i $IMG/hispa8086-360.img ::MHZ.COM > /dev/null 2>&1; then ok "MHZ.COM está en el disquete de 360 K"; else ko "MHZ.COM no está en el disquete de 360 K"; fi
cp $IMG/hispa8086-360.img $T/a.img
arranca $T/a.img 486
escribe "limpiar"; escribe "mhz"; espera z1 "Frecuencia" 30; sleep 2
pantalla z1
esta z1 "Procesador: 80486" "en un 486: "
esta z1 "Frecuencia: " "y una frecuencia (emulada): "
escribe "limpiar"; escribe "mhz /?"
pantalla z2
esta z2 "MHZ - qué procesador hay y a cuántos MHz va" "MHZ /?: "
esta z2 "En un emulador la cifra no es real." "MHZ /?: "
noesta z2 "Frecuencia" "con /? no mide: "
apaga
QMAS="-icount shift=7" arranca $T/a.img 486
escribe "limpiar"; escribe "mhz"; espera z3 "Parecido a:" 60; sleep 1
pantalla z3
esta z3 "Procesador: 80486" "con -icount: "
if grep -qE "Frecuencia: 117,[123] MHz" $T/z3.txt; then ok "un 486 a 7,8125 MIPS con AAM de 15 ciclos: 117,2 MHz (la cuenta)"; else ko "la cuenta del 486: $(grep Frecuencia $T/z3.txt)"; fi
esta z3 "Parecido a: PC 486 (25-100 MHz)" "y a qué se parece: "
apaga
QMAS="-icount shift=7" arranca $T/a.img pentium
escribe "limpiar"; escribe "mhz"; espera z4 "Parecido a:" 60; sleep 1
pantalla z4
esta z4 "Procesador: Pentium o posterior" "en un Pentium (CPUID): "
if grep -qE "Frecuencia: (999,[89]|1000,[012]) MHz" $T/z4.txt; then ok "con el TSC de QEMU (1 GHz): 1000 MHz"; else ko "la cuenta con TSC: $(grep Frecuencia $T/z4.txt)"; fi
esta z4 "Parecido a: Pentium o posterior" ""
apaga
QMAS="-icount shift=3" arranca $T/a.img 486
escribe "limpiar"; escribe "mhz"; espera z5 "Frecuencia" 60; sleep 1
pantalla z5
if grep -qE "Frecuencia: 1875,[0-9] MHz" $T/z5.txt; then ok "un 486 a 125 MIPS: 1875 MHz, y lo dice"; else ko "un 486 a 125 MIPS: $(grep Frecuencia $T/z5.txt)"; fi
esta z5 "emulado o muy rápido" ""
apaga
}
