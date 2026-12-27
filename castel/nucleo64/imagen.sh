#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/imagen.sh - Hispa-64 (docs/64/HISPA-64.md): hace el núcleo y la
# imagen de arranque por UEFI de 64 bits.
#   imagen.sh SALIDA [prueba [LÍNEA]]
# [etapa 5] el disco lleva además una partición de pruebas (FAT32, «PRUEBAS»,
# con la marca HISPA64.PRB: el programa ARCHIVOS solo escribe en las que la
# tienen) y, si no es «prueba» (o con VDI=1), sale también el disco para
# VirtualBox (hispa64.vdi, con qemu-img).
# [etapa 8] el primero del menú es el escritorio (VENTANAS, la opción «escritorio»).
# [etapa 9] y dos más: «cmos=utc» y «sinred».
# [etapa 7] los programas de musl y Lua (programas/hazmusl.sh) van también en
# \boot\prog (y el cargador dinámico, ld-musl-x86_64.so.1: en Hispa-64, /lib).
# [etapa 4] con los programas de prueba (programas/hazlos.sh) en \boot\prog,
# que GRUB carga como módulos (la unidad en memoria); y, además del disco, un
# CD (hispa64-cd.iso, con grub-mkrescue: arranca por BIOS y por UEFI de 64
# bits) si no es «prueba» o si se pide con CD=1.
# (solo los drivers de pantalla del firmware, efi_gop y efi_uga: con los de
# QEMU, como video_bochs, GRUB cambiaría de modo y no dejaría el del GOP)
# deja en la carpeta SALIDA:
#   HISPA64.BIN                     el núcleo (ccastel.py y NASM)
#   HISPA64.SIM                     los nombres de sus funciones (simbolos.py, con
#                                   el mapa de NASM): GRUB lo carga como módulo
#   hispa64.img                     el disco (128 MB, GPT: la partición EFI en
#                                   FAT32 con \EFI\BOOT\BOOTX64.EFI, el GRUB de
#                                   x86_64-efi con lo que usa el menú dentro,
#                                   \boot\grub\grub.cfg, \boot\HISPA64.BIN y
#                                   \boot\HISPA64.SIM y \boot\prog\*; y la de
#                                   pruebas, FAT32, con la marca)
#   hispa64.vdi                     el mismo disco, para VirtualBox
#   hispa64-cd.iso                  el CD (BIOS y UEFI), con lo mismo
# Con «prueba», el menú no espera, escribe por el puerto serie y el núcleo
# arranca con la línea de órdenes LÍNEA («apagar» si no se dice: acaba en
# QEMU con el código 42): lo usa pruebas.sh.
# [etapa 10 h] PROGS_DE=CARPETA: los programas de la unidad, los de esa
# carpeta, sin hacerlos (con WEB=1, el disco grande del navegador).
# [multimedia] MULTIMEDIA=1: con el paquete «multimedia» (el Mirador, Pintura y
# el Reproductor: programas/multimedia/hazmultimedia.sh).
# [juegos] JUEGOS=1: con el paquete «juegos» (programas/juegos/hazjuegos.sh).
# [adelgaza] Con WEB=1, Ladybird con bibliotecas compartidas (unos 170 MB) y
# sin los programas de prueba; con WEB=1 BATERIA=1, con ellos.
# [estable] NUCLEO_DE=CARPETA: el núcleo (HISPA64.BIN y HISPA64.SIM) de esa
# carpeta, sin hacerlo (para probar los programas sin esperar a NASM).
# [etapa 13] FIRMA=CARPETA (la clave de firma/hazclave.sh: fuera del
# repositorio): la imagen para arrancar con Secure Boot sin shim
# (firma/LEEME.TXT). BOOTX64.EFI y el GRUBX64.EFI de HISPA64.INS, firmados con
# la db y con la clave GPG dentro (check_signatures=enforce, la consola de
# GRUB cerrada); cada archivo que lee GRUB, con su .sig (prog/*.sig,
# HISPA64.BIN.sig, HISPA64.SIM.sig, grub.cfg.sig); en la unidad, FIRMAS.TAR
# (las firmas y los grub.cfg firmados para el disco: INSTALAR los copia); las
# entradas del menú, --unrestricted. El CD no va firmado. Sin FIRMA, todo
# como antes.
# [0.13.3] MENU4CPU=1 (solo para imágenes de prueba): delante, las dos entradas
# de la prueba del cuelgue de VirtualBox con 4 procesadores (con el latido, y
# lo mismo con «vbox=todos», sin el remedio). En las normales no hace falta:
# el remedio (el último procesador, sin hilos) va solo con el OEM «VBOX» de ACPI.
# [h64-real] La entrada «Informe de los dispositivos» (la línea «informe»:
# Informe64, sección 47) va siempre detrás de la del escritorio; con
# INFORME=1, es la primera (la de por omisión: la memoria de las pruebas del
# taller). BIOS=1: el disco arranca también por la BIOS (una partición de
# arranque de BIOS, la 4, en los sectores 34 a 2047: el core.img de GRUB
# i386-pc ahí y su boot.img en la MBR protectora). FIRMWARE=CARPETA: lo de
# esa carpeta, a «firmware» de la partición de pruebas (el firmware no libre
# del Wi-Fi, con su licencia: solo en las memorias de prueba, nunca en el
# repositorio). SOLO_USB=1: sin el disco de VirtualBox ni el CD.
# Por la BIOS la pantalla no se deja «como está» (la consola de GRUB es de texto): GRUB pone
# la que pide el núcleo (32 bits por punto); por UEFI, la del firmware.
# [Hispa-Servidor, fase 3] EDICION=servidor: la edición «Hispa-Servidor»
# (docs/64/SERVIDOR.md, apartado 16): hispa64-servidor.iso (BIOS y UEFI) y
# hispa64-servidor.img (la memoria USB), sin disco de VirtualBox (VDI=1, con
# él). Arranca por omisión en «servidor»; el escritorio, como entrada aparte.
# Lleva lo del servidor (SERVICIO, HORAD, SSHD, SEGURIDAD, PANEL, CURL,
# ACTUALIZAR, INSTALAR...) y lo justo del escritorio (VENTANAS, TERMINAL,
# NOTAS...): sin la oficina, el multimedia, los juegos ni los programas de
# prueba. EDICION.TXT («servidor») en la unidad: INSTALAR lo mira. Los
# paquetes de la pila (los .H64P de PAQUETES_DE, por omisión build/paquetes
# y build/mariadb: nginx, php, acme, mariadb) van como archivos de la
# unidad, con PAQUETES.TXT (nombre, versión, archivo, octetos, SHA-256 y
# descripción, como en el catálogo): INSTALAR los deja en
# /sistema/paquetes-cd y la primera entrada pregunta cuáles se instalan
# (ACTUALIZAR instala-cd). Con COMPRIMIR=1 por omisión (GRUB los abre).
# En todas las ediciones, si está PANEL, sus tres .servicio
# (panel-ayudante, panel y cron) van en la unidad: INSTALAR los pone en
# /sistema/servicios sin arrancar (arranque=no) hasta la primera entrada.
# [licencias] En la partición EFI y en la raíz del CD, LICENCIAS/ (LEEME.TXT,
# HISPA, GRUB y TERCEROS: licencias/licencias64.py). GRUB_FIJO=1: solo con el
# GRUB de licencias/grub.fijo.
# Nada se monta (mtools): no hace falta ser root.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
S=$1; MODO=${2:-}; LINEA=${3-apagar}
[ -n "$S" ] || { echo "uso: imagen.sh SALIDA [prueba]" >&2; exit 2; }
mkdir -p "$S"
# [fase 3] la edición: escritorio (la de siempre) o servidor
EDICION=${EDICION:-escritorio}
case "$EDICION" in escritorio|servidor) ;; *) echo "imagen.sh: EDICION=escritorio|servidor (no «$EDICION»)" >&2; exit 2 ;; esac
if [ "$EDICION" = servidor ]; then
  # (los paquetes de la pila pesan: comprimidos en el CD; y el CD, siempre)
  : "${COMPRIMIR:=1}"; : "${CD:=1}"
fi
if [ -n "${NUCLEO_DE:-}" ]; then
  # [estable] el núcleo ya hecho de esa carpeta (HISPA64.BIN y HISPA64.SIM de
  # otro imagen.sh): para probar los programas sin esperar a NASM
  cp "$NUCLEO_DE/HISPA64.BIN" "$NUCLEO_DE/HISPA64.SIM" "$S/"
else
python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$S/hispa64.asm" -I "$C/nucleo32" > /dev/null
# [estable] lo de NASM, guardado por el SHA-256 del ensamblador (y la versión
# de NASM) en build/nucleo64-nasm: la batería hace unas 24 imágenes con el
# mismo núcleo, y NASM tarda minutos con el servidor cargado. Los mismos
# octetos: lo que sale de NASM solo depende de eso. (NASM_CACHE=0: sin ella)
NC=$(dirname "$C")/build/nucleo64-nasm
CLAVE=$( { cat "$S/hispa64.asm"; nasm -v; } | sha256sum | cut -c1-32)
if [ "${NASM_CACHE:-1}" = 1 ] && [ -f "$NC/$CLAVE/HISPA64.BIN" ] && [ -f "$NC/$CLAVE/hispa64.map" ]; then
  cp "$NC/$CLAVE/HISPA64.BIN" "$NC/$CLAVE/hispa64.map" "$S/"
else
# (el mapa de NASM, con una línea delante: los mismos octetos)
{ echo "[map symbols $S/hispa64.map]"; cat "$S/hispa64.asm"; } > "$S/hispa64m.asm"
nasm -f bin "$S/hispa64m.asm" -o "$S/HISPA64.BIN"
rm -f "$S/hispa64m.asm"
if [ "${NASM_CACHE:-1}" = 1 ]; then
  mkdir -p "$NC/$CLAVE.t" && cp "$S/HISPA64.BIN" "$S/hispa64.map" "$NC/$CLAVE.t/" && rm -rf "$NC/$CLAVE" && mv "$NC/$CLAVE.t" "$NC/$CLAVE"
  # (las 8 últimas)
  ls -1dt "$NC"/*/ 2> /dev/null | tail -n +9 | xargs -r rm -rf
fi
fi
python3 -I "$AQUI/simbolos.py" "$S/hispa64.map" "$S/HISPA64.SIM"
# [0.13.0] HISPA64.SIM, con ceros hasta pasar de 1 MB: suelto (es lo primero
# que mira el núcleo), y GRUB 2.12 no lo pone debajo de 640 KB, donde va su
# trampolín (sección 33; el núcleo para en el primer cero)
[ "$(stat -c %s "$S/HISPA64.SIM")" -lt 1052672 ] && truncate -s 1052672 "$S/HISPA64.SIM"
fi
# los programas de la unidad en memoria, y sus líneas de module2
if [ -n "${PROGS_DE:-}" ]; then
  # [etapa 10 h] los programas de esa carpeta, ya hechos (pruebas.sh: la del navegador con ventana)
  rm -rf "$S/prog" && mkdir -p "$S/prog"
  cp -l "$PROGS_DE"/* "$S/prog/" 2> /dev/null || cp "$PROGS_DE"/* "$S/prog/"
else
"$AQUI/programas/hazlos.sh" "$S/prog" > /dev/null
# [0.16] en las imágenes de prueba (sin PROGS_DE), sin lo de la oficina de hoy
# (las letras, los sinónimos y Presentaciones, Publicaciones, Datos y
# Facturas: unos 33 MB en la unidad, que es memoria): las pruebas del núcleo
# con 192 MB se quedaban sin ella y las de 3 y 8 GB daban 0,1 GB menos libres.
# OFICINA_HOY=1, con ellos (la etapa 8 de pruebas.sh mira las letras)
if [ "$MODO" = prueba ] && [ "${OFICINA_HOY:-0}" != 1 ]; then
  rm -f "$S/prog/LETRAS.TAR" "$S/prog/LETRAS2.TAR" "$S/prog/SINONIM.DAT" "$S/prog/PRESENTA" "$S/prog/PUBLICA" "$S/prog/DATOS" "$S/prog/FACTURAS"
fi
# [multimedia] con MULTIMEDIA=1, el paquete «multimedia» (MIRADOR, PINTURA, REPRODUC)
if [ "${MULTIMEDIA:-0}" = 1 ]; then "$AQUI/programas/multimedia/hazmultimedia.sh" "$S/prog" > /dev/null; fi
# [juegos] con JUEGOS=1, el paquete «juegos» (programas/juegos/hazjuegos.sh:
# SDL 2, las consolas, SERPIENTE, LADRILLOS, JUEGOS y MANDOS; en la imagen de
# las pruebas, también MMANDOS, MSDL y la ROM falsa de Hispa-Spectrum)
if [ "${JUEGOS:-0}" = 1 ]; then
  if [ "$MODO" = prueba ] || [ "${BATERIA:-0}" = 1 ]; then PRUEBAS=1 "$AQUI/programas/juegos/hazjuegos.sh" "$S/prog" > /dev/null
  else "$AQUI/programas/juegos/hazjuegos.sh" "$S/prog" > /dev/null; fi
fi
# [etapa 10 g] con WEB=1, también LibJS y Ladybird sin ventana (hazweb.sh: unos
# 490 MB más en la unidad; el disco, de 1,25 GB; hacen falta 3 GB de memoria)
if [ "${WEB:-0}" = 1 ]; then
  "$AQUI/programas/ladybird/hazweb.sh" "$S/prog" > /dev/null
  rm -f "$S/prog/js"
  # [adelgaza] la del usuario, sin los programas de prueba (MSKIA, MJS y
  # test-js-runtime, TestAK, MLIBS...: unos 130 MB); con BATERIA=1, con todos
  # (la de las pruebas). Se queda lo de la lista (y las bibliotecas compartidas)
  if [ "${BATERIA:-0}" != 1 ]; then
    USUARIO=" ORDENES VENTANAS NOTAS TERMINAL CAPTURA AVISA PLUMA CUENTAS DICCIO.DAT LETRAS.TAR LETRAS2.TAR SINONIM.DAT CURL LUA PING IFCONFIG DESCARGA NTP ECO ACPICA64.BIN DEJAVU.TTF INSTALAR ACTUALIZAR USUARIOS ADMIN ENTRAR
      WIFID WIFI REDWIFI NVIDIAD BTD BT BLUETOOTH
      CALCULADORA RELOJ CARACTERES BLOC LECTOR EQUIPO AJUSTES CORREO AGENDA TERMO PRESENTA PUBLICA DATOS FACTURAS
      SEGURIDAD WG TAILSCALE ESCUDO ESCUDOD SSH SSHD SERVICIO HORAD
      ld-musl-x86_64.so.1 SONAR INICIO.WAV APAGAR.WAV AVISO.WAV ERROR.WAV
      NAVEGADOR MWEB Hub WebContent RequestServer ImageDecoder Compositor SystemProbe "
    # [multimedia] (con MULTIMEDIA=1) el paquete «multimedia»
    USUARIO="$USUARIO MIRADOR PINTURA REPRODUC DE265 libde265.so.0 "
    # [juegos] (con JUEGOS=1) el paquete «juegos»
    USUARIO="$USUARIO JUEGOS MANDOS HISPANES HISPASMS HISPAZX SERPIENTE LADRILLOS HISPA1.NES MANDOS.NES BUZO.SMS MANDOS.SMS PRUEBA48.Z80 PRUEB128.Z80 JUEGOS.TTF "
    for f in "$S"/prog/*; do
      n=$(basename "$f")
      case "$n" in lib*.so*) continue ;; esac
      case "$USUARIO" in *[[:space:]]"$n"[[:space:]]*) ;; *) rm -f "$f" ;; esac
    done
    rm -f "$S/prog/libsaludo.so"
  fi
fi
fi
# [fase 3] los tres .servicio del Panel (INSTALAR los pone en /sistema/servicios,
# sin arrancar hasta la primera entrada)
PS=$AQUI/programas/servidor/panel/servicios
if [ -f "$S/prog/PANEL" ]; then
  for sv in panel-ayudante panel cron; do cp "$PS/$sv.servicio" "$S/prog/$sv.servicio"; done
fi
if [ "$EDICION" = servidor ]; then
  # lo que se queda en la unidad: el servidor y lo justo del escritorio
  # (SFTPD: el subsistema «sftp» de SSHD, el de scp y sftp; antes faltaba y
  # scp contra la edición servidor daba «Connection closed»)
  SERVIDOR=" ORDENES ENTRAR ADMIN USUARIOS INSTALAR ACTUALIZAR
    SERVICIO HORAD SSHD SFTPD SSH SEGURIDAD WG TAILSCALE ESCUDO ESCUDOD PANEL
    CURL PING IFCONFIG NTP DESCARGA ECO LUA ACPICA64.BIN ld-musl-x86_64.so.1
    WIFID WIFI REDWIFI
    VENTANAS TERMINAL NOTAS BLOC EQUIPO AJUSTES DISCOS CAPTURA AVISA DEJAVU.TTF
    SONAR INICIO.WAV APAGAR.WAV AVISO.WAV ERROR.WAV
    panel-ayudante.servicio panel.servicio cron.servicio "
  for f in "$S"/prog/*; do
    n=$(basename "$f")
    case "$SERVIDOR" in *[[:space:]]"$n"[[:space:]]*) ;; *) rm -f "$f" ;; esac
  done
  printf 'servidor\n' > "$S/prog/EDICION.TXT"
  # los paquetes de la pila, como archivos de la unidad, y su lista
  R0=$(dirname "$C")
  {
    echo "# Hispa-Servidor: los paquetes que trae este CD (ACTUALIZAR instala-cd NOMBRE)."
    echo "# paquete=NOMBRE VERSIÓN ARCHIVO OCTETOS SHA256 DESCRIPCIÓN (como en el catálogo)"
  } > "$S/prog/PAQUETES.TXT"
  np=0
  for d in ${PAQUETES_DE:-$R0/build/paquetes $R0/build/mariadb}; do
    for h in "$d"/*.H64P; do
      [ -f "$h" ] || continue
      info=$(tar xOf "$h" INFO.TXT 2> /dev/null | tr -d '\r')
      nom=$(sed -n 's/^nombre=//p' <<< "$info" | head -1)
      ver=$(sed -n 's/^version=//p' <<< "$info" | head -1)
      des=$(sed -n 's/^descripcion=//p' <<< "$info" | head -1)
      case "$nom" in ''|*[!a-z0-9_-]*) echo "imagen.sh: $h: sin «nombre=» bueno en INFO.TXT (no va)" >&2; continue ;; esac
      [ -n "$ver" ] || ver=0
      cp "$h" "$S/prog/$nom.H64P"
      echo "paquete=$nom $ver $nom.H64P $(stat -c %s "$h") $(sha256sum "$h" | cut -c1-64) $des" >> "$S/prog/PAQUETES.TXT"
      np=$((np + 1))
    done
  done
  [ $np -gt 0 ] || echo "imagen.sh: [servidor] sin paquetes de la pila (PAQUETES_DE: ${PAQUETES_DE:-$R0/build/paquetes $R0/build/mariadb}): el CD irá sin ellos" >&2
fi
# [contra la vuelta atrás] la serie del catálogo publicado cuando se hace la
# imagen, en la unidad (/ACTUALIZA.SER): ACTUALIZAR no acepta ninguno de serie
# más baja, aunque aún no haya /sistema/ACTUALIZA.SER (recién instalado).
# SERIE_CATALOGO=N, o CATALOGO_PUBLICADO=ruta de su CATALOGO.TXT (su «serie=»).
# (decidido 07/12/2026) En la imagen del usuario es OBLIGATORIA: sin ninguna
# de las dos no se hace (salvo las de pruebas: MODO prueba, o la imagen solo de
# pruebas con CLAVE_PQ_PENDIENTE=1, que va sin ella y lo dice)
rm -f "$S/prog/ACTUALIZA.SER"
SERIE0=${SERIE_CATALOGO:-}
if [ -z "$SERIE0" ] && [ -n "${CATALOGO_PUBLICADO:-}" ]; then
  SERIE0=$(tr -d '\r' < "$CATALOGO_PUBLICADO" | sed -n 's/^serie=\([0-9][0-9]*\)$/\1/p' | head -1)
  [ -n "$SERIE0" ] || { echo "imagen.sh: CATALOGO_PUBLICADO=$CATALOGO_PUBLICADO no trae «serie=»" >&2; exit 1; }
fi
if [ -n "$SERIE0" ]; then
  case "$SERIE0" in *[!0-9]*) echo "imagen.sh: SERIE_CATALOGO=$SERIE0 no es un número" >&2; exit 1 ;; esac
  if [ -f "$S/prog/ACTUALIZAR" ]; then printf '%s\n' "$SERIE0" > "$S/prog/ACTUALIZA.SER"; fi
elif [ "$MODO" != prueba ] && [ -f "$S/prog/ACTUALIZAR" ]; then
  if [ "${CLAVE_PQ_PENDIENTE:-0}" = 1 ]; then
    echo "imagen.sh: sin SERIE_CATALOGO ni CATALOGO_PUBLICADO: esta imagen SOLO DE PRUEBAS (CLAVE_PQ_PENDIENTE=1) va sin /ACTUALIZA.SER" >&2
  else
    echo "imagen.sh: falta la serie del catálogo publicado (SERIE_CATALOGO=N o CATALOGO_PUBLICADO=ruta/CATALOGO.TXT): sin ella, un equipo recién instalado aceptaría un catálogo viejo. No se hace la imagen (para una de pruebas, CLAVE_PQ_PENDIENTE=1)" >&2; exit 1
  fi
fi
# [0.13.0, SB-2] con FIRMA=, la lista de la unidad (el nombre y el SHA-256 de
# cada archivo, y de HISPA64.SIM), dentro de HISPA64.BIN: antes de hacer
# HISPA64.INS (lleva el núcleo) y de firmarlo. El núcleo no deja entrar en la
# unidad lo que no está en ella o no es igual
if [ -n "${FIRMA:-}" ]; then python3 -I "$AQUI/lista.py" "$S/HISPA64.BIN" "$S/prog" "$S/HISPA64.SIM" > /dev/null; fi
# [etapa 12] lo que INSTALAR necesita y no está en la unidad (el núcleo, el
# GRUB del disco, el de la BIOS): HISPA64.INS, otro módulo de la unidad
"$AQUI/programas/instalar/hazins.sh" "$S" "$S/prog/HISPA64.INS"
# [etapa 13, AC-1] en la imagen del usuario (no la de las pruebas), ACTUALIZAR
# tiene que llevar la clave de la familia (la de nucleo32/clave.cas), nunca una
# de prueba
if [ "$MODO" != prueba ] && [ -f "$S/prog/ACTUALIZAR" ]; then
  python3 -I - "$C/nucleo32/clave.cas" "$S/prog/ACTUALIZAR" <<'PY' || { echo "imagen.sh: ACTUALIZAR no lleva la clave de la familia (¿la de prueba?): no se hace la imagen" >&2; exit 1; }
import re, sys
k = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', open(sys.argv[1]).read()))
sys.exit(0 if len(k) == 32 and k in open(sys.argv[2], 'rb').read() else 1)
PY
  # [Hispa-Servidor] y la ML-DSA-65 de la familia (firma/clave_mldsa65.h): sin
  # ella, ese ACTUALIZAR no acepta ningún catálogo (hacen falta las dos firmas)
  # y quien instale la imagen se queda sin actualizaciones. Mientras la familia
  # no tenga su clave, la imagen del usuario no se hace (CLAVE_PQ_PENDIENTE=1:
  # se hace igual, para probar, y lo dice)
  c=0
  python3 -I - "$AQUI/firma/clave_mldsa65.h" "$S/prog/ACTUALIZAR" <<'PY' || c=$?
import re, sys
t = open(sys.argv[1], encoding='utf-8').read().split('#define CLAVE_PQ_FAMILIA_HEX', 1)[1]
h = ''.join(re.findall(r'"([0-9a-fA-F]*)"', t.split('#endif')[0]))
if not h:
    sys.exit(3)
sys.exit(0 if len(h) == 3904 and h.encode() in open(sys.argv[2], 'rb').read() else 1)
PY
  if [ $c = 3 ] && [ "${CLAVE_PQ_PENDIENTE:-0}" = 1 ]; then
    # (07/12/2026: decidido «A»: sin modo de transición que acepte solo
    # Ed25519; esta imagen es SOLO DE PRUEBAS, y lo dice bien claro)
    {
      echo "imagen.sh: ################################################################"
      echo "imagen.sh: ##  IMAGEN SOLO DE PRUEBAS (CLAVE_PQ_PENDIENTE=1)                ##"
      echo "imagen.sh: ##  La familia aún no tiene su clave ML-DSA-65: el ACTUALIZAR    ##"
      echo "imagen.sh: ##  de esta imagen NO aceptará ningún catálogo (hacen falta las  ##"
      echo "imagen.sh: ##  dos firmas). NO SE PUBLICA NI SE DA A NADIE.                 ##"
      echo "imagen.sh: ################################################################"
    } >&2
    printf 'IMAGEN SOLO DE PRUEBAS (CLAVE_PQ_PENDIENTE=1, %s): la familia aún no tiene su\nclave ML-DSA-65; el ACTUALIZAR de esta imagen no acepta ningún catálogo.\nNo se publica ni se da a nadie.\n' "$(date +%F)" > "$S/SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT"
  elif [ $c = 3 ]; then
    echo "imagen.sh: la familia aún no tiene su clave ML-DSA-65 (firma/clave_mldsa65.h, vacía): el ACTUALIZAR de esta imagen no aceptaría ningún catálogo. Se crea con firma/LEEME.TXT (apartado 8); para una imagen de prueba, CLAVE_PQ_PENDIENTE=1" >&2; exit 1
  elif [ $c != 0 ]; then
    echo "imagen.sh: ACTUALIZAR no lleva la clave ML-DSA-65 de la familia (¿la de prueba?): no se hace la imagen" >&2; exit 1
  fi
fi
# [etapa 13] las firmas de lo que llega a la unidad (antes de comprimir), en FIRMAS.TAR
FIRMA_SH=$AQUI/firma/firma.sh
if [ -n "${FIRMA:-}" ]; then
  rm -f "$S"/prog/*.sig
  "$FIRMA_SH" "$FIRMA" unidad "$S"
else
  rm -f "$S/prog/FIRMAS.TAR" "$S"/prog/*.sig
fi
# [0.13.0] los de menos de 1 MB, juntos en HISPA64.PAQ (un solo módulo de
# más de 1 MB): GRUB 2.12 pone los módulos de multiboot2 desde la dirección
# 0 y, con muchos pequeños, llenaba lo de debajo de 640 KB, donde luego pone
# su trampolín (el CD por UEFI paraba; sección 33). El núcleo los saca a la
# unidad en memoria uno a uno, con su nombre. PAQUETE=0, sueltos
if [ "${PAQUETE:-1}" = 1 ]; then python3 -I "$AQUI/paquete.py" "$S/prog" > /dev/null; fi
# [adelgaza] con WEB=1 (o COMPRIMIR=1; COMPRIMIR=0, no), los de más de 256 KB,
# comprimidos con xz (NOMBRE.xz): GRUB los abre al cargarlos (xzio) y el
# núcleo los recibe tal cual, con su nombre de siempre. El CD y el disco
# pesan menos de la mitad, y se leen antes (el firmware lee despacio: un CD
# de verdad, unos pocos MB por segundo)
if [ "${COMPRIMIR:-${WEB:-0}}" = 1 ]; then
  for f in "$S"/prog/*; do
    case "$f" in *.xz) continue ;; esac
    if [ "$(stat -c %s "$f")" -gt 262144 ]; then xz -T0 -6 --check=crc32 -f "$f"; fi
  done
fi
# (las .sig van con los programas a la partición EFI, pero no son módulos)
PROGS=$(cd "$S/prog" && ls | grep -v '\.sig$' || true)
MODS2=""
for f in $PROGS; do MODS2="$MODS2  module2 /boot/prog/$f ${f%.xz}
"; done
MODS="normal configfile part_gpt part_msdos fat multiboot2 efi_gop efi_uga video_fb gfxterm font echo test sleep cpuid serial terminal reboot halt efifwsetup ls search xzio"
# [h64-archivos] los módulos que no trae el GRUB de este equipo, fuera (GRUB
# 2.14, el del PC de Albinyana, ya no tiene efi_uga; el 2.12 del servidor, sí)
if [ -d /usr/lib/grub/x86_64-efi ]; then
  M0=""; for m in $MODS; do [ -f "/usr/lib/grub/x86_64-efi/$m.mod" ] && M0="$M0 $m"; done; MODS=${M0# }
fi
# [h64-grub214] los módulos de GRUB, con relocator.mod arreglado (grubmods.py,
# sección 71: con el GRUB 2.14 de Ubuntu y un firmware que protege la memoria,
# «boot» daba «X64 Exception 0E» antes de entrar en el núcleo); si no se puede
# (otro sitio para los módulos), los del sistema, como antes
GMODS=(); GM="$S/.grubmods"
python3 -I "$AQUI/grubmods.py" "$GM" > /dev/null 2>&1 && GMODS=(-d "$GM")
# [licencias] la carpeta LICENCIAS (licencias/licencias64.py: la GPL-3.0 de
# GRUB, su versión exacta, el cambio de relocator.mod y dónde están las
# fuentes; la GPL-2.0 de Hispa; las licencias de terceros/): en la partición
# EFI y en la raíz del CD, no en la unidad (no gasta memoria). Avisa si el
# GRUB de este equipo no es el de licencias/grub.fijo (GRUB_FIJO=1: no se hace)
GM_LIC=""; [ -f "$GM/relocator.mod" ] && GM_LIC=$GM
python3 -I "$AQUI/licencias/licencias64.py" "$S/LICENCIAS" "$S/prog" "$GM_LIC" > /dev/null
AVISO_SB=""
if [ -n "${FIRMA:-}" ]; then
  # shellcheck disable=SC2086
  "$FIRMA_SH" "$FIRMA" grub "$S/BOOTX64.EFI" /boot/grub $MODS
  # shellcheck disable=SC2016
  AVISO_SB='if [ "$lockdown" = y ]; then echo "GRUB: con Secure Boot (lockdown), check_signatures=$check_signatures"; fi
'
else
  # shellcheck disable=SC2086
  grub-mkimage "${GMODS[@]}" -O x86_64-efi -o "$S/BOOTX64.EFI" -p /boot/grub $MODS
fi
if [ "$MODO" = prueba ]; then
  cat > "$S/grub.cfg" <<CFG
set timeout=0
set default=0
insmod xzio
serial --unit=0 --speed=115200
terminal_output serial
set gfxpayload=keep
${AVISO_SB}menuentry "Hispa-64 (prueba)" {
  multiboot2 /boot/HISPA64.BIN $LINEA
  module2 /boot/HISPA64.SIM HISPA64.SIM
$MODS2  boot
}
CFG
else
  entrada() {   # TÍTULO LÍNEA
    # ([0.13.0, SB-2] con FIRMA=, sin las de escribir en los discos ni las de
    # prueba: este grub.cfg va firmado con la misma clave que lo instalado)
    if [ -n "${FIRMA:-}" ]; then case " $2" in *" escribir"*|*" prueba="*) return 0 ;; esac; fi
    printf '  menuentry "%s" {\n    multiboot2 /boot/HISPA64.BIN %s\n    module2 /boot/HISPA64.SIM HISPA64.SIM\n%s    boot\n  }\n' "$1" "$2" "$MODS2"
  }
  {
    cat <<'CFG'
# Hispa-64 0.16.4. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set timeout=5
set default=0
insmod xzio
serial --unit=0 --speed=115200
terminal_input console serial
terminal_output console serial
# la pantalla, tal cual la deja el firmware (su resolución de siempre); por
# la BIOS, la que pide el núcleo (la de texto no le vale)
if [ "$grub_platform" = pc ]; then set gfxpayload=auto; else set gfxpayload=keep; fi
if cpuid -l; then
CFG
    # [0.13.3] MENU4CPU=1 (solo imágenes de prueba): delante, las dos de la prueba del cuelgue de VirtualBox con 4 procesadores.
    # En las normales, la de por omisión ya lleva el remedio (es automático con el OEM «VBOX» de ACPI).
    if [ "${MENU4CPU:-0}" = 1 ]; then
      entrada "1. PRUEBA DE LOS 4 PROCESADORES: el escritorio, con el latido (las filas de arriba a la derecha)" "escritorio latido"
      entrada "2. LO MISMO SIN EL REMEDIO DE VIRTUALBOX (para comprobar la causa: lo esperado es que se quede quieto; foto)" "escritorio latido vbox=todos"
    fi
    INF_T="Hispa-64 0.16.4: informe de los dispositivos (para el taller: lo guarda en la memoria USB, en INFORME.TXT; los discos de dentro, solo leer)"
    [ "${INFORME:-0}" = 1 ] && entrada "$INF_T" "informe"
    if [ "$EDICION" = servidor ]; then
    # [fase 3] la edición servidor: primero, el servidor (instalar y la primera entrada guiada)
    entrada "Hispa-Servidor 0.16.4: el servidor (sin escritorio; desde aquí se instala en un disco)" "servidor rapido"
    entrada "Hispa-Servidor: el escritorio (opcional; sin oficina ni juegos)" "escritorio rapido"
    [ "${INFORME:-0}" = 1 ] || entrada "$INF_T" "informe"
    entrada "Hispa-Servidor: sin la red (si se queda al poner en marcha la tarjeta de red)" "servidor rapido sinred"
    entrada "Hispa-Servidor: la hora del CMOS en UTC (si la hora sale una o dos horas cambiada)" "servidor rapido cmos=utc"
    entrada "Hispa-Servidor: sin USB (si se queda al mirar el USB)" "servidor rapido sinusb"
    entrada "Hispa-Servidor: el USB sin MSI ni MSI-X (si el teclado USB no va)" "servidor rapido sinmsix sinmsi"
    entrada "Hispa-Servidor: con un solo procesador (si se queda al encender los demás)" "servidor rapido sinsmp"
    entrada "Hispa-Servidor: con el latido (si se queda quieto: los tics de cada procesador, arriba a la derecha; foto)" "servidor rapido latido"
    entrada "Hispa-Servidor: con las pruebas del arranque (para el taller)" "servidor"
    else
    entrada "Hispa-64 0.16.4: el escritorio, con Pluma, Cuentas y Notas (lo guardado, en /casa; los demás discos, solo leer; la red, con IPv6; curl)" "escritorio rapido"
    [ "${INFORME:-0}" = 1 ] || entrada "$INF_T" "informe"
    entrada "Hispa-64: el escritorio, guardando en los discos (SOLO en VirtualBox o en discos de prueba)" "escritorio escribir"
    entrada "Hispa-64: el intérprete de órdenes (sin el escritorio; «VENTANAS» lo abre)" ""
    entrada "Hispa-Servidor (fase 0, de pruebas): sin escritorio; los servicios (SSH, la hora), el cortafuegos encendido; SERVICIO" "servidor rapido"
    entrada "Hispa-64: con escritura en los discos (SOLO en VirtualBox, en discos de prueba o en memorias USB de prueba)" "escribir"
    entrada "Hispa-64: la hora del CMOS en UTC (si la hora sale una o dos horas cambiada)" "cmos=utc"
    entrada "Hispa-64: sin la red (si se queda al poner en marcha la tarjeta de red)" "sinred"
    entrada "Hispa-64: el escritorio sin el Wi-Fi (si se queda al poner en marcha la tarjeta Wi-Fi)" "escritorio rapido sinwifi"
    entrada "Hispa-64: el USB sin MSI ni MSI-X (si el teclado o el ratón USB no van)" "sinmsix sinmsi"
    entrada "Hispa-64: sin las pruebas de musl (si se queda en ellas)" "sinmusl"
    [ "${WEB:-0}" = 1 ] && entrada "Hispa-64: el escritorio con el Navegador (Ladybird con ventana; con la red)" "escritorio rapido navegador"
    [ "${WEB:-0}" = 1 ] && entrada "Hispa-64: con las pruebas de Ladybird al arrancar (LibJS, MJS, unos 3 minutos; y el navegador sin ventana, MWEB)" "ladybird"
    entrada "Hispa-64: sin USB (si se queda al mirar el USB)" "sinusb"
    entrada "Hispa-64: sin touchpad I2C (si se queda al buscarlo)" "sini2c"
    entrada "Hispa-64: prueba del ratón, la tableta y el touchpad (10 s diciendo dónde está el puntero)" "prueba=raton"
    entrada "Hispa-64: sin PCID (si la 1 falla al cambiar de programa)" "sinpcid"
    entrada "Hispa-64: con un solo procesador (si se queda al encender los demás)" "sinsmp"
    entrada "Hispa-64: con el latido (si se queda quieto: los tics de cada procesador, arriba a la derecha; foto)" "latido"
    entrada "Hispa-64: la tarea ociosa con hlt (si da problemas con mwait)" "ocioso=hlt"
    entrada "Hispa-64: prueba de un fallo en otro procesador (se paran todos y uno lo explica)" "prueba=panicoap"
    entrada "Hispa-64: sin el temporizador del APIC (si se queda parado en el tic)" "prueba=sintic"
    entrada "Hispa-64: apagar el equipo por ACPI (prueba)" "prueba=acpiapagar"
    entrada "Hispa-64: la prueba larga del montón (100.000 reservas)" "prueba=monton"
    entrada "Hispa-64: prueba de un doble fallo (desbordar la pila, a propósito)" "prueba=doble"
    entrada "Hispa-64: prueba de un fallo de página del núcleo (a propósito)" "prueba=pagina"
    # ([estable] la primera, «rapido»: sin las pruebas del arranque; esta, con ellas)
    entrada "Hispa-64: el escritorio con las pruebas del arranque (para el taller: lo comprueba todo al empezar)" "escritorio"
    fi
    cat <<'CFG'
else
  menuentry "Este procesador no es de 64 bits: Hispa-64 no puede arrancar aquí (use Hispa-Pentium)" {
    echo "Hispa-64 necesita un procesador de 64 bits (x86-64). Use Hispa-Pentium."
    sleep 30
  }
fi
menuentry "Entrar en la configuración del firmware (UEFI)" {
  fwsetup
}
menuentry "Apagar" {
  halt
}
CFG
  } > "$S/grub.cfg"
fi
# [etapa 13] las entradas del menú, --unrestricted (la consola de GRUB está
# cerrada: sin eso pedirían usuario), y las .sig de lo que lee GRUB de la
# partición EFI
if [ -n "${FIRMA:-}" ]; then
  sed -i 's/^\( *menuentry "[^"]*"\) {$/\1 --unrestricted {/' "$S/grub.cfg"
  "$FIRMA_SH" "$FIRMA" imagen "$S"
else
  rm -f "$S"/HISPA64.BIN.sig "$S"/HISPA64.SIM.sig "$S"/grub.cfg.sig "$S"/modulos-firmado.cfg*
fi
# el disco: 512 MB, GPT, la partición EFI (80 MB), la de pruebas (40 MB) y
# [etapa 11 a] la casa (el resto: FAT32 con el diario en los sectores
# reservados y la marca de Casa64, hazcasa.py): /casa, de escribir de
# verdad. Con WEB=1, 1,75 GB (la EFI de 1100 MB). Las particiones se copian
# sin los ceros (dd sparse): el .img y el .vdi no crecen por lo vacío.
I="$S/hispa64.img"; P="$S/esp.part"; Q="$S/pruebas.part"; K="$S/casa.part"
rm -f "$I" "$P" "$Q" "$K"
TAM=512; ESP=80; PRB=40
# ([adelgaza] con WEB=1, la partición EFI, lo que pidan los programas (con
# los grandes en xz) y 40 MB más; [etapa 12] y la casa, de 650 MB: crece sola
# hasta llenar la memoria USB en la que se copie)
if [ "${WEB:-0}" = 1 ]; then
  ESP=$(( $(du -sm "$S/prog" | cut -f1) + 40 ))
  TAM=$(( ESP + PRB + 650 ))
fi
# [Oficina 64] sin WEB=1, la EFI crece si los programas no caben en 80 MB
# (las letras del sistema y SINONIM.DAT sin comprimir: unos 30 MB)
if [ "${WEB:-0}" != 1 ] && [ $(( $(du -sm "$S/prog" | cut -f1) + 20 )) -gt "$ESP" ]; then
  ESP=$(( $(du -sm "$S/prog" | cut -f1) + 20 ))
  TAM=$(( ESP + PRB + 392 ))
fi
truncate -s ${TAM}M "$I"
sgdisk -n 1:2048:+${ESP}M -t 1:ef00 -c 1:HISPA64 -n 2:0:+${PRB}M -t 2:0700 -c 2:PRUEBAS -n 3:0:0 -t 3:0700 -c 3:CASA "$I" > /dev/null
# [h64-real] con BIOS=1, la 4: la de arranque de BIOS, delante de la EFI
if [ "${BIOS:-0}" = 1 ]; then sgdisk -a 1 -n 4:34:2047 -t 4:ef02 -c 4:BIOS "$I" > /dev/null; fi
SECT=$(( ESP * 2048 ))
read -r I2 F2 <<< "$(sgdisk -i 2 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
read -r I3 F3 <<< "$(sgdisk -i 3 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
mkfs.fat -F 32 -n HISPA64 -C "$P" $(( SECT / 2 )) > /dev/null
mmd -i "$P" ::EFI ::EFI/BOOT ::boot ::boot/grub
mcopy -i "$P" "$S/BOOTX64.EFI" ::EFI/BOOT/BOOTX64.EFI
mcopy -i "$P" "$S/grub.cfg" ::boot/grub/grub.cfg
mcopy -i "$P" "$S/HISPA64.BIN" ::boot/HISPA64.BIN
mcopy -i "$P" "$S/HISPA64.SIM" ::boot/HISPA64.SIM
mmd -i "$P" ::boot/prog
mcopy -s -i "$P" "$S/LICENCIAS" ::LICENCIAS
for f in $PROGS; do mcopy -i "$P" "$S/prog/$f" "::boot/prog/$f"; done
if [ -n "${FIRMA:-}" ]; then
  mcopy -i "$P" "$S/grub.cfg.sig" ::boot/grub/grub.cfg.sig
  mcopy -i "$P" "$S/HISPA64.BIN.sig" ::boot/HISPA64.BIN.sig
  mcopy -i "$P" "$S/HISPA64.SIM.sig" ::boot/HISPA64.SIM.sig
  for f in $PROGS; do mcopy -i "$P" "$S/prog/$f.sig" "::boot/prog/$f.sig"; done
fi
# [h64-real] con BIOS=1, la marca de esta memoria en la partición EFI
# (/boot/H64Uxxxxxxxx.ID, al azar): el core.img de la BIOS busca esa
if [ "${BIOS:-0}" = 1 ]; then
  BID=$(od -An -N4 -tx4 /dev/urandom | tr -d ' \n')
  printf 'Hispa-64: la marca de esta memoria USB (el GRUB de la BIOS la busca).\r\n' > "$S/usb.id"
  mcopy -i "$P" "$S/usb.id" "::boot/H64U$BID.ID"
  rm -f "$S/usb.id"
fi
dd if="$P" of="$I" bs=512 seek=2048 conv=notrunc,sparse status=none
rm -f "$P"
# [h64-real] con BIOS=1, GRUB para la BIOS (biosboot.py: boot.img en la MBR
# protectora y core.img en la partición 4; lee el mismo grub.cfg)
if [ "${BIOS:-0}" = 1 ]; then
  python3 -I "$AQUI/biosboot.py" "$I" "$BID" > /dev/null
fi
# [etapa 5] la de pruebas: FAT32 con cúmulos de 512 octetos, la marca y unos archivos
mkfs.fat -F 32 -s 1 -n PRUEBAS -C "$Q" $(( (F2 - I2 + 1) / 2 )) > /dev/null
printf 'Disco de pruebas de Hispa-64: se puede escribir en \xc3\xa9l.\r\n' > "$S/marca.txt"
printf 'Hola desde el anfitri\xc3\xb3n: este disco es de prueba.\n' > "$S/leeme.txt"
printf 'Un nombre largo, con acentos y e\xc3\xb1e.\n' > "$S/largo.txt"
python3 -I -c '
import sys
sys.stdout.buffer.write(bytes(((i * 131 + (i >> 8)) & 255) for i in range(300000)))' > "$S/patron.bin"
mcopy -i "$Q" "$S/marca.txt" ::HISPA64.PRB
mcopy -i "$Q" "$S/leeme.txt" ::LEEME.TXT
mcopy -i "$Q" "$S/patron.bin" ::PATRON.BIN
mmd -i "$Q" "::Carpeta con nombre largo"
mcopy -i "$Q" "$S/largo.txt" "::Carpeta con nombre largo/Canción de cuna ñandú.txt"
# [h64-real] FIRMWARE=CARPETA: a «firmware» de esta partición (WIFID lo busca ahí)
if [ -n "${FIRMWARE:-}" ]; then
  mmd -i "$Q" ::firmware
  for f in "$FIRMWARE"/*; do mcopy -i "$Q" "$f" "::firmware/$(basename "$f")"; done
fi
dd if="$Q" of="$I" bs=512 seek="$I2" conv=notrunc,sparse status=none
rm -f "$Q" "$S/marca.txt" "$S/leeme.txt" "$S/largo.txt" "$S/patron.bin"
# [etapa 11 a] la casa: FAT32 de cúmulos de 4 KB, 32.832 sectores reservados
# (el diario, del 64 al 32.831: 16 MB) y la marca en el 32
# ([etapa 12] con hazcasa.py --formatea: las FAT para 32 GB, para que la
# casa crezca hasta llenar la memoria USB en la que se copie: Casa64.crece)
python3 -I "$AQUI/programas/hazcasa.py" --formatea "$K" $(( F3 - I3 + 1 )) 32768 "$I3"
printf 'Esta es la casa de Hispa-64: lo que se guarda en /casa (Documentos,\r\nDescargas, lo del navegador...) queda aqu\xc3\xad, en esta partici\xc3\xb3n.\r\n' > "$S/casa.txt"
mcopy -i "$K" "$S/casa.txt" "::LEEME.TXT"
dd if="$K" of="$I" bs=512 seek="$I3" conv=notrunc,sparse status=none
rm -f "$K" "$S/casa.txt"
if { [ "$MODO" != prueba ] && [ "${SOLO_USB:-0}" != 1 ] && [ "$EDICION" != servidor ]; } || [ "${VDI:-0}" = 1 ]; then
  rm -f "$S/hispa64.vdi"
  qemu-img convert -f raw -O vdi "$I" "$S/hispa64.vdi"
fi
# [etapa 4] el CD: BIOS (i386-pc, El Torito) y UEFI de 64 bits, con lo mismo
if { [ "$MODO" != prueba ] && [ "${SOLO_USB:-0}" != 1 ]; } || [ "${CD:-0}" = 1 ]; then
  D="$S/cd"; rm -rf "$D"; mkdir -p "$D/boot/grub" "$D/boot/prog"
  cp "$S/HISPA64.BIN" "$S/HISPA64.SIM" "$D/boot/"
  # [0.16] el GRUB de UEFI del CD (el de grub-mkrescue) carga los módulos de
  # su disco, y no trae puestos los de la pantalla (los del disco van dentro
  # de BOOTX64.EFI): sin efi_gop, «no suitable video mode found» y el núcleo
  # sin /dev/fb0 (sin escritorio). Los del firmware, como en el disco (no
  # all_video: video_bochs cambiaría de modo y no sería de 32 bits)
  { printf 'if [ "$grub_platform" = efi ]; then insmod efi_gop; insmod efi_uga; fi\n'; cat "$S/grub.cfg"; } > "$D/boot/grub/grub.cfg"
  for f in $PROGS; do cp "$S/prog/$f" "$D/boot/prog/"; done
  cp -r "$S/LICENCIAS" "$D/LICENCIAS"
  # [h64-grub214] y relocator.mod, el arreglado: el GRUB de UEFI del CD lo
  # carga de /boot/grub/x86_64-efi (lo de esta carpeta va encima de lo que
  # pone grub-mkrescue)
  if [ -f "$GM/relocator.mod" ]; then mkdir -p "$D/boot/grub/x86_64-efi"; cp "$GM/relocator.mod" "$D/boot/grub/x86_64-efi/relocator.mod"; fi
  grub-mkrescue -o "$S/hispa64-cd.iso" "$D" -- -volid HISPA64 > /dev/null 2>&1
  rm -rf "$D"
fi
# [fase 3] la edición servidor, con su nombre
if [ "$EDICION" = servidor ]; then
  [ -f "$S/hispa64-cd.iso" ] && mv -f "$S/hispa64-cd.iso" "$S/hispa64-servidor.iso"
  mv -f "$I" "$S/hispa64-servidor.img"
  [ -f "$S/hispa64.vdi" ] && mv -f "$S/hispa64.vdi" "$S/hispa64-servidor.vdi"
fi
rm -rf "$GM"
