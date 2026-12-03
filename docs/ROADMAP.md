# Hoja de ruta / Roadmap

Esta es la hoja de ruta de **Hispa-386 e Hispa-486** (el núcleo compatible con MS-DOS 6.22), por fases. Cada fase termina con pruebas automáticas en QEMU (`make test`) y, cuando toque, en hardware real.

**Dónde está cada sistema hoy (30/11/2026):**

| Sistema | Versión publicada | Lo siguiente | Su plan |
|---|---|---|---|
| Hispa-8086 | 0.17 | PASAR por el puerto paralelo y un entorno en modo de texto | [docs/8086/HISPA-8086.md](8086/HISPA-8086.md) |
| Hispa-386 | 0.9.35 (de pruebas) | Más comodidad en Hispa Ventanas y la oficina; red cifrada en las órdenes de DOS; nombres largos | este documento |
| Hispa-486 | 0.9.35 (de pruebas) | Navegador completo con JavaScript, Direct3D y nombres largos | [docs/486/HISPA-486.md](486/HISPA-486.md) |
| Hispa-Pentium | 0.8.16 | Lo que digan las pruebas de la 0.8.16 en las tabletas (0.8.17); touchpads I2C, Wi-Fi Intel con WPA2 | [docs/PENTIUM.md](PENTIUM.md) y [docs/pentium/METAS.md](pentium/METAS.md) |
| Hispa-64 | 0.13.2 (de pruebas) | 4 procesadores en VirtualBox (0.13.3), la gráfica NVIDIA (etapa 14), juegos, oficina de 64 bits | [docs/64/HISPA-64.md](https://github.com/instcide-Es/hispados/blob/hispa64/docs/64/HISPA-64.md) (rama `hispa64`) |

Después de Hispa-64 vendrá Hispa-ARM. El estado de todo, al día: [hispados.es/estado.html](https://hispados.es/estado.html). Las fases de abajo cuentan cómo se ha ido haciendo Hispa-386 y lo que le queda.

## 0.1 — Núcleo mínimo ✅

- Sector de arranque FAT12 que carga `KERNEL.SYS` en `0070:0000`.
- INT 21h: consola, vectores, fecha/hora, versión 6.22, FAT12 de solo lectura con subdirectorios, handles, MCB, `EXEC` de `.COM` y `.EXE`, terminar y código de retorno, `TRUENAME`, `InDOS`.
- `COMMAND.COM` con las órdenes internas básicas y búsqueda en PATH.

## 0.2 — DOS de uso diario

- ✅ Discos duros: MBR con particiones, FAT16, INT 13h extendida (LBA), varias unidades (C:, D:…).
- ✅ `FDISK` (menú y línea de órdenes), `FORMAT` (FAT12/FAT16, `/S`, `/V`), MBR y arranque FAT16 propios.
- ✅ INT 25h/26h e IOCTL 440Dh; el núcleo relee las particiones tras FDISK sin reiniciar.
- ✅ Escritura FAT12/FAT16: crear, escribir, truncar, borrar, renombrar, `MKDIR`/`RMDIR`, atributos, fecha y hora (comprobada con `fsck.fat`).
- ✅ Particiones extendidas (05h, 0Fh, 85h) y unidades lógicas FAT12/FAT16 en la cadena de EBR, con las letras de MS-DOS (primarias de cada disco y después las lógicas de cada disco). `PARTIR` todavía no las crea.
- ✅ Funciones FCB (0Fh-28h) para programas antiguos, también con FCB extendidos y etiquetas de volumen.
- ✅ Compatibilidad comprobada con programas de FreeDOS (EDIT, DEBUG, MEM, XCOPY, FC, DELTREE, LABEL, SORT, FIND, MORE, TREE, ATTRIB, CHOICE, NANSI.SYS, CTMOUSE).
- ✅ `COMMAND.COM`: redirecciones `<`, `>`, `>>`, tuberías `|`, `COPY`, `DEL`, `REN`, `MD`, `RD`, `PAUSE`.
- ✅ `COMMAND.COM`: ficheros `.BAT` y `AUTOEXEC.BAT`, `SET` con asignación, `IF`, `GOTO`, `FOR`, `CALL`, `SHIFT`, `PROMPT`, `PATH`, `/C`, `/P`.
- ✅ Ctrl+C con INT 23h como DOS. Pendiente: Ctrl+Break (INT 1Bh) e INT 24h interactiva («Abort, Retry, Fail?»).
- Mensajes en español además de en inglés.
- ✅ `VELOCIDAD` (frenar el procesador para juegos antiguos: por el temporizador y, en 486 o superior, desactivando las cachés) y `LOADFIX` (cargar por encima de los primeros 64 KB); `tests/run_velocidad_tests.sh`. Salen en la lista de `AYUDA`, y `AYUDA VELOCIDAD` y `AYUDA LOADFIX` las explican.

## 0.3 — Drivers y memoria

- ✅ `CONFIG.SYS`: `DEVICE=`, `DEVICEHIGH=`, `INSTALL=`, `SHELL=`, `SET`, `LASTDRIVE=` (y `FILES=`, `BUFFERS=`… aceptadas).
- ✅ **`DOS=HIGH`** (y `DOS=LOW`; `DOS=HIGH,UMB` con HSPEMM cuelga además la memoria superior de la cadena de MCB): el código del núcleo y sus datos privados (historial, bloqueos de SHARE, texto de CONFIG.SYS) pasan a la HMA, que se pide al gestor XMS (función 01h) en cuanto lo carga un `DEVICE=`, como MS-DOS. Hasta entonces el código espera en lo más alto de la memoria convencional, para no dejar un hueco debajo de los controladores. El núcleo ocupa 20 KB de memoria convencional en vez de 52 (33 KB más libres). Abajo quedan los trozos de entrada de las interrupciones, la lista de listas, la SDA, la CDS, los DPB, la SFT, las cabeceras de dispositivo, los búferes de sector, las pilas y los datos de instancia de Windows. A20 queda abierta (XMS 05h) y se comprueba en cada entrada al núcleo y a la vuelta de los controladores, INT 13h, 23h, 24h y 28h. INT 21h AX=3306h (DH bit 4), INT 2Fh AX=4A01h/4A02h (HMA libre para otros) y `MEM`. Sin XMS o con la HMA ocupada: aviso y a la memoria convencional. Probado con HSPDPMI, Hispa Ventanas y Windows para Trabajo en Grupo 3.11 en modo 386 mejorado (`tests/run_hma_tests.sh`).
- Pendiente con la HMA: llevar allí los búferes de disco (`BUFFERS=`) con un búfer de paso abajo para los disquetes, y más datos del núcleo (caché de ISO 9660, tabla de unidades).
- ✅ Interfaz de drivers de DOS (`.SYS` de carácter y de bloque, *strategy*/*interrupt*, también en formato MZ), cabeceras y cadena de dispositivos reales; drivers propios `HSPRAM.SYS` y `HSPTEST.SYS`.
- INT 2Fh multiplex completo.
- ✅ **HSPXMS.SYS**: gestor XMS 3.0 (compatible con HIMEM), A20 y HMA; la memoria sale del mapa E820 y salta los huecos de la BIOS (MacBook Air 2012: 2 MB en 512 MB); probado con XMSTEST y con MEM de FreeDOS. También funciona HIMEMX de FreeDOS.
- ✅ **Menú de configuraciones de CONFIG.SYS** como MS-DOS 6.22 (`[menu]`, `MENUITEM`, `SUBMENU`, `MENUDEFAULT`, `MENUCOLOR`, `[common]`, `INCLUDE`, variable `CONFIG`) y opción **«Juegos»** en el disquete y la memoria USB (HSPEMM, `DOS=HIGH,UMB`, `DEVICEHIGH`/`LH`). `HSPUSB` funciona también en modo V86 (INT 15h AH=87h y VCPI). Pendiente: probarlo en equipos de verdad.
- ✅ **HSPEMM.SYS**: monitor V86 propio: EMS 4.0, VCPI 1.0 y UMB (`DOS=UMB`, `DEVICEHIGH`, `LH`), ver [HSPEMM.md](HSPEMM.md). Pendiente: importación global de EMM para Windows 386 mejorado con UMB en uso.

## 0.4 — Compatibilidad con Windows 3.1

Windows 3.1 se apoya en estructuras internas de DOS, no solo en la API pública. Hay que implementarlas igual que las documenta la Interrupt List:

- ✅ Lista de listas (52h) con cadena de DPB, CDS de DOS 4+ y cabecera NUL; 1Fh y 32h. Pendiente: SFT en el formato de DOS encadenadas desde la lista de listas.
- ✅ *Swappable Data Area* (5D06h/5D0Bh) con `ErrorMode`, `InDOS`, PSP y DTA en sus desplazamientos. Pendiente: secciones críticas INT 2Ah.
- Funciones de red y redirector 5Dh/5Eh/5Fh y difusión de arranque de Windows (INT 2Fh 1605h/1606h).
- Objetivos de prueba: Windows 3.1 en **modo estándar** primero (con HSPXMS.SYS) y después en **386 mejorado**, en QEMU y 86Box.
- Windows 3.1 no se distribuye: cada persona instala su propia copia.

## 0.5 — Drivers para hardware actual (DOS)

| Área | Driver | Notas |
|---|---|---|
| Vídeo | `HSPVBE` | VESA VBE 2.0/3.0, framebuffer lineal y modos panorámicos; API VBE para juegos y programas. |
| Ratón | `HSPMOUSE.COM` (INT 33h) | PS/2; USB a través de la emulación *legacy* de la BIOS y, más adelante, pila USB propia (UHCI/OHCI/EHCI/xHCI, HID). |
| Sonido | `HSPSB` | **Primera versión hecha (13/11/2026), en pruebas: `HSPSND /SB`, ver [HSPSB.md](HSPSB.md).** Tarjetas HDA y AC'97 con emulación de Sound Blaster 16 en modo V86 (HSPEMM atrapa los puertos de E/S y virtualiza el DMA), para que los juegos de DOS suenen: DSP 4.05 (8 y 16 bits, mono y estéreo, bloque único y autoinicio), IRQ, mezclador y FM OPL2 por síntesis. Falta: hardware real, los juegos en modo protegido (atrapar la E/S en HSPDPMI), OPL3, ADPCM y MPU-401. |
| Red | `HSPRED` (controlador de paquetes) | **Primer paso hecho (14/11/2026), en pruebas: ver [RED.md](RED.md).** `HSPRED.COM` con la interfaz de controlador de paquetes («packet driver») 1.09 (NE2000 PCI, RTL8139, e1000, 82574L, AMD PCnet y DEC Tulip probadas en QEMU; e1000 también en VirtualBox; RTL8168/8111 en un Toshiba NB250), pila TCP/IP propia (`lib/red.inc`: ARP, IPv4, ICMP, UDP, DHCP, DNS, TCP) y `CONFRED` (`IPCONFIG`), `PING` y `DESCARGAR` (HTTP/1.0); `tests/run_red_tests.sh`. Falta: hardware real (la RTL8168 del Lenovo A275), Marvell Yukon (HP Mini 5103), e1000e y virtio-net, una pila residente con varias conexiones (para WINSOCK.DLL) y HTTPS. |
| Wi-Fi (Hispa-486) | `HSPWIFI` (controlador de paquetes) | **Hecho el 18/11/2026, sin probar en la tarjeta: ver [WIFI.md](WIFI.md).** Broadcom BCM43224 (HP Mini 5103, MacBook Air 2012) con WPA2-Personal: residente de 4,6 KB y núcleo de 32 bits en memoria extendida (el controlador `brcmsmac` de Linux sobre una capa propia; 802.11 y WPA2 propios); orden `WIFI`; `tests/run_wifi_tests.sh` (tarjeta simulada). Falta: la prueba en el equipo, la ventana de Hispa Ventanas, 802.11n y 5 GHz, más tarjetas. |
| Batería por ACPI (Hispa-486) | `HSPACPI` | **Hecho el 18/11/2026, sin probar en los equipos: ver [ACPI.md](ACPI.md).** Los portátiles sin APM (HP Mini 5103, Toshiba NB250): residente de 1,6 KB que contesta INT 15h AX=530Ah con lo leído por ACPI y núcleo de 32 bits en memoria extendida (ACPICA de Intel sobre una capa propia); el indicador de la barra, sin tocar; `tests/run_acpi_tests.sh` (las DSDT de verdad de los dos equipos con un controlador embebido simulado, y QEMU con una batería de mentira). Falta: la prueba en los equipos. |
| Discos | `HSPAHCI`, `HSPNVME` | Acceso a SATA (AHCI) y NVMe cuando la BIOS no los ofrece por INT 13h. |
| USB | `HSPUSB` | **Hecho (13/11/2026): las cuatro clases de controladora** (UHCI, OHCI, EHCI con traspaso a las compañeras, xHCI), varias a la vez, con una capa común: memorias USB como unidades de DOS, teclado, ratón, mandos y concentradores. Ver [USB.md](USB.md). Falta: probar UHCI/OHCI/EHCI en hardware real, concentradores de USB 2.0 con aparatos de USB 1.x en un EHCI (hecho según la norma, sin probar), más de un xHCI, conectar en caliente teclado, ratón y mandos. |
| Mandos de juego | `HSPJOY` | **Primera versión hecha (13/11/2026), en pruebas: ver [MANDOS.md](MANDOS.md).** Hecho: USB (HID genéricos con su descriptor de informe y tipo Xbox 360) dentro de HSPUSB; `HSPJOY.COM` (puerto de juegos analógico con calibración; impresora: Atari/Commodore, Mega Drive, NES, Super Nintendo y PlayStation; INT 15h 84h; interfaz INT 2Fh D9h para HSPEMM y Hispa Ventanas; mando a teclado con `MANDO.INI`) y `MANDO.COM`. Falta: probar con hardware real, el puerto 201h virtual (con HSPEMM), los mandos digitales del puerto de juegos (GrIP, SideWinder), el puerto serie (diseño en MANDOS.md), conectar en caliente, y la API de Hispa Ventanas y el apartado «Mando» de Configuración. Pedido por Carlos (13/11/2026): mandos **USB** (HID genéricos y tipo Xbox 360) por HSPUSB; **puerto de juegos** de la tarjeta de sonido o suelto (201h: analógicos de 2 y 4 ejes, y digitales como Gravis GamePad Pro y SideWinder); **puerto serie** (SpaceOrb y volantes); **puerto de impresora** con cable casero DB9/DB25 (joysticks Atari y Commodore, y mandos originales de NES, Super Nintendo, PlayStation y Mega Drive). Los juegos de DOS lo ven como un mando clásico por INT 15h 84h y, con HSPEMM, por el puerto 201h virtual. Mando a teclado para juegos sin soporte de mando. API en Hispa Ventanas (juegos propios, Hispa-Nes...) y apartado «Mando» en Configuración. Después de juntar HSPEMM. |

## 0.6 — Drivers para Windows 3.1

| Área | Driver | Notas |
|---|---|---|
| Vídeo | `HSPVBE.DRV` + VxD | Driver de pantalla de Windows 3.1 sobre VBE: alta resolución y color de 16/24/32 bits. |
| Ratón | `HSPMOUSE.DRV` | Usa INT 33h de Hispa-DOS; puntero absoluto en máquinas virtuales. |
| Sonido | `HSPWAVE.DRV` (+ mezclador) | Driver MMSYSTEM (wave y MIDI por software) para HDA/AC'97 que habla con HSPSND, y driver de mezclador para que el control de volumen de Windows mueva el de HSPSND. Criterio de Carlos (13/11/2026): **convivir con los originales** — la tarjeta original con los controladores de Creative (instalador, utilidades de DOS y drivers de Windows 3.11) tiene que funcionar sobre Hispa-DOS como en MS-DOS, HSPSND no debe estorbarles (si están cargados o Windows toma la tarjeta, se aparta), y el usuario tiene que poder usar lo nuestro tanto en Hispa Ventanas como en Windows 3.11. |
| Red | `WINSOCK.DLL` (Winsock 1.1) | TCP/IP sobre los controladores de paquetes de la fase 0.5, para navegadores y clientes de correo de la época. |

Herramientas previstas para el código Win16: **Open Watcom** (libre), que genera ejecutables y drivers de 16 bits para Windows 3.x.

## Arranque en PCs actuales (UEFI)

**Puente ya hecho: HispaBIOS** (una aplicación UEFI que hace de BIOS para arrancar Hispa-DOS tal cual en equipos sin CSM; va en `\EFI\BOOT` de la memoria USB). Ver [HISPABIOS.md](HISPABIOS.md): la 0.2 (18/11/2026) arregla la parada en un PC actual (la pila sin alinear en las llamadas al firmware), elige dónde poner la BIOS según la memoria baja que deje el firmware y, si algo falla, lo dice y guarda `HISPABIOS.LOG` en la memoria. Falta la prueba en ese equipo. La 0.4 (18/11/2026) da reloj a los equipos de Intel recientes, que traen el 8254 parado (Monovate 14.1): le quita el bloqueo y, si no, saca la IRQ 0 del HPET o del reloj CMOS.

Muchos PCs modernos (más o menos desde 2020) ya no traen CSM (arranque de BIOS clásica). Acordado con Carlos (14/11/2026): **Hispa-DOS se queda con BIOS y CSM**, que es lo que tienen los equipos para los que existe; el arranque UEFI se hará **en Hispa 32** (hoy, Hispa-Pentium, que desde la 0.8.9 ya arranca por UEFI de 64 y de 32 bits; e Hispa-64), de forma nativa (cargador UEFI propio y controladores propios de disco y pantalla), no con una BIOS prestada. Queda anotada como posible puente, sin compromiso, la opción de CSMWrap (SeaBIOS como CSM desde una aplicación UEFI), que obliga a quitar el Secure Boot y no funciona en todas las placas.
