#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_foco64.sh PROGRAMAS [CARPETA] - Hispa-64: la prioridad
# del escritorio y del programa con el foco, y ESCRITORIO LATENCIA (rama
# h64-prioridad-foco, docs/64/HISPA-64.md, sección 85), en Hispa-64 de
# verdad: QEMU (q35, por UEFI, la tableta USB, 2 procesadores; KVM si lo
# hay), una imagen con los programas de PROGRAMAS (los de hazlos.sh, con
# PRIOPRB y ESCRITORIO):
#   1. ESCRITORIO LATENCIA nombra al culpable de un parón provocado: PRIOPRB
#      paron 100 (tantos hilos de tiempo real como procesadores, 100 ms, tras
#      una tecla en su ventana): la vuelta más larga, de 80 ms o más,
#      «esperando el procesador (lo tenía PRIOPRB, proceso N)», y la tecla
#      que llegó antes, en «Parón» («una tecla»: nunca cuál). [L-1] Antes,
#      PRIOPRB como «nadie» (65534): BORRA no se puede, y su informe no lleva
#      ni el número de una tecla, ni títulos, ni procesos; su consulta no va
#      al registro;
#   2. un programa que acapara la CPU (PRIOPRB acapara 4: cuatro hilos que no
#      paran) no deja sin respuesta al escritorio: con el ratón moviéndose,
#      p95 de menos de 16 ms y ninguna vuelta de más de 50 ms; y lo mismo con
#      «prueba=sinfoco» (como antes), para dar la cifra;
#   3. la ventana con el foco responde antes: PRIOPRB ritmo (60 cuadros por
#      segundo, como las consolas) con 4 hilos que gastan el procesador: con
#      el foco, menos del 5 % de los cuadros más de 8 ms tarde y su hilo,
#      interactivo; sin el foco (otra ventana lo tiene), normal; y con
#      «prueba=sinfoco», la cifra de antes;
#   4. en la consola, PRIOPRB permisos: setpriority y sched_setscheduler,
#      como uid 0 todo y como «nadie» solo bajar; [revisión de Claude 1]
#      sched_getscheduler, sched_getparam y sched_setparam de otro proceso,
#      el pedido (y como «nadie», a uno de uid 0, EPERM); la 680 op 3 de
#      otro usuario, ESRCH; «ESCRITORIO LATENCIA» sin el escritorio lo dice.
#   (1, [revisión de Claude 1] el registro dice «foco: proceso N», sin el título;
#   y en todo el registro de 1 a 3, con «ventanas=sintitulos», ningún título.)
#   0. [L-1] en el anfitrión, latencia_v.c: una tecla en la pantalla de
#      entrada (secreta) no dice ni la ventana ni el proceso, tampoco con
#      «completo»; una tecla en otra ventana, con «completo», «una tecla en
#      «Bloc» (proceso 43)», y sin él, «una tecla» y ya.
# QEMU, con setsid; se para solo por su grupo (kill -- -PGID); toda espera,
# con plazo. Acaba con «== FOCO: N bien, M mal ==».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "${1:?uso: pruebas_foco64.sh PROGRAMAS [CARPETA]}")
T=${2:-/tmp/hispa64-foco}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
Q=""
para() { [ -n "$Q" ] && kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; Q=""; }
trap para EXIT
fin() { echo "== FOCO: $BIEN bien, $MAL mal =="; [ "$MAL" = 0 ]; exit; }

echo "== Hispa-64: la prioridad del escritorio y del foco, y ESCRITORIO LATENCIA =="
for f in PRIOPRB ESCRITORIO VENTANAS; do
  [ -x "$P/$f" ] || { ko "no está $f en $P (programas/hazventanas.sh)"; fin; }
done
# ---- 0. [L-1] latencia_v.c en el anfitrión: la pantalla de entrada, sin ventana ----
cat > "$T/lat_anf.c" <<'C'
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "latencia_v.h"
static void di(const char *f, ...) { (void)f; }
int main(void)
{
	char r[2048];
	(void)di;
	lat_empieza(); usleep(2000); lat_acaba();
	lat_entrada("una tecla", "Contraseña de Ana", 42, 1);	/* la pantalla de entrada */
	lat_empieza(); usleep(30000); lat_acaba();
	lat_informe(r, sizeof r, 1); printf("secreta: %s\n", r);
	lat_entrada("una tecla", "Bloc", 43, 0);
	lat_empieza(); usleep(60000); lat_acaba();
	lat_informe(r, sizeof r, 1); printf("completo: %s\n", r);
	lat_informe(r, sizeof r, 0); printf("sin: %s\n", r);
	return 0;
}
C
if gcc -O1 -Wall -I"$AQUI/programas/ventanas" "$T/lat_anf.c" "$AQUI/programas/ventanas/latencia_v.c" -o "$T/lat_anf" > "$T/lat_anf.txt" 2>&1 && "$T/lat_anf" > "$T/lat_anf.sal" 2>&1; then
  la=$(grep "^secreta: " "$T/lat_anf.sal"); lb=$(grep "^completo: " "$T/lat_anf.sal"); lc=$(grep "^sin: " "$T/lat_anf.sal")
  if grep -q "llegó antes: una tecla, [0-9,]* ms antes\.$" <<< "$la" && ! grep -q "«\|proceso" <<< "$la" \
     && grep -q "llegó antes: una tecla en «Bloc» (proceso 43), " <<< "$lb" && grep -q "llegó antes: una tecla, " <<< "$lc" && ! grep -q "«\|proceso" <<< "$lc"; then
    ok "[L-1] latencia_v.c: una tecla en la pantalla de entrada, sin ventana ni proceso (también para uid 0); en «Bloc», solo con «completo»"
  else ko "[L-1] latencia_v.c: $(paste -sd '|' "$T/lat_anf.sal" | cut -c1-600)"; fi
else ko "[L-1] latencia_v.c en el anfitrión no compila o no va: $(head -3 "$T/lat_anf.txt" | paste -sd ' ')"; fi

hazimg() {   # CARPETA LÍNEA
  PROGS_DE="$P" nice "$AQUI/imagen.sh" "$1" prueba "$2" > "$1.txt" 2>&1 \
    || { ko "imagen.sh no hace la imagen: $(tail -2 "$1.txt" | paste -sd ' ')"; fin; }
}
# ([revisión de Claude 1] «ventanas=sintitulos»: como un sistema de verdad,
# sin los títulos de las ventanas en el registro; se mira en la parte 1)
hazimg "$T/img" "apagar sinpruebas escribir ordenes ventanas=sintitulos"
hazimg "$T/img-sin" "apagar sinpruebas escribir ordenes prueba=sinfoco ventanas=sintitulos"
# (SIN_KVM=1: sin KVM)
KVM="-cpu max"; [ -w /dev/kvm ] && [ "${SIN_KVM:-0}" != 1 ] && KVM="-enable-kvm -cpu host"

S=""; AN=1280; AL=800; N_ARR=0
arranca() {   # [img|img-sin]: hasta «/> »
  local intento
  # (con KVM en WSL2 cargado, el firmware a veces se queda antes de BdsDxe:
  # si en 60 s no ha empezado a arrancar el disco, otra vez; hasta 6)
  for intento in 1 2 3 4 5 6; do
    S=$T/serie-$((++N_ARR)).txt
    cp "$T/${1:-img}/hispa64.img" "$T/d.img"
    rm -f "$S" "$T/m.sock" "$T/q.sock"; cp $OVMF_V "$T/vars.fd"
    # shellcheck disable=SC2086
    setsid timeout 900 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$T/vars.fd" -drive file="$T/d.img",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
      -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S" \
      -monitor unix:"$T/m.sock",server,nowait -qmp unix:"$T/q.sock",server,nowait -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
    Q=$!
    if espera "BdsDxe: starting" 60; then break; fi
    echo "  (el firmware no arranca el disco: otra vez, $intento)"
    para
  done
  espera "^/> " "${PLAZO_ARRANQUE:-300}" || return 1
  sleep 1
}
escritorio() {   # PROGRAMAS: VENTANAS con ellos, hasta «en marcha»
  teclas "VENTANAS $1{intro}"
  espera "^VENTANAS: en marcha" 60 || return 1
}
cuantas() { serie "$S" | grep -c -- "$1"; }
espera() {   # PATRÓN SEGUNDOS [VECES]
  local i
  for i in $(seq 1 $(( $2 * 5 ))); do [ "$(cuantas "$1")" -ge "${3:-1}" ] && return 0; sleep 0.2; done
  return 1
}
teclas() { python3 -I "$AQUI/programas/teclas.py" "$T/m.sock" "$@" 2> /dev/null; sleep 0.3; }
mueve() {   # SEGUNDOS: el ratón (la tableta) de un lado a otro, cada 50 ms
  python3 -I - "$T/q.sock" "$1" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.settimeout(10); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
hasta = time.time() + float(sys.argv[2]); k = 0
while time.time() < hasta:
    k += 1
    x = 8000 + (k * 997) % 16000; y = 6000 + (k * 613) % 14000
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": [
        {"type": "abs", "data": {"axis": "x", "value": x}}, {"type": "abs", "data": {"axis": "y", "value": y}}]}}) + '\n'); f.flush(); f.readline()
    time.sleep(0.05)
PY
}
lat() { serie "$S" | grep "^ESCRITORIO LATENCIA: " | tail -1; }

# ---- 1. el parón provocado: ESCRITORIO LATENCIA nombra a PRIOPRB ----
if arranca && escritorio "PRIOPRB=paron=100"; then
  b=1
  espera "^prioprb: parón: lista" 60 || { b=0; echo "  (1: PRIOPRB no llega a «lista»)"; }
  sleep 1; teclas 'a'
  espera "^prioprb: parón: hecho" 30 || { b=0; echo "  (1: el parón no acaba)"; }
  # (la primera es la de «BORRA», de antes del parón)
  espera "^ESCRITORIO LATENCIA: " 30 2 || { b=0; echo "  (1: ESCRITORIO LATENCIA no contesta)"; }
  L=$(lat)
  ms=$(sed -n 's/.*La más larga (\([0-9]*\),[0-9] ms).*/\1/p' <<< "$L")
  if [ $b = 1 ] && [ "${ms:-0}" -ge 80 ] && grep -q "esperando el procesador [0-9,]* ms (lo tenía PRIOPRB, proceso [0-9]*)" <<< "$L" \
     && grep -q "una tecla en «Parón» (proceso [0-9]*)" <<< "$L" && serie "$S" | grep -q "^VENTANAS: latencia: ESCRITORIO LATENCIA" && ! serie "$S" | grep -q "la tecla [0-9]"; then
    ok "un parón provocado (PRIOPRB paron 100: hilos de tiempo real en todos los procesadores): ESCRITORIO LATENCIA lo nombra: «$(cut -c1-400 <<< "$L")»"
  else ko "el parón provocado: «$L» $(serie "$S" | grep -E '^prioprb:' | tail -3 | paste -sd '|')"; fi
  # [L-1] PRIOPRB como «nadie»: ni BORRA, ni la tecla, ni títulos, ni procesos, ni registro
  N=$(serie "$S" | grep "^prioprb: nadie: ESCRITORIO LATENCIA: " | tail -1)
  if serie "$S" | grep -q "^prioprb: nadie: borra: ESCRITORIO: BORRA, solo como administrador (uid 0)$" && [ -n "$N" ] \
     && grep -q "esperando el procesador [0-9,]* ms (lo tenía otro proceso)" <<< "$N" && grep -Eq "(llegó antes|durante la vuelta llegó): una tecla[.,]" <<< "$N" \
     && ! grep -q "tecla [0-9]\|«\|proceso [0-9]\|PRIOPRB" <<< "$N" && [ "$(serie "$S" | grep -c '^VENTANAS: latencia: ESCRITORIO LATENCIA')" = 2 ]; then
    ok "[L-1] como «nadie»: BORRA no («ESCRITORIO: BORRA, solo como administrador (uid 0)»), el parón sigue ahí; su informe sin la tecla, sin títulos y sin procesos, y no va al registro: «$(cut -c1-300 <<< "${N#prioprb: nadie: }")»"
  else ko "[L-1] como «nadie»: «$N» $(serie "$S" | grep '^prioprb: nadie: borra' | head -1); al registro: $(serie "$S" | grep -c '^VENTANAS: latencia: ESCRITORIO LATENCIA')"; fi
  serie "$S" | grep -q "^VENTANAS: prioridad: el escritorio, interactiva" \
    && pp=$(sed -n 's/.*una tecla en «Parón» (proceso \([0-9]*\)).*/\1/p' <<< "$L") && [ -n "$pp" ] \
    && serie "$S" | grep -q "^VENTANAS: foco: proceso $pp, prioridad interactiva" && ! serie "$S" | grep -q "^VENTANAS: foco: «" \
    && ok "VENTANAS, interactiva; y la ventana con el foco («Parón», el proceso $pp), su hilo principal interactivo; en el registro, «foco: proceso $pp», sin el título" \
    || ko "la prioridad del escritorio o del foco: $(serie "$S" | grep -E '^VENTANAS: (prioridad|foco):' | head -3 | paste -sd '|')"
  para
else ko "no llega al escritorio: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi

# ---- 2. un programa que acapara la CPU no deja sin respuesta al escritorio ----
acapara() {   # img|img-sin: deja en L el informe de mientras acaparaba
  L=""
  if arranca "$1" && escritorio "PRIOPRB=acapara=4=8"; then
    espera "^prioprb: acapara: 4 hilos" 60 && { sleep 0.5; mueve 7; }
    espera "^prioprb: acapara: fin" 30 && espera "^ESCRITORIO LATENCIA: " 30 2
    L=$(lat)
  fi
  para
}
p95() { sed -n 's/.*; p95 \([0-9]*\) ms;.*/\1/p' <<< "$1"; }
m50() { sed -n 's/.*de más de 50 ms: \([0-9]*\)\..*/\1/p' <<< "$1"; }
acapara img; LC=$L
acapara img-sin; LS=$L
echo "  (con la prioridad: «$(cut -c1-300 <<< "$LC")»)"
echo "  (sin ella, prueba=sinfoco: «$(cut -c1-300 <<< "$LS")»)"
if [ -n "$(p95 "$LC")" ] && [ "$(p95 "$LC")" -lt 16 ] && [ "$(m50 "$LC")" = 0 ] && ! grep -q "^ESCRITORIO LATENCIA: [0-9] vueltas" <<< "$LC"; then
  ok "con PRIOPRB acapara 4 (4 hilos que no paran, 2 procesadores) y el ratón moviéndose, el escritorio responde: p95 $(p95 "$LC") ms, $(m50 "$LC") vueltas de más de 50 ms (sin la prioridad: p95 $(p95 "$LS") ms, $(m50 "$LS") de más de 50 ms)"
else ko "el escritorio con un programa que acapara la CPU: «$LC»"; fi

# ---- 3. la ventana con el foco responde antes ----
ritmo() {   # img|img-sin «PROGRAMAS»: deja en R la línea de PRIOPRB ritmo
  R=""
  if arranca "$1" && escritorio "$2"; then
    espera "^prioprb: ritmo: [0-9]* cuadros" 90
    R=$(serie "$S" | grep "^prioprb: ritmo: [0-9]* cuadros" | tail -1)
  fi
  para
}
tarde() { sed -n 's/.*tarde (\([0-9]*\),\([0-9]\) %).*/\1\2/p' <<< "$1"; }   # (en décimas)
ritmo img "PRIOPRB=acapara=4=30 PRIOPRB=ritmo=6"; RC=$R
ritmo img "PRIOPRB=acapara=4=30 PRIOPRB=ritmo=6=tarde PRIOPRB=quieta"; RS=$R
ritmo img-sin "PRIOPRB=acapara=4=30 PRIOPRB=ritmo=6"; RA=$R
echo "  (con el foco: «$RC»)"
echo "  (sin el foco: «$RS»)"
echo "  (con el foco y prueba=sinfoco, como antes: «$RA»)"
if [ -n "$(tarde "$RC")" ] && [ "$(tarde "$RC")" -lt 50 ] && grep -q "con el foco; prioridad 1$" <<< "$RC"; then
  ok "con 4 hilos que gastan el procesador, la ventana con el foco (interactiva) responde: $(tarde "$RC" | sed 's/\(.\)$/,\1/') % de los cuadros más de 8 ms tarde (como antes, sin la prioridad: $(tarde "$RA" | sed 's/\(.\)$/,\1/') %)"
else ko "la ventana con el foco: «$RC»"; fi
if grep -q "sin el foco; prioridad 2$" <<< "$RS"; then
  ok "al perder el foco (otra ventana lo tiene), su hilo vuelve a normal: $(tarde "$RS" | sed 's/\(.\)$/,\1/') % tarde"
else ko "la ventana sin el foco: «$RS»"; fi

# ---- [revisión de Claude 1] en todo el registro de las sesiones de 1 a 3 (con
# «ventanas=sintitulos»), VENTANAS no escribe ni un título: ni «Parón», ni «Ritmo», ni
# «Quieta» (solo el proceso); y VENTANAS dice que va sin ellos ----
nv=0; nt=0; ns=0
for f in "$T"/serie-*.txt; do
  v=$(serie "$f")
  grep -q "^VENTANAS: en marcha" <<< "$v" || continue
  nv=$((nv + 1))
  grep -q "^VENTANAS: registro: sin los títulos de las ventanas" <<< "$v" && ns=$((ns + 1))
  nt=$((nt + $(grep -c "^VENTANAS: .*\(Parón\|Ritmo\|Quieta\)" <<< "$v")))
done
if [ "$nv" -ge 5 ] && [ "$ns" = "$nv" ] && [ "$nt" = 0 ]; then
  ok "[revisión de Claude 1] en el registro de las $nv sesiones con el escritorio, ni un título de ventana («Parón», «Ritmo», «Quieta»): «VENTANAS: registro: sin los títulos de las ventanas»"
else ko "[revisión de Claude 1] títulos en el registro: $nv sesiones, $ns sin títulos, $nt líneas con un título: $(for f in "$T"/serie-*.txt; do serie "$f" | grep "^VENTANAS: .*\(Parón\|Ritmo\|Quieta\)"; done | head -3 | paste -sd '|' | cut -c1-300)"; fi

# ---- 4. en la consola: los permisos; ESCRITORIO LATENCIA sin el escritorio ----
if arranca; then
  teclas 'PRIOPRB permisos{intro}'
  espera "^prioprb: permisos: [0-9]* bien, [0-9]* mal" 60
  if serie "$S" | grep -q "^prioprb: permisos: [0-9]* bien, 0 mal"; then
    ok "setpriority y sched_setscheduler: $(serie "$S" | grep '^prioprb: permisos: [0-9]* bien' | tail -1 | sed 's/^prioprb: permisos: //') (uid 0, todo; «nadie», solo bajar; la 680, solo el escritorio)"
  else ko "los permisos: $(serie "$S" | grep '^prioprb: permisos: MAL' | head -4 | paste -sd '|')"; fi
  teclas 'ESCRITORIO LATENCIA{intro}'
  espera "^ESCRITORIO: no está el escritorio" 30 \
    && ok "ESCRITORIO LATENCIA sin el escritorio: «ESCRITORIO: no está el escritorio (VENTANAS)»" \
    || ko "ESCRITORIO LATENCIA sin el escritorio: $(serie "$S" | tail -3 | paste -sd '|')"
  para
else ko "no arranca: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi
fin
