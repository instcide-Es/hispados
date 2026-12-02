#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_termo.sh PROGRAMAS SALIDA - el Termómetro 64 (docs/64/
# HISPA-64.md, sección 54) en Hispa-64 de verdad (QEMU, q35, por UEFI, la
# tableta USB, 1280 × 800), en claro y en oscuro: con «--simula» (QEMU no
# tiene sensores: todo de mentira y lo dice el título) las ocho pestañas,
# una tras otra con Ctrl+Tab; y sin simular, el Resumen y el Procesador
# como los ve Hispa-64 en una máquina virtual (sin sensor: lo dice en
# llano). Y el menú Inicio con el Termómetro y su icono. Una imagen con los
# programas de PROGRAMAS (los de hazlos.sh), un disco SATA y uno NVMe. Deja
# SALIDA/termo-<tema>-<pestaña>.png y lo que dijo cada arranque
# (.serie.txt). Dice «capturas: N bien, M mal». Con KVM si lo hay. QEMU, con
# setsid; se para solo por su grupo (kill -- -PGID).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2")
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
truncate -s 64M "$W/sata.img"; truncate -s 64M "$W/nvme.img"
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
nb=0; nm=0; Q=""
espera() {   # TEXTO SEGUNDOS
  local i
  for i in $(seq 1 $(( $2 * 5 ))); do serie "$W/s.txt" | grep -q -- "$1" && return 0; sleep 0.2; done
  return 1
}
arranca() {
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 900 qemu-system-x86_64 $KVM -machine q35 -m 2048 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/sata.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1,model=TERMO-SATA \
    -drive file="$W/nvme.img",format=raw,if=none,id=d2,snapshot=on -device nvme,drive=d2,serial=TERMO1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$W/s.txt" \
    -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  Q=$!
  espera "^/.*> " 300
  sleep 1
}
para() { [ -n "$Q" ] && kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; Q=""; }
foto() {   # NOMBRE: el pantallazo, a SALIDA/NOMBRE.png
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$1.ppm" 2> /dev/null
  if [ -f "$W/$1.ppm" ] && [ "$(python3 -I "$AQUI/pantallazo.py" oscuros "$W/$1.ppm" 0 60 1280 600 2> /dev/null || echo 0)" -gt 500 ]; then
    convert "$W/$1.ppm" "$S/$1.png"; rm -f "$W/$1.ppm"
    echo "capturas: bien: $S/$1.png"; nb=$((nb + 1))
  else echo "capturas: MAL: sin el pantallazo de $1"; nm=$((nm + 1)); fi
}
orden() { python3 -I "$AQUI/pantallazo.py" orden "$W/m.sock" "$1" 2> /dev/null; }
for t in claro oscuro; do
  # las ocho pestañas, simuladas
  arranca
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS TERMO=--simula=--$t{intro}" 2> /dev/null
  if espera "^termo: lista (" 120; then
    sleep 4
    foto "termo-$t-resumen"
    for p in Procesador Gráfica Discos Batería Memoria Esfuerzo Historial; do
      orden "sendkey ctrl-tab"
      espera "^termo: pestaña $p$" 20; sleep 2
      foto "termo-$t-$(echo "$p" | tr 'A-ZÁÉÍÓÚ' 'a-záéíóú' | sed 'y/áéíóú/aeiou/')"
    done
  else echo "capturas: MAL: TERMO --simula ($t) no dice «lista»: $(serie "$W/s.txt" | grep -E '^termo|VENTANAS: ventana' | tail -3 | paste -sd '|')"; nm=$((nm + 1)); fi
  serie "$W/s.txt" > "$S/termo-$t-simulado.serie.txt"
  para
  # sin simular: lo que ve en una máquina virtual (sin sensor), y el menú Inicio
  arranca
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS TERMO=--$t{intro}" 2> /dev/null
  if espera "^termo: lista (" 120; then
    sleep 4
    foto "termo-$t-maquina-virtual"
    orden "sendkey ctrl-tab"; espera "^termo: pestaña Procesador$" 20; sleep 2
    foto "termo-$t-maquina-virtual-procesador"
    orden "sendkey ctrl-tab"; orden "sendkey ctrl-tab"; espera "^termo: pestaña Discos$" 20; sleep 2
    foto "termo-$t-maquina-virtual-discos"
    python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "{logo}" 2> /dev/null
    if espera "la opción «TERMO»" 20; then sleep 1; foto "termo-$t-menu-inicio"; else echo "capturas: MAL: el menú Inicio sin el Termómetro"; nm=$((nm + 1)); fi
  else echo "capturas: MAL: TERMO ($t) no dice «lista»: $(serie "$W/s.txt" | grep -E '^termo|VENTANAS: ventana' | tail -3 | paste -sd '|')"; nm=$((nm + 1)); fi
  serie "$W/s.txt" > "$S/termo-$t.serie.txt"
  para
done
echo "capturas: $nb bien, $nm mal"
rm -rf "$W"
