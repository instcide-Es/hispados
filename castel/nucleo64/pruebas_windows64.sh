#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_windows64.sh [CARPETA] - Hispa-64 0.17 (docs/64/HISPA-64.md,
# sección 84): INSTALAR junto a Windows, como en el Asus GL553V de Carlos
# (el disco de Windows reducido desde Windows, con el hueco EN MEDIO: entre
# C: y la de recuperación, que queda al final).
#   El disco de mentira (GPT, 28 GB, SATA por AHCI): la EFI de Windows (100 MB,
#   FAT32 con \EFI\Microsoft\Boot\bootmgfw.efi, un BCD, \EFI\BOOT y 30 MB de
#   cosas del fabricante), la reservada de Microsoft (16 MB), C: (NTFS, 6 GB),
#   20 GB libres y la de recuperación (NTFS, 900 MB, al final). El «Windows»
#   es un GRUB que dice «WINDOWS DE MENTIRA» por el puerto serie.
#   1. Desde la memoria USB por UEFI (OVMF), en el intérprete: INSTALAR
#      --lista (el disco, «con Windows», y lo libre) e INSTALAR --disco sata0
#      --modo libre --confirma INSTALAR. Las cuatro de Windows, octeto a
#      octeto, y sus entradas de la tabla (los GUID, dónde empiezan y
#      acaban, los atributos), iguales; las dos nuevas, dentro del hueco; en
#      la EFI de Windows, todo lo de antes igual (archivo a archivo) y solo
#      \EFI\HISPA64 de más; fsck.fat sin quejas; la entrada «Hispa-64» del
#      firmware, la primera del orden de arranque; lo libre de la EFI, mirado
#      antes de tocar nada.
#   2. Sin la memoria: el firmware arranca Hispa-64 (por su entrada; el
#      \EFI\BOOT\BOOTX64.EFI del disco es el Windows de mentira).
#   3. En el menú de GRUB, «Windows»: arranca el Windows de mentira
#      (chainloader de \EFI\Microsoft\Boot\bootmgfw.efi).
#   4. La EFI de Windows casi llena: INSTALAR no toca nada (el disco entero,
#      igual) y dice por qué.
# Con el núcleo y los programas de CARPETA (CARPETA/HISPA64.BIN, .SIM y
# CARPETA/prog; o NUCLEO_DE= y PROGS=). QEMU en su propio grupo (setsid) y
# parado con kill -- -GRUPO, nunca por nombre; siempre -display none.
# Acaba con «== WINDOWS: N bien, M mal ==».
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:-/tmp/hispa64-windows}
mkdir -p "$T"; T=$(cd "$T" && pwd)
NU=${NUCLEO_DE:-$T}
PR=${PROGS:-$T/prog}
W=$T/windows64; rm -rf "$W"; mkdir -p "$W"
# (QEMU 10.2 con KVM en el WSL: el latido, como pruebas.sh)
mkdir -p "$W/bin"; ln -sfn "$AQUI/qemu-latido.sh" "$W/bin/qemu-system-x86_64"; export PATH="$W/bin:$PATH"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hay() { serie "$1" | grep -q -- "$2"; }
espera() {   # SALIDA PATRÓN SEGUNDOS
  local i
  for i in $(seq 1 $(( $3 * 5 ))); do serie "$1" 2> /dev/null | grep -q -- "$2" && return 0; sleep 0.2; done
  return 1
}
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
GRUPOS=""
para_todo() { local g; for g in $GRUPOS; do kill -- -"$g" 2> /dev/null; done; }
trap para_todo EXIT
# QEMU en su grupo; espera a que acabe (con tope)
qemu() {   # SEGUNDOS opciones...
  local s=$1; shift
  setsid timeout "$s" qemu-system-x86_64 "$@" > /dev/null 2>&1 &
  Q=$!; GRUPOS="$GRUPOS $Q"
}
teclas() { python3 -I "$AQUI/programas/teclas.py" "$@" 2> /dev/null; }
apaga() { python3 -I "$AQUI/pantallazo.py" orden "$1" system_powerdown 2> /dev/null; }
parte() {   # IMAGEN NÚMERO: «primero último»
  sgdisk -i "$2" "$1" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}'
}
saca() { local a b; read -r a b <<< "$(parte "$1" "$2")"; dd if="$1" of="$3" bs=1M iflag=skip_bytes,count_bytes skip=$(( a * 512 )) count=$(( (b - a + 1) * 512 )) status=none; }
suma() { local a b; read -r a b <<< "$(parte "$1" "$2")"; dd if="$1" bs=1M iflag=skip_bytes,count_bytes skip=$(( a * 512 )) count=$(( (b - a + 1) * 512 )) status=none | sha256sum | cut -c1-64; }
entradas() { local n; for n in 1 2 3 4; do sgdisk -i $n "$1" 2> /dev/null; done | sha256sum | cut -c1-64; }

echo "== Hispa-64 0.17: INSTALAR junto a Windows (el hueco en medio, como en el Asus GL553V) =="
for h in sgdisk mkfs.fat mcopy mkntfs grub-mkimage fsck.fat; do
  command -v $h > /dev/null || { ko "falta $h en este equipo"; echo "== WINDOWS: $BIEN bien, $MAL mal =="; exit 1; }
done
[ -f "$NU/HISPA64.BIN" ] && [ -f "$NU/HISPA64.SIM" ] && [ -x "$PR/INSTALAR" ] || { ko "faltan el núcleo ($NU) o INSTALAR ($PR)"; echo "== WINDOWS: $BIEN bien, $MAL mal =="; exit 1; }

# ---- los programas, HISPA64.INS y la memoria USB (en el intérprete) ----
P=$W/prog; mkdir -p "$P"; cp "$PR"/* "$P/"; rm -f "$P/HISPA64.INS"
"$AQUI/programas/instalar/hazins.sh" "$NU" "$P/HISPA64.INS" > "$W/ins.txt" 2>&1
NUCLEO_DE=$NU PROGS_DE=$P "$AQUI/imagen.sh" "$W/u" prueba "ordenes sinpruebas sinred" > "$W/img.txt" 2>&1
EFI_N=$(tar xOf "$P/HISPA64.INS" GRUBX64.EFI 2> /dev/null | wc -c)
if [ -s "$W/u/hispa64.img" ] && [ "$EFI_N" -gt 0 ]; then
  ok "la memoria USB de prueba (UEFI, el intérprete) y HISPA64.INS (GRUBX64.EFI de $EFI_N octetos)"
else ko "no se hace la memoria USB: $(tail -2 "$W/img.txt" | paste -sd ' ')"; echo "== WINDOWS: $BIEN bien, $MAL mal =="; exit 1; fi

# ---- el disco de Windows de mentira ----
haz_windows() {   # IMAGEN [llena]: con «llena», la EFI de Windows casi sin sitio
  local I=$1 X=$W/x a b ult r
  rm -rf "$X"; mkdir -p "$X"; rm -f "$I"; truncate -s 28G "$I"
  printf 'serial --unit=0 --speed=115200\nterminal_output serial console\necho "WINDOWS DE MENTIRA: arranca Windows (no Hispa-64)"\nsleep 2\nhalt\n' > "$X/w.cfg"
  grub-mkimage -O x86_64-efi -o "$X/bootmgfw.efi" -c "$X/w.cfg" -p /EFI/Microsoft/Boot serial terminal echo sleep halt
  ult=$(( $(stat -c %s "$I") / 512 - 34 ))
  r=$(( (ult - 900 * 2048 + 1) / 2048 * 2048 ))
  sgdisk -n 1:2048:+100M -t 1:ef00 -c 1:"EFI system partition" -n 2:0:+16M -t 2:0c01 -c 2:"Microsoft reserved partition" \
         -n 3:0:+6G -t 3:0700 -c 3:"Basic data partition" -n 4:$r:$ult -t 4:2700 -A 4:set:0 "$I" > /dev/null
  for n in 1 3 4; do
    read -r a b <<< "$(parte "$I" $n)"
    rm -f "$X/p"; truncate -s $(( (b - a + 1) * 512 )) "$X/p"
    if [ $n = 1 ]; then
      mkfs.fat -F 32 -n SYSTEM "$X/p" > /dev/null
      mmd -i "$X/p" ::EFI ::EFI/Microsoft ::EFI/Microsoft/Boot ::EFI/Microsoft/Boot/es-ES ::EFI/BOOT ::EFI/ASUS
      mcopy -i "$X/p" "$X/bootmgfw.efi" ::EFI/Microsoft/Boot/bootmgfw.efi; mcopy -i "$X/p" "$X/bootmgfw.efi" ::EFI/BOOT/BOOTX64.EFI
      head -c 32768 /dev/urandom > "$X/BCD"; mcopy -i "$X/p" "$X/BCD" ::EFI/Microsoft/Boot/BCD
      head -c 70000 /dev/urandom > "$X/mui"; mcopy -i "$X/p" "$X/mui" ::EFI/Microsoft/Boot/es-ES/bootmgfw.efi.mui
      head -c $(( 30 * 1048576 )) /dev/urandom > "$X/asus"; mcopy -i "$X/p" "$X/asus" ::EFI/ASUS/RECOVERY.BIN
      if [ "${2:-}" = llena ]; then
        # (lo que quede, menos 512 KB: GRUB no cabe)
        local libre
        libre=$(( $(mdir -i "$X/p" :: 2> /dev/null | grep -o '[0-9 ]* bytes free' | tr -dc 0-9) - 524288 ))
        head -c "$libre" /dev/zero > "$X/relleno"; mcopy -i "$X/p" "$X/relleno" ::EFI/ASUS/RELLENO.BIN
      fi
    else
      mkntfs -F -Q -q -L "$( [ $n = 3 ] && echo Windows || echo Recuperacion )" "$X/p" > /dev/null 2>&1
      head -c 1048576 /dev/urandom | dd of="$X/p" bs=1M seek=100 conv=notrunc status=none
    fi
    dd if="$X/p" of="$I" bs=1M oflag=seek_bytes seek=$(( a * 512 )) conv=notrunc,sparse status=none
  done
  cp "$X/bootmgfw.efi" "$W/bootmgfw.efi"
  rm -rf "$X"
}
D=$W/asus.img; haz_windows "$D"
E_ANTES=$(entradas "$D"); S_ANTES="$(suma "$D" 2) $(suma "$D" 3) $(suma "$D" 4)"
read -r _ FIN3 <<< "$(parte "$D" 3)"; read -r INI4 _ <<< "$(parte "$D" 4)"
saca "$D" 1 "$W/esp-antes.part"; rm -rf "$W/esp-antes"; mkdir -p "$W/esp-antes"; mcopy -s -i "$W/esp-antes.part" ::EFI "$W/esp-antes/"
if [ "$(sgdisk -p "$D" | awk '/^ +[0-9]/ {print $1 ":" $6}' | paste -sd ' ')" = "1:EF00 2:0C01 3:0700 4:2700" ] && [ $(( (INI4 - FIN3) / 2048 )) -gt 20000 ]; then
  ok "el disco de mentira como el del Asus: EFI 100 MB (con el arranque de Windows y 30 MB del fabricante), reservada 16 MB, C: NTFS 6 GB, $(( (INI4 - FIN3) / 2048 / 1024 )) GB libres en medio y la de recuperación (NTFS, 900 MB) al final"
else ko "el disco de mentira no sale como debe: $(sgdisk -p "$D" | tail -5 | paste -sd '|')"; fi

# ---- 1. INSTALAR desde la memoria USB (UEFI), en el intérprete ----
cp $OVMF_V "$W/vars.fd"; cp --sparse=always "$W/u/hispa64.img" "$W/usb.img"
S1=$W/s1.txt; M=$W/m.sock; rm -f "$S1" "$M"
# shellcheck disable=SC2086
qemu 900 $KV -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$W/vars.fd" \
  -device qemu-xhci,id=xhci -drive file="$W/usb.img",format=raw,if=none,id=u0 -device usb-storage,bus=xhci.0,drive=u0,bootindex=0 \
  -drive file="$D",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
  -display none -serial file:"$S1" -monitor unix:"$M",server,nowait -no-reboot -nic none
if espera "$S1" "^/> " 240; then
  teclas --serie "$S1" "$M" 'INSTALAR --lista{intro}{indicador}INSTALAR --disco sata0 --modo libre --confirma INSTALAR{intro}{indicador}salir{intro}'
fi
wait "$Q"; c=$?
E_DESP=$(entradas "$D"); S_DESP="$(suma "$D" 2) $(suma "$D" 3) $(suma "$D" 4)"
saca "$D" 1 "$W/esp.part"; rm -rf "$W/esp"; mkdir -p "$W/esp"; mcopy -s -i "$W/esp.part" ::EFI "$W/esp/"
read -r I5 F5 <<< "$(parte "$D" 5 2> /dev/null)"; read -r I6 F6 <<< "$(parte "$D" 6 2> /dev/null)"
fsck.fat -n "$W/esp.part" > "$W/fsck.txt" 2>&1; fk=$?
n1=$(sgdisk -p "$D" 2> /dev/null | awk '/^ +[0-9]/ {print $1 ":" $6}' | paste -sd ' ')
if hay "$S1" "tabla GPT, libre: .*, con Windows$"; then
  ok "1. INSTALAR --lista ve el disco «con Windows» y lo libre: $(serie "$S1" | grep -m1 'libre: ' | sed 's/^ *//' | cut -c1-110)"
else ko "1. INSTALAR --lista no ve Windows: $(serie "$S1" | grep -iE 'sata0|libre|windows' | head -4 | cut -c1-100 | paste -sd '|')"; fi
if [ "$E_ANTES" = "$E_DESP" ] && [ "$S_ANTES" = "$S_DESP" ] && [ "$n1" = "1:EF00 2:0C01 3:0700 4:2700 5:0700 6:0700" ] \
   && [ -n "$I5" ] && [ "$I5" -gt "$FIN3" ] && [ "$F6" -lt "$INI4" ] && [ "$I6" -gt "$F5" ] \
   && hay "$S1" "^Instalar: sata0 abierto para instalar (solo lo libre: 4 particiones de antes, intactas)$" \
   && hay "$S1" "^INSTALAR: instalado en sata0: sistema /sata0p5, casa /sata0p6"; then
  ok "1. INSTALAR en el hueco de en medio: la reservada, C: y la de recuperación, octeto a octeto, y las cuatro entradas de la tabla (GUID, inicio, fin, atributos), iguales; las nuevas ($n1) entre C: y la de recuperación"
else ko "1. INSTALAR junto a Windows no hace lo que debe (código $c; $n1; entradas $( [ "$E_ANTES" = "$E_DESP" ] && echo iguales || echo CAMBIADAS); Windows $( [ "$S_ANTES" = "$S_DESP" ] && echo igual || echo CAMBIADO); p5 $I5-$F5 p6 $I6-$F6, hueco $FIN3-$INI4): $(serie "$S1" | grep -E '^INSTALAR: (MAL|instalado|la partición EFI)|^Instalar' | tail -4 | paste -sd '|')"; fi
dif=$(diff -r "$W/esp-antes/EFI" "$W/esp/EFI" 2>&1 | grep -v '^Only in .*/esp/EFI: HISPA64$')
if [ -z "$dif" ] && [ $fk = 0 ] && [ -s "$W/esp/EFI/HISPA64/GRUBX64.EFI" ] && [ -s "$W/esp/EFI/HISPA64/grub.cfg" ] \
   && cmp -s "$W/esp/EFI/Microsoft/Boot/bootmgfw.efi" "$W/bootmgfw.efi" && cmp -s "$W/esp/EFI/BOOT/BOOTX64.EFI" "$W/bootmgfw.efi" \
   && hay "$S1" "^INSTALAR: la partición EFI de antes (/sata0p1): .* libres; GRUB necesita "; then
  ok "1. la EFI de Windows: todo lo de antes igual, archivo a archivo (\\EFI\\Microsoft, \\EFI\\BOOT, \\EFI\\ASUS), y solo \\EFI\\HISPA64 de más; fsck.fat sin quejas; lo libre, mirado antes: «$(serie "$S1" | grep -o 'la partición EFI de antes.*' | head -1)»"
else ko "1. la EFI de Windows ha cambiado o no tiene lo de Hispa-64 (fsck $fk): $(echo "$dif" | head -3 | paste -sd '|'); $(tail -3 "$W/fsck.txt" | paste -sd '|')"; fi
if hay "$S1" "^INSTALAR: la entrada de UEFI: Boot[0-9A-F]* («Hispa-64»), la primera de las [0-9]* del orden de arranque$"; then
  ok "1. la entrada del firmware: «$(serie "$S1" | grep -o 'la entrada de UEFI: .*' | head -1)»"
else ko "1. sin la entrada del firmware: $(serie "$S1" | grep -E 'entrada de UEFI' | head -2 | paste -sd '|')"; fi

# lo de este equipo (local.cfg en la partición del sistema)
pon_local() {   # IMAGEN NÚMERO TEXTO
  local a b
  read -r a b <<< "$(parte "$1" "$2")"
  printf '%b' "$3" > "$W/local.cfg"
  mcopy -o -i "$1@@$(( a * 512 ))" "$W/local.cfg" ::boot/grub/local.cfg
}
arranca() {   # SALIDA ESPERA TECLAS: el disco instalado, sin la memoria, con las variables de la instalación
  local s=$1 e=$2 x=$3
  rm -f "$s" "$W/ma.sock"
  # shellcheck disable=SC2086
  qemu 400 $KV -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$W/vars.fd" \
    -drive file="$D",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 -display none -serial file:"$s" -monitor unix:"$W/ma.sock",server,nowait -no-reboot -nic none
  if espera "$s" "$e" 240 && [ -n "$x" ]; then teclas --serie "$s" "$W/ma.sock" "$x"; fi
  wait "$Q"
}

# ---- 2. sin la memoria: el firmware arranca Hispa-64 ----
pon_local "$D" 5 'set timeout=0\nset default=1\nset local_args="sinpruebas sincasa prueba=gp"\n'
arranca "$W/s2.txt" "^/> " 'salir{intro}'; c=$?
if [ $c = 0 ] && hay "$W/s2.txt" "^Sistema: instalado en sata0p5 (/sistema), la copia A$" && hay "$W/s2.txt" "^Casa: /casa es sata0p6 " && ! hay "$W/s2.txt" "WINDOWS DE MENTIRA"; then
  ok "2. sin la memoria, el firmware arranca Hispa-64 por su entrada (el \\EFI\\BOOT\\BOOTX64.EFI del disco es el Windows de mentira): «$(serie "$W/s2.txt" | grep '^Sistema: instalado' | cut -c10-)»"
else ko "2. sin la memoria no arranca Hispa-64 (código $c): $(serie "$W/s2.txt" | grep -E '^Sistema|^Casa|WINDOWS|error|parado' | head -4 | paste -sd '|')"; fi

# ---- 3. «Windows» en el menú de GRUB ----
pon_local "$D" 5 'set timeout=0\nset default="Windows"\n'
arranca "$W/s3.txt" "WINDOWS DE MENTIRA" ""; c=$?
a=$(parte "$D" 5 | cut -d' ' -f1); mtype -i "$D@@$(( a * 512 ))" ::boot/grub/grub.cfg > "$W/grub.cfg" 2> /dev/null
if hay "$W/s3.txt" "WINDOWS DE MENTIRA: arranca Windows" && ! hay "$W/s3.txt" "^Sistema: instalado" \
   && grep -q '^menuentry "Windows" --unrestricted {$' "$W/grub.cfg" && grep -q 'chainloader /EFI/Microsoft/Boot/bootmgfw.efi' "$W/grub.cfg"; then
  ok "3. «Windows» en el menú de GRUB arranca el Windows de mentira (chainloader de \\EFI\\Microsoft\\Boot\\bootmgfw.efi)"
else ko "3. «Windows» del menú no arranca Windows (código $c): $(serie "$W/s3.txt" | tail -3 | paste -sd '|')"; fi
pon_local "$D" 5 ''

# ---- 4. la EFI de Windows casi llena: no se toca nada ----
D4=$W/llena.img; haz_windows "$D4" llena
A4=$( { dd if="$D4" bs=1M count=200 status=none; dd if="$D4" bs=512 skip=$(( $(stat -c %s "$D4") / 512 - 34 )) status=none; } | sha256sum | cut -c1-64)
MODS=$NU/HISPA64.SIM; for f in "$P"/*; do MODS="$MODS,$f"; done
S4=$W/s4.txt; rm -f "$S4" "$W/m4.sock"
# shellcheck disable=SC2086
qemu 400 $KV -kernel "$NU/HISPA64.BIN" -initrd "$MODS" -append "apagar sinpruebas ordenes sinred" -display none -serial file:"$S4" \
  -monitor unix:"$W/m4.sock",server,nowait -no-reboot -nic none -m 1024 -machine q35 -smp 2 -drive file="$D4",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.0
if espera "$S4" "^/> " 120; then
  teclas --serie "$S4" "$W/m4.sock" 'INSTALAR --disco sata0 --modo libre --confirma INSTALAR{intro}{indicador}salir{intro}'
fi
wait "$Q"
B4=$( { dd if="$D4" bs=1M count=200 status=none; dd if="$D4" bs=512 skip=$(( $(stat -c %s "$D4") / 512 - 34 )) status=none; } | sha256sum | cut -c1-64)
if [ "$A4" = "$B4" ] && hay "$S4" "^INSTALAR: MAL: la partición EFI que ya hay (la de Windows, /sata0p1) tiene .* libres y GRUB necesita .*: no se ha tocado nada$" \
   && ! hay "$S4" "^INSTALAR: la tabla, escrita"; then
  ok "4. con la EFI de Windows casi llena, INSTALAR no toca nada (la tabla y la EFI, iguales): «$(serie "$S4" | grep -o 'MAL: la partición EFI que ya hay.*' | head -1 | cut -c6-)»"
else ko "4. con la EFI llena: $( [ "$A4" = "$B4" ] && echo 'el disco, igual' || echo 'EL DISCO HA CAMBIADO'); $(serie "$S4" | grep -E '^INSTALAR' | tail -3 | paste -sd '|')"; fi
rm -f "$D4"
echo "== WINDOWS: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
