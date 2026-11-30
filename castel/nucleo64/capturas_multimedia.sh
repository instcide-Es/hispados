#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_multimedia.sh SALIDA [ANxAL] - la multimedia de Hispa-64
# (docs/64/HISPA-64.md, «La multimedia de Hispa-64»): pantallazos del Mirador,
# Pintura y el Reproductor en Hispa-64 de verdad (QEMU, q35, por UEFI, la
# tableta USB, intel-hda), con la imagen de MULTIMEDIA=1 y un disco FAT32 con
# FOTOS/ (las de multimedia/mirador/pruebas/haz_fotos.py), MUSICA/ (lo de
# REPRO_MUSICA=carpeta, si se dice) y DIBUJOS/; cada programa arrancado con
# «VENTANAS PROGRAMA=...», en claro y en oscuro. Espera la línea «prog: lista
# (» de cada uno y saca el pantallazo; deja SALIDA/qemu-*.png y la serie de
# cada uno (.serie.txt). Con KVM si lo hay. La resolución, la de OVMF
# (1280 x 800); ANxAL la cambia si se puede (-device VGA,xres=,yres=).
# IMAGEN=hispa64.img: una imagen ya hecha (MULTIMEDIA=1, «prueba»), sin hacerla.
# Los procesos: QEMU con setsid, en su grupo, y se para con kill -- -PGID.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
S=$(mkdir -p "$1" && readlink -f "$1")
RES=${2:-}
W=$(mktemp -d)
MM=$AQUI/programas/multimedia
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
if [ -n "${IMAGEN:-}" ] && [ -f "$IMAGEN" ]; then
  # (IMAGEN=hispa64.img: una ya hecha con MULTIMEDIA=1 y «prueba», p. ej. en el PC de Albinyana)
  mkdir -p "$W/img" && cp "$IMAGEN" "$W/img/hispa64.img"
else
MULTIMEDIA=1 nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
fi
# el disco de los datos
nice python3 -I "$MM/mirador/pruebas/haz_fotos.py" "$W/fotos" > /dev/null 2>&1 || { echo "capturas: haz_fotos.py falla"; exit 1; }
rm -rf "$W/fotos/esperadas" "$W/fotos/paisaje.ppm"
truncate -s 96M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null
mmd -i "$W/fat.img" ::/FOTOS ::/MUSICA ::/DIBUJOS
mcopy -i "$W/fat.img" "$W"/fotos/* ::/FOTOS/
[ -n "${REPRO_MUSICA:-}" ] && [ -d "$REPRO_MUSICA" ] && mcopy -s -i "$W/fat.img" "$REPRO_MUSICA"/* ::/MUSICA/
[ -n "${DIBUJO:-}" ] && [ -f "$DIBUJO" ] && mcopy -i "$W/fat.img" "$DIBUJO" ::/DIBUJOS/
KVM=""; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
VGA=""
if [ -n "$RES" ]; then VGA="-vga none -device VGA,xres=${RES%x*},yres=${RES#*x}"; fi
# foto PROGRAMA ARGUMENTOS NOMBRE [TECLAS]: arranca, espera «prog: lista», pulsa las teclas (si las hay) y saca el pantallazo
foto() {
  local prog=$1 arg=$2 nom=$3 teclas=${4:-} lp i pg
  lp=$(echo "$prog" | tr A-Z a-z)
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 300 qemu-system-x86_64 $KVM -machine q35 -m 2048 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 $VGA \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -audiodev none,id=snd0 -device intel-hda -device hda-output,audiodev=snd0 \
    -display none -serial file:"$W/s.txt" -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  pg=$!
  for i in $(seq 1 900); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS $prog$arg{intro}" 2> /dev/null
  for i in $(seq 1 900); do serie "$W/s.txt" | grep -q "^$lp: lista (" && break; sleep 0.2; done
  sleep 4
  if [ -n "$teclas" ]; then
    python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "$teclas" 2> /dev/null
    sleep 5
  fi
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  sleep 1
  kill -- -"$pg" 2> /dev/null; wait "$pg" 2> /dev/null
  if [ -f "$W/$nom.ppm" ]; then
    convert "$W/$nom.ppm" "$S/qemu-$nom.png"
    echo "capturas: $S/qemu-$nom.png ($(serie "$W/s.txt" | grep -m1 "^$lp: lista ("))"
  else echo "capturas: sin el pantallazo de $nom: $(serie "$W/s.txt" | grep -E "^$lp|VENTANAS: ventana" | tail -3 | paste -sd '|')"; fi
  serie "$W/s.txt" > "$S/qemu-$nom.serie.txt"
}
for t in claro oscuro; do
  foto MIRADOR "=--$t=/sata1/FOTOS/foto.jpg" "mirador-$t"
  foto MIRADOR "=--$t=--datos=/sata1/FOTOS/rejilla.heic" "mirador-heic-$t"
  foto MIRADOR "=--$t=--espera=--galeria=/sata1/FOTOS" "mirador-galeria-$t"
  [ -x "$MM/pintura/haz64.sh" ] && foto PINTURA "=--$t=/sata1/FOTOS/paisaje.png" "pintura-$t"
  [ -x "$MM/reproductor/haz64.sh" ] && foto REPRODUC "=--$t" "reproductor-$t"
done
rm -rf "$W"
