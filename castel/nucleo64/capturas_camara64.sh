#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_camara64.sh PROGRAMAS SALIDA - la cámara de Hispa-64 en
# el escritorio (docs/64/HISPA-64.md, sección 75): la pregunta del permiso,
# el aviso de la barra y la Cámara, en Hispa-64 de verdad (QEMU, q35, por
# UEFI, con la cámara USB de mentira, programas/camara/camara_falsa.py, por
# usb-redir), con pantallazos:
#   1. «sí»: se abre la Cámara; el escritorio pregunta «¿Dejar que «CAMARA»
#      use la cámara?» (camara-pregunta.png); S: se enciende, se ve la imagen
#      y sale «Cámara encendida» en la barra (camara-encendida.png), en
#      espejo: la marca de la izquierda de la cámara (marca.py), a la
#      derecha; E: sin espejo, a la izquierda (camara-sin-espejo.png);
#      Camara-4: C y V, la cuadrícula y la imagen girada (la marca, abajo a
#      la derecha: camara-girada.png); R, la lista de resoluciones
#      (camara-resolucion.png) y 320 x 240 (la cámara, apagada y encendida
#      por la variante de 800 octetos: camara-320.png); I, el brillo y el
#      color (camara-brillo.png): la flecha a la derecha lo sube en la
#      cámara y R lo restablece; T y Espacio: la cuenta atrás
#      (camara-cuenta.png) y la foto; Esc: se cierra la Cámara, la cámara
#      se apaga y el aviso se quita (camara-apagada.png). Lo dice también
#      la propia cámara: encendida dos veces (al abrir y al cambiar la
#      resolución), y solo después del sí.
#   2. «no»: lo mismo, pero N: la Cámara dice «No se ha dado permiso para
#      usar la cámara.» (camara-no.png) y la cámara no ha mandado nada.
#   3. grabar vídeo como en un equipo de verdad (la prueba Camara-1 en el
#      ASUS GL553VD): la casa en un disco lento (como una memoria USB: pocas
#      órdenes por segundo), tramas de 60 KB a 30 por segundo, y el ratón
#      moviéndose todo el rato. El vídeo tiene que llevar (casi) todas las
#      imágenes y durar lo que duró, el puntero no se puede quedar parado, y
#      la casa tiene que quedar bien (fsck.fat). Antes, una foto con la vista
#      en espejo: en la casa, sin voltear (la marca, a la izquierda); y
#      Camara-4: otra con «Girar 180°» (la marca, abajo a la derecha), y el
#      vídeo, girado: girar cada imagen (sin descomprimirla) no puede costar
#      imágenes.
# PROGRAMAS: los de hazlos.sh. Deja en SALIDA los .png y lo que se dijo por
# el puerto serie. QEMU y la cámara, en su grupo (setsid), parados con
# «kill -- -GRUPO». Acaba con «== CÁMARA (escritorio): N bien, M mal ==».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2")
W=$S/trabajo; mkdir -p "$W"          # (lo de trabajar, en la carpeta de salida: la imagen, los enchufes, lo que dice la cámara)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
export MTOOLS_SKIP_CHECK=1
echo "== Hispa-64: la cámara en el escritorio =="
C=$AQUI/programas/camara
# la cámara de mentira: su descriptor y sus tramas (MCAMARA, para Linux)
"$C/hazcamara.sh" "$W/anf" anfitrion > "$W/haz.txt" 2>&1 && mkdir -p "$W/tramas" && "$W/anf/MCAMARA" vuelca "$W/camara.bin" > /dev/null && "$W/anf/MCAMARA" tramas "$W/tramas" > /dev/null \
  || { ko "no se puede preparar la cámara de mentira: $(tail -2 "$W/haz.txt" | paste -sd ' ')"; echo "== CÁMARA (escritorio): $BIEN bien, $MAL mal =="; exit 1; }
# (con NUCLEO_DE=CARPETA, el núcleo ya hecho de ahí: HISPA64.SIM tiene que llevar su relleno hasta pasar de 1 MB, como
# el que deja imagen.sh; si no, GRUB no arranca por UEFI: sección 33)
if [ -n "${NUCLEO_DE:-}" ] && [ "$(stat -c %s "$NUCLEO_DE/HISPA64.SIM" 2> /dev/null || echo 0)" -lt 1052672 ]; then
  mkdir -p "$W/nucleo" && cp "$NUCLEO_DE/HISPA64.BIN" "$NUCLEO_DE/HISPA64.SIM" "$W/nucleo/" && truncate -s 1052672 "$W/nucleo/HISPA64.SIM" && NUCLEO_DE=$W/nucleo && export NUCLEO_DE
fi
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa sinred" > "$W/img.txt" 2>&1 \
  || { ko "imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; echo "== CÁMARA (escritorio): $BIEN bien, $MAL mal =="; exit 1; }
KVM=""; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
espera() {   # PATRÓN SEGUNDOS
  local i
  for i in $(seq 1 $(($2 * 5))); do serie "$W/s.txt" | grep -q -- "$1" && return 0; sleep 0.2; done
  return 1
}
teclea() { python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "$1" 2> /dev/null; }
foto() {   # NOMBRE
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$1.ppm" 2> /dev/null
  if [ -s "$W/$1.ppm" ]; then python3 -I "$AQUI/pantallazo.py" mira "$W/$1.ppm" "$S/camara-$1.png" > /dev/null 2>&1; fi
  [ -s "$S/camara-$1.png" ]
}
arranca() {   # NOMBRE
  # (El firmware de QEMU, OVMF, con KVM dentro de otra máquina virtual (el PC de las pruebas) se queda a veces en su
  # logotipo, antes de cargar nada: no es de Hispa-64. Si en 25 s no ha dicho nada el núcleo, se para y se arranca
  # otra vez; a la cuarta, sin KVM, que no falla pero va más despacio.)
  local i f q v kv plazo
  for v in 1 2 3 4 5; do
    kv=$KVM; plazo=25
    if [ "$v" -ge 4 ]; then kv="-cpu max"; plazo=120; fi
    cp "$OVMF_V" "$W/vars.fd"
    : > "$W/s.txt"
    # (un enchufe nuevo en cada intento: el de antes ya no escucha)
    # shellcheck disable=SC2086
    setsid timeout 700 python3 -I "$C/camara_falsa.py" --enchufe "$W/$1-$v.sock" --descriptor "$W/camara.bin" --tramas "$W/tramas" --registro "$W/$1.camara.txt" ${CAM_OPS:-} > "$W/$1.falsa.txt" 2>&1 &
    f=$!; GRUPOS="$GRUPOS $f"
    for i in $(seq 100); do [ -S "$W/$1-$v.sock" ] && break; sleep 0.1; done
    # shellcheck disable=SC2086
    setsid timeout 700 qemu-system-x86_64 $kv -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="${DISCO:-$W/img/hispa64.img}",format=raw,if=none,id=d0,${DISCO_OPS:-snapshot=on} -device ide-hd,drive=d0,bus=ide.0 \
      -device qemu-xhci,id=xhci -device ${RATON:-usb-tablet},bus=xhci.0 -chardev socket,id=cam,path="$W/$1-$v.sock" -device usb-redir,chardev=cam,bus=xhci.0 \
      -display none -serial file:"$W/s.txt" -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
    q=$!; GRUPOS="$GRUPOS $q"; QEMU=$q; CON_KVM=$([ -n "$kv" ] && [ "$kv" != "-cpu max" ] && echo 1 || echo 0)
    espera "Copyright (C) 2026 Carlos Sanz" $plazo && break
    echo "  (el firmware de QEMU no ha arrancado nada en $plazo s: otra vez)"
    para_grupos
    wait 2> /dev/null
  done
  # (el servicio dice «en marcha» al arrancar; si esa línea sale mezclada con otra, con un rato basta)
  espera "^/.*> " 300 || return 1
  espera "CAMARAD: en marcha" 20 || sleep 5
  return 0
}

# (Lo que escriben a la vez el núcleo y los programas por la consola se mezcla
# letra a letra: lo que importa se mira además en la pantalla, punto a punto,
# y en lo que apunta la cámara de mentira, que no se mezclan con nadie.)
# lo que apunta la cámara: espera a que diga algo (PATRÓN, SEGUNDOS)
espera_camara() { local i; for i in $(seq 1 $(($3 * 5))); do grep -q -- "$2" "$W/$1.camara.txt" 2> /dev/null && return 0; sleep 0.2; done; return 1; }
medidas() { head -c 32 "$W/$1.ppm" | sed -n 2p; }
# los puntos del rojo del aviso (0xD32F2F) en la barra de abajo (40 de alto)
rojo_barra() { local an al; read -r an al <<< "$(medidas "$1")"; python3 -I "$AQUI/pantallazo.py" cuenta "$W/$1.ppm" 0 $((al - 40)) "$an" 40 D32F2F 2> /dev/null; }
# los puntos del fondo de «sin imagen» (0x101010) en el centro de la pantalla (300 x 200): con imagen, casi ninguno
sin_imagen() { local an al; read -r an al <<< "$(medidas "$1")"; python3 -I "$AQUI/pantallazo.py" cuenta "$W/$1.ppm" $((an / 2 - 150)) $((al / 2 - 140)) 300 200 101010 2> /dev/null; }

# ---- 1. sí ----
if arranca si; then ok "Hispa-64 arranca por UEFI con la cámara enchufada y CAMARAD en marcha"; else ko "Hispa-64 no llega a las órdenes con la cámara: $(serie "$W/s.txt" | grep -E '^Cámara|^CAMARAD|parado' | tail -3 | cut -c1-160 | paste -sd '|')"; fi
teclea "VENTANAS CAMARA=--dice{intro}"
if espera "^VENTANAS: la cámara: se pregunta «¿Dejar que «CAMARA» use la cámara?»" 120; then
  sleep 2
  if foto pregunta && ! grep -q " ENCENDIDA \| TRATO " "$W/si.camara.txt" && [ "$(rojo_barra pregunta)" = 0 ]; then
    ok "al abrir la Cámara, el escritorio pregunta «¿Dejar que «CAMARA» use la cámara?»; mientras no se conteste, a la cámara no se le ha pedido nada y en la barra no hay aviso (camara-pregunta.png)"
  else ko "la pregunta: sin pantallazo, o la cámara ya ha recibido algo: $(grep -E 'ENCENDIDA|TRATO' "$W/si.camara.txt" | head -2 | paste -sd '|')"; fi
else ko "el escritorio no pregunta por el permiso: $(serie "$W/s.txt" | grep -E '^VENTANAS: la cámara|^camara:|^Cámara' | tail -4 | cut -c1-160 | paste -sd '|')"; fi
teclea "s"
if espera "^VENTANAS: la cámara: permiso a «CAMARA» ([0-9]*), esta vez" 20 && espera_camara si " ENCENDIDA variante" 30; then
  sleep 4
  foto encendida
  r=$(rojo_barra encendida); n=$(sin_imagen encendida)
  if [ "${r:-0}" -gt 100 ] && [ "${n:-99999}" -lt 2000 ]; then ok "con «S» (sí, esta vez): la cámara se enciende (lo dice ella), en la ventana se ve la imagen y en la barra sale el aviso «Cámara encendida» ($r puntos de su borde rojo) (camara-encendida.png)"
  else ko "con «S»: en la pantalla, $r puntos del aviso en la barra y $n del fondo de «sin imagen» en el centro"; fi
else ko "con «S» no se enciende: $(serie "$W/s.txt" | grep -E '^VENTANAS: la cámara|^camara:|^Cámara|^CAMARAD' | tail -5 | cut -c1-160 | paste -sd '|')"; fi
# el espejo, en la pantalla de verdad: la ventana va en el centro, y la marca (arriba a la izquierda en lo que da la
# cámara) tiene que salir a la derecha; con E, a la izquierda
m1=$([ -s "$W/encendida.ppm" ] && python3 -I "$C/marca.py" "$W/encendida.ppm" | head -1)
teclea "e"
sleep 3
foto sin-espejo
m2=$([ -s "$W/sin-espejo.ppm" ] && python3 -I "$C/marca.py" "$W/sin-espejo.ppm" | head -1)
if [ "${m1%% *}" = derecha ] && [ "${m2%% *}" = izquierda ]; then
  ok "la vista, en espejo: lo que la cámara tiene a su izquierda sale a la derecha de la pantalla ($m1); con E, sin espejo, a la izquierda ($m2) (camara-encendida.png, camara-sin-espejo.png)"
else ko "el espejo en la pantalla: con él, «$m1»; con E, «$m2»"; fi
# Camara-4: la cuadrícula y girar 180° (sin espejo, después de E: la marca, abajo a la derecha)
teclea "c"; sleep 1; teclea "v"; sleep 3
foto girada
m3=$([ -s "$W/girada.ppm" ] && python3 -I "$C/marca.py" "$W/girada.ppm" | head -1)
if [ "${m3%% *}" = derecha ] && [ "$(cut -d' ' -f4 <<< "$m3")" -gt 50 ]; then ok "C y V: la cuadrícula y la imagen girada 180° (la marca de arriba a la izquierda, abajo a la derecha: $m3) (camara-girada.png)"
else ko "girar 180° en la pantalla: la marca «$m3»"; fi
# la resolución: la lista, y 320 x 240 (la cámara de mentira pide entonces 800 octetos: otra variante)
teclea "r"; sleep 2
foto resolucion
teclea "{abajo}"; sleep 1; teclea "{intro}"
if espera_camara si "TRATO commit formato 1 tamaño 3" 30 && espera_camara si " ENCENDIDA variante 5" 30; then
  sleep 4
  foto 320
  n=$(sin_imagen 320)
  if [ "${n:-99999}" -lt 2000 ] && [ "$(grep -c " ENCENDIDA " "$W/si.camara.txt")" = 2 ]; then ok "R, la lista de resoluciones (camara-resolucion.png); abajo e Intro: 320 x 240 (la cámara, apagada y encendida otra vez, por la variante 5, la de 800 octetos), y se sigue viendo (camara-320.png)"
  else ko "320 x 240: $n puntos de «sin imagen»; la cámara: $(grep -E 'ENCENDIDA|APAGADA|TRATO commit' "$W/si.camara.txt" | tail -4 | cut -c1-80 | paste -sd '|')"; fi
else ko "la resolución: la cámara no se cambia: $(grep -E 'ENCENDIDA|APAGADA|TRATO commit' "$W/si.camara.txt" | tail -4 | cut -c1-80 | paste -sd '|')"; fi
# el brillo y el color: los mandos de la cámara
teclea "i"; sleep 2
teclea "{der}"; sleep 1; teclea "{der}"
if espera_camara si "MANDO brillo 12$" 20; then
  sleep 2
  foto brillo
  teclea "r"
  if espera_camara si "MANDO brillo 0$" 20 && espera_camara si "MANDO contraste 32$" 10; then ok "I, el brillo y el color: la flecha a la derecha sube el brillo de la propia cámara (lo apunta ella: 6 y 12) y R lo restablece (0, y el contraste y la saturación, de serie) (camara-brillo.png)"
  else ko "brillo y color: «Restablecer» no llega a la cámara: $(grep MANDO "$W/si.camara.txt" | tail -4 | cut -c1-60 | paste -sd '|')"; fi
else ko "brillo y color: no llega a la cámara: $(grep MANDO "$W/si.camara.txt" | tail -3 | paste -sd '|')"; fi
teclea "{esc}"; sleep 1
# el temporizador: 3 s, la cuenta atrás grande, y la foto
teclea "t"; sleep 1; teclea " "; sleep 1
foto cuenta
if espera "camara: cuenta atrás: [123]" 10 && espera "camara: pinta: ENCENDIDA; con imagen; \(Foto guardada\|La foto no se ha podido\)" 20; then ok "T y Espacio: la cuenta atrás, grande en la imagen (camara-cuenta.png), y al acabar, la foto"
else ko "el temporizador: $(serie "$W/s.txt" | grep -a -E '^camara: (cuenta|temporizador|pinta)' | tail -3 | cut -c1-120 | paste -sd '|')"; fi
sleep 2
teclea "{esc}"
if espera_camara si " APAGADA " 40; then
  sleep 3
  foto apagada
  r=$(rojo_barra apagada)
  if [ "$(grep -c " ENCENDIDA " "$W/si.camara.txt")" = 2 ] && [ "$(grep -E ' ENCENDIDA | APAGADA ' "$W/si.camara.txt" | tail -1 | grep -c ' APAGADA ')" = 1 ] && [ "$r" = 0 ]; then
    ok "al cerrar la Cámara, la cámara se apaga (lo dice ella: encendida dos veces, al abrir y al cambiar la resolución, y acaba apagada) y el aviso de la barra se quita (camara-apagada.png)"
  else ko "al cerrar la Cámara: $r puntos del aviso en la barra; la cámara: $(grep -E 'ENCENDIDA|APAGADA' "$W/si.camara.txt" | tail -3 | cut -c1-100 | paste -sd '|')"; fi
else ko "al cerrar la Cámara no se apaga: $(serie "$W/s.txt" | grep -E '^VENTANAS: la cámara|^camara:|^Cámara' | tail -4 | cut -c1-160 | paste -sd '|')"; fi
serie "$W/s.txt" > "$S/camara-si.serie.txt"
cp "$W/si.camara.txt" "$S/camara-si.camara.txt" 2> /dev/null
para_grupos
wait 2> /dev/null

# ---- 2. no ----
arranca no || ko "(no) Hispa-64 no llega a las órdenes"
teclea "VENTANAS CAMARA=--dice{intro}"
if espera "^VENTANAS: la cámara: se pregunta" 120; then
  sleep 2
  teclea "n"
  if espera "^VENTANAS: la cámara: NO se da permiso a «CAMARA»" 20; then
    sleep 4
    foto no
    r=$(rojo_barra no); n=$(sin_imagen no)
    if ! grep -qE " ENCENDIDA | TRATO | VARIANTE [1-9]" "$W/no.camara.txt" && [ "$r" = 0 ] && [ "${n:-0}" -gt 20000 ]; then
      ok "con «N» (no): a la cámara no le llega ni el trato, en la ventana no hay imagen (dice «No se ha dado permiso para usar la cámara.») y en la barra no hay aviso (camara-no.png)"
    else ko "con «N»: $r puntos del aviso, $n del fondo de «sin imagen»; la cámara: $(grep -E 'ENCENDIDA|TRATO|VARIANTE' "$W/no.camara.txt" | head -3 | paste -sd '|')"; fi
  else ko "con «N»: $(serie "$W/s.txt" | grep -E '^VENTANAS: la cámara|^camara:|^Cámara' | tail -4 | cut -c1-160 | paste -sd '|')"; fi
else ko "(no) el escritorio no pregunta por el permiso"; fi
serie "$W/s.txt" > "$S/camara-no.serie.txt"
cp "$W/no.camara.txt" "$S/camara-no.camara.txt" 2> /dev/null
para_grupos
wait 2> /dev/null

# ---- 3. grabar con la casa en un disco lento y el ratón moviéndose ----
# Otra imagen, con la casa (la partición CASA del disco del arranque) y sin «snapshot»: lo grabado se mira después.
# El disco, con las órdenes de escribir contadas (200 por segundo, y 6 MB/s): una memoria USB corriente. De bloque
# en bloque de 4 KB, como escribía la caché, eso son 400 KB/s (y el vídeo son 1,8 MB/s): así se perdían dos de cada
# tres imágenes en el ASUS.
if PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img3" prueba "apagar sinpruebas escribir ordenes sinred" > "$W/img3.txt" 2>&1; then
  cp --sparse=always "$W/img3/hispa64.img" "$W/lenta.img"
  DISCO="$W/lenta.img" DISCO_OPS="throttling.iops-write=200,throttling.bps-write=6000000" RATON=usb-mouse CAM_OPS="--gorda 60000" arranca lenta || ko "(disco lento) Hispa-64 no llega a las órdenes"
  teclea "VENTANAS CAMARA=--dice{intro}"
  if espera "^VENTANAS: la cámara: se pregunta" 120; then
    sleep 2
    teclea "s"
    if espera_camara lenta " ENCENDIDA variante" 30; then
      sleep 5
      # (una foto antes, con la vista en espejo, que es lo de serie: se tiene que guardar sin voltear)
      teclea " "
      espera "Foto guardada en Imágenes" 30 || true
      # (Camara-4: y otra con «Girar 180°»; el vídeo, girado también)
      sleep 2; teclea "v"; sleep 2; teclea " "
      espera "Foto guardada en Imágenes: .*(girada 180°)" 30 || true
      teclea "g"
      python3 -I "$C/raton_mira.py" "$W/m.sock" "$W" 15 > "$W/raton.txt" 2>&1
      teclea "g"
      # hasta que diga que está guardado (lo que quede en la cola, al disco): 120 s lo más
      espera "Vídeo guardado en Vídeos" 120 || true
      foto grabado
      teclea "{esc}"
      espera_camara lenta " APAGADA " 40 || true
      # que el diario de la casa lo confirme (a los 5 s) y, con el botón de encendido, se apague bien
      sleep 8
      python3 -I "$AQUI/pantallazo.py" orden "$W/m.sock" system_powerdown > /dev/null 2>&1
      for _ in $(seq 120); do kill -0 "$QEMU" 2> /dev/null || break; sleep 0.5; done
    else ko "(disco lento) la cámara no se enciende"; fi
  else ko "(disco lento) el escritorio no pregunta por el permiso"; fi
  serie "$W/s.txt" > "$S/camara-lenta.serie.txt"
  cp "$W/lenta.camara.txt" "$S/camara-lenta.camara.txt" 2> /dev/null
  para_grupos
  wait 2> /dev/null
  # la casa, después: su partición (la que se llama CASA), fsck.fat, y el vídeo
  read -r c_ini c_tam <<< "$(python3 -I -c '
import struct, sys
d = open(sys.argv[1], "rb"); d.seek(1024)
for i in range(16):
    e = d.read(128)
    ini, fin = struct.unpack_from("<QQ", e, 32)
    if ini and e[56:128].decode("utf-16-le").rstrip("\0") == "CASA": print(ini, fin - ini + 1)' "$W/lenta.img")"
  rm -rf "$W/casa" && mkdir -p "$W/casa"
  if [ -n "${c_ini:-}" ] && dd if="$W/lenta.img" of="$W/casa.part" bs=512 skip="$c_ini" count="$c_tam" status=none; then
    fsck.fat -n "$W/casa.part" > "$W/casafsck.txt" 2>&1; fc=$?
    mcopy -n -s -i "$W/casa.part" "::Vídeos" "$W/casa/" 2> /dev/null
    mcopy -n -s -i "$W/casa.part" "::Imágenes" "$W/casa/" 2> /dev/null
  else fc=99; fi
  fv=$(ls "$W"/casa/Vídeos/*.avi 2> /dev/null | head -1)
  # el vídeo por dentro: las casillas (a 30 por segundo), las que llevan imagen y el hueco más largo
  read -r v_cas v_llenas v_hueco v_ritmo <<< "$([ -n "$fv" ] && python3 -I -c '
import struct, sys
d = open(sys.argv[1], "rb").read()
escala, ritmo = struct.unpack_from("<II", d, 128)
i = d.rfind(b"idx1"); n = struct.unpack_from("<I", d, i + 4)[0] // 16
t = [struct.unpack_from("<I", d, i + 8 + 16 * k + 12)[0] for k in range(n)]
hueco = h = 0
for x in t:
    h = 0 if x else h + 1
    hueco = max(hueco, h)
print(n, sum(1 for x in t if x), hueco, ritmo // escala if escala else 0)' "$fv" 2> /dev/null)"
  read -r r_n r_mov r_par r_larga <<< "$(sed -n 's/^ratón: \([0-9]*\) pantallazos; el puntero se ha movido en \([0-9]*\) y estaba parado en \([0-9]*\); la parada más larga, \([0-9]*\)[.,][0-9]* s$/\1 \2 \3 \4/p' "$W/raton.txt")"
  s=$S/camara-lenta.serie.txt
  # (sin KVM, la cámara de mentira y QEMU no dan 30 por segundo: se pide menos)
  if [ "$CON_KVM" = 1 ]; then pide=85; hueco_max=12; else pide=30; hueco_max=60; fi
  if [ -n "$fv" ] && [ "${v_ritmo:-0}" = 30 ] && [ "${v_cas:-0}" -ge 380 ] && [ "${v_cas:-0}" -le 700 ] && [ $(( ${v_llenas:-0} * 100 )) -ge $(( ${v_cas:-1} * pide )) ] && [ "${v_hueco:-999}" -le $hueco_max ] \
     && ! grep -q "sin guardar" "$s"; then
    ok "(disco lento, 200 órdenes de escribir por segundo) 15 s de vídeo con tramas de 60 KB a 30 por segundo: el .AVI lleva $v_llenas imágenes en $v_cas casillas de 1/30 s (el hueco más largo, $v_hueco casillas): no se pierden por el camino"
  else ko "(disco lento) el vídeo: «$fv», ${v_llenas:-?} imágenes en ${v_cas:-?} casillas a ${v_ritmo:-?} por segundo, el hueco más largo ${v_hueco:-?}; $(grep -a -E 'camara: (vídeo|pinta: .*(guardado|guardar))|sin guardar' "$s" | tail -2 | cut -c1-160 | paste -sd '|')"; fi
  if [ "${r_n:-0}" -ge 20 ] && [ $(( ${r_mov:-0} * 100 )) -ge $(( (${r_n:-1} - 1) * 75 )) ] && [ "${r_larga:-99}" -le 1 ] && { [ "$CON_KVM" = 0 ] || ! grep -q "una vuelta del escritorio ha tardado" "$s"; }; then
    ok "(disco lento) mientras graba, el escritorio no se para: el puntero del ratón se ha movido en $r_mov de $((r_n - 1)) pantallazos (uno cada 0,4 s; la parada más larga, $(sed -n 's/.*la parada más larga, \(.*\)$/\1/p' "$W/raton.txt")) (camara-grabado.png)"
  else ko "(disco lento) el escritorio se para al grabar: $(tail -1 "$W/raton.txt" | cut -c1-200); $(grep -a 'una vuelta del escritorio' "$s" | tail -2 | cut -c1-160 | paste -sd '|')"; fi
  if [ "$fc" = 0 ] && grep -q "^Casa: cerrada bien (" "$s"; then
    ok "(disco lento) la casa, después: «$(grep -a '^Casa: cerrada bien (' "$s" | tail -1 | cut -c7-)» y fsck.fat sin nada que decir"
  else ko "(disco lento) la casa, después: fsck.fat acaba con $fc ($(tail -2 "$W/casafsck.txt" 2> /dev/null | paste -sd '|')); $(grep -a '^Casa: ' "$s" | tail -2 | cut -c1-160 | paste -sd '|')"; fi
  fj=$(ls "$W"/casa/Imágenes/*.jpg 2> /dev/null | sort | head -1); mf=""
  [ -n "$fj" ] && ffmpeg -v error -y -i "$fj" -f image2 -c:v ppm "$W/foto.ppm" > /dev/null 2>&1 && mf=$(python3 -I "$C/marca.py" "$W/foto.ppm" | head -1)
  if [ "${mf%% *}" = izquierda ] && [ "$(cut -d' ' -f4 <<< "$mf")" -lt 50 ]; then ok "(disco lento) la foto hecha con la vista en espejo está en la casa sin voltear, como le ven a uno los demás (la marca, a la izquierda: $mf)"
  else ko "(disco lento) la foto con la vista en espejo: «$fj», la marca «$mf»"; fi
  fj=$(ls "$W"/casa/Imágenes/*.jpg 2> /dev/null | sort | sed -n 2p); mg=""; mv1=""
  [ -n "$fj" ] && ffmpeg -v error -y -i "$fj" -f image2 -c:v ppm "$W/foto2.ppm" > /dev/null 2>&1 && mg=$(python3 -I "$C/marca.py" "$W/foto2.ppm" | head -1)
  [ -n "$fv" ] && ffmpeg -v error -y -i "$fv" -frames:v 1 -f image2 -c:v ppm "$W/v1.ppm" > /dev/null 2>&1 && mv1=$(python3 -I "$C/marca.py" "$W/v1.ppm" | head -1)
  if [ "${mg%% *}" = derecha ] && [ "$(cut -d' ' -f4 <<< "$mg")" -gt 50 ] && [ "${mv1%% *}" = derecha ] && [ "$(cut -d' ' -f4 <<< "$mv1")" -gt 50 ]; then
    ok "(disco lento) con «Girar 180°», la foto y el vídeo en la casa, girados (la marca abajo a la derecha: la foto, $mg; el vídeo, $mv1): girarlos no ha costado imágenes (arriba: $v_llenas en $v_cas casillas)"
  else ko "(disco lento) la foto y el vídeo girados: «$fj», la marca «$mg»; el vídeo, «$mv1»"; fi
  rm -f "$W/lenta.img" "$W/casa.part" "$W"/p[0-9]*.ppm
else ko "imagen.sh no hace la imagen con la casa: $(tail -2 "$W/img3.txt" | paste -sd ' ')"; fi
echo "== CÁMARA (escritorio): $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
