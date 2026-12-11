#!/bin/bash
# Hispa-DOS - los medios para arrancar Hispa-486 desde una tarjeta CF por la
# ranura PCMCIA (docs/PCMCIA.md):
#   build/pcmcia-disquete.img   el disquete de arranque: su sector de arranque
#                               carga PCMBOOT.SYS (la tarjeta como disco 80h y
#                               a arrancar de ella); si no puede, Hispa-DOS
#                               del disquete con HSPPCM.SYS y el informe
#   build/hispa486-cf.img       Hispa-486 instalado (INSTALAR, en QEMU, desde
#                               build/hispa486-usb.img) en una «CF» de CFMB
#                               MiB (900 por omisión: cabe en cualquier CF de
#                               1 GB), con PCMCIA /INFORME en el AUTOEXEC.BAT
#   build/hispa486-cf.zip       la misma, comprimida (balenaEtcher la graba
#                               tal cual)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Lo llama «make pcmcia-medios» (después de pcmcia y usb486). QEMU va con
# «timeout» en su propio grupo de procesos: nada queda vivo.
#   uso: mkpcmcia.sh [disquete|todo]     (por omisión, todo)
set -u
QUE=${1:-todo}
cd "$(dirname "$0")/.."
B=${B:-build}
CFMB=${CFMB:-900}
export MTOOLS_SKIP_CHECK=1
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
# (auditoría 02/12/2026) cualquier mcopy o mmd que falle para aquí: un medio a
# medias no se deja (antes salía incompleto y sin aviso)
A_MEDIAS=
fallo() { echo "mkpcmcia: $*" >&2; [ -n "$A_MEDIAS" ] && rm -f "$A_MEDIAS"; exit 1; }
for f in bootpcm.bin PCMBOOT.SYS KERNEL.SYS COMMAND.COM HSPPCM.SYS PCMCIA.COM KEYB.COM UNIDADES.COM EDIT.COM; do
  [ -s "$B/$f" ] || fallo "falta $B/$f (make pcmcia usb486)"
done
# texto del proyecto (UTF-8, LF) a texto de DOS (CP437, CR LF)
dos() { python3 -I -c 'import sys; t = open(sys.argv[1], encoding="utf-8").read().replace("\r\n", "\n").replace("\n", "\r\n"); open(sys.argv[2], "wb").write(t.encode("cp437"))' "$1" "$2"; }

# ---- 1) el disquete ----
F=$B/pcmcia-disquete.img
rm -f "$F"
A_MEDIAS=$F
mformat -C -f 1440 -v PCMCIA486 -B "$B/bootpcm.bin" -i "$F" :: || fallo "mformat del disquete"
mcopy -i "$F" "$B/PCMBOOT.SYS" ::PCMBOOT.SYS || fallo "mcopy PCMBOOT.SYS"
mcopy -i "$F" "$B/KERNEL.SYS" ::KERNEL.SYS || fallo "mcopy KERNEL.SYS"
mcopy -i "$F" "$B/COMMAND.COM" ::COMMAND.COM || fallo "mcopy COMMAND.COM"
for x in CONFIG.SYS AUTOEXEC.BAT LEEME.TXT PRUEBA.BAT; do
  dos "sistema/pcmcia/$x" "$T/$x" || fallo "sistema/pcmcia/$x a texto de DOS"
  mcopy -i "$F" "$T/$x" "::$x" || fallo "mcopy $x"
done
mmd -i "$F" ::HISPADOS || fallo "mmd HISPADOS"
mcopy -i "$F" "$B/HSPPCM.SYS" ::HISPADOS/HSPPCM.SYS || fallo "mcopy HSPPCM.SYS"
mcopy -i "$F" "$B/PCMCIA.COM" ::HISPADOS/PCMCIA.COM || fallo "mcopy PCMCIA.COM"
mcopy -i "$F" "$B/KEYB.COM" ::HISPADOS/TECLADO.COM || fallo "mcopy TECLADO.COM"
mcopy -i "$F" "$B/UNIDADES.COM" ::HISPADOS/UNIDADES.COM || fallo "mcopy UNIDADES.COM"
mcopy -i "$F" "$B/EDIT.COM" ::HISPADOS/EDITAR.COM || fallo "mcopy EDITAR.COM"
if [ -f sistema/ALIAS.INI ]; then
  mcopy -i "$F" sistema/ALIAS.INI ::HISPADOS/ALIAS.INI || fallo "mcopy ALIAS.INI"
fi
A_MEDIAS=
echo "mkpcmcia: $F"

[ "$QUE" = disquete ] && exit 0

# ---- 2) la CF: Hispa-486 instalado por INSTALAR en QEMU ----
[ -s "$B/hispa486-usb.img" ] || fallo "falta $B/hispa486-usb.img (make usb486)"
CF=$B/hispa486-cf.img
U=$T/usb.img
cp "$B/hispa486-usb.img" "$U"
tests/tools/sinmenu.sh "$U" || fallo "sinmenu.sh"
rm -f "$CF"
A_MEDIAS=$CF
truncate -s ${CFMB}M "$CF"
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.3}"; }
tecla() { local k; for k in "$@"; do mon "sendkey $k" 0.3; done; }
send() { printf '%s\r' "$1"; sleep "${2:-1.5}"; }
# salir de Hispa Ventanas por el menú Inicio (como tests/run_imagen486_tests.sh)
salir() { tecla ctrl-esc; sleep 1; tecla up; sleep 0.4; tecla ret; sleep 2; tecla down down; sleep 0.4; tecla ret; sleep 5; }
{ sleep 25; salir
  send 'ECHO =I1=' 1
  send 'INSTALL' 4
  send 'S' 4                # crear la partición con todo el disco
  # FAT16 (sin la «compatibilidad con discos grandes»: solo lo pregunta con
  # 512 MB o más, BIG_MIN de utils/fdisk.asm)
  [ "$CFMB" -ge 512 ] && send 'N' 4
  send 'S' 6                # darle formato e instalar
  sleep 45
  send 'ECHO =I2=' 2
  mon quit; } | setsid timeout 300 qemu-system-i386 -display none -serial stdio -monitor unix:$T/mon,server,nowait \
      -parallel none -m 32 -no-reboot -drive file="$U",format=raw,if=ide,index=0 \
      -drive file="$CF",format=raw,if=ide,index=1 -boot c > $T/inst.log 2>&1
tr -d '\r' < $T/inst.log | iconv -f CP437 -t UTF-8 -c > $T/inst.txt
grep -qF "Hispa-DOS instalado en la unidad C:" $T/inst.txt || { tail -40 $T/inst.txt >&2; fallo "INSTALAR no ha terminado (arriba, lo último)"; }
# la partición: donde la deje PARTIR (sector 63)
OFF=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 0x1C6)[0]*512)' "$CF")
P="$CF@@$OFF"
mdir -a -i "$P" ::KERNEL.SYS > /dev/null 2>&1 || fallo "la CF no tiene KERNEL.SYS"
for f in HSPPCM.SYS PCMCIA.COM; do
  mdir -a -i "$P" ::HISPADOS/$f > /dev/null 2>&1 || fallo "la CF no tiene \\HISPADOS\\$f"
done
# el informe de la tarjeta al arrancar (solo dice algo si se arrancó de ella
# o con HSPPCM): antes del escritorio
mtype -i "$P" ::AUTOEXEC.BAT > $T/a.bat
python3 -I - "$T/a.bat" <<'EOF' || fallo "AUTOEXEC.BAT de la CF: no está la línea de VENTANAS"
import sys
p = sys.argv[1]
t = open(p, 'rb').read().decode('cp437')
lineas = t.split('\r\n')
for i, l in enumerate(lineas):
    if l.upper().endswith('\\HISPADOS\\VENTANAS'):
        lineas[i:i] = ['REM [PCMCIA] el informe de la tarjeta CF (PCMCIA.TXT): solo si se ha',
                       'REM arrancado de ella (disquete PCMCIA) o con HSPPCM.SYS',
                       '%ARRANQUE%\\HISPADOS\\PCMCIA /INFORME /CALLA']
        break
else:
    sys.exit(1)
open(p, 'wb').write('\r\n'.join(lineas).encode('cp437'))
EOF
mcopy -o -i "$P" $T/a.bat ::AUTOEXEC.BAT || fallo "mcopy AUTOEXEC.BAT a la CF"
dos sistema/pcmcia/LEEME.TXT $T/l.txt || fallo "LEEME.TXT a texto de DOS"
mcopy -o -i "$P" $T/l.txt ::PCMCIA.LEE || fallo "mcopy PCMCIA.LEE a la CF"
A_MEDIAS=
rm -f "$B/hispa486-cf.zip"
(cd "$B" && zip -q -9 hispa486-cf.zip hispa486-cf.img) || fallo "zip"
echo "mkpcmcia: $CF ($CFMB MiB, partición en $OFF) y $B/hispa486-cf.zip ($(stat -c %s "$B/hispa486-cf.zip") octetos)"
