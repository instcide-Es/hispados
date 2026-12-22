# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_grandes.sh - (ARCHIVOS GRANDES, 0.8.29) la parte 82 de pruebas.sh
# (SOLO=grandes), que lee este archivo («.»): la función parte_grandes, con
# los ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# Lo que le pasó a Carlos el 13/12/2026 con la 0.8.27 en VirtualBox: el
# instalador «repack» de su Half-Life (Inno + ISDone + unarc.dll de FreeArc +
# CLS-LOLZ.DLL, desde el CD D:) llegaba al 50 % en 25 minutos y fallaba con
# «Unable to read data! Unarc.dll returned an error code: -6» y luego
# 0xc0000005 en UNARC.DLL al leer de 0xffffffff. Sus .arc miden 2,6 GB y 1,4
# GB: el de 2,6 GB pasaba de 2 GB, y MSVCRT (_filelengthi64, _lseeki64) y
# KERNEL32 (SetFilePointer sin su parte alta, GetFileSizeEx con signo, el
# núcleo tomando más de 2 GB desde el principio por «antes del principio»)
# lo llevaban en 32 bits con signo. Se prueba:
#   1. GRANDE.EXE (tests/juegos/grande.c) con un archivo de 2.806.164.382
#      octetos (el tamaño del de Carlos; GRANDES_TAM para otro) con marcas
#      en 0, justo antes y después de 2 GB, en 2,5 GB y al final: cada
#      función de KERNEL32 y de MSVCRT que mueve, mide o lee, desde el disco
#      (FAT32, IDE), desde un CD en el IDE (como VirtualBox) y desde un CD
#      en una controladora SATA (AHCI).
#   2. Con la unarc.dll de verdad (tests/thirdparty/fetch_repack.sh) y un
#      .arc de más de 2 GB (haz_arc_grande.py con --relleno: GRANDES_ARC_MB,
#      2700 si no se dice), extraído entero desde el CD del IDE y desde el
#      disco: todos los archivos con su CRC y ni una excepción en WIN32.LOG.
#      Con KVM (si /dev/kvm se puede abrir), como VirtualBox.
# Es una prueba LARGA y gasta disco (unos 6 GB a la vez, en GRANDES_DIR o
# en $P): solo corre con SOLO=grandes o GRANDES=1, no en la batería entera.
# Necesita python3, mtools, mkfs.fat y xorriso.

parte_grandes() {
echo "== Hispa-Pentium: los archivos de más de 2 GB (ARCHIVOS GRANDES, 0.8.29) =="
if [ "${SOLO08:-}" != grandes ] && [ -z "${GRANDES:-}" ]; then
  echo "  (prueba larga: solo con SOLO=grandes o GRANDES=1)"
  return
fi
local X=${GRANDES_DIR:-$P}/grandes D=$AQUI/../tests/thirdparty/dl/repack
local TAM=${GRANDES_TAM:-2806164382} kvm= v n mal t0 t1
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
[ -r /dev/kvm ] && [ -w /dev/kvm ] && kvm=-enable-kvm
if ! bash $AQUI/nucleo32/win32/disco.sh $X/d.img > $X/disco.txt 2>&1 || ! bash $AQUI/nucleo32/win32/juegos.sh $X/jp > $X/jp.txt 2>&1; then
  ko "(GRANDES) no se hacen el disco o los programas de prueba: $(tail -3 $X/disco.txt $X/jp.txt | tr '\n' ' ')"
  return
fi
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "(GRANDES) semilla.cas no compila"; return; }
mmd -i $X/d.img ::JUEGOS
mcopy -s -i $X/d.img $X/jp/* ::JUEGOS/
# el archivo grande: ceros (un archivo «con huecos») y las marcas de grande.c
python3 -I - $X/GRANDE.BIN $TAM <<'EOF'
import sys
ruta, tam = sys.argv[1], int(sys.argv[2])
with open(ruta, 'wb') as f:
    f.truncate(tam)
    for p in sorted({0, 0x7FFFFFF0, 0x80000000, 0x80001000, tam - 16} | ({0xA0000000} if tam >= 0xA0000010 else set())):
        f.seek(p)
        f.write(b'HISPA@%010x' % p)
EOF
# un disco FAT32 con sitio para lo que lleve: el de las pruebas de Windows, copiado
grande_disco() {   # imagen megas
  rm -f $1; truncate -s ${2}M $1; mkfs.fat -F 32 -n HISPA $1 > /dev/null
  rm -rf $X/gd; mkdir -p $X/gd
  mcopy -s -i $X/d.img '::*' $X/gd/ && mcopy -s -i $1 $X/gd/* :: && rm -rf $X/gd
}
grande_mira() {   # sesión qué
  tr -d '\r' < $1 | grep -v '^\[w32\]' > $1.txt
  S=$1.txt
  n=$(grep -c "^grande: .* bien (" $S); mal=$(grep -c "^grande: .* MAL (" $S)
  if grep -q "^grande: $n bien, 0 mal$" $S && [ "$n" -ge 20 ]; then ok "(GRANDES) $2: las $n comprobaciones de GRANDE.EXE (KERNEL32 y MSVCRT con un archivo de $TAM octetos)"
  else ko "(GRANDES) $2: $n bien, $mal mal:"; grep "^grande: .* MAL\|^grande: no se abre\|excepción\|\*\*\*" $S | head -12 | sed 's/^/        /'; fi
}
# ---- 1. GRANDE.EXE: en el disco (FAT32), en un CD del IDE y en uno de SATA ----
# (JUNTA-0831) antes de teclear se espera al intérprete («Escriba AYUDA»): con el disco de casi 3 GB el
# arranque tarda más que la espera fija de probar.sh, y desde la rama del Chromebook el núcleo prepara el
# 8042 al arrancar sin escritorio (Raton.prepara_solo_teclado, que vacía lo que hubiera): lo tecleado antes
# de tiempo se perdía y la prueba daba «0 bien, 0 mal» (en el equipo de verdad nadie teclea ahí)
grande_disco $X/g.img $((TAM / 1048576 + 300))
mcopy -i $X/g.img $X/GRANDE.BIN ::GRANDE.BIN
DISCO=$X/g.img ARRANQUE=ordenes MODULOS= MEMORIA=256 QEMU_MAS="$kvm -smp 1" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 180 1 Escriba AYUDA" ":pausa 1" "cd \\JUEGOS" "GRANDE C:\\GRANDE.BIN $TAM" ":hasta 300 1 ^grande: [0-9]* bien" > $X/fat.sal 2>&1
grande_mira $X/fat.sal "en el disco (FAT32, IDE)"
rm -f $X/g.img
rm -rf $X/cdr; mkdir -p $X/cdr; mv $X/GRANDE.BIN $X/cdr/
xorriso -as mkisofs -quiet -J -V GRANDE -o $X/g.iso $X/cdr > $X/iso.txt 2>&1 || { ko "(GRANDES) no se hace el CD: $(tail -1 $X/iso.txt)"; return; }
rm -rf $X/cdr
DISCO=$X/d.img ARRANQUE=ordenes MODULOS= MEMORIA=256 \
  QEMU_MAS="$kvm -smp 1 -drive id=cd,file=$X/g.iso,media=cdrom,if=none,readonly=on -device ide-cd,drive=cd,bus=ide.1,unit=0" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 180 1 Escriba AYUDA" ":pausa 1" "cd \\JUEGOS" "GRANDE D:\\GRANDE.BIN $TAM" ":hasta 300 1 ^grande: [0-9]* bien" > $X/cdide.sal 2>&1
grande_mira $X/cdide.sal "en un CD (ISO 9660 y Joliet) del IDE, como VirtualBox${kvm:+, con KVM}"
DISCO=$X/d.img ARRANQUE=ordenes MODULOS= MEMORIA=256 \
  QEMU_MAS="$kvm -smp 1 -device ahci,id=ahci -drive id=cd,file=$X/g.iso,media=cdrom,if=none,readonly=on -device ide-cd,drive=cd,bus=ahci.0" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 180 1 Escriba AYUDA" ":pausa 1" "cd \\JUEGOS" "GRANDE D:\\GRANDE.BIN $TAM" ":hasta 300 1 ^grande: [0-9]* bien" > $X/cdsata.sal 2>&1
grande_mira $X/cdsata.sal "en un CD de una controladora SATA (AHCI)${kvm:+, con KVM}"
rm -f $X/g.iso
# ---- 2. la unarc.dll de verdad con un .arc de más de 2 GB ----
if [ ! -f $D/unarc.dll ] || ! python3 -I -c "import lzma" 2>/dev/null; then
  echo "  (sin la unarc.dll de FreeArc o sin el lzma de Python: tests/thirdparty/fetch_repack.sh)"
  rm -rf $X; return
fi
local R=${GRANDES_ARC_MB:-2700} MBA
python3 -I $AQUI/../tests/juegos/repack/haz_arc_grande.py $X/G.ARC 8 --lista $X/g.txt --relleno $R > $X/haz.txt 2>&1 || { ko "(GRANDES) no se hace el .arc: $(tail -2 $X/haz.txt)"; return; }
MBA=$(( $(stat -c %s $X/G.ARC) / 1048576 ))
grande_extrae() {   # sesión qué (con la imagen $X/g.img ya hecha; S queda en la sesión)
  tr -d '\r' < $1 | grep -v '^\[w32\]' > $1.txt
  S=$1.txt
  mira "(GRANDES) la unarc.dll de FreeArc extrae el .arc de $MBA MB $2" "^isd_extrae: 0$" "^arc_resultado: 0$"
  local nom tam c n=0 mal=0
  while read -r nom tam c; do
    n=$((n + 1))
    v=$(mtype -i $X/g.img "::GRANDE/$(echo "$nom" | tr '\\' /)" 2>/dev/null | python3 -I -c "
import sys, zlib
c, n = 0, 0
while True:
    b = sys.stdin.buffer.read(1 << 20)
    if not b: break
    c = zlib.crc32(b, c); n += len(b)
print('%d %08x' % (n, c & 0xffffffff))")
    [ "$v" = "$tam $c" ] || { mal=$((mal + 1)); echo "        $nom: $v (debía ser $tam $c)"; }
  done < $X/g.txt
  if [ $n -gt 0 ] && [ $mal = 0 ]; then ok "(GRANDES) $2: los $n archivos extraídos, con su tamaño y su CRC"; else ko "(GRANDES) $2: $mal de $n archivos extraídos mal o que faltan"; fi
  if ! mtype -i $X/g.img ::USUARIOS/USUARIO/WIN32.LOG 2>/dev/null | LC_ALL=C grep -aq "EXCEPCI.\{1,2\}N SIN MANEJADOR"; then ok "(GRANDES) $2: ni una excepción sin manejador en WIN32.LOG"
  else ko "(GRANDES) $2: WIN32.LOG: $(mtype -i $X/g.img ::USUARIOS/USUARIO/WIN32.LOG | LC_ALL=C grep -a "EXCEPCI" | head -2 | tr '\n' ' ')"; fi
  v=$(sed -n 's/^isd_tiempo: \([0-9]*\) ms.*/\1/p' $S | tail -1)
  [ -n "$v" ] && echo "        ($2: $(python3 -I -c "print('%.1f MB/s, %d s' % ($MBA * 1000.0 / max($v, 1), $v // 1000))"))"
}
# desde el CD del IDE (lo de Carlos: el instalador en D:)
rm -rf $X/cdr; mkdir -p $X/cdr; mv $X/G.ARC $X/cdr/
xorriso -as mkisofs -quiet -J -V REPACK -o $X/g.iso $X/cdr > $X/iso.txt 2>&1 || { ko "(GRANDES) no se hace el CD del .arc: $(tail -1 $X/iso.txt)"; return; }
grande_disco $X/g.img $((MBA + 600))
mmd -i $X/g.img ::JUEGOS/RPKG
mcopy -o -i $X/g.img $X/jp/RPK/ISDPRUE.DLL $D/unarc.dll ::JUEGOS/RPKG/
t0=$(date +%s)
ESCRIBE=1 DISCO=$X/g.img ARRANQUE=ordenes MODULOS= MEMORIA=1024 \
  QEMU_MAS="$kvm -smp 1 -drive id=cd,file=$X/g.iso,media=cdrom,if=none,readonly=on -device ide-cd,drive=cd,bus=ide.1,unit=0" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 180 1 Escriba AYUDA" ":pausa 1" "cd \\JUEGOS" "REPACK /ARC C:\\JUEGOS\\RPKG D:\\G.ARC C:\\GRANDE" ":hasta ${GRANDES_TOPE:-3600} 1 ^isd_tiempo:" > $X/arccd.sal 2>&1
t1=$(date +%s)
grande_extrae $X/arccd.sal "desde un CD del IDE${kvm:+ con KVM} ($((t1 - t0)) s la sesión)"
rm -f $X/g.img $X/g.iso
# desde el disco (FAT32)
grande_disco $X/g.img $((MBA * 2 + 600))
mmd -i $X/g.img ::JUEGOS/RPKG
mcopy -o -i $X/g.img $X/jp/RPK/ISDPRUE.DLL $D/unarc.dll ::JUEGOS/RPKG/
mcopy -i $X/g.img $X/cdr/G.ARC ::G.ARC
rm -rf $X/cdr
t0=$(date +%s)
ESCRIBE=1 DISCO=$X/g.img ARRANQUE=ordenes MODULOS= MEMORIA=1024 QEMU_MAS="$kvm -smp 1" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 180 1 Escriba AYUDA" ":pausa 1" "cd \\JUEGOS" "REPACK /ARC C:\\JUEGOS\\RPKG C:\\G.ARC C:\\GRANDE" ":hasta ${GRANDES_TOPE:-3600} 1 ^isd_tiempo:" > $X/arcdisco.sal 2>&1
t1=$(date +%s)
grande_extrae $X/arcdisco.sal "desde el disco (FAT32, IDE)${kvm:+ con KVM} ($((t1 - t0)) s la sesión)"
rm -rf $X
}
