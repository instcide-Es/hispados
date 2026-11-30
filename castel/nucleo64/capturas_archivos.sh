#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_archivos.sh PROGRAMAS SALIDA - [h64-archivos]:
# pantallazos de ARCHIVOS y AJUSTES en Hispa-64 de verdad (QEMU, q35, por
# UEFI, 1280 x 800, la tableta USB), en claro y en oscuro, para que Carlos
# mire el tamaño, el orden y la jerarquía: una imagen con los programas de
# PROGRAMAS (los de hazlos.sh) y un disco FAT32 con Documentos (textos, una
# hoja, un PDF y una imagen). Deja en SALIDA archivos-claro.png,
# archivos-oscuro.png, ajustes-claro.png y ajustes-oscuro.png (y la salida
# del puerto serie de cada uno). Con KVM si lo hay.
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
truncate -s 64M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null
mmd -i "$W/fat.img" ::/Documentos ::/Documentos/Cartas ::/Documentos/Facturas
for f in "carta a la familia.txt" "nota 1.txt" "nota 2.txt" "nota 10.txt"; do echo "$f: ñandú y pingüino." > "$W/x"; mcopy -i "$W/fat.img" "$W/x" "::/Documentos/$f"; done
printf 'Nombre;Cuota\nAna;20\n' > "$W/x"; mcopy -i "$W/fat.img" "$W/x" ::/Documentos/cuotas.csv
head -c 90000 /dev/zero > "$W/x"; mcopy -i "$W/fat.img" "$W/x" ::/Documentos/informe.odt; mcopy -i "$W/fat.img" "$W/x" ::/Documentos/manual.pdf
mcopy -i "$W/fat.img" "$W/x" ::/Documentos/presupuesto.xlsx
python3 -I -c "import zlib,struct,sys
for n,(w,h) in zip(sys.argv[1:],((320,200),(160,240))):
  raw=b''.join(b'\0'+b''.join(bytes([(x*255)//w,(y*255)//h,(x^y)%256]) for x in range(w)) for y in range(h))
  c=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
  open(n,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))" "$W/a.png" "$W/b.png"
mcopy -i "$W/fat.img" "$W/a.png" ::/Documentos/playa.png; mcopy -i "$W/fat.img" "$W/b.png" ::/Documentos/torre.png
KVM=""; [ -c /dev/kvm ] && [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
foto() {   # ORDEN ESPERA NOMBRE: arranca, la orden, espera ESPERA y el pantallazo
  local orden=$1 esp=$2 nom=$3 i q
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  timeout 300 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -device intel-hda -device hda-output,audiodev=sn -audiodev none,id=sn \
    -display none -serial file:"$W/s.txt" -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  q=$!
  for i in $(seq 1 750); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "$orden{intro}" 2> /dev/null
  for i in $(seq 1 600); do serie "$W/s.txt" | grep -q -- "$esp" && break; sleep 0.2; done
  sleep 4
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  kill $q 2> /dev/null; wait $q 2> /dev/null
  if [ -f "$W/$nom.ppm" ]; then
    convert "$W/$nom.ppm" "$S/$nom.png"
    echo "capturas: $S/$nom.png"
  else echo "capturas: sin el pantallazo de $nom: $(serie "$W/s.txt" | grep -E "^equipo|^ajustes|VENTANAS: ventana" | tail -3 | paste -sd '|')"; fi
  serie "$W/s.txt" > "$S/$nom.serie.txt"
}
foto "VENTANAS EQUIPO=/sata1/Documentos" "^equipo: lista (tema" archivos-claro
foto "VENTANAS EQUIPO=--oscuro=/sata1/Documentos" "^equipo: lista (tema" archivos-oscuro
foto "VENTANAS AJUSTES=pantalla" "^ajustes: lista (tema" ajustes-claro
foto "VENTANAS AJUSTES=--oscuro=fecha" "^ajustes: lista (tema" ajustes-oscuro
rm -rf "$W"
