#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/pruebas_aviso.sh PROGRAMAS NUCLEO [CARPETA] -
# Hispa-64: el vigía de las actualizaciones (ACTUALIZAR --vigia, rama
# h64-aviso-actualizar; docs/64/HISPA-64.md, sección 77), en Hispa-64 de
# verdad: QEMU (q35, UEFI, la tableta USB; KVM si lo hay; -display none),
# con los programas de PROGRAMAS (los de hazlos.sh) y el núcleo de NUCLEO
# (HISPA64.BIN y HISPA64.SIM), INSTALADO en un NVMe con INSTALAR (con la
# usuaria «Ana»: la primera vez que arranca el escritorio pone su
# contraseña). ACTUALIZAR, con una clave de PRUEBA (CLAVE_PRUEBA: hecha
# aquí; nunca la de la familia); el servidor, servidor.py en el anfitrión
# (10.0.2.2 para QEMU), con catálogos firmados con esa clave y sistemas de
# mentira (pequeños: el vigía solo baja el catálogo). Cada arranque, con
# la hora del CMOS de otro día (-rtc base=...):
#   1. sin novedad (el catálogo trae la 0.17, la instalada): no avisa;
#   2. con novedad (0.99.1), al día siguiente: avisa una vez, con la
#      pantalla de entrada el aviso espera y sale al entrar; «Instalar
#      ahora» pide la contraseña de la administradora y abre ACTUALIZAR, que
#      pregunta antes de bajar nada («Ahora no»);
#   3. otro día, el mismo catálogo: no lo repite;
#   4. otro día, otra novedad (0.99.2): avisa otra vez; un clic en el aviso
#      abre Ajustes › Actualizaciones;
#   5. la firma mala (el catálogo cambiado después de firmar): no avisa, y
#      el registro dice por qué;
#   6. una serie más vieja (vuelta atrás): no avisa, y lo dice;
#   7. sin red: con «sinred» (la entrada del menú; con la red de QEMU
#      puesta: ni lo intenta); sin tarjeta (-nic none); el servidor caído
#      (un puerto cerrado): callado (solo al registro);
#   [0.17] 10. un catálogo caducado (las dos firmas buenas, «caduca=»
#      pasada): no avisa, y lo dice; 11. un CATALOGO.FIR con 3 líneas
#      ML-DSA (más de 16 KB): vale;
#   8. con «Mirar cada día» apagado (ACTUALIZA.CFG, «mirar=no»): no mira (el
#      servidor no recibe nada).
# Además: el hijo que baja no tiene privilegios (uid 65534); lo guardado en
# /sistema (ACTUALIZA.AVI y ACTUALIZA.REG), leído con mtools.
# Las capturas (PNG), en CARPETA/capturas. QEMU, con setsid; se para solo
# por su grupo (kill -- -PGID); toda espera, con plazo. Acaba con
# «== AVISO DE ACTUALIZAR: N bien, M mal ==».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../.." && pwd)
P0=$(readlink -f "${1:?uso: pruebas_aviso.sh PROGRAMAS NUCLEO [CARPETA]}")
NU=$(readlink -f "${2:?uso: pruebas_aviso.sh PROGRAMAS NUCLEO [CARPETA]}")
T=${3:-/tmp/hispa64-aviso}
mkdir -p "$T/capturas"; T=$(cd "$T" && pwd); CAP=$T/capturas
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
cuantas() { serie "$1" | grep -c -- "$2"; }
hay() { serie "$1" | grep -q -- "$2"; }
espera() {   # SALIDA PATRÓN SEGUNDOS [VECES]
  local i
  for i in $(seq 1 $(( $3 * 5 ))); do [ "$(cuantas "$1" "$2")" -ge "${4:-1}" ] && return 0; sleep 0.2; done
  return 1
}
vig() { serie "$1" | grep '^ACTUALIZAR: vigía: ' | cut -c20- | grep -v '^en marcha' | head -6 | cut -c1-150 | paste -sd '|'; }
export MTOOLS_SKIP_CHECK=1
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
PZ="python3 -I $N64/pantallazo.py"
Q=""; SRV=""
para() { [ -n "$Q" ] && kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; Q=""; }
para_srv() { local p; for p in $SRV; do kill -- -"$p" 2> /dev/null; wait "$p" 2> /dev/null; done; SRV=""; }
trap 'para; para_srv' EXIT
trap 'exit 1' INT TERM
CLAVE=Aviso-ñ1

echo "== Hispa-64: el aviso de las actualizaciones (el vigía de ACTUALIZAR) =="
# ---- los programas: ACTUALIZAR con la clave de PRUEBA, HISPA64.INS ----
P=$T/prog; rm -rf "$P"; mkdir -p "$P"; cp "$P0"/* "$P/"
rm -f "$T/prueba.key"
PUB=$(python3 -I "$AQUI/catalogo64.py" clave "$T/prueba.key")
# ([0.17, Hispa-Servidor] y la ML-DSA-65 de prueba, prueba.key.mldsa65: las dos firmas)
PUBQ=$(python3 -I "$AQUI/catalogo64.py" publicapq "$T/prueba.key")
CLAVE_PRUEBA=$PUB CLAVE_PRUEBA_PQ=$PUBQ "$AQUI/hazinstalar.sh" "$T/ap" > "$T/ap.txt" 2>&1
rm -f "$P/ACTUALIZAR" "$P/HISPA64.INS"; cp "$T/ap/ACTUALIZAR" "$P/ACTUALIZAR"
mkdir -p "$T/nucleo"; cp "$NU/HISPA64.BIN" "$NU/HISPA64.SIM" "$T/nucleo/"
"$AQUI/hazins.sh" "$T/nucleo" "$P/HISPA64.INS" > "$T/ins.txt" 2>&1
FAM=$(grep -o '0x[0-9A-F][0-9A-F]' "$N64/../nucleo32/clave.cas" | tr -d '\n' | sed 's/0x//g' | tr 'A-F' 'a-f')
if [ -x "$P/ACTUALIZAR" ] && [ -s "$P/HISPA64.INS" ] && [ -n "$PUB" ] && [ "$PUB" != "$FAM" ] \
   && python3 -I -c "import sys; d=open(sys.argv[1],'rb').read(); sys.exit(0 if sys.argv[2].encode() in d and bytes.fromhex(sys.argv[3]) not in d else 1)" "$P/ACTUALIZAR" "$PUB" "$FAM"; then
  ok "ACTUALIZAR (con el vigía) con la clave de PRUEBA ($(echo "$PUB" | cut -c1-16)…), no la de la familia ($(echo "$FAM" | cut -c1-16)); HISPA64.INS"
else ko "no se hacen ACTUALIZAR con la clave de prueba o HISPA64.INS: $(tail -3 "$T/ap.txt" | paste -sd ' ')"; echo "== AVISO DE ACTUALIZAR: $BIEN bien, $MAL mal =="; exit 1; fi
VER=$(tar xOf "$P/HISPA64.INS" VERSION | tr -d '\r\n ')

# ---- los catálogos (sistemas de mentira: el vigía solo baja el catálogo) ----
CT="python3 -I $AQUI/catalogo64.py"
mkdir -p "$T/falso/prog"; echo nucleo > "$T/falso/N.BIN"; echo nombres > "$T/falso/N.SIM"; echo hola > "$T/falso/prog/HOLA"
haz_cat() {   # CARPETA VERSIÓN SERIE
  rm -rf "$1"; mkdir -p "$1"
  $CT sistema "$1/SISTEMA-$2.H64" "$2" "$T/falso/N.BIN" "$T/falso/N.SIM" "$T/falso/prog" > /dev/null
  $CT catalogo "$1" --serie "$3" > /dev/null && $CT firma "$1" "$T/prueba.key"
}
haz_cat "$T/c-igual" "$VER" 100
haz_cat "$T/c-nueva" 0.99.1 101
haz_cat "$T/c-otra" 0.99.2 102
haz_cat "$T/c-mala" 0.99.9 300; sed -i 's/^sistema=0\.99\.9 /sistema=0.99.8 /' "$T/c-mala/CATALOGO.TXT"     # (cambiado después de firmar)
haz_cat "$T/c-vieja" 0.99.5 50
# [0.17, H17-1] la firma con 3 líneas ML-DSA (como al cambiar de clave): más de
# 16 KB; firmado por 366 días (el caso 11 va después del caducado, a 121 días)
rm -rf "$T/c-tres"; mkdir -p "$T/c-tres"
$CT sistema "$T/c-tres/SISTEMA-0.99.3.H64" 0.99.3 "$T/falso/N.BIN" "$T/falso/N.SIM" "$T/falso/prog" > /dev/null
$CT catalogo "$T/c-tres" --serie 103 > /dev/null && $CT firma "$T/c-tres" "$T/prueba.key" --dias 366 > /dev/null
grep '^mldsa65 ' "$T/c-tres/CATALOGO.FIR" | head -1 > "$T/pq.lin"; cat "$T/pq.lin" "$T/pq.lin" >> "$T/c-tres/CATALOGO.FIR"
FIR3=$(stat -c %s "$T/c-tres/CATALOGO.FIR")
# (y catalogo64.py comprueba acepta lo mismo que firmacat.c: 3 líneas sí, 4 no)
rm -rf "$T/c-cuatro"; cp -r "$T/c-tres" "$T/c-cuatro"; cat "$T/pq.lin" >> "$T/c-cuatro/CATALOGO.FIR"
if $CT comprueba "$T/c-tres" "$PUB" "$PUBQ" > /dev/null 2>&1 && ! $CT comprueba "$T/c-cuatro" "$PUB" "$PUBQ" > /dev/null 2>&1; then
  ok "[0.17] catalogo64.py comprueba, como firmacat.c: un CATALOGO.FIR con 3 líneas ML-DSA ($FIR3 octetos) vale; con 4, no"
else ko "catalogo64.py comprueba no acepta lo mismo que firmacat.c (3 líneas sí, 4 no)"; fi
SRV_LOG=""
srv() {   # VARIABLE CARPETA: el servidor de prueba, en un puerto libre
  local v=$1 d=$2 k=0
  rm -f "$d.txt"
  setsid python3 -I "$AQUI/servidor.py" 0 "$d" > "$d.txt" 2>&1 &
  SRV="$SRV $!"
  until grep -q '^listo' "$d.txt" 2> /dev/null || [ $k -gt 50 ]; do sleep 0.2; k=$((k + 1)); done
  eval "$v=$(grep -o '^listo [0-9]*' "$d.txt" | grep -o '[0-9]*$')"
}
srv PI "$T/c-igual"; srv PN "$T/c-nueva"; srv PO "$T/c-otra"; srv PM "$T/c-mala"; srv PV "$T/c-vieja"; srv P3 "$T/c-tres"
# un puerto cerrado (el servidor caído)
PC=$(python3 -I -c "import socket; s=socket.socket(); s.bind(('127.0.0.1', 0)); print(s.getsockname()[1])")
if [ -n "$PI" ] && [ -n "$PN" ] && [ -n "$PO" ] && [ -n "$PM" ] && [ -n "$PV" ] && $CT comprueba "$T/c-nueva" "$PUB" "$PUBQ" > /dev/null 2>&1 \
   && ! $CT comprueba "$T/c-mala" "$PUB" "$PUBQ" > /dev/null 2>&1; then
  ok "los servidores de prueba (puertos $PI $PN $PO $PM $PV): $VER (serie 100), 0.99.1 (101), 0.99.2 (102), uno cambiado después de firmar y uno de la serie 50"
else ko "los servidores de prueba no están"; fi

# ---- INSTALAR en un NVMe vacío (por multiboot, en el intérprete) ----
D=$T/disco.img; rm -f "$D"; truncate -s 4G "$D"
NV="-drive file=$D,if=none,id=n0,format=raw -device nvme,drive=n0,serial=aviso64,addr=0x6"
MODS=$T/nucleo/HISPA64.SIM; for f in "$P"/*; do MODS="$MODS,$f"; done
S=$T/instalar.txt; rm -f "$S" "$T/m.sock"
# shellcheck disable=SC2086
setsid timeout 500 qemu-system-x86_64 $KVM -kernel "$T/nucleo/HISPA64.BIN" -initrd "$MODS" -append "apagar sinpruebas ordenes sinred" -display none \
  -serial file:"$S" -monitor unix:"$T/m.sock",server,nowait -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -m 1536 -machine q35 -smp 2 $NV > /dev/null 2>&1 &
Q=$!
if espera "$S" "^/> " 150; then
  python3 -I "$N64/programas/teclas.py" --serie "$S" "$T/m.sock" 'INSTALAR{intro}{pausa}{pausa}1{intro}{pausa}1{intro}{pausa}BORRAR{intro}{pausa}Ana{intro}{pausa}{intro}{indicador}salir{intro}' 2> /dev/null
fi
wait "$Q"; Q=""
PARTE=$(sgdisk -i 3 "$D" 2> /dev/null | awk '/First sector/ {print $3 * 512}')
if hay "$S" "^INSTALAR: instalado en nvme0: sistema /nvme0p3" && [ -n "$PARTE" ]; then
  ok "INSTALAR en un NVMe vacío de 4 GB: $(serie "$S" | grep -o 'instalado en nvme0: .*' | head -1)"
else ko "INSTALAR no instala: $(serie "$S" | grep -E '^INSTALAR|parado|error' | tail -4 | paste -sd '|')"; echo "== AVISO DE ACTUALIZAR: $BIEN bien, $MAL mal =="; exit 1; fi
SIS="$D@@$PARTE"
pon_sis() {   # ARCHIVO-EN-/sistema TEXTO (vacío: se quita)
  if [ -z "$2" ]; then mdel -i "$SIS" "::$1" 2> /dev/null; return 0; fi
  printf '%s' "$2" > "$T/pon.tmp"; mcopy -o -i "$SIS" "$T/pon.tmp" "::$1"
}
lee_sis() { mtype -i "$SIS" "::$1" 2> /dev/null | tr -d '\r'; }

# ---- arrancar lo instalado ----
N_ARR=0
arranca() {   # NOMBRE FECHA ENTRADA_DEL_MENÚ [opciones de QEMU]: hasta VENTANAS en marcha
  local nombre=$1 fecha=$2 ent=$3; shift 3
  printf 'set timeout=0\nset default=%s\n' "$ent" > "$T/local.cfg"; mcopy -o -i "$SIS" "$T/local.cfg" ::boot/grub/local.cfg
  N_ARR=$((N_ARR + 1)); S=$T/serie-$N_ARR-$nombre.txt
  rm -f "$S" "$T/m.sock" "$T/q.sock"; cp $OVMF_V "$T/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 900 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$T/vars.fd" $NV -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S" \
    -monitor unix:"$T/m.sock",server,nowait -qmp unix:"$T/q.sock",server,nowait -no-reboot -rtc base="$fecha" "$@" > /dev/null 2>&1 &
  Q=$!
  espera "$S" "^VENTANAS: en marcha" 240
}
apaga() {   # el botón de encendido (hasta que se apague; si no, se para)
  local i
  for i in 1 2 3 4 5 6 7 8 9 10; do
    kill -0 "$Q" 2> /dev/null || break
    $PZ orden "$T/m.sock" system_powerdown > /dev/null 2>&1; sleep 4
  done
  para
}
raton() {   # X Y [clic]
  python3 -I - "$T/q.sock" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
if len(sys.argv) > 4:
    time.sleep(0.15)
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
  sleep 0.4
}
teclas() { python3 -I "$N64/programas/teclas.py" "$T/m.sock" "$1" 2> /dev/null; sleep 0.3; }
foto() { $PZ foto "$T/m.sock" "$T/f.ppm" > /dev/null 2>&1 && convert "$T/f.ppm" "$CAP/$1.png" 2> /dev/null; }
entra() {   # la pantalla de entrada: Ana (la primera vez, la contraseña dos veces)
  espera "$S" "^VENTANAS: pantalla de entrada" 60 || return 1
  sleep 1.5
  if [ "${1:-}" = primera ]; then teclas "$CLAVE{intro}"; sleep 0.5; teclas "$CLAVE{intro}"; else teclas "$CLAVE{intro}"; fi
  espera "$S" "^VENTANAS: entra «ana»" 30
}
# el vigía, hasta que diga cómo ha acabado (PATRÓN)
espera_vigia() { espera "$S" "$1" "${2:-150}"; }
SIN_AVISO="^VENTANAS: aviso de «Actualizaciones»"

# 1. sin novedad (el catálogo trae la versión instalada): no avisa
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PI/64/"
if arranca igual 2026-12-10T09:00:00 0 -nic user,model=e1000; then
  entra primera; espera_vigia "^ACTUALIZAR: vigía: \(al día\|no se ha podido\|MAL\)"; sleep 2
fi
apaga
AVI=$(lee_sis ACTUALIZA.AVI)
if hay "$S" "^VENTANAS: las actualizaciones: ACTUALIZAR --vigia (proceso" && hay "$S" "^ACTUALIZAR: vigía: el catálogo lo baja un proceso sin privilegios (uid 65534, gid " \
   && hay "$S" "^ACTUALIZAR: vigía: el catálogo, con sus dos firmas buenas (Ed25519 y ML-DSA-65, las de PRUEBA (no las de la familia)): serie 100; el sistema $VER" \
   && hay "$S" "^ACTUALIZAR: vigía: al día: nada que avisar" && ! hay "$S" "$SIN_AVISO" && grep -q '^resultado=al día$' <<< "$AVI" \
   && grep -q '^serie=100$' <<< "$AVI" && grep -q '^mirado=[1-9]' <<< "$AVI"; then
  ok "1. sin novedad: VENTANAS arranca el vigía; el catálogo lo baja un hijo sin privilegios (uid 65534); firma buena, serie 100, $VER: «al día», sin aviso; ACTUALIZA.AVI: $(paste -sd ' ' <<< "$AVI" | cut -c1-80)"
else ko "1. sin novedad: $(vig "$S") — $(paste -sd ' ' <<< "$AVI")"; fi

# 2. al día siguiente, con novedad: avisa una vez (espera a la entrada), «Instalar ahora» → ACTUALIZAR (que pregunta)
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PN/64/"
b2=0
if arranca nueva 2026-12-11T10:00:00 0 -nic user,model=e1000 && espera "$S" "^VENTANAS: pantalla de entrada" 60; then
  espera_vigia "^ACTUALIZAR: vigía: \(avisado\|al día\|no se ha podido\|MAL\)"
  espera "$S" ". espera a que entre alguien$" 10; sleep 1; foto 01-entrada-sin-globo
  entra && espera "$S" "^VENTANAS: avisos: «Hay 1 actualización», que esperaba a que entrase alguien, ahora" 10 && sleep 2 && foto 02-aviso-hay-1-actualizacion \
    && raton 1194 727 clic && espera "$S" "^VENTANAS: aviso «Hay 1 actualización»: actualizar (como «Actualizar.» del menú Inicio)" 10 \
    && espera "$S" "^VENTANAS: como administrador: pide la contraseña de «ana» para /ACTUALIZAR=--ventana" 10 && sleep 1 && foto 03-instalar-ahora-contrasena \
    && teclas "$CLAVE{intro}" && espera "$S" "^ACTUALIZAR: elegir: ¿Se actualiza?" 60 && sleep 1.5 && foto 04-actualizar-pregunta \
    && teclas '{abajo}{intro}' && espera "$S" "^ACTUALIZAR: espera: Pulse Intro para acabar" 30 && sleep 1 && teclas '{intro}' && b2=1
  sleep 2
fi
apaga
AVI=$(lee_sis ACTUALIZA.AVI)
if [ $b2 = 1 ] && hay "$S" "^ACTUALIZAR: vigía: avisado: «Hay 1 actualización» . Hispa-64 0.99.1 (ahora tiene la $VER). No se baja ni se instala nada hasta que lo diga. (sistema 0.99.1)" \
   && [ "$(cuantas "$S" "^ACTUALIZAR: vigía: avisado")" = 1 ] && hay "$S" "^VENTANAS: aviso de «Actualizaciones» (descarga): «Hay 1 actualización» . espera a que entre alguien" \
   && ! hay "$S" "^ACTUALIZAR: SISTEMA-0.99.1.H64" && ! grep -q 'SISTEMA' "$T/c-nueva.txt" && grep -q '^avisado=sistema 0.99.1$' <<< "$AVI"; then
  ok "2. al día siguiente, con novedad (0.99.1): un aviso («Hay 1 actualización»); con la pantalla de entrada espera y sale al entrar Ana; «Instalar ahora» pide la contraseña de la administradora y abre ACTUALIZAR, que pregunta («Ahora no»): nada bajado (el servidor solo ha visto el catálogo); ACTUALIZA.AVI: avisado=sistema 0.99.1"
else ko "2. con novedad ($b2): $(vig "$S") — $(serie "$S" | grep -E '^VENTANAS: (aviso|avisos|como admin)|^ACTUALIZAR: (elegir|espera)' | head -6 | paste -sd '|')"; fi

# 3. otro día, el mismo catálogo: no lo repite
if arranca repite 2026-12-12T11:00:00 0 -nic user,model=e1000; then
  espera_vigia "^ACTUALIZAR: vigía: \(hay [0-9]* (.*), las mismas\|avisado\|al día\|no se ha podido\|MAL\)"; sleep 1
fi
apaga
if hay "$S" "^ACTUALIZAR: vigía: hay 1 (sistema 0.99.1), las mismas de las que se avisó el 11/12/2026 a las " && ! hay "$S" "$SIN_AVISO" && ! hay "$S" "^ACTUALIZAR: vigía: avisado"; then
  ok "3. otro día, el mismo catálogo: «$(serie "$S" | grep -o 'hay 1 (sistema 0.99.1), las mismas.*' | head -1)»: sin aviso"
else ko "3. el mismo catálogo otro día: $(vig "$S")"; fi

# 3 b. el mismo día, otra vez arrancado: ni lo mira (la próxima, mañana)
if arranca mismodia 2026-12-12T15:00:00 0 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: mirado hace" 60; fi
apaga
if hay "$S" "^ACTUALIZAR: vigía: mirado hace [0-9]* min: la próxima vez, dentro de [0-9]* h" && ! hay "$S" "^ACTUALIZAR: vigía: se mira"; then
  ok "3 b. arrancado otra vez el mismo día: «$(serie "$S" | grep -o 'mirado hace .*' | head -1)» (no baja nada)"
else ko "3 b. el mismo día: $(vig "$S")"; fi

# 4. otro día, otra novedad (0.99.2): avisa otra vez; un clic en el aviso abre Ajustes › Actualizaciones
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PO/64/"
b4=0
if arranca otra 2026-12-13T12:00:00 0 -nic user,model=e1000 && entra; then
  espera_vigia "^ACTUALIZAR: vigía: \(avisado\|al día\|no se ha podido\|MAL\|hay [0-9]* (\)" \
    && espera "$S" "^VENTANAS: aviso de «Actualizaciones» (descarga): «Hay 1 actualización» . Hispa-64 0.99.2" 10 && sleep 1.5 && foto 05-aviso-otra-novedad \
    && raton 1000 690 clic && espera "$S" "^VENTANAS: arranca /AJUSTES" 15 && sleep 4 && foto 06-clic-en-el-aviso-ajustes \
    && raton $(serie "$S" | grep -o '^VENTANAS: avisos: la campana en x=[0-9]*' | tail -1 | grep -o '[0-9]*$') 783 clic && sleep 1.5 && foto 07-campana-lista-de-hoy && teclas '{esc}' && sleep 0.5 && b4=1
fi
apaga
if [ $b4 = 1 ] && hay "$S" "^ACTUALIZAR: vigía: avisado: «Hay 1 actualización» . Hispa-64 0.99.2 (ahora tiene la $VER)" && [ "$(cuantas "$S" "$SIN_AVISO")" = 1 ] \
   && grep -q '^avisado=sistema 0.99.2$' <<< "$(lee_sis ACTUALIZA.AVI)" && [ "$(lee_sis ACTUALIZA.SER | tr -d '\n')" = 102 ]; then
  ok "4. otro día, otra novedad (0.99.2): avisa otra vez (uno); un clic en el aviso abre Ajustes › Actualizaciones (no instala nada); la campana de la barra con la lista de hoy; ACTUALIZA.SER sube a 102"
else ko "4. otra novedad ($b4): $(vig "$S")"; fi

# 5. la firma mala: no avisa, y el registro dice por qué
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PM/64/"
if arranca firma-mala 2026-12-14T13:00:00 0 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: \(MAL\|avisado\|al día\|no se ha podido\|hay\)"; sleep 1; fi
apaga
REG=$(lee_sis ACTUALIZA.REG)
if hay "$S" "^ACTUALIZAR: vigía: MAL: la firma del catálogo no es buena (con las de PRUEBA (no las de la familia): la firma del catálogo no es buena (.*)): no se avisa de nada" && ! hay "$S" "$SIN_AVISO" \
   && grep -q '^2026-12-14 [0-9:]* MAL: la firma del catálogo no es buena' <<< "$REG" && [ "$(lee_sis ACTUALIZA.SER | tr -d '\n')" = 102 ]; then
  ok "5. la firma mala (cambiado después de firmar): sin aviso; en ACTUALIZA.REG: «$(grep 'MAL: la firma' <<< "$REG" | tail -1 | cut -c1-90)…»; la serie (300) no se apunta"
else ko "5. la firma mala: $(vig "$S")"; fi

# 6. una serie más vieja (50 < 102): no avisa, y lo dice
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PV/64/"
if arranca serie-vieja 2026-12-15T14:00:00 0 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: \(MAL\|avisado\|al día\|no se ha podido\|hay\)"; sleep 1; fi
apaga
if hay "$S" "^ACTUALIZAR: vigía: MAL: la serie del catálogo baja (50 < 102): no se avisa de nada" && ! hay "$S" "$SIN_AVISO" \
   && grep -q 'MAL: la serie del catálogo baja (50 < 102)' <<< "$(lee_sis ACTUALIZA.REG)"; then
  ok "6. un catálogo de una serie más vieja (50 < 102, con firma buena y la 0.99.5): sin aviso; «la serie del catálogo baja (50 < 102)», también en el registro"
else ko "6. la serie vieja: $(vig "$S")"; fi

# 7. sin red: con «sinred» (con la red de QEMU puesta), sin tarjeta y con el servidor caído: callado
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PN/64/"
n0=$(wc -l < "$T/c-nueva.txt")
if arranca sinred 2026-12-16T15:00:00 2 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: sin " 90; sleep 25; fi
apaga
S7a=$S
if arranca sintarjeta 2026-12-16T16:00:00 0 -nic none; then espera_vigia "^ACTUALIZAR: vigía: sin " 90; sleep 2; fi
apaga
S7b=$S
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PC/64/"
if arranca caido 2026-12-16T17:00:00 0 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: \(no se ha podido\|MAL\|avisado\|al día\|hay\)"; sleep 1; fi
apaga
if hay "$S7a" "^ACTUALIZAR: vigía: sin tarjetas de red (o arrancado con «sinred»): no se mira" && ! hay "$S7a" "^ACTUALIZAR: vigía: se mira" \
   && hay "$S7b" "^ACTUALIZAR: vigía: sin tarjetas de red (o arrancado con «sinred»): no se mira" \
   && hay "$S" "^ACTUALIZAR: vigía: no se ha podido mirar (no se llega al servidor): callado; otra vez dentro de una hora" \
   && ! hay "$S7a" "$SIN_AVISO" && ! hay "$S7b" "$SIN_AVISO" && ! hay "$S" "$SIN_AVISO" && [ "$(wc -l < "$T/c-nueva.txt")" = "$n0" ]; then
  ok "7. sin red: con «sinred» (y la red de QEMU puesta) ni lo intenta (el servidor no recibe nada); sin tarjeta (-nic none), igual; el servidor caído (un puerto cerrado): «no se ha podido mirar (no se llega al servidor): callado»; ningún aviso"
else ko "7. sin red: $(vig "$S7a") || $(vig "$S7b") || $(vig "$S")"; fi

# 8 a. apagarlo en Ajustes › Actualizaciones: el interruptor, la contraseña de la administradora (ADMIN) y «ACTUALIZAR mirar no»
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PO/64/"
b8a=0
if arranca apaga-en-ajustes 2026-12-19T09:00:00 0 -nic user,model=e1000 && entra; then
  espera_vigia "^ACTUALIZAR: vigía: \(hay [0-9]* (\|avisado\|al día\|MAL\|no se ha podido\)" && sleep 1 \
    && raton 50 783 clic && espera "$S" "^VENTANAS: menú Inicio abierto" 10 && sleep 0.5 && teclas 'actualizaciones' && sleep 1 && teclas '{intro}' \
    && espera "$S" "^VENTANAS: arranca /AJUSTES" 30 && sleep 4 && raton 1021 427 clic \
    && espera "$S" "^AJUSTES: ajustes: mirar cada día si hay actualizaciones: no\|^ajustes: mirar cada día" 10 \
    && espera "$S" "contraseña" 20 && sleep 1.5 && foto 08-apagar-pide-contrasena && teclas "$CLAVE{intro}" \
    && espera "$S" "Mirar cada día si hay actualizaciones: no\.\|mirar cada día si hay actualizaciones: no (lo ha cambiado" 30 \
    && espera "$S" "ajustes: no mirar cada día si hay actualizaciones: \(acabado\|código 0\)" 10 && sleep 2 && foto 09-ajustes-mirar-apagado && b8a=1
fi
apaga
if [ $b8a = 1 ] && [ "$(lee_sis ACTUALIZA.CFG | tr -d '\n')" = "mirar=no" ] && grep -q 'mirar cada día si hay actualizaciones: no (lo ha cambiado el administrador)' <<< "$(lee_sis ACTUALIZA.REG)"; then
  ok "8 a. en Ajustes › Actualizaciones, el interruptor «Mirar cada día si hay actualizaciones»: pide la contraseña de la administradora (ADMIN) y «ACTUALIZAR mirar no» deja mirar=no (y lo apunta en el registro); Ajustes se entera de que ADMIN ha acabado y enseña «No»"
else ko "8 a. apagarlo en Ajustes ($b8a): $(lee_sis ACTUALIZA.CFG) $(serie "$S" | grep -iE 'ajustes|admin|mirar' | tail -5 | cut -c1-100 | paste -sd '|')"; fi

# 8. «Mirar cada día» apagado: no mira nada (el servidor no recibe nada); Ajustes › Actualizaciones lo enseña
[ "$(lee_sis ACTUALIZA.CFG | tr -d '\n')" = "mirar=no" ] || pon_sis ACTUALIZA.CFG "mirar=no
"
n0=$(wc -l < "$T/c-otra.txt")
b8=0
if arranca apagado 2026-12-21T09:00:00 0 -nic user,model=e1000 && entra; then
  espera_vigia "^ACTUALIZAR: vigía: «Mirar cada día si hay actualizaciones» está apagado" 90 && sleep 1 \
    && raton 50 783 clic && espera "$S" "^VENTANAS: menú Inicio abierto" 10 && sleep 0.5 && teclas 'actualizaciones' && sleep 1 && teclas '{intro}' \
    && espera "$S" "^AJUSTES: ajustes: sección Actualizaciones\|^VENTANAS: ventana nueva «Ajustes" 30 && sleep 3 && foto 10-ajustes-al-dia-siguiente && b8=1
fi
apaga
if [ $b8 = 1 ] && hay "$S" "^ACTUALIZAR: vigía: «Mirar cada día si hay actualizaciones» está apagado (Ajustes . Actualizaciones): no se mira" \
   && ! hay "$S" "^ACTUALIZAR: vigía: se mira" && [ "$(wc -l < "$T/c-otra.txt")" = "$n0" ]; then
  ok "8. con «Mirar cada día si hay actualizaciones» apagado (mirar=no): no mira nada (el servidor no recibe nada); Ajustes › Actualizaciones lo enseña (captura)"
else ko "8. apagado ($b8): $(vig "$S") $(serie "$S" | grep -E '^VENTANAS: (menú|arranca)|^AJUSTES' | head -4 | paste -sd '|')"; fi

# 9. encendido otra vez, Ajustes con lo de la última vez (captura)
pon_sis ACTUALIZA.CFG ""
b9=0
if arranca ajustes 2026-12-22T09:00:00 0 -nic user,model=e1000 && entra; then
  espera_vigia "^ACTUALIZAR: vigía: \(avisado\|hay [0-9]* (\|al día\|MAL\|no se ha podido\)" && sleep 2 \
    && raton 50 783 clic && espera "$S" "^VENTANAS: menú Inicio abierto" 10 && sleep 0.5 && teclas 'actualizaciones' && sleep 1 && teclas '{intro}' \
    && espera "$S" "^AJUSTES: ajustes: sección Actualizaciones\|^VENTANAS: ventana nueva «Ajustes" 30 && sleep 3 && foto 11-ajustes-mirar-encendido && b9=1
fi
apaga
if [ $b9 = 1 ] && hay "$S" "^ACTUALIZAR: vigía: hay 1 (sistema 0.99.2), las mismas de las que se avisó" && ! hay "$S" "$SIN_AVISO"; then
  ok "9. encendido otra vez: mira (la 0.99.2, de la que ya se avisó: no se repite; $(serie "$S" | grep -o '^ACTUALIZAR: vigía: \(hay\|avisado\).*' | head -1 | cut -c20-90)); Ajustes con la última vez (captura)"
else ko "9. encendido otra vez ($b9): $(vig "$S")"; fi

# 10. [0.17] un catálogo caducado (con las dos firmas buenas, pero pasado su
# «caduca=» más los 7 días de margen: dentro de 120 días): no avisa, y lo dice
pon_sis ACTUALIZA.URL "http://10.0.2.2:$PO/64/"
F10=$(date -u -d '+120 days' +%Y-%m-%dT09:00:00)
if arranca caducado "$F10" 0 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: \(MAL\|avisado\|al día\|no se ha podido\|hay\)"; sleep 1; fi
apaga
if hay "$S" "^ACTUALIZAR: vigía: MAL: el catálogo no vale (el catálogo caducó hace [0-9]* días): no se avisa de nada" && ! hay "$S" "$SIN_AVISO" \
   && grep -q 'MAL: el catálogo no vale (el catálogo caducó' <<< "$(lee_sis ACTUALIZA.REG)"; then
  ok "10. [0.17] un catálogo caducado (el $F10, con las dos firmas buenas): sin aviso; «$(serie "$S" | grep -o 'MAL: el catálogo no vale.*' | head -1 | cut -c1-80)», también en el registro"
else ko "10. el catálogo caducado: $(vig "$S")"; fi

# 11. [0.17, H17-1] un CATALOGO.FIR con 3 líneas ML-DSA (más de 16 KB, como al
# cambiar de clave): se baja entero y vale (avisa de la 0.99.3)
pon_sis ACTUALIZA.URL "http://10.0.2.2:$P3/64/"
F11=$(date -u -d '+121 days' +%Y-%m-%dT09:00:00)
if arranca tres-firmas "$F11" 0 -nic user,model=e1000; then espera_vigia "^ACTUALIZAR: vigía: \(MAL\|avisado\|al día\|no se ha podido\|hay\)"; sleep 1; fi
apaga
if [ "${FIR3:-0}" -gt 16384 ] && [ "$(grep -c '^mldsa65 ' "$T/c-tres/CATALOGO.FIR")" = 3 ] \
   && hay "$S" "^ACTUALIZAR: vigía: el catálogo, con sus dos firmas buenas (Ed25519 y ML-DSA-65, las de PRUEBA (no las de la familia)): serie 103; el sistema 0.99.3" \
   && ! hay "$S" "pasa del tope"; then
  ok "11. [0.17] un CATALOGO.FIR con 3 líneas ML-DSA ($FIR3 octetos, más de 16 KB): el vigía lo baja entero y vale (serie 103, la 0.99.3)"
else ko "11. CATALOGO.FIR de 3 líneas ML-DSA (${FIR3:-?} octetos): $(vig "$S")"; fi

# el registro entero, para mirarlo
lee_sis ACTUALIZA.REG > "$T/ACTUALIZA.REG.txt"; lee_sis ACTUALIZA.AVI > "$T/ACTUALIZA.AVI.txt"
para_srv
echo "== AVISO DE ACTUALIZAR: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
