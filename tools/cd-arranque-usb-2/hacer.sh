#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/cd-arranque-usb-2/hacer.sh ISO
# Hace el CD «Arranque desde USB 2.3» (el 2.0 con lo aprendido en el TravelMate): el NÚCLEO de Hispa-Pentium en el CD y
# todo lo demás en la memoria USB. Para los PC cuya BIOS solo arranca del CD
# (el Acer TravelMate 632XV: Phoenix de 2002, USB 1.1 OHCI de ALi).
#
# El «Arranque desde USB 1.0» (tools/cd-arranque-usb, rama cd-arranque-usb)
# leía la memoria con los controladores USB de GRUB, y el OHCI de GRUB no ve
# nada en las ALi M5237 del TravelMate. Este no usa el USB de GRUB para nada:
#  - GRUB arranca del CD y lo lee por la BIOS (como los CD de Hispa-Pentium,
#    que en el TravelMate arrancan bien); carga el núcleo (ESCRIT8.BIN...) y
#    unos pocos archivos de socorro (la unidad M:, por si no hay memoria);
#  - el núcleo arranca con «sistema=usb» (semilla.cas, sistema_de_usb): pone
#    en marcha el USB con SUS controladores (el ohci.cas que sí ve la memoria
#    en el TravelMate), espera a la memoria USB con Hispa-Pentium, la monta
#    como la unidad del sistema (X:, se puede escribir: ARRANQUE.TXT) y de
#    ella salen los programas, los servicios, los paquetes y el escritorio.
# La memoria es la de siempre, tal cual (la imagen publicada de la memoria
# USB grabada entera): no hay que prepararla. Lo que haya en ella manda; si
# su núcleo no es el del CD, el núcleo lo dice (hay que grabar el CD nuevo).
#
# El núcleo se compila de este árbol (castel/nucleo32). Los archivos de
# socorro (ORDENES, CONSOLA, EQUIPO, DISPOSIT, BLOC, RED, IPCONFIG, PING y
# ACPI): con MEMORIA=imagen.img, los de esa imagen de memoria USB (los de la
# versión publicada, con mtools); si no, se compilan los que son de Castel
# (sin ACPI.BIN). Con NUCLEO=SEMILLA.BIN, ese núcleo ya compilado y sellado
# (el que deja GUARDA_NUCLEO=archivo en otra pasada: ensamblarlo tarda minutos).
# Necesita python3, nasm, grub-pc-bin (grub-mkrescue), xorriso y mtools.
set -eu
export LC_ALL=C.UTF-8
ISO=$(readlink -f "${1:?uso: hacer.sh ISO}")
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../..")
N32=$RAIZ/castel/nucleo32
W=$(mktemp -d /tmp/cdusb2.XXXXXX)
trap 'rm -rf "$W"' EXIT
mkdir -p $W/cd/boot/grub $W/cd/SOCORRO

# 1) el núcleo, con su sello, y sus copias con el modo gráfico
VERSION=$(sed -n 's/^ *público constante VERSIÓN_TEXTO = "\(.*\)"$/\1/p' $N32/usuario.cas)
MARCA=$(sed -n 's/^ *público constante MARCA_NÚCLEO = "HISPA-PENTIUM-NUCLEO=\([^ ]*\) .*$/\1/p' $N32/usuario.cas)
[ -n "$VERSION" ] && [ "$VERSION" = "$MARCA" ] || { echo "hacer.sh: en usuario.cas, VERSIÓN_TEXTO ($VERSION) y MARCA_NÚCLEO ($MARCA) no dicen la misma versión"; exit 1; }
if [ -n "${NUCLEO:-}" ]; then
  cp "$NUCLEO" $W/cd/SEMILLA.BIN
else
  python3 -I $N32/../ccastel.py $N32/semilla.cas -o $W/semilla.asm > /dev/null
  nasm -f bin $W/semilla.asm -o $W/cd/SEMILLA.BIN
  python3 -I $N32/sello_nucleo.py $W/cd/SEMILLA.BIN
  [ -n "${GUARDA_NUCLEO:-}" ] && cp $W/cd/SEMILLA.BIN "$GUARDA_NUCLEO"
fi
SELLO=$(grep -a -o 'HISPA-PENTIUM-NUCLEO=[0-9.]* [0-9A-F-]*' $W/cd/SEMILLA.BIN | head -1)
[ "${SELLO%% *}" = "HISPA-PENTIUM-NUCLEO=$VERSION" ] || { echo "hacer.sh: el núcleo no lleva la marca de la $VERSION ($SELLO)"; exit 1; }
python3 -I $N32/modo_grafico.py $W/cd/SEMILLA.BIN $W/cd/ESCRIT8.BIN 800 600 32 > /dev/null
python3 -I $N32/modo_grafico.py $W/cd/SEMILLA.BIN $W/cd/ESCRIT10.BIN 1024 768 32 > /dev/null

# 2) lo de socorro (la unidad M:)
SOCORRO="ORDENES CONSOLA EQUIPO DISPOSIT BLOC RED IPCONFIG PING"
if [ -n "${MEMORIA:-}" ]; then
  # la partición FAT de la imagen (la primera): su principio, del MBR
  INI=$(python3 -I -c "import sys,struct;d=open(sys.argv[1],'rb').read(512);print(struct.unpack_from('<I',d,446+8)[0]*512)" "$MEMORIA")
  for p in $SOCORRO ACPI; do mcopy -n -i "$MEMORIA@@$INI" ::$p.BIN $W/cd/SOCORRO/; done
  SOCORRO="$SOCORRO ACPI"
  echo "hacer.sh: lo de socorro, de $MEMORIA"
else
  for p in uordenes:ORDENES uconsola:CONSOLA uequipo:EQUIPO udisposi:DISPOSIT ubloc:BLOC ured:RED uipconf:IPCONFIG uping:PING; do
    python3 -I $N32/../ccastel.py $N32/${p%%:*}.cas -o $W/p.asm > /dev/null
    nasm -f bin $W/p.asm -o $W/cd/SOCORRO/${p##*:}.BIN
  done
  echo "hacer.sh: lo de socorro, compilado (sin ACPI.BIN)"
fi
sed "s/@VERSION@/$VERSION/g" $AQUI/SOCORRO.TXT | iconv -f UTF-8 -t CP437 | sed 's/$/\r/' > $W/cd/SOCORRO/LEEME.TXT
MOD=
for p in $SOCORRO; do MOD="$MOD  module /SOCORRO/$p.BIN $p.BIN
"; done
MOD="$MOD  module /SOCORRO/LEEME.TXT LEEME.TXT
"

# 2b) (CD 2.3) EL INSTALADOR: con MEMORIA=imagen, todo lo que la entrada
#     «Instalar» de esa memoria carga como módulos (los programas, la oficina,
#     los paquetes, el arranque del disco: BOOT.IMG y CORE.IMG...) va también
#     en el CD, con el núcleo de ESTE CD (será C:\HISPA\NUCLEO.BIN), el
#     INSTALAR.BIN de este árbol (las confirmaciones, sin letras: uinstala.cas),
#     MEDIO.TXT («CD»: se instala desde el CD) y lo del núcleo de pruebas (la
#     carpeta C:\PRUEBA y el icono que lo baja por la red).
INSTALA=
if [ -n "${MEMORIA:-}" ]; then
  mcopy -n -i "$MEMORIA@@$INI" ::boot/grub/grub.cfg $W/memoria.cfg
  python3 -I - $W/memoria.cfg > $W/instala.lst <<'PY'
import sys
dentro = False
for l in open(sys.argv[1], encoding='latin-1'):
    t = l.strip()
    if t.startswith('multiboot /SEMILLA.BIN instalar'):
        dentro = True; continue
    if dentro:
        if t.startswith('module /'):
            _, ruta, nombre = t.split()
            print(ruta, nombre)
        else:
            break
PY
  [ -s $W/instala.lst ] || { echo "hacer.sh: la memoria no trae la entrada de instalar"; exit 1; }
  python3 -I $N32/../ccastel.py $N32/uinstala.cas -o $W/uinstala.asm > /dev/null
  nasm -f bin $W/uinstala.asm -o $W/INSTALAR.BIN
  while read -r ruta nombre; do
    d=$W/cd$(dirname "$ruta"); mkdir -p "$d"
    case "$nombre" in
      NUCLEO.BIN) ;;                                  # (el de este CD: ESCRIT8.BIN)
      INSTALAR.BIN) cp $W/INSTALAR.BIN "$W/cd$ruta" ;;
      *) [ -f "$W/cd$ruta" ] || mcopy -n -i "$MEMORIA@@$INI" "::${ruta#/}" "$W/cd$ruta" ;;
    esac
    INSTALA="$INSTALA  module $ruta $nombre
"
  done < $W/instala.lst
  grep -q ' INSTALAR.BIN$' $W/instala.lst || { cp $W/INSTALAR.BIN $W/cd/INSTALAR.BIN; INSTALA="$INSTALA  module /INSTALAR.BIN INSTALAR.BIN
"; }
  mkdir -p $W/cd/INSTALA
  printf 'CD\r\n' > $W/cd/INSTALA/MEDIO.TXT
  # el núcleo de pruebas: la carpeta C:\PRUEBA (con su LEEME) y el icono «por la red»
  sed "s/@VERSION@/$VERSION/g" $AQUI/PRUEBA.TXT | iconv -f UTF-8 -t CP437 | sed 's/$/\r/' > $W/cd/INSTALA/PRUEBA.TXT
  printf 'nombre=Bajar el nucleo de pruebas (por la red)\r\nprograma=\\HISPA\\DESCARGA.BIN\r\nargumentos=%s C:\\PRUEBA\\NUCLEO.BIN\r\nescritorio=si\r\ntipo=Sistema\r\n' "${URL_PRUEBA:-https://actualiza.hispados.es/pruebas/travelmate/NUCLEO.BIN}" > $W/cd/INSTALA/PRUEBA.MNU
  printf 'PRUEBA.TXT=PRUEBA\r\nPRUEBA.MNU=HISPA\\MENU\r\n' >> $W/cd/INSTALA/CARPETAS.TXT
  INSTALA="$INSTALA  module /INSTALA/MEDIO.TXT MEDIO.TXT
  module /INSTALA/PRUEBA.TXT PRUEBA.TXT
  module /INSTALA/PRUEBA.MNU PRUEBA.MNU
"
  echo "hacer.sh: el instalador, con $(wc -l < $W/instala.lst) archivos de $MEMORIA"
fi

# 3) el menú de GRUB (sin acentos: la pantalla de texto de la BIOS)
# (EXTRA="usbprueba=tecladoid": algo más en todas las líneas, para las pruebas)
# («hidwindows»: los teclados y ratones USB, como los prepara Windows: usbhid.cas)
# («sondaohci»: en ARRANQUE.TXT, si cada OHCI recorre su lista periódica y la de a granel)
U="sistema=usb unidad=X escritura=usb registro hidwindows sondaohci${EXTRA:+ $EXTRA}"
entrada() {     # rótulo, núcleo, línea, [gfxpayload]
  printf 'menuentry "%s" {\n  multiboot /%s %s\n%s' "$1" "$2" "$3" "$MOD"
  [ -n "${4:-}" ] && printf '  set gfxpayload=%s\n' "$4"
  printf '  boot\n}\n'
}
{
  cat <<G
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# CD «Arranque desde USB 2.3» (Hispa-Pentium $VERSION): el nucleo, del CD
# (GRUB lo lee por la BIOS, sin tocar el USB); lo demas, de la memoria USB,
# que la lee el nucleo con sus controladores (tools/cd-arranque-usb-2).
set timeout=10
set default=0
insmod all_video
G
  entrada "Hispa-Pentium $VERSION: el nucleo del CD y lo demas de la memoria USB (800 x 600)" ESCRIT8.BIN "escritorio $U"
  entrada "Lo mismo, a 1024 x 768 (la pantalla del TravelMate)" ESCRIT10.BIN "escritorio $U amedida" "1024x768x32;1024x768x24;1024x768x16;auto"
  entrada "Lo mismo, a la medida de la pantalla" ESCRIT8.BIN "escritorio $U amedida" auto
  entrada "Lo mismo, sin USB 2 ni 3: solo USB 1.1 (OHCI y UHCI)" ESCRIT8.BIN "escritorio $U solousb1"
  entrada "DE RESERVA: como el CD 2.1 (el USB y el teclado, como antes)" ESCRIT8.BIN "escritorio $U usbcomo21"
  entrada "Pruebas: sin encender las tarjetas PC Card de 16 bits (la CF)" ESCRIT8.BIN "escritorio $U sinpccard16"
  entrada "Pruebas: sin tocar las ranuras PC Card" ESCRIT8.BIN "escritorio $U sincardbus"
  entrada "Pruebas: sin sonido" ESCRIT8.BIN "escritorio $U sinsonido"
  entrada "Pruebas: sin red" ESCRIT8.BIN "escritorio $U sinred"
  entrada "Pruebas: sin los discos de dentro" ESCRIT8.BIN "escritorio $U sindisco"
  entrada "Pruebas: sin ACPI" ESCRIT8.BIN "escritorio $U sinacpi"
  entrada "Pruebas: sin PC Card, sin sonido, sin red, sin discos y sin ACPI (solo el USB)" ESCRIT8.BIN "escritorio $U sincardbus sinsonido sinred sindisco sinacpi"
  entrada "El interprete de ordenes de la memoria USB (modo texto)" SEMILLA.BIN "ordenes $U"
  entrada "La consola del nucleo (modo texto): dice el USB y los discos que encuentra" SEMILLA.BIN "$U"
  entrada "Sin la memoria USB: solo lo poco que trae el CD (de socorro)" ESCRIT8.BIN "escritorio unidad=M escritura=usb registro"
  if [ -n "$INSTALA" ]; then
    printf 'menuentry "INSTALAR Hispa-Pentium en el disco duro de este equipo (pregunta dos veces antes de borrar nada)" {\n  multiboot /SEMILLA.BIN instalar unidad=M registro hidwindows sondaohci\n%s  boot\n}\n' "$INSTALA"
  fi
  cat <<'G'
menuentry "Ver los modos de video que da la BIOS de este equipo" {
  insmod videoinfo
  set pager=1
  videoinfo
  echo
  echo "Los modos de 32, 24 o 16 bits (Direct color) valen. Pulse Intro para volver."
  read nada
}
menuentry "Arrancar del disco duro (por la BIOS)" {
  set root=(hd0)
  chainloader +1
  boot
}
G
} > $W/cd/boot/grub/grub.cfg

# 4) lo que se lee en el CD, y la imagen
sed "s/@VERSION@/$VERSION/g; s/@SELLO@/${SELLO##* }/g" $AQUI/LEEME-CD.TXT | sed 's/$/\r/' > $W/cd/LEEME.TXT
VERSION_GRUB=$(grub-mkrescue --version | sed 's/.*(GRUB) //')
cat > $W/cd/GRUB-LICENCIA.TXT <<TXT
Este CD arranca con GRUB $VERSION_GRUB (GNU GRUB, el cargador de arranque), un
programa aparte con su propia licencia: la GNU GPL, version 3 o posterior
(\\GPL-3.TXT). Es el GRUB de Ubuntu (paquete grub-pc-bin), sin cambios.
Su codigo fuente: https://www.gnu.org/software/grub/ y el paquete fuente
«grub2» de Ubuntu (https://launchpad.net/ubuntu/+source/grub2).

Lo demas (Hispa-Pentium, el menu \\boot\\grub\\grub.cfg y los textos):
Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
TXT
cp /usr/share/common-licenses/GPL-3 $W/cd/GPL-3.TXT
cp $RAIZ/LICENSE $W/cd/GPL-2.TXT
rm -f "$ISO"
grub-mkrescue -d /usr/lib/grub/i386-pc -o "$ISO" $W/cd -- -volid ARRANQUE_USB_23 > $W/mkrescue.txt 2>&1 || { cat $W/mkrescue.txt; exit 1; }
echo "hacer.sh: $ISO, $(($(stat -c %s "$ISO") / 1024)) KB; núcleo $VERSION, sello ${SELLO##* }"
