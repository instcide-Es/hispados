#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# qemu-latido.sh - (pruebas) se pone en el PATH como «qemu-system-x86_64»
# (pruebas.sh: $T/bin). QEMU 10.2 con KVM en el WSL no vuelca el puerto serie
# al archivo si nadie habla por el monitor (lo vio Claude 2 el 04/12/2026: con
# un «info status» cada 5 s sale todo). Así que añade un segundo monitor por un
# socket, deja un latido que le pregunta cada 5 s y se cambia (exec) por el
# QEMU de verdad: el mismo PID (timeout, kill y pgrep siguen igual).
# QEMU_LATIDO=0: sin latido.
AQUI=$(dirname "$(readlink -f "$0")")
REAL=
IFS=: read -r -a dirs <<< "$PATH"
for d in "${dirs[@]}"; do
  [ -n "$d" ] || continue
  [ "$(readlink -f "$d")" = "$AQUI" ] && continue
  [ "$(readlink -f "$d")" = "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" ] && continue
  if [ -x "$d/qemu-system-x86_64" ] && [ "$(readlink -f "$d/qemu-system-x86_64")" != "$(readlink -f "$0")" ]; then
    REAL=$d/qemu-system-x86_64; break
  fi
done
[ -n "$REAL" ] || { echo "qemu-latido: no encuentro qemu-system-x86_64" >&2; exit 127; }
# sin latido: si se pide, si solo se pregunta (-version, -help...) o sin socat
case " $* " in *" -version "*|*" --version "*|*" -help "*|*" -h "*|*" -machine help "*|*" -cpu help "*|*" -device help "*) exec "$REAL" "$@" ;; esac
if [ "${QEMU_LATIDO:-1}" = 0 ] || ! command -v socat > /dev/null; then exec "$REAL" "$@"; fi
S=$(mktemp -u "${TMPDIR:-/tmp}/qemu-latido.XXXXXX.sock")
yo=$$
(
  exec < /dev/null > /dev/null 2>&1
  # (espera al socket; luego, mientras viva ese QEMU, cada 5 s)
  for _ in $(seq 1 200); do [ -S "$S" ] && break; kill -0 $yo 2> /dev/null || exit 0; sleep 0.1; done
  while kill -0 $yo 2> /dev/null; do
    printf 'info status\n' | timeout 3 socat -t 1 - UNIX-CONNECT:"$S" > /dev/null 2>&1
    sleep 5
  done
  rm -f "$S"
) &
exec "$REAL" "$@" -chardev socket,id=latido,path="$S",server=on,wait=off -mon chardev=latido,mode=readline
