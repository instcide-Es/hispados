# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_sonidobt.sh - (SONIDO-BT, INFORME-TODO) la parte 73 de pruebas.sh
# (SOLO=sonidobt), que lee este archivo («.»): la función parte_sonidobt, con
# los ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# El sonido de las tabletas Bay Trail (el Acer One 10: el LPE de Intel sin
# firmware y su códec RT5640 por I2C) y todo lo de ACPI para el informe de
# los dispositivos. Ni QEMU ni nadie emula el LPE, así que, en el anfitrión:
#   1. build/lpe_sim (tests/sonido/lpe_sim.c): lpe.c y rt5640.c de SONIDO.BIN
#      contra un LPE y un RT5640 de mentira, en diez escenarios: el del Acer;
#      el reloj de 19,2 MHz con una trama por entrada y sin lista enlazada;
#      sin la DRAM del DSP; con el «handshake» al revés; sin DMA; sin códec;
#      con otro códec; sin reloj; con los pitidos de prueba; y con el jack;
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
for e in acer lento ram alreves sindma sincodec otrocodec sinreloj prueba jack; do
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
  "^DMA: el anillo en la DRAM del DSP, con lista enlazada, handshake 1: VA " "^EN MARCHA: SSP0, DMA con el anillo en la DRAM del DSP y lista enlazada, handshake 1$"
S=$X/lento.txt
mira "con el reloj de 19,2 MHz: lo ve por el ritmo (36864), pone el divisor 4/25 y sigue; y sin lista enlazada, la recarga automática" \
  "^SSP0: su reloj es de 19,2 MHz: con el divisor 4/25, 4[78][0-9][0-9][0-9] entradas por segundo$" "^SSP0: reloj de 19200000 Hz; cada entrada de la cola es una trama" \
  "con lista enlazada, handshake 1: no va" "con recarga automática, handshake 1: VA "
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
  "^  ._SB_\.PCI0\.LPC0\.PS2M  TOS0100 (_CID SYN0700,SYN0002,PNP0F13)  está (sin _STA); lo lleva raton.cas$"
mira "el _CRS de cada uno: la memoria, las interrupciones, los puertos, el bus I2C con su dirección y su velocidad, y las patillas GPIO" \
  "^      bus I2C: dirección 1Ch a 400000 Hz, en ._SB\.I2C2$" "^      patilla GPIO (interrupción): ._SB\.GPO2, la 9 (por flanco, activa alta)$" \
  "^      memoria: 90A00000h-90BFFFFFh$" "^      IRQ: 29 (por nivel, activa baja)$" "^      puertos: 0060h-0060h$" "^      se llama: Intel(R) Low Power Audio Controller - 80860F28$"
if ! grep -q "[<>]" $S && ! grep -qi "MSDM.*octetos" $S; then ok "el texto no lleva «<» ni «>» (el receptor no los admite) ni nada de la MSDM"; else ko "el texto de ACPI lleva «<», «>» o la MSDM"; fi
}
