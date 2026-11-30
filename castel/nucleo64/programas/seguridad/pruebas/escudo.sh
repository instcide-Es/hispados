#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/pruebas/escudo.sh [CARPETA]
# Las pruebas del Escudo de Hispa-64 en el anfitrión (los programas son de
# musl, estáticos: corren igual en Linux):
#   1. se hace (hazescudo.sh --anfitrion);
#   2. el motor de Pentium en 64 bits: la base pequeña de prueba
#      (nucleo32/escudo/prueba/hazprueba.py) da lo que tiene que dar
#      (compara.py), y los códigos 0, 1 y 2;
#   3. los casos de la revisión de seguridad de Pentium (FIRMAS.ESC
#      mentirosos, bombas ZIP, PE que dan la vuelta...): ni un fallo ni colgarse;
#   4. la cuarentena: dentro (con los octetos cambiados), la lista, devolver
#      (igual que estaba, y queda permitido) y borrar;
#   5. ESCUDOD sin /dev/escudo (el sondeo): lo que llega a las Descargas de
#      una casa y una memoria USB que aparece, a la cuarentena de su casa,
#      con su aviso y su registro;
#   6. traer las firmas: desde la carpeta de los paquetes de Pentium
#      (/www/hispados/pentium: el catálogo firmado de verdad), por HTTP
#      (un servidor de prueba) y por HTTPS (actualiza.hispados.es: «ya al día»);
#      un catálogo cambiado y uno más viejo, rechazados; con las firmas de
#      ClamAV, el EICAR y lo limpio;
#   7. la ventana (ESCUDO-ANFITRION, so_anfitrion.c): revisar, la ruta
#      escrita con ñ, @ y \, la cuarentena, las opciones; capturas en claro y
#      oscuro (PNG); el contraste de los colores (WCAG: 4,5:1 el texto, 3:1
#      los bordes).
# Acaba con «escudo: N bien, M mal» (y el código 1 si hay algo mal).
# Los procesos de fondo, con setsid; se paran con kill -- -PGID (los suyos).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
ESC=$(cd "$AQUI/../escudo" && pwd)
R=$(cd "$AQUI/../../../../.." && pwd)
T=${1:-/tmp/escudo64-pruebas}
rm -rf "$T"; mkdir -p "$T"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
PGIDS=""
para_todo() { local g; for g in $PGIDS; do [ "$g" -gt 1 ] && kill -- -"$g" 2> /dev/null; done; }
trap para_todo EXIT
CAP=${CAPTURAS:-/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Escudo-64}

echo "== Escudo de Hispa-64 =="
# ---- 1 ----
if "$ESC/hazescudo.sh" "$T/sal" --anfitrion > "$T/haz.txt" 2>&1 && [ -x "$T/sal/ESCUDO" ] && [ -x "$T/sal/ESCUDOD" ]; then
  ok "se hace: ESCUDO ($(stat -c %s "$T/sal/ESCUDO") octetos) y ESCUDOD ($(stat -c %s "$T/sal/ESCUDOD")), estáticos con musl; y ESCUDO-ANFITRION"
else ko "no se hace: $(tail -3 "$T/haz.txt" | paste -sd ' ')"; echo "escudo: $BIEN bien, $MAL mal"; exit 1; fi
S=$T/sal
P=$T/p
python3 -I "$R/castel/nucleo32/escudo/prueba/hazprueba.py" "$P" > /dev/null
export ESCUDO_FIRMAS=$P/FIRMAS ESCUDO_ESTADO=$T/estado ESCUDO_CUARENTENA=$T/cua HOME=$T/casa/ana ESCUDO_CASAS=$T/casa
mkdir -p "$T/estado" "$HOME/Descargas"
printf 'al_momento=si\nantes_ejecutar=si\nzip=si\ncuarentena_sola=si\nactualizar_solo=no\nmax_mb=64\n' > "$T/estado/opciones.txt"
CMP="python3 -I $R/castel/nucleo32/escudo/prueba/compara.py $P/ESPERADO.TXT"
# ---- 2 ----
"$S/ESCUDO" --lista "$P/ARCHIVOS" > "$T/l1.txt" 2>&1; c=$?
if $CMP "$T/l1.txt" > "$T/c1.txt" && [ $c = 1 ]; then
  ok "el motor de Pentium en 64 bits (ESCUDO --lista): $(tail -1 "$T/c1.txt" | sed 's/^compara.py: //') (sumas, cuerpo, lógicas, PE, ZIP dentro de ZIP, limpias e ignoradas); código 1"
else ko "el motor no dice lo que debe (código $c): $(head -4 "$T/c1.txt" | paste -sd ' ')"; fi
"$S/ESCUDO" "$P/ARCHIVOS/LIMPIO.TXT" > /dev/null 2>&1; c0=$?
"$S/ESCUDO" "$P/ARCHIVOS/EICAR.COM" > "$T/e.txt" 2>&1; c1=$?
"$S/ESCUDO" "$T/no-esta" > /dev/null 2>&1; c2=$?
if [ $c0 = 0 ] && [ $c1 = 1 ] && [ $c2 = 2 ] && grep -q '^\[!\] .*EICAR.COM: Eicar-Test-Signature ENCONTRADO$' "$T/e.txt" && grep -q '^\[!\] ESCUDO: 1 archivos revisados' "$T/e.txt"; then
  ok "los códigos: limpio 0, encontrado 1 (con «[!]» y la firma), lo que no está 2"
else ko "los códigos: $c0 $c1 $c2"; fi
# ---- 3 ----
C=$R/castel/nucleo32/escudo/prueba/casos
malos=0; n=0
for f in "$C"/*.ESC "$C"/*.ndb "$C"/*.ldb "$C"/*.zip "$C"/*.exe; do
  n=$((n + 1))
  rm -rf "$T/caso"; mkdir -p "$T/caso"
  case "$f" in
    *.zip|*.exe) ESCUDO_FIRMAS=$P/FIRMAS timeout 60 "$S/ESCUDO" "$f" > "$T/caso.txt" 2>&1; rc=$? ;;
    *) cp "$f" "$T/caso/"; ESCUDO_FIRMAS=$T/caso timeout 60 "$S/ESCUDO" "$P/ARCHIVOS/EICAR.COM" > "$T/caso.txt" 2>&1; rc=$? ;;
  esac
  [ $rc -gt 2 ] && { malos=$((malos + 1)); echo "        $(basename "$f"): $rc $(tail -1 "$T/caso.txt")"; }
done
[ $malos = 0 ] && ok "los $n casos de la revisión de seguridad de Pentium, en 64 bits: ni un fallo, ni colgarse" || ko "$malos de $n casos fallan"
# ---- 4 ----
cp "$P/ARCHIVOS/EICAR.COM" "$HOME/Descargas/juego.com"
cp "$P/ARCHIVOS/EICAR.COM" "$T/eicar.orig"
"$S/ESCUDO" --cuarentena "$HOME/Descargas" > "$T/q1.txt" 2>&1; c=$?
"$S/ESCUDO" --en-cuarentena > "$T/q2.txt" 2>&1
if [ $c = 1 ] && [ ! -e "$HOME/Descargas/juego.com" ] && [ -f "$T/cua/Q0000001.CUA" ] && ! cmp -s "$T/cua/Q0000001.CUA" "$T/eicar.orig" \
   && grep -q "^Q0000001.CUA|$HOME/Descargas/juego.com|Eicar-Test-Signature|20[0-9-]* [0-9:]*|68$" "$T/cua/INDICE.TXT" \
   && grep -q "^  1\. $HOME/Descargas/juego.com: Eicar-Test-Signature" "$T/q2.txt" && grep -q "    en cuarentena" "$T/q1.txt"; then
  ok "a la cuarentena: quitado de su sitio, Q0000001.CUA con los octetos cambiados (XOR 0xA5), el índice (de dónde, la firma, cuándo, 68 octetos) y la lista"
else ko "la cuarentena no va (código $c): $(cat "$T/q1.txt" "$T/q2.txt" | head -5 | paste -sd ' ')"; fi
"$S/ESCUDO" "$T/cua" > /dev/null 2>&1; cq=$?
"$S/ESCUDO" --restaura 1 > "$T/q3.txt" 2>&1; c=$?
"$S/ESCUDO" --lista "$HOME/Descargas/juego.com" > "$T/q4.txt" 2>&1; c4=$?
if [ $cq = 0 ] && [ $c = 0 ] && cmp -s "$HOME/Descargas/juego.com" "$T/eicar.orig" && [ ! -e "$T/cua/Q0000001.CUA" ] && [ $c4 = 0 ] \
   && grep -q "pero permitido (devuelto de la cuarentena)" "$T/q4.txt" && grep -q "^\[OK\] Devuelto a $HOME/Descargas/juego.com" "$T/q3.txt" \
   && [ "$(wc -l < "$HOME/.config/escudo/permitidos.txt")" = 1 ]; then
  ok "lo de la cuarentena no lo «encuentra» nadie (código 0); devolver: igual que estaba (cmp), fuera de la cuarentena, y permitido (ya no se dice como virus)"
else ko "devolver no va ($cq $c $c4): $(cat "$T/q3.txt" "$T/q4.txt" | head -4 | paste -sd ' ')"; fi
cp "$P/ARCHIVOS/SUMA1.BIN" "$HOME/Descargas/otro.bin"
"$S/ESCUDO" --cuarentena "$HOME/Descargas/otro.bin" > /dev/null 2>&1
"$S/ESCUDO" --restaura 7 > "$T/q5.txt" 2>&1; c7=$?
"$S/ESCUDO" --borra 1 > "$T/q6.txt" 2>&1; c=$?
if [ $c7 = 2 ] && [ $c = 0 ] && ! ls "$T/cua"/*.CUA > /dev/null 2>&1 && [ ! -s "$T/cua/INDICE.TXT" ] && grep -q "Borrado para siempre" "$T/q6.txt"; then
  ok "borrar de la cuarentena (y un número que no está: código 2, sin tocar nada)"
else ko "borrar no va ($c7 $c): $(cat "$T/q5.txt" "$T/q6.txt" | paste -sd ' ')"; fi
# ---- 5: ESCUDOD con el sondeo ----
unset ESCUDO_CUARENTENA
mkdir -p "$T/casa/luis/Descargas" "$T/montajes"
cp "$P/ARCHIVOS/LIMPIO.TXT" "$T/casa/luis/Descargas/ya.txt"
ESCUDO_MONTAJES=$T/montajes setsid "$S/ESCUDOD" --sondeo --durante 20 > "$T/d.txt" 2>&1 &
PG=$!; PGIDS="$PGIDS $PG"
sleep 4
cp "$P/ARCHIVOS/EICAR.ZIP" "$T/casa/luis/Descargas/bajado.zip"
cp "$P/ARCHIVOS/LIMPIO.TXT" "$T/casa/luis/Descargas/carta.txt"
mkdir -p "$T/montajes/usb0p1/fotos"
cp "$P/ARCHIVOS/PALABRA.TXT" "$T/montajes/usb0p1/fotos/x.txt"
cp "$P/ARCHIVOS/LIMPIO.TXT" "$T/montajes/usb0p1/leeme.txt"
for _ in $(seq 1 30); do grep -q "usb0p1 revisada" "$T/estado/registro.txt" 2> /dev/null && [ ! -e "$T/casa/luis/Descargas/bajado.zip" ] && break; sleep 0.5; done
kill -- -"$PG" 2> /dev/null; wait "$PG" 2> /dev/null
if [ ! -e "$T/casa/luis/Descargas/bajado.zip" ] && [ -e "$T/casa/luis/Descargas/carta.txt" ] && [ -e "$T/casa/luis/Descargas/ya.txt" ] \
   && grep -q "|$T/casa/luis/Descargas/bajado.zip|Eicar-Test-Signature" "$T/casa/luis/.config/escudo/cuarentena/INDICE.TXT" \
   && grep -q "|$T/casa/luis/Descargas/bajado.zip|Eicar-Test-Signature en prueba/eicar.com|en cuarentena$" "$T/casa/luis/.config/escudo/avisos.txt" \
   && [ ! -e "$T/montajes/usb0p1/fotos/x.txt" ] && [ -e "$T/montajes/usb0p1/leeme.txt" ] \
   && grep -q "|$T/montajes/usb0p1/fotos/x.txt|Hispa.Prueba.Palabra-1|en cuarentena$" "$T/estado/avisos.txt" \
   && grep -q "al momento: una memoria nueva, $T/montajes/usb0p1: se revisa entera" "$T/estado/registro.txt" \
   && grep -q "^ESCUDOD: al momento, mirando cada 3 s" "$T/d.txt"; then
  ok "ESCUDOD sin /dev/escudo: lo bajado a las Descargas de luis (un ZIP con EICAR), a la cuarentena de su casa, con su aviso en su avisos.txt; la memoria USB que aparece, revisada entera (lo malo, a la del sistema); lo limpio y lo de antes, donde estaba"
else ko "ESCUDOD con el sondeo: $(cat "$T/d.txt" | head -6 | paste -sd ' ')"; fi
# ---- 6: traer las firmas ----
PEN=/www/hispados/pentium
if [ -f "$PEN/CATALOGO.FIR" ] && [ -f "$PEN/ESCBASE.HPQ" ]; then
  export ESCUDO_FIRMAS=$T/firmas
  "$S/ESCUDO" --actualiza "$PEN" > "$T/a1.txt" 2>&1; c=$?
  "$S/ESCUDO" --actualiza "$PEN" > "$T/a2.txt" 2>&1; c2=$?
  v=$(cat "$T/a1.txt")
  if [ $c = 0 ] && [ $c2 = 0 ] && grep -q "^\[OK\] ESCUDO: firmas nuevas: escbase [0-9]*, escmes [0-9]*, escdia [0-9]*$" <<< "$v" \
     && grep -q "^\[OK\] ESCUDO: las firmas ya estaban al día$" "$T/a2.txt" && [ -s "$T/firmas/BASE.ESC" ] && [ -s "$T/firmas/MES.ESC" ] && [ -s "$T/firmas/DIA.ESC" ]; then
    ok "traer las firmas de la carpeta de Pentium (el catálogo firmado de verdad, Ed25519 con la clave de la familia; las sumas de cada .HPQ y de cada archivo): $(grep -o 'escbase.*' <<< "$v"); otra vez, «ya estaban al día»"
  else ko "traer las firmas no va ($c $c2): $(cat "$T/a1.txt" "$T/a2.txt" | head -4 | paste -sd ' ')"; fi
  "$S/ESCUDO" --estado > "$T/a3.txt" 2>&1
  "$S/ESCUDO" --lista "$P/ARCHIVOS/EICAR.COM" "$P/ARCHIVOS/LIMPIO.TXT" "$P/ARCHIVOS/EICAR.ZIP" /bin/ls > "$T/a4.txt" 2>&1; c=$?
  if [ $c = 1 ] && grep -q "Firmas .*firmas de ClamAV\|Firmas del .*tienen" "$T/a3.txt" && grep -q "EICAR.COM: Eicar-Test-Signature ENCONTRADO" "$T/a4.txt" \
     && grep -q "LIMPIO.TXT: limpio" "$T/a4.txt" && grep -q "^/bin/ls: limpio" "$T/a4.txt"; then
    ok "con las firmas de ClamAV ($(grep -o 'firmas: [0-9]* por suma, [0-9]* del cuerpo, [0-9]* lógicas' "$T/a3.txt")): EICAR (y dentro del ZIP) encontrado; un texto y /bin/ls, limpios"
  else ko "con las firmas de ClamAV: $(cat "$T/a3.txt" "$T/a4.txt" | head -6 | paste -sd ' ')"; fi
  # un catálogo cambiado (una letra) y uno de serie más baja
  mkdir -p "$T/falso"; cp "$PEN/CATALOGO.FIR" "$T/falso/"; sed 's/Escudo:/Escudo;/' "$PEN/CATALOGO.TXT" > "$T/falso/CATALOGO.TXT"
  ESCUDO_FIRMAS=$T/firmas2 "$S/ESCUDO" --actualiza "$T/falso" > "$T/a5.txt" 2>&1; c=$?
  cp "$T/estado/serie_catalogo.txt" "$T/serie.bak"; echo 99999999999 > "$T/estado/serie_catalogo.txt"
  ESCUDO_FIRMAS=$T/firmas2 "$S/ESCUDO" --actualiza "$PEN" > "$T/a6.txt" 2>&1; c6=$?
  cp "$T/serie.bak" "$T/estado/serie_catalogo.txt"
  if [ $c = 2 ] && [ $c6 = 2 ] && grep -q "la firma del catálogo no es buena" "$T/a5.txt" && grep -q "más viejo que el último visto" "$T/a6.txt" && [ ! -e "$T/firmas2/BASE.ESC" ]; then
    ok "un catálogo con una letra cambiada (la firma no es buena) y uno más viejo que el último visto (la serie): rechazados, sin tocar nada"
  else ko "el catálogo malo o viejo no se rechaza ($c $c6): $(cat "$T/a5.txt" "$T/a6.txt" | paste -sd ' ')"; fi
  # por HTTP, con un servidor de prueba (en su grupo de procesos)
  PU=$((20000 + RANDOM % 20000))
  (cd "$PEN" && exec setsid python3 -I -m http.server "$PU" --bind 127.0.0.1) > "$T/http.txt" 2>&1 &
  PH=$!; PGIDS="$PGIDS $PH"
  for _ in $(seq 1 40); do (echo > /dev/tcp/127.0.0.1/$PU) 2> /dev/null && break; sleep 0.2; done
  rm -f "$T/estado/serie_catalogo.txt"
  ESCUDO_FIRMAS=$T/firmas3 "$S/ESCUDO" --actualiza "http://127.0.0.1:$PU/" > "$T/a7.txt" 2>&1; c=$?
  kill -- -"$PH" 2> /dev/null; wait "$PH" 2> /dev/null
  if [ $c = 0 ] && grep -q "firmas nuevas: escbase" "$T/a7.txt" && cmp -s "$T/firmas/BASE.ESC" "$T/firmas3/BASE.ESC" && cmp -s "$T/firmas/DIA.ESC" "$T/firmas3/DIA.ESC"; then
    ok "por HTTP (un servidor de prueba): las mismas firmas, octeto a octeto"
  else ko "por HTTP no va ($c): $(head -3 "$T/a7.txt" | paste -sd ' ')"; fi
  # del sitio de verdad: HTTPS (BearSSL y las autoridades de siempre); si su
  # certificado no vale para ese nombre, por HTTP (lo que vale es la firma del catálogo)
  if getent hosts actualiza.hispados.es > /dev/null 2>&1; then
    "$S/ESCUDO" --actualiza > "$T/a8.txt" 2>&1; c=$?
    if [ $c = 0 ] && grep -q "ya estaban al día\|firmas nuevas" "$T/a8.txt"; then
      ok "del sitio de verdad (actualiza.hispados.es): $(grep -m1 '^\[OK\] ESCUDO: ' "$T/a8.txt" | sed 's/^\[OK\] ESCUDO: //')$(grep -q 'por HTTPS no' "$T/estado/registro.txt" && echo '; su HTTPS no vale (el certificado es el de *.clicgest.es), así que por HTTP')"
    else ko "por HTTPS no va ($c): $(head -3 "$T/a8.txt" | paste -sd ' ')"; fi
  fi
else echo "  (sin $PEN: no se prueba traer las firmas)"; fi
export ESCUDO_FIRMAS=$P/FIRMAS ESCUDO_CUARENTENA=$T/cua
# ---- 7: la ventana ----
mkdir -p "$T/cap" "$T/teclado/añoñ@x\\y" "$CAP" 2> /dev/null
cp "$P/ARCHIVOS/LIMPIO.TXT" "$T/teclado/añoñ@x\\y/"
cat > "$T/guion1.txt" <<EOF
captura revisar
escribe $T/teclado/añoñ@x\\y
tecla ret
captura ruta
tecla tab
captura cuarentena
clic 100 170
captura elegida
tecla tab
tecla tab
captura opciones
EOF
fallo=""
for tema in claro oscuro; do
  rm -rf "$T/cua"; mkdir -p "$T/cua"
  rm -f "$HOME/Descargas/regalo.txt"; cp "$P/ARCHIVOS/PALABRA.TXT" "$HOME/Descargas/regalo.txt"
  ESCUDO_MONTAJES=$T/montajes OFI_TEMA=$tema OFI_GUION=$T/guion1.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=760x560 timeout 120 "$S/ESCUDO-ANFITRION" --ventana "$HOME/Descargas" > "$T/v-$tema.txt" 2>&1 || fallo="$fallo $tema"
  for c in revisar ruta cuarentena elegida opciones; do
    [ -s "$T/cap/$c.ppm" ] || fallo="$fallo $tema-$c"
    python3 -I - "$T/cap/$c.ppm" "$T/cap/escudo-$tema-$c.png" <<'PY' || fallo="$fallo png"
import struct, sys, zlib
d = open(sys.argv[1], 'rb').read()
p = d.split(b'\n', 3)
an, al = map(int, p[1].split()); px = p[3]
filas = b''.join(b'\0' + px[y * an * 3:(y + 1) * an * 3] for y in range(al))
def tr(t, x): return struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x) & 0xffffffff)
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + tr(b'IHDR', struct.pack('>IIBBBBB', an, al, 8, 2, 0, 0, 0)) + tr(b'IDAT', zlib.compress(filas, 9)) + tr(b'IEND', b''))
PY
    rm -f "$T/cap/$c.ppm"
  done
done
if [ -z "$fallo" ] && grep -q "revisado $T/teclado/añoñ@x\\\\y: 1 archivos" "$T/estado/registro.txt" \
   && grep -q "en cuarentena: $HOME/Descargas/regalo.txt (Hispa.Prueba.Palabra-1)" "$T/estado/registro.txt" \
   && grep -q "ESCUDO: Encontrados 1 (en cuarentena" "$T/v-claro.txt" \
   && python3 -I - "$T/cap/escudo-claro-revisar.png" "$T/cap/escudo-oscuro-revisar.png" <<'PY'
import sys, zlib, struct
def media(f):
    d = open(f, 'rb').read(); i = 8; dat = b''
    while i < len(d):
        n = struct.unpack('>I', d[i:i + 4])[0]; t = d[i + 4:i + 8]
        if t == b'IDAT': dat += d[i + 8:i + 8 + n]
        i += 12 + n
    r = zlib.decompress(dat); return sum(r) / len(r)
sys.exit(0 if media(sys.argv[1]) > 180 and media(sys.argv[2]) < 90 else 1)
PY
then
  cp "$T"/cap/escudo-*.png "$CAP/" 2> /dev/null
  ok "la ventana (claro y oscuro): revisar las Descargas al abrirla (a la cuarentena), la ruta escrita con ñ, @ y \\ (revisada), la cuarentena, elegir, las opciones; $(ls "$T"/cap/escudo-*.png | wc -l) capturas (la clara, clara; la oscura, oscura)$( [ -d "$CAP" ] && echo ", en $CAP")"
else ko "la ventana:$fallo $(tail -3 "$T/v-claro.txt" | paste -sd ' ')"; fi
# el contraste de los colores (tema64.c), como la prueba de los temas de la Oficina 64
cat > "$T/contraste.c" <<'EOF'
#include <stdio.h>
#include "tema64.h"
int main(void)
{
	int i, mal = 0, n = 0;
	for (i = 0; i < 2; i++) {
		const tema64 *t = &temas64[i];
		u32 fondos[3] = { t->fondo, t->fondo2, t->campo };
		u32 textos[5] = { t->tinta, t->tinta_gris, t->bien, t->ojo, t->mal };
		int f, k;
		for (f = 0; f < 3; f++)
			for (k = 0; k < 5; k++, n++)
				if (tema64_contraste(textos[k], fondos[f]) < 450) { mal++; printf("%s: texto %06X sobre %06X: %d\n", t->nombre, textos[k], fondos[f], tema64_contraste(textos[k], fondos[f])); }
		n += 4;
		if (tema64_contraste(t->tinta, t->pulsado) < 450) mal++, printf("%s: tinta sobre pulsado\n", t->nombre);
		if (tema64_contraste(t->sobre_acento, t->acento) < 450) mal++, printf("%s: sobre el acento\n", t->nombre);
		if (tema64_contraste(t->acento, t->campo) < 300) mal++, printf("%s: el acento (borde)\n", t->nombre);
		if (tema64_contraste(t->raya_fuerte, t->campo) < 300) mal++, printf("%s: el borde\n", t->nombre);
	}
	printf("contraste: %d de %d bien\n", n - mal, n);
	return mal != 0;
}
EOF
if gcc -O1 -I"$ESC" -I"$R/castel/nucleo32/oficina/comun" -o "$T/contraste" "$T/contraste.c" "$ESC/tema64.c" 2> "$T/cc.txt" && "$T/contraste" > "$T/contraste.txt"; then
  ok "el contraste (WCAG) de los dos temas: $(tail -1 "$T/contraste.txt" | sed 's/^contraste: //') (el texto, el gris, [OK], [i] y [!] sobre los fondos y el campo: 4,5:1; el acento y los bordes: 3:1)"
else ko "el contraste: $(head -4 "$T/contraste.txt" "$T/cc.txt" 2> /dev/null | paste -sd ' ')"; fi
echo "escudo: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
