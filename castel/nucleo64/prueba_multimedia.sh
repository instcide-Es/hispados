#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/prueba_multimedia.sh CARPETA - la multimedia de Hispa-64 (docs/64/
# HISPA-64.md, «La multimedia de Hispa-64») dentro de Hispa-64 (QEMU, q35,
# UEFI, 4 procesadores, con KVM si lo hay; intel-hda grabando a un WAV): la
# imagen con MULTIMEDIA=1 y un disco FAT32 con las fotos de
# multimedia/mirador/pruebas/haz_fotos.py (FOTOS/) y la música de prueba
# (MUSICA/, si el Reproductor la deja en build/mm-obj/musica):
#   - MIRADOR con la foto HEIC en rejilla (2 x 2 trozos HEVC, girada por
#     irot, con EXIF): lo que dice por la serie y el pantallazo (la foto en
#     su sitio); las miniaturas de la carpeta en otro hilo; la galería (G);
#     el WebP animado y el AVIF;
#   - PINTURA y REPRODUC (si están): que abren su ventana con el aspecto de
#     hoy («prog: lista (»), y lo que diga cada uno.
# Dice «bien:»/«MAL:» de cada cosa y acaba con «== multimedia en Hispa-64: N
# bien, M mal». QEMU, con setsid en su grupo; se para con kill -- -PGID.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../.." && pwd)
W=${1:?uso: prueba_multimedia.sh CARPETA}
mkdir -p "$W"
W=$(cd "$W" && pwd)
MM=$AQUI/programas/multimedia
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
nok=0; nmal=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; nmal=$((nmal + 1)); }
fin() { echo "== multimedia en Hispa-64: $nok bien, $nmal mal"; [ $nmal = 0 ]; exit $?; }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
rm -rf "$W/img" "$W/fotos"
if ! MULTIMEDIA=1 nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1; then
  ko "imagen.sh no hace la imagen con MULTIMEDIA=1: $(tail -2 "$W/img.txt" | paste -sd ' ')"; fin
fi
for p in MIRADOR PINTURA REPRODUC; do
  [ -f "$W/img/prog/$p" ] && echo "  ($p: $(stat -c %s "$W/img/prog/$p") octetos)"
done
# [0.14] FOTOS_DE=CARPETA: las fotos de haz_fotos.py ya hechas en otro equipo
# (el E14 no tiene ImageMagick ni ffmpeg, y sin root no se instalan)
if [ -n "${FOTOS_DE:-}" ] && [ -d "$FOTOS_DE" ]; then mkdir -p "$W/fotos" && cp -r "$FOTOS_DE"/. "$W/fotos/"
else nice python3 -I "$MM/mirador/pruebas/haz_fotos.py" "$W/fotos" > /dev/null 2>&1 || { ko "haz_fotos.py falla"; fin; }; fi
rm -rf "$W/fotos/esperadas" "$W/fotos/paisaje.ppm"
NF=$(ls "$W/fotos" | wc -l)
truncate -s 96M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null
mmd -i "$W/fat.img" ::/FOTOS ::/MUSICA ::/DIBUJOS
mcopy -i "$W/fat.img" "$W"/fotos/* ::/FOTOS/
[ -d "$R/build/mm-obj/musica" ] && mcopy -s -i "$W/fat.img" "$R"/build/mm-obj/musica/* ::/MUSICA/ 2> /dev/null
KVM=""; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
S=$W/serie.txt
arranca() {   # graba el sonido en W/son.wav
  rm -f "$S" "$W/m.sock" "$W/son.wav"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 2048 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -audiodev wav,id=snd0,path="$W/son.wav",out.frequency=48000 -device intel-hda -device hda-output,audiodev=snd0 \
    -display none -serial file:"$S" -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  QG=$!
}
para() { kill -- -"$QG" 2> /dev/null; wait "$QG" 2> /dev/null; }
espera() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$S" | grep -q -- "$1" && return 0; kill -0 "$QG" 2> /dev/null || return 1; sleep 0.2; done; return 1; }
teclas() { python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "$@" 2> /dev/null; }
foto() { python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$1.ppm" 2> /dev/null; }
# ---- el Mirador ----
arranca
if ! espera "^/.*> " 180; then ko "Hispa-64 no llega al intérprete: $(serie "$S" | tail -3 | paste -sd '|')"; para; fin; fi
sleep 1
teclas "VENTANAS MIRADOR=--espera=/sata1/FOTOS/rejilla.heic{intro}"
if espera "^mirador: lista (" 120; then
  sleep 3
  foto mirador-heic
  teclas "g"
  espera "^mirador: galería" 30 && sleep 3 && foto mirador-galeria
  teclas "{izq}{izq}{izq}{izq}{intro}"
  sleep 3
  teclas "{esc}"
  sleep 1
fi
V=$(serie "$S")
para
if grep -q "^mirador: imagen rejilla.heic: 400 x 480, HEIC, 1 cuadro, orientación 8, con EXIF" <<< "$V" && grep -q "^mirador: tema claro" <<< "$V"; then
  ok "MIRADOR en Hispa-64: la foto HEIC (2 x 2 trozos HEVC con libde265 en 4 hilos, girada por irot, con EXIF): $(grep -m1 -o 'rejilla.heic: .*' <<< "$V")"
else ko "MIRADOR y la foto HEIC: $(grep -E '^mirador' <<< "$V" | head -5 | paste -sd '|'); $(grep -E 'parado|excepción|VENTANAS: no' <<< "$V" | head -3 | paste -sd '|')"; fi
if grep -q "^mirador: miniaturas: $NF hechas en [0-9]* ms" <<< "$V"; then ok "las miniaturas de la carpeta, en otro hilo: $(grep -m1 -o "$NF hechas en [0-9]* ms" <<< "$V") (JPEG, PNG, GIF, AVIF y HEIC)"
else ko "las miniaturas: $(grep 'miniaturas\|mirador: carpeta' <<< "$V" | paste -sd '|')"; fi
# el pantallazo: la foto (el cielo azul y la hierba verde) en medio, la barra arriba (clara)
cuenta() { python3 -I "$AQUI/pantallazo.py" cuenta "$@" 2> /dev/null; }
if [ -f "$W/mirador-heic.ppm" ]; then
  n_verde=$(python3 -I -c 'import sys
d=open(sys.argv[1],"rb").read(); c=[];i=0
while len(c)<4:
  while d[i:i+1].isspace(): i+=1
  j=i
  while not d[j:j+1].isspace(): j+=1
  c.append(d[i:j]); i=j
p=d[i+1:]; v=0; a=0
for k in range(0,len(p),3):
  r,g,b=p[k],p[k+1],p[k+2]
  if g>r+20 and g>b+20 and g>70: v+=1
  if b>r+40 and b>150: a+=1
print(v, a)' "$W/mirador-heic.ppm")
  if [ "${n_verde%% *}" -gt 20000 ] && [ "${n_verde##* }" -gt 5000 ]; then ok "el pantallazo de la foto HEIC: los colores en su sitio (${n_verde%% *} puntos verdes de la hierba, ${n_verde##* } azules del cielo)"
  else ko "el pantallazo de la foto HEIC: $n_verde (verdes, azules)"; fi
else ko "sin el pantallazo del Mirador"; fi
if grep -q "^mirador: galería: $NF imágenes" <<< "$V" && grep -q "^mirador: imagen anim.gif: 160 x 120, GIF, 3 cuadros" <<< "$V"; then
  ok "la galería (G) y abrir desde ella con el teclado: $(grep '^mirador: imagen' <<< "$V" | tail -1 | sed 's/^mirador: imagen //')"
else ko "la galería: $(grep 'galería\|^mirador: imagen' <<< "$V" | tail -3 | paste -sd '|')"; fi
echo "$V" > "$W/mirador.serie.txt"
# ---- Pintura y el Reproductor (si están) ----
for p in PINTURA REPRODUC; do
  lp=$(echo "$p" | tr A-Z a-z)
  [ -f "$W/img/prog/$p" ] || continue
  arranca
  espera "^/.*> " 180 || { ko "$p: Hispa-64 no llega al intérprete"; para; continue; }
  sleep 1
  case $p in
    PINTURA) teclas "VENTANAS PINTURA=/sata1/FOTOS/paisaje.png{intro}" ;;
    REPRODUC) teclas "VENTANAS REPRODUC{intro}" ;;
  esac
  if espera "^$lp: lista (" 120; then sleep 3; foto "$lp"; fi
  V=$(serie "$S")
  para
  echo "$V" > "$W/$lp.serie.txt"
  if grep -q "^$lp: lista (" <<< "$V" && grep -q "^$lp: tema claro" <<< "$V"; then ok "$p en Hispa-64: la ventana con el aspecto de hoy ($(grep -m1 "^$lp: lista (" <<< "$V" | sed "s/^$lp: //"))"
  else ko "$p en Hispa-64: $(grep -E "^$lp" <<< "$V" | head -4 | paste -sd '|'); $(grep -E 'parado|excepción' <<< "$V" | head -2 | paste -sd '|')"; fi
done
fin
