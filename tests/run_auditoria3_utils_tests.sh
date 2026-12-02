#!/bin/bash
# Auditoría del 02/12/2026, utilidades de Hispa-DOS: FORMAT con una opción
# que empieza por A (/AYUDA) ya no es /AUTOTEST (que no pregunta): antes,
# «FORMAT B: /AYUDA» borraba el disquete sin preguntar.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
Q="qemu-system-i386 -display none -serial stdio -monitor none -parallel none"
conv() { tr -d '\r' < "$1" | iconv -f CP437 -t UTF-8 -c > "$1.txt"; }
show() { if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for f in "$@"; do echo "--- $f ---"; cat "$f.txt"; done; fi; }
mformat -C -i $T/b.img -f 1440 ::
printf 'no se borra' > $T/GUARDA.TXT
mcopy -i $T/b.img $T/GUARDA.TXT ::
cp "$IMG" $T/f.img
{ sleep 6; printf 'A:\\HISPADOS\\FORMATEA B: /AYUDA\r'; sleep 25; printf 'ECHO fin-utils\r'; sleep 2; } |
  timeout 60 $Q -drive file=$T/f.img,format=raw,if=floppy,index=0 -drive file=$T/b.img,format=raw,if=floppy,index=1 \
      -boot a -no-reboot > $T/l1 2>&1
conv $T/l1
echo "== Hispa-DOS, auditoría del 02/12: FORMAT B: /AYUDA =="
v=$(mtype -i $T/b.img ::GUARDA.TXT 2>/dev/null)
if [ "$v" = "no se borra" ]; then echo "  OK   FORMATEA B: /AYUDA no ha formateado (GUARDA.TXT sigue)"; else echo "  FAIL FORMATEA B: /AYUDA ha formateado el disquete sin preguntar"; fail=1; fi
if grep -qF "fin-utils" $T/l1.txt; then echo "  OK   y se sigue"; else echo "  FAIL no se sigue"; fail=1; fi
show $T/l1
exit $fail
