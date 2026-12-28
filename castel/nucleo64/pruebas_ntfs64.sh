#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_ntfs64.sh - Hispa-64, h64-discos (docs/64/HISPA-64.md,
# sección 50): NTFS de leer y escribir (ntfs64.cas y ntfses64.cas), con
# jueces de fuera (programas/ntfs: ntfsmira.py, el nuestro, de solo mirar; y
# ntfs-3g: ntfsfix -n, ntfsresize --check y montarlo y leerlo todo: juez.sh).
# Se corre sola (hace el núcleo: ccastel.py y NASM) o desde pruebas.sh, que
# le da su carpeta (y el núcleo y HISPA64.SIM ya hechos, en ella):
#   pruebas_ntfs64.sh [CARPETA]
#   1. una vuelta en QEMU con 7 discos NTFS de hazntfs64.py (mkntfs y ntfs-3g,
#      como en Pentium: clusters de 4 K y de 512, registros de 4 K, en NVMe y
#      en SATA; uno sucio, uno en hibernación y uno con el diario a medias):
#      lo que dice el arranque (cada montaje, con su motivo de solo leer);
#      ARCHIVOS entero en los cuatro de escribir; NTFSPRB auto (300 nombres
#      largos con ñ y acentos, crear, añadir, cortar, un hueco disperso, uno
#      de 6 y 7 GB, escribir más allá de 4 GB en uno de 5 GB, carpetas,
#      renombrar, borrar uno abierto, los errores; en los de solo leer, EROFS
#      y su motivo por statfs); 326 órdenes al azar (azarntfs.py); y luego:
#      los de solo leer, iguales octeto a octeto; los escritos, limpios y
#      sanos para ntfsmira y ntfs-3g; lo que ve ntfs-3g, lo esperado (también
#      los de más de 4 GB); y lo que ve Hispa-64, igual;
#   2. el corte de luz, a mitad de una copia de archivos de 64 KB: QEMU
#      matado de golpe (kill -9 a su grupo) a medias de un archivo (sucio;
#      ntfsfix lo procesa, ningún cluster cruzado, lo ya cerrado, entero;
#      arrancado otra vez, de solo leer sin cambiar un octeto) y entre dos
#      archivos (limpio y entero; arrancado otra vez, de leer y escribir); y
#      el corte en TODOS los puntos (programas/ntfs/cortes.py: el disco de
#      después de cada escritura, con lo que QEMU apunta por blklogwrites:
#      CORTES_N archivos, 6 si no se dice), y el mutante que lo hace fallar.
# NTFS_QEMU: más opciones de QEMU (en el PC de Albinyana, «-accel kvm»).
# Los procesos de QEMU van en su propio grupo (setsid) y se paran con
# kill -- -GRUPO (norma-matar: nunca por nombre).
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:-/tmp/hispa64-ntfs}
N=$T/ntfs
F=$AQUI/programas/ntfs
mkdir -p "$N"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hay() { serie "$1" | grep -q -- "$2"; }
fin_() { echo "== NTFS de Hispa-64: $BIEN bien y $MAL mal =="; exit $((MAL > 0)); }

echo "== Hispa-64: NTFS de leer y escribir (sección 50) =="
if ! command -v mkntfs > /dev/null && [ ! -x /usr/sbin/mkntfs ] || ! command -v ntfs-3g > /dev/null || ! command -v fusermount > /dev/null; then
  echo "  (sin mkntfs o ntfs-3g: no se prueba; hacen falta ntfs-3g y fuse)"; fin_
fi
export PATH=$PATH:/usr/sbin
# ---- el núcleo (el de pruebas.sh, si ya está) y los programas ----
if [ ! -s "$T/HISPA64.BIN" ] || [ ! -s "$T/HISPA64.SIM" ]; then
  if nice python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$N/h.asm" -I "$C/nucleo32" > "$N/comp.txt" 2>&1 \
     && { echo "[map symbols $N/h.map]"; cat "$N/h.asm"; } > "$N/hm.asm" && nice nasm ${NASM_O:-} -f bin "$N/hm.asm" -o "$T/HISPA64.BIN" \
     && python3 -I "$AQUI/simbolos.py" "$N/h.map" "$T/HISPA64.SIM"; then
    ok "el núcleo se compila: $(stat -c %s "$T/HISPA64.BIN") octetos"
  else ko "el núcleo no se compila: $(head -3 "$N/comp.txt" | paste -sd ' ')"; fin_; fi
fi
P=$N/prog
mkdir -p "$P"
for p in archivos ntfsprb; do
  gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none \
      -fno-asynchronous-unwind-tables -o "$P/$(echo $p | tr a-z A-Z)" "$AQUI/programas/$p.c" || { ko "no se compila $p.c"; fin_; }
done
python3 -I "$F/azarntfs.py" 2026 400 "$P" > "$N/azar.txt" || { ko "azarntfs.py"; fin_; }

# corre SALIDA LÍNEA ÓRDENES -- opciones de QEMU: en su grupo (el PGID, en SALIDA.pgid)
corre() {
  local s=$1 l=$2 o=$3 m="$T/HISPA64.SIM,$P/NTFSPRB,$P/NTFSPRB.ORD" f
  shift 4
  [ -n "${SIN_ARCHIVOS:-}" ] || m="$m,$P/ARCHIVOS"
  printf '%b' "$o" > "$P/NTFSPRB.ORD"
  for f in "$P"/az*.bin "$P/azar.ord"; do [ -s "$f" ] && m="$m,$f"; done
  rm -f "$s"
  setsid nice -n 10 timeout "${PLAZO:-2400}" qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$m" -append "$l" -display none \
    -serial file:"$s" -monitor none -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -m 512 ${NTFS_QEMU:-} "$@" > /dev/null 2>&1 &
  local q=$! g
  # el grupo de QEMU: el suyo (setsid: su grupo es su propio número). Hasta que
  # setsid no lo ha hecho, ps da todavía el grupo de este guion: apuntarlo
  # entonces era matar después a este guion y a quien lo lanzó, y dejar QEMU
  # suelto (pasó una vez, con el equipo cargado). Se espera a que sea el suyo;
  # si no llega, no se apunta ninguno.
  rm -f "$s.pgid"
  for _ in $(seq 1 100); do
    g=$(ps -o pgid= -p $q 2> /dev/null | tr -d ' ')
    [ "$g" = "$q" ] && { echo "$g" > "$s.pgid"; break; }
    kill -0 $q 2> /dev/null || break
    sleep 0.05
  done
  wait $q 2> /dev/null
}
# los volúmenes (de hazntfs64.py): IMAGEN MB opciones...
haz() { local i=$1 mb=$2; shift 2; nice python3 -I "$F/hazntfs64.py" "$N/img/$i.img" "$mb" "$N/img/$i.esp" --inicio 2048 --prueba "$@" > /dev/null 2>&1; }
mkdir -p "$N/img" "$N/w"
if haz ntfs1 256 --vistas --enorme && haz ntfs4k 128 --sector 4096 --cluster 4096 --pequeño --sin-cifrado \
   && haz ntfs512 128 --cluster 512 --pequeño --sin-cifrado && haz sucio 64 --sucio --pequeño && haz hiberna 64 --hiberna --pequeño \
   && haz diario 64 --diario --pequeño && haz vacio 128 --pequeño --sin-cifrado; then
  ok "los volúmenes NTFS de prueba (hazntfs64.py: mkntfs y ntfs-3g): 4 K, 512 y registros de 4 K; uno de 5 GB disperso; sucio, en hibernación y con el diario a medias"
else ko "hazntfs64.py no hace los volúmenes"; fin_; fi
for f in "$N"/img/*.img; do cp --sparse=always "$f" "$N/w/"; done
md5sum "$N/w/sucio.img" "$N/w/hiberna.img" "$N/w/diario.img" | cut -d' ' -f1 > "$N/ro.md5"

# ---- 1. la vuelta grande ----
D=""; i=0
for f in ntfs1 ntfs4k ntfs512 sucio hiberna diario; do D="$D -drive file=$N/w/$f.img,if=none,id=s$i,format=raw -device ide-hd,drive=s$i,bus=ide.$i"; i=$((i + 1)); done
S=$N/s1.txt
# shellcheck disable=SC2086
corre "$S" "apagar escribir sinmusl sinacpica programa=/NTFSPRB" "auto\nordenes /nvme0p1 /azar.ord\narbol /nvme0p1\narbol /sata0p1\narbol /sata1p1\narbol /sata2p1\n" -- \
  -machine q35 -smp 2 $D -drive file="$N/w/vacio.img",if=none,id=n0,format=raw -device nvme,serial=ntfs,drive=n0; c=$?
if [ $c = 85 ] && hay $S "^  /sata0p1: NTFS 3.1 «Datos de Mar.a», 255,9 MB en 65535 clusters de 4 KB, .* libres; de leer y escribir$" \
   && hay $S "^  /sata2p1: NTFS 3.1 «Datos de Mar.a», 127,9 MB en 262143 clusters de 512 octetos, .*; de leer y escribir$" \
   && hay $S "^  /sata1p1: NTFS 3.1 .*; de leer y escribir$" && hay $S "^  /nvme0p1: NTFS 3.1 .*; de leer y escribir$" \
   && hay $S "^  /sata3p1: NTFS 3.1 .*; de solo leer: no se cerró bien (sucio): que lo revise Windows$" \
   && hay $S "^  /sata4p1: NTFS 3.1 .*; de solo leer: Windows en hibernación o con el «inicio rápido»$" \
   && hay $S "^  /sata5p1: NTFS 3.1 .*; de solo leer: el diario de Windows tiene cambios sin pasar$"; then
  ok "el arranque: 7 volúmenes NTFS montados (NVMe y SATA, clusters de 4 K y 512, registros de 4 K); 4 de leer y escribir, y 3 de solo leer con su motivo (sucio, hibernación, el diario)"
else ko "el arranque con los discos NTFS no dice lo que debe (código $c): $(serie $S | grep -E '^  /|parado' | paste -sd '|' | cut -c1-600)"; fi
if hay $S "^ARCHIVOS: 7 discos de prueba (4 escritos); todo bien ([0-9]* pruebas)$" && hay $S "^Después de los archivos: 0 abiertos, [0-9]* nodos (los de antes: las raíces), el montón como antes$"; then
  ok "ARCHIVOS en NTFS: «$(serie $S | grep '^ARCHIVOS: 7' | cut -d';' -f2 | sed 's/^ //')» (la prueba entera de los archivos en los 4 de escribir; EROFS en los 3 de solo leer); después, 0 abiertos y el montón como antes"
else ko "ARCHIVOS en NTFS: $(serie $S | grep -E '^ARCHIVOS|MAL|^Después' | head -8 | paste -sd '|')"; fi
if hay $S "^NTFSPRB: /sata3p1: NTFS, motivo 4 (de solo leer)" && hay $S "^NTFSPRB: /sata4p1: NTFS, motivo 5 (de solo leer)" \
   && hay $S "^NTFSPRB: /sata5p1: NTFS, motivo 6 (de solo leer)" && hay $S "^NTFSPRB: /sata2p1: NTFS, motivo 0 (de leer y escribir)" \
   && [ "$(serie $S | grep -c '^  enorme.bin: escrito más allá de 4 GB$')" = 1 ] && [ "$(serie $S | grep -c '^  la prueba en /.*/Prueba NTFS: ')" = 4 ] \
   && hay $S "^NTFSPRB: 326 órdenes, 0 mal$" && hay $S "^NTFSPRB: todo bien ([0-9]* pruebas)$" && hay $S "^Programa «/NTFSPRB»: acaba con el código 0, como debe" \
   && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "NTFSPRB: «$(serie $S | grep '^NTFSPRB: todo bien' | cut -d' ' -f2-)»: los motivos por statfs (4, 5 y 6; 0 en los de escribir), 300 nombres largos, un hueco disperso, 6 y 7 GB, más allá de 4 GB en enorme.bin, carpetas, renombrar, borrar uno abierto, los errores; 326 órdenes al azar"
else ko "NTFSPRB: $(serie $S | grep -E '^NTFSPRB|MAL|parado' | head -12 | paste -sd '|' | cut -c1-900)"; fi
# los de solo leer, iguales octeto a octeto
if [ "$(md5sum "$N/w/sucio.img" "$N/w/hiberna.img" "$N/w/diario.img" | cut -d' ' -f1)" = "$(cat "$N/ro.md5")" ]; then
  ok "los 3 de solo leer (sucio, en hibernación, el diario a medias), iguales octeto a octeto (md5sum)"
else ko "un volumen de solo leer ha cambiado"; fi
# los escritos: los jueces (ntfsmira y ntfs-3g), y lo esperado
E="python3 -I $F/esperado64.py"
IGN=(--ignora '\Prueba de Hispa-64' --ignora '\ULTIMO.TXT' --ignora '\secreto cifrado.txt' --ignora '\punto de análisis.txt')
juez() {   # IMAGEN ESPERADO [más para compara]: los jueces y lo esperado (lo que ve ntfs-3g)
  local i=$1 e=$2; shift 2
  bash "$F/juez.sh" "$i" --inicio 2048 > "$i.salida" 2>&1 || return 1
  $E compara "$e" "$i.juez.ntfs3g" "${IGN[@]}" "$@" > "$i.compara" 2>&1
}
malos=""
$E hecho "$N/img/ntfs1.esp" "$N/ntfs1.esperado" && $E hecho "$N/img/ntfs4k.esp" "$N/ntfs4k.esperado" --sin-enorme \
  && $E hecho "$N/img/ntfs512.esp" "$N/ntfs512.esperado" --sin-enorme || malos="esperado64.py"
cat "$N/img/vacio.esp" "$P/azar.esp" > "$N/vacio.esperado"
juez "$N/w/ntfs1.img" "$N/ntfs1.esperado" || malos="$malos ntfs1"
juez "$N/w/ntfs4k.img" "$N/ntfs4k.esperado" || malos="$malos ntfs4k"
juez "$N/w/ntfs512.img" "$N/ntfs512.esperado" || malos="$malos ntfs512"
juez "$N/w/vacio.img" "$N/vacio.esperado" --ignora '\Prueba NTFS' || malos="$malos vacio"
if [ -z "$malos" ]; then
  ok "los 4 escritos, con los jueces: ntfsmira (limpios, 0 errores: $(grep -h '^ntfsmira' "$N"/w/*.img.juez | cut -d, -f3 | paste -sd ',' | sed 's/,/ y/g')), ntfsfix -n, ntfsresize --check y ntfs-3g (lo lee todo y ve lo mismo que ntfsmira)"
  ok "lo que ve ntfs-3g es lo esperado, archivo a archivo (CRC): $(tail -1 "$N"/w/ntfs1.img.compara | cut -d' ' -f1) en el de 4 K (también el de 7 GB y enorme.bin, escrito más allá de 4 GB), $(tail -1 "$N"/w/ntfs512.img.compara | cut -d' ' -f1) en el de 512, $(tail -1 "$N"/w/ntfs4k.img.compara | cut -d' ' -f1) en el de registros de 4 K, y lo de las 326 órdenes al azar ($(tail -1 "$N"/w/vacio.img.compara | cut -d' ' -f1) en el NVMe)"
else
  ko "los jueces o lo esperado:$malos: $(for f in "$N"/w/*.img.juez; do grep -h 'MAL\|no ve' "$f" | head -2; done | paste -sd '|' | cut -c1-400) $(cat "$N"/w/*.compara 2> /dev/null | grep -v '^[0-9]* archivos' | head -4 | paste -sd '|')"
fi
# lo que ve Hispa-64 (NTFSPRB arbol), lo mismo que lo esperado (los de más de 200 MB, sin el CRC)
serie $S | sed -n '/^ARBOL \/sata0p1$/,/^FIN ARBOL$/p' > "$N/h-sata0.a"
serie $S | sed -n '/^ARBOL \/nvme0p1$/,/^FIN ARBOL$/p' > "$N/h-nvme0.a"
serie $S | sed -n '/^ARBOL \/sata2p1$/,/^FIN ARBOL$/p' > "$N/h-sata2.a"
if $E compara "$N/ntfs1.esperado" "$N/h-sata0.a" "${IGN[@]}" --grandes-sin-crc > "$N/h-sata0.c" 2>&1 \
   && $E compara "$N/ntfs512.esperado" "$N/h-sata2.a" "${IGN[@]}" --grandes-sin-crc > "$N/h-sata2.c" 2>&1 \
   && $E compara "$N/vacio.esperado" "$N/h-nvme0.a" "${IGN[@]}" --ignora '\Prueba NTFS' > "$N/h-nvme0.c" 2>&1; then
  ok "lo que lee Hispa-64 (NTFSPRB arbol: los comprimidos LZNT1, los dispersos, los de muchos nombres), lo esperado: $(tail -1 "$N/h-sata0.c" | cut -d' ' -f1) + $(tail -1 "$N/h-sata2.c" | cut -d' ' -f1) + $(tail -1 "$N/h-nvme0.c" | cut -d' ' -f1) archivos"
else ko "lo que lee Hispa-64 no es lo esperado: $(cat "$N"/h-*.c | grep -v '^[0-9]* archivos' | head -5 | paste -sd '|')"; fi

# ---- 2. el corte de luz ----
# El controlador marca el volumen «sucio» antes de cambiar nada y lo limpia al
# acabar cada operación si no queda nada abierto para escribir (ntfses64.cas:
# ensucia y acaba). A mitad de una copia el volumen está, pues, unas veces
# sucio (un archivo abierto, una operación a medias) y otras limpio y entero
# (entre un archivo y el siguiente). Un corte «cuando caiga» (como se hacía:
# kill tras ver «cerrado 60» en el serie, unas décimas después) daba unas
# veces sucio y otras limpio, y alguna vez caía entre las dos escrituras de
# la marca (la MFT y $MFTMirr). Ahora se corta donde se sabe:
#   2 a. a medias de un archivo (NTFSPRB parado con él abierto): sucio;
#   2 b. entre dos archivos (parado sin nada abierto): limpio y entero;
#   2 c. en TODOS los puntos: QEMU apunta cada escritura de una copia entera
#        (blklogwrites) y cortes.py rehace el disco de después de cada una y
#        mira los invariantes; y con el orden de antes de la marca
#        («prueba=ntfsespejo»), cortes.py lo tiene que cazar.
NV="-machine q35 -smp 2 -drive file=$N/w/corte.img,if=none,id=n0,format=raw -device nvme,serial=ntfs,drive=n0"
# corta LÍNEA_DE_NTFSPRB SEÑAL: arranca la copia, espera la SEÑAL en el serie
# (NTFSPRB se queda parado tras decirla) y mata QEMU de golpe (kill -9 a su
# grupo, el suyo y nada más; nunca el 0 ni el 1). ¿Llegó la señal?
corta() {
  cp --sparse=always "$N/img/vacio.img" "$N/w/corte.img"
  S=$N/s2.txt
  # shellcheck disable=SC2086
  SIN_ARCHIVOS=1 corre "$S" "apagar escribir sinmusl sinacpica programa=/NTFSPRB" "$1\n" -- $NV &
  local q=$! G visto=1
  for _ in $(seq 1 6000); do hay $S "$2" && { visto=0; break; }; kill -0 $q 2> /dev/null || break; sleep 0.2; done
  sleep 1          # (parado: no escribe nada más; lo último mandado al disco, ya en la imagen)
  G=$(cat "$S.pgid" 2> /dev/null)
  if [ -n "$G" ] && [ "$G" -gt 1 ] 2> /dev/null && [ "$G" != "$$" ] && [ "$G" != "$(ps -o pgid= -p $$ | tr -d ' ')" ]; then kill -9 -- "-$G" 2> /dev/null
  else visto=1; kill -9 $q 2> /dev/null; fi       # (sin grupo propio que matar: no se ha cortado; se dice)
  wait $q 2> /dev/null
  return $visto
}
# otra_vez: arrancado otra vez con ese disco
otra_vez() {
  S=$N/s3.txt
  # shellcheck disable=SC2086
  SIN_ARCHIVOS=1 corre "$S" "apagar escribir sinmusl sinacpica programa=/NTFSPRB" "$1\n" -- $NV
}
# 2 a. a medias del archivo 60 (los 0..59, cerrados; el 60, abierto con su primera mitad)
corta "copia /nvme0p1 300 medias 60" "^NTFSPRB: a medias 60$"; visto=$?
k=$(serie $S | grep -o '^NTFSPRB: cerrado [0-9]*$' | tail -1 | grep -o '[0-9]*$')
$E copia 60 "$N/corte.esperado"
if [ $visto = 0 ] && [ "$k" = 59 ] && bash "$F/juez.sh" "$N/w/corte.img" --inicio 2048 --sucio-vale > "$N/corte.juez" 2>&1; then sano=1; else sano=0; fi
if [ $visto = 0 ] && [ "$k" = 59 ] && grep -qi "^ntfsmira: .*, sucio, " "$N/w/corte.img.juez.mira" \
   && grep -q "processed successfully" "$N/w/corte.img.juez.fix" && ! grep -qi "cruzad" "$N/w/corte.img.juez.mira" \
   && $E compara "$N/corte.esperado" "$N/w/corte.img.juez.ntfs3g" --ignora '\Copia\archivo 0060' --solo '\Copia\' > "$N/corte.compara" 2>&1; then
  ok "el corte de luz a medias de un archivo (QEMU matado de golpe con el archivo 60 de 300 abierto y a medio escribir): el volumen, sucio; ntfsfix lo procesa, ntfsmira sin clusters cruzados$([ $sano = 1 ] && echo ', sano del todo para los jueces'); los 60 ya cerrados, enteros (ntfs-3g)"
else ko "el corte de luz a medias (señal $visto, tras el $k): $(grep -h '^MAL\|^ntfsmira' "$N/w/corte.img.juez.mira" 2> /dev/null | head -4 | paste -sd '|') $(tail -2 "$N/w/corte.img.juez.fix" 2> /dev/null | paste -sd ' ') $(grep -v '^[0-9]* archivos' "$N/corte.compara" 2> /dev/null | head -3 | paste -sd '|')"; fi
# y arrancado otra vez: de solo leer (sucio), sin cambiar un octeto
antes=$(md5sum < "$N/w/corte.img")
otra_vez "ro /nvme0p1"; c=$?
if [ $c = 85 ] && hay $S "^  /nvme0p1: NTFS 3.1 .*; de solo leer: no se cerró bien (sucio): que lo revise Windows$" && hay $S "^NTFSPRB: /nvme0p1: motivo 4$" \
   && hay $S "^NTFSPRB: todo bien" && [ "$(md5sum < "$N/w/corte.img")" = "$antes" ]; then
  ok "después del corte a medias, Hispa-64 lo monta de solo leer («no se cerró bien (sucio): que lo revise Windows», motivo 4) y no cambia ni un octeto"
else ko "después del corte a medias: $(serie $S | grep -E '^  /nvme|^NTFSPRB|MAL' | paste -sd '|')"; fi
# 2 b. entre dos archivos (cerrado el 60; nada abierto): limpio y entero, con los 61
corta "copia /nvme0p1 300 entre 60" "^NTFSPRB: parado tras 60$"; visto=$?
$E copia 61 "$N/corte.esperado"
if [ $visto = 0 ] && bash "$F/juez.sh" "$N/w/corte.img" --inicio 2048 > "$N/corte.juez" 2>&1 && grep -q "^ntfsmira: .*, limpio, 0 errores" "$N/w/corte.img.juez.mira" \
   && $E compara "$N/corte.esperado" "$N/w/corte.img.juez.ntfs3g" --solo '\Copia\' > "$N/corte.compara" 2>&1; then
  ok "el corte de luz entre dos archivos (QEMU matado de golpe tras cerrar el 60, sin nada abierto): el volumen, limpio y entero para los jueces (ntfsmira con 0 errores y \$MFTMirr igual, ntfsfix -n, ntfsresize --check, ntfs-3g); los 61 cerrados, enteros y ni uno más"
else ko "el corte de luz entre dos archivos (señal $visto): $(grep -h '^MAL\|^ntfsmira' "$N/w/corte.img.juez.mira" 2> /dev/null | head -4 | paste -sd '|') $(tail -3 "$N/corte.juez" 2> /dev/null | paste -sd ' ') $(grep -v '^[0-9]* archivos' "$N/corte.compara" 2> /dev/null | head -3 | paste -sd '|')"; fi
# y arrancado otra vez: de leer y escribir (estaba limpio), y Hispa-64 lee los 61
otra_vez "arbol /nvme0p1"; c=$?
serie $S | sed -n '/^ARBOL \/nvme0p1$/,/^FIN ARBOL$/p' > "$N/h-corte.a"
if [ $c = 85 ] && hay $S "^  /nvme0p1: NTFS 3.1 .*; de leer y escribir$" \
   && $E compara "$N/corte.esperado" "$N/h-corte.a" --solo '\Copia\' > "$N/h-corte.c" 2>&1; then
  ok "después del corte entre dos archivos, Hispa-64 lo monta de leer y escribir (estaba limpio) y lee los 61 archivos, enteros"
else ko "después del corte entre dos archivos (código $c): $(serie $S | grep -E '^  /nvme|MAL' | paste -sd '|') $(grep -v '^[0-9]* archivos' "$N/h-corte.c" 2> /dev/null | head -3 | paste -sd '|')"; fi
# 2 c. en todos los puntos: cada escritura de una copia de CORTES_N archivos,
# apuntada por QEMU (blklogwrites); cortes.py corta después de cada una
CN=${CORTES_N:-6}
# apunta LÍNEA_DEL_NÚCLEO: la copia entera sobre corte.img, apuntada en corte.log
apunta_copia() {
  cp --sparse=always "$N/img/vacio.img" "$N/w/corte.img"
  rm -f "$N/w/corte.log"; truncate -s 1G "$N/w/corte.log"
  S=$N/s4.txt
  SIN_ARCHIVOS=1 corre "$S" "apagar escribir sinmusl sinacpica programa=/NTFSPRB $1" "copia /nvme0p1 $CN\n" -- -machine q35 -smp 2 \
    -drive driver=blklogwrites,file.driver=file,file.filename="$N/w/corte.img",log.driver=file,log.filename="$N/w/corte.log",if=none,id=n0 -device nvme,serial=ntfs,drive=n0
}
if qemu-system-x86_64 -drive driver=blklogwrites,help 2>&1 | grep -q 'must be specified'; then
  apunta_copia ""; c=$?
  if [ $c = 85 ] && hay $S "^NTFSPRB: cerrado $((CN - 1))$" \
     && nice python3 -I "$F/cortes.py" "$N/img/vacio.img" "$N/w/corte.log" "$N/cortes" "$CN" --inicio 2048 > "$N/cortes.txt" 2>&1; then
    ok "el corte de luz en todos los puntos: $(tail -1 "$N/cortes.txt" | sed 's/^CORTES: //; s/; 0 mal$//') de 64 KB; en cada uno, limpio = entero para los jueces, sucio = sin daño y ntfsfix lo arregla, lo ya cerrado no se pierde, y la MFT nunca dice «limpio» con \$MFTMirr distinto"
  else ko "el corte de luz en todos los puntos (código $c): $(grep '^MAL' "$N/cortes.txt" 2> /dev/null | head -4 | paste -sd '|' | cut -c1-700) $(tail -1 "$N/cortes.txt" 2> /dev/null)"; fi
  # el orden de antes de la marca (la MFT antes que $MFTMirr también al limpiar): cortes.py lo caza
  apunta_copia "prueba=ntfsespejo"; c=$?
  nice python3 -I "$F/cortes.py" "$N/img/vacio.img" "$N/w/corte.log" "$N/cortes-m" "$CN" --inicio 2048 --solo-orden > "$N/cortes-m.txt" 2>&1; cm=$?
  if [ $c = 85 ] && [ $cm = 1 ] && grep -q "^MAL en el corte [0-9]* .*: la MFT dice «limpio» y \$MFTMirr «sucio»$" "$N/cortes-m.txt"; then
    ok "con el orden de antes de la marca de sucio («prueba=ntfsespejo»: la MFT antes que \$MFTMirr también al limpiar), cortes.py lo caza: «$(grep -m1 '^MAL en el corte' "$N/cortes-m.txt" | cut -c1-160)»"
  else ko "con el orden de antes de la marca («prueba=ntfsespejo»), cortes.py no lo caza (código $c, cortes.py $cm): $(tail -2 "$N/cortes-m.txt" 2> /dev/null | paste -sd '|' | cut -c1-400)"; fi
  rm -f "$N/w/corte.log"
else
  echo "  (este QEMU no tiene blklogwrites: sin el corte en todos los puntos)"
fi
rm -f "$N"/w/*.img "$N"/img/*.img
fin_
