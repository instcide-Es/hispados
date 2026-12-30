#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/banco_linea.sh - Hispa-64, la línea de la consola en un banco
# (docs/64/HISPA-64.md, sección 78): castel_linea_ini y castel_linea_fin, tal
# cual están en el ensamblador del núcleo, ensambladas aparte y probadas en
# un programa de Linux con dos hilos (banco_linea.c). Sin QEMU.
#
#   banco_linea.sh HISPA64.ASM CARPETA_DE_TRABAJO
#
# Dice una línea por caso y al final «BANCO bien» o «BANCO MAL: ...»:
#   - sola: la línea se toma y se suelta;
#   - el dueño que tarda pero avanza (240 ms, una letra cada 0,3 ms): el que
#     espera vuelve CON la línea, cuando el dueño ha acabado; con «quieta»
#     (lo de antes), vuelve SIN ella, a media línea del otro;
#   - el dueño parado (800 ms sin una letra): el que espera sigue sin ella
#     (como siempre: un procesador parado no para a los demás);
#   - un chorro de letras sin fin: el que espera deja pasar 1024 y sigue;
#   - la línea abierta: el que espera la toma al pasar su plazo;
#   - una letra de tarde en tarde (cada 20 ms, 3 s): el que espera no se
#     queda los 3 s: sigue a las 32.000.000 de vueltas en total;
#   - la abierta con el sello «del futuro» (el TSC de otro procesador, por
#     delante): no se toma en el acto, se espera su plazo en vueltas.
# Mide tiempos de decenas de ms con dos hilos: con el equipo muy cargado (un
# hilo sin procesador más de lo que duran 2.000.000 de vueltas) puede fallar.
set -u
ASM=$1; W=$2
AQUI=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$W" || exit 2
python3 -I - "$ASM" "$W/linea.asm" <<'PY' || { echo "BANCO MAL: no encuentro las rutinas en $ASM"; exit 1; }
import sys
t = open(sys.argv[1], encoding='utf-8').read()
def rutina(nombre):
    i = t.index('\n' + nombre + ':\n') + 1
    j = t.index('\n    ret\n', i) + len('\n    ret\n')
    return t[i:j]
with open(sys.argv[2], 'w', encoding='utf-8') as f:
    f.write('bits 64\ndefault abs\nglobal castel_linea_ini, castel_linea_fin, C_linea, C_linea_abierta, C_linea_car, C_linea_pasos\n')
    f.write('section .note.GNU-stack noalloc noexec nowrite progbits\nsection .text\n')
    f.write(rutina('castel_linea_ini'))
    f.write(rutina('castel_linea_fin'))
    # (los datos, en el orden y con las distancias de ARRANQUE_HISPA64_DATOS)
    f.write('section .bss\nalignb 8\nC_linea: resb 8\nC_serie_no: resb 8\nC_linea_abierta: resb 8\nC_linea_car: resb 8\nC_linea_pasos: resb 8\n')
PY
nasm -f elf64 "$W/linea.asm" -o "$W/linea.o" && gcc -O1 -no-pie -static -o "$W/banco" "$AQUI/banco_linea.c" "$W/linea.o" -lpthread \
  || { echo "BANCO MAL: no se ensambla o no se enlaza"; exit 1; }
mal=""
dice() { echo "$1"; }
r0=$("$W/banco" 0); dice "$r0"; grep -q "tomada sí, soltada sí" <<< "$r0" || mal="$mal sola;"
r1=$("$W/banco" 1); dice "$r1"; grep -q "el dueño había acabado; la línea al volver: tomada (suya)" <<< "$r1" || mal="$mal el que avanza;"
r1q=$("$W/banco" 1 quieta); dice "(quieta) $r1q"; grep -q "NO había acabado; la línea al volver: del otro (SIN ella)" <<< "$r1q" || mal="$mal el que avanza, con «quieta», no falla;"
r2=$("$W/banco" 2); dice "$r2"; grep -q "tras 0 letras del otro; el dueño NO había acabado; la línea al volver: del otro (SIN ella)" <<< "$r2" || mal="$mal el parado;"
r3=$("$W/banco" 3); dice "$r3"; l3=$(sed -E 's/.*tras ([0-9]+) letras.*/\1/' <<< "$r3")
{ grep -q "NO había acabado" <<< "$r3" && [ "${l3:-0}" -ge 1024 ] && [ "${l3:-0}" -lt 16000 ]; } || mal="$mal el chorro;"
r4=$("$W/banco" 4); dice "$r4"; grep -q "la línea al volver: tomada (suya); al acabar: libre" <<< "$r4" || mal="$mal la abierta;"
r5=$("$W/banco" 5); dice "$r5"; t5=$(sed -E 's/.*vuelve a los ([0-9]+)\.[0-9] ms.*/\1/' <<< "$r5"); t2=$(sed -E 's/.*vuelve a los ([0-9]+)\.[0-9] ms.*/\1/' <<< "$r2")
{ grep -q "NO había acabado" <<< "$r5" && [ "${t5:-0}" -gt $(( ${t2:-0} * 4 )) ] && [ "${t5:-99999}" -lt 2900 ]; } || mal="$mal la letra de tarde en tarde;"
r6=$("$W/banco" 6); dice "$r6"; t6=$(sed -E 's/.*vuelve a los ([0-9]+)\.[0-9] ms.*/\1/' <<< "$r6")
{ grep -q "la línea al volver: tomada (suya); al acabar: libre" <<< "$r6" && [ "${t6:-0}" -ge 5 ]; } || mal="$mal la abierta con el sello del futuro;"
if [ -z "$mal" ]; then echo "BANCO bien"; else echo "BANCO MAL:$mal"; exit 1; fi
