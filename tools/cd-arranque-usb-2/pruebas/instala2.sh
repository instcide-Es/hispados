#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# instala2.sh: instalar JUNTO A WINDOWS XP, en QEMU (sin pantalla). El disco
# (6 GB) lleva una partición NTFS desde el sector 63 (como las hace el XP) de
# 3 GB, activa, con un sector de arranque que dice «ARRANCA-XP» por la serie,
# y el resto sin particionar.
#  1. el instalador ofrece «Instalar en el espacio sin usar» y, con INTRO
#     (sin letras ni confirmaciones de borrar), instala ahí;
#  2. la partición del XP y su sector de arranque quedan como estaban, y la
#     firma del disco también;
#  3. el disco arranca Hispa-Pentium (por omisión);
#  4. y con la última entrada del menú, «El sistema que ya estaba en el
#     disco», arranca el «XP».
# En pruebas/trabajo: cdusb2.iso (o $CD). Deja INSTALA2.txt.
set -u
AQUI=$(dirname "$(readlink -f "$0")")
cd $AQUI/trabajo
M="python3 -I $AQUI/mon.py"
serie() { tr -d '\r' < $1.sal | iconv -f CP437 -t UTF-8 2> /dev/null; }
ok() { echo "BIEN  $1"; }
mal() { echo "MAL   $1"; }
espera() {
  local i
  for i in $(seq 1 $(($3 * 2))); do [ "$(grep -a -c -F "$2" $1.sal 2> /dev/null || echo 0)" -ge ${4:-1} ] 2> /dev/null && return 0; sleep 0.5; done
  return 1
}
tecla() { $M $1.mon "sendkey $2" > /dev/null 2>&1; sleep 0.4; }
{
echo "== Instalar junto a Windows XP ($(date '+%d/%m/%Y %H:%M')) =="
rm -f xp.img; truncate -s 6G xp.img
cat > xp-arranque.asm <<'ASM'
        org 0x7C00
        bits 16
        jmp short inicio
        nop
        db 'NTFS    '
inicio: mov si, texto
otra:   lodsb
        or al, al
        jz fin
        mov dx, 0x3F8
        out dx, al
        jmp otra
fin:    hlt
        jmp fin
texto:  db 13, 10, 'ARRANCA-XP', 13, 10, 0
        times 510 - ($ - $$) db 0
        dw 0xAA55
ASM
nasm -f bin xp-arranque.asm -o xp-arranque.bin
python3 -I - xp.img xp-arranque.bin <<'PY'
import struct, sys
f = open(sys.argv[1], 'r+b'); n = 3 * 1024 * 1024 * 2
mbr = bytearray(512)
mbr[440:444] = b'\x78\x56\x34\x12'                # la firma del disco (la usa el XP)
mbr[446:462] = struct.pack('<BBBBBBBBII', 0x80, 1, 1, 0, 7, 254, 255, 255, 63, n - 63)
mbr[510:512] = b'\x55\xaa'
f.write(mbr); f.seek(63 * 512); f.write(open(sys.argv[2], 'rb').read()); f.close()
PY
head -c $((64 * 512)) xp.img > xp-antes.bin
echo "-- 1. el instalador: en el espacio sin usar, con INTRO --"
N=inst2
rm -f $N.sal $N.mon
( exec setsid timeout 900 nice qemu-system-i386 -display none -M pc -cpu pentium3 -m 256 \
  -drive file=xp.img,format=raw,if=ide,index=0 -drive file=${CD:-cdusb2.iso},media=cdrom,if=ide,index=2,readonly=on -boot d \
  -netdev user,id=n0 -device rtl8139,netdev=n0 -serial file:$N.sal -monitor unix:$N.mon,server,nowait > $N.qemu 2>&1 ) &
Q=$!
sleep 5
for k in $(seq 1 15); do $M $N.mon "sendkey down" > /dev/null 2>&1; done
$M $N.mon "sendkey ret" > /dev/null 2>&1
espera $N "instalar: bienvenida" 120 && { sleep 1; tecla $N ret; }
espera $N "instalar: elegir disco" 30 && { sleep 1; tecla $N ret; }
if espera $N "instalar: elegir sitio" 30; then sleep 1; $M $N.mon "screendump inst2-sitio.ppm" > /dev/null 2>&1; tecla $N ret; fi
if espera $N "instalar: todo listo" 30 && ! grep -a -q "confirmar borrar" $N.sal; then ok "ofrece el espacio sin usar y, con INTRO, va a instalar ahí (sin pedir borrar nada)"; else mal "no ofrece instalar en el espacio sin usar"; fi
$M $N.mon "screendump inst2-listo.ppm" > /dev/null 2>&1
sleep 1; tecla $N ret
if espera $N "instalar: terminado" 600; then ok "instalado"; else mal "la instalación no termina"; serie $N | grep "instalar:" | tail -n 5; fi
serie $N | grep -a "junto a lo que hay" | cut -c1-200
sleep 1; tecla $N ret; sleep 3
$M $N.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
for f in inst2-sitio inst2-listo; do convert $f.ppm $f.png 2> /dev/null; rm -f $f.ppm; done
echo "-- 2. lo del XP, sin tocar --"
python3 -I - xp.img xp-antes.bin <<'PY'
import struct, sys
d = open(sys.argv[1], 'rb').read(64 * 512); a = open(sys.argv[2], 'rb').read()
def r(c, t): print(('BIEN  ' if c else 'MAL   ') + t)
r(d[440:444] == a[440:444], 'la firma del disco, la misma')
p = d[446:462]; q = a[446:462]
r(p[1:] == q[1:], 'la partición del XP (clase, principio y tamaño), como estaba')
r(d[63 * 512:64 * 512] == a[63 * 512:64 * 512], 'el sector de arranque del XP, como estaba')
r(d[512:63 * 512] == a[512:63 * 512], 'los sectores 1 a 62 (delante del XP), sin tocar')
e = struct.unpack_from('<BBBBBBBBII', d, 462)
r(e[4] == 0x0C and e[8] >= 3 * 1024 * 1024 * 2, 'la partición nueva (FAT32), detrás del XP: desde el sector %d, %d MB' % (e[8], e[9] // 2048))
print('      el MBR dice que GRUB sigue en el sector %d' % struct.unpack_from('<I', d, 0x5C)[0])
PY
arranca_disco() {
  local n=$1 t=$2; shift 2
  rm -f $n.sal $n.mon
  ( exec setsid timeout $t nice qemu-system-i386 -display none -M pc -cpu pentium3 -m 256 \
    -drive file=xp.img,format=raw,if=ide,index=0 -boot c -netdev user,id=n0 -device rtl8139,netdev=n0 \
    -serial file:$n.sal -monitor unix:$n.mon,server,nowait "$@" > $n.qemu 2>&1 ) &
  Q=$!
}
echo "-- 3. el disco arranca Hispa-Pentium (por omisión) --"
arranca_disco x1 150
if espera x1 "escritorio: en marcha" 120 && serie x1 | grep -q "asistente: el primer arranque"; then ok "sin tocar nada: Hispa-Pentium, el escritorio"; else mal "no arranca Hispa-Pentium del disco"; fi
serie x1 | grep -a "^disco 0\|unidades:" | cut -c1-200
$M x1.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
INI=$(python3 -I -c "import sys,struct;d=open(sys.argv[1],'rb').read(512);print(struct.unpack_from('<I',d,462+8)[0]*512)" xp.img)
mcopy -n -i xp.img@@$INI ::HISPA/GRUB.CFG grub-xp.cfg 2> /dev/null
grep -c "^menuentry\|^  *menuentry" grub-xp.cfg | sed 's/^/      entradas del menú del disco: /'
grep -o 'menuentry "[^"]*"' grub-xp.cfg | cut -c1-110
echo "-- 4. la última entrada del menú: el XP --"
arranca_disco x2 60
sleep 3
for k in 1 2 3 4 5 6 7; do $M x2.mon "sendkey down" > /dev/null 2>&1; done
$M x2.mon "sendkey ret" > /dev/null 2>&1
if espera x2 "ARRANCA-XP" 40; then ok "con la última entrada arranca el XP (su sector de arranque)"; else mal "no arranca el XP"; fi
$M x2.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
} 2>&1 | tee INSTALA2.txt
