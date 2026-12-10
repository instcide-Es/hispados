# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/pruebas_menus.sh - lo común de las pruebas de la oficina 2
# para los menús desplegables y la barra de herramientas de la cara clásica
# (ap_clasica.c), que se lee con «.» desde pruebas_presenta.sh y las demás.
# Lo que dice el programa (en el registro $MENUS_LOG, de una pasada sin
# guion):
#   PROG: menús: y=13; &Archivo=38 &Edición=102 ...       (el centro de cada rótulo)
#   PROG: menú 2 &Ver: 161=0 160=1 ...                    (cada orden y su opción)
#   PROG: barra: y=44; 100=23,44 101=59,44 ...; fuera=1010,44
# y, al abrir uno: «PROG: menú &Ver abierto (grises 0x..)» y, del anfitrión,
# «menú (x, y): » Normal|Clasificador...».
#   mx NOMBRE     la x del rótulo del menú («&Ver»); MY, su y
#   orden ID      los renglones del guion para elegir esa orden en su menú
#   barra ID      «x y» del botón de la barra
#   opciones N    las opciones del N-ésimo menú abierto de un registro (de «menú (x, y): ...»)

# MENUS_LOG: el registro de la pasada
MY=
menus_lee() {
  MENUS_LOG=$1
  MY=$(grep -a -m1 ': menús: y=' "$MENUS_LOG" | sed 's/.*: menús: y=\([0-9]*\);.*/\1/')
}
mx() { grep -a -m1 ': menús: ' "$MENUS_LOG" | grep -o " $1=[0-9]*" | head -1 | cut -d= -f2; }
orden() {
  local l nom
  l=$(grep -a -m1 ": menú [0-9]* [^:]*:.* $1=[0-9]*" "$MENUS_LOG")
  nom=$(sed 's/^.*: menú [0-9]* \([^:]*\):.*/\1/' <<< "$l")
  echo "clic $(mx "$nom") $MY"
  echo "elige $(grep -o " $1=[0-9]*" <<< "$l" | head -1 | cut -d= -f2)"
}
barra() { grep -a -m1 ': barra: ' "$MENUS_LOG" | grep -o " $1=[0-9]*,[0-9]*" | head -1 | cut -d= -f2 | tr , ' '; }
# opciones REGISTRO N: las opciones del N-ésimo menú que se abrió
opciones() { grep -a '^menú (' "$1" | sed -n "${2}p" | sed 's/^menú ([0-9]*, [0-9]*): //'; }
# grises REGISTRO N: la máscara de grises del N-ésimo menú desplegable
grises() { grep -a ': menú .* abierto (grises ' "$1" | sed -n "${2}p" | sed 's/.*(grises \(0x[0-9a-f]*\)).*/\1/'; }

# menus_prueba PROG ARCHIVO LETRA1 NOMBRE1 ... : lo de los menús que es igual en
# los cinco (con ok/ko de quien lo lee): con el ratón (cada menú), con
# Alt+letra, con F10, las flechas ← y → entre menús, «Acerca de» del menú
# «?» y «Salir» del de Archivo. $P es el programa; los argumentos de después,
# el archivo que abre (o nada)
menus_prueba() {
  local prog=$1 arch=$2 g=$T/gm-$1 n nm i letras="" m
  shift 2
  n=$(grep -a -c ": menú [0-9]* " "$MENUS_LOG")
  # el ratón: cada menú, uno tras otro (y cerrándolo con Esc: «elige -1»)
  : > "$g.txt"
  for i in $(seq 0 $((n - 1))); do
    m=$(grep -a ": menú $i " "$MENUS_LOG" | head -1 | sed 's/^.*: menú [0-9]* \([^:]*\):.*/\1/')
    echo "clic $(mx "$m") $MY"; echo "elige -1"
    letras="$letras $(sed -n 's/^[^&]*&\(.\).*/\1/p' <<< "$m" | tr 'A-ZÁÉÍÓÚÑ' 'a-záéíóúñ')"
  done >> "$g.txt"
  # Alt+letra (las de los menús que tienen letra: «&?» no), F10 y las flechas
  for i in $letras; do
    case "$i" in [a-z]) echo "tecla alt-$i"; echo "elige -1" ;; esac
  done >> "$g.txt"
  printf 'tecla f10\nelige -3\nelige -3\nelige -2\nelige -2\nelige -2\nelige -1\n' >> "$g.txt"
  OFI_GUION=$g.txt OFI_VENTANA=1024x700 "$P" $arch > "$g.log" 2>&1
  nm=$(grep -a -c ': menú .* abierto' "$g.log")
  local na; na=$(grep -a -c '^tecla alt\|alt-' "$g.txt")
  # (los de Alt: tantos como letras; y los de F10 y las flechas: 5)
  if [ "$nm" -ge $((n + na + 5)) ] && [ "$(grep -a ': menú .* abierto' "$g.log" | sed -n "$((n + na + 1))p" | grep -c '&Archivo')" = 1 ] \
     && [ "$(grep -a ': menú .* abierto' "$g.log" | sed -n "$((n + na + 3))p" | grep -o 'menú [^ ]* abierto')" = "$(grep -a ': menú 2 ' "$MENUS_LOG" | sed 's/^.*: \(menú\) [0-9]* \([^:]*\):.*/\1 \2 abierto/')" ] \
     && [ "$(grep -a ': menú .* abierto' "$g.log" | tail -1 | grep -c '&?')" = 1 ] && [ -z "$(asan "$g.log")" ]; then
    ok "los menús: $n con el ratón, $((na / 1)) con Alt+letra, F10 (Archivo) y las flechas → → ← ← ← (de Archivo a «?»)"
  else ko "los menús: $nm abiertos (de $((n + na + 5))): $(grep -a ': menú .* abierto' "$g.log" | cut -d: -f2 | paste -sd '|' | cut -c1-300)$(asan "$g.log")"; fi
  # «Acerca de» y «Salir»
  { echo "clic $(mx '&?') $MY"; echo "elige $(grep -a -m1 ': menú [0-9]* &?:' "$MENUS_LOG" | grep -o ' 325[4-9][0-9]=[0-9]*' | head -1 | cut -d= -f2)"
    echo "tecla ret"; orden 32519; echo "marca tras-salir"; } > "$g-2.txt"
  OFI_GUION=$g-2.txt OFI_VENTANA=1024x700 "$P" $arch > "$g-2.log" 2>&1
  if grep -a -q ": cuadro «" "$g-2.log" && grep -a -q ': menú: elegido «Acerca de' "$g-2.log" && grep -a -q ': menú: elegido «Salir»' "$g-2.log" \
     && grep -a -q ": adiós" "$g-2.log" && ! grep -a -q "marca: tras-salir" "$g-2.log" && [ -z "$(asan "$g-2.log")" ]; then
    ok "«?» > «Acerca de» abre su cuadro y «Archivo» > «Salir» cierra el programa"
  else ko "Acerca de y Salir: $(grep -a 'elegido\|cuadro\|adiós\|guion' "$g-2.log" | head -4 | paste -sd '|')$(asan "$g-2.log")"; fi
}
