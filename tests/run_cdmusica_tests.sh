#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# [CD-MÚSICA] Los CD de música en Hispa-386: HSPCD 0.2 (las órdenes de sonido
# de los controladores de CD y la interfaz de MSCDEX) y CDMUSICA.COM.
#  1. HSPCD con un lector ATAPI simulado con un CD de música de tonos
#     (tests/cdaudio/hspcd_sim.py, en KVM): MSCDEX 1500h-1510h, la tabla, el
#     canal Q, PLAY/STOP/RESUME, el volumen y READ LONG en crudo octeto a
#     octeto como la imagen; también con un lector sin la clase CD-DA.
#  2. En QEMU, con su lector (IDE y AHCI; QEMU solo tiene CD de datos):
#     HSPCD da la interfaz de MSCDEX y CDMUSICA /DIAG lee la tabla, el modelo
#     y un sector en crudo por READ CD (la vuelta en crudo: QEMU no acepta la
#     clase CD-DA en un sector de datos).
#  3. En QEMU, con CDSIMU (un CD de música simulado por MSCDEX, de la imagen
#     de tonos): CDMUSICA /PRUEBA toca por HSPSND (HD Audio, AC'97 y Sound
#     Blaster 16); lo grabado (-audiodev wav) son los tonos de la pista, con
#     los canales en su sitio; elige sola la forma digital y lo dice; con
#     /NOANA («el lector no tiene salida analógica») también; y un WAV.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d /root/.claude/jobs/3ad96a62/tmp/cd-musica/t.XXXX 2>/dev/null || mktemp -d)
trap 'rm -rf $T' EXIT
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
make -s build/HSPCD.SYS build/CDMUSICA.COM build/CDSIMU.COM build/CDLEE.COM > /dev/null || { echo "  FAIL make"; exit 1; }
python3 -I tests/cdaudio/haz_cd.py $T/TONOS.BIN 6 4 4
echo "== Hispa-DOS: los CD de música (HSPCD 0.2 y CDMUSICA) =="
# ---- 1. el simulador ----
if [ -w /dev/kvm ]; then
  for v in "" --sin-cdda; do
    if timeout 120 python3 -I tests/cdaudio/hspcd_sim.py build/HSPCD.SYS $T/TONOS.BIN $v > $T/sim.txt 2>&1 && tail -n 1 $T/sim.txt | grep -q BIEN; then
      ok "HSPCD con un CD de música simulado${v:+ (un lector sin la clase CD-DA)}: $(grep -c '^  ok' $T/sim.txt) comprobaciones (MSCDEX, tabla, canal Q, PLAY/STOP/RESUME, volumen, READ LONG en crudo igual que la imagen)"
    else ko "HSPCD simulado$v:"; grep -v "^  ok" $T/sim.txt | head -12 | sed 's/^/        /'; fi
  done
else
  echo "  (sin /dev/kvm: sin el simulador de HSPCD)"
fi
# ---- 2. con el lector de QEMU (CD de datos) ----
mkdir -p $T/iso
printf 'Un CD de datos\r\n' > $T/iso/LEEME.TXT
head -c 20000 /dev/urandom > $T/iso/AZAR.BIN
genisoimage -quiet -V DATOS -o $T/datos.iso $T/iso 2>/dev/null
for bus in ide ahci; do
  cp "$IMG" $T/f.img
  printf 'DEVICE=A:\\HISPADOS\\HSPCD.SYS\r\n' > $T/CONFIG.SYS
  mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
  mcopy -o -i $T/f.img build/CDMUSICA.COM build/CDLEE.COM ::
  nasm -f bin -o $T/CDINIT0.COM tests/progs/cdinit0.asm && mcopy -o -i $T/f.img $T/CDINIT0.COM ::     # (auditoría 02/12/2026)
  mcopy -o -i $T/f.img build/HSPCD.SYS ::HISPADOS/HSPCD.SYS
  CD="-drive file=$T/datos.iso,media=cdrom,if=ide,index=2"
  [ $bus = ahci ] && CD="-device ahci,id=ahci -drive if=none,id=cd,file=$T/datos.iso,media=cdrom -device ide-cd,bus=ahci.0,drive=cd"
  { sleep 5; printf 'A:\\CDMUSICA /DIAG /PRUEBA\r'; sleep 6; printf 'A:\\CDLEE\r'; sleep 3; printf 'A:\\CDINIT0\r'; sleep 3; } | timeout 36 qemu-system-i386 -display none -serial stdio -monitor none \
      -drive file=$T/f.img,format=raw,if=floppy $CD -boot a -no-reboot > $T/q.log 2>&1
  tr -d '\r' < $T/q.log | iconv -f CP437 -t UTF-8 > $T/q.txt
  bien=1
  for want in "HSPCD 0.2 - lectores de CD/DVD de Hispa-DOS" "Lector: QEMU DVD-ROM" "Pistas: de la 1 a la 1" "  pista 1: desde el sector 0" "(de datos)" "  final del disco: sector " "--- 2. La extracción digital"; do
    grep -qF -- "$want" $T/q.txt || { ko "$bus: falta «$want»"; bien=0; }
  done
  # (la analógica: QEMU no toca sonido: PLAY AUDIO falla, y se dice)
  grep -qF "PLAY AUDIO: FALLA" $T/q.txt || { ko "$bus: PLAY AUDIO debería fallar en QEMU (no lo tiene)"; bien=0; }
  grep -qF "READ CD (2352 octetos por sector): BIEN, el lector da el sonido en crudo" $T/q.txt || { ko "$bus: READ CD en crudo"; bien=0; }
  [ $bien = 1 ] && ok "$bus: HSPCD da MSCDEX; CDMUSICA /DIAG lee el modelo, la tabla y un sector en crudo (READ CD); PLAY AUDIO falla y lo dice"
  [ $bien = 1 ] || sed 's/^/        /' $T/q.txt | grep -v "^ *$" | tail -25
  # (auditoría 02/12/2026) INT 2Fh 1510h con la orden 0 (INIT): su código ya no está; «orden desconocida»
  if grep -qF "ESTADO=8103" $T/q.txt && grep -qF "CDINIT-BIEN" $T/q.txt; then ok "$bus: 1510h con INIT otra vez: «orden desconocida» (8103h), sin saltar al código soltado"
  else ko "$bus: 1510h con INIT: $(grep -o 'ESTADO=[0-9A-F]*' $T/q.txt | head -1) $(grep -c CDINIT-BIEN $T/q.txt)"; fi
  # READ LONG (CDLEE): en crudo, los 4 sectores desde el 16 con su sincronía y su cabecera, y lo de dentro como la imagen; en cocido, el 16
  rm -f "${T:?}/raw.bin" "${T:?}/coc.bin"
  mcopy -o -i $T/f.img ::RAW.BIN $T/raw.bin 2> /dev/null; mcopy -o -i $T/f.img ::COCIDO.BIN $T/coc.bin 2> /dev/null
  if [ -f $T/raw.bin ] && python3 -I -c "
import sys
d = open('$T/datos.iso', 'rb').read(); r = open('$T/raw.bin', 'rb').read(); c = open('$T/coc.bin', 'rb').read()
sinc = bytes([0] + [255] * 10 + [0])
sys.exit(not (len(r) == 4 * 2352 and all(r[k * 2352:k * 2352 + 12] == sinc and r[k * 2352 + 15] == 1 and r[k * 2352 + 16:k * 2352 + 2064] == d[(16 + k) * 2048:(17 + k) * 2048] for k in range(4)) and c == d[16 * 2048:17 * 2048]))"; then
    ok "$bus: READ LONG en crudo (READ CD, 2352: sincronía, cabecera y lo de dentro) y en cocido, octeto a octeto como la imagen"
  else ko "$bus: READ LONG (CDLEE) no da la imagen"; fi
  # (CDLEE lee a una dirección IMPAR: en AHCI, HSPCD la hace un octeto antes y
  # los sube, sin tocar lo de delante ni lo de detrás)
  grep -qF "GUARDAS BIEN" $T/q.txt && ok "$bus: READ LONG a una dirección impar, sin pisar lo de delante ni lo de detrás" || ko "$bus: READ LONG a una dirección impar pisa lo de al lado"
done
# Los búferes propios de HSPCD a los que va la DMA de AHCI, en direcciones
# pares (el bit 0 no existe en la PRD; en el ASUS el canal Q iba a aq - 1)
nasm -f bin -I lib/ -l $T/hspcd.lst -o $T/hspcd.sys drivers/hspcd.asm
impar=$(python3 -I -c "
import re, sys
for l in open(sys.argv[1], encoding='latin-1'):
    m = re.match(r' *[0-9]+ ([0-9A-F]{8}) .*?(?:<1> +)?(aq|am_buf|sense|cdbuf) +times', l)
    if m and int(m.group(1), 16) % 2: print(m.group(2), m.group(1))" $T/hspcd.lst)
[ -z "$impar" ] && ok "HSPCD: aq, am_buf, sense y cdbuf en direcciones pares" || ko "HSPCD: búfer de DMA impar: $impar"
# ---- 3. CDMUSICA por la tarjeta, con CDSIMU ----
python3 tests/tools/audio.py make $T/TONO.WAV 1000 1500 22050 16 2
rm -f "${T:?}/disco.img"
mkfs.fat -C -F 16 -n MUSICA $T/disco.img 16384 > /dev/null
mcopy -i $T/disco.img $T/TONOS.BIN $T/TONOS.TOC $T/TONO.WAV build/CDMUSICA.COM build/CDSIMU.COM ::
for v in "hda:-device intel-hda -device hda-output,audiodev=snd0:HD Audio:digital" "ac97:-device AC97,audiodev=snd0:AC'97:digital" "sb16:-device sb16,audiodev=snd0:Sound Blaster 16:analog"; do
  n=${v%%:*}; r=${v#*:}; dev=${r%%:*}; r=${r#*:}; nom=${r%%:*}; quiere=${r#*:}
  cp "$IMG" $T/f.img
  printf 'REM\r\n' > $T/CONFIG.SYS
  mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
  rm -f "${T:?}/${n:?}.wav"
  {
    sleep 4; printf 'A:\\HISPADOS\\HSPSND\r'; sleep 3
    printf 'C:\\CDSIMU C:\\TONOS.BIN /NOANA\r'; sleep 1
    printf 'C:\\CDMUSICA R: /PRUEBA /PISTA:2 /SEGUNDOS:3\r'; sleep 8
    printf 'C:\\CDMUSICA /PRUEBA /DIGITAL /PISTA:3 /SEGUNDOS:3\r'; sleep 8
    printf 'C:\\CDMUSICA C:\\TONO.WAV\r'; sleep 4
  } | timeout 48 qemu-system-i386 -display none -serial stdio -monitor none -audiodev wav,id=snd0,path=$T/$n.wav $dev \
      -drive file=$T/f.img,format=raw,if=floppy -drive file=$T/disco.img,format=raw,if=ide,index=0 -boot a -no-reboot > $T/s.log 2>&1
  tr -d '\r' < $T/s.log | iconv -f CP437 -t UTF-8 > $T/s.txt
  f0=$fail
  if [ $quiere = digital ]; then
    grep -qF -- "Forma elegida: extracción digital (READ CD) por la tarjeta de sonido" $T/s.txt && \
      ok "$nom: CDMUSICA elige sola la extracción digital y dice por qué ($(grep -A1 -F "Forma elegida" $T/s.txt | sed -n 2p | sed 's/^ *//'))" || ko "$nom: la forma elegida: $(grep -F 'Forma' $T/s.txt | head -2 | tr '\n' ' ')"
  else
    grep -qF -- "Forma elegida: salida analógica del lector (PLAY AUDIO)" $T/s.txt && grep -qF "el lector no tiene salida analógica: uso la extracción digital" $T/s.txt && \
      ok "$nom: CDMUSICA elige la analógica (Sound Blaster) y, como el lector no la tiene, pasa a la digital y lo dice" || ko "$nom: la forma: $(grep -F 'Forma' $T/s.txt | head -3 | tr '\n' ' ')"
  fi
  s=$(python3 -I tests/cdaudio/mide_tono.py $T/$n.wav 523:784 880:1320 2>&1)
  case "$s" in BIEN*) ok "$nom: suena la pista 2 y luego la 3, con sus canales, sin huecos ($s)" ;; *) ko "$nom: lo grabado: $s" ;; esac
  python3 tests/tools/audio.py check $T/$n.wav 2>&1 | grep -q " 9[89][0-9] Hz\| 10[01][0-9] Hz" && ok "$nom: CDMUSICA toca un WAV (1000 Hz)" || ko "$nom: el WAV no suena"
  [ $fail = $f0 ] || sed 's/^/        /' $T/s.txt | grep -v "^ *$" | tail -20
done
# ---- 4. con HispaBIOS (UEFI, OVMF q35): el lector en la SATA (AHCI) que lleva el firmware ----
USB=build/hispados-usb.img
if [ -f $USB ] && [ -f /usr/share/OVMF/OVMF_CODE_4M.fd ]; then
  export MTOOLS_SKIP_CHECK=1
  cp --sparse=always $USB $T/u.img
  mtype -i "$T/u.img@@1M" ::AUTOEXEC.BAT > $T/a.bat
  python3 - $T/a.bat <<'PY'
import sys
p = sys.argv[1]; t = open(p, 'rb').read()
a = b'PATH %ARRANQUE%\\HISPADOS\r\n'
assert a in t
t = t.replace(a, a + b'CDMUSICA /DIAG /PRUEBA\r\nTYPE C:\\HOLA.TXT\r\nECHO FIN-DE-LA-PRUEBA\r\n', 1)
open(p, 'wb').write(t)
PY
  mcopy -o -i "$T/u.img@@1M" $T/a.bat ::AUTOEXEC.BAT
  printf 'el disco del firmware sigue leyendo\r\n' > $T/HOLA.TXT
  mcopy -o -i "$T/u.img@@1M" $T/HOLA.TXT ::HOLA.TXT
  rm -f "${T:?}/hd.img"
  mkfs.fat -C -F 16 -n INTERNO $T/hd.img 20000 > /dev/null
  cp /usr/share/OVMF/OVMF_VARS_4M.fd $T/vars.fd
  : > $T/serie.txt
  qemu-system-x86_64 -M q35 -m 512 -display none -serial file:$T/serie.txt -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
    -drive if=pflash,format=raw,file=$T/vars.fd -drive file=$T/u.img,format=raw,if=none,id=u -device qemu-xhci -device usb-storage,drive=u,bootindex=1 \
    -drive file=$T/hd.img,format=raw,if=none,id=hd -device ide-hd,drive=hd,bus=ide.0 \
    -drive file=$T/datos.iso,media=cdrom,if=none,id=cd -device ide-cd,drive=cd,bus=ide.1 > /dev/null 2>&1 &
  Q=$!
  for i in $(seq 180); do sleep 1; grep -aq "FIN-DE-LA-PRUEBA" $T/serie.txt 2> /dev/null && break; done
  kill $Q 2> /dev/null; wait $Q 2> /dev/null
  tr -d '\r' < $T/serie.txt | iconv -f CP437 -t UTF-8 -c > $T/hb.txt
  bien=1
  for want in "de la SATA, solo el lector (el disco sigue con el firmware)" "Lector: QEMU DVD-ROM" "Arranque: por UEFI, con HispaBIOS" "control 41 (de datos)" \
      "READ CD (2352 octetos por sector): BIEN, el lector da el sonido en crudo" "el disco del firmware sigue leyendo"; do
    grep -qF -- "$want" $T/hb.txt || { ko "HispaBIOS: falta «$want»"; bien=0; }
  done
  [ $bien = 1 ] && ok "HispaBIOS (UEFI): HSPCD toma solo el puerto del lector de la SATA; CDMUSICA lee la tabla y en crudo, y el disco del firmware sigue leyendo"
  [ $bien = 1 ] || grep -v "^ *$" $T/hb.txt | tail -20 | sed 's/^/        /'
else
  echo "  (sin $USB o sin OVMF: sin la prueba con HispaBIOS)"
fi
exit $fail
