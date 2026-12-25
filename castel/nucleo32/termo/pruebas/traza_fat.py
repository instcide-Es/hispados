#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""traza_fat.py TRAZA IMAGEN [por_segundo]

Las órdenes SCSI que el sistema le ha dado a la memoria USB, según la traza
de QEMU (-trace usb_msd_cmd_submit -trace scsi_req_parsed_lba -D TRAZA), con
la FAT de IMAGEN (su partición, en 1 MiB): cuenta, sin medir tiempos, cuántas
son y cuántas leen UN sector de la FAT, y la racha más larga de esas seguidas
(la FAT recorrida sector a sector, una orden por sector: lo que hacían
reserva_cluster y cuenta_libres de fat.cas antes de «FAT-A-TROZOS»; con una
memoria de 25 ms por orden, 46 seguidas son 1,15 s con el cerrojo cogido).

Escribe una línea: «órdenes lecturas_de_un_sector_de_la_FAT racha_más_larga
lecturas_de_la_raíz asentar». Con «por_segundo» (si la traza lleva la hora:
-msg timestamp=on), además, cuántas de cada clase en cada segundo.
"""
import re
import struct
import sys

SECTOR = 512
PARTICION = 2048        # (en sectores: 1 MiB, donde la pone usb.sh)


def fat_de(imagen):
    """(primer sector de la FAT, uno más del último de la primera copia,
    primer sector de la raíz, uno más del último), en sectores del disco;
    la raíz de una FAT32 no se da (0, 0)"""
    with open(imagen, 'rb') as f:
        f.seek(PARTICION * SECTOR)
        b = f.read(SECTOR)
    reservados, copias, entradas = struct.unpack_from('<HBH', b, 14)
    por_fat = struct.unpack_from('<H', b, 22)[0] or struct.unpack_from('<I', b, 36)[0]
    f0 = PARTICION + reservados
    r0 = f0 + copias * por_fat
    return f0, f0 + por_fat, (r0 if entradas else 0), (r0 + (entradas * 32 + SECTOR - 1) // SECTOR if entradas else 0)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    f0, f1, r0, r1 = fat_de(sys.argv[2])
    rx = re.compile(r'(?:\d+-\d+-\d+T(\d+):(\d+):(\d+\.\d+)Z )?(usb_msd_cmd_submit|scsi_req_parsed_lba) (.*)')
    n = fat = racha = mayor = raiz = asentar = 0
    largo = 0
    hora = t0 = None
    seg = {}
    with open(sys.argv[1], errors='replace') as f:
        for l in f:
            m = rx.match(l)
            if not m:
                continue
            if m.group(4) == 'usb_msd_cmd_submit':
                largo = int(re.search(r'data-len (\d+)', m.group(5)).group(1))
                hora = int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3)) if m.group(1) else None
                if t0 is None:
                    t0 = hora
                continue
            mm = re.search(r'command (\d+) lba (\d+)', m.group(5))
            orden, lba = int(mm.group(1)), int(mm.group(2))
            n += 1
            que = 'otras'
            if orden == 0x28 and f0 <= lba < f1 and largo == SECTOR:
                fat += 1
                racha += 1
                mayor = max(mayor, racha)
                que = 'fat'
            else:
                racha = 0
                if orden == 0x28 and r0 <= lba < r1:
                    raiz += 1
                    que = 'raiz'
                elif orden == 0x35:
                    asentar += 1
                    que = 'asentar'
            if hora is not None:
                d = seg.setdefault(int(hora - t0), {})
                d[que] = d.get(que, 0) + 1
    print(n, fat, mayor, raiz, asentar)
    if len(sys.argv) > 3 and sys.argv[3] == 'por_segundo':
        for s in sorted(seg):
            d = seg[s]
            print('%4d s: %3d órdenes (%d de un sector de la FAT, %d de la raíz, %d de asentar)' % (s, sum(d.values()), d.get('fat', 0), d.get('raiz', 0), d.get('asentar', 0)))


if __name__ == '__main__':
    main()
