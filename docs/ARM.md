# Hispa-ARM — la gama ARM de la familia Hispa-DOS

*17/12/2026. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.*

Hispa-ARM es el miembro ARM de 64 bits (aarch64) de la familia Hispa-DOS:
8086 → 386 → 486 → Pentium → Hispa-64 → **Hispa-ARM**. La primera placa es la
del taller: una **Raspberry Pi 3 Model B+** (BCM2837B0, 4 × Cortex-A53 a
1,4 GHz, 1 GB, Ethernet por el LAN7515 del USB, Wi-Fi/BT, micro-SD), que llegó
el 17/12/2026. Lo que sirve en la 3B+ sirve en la 3B (la de QEMU).

Hispa-ARM tiene **dos líneas sobre un mismo núcleo** (lo pidió Carlos el
17/12): **Hispa-Server-ARM**, el servidor sin pantalla (serie, SSH y el Panel
de Hispa-Servidor), y **el escritorio** (HDMI, teclado y ratón USB, el
escritorio de Hispa-64). Primero el núcleo, estable; luego las dos a la vez
(sección 4).

El código está en `arm/` (rama `hispa-arm`, sacada de **Hispa-64 0.16.4**, la
última publicada: 5749c9bf, la etiqueta `hispa64-0.16.4`).

---

## 1. La etapa 0 (versión 0.0.1 «de pruebas»): el arranque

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
6. **Pruebas** (`pruebas_qemu.sh`, `make pruebas`): QEMU `-M raspi3b` sin
   ventana, `-serial stdio`, dos capturas con `screendump` del monitor (PNG)
   con 5 s de diferencia, y el núcleo de prueba `kernel8-excepcion.img` (lee
   de 0xFFFF000000000000 a los 3 s). Mira el saludo, EL2 → EL1, la placa, la
   memoria, la pantalla, el temporizador, que el reloj avanza (por la serie
   y porque la pantalla cambia), que hay interrupciones y, en la de la
   excepción, el tipo, la clase 0x25 «aborto de datos (mismo nivel)», FAR y
   ELR. **18 bien, 0 mal** (ThinkPad E14, QEMU 8.2.2, gcc 13.3).

Lo que la etapa 0 NO hace: teclado, disco, red, MMU, los otros tres núcleos.

### Cómo se construye y se prueba

En el ThinkPad E14 o el PC de Albinyana (en el VPS no se instala nada):

    sudo apt install gcc-aarch64-linux-gnu qemu-system-arm dosfstools mtools
    cd arm
    make                 # construido/kernel8.img
    make pruebas         # QEMU: construido/serie.txt y pantalla-*.png
    make imagen          # construido/Hispa-ARM-0.0.1-RPi3.img

A mano: `qemu-system-aarch64 -M raspi3b -kernel construido/kernel8.img
-serial stdio -display none` (con `-global bcm2835-fb.xres=1920 -global
bcm2835-fb.yres=1080` para ver la pantalla grande).

### Los archivos

| Archivo | Qué es |
|---|---|
| `arranque.S` | la entrada, EL3/EL2 → EL1, pila, BSS, vectores |
| `principal.c` | los datos de la placa, la pantalla, el bucle |
| `serie.c` | mini-UART y PL011 |
| `buzon.c` | el buzón de la GPU (canal 8, propiedades) |
| `pantalla.c` | framebuffer, rectángulos y texto UTF-8 |
| `tiempo.c` | temporizador genérico, su interrupción y el LED |
| `excepcion.c` | lo que se dice cuando hay una excepción |
| `cadena.c` | memset, memcpy y `formato()` (un printf pequeño) |
| `letra.h`, `haz_letra.py` | la letra de la familia y su tabla Unicode |
| `enlace.ld` | el mapa (0x80000) |
| `config.txt`, `firmware.lst` | lo de la tarjeta y el firmware fijado |
| `haz_imagen.sh`, `pruebas_qemu.sh` | la imagen y las pruebas |
| `LEEME.TXT` | lo que lee Carlos (va también en la tarjeta) |

**Todo lo que depende de la placa** está en `hispa.h` (las direcciones),
`serie.c`, `buzon.c` y `tiempo.c`; lo demás (pantalla, letra, formato,
excepciones salvo los nombres de los registros) no sabe de qué placa es.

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
| **0** | **El arranque** (hecho, 0.0.1) | pantalla con datos, reloj, LED, serie |
| **1** | **Consola por la serie** con el intérprete de órdenes: leer de la UART con su interrupción (PL011 por el controlador de la GPU, 0x3F00B200), una línea con edición, órdenes de prueba (`ayuda`, `placa`, `memoria`, `hora`, `reinicia` por el vigilante PM_RSTC) | se escribe por el cable USB-serie de 3,3 V y contesta |
| **2** | **La tarjeta SD** (SDHOST, el lector que usa el firmware, y EMMC/SDHCI, el de SDIO del Wi-Fi) y **FAT** (y ext después); leer `config.txt` y los archivos de la propia tarjeta | lista los archivos de la tarjeta |
| **3** | **El núcleo de Hispa-64 en aarch64** (camino A de la sección 2): MMU con tablas de 4 KiB y el núcleo en la mitad alta, cachés, excepciones de EL0, `svc` con las llamadas de Linux para aarch64 (las de asm-generic: otros números que x86-64), planificador, **los 4 núcleos** (despertarlos por las «spin tables» 0xD8/0xE0/0xE8/0xF0 que deja el armstub), musl y los programas de Hispa-64 compilados para aarch64 | ORDENES de Hispa-64 por la serie, programas en EL0 |
| **4** | **USB (DWC2) y la red por el LAN7515** (el Ethernet de la 3B+ va por USB): el controlador DWC2 del BCM2837 (el difícil: sin xHCI, transferencias divididas para el concentrador), el concentrador del LAN7515 y su parte de red (USB 2.0, Gigabit limitado a ~300 Mbit/s), con la **pila de red de Hispa-64** (IP, TCP, DHCP, DNS, IPv6) | ping, DHCP, `curl https://hispados.es/` |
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
  que no es el LAN7515 pero sirve para la pila; el LAN7515, en la Pi de
  verdad).

Lo que **hay que portar** (está en el núcleo, en Castel x86-64):

- lo de cada arquitectura del núcleo (camino A): MMU, excepciones, cambio de
  contexto, `svc`, temporizador, los 4 núcleos;
- las **llamadas al sistema** con los números de aarch64 (asm-generic: no hay
  `open`, sí `openat`; `clone` con otro orden de argumentos…) y el vDSO;
- los **controladores**: DWC2 + LAN7515 (nuevos), la SD (nueva), la serie de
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
