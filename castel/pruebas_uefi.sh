# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_uefi.sh - la parte 48 de pruebas.sh (SOLO=uefi): (UEFI) arrancar
# Hispa-Pentium por UEFI, que pruebas.sh lee («.»): la función parte_uefi,
# con los ayudantes de pruebas.sh (ok, ko, mira, miracap) y sus carpetas
# ($AQUI, $P, $G).
#
# Con QEMU y OVMF (el firmware UEFI de QEMU: el paquete ovmf, y ovmf-ia32 para
# el de 32 bits), y GRUB EFI (grub-efi-amd64-bin, grub-efi-ia32-bin):
# 1. la memoria USB (usb.sh) lleva \EFI\BOOT\BOOTX64.EFI (y BOOTIA32.EFI si
#    hay GRUB de 32 bits), LEEME-UEFI.TXT y el menú de las dos maneras;
# 2. por UEFI de 64 bits (q35, con la memoria en el xHCI y un disco SATA,
#    AHCI): el núcleo arranca por multiboot2, el escritorio a la medida que
#    deja el firmware (GOP), ACPI.BIN con la RSDP que le da el núcleo (la de
#    GRUB) y la batería de la SSDT de prueba, el disco SATA (C:) y la memoria
#    USB (X:); y la pantalla en Configuración no se cambia en marcha;
# 3. la consola del núcleo (modo texto) por UEFI: pintada en la pantalla del
#    firmware (textouefi.cas), con lo que dice al arrancar;
# 4. por UEFI de 32 bits (como el Acer One 10), si hay OVMF32 y GRUB ia32;
# 5. la misma memoria por la BIOS (SeaBIOS): como siempre, por multiboot;
# 6. el CD (cd.sh) por UEFI: sin instalar, al escritorio;
# 7. (GRUB 2.14) con un firmware que protege la memoria (el OVMF «secboot»
#    sin claves, como el coreboot/edk2 del Dell Chromebook 11): la memoria USB
#    y el CD arrancan (relocator.mod arreglado: nucleo32/grubmods.py);
# 8. (RASTRO) el rastro del arranque en la pantalla del firmware (rastro.cas).
# Sin OVMF o sin GRUB EFI, lo dice y no prueba nada (no es un fallo).

# como «maquina» de la parte del CD, con el QEMU que se diga (el de 64 bits
# para el OVMF de 64), «:tecla» y «:texto_uefi» (el texto de 80 x 25 de la
# consola pintada, del marco que dice el núcleo, a NOMBRE.txt)
maquina_uefi() {
  local q=$1 n=$2 o=$3 p i s x m rx=400 ry=300 sx sy dx dy
  shift 3
  rm -f $V/mon
  # shellcheck disable=SC2086
  $q $o -display none -monitor unix:$V/mon,server,nowait -serial file:$V/$n.sal -rtc base=localtime > $V/$n.qemu 2>&1 &
  QPID=$!
  for ((i = 0; i < 40; i++)); do [ -S $V/mon ] && break; sleep 0.1; done
  for p in "$@"; do
    case "$p" in
      ":pausa "*) sleep ${p:7} ;;
      ":tecla "*) for k in ${p:7}; do printf 'sendkey %s\n' $k | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.15; done ;;
      ":monitor "*) printf '%s\n' "${p:9}" | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.3 ;;
      ":captura "*) printf 'screendump %s\n' $G/${p:9}.ppm | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.6 ;;
      ":texto_uefi "*) m=$(tr -d '\r' < $V/$n.sal | sed -n 's/^uefi: el texto, en el marco 0x\([0-9A-F]*\)$/\1/p' | head -1)
        if [ -n "$m" ]; then
          printf 'pmemsave 0x%s 4000 "%s"\n' $m $V/p.bin | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.4
          python3 -I -c "
import sys
d = open(sys.argv[1], 'rb').read()
for f in range(25): print('|' + bytes(d[f * 160:(f + 1) * 160:2]).decode('cp437').rstrip())" $V/p.bin > $V/${p:12}.txt
        else : > $V/${p:12}.txt; fi ;;
      ":raton "*|":clic "*) set -- ${p#:* }; dx=$(($1 - rx)); dy=$(($2 - ry))
        while [ $dx -ne 0 ] || [ $dy -ne 0 ]; do
          sx=$dx; [ $sx -gt 50 ] && sx=50; [ $sx -lt -50 ] && sx=-50
          sy=$dy; [ $sy -gt 50 ] && sy=50; [ $sy -lt -50 ] && sy=-50
          printf 'mouse_move %s %s\n' $sx $sy | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.05
          dx=$((dx - sx)); dy=$((dy - sy))
        done
        rx=$1; ry=$2; sleep 0.25
        if [ "${p:0:5}" = ":clic" ]; then
          printf 'mouse_button 1\n' | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.2
          printf 'mouse_button 0\n' | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; sleep 0.4
        fi ;;
      ":espera "*) s=${p:8}; s=${s%% *}; x=${p#:espera $s }
        for ((i = 0; i < s * 2; i++)); do tr -d '\r' < $V/$n.sal | iconv -f CP437 -t UTF-8 2> /dev/null | grep -q -- "$x" && break; sleep 0.5; done ;;
    esac
  done
  printf 'quit\n' | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1
  wait $QPID 2> /dev/null
  QPID=
  tr -d '\r' < $V/$n.sal | iconv -f CP437 -t UTF-8 > $V/$n.txt 2> /dev/null
  S=$V/$n.txt
}

parte_uefi() {
echo "== Hispa-Pentium: arrancar por UEFI (GRUB EFI, multiboot2, OVMF) (UEFI) =="
local V=$P/uefi OV=/usr/share/OVMF F64 F32 SSDT PUESTA i
V=$P/uefi
rm -rf $V; mkdir -p $V $G
export MTOOLS_SKIP_CHECK=1
F64=$OV/OVMF_CODE_4M.fd
F32=$OV/OVMF32_CODE_4M.fd
if [ ! -f /usr/lib/grub/x86_64-efi/multiboot2.mod ] || [ ! -f $F64 ] || ! command -v qemu-system-x86_64 > /dev/null; then
  echo "  (sin GRUB EFI de 64 bits (grub-efi-amd64-bin), OVMF (ovmf) o qemu-system-x86_64 no se prueba el arranque por UEFI)"
  return 0
fi
if [ "$(id -u)" != 0 ]; then echo "  (sin ser root no se hace la memoria USB: sin la parte de UEFI)"; return 0; fi
# 1. la memoria USB
if bash $AQUI/nucleo32/usb.sh $V/usb.img > $V/usb.txt 2>&1 && grep -q "arranca también por UEFI: x86_64-efi" $V/usb.txt; then
  ok "usb.sh hace la memoria USB que arranca también por UEFI ($(sed -n 's/^usb.sh: (UEFI) arranca también por UEFI: //p' $V/usb.txt))"
else ko "usb.sh no hace la memoria con UEFI:"; tail -n 4 $V/usb.txt | sed 's/^/        /'; return 0; fi
mdir -b -i $V/usb.img@@1M ::EFI/BOOT > $V/efi.txt 2>&1
mcopy -n -i $V/usb.img@@1M ::boot/grub/grub.cfg $V/grub.cfg 2> /dev/null
if grep -q 'BOOTX64.EFI' $V/efi.txt && mdir -i $V/usb.img@@1M ::LEEME-UEFI.TXT > /dev/null 2>&1 && mdir -i $V/usb.img@@1M ::boot/grub/i386-pc/normal.mod > /dev/null 2>&1 \
  && grep -q '^if \[ "$grub_platform" = efi \]; then$' $V/grub.cfg && grep -q '^  multiboot2 /ESCRIT8.BIN escritorio' $V/grub.cfg && grep -q '^  module2 /ORDENES.BIN ORDENES.BIN$' $V/grub.cfg \
  && grep -q '^  multiboot /ESCRIT8.BIN escritorio' $V/grub.cfg && grep -q '^menuentry "Diagnostico (UEFI)' $V/grub.cfg && grep -q '^  lsacpi$' $V/grub.cfg; then
  ok "en la misma partición FAT (tabla del MBR): \\EFI\\BOOT\\BOOTX64.EFI$(grep -q BOOTIA32 $V/efi.txt && echo ' y BOOTIA32.EFI'), LEEME-UEFI.TXT, el GRUB de la BIOS; y el menú, con multiboot2/module2 por UEFI y multiboot por la BIOS"
else ko "a la memoria le falta algo de UEFI:"; cat $V/efi.txt | sed 's/^/        /' | head -5; fi
if grep -q 'Secure Boot' $AQUI/nucleo32/uefi/LEEME-UEFI.TXT && grep -q 'Disabled' $AQUI/nucleo32/uefi/LEEME-UEFI.TXT && grep -q 'volver a encender' $AQUI/nucleo32/uefi/LEEME-UEFI.TXT; then
  ok "LEEME-UEFI.TXT dice que hay que apagar el Secure Boot, cómo, y que se puede volver a encender"
else ko "LEEME-UEFI.TXT no dice lo del Secure Boot"; fi
SSDT="-acpitable file=$AQUI/../tests/acpi/bateria-qemu.aml"
PUESTA=(":monitor o /w 0x70 0x3760" ":monitor o /w 0x70 0x0261" ":monitor o /w 0x70 0x0062")
truncate -s 64M $V/sata.img
mkfs.fat -F 16 -n SATAUEFI $V/sata.img > /dev/null
printf 'hola desde el disco SATA\r\n' > $V/HOLA.TXT
mcopy -i $V/sata.img $V/HOLA.TXT ::/
# 2. por UEFI de 64 bits: el escritorio
cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
cp $V/usb.img $V/u1.img
# (OVMF pone las zonas PCI de 64 bits, como la del xHCI de QEMU, por encima
# de los 4 GB, y el núcleo, de 32 bits, no las usa: sin su ventana de 64
# bits, abajo, como en casi todos los PC de verdad; PENTIUM.md, «UEFI»)
local SIN64="-fw_cfg name=opt/ovmf/X-PciMmio64Mb,string=0"
local Q64="-machine q35 -m 512 $SIN64 -drive if=pflash,format=raw,readonly=on,file=$F64 -drive if=pflash,format=raw,file=$V/vars64.fd $SSDT"
# (con un teclado y un ratón USB de velocidad plena en el xHCI, como el teclado
# de dentro y el ratón del ASUS GL553V, el ratón detrás de un concentrador
# (el de QEMU, de velocidad plena): el ratón USB es el que mueve QEMU)
local DISCOS="-device qemu-xhci,id=x -drive if=none,id=u,file=$V/u1.img,format=raw -device usb-storage,bus=x.0,port=1,drive=u -device usb-kbd,bus=x.0,port=2 -device usb-hub,bus=x.0,port=3 -device usb-mouse,bus=x.0,port=3.1 -drive if=none,id=s,file=$V/sata.img,format=raw -device ide-hd,drive=s,bus=ide.0"
maquina_uefi qemu-system-x86_64 e64 "$Q64 $DISCOS -S" "${PUESTA[@]}" ":monitor cont" ":espera 90 ^escritorio: en marcha" ":pausa 4" ":espera 30 ^Lectura 1:" ":captura uefi1"
mira "por UEFI de 64 bits (OVMF, q35): GRUB EFI arranca la primera entrada por multiboot2 y el escritorio se pone a la medida del firmware (GOP)" \
  "^escritorio: en marcha, [0-9]* x [0-9]*"
local AN AL
AN=$(sed -n 's/^escritorio: en marcha, \([0-9]*\) x \([0-9]*\).*/\1/p' $S | head -1)
AL=$(sed -n 's/^escritorio: en marcha, \([0-9]*\) x \([0-9]*\).*/\2/p' $S | head -1)
if [ -f $G/uefi1.ppm ] && [ "$(head -c 20 $G/uefi1.ppm | sed -n 2p)" = "$AN $AL" ]; then
  ok "y la pantalla de QEMU mide eso mismo: $AN x $AL (la que dejó el GOP)"
else ko "la captura no mide $AN x $AL: $(head -c 20 $G/uefi1.ppm 2> /dev/null | sed -n 2p)"; fi
miracap "y se ve el escritorio: Mi equipo y el botón de Inicio" uefi1 texto 10 30 140 90 "Mi equipo" negrita 20 $((AL - 30)) 90 $((AL - 8)) Inicio
mira "ACPI.BIN, con la RSDP que le da el núcleo (la copia de GRUB: sin BIOS no está en su zona), lee las tablas de OVMF y la batería de la SSDT de prueba" \
  "^acpi: el servicio de ACPI (ACPI.BIN) en marcha" "^ACPI: RSDP en [0-9A-F]*h" "^ACPI: SSDT .*HISPA  BATPRUEB" "^Lectura 1: 55 % (2750 de 5000 mAh)"
if grep -q "rsdp=" $S || grep -q "^ACPI: RSDP en 000[EF]" $S; then
  if grep -q "^ACPI: RSDP en 000[EF]" $S; then ko "la RSDP sale de la zona de la BIOS (E0000h-FFFFFh), no de GRUB"; else ok "(la RSDP no es la de la zona de la BIOS)"; fi
else ok "(la RSDP no es la de la zona de la BIOS)"; fi
mira "los discos: el SATA (AHCI) y la memoria USB (xHCI), que es X:, la del sistema" "^usb: controladora xHCI" "QEMU HARDDISK, 64 MB, FAT16 (SATA)" \
  "QEMU HARDDISK, 64 MB, FAT16 (USB)" "^unidades: .*C: (disco [0-9], SATA, FAT16).*X: (disco [0-9], USB, FAT16); la del sistema, X:"
mira "la primera línea del registro dice por dónde ha arrancado (UEFI de 64 bits, la pantalla del GOP) y la línea del cargador" \
  "^arranque: por UEFI (64 bits, GOP 1280 x 800); la línea del cargador: .*escritorio escritura=usb unidad=X registro"
mira "el 8042 y el ratón PS/2, en el registro (ps2: ...)" "^ps2: controlador 8042 sí; prueba de la boca 1 (teclado) 00, de la 2 (ratón) 00 (00: bien); el ratón contesta FA, id 0[03]"
mira "el teclado y el ratón USB de velocidad plena (en el xHCI; el ratón, detrás de un concentrador) se enumeran por UEFI" "^usb: 1 teclado, 1 ratón, 1 memoria" \
  "^usb: aparato [0-9], 0627:0001, velocidad plena, en el puerto 1 del concentrador [0-9]; ratón"
if grep -q "no se deja enumerar" $S; then ko "algo USB no se deja enumerar: $(grep 'no se deja enumerar' $S | head -1)"; else ok "nada USB se queda sin enumerar"; fi
mira "el SMBIOS, de la tabla del sistema de EFI (sin BIOS no está en F0000h), se lo da el núcleo a ACPI.BIN" "^uefi: el SMBIOS, en 0x" "^ACPI: SMBIOS en [0-9A-F]*h"
grep -q "^ACPI: SMBIOS en 000F" $S && ko "el SMBIOS sale de F0000h, no de EFI"
if ! grep -q "excepción\|\*\*\*" $S; then ok "por UEFI, ni una excepción ni una queja del núcleo"; else ko "por UEFI, el núcleo se queja:"; grep "excepción\|\*\*\*" $S | head -3 | sed 's/^/        /'; fi
# 2b. la medida guardada (PANTALLA.ENV: 800 x 600) se la pide GRUB al
# firmware; y Configuración > Pantalla: no se cambia en marcha, y lo dice
cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
cp $V/usb.img $V/u1.img
grub-editenv $V/PANTALLA.ENV create && grub-editenv $V/PANTALLA.ENV set pantalla=800x600 antes= prueba=0 && mcopy -o -i $V/u1.img@@1M $V/PANTALLA.ENV ::/
maquina_uefi qemu-system-x86_64 conf "$Q64 $DISCOS" ":espera 90 ^escritorio: en marcha" ":pausa 4" ":clic 40 585" ":clic 300 238" ":raton 700 470" ":clic 336 230" ":pausa 2" ":captura uefi6"
mira "la medida guardada en PANTALLA.ENV (800 x 600) se la pide GRUB al firmware (GOP) al arrancar" "^escritorio: en marcha, 800 x 600 con 32 bits"
miracap "Configuración > Pantalla, por UEFI: no se cambia en marcha (aunque QEMU tenga la VBE de Bochs), lo dice, y se guarda para el próximo arranque" uefi6 \
  texto 150 160 175 180 "Arrancado por UEFI: no se cambia en marcha, la pone el" texto 150 178 175 198 "firmware al arrancar. Se guarda para el próximo arranque."
# 2c. sin 8254 (como los Intel de 2015 en adelante con el CSM apagado: el
# firmware lo para): el tic, del HPET; y sin HPET tampoco, del APIC local
for m in "pit=off:HPET de 0xFED00000" "pit=off,hpet=off:temporizador del APIC local"; do
  cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
  cp $V/usb.img $V/u1.img
  maquina_uefi qemu-system-x86_64 sinpit "-machine q35,${m%%:*} -m 512 $SIN64 -drive if=pflash,format=raw,readonly=on,file=$F64 -drive if=pflash,format=raw,file=$V/vars64.fd -device qemu-xhci,id=x -drive if=none,id=u,file=$V/u1.img,format=raw -device usb-storage,bus=x.0,drive=u" \
    ":espera 100 ^escritorio: en marcha" ":pausa 2"
  mira "sin 8254 (QEMU ${m%%:*}): el núcleo lo ve y el tic lo da el ${m#*:}; el escritorio se pone" "^reloj: el 8254 no da su tic" "^reloj: .*el tic, del ${m#*:}" "^reloj: ya llega el tic" "^escritorio: en marcha"
done
# 2d. la pantalla por encima de 4 GB (los PC de ahora): en QEMU el GOP no se
# puede poner allí; se prueba lo que la pone a la vista (páginas de 4 MB,
# PSE-36) con la RAM de por encima de 4 GB: escribe y QEMU lo lee
mcopy -n -i $V/usb.img@@1M ::SEMILLA.BIN $V/SEMILLA.BIN
# ((PAE) dos veces: con PAE (el qemu32 la tiene), páginas de 4 K con la
# dirección de 64 bits; con «sinpae», páginas de 4 MB con PSE-36, como antes)
local cpse cmodo
for cpse in "pruebapse36|con PAE (páginas de 4 K con la dirección entera)" "pruebapse36 sinpae|sin PAE, con una página de 4 MB (PSE-36)"; do
  cmodo=${cpse#*|}
  rm -f $V/mon $V/pse.sal
  qemu-system-i386 -kernel $V/SEMILLA.BIN -append "${cpse%%|*}" -m 5G -display none -serial file:$V/pse.sal -monitor unix:$V/mon,server,nowait > /dev/null 2>&1 &
  QPID=$!
  for ((i = 0; i < 100; i++)); do grep -q '^pse36:' $V/pse.sal 2> /dev/null && break; sleep 0.5; done
  printf 'xp /1wx 0x100001234\n' | socat - UNIX-CONNECT:$V/mon 2> /dev/null | tr -d '\r' > $V/pse.txt
  printf 'quit\n' | socat - UNIX-CONNECT:$V/mon > /dev/null 2>&1; wait $QPID 2> /dev/null; QPID=
  if grep -q '0000000100001234: 0xcafebabe' $V/pse.txt; then ok "la memoria por encima de 4 GB, a la vista $cmodo, como la pantalla del GOP alta: lo escrito llega a 0x100001234"
  else ko "PSE-36/PAE ($cmodo): lo escrito no llega a 0x100001234: $(tail -1 $V/pse.txt)"; fi
done
# 3. la consola del núcleo, en modo texto, por UEFI: la entrada 9 del menú
cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
cp $V/usb.img $V/u1.img
maquina_uefi qemu-system-x86_64 t64 "$Q64 $DISCOS" ":espera 40 automatically" ":pausa 1" ":tecla down down down down down down down down ret" \
  ":espera 60 ^Escriba «ayuda»" ":pausa 2" ":texto_uefi t64" ":captura uefi2"
mira "la consola del núcleo por UEFI: sin modo de texto, se pinta en la pantalla del firmware (textouefi.cas)" \
  "^uefi: sin modo de texto: la consola se pinta en la pantalla del firmware" "^uefi: el texto, en el marco 0x" "^Escriba «ayuda»"
if grep -q "Escriba «ayuda»" $V/t64.txt 2> /dev/null && grep -q "FAT16 (SATA)" $V/t64.txt; then
  ok "y el texto de la consola (80 x 25, en su marco de RAM) dice los discos y «Escriba «ayuda».»"
else ko "el texto de la consola no está en su marco:"; grep -v '^|$' $V/t64.txt 2> /dev/null | head -5 | sed 's/^/        /'; fi
# (a 1280 x 800, las letras van al doble: 16 x 32; se mira la última línea, «> »)
if [ -f $G/uefi2.ppm ] && python3 -I - $G/uefi2.ppm <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()
cab = d.split(b'\n', 3)
an, al = map(int, cab[1].split())
px = cab[3]
# algo gris (AAAAAA: el texto de la consola) en la pantalla
gris = sum(1 for i in range(0, len(px), 3 * 7) if px[i:i + 3] == b'\xaa\xaa\xaa')
sys.exit(0 if gris > 200 else 1)
PY
then ok "y se ve pintado en la pantalla gráfica del firmware (letras grises, AAAAAAh, sobre negro)"; else ko "la consola no se ve en la pantalla (uefi2)"; fi
# 4. por UEFI de 32 bits (los Bay Trail como el Acer One 10)
if [ -f $F32 ] && [ -f /usr/lib/grub/i386-efi/multiboot2.mod ]; then
  cp $OV/OVMF32_VARS_4M.fd $V/vars32.fd
  cp $V/usb.img $V/u2.img
  maquina_uefi qemu-system-i386 e32 "-machine q35 -m 512 -drive if=pflash,format=raw,readonly=on,file=$F32 -drive if=pflash,format=raw,file=$V/vars32.fd $SSDT -device qemu-xhci,id=x -drive if=none,id=u,file=$V/u2.img,format=raw -device usb-storage,bus=x.0,drive=u" \
    ":espera 90 ^escritorio: en marcha" ":pausa 3" ":captura uefi3"
  mira "por UEFI de 32 bits (OVMF ia32, BOOTIA32.EFI): el escritorio" "^escritorio: en marcha" "^acpi: el servicio de ACPI (ACPI.BIN) en marcha"
else
  echo "  (sin OVMF de 32 bits ($F32) o sin GRUB EFI de 32 bits (grub-efi-ia32-bin): no se prueba UEFI ia32)"
fi
# 5. la misma memoria, por la BIOS (SeaBIOS), como disco: multiboot, como siempre
cp $V/usb.img $V/u3.img
# (con un teclado detrás de un concentrador en el EHCI, que lo cede a su UHCI
# compañera, y un ratón detrás de otro en el xHCI: los de velocidad plena)
local HUBS="-device ich9-usb-ehci1,id=e -device ich9-usb-uhci1,masterbus=e.0,firstport=0,multifunction=on -device ich9-usb-uhci2,masterbus=e.0,firstport=2 -device ich9-usb-uhci3,masterbus=e.0,firstport=4 -device usb-hub,bus=e.0,port=1 -device usb-kbd,bus=e.0,port=1.1 -device qemu-xhci,id=x -device usb-hub,bus=x.0,port=1 -device usb-mouse,bus=x.0,port=1.1"
maquina_uefi qemu-system-i386 bios "-machine pc -m 512 -drive file=$V/u3.img,format=raw,if=ide,index=0 $HUBS" ":espera 60 ^escritorio: en marcha" ":pausa 2" ":captura uefi4"
mira "y la misma memoria por la BIOS (SeaBIOS): el GRUB de siempre, el escritorio a 800 x 600" "^escritorio: en marcha, 800 x 600"
mira "y su registro dice que ha arrancado por la BIOS/CSM, con la VBE de GRUB" "^arranque: por la BIOS/CSM (VBE 800 x 600); la línea del cargador: "
# (0.8.14) lo del 8042, en el puerto serie o en X:\ARRANQUE.TXT de la memoria:
# por la serie, la línea del núcleo y la de RED.BIN se mezclan a veces (la
# misma línea, partida por otra que se escribe a la vez)
if grep -aq '^ps2: controlador 8042 sí; .*el ratón contesta FA' $S || mtype -i $V/u3.img@@1M ::ARRANQUE.TXT 2> /dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 2> /dev/null | grep -aq '^ps2: controlador 8042 sí; .*el ratón contesta FA'; then
  ok "y lo del 8042 (ps2: ..., el ratón contesta FA), en el registro"
else ko "lo del 8042: ni en la serie ni en ARRANQUE.TXT: $(grep -a 'ps2:' $S | head -n 2 | tr '\n' ' ')"; fi
mira "y por la BIOS, el teclado y el ratón de velocidad plena detrás de concentradores (EHCI/UHCI y xHCI)" "^usb: 1 teclado, 1 ratón, 0 memorias"
grep -q "no se deja enumerar" $S && ko "por la BIOS, algo USB no se deja enumerar: $(grep 'no se deja enumerar' $S | head -1)"
if ! grep -q "^uefi:" $S; then ok "por la BIOS, nada de UEFI (multiboot de siempre: la consola es la de texto)"; else ko "por la BIOS dice cosas de UEFI: $(grep '^uefi:' $S | head -1)"; fi
# 6. el CD por UEFI
if bash $AQUI/nucleo32/cd.sh $V/cd.iso > $V/cd.txt 2>&1 && xorriso -indev $V/cd.iso -report_el_torito plain > $V/torito.txt 2>&1 && grep -q "UEFI" $V/torito.txt && grep -q "BIOS" $V/torito.txt; then
  ok "cd.sh hace el CD con dos El Torito: el de la BIOS y el de UEFI"
  cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
  maquina_uefi qemu-system-x86_64 cd "-machine q35 -m 512 $SIN64 -drive if=pflash,format=raw,readonly=on,file=$F64 -drive if=pflash,format=raw,file=$V/vars64.fd -cdrom $V/cd.iso" \
    ":espera 120 ^escritorio: en marcha" ":pausa 3" ":captura uefi5"
  mira "el CD por UEFI (OVMF, q35, el lector SATA): sin instalar, al escritorio, con lo de M:" "^escritorio: en marcha"
else ko "cd.sh no hace el CD con UEFI:"; tail -n 3 $V/cd.txt $V/torito.txt | sed 's/^/        /'; fi
# 7. (GRUB 2.14, 22/12/2026) con un firmware que protege la memoria (el OVMF
# «secboot», sin claves: Secure Boot apagado, pero con
# EFI_MEMORY_ATTRIBUTE_PROTOCOL, como el coreboot/edk2 del Dell Chromebook
# 11): el GRUB 2.14 de Ubuntu deja de solo leer el código de sus módulos y
# relocator.mod escribía en el suyo al hacer «boot»: «X64 Exception Type 0E»
# antes de entrar en el núcleo (la pantalla en negro con el cursor quieto).
# uefi.sh hace el GRUB con relocator.mod arreglado (grubmods.py)
local F64S=$OV/OVMF_CODE_4M.secboot.fd gm
gm=0
for i in x86_64-efi i386-efi; do
  [ -f /usr/lib/grub/$i/relocator.mod ] || continue
  python3 -I $AQUI/nucleo32/grubmods.py $V/gmods-$i /usr/lib/grub/$i > $V/gmods.txt 2>&1 || gm=1
  python3 -I $AQUI/nucleo32/grubmods.py --mira $V/gmods-$i/relocator.mod >> $V/gmods.txt 2>&1 || gm=1
  [ "$(cmp -l /usr/lib/grub/$i/relocator.mod $V/gmods-$i/relocator.mod 2> /dev/null | wc -l)" -le 1 ] || gm=1
  [ -L $V/gmods-$i/multiboot2.mod ] || gm=1
done
if [ $gm = 0 ]; then ok "(GRUB 2.14) grubmods.py: la carpeta de módulos de GRUB EFI (de 64 y de 32 bits), con relocator.mod con su código también de escritura (un octeto, o ninguno; lo demás, lo del sistema)"
else ko "(GRUB 2.14) grubmods.py no hace la carpeta de módulos: $(tail -1 $V/gmods.txt)"; fi
rm -rf $V/gmods-x86_64-efi $V/gmods-i386-efi
if [ -f $F64S ]; then
  local Q64S="-machine q35,smm=on -global driver=cfi.pflash01,property=secure,value=on -m 512 $SIN64 -drive if=pflash,format=raw,readonly=on,file=$F64S -drive if=pflash,format=raw,file=$V/vars64.fd"
  # (con el equipo cargado, este OVMF (con SMM) a veces no llega a leer la
  # memoria USB, «BdsDxe: failed to load ... Not Found», y no arranca nada:
  # no es lo que se prueba; otra vez, hasta tres)
  for i in 1 2 3; do
    cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
    cp $V/usb.img $V/u1.img
    maquina_uefi qemu-system-x86_64 prot "$Q64S -device qemu-xhci,id=x -drive if=none,id=u,file=$V/u1.img,format=raw -device usb-storage,bus=x.0,drive=u" ":espera 150 ^escritorio: en marcha\|BdsDxe: failed to load" ":pausa 2"
    grep -aq "BdsDxe: failed to load" $V/prot.sal || break
  done
  if grep -q "^escritorio: en marcha" $S && ! grep -aq "X64 Exception" $V/prot.sal; then
    ok "(GRUB 2.14) con un firmware que protege la memoria (OVMF secboot sin claves, como el del Dell Chromebook 11), la memoria USB arranca hasta el escritorio: sin «X64 Exception» en el «boot» de GRUB"
  else ko "(GRUB 2.14) con el firmware que protege la memoria, la memoria USB no arranca: $(tr -d '\r' < $V/prot.sal | grep -a 'X64 Exception\|^RIP' | head -2 | cut -c1-80 | paste -sd '|')"; fi
  if grep -aq "Hispa-Pentium: GRUB lee el nucleo (/ESCRIT8.BIN)" $V/prot.sal && grep -aq "Hispa-Pentium: leido. GRUB entra en el nucleo" $V/prot.sal; then
    ok "(RASTRO) y GRUB dice en la pantalla lo que hace: que lee el núcleo y que entra en él"
  else ko "(RASTRO) GRUB no dice que lee el núcleo y que entra en él"; fi
  if [ -f $V/cd.iso ]; then
    for i in 1 2 3; do
      cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
      maquina_uefi qemu-system-x86_64 cdprot "$Q64S -cdrom $V/cd.iso" ":espera 200 ^escritorio: en marcha\|BdsDxe: failed to load" ":pausa 2"
      grep -aq "BdsDxe: failed to load" $V/cdprot.sal || break
    done
    if grep -q "^escritorio: en marcha" $S && ! grep -aq "X64 Exception" $V/cdprot.sal; then
      ok "(GRUB 2.14) y el CD, con ese firmware, también: al escritorio (su relocator.mod, el arreglado, en /boot/grub/x86_64-efi)"
    else ko "(GRUB 2.14) con el firmware que protege la memoria, el CD no arranca: $(tr -d '\r' < $V/cdprot.sal | grep -a 'X64 Exception\|^RIP' | head -2 | cut -c1-80 | paste -sd '|')"; fi
  fi
else
  echo "  (sin el OVMF de Secure Boot ($F64S) no se prueba el firmware que protege la memoria)"
fi
# 8. (RASTRO) el rastro del arranque en la pantalla del firmware: con
# «pruebarastro» el núcleo se para antes de encender la paginación, con sus
# cuatro pasos pintados arriba a la izquierda (letras blancas, al doble a
# 1280 x 800: cuatro líneas de 36 puntos desde el 4) y nada en la quinta
cp $OV/OVMF_VARS_4M.fd $V/vars64.fd
cp $V/usb.img $V/u1.img
sed 's|^  multiboot2 /ESCRIT8.BIN escritorio|& pruebarastro|' $V/grub.cfg > $V/grub-rastro.cfg
mcopy -o -i $V/u1.img@@1M $V/grub-rastro.cfg ::boot/grub/grub.cfg
maquina_uefi qemu-system-x86_64 rastro "$Q64 -device qemu-xhci,id=x -drive if=none,id=u,file=$V/u1.img,format=raw -device usb-storage,bus=x.0,drive=u" ":espera 90 ^rastro: parado en el paso 4" ":pausa 1" ":captura uefi7"
mira "(RASTRO) con «pruebarastro» el núcleo se para en el paso 4, antes de encender la paginación" "^rastro: parado en el paso 4 (pruebarastro)"
if [ -f $G/uefi7.ppm ] && python3 -I - $G/uefi7.ppm <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()
cab = d.split(b'\n', 3)
an, al = map(int, cab[1].split())
px = cab[3]
esc = 2 if an >= 1280 else 1
def blancos(y0, y1):
    n = 0
    for y in range(y0, y1):
        f = px[y * an * 3:(y * an + an // 2) * 3]
        n += sum(1 for i in range(0, len(f), 3) if f[i:i + 3] == b'\xff\xff\xff')
    return n
lineas = [blancos(4 + k * 18 * esc, 4 + k * 18 * esc + 16 * esc) for k in range(5)]
sys.exit(0 if all(v > 300 for v in lineas[:4]) and lineas[4] == 0 else 1)
PY
then ok "(RASTRO) y en la pantalla del firmware se ven sus cuatro pasos (cuatro líneas de letras blancas arriba a la izquierda, y la quinta vacía): en un equipo sin puerto serie, la foto dice hasta dónde llegó"
else ko "(RASTRO) los cuatro pasos del arranque no se ven en la pantalla (uefi7)"; fi
[ -n "${CAPTURAS_A:-}" ] && { mkdir -p "$CAPTURAS_A"; cp $G/uefi*.ppm "$CAPTURAS_A"/ 2> /dev/null; }
return 0
}
