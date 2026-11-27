# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_tactil.sh - (TÁCTIL) la parte 60 de pruebas.sh (SOLO=tactil), que
# lee este archivo («.»): la función parte_tactil, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, saca) y sus carpetas ($AQUI, $P, $G).
#
# La pantalla táctil del Acer One 10 (FocalTech FTSC9999, HID sobre I2C en
# la I2C4 de modo ACPI de su Bay Trail), el acelerómetro y la batería por
# GenericSerialBus (acpi/pentium/lpss.c, i2chid.c; castel/nucleo32/i2c.cas,
# i2chid.cas, hiddesc.cas, i2cacpi.cas, acel.cas, raton.cas). QEMU no tiene
# las I2C de LPSS, así que:
#   1. HIDPRUEB.BIN (hiddesc.cas, con corre32): el descriptor de la pantalla
#      de mentira (dos dedos, X de 0 a 1279, Y de 0 a 799) y sus toques;
#   2. acpi_sim con una SSDT como la del Acer (tests/acpi/hazacer.py: la I2C4
#      80860F41 con la FTSC9999, su GpioInt y su _PS0 que mueve una patilla
#      de GPO0, la ATML1000 con _STA 0, un BMA250E; la I2C1 con la batería
#      por GenericSerialBus; la I2C7 de la PUNIT): lo que va al núcleo, lo de
#      \I2C.TXT y la batería leída por el medidor de mentira (75 %);
#   3. en QEMU con esa SSDT y ACPI.BIN: \I2C.TXT en el disco;
#   4. el arranque siguiente, SIN ACPI y con «tactilsim» (tactilsim.cas: la
#      DesignWare registro a registro con la pantalla en 38h): el núcleo lee
#      \I2C.TXT, pone la I2C4 en marcha, la pantalla (el modo a 2) y su guion:
#      un toque en el botón Inicio abre el menú, mantener el dedo da el menú
#      del tapiz y arrastrar mueve la flecha con el botón pulsado; el
#      Administrador de dispositivos la dice con su nombre; y con «i2c=» en la
#      línea del cargador, sin \I2C.TXT, lo mismo.
parte_tactil() {
echo "== Hispa-Pentium: la pantalla táctil del Acer One 10 (I2C de LPSS en modo ACPI, HID sobre I2C, GenericSerialBus) (TÁCTIL) =="
local X=$P/tactil R=$AQUI/.. TB=$AQUI/../tests/acpi/toshiba-nb250 S
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
# ---- 1. hiddesc.cas, con corre32 ----
if python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uhidprue.cas -o $X/h.asm > /dev/null && nasm -f bin $X/h.asm -o $X/HIDPRUEB.BIN; then
  cp $AQUI/nucleo32/i2chid/sint.txt $AQUI/nucleo32/i2chid/reales.txt $X/
  $AQUI/corre32/corre32.sh -C $X $X/HIDPRUEB.BIN sint.txt 2>&1 | iconv -f cp437 -t utf-8 > $X/sint.sal
  $AQUI/corre32/corre32.sh -C $X $X/HIDPRUEB.BIN reales.txt 2>&1 | iconv -f cp437 -t utf-8 > $X/reales.sal
  S=$X/sint.sal
  mira "la pantalla de mentira (la del Acer): una pantalla táctil (0D:04), sin ratón; el primer dedo: tocando, X e Y de 16 bits con su máximo, y los dedos; el modo del dispositivo, el informe 3" \
    "^descriptor: 195 octetos, 3 informes$" "^digitalizador: 4$" \
    "^táctil: informe 1, tocando en el bit 0, X en el 16 (16 bits, hasta 1279), Y en el 32 (16 bits, hasta 799); 13 octetos; dedos en el bit 96 (8 bits)$" \
    "^modo: informe 3, en el bit 0, de 8 bits; el informe, 2 octetos$"
  mira "sus toques: dónde (lo de fuera, hasta su máximo), soltar, el modo «híbrido» (0 dedos) y otro informe que no es el suyo" \
    "^toque: tocando=1 x=64 y=780 dedos=1$" "^toque: tocando=0 x=1279 y=799 dedos=1$" "^toque: tocando=1 x=1279 y=799 dedos=0$" "^toque: no es de la pantalla táctil$" \
    "^hid: bien: 2808:1015, informe de 195 octetos en 0002h, entrada en 0003h (16), órdenes en 0005h, datos en 0006h$"
  S=$X/reales.sal
  mira "y la pantalla táctil de verdad del XPS 9360 (ELAN, con Push y Pop): su primer dedo" "^táctil: informe 1, tocando en el bit 0, X en el 24 (16 bits, hasta 3360), Y en el 56 (16 bits, hasta 1872)"
else
  ko "uhidprue.cas no compila"
fi

# ---- 2. ACPI.BIN con acpi_sim ----
python3 -I $R/tests/acpi/hazacer.py $X/acer.aml
if cmp -s $X/acer.aml $R/tests/acpi/acer-tactil.aml; then ok "tests/acpi/hazacer.py hace la misma SSDT que tests/acpi/acer-tactil.aml"
else ko "tests/acpi/acer-tactil.aml no es la que hace hazacer.py (vuelva a hacerla)"; fi
if (cd $R && make -s build/acpi_sim) > $X/make.txt 2>&1; then
  timeout 120 $R/build/acpi_sim -i2chid -gsb -n 3 -o 38 -osi 0 $(for f in $TB/*.BIN; do printf -- '-t %s ' $f; done) -t $X/acer.aml -e $TB/escenario.txt > $X/sim0.txt 2>&1
  tr -d '\r' < $X/sim0.txt > $X/sim.txt
  S=$X/sim.txt
  mira "la I2C4 de modo ACPI (80860F41 _UID 4): sus dos zonas, su IRQ, su _PS0, el reloj (800h a 0: 100 MHz) y SSCN/FMCN" \
    "^ACPI: LPSS: ._SB_\.I2C4 (I2C4, Intel LPSS en modo ACPI), _STA Fh: registros en 90950000h, BAR1 90951000h, IRQ 36; _PS0 hecho; 800h = 00000000h (100 MHz), 804h = 0h; SSCN 512/512/6, FMCN 85/153/6$"
  mira "la FTSC9999: 38h a 400 kHz, su _DSM (0001h), su GpioInt 28 de GPO0 (SCORE: su registro, FED0C358h) y su controladora, la I2C4 de modo ACPI (no la 19.2 del PCI por el nombre)" \
    "^I2CHID 1: ._SB_\.I2C4\.TCS7 hid=FTSC9999 cid=PNP0C50 sta=F esclavo=38 velocidad=400000 diez=0 fuente=._SB\.I2C4 adr=00000000 pci=FFFFFFFF registro=1 gpio=28/100 ss=512/512/6 fm=85/153/6 origen=0$" \
    "^I2CHID 1 LPSS: base=90950000 base1=90951000 irq=36 uid=4 khz=100000 sem=0 gpio_reg=FED0C358$"
  mira "su _PS0 (el reinicio por la patilla 60 de GPO0) se ejecuta; el de la ATML1000 (_STA 0) no" \
    "^ACPI: SDIO: ._SB\.GPO0 patilla 60 (FED0C508h) := 0$" "^ACPI: SDIO: ._SB\.GPO0 patilla 60 (FED0C508h) := 1$"
  if [ "$(grep -c 'patilla 60' $S)" = 2 ]; then ok "(solo dos escrituras: las del _PS0 de la FTSC9999)"; else ko "escrituras en la patilla 60: $(grep -c 'patilla 60' $S)"; fi
  mira "\\I2C.TXT: la I2C4 (la de la PUNIT, I2C7, no: solo sus aparatos), las escrituras del _PS0 con su espera, la pantalla y los demás aparatos (el acelerómetro)" \
    "^i2c=4 90950000 90951000 36 100000 0 512 512 6 85 153 6 ._SB_\.I2C4" "^gpio=FED0C508 00000000 32" "^espera=[0-9]*" "^gpio=FED0C508 00000001 32" \
    "^hid=4 38 400000 1 FED0C358 100 FTSC9999 ._SB_\.I2C4\.TCS7" "^aparato=4 18 400000 F BMA250E ._SB_\.I2C4\.ACCL"
  if ! grep -q "^i2c=7 \|^hid=4 4A" $S; then ok "(ni la I2C7 de la PUNIT ni la ATML1000 de _STA 0 van como «i2c=» o «hid=»)"; else ko "\\I2C.TXT lleva la I2C7 o la ATML1000"; fi
  mira "la batería por GenericSerialBus (\\_SB.I2C1.BATC): el medidor de mentira (I2C1, 36h, orden 0Dh, una palabra) da 75 %: 2250 de 3000 mAh" \
    "^ACPI: GenericSerialBus (las I2C de modo ACPI): se atiende$" "^ACPI: GenericSerialBus: I2C1, 36h, orden 0Dh, protocolo 8h, leer: bien$" \
    "^BAT 2: ._SB_\.I2C1\.BATC sta=1F valida=1 unidad=1 diseno=3000 llena=3000 queda=2250 "
else
  ko "no se hace build/acpi_sim: $(tail -2 $X/make.txt)"
fi

# ---- 3. en QEMU, con ACPI: \I2C.TXT ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
if ! bash $R/acpi/pentium/hacer.sh $X/ACPI.BIN > $X/hacer.txt 2>&1; then ko "acpi/pentium/hacer.sh no hace ACPI.BIN: $(tail -n 1 $X/hacer.txt)"; return; fi
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 panel > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
mcopy -o -i $X/d.img $X/ACPI.BIN ::ACPI.BIN
ESCRIBE=1 DISCO=$X/d.img MODULOS= ARRANQUE="ordenes escritura registro" QEMU_MAS="-acpitable file=$X/acer.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 12" salir apagar > $X/a.sal 2>&1
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
mira "QEMU con la SSDT del Acer: ACPI.BIN da la pantalla (versión 2 de la ficha, con la I2C4 de modo ACPI) y deja lo aprendido en \\I2C.TXT; el núcleo intenta la I2C4 (en QEMU no hay nada en 90950000h)" \
  "^ACPI: I2C-HID: ._SB_\.I2C4\.TCS7 FTSC9999 (_CID PNP0C50), _STA Fh: I2cSerialBus 38h a 400000 Hz por ._SB\.I2C4 (Intel LPSS en modo ACPI: I2C4 en 90950000h" \
  "^i2c: I2C4 ACPI (zona en 90950000h): no es una DesignWare (dice [0-9A-F]*h): no se usa$" \
  "^ACPI: LPSS: lo aprendido, en .I2C\.TXT ([0-9]* octetos: 2 I2C de modo ACPI, 2 escrituras en las patillas)$"
if [ "$(grep -c "no es una DesignWare" $S)" = 1 ]; then ok "(la I2C4 que no va se prueba una vez, no una por cada aparato)"; else ko "la I2C4 se prueba $(grep -c 'no es una DesignWare' $S) veces"; fi
if saca $X/d.img I2C.TXT $X/i2c.txt && tr -d '\r' < $X/i2c.txt > $X/i2c2.txt && grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}$" $X/i2c2.txt && grep -q "^hid=4 38 400000 1 FED0C358 100 FTSC9999 " $X/i2c2.txt; then
  ok "\\I2C.TXT en el disco: el equipo y la pantalla"
else ko "\\I2C.TXT no está o no es como debe: $(head -c 400 $X/i2c2.txt 2> /dev/null)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 4. SIN ACPI, con «tactilsim»: la pantalla, en el escritorio ----
cp $X/d.img $X/e.img
mdel -i $X/e.img ::ACPI.BIN 2> /dev/null
CAPTURAS=$G ESCRIBE=1 DISCO=$X/e.img MODULOS= MEMORIA=128 ARRANQUE="escritorio escritura registro sinacpi tactilsim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" ":tecla esc" ":pausa 2" ":captura tt1" ":tecla esc" ":pausa 5" ":captura tt2" ":tecla esc" ":pausa 6" ":captura tt3" > $X/e.sal 2>&1
tr -d '\r' < $X/e.sal > $X/e.txt
S=$X/e.txt
mira "sin ACPI: el núcleo lee \\I2C.TXT (de este equipo), pone la I2C4 en marcha (la DesignWare de mentira: el reinicio de LPSS soltado; el reloj, el que aprendió ACPI: 100 MHz) y le da la pantalla a i2c-hid" \
  "^i2c: uso .:.I2C\.TXT (las I2C de modo ACPI, aprendidas en un arranque con ACPI" \
  "^i2c: (.I2C\.TXT) ._SB_\.I2C4\.TCS7 (FTSC9999): HID sobre I2C en la I2C4, 38h a 400 kHz, descriptor en 0001h$" \
  "^i2c: I2C4 ACPI: el reinicio de LPSS (804h) estaba en 0h: se suelta$" \
  "^i2c: I2C4 ACPI (Intel LPSS en modo ACPI, zona en 90950000h, DesignWare, colas de 64 y 64, reloj de 100 MHz) en marcha$"
mira "la pantalla, por la DesignWare de verdad de i2c.cas: su descriptor HID (2808:1015), el de informe, una pantalla táctil; el modo a 2 (varios dedos); en marcha con su nombre" \
  "^i2c-hid:   el descriptor HID (38h, registro 0001h): bien: 2808:1015" "^i2c-hid:   es una pantalla táctil (Digitizer, Touch Screen)$" \
  "^i2c-hid:   la pantalla táctil: informe 1, X de 0 a 1279 e Y de 0 a 799 (16 bits), con el número de dedos$" \
  "^i2c-hid:   el modo del dispositivo (informe 3) a 2, varios dedos: bien$" "^i2c-hid:   Pantalla táctil FocalTech (FTSC9999) en marcha"
mira "el acelerómetro de \\I2C.TXT (BMA250E en 18h) se busca; en la de mentira no hay nadie ahí" \
  "^i2c: (.I2C\.TXT) ._SB_\.I2C4\.ACCL (BMA250E): en la I2C4, 18h (_STA Fh): un acelerómetro$" "^acelerómetro: BMA250E no contesta$"
mira "un toque en el botón Inicio (64, 780 de la pantalla táctil: 40, 585 del escritorio): la flecha va ahí y es un clic" \
  "^i2c-hid: pantalla táctil: toca en (64, 780): la flecha, a (40, 585)$" "^i2c-hid: pantalla táctil: un toque: clic en (40, 585)"
miracap "y el clic abre el menú Inicio" tt1 negrita 320 533 328 541 "Apagar equipo"
mira "mantener el dedo 1,6 s sin moverlo en el tapiz (400, 300): el botón secundario (y al soltar, nada más)" \
  "^i2c-hid: pantalla táctil: mantenido: el botón secundario en (400, 300)$"
miracap "y sale el menú del tapiz" tt2 texto 400 300 640 420 "Cambiar el tapiz"
mira "arrastrar: el botón pulsado donde se tocó (61, 184) y suelto donde se deja (300, 399)" \
  "^i2c-hid: pantalla táctil: arrastra de (99, 246) a (480, 533): suelta en (300, 399)$"
miracap "y el icono de la Consola, arrastrado, queda donde se soltó" tt3 texto 250 430 330 452 Consola notexto 0 200 130 225 Consola
if [ "$(grep -c "^i2c-hid: pantalla táctil: un toque" $S)" = 1 ] && [ "$(grep -c "mantenido: el botón secundario" $S)" = 1 ]; then ok "(un clic, un secundario: ni el mantenido ni el arrastre dan clics de más)"
else ko "clics: $(grep -c 'un toque' $S), secundarios: $(grep -c 'mantenido' $S)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# el Administrador de dispositivos: la I2C4 y la pantalla, con su nombre
cp $X/d.img $X/f.img
mdel -i $X/f.img ::ACPI.BIN 2> /dev/null
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/udisposi.cas -o $X/udisposi.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/udisposi.asm -o $X/DISPOSIT.BIN \
  && mcopy -o -i $X/f.img $X/DISPOSIT.BIN ::DISPOSIT.BIN
ESCRIBE=1 DISCO=$X/f.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "disposit /informe" ":pausa 5" salir apagar > $X/f.sal 2>&1
tr -d '\r' < $X/f.sal > $X/f.txt
S=$X/f.txt
mira "el Administrador de dispositivos (DISPOSIT /INFORME): la controladora I2C4 de modo ACPI y la pantalla táctil, con su nombre" \
  "^  \[OK\] Controladora I2C4 ACPI (Intel LPSS)  \[80860F41\]" "^  \[OK\] Pantalla táctil FocalTech (FTSC9999)  \[FTSC9999\]" \
  "^       Detalle: HID sobre I2C: I2C4 ACPI, dirección 38h, 400 kHz; 1280 x 800 puntos" "^       Cuelga de: Controladora I2C4 ACPI (Intel LPSS)"
# a mano: «i2c=» sin \I2C.TXT
cp $X/d.img $X/g.img
mdel -i $X/g.img ::ACPI.BIN ::I2C.TXT 2> /dev/null
ESCRIBE=1 DISCO=$X/g.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim i2c=4:90950000:90951000/38:1" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" salir apagar > $X/g.sal 2>&1
tr -d '\r' < $X/g.sal > $X/g.txt
S=$X/g.txt
mira "con «i2c=4:90950000:90951000/38:1» en la línea del cargador (sin \\I2C.TXT): la I2C4 y la pantalla en 38h, igual" \
  "^i2c: «i2c=» en la línea del cargador: la I2C4 en 90950000h, un HID sobre I2C en 38h (descriptor en 0001h)$" \
  "^i2c-hid:   Pantalla táctil ("
}
