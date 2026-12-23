# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_tactil.sh - (TÁCTIL) la parte 61 de pruebas.sh (SOLO=tactil), que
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
#   5. (TÁCTIL 2) lo del Acer de verdad (28/11): la SSDT sacada de su DSDT
#      (tests/acpi/acer-real.asl: la FocalTech con su _DSM que da Zero, su _PS0
#      por la patilla 26 de GPO1 y su Interrupt 68; las I2C1 a I2C5 con sus
#      _PS0 en la memoria; el SMO8500 en la I2C3; la batería BATC por
#      GenericSerialBus en 55h). Con acpi_sim, lo de \I2C.TXT (todas las I2C,
#      «mem=», el descriptor en 0000h, «bateria=»); en QEMU con ACPI y
#      «fichaequipo», \I2C.TXT, \EQUIPO y el aviso en grande («Ya está
#      aprendido»); y sin ACPI con «tactilsim=acer» (la pantalla no contesta
#      hasta 200 ms después de soltar su reinicio y su descriptor solo está en
#      0000h; un KXCJ9 de mentira en la I2C3 y el medidor en la I2C1): la
#      pantalla, el acelerómetro que gira la pantalla 270 grados, un toque en
#      el Inicio girado y la pila de la bandeja sin ACPI (65 %).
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
  "^ACPI: LPSS: lo aprendido, en .I2C\.TXT ([0-9]* octetos: [0-9] I2C de modo ACPI, [0-9]* escrituras en las patillas y la memoria)$"
if [ "$(grep -c "^i2c: I2C4 ACPI (zona.*no es una DesignWare" $S)" = 1 ]; then ok "(la I2C4 que no va se prueba una vez, no una por cada aparato)"; else ko "la I2C4 se prueba $(grep -c 'no es una DesignWare' $S) veces"; fi
if saca $X/d.img I2C.TXT $X/i2c.txt && tr -d '\r' < $X/i2c.txt > $X/i2c2.txt && grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}$" $X/i2c2.txt && grep -q "^hid=4 38 400000 1 FED0C358 100 FTSC9999 " $X/i2c2.txt; then
  ok "\\I2C.TXT en el disco: el equipo y la pantalla"
else ko "\\I2C.TXT no está o no es como debe: $(head -c 400 $X/i2c2.txt 2> /dev/null)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 4. SIN ACPI, con «tactilsim»: la pantalla, en el escritorio ----
cp $X/d.img $X/e.img
mdel -i $X/e.img ::ACPI.BIN 2> /dev/null
CAPTURAS=$G ESCRIBE=1 DISCO=$X/e.img MODULOS= MEMORIA=128 ARRANQUE="escritorio escritura registro sinacpi tactilsim tactildirecto" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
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
# ---- 4b. (TOUCHPAD-TÁCTIL) lo mismo, con la pantalla COMO UN TOUCHPAD (lo de fábrica) ----
cp $X/d.img $X/e2.img
mdel -i $X/e2.img ::ACPI.BIN 2> /dev/null
CAPTURAS=$G ESCRIBE=1 DISCO=$X/e2.img MODULOS= MEMORIA=128 ARRANQUE="escritorio escritura registro sinacpi tactilsim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" ":tecla esc" ":pausa 14" ":captura tt5" > $X/e2.sal 2>&1
tr -d '\r' < $X/e2.sal > $X/e2.txt
S=$X/e2.txt
mira "(TOUCHPAD-TÁCTIL) como touchpad: el toque en (64, 780) NO lleva la flecha allí: el clic va donde está ella (el centro, 400, 300)" \
  "^i2c-hid: pantalla táctil (como touchpad): toca en (64, 780), [0-9]* dedos$" "^táctil (como touchpad): clic en (400, 300)$"
mira "(TOUCHPAD-TÁCTIL) mantener 1,6 s sin mover el dedo: el botón secundario, donde está la flecha (400, 300)" \
  "^táctil (como touchpad): botón secundario en (400, 300)$"
if [ "$(grep -c '^táctil (como touchpad): clic en' $S)" = 1 ] && ! grep -q "^i2c-hid: pantalla táctil: un toque" $S; then ok "(TOUCHPAD-TÁCTIL) un clic solo (el del toque); ni el mantenido ni el arrastre del dedo dan clics"
else ko "(TOUCHPAD-TÁCTIL) clics: $(grep -c '^táctil (como touchpad): clic en' $S)"; fi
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
# (AUDITORÍA V3) un \I2C.TXT malo (de este equipo, pero con direcciones de
# la memoria: la del núcleo): ni las escrituras ni la I2C en la memoria; lo
# del GPIO, sí. Y «i2c=» en la línea del cargador con una zona de la memoria
cp $X/d.img $X/m.img
mdel -i $X/m.img ::ACPI.BIN ::I2C.TXT 2> /dev/null
{ grep '^equipo=' $X/i2c2.txt; printf 'i2c=4 00200000 00000000 36 100000 0 512 512 6 85 153 6 ._SB_.I2C4\nmem=00100000 DEADBEEF 32\ngpio=00110000 DEADBEEF 32\nmem=FEE00000 DEADBEEF 32\nmem=FED0C508 00000000 32\nhid=4 38 400000 1 FED0C358 100 FTSC9999 ._SB_.I2C4.TCS7 0\n'; } | sed 's/$/\r/' > $X/I2CMALO.TXT
mcopy -o -i $X/m.img $X/I2CMALO.TXT ::I2C.TXT
ESCRIBE=1 DISCO=$X/m.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" "ver" salir apagar > $X/m.sal 2>&1
tr -d '\r' < $X/m.sal > $X/m.txt
S=$X/m.txt
mira "(auditoría) un \\I2C.TXT con direcciones de la memoria (la del núcleo, la del APIC): la I2C en la memoria no se usa, ni se escribe nada fuera del GPIO, el PMC y las I2C; lo del GPIO, sí; y el núcleo sigue" \
  "^i2c: (.I2C\.TXT) la I2C en 00200000h / 00000000h no es la zona de un aparato: no se usa$" \
  "^i2c: (.I2C\.TXT) 00100000h := DEADBEEFh (32 bits): NO se escribe" "^i2c: (.I2C\.TXT) 00110000h := DEADBEEFh (32 bits): NO se escribe" \
  "^i2c: (.I2C\.TXT) FEE00000h := DEADBEEFh (32 bits): NO se escribe" "^i2c: (.I2C\.TXT) FED0C508h := 00000000h (32 bits, como lo hizo ACPI)$" \
  "^i2c: (.I2C\.TXT) ._SB_\.I2C4\.TCS7 (FTSC9999): HID sobre I2C en la I2C4" "^Hispa-Pentium 0\.8"
if ! grep -q "DEADBEEFh (32 bits, como\|excepción\|\*\*\*" $S; then ok "(auditoría) ni una escritura de DEADBEEF ni una excepción"; else ko "con el \\I2C.TXT malo: $(grep -m2 'DEADBEEFh (32 bits, como\|excepción\|\*\*\*' $S)"; fi
ESCRIBE=1 DISCO=$X/g.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi i2c=4:00200000/38:1" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" salir apagar > $X/m2.sal 2>&1
tr -d '\r' < $X/m2.sal > $X/m2.txt
S=$X/m2.txt
mira "(auditoría) «i2c=4:00200000/38:1» (una zona de la memoria) en la línea del cargador: no se usa" \
  "^i2c: «i2c=» en la línea del cargador: 00200000h / 00000000h no es la zona de un aparato: no se usa$"

parte_tactil_acer
}

# (TÁCTIL 2) la 5: el Acer de verdad (tests/acpi/acer-real.asl)
parte_tactil_acer() {
echo "== Hispa-Pentium: la pantalla táctil del Acer One 10, con lo de su DSDT de verdad (TÁCTIL 2) =="
local X=$P/tactil2 R=$AQUI/.. TB=$AQUI/../tests/acpi/toshiba-nb250 S A
rm -rf $X; mkdir -p $X
A=$R/tests/acpi/acer-real.aml
# con IASL=..., que la .aml es la de la .asl
if [ -n "${IASL:-}" ]; then
  cp $R/tests/acpi/acer-real.asl $X/ && (cd $X && $IASL -p acer-real acer-real.asl > iasl.txt 2>&1)
  if cmp -s $X/acer-real.aml $A; then ok "tests/acpi/acer-real.aml es la que hace iasl de acer-real.asl"; else ko "tests/acpi/acer-real.aml no es la de acer-real.asl (vuelva a hacerla con iasl)"; fi
fi
# ---- con acpi_sim ----
if (cd $R && make -s build/acpi_sim) > $X/make.txt 2>&1; then
  timeout 120 $R/build/acpi_sim -i2chid -gsb -n 3 -o 38 -osi 0 $(for f in $TB/*.BIN; do printf -- '-t %s ' $f; done) -t $A -e $TB/escenario.txt > $X/sim0.txt 2>&1
  tr -d '\r' < $X/sim0.txt > $X/sim.txt
  S=$X/sim.txt
  mira "el _DSM de la FTSC9999 (función 1) da Zero: el descriptor HID está en 0000h (y se dice así, no como «no lo dice»)" \
    "^ACPI: I2C-HID: ._SB_\.I2C4\.TCS7 FTSC9999 (_CID PNP0C50), _STA Fh: I2cSerialBus 38h a 400000 Hz por ._SB\.I2C4 (Intel LPSS en modo ACPI: I2C4 en 90926000h.*; _DSM: descriptor HID en 0000h$"
  mira "su _PS0: el reinicio por la patilla 26 de GPO1 (NCORE: FED0D098h), a 0 y a 1, con las esperas de la DSDT (35 y 120 ms)" \
    "^ACPI: SDIO: ._SB\.GPO1 patilla 26 (FED0D098h) := 0$" "^ACPI: SDIO: ._SB\.GPO1 patilla 26 (FED0D098h) := 1$"
  mira "\\I2C.TXT: TODAS las I2C con _STA (la 1 de la batería, la 3 del acelerómetro, la 5 del PMIC con _SEM 0), no solo la de la pantalla" \
    "^i2c=1 90914000 00000000 32 100000 0 " "^i2c=2 9091A000 00000000 33 " "^i2c=3 90920000 00000000 34 100000 0 " "^i2c=4 90926000 00000000 35 100000 0 " "^i2c=5 9092C000 "
  mira "\\I2C.TXT: lo que escriben en la memoria los _PS0 de las I2C (los MPC3/MPC4 de la I2C1, el PSAT de su configuración PCI) y las patillas de la pantalla" \
    "^mem=FED030B8 000000C0 32$" "^mem=FED030BC 00000006 32$" "^mem=90915084 00000000 32$" "^mem=90921084 00000000 32$" \
    "^gpio=FED0D098 00000000 32$" "^espera=3[0-9]$" "^gpio=FED0D098 00000001 32$" "^espera=1[12][0-9]$"
  mira "\\I2C.TXT: la pantalla (descriptor en 0000h, sin GpioInt; su Interrupt, la 68), el acelerómetro SMO8500 de la I2C3 y la batería (las órdenes del medidor: queda 0Ch, llena 0Eh, voltaje 04h, corriente 10h)" \
    "^hid=4 38 400000 0 00000000 0 FTSC9999 ._SB_\.I2C4\.TCS7 68$" "^aparato=3 F 400000 F SMO8500 ._SB_\.I2C3\.SPBF$" \
    "^bateria=1 55 400000 C E 4 10 1 ._SB_\.I2C1\.BATC$"
  if ! grep -q "^aparato=.*\(GDIX1001\|BSBA0150\)" $S; then ok "(los aparatos con _STA 0, la Goodix y el Bosch, no van en \\I2C.TXT)"; else ko "\\I2C.TXT lleva aparatos con _STA 0"; fi
else
  ko "no se hace build/acpi_sim: $(tail -2 $X/make.txt)"
fi

# ---- en QEMU con ACPI y «fichaequipo» (la entrada 2 de la memoria) ----
[ -f $P/tactil/SEMILLA.BIN ] && [ -f $P/tactil/ACPI.BIN ] || { ko "no están SEMILLA.BIN y ACPI.BIN de la parte de antes"; return; }
cp $P/tactil/SEMILLA.BIN $P/tactil/ACPI.BIN $X/
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 panel > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
mcopy -o -i $X/d.img $X/ACPI.BIN ::ACPI.BIN
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d.img MODULOS= ARRANQUE="escritorio escritura registro fichaequipo" QEMU_MAS="-acpitable file=$A" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 25" ":captura ta1" > $X/a.sal 2>&1
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
mira "QEMU con la SSDT del Acer: \\I2C.TXT y \\EQUIPO guardados, y lo dice en grande en la pantalla" \
  "^ACPI: LPSS: lo aprendido, en .I2C\.TXT" "^ACPI: .I2C\.TXT y .EQUIPO guardados: «Primera vez en este equipo: ya he aprendido sus aparatos\. Apague con el botón de encendido y encienda\. Solo hay que hacerlo esta vez\.», en la pantalla$"
miracap "el aviso en grande, con el texto nuevo (qué ha pasado y qué hacer, en cuatro líneas): la franja azul con sus rayas amarillas en el centro de la pantalla (letras de 2 x 2 puntos, a 800 x 600)" ta1 \
  rgb 4 197 FFD43B rgb 4 210 123F85 rgb 796 300 123F85 rgb 4 402 FFD43B
if saca $X/d.img I2C.TXT $X/i2c.txt && tr -d '\r' < $X/i2c.txt > $X/i2c2.txt && grep -q "^hid=4 38 400000 0 00000000 0 FTSC9999 " $X/i2c2.txt && grep -q "^aparato=3 F 400000 F SMO8500 " $X/i2c2.txt; then
  ok "\\I2C.TXT en el disco: la pantalla (descriptor en 0000h) y el acelerómetro"
else ko "\\I2C.TXT no está o no es como debe: $(head -c 400 $X/i2c2.txt 2> /dev/null)"; fi
if mdir -i $X/d.img ::EQUIPO 2> /dev/null | grep -q "SSDT"; then ok "\\EQUIPO en el disco, con las SSDT"; else ko "no está \\EQUIPO"; fi
if mdir -i $X/d.img ::EQUIPO 2> /dev/null | grep -qi "MSDM\|SLIC"; then ko "\\EQUIPO lleva MSDM o SLIC"; else ok "(\\EQUIPO sin MSDM ni SLIC)"; fi
# (22/12/2026) y como un portátil con ACPI en marcha («equipo=portatil», el Chromebook): lo aprendido se usa ya,
# no hay que apagar, y el cartel no se pinta (lo vio Carlos en el Candy encima del escritorio y no se entendía)
cp $X/d.img $X/p.img
CAPTURAS=$G ESCRIBE=1 DISCO=$X/p.img MODULOS= ARRANQUE="escritorio escritura registro fichaequipo equipo=portatil" QEMU_MAS="-acpitable file=$A" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 25" ":captura ta2" > $X/p.sal 2>&1
tr -d '\r' < $X/p.sal > $X/p.txt
S=$X/p.txt
if grep -q "^ACPI: .I2C\.TXT y .EQUIPO guardados" $S; then
  mira "como un portátil con ACPI en marcha: lo aprendido se usa ya y no se pide apagar (el cartel no se pinta)" \
    "^aviso: lo aprendido se usa ya en este arranque (un portátil con ACPI en marcha): no hace falta apagar ni reiniciar, y no se pinta el cartel$" \
    "^ACPI: .I2C\.TXT y .EQUIPO guardados; es un portátil con ACPI en marcha: lo aprendido se usa ya, sin apagar ni reiniciar (no se pinta el cartel)$"
else
  # (si como portátil no se llega a aprender aquí, no hay cartel que mirar: basta con que no salga)
  if ! grep -q "en la pantalla$" $S; then ok "como un portátil con ACPI en marcha: no sale ningún cartel de apagar"; else ko "como portátil sale el cartel: $(grep 'en la pantalla$' $S | head -1)"; fi
fi
# (J-1 de Claude 1) un portátil con las I2C en modo ACPI («tabletasim equipo=portatil») donde NO se puede escribir en la
# unidad del sistema (sin «escritura») y no hay \I2C.TXT: el touchpad no irá, y se dice A LA VISTA (antes, solo en la serie)
cp $X/d.img $X/q.img
mdel -i $X/q.img ::I2C.TXT ::EQUIPO 2> /dev/null
CAPTURAS=$G SOLO_LECTURA=1 DISCO=$X/q.img MODULOS= ARRANQUE="escritorio registro tabletasim equipo=portatil" QEMU_MAS="-acpitable file=$A" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 120 1 escritorio: aviso: No se ha podido guardar" ":pausa 2" ":captura ta3" > $X/q.sal 2>&1
tr -d '\r' < $X/q.sal > $X/q.txt
S=$X/q.txt
# (la línea del escritorio puede salir detrás del «> » de las órdenes por la serie: sin «^»)
mira "(J-1) un portátil sin poder guardar lo aprendido: además de la serie, un aviso a la vista en el escritorio («No se ha podido guardar lo aprendido de este equipo: el touchpad no irá»)" \
  "^i2c: sin .I2C\.TXT de este equipo (¿no se puede escribir en la unidad del sistema?): sin el touchpad de la I2C$" \
  "^arranque: aviso para el escritorio: «No se ha podido guardar lo aprendido de este equipo: el touchpad no irá»$" \
  "escritorio: aviso: No se ha podido guardar lo aprendido de este equipo: el touchpad no irá$"
miracap "(J-1) el aviso, en la pantalla, con su texto" ta3 texto 100 200 700 400 "No se ha podido guardar lo aprendido"
# \I2C.TXT con la batería (en QEMU la I2C1 no contesta: la línea, la del acpi_sim)
if [ -f $X/sim.txt ] && ! grep -q "^bateria=" $X/i2c2.txt; then
  sed -n 's/^\(bateria=.*\)$/\1\r/p' $X/sim.txt >> $X/i2c.txt
  mcopy -o -i $X/d.img $X/i2c.txt ::I2C.TXT
fi

# ---- SIN ACPI, con «tactilsim=acer» ----
cp $X/d.img $X/e.img
mdel -i $X/e.img ::ACPI.BIN 2> /dev/null
CAPTURAS=$G ESCRIBE=1 DISCO=$X/e.img MODULOS= MEMORIA=128 ARRANQUE="escritorio escritura registro sinacpi tactilsim=acer tactildirecto" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 8" ":tecla esc" ":pausa 17" ":hasta 40 1 un toque: clic en (40, 785)" ":pausa 4" ":captura tt4" > $X/e.sal 2>&1
tr -d '\r' < $X/e.sal > $X/e.txt
S=$X/e.txt
mira "sin ACPI: \\I2C.TXT da las cinco I2C; las patillas, a la pantalla de mentira (el reinicio: 0 y 1); 300 ms antes de hablarle; el descriptor en 0000h y su interrupción, la 68 del IOAPIC" \
  "^i2c: (.I2C\.TXT, «tactilsim») la patilla FED0D098h := 00000000h" "^i2c: (.I2C\.TXT, «tactilsim») la patilla FED0D098h := 00000001h" \
  "^i2c: (.I2C\.TXT) [0-9]* ms más, para que la pantalla arranque tras su reinicio (300 en total)$" \
  "^i2c: (.I2C\.TXT) ._SB_\.I2C4\.TCS7 (FTSC9999): HID sobre I2C en la I2C4, 38h a 400 kHz, descriptor en 0000h$" \
  "^i2c: (.I2C\.TXT)   su interrupción es la 68 del IOAPIC"
mira "la pantalla de mentira del Acer: su descriptor HID en 0000h (el del _DSM), bien a la primera; en marcha" \
  "^i2c-hid:   el descriptor HID (38h, registro 0000h): bien: 2808:1015" "^i2c-hid:   Pantalla táctil FocalTech (FTSC9999) en marcha"
if ! grep -q "registro 0001h\|registro 0020h" $S; then ok "(no hace falta probar 0001h ni 0020h)"; else ko "prueba otros registros: $(grep -m1 'registro 00[02]' $S)"; fi
mira "el acelerómetro SMO8500 (Kionix KXCJ9) de la I2C3, en marcha; derecho, y luego girado 90 grados: la pantalla, girada 90 (600 x 800: lo mismo que el acelerómetro)" \
  "^i2c: (.I2C\.TXT) ._SB_\.I2C3\.SPBF (SMO8500): en la I2C3, 0Fh (_STA Fh): un acelerómetro$" \
  "^acelerómetro: Acelerómetro Kionix (SMO8500, chip 0Ah) en 0Fh" "^\(> \)\?acelerómetro: X 0, Y -64, Z 8 (1 g = 64): la pantalla, derecha (0 grados) (estable 1 s)$" \
  "^acelerómetro: X 64, Y 0, Z 8 (1 g = 64): la pantalla, girada 90 grados (estable 1 s)$" "^escritorio: la pantalla, girada 90 grados (600 x 800)$"
# (JUNTA-0831) la primera postura puede salir detrás del «> » de las órdenes por la serie (sin salto de línea):
# se admite ese «> » delante (fallaba a ratos: «1 posturas y 1 giros»)
# (TABLETA-3) de 4 a 12 s, el acelerómetro salta como en la Acer (casi plana: Y -30, -34, -20): ni un giro de más
if [ "$(grep -c '^\(> \)\?acelerómetro: X .*: la pantalla, ' $S)" = 2 ] && [ "$(grep -c '^escritorio: la pantalla, girada' $S)" = 1 ]; then ok "(TABLETA-3) el acelerómetro nervioso (casi plana, saltando): ni un cambio de más; solo el de verdad, 1 s estable"
else ko "(TABLETA-3) el acelerómetro: $(grep -c '^\(> \)\?acelerómetro: X .*: la pantalla, ' $S) posturas y $(grep -c '^escritorio: la pantalla, girada' $S) giros"; fi
mira "con la pantalla girada, un toque en (23, 54) de la táctil es el botón Inicio de la girada (40, 785)" \
  "^i2c-hid: pantalla táctil: un toque: clic en (40, 785)"
mira "la batería sin ACPI: el medidor en 55h de la I2C1 (\\I2C.TXT, «bateria=»): 65 %, se gasta" \
  "^i2c: (.I2C\.TXT) la batería ._SB_\.I2C1\.BATC: el medidor en la I2C1, 55h (lo que queda en 0Ch, la carga llena en 0Eh)$" \
  "^batería: (por I2C, sin ACPI) 65 %: queda 4197 de 6460; 3812 mV; corriente FED4h (-300 mA)$"
mira "(0.8.15) y su salud, del medidor (DesignCapacity, 3Ch; CycleCount, 2Ah): 82 %, la llena 6460 de 7900 de fábrica y 312 ciclos (en la pila de la bandeja, «Salud: 82 %»); la corriente con signo" \
  "^batería: (por I2C) salud 82 %: llena 6460 de 7900 de fábrica (DesignCapacity); 312 ciclos de carga$"
# la captura, girada otra vez (lo que se ve con la tableta girada)
if [ -f $G/tt4.ppm ] && python3 -I - $G/tt4.ppm $G/tt4d.ppm <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()
p = d.split(b'\n', 3)
w, h = map(int, p[1].split())
px = p[3]
o = bytearray(w * h * 3)
# (TABLETA-3) la girada 90 (desde la 0.8.15; antes, 270): el punto lógico (x, y)
# de 600 x 800 está en el físico (w-1-y, x) (Video.volcar_girada)
for y in range(w):
    for x in range(h):
        s = (x * w + (w - 1 - y)) * 3
        t = (y * h + x) * 3
        o[t:t + 3] = px[s:s + 3]
open(sys.argv[2], 'wb').write(b'P6\n%d %d\n255\n' % (h, w) + bytes(o))
PY
then
  miracap "la pantalla girada, vista derecha: 600 x 800, el menú Inicio abierto y la pila de la bandeja (65 %)" tt4d tam 600 800 \
    negrita 0 300 600 800 "Apagar equipo" negrita 300 760 600 800 "65%"
else ko "no hay captura tt4 (o no se puede girar)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
}
