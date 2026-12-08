#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/sello_nucleo.py NUCLEO.BIN
# Pone el sello de la compilación en la marca del núcleo ya compilado
# («HISPA-PENTIUM-NUCLEO=0.8.19 --------», usuario.cas: MARCA_NÚCLEO): cambia
# los ocho «-» por las ocho primeras cifras del SHA-256 del archivo. Con él,
# el núcleo que arranca de un CD con «sistema=usb» (el «CD Arranque desde USB
# 2») sabe si el núcleo que trae la memoria USB es el mismo o es de otra
# compilación, aunque sea de la misma versión (semilla.cas, mira_núcleo_usb).
# Se hace sobre SEMILLA.BIN, antes de sacar sus copias ESCRIT*.BIN (así todas
# llevan el mismo). Dice la versión y el sello.
import hashlib, re, sys
ruta = sys.argv[1]
d = bytearray(open(ruta, 'rb').read())
m = re.search(rb'HISPA-PENTIUM-NUCLEO=([0-9.]+) (-{8})\0', d)
if not m:
    sys.exit('sello_nucleo.py: %s no lleva la marca del núcleo sin sellar' % ruta)
sello = hashlib.sha256(d).hexdigest()[:8].upper().encode()
d[m.start(2):m.end(2)] = sello
open(ruta, 'wb').write(d)
print('núcleo %s, sello %s' % (m.group(1).decode(), sello.decode()))
