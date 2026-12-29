# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/copia_nueva.sh - Hispa-Servidor: un sistema
# nuevo (un .H64: el tar de catalogo64.py «sistema») en la OTRA copia de
# /sistema/boot, para probarla una vez al reiniciar, SIN catálogo firmado y
# con lo que ya trae un Hispa-Servidor viejo: corre en el propio servidor,
# como uid 0, con el intérprete de BusyBox (el del paquete «acme», del CD):
#   ADMIN BUSYBOX sh /casa/CUENTA/copia_nueva.sh /casa/CUENTA/SISTEMA.H64
# Es para los equipos cuyo ACTUALIZAR aún no tiene «local» (los de antes de
# él, p. ej. una imagen de ensayo sin la clave de la familia, que no acepta
# ningún catálogo); desde «ACTUALIZAR local», ese es el camino. Hace lo mismo
# que ACTUALIZAR (actualizar.c, escribe_copia), paso a paso:
#   1. la copia en marcha (grubenv: actual) y la otra; nada si hay una a prueba
#   2. la marca /sistema/ACTUALIZANDO (si se corta, al arrancar se comprueba)
#   3. la otra copia, borrada y escrita con el tar; SUMAS.TXT comprobado
#   4. su modulos.cfg (module2 /boot/OTRA/prog/NOMBRE NOMBRE; los .xz con su
#      nombre sin .xz; sin las .sig) y su version.cfg
#   5. el grubenv: actual=LA DE AHORA nueva=OTRA probar=1 (1024 octetos)
# Al reiniciar, GRUB arranca una vez la otra (probar=2); si no llega a estar
# 15 s en marcha y se reinicia (un fallo, un cuelgue y «Reset»), GRUB vuelve
# sola a la de ahora. La de ahora no se toca. Última línea: «copia_nueva:
# bien (la copia X …)» o «copia_nueva: MAL: …» (y código 1).
S=/sistema
H=${1:-}
mal() { echo "copia_nueva: MAL: $*"; exit 1; }
[ "$(id -u)" = 0 ] || mal "hace falta ser uid 0: ADMIN BUSYBOX sh $0 $H"
[ -n "$H" ] && [ -f "$H" ] || mal "uso: ADMIN BUSYBOX sh $0 /casa/CUENTA/SISTEMA.H64"
[ -f $S/boot/grubenv ] || mal "no hay $S/boot/grubenv: ¿es un sistema instalado?"
var() { sed -n "s/^$1=//p" $S/boot/grubenv | head -n 1; }
AHORA=$(var actual); [ -n "$AHORA" ] || AHORA=A
case "$AHORA" in A) OTRA=B ;; B) OTRA=A ;; *) mal "el grubenv dice actual=$AHORA" ;; esac
PR=$(var probar)
case "$PR" in 1|2) mal "hay una copia a prueba (probar=$PR): espere a que quede como la de cada día y repita" ;; esac
[ -f $S/boot/$AHORA/HISPA64.BIN ] || mal "la copia en marcha ($AHORA) no tiene HISPA64.BIN"
D=$S/boot/$OTRA
echo "copia_nueva: la copia en marcha, $AHORA; se escribe la $OTRA ($D) con $H ($(wc -c < "$H") octetos)"
echo "se escribe la otra copia del sistema" > $S/ACTUALIZANDO
sync
rm -rf "$D"
mkdir -p "$D" || mal "no se puede crear $D"
tar -x -o -f "$H" -C "$D" || mal "no se ha podido sacar el tar en $D (la $AHORA sigue como estaba)"
sync
cd "$D" || mal "no se puede entrar en $D"
[ -f SUMAS.TXT ] || mal "el tar no trae SUMAS.TXT"
[ -s HISPA64.BIN ] || mal "el tar no trae el núcleo (HISPA64.BIN)"
# (leyendo otra vez del disco lo escrito)
n=$(grep -c . SUMAS.TXT)
sha256sum -c -s SUMAS.TXT || mal "lo escrito en la copia $OTRA no está bien (SHA-256): no se usa; la $AHORA sigue"
echo "copia_nueva: $n archivos escritos y comprobados (SUMAS.TXT)"
ver=$(head -n 1 VERSION 2> /dev/null | tr -d '\r"')
: > modulos.cfg.nuevo
# (cada nombre va tal cual a una línea de GRUB: solo letras, cifras, «.», «_»,
# «-» y «+» —libstdc++.so.6—; un espacio o un salto de línea metería otra orden: si uno no
# cumple, nada. El glob no parte los nombres, como hacía «$(ls)»)
for p in prog/*; do
  f=${p#prog/}
  case "$f" in *.sig) continue ;; esac
  case "$f" in
    ''|*[!A-Za-z0-9._+-]*) rm -f modulos.cfg.nuevo; mal "un programa con un nombre que no vale para GRUB en $D/prog (solo letras, cifras, «.», «_», «-» y «+»): no se usa; la $AHORA sigue" ;;
  esac
  m=${f%.xz}
  echo "module2 /boot/$OTRA/prog/$f $m" >> modulos.cfg.nuevo
done
[ -s modulos.cfg.nuevo ] || mal "la copia $OTRA no trae programas (prog/)"
mv modulos.cfg.nuevo modulos.cfg
printf 'set ver="%s"\n' "$ver" > version.cfg
sync
# el grubenv de GRUB: «# GRUB Environment Block», las variables y '#' hasta 1024
{
  printf '# GRUB Environment Block\nactual=%s\nnueva=%s\nprobar=1\n' "$AHORA" "$OTRA"
} > $S/boot/grubenv.nuevo
t=$(wc -c < $S/boot/grubenv.nuevo)
head -c $((1024 - t)) /dev/zero | tr '\0' '#' >> $S/boot/grubenv.nuevo
[ "$(wc -c < $S/boot/grubenv.nuevo)" = 1024 ] || mal "el grubenv nuevo no sale de 1024 octetos"
# (en su sitio, sin cambiar de archivo: GRUB escribe en él con save_env)
dd if=$S/boot/grubenv.nuevo of=$S/boot/grubenv bs=1024 count=1 conv=notrunc 2> /dev/null || mal "no se puede escribir el grubenv"
rm -f $S/boot/grubenv.nuevo
sync
rm -f $S/ACTUALIZANDO
sync
echo "copia_nueva: el grubenv: actual=$(var actual) nueva=$(var nueva) probar=$(var probar)"
echo "copia_nueva: bien (la copia $OTRA, Hispa-64 $ver, a prueba al reiniciar: ADMIN SERVICIO reiniciar-equipo; si no arranca bien, vuelve sola a la $AHORA)"
