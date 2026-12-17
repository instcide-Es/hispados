#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_ext464.sh [CARPETA] - Hispa-64, h64-ext4 (docs/64/
# HISPA-64.md, sección 76): leer los discos de Linux (ext2, ext3 y ext4), de
# solo leer (ext464.cas y extvfs64.cas).
#   1. En Linux: E4MIRA (programas/ext4: el mismo ext464.cas del núcleo como
#      programa de Linux, con cada memoria pegada a una página prohibida).
#      Con cada variante de hazext4.py (mke2fs -d sobre un archivo, sin ser
#      root: ext4 con bloques de 1, 2, 4 y 64 K, inodos de 128 a 1024, sin
#      metadata_csum, sin 64bit ni flex_bg, sin extents, inline_data,
#      bigalloc, meta_bg, metadata_csum_seed, casefold; ext3; ext2, también
#      de la revisión 0), el ÁRBOL ENTERO (nombres, clases, tamaños, el
#      CRC-32 de cada archivo, lo que dice cada enlace y a qué lleva) tiene
#      que ser lo que se metió; cada nombre se busca además por el índice
#      (htree). Los retoques: sin cerrar (needs_recovery), cifrado, una
#      tirada «sin escribir», un inodo y una carpeta con la suma rota, algo
#      que no es ext y una imagen cortada. Y el castigo: cada imagen,
#      estropeada 2 x EXT4_VUELTAS veces (5.000 si no se dice: 10.000 por imagen) en los octetos
#      que se leen, la mitad sin hacer caso de las sumas: ni se cae, ni se
#      cuelga, ni pierde memoria.
#   2. En QEMU (si está el núcleo: CARPETA/HISPA64.BIN o NUCLEO=; si no, se
#      hace): Hispa-64 con cuatro discos de Linux (NVMe con GPT, SATA con MBR,
#      uno sin tabla y una memoria USB) más uno cifrado (LUKS) y uno de LVM:
#      lo que dice el arranque, EXT4PRB (el árbol entero visto desde un
#      programa, igual que lo que se metió; escribir, crear, borrar y
#      renombrar dan EROFS; statfs) y los discos, sin un octeto cambiado.
# EXT4_HILOS: cuántas cosas a la vez (4). EXT4_GRANDE=0: sin las imágenes
# del archivo de 4,3 GB. EXT4_SOLO=linux|qemu: solo una mitad.
# Los procesos de QEMU van en su propio grupo (setsid) y se paran con
# kill -- -GRUPO (nunca por nombre). Acaba con «== EXT4: N bien, M mal ==».
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:-/tmp/hispa64-ext4}
mkdir -p "$T"; T=$(cd "$T" && pwd)
X=$T/ext4
F=$AQUI/programas/ext4
mkdir -p "$X"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
fin_() { echo "== EXT4: $BIEN bien, $MAL mal =="; exit $((MAL > 0)); }
HILOS=${EXT4_HILOS:-4}
VUELTAS=${EXT4_VUELTAS:-5000}
export PATH=$PATH:/usr/sbin
H="python3 -I $F/hazext4.py"

echo "== Hispa-64: leer ext2, ext3 y ext4 (sección 76) =="
if ! command -v mke2fs > /dev/null || ! command -v e2fsck > /dev/null || ! command -v debugfs > /dev/null; then
  echo "  (sin mke2fs, e2fsck o debugfs: no se prueba; hace falta e2fsprogs)"; fin_
fi
if [ "${EXT4_SOLO:-linux}" = linux ] || [ -z "${EXT4_SOLO:-}" ]; then
# ---- 1. en Linux ----
if "$F/hazext4.sh" "$X/bin" > "$X/haz.txt" 2>&1 && [ -x "$X/bin/E4MIRA" ]; then ok "E4MIRA se compila (ext464.cas, el del núcleo, como programa de Linux)"
else ko "E4MIRA no se compila: $(grep -m2 error "$X/haz.txt" | paste -sd ' ')"; fin_; fi
M=$X/bin/E4MIRA
# los árboles (uno por tamaño de bloque: lo troceado va por bloques)
rm -rf "$X/src" "$X/img"; mkdir -p "$X/src" "$X/img"
for b in 1024 2048 4096 65536; do
  $H arbol "$X/src/$b" --bloque $b && $H esperado "$X/src/$b" | LC_ALL=C sort > "$X/src/$b.txt" || { ko "el árbol de prueba ($b)"; fin_; }
done
VARS=$($H variantes)
if [ "${EXT4_GRANDE:-1}" = 1 ]; then
  $H arbol "$X/src/grande" --grande && $H esperado "$X/src/grande" | LC_ALL=C sort > "$X/src/grande.txt" || { ko "el árbol grande"; fin_; }
else
  VARS=$(echo "$VARS" | tr ' ' '\n' | grep -v grande | paste -sd ' ')
fi
ok "los árboles de prueba: $(wc -l < "$X/src/4096.txt") entradas cada uno ($(echo $VARS | wc -w) variantes de imagen)"
# de qué árbol es cada variante
arbol_de() {
  case $1 in *grande) echo grande ;; *64k) echo 65536 ;; *1k | *meta-bg | *rev0) echo 1024 ;; *2k*) echo 2048 ;; *) echo 4096 ;; esac
}
export X M F
una_variante() {
  local v=$1 a
  a=$(case $v in *grande) echo grande ;; *64k) echo 65536 ;; *1k | *meta-bg | *rev0) echo 1024 ;; *2k*) echo 2048 ;; *) echo 4096 ;; esac)
  if ! python3 -I "$F/hazext4.py" imagen "$v" "$X/src/$a" "$X/img/$v.img" > "$X/img/$v.haz" 2>&1; then echo "imagen" > "$X/img/$v.res"; return; fi
  timeout --foreground 900 "$M" "$X/img/$v.img" arbol > "$X/img/$v.ve" 2> "$X/img/$v.err"; echo $? > "$X/img/$v.cod"
  grep -av "^E4MIRA\|^[A-Z]	/lost+found$" "$X/img/$v.ve" | LC_ALL=C sort > "$X/img/$v.orden"
  cp "$X/src/$a.txt" "$X/img/$v.esp"
  # (mke2fs -d con inline_data guarda mal el tamaño de un archivo pequeño con
  # un hueco detrás -debugfs dice lo mismo que nosotros-: ese, fuera de la cuenta)
  case $v in *en-linea*) grep -av "hueco_al_final" "$X/img/$v.orden" > "$X/img/$v.o2"; mv "$X/img/$v.o2" "$X/img/$v.orden"; grep -av "hueco_al_final" "$X/src/$a.txt" > "$X/img/$v.esp" ;; esac
  if cmp -s "$X/img/$v.orden" "$X/img/$v.esp"; then echo igual > "$X/img/$v.res"; else echo distinto > "$X/img/$v.res"; fi
}
export -f una_variante
echo "$VARS" | tr ' ' '\n' | xargs -P "$HILOS" -I{} bash -c 'una_variante {}'
for v in $VARS; do
  r=$(cat "$X/img/$v.res" 2> /dev/null); c=$(cat "$X/img/$v.cod" 2> /dev/null); u=$(grep -a "^E4MIRA arbol" "$X/img/$v.ve" 2> /dev/null | cut -c15-)
  if [ "$r" = imagen ]; then ko "$v: mke2fs o e2fsck no hacen la imagen: $(tail -2 "$X/img/$v.haz" | paste -sd ' ' | cut -c1-200)"
  elif [ "$r" = igual ] && [ "$c" = 0 ]; then ok "$v: el árbol entero, igual que lo que se metió ($u)"
  else ko "$v: código $c, $r: $u $(diff "$X/img/$v.orden" "$X/img/$v.esp" | head -3 | cut -c1-160 | paste -sd '|')"; fi
done
# el índice de las carpetas grandes se usa de verdad: los 2.640 nombres de «muchos»
for v in ext4 ext4-1k ext3 ext2-1k ext4-crc16 ext4-semilla; do
  n=$(grep -a "^E4MIRA arbol" "$X/img/$v.ve" | sed -n 's/.* \([0-9]*\) por indice.*/\1/p')
  if [ "${n:-0}" -ge 2640 ]; then ok "$v: $n nombres encontrados por el índice (htree, half-MD4)"; else ko "$v: solo ${n:-0} nombres por el índice"; fi
done
# con bloques de 1 K el índice de «muchos» tiene dos niveles y el árbol de extents de «troceado», también
if debugfs -R "htree_dump /muchos" "$X/img/ext4-1k.img" 2> /dev/null | grep -q "Indirect levels: 1"; then ok "ext4-1k: el índice de «muchos» tiene dos niveles (debugfs)"; else ko "ext4-1k: el índice de «muchos» no tiene dos niveles"; fi
if debugfs -R "stat /troceado.bin" "$X/img/ext4-1k.img" 2> /dev/null | grep -q "(ETB1)"; then ok "ext4-1k: el árbol de extents de «troceado.bin» tiene tres pisos (debugfs: ETB1)"; else ko "ext4-1k: el árbol de extents de «troceado.bin» no tiene tres pisos"; fi
# ---- los retoques ----
R=$X/ret; rm -rf "$R"; mkdir -p "$R"
mira() { timeout --foreground 300 "$M" "$1" arbol > "$2" 2>&1; echo $?; }
orden() { grep -av "^E4MIRA\|^[A-Z]	/lost+found$" "$1" | LC_ALL=C sort; }
# sin cerrar
cp --sparse=always "$X/img/ext4.img" "$R/sincerrar.img"; $H toca "$R/sincerrar.img" sin_cerrar
c=$(mira "$R/sincerrar.img" "$R/sincerrar.txt")
if [ "$c" = 0 ] && grep -aq "sin cerrar" "$R/sincerrar.txt" && orden "$R/sincerrar.txt" | cmp -s - "$X/src/4096.txt"; then ok "un volumen que Linux no cerró bien (needs_recovery): se lee igual y se avisa"
else ko "sin cerrar: código $c: $(tail -1 "$R/sincerrar.txt" | cut -c1-200)"; fi
# cifrado
cp --sparse=always "$X/img/ext4.img" "$R/cifrado.img"; $H toca "$R/cifrado.img" cifrado
c=$(mira "$R/cifrado.img" "$R/cifrado.txt")
if [ "$c" = 2 ] && grep -aq "motivo 1, funciones 65536" "$R/cifrado.txt"; then ok "un ext4 cifrado (encrypt): no se monta y se dice por qué"
else ko "cifrado: código $c: $(tail -1 "$R/cifrado.txt" | cut -c1-200)"; fi
# una tirada pedida y sin escribir: se lee a cero
cp --sparse=always "$X/img/ext4-crc16.img" "$R/sinesc.img"; n=$($H toca "$R/sinesc.img" sin_escribir /tamanos/de_4097.bin)
c=$(mira "$R/sinesc.img" "$R/sinesc.txt")
cero=$(python3 -I -c "import zlib; print(zlib.crc32(bytes(4097)))")
if [ "$c" = 0 ] && [ "$n" = 8192 ] && grep -aq "^A	/tamanos/de_4097.bin	4097	$cero$" "$R/sinesc.txt" && [ "$(orden "$R/sinesc.txt" | diff - "$X/src/4096.txt" | grep -c '^[<>]')" = 4 ]; then
  ok "una tirada pedida y sin escribir (uninit) se lee a cero, y lo demás igual"
else ko "sin escribir: código $c, $n: $(grep -a de_4097 "$R/sinesc.txt" | head -2 | paste -sd '|')"; fi
# un inodo con la suma rota: ese archivo no se ve, lo demás sí
cp --sparse=always "$X/img/ext4.img" "$R/inodo.img"; $H toca "$R/inodo.img" rompe_inodo /tamanos/de_100.bin
c=$(mira "$R/inodo.img" "$R/inodo.txt")
d=$(orden "$R/inodo.txt" | grep -av "^MAL" | diff - "$X/src/4096.txt" | grep '^[<>]' | grep -vc "de_100.bin")
if [ "$c" = 1 ] && [ "$d" = 0 ] && ! grep -aq " 0 sumas mal" "$R/inodo.txt"; then ok "un inodo con la suma rota: no se da por bueno (se cuenta), y todo lo demás se ve igual"
else ko "inodo roto: código $c, $d líneas distintas: $(tail -1 "$R/inodo.txt" | cut -c1-200)"; fi
# un bloque de carpeta con la suma rota: ese bloque no se da por bueno
cp --sparse=always "$X/img/ext4-sin-indice.img" "$R/carpeta.img"; $H toca "$R/carpeta.img" rompe_carpeta /medianos
c=$(mira "$R/carpeta.img" "$R/carpeta.txt")
d=$(orden "$R/carpeta.txt" | grep -av "^MAL" | diff - "$X/src/4096.txt" | grep '^[<>]' | grep -vc "/medianos/")
if [ "$c" = 1 ] && [ "$d" = 0 ] && ! grep -aq " 0 sumas mal" "$R/carpeta.txt"; then ok "un bloque de carpeta con la suma rota: no se da por bueno, y lo demás se ve igual"
else ko "carpeta rota: código $c, $d líneas distintas: $(tail -1 "$R/carpeta.txt" | cut -c1-200)"; fi
# algo que no es ext, y una imagen cortada
head -c 4194304 /dev/urandom > "$R/ruido.img"
c=$(mira "$R/ruido.img" "$R/ruido.txt")
if [ "$c" = 2 ] && grep -aq "motivo 0" "$R/ruido.txt"; then ok "algo que no es ext: se dice, sin caerse"; else ko "ruido: código $c: $(tail -1 "$R/ruido.txt" | cut -c1-200)"; fi
head -c 2097152 "$X/img/ext4.img" > "$R/corta.img"
c=$(mira "$R/corta.img" "$R/corta.txt")
if [ "$c" = 2 ] && grep -aq "motivo 2" "$R/corta.txt"; then ok "una imagen cortada (más bloques que disco): no se monta"; else ko "cortada: código $c: $(tail -1 "$R/corta.txt" | cut -c1-200)"; fi
# [0.17, H17-5] bloques de 64 K: un bloque de carpeta vacío, cuya entrada mide
# el bloque entero (65536 se guarda como 65535 o 0): se lee entero y sin daños
if [ -d "$X/src/65536" ]; then
  rec=$($H vacio64k "$X/src/65536" "$R/vacio64k.img" 2> "$R/vacio64k.haz")
  c=$(mira "$R/vacio64k.img" "$R/vacio64k.txt")
  if [ "$c" = 0 ] && { [ "$rec" = 65535 ] || [ "$rec" = 0 ]; } && orden "$R/vacio64k.txt" | cmp -s - "$X/src/65536.txt"; then
    ok "bloques de 64 K: una carpeta con un bloque vacío detrás (su entrada, de largo $rec: 65536 que no cabe en 16 bits): el árbol entero, igual, sin daños"
  else ko "64 K con el bloque vacío (largo ${rec:-?}, código $c): $(tail -1 "$R/vacio64k.txt" | cut -c1-200) $(tail -2 "$R/vacio64k.haz" | paste -sd ' ' | cut -c1-200)"; fi
fi
# ---- el castigo ----
K=$X/castigo; rm -rf "$K"; mkdir -p "$K"
export K VUELTAS
# (con bloques de 64 K cada vuelta lee y suma mucho más: la quinta parte de vueltas)
vueltas_de() { case $1 in *64k) echo $((VUELTAS / 5)) ;; *) echo "$VUELTAS" ;; esac; }
un_castigo() { timeout --foreground 3000 "$M" "$X/img/$1.img" castigo "$(vueltas_de "$1")" "$2" > "$K/$1.$2.txt" 2>&1; echo $? > "$K/$1.$2.cod"; }
export -f un_castigo vueltas_de
CV=$(echo "$VARS" | tr ' ' '\n' | grep -v grande)
for v in $CV; do echo "$v 1"; echo "$v 2"; done | xargs -P "$HILOS" -L1 bash -c 'un_castigo $0 $1'
tot=0
for v in $CV; do
  bien=1; t=""
  for s in 1 2; do
    [ "$(cat "$K/$v.$s.cod" 2> /dev/null)" = 0 ] && grep -aq "todo bien" "$K/$v.$s.txt" || bien=0
    t="$t$(tail -1 "$K/$v.$s.txt" | cut -c1-150)|"
  done
  n=$(($(vueltas_de "$v") * 2))
  if [ $bien = 1 ]; then ok "castigo de $v: $n imágenes estropeadas sin caerse, colgarse ni perder memoria"; tot=$((tot + n))
  else ko "castigo de $v (códigos $(cat "$K/$v.1.cod" "$K/$v.2.cod" 2> /dev/null | paste -sd ' ')): $t"; fi
done
echo "  (castigo: $tot imágenes estropeadas en total)"
fi
[ "${EXT4_SOLO:-}" = linux ] && fin_
# ---- 2. en QEMU ----
[ -f "$AQUI/pruebas_ext464_qemu.sh" ] && . "$AQUI/pruebas_ext464_qemu.sh"
fin_
