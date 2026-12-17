#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/equipo/pruebas_anfitrion.sh CARPETA - Hispa-64,
# [h64-archivos]: ARCHIVOS y AJUSTES en Linux (con ASan y UBSan), con la
# ventana de mentira de la oficina (comun/so_anfitrion.c: un guion de
# sucesos y capturas): una casa y dos «volúmenes» de mentira (EQUIPO_RAIZ),
# y lo que queda en el disco, comprobado. Deja las capturas en
# CARPETA/capturas (claro y oscuro). Dice «anfitrión: N bien, M mal» al final.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=$(mkdir -p "$1" && cd "$1" && pwd)
B=0; M=0
ok() { echo "  bien: $*"; B=$((B + 1)); }
ko() { echo "  MAL:  $*"; M=$((M + 1)); }
"$AQUI/hazequipo.sh" --anfitrion "$T/bin" asan > "$T/haz.txt" 2>&1 || { echo "  MAL:  no se compila: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "anfitrión: 0 bien, 1 mal"; exit 1; }
CAP=$T/capturas; mkdir -p "$CAP"
datos() {   # CARPETA: la casa (Documentos, Imágenes...) y la raíz con sata0p1 y usb0p1
  local D=$1
  rm -rf "$D"; mkdir -p "$D/casa/Documentos/Cartas" "$D/casa/Descargas" "$D/casa/Imágenes" "$D/casa/Música" "$D/raiz/usb0p1/Fotos" "$D/raiz/sata0p1"
  printf 'Querida familia: ¡qué pingüino!\n' > "$D/casa/Documentos/Cartas/carta a la familia.txt"
  printf 'Nombre;Cuota\nAna;20\n' > "$D/casa/Documentos/cuotas.csv"
  head -c 30000 /dev/zero > "$D/casa/Documentos/informe.odt"; head -c 80000 /dev/zero > "$D/casa/Documentos/manual.pdf"
  for i in 1 2 10; do echo "nota $i" > "$D/casa/Documentos/nota $i.txt"; done
  python3 -I -c "import zlib,struct,sys
for n,(w,h) in zip(sys.argv[1:],((64,48),(30,50),(80,60))):
  raw=b''.join(b'\0'+b''.join(bytes([x*3%256,y*4%256,(x+y)%256]) for x in range(w)) for y in range(h))
  c=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
  open(n,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))" \
    "$D/casa/Imágenes/playa.png" "$D/casa/Imágenes/torre.png" "$D/casa/Imágenes/jardín.png"
  cp "$D/casa/Imágenes/playa.png" "$D/raiz/usb0p1/Fotos/vacaciones.png"
  echo KINGSTON > "$D/raiz/usb0p1/.etiqueta"; echo DATOS > "$D/raiz/sata0p1/.etiqueta"
}
corre() {   # PROGRAMA TEMA GUION SALIDA [ARGUMENTO]
  local W=$T/w
  HOME=$W/casa EQUIPO_RAIZ=$W/raiz EQUIPO_ESPERA=1 AJUSTES_PROGRAMAS=$T/progs OFI_TEMA=$2 OFI_VENTANA=1280x800 OFI_GUION=$3 OFI_CAPTURAS=$CAP \
    timeout 120 "$T/bin/$1" ${5:+"$5"} > "$4" 2>&1
}
# ---- ARCHIVOS: lo de cada día ----
datos "$T/w"
cat > "$T/g1.txt" << 'EOF'
captura equipo-documentos-claro
tecla ctrl-3
arrastra 300 267 300 153
tecla ctrl-1
tecla mayus-ctrl-n
escribe Facturas 2026
tecla ret
escribe cuo
tecla tab ctrl-c esc
escribe fact
tecla tab ret
tecla ctrl-v
tecla retro
escribe nota 1
tecla tab supr
tecla ctrl-z
tecla esc
escribe nota 2
tecla tab supr
tecla esc
tecla ctrl-l
escribe papelera
tecla ret
captura equipo-papelera-claro
tecla mayus-f10
elige 0
tecla ctrl-l
escribe ~
tecla ret
tecla ctrl-f
escribe nota
tecla ret
captura equipo-buscar-claro
tecla ctrl-l
escribe equipo
tecla ret
tecla fin
tecla ctrl-e
captura equipo-expulsado-claro
EOF
corre equipo claro "$T/g1.txt" "$T/s1.txt" "$T/w/casa/Documentos"
S=$(cat "$T/s1.txt")
W=$T/w
if grep -q "^equipo: renombrado «.*/Carpeta nueva» → «.*/Facturas 2026»$" <<< "$S" && [ -f "$W/casa/Documentos/Facturas 2026/cuotas.csv" ] \
   && grep -q "^equipo: hecho: Copiando (bien; 1 de 1, 20 octetos; 0 errores)$" <<< "$S"; then
  ok "carpeta nueva con el nombre escrito (Ctrl+Mayús+N), buscar al escribir, Ctrl+C y Ctrl+V a otra carpeta"
else ko "carpeta nueva / copiar: $(grep -E 'renombrado|hecho' <<< "$S" | paste -sd '|')"; fi
if grep -q "^equipo: aviso: Deshecho: 1 vuelve de la Papelera.$" <<< "$S" && [ -f "$W/casa/Documentos/nota 1.txt" ] \
   && grep -q "^equipo: hecho: Restaurando (bien; 1 de 1" <<< "$S" && [ -f "$W/casa/Documentos/nota 2.txt" ] \
   && [ -z "$(ls -A "$W/casa/.local/share/Trash/files")" ] && [ -z "$(ls -A "$W/casa/.local/share/Trash/info")" ]; then
  ok "la Papelera de freedesktop (.local/share/Trash, con su .trashinfo): Supr, Ctrl+Z, y restaurar desde la Papelera (Mayús+F10)"
else ko "la Papelera: $(grep -E 'Papelera|Restaurando|Deshecho' <<< "$S" | paste -sd '|')"; fi
if grep -q "^equipo: suelta (mover)$" <<< "$S" && [ -f "$W/casa/Documentos/Cartas/manual.pdf" ] && [ ! -e "$W/casa/Documentos/manual.pdf" ]; then
  ok "arrastrar y soltar en una carpeta (el mismo disco: se mueve)"
else ko "arrastrar: $(grep -E 'arrastra|suelta|Moviendo' <<< "$S" | paste -sd '|')"; fi
if grep -q "^equipo: buscar «nota»: 3 hallados (" <<< "$S"; then ok "buscar en las carpetas de dentro (Intro en Buscar): 3 hallados"
else ko "buscar: $(grep -E 'busca' <<< "$S" | paste -sd '|')"; fi
if grep -q "^equipo: expulsado $W/raiz/usb0p1$" <<< "$S" && [ -d "$W/raiz/.expulsado-usb0p1" ] && grep -q "^equipo: se ha ido $W/raiz/usb0p1 (KINGSTON)$" <<< "$S"; then
  ok "Equipo y Ctrl+E: la memoria expulsada (y se va de la lista)"
else ko "expulsar: $(grep -E 'expuls|se ha ido' <<< "$S" | paste -sd '|')"; fi
grep -q "ERROR: AddressSanitizer\|runtime error\|LeakSanitizer" "$T/s1.txt" && ko "ASan o UBSan en ARCHIVOS: $(grep -m2 'ERROR\|runtime error' "$T/s1.txt" | paste -sd '|')" || ok "ARCHIVOS sin quejas de ASan, UBSan ni fugas"
# ---- ARCHIVOS: a otro disco, la vista previa, oscuro ----
datos "$T/w"
cat > "$T/g2.txt" << 'EOF'
tecla ctrl-3
arrastra 300 229 110 497
tecla ctrl-1
captura equipo-documentos-oscuro
tecla ctrl-l
escribe ~/Imágenes
tecla ret
tecla espacio der
captura equipo-previa-oscuro
tecla ctrl-l
escribe equipo
tecla ret
captura equipo-equipo-oscuro
EOF
corre equipo oscuro "$T/g2.txt" "$T/s2.txt" "$T/w/casa/Documentos"
S=$(cat "$T/s2.txt")
if grep -q "^equipo: suelta (copiar)$" <<< "$S" && [ -f "$W/raiz/usb0p1/informe.odt" ] && [ -f "$W/casa/Documentos/informe.odt" ]; then
  ok "arrastrar a la memoria de la barra lateral (otro disco: se copia)"
else ko "arrastrar a la memoria: $(grep -E 'suelta|Copiando' <<< "$S" | paste -sd '|')"; fi
grep -q "ERROR: AddressSanitizer\|runtime error\|LeakSanitizer" "$T/s2.txt" && ko "ASan en ARCHIVOS (oscuro): $(grep -m2 'ERROR\|runtime error' "$T/s2.txt" | paste -sd '|')" || ok "ARCHIVOS en oscuro, sin quejas de ASan"
# ---- [h64-ext4] las particiones de Linux que no se pueden leer (cifradas, LVM): en Equipo, con su porqué; no se abren ----
datos "$T/w"
printf 'sata0p3|cifrado (LUKS): no se puede leer|250059350016\nnvme0p3|LVM de Linux: no se puede leer|64000000000\n' > "$T/w/raiz/.linux-sin-leer"
cat > "$T/g2b.txt" << 'EOF'
tecla ctrl-l
escribe equipo
tecla ret
captura equipo-linux-sin-leer
tecla inicio
tecla ret
tecla inicio
tecla der
tecla der
tecla ret
EOF
corre equipo claro "$T/g2b.txt" "$T/s2b.txt"
S=$(cat "$T/s2b.txt")
if grep -q "^equipo: lista (Equipo, 4 elementos)$" <<< "$S" && grep -q "^equipo: aviso: Esta partición (sata0p3) es de Linux y aquí no se puede abrir: cifrado (LUKS): no se puede leer.$" <<< "$S" \
   && grep -q "^equipo: aviso: Esta partición (nvme0p3) es de Linux y aquí no se puede abrir: LVM de Linux: no se puede leer.$" <<< "$S" \
   && [ "$(grep -c '^equipo: lista (/' <<< "$S")" = 1 ] && ! grep -q "ERROR: AddressSanitizer\|runtime error\|LeakSanitizer" <<< "$S"; then
  ok "[h64-ext4] Equipo enseña las particiones de Linux que no se pueden leer (LUKS, LVM) con su porqué, y al abrirlas lo dice en vez de entrar"
else ko "[h64-ext4] las particiones de Linux que no se pueden leer: $(grep -E '^equipo: (aviso|lista)|ERROR|runtime' <<< "$S" | head -6 | paste -sd '|' | cut -c1-500)"; fi
# ---- AJUSTES ----
mkdir -p "$T/progs"
cat > "$T/progs/USUARIOS" << 'EOF'
#!/bin/sh
if [ "$1" = clave ]; then read a; read b; read c; printf '%s|%s|%s\n' "$a" "$b" "$c" > "$(dirname "$0")/clave.txt"; [ "$a" = vieja ] && exit 0; exit 1; fi
echo "2 usuarios:"
echo "  carlos               uid 1000, administrador, «Carlos», con contraseña"
echo "  ana                  uid 1001, «Ana María», con contraseña"
EOF
chmod +x "$T/progs/USUARIOS"; rm -f "$T/progs/clave.txt"
cat > "$T/g3.txt" << 'EOF'
captura ajustes-pantalla-claro
tecla abajo abajo abajo
captura ajustes-fecha-claro
tecla abajo
tecla tab ret
escribe ñandú@€\x
tecla esc esc
tecla abajo
tecla tab ret
escribe vieja
tecla tab
escribe ñandú@1
tecla tab
escribe ñandú@1
tecla tab ret
captura ajustes-usuarios-claro
tecla ctrl-f
escribe oscu
tecla tab der
captura ajustes-buscar-oscuro
EOF
datos "$T/w"
corre ajustes claro "$T/g3.txt" "$T/s3.txt"
S=$(cat "$T/s3.txt")
if grep -q "^ajustes: probar el teclado: «ñandú@€\\\\x»$" <<< "$S"; then ok "AJUSTES › Teclado: lo escrito con ñ, @, € y \\ sale tal cual"
else ko "teclado: $(grep 'teclado' <<< "$S" | tail -1)"; fi
if grep -q "^ajustes: USUARIOS clave: código 0$" <<< "$S" && [ "$(cat "$T/progs/clave.txt" 2> /dev/null)" = "vieja|ñandú@1|ñandú@1" ] && grep -q "^ajustes: aviso: Contraseña cambiada.$" <<< "$S"; then
  ok "AJUSTES › Usuarios: la lista de USUARIOS y «Cambiar mi contraseña» (los campos con puntos; USUARIOS clave por su entrada)"
else ko "contraseña: $(grep -E 'clave|aviso' <<< "$S" | paste -sd '|')"; fi
if grep -q "^ajustes: busca «oscu»$" <<< "$S" && grep -q "^ajustes: tema oscuro$" <<< "$S" && grep -q "^tema=oscuro$" "$W/casa/.config/oficina/ajustes.txt" 2> /dev/null; then
  ok "AJUSTES › Buscar «oscu»: sale «Aspecto»; con las flechas, oscuro (se guarda en ~/.config/oficina/ajustes.txt, el de la Oficina 64)"
else ko "buscar y tema: $(grep -E 'busca|tema' <<< "$S" | paste -sd '|')"; fi
grep -q "ERROR: AddressSanitizer\|runtime error\|LeakSanitizer" "$T/s3.txt" && ko "ASan en AJUSTES: $(grep -m2 'ERROR\|runtime error' "$T/s3.txt" | paste -sd '|')" || ok "AJUSTES sin quejas de ASan, UBSan ni fugas"
for f in "$CAP"/*.ppm; do [ -f "$f" ] && convert "$f" "${f%.ppm}.png" 2> /dev/null && rm -f "$f"; done
echo "anfitrión: $B bien, $M mal"
[ $M = 0 ]
