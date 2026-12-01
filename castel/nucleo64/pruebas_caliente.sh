# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_caliente.sh - Hispa-64, [h64-archivos]: las memorias USB
# enchufadas en marcha y expulsarlas (docs/64/HISPA-64.md, «Las memorias USB
# en caliente y expulsar»). Lo lee pruebas.sh (con «.», después de las
# pruebas del USB de la etapa 6: usa sus T, MODS, DBG, AQUI, ok, ko, serie,
# hay y las memorias de hazusb.sh en $T/usbd).
#
# Por multiboot, con el intérprete (sin «escribir»: las memorias de en
# marcha se escriben igual) y un xHCI sin nada; MEXPULSA (programas/musl/
# mexpulsa.c) pide, por la salida, que se enchufe o se quite una memoria, y
# aquí se hace con el monitor de QEMU: device_add y device_del de
# usb-storage (la tercera, con drive_add: al quitar una, QEMU suelta su
# disco). Después, desde el anfitrión: fsck.fat de la memoria expulsada y
# NUEVO.TXT, con mtools.
rm -rf "$T/wcal"; mkdir -p "$T/wcal"
cp "$T/usbd/usbfat.img" "$T/usbd/usbexfat.img" "$T/wcal/"
SC=$T/wcal/serie.txt; MC=$T/wcal/mon.sock
rm -f "$SC" "$MC"
monc() { python3 -I "$AQUI/pantallazo.py" orden "$MC" "$1" > /dev/null 2>&1; }
esperac() {   # TEXTO SEGUNDOS
  local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SC" | grep -q -- "$1" && return 0; sleep 0.2; done; return 1
}
timeout 400 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "apagar sinpruebas sinmusl ordenes sincasa" -display none -serial file:"$SC" \
  -monitor unix:"$MC",server,nowait $DBG -no-reboot -nic none -m 512 -machine q35 -smp 2 -device qemu-xhci,id=xhci -device intel-hda -device hda-output,audiodev=sc -audiodev none,id=sc \
  -drive if=none,id=u1,format=raw,file="$T/wcal/usbfat.img" -drive if=none,id=u2,format=raw,file="$T/wcal/usbexfat.img" > /dev/null 2>&1 &
qc=$!
bienc=1
pasoc() { if ! esperac "$1" "$2"; then bienc=0; echo "  (memorias en caliente: no llega «$1»)"; fi; }
pasoc "^/> " 90
python3 -I "$AQUI/programas/teclas.py" "$MC" 'MEXPULSA USBFAT USBEXFAT{intro}' > /dev/null 2>&1
pasoc "^MEXPULSA: pida 1$" 30
monc "device_add usb-storage,bus=xhci.0,drive=u1,id=m1"
pasoc "^MEXPULSA: expulsada; quite$" 60
monc "device_del m1"
pasoc "^MEXPULSA: pida 2$" 30
monc "device_add usb-storage,bus=xhci.0,drive=u2,id=m2"
pasoc "^MEXPULSA: abierto; quite$" 60
monc "device_del m2"
pasoc "^MEXPULSA: pida 3$" 60
monc "drive_add 0 if=none,id=u3,format=raw,file=$T/wcal/usbfat.img"
monc "device_add usb-storage,bus=xhci.0,drive=u3,id=m3"
pasoc "^MEXPULSA: expulsada; quite$" 60
sleep 0.5
monc "device_del m3"
pasoc "^MEXPULSA: \(todo bien\|[0-9]* mal\)" 30
sleep 1
python3 -I "$AQUI/programas/teclas.py" "$MC" 'salir{intro}' > /dev/null 2>&1
wait $qc; cc=$?
v=$(serie "$SC")
dd if="$T/wcal/usbfat.img" of="$T/wcal/usbfat.part" bs=512 skip=2048 status=none
FS=$(fsck.fat -n "$T/wcal/usbfat.part" 2>&1 | tail -1)
NV=$(mtype -i "$T/wcal/usbfat.part" ::NUEVO.TXT 2> /dev/null)
if [ $bienc = 1 ] && [ $cc = 85 ] && grep -q "^MEXPULSA: todo bien ([0-9]* pruebas)$" <<< "$v" \
   && grep -q "^Discos: se ha enchufado usb0: «QEMU    QEMU HARDDISK», 64,0 MB, tabla MBR; se puede escribir$" <<< "$v" \
   && grep -q "^Discos: montado /usb0p1: FAT32 «USBFAT», " <<< "$v" \
   && grep -q "^Discos: expulsado /usb0p1; la memoria usb0 parada: ya se puede quitar$" <<< "$v" \
   && grep -q "^Discos: se ha enchufado usb1: .*, sin tabla: un volumen entero; se puede escribir$" <<< "$v" \
   && grep -q "^Discos: montado /usb1: exFAT «USBEXFAT», " <<< "$v" \
   && grep -q "^Discos: /usb1 fuera (la memoria se ha quitado sin expulsarla; 1 archivos o carpetas abiertos: darán EIO)$" <<< "$v" \
   && grep -q "^Discos: montado /usb2p1: FAT32 «USBFAT», " <<< "$v" \
   && [ "$(grep -c 'Discos: se ha quitado usb' <<< "$v")" = 3 ] && [ "$(grep -c 'USB: se ha desenchufado ' <<< "$v")" = 3 ] \
   && grep -q "^  /dev/mixer: el volumen general, bien$" <<< "$v" \
   && grep -q "^El intérprete de órdenes ha acabado (código 0).$" <<< "$v" && ! grep -q "MAL:\|parado" <<< "$v" \
   && grep -q "is clean\|^/dev\|files" <<< "$FS" && ! fsck.fat -n "$T/wcal/usbfat.part" 2>&1 | grep -qi "dirty\|differ\|free cluster" \
   && [ "$NV" = "Escrito con la memoria enchufada en marcha: ñandú y pingüino." ]; then
  ok "[h64-archivos] las memorias USB en marcha: enchufada (device_add) se monta sola, de escribir sin «escribir»; la etiqueta (FS_IOC_GETFSLABEL), umount2 con algo abierto (EBUSY), expulsada (0, ya no está en «/», START STOP UNIT) y quitada sin quejas; /dev/mixer (el volumen general); otra quitada sin expulsar con un archivo abierto (EIO, nada colgado); la primera otra vez en otro hueco (/usb2p1) con NUEVO.TXT; $(grep '^MEXPULSA: todo bien' <<< "$v" | sed 's/^MEXPULSA: //'); desde el anfitrión, fsck.fat sin quejas y NUEVO.TXT con mtools"
else ko "[h64-archivos] las memorias USB en marcha no van como deben (código $cc, fsck: $FS, NUEVO.TXT: «$NV»): $(grep -E '^MEXPULSA|^  MAL|^Discos:|^USB: se ha|parado' <<< "$v" | cut -c1-130 | paste -sd '|' | cut -c1-2000)"; fi
