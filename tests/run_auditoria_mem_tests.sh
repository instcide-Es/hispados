#!/bin/bash
# [AUDITORIA-DOS] Medidas de la auditoría (docs/AUDITORIA-DOS.md): memoria
# convencional libre, memoria superior y lo que ocupa cada residente (MEM y
# MEM /C) con las configuraciones del disquete de uso, y las estructuras
# internas del DOS tal como las ve un programa (AUDITA.COM: lista de listas,
# SDA, SFT, CDS, INT 2Fh...). No falla por las cifras: las apunta (son las
# metas M2 y M3 del documento); solo falla si un caso no llega al indicador.
#   limpio   sin CONFIG.SYS ni AUTOEXEC.BAT (F5)
#   xms      HSPXMS + DOS=HIGH y nada más
#   normal   la opción «Normal» del menú, tal cual
#   juegos   la opción «Juegos» del menú, tal cual
#   red      «Normal» + HSPRED /AUTO con una RTL8139
#   umb      «Normal» con HSPEMM, DOS=HIGH,UMB y todo en alto (DEVICEHIGH/LH):
#            lo más parecido a un MS-DOS 6.22 «bien configurado»
# Uso: tests/run_auditoria_mem_tests.sh [imagen-de-uso] [caso]
# Audit measurements: free conventional memory per configuration and DOS
# internal structures as seen by a program.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados-disquete.img}
SOLO=${2:-}
B=$(dirname "$IMG")
AUD=$B/AUDITA.COM
for f in $IMG $AUD; do
  [ -f $f ] || { echo "== Hispa-DOS auditoría: memoria =="; echo "  FAIL falta $f (make para-pruebas)"; exit 1; }
done
export MTOOLS_SKIP_CHECK=1
P='A:\>'
fail=0
veces() { grep -aoF -- "$1" $T/log 2>/dev/null | wc -l; }
espera() {
  local n=${2:-1} m=${3:-900} i=0
  while [ "$(veces "$1")" -lt "$n" ] && [ $i -lt $m ]; do sleep 0.1; i=$((i + 1)); done
  [ $i -lt $m ]
}
orden() {
  local n=$(veces "$P")
  printf '%s\r' "$1" >&3
  espera "$P" $((n + 1)) ${2:-900}
}
# caso nombre bloque-del-menú [config.sys] [autoexec.bat] [opciones de qemu]
caso() {
  local nom=$1 blq=$2 cfg=${3:-} aut=${4:-} qop=${5:-}
  [ -z "$SOLO" ] || [ "$SOLO" = "$nom" ] || return 0
  T=$(mktemp -d)
  cp $IMG $T/f.img
  if [ "$blq" = - ]; then
    printf '%b' "$cfg" > $T/CONFIG.SYS
    printf '%b' "$aut" > $T/AUTOEXEC.BAT
    mcopy -o -i $T/f.img $T/CONFIG.SYS $T/AUTOEXEC.BAT ::
  else
    tests/tools/sinmenu.sh $T/f.img $blq
    if [ -n "$cfg" ]; then        # sed sobre el CONFIG.SYS del disquete
      mtype -i $T/f.img ::CONFIG.SYS | sed -e "$cfg" > $T/CONFIG.SYS
      mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
    fi
    if [ -n "$aut" ]; then        # sed sobre el AUTOEXEC.BAT
      mtype -i $T/f.img ::AUTOEXEC.BAT | sed -e "$aut" > $T/AUTOEXEC.BAT
      mcopy -o -i $T/f.img $T/AUTOEXEC.BAT ::AUTOEXEC.BAT
    fi
  fi
  mcopy -o -i $T/f.img $AUD ::AUDITA.COM
  mkfifo $T/in
  QEMU_AUDIO_DRV=none qemu-system-i386 -display none -serial stdio -monitor none -parallel none \
      -vga std -m 32 -audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0 $qop \
      -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot < $T/in > $T/log 2>&1 &
  QP=$!
  exec 3> $T/in
  if espera "$P" 1 1500; then
    orden "MEM"
    orden "MEM /C"
    orden "A:\\AUDITA"
    ok=1
  else ok=0; fi
  exec 3>&-
  sleep 0.3
  kill $QP 2>/dev/null
  wait $QP 2>/dev/null
  tr -d '\r' < $T/log | iconv -f CP437 -t UTF-8 -c > $T/log.txt
  mkdir -p ${SALIDA:-/tmp}/auditoria-mem
  cp $T/log.txt ${SALIDA:-/tmp}/auditoria-mem/$nom.txt
  echo "== Hispa-DOS auditoría: memoria ($nom) =="
  if [ $ok = 1 ]; then
    local lib may umb
    lib=$(awk '/memoria convencional en total/{getline; print; exit}' $T/log.txt | tr -dc '0-9')
    may=$(grep -a "Mayor bloque" $T/log.txt | head -1 | sed 's/.*bloque[^0-9]*//' | tr -dc '0-9')
    umb=$(grep -a "memoria superior (UMB) en total" $T/log.txt | head -1 | tr -dc '0-9')
    echo "  OK   libre ${lib:-?} octetos ($(( ${lib:-0} / 1024 )) KB); mayor bloque ${may:-?}; UMB en total ${umb:-0}"
    awk '/Programas en la memoria (convencional|superior)/{p=1} p && /^  [A-Z]/{print "       " $0} /Bloques libres/{p=0}' $T/log.txt | head -30
  else
    echo "  FAIL no llega al indicador"; fail=1; tail -20 $T/log.txt
  fi
  rm -rf $T
}

caso limpio - '' ''
caso xms - 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDOS=HIGH\r\nFILES=30\r\nBUFFERS=20\r\nLASTDRIVE=Z\r\n' '@ECHO OFF\r\nPATH A:\\HISPADOS\r\n'
caso normal NORMAL
caso juegos JUEGOS
caso red NORMAL '' 's/^REM A:.HISPADOS.HSPRED \/AUTO/A:\\HISPADOS\\HSPRED \/AUTO/' '-netdev user,id=n0 -device rtl8139,netdev=n0'
# «Normal» con todo en alto: HSPEMM delante, DOS=HIGH,UMB, DEVICEHIGH y LH
caso umb NORMAL '/^\[normal\]/a DEVICE=A:\\HISPADOS\\HSPEMM.SYS NOEMS\r
s/^DOS=HIGH\r*$/DOS=HIGH,UMB\r/
/^\[normal\]/,/^\[juegos\]/s/^DEVICE=A:.HISPADOS.HSPCD/DEVICEHIGH=A:\\HISPADOS\\HSPCD/
/^\[normal\]/,/^\[juegos\]/s/^DEVICE=A:.HISPADOS.HSPUSB/DEVICEHIGH=A:\\HISPADOS\\HSPUSB/' \
  's/^TECLADO SP/LH TECLADO SP/
s/^A:.HISPADOS.HSPRATON/LH A:\\HISPADOS\\HSPRATON/
s/^A:.HISPADOS.HSPJOY/LH A:\\HISPADOS\\HSPJOY/
s/^A:.HISPADOS.HSPSND \/VOL/LH A:\\HISPADOS\\HSPSND \/VOL/'
exit $fail
