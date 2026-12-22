#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/usb.sh IMAGEN
# Hace la imagen de una memoria USB (64 MB, o USB_MB; FAT16, arranque BIOS con GRUB) con
# Hispa-Pentium, para probarlo en un PC de verdad: se graba tal cual en la
# memoria (dd, Rufus en modo «imagen DD», balenaEtcher...) y se arranca de ella.
# GRUB carga el núcleo por multiboot. Desde la 0.6 el núcleo lee él la
# memoria USB (xHCI y EHCI): es su unidad X:, la del sistema («unidad=X»), y
# en ella se puede guardar («escritura=usb»: solo en las memorias USB; en los
# discos de dentro del PC NO se escribe, aunque se ven: C:). Por si el USB de
# un equipo no se deja, GRUB carga también, como módulos, los programas (el
# intérprete de órdenes, el Bloc de notas, la Consola, el servicio de red
# RED.BIN y sus programas IPCONFIG, PING y DESCARGAR...) y un LEEME.TXT:
# hacen de unidad M:, en memoria y de solo lectura (usuario.cas), que es la
# del sistema si no hay X:. Con «registro», lo que el núcleo encuentra al
# arrancar (discos, USB) queda en X:\ARRANQUE.TXT. Las entradas del menú:
#   - el escritorio a 800x600 (el de siempre);
#   - el escritorio «a la medida de la pantalla»: GRUB pone el modo que el
#     panel dice que prefiere (lo lee de su EDID): «set gfxpayload=auto»;
#   - el escritorio a 1024x600, a 1366x768 y a 1024x768 (copias del núcleo que
#     le piden a GRUB ese modo en su cabecera: nucleo32/modo_grafico.py; si la
#     BIOS no lo da por VBE, GRUB pone el preferido o el que más se parezca);
#   - los modos de vídeo que da la BIOS de ese equipo (la orden «videoinfo»
#     de GRUB), para saber cuáles se pueden pedir;
#   - el escritorio «como en la 0.5»: sin tocar el USB ni mirar los discos
#     ni poner en marcha la red ni el servicio de ACPI («sinusb sindisco
#     sinred sinacpi»), por si con lo
#     nuevo un equipo no arranca;
#   - el intérprete de órdenes y la consola del núcleo, en modo texto (la
#     consola enseña en la pantalla lo que encuentra: discos y USB);
#   - desde la 0.7, «Instalar Hispa-Pentium en el disco duro»: el núcleo en
#     modo texto con «instalar», que lanza INSTALAR.BIN (uinstala.cas). Todo
#     lo que se instala viene con el cargador, como módulos (la unidad M:):
#     NUCLEO.BIN (el núcleo que pide 800 x 600), los programas, el asistente
#     del primer arranque (ASISTE.BIN), los textos y el arranque del disco,
#     que se hace aquí porque el núcleo no puede: BOOT.IMG (el primer sector
#     de GRUB, para el MBR) y CORE.IMG (el resto de GRUB, con sus módulos
#     dentro, para el hueco de delante de la primera partición; busca en los
#     discos \HISPA\GRUB.CFG y sigue lo que diga). Con «instalar», el núcleo
#     no deja escribir en la memoria USB ni un sector. Lo que solo vale
#     para instalar (esos textos, BOOT.IMG, CORE.IMG y CARPETAS.TXT) está en
#     la carpeta \INSTALA de la memoria. Con ellos van la oficina
#     (nucleo32/hvprun): HVPRUN.BIN y lo de \OFICINA, con
#     CARPETAS.TXT, que le dice a INSTALAR lo que va a C:\OFICINA.
#   - y el servicio de ACPI, ACPI.BIN (acpi/pentium/hacer.sh): apagar de
#     verdad y la batería; con «registro», lo suyo queda en X:\ACPI.TXT.
# (UEFI) Desde la 0.8.9 arranca también por UEFI (x64 y, si está su GRUB,
# ia32: los Bay Trail como el Acer One 10): en la misma partición FAT (la
# tabla sigue siendo la del MBR, como la de Rufus «MBR para BIOS o UEFI»)
# van \EFI\BOOT\BOOTX64.EFI y BOOTIA32.EFI, el GRUB EFI (nucleo32/uefi.sh),
# que lee el mismo /boot/grub/grub.cfg: con «$grub_platform» = efi, sus
# entradas son las de multiboot2 y la pantalla es la del firmware (GOP). Y
# LEEME-UEFI.TXT (Secure Boot apagado). Sin grub-efi-amd64-bin ni
# grub-efi-ia32-bin, solo BIOS, como antes; SIN_UEFI=1, también.
# (SDHCI) Con PRUEBA_SDHCI=1, la memoria de prueba del eMMC y la tarjeta SD: sus
# cuatro entradas primero (sin ACPI, con ACPI, la consola y por PIO).
# (RTL8723BS) Con PRUEBA_WIFI_SDIO=1, la del Wi-Fi por SDIO de las tabletas: sus
# tres entradas primero (sin ACPI, con ACPI —aprende \SDIO.TXT— y las órdenes)
# y un RED.INI con Registro=SI (RED.LOG) y Preferir=WIFI.
# (HPRADIO) Con PRUEBA_WIFI_RADIO=1, la del Wi-Fi con la radio apagada por la
# tecla (el HP Mini 5103 n.º 2): sus tres entradas primero (el escritorio con
# ACPI, que pide a la BIOS de HP que encienda el Wi-Fi; las órdenes; y solo
# mirar, «hpradiosolover»), todas con «fichaequipo» (las tablas ACPI, sin MSDM
# ni SLIC, en X:\EQUIPO), y un RED.INI con Registro=SI y Preferir=WIFI.
# (RTL8153) Con PRUEBA_RED_USB=1, la de la red por USB de cable (el Realtek
# RTL8153 del Monovate y del MacBook Air 2012): sus cuatro entradas primero (el
# escritorio con la ficha del equipo, las órdenes, sin ACPI y con la red USB
# apagada, «sinredusb») y un RED.INI con Registro=SI (RED.LOG).
# (0.8.12) Las entradas con ACPI de las dos llevan «fichaequipo»: ACPI.BIN deja
# la ficha técnica en X:\EQUIPO (las tablas ACPI y PCI.TXT) y en ACPI.TXT los
# aparatos de las I2C (la pantalla táctil y el acelerómetro).
# (0.8.12b, el Acer One 10: lo instalado se quedaba parado con ACPI.BIN) Con
# INSTALAR_MAS="sinacpi", la entrada Instalar lo lleva y INSTALAR lo hereda:
# lo instalado arranca sin ACPI (con la otra entrada, con ACPI). Con
# INSTALADO_SDHCI="9094F000:e,9094D000" (las controladoras SD/eMMC de «modo
# ACPI» de ese equipo, las de su \SDHCI.TXT), una entrada más, tras las de
# prueba: arrancar lo instalado en el eMMC sin ACPI desde la memoria (GRUB
# busca \HISPA\NUCLEO.BIN en los discos), sin cambiar su menú.
# (0.8.12c) Con PRUEBA_WIFI_RECIBE=1 (y INSTALADO_SDHCI), las entradas 1 y 2:
# el sistema de la memoria sin ACPI viendo el eMMC, con escritura; y
# \PONWIFI.TXT: WIFI.BIN se copia a lo instalado (C:\HISPA\WIFI.BIN).
# (TÁCTIL, 0.8.14) Con PRUEBA_TACTIL=1 (y INSTALADO_SDHCI), la de la pantalla
# táctil del Acer One 10: sus entradas primero (sin ACPI, el escritorio de la
# memoria viendo el eMMC y pudiendo escribir en él: lee \I2C.TXT y, con
# X:\PONTACTIL.TXT, copia el núcleo, ACPI.BIN, WIFI.BIN e I2C.TXT nuevos a lo
# instalado; con ACPI, «fichaequipo»: aprende \I2C.TXT y deja las tablas en
# X:\EQUIPO, sin MSDM ni SLIC; el intérprete de órdenes; X o Y al revés; y lo
# instalado con el núcleo de la memoria) y un RED.INI con Registro=SI.
# (JUNTA-0831) Con NAVEGADOR=1, el Navegador sin instalar (\NAVEGA y su
# acceso en \MENU) y Descargas, el gestor de descargas (\GESTDESC.BIN y su
# acceso, Inicio > Internet > Descargas); con PAQUETES_MAS=carpeta, más paquetes .HPQ para
# X:\PAQUETES (y su catálogo, hecho otra vez). Piden más sitio: USB_MB=128.
# (CONSOLAS) Con CONSOLAS=1, Hispa-Nes, Hispa-System e Hispa-Spectrum
# (nucleo32/consolas) en \JUEGOS y sus accesos en \MENU (la memoria de prueba
# de las consolas; sin ninguna ROM del Spectrum).
# (BT-UART, 0.8.16) Con PRUEBA_BT_UART=1 (y INSTALADO_SDHCI), la del Bluetooth
# del Acer One 10 (la RTL8723BS por la HSUART de LPSS): como la de la
# pantalla táctil (sin ACPI, el escritorio de la memoria, que lee \UART.TXT y
# con X:\PONTACTIL.TXT copia también UART.TXT y BT.BIN a lo instalado; con
# ACPI, «fichaequipo»: aprende \UART.TXT e \I2C.TXT; el intérprete de órdenes
# para «BT»; y lo instalado con el núcleo de la memoria).
# (NTFS-EXFAT) Con PRUEBA_NTFS_EXFAT=1, la de NTFS y exFAT: sus entradas
# primero (sin ACPI, el escritorio y el intérprete de órdenes; viendo el eMMC y
# la SD con INSTALADO_SDHCI, de solo lectura: «escritura=usb»; y sin verlos).
# Las particiones NTFS y exFAT de prueba las pone después
# tools/mkprueba_ntfs_exfat.sh, detrás de la de Hispa-Pentium.
# (CHROMEBOOK) Con PRUEBA_CHROMEBOOK=1, la del Dell Chromebook 11 «Candy»
# (Bay Trail con coreboot/edk2, solo UEFI): sus entradas primero (el
# escritorio con «diteclado»: «Teclado: español» a la vista; sin el touchpad
# de Elan; sin el modo ACPI; como una tableta, como antes; el intérprete de
# órdenes; la fila de arriba como F1 a F10; (CHROMEBOOK-SONIDO) sin el
# sonido; (PAE) sin PAE y sin NX: la 1 usa PAE sola si hay memoria por
# encima de los 4 GB) y RED.INI con el registro. Para probar su sonido, además:
# FIRMWARE_DIR con SOF-BYT.RI y su licencia (tools/firmware_sof.sh).
# (PAE) Con PRUEBA_PAE=1, la de la memoria de encima de los 4 GB con PAE
# (el Dell Chromebook 11 con 4 GB: 2 GB están por encima de los 4 GB): sus
# entradas primero (el escritorio con PAE; el intérprete de órdenes, para
# MEM y «PRUEBA LLENA»; sin PAE, como hasta ahora; sin NX).
# Con FIRMWARE_DIR=carpeta, lo de esa carpeta (el firmware de las tarjetas
# Wi-Fi, que no es libre: no está en el repositorio) va a X:\FIRMWARE, y
# INSTALAR lo copia a C:\FIRMWARE (como \SDHCI.TXT y \SDIO.TXT de X:).
# Necesita ser root (losetup, mount), python3, nasm, parted, dosfstools y
# grub-pc-bin (grub-install --target=i386-pc); (UEFI) y grub-efi-amd64-bin
# y grub-efi-ia32-bin (grub-mkimage).
set -eu
# (RTL8723BS, 0.8.12) con PRUEBA_SDHCI y PRUEBA_WIFI_SDIO a la vez (la memoria
# de instalar del Acer One 10), las del eMMC y la SD son la 1 a la 4 y las del
# Wi-Fi, la 5 a la 7
if [ -n "${PRUEBA_SDHCI:-}" ]; then W1="5. "; W2="6. "; W3="7. "; else W1="1. "; W2="2. "; W3="3. "; fi
export LC_ALL=C.UTF-8
AQUI=$(dirname "$(readlink -f "$0")")
OUT=${1:?uso: usb.sh IMAGEN}
# (sinfwintel.sh) el firmware de Intel no va en las imágenes: si FIRMWARE_DIR
# lo trae, se dice ya (antes de compilar nada) y no se hace la imagen
if [ -n "${FIRMWARE_DIR:-}" ]; then bash $AQUI/sinfwintel.sh usb.sh "$FIRMWARE_DIR"; fi
if [ -n "${PAQUETES_MAS:-}" ]; then bash $AQUI/sinfwintel.sh usb.sh "$PAQUETES_MAS"; fi     # (JUNTA-0831)
W=$(mktemp -d /dev/shm/pgraf-usb.XXXX)
L=
trap '[ -n "$L" ] && { umount $W/m 2>/dev/null || true; losetup -d $L 2>/dev/null || true; }; rm -rf $W' EXIT
mkdir $W/f $W/m $W/i
MEDIO=usb
. $AQUI/sistema.sh
. $AQUI/uefi.sh                 # (UEFI)
instala_efi $W/i                # (SDHCI) y el del disco instalado
IMG=$W/usb.img
truncate -s ${USB_MB:-64}M $IMG   # (USB_MB=256: con sitio para las firmas de Escudo)
parted -s $IMG mklabel msdos mkpart primary fat16 1MiB 100% set 1 boot on
# El dispositivo loop y su partición: con otras pruebas haciendo lo mismo a
# la vez, la partición puede tardar, no aparecer (el examen de particiones,
# ocupado) o desaparecer justo después (udev, al quitar la de otro loop que
# acaba de soltarse con el mismo número): se espera, se pide otra vez y, si
# no, se suelta y se prueba con otro loop (hasta 6 veces)
loop_listo() {
  local i
  for i in $(seq 30); do
    if [ -b ${L}p1 ] && mkfs.fat -F 16 -n HISPAPENT ${L}p1 > $W/mkfs.txt 2>&1 && mount ${L}p1 $W/m 2>> $W/mkfs.txt; then return 0; fi
    [ $((i % 5)) = 0 ] && { partprobe $L 2> /dev/null || partx -u $L 2> /dev/null || true; }
    sleep 0.2
  done
  return 1
}
for intento in 1 2 3 4 5 6; do
  L=$(losetup -fP --show $IMG) || { L=; [ $intento = 6 ] && { echo "usb.sh: no hay un loop libre"; exit 1; }; sleep $intento; continue; }
  loop_listo && break
  echo "usb.sh: $L sin su partición (vez $intento): $(tail -n 1 $W/mkfs.txt 2> /dev/null)" >&2
  losetup -d $L 2> /dev/null || true
  L=
  [ $intento = 6 ] && { echo "usb.sh: no se puede preparar la partición de la memoria"; exit 1; }
  sleep $intento
done
# (TERMO) con TERMO=1, la memoria del Termómetro: TERMO.BIN (termo/hacer.sh)
# en la raíz y como módulo, y en el menú, primero (y solo, a los 5 s), el
# escritorio con «termo», que lo abre al arrancar
if [ -n "${TERMO:-}" ]; then
  bash $AQUI/termo/hacer.sh $W/f/TERMO.BIN
  MODULOS="$MODULOS  module /TERMO.BIN TERMO.BIN
"
  # (TERMO) X:\TERMO: «Enviar a Carlos» (el testigo), «Terminal» (la llave de
  # la memoria) (termo/prepara_memoria.sh: lo de cada memoria es distinto)
  bash $AQUI/termo/prepara_memoria.sh $W/termo
fi
# (CD-MÚSICA) con PRUEBA_CD_MUSICA=1, la memoria de prueba del CD de música: el
# Reproductor (REPRODUC.BIN, en la raíz y como módulo) y, primero en el menú,
# el escritorio con «reproducecd»: el Reproductor espera un CD de música,
# apunta lo que ve en X:\CDMUSICA.LOG y lo toca (por UEFI y por la BIOS)
if [ -n "${PRUEBA_CD_MUSICA:-}" ]; then
  bash $AQUI/reproductor/hacer.sh $W/f/REPRODUC.BIN > /dev/null
  MODULOS="$MODULOS  module /REPRODUC.BIN REPRODUC.BIN
"
fi
cp $W/f/* $W/m/
# (0.8.12b) el firmware de las tarjetas Wi-Fi, a X:\FIRMWARE
if [ -n "${FIRMWARE_DIR:-}" ]; then mkdir -p $W/m/FIRMWARE; cp "$FIRMWARE_DIR"/* $W/m/FIRMWARE/; fi
# (RTL8723BS) la memoria de prueba del Wi-Fi por SDIO: RED.LOG y el Wi-Fi primero
[ -n "${PRUEBA_WIFI_SDIO:-}${PRUEBA_WIFI_RADIO:-}${PRUEBA_WIFI_RECIBE:-}${PRUEBA_TACTIL:-}${PRUEBA_BT_UART:-}" ] && printf 'Registro=SI\r\nPreferir=WIFI\r\n' > $W/m/RED.INI
# (0.8.12c) WIFI.BIN, arrancado de la memoria, se copia a lo instalado
[ -n "${PRUEBA_WIFI_RECIBE:-}" ] && printf 'WIFI.BIN de esta memoria a C:\\HISPA\\WIFI.BIN (el de antes, a WIFI.ANT)\r\n' > $W/m/PONWIFI.TXT
# (TÁCTIL) el núcleo, ACPI.BIN, WIFI.BIN e I2C.TXT de la memoria, a lo instalado
[ -n "${PRUEBA_TACTIL:-}" ] && printf 'ESCRIT8.BIN, ACPI.BIN, WIFI.BIN e I2C.TXT de esta memoria a C:\\HISPA (los de antes, a .ANT)\r\n' > $W/m/PONTACTIL.TXT
# (BT-UART) lo mismo, y UART.TXT y BT.BIN
[ -n "${PRUEBA_BT_UART:-}" ] && printf 'ESCRIT8.BIN, ACPI.BIN, WIFI.BIN, BT.BIN, I2C.TXT y UART.TXT de esta memoria a C:\\HISPA y C:\\ (los de antes, a .ANT)\r\n' > $W/m/PONTACTIL.TXT
[ -n "${PRUEBA_RED_USB:-}" ] && printf 'Registro=SI\r\n' > $W/m/RED.INI      # (RTL8153)
[ -n "${PRUEBA_CHROMEBOOK:-}" ] && printf 'Registro=SI\r\nPreferir=WIFI\r\n' > $W/m/RED.INI      # (CHROMEBOOK) RED.LOG y el Wi-Fi primero
[ -n "${TERMO:-}" ] && cp -r $W/termo $W/m/TERMO
# lo que solo es para instalar (los textos del sistema instalado, lo que va a
# otra carpeta y el arranque del disco), en \INSTALA
mkdir $W/m/INSTALA
cp -r $W/i/* $W/m/INSTALA/
mkdir $W/m/PAQUETES
cp $W/paq/*.HPQ $W/paq/CATALOGO.TXT $W/m/PAQUETES/
# la oficina de Hispa-386 (Facturas, Pluma, Cuentas, Mirador: programas de
# Hispa Ventanas) y su ejecutor, HVPRUN.BIN: el menú Inicio los abre de ahí
# (ya están hechos, más arriba, para la entrada de instalar)
cp $W/of/HVPRUN.BIN $W/m/
mkdir -p $W/m/OFICINA
cp $W/of/*.HVP $W/of/*.DAT $W/m/OFICINA/
# [WIN32] las DLL de los programas de Windows y sus ejemplos
cp -r $W/w32/WIN32 $W/w32/HISPA32 $W/m/
# [HISPA-SNES] el emulador de la consola de 16 bits (docs/HISPASNES.md: un
# programa de Hispa Ventanas, como la oficina) en \JUEGOS, con PRUEBA.SFC, la
# ROM nuestra: se abre desde Mi equipo con HVPRUN (solo en la memoria USB)
RAIZ=$(readlink -f $AQUI/../..)
mkdir -p $W/m/JUEGOS $W/sn
python3 -I $RAIZ/tools/mkhvp.py $RAIZ/programas/hispasnes.asm $W/sn/HISPASNS.HVP > /dev/null
python3 -I $RAIZ/tools/asm816.py $RAIZ/tests/hispasnes/demo.s $W/sn/PRUEBA.SFC
cp $W/sn/HISPASNS.HVP $W/sn/PRUEBA.SFC $W/m/JUEGOS/
# [HISPA-DRIVE] y el de la de 1988 (docs/HISPADRIVE.md), con su ROM de
# prueba (PRUEBA.MD, la ya ensamblada: tests/hispadrv/), igual
mkdir -p $W/md
python3 -I $RAIZ/tools/gen68k.py $RAIZ/build/gen/hispadrv/m68k_gen.inc 2> /dev/null || { mkdir -p $RAIZ/build/gen/hispadrv; python3 -I $RAIZ/tools/gen68k.py $RAIZ/build/gen/hispadrv/m68k_gen.inc 2> /dev/null; }
python3 -I $RAIZ/tools/genym.py $RAIZ/build/gen/hispadrv/ym_tablas.inc
python3 -I $RAIZ/tools/mkhvp.py $RAIZ/programas/hispadrv.asm $RAIZ/build/HISPADRV.HVP > /dev/null
cp $RAIZ/build/HISPADRV.HVP $W/m/JUEGOS/
cp $RAIZ/tests/hispadrv/PRUEBA.MD $W/m/JUEGOS/
# (SONIDO) y los de 8 bits, que desde el 21/11 corren en HVPRUN (y suenan):
# Hispa-Nes con HISPA1.NES e Hispa-System con BUZO.SMS, nuestras
python3 -I $RAIZ/tools/mkhvp.py $RAIZ/programas/hispanes.asm $W/sn/HISPANES.HVP > /dev/null
python3 -I $RAIZ/tools/asm6502.py $RAIZ/nes/hispa1/hispa1.s $W/sn/HISPA1.NES > /dev/null
python3 -I $RAIZ/tools/mkhvp.py $RAIZ/programas/hispasms.asm $W/sn/HISPASMS.HVP > /dev/null
python3 -I $RAIZ/tools/asmz80.py $RAIZ/sms/buzo/buzo.s $W/sn/BUZO.SMS > /dev/null
cp $W/sn/HISPANES.HVP $W/sn/HISPA1.NES $W/sn/HISPASMS.HVP $W/sn/BUZO.SMS $W/m/JUEGOS/
# (CONSOLAS) con CONSOLAS=1, Hispa-Nes, Hispa-System e Hispa-Spectrum de Hispa-Pentium (programas en C,
# nucleo32/consolas: los mandos USB y Bluetooth del núcleo): en \JUEGOS, con los cartuchos
# nuestros en \JUEGOS\NES y \JUEGOS\SMS, y sus accesos (Inicio > Juegos) en \MENU
if [ -n "${CONSOLAS:-}" ]; then
  JUEGOS_CARPETA='\JUEGOS' JUEGOS_ICONOS='\MENU' bash $AQUI/consolas/hacer.sh $W/co/BIN > /dev/null
  mkdir -p $W/m/MENU $W/m/JUEGOS/NES $W/m/JUEGOS/SMS $W/m/JUEGOS/ZX
  cp $W/co/BIN/*.BIN $W/m/JUEGOS/
  cp $W/co/BIN/NES/* $W/m/JUEGOS/NES/
  cp $W/co/BIN/SMS/* $W/m/JUEGOS/SMS/
  cp $W/co/BIN/ZX/* $W/m/JUEGOS/ZX/
  cp $W/co/*.MNU $W/co/*.ICP $W/m/MENU/
fi
# (JUNTA-0831) con NAVEGADOR=1, el Navegador en la memoria, sin instalar (como «disco.sh navegador»):
# en \NAVEGA y su acceso (el icono del tapiz e Inicio > Internet) en \MENU. Unos 8 MB
if [ -n "${NAVEGADOR:-}" ]; then
  mkdir -p $W/nav/NAVEGA $W/m/MENU
  NAVEGA_PROGRAMA='\NAVEGA\NAVEGA.BIN' NAVEGA_ICONO='\MENU\NAVEGA.ICP' bash $AQUI/navega/hacer.sh $W/nav/NAVEGA > /dev/null
  cp -r $W/nav/NAVEGA $W/m/
  cp $W/nav/NAVEGA.MNU $W/nav/NAVEGA.ICP $W/m/MENU/
  # y Descargas, el gestor de descargas (lo grande del Navegador va a su lista): en la raíz, como Escudo
  mkdir -p $W/gd/BIN
  GESTDESC_PROGRAMA='\GESTDESC.BIN' GESTDESC_ICONO='\MENU\GESTDESC.ICP' bash $AQUI/gestdesc/hacer.sh $W/gd/BIN > /dev/null
  cp $W/gd/BIN/GESTDESC.BIN $W/m/
  cp $W/gd/GESTDESC.MNU $W/gd/GESTDESC.ICP $W/m/MENU/
fi
# (JUNTA-0831) con PAQUETES_MAS=carpeta, los .HPQ de esa carpeta (los que no van con el sistema: el Navegador,
# Pluma...; los de cada paquete.sh) van también a X:\PAQUETES, y el catálogo de la memoria se hace otra vez con
# ellos. Sin firma: lo instalado los usa solo si se le pide (PAQUETES ... /DESDE=X:\PAQUETES)
if [ -n "${PAQUETES_MAS:-}" ]; then
  cp "$PAQUETES_MAS"/*.HPQ $W/m/PAQUETES/
  python3 -I $AQUI/../../tools/hpq.py catalogo $W/m/PAQUETES > /dev/null
fi
mkdir -p $W/m/boot/grub
{ cat <<'G'
set timeout=8
set default=0
# (UEFI) por UEFI, solo la pantalla del firmware (GOP, o UGA en los Mac
# viejos): con all_video, en QEMU, GRUB usaría la VBE de Bochs por su cuenta
if [ "$grub_platform" = efi ]; then
  insmod efi_gop
  insmod efi_uga
else
  insmod all_video
fi
# [EDID] la medida elegida en Configuración (\PANTALLA.ENV, la escribe el
# escritorio): la usa la primera entrada. prueba=1, se va a probar; 2, se esta
# probando (si se vuelve a arrancar sin darla por buena, vuelve la de antes)
set modo=
if [ -f /PANTALLA.ENV ]; then
  load_env -f /PANTALLA.ENV pantalla antes prueba
  if [ "$prueba" = 2 ]; then
    set pantalla="$antes"
    set antes=
    set prueba=0
    save_env -f /PANTALLA.ENV pantalla antes prueba
  elif [ "$prueba" = 1 ]; then
    set prueba=2
    save_env -f /PANTALLA.ENV prueba
  fi
  if [ "$pantalla" = auto ]; then
    set modo=auto
  elif [ -n "$pantalla" ]; then
    set modo="${pantalla}x32,${pantalla},800x600x32,800x600,auto"
  fi
fi
# (BAY-TRAIL) «Instalar Hispa-Pentium» desde el escritorio de la memoria
# (INSTALAR, uinstala.cas): deja instalar=1 en \INSTALAR.ENV y reinicia; el
# arranque siguiente es el de instalar (y se vuelve a poner a 0)
if [ -f /INSTALAR.ENV ]; then
  load_env -f /INSTALAR.ENV instalar
  if [ "$instalar" = 1 ]; then
    set instalar=0
    save_env -f /INSTALAR.ENV instalar
    set default=instalar
    echo "Hispa-Pentium: arranca el instalador (pedido desde el escritorio)"
  fi
fi
G
  # el rótulo, el núcleo, lo que se le dice y, si hace falta, el modo que
  # se le pide a GRUB (después de «multiboot», que pone el de la cabecera)
  entrada() {
    printf 'menuentry "%s" {\n  multiboot /%s %s\n%s' "$1" "$2" "$3" "$MODULOS"
    [ -n "${4:-}" ] && printf '  set gfxpayload=%s\n' "$4"
    [ -n "${5:-}" ] && printf '%s\n' "$5"
    printf '  boot\n}\n'
  }
  N="escritura=usb unidad=X registro"
  # (TERMO) la memoria del Termómetro arranca sola a los 5 s
  if [ -n "${TERMO:-}" ]; then echo "set timeout=5"; fi
  # (UEFI) por UEFI: multiboot2 y module2, y la pantalla del firmware (GOP:
  # «auto», la que dice la pantalla (su EDID) o, si no lo dice, la que ha
  # dejado el firmware; o la elegida en Configuración, o la que se pide; con
  # «keep» no: GRUB, con la consola de texto de EFI, no tiene modo que
  # guardar y el núcleo se quedaría sin pantalla). El cambio de medida en marcha no va (no hay BIOS): Configuración
  # la guarda para el próximo arranque, como en un PC sin la VBE de Bochs
  if [ -n "$EFI_PLAT" ]; then
    M2=$(a_module2 "$MODULOS")
    M2="$M2
"
    I2=$(a_module2 "$INSTALA")
    I2="$I2
"
    echo 'if [ "$grub_platform" = efi ]; then'
    # (CD-MÚSICA) y por UEFI, también primero
    if [ -n "${PRUEBA_CD_MUSICA:-}" ]; then
      menu_efi "1. CD de musica (UEFI): el escritorio y el Reproductor con el CD" ESCRIT8.BIN "escritorio $N amedida reproducecd" "$M2" auto
      menu_efi "2. CD de musica (UEFI, 800 x 600)" ESCRIT8.BIN "escritorio $N reproducecd" "$M2" "800x600x32,800x600,auto"
      menu_efi "3. CD de musica SIN ACPI (UEFI)" ESCRIT8.BIN "escritorio $N sinacpi reproducecd" "$M2" auto
    fi
    # (TERMO) y por UEFI, también primero
    if [ -n "${TERMO:-}" ]; then
      menu_efi "Termometro (UEFI): medir la temperatura (la pantalla a su medida)" ESCRIT8.BIN "escritorio $N amedida termo" "$M2" auto
      # (TERMO 1.2.1) la carga fuerte ya puesta, sin acordarse de la tecla F
      menu_efi "Termometro con carga FUERTE (UEFI; SSE2: para llegar a PL1/PL2)" ESCRIT8.BIN "escritorio $N amedida termo cargafuerte" "$M2" auto
      menu_efi "Termometro (UEFI, 1024 x 600)" ESCRIT6.BIN "escritorio $N termo" "$M2" "1024x600x32,1024x600,auto"
      menu_efi "Termometro (UEFI, 800 x 600)" ESCRIT8.BIN "escritorio $N termo" "$M2" "800x600x32,800x600,auto"
      menu_efi "Termometro SIN ACPI (UEFI)" ESCRIT8.BIN "escritorio $N sinacpi termo" "$M2" auto
      # (TERMO) para aislar un congelado (el Acer One 10): sin el 8042, o con
      # ACPI pero sin mirar sus dispositivos
      menu_efi "Termometro SIN el 8042 (UEFI)" ESCRIT8.BIN "escritorio $N sin8042 termo" "$M2" auto
      menu_efi "Termometro con ACPI sin mirar sus dispositivos (UEFI)" ESCRIT8.BIN "escritorio $N acpisindisp termo" "$M2" auto
      # (RAM) la prueba completa de la memoria, sola al abrirse (termo/ram.c)
      menu_efi "Termometro + prueba COMPLETA de la memoria RAM (UEFI; sola, de 15 min a 1 h)" ESCRIT8.BIN "escritorio $N amedida termo ramcompleta" "$M2" auto
    fi
    # (SDHCI) con PRUEBA_SDHCI=1, la memoria de prueba del eMMC y la tarjeta SD
    # (las tabletas Bay Trail: Acer One 10, Medion S2217), primero: sin ACPI
    # (el Acer se congela con ACPI.BIN), con ACPI, la consola y por PIO
    if [ -n "${PRUEBA_SDHCI:-}" ]; then
      menu_efi "1. eMMC y SD, SIN ACPI: el escritorio (pruebe esta primero)" ESCRIT8.BIN "escritorio $N sinacpi" "$M2" auto
      menu_efi "2. eMMC y SD, CON ACPI: el escritorio (si con la 1 no salen; puede congelarse)" ESCRIT8.BIN "escritorio $N fichaequipo" "$M2" auto
      menu_efi "3. eMMC y SD, SIN ACPI: la consola del nucleo (texto: dice los discos)" SEMILLA.BIN "$N sinacpi" "$M2" auto
      menu_efi "4. eMMC y SD, SIN ACPI, despacio (PIO, 1 bit, sin alta velocidad)" ESCRIT8.BIN "escritorio $N sinacpi sdhcipio sdhci1bit sdhcilento" "$M2" auto
    fi
    # (PAE) la memoria de prueba de PAE (el Dell Chromebook 11, solo UEFI)
    if [ -n "${PRUEBA_PAE:-}" ]; then
      menu_efi "1. Memoria con PAE: el escritorio (pruebe esta primero)" ESCRIT8.BIN "escritorio $N fichaequipo" "$M2" auto
      menu_efi "2. Memoria con PAE: el interprete de ordenes (MEM y PRUEBA LLENA)" SEMILLA.BIN "ordenes $N" "$M2" auto
      menu_efi "3. SIN PAE, como hasta ahora (para comparar)" ESCRIT8.BIN "escritorio $N sinpae" "$M2" auto
      menu_efi "4. Con PAE pero SIN NX (si la 1 falla al abrir algun programa)" ESCRIT8.BIN "escritorio $N sinnx" "$M2" auto
      menu_efi "5. SIN PAE: el interprete de ordenes (MEM y PRUEBA LLENA)" SEMILLA.BIN "ordenes $N sinpae" "$M2" auto
    fi
    if [ -n "${PRUEBA_RED_USB:-}" ]; then
      menu_efi "1. Red USB (RTL8153, UEFI): el escritorio y la ficha del equipo (pruebe esta primero)" ESCRIT8.BIN "escritorio $N fichaequipo" "$M2" auto
      menu_efi "2. Red USB (UEFI): el interprete de ordenes (texto: IPCONFIG, PING)" SEMILLA.BIN "ordenes $N" "$M2" auto
      menu_efi "3. Red USB (UEFI), SIN ACPI: el escritorio (si la 1 se queda colgada)" ESCRIT8.BIN "escritorio $N sinacpi" "$M2" auto
      menu_efi "4. Red USB APAGADA (UEFI): el escritorio sin usar el adaptador (si el teclado deja de ir)" ESCRIT8.BIN "escritorio $N sinredusb fichaequipo" "$M2" auto
    fi
    if [ -n "${PRUEBA_WIFI_SDIO:-}" ]; then
      menu_efi "${W1}Wi-Fi (Realtek por SDIO), SIN ACPI: el escritorio" ESCRIT8.BIN "escritorio $N sinacpi conred" "$M2" auto
      menu_efi "${W2}Wi-Fi, CON ACPI: aprende la controladora y como se enciende (puede congelarse)" ESCRIT8.BIN "escritorio $N conred fichaequipo" "$M2" auto
      menu_efi "${W3}Wi-Fi, SIN ACPI: el interprete de ordenes (texto: REDWIFI /REDES...)" SEMILLA.BIN "ordenes $N sinacpi conred" "$M2" auto
    fi
    if [ -n "${PRUEBA_WIFI_RADIO:-}" ]; then
      menu_efi "1. Wi-Fi con la radio apagada: el escritorio (pide a la BIOS de HP que lo encienda)" ESCRIT8.BIN "escritorio $N conred fichaequipo" "$M2" auto
      menu_efi "2. Wi-Fi con la radio apagada: el interprete de ordenes (texto: REDWIFI /ESTADO)" SEMILLA.BIN "ordenes $N conred fichaequipo" "$M2" auto
      menu_efi "3. Wi-Fi con la radio apagada: el escritorio, sin pedirle nada a la BIOS (solo mirar)" ESCRIT8.BIN "escritorio $N conred fichaequipo hpradiosolover" "$M2" auto
    fi
    # (0.8.12c, el Acer One 10: el Wi-Fi no oía nada) con PRUEBA_WIFI_RECIBE=1
    # (y INSTALADO_SDHCI), primero: el sistema de la memoria SIN ACPI, viendo
    # el eMMC (sdhci=) y pudiendo escribir en él («escritura»): WIFI.BIN lee
    # C:\SDIO.TXT y, con X:\PONWIFI.TXT, se copia a C:\HISPA\WIFI.BIN (lo
    # instalado lo usa sin reinstalar: la entrada 8)
    if [ -n "${PRUEBA_WIFI_RECIBE:-}" ] && [ -n "${INSTALADO_SDHCI:-}" ]; then
      menu_efi "1. Wi-Fi NUEVO, SIN ACPI: el escritorio de esta memoria (y lo pone en el eMMC)" ESCRIT8.BIN "escritorio escritura unidad=X registro sinacpi conred sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "2. Wi-Fi NUEVO, SIN ACPI: el interprete de ordenes (texto: REDWIFI /REDES)" SEMILLA.BIN "ordenes escritura unidad=X registro sinacpi conred sdhci=$INSTALADO_SDHCI" "$M2" auto
    fi
    # (TÁCTIL, 0.8.14) la pantalla táctil del Acer One 10, primero
    if [ -n "${PRUEBA_TACTIL:-}" ] && [ -n "${INSTALADO_SDHCI:-}" ]; then
      menu_efi "1. Pantalla tactil, SIN ACPI: el escritorio de esta memoria (y lo pone en el eMMC)" ESCRIT8.BIN "escritorio escritura unidad=X registro sinacpi conred sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "2. Pantalla tactil, CON ACPI: aprende I2C.TXT y guarda las tablas en la carpeta EQUIPO (puede congelarse)" ESCRIT8.BIN "escritorio $N fichaequipo" "$M2" auto
      menu_efi "3. Pantalla tactil, SIN ACPI: el interprete de ordenes (texto)" SEMILLA.BIN "ordenes escritura unidad=X registro sinacpi sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "4. Pantalla tactil, SIN ACPI, con la X al reves (si el dedo y la flecha van a lados contrarios)" ESCRIT8.BIN "escritorio $N sinacpi tactil=x sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "5. Pantalla tactil, SIN ACPI, con la Y al reves (arriba y abajo cambiados)" ESCRIT8.BIN "escritorio $N sinacpi tactil=y sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "6. Pantalla tactil, SIN ACPI, con X e Y cambiadas (girada 90 grados)" ESCRIT8.BIN "escritorio $N sinacpi tactil=c sdhci=$INSTALADO_SDHCI" "$M2" auto
      printf 'menuentry "9. Lo INSTALADO en el eMMC con el nucleo NUEVO de esta memoria, SIN ACPI (no cambia el eMMC)" {\n  multiboot2 /ESCRIT8.BIN escritorio escritura unidad=C registro sinacpi sdhci=%s\n  set gfxpayload=auto\n  boot\n}\n' "$INSTALADO_SDHCI"
    fi
    # (BT-UART, 0.8.16) el Bluetooth del Acer One 10, primero
    if [ -n "${PRUEBA_BT_UART:-}" ] && [ -n "${INSTALADO_SDHCI:-}" ]; then
      menu_efi "1. Bluetooth, SIN ACPI: el escritorio de esta memoria (y lo pone en el eMMC)" ESCRIT8.BIN "escritorio escritura unidad=X registro sinacpi conred sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "2. Bluetooth, CON ACPI: aprende UART.TXT (y I2C.TXT) y guarda las tablas en la carpeta EQUIPO (puede congelarse)" ESCRIT8.BIN "escritorio $N fichaequipo" "$M2" auto
      menu_efi "3. Bluetooth, SIN ACPI: el interprete de ordenes (texto: BT, BT /BUSCAR...)" SEMILLA.BIN "ordenes escritura unidad=X registro sinacpi sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "4. Bluetooth, SIN ACPI y SIN el Wi-Fi (por si se pisan)" ESCRIT8.BIN "escritorio escritura unidad=X registro sinacpi sinred sdhci=$INSTALADO_SDHCI" "$M2" auto
      menu_efi "5. Bluetooth con la antena FIJA para el Bluetooth (el Wi-Fi se enciende pero casi no oira)" ESCRIT8.BIN "escritorio escritura unidad=X registro sinacpi conred btantena sdhci=$INSTALADO_SDHCI" "$M2" auto
      printf 'menuentry "9. Lo INSTALADO en el eMMC con el nucleo NUEVO de esta memoria, SIN ACPI (no cambia el eMMC)" {\n  multiboot2 /ESCRIT8.BIN escritorio escritura unidad=C registro sinacpi sdhci=%s\n  set gfxpayload=auto\n  boot\n}\n' "$INSTALADO_SDHCI"
    fi
    # (CHROMEBOOK) la memoria de prueba del Dell Chromebook 11 «Candy» (solo UEFI)
    if [ -n "${PRUEBA_CHROMEBOOK:-}" ]; then
      menu_efi "1. Chromebook (Teclado: espanol): el escritorio, con ACPI en marcha (pruebe esta primero)" ESCRIT8.BIN "escritorio $N diteclado" "$M2" auto
      menu_efi "2. Chromebook: como la 1, SIN el touchpad de Elan (si con la 1 se cuelga o la flecha se vuelve loca)" ESCRIT8.BIN "escritorio $N diteclado sinelan" "$M2" auto
      menu_efi "3. Chromebook: como la 1, sin pasar el equipo a modo ACPI (ojo: el boton de encendido apaga de golpe)" ESCRIT8.BIN "escritorio $N diteclado sinmodoacpi" "$M2" auto
      menu_efi "4. Chromebook tratado como una tableta, como el primer dia (si la 1 se congela; sin bateria)" ESCRIT8.BIN "escritorio $N diteclado equipo=tableta" "$M2" auto
      menu_efi "5. Chromebook: el interprete de ordenes (texto), para probar el teclado" SEMILLA.BIN "ordenes $N" "$M2" auto
      menu_efi "6. Chromebook: el escritorio con la fila de arriba como F1 a F10" ESCRIT8.BIN "escritorio $N diteclado filafunciones" "$M2" auto
      menu_efi "7. Chromebook: el Termometro (la temperatura del procesador, con carga): mirela un rato" ESCRIT8.BIN "escritorio $N diteclado termo" "$M2" auto
      # (CHROMEBOOK-SONIDO) por si el sonido (el LPE con su firmware SOF y el MAX98090) dejara el equipo parado
      menu_efi "8. Chromebook: como la 1, SIN el sonido (si con la 1 el equipo se queda parado al arrancar)" ESCRIT8.BIN "escritorio $N diteclado sinsonido" "$M2" auto
      # (PAE, la junta de la 0.8.31) la 1 usa PAE sola si hay memoria por encima de los 4 GB (el de 4 GB: 2 GB
      # están ahí); por si con PAE algo fuera mal: sin PAE (como hasta ahora) y con PAE pero sin NX
      menu_efi "9. Chromebook: como la 1, SIN PAE (solo la memoria de debajo de los 4 GB, como hasta ahora; si la 1 falla)" ESCRIT8.BIN "escritorio $N diteclado sinpae" "$M2" auto
      menu_efi "10. Chromebook: como la 1, con PAE pero SIN NX (si con la 1 falla al abrir algun programa)" ESCRIT8.BIN "escritorio $N diteclado sinnx" "$M2" auto
    fi
    # (NTFS-EXFAT) NTFS y exFAT, primero (los discos de dentro y la SD, de solo lectura)
    if [ -n "${PRUEBA_NTFS_EXFAT:-}" ]; then
      menu_efi "1. NTFS y exFAT, SIN ACPI: el escritorio (Mi equipo: las unidades)" ESCRIT8.BIN "escritorio $N sinacpi${INSTALADO_SDHCI:+ sdhci=$INSTALADO_SDHCI}" "$M2" auto
      menu_efi "2. NTFS y exFAT, SIN ACPI: el interprete de ordenes (texto: DIR, COPY, FSMIRA...)" SEMILLA.BIN "ordenes $N sinacpi${INSTALADO_SDHCI:+ sdhci=$INSTALADO_SDHCI}" "$M2" auto
      menu_efi "3. NTFS y exFAT, SIN ACPI y sin mirar el eMMC ni la SD (si con la 1 algo va mal)" ESCRIT8.BIN "escritorio $N sinacpi" "$M2" auto
    fi
    # (0.8.12b) lo instalado en el eMMC, sin ACPI, desde la memoria
    if [ -n "${INSTALADO_SDHCI:-}" ]; then
      printf 'menuentry "8. Hispa-Pentium INSTALADO en el eMMC, SIN ACPI (desde esta memoria; su menu no se toca)" {\n  search --no-floppy --file /HISPA/NUCLEO.BIN --set=root\n  multiboot2 /HISPA/NUCLEO.BIN escritorio escritura sinacpi registro sdhci=%s\n  set gfxpayload=auto\n  boot\n}\n' "$INSTALADO_SDHCI"
    fi
    menu_efi "Hispa-Pentium 0.8 (UEFI): el escritorio (la medida de la pantalla, o la elegida en Configuracion)" ESCRIT8.BIN "escritorio $N" "$M2" auto '  if [ "$modo" = auto ]; then
    set gfxpayload=auto
  elif [ -n "$modo" ]; then
    echo "Hispa-Pentium: la pantalla, a $pantalla (si el firmware no la da, la que hay)"
    set gfxpayload="${pantalla}x32,${pantalla},auto"
  fi'
    menu_efi "Hispa-Pentium 0.8 (UEFI): el escritorio a la medida de la pantalla" ESCRIT8.BIN "escritorio $N amedida" "$M2" auto
    menu_efi "Hispa-Pentium 0.8 (UEFI): el escritorio (1024 x 600)" ESCRIT6.BIN "escritorio $N" "$M2" "1024x600x32,1024x600,auto"
    menu_efi "Hispa-Pentium 0.8 (UEFI): el escritorio (1366 x 768)" ESCRIT13.BIN "escritorio $N" "$M2" "1366x768x32,1366x768,auto"
    menu_efi "Hispa-Pentium 0.8 (UEFI): el escritorio (1024 x 768)" ESCRIT10.BIN "escritorio $N" "$M2" "1024x768x32,1024x768,auto"
    menu_efi "Hispa-Pentium 0.8 (UEFI): el escritorio SIN tocar el USB, los discos, la red ni ACPI" ESCRIT8.BIN "escritorio sindisco sinusb sinred sinacpi" "$M2" auto
    cat <<'G'
menuentry "Ver los modos de video que da el firmware (GOP) de este equipo" {
  insmod videoinfo
  set pager=1
  videoinfo
  echo
  echo "Los modos de 32 bits valen. Pulse Intro para volver."
  read nada
}
G
    menu_efi "Hispa-Pentium 0.8 (UEFI): el interprete de ordenes (texto, en la pantalla del firmware)" SEMILLA.BIN "ordenes $N" "$M2" auto
    menu_efi "Hispa-Pentium 0.8 (UEFI): la consola del nucleo: dice los discos y el USB que encuentra" SEMILLA.BIN "$N" "$M2" auto
    menu_efi "Instalar Hispa-Pentium 0.8 en el disco duro (o en una tarjeta SD)" SEMILLA.BIN "instalar unidad=M${INSTALAR_MAS:+ $INSTALAR_MAS}" "$I2" auto
    cat <<'G'
menuentry "Diagnostico (UEFI): la pantalla, la memoria, el PCI y ACPI (para hacer una foto)" {
  set pager=1
  echo "== Hispa-Pentium: diagnostico del arranque por UEFI =="
  echo "-- la pantalla (GOP): los modos y el de ahora (su direccion) --"
  videoinfo
  echo "-- el procesador (cpuid -l: 64 bits) --"
  if cpuid -l; then echo "64 bits: si"; else echo "64 bits: no"; fi
  echo "-- las tablas de ACPI (HPET: el reloj que sustituye al 8254) --"
  lsacpi
  echo "-- la tabla del sistema de EFI --"
  lsefisystab
  echo "-- el PCI (clase 0300: la pantalla; 0C03: USB; 0108: NVMe) --"
  lspci
  echo "-- el mapa de memoria --"
  lsmmap
  echo
  echo "Haga una foto de cada pantalla. Pulse Intro para volver."
  read nada
}
G
    cat <<'G'
menuentry "Volver a la configuracion del firmware (UEFI)" {
  fwsetup
}
else
G
  fi
  # (TERMO) la memoria del Termómetro, por la BIOS: primero (y sola, a los 5 s).
  # Con «auto», la VBE de GRUB pone la medida que dice la pantalla (su EDID)
  # y, si no la dice, 640 x 480 (el MSI GT80, con su panel de 1920 x 1080, se
  # veía enorme): GRUB no deja saber desde el menú si hay EDID, así que la
  # primera pide 1920 x 1080, 1366 x 768 o 1024 x 768 (la primera que dé la
  # BIOS) y solo si no, «auto»; la de la pantalla (EDID), en la segunda
  # (NTFS-EXFAT) por la BIOS (CSM), lo mismo
  if [ -n "${PRUEBA_NTFS_EXFAT:-}" ]; then
    entrada "1. NTFS y exFAT, SIN ACPI: el escritorio (BIOS)" ESCRIT8.BIN "escritorio $N sinacpi"
    entrada "2. NTFS y exFAT, SIN ACPI: el interprete de ordenes (BIOS, texto)" SEMILLA.BIN "ordenes $N sinacpi"
  fi
  # (CD-MÚSICA) por la BIOS (CSM), lo mismo
  if [ -n "${PRUEBA_CD_MUSICA:-}" ]; then
    entrada "1. CD de musica (BIOS): el escritorio y el Reproductor con el CD" ESCRIT8.BIN "escritorio $N amedida reproducecd" "auto"
    entrada "2. CD de musica (BIOS, 800 x 600)" ESCRIT8.BIN "escritorio $N reproducecd"
    entrada "3. CD de musica SIN ACPI (BIOS)" ESCRIT8.BIN "escritorio $N sinacpi reproducecd"
  fi
  if [ -n "${TERMO:-}" ]; then
    entrada "Termometro: medir la temperatura (1920 x 1080, 1366 x 768 o 1024 x 768)" ESCRIT8.BIN "escritorio $N termo" "1920x1080x32,1920x1080x24,1366x768x32,1366x768x24,1024x768x32,1024x768x24,auto"
    entrada "Termometro con carga FUERTE (SSE2: para llegar a PL1/PL2)" ESCRIT8.BIN "escritorio $N termo cargafuerte" "1920x1080x32,1920x1080x24,1366x768x32,1366x768x24,1024x768x32,1024x768x24,auto"
    entrada "Termometro (la medida que diga la pantalla; si no la dice, 640 x 480)" ESCRIT8.BIN "escritorio $N amedida termo" "auto"
    entrada "Termometro (1024 x 600)" ESCRIT6.BIN "escritorio $N termo"
    entrada "Termometro (800 x 600)" ESCRIT8.BIN "escritorio $N termo"
    entrada "Termometro SIN ACPI (si se queda colgado al arrancar: sin zonas ni bateria)" ESCRIT8.BIN "escritorio $N sinacpi termo"
    entrada "Termometro SIN el 8042 (el teclado y el raton PS/2)" ESCRIT8.BIN "escritorio $N sin8042 termo"
    entrada "Termometro + prueba COMPLETA de la memoria RAM (sola al abrirse; de 15 min a 1 h)" ESCRIT8.BIN "escritorio $N termo ramcompleta" "1920x1080x32,1920x1080x24,1366x768x32,1366x768x24,1024x768x32,1024x768x24,auto"
  fi
  # (SDHCI) la memoria de prueba del eMMC y la SD, por la BIOS (el Medion con la HispaBIOS)
  if [ -n "${PRUEBA_SDHCI:-}" ]; then
    entrada "1. eMMC y SD, SIN ACPI: el escritorio (pruebe esta primero)" ESCRIT8.BIN "escritorio $N sinacpi"
    entrada "2. eMMC y SD, CON ACPI: el escritorio (si con la 1 no salen; puede congelarse)" ESCRIT8.BIN "escritorio $N fichaequipo"
    entrada "3. eMMC y SD, SIN ACPI: la consola del nucleo (texto: dice los discos)" SEMILLA.BIN "$N sinacpi"
    entrada "4. eMMC y SD, SIN ACPI, despacio (PIO, 1 bit, sin alta velocidad)" ESCRIT8.BIN "escritorio $N sinacpi sdhcipio sdhci1bit sdhcilento"
  fi
  if [ -n "${PRUEBA_PAE:-}" ]; then
    entrada "1. Memoria con PAE: el escritorio (pruebe esta primero)" ESCRIT8.BIN "escritorio $N fichaequipo"
    entrada "2. Memoria con PAE: el interprete de ordenes (MEM y PRUEBA LLENA)" SEMILLA.BIN "ordenes $N"
    entrada "3. SIN PAE, como hasta ahora (para comparar)" ESCRIT8.BIN "escritorio $N sinpae"
    entrada "4. Con PAE pero SIN NX (si la 1 falla al abrir algun programa)" ESCRIT8.BIN "escritorio $N sinnx"
  fi
  if [ -n "${PRUEBA_RED_USB:-}" ]; then
    entrada "1. Red USB (RTL8153): el escritorio y la ficha del equipo (pruebe esta primero)" ESCRIT8.BIN "escritorio $N fichaequipo"
    entrada "2. Red USB: el interprete de ordenes (texto: IPCONFIG, PING)" SEMILLA.BIN "ordenes $N"
    entrada "3. Red USB, SIN ACPI: el escritorio (si la 1 se queda colgada)" ESCRIT8.BIN "escritorio $N sinacpi"
    entrada "4. Red USB APAGADA: el escritorio sin usar el adaptador (si el teclado deja de ir)" ESCRIT8.BIN "escritorio $N sinredusb fichaequipo"
  fi
  if [ -n "${PRUEBA_WIFI_SDIO:-}" ]; then
    entrada "${W1}Wi-Fi (Realtek por SDIO), SIN ACPI: el escritorio" ESCRIT8.BIN "escritorio $N sinacpi conred"
    entrada "${W2}Wi-Fi, CON ACPI: aprende la controladora y como se enciende (puede congelarse)" ESCRIT8.BIN "escritorio $N conred fichaequipo"
    entrada "${W3}Wi-Fi, SIN ACPI: el interprete de ordenes (texto: REDWIFI /REDES...)" SEMILLA.BIN "ordenes $N sinacpi conred"
  fi
  if [ -n "${PRUEBA_WIFI_RADIO:-}" ]; then
    entrada "1. Wi-Fi con la radio apagada: el escritorio (pide a la BIOS de HP que lo encienda)" ESCRIT8.BIN "escritorio $N conred fichaequipo"
    entrada "2. Wi-Fi con la radio apagada: el interprete de ordenes (texto: REDWIFI /ESTADO)" SEMILLA.BIN "ordenes $N conred fichaequipo"
    entrada "3. Wi-Fi con la radio apagada: el escritorio, sin pedirle nada a la BIOS (solo mirar)" ESCRIT8.BIN "escritorio $N conred fichaequipo hpradiosolover"
  fi
  # [EDID] la primera, con la medida de PANTALLA.ENV si la hay (y lo dice
  # antes de arrancar); «a la medida», con «amedida» (el núcleo sabe así
  # que la que pone GRUB es la de la pantalla)
  entrada "Hispa-Pentium 0.8: el escritorio (800 x 600, o la elegida en Configuracion)" ESCRIT8.BIN "escritorio $N" "" '  if [ -n "$modo" ]; then
    echo "Hispa-Pentium: la pantalla, a $pantalla (si la BIOS no la da, otra)"
    set gfxpayload=$modo
  fi'
  entrada "Hispa-Pentium 0.8: el escritorio a la medida de la pantalla" ESCRIT8.BIN "escritorio $N amedida" "auto"
  entrada "Hispa-Pentium 0.8: el escritorio (1024 x 600)" ESCRIT6.BIN "escritorio $N"
  entrada "Hispa-Pentium 0.8: el escritorio (1366 x 768)" ESCRIT13.BIN "escritorio $N"
  entrada "Hispa-Pentium 0.8: el escritorio (1024 x 768)" ESCRIT10.BIN "escritorio $N"
  entrada "Hispa-Pentium 0.8: el escritorio SIN tocar el USB, los discos, la red ni ACPI (como la 0.5)" ESCRIT8.BIN "escritorio sindisco sinusb sinred sinacpi"
  cat <<'G'
menuentry "Ver los modos de video que da la BIOS de este equipo" {
  insmod videoinfo
  set pager=1
  videoinfo
  echo
  echo "Los modos de 32, 24 o 16 bits (Direct color) valen. Pulse Intro para volver."
  read nada
}
G
  entrada "Hispa-Pentium 0.8: el interprete de ordenes (modo texto)" SEMILLA.BIN "ordenes $N"
  entrada "Hispa-Pentium 0.8: la consola del nucleo (modo texto): dice los discos y el USB que encuentra" SEMILLA.BIN "$N"
  printf 'menuentry "Instalar Hispa-Pentium 0.8 en el disco duro" {\n  multiboot /SEMILLA.BIN instalar unidad=M%s\n%s  boot\n}\n' "${INSTALAR_MAS:+ $INSTALAR_MAS}" "$INSTALA"
  # (0.8.20) «hidwindows» (CD-USB-2.3): el USB 1.1 de los portátiles de hacia el 2000
  # (OHCI, como el TravelMate 632XV), como lo prepara Windows; no va por omisión
  # todavía. Al final del menú: las entradas de antes siguen en su sitio
  entrada "Portatiles de hacia el 2000 (USB 1.1, como el TravelMate): el escritorio, el USB como Windows" ESCRIT8.BIN "escritorio $N hidwindows"
  # (ARRANQUE-SEGURO) a prueba de fallos: sin los servicios que hacen de driver
  # (los que el arranque seguro desactiva solo si cuelgan dos veces seguidas)
  entrada "Hispa-Pentium 0.8: a prueba de fallos (sin ACPI, la red, el Wi-Fi, el sonido ni el Bluetooth)" ESCRIT8.BIN "escritorio $N minimo"
  printf 'menuentry "Portatiles de hacia el 2000 (USB 1.1): instalar en el disco duro, con el USB como Windows" {\n  multiboot /SEMILLA.BIN instalar unidad=M hidwindows%s\n%s  boot\n}\n' "${INSTALAR_MAS:+ $INSTALAR_MAS}" "$INSTALA"
  [ -n "$EFI_PLAT" ] && echo fi         # (UEFI)
} > $W/m/boot/grub/grub.cfg
# (BAY-TRAIL) las entradas de instalar (la de UEFI y la de la BIOS), con su
# nombre para «set default=instalar»; y \INSTALAR.ENV (1024 octetos, como
# los de GRUB: save_env escribe en su sitio)
sed -i 's/^\(menuentry "Instalar Hispa-Pentium 0\.8 en el disco duro[^"]*"\) {$/\1 --id instalar {/' $W/m/boot/grub/grub.cfg
{ printf '# GRUB Environment Block\ninstalar=0\n'; head -c 1024 /dev/zero | tr '\0' '#'; } | head -c 1024 > $W/m/INSTALAR.ENV
grub-install --target=i386-pc --boot-directory=$W/m/boot --modules="part_msdos fat multiboot all_video videoinfo read echo" $L > $W/grub.txt 2>&1 || { cat $W/grub.txt; exit 1; }
# (UEFI) el GRUB EFI, en \EFI\BOOT, y lo que hay que saber
if [ -n "$EFI_PLAT" ]; then
  haz_efi $W/m || { echo "usb.sh: no se puede hacer el GRUB EFI"; exit 1; }
  leeme_uefi $W/m
  echo "usb.sh: (UEFI) arranca también por UEFI: $EFI_PLAT"
fi
# (sinfwintel.sh) y, con todo ya dentro, otra vez: en la memoria entera
bash $AQUI/sinfwintel.sh usb.sh $W/m
sync
umount $W/m
losetup -d $L
L=
cp $IMG "$OUT"
# (sinfwintel.sh) y la imagen ya hecha, por dentro
bash $AQUI/sinfwintel.sh usb.sh "$OUT" || { rm -f "$OUT"; exit 1; }
echo "usb.sh: $OUT, $(($(stat -c %s "$OUT") / 1048576)) MB"
