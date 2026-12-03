#!/bin/bash
# (auditoría 02/12/2026) vista.c, es_programa: un adjunto «factura.exe.» o
# «factura.exe » (el disco lo guarda sin el punto o el espacio del final) es
# un programa: se pregunta antes de abrirlo. Saca la función de vista.c tal
# cual y la prueba.
set -u
AQUI=$(dirname "$(readlink -f "$0")")/..; T=$(mktemp -d); trap 'rm -rf $T' EXIT
{ echo '#include <stdio.h>'; echo '#include <string.h>'; echo 'typedef unsigned int u32;'
  awk '/^static int es_programa\(/{p=1} p{print} p&&/^}/{exit}' "$AQUI/vista.c"
  cat <<'C'
int main(void) {
	const char *si[] = { "factura.exe", "factura.exe.", "factura.exe ", "FACTURA.EXE. .", "x.js." }, *no[] = { "foto.jpg", "nota.txt.", "exe" };
	int i, mal = 0;
	for (i = 0; i < 5; i++) if (!es_programa(si[i])) { printf("  FAIL «%s» no se toma por un programa\n", si[i]); mal = 1; }
	for (i = 0; i < 3; i++) if (es_programa(no[i])) { printf("  FAIL «%s» se toma por un programa\n", no[i]); mal = 1; }
	if (!mal) printf("  OK   es_programa: con un punto o un espacio al final, también («factura.exe.»)\n");
	return mal; }
C
} > $T/p.c
gcc -O1 -Wall -o $T/p $T/p.c && $T/p
