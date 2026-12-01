#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_discos64.sh [CARPETA] - Hispa-64, h64-discos (docs/64/
# HISPA-64.md, «Discos: particionar y formatear»): las pruebas de DISCOS.
#   1. En Linux (anfitrion.sh, con ASan y UBSan), sobre imágenes: tabla GPT
#      y MBR nuevas, crear (FAT32, exFAT, sin formato), formatear, borrar,
#      hacer activa; los jueces: sfdisk, sgdisk -v, fsck.fat -n y
#      miraexfat.py; lo de antes, igual octeto a octeto; el disco del
#      sistema no se toma; y la ventana en claro y en oscuro (capturas, con
#      un guion: elegir, Crear…, Formatear… con el nombre escrito).
#   2. En QEMU (q35, 2 procesadores), con el núcleo (NUCLEO=HISPA64.BIN, o
#      se compila) y ORDENES y DISCOS en la unidad, sin «escribir»: un NVMe
#      del sistema (con /boot/HISPA64.BIN), un SATA con MBR y una FAT32 de
#      antes, y una memoria USB vacía. La llamada 602: el del sistema, EPERM;
#      tomar dos veces, EBUSY; escribir en lo de antes sin permiso, EPERM; el
#      programa que se acaba sin soltar el disco, suelto por el núcleo.
#      DISCOS por la consola: crear, formatear, borrar, activa y tabla nueva;
#      lo nuevo se monta de escribir (sin «escribir») y se escribe en ello.
#      Luego, desde el anfitrión, los mismos jueces.
# Lanza QEMU con setsid y lo para solo por su grupo (kill -- -PGID).
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
R=$(dirname "$C")
T=${1:-/tmp/hispa64-discos}
mkdir -p "$T"
BIEN=${BIEN:-0}; MAL=${MAL:-0}
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
MIRA=$AQUI/programas/miraexfat.py
P=$AQUI/programas/discos

echo "== Hispa-64: DISCOS (particionar y formatear) =="
# ---- 1. en Linux ----
A=$T/anf
rm -rf "$A"; mkdir -p "$A/cap" "$A/ver/Fotos" "$A/ver/Documentos"
if nice "$P/anfitrion.sh" "$A/discos" > "$A/haz.txt" 2>&1; then ok "DISCOS se compila en Linux (con ASan y UBSan)"
else ko "DISCOS no se compila en Linux: $(tail -3 "$A/haz.txt" | paste -sd ' ')"; fi
D=$A/discos
parte() { sfdisk -d "$1" 2> /dev/null | grep "^$1$2 " | sed 's/.*start= *\([0-9]*\), size= *\([0-9]*\).*/\1 \2/'; }
saca() { dd if="$1" of="$4" bs=512 skip="$2" count="$3" status=none; }
truncate -s 64M "$A/usb.img"
truncate -s 300M "$A/mbr.img"
printf 'label: dos\nstart=2048, size=102400, type=c\n' | sfdisk -q "$A/mbr.img" > /dev/null
mkfs.fat -F 32 -s 1 -n VIEJA --offset 2048 "$A/mbr.img" 51200 > /dev/null 2>&1
echo "lo de antes" > "$A/viejo.txt"; mcopy -i "$A/mbr.img@@1M" "$A/viejo.txt" ::VIEJO.TXT
truncate -s 256M "$A/sis.img"; sgdisk -n1:2048:+100M -t1:ef00 -n2:0:0 -t2:0700 "$A/sis.img" > /dev/null
mkfs.fat -F 32 -n ESP --offset 2048 "$A/sis.img" 102400 > /dev/null 2>&1
echo hola > "$A/ver/LEEME.TXT"; head -c 3000000 /dev/zero > "$A/ver/video.mp4"
export HDISCOS="usb0=$A/usb.img,usb;sata0=$A/mbr.img,sata;nvme0=$A/sis.img,nvme,sistema"
md5_p1=$(dd if="$A/mbr.img" bs=512 skip=2048 count=102400 status=none | md5sum)
md5_sis=$(md5sum < "$A/sis.img")
{
  $D LISTA
  $D PRUEBA nvme0
  $D PRUEBA sata0
  $D TABLA usb0 GPT /FAT32 /ETIQUETA:Memoria /SI:usb0
  $D CREAR sata0 100 /FAT32 /ETIQUETA:Fotos
  $D CREAR sata0 60 /NADA
  $D CREAR sata0 TODO /EXFAT /ETIQUETA:Películas
  $D ACTIVA sata0p2
  $D FORMATEAR sata0p3 /EXFAT /ETIQUETA:Música /SI:sata0p3
  $D BORRAR sata0p2 /SI:otra
  $D FORMATEAR nvme0p1 /FAT32 /SI:nvme0p1
} > "$A/orden.txt" 2>&1
O=$(cat "$A/orden.txt")
grep -q "^PRUEBA: tomar nvme0: no (EPERM)" <<< "$O" && grep -q "^PRUEBA: todo bien" <<< "$O" \
  && ok "(Linux) las reglas: el disco del sistema no se toma; tomar dos veces no; escribir en lo de antes sin permiso, no; con permiso, sí; más allá del final, no" \
  || ko "(Linux) las reglas: $(grep "^PRUEBA" <<< "$O" | paste -sd '|')"
if sgdisk -v "$A/usb.img" 2>&1 | grep -q "No problems found" && read -r i n <<< "$(sgdisk -i 1 "$A/usb.img" | awk '/First sector/{a=$3} /Last sector/{b=$3} END{print a, b-a+1}')" \
   && saca "$A/usb.img" "$i" "$n" "$A/u1.img" && fsck.fat -n "$A/u1.img" > /dev/null 2>&1 && [ "$i" = 2048 ]; then
  ok "(Linux) TABLA usb0 GPT /FAT32: sgdisk -v sin problemas, una partición desde 1 MB, FAT32 bien para fsck.fat"
else ko "(Linux) TABLA usb0 GPT: $(sgdisk -v "$A/usb.img" 2>&1 | head -2 | paste -sd ' ')"; fi
S=$(sfdisk -d "$A/mbr.img" 2> /dev/null)
if grep -q "mbr.img2 : start= *104448, size= *204800, type=c, bootable" <<< "$S" && grep -q "mbr.img3 : start= *309248, size= *122880, type=7" <<< "$S" \
   && grep -q "mbr.img4 : start= *432128, size= *182272, type=7" <<< "$S"; then
  ok "(Linux) CREAR en MBR: 100 MB FAT32 (0Ch), 60 MB sin formato y el resto exFAT (07h), alineadas a 1 MB; ACTIVA sata0p2"
else ko "(Linux) la MBR no es la que debe: $(grep '^/\|img' <<< "$S" | paste -sd ' ')"; fi
saca "$A/mbr.img" 104448 204800 "$A/p2.img"; saca "$A/mbr.img" 432128 182272 "$A/p4.img"
if fsck.fat -n "$A/p2.img" > /dev/null 2>&1 && python3 -I "$MIRA" "$A/p4.img" > "$A/mira4.txt" 2>&1 && grep -q "^exFAT bien" "$A/mira4.txt"; then
  ok "(Linux) los formatos: FAT32 bien para fsck.fat; exFAT bien para miraexfat.py ($(grep -o '[0-9]* de [0-9]* cúmulos' "$A/mira4.txt"))"
else ko "(Linux) los formatos: $(fsck.fat -n "$A/p2.img" 2>&1 | tail -1) / $(grep MAL "$A/mira4.txt" | head -2 | paste -sd ' ')"; fi
grep -q "^DISCOS: /SI:otra no es sata0p2: no se hace nada" <<< "$O" && grep -q "sata0p2: 100 MB" <<< "$(HDISCOS=$HDISCOS $D LISTA)" \
  && ok "(Linux) BORRAR con otro nombre escrito: no se hace nada" || ko "(Linux) BORRAR con otro nombre: $(grep sata0p2 <<< "$O" | tail -2 | paste -sd ' ')"
if [ "$(dd if="$A/mbr.img" bs=512 skip=2048 count=102400 status=none | md5sum)" = "$md5_p1" ] && [ "$(md5sum < "$A/sis.img")" = "$md5_sis" ] \
   && grep -q "^DISCOS: no se ha podido: Es el disco del sistema" <<< "$O"; then
  ok "(Linux) lo de antes (la FAT32 VIEJA, con VIEJO.TXT) y el disco del sistema, iguales octeto a octeto (FORMATEAR nvme0p1: «Es el disco del sistema»)"
else ko "(Linux) se ha cambiado lo de antes o el disco del sistema"; fi
# la ventana: claro y oscuro, con un guion (elegir el SATA y su p2; Formatear…; Crear… en la memoria)
export HDISCOS_VER_sata0p1="$A/ver"
for tema in claro oscuro; do
  cat > "$A/g.txt" << EOF
clic 135 189
captura $tema-1
clic 400 263
captura $tema-2
clic 164 21
escribe sata0p1
captura $tema-formatear
tecla esc
clic 135 119
clic 504 21
captura $tema-tabla
tecla esc
cerrar
EOF
  OFI_TEMA=$tema OFI_GUION="$A/g.txt" OFI_CAPTURAS="$A/cap" timeout 120 "$D" > "$A/v-$tema.txt" 2>&1
done
n=$(ls "$A/cap"/*.ppm 2> /dev/null | wc -l)
if [ "$n" = 8 ] && grep -q "^discos: lista" "$A/v-claro.txt" && grep -q "tema oscuro" "$A/v-oscuro.txt" && ! grep -q "ERROR: AddressSanitizer\|runtime error" "$A"/v-*.txt; then
  ok "(Linux) la ventana, en claro y en oscuro: 8 capturas (los discos, el mapa, Formatear… con el nombre, Tabla nueva…), sin quejas de ASan ni UBSan"
  if [ -n "${CAPTURAS:-}" ]; then mkdir -p "$CAPTURAS"; for f in "$A/cap"/*.ppm; do convert "$f" "$CAPTURAS/$(basename "${f%.ppm}").png"; done; fi
else ko "(Linux) la ventana: $n capturas; $(grep -h "ERROR\|runtime error" "$A"/v-*.txt | head -2 | paste -sd ' ')"; fi
unset HDISCOS HDISCOS_VER_sata0p1

# ---- 2. en QEMU ----
Q=$T/q
rm -rf "$Q"; mkdir -p "$Q/prog"
K=${NUCLEO:-}
if [ -z "$K" ]; then
  if nice python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$Q/hispa64.asm" -I "$C/nucleo32" > "$Q/comp.txt" 2>&1 && nice nasm -f bin "$Q/hispa64.asm" -o "$Q/HISPA64.BIN" 2>> "$Q/comp.txt"; then
    K=$Q/HISPA64.BIN
  else ko "el núcleo no se compila: $(tail -2 "$Q/comp.txt" | paste -sd ' ')"; echo "== DISCOS: $BIEN bien, $MAL mal =="; exit 1; fi
fi
gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none -fno-asynchronous-unwind-tables \
  -o "$Q/prog/ORDENES" "$AQUI/programas/ordenes.c" 2> "$Q/ord.txt"
if ! nice "$P/haz.sh" "$Q/prog" > "$Q/haz.txt" 2>&1 || [ ! -f "$Q/prog/DISCOS" ]; then
  ko "DISCOS no se compila con musl: $(tail -2 "$Q/haz.txt" | paste -sd ' ')"; echo "== DISCOS: $BIEN bien, $MAL mal =="; exit 1
fi
# los discos: el del sistema (NVMe, con /boot/HISPA64.BIN), el SATA con su FAT32 de antes, la memoria vacía
truncate -s 256M "$Q/nvme.img"; sgdisk -n1:2048:+200M -t1:ef00 "$Q/nvme.img" > /dev/null
mkfs.fat -F 32 -n SISTEMA --offset 2048 "$Q/nvme.img" 204800 > /dev/null 2>&1
mmd -i "$Q/nvme.img@@1M" ::boot; mcopy -i "$Q/nvme.img@@1M" "$K" ::boot/HISPA64.BIN
truncate -s 400M "$Q/sata.img"
printf 'label: dos\nstart=2048, size=102400, type=c\n' | sfdisk -q "$Q/sata.img" > /dev/null
mkfs.fat -F 32 -s 1 -n VIEJA --offset 2048 "$Q/sata.img" 51200 > /dev/null 2>&1
mcopy -i "$Q/sata.img@@1M" "$A/viejo.txt" ::VIEJO.TXT
truncate -s 128M "$Q/usb.img"
md5_n=$(md5sum < "$Q/nvme.img")
TEC='DISCOS LISTA{intro}{indicador}DISCOS PRUEBA nvme0{intro}{indicador}DISCOS PRUEBA sata0{intro}{indicador}DISCOS PRUEBA sata0 SINSOLTAR{intro}{indicador}DISCOS PRUEBA sata0{intro}{indicador}'
TEC+='DISCOS TABLA usb0 GPT /FAT32 /ETIQUETA:Memoria /SI:usb0{intro}{indicador}DISCOS CREAR sata0 100 /FAT32 /ETIQUETA:Fotos{intro}{indicador}'
TEC+='DISCOS CREAR sata0 60 /NADA{intro}{indicador}DISCOS CREAR sata0 TODO /EXFAT /ETIQUETA:Películas{intro}{indicador}DISCOS ACTIVA sata0p2{intro}{indicador}'
TEC+='DISCOS BORRAR sata0p3{intro}{pausa}sata0p3{intro}{indicador}DISCOS FORMATEAR sata0p2 /EXFAT /ETIQUETA:Año /SI:sata0p2{intro}{indicador}'
TEC+='escribir ñandú y pingüino @ \ > /usb0p1/hola.txt{intro}{indicador}escribir canción > /sata0p4/canción.txt{intro}{indicador}'
TEC+='DISCOS LISTA{intro}{indicador}salir{intro}'
rm -f "$Q/s.txt" "$Q/m.sock"
setsid qemu-system-x86_64 -kernel "$K" -initrd "$(ls "$Q"/prog/* | paste -sd ,)" -append "apagar sinpruebas sincasa ordenes" -display none -serial file:"$Q/s.txt" \
  -monitor unix:"$Q/m.sock",server,nowait -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -m 512 -machine q35 -smp 2 \
  -drive file="$Q/nvme.img",if=none,id=n0,format=raw -device nvme,serial=sis,drive=n0 \
  -drive file="$Q/sata.img",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.0 \
  -device qemu-xhci,id=xhci -drive file="$Q/usb.img",if=none,id=u0,format=raw -device usb-storage,bus=xhci.0,drive=u0 > /dev/null 2>&1 &
QP=$!
for _ in $(seq 1 600); do grep -q "^/> " "$Q/s.txt" 2> /dev/null && break; kill -0 $QP 2> /dev/null || break; sleep 0.3; done
python3 -I "$AQUI/programas/teclas.py" --serie "$Q/s.txt" "$Q/m.sock" "$TEC" 2> "$Q/teclas.txt"
for _ in $(seq 1 300); do kill -0 $QP 2> /dev/null || break; sleep 0.5; done
kill -0 $QP 2> /dev/null && { kill -- -$QP 2> /dev/null; ko "(QEMU) no se ha apagado solo: parado"; }
wait $QP 2> /dev/null
V=$(serie "$Q/s.txt")
echo "$V" > "$Q/serie.txt"
grep -q "^PRUEBA: tomar nvme0: no (EPERM)" <<< "$V" && grep -q "^Discos: nvme0 es el del sistema: no se cambia" <<< "$V" \
  && ok "(QEMU) la llamada 602: el disco del sistema (con /boot/HISPA64.BIN) no se toma (EPERM)" || ko "(QEMU) el disco del sistema: $(grep 'PRUEBA: tomar nvme0\|Discos: nvme0' <<< "$V" | paste -sd '|')"
[ "$(grep -c "^PRUEBA: todo bien" <<< "$V")" = 2 ] && grep -q "^PRUEBA: escribir en sata0p1 sin permiso: no se deja (EPERM, bien)" <<< "$V" \
  && grep -q "^Discos: ¡se quería escribir en lo de una partición de antes" <<< "$V" \
  && ok "(QEMU) la llamada 602: tomar dos veces, EBUSY; escribir en lo de antes sin permiso, EPERM (y el núcleo lo dice); permitida la partición entera, sí; más allá del final, no" \
  || ko "(QEMU) las reglas de la 602: $(grep '^PRUEBA' <<< "$V" | grep -v 'todo bien' | head -4 | paste -sd '|')"
grep -q "^Discos: el programa que tenía sata0 se ha acabado sin soltarlo: se suelta" <<< "$V" \
  && ok "(QEMU) DISCOS acabado sin soltar el disco: el núcleo lo suelta solo (y la prueba siguiente lo toma)" \
  || ko "(QEMU) el disco no se suelta al acabar el programa"
grep -q "^Discos: usb0 suelto: la tabla, leída otra vez; 1 volúmenes montados" <<< "$V" && grep -q "usb0p1: 126 MB, desde el sector 2048, FAT32 «MEMORIA», en /usb0p1" <<< "$V" \
  && ok "(QEMU) DISCOS TABLA usb0 GPT /FAT32: la memoria, con su partición montada en /usb0p1" || ko "(QEMU) TABLA usb0: $(grep 'usb0' <<< "$V" | tail -3 | paste -sd '|')"
if grep -q "sata0p2: 100 MB, desde el sector 104448, exFAT «Año», en /sata0p2" <<< "$V" && grep -q "sata0p4: .*exFAT «Películas», en /sata0p4" <<< "$V" \
   && ! grep -q "sata0p3:" <<< "$(sed -n '/BORRAR sata0p3/,$p' <<< "$V" | tail -12)"; then
  ok "(QEMU) DISCOS por la consola: CREAR (FAT32, sin formato, exFAT), ACTIVA, BORRAR (escribiendo el nombre), FORMATEAR (a exFAT, etiqueta con ñ)"
else ko "(QEMU) DISCOS por la consola: $(grep -i 'discos:\|sata0p' <<< "$V" | tail -8 | paste -sd '|')"; fi
MTOOLS_SKIP_CHECK=1 mtype -i "$Q/usb.img@@1M" ::hola.txt > "$Q/hola.txt" 2> /dev/null
if grep -q "ñandú y pingüino @ \\\\" "$Q/hola.txt"; then
  ok "(QEMU) sin «escribir», lo formateado se monta de escribir: hola.txt en la memoria, con ñ, \\ y @ del teclado español"
else ko "(QEMU) hola.txt en la memoria: «$(cat "$Q/hola.txt" 2> /dev/null)»"; fi
read -r i n <<< "$(sgdisk -i 1 "$Q/usb.img" 2> /dev/null | awk '/First sector/{a=$3} /Last sector/{b=$3} END{print a, b-a+1}')"
saca "$Q/usb.img" "$i" "$n" "$Q/u1.img"
S=$(sfdisk -d "$Q/sata.img" 2> /dev/null)
saca "$Q/sata.img" 104448 204800 "$Q/p2.img"
read -r i4 n4 <<< "$(sfdisk -d "$Q/sata.img" | grep 'sata.img4 ' | sed 's/.*start= *\([0-9]*\), size= *\([0-9]*\).*/\1 \2/')"
saca "$Q/sata.img" "${i4:-0}" "${n4:-1}" "$Q/p4.img"
if sgdisk -v "$Q/usb.img" 2>&1 | grep -q "No problems found" && fsck.fat -n "$Q/u1.img" > /dev/null 2>&1 \
   && python3 -I "$MIRA" "$Q/p2.img" > "$Q/m2.txt" 2>&1 && python3 -I "$MIRA" "$Q/p4.img" > "$Q/m4.txt" 2>&1 && grep -q "^exFAT bien: 1 archivos" "$Q/m4.txt" \
   && grep -q "bootable" <<< "$(grep 'sata.img2 ' <<< "$S")" && ! grep -q "sata.img3 " <<< "$S"; then
  ok "(QEMU, desde el anfitrión) sgdisk -v y fsck.fat de la memoria, miraexfat.py de las dos exFAT (en Películas, canción.txt: la hecha antes de otros cambios del disco sigue de escribir), la MBR con la 2 activa y sin la 3"
else ko "(QEMU, desde el anfitrión) los jueces: $(fsck.fat -n "$Q/u1.img" 2>&1 | tail -1) / $(grep -h MAL "$Q/m2.txt" "$Q/m4.txt" | head -2 | paste -sd ' ') / $(grep img <<< "$S" | paste -sd ' ')"; fi
# (la FAT32 de antes: DISCOS PRUEBA la ha «permitido» y escrito con lo mismo que tenía, como quien
# la va a formatear: desde ahí es de escribir; lo de dentro, igual: VIEJO.TXT y fsck.fat)
saca "$Q/sata.img" 2048 102400 "$Q/p1.img"
if [ "$(md5sum < "$Q/nvme.img")" = "$md5_n" ] && fsck.fat -n "$Q/p1.img" > /dev/null 2>&1 \
   && [ "$(MTOOLS_SKIP_CHECK=1 mtype -i "$Q/p1.img" ::VIEJO.TXT 2> /dev/null)" = "lo de antes" ]; then
  ok "(QEMU) el disco del sistema, igual octeto a octeto; la FAT32 de antes, sana (fsck.fat) y con VIEJO.TXT como estaba"
else ko "(QEMU) se ha cambiado el disco del sistema o lo de antes"; fi
echo "== DISCOS: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
