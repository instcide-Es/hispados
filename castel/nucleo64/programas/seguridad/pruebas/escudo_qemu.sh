#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/pruebas/escudo_qemu.sh [CARPETA] [NÚCLEO]
# El Escudo dentro de Hispa-64, en QEMU, con el mecanismo de RED.PRB
# (prred64.cas: cada línea, un programa, con el código que se espera):
# ESCUDO --estado, el EICAR encontrado (código 1), un archivo limpio, uno
# bajado a /tmp (con LUA) a la cuarentena, la lista y devolverlo; y ESCUDOD
# unos segundos (con /dev/escudo, si el núcleo lo tiene; si no, el sondeo).
# NÚCLEO: una carpeta con HISPA64.BIN y HISPA64.SIM; si no se da, se hacen
# aquí (ccastel.py y NASM, como pruebas.sh). Acaba con «escudo-qemu: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../../.." && pwd)
C=$(dirname "$N64")
T=${1:-/tmp/escudo64-qemu}
NUC=${2:-}
rm -rf "$T"; mkdir -p "$T/prog"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
echo "== Escudo de Hispa-64, en QEMU =="
if [ -z "$NUC" ]; then
  NUC=$T/nucleo; mkdir -p "$NUC"
  python3 -I "$C/ccastel.py" "$N64/hispa64.cas" -o "$NUC/hispa64.asm" -I "$C/nucleo32" > "$T/comp.txt" 2>&1 \
    && { echo "[map symbols $NUC/hispa64.map]"; cat "$NUC/hispa64.asm"; } > "$NUC/m.asm" && nasm -f bin "$NUC/m.asm" -o "$NUC/HISPA64.BIN" \
    && python3 -I "$N64/simbolos.py" "$NUC/hispa64.map" "$NUC/HISPA64.SIM" || { ko "el núcleo no se hace: $(head -2 "$T/comp.txt")"; echo "escudo-qemu: $BIEN bien, $MAL mal"; exit 1; }
fi
"$N64/programas/seguridad/escudo/hazescudo.sh" "$T/prog" > "$T/haz.txt" 2>&1 || { ko "no se hace ESCUDO"; exit 1; }
R=$(dirname "$C")
cp "$R/build/lua-obj/lua" "$T/prog/LUA" 2> /dev/null || ko "falta LUA (build/lua-obj: hazmusl.sh)"
printf 'X5O!P%%@AP[4\\PZX54(P^)7CC)7}$EICAR-STANDARD-ANTIVIRUS-TEST-FILE!$H+H*' > "$T/EICAR.COM"
cp "$N64/programas/saludo.txt" "$T/SALUDO.TXT"
cat > "$T/ESCPRB.LUA" <<'EOF'
local a = io.open("/EICAR.COM", "rb"); local d = a:read("a"); a:close()
local b = assert(io.open("/tmp/descarga.com", "wb")); b:write(d); b:close()
print("ESCPRB: /tmp/descarga.com escrito, " .. #d .. " octetos")
EOF
cat > "$T/RED.PRB" <<'EOF'
ESCUDO --estado
=1 ESCUDO /EICAR.COM
ESCUDO /SALUDO.TXT
LUA /ESCPRB.LUA
=1 ESCUDO --cuarentena /tmp/descarga.com
ESCUDO --en-cuarentena
ESCUDO --restaura 1
ESCUDO --lista /tmp/descarga.com
ESCUDOD --servicio --durante 4
EOF
M="$NUC/HISPA64.SIM"
for f in ESCUDO ESCUDOD LUA; do [ -f "$T/prog/$f" ] && M="$M,$T/prog/$f"; done
M="$M,$T/EICAR.COM,$T/SALUDO.TXT,$T/ESCPRB.LUA,$T/RED.PRB"
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
# shellcheck disable=SC2086
timeout 300 qemu-system-x86_64 $KV -kernel "$NUC/HISPA64.BIN" -initrd "$M" -append "apagar sinmusl" -display none -serial file:"$T/q.txt" \
  -monitor none -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -m 512 -machine q35 -smp 2 -nic none > /dev/null 2>&1; c=$?
v=$(serie "$T/q.txt")
if [ $c = 85 ] && grep -q "Eicar-Test-Signature ENCONTRADO" <<< "$v" && grep -q "^Programa «ESCUDO /EICAR.COM»: acaba con el código 1, como debe" <<< "$v" \
   && grep -q "^Programa «ESCUDO /SALUDO.TXT»: acaba con el código 0, como debe" <<< "$v" \
   && grep -q "    en cuarentena (se puede devolver" <<< "$v" && grep -q "^  1\. /tmp/descarga.com: Eicar-Test-Signature" <<< "$v" \
   && grep -q "^\[OK\] Devuelto a /tmp/descarga.com" <<< "$v" && grep -q "pero permitido (devuelto de la cuarentena)" <<< "$v" \
   && grep -q "^Programa «ESCUDOD --servicio --durante 4»: acaba con el código 0, como debe" <<< "$v" && ! grep -q "MAL:" <<< "$v"; then
  ok "en Hispa-64 (QEMU): ESCUDO --estado, el EICAR (código 1), lo limpio (0), lo bajado a /tmp a la cuarentena, la lista, devolverlo (y permitido); ESCUDOD: $(grep -o '^ESCUDOD: al momento, [^(;]*' <<< "$v" | head -1 | sed 's/^ESCUDOD: //')"
else ko "en QEMU (código $c): $(grep -E '^Programa|MAL|ESCUDO' <<< "$v" | head -12 | paste -sd '|')"; fi
echo "escudo-qemu: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
