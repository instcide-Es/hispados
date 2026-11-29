#!/bin/bash
# HSPCDX.SYS: el CD con el driver de DOS del lector (el del fabricante; aquí
# UDVD2 de FreeDOS 1.3, que baja tests/thirdparty/fetch_drivers.sh con su
# SHA-256; sin él la prueba se salta) y la interfaz de MSCDEX.
# En QEMU, con un CD hecho con genisoimage (HOLA.TXT, CARPETA\GRANDE.BIN de
# 100.000 octetos al azar, PRUEBA.COM):
#   - sin HSPCDX: el CD no es ninguna unidad (como antes);
#   - con UDVD2 + HSPCDX: DIR, TYPE, COPY (idéntico), ejecutar un .COM del CD,
#     cambiar a la unidad y CD a una carpeta;
#   - CDXTEST: INT 2Fh 1500h, 150Bh, 150Ch, 150Dh y 1508h (el sector 16).
#   - con /A:8 (lectura por adelantado): TYPE y COPY idéntico.
#   - HSPCD y HSPCDX a la vez, en los dos órdenes: las dos letras, y la
#     interfaz de MSCDEX con las dos (sin pisarse).
cd "$(dirname "$0")/.."
B=build; IMG=${1:-$B/hispados.img}
DL=tests/thirdparty/dl
echo "== HSPCDX: el CD con el driver del lector (UDVD2) e interfaz de MSCDEX =="
[ -f $DL/udvd2/BIN/UDVD2.SYS ] || bash tests/thirdparty/fetch_drivers.sh > /dev/null 2>&1
if [ ! -f $DL/udvd2/BIN/UDVD2.SYS ]; then echo "  se salta: no está UDVD2 (tests/thirdparty/fetch_drivers.sh)"; exit 0; fi
for f in $B/HSPCDX.SYS $B/CDXTEST.COM "$IMG"; do [ -f $f ] || { echo "  FAIL falta $f (make para-pruebas)"; exit 1; }; done
PASS=0; FAIL=0
ok() { echo "  OK   $1"; PASS=$((PASS+1)); }
ko() { echo "  FAIL $1"; FAIL=$((FAIL+1)); }
T=$(mktemp -d); trap 'rm -rf $T' EXIT
mkdir -p $T/cd/CARPETA; printf 'Hola desde el CD de prueba\r\n' > $T/cd/HOLA.TXT
python3 -c "import random; random.seed(5); open('$T/cd/CARPETA/GRANDE.BIN','wb').write(bytes(random.getrandbits(8) for _ in range(100000)))"
printf '\xb4\x09\xba\x08\x01\xcd\x21\xc3COM-DESDE-EL-CD\r\n$' > $T/cd/PRUEBA.COM
genisoimage -quiet -V PRUEBACD -o $T/cd.iso $T/cd || { echo "  FAIL sin genisoimage"; exit 1; }

# arranca NOMBRE CONFIG «órdenes» -> $T/NOMBRE.txt (y deja $T/NOMBRE.img)
arranca() {
  local n=$1 cfg=$2 ords=$3 img=$T/$1.img
  cp "$IMG" $img
  mcopy -o -i $img $DL/udvd2/BIN/UDVD2.SYS $B/HSPCDX.SYS $B/CDXTEST.COM ::
  printf "$cfg" > $T/CONFIG.SYS; mcopy -o -i $img $T/CONFIG.SYS ::CONFIG.SYS
  { sleep 12; local IFS='#'; for c in $ords; do printf '%s\r' "$c"; sleep 4; done; } | \
    timeout 70 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 \
      -drive file=$img,format=raw,if=floppy -cdrom $T/cd.iso -boot a -no-reboot -nic none 2>/dev/null | \
    tr -d '\r' | iconv -f CP437 -t UTF-8 -c > $T/$n.txt
}
hay() { grep -aq -- "$2" $T/$1.txt; }

arranca sin 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\UDVD2.SYS /D:CDPRUEBA\r\nFILES=30\r\nLASTDRIVE=Z\r\n' 'DIR C:\#ECHO fin'
! hay sin 'PRUEBACD' && ok "sin HSPCDX el CD no es ninguna unidad (como antes)" || ko "sin HSPCDX ya se ve el CD (¿?)"

arranca con 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\UDVD2.SYS /D:CDPRUEBA\r\nDEVICE=A:\\HSPCDX.SYS /D:CDPRUEBA\r\nFILES=30\r\nLASTDRIVE=Z\r\n' \
  'DIR C:\#TYPE C:\HOLA.TXT#COPY C:\CARPETA\GRANDE.BIN A:\#C:\PRUEBA#C:#CD CARPETA#DIR#A:#CDXTEST#ECHO fin'
hay con 'HSPCDX 0.2' && ok "HSPCDX se carga y encuentra el driver del lector" || ko "HSPCDX no se carga"
hay con 'El volumen de la unidad C es PRUEBACD' && hay con 'HOLA     TXT            28' && ok "DIR C:\\ (el volumen y los archivos)" || ko "DIR C:\\ mal"
hay con 'Hola desde el CD de prueba' && ok "TYPE C:\\HOLA.TXT" || ko "TYPE mal"
mcopy -n -i $T/con.img ::GRANDE.BIN $T/g.bin < /dev/null 2>/dev/null
cmp -s $T/g.bin $T/cd/CARPETA/GRANDE.BIN && ok "COPY de 100.000 octetos: idéntico" || ko "COPY: distinto o no está"
hay con 'COM-DESDE-EL-CD' && ok "un .COM se ejecuta desde el CD" || ko "no se ejecuta el .COM del CD"
hay con 'C:\\CARPETA>DIR' && hay con 'GRANDE   BIN       100.000' && ok "C:, CD CARPETA y DIR" || ko "C: / CD / DIR mal"
hay con '1500 0001 0002' && ok "2F 1500h: una letra de CD, la C:" || ko "2F 1500h mal"
hay con '150C 0215' && ok "2F 150Ch: versión 2.21" || ko "2F 150Ch mal"
hay con '150D C' && ok "2F 150Dh: la lista de letras" || ko "2F 150Dh mal"
hay con '150B C 5AD8 ADAD' && ok "2F 150Bh: C: es un CD (BX = ADADh)" || ko "2F 150Bh mal"
hay con '1508 C 0 .... CD001' && ok "2F 1508h: lee el sector 16 (CD001)" || ko "2F 1508h mal"
hay con '150B A 0000 ADAD' && hay con '1508 A 1 000F' && ok "2F 150Bh y 1508h de A: (no es un CD): AX = 0; CF y AX = 15" || ko "2F 150Bh/1508h de A: mal"

# /A:8: 8 bloques por adelantado en cada READ LONG (la copia, idéntica)
arranca a8 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\UDVD2.SYS /D:CDPRUEBA\r\nDEVICE=A:\\HSPCDX.SYS /D:CDPRUEBA /A:8\r\nFILES=30\r\nLASTDRIVE=Z\r\n' \
  'TYPE C:\HOLA.TXT#COPY C:\CARPETA\GRANDE.BIN A:\#ECHO fin'
rm -f $T/g.bin; mcopy -n -i $T/a8.img ::GRANDE.BIN $T/g.bin < /dev/null 2>/dev/null
hay a8 'Hola desde el CD de prueba' && cmp -s $T/g.bin $T/cd/CARPETA/GRANDE.BIN && ok "/A:8 (8 bloques por adelantado): TYPE y COPY idéntico" || ko "/A:8 mal"

# HSPCD y HSPCDX a la vez (los dos con el mismo lector: dos letras), en los
# dos órdenes: la interfaz de MSCDEX suma las dos (1500h dos letras, 150Dh y
# 1501h las dos, 150Bh y 1508h de cada una, cada una por su driver)
for orden in hspcd-primero hspcdx-primero; do
  if [ $orden = hspcd-primero ]; then
    cfg='DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPCD.SYS\r\nDEVICE=A:\\UDVD2.SYS /D:CDPRUEBA\r\nDEVICE=A:\\HSPCDX.SYS /D:CDPRUEBA\r\nFILES=30\r\nLASTDRIVE=Z\r\n'
  else
    cfg='DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\UDVD2.SYS /D:CDPRUEBA\r\nDEVICE=A:\\HSPCDX.SYS /D:CDPRUEBA\r\nDEVICE=A:\\HISPADOS\\HSPCD.SYS\r\nFILES=30\r\nLASTDRIVE=Z\r\n'
  fi
  arranca $orden "$cfg" 'TYPE C:\HOLA.TXT#TYPE D:\HOLA.TXT#CDXTEST#ECHO fin'
  if hay $orden 'HSPCD 0.2' && hay $orden 'HSPCDX 0.2' && [ "$(grep -ac 'Hola desde el CD de prueba' $T/$orden.txt)" -ge 2 ]; then
    ok "$orden: HSPCD y HSPCDX se cargan y las dos letras leen el CD"
  else ko "$orden: no se cargan los dos o no leen las dos letras"; fi
  hay $orden '1500 0002 0002' && hay $orden '150D CD' && hay $orden '1501 ' && ok "$orden: 1500h y 150Dh, las dos letras (C: y D:), en orden" || ko "$orden: 1500h/150Dh mal"
  hay $orden '150B C 5AD8 ADAD' && hay $orden '150B D 5AD8 ADAD' && hay $orden '150B A 0000 ADAD' && ok "$orden: 150Bh de C:, D: (CD) y A: (no)" || ko "$orden: 150Bh mal"
  hay $orden '1508 C 0 .... CD001' && hay $orden '1508 D 0 .... CD001' && hay $orden '1508 A 1 000F' && ok "$orden: 1508h lee de C: y D:; de A:, error 15" || ko "$orden: 1508h mal"
done

echo "== HSPCDX: $PASS OK, $FAIL FAIL =="
[ $FAIL -eq 0 ]
