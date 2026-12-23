#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/sistema.sh: lo que llevan la memoria USB (usb.sh) y el CD
# (cd.sh), hecho una vez para los dos. Se lee con «. sistema.sh» con $AQUI
# (la carpeta nucleo32), $W (una carpeta de trabajo con f/ e i/ ya hechas)
# y $MEDIO («usb» o «cd»). Deja:
#   $W/f     el núcleo (SEMILLA.BIN y sus copias ESCRIT*.BIN que piden el modo
#            gráfico), los programas (con (PANEL) PANEL.BIN, el Panel de
#            control, y HORARED.BIN, la hora por Internet), ACPI.BIN, TLS.BIN, SSH.BIN, SSHD.BIN,
#            WG.BIN, TAILSCAL.BIN, (SMB) SMB.BIN y UNIRED.BIN (las unidades de red), (WIFI) WIFI.BIN con el microcódigo de las
#            Broadcom, SONIDO.BIN (y los sonidos del sistema: INICIO.WAV,
#            APAGAR.WAV, AVISO.WAV y ERROR.WAV) y LEEME.TXT
#   $W/i     lo que solo vale para instalar: los textos del sistema instalado,
#            BOOT.IMG, CORE.IMG, CARPETAS.TXT y los registros de los paquetes
#            (PAQUETES/*.PQI)
#   $W/of    la oficina (HVPRUN.BIN, los .HVP y los .DAT)
#   $W/w32   [WIN32] lo de los programas de Windows: WIN32/ (las DLL) y
#            HISPA32/ (los ejemplos); WIN32.BIN,
#            en $W/f
#   $W/paq   los paquetes del sistema (.HPQ) y su CATALOGO.TXT
#   $MODULOS los «module» de GRUB de las entradas de siempre (la unidad M:)
#   $INSTALA los de la entrada de instalar
python3 -I $AQUI/../ccastel.py $AQUI/semilla.cas -o $W/semilla.asm > /dev/null
nasm -f bin $W/semilla.asm -o $W/f/SEMILLA.BIN
# («sistema=usb») el sello de la compilación, en la marca del núcleo
python3 -I $AQUI/sello_nucleo.py $W/f/SEMILLA.BIN > /dev/null
python3 -I $AQUI/modo_grafico.py $W/f/SEMILLA.BIN $W/f/ESCRIT8.BIN 800 600 32 > /dev/null
python3 -I $AQUI/modo_grafico.py $W/f/SEMILLA.BIN $W/f/ESCRIT10.BIN 1024 768 32 > /dev/null
python3 -I $AQUI/modo_grafico.py $W/f/SEMILLA.BIN $W/f/ESCRIT6.BIN 1024 600 32 > /dev/null
python3 -I $AQUI/modo_grafico.py $W/f/SEMILLA.BIN $W/f/ESCRIT13.BIN 1366 768 32 > /dev/null
MODULOS=
for p in uordenes:ORDENES ubloc:BLOC uconsola:CONSOLA uequipo:EQUIPO udisposi:DISPOSIT upaquete:PAQUETES uactual:ACTUALIZ uprogram:PROGRAMA uhola:HOLA ueco:ECO uprueba:PRUEBA ubucle:BUCLE umuestra:MUESTRA ured:RED uipconf:IPCONFIG uping:PING udescarg:DESCARGA uhttps:HTTPS uredwifi:REDWIFI ufwintel:FWINTEL uinstala:INSTALAR uasiste:ASISTE uformat:FORMATEA uparti:PARTICIO ucalc:CALC ureloj:RELOJ ucaract:CARACTER ucuentas:USUARIOS upanel:PANEL uhorared:HORARED uraton:RATON uunired:UNIRED; do
  f=${p%%:*}; N=${p##*:}
  python3 -I $AQUI/../ccastel.py $AQUI/$f.cas -o $W/$f.asm > /dev/null
  nasm -f bin $W/$f.asm -o $W/f/$N.BIN
  # (el programa que instala y el asistente no van con las entradas de siempre)
  case $N in INSTALAR|ASISTE) continue ;; esac
  MODULOS="$MODULOS  module /$N.BIN $N.BIN
"
done
# el servicio de ACPI (acpi/pentium/: apagar de verdad y la batería), un
# programa más: va en la raíz, como módulo y, al instalar, a \HISPA
bash $AQUI/../../acpi/pentium/hacer.sh $W/f/ACPI.BIN
MODULOS="$MODULOS  module /ACPI.BIN ACPI.BIN
"
# (SONIDO) el servicio de sonido (nucleo32/sonido/: HD Audio, AC'97 y Sound
# Blaster 16) y los sonidos del sistema, igual: en la raíz, como módulos y, al
# instalar, a \HISPA
bash $AQUI/sonido/hacer.sh $W/f
for N in SONIDO.BIN INICIO.WAV APAGAR.WAV AVISO.WAV ERROR.WAV; do
  MODULOS="$MODULOS  module /$N $N
"
done
# (CAPA-BSD, 0.8.20) los controladores de sonido de OpenBSD como módulos (.HBD:
# bsd/hacer.sh): van en el paquete del sonido, a \HISPA\DRIVERS; NO como
# módulos del cargador (sin instalar, M: no los lleva: el CD de comparar el
# sonido los pone con CAPA_BSD=1, cd.sh)
bash $AQUI/bsd/hacer.sh $W/f
# (TLS) el servicio TLS (nucleo32/tls/: BearSSL, HTTPS), igual: en la raíz,
# como módulo y, al instalar, a \HISPA
bash $AQUI/tls/hacer.sh $W/f/TLS.BIN
MODULOS="$MODULOS  module /TLS.BIN TLS.BIN
"
# (SSH) el cliente y el servidor SSH, WireGuard y Tailscale (nucleo32/hispac/:
# C con Monocypher), igual: en la raíz, como módulos y, al instalar, a \HISPA
bash $AQUI/hispac/hacer.sh $W/f
# ((USUARIOS) y ARGON2.BIN, el que resume las contraseñas de los usuarios)
for N in SSH SSHD WG TAILSCAL ARGON2; do
  MODULOS="$MODULOS  module /$N.BIN $N.BIN
"
done
# (SMB) el servicio de las unidades de red (nucleo32/smb/: SMB 2/3 y NTLMv2,
# con lo de BearSSL que hace falta), igual: en la raíz, como módulo y, al
# instalar, a \HISPA (lo pone en marcha el núcleo la primera vez que se pide)
bash $AQUI/smb/hacer.sh $W/f/SMB.BIN
MODULOS="$MODULOS  module /SMB.BIN SMB.BIN
"
# (explorador) las miniaturas del explorador (nucleo32/miniat/: stb_image),
# otro programa: en la raíz, como módulo y, al instalar, a \HISPA
bash $AQUI/miniat/hacer.sh $W/f/MINIAT.BIN
MODULOS="$MODULOS  module /MINIAT.BIN MINIAT.BIN
"
# (WIFI) el servicio Wi-Fi (nucleo32/wifi/: el núcleo Wi-Fi de Hispa-486 en
# el anillo 3), el microcódigo de las Broadcom (de linux-firmware, con su
# licencia: aparte, sin tocar) y WIFI.TXT (lo que es y las licencias, con la
# GPL-2.0 entera detrás), igual: en la raíz, como módulos y, al instalar, a \HISPA
bash $AQUI/wifi/hacer.sh $W/f/WIFI.BIN
cp $AQUI/../../wifi/firmware/bcm43xx-0.fw $W/f/BCM43XX.FW
cp $AQUI/../../wifi/firmware/bcm43xx_hdr-0.fw $W/f/BCM43XXH.FW
# (los dos .TXT, en \INSTALA: en la raíz saldrían como documentos del menú Inicio)
sed 's/$/\r/' $AQUI/../../wifi/firmware/LICENCE.broadcom_bcm43xx > $W/i/BCM43XX.TXT
{ cat $AQUI/wifi/WIFI.TXT; echo "------------------------------------------------------------------------"; cat $AQUI/../../LICENSE; } | iconv -f UTF-8 -t CP437 | sed 's/$/\r/' > $W/i/WIFI.TXT
for N in WIFI.BIN BCM43XX.FW BCM43XXH.FW; do
  MODULOS="$MODULOS  module /$N $N
"
done
# (BLUETOOTH) el servicio Bluetooth (nucleo32/bt/: el HCI por USB, emparejar y
# los teclados y ratones; la orden BT y su ventana) y BT.TXT (lo que es y las
# licencias, con la GPL-2.0 entera detrás), igual: en la raíz, como módulo y,
# al instalar, a \HISPA. Los firmwares de Intel NO van (no son libres: se
# ponen aparte en \FIRMWARE, docs/PENTIUM.md «El Bluetooth»)
bash $AQUI/bt/hacer.sh $W/f/BT.BIN
{ cat $AQUI/bt/BT.TXT; echo "------------------------------------------------------------------------"; cat $AQUI/../../LICENSE; } | iconv -f UTF-8 -t CP437 | sed 's/$/\r/' > $W/i/BT.TXT
MODULOS="$MODULOS  module /BT.BIN BT.BIN
"
# (TABLETA, 0.8.16) el teclado en pantalla (nucleo32/teclado: TECLADO.BIN, con el
# corrector común de la oficina; el diccionario es el de Pluma o la oficina, si
# están): lo lanza el escritorio desde la carpeta del sistema, igual que BT.BIN
bash $AQUI/teclado/hacer.sh $W/f/TECLADO.BIN > /dev/null
MODULOS="$MODULOS  module /TECLADO.BIN TECLADO.BIN
"
# (LETRAS-FUERA) las letras suavizadas del modo tableta (LETRAS.HLS, de
# letrasuave.cas y letragrande.cas: hazletrashls.py), fuera del núcleo: el
# núcleo (caras.cas) las lee de la carpeta del sistema al entrar en el modo
# tableta. Igual: en la raíz, como módulo (M:) y, al instalar, a \HISPA (y en
# el paquete «base», para ACTUALIZAR)
python3 -I $AQUI/hazletrashls.py $W/f/LETRAS.HLS
MODULOS="$MODULOS  module /LETRAS.HLS LETRAS.HLS
"
# lo que se instala en el disco: el núcleo (con el nombre que tendrá allí), los
# programas, los textos del sistema instalado y el arranque del disco
INSTALA="  module /ESCRIT8.BIN NUCLEO.BIN
  module /INSTALAR.BIN INSTALAR.BIN
  module /ASISTE.BIN ASISTE.BIN
$MODULOS  module /INSTALA/LEEME.TXT LEEME.TXT
  module /INSTALA/MANUAL.TXT MANUAL.TXT
  module /INSTALA/WIFI.TXT WIFI.TXT
  module /INSTALA/BT.TXT BT.TXT
  module /INSTALA/BCM43XX.TXT BCM43XX.TXT
  module /INSTALA/BOOT.IMG BOOT.IMG
  module /INSTALA/CORE.IMG CORE.IMG
"
# la oficina (nucleo32/hvprun/hacer.sh): su ejecutor, HVPRUN.BIN,
# va con los programas, a \HISPA; lo de \OFICINA, a C:\OFICINA: lo dice
# CARPETAS.TXT («ARCHIVO.EXT=CARPETA»), que INSTALAR lee y no instala
bash $AQUI/hvprun/hacer.sh $W/of > /dev/null
# (PINTURA32, 0.8.8) Pintura 2 (el paquete del sistema «pintura» 2.0,
# nucleo32/oficina/pintura) sustituye a la Pintura de Hispa-386: el .HVP no
# se instala
rm -f $W/of/PINTURA.HVP
INSTALA="$INSTALA  module /HVPRUN.BIN HVPRUN.BIN
"
: > $W/i/CARPETAS.TXT
for f in $W/of/*.HVP $W/of/*.DAT; do
  n=$(basename $f)
  INSTALA="$INSTALA  module /OFICINA/$n $n
"
  printf '%s=OFICINA\r\n' $n >> $W/i/CARPETAS.TXT
done
# (CAPA-BSD, 0.8.20) los .HBD del sonido, a \HISPA\DRIVERS (donde los busca
# SONIDO.BIN: bsd/modulo.c), como los pone el paquete del sonido
for n in AUTRI.HBD AUICH.HBD; do
  INSTALA="$INSTALA  module /$n $n
"
  printf '%s=HISPA\\DRIVERS\r\n' $n >> $W/i/CARPETAS.TXT
done
# [WIN32] los programas de Windows (nucleo32/win32/hacer.sh, docs/pentium/
# WIN32.md): WIN32.BIN con los programas (en la raíz, como módulo y, al
# instalar, a \HISPA); sus DLL en \WIN32 (C:\WIN32), los ejemplos de
# Hispa-486 en \HISPA32 (C:\HISPA32): lo dice CARPETAS.TXT. Y el acceso de
# Naves en el menú Inicio (NAVES.MNU, con su icono NAVES.ICP en \HISPA32), en
# \HISPA\MENU del sistema instalado (sin instalar, \HISPA32 no está en M:)
bash $AQUI/win32/hacer.sh $W/f/WIN32.BIN $W/w32/WIN32 $W/w32/HISPA32 $W/w32/MENU > /dev/null
MODULOS="$MODULOS  module /WIN32.BIN WIN32.BIN
"
INSTALA="$INSTALA  module /WIN32.BIN WIN32.BIN
"
for f in $W/w32/WIN32/* $W/w32/HISPA32/*; do
  n=$(basename $f); d=$(basename $(dirname $f))
  INSTALA="$INSTALA  module /$d/$n $n
"
  printf '%s=%s\r\n' $n $d >> $W/i/CARPETAS.TXT
done
INSTALA="$INSTALA  module /INSTALA/NAVES.MNU NAVES.MNU
"
printf 'NAVES.MNU=HISPA\\MENU\r\n' >> $W/i/CARPETAS.TXT
cp $W/w32/MENU/NAVES.MNU $W/i/
# (ACCESORIOS) los accesos de la Calculadora, el Reloj y el Mapa de
# caracteres (CALC.BIN, RELOJ.BIN y CARACTER.BIN, arriba con los demás
# programas): sus .MNU y sus iconos (nucleo32/accesorios.py), a \HISPA\MENU
# del sistema instalado, como NAVES.MNU
python3 -I $AQUI/accesorios.py $W/acc
# (BAY-TRAIL) el icono de «Instalar Hispa-Pentium» (accesos.cas: el tapiz de
# la memoria y del CD), en la raíz y como módulo (el CD: la unidad M:)
cp $W/acc/INSTALAR.ICP $W/f/
MODULOS="$MODULOS  module /INSTALAR.ICP INSTALAR.ICP
"
for n in CALC.MNU RELOJ.MNU CARACTER.MNU CALC.ICP RELOJ.ICP CARACT.ICP; do
  cp $W/acc/$n $W/i/
  INSTALA="$INSTALA  module /INSTALA/$n $n
"
  printf '%s=HISPA\\MENU\r\n' $n >> $W/i/CARPETAS.TXT
done
# (REMOTA) el acceso de «Dejar entrar a Claude» (SSHD /REMOTA: la consola
# remota, ssh/remota.c), del paquete «ssh», en el menú Inicio y en el tapiz
cp $AQUI/ssh/REMOTA.MNU $W/i/
INSTALA="$INSTALA  module /INSTALA/REMOTA.MNU REMOTA.MNU
"
printf 'REMOTA.MNU=HISPA\\MENU\r\n' >> $W/i/CARPETAS.TXT
# (PINTURA32, 0.8.8) Pintura 2, del sistema (el paquete «pintura» 2.0): solo
# en el sistema instalado (como la oficina): PINTURA.BIN y su PINTURA.TXT a
# \HISPA; su acceso (tipo=Multimedia, sin icono en el escritorio) y su icono
# a \HISPA\MENU
bash $AQUI/oficina/pintura/hacer.sh $W/i/PINTURA.BIN > /dev/null
iconv -f UTF-8 -t CP437 $AQUI/oficina/pintura/LEEME.txt | sed 's/$/\r/' > $W/i/PINTURA.TXT
python3 -I $AQUI/../../tools/hpicono.py $AQUI/oficina/pintura/pintura32.png $W/i/PINTURA.ICP
printf 'nombre=Pintura\r\nprograma=\\HISPA\\PINTURA.BIN\r\nargumentos=\r\nicono=\\HISPA\\MENU\\PINTURA.ICP\r\nescritorio=no\r\ntipo=Multimedia\r\n' > $W/i/PINTURA.MNU
for n in PINTURA.BIN PINTURA.TXT PINTURA.MNU PINTURA.ICP; do
  INSTALA="$INSTALA  module /INSTALA/$n $n
"
done
printf 'PINTURA.MNU=HISPA\\MENU\r\nPINTURA.ICP=HISPA\\MENU\r\n' >> $W/i/CARPETAS.TXT
iconv -f UTF-8 -t CP437 > $W/i/LEEME.TXT <<'L'
Hispa-Pentium 0.8, instalado en el disco duro.

El sistema está en la carpeta \HISPA de esta unidad (C:): el núcleo
(NUCLEO.BIN), los programas (ORDENES.BIN, BLOC.BIN, CONSOLA.BIN, EQUIPO.BIN...),
sus ajustes (HISPA.INI) y el menú de arranque (GRUB.CFG).
En MANUAL.TXT, en esa carpeta, hay un resumen de lo que se puede hacer.
L
iconv -f UTF-8 -t CP437 > $W/i/MANUAL.TXT <<'L'
HISPA-PENTIUM 0.8 - RESUMEN

Hispa-Pentium es un sistema de 32 bits escrito en Castel, de la familia
Hispa-DOS. Este es el sistema instalado en el disco duro.

EL ESCRITORIO
  Inicio (abajo a la izquierda, o la tecla del logo) abre el menú: a la
  izquierda, lo fijado y lo que más se usa, y «Todos los programas», con
  sus carpetas (Accesorios, Internet, Juegos, Oficina, Sistema...: todo lo
  instalado); a la derecha, Mis documentos, Mi equipo, Configuración, el
  Administrador de dispositivos, Programas instalados, Actualizar, Ayuda y
  Ejecutar...; abajo, siempre, Cerrar sesión, Reiniciar y Apagar equipo.
  Con el botón secundario en un programa: Anclar al menú Inicio. Las listas
  largas se mueven con sus flechas o con la rueda del ratón.
  Los iconos del tapiz se abren con dos clics.
  Las ventanas se mueven por su título, cambian de tamaño por el borde y
  tienen sus botones de minimizar, maximizar y cerrar. El botón secundario
  del ratón abre un menú en casi todas partes.
  El Bloc de notas guarda con F2. Cortar, copiar y pegar: Ctrl+X, Ctrl+C y
  Ctrl+V (el portapapeles es de todo el sistema).
  En los portátiles, la bandeja enseña la batería: con el puntero quieto
  encima, lo que queda, si está enchufado y la salud de la batería.
  El touchpad (Synaptics): el borde derecho, subiendo o bajando el dedo,
  hace de rueda; un toque es un clic (dos dedos, el botón derecho); dos
  dedos juntos desplazan. Se cambia en Configuración > Ratón. Si no va bien,
  en la Consola: RATON /TOUCHPAD (graba 10 s lo que manda: TOUCHPAD.TXT).

LOS ATAJOS DE TECLADO
  Logo o Ctrl+Esc      abre y cierra el menú Inicio
  Logo+E               Mi equipo (el explorador)
  Logo+D               enseña el escritorio (otra vez: lo devuelve)
  Logo+R               Ejecutar... (un programa, una carpeta o un texto)
  Logo+L               cierra la sesión (si hay usuario)
  Alt+Tab              a la ventana siguiente (Alt+Mayús+Tab: la de antes);
                       mientras se tiene Alt, una franja con todas
  Alt+F4               cierra la ventana (en el tapiz: Apagar el equipo)
  Alt+Espacio          el menú de la ventana (Mover y Tamaño, con flechas)
  Ctrl+Alt+Supr        el Administrador de tareas (también Ctrl+Mayús+Esc)
  Impr Pant            guarda la pantalla en \CAPTURAS (Alt+Impr Pant: solo
                       la ventana activa), como .BMP
  F1                   la Ayuda (en el tapiz: este resumen)
  La rueda del ratón mueve lo que hay debajo de la flecha (no hace falta
  pulsar antes); con Ctrl, cambia el tamaño de la letra o de la vista.

LA RED (por cable)
  Con el cable enchufado, el sistema pide la IP solo (DHCP) y el icono de la
  bandeja (abajo a la derecha) se pone verde. En la Consola:
    IPCONFIG               cómo está la red (IPCONFIG /TODO: con detalle)
    PING nombre            si contesta ese equipo (PING 8.8.8.8)
    DESCARGAR http[s]://...  baja un archivo (https: cifrado, con el
                           certificado del servidor comprobado)
    HTTPS dirección        pide una página y la enseña (HTTPS /ESTADO: la
                           fecha que usa y las autoridades de confianza)
  Las tarjetas que lleva: Intel PRO/1000, Realtek RTL8139 y Marvell Yukon
  88E8059.

EL WI-FI
  Con una tarjeta Wi-Fi de las que lleva (Broadcom BCM43224/43225, la del HP
  Mini 5103; Broadcom BCM4313, EN PRUEBAS; Atheros AR9285 y su familia), el
  icono de la red de la bandeja son cuatro rayitas: llenas, las de la señal;
  huecas y con un aspa, sin conectar. Con un clic se abre la ventana del Wi-Fi: las redes a la vista
  (con un candado las que piden contraseña), la contraseña, «Conectar
  automáticamente», Conectar, Desconectar y Olvidar. Las redes se recuerdan
  en WIFI.INI (sin la contraseña) y el equipo se conecta solo a ellas.
  «Usar:» (en esa ventana y en Configuración) dice por dónde va la red:
  Automático (el cable si está enchufado; si no, el Wi-Fi), Cable o Wi-Fi.
  En la Consola: REDWIFI /REDES, REDWIFI /CONECTAR red (pregunta la
  contraseña),
  REDWIFI /ESTADO. Si no va, mande el archivo C:\HISPA\WIFI.LOG.
  PRUEBA DE LA BROADCOM BCM4313 (el otro HP Mini de la asociación; es nueva
  y solo se ha probado sin la tarjeta). Antes de arrancar, ponga la línea
  Registro=SI en RED.INI (en la carpeta HISPA de la memoria USB; si no hay
  esa carpeta, en su raíz; si no está, créelo con esa línea). Con el cable
  de red QUITADO:
    1. Arranque y espere a que salga el icono del Wi-Fi (1 minuto).
    2. Un clic en el icono: ¿salen las redes de alrededor, con su señal?
    3. Conecte con la de la asociación (su contraseña) y espere.
    4. En la Consola: IPCONFIG y PING 8.8.8.8; y una descarga:
       DESCARGAR https://hispados.es/ (o abra una página en el Navegador).
    5. Déjelo 10 minutos conectado (mejor con una descarga larga).
  Apunte lo que haya visto (redes, si conecta, si se corta) y devuelva
  WIFI.LOG y RED.LOG (en \HISPA de la memoria, o en su raíz), aunque no
  haya funcionado: con ellos se ve en qué paso se queda.

SSH Y TAILSCALE (la red privada de sus equipos)
  En la Consola:
    SSH usuario@equipo     entra en la terminal de otro equipo (SSH /LLAVE:
                           la llave propia, para no escribir la contraseña)
    SSHD /CLAVE y SSHD /ENCENDER   deja entrar en este desde otros (apagado
                           hasta que se enciende)
    TAILSCALE /CONECTAR    lo pone en su red de Tailscale: la primera vez sale
                           una dirección que se abre en otro equipo para darlo
                           de alta; luego, cada equipo por su nombre (ssh
                           usuario@nombre) y su IP 100.x
    WG /ENCENDER           un túnel WireGuard con el archivo de wg-quick
  Configuración > «Red y Tailscale...» enseña lo mismo en una ventana.

EL SONIDO
  Las tarjetas HD Audio (las de casi todos los portátiles), AC'97 y Sound
  Blaster 16 (la de los emuladores). El altavoz de la bandeja: con un clic,
  el volumen y el silencio; con la rueda del ratón encima, más alto o más
  bajo; con el botón secundario, «Silenciar» y la configuración.
  Configuración > «Sonido...»: la tarjeta, la salida (con los auriculares
  enchufados, los altavoces se callan), el volumen general y el de cada
  programa, probar el altavoz izquierdo y el derecho, y los sonidos del
  sistema (al arrancar, al apagar, los avisos y los errores), que se
  pueden quitar. En la Consola, SONIDO dice cómo está (SONIDO /? para lo
  demás: tocar un .WAV, un tono, el volumen).

LA CONSOLA (el intérprete de órdenes)
  AYUDA dice las órdenes: DIR, TYPE, COPY, DEL, REN, MD, CD, RD, PATH, VER,
  MEM, FECHA, CLS... Un programa se lanza por su nombre. C:, X: cambian de
  unidad (X: es una memoria USB). Hay archivos de órdenes (.BAT).

LOS PROGRAMAS DE WINDOWS
  Los programas de Windows de 32 bits (.EXE) se abren como los demás: por
  su nombre en la Consola o con dos clics en Mi equipo. Los corre
  WIN32.BIN, con sus DLL en C:\WIN32 (y DirectX: DirectDraw, DirectInput
  y DirectSound, que suena por la tarjeta del equipo; y OpenGL 1.1 dibujado
  por programa). En C:\HISPA32 hay unos de ejemplo, como el juego «Naves»
  (NAVES.EXE), GLPRUEBA (OpenGL) y ENGRANA (los engranajes).
  WIN32.LOG (en la carpeta de cada usuario) apunta lo que les falta y cómo
  acaba cada uno. OJO: guarda la línea de órdenes completa de lo que arranca
  y el texto de sus cuadros de mensaje, que pueden llevar una contraseña o
  una clave. Léalo antes de mandárselo a nadie.

PROGRAMAS Y ACTUALIZACIONES (PAQUETES)
  Inicio > Actualizar abre la ventana «Programas y actualizaciones»: lo
  instalado, lo que hay, «Buscar novedades» y los botones para instalar,
  actualizar y quitar, con su barra. Al arrancar, si hay red, el sistema
  mira solo si hay actualizaciones y, si las hay, lo dice en una ventanita
  encima de la bandeja (que se va sola).
  En la Consola: PAQUETES LISTA dice lo instalado; PAQUETES CATALOGO, lo
  que se puede instalar; PAQUETES INSTALA nombre (o X.HPQ) lo instala con
  lo que necesite; PAQUETES ACTUALIZA lo pone al día; PAQUETES QUITA nombre
  lo quita. Los paquetes se buscan en la carpeta \PAQUETES de una memoria
  USB, si la hay, y si no, en Internet (http://actualiza.hispados.es/
  pentium/): lo de Internet solo se usa si lleva la firma de Hispa-Pentium.
  Si se va la luz a mitad, la próxima vez se deshace lo que quedó a medias.
  La ventana «Programas y actualizaciones» tiene cuatro pestañas:
  Pendientes (lo que tiene versión nueva: Actualizar, Actualizar todo), Al
  día, Instaladas y Sin instalar (Instalar), y arriba una búsqueda.
  «Actualizar» del menú la abre en Pendientes; Configuración > «Programas...»
  y «Programas instalados» del menú, en Instaladas, que
  enseña lo instalado por tipos (Sistema, Oficina, Internet y red...), con
  su tamaño, su fecha y de qué depende: Desinstalar (si otros lo necesitan,
  lo dice y ofrece quitarlos también; base, red y paquetes no se quitan),
  Reparar (vuelve a poner lo dañado) y Ver archivos. Y los programas
  copiados a mano (sin paquete), con «Borrar» (a la Papelera).
  PAQUETES LISTA /TIPO lo dice por tipos; PAQUETES REPARA, PAQUETES
  ARCHIVOS nombre y PAQUETES SUELTOS, en la Consola.
  Si se pone al día el núcleo, hay que reiniciar; si el nuevo no llegara a
  arrancar, el equipo vuelve solo al de antes (NUCLEO.ANT).

LAS UNIDADES
  C:, D:...  los discos de dentro del equipo (con formato FAT)
  D:, E:...  los lectores de CD y DVD (la primera letra libre tras los
             discos): el disco se mete y se saca en marcha; en Mi equipo,
             su menú tiene «Expulsar» (en la Consola: EXPULSAR D:)
  X:, Y:     las memorias USB
  Imágenes   una .ISO (o .CUE/.BIN, o .IMG de disquete) se monta como una
             unidad más: dos clics en ella en Mi equipo, o en la Consola
             MONTAR C:\DISCOS\ALGO.ISO (MONTAR sin nada dice lo montado;
             DESMONTAR E: la quita)
  M:         los archivos que trae el cargador (solo en el arranque de
             emergencia)

LA CARPETA \HISPA
  NUCLEO.BIN   el núcleo
  *.BIN        los programas
  ACPI.BIN     el servicio de ACPI: apagar de verdad y la batería de los
               portátiles (sin él, «Apagar» solo dice que ya se puede)
  SONIDO.BIN   el servicio de sonido (y la orden SONIDO); SONIDO.INI, el
               volumen guardado; INICIO, APAGAR, AVISO y ERROR.WAV, los
               sonidos del sistema (se pueden cambiar por otros .WAV)
  WIN32.BIN    el que corre los programas de Windows (sus DLL, en C:\WIN32)
  WIFI.BIN     el servicio Wi-Fi (WIFI.TXT dice lo que es y sus licencias;
               BCM43XX.FW y BCM43XXH.FW, el microcódigo de Broadcom, con su
               licencia en BCM43XX.TXT). WIFI.INI, WIFI.LLV y WIFI.LOG son suyos
  TLS.BIN      el servicio TLS: las conexiones cifradas (https). Con el
               reloj del PC mal, pide la hora a actualiza.hispados.es;
               TLS.CCH y TLS.SEM son suyos. Más autoridades: los .CER de
               la carpeta \HISPA\RAICES
  SMB.BIN      el servicio de las unidades de red (carpetas compartidas de
               otros equipos, por SMB 2 o 3: Mi equipo, «Conectar a unidad de
               red», o RED USAR). La carpeta SMB es suya: las conexiones
               recordadas de cada usuario, con la clave cifrada
  SSH, TS, WG  lo de SSH (las llaves y la contraseña, resumida), Tailscale
               y WireGuard: las llaves secretas no se dan a nadie
  HISPA.INI    los ajustes: usuario, equipo, teclado (es o us) y modo
  GRUB.CFG     el menú de arranque. La línea «set modo=» es la medida de la
               pantalla (por ejemplo 1024x768x32, o auto)
  PANTALLA.ENV la medida elegida en Configuración (Cambiar...): la lee
               GRUB.CFG y va por delante de «set modo=»; no tocar a mano
  LETRAS.HLS   las letras grandes del modo tableta (sin él, el modo tableta
               va con la letra normal)
  PAQUETES     lo instalado (un .PQI por paquete): no tocar a mano
  ASISTE.BIN   el asistente del primer arranque: si se borra HISPA.INI,
               vuelve a salir al arrancar
  MBR.ANT      el primer sector que tenía el disco antes de instalar
  NUCLEO.ANT   el núcleo de antes de la última actualización (si la hubo)
  GRUBENV      lo que apunta el arranque al cambiar el núcleo: no tocar

EL ARRANQUE
  El menú que sale al encender tiene, además del escritorio, el intérprete
  de órdenes en modo texto y un arranque de emergencia que no toca los
  discos ni el USB.

Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
L
sed -i 's/$/\r/' $W/i/LEEME.TXT $W/i/MANUAL.TXT
# el arranque del disco: GRUB con todo lo que necesita dentro (en el disco
# instalado no hay carpeta de módulos), que busca \HISPA\GRUB.CFG
printf 'search.file /HISPA/GRUB.CFG root\nset prefix=($root)/HISPA\n' > $W/antes.cfg
grub-mkimage -O i386-pc -o $W/i/CORE.IMG -c $W/antes.cfg -p /HISPA biosdisk part_msdos part_gpt fat multiboot normal configfile loadenv \
  search_fs_file vbe vga video video_fb video_bochs video_cirrus chain echo test read boot halt reboot videoinfo ls cat
cp /usr/lib/grub/i386-pc/boot.img $W/i/BOOT.IMG
# (como hace grub-bios-setup en un disco duro: no fiarse de la unidad que
# dice la BIOS si no es un disco; el resto de GRUB, desde el sector 1)
printf '\x90\x90' | dd of=$W/i/BOOT.IMG bs=1 seek=102 conv=notrunc status=none
[ $(stat -c %s $W/i/CORE.IMG) -le 1000000 ] || { echo "usb.sh: CORE.IMG no cabe en el hueco de arranque"; exit 1; }
# los paquetes del sistema (tools/hpq.py: base, bloc, consola, equipo, red,
# tls, ejemplos, paquetes, hvprun y oficina), hechos de lo mismo que se instala:
# van en \PAQUETES de la memoria, con su CATALOGO.TXT (PAQUETES los encuentra
# ahí); y sus registros (.PQI), con lo que se instala: INSTALAR los deja en
# C:\HISPA\PAQUETES (lo dice CARPETAS.TXT), y así PAQUETES sabe luego qué hay
python3 -I $AQUI/../../tools/hpq.py sistema $W/paq $W/i $W/f $W/of $W/w32/WIN32 $W/w32/HISPA32 $W/w32/MENU > /dev/null    # [WIN32] (y lo de Win32)
mkdir $W/i/PAQUETES
for f in $W/paq/PQI/*.PQI; do
  n=$(basename $f)
  cp $f $W/i/PAQUETES/
  INSTALA="$INSTALA  module /INSTALA/PAQUETES/$n $n
"
done
cat $W/paq/PQI/CARPETAS.TXT >> $W/i/CARPETAS.TXT
INSTALA="$INSTALA  module /INSTALA/CARPETAS.TXT CARPETAS.TXT
"
if [ "$MEDIO" = cd ]; then
  printf 'Hispa-Pentium 0.8: un n\xa3cleo de 32 bits escrito en Castel.\r\nEste archivo est\xa0 en el CD de arranque y lo ha tra\xa1do el cargador a la\r\nmemoria (la unidad M:, de solo lectura): el n\xa3cleo no lee el CD.\r\n' > $W/f/LEEME.TXT
  # (para INSTALAR: se instala desde el CD; él no lo instala)
  printf 'CD\r\n' > $W/i/MEDIO.TXT
  INSTALA="$INSTALA  module /INSTALA/MEDIO.TXT MEDIO.TXT
"
else
  printf 'Hispa-Pentium 0.8: un n\xa3cleo de 32 bits escrito en Castel.\r\nEste archivo est\xa0 en la memoria USB de arranque (la unidad X:) y, por si\r\nel USB no se deja, ha venido tambi\x82n con el cargador (la unidad M:).\r\n' > $W/f/LEEME.TXT
fi
MODULOS="$MODULOS  module /LEEME.TXT LEEME.TXT
"
# (sinfwintel.sh) el firmware de Intel no va ni en la memoria, ni en el CD, ni en los paquetes
bash $AQUI/sinfwintel.sh sistema.sh $W/f $W/i $W/paq || exit 1     # (sistema.sh no lleva «set -e»: sin esto avisaría y seguiría)
