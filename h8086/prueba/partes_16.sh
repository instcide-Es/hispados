# Las partes de la prueba que llegan con la versión 0.16: los arreglos de la
# segunda vuelta de la auditoría (29-11-2026). Cada comprobación dice el
# hallazgo («N1»...). Las carga prueba.sh, que tiene las funciones.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

# ---- N1 (y el 3 de la vuelta 1): «.» y «..» tampoco como nombre NUEVO ----
p_auditoria2_nombres() {
echo "== Hispa-8086: auditoría 2, N1: RENOMBRAR a «.» o «..» no vale =="
cp $IMG/hispa8086-360.img $T/a.img
arranca $T/a.img 486
escribe "limpiar"; escribe "creardir docs"; escribe "copiar hola.com docs"; sleep 2
escribe "renombrar docs .."; escribe "renombrar hola.com ."; escribe "dir docs"
pantalla n1
renglon n1 "No se puede: acceso denegado." "N1: RENOMBRAR a «..» y a «.», negados: " 2
esta n1 "HOLA.COM" "N1: tras «RENOMBRAR DOCS ..» DOCS sigue y se ve lo de dentro: "
apaga
if mdir -i $T/a.img ::DOCS/HOLA.COM > /dev/null 2>&1 && mdir -i $T/a.img ::HOLA.COM > /dev/null 2>&1 && fsck.fat -n $T/a.img > $T/fsck.txt 2>&1; then
  ok "N1: desde fuera, DOCS\\HOLA.COM y HOLA.COM con su nombre, y fsck.fat sin errores"; else ko "N1: un nombre se ha cambiado a «.» o «..», o la FAT está mal"; mdir -i $T/a.img ::; cat $T/fsck.txt; fi
}
