#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/hazlos.sh - Hispa-64, etapa 4 (docs/64/HISPA-64.md,
# sección 10): hace los programas de prueba de la unidad en memoria (los
# módulos del cargador) en la carpeta SALIDA, con los nombres que buscan las
# pruebas del núcleo (prproc64.cas):
#   HOLA, MEMORIA, CUENTA, MALO   en C, ELF64 estáticos sin biblioteca (gcc
#                                 -static -nostdlib -ffreestanding: el de
#                                 Linux x86-64 vale tal cual)
#   HOLACAS                       en Castel, «modelo linux64» (ccastel.py y NASM)
#   SALUDO.TXT                    un texto, para leerlo con open y read
#   HIJOS, ORDENES                [etapa 6] fork, execve, wait4, la consola y
#                                 los plazos; y el intérprete de órdenes
#   MHOLA ... LUA, PRUEBA.LUA     [etapa 7] los de musl (hazmusl.sh: musl y Lua
#                                 se compilan en build/ la primera vez)
#   SONAR, *.WAV, MMEZCLA         [adelgaza] el sonido (hazsonido.sh)
#   WIFID, WIFI                   [etapa 13] el servicio Wi-Fi y su orden (wifi/hazwifi.sh)
#   PRUEBAWIFI                    [h64-prueba-wifi] la prueba de estabilidad del Wi-Fi (wifi/hazwifi.sh)
#   SEGURIDAD, WG, TAILSCALE,     [tanda 7] la seguridad y la red privada
#   ESCUDO, ESCUDOD, SSH, SSHD,   (seguridad/hazseguridad.sh)
#   SERVICIO, HORAD, MSERV        [servidor] (servidor/hazservidor.sh)
#   MSEG
#   MMANDOS                       [juegos] la prueba de los mandos de juegos (juegos/mmandos.c)
#   NVIDIAD                       [etapa 14] el servicio de la NVIDIA (nvidia/haznvidia.sh)
#   BTD, BT, BLUETOOTH            [Bluetooth] el servicio, la orden y la ventana (bt/hazbt.sh)
#   CAMARAD, CAMARA, MCAMARA, MCAMSRV  [la cámara] el servicio, la ventana y sus pruebas (camara/hazcamara.sh)
#   GRABAD, GRABAR, GRABADISCO, MGRABAR  [grabar] el servicio, la orden, la ventana y la prueba (grabar/hazgrabar.sh)
# Uso: hazlos.sh SALIDA   (dice en la última línea los que ha hecho)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$(dirname "$AQUI")")
S=$1
[ -n "$S" ] || { echo "uso: hazlos.sh SALIDA" >&2; exit 2; }
mkdir -p "$S"
HECHOS=""
if command -v gcc > /dev/null; then
  for p in hola memoria cuenta malo archivos hijos ordenes gpu arranque; do
    gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin \
        -fcf-protection=none -fno-asynchronous-unwind-tables -o "$S/$(echo $p | tr a-z A-Z)" "$AQUI/$p.c"
    HECHOS="$HECHOS $(echo $p | tr a-z A-Z)"
  done
fi
python3 -I "$C/ccastel.py" "$AQUI/holacas.cas" -o "$S/holacas.asm" -I "$C/biblioteca64/linux" -I "$C/biblioteca" > /dev/null
nasm -f bin "$S/holacas.asm" -o "$S/HOLACAS"
rm -f "$S/holacas.asm"
python3 -I "$C/ccastel.py" "$AQUI/demo.cas" -o "$S/demo.asm" -I "$C/biblioteca64/linux" -I "$C/biblioteca" > /dev/null
nasm -f bin "$S/demo.asm" -o "$S/DEMO"
rm -f "$S/demo.asm"
cp "$AQUI/saludo.txt" "$S/SALUDO.TXT"
# [etapa 7] los de musl (si no se quieren: SIN_MUSL=1)
MUSL=""
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL=" $("$AQUI/hazmusl.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [etapa 8] los programas gráficos (VENTANAS, NOTAS, PLUMA, CUENTAS: hazventanas.sh)
if [ "${SIN_MUSL:-0}" != 1 ] && [ "${SIN_VENTANAS:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/hazventanas.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [tanda 7] la seguridad y la red privada: SEGURIDAD, WG, TAILSCALE, MSEG, el
# Escudo (ESCUDO, ESCUDOD) y SSH (SSH, SSHD): seguridad/hazseguridad.sh
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/seguridad/hazseguridad.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [servidor] Hispa-Servidor: SERVICIO (el gestor de servicios), HORAD (la hora por la red) y MSERV (las pruebas): servidor/hazservidor.sh
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/servidor/hazservidor.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [etapa 13] el Wi-Fi: WIFID (el servicio, sin biblioteca) y WIFI (la orden, con musl): wifi/hazwifi.sh
if command -v gcc > /dev/null && command -v ld > /dev/null; then
  "$AQUI/wifi/hazwifi.sh" "$S" > /dev/null
  MUSL="$MUSL WIFID"; [ -f "$S/WIFI" ] && MUSL="$MUSL WIFI"; [ -f "$S/PRUEBAWIFI" ] && MUSL="$MUSL PRUEBAWIFI"
fi
# [etapa 14] la NVIDIA: NVIDIAD (el servicio, de momento la sonda; con musl): nvidia/haznvidia.sh
if [ "${SIN_MUSL:-0}" != 1 ] && command -v gcc > /dev/null; then MUSL="$MUSL$("$AQUI/nvidia/haznvidia.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [WDDM] WDDMD: el servicio de los drivers de gráficos del fabricante (con musl): wddm/hazwddm.sh
if [ "${SIN_MUSL:-0}" != 1 ] && command -v gcc > /dev/null; then MUSL="$MUSL$("$AQUI/wddm/hazwddm.sh" --hispa "$S" | tail -1 | cut -d: -f2)"; fi
# [Bluetooth] BTD (el servicio), BT (la orden) y BLUETOOTH (la ventana): bt/hazbt.sh
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/bt/hazbt.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [la cámara] CAMARAD (el servicio), CAMARA (la ventana) y sus pruebas (MCAMARA, MCAMSRV): camara/hazcamara.sh
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/camara/hazcamara.sh" "$S" musl | tail -1 | cut -d: -f2)"; fi
# [grabar] GRABAD (el servicio), GRABAR (la orden), GRABADISCO (la ventana) y MGRABAR (la prueba): grabar/hazgrabar.sh
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/grabar/hazgrabar.sh" "$S" musl | tail -1 | cut -d: -f2)"; fi
# [adelgaza] el sonido: SONAR, los sonidos del sistema y MMEZCLA (hazsonido.sh)
if [ "${SIN_MUSL:-0}" != 1 ]; then MUSL="$MUSL $("$AQUI/hazsonido.sh" "$S" | tail -1 | cut -d: -f2)"; fi
# [juegos] MMANDOS, la prueba de los mandos de juegos (con «mandosim»; sin SDL: el
# resto de los juegos va en su paquete, juegos/hazjuegos.sh)
if [ "${SIN_MUSL:-0}" != 1 ] && [ -x "$(dirname "$C")/build/musl/bin/musl-gcc" ]; then
  "$(dirname "$C")/build/musl/bin/musl-gcc" -std=gnu11 -O2 -static -o "$S/MMANDOS" "$AQUI/juegos/mmandos.c" "$AQUI/juegos/mandos_ini.c" && MUSL="$MUSL MMANDOS"
fi
# [etapa 11 b] ACPICA en el núcleo (acpi/hispa64/hacer.sh): ACPICA64.BIN
ACPICA=""
if command -v gcc > /dev/null && command -v ld > /dev/null && [ "${SIN_ACPICA:-0}" != 1 ]; then
  "$(dirname "$C")/acpi/hispa64/hacer.sh" "$S/ACPICA64.BIN" && ACPICA=" ACPICA64.BIN"
fi
echo "hechos:$HECHOS HOLACAS DEMO SALUDO.TXT$MUSL$ACPICA"
