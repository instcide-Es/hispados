#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/firma/pruebas13.sh - Hispa-64, etapa 13 (docs/64/HISPA-64.md,
# sección 32): las pruebas de Secure Boot sin shim. Las lee pruebas.sh al
# final (con «.»: su $T, ok, ko, serie, manda_teclas y los programas de
# $T/prog) y también van solas:
#   firma/pruebas13.sh CARPETA_DE_TRABAJO [PROGRAMAS]
# (PROGRAMAS: una carpeta con los programas de la unidad ya hechos, como
# PROGS_DE de imagen.sh; si no se dice, $T/prog, o se hacen con hazlos.sh).
#   - hazclave.sh: la clave (la db, la de prueba «snakeoil» de OVMF, cuya
#     privada trae Ubuntu; la PK y la KEK, nuevas): db.cer, db.esl, las .auth
#     (la firma PKCS#7 de cada una, comprobada con openssl), la clave GPG; no
#     la deja hacer dentro del repositorio;
#   - imagen.sh con FIRMA=: BOOTX64.EFI y el GRUBX64.EFI de HISPA64.INS,
#     firmados con la db (sbverify); una .sig buena por archivo; ninguna
#     clave privada en la imagen;
#   - con Secure Boot (OVMF secboot, con la snakeoil en la db): arranca hasta
#     el intérprete (GRUB en «lockdown», check_signatures=enforce); con un
#     octeto del núcleo cambiado, GRUB no lo carga («bad signature»); con el
#     grub.cfg cambiado, no lo lee y la consola de GRUB pide usuario (está
#     cerrada); el GRUB sin firmar (el de siempre) y uno firmado con otra
#     clave, el firmware no los arranca («Access Denied»), y tampoco el
#     firmado con las claves de Microsoft solas (OVMF_VARS ms: hay que
#     inscribir la db);
#   - sin Secure Boot (el OVMF de siempre), la imagen firmada arranca igual;
#   - [h64-grub214] y con el firmware de Secure Boot sin claves (apagado,
#     pero con la memoria protegida: el «#PF» del «boot» de GRUB 2.14,
#     sección 71), también; relocator.mod, arreglado por grubmods.py;
#   - INSTALAR desde la imagen firmada en un NVMe vacío: las .sig, el GRUB
#     firmado, firmado.cfg, efi.cfg, modulos-firmado.cfg, id.env y el
#     grubenv de la EFI; lo instalado arranca con Secure Boot (con el
#     local.env firmado con la clave del usuario; [SB-2] HOLA firmado,
#     puesto encima de ADMIN: el núcleo no lo deja entrar en la unidad), y
#     con el núcleo de la copia A cambiado, no.
# Como mucho una máquina de QEMU a la vez.
if ! declare -f ok > /dev/null; then
  # (sola)
  AQUI=$(cd "$(dirname "$0")/.." && pwd)
  C=$(dirname "$AQUI")
  T=${1:-/tmp/hispa64-pruebas13}
  mkdir -p "$T"
  BIEN=0; MAL=0
  ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
  ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
  serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
  manda_teclas() { python3 -I "$AQUI/programas/teclas.py" "$@"; }
  OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
  OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
  DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
  P13=${2:-}
  SOLA13=1
  # [h64-grub214] el latido, como en pruebas.sh (qemu-latido.sh, delante en el
  # PATH): con QEMU 10.2 y KVM en el WSL del PC de Albinyana, sin él el
  # firmware no ve a veces el NVMe («No bootable option or device was found»,
  # más de la mitad de las veces) y lo instalado «no arrancaba»
  mkdir -p "$T/bin"; ln -sfn "$AQUI/qemu-latido.sh" "$T/bin/qemu-system-x86_64"; export PATH="$T/bin:$PATH"
  echo "== Hispa-64, etapa 13: Secure Boot =="
fi
E13=$T/e13; rm -rf "$E13"; mkdir -p "$E13"
FD13=$AQUI/firma
SB_C=/usr/share/OVMF/OVMF_CODE_4M.secboot.fd
SB_V=/usr/share/OVMF/OVMF_VARS_4M.snakeoil.fd
SB_MS=/usr/share/OVMF/OVMF_VARS_4M.ms.fd
SNAKE_K=/usr/share/ovmf/PkKek-1-snakeoil.key
SNAKE_C=/usr/share/ovmf/PkKek-1-snakeoil.pem
KV13=""; [ -w /dev/kvm ] && KV13="-enable-kvm -cpu host"
s13() { serie "$1" | sed 's/\x1b\[[0-9;=?]*[A-Za-z]//g'; }
hay13() { s13 "$1" | grep -q -- "$2"; }
espera13() {   # SALIDA PATRÓN SEGUNDOS
  local i
  for i in $(seq 1 $(( $3 * 5 ))); do s13 "$1" 2> /dev/null | grep -q -- "$2" && return 0; sleep 0.2; done
  return 1
}
# arranca: SALIDA DISCO CÓDIGO_OVMF VARIABLES ESPERA TECLAS SEGUNDOS [opciones de QEMU]
# (con Secure Boot: q35 con SMM y el pflash seguro; al ver ESPERA, las teclas;
# sin ESPERA, hasta que acabe o pasen los SEGUNDOS)
arr13() {
  local s=$1 d=$2 code=$3 vars=$4 e=$5 x=$6 seg=$7 q
  shift 7
  rm -f "$s" "$E13/mon.sock"
  cp "$vars" "$E13/vars.fd"
  # shellcheck disable=SC2086
  timeout "$seg" qemu-system-x86_64 $KV13 -machine q35,smm=on -global driver=cfi.pflash01,property=secure,value=on -m 512 -smp 2 \
    -drive if=pflash,format=raw,readonly=on,file="$code" -drive if=pflash,format=raw,file="$E13/vars.fd" $d \
    -display none -serial file:"$s" -monitor unix:"$E13/mon.sock",server,nowait -no-reboot -nic none "$@" > /dev/null 2>&1 &
  q=$!
  if [ -n "$e" ] && espera13 "$s" "$e" "$seg" && [ -n "$x" ]; then
    manda_teclas --serie "$s" "$E13/mon.sock" "$x"
  fi
  wait $q
}
falta13=""
for o in sbsign sbverify gpg openssl grub-mkimage mcopy sgdisk git; do command -v $o > /dev/null || falta13="$falta13 $o"; done
for f in "$SB_C" "$SB_V" "$SB_MS" "$SNAKE_K" "$SNAKE_C" "$OVMF_C"; do [ -f "$f" ] || falta13="$falta13 $f"; done
if [ -n "$falta13" ]; then
  echo "  (sin$falta13: no se prueba Secure Boot)"
else
# ---- 1. la clave ----
# (la privada de la snakeoil, que Ubuntu trae cifrada con «snakeoil»: solo
# en la carpeta de trabajo, y se borra al acabar)
openssl pkey -in "$SNAKE_K" -passin pass:snakeoil -out "$E13/snakeoil.key" 2> /dev/null
K13=$E13/clave
"$FD13/hazclave.sh" "$K13" --todo --nombre "Hispa-64 prueba" --db-de "$E13/snakeoil.key" "$SNAKE_C" > "$E13/clave.txt" 2>&1; c=$?
# (dentro de un repositorio, no: en uno de usar y tirar, no en el de las
# fuentes, que puede ser una copia sin .git; así salía «(0, 0)» en el E14 y
# quedaba una clave en firma/no-clave)
R13=$E13/repo; rm -rf "$R13"; mkdir -p "$R13"; git -C "$R13" init -q > /dev/null 2>&1
"$FD13/hazclave.sh" "$R13/no-clave" > "$E13/repo.txt" 2>&1; cr=$?
if [ $c = 0 ] && [ $cr != 0 ] && [ ! -e "$R13/no-clave" ] && grep -q 'dentro de un repositorio' "$E13/repo.txt" \
   && [ -s "$K13/db.cer" ] && [ -s "$K13/grub.pub" ] && [ "$(stat -c %a "$K13/db.key")" = 600 ] \
   && python3 -I "$FD13/efivar.py" mira "$K13/db.esl" | grep -q -E 'CN ?= ?SnakeOil' \
   && python3 -I "$FD13/efivar.py" comprueba "$K13/db.auth" db "$K13/KEK.crt" > /dev/null \
   && python3 -I "$FD13/efivar.py" comprueba "$K13/db-anade.auth" db "$K13/KEK.crt" | grep -q 'para añadir' \
   && python3 -I "$FD13/efivar.py" comprueba "$K13/KEK.auth" KEK "$K13/PK.crt" > /dev/null \
   && python3 -I "$FD13/efivar.py" comprueba "$K13/PK.auth" PK "$K13/PK.crt" > /dev/null \
   && python3 -I "$FD13/efivar.py" comprueba "$K13/noPK.auth" PK "$K13/PK.crt" > /dev/null \
   && ! python3 -I "$FD13/efivar.py" comprueba "$K13/db.auth" db "$K13/PK.crt" > /dev/null 2>&1; then
  ok "[etapa 13] hazclave.sh: la clave (la db, la snakeoil de prueba; la PK y la KEK, nuevas): db.cer, db.esl, PK.auth, KEK.auth, db.auth, db-anade.auth y noPK.auth (sus firmas PKCS#7, bien con openssl; la de db, con la KEK y no con la PK), la clave GPG de GRUB; dentro del repositorio, no"
else ko "[etapa 13] hazclave.sh no hace la clave como debe ($c, $cr): $(tail -2 "$E13/clave.txt" | paste -sd ' ')"; fi
# ---- 2. la imagen firmada ----
if [ -z "${P13:-}" ]; then
  if [ -d "$T/prog" ] && [ -x "$T/prog/INSTALAR" ]; then P13=$T/prog
  else P13=$E13/prog; "$AQUI/programas/hazlos.sh" "$P13" > "$E13/hazlos.txt" 2>&1; fi
fi
# (sin los .sig ni FIRMAS.TAR de otra vez)
P13B=$E13/prog13; mkdir -p "$P13B"
for f in "$P13"/*; do
  case "$f" in *.sig|*/FIRMAS.TAR) continue ;; esac
  cp -l "$f" "$P13B/" 2> /dev/null || cp "$f" "$P13B/"
done
SB13=$E13/sb
FIRMA=$K13 PROGS_DE=$P13B "$AQUI/imagen.sh" "$SB13" prueba "apagar sinpruebas sinred ordenes" > "$E13/img.txt" 2>&1 || ko "[etapa 13] imagen.sh con FIRMA= no hace la imagen: $(tail -2 "$E13/img.txt" | paste -sd ' ')"
I13=$SB13/hispa64.img
n13=$(ls "$SB13/prog" | grep -vc '\.sig$'); ns13=$(ls "$SB13/prog" | grep -c '\.sig$')
mdir -/ -b -i "$I13@@1M" :: > "$E13/esp.txt" 2> /dev/null
tar xOf "$SB13/prog/HISPA64.INS" GRUBX64.EFI > "$E13/GRUBX64.EFI" 2> /dev/null
# [0.14] ¿una clave privada de verdad en la imagen? (el texto «PRIVATE KEY» a
# secas no: SSH y SSHD lo llevan, para leer y escribir las llaves de OpenSSH;
# una clave es la cabecera de PEM y detrás, en otra línea, su base64)
tiene_clave13() {
  python3 -I -c 'import re, sys; sys.exit(0 if re.search(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----\r?\n[A-Za-z0-9+/=]{40,}", open(sys.argv[1], "rb").read()) else 1)' "$1"
}
# shellcheck disable=SC2046
if [ -f "$I13" ] && sbverify --cert "$K13/db.crt" "$SB13/BOOTX64.EFI" > /dev/null 2>&1 && sbverify --cert "$K13/db.crt" "$E13/GRUBX64.EFI" > /dev/null 2>&1 \
   && mtype -i "$I13@@1M" ::EFI/BOOT/BOOTX64.EFI | cmp -s - "$SB13/BOOTX64.EFI" \
   && [ "$n13" = "$ns13" ] && python3 -I "$AQUI/paquete.py" --saca "$SB13/prog/HISPA64.PAQ" FIRMAS.TAR > "$E13/FIRMAS.TAR" && tar tf "$E13/FIRMAS.TAR" | grep -q '^sig/HISPA64.BIN.sig$' \
   && "$FD13/firma.sh" "$K13" comprueba $(ls "$SB13/prog" | grep -v '\.sig$' | sed "s|^|$SB13/prog/|") "$SB13/HISPA64.BIN" "$SB13/HISPA64.SIM" "$SB13/grub.cfg" "$SB13/modulos-firmado.cfg" 2> "$E13/comp.txt" \
   && grep -q '^::/boot/grub/grub.cfg.sig$' "$E13/esp.txt" && grep -q '^::/boot/HISPA64.BIN.sig$' "$E13/esp.txt" \
   && [ "$(grep -c '^::/boot/prog/.*\.sig$' "$E13/esp.txt")" = "$ns13" ] \
   && ! grep -qiE '\.key$|secring|private-keys|pubring' "$E13/esp.txt" && ! tiene_clave13 "$I13" \
   && grep -q -- '--unrestricted {$' "$SB13/grub.cfg"; then
  ok "[etapa 13] imagen.sh con FIRMA=: BOOTX64.EFI y el GRUBX64.EFI de HISPA64.INS, firmados con la db (sbverify); $ns13 .sig de $n13 programas, el núcleo, HISPA64.SIM y grub.cfg, todas buenas (gpg); FIRMAS.TAR en la unidad (en HISPA64.PAQ); ninguna clave privada en la imagen"
else ko "[etapa 13] la imagen firmada no es como debe ($n13 programas, $ns13 .sig): $(head -3 "$E13/comp.txt" | paste -sd ' ')"; fi
DI13="-drive file=$E13/d.img,format=raw,if=virtio"
# ---- 3. con Secure Boot, hasta el intérprete ----
cp "$I13" "$E13/d.img"
arr13 "$E13/sb1.txt" "$DI13" "$SB_C" "$SB_V" "^/> " 'salir{intro}' 240 $DBG; c=$?
if [ $c = 85 ] && hay13 "$E13/sb1.txt" "^GRUB: con Secure Boot (lockdown), check_signatures=enforce" && hay13 "$E13/sb1.txt" "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" \
   && hay13 "$E13/sb1.txt" "^ORDENES, el intérprete de órdenes de Hispa-64" && ! hay13 "$E13/sb1.txt" "bad signature"; then
  ok "[etapa 13] con Secure Boot (OVMF secboot, la db con la clave de prueba), la imagen firmada arranca hasta el intérprete: GRUB en «lockdown» con check_signatures=enforce, multiboot2 y los $n13 módulos, todos con su firma"
else ko "[etapa 13] con Secure Boot, la imagen firmada no llega al intérprete (código $c): $(s13 "$E13/sb1.txt" | grep -aE 'error|GRUB|Access|Cargador|parado' | head -4 | paste -sd '|')"; fi
# ---- 4. un octeto cambiado: el núcleo y grub.cfg ----
cp "$I13" "$E13/d.img"
mtype -i "$E13/d.img@@1M" ::boot/HISPA64.BIN > "$E13/n.bin"
printf '\x5a' | dd of="$E13/n.bin" bs=1 seek=4096 conv=notrunc status=none
mcopy -o -i "$E13/d.img@@1M" "$E13/n.bin" ::boot/HISPA64.BIN
arr13 "$E13/sb2.txt" "$DI13" "$SB_C" "$SB_V" "" "" 45 $DBG; c=$?
cp "$I13" "$E13/d.img"
mtype -i "$E13/d.img@@1M" ::boot/grub/grub.cfg > "$E13/g.cfg"; echo "set timeout=9" >> "$E13/g.cfg"
mcopy -o -i "$E13/d.img@@1M" "$E13/g.cfg" ::boot/grub/grub.cfg
arr13 "$E13/sb3.txt" "$DI13" "$SB_C" "$SB_V" "" "" 45 $DBG; c2=$?
if [ $c != 85 ] && hay13 "$E13/sb2.txt" "error: bad signature" && ! hay13 "$E13/sb2.txt" "Hispa-64 0.16.4 ─ Copyright" \
   && [ $c2 != 85 ] && hay13 "$E13/sb3.txt" "Enter username:" && ! hay13 "$E13/sb3.txt" "Hispa-64 0.16.4 ─ Copyright" && ! hay13 "$E13/sb3.txt" "^GRUB: con Secure Boot"; then
  ok "[etapa 13] con Secure Boot, un octeto del núcleo cambiado: GRUB no lo carga («bad signature»); con el grub.cfg cambiado, no lo lee y su consola pide usuario (cerrada: superusers sin contraseña)"
else ko "[etapa 13] lo cambiado no se rechaza como debe (códigos $c y $c2): $(s13 "$E13/sb2.txt" | grep -aE 'error|Copyright' | head -2 | paste -sd '|') || $(s13 "$E13/sb3.txt" | grep -aE 'error|Enter|Copyright' | head -2 | paste -sd '|')"; fi
# ---- 5. el GRUB sin firmar, el firmado con otra clave, y sin la db propia ----
grub-mkimage -O x86_64-efi -o "$E13/sinfirma.efi" -p /boot/grub normal configfile part_gpt fat multiboot2 efi_gop serial terminal echo
cp "$I13" "$E13/d.img"; mcopy -o -i "$E13/d.img@@1M" "$E13/sinfirma.efi" ::EFI/BOOT/BOOTX64.EFI
arr13 "$E13/sb4.txt" "$DI13" "$SB_C" "$SB_V" "" "" 30 $DBG; c=$?
sbsign --key "$K13/KEK.key" --cert "$K13/KEK.crt" --output "$E13/otra.efi" "$E13/sinfirma.efi" > /dev/null 2>&1
cp "$I13" "$E13/d.img"; mcopy -o -i "$E13/d.img@@1M" "$E13/otra.efi" ::EFI/BOOT/BOOTX64.EFI
arr13 "$E13/sb5.txt" "$DI13" "$SB_C" "$SB_V" "" "" 30 $DBG; c2=$?
cp "$I13" "$E13/d.img"
arr13 "$E13/sb6.txt" "$DI13" "$SB_C" "$SB_MS" "" "" 30 $DBG; c3=$?
if [ $c != 85 ] && [ $c2 != 85 ] && [ $c3 != 85 ] && hay13 "$E13/sb4.txt" "Access Denied" && hay13 "$E13/sb5.txt" "Access Denied" && hay13 "$E13/sb6.txt" "Access Denied" \
   && ! hay13 "$E13/sb6.txt" "Hispa-64 0.16.4 ─ Copyright"; then
  ok "[etapa 13] con Secure Boot, el firmware no arranca el GRUB sin firmar (el de siempre) ni uno firmado con otra clave («Access Denied»); y con las claves de Microsoft solas (OVMF_VARS ms), tampoco el firmado: hay que inscribir la db propia"
else ko "[etapa 13] el firmware arranca lo que no debe (códigos $c, $c2 y $c3): $(s13 "$E13/sb4.txt" | grep -a BdsDxe | tail -1) || $(s13 "$E13/sb6.txt" | grep -a BdsDxe | tail -1)"; fi
# ---- 6. sin Secure Boot, igual ----
cp "$I13" "$E13/d.img"
arr13 "$E13/sb7.txt" "$DI13" "$OVMF_C" "$OVMF_V" "^/> " 'salir{intro}' 240 $DBG; c=$?
if [ $c = 85 ] && hay13 "$E13/sb7.txt" "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" && ! hay13 "$E13/sb7.txt" "^GRUB: con Secure Boot" \
   && hay13 "$E13/sb7.txt" "^ORDENES, el intérprete de órdenes de Hispa-64"; then
  ok "[etapa 13] sin Secure Boot (el OVMF de siempre), la imagen firmada arranca igual hasta el intérprete (GRUB comprueba las firmas también)"
else ko "[etapa 13] sin Secure Boot, la imagen firmada no arranca (código $c): $(s13 "$E13/sb7.txt" | grep -aE 'error|Cargador|parado' | head -3 | paste -sd '|')"; fi
# ---- 6 b. [h64-grub214] el firmware de Secure Boot sin claves (apagado) ----
# (sección 71: el OVMF «secboot» tiene EFI_MEMORY_ATTRIBUTE_PROTOCOL también
# con Secure Boot apagado, y el GRUB 2.14 de Ubuntu deja con él el código de
# sus módulos de solo leer; relocator.mod escribe en el suyo al hacer «boot»:
# «X64 Exception Type 0E» antes de entrar en el núcleo. grubmods.py lo
# arregla en la copia con la que se hace el GRUB; con GRUB 2.12 no pasaba)
python3 -I "$AQUI/grubmods.py" "$E13/gmods" > "$E13/gmods.txt" 2>&1; cg=$?
python3 -I "$AQUI/grubmods.py" --mira "$E13/gmods/relocator.mod" >> "$E13/gmods.txt" 2>&1; cg2=$?
cp "$I13" "$E13/d.img"
arr13 "$E13/sb8.txt" "$DI13" "$SB_C" "$OVMF_V" "^/> " 'salir{intro}' 240 $DBG; c=$?
if [ $cg = 0 ] && [ $cg2 = 0 ] && [ "$(cmp -l /usr/lib/grub/x86_64-efi/relocator.mod "$E13/gmods/relocator.mod" 2> /dev/null | wc -l)" -le 1 ] \
   && [ $c = 85 ] && ! hay13 "$E13/sb8.txt" "X64 Exception" && ! hay13 "$E13/sb8.txt" "^GRUB: con Secure Boot" \
   && hay13 "$E13/sb8.txt" "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" \
   && hay13 "$E13/sb8.txt" "^ORDENES, el intérprete de órdenes de Hispa-64"; then
  ok "[h64-grub214] con el firmware de Secure Boot sin claves (OVMF secboot, apagado: protege la memoria igual), la imagen arranca hasta el intérprete, sin «X64 Exception» en el «boot» de GRUB: relocator.mod va con su código de escritura (grubmods.py; lo demás, octeto a octeto el del sistema)"
else ko "[h64-grub214] con el firmware de Secure Boot sin claves, la imagen no arranca (códigos $cg, $cg2 y $c): $(s13 "$E13/sb8.txt" | grep -aE 'X64 Exception|^RIP|error|Cargador|parado' | head -3 | cut -c1-90 | paste -sd '|') $(tail -1 "$E13/gmods.txt")"; fi
rm -rf "$E13/gmods"
# ---- 7. INSTALAR desde la imagen firmada, y lo instalado con Secure Boot ----
D13=$E13/vacio.img; rm -f "$D13"; truncate -s 4G "$D13"
NV13="-drive file=$D13,if=none,id=n0,format=raw -device nvme,drive=n0,serial=hispa13,addr=0x6"
M13=$SB13/HISPA64.SIM
for f in "$SB13"/prog/*; do case "$f" in *.sig) ;; *) M13="$M13,$f" ;; esac; done
rm -f "$E13/i1.txt" "$E13/mon.sock"
# shellcheck disable=SC2086
timeout 400 qemu-system-x86_64 $KV13 -kernel "$SB13/HISPA64.BIN" -initrd "$M13" -append "apagar sinpruebas ordenes sinred" -display none -serial file:"$E13/i1.txt" \
  -monitor unix:"$E13/mon.sock",server,nowait $DBG -no-reboot -nic none -m 1024 -machine q35 -smp 2 $NV13 > /dev/null 2>&1 &
q13=$!
espera13 "$E13/i1.txt" "^/> " 120 && manda_teclas --serie "$E13/i1.txt" "$E13/mon.sock" 'INSTALAR --disco nvme0 --modo todo --confirma BORRAR --usuario Ana{intro}{indicador}salir{intro}'
wait $q13; c=$?
parte13() {   # IMAGEN NÚMERO: el primer sector
  sgdisk -i "$2" "$1" 2> /dev/null | awk '/First sector/ {print $3}'
}
e13=$(( $(parte13 "$D13" 2) * 512 )); s13o=$(( $(parte13 "$D13" 3) * 512 ))
mdir -/ -b -i "$D13@@$s13o" :: > "$E13/sis.txt" 2> /dev/null
mtype -i "$D13@@$e13" ::EFI/HISPA64/GRUBX64.EFI > "$E13/g64.efi" 2> /dev/null
na13=$(grep -c '^::/boot/A/prog/.' "$E13/sis.txt"); nsa13=$(grep -c '^::/boot/A/prog/.*\.sig$' "$E13/sis.txt")
if [ $c = 85 ] && hay13 "$E13/i1.txt" "^INSTALAR: con Secure Boot: las firmas" && hay13 "$E13/i1.txt" "^INSTALAR: instalado en nvme0: " \
   && sbverify --cert "$K13/db.crt" "$E13/g64.efi" > /dev/null 2>&1 && mtype -i "$D13@@$e13" ::EFI/BOOT/BOOTX64.EFI | cmp -s - "$E13/g64.efi" \
   && mtype -i "$D13@@$e13" ::EFI/HISPA64/grub.cfg | cmp -s - "$FD13/efi.cfg" && mtype -i "$D13@@$e13" ::EFI/HISPA64/grubenv | grep -qE '^serie=[0-9A-F]{4}-[0-9A-F]{4}$' \
   && mdir -i "$D13@@$e13" ::EFI/HISPA64/grub.cfg.sig > /dev/null 2>&1 \
   && mtype -i "$D13@@$s13o" ::boot/grub/firmado.cfg | cmp -s - "$FD13/firmado.cfg" && grep -q '^::/boot/grub/firmado.cfg.sig$' "$E13/sis.txt" \
   && mtype -i "$D13@@$s13o" ::boot/grub/id.env | grep -qE '^id=[0-9A-F]{16}$' && grep -q '^::/boot/A/HISPA64.BIN.sig$' "$E13/sis.txt" \
   && grep -q '^::/boot/A/HISPA64.SIM.sig$' "$E13/sis.txt" && grep -q '^::/boot/A/modulos-firmado.cfg.sig$' "$E13/sis.txt" \
   && [ "$nsa13" -gt 10 ] && [ $(( na13 - nsa13 )) = "$nsa13" ] && ! grep -q 'FIRMAS.TAR' "$E13/sis.txt"; then
  ok "[etapa 13] INSTALAR desde la imagen firmada (en un NVMe vacío): el GRUB firmado en \\EFI\\HISPA64 y \\EFI\\BOOT (sbverify), efi.cfg y el grubenv con el número de serie, firmado.cfg, id.env, el núcleo, HISPA64.SIM y $nsa13 programas en /boot/A, cada uno con su .sig, y modulos-firmado.cfg"
else ko "[etapa 13] INSTALAR desde la imagen firmada no deja lo que debe (código $c; $na13 en prog, $nsa13 .sig): $(s13 "$E13/i1.txt" | grep -aE '^INSTALAR: (MAL|con Secure|instalado)|parado' | tail -3 | paste -sd '|')"; fi
# lo de este equipo (local.env, un bloque de entorno firmado con la clave del
# usuario: [0.13.0, SB-2] solo local_args, local_timeout y local_default, y
# mirados): el intérprete, sin esperar, sin las pruebas
rm -f "$E13/local.env"; grub-editenv "$E13/local.env" create
grub-editenv "$E13/local.env" set local_timeout=0 local_default=1 local_args="sinpruebas sinred"
"$FD13/firma.sh" "$K13" sig "$E13/local.env"
mcopy -o -i "$D13@@$s13o" "$E13/local.env" ::boot/grub/local.env
mcopy -o -i "$D13@@$s13o" "$E13/local.env.sig" ::boot/grub/local.env.sig
# [0.13.0, SB-2] y un programa firmado puesto con el nombre de otro: HOLA
# (con su .sig, buena) encima de ADMIN. GRUB lo carga (la firma vale); el
# núcleo no lo deja entrar en la unidad (no es el ADMIN de su lista)
mtype -i "$D13@@$s13o" ::boot/A/prog/HOLA > "$E13/hola.bin"; mtype -i "$D13@@$s13o" ::boot/A/prog/HOLA.sig > "$E13/hola.sig"
mcopy -o -i "$D13@@$s13o" "$E13/hola.bin" ::boot/A/prog/ADMIN; mcopy -o -i "$D13@@$s13o" "$E13/hola.sig" ::boot/A/prog/ADMIN.sig
arr13 "$E13/a1.txt" "$NV13" "$SB_C" "$SB_V" "^/> " 'salir{intro}' 300; c=$?
# ---- 7 b. [SB-1] el sistema en OTRO disco que el del arranque: no se arranca ----
# (0.16.3) Dos NVMe con lo mismo instalado; en el del arranque (bootindex=0)
# el FAT del sistema (gpt3) con otro número de serie: la búsqueda de efi.cfg
# solo lo encuentra en el otro disco. Lo esperado: el aviso «el sistema no
# está en el disco del arranque» y nada más (ni el núcleo ni firmado.cfg).
# Y, para ver que la prueba lo coge, lo mismo con el efi.cfg de antes de la
# 0.16.3 (con «exit», que no está en nuestro GRUB), firmado con la misma
# clave: ese SÍ arrancaba el sistema del otro disco.
D13B=$E13/otro.img; cp --sparse=always "$D13" "$D13B"
lab13=$(mlabel -i "$D13@@$s13o" -s :: 2> /dev/null | sed 's/^ *Volume label is *//; s/ *$//; s/.*has no label.*//')
mlabel -i "$D13@@$s13o" -N 0BADF00D "::$lab13" > /dev/null 2>&1
NV13B="-drive file=$D13,if=none,id=n0,format=raw -device nvme,drive=n0,serial=hispa13,addr=0x6,bootindex=0 -drive file=$D13B,if=none,id=n1,format=raw -device nvme,drive=n1,serial=otro13,addr=0x7,bootindex=1"
arr13 "$E13/o1.txt" "$NV13B" "$SB_C" "$SB_V" "" "" 60; co1=$?
mtype -i "$D13@@$e13" ::EFI/HISPA64/grub.cfg > "$E13/efi-nuevo.cfg"; mtype -i "$D13@@$e13" ::EFI/HISPA64/grub.cfg.sig > "$E13/efi-nuevo.cfg.sig"
cat > "$E13/efi-viejo.cfg" <<'VIEJO'
set serie=
set disco=
regexp --set=1:disco '^\(([^,)]+)' "$cmdpath"
if [ -f $prefix/grubenv ]; then load_env --skip-sig --file $prefix/grubenv serie; fi
if regexp '^[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}$' "$serie"; then
  search --no-floppy --fs-uuid --set=root --hint=$disco,gpt3 $serie
else
  search --no-floppy --file --set=root --hint=$disco,gpt3 /HISPA64.ID
fi
set rd=
regexp --set=1:rd '^\(?([^,)]+)' "$root"
if [ "$rd" != "$disco" ]; then
  echo "Hispa-64: el sistema no está en el disco del arranque ($disco; sale $root): no se arranca."
  sleep 10
  exit
fi
set prefix=($root)/boot/grub
configfile ($root)/boot/grub/firmado.cfg
VIEJO
"$FD13/firma.sh" "$K13" sig "$E13/efi-viejo.cfg" > /dev/null 2>&1
mcopy -o -i "$D13@@$e13" "$E13/efi-viejo.cfg" ::EFI/HISPA64/grub.cfg; mcopy -o -i "$D13@@$e13" "$E13/efi-viejo.cfg.sig" ::EFI/HISPA64/grub.cfg.sig
arr13 "$E13/o2.txt" "$NV13B" "$SB_C" "$SB_V" "^/> " 'salir{intro}' 300; co2=$?
# (lo de antes, otra vez en su sitio: el efi.cfg nuevo y el número de serie)
mcopy -o -i "$D13@@$e13" "$E13/efi-nuevo.cfg" ::EFI/HISPA64/grub.cfg; mcopy -o -i "$D13@@$e13" "$E13/efi-nuevo.cfg.sig" ::EFI/HISPA64/grub.cfg.sig
mlabel -i "$D13@@$s13o" -N "$(mtype -i "$D13@@$e13" ::EFI/HISPA64/grubenv | sed -n 's/^serie=\([0-9A-F]*\)-\([0-9A-F]*\)$/\1\2/p')" "::$lab13" > /dev/null 2>&1
rm -f "$D13B" "$E13/efi-viejo.cfg"*
if [ $co1 != 85 ] && hay13 "$E13/o1.txt" "Hispa-64: el sistema no est.* en el disco del arranque (hd[0-9]; sale hd[0-9],gpt3): no se arranca." \
   && ! hay13 "$E13/o1.txt" "Hispa-64 0.16.4 ─ Copyright" && ! hay13 "$E13/o1.txt" "^Cargador: GRUB" \
   && hay13 "$E13/o2.txt" "Hispa-64: el sistema no est.* en el disco del arranque" && hay13 "$E13/o2.txt" "Hispa-64 0.16.4 ─ Copyright" && hay13 "$E13/o2.txt" "^Cargador: GRUB"; then
  ok "[etapa 13] [SB-1] con el sistema en otro disco que el del arranque, no se arranca y lo dice («el sistema no está $(s13 "$E13/o1.txt" | grep -ao 'en el disco del arranque ([^)]*)' | head -1)»), y nada más; con el efi.cfg de antes de la 0.16.3 («exit», que no está en nuestro GRUB) se arrancaba el del otro disco (el aviso salía, pero se seguía: «$(s13 "$E13/o2.txt" | grep -a '^Sistema: ' | head -1 | cut -c1-80)»)"
else ko "[etapa 13] [SB-1] con el sistema en otro disco (códigos $co1 y $co2): $(s13 "$E13/o1.txt" | grep -aE 'Hispa-64|error|Cargador|Sistema' | head -3 | cut -c1-120 | paste -sd '|') || $(s13 "$E13/o2.txt" | grep -aE 'Hispa-64|error|^Sistema|Cargador' | head -4 | cut -c1-120 | paste -sd '|')"; fi
# y con el núcleo de la copia A cambiado
mtype -i "$D13@@$s13o" ::boot/A/HISPA64.BIN > "$E13/n.bin"
printf '\x5a' | dd of="$E13/n.bin" bs=1 seek=4096 conv=notrunc status=none
mcopy -o -i "$D13@@$s13o" "$E13/n.bin" ::boot/A/HISPA64.BIN
arr13 "$E13/a2.txt" "$NV13" "$SB_C" "$SB_V" "" "" 45; c2=$?
if [ $c = 0 ] && hay13 "$E13/a1.txt" "^GRUB: con Secure Boot (lockdown), check_signatures=enforce" && hay13 "$E13/a1.txt" "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" \
   && hay13 "$E13/a1.txt" "^Sistema: instalado en nvme0p3 (/sistema), la copia A$" && hay13 "$E13/a1.txt" "^Línea de órdenes: sistema=[0-9A-F]\{16\} ranura=A sinpruebas sinred" \
   && hay13 "$E13/a1.txt" "^Unidad en memoria: «ADMIN» no está en la lista firmada del núcleo, o no es igual: no se usa$" \
   && hay13 "$E13/a1.txt" "^Unidad en memoria: la lista firmada del núcleo ([0-9]* archivos, SHA-256): [0-9]* bien, 1 fuera$" \
   && hay13 "$E13/a2.txt" "error: bad signature" && ! hay13 "$E13/a2.txt" "Hispa-64 0.16.4 ─ Copyright"; then
  ok "[etapa 13] lo instalado arranca solo con Secure Boot (\\EFI\\BOOT\\BOOTX64.EFI firmado, efi.cfg, firmado.cfg, el local.env firmado por el usuario): «$(s13 "$E13/a1.txt" | grep '^Sistema: instalado' | cut -c10-)»; [SB-2] «$(s13 "$E13/a1.txt" | grep '^Unidad en memoria: la lista' | cut -c20-)» (HOLA firmado, puesto encima de ADMIN, fuera); con un octeto cambiado en el núcleo de la copia A, GRUB no lo carga"
else ko "[etapa 13] lo instalado no arranca con Secure Boot como debe (códigos $c y $c2): $(s13 "$E13/a1.txt" | grep -aE 'error|^GRUB|^Sistema|Línea de órdenes|Access|parado|^Unidad en memoria: (la|«)' | head -6 | paste -sd '|') || $(s13 "$E13/a2.txt" | grep -aE 'error|Copyright' | head -2 | paste -sd '|')"; fi
# (nada de la clave queda: ni la privada de la snakeoil sin cifrar, ni la carpeta)
rm -rf "$K13" "$E13/snakeoil.key" "$D13" "$E13/d.img" "$I13" "$SB13/hispa64.vdi" "$P13B" "$E13/vars.fd"
fi
if [ "${SOLA13:-0}" = 1 ]; then
  echo "== Hispa-64, etapa 13: $BIEN bien, $MAL mal =="
  [ $MAL = 0 ]
fi
