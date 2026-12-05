# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_sonidobt.sh - (SONIDO-BT, INFORME-TODO) la parte 73 de pruebas.sh
# (SOLO=sonidobt), que lee este archivo («.»): la función parte_sonidobt, con
# los ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# El sonido de las tabletas Bay Trail (el Acer One 10: el LPE de Intel sin
# firmware y su códec RT5640 por I2C) y todo lo de ACPI para el informe de
# los dispositivos. Ni QEMU ni nadie emula el LPE, así que, en el anfitrión:
#   1. build/lpe_sim (tests/sonido/lpe_sim.c): lpe.c y rt5640.c de SONIDO.BIN
#      contra un LPE y un RT5640 de mentira, en trece escenarios: el del Acer;
#      el reloj de 19,2 MHz con una trama por entrada y sin lista enlazada;
#      sin la DRAM del DSP; con el «handshake» al revés; sin DMA; sin códec;
#      con otro códec; sin reloj; con los pitidos de prueba; con el jack; forzando las patillas; con un DMA que cuenta en transferencias; y con uno que empieza por sus registros;
#   2. build/acpi_sim con la SSDT de lo del sonido de la DSDT de verdad
#      (tests/acpi/acer-sonido.asl): \LPE.TXT (acpi/pentium/lpe.c) y todo lo
#      de ACPI en texto (acpi/pentium/todos.c: las tablas, y todos los
#      dispositivos con su _CRS, también los que no están y los que no
#      tienen controlador).
parte_sonidobt() {
echo "== Hispa-Pentium: el sonido de las tabletas Bay Trail (LPE sin firmware y RT5640) y todo lo de ACPI para el informe (SONIDO-BT, INFORME-TODO) =="
local X=$P/sonidobt R=$AQUI/.. TB=$AQUI/../tests/acpi/toshiba-nb250 S e
rm -rf $X; mkdir -p $X
if ! make -s -C $R build/lpe_sim build/acpi_sim > $X/make.txt 2>&1; then ko "no se hacen build/lpe_sim y build/acpi_sim: $(tail -2 $X/make.txt)"; return; fi
# ---- 1. el LPE y el códec de mentira ----
for e in acer lento ram alreves sindma sincodec otrocodec sinreloj prueba jack patillas transferencias registros; do
  $R/build/lpe_sim $e > $X/$e.txt 2>&1
  if grep -q "^prueba: 0 fallos$" $X/$e.txt && ! grep -q "^prueba: MAL" $X/$e.txt; then
    ok "lpe_sim $e: $(grep -c '^prueba: BIEN' $X/$e.txt) comprobaciones ($(grep -m1 '^resultado:' $X/$e.txt | sed 's/.*detalle //'))"
  else
    ko "lpe_sim $e: $(grep -m3 '^prueba: MAL' $X/$e.txt | tr '\n' ' ')"
  fi
done
S=$X/acer.txt
mira "el Acer de mentira: el LPE a D0, el reloj del códec, el SSP0 medido (96000 entradas por segundo: 25 MHz, una muestra por entrada) y el DMA dando vueltas a la DRAM con la lista enlazada" \
  "^LPE: estaba dormido: a D0" "^PMC: .* forzado a 19,2 MHz (ahora 5h)$" "^SSP0: reloj de 25000000 Hz; cada entrada de la cola es una muestra$" \
  "^DMA: el anillo en la DRAM del DSP, con lista enlazada, handshake 1, los trozos contados en octetos: VA " "^EN MARCHA: SSP0, DMA con el anillo en la DRAM del DSP y lista enlazada, handshake 1$"
S=$X/lento.txt
mira "con el reloj de 19,2 MHz: lo ve por el ritmo (36864), pone el divisor 4/25 y sigue; y sin lista enlazada, la recarga automática" \
  "^SSP0: su reloj es de 19,2 MHz: con el divisor 4/25, 4[78][0-9][0-9][0-9] entradas por segundo$" "^SSP0: reloj de 19200000 Hz; cada entrada de la cola es una trama" \
  "con lista enlazada, handshake 1, los trozos contados en octetos: no va" "con recarga automática, handshake 1, los trozos contados en octetos: VA "
S=$X/sindma.txt
mira "sin DMA que dé vueltas: lo dice, con los registros, y no se queda a medias" "^NO VA: el DMA del LPE no da vueltas en ningún modo" "^DMA (al no ir): SAR "
S=$X/prueba.txt
mira "con lpe_prueba=1 (la memoria de prueba): 1 y 2 pitidos por el SSP0 (altavoces, auriculares), 3 y 4 por el SSP2" \
  "^PRUEBA: 1 pitido(s) por el SSP0 y los ALTAVOCES$" "^PRUEBA: 2 pitido(s) por el SSP0 y los AURICULARES$" "^PRUEBA: 3 pitido(s) por el SSP2 y los ALTAVOCES$" \
  "^PRUEBA: 4 pitido(s) por el SSP2 y los AURICULARES$"
# ---- 2. ACPI.BIN con acpi_sim: \LPE.TXT y todo lo de ACPI ----
if [ -n "${IASL:-}" ]; then
  cp $R/tests/acpi/acer-sonido.asl $X/ && (cd $X && $IASL -p acer-sonido acer-sonido.asl > iasl.txt 2>&1)
  if cmp -s $X/acer-sonido.aml $R/tests/acpi/acer-sonido.aml; then ok "tests/acpi/acer-sonido.aml es la que hace iasl de acer-sonido.asl"; else ko "tests/acpi/acer-sonido.aml no es la de acer-sonido.asl (vuelva a hacerla con iasl)"; fi
fi
timeout 120 $R/build/acpi_sim -i2chid -gsb -n 3 -o 38 -osi 0 $(for f in $TB/*.BIN; do printf -- '-t %s ' $f; done) -t $R/tests/acpi/acer-real.aml \
  -t $R/tests/acpi/acer-sonido.aml -e $TB/escenario.txt > $X/sim0.txt 2>&1
tr -d '\r' < $X/sim0.txt > $X/sim.txt
S=$X/sim.txt
mira "acpi_sim: el LPE (80860F28: sus tres zonas y sus 5 interrupciones: Bay Trail-CR), el códec que está (10EC5640, 1Ch de la I2C2, la patilla 9 de GPSUS) y el que no (10EC5645)" \
  "^ACPI: LPE: ._SB_\.LPEA (80860F28, el sonido de Intel de Bay Trail), _STA Fh: 3 zonas (90A00000h, 9094B000h, 7C200000h), 5 interrupciones (5: Bay Trail-CR" \
  "^ACPI: LPE: códec ._SB_\.I2C2\.RTEK (10EC5640), _STA Fh: en ._SB\.I2C2 (la I2C2, 9091A000h), dirección 1Ch a 400000 Hz; su interrupción, la patilla 9 (FED0E258h)$" \
  "^ACPI: LPE: códec ._SB_\.I2C2\.RTE0 (10EC5645): _STA 0h: no está"
mira "\\LPE.TXT: el LPE, el códec con su I2C y las patillas del AMCR0F28" \
  "^lpe=80860F28 F 90A00000 9094B000 7C200000 5 29 ._SB_\.LPEA$" "^codec=10EC5640 F 2 9091A000 [0-9A-F]* [0-9]* 1C 400000 FED0E258 1 ._SB_\.I2C2\.RTEK$" \
  "^amcr=F 2 FED0E208 FED0E158 00000000 00000000$"
if ! sed -n '/^LPETXT{/,/^}LPETXT/p' $S | grep -q "10EC5645"; then ok "(el códec de _STA 0 no va en \\LPE.TXT)"; else ko "\\LPE.TXT lleva el códec de _STA 0"; fi
sed -n '/^ACPIDISP{/,/^}ACPIDISP/p' $S > $X/todo.txt
S=$X/todo.txt
mira "todo lo de ACPI en texto: las tablas (solo sus nombres), la FADT y todos los dispositivos" \
  "^Tablas ACPI (solo sus nombres: su contenido no sale del equipo):$" "^  DSDT  [0-9]* octetos, revisión [0-9]*, de " "^FADT: perfil 2 (portátil), interrupción SCI 9" \
  "^Dispositivos ACPI (todos los del espacio de nombres, también los que no están):$" "^En total: [0-9]* dispositivos ACPI; [0-9]* están; [0-9]* de los que están, SIN CONTROLADOR\.$"
mira "lo que no se conoce, con su _HID y «SIN CONTROLADOR»; lo que no está, dicho; y lo que se lleva, con quién" \
  "^  ._SB_\.PCI0\.LPC0\.EC0_\.BT__  TOS6205  _STA Fh: está; SIN CONTROLADOR$" "^  ._SB_\.I2C2\.RTE0  10EC5645 _UID 1  _STA 0h: no está" \
  "^  ._SB_\.I2C2\.RTEK  10EC5640 _UID 1  _STA Fh: está; lo lleva SONIDO.BIN (rt5640.c)$" "^  ._SB_\.LPEA  80860F28 _UID 1  _STA Fh: está; lo lleva SONIDO.BIN (lpe.c)$" \
  "^  ._SB_\.PCI0\.LPC0\.PS2M  TOS0100 (_CID SYN0700,SYN0002,PNP0F13)  (de lo de siempre: no se le pregunta a ACPI si está; lo mira el núcleo)$" \
  "^  ._SB_\.PCI0\.LPC0\.KBC0  PNP0303  (de lo de siempre: no se le pregunta a ACPI si está; lo mira el núcleo: teclado.cas)$"
mira "el _CRS de cada uno: la memoria, las interrupciones, los puertos, el bus I2C con su dirección y su velocidad, y las patillas GPIO" \
  "^      bus I2C: dirección 1Ch a 400000 Hz, en ._SB\.I2C2$" "^      patilla GPIO (interrupción): ._SB\.GPO2, la 9 (por flanco, activa alta)$" \
  "^      memoria: 90A00000h-90BFFFFFh$" "^      IRQ: 29 (por nivel, activa baja)$" "^      puertos: 0070h-0071h$" "^      se llama: Intel(R) Low Power Audio Controller - 80860F28$"
if ! grep -q "[<>]" $S && ! grep -qi "MSDM.*octetos" $S; then ok "el texto no lleva «<» ni «>» (el receptor no los admite) ni nada de la MSDM"; else ko "el texto de ACPI lleva «<», «>» o la MSDM"; fi

# ---- 3. en QEMU, con ACPI y lo del sonido del Acer: \LPE.TXT y \ACPIDISP.TXT en el disco; y el informe con lo de ACPI ----
export MTOOLS_SKIP_CHECK=1
if [ -n "${BT_NUCLEO:-}" ]; then cp $BT_NUCLEO $X/SEMILLA.BIN; else
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
fi
if ! bash $R/acpi/pentium/hacer.sh $X/ACPI.BIN > $X/hacer.txt 2>&1; then ko "acpi/pentium/hacer.sh no hace ACPI.BIN: $(tail -n 1 $X/hacer.txt)"; return; fi
mkdir -p $X/son
if ! bash $AQUI/nucleo32/sonido/hacer.sh $X/son > $X/son.txt 2>&1; then ko "nucleo32/sonido/hacer.sh no hace SONIDO.BIN: $(tail -n 2 $X/son.txt)"; return; fi
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/udisposi.cas -o $X/udisposi.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/udisposi.asm -o $X/DISPOSIT.BIN || { ko "udisposi.cas no compila"; return; }
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 panel > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
mcopy -o -i $X/d.img $X/ACPI.BIN $X/DISPOSIT.BIN $X/son/SONIDO.BIN ::
ESCRIBE=1 DISCO=$X/d.img MODULOS= ARRANQUE="ordenes escritura registro fichaequipo" QEMU_MAS="-acpitable file=$R/tests/acpi/acer-real.aml -acpitable file=$R/tests/acpi/acer-sonido.aml" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 14" "disposit /enviar" ":pausa 6" "n" ":pausa 1" salir apagar > $X/a.sal 2>&1
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
mira "QEMU con lo del sonido del Acer: ACPI.BIN aprende el LPE y su códec (\\LPE.TXT) y todo lo de ACPI (\\ACPIDISP.TXT), y se lo da al núcleo para el informe" \
  "^ACPI: LPE: ._SB_\.LPEA (80860F28, el sonido de Intel de Bay Trail), _STA Fh: 3 zonas (90A00000h, " "^ACPI: LPE: códec ._SB_\.I2C2\.RTEK (10EC5640), _STA Fh: en ._SB\.I2C2 (la I2C2, 9091A000h), dirección 1Ch a 400000 Hz" \
  "^ACPI: LPE: lo aprendido, en .LPE\.TXT ([0-9]* octetos: con LPE, 1 códecs por I2C)$" "^ACPI: todo lo de ACPI, en .ACPIDISP\.TXT ([0-9]* octetos: [0-9]* dispositivos, [0-9]* están, [0-9]* sin controlador)$" \
  "^informe: ACPI\.BIN ha dado todo lo de ACPI en texto ([0-9]* octetos), para el informe de los dispositivos$"
mira "y DISPOSIT /ENVIAR lo enseña (sin mandarlo): lo de ACPI con el LPE y el códec, que lleva SONIDO.BIN, el que no está, y el USB" \
  "^== ACPI: las tablas y todos sus dispositivos ==$" "^  ._SB_\.LPEA  80860F28 _UID 1  _STA Fh: está; lo lleva SONIDO\.BIN (lpe\.c)$" \
  "^  ._SB_\.I2C2\.RTEK  10EC5640 _UID 1  _STA Fh: está; lo lleva SONIDO\.BIN (rt5640\.c)$" "^      bus I2C: dirección 1Ch a 400000 Hz, en ._SB\.I2C2$" \
  "^  ._SB_\.I2C2\.RTE0  10EC5645 _UID 1  _STA 0h: no está" "^== El USB, con detalle ==$" "^NO ENVIADO: cancelado (no se ha mandado nada)$"
if saca $X/d.img LPE.TXT $X/lpe0.txt && tr -d '\r' < $X/lpe0.txt > $X/lpe.txt && grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}$" $X/lpe.txt && grep -q "^lpe=80860F28 F 90A00000 9094B000 7C200000 5 29 " $X/lpe.txt \
   && grep -q "^codec=10EC5640 F 2 9091A000 " $X/lpe.txt; then ok "\\LPE.TXT en el disco: el equipo, el LPE y el códec"
else ko "\\LPE.TXT no está o no es como debe: $(head -c 400 $X/lpe.txt 2> /dev/null)"; fi
if saca $X/d.img ACPIDISP.TXT $X/ad0.txt && tr -d '\r' < $X/ad0.txt | iconv -f CP437 -t UTF-8 > $X/ad.txt && grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}$" $X/ad.txt \
   && grep -q "^  ._SB_\.LPEA  80860F28 _UID 1  _STA Fh: está; lo lleva SONIDO.BIN (lpe.c)$" $X/ad.txt && grep -q "^En total: [0-9]* dispositivos ACPI" $X/ad.txt; then
  ok "\\ACPIDISP.TXT en el disco (en la página 437): el equipo y todos los dispositivos"
else ko "\\ACPIDISP.TXT no está o no es como debe: $(head -c 300 $X/ad.txt 2> /dev/null)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 4. SIN ACPI: el núcleo lee \LPE.TXT; SONIDO.BIN lo intenta (en QEMU no hay LPE: lo dice); y el informe trae lo aprendido ----
cp $X/d.img $X/e.img
mdel -i $X/e.img ::ACPI.BIN 2> /dev/null
ESCRIBE=1 DISCO=$X/e.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "sonido" ":pausa 8" "disposit /informe" ":pausa 5" "disposit /enviar" ":pausa 6" "n" ":pausa 1" salir apagar > $X/e.sal 2>&1
tr -d '\r' < $X/e.sal > $X/e.txt
S=$X/e.txt
mira "sin ACPI: el núcleo lee \\LPE.TXT (de este equipo): el LPE con sus zonas, el códec con su I2C (la I2C2, puesta en marcha para él)" \
  "^lpe: (.LPE\.TXT) ._SB_\.LPEA (80860F28), _STA Fh: el sonido LPE de Intel, en 90A00000h (su configuración PCI, en 9094B000h), 5 interrupciones (Bay Trail-CR: el I2S por el SSP0)$" \
  "^lpe: (.LPE\.TXT) el códec de sonido ._SB_\.I2C2\.RTEK (10EC5640): en la I2C2, 1Ch a 400 kHz (la I2C, en 9091A000h)$"
mira "SONIDO.BIN busca el LPE (la llamada 163) y, como en QEMU no hay ni LPE ni códec, lo dice y acaba; el Administrador de dispositivos lo enseña CON ERROR y por qué" \
  "^sonido: LPE: 80860F28 en 90A00000h (configuración PCI en 9094B000h), 5 interrupciones (Bay Trail-CR); códec 10EC5640 en la I2C2, 1Ch; PMC en " \
  "^sonido: NO VA: " "^  \[X\]  Sonido Intel LPE (SST, Bay Trail)  \[80860F28\]" "^  \[X\]  Códec de sonido por I2C (10EC5640)  \[10EC5640\]"
mira "y el informe, sin ACPI en este arranque, trae lo de ACPI aprendido (\\ACPIDISP.TXT)" \
  "^  (aprendido de ACPI en otro arranque de este equipo, que ahora va sin el servicio de ACPI: .ACPIDISP\.TXT)$" \
  "^  ._SB_\.I2C2\.RTEK  10EC5640 _UID 1  _STA Fh: está; lo lleva SONIDO\.BIN (rt5640\.c)$" "^En total: [0-9]* dispositivos ACPI; "
if saca $X/e.img SONIDO.LOG $X/slog0.txt && tr -d '\r' < $X/slog0.txt | iconv -f CP437 -t UTF-8 > $X/slog.txt && grep -q "s\] NO VA: " $X/slog.txt; then ok "\\SONIDO.LOG en el disco, con lo que ha visto y por qué no va"
else ko "\\SONIDO.LOG no está: $(head -c 300 $X/slog.txt 2> /dev/null)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# (auditoría) un \LPE.TXT con las zonas en la memoria: no se usa
cp $X/e.img $X/m.img
{ grep '^equipo=' $X/lpe.txt; printf 'lpe=80860F28 F 00200000 00300000 0 5 29 ._SB_.LPEA\ncodec=10EC5640 F 2 00400000 00000000 100000 1C 400000 00110000 1 ._SB_.I2C2.RTEK\n'; } | sed 's/$/\r/' > $X/LPEMALO.TXT
mcopy -o -i $X/m.img $X/LPEMALO.TXT ::LPE.TXT
ESCRIBE=1 DISCO=$X/m.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" "ver" salir apagar > $X/m.sal 2>&1
tr -d '\r' < $X/m.sal > $X/m.txt
S=$X/m.txt
mira "(auditoría) un \\LPE.TXT con las zonas del LPE y de la I2C en la memoria (la del núcleo): ni el LPE ni el códec se usan, y el núcleo sigue" \
  "^lpe: (.LPE\.TXT) ._SB_\.LPEA (80860F28), _STA Fh: sus zonas (00200000h, 00300000h) no son las de un aparato: no se usa$" \
  "^lpe: (.LPE\.TXT) el códec ._SB_\.I2C2\.RTEK (10EC5640) en la I2C2, 1Ch a 400 kHz: su I2C (00400000h) no vale: no se usa$" "^Hispa-Pentium 0\.8"
}
