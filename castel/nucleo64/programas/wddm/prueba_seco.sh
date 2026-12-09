#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/prueba_seco.sh nvlddmkm.sys nvami.inf
# Hispa-64, WDDMD, etapa W2 (docs/64/HISPA-64.md, sección 75): el driver de
# NVIDIA de Windows «en seco», sin tarjeta (una GTX 1050 de portátil de
# mentira, sin nada detrás): que el informe diga que no le falta nada y que
# el arranque llegue hasta donde hace falta la tarjeta de verdad
# (DriverEntry y AddDevice bien, y StartDevice hasta poner a la vista sus
# registros). El driver NO está en el repositorio: lo baja cada uno de
# nvidia.com (probado con el 582.78). Sin root. No lo corra como root: es
# código cerrado de otro (aquí no toca nada del equipo, pero no hace falta).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../../.." && pwd)
SYS=${1:?uso: prueba_seco.sh nvlddmkm.sys nvami.inf}; INF=${2:?falta el .inf}
T=$(mktemp -d /tmp/wddm-seco.XXXXXX); trap 'rm -rf "$T"' EXIT
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
mal() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
"$AQUI/hazwddm.sh" "$T" > /dev/null || { echo "no se puede hacer wddmd" >&2; exit 2; }
echo "== [WDDM W2] $(basename "$SYS") en seco =="
"$T/wddmd" --mira "$SYS" > "$T/mira.txt" 2>&1
grep -q "faltan 0$" "$T/mira.txt" && ok "el informe: $(grep -o 'pide .*' "$T/mira.txt" | head -1)" || mal "el informe: $(tail -1 "$T/mira.txt")"
timeout 300 "$T/wddmd" --seco 10DE:1C8D:15E01043:A1 --charla "$SYS" "$INF" > "$T/seco.txt" 2>&1; R=$?
hay() { grep -q -- "$1" "$T/seco.txt"; }
hay "^wddm: del .inf: el modelo «NVIDIA GeForce GTX 1050» (por su subsistema)" && ok "el .inf: $(grep -o 'el modelo.*' "$T/seco.txt" | head -1)" || mal "no se encuentra el modelo en el .inf"
hay "^wddm: DriverEntry: bien" && hay "^wddm: el driver se apunta como driver COMPLETO" && ok "DriverEntry: bien; se apunta en dxgkrnl como driver completo" || mal "DriverEntry: $(grep -m1 'DriverEntry:' "$T/seco.txt")"
hay "^wddm: AddDevice: bien" && ok "AddDevice: bien" || mal "AddDevice: $(grep -m1 'AddDevice:' "$T/seco.txt")"
hay "^wddm: nt: MmMapIoSpace(DE000000, 16777216) = " && ok "StartDevice llega a poner a la vista los registros de la tarjeta (BAR0, 16 MB)" || mal "StartDevice no llega a la tarjeta: $(grep -m1 'StartDevice: ' "$T/seco.txt")"
hay "^wddm: RESUMEN: .*StartDevice: MAL" && [ "$R" = 1 ] && ! hay "PARADO\|SE HA PASADO EL TIEMPO" \
    && ok "sin tarjeta detrás, el driver dice que no y vuelve (sin pararse ni quedarse colgado): $(grep -o 'StartDevice: MAL ([0-9A-F]*)' "$T/seco.txt" | tail -1)" \
    || mal "el final: código $R; $(grep 'PARADO\|TIEMPO\|RESUMEN' "$T/seco.txt" | tail -1 | cut -c1-200)"
echo "    $(grep -o 'el driver ha llamado a .*' "$T/seco.txt" | tail -1)"
# Lo mismo con el ACPI de un portátil de dos gráficas, de mentira (como el del Asus GL553V: la tarjeta tiene aparato en
# ACPI y dentro solo métodos). El driver pregunta los hijos en dos veces, con la salida aparte de la entrada; con la
# respuesta como la da Windows («AeiG», el aparato y todo lo de dentro) sigue hasta los registros de la tarjeta. (En la
# prueba WDDM-NVIDIA-2 se quedaba ahí: C014000F.)
echo "== [WDDM W2] $(basename "$SYS") en seco, con ACPI de portátil =="
timeout 300 "$T/wddmd" --seco 10DE:1C8D:15E01043:A1:acpi --charla "$SYS" "$INF" > "$T/seco.txt" 2>&1; R=$?
hay "^wddm: acpi: >> pedido 32C020h (IoCallDriver a .*): entrada de 16 octetos («AeiH»).*salida: aparte, sitio para 20 octetos" \
    && hay "^wddm: acpi: << pedido 32C020h: resultado 80000005 .*; se le dejan 20 octetos en su salida: 41 65 69 47 " \
    && ok "el driver pregunta los hijos de su aparato de ACPI con sitio solo para la cabecera (20 octetos, salida aparte): se le dice cuánto hace falta" \
    || mal "la primera pregunta de los hijos: $(grep -m1 'acpi: << pedido' "$T/seco.txt" | cut -c1-200)"
[ "$(grep -c '^wddm: acpi: << pedido 32C020h: resultado 00000000 (bien); se le dejan [0-9]* octetos en su salida: 41 65 69 47 06 00 00 00 01 00 00 00 14 00 00 00 5C 5F 53 42 2E 50 43 49 30 2E 50 45 47 30 2E 50 45 47 50 00 ' "$T/seco.txt")" = 1 ] \
    && ok "y los vuelve a pedir con ese sitio: los 6 (el aparato y sus métodos), en su salida" || mal "la segunda pregunta de los hijos: $(grep 'acpi: << pedido' "$T/seco.txt" | sed -n 2p | cut -c1-200)"
! hay "StartDevice: C014000F" && hay "^wddm: nt: MmMapIoSpace(DE000000, 16777216) = " && [ "$R" = 1 ] && ! hay "PARADO\|SE HA PASADO EL TIEMPO" \
    && ok "con eso el driver da por bueno el ACPI y sigue hasta los registros de la tarjeta (BAR0): $(grep -o 'StartDevice: MAL ([0-9A-F]*)' "$T/seco.txt" | tail -1), que aquí no hay tarjeta" \
    || mal "con ACPI no llega a la tarjeta: código $R; $(grep 'StartDevice: \|PARADO\|TIEMPO' "$T/seco.txt" | tail -1 | cut -c1-200)"
echo "RESULTADO: $BIEN bien, $MAL mal"
[ "$MAL" = 0 ]
