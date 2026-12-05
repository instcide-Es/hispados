#!/bin/bash
# tests/acpi/monton.sh - (auditoría 05/12/2026) el montón del núcleo ACPI
# (acpi/nucleo/base.c: mem_pide/mem_suelta), en el anfitrión, en 32 bits:
# dos trozos libres seguidos, la ronda en el segundo, una petición que no cabe
# en ninguna parte (la segunda pasada junta los dos y se traga el de la ronda)
# y luego dos pequeñas: no pueden darse la misma memoria. Antes, la ronda se
# quedaba en una cabecera vieja dentro del trozo libre y las dos se solapaban.
# Uso: tests/acpi/monton.sh [base.c]   (sale 0 si va bien)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/../.."
BASE=${1:-acpi/nucleo/base.c}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
python3 -I - "$BASE" "$T/m.c" <<'PY'
import sys
src = open(sys.argv[1], encoding='utf-8').read()
m = src[src.index('/* ---- memoria'):src.index('/* ---- el registro')]
open(sys.argv[2], 'w').write('#include <stdio.h>\n#include <stdint.h>\ntypedef uint32_t u32;\ntypedef uintptr_t uptr;\n'
                             '#define reg(...) printf(__VA_ARGS__)\n' + m)
PY
cat > $T/p.c <<'EOF'
#include "m.c"
static unsigned char mem[65536] __attribute__((aligned(8)));
int main(void)
{
	mem_inicia(mem, 4096);
	char *a = mem_pide(100), *b = mem_pide(100), *c = mem_pide(100), *d = mem_pide(3752);
	(void)c; (void)d;
	mem_suelta(a);
	mem_suelta(b);
	m_ronda = (struct trozo *)b - 1;	/* la ronda, en el segundo libre */
	void *x = mem_pide(5000);		/* no cabe: falla */
	char *p = mem_pide(16), *q = mem_pide(150);
	int mal = x || !p || !q || (p < q + 150 && q < p + 16);
	printf("%s: p=%ld q=%ld\n", mal ? "MAL" : "bien", p ? (long)(p - (char *)mem) : -1L, q ? (long)(q - (char *)mem) : -1L);
	return mal;
}
EOF
if ! gcc -m32 -O0 -w -o $T/p $T/p.c 2> $T/cc.txt; then echo "  (sin gcc -m32: se salta)"; cat $T/cc.txt | head -3; exit 0; fi
echo "== el montón del núcleo ACPI ($BASE) =="
if $T/p > $T/o.txt; then echo "  OK   tras una petición que no cabe, dos pequeñas no se solapan ($(cat $T/o.txt))"; exit 0
else echo "  FAIL dos reservas sobre la misma memoria ($(cat $T/o.txt))"; exit 1; fi
