#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/correo/pruebas/hostil/hostil.sh CARPETA
# (AUDITORÍA 0.8.28, CO1 y CO2) Correo contra un SERVIDOR HOSTIL: el arnés de
# las mutaciones de Claude 1 (arnes_red.c, so_fz.c: lo que «dice» el servidor
# sale de un archivo, sin red), en 32 bits (como en Hispa-Pentium) con ASan y
# UBSan, con los casos que encontró:
#   casos/POP3-STAT.BIN          (CO1) «+OK 59652323 ...» en el STAT: la reserva
#                                 de los UIDL (n * 72) daba la vuelta en 32 bits
#   casos/IMAP-LIST-INYECTA.BIN  (CO2) un LIST con un CR/LF en el nombre de una
#                                 carpeta \Sent: metía «permitir_sin_cifrar=si»
#                                 en CUENTAS.INI
# Dice «  OK   ...» o «  FAIL ...» de cada uno (lo lee pruebas_correo.sh).
set -u
AQUI=$(dirname "$(readlink -f "$0")")
C=$(readlink -f "$AQUI/../..")
RAIZ=$(readlink -f "$C/../../..")
O=$(readlink -f "${1:?uso: hostil.sh CARPETA}")
rm -rf "$O"; mkdir -p "$O/obj" "$O/tmp"
SAN="-m32 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer"
mal=0
for c in $(grep -v '^principal$' "$C/FUENTES"); do
	gcc -std=gnu11 $SAN -w -I"$C" -I"$RAIZ/terceros/stb" -c "$C/$c.c" -o "$O/obj/$c.o" >> "$O/cc.txt" 2>&1 || mal=1
done
gcc -std=gnu11 $SAN -w -I"$C" -c "$AQUI/so_fz.c" -o "$O/obj/so_fz.o" >> "$O/cc.txt" 2>&1 || mal=1
W="-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc"
# (el tope de memoria del arnés, 1 GB: para llegar al desborde de CO1, las otras
# dos listas, de n * 4, se tienen que poder reservar: 238 MB cada una)
for m in 1:imap 2:pop3; do
	gcc -std=gnu11 $SAN -w -DFZ_TOPE_MB=1024 -I"$AQUI" -I"$C" -I"$RAIZ/terceros/stb" -DMODO=${m%%:*} "$AQUI/arnes_red.c" "$O"/obj/*.o $W -o "$O/${m##*:}" >> "$O/cc.txt" 2>&1 || mal=1
done
if [ $mal = 1 ]; then echo "  FAIL el arnés del servidor hostil no se compila (¿gcc -m32?): $(grep -m 2 'error' "$O/cc.txt" | tr '\n' ' ')"; exit 1; fi
export ASAN_OPTIONS=detect_leaks=0:allocator_may_return_null=1 UBSAN_OPTIONS=print_stacktrace=1 TMPDIR="$O/tmp"
# (CO1) POP3
timeout 60 "$O/pop3" -r "$AQUI/casos/POP3-STAT.BIN" > "$O/pop3.txt" 2>&1
r=$?
if [ $r = 0 ] && ! grep -q 'Sanitizer\|runtime error' "$O/pop3.txt"; then
	echo "  OK   (auditoría 0.8.28, CO1) POP3 con «+OK 59652323» en el STAT: sin escribir fuera (antes, la reserva de n * 72 daba la vuelta)"
else echo "  FAIL (auditoría 0.8.28, CO1) POP3 con un STAT enorme ($r): $(grep -m 1 'ERROR: AddressSanitizer\|runtime error' "$O/pop3.txt")"; fi
# (CO2) IMAP: lo que queda en CUENTAS.INI
timeout 60 "$O/imap" -r "$AQUI/casos/IMAP-LIST-INYECTA.BIN" > "$O/imap.txt" 2>&1
r=$?
ini=$(find "$O/tmp" -name CUENTAS.INI | head -1)
# (sin CUENTAS.INI: la carpeta con el salto se ha rechazado y no ha habido que guardar nada)
nc=$( [ -n "$ini" ] && grep -c '^\[cuenta' "$ini" || echo 1)
ne=$( [ -n "$ini" ] && grep -c '^entrada=' "$ini" || echo 1)
if [ $r = 0 ] && ! grep -q 'Sanitizer\|runtime error' "$O/imap.txt" && [ "$nc" = 1 ] && [ "$ne" = 1 ] && ! grep -q '^permitir_sin_cifrar=si' "${ini:-/dev/null}"; then
	echo "  OK   (auditoría 0.8.28, CO2) IMAP con un CR/LF en el nombre de una carpeta \\Sent: CUENTAS.INI sigue con su cuenta y su servidor (antes se colaba otra «[cuenta]» con otro servidor)"
else echo "  FAIL (auditoría 0.8.28, CO2) IMAP con un CR/LF en el nombre de una carpeta ($r, ${ini:-sin CUENTAS.INI}: $nc cuentas, $ne entradas): $(grep -m 1 'ERROR: AddressSanitizer\|runtime error' "$O/imap.txt") $(grep '^entrada=\|^\[cuenta\|^permitir' "$ini" 2> /dev/null | tr '\r\n' '  ')"; fi
