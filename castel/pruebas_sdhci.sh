# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_sdhci.sh - (SDHCI) la parte 53 de pruebas.sh (SOLO=sdhci), que lee
# este archivo («.»): la función parte_sdhci, con los ayudantes de pruebas.sh
# (ok, ko, mira, sano, saca) y sus carpetas ($AQUI, $P, $G).
#
# Las tarjetas SD y el eMMC por una controladora SDHCI (nucleo32/sdhci.cas,
# sdacpi.cas; acpi/pentium/sdhci.c). QEMU da la sdhci-pci (de la norma 2.00
# o, con sd-spec-version=3, de la 3.00) con su tarjeta (sd-card: SDSC hasta 1
# GB, SDHC por encima; la imagen, de una potencia de 2):
#   1. leer y escribir por ADMA2 una SDSC con FAT32 (sin tabla): el
#      intérprete crea, copia y borra, y fsck.fat y mtools ven lo escrito;
#   2. una SDHC de 4 GB con GPT, por PIO («sdhcipio») y con la norma 3.00;
#   3. sin tarjeta (la ranura vacía): lo dice enseguida; sin «escritura», ni
#      un sector escrito;
#   4. el modo ACPI: una SSDT de prueba (tests/acpi/hazsdhci.py) dice la
#      controladora (80860F16, con su _CRS) y la SDIO (INT33BB, la del Wi-Fi:
#      el núcleo no la toca; ACPI.BIN la apunta en \SDIO.TXT, lo de la parte
#      57); con «sdhcisinpci», el núcleo solo la conoce por ACPI.BIN (la
#      llamada 160) y la tarjeta sale como disco nuevo (y, como QEMU no deja
#      el DMA sin el PCI, se ve el paso de ADMA2 a PIO); dada a mano
#      («sdhci=XXXXXXXX»); y aprendida: \SDHCI.TXT en la memoria USB, que vale
#      en el arranque siguiente sin ACPI.BIN, y no en otro equipo;
#   5. INSTALAR en la tarjeta SD (elegida la primera aunque haya un disco
#      SATA), con la FAT32 sana y el sistema dentro.
# Lo que QEMU no tiene: el eMMC (-device emmc es de QEMU 9.2; aquí, la 8.2),
# las controladoras de Intel (Bay Trail) y el modo ACPI de verdad.
parte_sdhci() {
echo "== Hispa-Pentium: las tarjetas SD y el eMMC (SDHCI: sdhci-pci de QEMU; el modo ACPI con una SSDT) (SDHCI) =="
local X=$P/sdhci S I K f INST base
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for u in uordenes:ORDENES uhola:HOLA; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${u%%:*}.cas -o $X/x.asm > /dev/null && nasm -f bin $X/x.asm -o $X/${u##*:}.BIN || { ko "${u%%:*}.cas no compila"; return; }
done
if ! bash $AQUI/../acpi/pentium/hacer.sh $X/ACPI.BIN > $X/acpi.txt 2>&1; then ko "acpi/pentium/hacer.sh no hace ACPI.BIN: $(tail -n 1 $X/acpi.txt)"; return; fi
if ! $AQUI/nucleo32/disco.sh $X/d32.img 32 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
# la tarjeta: lo de d32.img (FAT32 de 40 MB, sin tabla) en una de 64 MB
sdhc_tarjeta() { rm -f $1; truncate -s 64M $1; dd if=$X/d32.img of=$1 conv=notrunc status=none; }

# ---- 1. una SDSC de 64 MB, por ADMA2: leer y escribir ----
I=$X/sd1.img; sdhc_tarjeta $I
ESCRIBE=1 SD=$I MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN sdhci "dir textos" ordenes escribe "echo Querida señora: ¿qué tal está? > maría.txt" \
  "copy textos\\largo.txt copia.txt" "md obra" "copy *.bat obra" "del obra\\lote.bat" salir disco apagar > $X/sd1.sal 2>&1
S=$X/sd1.sal
mira "SDHCI: la controladora del PCI (clase 08 05), la tarjeta SD (CMD0, CMD8, ACMD41, CID, CSD, SCR), 4 bits y alta velocidad, y la FAT32 encima (C:)" \
  "^sdhci: en el PCI, 00:0[0-9A-F]\.0: 1B36:0007, clase 080501$" "^sdhci: controladora en [0-9A-F]* (PCI), versión 2\.00, CAP 057834B4 00000000, reloj de 52 MHz, ADMA2" \
  "^sdhci: SCR [0-9A-F ]* (la norma SD" "^sdhci: tarjeta SD QEMU! (SDSC), 64 MB; ancho 4 bits; 26 MHz; ADMA2$" \
  "^disco 0: tarjeta SD QEMU! (SDSC), 64 MB, FAT32 (SD)\.$" "^disco 0: tarjeta SD QEMU! (SDSC), 131072 sectores (64 MB), LBA, SD$" "^LARGO.TXT  *17600$"
mira "SDHCI, ADMA2: el intérprete escribe en la tarjeta: crea, escribe, corta, alarga y borra archivos y carpetas, y todo queda como estaba" \
  "^escribir: leído de vuelta: 10000 octetos, 0 distintos; no se deja escribir si se abrió para leer: cierto$" \
  "^carpetas: 70 archivos en PD: 70 hechos; la carpeta tiene 72 entradas" "^escribe: todo queda como estaba (los mismos clusters libres): cierto$" \
  "^ *3 archivo(s) copiado(s)\.$" "^\[código 5\]"
if sano $I; then ok "SDHCI: fsck.fat da la tarjeta por sana ($(tail -n 1 $P/fsck.txt | sed 's/^[^:]*: //'))"
else ko "SDHCI: fsck.fat encuentra la tarjeta mal:"; sed 's/^/        /' $P/fsck.txt | head -8; fi
saca $I TEXTOS/LARGO.TXT $X/largo.txt; saca $I COPIA.TXT $X/copia.txt; saca $I "maría.txt" $X/maria.txt
if cmp -s $X/largo.txt $X/copia.txt && [ "$(iconv -f CP437 -t UTF-8 $X/maria.txt | tr -d '\r')" = "Querida señora: ¿qué tal está?" ] \
  && mdir -i $I ::OBRA 2> /dev/null | grep -q "^SINFIN  *BAT" && ! mdir -i $I ::OBRA 2> /dev/null | grep -q "^LOTE "; then
  ok "SDHCI: mtools ve lo escrito en la tarjeta: lo copiado, igual que el original; lo tecleado, con sus letras; lo borrado, borrado"
else ko "SDHCI: lo escrito no está bien en la tarjeta"; fi

# ---- 2. una SDHC de 4 GB con GPT, por PIO y con la norma 3.00 ----
I=$X/sd4g.img; rm -f $I; truncate -s 4G $I
parted -s $I mklabel gpt mkpart datos fat32 2048s 83967s mkpart windows ntfs 83968s 200000s > /dev/null 2>&1
dd if=$X/d32.img of=$I bs=512 seek=2048 conv=notrunc status=none
ESCRIBE=1 SD_NORMA=3 SD=$I ARRANQUE="ordenes sdhcipio" MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "copy textos\\largo.txt c:\\copia.txt" "md nueva" \
  "copy c:\\leeme.txt nueva" "type nueva\\leeme.txt" salir disco apagar > $X/sd4g.sal 2>&1
S=$X/sd4g.sal
mira "SDHCI: una SDHC de 4 GB (direcciones por bloques) con tabla GPT, por PIO, en una controladora de la norma 3.00: su partición FAT32 se monta" \
  "^sdhci: controladora en [0-9A-F]* (PCI), versión 3\.00, .*, PIO; " "^sdhci: tarjeta SD QEMU! (SDHC), 4096 MB; ancho 4 bits; 26 MHz; PIO$" \
  "^disco 0: tarjeta SD QEMU! (SDHC), 4096 MB, FAT32 (SD)\.$" "^sistema de archivos: FAT32, desde el sector 2048, " "^ *1 archivo(s) copiado(s)\.$" "^Este archivo está en un disco FAT"
dd if=$I of=$X/v.img bs=512 skip=2048 count=81920 status=none
saca $X/v.img COPIA.TXT $X/copia2.txt; saca $X/v.img NUEVA/LEEME.TXT $X/leeme2.txt; saca $X/d32.img LEEME.TXT $X/leeme1.txt
if sano $X/v.img && cmp -s $X/copia2.txt $X/largo.txt && cmp -s $X/leeme1.txt $X/leeme2.txt; then
  ok "SDHCI, PIO: lo escrito en la partición de la SDHC está sano (fsck.fat) e igual que el original"
else ko "SDHCI, PIO: lo escrito en la SDHC no está bien:"; sed 's/^/        /' $P/fsck.txt | head -6; fi

# ---- 3. sin tarjeta; sin permiso ----
QEMU_MAS="-device sdhci-pci" MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN sdhci hora apagar > $X/vacia.sal 2>&1
S=$X/vacia.sal
mira "SDHCI: la ranura vacía: se dice que no hay tarjeta (y se prueba igual, por si la detecta otra patilla, como en los Bay Trail), sin colgarse" \
  "^sdhci: la ranura dice que no hay tarjeta (estado [0-9A-F]*): se prueba igual$" "^sdhci: sin tarjeta (no contesta; error 0001)$" "^llevo [0-9] segundos"
I=$X/sl.img; sdhc_tarjeta $I; cp $I $X/sl0.img
SOLO_LECTURA=1 ESCRIBE=1 SD=$I ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "echo hola > nuevo.txt" "del leeme.txt" "md cosas" salir apagar > $X/sl.sal 2>&1
S=$X/sl.sal
mira "SDHCI: sin «escritura», la tarjeta es de solo lectura" "^No puedo escribir en nuevo.txt: es de solo lectura\.$" "^No puedo borrar leeme.txt: es de solo lectura\.$"
if cmp -s $I $X/sl0.img; then ok "SDHCI: y la imagen de la tarjeta queda idéntica, octeto a octeto"; else ko "SDHCI: sin permiso, la tarjeta ha cambiado"; fi

# ---- 4. el modo ACPI ----
# (la dirección de la controladora: la que le pone SeaBIOS, la de la prueba 1)
base=$(sed -n 's/^sdhci: controladora en \([0-9A-F]*\) (PCI).*/\1/p' $X/sd1.sal | head -1)
python3 -I $AQUI/../tests/acpi/hazsdhci.py ${base:-FEBF1000} $X/sdhci.aml
I=$X/acpi.img; sdhc_tarjeta $I
SD=$I MODULOS=$X/ACPI.BIN,$X/ORDENES.BIN ARRANQUE="ordenes sdhcisinpci" QEMU_MAS="-acpitable file=$X/sdhci.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 4" "type c:\\textos\\pirata.txt" salir sdhci apagar > $X/acpi.sal 2>&1
S=$X/acpi.sal
mira "SDHCI, modo ACPI: ACPI.BIN halla en la SSDT la controladora (80860F16: su _CRS con Memory32Fixed e Interrupt, su _PS0) y la SDIO del Wi-Fi (INT33BB _UID 2: para WIFI.BIN)" \
  "^ACPI: SDHCI: ._SB_\.SDHB 80860F16 _UID 1 (SD), _STA Fh: memoria en ${base}h (4096 octetos), IRQ 46, _PS0 hecho$" \
  "^ACPI: SDHCI: ._SB_\.SDHC INT33BB _UID 2 (SDIO), _STA Fh: memoria en FEB00000h (4096 octetos) (la SDIO, la del Wi-Fi)$" \
  "^ACPI: SDHCI: 2 controladoras SD/eMMC en ACPI$"
mira "SDHCI, modo ACPI: sin verla en el PCI («sdhcisinpci»), el núcleo la arranca con lo que le da ACPI.BIN (llamada 160) y la tarjeta es un disco nuevo, C:" \
  "^sdhci: en el PCI no hay controladoras SD/eMMC (clase 08 05)$" "sdhci: ACPI dice ._SB_\.SDHB (80860F16, SD), _STA Fh, en $base, IRQ 46$" \
  "^sdhci: controladora en $base (ACPI), versión 2\.00" "^disco [0-9]: tarjeta SD QEMU! (SDSC), 64 MB, C: (FAT32) (SD; de ACPI)\.$" "^un velero bergantín\.$"
mira "SDHCI: si el ADMA2 da error (en QEMU, sin el PCI no hay DMA), se sigue por PIO" "^sdhci: en $base el ADMA2 da error (0200): sigue por PIO$"
if ! grep -q "excepción\|\*\*\*\|ACPI Error\|ACPI Exception" $S; then ok "SDHCI, modo ACPI: ni una excepción del núcleo ni un error de ACPICA"
else ko "SDHCI, modo ACPI: hay excepciones o errores de ACPICA:"; grep "excepción\|\*\*\*\|ACPI Error\|ACPI Exception" $S | head -4 | sed 's/^/        /'; fi
SD=$I MODULOS=$X/ORDENES.BIN ARRANQUE="ordenes sdhcisinpci sdhci=$base sinacpi" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 Escriba AYUDA" ":pausa 1" "type c:\\textos\\pirata.txt" salir sdhci apagar > $X/mano.sal 2>&1
S=$X/mano.sal
mira "SDHCI: la controladora dada a mano en la línea del cargador («sdhci=$base»), sin ACPI: la tarjeta sale al arrancar" \
  "^sdhci: la de $base, dada en la línea del cargador$" "^sdhci: controladora en $base (la línea del cargador)" "^disco 0: tarjeta SD QEMU! (SDSC), 64 MB, FAT32 (SD)\.$" "^un velero bergantín\.$"
# aprendida: la memoria USB de arranque (X:, con ACPI.BIN) guarda \SDHCI.TXT
cp $X/d32.img $X/usb.img
mcopy -i $X/usb.img $X/ACPI.BIN ::ACPI.BIN
U="-device qemu-xhci,id=u -drive id=mu,file=$X/usb.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu"
# (con la memoria en el xHCI, SeaBIOS pone la controladora en otro sitio: el suyo, y su SSDT)
SD=$I MODULOS= ARRANQUE=sinacpi QEMU_MAS="$U" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN sdhci apagar > $X/donde.sal 2>&1
base=$(sed -n 's/^sdhci: controladora en \([0-9A-F]*\) (PCI).*/\1/p' $X/donde.sal | head -1)
python3 -I $AQUI/../tests/acpi/hazsdhci.py ${base:-FEBF1000} $X/sdhci2.aml
ESCRIBE=1 SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sdhcisinpci" QEMU_MAS="$U -acpitable file=$X/sdhci2.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" salir apagar > $X/aprende.sal 2>&1
S=$X/aprende.sal
saca $X/usb.img SDHCI.TXT $X/sdhci.txt; saca $X/usb.img ARRANQUE.TXT $X/arranque.txt
if grep -q "^sdhci: lo que ha dicho ACPI queda apuntado en .SDHCI.TXT" $S && grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}"$'\r'"$" $X/sdhci.txt \
  && grep -q "^$base 46 sd"$'\r'"$" $X/sdhci.txt && ! grep -q "FEB00000" $X/sdhci.txt \
  && grep -q "^sdhci: ACPI dice ._SB_.SDHB" $X/arranque.txt && grep -q "^disco [0-9]: tarjeta SD QEMU! (SDSC), 64 MB, C: (FAT32) (SD; de ACPI)" $X/arranque.txt; then
  ok "SDHCI: lo que dice ACPI se aprende: X:\\SDHCI.TXT (el equipo, la dirección, la IRQ y si es SD o eMMC; la SDIO no), y ARRANQUE.TXT se guarda otra vez con ello"
else ko "SDHCI: no se aprende lo que dice ACPI (\\SDHCI.TXT, ARRANQUE.TXT):"; cat $X/sdhci.txt 2> /dev/null | sed 's/^/        /'; grep "sdhci:" $S | sed 's/^/        /' | head -6; fi
ESCRIBE=1 SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sdhcisinpci sinacpi" QEMU_MAS="$U" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 120 1 Escriba AYUDA" ":pausa 1" "type c:\\textos\\pirata.txt" salir apagar > $X/recuerda.sal 2>&1
S=$X/recuerda.sal
mira "SDHCI: y en el arranque siguiente, SIN ACPI.BIN («sinacpi», como el Acer One 10), la controladora aprendida sale desde el principio" \
  "^sdhci: la de $base, aprendida de ACPI en otro arranque (.SDHCI.TXT)$" "^disco [0-9]: tarjeta SD QEMU! (SDSC), 64 MB, C: (FAT32) (SD; de ACPI)\.$" "^un velero bergantín\.$"
# (AUDITORÍA V3) un \SDHCI.TXT malo (de este equipo): una controladora en la
# memoria (la del núcleo), otra en el APIC y otra en la zona de la tarjeta
# gráfica (un aparato del PCI que no es una SD): ninguna se usa; la buena, sí
cp $X/usb.img $X/usbmalo.img
{ grep '^equipo=' $X/sdhci.txt | tr -d '\r'; printf '00200000 46 sd\nFEE00000 46 sd\nFD000000 46 sd\n%s 46 sd\n' "$base"; } | sed 's/$/\r/' > $X/SDHCIMAL.TXT
mcopy -o -i $X/usbmalo.img $X/SDHCIMAL.TXT ::SDHCI.TXT
UM="-device qemu-xhci,id=u -drive id=mu,file=$X/usbmalo.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu"
ESCRIBE=1 SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sdhcisinpci sinacpi" QEMU_MAS="$UM" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 120 1 Escriba AYUDA" ":pausa 1" "type c:\\textos\\pirata.txt" salir apagar > $X/malo.sal 2>&1
S=$X/malo.sal
mira "(auditoría) un \\SDHCI.TXT con la memoria, el APIC y la zona de la gráfica: ninguna se usa (ni se escribe en ellas); la de verdad, sí" \
  "^sdhci: 00200000 (.SDHCI\.TXT) no es la zona de un aparato: no se usa$" "^sdhci: FEE00000 (.SDHCI\.TXT) no es la zona de un aparato: no se usa$" \
  "^sdhci: FD000000 (.SDHCI\.TXT) no es la zona de un aparato: no se usa$" "^sdhci: la de $base, aprendida de ACPI en otro arranque (.SDHCI\.TXT)$" "^un velero bergantín\.$"
# (0.8.10, el Acer One 10 con «sinacpi»: ARRANQUE.TXT no decía nada de
# \SDHCI.TXT) lo que se hace con él queda siempre en el registro
saca $X/usb.img ARRANQUE.TXT $X/arranque2.txt
if grep -q "^sdhci: uso X:.SDHCI.TXT (de este equipo, [0-9A-F]\{8\} [0-9A-F]\{8\})$" $S && grep -q "^sdhci: uso X:.SDHCI.TXT" $X/arranque2.txt \
  && grep -q "^sdhci: la de $base, aprendida de ACPI en otro arranque" $X/arranque2.txt; then
  ok "SDHCI: y lo dice en ARRANQUE.TXT («uso X:\\SDHCI.TXT (de este equipo, ...)» y la controladora aprendida)"
else ko "SDHCI: ARRANQUE.TXT no dice qué hace con \\SDHCI.TXT:"; grep "sdhci" $X/arranque2.txt | sed 's/^/        /' | head -4; fi
ESCRIBE=1 SD=$I MODULOS= MAQUINA=q35 ARRANQUE="ordenes escritura=usb unidad=X sdhcisinpci sinacpi" QEMU_MAS="$U" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN salir apagar > $X/otro.sal 2>&1
S=$X/otro.sal
if grep -q "^sdhci: X:.SDHCI.TXT es de otro equipo (dice [0-9A-F]\{8\} [0-9A-F]\{8\}; este es [0-9A-F]\{8\} [0-9A-F]\{8\}): no se usa$" $S && ! grep -q "aprendida de ACPI" $S; then
  ok "SDHCI: en otro equipo (q35: otro puente principal) lo aprendido no se usa (no se tocan direcciones que allí son otra cosa)"
else ko "SDHCI: lo aprendido se usa en otro equipo:"; grep "sdhci" $S | sed 's/^/        /' | head -4; fi
cp $X/usb.img $X/usb2.img; mdel -i $X/usb2.img ::SDHCI.TXT
SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X sdhcisinpci sinacpi" QEMU_MAS="${U/usb.img/usb2.img}" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN salir apagar > $X/noesta.sal 2>&1
S=$X/noesta.sal
mira "SDHCI: sin \\SDHCI.TXT (la memoria grabada otra vez), lo dice: «no está en X:»" "^sdhci: .SDHCI.TXT no está en X: (lo aprende un arranque con ACPI.BIN)$"

# (BAY-TRAIL, 30/11) la memoria PUBLICADA en una tableta Bay Trail con LPSS en
# modo ACPI (el Acer One 10: «tabletasim» y «sdhcisinpci» lo hacen en QEMU):
# sin nada aprendido y SIN «sinacpi», ACPI.BIN arranca solo para aprender
# («acpiaprende»), la tarjeta sale en ese mismo arranque, X:\SDHCI.TXT queda
# escrito y el servicio se para; en el arranque siguiente, sin ACPI desde el
# principio (como «sinacpi») con lo aprendido
cp $X/usb2.img $X/usbt.img
UT="-device qemu-xhci,id=u -drive id=mu,file=$X/usbt.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu"
ESCRIBE=1 SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sdhcisinpci tabletasim" QEMU_MAS="$UT -acpitable file=$X/sdhci2.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 120 1 Escriba AYUDA" ":pausa 1" "type c:\\textos\\pirata.txt" salir apagar > $X/tab1.sal 2>&1
S=$X/tab1.sal
mira "(Bay Trail) la tableta sin lo aprendido y sin «sinacpi»: ACPI.BIN solo para aprender; la tarjeta (de ACPI) sale en ese mismo arranque y el servicio se para" \
  "^acpi: tableta Bay Trail/Cherry Trail (LPSS en modo ACPI) sin lo aprendido de este equipo: el servicio de ACPI lo aprende en este arranque y se para" \
  "^ACPI: «acpiaprende»: solo aprender lo de esta tableta y acabar$" "^ACPI: «acpiaprende»: aprendido; el servicio de ACPI se para" \
  "^acpi: aprendido (1 controladoras SD/eMMC); el servicio de ACPI, parado: se sigue sin ACPI$" \
  "^disco [0-9]: tarjeta SD QEMU! (SDSC), 64 MB, C: (FAT32) (SD; de ACPI)\.$" "^un velero bergantín\.$"
saca $X/usbt.img SDHCI.TXT $X/sdhcit.txt
if grep -q "^$base 46 sd"$'\r'"$" $X/sdhcit.txt && ! grep -q "ACPI: apm\|ACPI: SALUD" $S; then ok "(Bay Trail) y deja X:\\SDHCI.TXT aprendido (sin quedarse leyendo la batería)"
else ko "(Bay Trail) no deja X:\\SDHCI.TXT:"; cat $X/sdhcit.txt 2> /dev/null | sed 's/^/        /'; fi
ESCRIBE=1 SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sdhcisinpci tabletasim" QEMU_MAS="$UT -acpitable file=$X/sdhci2.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 42" "type c:\\textos\\pirata.txt" salir apagar > $X/tab2.sal 2>&1
S=$X/tab2.sal
mira "(Bay Trail) y en el arranque siguiente (la misma línea, sin «sinacpi»), sin ACPI desde el principio con lo aprendido" \
  "^acpi: tableta Bay Trail/Cherry Trail (LPSS en modo ACPI) con lo aprendido en X: " "^sdhci: la de $base, aprendida de ACPI en otro arranque (.SDHCI.TXT)$" \
  "^disco [0-9]: tarjeta SD QEMU! (SDSC), 64 MB, C: (FAT32) (SD; de ACPI)\.$" "^un velero bergantín\.$"
if ! grep -q "el servicio de ACPI (ACPI.BIN) en marcha" $S; then ok "(Bay Trail) ni se pone en marcha ACPI.BIN"; else ko "(Bay Trail) con lo aprendido se pone en marcha ACPI.BIN"; fi
saca $X/usbt.img ARRANQUE.TXT $X/arrt0.txt; iconv -f CP437 -t UTF-8 $X/arrt0.txt | tr -d '\r' > $X/arrt.txt
if grep -q "^== resumen: lo encontrado (y lo que falta) ==" $X/arrt.txt && grep -q "^  ACPI: tableta Bay Trail/Cherry Trail: sin ACPI, con lo aprendido" $X/arrt.txt \
  && grep -q "^  disco [0-9] (SD): tarjeta SD QEMU! (SDSC), 64 MB" $X/arrt.txt && grep -q "^  FALTA el eMMC" $X/arrt.txt && grep -q "^  FALTA la pantalla táctil" $X/arrt.txt \
  && grep -q "^== fin del resumen ==" $X/arrt.txt; then
  ok "(Bay Trail) X:\\ARRANQUE.TXT acaba con el resumen: lo encontrado (la SD) y lo que falta (el eMMC, la pantalla táctil...)"
else ko "(Bay Trail) ARRANQUE.TXT sin el resumen:"; sed -n '/== resumen/,/== fin/p' $X/arrt.txt | sed 's/^/        /' | head -20; fi
ESCRIBE=1 SD=$I MODULOS= ARRANQUE="ordenes escritura=usb unidad=X sdhcisinpci" QEMU_MAS="$UT -acpitable file=$X/sdhci2.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  salir apagar > $X/tab3.sal 2>&1
S=$X/tab3.sal
if ! grep -q "^acpi: tableta" $S && grep -q "el servicio de ACPI (ACPI.BIN) en marcha" $S; then ok "(Bay Trail) en un equipo que no es una tableta Bay Trail (sin «tabletasim»), ACPI como siempre"
else ko "(Bay Trail) un PC normal se toma por tableta:"; grep "acpi" $S | head -4 | sed 's/^/        /'; fi

# ---- 5. INSTALAR en la tarjeta SD ----
if [ "$(id -u)" = 0 ] && command -v grub-install > /dev/null && [ -d /usr/lib/grub/i386-pc ]; then
  # (SDHCI_USB=imagen: una memoria ya hecha por usb.sh, para no hacerla otra vez)
  [ -f $G/usb.img ] || { [ -n "${SDHCI_USB:-}" ] && mkdir -p $G && cp "$SDHCI_USB" $G/usb.img; }
  [ -f $G/usb.img ] || $AQUI/nucleo32/usb.sh $G/usb.img > $X/usb.txt 2>&1
  K=$X/kit; mkdir -p $K
  INST=
  for f in ESCRIT8.BIN:NUCLEO.BIN INSTALAR.BIN ASISTE.BIN ORDENES.BIN BLOC.BIN CONSOLA.BIN EQUIPO.BIN HOLA.BIN INSTALA/LEEME.TXT:LEEME.TXT INSTALA/MANUAL.TXT:MANUAL.TXT INSTALA/BOOT.IMG:BOOT.IMG INSTALA/CORE.IMG:CORE.IMG; do
    mcopy -n -i $G/usb.img@@1M ::${f%%:*} $K/${f##*:} > /dev/null 2>&1
    INST=$INST${INST:+,}$K/${f##*:}
  done
  # (UEFI) y el arranque por UEFI del disco instalado: los GRUB EFI que van a \EFI\BOOT
  for f in BOOTIA32.EFI BOOTX64.EFI; do
    if mcopy -n -i $G/usb.img@@1M ::INSTALA/EFI/$f $K/$f > /dev/null 2>&1; then
      INST=$INST,$K/$f; printf '%s=EFI\\BOOT\r\n' $f >> $K/CARPETAS.TXT
    fi
  done
  [ -f $K/CARPETAS.TXT ] && INST=$INST,$K/CARPETAS.TXT
  # (INSTALAR, el de este árbol)
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uinstala.cas -o $X/x.asm > /dev/null && nasm -f bin $X/x.asm -o $K/INSTALAR.BIN
  I=$X/inst.img; rm -f $I; truncate -s 512M $I
  truncate -s 300M $X/sata.img
  # (0.8.10, el Acer One 10 instalado en el eMMC: el sistema no veía su
  # disco) lo aprendido, \SDHCI.TXT, en el medio de instalación: dónde pone
  # SeaBIOS la controladora con estos mismos aparatos
  SD=$I SATA=$X/sata.img MODULOS= ARRANQUE=sinacpi $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN sdhci apagar > $X/dondei.sal 2>&1
  basei=$(sed -n 's/^sdhci: controladora en \([0-9A-F]*\) (PCI).*/\1/p' $X/dondei.sal | head -1)
  printf '; Hispa-Pentium: las controladoras SD/eMMC que ha dicho ACPI en este equipo (sdacpi.cas)\r\nequipo=12378086 11001AF4\r\n%s 46 sd\r\n' "${basei:-FEBF1000}" > $K/SDHCI.TXT
  INST=$INST,$K/SDHCI.TXT
  # (JUNTA-0831) las esperas de INSTALAR, por lo que dice la serie («instalar: bienvenida», «instalar: terminado») y con
  # pausa entre pantalla y pantalla: con el PC cargado (la batería entera a la vez) las pausas fijas de antes (1 s hasta
  # la bienvenida, 6 s para instalar, 0,3 s entre Intro e Intro) no llegaban y fallaban una o dos de estas cuatro
  # instalaciones, cada vez una distinta; sola, la parte daba 98 bien y 0 mal. Y arriba, antes de teclear «type ...» se
  # espera al intérprete («Escriba AYUDA»): lo tecleado antes de tiempo se pierde (como en pruebas_grandes.sh)
  CAPTURAS=$X ESCRIBE=1 SD=$I SATA=$X/sata.img MODULOS=$INST ARRANQUE="instalar unidad=M" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 instalar: bienvenida" ":pausa 2" \
    ":tecla ret" ":pausa 2" ":texto s1" ":tecla ret" ":pausa 2" ":texto s2" ":tecla ret" ":hasta 180 1 instalar: terminado" ":pausa 3" ":texto s3" ":tecla ret" > $X/inst.sal 2>&1
  S=$X/inst.sal
  if grep -q "Disco 1   SATA  QEMU HARDDISK  *300 MB" $X/s1.txt && grep -q "Disco 2   SD    tarjeta SD QEMU! (SDSC)  *512 MB" $X/s1.txt \
    && grep -q "(tarjeta SD: se puede instalar aquí sin tocar el eMMC)" $X/s1.txt && grep -q "Disco:      SD  tarjeta SD QEMU! (SDSC), 512 MB" $X/s2.txt \
    && grep -q "^instalar: disco 1, SD, 512 MB, se puede: 1$" $S && grep -q "Hispa-Pentium está instalado" $X/s3.txt; then
    ok "INSTALAR: la tarjeta SD sale en la lista (con lo que es) y, con un disco SATA también, es la elegida de entrada; se instala en ella"
  else ko "INSTALAR no ofrece bien la tarjeta SD:"; sed 's/^/        /' $X/s1.txt | sed -n 4,16p; fi
  dd if=$I of=$X/vol.img bs=512 skip=2048 conv=sparse status=none
  if fsck.fat -n $X/vol.img > $X/fsck.txt 2>&1 && mdir -i $X/vol.img ::HISPA 2> /dev/null | grep -q "^NUCLEO  *BIN" && cmp -s -n 440 $I $K/BOOT.IMG \
    && cmp -s <(mcopy -n -i $X/vol.img ::HISPA/ORDENES.BIN - 2> /dev/null) $K/ORDENES.BIN && cmp -s <(head -c 1M $X/sata.img) <(head -c 1M /dev/zero); then
    ok "INSTALAR en la tarjeta SD: la FAT32 sana (fsck.fat), el sistema en \\HISPA y GRUB en el MBR; el disco SATA, sin tocar"
  else ko "lo instalado en la tarjeta SD no está bien:"; sed 's/^/        /' $X/fsck.txt | head -6; fi
  # (0.8.10) \SDHCI.TXT, a la raíz de lo instalado, y la controladora en la
  # línea del núcleo de GRUB.CFG (« sdhci=...»): sin ACPI ni el PCI
  # («sdhcisinpci»), el sistema instalado ve su disco con esa línea
  rm -f $X/cfgi.txt $X/sdhcii.txt; mcopy -n -i $X/vol.img ::HISPA/GRUB.CFG $X/cfgi.txt > /dev/null 2>&1; mcopy -n -i $X/vol.img ::SDHCI.TXT $X/sdhcii.txt > /dev/null 2>&1
  if grep -q "multiboot /HISPA/NUCLEO.BIN escritorio escritura sdhci=$basei$" $X/cfgi.txt && grep -q "multiboot /HISPA/NUCLEO.BIN ordenes escritura sdhci=$basei$" $X/cfgi.txt \
    && grep -q "^$basei 46 sd" $X/sdhcii.txt && ! grep -q "sindisco.*sdhci=" $X/cfgi.txt && grep -q "^instalar: las controladoras SD/eMMC de .SDHCI.TXT, en el GRUB.CFG: sdhci=$basei$" $S; then
    ok "INSTALAR: \\SDHCI.TXT de la memoria va a la raíz de lo instalado y su controladora, a la línea del núcleo de GRUB.CFG (« sdhci=$basei»)"
  else ko "INSTALAR no pasa \\SDHCI.TXT a lo instalado:"; grep -n "NUCLEO.BIN" $X/cfgi.txt | sed 's/^/        /' | head -4; fi
  l=$(sed -n 's/^ *multiboot \/HISPA\/NUCLEO.BIN \(ordenes escritura.*\)$/\1/p' $X/cfgi.txt | head -1)
  # ((CLAVES, 0.8.17) como si ya hubiera pasado el primer arranque: si no, en texto pregunta el primer usuario;
  # y con usuarios, la consola del núcleo es de un administrador: al salir de ORDENES, entra Prueba otra vez)
  printf '[hispa]\r\nusuario=Prueba\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPA.INI; mcopy -o -i "$I@@1M" $X/HISPA.INI ::HISPA/HISPA.INI
  ESCRIBE=1 SD=$I SATA=$X/sata.img MODULOS= ARRANQUE="$l sdhcisinpci sinacpi" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "dir c:\\hispa\\equipo.bin" salir Prueba sdhci apagar > $X/arrinst.sal 2>&1
  S=$X/arrinst.sal
  mira "y arrancado con su línea («$l», «sdhcisinpci sinacpi»: como el eMMC del Acer, que solo dice ACPI), el sistema instalado ve su disco (C:, la tarjeta) y lo suyo" \
    "^sdhci: la de $basei, dada en la línea del cargador$" "^disco [0-9]: tarjeta SD QEMU! (SDSC), 512 MB, FAT32 (SD)\.$" "equipo.bin es un archivo de [0-9]* octetos"
  if ! grep -q "^arranque: no se ve ningún disco" $S; then ok "y no dice que no ve ningún disco"; else ko "dice que no ve el disco"; fi
  # (UEFI) el arranque por UEFI de lo instalado (las tabletas Bay Trail no tienen otro)
  # (0.8.12) con \SDHCI.TXT en el medio, las entradas llevan « sdhci=...» (las
  # dos maneras: multiboot y multiboot2; desde la 0.8.10, y aquí no se miraba)
  if [ -f $K/BOOTIA32.EFI ]; then
    rm -f $X/cfg.txt; mcopy -n -i $X/vol.img ::HISPA/GRUB.CFG $X/cfg.txt > /dev/null 2>&1
    if mdir -i $X/vol.img ::EFI/BOOT 2> /dev/null | grep -q "^BOOTIA32 *EFI" && cmp -s <(mcopy -n -i $X/vol.img ::EFI/BOOT/BOOTIA32.EFI - 2> /dev/null) $K/BOOTIA32.EFI \
      && grep -q "^    multiboot2 /HISPA/NUCLEO.BIN escritorio escritura sdhci=$basei$" $X/cfg.txt && grep -q "^    multiboot /HISPA/NUCLEO.BIN escritorio escritura sdhci=$basei$" $X/cfg.txt \
      && grep -q "^    module2 /HISPA/ORDENES.BIN ORDENES.BIN$" $X/cfg.txt && grep -q "^set modo=800x600x32,800x600,auto$" $X/cfg.txt && grep -q "(arranca por la BIOS y por UEFI" $X/s2.txt; then
      ok "INSTALAR con los GRUB EFI: \\EFI\\BOOT\\BOOTIA32.EFI (y BOOTX64.EFI) en la tarjeta, y GRUB.CFG con las entradas de las dos maneras (multiboot y multiboot2)"
    else ko "INSTALAR no deja bien el arranque por UEFI:"; mdir -i $X/vol.img ::EFI/BOOT 2>&1 | sed 's/^/        /' | head -9; grep -n "multiboot\|module" $X/cfg.txt | sed 's/^/        /' | head -12; fi
    if [ -f /usr/share/OVMF/OVMF32_CODE_4M.fd ]; then
      cp /usr/share/OVMF/OVMF32_VARS_4M.fd $X/vars32.fd; cp $I $X/inst2.img
      V=$X maquina_uefi qemu-system-i386 inst32 "-machine q35 -m 512 -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF32_CODE_4M.fd -drive if=pflash,format=raw,file=$X/vars32.fd -device qemu-xhci,id=x -drive if=none,id=u,file=$X/inst2.img,format=raw -device usb-storage,bus=x.0,drive=u" \
        ":espera 90 ^escritorio: en marcha" ":pausa 2"
      S=$X/inst32.txt
      mira "lo instalado en la tarjeta arranca por UEFI de 32 bits (OVMF ia32, como el Acer One 10): su GRUB EFI, \\HISPA\\GRUB.CFG, multiboot2 y el escritorio" \
        "^arranque: por UEFI (32 bits, GOP .*la línea del cargador: escritorio escritura sdhci=$basei$" "^escritorio: en marcha"
    fi
  fi
  # (0.8.12b, el Acer One 10: lo instalado se quedaba parado con ACPI.BIN) el
  # menú instalado lleva siempre una entrada «SIN ACPI» con el USB; y con
  # «sinacpi» en la línea de Instalar, lo instalado la hereda (la otra entrada
  # es la «CON ACPI»); con «sin8042» (el Acer no tiene 8042: el núcleo lo ve
  # por su puerto 64h, que lee FFh), la de emergencia no deja el USB
  if grep -q "multiboot /HISPA/NUCLEO.BIN escritorio escritura sinacpi sdhci=$basei$" $X/cfgi.txt && grep -q 'Hispa-Pentium SIN ACPI (si se queda parado' $X/cfgi.txt \
    && grep -q "multiboot /HISPA/NUCLEO.BIN escritorio sindisco sinusb sinred sinacpi$" $X/cfgi.txt; then
    ok "INSTALAR: el menú instalado lleva también «Hispa-Pentium SIN ACPI» (con el USB y « sdhci=...»), y la de emergencia sigue sin el USB (hay 8042)"
  else ko "INSTALAR no pone la entrada «SIN ACPI» en el menú instalado:"; grep -n "menuentry\|NUCLEO.BIN" $X/cfgi.txt | sed 's/^/        /' | head -12; fi
  # (0.8.12b) y \SDHCI.TXT, \SDIO.TXT y X:\FIRMWARE, de la memoria USB (X:): el
  # cargador no los trae (antes, sin módulo, lo instalado en el eMMC del Acer
  # se quedaba sin « sdhci=...» y sin ACPI no veía su disco)
  INST3=${INST%,$K/SDHCI.TXT}
  rm -f $X/usb3.img; truncate -s 16M $X/usb3.img; mkfs.fat -F 16 -n MEMORIA $X/usb3.img > /dev/null
  cp $K/SDHCI.TXT $X/sdhci3.txt; printf 'equipo=12378086 11001AF4\r\nsdio=prueba\r\n' > $X/sdio3.txt
  head -c 32108 /dev/urandom > $X/fw3.bin; printf 'licencia de prueba\r\n' > $X/lic3.txt
  mcopy -i $X/usb3.img $X/sdhci3.txt ::SDHCI.TXT; mcopy -i $X/usb3.img $X/sdio3.txt ::SDIO.TXT
  mmd -i $X/usb3.img ::FIRMWARE; mcopy -i $X/usb3.img $X/fw3.bin ::FIRMWARE/rtl8723bs_nic.bin; mcopy -i $X/usb3.img $X/lic3.txt ::FIRMWARE/LICENCE.rtlwifi_firmware.txt
  U3="-device qemu-xhci,id=u -drive id=mu,file=$X/usb3.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu"
  I=$X/inst3.img; rm -f $I; truncate -s 512M $I
  CAPTURAS=$X ESCRIBE=1 SD=$I SATA=$X/sata.img MODULOS=$INST3 QEMU_MAS="$U3" ARRANQUE="instalar unidad=M sinacpi sin8042" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
    ":tecla ret" ":texto t1" ":tecla ret" ":texto t2" ":tecla ret" ":pausa 6" ":texto t3" ":tecla ret" > $X/inst3.sal 2>&1
  S=$X/inst3.sal
  dd if=$I of=$X/vol3.img bs=512 skip=2048 conv=sparse status=none
  rm -f $X/cfg3.txt; mcopy -n -i $X/vol3.img ::HISPA/GRUB.CFG $X/cfg3.txt > /dev/null 2>&1
  if grep -q "Hispa-Pentium está instalado" $X/t3.txt && grep -q "^instalar: «sinacpi» en la línea del cargador" $S && grep -q "^instalar: el equipo no tiene 8042" $S \
    && [ "$(grep -m1 'NUCLEO.BIN escritorio escritura' $X/cfg3.txt | sed 's/^ *//')" = "multiboot2 /HISPA/NUCLEO.BIN escritorio escritura sinacpi sdhci=$basei" -o "$(grep -m1 'NUCLEO.BIN escritorio escritura' $X/cfg3.txt | sed 's/^ *//')" = "multiboot /HISPA/NUCLEO.BIN escritorio escritura sinacpi sdhci=$basei" ] \
    && grep -q 'Hispa-Pentium CON ACPI' $X/cfg3.txt && grep -q "multiboot /HISPA/NUCLEO.BIN escritorio escritura sdhci=$basei$" $X/cfg3.txt \
    && grep -q "multiboot /HISPA/NUCLEO.BIN ordenes escritura sinacpi sdhci=$basei$" $X/cfg3.txt \
    && grep -q "multiboot /HISPA/NUCLEO.BIN escritorio sindisco sinred sinacpi$" $X/cfg3.txt && ! grep -q "sinusb" $X/cfg3.txt && fsck.fat -n $X/vol3.img > /dev/null 2>&1; then
    ok "INSTALAR con «sinacpi sin8042» (la memoria del Acer One 10): lo instalado arranca sin ACPI (la segunda, «CON ACPI»), y la de emergencia, con el USB (el teclado)"
  else ko "INSTALAR no hereda «sinacpi» o «sin8042»:"; grep -n "menuentry\|NUCLEO.BIN" $X/cfg3.txt | sed 's/^/        /' | head -14; grep "^instalar:" $S | sed 's/^/        /' | head -6; fi
  if cmp -s <(mcopy -n -i $X/vol3.img ::SDHCI.TXT - 2> /dev/null) $X/sdhci3.txt && cmp -s <(mcopy -n -i $X/vol3.img ::SDIO.TXT - 2> /dev/null) $X/sdio3.txt \
    && cmp -s <(mcopy -n -i $X/vol3.img ::HISPA/FIRMWARE/RTL872~1.BIN - 2> /dev/null) $X/fw3.bin && mdir -i $X/vol3.img ::HISPA/FIRMWARE 2> /dev/null | grep -q "^LICENC~1 TXT" \
    && grep -q '^instalar: X:.SDHCI.TXT (lo aprendido en este equipo), también$' $S && grep -q '^instalar: X:.FIRMWARE.RTL872~1.BIN (32108 octetos), a .HISPA.FIRMWARE$' $S; then
    ok "INSTALAR: \\SDHCI.TXT y \\SDIO.TXT de la memoria USB (X:, sin venir como módulos) van a lo instalado (y su « sdhci=...» al GRUB.CFG), y X:\\FIRMWARE, a C:\\FIRMWARE"
  else ko "INSTALAR no se lleva lo de la memoria USB (X:):"; mdir -i $X/vol3.img :: 2>&1 | sed 's/^/        /' | head -12; mdir -i $X/vol3.img ::FIRMWARE 2>&1 | sed 's/^/        /' | head -6; grep "^instalar:" $S | sed 's/^/        /' | head -8; fi
  # sin \SDHCI.TXT en ningún sitio: lo que diga la línea del cargador (« sdhci=...»,
  # como la entrada Instalar de la memoria del Acer One 10)
  mdel -i $X/usb3.img ::SDHCI.TXT
  I=$X/inst4.img; rm -f $I; truncate -s 512M $I
  CAPTURAS=$X ESCRIBE=1 SD=$I SATA=$X/sata.img MODULOS=$INST3 QEMU_MAS="$U3" ARRANQUE="instalar unidad=M sinacpi registro sdhci=$basei" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 instalar: bienvenida" ":pausa 2" \
    ":tecla ret" ":pausa 2" ":texto u1" ":tecla ret" ":pausa 2" ":texto u2" ":tecla ret" ":hasta 180 1 instalar: terminado" ":pausa 3" ":texto u3" ":tecla ret" > $X/inst4.sal 2>&1
  S=$X/inst4.sal
  dd if=$I of=$X/vol4.img bs=512 skip=2048 conv=sparse status=none
  rm -f $X/cfg4.txt; mcopy -n -i $X/vol4.img ::HISPA/GRUB.CFG $X/cfg4.txt > /dev/null 2>&1
  if grep -q "Hispa-Pentium está instalado" $X/u3.txt && grep -q "multiboot /HISPA/NUCLEO.BIN escritorio escritura sinacpi registro sdhci=$basei$" $X/cfg4.txt \
    && grep -q "^instalar: las controladoras SD/eMMC de la línea del cargador, en el GRUB.CFG: sdhci=$basei$" $S; then
    ok "INSTALAR sin \\SDHCI.TXT y con « sdhci=$basei» en su línea: lo instalado la lleva en la suya (y arranca sin ACPI; con «registro», heredado, deja C:\\ARRANQUE.TXT)"
  else ko "INSTALAR no pasa « sdhci=...» de su línea a lo instalado:"; grep -n "NUCLEO.BIN" $X/cfg4.txt | sed 's/^/        /' | head -6; grep "^instalar:" $S | sed 's/^/        /' | head -6; fi
  # (BAY-TRAIL, 30/11) la entrada Instalar de la memoria PUBLICADA («instalar
  # unidad=M», sin «sinacpi» ni « sdhci=») en la tableta: (a) con lo aprendido
  # en X: por un arranque normal (\SDHCI.TXT, \I2C.TXT, \UART.TXT): el núcleo
  # lo lee de X: (la del sistema es M:), ve el disco y le pasa a INSTALAR
  # «sinacpi»; lo aprendido va a lo instalado; (b) sin nada aprendido:
  # ACPI.BIN lo aprende en ese arranque y «sdhci=» llega a lo instalado
  printf '; prueba\r\nequipo=12378086 11001AF4\r\ni2c=1 prueba\r\n' > $X/i2c5.txt; printf '; prueba\r\nequipo=12378086 11001AF4\r\nuart=prueba\r\n' > $X/uart5.txt
  # (dónde pone SeaBIOS la controladora con la memoria en el xHCI)
  I=$X/inst5.img; rm -f $I; truncate -s 512M $I
  SD=$I SATA=$X/sata.img MODULOS= QEMU_MAS="$U3" ARRANQUE=sinacpi $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN sdhci apagar > $X/dondej.sal 2>&1
  basej=$(sed -n 's/^sdhci: controladora en \([0-9A-F]*\) (PCI).*/\1/p' $X/dondej.sal | head -1); basej=${basej:-FEBF1000}
  printf '; Hispa-Pentium: las controladoras SD/eMMC que ha dicho ACPI en este equipo (sdacpi.cas)\r\nequipo=12378086 11001AF4\r\n%s 46 sd\r\n' $basej > $X/sdhci5.txt
  mcopy -o -i $X/usb3.img $X/sdhci5.txt ::SDHCI.TXT; mcopy -o -i $X/usb3.img $X/i2c5.txt ::I2C.TXT; mcopy -o -i $X/usb3.img $X/uart5.txt ::UART.TXT
  CAPTURAS=$X ESCRIBE=1 SD=$I SATA=$X/sata.img MODULOS=$INST3 QEMU_MAS="$U3" ARRANQUE="instalar unidad=M tabletasim sdhcisinpci" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 instalar: bienvenida" ":pausa 2" \
    ":tecla ret" ":pausa 2" ":texto v1" ":tecla ret" ":pausa 2" ":texto v2" ":tecla ret" ":hasta 180 1 instalar: terminado" ":pausa 3" ":texto v3" ":tecla ret" > $X/inst5.sal 2>&1
  S=$X/inst5.sal
  dd if=$I of=$X/vol5.img bs=512 skip=2048 conv=sparse status=none
  rm -f $X/cfg5.txt; mcopy -n -i $X/vol5.img ::HISPA/GRUB.CFG $X/cfg5.txt > /dev/null 2>&1
  if grep -q "^acpi: tableta Bay Trail/Cherry Trail (LPSS en modo ACPI) con lo aprendido en X: " $S && grep -q "^sdhci: la de $basej, aprendida de ACPI en otro arranque" $S \
    && grep -q "Hispa-Pentium está instalado" $X/v3.txt && grep -q "^instalar: «sinacpi» en la línea del cargador" $S \
    && grep -q "multiboot /HISPA/NUCLEO.BIN escritorio escritura sinacpi sdhci=$basej$" $X/cfg5.txt \
    && cmp -s <(mcopy -n -i $X/vol5.img ::I2C.TXT - 2> /dev/null) $X/i2c5.txt && cmp -s <(mcopy -n -i $X/vol5.img ::UART.TXT - 2> /dev/null) $X/uart5.txt; then
    ok "(Bay Trail) Instalar de la memoria publicada, con lo aprendido en X:: ve la tarjeta, lo instalado arranca sin ACPI con « sdhci=...» y lleva \\I2C.TXT y \\UART.TXT"
  else ko "(Bay Trail) Instalar de la memoria publicada no usa lo aprendido en X::"; grep "^acpi:\|^sdhci:\|^instalar:" $S | sed 's/^/        /' | head -10; grep -n "NUCLEO.BIN" $X/cfg5.txt | sed 's/^/        /' | head -4; fi
  mdel -i $X/usb3.img ::SDHCI.TXT ::I2C.TXT ::UART.TXT
  python3 -I $AQUI/../tests/acpi/hazsdhci.py $basej $X/sdhci5.aml
  I=$X/inst6.img; rm -f $I; truncate -s 512M $I
  CAPTURAS=$X ESCRIBE=1 SD=$I SATA=$X/sata.img MODULOS=$INST3,$X/ACPI.BIN QEMU_MAS="$U3 -acpitable file=$X/sdhci5.aml" ARRANQUE="instalar unidad=M tabletasim sdhcisinpci" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 instalar: bienvenida" ":pausa 2" \
    ":tecla ret" ":pausa 2" ":texto w1" ":tecla ret" ":pausa 2" ":texto w2" ":tecla ret" ":hasta 180 1 instalar: terminado" ":pausa 3" ":texto w3" ":tecla ret" > $X/inst6.sal 2>&1
  S=$X/inst6.sal
  dd if=$I of=$X/vol6.img bs=512 skip=2048 conv=sparse status=none
  rm -f $X/cfg6.txt; mcopy -n -i $X/vol6.img ::HISPA/GRUB.CFG $X/cfg6.txt > /dev/null 2>&1
  if grep -q "^ACPI: «acpiaprende»: aprendido" $S && grep -q "Hispa-Pentium está instalado" $X/w3.txt && grep -q "^instalar: las controladoras SD/eMMC de la línea del cargador, en el GRUB.CFG: sdhci=$basej$" $S \
    && grep -q "multiboot /HISPA/NUCLEO.BIN escritorio escritura sinacpi sdhci=$basej$" $X/cfg6.txt; then
    ok "(Bay Trail) Instalar de la memoria publicada sin nada aprendido: ACPI.BIN lo aprende al instalar, se instala en la tarjeta y lo instalado lleva « sdhci=...» y «sinacpi»"
  else ko "(Bay Trail) Instalar sin nada aprendido no ve o no pasa la tarjeta:"; grep "^acpi:\|^ACPI: «\|^sdhci:\|^instalar:" $S | sed 's/^/        /' | head -10; grep -n "NUCLEO.BIN" $X/cfg6.txt | sed 's/^/        /' | head -4; fi
  # (BAY-TRAIL) «Instalar Hispa-Pentium» desde el escritorio: INSTALAR deja
  # instalar=1 en X:\INSTALAR.ENV y reinicia; el GRUB.CFG de la memoria
  # (usb.sh) arranca entonces solo la entrada de instalar y lo vuelve a 0
  if grep -q '^menuentry "Instalar Hispa-Pentium 0.8 en el disco duro" --id instalar {$' <(mcopy -n -i $G/usb.img@@1M ::boot/grub/grub.cfg - 2> /dev/null) \
    && [ "$(mcopy -n -i $G/usb.img@@1M ::INSTALAR.ENV - 2> /dev/null | wc -c)" = 1024 ]; then
    cp $G/usb.img $X/usbins.img
    { printf '# GRUB Environment Block\ninstalar=1\n'; head -c 1024 /dev/zero | tr '\0' '#'; } | head -c 1024 > $X/ins.env
    mcopy -o -i $X/usbins.img@@1M $X/ins.env ::INSTALAR.ENV
    rm -f $X/mon $X/ins.sal; truncate -s 300M $X/insd.img
    qemu-system-i386 -nic none -m 256 -display none -monitor unix:$X/mon,server,nowait -serial file:$X/ins.sal -no-reboot -device qemu-xhci,id=u \
      -drive file=$X/usbins.img,format=raw,if=none,id=m -device usb-storage,bus=u.0,drive=m,bootindex=1 \
      -device ahci,id=sata -drive id=dsata,file=$X/insd.img,format=raw,if=none -device ide-hd,drive=dsata,bus=sata.0,bootindex=2 > /dev/null 2>&1 &
    local qp=$! k
    for ((k = 0; k < 120; k++)); do grep -qa "^instalar: bienvenida" $X/ins.sal 2> /dev/null && break; sleep 0.5; done
    printf 'quit\n' | socat - UNIX-CONNECT:$X/mon > /dev/null 2>&1; sleep 0.5; kill $qp 2> /dev/null; wait $qp 2> /dev/null
    if grep -qa "^instalar: bienvenida" $X/ins.sal && mcopy -n -i $X/usbins.img@@1M ::INSTALAR.ENV - 2> /dev/null | grep -qa "^instalar=0"; then
      ok "(Bay Trail) con instalar=1 en X:\\INSTALAR.ENV (lo deja INSTALAR desde el escritorio), la memoria arranca sola el instalador y lo vuelve a poner a 0"
    else ko "(Bay Trail) X:\\INSTALAR.ENV no lleva al instalador:"; tail -n 5 $X/ins.sal | sed 's/^/        /'; mcopy -n -i $X/usbins.img@@1M ::INSTALAR.ENV - 2> /dev/null | head -2 | sed 's/^/        /'; fi
  else ko "(Bay Trail) la memoria (usb.sh) no trae la entrada «--id instalar» ni X:\\INSTALAR.ENV"; fi
else
  echo "  (sin root o sin grub-install para PC no se prueba INSTALAR en la tarjeta SD)"
fi
}
