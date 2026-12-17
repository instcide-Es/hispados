# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_ext464_qemu.sh - la segunda mitad de pruebas_ext464.sh (no
# se ejecuta sola: la lee pruebas_ext464.sh con «.», y usa sus ok, ko, $T,
# $X, $F, $H, $AQUI y $C): los discos de Linux dentro de Hispa-64, en QEMU.
Q=$X/qemu; rm -rf "$Q"; mkdir -p "$Q"
# ---- el núcleo (el de pruebas.sh, si ya está) y el programa ----
NUC=${NUCLEO:-$T/HISPA64.BIN}
if [ ! -s "$NUC" ] || [ ! -s "$(dirname "$NUC")/HISPA64.SIM" ]; then
  if nice python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$Q/h.asm" -I "$C/nucleo32" > "$Q/comp.txt" 2>&1 \
     && { echo "[map symbols $Q/h.map]"; cat "$Q/h.asm"; } > "$Q/hm.asm" && nice nasm ${NASM_O:-} -f bin "$Q/hm.asm" -o "$T/HISPA64.BIN" \
     && python3 -I "$AQUI/simbolos.py" "$Q/h.map" "$T/HISPA64.SIM"; then
    ok "el núcleo se compila: $(stat -c %s "$T/HISPA64.BIN") octetos"; NUC=$T/HISPA64.BIN
  else ko "el núcleo no se compila: $(head -3 "$Q/comp.txt" | paste -sd ' ')"; fin_; fi
fi
SIM=$(dirname "$NUC")/HISPA64.SIM
gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none \
    -fno-asynchronous-unwind-tables -o "$Q/EXT4PRB" "$AQUI/programas/ext4prb.c" || { ko "no se compila ext4prb.c"; fin_; }
# ---- las imágenes (las de la primera mitad, si están) y los discos ----
mkdir -p "$X/src" "$X/img"
for b in 1024 4096; do
  [ -d "$X/src/$b" ] || $H arbol "$X/src/$b" --bloque $b || { ko "el árbol de prueba ($b)"; fin_; }
  $H esperado "$X/src/$b" --escapado | LC_ALL=C sort > "$Q/esperado-$b.txt"
done
for v in ext4 ext3-1k ext2 ext4-en-linea-1k ext4-1k; do
  [ -s "$X/img/$v.img" ] || $H imagen "$v" "$X/src/$(case $v in *1k) echo 1024 ;; *) echo 4096 ;; esac)" "$X/img/$v.img" > /dev/null 2>&1 || { ko "la imagen $v"; fin_; }
done
cp --sparse=always "$X/img/ext4-1k.img" "$Q/sincerrar.img" && $H toca "$Q/sincerrar.img" sin_cerrar
cp --sparse=always "$X/img/ext4.img" "$Q/cifrado.img" && $H toca "$Q/cifrado.img" cifrado
#   nvme0: GPT con ext4 (4 K), una cifrada con LUKS y una de LVM
#   sata0: MBR con ext3 (1 K) y un ext4 con carpetas cifradas (no se monta)
#   sata1: sin tabla: ext2 entero
#   sata2: MBR con un ext4 que Linux no cerró bien
#   usb0:  una memoria USB (MBR) con ext4 con los datos en línea
#   sata3: [0.17, H17-3] sin tabla: un ext2 preparado con una entrada «../../xyz»
if $H disco "$Q/nvme.img" gpt "$X/img/ext4.img" luks lvm && $H disco "$Q/sata0.img" mbr "$X/img/ext3-1k.img" "$Q/cifrado.img" \
   && cp --sparse=always "$X/img/ext2.img" "$Q/sata1.img" && $H disco "$Q/sata2.img" mbr "$Q/sincerrar.img" \
   && $H disco "$Q/usb.img" mbr "$X/img/ext4-en-linea-1k.img" && $H barra "$Q/sata3.img"; then
  ok "los discos de prueba: NVMe con GPT (ext4, LUKS y LVM), SATA con MBR (ext3 y un ext4 cifrado), uno sin tabla (ext2), uno sin cerrar y una memoria USB (ext4 con datos en línea)"
else ko "hazext4.py no hace los discos"; fin_; fi
md5sum "$Q"/nvme.img "$Q"/sata?.img "$Q/usb.img" | cut -d' ' -f1 > "$Q/antes.md5"
printf 'auto\narbol /nvme0p1\narbol /sata0p1\narbol /sata1\narbol /sata2p1\narbol /usb0p1\narbol /sata3\n' > "$Q/EXT4PRB.ORD"
KV="-cpu max"; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
S=$Q/s1.txt
# (con «escribir»: los discos se dejan escribir, y aun así en los de Linux no se escribe)
# shellcheck disable=SC2086
(cd "$Q" && exec setsid nice -n 10 timeout "${PLAZO:-2400}" qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/EXT4PRB,$Q/EXT4PRB.ORD" \
  -append "apagar escribir sinmusl sinacpica programa=/EXT4PRB" -display none -serial file:"$S" -monitor none \
  -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -m 512 -machine q35 -smp 2 ${EXT4_QEMU:-} \
  -drive file="$Q/nvme.img",if=none,id=n0,format=raw -device nvme,serial=ext4,drive=n0 \
  -drive file="$Q/sata0.img",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.0 \
  -drive file="$Q/sata1.img",if=none,id=s1,format=raw -device ide-hd,drive=s1,bus=ide.1 \
  -drive file="$Q/sata2.img",if=none,id=s2,format=raw -device ide-hd,drive=s2,bus=ide.2 \
  -drive file="$Q/sata3.img",if=none,id=s3,format=raw -device ide-hd,drive=s3,bus=ide.3 \
  -device qemu-xhci,id=xhci -drive if=none,id=u1,format=raw,file="$Q/usb.img" -device usb-storage,bus=xhci.0,drive=u1) > /dev/null 2>&1 &
q=$!
wait $q 2> /dev/null; c=$?
hay() { serie "$1" | grep -q -- "$2"; }
if hay $S "^  /nvme0p1: ext4 (Linux) «Linux ext4», .* bloques de 4096 octetos, .* libres; de solo leer$" \
   && hay $S "^  /sata0p1: ext3 (Linux) .* bloques de 1024 octetos, .*; de solo leer$" && hay $S "^  /sata1: ext2 (Linux) .*; de solo leer$" \
   && hay $S "^  /sata2p1: ext4 (Linux) .*; de solo leer (Linux no lo cerró bien: puede faltar lo último que se escribió)$" \
   && hay $S "^  /usb0p1: ext4 (Linux) .*; de solo leer$"; then
  ok "el arranque: 5 discos de Linux montados (NVMe con GPT, SATA con MBR, sin tabla y USB; ext2, ext3 y ext4), todos de solo leer, y el que no se cerró bien, avisado"
else ko "el arranque con los discos de Linux no dice lo que debe (código $c): $(serie $S | grep -E '^  /|parado' | paste -sd '|' | cut -c1-700)"; fi
if hay $S "^  /nvme0p2: de Linux, sin montar: cifrado (LUKS): no se puede leer$" && hay $S "^  /nvme0p3: de Linux, sin montar: LVM de Linux: no se puede leer$" \
   && hay $S "^  /sata0p2: de Linux, sin montar: ext4 cifrado: no se puede leer$"; then
  ok "lo de Linux que no se puede leer (LUKS, LVM y un ext4 cifrado) se dice y no se monta"
else ko "LUKS, LVM o el ext4 cifrado: $(serie $S | grep -E 'sin montar' | paste -sd '|' | cut -c1-400)"; fi
n=$(serie $S | grep -c "^EXT4PRB: /.*: nada se escribe (EROFS) y se lee bien$")
if [ "$n" = 6 ] && hay $S "^EXT4PRB: 6 discos de Linux$" && hay $S "^EXT4PRB: /sata2p1: ext4, aviso 1, de solo leer" && hay $S "^EXT4PRB: /sata0p1: ext3, aviso 0, de solo leer" \
   && hay $S "^EXT4PRB: /sata1: ext2, aviso 0, de solo leer"; then
  ok "EXT4PRB: en los 6, statfs dice lo que son (ext2, ext3, ext4; el aviso de «sin cerrar») y crear, escribir, cortar, borrar, renombrar y enlazar dan EROFS"
else ko "EXT4PRB auto ($n de 6): $(serie $S | grep -E '^EXT4PRB: /|^MAL' | head -12 | paste -sd '|' | cut -c1-700)"; fi
# el árbol de cada uno, igual que lo que se metió
for d in nvme0p1:4096 sata0p1:1024 sata1:4096 sata2p1:1024 usb0p1:1024; do
  r=${d%%:*}; b=${d##*:}
  tr -d '\r' < "$S" | sed -n "/^EXT4PRB: arbol \/$r empieza\$/,/^EXT4PRB: arbol \/$r acaba\$/p" | grep -a "^[CAEO]	" | grep -av "^C	/lost+found$" | LC_ALL=C sort > "$Q/$r.txt"
  e="$Q/esperado-$b.txt"
  # (mke2fs -d con inline_data guarda mal el tamaño de un archivo pequeño con un hueco detrás: ese, fuera de la cuenta)
  if [ "$r" = usb0p1 ]; then grep -av "hueco_al_final" "$e" > "$Q/esp-usb.txt"; e="$Q/esp-usb.txt"; grep -av "hueco_al_final" "$Q/$r.txt" > "$Q/$r.2" && mv "$Q/$r.2" "$Q/$r.txt"; fi
  if cmp -s "$Q/$r.txt" "$e"; then ok "/$r visto desde un programa: el árbol entero ($(wc -l < "$Q/$r.txt") entradas: nombres, tamaños, CRC-32, enlaces con lstat y readlink), igual que lo que se metió"
  else ko "/$r: el árbol no es el que se metió ($(wc -l < "$Q/$r.txt") líneas): $(diff "$Q/$r.txt" "$e" | head -4 | cut -c1-200 | paste -sd '|')"; fi
done
# [0.17, H17-3] el nombre con barras del disco preparado no sale (vfs_lista lo salta); lo demás, sí
tr -d '\r' < "$S" | sed -n "/^EXT4PRB: arbol \/sata3 empieza\$/,/^EXT4PRB: arbol \/sata3 acaba\$/p" | grep -a "^[CAEO]	" > "$Q/sata3.txt"
if grep -aq "^A	/malo/bien.txt	" "$Q/sata3.txt" && grep -aq "^A	/hola.txt	" "$Q/sata3.txt" && ! grep -aq "xyz" "$Q/sata3.txt" \
   && grep -aq '\.\./\.\./xyz' "$Q/sata3.img"; then
  ok "un ext2 preparado con una entrada «../../xyz» (con barras): la entrada no sale al listar (/malo, con bien.txt; nada fuera); lo demás se lee igual"
else ko "el nombre con barras: $(paste -sd '|' "$Q/sata3.txt" | cut -c1-300)"; fi
if [ $c = 85 ] && hay $S "^EXT4PRB: todo bien ([0-9]* pruebas)$" && hay $S "^Programa «/EXT4PRB»: acaba con el código 0, como debe" && hay $S "^Hispa-64 etapa 11: todo en orden.$" && ! hay $S "MAL"; then
  ok "EXT4PRB: «$(serie $S | grep '^EXT4PRB: todo bien' | cut -d' ' -f2-)», y el arranque, entero, en orden (código 85)"
else ko "EXT4PRB o el arranque (código $c): $(serie $S | grep -E '^EXT4PRB: (todo|[0-9])|MAL|parado|^Programa|Hispa-64 etapa' | head -8 | paste -sd '|' | cut -c1-700)"; fi
if [ "$(md5sum "$Q"/nvme.img "$Q"/sata?.img "$Q/usb.img" | cut -d' ' -f1)" = "$(cat "$Q/antes.md5")" ]; then
  ok "los 6 discos (arrancado con «escribir»), iguales octeto a octeto después (md5sum): no se ha escrito nada"
else ko "un disco de Linux ha cambiado"; fi
