#!/bin/bash
# La memoria USB de prueba del CD (tools/mkprueba_cd.sh), en QEMU, arrancando
# de USB (xHCI) con un disco duro dentro (la memoria es la X:, como en el
# ASUS). Un CD hecho aquí (HOLA.TXT, CARPETA\GRANDE.BIN de 300.000 octetos)
# y las tres opciones del menú, cada una con \CD\PRUEBA:
#  1. el lector en IDE (PIIX): HSPCD, UDVD2 + HSPCDX y UDVD2 + SHSUCDX;
#  2. el lector en AHCI (ICH9, como el ASUS): HSPCD lo lee; UDVD2 no lo ve
#     (solo IDE) y PRUEBA.BAT acaba igual, sin colgarse;
#  3. sin ningún lector: las tres acaban, sin colgarse;
#  4. por HispaBIOS (OVMF, q35), como la entrada «UEFI:» del ASUS: no se cuelga.
# Lo que se mira, en la pantalla y en \CD\CD.LOG de la memoria.
#   tests/run_prueba_cd_tests.sh   (GUARDA=carpeta: deja ahí pantallas y CD.LOG)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
cd "$(dirname "$0")/.."
B=build
U=${USBCD:-$B/prueba-cd-tmp/hispados-usb-cd-asus.img}
echo "== Memoria de prueba del CD (ASUS GL553VD): HSPCD, UDVD2+HSPCDX, UDVD2+SHSUCDX =="
[ -f "$U" ] || { echo "  FAIL falta $U (make usb build/CDPRUEBA.COM build/CDXTEST.COM; tools/mkprueba_cd.sh)"; exit 1; }
export MTOOLS_SKIP_CHECK=1
PASS=0; FAIL=0
ok() { echo "  OK   $1"; PASS=$((PASS+1)); }
ko() { echo "  FAIL $1"; FAIL=$((FAIL+1)); }
T=$(mktemp -d); trap 'exec 3>&- 2>/dev/null; rm -rf $T' EXIT
P="$T/u.img@@1048576"
mkdir -p $T/cd/CARPETA; printf 'Hola desde el CD de prueba\r\n' > $T/cd/HOLA.TXT
python3 -c "import random; random.seed(7); open('$T/cd/CARPETA/GRANDE.BIN','wb').write(bytes(random.getrandbits(8) for _ in range(300000)))"
genisoimage -quiet -V PRUEBACD -o $T/cd.iso $T/cd || { echo "  FAIL sin genisoimage"; exit 1; }
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.3}"; }
espera() {
  local n=0
  until tr -d '\r' < $T/log 2>/dev/null | grep -aq -- "$1"; do
    sleep 0.25; n=$((n + 1)); [ $n -ge $((4 * ${2:-60})) ] && return 1
  done
  return 0
}
# arranca NOMBRE "lector (opciones de QEMU)" "teclas del menú"
arranca() {
  local n=$1
  : > $T/log; rm -f $T/in $T/mon; mkfifo $T/in
  truncate -s 32M $T/hd.img
  local q="qemu-system-i386 -nodefaults -vga std -m 64 -drive file=$T/hd.img,format=raw,if=ide,index=0"
  # por HispaBIOS (UEFI de 64 bits, q35: el disco y el lector en la AHCI de la placa)
  [ -n "${UEFI:-}" ] && { cp /usr/share/OVMF/OVMF_VARS_4M.fd $T/vars.fd
    q="qemu-system-x86_64 -machine q35 -nodefaults -vga std -m 512 -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd -drive if=pflash,format=raw,file=$T/vars.fd -drive file=$T/hd.img,format=raw,if=none,id=hd -device ide-hd,bus=ide.0,drive=hd"; }
  ( timeout 300 $q -display none -serial stdio -monitor unix:$T/mon,server,nowait \
      -parallel none -nic none \
      -device qemu-xhci,id=hc -drive if=none,id=u,format=raw,file=$T/u.img -device usb-storage,bus=hc.0,drive=u,bootindex=0 \
      $2 < $T/in > $T/log 2>&1 ) &
  QP=$!
  exec 3> $T/in
  espera 'Hispa-DOS normal' 60 || ko "$n: no sale el menú"
  sleep 1
  local k; for k in $3; do mon "sendkey $k" 0.4; done
  espera '^[A-Z]:\\>' 120 || ko "$n: no llega a la línea de órdenes"
  sleep 1
}
orden() { printf '%s\r' "$1" >&3; sleep "${2:-1}"; }
cierra() {
  local n=$1
  mon quit 1; exec 3>&-; wait $QP 2>/dev/null
  tr -d '\r' < $T/log | iconv -f CP437 -t UTF-8 -c > $T/$n.txt
}
# la prueba: NOMBRE «lector» «teclas»; deja $T/NOMBRE.txt (pantalla)
prueba() {
  arranca $1 "$2" "$3"
  # (PRUEBA, por el PATH: con HispaBIOS 0.7 lo de la línea serie pasa por
  # TECLADO SP y la «\» no llega como «\»)
  orden 'PRUEBA'
  espera 'Hecho\.' 150 && ok "$1: \\CD\\PRUEBA acaba (sin colgarse)" || ko "$1: \\CD\\PRUEBA no acaba"
  cierra $1
}
# CD.LOG de la memoria, al acabar una tanda
saca_log() {
  mtype -i "$P" ::CD/CD.LOG 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 -c > $T/$1.log
  # el trozo de cada opción
  awk -v d=$T/$1 '/^=== Prueba del CD de Hispa-386, opción del menú: /{f=d "-" $NF ".log"} f{print > f}' $T/$1.log
}
hay() { grep -aq -- "$2" $T/$1; }
IDE="-drive file=$T/cd.iso,format=raw,if=ide,index=2,media=cdrom"
AHCI="-device ich9-ahci,id=ahci -drive if=none,id=cd,file=$T/cd.iso,format=raw,media=cdrom -device ide-cd,bus=ahci.0,drive=cd"

# ---- 1. el lector en IDE ----
cp --sparse=always "$U" $T/u.img
mdir -/ -b -i "$P" :: | grep -qi 'MSCDEX\|\.DOS$' && ko "la imagen lleva algo de Microsoft" || ok "la imagen no lleva nada de Microsoft (ni MSCDEX ni .DOS)"
mdir -b -i "$P" ::CD/FREEDOS | grep -qi 'UDVD2.TXT' && mdir -b -i "$P" ::CD/FREEDOS | grep -qi 'SHSUCSRC.ZIP' && ok "\\CD\\FREEDOS: la licencia y los fuentes de UDVD2 y SHSUCDX" || ko "\\CD\\FREEDOS incompleta"
prueba ide1 "$IDE" "ret"
prueba ide2 "$IDE" "down ret"
prueba ide3 "$IDE" "down down ret"
saca_log ide
hay ide1.txt 'PRUEBA DEL CD (HSPCD)' && ok "ide: la opción 1 deja la pantalla para \\CD\\PRUEBA" || ko "ide: el AUTOEXEC no da el aviso de la prueba"
hay ide-HSPCD.log 'HOLA     TXT' && ok "ide 1 (HSPCD): DIR R:\\" || ko "ide 1 (HSPCD): DIR R:\\ mal"
hay ide-HSPCD.log 'Hola desde el CD de prueba' && ok "ide 1 (HSPCD): TYPE del texto elegido" || ko "ide 1 (HSPCD): TYPE mal"
hay ide-HSPCD.log 'GRANDE.BIN (300.000 octetos)' && hay ide-HSPCD.log 'IGUALES' && ok "ide 1 (HSPCD): COPY de 300.000 octetos idéntico" || ko "ide 1 (HSPCD): COPY/COMPARA mal"
hay ide-HSPCD.log 'HSPCD' && hay ide-HSPCD.log 'La pantalla' && ok "ide 1: la pantalla del arranque, en el registro" || ko "ide 1: sin la pantalla del arranque"
hay ide-HSPCD.log '^1500 0001 0011' && hay ide-HSPCD.log '1508 R 0 .... CD001' && ok "ide 1 (HSPCD 0.2): la interfaz de MSCDEX, 1500h (R:) y 1508h (CD001)" || ko "ide 1: CDXTEST raro"
hay ide-CDX.log 'HSPCDX 0.2' && ok "ide 2: UDVD2 ve el lector y HSPCDX se carga" || ko "ide 2: HSPCDX no se carga"
hay ide-CDX.log 'Hola desde el CD de prueba' && hay ide-CDX.log 'IGUALES' && ok "ide 2 (UDVD2 + HSPCDX): TYPE y COPY idéntico" || ko "ide 2 (UDVD2 + HSPCDX): TYPE/COPY mal"
hay ide-CDX.log '^1500 0001 0011' && hay ide-CDX.log '1508 R 0 .... CD001' && ok "ide 2: MSCDEX 1500h (R:) y 1508h (CD001)" || ko "ide 2: interfaz de MSCDEX mal"
hay ide-SHSU.log 'SHSUCDX ha vuelto\|=== fin (SHSU)' && ok "ide 3 (UDVD2 + SHSUCDX): no cuelga el equipo" || ko "ide 3: se queda colgado"
if hay ide-SHSU.log 'IGUALES'; then echo "  (ide 3: SHSUCDX lee el CD: COPY idéntico)"; else echo "  (ide 3: SHSUCDX no lee el CD, como se esperaba)"; fi

# ---- 2. el lector en AHCI (como el ASUS) ----
cp --sparse=always "$U" $T/u.img
prueba ahci1 "$AHCI" "ret"
prueba ahci2 "$AHCI" "down ret"
prueba ahci3 "$AHCI" "down down ret"
saca_log ahci
hay ahci-HSPCD.log 'Hola desde el CD de prueba' && hay ahci-HSPCD.log 'IGUALES' && ok "ahci 1 (HSPCD): TYPE y COPY idéntico" || ko "ahci 1 (HSPCD): no lee el CD en AHCI"
hay ahci-HSPCD.log '0106\|AHCI' && ok "ahci: EQUIPO /PCI enseña la controladora AHCI" || ko "ahci: EQUIPO /PCI no la enseña"
! hay ahci-CDX.log 'IGUALES' && hay ahci-CDX.log 'No se lee ningún archivo' && ok "ahci 2: UDVD2 no ve el lector AHCI y PRUEBA.BAT lo apunta" || ko "ahci 2: raro"
hay ahci-SHSU.log '=== fin (SHSU)' && ok "ahci 3: acaba igual" || ko "ahci 3: no acaba"

# ---- 3. sin ningún lector ----
cp --sparse=always "$U" $T/u.img
prueba nada1 "" "ret"
prueba nada2 "" "down ret"
prueba nada3 "" "down down ret"
saca_log nada
for o in HSPCD CDX SHSU; do
  hay nada-$o.log "=== fin ($o)" && hay nada-$o.log 'No se lee ningún archivo' && ok "sin lector, opción $o: acaba y lo apunta" || ko "sin lector, opción $o: mal"
done

# ---- 4. por HispaBIOS (como la entrada «UEFI:» del ASUS) ----
# Con HispaBIOS la AHCI la lleva el firmware: HSPCD no la toca y UDVD2 no la
# ve, así que no se espera leer el CD; lo que se mira es que no se cuelga.
if [ -f /usr/share/OVMF/OVMF_CODE_4M.fd ]; then
  cp --sparse=always "$U" $T/u.img
  Q35CD="-drive file=$T/cd.iso,format=raw,if=none,id=cd,media=cdrom -device ide-cd,bus=ide.2,drive=cd"
  UEFI=1 prueba uefi1 "$Q35CD" "ret"
  UEFI=1 prueba uefi2 "$Q35CD" "down ret"
  UEFI=1 prueba uefi3 "$Q35CD" "down down ret"
  saca_log uefi
  for o in HSPCD CDX SHSU; do
    hay uefi-$o.log "=== fin ($o)" && ok "HispaBIOS, opción $o: acaba sin colgarse" || ko "HispaBIOS, opción $o: no acaba"
  done
  if hay uefi-HSPCD.log 'IGUALES'; then echo "  (HispaBIOS 1: HSPCD lee el CD)"; else echo "  (HispaBIOS 1: HSPCD no lee el CD: la AHCI es del firmware)"; fi
else
  echo "  (sin OVMF: se salta la parte de HispaBIOS)"
fi

echo "== Memoria de prueba del CD: $PASS OK, $FAIL FAIL =="
[ -n "${GUARDA:-}" ] && cp $T/*.txt $T/*.log "$GUARDA"/ 2>/dev/null
[ $FAIL -eq 0 ]
