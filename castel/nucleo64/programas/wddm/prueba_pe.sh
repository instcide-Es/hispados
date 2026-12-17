#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/prueba_pe.sh [SEMILLA] [CASOS]
# Hispa-64, WDDMD: el cargador de .sys (pe64.c) contra archivos estropeados,
# SIN root y sin QEMU: hace wddmd en una carpeta temporal y le pasa
# fuzz_pe.py (un PE fabricado por él mismo, ningún .sys de fuera; por
# omisión semilla 1 y 600 casos + 3 fijos). Cada caso va a «wddmd --mira»,
# que no ejecuta nada del driver, con tope de 10 s: tiene que acabar con 0
# o 1, y el PE sin estropear tiene que cargar con lo que se espera.
# Los temporales, en $TMPDIR (si no, el /tmp del sistema).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
SEMILLA=${1:-1}; CASOS=${2:-600}
[ "$(id -u)" = 0 ] && echo "prueba_pe: no hace falta ser root (y mejor no serlo)"
T=$(mktemp -d "${TMPDIR:-/tmp}/wddm-pe.XXXXXX") || exit 2
trap 'rm -rf "$T"' EXIT
echo "== [WDDM] el cargador de .sys contra archivos estropeados (sin root) =="
"$AQUI/hazwddm.sh" "$T" >/dev/null || { echo "prueba_pe: no compila"; exit 2; }
timeout --foreground 1800 python3 -I "$AQUI/fuzz_pe.py" "$T/wddmd" --semilla "$SEMILLA" --casos "$CASOS" --tiempo 10
R=$?
[ "$R" = 0 ] && echo "RESULTADO: bien" || echo "RESULTADO: MAL ($R)"
exit "$R"
