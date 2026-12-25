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
#      (SONIDO-3) y el equipo que NO CONTESTA, para que el sonido no pueda
#      parar el equipo: todos los registros a FFh; todos a 0 (lo que da
#      QEMU); el SSP mil veces más lento con el divisor de 19,2 MHz (con la
#      Sonido-2, 3 minutos seguidos con las interrupciones tapadas por
#      pitido); el SSP que se frena al pitar; el códec que deja de contestar;
#      y la caja negra: el equipo clavado en un paso y el arranque siguiente;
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
for e in acer lento ram separa separa2 separa4 alreves sindma sincodec otrocodec sinreloj prueba jack patillas transferencias registros ff ceros despacio sefrena i2cmuere; do
  $R/build/lpe_sim $e > $X/$e.txt 2>&1
  if grep -q "^prueba: 0 fallos$" $X/$e.txt && ! grep -q "^prueba: MAL" $X/$e.txt; then
    ok "lpe_sim $e: $(grep -c '^prueba: BIEN' $X/$e.txt) comprobaciones ($(grep -m1 '^resultado:' $X/$e.txt | sed 's/.*detalle //'))"
  else
    ko "lpe_sim $e: $(grep -m3 '^prueba: MAL' $X/$e.txt | tr '\n' ' ')"
  fi
done
# ---- (SONIDO-SOF) con el firmware libre SOF en el DSP (sof.c), contra el DSP de mentira (tests/sonido/dsp_sim.c) ----
# «sofreal» lee, si está, el fichero de verdad (SOF_RI=.../sof-byt.ri: no va en el repositorio); si no, el de mentira
for e in sof sofreal sofcae sofmuere sofquieto sofno sofi2s sofroto sofsin sofsuma sofcuentas sofusb sofsis sofvuelta sofcaja sofsinunidad; do
  mkdir -p $X/d-$e
  LPE_SIM_DIR=$X/d-$e $R/build/lpe_sim $e > $X/$e.txt 2>&1
  if grep -q "^prueba: 0 fallos$" $X/$e.txt && ! grep -q "^prueba: MAL" $X/$e.txt; then
    ok "lpe_sim $e: $(grep -c '^prueba: BIEN' $X/$e.txt) comprobaciones ($(grep -m1 '^resultado:' $X/$e.txt | sed 's/.*detalle //'))"
  else
    ko "lpe_sim $e: $(grep -m3 '^prueba: MAL\|^DSP de mentira: MAL' $X/$e.txt | tr '\n' ' ')"
  fi
done
# ---- (CHROMEBOOK-SONIDO) el Dell Chromebook 11 «Candy»: el LPE con un MAX98090 de mentira (según su hoja de datos) por el SSP2 y con SOF ----
for e in candy candyhid candy19 candysinreloj candyjck candyssp0 candysin candymudo candytope candyfuerte candyapaga; do
  mkdir -p $X/d-$e
  LPE_SIM_DIR=$X/d-$e $R/build/lpe_sim $e > $X/$e.txt 2>&1
  if grep -q "^prueba: 0 fallos$" $X/$e.txt && ! grep -q "^prueba: MAL\|de mentira: MAL" $X/$e.txt; then
    ok "lpe_sim $e: $(grep -c '^prueba: BIEN' $X/$e.txt) comprobaciones ($(grep -m1 '^resultado:' $X/$e.txt | sed 's/.*códec //'))"
  else
    ko "lpe_sim $e: $(grep -m3 '^prueba: MAL\|de mentira: MAL' $X/$e.txt | tr '\n' ' ')"
  fi
done
S=$X/candy.txt
mira "(CHROMEBOOK-SONIDO) el Candy de mentira: el MAX98090 reconocido (no «Realtek desconocido»), su MCLK del reloj que deja forzado el firmware (PLT_CLK0, 25 MHz) sin tocar el PLT_CLK3, la tubería de SOF por el SSP2, y el PLL del códec enganchado" \
  "^SSP: el puerto del códec es el SSP2: es el que tiene sus cuatro patillas en su función" "^códec: su registro FFh (la revisión del MAX98090) = 43h" \
  "^PMC: el MCLK del códec, el PLT_CLK0 (es el único que el firmware deja forzado): estaba en 1h; ahora 1h: forzado y a 25 MHz$" \
  "^códec: encendido: MCLK 25000000 Hz, PCLK 12500000 Hz (260 veces 48 kHz; hacen falta 256), esclavo I2S de 16 bits, los dos DAC; releído: 1Bh=20 22h=04 25h=01 3Fh=03 45h=80$" \
  "^SOF: la tubería está montada: anfitrión -> búfer -> SSP2 " "^códec: con el flujo en marcha su PLL está enganchado a la trama (estado 00h y 00h): le llegan el reloj MCLK y la trama del SSP2$" \
  "^EN MARCHA: SSP2, con el firmware SOF 2.2.0 (ABI 3.22.1) en el DSP$"
mira "(CHROMEBOOK-SONIDO) el rastro del jack y de las salidas: lo que ve el códec y las patillas de ACPI, y cada cambio de salida con su porqué" \
  "^jack: por el códec, cuando se le vea cambiar (hasta entonces, las dos salidas)$" "^jack: el códec ve «nada enchufado» (LSNS 1, JKSNS 1); las patillas de ACPI valen 1 y 1 " \
  "^jack: el códec ha visto enchufar o quitar algo: desde ahora" "^salidas: altavoces callados, auriculares encendidos (hay auriculares enchufados)$" \
  "^salidas: altavoces encendidos, auriculares callados (elegido a mano: altavoces)$"
mira "(SO-4 de Claude 1) el jack no se da por bueno con un solo cambio: se dice, y solo al verlo volver se apunta en SONIDO.JCK" \
  "^jack: el códec ha visto un cambio (enchufar o quitar algo): con uno solo no se da por bueno"
S=$X/candytope.txt
mira "(SO-3 de Claude 1) «max_altavoz=60» sin la segunda clave: se deja en 44 (0 dB), y se dice cómo subir" "^códec: «max_altavoz=60» pasa de 0 dB (44): se deja en 44\. Para subir de ahí .* hace falta además «max_altavoz_fuerte=1»"
S=$X/candyfuerte.txt
mira "(SO-3) con «max_altavoz_fuerte=1» se acepta, con su aviso en SONIDO.LOG" "^códec: AVISO: «max_altavoz=60» pasa de 0 dB (44) y se acepta por «max_altavoz_fuerte=1»"
S=$X/candyapaga.txt
mira "(SO-5 de Claude 1) si el códec no contesta al apagar, SONIDO.LOG lo dice" "^códec: NO se ha podido apagar el códec (no contesta por I2C)"
S=$X/candysin.txt
mira "(22/12, Claude 1) sin el firmware: se dice que es software libre y cómo ponerlo (no «un controlador»)" "^SOF: cómo ponerlo: SOF-BYT.RI es el archivo «sof-byt.ri» de Sound Open Firmware 2.2 (software libre"
S=$X/candy.txt
if ! grep -v "^prueba: " $S | grep -q "Realtek\|forzado a 19,2 MHz (ahora 5h)"; then ok "(CHROMEBOOK-SONIDO) (ni se le toma por Realtek ni se fuerza el PLT_CLK3 a 19,2 MHz)"; else ko "el Candy: $(grep -v '^prueba: ' $S | grep -m1 'Realtek\|forzado a 19,2')"; fi
S=$X/candyhid.txt
mira "(CHROMEBOOK-SONIDO) si ACPI dice otro códec y contesta un MAX98090 (registros de un octeto, FFh = 43h): se le reconoce igual, y el PLT_CLK3 que se forzó creyéndolo de Realtek vuelve a como estaba" \
  "^códec: FEh (fabricante) = 0043h, FFh (modelo) = 4343h, 00h = 0000h$" "^códec: su registro FFh (la revisión del MAX98090) = 43h" "^EN MARCHA: SSP2, con el firmware SOF"
S=$X/candy19.txt
mira "(CHROMEBOOK-SONIDO) otro equipo: el firmware deja forzado el PLT_CLK2 y a 19,2 MHz: ese es el MCLK, sin dividir" \
  "^PMC: el MCLK del códec, el PLT_CLK2 (es el único que el firmware deja forzado): estaba en 5h; ahora 5h: forzado y a 19,2 MHz$" "^códec: encendido: MCLK 19200000 Hz, PCLK 19200000 Hz (400 veces"
S=$X/candysinreloj.txt
mira "(CHROMEBOOK-SONIDO) si el firmware no deja ningún reloj forzado: se fuerza el PLT_CLK0 (lo del Candy), y se dice" \
  "^PMC: el MCLK del códec, el PLT_CLK0 (el firmware no deja ninguno forzado: el 0, como en el Dell Chromebook 11): estaba en 3h; ahora 1h: forzado y a 25 MHz$"
S=$X/candyssp0.txt
mira "(CHROMEBOOK-SONIDO) el códec cableado al otro SSP: su PLL no se engancha, y SONIDO.LOG dice qué probar" \
  "^códec: con el flujo en marcha su PLL NO se engancha a la trama (estado 20h y 20h): no le llega la trama del SSP2 (otro puerto: «lpe_ssp=0» en SONIDO.INI)"
S=$X/candysin.txt
mira "(CHROMEBOOK-SONIDO) sin el firmware SOF: no va, se dice qué falta, y el códec queda apagado" "^NO VA: falta SOF-BYT.RI (firmware SOF, software libre): cópielo a .HISPA.FIRMWARE$"
S=$X/candymudo.txt
mira "(CHROMEBOOK-SONIDO) el MAX98090 que no contesta por I2C: se dice" "^NO VA: no contesta por I2C (fallo 1)$"
S=$X/sof.txt
mira "(SONIDO-SOF) con SOF-BYT.RI en \\HISPA\\FIRMWARE: el DSP fuera del reinicio y parado, el firmware a su IRAM y su DRAM, «listo», los buzones del manifiesto del fichero, la tubería y el I2S, y el DSP leyendo el anillo a su ritmo" \
  "^SOF: el firmware, en C:.HISPA.FIRMWARE.SOF-BYT.RI" "^SOF: el DSP, fuera del reinicio y parado: CSR 01E40006h$" "^SOF: los buzones, de el fichero (6 ventanas)$" \
  "^SOF: la tubería está montada: anfitrión -> búfer -> SSP0 " "^SOF: el DSP lee el anillo a 19[12][0-9][0-9][0-9] octetos por segundo" "^EN MARCHA: SSP0, con el firmware SOF 2.2.0 (ABI 3.22.1) en el DSP$"
S=$X/sofno.txt
mira "(SONIDO-SOF) el firmware que no arranca: se dice, con los registros, y el DSP queda en reinicio" "^SOF: el firmware no dice «listo» en 3 segundos" "^NO VA: el firmware SOF no arranca en el DSP del LPE"
S=$X/sofroto.txt
mira "(SONIDO-SOF) el fichero que no es un firmware de SOF no se carga: lo de antes (a mano)" "^SOF: .*SOF-BYT.RI (.*) no vale: no es un firmware de SOF" "^EN MARCHA: SSP0, DMA con el anillo en "
# (auditoría 10/12/2026, C1) el firmware corre en un DSP con DMA a toda la memoria: solo el conocido (SHA-256), y con cuentas solo de \HISPA\FIRMWARE
S=$X/sofsuma.txt
mira "(C1) un SOF-BYT.RI bien hecho pero que no es el conocido (otra suma SHA-256) NO se carga, y se dice con su suma: lo de antes (a mano)" \
  "^SOF: C:.HISPA.FIRMWARE.SOF-BYT.RI (8960 octetos) NO SE CARGA: su suma SHA-256 ([0-9a-f]\{64\}) no es la del sof-byt.ri 2.2 del proyecto SOF (48b632b245ddb52f121b78b3fea4fcd232bb6185f869e7d17deb91aee71bcb12)" \
  "^SOF: el SOF-BYT.RI que hay no es el conocido (su suma SHA-256 no coincide) y no se carga" "^EN MARCHA: SSP0, DMA con el anillo en " \
  "^prueba: BIEN: (C1) el fichero que no es el conocido (otra suma SHA-256): al DSP no se le escribe NADA"
if ! grep -q "^SOF: el firmware, en \|^SOF: el DSP, fuera del reinicio" $S; then ok "(C1) (y ni se analiza ni se toca el DSP)"; else ko "(C1) con la suma mala ha seguido: $(grep -m1 '^SOF: el firmware, en \|^SOF: el DSP' $S)"; fi
S=$X/sofcuentas.txt
mira "(C1) con cuentas de usuario, el SOF-BYT.RI de la memoria USB (X:\\FIRMWARE) ni se mira, aunque sea el bueno: solo \\HISPA\\FIRMWARE" \
  "^SOF: hay cuentas de usuario: el firmware solo se mira en .HISPA.FIRMWARE de la unidad del sistema" "^SOF: no está el firmware (SOF-BYT.RI en .HISPA.FIRMWARE" \
  "^prueba: BIEN: (C1) con cuentas, el fichero de la memoria USB (X:.FIRMWARE) ni se mira: al DSP no se le escribe NADA"
S=$X/sofusb.txt
mira "(C1) sin cuentas (la memoria de prueba), el de X:\\FIRMWARE se carga como hasta ahora, con la suma comprobada" "^SOF: el firmware, en X:.FIRMWARE.SOF-BYT.RI (8960 octetos; la suma SHA-256 es la conocida)$" "^EN MARCHA: SSP0, con el firmware SOF 2.2.0"
S=$X/sofsis.txt
mira "(C1) con cuentas, el de \\HISPA\\FIRMWARE (la zona protegida) se carga" "^SOF: hay cuentas de usuario" "^SOF: el firmware, en C:.HISPA.FIRMWARE.SOF-BYT.RI (8960 octetos; la suma SHA-256 es la conocida)$" "^EN MARCHA: SSP0, con el firmware SOF 2.2.0"
# (vuelta del 10/12/2026, 2.ª) la unidad del sistema es la de SC_INFO_UNIDAD (del_sistema = 1); si no se sabe, no se carga
S=$X/sofsinunidad.txt
mira "(vuelta) sin saber cuál es la unidad del sistema, el firmware (aunque sea el bueno) ni se mira: lo de antes (a mano)" \
  "^SOF: no se sabe cuál es la unidad del sistema: el firmware no se carga (lo de antes)$" "^EN MARCHA: SSP0, DMA con el anillo en " \
  "^prueba: BIEN: (vuelta) sin saber la unidad del sistema, el firmware ni se mira: al DSP no se le escribe NADA"
S=$X/sofvuelta.txt
if grep -q "^SOF: los buzones, de el fichero" $S; then ko "(C2) con el primer elemento del manifiesto «en» FFFFFFF9h se han tomado ventanas del fichero"
else mira "(C2) el manifiesto con su primer elemento «en» FFFFFFF9h (o + 8 daba la vuelta): no se lee fuera del fichero; los buzones de siempre, y suena" "^SOF: buzones: DSP 144000h (1024), anfitrión 144400h (1024), flujos 144A00h (512)$" "^EN MARCHA: SSP0, con el firmware SOF 2.2.0"; fi
S=$X/sofcaja.txt
mira "(C3) un buzón de flujos en el que no cabe una posición (16 octetos; la resta daba la vuelta y valía cualquier sitio): no se usa, no va, y se dice" \
  "^SOF: la posición del flujo (40h) no cae en el buzón de flujos (16 octetos)$" "^NO VA: "
# la suma que lleva SONIDO.BIN es la de tools/firmware_sof.sh
if grep -q "^SUMA=48b632b245ddb52f121b78b3fea4fcd232bb6185f869e7d17deb91aee71bcb12$" $R/tools/firmware_sof.sh &&
   [ "$(grep -A1 '^static const u8 suma_sof_22' $R/castel/nucleo32/sonido/sof.c | grep -o '0x[0-9a-f][0-9a-f]' | tr -d '\n' | sed 's/0x//g')" = 48b632b245ddb52f121b78b3fea4fcd232bb6185f869e7d17deb91aee71bcb12 ]; then
  ok "(C1) la suma que lleva sof.c es la de tools/firmware_sof.sh (48b632b2...bcb12)"
else ko "(C1) la suma de sof.c no es la de tools/firmware_sof.sh"; fi
# tools/firmware_sof.sh: lo bajado que no da la suma se BORRA (y no queda el .RI que hubiera de antes); sin red: de un fichero
mkdir -p $X/baja/FIRMWARE; echo "no soy el firmware" > $X/baja/otro.ri; echo viejo > $X/baja/FIRMWARE/SOF-BYT.RI
if ! FIRMWARE_SOF_URL=file://$X/baja/otro.ri bash $R/tools/firmware_sof.sh $X/baja > $X/baja.txt 2>&1 && [ -z "$(ls $X/baja/FIRMWARE)" ] && grep -q "se ha BORRADO" $X/baja.txt; then
  ok "(C1) tools/firmware_sof.sh: lo bajado que no da la suma conocida se borra, sale con error y no queda ningún SOF-BYT.RI en la carpeta"
else ko "(C1) tools/firmware_sof.sh deja un fichero con la suma mala: $(ls $X/baja/FIRMWARE | tr '\n' ' ') $(tail -1 $X/baja.txt)"; fi
S=$X/acer.txt
mira "el Acer de mentira: el LPE a D0, el reloj del códec, el SSP0 medido (96000 entradas por segundo: 25 MHz, una muestra por entrada) y el DMA dando vueltas a la DRAM con la lista enlazada" \
  "^LPE: estaba dormido: a D0" "^PMC: .* forzado a 19,2 MHz (ahora 5h)$" "^SSP0: reloj de 25000000 Hz; cada entrada de la cola es una muestra$" \
  "^DMA: el anillo en la DRAM del DSP, con lista enlazada, handshake 1, los trozos contados en octetos: VA " "^EN MARCHA: SSP0, DMA con el anillo en la DRAM del DSP y lista enlazada, handshake 1$"
S=$X/lento.txt
mira "con el reloj de 19,2 MHz: lo ve por el ritmo (36864), pone el divisor 4/25 y sigue; y sin lista enlazada, la recarga automática" \
  "^SSP0: su reloj es de 19,2 MHz: con el divisor 4/25, 4[78][0-9][0-9][0-9] entradas por segundo$" "^SSP0: reloj de 19200000 Hz; cada entrada de la cola es una trama" \
  "con lista enlazada, handshake 1, los trozos contados en octetos: no va" "con recarga automática, handshake 1, los trozos contados en octetos: VA "
if ! grep -q "^PASO 3[12]" $X/ram.txt && grep -q "^DRAM del DSP: no se toca" $X/ram.txt && grep -q "^EN MARCHA: SSP0, DMA con el anillo en la memoria del equipo y recarga automática, handshake 1$" $X/ram.txt; then
  ok "(SONIDO-4) la DRAM del DSP no se toca si no se pide (en el Acer, escribir en ella con el DSP en reinicio clava el equipo): el anillo, en la memoria del equipo con recarga, y por el SSP0 (el de las patillas puestas)"
else ko "lpe_sim ram: toca la DRAM del DSP, o no acaba en la memoria del equipo por el SSP0: $(grep -m1 '^EN MARCHA\|^PASO 3[12]' $X/ram.txt)"; fi
S=$X/separa.txt
mira "(SONIDO-5) el DMA del Acer: con la recarga da UNA vuelta y se para (espera a que le borren el aviso de fin de trozo): ya no se da por bueno (hacen falta dos vueltas); con la recarga con borrado, sigue" \
  "con recarga automática, handshake 1, los trozos contados en octetos: no va (la lectura avanza [0-9]* octetos por segundo; hacen falta 192000; vueltas: 1;" \
  "^EN MARCHA: SSP0, DMA con el anillo en la memoria del equipo y recarga con borrado, handshake 1$"
S=$X/separa4.txt
mira "(SONIDO-6) el DMA que se para tras cada vuelta y solo vuelve parándolo y arrancándolo: la foto del DMA parado, la escalera (qué lo mueve), y suena con la recarga reanimada" \
  "^FOTO del DMA (parada): SAR " "^ESCALERA 1 (borrar los avisos del DMA): la lectura, de [0-9]* a [0-9]* del anillo: sigue parada" \
  "^ESCALERA 5 (parar el canal y arrancarlo otra vez desde el principio): la lectura, de [0-9]* a [0-9]* del anillo: SE MUEVE" \
  "^EN MARCHA: SSP0, DMA con el anillo en la memoria del equipo y recarga reanimada, handshake 1$" "^PRUEBA: un tono largo por el DMA"
S=$X/sindma.txt
mira "sin DMA que dé vueltas (y sin el firmware SOF): lo dice (falta el firmware), con los registros, y no se queda a medias" "^NO VA: falta SOF-BYT.RI (firmware SOF, software libre): cópielo a .HISPA.FIRMWARE" "^FOTO del DMA (al no ir): SAR "
S=$X/prueba.txt
mira "con lpe_prueba=1 (la memoria de prueba): 1 y 2 pitidos por el SSP0 (altavoces, auriculares), 3 y 4 por el SSP2" \
  "^PRUEBA: 1 pitido(s) por el SSP0 y los ALTAVOCES$" "^PRUEBA: 2 pitido(s) por el SSP0 y los AURICULARES$" "^PRUEBA: 3 pitido(s) por el SSP2 y los ALTAVOCES$" \
  "^PRUEBA: 4 pitido(s) por el SSP2 y los AURICULARES$"
# (SONIDO-3) el equipo que no contesta: ni una espera sin tope, ni las interrupciones tapadas más de 10 ms (un tic)
for e in acer lento ram alreves sindma sincodec otrocodec sinreloj prueba jack patillas transferencias registros ff ceros despacio sefrena i2cmuere; do
  grep -q "^prueba: BIEN: las interrupciones no están tapadas nunca más de 10 ms seguidos (un tic del reloj)$" $X/$e.txt && grep -q "^prueba: BIEN: lpe_buscar acaba dentro de su plazo" $X/$e.txt || ko "lpe_sim $e: las interrupciones tapadas de más, o fuera de plazo: $(grep -m1 '^tiempos:' $X/$e.txt)"
done
S=$X/prueba.txt
mira "(SONIDO-3) los pitidos a mano, en tramos de 8 ms con las interrupciones abiertas entre uno y otro (no 180 ms seguidos, como en la Sonido-2)" \
  "^tiempos: lpe_buscar ha tardado [0-9.]* s; las interrupciones, tapadas [0-9][0-9][0-9]* veces, [0-9]\.[0-9]* ms la que más$"
S=$X/ff.txt
mira "(SONIDO-3) los registros del LPE a FFh (sin corriente o fuera del bus): lo dice y lo deja, sin tocar nada más" "^NO VA: los registros del LPE no contestan (todo FFh): sin corriente o sin reloj$"
S=$X/ceros.txt
mira "(SONIDO-3) los registros a 0 y sin guardar lo escrito (lo que da QEMU): el SSP no corre, sin pitidos, y se deja" \
  "^SSP0: no corre (o no se entiende su ritmo): sin pitidos por él$" "^NO VA: el SSP del LPE no corre (su cola no se vacía): sin reloj$"
S=$X/despacio.txt
mira "(SONIDO-3) el SSP mil veces más lento con el divisor de 19,2 MHz: se mide ANTES de pitar y no se pita (la Sonido-2 pitaba a ciegas: 3 minutos clavada por pitido)" \
  "^SSP0: con el divisor de 19200000 Hz, [0-9]* entradas por segundo (hacen falta 96000)$" "^SSP0: con ese divisor no va al ritmo de 48 kHz: sin pitidos por él$"
if ! grep -q "^PRUEBA: [0-9] pitido" $S; then ok "(y no ha pitado por ningún puerto)"; else ko "con el SSP lento ha pitado: $(grep -m1 '^PRUEBA:' $S)"; fi
S=$X/sefrena.txt
mira "(SONIDO-3) el SSP que corre al medirlo y se frena a medio pitido: el pitido se deja (con tope cada espera y cada tramo) y no se pita más" \
  "^SSP0: el pitido a mano se ha quedado sin sitio en la cola a las [0-9]* tramas de 8640 (el SSP no corre, o corre más despacio de lo medido): se deja$"
S=$X/i2cmuere.txt
mira "(SONIDO-3) el códec que deja de contestar a medias (cada transferencia, 300 ms): a las tres se da por perdido" \
  "^códec: 3 transferencias I2C seguidas han fallado (la última, fallo 5): se da por perdido y ya no se le habla$" "^prueba: BIEN: el códec que deja de contestar: a las 3 transferencias fallidas ya no se le habla$"
# la caja negra: clavado en el paso 22 (los 2 pitidos); el arranque siguiente no lo hace y sigue; y luego en el 40 (un DMA)
rm -rf $X/caja; mkdir -p $X/caja
LPE_SIM_DIR=$X/caja $R/build/lpe_sim clava 22 > $X/clava1.txt 2>&1; e=$?
if [ $e = 77 ] && grep -q "^curso=22 2 pitido(s) a mano por el SSP0 y los auriculares" $X/caja/SONIDO.PAS && grep -q "PASO 22: 2 pitido" $X/caja/SONIDO.LOG; then
  ok "(SONIDO-3) la caja negra: el equipo clavado en el paso 22: \\SONIDO.PAS dice «curso=22 ...» y \\SONIDO.LOG llega hasta ahí"
else ko "la caja negra no deja dicho el paso (salida $e): $(cat $X/caja/SONIDO.PAS 2> /dev/null | tr '\r\n' '  ')"; fi
LPE_SIM_DIR=$X/caja $R/build/lpe_sim clava 40 > $X/clava2.txt 2>&1; e=$?
S=$X/clava2.txt
mira "(SONIDO-3) el arranque siguiente: dice dónde se clavó, guarda el registro de esa vez (\\SONIDO.CLV), NO repite ese paso y sigue con lo demás" \
  "^CAJA NEGRA: la vez anterior el equipo se quedó CLAVADO en el paso 22 2 pitido(s) a mano por el SSP0 y los auriculares\. Ese paso ya no se hace" \
  "^PASO 22 (2 pitido(s) a mano por el SSP0 y los auriculares): NO SE HACE: el equipo se quedó clavado ahí otra vez" "^PRUEBA: 3 pitido(s) por el SSP2 y los ALTAVOCES$"
if [ $e = 77 ] && grep -q "PASO 22: 2 pitido" $X/caja/SONIDO.CLV && grep -q "^clavado=22 " $X/caja/SONIDO.PAS && grep -q "^curso=40 " $X/caja/SONIDO.PAS; then
  ok "(y, clavado ahora en el paso 40, el DMA: \\SONIDO.PAS lleva «clavado=22» y «curso=40»)"
else ko "la segunda vez (salida $e): $(cat $X/caja/SONIDO.PAS 2> /dev/null | tr '\r\n' '  ')"; fi
LPE_SIM_DIR=$X/caja $R/build/lpe_sim otravez > $X/clava3.txt 2>&1; e=$?
S=$X/clava3.txt
mira "(SONIDO-3) y a la tercera: ni el paso 22 ni el 40; el DMA sale con otro modo y el sonido queda en marcha" \
  "^PASO 40 (probar el DMA con el anillo en la DRAM del DSP, lista enlazada, handshake 1): NO SE HACE" "^EN MARCHA: SSP0, DMA con el anillo en la DRAM del DSP y recarga automática, handshake 1$" \
  "^resultado: 1; "
if grep -q "^clavado=22 " $X/caja/SONIDO.PAS && grep -q "^clavado=40 " $X/caja/SONIDO.PAS && grep -q "^sin nada a medias" $X/caja/SONIDO.PAS; then ok "(\\SONIDO.PAS: los dos pasos clavados y nada a medias)"
else ko "\\SONIDO.PAS tras la tercera: $(cat $X/caja/SONIDO.PAS | tr '\r\n' '  ')"; fi
# con cuatro pasos clavados, el LPE ya no se intenta
printf 'clavado=22 a\r\nclavado=40 b\r\nclavado=41 c\r\ncurso=44 d\r\n' > $X/caja/SONIDO.PAS
LPE_SIM_DIR=$X/caja $R/build/lpe_sim otravez 0 > $X/clava4.txt 2>&1
S=$X/clava4.txt
mira "(SONIDO-3) con cuatro pasos clavados, el LPE ya no se intenta (y lo dice): no se puede entrar en un bucle de apagones" \
  "^NO VA: el equipo se ha quedado clavado ya cuatro veces con el sonido: no se intenta más (borre SONIDO.PAS para probar otra vez)$" "^prueba: 0 fallos$"
if ! grep -q "^PASO " $S; then ok "(sin tocar un solo registro)"; else ko "con cuatro clavados ha hecho pasos: $(grep -m1 '^PASO ' $S)"; fi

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
# (CHROMEBOOK-SONIDO) lo del Dell Chromebook 11 «Candy» (tests/acpi/candy-sonido.asl, escrita con lo que dice su informe de dispositivos)
if [ -n "${IASL:-}" ]; then
  cp $R/tests/acpi/candy-sonido.asl $X/ && (cd $X && $IASL -p candy-sonido candy-sonido.asl > iasl2.txt 2>&1)
  if cmp -s $X/candy-sonido.aml $R/tests/acpi/candy-sonido.aml; then ok "tests/acpi/candy-sonido.aml es la que hace iasl de candy-sonido.asl"; else ko "tests/acpi/candy-sonido.aml no es la de candy-sonido.asl (vuelva a hacerla con iasl)"; fi
fi
timeout 120 $R/build/acpi_sim -i2chid -gsb -n 3 -o 38 -osi 0 $(for f in $TB/*.BIN; do printf -- '-t %s ' $f; done) -t $R/tests/acpi/candy-sonido.aml -e $TB/escenario.txt 2>&1 | tr -d '\r' > $X/simcandy.txt
S=$X/simcandy.txt
mira "(CHROMEBOOK-SONIDO) acpi_sim con lo del Candy: \\LPE.TXT sale como el del equipo de verdad (el LPE con 6 interrupciones y el MAX98090 en 10h de la I2C2) y, además, las dos patillas GpioIo del códec (la 14 y la 15 de GPSC: las del jack)" \
  "^lpe=80860F28 F FDA00000 FD8E1000 20000000 6 24 ._SB_\.PCI0\.LPEA$" "^codec=193C9890 F 2 FD8DB000 00000000 [0-9]* 10 400000 00000000 0 ._SB_\.PCI0\.I2C2\.CODC$" \
  "^amcr=F 2 FED0C288 FED0C548 00000000 00000000$" "^ACPI: LPE: códec ._SB_\.PCI0\.I2C2\.CODC: 2 patillas de entrada y salida (las del jack): la 14 (FED0C288h) y la 15 (FED0C548h)$"
mira "(CHROMEBOOK-SONIDO) y en el informe de dispositivos el códec ya no sale «SIN CONTROLADOR»" "^  ._SB_\.PCI0\.I2C2\.CODC  193C9890 _UID 1  _STA Fh: está; lo lleva SONIDO.BIN (max98090.c)$"
S=$X/sim.txt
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

# ---- 5. (SONIDO-3) en QEMU, SONIDO.BIN entero contra un LPE que NO CONTESTA: el códec de mentira del núcleo
# («tactilsim lpesim»: un RT5640 en 1Ch de la I2C2) y los registros del LPE, que en QEMU leen 0 ----
cp $X/e.img $X/s.img
ESCRIBE=1 DISCO=$X/s.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim lpesim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "sonido" ":pausa 14" "ver" ":pausa 2" "disposit /enviar" ":pausa 6" "n" ":pausa 1" salir apagar > $X/s.sal 2>&1
tr -d '\r' < $X/s.sal > $X/s.txt
S=$X/s.txt
mira "(SONIDO-3) QEMU, el LPE que no contesta: el códec (de mentira) se enciende, el SSP no corre por ningún puerto, SONIDO.BIN lo dice y acaba; el sistema sigue" \
  "^sonido: PASO 6: preguntar al códec quién es (I2C2, 1Ch)$" "^sonido: códec: FEh (fabricante) = 10ECh, FFh (modelo) = 6231h" "^sonido: códec: encendido: PLL1 desde MCLK" \
  "^sonido: PASO 10: medir a qué ritmo corre el SSP0$" "^sonido: NO VA: el SSP del LPE no corre (su cola no se vacía): sin reloj$" "^Hispa-Pentium 0\.8"
mira "(SONIDO-3) y el informe lleva la caja negra y el registro del sonido, aunque el sonido no vaya" \
  "^== La caja negra del sonido (SONIDO\.PAS) ==$" "^  sin nada a medias$" "^== El registro del sonido (SONIDO\.LOG) ==$" "^NO ENVIADO: cancelado (no se ha mandado nada)$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# el códec que deja de contestar a medias: el núcleo deja su I2C a las tres transferencias que no acaban
cp $X/e.img $X/u.img
ESCRIBE=1 DISCO=$X/u.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim lpesim=mudo" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "sonido" ":pausa 14" "ver" salir apagar > $X/u.sal 2>&1
tr -d '\r' < $X/u.sal > $X/u.txt
S=$X/u.txt
mira "(SONIDO-3) QEMU, el códec que deja de contestar a medias: SONIDO.BIN lo da por perdido, el núcleo deja su I2C, y el sistema sigue" \
  "^sonido: códec: 3 transferencias I2C seguidas han fallado (la última, fallo 5): se da por perdido y ya no se le habla$" \
  "^lpe: 3 transferencias seguidas con el códec no acaban (la I2C2; van [0-9]*): su I2C se deja hasta arrancar otra vez" "^sonido: NO VA: el códec no se deja programar por I2C$" "^Hispa-Pentium 0\.8"
# (I2C-CRUCE, 25/12/2026) dos tareas con la I2C a la vez: la pantalla táctil de mentira se lee en cada tic (i2chid.cas) y,
# con «lpesim=cruce», la controladora tarda 25 ms (más de dos tics) en encenderse cuando la transferencia va al códec. Si
# transfiere() (i2c.cas) prepara la controladora con las interrupciones abiertas, la lectura de la pantalla se cuela en
# medio y la del códec no acaba: «no contesta por I2C (fallo 5)» SIEMPRE (sin «cruce», una vez de cada veinte o treinta:
# así falló esta parte la noche del 25/12, en el paso de la caja negra). Las órdenes esperan al sistema (:hasta), no al reloj.
cp $X/e.img $X/z.img
ESCRIBE=1 DISCO=$X/z.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim lpesim=cruce" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 120 1 C:.>" ":pausa 1" "sonido" ":hasta 120 1 sonido: NO VA: " ":pausa 1" "ver" ":hasta 60 1 Hispa-Pentium 0.8" salir apagar > $X/z.sal 2>&1
tr -d '\r' < $X/z.sal > $X/z.txt
S=$X/z.txt
mira "(I2C-CRUCE) QEMU, dos tareas con la I2C a la vez (la pantalla táctil en cada tic y el códec, con la controladora tardando 25 ms en encenderse): ninguna transferencia del códec se cruza con otra" \
  "^i2c: («lpesim=cruce») con el códec, la controladora de mentira tarda 25 ms en encenderse" "^sonido: códec: FEh (fabricante) = 10ECh, FFh (modelo) = 6231h, 00h = 0004h$" \
  "^sonido: códec: encendido: PLL1 desde MCLK" "^sonido: PASO 10: medir a qué ritmo corre el SSP0$" "^sonido: NO VA: el SSP del LPE no corre (su cola no se vacía): sin reloj$" "^Hispa-Pentium 0\.8"
if ! grep -q "no contesta por I2C\|Realtek desconocido\|se da por perdido\|no se deja programar\|excepción\|\*\*\*" $S; then ok "(I2C-CRUCE) (ni «no contesta por I2C», ni otro aparato en su lugar, ni una excepción del núcleo)"
else ko "(I2C-CRUCE) una transferencia del códec se ha cruzado con otra: $(grep -m2 'no contesta por I2C\|Realtek desconocido\|se da por perdido\|no se deja programar\|excepción\|\*\*\*' $S | tr '\n' '|')"; fi
# (CHROMEBOOK-SONIDO) en QEMU, el camino del Dell Chromebook 11: el códec de mentira del núcleo es un MAX98090 en 10h («lpesim=max»),
# con un \LPE.TXT como el suyo (el 193C9890 y sus dos patillas); sin el firmware SOF: se dice, y el códec queda apagado
cp $X/e.img $X/k.img
{ grep '^equipo=' $X/lpe.txt; printf 'lpe=80860F28 F 90A00000 9094B000 7C200000 6 24 ._SB_.PCI0.LPEA\ncodec=193C9890 F 2 9091A000 00000000 100000 10 400000 00000000 0 ._SB_.PCI0.I2C2.CODC\namcr=F 2 FED0C288 FED0C548 00000000 00000000\n'; } | sed 's/$/\r/' > $X/LPECANDY.TXT
mcopy -o -i $X/k.img $X/LPECANDY.TXT ::LPE.TXT
ESCRIBE=1 DISCO=$X/k.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim lpesim=max" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "sonido" ":pausa 14" "disposit /informe" ":pausa 5" "sonido /salida auriculares" ":pausa 2" "sonido /salida" ":pausa 2" "ver" salir apagar > $X/k.sal 2>&1
tr -d '\r' < $X/k.sal > $X/k.txt
S=$X/k.txt
mira "(CHROMEBOOK-SONIDO) QEMU, SONIDO.BIN entero con un MAX98090 (de mentira, en 10h de la I2C2, registros de un octeto): reconocido y encendido según su hoja de datos; sin el firmware SOF lo dice y lo apaga; el sistema sigue" \
  "^lpe: (.LPE\.TXT) el códec de sonido ._SB_\.PCI0\.I2C2\.CODC (193C9890): en la I2C2, 10h a 400 kHz" \
  "^sonido: códec: su registro FFh (la revisión del MAX98090) = 43h" "^sonido: códec: encendido: MCLK [0-9]* Hz, PCLK [0-9]* Hz" \
  "^sonido: NO VA: falta SOF-BYT\.RI (firmware SOF, software libre): cópielo a .HISPA.FIRMWARE$" "^Hispa-Pentium 0\.8"
mira "(CHROMEBOOK-SONIDO) la orden SONIDO /SALIDA AURICULARES: el núcleo la guarda y la dice (aquí, sin tarjeta que la atienda)" "^Salida: auriculares (la tarjeta de este equipo no deja elegirla)$"
if ! grep -q "Realtek desconocido\|excepción\|\*\*\*" $S; then ok "(CHROMEBOOK-SONIDO) (ni «Realtek desconocido» ni una excepción del núcleo)"; else ko "el MAX de mentira en QEMU: $(grep -m2 'Realtek desconocido\|excepción\|\*\*\*' $S)"; fi
# (CHROMEBOOK-SONIDO) el camino del Chromebook de verdad: un PORTÁTIL con ACPI EN MARCHA («tabletasim equipo=portatil»), con lo del
# sonido del Candy de ACPI puesto en direcciones libres de QEMU (tests/acpi/candy-qemu.asl) y el MAX98090 de mentira del núcleo.
# En un disco sin \LPE.TXT: ACPI.BIN lo escribe («lpeaprende») y el núcleo lo lee DESPUÉS, en el mismo arranque, con la I2C del
# códec ya encendida; y SONIDO.BIN llega al códec. (En el Chromebook, el 21/12/2026, con ACPI en marcha el LPE ni se miraba)
if [ -n "${IASL:-}" ]; then
  cp $R/tests/acpi/candy-qemu.asl $X/ && (cd $X && $IASL -p candy-qemu candy-qemu.asl > iasl3.txt 2>&1)
  if cmp -s $X/candy-qemu.aml $R/tests/acpi/candy-qemu.aml; then ok "tests/acpi/candy-qemu.aml es la que hace iasl de candy-qemu.asl"; else ko "tests/acpi/candy-qemu.aml no es la de candy-qemu.asl (vuelva a hacerla con iasl)"; fi
fi
cp $X/d.img $X/o.img
mdel -i $X/o.img ::LPE.TXT ::I2C.TXT ::ACPIDISP.TXT ::SONIDO.LOG ::SONIDO.PAS 2> /dev/null
ESCRIBE=1 DISCO=$X/o.img MODULOS= ARRANQUE="ordenes escritura registro tabletasim equipo=portatil tactilsim lpesim=max" QEMU_MAS="-acpitable file=$R/tests/acpi/acer-real.aml -acpitable file=$R/tests/acpi/candy-qemu.aml" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 16" "sonido" ":pausa 14" "ver" salir apagar > $X/o.sal 2>&1
tr -d '\r' < $X/o.sal > $X/o.txt
S=$X/o.txt
mira "(CHROMEBOOK-SONIDO) un portátil con ACPI en marcha y sin \\LPE.TXT: ACPI.BIN lo escribe (el LPE, el MAX98090 y sus dos patillas) y el núcleo lo lee después, en el mismo arranque" \
  "^acpi: el servicio de ACPI se queda en marcha" "^ACPI: LPE: códec ._SB_\.I2C2\.CODC: 2 patillas de entrada y salida (las del jack): la 14 (FED0C288h) y la 15 (FED0C548h)$" \
  "^ACPI: LPE: lo aprendido, en .LPE\.TXT ([0-9]* octetos: con LPE, 1 códecs por I2C)$" \
  "^lpe: (.LPE\.TXT) el códec de sonido ._SB_\.I2C2\.CODC (193C9890): en la I2C2, 10h a 400 kHz" "^lpe: el sonido LPE de este portátil, sabido (.LPE\.TXT): lo pone en marcha SONIDO\.BIN$"
mira "(CHROMEBOOK-SONIDO) y SONIDO.BIN llega a su MAX98090 por la I2C, lo enciende, dice las patillas del jack y, sin el firmware SOF, lo dice; el sistema sigue" \
  "^sonido: códec: su registro FFh (la revisión del MAX98090) = 43h" "^sonido: códec: encendido: MCLK [0-9]* Hz, PCLK [0-9]* Hz" \
  "^sonido: patillas que dice ACPI con el códec (las del jack, sin saber cuál es cuál): FED0C288h vale [01] y FED0C548h vale [01]" \
  "^sonido: NO VA: falta SOF-BYT.RI (firmware SOF, software libre)" "^Hispa-Pentium 0\.8"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# (CHROMEBOOK-SONIDO) la ventana de Sonido cuando la tarjeta deja elegir la salida (aquí, la HD Audio de QEMU con «prueba_salida=1»
# en SONIDO.INI): el botón «Cambiar» pasa de automática a altavoces y a auriculares; y queda guardado en SONIDO.INI
if declare -F miracap > /dev/null; then
  local G=$X/cap
  mkdir -p $G
  cp $X/d.img $X/v.img
  mdel -i $X/v.img ::ACPI.BIN ::LPE.TXT 2> /dev/null
  printf 'volumen=70\r\nprueba_salida=1\r\n' > $X/SONIDO.INI
  mcopy -o -i $X/v.img $X/SONIDO.INI ::SONIDO.INI
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/v.img ARRANQUE="escritorio sintableta sinacpi filachromebook" MODULOS= MEMORIA=128 QEMU_MAS="-audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0" \
    $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 8" ":doble 62 185" ":pausa 3" "sonido /ventana" ":pausa 4" ":captura sal0" ":busca C 100 40 700 500 negrita Cambiar" ":clic @C" ":pausa 2" ":captura sal1" \
    ":clic @C" ":pausa 2" ":captura sal2" ":tecla f9" ":pausa 2" ":captura sal3" ":tecla f10 f10" ":pausa 2" ":captura sal4" ":tecla f8" ":pausa 6" > $X/v.sal 2>&1
  tr -d '\r' < $X/v.sal > $X/v.txt
  S=$X/v.txt
  miracap "(CHROMEBOOK-SONIDO) la ventana de Sonido con una tarjeta que deja elegir la salida: la salida de ahora y el botón «Cambiar»" sal0 texto 100 40 700 500 "Altavoces y auriculares" negrita 100 40 700 500 Cambiar
  miracap "(CHROMEBOOK-SONIDO) «Cambiar»: altavoces (a mano)" sal1 texto 100 40 700 500 "Altavoces (a mano)"
  miracap "(CHROMEBOOK-SONIDO) y otra vez: auriculares (a mano)" sal2 texto 100 40 700 500 "Auriculares (a mano)"
  mira "(CHROMEBOOK-SONIDO) «filachromebook»: la fila de arriba del teclado, como la de un Chromebook" "^teclado: el de un Chromebook: la fila de arriba hace lo que lleva dibujado"
  miracap "(CHROMEBOOK-SONIDO) las teclas de volumen de la fila de arriba: la de bajar (F9), del 70 al 60 %, a la vista en la ventana" sal3 texto 100 40 700 500 "60 %"
  miracap "(CHROMEBOOK-SONIDO) la de subir (F10), dos veces: 80 %" sal4 texto 100 40 700 500 "80 %"
  mirabuscas "(CHROMEBOOK-SONIDO) la ventana de Sonido"
  if saca $X/v.img SONIDO.INI $X/v.ini && tr -d '\r' < $X/v.ini > $X/v.ini.txt && grep -q "^salida=2$" $X/v.ini.txt && grep -q "^volumen=80$" $X/v.ini.txt && grep -q "^silencio=1$" $X/v.ini.txt; then
    ok "(CHROMEBOOK-SONIDO) y la de silencio (F8); todo queda en SONIDO.INI: salida=2 (auriculares, a mano), volumen=80, silencio=1"
  else ko "SONIDO.INI no guarda la salida, el volumen o el silencio: $(tr '\n' ' ' < $X/v.ini.txt 2> /dev/null)"; fi
fi
# la caja negra: el equipo CLAVADO de verdad (las interrupciones tapadas y un bucle sin fin) en el paso 10; y el arranque siguiente
cp $X/e.img $X/c.img
printf 'volumen=70\r\nlpe_clava=10\r\n' > $X/SONIDO.INI
mcopy -o -i $X/c.img $X/SONIDO.INI ::SONIDO.INI
ESCRIBE=1 DISCO=$X/c.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim lpesim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "sonido" ":pausa 14" "ver" ":pausa 3" > $X/c1.sal 2>&1
tr -d '\r' < $X/c1.sal > $X/c1.txt
S=$X/c1.txt
mira "(SONIDO-3) QEMU, el equipo clavado a propósito en el paso 10 (como el Acer con la Sonido-2: sin error, sin contestar)" "^sonido: PRUEBA: lpe_clava=10: el equipo se queda clavado aquí, a propósito$"
if ! grep -q "^Hispa-Pentium 0\.8" $S; then ok "(clavado de verdad: ya no contesta a «ver»)"; else ko "con lpe_clava el equipo sigue contestando"; fi
if saca $X/c.img SONIDO.PAS $X/pas1.txt && tr -d '\r' < $X/pas1.txt | iconv -f CP437 -t UTF-8 | grep -q "^curso=10 medir a qué ritmo corre el SSP0$"; then
  ok "(SONIDO-3) y en el disco queda \\SONIDO.PAS con «curso=10 medir a qué ritmo corre el SSP0» (escrito antes de clavarse)"
else ko "\\SONIDO.PAS no dice el paso: $(tr -d '\r' < $X/pas1.txt 2> /dev/null | iconv -f CP437 -t UTF-8 | head -c 300)"; fi
ESCRIBE=1 DISCO=$X/c.img MODULOS= ARRANQUE="ordenes escritura registro sinacpi tactilsim lpesim" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":pausa 6" "sonido" ":pausa 14" "ver" ":pausa 2" "disposit /enviar" ":pausa 6" "n" ":pausa 1" salir apagar > $X/c2.sal 2>&1
tr -d '\r' < $X/c2.sal > $X/c2.txt
S=$X/c2.txt
mira "(SONIDO-3) el arranque siguiente: SONIDO.BIN dice dónde se clavó, NO repite ese paso, y el sistema llega y sigue vivo" \
  "^sonido: CAJA NEGRA: la vez anterior el equipo se quedó CLAVADO en el paso 10 medir a qué ritmo corre el SSP0\. Ese paso ya no se hace" \
  "^sonido: PASO 10 (medir a qué ritmo corre el SSP0): NO SE HACE: el equipo se quedó clavado ahí otra vez" "^sonido: NO VA: " "^Hispa-Pentium 0\.8"
mira "(SONIDO-3) y el informe se puede mandar: lleva la caja negra (el paso clavado) y el registro de la vez que se clavó" \
  "^== La caja negra del sonido (SONIDO\.PAS) ==$" "^  clavado=10 medir a qué ritmo corre el SSP0$" \
  "^== El registro del sonido de la vez que el equipo se quedó clavado (SONIDO\.CLV) ==$" "PRUEBA: lpe_clava=10: el equipo se queda clavado aquí, a propósito$" "^NO ENVIADO: cancelado (no se ha mandado nada)$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
}
