#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/imagen_vps.sh - Hispa-Servidor en un VPS (docs/64/SERVIDOR.md,
# «Hispa-Servidor en un VPS»): la imagen de disco YA INSTALADA, para volcarla
# entera (dd) en el disco de un VPS desde su sistema de rescate, sin ISO.
#   imagen_vps.sh ISO SALIDA [TAMAÑO]
# ISO: la de la edición servidor (imagen.sh con EDICION=servidor). Arranca
# esa ISO en QEMU como una máquina de Hetzner Cloud (q35, SeaBIOS, el disco
# en virtio-scsi solo de hoy detrás de un puerto raíz de PCIe, como un cx23)
# y hace la instalación de verdad: INSTALAR desde el menú del CD, en el disco
# virtual entero (GPT; el arranque por BIOS, el core.img de GRUB en su
# partición de 1 MB; y por UEFI, en la partición EFI). Nada de cuentas: la
# primera entrada guiada, en el VPS (por su consola web o por SSH con la
# llave que se deja desde el rescate).
# TAMAÑO: el del disco de la imagen (4G por omisión; lo que se vuelca). Al
# arrancar en un disco mayor, la casa crece hasta el final (Casa64.crece:
# la GPT y su FAT32; INSTALAR la deja lista para crecer hasta 128-256 GB).
# Deja en SALIDA:
#   hispa-servidor-vps.img       el disco (crudo, disperso)
#   hispa-servidor-vps.img.xz    el mismo, con xz (lo que se baja en el rescate)
#   SHA256SUMS                   las sumas de los dos
#   instalar.txt                 lo que dijo la máquina al instalar (el puerto serie)
# Si la ISO es solo de pruebas (imagen.sh con CLAVE_PQ_PENDIENTE=1: deja
# SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT a su lado), los nombres llevan «-ENSAYO»
# (hispa-servidor-vps-ENSAYO.img...) y va un LEEME-ENSAYO.TXT: de ensayo, no
# para producción.
# Necesita qemu-system-x86_64 (mejor con KVM), python3 y xz. Nada como root.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
ISO=${1:?uso: imagen_vps.sh ISO SALIDA [TAMAÑO]}
S=${2:?uso: imagen_vps.sh ISO SALIDA [TAMAÑO]}
TAM=${3:-4G}
[ -s "$ISO" ] || { echo "imagen_vps: no está la ISO «$ISO»" >&2; exit 2; }
mkdir -p "$S"; S=$(cd "$S" && pwd)
ENSAYO=""
[ -f "$(dirname "$ISO")/SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT" ] && ENSAYO=-ENSAYO
IMG=$S/hispa-servidor-vps$ENSAYO.img
rm -f "$S"/hispa-servidor-vps*.img "$S"/hispa-servidor-vps*.img.xz "$S/LEEME-ENSAYO.TXT"
MQ=$S/.mon.sock; SER=$S/instalar.txt
rm -f "$IMG" "$IMG.xz" "$S/SHA256SUMS" "$MQ" "$SER"
truncate -s "$TAM" "$IMG"
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm"
SQ() { iconv -f CP437 -t UTF-8 "$SER" 2> /dev/null | tr -d '\r'; }
espera() { local k; for k in $(seq 1 $(($2 * 2))); do SQ | grep -qE -- "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
cuenta() { SQ | grep -cE -- "$1"; }
tecla() { python3 -I "$AQUI/programas/teclas.py" "$MQ" "$1{intro}" > /dev/null 2>&1; sleep 0.7; }
echo "imagen_vps: instalando en un disco de $TAM (q35, SeaBIOS, virtio-scsi)..."
# shellcheck disable=SC2086
setsid timeout 1800 qemu-system-x86_64 $KV -machine q35 -cpu max -smp 2 -m 2048 -display none -no-reboot \
  -serial file:"$SER" -monitor unix:"$MQ",server,nowait -cdrom "$ISO" -boot d -nic none \
  -device pcie-root-port,id=rp1,bus=pcie.0,chassis=1,addr=2.0 \
  -device virtio-scsi-pci,disable-legacy=on,id=vs,bus=rp1 \
  -drive file="$IMG",if=none,id=d0,format=raw -device scsi-hd,drive=d0,bus=vs.0 > /dev/null 2>&1 &
QP=$!
bien=0
CD="ha arrancado del CD \(o de la memoria USB\) de instalación"
if espera "$CD" 300; then
  tecla 1
  espera "^INSTALAR: elegir: ¿En qué disco" 60 && sleep 1 && tecla 1 \
    && espera "^INSTALAR: elegir: ¿Qué se hace" 30 && sleep 1 && tecla 1 \
    && espera "^INSTALAR: pregunta: Para seguir" 30 && sleep 1 && tecla BORRAR \
    && espera "^INSTALAR: espera: Pulse Intro para acabar" 900 && sleep 1 && tecla "" \
    && { for _ in $(seq 1 60); do [ "$(cuenta "$CD")" -ge 2 ] && break; sleep 0.5; done; [ "$(cuenta "$CD")" -ge 2 ]; } \
    && tecla 2 && bien=1
fi
for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
kill -- -"$QP" 2> /dev/null; wait "$QP" 2> /dev/null
rm -f "$MQ"
if [ $bien != 1 ] || ! SQ | grep -q "^INSTALAR: instalado en virtio0: .*edición servidor"; then
  echo "imagen_vps: MAL: la instalación no ha acabado bien:" >&2
  SQ | grep -aE "^INSTALAR|MAL|parado|virtio" | tail -8 >&2
  exit 1
fi
SQ | grep -a "^INSTALAR: instalado en virtio0"
echo "imagen_vps: comprimiendo (xz)..."
xz -T0 -6 -k -c "$IMG" > "$IMG.xz" || { echo "imagen_vps: MAL: xz" >&2; exit 1; }
if [ -n "$ENSAYO" ]; then
  cat > "$S/LEEME-ENSAYO.TXT" << 'FIN'
Hispa-Servidor: imagen de disco ya instalada, para un VPS (volcarla con dd
desde el sistema de rescate: docs/64/SERVIDOR.md, apartado 20.2).

  DE ENSAYO: NO PARA PRODUCCIÓN.

Se hizo con una ISO solo de pruebas (imagen.sh con CLAVE_PQ_PENDIENTE=1): sin
la clave ML-DSA-65 de las actualizaciones: su ACTUALIZAR no acepta ningún
catálogo (no se actualiza). Sirve para ensayar el volcado, el arranque y la
primera entrada guiada; no para un servidor de verdad ni para darla a nadie.
La de producción sale de la ISO firmada, sin «-ENSAYO» en el nombre.
FIN
fi
( cd "$S" && sha256sum "$(basename "$IMG")" "$(basename "$IMG").xz" $( [ -n "$ENSAYO" ] && echo LEEME-ENSAYO.TXT) > SHA256SUMS )
[ -n "$ENSAYO" ] && echo "imagen_vps: DE ENSAYO (la ISO es solo de pruebas, CLAVE_PQ_PENDIENTE=1): NO PARA PRODUCCIÓN; ver LEEME-ENSAYO.TXT"
echo "imagen_vps: hecho: $IMG ($TAM; $(du -m "$IMG" | cut -f1) MB ocupados) y $(basename "$IMG").xz ($(( $(stat -c %s "$IMG.xz") / 1048576 )) MB)"
cat "$S/SHA256SUMS"
