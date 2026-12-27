#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# =============================================================================
#  Hispa-Pentium - tools/hpq.py: hacer paquetes .HPQ y su catálogo
#  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#  Un paquete .HPQ es lo que instala, actualiza y quita el programa PAQUETES
#  de Hispa-Pentium (castel/nucleo32/upaquete.cas). Formato (docs/PENTIUM.md,
#  sección 15):
#
#    una cabecera de texto (página 437, líneas acabadas en CR LF):
#        HPQ 1
#        nombre=oficina                 (hasta 8 letras: a-z, 0-9, «-» y «_»)
#        version=1.0                    (números separados por puntos)
#        descripcion=La oficina de Hispa-386
#        tipo=oficina                   (PROGRAMAS: de qué tipo es; los de TIPOS)
#        necesita=hvprun >= 0.7, nucleo >= 0.7     (puede ir vacío)
#        choca=                         (los que no pueden estar a la vez)
#        archivo=\OFICINA\PLUMA.HVP 45678 <SHA-256 en 64 cifras hex>
#        ...                            (uno por archivo, en el orden de los datos)
#        fin
#    y, detrás, los archivos tal cual, uno detrás de otro, en ese orden.
#
#  Los operadores de «necesita» y «choca»: >=, <=, =, >, < (o nada: cualquier
#  versión). «nucleo» es el núcleo que está en marcha (su versión la da él).
#  Las líneas que PAQUETES no conoce se dejan pasar (para lo que venga luego:
#  «firma=», por ejemplo, está reservada para la firma del paquete).
#
#  El catálogo (CATALOGO.TXT, al lado de los paquetes):
#        HPQ-CATALOGO 1
#        paquete=<nombre> <versión> <ARCHIVO.HPQ> <octetos> <SHA-256 del .HPQ> <descripción>
#        tipo=<nombre> <tipo>           (PROGRAMAS: una por paquete; un PAQUETES
#                                        de antes no la mira, y la línea de cada
#                                        paquete sigue como era)
#        sistema=<nombre>               (0.8.6: es del sistema; PAQUETES ACTUALIZA
#                                        lo instala si no está, salvo si se ha
#                                        quitado a propósito: QUITADOS.TXT)
#        grupo=<código> <p1>,<p2>,... <Nombre>|<Descripción>
#                                       (GRUPOS, 25/11/2026, paquetes 1.9: los
#                                        grupos para instalar de una vez, de
#                                        GRUPOS, con los paquetes que haya en
#                                        la carpeta; un paquete puede estar en
#                                        varios; un PAQUETES de antes no las
#                                        mira; van firmadas con lo demás)
#        serie=<N>                      (USUARIOS, 22/11/2026: la pone «firma», detrás
#                                        de la primera línea, y la sube cada vez:
#                                        PAQUETES no usa un catálogo de Internet con
#                                        la serie más baja que la última que vio,
#                                        contra la vuelta atrás a versiones viejas)
#
#  (PROGRAMAS) El tipo: uno de los códigos de TIPOS (sistema, oficina,
#  internet...: docs/PENTIUM.md, sección 13, «El tipo de cada paquete»). Si
#  la cabecera no lo trae, se deduce del nombre (TIPO_POR_NOMBRE) o es
#  «otros». En el catálogo puede ir aunque el paquete no lo lleve dentro (así
#  no hay que rehacer un paquete que no cambia: clicgest).
#
#  Lo instalado, en C:\HISPA\PAQUETES\<NOMBRE>.PQI: la cabecera del paquete,
#  tal cual (con «registro» se saca de un .HPQ: así lo apunta INSTALAR).
#
#  Uso:
#    hpq.py crea SALIDA.HPQ --nombre N --version V [--descripcion D]
#               [--tipo T] [--necesita "a >= 1, b"] [--choca "c"] ORIGEN=\DESTINO ...
#    hpq.py catalogo CARPETA          (CATALOGO.TXT con los .HPQ de la carpeta)
#    hpq.py mira PAQUETE.HPQ          (lo que lleva, y comprueba sus sumas)
#    hpq.py registro PAQUETE.HPQ SALIDA.PQI
#    hpq.py sistema SALIDA CARPETA...  (los paquetes del sistema, con sus
#               registros .PQI, el catálogo y CARPETAS.TXT para INSTALAR, de
#               los archivos ya hechos que haya en esas carpetas: usb.sh)
#    hpq.py opcionales SALIDA CARPETA...  (los que no van con el sistema:
#               «navega», el Navegador, y «escudo», el antivirus; de lo que
#               deja su hacer.sh)
#    hpq.py linea PAQUETE.HPQ         (sus líneas para CATALOGO.TXT: la del
#               paquete y la de su tipo)
#    hpq.py tipos                     (PROGRAMAS: la tabla de los tipos)
#    hpq.py grupos [CARPETA]          (GRUPOS: los grupos; con CARPETA, solo
#               con los paquetes que hay en ella, como van al catálogo)
#
#  La firma (Ed25519, RFC 8032): el catálogo lleva las sumas de todos los
#  paquetes, y cada paquete las de sus archivos; así que basta con firmar el
#  catálogo. La firma va al lado, en CATALOGO.FIR (una línea: «ed25519 » y
#  las 128 cifras hexadecimales de la firma). PAQUETES la comprueba con la
#  clave pública que lleva dentro (castel/nucleo32/clave.cas), y sin ella no
#  instala nada traído de Internet.
#    hpq.py clave PRIVADA             (hace una clave nueva: la privada, al
#               archivo PRIVADA, con permisos 600; dice la pública)
#    hpq.py publica PRIVADA [clave.cas]  (la pública; con clave.cas, el
#               módulo de Castel que la lleva)
#    hpq.py firma CARPETA PRIVADA [--serie N]   (CATALOGO.FIR del CATALOGO.TXT de
#               ahí; antes le pone «serie=N»: la de ahora más uno, y como poco
#               los segundos desde 1970, así sube aunque el catálogo se rehaga;
#               --serie, para las pruebas)
#    hpq.py catalogo CARPETA [--clave PRIVADA]   (y, con la clave, firmado)
#    hpq.py comprueba CARPETA PUBLICA (si CATALOGO.FIR es buena; PUBLICA: las
#               64 cifras, o un clave.cas)
#  La clave privada NO va en el repositorio (la de Hispa-Pentium está en
#  /root/.claude/Secretos/hispa-pentium-firma.key, en el VPS).
# =============================================================================

import hashlib
import os
import re
import sys
import time

MAGIA = 'HPQ 1'
MAGIA_CATALOGO = 'HPQ-CATALOGO 1'
NOMBRE = re.compile(r'^[a-z0-9_-]{1,8}$')
VERSION = re.compile(r'^[0-9]+(\.[0-9]+)*$')
TROZO_83 = re.compile(r'^[A-Z0-9_$~!#%&@^(){}\'`-]{1,8}(\.[A-Z0-9_$~!#%&@^(){}\'`-]{1,3})?$')
LISTA = re.compile(r'^\s*([a-z0-9_-]{1,8})\s*(?:(>=|<=|=|>|<)\s*([0-9]+(?:\.[0-9]+)*))?\s*$')
MAX_ARCHIVOS = 64
MAX_CABECERA = 16384

# (PROGRAMAS) los tipos de los paquetes: el código (lo que va en «tipo=») y
# cómo se llama (la carpeta del menú Inicio, el apartado de «Programas
# instalados»). En este orden salen. «otros», si no se sabe.
TIPOS = [
    ('sistema', 'Sistema'),
    ('oficina', 'Oficina'),
    ('internet', 'Internet y red'),
    ('juegos', 'Juegos y emuladores'),
    ('multimedia', 'Multimedia'),
    ('seguridad', 'Seguridad'),
    ('windows', 'Programas de Windows'),
    ('herramientas', 'Herramientas'),
    ('desarrollo', 'Desarrollo'),
    ('terceros', 'Programas de terceros'),
    ('otros', 'Otros'),
]
# el tipo de los que no lo dicen (los paquetes hechos antes de la 0.8.5 y
# los de otros repositorios): lo mismo que sabe PAQUETES (upaquete.cas, tipo_por_nombre)
TIPO_POR_NOMBRE = {
    'base': 'sistema', 'paquetes': 'sistema', 'equipo': 'sistema', 'hvprun': 'sistema',
    'red': 'internet', 'tls': 'internet', 'navega': 'internet', 'ssh': 'internet', 'gestdesc': 'internet',     # (GESTOR) gestdesc
    'tailscal': 'internet', 'wifi': 'internet', 'correo': 'internet',  # (CORREO)
    'bluetoot': 'sistema',  # (BLUETOOTH)
    'bloc': 'oficina', 'oficina': 'oficina', 'pdf': 'oficina', 'pluma': 'oficina', 'agenda': 'oficina',   # (PLUMA32: pluma) (AGENDA)
    'cuentas': 'oficina',   # (CUENTAS32)
    'presenta': 'oficina', 'publica': 'oficina', 'facturas': 'oficina', 'datos': 'oficina', 'lector': 'oficina',   # (OFICINA-2)
    'consola': 'herramientas', 'accesori': 'herramientas', 'comprim': 'herramientas', 'termo': 'herramientas', 'compat': 'herramientas',   # (TERMO) termo (COMPAT)
    'ejemplos': 'desarrollo',
    'win32': 'windows',
    'escudo': 'seguridad', 'escbase': 'seguridad', 'escmes': 'seguridad', 'escdia': 'seguridad',
    'sonido': 'multimedia', 'mirador': 'multimedia', 'reproduc': 'multimedia', 'pintura': 'multimedia',     # (REPRODUCTOR) reproduc, (OFICINA2) pintura
    'juegos': 'juegos',     # (JUEGOS2)
    'consolas': 'juegos',   # (CONSOLAS)
    'clicgest': 'terceros',
}


# (GRUPOS, 25/11/2026) los grupos del catálogo: el código (PAQUETES INSTALA
# GRUPO=código), su nombre, qué es y sus paquetes (los que no estén en la
# carpeta del catálogo no se escriben; un grupo sin ninguno, tampoco). Un
# paquete puede estar en varios. Al quitar un grupo, PAQUETES deja lo del
# sistema («sistema=»), lo imprescindible y lo de otro grupo que esté entero.
GRUPOS = [
    ('oficina', 'Toda la Oficina',
     'Pluma, Cuentas, Presentaciones, Publicaciones, Facturas, Datos, el Lector de PDF, la oficina de Hispa-386, Hispa-PDF, la Agenda, el Bloc de notas, Pintura y los Accesorios',
     ['pluma', 'cuentas', 'presenta', 'publica', 'facturas', 'datos', 'lector', 'oficina', 'pdf', 'agenda', 'bloc', 'pintura', 'accesori']),     # (OFICINA-2) y los cinco de la oficina 2
    ('internet', 'Todo Internet y redes',
     'La red, HTTPS, el Navegador, el Correo, SSH, Tailscale y el Wi-Fi',
     ['red', 'tls', 'navega', 'gestdesc', 'correo', 'ssh', 'tailscal', 'wifi']),
    ('juegos', 'Todos los juegos',
     'Los juegos de Hispa-Pentium, las consolas (Hispa-Nes, Hispa-System e Hispa-Spectrum), con el sonido y los programas de Windows (DirectX) para los de Windows',
     ['juegos', 'consolas', 'sonido', 'win32']),     # (CONSOLAS, 0.8.16) y las consolas
    ('multimedia', 'Multimedia',
     'El Reproductor de música, el sonido, el Mirador de imágenes, Pintura e Hispa-PDF',
     ['reproduc', 'sonido', 'mirador', 'pintura', 'pdf']),
    ('herramientas', 'Herramientas',
     'Comprimidos (.ZIP), el Termómetro, el Asistente de compatibilidad, los Accesorios y la Consola',
     ['comprim', 'termo', 'compat', 'accesori', 'consola']),
    ('seguridad', 'Seguridad',
     'Escudo, el antivirus, con todas sus firmas (las de ClamAV: la base, la del mes y la del día)',
     ['escudo', 'escbase', 'escmes', 'escdia']),
]
GRUPO = re.compile(r'^[a-z0-9_-]{1,12}$')


def lineas_grupos(hay):
    """(GRUPOS) las líneas «grupo=» del catálogo, con los paquetes de «hay»."""
    filas = []
    for codigo, nombre, desc, lista in GRUPOS:
        if not GRUPO.match(codigo):
            falla('el grupo «%s» no vale como código (hasta 12: a-z, 0-9, «-» y «_»)' % codigo)
        if '|' in nombre or '|' in desc or any(c in nombre for c in '\r\n'):
            falla('el grupo «%s»: ni el nombre ni la descripción pueden llevar «|»' % codigo)
        ps = [n for n in lista if n in hay]
        if ps:
            filas.append('grupo=%s %s %s|%s' % (codigo, ','.join(ps), nombre, desc))
    return filas


def tipo_valido(t):
    """El código de un tipo (también vale su nombre: «Internet y red»)."""
    t = (t or '').strip().lower()
    for c, n in TIPOS:
        if t == c or t == n.lower():
            return c
    falla('el tipo «%s» no vale: %s' % (t, ', '.join(c for c, _ in TIPOS)))


def tipo_de(nombre, campos=None):
    """El tipo de un paquete: el de su cabecera, o el de su nombre, u «otros»."""
    if campos and campos.get('tipo'):
        return tipo_valido(campos['tipo'])
    return TIPO_POR_NOMBRE.get(nombre, 'otros')

# Los paquetes del sistema (hpq.py sistema): nombre, versión, descripción,
# lo que necesita y sus archivos (el archivo hecho y adónde va en el disco)
# (la 0.8.1, 20/11/2026: HTTPS —la llamada 99 del núcleo y el paquete tls— y
# cambiar la resolución desde Configuración; solo suben los paquetes que han
# cambiado: base, red y tls. Los demás siguen en la 0.8, la del CD)
VERSION_SISTEMA = '0.8.1'
# (la 0.8.2, 21/11/2026: los controles de las ventanas —Ctrl+Tab, Alt+letra
# y la llamada 81, maximizar— en el núcleo, y MUESTRA.BIN en los ejemplos;
# suben base y ejemplos; y el Administrador de dispositivos —las llamadas
# 155 y 156, ACPI.BIN que apunta lo de ACPI y DISPOSIT.BIN—)
VERSION_082 = '0.8.2'
# (la 0.8.3, 21/11/2026, todo junto: el núcleo con la rueda del ratón, el x87
# de cada programa y programas de hasta 8 MB, para el Navegador —el paquete
# «navega», OPCIONALES—, y el Administrador de dispositivos; suben base y equipo)
VERSION_BASE = '0.8.3'
VERSION_08 = '0.8'
# (la 0.8.4, 21/11/2026, tres ramas juntas en pentium-084: los CD y DVD
# —las llamadas 132 y 133, MONTAR y EXPULSAR—, SSH y Tailscale —TCP en
# escucha y la interfaz del túnel en RED.BIN, ORDENES /C, la marca del túnel
# en la bandeja y Configuración > «Red y Tailscale...»— y el explorador de
# archivos con el dock —las llamadas 170 y 171—; suben base, red, equipo
# (0.9, con MINIAT.BIN) y ejemplos (MUESTRA, con los controles nuevos), y
# salen ssh y tailscal; y, por la revisión de seguridad, paquetes 1.1 (la
# firma con S < L, los destinos) y tls 0.8.4 (TLS.HOR) —Tailscale: los nombres de
# paquete son de 8 letras, por el registro <NOMBRE>.PQI—)
VERSION_084 = '0.8.4'
# [WIN32] (21/11/2026) los programas de Windows: en el núcleo (los
# segmentos de Win32, las llamadas 180 a 182; el coprocesador de cada tarea
# es el de la 0.8.3), ORDENES (los .EXE) y Mi equipo (los abre); y el
# paquete win32 (1.0, que pide la base 0.8.4)
# (RUEDA) (21/11/2026) la rueda del ratón en los programas: el Bloc de notas
# (desplaza el texto sin mover el cursor), la Consola (el historial de lo que
# sube: rueda y Mayús+Re Pág) y Programas y actualizaciones (su lista) suben
# a la 0.8.4 / 1.1 (paquetes: con la revisión de seguridad). (Mi equipo y el Administrador de dispositivos —equipo
# 0.9— y MUESTRA —ejemplos 0.8.4— también la llevan: van en la 0.8.4, que aún
# no se ha publicado.) (MENÚ) el menú Inicio nuevo, los menús largos y los
# atajos de todo el sistema van en el núcleo (base 0.8.4, sin publicar).
VERSION_RUEDA = VERSION_084
# (WIFI) (21/11/2026) el Wi-Fi: el núcleo con el servicio Wi-Fi (la llamada
# 100, el icono con rayitas, Configuración > Red), RED.BIN con la tarjeta
# Wi-Fi (rwifi.cas) y el paquete wifi: WIFI.BIN, REDWIFI.BIN y el microcódigo
# de Broadcom con su licencia (aparte, sin tocar). Suben base y red
# (0.8.5, 21/11/2026, pentium-085: el menú Inicio, la rueda, «Programas
# instalados» (paquetes 1.2), la letra suavizada, la zona protegida, Escudo
# y el cortafuegos, el Wi-Fi y HispaGL (win32 1.1))
VERSION_085 = '0.8.5'
VERSION_WIFI = VERSION_085
# [GL] (21/11/2026) win32 1.1: con OpenGL (HispaGL: OPENGL32.DLL y GLU32.DLL,
# GLPRUEBA y ENGRANA; docs/486/OPENGL.md)
# (SONIDO, 21/11/2026) el sonido: en el núcleo (las llamadas 190 a 199,
# sonido.cas; el altavoz de la bandeja y Configuración > Sonido), y el
# paquete sonido (1.0): el servicio, SONIDO.BIN, y los sonidos del sistema;
# suben win32 (1.1: DirectSound y WinMM suenan) y hvprun (0.9: el sonido de
# los programas de Hispa Ventanas). Pide la base con las llamadas del sonido
# (la que salga con esta rama; ver docs/PENTIUM.md, «El sonido»)
VERSION_SONIDO = VERSION_085
# (RÁPIDO, 22/11/2026, escudo-rapido) la 0.8.6: fat.cas lee y escribe los
# sectores seguidos de una vez (antes, una orden al disco por sector), la
# memoria USB va de 16 K en 16 K (antes 4 K), PAQUETES 1.3 (el avance dentro
# de un paquete grande, «Cancelar», mira si cabe antes de bajar y borra lo
# bajado) y DESCARGAR /CANCELA=. Suben base, red y paquetes
VERSION_086 = '0.8.6'
# (USUARIOS, 22/11/2026, rama usuarios) la 0.8.7: los usuarios con contraseña
# (la pantalla de entrada, \USUARIOS, Configuración > Usuarios: USUARIOS.BIN;
# las contraseñas, con Argon2id: ARGON2.BIN) y el pozo del azar del núcleo
# (las llamadas 200 a 210) en la base; SSHD con los usuarios (ssh); el azar del
# núcleo en TLS.BIN (tls), WIFI.BIN (wifi), SSH, WG y TAILSCAL (hispac/hispa.c:
# ssh y tailscal); PAQUETES 1.4 (la serie del catálogo, solo el administrador instala)
# (PANEL, 22/11/2026, rama panel-control) la 0.8.7: el Panel de control
# (Configuración con sus iconos; PANEL.BIN: la fecha y la hora, el ratón, el
# teclado, la red, la energía y la personalización; las llamadas 174 y 175,
# PANEL.INI) y la hora por Internet (HORARED.BIN, NTP); ACPI.BIN con el botón
# de encendido. Suben base y tls (TLS.BIN no se fía de un reloj de antes de TLS.HOR)
VERSION_087 = '0.8.7'
# (0.8.8, 22/11/2026, pentium-088: la Agenda —el vigilante de los avisos y
# la próxima cita en el reloj de la bandeja, de cada usuario—, Cuentas 2 y
# Pintura 2 —la 2.0 del sistema—: en el núcleo, el escritorio, Mi equipo
# (exoper) y el menú Inicio). Sube la base
VERSION_088 = '0.8.8'
# (CORTES, 22/11/2026, rama red-cortes) los cortes de la red (docs/PENTIUM.md,
# 14 tervicies): TCP con tope y keepalive, la red que cambia (DHCP), DESCARGAR que
# sigue donde iba (Range), «Cancelar» al momento y «Forzar el cierre» al
# apagar. Suben base (el núcleo: el cuadro de apagar y la llamada 11 con ECX =
# 2), red, tls (HTTPS reintenta), wifi (REDWIFI /SIMCORTE) y paquetes (1.5)
VERSION_CORTES = '0.8.8'
# (0.8.9, 23/11/2026, pentium-089: el arranque UEFI de 64 y 32 bits, el
# Termómetro —las llamadas 220 a 225—, el Asistente de compatibilidad, el
# touchpad y los punteros). UNA sola versión de la base: esta; las de abajo
# (TOUCHPAD y PUNTEROS) son la misma. Con Usuario.VERSIÓN_TEXTO («0.8.9»)
VERSION_089 = '0.8.9'
# (TOUCHPAD, 22/11/2026, rama touchpad) el touchpad: Synaptics en modo
# absoluto (touchpad.cas: el borde derecho para desplazar, tocar para hacer
# clic, dos dedos, la palma, al escribir), ALPS y Elantech dichos, Panel de
# control > Ratón > Touchpad (las claves 23 a 31 de la 174) y RATON.BIN
# (RATON /TOUCHPAD graba lo que manda). Sube la base
VERSION_TOUCHPAD = VERSION_089
# (PUNTEROS, 22/11/2026, rama punteros) los punteros del ratón: en el núcleo
# las 13 formas (cursores.cas), la llamada 177 y PUNTERO.INI; en el Panel de
# control, Ratón > Puntero (PANEL.BIN). La base sube al juntarla (0.8.9: la
# pone quien coordina); con ella, los programas que piden su puntero: bloc
# 1.0.1, pintura 2.0.1 (sin la flecha doble dibujada: pide esta base),
# pluma 2.0.2, correo 1.0.3 (la 1.0.2 ya estaba publicada) y navega 0.2.3 (con una base de antes, la
# llamada 177 no hace nada y siguen yendo)
VERSION_PUNTEROS = VERSION_089
# (0.8.10, 24/11/2026, pentium-0810: el Termómetro del taller —la batería que
# se relee, SMI_COUNT, Machine Check, las zonas PCI de 64 bits movidas debajo
# de los 4 GB, el traspaso del EHCI, sin8042—, los touchpads HID sobre I2C
# —la llamada 159—, la RTL8111/8168, el Wi-Fi de Intel 7265 (etapa 1) y el
# eMMC y las SD por SDHCI —la llamada 160, INSTALAR en ellas—). Con
# Usuario.VERSIÓN_TEXTO («0.8.10»). Suben base, red (rrtl.cas, RED.LOG),
# wifi (la 7265), paquetes 1.7 (el GRUB.CFG de UEFI) y termo 1.1
# (TERMO 1.1.1, 25/11/2026: el paquete termo, sin cambiar la base: varias
# pruebas en el mismo arranque, la pantalla y INFORME.TXT; termo/paquete.sh)
VERSION_0810 = '0.8.10'
# (0.8.11, 25/11/2026, rama sin-admin: el HP Mini de la asociación con solo
# «Biblio2», normal, y ningún administrador) la pantalla de entrada ofrece
# crear un administrador (o hacerlo a uno con contraseña) cuando no hay
# ninguno, en la pantalla de verdad; el último administrador no se quita ni
# se degrada; un usuario normal pone al día lo instalado con el catálogo
# firmado (la llamada 200, 6); lo que lanza ACTUALIZ /BANDEJA es del que ha
# entrado; y el diagnóstico del Wi-Fi en WIFI.LOG sin «Registro=SI». Suben
# base, paquetes 1.8, red (RED.BIN: «/OTRA» al relanzar WIFI.BIN) y wifi
VERSION_0811 = '0.8.11'
# (0.8.12, 25/11/2026, rama termo-fuerte, «(TERMO-FUERTE)»: el SSE en el
# núcleo —CR4.OSFXSR y OSXMMEXCPT; FXSAVE/FXRSTOR al cambiar de tarea, con la
# de la que sale guardada siempre: nada de un programa en los registros de
# otro— y la carga fuerte, SSE2, del Termómetro en los demás procesadores; la
# 224 con EBX = 8). Sube la base; con ella, termo 1.2 (termo/paquete.sh:
# «base >= 0.8.12»)
# (0.8.12, 25/11/2026, rama informe-disp) «Enviar informe de los dispositivos
# que fallan» en el Administrador de dispositivos (DISPOSIT.BIN, el paquete
# equipo 0.9.6) y la llamada 226, 8 del núcleo (la ficha del equipo del
# SMBIOS, sin números de serie ni UUID). Sube base
# (MÓVIL, 0.8.12, 25/11/2026, rama usb-movil: el sábado 28/11, en el mercadillo,
# portátiles sin Wi-Fi que valga) el móvil por USB, el «Anclaje de USB» de
# Android: RNDIS y CDC-NCM (usbmovil.cas en el núcleo, la llamada 101, y
# rmovil.cas en RED.BIN), con la prioridad cable > móvil > Wi-Fi. Suben base
# (el núcleo), red (RED.BIN, IPCONFIG) y wifi (REDWIFI dice «por el móvil»).
# La red de la 0.8.12 con una base de antes sigue yendo, sin el móvil.
# (RTL8723BS, 0.8.12, rama wifi-sdio) el Wi-Fi por SDIO de las tabletas Bay
# Trail (el Acer One 10): la Realtek RTL8723BS en WIFI.BIN (wifi 0.8.12) y
# ACPI.BIN (en la base) que aprende la SDIO en \SDIO.TXT; el núcleo pone en
# marcha RED.BIN con el escritorio también en esas tabletas, e INSTALAR lleva
# \SDIO.TXT a la raíz. (La 0.8.12 junta termo-fuerte, informe-disp, usb-movil,
# bluetooth y wifi-sdio: docs/PENTIUM.md, «La 0.8.12».)
# (TERMO 1.2.1, 26/11/2026, rama termo-121) el paquete termo 1.2.1 (termo/
# paquete.sh), sin cambiar la base («base >= 0.8.12»): el ritmo de la carga
# (el .LOG y el .CSV, de una vez por segundo tras la pantalla y la parada de
# seguridad), el envío con el motivo de cada servidor, «Carga: LIGERA/FUERTE»
# en grande y las lecturas de RAPL perdidas en INFORME.TXT. La carga «de
# fondo» (Tareas.de_fondo, la 224 con EBX = 9) es del núcleo de esta rama: va
# en la memoria del Termómetro y en la próxima base; con la 0.8.12, TERMO.BIN
# sigue como antes (por turnos)
# (BLUETOOTH, 25/11/2026, rama bluetooth) el Bluetooth: en el núcleo, el
# transporte por USB (usbbt.cas: las llamadas 240 a 248), los teclados y
# ratones Bluetooth en usbhid.cas, el sello y los secretos de BT.BIN y el
# icono «Bluetooth» del Panel de control (solo con un adaptador); y el
# paquete nuevo «bluetoot» (8 letras, como tailscal y accesori) 0.1: BT.BIN
# (el servicio, la orden BT y su ventana) y BT.TXT. Pide la base con las
# llamadas del Bluetooth: la 0.8.12 (la que sale con esta rama)
VERSION_0812 = '0.8.12'
VERSION_BT = VERSION_0812
# (0.8.13, 26/11/2026, rama pentium-0813) junta hpmini-radio (WIFI.BIN mira
# la patilla W_DISABLE# y enciende la radio sola; ACPI.BIN, en la base, pide a
# la WMI de HP que encienda el Wi-Fi: hpradio.c), acer-instalar (INSTALAR
# hereda «sinacpi», «registro» y «sdhci=»; \SDHCI.TXT, \SDIO.TXT y \FIRMWARE
# de la memoria; el menú instalado con su entrada SIN ACPI), termo-121 (las
# tareas de fondo del núcleo: la 224 con EBX = 9), paq-grupos (paquetes 1.9 y
# la rueda en la Calculadora, el Reloj y el Wi-Fi), p4b (mover_quiebre), la
# regla de REMOTA.LOG en \HISPA (permisos.cas) y «Dejar entrar a Claude...»
# en Configuración > Red (PANEL.BIN); y (27/11) acer-wifi (la RTL8723BS del
# Acer One 10: la tabla RadioA, las antenas; WIFI.BIN) y pentium-rtl8153 (la
# red por USB de cable, CDC-ECM: usb.cas y usbmovil.cas en la base, rmovil.cas
# en RED.BIN). Suben base, wifi y red
VERSION_0813 = '0.8.13'
# (REMOTA-SEGURA, 28/11/2026) 0.8.13.1: la visita de la consola remota en el
# núcleo (Tarea.visita: sin sello ni administrador, solo lee los registros y
# \REMOTA, solo escribe en \REMOTA; la 202 con 2 a 5, la 158 con ECX = 1).
# Suben base, red (el cortafuegos por la tarea) y ssh (0.9.1)
VERSION_REMOTA_SEGURA = '0.8.13.1'
# (0.8.14, 28/11/2026) la rama pentium-0814 junta remota-segura, paq-sigue,
# ventana-unica y acer-tactil: la base lleva la visita de la consola remota y
# unica.cas, y el núcleo solo da tres números (DISPOSIT /ENVIAR, VER): 0.8.14,
# no 0.8.13.1. Suben base, red (el cortafuegos por la tarea y DESCARGAR con
# .PAR), wifi (sin la prueba de antenas), ssh 0.9.1 y paquetes 1.9.1
# Y los arreglos de la auditoría de Claude 1 (vuelta 1, sobre la 0.8.13): en la
# base, P0 (una página del programa quitada a medias de una llamada: se acaba
# el programa, no el núcleo), P7 (HORARED: el suelo de la hora, acumulado) y
# los medios (la 66, reiniciar, solo con permiso; la 41 mira puede_lanzar);
# en RED.BIN, P2 (O_WIFI_PONER/QUITAR, solo WIFI.BIN), P3 (UDP de más de 1472
# octetos, fuera) y P4 (el id y el puerto del DNS y el ISS y el puerto de TCP,
# del pozo del azar); en PAQUETES, P1 (sola, solo una carpeta con CATALOGO.FIR);
# en SSH.BIN, P5 (-g, solo dentro de la carpeta del usuario)
# Y (TÁCTIL 2, acer-tactil cef706b7) en la base: el descriptor de la pantalla
# táctil en 0000h, \I2C.TXT con todas las I2C («mem=», «bateria=»), el giro con
# el acelerómetro SMO8500, la batería bq27xxx sin ACPI y la llamada 161 (el
# aviso en grande, solo los servicios); ACPI.BIN (lpss.c)
VERSION_0814 = '0.8.14'
# (0.8.15, 28/11/2026) la rama pentium-0815: los parches de la auditoría de
# Claude 1 sobre la 0.8.14 (P8: escribir en todo el sistema y cambiar las
# cuentas, solo con el modo administrador, la 157 con su motivo; P6: los
# secretos de cada usuario en AJUSTES\NAVEGA, SSH y CORREO, con su dueño Y su
# programa, y la mudanza a prueba de cortes), la API multimedia (mmreloj.cas,
# multimedia.cas, la 250; sonido 1.1, win32 1.4), el CD de música de verdad
# (cdrom.cas, Mi equipo, REPRODUCE /CD) y el cerrojo por líneas de la salida
# del núcleo (consola.cas: las líneas del puerto serie ya no se mezclan).
# Suben base, red y wifi 0.8.15, paquetes 1.9.2, ssh 0.9.2, navega 0.2.5, correo 1.0.4 (los tres,
# con la base 0.8.15: es ella la que muda sus secretos), reproduc 1.1 y equipo 0.9.7.
# Y en la base, la vuelta 3 de la auditoría (sobre la 0.8.14): \I2C.TXT, \SDIO.TXT y
# \SDHCI.TXT solo de ACPI.BIN y de la unidad del sistema, y sus escrituras solo en
# las zonas de los aparatos; el modo HID acotado; la 239 («PAQUETES», solo PAQUETES),
# la ventana única por el sello y el portapapeles, no para la visita
VERSION_0815 = '0.8.15'
# (DISCOS, 29/11/2026) 0.8.16: formatear y particionar (la llamada 251 del
# núcleo: tomar y soltar un disco, leer las tablas sin el modo administrador,
# montar otra vez con las letras de antes); FORMATEA.BIN y PARTICIO.BIN (las
# órdenes FORMATEAR y PARTICIONES) en la base, e INSTALAR con particiones.cas.
# Sube equipo (0.9.8: «Formatear...» y «Particiones...» en Mi equipo)
VERSION_0816 = '0.8.16'
# (0.8.17, 30/11/2026) la rama pentium-0817: PAQUETES pasa a Internet si la
# carpeta \PAQUETES encontrada sola trae la firma mala (acer-firma); la pantalla
# con escritura combinada por la PAT (combina.cas) y componer sin lo tapado
# (consolas-rapidas); Bay Trail sin ACPI con eMMC, SD, I2C y UART aprendidos
# solos e INSTALAR con clics (bay-trail-emmc); NTFS de leer y escribir con las
# fechas en UTC (ntfs-escritura). (CLAVES) El asistente del primer arranque
# (y la consola de texto, sin escritorio) crea el primer usuario,
# ADMINISTRADOR, con la contraseña dos veces; las casillas de contraseña con
# «Mostrar», el aviso de Bloq Mayús y Ctrl+V (campoclave.cas): suben wifi
# 0.8.17 (REDWIFI), correo 1.0.5 y ssh 0.9.3 (la ventana de «Dejar entrar a
# Claude»)
VERSION_0817 = '0.8.17'
# (0.8.18, 01/12/2026) la rama pentium-0818 junta reproductor-copiar («Copiar
# el CD»: MP3, FLAC, OGG y WAV con CD-Text y gnudb; el núcleo da el CD-Text, la
# 134 con ECX = 3), vfat-largos (el FAT crea, cambia de nombre y borra nombres
# largos VFAT en FAT12/16/32; la 437 de Hispa en nombres.cas) y pentium-resiste
# (DESCARGAR escribe de 32 K en 32 K, las esperas de los discos ceden, el reloj
# en µs, el TCP con los ACK por tandas). Con los nombres largos suben los que
# guardaban en 8+3: equipo 0.9.10, comprim 1.0.2, correo 1.0.6, pdf 1.0.2,
# pluma 2.0.4, cuentas 2.0.1 y pintura 2.0.2 (piden la base 0.8.18); y
# reproduc 1.2 («Copiar el CD», con Música\Artista\Disco\NN - Título), red y
# wifi 0.8.18 y bloc 1.0.3 (dice por qué un NTFS no se deja cambiar)
VERSION_0818 = '0.8.18'
# (0.8.19, 06/12/2026) la auditoría del 02/12 (Claude 1) y el pegamento de ACPICA,
# la tableta sin teclado (MARCA-BAJA, el teclado de la entrada, el táctil como
# touchpad), el sonido del Bay Trail (LPE, con caja negra), el TravelMate 632XV
# (OHCI, ALi M5451, CardBus, CF por PC Card, letras de unidad, DVD IDE, RTL8139),
# la barra de «Actualizar todo», COMPAT con la carpeta del usuario, el tabulador
# de la Consola, lo de Half-Life 1 «Anthology» en WIN32 y el menú lateral (navega 0.2.8)
VERSION_0819 = '0.8.19'
# (0.8.20, 08/12/2026) la auditoría de Claude 1 (CASTEL32 con el árbol a 0xFFF0 y
# las referencias de 32 bits, el CASTEL de 16 bits con aire, las letras del modo
# tableta fuera del núcleo en LETRAS.HLS y, para los programas, de solo lectura
# con CR0.WP: la llamada 264), el USB más paciente del CD «Arranque desde USB 2»
# (OHCI con un solo pulso de reinicio; «hidwindows», opcional), INSTALAR junto a
# otro sistema y sin letras, el núcleo de pruebas (\PRUEBA\NUCLEO.BIN) y la capa BSD
VERSION_0820 = '0.8.20'
# (0.8.21, 08/12/2026) INSTALAR, arreglos de la auditoría de Claude 1 (seg-instalar):
# un disco «en blanco» solo con el primer mega entero a cero (no borra un Linux sin
# tabla), el MBR se escribe una vez y al final con una copia de vuelta, la activa del
# otro sistema no se toca y no se pisa el espacio de arranque de otro cargador
VERSION_0821 = '0.8.21'
# (0.8.22, 09/12/2026) los arreglos del TravelMate 632XV (pentium-0821-travelmate): la RTL8139
# que se queda sorda tras una descarga grande, el tope del bucle de enumerar del USB, el aviso
# de la memoria NTFS de solo lectura y el informe de dispositivos (anonimizador, ACPI)
VERSION_0822 = '0.8.22'
# (0.8.23, 10/12/2026) el Administrador de tareas con Rendimiento y el menú Inicio con Buscar,
# la oficina 2 con los menús de Pluma, el teclado y el sonido del Acer One 10 (en pruebas), los
# arreglos de INSTALAR y de Mi equipo (seg-instalar-2 y 3) y la auditoría de la 0.8.22 (seg-0822)
VERSION_0823 = '0.8.23'
# (0.8.24, 11/12/2026) el ratón de VirtualBox (la «Tableta USB»: TABLETA-USB), la línea de órdenes
# de 511 caracteres y el menú Inicio de cada usuario (INSTALA: los accesos que deja un instalador
# de Windows), y los arreglos de la auditoría de la 0.8.23 (original=, SOF en la unidad del sistema)
VERSION_0824 = '0.8.24'
# (0.8.25, 12/12/2026) los iconos de los programas en Mi equipo (ICONOS-EXE), «Por tipo» de siempre,
# elegir/copiar/pegar el texto de los campos (SELECCIÓN, controles.cas), Alt Gr como lo manda
# VirtualBox, el espacio libre de GetDiskFreeSpace, el árbol de COMCTL32 y la auditoría de la 0.8.24
VERSION_0825 = '0.8.25'
# (0.8.26, 13/12/2026) los instaladores «repack» (Inno Setup + ISDone.dll + unarc.dll de FreeArc) ya
# descomprimen: DllMain como Windows, 15360 HANDLE y unas 40 funciones de Windows nuevas (win32 1.8)
VERSION_0826 = '0.8.26'
# (0.8.27, 13/12/2026) el disco IDE por DMA de bus maestro (la lentitud de los instaladores y el ratón
# que se paraba en VirtualBox), rep insw/outsw, AHCI de 64 K por orden y la FAT y ReadFile/WriteFile a trozos
VERSION_0827 = '0.8.27'
# (0.8.28, 13/12/2026) versión de seguridad: los arreglos de la auditoría 0.8.26 (el MINIAT.BIN de
# un USB ya no se ejecuta, «..» en lo que el núcleo lanza o lee, la llamada 200,7 sin carrera, CREATE_NEW atómico, HKLM)
# y (pentium-0829) los archivos de más de 2 GB en WIN32/MSVCRT, un cerrojo por archivo y el CD del IDE por DMA y con KVM
VERSION_0828 = '0.8.28'
# (0.8.29, 15/12/2026) versión de seguridad: las auditorías del 14/12 de Claude 1 (carreras del núcleo, suelo y tope de
# memoria, cuotas, x87 y FS/GS por tarea, la letra del sistema, aparatos, Bluetooth, Wi-Fi, letras TrueType y recursos de PE)
VERSION_0829 = '0.8.29'
# (0.8.30, 17/12/2026) versión de seguridad: los discos dañados (DD-1 a DD-11 de Claude 1), las cuentas sin signo
# (SS-1 a SS-5), Tailscale y la red (U1, RS-1 a RS-6), U3 (WG, SSHD y Tailscale, en el modo administrador) y WIN32.LOG
VERSION_0830 = '0.8.30'
# (0.8.31, 18/12/2026, de pruebas) la memoria de encima de 1 GB (sin PAE), el arranque seguro, el puntero de rescate,
# el compositor por zonas con firma, ESCRITORIO LATENCIA y, en las consolas y el sonido, MEZCLA-80 y el ritmo
VERSION_0831 = '0.8.31'
# (0.8.31, la junta del 22/12/2026, rama pentium-0831-junta, de pruebas) además: PAE (la memoria de encima de los 4 GB),
# el Dell Chromebook 11 (el teclado, el touchpad de Elan, el sonido MAX98090), el botón del firmware de la Wi-Fi de Intel,
# 128 accesos, el aviso de la carpeta del sistema, el zoom del Navegador, el motor de las descargas y Abrir con una
# dirección web. Suben los que cambian frente a lo publicado (comparados archivo a archivo con /www/hispados/pentium):
# red, tls y wifi 0.8.31, paquetes 1.9.11, pintura 2.0.7, navega 0.3.0 y los de la oficina que abren direcciones web
SISTEMA = [
    # (VENTANA-ÚNICA, rama ventana-unica) 0.8.14: el núcleo con unica.cas (una
    # sola ventana del Wi-Fi, del Escudo, de Programas y actualizaciones...; el
    # tope de 16 ventanas con su aviso; la llamada 239, los cerrojos con nombre)
    # (0.8.15) la base: P8, P6, la API multimedia, el CD de música y el cerrojo por líneas
    # (0.8.16) y el Bluetooth de la UART, los mandos (MANDOS.INI), el modo tableta, formatear y particionar
    # (0.8.17) y NTFS de escribir, la PAT, Bay Trail sin ACPI e INSTALAR con clics
    # (0.8.18) y los nombres largos al escribir en la FAT (VFAT), el CD-Text, las esperas que ceden y el reloj en µs
    # (0.8.18, TRASLADO-FW) y, al arrancar, una vez, el firmware de \FIRMWARE a \HISPA\FIRMWARE (semilla.cas)
    # (0.8.19) y la tableta sin teclado, el TravelMate, el sonido del Bay Trail y el tabulador
    # (0.8.20) y las letras de solo lectura (CR0.WP), el USB más paciente, instalar junto a otro sistema y el núcleo de pruebas
    # (0.8.21) y los arreglos de INSTALAR (seg-instalar: C1, A1, C2, A4, M2, M3)
    # (0.8.22) y el USB (tope de 4 intentos al enumerar, un puerto no quita el aparato de otro) y el aviso NTFS
    # (0.8.23) y el Administrador de tareas, el menú Inicio con Buscar, el teclado del Acer, el sonido SOF y seg-instalar-2/3
    # (0.8.24) y la Tableta USB de VirtualBox (TABLETA-USB), la línea de órdenes de 511 y el menú Inicio de cada usuario (INSTALA)
    # (0.8.25) y una sola carpeta de trabajo (la llamada 200, 7), Alt Gr con Ctrl y la selección de texto de los campos
    # (0.8.27) y el disco IDE por DMA de bus maestro, rep insw/outsw, AHCI de 64 K y la FAT a trozos de 256 K
    # (0.8.28) y los arreglos de seguridad de la auditoría 0.8.26
    # (0.8.29) y los de las auditorías del 14/12 (carreras, memoria, cuotas, x87, FS/GS, la letra del sistema)
    # (0.8.30) y los discos dañados, las cuentas sin signo y U3
    # (0.8.31) y la memoria alta, el arranque seguro (la llamada 265), el puntero de rescate, el compositor por zonas y LATENCIA
    ('base', VERSION_0831, 'El sistema base: el núcleo, el intérprete de órdenes, los usuarios, el asistente, INSTALAR, formatear y particionar, el arranque, el Panel de control y la hora por Internet', '', [
        ('ESCRIT8.BIN', r'\HISPA\NUCLEO.BIN'), ('ORDENES.BIN', r'\HISPA\ORDENES.BIN'), ('RATON.BIN', r'\HISPA\RATON.BIN'),
        ('FORMATEA.BIN', r'\HISPA\FORMATEA.BIN'), ('PARTICIO.BIN', r'\HISPA\PARTICIO.BIN'),
        ('TECLADO.BIN', r'\HISPA\TECLADO.BIN'),      # (TABLETA, 0.8.16) el teclado en pantalla
        ('LETRAS.HLS', r'\HISPA\LETRAS.HLS'),        # (LETRAS-FUERA) las letras del modo tableta, fuera del núcleo (caras.cas)
        ('USUARIOS.BIN', r'\HISPA\USUARIOS.BIN'), ('ARGON2.BIN', r'\HISPA\ARGON2.BIN'),
        ('PANEL.BIN', r'\HISPA\PANEL.BIN'), ('HORARED.BIN', r'\HISPA\HORARED.BIN'),
        ('ASISTE.BIN', r'\HISPA\ASISTE.BIN'), ('INSTALAR.BIN', r'\HISPA\INSTALAR.BIN'), ('ACPI.BIN', r'\HISPA\ACPI.BIN'),
        ('LEEME.TXT', r'\HISPA\LEEME.TXT'), ('LEEME.TXT', r'\LEEME.TXT'), ('MANUAL.TXT', r'\HISPA\MANUAL.TXT'),
        ('BOOT.IMG', r'\HISPA\BOOT.IMG'), ('CORE.IMG', r'\HISPA\CORE.IMG')]),
    # (TABLETA, 0.8.16) 1.0.2: el renglón del cursor, al núcleo (el teclado en pantalla sale para él)
    # (0.8.17, 02/12/2026) cambia de verdad frente al publicado (la biblioteca de los programas: la casilla de contraseña, la pantalla) y sube: bloc 1.0.3
    # (0.8.18) 1.0.4: al no poder guardar, el motivo del núcleo (la llamada 252: «NTFS: Windows está en
    # hibernación...», «NTFS: no se cerró bien...»); la 1.0.3 de la 0.8.17 sale con los textos de antes
    # (0.8.25) 1.0.5: la selección de texto de los campos (controles.cas) y BLOC.INI en la carpeta de trabajo (la 200, 7)
    # (0.8.28) bloc 1.0.6: BLOC.INI y sus lenguajes, de la unidad del sistema (la 43); escudo 0.2.4, cuentas 2.0.4,
    # datos 2.0.2, comprim 1.0.4 y compat 1.1.2: la letra del sistema (la 43), las letras TrueType (T2), el ZIP (Z1) y el CAB de dentro (D1)
    ('bloc', '1.0.6', 'El Bloc de notas: pestañas, buscar y reemplazar (con expresiones), colores según el lenguaje, UTF-8 y comparar', 'base >= ' + VERSION_087, [('BLOC.BIN', r'\HISPA\BLOC.BIN')]),    # (BLOC) la 1.0: el Bloc al nivel de un editor serio
    # (TABLETA, 0.8.16) la Consola recibe las teclas del teclado en pantalla
    # (BAY-TRAIL, 0.8.17) «CONSOLA orden»: el intérprete hace esa orden y sigue (ORDENES /K; el icono «Instalar Hispa-Pentium»)
    # (0.8.25) 0.8.25: la selección de texto de los campos (controles.cas) y Alt Gr
    ('consola', VERSION_0825, 'La Consola: el intérprete de órdenes en una ventana', 'base >= 0.7', [('CONSOLA.BIN', r'\HISPA\CONSOLA.BIN')]),
    # (explorador, dispositivos) el explorador de archivos, sus miniaturas y el Administrador de dispositivos
    # (REPRODUCTOR) la 0.9.3: la música (.MP3, .OGG, .FLAC, .WAV, .CUE...) se abre con el Reproductor si está
    # (0.8.8) la 0.9.4: una sola «Editar con Pintura» (Pintura 2 o, sin ella, la de la oficina)
    # (0.8.9) 0.9.5: (COMPAT) «Comprobar compatibilidad» en el menú de un .EXE o de una carpeta
    # (0.8.12) 0.9.6: (INFORME-DISP) «Enviar informe de los dispositivos que fallan» (DISPOSIT.BIN)
    # (0.8.15) 0.9.7: (CD-MÚSICA) «CD de música (E:)», «CD de música (N pistas)» y dos clics, al Reproductor
    # (DISCOS, 0.8.16) 0.9.8: «Formatear...» y «Particiones...» (con la llamada 251: pide la base 0.8.16)
    # (NTFS-ESCRITURA, 0.8.17) 0.9.9: NTFS de leer y escribir; si no, por qué (sucio, hibernación, el diario a medias)
    # (VFAT, 0.8.18) 0.9.10: cambiar de nombre y «Nueva carpeta» con nombres largos (hasta 255 letras: pide la base 0.8.18)
    # (0.8.19) 0.9.11: el informe de dispositivos con todo (ACPI, SMBIOS, USB; la llamada 162), PC Card y CardBus, los fallos USB por puerto (pide la base 0.8.19)
    # (0.8.20) 0.9.12: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.21) 0.9.13: (seg-instalar, C1) un disco sin tabla con algo dentro (Linux...) ya no es «en blanco»
    # (0.8.22) 0.9.14: el informe de dispositivos (anonimizador de palabras enteras, ACPI, el aviso NTFS, sin la reserva sin cifrar, la tarjeta de red y la tabla ARP al final)
    # (0.8.23) 0.9.15: los cuadros que borran, formatean o reemplazan tiran lo tecleado antes, «No» por delante y Esc en ¿Reemplazar? (seg-instalar-3); el informe (seg-0822: anonimizador, consentimiento, 307/308)
    # (ICONOS-EXE) 0.9.16: los programas con su icono (el que traen los de Windows en sus recursos, y los .ICO,
    # leídos aparte por MINIAT /ICONOS; si no, uno de Hispa, de Windows o de MS-DOS, cada uno con su forma); «Por tipo»
    # (las carpetas, los programas y lo demás por grupos), el orden de siempre y recordado (EQUIPO.INI); y (SELECCIÓN)
    # elegir el texto de la dirección y de los campos (Mayús y las flechas, Ctrl+A, Ctrl+C/X/V, dos y tres clics)
    # (0.8.31) 0.9.20: DISPOSIT /ARRANQUE y /REACTIVAR (el arranque seguro, la llamada 265: con una base de antes, error)
    ('equipo', '0.9.20', 'Mi equipo, el explorador de archivos (carpetas, vistas, copiar y pegar, la Papelera, buscar, las miniaturas, formatear y las particiones) y el Administrador de dispositivos', 'base >= ' + VERSION_0820, [
        ('EQUIPO.BIN', r'\HISPA\EQUIPO.BIN'), ('MINIAT.BIN', r'\HISPA\MINIAT.BIN'), ('DISPOSIT.BIN', r'\HISPA\DISPOSIT.BIN')]),
    # (TABLETA, 0.8.16) MUESTRA: los campos (controles.cas) dicen al núcleo dónde se escribe
    # (0.8.17, 02/12/2026) cambia de verdad frente al publicado (la biblioteca de los programas: la casilla de contraseña, la pantalla) y sube: ejemplos 0.8.17
    # (0.8.20) 0.8.20: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.25) 0.8.25: MUESTRA, con la selección de texto de los campos (controles.cas)
    ('ejemplos', VERSION_0825, 'Programas de ejemplo: HOLA, ECO, PRUEBA, BUCLE y MUESTRA (los controles de las ventanas)', 'base >= ' + VERSION_0820, [
        ('HOLA.BIN', r'\HISPA\HOLA.BIN'), ('ECO.BIN', r'\HISPA\ECO.BIN'),
        ('PRUEBA.BIN', r'\HISPA\PRUEBA.BIN'), ('BUCLE.BIN', r'\HISPA\BUCLE.BIN'), ('MUESTRA.BIN', r'\HISPA\MUESTRA.BIN')]),
    # (ACCESORIOS, 21/11/2026) la Calculadora, el Reloj y el Mapa de caracteres,
    # con sus accesos en Accesorios (tipo herramientas: con el hpq.py de la
    # 0.8.5, «--tipo herramientas»; su .MNU dice «tipo=Accesorios»)
    # (AGENDA) la 1.1: el Reloj, con los festivos de festivos.cas (los de la
    # comunidad y los locales) y dos clics en un día abren la Agenda
    # (0.8.13) 1.1.1: (RUEDA, rama paq-grupos) la rueda en la cinta de la Calculadora y en las vueltas del Reloj
    # (TABLETA, 0.8.16) 1.1.2: los campos (controles.cas) dicen al núcleo dónde se escribe (el teclado en pantalla)
    # (0.8.20) 1.1.3: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.25) 1.1.4: la selección de texto en sus campos (controles.cas)
    ('accesori', '1.1.4', 'Accesorios: la Calculadora (científica y de oficina: euros, IVA y cinta), el Reloj (calendario con festivos, alarma, cronómetro y cuenta atrás) y el Mapa de caracteres', 'base >= ' + VERSION_0820, [
        ('CALC.BIN', r'\HISPA\CALC.BIN'), ('RELOJ.BIN', r'\HISPA\RELOJ.BIN'), ('CARACTER.BIN', r'\HISPA\CARACTER.BIN'),
        ('CALC.MNU', r'\HISPA\MENU\CALC.MNU'), ('RELOJ.MNU', r'\HISPA\MENU\RELOJ.MNU'), ('CARACTER.MNU', r'\HISPA\MENU\CARACTER.MNU'),
        ('CALC.ICP', r'\HISPA\MENU\CALC.ICP'), ('RELOJ.ICP', r'\HISPA\MENU\RELOJ.ICP'), ('CARACT.ICP', r'\HISPA\MENU\CARACT.ICP')]),
    # (PROGRAMAS) la 1.2 (sobre la 1.1, la de la revisión de seguridad): los tipos,
    # REPARA, ARCHIVOS, SUELTOS, QUITA /DEPENDIENTES y la ventana unificada
    # «Programas y actualizaciones» (PROGRAMA.BIN, con los controles: base 0.8.2)
    # (0.8.9) 1.6: (COMPAT) los ganchos del Asistente al instalar o actualizar win32 (PAQUETES y ACTUALIZ /BANDEJA)
    # (0.8.10) 1.7: (SDHCI, UEFI) el «núcleo de antes» también en un GRUB.CFG con multiboot2 (lo instalado en SD/eMMC por UEFI)
    # (0.8.11) 1.8: (SIN-ADMIN) un usuario normal pone al día lo instalado con el catálogo firmado (sin /FORZAR)
    # (0.8.13) 1.9: (GRUPOS) los grupos («Toda la Oficina»...: INSTALA GRUPO=, la pestaña Grupos) y (RUEDA) la rueda en la ventana
    # (PAQ-SIGUE, 28/11/2026) 1.9.1: lo bajado a medias sigue donde se cortó (BAJADAS\NOMBRE.PAR con
    # NOMBRE.PAS: lo que mide, su SHA-256 y la serie del catálogo firmado), lo bajado y no instalado
    # no se tira, y el SHA-256 del catálogo manda (si no cuadra, otra vez desde el principio)
    # (VENTANA-ÚNICA) 1.9.1: dos PAQUETES a la vez, nunca (el cerrojo «PAQUETES»
    # del núcleo, la llamada 239: el segundo espera; con una base de antes, como siempre)
    # (0.8.14) 1.9.1 también: (AUDITORÍA P1) sola, sin /DESDE= ni ORIGEN.TXT, solo una carpeta
    # \PAQUETES con su firma (CATALOGO.FIR); una memoria ajena sin firmar ya no manda sobre Internet
    # (0.8.15) 1.9.2: (AUDITORÍA P8) un administrador sin el modo administrador pone al día lo
    # firmado sin pedir nada; instalar, quitar, reparar o /FORZAR piden su contraseña (la 157)
    # (ACER-FIRMA, 0.8.17) 1.9.3: la carpeta \PAQUETES encontrada sola con la firma mala no deja sin actualizaciones: se mira en Internet
    # (DESCARGA-VIVA, 0.8.17) 1.9.4: PAQUETES vigila a DESCARGA (si su avance no cambia en 45 s, la
    # acaba y la vuelve a lanzar: sigue donde iba) y ACTUALIZA sigue con lo demás si uno no se puede
    # traer (al final, «no se han podido traer: ...»); la ventana no dice «Todo al día» entonces
    # (0.8.18) 1.9.5: (auditoría del 02/12/2026) la cabecera del .HPQ, atada a la suma firmada; y
    # (ADMIN-VENTANA) la ventana pide la contraseña una vez y queda en «Modo administrador» (candado
    # abierto, «Salir del modo administrador») hasta que se cierra; con una base de antes, como antes
    # (CADUCA, 03/12/2026, Claude 1) y el catálogo de Internet: aviso si se firmó hace más de 7 días; con más
    # de 21, no se usa (el del servidor se firma cada día). Sigue en 1.9.5: la 1.9.5 aún no está publicada
    # (0.8.19) 1.9.6: la barra de «Actualizar todo» ya no se desborda al 24 % (Acer One 10)
    # (0.8.20) 1.9.7: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.23) 1.9.8: la barra al bajar un paquete grande (el antivirus, al 81 %) y lo que dice arrancado de la memoria (ACER-PAQUETES)
    # (0.8.25) 1.9.9: la selección de texto de los campos (controles.cas)
    # (0.8.28) 1.9.10: ACTUALIZ y PROGRAMA lanzan «\PAQUETES.BIN» con la barra (el del sistema)
    # (0.8.31) 1.9.11: (ACCESOS-MUCHOS) avisa si el acceso de un paquete no vale, si su programa no está o si no cabe
    # (caben los que diga el núcleo, la llamada 68, 4: 128; con una base de antes, 32)
    ('paquetes', '1.9.11', 'Programas y actualizaciones: PAQUETES y su ventana (pendientes, al día, instaladas, sin instalar y grupos, por tipos)', 'base >= ' + VERSION_0820 + ', nucleo >= 0.7', [
        ('PAQUETES.BIN', r'\HISPA\PAQUETES.BIN'), ('ACTUALIZ.BIN', r'\HISPA\ACTUALIZ.BIN'),
        ('PROGRAMA.BIN', r'\HISPA\PROGRAMA.BIN')]),
    # (JUEGOS) la 0.8.7: UDP sin esperar (rpila.cas: un juego lo pregunta en cada cuadro)
    # (0.8.10) la RTL8111/8168 (rrtl.cas) y RED.LOG con Registro=SI
    # (0.8.11) RED.BIN: WIFI.BIN otra vez en el mismo arranque, con «/OTRA» (WIFI.LOG sigue)
    # (0.8.12) (MÓVIL) el móvil por USB (rmovil.cas: RNDIS y CDC-NCM; con una base de antes, sin él)
    # (REMOTA, 26/11/2026) 0.8.12.1: el cortafuegos deja entrar al puerto 2323 (la
    # consola remota «Dejar entrar a Claude», que solo escucha con su ventana abierta)
    # (0.8.13) (RTL8153, rama pentium-rtl8153) los adaptadores de red por USB de cable
    # por CDC-ECM (rmovil.cas: M_ECM; el Realtek RTL8153 en su configuración de ECM,
    # que elige usb.cas de la base 0.8.13; con una base de antes, sin ellos)
    # (REMOTA-SEGURA, 28/11/2026) 0.8.13.1: el cortafuegos deja entrar sin regla solo a SSHD
    # /REMOTA con su ventana abierta (por la tarea, no por el puerto 2323): pide la base 0.8.13.1
    # (PAQ-SIGUE, 28/11/2026) 0.8.13.1: DESCARGAR escribe lo que llega en NOMBRE.PAR desde el
    # principio (si se le acaba, lo bajado sigue ahí), no deja bajar lo mismo dos veces a la vez
    # (acaba con 5), cuenta los intentos sin avanzar y dice «Sigue donde se cortó (N MB de M MB)»
    # (0.8.14) red 0.8.14 (pide la base 0.8.14): lo de las dos ramas y (AUDITORÍA P2, P3, P4)
    # O_WIFI_PONER/QUITAR solo de WIFI.BIN, los UDP de más de 1472 fuera y el DNS y TCP del azar
    # (0.8.15) RED.BIN: cada línea del puerto serie, de una vez (no en tres llamadas: se colaba lo de otro)
    # (DESCARGA-VIVA, 0.8.17) 0.8.17.1: DESCARGAR reescribe su avance cada segundo mientras espera
    # («Esperando datos (N s)», «Reintentando (2 de 5), esperando...», «Sin red: esperando (N s)»)
    # y lo vuelve a intentar si la ventana lo está leyendo (el «Reintentando» se perdía)
    # (0.8.18) 0.8.18: DESCARGAR escribe en el disco de 32 K en 32 K; el TCP, los ACK por tandas (y el
    # dejado para el final no pasa de una conexión a otra); de 390 a 2110 K/s con el simulador del Wi-Fi
    # (0.8.19) la red 0.8.19: la Realtek RTL8139 (IDR, TxConfig) y el informe dice dónde se queda (TravelMate)
    # (0.8.22) la red 0.8.22: la RTL8139 ya no se queda sorda tras una descarga grande (anillo de 32 K,
    # avisos tras CAPR, vigilante, envío abortado reanudado, umbral máximo); IPCONFIG /TODO y PING con el ARP
    # (0.8.23) la red 0.8.23: el vigilante de la RTL8139 en una red callada (B2) y PING con la entrada ARP caducada (B8)
    # (0.8.31) la red 0.8.31: (MOTOR) DESCARGA.BIN es también el motor de las descargas («/TRABAJO=»: pausa y sigue,
    # reintentos, nombres saneados, tope de tamaño); lo usan el Navegador 0.3.0 y Abrir con una dirección web
    ('red', VERSION_0831, 'La red: el servicio de red (RED.BIN; el cable, el Wi-Fi, el móvil y los adaptadores de red por USB), IPCONFIG, PING y DESCARGAR', 'base >= ' + VERSION_0814, [
        ('RED.BIN', r'\HISPA\RED.BIN'), ('IPCONFIG.BIN', r'\HISPA\IPCONFIG.BIN'),
        ('PING.BIN', r'\HISPA\PING.BIN'), ('DESCARGA.BIN', r'\HISPA\DESCARGA.BIN')]),
    # (0.8.17, 02/12/2026) cambia de verdad frente al publicado (la biblioteca de los programas: la casilla de contraseña, la pantalla) y sube: tls 0.8.9 (HTTPS.BIN)
    # (0.8.18, 03/12/2026) HTTPS.BIN cambia de verdad (la biblioteca de los programas): tls 0.8.10
    # (0.8.19) 0.8.11: TLS.BIN cambia de verdad (la biblioteca de los programas)
    # (0.8.22) 0.8.12: HTTPS.BIN cambia de verdad (la biblioteca de la red, redes.cas: detalle_red)
    # (0.8.23) 0.8.13: las autoridades de más, de \HISPA\RAICES y \RAICES de la unidad del sistema (seg-0822)
    # (0.8.28) 0.8.28: (AUDITORÍA 0.8.28 de Claude 1, T1) TLS.BIN no renegocia (BR_OPT_NO_RENEGOTIATION) y enviar() tiene plazo
    # (0.8.31) 0.8.31: HTTPS.BIN cambia de verdad (la biblioteca de los programas: https.cas)
    ('tls', VERSION_0831, 'HTTPS: el servicio TLS (TLS.BIN, con BearSSL) y la orden HTTPS', 'base >= 0.8.1, red >= 0.8.1', [
        ('TLS.BIN', r'\HISPA\TLS.BIN'), ('HTTPS.BIN', r'\HISPA\HTTPS.BIN')]),
    # (0.8.9) SSH con el terminal nuevo en su ventana (ssh/vt.c: xterm-256color, el tamaño con window-change; el del Termómetro)
    # (REMOTA, 26/11/2026) 0.9: «Dejar entrar a Claude», la consola remota (SSHD /REMOTA,
    # ssh/remota.c), con su acceso en el menú Inicio y en el tapiz (REMOTA.MNU); pide
    # la red 0.8.12.1 (el cortafuegos deja el 2323)
    # (REMOTA-SEGURA, 28/11/2026) 0.9.1: la huella grande, siempre la contraseña de un
    # administrador, la visita con permisos acotados (C:\REMOTA), «Echar» acaba lo suyo y
    # los fallos seguidos y por origen; pide la base y la red 0.8.13.1 (al juntarlo en la
    # 0.8.14, la base y la red 0.8.14)
    # (0.8.14) 0.9.1 también: (AUDITORÍA P5) «SSH -g» solo graba en la carpeta del usuario
    # (0.8.15) 0.9.2: (AUDITORÍA P6) la llave y los servidores conocidos de SSH, en
    # X:\USUARIOS\<c>\AJUSTES\SSH (su dueño Y SSH.BIN); pide la base 0.8.15, que muda lo de \HISPA\SSH
    # (CLAVES, 0.8.17) 0.9.3: «Dejar entrar a Claude»: «Mostrar la contraseña» y el aviso de Bloq Mayús
    # (0.8.19) 0.9.4: SSHD /SERVICIO apagado no escucha (auditoría del 02/12) y Mayús+Tab por SSH (ESC [ Z)
    ('ssh', '0.9.6', 'SSH: entrar en otros equipos (SSH) y en este desde otros (SSHD, con los usuarios del equipo; apagado hasta que se encienda) y «Dejar entrar a Claude» (la consola remota, con un código de un solo uso)', 'base >= ' + VERSION_0815 + ', red >= ' + VERSION_0814, [
        ('SSH.BIN', r'\HISPA\SSH.BIN'), ('SSHD.BIN', r'\HISPA\SSHD.BIN'), ('REMOTA.MNU', r'\HISPA\MENU\REMOTA.MNU')]),
    # (0.8.17, auditoría del 02/12/2026) 0.8.10: en la tabla de nombres, solo nombres limpios (el Hostname
    # de otro nodo podía poner cualquier nombre, p. ej. actualiza.hispados.es, antes que el DNS)
    # (0.8.19) 0.8.11: /SERVICIO, apagado, no se conecta (auditoría del 02/12)
    ('tailscal', '0.8.13', 'Tailscale y WireGuard: la red privada de sus equipos, cada uno con su nombre y su IP 100.x', 'base >= 0.8.4, red >= 0.8.4, tls >= 0.8.1', [
        ('TAILSCAL.BIN', r'\HISPA\TAILSCAL.BIN'), ('WG.BIN', r'\HISPA\WG.BIN')]),
    # (WIFI) el Wi-Fi (castel/nucleo32/wifi/, docs/PENTIUM.md «El Wi-Fi»); el microcódigo, con su licencia
    # (0.8.10) (INTEL) la Intel 7265, etapa 1: encuentra las redes (sin el firmware de Intel, que no va en el paquete)
    # (0.8.11) (SIN-ADMIN) el diagnóstico en WIFI.LOG sin Registro=SI, y la ventana dice dónde está
    # (0.8.12) (MÓVIL) la ventana dice «la red va por el móvil por USB»
    # (0.8.13) (HPMINI-RADIO) la radio apagada por la patilla W_DISABLE#: la mira cada segundo y enciende sola; la tecla del Wi-Fi
    # (0.8.13) (ACER-WIFI) la RTL8723BS del Acer One 10 ya oye: la tabla RadioA con sus condiciones, las antenas
    # del EFUSE y la prueba de antenas al encender; WIFI.LOG con la antena y la recepción; \SDIO.TXT también de C:
    # (0.8.14) (ACER-TÁCTIL) sin la prueba de las 6 maneras de la antena al encender la RTL8723BS
    # (no oía nada en ninguna y retrasaba el arranque 6 s): la antena 0, como Linux
    # (0.8.15) (AUDITORÍA V3) \SDIO.TXT solo de la unidad del sistema; la controladora, en la zona de
    # un aparato que no sea otro del PCI, y sus escrituras solo en el GPIO, el PMC y la controladora
    # (0.8.17) (CLAVES) REDWIFI: «Mostrar la contraseña», el aviso de Bloq Mayús y Ctrl+V
    # (0.8.18) WIFI.BIN no duerme a medias de una descarga y mira la tarjeta con paso creciente
    # (0.8.18, TRASLADO-FW) con cuentas, el firmware de C:\FIRMWARE lo traslada el núcleo a \HISPA\FIRMWARE (base 0.8.18)
    # (0.8.20) 0.8.20: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.23) la 0.8.23: el nombre de la red conectada, para el Administrador de tareas (un núcleo de antes no hace nada)
    # (0.8.25) 0.8.25: REDWIFI, con la selección de texto de los campos (controles.cas)
    # (FW-DESCARGA) FWINTEL.BIN, «Descargar el firmware de la Wi-Fi»: el de Intel, de kernel.org, solo si el
    # usuario lo pide y acepta la licencia (el firmware de Intel NUNCA va en el paquete). La 0.8.31: con FWINTEL.BIN,
    # el botón en REDWIFI y, en WIFI.LOG, la huella del .ucode que se carga (F-2, F-2b)
    ('wifi', VERSION_0831, 'El Wi-Fi: el servicio Wi-Fi (WIFI.BIN: Broadcom BCM43224/43225, Atheros AR9285 y Realtek RTL8723BS, que reparte la antena con el Bluetooth), su ventana (REDWIFI) y el microcódigo de Broadcom',
     'base >= ' + VERSION_0820 + ', red >= ' + VERSION_WIFI, [
        ('WIFI.BIN', r'\HISPA\WIFI.BIN'), ('REDWIFI.BIN', r'\HISPA\REDWIFI.BIN'), ('FWINTEL.BIN', r'\HISPA\FWINTEL.BIN'), ('WIFI.TXT', r'\HISPA\WIFI.TXT'),
        ('BCM43XX.FW', r'\HISPA\BCM43XX.FW'), ('BCM43XXH.FW', r'\HISPA\BCM43XXH.FW'), ('BCM43XX.TXT', r'\HISPA\BCM43XX.TXT')]),
    # (BLUETOOTH) etapas 1 y 2: el HCI por USB (también los Intel, con su firmware aparte), emparejar con SSP y los teclados y ratones (HID)
    # (BT-UART, 0.8.16) 0.2: los ratones y teclados BLE y el Bluetooth de la UART de las tabletas (la RTL8723BS del Acer One 10, con el H5)
    # (0.8.17, 02/12/2026) 0.3: el arreglo de seguridad de la auditoría del 02/12 (BLE por BR/EDR y el reparto de claves del SMP)
    # (BT-REINICIO, 03/12/2026) 0.4, solo por el servidor para la 0.8.17: el firmware de la Realtek por lo que lleva (los nombres cortos de INSTALAR, también en C:\FIRMWARE con cuentas), 1,5 Mbaudios en caliente y el aviso de qué falta
    # (0.8.18, TRASLADO-FW) 0.5: con cuentas, el firmware ya no se mira en C:\FIRMWARE (lo puede escribir cualquiera):
    # el núcleo 0.8.18 lo traslada solo a \HISPA\FIRMWARE al arrancar (por eso pide la base 0.8.18)
    # (0.8.19) 0.6: (auditoría del 02/12) SMP sin claves de menos de 7 octetos (KNOB) y el descriptor HID del SDP, por niveles
    ('bluetoot', '0.6.2', 'El Bluetooth: el servicio Bluetooth (BT.BIN: adaptadores USB, también los de Intel, y el de la UART de las tabletas Bay Trail), emparejar y los teclados y ratones Bluetooth (también los BLE); la orden BT y su ventana',
     'base >= ' + VERSION_0818, [
        ('BT.BIN', r'\HISPA\BT.BIN'), ('BT.TXT', r'\HISPA\BT.TXT')]),
    # (MULTIMEDIA) 1.1: dice al núcleo lo que ya ha salido por el DAC de cada canal
    # (Estado_sonido versión 2: C_SONADOS; con un núcleo de antes no se usa)
    # (0.8.19) 1.2: el ALi M5451 (TravelMate 632XV) y el LPE de las tabletas Bay Trail con el RT5640, sin firmware y con caja negra (pide la base 0.8.19)
    # (0.8.20) 1.3: (CAPA-BSD) la capa BSD en SONIDO.BIN y, en \HISPA\DRIVERS, los controladores de
    # sonido de OpenBSD sin tocar como módulos (AUTRI.HBD: ALi M5451, Trident, SiS 7018; AUICH.HBD:
    # AC'97 de Intel; BSD de 2 y 3 cláusulas, terceros/bsd/LICENCIAS.md), de prueba: van detrás de los
    # nuestros («sonido=» en SONIDO.INI); lo que dice el de BSD, a ARRANQUE.TXT (la llamada 193: pide la base 0.8.20)
    # (0.8.23) 1.4: el LPE de las tabletas Bay Trail con el firmware SOF (aparte; solo el conocido, por su SHA-256)
    # (0.8.24) 1.5: el firmware SOF, en la unidad DEL SISTEMA (SC_INFO_UNIDAD); si no se sabe cuál es, no se carga
    # (0.8.31) 1.5.2: MEZCLA-80 (sin «hueco al empezar», el tono da 100 ms de una vez, lo sonado nunca va atrás; con una base
    # de antes, el canal empieza igual con sus 80 ms o al dejar de crecer)
    ('sonido', '1.5.2', 'El sonido: el servicio de sonido (HD Audio, ALi M5451, AC\'97, Sound Blaster 16 y el LPE de las tabletas Bay Trail; SONIDO.BIN y la orden SONIDO), los sonidos del sistema y, de prueba, los controladores de sonido de OpenBSD (capa BSD)',
     'base >= ' + VERSION_0820, [
        ('SONIDO.BIN', r'\HISPA\SONIDO.BIN'), ('INICIO.WAV', r'\HISPA\INICIO.WAV'), ('APAGAR.WAV', r'\HISPA\APAGAR.WAV'),
        ('AVISO.WAV', r'\HISPA\AVISO.WAV'), ('ERROR.WAV', r'\HISPA\ERROR.WAV'),
        ('AUTRI.HBD', r'\HISPA\DRIVERS\AUTRI.HBD'), ('AUICH.HBD', r'\HISPA\DRIVERS\AUICH.HBD')]),
    # (OFICINA2) hvprun 0.10: la rueda, Alt+letra, los títulos largos (con más
    # de 63 letras el núcleo no hacía la ventana), el módulo en la unidad del
    # sistema y la carpeta de los documentos (castel/nucleo32/hvprun/poficina.inc)
    # (0.8.13) 0.10.1: el guardar seguro de la 0.9.31 (api.inc 98 a 102, ventanas/guardar.inc y
    # hvprun/pguardar.inc): los .HVP de la oficina 1.1.1 guardan por ahí
    ('hvprun', '0.10.2', 'HVPRUN: los programas de Hispa Ventanas dentro del escritorio (con su sonido, la rueda y Alt+letra)', 'base >= 0.7', [
        ('HVPRUN.BIN', r'\HISPA\HVPRUN.BIN')]),
    # (OFICINA2) la oficina 1.1: con Datos, el Lector, Publicaciones y
    # Presentaciones, y los tipos de letra en todos sus tamaños (TIPOS12/24/32)
    # (0.8.13) 1.1.1: los .HVP de Hispa-DOS 0.9.31 (el guardar seguro): piden hvprun 0.10.1
    ('oficina', '1.1.1', 'La oficina de Hispa-386: Pluma, Cuentas, Facturas, Datos, Presentaciones, Publicaciones y Lector', 'hvprun >= 0.10.1', [
        ('FACTURAS.HVP', r'\OFICINA\FACTURAS.HVP'), ('PLUMA.HVP', r'\OFICINA\PLUMA.HVP'),
        ('CUENTAS.HVP', r'\OFICINA\CUENTAS.HVP'), ('MIRADOR.HVP', r'\OFICINA\MIRADOR.HVP'),
        ('DATOS.HVP', r'\OFICINA\DATOS.HVP'), ('LECTOR.HVP', r'\OFICINA\LECTOR.HVP'),
        ('PUBLICA.HVP', r'\OFICINA\PUBLICA.HVP'), ('PRESENTA.HVP', r'\OFICINA\PRESENTA.HVP'),
        ('TIPOS.DAT', r'\OFICINA\TIPOS.DAT'), ('TIPOS12.DAT', r'\OFICINA\TIPOS12.DAT'),
        ('TIPOS24.DAT', r'\OFICINA\TIPOS24.DAT'), ('TIPOS32.DAT', r'\OFICINA\TIPOS32.DAT'),
        ('DICCIO.DAT', r'\OFICINA\DICCIO.DAT')]),
    # (OFICINA2) Pintura, aparte (tipo multimedia, como el Mirador). (PINTURA32,
    # 0.8.8) La 2.0 es Pintura 2, el programa de dibujo de 32 bits
    # (castel/nucleo32/oficina/pintura): sustituye a la 1.0 (el PINTURA.HVP de
    # Hispa-386, en HVPRUN) y sigue siendo del sistema. Pide base 0.8.6 (la
    # llamada 172, el fondo de escritorio). Con ella, el menú (PINTURA.MNU,
    # tipo=Multimedia) y Mi equipo («Editar con Pintura», los .PCX) la usan
    # (VFAT, 0.8.18) 2.0.2: la oficina común (so_nombres_largos = 1): guarda con el nombre que se le da; pide la base 0.8.18
    # (0.8.19) 2.0.3: (auditoría del 02/12, BAJOS) la oficina común y stb_truetype con sus topes
    # (0.8.23) 2.0.4: la biblioteca común de la oficina, al día con la de Hispa-64 (la oficina 2)
    # (0.8.31) 2.0.7: (ABRIR-URL) Abrir y «pegar desde un archivo» con una dirección http(s) (con el motor de las descargas:
    # red 0.8.31; sin él, lo dice) y el portapapeles del sistema con imágenes (la llamada 40, códigos 4 a 7: base 0.8.31)
    ('pintura', '2.0.7', 'Pintura 2: dibujar y retocar imágenes en color verdadero (PNG, JPG, BMP, GIF, PCX, ICO, TGA; a PDF; fondo de escritorio)', 'base >= ' + VERSION_0818, [
        ('PINTURA.BIN', r'\HISPA\PINTURA.BIN'), ('PINTURA.TXT', r'\HISPA\PINTURA.TXT'),
        ('PINTURA.MNU', r'\HISPA\MENU\PINTURA.MNU'), ('PINTURA.ICP', r'\HISPA\MENU\PINTURA.ICP')]),
    # [WIN32] los programas de Windows de 32 bits y DirectX (docs/pentium/WIN32.md)
    # (JUEGOS, 22/11/2026) win32 1.2: lo que pide un juego (hilos de verdad, SEH,
    # el registro, MSVCRT de VC6, el ratón de los juegos, UDP, la mezcla en su
    # hilo, el CD de sonido; WIN32 COMPRUEBA y WIN32.LOG). Vale con la base de
    # antes (sin las llamadas 183 a 186 hace lo de siempre); con todo, la base
    # que las lleve (la rama win32-juegos)
    # (HL, 22/11/2026) win32 1.3: lo que pedía Half-Life 1 (las DLL donde las
    # busca Windows, WSOCK32 por número, mmio, el mezclador, WININET, la
    # seguridad de ADVAPI32...; WIN32 COMPRUEBA /CON y /MAQUINA). Los mismos archivos
    # (MULTIMEDIA) win32 1.4: la API multimedia (docs/MULTIMEDIA.md): la hora de
    # los sucesos (GetMessageTime, DirectInput), DirectSound por lo que suena,
    # Flip y WaitForVerticalBlank en el refresco, Sleep fino con
    # timeBeginPeriod y los mandos USB. Con una base de antes (sin la 250) hace
    # lo de siempre
    # (0.8.19) 1.5: lo que pedía Half-Life 1 «Anthology» (SHLWAPI, IMM32, OLEAUT32, IPHLPAPI, XINPUT, DWMAPI, colas de temporizadores, CreateProcess...) y los iconos con topes (pide la base 0.8.19)
    # (INSTALA, 11/12/2026) 1.6: lo que pedía el instalador de Carlos (Inno Setup 5
    # en Unicode): las ventanas en Unicode, las W que faltaban, MSIMG32, MPR,
    # SHFOLDER, RichEdit, VERSION y SHELL32 de verdad, los ganchos, el MDI,
    # COMCTL32 (listas de imágenes, barras planas), OLE32 (IShellLink: el
    # acceso del menú Inicio) y OLEAUT32 (SAFEARRAY, VariantChangeType). Vale
    # con la base de antes; con la 0.8.24, el acceso sale en el menú Inicio
    # (0.8.25) 1.7: el árbol (SysTreeView32), GetDiskFreeSpace de la unidad de la ruta, Alt Gr, CF_UNICODETEXT, la carpeta de trabajo (200, 7), TEMP del usuario y la auditoría de la 0.8.24
    # (0.8.27) 1.9: ReadFile y WriteFile sueltan el cerrojo grande mientras trabaja el disco (los otros hilos del programa siguen)
    # (0.8.31) 1.9.4: GlobalMemoryStatus topado en 0x7FFFFFFF (MEM-2) y DirectSound/WINMM con sonada.h (R-3, R-4)
    ('win32', '1.9.4', 'Programas de Windows de 32 bits, juegos e instaladores (también los «repack»: Inno + ISDone + unarc.dll): hilos, SEH, registro, Unicode, DirectX (con sonido, CD, mandos y el refresco), OpenGL, WININET; WIN32.BIN, sus DLL y los ejemplos', 'base >= ' + VERSION_0819, [
        ('WIN32.BIN', r'\HISPA\WIN32.BIN'),
        ('MSVCRT.DLL', r'\WIN32\MSVCRT.DLL'), ('UCRT.DLL', r'\WIN32\UCRT.DLL'), ('COMCTL32.DLL', r'\WIN32\COMCTL32.DLL'),
        ('WINMM.DLL', r'\WIN32\WINMM.DLL'), ('DDRAW.DLL', r'\WIN32\DDRAW.DLL'), ('DSOUND.DLL', r'\WIN32\DSOUND.DLL'),
        ('DINPUT.DLL', r'\WIN32\DINPUT.DLL'), ('OLE32.DLL', r'\WIN32\OLE32.DLL'),
        ('OPENGL32.DLL', r'\WIN32\OPENGL32.DLL'), ('GLU32.DLL', r'\WIN32\GLU32.DLL'),   # [GL]
        ('CALC32.EXE', r'\HISPA32\CALC32.EXE'), ('HOLA32.EXE', r'\HISPA32\HOLA32.EXE'), ('CTL32.EXE', r'\HISPA32\CTL32.EXE'),
        ('MENU32.EXE', r'\HISPA32\MENU32.EXE'), ('AVISO32.EXE', r'\HISPA32\AVISO32.EXE'), ('NAVES.EXE', r'\HISPA32\NAVES.EXE'),
        ('GLPRUEBA.EXE', r'\HISPA32\GLPRUEBA.EXE'), ('ENGRANA.EXE', r'\HISPA32\ENGRANA.EXE'),   # [GL]
        ('NAVES.ICP', r'\HISPA32\NAVES.ICP'), ('NAVES.MNU', r'\HISPA\MENU\NAVES.MNU')]),
]


def falla(texto):
    sys.stderr.write('hpq: %s\n' % texto)
    sys.exit(1)


def a437(t):
    try:
        return t.encode('cp437')
    except UnicodeEncodeError:
        falla('«%s» lleva letras que no están en la página 437' % t)


def comprueba_lista(t, que):
    t = t.strip()
    if not t:
        return ''
    trozos = [x.strip() for x in t.split(',')]
    for x in trozos:
        m = LISTA.match(x)
        if not m:
            falla('«%s» (en %s) no vale: «nombre», o «nombre >= 1.2»' % (x, que))
    return ', '.join(trozos)


# (WIFIMEM) los archivos de este equipo, en \HISPA (o en la raíz de la memoria
# USB): las redes Wi-Fi recordadas y su llave (WIFI.INI, WIFI.NUE, WIFI.LLV),
# los aparatos Bluetooth (BT.INI, BT.LLV), los usuarios (USUARIOS.TXT,
# USUARIOS.NUE), la semilla del azar (AZAR.SEM) y los ajustes (HISPA.INI)
DEL_EQUIPO = {'WIFI.INI', 'WIFI.NUE', 'WIFI.LLV', 'WIFI.FIR', 'BT.INI', 'BT.LLV', 'USUARIOS.TXT', 'USUARIOS.NUE', 'AZAR.SEM', 'HISPA.INI'}


def comprueba_destino(d):
    if not d.startswith('\\') or d.endswith('\\'):
        falla('el destino «%s» tiene que ser una ruta entera: \\CARPETA\\ARCHIVO.EXT' % d)
    trozos = d[1:].split('\\')
    for t in trozos:
        if not TROZO_83.match(t):
            falla('el destino «%s» no es de nombres 8+3 en mayúsculas' % d)
    if d.upper().startswith('\\HISPA\\PAQUETES\\'):
        falla('\\HISPA\\PAQUETES es la base de datos de lo instalado: ahí no va un archivo de un paquete')
    # (WIFIMEM) lo del equipo (las redes Wi-Fi recordadas, el Bluetooth, los
    # usuarios, el azar, HISPA.INI): ninguna actualización lo pisa (el núcleo
    # tampoco deja a PAQUETES escribir los de las redes Wi-Fi y del Bluetooth:
    # permisos.cas, regla_propia)
    if d.upper().rsplit('\\', 1)[-1] in DEL_EQUIPO and d.upper().count('\\') <= 2 and (d.upper().count('\\') == 1 or d.upper().startswith('\\HISPA\\')):
        falla('«%s» es de este equipo (las redes Wi-Fi, el Bluetooth, los usuarios...), no del sistema: no puede ir en un paquete' % d)
    if len(d) > 79:
        falla('el destino «%s» es demasiado largo' % d)
    return d


def sha(datos):
    return hashlib.sha256(datos).hexdigest()


def cabecera(nombre, version, descripcion, necesita, choca, archivos, tipo=''):
    """archivos: [(destino, datos)]. Da la cabecera (en octetos)."""
    if not NOMBRE.match(nombre):
        falla('el nombre «%s» no vale (hasta 8 letras: a-z, 0-9, - y _)' % nombre)
    if not VERSION.match(version):
        falla('la versión «%s» no vale (números separados por puntos)' % version)
    if len(archivos) > MAX_ARCHIVOS:
        falla('demasiados archivos en un paquete (hasta %d)' % MAX_ARCHIVOS)
    vistos = set()
    lineas = [MAGIA, 'nombre=' + nombre, 'version=' + version,
              'descripcion=' + descripcion.replace('\n', ' ')[:200]]
    if tipo:
        lineas.append('tipo=' + tipo_valido(tipo))    # (PROGRAMAS)
    lineas += ['necesita=' + comprueba_lista(necesita, 'necesita'),
              'choca=' + comprueba_lista(choca, 'choca')]
    for d, datos in archivos:
        comprueba_destino(d)
        if d.upper() in vistos:
            falla('el destino «%s» sale dos veces' % d)
        vistos.add(d.upper())
        lineas.append('archivo=%s %d %s' % (d, len(datos), sha(datos)))
    lineas.append('fin')
    c = b''.join(a437(x) + b'\r\n' for x in lineas)
    if len(c) > MAX_CABECERA:
        falla('la cabecera no cabe en %d octetos' % MAX_CABECERA)
    return c


def haz_paquete(salida, nombre, version, descripcion, necesita, choca, archivos, tipo=''):
    c = cabecera(nombre, version, descripcion, necesita, choca, archivos, tipo)
    with open(salida, 'wb') as f:
        f.write(c)
        for _, datos in archivos:
            f.write(datos)
    return c


def lee_paquete(ruta):
    """Da (campos, archivos [(destino, tamaño, sha)], largo de la cabecera, datos)."""
    datos = open(ruta, 'rb').read()
    fin = datos.find(b'\r\nfin\r\n')
    if not datos.startswith(MAGIA.encode() + b'\r\n') or fin < 0:
        falla('%s no es un paquete .HPQ' % ruta)
    largo = fin + 7
    campos = {}
    archivos = []
    for linea in datos[:fin].decode('cp437').split('\r\n')[1:]:
        k, _, v = linea.partition('=')
        if k == 'archivo':
            d, t, s = v.split(' ')
            archivos.append((d, int(t), s))
        else:
            campos[k] = v
    return campos, archivos, largo, datos


def mira(ruta):
    campos, archivos, largo, datos = lee_paquete(ruta)
    print('%s: %s %s — %s' % (os.path.basename(ruta), campos.get('nombre'), campos.get('version'), campos.get('descripcion')))
    print('  tipo:     %s' % tipo_de(campos.get('nombre'), campos))
    print('  necesita: %s' % (campos.get('necesita') or '(nada)'))
    print('  choca:    %s' % (campos.get('choca') or '(nada)'))
    malos = 0
    p = largo
    for d, t, s in archivos:
        bien = sha(datos[p:p + t]) == s and p + t <= len(datos)
        malos += not bien
        print('  %-30s %9d  %s' % (d, t, 'bien' if bien else 'MAL (la suma no es la suya)'))
        p += t
    if p != len(datos):
        print('  el paquete mide %d octetos y tenía que medir %d' % (len(datos), p))
        malos += 1
    return 1 if malos else 0


def catalogo(carpeta):
    filas = []
    tipos = {}
    for n in sorted(os.listdir(carpeta)):
        if not n.upper().endswith('.HPQ'):
            continue
        ruta = os.path.join(carpeta, n)
        campos, _, _, datos = lee_paquete(ruta)
        if n != n.upper() or not TROZO_83.match(n):
            falla('el paquete %s tiene que llamarse en 8+3 y en mayúsculas' % n)
        filas.append('paquete=%s %s %s %d %s %s' % (campos['nombre'], campos['version'], n, len(datos), sha(datos),
                                                    campos.get('descripcion', '')))
        if tipo_de(campos['nombre'], campos) != 'otros':
            tipos[campos['nombre']] = tipo_de(campos['nombre'], campos)
    # (PROGRAMAS) y el tipo de cada uno, aparte (un PAQUETES de antes no lo mira;
    # «otros», el de no saberlo, no se escribe)
    filas += ['tipo=%s %s' % (k, tipos[k]) for k in sorted(tipos)]
    # (0.8.6) los que son del sistema: un sistema que se pone al día
    # (PAQUETES ACTUALIZA) los instala también si no los tiene (los que salen
    # en una versión nueva: accesori, sonido, wifi, escudo...), salvo los que
    # se han quitado a propósito (QUITADOS.TXT); un PAQUETES de antes no mira
    # estas líneas
    hay = {x.split()[0][len('paquete='):] for x in filas if x.startswith('paquete=')}
    filas += ['sistema=%s' % n for n in sorted(DEL_SISTEMA) if n in hay]
    # (GRUPOS) y los grupos (un PAQUETES de antes de la 1.9 no los mira)
    filas += lineas_grupos(hay)
    with open(os.path.join(carpeta, 'CATALOGO.TXT'), 'wb') as f:
        f.write(a437(MAGIA_CATALOGO) + b'\r\n')
        for x in filas:
            f.write(a437(x) + b'\r\n')
    return len([x for x in filas if x.startswith('paquete=')])


def busca(nombre, carpetas):
    for c in carpetas:
        r = os.path.join(c, nombre)
        if os.path.isfile(r):
            return r
    falla('no está %s en %s' % (nombre, ', '.join(carpetas)))


# Los paquetes que no van con el sistema (INSTALAR no los pone: se instalan
# desde «Programas y actualizaciones» o con PAQUETES INSTALA), hechos con
# «hpq.py opcionales SALIDA CARPETA...» de lo que deja su hacer.sh (los
# archivos se buscan por su ruta relativa en esas carpetas). Van en el
# catálogo de Internet con los del sistema (nucleo32/actualiza.sh).
NAVEGA_RECURSOS = ['DEFAULT.CSS', 'QUIRKS.CSS', 'ADBLOCK.CSS', 'INTERNAL.CSS', 'MESSAGES', 'BROTLI.DIC', 'INICIO.HTM']
NAVEGA_FUENTES = ['SANS.TTF', 'SANSN.TTF', 'SERIF.TTF', 'SERIFN.TTF', 'MONO.TTF', 'MONON.TTF']
OPCIONALES = [
    # (0.8.13) 0.2.4: lo de la auditoría de los Navegadores de la 0.9.31 (w32/surf y w32/navega tal
    # cual: CORS en fetch y XMLHttpRequest, SameSite, localStorage por origen, pushState, HSPTLS, WSOCK32)
    # (0.8.15) 0.2.5: (AUDITORÍA P6) las galletas, NAVEGA2.ALM y SURFJS.LOG en
    # X:\USUARIOS\<c>\AJUSTES\NAVEGA (su dueño Y el Navegador); pide la base 0.8.15 (la que las muda)
    # (0.8.17) 0.2.6: (auditoría del 02/12/2026) la caché de guiones, por su CONTENIDO (w32/surf y w32/navega)
    # (0.8.18) 0.2.7: (auditoría del 02/12/2026) nada activo por http en una página https; el candado, solo con todo cifrado
    # (0.8.19) 0.2.8: el menú lateral de clicgest.es (transform: translate, :has() y calc() en
    # libcss/NetSurf/cssvar.c: docs/PENTIUM.md, «navega 0.2.8»; se hizo como «0.2.6» sobre la 0.8.16)
    # (0.8.20) 0.2.9: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.23) 0.2.10: «Usar esta como página de inicio» (INICIO.TXT de cada usuario)
    # (0.8.31) 0.3.0: (NAVEGADOR-ZOOM) el zoom, los menús de imagen y de enlace («Guardar imagen como...», «Copiar imagen»),
    # el cuadro «Guardar como» y las descargas grandes con el motor (DESCARGA.BIN de red 0.8.31: por eso la pide)
    ('navega', '0.3.0', 'El Navegador: la web de hoy (NetSurf con JavaScript), con pestañas y descargas',
     'base >= ' + VERSION_0820 + ', red >= ' + VERSION_0831 + ', tls >= 0.8.1', [
        ('NAVEGA/NAVEGA.BIN', r'\HISPA\NAVEGA\NAVEGA.BIN'), ('NAVEGA/NAVEGA.INI', r'\HISPA\NAVEGA\NAVEGA.INI'),
        ('NAVEGA/LEEME.TXT', r'\HISPA\NAVEGA\LEEME.TXT')]
     + [('NAVEGA/RECURSOS/' + n, '\\HISPA\\NAVEGA\\RECURSOS\\' + n) for n in NAVEGA_RECURSOS]
     + [('NAVEGA/FUENTES/' + n, '\\HISPA\\NAVEGA\\FUENTES\\' + n) for n in NAVEGA_FUENTES]
     + [('NAVEGA.MNU', r'\HISPA\MENU\NAVEGA.MNU'), ('NAVEGA.ICP', r'\HISPA\MENU\NAVEGA.ICP')]),
    # (ESCUDO) el antivirus (castel/nucleo32/escudo/paquete.sh). Sus firmas, aparte
    # (los paquetes «escbase», «escmes» y «escdia», que hace tools/escudo_firmas.py)
    # (0.8.10) 0.2.2: sin la lista de paquetes, otra vez a los 10 s, y el aviso en corto (el HP Mini)
    # (0.8.19) 0.2.3: (auditoría del 02/12) dice lo que no ha podido mirar y mira un ZIP con algo delante
    # (0.8.31) 0.2.5: (N-1 de Claude 1) ESCUDO /DESCARGA ya no da 0 si NO ha revisado: 3 no se puede abrir o leer, 4 no se ha
    # podido mirar entero, 5 revisar las descargas está apagado (lo usan el motor de las descargas y Correo)
    ('escudo', '0.2.5', 'Escudo: el antivirus (con las firmas de ClamAV), para el equipo y para revisar memorias USB',
     'base >= 0.8.3, red >= 0.8.1, tls >= 0.8.1', [
        ('ESCUDO.BIN', r'\HISPA\ESCUDO.BIN'), ('ESCUDO/LEEME.TXT', r'\HISPA\ESCUDO\LEEME.TXT'),
        ('MENU/ESCUDO.MNU', r'\HISPA\MENU\ESCUDO.MNU'), ('MENU/ESCUDO.ICP', r'\HISPA\MENU\ESCUDO.ICP')]),
    # (PDF) Hispa-PDF (castel/nucleo32/pdf/paquete.sh): la orden PDF y su
    # ventana; del tipo «oficina» (en la 0.8.5: TIPOS de hpq.py y tipo_de)
    # (0.8.17) 1.0.1: AES-256 (R6) con la norma: el «hash 2.B» se paraba una ronda tarde a veces y uno de
    # cada veinte PDF cifrados no se abría fuera (qpdf: «invalid password»); lo cifrado así se sigue abriendo
    # (VFAT, 0.8.18) 1.0.2: los nombres largos al guardar («\\DOCUMENT\\Nuevo documento.pdf»): pide la base 0.8.18
    # (0.8.19) 1.0.3: (auditoría del 02/12, BAJOS) stb_truetype con sus topes
    # (0.8.20) 1.0.4: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.25) 1.0.5: la selección de texto de los campos (controles.cas)
    ('pdf', '1.0.8', 'Hispa-PDF: unir, separar, girar, ordenar, comprimir y cifrar PDF; PDF a imágenes y a texto; imágenes a PDF',
     'base >= ' + VERSION_0820, [
        ('PDF.BIN', r'\HISPA\PDF.BIN'), ('HISPAPDF.BIN', r'\HISPA\HISPAPDF.BIN'), ('PDF/LEEME.TXT', r'\HISPA\PDF\LEEME.TXT'),
        ('MENU/HISPAPDF.MNU', r'\HISPA\MENU\HISPAPDF.MNU'), ('MENU/HISPAPDF.ICP', r'\HISPA\MENU\HISPAPDF.ICP')]),
    # (PLUMA32) Pluma 2, el procesador de textos de 32 bits (castel/nucleo32/oficina/pluma/paquete.sh;
    # tipo «oficina»): con él instalado, el menú y Mi equipo lo usan en lugar del Pluma de Hispa-386
    # (0.8.8) la 2.0.1: la misma Pluma con la biblioteca común de la oficina de
    # Cuentas 2 y Pintura 2 (memchr, strrchr, F11 y F12, las imágenes TGA)
    # (TABLETA, 0.8.16) 2.0.3: el corrector común (oficina/comun/orto_usuario.c: las palabras propias, las mismas que el teclado en pantalla)
    # (VFAT, 0.8.18) 2.0.4: la oficina común (so_nombres_largos = 1): guarda con el nombre que se le da; pide la base 0.8.18
    # (0.8.19) 2.0.5: PLUMA.BIN cambia de verdad
    # (0.8.23) 2.0.6: la oficina 2 (la biblioteca común, abre los .PLU de Hispa-8086, la carpeta de cada usuario)
    # (0.8.31) 2.0.9: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('pluma', '2.0.9', 'Pluma 2: el procesador de textos de 32 bits (.PLU, .ODT, .DOCX, .RTF y .TXT; exporta a PDF; ortografía)',
     'base >= ' + VERSION_0818, [
        ('PLUMA.BIN', r'\HISPA\PLUMA.BIN'), ('PLUMA/LEEME.TXT', r'\HISPA\PLUMA\LEEME.TXT'),
        ('PLUMA/DICCIO.DAT', r'\HISPA\PLUMA\DICCIO.DAT'),
        ('MENU/PLUMA.MNU', r'\HISPA\MENU\PLUMA.MNU'), ('MENU/PLUMA.ICP', r'\HISPA\MENU\PLUMA.ICP')]),
    # (CUENTAS32) Cuentas 2, la hoja de cálculo de 32 bits (castel/nucleo32/oficina/cuentas/paquete.sh;
    # tipo «oficina»): con ella instalada, el menú y Mi equipo la usan en lugar del Cuentas de Hispa-386
    # (VFAT, 0.8.18) 2.0.1: la oficina común (so_nombres_largos = 1): guarda con el nombre que se le da; pide la base 0.8.18
    # (0.8.19) 2.0.2: (auditoría del 02/12, BAJOS) las funciones con sus topes
    # (0.8.23) 2.0.3: la oficina 2 (la biblioteca común, abre los .CTA y .DIF de Hispa-8086, la carpeta de cada usuario)
    # (0.8.31) 2.0.6: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('cuentas', '2.0.6', 'Cuentas 2: la hoja de cálculo de 32 bits (.HOJ, .XLSX, .ODS y .CSV; gráficos; exporta a PDF)',
     'base >= ' + VERSION_0818, [
        ('CUENTAS.BIN', r'\HISPA\CUENTAS.BIN'), ('CUENTAS/LEEME.TXT', r'\HISPA\CUENTAS\LEEME.TXT'),
        ('MENU/CUENTAS.MNU', r'\HISPA\MENU\CUENTAS.MNU'), ('MENU/CUENTAS.ICP', r'\HISPA\MENU\CUENTAS.ICP')]),
    # (OFICINA-2) la oficina 2 entera: Presentaciones 2, Publicaciones 2, Facturas 2, Datos 2 y el Lector de PDF 2
    # (castel/nucleo32/oficina/oficina2/paquete.sh PROGRAMA; tipo «oficina»): los de la Oficina 64 en 32 bits,
    # con la cara de Pluma 2 y Cuentas 2. Con cada uno instalado, el menú lo enseña en lugar del de Hispa-386
    # (0.8.24) presenta, publica y facturas 2.0.1: original= de la copia de recuperación, comprobado también en
    # Hispa-Pentium («/», ruta_original.c); datos 2.0.1: eso y los INTEGER y MONEY exactos, el menos de −0,01
    # (0.8.31) 2.0.4: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('presenta', '2.0.4', 'Presentaciones 2: diapositivas con temas, el pase a pantalla completa y el clasificador (.HPRE, .PPTX y .ODP; exporta a PDF)',
     'base >= ' + VERSION_0820, [
        ('PRESENTA.BIN', r'\HISPA\PRESENTA.BIN'), ('PRESENTA/LEEME.TXT', r'\HISPA\PRESENTA\LEEME.TXT'),
        ('MENU/PRESENTA.MNU', r'\HISPA\MENU\PRESENTA.MNU'), ('MENU/PRESENTA.ICP', r'\HISPA\MENU\PRESENTA.ICP')]),
    # (0.8.31) 2.0.4: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('publica', '2.0.4', 'Publicaciones 2: carteles, dípticos, trípticos y tarjetas con marcos enlazados y guías (.HPUB; exporta a PDF)',
     'base >= ' + VERSION_0820, [
        ('PUBLICA.BIN', r'\HISPA\PUBLICA.BIN'), ('PUBLICA/LEEME.TXT', r'\HISPA\PUBLICA\LEEME.TXT'),
        ('MENU/PUBLICA.MNU', r'\HISPA\MENU\PUBLICA.MNU'), ('MENU/PUBLICA.ICP', r'\HISPA\MENU\PUBLICA.ICP')]),
    # (0.8.31) 2.0.4: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('facturas', '2.0.4', 'Facturas 2: clientes, productos, series sin huecos, IVA, recargo e IRPF, rectificativas, la factura en PDF y el libro en CSV',
     'base >= ' + VERSION_0820, [
        ('FACTURAS.BIN', r'\HISPA\FACTURAS.BIN'), ('FACTURAS/LEEME.TXT', r'\HISPA\FACTURAS\LEEME.TXT'),
        ('MENU/FACTURAS.MNU', r'\HISPA\MENU\FACTURAS.MNU'), ('MENU/FACTURAS.ICP', r'\HISPA\MENU\FACTURAS.ICP')]),
    # (0.8.31) 2.0.4: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('datos', '2.0.4', 'Datos 2: la base de datos (tablas, formularios, consultas e informes en PDF; SQLite y CSV)',
     'base >= ' + VERSION_0820, [
        ('DATOS.BIN', r'\HISPA\DATOS.BIN'), ('DATOS/LEEME.TXT', r'\HISPA\DATOS\LEEME.TXT'),
        ('MENU/DATOS.MNU', r'\HISPA\MENU\DATOS.MNU'), ('MENU/DATOS.ICP', r'\HISPA\MENU\DATOS.ICP')]),
    # (0.8.31) 2.0.3: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('lector', '2.0.3', 'Lector de PDF 2: leer los PDF con zoom, miniaturas, índice, buscar y rellenar formularios',
     'base >= ' + VERSION_0820, [
        ('LECTOR.BIN', r'\HISPA\LECTOR.BIN'), ('LECTOR/LEEME.TXT', r'\HISPA\LECTOR\LEEME.TXT'),
        ('MENU/LECTOR.MNU', r'\HISPA\MENU\LECTOR.MNU'), ('MENU/LECTOR.ICP', r'\HISPA\MENU\LECTOR.ICP')]),
    # (ZIP) Comprimidos y las órdenes ZIP y UNZIP (castel/nucleo32/comprim/paquete.sh; tipo «herramientas»)
    # (0.8.17) 1.0.2: (auditoría del 02/12/2026) el nombre Unicode (7075h) de los ZIP, a su medida
    # (VFAT, 0.8.18) 1.0.3: lo que se saca, con su nombre largo (antes INFORM~1.TXT): pide la base 0.8.18
    ('comprim', '1.0.5', 'Comprimidos: los .ZIP como una carpeta (sacar, añadir y quitar, con contraseña) y las órdenes ZIP y UNZIP', 'base >= ' + VERSION_0818, [
        ('BIN/COMPRIM.BIN', r'\HISPA\COMPRIM.BIN'), ('BIN/ZIP.BIN', r'\HISPA\ZIP.BIN'), ('BIN/UNZIP.BIN', r'\HISPA\UNZIP.BIN'),
        ('COMPRIM.TXT', r'\HISPA\COMPRIM.TXT'), ('COMPRIM.MNU', r'\HISPA\MENU\COMPRIM.MNU'), ('COMPRIM.ICP', r'\HISPA\MENU\COMPRIM.ICP')]),
    # (GESTOR, 22/12/2026) Descargas, el gestor de descargas por dirección web
    # (castel/nucleo32/gestdesc/paquete.sh; tipo «internet»). (JUNTA-0831) Nace
    # con la 0.8.31 y pide su base y su red: el límite de velocidad necesita el
    # DESCARGA.BIN nuevo (lee NOMBRE.VEL), que va en «red»
    ('gestdesc', VERSION_0831, 'Descargas: el gestor de descargas por dirección web (cola, pausar y seguir, paquetes, límite de velocidad y huella SHA-256)',
     'base >= ' + VERSION_0831 + ', red >= ' + VERSION_0831, [
        ('BIN/GESTDESC.BIN', r'\HISPA\GESTDESC.BIN'), ('GESTDESC.TXT', r'\HISPA\GESTDESC.TXT'),
        ('GESTDESC.MNU', r'\HISPA\MENU\GESTDESC.MNU'), ('GESTDESC.ICP', r'\HISPA\MENU\GESTDESC.ICP')]),
    # (MIRADOR) el Mirador, el visor de imágenes (castel/nucleo32/mirador/paquete.sh; tipo «multimedia»)
    # (AGENDA) la Agenda (castel/nucleo32/agenda/paquete.sh; tipo «oficina»)
    # (0.8.8) pide la base 0.8.8: el escritorio lanza su vigilante (AGENDA
    # /VIGILAR) al entrar cada usuario y dice la próxima cita en el reloj
    # (0.8.17, 02/12/2026) cambia de verdad frente al publicado (la biblioteca de los programas: la casilla de contraseña, la pantalla) y sube: agenda 1.0.1
    # (0.8.20) 1.0.2: las letras suavizadas de LETRAS.HLS, que deja ver el núcleo de solo lectura (LETRAS-ANILLO3: la llamada 264), sin su copia dentro (pide la base 0.8.20)
    # (0.8.25) 1.0.3: la selección de texto de los campos (controles.cas)
    ('agenda', '1.0.3', 'Agenda: citas, tareas y cumpleaños con avisos (aunque esté cerrada), festivos de España y de cada comunidad, repeticiones e importar y exportar .ICS',
     'base >= ' + VERSION_0820, [
        ('AGENDA.BIN', r'\HISPA\AGENDA.BIN'), ('AGENDA/LEEME.TXT', r'\HISPA\AGENDA\LEEME.TXT'),
        ('MENU/AGENDA.MNU', r'\HISPA\MENU\AGENDA.MNU'), ('MENU/AGENDA.ICP', r'\HISPA\MENU\AGENDA.ICP')]),
    # (0.8.17, 02/12/2026) cambia de verdad frente al publicado (la biblioteca de los programas: la casilla de contraseña, la pantalla) y sube: mirador 1.0.2
    # (0.8.18, seg-stb-image) stb_image 2.30 (GHSL-2023-145, 147, 149 y 150; layers * stride): mirador 1.0.3
    # (0.8.31) 1.0.6: (ABRIR-URL) el cuadro de Abrir acepta una dirección http(s) (con el motor de las descargas, red 0.8.31; sin él, lo dice)
    ('mirador', '1.0.6', 'El Mirador: ver imágenes (BMP, PNG, JPG, GIF animados, ICO...), girar, diapositivas, pantalla completa y fondo de escritorio', 'base >= 0.8.6', [
        ('BIN/MIRADOR.BIN', r'\HISPA\MIRADOR.BIN'), ('MIRADOR.TXT', r'\HISPA\MIRADOR.TXT'),
        ('MIRADOR.MNU', r'\HISPA\MENU\MIRADOR.MNU'), ('MIRADOR.ICP', r'\HISPA\MENU\MIRADOR.ICP')]),
    # (REPRODUCTOR) el Reproductor de música (castel/nucleo32/reproductor/paquete.sh; tipo «multimedia»)
    # (0.8.15) 1.1: (CD-MÚSICA) REPRODUCE /CD (espera un CD de música, \CDMUSICA.LOG y lo toca)
    # (0.8.17) 1.1.1: (auditoría del 02/12/2026) el largo del «vendor» de los OGG Vorbis
    # (COPIAR-CD, 0.8.18) 1.2: «Copiar el CD» (MP3 con LAME o shine, FLAC, OGG y WAV; CD-Text y gnudb;
    # Música\Artista\Disco\NN - Título.ext con nombres largos)
    # (0.8.19) 1.2.1: (auditoría del 02/12) un MP3 sin tramas no se toma por uno y el bucle de un WAV siempre avanza
    ('reproduc', '1.2.3', 'El Reproductor: música (MP3, OGG, FLAC, WAV, MOD, XM, S3M, IT) y CD de música, con lista, ecualizador de 10 bandas y visualización',
     'base >= ' + VERSION_087 + ', sonido >= 1.0', [
        ('BIN/REPRODUC.BIN', r'\HISPA\REPRODUC.BIN'), ('REPRODUC.TXT', r'\HISPA\REPRODUC.TXT'),
        ('REPRODUC.MNU', r'\HISPA\MENU\REPRODUC.MNU'), ('REPRODUC.ICP', r'\HISPA\MENU\REPRODUC.ICP')]),
    # (JUEGOS2) los juegos (castel/nucleo32/juegos/paquete.sh; tipo «juegos»)
    # (0.8.17, 02/12/2026) cambia de verdad frente al publicado (la biblioteca de los programas: la casilla de contraseña, la pantalla) y sube: juegos 1.0.1
    ('juegos', '1.0.2', 'Los juegos: Hispa-Pinball (La Feria), Bloques, Rompemuros, Culebra, Campo de minas, Solitario, Tragabolas y Almacén', 'base >= 0.8.4',
     [(o + '/' + j + '.' + e if o else j + '.' + e, '\\HISPA\\' + d + '\\' + j + '.' + e)
      for j in ('BLOQUES', 'ROMPEMUR', 'PINBALL', 'CULEBRA', 'MINAS', 'SOLITARI', 'TRAGABOL', 'ALMACEN')
      for o, d, e in (('BIN', 'JUEGOS', 'BIN'), ('', 'MENU', 'MNU'), ('', 'MENU', 'ICP'))]
     + [('JUEGOS.TXT', r'\HISPA\JUEGOS\LEEME.TXT')]),
    # (CONSOLAS) Hispa-Nes, Hispa-System e Hispa-Spectrum (castel/nucleo32/consolas/paquete.sh; tipo
    # «juegos»): los emuladores, en C, con sus cartuchos nuestros en \HISPA\JUEGOS\NES y SMS y los
    # programas de prueba del Spectrum en \HISPA\JUEGOS\ZX. NINGUNA ROM del Spectrum (las pone el usuario).
    # Los mandos, por la 250, 5 (base 0.8.15; sin ella, solo el teclado). (CONSOLAS-RÁPIDAS) 1.1: el
    # contador de cuadros (F9), la pantalla completa estirada y la medida al registro (250/9 y 250/10:
    # con una base de antes, sin el tiempo de componer ni el registro)
    # (0.8.19) 1.2: (auditoría del 02/12) la cinta del Spectrum, TZX y SMS sin leer de más, los prefijos DD/FD del Z80
    # (0.8.31) 1.2.2: (CONSOLAS-RITMO) manda el reloj y el sonido se ajusta solo (ritmo.c); F9 y /FPS dicen el ritmo
    ('consolas', '1.2.2', 'Las consolas: Hispa-Nes, Hispa-System e Hispa-Spectrum (con Cometas, Buzo y las pruebas, nuestros; sin ROM), con los mandos USB y Bluetooth',
     'base >= 0.8.4',
     [(o + '/' + j + '.' + e if o else j + '.' + e, '\\HISPA\\' + d + '\\' + j + '.' + e)
      for j in ('HISPANES', 'HISPASMS', 'HISPAZX')
      for o, d, e in (('BIN', 'JUEGOS', 'BIN'), ('', 'MENU', 'MNU'), ('', 'MENU', 'ICP'))]
     + [('BIN/NES/' + r, '\\HISPA\\JUEGOS\\NES\\' + r) for r in ('HISPA1.NES', 'MANDOS.NES')]
     + [('BIN/SMS/' + r, '\\HISPA\\JUEGOS\\SMS\\' + r) for r in ('BUZO.SMS', 'MANDOS.SMS')]
     + [('BIN/ZX/' + r, '\\HISPA\\JUEGOS\\ZX\\' + r) for r in ('PRUEBA48.Z80', 'PRUEB128.Z80')]
     + [('CONSOLAS.TXT', r'\HISPA\JUEGOS\CONSOLAS.TXT')]),
    # (CORREO) Correo, el cliente de correo (castel/nucleo32/correo/paquete.sh; tipo «internet»). El
    # secreto de \HISPA\CORREO y el STARTTLS llegan con el base y el tls de la 0.8.7
    # (PARPADEO) 1.0.1: sin parpadeo (el lienzo propio, un vuelco; nada por el ratón que solo pasa); comprim y mirador 1.0.1, tampoco repintan por él
    # (CORREO) 1.0.2: dos clics (o Intro) en la lista, el mensaje a toda la ventana, con sus botones; Esc vuelve
    # (PUNTEROS, 0.8.9) 1.0.3: pide su puntero (la mano en los enlaces, la «I» al escribir; la llamada 177)
    # (0.8.15) 1.0.4: (AUDITORÍA P6) con usuarios, en X:\USUARIOS\<c>\AJUSTES\CORREO (su dueño Y
    # Correo); pide la base 0.8.15 (la que muda el CORREO de antes)
    # (CLAVES, 0.8.17) 1.0.5: «Mostrar» en la contraseña de la cuenta y el aviso de Bloq Mayús
    # (VFAT, 0.8.18) 1.0.6: los adjuntos, con su nombre largo (antes en 8+3): pide la base 0.8.18
    # (0.8.19) 1.0.7: (auditoría del 02/12) «factura.exe.» también es un programa
    # (0.8.31) 1.0.10: (N-1 de Claude 1) el adjunto va a Escudo con la ruta entre comillas (los espacios), y si Escudo no lo
    # ha revisado (ni 0 ni 1) se pregunta, como sin Escudo
    ('correo', '1.0.10', 'Correo: el cliente de correo (IMAP, POP3 y SMTP, siempre cifrado; HTML sin scripts, adjuntos por Escudo, sin conexión)',
     'base >= ' + VERSION_0818 + ', red >= 0.8.1, tls >= ' + VERSION_087, [
        ('CORREO.BIN', r'\HISPA\CORREO.BIN'), ('CORREO.TXT', r'\HISPA\CORREO.TXT'),
        ('CORREO.MNU', r'\HISPA\MENU\CORREO.MNU'), ('CORREO.ICP', r'\HISPA\MENU\CORREO.ICP')]),
    # (COMPAT) el Asistente de compatibilidad (castel/nucleo32/compat/paquete.sh; tipo «herramientas»): qué le
    # falta a un programa de Windows, el informe (con permiso), el aviso al cambiar win32 y los componentes
    # de Microsoft (la lista REDIST.LST: se bajan de Microsoft, no van aquí)
    # (0.8.17) 1.0.1: (auditoría del 02/12/2026) el instalador de las DLL, leído una vez y con la suma mirada otra vez, desde una carpeta del sistema
    # (0.8.18) 1.0.2: (auditoría del 02/12/2026) las DLL a \WIN32 desde una carpeta del sistema, con la suma mirada otra vez
    # (0.8.19) 1.0.3: la carpeta del usuario con su motivo (y una temporal si no se escribe), desde otras unidades, comillas (pide la base 0.8.19)
    # (0.8.23) 1.0.4: la biblioteca común de la oficina, al día (la oficina 2)
    # (INSTALA, 11/12/2026) 1.1.0: el asistente 1.1 (MSIMG32, SHFOLDER y RichEdit, con su para qué), con win32 1.6
    # (0.8.25) 1.1.1: la carpeta de trabajo (la llamada 200, 7)
    ('compat', '1.1.3', 'Asistente de compatibilidad: qué le falta a un programa de Windows, explicado; avisa cuando ya está y pone los componentes de Microsoft',
     'base >= ' + VERSION_0819 + ', win32 >= 1.0', [
        ('BIN/COMPAT.BIN', r'\HISPA\COMPAT.BIN'), ('COMPAT/REDIST.LST', r'\HISPA\COMPAT\REDIST.LST'),
        ('COMPAT/COMPAT.INI', r'\HISPA\COMPAT\COMPAT.INI'), ('COMPAT/LEEME.TXT', r'\HISPA\COMPAT\LEEME.TXT'),
        ('COMPAT.MNU', r'\HISPA\MENU\COMPAT.MNU'), ('COMPAT.ICP', r'\HISPA\MENU\COMPAT.ICP')]),
]

# (0.8.6) los que el catálogo marca del sistema («sistema=nombre»): los que
# van con él (SISTEMA) y Escudo, el antivirus (no sus firmas: las trae
# Escudo con «Actualizar las firmas»). No: los opcionales (navega, pdf,
# comprim, mirador, clicgest...)
DEL_SISTEMA = [n for n, *_ in SISTEMA] + ['escudo']


def opcionales(salida, carpetas, nombres=None):
    """Los paquetes de OPCIONALES (o los de «nombres») en SALIDA: da cuántos."""
    os.makedirs(salida, exist_ok=True)
    n = 0
    for nombre, version, descripcion, necesita, archivos in OPCIONALES:
        if nombres and nombre not in nombres:
            continue
        # (ESCUDO) los que no tienen ninguno de sus archivos en esas carpetas, no
        # se hacen (cada paquete.sh deja solo lo suyo); a medias, es un error
        if not nombres and not any(os.path.isfile(os.path.join(c, o)) for o, _ in archivos for c in carpetas):
            continue
        lista = [(d, open(busca(o, carpetas), 'rb').read()) for o, d in archivos]
        haz_paquete(os.path.join(salida, nombre.upper() + '.HPQ'), nombre, version, descripcion, necesita, '', lista,
                    tipo_de(nombre))
        n += 1
    return n


def linea_catalogo(ruta):
    """La línea del catálogo de un paquete (como la escribe «catalogo»)."""
    carpeta = os.path.dirname(os.path.abspath(ruta))
    tmp = os.path.join(carpeta, '.linea')
    os.makedirs(tmp, exist_ok=True)
    try:
        d = os.path.join(tmp, os.path.basename(ruta))
        if os.path.exists(d):
            os.remove(d)
        os.link(ruta, d)
        catalogo(tmp)
        with open(os.path.join(tmp, 'CATALOGO.TXT'), 'rb') as f:
            # (y la de su tipo: PROGRAMAS)
            return b'\r\n'.join(x for x in f.read().split(b'\r\n')[1:3] if x)
    finally:
        for x in os.listdir(tmp):
            os.remove(os.path.join(tmp, x))
        os.rmdir(tmp)


def sistema(salida, carpetas):
    """Los paquetes del sistema en SALIDA (con CATALOGO.TXT) y sus registros
    en SALIDA/PQI (con el CARPETAS.TXT que manda cada uno a \\HISPA\\PAQUETES)."""
    os.makedirs(os.path.join(salida, 'PQI'), exist_ok=True)
    mapa = []
    for nombre, version, descripcion, necesita, archivos in SISTEMA:
        lista = [(d, open(busca(o, carpetas), 'rb').read()) for o, d in archivos]
        N = nombre.upper()
        c = haz_paquete(os.path.join(salida, N + '.HPQ'), nombre, version, descripcion, necesita, '', lista,
                        tipo_de(nombre))
        with open(os.path.join(salida, 'PQI', N + '.PQI'), 'wb') as f:
            f.write(c)
        mapa.append('%s.PQI=HISPA\\PAQUETES' % N)
    with open(os.path.join(salida, 'PQI', 'CARPETAS.TXT'), 'wb') as f:
        f.write(''.join(x + '\r\n' for x in mapa).encode())
    return catalogo(salida)


# -------------------------------------------------------------- la firma
def _ed():
    try:
        from cryptography.hazmat.primitives.asymmetric import ed25519
        from cryptography.hazmat.primitives import serialization
    except ImportError:
        falla('para firmar hace falta el módulo «cryptography» de Python (apt install python3-cryptography)')
    return ed25519, serialization


def lee_privada(ruta):
    ed25519, _ = _ed()
    t = open(ruta).read().strip()
    if not re.match(r'^[0-9a-f]{64}$', t):
        falla('%s no es una clave privada de hpq.py (64 cifras hexadecimales)' % ruta)
    return ed25519.Ed25519PrivateKey.from_private_bytes(bytes.fromhex(t))


def publica_de(priv):
    _, serialization = _ed()
    return priv.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)


def haz_clave(ruta):
    ed25519, serialization = _ed()
    if os.path.exists(ruta):
        falla('%s ya existe: no se pisa una clave' % ruta)
    k = ed25519.Ed25519PrivateKey.generate()
    semilla = k.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
    fd = os.open(ruta, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, 'w') as f:
        f.write(semilla.hex() + '\n')
    return publica_de(k)


def modulo_clave(pub):
    filas = ',\n'.join('        ' + ', '.join('0x%02X' % x for x in pub[i:i + 16]) for i in (0, 16))
    return ('; =============================================================================\n'
            ';  clave.cas - la clave pública con la que PAQUETES comprueba la firma de los\n'
            ';  catálogos (CATALOGO.FIR: Ed25519). La hace «tools/hpq.py publica\n'
            ';  PRIVADA clave.cas»; la privada no está en el repositorio.\n'
            ';  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.\n'
            '; =============================================================================\n'
            'módulo Clave\n\n'
            '    público constante HUELLA = "%s"\n\n'
            '    público variable pública: arreglo [32] de byte = (\n%s)\n\n'
            'fin Clave.\n') % (pub.hex()[:16], filas)


def pon_serie(carpeta, serie=None):
    """(USUARIOS) «serie=N» en CATALOGO.TXT, detrás de la primera línea: N, la
    que se diga o la de antes más uno (y, como poco, los segundos desde 1970:
    sube aunque «catalogo» haya rehecho el archivo sin ella). Da N."""
    ruta = os.path.join(carpeta, 'CATALOGO.TXT')
    filas = open(ruta, 'rb').read().split(b'\r\n')
    vieja = 0
    for x in filas:
        if x.startswith(b'serie='):
            try:
                vieja = int(x[6:].decode())
            except ValueError:
                pass
    filas = [x for x in filas if not x.startswith(b'serie=')]
    if serie is None:
        serie = max(vieja + 1, int(time.time()))
    if serie < 1 or serie > 0xFFFFFFFF:
        falla('la serie %d no vale (de 1 a 4294967295)' % serie)
    filas.insert(1, b'serie=%d' % serie)
    with open(ruta, 'wb') as f:
        f.write(b'\r\n'.join(filas))
    return serie


def firma(carpeta, privada, serie=None):
    k = lee_privada(privada)
    pon_serie(carpeta, serie)
    datos = open(os.path.join(carpeta, 'CATALOGO.TXT'), 'rb').read()
    f = k.sign(datos)
    with open(os.path.join(carpeta, 'CATALOGO.FIR'), 'wb') as s:
        s.write(b'ed25519 ' + f.hex().encode() + b'\r\n')


def comprueba_firma(carpeta, publica, texto='CATALOGO.TXT', firma_='CATALOGO.FIR'):
    ed25519, _ = _ed()
    if os.path.isfile(publica):
        t = open(publica, encoding='utf-8').read()
        b = re.findall(r'0x([0-9A-Fa-f]{2})', t.split('pública')[-1])[:32]
        pub = bytes(int(x, 16) for x in b)
    else:
        pub = bytes.fromhex(publica)
    datos = open(os.path.join(carpeta, texto), 'rb').read()
    l = open(os.path.join(carpeta, firma_), 'rb').read().split()
    try:
        ed25519.Ed25519PublicKey.from_public_bytes(pub).verify(bytes.fromhex(l[1].decode()), datos)
        return True
    except Exception:
        return False


# ------------------------------------------- (AJENOS) lo de otros fabricantes
# El catálogo de lo que NO es de Hispa-Pentium (castel/nucleo32/ajenos/AJENOS.TXT:
# su cabecera dice el formato), que lee AJENOS.BIN (nucleo32/uajenos.cas). Aquí:
#   hpq.py ajenos FUENTE.TXT SALIDA.TXT [--suma ajesuma.cas | --escribe-suma ajesuma.cas]
#       lo comprueba (las mismas reglas que AJENOS.BIN) y lo deja en SALIDA en la
#       página 437 con CR LF; con --suma, falla si su SHA-256 no es la de
#       ajesuma.cas (la que AJENOS.BIN da por buena sin firma: lo que va en las
#       imágenes); con --escribe-suma, la pone (al cambiar el catálogo)
#   hpq.py ajenos-firma SALIDA.TXT PRIVADA     (AJENOS.FIR al lado: Ed25519)
#   hpq.py ajenos-comprueba SALIDA.TXT PUBLICA (la firma)
#   hpq.py ajenos-prohibidos FUENTE.TXT        (para sinajenos.sh: «nombre octetos
#       sha256» de cada archivo de lo ajeno que se baja; nada de eso puede ir en
#       una imagen ni en un paquete)
AJ_MAGIA = 'HISPA-AJENOS 1'
AJ_TOPE = 65536                 # lo más que lee AJENOS.BIN
AJ_MAX_ENTRADAS = 32
AJ_MAX_ARCHIVOS = 4
AJ_TOPE_ARCHIVO = 4 * 1024 * 1024
AJ_TOPE_LICENCIA = 64000
AJ_ID = re.compile(r'^[a-z0-9-]{1,31}$')
AJ_NOMBRE = re.compile(r'^[A-Za-z0-9_][A-Za-z0-9._-]{0,38}$')
AJ_SHA = re.compile(r'^[0-9a-f]{64}$')
AJ_URL = re.compile(r'^https://[A-Za-z0-9.-]+(/[!-~]*)?$')
AJ_EQUIPO = re.compile(r'^(pci:[0-9a-f]{4}:[0-9a-f]{4}|usb:[0-9a-f]{4}:[0-9a-f]{4}|acpi:[A-Z0-9]{4,8})$')
AJ_TIPOS = ('firmware', 'controlador', 'programa', 'fuentes')
AJ_RESERVADOS = ('CON', 'PRN', 'AUX', 'NUL', 'COM1', 'COM2', 'COM3', 'COM4', 'LPT1', 'LPT2', 'LPT3', 'CLOCK$')
AJ_NUESTROS = ('hispados.es', 'clicgest.es')     # lo no libre NUNCA se baja de aquí


def aj_nombre_vale(n):
    return bool(AJ_NOMBRE.match(n)) and '..' not in n and n.split('.')[0].upper() not in AJ_RESERVADOS


def aj_url_vale(u, libre):
    if len(u) > 200 or not AJ_URL.match(u):
        return False
    host = u[8:].split('/', 1)[0].lower()
    if not libre and any(host == x or host.endswith('.' + x) for x in AJ_NUESTROS):
        return False
    return True


def ajenos_lee(texto):
    """Comprueba el catálogo (texto: str) y da (serie, [entradas]). Cada
    entrada, un dict. Falla (falla()) con lo primero que no vale: aquí se es
    más estricto que AJENOS.BIN (que salta la entrada mala y sigue)."""
    lineas = texto.replace('\r\n', '\n').split('\n')
    if not lineas or lineas[0] != AJ_MAGIA:
        falla('el catálogo de lo ajeno no empieza por «%s»' % AJ_MAGIA)
    serie, entradas, e = 0, [], None
    for k, l in enumerate(lineas[1:], 2):
        if len(l) > 400:
            falla('línea %d: más de 400 letras' % k)
        if not l.strip() or l.startswith(';'):
            continue
        if l.startswith('['):
            if not l.endswith(']') or not AJ_ID.match(l[1:-1]):
                falla('línea %d: «%s» no es un id de entrada ([a-z0-9-], hasta 31)' % (k, l))
            if any(x['id'] == l[1:-1] for x in entradas):
                falla('línea %d: «%s» repetida' % (k, l))
            e = {'id': l[1:-1], 'archivo': [], 'fuente': [], 'equipo': []}
            entradas.append(e)
            if len(entradas) > AJ_MAX_ENTRADAS:
                falla('más de %d entradas' % AJ_MAX_ENTRADAS)
            continue
        c, sep, v = l.partition('=')
        if not sep:
            falla('línea %d: sin «=»' % k)
        if e is None:
            if c == 'serie':
                if not v.isdigit() or not 0 < int(v) < 1 << 32:
                    falla('línea %d: la serie no vale' % k)
                serie = int(v)
            continue
        if c in ('archivo', 'fuente'):
            e[c].append(v)
        elif c == 'equipo':
            e['equipo'] += v.split()
        else:
            e[c] = v
    for e in entradas:
        q = 'la entrada [%s]' % e['id']
        for c, tope in (('nombre', 60), ('para', 100), ('version', 60), ('licencia', 60), ('incluido', 160)):
            if len(e.get(c, '')) > tope:
                falla('%s: «%s» pasa de %d letras' % (q, c, tope))
        for c in ('nombre', 'tipo', 'libre', 'para', 'version', 'licencia', 'licencia_url', 'licencia_tam', 'licencia_sha256'):
            if not e.get(c):
                falla('%s: falta «%s»' % (q, c))
        if e['tipo'] not in AJ_TIPOS:
            falla('%s: el tipo «%s» no es de %s' % (q, e['tipo'], ', '.join(AJ_TIPOS)))
        if e['libre'] not in ('si', 'no'):
            falla('%s: libre= «si» o «no»' % q)
        libre = e['libre'] == 'si'
        if not aj_url_vale(e['licencia_url'], libre):
            falla('%s: la dirección de la licencia no vale (https://, sin espacios, hasta 200; lo no libre, nunca de nuestros servidores)' % q)
        if not e['licencia_tam'].isdigit() or not 0 < int(e['licencia_tam']) <= AJ_TOPE_LICENCIA:
            falla('%s: licencia_tam no vale (hasta %d)' % (q, AJ_TOPE_LICENCIA))
        if not AJ_SHA.match(e['licencia_sha256']):
            falla('%s: licencia_sha256 no vale' % q)
        for x in e['equipo']:
            if not AJ_EQUIPO.match(x):
                falla('%s: «%s» no es un id de aparato (pci:vvvv:dddd, usb:vvvv:pppp, acpi:HID)' % (q, x))
        if len(e['equipo']) > 16:
            falla('%s: más de 16 aparatos' % q)
        if e['tipo'] == 'fuentes':
            if e['archivo'] or not e['fuente'] or len(e['fuente']) > AJ_MAX_ARCHIVOS:
                falla('%s: las fuentes llevan de 1 a %d «fuente=» y ningún «archivo=»' % (q, AJ_MAX_ARCHIVOS))
            for f in e['fuente']:
                t = f.split()
                if len(t) != 3 or not aj_url_vale(t[0], True) or not t[1].isdigit() or not AJ_SHA.match(t[2]):
                    falla('%s: «fuente=%s» no vale (URL OCTETOS SHA-256)' % (q, f))
            continue
        if not e['archivo'] or len(e['archivo']) > AJ_MAX_ARCHIVOS:
            falla('%s: de 1 a %d «archivo=»' % (q, AJ_MAX_ARCHIVOS))
        if e.get('destino') != 'FIRMWARE':
            falla('%s: destino=FIRMWARE (el único que hay)' % q)
        if e.get('marcar', 'no') not in ('equipo', 'aviso', 'no'):
            falla('%s: marcar= equipo, aviso o no' % q)
        if not aj_nombre_vale(e.get('licencia_archivo', '')):
            falla('%s: licencia_archivo no vale' % q)
        nombres = [e['licencia_archivo'].upper()]
        for a in e['archivo']:
            t = a.split()
            if len(t) not in (4, 5) or not aj_nombre_vale(t[0]) or not t[1].isdigit() or not AJ_SHA.match(t[2]) \
                    or not aj_url_vale(t[3], libre) or (len(t) == 5 and not aj_nombre_vale(t[4])):
                falla('%s: «archivo=%s» no vale (NOMBRE OCTETOS SHA-256 URL [CORTO])' % (q, a))
            if not 0 < int(t[1]) <= AJ_TOPE_ARCHIVO:
                falla('%s: %s pasa del tope (%d octetos)' % (q, t[0], AJ_TOPE_ARCHIVO))
            if t[0].upper() in nombres:
                falla('%s: %s repetido' % (q, t[0]))
            nombres.append(t[0].upper())
    return serie, entradas


def ajenos(fuente, salida, suma_cas=None, escribe=False):
    texto = open(fuente, encoding='utf-8').read()
    serie, entradas = ajenos_lee(texto)
    datos = '\r\n'.join(texto.replace('\r\n', '\n').split('\n')).encode('cp437')
    if len(datos) > AJ_TOPE:
        falla('el catálogo de lo ajeno pasa de %d octetos' % AJ_TOPE)
    with open(salida, 'wb') as f:
        f.write(datos)
    h = sha(datos)
    if suma_cas and escribe:
        with open(suma_cas, 'w', encoding='utf-8') as f:
            f.write('; =============================================================================\n'
                    ';  ajesuma.cas - (AJENOS) la SHA-256 y la serie del catálogo de lo ajeno\n'
                    ';  (AJENOS.TXT, en la página 437 con CR LF) que va con este AJENOS.BIN: ese\n'
                    ';  se da por bueno sin firma. La hace «tools/hpq.py ajenos FUENTE SALIDA\n'
                    ';  --escribe-suma ajesuma.cas»; las imágenes fallan si no cuadra (--suma).\n'
                    ';  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.\n'
                    '; =============================================================================\n'
                    'módulo Ajesuma\n\n'
                    '    público constante SUMA = "%s"\n'
                    '    público constante SERIE = %d\n\n'
                    'fin Ajesuma.\n' % (h, serie))
    elif suma_cas:
        t = open(suma_cas, encoding='utf-8').read()
        m = re.search(r'SUMA = "([0-9a-f]{64})"', t)
        s = re.search(r'SERIE = ([0-9]+)', t)
        if not m or m.group(1) != h or not s or int(s.group(1)) != serie:
            falla('el catálogo de lo ajeno (%s) ha cambiado y %s no: hágalo con «tools/hpq.py ajenos %s SALIDA '
                  '--escribe-suma %s» (y suba la serie si ya se ha publicado)' % (fuente, suma_cas, fuente, suma_cas))
    return serie, entradas, h


def ajenos_firma(salida, privada):
    k = lee_privada(privada)
    datos = open(salida, 'rb').read()
    ajenos_lee(datos.decode('cp437'))
    with open(os.path.join(os.path.dirname(salida) or '.', 'AJENOS.FIR'), 'wb') as s:
        s.write(b'ed25519 ' + k.sign(datos).hex().encode() + b'\r\n')


def principal(a):
    if len(a) < 2:
        print(__doc__ if __doc__ else 'uso: hpq.py crea|catalogo|mira|registro|sistema ...')
        sys.stderr.write('uso: hpq.py crea|catalogo|mira|registro|sistema ... (mire la cabecera de tools/hpq.py)\n')
        return 2
    orden = a[1]
    if orden == 'crea':
        salida = a[2]
        op = {'--nombre': None, '--version': None, '--descripcion': '', '--necesita': '', '--choca': '', '--tipo': ''}
        archivos = []
        i = 3
        while i < len(a):
            if a[i] in op:
                op[a[i]] = a[i + 1]
                i += 2
                continue
            o, sep, d = a[i].partition('=')
            if not sep:
                falla('«%s»: los archivos se dicen así: ORIGEN=\\DESTINO' % a[i])
            archivos.append((d, open(o, 'rb').read()))
            i += 1
        if not op['--nombre'] or not op['--version']:
            falla('faltan --nombre y --version')
        haz_paquete(salida, op['--nombre'], op['--version'], op['--descripcion'], op['--necesita'], op['--choca'], archivos,
                    op['--tipo'])
        print('hpq: %s (%s %s, %d archivos, %d octetos)' % (salida, op['--nombre'], op['--version'], len(archivos), os.path.getsize(salida)))
        return 0
    if orden == 'catalogo':
        if len(a) > 4 and a[3] == '--clave':
            # Antes de reescribir CATALOGO.TXT: que se pueda firmar (módulo y
            # clave). Si no, un catálogo publicado se quedaba con la firma MALA
            # (22/11/2026: el cron de Escudo con el Python de cvdupdate).
            lee_privada(a[4])
        n = catalogo(a[2])
        print('hpq: %s con %d paquetes' % (os.path.join(a[2], 'CATALOGO.TXT'), n))
        if len(a) > 4 and a[3] == '--clave':
            firma(a[2], a[4], int(a[6]) if len(a) > 6 and a[5] == '--serie' else None)
            print('hpq: %s, firmado' % os.path.join(a[2], 'CATALOGO.FIR'))
        return 0
    if orden == 'clave':
        pub = haz_clave(a[2])
        print('hpq: clave privada en %s (no la enseñe ni la suba); la pública: %s' % (a[2], pub.hex()))
        return 0
    if orden == 'publica':
        pub = publica_de(lee_privada(a[2]))
        if len(a) > 3:
            with open(a[3], 'w', encoding='utf-8') as f:
                f.write(modulo_clave(pub))
        print(pub.hex())
        return 0
    if orden == 'firma':
        firma(a[2], a[3], int(a[5]) if len(a) > 5 and a[4] == '--serie' else None)
        print('hpq: %s, firmado' % os.path.join(a[2], 'CATALOGO.FIR'))
        return 0
    if orden == 'comprueba':
        bien = comprueba_firma(a[2], a[3])
        print('hpq: la firma de %s es %s' % (os.path.join(a[2], 'CATALOGO.TXT'), 'buena' if bien else 'MALA'))
        return 0 if bien else 1
    if orden == 'ajenos':
        suma = escribe = None
        if len(a) > 5 and a[4] in ('--suma', '--escribe-suma'):
            suma, escribe = a[5], a[4] == '--escribe-suma'
        serie, entradas, h = ajenos(a[2], a[3], suma, escribe)
        print('hpq: %s: lo ajeno, serie %d, %d entradas, SHA-256 %s' % (a[3], serie, len(entradas), h))
        return 0
    if orden == 'ajenos-firma':
        ajenos_firma(a[2], a[3])
        print('hpq: %s, firmado' % os.path.join(os.path.dirname(a[2]) or '.', 'AJENOS.FIR'))
        return 0
    if orden == 'ajenos-comprueba':
        bien = comprueba_firma(os.path.dirname(a[2]) or '.', a[3], os.path.basename(a[2]), 'AJENOS.FIR')
        print('hpq: la firma de %s es %s' % (a[2], 'buena' if bien else 'MALA'))
        return 0 if bien else 1
    if orden == 'ajenos-prohibidos':
        _, entradas = ajenos_lee(open(a[2], encoding='utf-8').read())
        for e in entradas:
            for x in e['archivo']:
                t = x.split()
                print('%s %s %s' % (t[0], t[1], t[2]))
                if len(t) == 5:
                    print('%s %s %s' % (t[4], t[1], t[2]))
        return 0
    if orden == 'mira':
        return mira(a[2])
    if orden == 'registro':
        _, _, largo, datos = lee_paquete(a[2])
        with open(a[3], 'wb') as f:
            f.write(datos[:largo])
        return 0
    if orden == 'opcionales':
        # (PDF) «opcionales SALIDA CARPETA nombre...»: solo esos paquetes
        cs = [x for x in a[3:] if os.path.isdir(x)]
        ns = [x for x in a[3:] if not os.path.isdir(x)]
        n = opcionales(a[2], cs, ns or None)
        print('hpq: %d paquetes opcionales en %s' % (n, a[2]))
        return 0
    if orden == 'linea':
        sys.stdout.buffer.write(linea_catalogo(a[2]) + b'\r\n')
        return 0
    if orden == 'grupos':
        if len(a) > 2:
            hay = set()
            for n in sorted(os.listdir(a[2])):
                if n.upper().endswith('.HPQ'):
                    hay.add(lee_paquete(os.path.join(a[2], n))[0]['nombre'])
        else:
            hay = {n for _, _, _, l in GRUPOS for n in l}
        for x in lineas_grupos(hay):
            print(x)
        return 0
    if orden == 'tipos':
        for c, n in TIPOS:
            print('%-13s %s' % (c, n))
        return 0
    if orden == 'sistema':
        n = sistema(a[2], a[3:])
        print('hpq: %d paquetes del sistema en %s (con CATALOGO.TXT y sus registros en PQI)' % (n, a[2]))
        return 0
    falla('no sé qué es «%s»: crea, catalogo, mira, registro, sistema, opcionales, linea, clave, publica, firma o comprueba' % orden)


if __name__ == '__main__':
    sys.exit(principal(sys.argv))
