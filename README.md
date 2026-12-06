<p align="center"><img src="docs/logo/hispados.svg" alt="Logo de Hispa-DOS: un disquete con la H y el cursor" width="128" height="128"></p>

# Hispa-DOS

**La familia de sistemas operativos libres en español, compatibles con MS-DOS, para devolver a la vida los ordenadores viejos.** Es parte de **Rescoldo**: [hispados.es](https://hispados.es).
*A family of free Spanish operating systems, MS-DOS compatible, to bring old PCs back to life.* — [English below](#english)

**Pruébalo sin instalar nada, en el navegador (también en el móvil): [hispados.es](https://hispados.es).**

**¿Te animas a echar una mano?** No hace falta saber programar: probarlo en un equipo de verdad y contarnos cómo ha ido ya ayuda muchísimo. Mira [cómo colaborar](CONTRIBUTING.md) y, si te gusta, dale una ⭐.

Cada sistema de la familia se llama por el **procesador mínimo** que necesita. Van del ordenador más antiguo al más moderno: busca el procesador de tu equipo y mira cuál le toca.

| | Para qué ordenadores | Estado | En este repositorio |
|---|---|---|---|
| **Hispa-8086** | 8086, 8088, V20, 80186 y 286 (PC, XT y AT) | **0.17** ([publicación](https://github.com/instcide-Es/hispados/releases/tag/hispa8086-0.17): tres disquetes de 360 K a 1,44 M), con Hispa-BASIC, INSTALAR, la oficina (Pluma y Cuentas), dos juegos y los controladores de DOS de otros; el núcleo, por debajo de 16 K | [`h8086/`](h8086/) · [plan](docs/8086/HISPA-8086.md) |
| **Hispa-386** | 386 y posteriores: DOS 6.22 con su escritorio **Hispa Ventanas**, oficina y juegos; instala **Windows 3.11** del usuario sin fallos | **0.9.37**, de pruebas ([publicación](https://github.com/instcide-Es/hispados/releases/tag/v0.9.37): memoria USB, CD y disquetes) | la raíz (lo que sigue en esta página) |
| **Hispa-486** | Lo de los 90: escritorio con menú Inicio, programas de Windows de 32 bits, DirectX, Wi-Fi, batería y **dos navegadores web** (uno es NetSurf con JavaScript) | **0.9.37**, de pruebas, en la misma publicación | [`docs/486/`](docs/486/) |
| **Hispa-Pentium** | Pentium o superior (la gama de Windows XP): **sistema nuevo de 32 bits, sin DOS**, escrito entero en Castel, con escritorio al estilo de XP | **0.8.16** ([publicación](https://github.com/instcide-Es/hispados/releases/tag/hispa-pentium-0.8.16): CD y memoria USB, por BIOS o UEFI): Bluetooth también en las tabletas, mandos de juegos con «Probar mandos» y «Configurar mando», las consolas Hispa-Nes, Hispa-System e Hispa-Spectrum, modo tableta con teclado en pantalla y corrector, formatear y particionar, exFAT (leer y escribir) y NTFS (solo leer), API multimedia y CD de música. Y lo de antes: Explorador, Navegador (NetSurf con JavaScript), oficina de 32 bits (Pluma 2, Cuentas 2, Pintura 2…), Correo, Agenda, Reproductor, juegos, Wi-Fi, sonido, Escudo (antivirus y cortafuegos), usuarios con contraseña, programas de Windows de 32 bits con DirectX y OpenGL, y actualizaciones firmadas por Internet. Probado en portátiles y tabletas de verdad (HP Mini 5103, Toshiba NB250, MacBook Air, ThinkPad, ASUS, Acer One 10…) | [`castel/nucleo32/`](castel/nucleo32/) · [cómo está hecho](docs/PENTIUM.md) |
| **Hispa-64** | Los PC de hoy (x86-64): núcleo nuevo de 64 bits escrito en Castel | **0.13.2, de pruebas** ([publicación](https://github.com/instcide-Es/hispados/releases/tag/hispa64-0.13.2): CD, disco para VirtualBox y memoria USB): etapas 0 a 13 hechas (el navegador Ladybird, se instala y se actualiza con firma, Wi-Fi, varios usuarios y Secure Boot con clave propia). Todavía no es para el uso diario | rama [`hispa64`](https://github.com/instcide-Es/hispados/tree/hispa64) · [plan](https://github.com/instcide-Es/hispados/blob/hispa64/docs/64/HISPA-64.md) |
| **Castel** | El lenguaje de programación de sistemas, en español, de la familia Pascal/Oberon | Compilador escrito en Castel que se compila a sí mismo en 32 y en **64 bits** (CASTEL64, punto fijo en 0,27 s) y es el **compilador cruzado de toda la familia** (16, 32 y 64 bits); Hispa-Pentium se compila dentro de sí mismo · [Castel de 64 bits](castel/docs/CASTEL64.md) | [`castel/`](castel/) |

Después de Hispa-64 vendrá **Hispa-ARM** (Raspberry Pi y equipos ARM). El estado de cada uno, al día: [hispados.es/estado.html](https://hispados.es/estado.html). Todos los Hispa se actualizan solos por Internet desde [actualiza.hispados.es](http://actualiza.hispados.es/ultima.txt). Más en [docs/VISION.md](docs/VISION.md).

---

## Hispa-386

**Sistema operativo libre compatible con MS-DOS 6.22, escrito desde cero, con drivers para hardware actual y su escritorio, Hispa Ventanas.**

```
Hispa-DOS 0.9 - núcleo compatible con MS-DOS 6.22
(C) 2026 Carlos Sanz y colaboradores de Hispa-DOS - GPL-2.0 o posterior

Iniciando Hispa-DOS...  F5 = arranque limpio  ·  F8 = menú de arranque
HSPXMS 0.1: gestor XMS 3.0, 129856 KB de memoria extendida

Intérprete de órdenes de Hispa-DOS 0.9
Escriba AYUDA para ver la lista de órdenes.

A:\>DIR /W

 El volumen de la unidad A es HISPADOS
 Directorio de A:\

KERNEL.SYS     COMMAND.COM    README.TXT     AUTOEXEC.BAT   [HISPADOS]
[BAT]          [DOCS]         [BIN]          HELLOEXE.EXE   CONFIG.SYS
       10 archivo(s)         48.931 bytes
                1.296.384 bytes libres
```

## Objetivos

1. **Compatibilidad con MS-DOS 6.22**: la misma API (INT 21h, INT 2Fh, PSP, MCB, FCB, drivers `.SYS`), para que los programas de DOS funcionen sin cambios.
2. **Compatibilidad con Windows 3.1** (modo estándar y 386 mejorado) sobre Hispa-DOS.
3. **Drivers actuales** para DOS y para Windows 3.1: vídeo (VESA/VBE, alta resolución), ratón (PS/2 y USB), sonido (HDA/AC'97 y compatibilidad Sound Blaster) y red con TCP/IP.
4. **Código abierto** y sin código de Microsoft: todo se escribe a partir de documentación pública (Ralf Brown's Interrupt List, especificación FAT, formato MZ, especificaciones de hardware).

El plan completo, por fases, está en [docs/ROADMAP.md](docs/ROADMAP.md).

## El proyecto: Rescoldo

Hispa-DOS es la primera pieza de **Rescoldo**, la familia de programas libres en español para devolver a la vida los ordenadores viejos.

**Hispa-DOS es la familia de sistemas operativos**, uno para cada clase de ordenador, con el nombre del **procesador mínimo** que necesita (los tres primeros, con DOS por debajo; desde Hispa-Pentium, con núcleo propio):

- **Hispa-8086** — 8086, 8088, V20, 80186 y 286: un núcleo de 16 bits propio (versión 0.17, en [`h8086/`](h8086/)), con Hispa-BASIC compatible con GW-BASIC. Probado con las ROM originales del IBM PC, del XT y del AT.
- **Hispa-386** — 386 o superior: **este repositorio** (rama `hispados-0.9`). Trae su escritorio con ventanas, **Hispa Ventanas**, con sus grupos de programas: Accesorios, **Productividad** (Pluma, Cuentas, Facturas, Datos, Lector, Publicaciones, Presentaciones), Juegos (con los emuladores Hispa-Nes, Hispa-System, Hispa-Snes e Hispa-Drive) y Sonido. Deja instalar la copia de **Windows 3.11** de cada uno, sin emuladores que le quiten memoria.
- **Hispa-486** — el escritorio de los 90 con menú Inicio, programas de Windows de 32 bits (Hispa32, con DirectX), Wi-Fi, batería por ACPI y dos navegadores: el propio, con JavaScript, y el completo (NetSurf con JavaScript, iconos y letras de la web).
- **Hispa-Pentium** — el primer sistema **sin DOS**: núcleo de 32 bits con memoria protegida y varios programas a la vez, escrito entero en **Castel**, con escritorio al estilo de XP (Explorador, dock, menú Inicio), oficina, Hispa-PDF, red por cable y Wi-Fi, sonido, antivirus Escudo, programas de Windows de 32 bits, usuarios con contraseña, Panel de control, Reproductor de música, Correo, juegos, Bluetooth, mandos y consolas, modo tableta y actualizaciones firmadas por Internet. Versión 0.8.16 ([docs/PENTIUM.md](docs/PENTIUM.md)).
- **Hispa-64** — los PC de hoy (x86-64): núcleo nuevo de 64 bits en Castel, con escritorio, el navegador Ladybird, red y Wi-Fi, varios usuarios, instalación y actualizaciones firmadas. Versión 0.13.2, **de pruebas** (rama [`hispa64`](https://github.com/instcide-Es/hispados/tree/hispa64)). Después, **Hispa-ARM**.
- **Castel** — el lenguaje de programación de sistemas, en español, de la familia Pascal/Oberon (en [`castel/`](castel/)). El nombre **Castel** es un recorte de «**castel**lano». Su compilador se compila a sí mismo en 16, 32 y 64 bits, y CASTEL64 compila para toda la familia ([castel/docs/CASTEL64.md](castel/docs/CASTEL64.md)); los programas hechos con Castel pueden tener la licencia que quiera su autor ([excepción de biblioteca](castel/biblioteca/EXCEPCION.TXT)).

Web del proyecto, con una demostración que arranca Hispa-8086, Hispa-386, Hispa-486 e Hispa-Pentium en el propio navegador: **[hispados.es](https://hispados.es)**.

## Descargar y probar

Las imágenes listas para usar están en **[Releases](https://github.com/instcide-Es/hispados/releases)**:

| Archivo | Para qué |
|---|---|
| `00-cd-hispa386.iso` / `00-cd-hispa486.iso` | CD arrancable de Hispa-386 / Hispa-486: arranca en los PC de los 90 sin USB e instala sin pedir disquetes ([docs/CD.md](docs/CD.md)). |
| `00-usb-hispa386.zip` / `00-usb-hispa486.zip` | Imagen de 512 MB para memoria USB: descomprímela y grábala con Rufus («Imagen DD»), balenaEtcher o `dd`. Arranca en PCs con BIOS (o UEFI con CSM) y se instala desde su primer menú. |
| `01-disquete-arranque.img` … `06-disquete-internet2-opcional.img` | Los disquetes de 1,44 MB, numerados en el orden en que se usan (Hispa-386: del 01 al 03; Hispa-486: del 01 al 05). |

**Sin instalar nada:** [hispados.es](https://hispados.es) lo arranca emulado en el navegador.

**Instalar:** descarga `00-usb-hispa386.zip` (o `00-usb-hispa486.zip`) de la última versión, descomprime el `.img`, grábalo en un USB con Rufus («Imagen DD») o con `dd` (o graba el CD, o usa el disquete), arranca y elige **«2. Instalar Hispa-DOS en el disco duro»** en el primer menú: el programa de instalación, con pantallas azules como el de MS-DOS 6.22, lo deja en el disco duro ([docs/CD.md](docs/CD.md)). También con la orden `INSTALAR`.

**Actualizar por red:** con Hispa-386 en el disco duro y la red configurada, escribe `ACTUALIZAR`: comprueba si hay versión nueva, la descarga y la instala sola, conservando tus ajustes. Ya no hace falta el USB.

Probar en QEMU: `qemu-system-i386 -m 32 -cdrom 00-cd-hispa386.iso` (o `-fda 01-disquete-arranque.img`).

**Requisitos:** procesador **386 o superior** (386, 486, Pentium...) y 640 KB de memoria; para Hispa Ventanas, además memoria extendida (2 MB o más). En un 8086, 186 o 286 Hispa-386 lo dice al arrancar en vez de colgarse: para esos equipos está **Hispa-8086** ([`h8086/`](h8086/)).

La 0.9 es una **versión de pruebas**: la 0.9.37 pasa 14.250 comprobaciones automáticas en emuladores, pero falta probarla en más PCs reales. Si encuentras un fallo, abre una *issue* contando el equipo (o el emulador) y qué pasó. Si es un **fallo de seguridad**, no lo cuentes en una *issue* pública: avísanos en privado, como dice [SECURITY.md](SECURITY.md).

## Novedades

| Versión | Qué trae |
|---|---|
| 0.9.37 | **Facturas con numeración legal y los bajos de la auditoría**: `FACTURAS.HVP` con borrador y emitida, el número al emitir (sin huecos ni repetidos), rectificativas en la serie R, fecha de expedición y de operación, `FACTURAS.DAT` versión 2 (los de la 1 con números repetidos se abren con aviso y la marca «repetida (v1)»), el punto de los millares, y «Texto»/«Exportar» ya no pisan `FACTURAS.DAT`; `hvl_leer` da CF=1 si no puede leer; HSPEMM (V86CHK, la DDS de VDS entera, XMS 12h con BX=0), el núcleo (41h, 3Ah, 3Ch y 13h escriben la entrada antes de soltar la cadena), DEL ????????.???, MOVER, FOR anidado, REN, REVISAR /F, XCOPIAR /S, PCMBOOT y HSPPCM (INT 2Fh) |
| 0.9.36 | **Las tarjetas CardBus y el ratón USB que miente**: `HSPPCM.SYS` y `PCMCIA` manejan los puentes CardBus (TI PCI1250 y los demás 0607h) y sus tarjetas de 16 bits por ExCA ([docs/PCMCIA.md](docs/PCMCIA.md)); `HSPUSB` pone los ratones USB en el protocolo de informe y los lee por su descriptor, como Windows y Linux (la X perdida del HP OmniBook 4100, [docs/USB.md](docs/USB.md)); `ACTUALIZAR` solo usa una lista de versiones firmada hace menos de 21 días (avisa a los 7). Y los arreglos de la auditoría de diciembre: el núcleo (la huella del disquete sin número de serie, la FAT a medias al disco antes de INT 25h/26h y al cambiar de disco, crear sin handle no vacía nada, nombres con dos puntos y rutas de más de 127, el FCB por su SFT), el intérprete (redirecciones y handles tras Ctrl+C, SET sin pisar los MCB, «COPY A+A», poca memoria al arrancar), HSPXMS (handle 0 sin pasar de la HMA), HSPEMM y HSPPCM (la ventana de PCMCIA fuera del marco EMS), ACPI (el montón y lo de por encima de 4 GB), HSPUSB, HSPRED, HSPNDIS, HSPCD, HSPSND, HispaBIOS, BearSSL y las galletas del Navegador |
| 0.9.35 | **La red por tarjeta PCMCIA**: `HSPPCM.SYS` configura las tarjetas de red NE2000 PC Card (como la Accton EN2216) y `HSPRED` las usa como una tarjeta más ([docs/PCMCIA.md](docs/PCMCIA.md), [docs/RED.md](docs/RED.md)); los arreglos de la auditoría del 02/12/2026: HSPEMM hace el DMA del disquete al marco EMS o a los UMB por un búfer intermedio cuando sus páginas no son seguidas (antes el DMA seguía por la memoria de al lado), HSPDPMI cuenta y pone tope a los marcos anidados de anillo 0, HSPNDIS mira la INT 60h antes de unirse al MAC y vuelve bien de ReceiveLookahead, y Datos copia con tope |
| 0.9.34 | **Tarjetas PCMCIA** en los portátiles de los 90: `HSPPCM.SYS` hace de una tarjeta CompactFlash (con su adaptador PC Card) un disco más, que se mete y se saca en marcha, y avisa al núcleo cuando la tarjeta cambia; `PCMCIA.COM` dice qué hay en cada ranura y la quita con seguridad (y no dice que se saque si no ha podido vaciar la caché); `PCMBOOT.SYS` arranca Hispa-486 desde la tarjeta aunque la BIOS no sepa ([docs/PCMCIA.md](docs/PCMCIA.md)); en el núcleo, los arreglos de la auditoría del 02/12/2026: un primer clúster fuera de rango ya no escribe fuera del área de datos, los nombres que empiezan por σ (E5h) ya no nacen borrados y 6Ch «sustituir» respeta los archivos de solo lectura (error 5); `FORMATEA B: /AYUDA` ya no formatea sin preguntar (se tomaba por /AUTOTEST), PARTIR, en un disco sin LBA, da error en vez de escribir en otra partición, `PARTIR /BORRARTODO` pregunta antes de vaciar la tabla y ACTUALIZAR solo borra su propia carpeta `C:\ACTUALIZA`; en Hispa-486, los navegadores guardan el código de las páginas por su contenido (una web ya no puede colar su guion en otra) |
| 0.9.33 | **El CD de música**: HSPCD 0.2 lo toca (por la salida del lector o, con la extracción digital, por la tarjeta de sonido) y da la interfaz de MSCDEX a los programas y juegos de la época; `CDMUSICA` para escucharlo desde DOS; en Hispa-486, el **Reproductor** de Hispa-Pentium (`\HISPA32\REPRODUC.EXE`) y el CD de sonido de los juegos de Windows (MCI «cdaudio», como en Windows); **HSPCDX**, el CD con el driver de DOS del lector (el del fabricante), que convive con HSPCD; con HispaBIOS (UEFI), el **teclado español** (la Ñ, «\» con AltGr + º) y HSPCD toma solo el puerto del lector; HSPNDIS /P se queda como packet driver |
| 0.9.32 | **Controladores de DOS de otros**, como los carga MS-DOS: los *packet drivers* del fabricante (o los de Crynwr) en lugar de HSPRED, también en la memoria superior con HSPEMM (que ahora tiene VDS); las tarjetas que solo traen un driver **NDIS 2** (`.DOS`), con nuestro gestor de protocolos HSPPMAN y nuestro HSPNDIS (primera versión); los `.SYS` comprimidos con UPX y los discos que cambian de tamaño (SRDISK); DESCARGAR pregunta antes de sustituir un archivo; Hispa-486 deja al instalar la semilla del azar de las conexiones cifradas |
| 0.9.31 | **Actualizaciones firmadas**: ACTUALIZAR solo instala lo que lleve la firma Ed25519 de Hispa-DOS y el SHA-256 de cada paquete, sin escribir fuera de su carpeta y sin dejar el equipo sin arrancar si el disco se llena; guardar sin perder el original en toda la oficina; navegadores de Hispa-486 sin galletas a otros sitios (CORS); 4.ª opción de arranque «Juegos sin EMS» (más memoria) |
| 0.9.30 | Instalar la copia de **Windows 3.11** de cada uno sobre Hispa-DOS sin fallos: WINCONF, ratón dentro de Windows y una opción de arranque sin emuladores |
| 0.9.29 | **C: siempre es el disco duro**, la memoria USB es X: y el disco de arranque está protegido; reiniciar sin ruido en los altavoces; F8 paso a paso |
| 0.9.28 | CD arrancables, programa de instalación de pantallas azules, apagar sin perder nada, cable o Wi-Fi, resolución a la medida |
| 0.9.27 | DirectX en Hispa-486, navegador completo (NetSurf), ratón y teclado USB al arrancar por UEFI |
| 0.9.26 | Primera versión con Hispa-386 e Hispa-486; FAT32, Wi-Fi, letras con acento y euro |

Todas, con sus imágenes, en [Releases](https://github.com/instcide-Es/hispados/releases).

## Estado (versión 0.9 de pruebas)

| Pieza | Estado |
|---|---|
| Sector de arranque FAT12 | ✅ carga `KERNEL.SYS` |
| Núcleo: consola (INT 21h 01-0Ch), vectores, fecha/hora, versión 6.22 | ✅ |
| Sistema de ficheros FAT12: abrir/leer/buscar, subdirectorios, CD | ✅ |
| Handles (3Dh-46h), SFT y JFT en el PSP | ✅ |
| Memoria con cadena de MCB (48h/49h/4Ah) | ✅ |
| Ejecución de `.COM` y `.EXE` (MZ con reubicaciones), entorno, código de retorno | ✅ |
| `COMMAND.COM`: VER, DIR, TYPE, CD, ECHO, SET, MEM, DATE, TIME, VOL, CLS, HELP, EXIT, búsqueda en PATH | ✅ |
| Discos duros: MBR, particiones, FAT16, LBA, varias unidades (A:, C:, D:…) | ✅ |
| `FDISK.COM`: crear, activar, borrar y ver particiones (menú y `/STATUS` `/PRI` `/ACT` `/DEL` `/MBR`); `/FAT32` o la pregunta del menú: compatibilidad con discos grandes, como MS-DOS 7.1 | ✅ |
| `FORMAT.COM`: FAT12 (disquetes), FAT16 y FAT32 (discos duros, hasta 2 TB; ver docs/486/HISPA-486.md, «Discos grandes y FAT32»), `/S` para disco de arranque, `/V` | ✅ |
| Arranque desde disco duro (MBR + sector de arranque FAT16) | ✅ |
| INT 25h/26h, IOCTL 440Dh (parámetros de unidad) | ✅ |
| Escritura FAT12/FAT16: crear, escribir, truncar, borrar, renombrar/mover, MKDIR/RMDIR, atributos, fecha | ✅ |
| Entrada/salida estándar redirigible (funciones 01h-0Ah por los handles 0 y 1) | ✅ |
| `COMMAND.COM`: COPY (comodines, `+`, `COPY CON`), DEL/ERASE, REN, MD, RD, PAUSE, `>` `>>` `<` y tuberías `\|` | ✅ |
| Ficheros por lotes: `%0`-`%9`, `%VAR%`, `@`, ECHO ON/OFF, IF, GOTO, FOR, CALL, SHIFT; `AUTOEXEC.BAT` | ✅ |
| SET, PATH, PROMPT (`$P $G $N $D $T $V $_`…), `COMMAND /C` y `/P` | ✅ |
| `CONFIG.SYS`: DEVICE(HIGH), INSTALL, SHELL, SET, LASTDRIVE, FILES, BUFFERS… | ✅ |
| Drivers `.SYS` reales (carácter y bloque, también MZ), cadena de dispositivos, lista de listas | ✅ |
| `HSPRAM.SYS` (disco RAM) y `HSPTEST.SYS` (dispositivo de ejemplo) | ✅ |
| Funciones FCB (DOS 1.x), SDA (5D06h/5D0Bh), EXEC 4B01h/4B03h, 26h/55h, 65h (país CP437), Ctrl+C | ✅ |
| Probado con programas reales de FreeDOS: EDIT, DEBUG, MEM, XCOPY, FC, DELTREE, LABEL, SORT, FIND, MORE, TREE, ATTRIB, CHOICE, NANSI.SYS, CTMOUSE | ✅ |
| `HSPXMS.SYS`: gestor XMS 3.0 propio (A20, HMA, bloques, movimientos, 32 bits); la memoria sale del mapa E820 de la BIOS y salta sus huecos | ✅ |
| Memoria para los programas (juegos): con XMS, `COMMAND.COM` solo deja 2 KB residentes (el resto se guarda en memoria extendida mientras corre el programa); `tests/juegos/lab.sh`, laboratorio de compatibilidad con un ISO propio de juegos | ✅ |
| `DOS=HIGH`: el código del núcleo en la memoria alta (HMA); unos 33 KB más de memoria convencional. INT 2Fh 4A01h/4A02h (HMA libre) y `MEM` lo dice | ✅ |
| `HSPDPMI.COM`: servidor DPMI 0.9 propio (clientes de 16 y 32 bits, memoria de XMS; los programas de DJGPP funcionan sin CWSDPMI) | ✅ |
| `HSPEMM.SYS`: monitor V86 propio (como EMM386): EMS 4.0, VCPI 1.0 (DOS/4GW: Doom, Duke Nukem 3D…) y memoria superior (`DOS=UMB`, `DEVICEHIGH`, `LH`); `HSPDPMI` pasa a cliente VCPI. Ver [docs/HSPEMM.md](docs/HSPEMM.md) | ✅ en pruebas |
| Estructuras internas de DOS 4+: SDA, CDS, cadena de DPB, lista de listas; 1Fh/32h | ✅ |
| Sonido: `HSPSND` (Sound Blaster 2.0/Pro/16, Intel HD Audio y AC'97; pone la variable `BLASTER`) y `PLAYWAV`/`SONAR` | ✅ |
| Volumen: `HSPSND /VOL:n`, `SONIDO` (`n`, `+`, `-`, `/M` silencio, `/A` con las flechas) y teclas Ctrl+Alt+↑/↓/Fin y multimedia; `HSPSND /INFO` diagnostica la tarjeta (códec HD Audio, salidas, EAPD, GPIO, camino elegido) | ✅ |
| **Mezclador por fuentes** (HSPSND, interfaz 4): General, Sonidos, Música, CD, Línea, Micrófono y Altavoz del PC, cada uno con su volumen, silencio y balance, «Sonar» y «Grabar», graves y agudos y ganancias, en el mezclador de cada tarjeta (SB16, SB Pro, AC'97, HD Audio; con `/SB`, combinado con lo que escribe el juego). Se guarda solo en `\HISPADOS\SONIDO.INI` y HSPSND lo pone al arrancar. En Hispa Ventanas, el **Mezclador** (grupo «Sonido», o doble clic en el altavoz de la barra). Ver [docs/MEZCLADOR.md](docs/MEZCLADOR.md) | ✅ en pruebas (QEMU) |
| Imagen para memoria USB (arrancar o instalar con `INSTALL`) | ✅ |
| `HSPUSB.SYS`: USB nativo con **todas las controladoras** (UHCI y OHCI de USB 1.x, EHCI de USB 2.0 con sus compañeras, y xHCI de USB 3; varias a la vez): memorias USB, teclado, ratón, mandos y concentradores sobre cualquiera de ellas. Ver [docs/USB.md](docs/USB.md) | ✅ xHCI; UHCI, OHCI y EHCI en pruebas (QEMU; falta hardware real) |
| `HSPUSB.SYS`: concentradores USB (hubs, también encadenados), `/INFO` (árbol de dispositivos) y arranque desde memoria USB sin perder el disco (`/U`) | ✅ |
| `HSPCD.SYS`: lectores de CD/DVD (ATAPI) e ISO 9660 en el núcleo (solo lectura) | ✅ |
| `SYS.COM`, `INSTALAR` (instalar en un disco duro), `KEYB SP` (teclado español, AltGr) | ✅ |
| Órdenes y mensajes en español (AYUDA, COPIAR, BORRAR, LISTAR…), historial de órdenes y edición de la línea (flechas, Inicio, Fin, Supr, Insertar, Ctrl+flechas por palabras, Tab para completar: en la orden solo programas .COM, .EXE y .BAT, en los parámetros todos los archivos y carpetas) | ✅ |
| Teclas que faltan en los portátiles de Apple (`TECLADO SP /MAC`, automático si el equipo es de Apple): Ctrl+Retroceso = Supr, Alt+Retroceso = Insertar, Alt+←/→ = Inicio/Fin, Alt+↑/↓ = RePág/AvPág | ✅ |
| `EDIT`/`EDITAR` (editor), `GESTOR` (gestor de archivos), `SYSINFO`/`INFO` (propiedades del sistema) | ✅ |
| `EQUIPO` (informe del hardware en texto: procesador, BIOS, SMBIOS, ACPI, memoria, VESA y EDID, PCI con el nombre de cada clase, de quién es cada controlador USB, discos, residentes, Sound Blaster, puertos) y `DIAGNOSTICO` (lo guarda con los volcados en binario en `\INFORMES\EQUIPOnn` de la unidad de arranque). Ver [«Informe del equipo»](#informe-del-equipo-equipo-y-diagnostico) | ✅ en pruebas (QEMU; falta hardware real) |
| Teclado y ratón USB nativos (HID) y ratón PS/2 y touchpads de portátil (`HSPRATON`, INT 33h: por la BIOS o, si no lo ofrece o el ratón tiene rueda, directamente por el controlador 8042; `HSPRATON /INFO` enseña el diagnóstico y `/BIOS` o `/DIRECTO` fuerzan la vía) | ✅ |
| Mandos de juego: `HSPJOY` y `MANDO`. USB (HID genéricos, con su descriptor de informe, y tipo Xbox 360, por `HSPUSB`), puerto de juegos analógico (201h, con calibración) y mandos de NES, Super Nintendo, PlayStation, Mega Drive y joysticks Atari/Commodore por el puerto de impresora con un cable casero. Los juegos los ven por INT 15h 84h o como teclas (`MANDO.INI`). Ver [docs/MANDOS.md](docs/MANDOS.md) | ✅ en pruebas (falta hardware real) |
| CD/DVD también en SATA (AHCI); menú de arranque propio con F5 y F8 | ✅ |
| Menú de configuraciones en `CONFIG.SYS` (`[menu]`, `MENUITEM`, `SUBMENU`, `MENUDEFAULT`, `MENUCOLOR`, `[common]`, `INCLUDE`, variable `CONFIG`) y opción «Juegos» en el disquete y la memoria USB | ✅ en pruebas |
| SHARE en el núcleo (bloqueos y modos de compartición) | ✅ |
| Sistema en `\HISPADOS` con nombres en español y `ALIAS.INI` con los clásicos (EDIT, FORMAT, XCOPY…) | ✅ |
| `APAGAR` y `REINICIAR`: escriben antes lo pendiente en el disco; apagan por ACPI (S5, con el `\_S5` de la DSDT o las SSDT), por APM o, si no se puede, dejan «Ya puede apagar el equipo.» en letras grandes; reinician por el `RESET_REG` de ACPI, el 8042, el puerto CF9h o un triple fallo. `/INFO` dice qué han encontrado. También desde el botón «Salir» de Hispa Ventanas | ✅ en pruebas (QEMU; falta hardware real) |
| Órdenes: MOVER, ATRIBUTO, ARBOL, BUSCAR, ORDENAR, PAGINAR, ELEGIR, BORRARARBOL, EXPANDIR, ETIQUETA; MEM `/C /F /M /D /P` | ✅ |
| `VELOCIDAD` (frena el procesador para los juegos antiguos: `25%`, `486`, `386`, `XT`, o solo mientras corre un programa) y `LOADFIX` (carga un programa por encima de los primeros 64 KB) | ✅ |
| `TECLA` (diagnóstico del teclado: enseña el código en crudo —código de rastreo— de cada tecla, también de las modificadoras Ctrl/Alt/Mayús que INT 16h no ve; se engancha a INT 15h 4Fh como KEYB, distingue pulsar/soltar y las teclas extendidas `E0`, y muestra el estado de modificadores de la BIOS; se sale con F10 o escribiendo `FIN`, sin depender de Esc ni Ctrl) | ✅ |
| `PROTECTOR` (protector de pantalla en modo texto, residente, de 2,4 KB: la «Lluvia verde», columnas de letras verdes que caen; `PROTECTOR 5` salta tras 5 minutos sin tocar el teclado ni el ratón, `/YA` lo enseña, `/NO` lo quita; una tecla o el ratón lo quita sin que la tecla llegue al programa y la pantalla queda exactamente igual; nunca con gráficos ni dentro de Hispa Ventanas, que tiene el suyo con el mismo dibujo) | ✅ en pruebas |
| Cambiar de disco sin reiniciar: disquetes (360 KB a 2,88 MB), CD/DVD y memorias USB; «La unidad no está preparada» | ✅ |
| Windows for Workgroups 3.11 en modo 386 mejorado (cada uno con su copia; ver [docs/WINDOWS.md](docs/WINDOWS.md)) | ✅ en pruebas |
| **Hispa Ventanas**, etapas 2 y 3: `VENTANAS` abre el entorno gráfico propio (VESA 640×480 a 1024×768 de 256 colores o color verdadero, o VGA de 16 colores; fuente y aspecto propios) con ventanas que se mueven, cambian de tamaño, se maximizan y se minimizan, menús, cuadros de diálogo y los primeros programas: Centro de programas (con grupos y accesos directos, también a los juegos y programas de Hispa-DOS, que se ejecutan con toda la memoria y vuelven a Hispa Ventanas; el grupo «Juegos de DOS» se llena solo con los juegos de `C:\JUEGOS`, y cada acceso puede llevar su velocidad, LOADFIX y Sound Blaster emulada), Bloc de notas, Calculadora y Reloj, el volumen en la barra y, como programas aparte (módulos .HVP que se abren como ventanas), los primeros juegos propios, Culebra, Campo de minas, Bloques, Solitario (baraja francesa o española), Tragabolas y Almacén, Pintura, el programa de dibujo (lee y guarda BMP), y el Reproductor de sonido (para probar la tarjeta: sonido de prueba propio, izquierda y derecha, tono de 440 Hz y archivos WAV; al cambiar el volumen suena una campanita). **Botón derecho**: menús contextuales en los iconos y el fondo de los grupos, la barra de título, el escritorio y los cuadros de texto; también con Mayús+F10, la tecla de menú y, para los Mac y los touchpads de un botón, Ctrl+clic. Ver [docs/VENTANAS.md](docs/VENTANAS.md) | ✅ en pruebas |
| **Productividad** (grupo de Hispa Ventanas, desde la 0.9.18): **Pluma**, procesador de textos con formato, menús completos, barra de iconos, párrafos justificados, sangría, viñetas, numeración, Reemplazar, Ir a, contar palabras y **20 tipos de letra** compartidos (`TIPOS.DAT`); **Cuentas**, hoja de cálculo (SUMA, PROMEDIO, MAX, MIN, CONTAR, REDONDEAR, ABS y %); y **Facturas**, la economía de una casa o de un pequeño negocio (emitidas y recibidas, IVA y retención, resumen por trimestres). En Accesorios, además, **Terminal** (Hispa-DOS en una ventana) y **Teclado** (enciende la tecla pulsada y deja cambiar teclas raras de un portátil) | ✅ en pruebas |
| **Sound Blaster 16 emulada** (`HSPSND /SB`, con HSPEMM) para que los juegos de DOS suenen en equipos con solo HD Audio o AC'97: DSP, DMA, IRQ, mezclador y FM AdLib (OPL2). Ver [docs/HSPSB.md](docs/HSPSB.md) | ✅ en pruebas (QEMU; falta hardware real y los juegos en modo protegido) |
| **Hispa-Nes**: la primera de las consolas de cada época. Emulador propio (código de sala limpia), compatible con los cartuchos de la NES en formato iNES: procesador 6502 completo, imagen por líneas, sonido por HSPSND, teclado y mandos de HSPJOY, cartuchos de los tipos 0, 1, 2, 3, 4, 7 y 66 y partidas con pila en archivos .SAV. Es un módulo de Hispa Ventanas (`HISPANES.HVP`) y trae un juego nuestro, Cometas (`HISPA1.NES`), escrito en ensamblador de 6502 y ensamblado aquí (`tools/asm6502.py`). Las ROM comerciales no van en el proyecto. Ver [docs/HISPANES.md](docs/HISPANES.md) | ✅ en pruebas (falta probarlo en equipos de verdad) |
| **Hispa-System**: la segunda consola. Emulador propio (sala limpia), compatible con los cartuchos de la Master System (.SMS): Z80 completo, con las instrucciones y banderas no documentadas (pasa zexdoc y zexall), VDP en el modo 4 y en los del TMS9918, con desplazamiento, filas y columnas fijas, objetos de 8×8 y 8×16 e interrupciones de línea y de cuadro, sonido SN76489 por HSPSND (la interfaz nueva, sin esperar), teclado y mandos de HSPJOY, mapeadores de Sega y de Codemasters y partidas con pila en .SAV. Módulo `HISPASMS.HVP`, con un juego nuestro, Buzo (`BUZO.SMS`), escrito en ensamblador de Z80 y ensamblado aquí (`tools/asmz80.py`). Ver [docs/HISPASMS.md](docs/HISPASMS.md) | ✅ en pruebas (falta probarlo en equipos de verdad; la Game Gear, pendiente) |
| **Hispa-Drive**: la consola de 16 bits de 1988 (cartuchos .MD, .BIN, .GEN, .SMD). Emulador propio (sala limpia): 68000 hecho con una tabla de descodificación generada (`tools/gen68k.py`; pasa el 99,5 % de las 820.000 pruebas de una instrucción de SingleStepTests), VDP por líneas (dos planos, ventana, 80 objetos, las tres DMA, interrupciones de línea y de cuadro), YM2612 (FM de cuatro operadores, LFO, DAC) y el Z80 y el SN76489 de Hispa-System, mandos de tres y de seis botones, partidas con pila en .SRM. Módulo `HISPADRV.HVP` (solo en la memoria USB; también en Hispa-Pentium con HVPRUN), con `PRUEBA.MD`, una ROM nuestra. Ver [docs/HISPADRIVE.md](docs/HISPADRIVE.md) | ✅ en pruebas (falta probarlo con cartuchos en equipos de verdad; sin entrelazado) |
| **Red**, primer paso: `HSPRED` (controlador residente con la interfaz de controlador de paquetes («packet driver»), para mTCP y compañía: NE2000 PCI, Realtek RTL8139 y RTL8168/8111, Intel e1000 y 82574L, AMD PCnet de VirtualBox/VMware y DEC 21140 «Tulip» de Hyper-V), pila TCP/IP propia (ARP, IP, ICMP, UDP, DHCP, DNS, TCP) y las órdenes `CONFRED` (`IPCONFIG`), `PING` y `DESCARGAR` (HTTP sin cifrar), con `\HISPADOS\RED.INI`. Ver [docs/RED.md](docs/RED.md) | ✅ en pruebas (QEMU; falta hardware real) |
| **Consola remota** por red: `CONSOLA` escucha en un puerto TCP (apertura pasiva de la pila), avisa en pantalla de cada conexión y exige un código de acceso de 6 cifras que solo se ve en el equipo (en pantalla desde el principio; un solo uso, cambia tras 3 fallos y caduca a los 10 minutos); dentro, ejecuta órdenes y manda su salida. Abierta, visible y controlada por el usuario (no arranca sola). Ver [docs/CONSOLA.md](docs/CONSOLA.md) | ✅ en pruebas (QEMU; falta hardware real) |
| **Actualizar por red**: `ACTUALIZAR` lee por HTTP la lista de versiones, mira el equipo (procesador, memoria, disco) y recomienda hasta dónde puede subir; descarga el paquete `.PAQ`, comprueba su suma y lo instala en el sitio, conservando los ajustes (`*.INI` y `*.REC`; el `CONFIG.SYS` y el `AUTOEXEC.BAT` anteriores quedan como `.ANT`). Ver [docs/RED.md](docs/RED.md) | ✅ (también en un equipo real) |
| **Wi-Fi** (Hispa-486): `HSPWIFI`, otro controlador de paquetes (las órdenes de red funcionan igual), para la Broadcom BCM43224 con WPA2-Personal, y la orden `WIFI` (redes con su señal, conectar, estado). El controlador de la radio es `brcmsmac` de Linux sobre una capa propia; 802.11 y WPA2, propios. Ver [docs/WIFI.md](docs/WIFI.md) | ✅ en pruebas (QEMU, con la tarjeta simulada; falta el equipo real) |
| **Batería por ACPI** (Hispa-486): `HSPACPI` lee la batería de los portátiles que ya no tienen APM (ejecuta los métodos ACPI del equipo con ACPICA de Intel, en un núcleo de 32 bits en memoria extendida) y contesta como una BIOS con APM: el indicador de la barra funciona sin cambios. Ver [docs/ACPI.md](docs/ACPI.md) | ✅ en pruebas (las tablas de verdad del HP Mini 5103 y del Toshiba NB250 con un controlador embebido simulado, y QEMU; falta el equipo real) |
| Vídeo VESA, Wi-Fi y WINSOCK.DLL para Windows 3.11 | 🔜 ver hoja de ruta |

## Arranque: «Normal» o «Juegos»

El disquete y la memoria USB arrancan con un menú (el de `CONFIG.SYS` de MS-DOS 6.22: `[menu]`, `MENUITEM`, `MENUDEFAULT`, `[common]`, `INCLUDE`…):

```
  Menú de arranque de Hispa-DOS
  ═════════════════════════════

    1. Normal
    2. Juegos (memoria expandida EMS y la mayor memoria libre)

  Elija una opción (pulse su número): 1    Sin tocar nada, la marcada en: 05 s
```

| Opción | Qué carga |
|---|---|
| **Normal** (la de siempre; arranca sola a los 5 segundos) | El procesador en modo real: `HSPXMS`, `DOS=HIGH`, `HSPCD`, `HSPUSB`. Todo el hardware funciona (CD en SATA, HD Audio, Windows en modo 386 mejorado). |
| **Juegos** | Como un PC de los 90 preparado para jugar: `HSPXMS` + `HSPEMM` (EMS, VCPI para DOS/4GW y memoria superior), `DOS=HIGH,UMB`, `DEVICEHIGH` para `HSPCD` y `HSPUSB`, y `LH` para `HSPSND` (pone `BLASTER`), `HSPJOY`, `HSPRATON` y el teclado. `HSPUSB` funciona también así (memorias, teclado, ratón y mandos USB). No funcionan el CD en SATA ni HD Audio (ver [docs/HSPEMM.md](docs/HSPEMM.md)). |

Se elige con las flechas o el número, e Intro. **F5** arranca en limpio y **F8** enseña además el menú paso a paso de la opción elegida. La opción queda en la variable `CONFIG`, y `AUTOEXEC.BAT` carga lo de cada una (`IF "%CONFIG%"=="JUEGOS" GOTO JUEGOS`). Para cambiar la opción por omisión o la espera: `MENUDEFAULT=JUEGOS,10` en `CONFIG.SYS`.

En el menú de **F8** cada línea de `CONFIG.SYS` se marca o desmarca con Espacio. La última, `AUTOEXEC.BAT`, tiene tres estados: `[■]` se ejecuta, `[ ]` no y `[?]` **paso a paso**, como en MS-DOS 6.22: el intérprete enseña cada línea de `AUTOEXEC.BAT` con `[S/N]?` antes de ejecutarla (las de `ECHO`, `REM`, `@ECHO OFF` y las etiquetas van sin preguntar); **Esc** ejecuta esa línea y el resto sin preguntar. (El núcleo solo pasa `/Y` al intérprete, como `/D` para no ejecutarlo.)

## Sonido y volumen

`HSPSND` (lo carga `AUTOEXEC.BAT`) detecta una Sound Blaster, Intel HD Audio o AC'97. En HD Audio saca el sonido a la vez por los altavoces internos, los auriculares y la salida de línea, enciende el amplificador externo (EAPD y las patillas GPIO del códec) y, si el códec no admite la frecuencia del archivo, la cambia él.

**Lo aprendido en la prueba de sonido tiene preferencia.** Si en la prueba (`AUDICION`, opción «Prueba» del menú de arranque) se contesta que sí suena, `AUDICION` guarda ese camino en `\HISPADOS\SONIDO.INI` (una sección por equipo, identificada por los números de la tarjeta y del códec). Al cargarse, `HSPSND` busca primero ahí la tarjeta del equipo y, si está, pone exactamente ese camino (pin, ruta, control del pin, EAPD, GPIO, «snoop», frecuencia, volumen); si es de otra tarjeta o no cuadra, busca él solo y lo dice. `HSPSND /INFO` enseña «Configuración aprendida en la prueba (fecha)» y la ruta. Ver [docs/AUDICION.md](docs/AUDICION.md#lo-que-aprende-sonidoini).

| Orden | Qué hace |
|---|---|
| `HSPSND /VOL:n` | Volumen del 0 al 100 % (80 si no se dice). Con el driver ya cargado cambia el volumen sin cargar otro. |
| `HSPSND /INFO` | Muestra en una pantalla la tarjeta, el códec, cada salida (altavoz, auriculares, línea…), EAPD, GPIO, el camino y el amplificador elegidos. Si no suena, una foto de esta pantalla dice por qué. |
| `HSPSND /GPIO:hh` `/NOGPIO` `/EAPD:0` | HD Audio: valor de las GPIO (por omisión todas a 1), no tocarlas, o EAPD apagado, para los portátiles que lo tienen al revés. Se pueden cambiar con el driver ya cargado. |
| `HSPSND /NOAPRENDIDO` | No usar lo aprendido en la prueba de sonido (`\HISPADOS\SONIDO.INI`): busca la salida él solo. |
| `HSPSND /NOTECLAS` | Sin teclas de volumen. |
| `HSPSND /SB` | Con `HSPEMM.SYS` cargado y sin Sound Blaster de verdad: emula una Sound Blaster 16 con AdLib (220h, IRQ 5, DMA 1 y 5) sobre el HD Audio o el AC'97 y pone `BLASTER`, para los juegos de DOS. Ver [docs/HSPSB.md](docs/HSPSB.md). |
| `AUDICION` | Prueba de sonido con preguntas de sí o no: recoge los datos del equipo (controladoras, volcado de los códecs HD Audio), toca un tono por cada salida y cada variante (EAPD, GPIO, frecuencia) y guarda el informe en `\SONIDO01.TXT`. **Aprende**: lo que suena (se contesta «S») lo guarda en `\HISPADOS\SONIDO.INI` y desde entonces `HSPSND` pone en ese equipo exactamente ese camino, en este arranque y en los siguientes. `AUDICION /RAPIDA` es la versión corta que hace `INSTALAR` al final de la instalación. Ver [docs/AUDICION.md](docs/AUDICION.md). |
| `SONIDO` | Muestra el volumen. `SONIDO 60` lo pone; `SONIDO +` y `SONIDO -` lo cambian un 10 %; `SONIDO /M` silencia y otra vez lo devuelve; `SONIDO /A` lo ajusta con las flechas. |
| `SONAR [/VOL:n] archivo.wav` | Toca un WAV; `SONAR /TONE 440` un tono de prueba. |

Teclas, en cualquier programa: **Ctrl+Alt+↑** y **Ctrl+Alt+↓** suben y bajan el volumen un 10 %, **Ctrl+Alt+Fin** lo silencia, y también valen las teclas de volumen de los teclados multimedia (las de Fn de muchos portátiles).

## Mandos de juego

`HSPJOY` (lo carga `AUTOEXEC.BAT`; si no encuentra ningún mando no se queda en la memoria) junta los mandos USB que lleva `HSPUSB`, el del puerto de juegos y los que se conecten al puerto de impresora con un cable casero, y se los da a los juegos como el mando clásico (INT 15h AH=84h) o como teclas. Los esquemas de los cables, `MANDO.INI` y la interfaz para otros programas están en [docs/MANDOS.md](docs/MANDOS.md).

| Orden | Qué hace |
|---|---|
| `MANDO` | Lista de los mandos y quién es cada jugador. |
| `MANDO /VER` | Ejes, cruceta y botones de cada mando, en vivo. |
| `MANDO /PROBAR` | Lo que ve un juego por INT 15h, en vivo. |
| `MANDO /CALIBRAR` | Calibra el mando del puerto de juegos y lo guarda en `MANDO.INI`. |
| `HSPJOY` | Con el driver ya cargado, vuelve a leer `MANDO.INI`. `/R` lo deja cargado aunque no haya mandos; `/D` lo descarga. |

Para los juegos sin mando, `MANDO.INI` da una tecla a cada botón:

```ini
[teclas1]
arriba=ARRIBA
boton1=CTRL
boton2=ALT
boton4=INTRO
```

Los mandos USB necesitan que `HSPUSB` lleve el USB (`/F` o `/U`) y estar conectados al arrancar. Está probado en QEMU con mandos simulados (los descriptores de mandos reales); falta probarlo con mandos, puertos y cables de verdad.

## Memoria extendida: `HSPXMS` y el mapa de la BIOS

`HSPXMS.SYS` mira el mapa de memoria de la BIOS (INT 15h E820h): usa los trozos libres por encima de 1 MB y por debajo de 4 GB, y lo que la BIOS reserva entre ellos queda apuntado como «bloque de la BIOS» que ningún programa puede reservar. El MacBook Air 2012, por ejemplo, aparta 2 MB en 512 MB; al cargar se ve así:

```
HSPXMS 0.1: gestor XMS 3.0, 2273368 KB de memoria extendida, en 6 trozos (la BIOS reserva 2920 KB en medio)
```

Sin mapa E820 (BIOS antiguas) se mide como antes, con INT 15h E801h o AH=88h, de un solo trozo. `MEM` y `EQUIPO` enseñan la libre y el mayor bloque; si hay huecos, el mayor bloque es menor que la libre. Lo prueba `tests/run_xmshueco_tests.sh` (un mapa de pega como el del Mac).

## Memoria: `DOS=HIGH`

Con estas dos líneas en `CONFIG.SYS` (vienen puestas en el disquete y en la memoria USB), el código del núcleo se va a la memoria alta (HMA, los primeros 64 KB por encima de 1 MB) y deja **unos 33 KB más de memoria convencional** (de los 52 KB que ocupa el núcleo se quedan 20 abajo):

```
DEVICE=A:\HISPADOS\HSPXMS.SYS
DOS=HIGH
```

`MEM` lo confirma («Hispa-DOS está cargado en la memoria alta (HMA)») y dice también la memoria extendida (XMS) libre y su mayor bloque. También se aceptan `DOS=LOW` (lo de siempre) y `DOS=HIGH,UMB` (la parte `UMB` aún no hace nada). Si no hay gestor XMS o la HMA ya es de otro, Hispa-DOS lo dice y se queda en la memoria convencional. Con F5 (arranque limpio) no se usa.

En la memoria convencional se queda lo que tienen que ver los programas, la BIOS y Windows: los vectores y unos trozos de entrada (INT 20h, 21h, 25h-27h, 29h, 2Fh), la lista de listas, la SDA, la CDS, los DPB, la tabla de ficheros (SFT), las cabeceras de los dispositivos, los búferes de sector (la BIOS no puede llevar un disquete por DMA por encima de 1 MB), las pilas del núcleo y los datos de instancia de Windows. La línea A20 queda abierta; si un programa la cierra, el núcleo la vuelve a abrir en cuanto se le llama. Los 28 KB de HMA que sobran se ofrecen a otros programas por INT 2Fh AX=4A01h/4A02h, como en MS-DOS.

## Protector de pantalla: `PROTECTOR`

`PROTECTOR` (en el disco `PROTECTO.COM`, como `VELOCIDA.COM`: el intérprete corta a 8 letras) es un protector de pantalla para el modo texto: la **«Lluvia verde»**, columnas de letras verdes (cifras, mayúsculas, la Ñ, ¿, ¡, vocales con tilde, letras griegas y algún semigráfico) que caen a distintas velocidades, con la cabeza blanca y la estela apagándose de verde claro a verde oscuro, letras que cambian dentro de la estela y columnas que vuelven a empezar.

| Orden | Qué hace |
|---|---|
| `PROTECTOR 5` | Se queda en la memoria y salta tras 5 minutos (de 1 a 60) sin tocar el teclado ni el ratón. Si ya está, cambia los minutos. |
| `PROTECTOR /YA` | Lo enseña ahora. |
| `PROTECTOR /NO` | Lo quita de la memoria (si otro residente se ha cargado después, lo deja desactivado). |
| `PROTECTOR` | Dice cómo está. |

Una tecla o mover el ratón lo quita: la pantalla queda **exactamente** como estaba y la tecla no le llega al programa. Solo salta con la pantalla de texto de 80×25 (modos 03h y 07h): nunca con gráficos ni dentro de Hispa Ventanas (que tiene su propio salvapantallas, con el mismo dibujo, en Configuración › Pantalla), ni con Hispa-DOS a medias ni con una disquetera en marcha. No toca la pantalla del programa: dibuja en otra página de la memoria de texto de la VGA y le dice a la tarjeta que enseñe esa; lo que escriba el programa mientras tanto sigue en la suya. Ocupa 2,4 KB y se puede cargar con `LH`; para que el ratón lo quite, cárguelo después de `HSPRATON` (los `AUTOEXEC.BAT` del disquete y de la memoria USB traen la línea, con `REM`).

## Juegos antiguos en equipos rápidos: `VELOCIDAD` y `LOADFIX`

Algunos juegos y programas de los años 80 y 90 calculan al arrancar lo rápido que es el equipo con un bucle, y en un procesador moderno la cuenta se sale: «división por cero», pantalla negra, o el juego va tan deprisa que no se puede jugar. `VELOCIDAD` frena el procesador:

| Orden | Qué hace |
|---|---|
| `VELOCIDAD 25%` | Deja el equipo a un 25 % de su velocidad (del 1 al 99). |
| `VELOCIDAD 486` | Parecida a la de un 486 a 66 MHz. También `PENTIUM` (100 MHz), `386` (33 MHz), `286` (12 MHz) y `XT` (8088 a 4,77 MHz). |
| `VELOCIDAD 386 JUEGO.EXE /S` | Frena solo mientras se ejecuta ese programa; al volver, todo queda como estaba. |
| `VELOCIDAD` | Dice cómo está, lo que mide ahora y el índice de velocidad del equipo (XT = 240; 386 = 3.200; 486 = 16.600; Pentium = 100.000). |
| `VELOCIDAD NORMAL` | Quita el freno y, si puede, el programa de la memoria. |
| `/C` | Desactiva además las cachés del procesador (486 o superior, en modo real). `XT` lo hace de serie; `/S` lo evita. |
| `/1` | Frena una vez por tic del reloj (18,2 Hz), sin reprogramar el temporizador. |

Cómo lo hace: deja en la memoria un programa residente de 656 octetos que toma la interrupción del temporizador (INT 08h), lo pone hasta 32 veces más deprisa y en cada interrupción gasta una parte fija del tiempo; el resto es para el programa. La hora de DOS y lo demás que cuelga del temporizador siguen a sus 18,2 Hz. Al poner el freno mide el resultado con un bucle contra el reloj y lo corrige; lo que ha conseguido lo dice («medido: 98 % del objetivo»). Los niveles con nombre de procesador salen de los ciclos por instrucción de sus manuales para ese bucle: se parecen en lo que cuentan los bucles de espera de los programas antiguos, no en el vídeo ni en el disco.

Si un juego usa el temporizador (lo reprograma para la música o toma la INT 08h), `VELOCIDAD` lo nota, le deja el temporizador y sigue frenando una vez por tic de 18,2 Hz, que es más brusco pero no le estorba. Si un juego pierde el freno del todo (toma la INT 08h y no llama a la anterior), queda `/C`, que no depende del temporizador. Cárguelo después de los demás programas residentes: si otro toma el temporizador después, `VELOCIDAD NORMAL` quita el freno pero el programa se queda en la memoria, inactivo.

`LOADFIX programa [argumentos]` es para otro fallo de la misma época: programas que se rompen si se cargan en los primeros 64 KB de la memoria («Packed file corrupt», cuelgues). Ocupa lo que quede libre por debajo de esos 64 KB, ejecuta el programa (que así se carga por encima) y al volver lo libera; devuelve el mismo código de retorno. Se pueden combinar: `VELOCIDAD 386 LOADFIX JUEGO.EXE`.

### Desde Hispa Ventanas: la carpeta de juegos

En Hispa Ventanas no hace falta escribir estas órdenes. Si hay una carpeta `C:\JUEGOS` (cada juego en su subcarpeta, o programas sueltos), el Centro de programas crea solo el grupo **«Juegos de DOS»** con un acceso directo por juego, y lo mantiene al día: al arrancar y al abrir el grupo entran los juegos nuevos y salen los que se han borrado. Cualquier otro grupo se liga a una carpeta con *Archivo > Carpeta de juegos...*.

En *Archivo > Propiedades...* de cada acceso se elige la **velocidad** (Normal, Pentium, 486, 386, 286, XT o un tanto por ciento), **LOADFIX** y la **Sound Blaster emulada** (si está HSPEMM). Al abrir el juego, Hispa Ventanas compone la orden (`VELOCIDAD 386 LOADFIX JUEGO.EXE`), lo ejecuta con toda la memoria y, al cerrarlo, vuelve con el equipo **a su velocidad normal**: además de lo que ya hace `VELOCIDAD`, al volver comprueba que no quede ningún freno puesto y, si queda, lo quita. Hacen falta `VELOCIDA.COM` y `LOADFIX.COM` en `\HISPADOS` (si faltan, lo dice). Todo se guarda en `CENTRO.INI`. Detalles en [docs/VENTANAS.md](docs/VENTANAS.md).

## Compilar y probar

Hace falta `nasm`, `mtools` y, para probar, `qemu-system-i386`:

```sh
sudo apt install nasm mtools qemu-system-x86
make          # crea build/hispados.img (disquete de 1,44 MB)
make run      # arranca en QEMU
make run-hdd  # arranca con un disco duro vacío de 64 MB (build/hdd.img)
make usb      # imagen para memoria USB: build/hispados-usb.img
make usb486   # la de Hispa-486: build/hispa486-usb.img (docs/486/HISPA-486.md)
make cd       # imagen de CD: build/hispados-cd.iso (docs/CD.md)
make cd486    # la de Hispa-486: build/hispa486-cd.iso
make test     # pruebas automáticas por el puerto serie
tests/thirdparty/fetch.sh   # (opcional) descarga programas de FreeDOS para
                            # la prueba de compatibilidad
```

Para instalar en un disco duro (real o virtual), arranca desde el disquete y ejecuta:

```
FDISK /PRI          (o FDISK para el menú)
FORMAT C: /S
```

Después el disco arranca solo.

**Desde la memoria USB** (equipos sin disquetera): al arrancar de ella, la BIOS la pone como disco 1 (C:) y el disco duro como disco 2 (D: o la letra que toque). `INSTALL` (o `INSTALAR` sin unidad) busca el disco duro —nunca la memoria de arranque—: si no tiene particiones ofrece crear una con todo el disco (hasta 2 GB con FAT16; en un disco de más de 512 MB pregunta si se quiere FAT32, sin ese tope; avisando de que borra lo que haya); si tiene particiones de otro sistema y sitio libre, ofrece crear ahí la de Hispa-DOS sin borrar nada. Después dice la unidad y pregunta, le da formato si hace falta, copia el sistema, deja la partición **activa**, pone el MBR de Hispa-DOS si el disco no tiene código de arranque y cambia `CONFIG.SYS` y `AUTOEXEC.BAT` para C: (la letra que tendrá al arrancar solo). El sector de arranque lleva la unidad 80h y la geometría de ese disco. Quitar la memoria y reiniciar.

**Actualizar en el sitio** (el caso normal: arrancar desde el USB **nuevo** y poner al día el disco interno): si el destino **ya tiene Hispa-DOS** (existe `\HISPADOS\` o `KERNEL.SYS` en la raíz), `INSTALAR` ofrece un menú —`[A]` Actualizar, `[N]` Instalación nueva (formatea, borra todo) o `[C]` Cancelar—. Con `[A]` **no se formatea ni se toca la tabla de particiones**: se cambian los programas del sistema por los nuevos (`KERNEL.SYS` y `COMMAND.COM` de la raíz y todo `\HISPADOS\` con sus juegos, emuladores y accesorios) y se **conservan los datos y ajustes** del usuario —los `*.INI` y `*.REC` que ya existan (`RED.INI`, `VENTANAS.INI`, `SONIDO.INI`…) y las carpetas propias no las toca—. El `CONFIG.SYS` y el `AUTOEXEC.BAT` se sustituyen por los nuevos (con las letras a C:), pero los anteriores se guardan como `CONFIG.ANT` y `AUTOEXEC.ANT` por si el usuario los había cambiado. Al acabar: «Quita el USB y reinicia». Lo normal es actualizar **otro** disco distinto del de arranque; no se puede actualizar el propio disco desde el que se arranca (hay que arrancar del USB).

`PARTIR` (FDISK) trabaja con todos los discos que da la BIOS, como el FDISK de MS-DOS 6.22: la cabecera dice «Disco actual: 2/2» con su tamaño y modelo, la opción **5** cambia de disco y `PARTIR n` o `PARTIR /DISCO:n` lo eligen por la línea de órdenes. Crea particiones primarias, la extendida y unidades lógicas (`/PRI`, `/EXT`, `/LOG`, `/DEL:n`, `/DELLOG:n`, `/ACT:n`, `/STATUS`). Arrancando desde una memoria USB **empieza por el disco duro** y enseña la memoria como «Memoria USB de arranque (no tocar)»; cualquier cambio en el disco de arranque pide escribir `SI`. El modelo de cada disco se lee solo en controladoras IDE (no en AHCI), con un tope de tiempo; `PARTIR /SINMODELO` no lo lee y `Esc` lo salta.

Con `INSTALAR unidad:` (o `INSTALL` desde la memoria USB) se copia además todo el sistema, y el último paso es la **comprobación del sonido**: la versión corta de la prueba de sonido (`AUDICION /RAPIDA`) toca un pitido y la primera salida que suene, pregunta si baja el volumen y si se oye por cada lado, y guarda lo que suena en `\HISPADOS\SONIDO.INI` del disco instalado (no en el disquete ni en la memoria USB). Así `HSPSND` usa ese camino desde el primer arranque. `Esc` salta el paso sin apuntar nada; `INSTALAR unidad: /NOSONIDO` no lo hace. Ver [docs/AUDICION.md](docs/AUDICION.md#en-la-instalación-audicion-rapida).

### Informe del equipo: `EQUIPO` y `DIAGNOSTICO`

Para saber qué hay dentro de un equipo sin estar delante. Los dos **solo leen** (las únicas escrituras son las clásicas de detección, que no dejan nada cambiado) y todas las esperas tienen un tope: lo que no contesta se salta con su aviso.

| Orden | Qué hace |
|---|---|
| `EQUIPO` | Escribe el informe por la salida estándar (texto corrido, sin dibujar en pantalla): `EQUIPO > EQUIPO.TXT` lo guarda. |
| `EQUIPO /PCI` (`/CPU` `/BIOS` `/VESA` `/DISCOS` `/RES` `/ISA`) | Solo ese apartado; `/NOISA`, `/NOPCI`… quitan uno. |
| `DIAGNOSTICO` | Crea en la unidad de arranque una carpeta nueva cada vez (`\INFORMES\EQUIPO01`, `EQUIPO02`…) con `INFORME.TXT` —`VER`, fecha y hora, todo `EQUIPO`, `MEM /C`, `SET`, `HSPSND /INFO`, `HSPRATON /INFO`, `MANDO`, `CONFIG.SYS` y `AUTOEXEC.BAT`— y los volcados en binario: el espacio de configuración de cada función PCI (`PCI\BB_DD_F.BIN`; con MMCONFIG también los 4 KB, `.EXT`), todas las tablas ACPI (`ACPI\DSDT.BIN`, `FACP.BIN`, `SSDT1.BIN`…), SMBIOS, los registros de cada controlador USB (`USB\`), VBE y sus modos, el EDID de la pantalla, CMOS, IVT, BDA, EBDA, la identificación ATA de los discos y los textos de las ROM. Al acabar dice la carpeta: súbala entera al FTP, a `HispaDOS/informes`. |
| `DIAGNOSTICO /NOISA` | Lo mismo sin sondear los puertos ISA ni el ratón PS/2, por si un equipo se quedara parado ahí (también `/NOPCI`, `/NOVESA`, `/NODISCOS`, `/NOBIOS`). El archivo se cierra antes de cada sondeo delicado: lo escrito queda en el disco y la última línea dice dónde fue. |

Si en `\HISPADOS` está `AUDICION` (la prueba de sonido), `DIAGNOSTICO` ofrece lanzarla al final y su informe va a la misma carpeta (`AUDICION carpeta`, que guarda en ella `SONIDO.TXT`); `/NOSONIDO` no lo pregunta. Si en la prueba algo suena, `DIAGNOSTICO` carga `HSPSND` en ese momento con lo aprendido («Sonido configurado con lo aprendido: ya puede usarlo, también en Hispa Ventanas»): con la opción «Prueba» del menú de arranque ya no hace falta reiniciar para tener sonido.

### Apagar y reiniciar: `APAGAR` y `REINICIAR`

| Orden | Qué hace |
|---|---|
| `APAGAR` | Escribe en el disco lo que quede pendiente (búferes de DOS y, si la hay, una caché con la interfaz de SMARTDRV), espera 2 s y apaga: por ACPI (activa ACPI con `SMI_CMD` si hace falta y escribe `SLP_TYP` y `SLP_EN` en `PM1a_CNT`/`PM1b_CNT` con los valores del paquete `\_S5`), si no por APM (INT 15h 5307h) y, si tampoco, deja en la pantalla «Ya puede apagar el equipo.» en letras grandes y para el procesador. |
| `REINICIAR` (en el disco `REINICIA.COM`) | Lo mismo antes y después reinicia: el `RESET_REG` de la FADT, el controlador del teclado (FEh), el puerto CF9h y, si nada funciona, un triple fallo. |
| `APAGAR /INFO`, `REINICIAR /INFO` | No apagan: dicen qué han encontrado (RSDP, FADT, `SMI_CMD`, puertos PM1, `\_S5` y dónde está, `RESET_REG`, APM) y qué harían. `/NOACPI`, `/NOAPM` quitan un método y `/SOLO:ACPI`, `/SOLO:APM`, `/SOLO:MENSAJE` (APAGAR) o `/SOLO:TECLADO`, `/SOLO:CF9`, `/SOLO:FALLO` (REINICIAR) prueban uno solo, para buscar el que sirve en un equipo. |


### Memoria USB

`make usb` crea `build/hispados-usb.img` (512 MB, FAT16; otro tamaño con `USB_MB=n make usb`). En el resto de la memoria se puede crear una segunda partición FAT de hasta 2 GB (en Windows, «Administración de discos» › «Nuevo volumen simple», sistema de archivos FAT): Hispa-DOS la ve como D:. Grábala con Rufus (modo DD), balenaEtcher o `dd` y arranca el PC desde la memoria (en equipos UEFI, con el modo *Legacy/CSM*). Sirve para **probar** Hispa-DOS sin tocar el disco duro o para **instalarlo** en el disco duro con `INSTALL` (ver arriba: nunca toca la memoria de arranque).

La imagen también arranca en VirtualBox, 86Box, Bochs o en un PC real con BIOS (o UEFI con CSM) desde disquete o USB en modo disquete.

## Estructura

```
boot/      MBR y sectores de arranque FAT12/FAT16
kernel/    núcleo (KERNEL.SYS): INT 21h, FAT, memoria, ejecución de programas
shell/     intérprete de órdenes (COMMAND.COM)
utils/     utilidades: FDISK, FORMAT, SYS, KEYB, INSTALAR, EDIT, GESTOR, SYSINFO, EQUIPO…
drivers/   drivers de dispositivo (.SYS)
lib/       rutinas comunes de las utilidades
tests/     programas y disco de prueba, prueba automática
docs/      hoja de ruta y documentación técnica
```

## Contribuir

**Se busca gente.** La familia la hace hoy muy poca gente y hay sitio para todos:

- **Probar en equipos reales** (lo que más falta): la memoria USB de Hispa-Pentium (por BIOS o UEFI) o su Termómetro, o `DIAGNOSTICO` en Hispa-386, y [abrir un informe](https://github.com/instcide-Es/hispados/issues/new/choose). Vale igual si todo funciona.
- **Contar qué juegos y programas van** (de DOS y de Windows de 32 bits) y cuáles no.
- **Programar** en Castel, C o ensamblador: las *issues* [`good first issue`](https://github.com/instcide-Es/hispados/labels/good%20first%20issue) son para empezar.
- **Documentación y traducciones**, y difundirlo en foros de retroinformática.
- **Aportar dinero**, si quieres: sirve para pagar las herramientas de inteligencia artificial con las que se escribe y se revisa el código, y los equipos de segunda mano del taller. Todo está en **[hispados.es/colabora.html](https://hispados.es/colabora.html)** (también en el botón «Sponsor» de arriba).

Todo está explicado en **[CONTRIBUTING.md](CONTRIBUTING.md)**. Normas importantes:

- **No copiar código de Microsoft** (ni del MS-DOS publicado por Microsoft ni de desensamblados). Todo se implementa a partir de documentación pública.
- Cada función nueva de INT 21h debe ir acompañada de una comprobación en `tests/`.
- Windows 3.1 y otros programas de terceros no se incluyen en el repositorio: cada uno usa su propia copia legal.

## Agradecimientos

A [ClicGest](https://clicgest.es/), que presta su servidor al proyecto: en él se
compila y se prueba Hispa-DOS, sirve las actualizaciones por la red
(`ACTUALIZAR`, en actualiza.hispados.es) y la web [hispados.es](https://hispados.es/).

## Licencia

Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior (GPL-2.0-or-later). Ver [LICENSE](LICENSE).

---

## English

**Try it in your browser, no install needed: [hispados.es](https://hispados.es).**

Hispa-DOS is a family of free operating systems in Spanish, part of the **Rescoldo** project, named after the minimum CPU they need: **Hispa-8086** (8086 to 286, in [`h8086/`](h8086/), tested with the original IBM PC, XT and AT ROMs), **Hispa-386** (this repository: MS-DOS 6.22 compatible, with its desktop **Hispa Ventanas**, an office suite, emulators, and support for installing the user's own **Windows 3.11** without glitches), **Hispa-486** (the 90s desktop with a Start menu, Win32 programs with DirectX, Wi-Fi, ACPI battery and two web browsers, one of them NetSurf with JavaScript) and **Hispa-Pentium**, a brand-new 32-bit kernel **without DOS**, written entirely in **Castel**, our Spanish systems programming language (whose compiler now compiles itself, and Hispa-Pentium compiles itself from inside). Hispa-Pentium **0.8.16** ([release](https://github.com/instcide-Es/hispados/releases/tag/hispa-pentium-0.8.16), CD and USB stick, BIOS or UEFI) adds Bluetooth on tablets, game controllers with a test and set-up wizard, the Hispa-Nes, Hispa-System and Hispa-Spectrum console emulators, a tablet mode with an on-screen Spanish keyboard and spell checker, formatting and partitioning, exFAT (read/write) and NTFS (read-only), a multimedia API and audio CD. Earlier releases brought user accounts with passwords, a Control Panel with Internet time, a tabbed Notepad with search and replace, a music player with equalizer and audio CD, e-mail, games (including the «La Feria» pinball), Pluma 2 (.DOCX, .ODT, PDF), the full office suite and more Win32 for games (threads, SEH, registry). Since 0.8.6 it has a file Explorer and dock, a new Start menu, Wi-Fi (tested on a real HP Mini 5103, where it downloaded all updates), sound (HD Audio, AC'97, SB16), the Escudo antivirus and firewall, Tailscale and SSH, Win32 programs with DirectX and OpenGL, a PDF tool, ZIP, a photo viewer and a NetSurf-based browser with JavaScript, on top of SATA, hot-plug USB, HTTPS, signed online updates, an installer and a CD. Castel now also targets **64 bits**: CASTEL64 compiles itself (fixed point) and cross-compiles for the whole family (16, 32 and 64 bits), ([castel/docs/CASTEL64.md](castel/docs/CASTEL64.md)). **Hispa-64**, the 64-bit member for today's PCs, has a **0.13.2 test release** ([release](https://github.com/instcide-Es/hispados/releases/tag/hispa64-0.13.2): CD, VirtualBox disk and USB image; branch [`hispa64`](https://github.com/instcide-Es/hispados/tree/hispa64)) with the Ladybird browser, Wi-Fi, multiple users, Secure Boot with its own key, and signed install and updates; it is not for daily use yet. Hispa-8086 is at **0.17** and Hispa-386/486 at **0.9.33** (test release). **Hispa-ARM** comes after.

It contains no Microsoft code: everything is implemented from public documentation.

**Status (0.9, test release):** MS-DOS 6.22 compatible kernel and shell (FAT12/FAT16, hard disks, CD/DVD, native USB, SHARE, critical error handler, batch files, CONFIG.SYS and `.SYS` drivers), XMS, `DOS=HIGH` (kernel code in the HMA, about 33 KB more conventional memory), Sound Blaster/HD Audio/AC'97, PS/2 and USB mouse and keyboard, and the usual utilities with Spanish names (and the classic ones). Windows for Workgroups 3.11 runs in 386 enhanced mode. Ready-to-use images are in [Releases](https://github.com/instcide-Es/hispados/releases); installed systems update themselves over the network with `ACTUALIZAR`. See [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/VENTANAS.md](docs/VENTANAS.md) for what comes next.

```sh
make && make run     # build the floppy image and boot it in QEMU
make test            # automated end-to-end test over the serial port
```

**Contributions are very welcome**, especially testing on real hardware ([open a report](https://github.com/instcide-Es/hispados/issues/new/choose)); see [CONTRIBUTING.md](CONTRIBUTING.md#english). Please never submit Microsoft code or disassembly. Copyright (C) 2026 Carlos Sanz y contribuidores. Licensed under GPL-2.0-or-later.

Thanks to [ClicGest](https://clicgest.es/), which lends its server to the project: building and testing, the network updates (`ACTUALIZAR`) and the hispados.es website.
