# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_termo.sh - la parte 46 (SOLO=termo: el Termómetro, TERMO.BIN,
# nucleo32/termo/, y su memoria USB: «TERMO=1 usb.sh») de pruebas.sh, que lee
# este archivo («.»): la función parte_termo, con los ayudantes de
# pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#  0. En el anfitrión: el veredicto (veredicto.c) con los registros de los
#     equipos de verdad (termo/pruebas/*-real.log: el HP Mini 5103 con una
#     zona clavada, el Toshiba NB250 con el sensor clavado en 6 °C, el
#     ThinkPad A275 con 114,3 °C de un registro equivocado), la TjMax de los
#     Intel, el terminal de SSH.BIN (ssh/vt.c) con lo que pintan colores.sh,
#     htop, vim y less de verdad, y el receptor de «Enviar a Carlos»
#     (tools/termo-subida/subir.php con «php -S», y termo-mover.sh).
# QEMU no da temperaturas del procesador: la zona térmica de mentira de
# tests/acpi/termo-qemu.py (-acpitable) lee sus grados de la CMOS (63h), que
# se cambia por el monitor. Se arranca la memoria de verdad (GRUB, xHCI):
#  1. -cpu Haswell: el Termómetro se abre solo; dice que el procesador no da
#     temperatura; la zona y el ventilador de ACPI y el SMBIOS; «Calentar»
#     con la zona a 91 °C (de 100): la parada de seguridad, el enfriamiento y
#     el resumen (.TXT); el CSV y el .LOG con sus sucesos; el registro cada
#     2 s por el reloj; lo ocupado en reposo; el ratón que pasa no repinta;
#     y una zona que lee de un controlador embebido que no contesta (EC0 de
#     la misma SSDT): el porqué en el .LOG y sus escrituras al EC, no hechas.
#  2. Calentando, la máquina se mata sin apagar (kill -9): la FAT, sana
#     (fsck.fat) y el .LOG y el .CSV con sus últimas líneas de la carga.
#  3. Otra vez, con KVM y el procesador del anfitrión si hay /dev/kvm (si no,
#     -cpu phenom): el aviso de que la vez anterior se apagó durante la
#     prueba, con su temperatura; y el MSR que no está (la excepción 13 la
#     recoge el núcleo: el rdmsr «seguro»).
#  4. «Enviar a Carlos» (la tecla E): sin red lo dice; con red, por HTTPS (una
#     raíz de prueba en \RAICES; tls_delante.py delante de subir.php) llega
#     lo de \TERMO y el \ARRANQUE.TXT, con el testigo de la memoria.
#  5. «Terminal» (la tecla T): SSH.BIN, con la llave de la memoria, contra un
#     sshd propio de la prueba (puerto alto, 127.0.0.1, su ForceCommand:
#     termo/pruebas/sesion_ssh.sh): xterm-256color, colores de 24 bits,
#     htop, vim y less a pantalla completa (capturas), las teclas en crudo y
#     el tamaño nuevo al cambiar la ventana (window-change: la ventana
#     empieza de 640 x 380 y se agranda con Alt+Espacio, «Tamaño» y las flechas).
#  6. -smp 4 (con y sin KVM): la carga en los demás procesadores; y sin
#     ninguna NVIDIA, que lo dice sin colgarse («no hay gráficas NVIDIA», también
#     en INFORME.TXT); y en el anfitrión, nvidia.c con fichas de mentira.
#  7. Por UEFI (OVMF, q35, -smp 2): el Termómetro, las zonas y la carga.
#  8. «Rendimiento» (R): las medidas en RENDIMIE.TXT, y que Esc la para.
#     8b. (1.1.1) Varias pruebas en el mismo arranque: Calentar y luego
#     Rendimiento (la pantalla, en capturas: la que está en marcha, su
#     resultado y la lista de todas; INFORME.TXT con cada una en su sección);
#     y con la batería, Calentar sin enchufar y enchufado, con la tabla que
#     las compara.
#     8c. (1.2) la carga fuerte (SSE2): «cargafuerte», la tecla F, la hija y
#     los otros 3 procesadores con SSE2, la parada de seguridad a 91 °C, el
#     INFORME («FUERTE») y lo que corre (QEMU no da RAPL).
#     8d. (1.2) la alimentación con todas las lecturas (desenchufado a mitad:
#     «con batería», con cuánto de cada) y Calentar que espera a ACPI
#     («acpitarde»). En la 4, también (1.2): el cartel, el .LOG e INFORME.TXT
#     («Enviado a Carlos: sí/NO»), el primer servidor que no contesta, 403 y
#     429. Con TERMO_SOLO="fuerte alimentacion enviar", hecha la memoria, solo esas.
# 10. (DISCOS) los discos de dentro: IDE, SATA y NVMe en QEMU, solo leer
#     (pruebas_termo_disco.sh; y en la 0, disco.c con datos simulados).
# 11. (RAM) «Memoria RAM» (M; termo/ram.c y termoram.cas): en el anfitrión, los
#     patrones con un fallo metido (pruebas/ram_prueba.c: un bit pegado, una
#     celda que es otra, un chip, dispersos, solo con calor) y el SMBIOS; en
#     QEMU con 512 MB y -smp 4, la rápida con los demás procesadores, BIEN, en
#     RAM.TXT y en INFORME.TXT; con 3 GB en q35 (1 GB por encima de los 4 GB:
#     la ventana con PSE-36), con un fallo de mentira («ramsimula»): MAL, el
#     mismo bit, en menos de 2 min; el apagón a mitad (el aviso al volver);
#     con un procesador; y Esc, con «Calentar» parado mientras.
# Necesita ser root (usb.sh), qemu-system-x86_64, socat, mtools y fsck.fat;
# para la 0, gcc; para la 4, php y openssl; para la 5, sshd (OpenSSH).

# termo_qemu IMAGEN NOMBRE SEGUNDOS "CPU" "t:orden del monitor"...
# (TQ_RED: la red de QEMU; sin red si no se dice. TQ_FIRM: el firmware, OVMF para UEFI)
# (TQ_DESPUES: con TQ_HASTA, una orden más del monitor cuando ya ha salido)
# (TQ_TRAZA: las órdenes SCSI a la memoria USB, a $Y/NOMBRE.traza (la traza
# de QEMU, con su hora): para contarlas con termo/pruebas/traza_fat.py)
# (TQ_HASTA: una función que mira el puerto serie (el archivo, en CP437, como
# primer argumento) y da 0 cuando ya ha salido lo que se va a comprobar: con
# ella, SEGUNDOS ya no es cuándo se mata la máquina: después de las órdenes,
# se sigue hasta que la función diga que sí (y TQ_MARGEN segundos más, 3 si
# no se dice: lo que se escribe en la memoria después de la línea) o hasta
# TQ_TOPE segundos (el doble de SEGUNDOS si no se dice). Así no depende de lo
# deprisa que vaya el anfitrión (otras pruebas con QEMU a la vez, sin KVM)
# (0.8.15) «t:espera EXPRESIÓN»: llegado t, no se sigue hasta que el puerto
# serie (en CP437: sin letras acentuadas en la expresión) tenga una línea así
# (hasta TQ_ESPERA s, 240 si no se dice); lo que se haya esperado se corre
# todo lo de después (como con la primera tecla): así una temperatura o una
# tecla cae en el momento de la prueba que toca (la carga ya en marcha, la
# batería ya leída...) y no a los N s fijos, que con el anfitrión ocupado
# llegaban antes de tiempo
termo_qemu() {
  local img=$1 n=$2 seg=$3 cpu=$4 t=0 o w q ta= sh=0 tope tz=; shift 4
  rm -f $Y/$n.mon $Y/$n.traza
  [ -n "${TQ_TRAZA:-}" ] && tz="-msg timestamp=on -trace usb_msd_cmd_submit -trace scsi_req_parsed_lba -D $Y/$n.traza"
  # shellcheck disable=SC2086
  ${TQ_QEMU:-qemu-system-x86_64} $cpu ${TQ_FIRM:-} ${TQ_RED:--nic none} -m ${TQ_MEM:-512} -display none -monitor unix:$Y/$n.mon,server,nowait -serial file:$Y/$n.sal -no-reboot \
    -acpitable file=$Y/termo.aml ${TQ_ACPI:-} $tz -device qemu-xhci -drive file=$img,format=raw,if=none,id=u${TQ_USB_OPC:-} -device usb-storage,drive=u,bootindex=1 > /dev/null 2>&1 &
  q=$!
  QPID=$q
  sleep 1
  # (0.8.15) el índice de la CMOS y su dato, de una vez: «o /w 0x70», el
  # índice en el octeto bajo y el dato en el alto (QEMU los escribe uno tras
  # otro sin soltar la máquina). Con dos órdenes, el núcleo o el AML de la
  # batería de prueba podían cambiar el índice entre las dos, y el dato iba a
  # otro registro (la batería al 3 % en vez de «enchufado»: se apagaba)
  printf 'o /w 0x70 0x2d63\n' | socat - UNIX-CONNECT:$Y/$n.mon > /dev/null 2>&1
  local cmos_i=
  # (las teclas y el ratón, al Termómetro: si con el anfitrión ocupado tarda
  # en arrancar, irían a nadie. La primera va, como pronto, 4 s después de
  # «termo: en marcha» (hasta 180 s de espera); lo que la sigue, y el final, se
  # corren lo mismo: así lo de después (las temperaturas, stop/cont, Esc)
  # sigue cayendo en el mismo momento de la prueba)
  tq_hasta_t() { while [ $t -lt $1 ]; do [ -z "$ta" ] && grep -a -q 'termo: en marcha' $Y/$n.sal && ta=$t; sleep 1; t=$((t + 1)); done; }
  for o in "$@"; do
    w=${o%%:*}
    case ${o#*:} in
      sendkey*|mouse_*)
        if [ "$ta" != hecho ]; then
          tq_hasta_t $((w + sh))
          while [ -z "$ta" ] && [ $t -lt $((w + 180)) ]; do grep -a -q 'termo: en marcha' $Y/$n.sal && ta=$t || { sleep 1; t=$((t + 1)); }; done
          if [ -n "$ta" ] && [ $((ta + 4)) -gt $w ]; then sh=$((ta + 4 - w)); echo "        (${n}: el Termómetro, en marcha a los $ta s: lo de después, $sh s más tarde)"; fi
          ta=hecho
        fi;;
    esac
    tq_hasta_t $((w + sh))
    case ${o#*:} in
      espera\ *)
        local rx=${o#*:espera } t0=$t
        while [ $t -lt $((t0 + ${TQ_ESPERA:-240})) ] && kill -0 $q 2> /dev/null && ! LC_ALL=C grep -a -q -- "$rx" $Y/$n.sal; do sleep 1; t=$((t + 1)); done
        LC_ALL=C grep -a -q -- "$rx" $Y/$n.sal || echo "        (${n}: a los $t s, sin «$rx»: se sigue)"
        [ $t -gt $t0 ] && sh=$((sh + t - t0))
        continue;;
    esac
    case ${o#*:} in
      "o /b 0x70 "*) cmos_i=${o#*:o /b 0x70 }; continue;;
      "o /b 0x71 "*)
        if [ -n "$cmos_i" ]; then
          printf 'o /w 0x70 0x%02x%02x\n' "$(( ${o#*:o /b 0x71 } ))" "$(( cmos_i ))" | socat - UNIX-CONNECT:$Y/$n.mon > /dev/null 2>&1
          continue
        fi;;
    esac
    printf '%s\n' "${o#*:}" | socat - UNIX-CONNECT:$Y/$n.mon > /dev/null 2>&1
  done
  [ "$ta" != hecho ] && ta=hecho
  if [ -n "${TQ_HASTA:-}" ]; then
    tope=$((${TQ_TOPE:-$((seg * 2))} + sh))
    while [ $t -lt $tope ] && kill -0 $q 2> /dev/null && ! $TQ_HASTA $Y/$n.sal; do sleep 1; t=$((t + 1)); done
    if $TQ_HASTA $Y/$n.sal; then sleep ${TQ_MARGEN:-3}; else echo "        (${n}: a los $t s, sin lo que se esperaba: $TQ_HASTA)"; fi
    # (TQ_DESPUES: una orden del monitor, ya visto lo que se esperaba; p. ej. «screendump»)
    if [ -n "${TQ_DESPUES:-}" ]; then printf '%s\n' "$TQ_DESPUES" | socat - UNIX-CONNECT:$Y/$n.mon > /dev/null 2>&1; sleep 2; fi
  else
    tq_hasta_t $((seg + sh))
  fi
  kill -9 $q 2> /dev/null
  wait $q 2> /dev/null
  QPID=
  tr -d '\r' < $Y/$n.sal | iconv -f CP437 -t UTF-8 > $Y/$n.txt 2> /dev/null || tr -d '\r' < $Y/$n.sal > $Y/$n.txt
  S=$Y/$n.txt
}

# (para TQ_HASTA) ¿ya ha dicho el Termómetro cómo le ha ido la prueba de escritura?
tq_escritura() { grep -a -q 'termo: prueba de escritura en X:.TERMO: ' $1; }

# (TERMO) 6c. los parones (el MSI GT80, 23/11/2026: 8,6 s sin poder correr a
# los 18 s de carga; el núcleo paró la carga y a los demás procesadores, y
# nadie lo dijo). (a) El Termómetro, 9 s sin poder correr a los 18 s de carga
# (\TERMO\PARON.PRU), con el equipo en marcha: el núcleo para la carga, el
# AVISO dice cuánto, en qué parte y quién tenía el procesador, la carga se
# vuelve a poner en marcha en los 4 y el resultado lo dice. (b) El equipo
# entero parado 14 s (stop/cont del monitor, como un SMI largo: con KVM, el TSC
# sigue y los demás procesadores se paran solos): se dice, se vuelven a poner a
# cargar, y ninguna de las dos deja líneas DATOS dobles (seg= siempre sube)
termo_dobles() {	# el .LOG de la imagen $1: «bien» si seg= sube siempre y no hay dos líneas iguales
  local L
  L=$(mdir -b -i $1@@1M ::TERMO 2> /dev/null | grep '[0-9]\{8\}\.LOG$' | tr -d ' ')
  mtype -i $1@@1M $L 2> /dev/null > $Y/dobles.log
  awk '/ DATOS fase=/ { n++; if (match($0, /seg=[0-9]+/)) { s = substr($0, RSTART + 4, RLENGTH - 4) + 0; if (s <= a) m++; a = s } else m++; if (v[$0]++) m++ }
       END { if (n >= 30 && !m) print "bien " n; else print "mal " n " " m }' $Y/dobles.log
}
termo_parones() {
  local r
  cp $Y/termo.img $Y/p.img
  for f in $(mdir -b -i $Y/p.img@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT)$'); do mdel -i $Y/p.img@@1M "$f" > /dev/null 2>&1; done
  printf '18 9\r\n' > $Y/PARON.PRU
  mcopy -o -i $Y/p.img@@1M $Y/PARON.PRU ::TERMO/PARON.PRU
  termo_qemu $Y/p.img t16 200 "-smp 4,cores=4,threads=1 -cpu Haswell" "44:sendkey 1" "46:sendkey c" "100:sendkey esc"
  mira "un parón del Termómetro de 9 s en la carga (como el MSI GT80): el núcleo para la carga; el AVISO dice cuánto, en qué parte, los SMI y quién tenía el procesador; la carga vuelve en los 4 procesadores" \
    "termo: (prueba) parón de 9 s a los 18 s de carga" "termo: la carga se para: el Termómetro no pregunta" \
    "termo: suceso: AVISO: leer y apuntar ha tardado [0-9]* ms: los sensores .* escribir en la memoria .*SMI del firmware; el equipo entero parado: .*el procesador lo han tenido: TERMO.BIN" \
    "termo: suceso: AVISO: la carga se había parado (el núcleo la para si el Termómetro no puede preguntar en 6 s) y se vuelve a poner en marcha a las [0-9:]* (a los [0-9]* s), en 4 procesadores" \
    "termo: los demás procesadores, al parar: 3, vueltas de carga: [1-9][0-9]* [1-9][0-9]* [1-9]" "termo: resumen: .*La carga se paró 1 vez por un parón del equipo y se volvió a poner en marcha"
  if mtype -i $Y/p.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -q '^PARONES DEL EQUIPO' && mtype -i $Y/p.img@@1M ::TERMO/INFORME.TXT | grep -q 'La carga se paró por eso y se volvió a poner en marcha 1 vez' \
     && mtype -i $Y/p.img@@1M ::TERMO/INFORME.TXT | grep -q 'Interrupciones del firmware (SMI) contadas durante la prueba: 0'; then
    ok "INFORME.TXT: «PARONES DEL EQUIPO» (los SMI contados, el Termómetro sin poder correr y la carga vuelta a poner)"
  else ko "INFORME.TXT, los parones: $(mtype -i $Y/p.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -A4 '^PARONES' | tr '\n' ' ')"; fi
  r=$(termo_dobles $Y/p.img)
  if [ "${r%% *}" = bien ] && grep -q ' DATOS fase=carga.* | smi=0' $Y/dobles.log; then ok "con el parón, ni una línea DATOS doble (${r#* } líneas, seg= siempre sube) y cada una con smi= (MSR 34h)"
  else ko "con el parón, las líneas DATOS: $r"; fi
  # (b) el equipo entero parado: stop/cont
  local cpu="-smp 4,cores=4,threads=1 -cpu Haswell" kvm=
  [ -w /dev/kvm ] && cpu="-enable-kvm -cpu host -smp 4" && kvm=1
  cp $Y/termo.img $Y/p.img
  for f in $(mdir -b -i $Y/p.img@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT)$'); do mdel -i $Y/p.img@@1M "$f" > /dev/null 2>&1; done
  termo_qemu $Y/p.img t17 170 "$cpu" "48:sendkey 1" "50:sendkey c" "66:stop" "80:cont" "110:sendkey esc"
  mira "la máquina entera parada 14 s a mitad de la carga (stop/cont, como un SMI largo): se dice" \
    "termo: suceso: AVISO: \(el equipo entero ha estado parado [0-9]*,[0-9] s\|el reloj del sistema se ha quedado [0-9]* s atrás de golpe\)"
  # Con KVM, al seguir (cont), quién corre primero lo decide el anfitrión: lo
  # normal es que los demás procesadores vean antes que nadie su latido viejo
  # (14 s) y se paren solos, y el Termómetro los vuelve a poner; pero con el
  # anfitrión muy ocupado (otras pruebas con QEMU a la vez) el Termómetro puede
  # preguntar antes (el latido cambia y nadie se para: la carga sigue en los
  # 4) o el núcleo pararla él. Las tres valen; lo que no vale es que la carga
  # no vuelva entera («NO es completa») o que no se diga el parón
  if [ -n "$kvm" ]; then
    local cg
    cg=$(grep -a 'termo: suceso: AVISO: la carga se ha' $S)
    mira "con KVM (el TSC sigue, como en un SMI): el parón, medido con el TSC; y la carga, en los 4 procesadores al acabar" \
      "termo: suceso: AVISO: el equipo entero ha estado parado 1[0-9],[0-9] s en estos 2 s" \
      "termo: los demás procesadores, al parar: 3, vueltas de carga: [1-9][0-9]* [1-9][0-9]* [1-9]"
    if echo "$cg" | grep -q 'NO es completa'; then ko "con KVM, tras el parón la carga no vuelve entera: $cg"
    elif echo "$cg" | grep -q 'se había.* parado solo.*: no le.* llegaba el latido) y se vuelve a poner en marcha .* en 4 procesadores'; then
      ok "con KVM: los demás procesadores se paran solos (su latido, de hace 14 s) y se vuelven a poner a cargar en los 4"
    elif echo "$cg" | grep -q 'la carga se había parado (el núcleo la para.*) y se vuelve a poner en marcha .* en 4 procesadores'; then
      ok "con KVM: la carga la ha parado el núcleo (el Termómetro, tarde: el anfitrión ocupado) y se vuelve a poner en los 4"
    elif [ -z "$cg" ] && grep -a -q 'termo: suceso: AVISO: el equipo entero ha estado parado' $S; then
      ok "con KVM: el Termómetro ha preguntado antes de que los demás procesadores miraran su latido (el anfitrión ocupado): nadie se para y la carga sigue en los 4"
    else ko "con KVM, la carga tras el parón: «$cg»"; grep -a 'termo: AP:\|carga se para' $S | head -n 6 | sed 's/^/        /'; fi
  fi
  r=$(termo_dobles $Y/p.img)
  if [ "${r%% *}" = bien ]; then ok "con la máquina parada, ni una línea DATOS doble (${r#* } líneas, seg= siempre sube)"; else ko "con la máquina parada, las líneas DATOS: $r"; fi
}

# (TERMO) 9. guardar de verdad
termo_guardar() {
  local f n l c
  cp $Y/termo.img $Y/g.img
  mdeltree -i $Y/g.img@@1M ::TERMO > /dev/null 2>&1
  termo_qemu $Y/g.img t13 100 "-cpu Haswell" "44:sendkey 1" "46:sendkey c"
  mira "sin la carpeta TERMO: la hace, prueba a escribir y leer de vuelta, y guarda" "termo: prueba de escritura en X:.TERMO: bien (escrita y leída de vuelta)" \
    "termo: suceso: EMPIEZA la prueba de esfuerzo"
  if sano $Y/g.img 2048; then ok "matada a mitad de la carga: la FAT de la memoria, sana (fsck.fat)"; else ko "matada a mitad: la FAT, mal: $(head -n 3 $P/fsck.txt | tr '\n' ' ')"; fi
  l=$(mdir -b -i $Y/g.img@@1M ::TERMO 2> /dev/null | grep '[0-9]\{8\}\.LOG$' | head -n 1); c=$(mdir -b -i $Y/g.img@@1M ::TERMO 2> /dev/null | grep '[0-9]\{8\}\.CSV$' | head -n 1)
  n=$(mtype -i $Y/g.img@@1M "$c" 2> /dev/null | grep -c ';carga;')
  if [ -n "$l" ] && mtype -i $Y/g.img@@1M "$l" | grep -q 'SUCESO EMPIEZA la prueba de esfuerzo' && mtype -i $Y/g.img@@1M "$l" | grep -q 'DATOS fase=carga' && [ "$n" -ge 10 ]; then
    ok "matada a mitad de la carga: el .LOG (con la carga empezada) y el .CSV ($n líneas de la carga) quedan en la memoria"
  else ko "matada a mitad: lo que queda: LOG «$l» CSV «$c» ($n líneas de la carga): $(mtype -i $Y/g.img@@1M "$l" 2> /dev/null | tail -n 3 | tr '\n' ' ')"; fi
  # (b) de solo lectura (y un disco C: FAT16, que no se toca)
  cp $Y/termo.img $Y/g.img
  rm -f $Y/c.img; dd if=/dev/zero of=$Y/c.img bs=1M count=16 status=none; mkfs.fat -F 16 $Y/c.img > /dev/null
  TQ_USB_OPC=",readonly=on" TQ_ACPI="-drive file=$Y/c.img,format=raw,if=ide,index=0" termo_qemu $Y/g.img t14 70 "-cpu Haswell" "60:screendump $Y/ro.ppm"
  mira "la memoria de solo lectura: lo dice, con el motivo" "termo: prueba de escritura en X:.TERMO: MAL: " "termo: NO se puede guardar en X: (X:.TERMO): "
  if ! mdir -i $Y/c.img ::TERMO > /dev/null 2>&1; then ok "el disco C: del equipo, sin tocar"; else ko "se ha escrito en C:"; fi
  if python3 -I - $Y/ro.ppm << 'FIN'
import sys
d = open(sys.argv[1], 'rb').read()
p = d.split(b'\n', 3); an, al = map(int, p[1].split()); px = p[3]
rojo = sum(1 for i in range(0, len(px) - 2, 3) if px[i] > 160 and px[i + 1] < 70 and px[i + 2] < 60)
sys.exit(0 if rojo > an * 20 else 1)
FIN
  then ok "en la pantalla, la franja roja grande de «NO se puede guardar»"; else ko "no se ve la franja roja en la pantalla"; fi
}

# (TERMO) 0. lo del anfitrión
termo_anfitrion() {
  local T=$AQUI/nucleo32/termo B=$Y/anf r f
  mkdir -p $B
  if ! gcc -O1 -Wall -I$T $T/pruebas/lee_log.c $T/veredicto.c -o $B/lee_log 2> $B/gcc.txt || ! gcc -O1 -Wall -I$T $T/pruebas/tjmax.c $T/veredicto.c -o $B/tjmax 2>> $B/gcc.txt; then
    ko "veredicto.c no compila en el anfitrión: $(head -n 2 $B/gcc.txt)"; return
  fi
  $B/lee_log $T/pruebas/hpmini-5103-real.log > $B/hpmini.txt
  if grep -q 'Medido con «Nucleo 0»: subió de 25,0 °C a 38,0 °C (+13 °C)' $B/hpmini.txt && grep -q 'No cambia en toda la prueba (fija, no cuenta): ACPI \\_TZ_.FDTZ (50,0 °C)' $B/hpmini.txt \
     && grep -q 'no volvió a la de antes de la prueba (25,0 °C)' $B/hpmini.txt && ! grep -q '55,0' $B/hpmini.txt && ! grep -qi 'polvo' $B/hpmini.txt; then
    ok "el registro de verdad del HP Mini 5103: se mide con el procesador (de 25 a 38 °C, +13), la zona FDTZ clavada en 50 °C sale como fija y no cuenta, nada de «volvió a 55 °C»"
  else ko "el veredicto del HP Mini 5103: $(head -c 300 $B/hpmini.txt)"; fi
  $B/lee_log $T/pruebas/thinkpad-a275-real.log > $B/thinkpad.txt
  if grep -q 'No se puede juzgar: ningún sensor da una temperatura creíble' $B/thinkpad.txt && ! grep -q 'PELIGRO' $B/thinkpad.txt; then
    ok "el registro del ThinkPad A275 (114,3 °C fijos de 90): «no se puede juzgar», nunca PELIGRO"
  else ko "el veredicto del ThinkPad A275: $(head -c 300 $B/thinkpad.txt)"; fi
  $B/lee_log $T/pruebas/toshiba-nb250-real.log > $B/toshiba.txt
  if grep -q 'este equipo no da la temperatura del procesador' $B/toshiba.txt; then
    ok "el registro del Toshiba NB250 (el sensor clavado en 6 °C, también en carga): «este equipo no da la temperatura del procesador»"
  else ko "el veredicto del Toshiba NB250: $(head -c 300 $B/toshiba.txt)"; fi
  $B/lee_log $T/pruebas/toshiba-nb250-lento.log > $B/toshiba2.txt
  if grep -q 'medida aproximada: la cifra no es de fiar, la subida sí): subió unos 7 °C (de 16,0 °C' $B/toshiba2.txt && grep -q 'Al parar se enfría bien' $B/toshiba2.txt \
     && ! grep -q 'No se puede juzgar\|fuera de lo posible' $B/toshiba2.txt; then
    ok "el Toshiba NB250 con el sensor lento (16 °C fijos 150 s y luego a 23): «subió unos 7 °C (medida aproximada); se enfría bien», no «no se puede juzgar»"
  else ko "el veredicto del Toshiba con el sensor lento: $(head -c 300 $B/toshiba2.txt)"; fi
  # (la Medion S2217, Atom Z3735F: el procesador a 499 MHz todo el rato, en 4
  # procesadores; hecho del registro del HP Mini, cambiando la marca, la
  # frecuencia y los procesadores: no es un registro de la Medion)
  sed -e 's/procesador Intel(R) Atom(TM) CPU N455   @ 1.66GHz/procesador Intel(R) Atom(TM) CPU  Z3735F @ 1.33GHz/' -e 's/MHz=16[0-9][0-9]/MHz=499/' \
      -e 's/^\(19:13:14 SUCESO\) EMPIEZA/\1 la carga, en 4 procesadores (este y 3 mas: 4 nucleos, 1 hilo por nucleo)\n&/' $T/pruebas/hpmini-5103-real.log > $B/lento.log
  $B/lee_log $B/lento.log > $B/lento.txt
  $B/lee_log $T/pruebas/hpmini-5103-real.log > $B/hpmini3.txt
  if grep -q 'El procesador ha ido a 499 MHz de 1330: la prueba no lo ha calentado de verdad; el sistema no ha subido la frecuencia (estado P), y no se ha frenado por calor' $B/lento.txt \
     && ! grep -q 'MHz de' $B/hpmini3.txt; then
    ok "a 499 MHz de 1330 (Atom Z3735F, el estado P mínimo): lo dice, «no se ha frenado por calor»; el HP Mini a 1640 de 1660, no"
  else ko "la frecuencia baja: $(head -c 400 $B/lento.txt)"; fi
  # (TERMO) el MSI GT80: la carga rota por un parón y que no vuelve entera (un
  # AVISO de TERMO.BIN metido en el registro del HP Mini): no se da por buena
  awk '{print} /DATOS fase=carga/ {n++; if (n == 3) print "19:13:20 SUCESO AVISO: la carga se habia parado (el nucleo la para si el Termometro no puede preguntar en 6 s) y solo vuelve en 1 de los 2 procesadores: desde las 19:13:20 (a los 6 s) NO es completa"}' \
    $T/pruebas/hpmini-5103-real.log > $B/rota.log
  $B/lee_log $B/rota.log > $B/rota.txt
  if grep -q 'OJO: la carga dejó de ser completa a los 6 s (a las 19:13:20)' $B/rota.txt && grep -q 'No se puede dar por buena la temperatura en carga' $B/rota.txt \
     && ! grep -q 'La temperatura en carga es buena' $B/rota.txt; then
    ok "la carga rota por un parón (el MSI GT80) y que no vuelve entera: el resultado dice desde cuándo y no da la temperatura por buena"
  else ko "la carga rota: $(head -c 400 $B/rota.txt)"; fi
  # (NVIDIA) nvidia.c con fichas de mentira: Maxwell (GM204 del GT80) y Pascal
  # (GP107 del GL553VD), el sensor apagado o forzado, 0BADFxxxh, la 2.ª tarjeta
  # sin enlace, Optimus y nada
  if gcc -O1 -Wall -Wextra -DNV_ANFITRION -I$T $T/pruebas/nvidia_prueba.c $T/nvidia.c -o $B/nvidia_prueba 2> $B/gccnv.txt && $B/nvidia_prueba > $B/nvidia.txt; then
    ok "las gráficas NVIDIA (nvidia.c, sin NVIDIA de verdad): $(grep -c '^bien' $B/nvidia.txt) comprobaciones bien (la temperatura de Maxwell y Pascal como nouveau, «GPU 1» y «GPU 2» del GT80, mínima/media/máxima, más de 90 °C, la tarjeta que no enlaza, Optimus)"
  else ko "las gráficas NVIDIA: $(head -n 2 $B/gccnv.txt) $(grep '^mal' $B/nvidia.txt | head -n 3)"; fi
  if $B/tjmax > $B/tjmax.txt; then ok "la TjMax de los Intel que no la dicen: $(grep -c '^bien' $B/tjmax.txt) procesadores bien (el Atom N455 del HP Mini y del Toshiba, 100 °C; los N270, 90)"
  else ko "la TjMax: $(grep '^mal' $B/tjmax.txt | head -n 2)"; fi
  # (TERMO) la potencia y los frenos (potencia.c) con MSR de mentira: QEMU no tiene RAPL
  if ! gcc -O1 -Wall -Wextra -I$T $T/pruebas/potencia_prueba.c $T/potencia.c -o $B/potencia 2> $B/gccpo.txt; then
    ko "potencia.c no compila en el anfitrión: $(head -n 2 $B/gccpo.txt)"
  elif $B/potencia > $B/potencia.txt; then
    ok "potencia.c con MSR de mentira ($(grep -c '^bien' $B/potencia.txt) cosas): el MSI GT80 frenado por PL1 a 30 W con el cargador («la fuente o el ajuste del fabricante»), PROCHOT de la placa con el procesador fresco («apunta a la alimentación»), pegado al PL1 (normal), el PL1 bajo el TDP; la vuelta de 32 bits de RAPL (1.2.1: y la lectura tan tarde que ha podido dar la vuelta, perdida y dicha), las marcas de registro puestas a 0, los C-states; el Atom (µJ), el AMD Zen y las máquinas virtuales («no lo tiene»)"
  else ko "potencia.c: $(grep '^mal' $B/potencia.txt | head -n 3 | tr '\n' ' ')"; fi
  # el terminal de SSH.BIN
  python3 -I $AQUI/nucleo32/juegos/datos386.py $B/datos386.h $B/letra.h
  if gcc -O1 -Wall -Wextra -Wno-unused-parameter -I$B -I$AQUI/nucleo32/ssh $AQUI/nucleo32/ssh/vt.c $AQUI/nucleo32/ssh/pruebas/vt_prueba.c -o $B/vt_prueba 2> $B/gccvt.txt; then
    python3 -I $AQUI/nucleo32/ssh/pruebas/graba.py 100 30 $B/colores.bin 5 bash $AQUI/nucleo32/ssh/pruebas/colores.sh
    $B/vt_prueba 100 30 $B/colores.bin $B/colores.ppm 0 0 2 2 0 6 > $B/colores.txt
    if grep -q '^fila 02: ╭──────────────────────────────────────────╮' $B/colores.txt && grep -q '^fila 06: ⏺ Leyendo termo.c' $B/colores.txt \
       && grep -q '^fila 11: ✻ Pensando… (esc para parar)' $B/colores.txt && grep -q '^fila 13: │ ❯' $B/colores.txt \
       && grep -q '^celda 0,0: U+0020 letra [0-9A-F]* fondo FF5000' $B/colores.txt && grep -q '^celda 2,2: U+2500 letra D77757' $B/colores.txt \
       && grep -q 'resp: \\e\[8;30;100t\\e\[17;1R\\e\]11;rgb:1515/1818/1d1d\\e\\\\e\[?2026;2\$y\\e\[?62;22c' $B/colores.txt \
       && grep -q 'pegado 1; sincro 0' $B/colores.txt; then
      ok "el terminal (vt.c) con una interfaz como la de Claude Code: 24 bits (FF5000), cajas redondas, ⏺ ⎿ ✻ ❯, la línea del «pensando» repintada en su sitio, la actualización sincronizada (2026) y sus preguntas (tamaño, cursor, fondo, DECRQM, DA)"
    else ko "el terminal con colores.sh:"; sed 's/^/        /' $B/colores.txt | head -20; fi
    for r in htop vim less; do
      command -v $r > /dev/null || continue
      case $r in
      htop) python3 -I $AQUI/nucleo32/ssh/pruebas/graba.py 100 30 $B/htop.bin 4 htop -d 10 ;;
      vim) python3 -I $AQUI/nucleo32/ssh/pruebas/graba.py 100 30 $B/vim.bin 4 vim -n -u NONE -N -c 'syntax on' -c 'set number' $AQUI/nucleo32/ssh/vt.h ;;
      less) python3 -I $AQUI/nucleo32/ssh/pruebas/graba.py 100 30 $B/less.bin 3 less $AQUI/nucleo32/ssh/vt.h ;;
      esac
      $B/vt_prueba 100 30 $B/$r.bin $B/$r.ppm > $B/$r.txt
    done
    if [ -s $B/htop.txt ] && grep -q '^fila 29: F1Help  F2Setup' $B/htop.txt && grep -q 'alterna 1' $B/htop.txt && grep -q 'Load average' $B/htop.txt; then
      ok "htop de verdad (100 x 30) en el terminal: los medidores, la lista y la barra de abajo, en la pantalla alternativa"
    elif [ -s $B/htop.txt ]; then ko "htop en el terminal: $(grep '^fila 0[0-2]\|^fila 29' $B/htop.txt | tr '\n' ' ')"; fi
    if [ -s $B/vim.txt ] && grep -q '^fila 00:   1 /\* vt.h' $B/vim.txt && grep -q 'alterna 1' $B/vim.txt; then
      ok "vim de verdad: los números de línea y los colores de la sintaxis, en la pantalla alternativa"
    elif [ -s $B/vim.txt ]; then ko "vim en el terminal: $(head -n 2 $B/vim.txt | tr '\n' ' ')"; fi
    if [ -s $B/less.txt ] && grep -q '^fila 00: /\* vt.h' $B/less.txt; then ok "less de verdad: el archivo, desde arriba"
    elif [ -s $B/less.txt ]; then ko "less en el terminal: $(head -n 2 $B/less.txt | tr '\n' ' ')"; fi
    [ -n "${CAPTURAS_A:-}" ] && { mkdir -p "$CAPTURAS_A"; cp $B/*.ppm "$CAPTURAS_A"/ 2> /dev/null; }
  else ko "vt.c no compila en el anfitrión: $(head -n 2 $B/gccvt.txt)"; fi
  # el receptor de «Enviar a Carlos»
  if command -v php > /dev/null && command -v curl > /dev/null; then
    local W=$B/php TG U L PPID_PHP
    rm -rf $W; mkdir -p $W/www/termo $W/datos/registro $W/ftp
    cp $AQUI/../tools/termo-subida/subir.php $W/www/termo/
    TG=$(head -c 32 /dev/urandom | od -An -tx1 | tr -d ' \n')
    echo "$(printf '%s' $TG | sha256sum | cut -d' ' -f1) Portatil-gamer prueba" > $W/testigos.txt
    local PPH=$(python3 -I -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
    TERMO_TESTIGOS=$W/testigos.txt TERMO_DATOS=$W/datos php -S 127.0.0.1:$PPH -t $W/www > $W/php.log 2>&1 &
    PPID_PHP=$!
    sleep 1
    printf 'a;b\r\n1;2\r\n' > $W/11221912.CSV; head -c 5000000 /dev/zero > $W/GRANDE.CSV; printf '<?php echo 1;' > $W/MALO.TXT
    U=http://127.0.0.1:$PPH/termo/subir.php; L=20261122-201500-ABCD
    {
      curl -s -w ' [%{http_code}]\n' --form-string testigo=$TG --form-string equipo=otro --form-string lote=$L -F archivo=@$W/11221912.CSV $U
      curl -s -w ' [%{http_code}]\n' --form-string testigo=$TG --form-string lote=$L -F "archivo=@$W/11221912.CSV;filename=../../x.php" $U
      curl -s -w ' [%{http_code}]\n' --form-string testigo=$(printf '%064d' 0) --form-string lote=$L -F archivo=@$W/11221912.CSV $U
      curl -s -w ' [%{http_code}]\n' --form-string testigo=$TG --form-string lote=$L -F archivo=@$W/GRANDE.CSV $U
      curl -s -w ' [%{http_code}]\n' --form-string testigo=$TG --form-string lote=$L -F archivo=@$W/MALO.TXT $U
      curl -s -w ' [%{http_code}]\n' --form-string testigo=$TG --form-string lote=../x -F archivo=@$W/11221912.CSV $U
    } | tr -d '\n' | sed 's/\]/]\n/g' > $W/resp.txt
    kill $PPID_PHP 2> /dev/null; wait $PPID_PHP 2> /dev/null
    if grep -q '^OK 11221912.CSV 10 \[200\]' $W/resp.txt && grep -q '^ERROR nombre o tipo que no vale.*\[415\]' $W/resp.txt && grep -q '^ERROR testigo desconocido o revocado \[403\]' $W/resp.txt \
       && grep -q '\[413\]' $W/resp.txt && grep -q '^ERROR no es un texto del Termómetro \[415\]' $W/resp.txt && grep -q '^ERROR lote que no vale \[400\]' $W/resp.txt \
       && [ -s $W/datos/entrantes/Portatil-gamer/$L/11221912.CSV ] && [ "$(stat -c %a $W/datos/entrantes/Portatil-gamer/$L/11221912.CSV)" = 600 ] \
       && [ "$(find $W/datos/entrantes -type f | wc -l)" = 1 ] && grep -q '127.0.0.1 Portatil-gamer 11221912.CSV OK' $W/datos/registro/subidas.log; then
      ok "subir.php: con el testigo, a entrantes/<equipo del testigo>/<lote>/ (0600); sin él (403), con un nombre o un tipo que no (415), de más de 4 MB (413), PHP disfrazado (415) o un lote raro (400), nada; y la IP y la hora en el registro"
    else ko "subir.php:"; sed 's/^/        /' $W/resp.txt; fi
    # termo-mover.sh: lo quieto, al FTP (de prueba)
    touch -d '-5 min' $W/datos/entrantes/Portatil-gamer/$L/11221912.CSV
    # (lo hace el cron como root: chown a root. Sin ser root, solo con
    # PRUEBAS_SUDO=1 se usa «sudo -n»; si no, no se mira. Todo, dentro de $W)
    SUDO_M=; MOVER=1
    if [ "$(id -u)" != 0 ]; then
      if [ "${PRUEBAS_SUDO:-0}" = 1 ] && sudo -n true 2> /dev/null; then SUDO_M="sudo -n"; else MOVER=; fi
    fi
    if [ -n "$MOVER" ]; then
      $SUDO_M bash $AQUI/../tools/termo-subida/termo-mover.sh $W/datos/entrantes $W/ftp > $W/mover.txt 2>&1
      if [ -s $W/ftp/Portatil-gamer/Termometro/subidas/$L/11221912.CSV ] && [ ! -e $W/datos/entrantes/Portatil-gamer/$L/11221912.CSV ] \
         && [ "$(stat -c '%U %a' $W/ftp/Portatil-gamer/Termometro/subidas/$L/11221912.CSV)" = "root 644" ]; then
        ok "termo-mover.sh: lo que lleva quieto más de 2 min pasa a Pendientes/<equipo>/Termometro/subidas/<lote>/, de root y 0644"
      else ko "termo-mover.sh: $(cat $W/mover.txt | head -n 3)"; fi
      [ -n "$SUDO_M" ] && case "$W/ftp" in "$B"/*) $SUDO_M rm -rf -- "$W/ftp" ;; esac   # (lo de root, que si no no se puede borrar; solo dentro de $B)
    else
      echo "  (sin ser root y sin PRUEBAS_SUDO=1: termo-mover.sh, que deja los archivos de root, no se mira)"
    fi
  else echo "  (sin php o sin curl: sin el receptor de «Enviar a Carlos»)"; fi
}

. $AQUI/pruebas_termo_disco.sh   # (DISCOS) termo_disco_anfitrion y termo_discos

parte_termo() {
echo "== (TERMO) Hispa-Pentium: el Termómetro (TERMO.BIN) y su memoria USB =="
local Y=$P/termo S C="o /b 0x70 0x63" L N
mkdir -p $Y
export MTOOLS_SKIP_CHECK=1
termo_anfitrion
termo_disco_anfitrion   # (DISCOS) disco.c con datos simulados
if [ "$(id -u)" != 0 ] || ! command -v qemu-system-x86_64 > /dev/null; then echo "  (sin ser root o sin qemu-system-x86_64: sin el Termómetro en QEMU)"; return; fi
python3 -I $AQUI/../tests/acpi/termo-qemu.py $Y/termo.aml
# (de 64 MB, como las de verdad: con 32 quedaban 6 MB libres, y la pantalla
# de F12 y la de INFORME.BMP (6 MB cada una, a trozos; se mata la máquina a
# medias) la llenaban: luego, ni INFORME.TXT ni la prueba de escritura)
if TERMO=1 USB_MB=64 TERMO_PARA=$Y/para.txt bash $AQUI/nucleo32/usb.sh $Y/termo.img > $Y/usb.txt 2>&1 && mtype -i $Y/termo.img@@1M ::boot/grub/grub.cfg | grep -q "escritorio .*termo"; then
  ok "usb.sh con TERMO=1: la memoria de 64 MB con TERMO.BIN y el menú que arranca el escritorio con «termo»"
else ko "usb.sh con TERMO=1: $(tail -n 2 $Y/usb.txt)"; return; fi
if mtype -i $Y/termo.img@@1M ::TERMO/ENVIO.INI | grep -q "^testigo=$(sed -n 's/^testigo=//p' $Y/para.txt)" && mtype -i $Y/termo.img@@1M ::TERMO/SSH.INI | grep -q '^equipo=' \
   && [ "$(mdir -b -i $Y/termo.img@@1M ::TERMO/SSH 2> /dev/null | grep -c 'ID_ED')" = 2 ] && grep -q '^llave=ssh-ed25519 ' $Y/para.txt \
   && grep -q "^sha256=$(sed -n 's/^testigo=//p' $Y/para.txt | tr -d '\n' | sha256sum | cut -d' ' -f1)$" $Y/para.txt; then
  ok "la memoria lleva su testigo (ENVIO.INI) y su llave propia (TERMO\\SSH\\ID_ED.SSH y .PUB, SSH.INI); el testigo, su SHA-256 y la llave pública, una vez, aparte"
else ko "lo de la memoria (ENVIO.INI, SSH.INI, la llave): $(cat $Y/para.txt 2> /dev/null | head -n 2)"; fi
# (TERMO 1.2) TERMO_SOLO="fuerte enviar alimentacion": hecha la memoria, solo esas (para ir más deprisa)
if [ -n "${TERMO_SOLO:-}" ]; then
  for f in $TERMO_SOLO; do termo_$f; done
  return
fi
# 1. la parada de seguridad; el ratón que pasa (sin repintar), lo ocupado, cada 2 s
TQ_HASTA=tq_cuadro TQ_TOPE=420 termo_qemu $Y/termo.img t1 150 "-cpu Haswell" "38:mouse_move 40 30" "39:mouse_move -20 25" "40:mouse_move 35 -10" "41:mouse_move -40 -30" "42:sendkey f12" \
  "44:sendkey 1" "46:sendkey c" "47:espera termo: carga en marcha" "58:$C" "58:o /b 0x71 91" "59:espera termo: fin de la carga a los" "70:$C" "70:o /b 0x71 50"
mira "se abre solo al arrancar; el procesador emulado no da temperatura y se dice; la zona de ACPI, su ventilador y el SMBIOS" \
  "escritorio: lanzo .TERMO.BIN" "termo: procesador «Intel Core Processor (Haswell)»" \
  "termo: suceso: sensor «Zona ACPI ._TZ_.TZ01»: 45,0 °C (límite 100,0 °C)" "termo: suceso: ventilador 1: 2400 r.p.m." "equipo «QEMU "
mira "(EC) la zona TZ02 lee del controlador embebido (que en QEMU no contesta): el porqué, en el .LOG; lo que su _TMP quiere escribir en el EC, no se escribe" \
  "termo: suceso: sensor «Zona ACPI ._TZ_.TZ02»: sin dato (--): _TMP falla: AE_TIME" "EC: (TERMO) el AML quiere escribir 01h en EC.11h.: no se escribe (solo lectura)" \
  "termo: suceso: ACPI: el controlador embebido (EC), al leer las zonas: [0-9]* lecturas, [1-9][0-9]* sin respuesta a tiempo, [1-9][0-9]* escrituras del AML no hechas"
mira "Calentar (5 min): la tarea hija carga; a 91 °C de 100, la parada de seguridad; luego el enfriamiento y el resumen" \
  "termo: calentar 300 s (la carga en una tarea hija)" "termo: carga en marcha" "termo: fin de la carga a los [0-9]* s (PARADA DE SEGURIDAD); pico 91,0 °C" \
  "termo: carga parada" "termo: resumen: PARADA DE SEGURIDAD" "PELIGRO: se ha parado por seguridad" "termo: suceso: informe para el técnico: X:.TERMO.INFORME.TXT y INFORME.BMP"
if grep -q 'termo: estado fase=reposo .* sin_motivo=0$' $S && ! grep -q 'sin_motivo=[1-9]' $S; then
  ok "(PARPADEO) el ratón que solo pasa por encima del Termómetro no hace pintar nada (sin_motivo=0 en cada estado) y lo pintado se sube por trozos ($(sed -n 's/.* subidos=\([0-9]*\).*/\1/p' $S | tail -n 1) puntos en total)"
else ko "(PARPADEO) se pinta sin motivo: $(grep -o 'pintados=.*' $S | tail -n 1)"; fi
L=$(mdir -b -i $Y/termo.img@@1M ::TERMO 2> /dev/null | tr -d ' ')
if echo "$L" | grep -q 'LOG$' && echo "$L" | grep -q 'CSV$' && echo "$L" | grep -q 'TXT$' \
   && mtype -i $Y/termo.img@@1M $(echo "$L" | grep '[0-9]\{8\}\.CSV$') | grep -q '^[0-9/]*;[0-9:]*;[0-9]*;carga;91,0;' \
   && mtype -i $Y/termo.img@@1M $(echo "$L" | grep '[0-9]\{8\}\.LOG$') | grep -q 'SUCESO ACABA la carga .*PARADA DE SEGURIDAD' \
   && mtype -i $Y/termo.img@@1M $(echo "$L" | grep '[0-9]\{8\}\.LOG$') | grep -q ' ARRANQUE '; then
  ok "en la memoria, \\TERMO: el CSV (91,0 en la carga), el .LOG (el arranque, los sucesos) y el resumen .TXT"
else ko "\\TERMO de la memoria: $(echo $L)"; fi
# cada 2 s por el reloj (el HP Mini apuntaba a veces cada 4 s)
N=$(mtype -i $Y/termo.img@@1M $(echo "$L" | grep '[0-9]\{8\}\.CSV$') 2> /dev/null | awk -F';' 'NR > 1 && $3 ~ /^[0-9]+$/ { if (a != "") { d = $3 - a; if (d > 3) m++; n++ } a = $3 } END { printf "%d %d", n, m + 0 }')
if [ "${N% *}" -ge 40 ] && [ "${N#* }" -le 1 ]; then ok "el registro, cada 2 s por el reloj: ${N% *} líneas y ${N#* } huecos de más de 3 s (con la carga y la memoria USB escribiendo)"
else ko "el registro no va cada 2 s: líneas y huecos ${N:-?}"; fi
N=$(mtype -i $Y/termo.img@@1M $(echo "$L" | grep '[0-9]\{8\}\.LOG$') 2> /dev/null | sed -n 's/.*DATOS fase=reposo.*ocupado=\([0-9]*\)%.*/\1/p' | sort -n | head -n 5 | tail -n 1)
if [ -n "$N" ] && [ "$N" -le 15 ]; then ok "lo ocupado del procesador en reposo, en el .LOG (ocupado=...): $N % (el núcleo descansa con hlt; el Termómetro duerme entre lecturas)"
else ko "lo ocupado en reposo: ${N:-no sale en el .LOG} %"; fi
# 2. el apagón, calentando
for f in $(mdir -b -i $Y/termo.img@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT)$'); do mdel -i $Y/termo.img@@1M "$f" > /dev/null 2>&1; done
termo_qemu $Y/termo.img t2 70 "-cpu Haswell" "46:sendkey c" "47:espera termo: carga en marcha" "56:$C" "56:o /b 0x71 80" "57:espera termo: estado fase=carga .*=80,0 "
dd if=$Y/termo.img of=$Y/part.img bs=1M skip=1 status=none
L=$(mdir -b -i $Y/part.img ::TERMO 2> /dev/null | tr -d ' ')
if fsck.fat -n $Y/part.img > $Y/fsck.txt 2>&1 && mtype -i $Y/part.img $(echo "$L" | grep '[0-9]\{8\}\.LOG$') | tail -n 1 | grep -q 'DATOS fase=carga max=80,0' \
   && mtype -i $Y/part.img $(echo "$L" | grep '[0-9]\{8\}\.CSV$') | tail -n 1 | grep -q ';carga;80,0;'; then
  ok "el equipo se apaga de golpe calentando: la FAT sana y el .LOG y el .CSV acaban en la carga, a 80 °C"
else ko "el apagón: $(tail -n 2 $Y/fsck.txt | tr '\n' ' ')"; fi
# 3. la vez siguiente
local cpu="-cpu phenom"
[ -w /dev/kvm ] && cpu="-enable-kvm -cpu host"
termo_qemu $Y/termo.img t3 70 "$cpu"
mira "al arrancar otra vez: «la última vez se apagó durante la prueba, a 80 °C»; el MSR que no está, recogido ($cpu)" \
  "termo: aviso: La última vez .*durante la PRUEBA DE ESFUERZO (calentando), a las [0-9:]*, con el más caliente a 80,0 °C" \
  "termo: MSR 19Ch sin sensor: "
[ -w /dev/kvm ] && mira "con KVM: el MSR 19Ch, que este procesador no tiene, da la excepción 13 y el núcleo la recoge" "termo: MSR 19Ch sin sensor: no lo tiene (lectura recogida por el núcleo)"
# 6. (TERMO) los demás procesadores: -smp 4 (como el MSI GT80: 4 núcleos), sin y con KVM
mdel -i $Y/termo.img@@1M ::TERMO/INFORME.TXT > /dev/null 2>&1
TQ_HASTA=tq_informe TQ_TOPE=420 termo_qemu $Y/termo.img t4 140 "-smp 4,cores=4,threads=1 -cpu Haswell" "44:sendkey 1" "46:sendkey c" "47:espera termo: carga en marcha" "60:$C" "60:o /b 0x71 91" "61:espera termo: fin de la carga a los" "72:$C" "72:o /b 0x71 50" "100:screendump $Y/smp.ppm"
mira "-smp 4 (sin KVM): al calentar, el núcleo despierta a los otros 3 procesadores, cargan (sus vueltas suben) y se duermen otra vez al parar" \
  "termo: suceso: la carga, en 4 procesadores (este y 3 más: 4 núcleos, 1 hilo por núcleo)" "termo: los demás procesadores, al parar: 3, vueltas de carga: [1-9][0-9]* [1-9][0-9]* [1-9]" \
  "termo: suceso: informe para el técnico"
if mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -q 'en 4 procesadores (hilos)' && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q '^FRENADOS DEL PROCESADOR' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q '^RESULTADO'; then
  ok "INFORME.TXT para el técnico: el equipo, la carga en 4 procesadores, cada sensor, los frenados y el resultado"
else ko "INFORME.TXT: $(mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | head -n 12 | tr '\n' ' ')"; fi
# (TERMO) la potencia (potencia.c): QEMU no tiene RAPL ni los motivos del freno: lo dice y sigue
if grep -q 'termo: potencia: RAPL (606h): no lo tiene' $Y/t4.txt && grep -q 'termo: suceso: potencia: este procesador no dice sus vatios' $Y/t4.txt \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -q '^POTENCIA (lo que gasta el procesador, RAPL)' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q 'no dice sus vatios (RAPL, MSR 606h: no lo tiene)' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q '^POR QUÉ SE FRENA' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -qE 'dan siempre 0|no lo tiene: ni 19Ch'; then
  ok "(potencia) en QEMU, sin RAPL ni motivos del freno: «no lo tiene» en el puerto serie, en el .LOG y en INFORME.TXT (POTENCIA y POR QUÉ SE FRENA), y la prueba sigue"
else ko "(potencia) en QEMU: $(grep 'termo: potencia' $Y/t4.txt | head -n 3 | tr '\n' ' ') / $(mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -A3 '^POTENCIA' | tr '\n' ' ')"; fi
# 6b. (TERMO) 2 núcleos con 2 hilos cada uno (CPUID 0Bh), y la batería sin
# enchufar (tests/acpi/bateria-qemu.aml: 1000 mA a 11 V, 11 W): del 42 % al 36 %
# en unos 4 minutos, con la carga; en el informe, el consumo y la autonomía
mdel -i $Y/termo.img@@1M ::TERMO/INFORME.TXT > /dev/null 2>&1
local B="o /b 0x70 0x60"
TQ_ACPI="-acpitable file=$AQUI/../tests/acpi/bateria-qemu.aml" \
  TQ_HASTA=tq_informe TQ_TOPE=600 termo_qemu $Y/termo.img t12 390 "-smp 4,cores=2,threads=2 -cpu Haswell" "2:$B" "2:o /b 0x71 42" "3:o /b 0x70 0x61" "3:o /b 0x71 2" \
  "44:sendkey 2" "46:sendkey c" "47:espera termo: carga en marcha" "105:$B" "105:o /b 0x71 40" "170:$B" "170:o /b 0x71 38" "232:$B" "232:o /b 0x71 36" "262:$C" "262:o /b 0x71 91" "263:espera termo: fin de la carga a los" "274:$C" "274:o /b 0x71 50"
mira "-smp 4 con 2 núcleos de 2 hilos (CPUID 0Bh): lo dice bien; y la batería sin enchufar: lo que gasta (ACPI _BST)" \
  "termo: topología: CPUID 0Bh sí, 1 bits de hilo en el APIC" "termo: suceso: la carga, en 4 procesadores (este y 3 más: 2 núcleos, 2 hilos por núcleo)" \
  "termo: suceso: batería: SIN enchufar" "termo: suceso: batería: gasta unos 11,0 W (ACPI, _BST)" "termo: suceso: informe para el técnico"
if mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -q 'Consumo sin enchufar: unos 11,0 W' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q 'Medido aquí: del 42 % al 36 % en [3-9] min' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q 'con la batería llena, unas [0-9]* h [0-9]* min' \
   && mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT | grep -q 'prueba de esfuerzo, que gasta mucho más'; then
  ok "INFORME.TXT: el consumo (11,0 W), lo que ha bajado la batería y la autonomía que sale, con la nota de la prueba de esfuerzo"
else ko "INFORME.TXT, la batería: $(mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -A5 '^Batería' | tr '\n' ' ')"; fi
if [ -w /dev/kvm ]; then
  termo_qemu $Y/termo.img t5 120 "-enable-kvm -cpu host -smp 4" "48:sendkey 1" "50:sendkey c" "51:espera termo: carga en marcha" "78:$C" "78:o /b 0x71 91"
  mira "-smp 4 con KVM: lo mismo (los 3, a cargar y luego, dormidos)" "termo: suceso: la carga, en 4 procesadores (este y 3 más" \
    "termo: los demás procesadores, al parar: 3, vueltas de carga: [1-9][0-9]* [1-9][0-9]* [1-9]"
fi
termo_parones
termo_ram
TQ_HASTA=tq_informe TQ_TOPE=300 termo_qemu $Y/termo.img t6 70 "-cpu Haswell" "44:sendkey 1" "46:sendkey c" "47:espera termo: carga en marcha" "56:$C" "56:o /b 0x71 91"
mira "con un solo procesador: lo dice y carga solo este" "termo: suceso: la carga, en este procesador solo: los demás no (ningún otro procesador ha contestado"
mira "(NVIDIA) sin gráficas NVIDIA (QEMU): lo dice, sin colgarse" "termo: suceso: gráficas NVIDIA: no hay gráficas NVIDIA (ninguna en el PCI"
if mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -q 'No hay gráficas NVIDIA en el PCI'; then ok "(NVIDIA) INFORME.TXT: «GRÁFICAS (NVIDIA)» dice «No hay gráficas NVIDIA en el PCI»"
else ko "(NVIDIA) INFORME.TXT sin «No hay gráficas NVIDIA»: $(mtype -i $Y/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -A3 'GRÁFICAS' | tr '\n' ' ')"; fi
# 8. (TERMO) «Rendimiento» (la tecla R): las medidas, en RENDIMIE.TXT; y Esc la para
local cpum="-smp 2 -cpu Haswell"
[ -w /dev/kvm ] && cpum="-enable-kvm -cpu host -smp 2"
termo_qemu $Y/termo.img t9 170 "$cpum" "46:sendkey ret" "48:sendkey r"
mira "«Rendimiento»: un núcleo (SHA-256, criba, matrices), todos los procesadores, la memoria, la memoria USB y pintar; en RENDIMIE.TXT" \
  "termo: suceso: EMPIEZA la medida del rendimiento" "termo: rendimiento: 3/7 Todos los procesadores" "termo: rendimiento: 5/7 El disco" "termo: rendimiento: Hecho: SHA-256 [0-9]*,[0-9] MB/s"
if mtype -i $Y/termo.img@@1M ::TERMO/RENDIMIE.TXT 2> /dev/null | grep -q '^MEDIDA;' && mtype -i $Y/termo.img@@1M ::TERMO/RENDIMIE.TXT | grep -q 'Todos los procesadores (2): [0-9]*,[0-9] vueltas/s, [0-9]*,[0-9] veces' \
   && mtype -i $Y/termo.img@@1M ::TERMO/RENDIMIE.TXT | grep -q 'sin aceleración: mide la CPU pintando' && ! mdir -i $Y/termo.img@@1M ::TERMO/RENDIM.DAT > /dev/null 2>&1; then
  ok "RENDIMIE.TXT: la línea para la tabla, los dos procesadores, «sin aceleración» y el archivo de prueba de la memoria USB, borrado"
else ko "RENDIMIE.TXT: $(mtype -i $Y/termo.img@@1M ::TERMO/RENDIMIE.TXT 2> /dev/null | head -n 6 | tr '\n' ' ')"; fi
termo_qemu $Y/termo.img t10 75 "$cpum" "46:sendkey ret" "48:sendkey r" "56:sendkey esc"
mira "«Rendimiento» se para con Esc" "termo: rendimiento: Medida cancelada (Esc)"
# 8b. (TERMO 1.1.1) varias pruebas en el mismo arranque: la pantalla y el informe
termo_varias
# 8c. (TERMO 1.2) la carga fuerte (SSE2) y su parada de seguridad
termo_fuerte
# 8d. (TERMO 1.2) la alimentación con todas las lecturas, y Calentar que espera a ACPI
termo_alimentacion
# 8e. (TERMO 1.2.1) el ritmo de la carga, con KVM y -smp 4 (la fuerte y la ligera)
termo_ritmo
# 9. (TERMO) guardar de verdad (los Intel nuevos que no guardaban nada):
# (a) sin la carpeta TERMO (borrada entera antes de arrancar) y la máquina
# matada a mitad de la carga: el .LOG y el .CSV quedan, hasta ese momento, y
# la FAT, sana; (b) la memoria de solo lectura: lo dice en grande, con lo que
# ha encontrado el sistema al arrancar, y no toca el disco C:
termo_guardar
# 7. (UEFI) la misma memoria por UEFI (OVMF, q35): el Termómetro, las zonas de
# la SSDT de prueba (ACPI.BIN con la RSDP que le pasa el núcleo) y la carga
termo_uefi
# 4. «Enviar a Carlos»
termo_enviar
# 5. «Terminal»
termo_terminal
# 10. (DISCOS) tres discos de dentro (IDE, SATA y NVMe): salud, lectura, sin escribir
termo_discos
[ -n "${CAPTURAS_A:-}" ] && { mkdir -p "$CAPTURAS_A"; cp $Y/ssh/*.ppm $Y/envio/*.ppm "$CAPTURAS_A"/ 2> /dev/null; }
}

# (TERMO 1.1.1) 8b. Varias pruebas en el mismo arranque (Carlos, 25/11/2026,
# ASUS GL553VD: «al comenzar otra se queda el resultado de la primera en
# pantalla»; y el INFORME.TXT de las dos de Calentar, mezclado).
# (a) Calentar (Esc y Esc: el resultado ya) y luego Rendimiento: en pantalla
# (capturas, con la letra del sistema; la ventana empieza unos puntos más
# allá: los rectángulos, con holgura), el cuadro de la primera con la lista;
# mientras mide, «EN MARCHA» y sin el cuadro de antes; al acabar, el
# resultado de Rendimiento y la lista con las dos (también por el puerto
# serie); INFORME.TXT con las dos en orden, cada una con su sección, y el
# RESULTADO con una línea por prueba; el .LOG con sus líneas PRUEBA.
# (b) Con la batería de mentira: Calentar con la batería, enchufar (CMOS 61h)
# y Calentar enchufado: cada una con su alimentación, sin frases de la otra,
# y la tabla que las compara
tq_dos_hecho() { grep -a 'termo: ' $1 | awk '/termo: prueba 2: acaba/ { d = NR } /informe para el t/ { i = NR } END { exit !(d && i > d) }'; }
td_cap() { python3 -I $AQUI/nucleo32/mira_captura.py "$@" > $Y/cap.txt 2>&1; }
termo_varias() {
  local cpu="-smp 2 -cpu Haswell" I=$Y/varias.txt f L a b
  [ -w /dev/kvm ] && cpu="-enable-kvm -cpu host -smp 2"
  cp $Y/termo.img $Y/v.img
  for f in $(mdir -b -i $Y/v.img@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT|EST)$'); do mdel -i $Y/v.img@@1M "$f" > /dev/null 2>&1; done
  rm -f $Y/v1.ppm $Y/v2.ppm $Y/v3.ppm
  TQ_HASTA=tq_dos_hecho TQ_TOPE=420 TQ_DESPUES="screendump $Y/v3.ppm" \
    termo_qemu $Y/v.img tv1 120 "$cpu" "44:sendkey ret" "46:sendkey c" "47:espera termo: carga en marcha" "62:sendkey esc" "63:espera termo: prueba 1: acaba" "66:sendkey esc" "72:screendump $Y/v1.ppm" "76:sendkey r" "84:screendump $Y/v2.ppm"
  mira "(1.1.1) dos pruebas seguidas: cada una con su ficha (empieza y acaba) y, al acabar Rendimiento, el cuadro con su resultado y la lista con las dos" \
    "termo: prueba 1: empieza «Calentar (10 min)»" "termo: prueba 1: acaba «Calentar (10 min)»: .*parada a mano (Esc)" "termo: prueba 2: empieza «Rendimiento»" \
    "termo: prueba 2: acaba «Rendimiento»: SHA-256" \
    "termo: pantalla: cuadro «Resultado: Rendimiento (prueba 2, [0-9:]* a [0-9:]*)»; lista: 1\. [0-9:]* Calentar (10 min): .* | >2\. [0-9:]* Rendimiento: SHA-256"
  if [ -s $Y/v1.ppm ] && td_cap $Y/v1.ppm negrita 40 80 80 2000 "Pruebas de este arranque (1):" negrita 40 80 80 2000 "> 1." negrita 0 80 1000 2000 "Calentar (10 min): BIEN"; then
    ok "(1.1.1) en pantalla, acabada Calentar: su resultado y la lista de las pruebas (1), la suya marcada"
  else ko "(1.1.1) la pantalla, acabada Calentar (v1.ppm): $(head -c 300 $Y/cap.txt 2> /dev/null)"; fi
  if [ -s $Y/v2.ppm ] && td_cap $Y/v2.ppm negrita 10 300 40 2000 "EN MARCHA, prueba 2: Rendimiento:" notexto 40 80 80 1000 "Pruebas de este" notexto 200 80 240 1000 "Calentar (10 min):"; then
    ok "(1.1.1) en pantalla, con Rendimiento en marcha: «EN MARCHA, prueba 2» y el resultado de Calentar ya no está"
  else ko "(1.1.1) la pantalla con Rendimiento en marcha (v2.ppm): $(head -c 300 $Y/cap.txt 2> /dev/null)"; fi
  if [ -s $Y/v3.ppm ] && td_cap $Y/v3.ppm negrita 40 80 80 2000 "Pruebas de este arranque (2):" texto 40 80 80 2000 "  1. " negrita 40 80 80 2000 "> 2." negrita 0 80 1000 2000 "Rendimiento: SHA-256" texto 0 80 1000 2000 "Calentar (10 min): BIEN"; then
    ok "(1.1.1) en pantalla, acabado Rendimiento: su resultado (no el de Calentar) y la lista con las dos (la de Rendimiento, marcada)"
  else ko "(1.1.1) la pantalla, acabado Rendimiento (v3.ppm): $(head -c 300 $Y/cap.txt 2> /dev/null)"; fi
  mtype -i $Y/v.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' > $I
  a=$(grep -n '^PRUEBA 1 DE ESTE ARRANQUE: Calentar (10 min), de ' $I | head -n 1 | cut -d: -f1)
  b=$(grep -n '^PRUEBA 2 DE ESTE ARRANQUE: Rendimiento, de ' $I | head -n 1 | cut -d: -f1)
  if grep -q '^PRUEBAS DE ESTE ARRANQUE' $I && grep -q '^  1\. [0-9:]* a [0-9:]*  Calentar (10 min)$' $I && grep -q '^  2\. [0-9:]* a [0-9:]*  Rendimiento$' $I \
     && [ -n "$a" ] && [ -n "$b" ] && [ "$a" -lt "$b" ] && sed -n "${a},${b}p" $I | grep -q '^FRENADOS DEL PROCESADOR' && sed -n "${a},${b}p" $I | grep -q '^Resultado de esta prueba:' \
     && sed -n "${b},\$p" $I | grep -q '^MEDIDA;' && grep -q '^1\. [0-9:]* Calentar (10 min): .*parada a mano' $I && grep -q '^2\. [0-9:]* Rendimiento: SHA-256' $I \
     && ! grep -q '^38s' $I && grep -q '^Núcleo 0 del procesador  \|^Zona ACPI \\_TZ_.TZ01  ' $I; then
    ok "(1.1.1) INFORME.TXT: las dos, en orden, cada una con su sección (Calentar con sus frenos y su resultado; Rendimiento con RENDIMIE.TXT), y el RESULTADO con una línea por prueba; la tabla de sensores, en columnas"
  else ko "(1.1.1) INFORME.TXT con las dos pruebas: $(grep -n '^PRUEBA\|^  [0-9]\.\|^[0-9]\. ' $I | head -n 8 | tr '\n' ' ')"; fi
  L=$(mdir -b -i $Y/v.img@@1M ::TERMO 2> /dev/null | tr -d ' ' | grep '[0-9]\{8\}\.LOG$')
  if mtype -i $Y/v.img@@1M $L 2> /dev/null | grep -q ' PRUEBA ===== PRUEBA 1 de este arranque: Calentar (10 min), empieza a las ' \
     && mtype -i $Y/v.img@@1M $L | grep -q ' PRUEBA ===== PRUEBA 2: Rendimiento, acaba a las '; then
    ok "(1.1.1) el .LOG del arranque: cada prueba empieza y acaba con su línea PRUEBA"
  else ko "(1.1.1) el .LOG sin las líneas PRUEBA: $(mtype -i $Y/v.img@@1M $L 2> /dev/null | grep ' PRUEBA ' | head -n 3 | tr '\n' ' ')"; fi
  # (b) con la batería: sin enchufar y luego enchufado
  local B="o /b 0x70 0x60" E="o /b 0x70 0x61"
  cp $Y/termo.img $Y/v.img
  for f in $(mdir -b -i $Y/v.img@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT|EST)$'); do mdel -i $Y/v.img@@1M "$f" > /dev/null 2>&1; done
  TQ_HASTA=tq_dos_hecho TQ_TOPE=420 TQ_ACPI="-acpitable file=$AQUI/../tests/acpi/bateria-qemu.aml" \
    termo_qemu $Y/v.img tv2 150 "$cpu" "2:$B" "2:o /b 0x71 60" "3:$E" "3:o /b 0x71 2" \
    "44:espera termo: suceso: bater.a: SIN enchufar" "44:sendkey ret" "46:sendkey c" "47:espera termo: carga en marcha" "70:sendkey esc" "71:espera termo: prueba 1: acaba" "74:sendkey esc" "78:$E" "78:o /b 0x71 3" \
    "79:espera termo: suceso: bater.a: enchufado a la corriente" "96:sendkey c" "97:espera termo: prueba 2: empieza" "120:sendkey esc" "121:espera termo: prueba 2: acaba" "124:sendkey esc"
  mira "(1.1.1) con la batería: Calentar con batería y, enchufado después, Calentar enchufado (cada una con su nombre)" \
    "termo: prueba 1: empieza «Calentar con batería (10 min)»" "termo: prueba 2: empieza «Calentar enchufado (10 min)»" "termo: prueba 2: acaba «Calentar enchufado (10 min)»"
  mtype -i $Y/v.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' > $I
  a=$(grep -n '^PRUEBA 1 DE ESTE ARRANQUE: ' $I | head -n 1 | cut -d: -f1)
  b=$(grep -n '^PRUEBA 2 DE ESTE ARRANQUE: ' $I | head -n 1 | cut -d: -f1)
  f=
  [ -n "$a" ] && [ -n "$b" ] && [ "$a" -lt "$b" ] || f="$f sin las dos secciones;"
  if [ -z "$f" ]; then
    sed -n "${a},$((b - 1))p" $I > $Y/varias1.txt
    sed -n "${b},\$p" $I | sed '/^COMPARACIÓN DE LAS PRUEBAS/,$d' > $Y/varias2.txt
    grep -q '^Alimentación: con la batería (sin enchufar)' $Y/varias1.txt || f="$f la 1 no dice «con la batería»;"
    grep -q 'Con el cargador puesto' $Y/varias1.txt && f="$f la 1 (con la batería) habla del cargador;"
    grep -q '^La batería en esta prueba: del [0-9]* % al [0-9]* %; sin enchufar, en la carga daba hasta 11,0 W' $Y/varias1.txt || f="$f la 1 sin lo que daba la batería;"
    grep -q '^Alimentación: enchufado a la corriente' $Y/varias2.txt || f="$f la 2 no dice «enchufado»;"
    grep -q 'daba hasta' $Y/varias2.txt && f="$f la 2 (enchufada) con los vatios de la batería;"
    grep -q '^COMPARACIÓN DE LAS PRUEBAS DE ESFUERZO DE ESTE ARRANQUE' $I || f="$f sin la COMPARACIÓN;"
    grep -q '^  1    [0-9:]*  con batería .* 11,0 W' $I || f="$f la fila 1 (con batería, 11,0 W);"
    grep -q '^  2    [0-9:]*  enchufado ' $I || f="$f la fila 2 (enchufado);"
    grep -q '^  Enchufado (prueba 2) frente a con la batería (prueba 1): máxima ' $I || f="$f sin la frase que las compara;"
  fi
  if [ -z "$f" ]; then ok "(1.1.1) INFORME.TXT: cada Calentar con su alimentación y lo suyo (ni el cargador en la de batería ni la batería en la enchufada) y la tabla que compara enchufado y con batería"
  else ko "(1.1.1) INFORME.TXT, enchufado y con batería:$f"; grep -n '^PRUEBA\|^Alimentación\|^COMPARACIÓN\|^  [12]    \|^La batería en esta' $I | head -n 10 | sed 's/^/        /'; fi
}

# (TERMO) 4. «Enviar a Carlos»: sin red y con red (HTTPS de prueba)
termo_enviar() {
  local E=$Y/envio PPH PT PID_PHP PID_TLS TG cpu="-cpu Haswell"
  if ! command -v php > /dev/null || ! command -v openssl > /dev/null; then echo "  (sin php u openssl: sin «Enviar a Carlos» en QEMU)"; return; fi
  [ -w /dev/kvm ] && cpu="-enable-kvm -cpu host"
  rm -rf $E; mkdir -p $E/www/termo $E/datos/registro
  cp $AQUI/../tools/termo-subida/subir.php $E/www/termo/
  PPH=$(python3 -I -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
  python3 -I $AQUI/nucleo32/termo/pruebas/tls_delante.py $E/tls $PPH > $E/tls.err 2>&1 &
  PID_TLS=$!
  for _ in $(seq 50); do [ -s $E/tls/puerto ] && break; sleep 0.2; done
  PT=$(cat $E/tls/puerto 2> /dev/null)
  if [ -z "$PT" ] || ! TERMO=1 USB_MB=32 TERMO_PARA=$E/para.txt TERMO_SERVIDORES="https://10.0.2.2:$PT/termo/subir.php" TERMO_EQUIPO=Portatil-gamer \
       bash $AQUI/nucleo32/usb.sh $E/termo.img > $E/usb.txt 2>&1; then
    ko "«Enviar a Carlos»: no se puede preparar (el HTTPS de prueba o la memoria): $(tail -n 1 $E/usb.txt $E/tls.err 2> /dev/null | tr '\n' ' ')"
    kill $PID_TLS 2> /dev/null; return
  fi
  mmd -i $E/termo.img@@1M ::RAICES 2> /dev/null; mcopy -i $E/termo.img@@1M $E/tls/RAIZ.CER ::RAICES/PRUEBA.CER
  TG=$(sed -n 's/^testigo=//p' $E/para.txt)
  echo "$(sed -n 's/^sha256=//p' $E/para.txt) Portatil-gamer memoria de prueba" > $E/testigos.txt
  TERMO_TESTIGOS=$E/testigos.txt TERMO_DATOS=$E/datos php -d upload_max_filesize=8M -d post_max_size=16M -S 127.0.0.1:$PPH -t $E/www > $E/php.log 2>&1 &
  PID_PHP=$!
  # sin red: lo dice (y cómo conectar el Wi-Fi)
  cp $E/termo.img $E/sin.img
  TQ_RED="-nic none" termo_qemu $E/sin.img e1 60 "$cpu" "45:sendkey e" "50:screendump $E/e1.ppm"
  mira "«Enviar a Carlos» sin red (la tecla E): «NO ENVIADO: sin red», qué hacer y dónde siguen los archivos; en el .LOG" \
    "termo: suceso: Enviar a Carlos: NO ENVIADO: sin red (no hay cable ni Wi-Fi conectado, o todavía no hay dirección IP). Enchufe el cable de red, conecte el Wi-Fi o el móvil por USB (enchúfelo y active el Anclaje de USB: en Android, Ajustes . Conexión y compartir . Anclaje de USB) y pulse E otra vez; o súbalo al FTP: los archivos siguen en X:.TERMO"
  if [ -s $E/e1.ppm ] && td_cap $E/e1.ppm texto 40 0 120 2000 "NO ENVIADO: sin red"; then ok "(1.2) sin red, en pantalla: el cartel con «NO ENVIADO: sin red» en letras"
  else ko "(1.2) el cartel sin red (e1.ppm): $(head -c 300 $Y/cap.txt 2> /dev/null)"; fi
  if mtype -i $E/sin.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' | grep -q '^Enviado a Carlos: NO, a las [0-9:]*: NO ENVIADO: sin red'; then ok "(1.2) INFORME.TXT: «Enviado a Carlos: NO, ...: NO ENVIADO: sin red»"
  else ko "(1.2) INFORME.TXT sin «Enviado a Carlos: NO»: $(mtype -i $E/sin.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -a 'Enviado' | head -n 2)"; fi
  # con red: por HTTPS (el primer servidor, uno que no contesta: se pasa al otro enseguida)
  local PC
  PC=$(python3 -I -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
  mtype -i $E/termo.img@@1M ::TERMO/ENVIO.INI | tr -d '\r' | sed "s|^servidor=.*|servidor=https://10.0.2.2:$PC/termo/subir.php\nservidor=https://10.0.2.2:$PT/termo/subir.php|" | sed 's/$/\r/' > $E/ENVIO.INI
  mcopy -o -i $E/termo.img@@1M $E/ENVIO.INI ::TERMO/ENVIO.INI
  TQ_RED="-nic user,model=e1000" termo_qemu $E/termo.img e2 130 "$cpu" "50:sendkey e" "120:screendump $E/e2.ppm"
  mira "«Enviar a Carlos» con red (cable): el primer servidor no contesta y se pasa al otro sin reintentos; TERMO.BIN /ENVIAR sube por HTTPS cada archivo (archivo N de M) y acaba con «ENVIADO»" \
    "termo: suceso: Enviar a Carlos: se manda X:.TERMO" "termo: envío: Enviando... (archivo 1 de [0-9]*: .*, a 10.0.2.2)" \
    "termo: envío: resultado: ENVIADO: [0-9]* archivos a 10.0.2.2 (lote [0-9-]*[0-9A-F]*)" "termo: suceso: Enviar a Carlos: ENVIADO: "
  if [ "$(grep -c "otra vez" $S)" -le 1 ]; then ok "(1.2) el servidor que no contesta no se reintenta: $(grep -c 'termo: envío: Enviando... (archivo 1 de' $S) intentos con el primer archivo"
  else ko "(1.2) reintentos con el servidor que no contesta: $(grep 'termo: envío: Enviando' $S | head -n 6 | tr '\n' ' ')"; fi
  if [ -s $E/e2.ppm ] && td_cap $E/e2.ppm texto 40 0 120 2000 "ENVIADO: "; then ok "(1.2) en pantalla: el cartel con «ENVIADO: N archivos a ...»"
  else ko "(1.2) el cartel enviado (e2.ppm): $(head -c 300 $Y/cap.txt 2> /dev/null)"; fi
  if mtype -i $E/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' | grep -q '^Enviado a Carlos: sí, a las [0-9:]*: ENVIADO: [0-9]* archivos a 10.0.2.2'; then ok "(1.2) INFORME.TXT: «Enviado a Carlos: sí, ...»"
  else ko "(1.2) INFORME.TXT sin «Enviado a Carlos: sí»: $(mtype -i $E/termo.img@@1M ::TERMO/INFORME.TXT 2> /dev/null | grep -a 'Enviado' | head -n 2)"; fi
  local D
  D=$(ls -d $E/datos/entrantes/Portatil-gamer/20* 2> /dev/null | head -n 1)
  if [ -n "$D" ] && ls $D | grep -q 'CSV$' && ls $D | grep -q 'LOG$' && [ -s $D/ARRANQUE.TXT ] && ! ls $D | grep -qi 'INI\|EST\|HEC' \
     && grep -q 'conexión TLS: TLSv1.2' $E/tls/tls.txt && grep -q ' Portatil-gamer .*CSV OK' $E/datos/registro/subidas.log; then
    ok "en el servidor de prueba, por TLS 1.2 y con el testigo de la memoria: el .CSV, el .LOG y el ARRANQUE.TXT en entrantes/Portatil-gamer/$(basename $D)/ (ni ENVIO.INI ni lo demás)"
  else ko "lo que llega al servidor de prueba: $(ls $D 2> /dev/null | tr '\n' ' ') $(tail -n 2 $E/tls/tls.txt 2> /dev/null | tr '\n' ' ')"; fi
  # (1.2) el servidor dice que no: el testigo desconocido (403) y el tope del día (429)
  cp $E/termo.img $E/t403.img
  mtype -i $E/t403.img@@1M ::TERMO/ENVIO.INI | tr -d '\r' | sed 's/^testigo=.*/testigo=00000000000000000000000000000000000000000000000000000000000000aa/' | sed 's/$/\r/' > $E/ENVIO403.INI
  mcopy -o -i $E/t403.img@@1M $E/ENVIO403.INI ::TERMO/ENVIO.INI
  mdel -i $E/t403.img@@1M ::TERMO/ENVIO.HEC > /dev/null 2>&1
  TQ_RED="-nic user,model=e1000" termo_qemu $E/t403.img e3 110 "$cpu" "50:sendkey e"
  mira "(1.2) «Enviar a Carlos» con un testigo que el servidor no conoce (403): «NO ENVIADO: el servidor no reconoce esta memoria», qué hacer y el FTP" \
    "termo: envío: resultado: NO ENVIADO: el servidor no reconoce esta memoria (.el servidor dice: testigo desconocido o revocado.: el testigo es desconocido o se ha revocado). Avise a Carlos para que lo dé de alta. Si no hay manera, súbalo al FTP: los archivos siguen en X:.TERMO."
  cp $E/termo.img $E/t429.img
  mdel -i $E/t429.img@@1M ::TERMO/ENVIO.HEC > /dev/null 2>&1
  mkdir -p $E/datos/cuotas
  echo "0 400" > $E/datos/cuotas/$(sed -n 's/^sha256=//p' $E/para.txt | cut -c1-16)-$(date -u +%Y%m%d)
  TQ_RED="-nic user,model=e1000" termo_qemu $E/t429.img e4 110 "$cpu" "50:sendkey e"
  mira "(1.2) «Enviar a Carlos» con el tope del día gastado (429): «NO ENVIADO: ... por hoy ya se ha mandado bastante», y no sigue con los demás archivos" \
    "termo: envío: resultado: NO ENVIADO: el servidor dice que por hoy ya se ha mandado bastante (64 MB o 400 archivos). Pulse E mañana."
  if [ "$(grep -c 'termo: envío: Enviando... (archivo' $S)" -le 2 ]; then ok "(1.2) con el 429, un solo archivo intentado: $(grep -c 'termo: envío: Enviando... (archivo' $S)"
  else ko "(1.2) con el 429 sigue intentando: $(grep -c 'termo: envío: Enviando... (archivo' $S) veces"; fi
  # (1.2.1) una cadena como la de Let's Encrypt de hoy para hispados.es
  # (ECDSA: la hoja <- YE1 <- Root YE cruzada por X2 <- X2 cruzada por X1),
  # con Root YE de ancla: el ASUS GL553VD dijo «el certificado del servidor no
  # vale» (26/11/2026). Y si fallan los dos servidores, el motivo de CADA uno
  # (antes, solo el del último), sin «no vale (... no vale (...))»
  local PID_LE PL
  TLS_CADENA=le python3 -I $AQUI/nucleo32/termo/pruebas/tls_delante.py $E/tle $PPH > $E/tle.err 2>&1 &
  PID_LE=$!
  for _ in $(seq 100); do [ -s $E/tle/puerto ] && break; sleep 0.2; done
  PL=$(cat $E/tle/puerto 2> /dev/null)
  if [ -n "$PL" ]; then
    rm -f $E/datos/cuotas/*   # (el tope del día de la prueba del 429, fuera)
    cp $E/termo.img $E/le.img
    mdel -i $E/le.img@@1M ::TERMO/ENVIO.HEC > /dev/null 2>&1
    mcopy -o -i $E/le.img@@1M $E/tle/RAIZ.CER ::RAICES/PRUEBA.CER
    mtype -i $E/le.img@@1M ::TERMO/ENVIO.INI | tr -d '\r' | grep -v '^servidor=' | sed "1i servidor=https://10.0.2.2:$PL/termo/subir.php" | sed 's/$/\r/' > $E/ENVIOLE.INI
    mcopy -o -i $E/le.img@@1M $E/ENVIOLE.INI ::TERMO/ENVIO.INI
    TQ_RED="-nic user,model=e1000" TQ_HASTA=tq_envio_acabado TQ_TOPE=420 termo_qemu $E/le.img e5 110 "$cpu" "50:sendkey e"
    mira "(1.2.1) «Enviar a Carlos» con una cadena como la de Let's Encrypt de hoy (ECDSA P-256 <- YE1 P-384 <- Root YE cruzada <- X2 cruzada <- X1 RSA; el ancla, Root YE): la cadena se comprueba y ENVIADO" \
      "tls: 10.0.2.2: TLS 1.2, ECDHE-ECDSA, .*la cadena comprobada" "termo: envío: resultado: ENVIADO: [0-9]* archivos a 10.0.2.2"
    if grep -q 'conexión TLS: TLSv1.2' $E/tle/tls.txt; then ok "(1.2.1) el HTTPS de prueba con la cadena de LE: $(grep -c 'conexión TLS' $E/tle/tls.txt) conexiones TLS 1.2"
    else ko "(1.2.1) el HTTPS con la cadena de LE: $(tail -n 2 $E/tle/tls.txt 2> /dev/null | tr '\n' ' ')"; fi
    # los dos mal: el primero con un certificado de una raíz que no se conoce
    # (la de LE sin su ancla), el segundo que rechaza la conexión
    cp $E/termo.img $E/dos.img
    mdel -i $E/dos.img@@1M ::TERMO/ENVIO.HEC > /dev/null 2>&1
    mtype -i $E/dos.img@@1M ::TERMO/ENVIO.INI | tr -d '\r' | grep -v '^servidor=' | sed "1i servidor=https://10.0.2.2:$PL/termo/subir.php\nservidor=https://10.0.2.2:$PC/termo/subir.php" | sed 's/$/\r/' > $E/ENVIODOS.INI
    mcopy -o -i $E/dos.img@@1M $E/ENVIODOS.INI ::TERMO/ENVIO.INI
    TQ_RED="-nic user,model=e1000" TQ_HASTA=tq_envio_acabado TQ_TOPE=420 termo_qemu $E/dos.img e6 110 "$cpu" "50:sendkey e"
    mira "(1.2.1) los dos servidores mal: el motivo de cada uno (el certificado de una raíz desconocida en el primero; el segundo rechaza la conexión), no solo el del último" \
      "termo: envío: resultado: NO ENVIADO: .*en 10.0.2.2: el certificado del servidor no vale (el certificado de 10.0.2.2 no lo firma ninguna autoridad conocida); en 10.0.2.2: el servidor rechaza la conexión"
    if grep -a -q 'no vale (el certificado del servidor no vale' $S; then ko "(1.2.1) el motivo, repetido: $(grep -a 'resultado: NO ENVIADO' $S | head -n 1)"
    else ok "(1.2.1) el motivo, sin repetir «el certificado del servidor no vale (... no vale (...))»"; fi
  else ko "(1.2.1) el HTTPS de prueba con la cadena de LE no arranca: $(tail -n 2 $E/tle.err | tr '\n' ' ')"; fi
  kill $PID_PHP $PID_TLS $PID_LE 2> /dev/null; wait $PID_PHP $PID_TLS $PID_LE 2> /dev/null
}
tq_envio_acabado() { LC_ALL=C grep -a -q 'termo: env[^:]*: resultado: ' $1; }   # (el .sal, en CP437)

# (TERMO 1.2) 8c. La carga fuerte (SSE2): con «cargafuerte» en la línea del
# cargador empieza en fuerte; F la cambia (ligera y otra vez fuerte); con 4
# procesadores (KVM si lo hay), la tarea hija y los otros 3 hacen la fuerte
# (los registros XMM de la hija, bien: el núcleo los guarda al cambiar de
# tarea), y la parada de seguridad salta igual (la zona de ACPI a 91 °C de
# 100: la misma comprobación que la de las gráficas). QEMU no da RAPL: se
# mide lo que corre (las vueltas) y el INFORME dice «FUERTE»
termo_fuerte() {
  local R=$Y/fuerte.img cpu="-smp 4,cores=4,threads=1 -cpu Haswell" I=$Y/fuerte.txt v n seg mfl
  [ -w /dev/kvm ] && cpu="-enable-kvm -cpu host -smp 4"
  termo_ram_img $R "cargafuerte"
  for f in $(mdir -b -i $R@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT|EST)$'); do mdel -i $R@@1M "$f" > /dev/null 2>&1; done
  TQ_HASTA=tq_informe TQ_TOPE=420 termo_qemu $R tf1 150 "$cpu" "43:sendkey f" "44:sendkey f" "45:sendkey 1" "46:sendkey c" "47:espera termo: carga en marcha" "106:$C" "106:o /b 0x71 91" "107:espera termo: fin de la carga a los" "120:$C" "120:o /b 0x71 50"
  mira "(1.2) la carga fuerte: el núcleo enciende el SSE2; «cargafuerte» la pone por omisión; F la cambia; la hija y los otros 3 procesadores, con SSE2; la parada de seguridad a 91 °C, igual" \
    "termo: coma flotante del núcleo: FXSAVE, SSE y SSE2; la carga, por omisión: fuerte (SSE2)" "termo: suceso: la carga, ahora: ligera" "termo: suceso: la carga, ahora: fuerte" \
    "termo: prueba 1: empieza «Calentar fuerte" "termo: carga en marcha (fuerte, SSE2)" "termo: carga fuerte (SSE2): este (la tarea hija) y 3 de los 3 procesadores más" \
    "termo: suceso: EMPIEZA la prueba de esfuerzo: 300 s, carga fuerte (SSE2) en 4 procesadores" \
    "termo: fin de la carga a los [0-9]* s (PARADA DE SEGURIDAD); pico 91,0 °C" "termo: carga parada (fuerte: [0-9]* vueltas de [0-9]* multiplicaciones y sumas de dobles; los registros bien)" \
    "termo: los demás procesadores, al parar: 3, vueltas de carga: [1-9][0-9]* [1-9][0-9]* [1-9]" "termo: prueba 1: acaba «Calentar fuerte.*PARADA DE SEGURIDAD.*; carga fuerte (SSE2)"
  mtype -i $R@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' > $I
  if grep -q '^Carga usada: FUERTE, SSE2 .* en este y en 3 de los 3 procesadores más' $I && grep -q '^Motivo de la parada: Zona ACPI' $I && grep -q '^1\. [0-9:]* Calentar fuerte.*carga fuerte (SSE2)' $I; then
    ok "(1.2) INFORME.TXT: «Carga usada: FUERTE, SSE2» en los 4, el motivo de la parada y la línea del resultado con «carga fuerte (SSE2)»"
  else ko "(1.2) INFORME.TXT con la fuerte: $(grep -a '^Carga usada\|^Motivo\|^1\. ' $I | head -n 3 | tr '\n' ' ')"; fi
  # lo que corre (sin RAPL en QEMU): las vueltas de la hija y de los otros 3
  v=$(sed -n 's/.*carga parada (fuerte: \([0-9]*\) vueltas de \([0-9]*\) .*/\1 \2/p' $S | head -n 1)
  n=$(sed -n 's/.*los demás procesadores, al parar: 3, vueltas de carga: \([0-9 ]*\)$/\1/p' $S | head -n 1)
  seg=$(sed -n 's/.*fin de la carga a los \([0-9]*\) s .*/\1/p' $S | head -n 1)
  if [ -n "$v" ] && [ -n "$n" ] && [ -n "$seg" ] && [ "$seg" -gt 0 ]; then
    mfl=$(echo "$v $n $seg" | awk '{ h = $1 * $2; a = 0; for (i = 3; i < NF; i++) a += $i; a *= 40000 * 12 * 28; printf "%.0f MFLOPS la hija y %.0f MFLOPS los otros 3 (en %d s)", h / $NF / 1e6, a / $NF / 1e6, $NF }')
    ok "(1.2) la carga fuerte, en QEMU ($cpu, sin RAPL: no da vatios): $mfl"
    echo "termo-fuerte: $mfl" >> $Y/fuerte-cifras.txt
  else ko "(1.2) sin las vueltas de la carga fuerte: «$v» «$n» «$seg»"; fi
}
# (0.8.15) con LC_ALL=C y sin letras acentuadas: el .sal va en CP437 y, con
# un idioma UTF-8, ni «técnico» ni «[^:]» casan con sus octetos (la espera
# llegaba siempre al tope)
tq_informe() { LC_ALL=C grep -a -q 'termo: suceso: informe para el t' $1; }
# (0.8.15) el informe y, después, el cuadro del resultado (el resumen, con su «PELIGRO», va entre los dos)
tq_cuadro() { LC_ALL=C grep -a 'termo: ' $1 | LC_ALL=C awk '/informe para el t/ { i = NR } /termo: pantalla: cuadro .Resultado/ && i { c = NR } END { exit !(i && c > i) }'; }
tq_parada() { LC_ALL=C grep -a -q 'termo: fin de la carga a los' $1; }   # (0.8.15) la parada de seguridad

# (TERMO 1.2.1) 8e. El ritmo de la carga, con KVM y -smp 4 (el ASUS GL553VD,
# 26/11/2026: con la 1.2 el contador iba de 4 en 4 s y las líneas DATOS cada
# 2 a 6 s): con la fuerte y con la ligera, cada segundo llega (la pantalla y
# la parada de seguridad) en 1,5 s como mucho, cada lectura de 2 s en 3 s,
# la carga es de fondo y aun así hace sus vueltas; el INFORME.TXT lo dice.
# Margen por si el anfitrión va cargado: como mucho 2 segundos de más de
# 1,5 s y el peor de 2,5 s (lo de la 1.2 eran decenas, de 4 s); la segunda
# Esc acaba el enfriamiento (y sale el INFORME.TXT). La tercera,
# «lenta»: la fuerte con la memoria USB a 40 órdenes por segundo (25 ms cada
# una, como la del ASUS; throttling de QEMU): con la 1.2, segundos de hasta
# 6 s y líneas DATOS a 1 y 3 s; ahora, lo mismo que con la memoria rápida.
# (FAT-A-TROZOS, 24/12/2026) La «lenta» fallaba una de cada dos veces (un
# segundo de 3 a 3,4 s; tope 2,5) también con el anfitrión sin carga, y no en
# una memoria recién hecha: sí en la que traen los pasos de antes, usada. El
# núcleo recorría la FAT sector a sector (una orden cada uno, 25 ms, con el
# cerrojo de la FAT cogido) para contar los clusters libres (128 órdenes) y
# cada vez que ARRANQUE.TXT, que se escribe entero cuando crece el registro,
# empezaba en un hueco de abajo (46 órdenes: 1,15 s; si caía con la tanda del
# Termómetro, el segundo se iba a más de 3 s). Ahora la mira a trozos de 32
# sectores por orden (fat.cas, fat_a_trozos), y aquí se CUENTA, sin medir
# tiempos, con la traza de QEMU de las órdenes a la memoria: ninguna racha de
# más de 12 lecturas de un sector de la FAT seguidas (antes, de 38 a 128).
# TERMO_RITMO_C="lenta": solo esa (con TERMO_SOLO="ritmo ritmo ...", muchas).
termo_ritmo() {
  local R=$Y/ritmo.img I=$Y/ritmo.txt c l sn sp st pn pp pt ln lp lt fo tz=
  if [ ! -w /dev/kvm ]; then echo "  (sin KVM: sin el ritmo de la carga con -smp 4)"; return; fi
  if mtype -i $Y/termo.img@@1M ::boot/grub/grub.cfg | grep -q 'menuentry "Termometro con carga FUERTE.*' && mtype -i $Y/termo.img@@1M ::boot/grub/grub.cfg | grep -q 'escritorio .* termo cargafuerte'; then
    ok "(1.2.1) el menú de arranque de la memoria: «Termometro con carga FUERTE» (cargafuerte en la línea del cargador), por la BIOS y por UEFI"
  else ko "(1.2.1) sin «Termometro con carga FUERTE» en el menú de arranque"; fi
  qemu-system-x86_64 -trace help 2> /dev/null | grep -q '^usb_msd_cmd_submit$' && qemu-system-x86_64 -trace help 2> /dev/null | grep -q '^scsi_req_parsed_lba$' && tz=1
  for c in ${TERMO_RITMO_C:-fuerte ligera lenta}; do
    termo_ram_img $R "$([ $c != ligera ] && echo cargafuerte)"
    for f in $(mdir -b -i $R@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT|EST)$'); do mdel -i $R@@1M "$f" > /dev/null 2>&1; done
    TQ_TRAZA=$([ $c = lenta ] && echo $tz) TQ_USB_OPC=$([ $c = lenta ] && echo ",throttling.iops-total=40") TQ_HASTA=tq_informe TQ_TOPE=320 termo_qemu $R tr$c 125 "-enable-kvm -cpu host -smp 4" "44:sendkey 1" "46:sendkey c" "112:sendkey esc" "118:sendkey esc"
    l=$(grep -a 'termo: ritmo de la carga: ' $S | head -n 1)
    sn=$(echo "$l" | sed -n 's/.*segundos \([0-9]*\), el más lento \([0-9]*\) ms, \([0-9]*\) de más.*/\1 \2 \3/p')
    pn=$(echo "$l" | sed -n 's/.*pantalla \([0-9]*\), la más lenta \([0-9]*\) ms, \([0-9]*\) de más.*/\1 \2 \3/p')
    ln=$(echo "$l" | sed -n 's/.*lecturas \([0-9]*\), la más lenta \([0-9]*\) ms, \([0-9]*\) de más.*/\1 \2 \3/p')
    fo=$(echo "$l" | sed -n 's/.*de fondo \([0-9-]*\);.*/\1/p')
    read -r sn sp st <<< "$sn"; read -r pn pp pt <<< "$pn"; read -r ln lp lt <<< "$ln"
    if [ -n "$sn" ] && [ "$sn" -ge 55 ] && [ "$sp" -le 2500 ] && [ "$st" -le 2 ] && [ "$pn" -ge 55 ] && [ "$pp" -le 2500 ] && [ "$pt" -le 2 ] \
       && [ "$ln" -ge 27 ] && [ "$lp" -le 4000 ] && [ "$lt" -le 1 ] && [ "$fo" = 1 ]; then
      ok "(1.2.1) con la $c, KVM y -smp 4: cada segundo (la pantalla y la parada de seguridad) $sn veces, el más lento $sp ms ($st de más de 1,5 s); pintada $pn veces, la más lenta $pp ms; las lecturas de 2 s, $ln, la más lenta $lp ms; la carga, de fondo"
    else ko "(1.2.1) el ritmo con la $c: «$l»"; fi
    termo_dobles $R > /dev/null
    l=$(grep -a ' DATOS fase=carga' $Y/dobles.log | sed -n 's/.*seg=\([0-9]*\).*/\1/p' | awk 'NR > 1 { d = $1 - a; if (d > m) m = d } { a = $1; n++ } END { print n + 0, m + 0 }')
    if [ "${l%% *}" -ge 25 ] && [ "${l#* }" -le 3 ]; then ok "(1.2.1) con la $c, el .LOG: ${l%% *} líneas DATOS de la carga, la mayor distancia entre dos, ${l#* } s"
    else ko "(1.2.1) con la $c, las líneas DATOS de la carga (cuántas, la mayor distancia): $l"; fi
    if [ $c = lenta ]; then
      l=$(echo "$(grep -a 'termo: ritmo de la carga: ' $S | head -n 1)" | sed -n 's/.*escribir \([0-9]*\) tandas, \([0-9]*\) lentas, la peor \([0-9]*\) ms.*/\1 tandas, \2 lentas (de 0,5 s o más), la peor de \3 ms/p')
      if [ -n "$l" ]; then ok "(1.2.1) con la memoria lenta, lo de escribir en ella (una tanda por segundo; tras una lenta, espera): $l"
      else ko "(1.2.1) con la memoria lenta, sin lo de escribir: $(grep -a 'termo: ritmo de la carga' $S | head -n 1)"; fi
      # (FAT-A-TROZOS) las órdenes a la memoria, contadas: la FAT no se recorre sector a sector
      if [ -z "$tz" ]; then echo "  (este QEMU no da la traza de las órdenes a la memoria USB: sin contar las lecturas de la FAT)"
      else
        l=$(python3 -I $AQUI/nucleo32/termo/pruebas/traza_fat.py $Y/trlenta.traza $R 2> /dev/null)
        read -r sn sp st pn pp <<< "$l"
        if [ -n "$st" ] && [ "$sn" -ge 1000 ] && [ "$st" -le 12 ]; then
          ok "(FAT-A-TROZOS) con la memoria lenta, las órdenes que le llegan (la traza de QEMU, sin medir tiempos): $sn; de leer un sector de la FAT, $sp, y nunca más de $st seguidas (tope 12; sector a sector eran de 38 a 128: de 1 a 3,2 s con el cerrojo cogido)"
        else ko "(FAT-A-TROZOS) con la memoria lenta, la FAT se recorre sector a sector (órdenes, de leer un sector de la FAT, la racha más larga, de la raíz, de asentar): «$l»"; fi
      fi
    elif [ $c = fuerte ]; then
      mira "(1.2.1) con la fuerte: en pantalla, en grande, «Carga: FUERTE»; la hija, de fondo, y aun así hace la carga fuerte" \
        "termo: en pantalla: «Carga: FUERTE (pulse F para la ligera)»" "termo: carga: de fondo (solo corre cuando no hay otra tarea lista)" \
        "termo: carga parada (fuerte: [1-9][0-9]* vueltas de [0-9]* multiplicaciones y sumas de dobles; los registros bien)"
    else
      mira "(1.2.1) con la ligera: en pantalla, en grande, «Carga: LIGERA (pulse F para la fuerte)»; la hija, de fondo" \
        "termo: en pantalla: «Carga: LIGERA (pulse F para la fuerte)»" "termo: carga: de fondo (solo corre cuando no hay otra tarea lista)"
    fi
    mtype -i $R@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' > $I
    if grep -q '^Ritmo durante la carga: la pantalla, cada [01],[0-9]* s de media .*; la parada de seguridad (se mira cada segundo), cada [01],[0-9]* s .*la carga, de fondo' $I \
       && grep -q '^Lecturas de la potencia (RAPL) en la carga: sin RAPL' $I; then
      ok "(1.2.1) INFORME.TXT con la $c: «Ritmo durante la carga: ...» y lo de las lecturas de RAPL (QEMU no tiene RAPL)"
    else ko "(1.2.1) INFORME.TXT con la $c, el ritmo: $(grep -a '^Ritmo\|^Lecturas de la potencia' $I | head -n 2 | tr '\n' ' ')"; fi
  done
  # la red con la carga fuerte: el cable se «enchufa» (set_link) a mitad de
  # la carga y RED.BIN tiene la IP por DHCP antes de acabar (el ASUS, con la
  # 1.2: «pidiendo la IP» durante la carga)
  termo_ram_img $R cargafuerte
  TQ_RED="-netdev user,id=n0 -device e1000,netdev=n0,id=t0" termo_qemu $R trred 100 "-enable-kvm -cpu host -smp 4" "1:set_link t0 off" "44:sendkey 1" "46:sendkey c" "62:set_link t0 on" "96:sendkey esc"
  if awk '/termo: suceso: EMPIEZA la prueba de esfuerzo/ { e = NR } /red: DHCP: IP / { if (e) d = NR } /termo: fin de la carga/ { if (!f) f = NR } END { exit !(e && d && (!f || d < f)) }' $S; then
    ok "(1.2.1) con la carga fuerte (KVM, -smp 4), el cable enchufado a mitad: RED.BIN tiene la IP por DHCP antes de acabar la carga"
  else ko "(1.2.1) la red con la carga fuerte: $(grep -a 'red: enlace\|red: DHCP\|EMPIEZA la prueba\|fin de la carga' $S | head -n 5 | tr '\n' ' ')"; fi
}

# (TERMO 1.2) 8d. La alimentación (el ASUS GL553VD, 25/11/2026: «no se sabe si
# estaba enchufado» en la primera, porque ACPI aún no había leído la batería;
# y «enchufado (!)» en otra que fue casi toda sin enchufar). Con «acpitarde»
# (ACPI, sin mirar los primeros 15 s; C, 4 s después de abrirse: lo primero
# que se puede pulsar) Calentar espera a su primera lectura y
# lo dice; enchufado al empezar, se desenchufa a los ~20 s y la batería baja:
# la prueba es «con batería», con el cambio y cuánto de cada
termo_alimentacion() {
  local R=$Y/alim.img cpu="-cpu Haswell" I=$Y/alim.txt B="o /b 0x70 0x60" E="o /b 0x70 0x61"
  [ -w /dev/kvm ] && cpu="-enable-kvm -cpu host"
  termo_ram_img $R "acpitarde"
  for f in $(mdir -b -i $R@@1M ::TERMO 2> /dev/null | grep -E '\.(LOG|CSV|TXT|EST)$'); do mdel -i $R@@1M "$f" > /dev/null 2>&1; done
  # (0.8.12) hasta 480 s al informe, como la 8c (420): tras la parada de
  # seguridad, el enfriamiento y el informe; con el anfitrión ocupado, 360 no
  # llegaban (el VPS y el PC de Albinyana, 25/11)
  TQ_HASTA=tq_informe TQ_TOPE=480 TQ_ACPI="-acpitable file=$AQUI/../tests/acpi/bateria-qemu.aml" \
    termo_qemu $R ta1 200 "$cpu" "2:$B" "2:o /b 0x71 90" "3:$E" "3:o /b 0x71 3" \
    "20:sendkey 1" "20:sendkey c" "21:espera termo: carga en marcha" "52:$E" "52:o /b 0x71 2" "70:$B" "70:o /b 0x71 86" "100:$B" "100:o /b 0x71 82" "140:$C" "140:o /b 0x71 91" "141:espera termo: fin de la carga a los" "152:$C" "152:o /b 0x71 50"
  mira "(1.2) Calentar espera a la primera lectura de ACPI (y lo dice); la alimentación, con todas las lecturas: desenchufado a mitad, la prueba es «con batería»" \
    "termo: suceso: Calentar: se espera a la primera lectura de ACPI" "termo: suceso: Calentar: ya está la primera lectura de ACPI (a los [0-9]* s de pedirlo): se empieza" \
    "termo: prueba 1: empieza «Calentar enchufado (5 min)»" "termo: suceso: OJO: durante la prueba de esfuerzo se ha desenchufado el cargador" \
    "termo: suceso: la prueba 1, «Calentar enchufado (5 min)», ha sido en realidad «Calentar con batería (5 min)» ([0-9]* s enchufado, [0-9]* s con la batería)" \
    "termo: prueba 1: acaba «Calentar con batería (5 min)»"
  mtype -i $R@@1M ::TERMO/INFORME.TXT 2> /dev/null | tr -d '\r' > $I
  if grep -q '^Alimentación: con la batería (sin enchufar); OJO: se ha enchufado o desenchufado durante la prueba: [0-9]* s enchufado y [0-9]* min [0-9]* s con la batería' $I \
     && grep -q '^PRUEBA 1 DE ESTE ARRANQUE: Calentar con batería (5 min)' $I && ! grep -q 'no se sabe si estaba enchufado' $I; then
    ok "(1.2) INFORME.TXT: «Alimentación: con la batería», con el cambio y cuánto tiempo de cada; el nombre de la prueba, el de verdad"
  else ko "(1.2) INFORME.TXT, la alimentación: $(grep -a '^Alimentación\|^PRUEBA 1' $I | head -n 2 | tr '\n' ' ')"; fi
  if grep -a 'ACPI ._TZ_.TZ01' $I | grep -qv 'sin dato'; then ok "(1.2) la zona de ACPI tiene dato también en el reposo de la prueba (se ha esperado a ACPI)"
  else ko "(1.2) la zona de ACPI en el informe: $(grep -a 'TZ01' $I | head -n 2)"; fi
}

# (TERMO) 5. «Terminal»: SSH.BIN contra un sshd propio (puerto alto, solo 127.0.0.1, ForceCommand)
termo_terminal() {
  local H=$Y/ssh PS cpu="-cpu Haswell" R
  if ! [ -x /usr/sbin/sshd ]; then echo "  (sin sshd: sin «Terminal» en QEMU)"; return; fi
  [ -w /dev/kvm ] && cpu="-enable-kvm -cpu host"
  rm -rf $H; mkdir -p $H
  R=$H/resultado.txt
  PS=$(python3 -I -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
  ssh-keygen -q -t ed25519 -N '' -f $H/hk
  if ! TERMO=1 USB_MB=32 TERMO_PARA=$H/para.txt TERMO_SSH_EQUIPO=10.0.2.2 TERMO_SSH_PUERTO=$PS TERMO_SSH_USUARIO=root TERMO_SSH_CONOCIDO=$H/hk.pub TERMO_SSH_GRABAR=si TERMO_SSH_VENTANA=640x380 \
       bash $AQUI/nucleo32/usb.sh $H/termo.img > $H/usb.txt 2>&1; then
    ko "«Terminal»: no se puede hacer la memoria: $(tail -n 1 $H/usb.txt)"; return
  fi
  # la llave de la memoria, solo para la orden de la prueba (restrict, pty)
  echo "restrict,pty,command=\"$AQUI/nucleo32/termo/pruebas/sesion_ssh.sh $R $AQUI/nucleo32/ssh/pruebas\" $(sed -n 's/^llave=//p' $H/para.txt)" > $H/ak
  cat > $H/config <<EOF
Port $PS
ListenAddress 127.0.0.1
HostKey $H/hk
PidFile $H/sshd.pid
AuthorizedKeysFile $H/ak
StrictModes no
UsePAM no
PasswordAuthentication no
KbdInteractiveAuthentication no
PermitRootLogin forced-commands-only
AcceptEnv COLORTERM LANG
AllowTcpForwarding no
X11Forwarding no
PermitTunnel no
EOF
  /usr/sbin/sshd -f $H/config -E $H/sshd.log
  for _ in $(seq 30); do [ -s $H/sshd.pid ] && break; sleep 0.2; done
  cat > $H/guion.txt <<EOF
serie termo: en marcha 240
pausa 8
tecla t
serie ssh: (TERMO) ventana de 120
serie ssh: dentro, con la llave propia 120
archivo $R FASE colores 30
pausa 5
captura vt1
archivo $R FASE htop 30
pausa 4
captura vt2
archivo $R FASE vim 30
pausa 4
captura vt3
archivo $R FASE less 30
pausa 3
captura vt4
archivo $R FASE teclas 30
pausa 2
tecla up down esc ctrl-c shift-tab a ret
pausa 1
captura vt5
archivo $R teclas= 20
archivo $R FASE encoge 20
pausa 1
tecla alt-spc
pausa 1
tecla t ret
pausa 1
tecla right right right right right down down down ret
pausa 3
captura vt6
archivo $R FASE fin 30
pausa 3
EOF
  python3 -I $AQUI/nucleo32/termo/pruebas/conduce.py $H $H/guion.txt -- qemu-system-x86_64 $cpu -nic user,model=e1000 -m 512 -display none -no-reboot \
    -acpitable file=$Y/termo.aml -device qemu-xhci -drive file=$H/termo.img,format=raw,if=none,id=u -device usb-storage,drive=u,bootindex=1 > $H/conduce.err 2>&1
  mata_sshd $H/sshd.pid $H/config
  mcopy -n -i $H/termo.img@@1M ::TERMO/SSH/GRABA.BIN $H/graba.bin 2> /dev/null
  tr -d '\r' < $H/serie.txt | iconv -f CP437 -t UTF-8 > $H/serie8.txt 2> /dev/null
  S=$H/serie8.txt
  mira "«Terminal» (la tecla T): SSH.BIN abre su ventana con el terminal nuevo y entra con la llave de la memoria (TERMO\\SSH), sin preguntar la huella (CONOCIDO.TXT)" \
    "termo: suceso: Terminal: SSH a root@10.0.2.2" "ssh: (TERMO) ventana de [0-9]* x [0-9]*: el terminal, de [0-9]* x [0-9]* (xterm-256color)" "ssh: dentro, con la llave propia$"
  local C0
  C0=$(sed -n 's/.*el terminal, de \([0-9]*\) x \([0-9]*\).*/\2 \1/p' $S | head -n 1)
  if grep -q '^TERM=xterm-256color COLORTERM=truecolor LANG=C.UTF-8 colores=256' $R 2> /dev/null && grep -q "^tamano=$C0$" $R; then
    ok "al otro lado: TERM=xterm-256color, COLORTERM=truecolor, LANG=C.UTF-8, 256 colores y el tamaño de la ventana ($C0)"
  else ko "lo que ve el otro lado: $(head -n 2 $R 2> /dev/null | tr '\n' ' ') (la ventana: $C0)"; fi
  if grep -q '^respuestas= *033 \[ 8 ; .* t 033 \[ .* R 033 \] 1 1 ; r g b : 1 5 1 5 / 1 8 1 8 / 1 d 1 d 033 \\ 033 \[ ? 2 0 2 6 ; 2 \$ y 033 \[ ? 6 2 ; 2 2' $R 2> /dev/null; then
    ok "las respuestas del terminal llegan al programa del otro lado (lo que pregunta Ink y compañía): el tamaño, el cursor, el color de fondo (OSC 11), el 2026 (DECRQM) y DA1"
  else ko "las respuestas del terminal: $(grep '^respuestas=' $R 2> /dev/null)"; fi
  if grep -q '^teclas= *1b 5b 41 1b 5b 42 1b 03 1b 5b 5a 61 0d' $R 2> /dev/null; then
    ok "las teclas, en crudo, como un xterm: arriba, abajo, Esc, Ctrl+C, Mayús+Tab (ESC [ Z), una letra e Intro"
  else ko "las teclas: $(grep '^teclas=' $R 2> /dev/null)"; fi
  if grep -q '^winch=' $R 2> /dev/null && [ "$(sed -n 's/^tamano_final=//p' $R)" != "$C0" ] && grep -q 'ssh: (TERMO) window-change: ' $S; then
    ok "cambiar la ventana de tamaño (Alt+Espacio, «Tamaño», flechas): SIGWINCH al otro lado con el tamaño nuevo ($(sed -n 's/^tamano_final=//p' $R), antes $C0): window-change"
  else ko "el tamaño al encoger: $(grep 'winch\|tamano_final' $R 2> /dev/null | tr '\n' ' '); $(tail -n 2 $H/conduce.txt | tr '\n' ' ')"; fi
  # las capturas: en la de colores, la franja de 24 bits (muchos colores distintos) y el naranja de las cajas
  if [ -s $H/vt1.ppm ] && python3 -I - $H/vt1.ppm <<'PY'
import sys
d = open(sys.argv[1], 'rb').read().split(b'\n', 3)
an, al = map(int, d[1].split()); p = d[3]
colores = set(p[i:i + 3] for i in range(0, len(p) - 2, 3))
naranja = bytes.fromhex('d77757') in colores
sys.exit(0 if len(colores) >= 100 and naranja else 1)
PY
  then ok "la captura de la ventana con colores.sh: la franja de 24 bits (más de 100 colores distintos) y las cajas en su naranja (D77757)"
  else ko "la captura de colores.sh (vt1.ppm) no tiene los colores de 24 bits"; fi
  for c in vt2 vt3 vt4; do [ -s $H/$c.ppm ] || ko "falta la captura $c (htop, vim o less)"; done
  [ -s $H/vt2.ppm ] && [ -s $H/vt3.ppm ] && [ -s $H/vt4.ppm ] && ok "htop, vim y less a pantalla completa por SSH, en la ventana (capturas vt2, vt3 y vt4)"
  if ! grep -q "excepción\|\*\*\*" $S; then ok "en la sesión, ni una excepción ni una queja del núcleo"; else ko "el núcleo se ha quejado: $(grep "excepción\|\*\*\*" $S | head -n 2)"; fi
}

# (TERMO) 7. por UEFI (OVMF), si lo hay
termo_uefi() {
  local OV=/usr/share/OVMF C="o /b 0x70 0x63"
  if [ ! -f $OV/OVMF_CODE_4M.fd ] || ! mdir -i $Y/termo.img@@1M ::EFI/BOOT/BOOTX64.EFI > /dev/null 2>&1; then
    echo "  (sin OVMF o sin GRUB EFI en la memoria: sin el Termómetro por UEFI)"; return
  fi
  cp $OV/OVMF_VARS_4M.fd $Y/vars64.fd
  TQ_FIRM="-machine q35 -fw_cfg name=opt/ovmf/X-PciMmio64Mb,string=0 -drive if=pflash,format=raw,readonly=on,file=$OV/OVMF_CODE_4M.fd -drive if=pflash,format=raw,file=$Y/vars64.fd" \
    TQ_HASTA=tq_parada TQ_TOPE=300 termo_qemu $Y/termo.img t8 110 "-smp 2 -cpu Haswell" "60:sendkey 1" "62:sendkey c" "63:espera termo: carga en marcha" "76:$C" "76:o /b 0x71 91"
  mira "por UEFI (OVMF): GRUB EFI arranca la primera entrada, la del Termómetro, que se abre solo; ACPI.BIN, con la RSDP que le pasa el núcleo, ve la zona de la SSDT de prueba" \
    "escritorio: lanzo .TERMO.BIN" "termo: suceso: sensor «Zona ACPI ._TZ_.TZ01»: 45,0 °C (límite 100,0 °C)" "termo: suceso: ACPI (ACPI.BIN): 2 zonas térmicas"
  mira "por UEFI, la carga en los 2 procesadores (el trampolín en la memoria baja libre del mapa de UEFI) y la parada de seguridad" \
    "termo: suceso: la carga, en 2 procesadores (este y 1 más" "termo: fin de la carga a los [0-9]* s (PARADA DE SEGURIDAD)"
  if ! grep -q "excepción\|\*\*\*" $S; then ok "por UEFI, ni una excepción ni una queja del núcleo"; else ko "por UEFI, el núcleo se queja: $(grep "excepción\|\*\*\*" $S | head -n 2)"; fi
  # y por UEFI de 32 bits (OVMF ia32, BOOTIA32.EFI: el Medion, el Acer One 10)
  if [ -f $OV/OVMF32_CODE_4M.fd ] && mdir -i $Y/termo.img@@1M ::EFI/BOOT/BOOTIA32.EFI > /dev/null 2>&1; then
    cp $OV/OVMF32_VARS_4M.fd $Y/vars32.fd
    TQ_QEMU=qemu-system-i386 TQ_FIRM="-machine q35 -drive if=pflash,format=raw,readonly=on,file=$OV/OVMF32_CODE_4M.fd -drive if=pflash,format=raw,file=$Y/vars32.fd" \
      termo_qemu $Y/termo.img t11 110 ""
    mira "por UEFI de 32 bits (OVMF ia32, BOOTIA32.EFI): el Termómetro se abre solo y lee la zona de la SSDT de prueba" \
      "escritorio: lanzo .TERMO.BIN" "termo: suceso: sensor «Zona ACPI ._TZ_.TZ01»: 45,0 °C (límite 100,0 °C)"
  else echo "  (sin OVMF de 32 bits o sin BOOTIA32.EFI en la memoria: sin el Termómetro por UEFI de 32 bits)"; fi
  # (USB) OVMF con su ventana de 64 bits: el xHCI, por encima de los 4 GB (como
  # en los Intel nuevos: el ThinkPad E14, el Monovate). El núcleo lo mueve
  # debajo, y va el USB: X:, y el Termómetro guarda
  cp $OV/OVMF_VARS_4M.fd $Y/vars64.fd
  # (sin KVM, con OVMF: el arranque es lento y, con el anfitrión ocupado, la
  # prueba de escritura salía después de los 90 s: se espera a que salga)
  TQ_HASTA=tq_escritura TQ_TOPE=300 TQ_FIRM="-machine q35 -drive if=pflash,format=raw,readonly=on,file=$OV/OVMF_CODE_4M.fd -drive if=pflash,format=raw,file=$Y/vars64.fd" \
    termo_qemu $Y/termo.img t15 90 "-cpu Haswell"
  mira "por UEFI con el xHCI por encima de los 4 GB (OVMF con su ventana de 64 bits): el núcleo lo mueve debajo, va el USB y el Termómetro guarda" \
    "pci: la zona de memoria del 00:..\.. estaba por encima de los 4 GB" "unidades: .*X: (disco 0, USB" "termo: prueba de escritura en X:.TERMO: bien"
}

# (RAM) 10. la prueba de la memoria RAM (termo/ram.c, termoram.cas)
termo_ram_img() {	# copia de la memoria con estas palabras de más en la línea del cargador ($2: «ramrapida ramsimula»...)
  cp $Y/termo.img $1
  mtype -i $1@@1M ::boot/grub/grub.cfg > $Y/ram-grub.cfg
  if [ -n "$2" ]; then sed "s/ termo\$/ termo $2/" $Y/ram-grub.cfg > $Y/ram-grub2.cfg; else cp $Y/ram-grub.cfg $Y/ram-grub2.cfg; fi
  mcopy -o -i $1@@1M $Y/ram-grub2.cfg ::boot/grub/grub.cfg
}
tq_ram_empieza() { grep -a -q 'termo: suceso: EMPIEZA la prueba de la memoria RAM' $1; }
tq_ram_cancelada() { grep -a -q 'termo: suceso: memoria RAM: Cancelada' $1; }
termo_ram() {
  local T=$AQUI/nucleo32/termo B=$Y/anf R kvm="-cpu Haswell" seg
  mkdir -p $B
  if gcc -O1 -Wall -Wextra -DRA_SIMULA -I$T $T/pruebas/ram_prueba.c $T/ram_alg.c -o $B/ram_prueba 2> $B/gccram.txt && $B/ram_prueba > $B/ram_prueba.txt; then
    ok "(RAM) en el anfitrión, con fallos metidos: el bit pegado (D5, a 1) lo ven todas las pruebas y se agrupa como un chip; la celda que es otra, las líneas de dirección; un octeto, un chip; dispersos; solo con todos los núcleos; el SMBIOS (sin números de serie) y la ranura por el tipo 20"
  else ko "(RAM) ram_prueba: $(grep -m 3 'MAL\|error' $B/gccram.txt $B/ram_prueba.txt | tr '\n' ' ')"; fi
  [ -w /dev/kvm ] && kvm="-enable-kvm -cpu host"
  # a. 512 MB, 4 procesadores: la rápida, BIEN
  R=$Y/ram1.img; termo_ram_img $R ""
  termo_qemu $R ram1 170 "$kvm -smp 4" "46:sendkey m"
  mira "(RAM) 512 MB, -smp 4: la tecla M, los demás 3 procesadores con su trozo y luego uno; BIEN" \
    "termo: suceso: EMPIEZA la prueba de la memoria RAM" "termoram: el trampolín en 7e000h; esperan trabajo 3 procesadores más" "con TODOS los núcleos a la vez" \
    "termoram: los demás procesadores, dormidos otra vez (3)" "termo: suceso: memoria RAM: Hecho: BIEN · ni un fallo en [0-9]* MB probados (de 51[01] MB libres), también con todos los núcleos"
  if mtype -i $R@@1M ::TERMO/RAM.TXT 2> /dev/null | grep -q '^MEMORIA RAM: BIEN' && mtype -i $R@@1M ::TERMO/RAM.TXT | grep -q 'todos los núcleos a la vez (calor): 3 procesadores' \
     && mtype -i $R@@1M ::TERMO/RAM.TXT | grep -q 'No se prueban [0-9]* MB de abajo' && mtype -i $R@@1M ::TERMO/INFORME.TXT | grep -q '^MEMORIA RAM: BIEN'; then
    ok "(RAM) RAM.TXT: BIEN, cuánta se prueba y por qué no el resto, los 3 procesadores; y la sección MEMORIA RAM en INFORME.TXT"
  else ko "(RAM) RAM.TXT / INFORME.TXT: $(mtype -i $R@@1M ::TERMO/RAM.TXT 2> /dev/null | head -n 8 | tr '\n' ' ')"; fi
  # b. 3 GB en q35 (2 GB abajo y 1 GB por encima de los 4 GB) y un fallo de mentira: MAL, el mismo bit
  R=$Y/ram2.img; termo_ram_img $R "ramrapida ramsimula"
  TQ_MEM=3G termo_qemu $R ram2 175 "$kvm -smp 4 -M q35"
  mira "(RAM) 3 GB en q35: la ventana por encima de 1 GB y de los 4 GB (PSE-36); con el fallo de mentira, MAL" \
    "termo: ram: [0-9]* trozos: propia [0-9]* MB, ventana 20[0-9][0-9] MB" "con TODOS los núcleos a la vez · 4 GB a " "con un núcleo · 4 GB a " \
    "termo: ram: FALLO en " "termo: suceso: memoria RAM: Hecho: MAL · [0-9]* fallos en 2,[0-9] GB probados (de 3 GB libres)"
  seg=$(grep -a -o 'Hecho: MAL · .* · [0-9]* s ·' $S | head -n 1 | sed 's/.* · \([0-9]*\) s ·$/\1/')
  if [ -n "$seg" ] && [ "$seg" -le 115 ] && mtype -i $R@@1M ::TERMO/RAM.TXT 2> /dev/null | grep -q '^MEMORIA RAM: MAL' && mtype -i $R@@1M ::TERMO/RAM.TXT | grep -q 'MISMO BIT de datos (el D9 ' \
     && mtype -i $R@@1M ::TERMO/RAM.TXT | grep -q 'PSE-36' && mtype -i $R@@1M ::TERMO/INFORME.TXT | grep -q 'La memoria RAM ha FALLADO\|^MEMORIA RAM: MAL'; then
    ok "(RAM) la rápida en $seg s (menos de 2 min): MAL, «el MISMO BIT de datos (el D9)», con PSE-36 por encima de los 4 GB; y en INFORME.TXT"
  else ko "(RAM) 3 GB: ${seg:-?} s; $(mtype -i $R@@1M ::TERMO/RAM.TXT 2> /dev/null | head -n 6 | tr '\n' ' ')"; fi
  # c. el equipo se apaga a mitad de la prueba: al volver, lo dice
  R=$Y/ram3.img; termo_ram_img $R "ramrapida"
  # (0.8.12) no a los 55 s fijos: el PC de Albinyana, cargado, a los 55 s aún no
  # la había empezado; se apaga 8 s después de que empiece (con 3 GB, la rápida
  # tarda más de 20 s: a medias)
  TQ_HASTA=tq_ram_empieza TQ_TOPE=240 TQ_MARGEN=8 TQ_MEM=3G termo_qemu $R ram3 55 "$kvm -smp 2 -M q35"
  mcopy -o -i $R@@1M $Y/ram-grub.cfg ::boot/grub/grub.cfg
  termo_qemu $R ram3b 55 "$kvm -smp 2"
  mira "(RAM) apagado a mitad de la prueba: al volver, «la prueba de la memoria RAM NO llegó a acabar» y dónde se quedó" \
    "termo: suceso: AVISO: La última vez, la prueba de la memoria RAM NO llegó a acabar: se quedó en «"
  # d. un procesador solo: lo dice y prueba con este; e. Esc, y «Calentar» no va mientras
  R=$Y/ram4.img; termo_ram_img $R ""
  termo_qemu $R ram4 180 "$kvm" "46:sendkey m"
  mira "(RAM) con un solo procesador: sin los demás (lo dice), todo con este; BIEN" "termo: suceso: memoria RAM: Hecho: BIEN · ni un fallo en "
  if mtype -i $R@@1M ::TERMO/RAM.TXT 2> /dev/null | grep -q 'todos los núcleos a la vez (calor): no: ningún otro procesador ha contestado'; then ok "(RAM) RAM.TXT: «todos los núcleos a la vez: no: ningún otro procesador ha contestado»"
  else ko "(RAM) un procesador: $(mtype -i $R@@1M ::TERMO/RAM.TXT 2> /dev/null | grep calor)"; fi
  # (Intro antes: si sale el aviso de que la vez anterior no se cerró, el primer Esc solo lo cerraría)
  R=$Y/ram5.img; termo_ram_img $R ""
  # (0.8.12) hasta que se cancele (con el anfitrión cargado, a los 70 s aún no)
  # (0.8.15) con 2 GB: con 512 MB la rápida acababa en 4 s y, con el
  # anfitrión cargado, el Esc llegaba tarde («Hecho: BIEN», no «Cancelada»)
  TQ_HASTA=tq_ram_cancelada TQ_TOPE=200 TQ_MEM=2G termo_qemu $R ram5 70 "$kvm -smp 2" "44:sendkey ret" "46:sendkey m" "47:espera termo: suceso: EMPIEZA la prueba de la memoria RAM" "48:sendkey c" "50:sendkey esc"
  mira "(RAM) Esc la para; «Calentar» espera a que acabe" "termo: suceso: Calentar: espere a que acabe la prueba de la memoria RAM" "termo: suceso: memoria RAM: Cancelada (Esc)"
  ! grep -q 'termo: calentar ' $S || ko "(RAM) se ha puesto a calentar con la prueba de la RAM en marcha"
}
