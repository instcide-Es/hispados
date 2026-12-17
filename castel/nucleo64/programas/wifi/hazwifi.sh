#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wifi/hazwifi.sh SALIDA [chip|chip4313]
# Hace WIFID, el servicio Wi-Fi de Hispa-64 (docs/64/HISPA-64.md, sección
# 30): servicio64.c de aquí con el núcleo Wi-Fi de wifi/ (la gestión 802.11,
# WPA2 y la radio simulada, propios; el controlador propio de las Intel
# 7265/3165; brcmsmac y brcmutil, ISC, y bcma, GPL-2.0, de Linux 5.10, para
# las Broadcom; ath9k de Linux, ISC, para las Atheros), los mismos fuentes que
# WIFI.BIN de Hispa-Pentium, para 64 bits (-DHL_H64), como un programa ELF64
# estático sin biblioteca. Y WIFI, la orden (wifi.c, con musl:
# [h64-prueba-wifi] y PRUEBAWIFI, la prueba de estabilidad, pruebawifi.c, con
# libcurl y BearSSL;
# CC_MUSL=ruta de musl-gcc o el cruzado; si no, la de build/musl).
# Con «chip», WIFISIM: el mismo, con el modelo de la BCM43224 de
# tests/wifi/tarjeta_sim.c dentro (el controlador de verdad contra una tarjeta
# de mentira); con «chip4313», contra una BCM4313.
# Los objetos, en build/wifi64*/ (solo lo que ha cambiado). Sin «make -j».
set -e
# la fecha de __DATE__: fija, para que salga igual octeto a octeto
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1795867200}    # 28/11/2026 12:00 UTC (etapa 13)
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
SAL=$(readlink -f "${1:?uso: hazwifi.sh SALIDA [chip|chip4313]}")
cd "$RAIZ"
O=build/wifi64; CHIP=; NOMBRE=WIFID
if [ "${2:-}" = chip ]; then O=build/wifi64-chip; CHIP="-DHL_SIMULA_ES -DCHIP_SIMULADO -Itests/wifi"; NOMBRE=WIFISIM; fi
if [ "${2:-}" = chip4313 ]; then O=build/wifi64-chip4313; CHIP="-DHL_SIMULA_ES -DCHIP_SIMULADO -DTSIM_4313 -Itests/wifi"; NOMBRE=WIFISIM4313; fi
mkdir -p $O "$SAL"
BASEF="-m64 -std=gnu11 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables
       -fno-strict-aliasing -fno-common -fno-builtin -nostdinc -isystem $(gcc -print-file-name=include)
       -ffunction-sections -fdata-sections -D__HISPA__ -DHL_PENTIUM -DHL_H64 $CHIP"
WINC="-Iwifi/compat -Iwifi/compat/include -Iwifi/linux/include -Iwifi/linux/brcminc -Iwifi/linux/brcmsmac
      -Iwifi/linux/brcmsmac/phy -Iwifi/linux/bcma -Iwifi/linux -Iwifi/nucleo -I$AQUI"
WCF="$BASEF $WINC -DCONFIG_BCMA_HOST_PCI -DCONFIG_BCMA_HOST_PCI_POSSIBLE -DCONFIG_BCMA_DRIVER_PCI"
AINC="-Iwifi/compat -Iwifi/compat/include -Iwifi/linux/include -Iwifi/linux/ath -Iwifi/linux/ath/ath9k -Iwifi/linux -Iwifi/nucleo"
ACF="$BASEF $AINC -DCONFIG_ATH_DEBUG -DCONFIG_ATH9K_RFKILL"
CABS=$(ls tests/wifi/*.h wifi/compat/*.h wifi/nucleo/*.h wifi/linux/brcmsmac/*.h wifi/linux/brcmsmac/phy/*.h wifi/linux/bcma/*.h \
       wifi/linux/include/linux/bcma/*.h wifi/linux/ath/*.h wifi/linux/ath/ath9k/*.h "$AQUI"/*.h)
NUEVA=0
[ -f $O/.hecho ] || NUEVA=1
for h in $CABS; do [ -f $O/.hecho ] && [ "$h" -nt $O/.hecho ] && NUEVA=1; done
OBJS=
cc() {
  local o=$O/$1 f=$2; shift 2
  if [ $NUEVA = 1 ] || [ ! -f $o ] || [ $f -nt $o ]; then
    # shellcheck disable=SC2068
    nice gcc $@ -c $f -o $o
  fi
  OBJS="$OBJS $o"
}
LINUXF="-w -Werror=implicit-function-declaration -Werror=int-conversion -Werror=incompatible-pointer-types -Werror=return-type"
PROPIAF="-Wall -Wno-unused -Wno-packed-not-aligned -Werror=implicit-function-declaration -Werror=int-conversion"
for f in wifi/linux/brcmsmac/*.c wifi/linux/brcmsmac/phy/*.c wifi/linux/brcmutil/*.c wifi/linux/bcma/*.c wifi/linux/cordic.c; do
  # shellcheck disable=SC2086
  cc $(basename $f .c).o $f $WCF $LINUXF
done
PROPIOS="wifi/compat/base.c wifi/nucleo/radio_brcm.c wifi/nucleo/w80211.c wifi/nucleo/wpa.c wifi/nucleo/sim.c
         wifi/nucleo/radio_iwl.c wifi/nucleo/radio_iwl_pc.c wifi/nucleo/iwl_fw.c $AQUI/servicio64.c"
[ -n "$CHIP" ] && PROPIOS="$PROPIOS tests/wifi/tarjeta_sim.c"
for f in $PROPIOS; do
  # shellcheck disable=SC2086
  cc $(basename $f .c).o $f $WCF $PROPIAF
done
for f in wifi/linux/ath/*.c; do
  # shellcheck disable=SC2086
  cc ath_$(basename $f .c).o $f $ACF $LINUXF
done
for f in wifi/linux/ath/ath9k/*.c; do
  # shellcheck disable=SC2086
  cc ath9k_$(basename $f .c).o $f $ACF $LINUXF
done
# shellcheck disable=SC2086
cc radio_ath9k.o wifi/nucleo/radio_ath9k.c $ACF $PROPIAF
# shellcheck disable=SC2086
ld -static -nostdlib --gc-sections -z noexecstack -e _start -o $O/$NOMBRE.elf $OBJS
strip -o "$SAL/$NOMBRE" $O/$NOMBRE.elf
touch $O/.hecho
# la orden WIFI (con musl), con el WIFID normal
if [ -z "$CHIP" ]; then
  M=${CC_MUSL:-$RAIZ/build/musl/bin/musl-gcc}
  if [ -x "$M" ]; then
    nice "$M" -O2 -Wall -Wno-unused-result -fno-stack-protector -static -I"$AQUI" -o "$SAL/WIFI" "$AQUI/wifi.c"
    strip --strip-unneeded "$SAL/WIFI"
    # [h64-prueba-wifi] PRUEBAWIFI, la prueba de estabilidad del Wi-Fi
    # (pruebawifi.c, docs/64/HISPA-64.md, sección 76), con libcurl y BearSSL
    # (los de hazcurl.sh, como ACTUALIZAR)
    OC=$RAIZ/build/curl-obj; OB=$RAIZ/build/bearssl64-obj
    if [ -f "$OC/libcurl.a" ] && [ -f "$OB/libbearssl.a" ] && [ -f "$OC/src/ca_embed.o" ]; then
      nice "$M" -O2 -Wall -Wno-unused-result -fno-stack-protector -static -DCURL_STATICLIB -I"$AQUI" \
        -I"$RAIZ/terceros/curl/include" -I"$RAIZ/terceros/bearssl/inc" -o "$SAL/PRUEBAWIFI" "$AQUI/pruebawifi.c" \
        "$OC/src/ca_embed.o" "$OC/libcurl.a" "$OB/libbearssl.a" -pthread
      strip --strip-unneeded "$SAL/PRUEBAWIFI"
    else
      echo "hazwifi: sin libcurl ni BearSSL (hazcurl.sh): sin PRUEBAWIFI" >&2
    fi
  else
    echo "hazwifi: sin musl ($M): sin la orden WIFI" >&2
  fi
fi
