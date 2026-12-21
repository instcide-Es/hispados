# Hispa-ARM — la gama ARM de la familia Hispa-DOS

*17/12/2026; etapa 1 y la red (0.0.3) y el diagnóstico del USB (0.0.4 y 0.0.5) y los mensajes (0.0.6), 21/12/2026. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.*

Hispa-ARM es el miembro ARM de 64 bits (aarch64) de la familia Hispa-DOS:
8086 → 386 → 486 → Pentium → Hispa-64 → **Hispa-ARM**. La placa del taller es
una **Raspberry Pi 3 Model B** (rev. 1.2, Sony UK, código a02082: BCM2837,
4 × Cortex-A53 a 1,2 GHz, 1 GB, Ethernet de 100 Mbit por el **LAN9514** del
USB, Wi-Fi/BT, micro-SD). Es la misma que emula QEMU (`-M raspi3b`). La 3B+
(BCM2837B0 a 1,4 GHz, Ethernet LAN7515) ya no está en el taller, pero el
código la sigue reconociendo (el LED en la GPIO 29, el nombre del chip).

Hispa-ARM tiene **dos líneas sobre un mismo núcleo** (lo pidió Carlos el
17/12): **Hispa-Server-ARM**, el servidor sin pantalla (serie, SSH y el Panel
de Hispa-Servidor), y **el escritorio** (HDMI, teclado y ratón USB, el
escritorio de Hispa-64). Primero el núcleo, estable; luego las dos a la vez
(sección 4).

El código está en `arm/` (rama `hispa-arm`, sacada de **Hispa-64 0.16.4**, la
última publicada: 5749c9bf, la etiqueta `hispa64-0.16.4`).

---

## 1. La etapa 0 (versión 0.0.1 «de pruebas»): el arranque

**Probada en la placa de verdad el 21/12/2026, bien**: la Pi 3 Model B del
taller sale con su modelo, revisión, memoria (960 + 64 MiB), firmware,
temperatura (21,9 °C), el reloj, el LED y las tildes; entra en EL2 y baja a
EL1. Lo que se vio para la etapa 1: el ARM se queda a **600 MHz** (la máxima
es 1200: el firmware arranca a la mínima y, sin el controlador de Linux, no
la sube) y la pantalla a **640 × 480** en el monitor LG (y una línea larga
se cortaba por la derecha). La serie, la mini-UART en GPIO 14/15, a 115200;
el firmware no había puesto las patas y las puso Hispa-ARM.

Lo que hace, en la Raspberry Pi 3B/3B+ de verdad y en QEMU `-M raspi3b`:

1. **Arranca en aarch64.** El firmware de la GPU (`bootcode.bin`, `start.elf`,
   `fixup.dat`) lee `config.txt` (`arm_64bit=1`), carga `kernel8.img` en
   0x80000 y salta en EL2 (en EL3 si no hay armstub; vale también). Solo
   trabaja el **núcleo 0**: los otros tres se quedan en `wfe`. El 0 baja a
   **EL1** (HCR_EL2.RW, el contador y el temporizador para EL1, sin trampas
   de coma flotante), pone la pila (64 KiB tras el BSS), vacía el BSS,
   enciende la caché de instrucciones (la de datos y la MMU, en la etapa 3) y
   pone los **vectores de excepción**: cualquier excepción que no sea la del
   temporizador sale en español por la serie y en un recuadro rojo en
   pantalla, con el tipo (síncrona/IRQ/FIQ/SError, y desde dónde), la clase
   de ESR explicada, ELR (la instrucción), FAR (la memoria) y SPSR; luego el
   núcleo se para con el LED parpadeando deprisa (`arranque.S`,
   `excepcion.c`).
2. **Serie a 115200 8N1** (`serie.c`): se ponen en marcha **la mini-UART y la
   PL011** y se escribe en las dos; llega por la que el firmware haya puesto
   en las patas GPIO 14/15 según `config.txt` (`enable_uart=1`: la
   mini-UART; con `dtoverlay=disable-bt`: la PL011). Los divisores salen de
   los relojes que da el firmware (el de la GPU para la mini-UART; el de la
   UART para la PL011). Si nadie ha puesto las patas, se ponen a la
   mini-UART. La pantalla dice cuál está en las patas.
3. **Pantalla por el buzón** (`buzon.c`, `pantalla.c`): se pregunta el tamaño
   del monitor (el EDID que leyó el firmware; sin monitor, 1024 × 768), se
   pide un framebuffer de **32 bits por punto** de ese tamaño y se pinta: el
   emblema y «Hispa-ARM», «versión 0.0.1 «de pruebas»», y los **datos leídos
   del firmware**: modelo y revisión de la placa (del código de revisión:
   tipo, revisión, fábrica, memoria), procesador y MIDR, nivel de entrada,
   memoria del ARM y de la GPU, **número de serie enmascarado** (solo los 4
   últimos), versión del firmware, resolución, la serie, **temperatura** de la
   CPU (y a la que se frena), **frecuencia** del ARM (pedida, medida y
   máxima) y la **alimentación** (el aviso de «poca tensión» del firmware: la
   pista de una fuente floja). La letra es la **«Hispa 8x16» de la familia**
   (la de Hispa Ventanas, diseño propio, página 437 con Á, Í, Ó, Ú, €…), con
   la tabla de Unicode para pintar texto UTF-8: tildes, ñ, ¿ y ¡ (`letra.h`,
   hecho por `haz_letra.py`). Escala 2 a partir de 1600 puntos de ancho.
4. **Temporizador genérico** (`tiempo.c`): el contador del sistema
   (`CNTPCT_EL0`, 19,2 MHz en la Pi) da el reloj de la pantalla («Encendido
   hace 00:01:23 (83 s)»), y el temporizador físico de EL1, por el
   controlador local del BCM2836/7 (0x40000040), da **8 interrupciones por
   segundo**. El **LED de actividad** (el verde) parpadea una vez por segundo:
   en la 3B+ es la GPIO 29 y lo mueve la interrupción (aunque se cuelgue la
   pantalla, el LED sigue); en la 3B es la pata 130 del expansor de la GPU,
   por el buzón, desde el bucle principal. Cada 10 s, «Vive: …» por la serie.
5. **Construcción reproducible** (`Makefile`, `haz_imagen.sh`): `make` hace
   `kernel8.img` (unos 24 KB) con `gcc-aarch64-linux-gnu`; `make imagen`, la
   imagen de micro-SD de 64 MiB (MBR, una partición FAT32 tipo 0x0C desde
   1 MiB, sin ser root, con mtools) con `config.txt`, `kernel8.img`,
   `LEEME.TXT` y el firmware. **El firmware de Broadcom no está en el
   repositorio** (licencia de redistribución propia): se **descarga** de
   github.com/raspberrypi/firmware, rama `stable` fijada en el commit
   12eeaa12 (01/06/2026), y se **comprueba con sha256** (`firmware.lst`); si
   una suma no cuadra, no hay imagen. Su licencia va en la tarjeta
   (`LICENCE.broadcom`). Fecha fija (`SOURCE_DATE_EPOCH`), número de volumen
   fijo y `mkfs.vfat --invariant`: dos construcciones en carpetas distintas
   dan la misma imagen, octeto a octeto.
6. **Pruebas** (`pruebas_qemu.sh` en la 0.0.1; desde la 0.0.2, `pruebas_qemu.py`, sección 1.1; `make pruebas`): QEMU `-M raspi3b` sin
   ventana, `-serial stdio`, dos capturas con `screendump` del monitor (PNG)
   con 5 s de diferencia, y el núcleo de prueba `kernel8-excepcion.img` (lee
   de 0xFFFF000000000000 a los 3 s). Mira el saludo, EL2 → EL1, la placa, la
   memoria, la pantalla, el temporizador, que el reloj avanza (por la serie
   y porque la pantalla cambia), que hay interrupciones y, en la de la
   excepción, el tipo, la clase 0x25 «aborto de datos (mismo nivel)», FAR y
   ELR. **18 bien, 0 mal** (ThinkPad E14, QEMU 8.2.2, gcc 13.3).

Lo que la etapa 0 NO hace: teclado, disco, red, MMU, los otros tres núcleos
(la red y el teclado USB llegan en la 0.0.3: sección 1.2).

### Cómo se construye y se prueba

En el ThinkPad E14 o el PC de Albinyana (en el VPS no se instala nada):

    sudo apt install gcc-aarch64-linux-gnu qemu-system-arm dosfstools mtools
    cd arm
    make                 # construido/kernel8.img
    make pruebas         # QEMU: construido/serie.txt y pantalla-*.png
    make imagen          # construido/Hispa-ARM-<versión>-RPi3.img, .zip y SHA256SUMS

A mano: `qemu-system-aarch64 -M raspi3b -kernel construido/kernel8.img
-serial stdio -display none` (con `-global bcm2835-fb.xres=1920 -global
bcm2835-fb.yres=1080` para ver la pantalla grande).

### Los archivos

| Archivo | Qué es |
|---|---|
| `arranque.S` | la entrada, EL3/EL2 → EL1, pila, BSS, vectores |
| `principal.c` | el arranque en C, la pantalla, el bucle |
| `placa.c` | los datos de la placa, temperatura, frecuencia, el monitor (EDID), reiniciar (etapa 1) |
| `serie.c` | mini-UART y PL011; recibir por interrupción (etapa 1) |
| `consola.c` | la línea con edición e historial (etapa 1) |
| `ordenes.c` | el intérprete de órdenes (etapa 1) |
| `terminal.c` | la zona de la pantalla que repite la consola (etapa 1) |
| `buzon.c` | el buzón de la GPU (canal 8, propiedades) |
| `pantalla.c` | framebuffer, rectángulos y texto UTF-8 |
| `tiempo.c` | temporizador genérico, su interrupción y el LED |
| `excepcion.c` | lo que se dice cuando hay una excepción |
| `dwc2.c`, `usb.c`, `usb.h` | el USB: el controlador DWC2, la enumeración y los concentradores (0.0.3) |
| `lan9514.c`, `cdcecm.c` | la red por USB: el LAN9514 de la placa y CDC-ECM (QEMU) (0.0.3) |
| `teclado.c` | el teclado USB con la distribución española (0.0.3) |
| `red.c`, `dhcp.c`, `tcp.c`, `redpura.c`, `red.h` | la pila IPv4 mínima (0.0.3) |
| `remoto.c`, `cmdline.c` | la consola remota (puerto 2323) y lo de `cmdline.txt` (0.0.3) |
| `charla.c` | los mensajes entre la pantalla y la remota, y el diario de la pantalla (0.0.6) |
| `cmdline.txt` | la dirección fija; la clave la pone Carlos (0.0.3) |
| `pruebas_anfitrion.c`, `herramientas/hispa_remoto.py` | las pruebas en el PC y el cliente de la consola remota (0.0.3) |
| `cadena.c` | memset, memcpy y `formato()` (un printf pequeño) |
| `letra.h`, `haz_letra.py` | la letra de la familia y su tabla Unicode |
| `enlace.ld` | el mapa (0x80000) |
| `config.txt`, `firmware.lst` | lo de la tarjeta y el firmware fijado |
| `haz_imagen.sh`, `pruebas_qemu.py` | la imagen (y su zip) y las pruebas |
| `LEEME.TXT` | lo que lee Carlos (va también en la tarjeta) |

**Todo lo que depende de la placa** está en `hispa.h` (las direcciones),
`serie.c`, `buzon.c`, `placa.c` y `tiempo.c`; lo demás (pantalla, letra,
formato, la consola, las órdenes, el terminal en pantalla, las excepciones
salvo los nombres de los registros) no sabe de qué placa es.

---

## 1.1. La etapa 1 (versión 0.0.2 «de pruebas»): la consola

1. **La serie, por interrupción** (`serie.c`). Qué UART es la consola: en la
   Pi 3B (y la 3B+) con el Bluetooth encendido —lo normal, y lo que deja el
   `config.txt` de Hispa-ARM— la **PL011 va al Bluetooth** y a las patas
   GPIO 14/15 (8 y 10 del conector) va la **mini-UART**: esa es la consola.
   Se decide por la función de las patas (GPFSEL1): ALT5 → mini-UART; ALT0
   (con `dtoverlay=disable-bt`) → PL011; si nadie las ha puesto (lo que se
   vio en la placa), Hispa-ARM las pone a ALT5. Se **escribe en las dos**
   (como en la etapa 0) pero se **recibe solo de la que está en las patas**:
   así lo que pudiera llegar del Bluetooth no entra. La mini-UART avisa por
   la interrupción 29 del controlador de la GPU (0x3F00B200; AUX_MU_IER =
   0x0D: el bit 0 y los 3:2, que según la fe de erratas del BCM2835 hacen
   falta), la PL011 por la 57 (RXIM y RTIM); las dos llegan al núcleo 0 por
   el controlador local (bit 8 de CORE0_IRQ_SOURCE). Lo recibido va a una
   cola de 1 KiB que vacía el bucle. Por si en alguna placa la interrupción
   no llegara (o llegara la de «emisor vacío»), el bucle también **sondea**
   la UART al despertar, y 10.000 avisos seguidos sin nada apagan la
   interrupción de la mini-UART: la consola sigue andando (las pruebas pasan
   igual con la interrupción quitada). RX y TX llevan la **resistencia hacia
   arriba** (GPPUD/GPPUDCLK0): sin cable la pata no flota y no entra basura.
   Si el reloj de la GPU cambia (el turbo), se rehace el divisor de la
   mini-UART (con `enable_uart=1` el firmware lo deja fijo en 250 MHz).
2. **La línea con edición** (`consola.c`): UTF-8 de verdad (las letras son
   puntos de código: el retroceso borra la ñ entera; se descartan las formas
   largas, los suplentes y los octetos sueltos), retroceso (0x7F y 0x08),
   Supr, flechas izquierda/derecha, **historial** de 16 con arriba/abajo
   (también en modo «aplicación», ESC O A), Inicio/Fin, Ctrl+A/E/U/C/L y
   **Tab** para completar la orden. Contesta con lo que entiende cualquier
   terminal (\b y ESC [ n D/C/K) y cabe en 80 columnas con el indicador
   «Hispa-ARM> » para que el cursor no cambie de fila. Los avisos (el calor,
   «Vive» cada minuto sin teclear) salen sin romper la línea a medias.
3. **Las órdenes** (`ordenes.c`), en español, con o sin tildes y en
   mayúsculas o minúsculas: `ayuda`, `placa`, `memoria`, `hora` («encendido
   hace…»; sin reloj con pila), `temperatura`, `frecuencia [máxima|mínima]`,
   `pantalla`, `led [enciende|apaga|parpadea]`, `eco <texto>` (repite el
   texto y sus puntos de código: para probar el teclado español), `limpia`,
   `versión`, `reinicia` (el vigilante: PM_WDOG con la cuenta y PM_RSTC con
   «reinicio completo», con la contraseña 0x5A) y `apaga` (la Pi 3 no puede
   cortarse la corriente: ARM a la mínima, LED apagado, sin interrupciones,
   `wfi`, y el aviso rojo en el sitio del reloj).
4. **La frecuencia** (`placa.c`): el firmware deja el ARM a la mínima; al
   arrancar se pone la **máxima** que dice GET_MAX_CLOCK_RATE con
   SET_CLOCK_RATE (sin saltarse el turbo, para que el firmware suba también
   la tensión). Cada segundo se mira la temperatura: a 80 °C, a la mínima;
   por debajo de 70 °C, otra vez a la máxima (el firmware frena él solo a
   85 °C). La pantalla dice la frecuencia pedida y la **medida**
   (GET_CLOCK_RATE_MEASURED), en verde si es la máxima, y la alimentación con
   todos los bits de GET_THROTTLED. El bucle ya no da vueltas: duerme con
   `wfi` hasta la siguiente interrupción (8 por segundo o una tecla), y así
   la CPU se calienta menos a 1200 MHz.
5. **La resolución del monitor** (`placa.c`, `pantalla.c`): la señal HDMI la
   elige el **firmware al arrancar** (con el EDID del monitor o con
   `hdmi_group`/`hdmi_mode` de `config.txt`) y no se puede cambiar después.
   Antes de pedir el framebuffer se lee GET_PHYSICAL_SIZE (la señal) y
   GET_EDID_BLOCK (el EDID: fabricante, nombre y la resolución preferida,
   del primer «detailed timing»; con su suma comprobada). El framebuffer se
   pide **del tamaño de la señal** (si fuera de otro, la GPU lo escalaría y
   se vería borroso); si no hay señal conocida, del EDID; si no se sabe
   nada, 640 × 480 (la salida segura). Si la señal no es la del monitor, la
   línea «Monitor» sale en rojo y la orden `pantalla` dice qué poner en
   `config.txt` (`hdmi_group=2`, `hdmi_mode=87`, `hdmi_cvt=ancho alto Hz`,
   que ya están escritas, con #). Lo de 640 × 480 de la placa apunta a que el
   firmware no leyó el EDID del LG al arrancar: la 0.0.2 lo dirá.
6. **La pantalla** (`principal.c`, `terminal.c`) sigue con todos los datos de
   la etapa 0 (más «Monitor»), sin pasarse del ancho (a 640 × 480, la letra
   y la banda más pequeñas), y abajo una **zona «Consola»** que repite todo
   lo que sale por la serie (también lo dicho antes de tener pantalla:
   `serie.c` lo guarda y lo repite al conectar), con su cursor: quien no
   tenga cable ve igual el intérprete. Entiende UTF-8, \r, \n, \b y las
   secuencias ESC [ n D/C/K, ESC [ 2 J y ESC [ H.
7. **Pruebas** (`pruebas_qemu.py`, `make pruebas`): como en la placa, la
   mini-UART es la consola (`-serial file:… -serial stdio`), y las órdenes
   se **teclean** por la entrada de QEMU octeto a octeto (en UTF-8, como las
   manda PuTTY con el teclado español). Cada QEMU va en su propia sesión
   (setsid) con `timeout`, y al acabar se mata su grupo (`kill -- -PGID`).
   Cuatro arranques: (1) a 640 × 480, cada orden, la edición (flechas,
   retroceso con 0x7F y 0x08, Supr, Inicio/Fin, historial arriba/abajo,
   ESC O A, Tab, Ctrl+U), **ñ á é í ó ú ü ¿ ¡ € @ \ Ñ ç º ª** por `eco`
   (con sus puntos de código), el retroceso sobre la ñ, las flechas sobre
   letras con tilde, que se descarta lo que no es UTF-8, que la zona de la
   consola cambia en la captura, `apaga` y que lo mismo sale por la PL011;
   (2) a 1920 × 1080 (`-global bcm2835-fb.xres/yres`): la pantalla a la
   señal y el reloj avanza; (3) `reinicia` (QEMU, con `-no-reboot`, se
   cierra); (4) la excepción. **77 bien, 0 mal** (PC de Albinyana, QEMU
   10.2.1, gcc 15.2). Lo que QEMU no tiene (el EDID, cambiar de verdad la
   frecuencia, la temperatura) se prueba en la placa.

---

## 1.2. La red (versión 0.0.3 «de pruebas»): la etapa 4, adelantada

Lo pidió Carlos el 21/12: «añade compatibilidad de red y te conectas a ella».
Se adelanta la **etapa 4** (USB + red) a la 2 y la 3, como **capa de la
placa** en C y ensamblador aarch64, pensada para que la llame el núcleo de
la etapa 3 (todo por sondeo, sin hilos ni memoria dinámica).

1. **El USB** (`dwc2.c`, `usb.c`, `usb.h`). El DWC2 (0x3F980000) se enciende
   por el buzón (SET_POWER_STATE, aparato 3), se reinicia, se fuerza a
   **modo anfitrión**, se reparten sus colas y se usa con **DMA de búfer**
   (direcciones de bus `| 0xC0000000`; sin caché de datos no hay que
   limpiar nada) y **por sondeo**: el canal 0 hace lo que espera (control y
   granel de salida) y otros se dejan armados (canal 1: recibir de la red;
   canal 2: el teclado). Transferencias de control, granel e interrupción;
   **divididas** (SSPLIT/CSPLIT, repitiendo con NYET) para lo de velocidad
   completa o baja detrás de un concentrador de alta (el teclado en los USB
   de la Pi). La enumeración es genérica (descriptores, SET_ADDRESS, elegir
   la configuración que se sepa atender, SET_CONFIGURATION) y los
   **concentradores** se atienden (encender y reiniciar puertos,
   GET_PORT_STATUS, y cada 2 s lo que se enchufa o se quita). La orden `usb`
   lo lista. El bucle duerme con `wfe` y el **flujo de eventos** del
   temporizador (CNTKCTL_EL1, ~0,85 ms): sondea unas mil veces por segundo
   sin dar vueltas a lo loco.
2. **La red del LAN9514** (`lan9514.c`, 0424:EC00): registros por las
   peticiones del fabricante (0xA0/0xA1), reinicio, la **MAC del firmware**
   (GET_BOARD_MAC_ADDRESS) puesta en ADDRL/ADDRH, el PHY por MII (reinicio,
   anunciar 10/100, negociar; cada segundo el enlace y el dúplex en
   MAC_CR), y las tramas con sus cabeceras: «TX Command A/B» delante al
   mandar; al recibir, un pedido de 16 KiB con varias tramas, cada una con
   su palabra de estado y alineadas a 4 (`redpura.c`). Para QEMU (que **no
   emula el LAN9514**) y los adaptadores ECM: `cdcecm.c` (CDC-ECM: la MAC del
   texto iMACAddress, SET_INTERFACE a la variante 1, el filtro de paquetes).
3. **La pila IPv4** (`red.c`, `dhcp.c`, `tcp.c`, `redpura.c`): Ethernet, ARP
   (caché de 8 y un paquete esperando respuesta; ARP «gratuito» al poner la
   dirección), IP (sin trozos), ICMP (contesta al ping; orden `ping`), UDP,
   **DHCP** (DISCOVER/OFFER/REQUEST/ACK, renovar a la mitad) y **dirección
   fija** con `hispa.ip=192.168.1.30/24 hispa.puerta=192.168.1.1` en
   `cmdline.txt` (si está, no se hace DHCP: es lo que lleva la imagen, la
   red de Carlos), y **TCP de servidor** (3 conexiones; SYN+ACK con la MSS,
   en orden o se tira, anillo de 16 KiB para mandar, repetición de 1 s
   doblándose hasta 8 veces, la ventana a cero, el cierre completo con
   TIME_WAIT de 2 s, RST a lo demás). **No hay una pila de red en C que
   reutilizar** en el repositorio: la de Hispa-64 (`ip64.cas`, `tcp64.cas`,
   `usbred64.cas`) y la de Hispa-Pentium están en Castel x86; se ha cogido
   **solo su diseño**. Nada de lwIP ni de Linux/BSD.
4. **La consola remota** (`remoto.c`), puerto **2323**: el mismo intérprete
   (`consola.c` tiene ahora varias consolas, cada una con su línea, su
   historial y su salida), líneas UTF-8, y las negociaciones de telnet
   rechazadas (WONT/DONT). **No es SSH** (etapa 5): va sin cifrar y por eso
   solo se abre con `hispa.clave=` (8 a 64 letras) en `cmdline.txt` —sin
   clave, ni contesta—, solo acepta la misma subred y las privadas de RFC
   1918, compara la clave en tiempo constante, **frena** tras 3 fallos (5 s,
   10, 20… hasta 5 min), una sola sesión, se corta tras 10 min sin teclear,
   y lo que se ejecuta desde la red se apunta en la serie y la pantalla.
   `cmdline.txt` se lee por el buzón (GET_COMMAND_LINE) o, si no, del árbol
   de dispositivos (`/chosen/bootargs`): por eso la imagen lleva ya los
   `bcm2710-rpi-3-b*.dtb` (descargados con su suma, como el firmware). La
   línea entera nunca se escribe (lleva la clave y la MAC). El cliente para
   conectarse: `arm/herramientas/hispa_remoto.py` (Python estándar; la clave
   de `HISPA_CLAVE` o de un fichero, nunca en la línea de órdenes).
5. **La pantalla**: líneas «Red» (IP, de dónde sale, velocidad, la MAC con
   solo los 2 últimos octetos; «SIN CABLE» en rojo) y «Consola remota»
   (abierta, cerrada y por qué, quién está). La MAC entera solo con
   `red completa`.
6. **Un teclado USB** (`teclado.c`, HID en modo de arranque) escribe en la
   consola de la pantalla con la **distribución española** (teclas muertas
   para las tildes, AltGr, Bloq Mayús, repetición): consola sin cable serie.
7. **Pruebas**: `pruebas_anfitrion.c` (48: la suma de IP, la red local, la
   clave, cmdline.txt, el DTB, la cabecera del LAN9514, telnet) y
   `pruebas_qemu.py` con cuatro arranques más: (5) `-device usb-net` y
   `usb-kbd` detrás del concentrador de QEMU, DHCP contra la red de
   usuario, ping a la puerta, el teclado español por `sendkey`, la consola
   remota por `hostfwd` (clave buena, malas, el freno que crece, una sola
   sesión, telnet, UTF-8, inactividad) y `hispa_remoto.py`; (6) sin clave
   (no abre) y con dirección fija; (7) una clave corta, con `-dtb`; (8) una
   red local «de pega» por `-netdev dgram` con tramas crudas: ARP, el ping
   que llega y SYN desde la red local (SYN+ACK) y desde fuera (RST).
   Las 77 de la etapa 1 siguen bien.
8. **Un fallo de antes, arreglado**: `formato()` (cadena.c) no evaluaba el
   argumento de `PON` al recortar un texto que no cabía, y el bucle no
   acababa (salía al escribir la MAC tapada en 24 octetos). Y las
   excepciones dicen ahora también LR y SP.

**De dónde sale cada cosa** (sala limpia): el DWC2, de los registros que
publican Intel (Cyclone V HPS TRM, «USB 2.0 OTG Controller») y Rockchip
(RK3288 TRM): el manual de Synopsys no es público, y lo que no viene ahí
(que el DMA de búfer repite solo los NAK de granel; el tamaño de las colas)
es conocimiento general, sin mirar Linux, USPi ni Circle; el LAN9514, de las
hojas de datos públicas de Microchip (LAN9514 y LAN9500/LAN9500A); USB 2.0
(capítulos 9 y 11), HID 1.11 y sus tablas de usos, CDC 1.2/ECM; las RFC (826,
791, 792, 768, 793, 1122, 6298, 2131, 2132, 1918, 1071, 854/855, 5227, 6528);
el buzón, la documentación pública de Raspberry Pi; el DTB, la
especificación Devicetree v0.4; el flujo de eventos, el manual de
arquitectura ARMv8-A.

**Lo que no se ha probado en la placa** (QEMU no lo emula): el LAN9514
entero (su reinicio, el PHY, las cabeceras de verdad, el enlace), las
divididas (el teclado detrás del concentrador de alta), el DWC2 de verdad
(el PHY se deja como lo deja el firmware) y que el firmware pase
`cmdline.txt` por el buzón con los `.dtb` en la tarjeta.

## 1.3. La 0.0.4 «de pruebas»: el USB en la placa de verdad y su diagnóstico

**Lo que pasó** (21/12): en la Pi 3B real la 0.0.3 no enumeró **nada** del
USB: ni el LAN9514 (que es el concentrador que está siempre en el puerto
raíz), ni un teclado, ni un adaptador USB-Ethernet. En QEMU, 148 de 148:
QEMU no emula el PHY, ni los tiempos, ni el puente AXI del DWC2 de Broadcom.
Sin USB no hay teclado ni red para preguntarle nada a la placa, así que la
0.0.4 hace dos cosas: arregla los sospechosos y **hace que la pantalla lo
cuente**.

1. **Los sospechosos, arreglados** (`dwc2.c`, `usb.c`):
   - **GAHBCFG**. La 0.0.3 escribía DMA + «ráfagas INCR4» (0x26), que es lo
     que dicen los manuales de Intel y de Rockchip. Pero en el BCM283x ese
     campo (bits 4:1) **no es el de Synopsys**: Broadcom lo cambió (bit 4:
     esperar a que acaben las escrituras AXI antes de dar el canal por
     parado; bits 3:1: la ráfaga AXI máxima). Ahora se escribe 0x30. **Con
     franqueza: esto no sale de los manuales públicos**; se sabe solo
     porque es el valor que usan públicamente Linux (parámetro de plataforma
     del bcm2835: 0x10) y Circle/USPi. Se ha usado el dato (un valor de
     registro), no su código.
   - **El PHY ya no se deja «como lo deje el firmware»** (al arrancar de la
     tarjeta, el firmware de la Pi 3B no toca el USB): se elige UTMI+ con
     el ancho que dice GHWCFG4 (8 bits en la Pi), PHYSel, ULPI_UTMI_Sel y
     USBTrdTim, antes del reinicio del núcleo (manuales de Intel/Rockchip).
   - **La primera lectura del descriptor** solo se repetía si llegaban
     menos de 8 octetos; si llegaban 8 que no eran un descriptor (lo que
     pasa si el canal se da por parado antes de que el DMA escriba), se
     daba el aparato por muerto. Ahora se repite, y el diario enseña los 8
     octetos.
   - Tiempos más holgados (100 ms tras el reinicio del núcleo y tras forzar
     el modo anfitrión, esperando a GINTSTS.CurMod; 30 ms tras el reinicio
     del puerto), paquete inicial del extremo 0 de **64** en alta velocidad
     (USB 2.0, 5.5.3), **PING** (HCTSIZ.DoPng) al repetir salidas de alta
     frenadas con NAK/NYET, y lo que queda de una salida a medias se cuenta
     por los paquetes aceptados.
   - **Variantes**: como no se puede saber cuál era el fallo sin la placa,
     `usb_inicia` prueba hasta 4 formas de poner en marcha el DWC2 (A: PHY
     elegido + GAHBCFG 0x30; B: PHY como esté + 0x30; C: PHY elegido + 0x26,
     lo de la 0.0.3; D: PHY elegido + DMA sin ráfagas) hasta que el aparato
     del puerto raíz conteste. La letra que funciona sale en la pantalla.
   - LAN9514: el bit BIR de HW_CFG estaba al revés (1 = NAK con la cola
     vacía; 0 = paquete de largo cero); valía con los dos, pero ahora es lo
     que dice el comentario.
2. **El diario del USB** (`usb_anota`): cada paso numerado con los valores
   de los registros (1 la respuesta del buzón; 2 GSNPSID y GHWCFG1-4; 3
   GUSBCFG/GAHBCFG/GOTGCTL/HPRT como estaban; 4 el intento y el reinicio; 5
   el modo anfitrión y lo que tarda; 6 las colas, HCFG, HFIR; 7 HPRT antes y
   después de dar corriente; 8 la conexión, HPRT en el reinicio y después,
   la velocidad), cada aparato enumerado y cada **fallo de una transferencia
   de control** (línea «!»: aparato, los 8 octetos del SETUP, la fase
   —SETUP, DATOS, ESTADO—, TIEMPO o FALLO, y HCINT, HCCHAR, HCTSIZ y HPRT
   del canal; los 8 primeros). Sale por la serie («USB: …»), con la orden
   `usb` (con los registros de ese momento) y **en la pantalla**:
   - una línea «USB:» con el paso por el que va mientras arranca y luego el
     resumen (versión del núcleo, la variante, los VID:PID encontrados);
   - si no hay red **ni** teclado USB, en el sitio de los datos sale
     «DIAGNÓSTICO DEL USB: haga una FOTO…» con el diario entero (si no cabe,
     con la letra pequeña; si tampoco, tapando la zona de la consola), y el
     reloj debajo. Se quita solo si aparece una red o un teclado.
3. **Más de una tarjeta de red y en caliente** (`red.c`, `cdcecm.c`): cada
   pedido armado tiene su canal (LAN9514 el 1, teclado el 2, CDC-ECM el 3:
   antes los dos de red usaban el 1); la red arranca también si la tarjeta
   llega con la placa ya en marcha (un adaptador CDC-ECM, como el RTL8153
   en su configuración 2, detrás de su concentrador y del del LAN9514); y
   se usa la que tenga cable (sabido > supuesto > sin cable).
4. **Pruebas**: `pruebas_qemu.py` comprueba el diario (también sin nada en
   el USB: «EL USB NO VA: nada en el puerto raíz» y el segundo intento) y un
   arranque nuevo (9): concentrador vacío → el diagnóstico en la pantalla →
   `device_add usb-net` en caliente → DHCP, ping y la pantalla de siempre.

**Sigue sin probar en la placa**: todo lo anterior (QEMU acepta las cuatro
variantes), el LAN9514 y las divididas. La foto de la pantalla dirá.

## 1.4. La 0.0.5 «de pruebas»: el paso 1 (el buzón) en la placa de verdad

**Lo que dijo la foto de la 0.0.4** en la Pi 3B: «1 buzón (encender): -1
palabras, aparato 3, estado 0x3: NO CONTESTA» y ahí se quedaba, sin leer
siquiera GSNPSID. Lo demás del buzón iba en ese mismo arranque (frecuencia,
HDMI, GET_COMMAND_LINE, el LED).

- **La causa** (`buzon.c`): la espera a la GPU se contaba en **vueltas**
  (2 000 000 leyendo el estado), no en tiempo. Con el ARM a 1200 MHz son
  unas décimas de segundo: bastan para todas las peticiones menos para
  SET_POWER_STATE del USB con «esperar», que es la única en la que el
  firmware tarda (espera a que la corriente esté estable). Se daba por no
  contestada (-1, y el «0x3» era lo enviado, sin tocar) y `dwc2_inicia`
  abandonaba. En QEMU la respuesta es instantánea. Además, la respuesta
  tardía se quedaba en el buzón para la llamada siguiente.
- **El arreglo**: la espera es **por el reloj** (3 s); antes de cada
  petición se tira lo que hubiera quedado sin leer; y `buzon_ultimo()` dice
  por qué falló una llamada (no contesta a tiempo / contesta con error y su
  código / contesta pero no a esa etiqueta) y cuánto tardó.
- **Y no se abandona por el buzón**: si la respuesta es rara se prueba sin
  «esperar» (1b), se pregunta el estado (GET_POWER_STATE) y la espera
  recomendada (GET_TIMING) (1c), y **manda el núcleo**: si GSNPSID empieza
  por 4F54, está encendido y se sigue (1d). El diario dice las dos cosas.
- De paso (A-1 de la auditoría de Claude 1): el margen de `a_utf8`
  (`consola.c`) escrito como «k + 4 > tam - 1» (con el búfer de MAXL*4+1 que
  ya tenía, la línea de 66 letras de 4 octetos cabe entera).

Todo lo de la 1.3 (GAHBCFG, el PHY, las variantes…) sigue **sin probar en la
placa**: la 0.0.4 no llegó a ello.

(La 0.0.5 **funcionó en la Pi 3B**: USB DWC2, LAN9514, IP fija
192.168.1.30, teclado USB español y la consola remota con su clave.)

## 1.5. La 0.0.6 «de pruebas»: hablar en los dos sentidos

Con la 0.0.5, Carlos ve en la pantalla lo que Claude manda por la consola
remota («Remota (…)> …»), pero Claude no ve lo que Carlos escribe con el
teclado de la Pi. La 0.0.6 (`charla.c`, nuevo) lo arregla con tres órdenes,
que valen desde las dos consolas:

- **`mensaje <texto>`** (o **`msg`**). Desde la pantalla, si hay alguien en
  la remota le llega al momento un recuadro «MENSAJE DE LA PANTALLA»; si no,
  se guarda y al entrar la remota dice «Hay N mensajes de la pantalla sin
  leer». Desde la remota, el recuadro «MENSAJE DE CLAUDE (IP)» sale en la
  pantalla de la Pi (sin romper la línea que Carlos esté escribiendo). El
  texto va tal cual (mayúsculas, tildes, espacios: `ordenes.c` guarda la
  línea cruda antes de partirla y normalizarla), en UTF-8 y sin controles
  (C0, DEL y C1: ni ESC ni U+0085 llegan a la pantalla), hasta 200 octetos
  (la línea de la consola da 58 letras detrás de «mensaje »). **Nunca se
  ejecuta**: solo se pinta. El mensaje de la remota no se apunta además como
  «Remota (…)> mensaje …» (ya sale en su recuadro).
- **`mensajes`**: el buzón (un anillo de 32 en memoria) de las dos partes,
  con «hace HH:MM:SS» y el origen («pantalla» o «red (IP)»). Leerlo desde la
  remota marca como leídos los de la pantalla.
- **`diario [N]`**: las N últimas (30; hasta 200) líneas de lo que ha pasado
  en la consola **de la pantalla**: lo escrito (con el indicador), lo que
  contestó cada orden y los avisos (las conexiones, las órdenes remotas, los
  mensajes). Un anillo de 200 líneas de hasta 160 octetos. Lo contestado se
  recoge en `con_letra` mientras una orden de la pantalla se ejecuta, sin
  las secuencias ESC ni \r ni \b; «diario» y «mensajes» no se apuntan a sí
  mismos, y el «Vive: …» de cada minuto tampoco (`consola_aviso_crudo`).
  **La clave no se guarda nunca**: si aparece en una línea (porque Carlos la
  teclee en la pantalla), `remoto_tapa_clave` la cambia por «clave» antes de
  guardarla, en el diario y en el buzón. La línea de arranque (cmdline.txt)
  no se escribe entera en ningún sitio.

**Destacado sin depender del color** (Carlos es daltónico): el recuadro
lleva marco (+-|, en ASCII: la letra 8x16 de la familia no trae las de caja), el título en MAYÚSCULAS y va en **vídeo inverso**
(`ESC [ 7 m`; `terminal.c` aprende ese SGR y `ESC [ 0 m`/`27 m`, con un
atributo por celda): la tinta de la consola (200, 215, 235) de fondo y el
fondo (6, 10, 18) de letra, un contraste de **13,6:1** (WCAG AAA; es por
luminancia, así que vale igual con cualquier daltonismo). Las mismas
secuencias las entienden PuTTY, `nc` en un terminal y `hispa_remoto.py`.

**`hispa_remoto.py`**: `--mensajes` (los lee y sale), `--mensaje TEXTO`
(manda uno; comprueba que cabe), y en modo interactivo los mensajes de la
pantalla llegan al momento, con un pitido (y, al entrar, los sin leer).

Las pruebas (`pruebas_qemu.py`): en la 1, «mensajes», «msg» (con sus
espacios y tildes), «diario N» y que el diario no se apunta a sí mismo; en
la 5, el mensaje en los dos sentidos, los sin leer al entrar, el recuadro en
vídeo inverso medido en la captura (puntos de la tinta de fondo), el
contraste, que el control C1 no llega, «diario» desde la remota con la clave
tecleada en la pantalla (sale «clave») y `hispa_remoto.py --mensaje/--mensajes`.

**Y los arreglos de la red de la auditoría de Claude 1** (en commits aparte):

- **H-1** (`remoto.c`): `vacia_salida()` esperaba hasta ~10 s a que la otra
  punta abriera la ventana, también con el saludo antes de la clave: quien
  anunciara ventana 0 congelaba pantalla, serie y vigilancia del calor.
  Ahora, antes de la clave nunca espera; dentro, como mucho 300 ms **sin
  avance**; lo que no cabe se queda en `salida[]` para la vuelta siguiente
  y, si en 15 s no sale nada, la sesión se corta (RST). Prueba: 150 «usb»
  con SO_RCVBUF de 1 KiB sin leer; «hora» por la serie sigue contestando.
- **H-2** (`dhcp.c`, `redpura.c`): `mascara_valida()` (seguida, de /16 a
  /30; si no, /24) y `ip_permitida(…, fija)`: la misma subred solo cuenta
  sin ser privada si la dirección se puso a mano (`hispa.ip=`).
- **H-3** (`tcp.c`): una conexión a medias (SYN_RECIBIDO) dura 10 s, no
  ~4 min. Prueba en la red «de pega»: llenas, RST; a los 11 s, SYN+ACK.
- **H-4** (`tcp.c`, `remoto.c`): la ventana anunciada es lo que de verdad
  cabe en `entrada[]` (`TcpServidor.libre`), solo se confirma lo que se
  guarda y `tcp_ventana()` la reabre al leer. Prueba: 300 órdenes de golpe
  (2100 octetos), las 300 contestadas.
- **H-5** (`redpura.c`, `remoto.c`): al conectar, IAC WILL ECHO y WILL SGA,
  y su DO se da por aceptado: un telnet de verdad no enseña la clave. Se
  mantiene tras la clave (la consola repite cada letra; con WONT ECHO el
  telnet repetiría también). `hispa_remoto.py` quita esas negociaciones;
  con `nc` o PuTTY «Raw» salen un par de octetos raros al principio.
- H-6 y H-7: quedan como notas de la auditoría, sin tocar.

---

## 2. Una nota importante: el núcleo de Hispa-64 está en Castel

El núcleo de Hispa-64 (`castel/nucleo64/`, unas 94 piezas y 75.000 líneas) está
escrito en **Castel**, el lenguaje de la casa, y `ccastel.py`/CASTEL64 solo
generan **x86-64** (con bloques de ensamblador x86 dentro). Lo que está en C
son los **programas** (sobre musl, con las llamadas al sistema de Linux
x86-64: `modelo linux64`), la oficina, el navegador y lo de Hispa-Servidor
(SERVICIO, HORAD, SSHD, TLS 1.3, el Panel).

Por eso la etapa 0 está en **C y ensamblador aarch64**: es el arranque y lo
que hace falta para ver la placa; no hay generador aarch64 de Castel todavía.
Para la etapa 3 hay dos caminos, y se recomienda el primero:

- **(A) Castel genera aarch64** (un `Gen-A64` en `ccastel.py` y en CASTEL64,
  como se hizo el de 64 bits: registros x0–x30, llamadas AAPCS64, `eret` en
  las funciones de excepción, `modelo hispaarm`), y el núcleo de Hispa-64 se
  parte en **lo común** (VFS, FAT, ext4, procesos, planificador, tuberías,
  TCP/IP, USB de alto nivel…, que no tocan el procesador) y **lo de cada
  arquitectura** (arranque, MMU, interrupciones, cambio de contexto,
  `syscall`/`svc`, temporizador, E/S de puertos). Así sigue siendo un solo
  núcleo, en Castel, como quiere la familia, y RISC-V sería otro generador
  más (sección 6).
- **(B) Reescribir el núcleo en C para ARM.** Más rápido de empezar, pero son
  dos núcleos que mantener: no se recomienda.

Mientras tanto, lo de la etapa 0 se queda como la **capa de la placa** de
Hispa-ARM (arranque, serie, buzón, LED), que en (A) se llamará desde Castel.

---

## 3. Las etapas (con Hispa-Server-ARM delante)

Un servidor no necesita pantalla ni teclado al principio: **consola por la
serie primero y por SSH después**. Por eso **la red va antes que el teclado**.

| Etapa | Qué | Cómo se ve funcionar |
|---|---|---|
| **0** | **El arranque** (hecho, 0.0.1; bien en la placa el 21/12) | pantalla con datos, reloj, LED, serie |
| **1** | **Consola por la serie** con el intérprete de órdenes (hecho, 0.0.2; sección 1.1): leer de la UART con su interrupción (la mini-UART en la Pi 3B, por el controlador de la GPU, 0x3F00B200), una línea con edición, órdenes (`ayuda`, `placa`, `memoria`, `hora`, `reinicia` por el vigilante PM_RSTC…); y el ARM a 1200 MHz y la pantalla a la resolución del monitor | se escribe por el cable USB-serie de 3,3 V y contesta; la pantalla lo repite |
| **2** | **La tarjeta SD** (SDHOST, el lector que usa el firmware, y EMMC/SDHCI, el de SDIO del Wi-Fi) y **FAT** (y ext después); leer `config.txt` y los archivos de la propia tarjeta | lista los archivos de la tarjeta |
| **3** | **El núcleo de Hispa-64 en aarch64** (camino A de la sección 2): MMU con tablas de 4 KiB y el núcleo en la mitad alta, cachés, excepciones de EL0, `svc` con las llamadas de Linux para aarch64 (las de asm-generic: otros números que x86-64), planificador, **los 4 núcleos** (despertarlos por las «spin tables» 0xD8/0xE0/0xE8/0xF0 que deja el armstub), musl y los programas de Hispa-64 compilados para aarch64 | ORDENES de Hispa-64 por la serie, programas en EL0 |
| **4** | **USB (DWC2) y la red por el LAN9514** (el Ethernet de la 3B va por USB). **Adelantada en la 0.0.3** (sección 1.2) como capa de la placa: el DWC2 con divididas, los concentradores, el LAN9514, CDC-ECM, un teclado USB español, IPv4 mínima (ARP, ICMP, UDP, DHCP o fija, TCP de servidor) y la **consola remota** (puerto 2323, con clave). Falta: el LAN7515 de la 3B+, y con el núcleo de la etapa 3, la **pila de red de Hispa-64** (TCP completo, DNS, IPv6) | ping, DHCP, la consola remota; luego `curl https://hispados.es/` |
| **5** | **SSHD, HTTPS y el Panel** de Hispa-Servidor: Hispa-Server-ARM | entrar por SSH; el Panel en https://…:8443 |
| después | **El escritorio** (sección 4) y **el Wi-Fi** (brcmfmac por SDIO, con su firmware de Cypress/Infineon descargado al construir, como el de la GPU: no entra en el repositorio) | |

### Hispa-Server-ARM

La idea de Carlos (17/12): un **Hispa-Servidor en la Raspberry**, encendido
siempre, que gasta 3-5 W. Lo que se puede **reutilizar tal cual** (ramas
`hispa64-servidor` y las fusionadas; `docs/64/SERVIDOR.md`; memoria
hispa-servidor-plan): todo lo que es **programa en C sobre musl**, que solo
hay que **recompilar para aarch64** (musl ya sabe aarch64):

- el gestor de servicios **SERVICIO** (`servicio.c`), **HORAD** (SNTP,
  `horad.c`), **SSHD** con kex híbrido mlkem768x25519 y privsep, **SFTPD**,
  **CRON**, **TLS 1.3 propio** con X25519MLKEM768, la **doble firma**
  Ed25519 + ML-DSA-65 de las actualizaciones, **SEGURIDAD**/Escudo (las
  reglas), el **Panel Hispa** (`panel/`, C + HTML/CSS) y su ayudante;
- los paquetes de la pila web (nginx, OpenSSL, PHP-FPM, MariaDB, acme.sh):
  se construyen igual, con la cadena cruzada aarch64;
- los guiones de pruebas (`pruebas_servidor.sh`), adaptando cómo se arranca
  (QEMU `-M raspi3b` tiene el DWC2 y se le puede poner `-device usb-net`,
  que no es el LAN9514 pero sirve para la pila; el LAN9514, en la Pi de
  verdad).

Lo que **hay que portar** (está en el núcleo, en Castel x86-64):

- lo de cada arquitectura del núcleo (camino A): MMU, excepciones, cambio de
  contexto, `svc`, temporizador, los 4 núcleos;
- las **llamadas al sistema** con los números de aarch64 (asm-generic: no hay
  `open`, sí `openat`; `clone` con otro orden de argumentos…) y el vDSO;
- los **controladores**: DWC2 + LAN9514 (nuevos; el LAN7515 de la 3B+, después), la SD (nueva), la serie de
  la Pi (de la etapa 0/1); el cortafuegos, TCP/IP y los vetos de SSHD son
  código común y pasan con el núcleo;
- la **hora**: la Pi no tiene reloj con pila: HORAD al arrancar es
  obligatorio (y mientras no haya hora, lo que dependa de certificados
  espera); la **entropía**: el generador de la Pi (RNG200, 0x3F104000) para
  las claves de SSH y TLS;
- la **imagen**: en vez de ISO y GRUB, la micro-SD (FAT de arranque con el
  firmware + la partición del sistema), y ACTUALIZAR con dos copias del
  núcleo (`kernel8.img` y otra, eligiendo con `config.txt` o `tryboot`).

---

## 4. El escritorio (en paralelo con el servidor, tras la etapa 3)

Lo dijo Carlos: «una vez tengamos el núcleo estable, empezar con la parte del
escritorio». Con la **etapa 3** acabada (el núcleo de Hispa-64 en aarch64,
estable) se abren **dos líneas a la vez** sobre el mismo núcleo:

- **Servidor**: etapas 4 y 5 de arriba (USB + red + SSH + Panel).
- **Escritorio**: el framebuffer ya está desde la etapa 0 (el del buzón,
  32 bits, a la resolución del monitor); falta el **USB HID** (teclado y
  ratón por el DWC2: comparte la base del USB con la red), con el **teclado
  español comprobado** (ñ, \, @), y luego el **compositor** y los
  **programas de Hispa-64** (el escritorio, el Explorador, la oficina, el
  navegador) compilados para aarch64. Con 1 GB y la GPU sin controlador 3D,
  todo por software: lo ligero primero.

---

## 5. Lo que hay que tener en cuenta con la Pi

- **El firmware no es nuestro.** `bootcode.bin`, `start.elf` y `fixup.dat` son
  de Broadcom; se descargan con su suma, nunca entran en el repositorio. Lo
  mismo el firmware del Wi-Fi.
- **La fuente**: con menos de 5 V 2,5 A la Pi se frena y hace cosas raras;
  la pantalla lo dice («Alimentación»).
- **Sin reloj con pila** (sección 3) y **sin BIOS ni ACPI**: lo que en x86
  dice ACPI, aquí lo dice el árbol de dispositivos (DTB, que el firmware deja
  en x0 al saltar) o se sabe por la placa. Para llevarlo a otras placas
  (Pi 4/5, otras ARM), leer el DTB será lo normal desde la etapa 3.
- **La frecuencia**: el firmware arranca el ARM a la mínima (600 MHz en la
  3B) y no la sube solo; la sube Hispa-ARM (sección 1.1). Si la fuente es
  floja, el firmware la frena y GET_THROTTLED lo dice.
- **La señal HDMI** la elige el firmware al arrancar y no se cambia después:
  la resolución se arregla en `config.txt` (sección 1.1).
- **La consola serie** es la mini-UART (la PL011 es del Bluetooth), que va
  con el reloj de la GPU: `enable_uart=1` siempre en `config.txt`.
- **Sin MMU, la memoria es de «dispositivo»**: nada de accesos desalineados
  (`-mstrict-align`) ni de instrucciones exclusivas (`ldxr`/`stxr`) hasta la
  etapa 3.
- SOMA (MIT) arranca en la Raspberry Pi 5: se puede **leer** de referencia
  (fuera del repositorio), nunca copiar. LiberNT (GPL-3): nada.

---

## 6. RISC-V: el código, portable

Carlos (13/12): «no podemos perder de vista los procesadores RISC-V». Por eso,
desde la etapa 0:

- lo de la placa y el procesador, **separado** (`hispa.h`, `arranque.S`,
  `serie.c`, `buzon.c`, `tiempo.c`); lo común (pantalla, letra, formato) no
  sabe de ARM;
- tipos con tamaño (`u32`, `u64`, `usize`), nada de suponer el orden de los
  octetos más allá de «pequeño» (ARM y RISC-V lo son);
- el camino A de la sección 2 (un generador de Castel por arquitectura y el
  núcleo partido en común + arquitectura) es el mismo para **riscv64**: el
  desarrollo empezaría en QEMU `-M virt` (riscv64, con OpenSBI y su UART
  16550 y su framebuffer ramfb), y la placa de verdad cuando Carlos tenga
  una en el taller (VisionFive 2, Milk-V, Orange Pi RV2).
