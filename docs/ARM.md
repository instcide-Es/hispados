# Hispa-ARM — la gama ARM de la familia Hispa-DOS

*17/12/2026; etapa 1 y la red (0.0.3) y el diagnóstico del USB (0.0.4 y 0.0.5) y los mensajes (0.0.6), 21/12/2026; la carga por red firmada (0.0.7), 22/12/2026; el USB, más firme (0.0.8), 26/12/2026. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.*

Hispa-ARM es el miembro ARM de 64 bits (aarch64) de la familia Hispa-DOS:
8086 → 386 → 486 → Pentium → Hispa-64 → **Hispa-ARM**. La placa del taller es
una **Raspberry Pi 3 Model B** (rev. 1.2, Sony UK, código a02082: BCM2837,
4 × Cortex-A53 a 1,2 GHz, 1 GB, Ethernet de 100 Mbit por el **LAN9514** del
USB, Wi-Fi/BT, micro-SD). Es la misma que emula QEMU (`-M raspi3b`). La 3B+
(BCM2837B0 a 1,4 GHz, Ethernet LAN7515) ya no está en el taller, pero el
código la sigue reconociendo (el LED en la GPIO 29, el nombre del chip).

Hispa-ARM tiene **dos líneas sobre un mismo núcleo** (decidido el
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
la sube) y la pantalla a **640 × 480** en el monitor de pruebas (y una línea larga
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
   ELR. **18 bien, 0 mal** (un PC con Linux, QEMU 8.2.2, gcc 13.3).

Lo que la etapa 0 NO hace: teclado, disco, red, MMU, los otros tres núcleos
(la red y el teclado USB llegan en la 0.0.3: sección 1.2).

### Cómo se construye y se prueba

En un PC con Linux (Ubuntu o parecido):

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
| `actualiza.c`, `actualiza.h` | la carga por red firmada: recibir, comprobar, el vigilante, el salto en caliente y «en prueba» (0.0.7) |
| `claves.c` | las dos claves públicas, juntas detrás de su marca (las de `claves_placa.h`, o las de pruebas en los núcleos de QEMU) (0.0.7) |
| `paquete.c` | lo de la carga que no toca el hierro: la cabecera, el sello, el bloque de traspaso, el mapa (0.0.7) |
| `firma.c`, `firma.h` | SHA-512 y la comprobación de Ed25519 (0.0.7) |
| `usbpura.c` | lo del USB que no toca el hierro: descriptores, extremos y tamaños de paquete (0.0.7) |
| `version.h` | la versión, la **serie** y el protocolo de traspaso (0.0.7) |
| `claves_placa.h` | **las dos claves públicas de verdad** (a cero en el repositorio; lo escribe `tools/arm_clave.py incrusta`) (0.0.7) |
| `pruebas/` | las claves **de pruebas** (con sus privadas, a la vista: solo QEMU) y los vectores de la RFC 8032 (0.0.7) |
| `series_firmadas.txt` | cada serie firmada con la clave de verdad (0.0.7) |
| `pruebas_firma.c`, `pruebas_firma.py`, `pruebas_herramientas.py` | las pruebas de la firma y de las herramientas en el PC (0.0.7) |
| `../tools/arm_clave.py`, `../tools/arm_paquete.py` | incrustar las claves públicas; armar el paquete, lo que se firma fuera y pegar la firma (0.0.7) |
| `cmdline.txt` | la dirección fija; la clave la pone quien la use (0.0.3) |
| `pruebas_anfitrion.c`, `herramientas/hispa_remoto.py` | las pruebas en el PC y el cliente de la consola remota (0.0.3) |
| `cadena.c` | memset, memcpy y `formato()` (un printf pequeño) |
| `letra.h`, `haz_letra.py` | la letra de la familia y su tabla Unicode |
| `enlace.ld` | el mapa (0x80000) |
| `config.txt`, `firmware.lst` | lo de la tarjeta y el firmware fijado |
| `haz_imagen.sh`, `pruebas_qemu.py` | la imagen (y su zip) y las pruebas |
| `LEEME.TXT` | lo que lee quien la graba (va también en la tarjeta) |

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
   cierra); (4) la excepción. **77 bien, 0 mal** (un PC con Linux, QEMU
   10.2.1, gcc 15.2). Lo que QEMU no tiene (el EDID, cambiar de verdad la
   frecuencia, la temperatura) se prueba en la placa.

---

## 1.2. La red (versión 0.0.3 «de pruebas»): la etapa 4, adelantada

Decidido el 21/12: compatibilidad de red y conexión a la Pi por la red.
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
   red de pruebas), y **TCP de servidor** (3 conexiones; SYN+ACK con la MSS,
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
- De paso (A-1 de la auditoría): el margen de `a_utf8`
  (`consola.c`) escrito como «k + 4 > tam - 1» (con el búfer de MAXL*4+1 que
  ya tenía, la línea de 66 letras de 4 octetos cabe entera).

Todo lo de la 1.3 (GAHBCFG, el PHY, las variantes…) sigue **sin probar en la
placa**: la 0.0.4 no llegó a ello.

(La 0.0.5 **funcionó en la Pi 3B**: USB DWC2, LAN9514, IP fija
192.168.1.30, teclado USB español y la consola remota con su clave.)

## 1.5. La 0.0.6 «de pruebas»: hablar en los dos sentidos

Con la 0.0.5, quien está delante de la Pi ve en la pantalla lo que se manda por la consola
remota («Remota (…)> …»), pero desde la remota no se ve lo que se escribe con el
teclado de la Pi. La 0.0.6 (`charla.c`, nuevo) lo arregla con tres órdenes,
que valen desde las dos consolas:

- **`mensaje <texto>`** (o **`msg`**). Desde la pantalla, si hay alguien en
  la remota le llega al momento un recuadro «MENSAJE DE LA PANTALLA»; si no,
  se guarda y al entrar la remota dice «Hay N mensajes de la pantalla sin
  leer». Desde la remota, el recuadro «MENSAJE DE CLAUDE (IP)» (ese título lo lleva
  el núcleo firmado de la 0.0.8; cambiará en la 0.0.9) sale en la
  pantalla de la Pi (sin romper la línea que se esté escribiendo). El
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
  **La clave no se guarda nunca**: si aparece en una línea (porque alguien la
  teclee en la pantalla), `remoto_tapa_clave` la cambia por «clave» antes de
  guardarla, en el diario y en el buzón. La línea de arranque (cmdline.txt)
  no se escribe entera en ningún sitio.

**Destacado sin depender del color** (para quien no distingue bien los colores): el recuadro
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

**Y los arreglos de la red de la auditoría** (en commits aparte):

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

## 1.6. La 0.0.7 «de pruebas»: la carga por red firmada

Hasta la 0.0.6, cambiar de versión era sacar la micro-SD, grabarla en otro
equipo y volver a meterla. La 0.0.7 deja **actualizar y reiniciar la placa a
distancia desde la consola remota**: se le manda un núcleo **firmado**, lo
comprueba, salta a él **en caliente** y, si el núcleo nuevo no arranca bien o
nadie lo confirma, **vuelve sola la versión de la tarjeta**. La tarjeta no se
toca (no hay todavía controlador de la SD: eso es la etapa 2): lo cargado por
red dura **hasta el próximo apagado o reinicio**.

El diseño (`Hispa-ARM-0.0.7-carga-firmada/DISENO.md`) se auditó; sus
condiciones (K-1 a K-10) y sugerencias (S-1 a S-8) están señaladas abajo con
su nombre, cada una donde se cumple.

### El paquete (`Hispa-ARM-<versión>-RPi3.nucleo`)

Una **cabecera de 256 octetos** y, detrás, la **imagen** (`kernel8.img`,
octeto a octeto). Todo en «pequeño» (little-endian). `actualiza.h` y
`paquete.c` en el núcleo; `tools/arm_paquete.py` en el PC.

| Dónde | Octetos | Qué |
|---|---|---|
| 0 | 8 | `HISPAARM` |
| 8 | 2 | formato del paquete: 1 |
| 10 | 2 | tipo: 1 (un núcleo) |
| 12 | 4 | placa: 0x00283700 (BCM2837: Pi 3B y 3B+) |
| 16 | 2 | arquitectura: 1 (aarch64) |
| 18 | 2 | algoritmo de firma: 1 (Ed25519 pura) |
| 20 | 6 | versión: mayor, menor, parche (3 × u16) |
| 26 | 6 | reservado (ceros) |
| 32 | 8 | **serie** (u64): solo sube |
| 40 | 4 | tamaño de la imagen, t (de 1024 a 1 048 576) |
| 44 | 4 | dirección de carga: 0x00080000 |
| 48 | 4 | tamaño en memoria (imagen + BSS + pila): de t a 8 MiB |
| 52 | 4 | reservado (ceros) |
| 56 | 8 | **huella** de la clave que firma: los 8 primeros octetos de SHA-512(clave pública) |
| 64 | 64 | SHA-512 de la imagen |
| 128 | 32 | nombre de la versión (UTF-8, solo letras que se ven, con ceros detrás) |
| 160 | 32 | reservado (ceros) |
| 192 | 64 | **firma** Ed25519 |

**Lo que se firma** (Ed25519 «pura», RFC 8032: se firma el mensaje, no un
resumen): `"Hispa-ARM nucleo 1\0"` (19 octetos) ‖ cabecera[0..192) ‖ imagen.
La etiqueta separa esta firma de las demás de la familia. La huella **solo
elige** cuál de las dos claves públicas del núcleo se usa; la firma se
comprueba con la clave pública entera (K-4).

**El sello.** Cada `kernel8.img` lleva en el desplazamiento 0x40 (0x80040 ya
cargado; `arranque.S`, `version.h`) 64 octetos: `HISPASELLO`, el **protocolo
de traspaso** que pide para entrar en caliente (1), la placa, la **serie**,
la versión, la arquitectura, lo que ocupa en memoria y lo que mide la imagen
(y la imagen acaba en la marca `HSPA-FIN`). La cabecera tiene que decir lo
mismo que el sello: así la serie y la versión son las de la imagen, no las
que alguien escriba en la cabecera. La serie es una constante de la
construcción (`HISPA_ARM_SERIE` en `version.h`: 7 en la 0.0.7, 8 en la 0.0.8); **no hay
«serie mínima» compilada aparte**: la regla es «mayor que la mía».

### La firma en el núcleo (`firma.c`)

SHA-512 y la comprobación de Ed25519, portadas de `utils/firma/cripto16.c`
(el de Hispa-8086, ya auditado) con tipos de ancho fijo (`i64` para los
productos, sin desbordes con signo) y sin `-mgeneral-regs-only` de por medio.
Más estricta que la de la familia, como pidió la auditoría: **S < L**, las
codificaciones **canónicas** (la «y» de la clave pública menor que p; x = 0
con el bit de signo, rechazado), R comparado por su codificación y **sin
cofactor**. **K-9:** antes de aceptar el primer paquete de cada arranque el
núcleo se comprueba a sí mismo (`firma_autoprueba`): SHA-512("abc"), el
TEST 1 de la RFC 8032 da buena y **el mismo con un bit cambiado da mala**; si
no sale, «actualiza recibe» se niega.

### El mapa de memoria (fijo, sin MMU) — K-6

| Zona | Qué |
|---|---|
| 0x00000000–0x0007FFFF | el armstub del firmware y donde esperan los núcleos 1–3: Hispa-ARM no escribe aquí |
| 0x00080000–0x0087FFFF | **el núcleo**: imagen + BSS + pila, 8 MiB como mucho |
| 0x00F00000–0x00F00FFF | el bloque de traspaso |
| 0x00F01000–0x00F01FFF | el trampolín |
| 0x01000000–0x01100FFF | el búfer de recepción (256 + 1 MiB) |

**Dónde está la pila** (la pregunta de K-6): **encima del BSS**, no debajo de
0x80000. `enlace.ld` pone `.text`, `.rodata`, `.data`, el BSS y, detrás,
64 KiB de pila (`__pila_cima`); en la 0.0.7 el núcleo acaba en 0x000EE0xx
(unos 440 KiB de los 8 MiB). No es de palabra: `enlace.ld` lleva
`ASSERT(__pila_cima <= 0x00880000)` (y que el sello está en 0x80040, que la
imagen no pasa de 1 MiB y que el trampolín cabe en su página); el receptor
**cuenta los octetos** contra 256 + t y nunca escribe más allá; y el
trampolín vuelve a mirar destino = 0x80000, destino + tamaño en memoria
<= 0x00880000 y t <= tamaño en memoria **aunque venga firmado** (si no
cuadra, se queda parado y reinicia el vigilante).

**S-6:** si el árbol de dispositivos que deja el firmware pisa alguna de esas
zonas, se dice **al arrancar** («AVISO: el árbol de dispositivos … PISA …») y
la carga por red queda «NO DISPONIBLE».

### Cómo va una actualización

Por la **misma sesión** de la consola remota (puerto 2323, con su clave); la
placa no descarga nada de ningún sitio.

1. `actualiza recibe` (solo desde la remota). La placa contesta
   `LISTO 256+1048576 trozos 1024` y, desde ahí, la sesión va **en binario**:
   lee exactamente 256 + t octetos **crudos** (**S-7:** sin el filtro de
   telnet; un 0xFF es un 0xFF y **no se dobla**, un «\r\n» son esos dos
   octetos; lo dice así `actualiza.c` y lo dice `hispa_remoto.py`).
2. Con los 256 primeros valida la cabecera entera (magia, formato, tipo,
   placa, arquitectura, algoritmo, reservados a cero, tamaños, dirección de
   carga, nombre, **serie mayor que la suya** y que la huella sea de una de
   sus dos claves). **K-4:** lo que dice entonces es «`CABECERA ACEPTADA
   (falta comprobar la firma): dice ser …`», con el nombre ya filtrado; a la
   pantalla y al diario solo va «recibiendo … un paquete SIN COMPROBAR».
3. Recibe la imagen («`VAN n %`») y, con los t octetos justos, comprueba:
   SHA-512 de la imagen, el sello contra la cabecera, el protocolo de
   traspaso y **la firma**. Contesta «`FIRMA BUENA (clave principal …),
   comprobada en N ms: …`» o «`RECHAZADO: …`».
4. **K-2:** en binario, cualquier fallo **cierra la sesión** (cabecera mala,
   octetos de más, 15 s sin recibir, más de 120 s en total): lo que el cliente
   tuviera en camino no se lee nunca como órdenes. Solo tras «FIRMA BUENA» o
   un «RECHAZADO» final con los t octetos justos se vuelve a las órdenes.
   **S-8:** al tercer paquete seguido con la firma mala (o dañado),
   «actualiza recibe» se frena 5 s, 10, 20… hasta 5 min, como las claves.
5. `actualiza arranca` (solo desde la remota): el **salto en caliente**.
   - pone a 0 los bits de partición de PM_RSTS (**K-10**), despide la sesión;
   - para las interrupciones y el reloj y **para el USB de verdad** (**K-5**,
     `dwc2_para_del_todo`): canales parados, DMA quitado **y leído de
     vuelta**, espera con plazo a AHBIdle, CSftRst esperando con plazo a que
     baje, AHBIdle otra vez y el DMA quitado otra vez. Si algo no se cumple,
     **no salta**: reinicia la placa (vuelve la tarjeta);
   - con todo parado, **comprueba el paquete otra vez entero** (cabecera,
     SHA-512, sello, firma); si no sale, reinicia;
   - **arma el vigilante** (PM_WDOG al máximo, ~16 s);
   - escribe el **bloque de traspaso** (96 octetos: magia `HISPAKEX`,
     protocolo, de qué versión y serie se viene y a cuál se va, quién lo
     pidió, el plazo para confirmar, el árbol de dispositivos y un CRC-32);
   - copia el **trampolín** a 0xF01000 y salta a él: copia la imagen a
     0x80000, pone a cero hasta el tamaño en memoria, invalida la caché de
     instrucciones y entra en el núcleo nuevo con x0 = árbol, x1 = magia,
     x2 = bloque.
6. El núcleo nuevo arranca **desde cero** (**S-5**: no supone nada del
   estado en que lo deja el otro: interrupciones, reloj, UART, GPIO, USB,
   red y `cmdline.txt` otra vez). Si x1 trae la magia está **EN PRUEBA**
   (**K-7**: el bloque solo vale con su magia, protocolo, largo, CRC y la
   serie del que lo lee; el plazo se recorta a 60–900 s; el árbol tiene que
   caber en la RAM y ser el mismo de x0; **si la magia viene y el bloque no
   vale, sigue «en prueba» con el plazo por omisión**, nunca «no pasa nada»).
   Lo dice en la pantalla, **en letras** («EN PRUEBA 4:32»), no solo en color.
7. `actualiza confirma` (desde la remota **o por el cable serie**): el
   arranque es bueno, se para el vigilante y la versión se queda hasta el
   próximo apagado o reinicio. Si nadie confirma en el plazo (300 s;
   `hispa.prueba=` de 60 a 900), la placa se reinicia y **vuelve la versión
   de la tarjeta**, que al arrancar lo dice («El núcleo de prueba … NO SE
   CONFIRMÓ»).

**K-3: en prueba no se encadena**: «actualiza recibe» y «actualiza arranca»
se niegan hasta confirmar.

**K-1, el vigilante.** Solo lo refresca `refresca()` (`actualiza.c`), y solo
se la llama desde **el bucle principal** (`actualiza_segundo`, una vez por
segundo, y las comprobaciones largas, que también son el bucle) y desde
**cuatro puntos fijos del arranque** (al entrar, tras la pantalla, tras el
USB y tras la red). **Nunca desde la interrupción del reloj**: un núcleo
colgado con el reloj vivo no se refrescaría. Entre dos refrescos tiene que
pasar menos de 16 s: el tramo más largo es el USB (en la placa, hasta unos
segundos); **hay que medirlo en la placa** (abajo).

**Si el USB tarda más de 16 s entre dos puntos fijos, en prueba vuelve
siempre la tarjeta** (A-4): el núcleo nuevo entra con el vigilante armado y
durante el arranque solo lo refrescan esos cuatro puntos; un USB que se
atasque más de 16 s (un aparato que no contesta, muchos reintentos) hace
saltar el vigilante y arranca la versión de la tarjeta. **Falla hacia lo
seguro**, pero quiere decir que con ese aparato enchufado no se puede
actualizar por red: hay que verlo en la placa (prueba 4 de abajo).

**Los tiempos sin caché de datos** (A-3). Comprobar un paquete es un SHA-512
de la imagen y una firma Ed25519 (con otro SHA-512 del mensaje entero); la
autocomprobación son dos firmas seguidas. Con el vigilante permanente armado
(`hispa.vigilante=si`) se refresca **antes de cada comprobación, a mitad de
ella** (hecho el SHA-512 de la imagen, antes de la firma), **entre las dos
de la autocomprobación** y, en el salto, **justo antes de volver a
comprobar** con todo parado. Es código en línea recta, no la interrupción.
Y **«actualiza arranca» se niega si la comprobación tardó más de 10.000 ms**
(`paq_ms`, lo dice «actualiza»): no habría margen para repetirla con el
vigilante armado. `paq_ms` y `autoprueba_ms` **hay que medirlos en la placa**.

**El salto y la caché de datos** (A-6): el trampolín no hace mantenimiento de
la caché de datos porque hoy no hay ni MMU ni caché de datos. El aviso está
junto al trampolín (`arranque.S`) y «actualiza arranca» **se niega a saltar
si ve encendidas la MMU o la caché de datos** (SCTLR_EL1.M o .C).

**K-10:** «apaga» para antes el vigilante (si no, la placa se volvería a
encender sola) y lo dice; «reinicia» en prueba avisa de que vuelve la tarjeta.

### Las órdenes

- **`actualiza`** (o `actualiza estado`): la versión, **la serie**, de dónde
  arrancó («de la tarjeta» / «EN CALIENTE desde la …»), si está en prueba y
  cuánto queda, si la carga está disponible, las huellas de las dos claves,
  la autocomprobación, el paquete en memoria, el vigilante y PM_RSTS, el
  árbol de dispositivos y el plazo.
- `actualiza recibe` y `actualiza arranca`: **solo desde la consola remota**
  (los usa `hispa_remoto.py --actualiza`). `actualiza comprueba` (otra vez),
  `actualiza olvida` (tira el paquete), `actualiza confirma`.
- **`vigilante [sí|no]`**: el vigilante **permanente** (si Hispa-ARM se
  cuelga, la placa se reinicia sola). **Apagado por omisión**; también
  `hispa.vigilante=si` en `cmdline.txt`.
- `versión` dice ahora la serie y de dónde arrancó.
- En `cmdline.txt`: **`hispa.actualiza=no`** (**S-3**) apaga la carga por red
  entera; `hispa.prueba=N` (60–900 s) es el plazo que esta versión le da a la
  que arranque; `hispa.vigilante=si`.

**`hispa_remoto.py --actualiza FICHERO`**: comprueba antes la versión de la
placa (no manda un paquete de serie igual o menor, ni a una placa en prueba
o con la carga apagada), lo manda, espera «FIRMA BUENA», lo arranca, **vuelve
a entrar**, comprueba que la placa lleva **esa** versión y serie «en
caliente» y **confirma**. Si algo falla lo dice claro y **no confirma**.
Códigos: 0 bien; 2 la clave de la consola no vale; 3 no conecta o se corta;
4 no se manda o la placa lo rechaza (no se ha cambiado nada); 5 el núcleo
nuevo no arranca, no es el mandado o no se deja confirmar (vuelve o volverá
la tarjeta). `--sin-confirmar` lo deja en prueba; `--solo-manda` no lo
arranca; `--espera N`.

### Las claves — K-8

- El núcleo lleva **dos claves públicas fijas**: la **principal** (la que
  firma, en la Pi de las firmas, con permiso cada vez) y la de **reserva**
  (solo para rotar; guardada cifrada y fuera de línea, **nunca en la Pi de
  las firmas**). Van en **un solo fichero, `arm/claves_placa.h`**, que en el
  repositorio está **a cero**: lo escribe
  `python3 tools/arm_clave.py incrusta --principal <pública> --reserva <pública>`
  (cada pública: 64 cifras hexadecimales, un fichero con los 32 octetos o un
  `.pem` «PUBLIC KEY»; rechaza una privada, ceros, las dos iguales, lo que no
  es un punto de la curva, los puntos de orden pequeño y las de pruebas).
- Con las claves a cero el núcleo se construye, pero la carga por red queda
  «NO DISPONIBLE» y **`make imagen` se niega** a hacer la imagen para la
  placa. **También se niega con las claves de pruebas**: `haz_imagen.sh`
  llama a `tools/arm_clave.py comprueba-imagen`, que mira en `kernel8.img`
  que lleva **dentro** las dos claves de `claves_placa.h` y que **no** están
  las de pruebas, ni el vigilante simulado, ni nada marcado «no es para la
  placa», ni código de prueba.
- **Qué claves lleva dentro un núcleo** (A-1 de la auditoría del código): en
  la imagen las dos públicas van **juntas detrás de una marca** de 16 octetos
  (`HISPA-CLAVES-1` y dos ceros; `bloque_claves`, en su propio `claves.c`): primero la
  principal y luego la de reserva. El núcleo no usa otra copia. Así las
  herramientas dicen sin duda de qué claves **se fía** un `kernel8.img`
  («claves de dentro: principal X, reserva Y»).
- **Una sola comprobación «vale para la placa»** (A-1):
  `no_vale_para_placa()` de `tools/arm_paquete.py`. La usan `comprueba-imagen`
  (y con ella `make imagen`) **y todo lo que lleva a una firma de verdad**:
  `arma`, `revisa`, `pedido` y `pega`. Se niegan si el núcleo lleva una clave
  de pruebas en cualquier sitio, el vigilante simulado («#VIG »), una marca
  `HISPA-NO-PLACA:` o código de prueba; si no lleva el bloque de las claves
  (o lleva dos); si una de las dos está a cero, no es un punto de la curva,
  es de orden pequeño o son la misma; si no son las de `claves_placa.h`; y si
  la clave que va a firmar no es una de las de dentro. **Un núcleo de QEMU no
  llega nunca a la firma de verdad**: «el núcleo que se firma se fía de quien
  lo firma».
- **Las marcas `HISPA-NO-PLACA:`** (A-2): cada cosa que no puede ir a la
  placa (las claves de pruebas, el vigilante simulado, el apaño del DWC2 de
  QEMU, `PRUEBA_CUELGUE`, `PRUEBA_SIN_CMDLINE`, `PRUEBA_EXCEPCION`,
  `PRUEBA_FIRMA_LENTA`) deja en **su** objeto una cadena con ese comienzo
  (`MARCA_NO_PLACA` en `hispa.h`), que las herramientas buscan en la imagen:
  un objeto viejo que se hubiera quedado en la carpeta se ve. Y esas cosas
  **no compilan sin `CLAVES_PRUEBAS`** en **ningún** `.c` (el `#error` está
  en `hispa.h`, que incluyen todos).
- **Sin objetos viejos mezclados** (A-2): el compilador y las banderas
  (también `CLAVES` y `EXTRA`) quedan apuntados en `$(OUT)/banderas`, que se
  reescribe solo si cambian y del que dependen **todos** los objetos: un
  `make` detrás de un `make CLAVES=pruebas` en la misma carpeta lo rehace
  todo (`make prueba-banderas` lo comprueba: sale, octeto a octeto, el
  núcleo de la placa). El sello lo escribe `make` (`$(file …)`), no la
  consola: un `EXTRA` con una comilla simple no lo rompe (N-a; también lo
  prueba `prueba-banderas`).
- Las **claves de pruebas** (`arm/pruebas/claves_pruebas.h`, con sus privadas
  al lado, marcadas «DE PRUEBAS» y a la vista) son solo para los núcleos de
  QEMU (`make CLAVES=pruebas`), que lo dicen al arrancar y en la pantalla
  («CLAVES DE PRUEBAS»). Sus públicas van también dentro de
  `tools/arm_paquete.py`, para que la herramienta las reconozca copiada sola
  a la Pi de las firmas. Para QEMU se firma con `arm_paquete.py
  firma-pruebas` (solo con una privada marcada «DE PRUEBAS»).
- **Con la clave de verdad solo se firma lo auditado** y lo que podría
  quedarse: un paquete firmado vale **para siempre** en toda placa cuya
  tarjeta lleve una serie menor. Nada de construcciones de depuración ni con
  la clave de la consola de ejemplo. Cada serie firmada se apunta abajo y en
  `arm/series_firmadas.txt`.

**Para firmar (la Pi de las firmas).** Ed25519 pura firma el mensaje entero,
así que el firmador necesita **el fichero `.mensaje` completo**. **Lo que se
firma es SIEMPRE el `kernel8.img` de `make reproducible`** (A-2): el de una
copia nueva de las fuentes, igual octeto a octeto al de otras dos
construcciones, que queda en `arm/construido/para-firmar/`; nunca uno de una
carpeta con historia.

```
cd arm && make para-firmar PUBLICA=<pública principal>
    (= make reproducible  y  tools/arm_paquete.py arma construido/para-firmar/kernel8.img --publica …)
    -> construido/para-firmar/kernel8.img (y kernel8.img.sha256)
    -> construido/para-firmar/Hispa-ARM-X-RPi3.sinfirma   el paquete con la firma a cero (256 + t octetos)
    -> construido/para-firmar/Hispa-ARM-X-RPi3.mensaje    LO QUE SE FIRMA: 19 + 192 + t octetos
```

`arma` **se niega** si el núcleo no vale para la placa (arriba) y dice el
SHA-256 de `kernel8.img` (el mismo de `make reproducible`, que un auditor puede
sacar por su cuenta de las fuentes auditadas), el del mensaje y las claves de
dentro. El `.mensaje` son exactamente **211 + t octetos** (t = el tamaño de
`kernel8.img`; en la 0.0.7, unos 146 KiB): la etiqueta `Hispa-ARM nucleo 1`
con su cero final, los 192 primeros octetos de la cabecera y la imagen.

**En la Pi de las firmas, el pedido «arm-nucleo»** (`tools/firma-pi`, apartado
8 de su `LEEME.TXT`: ahí está el **procedimiento exacto** de instalación y de
generación de las dos claves) hace, **antes de preguntar**, la comprobación
«pedido» de `arm_paquete.py` (Python estándar, instalado al lado del
firmador). A mano sería:

```
python3 arm_paquete.py pedido X.mensaje --publica <la pública de la clave que va a firmar> \
        --otra-huella <huella apuntada de la de reserva> [--series series_firmadas.txt]
```

Hace lo mismo que `revisa` (el mensaje cuadra: cabecera, sello y SHA-512; el
núcleo **vale para la placa**; la serie sube) y además exige que el núcleo
**lleve dentro, como principal, esa pública** y, como reserva, la de la
huella apuntada. Si algo no cuadra **sale con 1 y sin texto: ni se pregunta
ni se firma**. Si cuadra, sale con 0 y lo que escribe es, tal cual, **lo que
tiene que decir el Telegram**:

```
Firmar Hispa-ARM 0.0.8 «0.0.8», serie 8
SHA-256 del mensaje (146019 octetos): …
SHA-256 de kernel8.img (145808 octetos): …
claves de dentro: principal XXXXXXXXXXXXXXXX, reserva YYYYYYYYYYYYYYYY
firma la clave principal (XXXXXXXXXXXXXXXX)
```

**Lo que pone la Pi y no quien pide** (F-1, F-2 y F-3 de la auditoría del
enganche): la **pública** con la que revisa la saca **de su propia privada en
el momento** (lo que da `openssl pkey -pubout`); la **huella de la reserva**,
de su fichero de configuración (esa clave no está en la Pi); la **lista de
series firmadas** es la suya (la escribe ella al firmar, antes de entregar la
firma). Guarda **su copia** del `.mensaje` en un directorio solo suyo, apunta
su SHA-256 en el registro, ata el permiso a ese SHA-256 y al firmar comprueba
que la copia sigue siendo esa, la **vuelve a revisar** y firma **esos mismos
octetos en memoria**. Si «pedido» falla, **ni pregunta ni firma** y el motivo
queda en el registro. El Telegram dice **el plazo** para contestar (24 h) y,
si caduca sin respuesta, llega **un segundo mensaje**: «ha caducado: no se ha
firmado nada». Se pide con
`tools/firma-pi/vps/pide_firma.py arm-nucleo --mensaje X.mensaje --publica
<principal> --sal DIR`, que a la vuelta comprueba la firma y deja
`NUCLEO.FIRMA` (los 64 octetos).

(Firmar con la de **reserva** hay que pedirlo aposta: `--con-la-reserva`, y
entonces `--otra-huella` es la de la principal; el texto lo avisa.) `revisa
X.mensaje [--series …] [--claves claves_placa.h]` enseña lo mismo sin exigir
una clave concreta. La firma son **64 octetos** (R ‖ S); a mano (la de
reserva, fuera de línea), con OpenSSL 3:
`openssl pkeyutl -sign -inkey reserva.pem -rawin -in X.mensaje -out X.firma`.
De vuelta:

```
python3 tools/arm_paquete.py pega X.sinfirma X.firma --publica <pública principal> --apunta
    -> Hispa-ARM-X-RPi3.nucleo     (comprueba la firma, y que el núcleo vale para la placa, antes de escribir nada)
```

### Si roban la clave (S-2), dicho claro

- La clave **principal** firma núcleos que **toda** placa con una serie menor
  acepta. Si se roba, quien la tenga **y además** entre en la consola remota
  (la clave de la consola, desde la red local) puede cargar lo que quiera.
- El remedio es un núcleo nuevo **sin** la clave robada (con la de reserva
  como principal y otra de reserva nueva), firmado con la de reserva.
  **Cargado por red, ese remedio NO sobrevive a un reinicio**: al apagar o
  reiniciar vuelve el núcleo de la tarjeta, que **sigue aceptando la clave
  robada**. La rotación en caliente es solo un parche hasta llegar a la placa.
- **El remedio de verdad es grabar la tarjeta** con la imagen nueva. Por eso
  la **segunda micro-SD ya grabada** (con la última versión buena) es parte
  del plan, no un extra: se cambia la tarjeta y listo.
- Mientras tanto: `hispa.actualiza=no` en `cmdline.txt` apaga la carga por
  red (también hay que tocar la tarjeta) y cambiar la clave de la consola
  cierra la puerta por la que entraría el paquete.
- Lo mismo vale al revés: **no se puede bajar de versión por red** (la serie
  solo sube), pero un reinicio vuelve a la de la tarjeta, que puede ser más
  vieja que la que estaba cargada.

### Series firmadas con la clave de verdad (K-8)

Claves de verdad (generadas el 22/12/2026; en `arm/claves_placa.h`):

| Clave | Huella | Dónde está la privada |
|---|---|---|
| Principal | `72f66fd9eaa5b51e` | en la Pi de las firmas (firma con «Sí» por Telegram) |
| Reserva | `ad8aee8cbeac8b71` | fuera de línea: cifrada en dos memorias USB; nunca en la Pi de las firmas |

| Serie | Versión | SHA-256 de `kernel8.img` | Fecha | Clave (huella) |
|---|---|---|---|---|
| 7 | 0.0.7 | `7dd754878e4fc1e168fc2216c55e2c42335f7bf04f0c2122aec1e7d265db521a` | 23/12/2026 | principal `72f66fd9eaa5b51e` |
| 8 | 0.0.8 | `95ef94b0539c670f03bdd3492be34198a8b8e59a33531ca3f20843ec686d11ab` | 26/12/2026 | principal `72f66fd9eaa5b51e` |

### Construcción reproducible (S-1)

`kernel8.img` sale **igual octeto a octeto** con el mismo compilador, se
construya donde se construya: sin fechas, sin rutas (`-ffile-prefix-map`),
sin «build-id», los objetos siempre en el mismo orden. `make reproducible`
lo comprueba (dos copias **nuevas** de las fuentes en carpetas distintas, más
la de siempre: los tres SHA-256 iguales) y deja el de una copia nueva en
`construido/para-firmar/kernel8.img`, con su `.sha256`: **ese es el que se
firma y el que va a la imagen** (`make imagen` y `make para-firmar` llaman
antes a `make reproducible`, y `haz_imagen.sh` copia a la tarjeta **el
`kernel8.img` de `para-firmar`**, no el de la carpeta de trabajo: N-b). `make suma` dice el compilador y la suma. La referencia es `aarch64-linux-gnu-gcc` 15.2.0 de Ubuntu; con otro
compilador la suma cambia. Así cualquiera puede reconstruir lo que se firma y
ver que es lo auditado.

### Lo que se ha probado (y lo que no)

**En el anfitrión** (`make pruebas-anfitrion`, con
`-fsanitize=address,undefined`): los 5 vectores de la RFC 8032 (7.1) y la
autocomprobación; SHA-512 contra `hashlib` (FIPS 180-4, todas las longitudes
de 0 a 300 en trozos de 1, 7, 128 y 129, el millón de «a»); firmas al azar
hechas con otra implementación (la biblioteca `cryptography`), buenas y con
un bit cambiado en R, en S, en el mensaje y en la clave, y los bordes (S = L,
S + L, S >= 2^253, claves y R no canónicas, x = 0 con signo, lo que no es un
punto), **comparando cada caso con `cripto16.c`**; la cabecera campo a campo
y con «fuzz» (300 000 cabeceras), el sello, el bloque de traspaso (cada uno
de sus 768 bits cambiado), el mapa de memoria, los arreglos del USB y de la
clave en el diario; y las herramientas (`pruebas_herramientas.py`, también el
procedimiento de verdad con OpenSSL y una clave de usar y tirar).

**En QEMU `-M raspi3b`** (`make pruebas`; secciones 11 a 16 de
`pruebas_qemu.py`, con núcleos de la serie de `version.h` y de las dos
siguientes —`qemu/sig1` y `qemu/sig2`, que el `Makefile` saca de `version.h`:
al subir la versión no hay que tocar las pruebas— y paquetes firmados con la
clave de pruebas): el ciclo entero con `hispa_remoto.py --actualiza`
(recibir, FIRMA BUENA, salto, EN PRUEBA, confirmar), dos cargas seguidas,
sin confirmar (vuelve la tarjeta al acabar el plazo y lo dice), confirmar
por el cable, «reinicia» y «apaga» en prueba, un núcleo que se cuelga antes
del bucle (salta el vigilante), uno que se queda sin clave ni IP (**S-4**:
remota cerrada, nadie confirma, vuelve la tarjeta), `hispa.actualiza=no`,
que `make imagen` se niega, y **todos los paquetes malos**: firma mala, un
bit cambiado en la cabecera o en la imagen, serie igual o menor, tamaño
excedido, otra placa, otra arquitectura, otra clave, el sello que no cuadra,
octetos de más, corte a mitad, plazo, «órdenes» coladas dentro del paquete y
una imagen llena de 0xFF y «\r\n» (S-7).

**Tras la auditoría del código** (A-1, A-2, A-3; sección 16 de
`pruebas_qemu.py`, `make prueba-banderas` y `pruebas_herramientas.py`): que
cada núcleo de QEMU lleva dentro las claves de pruebas y sus marcas
`HISPA-NO-PLACA:`; que **`arma` con el núcleo de QEMU se niega** (se pida con
la clave que se pida) y que `revisa`, `pedido` y `pega` también; un núcleo
**para la placa con dos claves de usar y tirar** (en una copia de las
fuentes, con `incrusta` y `make`): las herramientas leen dentro esas dos, vale
para la imagen, `arma` y `pedido` dan el texto del Telegram, solo cambia del
núcleo sin claves en esos 64 octetos y al arrancar en QEMU dice las mismas
huellas; `make CLAVES=pruebas` y luego `make` en la misma carpeta da, octeto
a octeto, el núcleo de la placa; ningún `.c` compila con algo de QEMU sin
`CLAVES_PRUEBAS`; y un núcleo que hace como que la comprobación tardó 20 s
más: «actualiza arranca» **se niega** y la placa sigue como estaba. **No se
ha probado** (no se puede en QEMU ni hay forma en el anfitrión): la negativa
de SCTLR (A-6; el núcleo no enciende nunca ni la MMU ni la caché de datos) y
los tiempos de verdad de A-3.

**El enganche con la Pi de las firmas** (`tools/firma-pi/pruebas/arm_nucleo.py`,
en el anfitrión, con claves de usar y tirar —la principal hecha con `openssl
genpkey`—, un «VPS» que es una carpeta y la API de Telegram simulada; corre
la ronda y el servicio de Telegram de verdad): con **Sí** se firma y la firma
verifica (con `arm_paquete.py`, con `openssl` y con `pega`); con **No** no se
firma; si **caduca** no se firma y sale el segundo mensaje; **ni se pregunta
ni se firma** si la serie no sube, si es un núcleo de QEMU o de pruebas, si la
pública de la Pi no está dentro como principal o la reserva no es la apuntada;
si el `.mensaje` **cambia entre la pregunta y la firma** (tras el aviso, tras
el Sí, o la clave de la Pi) no se firma; un pedido no puede traer ni su
pública ni su lista de series. **No se ha probado en la Pi de verdad**: no
está instalado ni existen todavía las claves.

**Lo que QEMU no puede probar** (y se ha hecho con sucedáneos, dicho claro):

- **El vigilante de verdad.** QEMU no cuenta PM_WDOG: en cuanto se escribe
  «reinicio completo» en PM_RSTC, reinicia (la sección 15 lo comprueba con un
  núcleo aparte). Los núcleos de QEMU llevan por eso el vigilante
  **simulado** (`VIGILANTE_SIMULADO`): en vez de tocar PM_WDOG dejan marcas
  «#VIG arma/refresca/para» por la PL011 y `pruebas_qemu.py` hace de
  vigilante (16 s sin marca: reinicia la máquina). **La lógica** (quién
  refresca, cuándo se arma y se para) es la misma; **el hierro, no**.
- **Parar el USB de verdad.** El DWC2 de QEMU no tiene CSftRst («Core soft
  reset not implemented») y se cae si un canal parado guardaba un reintento
  (un fallo suyo); los núcleos de QEMU llevan un apaño (`DWC2_DE_QEMU`, en
  `dwc2_para_del_todo`). Los pasos de K-5 se ejecutan, pero que el LAN9514
  deja de escribir por DMA **solo se ve en la placa**.
- PM_RSTS (los bits de partición y el de «reinicio por vigilante»), los
  tiempos (K-1, la firma sin caché) y el árbol de dispositivos del firmware.

### Pruebas en la placa (lo que queda por ver)

Con la imagen de la 0.0.7 **con las claves de verdad** en la tarjeta, y un
paquete de serie mayor (la 0.0.8 o una 0.0.7 reconstruida con
`EXTRA=-DHISPA_ARM_SERIE=8`: **solo para probar y solo si se va a firmar**;
cuenta como serie firmada). Desde un PC de la misma red, con el cliente del repositorio:

1. `hispa_remoto.py IP --orden actualiza` → «arrancada de la tarjeta»,
   «Carga por red: disponible», las dos huellas (las apuntadas), «Vigilante:
   parado; PM_RSTS 0x…» (**apuntar el valor**: tras un encendido en frío y
   tras «reinicia»; se espera el bit 0x20 tras «reinicia»), «Árbol de
   dispositivos: 0x…: no pisa el mapa».
2. `hispa_remoto.py IP --actualiza X.nucleo --solo-manda` → «FIRMA BUENA …
   comprobada en **N ms**» (**apuntar N, que es `paq_ms`** — A-3: sin caché
   de datos se esperan de 1 a 3 s, sin medir; si pasa de unos 7 s el
   vigilante permanente queda justo, y **con más de 10.000 ms «actualiza
   arranca» se niega**: habría que partir más la comprobación). Luego
   `--orden actualiza`: «Autocomprobación … buena (**N ms**)» (**apuntar
   `autoprueba_ms`**: son dos firmas). Y `--orden "actualiza olvida"`.
3. Un paquete con un bit cambiado (`printf` sobre una copia) → «RECHAZADO»;
   el cliente sale con 4.
4. **K-1, los tiempos**: `hispa_remoto.py IP --actualiza X.nucleo
   --sin-confirmar` con el cable serie puesto. Apuntar los segundos entre
   «…salto al núcleo nuevo» y «Escriba «ayuda»…» (el bucle) y, sobre todo, el
   tramo del USB («USB: 1 buzón…» a «USB: en marcha…»): **cada tramo, muy por
   debajo de 16 s**. Si el núcleo nuevo llega al bucle, el vigilante no ha
   saltado. **A-4:** repetirlo con lo que se suela tener enchufado al USB
   (teclado, lápiz…): si con algo el USB tarda más de 16 s entre dos puntos
   fijos, en prueba **vuelve siempre la tarjeta** («NO SE CONFIRMÓ», PM_RSTS
   con el bit del vigilante); apuntar con qué aparato.
5. **K-5, USB y red tras el salto**: que el núcleo nuevo saca «USB: en marcha
   con el intento …», «Red: LAN9514 …» y la dirección, y que se entra por la
   remota (`--orden red`, `--orden usb`: 0 fallos de control). Que **no** sale
   «NO SE SALTA: el USB no se para (…)» (si sale, apuntar el motivo).
6. En prueba: la pantalla dice «EN PRUEBA m:ss» en letras; `--orden
   "actualiza recibe"` se niega; no confirmar y esperar 5 min → la placa se
   reinicia sola, arranca la tarjeta y dice «El núcleo de prueba … NO SE
   CONFIRMÓ» y «PM_RSTS 0x…: el último reinicio fue por el vigilante».
7. El ciclo entero: `hispa_remoto.py IP --actualiza X.nucleo` → «CONFIRMADA»,
   código 0. Después `--orden reinicia` → vuelve la de la tarjeta.
8. **El vigilante de verdad**: `--orden "vigilante sí"`, esperar 2 min (la
   placa **no** se reinicia: el bucle lo refresca), `--orden "vigilante no"`,
   esperar 30 s (tampoco: se ha parado de verdad; si se reinicia, PM_RSTC no
   lo para y hay que verlo). Y, en prueba, `apaga` por el teclado: la placa
   **se queda parada** (no se vuelve a encender sola a los 16 s).
9. Con una tarjeta de serie **mayor** que el paquete: «RECHAZADO … serie».
10. Los pendientes del USB con aparatos de verdad: desenchufar y enchufar el
    teclado (TE-2: vuelve a escribir) y enchufar algo que no se configure
    (U-1: «no se ha podido configurar» y no sale en la lista de `usb`).

### Los pendientes de la auditoría que entran en la 0.0.7

- **U-1** (`usb.c`): un aparato que no da su configuración o no acepta
  SET_CONFIGURATION ya no se queda apuntado como bueno: se libera su hueco y
  se dice «no se ha podido configurar».
- **U-2** (`usbpura.c`, `usb_mps0`): el paquete del extremo 0 solo puede ser
  8, 16, 32 o 64 (64 en alta velocidad, 8 en baja); si el aparato dice otra
  cosa se usa lo seguro (64 en alta, 8 en las demás) y se avisa.
- **CE-1 y TE-1** (`usbpura.c`, `usb_extremo`, `usb_mps_vale`): un extremo
  con un tamaño de paquete de menos de 8 o de más de 1024 (alta) / 64
  (completa y baja) **no se da** (antes, con 0, se dividía por cero: en
  AArch64 da 0 sin avisar y la tarjeta no recibía nada); CDC-ECM, LAN9514 y
  el teclado lo dicen. **Ojo para cuando haya ratón** (A-5): `usb_mps_vale`
  pide **8 o más**, y hay extremos de interrupción legítimos de menos (los
  ratones de baja velocidad dan de 3 a 7). Hoy solo se usan teclados (8) y
  tarjetas de red; **el día que entre el ratón hay que bajar ese mínimo**
  para los extremos de interrupción (a 1), manteniendo que 0 no vale.
- **TE-2** (`teclado.c`): si el teclado de antes ya no está, el nuevo se toma.
- **D-1** (`charla.c`, `redpura.c`): la clave de la consola tampoco queda en
  el diario **partida en dos líneas**: al cortar una línea larga se tapa
  antes y el final que sea comienzo de la clave se lleva a la línea siguiente.

### La tanda pequeña de detrás de la 0.0.7 (U-1, U-2, A-1 y los días)

Se hizo sin cambiar la versión ni la serie (las decide quien publica); es lo
que trae la **0.0.8** (sección 1.7). Lo que se ha revisado y lo que se ha
cambiado:

- **U-1, lo que quedaba** (`usb.c`, `enumera`). Lo de la 0.0.7 (liberar el
  hueco si no da su configuración o no acepta SET_CONFIGURATION) estaba bien,
  pero quedaba un camino: **sin direcciones libres** (las 127 se dan una vez
  y no se reaprovechan) se cogía el hueco y se volvía **con él puesto**: un
  aparato «0000:0000» del «puerto raíz» fantasma en la lista por cada uno que
  se enchufara, hasta llenar los 16 (y entonces ya no entraba nada). Ahora se
  mira la dirección **antes** de coger el hueco, y las dos cosas (sin
  direcciones, sin hueco) se dicen en el diario. Se ha elegido **liberar**
  (`usado = 0`) y no un estado «sin configurar»: todo lo demás (`usb_cuantos`,
  la lista de `usb`, `en_puerto`, los controladores, `usb_vigila`) trata
  `usado` como «está y vale», así que un tercer estado obligaría a mirarlo en
  cada sitio; y liberado no se reintenta en bucle, porque el concentrador
  solo vuelve a mirar ese puerto cuando cambia su conexión (se desenchufa y se
  enchufa), y entonces se intenta de nuevo, que es lo que se quiere.
- **U-2** (`usbpura.c`, `usb_mps0`): ya estaba en la 0.0.7 y se ha revisado:
  se valida `d[7]` (8, 16, 32 o 64; 64 en alta, 8 en baja; si no, 64 en alta
  y 8 en las demás, con aviso en el diario). Sin cambios; ahora tiene además
  su prueba en QEMU.
- **A-1 de la etapa 1** (`a_utf8`). El margen («k + 4 > tam - 1») ya estaba
  arreglado en la 0.0.4 (sección 1.4). Demostración de que no escribe fuera:
  antes de cada letra se exige k + 4 <= tam - 1, y una letra escribe como
  mucho 4, así que tras ella k <= tam - 1 y el cero final, b[k], cae dentro;
  con tam <= 0 ahora no escribe nada (antes escribía b[0]; ningún llamante lo
  hacía). Los dos llamantes (`intro` y `completa`, en `consola.c`) le dan
  CONSOLA_MAXL*4+1 = 265 octetos, y C->n nunca pasa de CONSOLA_MAXL (66):
  `inserta` lo impide y `reemplaza` solo copia del historial o del borrador,
  que salen de líneas con ese mismo tope. La peor línea, 66 letras de 4
  octetos, son 264 y el cero: cabe entera. El apunte del diario (indicador +
  línea) cabe en sus 280 (lo comprueba un `_Static_assert`). La función ha
  pasado de `consola.c` a `cadena.c` (`utf8_de_letras`, igual por dentro)
  para probarla en el anfitrión con ASan.
- **Los días en UTC** (el fallo de Hispa-Pentium: la caducidad del catálogo
  contada en hora local). En Hispa-ARM **no hay ninguna cuenta de días ni de
  fechas**: la Pi no tiene reloj con pila y el núcleo solo cuenta segundos
  desde el encendido (`tiempo.c`, `segundos_encendido`); el paquete no lleva
  fecha ni caducidad (la cabecera, `actualiza.h`, `PAQ_O_*`: serie, versión,
  tamaños, huella, SHA-512 y nombre); lo que defiende de un paquete viejo es
  la **serie**, un número, no una fecha; y los plazos (confirmar, vigilante,
  inactividad) son segundos desde el encendido. Fuera de la placa, la única
  fecha es la que `tools/arm_paquete.py pega` escribe en la línea de
  `series_firmadas.txt` (en hora local, `time.strftime("%d/%m/%Y")`): es solo
  para leerla, nada la compara (la serie se compara como número). El «plazo»
  y el «caducado» del enganche `arm-nucleo` de la Pi de las firmas son de
  Telegram (24 h desde el pedido, en segundos de `time.time()`), no de
  Hispa-ARM.

Las pruebas: en el anfitrión (`make pruebas-anfitrion`), `utf8_de_letras` con
un búfer de malloc de los octetos justos (ASan): de 0 a 66 letras de 1, 2, 3
y 4 octetos y mezcladas (entera siempre), las 66 de 4 (los 265 justos) y
búferes de 0 a 20 octetos (no se sale y corta en letra entera). En QEMU
(`pruebas_qemu.py`), en la sección 1, una línea de 66 letras de 4 octetos (la
67.ª, campana) que contesta, vuelve entera con la flecha arriba y deja la
consola bien; y la **sección 17**, con un núcleo nuevo, `qemu/usbfallos`
(`-DPRUEBA_USB_FALLOS`: solo con CLAVES_PRUEBAS, con su `#error` y su marca
«HISPA-NO-PLACA», como los otros de prueba), en el que, detrás de un
concentrador, el aparato del puerto 1 dice un paquete de 0 en el extremo 0,
el del 2 no acepta SET_CONFIGURATION y las direcciones empiezan en la 125:
el teclado se configura con 8 (U-2), el ratón «no se ha podido configurar» y
no sale en `usb` (U-1), la tableta y tres ratones más enchufados en marcha
se quedan sin dirección, se dice, y `usb` sigue con los dos mismos aparatos
(U-1). Ojo con lo que demuestra la de U-2: el DWC2 de QEMU no se queja de un
paquete de 0 en el extremo 0 (con el código de antes, que usaba `d[7]` tal
cual, el teclado también se configuraba), así que en QEMU solo se ve que se
cambia por 8 y que se dice; que todos los valores dan lo seguro lo prueba el
anfitrión. La de U-1 sí distingue: con el código de antes salen los
«0000:0000» fantasma (uno por cada aparato sin dirección). Nada de esto se ha
probado en la placa.

### Para más adelante

- **MMU y caché** (S-5, para la etapa 3): hoy el núcleo va sin MMU y sin
  caché de datos, y el salto solo invalida la de instrucciones. El día que
  se encienda la MMU o la caché de datos, **antes del salto habrá que
  vaciarla y apagarla** (y volver al mapa plano), y el núcleo que entra en
  caliente no podrá suponerlas apagadas. Está apuntado aquí, junto al
  trampolín (`arranque.S`) y, para que no se olvide, **en el código**: con
  la MMU o la caché de datos encendidas «actualiza arranca» no salta (A-6).
- **Las siguientes**: escribir en la micro-SD (el controlador SDHOST/EMMC, FAT) y,
  con eso, la **actualización que se queda** (A/B en la tarjeta, con la
  serie mínima guardada donde un reinicio no la pierda), que es lo que cierra
  de verdad lo de S-2; el vigilante permanente encendido por omisión cuando
  se hayan visto los tiempos en la placa; partir la comprobación de la firma
  si en la placa tarda demasiado; el LAN7515 de la 3B+.

## 1.7. La 0.0.8 «de pruebas»: el USB, más firme (serie 8)

Una versión pequeña, sin funciones nuevas: es la tanda de detrás de la 0.0.7
(sección 1.6, «La tanda pequeña de detrás de la 0.0.7»), ya con su número.
`version.h`: 0.0.8, **serie 8**; la etapa que dice la pantalla no cambia
(«la red (etapa 4 adelantada)»). Lo que trae:

- **U-1, arreglado** (`usb.c`, `enumera`): sin direcciones libres ya no se
  queda cogido el hueco; nada de aparatos «0000:0000» fantasma en `usb`, y
  «sin direcciones» y «sin hueco» se dicen en el diario.
- **Pruebas de U-2** (`usb_mps0`, el paquete del extremo 0): el código ya
  estaba en la 0.0.7; ahora lo prueban el anfitrión (todos los valores) y
  QEMU (sección 17, núcleo `qemu/usbfallos`).
- **Pruebas de A-1 de la etapa 1** (`a_utf8`, ahora `utf8_de_letras` en
  `cadena.c`): demostrado que no escribe fuera, con ASan en el anfitrión y la
  línea de 66 letras de 4 octetos en QEMU.
- Comprobado que en Hispa-ARM no hay cuentas de días ni fechas (la serie es
  un número; los plazos, segundos desde el encendido).
- Las pruebas de la carga por red ya no llevan la serie escrita a mano: los
  núcleos «de después» (`qemu/sig1`, `qemu/sig2`) son la serie y el parche
  de `version.h` más 1 y más 2.

Nada de esto se ha probado todavía en la placa (U-1 con aparatos de verdad
es la prueba 10 de «Pruebas en la placa»).

### Pasar una placa de la 0.0.7 a la 0.0.8 por la red

Es el mismo camino que para cualquier paquete firmado (sección 1.6: «Para
firmar», «Cómo va una actualización» y «Pruebas en la placa»), con la 0.0.8
como paquete de serie mayor. La placa con la 0.0.7 de la tarjeta acepta la
serie 8 porque es **mayor que 7**; después, una de serie 7 o menor ya no.

1. **Construir lo que se firma**, en el repositorio con las claves de verdad
   en `claves_placa.h`: `cd arm && make para-firmar PUBLICA=<pública
   principal>`. Deja `construido/para-firmar/kernel8.img` (con su `.sha256`,
   el de `make reproducible`, que cualquiera puede sacar por su cuenta),
   `Hispa-ARM-0.0.8-RPi3.sinfirma` y `Hispa-ARM-0.0.8-RPi3.mensaje`.
2. **Firmar** en la Pi de las firmas con el pedido «arm-nucleo»
   (`tools/firma-pi/vps/pide_firma.py arm-nucleo --mensaje
   Hispa-ARM-0.0.8-RPi3.mensaje --publica <principal> --sal DIR`). El
   Telegram tiene que decir «Firmar Hispa-ARM 0.0.8 «0.0.8», serie 8», el
   SHA-256 del mensaje y el de `kernel8.img` (el del paso 1) y las claves de
   dentro (principal `72f66fd9eaa5b51e`, reserva `ad8aee8cbeac8b71`). La Pi
   comprueba antes, con su lista, que la serie sube (la última firmada es la
   7). Con «Sí» deja `NUCLEO.FIRMA`.
3. **Pegar la firma**: `python3 tools/arm_paquete.py pega
   Hispa-ARM-0.0.8-RPi3.sinfirma NUCLEO.FIRMA --publica <principal>
   --apunta` → `Hispa-ARM-0.0.8-RPi3.nucleo` (comprueba la firma y que vale
   para la placa) y la línea de la serie 8 en `series_firmadas.txt`; se
   apunta también en la tabla «Series firmadas» de arriba.
4. **Mirar la placa**: `hispa_remoto.py IP --orden actualiza` → «Hispa-ARM
   0.0.7, serie 7: arrancada de la tarjeta», «Carga por red: disponible
   (solo paquetes firmados de serie mayor que 7…)» y las dos huellas.
5. **Cargar y confirmar**: `hispa_remoto.py IP --actualiza
   Hispa-ARM-0.0.8-RPi3.nucleo` → «FIRMA BUENA», «Ha arrancado Hispa-ARM
   0.0.8 (serie 8) en caliente», «CONFIRMADA», código 0. Si se quiere mirar
   antes de confirmar, `--sin-confirmar` y luego `--orden "actualiza
   confirma"` (o por el cable serie) antes de que acabe el plazo; si nadie
   confirma, vuelve sola la 0.0.7 de la tarjeta.
6. **Comprobar**: `--orden actualiza` → «Hispa-ARM 0.0.8, serie 8: arrancada
   EN CALIENTE desde la 0.0.7 (serie 7)…» y `--orden versión` → «Versión
   0.0.8, serie 8 (en caliente)». Y, para U-1, `--orden usb`.

Lo cargado por red dura **hasta el próximo apagado o reinicio**: al volver a
encender arranca la 0.0.7 de la tarjeta. Para que se quede, la imagen de la
0.0.8 (`make imagen`, `Hispa-ARM-0.0.8-RPi3.zip`) se graba en la tarjeta
(y en la segunda micro-SD de reserva).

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

La idea (17/12): un **Hispa-Servidor en la Raspberry**, encendido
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

El plan: una vez esté el núcleo estable, empezar con la parte del
escritorio. Con la **etapa 3** acabada (el núcleo de Hispa-64 en aarch64,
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

Desde el 13/12: no perder de vista los procesadores RISC-V. Por eso,
desde la etapa 0:

- lo de la placa y el procesador, **separado** (`hispa.h`, `arranque.S`,
  `serie.c`, `buzon.c`, `tiempo.c`); lo común (pantalla, letra, formato) no
  sabe de ARM;
- tipos con tamaño (`u32`, `u64`, `usize`), nada de suponer el orden de los
  octetos más allá de «pequeño» (ARM y RISC-V lo son);
- el camino A de la sección 2 (un generador de Castel por arquitectura y el
  núcleo partido en común + arquitectura) es el mismo para **riscv64**: el
  desarrollo empezaría en QEMU `-M virt` (riscv64, con OpenSBI y su UART
  16550 y su framebuffer ramfb), y la placa de verdad cuando haya
  una en el taller (VisionFive 2, Milk-V, Orange Pi RV2).
