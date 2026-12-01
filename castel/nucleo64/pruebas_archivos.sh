# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_archivos.sh - Hispa-64, [h64-archivos]: ARCHIVOS (EQUIPO) y
# AJUSTES en el escritorio de verdad (docs/64/HISPA-64.md, «Archivos y
# Ajustes»). Lo lee pruebas.sh (con «.», al final: usa sus T, AQUI, DBG,
# OVMF_C, OVMF_V, ok, ko, serie y los programas de $T/prog).
#
# Por UEFI (q35, la tableta USB, un xHCI para enchufar en marcha), con un
# disco FAT32 «DATOS» con Documentos (dos textos y una imagen) y, después de
# arrancar, una memoria USB «KINGSTON» (device_add del monitor):
#   1. VENTANAS EQUIPO=/sata1/Documentos: la lista; Buscar al escribir
#      («nota»: queda una); Ctrl+C, Esc y Ctrl+V: la copia en la misma
#      carpeta («nota 1 (copia).txt»); «carta» y Supr: a la Papelera (la del
#      volumen, .Trash-0); Ctrl+Z: vuelve; la memoria enchufada en marcha
#      sale sola; a ella con Ctrl+L, Ctrl+V: copiada; Ctrl+E: expulsada (el
#      núcleo la para); quitada (device_del); Equipo; Alt+F4.
#      Desde el anfitrión: fsck.fat de los dos discos sin quejas, la copia
#      en los dos con mtools y la Papelera vacía.
#   2. VENTANAS AJUSTES=teclado: probar el teclado con ñ, @, € y \;
#      AJUSTES=pantalla: el tema oscuro con el teclado (se guarda); el
#      sonido: el volumen al 40 % con las flechas (/dev/mixer).
# Los pantallazos, en $T/archivos-*.png.
EA=$T/warch
rm -rf "$EA"; mkdir -p "$EA"
KVA=""; [ -c /dev/kvm ] && [ -w /dev/kvm ] && KVA="-enable-kvm -cpu host"
export MTOOLS_SKIP_CHECK=1
PROGS_DE="$T/prog" "$AQUI/imagen.sh" "$EA/u" prueba "apagar sinpruebas escribir ordenes sincasa" > "$EA/img.txt" 2>&1 \
  || ko "[h64-archivos] imagen.sh no hace la imagen: $(tail -2 "$EA/img.txt" | paste -sd ' ')"
truncate -s 48M "$EA/datos.img" && mkfs.fat -F 32 -n DATOS "$EA/datos.img" > /dev/null && mmd -i "$EA/datos.img" ::/Documentos
printf 'Nota de prueba: ñandú y pingüino.\n' > "$EA/n1.txt"; printf 'Querida familia.\n' > "$EA/c.txt"
mcopy -i "$EA/datos.img" "$EA/n1.txt" "::/Documentos/nota 1.txt"; mcopy -i "$EA/datos.img" "$EA/c.txt" ::/Documentos/carta.txt
python3 -I -c "import zlib,struct,sys
w,h=64,48
raw=b''.join(b'\0'+b''.join(bytes([x*4%256,y*5%256,128]) for x in range(w)) for y in range(h))
c=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))" "$EA/foto.png"
mcopy -i "$EA/datos.img" "$EA/foto.png" ::/Documentos/foto.png
truncate -s 64M "$EA/usb.img" && mkfs.fat -F 32 -n KINGSTON "$EA/usb.img" > /dev/null
SA="$EA/s.txt"; MA="$EA/mon.sock"; QA="$EA/qmp.sock"
arranca_a() {   # (QEMU con los dos discos y la memoria sin enchufar)
  rm -f "$SA" "$MA" "$QA"; cp $OVMF_V "$EA/vars.fd"
  # shellcheck disable=SC2086
  timeout 500 qemu-system-x86_64 $KVA -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$EA/vars.fd" -drive file="$EA/u/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$EA/datos.img",format=raw,if=none,id=d1 -device ide-hd,drive=d1,bus=ide.1 \
    -drive if=none,id=u1,format=raw,file="$EA/usb.img" \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -device intel-hda -device hda-output,audiodev=sa -audiodev none,id=sa \
    -display none -serial file:"$SA" \
    -monitor unix:"$MA",server,nowait -qmp unix:"$QA",server,nowait $DBG -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  qa=$!
}
esperaa() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SA" | grep -q -- "$1" && return 0; sleep 0.2; done; return 1; }
cuentaa() { serie "$SA" | grep -c -- "$1"; }
teclasa() { python3 -I "$AQUI/programas/teclas.py" "$MA" "$@" 2> /dev/null; sleep 0.4; }
mona() { python3 -I "$AQUI/pantallazo.py" orden "$MA" "$1" > /dev/null 2>&1; }
fotoa() { sleep 1.5; python3 -I "$AQUI/pantallazo.py" foto "$MA" "$EA/$1.ppm" > /dev/null 2>&1 && python3 -I "$AQUI/pantallazo.py" mira "$EA/$1.ppm" "$T/archivos-$1.png" > /dev/null 2>&1; }
bienA=1
pasoa() { if ! esperaa "$1" "$2"; then bienA=0; echo "  (archivos: no llega «$1»)"; fi; }
# --- 1. ARCHIVOS ---
arranca_a
pasoa "^/> " 150
teclasa 'VENTANAS EQUIPO=/sata1/Documentos{intro}'
pasoa "^equipo: lista (/sata1/Documentos, 3 elementos)" 90
fotoa documentos
teclasa 'nota'
pasoa "^equipo: filtro «nota»: 1$" 20
teclasa '{tab}{ctrl-c}{esc}{ctrl-v}'
pasoa "^equipo: hecho: Copiando (bien; 1 de 1, 37 octetos; 0 errores)$" 30
teclasa 'carta{tab}{supr}'
pasoa "^equipo: hecho: A la Papelera (bien; 1 de 1, " 30
teclasa '{esc}{ctrl-z}'
pasoa "^equipo: aviso: Deshecho: 1 vuelve de la Papelera.$" 20
mona "device_add usb-storage,bus=xhci.0,drive=u1,id=m1"
pasoa "^equipo: ha llegado /usb[0-9p]* (KINGSTON, FAT" 40
USBA=$(serie "$SA" | grep -o '^equipo: ha llegado /usb[0-9p]*' | tail -1 | awk '{print $4}')
teclasa "{ctrl-l}${USBA:-/usb0}{intro}"
pasoa "^equipo: lista (${USBA:-/usb0}, 0 elementos)$" 20
teclasa '{ctrl-v}'
esperaa "^equipo: hecho: Copiando (bien; 1 de 1, 37 octetos; 0 errores)$" 30
[ "$(cuentaa "^equipo: hecho: Copiando (bien; 1 de 1, 37 octetos; 0 errores)$")" = 2 ] || { bienA=0; echo "  (archivos: la copia a la memoria no llega)"; }
fotoa memoria
teclasa '{ctrl-e}'
pasoa "^equipo: expulsado ${USBA:-/usb0}$" 30
pasoa "ya se puede quitar$" 20
sleep 0.5; mona "device_del m1"
pasoa "^Discos: se ha quitado usb" 20
teclasa '{ctrl-l}equipo{intro}'
pasoa "^equipo: lista (Equipo, " 20
fotoa equipo
teclasa '{alt-f4}'
pasoa "^equipo: adiós$" 20
sleep 1; kill $qa 2> /dev/null; wait $qa 2> /dev/null
serie "$SA" > "$T/archivos-serie.txt"
FSD=$(fsck.fat -n "$EA/datos.img" 2>&1 | grep -ci "dirty\|differ\|free cluster\|wrong")
FSU=$(fsck.fat -n "$EA/usb.img" 2>&1 | grep -ci "dirty\|differ\|free cluster\|wrong")
CD=$(mtype -i "$EA/datos.img" "::/Documentos/nota 1 (copia).txt" 2> /dev/null)
CU=$(mtype -i "$EA/usb.img" "::/nota 1.txt" 2> /dev/null)
CC=$(mtype -i "$EA/datos.img" ::/Documentos/carta.txt 2> /dev/null)
PI=$(mdir -b -i "$EA/datos.img" ::/.Trash-0/info 2> /dev/null | wc -l)
if [ $bienA = 1 ] && [ "$FSD" = 0 ] && [ "$FSU" = 0 ] && [ "$CD" = "Nota de prueba: ñandú y pingüino." ] && [ "$CU" = "$CD" ] \
   && [ "$CC" = "Querida familia." ] && [ "$PI" = 0 ] && ! serie "$SA" | grep -q "parado\|MAL:"; then
  ok "[h64-archivos] ARCHIVOS en el escritorio: la lista de /sata1/Documentos, buscar al escribir, copiar y pegar en la misma carpeta («(copia)»), a la Papelera del volumen y Ctrl+Z, la memoria USB enchufada en marcha sale sola, pegar en ella, Ctrl+E la expulsa (el núcleo la para) y se quita; desde el anfitrión, fsck.fat sin quejas en los dos discos, las copias con mtools y la Papelera vacía (pantallazos en $T/archivos-*.png)"
else ko "[h64-archivos] ARCHIVOS no va como debe (fsck $FSD/$FSU, copia «$CD» «$CU», carta «$CC», papelera $PI): $(serie "$SA" | grep -E '^equipo|^Discos|parado' | cut -c1-110 | tail -12 | paste -sd '|')"; fi
# --- 2. AJUSTES ---
bienA=1
arranca_a
pasoa "^/> " 150
teclasa 'VENTANAS AJUSTES=teclado{intro}'
pasoa "^ajustes: lista (tema " 90
teclasa '{tab}{intro}'
teclasa 'ñandú@€\x'
pasoa "^ajustes: probar el teclado: «ñandú@.\\\\x»$" 20
fotoa ajustes-teclado
teclasa '{esc}{esc}{arriba}{arriba}{arriba}{arriba}'
pasoa "^ajustes: sección Pantalla y aspecto$" 20
teclasa '{tab}{der}'
pasoa "^ajustes: tema oscuro$" 20
fotoa ajustes-oscuro
teclasa '{esc}{abajo}{abajo}'
pasoa "^ajustes: sección Sonido$" 20
teclasa '{tab}{izq}{izq}{izq}{izq}{izq}{izq}{izq}{izq}{izq}{izq}{izq}{izq}'
pasoa "^ajustes: volumen 40$" 20
fotoa ajustes-sonido
teclasa '{esc}{esc}'
pasoa "^ajustes: adiós$" 20
sleep 1; kill $qa 2> /dev/null; wait $qa 2> /dev/null
serie "$SA" > "$T/archivos-ajustes-serie.txt"
if [ $bienA = 1 ] && ! serie "$SA" | grep -q "parado\|MAL:\|no se deja poner"; then
  ok "[h64-archivos] AJUSTES en el escritorio: probar el teclado (ñandú@€\\x, el mapa español), el tema oscuro con las flechas (se pone y se guarda), el volumen general al 40 % con las flechas (/dev/mixer); pantallazos en $T/archivos-ajustes-*.png"
else ko "[h64-archivos] AJUSTES no va como debe: $(serie "$SA" | grep -E '^ajustes|parado' | cut -c1-110 | tail -10 | paste -sd '|')"; fi
rm -f "$EA/u/hispa64.img" "$EA/u/hispa64.vdi" "$EA"/*.ppm
