#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/cd-arranque-usb/memoria-travelmate.sh MEMORIA.IMG CD-TRAVELMATE.ISO SALIDA.IMG
# La memoria USB para probar el TravelMate 632XV con el CD «Arranque desde
# USB»: la memoria publicada de Hispa-Pentium (MEMORIA.IMG, sin tocar nada de
# lo suyo) + \boot\grub\desde-cd.cfg, el menú que usa el CD cuando lo
# encuentra: el de la memoria (BIOS) con las entradas «Pruebas: ...» del CD de
# pruebas del TravelMate (CD-TRAVELMATE.ISO), cambiando «unidad=M» (el CD) por
# «unidad=X» (la memoria: la unidad del sistema, escribible). Arrancada del USB
# por la BIOS (en otro PC) sigue saliendo su menú de siempre.
set -eu
export MTOOLS_SKIP_CHECK=1
M=$(readlink -f "${1:?uso: memoria-travelmate.sh MEMORIA.IMG CD-TRAVELMATE.ISO SALIDA.IMG}")
C=$(readlink -f "${2:?falta el CD del TravelMate}")
S=${3:?falta SALIDA.IMG}
W=$(mktemp -d /tmp/memtm.XXXXXX)
trap 'rm -rf "$W"' EXIT
cp "$M" "$S"
mcopy -n -i "$S@@1M" ::boot/grub/grub.cfg $W/usb.cfg
xorriso -osirrox on -indev "$C" -extract /boot/grub/grub.cfg $W/tm.cfg > /dev/null 2>&1
python3 -I - $W/usb.cfg $W/tm.cfg $W/desde-cd.cfg <<'PY'
import sys, re
usb = open(sys.argv[1]).read().split('\n')
tm = open(sys.argv[2]).read().split('\n')
def entradas(lineas):
    # [(título, [líneas])] de los menuentry de primer nivel
    r, i = [], 0
    while i < len(lineas):
        m = re.match(r'menuentry "([^"]*)"', lineas[i])
        if m:
            j = i
            while lineas[j] != '}': j += 1
            r.append((m.group(1), lineas[i:j + 1])); i = j + 1
        else: i += 1
    return r
# la cabecera de la memoria (la pantalla elegida, «Instalar» pedido desde el
# escritorio), hasta las entradas
cab = []
for l in usb:
    if l.startswith('if [ "$grub_platform" = efi ]; then') and cab and any('INSTALAR.ENV' in x for x in cab): break
    cab.append(l)
# las entradas de BIOS de la memoria: lo que va tras el «else» de las de UEFI
k = usb.index('else', len(cab))
bios = entradas(usb[k:])
pruebas = [(t, [x.replace('unidad=M', 'unidad=X') for x in c]) for t, c in entradas(tm) if t.startswith('Pruebas:')]
assert len(pruebas) >= 5, pruebas
sal = ['# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.',
       '# \\boot\\grub\\desde-cd.cfg: el menu de esta memoria cuando la arranca el CD',
       '# «Arranque desde USB» (el TravelMate 632XV, que no arranca del USB): el de',
       '# siempre (\\boot\\grub\\grub.cfg, por la BIOS) con las entradas de pruebas',
       '# del TravelMate, con la memoria como unidad del sistema (X:, escribible)']
sal += [l for l in cab if not l.startswith('#')]
sal.append('echo "Hispa-Pentium: arrancado desde el CD \\"Arranque desde USB\\" (memoria $memoria_usb)"')
puestas = False
for t, c in bios:
    if t.startswith('Ver los modos de video') and not puestas:
        for tp, cp in pruebas: sal += cp
        puestas = True
    sal += c
assert puestas
open(sys.argv[3], 'w').write('\n'.join(sal) + '\n')
print('entradas:', len(bios) + len(pruebas), '(de ellas, pruebas del TravelMate:', len(pruebas), ')')
PY
grep -c "unidad=M" $W/desde-cd.cfg | sed 's/^/con unidad=M (deben ser solo las de instalar): /'
mcopy -o -i "$S@@1M" $W/desde-cd.cfg ::boot/grub/desde-cd.cfg
mdir -i "$S@@1M" ::boot/grub
