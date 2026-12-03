# Hispa-Pentium — el núcleo de la gama XP, escrito en Castel

*18/11/2026; puesto al día el 20/11/2026 (la 0.8, todo junto: el disco SATA del ICH7, el USB en caliente, los paquetes, la red y apagar de verdad con la batería) y el 21/11/2026 (la 0.8.2: los controles de las ventanas; la 0.8.3: **el Navegador**, la web de hoy con NetSurf y JavaScript, con la rueda del ratón y el x87 de cada programa en el núcleo: sección 14 ter; y **Escudo, el antivirus y el cortafuegos**, con las firmas de ClamAV: sección 14 septies; y **el Wi-Fi**, `WIFI.BIN`, el núcleo Wi-Fi de Hispa-486 en el anillo 3: sección 14 octies). Hispa-Pentium es el miembro de la

*18/11/2026; puesto al día el 20/11/2026 (la 0.8: la red). Hispa-Pentium es el miembro de la
familia Hispa-DOS para los PC de 2000 en adelante (la gama de Windows XP, [ROADMAP](ROADMAP.md)): un **núcleo propio
de 32 bits, sin DOS por debajo**, con memoria virtual, escrito en
[Castel](../castel/README.md). Esta nota cuenta lo que hay hecho: la semilla de la
Fase 5 de Castel (IDT, reloj, teclado, excepciones) ha crecido hasta tener memoria
con paginación, tareas con el reloj repartiendo el procesador y programas en el
anillo 3; y, desde la noche del 18 al 19/11, **disco duro (ATA) y sistema de
archivos (FAT12/16/32)**, programas que **se cargan del disco**, más llamadas al
sistema (teclado, archivos, lanzar y esperar programas, memoria que crece) y un
**intérprete de órdenes en el anillo 3** (DIR, TYPE, VER, CLS, MEM, AYUDA y lanzar
programas por su nombre). En la tanda del 19/11 de madrugada: **se escribe en el
disco** (crear, escribir, alargar, cortar y borrar archivos; carpetas; COPY, DEL,
REN, MD, RD y la redirección `>` y `>>`), el intérprete tiene **carpeta de trabajo
(CD), PATH, archivos .BAT, historia de la línea y Ctrl+C**, el **teclado es el
español** (acentos con tecla muerta, ñ, ç, ¿ ¡) y se leen los **nombres largos**
(VFAT). Y en la del 19/11 por la mañana (la **0.4**): el primer **entorno gráfico**,
un **escritorio** con el aire de los de principios de los 2000 y diseño propio
(modo gráfico de 32 bits, ratón, ventanas con su barra de título redondeada, barra
de tareas con el botón «Inicio», menú Inicio de dos columnas, reloj, un Bloc de
notas y una Consola con el intérprete de órdenes dentro: sección 10); y lo que
hace falta para probarlo en **PC de verdad** (sección 11): una memoria USB con
GRUB, los programas del cargador como **unidad en memoria** cuando no hay disco, y
**no escribir en el disco del PC** si no se pide. Y en la del 19/11 a mediodía (la
**0.5**, después de la primera prueba en un PC de verdad, un Toshiba NB250): el
**botón secundario** del ratón con sus menús, **seleccionar, cortar, copiar y
pegar** con un portapapeles del sistema, **iconos en el tapiz**, «Mi equipo»,
ventanas que **cambian de tamaño** por el borde, **barra de menús** en las ventanas
y el escritorio **a la medida de la pantalla** (1024 x 600 y los demás). Y en la
del 19/11 por la tarde (la **0.6**, el primer paso para poder **instalarlo en el
disco duro**: que el núcleo vea los discos y el USB de los PC de verdad): los
**discos SATA (AHCI)**, una **capa de discos** con el permiso de escritura disco a
disco, la **FAT con varios volúmenes a la vez**, las **unidades con letra** (C: el
disco de dentro, X: la memoria USB de arranque, M: lo que trae el cargador) y el
**USB** (xHCI, EHCI y UHCI): **teclado, ratón y panel táctil**, **concentradores**
y **memorias** (secciones 7 y 11). Y en la del 19/11 por la noche (la **0.7**):
**instalarlo en el disco duro** (sección 12): el programa **INSTALAR**, en
pantalla azul (elegir el disco, hacer la partición, darle formato FAT32, copiar
el sistema a `C:\HISPA`), el **arranque desde el disco** (GRUB en el MBR) y el
**asistente del primer arranque** (el nombre, la fecha y la hora, el teclado, la
pantalla: `HISPA.INI`). Y en la del 20/11 (la **0.8**, cinco ramas juntas en una): el **disco SATA**
más robusto en las Intel ICH7 (el Toshiba NB250: sección 7); el **USB en
caliente** (memorias, teclados, ratones y concentradores que se enchufan y se
quitan en marcha, con «quitar con seguridad»: sección 11); **los paquetes y las
actualizaciones** (sección 13): paquetes `.HPQ` con sus dependencias y sus
sumas SHA-256, hechos con `tools/hpq.py`; el programa **PAQUETES**, que instala
(con lo que haga falta, en orden), actualiza y quita, o todo o nada (y deshace
lo que deje a medias un corte de luz), y su ventana **«Programas y
actualizaciones»**; INSTALAR deja apuntado lo que instala; **la red por cable** (sección 14): un
**servicio de red** en el anillo 3 (`RED.BIN`) con las tarjetas Intel PRO/1000,
Realtek RTL8139 y Marvell Yukon 88E8059 (la del HP Mini) y una pila TCP/IP
propia (ARP, IPv4, ICMP, UDP, TCP, DHCP y DNS), los programas **IPCONFIG**,
**PING** y **DESCARGAR** (HTTP) y el icono de la red en la bandeja; y **apagar
de verdad** (ACPI, S5), reiniciar por la FADT y la **batería en la bandeja**
con su recuadro de ayuda, con el núcleo ACPI de Hispa-DOS (ACPICA) como
servicio del anillo 3, `ACPI.BIN` (sección 11). En la bandeja caben a la vez,
de izquierda a derecha, la memoria USB, la red, la pila y el reloj. Todo está
en `castel/nucleo32/` (y el servicio de ACPI, en `acpi/pentium/`). Y la tarde del 20/11: las **actualizaciones por Internet** (`actualiza.hispados.es/pentium/`), con el catálogo **firmado** (Ed25519, en Castel), la ventana con su barra, el aviso al arrancar y el **núcleo nuevo con vuelta sola al de antes** si no arranca (sección 13); y el **CD (o DVD) de instalación**, que vale para VirtualBox (sección 12). Y el 21/11: **los CD y los DVD** (ATAPI por IDE y por AHCI, y los lectores USB; ISO 9660 con Joliet y Rock Ridge, meter y sacar el disco en marcha, «Expulsar») y **las imágenes de disco** (.ISO, .CUE/.BIN, .IMG) montadas como una unidad más (sección 7, «Los CD y los DVD»).*

![El escritorio de Hispa-Pentium](pentium/escritorio-ventanas.png)

Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

---

## 1. Cómo se arranca

**El escritorio** (sección 10), en QEMU, con su ventana (en un PC con escritorio;
o por VNC con `-display vnc=:1`):

```
cd castel
nucleo32/disco.sh /dev/shm/pentium.img
./compilar.sh nucleo32/semilla.cas /dev/shm/SEMILLA.BIN
qemu-system-i386 -kernel /dev/shm/SEMILLA.BIN -append "escritorio escritura" -m 32 -rtc base=localtime \
  -drive file=/dev/shm/pentium.img,format=raw,if=ide,index=0
```

(`escritorio` arranca el entorno gráfico; `escritura` deja escribir en el disco,
que si no es de solo lectura: sección 7. Con `modo=1024x768`, ese tamaño; con
`tapiz=1` o `tapiz=2`, otro fondo. Desde el intérprete de órdenes, la orden
`ESCRITORIO`; desde la consola del núcleo, `escritorio`.)

**La consola de texto**, con un disco:

```
cd castel
nucleo32/disco.sh /dev/shm/pentium.img            # un disco FAT16 con el intérprete y los programas
DISCO=/dev/shm/pentium.img ARRANQUE=ordenes MODULOS= nucleo32/probar.sh "" dir "type leeme.txt" "eco hola y adios" malo mem salir apagar
ESCRIBE=1 DISCO=/dev/shm/pentium.img ARRANQUE=ordenes MODULOS= nucleo32/probar.sh "" "md cartas" "echo hola > cartas\\una.txt" "dir cartas" salir apagar
fsck.fat -n /dev/shm/pentium.img                  # el disco, visto desde fuera: sano
```

`nucleo32/disco.sh IMAGEN [12|16|32|mbr]` hace la imagen de un disco duro con
`mkfs.fat` y `mtools`: FAT16 (16 MB) si no se dice otra cosa, FAT12 (4 MB), FAT32
(40 MB) o un disco con tabla de particiones y la FAT16 en la primera. Dentro van
`ORDENES.BIN` (el intérprete de órdenes), `HOLA.BIN`, `ECO.BIN`, `MALO.BIN`,
`CLI.BIN`, `PRUEBA.BIN`, `ESCRIBE.BIN`, `BUCLE.BIN`, tres archivos de órdenes
(`LOTE.BAT`, `SINFIN.BAT`, `VISTO.BAT`), `LEEME.TXT` y las carpetas `TEXTOS` y
`LARGOS` (esta, con nombres largos).

`nucleo32/probar.sh` compila el núcleo (`semilla.cas` con sus módulos), arranca
QEMU con `-kernel SEMILLA.BIN`, con la imagen de `DISCO=` como disco IDE (y con
`escritura` en la línea del núcleo, salvo con `SOLO_LECTURA=1`) y le
teclea las órdenes por el monitor de QEMU (como un teclado de verdad: el español,
tecla a tecla, con sus acentos; `:tecla ctrl-c` o `:tecla up ret` pulsan esas
teclas tal cual; y, para el escritorio, `:clic X Y`, `:doble X Y`, `:arrastra X1 Y1
X2 Y2`, `:raton X Y`, `:escribe texto`, `:pausa S` y `:captura NOMBRE`, que deja
la pantalla en `$CAPTURAS/NOMBRE.ppm`; y `:monitor ORDEN`, que le da esa orden al
monitor de QEMU: `device_add` y `device_del`, para enchufar y quitar aparatos USB
en marcha, sección 11). **Lo que se escribe en el disco no llega a la imagen** (se queda
en una copia de QEMU) **salvo con `ESCRIBE=1`**. Lo que se escribe sale por la pantalla y por el puerto serie, y el
script lo enseña con el código con que acaba el núcleo. Con `ARRANQUE=ordenes`
(lo que QEMU pasa con `-append`), el núcleo lanza el intérprete de órdenes nada
más arrancar; sin eso, se queda en su consola (la del núcleo, sección 9), y el
intérprete se lanza con la orden `ordenes`. Sin `DISCO=` el núcleo arranca igual,
con los programas de siempre como módulos de multiboot (`-initrd`; `MODULOS=`
para que no lleve ninguno).

**Para verlo y teclear uno mismo** (en un terminal de texto; se sale con Esc y
luego 2, `quit`; o tecleando `salir` y `apagar`):

```
cd castel
nucleo32/disco.sh /dev/shm/pentium.img
./compilar.sh nucleo32/semilla.cas /dev/shm/SEMILLA.BIN
qemu-system-i386 -kernel /dev/shm/SEMILLA.BIN -append "ordenes escritura" -m 32 -display curses -rtc base=localtime \
  -drive file=/dev/shm/pentium.img,format=raw,if=ide,index=0 -device isa-debug-exit,iobase=0xf4,iosize=0x04
```

(Así, con `escritura`, **sí se escribe en la imagen**: lo que se cree o se borre queda en
`/dev/shm/pentium.img`, y se puede mirar luego con `mdir -i /dev/shm/pentium.img ::`
o comprobar con `fsck.fat -n`. El teclado es el español. **Ojo con `-display
curses`**: ahí QEMU no recibe teclas, sino las letras que le manda el terminal, y
las convierte en teclas de un teclado de EE. UU.: hay que arrancar con
`-append "ordenes escritura teclado=us"` (probado: van todas las letras y signos del ASCII,
con su `\` y su `>`; no la eñe ni los acentos). Con `-k es` QEMU las convierte al
teclado español y la eñe sale, pero no sabe dar las de Alt Gr ni las vocales con
acento. Para ver el teclado español entero, la ventana de QEMU en un PC con
escritorio (sin `-display curses`) o un PC de verdad: ahí cada tecla llega como
es.) Sin QEMU: `SEMILLA.BIN` lo arranca cualquier cargador multiboot
(GRUB: `multiboot /SEMILLA.BIN ordenes`), y el disco es el primero del canal IDE
primario.

```
Hispa-Pentium (semilla), un núcleo de 32 bits escrito en Castel
memoria: 32 MB, 7862 marcos libres; paginación activa; 0 programas de usuario.
disco 0: QEMU HARDDISK, 16 MB, FAT16.
lanzo ORDENES.BIN del disco (la tarea 3, en el anillo 3)

Hispa-Pentium: intérprete de órdenes (un programa del anillo 3, la tarea 3).
Escriba AYUDA para ver las órdenes.
C:\>md cartas
C:\>cd cartas
C:\CARTAS>echo Querida señora: ¿qué tal está? > maría.txt
C:\CARTAS>type \leeme.txt >> maría.txt
C:\CARTAS>copy maría.txt copia.txt
        1 archivo(s) copiado(s).
C:\CARTAS>ren copia.txt otra.txt
C:\CARTAS>dir
 Directorio de C:\CARTAS

.             <DIR>       19/11/2026  03:23
..            <DIR>       19/11/2026  03:23
MARIA    TXT         150  19/11/2026  03:23
OTRA     TXT         150  19/11/2026  03:23
       2 archivos           300 octetos
       2 carpetas      16631808 octetos libres
C:\CARTAS>del otra.txt
C:\CARTAS>cd ..
C:\>lote uno dos
lote: empiezo con uno y dos (y el 100%)
desde el lote
(ECO.BIN ha acabado con el código 3)
lote: una línea
lote: y otra

Pulse una tecla para seguir . . . 
lote: fin
C:\>bucle
bucle: doy vueltas sin fin (Ctrl+C para acabar)
^C
C:\>salir
Hasta luego.
ORDENES.BIN ha acabado con el código 0; marcos libres: 7862 antes y 7862 después
```

(Lo de arriba sale de `ESCRIBE=1 DISCO=/dev/shm/pentium.img ARRANQUE=ordenes MODULOS=
nucleo32/probar.sh "" "md cartas" "cd cartas" "echo Querida señora: ¿qué tal está? >
maría.txt" ... "lote uno dos" ":tecla spc" bucle :espera ":tecla ctrl-c" salir
apagar`; después, `fsck.fat -n /dev/shm/pentium.img` da el disco por sano y `mdir -i
/dev/shm/pentium.img ::CARTAS` enseña `MARIA.TXT`.)

---

## 2. Las piezas

El núcleo son unas 15.000 líneas de Castel en treinta y tres módulos (más la
biblioteca de 32 bits, `castel/biblioteca32/`: Textos32, Mem32 y Formato,
CASTEL32.md §7). Sale un binario de unos 141 K (un tercio, el entorno gráfico; una
cuarta parte, los discos y el USB).

| Módulo | Qué hace |
|---|---|
| `cpu.cas` (Cpu) | La **GDT** nueva: código y datos del anillo 0 (0x08, 0x10), del anillo 3 (0x1B, 0x23) y el **TSS** (0x28, cargado con `ltr`). La **IDT** (`pon_puerta`, con puertas del anillo 0 o llamables desde el 3), los dos **8259** (IRQ en 0x20-0x2F) y el **reloj 8253** a 100 Hz. Lo que solo se dice en ensamblador: CR0, CR2, CR3, `cli`/`sti` (`sin_interrupciones` y `reponer`), `hlt`. |
| `multiboot.cas` (Multiboot) | Lo que cuenta el cargador: la memoria alta, el **mapa de memoria** región a región, los **módulos** que ha cargado y lo que se le ha dicho al núcleo al arrancarlo (`-append`). |
| `marcos.cas` (Marcos) | El **gestor de marcos físicos**: un mapa de bits, un bit por marco de 4 K (hasta 1 GB). Al empezar suelta lo que el mapa dice libre y tapa el primer mega, el propio núcleo, la información del cargador, sus textos (lo que se le dice al núcleo y los nombres de los módulos: QEMU los deja justo detrás del núcleo) y sus módulos. `reservar_marco` (lo da a cero) y `soltar_marco` (no cuenta dos veces). |
| `paginas.cas` (Paginas) | La **paginación**: directorio y tablas de páginas, `mapear`, `desmapear`, `traducir`; el directorio del núcleo (la identidad) y uno por programa (`nuevo_espacio`, `soltar_espacio`); la **zona a la demanda**; y `usuario_puede`, para que la llamada al sistema no toque lo que no es del programa. |
| `monton.cas` (Monton) | El **montón del núcleo**: `reservar` y `liberar`, con cabecera, pie, relleno y comprobación (sección 4). |
| `tareas.cas` (Tareas) | Las **tareas**: fichas, colas, el **reloj que cambia de tarea**, `ceder`, `dormir`, `bloquear`/`despertar_tarea`, `terminar` y `esperar`; los **cerrojos** (`tomar`, `soltar`) y las tareas huérfanas (sección 5). |
| `consola.cas` (Consola) | El **teclado** (el PS/2, por la IRQ 1, o uno USB: el español, con teclas muertas, Alt Gr y Bloq Mayús; su cola de letras, `leer_tecla`; Ctrl+C) y la **pantalla**, cada uno con su cerrojo: `escribir_trozo` (una ristra entera sin que se cuele otra tarea), `borrar_pantalla` (secciones 5 y 9). |
| `pci.cas` (Pci) | El **bus PCI**: leer y escribir la configuración de cada aparato (puertos `0xCF8` y `0xCFC`) y buscar los de una clase (la controladora SATA, las de USB), también detrás de los puentes. |
| `ata.cas` (Ata) | Los **discos duros ATA** del canal IDE primario, en PIO y con LBA de 28 bits: `identificar` (IDENTIFY: modelo y sectores), `leer_sectores`, `escribir_sectores` y `asentar` (sección 7). |
| `ahci.cas` (Ahci) | Los **discos SATA** de una controladora **AHCI**: los puertos, IDENTIFY, leer y escribir por **DMA** con **LBA de 48 bits** (sección 7). |
| `discos.cas` (Discos) | **Los discos, sean de la clase que sean** (IDE, SATA, USB): una tabla, y leer, escribir y asentar sin saber qué hay debajo. Lleva el **permiso de escritura** de cada disco. |
| `fat.cas` (Fat) | El **sistema de archivos FAT12/16/32**, para leer y escribir, con **varios volúmenes montados a la vez**: abrir por la ruta, leer, escribir, cortar, borrar, cambiar de nombre, hacer y borrar carpetas, los nombres largos, los clusters libres (sección 7). |
| `unidades.cas` (Unidades) | **Las unidades y sus letras**: mira las particiones de cada disco (tabla del **MBR** y **GPT**), monta cada volumen FAT y le da su letra (C:, D:... los de dentro; X:, W:, V:... las memorias USB; M: la unidad en memoria); y cuál es la **unidad del sistema**. (NTFS-EXFAT) También los NTFS y exFAT (la clase 07 del MBR). |
| `exfat.cas` (Exfat) | (NTFS-EXFAT) El sistema de archivos **exFAT**, de leer y escribir: el arranque, la FAT, el mapa de bits, la tabla de mayúsculas, los conjuntos de entradas con sus sumas, las cadenas sin FAT y los tamaños de 64 bits; lo llama `fat.cas` (sección 14 quinquetricies). |
| `ntfs.cas` (Ntfs) | (NTFS-EXFAT) El sistema de archivos **NTFS**, leerlo: la MFT con sus correcciones, los atributos y sus runs, `$ATTRIBUTE_LIST`, los índices B+, LZNT1, los dispersos; lo llama `fat.cas` (sección 14 quinquetricies). (NTFS-ESCRITURA) Al montar, si se puede escribir (sucio, hibernación, el diario, `$MFTMirr`). |
| `ntfsesc.cas` (NtfsEsc) | (NTFS-ESCRITURA) **Escribir en NTFS**: crear, escribir, cortar, borrar, cambiar de nombre, carpetas; los índices (árbol B), `$Bitmap` y la MFT que crecen, las listas de atributos; el volumen «sucio» mientras hay algo a medias. Ver [NTFS.md](NTFS.md). |
| `nombres.cas` (Nombres) | (NTFS-EXFAT) Lo común de los nombres de exFAT y NTFS: la página 437 y Unicode (las 128 letras de arriba, ida y vuelta), el nombre 8+3 de un nombre largo y las fechas de NTFS. |
| `usbbase.cas`, `xhci.cas`, `ehci.cas`, `uhci.cas`, `usb.cas` | **El USB** (sección 11): las controladoras **xHCI** (USB 3), **EHCI** (USB 2.0) y **UHCI** (USB 1.1), quitárselas a la BIOS, y **enumerar** lo que hay enchufado, también detrás de **concentradores**. |
| `usbhid.cas` (Usbhid) | Los **teclados y ratones USB** (y los paneles táctiles que se presentan como ratón): le dan a `consola.cas` y a `raton.cas` lo mismo que los PS/2. |
| `usbalm.cas` (Usbalm) | Las **memorias USB** (almacenamiento «solo a granel», órdenes SCSI): un disco más para `discos.cas`. |
| `sdhci.cas` (Sdhci) | (SDHCI) Las **tarjetas SD** y el **eMMC** por una controladora **SDHCI** (la de las tabletas Bay Trail): la del PCI, la dada a mano o la de «modo ACPI»; SD y eMMC, ADMA2 o PIO (sección 7, «Las tarjetas SD y el eMMC»). |
| `sdacpi.cas` (Sdacpi) | (SDHCI) Las controladoras SD/eMMC que solo dice ACPI (`ACPI.BIN`, la llamada 160), y lo aprendido de ellas en `\SDHCI.TXT`. |
| `usbcal.cas` (Usbcal) | **El USB en caliente** (desde la 0.8, sección 11): la tarea que mira los puertos y atiende lo que se enchufa y se desenchufa en marcha, y «quitar con seguridad». |
| `usbmovil.cas` (Usbmovil) | (MÓVIL) **El móvil por USB** (el «Anclaje de USB» de Android: RNDIS y CDC-NCM): lo reconoce, lo aparta para el servicio de red (la llamada 101) y lo recibe a granel sin esperar (sección 14 undetricies). |
| `registro.cas` (Registro) | El **registro del arranque**: lo que el núcleo dice de los discos y del USB, apuntado para guardarlo en `ARRANQUE.TXT`. |
| `fecha.cas` (Fecha) | La **fecha y la hora** del reloj de pila del PC (la CMOS), como las guarda la FAT; y **ponerlo en hora**. |
| `ajustes.cas` (Ajustes) | Los **ajustes de un sistema instalado** (`\HISPA\HISPA.INI`): el nombre del usuario y del equipo y el teclado (sección 12). |
| `usuario.cas` (Usuario) | Los **programas del anillo 3**: los carga **del disco** (o de los módulos de multiboot) en su espacio de direcciones y atiende la **llamada al sistema** (`int 0x80`, sección 6). |
| `permisos.cas` (Permisos) | (PROTEGE, 0.8.4) **La zona protegida**: quién puede escribir qué en `\HISPA` (la tabla), los secretos que solo lee su dueño, el **sello** que el núcleo pone a los programas del sistema por la ruta de la que los carga y la marca de **servicio** (sección 14 sexies). |
| `video.cas` (Video) | El **modo gráfico**: el que haya dejado el cargador (multiboot) o el de la **VBE de Bochs/QEMU**; la memoria de la pantalla, a la vista del núcleo; y, si el modo no es de 32 bits, el volcado a 24 o a 16 (sección 10). |
| `edid.cas` (Edid) | Lo que dice la **pantalla** de sí misma (su EDID): en QEMU, de su tarjeta; en las Intel, por el DDC con el GMBUS; la nativa, lo más grande y su nombre (sección 10). |
| `grafico.cas` (Grafico), `letra.cas` (Letra) | **Dibujar**: los lienzos; rectángulos, degradados, esquinas redondas, líneas, círculos, el disquete de la casa, texto con la **letra de 8x16** (la de Hispa Ventanas, hecha por `hazletra.py`) y copiar de un lienzo a otro. |
| `raton.cas` (Raton) | El **ratón** (el PS/2, por la IRQ 12, o uno USB): dónde está la flecha y la cola de clics. |
| `touchpad.cas` (Touchpad) | (TOUCHPAD) **El touchpad Synaptics en modo absoluto**: de sus paquetes, el ratón (mover, tocar para hacer clic, el borde derecho como rueda, dos dedos, la palma); sin tocar el equipo (sección 14 sexvicies). |
| `hiddesc.cas` (Hiddesc) | (I2CHID) **Los descriptores de informe HID**, sin tocar el equipo: dónde van los botones, los ejes y la rueda del ratón, el «modo de entrada» de los touchpads de precisión; y lo de HID sobre I2C (el descriptor de 30 octetos, las órdenes). Lo usan `usbhid.cas` e `i2chid.cas` (sección 14 duodetricies). |
| `i2c.cas` (I2c) | (I2CHID) **Las controladoras I2C de Intel LPSS** (DesignWare; Skylake en adelante): sacarlas del reinicio, la velocidad, escribir y leer con «repeated start» (sección 14 duodetricies). |
| `i2chid.cas` (I2chid) | (I2CHID) **Los touchpads HID sobre I2C**: lo que dice ACPI.BIN (la llamada 159), RESET, el descriptor de informe, el modo ratón y leer sus informes (sección 14 duodetricies). (TÁCTIL, 0.8.14) Y **las pantallas táctiles** (la FocalTech FTSC9999 del Acer One 10): el modo del dispositivo a 2, puntero absoluto; tocar es un clic, mantener 0,8 s el botón secundario, moverse arrastra; «tactil=c/x/y» la gira. |
| `i2cacpi.cas` (I2cacpi) | (TÁCTIL, 0.8.14) **Las I2C de modo ACPI sin ACPI** (Bay Trail): lee `\I2C.TXT` (lo aprende `acpi/pentium/lpss.c` en un arranque con ACPI: las I2C 80860F41, las patillas de sus `_PS0`, la pantalla y los demás aparatos) o «i2c=UID:BASE[:BASE1]/ESCLAVO[:REG]»; y `\PONTACTIL.TXT` (la memoria de prueba copia el núcleo nuevo a lo instalado). (TÁCTIL 2) Todas las I2C con `_STA`, lo que escriben sus `_PS0` en la memoria («mem=»), 300 ms tras el reinicio de la pantalla, y la batería por I2C sin ACPI («bateria=», a la pila de la bandeja). |
| `acel.cas` (Acel) | (TÁCTIL, 0.8.14) **El acelerómetro** (Bosch BMA2x2, Kionix KXCJ9, Memsic MXC4005/6655, por su `_HID`): hacia dónde está la pantalla, en el registro y en el Administrador de dispositivos. (TÁCTIL 2) Con él, **el escritorio gira la pantalla** (90, 180, 270: `Video.gira`, `Ventanas.gira_pantalla`); «Bloquear el giro de la pantalla» en el menú del tapiz, «singiro» y «giroinverso» en la línea del cargador. |
| `tactilsim.cas` (Tactilsim) | (TÁCTIL, 0.8.14) Con «tactilsim», las pruebas: la DesignWare de mentira, registro a registro, con una pantalla FocalTech en 38h y un guion de toques (parte 61). (TÁCTIL 2) Con «tactilsim=acer», la del Acer de verdad: la pantalla solo en la I2C4, que no contesta hasta 200 ms después de soltar su reinicio (la patilla FED0D098h) y con el descriptor en 0000h; un Kionix KXCJ9 en la I2C3 que se gira; el medidor de la batería en la I2C1. |
| `ventanas.cas` (Ventanas) | El **gestor de ventanas**: un lienzo por ventana, el marco, el orden, componer solo lo que cambia con doble búfer, la flecha (y sus formas), mover y **cambiar de tamaño**, y repartir el ratón y las teclas. |
| `emergente.cas` (Emergente) | Los **menús emergentes**: el del botón secundario y el que cuelga de una barra de menús. |
| `terminal.cas` (Terminal) | Los **terminales**: dos tubos para que una ventana tenga dentro al intérprete de órdenes y a sus programas. |
| `escritorio.cas` (Escritorio) | El **escritorio**: el tapiz y sus **iconos**, la barra de tareas, el menú Inicio, el reloj, los cuadros (apagar, configuración, «Acerca de»), los menús del botón secundario, y la tarea que lo mueve todo. |
| `tableta.cas` (Tableta) | (TABLETA) **El modo tableta**: la pantalla de inicio con iconos grandes por páginas y carpetas, la barra de arriba (la hora, la batería, el Wi-Fi, el Bluetooth) con sus ajustes rápidos, la de abajo (Atrás, Inicio, Abiertas), las tarjetas de lo abierto y «¿Pasar a modo tableta?» (sección 14 tertricies). |
| `tecladop.cas` (Tecladop) | (TABLETA) Lo del núcleo para **el teclado en pantalla** (TECLADO.BIN): el campo de texto con el foco, su ventana al pie y las teclas que mete en la cola (las llamadas 260 a 263). |
| `letragrande.cas` (LetraGrande) | (TABLETA) La letra «muy grande» del modo tableta (DejaVu, renglón de 44 puntos), ya rasterizada; la hace `hazletrasuave.py`, como `letrasuave.cas`. |
| `organiza.cas` (Organiza) | (ICONOS) **Dónde van los iconos del tapiz**: la zona de trabajo (sin la barra ni el dock), la rejilla, organizarlos (por nombre, tipo, tamaño o fecha), la organización automática, la cuadrícula, las páginas si no caben, `ICONOS.INI` y los archivos de la carpeta ESCRITOR (sección 10, «Los iconos del tapiz»). |
| `red.cas` (Red) | **La red**, lo que pone el núcleo (sección 14): el cartero entre los programas y el servicio de red (`RED.BIN`) —y el servicio TLS (`TLS.BIN`), con la llamada 99—, y lo que solo el servicio de red puede pedir: los puertos, memoria física seguida para el DMA, los registros de la tarjeta y su interrupción. |

| `energia.cas` (Energia) | **Apagar de verdad, reiniciar y la batería**: las llamadas del servicio de ACPI (`ACPI.BIN`, un programa del anillo 3 con ACPICA) y la 154; apagar por ACPI (S5) y reiniciar (FADT, 8042, CF9h); la pila de la bandeja y su recuadro de ayuda (sección 11). |
| `dispositivos.cas` (Dispositivos) | **Lo que hay en el equipo y qué lo lleva** (desde la 0.8.3): las llamadas 155 (la lista, de solo lectura) y 156 (lo que apuntan los servicios del anillo 3), para el Administrador de dispositivos (sección 10). |
| `sonido.cas` (Sonido) | (SONIDO) **El sonido**, lo que pone el núcleo (sección 14 decies): los canales de los programas (sus colas), el volumen general, el silencio, los sonidos del sistema y las órdenes para el servicio de sonido (`SONIDO.BIN`); las llamadas 190 a 199. |
| `preferencias.cas` (Preferencias) | (PANEL) **Los ajustes del Panel de control** (sección 14 quattuordecies): la llamada 174, aplicarlos (el ratón, el teclado, el tema, el tapiz...) y `PANEL.INI`, que escribe solo el núcleo. |
| `cursores.cas` (Cursores) | (PUNTEROS) **Las formas del puntero** (sección 14 septemvicies): 13 formas vectoriales en seis juegos, cuatro tamaños, once colores y en espejo; la caché de lo medido. |
| `apuntero.cas` (Apuntero) | (PUNTEROS) La llamada 177 y `PUNTERO.INI` (por usuario). |
| `iconpanel.cas` (Iconpanel) | (PANEL) **Los iconos del Panel de control** (Configuración y PANEL.BIN), dibujados, cada uno con su forma. |
| `win32.cas` (Win32) | [WIN32] **Lo de los programas de Windows** (sección 14 quater): las llamadas 180 a 182 (páginas en cualquier sitio de la zona del programa, el mapa de las teclas, las ventanas sin marco o a pantalla completa). |
| `semilla.cas` (Semilla) | El programa: arranca todo lo anterior; las **excepciones** (con el fallo de página, que se atiende) y la **consola del núcleo** con sus órdenes (sección 9). |

Y, para el anillo 3 (`modelo usuario`, CASTEL32.md §1), también en Castel:

| Archivo | En el disco | Qué es |
|---|---|---|
| `llamadas.cas` (Llamadas) | — | El **módulo de las llamadas al sistema** para los programas: `tecla`, `leer_línea` (con su historia), `abrir`, `crear`, `leer`, `escribir_archivo`, `mover`, `cortar`, `cerrar`, `borrar`, `renombrar`, `crear_carpeta`, `cambiar_carpeta`, `redirigir`, `entrada`, `lanzar`, `esperar`, `argumentos`, `dato`, `más_memoria`...; y las **ventanas** (`ventana`, `suceso`, `rectángulo`, `degradado`, `texto`, `mapa`...), los **menús** (`menú`), el **portapapeles** (`al_portapapeles`, `del_portapapeles`) y los terminales. Un programa lo importa y no escribe ni una `int 0x80`. |
| `barramenu.cas` (Barramenu) | — | La **barra de menús** de una ventana (Archivo, Edición, Ayuda): pintarla, saber qué rótulo se ha pulsado y abrir su menú. |
| `sha256.cas` (Sha256) | — | El resumen **SHA-256** (FIPS 180-4): `empezar`, `añadir`, `acabar` (sección 13). |
| `uinstala.cas` | `INSTALAR.BIN` | **INSTALAR**: instala el sistema en el disco duro, en pantalla azul (sección 12). (DISCOS, 0.8.16) Las tablas de particiones y la FAT32, de `particiones.cas`. |
| `uformat.cas` | `FORMATEA.BIN` | (DISCOS, 0.8.16) **FORMATEAR X:**: FAT16 o FAT32, la etiqueta, rápido o completo (sección 14 quatertricies). |
| `uparti.cas` | `PARTICIO.BIN` | (DISCOS, 0.8.16) **PARTICIONES**: las tablas MBR y GPT de los discos; crear, borrar, la activa, una tabla nueva (sección 14 quatertricies). |
| `particiones.cas` (Particiones) | (módulo) | (DISCOS, 0.8.16) Lo común de INSTALAR, Mi equipo, FORMATEAR y PARTICIONES: leer y cambiar la tabla (MBR y GPT, con su CRC-32), el formato FAT16 y FAT32 a pasos (para la barra) y lo de las órdenes. |
| `udprueba.cas` | `DPRUEBA.BIN` | (DISCOS) Solo para las pruebas (parte 67): el cerrojo del núcleo sobre un disco tomado. |
| `upaquete.cas` | `PAQUETES.BIN` | **PAQUETES**: instala, actualiza y quita paquetes `.HPQ`, con sus dependencias, sus sumas y deshaciendo lo que quede a medias (sección 13). |
| `uactual.cas` | `ACTUALIZ.BIN` | La ventana **«Programas y actualizaciones»** del escritorio: la de PAQUETES (sección 13). |
| `uasiste.cas` | `ASISTE.BIN` | El **asistente del primer arranque** de un sistema instalado (sección 12). |
| `ubloc.cas` | `BLOC.BIN` | El **Bloc de notas** 1.0 del escritorio (sección 14 quindecies), con sus módulos: `bloctxt.cas` (el texto: búfer con hueco y la historia), `blocvis.cas` (lo que se ve), `blocarc.cas` (leer y guardar), `blocbus.cas` (buscar), `blocexp.cas` (expresiones regulares), `blocpag.cas` (las páginas), `blocdif.cas` (comparar), `bloclen.cas` con `bloc/lenguajes/*.LEN` y `blocdef.cas` (los lenguajes), `letramono.cas` (la letra de ancho fijo) y `blocmem.cas` (la memoria). |
| `uequipo.cas` | `EQUIPO.BIN` | **Mi equipo**: las unidades (con su letra, de qué son y lo que cabe en ellas) y lo que hay dentro (sección 10). |
| `udisposi.cas` | `DISPOSIT.BIN` | El **Administrador de dispositivos**: el PCI, el USB, ACPI, los discos, lo de siempre y el procesador, con el controlador de cada cosa, sus recursos y un informe (sección 10). |
| `uconsola.cas` | `CONSOLA.BIN` | La **Consola** del escritorio: el intérprete de órdenes dentro de una ventana (sección 10). |
| `uordenes.cas` | `ORDENES.BIN` | El **intérprete de órdenes** (sección 8). |
| `uhola.cas` | `HOLA.BIN` | Escribe, suma, duerme, pide su número de tarea y prueba que la llamada al sistema no le deja enseñar la memoria del núcleo. |
| `ueco.cas` | `ECO.BIN` | Enseña sus argumentos (y acaba con cuántas palabras eran). |
| `umalo.cas`, `ucli.cas` | `MALO.BIN`, `CLI.BIN` | Los que hacen lo que no deben: leer la memoria del núcleo y hacer `cli`. |
| `uprueba.cas` | `PRUEBA.BIN` | Prueba las llamadas al sistema desde dentro: la memoria que crece, leer un archivo a trozos, abrir de más, punteros que no son suyos, lanzar y esperar, escribir dos a la vez. |
| `uescribe.cas` | `ESCRIBE.BIN` | Prueba **escribir en el disco** desde dentro: crear, escribir a trozos, leer de vuelta, escribir en medio, cortar, alargar con hueco, añadir; lo que no se puede; las carpetas; con `lleno`, llena el disco y lo vacía. |
| `redes.cas` (Redes) | — | La **red para los programas** (sección 14): `estado_red`, `resolver`, `ping`, `conectar`, `enviar`, `recibir`, los puertos UDP... |
| `ured.cas` con `rbase.cas`, `rtarjeta.cas`, `ryukon.cas`, `rpila.cas` y `rtcp.cas` | `RED.BIN` | El **servicio de red**: las tarjetas y la pila TCP/IP (sección 14). |
| `tls/tls.c` con BearSSL (en C: `tls/hacer.sh`) | `TLS.BIN` | El **servicio TLS**: las conexiones cifradas, HTTPS (sección 14). |
| `sonido/*.c` (en C: `sonido/hacer.sh`) | `SONIDO.BIN` | (SONIDO) El **servicio de sonido** (HD Audio, AC'97 y Sound Blaster 16; la mezcla; los sonidos del sistema) y la orden **SONIDO** (sección 14 decies). |
| `uhttps.cas` (con `biblioteca32/https.cas`) | `HTTPS.BIN` | La orden **HTTPS**: pedir direcciones con la biblioteca `Https` (sección 14). |
| `uipconf.cas`, `uping.cas`, `udescarg.cas` | `IPCONFIG.BIN`, `PING.BIN`, `DESCARGA.BIN` | **IPCONFIG**, **PING** y **DESCARGAR** (sección 14). |
| `upanel.cas` | `PANEL.BIN` | (PANEL) **El Panel de control**: Fecha y hora, Ratón, Teclado, Red y Wi-Fi, Energía y Personalización (sección 14 quattuordecies). |
| `uraton.cas` | `RATON.BIN` | (TOUCHPAD) **El touchpad**: qué hay, `RATON /TOUCHPAD` (graba lo que manda en TOUCHPAD.TXT), `/ANALIZA` y `/INYECTA` (las pruebas) (sección 14 sexvicies). |
| `panelpun.cas` | (en `PANEL.BIN`) | (PUNTEROS) **Panel de control › Ratón › Puntero**: la forma, el tamaño, el color, el rastro, localizar y para zurdos, con la vista previa. |
| `upuntest.cas` | `PUNTEST.BIN` | (PUNTEROS) La prueba de los punteros (la parte 51; no va en el sistema). |
| `uhidprue.cas` | `HIDPRUEB.BIN` | (I2CHID) La prueba de `hiddesc.cas`: descriptores de informe, informes, descriptores HID y órdenes, de un archivo (con corre32, la parte 52). |
| `uhorared.cas` con `ntp.cas` y `zonas.cas` | `HORARED.BIN` | (NTP) **La hora por Internet** (SNTP) y el horario de verano; la orden HORARED (sección 14 quattuordecies). |
| `panelaj.cas` (Panelaj) | — | (PANEL) Las llamadas 174 (los ajustes) y 175 (la hora exacta) para los programas. |
| `ubucle.cas` | `BUCLE.BIN` | El que no acaba nunca (da vueltas, duerme, espera teclas o escribe sin parar): para probar **Ctrl+C**. |

---

## 3. La memoria

Las direcciones (lo mismo en todos los espacios, menos la parte del usuario):

| Desde | Hasta | Qué |
|---|---|---|
| `0x00000000` | la memoria que haya (hasta 1 GB) | **la identidad**: la memoria de verdad, tal cual. El núcleo, sus variables, la pantalla y los marcos (un marco se toca por su dirección física). Solo el anillo 0. |
| `0x40000000` | `0xBFFFFFFF` | **el programa de usuario** (anillo 3): cada uno, en su directorio. Su código y sus datos; detrás, lo que pida de más (`más_memoria`, sección 6); y arriba del todo (desde `0xBFC00000`), **su pila**, que crece hacia abajo. |
| `0xC0000000` | `0xC3FFFFFF` | **el montón del núcleo** (hasta 64 MB: de él salen los lienzos de las ventanas, el doble búfer y el tapiz). |
| `0xD0000000` | `0xD03FFFFF` | **la zona a la demanda** (4 MB): vacía; el fallo de página pone un marco donde se toque. |
| `0xE0000000` | `0xE0FFFFFF` | **la pantalla gráfica** (16 MB): la memoria de la tarjeta, que está muy por encima de la RAM, puesta aquí cuando se entra en un modo gráfico. Sus tablas están hechas desde el arranque: la ven todos los espacios de direcciones. |
| `0xE8000000` | `0xE83FFFFF` | **los registros de los aparatos** (4 MB): los de la controladora AHCI y los de las de USB, que también están por encima de la RAM (`mapear_aparato`, sin caché). Su tabla, hecha desde el arranque. |

- Los marcos salen del **mapa de memoria de multiboot**; sin él, de la memoria
  alta que diga el cargador. Con QEMU y 32 MB: 8160 marcos, unos 7835 libres al
  arrancar.
- El directorio del núcleo lleva la identidad con páginas de 4 K (sin páginas
  grandes: vale para el 386) y, hechas desde el principio, las tablas del montón y
  de la zona a la demanda. Así, lo que se ponga ahí después lo ven todos los
  espacios de direcciones, que **copian las entradas del núcleo** al hacerse.
- La paginación se enciende con `CR0.PG` sobre ese directorio. Cambiar de espacio
  es cambiar CR3 (lo hace el cambio de tarea si la siguiente tiene otro). Quitar
  una página del directorio en uso vuelve a cargar CR3 (la TLB se vacía); no se
  usa `invlpg`, que es del 486. **También se vacía al quitar una página del
  núcleo** (del montón o de la zona a la demanda) aunque el directorio puesto sea
  el de un programa: el núcleo trabaja ahora dentro de las llamadas al sistema,
  con el directorio del programa, y esas páginas están en todos. (Sin eso, el
  montón que bajaba y volvía a subir escribía en el marco viejo: salió al lanzar
  dos programas a la vez desde el anillo 3.)
- **El fallo de página** (excepción 14) mira CR2 y el código de error. Si es del
  núcleo, en la zona a la demanda y la página no estaba, le pone un marco a cero y
  vuelve: la instrucción se repite y ahora llega. Si no, dice dónde ha sido y por
  qué (`lectura`/`escritura`, `núcleo`/`anillo 3`, `no presente`/`protección`) y en
  qué instrucción; si era del anillo 3, se acaba esa tarea y el núcleo sigue; si era
  del núcleo, se para (código 14).

## 4. El montón

Bloques seguidos, cada uno con una **cabecera** (magia, tamaño, estado, lo pedido),
lo pedido, un **relleno** de `0xCD` (4 octetos por lo menos) y un **pie** (tamaño y
otra magia). Se toma el primer hueco que valga (partiéndolo si sobra); si no hay,
el montón crece poniendo marcos debajo, de página en página. Al soltar se juntan
los huecos vecinos (nunca hay dos seguidos) y, si lo suelto es lo de arriba del
todo, el montón baja y **devuelve los marcos**.

Al soltar se comprueba todo: que el puntero sea de un bloque, las dos magias, el
tamaño, el estado y que el relleno siga intacto. Un bloque que **se suelta dos
veces**, un puntero que **no es de un bloque** o lo **escrito más allá de lo
pedido** se dicen, y el montón no se toca. `revisar()` recorre el montón entero con
las mismas comprobaciones y cuenta lo que hay.

## 5. Las tareas

Cada tarea tiene su ficha (estado, nombre, su pila del núcleo de 8 K, del montón,
su directorio, cuándo despierta, quién la espera, con qué ha acabado, sus turnos y
sus tics) y la pila guarda lo demás: **lo que hay en la pila de una tarea parada es
lo que dejó la interrupción que la paró** (lo que apila el procesador y lo que
guarda `pushad`). La ficha guarda dónde empieza eso, su «marco».

**Cambiar de tarea es cambiar de marco**: las dos funciones de interrupción que
cambian (el reloj, IRQ 0, y la 0x30, la de `ceder()`) guardan su EBP (que, nada más
entrar, apunta a lo de `pushad`) en la ficha de la que corre, eligen la siguiente y
ponen en EBP el de ella; su salida normal (`mov esp, ebp`, `popad`, `iretd`) la
reanuda. Una tarea nueva lleva su marco hecho a mano, como si la hubieran parado
justo al empezar (y, encima, adónde vuelve su función al acabar). Para el anillo 3,
el marco lleva además la pila y el selector de usuario, y el TSS da al procesador
la pila del núcleo de la tarea que corre.

- **Apropiativa**: a cada tic (100 por segundo), si hay otra tarea lista, le toca a
  ella (por turno, de una cola). Dos tareas que cuentan sin parar y no ceden nunca
  se alternan cien veces por segundo (la orden `turnos`).
- Si no hay nadie listo, corre la **ociosa**: un `hlt` detrás de otro.
- **`dormir(n)`**: la tarea pasa a la lista de las dormidas hasta el tic que toca
  (el reloj las despierta).
- **`bloquear()` y `despertar_tarea(t)`**: esperar a algo. La consola espera así a
  las teclas: el teclado la despierta.
- **`terminar(c)`** y **`esperar(t)`**: una tarea acaba con su código (también la
  que vuelve de su función, con 0); quien la espera la recoge: su pila vuelve al
  montón y, si es del anillo 3, su espacio de direcciones entero vuelve a los
  marcos libres.
- **Padres y huérfanas**: cada tarea sabe quién la hizo. Si un programa acaba sin
  esperar a los que lanzó, se quedan huérfanos y **los recoge el núcleo** cuando
  acaban (`recoger_huérfanas`, al hacer una tarea nueva y en la consola).
- **Los cerrojos** (`tomar(c)` y `soltar(c)`): lo que es de todos y tarda (la
  pantalla, el teclado, el canal del disco, la FAT) lo usa una tarea cada vez. La
  que encuentra el cerrojo tomado **espera en su cola, sin tapar las
  interrupciones**: el reloj sigue repartiendo el procesador entre las demás. Quien
  lo suelta se lo da a la primera de la cola. La misma tarea lo puede tomar varias
  veces.
- **La consola con su cerrojo** (`consola.cas`): la llamada al sistema `escribir`
  saca su ristra entera con el cerrojo de la pantalla tomado, así que dos
  programas que escriben a la vez no se mezclan las letras (las pruebas lanzan dos
  que escriben 120 líneas cada uno sin parar: salen las 240 enteras). La tecla de
  retroceso mueve el cursor un sitio atrás (también en la pantalla). Lo que
  escribe el núcleo con `escribir()` va directo, sin cerrojo (una excepción
  siempre puede decir lo suyo); una tarea del núcleo que quiere una línea entera la
  envuelve en `tomar_consola()` y `soltar_consola()` (antes tapaba las
  interrupciones). Leer el teclado también va con cerrojo: si varias tareas leen,
  esperan en fila.
- **(0.8.15) Un cerrojo por línea** (`consola.cas`, `coge_línea` y
  `suelta_línea`): la línea a medias tiene dueño, la tarea que empezó a
  escribirla, y la suelta con su «\n». Otra que quiera escribir espera (de tic
  en tic) mientras el dueño esté en la cola para correr, no haya tenido el
  procesador 0,25 s desde que escribió en ella y no haya pasado 1,5 s (0,1 s si espera: el disco, una tecla). Vale para
  todo: la llamada 1, la 61 (solo al puerto serie) y lo que escribe el núcleo
  (el compilador, en `modelo núcleo`, manda `castel_salida` a
  `C_salida_gancho` si está puesto). No espera nunca con las interrupciones
  tapadas (una excepción, una interrupción), sin tareas ni en la ociosa. Antes, por el puerto serie,
  «escritorio: paso: la horACPI: tablas cargadas...»: las pruebas que buscan
  una línea (el Termómetro) fallaban de vez en cuando. La parte 8 lo prueba con
  BUCLE.BIN «lineas»: dos programas, 300 líneas cada uno, en cinco trozos.
- **Ctrl+C acaba los programas en marcha.** Cuando el teclado lo ve, marca los
  programas del anillo 3 (menos los que han dicho que lo atienden ellos: un
  intérprete de órdenes) para acabar, y despierta a los que dormían o esperaban
  una tecla o a otro programa. **Una tarea solo se acaba cuando no está a medias
  de nada del núcleo**: al entrar o al salir de una llamada al sistema, o cuando
  el reloj la pilla corriendo en el anillo 3 (así se para también un programa que
  da vueltas sin llamar nunca al sistema). Se le cierran sus archivos (lo escrito
  queda en el disco), sale `^C` y acaba con el código 254; quien la esperaba
  sigue. A los que lo atienden ellos les llega como una tecla (el 3) si no había
  nadie a quien acabar, y se les apunta para que puedan preguntarlo (`hubo_corte`).
- **La carpeta de trabajo** es de cada tarea (un texto en su ficha: «» la raíz, o
  `\UNA\OTRA`); la hereda de quien la lanza, igual que **adónde va lo que
  escribe** (a la pantalla, o a un archivo: la redirección).

## 6. El anillo 3

Un programa de usuario es un binario plano de Castel con `modelo usuario`, con una
cabecera (`HPU3`, dónde va, dónde acaba lo del archivo, dónde lo que empieza a
cero, por dónde se empieza). El núcleo lo carga **de un archivo del disco** (lo lee
entero a su montón) o de un módulo de multiboot: le hace un **directorio de páginas
nuevo**, le pone marcos desde `0x40000000` hasta el final de sus variables (páginas
del usuario), copia lo del archivo y hace su tarea, que empieza en el anillo 3, con
sus argumentos guardados aparte (un texto).

La **llamada al sistema** es la `int 0x80` (una puerta que se puede llamar desde el
anillo 3). Lo que se pide va en EAX y sus datos en EBX, ECX y EDX; lo que se
devuelve, en EAX. Un programa en Castel no la escribe: `escribir` y `salir` son del
lenguaje, y lo demás lo da el módulo **Llamadas** (`llamadas.cas`).

| EAX | Qué | En `Llamadas` | Devuelve |
|---|---|---|---|
| 1 | escribir ECX octetos desde EBX | `escribir()`, `escribir_trozo` | los escritos |
| 2 | acabar con el código de EBX | `salir()`, volver de `principal` | (no vuelve) |
| 3 | dormir EBX tics | `dormir` | 0 |
| 4 | los tics desde que arrancó | `tics` | |
| 5 | el número de la tarea | `mi_tarea` | |
| 6 | **leer una tecla** (EBX = 0: la espera; 1: solo si la hay) | `tecla`, `tecla_si_hay`, `leer_línea` | la letra (página 437); 0x100 + su código si no es letra (las flechas...); o 0 |
| 7 | **abrir** el archivo o la carpeta de nombre EBX, del modo ECX (0 leer; 1 leer y escribir; 2 crearlo o dejarlo vacío; 3 escribir al final, creándolo si no está) | `abrir`, `abrir_para`, `crear` | su manejador |
| 8 | **leer** del archivo EBX, a ECX, hasta EDX octetos | `leer` | los leídos (0: el final) |
| 9 | **cerrar** el archivo EBX | `cerrar` | |
| 10 | **lanzar** el programa de nombre EBX con los argumentos ECX | `lanzar` | el número de su tarea |
| 11 | **esperar** a que acabe la tarea EBX (una lanzada por uno mismo); con ECX = 1, sin esperar (`acabada`: `SIGUE` si no ha acabado); (CORTES) con ECX = 2, **acabarla** a ella y a las que haya lanzado, esté esperando a lo que esté (la red, el disco): «Cancelar» y lo que no responde | `esperar`, `acabada`, `acabar_hija` | su código de salida |
| 12 | la entrada siguiente de la carpeta EBX, a ECX (32 octetos) | `entrada` | 1, o 0 si no hay más |
| 13 | lo que mide el archivo EBX | `largo_de` | |
| 14 | los argumentos del programa, a EBX (caben ECX) | `argumentos` | su largo |
| 15 | un dato del sistema (marcos libres y totales, páginas del programa, versión, tareas, la FAT, los clusters libres...) | `dato` | |
| 16 | borrar la pantalla | `borrar_pantalla` | |
| 17 | **mover el final de la memoria** del programa EBX octetos (con signo) | `más_memoria`, `menos_memoria` | el final de antes |
| 18 | **escribir** en el archivo EBX, desde ECX, EDX octetos | `escribir_archivo` | los escritos (menos si se llena el disco) |
| 19 | **mover la posición** del archivo EBX a ECX octetos (con signo) del principio (EDX = 0), de donde está (1) o del final (2) | `mover` | la posición nueva |
| 20 | **cortar** el archivo EBX en su posición (o alargarlo con ceros hasta ella) | `cortar` | 0 |
| 21 | **borrar** el archivo de nombre EBX | `borrar` | 0 |
| 22 | **cambiar el nombre** EBX por el nombre ECX (un archivo, también a otra carpeta) | `renombrar` | 0 |
| 23 | **hacer la carpeta** de nombre EBX | `crear_carpeta` | 0 |
| 24 | **borrar la carpeta** de nombre EBX (vacía) | `borrar_carpeta` | 0 |
| 25 | la **carpeta de trabajo** pasa a ser la de nombre EBX | `cambiar_carpeta` | 0 |
| 26 | la carpeta de trabajo, a EBX (caben ECX) | `carpeta_actual` | su largo |
| 27 | **redirigir**: lo que escriba el programa (y los que lance) va al archivo EBX, abierto para escribir (0xFFFFFFFF: otra vez a la pantalla) | `redirigir` | 0 |
| 28 | la entrada siguiente de la carpeta EBX, a ECX, y su **nombre largo**, a EDX (256 octetos) | `entrada_larga` | 1, o 0 si no hay más |
| 29 | **Ctrl+C**: lo atiende el programa (EBX = 1) o lo acaba (0) | `atender_corte` | 0 |
| 30 | ¿se ha pulsado Ctrl+C desde la última vez que se preguntó? | `hubo_corte` | 1 o 0 |
| 31 | el teclado: el español (EBX = 1) o el de EE. UU. (0); con otra cosa, solo dice cuál hay | `poner_teclado`, `teclado_español` | 1 o 0 |
| 32 | **una ventana nueva**: su nombre en EBX, y el ancho (ECX) y el alto (EDX) de lo de dentro | `ventana` | su número |
| 33 | cerrar la ventana EBX | `cerrar_ventana` | 0 |
| 34 | **dibujar** en la ventana EBX lo que dice la orden de ECX (qué, dónde, lo que mide, dos colores, unos datos y un número): un rectángulo, un degradado, uno redondeado, un borde, una línea, texto (fino, en negrita o sobre fondo), un mapa de puntos de 32 bits, desplazar un trozo, el disquete | `rectángulo`, `degradado`, `redondeado`, `marco`, `línea`, `texto`, `texto_negrita`, `texto_fondo`, `mapa`, `desplazar`, `disquete` | 0 |
| 35 | **el suceso siguiente** de la ventana EBX, a ECX (16 octetos); con EDX = 1, lo espera | `suceso` | 1, o 0 si no hay |
| 36 | cambiar el nombre (EBX: la ventana; ECX: el nombre) | `título` | 0 |
| 37 | **los terminales** (sección 10): EBX = 0, hacer uno; 1, leer lo que han escrito los de dentro (a ECX, hasta EDX octetos); 2, una tecla para ellos (ECX); 3, Ctrl+C | `hacer_terminal`, `leer_terminal`, `teclear`, `cortar_terminal` | |
| 38 | **poner en marcha el escritorio** | `escritorio` | 1 o 0 |
| 39 | **un menú emergente** para la ventana EBX, como dice lo de ECX (dónde, las opciones separadas por «\|», las que salen en gris y una etiqueta): lo elegido llega luego como el suceso «menú» | `menú` | 0 |
| 40 | **el portapapeles**: EBX = 0, guardar los EDX octetos de ECX; 1, copiar lo que hay a ECX (hasta EDX); 2, cuánto hay | `al_portapapeles`, `del_portapapeles`, `en_portapapeles` | los octetos |
| 41 | **lanzar un programa y soltarlo** (EBX: el nombre; ECX: sus argumentos): no hay que esperarlo | `lanzar_suelto` | su tarea |
| 42 | **la unidad de trabajo**: cambiarla (EBX: su letra; 0: solo preguntar) | `unidad` | la letra de la que queda |
| 43 | lo que se sabe de **la unidad** número EBX (o del disco sin unidad), a ECX | `info_unidad` | 1, o 0 si no hay tantas |
| 60 | **texto en la pantalla de texto**: EDX letras de ECX en la columna (bits 0-7 de EBX) y la fila (8-15), con el color de los bits 16-23; con el bit 31, EDX veces la letra ECX. No con el escritorio en marcha ni en un terminal | `texto_en`, `letras_en` | las escritas |
| 61 | ECX octetos de EBX, **solo al puerto serie** | `al_serie` | |
| 62 | **el cursor** de la pantalla de texto, a la columna y la fila de EBX (una fila de 25 para arriba: no se ve) | `cursor_en` | 0 |
| 63 | lo que se sabe del **disco** número EBX (su clase, sus sectores, su modelo, si se puede instalar en él), a ECX | `info_disco` | 1, o 0 si no hay tal disco |
| 64 | **leer sectores** del disco EBX, como dice ECX (el primero, cuántos —hasta 128— y adónde) | `leer_disco` | 0 |
| 65 | **escribirlos**. Solo con `instalar` en la línea del cargador, en un disco de dentro que no lleve la unidad del sistema (nunca en una memoria USB); las unidades de ese disco dejan de estar montadas | `escribir_disco` | 0 |
| 66 | **reiniciar** el equipo | `reiniciar` | (no vuelve) |
| 67 | **poner en hora el reloj del PC**: la fecha (EBX) y la hora (ECX), como las guarda la FAT | `poner_reloj` | 0 |
| 68 | **los ajustes** (`HISPA.INI`): EBX = 0, leerlos otra vez; 1, el nombre del usuario, a ECX; 2, ¿está el sistema instalado en el disco?; 3, el nombre del equipo | `releer_ajustes`, `nombre_usuario`, `sistema_instalado`, `nombre_equipo` | |
| 130 | **quitar con seguridad** la memoria USB de la unidad de letra EBX (desde la 0.8): lo pendiente se escribe, la memoria se para y sus unidades dejan de estar | `quitar_memoria` | 0 (`QUITADA`), ya se puede quitar; 1, no hay tal unidad; 2, no es una memoria USB; 3 (`ES_DEL_SISTEMA`), el sistema corre desde ella |
| 131 | las veces que han **aparecido o desaparecido unidades** (además, a las ventanas de los programas les llega `EV_UNIDADES`) | `cambios_unidades` | ese número |
| 134 | (REPRODUCTOR) **el CD de música** del lector de la letra EBX: ECX = 0, la tabla de las pistas (una `Toc_cd`) a EDX; 1, leer sectores de sonido (una `Pide_sonido` en EDX: el lba, cuántos —hasta 64—, adónde; 2.352 octetos cada uno); 2, en crudo (sección 14 sexdecies) | `cd_pistas`, `cd_sonido` | 0, `NO_HAY` o `MAL` |
| 135 | (REPRODUCTOR) **el icono de la ventana** EBX (suya) **en la bandeja**: ECX, 16 x 16 puntos, la ayuda y las opciones de su menú; 0, quitarlo. Los clics le llegan como `EV_BANDEJA` | — | 0 |
| 170 | (explorador, 21/11) **los atributos** del archivo o la carpeta de nombre EBX: con ECX = 0xFFFFFFFF, solo leerlos; si no, poner los de solo lectura, oculto, de sistema y archivo (`0x27`: los de carpeta y volumen no se tocan) | `atributos_de`, `poner_atributos` | los que quedan, o un error |
| 171 | (explorador) **lo soltado fuera de la ventana**: EBX, la ventana (suya); ECX, una `Suelta` (el punto, dentro de la ventana, y una ruta entera con su letra). Lo recoge el escritorio: en el dock, se fija (o va a la Papelera); en el tapiz, un acceso nuevo | `soltar_fuera` | 0 (`EN_USO` si aún no ha recogido el de antes) |
| 172 | (MIRADOR) **una imagen como tapiz**: EBX = 1, la de ECX (una `Imagen_tapiz`: el ancho, el alto y sus puntos 0x00RRGGBB, ya a la medida de la pantalla), que el núcleo guarda en `FONDO.HPM` (al lado de `DOCK.INI`: `\HISPA` instalado, la raíz si no) y pinta el escritorio; EBX = 0, quitarla (vuelve el de siempre) | — | 0, o el error |
| 80 | **colocar la ventana** EBX (suya) con su esquina en (ECX, EDX) de la pantalla; con ECX = 0xFFFFFFFF, en el centro (encima de la barra de tareas). La usa HVPRUN (sección 10, «La oficina de Hispa-386») | — | 0 |
| 90-98 | **la red**: pedir al servicio de red (90) y lo del propio servicio (91 a 96, 98); cómo está (97). Las cuenta la sección 14 | `redes.cas` | |

| 240-248 | (BLUETOOTH) **el Bluetooth**: la 246, de cualquiera, pedir al servicio Bluetooth (`BT.BIN`; si no está y hay adaptador, se pone en marcha); las demás, solo `BT.BIN` por su sello: el transporte por USB, los teclados y ratones y su estado. Las cuenta la sección 14 tricies | — (en C: `bt/bt.h`) | |
| 190-199 | (SONIDO) **el sonido**: abrir un canal (190), darle muestras (191), el canal (192), el volumen y lo de todos (193), tocar un .WAV (194); y lo del servicio de sonido (195 a 199). Las cuenta la sección 14 decies | `abrir_canal`, `dar_muestras`, `orden_canal`, `tocar_wav`, `volumen_general`, `sonar` | |
| 180-182 | [WIN32] **los programas de Windows** (`WIN32.BIN`, sección 14 ter): poner y quitar páginas en cualquier sitio de la zona del programa (180), las teclas pulsadas ahora y desde la última vez (181: EBX el búfer, ECX lo que cabe —desde la 0.8.7—: 32 octetos, solo las pulsadas ahora; 64 o más, también las de desde la última vez; 0, los 64 de antes —WIN32 1.1, juegos 1.0 y Pluma 2.0 lo dan así, con un búfer de 64—; menos de 32, `NO_VALE`. Antes escribía siempre 64: un búfer de 32 en la pila se pisaba), y las ventanas: hacerlas sin marco o a pantalla completa, colocarlas, traerlas delante, dónde están, el ratón; (JUEGOS) llevar la flecha, lo movido de verdad y esconderla (182) | — | |
| 183-185 | (JUEGOS) **lo que pide un juego** (sección 14 quater ter): los hilos de un proceso de Windows, su TEB, el despachador de SEH, ceder y quitar las primeras 64 K (183); esperar mientras en una dirección haya un valor (184) y despertar a los que esperan (185). (El CD de sonido de los juegos es la 134, la del Reproductor, con la letra 0: el primer lector; la 186 queda libre) | `crear_hilo`, `acaba_hilos`, `a_su_despachador` | |

| 150-153 | **solo el servicio de ACPI** (`ACPI.BIN`): puertos, memoria física, configuración PCI, y dar la batería y esperar órdenes (sección 11, «Apagar de verdad y la batería») | — | |
| 154 | **la batería**: lo último que ha leído el servicio de ACPI (una `Energía`, `energia.cas`) a EBX | — | 1, o 0 si no hay servicio |
| 155 | (dispositivos) **la lista de los dispositivos** y qué los lleva: hasta ECX fichas `Dispositivo` (320 octetos, `dispositivos.cas`) a EBX. Solo lee | `lista_dispositivos` | cuántos hay (aunque no quepan) |
| 156 | (dispositivos; **solo los servicios**: `ACPI.BIN`, `RED.BIN`) apuntar la ficha de EBX (ECX = 0) u olvidar las suyas (ECX = 1) | — | 0 |
| 157 | (PROTEGE) **el modo administrador**: EBX = 0, pedirlo (lo pregunta el núcleo en la pantalla: sección 14 sexies); 1, dejarlo; 2, ¿se tiene? | `pedir_admin`, `dejar_admin`, `es_admin` | 1 o 0 (`DENEGADO` si no hay a quién preguntar) |
| 173 | (BLOC, REPRODUCTOR; la 0.8.7) **lo soltado desde Mi equipo** en una ventana suya (tras `EV_SOLTADO` = 14, que lleva el punto, visto desde dentro): la ruta, a EBX (caben ECX, con su 0). Una sola para todos: el Bloc de notas la abre en una pestaña, el Reproductor la pone en la lista. Se da una vez | `lo_soltado` | su largo; `NO_HAY` (nada para ella) o `NO_VALE` |
| 174 | (PANEL) **un ajuste del Panel de control**: EBX la clave, ECX el valor nuevo (0xFFFFFFFF: leerlo). Cambiarlo, el Panel de control o el modo administrador (sección 14 quattuordecies) | `ajuste`, `poner_ajuste` (`panelaj.cas`) | el que queda, o `DENEGADO` |
| 175 | (PANEL, NTP) **la hora exacta**: EBX = 0, el reloj del PC en segundos desde el 1/1/2000; EBX = 1, ponerlo a ECX (como la 67, y HORARED.BIN sin atrasarlo más de 2 horas) | `hora_exacta`, `poner_hora_exacta` | el reloj, o 0 / `DENEGADO` |
| 177 | (PUNTEROS) **el puntero del ratón**: EBX = 0, la forma sobre la ventana ECX (EDX); 1, la de una zona (EDX, una `Zona`); 2, leer los ajustes (a ECX); 3, cambiarlos (el Panel o el modo administrador); 4, pintar uno en un mapa del programa; 5, la forma de ahora (sección 14 septemvicies) | `puntero_de_ventana`, `zona_de_puntero`... (`ppuntero.cas`) | 0, `NO_VALE` o `DENEGADO` |
| 158 | (PROTEGE; **solo los servicios**) el sello de la tarea EBX (los de `permisos.cas`; con el bit 31, es un servicio) | `sello_de_tarea` | el sello, o `NO_VALE` |
| 159 | (I2CHID; **solo el servicio de ACPI**) un touchpad HID sobre I2C (PNP0C50): EBX, una `Ficha_i2c` (versión 1, 196 octetos; (TÁCTIL) versión 2, 224, con la I2C de modo ACPI: sus zonas, IRQ, `_UID`, reloj, `_SEM` y la patilla de la GpioInt; la `struct pe_i2chid` de `acpi/pentium/pentium.h`); 0, ya están todos (sección 14 duodetricies) | — | 0 |
| 160 | (SDHCI; **solo el servicio de ACPI**) una controladora SD/eMMC de «modo ACPI»: EBX, una `Ficha_sdhci` (108 octetos: la `struct pe_sdhci` de `acpi/pentium/pentium.h`); 0, ya están todas (se guardan `ARRANQUE.TXT` y `\SDHCI.TXT`) | — | 0 |
| 161 | (TÁCTIL 2; **solo los servicios**) **un aviso en grande**: EBX, un texto (página 437, «\n» parte las líneas, hasta 127 letras) en letras grandes en el centro de la pantalla, otra vez cada 2 s (la entrada 2 de la memoria del Acer: «Ya está aprendido: apague con el botón de encendido») | `Video.aviso_grande` | 0, o `NO_VALE` |
| 100 | (WIFI) **pedir al servicio Wi-Fi** (`WIFI.BIN`), como la 90 (sección 14 octies) | — | la primera palabra de la respuesta (`SIN_WIFI` si no hay servicio) |

Desde la 0.8.4 (PROTEGE), **lo que toca archivos del sistema pasa por
`permisos.cas`**: la 7 (abrir para escribir; y, para leer, los secretos), la
21 a la 24, la 133 y la 170 (poner atributos) dan `DENEGADO` (0xFFFFFFF0,
«acceso denegado») donde el programa no tiene permiso; la 64 y la 65 (los
sectores en crudo) son solo de INSTALAR o del modo administrador; la 150 a la
152 y la 156, solo de las tareas que el núcleo ha marcado como servicio
(sección 14 sexies).

(La 15 con `DATO_TERMINAL`, el 15, (REPRODUCTOR) dice si el programa va en un
terminal (la Consola, SSH); con `DATO_MIS_TICS`, el 16, los tics en que el
reloj lo ha pillado corriendo. Con `DATO_ALTO_LIBRE`, el 14, da lo alto de la pantalla sin la barra
de tareas ni el dock: así una ventana grande puede quedar encima del dock. La
12 y la 28 dan además, en lo que antes iba a cero, la fecha del último
acceso (`reservado`) y la fecha y la hora en que se hizo el archivo (`libre`:
abajo la fecha, arriba la hora). La 22 lleva también **carpetas** a otra
carpeta de la misma unidad: se pone bien su «..»; no dentro de sí misma.)

(La 11, con ECX = 1, no se queda esperando: da `SIGUE` si la tarea no ha acabado
—`acabada`—. La 15 da además el ancho y el alto de la pantalla gráfica y si el
escritorio está en marcha. Con un terminal, la 1, la 6 y la 16 van a él.)

- **Los errores** son números de `0xFFFFFFF0` para arriba (`es_error(r)`): no
  existe (`NO_HAY`), no hay disco, demasiados archivos abiertos, el manejador no
  vale o el disco falla, no es un programa, no hay memoria, no vale lo pedido; y
  los de escribir: no queda sitio (`DISCO_LLENO`), ya existe, está en uso, es de
  solo lectura, la carpeta no está vacía, el nombre no vale, es una carpeta, no
  es una carpeta. `texto_error(e)` lo dice en español.
- **Los nombres de archivo** que no empiezan por una barra se entienden **desde la
  carpeta de trabajo** de la tarea; `.` y `..` valen en cualquier sitio de la ruta
  (los resuelve el núcleo antes de ir al disco). `C:` delante se admite.
- **Un archivo abierto para escribir es de uno solo**: mientras tanto no se puede
  abrir otra vez (ni para leer), ni borrar, ni cambiar de nombre («está en uso»).
  Varios pueden leer el mismo a la vez. Si la tarea acaba (o la acaban) sin
  cerrarlo, el núcleo lo cierra por ella y lo escrito queda.
- **La redirección** (27) es del núcleo: lo que la tarea escribe con `escribir` va
  al archivo en vez de a la pantalla, con los **finales de línea del DOS** (un
  avance de línea suelto sale como retorno de carro y avance). La heredan los
  programas que lance; lo que dice el núcleo de ellos (una excepción, `^C`) sigue
  saliendo por la pantalla.
- **Lo que el programa da como dirección se comprueba** antes de tocarlo, página a
  página: tiene que ser suyo (y, para leer del disco en él, escribible). Un nombre
  de archivo se copia al núcleo mirando cada página por la que pasa. La memoria del
  núcleo, o lo que no tiene, ni se enseña ni se pisa.
- **Con las interrupciones abiertas**: mientras el núcleo atiende una llamada, el
  reloj sigue cambiando de tarea (leer del disco tarda). Lo de todos va con su
  cerrojo o tapándolas un momento (sección 5).
- **Los archivos abiertos son de la tarea que los abrió** (16 a la vez en todo el
  sistema): otra tarea no puede usar su manejador, y al acabar la tarea (o si el
  núcleo la acaba) se le cierran solos.
- **Lanzar y esperar**: `lanzar` da el número de la tarea nueva; `esperar` solo
  vale para las que ha lanzado uno mismo, y da su código de salida (255 si el
  núcleo tuvo que acabarla). Lo que no se espera lo recoge el núcleo.
- **La pila crece sola**: la pila del programa no va dentro de sus variables: el
  núcleo se la pone arriba del todo de su zona (acaba en `0xC0000000`), con una
  sola página; cuando la pila baja a una página que no tiene, el **fallo de página
  le pone una nueva** y el programa sigue sin enterarse (hasta 4 MB). Solo se
  atiende lo que cae de por donde va la pila (ESP) para arriba, o justo debajo
  (lo que una instrucción apila): una dirección cualquiera de esa zona sigue
  siendo un fallo. Si el programa le da al núcleo un arreglo local que aún no ha
  tocado (para leer del disco en él), el núcleo le pone esas páginas antes. Una
  pila que se desboca llega a su tope (la última página no se pone nunca) y el
  programa se acaba, no el núcleo.
- **La memoria que crece** (el `sbrk` de siempre): `más_memoria(n)` pone páginas
  nuevas, a cero, detrás de lo que tiene el programa, y `menos_memoria(n)` las
  devuelve (tocar luego ahí es un fallo de página, y se acaba el programa). Al
  acabar, todo vuelve a los marcos libres.

Lo que un programa no puede hacer (leer la memoria del núcleo: fallo de página de
protección; `cli` o tocar un puerto: protección general) acaba con él (código 255)
y el núcleo sigue.

Los registros de datos (DS, ES...) llevan siempre el selector de datos del usuario,
plano: el anillo 0 lo puede usar, y así pasar a una tarea del anillo 3 no obliga a
tocarlos. Solo la pila del núcleo usa el del anillo 0.

## 7. Los discos, las unidades y los archivos

**Los discos**, de tres clases, cada una con su controlador:

- **IDE** (`ata.cas`): el canal IDE primario (puertos `0x1F0`-`0x1F7` y `0x3F6`),
  sus dos discos, en **PIO** y con **LBA de 28 bits** (hasta 128 GB).
  `identificar()` manda IDENTIFY a cada uno: si contesta, guarda su modelo y
  cuántos sectores tiene (un lector de CD, ATAPI, se reconoce por su firma y se
  deja). `leer_sectores(disco, lba, n, destino)` manda la orden de leer (hasta 255
  sectores de una vez) y trae cada sector de palabra en palabra por el puerto de
  datos. No usa la interrupción del disco (se le dice que no la dé): mira el
  estado hasta que el dato está, con un tope de vueltas por si el disco no
  contesta. Es lo que llevan los PC de antes y los de después puestos en modo
  «IDE» (el HP Mini 5103).
- **SATA** (`ahci.cas`, desde la 0.6): una controladora **AHCI** (PCI clase 01,
  subclase 06, interfaz 01: la busca `pci.cas`). Sus registros están en la
  memoria (el registro base número 5), muy por encima de la RAM: se ponen a la
  vista del núcleo en la zona de los aparatos (sección 3). Se le pide a la BIOS
  que la suelte (si la norma lo prevé en esa controladora), se la pone en modo
  AHCI y **no se reinicia** (los discos ya giran: los arrancó la BIOS). A cada
  puerto con un disco (enlace hecho y firma de disco: un lector de CD se deja)
  se le da una página con su **lista de órdenes** (32 cabeceras; se usa una), el
  sitio de los **FIS** que contesta el disco y la **tabla de la orden** (el FIS
  de la orden y la lista de trozos de memoria, PRD); se para el puerto, se le
  dan sus tablas y se vuelve a poner en marcha. Órdenes: IDENTIFY, **READ DMA
  EXT** y **WRITE DMA EXT** (LBA de 48 bits; las de 28 si el disco es de los de
  antes) y FLUSH CACHE. Los datos van por **DMA**: el disco los deja (o los
  toma) él solo en una página del núcleo, ocho sectores por orden, y de ahí se
  copian adonde se piden. Sin interrupciones: se mira el puerto hasta que la
  orden sale de la lista (o el disco da un error: entonces se para y se
  arranca el puerto, para que valga la siguiente). Los sectores se cuentan en
  32 bits: hasta 2 TB. Es lo que llevan el Toshiba NB250 (8086:27C1) y casi
  todos los PC de 2008 en adelante.
  **Desde la 0.8**, el arranque de los puertos es como el de Linux y el de
  la norma (AHCI 1.3, 10.1.2), porque la 0.7 no veía el disco del Toshiba
  NB250 (ICH7-M, 8086:27C1). El modo AHCI (GHC.AE) lo primero; CAP2 y BOHC
  solo con AHCI 1.2 o más (el ICH7 es 1.1); si PI viene a 0, los puertos que
  dice CAP.NP; en el ICH6 y el ICH7, los puertos se encienden también en el
  registro PCS del PCI (0x92); cada puerto con corriente (POD), girando
  (SUD), con el enlace despierto y **sin el ahorro de energía del enlace**
  (ALPE y ASP a 0). Luego, por cada puerto con enlace: **parar** ST y FRE (y
  esperar CR y FR a 0), darle sus tablas (CLB, FB), **FRE = 1**, limpiar SERR
  e IS y **solo entonces mirar TFD**: TFD sale del FIS que manda el disco, y
  con FRE = 0 ese FIS se pierde. Si el disco sigue **ocupado** (BSY o DRQ) al
  medio segundo, un **COMRESET del puerto con FRE = 1** (SCTL.DET = 1, 20 ms,
  DET = 0, el enlace otra vez y hasta 3 s a que TFD quede sin BSY y llegue
  la firma), SERR limpio, **ST = 1** e IDENTIFY. Es lo que le pasaba al
  NB250 (el registro de Carlos del 20/11: enlace hecho, SSTS 123, firma de
  disco 101h, pero TFD en 80h para siempre e IDENTIFY sin acabar): el FIS del
  COMRESET de la BIOS se había perdido. Si así no sale ningún disco, la
  **segunda vuelta**: COMRESET de cada puerto y hasta 10 s a que el disco
  gire; antes, en las demás controladoras, se reinicia la controladora
  entera (GHC.HR), pero **en el ICH6 y el ICH7 no**: en el NB250 deja todos
  los puertos sin enlace. Un puerto en el que no se ve nada enchufado
  (SSTS.DET = 0) durante 0,15 s seguidos está vacío y no se le espera más
  (`espera_enlace`): sin eso, una controladora con puertos vacíos y sin
  discos (la ICH9 de QEMU `q35`) retrasaba el arranque casi 6 s. Lo que ve
  (la controladora, CAP, GHC, PI, VS y, por puerto, SSTS, CMD, TFD y la
  firma, y **SSTS, TFD, SERR, CMD y SIG tras FRE=1, tras el COMRESET y tras
  ST=1**) queda en `ARRANQUE.TXT` y lo enseña la orden `disco` de la consola
  del núcleo. En QEMU (que manda el FIS al poner FRE) esos caminos se prueban
  con `ahci=ocupado` (el disco, como si siguiera ocupado tras FRE = 1),
  `ahci=ich7` (la segunda vuelta sin GHC.HR), `ahci=reinicio`, `ahci=pi0` y
  `ahci=desalineada`; lo del NB250 de verdad, solo en el NB250.
- **USB** (`usbalm.cas`, desde la 0.6): las memorias USB (sección 11).

**Una sola tabla de discos** (`discos.cas`): quien lee o escribe sectores (la FAT,
las particiones) lo hace por `leer_sectores(d, lba, n, destino)`,
`escribir_sectores` y `asentar`, con el número del disco en esa tabla, y no sabe
si debajo hay un IDE, un SATA o una memoria USB. Cada controlador tiene su
cerrojo: las tareas usan cada uno de uno en uno.

**En los discos no se escribe si no se pide.** En un PC de verdad, el disco de
dentro es el del dueño, con sus cosas. Así que, de fábrica, **todos los discos
son de solo lectura**: los controladores no mandan ni una orden de escribir, y
crear, escribir, borrar, cambiar de nombre o hacer carpetas da «es de solo
lectura». El permiso se lleva **disco a disco** (`discos.cas`), y lo da el
cargador en la línea del núcleo:

| En la línea del cargador | Dónde se puede escribir |
|---|---|
| (nada) | en ningún disco |
| **`escritura=usb`** | solo en las **memorias USB** (los discos de dentro se ven, pero no se tocan): lo que lleva la memoria USB de prueba (sección 11) |
| **`escritura`** | en todos (`-append "ordenes escritura"`; `probar.sh` lo dice él solo cuando se le da una imagen de disco; con `SOLO_LECTURA=1`, no) |
| **`instalar`** | solo en los **discos de dentro** (en las memorias USB, ni un sector): para instalar el sistema (sección 12) |

Hay dos cerrojos, uno detrás de otro: `discos.cas` no pasa una escritura a un
disco sin permiso, y cada controlador se niega por su cuenta si no se le ha dicho
que puede. Con **`sindisco`** el núcleo ni mira los discos de dentro (ni IDE ni
SATA); con **`sinusb`**, ni toca el USB.

**Las unidades y sus letras** (`unidades.cas`), como en Hispa-DOS:

| Letra | Qué es |
|---|---|
| `C:`, `D:`... | los volúmenes FAT de los **discos de dentro** (IDE y SATA), por orden |
| `X:`, `W:`, `V:`... | los de las **memorias USB**, de la X: hacia abajo, como en Hispa-DOS: `X:` es la memoria de arranque (si hay varias, la que lleva `ORDENES.BIN`); las que se enchufan en marcha, la primera libre desde la `W:` (sección 11) |
| `M:` | la **unidad en memoria**: los archivos que ha traído el cargador (abajo) |

De cada disco se miran sus **particiones**: si el disco entero es un volumen FAT
(sin tabla), vale; si no, la tabla del **MBR** (las cuatro primarias, de las
clases 01, 04, 06, 0B, 0C, 0E y EF) o, si es un disco de los de ahora, la **GPT**
(su cabecera, en el sector 1, y sus entradas: se prueba cada partición, que la
FAT se reconoce por su primer sector). Cada volumen FAT que aparece **se monta**
(hasta 7 a la vez) y recibe su letra. Un disco sin ninguno se dice («sin FAT») y
Mi equipo lo enseña como disco que no se puede leer. No se miran todavía las
particiones lógicas (las de dentro de una extendida).

![Mi equipo, con el disco SATA de dentro (C:, de solo lectura) y la memoria USB (X:)](pentium/mi-equipo-unidades.png)

**La unidad del sistema** es de la que se cargan los programas cuando no se dice
otra (el intérprete, el Bloc de notas...): la que diga el cargador
(**`unidad=X`**) si está y lleva el sistema (`ORDENES.BIN` en su raíz, o en
`\HISPA` si es un sistema instalado en el disco: sección 12); si no,
la primera que lo lleve (`C:`, `D:`... y luego `X:`...); si no, `M:`. (Así, el
disco de dentro de un PC, que puede tener una partición FAT con otras cosas
—la de arranque EFI, por ejemplo—, no pasa por unidad del sistema.) Cada tarea tiene **su unidad y su carpeta de trabajo** (las hereda de quien
la lanza); una ruta puede llevar la letra delante (`X:\CARTAS\UNA.TXT`), y sin
ella es de la unidad de trabajo. (Al cambiar de unidad se va a su raíz: no se
guarda una carpeta de trabajo por unidad, como hace el DOS.)

**La FAT** (`fat.cas`). Leer:

- **FAT12, FAT16 y FAT32**, según el número de clusters (como manda la norma).
  Un volumen es un **disco entero** o **una partición** (los reparte
  `unidades.cas`, arriba), y puede haber **varios montados a la vez**: lo de
  cada uno (dónde empieza, su clase, sus FAT, sus clusters libres...) está en
  su ficha, y las funciones trabajan con uno, «el que está en uso»; al pasar
  de uno a otro, lo que quedara por escribir del primero va a su disco. Un
  cerrojo para todos: las tareas entran en la FAT de una en una.
- **Rutas** con `\` o `/`, con carpetas (`TEXTOS\PIRATA.TXT`), sin distinguir
  mayúsculas (la letra de la unidad la quita antes `usuario.cas`, que es quien
  sabe de unidades). Nombres de 8+3, y los largos (abajo).
- Un archivo o una carpeta abiertos son un **manejador**; de un archivo se leen
  octetos (siguiendo su cadena de clusters por la FAT; en FAT12, con las entradas
  de 12 bits a caballo entre dos sectores); de una carpeta, sus entradas una a una
  (nombre, atributos, tamaño, fecha y hora). La raíz de FAT12/16, que no va por
  clusters, se lee igual.
- En la memoria hay **un sector de datos y uno de la FAT**; cada lectura va al
  disco sector a sector. Es sencillo y lento: para cargar programas de unos K,
  sobra.
- Los **clusters libres**: en FAT12/16 se cuentan en la FAT; en FAT32, lo que diga
  su sector de información.

Al arrancar, el núcleo busca los discos (los de dentro y las memorias USB), monta
los volúmenes FAT que tengan y dice lo que hay, una línea por disco y otra con
las unidades:

```
usb: controladora EHCI 8086:24CD, 6 puertos
usb: aparato 0, 0627:0001, velocidad alta, en el puerto 1 (EHCI); teclado
usb: aparato 1, 0627:0001, velocidad alta, en el puerto 2 (EHCI); ratón
usb: aparato 2, 46F4:0001, velocidad alta, en el puerto 3 (EHCI); almacenamiento
usb: 1 teclado, 1 ratón, 1 memoria.
disco 0: QEMU HARDDISK, 40 MB, FAT32 (SATA).
disco 1: QEMU    QEMU HARDDISK, 16 MB, FAT16 (USB).
los discos de dentro son de solo lectura (para escribir en ellos: «escritura» en la línea del cargador).
unidades: C: (disco 0, SATA, FAT32) X: (disco 1, USB, FAT16); la del sistema, X:
```

(Eso es QEMU con un disco SATA, un EHCI con teclado, ratón y memoria, y
`escritura=usb unidad=X` en la línea del núcleo. Un disco sin ninguna partición
FAT sale como «sin FAT». Con **`registro`** en la línea del cargador, esas
líneas quedan además en **`ARRANQUE.TXT`**, en la unidad del sistema, si es la
memoria de arranque y se puede escribir en ella: en un PC de verdad con el
escritorio en marcha la pantalla de texto no se ve. Al medio minuto se le añade
una línea con cómo van el teclado y el ratón USB: cuántos informes han llegado,
cuántos fallos han dado sus tuberías y el último informe de un ratón, octeto a
octeto. Lo mismo dice la orden `usb` de la consola del núcleo.)

**La unidad en memoria (M:).** Si el cargador ha traído archivos como **módulos
de multiboot** (un PC arrancado de una memoria USB con GRUB: sección 11), esos
módulos hacen de **unidad M:, en memoria y de solo lectura**: `DIR` los enseña,
`TYPE` los lee, los programas se lanzan por su nombre y un programa los abre y
los lee como archivos. No tiene carpetas, y no se puede crear ni borrar nada en
ella (`usuario.cas`). Es la **unidad del sistema** cuando no hay otra: un PC sin
disco FAT cuyo USB no se deja (o arrancado con `sinusb sindisco`), que así tiene
al menos el intérprete, el Bloc de notas y la Consola.

**Escribir** (desde el 19/11):

- **El controlador** (`escribir_sectores`): en el IDE, la orden de escribir
  (hasta 255 sectores de una vez), cada sector de palabra en palabra al puerto
  de datos, esperando a que el disco lo pida y, al final, a que lo haya tomado;
  en el SATA, WRITE DMA EXT; en una memoria USB, WRITE(10). `asentar` manda
  FLUSH CACHE (que el disco pase a la superficie lo que tenga guardado).
- **Los archivos**: un archivo se abre para leer, para leer y escribir, para
  crearlo (si ya estaba, queda vacío) o para añadir al final. Al escribir más allá
  de su final **crece**: se le dan clusters libres (se buscan en la FAT desde donde
  se dio el último) y se enlazan a su cadena. La posición se puede **mover** a
  cualquier sitio, también más allá del final: al escribir ahí, lo de en medio
  queda **a cero**. **Cortar** deja el archivo con el tamaño de su posición y
  suelta los clusters que sobran. **Borrar** suelta toda su cadena y tacha su
  entrada (y los trozos de su nombre largo).
- **Las carpetas**: una entrada nueva va al primer hueco de su carpeta (una
  tachada, o el final); si no queda sitio, la carpeta **crece** un cluster (a cero).
  La raíz de FAT12/16, que es fija, no crece: se llena. Una **carpeta nueva** lleva
  su cluster a cero con sus entradas `.` y `..`. Solo se borra una carpeta
  **vacía**, que no esté abierta ni sea la de trabajo de nadie. **Cambiar el
  nombre** es cambiarlo en su entrada; un archivo, además, puede pasar a otra
  carpeta (una carpeta no: habría que cambiar su `..`).
- **Las dos copias de la FAT** se escriben siempre (todas las que diga el
  volumen; una FAT32 que solo lleva una al día, esa). En **FAT32**, el **sector de
  información** lleva la cuenta de clusters libres y por dónde buscar el
  siguiente: se pone al día al cerrar un archivo, al borrar y al tocar carpetas.
  (En FAT12, las entradas de 12 bits a caballo entre dos sectores se escriben
  igual que se leen.)
- **La fecha y la hora** de lo que se crea o se escribe son las del reloj del PC
  (`fecha.cas`); al escribir se marca además el atributo «por archivar».
- **Nombres**: al crear, **8+3** (en mayúsculas, sin las letras que la FAT no
  admite; la ñ y la ç valen; `CON`, `PRN`, `AUX`, `NUL`, `COM1`... no, que son
  de los dispositivos del DOS). No se crean nombres largos.
- **Cuándo llega al disco**: los datos, en el momento (cada sector se escribe
  según se llena; no hay nada esperando en la memoria más que el sector de la FAT
  que se está tocando, que se escribe al acabar cada llamada). La **entrada del
  archivo** (su tamaño y su primer cluster) se pone al día **al cerrarlo** (o al
  cortarlo), como en el DOS: si se apaga con un archivo a medio escribir, quedan
  clusters sueltos que `fsck` recoge, pero nada cruzado.

**exFAT y NTFS** (desde la rama pentium-ntfs-exfat, «(NTFS-EXFAT)»): si un
volumen no es FAT, `fat.cas` mira si es exFAT (`exfat.cas`, de leer y escribir)
o NTFS (`ntfs.cas`, de solo lectura) y lo monta igual, con su letra; en el MBR,
la clase 07. Lo cuenta la sección 14 quinquetricies.

**Los nombres largos (VFAT)**, al leer: los trozos de nombre largo que van delante
de una entrada se juntan (comprobando su número y la suma del nombre corto) y se
pasan de Unicode a la página 437 (lo que no está en ella sale como `_`). `DIR` los
enseña a la derecha, y un archivo o una carpeta se puede **abrir por su nombre
largo** (sin distinguir mayúsculas) igual que por el corto. Al borrar o cambiar de
nombre, los trozos se tachan con la entrada (que no queden sueltos).

### La pantalla táctil, el acelerómetro y la batería del Acer One 10 (TÁCTIL y TÁCTIL 2, 28/11)

Las I2C del **Acer One 10 S1002** (Bay Trail) van en «modo ACPI» (80860F41,
I2C1 a I2C5, sin PCI): las aprende `acpi/pentium/lpss.c` en un arranque con
ACPI y las deja en **`\I2C.TXT`**, que lee `i2cacpi.cas` en los arranques
sin ACPI (el Acer se congela con ACPI.BIN). **Lo que dijo el Acer de
verdad** el 28/11 (sus tablas, desensambladas con iasl):

- **La pantalla**, `\_SB.I2C4.TCS7` (FocalTech **FTSC9999**, `_CID` PNP0C50;
  la que lleva porque `C4TP` = 7): 38h a 400 kHz, una **`Interrupt` 68**
  directa al IOAPIC (no una GpioInt) y un GpioIo: la **patilla 26 de GPO1**
  (NCORE, `FED0D098h`), su reinicio. Su **`_PS0`**: la patilla a 0, 35 ms, a
  1, 120 ms; nada más (ninguna otra patilla de energía). Su **`_DSM`** de HID
  sobre I2C (3CDFF6F7-..., revisión 1, función 1) **devuelve `Zero`**, un
  entero: **el descriptor HID está en el registro 0000h** (Linux,
  `i2c_hid_acpi_get_descriptor`, y Windows leen ahí). El fallo del primer
  intento: el núcleo tomaba el 0 como «no lo dice» y probaba 0001h y 0020h,
  que dan 30 ceros. Ahora el 0000h vale (y lpss.c escribe FFFFFFFF cuando
  el `_DSM` no dice nada); si todo lo leído son ceros, otra vuelta medio
  segundo después y a 100 kHz; y tras soltar el reinicio, 300 ms antes de
  hablarle (el `_PS0` solo espera 120; edt-ft5x06 de Linux, 300). Como Linux
  (`i2c_hid_core`): el descriptor primero, luego SET_POWER, 1 ms y RESET. El
  reloj: la I2C4 va a 100 MHz (800h = 0, como `byt_i2c_setup`), sin SSCN ni
  FMCN: a 400 kHz, HCNT 82 y LCNT 159 (tHIGH 0,6 µs + 0,3; tLOW 1,3 + 0,3),
  lo de `i2c_dw_scl_hcnt/lcnt`. El núcleo no lleva IOAPIC: la pantalla se
  lee cada 10 ms.
- **El acelerómetro**, `\_SB.I2C3.SPBF` (**SMO8500**, el Kionix KXCJ9 del
  kxcjk-1013 de Linux; `C3GS` = 2): 0Fh a 400 kHz. Por eso `\I2C.TXT` lleva
  ahora **todas las I2C con `_STA`** (menos las de `_SEM` 1) y solo los
  aparatos que están (el Acer declara unos 40, casi todos con `_STA` 0). Con
  él, el escritorio **gira la pantalla** (`vigila_giro`, cada segundo: la
  misma postura dos veces seguidas; plana no cambia nada): `Video.gira`
  dibuja en un lienzo aparte, con el ancho y el alto cambiados, y `volcar()`
  lo pasa girado; la pantalla táctil sigue el giro. **«Bloquear el giro de
  la pantalla»** en el menú del tapiz (y «Girar la pantalla sola» para
  quitarlo); «singiro» en la línea del cargador, bloqueado desde el
  principio; «giroinverso», 90 por 270 (si el chip va montado al revés).
- **Las I2C sin PCI se encienden** por sus `_PS0`, que escriben en la
  **memoria** (no en patillas): el PSAT (D0) de su configuración PCI, que no
  está en su `_CRS` (la región KEYS), y en la I2C1 los MPC3/MPC4 de
  `FED030B8h`. lpss.c atiende la memoria de las I2C (un manejador de
  SystemMemory en cada una) y apunta lo que escriben sus `_PS0` como
  «mem=DIRECCIÓN VALOR BITS», que el núcleo repite.
- **La batería**: el MAX17047 tiene `_STA` 0 (no lo lleva); el PMIC
  INT33FD (Crystal Cove) está en la I2C5 (5Eh, 1 MHz; su `_SEM` da 0); la
  batería `\_SB.I2C1.BATC` lee por GenericSerialBus el medidor **FGCP: 55h
  de la I2C1** (un TI bq27xxx, órdenes de dos octetos: 04h el voltaje, 0Ch lo
  que queda, 0Eh la carga llena, 10h la corriente, 1Ch el %) y el cargador
  DVBQ (bq24296, 6Bh). Con ACPI la atiende lpss.c; y lpss.c lee `_BIX` y
  `_BST` comparando lo que dan con lo que contesta el medidor, para dejar en
  `\I2C.TXT` qué orden es qué («bateria=»): sin ACPI, `i2cacpi.cas` lo lee
  cada 30 s y lo da a la pila de la bandeja (`Energia.pon_pila_i2c`).
- **La entrada 2 de la memoria** (con ACPI) deja al Acer sin USB: en cuanto
  guarda `\I2C.TXT` y `\EQUIPO`, dice en grande «**Ya está aprendido: apague
  con el botón de encendido**» (la llamada 161).

Las pruebas (parte 61, `castel/pruebas_tactil.sh`): **`tests/acpi/acer-real.asl`**,
una SSDT sacada de la DSDT de verdad (la GPO1, las I2C1 a I2C5 con sus
`_PS0`, la TCS7 con su `_DSM` y su `_PS0` tal cual, el SMO8500, el PMIC y la
BATC con sus regiones GenericSerialBus; la DSDT no va en el repositorio ni la
MSDM se guarda nunca), con acpi_sim (lo de `\I2C.TXT`, con un bq27xxx de
mentira en 55h) y con QEMU (con ACPI y «fichaequipo»: `\I2C.TXT`, `\EQUIPO` y
el aviso en grande; sin ACPI con **«tactilsim=acer»**: la pantalla de mentira
no contesta hasta 200 ms después de soltar su reinicio y solo tiene el
descriptor en 0000h; un KXCJ9 de mentira en la I2C3 que se gira y la
pantalla que gira 270 grados; un toque en el Inicio girado; y la pila sin
ACPI).

### Las tarjetas SD y el eMMC (SDHCI, 23/11; marcado «(SDHCI)»)

Para las **tabletas Bay Trail** de Carlos (el **Acer One 10 S1002** y el
**Medion S2217**, Atom Z3735F con UEFI de 32 bits): no tienen controladora
SATA («ahci: en el PCI no hay controladoras de discos (clase 01)»); su disco
es un **eMMC** y llevan una ranura **microSD**, las dos en controladoras
**SDHCI** de Intel (clase 08 05): 8086:**0F14** (el eMMC 4.5), **0F50** (el
eMMC 4.5.1: el del Medion, en 00:17.0), **0F16** (la SD: el Medion, en
00:12.0) y 0F15 (la SDIO del Wi-Fi, que no se toca). Según la norma pública
«SD Host Controller Simplified Specification 3.00», la «Physical Layer
Simplified Specification» y JEDEC JESD84 (eMMC).

**`sdhci.cas`** (el controlador):

- **Dónde está la controladora**, de tres maneras: en el **PCI** (clase 08 05;
  cada función, con las ranuras que dice su registro 40h; puesta en D0 si
  estaba apagada, y atendiendo en la memoria con DMA); **dada a mano** en la
  línea del cargador (**`sdhci=XXXXXXXX`**, en hexadecimal, varias con
  comas); y en **«modo ACPI»** (abajo).
- **La controladora**: reinicio entero (Software Reset), los avisos
  apuntados pero sin interrupción (se mira el estado), la **tensión** más alta
  que diga (3,3, 3,0 o 1,8 V) y el **reloj**: el divisor de **10 bits** de la
  norma 3.00 (o las potencias de 2 de la 1.00 y la 2.00), a 400 kHz para
  empezar.
- **¿Hay tarjeta?** En los Bay Trail la ranura SD la detecta una patilla
  aparte (GPIO) y la controladora puede decir que no hay nada: se le dice que
  sí («Card Detect Test Level») y se prueba igual. Sin tarjeta, no contesta
  y se dice en un momento (2,7 s el arranque entero en QEMU).
- **SD**: CMD0, CMD8 (2.00 o más), ACMD41 con HCS (SDHC y SDXC, direcciones
  por bloques), CMD2 (el CID: el nombre de la tarjeta), CMD3 (su RCA), CMD9 (el
  CSD: lo que mide; las CSD 1.0 y 2.0), CMD7, el SCR (ACMD51), **ancho de 4
  bits** (ACMD6) y **alta velocidad** (CMD6, 50 MHz) si la tarjeta y la
  controladora la saben. Se dice si es SDSC, SDHC o **SDXC** (más de 32 GB:
  la microSD de 256 GB del Acer).
- **eMMC**: CMD1 con el **modo por sectores**, CMD2, CMD3 (RCA 1), CMD9,
  CMD7 y el **EXT_CSD** (CMD8): lo que mide de verdad (SEC_COUNT), y si se ve
  una partición de arranque, se pasa a la **«user area»** (PARTITION_CONFIG:
  las de arranque no se usan); **alta velocidad** (52 MHz, HS_TIMING) y
  **ancho de 8 bits** (o 4), **comprobado** leyendo otra vez el EXT_CSD y
  comparándolo con el leído a 1 bit (como Linux): si no sale igual, con menos.
  Las orden SWITCH (CMD6) se miran con CMD13 (SWITCH_ERROR).
- **Leer y escribir**: CMD17/18 y CMD24/25 (con el CMD12 que manda la
  controladora sola), hasta 64 sectores por orden, por **ADMA2 de 32 bits**
  (una lista de trozos de 4 K) o, si la controladora no lo sabe (o con
  `sdhcipio`), por **PIO** (el puerto de datos). Si el ADMA2 da error (en
  modo ACPI, quizá sin permiso de mandar en el bus), se sigue por PIO solo.
  Tras un error a mitad de unos datos, CMD12 (que la tarjeta vuelva a
  «transferencia») y otra vez, hasta dos.
- **Bay Trail**: como Linux (`byt_ocp_setting`), se quita el «OCP timeout»
  del puerto SCC del IOSF (por el MCR/MDR del puente 00:00.0, si es el
  8086:0F00), que corta las órdenes largas del eMMC (`sdhcisinocp`: no).
- **En la tabla de discos** (`discos.cas`) son dos clases nuevas, **`DE_SD`**
  («SD») y **`DE_EMMC`** («eMMC»), de las de dentro (como IDE y SATA): sus
  letras, `C:`, `D:`...; de fábrica de solo lectura, y con `escritura` (o
  `instalar`) se escribe. Sus particiones, como las de cualquier disco: el
  MBR o la **GPT** (la de un eMMC con Windows: se monta su FAT32, la
  partición EFI; las NTFS no).

Lo que dice al arrancar (y queda en `ARRANQUE.TXT`; la orden `sdhci` de la
consola del núcleo lo repite):

```
sdhci: en el PCI, 00:03.0: 1B36:0007, clase 080501
sdhci: controladora en FEBF1000 (PCI), versión 2.00, CAP 057834B4 00000000, reloj de 52 MHz, ADMA2; estado 01FF0000
sdhci: SCR 02 25 00 00 (la norma SD 2)
sdhci: tarjeta SD QEMU! (SDSC), 64 MB; ancho 4 bits; 26 MHz; ADMA2
disco 0: tarjeta SD QEMU! (SDSC), 64 MB, FAT32 (SD).
```

(En un eMMC: «sdhci: EXT_CSD: revisión ..., CARD_TYPE ..., PARTITION_CONFIG
..., SEC_COUNT ...» y «sdhci: eMMC NOMBRE, 29824 MB; ancho 8 bits; 52 MHz;
ADMA2».) En la línea del cargador: `sinsdhci` (no se mira), `sdhcipio`,
`sdhcilento` (sin alta velocidad), `sdhci1bit`, `sdhcisinpci` (solo las de
ACPI o las dadas a mano: así se prueba el modo ACPI en QEMU) y `sdhciolvida`
(sin lo aprendido).

**El «modo ACPI».** En muchos Bay Trail el firmware esconde las
controladoras del PCI y solo las dice ACPI: los dispositivos **80860F14**
(por su _UID: 1 el eMMC, 2 la SDIO, 3 la SD), **80860F16** (la SD),
**INT33BB** (2 la SDIO, 3 la SD), 80865ACC/80865ACA (Cherry Trail) y
**PNP0D40**, con un _CRS que da la dirección de sus registros (Memory32Fixed)
y su IRQ. Eso solo lo sabe leer **ACPI.BIN** (`acpi/pentium/sdhci.c`, como
Linux en `sdhci-acpi.c`): los busca, ejecuta su `_PS0` (encendida) y se los
da al núcleo con la **llamada 160**, una ficha cada uno y una vacía al final
(`ACPI.TXT`: «ACPI: SDHCI: \_SB_.SDHA 80860F14 _UID 1 (eMMC), _STA Fh: memoria
en ...h (4096 octetos), IRQ 45, _PS0 hecho»). El núcleo (`sdacpi.cas`)
arranca cada una (la SDIO, no), sus tarjetas pasan a ser discos nuevos, con
su letra (Mi equipo se pone al día solo), y guarda otra vez `ARRANQUE.TXT`
con ello. Con `instalar`, sin servicio de ACPI, no se verían; y el Acer One
10 se congela al poco con ACPI.BIN. Por eso **se aprende** (Carlos, 13/11:
lo que el sistema ve, lo guarda y lo usa solo): lo que dice ACPI queda en
**`\SDHCI.TXT`** de la unidad del sistema (la memoria USB), con el equipo (el
puente 00:00.0 y su subsistema), y en el arranque siguiente, **en ese mismo
equipo**, el núcleo usa esas direcciones desde el principio, con ACPI.BIN o
sin él (`sinacpi`, `instalar`). En otro equipo no se usa («es de otro
equipo»): no se tocan direcciones que allí serán otra cosa.

**Sin entradas raras (BAY-TRAIL, 30/11).** La memoria publicada de la 0.8.16
no veía el eMMC del Acer al instalar: lo aprendido solo lo dejaban las
entradas «CON ACPI» de las memorias de prueba. Ahora el núcleo, en una
**tableta Bay Trail/Cherry Trail con LPSS en modo ACPI** (el puente 8086:0F00
o 8086:2280 y ninguna SD/eMMC en el PCI: el Medion, con las suyas en el PCI,
no lo es), decide solo (`Sdacpi.decide`, con las unidades ya montadas):

- **sin lo aprendido de este equipo** (`\SDHCI.TXT`, `\I2C.TXT` o `\UART.TXT` con
  su `equipo=`): ACPI.BIN arranca **solo para aprender** (`acpiaprende`):
  primero las SD/eMMC (la llamada 160: el eMMC y la SD salen ya, y
  `\SDHCI.TXT` queda guardado aunque el equipo se pare luego), luego las I2C
  y la HSUART (a sus `.TXT`, sin darle al núcleo los HID por la 159), y
  **acaba** (`LL_PARA`); el núcleo lo espera (hasta 60 s), añade «sinacpi» a
  su copia de la línea del cargador (`Multiboot.añade_a_la_línea`: todo lo
  que la mira va a una, INSTALAR incluido) y pone en marcha la pantalla
  táctil, el acelerómetro, la batería y el Bluetooth de lo aprendido;
- **con lo aprendido**: «sinacpi» desde el principio, sin ACPI.BIN;
- «conacpi» en la línea: el servicio de ACPI de siempre; «tabletasim»: las
  pruebas, en QEMU (parte 53).

Instalando («instalar unidad=M»), lo aprendido se lee de la memoria de
arranque X: (`Unidades.de_lo_aprendido`), y si no hay nada se aprende en
ese mismo arranque; a INSTALAR le llegan «sinacpi» y «sdhci=...», y
`\I2C.TXT` y `\UART.TXT` van a lo instalado con `\SDHCI.TXT` y `\SDIO.TXT`.
Desde el escritorio de la memoria (o del CD), el icono **«Instalar
Hispa-Pentium»** (tapiz y menú Inicio; `accesos.cas`, si está
`\INSTALAR.ICP`) abre la Consola con INSTALAR (`CONSOLA.BIN INSTALAR` →
`ORDENES /K`), que pregunta y deja `instalar=1` en `X:\INSTALAR.ENV`; el
`grub.cfg` de la memoria lo lee, lo vuelve a 0 y arranca la entrada
`--id instalar`. Desde el CD, o con una memoria de antes, dice exactamente
qué hacer. Y `ARRANQUE.TXT` acaba (a los 40 s) con **el resumen**: lo
encontrado y, en una tableta, lo que FALTA (el eMMC, la pantalla táctil, el
acelerómetro, la batería, el Bluetooth, el Wi-Fi).

**INSTALAR** ofrece las tarjetas SD y el eMMC como cualquier disco de dentro,
con lo que son debajo de su nombre: «(tarjeta SD: se puede instalar aquí sin
tocar el eMMC)» y, en amarillo, «(eMMC: el disco de dentro de la tableta;
suele llevar Windows)». Si hay una SD, **es la elegida de entrada**. Elegir el
eMMC pide antes una **confirmación aparte** (en rojo: «ha elegido el eMMC,
donde suele estar Windows... para no tocar Windows, vuelva con ESC y elija la
tarjeta SD»; una S), y borrarlo, además, las dos de siempre (la S y la
palabra BORRAR), con el aviso de que Windows deja de arrancar.

**Probado** (parte 53, `SOLO=sdhci`, `pruebas_sdhci.sh`; la `sdhci-pci` de
QEMU con su `sd-card`): leer y escribir por ADMA2 (el intérprete crea, copia y
borra; fsck.fat y mtools lo ven bien), una SDHC de 4 GB con GPT por PIO y con
la norma 3.00, la ranura vacía, sin permiso (la imagen, idéntica), el modo
ACPI con una SSDT de prueba (`tests/acpi/hazsdhci.py`: una 80860F16 con su
_CRS hecho en un método, como las de verdad, y una SDIO INT33BB que no se
toca), la dada a mano, la aprendida (y no en otro equipo) e INSTALAR en la
tarjeta SD con un disco SATA al lado (que no se toca).

**Lo que no se ha podido probar aquí**: el **eMMC** (`-device emmc` es de
QEMU 9.2; en el VPS está la 8.2), las controladoras de **Intel** (Bay Trail:
la patilla de la tarjeta, la tensión de 1,8 V del eMMC, el OCP) y el **modo
ACPI de verdad** (con las DSDT de Intel, que rellenan el _CRS de la GNVS):
eso, en el Acer y en el Medion (memoria de prueba en
`Pruebas/Pendientes/Acer-One-10/eMMC-y-SD/`).

**El arranque por UEFI de lo instalado.** Las tabletas Bay Trail no tienen
BIOS (ni CSM): lo instalado en la tarjeta SD tiene que arrancar por UEFI.
Desde aquí, **INSTALAR pone también el arranque por UEFI** (sección 12, «El
arranque por UEFI del disco instalado»).

**Lo que falta:** la tarjeta que se saca y se mete en marcha (se mira al
arrancar), UHS-I (1,8 V: 104 MHz) y HS200 en el eMMC, las interrupciones
(se mira el estado), y saber si el firmware del Acer arranca de la microSD
(muchos Bay Trail sí; si no, se arranca de la memoria USB y el sistema
está en la SD).

### Los CD y los DVD, y las imágenes de disco (21/11)

Carlos, con la 0.8.1 en VirtualBox: «Hispa-Pentium no reconoce los DVD». Hasta
aquí el CD de instalación lo cargaba GRUB entero en la memoria (la unidad M:) y
el núcleo no sabía leer un lector. Ahora lee **CD y DVD de datos**, por las tres
vías, y **monta imágenes de disco** como si fueran un CD más.

**Los lectores** (todos hablan las órdenes SCSI de los lectores, MMC, que arma
`cdrom.cas`):

- **IDE** (`atapi.cas`): los **dos canales** (el primario, `0x1F0`/`0x3F6`, y el
  secundario, `0x170`/`0x376`), maestro y esclavo: donde no hay un disco duro se
  pregunta con **IDENTIFY PACKET DEVICE** (A1h), y si es ATAPI de la clase 5
  (CD/DVD), se apunta con su modelo. Cada orden es **PACKET** (A0h) y, detrás,
  el paquete de 12 octetos por el puerto de datos; los datos vienen por **PIO**
  en tandas (el lector dice en LBA_MEDIO/ALTO cuántos octetos trae cada vez; lo
  que no se quiere se tira). En el canal primario se usa el cerrojo de
  `ata.cas` (`toma_canal`/`suelta_canal`). Es donde pone **VirtualBox** su lector
  (el secundario maestro), y muchos PC de los 2000.
- **SATA** (`ahcicd.cas`): los puertos con la firma **EB140101**. `ahci.cas` solo
  los apunta (y los para, que no usen las tablas de los discos: una línea en
  `mira_puerto` y tres funciones al final, para que la fusión con la rama del
  SATA sea fácil); `ahcicd.cas` les da sus tablas y ocho páginas para los datos
  (16 sectores de 2048 por orden, un PRD por página) y manda **PACKET con el bit
  «A»** en la cabecera de la orden y el paquete en **ACMD** (0x40 de la tabla),
  con los datos por **DMA**. Si falla, el registro de error (en TFD) dice la
  clave, y el puerto se para y se vuelve a arrancar.
- **USB** (`usbalm.cas`): un aparato de almacenamiento cuyo INQUIRY dice
  **clase 5** es un lector (sin disco puede no estar listo ni decir cuánto mide:
  no se le pregunta al enchufarlo); se aceptan también las subclases 02 (ATAPI)
  y 05 (SFF-8070i) de los lectores USB de antes. Las órdenes van en el mismo
  envoltorio (CBW) que las de las memorias, con su largo de verdad (6, 10 o 12),
  dos sectores por orden. Enchufar y desenchufar en marcha va por
  `usbcal.cas`, como las memorias («Lector de CD conectado: F:»).

**Las órdenes** (`cdrom.cas`): TEST UNIT READY (¿hay disco y está listo?),
REQUEST SENSE (por qué no: 02/3A «no hay disco», 02/04 «se está poniendo a
girar», **06/28 «se ha cambiado el disco»**), READ CAPACITY, **READ TOC** (si la
primera pista es de sonido, es un **CD de música**: se dice, y no se cuelga
nada; escucharlo, otro día), READ(10) (de 16 en 16 sectores por IDE y SATA, de
2 en 2 por USB; con tres intentos, salvo si el disco ya no está) y, para
**expulsar**, PREVENT ALLOW MEDIUM REMOVAL y START STOP UNIT (LoEj).

**La capa de discos**: un lector es un disco más, de la clase **DE_CD**, con
sectores de **2048** (el campo nuevo `bloque` de cada disco) y tantos como el
disco que tenga (0 sin disco). No se escribe en él nunca (ni con «escritura»),
INSTALAR no lo ve (la llamada 63 lo salta) y la 64 no lee de él.

**ISO 9660** (`iso.cas`), de solo lectura, como un volumen más de `fat.cas`
(que sigue llevando todos los archivos abiertos: un volumen ISO lleva «iso» en
su ficha y, para él, `fat.cas` pide a `iso.cas` lo suyo; los cambios en
`fat.cas` van marcados con «(CD)»). Se miran los descriptores desde el sector
16: el primario (su nombre, lo que mide, la raíz) y, si lo hay, el
suplementario de **Joliet** (escapes `%/@`, `%/C`, `%/E`): con él, los nombres
largos (UCS-2, a la página 437) y el nombre del volumen. Sin Joliet, **Rock
Ridge** si lo hay (el «SP» del «.» de la raíz; los nombres de las entradas
**NM**, de UTF-8 a la 437); si no, los nombres de siempre (sin el `;1` ni el
punto del final). Cada entrada lleva además un **nombre corto** hecho del largo
como Windows (`documento-de-prueba-largo.txt` es `DOCUME~1.TXT`), y se abre por
los dos. Las fechas pasan a las de la FAT; todo sale con el atributo de solo
lectura. Se lee de sector en sector (con uno guardado) y, los sectores enteros,
derechos a donde se piden, de 32 en 32.

**Las letras** (`unidades.cas`): cada lector tiene **la primera letra libre tras
los discos de dentro** (D: si hay un disco duro, aunque no tenga FAT; la C: si
no hay ninguno), como en Hispa-DOS, y **se le queda aunque no tenga disco**. Un
CD nunca es la unidad del sistema (el CD de instalar sigue siendo M:, en la
memoria; su lector, además, es D:).

**Meter y sacar el disco** (`cdcal.cas`): una tarea del núcleo, `cd-cambios`, le
pregunta a cada lector **cada dos segundos** qué tiene. Si llega un disco de
datos, se monta con la letra del lector; si se va, o se cambia por otro (el
«06/28»), su unidad deja de estar (los archivos abiertos en ella dan error y los
programas que trabajaban en ella pasan a la unidad del sistema) y, si es otro,
se monta el nuevo. Se avisa en la **bandeja** («CD insertado: D:», «DVD
insertado: D:», «CD retirado: D:», «CD de música en D:», «El disco de D: no se
puede leer»): los avisos llegan con los del USB (los saca `usbcal.cas`), con un
disco dibujado y «CD y DVD» de título; y a las ventanas les llega EV_UNIDADES.
**Expulsar** (la llamada 132, la orden `EXPULSAR D:` o el menú de la unidad en
Mi equipo): la unidad deja de estar y se abre la bandeja.

**Las imágenes de disco**: `MONTAR X:\DISCOS\ALGO.ISO` (o dos clics en el
archivo en Mi equipo, o «Montar» en su menú) la monta como una unidad más, con
la **primera letra libre**, y Mi equipo entra en ella. Valen las **.ISO**
(sectores de 2048), las **.BIN en crudo** (de 2352: MODE1, los datos desde el
16, o MODE2, desde el 24) y su hoja **.CUE** (se lee el `FILE "..." BINARY`), y
las **.IMG** (.IMA, .VFD) de disquete o de disco duro, con FAT. Cómo: se apunta
dónde está el archivo **en su disco** (`fat.cas`, `trozos_archivo`: la cadena de
clusters, hecha trozos seguidos; en un CD, un trozo) y la imagen es un disco
más, de la clase **DE_IMAGEN** (`discos.cas`), que lee de esos sectores por
debajo de la FAT (sin abrir el archivo: la FAT no se llama a sí misma). Vale con
la imagen en cualquier unidad (C:, una memoria USB, un CD, otra imagen); un
archivo en más de 96 trozos no se monta (se dice). **Si se va el disco donde
está el archivo** (se desenchufa la memoria, se saca el CD, se quita con
seguridad), la imagen **se desmonta sola** («Imagen desmontada: F: (su disco se
ha ido)»). `DESMONTAR F:` (o «Expulsar») la quita; `MONTAR` sin nada dice los
lectores (con lo que tienen) y las imágenes montadas.

**Mi equipo**: los lectores salen con su letra aunque no tengan disco (detrás de
las unidades), con un **disco dibujado**: «Unidad D:  PRUEBA_CD», «lector de CD o
DVD: QEMU DVD-ROM», «670 K, ISO 9660 (de solo lectura)», o «sin disco», «un CD
de música», «el disco no se puede leer». Una imagen sale como **«CD virtual: la
imagen C:\DISCOS\PRUEBA.ISO»** (o «disco virtual», una .IMG), con el disco
dentro de un **marco de puntos** (se distingue por la forma y por el texto, no
solo por el color). El menú de una unidad de CD o de una imagen: «Abrir|Expulsar».

Las llamadas nuevas: **132** (expulsar la unidad de la letra EBX: el lector abre
la bandeja; la imagen se desmonta) y **133** (montar la imagen del archivo EBX:
da su letra, o 1 no está, 2 no es una imagen que se pueda leer, 3 demasiados
trozos, 4 no caben más, 5 está en M:). En `Info_unidad` (la 43): `medio` 4 es un
lector de CD (MEDIO_CD) y 5 una imagen (MEDIO_IMAGEN); `clase` 9 es ISO 9660;
`quitable` 2, que se puede expulsar; y `relleno[0]`, lo que tiene el lector (0
nada, 1 datos, 2 música, 3 no se lee).

**Lo que falta**: (escuchar los CD de música: hecho, READ CD y la llamada 134,
§14 sexdecies) UDF (los
DVD que solo lo llevan; los de vídeo y casi todos los de datos llevan también
ISO 9660); los archivos de varios trozos (de más de 4 GB) de ISO 9660 y las
entradas CE de Rock Ridge; GET EVENT STATUS NOTIFICATION (hoy, TEST UNIT READY
cada dos segundos, que vale en todos); grabar. Y probarlo en VirtualBox y en un
PC de verdad con un lector IDE y uno SATA.

## 8. El intérprete de órdenes

`uordenes.cas` (`ORDENES.BIN` en el disco): **un programa del anillo 3**, escrito
en Castel con `modelo usuario`, que no toca nada del núcleo: todo lo hace por las
llamadas al sistema. Lee una línea del teclado y hace lo que dice; las órdenes
valen en mayúsculas o en minúsculas. La petición de órdenes enseña la unidad y la
carpeta de trabajo (`C:\TEXTOS>`, o `X:\>` arrancando de la memoria USB). **`X:`**
(una letra y dos puntos) cambia de unidad; las rutas pueden llevar la letra
delante (`COPY C:\LEEME.TXT X:\`, `DIR D:\TEXTOS`), y `CD X:\CARTAS` cambia a la
vez de unidad y de carpeta.

| Orden | Qué hace |
|---|---|
| `AYUDA` (o `?`) | las órdenes |
| `VER` | la versión del sistema |
| `CLS` | borra la pantalla |
| `MEM` | la memoria que hay, la libre, lo que ocupa el intérprete y las tareas |
| `FECHA` | la fecha y la hora del reloj del PC |
| `TECLADO [ES\|US]` | el teclado: el español o el de EE. UU. (sin nada, dice cuál hay) |
| `DIR [carpeta]` | los archivos de una carpeta (la de trabajo si no se dice): nombre, tamaño, fecha, hora y, si lo tiene, su nombre largo; cuántos son, lo que ocupan y lo que queda libre. Con comodines, los que casen: `DIR *.TXT`, `DIR TEXTOS\P*` |
| `TYPE archivo` | enseña un archivo de texto |
| `COPY origen destino` | copia un archivo en otro, o a una carpeta; con comodines, varios a una carpeta (`COPY \TEXTOS\*.TXT .`). Sin destino, a la carpeta de trabajo |
| `DEL archivo` | borra un archivo, o los que casen (`DEL *.BAK`) |
| `REN viejo nuevo` | cambia el nombre de un archivo o de una carpeta; si el nuevo lleva carpeta (`REN A.TXT OTRA\A.TXT`), el archivo se mueve a ella |
| `MD carpeta`, `RD carpeta` | hace una carpeta; borra una carpeta vacía |
| `CD [carpeta]` | cambia de carpeta de trabajo (`CD ..` sube una, `CD \` va a la raíz; también `CD..` y `CD\`); sin nada, dice cuál es |
| `PATH [carpetas]` | las carpetas donde se buscan los programas, separadas con `;` (de fábrica, `C:\`); `PATH ;` lo deja vacío; sin nada, lo enseña |
| `ECHO texto` | escribe el texto (`ECHO.`, una línea en blanco; `ECHO OFF` y `ECHO ON`, en los archivos de órdenes) |
| `REM ...` | un comentario |
| `PAUSE` | «Pulse una tecla para seguir . . .» y la espera |
| `ESCRITORIO` | pone en marcha el escritorio (sección 10); este intérprete, el de la pantalla de texto, acaba |
| `SALIR` | acaba el intérprete (se vuelve a la consola del núcleo; en una ventana de la Consola, la cierra) |
| cualquier otro nombre | **un programa** (`HOLA` o `HOLA.BIN`) o **un archivo de órdenes** (`LOTE` o `LOTE.BAT`): se busca en la carpeta de trabajo y luego en las del PATH (con una carpeta delante, `TEXTOS\ECO2`, solo ahí); lo que siga son sus argumentos. Un programa se lanza y se le espera; si acaba con un código distinto de 0, se dice. Si no existe: «Orden o nombre de programa desconocido». |

(`DEL`, `REN`, `MD`, `RD`, `CD`, `COPY`, `PAUSE` y `SALIR` también valen como
`ERASE`/`BORRAR`, `RENAME`, `MKDIR`, `RMDIR`, `CHDIR`, `COPIAR`, `PAUSA` y `EXIT`.)

- **La redirección**: detrás de cualquier orden, `> archivo` manda al archivo lo
  que escriba (creándolo, o vaciándolo si estaba), y `>> archivo` lo añade al
  final: `DIR > LISTA.TXT`, `ECHO otra línea >> NOTAS.TXT`, `HOLA > SALIDA.TXT`
  (también lo que escribe un programa, y los que este lance). El archivo queda
  con los finales de línea del DOS. No hay `<` ni tuberías.
- **Los archivos de órdenes (.BAT)**: una orden por línea, las mismas que se
  teclean. Cada línea se enseña antes de hacerla, salvo con `ECHO OFF` o si
  empieza por `@`. `%1` a `%9` son los argumentos (`%0`, el nombre; `%%`, un `%`).
  Un archivo de órdenes que llama a otro pasa a él (no vuelve). No hay `IF`,
  `GOTO`, `FOR` ni variables.
- **La línea se corrige** con Retroceso y Supr, moviéndose con las flechas, Inicio
  y Fin; Esc la borra. **La historia**: las flechas de arriba y abajo traen las
  ocho últimas líneas. (Está en `leer_línea`, de `llamadas.cas`: la tiene cualquier
  programa que lea líneas.)
- **Ctrl+C** acaba el programa que corre (sale `^C` y vuelve la petición de
  órdenes) y, si lo había lanzado un archivo de órdenes, también el archivo. Sin
  programa en marcha, deja la línea que se estaba escribiendo. En `PAUSE`, acaba
  el archivo de órdenes.

Si el programa lanzado hace lo que no debe, el núcleo lo acaba, lo dice, y el
intérprete sigue con su petición de órdenes.

## 9. La consola del núcleo

Es la tarea 1, del anillo 0: lo que queda de la semilla, para mirar el núcleo por
dentro. (El intérprete de órdenes de verdad es el de la sección 8.)

| Orden | Qué hace |
|---|---|
| `ayuda` | las órdenes |
| `hora` | los segundos y centésimas desde que arrancó |
| `memoria` | los marcos libres y el montón (bloques, octetos, huecos, páginas; reservas, liberaciones y fallos vistos) |
| `mapa` | el mapa de memoria de multiboot |
| `paginas` | la paginación: CR0, el directorio, la identidad (páginas y tablas), el montón y la zona a la demanda |
| `monton` | prueba el montón: 3000 vueltas de reservar y liberar al azar (con lo de dentro comprobado), y mira que todo vuelve a estar como antes: «montón sin fugas» |
| `estropear` | estropea el montón a propósito (escribe de más, suelta dos veces, suelta lo que no es suyo) y enseña que se ve |
| `toca` | escribe en la zona a la demanda: el fallo de página se atiende y la escritura llega |
| `turnos` | dos tareas que cuentan sin ceder durante un segundo: cuántas veces se han alternado |
| `dormir` | tres tareas que duermen 20, 40 y 60 tics (hechas en otro orden) |
| `tareas` | las tareas, con su estado, su anillo, sus turnos y sus tics |
| `programas` | los módulos que ha traído el cargador |
| `ejecutar N` | ejecuta el módulo N en el anillo 3 y espera a que acabe; dice su código y los marcos libres antes y después |
| `disco` | los discos (modelo, sectores, y si es IDE, SATA o USB), el sistema de archivos de la unidad del sistema (qué FAT, dónde empieza, clusters, los libres; sectores leídos y escritos, y archivos abiertos) y las unidades con su letra |
| `usb` | las controladoras USB y los aparatos enumerados, y cómo van el teclado y el ratón (informes que han llegado, fallos de sus tuberías) |
| `dir [CARPETA]` | las entradas de una carpeta de la unidad del sistema |
| `lanzar PROGRAMA.BIN [ARGUMENTOS]` | carga el programa del disco, lo ejecuta en el anillo 3 con sus argumentos y espera a que acabe |
| `ordenes` | lanza el intérprete de órdenes (`ORDENES.BIN`) |
| `teclas` | las teclas pulsadas |
| `teclado es`, `teclado us` | el teclado: el español (el de fábrica) o el de EE. UU. |
| `escritorio` | pone en marcha el escritorio (sección 10) |
| `fallo` | lee donde no hay nada: el fallo de página del núcleo, que lo para (código 14) |
| `cero` | divide por cero (código 9) |
| `apagar` | acaba (código 5) |

(Las órdenes de esta consola se escriben sin acentos, como cuando el teclado era
el de EE. UU.)

### El teclado

Es **el español** (`consola.cas`), con las letras de la **página 437**, la del PC
y la que usa Hispa-DOS (y Castel para sus textos):

- `ñ Ñ ç Ç ¿ ¡ º ª ·` y los signos donde están en un teclado español (`-` y `_`
  junto a Mayús, `'` y `?` junto al 0, `<` y `>` junto a la Z...).
- **Los acentos, con tecla muerta**: `´` y luego la vocal da `á é í ó ú`; igual
  `` ` `` (`à è ì ò ù`), `^` (`â ê î ô û`) y `¨` (`ä ë ï ö ü`). El acento y un
  espacio dan el acento solo; con otra letra, el acento y la letra. La 437 no
  tiene `Á Í Ó Ú` (sí `É`, `Ü`, `Ä`, `Ö`): salen sin acento, como en Hispa-DOS.
- **Alt Gr**: `\ | @ # ~ ¬ [ ] { }`. **Bloq Mayús**, para las letras (también ñ y ç).
- Las flechas, Inicio, Fin, Supr, RePág, AvPág, Insert y F1 a F10 llegan a los
  programas como `0x100` más su código (`TECLA_ARRIBA`...).
- **Ctrl** con una letra da su número de control; **Ctrl+C** acaba los programas
  en marcha (sección 5).
- El de EE. UU. sigue estando: `teclado us` en esta consola, `TECLADO US` en el
  intérprete, o `teclado=us` en lo que se le dice al núcleo al arrancar.
- **Un teclado USB es el mismo teclado** (desde la 0.6): `usbhid.cas` traduce lo
  que dice el teclado USB a los códigos que daría uno PS/2 y se los da a
  `consola.cas`, que no distingue. Puede haber los dos a la vez (el de un
  portátil y uno enchufado).

---

## 10. El entorno gráfico: el escritorio

El entorno gráfico de Hispa-Pentium (desde la 0.4; con menús, iconos y
portapapeles desde la 0.5): un escritorio con la comodidad de los de principios
de los 2000, **de diseño propio**. No lleva nada de nadie: ni logotipos, ni
fondos, ni iconos, ni los colores de otro sistema. La paleta es la de la casa para
esta gama (**azules y verdes**, con las esquinas redondas), el logo es el
**disquete de Hispa-DOS** y la letra es la de 8x16 de Hispa Ventanas (diseño
propio, con sus tildes y su eñe).

| | |
|---|---|
| ![El tapiz, con sus iconos y el menú del botón secundario](pentium/escritorio-iconos.png) | ![El menú Inicio](pentium/escritorio-inicio.png) |
| ![El Bloc de notas: seleccionar, y el menú de cortar, copiar y pegar](pentium/escritorio-seleccion.png) | ![Mi equipo y la Consola, con su barra de menús](pentium/escritorio-ventanas.png) |
| ![El menú de una ventana, en su título](pentium/escritorio-menu-ventana.png) | ![A 1024 x 600, la medida de la pantalla de un netbook](pentium/escritorio-1024x600.png) |
| ![Configuración](pentium/escritorio-configuracion.png) | ![Apagar el equipo](pentium/escritorio-apagar.png) |

### Lo que se ve

- **El tapiz**: tres a elegir («Olas», «Azul» y «Verde»), con el disquete y el
  nombre abajo a la derecha.
- **Los iconos del tapiz**: «Mi equipo», «Bloc de notas» y «Consola», con su
  rótulo en letra normal (y los de los paquetes, los accesos soltados y los
  archivos del escritorio). Un clic lo elige (un recuadro alrededor del
  dibujo y el rótulo sobre azul con su borde blanco); **dos clics lo abren**;
  se llevan a otro sitio **arrastrándolos**, siempre dentro de la zona de
  los iconos (más abajo, «Los iconos del tapiz»).
- **La barra de tareas**, abajo: el botón **«Inicio»** (verde, redondeado), un
  **botón por cada ventana abierta** (pulsarlo la trae delante; si ya lo estaba, la
  minimiza; si estaba minimizada, la recupera) y, a la derecha, la **bandeja con el
  reloj** (el de la CMOS; se pone al día cada minuto).
- **El menú Inicio** (desde la 0.8.4 es otro: más abajo, «El menú Inicio y los atajos de teclado»). El de antes, de dos columnas: a la izquierda, en blanco, los **Programas**
  (Bloc de notas, Consola, Mi equipo); a la derecha, en azul muy claro, los
  **Documentos** (los `.TXT` de la raíz del disco: se abren con el Bloc de notas) y
  **Configuración**; y abajo, **«Apagar el equipo»**. Se abre con el botón o con la
  **tecla del logo**; la opción bajo el ratón se resalta; con las flechas, Intro y
  Esc también se anda por él; un clic fuera lo cierra.
- **Las ventanas**: la barra de título azul con degradado y las esquinas de arriba
  redondeadas, el disquete, el nombre y **tres botones** (minimizar, maximizar o
  volver al tamaño de antes, y cerrar, este en el naranja del disquete), un borde y
  una sombra suave. Se **mueven** arrastrando el título, pasan **delante** al
  pulsarlas, y **dos clics en el título** las maximizan. **Cambian de tamaño
  arrastrando el borde o una esquina**: encima de ellos la flecha cambia de forma
  (de lado a lado, de arriba abajo o en diagonal), y se agarran también un poco
  por fuera. La ventana activa lleva el título de azul vivo; las demás, de azul
  gris.
- **El botón secundario del ratón** saca un menú, según dónde:
  - en el **tapiz**: Configuración, Cambiar el tapiz (pasa al siguiente),
    Organizar iconos... (su submenú: por nombre, por tipo, por tamaño, por
    fecha, como al principio y sus casillas; más abajo, «Los iconos del
    tapiz») y Acerca de Hispa-Pentium;
  - en el **título de una ventana**, o en **su botón de la barra de tareas**:
    Restaurar, Mover, Minimizar, Maximizar y Cerrar (en gris, lo que en ese
    momento no toca). «Mover» lleva la flecha al título y la ventana la sigue
    hasta el clic siguiente (o Intro, o Esc);
  - en un **icono** del tapiz o en un programa o documento del **menú Inicio**:
    Abrir;
  - en el **Bloc de notas**: Cortar, Copiar, Pegar y Seleccionar todo; en la
    **Consola**: Copiar y Pegar; en **Mi equipo**: Abrir.

  En los menús, la opción bajo el ratón se resalta; un clic la elige; las flechas,
  Intro y Esc valen; un clic fuera lo cierra.
- **La barra de menús de las ventanas** (Archivo, Edición, Ayuda...), en el Bloc
  de notas, la Consola y Mi equipo: pulsar un rótulo abre su menú; pulsarlo otra
  vez lo cierra.
- **Seleccionar texto** (en el Bloc de notas y en la Consola): **arrastrando** el
  ratón; con **dos clics**, la palabra; con **tres**, la línea; con **Mayús y un
  clic**, hasta ahí; y, en el Bloc, con **Mayús y las flechas** (o Inicio, Fin,
  Re Pág, Av Pág). Lo seleccionado se ve en blanco sobre azul.
- **El portapapeles del sistema**: lo que se corta o se copia en un programa se
  pega en cualquier otro (del Bloc a la Consola, y al revés). Es un texto.
- **«Apagar el equipo»**: Apagar, Reiniciar o Cancelar. Apagar deja la pantalla de
  «Ya puede apagar el equipo» (en QEMU, además, lo apaga).
- **Configuración**: (PANEL, la 0.8.7) **el Panel de control**: lo que hay
  (la pantalla, la memoria, las tareas) y un icono por sección (Fecha y hora,
  Pantalla, Sonido, Ratón, Teclado, Red y Wi-Fi, Energía, Programas,
  Personalización, Dispositivos y Acerca de: sección 14 quattuordecies). El de
  **Pantalla** es la medida de la pantalla, en el momento donde la tarjeta lo
  deja y, si no, al arrancar (más abajo, «La medida de la pantalla»). **Acerca de Hispa-Pentium**: la versión y la
  licencia.
- **El Bloc de notas** (`BLOC.BIN`, `ubloc.cas`; desde el 22/11/2026, la **1.0**:
  pestañas, buscar y reemplazar con expresiones, colores según el lenguaje,
  UTF-8, comparar... en la sección 14 quindecies): escribir un texto con el teclado
  español y **guardarlo en el disco** («Guardar», F2 o Ctrl+S; en la página 437 y
  con los finales de línea del DOS). Las flechas, Inicio, Fin, Re Pág, Av Pág,
  Supr, Retroceso; un clic pone el cursor; las líneas largas siguen debajo.
  **Cortar, Copiar, Pegar y Seleccionar todo** (Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A, el
  menú Edición o el del botón secundario); lo que se teclea sustituye a lo
  seleccionado. Menús: Archivo (Nuevo, Guardar, Salir), Edición y Ayuda. Abre
  `NOTAS.TXT`, o el archivo que se le diga (los documentos del menú). Si se cierra
  con cambios sin guardar, avisa.
- **La Consola** (`CONSOLA.BIN`, `uconsola.cas`): una ventana de 80 x 25 letras con
  el **intérprete de órdenes dentro** (el mismo `ORDENES.BIN`, sin tocarle una
  línea), y lo que este lance. Ctrl+C acaba el programa que corra; `SALIR` cierra
  la ventana. Lo que hay en la pantalla **se selecciona con el ratón y se copia**
  (el menú Edición, el del botón secundario, o Ctrl+C si hay algo seleccionado);
  **Pegar** teclea lo del portapapeles. Lo seleccionado se suelta en cuanto se
  escribe algo en la pantalla. Menús: Archivo (Cerrar), Edición (Copiar, Pegar,
  Seleccionar todo) y Ayuda (las órdenes: teclea `AYUDA`).
- **Mi equipo** (`EQUIPO.BIN`, `uequipo.cas`), desde el 21/11/2026 **el
  explorador de archivos**: el árbol de las unidades y las carpetas, cuatro
  vistas, copiar, cortar y pegar, la Papelera, buscar, Propiedades, Abrir
  con... y las miniaturas (más abajo, «El explorador de archivos»).
- **El dock**: los programas fijados y los abiertos, centrado encima de la
  barra de tareas (más abajo, «El dock»).

### Cómo está hecho

**El modo gráfico** (`video.cas`). Un modo con la memoria de la pantalla seguida
(«framebuffer lineal»). Sale de uno de dos sitios:

1. **del cargador**, si ya lo ha dejado puesto y lo dice en la información de
   multiboot (GRUB, cuando el núcleo se lo pide en su cabecera: sección 11);
2. de la **VBE de Bochs** (la VGA de QEMU, Bochs y VirtualBox): QEMU con `-kernel`
   no da nunca un modo gráfico, así que el núcleo lo pide él por los dos puertos de
   esa tarjeta (`0x1CE`, el índice; `0x1CF`, el dato), y busca la memoria de la
   pantalla en la primera zona de su dispositivo PCI (`1234:1111`).

800 x 600 si no se dice otra cosa (`modo=1024x600` en la línea del cargador: el
que sea, de 640 x 480 a 1600 x 1200). El escritorio se acomoda a la medida que
haya: la del cargador manda. La memoria de la pantalla se pone en la zona de los
gráficos del núcleo (sección 3). **Todo se dibuja con 32 bits por punto**; si el
modo que hay es de 24 o de 16 (hay tarjetas que no dan otro), se dibuja en un
lienzo de 32 bits aparte y `volcar()` pasa a la pantalla de verdad lo que se ha
tocado. (`bits=24` o `bits=16` en la línea del cargador lo fuerzan con la VBE de
Bochs, para probarlo.) Con la VBE de Bochs, aunque el modo lo haya puesto el
cargador, **se cambia en marcha** (`cambia_modo()`: más abajo, «La medida de la
pantalla»).

**Dibujar** (`grafico.cas`), en Castel. Un **lienzo** es un rectángulo de puntos
(`0x00RRGGBB`) en la memoria, con su ancho, su alto y los puntos que hay de una
fila a la siguiente (así, un trozo de un lienzo es otro lienzo). Rectángulos,
degradados (de arriba abajo y de lado a lado), **esquinas redondas**, bordes,
líneas, círculos, oscurecer (las sombras), el disquete (hecho con rectángulos, a
cualquier tamaño), **texto** con la letra de 8x16 (`letra.cas`: 256 letras de la
página 437, con las de más de Ventanas) y **copiar** de un lienzo a otro. Todo se
recorta a los bordes del lienzo. Las filas se llenan y se copian con `rep stosd` y
`rep movsd` (unas líneas de ensamblador); lo demás es Castel.

**El ratón** (`raton.cas`): el PS/2, por la segunda boca del 8042 y la IRQ 12. La
interrupción lleva la cuenta de dónde está la flecha y apunta cada cambio de botón
en una cola, con el sitio donde fue (un clic no se pierde aunque se tarde en
atenderlo). Desde la 0.6, **un ratón USB** (o un panel táctil que se presente como
ratón) hace lo mismo: `usbhid.cas` le da a `raton.cas` cada movimiento y cada
cambio de botón (sección 11). Si no hay 8042 (un Mac, un PC «sin legado»: su
puerto lee `0xFF`), el PS/2 ni se intenta.

**El gestor de ventanas** (`ventanas.cas`), en el núcleo. Cada ventana tiene **su
propio lienzo**, con el marco pintado y lo de dentro, donde dibuja su dueño: así,
componer la pantalla es solo copiar, y nadie tiene que volver a pintar cuando otra
ventana le pasa por encima. Se compone en un **doble búfer** (el tapiz y, encima,
las ventanas de atrás adelante, con su sombra y sus esquinas) y de ahí a la
pantalla; y **solo lo que ha cambiado**: una lista corta de rectángulos «sucios»
(los que se tocan se juntan). La flecha se pinta al final, en la pantalla. La barra
de tareas, el menú y los cuadros son ventanas como las demás (la barra y el menú,
sin marco y siempre delante).

Una tarea del núcleo, **`escritorio`**, da el **pulso** cien veces por segundo:
recoge los clics y lo que se ha movido el ratón, y las teclas, y los reparte.
Mover, cambiar de tamaño, traer delante, minimizar, maximizar y cerrar lo hace el
gestor; lo demás va a la **cola de sucesos** de la ventana que toca (una tecla a
la activa; un clic, donde cae), y su dueño los recoge. Con cada clic van **los
botones** pulsados, las **teclas de cambio** (Mayús, Control) y **las veces
seguidas** que se ha pulsado ahí (1; 2, el doble clic; 3, el triple: mismo sitio y
menos de medio segundo); con cada flecha del teclado, si venía con Mayús. Al
cambiar el tamaño (o al maximizar), la ventana cambia de lienzo: se le copia lo
que tenía, para que no parpadee, y su dueño recibe «tamaño» para volver a pintar
(si llegan varios seguidos, vale con el último). Con el escritorio en marcha **las
teclas son suyas**: quien lea de la consola de texto se queda esperando, y Ctrl+C
es una tecla más (cada Consola tiene el suyo). Todo lo de las ventanas va con un
cerrojo: los programas dibujan a la vez que el escritorio compone.

**Cambiar el tamaño.** El borde mide 4 puntos; para acertarle con un panel táctil
se agarra también desde 3 puntos por fuera, y las esquinas miden 14 a lo largo.
Mientras se arrastra, la ventana se rehace a cada paso (no hay un «marco de
goma»): 200 x 140 lo menos, la pantalla lo más. Los cuadros (Apagar,
Configuración) no cambian de tamaño.

**El fondo.** Lo que cae fuera de todas las ventanas (el tapiz), y el botón
secundario en un título, van a una ventana que no se ve, la **«del fondo»**, que
es del escritorio: ahí atiende los iconos y pone sus menús. **Los iconos** se
pintan en el propio tapiz; de cada uno se guarda lo que tapa, para quitarlo de ahí
al moverlo o al elegirlo.

**Los menús emergentes** (`emergente.cas`). Solo hay uno abierto a la vez: una
ventana del núcleo, sin marco y por delante de todo. Las opciones se dan en un
texto, separadas por «|» («-» es una raya), con un bit por cada una que sale en
gris. Lo abre el escritorio para los suyos, o un programa por la llamada 39 para
una ventana suya: al cerrarse, a esa ventana le llega el suceso **«menú»** con la
opción elegida (o «ninguna») y la etiqueta que dio. La **barra de menús** de una
ventana la pinta el propio programa (`barramenu.cas`), y cada rótulo abre debajo
un menú de estos.

**El portapapeles** está en el núcleo (`usuario.cas`, la llamada 40): un texto de
hasta 64 K, en la página 437 y con sus líneas acabadas en `\n`; el último que se
ha copiado en cualquier programa.

**Los programas** abren su ventana y dibujan por las **llamadas al sistema** 32 a
41 (sección 6): `ventana`, `rectángulo`, `degradado`, `texto`, `mapa`, `suceso`,
`menú`, `al_portapapeles`... de `llamadas.cas`. Al acabar un programa (o si el
núcleo lo acaba), sus ventanas se cierran solas.

```
importar Llamadas
...
v := ventana("Hola", 300, 120)
degradado(v, 0, 0, 300, 120, 0xEAF3FE, 0xC4DCF8)
texto_negrita(v, 20, 20, "¡Hola, escritorio!", 0x14294A)
mientras suceso(v, s, cierto) y s.clase <> EV_CERRAR hacer
    ; el botón secundario: un menú; lo elegido llega luego (EV_MENÚ: s.a, la opción)
    si s.clase = EV_RATÓN_BAJA y s.c yb BOTÓN_DERECHO <> 0 entonces
        menú(v, ent32(s.a), ent32(s.b), "Saludar|-|Salir", 0, 1)
    fin
fin
```

**Los programas de los paquetes en el menú y en el tapiz** (`accesos.cas`,
desde el 20/11/2026, rama `clicgest-pentium`). Un paquete que trae un programa
con ventana deja, además, un archivo de texto `NOMBRE.MNU` en `\HISPA\MENU`
(o en `\MENU`, en un sistema sin instalar), en la página 437 y con CR LF:

```
nombre=Agenda
programa=\HISPA\AGENDA.BIN
argumentos=
icono=\HISPA\MENU\AGENDA.ICP
escritorio=si
```

El escritorio lo pone en el menú Inicio, debajo de «Mi equipo» (el menú crece
lo que haga falta) y, con `escritorio=si`, como icono del tapiz. Se vuelven a
leer cada vez que se abre el menú: lo que se instala con el escritorio en
marcha sale la vez siguiente (y si han cambiado, los iconos del tapiz se
ordenan otra vez). Hasta seis. El icono es un **`.ICP`**: la magia `HPIC`, el
ancho y el alto (32 y 32, dos palabras de 32 bits) y 32 x 32 puntos
`0xAARRGGBB` (de A = 0x80 para arriba se pinta; lo demás es transparente); lo
hace **`tools/hpicono.py ENTRADA.png SALIDA.ICP`** de un PNG de 32 x 32. En el
menú se pinta a la mitad (16 x 16). Sin icono, una ventanita.

**Mayús+Tab** (desde la misma fecha): con el escritorio en marcha, el teclado
la da como la tecla `TECLA_MAYÚS_TAB` (`0x10F`, en `Llamadas`), para que los
programas vuelvan al control de antes; Tab sigue siendo el 9.

**Ctrl+Tab, Ctrl+Mayús+Tab y Alt+letra** (desde la 0.8.2, rama
`controles-erp`, 21/11/2026): con el escritorio en marcha llegan como
`TECLA_CTRL_TAB` (`0x110`), `TECLA_CTRL_MAYÚS_TAB` (`0x111`) y `TECLA_ALT` +
la letra (`0x180` para la a ... `0x199` para la z; el Alt de la izquierda; el
Alt Gr sigue siendo el de las letras de más), para cambiar de pestaña y abrir
los menús de una ventana. Y la **llamada 81** (`maximizar(v)` en
`Llamadas`): la ventana se maximiza (como con dos clics en su título) y le
llega `EV_TAMAÑO` con lo que mide.

### Los controles de las ventanas: `controles.cas`

![Muestra de controles](pentium/controles-muestra.png)

*Desde la 0.8.2 (21/11/2026).* Un módulo para los programas del anillo 3 que
quieren una ventana de aplicación de las de siempre (un programa de gestión,
un ERP de escritorio): `importar Controles`. El programa pinta en un **lienzo
propio** del tamaño de la ventana (con `Grafico`, el de dibujar del
escritorio) y `volcar()` lo manda entero a la ventana (la llamada 34,
`mapa`). Así puede escribir con la letra del sistema a su tamaño (8x16) o
con la **letra grande** (el renglón de 24 o de 32 puntos): `preparar(nombre,
T_NORMAL|T_GRANDE|T_MUY_GRANDE, maximizada)`; `LT` es el alto del renglón,
`LA` la medida para colocar las cosas (la de una letra media: 8, 12 o 16) y
`E` los márgenes.

**La letra grande, suavizada** (desde la rama `pentium-letras`, 21/11/2026):
antes era la de 8x16 escalada (a vez y media, cada punto uno o dos: trazos
desiguales y escalones); ahora es **DejaVu Sans** (y **DejaVu Sans Bold** en
negrita), **proporcional**, rasterizada para cada tamaño (letra de 18 puntos
en el renglón de 24, de 24 en el de 32) con el «hinting» de la letra, **16
tonos por punto** que se mezclan con lo que hay debajo, y su **kerning**. No
se escala ni se rasteriza en marcha: `letrasuave.cas` (unos 100 KB, hecho
por `hazletrasuave.py` con FreeType, en tiempo de compilación; no se edita)
trae cada letra lista, y pintarla es mezclar (la fila, en ensamblador). Para
medir: `ancho_texto`, `ancho_negrita`, `ancho_ne(t, n, m, negrita)` y
`caben_ne` (cuántas letras caben en tantos puntos); `texto_corto` recorta con
«…», `párrafo` parte las líneas por lo que mide cada letra, y el cursor de
los campos va donde acaba la letra de verdad. La letra normal (8x16) sigue
siendo la del sistema. `mira_captura.py` busca la letra grande con la letra
ya rasterizada (`texto15`/`negrita15`, renglón de 24; `texto2`/`negrita2`,
de 32).

![La letra grande, antes y después](pentium/letras-antes-despues.png)

| Control | Funciones | Teclas |
|---|---|---|
| botón | `botón`, `botón_ancho` (principal: verde; apagado: gris) | Intro, Espacio |
| campo | `campo`, `campo_de` (el rótulo encima; oculto; solo para ver), `campo_izq` (el rótulo a la izquierda) y `campo_tecla` (con su cursor: flechas, Inicio, Fin, Retroceso, Supr) | |
| números | `número_tecla`: solo cifras y, con decimales, una coma (el punto, también el del teclado numérico, vale como coma) | |
| fecha | `fecha_tecla` (dd/mm/aaaa, las barras las pone él), `fecha_vale`, `fecha_a_iso`, `fecha_de_iso` | |
| casilla | `casilla` (con una X dentro) | Espacio |
| lista desplegable | `desplegable` (lo elegido y la flecha), `abrir_desplegable` (las opciones, en un menú del escritorio: llega `EV_MENÚ` con la etiqueta del control), `desplegable_tecla` | Intro, Espacio; arriba y abajo, sin abrirla |
| recuadro con título | `recuadro(x, y, ancho, alto, «Datos generales»)`: da dónde empieza lo de dentro | |
| pestañas | `pestañas(id, x, y, ancho, «Inicio\|Socios\|...», activa, apagadas)`, `pestaña_en`, `otra_pestaña` | Ctrl+Tab, Ctrl+Mayús+Tab |
| rejilla | una variable `Rejilla` por tabla (`rejilla_nueva(g, máximo)`: los renglones, en memoria pedida con `más_memoria`), `rejilla_columna` (rótulo, ancho típico en letras medias —lo más que mide; 0: la del texto largo, que se lleva lo que sobra—, a la derecha), **anchos que se cambian arrastrando el borde de un rótulo** (`rejilla_clic_veces`, `rejilla_arrastra`, `rejilla_suelta`; dos clics en el borde: lo más largo que se ve) y que se recuerdan con `anchos_archivo(ruta)`, `renglón_nuevo`, `celda`, `rejilla_lista`, `rejilla_filtrar` (sin mirar mayúsculas ni tildes), `rejilla_ordenar` (números, fechas dd/mm/aaaa o textos; otra vez, al revés), `rejilla_elegido`, `rejilla_id`, `rejilla_ir` (primero, anterior, siguiente, último), `rejilla_clic` (en un rótulo, ordena) | flechas, Re Pág, Av Pág, Inicio, Fin |
| barra de menús | `barra_menús(x, y, ancho, «&Archivo\|&Ver\|A&yuda», abierto)` (la letra tras «&», subrayada), `menú_de_alt`, `menú_en_barra`, `abrir_menú_barra` | Alt+letra |
| barra de herramientas | `barra_herramientas`, `herramienta(id, x, y, icono, texto, apagado)` con los iconos dibujados (`I_NUEVO`, `I_GUARDAR`, `I_DESHACER`, `I_BUSCAR`, `I_IMPRIMIR`, `I_REFRESCAR`, `I_PRIMERO`, `I_ANTERIOR`, `I_SIGUIENTE`, `I_ÚLTIMO`, `I_EDITAR`, `I_BORRAR`), `separador` | (no las recorre el tabulador: son atajos) |
| barra de estado | `barra_estado(y, «usuario\|asociación\|...\|12:00»)`: el último trozo, a la derecha | |

**El foco**: los controles se apuntan al pintarlos (`empezar_controles()` al
empezar cada vez), en el orden en que los recorre el tabulador
(`pasar_foco`); `control_en(x, y)` dice cuál hay en un punto y
`asegurar_foco()` lo pone en el primero si el que tenía ya no está. El que
tiene el teclado lleva **un borde azul grueso**; lo elegido de una rejilla,
**letra blanca sobre azul y una flecha**; lo que hay que mirar
(`R_AVISO`), fondo naranja claro **y una franja** a la izquierda (y su
palabra en una celda): nada depende solo del color.

**Los anchos de las columnas de la rejilla** (rama `pentium-letras`,
21/11/2026). Cada columna de ancho dado mide lo que su contenido más largo
(medido con la letra de verdad, en negrita, que es como va lo elegido), sin
pasar de lo que dijo el programa (lo típico: un nombre y dos apellidos, unas
30 letras; una fecha, 10) ni bajar de su rótulo; la del texto largo (ancho
0: un título, un concepto) se lleva lo que sobra. Si no cabe todo, primero
se estrecha el texto largo (hasta un sexto de la rejilla) y luego las más
anchas a la vez, hasta que quepa: las fechas, los números y los importes se
quedan enteros mientras se pueda. Quien la usa puede **arrastrar el borde
de un rótulo** (el borde va con el ratón: si el texto largo está a la
derecha, cambia la columna de la izquierda y lo demás se corre; si está a
la izquierda, una columna gana lo que pierde la otra) y **dos clics en el
borde** dejan la columna en lo que mide lo más largo que se ve. Con
`anchos_archivo(ruta)` los anchos elegidos se recuerdan (por rejilla, por
sus rótulos; en dieciseisavos de letra, así valen para cualquier tamaño)
en un archivo de texto. El programa pasa los sucesos del ratón:
`rejilla_clic_veces(g, x, y, veces(s.c))` al pulsar, `rejilla_arrastra(x)`
con `EV_RATÓN_MUEVE` y `rejilla_suelta()` con `EV_RATÓN_SUBE`
(`rejilla_clic` sigue valiendo: es con una vez). Una celda lleva hasta 63
letras (antes, 47).

![Los anchos de las columnas: repartidos, arrastrando un borde, dos clics y otro borde](pentium/columnas-muestra.png)

**`MUESTRA.BIN`** (`umuestra.cas`) lleva todos (`MUESTRA normal`, con la
letra normal; `MUESTRA doble`, al doble): es el ejemplo para empezar un
programa de ventana, y lo que prueba `castel/pruebas.sh`. El primer
programa hecho con ellos es ClicGest 0.2 (un programa de ClicGest, aparte).

**Los terminales** (`terminal.cas`). Para que la Consola tenga dentro al intérprete
de órdenes sin tocarlo: un terminal son **dos tubos**. El programa que lo hace (la
Consola) lee por uno lo que escriben los de dentro y lo pinta, letra a letra, como
una pantalla de texto; y mete por el otro las teclas que llegan a su ventana (lo
que se pega también entra por ahí, poco a poco: en el tubo caben 256 teclas). Los
programas que lanza **heredan el terminal**: su `escribir` va al tubo en vez de a
la pantalla y su `tecla` sale de él, y no se enteran. Ctrl+C en un terminal acaba
los programas de dentro (menos los que lo atienden ellos); al cerrar la ventana, se
acaban todos.

**Lo que dice el núcleo** con el escritorio en marcha (lo que lanza, los avisos, una
excepción) sale por el **puerto serie**, como siempre.

### El Administrador de dispositivos (21/11, la 0.8.3)

Lo pidió Carlos el 21/11: qué hay en cada equipo, qué controlador de
Hispa-Pentium lo lleva y qué falta, y **un informe para mandarlo** desde
cada portátil del taller. Se abre desde **Inicio › Configuración ›
«Dispositivos...»** y desde **el botón secundario en «Mi
equipo» › Propiedades** (`DISPOSIT.BIN`, `udisposi.cas`, hecho con los
controles de `controles.cas`).

![El Administrador de dispositivos (QEMU «pc»)](pentium/dispositivos-arbol.png)

- **El árbol, por categorías**: Pantalla, Discos, Controladoras de disco, USB,
  Red, Sonido, Teclado y ratón, Sistema y ACPI, Batería, Procesador y Otros
  dispositivos (una rejilla con «[-]»/«[+]»: un clic ahí, Intro, dos clics o
  las flechas izquierda y derecha la abren y la cierran). Cada dispositivo con
  su **nombre**, su **estado en palabra** («funciona», «SIN CONTROLADOR», «CON
  ERROR», «desactivado», «no le hace falta»), el **controlador** y el
  **identificador** (`8086:100E`, `PNP0303`). Lo que no tiene controlador o
  tiene un error va con un **«!»** (o una «X») delante, **fondo naranja y una
  franja** a la izquierda, y su palabra: **nada depende solo del color**
  (Carlos es daltónico). Lo que funciona lleva un «+» (la letra del sistema no
  tiene «√»).
- **Al abrirla** (desde el 25/11, «(RECOGIDO)», lo pidió Carlos: «Mejor todo
  lo que funcione que esté recogido»): las categorías en las que todo funciona,
  **recogidas** («[+] Red (1)» y, en Estado, «todo funciona»); las que tienen
  algo sin controlador, con error o desactivado, **abiertas** («1 NO VA», «3 NO
  VAN»), con lo que falla a la vista y marcado en palabra. «*» despliega todo
  y «/» lo recoge (y en Ver: «Desplegar todo», «Recoger todo»).
- **Las propiedades** (Intro o dos clics): otra ventana (el mismo programa, con
  `/P BUS DIRECCIÓN`), con las pestañas **General** (tipo, fabricante, dónde
  está, el estado en una frase y el detalle: la MAC y el enlace de la tarjeta
  de red, la carga, la salud y los ciclos de la batería), **Controlador** (quién
  lo lleva —en el núcleo o un servicio del anillo 3—, el identificador, el
  subsistema, la revisión, la clase, lo que dice de sí un aparato USB, la ruta
  en ACPI, de qué cuelga) y **Recursos** (la IRQ, los puertos y la memoria, con
  lo que miden). «Copiar estos datos» y «Cerrar» (o Esc; Ctrl+Tab cambia de pestaña).
- **«Copiar informe»** (al portapapeles: se pega en el Bloc de notas) y
  **«Guardar informe»**: a `X:\DISPOSIT.TXT` (la memoria USB), o a la primera
  memoria USB o el primer disco en los que se pueda escribir. El informe
  empieza por el equipo, la fecha, la memoria, la pantalla, un resumen y **lo
  que falta** (sin controlador o con error), y luego cada categoría con cada
  dispositivo y todos sus datos (`[OK]`, `[!]`, `[X]`, `[--]` delante, para
  buscarlo a ojo). Sin escritorio, `DISPOSIT` lo escribe en la pantalla;
  `DISPOSIT /INFORME > A.TXT` y `DISPOSIT /GUARDAR [RUTA]`, desde las órdenes.

| | |
|---|---|
| ![Las propiedades: General](pentium/dispositivos-general.png) | ![Las propiedades: Recursos](pentium/dispositivos-recursos.png) |

**La llamada 155** (`dispositivos.cas`, de solo lectura) hace la lista cada vez
que se pide, en fichas `Dispositivo` de 320 octetos (la misma en
`llamadas.cas` y en `acpi/pentium/pentium.h`): el bus (`BUS_PCI`, `BUS_USB`,
`BUS_ACPI`, `BUS_PLACA`, `BUS_DISCO`, `BUS_CPU`), la dirección, de quién cuelga
(su número en la lista), el fabricante y el modelo, la clase al estilo del PCI,
el subsistema, la revisión, el estado (`EST_...`), la IRQ, hasta seis
recursos (clase, base y largo), el nombre PnP, el controlador, el nombre (el
modelo del disco, lo que dice el aparato USB, la ruta ACPI), la marca y un
detalle. Mira:

- **el bus PCI entero** (también detrás de los puentes), cada función con sus
  zonas: **medidas una vez** (se escriben unos en el BAR con el aparato sin
  atender en la memoria ni en los puertos y las interrupciones cerradas, y se
  pone como estaba: lo de todos los sistemas), su IRQ y lo que dicen de él los
  controladores: `ahci.cas` (su controladora), `ata.cas` (el canal primario),
  `xhci/ehci/uhci.cas` (las que han tomado; las que no se han dejado, «con
  error»; con `sinusb`, desactivadas), `video.cas` (la tarjeta que tiene la
  memoria de la pantalla; sin modo gráfico, la pantalla de texto),
  `RED.BIN` (la tarjeta que lleva el servicio de red), `pci.cas` (los puentes);
- **los aparatos USB** de `usb.cas`, con **su nombre y su marca de verdad**
  (sus descriptores de cadena, preguntados una vez a cada uno) y qué módulo los
  atiende (`usbhid.cas`, `usbalm.cas`, `usb.cas` los concentradores), colgados
  de su controladora o de su concentrador; y lo que no se ha dejado enumerar;
- **los discos** de `discos.cas`, colgados de su controladora, con su tamaño,
  sus unidades y si se puede escribir en ellos;
- **lo de siempre**: el teclado y el ratón PS/2 (si contestan), el reloj de la
  CMOS, el 8253, los 8259 y los puertos serie que dice la BIOS (COM1 es el
  registro del núcleo); y **el procesador** (CPUID: su nombre, su familia y lo
  que tiene);
- **ACPI**: el sistema (`ACPI.BIN`) y **lo que apunta el servicio con la 156**:
  después de la primera lectura de la batería, con la tarea quieta, `ACPI.BIN`
  recorre el espacio de nombres (los dispositivos con `_HID` y `_STA` presente,
  sin los enlaces de interrupción `PNP0C0F`), con su ruta y lo que dice su
  `_CRS`, y dice quién lo lleva (la batería, el adaptador y el controlador
  embebido, él; los buses PCI, `pci.cas`; los recursos de la placa y los
  contenedores, nadie: no les hace falta). Con `acpisindisp` en la línea del
  cargador no lo hace. Lo de ACPI que ya sale como «lo de siempre» (el teclado,
  el ratón, el reloj, COM1) va con ello (su ruta, en sus propiedades), no aparte.
- **Para un controlador nuevo** (los lectores de CD de `pentium-cd`, una
  tarjeta): `Dispositivos.apuntar(ficha, 1)` desde el núcleo; si es un aparato
  PCI (bus `BUS_PCI` y su dirección), su estado, su controlador y sus textos se
  juntan con la ficha del PCI. Lo que apunta un servicio que se acaba ya no sale.

Los nombres (los fabricantes y los modelos del PCI y del USB, las clases y los
nombres PnP) van en unas tablas de texto de `udisposi.cas`: lo que se conoce
(QEMU, VirtualBox, VMware, Intel PIIX/ICH7/ICH9/NM10/Bay Trail, las Wi-Fi de
Intel, Broadcom y Atheros, Realtek, Marvell, VIA, SiS...) y, si no está, el
fabricante y la clase («Realtek: Tarjeta de red (Ethernet)»).

### Enviar informe de los dispositivos que fallan (25/11, la 0.8.12, «(INFORME-DISP)»)

Lo pidió Carlos el 25/11: «En Configuración de sistema, dentro de
Dispositivos, necesitamos un botón que envíe información de todos los
dispositivos que fallan al servidor.» En el Administrador de dispositivos
(Configuración › Dispositivos y Mi equipo › Propiedades), **abajo, el botón
«Enviar informe de los dispositivos que fallan»** (también en Archivo). Al
pulsarlo:

1. **Se enseña antes, en texto, exactamente lo que se va a mandar** (la misma
   ventana: el informe entero, con las flechas, Re Pág, Av Pág, Inicio, Fin
   y la rueda), con **«Enviar»** y **«Cancelar»** (Esc). Cancelar no manda
   nada.
2. **«Enviar»**: se guarda una copia en los **Documentos** del que lo manda
   (`\USUARIOS\<CARPETA>\DOCUMENT\INFDISP.TXT`; sin usuarios,
   `\DOCUMENT\INFDISP.TXT`; si ahí no se puede escribir, la primera unidad
   en la que se pueda) y se manda por HTTPS a
   `https://hispados.es/informe/enviar.php`. En la ventana, en grande:
   **«ENVIADO (número de informe 20261125-093117-2070)»** en verde, o
   **«NO ENVIADO: <el motivo en llano>»** en rojo: no hay red (y cómo
   conectar), no se encuentra el servidor, no contesta, el reloj no está en
   hora, el certificado no vale, falta TLS.BIN, o «el servidor lo rechaza:
   <lo que dice>» (el tope del día, demasiado grande...), y dónde está la
   copia, para mandarla a mano. «Volver a la lista».

Lo hace **cualquier usuario** (no hace falta el modo administrador: no cambia
nada del sistema; solo lee lo que ya se puede leer y escribe en sus
Documentos). En la Consola: `DISPOSIT /ENVIAR` (lo enseña y pregunta: S para
enviar), `DISPOSIT /ENVIAR /SI` (sin preguntar) y `/SERVIDOR=URL` (otro
receptor: las pruebas).

**Lo que lleva** (UTF-8, con los `\r\n` del DOS; el texto que se enseña es
el que se manda y el de la copia, octeto a octeto):

- la versión de Hispa-Pentium (`0.8.12`, instalado o de una memoria) y la de
  **cada paquete instalado** (de `\HISPA\PAQUETES\*.PQI`);
- **el equipo, del SMBIOS**: el fabricante, el modelo, la versión, la
  familia, la placa y la BIOS (con su fecha). Lo da **el núcleo** (la llamada
  226, 8, nueva en la 0.8.12, de cualquiera: `termoram.cas`,
  `ficha_equipo`): lee las fichas 0, 1 y 2 y copia solo esos textos;
  **el número de serie, el UUID, el SKU y la etiqueta de inventario no salen
  del núcleo**;
- el procesador, la memoria, la pantalla y el resumen;
- **de cada cosa que falla** (sin controlador o con error): su nombre, su
  identificador, qué controlador se ha intentado («ninguno», o el que no ha
  podido con él), su ficha entera (las tres pestañas de las propiedades) y
  **las líneas de ARRANQUE.TXT, RED.LOG, WIFI.LOG y BT.LOG que tocan a ese
  aparato** (las que lo nombran por su identificador `8086:4229`, su sitio en
  el PCI `02:00.0` o su ruta de ACPI; hasta 40 por registro); de la tarjeta
  Wi-Fi, además, lo último de WIFI.LOG (30 líneas); de la del cable, lo último
  de RED.LOG (15); y del Bluetooth, lo último de BT.LOG (30). Si no hay
  ARRANQUE.TXT, lo que el núcleo tiene en la memoria (la 224, 5); si no hay
  RED.LOG, lo de RED.BIN;
- **la lista de todo**: cada aparato con su estado, su identificador, dónde
  está y su controlador.

**Lo que NO lleva** (cada línea pasa por `sanea()`): fuera la línea entera si
lleva una clave («clave», «contraseña», «password», «PSK», «PMK», «testigo»,
«token», «cookie»...), «MSDM» o «SLIC», el UUID o un número de serie, o un
nombre de red sin comillas («SSID»); **los nombres de las redes** (lo de
entre «» en lo del Wi-Fi y del Bluetooth), «(quitado)»; **las MAC y los
BSSID**, solo sus 3 primeros octetos (el fabricante): `11:22:33:xx:xx:xx`;
**las IP públicas**, «(IP pública)» (las de casa, 10.x, 192.168.x, 172.16-31.x,
sí); **las rutas que no son del sistema** (los documentos, las carpetas de los
usuarios), «(ruta)»; **los nombres de los usuarios y el del equipo** (el de
HISPA.INI, salvo si es la marca, «TOSHIBA»), «(nombre)». Ninguna tabla de
ACPI. Y «<» y «>» como «(» y «)»: el receptor no admite «<».

**El receptor** (`tools/informe-disp/`, lo instala Carlos: `INSTALAR.txt`):
`informe.php`, con el pool de PHP-FPM y el usuario del Termómetro
(`hispatermo`, `open_basedir`, sin exec) y **sin testigo** (lo manda
cualquier equipo), así que con topes: solo POST; solo `text/plain` UTF-8 bien
hecho, sin caracteres de control ni «<» (ni HTML ni PHP), que empiece por la
primera línea del informe; 256 KB como mucho (nginx corta en 300 KB); 5
informes por IP y día (IPv6, por su /64) y 200 en total al día; y si lo que
espera al cron pasa de 2000 informes o de 100 MB, nada más (el disco no se
llena aunque el cron se pare). El nombre del archivo lo hace él (el número y
el fabricante y el modelo, solo letras, cifras, «-» y «_»), 0600, fuera de la
web. Contesta «OK número» o «ERROR motivo» (405, 411, 413, 415, 429, 503).
`informe-mover.sh` (cron de root, cada 5 min) lo pasa a
`/root/FTP/HispaDOS/Pruebas/Pendientes/Informes-dispositivos/<AAAAMMDD-HHMMSS>-<fabricante-modelo>/INFORME.TXT`
(la hora, la del servidor en UTC), de root y 0644; borra las cuentas de
hace más de 3 días y rota el registro (sin el informe: la hora, la IP y el
resultado; hasta 4 MB).

**Las pruebas**: la parte 19 bis (`SOLO=informe`, o con
`SOLO=dispositivos`; `pruebas_informe.sh`)): `SOLO=dispositivos` **103/0** (25/11, en el VPS
con `nice`: la 19 sin cambios y la 19 bis, 18/0).

### El explorador de archivos: `EQUIPO.BIN` (21/11)

| | |
|---|---|
| ![Mi equipo: el árbol y las unidades](pentium/explorador-equipo.png) | ![Una carpeta, en iconos](pentium/explorador-iconos.png) |
| ![Detalles: la rejilla, ordenada por el nombre](pentium/explorador-detalles.png) | ![Miniaturas de BMP, PNG y JPG](pentium/explorador-miniaturas.png) |
| ![Elegir varios con el recuadro del ratón](pentium/explorador-recuadro.png) | ![El menú del botón secundario](pentium/explorador-menu.png) |
| ![La Papelera](pentium/explorador-papelera.png) | ![Buscar por el nombre](pentium/explorador-buscar.png) |

Lo pidió Carlos el 21/11 («actualizar el explorador de archivos, dock… lo
que necesitemos para estar a la altura de un sistema operativo»). «Mi
equipo» (`EQUIPO.BIN`) pasa a ser un **explorador** de los de verdad: un
programa del anillo 3 hecho con los controles de las ventanas
(`controles.cas`: la barra de menús, la de herramientas, la dirección, la
rejilla de los detalles, los botones y las casillas de los cuadros), con lo
que hace con los archivos aparte (`exoper.cas`, sin pintar nada) y los
iconos dibujados (`iconos.cas`, que comparte con el dock).

**Lo que se ve.** Arriba, la **barra de menús** (Archivo, Edición, Ver, Ir,
Herramientas, Ayuda: Alt y su letra la abren; con las flechas a los lados,
al menú de al lado), la de **herramientas** (Atrás, Adelante, Subir, Buscar,
Cortar, Copiar, Pegar, Borrar, Carpeta nueva y Vistas; en gris lo que no
toca) y la **dirección** (`C:\TEXTOS`, `Mi equipo`, `Papelera`), que se
puede escribir (Intro va; vale sin la letra). A la izquierda, el **árbol**:
Mi equipo con sus unidades (cada una con su icono: disco duro, memoria USB,
CD, en memoria) y sus carpetas (por orden; el `[+]` y el `[-]` son un
cuadrito con su signo, no un color), y la Papelera. A la derecha, lo que hay
donde se está; abajo, la **barra de estado** (cuántos hay, cuántos elegidos
y lo que miden, lo libre de la unidad o «De solo lectura»).

**Las vistas** (Ver, Vistas o F8): **miniaturas** (las imágenes en pequeño;
lo demás, su icono grande), **iconos**, **lista** (en columnas) y
**detalles** (la rejilla de `controles.cas`: nombre, tamaño, tipo y fecha de
modificación; un clic en el rótulo ordena, otra vez al revés, con su
triángulo). Las carpetas van siempre delante; el tamaño y la fecha se
ordenan por su número. En Mi equipo, cada unidad en un mosaico con lo libre,
de cuánto, y una barra; en la Papelera, de dónde era y cuándo se borró; al
buscar, en qué carpeta está.

**Elegir.** Un clic elige uno; **Control y un clic** añade o quita;
**Mayús y un clic**, desde el anterior hasta ahí; **un recuadro con el
ratón** desde un sitio sin nada, los que toca (con Control, se suman). Con
el teclado: las flechas (en iconos, también arriba y abajo por filas),
Inicio, Fin, Re Pág, Av Pág; **con Mayús, eligiendo**; **Espacio** elige o
suelta el del cursor; Ctrl+A, todos. Lo elegido, **letra blanca sobre
azul**; el cursor, **un borde** alrededor (no solo el color).

**Abrir.** Dos clics o Intro: una carpeta, se entra; un archivo, **con lo
suyo**: las **asociaciones** de `ASOCIA.TXT` (`\HISPA\ASOCIA.TXT` en un
sistema instalado; si no, `\ASOCIA.TXT`): un texto en la página 437, una
línea por extensión, `EXT=programa|argumentos`, donde `%1` es el archivo
(`TXT=\BLOC.BIN|%1`, `PLU=\HVPRUN.BIN|\OFICINA\PLUMA.HVP %1`, `BIN=%1|`).
Sin él, las de siempre (el Bloc, HVPRUN con la oficina, Mirador para las
imágenes). **Abrir con...** saca la lista de los programas (los de siempre
y los de los paquetes, sus `.MNU`), o se escribe otro; con «Abrir siempre
los .EXT con este», lo guarda en `ASOCIA.TXT`. Herramientas > Las
asociaciones lo abre en el Bloc de notas.

**Copiar, cortar y pegar** (Ctrl+C, Ctrl+X, Ctrl+V, Edición, las
herramientas o el menú del botón secundario): va por **el portapapeles del
sistema** (un texto que empieza por `\x01ARCHIVOS COPIAR` o `CORTAR` y una
ruta por renglón), así que de una ventana del explorador a otra también.
**Arrastrar** lo elegido a una carpeta (de lo de dentro o del árbol) lo
**lleva** allí (en otra unidad, o con Control, lo **copia**); mientras se
arrastra, un rótulo con lo que va junto a la flecha y un borde verde en la
carpeta donde caería. **Fuera de la ventana**: en el **tapiz**, un acceso
(un icono con la flechita, que lo abre con lo suyo; se lleva a otro sitio
arrastrándolo y el botón secundario lo quita: `ATAJOS.INI`); en el
**dock**, un programa (`.BIN`) se fija, y en su Papelera, se tira. (Va lo
primero de lo elegido: la llamada 171.)

**El trabajo** (`exoper.cas`): copiar, mover, mandar a la Papelera, borrar
del todo, restaurar y vaciar. Primero se apunta todo lo que hay que hacer
(las carpetas, enteras, de una en una: así solo hay un archivo abierto a la
vez y se sabe cuánto es) y luego se hace **a pasos cortos** (un trozo de 16
K, una carpeta, un nombre), con **un cuadro con la barra de progreso** (lo
que va, cuál de cuántos y el tanto por ciento, en número además de la
barra) y **Cancelar** (o Esc: lo que iba por la mitad se quita). Si el
destino ya existe: **«¿Se reemplaza?»**: Reemplazar, Saltar, A todos,
Saltar todos o Cancelar. Mover en la misma unidad solo cambia el sitio (la
llamada 22, también con carpetas); a otra, copia y borra. Copiar en la misma
carpeta hace `NOMBRE~1.EXT`. Una carpeta no se lleva dentro de sí misma.
Lo que no ha ido bien sale en la barra de estado.

**Cambiar el nombre** (F2) y **Carpeta nueva** (F7, Ctrl+N): un cuadro con
el nombre (lo primero que se escribe sustituye al que había). De momento,
**8 letras, un punto y 3 más** (la FAT de Hispa-Pentium aún no escribe
nombres largos; los lee y los enseña). **Propiedades**: el nombre (y el
corto), el tipo, dónde está, el tamaño (de una carpeta, todo lo de dentro:
cuántos archivos y carpetas), cuándo se hizo, cuándo se cambió y el último
acceso, y **los atributos** (solo lectura, oculto, archivo: casillas que se
pueden cambiar; «es del sistema», si lo es); de una unidad, su tipo, su FAT,
la capacidad, lo libre y lo ocupado, el disco y si se puede escribir.

**La Papelera.** Supr manda lo elegido a `\PAPELERA` de su unidad (una
carpeta oculta y de sistema que se hace la primera vez), con un nombre
propio (`D1234567.EXT`) y una línea en `\PAPELERA\INDICE.TXT` (el nombre de
dentro, de dónde era, su nombre y cuándo se borró). La Papelera del árbol
junta las de todas las unidades: **Restaurar** lo devuelve a donde estaba
(haciendo su carpeta si ya no está), **Borrar del todo** y **Vaciar la
Papelera** preguntan antes. **Mayús+Supr** borra del todo sin pasar por
ella (preguntando). En las unidades de solo lectura (el permiso de
escritura de cada disco: «escritura», «escritura=usb»; los CD; la unidad en
memoria) no se borra, ni se pega, ni se cambia nada: sale en gris y lo dice.

**Buscar** (F3, Ctrl+F, la herramienta): el panel de la izquierda pasa a
ser el de buscar: el nombre o un trozo (sin mirar mayúsculas ni tildes; con
`*` y `?`, como en el DOS), «También dentro» (las subcarpetas), y Buscar.
Busca en la carpeta en que se está (en Mi equipo, en todas las unidades);
Esc para. Lo encontrado sale en detalles, con su carpeta; se abre, se
copia o se borra como lo demás. «Carpetas» vuelve al árbol.

**Las miniaturas**: **`MINIAT.BIN`** (`nucleo32/miniat/`: `miniat.c` con
**stb_image**, de `terceros/stb`, en C, como TLS.BIN), un programa aparte
que lee la imagen (BMP, PNG, JPG, GIF, TGA, PSD, PNM), la deja en 64 x 64
como mucho (con su forma; lo transparente, sobre blanco) y la escribe en un
archivo (`HPMI`, el ancho, el alto y los puntos), en la primera unidad en
la que se pueda escribir (`X:\MINIAT.TMP`, que el explorador no enseña y
borra). El explorador lo lanza para cada imagen que se ve, de una en una y
sin esperar (sigue respondiendo mientras), y guarda hasta 120 en su
memoria. Sin `MINIAT.BIN`, o sin sitio, el icono de imagen.

**Las unidades que van y vienen**: con `EV_UNIDADES` (una memoria USB que
se enchufa o se quita, un CD que se mete o se saca, una imagen que se
monta o se desmonta: `MEDIO_CD`, el 4, y `MEDIO_IMAGEN`, el 5, con el icono
del CD) se vuelven a leer el árbol y Mi equipo; si se estaba en una que ya
no está, a Mi equipo, diciéndolo. El botón secundario en una memoria USB:
«Quitar con seguridad»; en un CD o una imagen montada, «Expulsar» (la
llamada 132). Un lector sin disco dice «sin disco» (o «un CD de música», o
que no se lee) en su tipo y al abrirlo. **Una imagen de disco** (`.ISO`,
`.CUE`, `.IMG`, `.IMA`) se **monta** al abrirla (dos clics, Intro, o
«Montar» en su menú: la llamada 133) y se entra en ella: sale en Mi equipo
con su nombre y «CD virtual: 670 K, ISO 9660» (si no tiene nombre, «CD virtual (E:)»).

**El teclado entero**: Tab y Mayús+Tab (la dirección, Ir, el árbol, lo de
dentro), las flechas, Intro (abrir), Retroceso (subir), Supr y Mayús+Supr,
F1 (las teclas), F2, F3, F4 o Ctrl+L (la dirección: lo que se escribe la
sustituye), F5 (actualizar), F6 (el árbol o lo de dentro), F7, F8 (otra
vista), F9 (el menú de lo elegido), F10 (el menú Archivo), Alt y la letra
de cada menú, Ctrl+A, Ctrl+C, Ctrl+X, Ctrl+V. En el árbol: arriba y abajo
(va a la carpeta), la derecha abre (y baja), la izquierda cierra (o sube).
En los cuadros: Tab, Intro, Espacio y Esc.

```
EQUIPO                 Mi equipo
EQUIPO C:\CARPETA      abre ahí (también sin la letra)
EQUIPO /PAPELERA       la Papelera
EQUIPO /ABRIR RUTA     abre ese archivo con lo suyo (una carpeta: ahí); sin ventana (los accesos del tapiz)
EQUIPO /BORRAR RUTA    lo manda a la Papelera, sin ventana (la Papelera del dock)
```

**Lo de `controles.cas` que ha hecho falta** (sin duplicar: lo genérico va
en el sistema): la rejilla con **icono** delante del nombre
(`Renglón.icono`, `letra`), **varios elegidos** (`g.varios`,
`Renglón.marcado`; `sel` es el cursor), un **grupo** que va siempre delante
(las carpetas), las columnas que **se ordenan por un número**
(`g.col_clave`, `col_clave2`: `Renglón.clave`, `id2`), `rejilla_en` (el
renglón en un punto, sin elegirlo), `rejilla_caben`, `rejilla_de_vista`; los
iconos de herramienta `I_SUBIR`, `I_CORTAR`, `I_COPIAR`, `I_PEGAR`,
`I_CARPETA` y `I_VISTAS`; y `alto_pedido`/`ancho_pedido` para la medida de
la ventana. En el emergente, **CON_FLECHAS** en la etiqueta de un menú:
las flechas a los lados lo cierran con `A_LA_IZQUIERDA` o `A_LA_DERECHA`.

### El dock (21/11)

| | |
|---|---|
| ![El dock, un acceso soltado en el tapiz y un programa abierto](pentium/dock-tapiz.png) | ![El menú del dock](pentium/dock-menu.png) |

Una barra de lanzamiento con **iconos grandes** (40 puntos), centrada abajo,
encima de la barra de tareas: un panel azul con los bordes redondos y la
raya verde de la casa (lo que aprobó Carlos: «bordes redondeados, azules,
verdes»). Lleva los **programas fijados** (Mi equipo, el Bloc de notas, la
Consola, Programas y actualizaciones, Configuración y la Papelera, si no se
dice otra cosa) y, detrás de una raya, **los abiertos que no lo están**
(con el nombre de su ventana). Debajo de cada programa abierto, **un
punto**; bajo el de la ventana de delante, además, **una raya** (formas, no
colores). Con la flecha encima, el icono se resalta y su **nombre** sale en
una etiqueta. **Un clic** lo abre o trae su ventana (si ya era la de
delante, la recoge, como su botón de la barra de tareas). **El botón
secundario**: Abrir, Abrir otra ventana, Fijar en el dock, Quitar del dock,
Cerrar la ventana y Ocultar el dock (en gris lo que no toca). Un icono
fijado **se arrastra** a lo largo del dock para cambiarlo de sitio. Lo que
se suelta desde el explorador: un programa se fija; en la Papelera (que
cambia de icono cuando tiene algo), se tira.

Se guarda en **`DOCK.INI`** (`\HISPA\DOCK.INI`, o `\DOCK.INI` en un sistema
sin instalar; si no se puede escribir, solo dura hasta apagar):

```
visible=si
fijado=\EQUIPO.BIN||Mi equipo|12
fijado=\EQUIPO.BIN|/PAPELERA|Papelera|13
```

(el programa, sus argumentos, su nombre y la clase de su icono; con 0, el de
su paquete —su `.ICP`— o una ventanita). En **Configuración**, «Dock:
Visible / Oculto» (en la 0.8.4, en su fila, y debajo «Dispositivos...»,
«Red y Tailscale...» y «Cerrar»). Cómo está hecho (`dock.cas`, en el núcleo, con
`iconos.cas`): una ventana sin marco, siempre delante y **TRASLÚCIDA**
(una bandera nueva del gestor: sus puntos con el octeto de arriba puesto no
se ven ni se pulsan, y dejan ver y pulsar lo de debajo: así el panel es
redondo y la etiqueta no tapa nada). **No tapa nada de nadie**: cuando una
ventana ocupa el sitio de su panel (una maximizada, un cuadro grande de
un programa), el dock **se aparta**; vuelve cuando el sitio queda libre, o
al llevar la flecha a la raya de justo encima de la barra de tareas (y se
queda mientras la flecha esté encima). Un programa que quiera caber encima
del dock lo sabe con `DATO_ALTO_LIBRE` (`Ventanas.alto_dock`): así se
pone el explorador. Sabe qué está abierto mirando las
ventanas y el nombre (y los argumentos) de la tarea de cada una; lo que se
pulsa se lo pide al escritorio (`Dock.pide`: lanzar o Configuración).

### Los iconos del tapiz: la zona, la rejilla y «Organizar iconos» (22/11; marcado «(ICONOS)»)

| | |
|---|---|
| ![30 iconos a 1024 x 600: ninguno debajo del dock ni de la barra](pentium/escritorio/iconos-1024x600.png) | ![El submenú «Organizar iconos»](pentium/escritorio/organizar-menu.png) |
| ![Organizados por tipo: programas, carpetas y documentos por su extensión](pentium/escritorio/por-tipo.png) | ![El elegido con el teclado: el recuadro y el rótulo con su borde](pentium/escritorio/teclado.png) |
| ![A 800 x 600, por nombre](pentium/escritorio/iconos-800x600.png) | ![A 640 x 480 con 47: dos páginas y «Más (1/2)»](pentium/escritorio/paginas-640x480.png) |
| ![De 1280 x 720 a 800 x 600 y a 1024 x 600 en marcha: la Consola, llevada a la derecha, sigue dentro](pentium/escritorio/cambio-a-1024x600.png) | |

Lo pidió Carlos el 22/11: «Organizar iconos tiene que tener un mínimo en
pantalla destinado para la organización de los iconos, imposibilitando que se
escondan debajo del menú de Inicio. Igualmente también estaría genial que se
pudieran organizar por nombre, tipo, etc.» Antes, «Organizar iconos» los ponía
en una sola columna sin mirar la pantalla: con muchos, los de abajo se
quedaban debajo de la barra de tareas (con «Inicio») o del dock.

**La zona de trabajo** (`organiza.cas`): la pantalla menos la barra de
tareas (34 puntos), menos el dock si se ve (62), menos un margen (8 a los
lados y abajo, 12 arriba). **Ningún icono sale de ella**: ni al arrancar, ni
al organizarlos, ni al arrastrar uno (mientras se lleva, no baja de la zona;
soltado encima de la barra, vuelve a ella), ni al llegar iconos nuevos (un
paquete instalado, un acceso soltado desde el explorador, un archivo nuevo en
ESCRITOR), ni al cambiar la medida de la pantalla (de 1280 x 720 a 1024 x 600 o
a 800 x 600, en marcha), ni al ver u ocultar el dock, ni al entrar otro
usuario. (El menú Inicio, cuando se abre, tapa lo que tenga debajo como
cualquier ventana; lo que no puede pasar es que un icono se quede **siempre**
escondido debajo de la barra, del botón «Inicio» o del dock.)

**La rejilla**: celdas de 112 x 76 puntos, de arriba abajo y, cuando no caben
en una columna, en la siguiente. Si no caben en la pantalla, las celdas se
estrechan (hasta 80 x 64; los rótulos largos, con «..»); y si aun así no
caben, **páginas**: la última celda de cada una es «Más (1/2)», con una
flecha, que pasa a la siguiente (un clic, o Av Pág y Re Pág con el teclado).
Nunca se esconde ninguno. Dos iconos no quedan **nunca** uno encima de otro:
el que se suelta encima de otro va a la celda libre más cercana.

**«Organizar iconos...»** (el menú del botón secundario en el tapiz) es un
submenú:

| Opción | Lo que hace |
|---|---|
| Por nombre | En orden alfabético (sin mirar mayúsculas ni tildes; la eñe, detrás de la ene) |
| Por tipo | Los programas, las carpetas, los documentos (por su extensión: BMP, CSV, DOC...) y los accesos; dentro de cada uno, por nombre |
| Por tamaño | De menos a más (el del archivo; de un programa, su `.BIN`; las carpetas, 0) |
| Por fecha de modificación | Lo más nuevo, primero |
| Como al principio | Como salen: los de siempre, los de los paquetes, los accesos y los archivos (como antes de esto) |
| [x] Organización automática | Con ella, se ordenan solos (en el orden elegido) cada vez que se añade o se quita alguno, y lo que se arrastra vuelve a su sitio en el orden |
| [x] Alinear a la cuadrícula | Con ella (lo normal), lo que se suelta va a la celda más cercana; sin ella, se queda donde se suelta, dentro de la zona y sin tapar a otro |
| [x] Mi equipo, siempre el primero | Mi equipo, arriba a la izquierda, sea cual sea el orden |

El orden elegido lleva delante «»», y las casillas, «[x]» o «[ ]»: la forma,
no solo el color.

**Con el teclado** (con el tapiz pulsado, o sin ventanas): las flechas van al
icono de al lado (la primera, al primero), una letra al siguiente que empieza
por ella, Intro lo abre, Esc no deja ninguno elegido, Av Pág y Re Pág cambian
de página. Para eso el gestor de ventanas (`ventanas.cas`) le da las teclas a
la ventana del fondo cuando lo último que se ha pulsado es el tapiz.

**Lo que se guarda**, por usuario: `ICONOS.INI`, en sus ajustes
(`\USUARIOS\CARLOS\AJUSTES\ICONOS.INI`); sin usuarios, `\HISPA\ICONOS.INI`
(o `\ICONOS.INI` sin instalar). Solo lo escribe el núcleo (`permisos.cas`).
Se lee al arrancar y al entrar cada usuario:

```
orden=tipo
automatica=no
cuadricula=si
primero=si
sitio=s:Mi equipo|8|12
sitio=f:CARTA.TXT|456|88
```

(«sitio»: dónde dejó cada uno, por su clase —«s» los de siempre, «p» los de
los paquetes, «a» los accesos, «f» los archivos— y su nombre.)

**Los archivos del escritorio**: los de la carpeta ESCRITOR del que ha
entrado (`\USUARIOS\CARLOS\ESCRITOR`, la que hace `cuentas.cas`); sin
usuarios, los de `\ESCRITOR` en la unidad del sistema, si está. Hasta 24
(los ocultos y los del sistema, no). Cada uno, con el icono de su clase
(como en el explorador); dos clics lo abren con lo suyo (`EQUIPO /ABRIR`). El
escritorio mira la carpeta cada dos segundos: lo que se copia o se borra
ahí sale o se va solo.

**Por el puerto serie**, cada vez que los coloca: `escritorio: iconos
(motivo): N en la zona X0,Y0-X1,Y1, celdas de A x B, C x F, P página(s),
orden O: Mi equipo@8,12/1; ...`; con eso comprueba
`castel/nucleo32/mira_iconos.py` que ninguno se sale ni se tapa.

**Probarlo**: `SOLO=iconos castel/pruebas.sh` (la parte 47,
`pruebas_iconos.sh`): 30 iconos (12 accesos de paquetes y 15 archivos y
carpetas en `\ESCRITOR`) a 1024 x 600 y a 800 x 600, cada orden, arrastrar uno
a la barra, la cuadrícula, la automática, el teclado, `ICONOS.INI` y el
arranque siguiente; cambiar la medida en marcha (de 1280 x 720 a 800 x 600 y
a 1024 x 600); 47 a 640 x 480 (dos páginas); y sin el dock.

### El menú Inicio y los atajos de teclado (21/11, la 0.8.4; marcado «(MENÚ)»)

| | |
|---|---|
| ![El menú Inicio nuevo](pentium/menu-inicio.png) | ![Todos los programas > Juegos: más de los que caben, con sus flechas](pentium/menu-todos.png) |
| ![Un menú emergente de 30 opciones, desplazado con la rueda](pentium/menu-largo.png) | ![Alt+F4 en el tapiz: Apagar el equipo, con Cerrar sesión](pentium/menu-apagar.png) |

Lo pidió Carlos el 21/11: «actualizar el menú de inicio con todos los
programas, y que *Apagar equipo* no se esconda por tener muchos programas».
Antes el menú crecía con cada acceso de un paquete (hasta 6) y, con muchos,
el pie se iba de la pantalla. Ahora (`inicio.cas`, un módulo nuevo del
núcleo) es de los de principios de los 2000, con diseño propio:

- **Arriba**, el saludo («Hola, Carlos») con el disquete.
- **A la izquierda**, en blanco: los **fijados** (en negrita, con su
  explicación debajo: el Bloc de notas y la Consola, si no se dice otra
  cosa) y los **más usados** (los que más se han abierto desde el menú;
  mientras no hay cuentas, los de los paquetes y la oficina). Caben los que
  caben: nunca empujan nada. Abajo del todo, **«Todos los programas»** (la
  flecha verde).
- **«Todos los programas»** abre un submenú con sus **carpetas** (las que
  tienen algo, en este orden): Accesorios, Desarrollo, Internet, Juegos,
  Multimedia, Oficina, Programas de terceros, Programas de Windows,
  Seguridad, Sistema y Otros; y cada carpeta, otro submenú con lo que lleva,
  por orden alfabético: lo de serie (el Bloc, la Consola, Mi equipo; la
  oficina; los programas de Windows de ejemplo y MUESTRA, si están;
  Configuración, el Administrador de dispositivos, Programas y
  actualizaciones, Programas instalados y Red y Tailscale) y **lo de los
  paquetes** (`\HISPA\MENU\*.MNU`: hasta 32).
- La carpeta de un acceso sale de su **`tipo=`** (los de la tabla de §13:
  Sistema, Oficina, Internet y red, Juegos y emuladores, Multimedia,
  Seguridad, Programas de Windows, Herramientas —a Accesorios—, Desarrollo,
  Programas de terceros): el del `.MNU` si lo lleva; si no, el de la
  cabecera del paquete que lo trae (su registro, `\HISPA\PAQUETES\*.PQI`,
  donde está la línea `archivo=\HISPA\MENU\X.MNU`); y si tampoco, por el
  programa (NAVEGA, WIFI, SSH → Internet; CLICGEST → Oficina; ESCUDO →
  Seguridad; un `.EXE` → Programas de Windows) o **Otros**.
- **A la derecha**, en azul muy claro (en negrita, y en dos renglones lo que
  no cabe): **Mis documentos** (un submenú con los `.TXT` de la raíz, hasta
  24; sin ninguno, abre Mi equipo), **Mi equipo**, **Configuración**, el
  **Administrador de dispositivos**, **Programas instalados** (la ventana
  para desinstalar de la rama pentium-programas, `\INSTALAD.BIN`: mientras
  no esté, en gris), **Actualizar** (Programas y actualizaciones), **Ayuda**
  (`MANUAL.TXT` en el Bloc de notas) y **Ejecutar...**.
- **El pie**, siempre a la vista: **Cerrar sesión**, **Reiniciar** y
  **Apagar equipo** (cada uno con su icono: una puerta amarilla, una
  flecha en círculo verde y el botón de encender naranja).

El menú **mide siempre lo mismo**: 440 x 470 puntos, o lo que quepa encima
de la barra de tareas (a 640 x 480, 442 de alto); a 800 x 600 y a
1024 x 600, igual. **Los submenús no crecen más que la pantalla**: si no
caben, se ve lo que cabe entre dos franjas con flechas (▲ ▼, en gris si ya
no se puede ir más allá) y se desplazan con **un clic en la franja**, con
**la flecha quieta encima** (solo), con **la rueda** y con el teclado.

**Con el ratón**: la flecha encima de «Todos los programas» (o de «Mis
documentos», o de una carpeta) abre su submenú; si se va de ahí, el
submenú se cierra un tercio de segundo después, salvo que la flecha llegue
a él (así se puede ir **en diagonal** sin que se cierre). Un clic abre el
programa. **El botón secundario** en un programa: **Abrir** y **Anclar al
menú Inicio** (o **Quitar del menú Inicio**, si ya está fijado).

**Con el teclado**: el logo (o **Ctrl+Esc**) lo abre; **↑ ↓** de una
opción a otra; **→ ←** de una columna a otra, y a los submenús y de vuelta;
**Intro** (o el espacio) abre; **Esc** cierra el submenú de más adentro (y
luego el menú); **Inicio, Fin, Re Pág, Av Pág** en los submenús; y **la
letra inicial** (sin mirar tildes ni mayúsculas) lleva a la opción
siguiente que empieza por ella.

**Lo fijado y las cuentas** se guardan, en un sistema instalado, en
`C:\HISPA\INICIO.INI` (página 437, CR LF; sin instalar —la memoria USB, un
disco de pruebas— solo mientras está en marcha):

    ; el menú Inicio de Hispa-Pentium: lo fijado y las veces que se ha abierto cada programa
    fijo=Bloc de notas
    fijo=Consola
    uso=3|Navegador

**Cómo está hecho**: `inicio.cas` hace la lista de lo que hay cada vez que se
abre (con los accesos de `accesos.cas`, que ahora lleva también el `tipo`) y
pinta el menú y sus dos submenús, cada uno en su ventana del núcleo (sin
marco, por delante). Lo que se elige no lo hace él: lo deja en `pedido` (la
acción de `escritorio.cas`, o un programa con sus argumentos) y lo hace
`haz()` del escritorio. Un clic en un submenú le llega al menú como «fuera»
(`EV_FUERA`): se mira con `ventana_en_punto` si cae en uno de los suyos. El
gestor de ventanas pasa de 20 a 24 (14 guardadas para el núcleo: los
programas siguen teniendo 10).

**Los menús emergentes largos** (`emergente.cas`): hasta 32 opciones (eran
12) y 1024 letras (la llamada 39, 768). Si no caben a lo alto, como los
submenús: lo que cabe, con sus franjas de flechas, la rueda, el teclado
(Re Pág, Av Pág, Inicio, Fin) y **la letra inicial**. `ularga.cas`
(`LARGA.BIN`) es el programa de las pruebas: un menú de 30 opciones.

#### Los atajos de teclado de todo el sistema

Los atiende el escritorio (le llegan a la barra de tareas, como el logo), por
delante de los programas, sin quitarles los suyos (Ctrl+Tab de las pestañas,
Alt+letra de los menús de `controles.cas`, F2 de ClicGest... siguen igual).
El teclado (`consola.cas`) da unas teclas nuevas con el escritorio en marcha:
`TECLA_ALT_F4` (0x112), `TECLA_ALT_TAB`, `TECLA_ALT_MAYÚS_TAB`,
`TECLA_ALT_SUELTA` (Alt suelto tras un Alt+Tab), `TECLA_ALT_ESPACIO`,
`TECLA_TAREAS`, `TECLA_IMPR`, `TECLA_ALT_IMPR` (hasta 0x119) y
`TECLA_LOGO_LETRA` + letra (0x1A0...). El logo ya no abre el menú al
pulsarlo, sino **al soltarlo** si no se ha pulsado otra tecla con él (como
en los sistemas de hoy; también en un teclado USB, que manda el logo como
E0 5B / E0 DB).

| Atajo | Lo que hace |
|---|---|
| Logo, o Ctrl+Esc | abre y cierra el menú Inicio |
| Logo+E | Mi equipo (el explorador) |
| Logo+D | enseña el escritorio: minimiza todas las ventanas; otra vez, las devuelve |
| Logo+R | **Ejecutar...**: un cuadro con un campo; Intro abre lo escrito (un programa —sin extensión, `.BIN`—, una carpeta —en Mi equipo— o un `.TXT`/`.INI`/`.BAT` —en el Bloc—, con sus argumentos detrás) |
| Logo+L | cierra la sesión, si hay usuario (con nombre en HISPA.INI); si no, nada |
| Alt+Tab, Alt+Mayús+Tab | a la ventana siguiente (o a la de antes); mientras se tiene Alt, una **franja** en medio con sus iconos y el nombre de la elegida; al soltar Alt, se queda esa (y si estaba recogida, sale). Esc, sin cambiar |
| Alt+F4 | cierra la ventana activa, como su botón ✕ (el programa puede preguntar si guarda); **en el tapiz** (si lo último pulsado es el tapiz, o no hay ventanas): el cuadro **Apagar el equipo** |
| Alt+Espacio | el menú de la ventana activa: Restaurar, Mover, **Tamaño**, Minimizar, Maximizar y Cerrar; **Mover** y **Tamaño** también **con las flechas** (16 puntos cada vez; Intro o Esc acaban) |
| Ctrl+Alt+Supr, o Ctrl+Mayús+Esc | el **Administrador de tareas**: los programas con ventana (su título, su tarea, si está recogido); **Cambiar a** (Intro), **Terminar** (Supr: acaba la tarea, sin guardar), Cerrar (Esc). No había ninguno en Pentium |
| Impr Pant | una **captura** de la pantalla, en `\CAPTURAS\CAPTnnnn.BMP` (24 bits; el portapapeles es de texto), y un globo que lo dice |
| Alt+Impr Pant | lo mismo, de la ventana activa |
| F1 | en el tapiz: la **Ayuda** (`MANUAL.TXT`); en un programa, la suya, si la tiene (le llega F1 como siempre) |

**El cuadro «Apagar el equipo»** (el del pie del menú y el de Alt+F4) lleva
ahora **Apagar** (elegido: un borde oscuro alrededor, no solo un color),
**Reiniciar**, **Cerrar sesión** y **Cancelar**: las flechas (o Tab) cambian
lo elegido, **Intro** lo hace, **Esc** cancela.

**Cerrar sesión** cierra los programas (como al apagar: el que tiene algo sin
guardar lo pregunta, y entonces no sigue) y deja un cuadro «Hasta pronto,
Carlos» con **Entrar**. Aún no hay contraseñas (está en METAS: «Usuarios con
contraseña»); cuando las haya, ese cuadro será el de entrar.

**«Reiniciar»** del pie del menú reinicia sin más preguntas (como el del
cuadro: antes cierra los programas, y el que tenga algo sin guardar lo dice).

Las pruebas: `SOLO=menu ./pruebas.sh` (la parte 23: 86 bien, 0 mal). Con el menú nuevo se pusieron al día las de antes que lo usan (las coordenadas del menú, del menú de la ventana con «Tamaño» y del cuadro de apagar). `SOLO=32` entera (21/11, con cinco pasadas de otras ramas a la vez en la misma máquina): 694 bien y 4 mal, ninguna del menú: dos del EHCI de la parte 9 (la memoria no llega a tiempo con la máquina tan cargada; en la pasada anterior, bien), el túnel de WireGuard desde Linux (falla igual en las otras ramas) y la línea del asistente que llega detrás del «> » de la consola (la prueba ya lo admite).

### La medida de la pantalla, desde Configuración (20/11)

Lo que faltaba (lo dijo Carlos con el CD 0.8 en VirtualBox: «en Configuración se
ve la resolución pero no se puede cambiar»). Ahora, en Configuración, junto a
«Pantalla: 800 x 600, 32 bits por punto», el botón **«Cambiar...»** abre el
cuadro **«Pantalla»**: la medida de ahora, la **lista de modos** (en verde el
elegido; en azul el de ahora) y, debajo, lo último que ha pasado. Como en
Hispa-486, de dos maneras según la tarjeta:

![La lista de modos (QEMU -vga std)](pentium/pantalla-lista.png)

**1. Con la VBE de Bochs: en el momento.** Es la tarjeta de QEMU y Bochs
(`1234:1111`) y la de **VirtualBox**, tanto la **VBoxVGA** (`80EE:BEEF`) como
la **VMSVGA** (`15AD:0405`, que lleva la misma VBE debajo mientras no se use
como SVGA) y la VBoxSVGA: se sabe que está porque su puerto `0x1CE`/`0x1CF`
contesta `B0C0`-`B0CF`. Aunque el modo lo haya puesto GRUB (el CD, el disco
instalado), la VBE de la BIOS de esas máquinas es esa misma tarjeta, así que el
núcleo puede cambiarlo él:

- **«Probar...»** pone la elegida **ya**, y sale **«¿Se ve bien la pantalla?»**
  con la cuenta atrás: **«Mantener»** (o Intro) la deja; **«Volver»** (o Esc, o
  cerrar el cuadro) vuelve a la de antes; y si en **15 s** no se dice nada,
  **vuelve sola** (por si la pantalla se ha quedado a oscuras o fuera de rango).
  En un sistema instalado, «Mantener» la guarda también para los próximos
  arranques (`\HISPA\PANTALLA.ENV`, abajo).
- **Cómo se cambia** (`video.cas`, `cambia_modo()`): se apaga la tarjeta, se le
  dan el ancho, el alto y 32 bits por punto, se enciende con la memoria seguida, y
  el ancho virtual y los desplazamientos a la medida (así la fila mide lo que el
  ancho, venga de donde venga el modo de antes); luego **se lee lo puesto**,
  también el bit de encendido (VirtualBox, si el modo no le cabe en su memoria,
  no lo enciende y no dice nada más). La memoria de la pantalla es la misma (la
  tarjeta no la mueve): se pone a la vista lo que mida ahora. Si algo falla, se
  vuelve al modo de antes, tal cual. Si el modo de antes era de 24 o 16 bits (con
  el lienzo de 32 aparte), ese lienzo se suelta: el nuevo siempre es de 32.
- **Las ventanas** (`ventanas.cas`, `cambia_pantalla()`): un doble búfer y un
  tapiz nuevos (se piden antes de tocar nada: si no hay memoria, no se cambia),
  y las ventanas dentro: **las maximizadas, a la medida nueva** (su programa
  recibe `EV_TAMAÑO` y se vuelve a pintar, como al maximizar); las demás, donde
  estaban si caben y si no, más arriba o más a la izquierda. El ratón llega hasta
  el borde nuevo (`pon_medida_ratón()`).
- **El escritorio** (`escritorio.cas`, `cambia_medida()`): cierra el menú Inicio,
  los emergentes y el globo; la barra de tareas, de lado a lado y abajo; el menú
  Inicio, encima; el tapiz, pintado otra vez a la medida; los iconos que se
  salgan, dentro; los cuadros abiertos, centrados.

![A prueba: la pantalla ya a 1024 x 768, con el Bloc de notas maximizado a la medida nueva](pentium/pantalla-probar.png)

**La lista** (`prepara_modos()`): de 800 x 600 a 1920 x 1080 (800 x 600, 1024 x
600, 1024 x 768, 1152 x 864, 1280 x 720, 1280 x 800, 1280 x 1024, 1366 x 768,
1440 x 900, 1600 x 900, 1600 x 1200, 1680 x 1050 y 1920 x 1080), y de ellos solo
los que caben:

- en **la tarjeta**: lo más que da (la VBE de Bochs lo dice con `GETCAPS`), el
  ancho en múltiplos de 8 en la de QEMU y Bochs (redondea: 1366 se queda en
  1360; la de VirtualBox no), y **su
  memoria**: la de QEMU y Bochs, su registro `0xA` (en trozos de 64 K); la de la
  VBoxVGA, el mismo registro leído de 32 bits (en octetos: lo que usan los
  controladores de VirtualBox); la de la VMSVGA no se sabe desde ahí, y entonces
  manda lo que se lee al ponerlo (si no cabe, no se enciende: se dice y se vuelve);
- en **la pantalla**: lo que ella dice de sí misma (su **EDID**). En QEMU, la
  tarjeta lo deja en su tercera zona PCI: la medida que prefiere (se dice debajo:
  «La pantalla dice que prefiere 1280 x 800») y, de sus medidas de siempre, la
  más grande; no se ofrece nada más grande. En VirtualBox no hay EDID (su
  «pantalla» es la ventana, que muestra lo que sea), ni se puede pedir a la BIOS
  sin volver al modo real (más abajo);
- en el **núcleo**: los 16 MB de su ventana para la memoria de la pantalla
  (`GRÁFICOS_TABLAS`) y la memoria libre para el doble búfer y el tapiz nuevos.

El de ahora sale siempre, aunque no sea de la lista.

**2. Sin la VBE de Bochs (un PC de verdad): al arrancar.** El modo lo pone GRUB
con la VBE de la BIOS, que desde el modo protegido no se puede llamar. El cuadro
lo dice («Esta tarjeta no deja cambiarla en marcha: se guarda y se pone al
arrancar otra vez»), la lista lleva también **«A la medida»** (lo que el monitor
prefiera, `auto`: su EDID, que GRUB sí le pregunta a la BIOS), y el botón es
**«Guardar y reiniciar...»**: se apunta para el próximo arranque y sale «Al
arrancar otra vez, a 1024 x 768», con **«Reiniciar ahora»** y «Más tarde».

- **`\HISPA\PANTALLA.ENV`**: un bloque de variables de GRUB (1024 octetos, como
  `GRUBENV`, para que GRUB pueda escribir en él con `save_env`): `pantalla=`
  (`1024x768` o `auto`), `antes=` (la de antes, para volver) y `prueba=`. Va
  aparte de `GRUBENV` porque PAQUETES y ACTUALIZ escriben aquel entero (su
  `nuevo=`) y se lo llevarían por delante.
- **`GRUB.CFG` lo lee**: la primera vez que se guarda una medida, si `GRUB.CFG`
  no lo hace aún (los instalados con la 0.8), el escritorio le añade al final
  (GRUB lee el archivo entero antes de enseñar el menú, y la entrada usa
  `$modo` al arrancar):

  ```
  if [ -f /HISPA/PANTALLA.ENV ]; then
    load_env -f /HISPA/PANTALLA.ENV pantalla antes prueba
    if [ "$prueba" = 2 ]; then
      set pantalla="$antes"
      set antes=
      set prueba=0
      save_env -f /HISPA/PANTALLA.ENV pantalla antes prueba
    elif [ "$prueba" = 1 ]; then
      set prueba=2
      save_env -f /HISPA/PANTALLA.ENV prueba
    fi
    if [ "$pantalla" = auto ]; then
      set modo=auto
    elif [ -n "$pantalla" ]; then
      set modo="${pantalla}x32,${pantalla},${modo}"
    fi
  fi
  ```

  La **reserva de siempre** sigue detrás: si la BIOS no tiene esa medida (ni con
  32 bits ni con otros), GRUB pasa a la de `set modo=` (`800x600x32,800x600,auto`)
  y, al final, a `auto`: siempre arranca con algo que se ve.
- **A prueba, al arrancar**: «Guardar» deja `prueba=1`; GRUB, al arrancar con
  ella, la pone a `2`. El escritorio, al ver `1` o `2`, pregunta **«¿Se ve bien
  la pantalla?»** con los mismos 15 s: «Mantener» deja `prueba=0`; «Volver» o los
  15 s apuntan la de antes (`pantalla=antes`) y ofrecen reiniciar. Y si la
  pantalla se ha quedado a oscuras y se **reinicia a lo bruto**, GRUB ve
  `prueba=2` (nadie la ha dado por buena) y **vuelve solo a la de antes**.
- En un sistema instalado **con** la VBE de Bochs (VirtualBox), la medida
  guardada la pone GRUB al arrancar (con la tarjeta de QEMU y Bochs la pone su
  controlador `video_bochs`, cualquiera; con las de VirtualBox, por la VBE de la
  BIOS); y si la BIOS no la tiene (la VMSVGA de QEMU no da, por ejemplo, 1200 x
  800), GRUB pone otra y **el núcleo la cambia en marcha** al arrancar el
  escritorio.
- **Desde el CD o la memoria USB, sin instalar**, no hay dónde guardarla: la
  lista sale en gris, y para arrancar a la medida está la entrada **«a la medida
  de la pantalla»** del menú del CD.

![Sin la VBE de Bochs (-vga cirrus, como un PC de verdad): «Guardar y reiniciar...»](pentium/pantalla-guardar.png)

**¿Y la lista de modos de la BIOS?** GRUB deja en la información de multiboot
la de su VBE (`vbe_control_info`), pero solo trae **números** de modo (y un
puntero de modo real que puede apuntar a la memoria de trabajo de GRUB, ya
pisada): la medida de cada uno hay que pedírsela a la BIOS (`4F01h`), y eso no
se puede desde el modo protegido. Por eso, sin la VBE de Bochs, se ofrece la
lista de siempre y manda la reserva de GRUB.

**¿Cambiarla en marcha llamando a la VBE de la BIOS?** Evaluado, y **no se ha
hecho**. Hay dos maneras:

1. **Una tarea V86** (el modo virtual 8086 del procesador, lo que usaban X.org y
   los controladores VESA de los 90): hace falta el primer mega a la vista **del
   anillo 3** en ese espacio (la tabla de interrupciones de la página 0, la zona
   de datos de la BIOS, su EBDA y sus ROM de `C0000h` a `FFFFFh`: hoy están en la
   identidad del núcleo, sin el permiso del anillo 3), un **monitor** que atienda la
   protección general de `INT`, `PUSHF`, `POPF`, `CLI`, `STI` e `IRET` (con
   IOPL < 3) y el mapa de puertos del TSS (hoy no hay); y, sobre todo, una
   **entrada de interrupción propia** en ensamblador: al pasar de V86 al anillo 0
   el procesador deja `DS`, `ES`, `FS` y `GS` a 0, y las `interrupción función` de
   Castel cuentan con `DS` plano (no lo vuelven a cargar), así que la protección
   general, el fallo de página y las demás excepciones necesitarían su propia
   puerta para cuando vienen de V86.
2. **Un emulador de modo real** pequeño (como x86emu, el de X.org y `v86d` de
   Linux): sin trucos del procesador, pero son miles de líneas para emular todo
   lo de 16 bits (y de 32, que las VBIOS usan) y los puertos.

Las dos se pueden hacer, pero **lo que no se puede aquí es dejarlo robusto**: la
única VBIOS que se puede probar (la de QEMU, SeaVGABIOS) ya habla con la VBE de
Bochs, que se cambia sin BIOS; las de los PC de verdad (la Intel GMA del Toshiba
y del HP Mini, la de los Mac) hacen cada una lo suyo (llamadas a la BIOS del
sistema, al PCI BIOS, esperas con el reloj, instrucciones de 32 bits), y un fallo
ahí deja el equipo **colgado con la pantalla a oscuras**. Con GRUB, en cambio, el
peor caso es un reinicio y la vuelta sola a la de antes. Queda para más adelante,
como servicio aparte (al estilo de `ACPI.BIN`), cuando haya en qué probarlo; para
las Intel GMA, el arreglo de la sección 11 (decirle a la tubería la medida nueva
sin la BIOS) es lo que más rinde.

**Probado** (parte 17 de las pruebas, `SOLO=pantalla`): con QEMU `-kernel`
(-vga std: el modo lo pone el núcleo) la lista, «Probar...», «Mantener», el Bloc
de notas maximizado que se pone a la medida nueva y la vuelta sola a los 15 s;
el CD en un «pc» como VirtualBox con el modo de GRUB, con `-vga std` (como la
VBoxVGA) y con `-vga vmware` (la VMSVGA, `15AD:0405`), cambiado en marcha; e
instalado desde el CD con `-vga cirrus` (sin la VBE de Bochs, como un PC de
verdad): guardar, reiniciar, la prueba al arrancar con «Mantener», y otra que
no se da por buena y que GRUB deshace sola al reiniciar a lo bruto. Y,
instalado con `-vga std`, «Mantener» que se guarda; y con `-vga vmware`, 1200 x
800 (que su BIOS no da) puesta por el núcleo al arrancar.

### La pantalla, por su EDID; y la memoria USB (21/11)

Lo que dijo Carlos con el **HP Mini 5103** de verdad (GMA 3150, panel de
1024 x 600): Configuración ofrecía **1920 de ancho**, y «ponga lo que ponga, se
queda en 1024 x 600». Lo primero, porque sin la VBE de Bochs no se miraba lo
que puede la pantalla; lo segundo, porque arrancaba **de la memoria USB**, y
desde ella la lista no hacía nada (sin decir por qué).

**Lo que dice la pantalla** (`edid.cas`, nuevo): su **EDID**, una vez, al poner
el escritorio:

1. en QEMU, de su tarjeta (la tercera zona PCI de `1234:1111`);
2. en las **Intel** (GMA 950/945, **GMA 3150** de los Atom N450/N455/N550, GMA
   X3100/4500 y HD Graphics), por el **DDC** de la pantalla (I2C, dirección 50h)
   con el **GMBUS** de la tarjeta (sus registros GMBUS0 a GMBUS3, como los
   cuenta la documentación pública de Intel, «IHD-OS»): primero las patillas
   del panel (LVDS, los portátiles) y luego las del VGA. En `5100h` de su zona
   de registros hasta las GMA 4500; en `C5100h` desde las HD Graphics. Se lee
   con un ciclo «con índice» desde el octeto 0, de cuatro en cuatro, con un
   tope de espera en cada paso, y se comprueba la cabecera y la suma. Los paneles
   **eDP** (Bay Trail, como el Acer One 10, y muchos de Haswell en adelante) no
   lo dan por ahí sino por el canal AUX de DisplayPort: no se mira. **Sin
   probar aún en un Intel de verdad** (QEMU no tiene esa tarjeta): lo dirá el
   registro del arranque del HP Mini.

De él: la **nativa** (su primera medida detallada), el **nombre** del monitor
(su descriptor `FCh`) y lo más grande que sabe mostrar (en un panel o un monitor
digital, la nativa; en uno analógico, lo más grande de sus medidas).

**La lista** (`prepara_modos()`), con eso:

- **con EDID**: nada mayor que lo que puede la pantalla, y la nativa marcada
  como **recomendada** («1024 x 600 *» y, debajo, «La de la pantalla
  (recomendada): 1024 x 600.»), aunque no esté en la lista de siempre;
- **sin EDID, pero sabiendo la nativa**: si se ha arrancado **«a la medida de la
  pantalla»** (la entrada del menú, que ahora le dice al núcleo `amedida`, o
  `PANTALLA.ENV` con `auto`), la que puso GRUB es la de la pantalla (la eligió
  él por su EDID, que GRUB sí le pide a la BIOS). Se apunta en `PANTALLA.ENV`
  (`nativa=`) para los arranques siguientes;
- **sin saber nada, en un PC de verdad**: nada mayor que la de ahora («No se
  sabe su medida: nada mayor que la de ahora»), y «A la medida» para que la
  elija GRUB;
- en una **máquina virtual** sin EDID (VirtualBox), sin tope: su pantalla es
  una ventana, y «Probar...» vuelve sola a los 15 s;
- nunca se elige de por sí nada mayor: la elegida al abrir es la de ahora.

**La memoria USB** (`usb.sh`): su menú lee `\PANTALLA.ENV` (en su raíz) igual
que el del disco instalado, y lo usa la **primera entrada** (dice antes de
arrancar a qué medida va); «Guardar y reiniciar...» lo escribe ahí (se arranca
con `escritura=usb`). Las memorias hechas antes del 21/11 no lo traen: el
cuadro lo dice. Y cuando no se puede guardar, al pulsar una medida se dice
**por qué** (el CD es de solo lectura; sin permiso de escritura; una memoria de
antes; sin instalar).

**Si la BIOS no da la pedida**, GRUB pone otra de la reserva sin decir nada; el
núcleo, al arrancar, compara: «**Este equipo no permite 1600 x 900: se queda en
800 x 600.**», en un aviso, y `PANTALLA.ENV` pasa a la que hay (si estaba a
prueba, a la de antes). Con la VBE de Bochs, la pone él.

**El registro del arranque**: todo lo de la pantalla (con qué medida ha
arrancado, el EDID o que no lo hay, lo que pide `PANTALLA.ENV`, lo que se elige,
la prueba y si no se permite) va a `ARRANQUE.TXT` de la unidad del sistema: en
la memoria USB (con `registro`, como siempre) y en el disco instalado
(`C:\ARRANQUE.TXT`).

**El Administrador de dispositivos** enseña, en Pantalla, colgado de la
tarjeta, el **monitor** con su nombre y para qué medida está hecho («Monitor:
QEMU Monitor», «hecho para 1024 x 600 (EDID: la tarjeta de QEMU)»): lo que ya
se leyó al arrancar (la llamada 155, de solo lectura, como siempre).

**Lo que no se ha hecho**: el `_DDC` de ACPI (el EDID que algunas BIOS dan por
ACPI, sobre todo de paneles eDP): pide que `ACPI.BIN` evalúe un método más y lo
pase al núcleo por una llamada de servicio; queda para la próxima si el GMBUS no
basta en algún equipo.

**Probado** (parte 17, `SOLO=pantalla`): QEMU con `-device VGA,xres=1024,yres=600`
(la lista: 800 x 600 y 1024 x 600 recomendada; el monitor en el Administrador
de dispositivos), con `xres=1366,yres=768` y con `edid=off`; la memoria USB con
`-vga cirrus` (sin VBE de Bochs ni EDID, como el HP Mini): «A la medida»
guardada en `X:\PANTALLA.ENV`, la prueba al arrancar, y 1600 x 900 (que cirrus
no da) dicho en un aviso y en `X:\ARRANQUE.TXT`; y el disco instalado con
cirrus, con la nativa apuntada.

### Lo que falta

Escribir **nombres largos** (el explorador ya hace carpetas, cambia
nombres y deja accesos de documentos en el tapiz, pero en 8+3); arrastrar
de una ventana del explorador a otra y desde otros programas; ocultar el
dock solo (que salga al acercarse); «Nueva carpeta» en el tapiz; la barra de
desplazamiento en los programas de Castel (la **rueda del ratón** ya llega,
desde la 0.8.3: `EV_RUEDA`, sección 14 ter; la usa el Navegador);
que la Consola cambie sus filas y columnas con la ventana, y guarde lo que ha
pasado hacia arriba; menús que se abren con Alt y submenús; letras de otros
tamaños y de ancho variable; el ajuste del doble clic; y que el tapiz pueda ser
una imagen del disco.

### La oficina de Hispa-386, dentro: HVPRUN

| | |
|---|---|
| ![El menú Inicio con el grupo «Oficina»](pentium/oficina-menu.png) | ![Facturas: una factura nueva](pentium/oficina-facturas.png) |
| ![Pluma, con lo guardado](pentium/oficina-pluma.png) | ![Cuentas: una suma con una fórmula](pentium/oficina-cuentas.png) |
| ![Mirador, abierto desde Mi equipo](pentium/oficina-mirador.png) | ![El cuadro de un programa de Ventanas, dentro de su ventana](pentium/oficina-dialogo.png) |

Los programas de la **oficina de Hispa-386** (Facturas, Pluma, Cuentas y
Mirador: módulos `.HVP` de Hispa Ventanas) corren en el escritorio de
Hispa-Pentium **sin tocarles una línea**: son los mismos archivos que en
Hispa-386, hechos con `tools/mkhvp.py` de `programas/*.asm`. Los abre
**`HVPRUN.BIN`** (`castel/nucleo32/hvprun/`), un programa del anillo 3 (cabecera
`HPU3`) escrito en NASM:

```
HVPRUN \OFICINA\FACTURAS.HVP [ARCHIVO]
```

- **Lo de arriba es Hispa Ventanas**: el gestor de ventanas, los mensajes y las
  tareas cooperativas, los controles (botones, cuadros de texto, listas, barras
  de desplazamiento), los menús, los menús contextuales, los cuadros de diálogo
  (también el de elegir archivo) y el dibujo (`ventanas/gestor.inc`,
  `nucleo.inc`, `controles.inc`, `menus.inc`, `contexto.inc`, `dialogos.inc`,
  `tamano.inc`, `dc.inc`, `gdi.inc`...) **se reensamblan tal cual**: son de 32
  bits plano y no tocan el hardware. `ventanas/` no se ha tocado.
- **Lo de debajo es de Hispa-Pentium** (`pent.inc`, `ppantalla.inc`,
  `pdos.inc`, `pfaltan.inc`): la «pantalla» de Ventanas es una superficie de 8
  bits del tamaño de lo de dentro de **una ventana de Hispa-Pentium**; lo que
  cambia se pasa a 32 bits con la paleta de Ventanas y se le da al núcleo como
  un mapa de puntos (llamada 34). El ratón (con el doble clic que cuenta el
  núcleo) y las teclas llegan como sucesos (35); los archivos `dos_*`, por las
  llamadas 7-9 y 18-26; buscar archivos (`INT 21h`, 4Eh y 4Fh) abre la carpeta
  y la lee entrada a entrada (12); la fecha y la hora, de la llamada 15; la
  memoria (`mem_bloque` y el montón de Ventanas), de la 17; el reloj de la BIOS
  (18,2 tics por segundo), de los tics del núcleo.
- **La ventana principal** del programa ocupa esa ventana entera: su marco y su
  título de Ventanas quedan fuera (el título lo pone Hispa-Pentium, y cambia
  cuando el programa lo cambia: «Pluma - carta.PLU»); su barra de menús sí se
  ve. Al estirar o maximizar la ventana de Hispa-Pentium, el programa recibe
  `WM_SIZE` y se recoloca. Los **cuadros de diálogo y los menús** salen dentro de
  la ventana, con el aire de Hispa Ventanas. La ventana nace **en el centro**
  (la llamada 80, nueva) y del tamaño que el programa pide según la pantalla.
- **El portapapeles** de Ventanas se pone al día con el del sistema (llamada
  40) al entrar en la ventana, al salir de ella y al acabar: lo copiado en
  Pluma se pega en el Bloc de notas, y al revés.
- El **botón de cerrar** es un `WM_CLOSE` para el programa (Pluma pregunta si
  hay cambios sin guardar); con un cuadro abierto encima, lo cierra a él.
- Lo que el programa pide de modo real (`rm_interrup`): de `INT 21h`, 0Eh,
  19h, 1Ah, 2Ah, 2Ch, 36h, 39h-3Bh, 3Ch-42h, 4408h, 47h, 4Eh, 4Fh y 56h. La
  **impresora** aún no: `INT 11h` dice que no hay puerto paralelo, y Facturas y
  Pluma lo avisan. Lo demás contesta «función no válida» y lo dice por el
  puerto serie (o el terminal), para saber qué falta.

En el **menú Inicio**, el grupo **«Oficina»** (debajo de los programas) los
abre; **Mi equipo** abre con HVPRUN los `.HVP`, los documentos de Pluma
(`.PLU`), las hojas de Cuentas (`.HOJ`) y las imágenes (`.BMP`, `.PCX`, `.GIF`,
`.PNG`, `.JPG`, `.TGA`, `.ICO`, `.PPM`, con Mirador). En el disco van
`\HVPRUN.BIN` y la carpeta `\OFICINA` (los `.HVP`, `TIPOS.DAT`, sus otros
tamaños y `DICCIO.DAT`): los pone `nucleo32/hvprun/hacer.sh`, y de ahí `usb.sh` (la
memoria USB) y `disco.sh IMAGEN 16 oficina`. Facturas guarda sus datos al lado
de su módulo (`\OFICINA\FACTURAS.DAT`), y Datos su base de siempre
(`\OFICINA\DATOS.BDD`). Desde la oficina 1.1 van también Datos, el Lector,
Publicaciones, Presentaciones y Pintura: el apartado siguiente.

Los **emuladores** que corren con HVPRUN (Hispa-Snes e Hispa-Drive) están en
`\JUEGOS` de la memoria USB y se abren desde Mi equipo: notan que están en
HVPRUN porque `aj_leer AJ_TXT_VERSION` da 0 y entonces usan el reloj fino
(`aj_leer 20`) y no tocan puertos (docs/HISPADRIVE.md).

Lo que falta: imprimir; la forma del cursor que pide el programa (la flecha
es siempre la del sistema); que cada cuadro de diálogo sea una ventana de
Hispa-Pentium aparte; y abrir otros programas desde uno de Ventanas
(`prog_abrir`). (El sonido llegó con hvprun 0.9; Alt+letra, la rueda y los
otros cuatro de la oficina, con la 0.10: abajo.)

### La oficina 1.1 entera (rama pentium-oficina, «(OFICINA2)»)

| | |
|---|---|
| ![Todos los programas > Oficina, con los ocho](pentium/oficina/ofi1.png) | ![Datos: un socio con eñe, tildes y euro](pentium/oficina/ofd2.png) |
| ![El Lector con un PDF de Mi equipo](pentium/oficina/ofl1.png) | ![Publicaciones maximizada](pentium/oficina/ofp2.png) |
| ![Presentaciones: el título con los tipos de 48 puntos](pentium/oficina/ofr1.png) | ![Una ruta larga, con el título acortado](pentium/oficina/ofg2.png) |
| ![«Editar con Pintura» de un PCX de 16 colores](pentium/oficina/ofn5.png) | ![Guardar en \HISPA: no se puede, y lo dice](pentium/oficina/ofr2.png) |

Los cuatro que faltaban de la oficina de Hispa-386 y Pintura corren ya en
HVPRUN, comprobados uno por uno en QEMU (abrir, escribir, guardar, cerrar y
volver a abrir; la parte 40 de las pruebas):

- **Datos** (`DATOS.HVP`, tipo Access): bases `.BDD` con sus tablas, la
  rejilla y la ficha. Su base de siempre, `DATOS.BDD`, va al lado del programa
  (`\OFICINA`, fuera de la zona protegida).
- **El Lector** (`LECTOR.HVP`): los PDF, con la rueda, Av Pág, buscar, copiar
  el texto de la página y «Guardar el texto de la página» (`.TXT`).
- **Publicaciones** (`PUBLICA.HVP`, tipo Publisher, `.PUB`) y
  **Presentaciones** (`PRESENTA.HVP`, tipo PowerPoint, `.PRE`), con los
  tipos de letra de la oficina en todos sus tamaños: el paquete `oficina` no
  llevaba `TIPOS12.DAT`, `TIPOS24.DAT` ni `TIPOS32.DAT`, y lo de 9, 18, 24, 36 y
  48 puntos salía con la letra «Hispa» a escala; ahora van (unos 500 K más).
- **Pintura** (`PINTURA.HVP`, el paquete aparte `pintura`, tipo Multimedia,
  como el Mirador: es de imágenes, y así se puede quitar sin quitar la
  oficina; se instala de serie, como en Hispa-386 y en Windows). Guarda en BMP;
  **ahora lee también PCX** (un plano de 8 bits con la paleta del final o
  grises, color verdadero en tres planos, blanco y negro, y 16 colores en
  planos o en un plano de 2 o 4 bits; con RLE o sin comprimir), para
  «Editar» los PCX: lo abierto se guarda al lado como `.BMP` (el PCX no se
  pisa). En Hispa-386 sigue igual (su prueba, `tests/run_pintura_tests.sh`).

**El menú Inicio** (`inicio.cas`, «(OFICINA2)»): en Todos los programas >
Oficina, Datos, Lector de PDF, Publicaciones y Presentaciones (y Pintura en
Multimedia) **si está su `.HVP`** (una oficina 1.0 no los enseña), fuera de
los más usados de salida (salen cuando se usan; los cuatro de siempre no
cambian de sitio). **Cada uno con su icono, el de su `.HVP`** (32 x 32 a 4
bits, desde el octeto 64, con los 16 colores de Hispa Ventanas; se lee una vez;
si no se puede, la hoja con su letra). **Con el Mirador de Pentium**
(el paquete `mirador`: un acceso a `MIRADOR.BIN`), **el Mirador de la oficina
no sale** (ni en el menú ni en «Abrir con...»): no dos Miradores; el `.HVP`
sigue en el paquete para los sistemas sin el de Pentium.

**Mi equipo** (`exoper.cas` y `uequipo.cas`, «(OFICINA2)»): `.BDD` con Datos,
`.PUB` con Publicaciones, `.PRE` con Presentaciones y **`.PDF` con Hispa-PDF si
está instalado** (`\HISPA\HISPAPDF.BIN`) **y, si no, con el Lector**. Un
`ASOCIA.TXT` de antes (sin esas clases) usa las de siempre para lo que no
dice; y si el `.HVP` de una clase no está (una oficina de antes), es como si no
hubiera nada («Abrir con...»). En el menú del botón secundario de un `.BMP` o
un `.PCX`, **«Editar con Pintura»** (si está; «Abrir» sigue siendo el Mirador,
el nativo si está). En «Abrir con...», los de la oficina 1.1 que estén.

**HVPRUN 0.10** (`nucleo32/hvprun/poficina.inc`, y dos líneas en
`ppantalla.inc` y `hvprun.asm`), lo que les faltaba:

- **La rueda del ratón**: el suceso 13 de Hispa-Pentium no lo atendía; ahora
  llega a Ventanas (`ges_rueda`, `WM_MOUSEWHEEL` a la ventana de debajo).
- **Alt+letra** abre el menú que la tiene marcada: Hispa-Pentium da
  `TECLA_ALT` + la letra (0x180...) y HVPRUN lo pasaba como un código que
  Ventanas no conocía; ahora llega como en DOS (AL = 0, AH = el código de la
  tecla).
- **Los títulos largos**: el núcleo no acepta uno de 64 letras o más
  (`MAX_TÍTULO`): con un documento de una ruta larga el título no cambiaba y,
  si el primero ya era largo, **la ventana ni se hacía**. Ahora se acorta:
  «Presentaciones - ...\ASOCIACI\FIESTAS\2026\PROGRAMA\FIESTA.PRE» (el nombre
  del programa, «...» y el final de la ruta, desde una «\»).
- **El programa, en la unidad del sistema**: Mi equipo abre un documento de
  otra unidad (una memoria USB, `D:\CARTA.PLU`) con la unidad de trabajo en
  la suya, y `\OFICINA\PLUMA.HVP` se buscaba en `D:`. Si no está donde se dice
  (y se ha dado sin letra), se busca en la del sistema.
- **Dónde se trabaja** (lo que enseñan Abrir y Guardar como, y donde va lo
  que se guarda sin ruta): con un documento, su carpeta; sin él, **los
  documentos del usuario**: con usuarios (la llamada 200 de la rama
  `usuarios`: la ficha que es la suya), `\USUARIOS\<SU CARPETA>\DOCUMENT`; sin
  ellos, `\DOCUMENT` si está; si no, la de siempre (la raíz). Nunca `\HISPA`:
  ahí el núcleo no deja escribir a ningún programa de la oficina («acceso
  denegado», y el programa lo dice: «No se ha podido guardar...»).

**En los programas** («(OFICINA2)», sin cambiar nada en Hispa-386 más que
esto): tras un «Guardar como» que no se puede (en `\HISPA`, o un disco
lleno), Pluma, Cuentas, Publicaciones, Presentaciones y Pintura se quedaban
con ese nombre, y Ctrl+G volvía a fallar sin preguntar; ahora vuelven al
nombre de antes y Guardar pregunta otra vez dónde (`programas/pluma.asm`,
`cuentas/archivo.inc`, `comun/lamina_ed.inc`, `pintura.asm`). Sus pruebas de
Hispa-386 siguen pasando (`tests/run_pintura_tests.sh`, `run_pluma_tests.sh`,
`run_cuentas_tests.sh`, `run_publica_tests.sh`, `run_presenta_tests.sh`).

Comprobado también: el teclado español (tildes, ñ y el euro con Alt Gr+E),
el portapapeles con el Bloc de notas (Ctrl+C en Datos o en el Lector, Ctrl+V
en el Bloc), maximizar (Publicaciones se recoloca), y una ruta de 57 letras
(`C:\USUARIOS\CARLOSSA\DOCUMENT\ASOCIACI\FIESTAS\2026\PROGRAMA`): abrir de
ahí, guardar y «Guardar como» a esa misma carpeta.

**Los paquetes**: `oficina` 1.1 (los ocho `.HVP` con `TIPOS12/24/32.DAT`;
necesita hvprun >= 0.10), `pintura` 1.0 (`\OFICINA\PINTURA.HVP`, del sistema,
tipo multimedia) y `hvprun` 0.10. El menú y las clases nuevas son del núcleo
(`inicio.cas`) y de Mi equipo (`exoper.cas`, `uequipo.cas`): llegan con la
base y el paquete `equipo` que salgan con esta rama; sin ellos, los programas
nuevos se abren igual desde Mi equipo (dos clics en su `.HVP`).

**Probarlo**: `SOLO=oficina ./pruebas.sh` (la parte 40, `castel/pruebas_oficina.sh`;
con `OFICINA_CAPTURAS=carpeta`, deja sus capturas en PNG). Las muestras se
hacen ahí: `nucleo32/hvprun/muestras/haz_imagenes.py` (BMP y tres PCX) y
`nucleo32/pdf/pruebas/haz_pdf.py` (el PDF).

## 11. En un PC de verdad: GRUB, la memoria USB y el USB

`nucleo32/usb.sh IMAGEN` hace la imagen de una **memoria USB** (64 MB, FAT16,
arranque BIOS con GRUB) para probar Hispa-Pentium en un PC: se graba tal cual en la
memoria y se arranca de ella. (Necesita ser root, `parted`, `dosfstools` y
`grub-pc-bin`.) El menú de GRUB (la 0.7):

| Entrada | Qué arranca | El modo |
|---|---|---|
| el escritorio (800 x 600) | `ESCRIT8.BIN escritorio escritura=usb unidad=X registro` | el de su cabecera |
| el escritorio **a la medida de la pantalla** | lo mismo | `set gfxpayload=auto`: el que el panel dice que prefiere |
| el escritorio (1024 x 600) | `ESCRIT6.BIN` con lo mismo | el de su cabecera |
| el escritorio (1366 x 768) | `ESCRIT13.BIN` con lo mismo | el de su cabecera |
| el escritorio (1024 x 768) | `ESCRIT10.BIN` con lo mismo | el de su cabecera |
| el escritorio **sin tocar el USB ni los discos** (como la 0.5) | `ESCRIT8.BIN escritorio sindisco sinusb` | el de su cabecera |
| ver los modos de vídeo que da la BIOS | la orden `videoinfo` de GRUB | — |
| el intérprete de órdenes (modo texto) | `SEMILLA.BIN ordenes escritura=usb unidad=X registro` | texto |
| la consola del núcleo (modo texto) | `SEMILLA.BIN escritura=usb unidad=X registro` | texto |
| **Instalar Hispa-Pentium en el disco duro** (desde la 0.7) | `SEMILLA.BIN instalar unidad=M`, con todo lo que se instala como módulos (sección 12) | texto |

- **La memoria de arranque es la unidad X:**, la del sistema (`unidad=X`): desde
  la 0.6 el núcleo la lee él, con su USB (más abajo). De ella se cargan el
  intérprete, el Bloc de notas, la Consola y Mi equipo, y **en ella se puede
  guardar** (`escritura=usb`): el Bloc de notas deja ahí sus textos.
- **Los discos de dentro del PC se ven, pero no se tocan**: el núcleo busca los
  IDE y los SATA y monta sus volúmenes FAT como `C:`, `D:`... de **solo
  lectura** (`escritura=usb` da permiso solo a las memorias USB: sección 7). Mi
  equipo los enseña; un disco sin FAT (NTFS, ext4...) sale como disco que no se
  puede leer.
- **Los programas vienen también como módulos**, por si el USB de un equipo no
  se deja: GRUB carga con el núcleo `ORDENES.BIN`, `BLOC.BIN`, `CONSOLA.BIN`,
  `EQUIPO.BIN`, `HOLA.BIN`, `ECO.BIN`, `PRUEBA.BIN`, `BUCLE.BIN` y `LEEME.TXT`, que
  hacen de **unidad M: en memoria** (sección 7). Si no hay X:, la del sistema es
  ella, y entonces no se puede guardar nada (el Bloc de notas lo dice).
- **`registro`**: lo que el núcleo encuentra al arrancar (los discos, las
  controladoras USB y cada aparato, las unidades) queda en **`X:\ARRANQUE.TXT`**
  y, al medio minuto, cómo van el teclado y el ratón USB (sección 7).
  Es para poder verlo luego desde otro equipo: con el escritorio en marcha no se
  ve la pantalla de texto del núcleo. (La última entrada, la consola del núcleo
  en modo texto, lo enseña en la pantalla.)
- **Si con lo nuevo un equipo no arranca** (se queda parado al tomar el USB, o
  al mirar los discos), la entrada «sin tocar el USB ni los discos» arranca como
  la 0.5: `sinusb` y `sindisco`, con los programas de la unidad M:.
- **El modo gráfico, de GRUB.** En un PC de verdad no está la tarjeta de QEMU: el
  modo lo tiene que poner el cargador antes de entrar en el núcleo (con la VBE de
  la BIOS, que desde el modo protegido ya no se puede llamar). Multiboot lo prevé:
  el núcleo lo pide en su **cabecera** (la bandera de vídeo y el ancho, el alto y
  los bits que prefiere). El compilador de Castel deja en la cabecera el sitio
  para ello, a cero (CASTEL32.md §8), y **`nucleo32/modo_grafico.py NUCLEO.BIN
  SALIDA.BIN [ANCHO ALTO [BITS]]`** hace una copia del núcleo que lo pide: los
  `ESCRIT*.BIN` son eso. GRUB pone el modo y le dice al núcleo dónde está la
  memoria de la pantalla; el escritorio arranca en él, **con la medida que le
  den**. El núcleo sin tocar (`SEMILLA.BIN`) pide lo de siempre, modo texto: con él
  van QEMU con `-kernel` y las dos entradas de texto.
- **La medida de la pantalla.** Al cargar el núcleo, GRUB apunta lo que pide su
  cabecera en su variable `gfxpayload`, así: `ANCHOxALTOxBITS,ANCHOxALTO,auto`. Si
  la BIOS no tiene ese modo, prueba el mismo con otros bits y, si tampoco,
  **`auto`**: el que la pantalla dice que prefiere (GRUB se lo pregunta al panel:
  su EDID), y si no lo sabe, el que le parece (800 x 600, en lo probado). La
  entrada «a la medida de la pantalla» pone `gfxpayload=auto` después de cargar
  el núcleo: lo que diga el panel. En las dos, GRUB solo puede poner **modos que
  la BIOS dé por VBE**.
- **Si la BIOS no da el modo del panel.** Pasa: hay BIOS de portátil (las de los
  Intel de los netbooks, sobre todo) que por VBE solo dan los modos «de siempre»
  (640 x 480, 800 x 600, 1024 x 768) y no el de su propio panel (1024 x 600,
  1366 x 768). La entrada **«Ver los modos de vídeo que da la BIOS»** lo dice:
  enseña la lista (página a página: una tecla para seguir) y, al final, el que
  prefiere el panel. Entonces:
  1. si el modo del panel **está en la lista**, van las entradas «a la medida» y
     la de su tamaño;
  2. si **no está**, GRUB pone otro y el escritorio sale en él: a 800 x 600 se ve
     bien (el panel lo estira, o lo deja con bandas a los lados); a 1024 x 768 en
     un panel de 600 de alto, aplastado;
  3. el arreglo de verdad, **para más adelante**: que el núcleo ponga él la
     medida del panel hablando con la tarjeta, sin la BIOS. En las Intel (GMA)
     no hace falta un controlador entero: la BIOS ya ha dejado el panel encendido
     con sus tiempos, y basta con apagar el «ajuste al panel», decirle al plano y
     a la tubería la medida nueva (los registros `PIPESRC`, `DSPSIZE`,
     `DSPSTRIDE` y `PFIT_CONTROL`) y leer la medida del panel de sus tiempos. Es
     lo que hacían en su día los parches de «resolución» para estas tarjetas.
- **Probado en QEMU** arrancando la imagen como una memoria USB (`-device qemu-xhci
  -device usb-storage`): GRUB, el modo puesto por él (800 x 600 y 1024 x 600; el
  de 1366 x 768 no lo tiene la BIOS de QEMU, y sale el que GRUB elige: así se
  prueba también ese camino) y el escritorio con sus programas.
- **Probado en un PC de verdad** (19/11/2026): un **Toshiba NB250** (Atom N455,
  pantalla de 1024 x 600, panel táctil Synaptics PS/2), con la 0.4 a 800 x 600:
  arranca deprisa, el escritorio sale bien, y el ratón (botón principal y
  movimiento) y el teclado van. Y un **MacBook Air de 2012** (sin 8042: el
  teclado y el panel son USB), con la 0.5: el escritorio se ve, pero ni el
  teclado ni el panel responden; para él (y para todos los PC sin teclado ni
  ratón PS/2) es el USB de la 0.6, que **en un PC de verdad está por probar**.
  Hace falta, además, una VBE con modos de 32, 24 o 16 bits.
- **Sin GRUB**, otro camino para más adelante: un cargador propio de 16 bits que
  pida el modo a la VBE (`int 10h`, `4F02h`) antes de pasar a modo protegido y
  deje al núcleo la misma información.

### El USB

Desde la 0.6 el núcleo tiene su USB, escrito en Castel (con lo aprendido en
HSPUSB, el USB de Hispa-DOS, que está en ensamblador de 16 bits: `drivers/hspusb.asm`
y `docs/USB.md`). Lo enchufado se enumera **al arrancar** y **sin interrupciones** (las
controladoras se miran); lo que se enchufa y se desenchufa después, desde la
0.8, lo atiende `usbcal.cas` (más abajo, «El USB en caliente»):

1. **Las controladoras** (`usb.cas`): se buscan en el bus PCI (clase 0x0C,
   subclase 0x03) las **xHCI** (interfaz 0x30), las **EHCI** (0x20) y las
   **UHCI** (0x00), por ese orden, se le
   **quitan a la BIOS** (el «traspaso»: «es del sistema», esperar a que la suelte
   y apagar sus SMI; en el EHCI se hace siempre, que hay BIOS —la de los Mac— que
   lo usan sin decir que es suyo), se reinician y se ponen en marcha. Hasta
   entonces la BIOS imitaba con ellas un teclado PS/2; desde entonces, el teclado
   y el ratón USB los lleva el núcleo.
2. **xHCI** (`xhci.cas`), el de los PC de 2012 en adelante: la tabla de contextos
   (con las páginas «de borrador» que pida la controladora), el anillo de órdenes
   y el de sucesos; por cada aparato, su ranura, su contexto y un anillo de
   transferencias por extremo. La controladora da ella las direcciones y lleva
   las transacciones partidas; el núcleo le dice de cada aparato su velocidad, su
   **cadena de ruta** (por qué puerto de cada concentrador se llega a él) y, si
   es de USB 1.x detrás de un concentrador de alta velocidad, su traductor.
   Contextos de 32 o de 64 octetos, puertos de USB 2 y de USB 3.
3. **EHCI** (`ehci.cas`), el de los equipos de 2002 a 2012: la lista asíncrona
   (una cola de trabajo para control y «a granel», que se rellena en cada
   transferencia) y la **lista periódica** con las tuberías de interrupción. Los
   aparatos de USB 1.x **detrás de un concentrador de alta velocidad** (el
   teclado y el panel de un MacBook cuelgan así de su EHCI) van con
   **transacciones partidas**: la cola lleva la dirección y el puerto del
   concentrador y, en las tuberías, se pregunta en la microtrama 0 y se recoge
   en las 2, 3 y 4. Lo que hay en un puerto de la controladora y no es de alta
   velocidad se cede a la controladora compañera (UHCI), como manda la norma.
   **UHCI** (`uhci.cas`), las compañeras de un EHCI (a ellas van a parar los
   teclados y ratones enchufados a un PC de 2002 a 2010: el Toshiba NB250 y el
   HP Mini tienen cuatro) y las únicas de los PC de antes: sus registros son
   puertos de E/S; la lista de 1024 tramas apunta toda a la cadena de las
   tuberías de interrupción y, detrás, a la cola de trabajo. Cada paquete es
   un descriptor (TD), y la alternancia la lleva el núcleo; si los datos llegan
   cortos, se salta al estado a mano. A la BIOS se le quita apagando su
   imitación de teclado (el registro `LEGSUP`).
4. **Enumerar** (`usb.cas`): a cada aparato se le reinicia el puerto, se le da
   dirección, se leen sus descriptores (quién es, sus interfaces y sus extremos)
   y se le pone su configuración. Un **concentrador** se enciende puerto a puerto
   y se sigue por lo que cuelgue de él (hasta cinco en fila). Lo que no se deja
   se apunta (en qué paso se quedó) y se dice.
5. **Teclado** (`usbhid.cas`): el protocolo de arranque (ocho octetos: los
   modificadores y hasta seis teclas). Comparando cada informe con el anterior
   se sabe qué se ha pulsado y qué se ha soltado, y eso se le da a `consola.cas`
   **con los mismos códigos que da un teclado PS/2**: el teclado español, los
   acentos con tecla muerta, Alt Gr, Ctrl+C y las flechas son los mismos. La
   repetición de la tecla que se deja pulsada se hace aquí (medio segundo, y
   luego 25 por segundo). En los teclados de Apple con distribución europea se
   deshace el cambio de dos teclas (la de la izquierda del 1 y la de al lado de
   Mayús), como hacen los demás sistemas.
6. **Ratón y panel táctil**: el protocolo de arranque si la interfaz lo tiene
   (botones, X e Y en los tres primeros octetos); si no, se lee su **descriptor
   de informe** y se busca en él dónde van los botones y los ejes X e Y
   relativos, con su identificador de informe (y, al arrancar, se dicen los
   octetos de ese descriptor, para tenerlos). El panel de un MacBook, recién
   encendido, es un ratón de estos (movimiento y el clic físico; tocar para
   pulsar y los gestos son de su modo multitáctil, que no se usa). Una tarea del
   núcleo mira las tuberías cada centésima de segundo.
7. **Memorias** (`usbalm.cas`): la clase «almacenamiento» con el transporte
   «solo a granel» y órdenes SCSI. Cada orden es un envoltorio de 31 octetos
   (CBW), los datos y un estado de 13 (CSW): `INQUIRY`, `TEST UNIT READY`,
   `READ CAPACITY (10)`, `READ (10)`, `WRITE (10)` y `SYNCHRONIZE CACHE`;
   `REQUEST SENSE` cuando una falla, quitar la parada del extremo y el reinicio
   de la clase si se atasca. Ocho sectores por orden. La memoria es un disco
   más de `discos.cas`, y su FAT, la unidad `X:`.

### El USB en caliente (desde la 0.8)

Lo que se enchufa y se desenchufa con el equipo en marcha lo atiende
`usbcal.cas`: una tarea del núcleo, **`usb-caliente`**, mira **cada medio
segundo** los puertos de las controladoras (sus registros: el aviso de «ha
cambiado lo enchufado», que se borra al mirarlo) y **cada segundo** los de los
concentradores (la petición de su estado). Sin interrupciones, como lo demás.

- **Se enchufa algo**: se esperan 100 ms a que se asiente, se reinicia el
  puerto y se enumera como al arrancar (un EHCI cede a su compañera lo que no
  es de alta velocidad, y es ella la que lo ve). Un **teclado** o un **ratón**
  funcionan al momento (la tarea que los atiende se pone en marcha con el
  primero); un **concentrador**, con todo lo que lleve colgado; una
  **memoria** es un disco más y cada volumen FAT suyo, una unidad con **la
  primera letra libre desde la W: hacia abajo**. Las direcciones USB, las
  fichas de los aparatos, las tuberías y los sitios en las tablas de discos y
  unidades se reutilizan.
- **Se desenchufa algo**: el aparato (y lo que cuelgue de él) queda **marcado
  como ido** y lo que se le esté pidiendo falla en el acto, sin esperar a que
  se pase el tiempo. Un teclado **suelta las teclas** que tenía pulsadas (y
  deja de repetir) y un ratón, sus botones: nada se queda apretado. Las
  unidades de una memoria dejan de estar; **los archivos abiertos en ellas dan
  error** («el disco falla») hasta que el programa los cierre, y el programa
  sigue; quien trabajaba en esa unidad pasa a la del sistema. Luego se quita:
  sus tuberías salen de la lista periódica (EHCI, UHCI), en el xHCI se
  deshabilita su ranura y se sueltan las páginas de su contexto y sus anillos,
  y su dirección queda libre. Si se va **la memoria del sistema**, la unidad
  del sistema pasa a ser M: (los programas que trajo GRUB); si vuelve, vuelve
  a ser X:.
- **Quitar con seguridad** (la llamada 130): **en Mi equipo** (botón
  secundario sobre la unidad: «Abrir | Quitar con seguridad»), **en la bandeja
  del escritorio** (el icono de la memoria, que sale con una enchufada: un clic,
  y «Quitar con seguridad W:» por cada una) y con la orden **`quitar W`** de la
  consola del núcleo. Lo pendiente va a la memoria (las entradas de los
  archivos abiertos para escribir, la FAT y, en FAT32, la cuenta de libres), se
  le dice que lo asiente (SYNCHRONIZE CACHE) y que se pare (START STOP UNIT), y
  sus unidades dejan de estar: «**Ya puede quitar la memoria W:**». **La memoria
  de la que corre el sistema no se deja quitar**: «X: es la memoria del sistema:
  no se puede quitar» (en Mi equipo, la opción sale en gris).
- **Los avisos**: cada cosa se dice por el puerto serie (`usb: se enchufa el
  aparato 2, ...`, `usb: aviso: Memoria USB conectada: W:`) y, con el
  escritorio, en un **globo** encima de la bandeja que se va solo a los seis
  segundos (o con un clic). **Mi equipo se pone al día solo**: a las ventanas de
  los programas les llega `EV_UNIDADES` cuando aparece o desaparece una unidad.

![Una memoria USB recién enchufada: el globo, el icono de la bandeja y Mi equipo al día](pentium/usb-caliente.png)

**Probado en QEMU** con el monitor (`device_add usb-storage`, `usb-kbd`,
`usb-mouse`, `usb-hub` y `device_del`), en xHCI y EHCI y con un teclado de USB
1.1 que pasa a la UHCI compañera (`pruebas.sh`, parte 11: `SOLO=caliente`): la
memoria enchufada se lee; escrita y quitada con seguridad, `fsck.fat` la da por
sana; quitada a lo bruto con un archivo abierto (`PRUEBA abierto W:\HOLA.TXT`),
el programa ve los errores y sigue; un concentrador con un teclado y un ratón
detrás, enchufado y quitado entero; y en el escritorio, un ratón que llega
abre Mi equipo. **En un PC de verdad, por probar** (el HP Mini y el Toshiba).

**Lo que no hace** (todavía): las controladoras **OHCI** (las de USB 1.1 que no
son de Intel ni de VIA: las compañeras de los EHCI de NVIDIA, SiS y de algunos
AMD); pasar al xHCI los puertos que los Intel de las series 7 a 9 dejan en
el EHCI (no hace falta: van por el EHCI con su concentrador); las tabletas (ejes
absolutos); las luces del teclado; los discos USB con sectores que no sean de 512.

**Probado en QEMU**, que tiene las tres controladoras (`-device qemu-xhci`,
`-device usb-ehci`, `-device piix3-usb-uhci`, y un EHCI con sus UHCI compañeras:
`ich9-usb-ehci1` e `ich9-usb-uhci1`), teclado, ratón, concentrador (de USB 1.1) y memoria
(`usb-kbd`, `usb-mouse`, `usb-hub`, `usb-storage`), y con `-machine pc,i8042=off`
quita el teclado y el ratón PS/2, como en un Mac: sección 14. **Lo que QEMU no
puede probar**: las transacciones partidas del EHCI (no tiene concentrador de
alta velocidad), que son justo el camino del teclado y el panel del MacBook;
están hechas según la norma y como las hace HSPUSB, pero hasta que no se prueben
en el equipo no se sabe.

### Apagar de verdad y la batería (ACPI)

*20/11/2026.* Hasta aquí, «Apagar el equipo» solo decía «Ya puede apagar el
equipo» (en QEMU, su puerto de pruebas). Ahora **apaga de verdad** (ACPI, el
estado S5), **reinicia** por el camino que diga el equipo y, en los portátiles,
la **bandeja enseña la batería**. Todo eso sale del mismo trabajo que ya había
para Hispa-DOS ([ACPI.md](ACPI.md)): el núcleo de C de `HSPACPI` con
**ACPICA** dentro, sin tocar una línea de lo que lee la batería.

**Un servicio aparte, en el anillo 3.** ACPI no cabe en un núcleo en Castel (y
no hace falta): las tablas del equipo son un programa en AML que hay que
ejecutar, con su intérprete (ACPICA, 150 K de C). Lo lleva **`ACPI.BIN`**, un
programa del anillo 3 como los demás (cabecera `HPU3`, enlazado para
`0x40000000`), hecho con **los mismos objetos** de `build/acpi/` que
`HSPACPI.BIN` (`acpi/pentium/hacer.sh`; el Makefile los compila): cambian solo
la entrada (`acpi/pentium/entrada.asm`), la «máquina» (`maquina.c`: puertos,
memoria, PCI y reloj) y el bucle (`servicio.c`). Si el AML de un equipo hace
algo raro, lo que cae es ese programa, no el núcleo. El núcleo lo lanza al
arrancar (`semilla.cas`, `arranca_acpi`) si está en la unidad del sistema
(`\ACPI.BIN`; en un sistema instalado, `\HISPA\ACPI.BIN`), con la línea del
cargador como argumentos; `sinacpi` en ella no lo lanza, y con `instalar`
tampoco. Si no está, todo es como antes.

**Lo que puede y los demás no** (`energia.cas`, llamadas 150 a 154). Un
programa del anillo 3 no puede tocar puertos ni memoria física; el servicio
se lo pide al núcleo, y **solo él**: el núcleo apunta su tarea al lanzarlo, y a
cualquier otra le contesta «no vale» (el mismo `ACPI.BIN` lanzado a mano desde
el intérprete lo dice y acaba).

| EAX | Qué | Devuelve |
|---|---|---|
| 150 | un **puerto**: EBX el puerto, ECX el valor, EDX los octetos (1, 2, 4) y 0x100 para escribir | lo leído |
| 151 | **la memoria física** desde EBX, ECX octetos, a la vista del servicio: en su zona de `0xB0000000`, sin caché. Esas páginas llevan la marca **`AJENO`** (`paginas.cas`): al acabar el programa sus marcos **no** vuelven a los libres (son del equipo: las tablas ACPI, registros) | dónde |
| 152 | la **configuración PCI**: EBX la dirección (como en CF8h; los bits 0-1, el octeto), ECX, EDX como en la 150; dirección y dato de una vez, con las interrupciones tapadas: el núcleo también usa CF8h/CFCh (lo que ACPICA escribe en CF8h se guarda en `maquina.c` y va con el acceso a CFCh) | lo leído |
| 153 | el servicio da lo último leído (EBX: una `Energía`, la `struct pe_energia` de `acpi/pentium/pentium.h`) y espera como mucho ECX tics a que el núcleo le mande algo (la orden se mira cada décima de segundo) | la orden: 0, 1 apagar, 2 reiniciar |
| 154 | (cualquier programa) **la batería**: la `Energía` a EBX | 1, o 0 si no hay servicio |

La memoria física que pide se apunta en `maquina.c` y se vuelve a usar (el
núcleo no la quita hasta que el programa acaba); en QEMU son 152 K. El reloj
sale del contador del procesador (RDTSC se puede leer en el anillo 3), medido
al empezar contra los tics del núcleo; una espera de más de 20 ms duerme. El
núcleo de C sigue con su «tarea» (`nucleo.c`, con su pila): el bucle de
`servicio.c` la deja correr y duerme entre paso y paso, y solo entre lecturas
(`tarea_quieta()`) usa ACPICA desde fuera (para apagar). Lee **igual que
HSPACPI en el modo mínimo** (docs/ACPI.md, «Los dos modos»): no se pasa el
equipo a modo ACPI ni se usa la SCI mientras está encendido, `_REG` del
controlador embebido, `PWUP` antes de cada lectura en el HP Mini y **sin
`_PSR`** (apagaría su tarjeta de red), el ritmo y las dos baterías del ThinkPad
A275, la salud (`_BIF`/`_BIX`). Una lectura cada 10 s (`acpicada=N` en la
línea del cargador). Lo que apunta (lo que en Hispa-DOS es `BATERIA.LOG`) sale
por el **puerto serie** y, con `registro` en la línea del cargador (las
entradas de la memoria USB lo llevan), también a **`\ACPI.TXT`** de la unidad
del sistema (con la memoria USB, `X:\ACPI.TXT`).

**Apagar, en orden** (`escritorio.cas`, `apaga`; `energia.cas`):

1. **Avisar a los programas**: a cada ventana de un programa, «cerrar» (como el
   botón de la ventana), y hasta 3 s para que se cierren, sin dejar de mover
   el escritorio. (CORTES) Si alguno no se cierra (el Bloc de notas con
   cambios sin guardar pregunta; uno colgado ni lo lee), el cuadro **«Estos
   programas no se han cerrado»**, con cada uno («no responde» o «espera una
   respuesta»), **«Forzar el cierre»** y **«Cancelar»**; sin elegir nada, a
   los 15 s se fuerza (a los 60 si alguno pregunta algo): sección 14 tervicies.
   (Antes: «Hay un programa sin cerrar: ¿algo sin guardar?» y no se apagaba
   hasta pedirlo otra vez.)
2. La pantalla del final («Apagando el equipo...»), y los programas que
   queden (sin ventana) se acaban: sus archivos se cierran y lo escrito queda.
3. **Vaciar los discos** (`asentar` de cada uno).
4. **ACPI**: se le manda «apagar» al servicio, que, con su tarea quieta, hace
   lo de ACPICA: `AcpiEnterSleepStatePrep(5)` (`\_S5`, `_PTS(5)`, `_SST`),
   el **modo ACPI** si el equipo no está en él (`SMI_CMD` ← `ACPI_ENABLE`,
   como `APAGAR` de Hispa-DOS: hay BIOS que si no, no apagan) y
   `AcpiEnterSleepState(5)`: `SLP_TYP` y luego `SLP_EN` en `PM1a_CNT` (y
   `PM1b_CNT`). Si el equipo sigue encendido, lo dice; a los 15 s (o si el
   servicio no está), **el núcleo lo intenta él** con lo que el servicio le
   dio al arrancar (`PM1a_CNT`, `\_S5`, `SMI_CMD`; si ACPICA no ha podido con
   `\_S5`, el servicio lo busca a mano en la DSDT, como `APAGAR`).
5. Si nada de eso apaga: en QEMU, su puerto de pruebas (el código 5); en un PC
   de verdad, el aviso de siempre, «Ya puede apagar el equipo». **APM no**: es
   de modo real o de un modo protegido de 16 bits de la BIOS, y los equipos
   que lo tienen (antes de 2008) casi siempre tienen también ACPI.

**Reiniciar**: lo mismo hasta vaciar los discos; se avisa al servicio (le dice
al controlador embebido que lo deja, `_REG (3, 0)`, y ya no toca ACPI) y luego,
como `REINICIAR` de Hispa-DOS, lo que funcione primero: el **registro de
reinicio de la FADT** (en E/S, en memoria o en la configuración PCI, si la FADT
lo trae), el **controlador del teclado** (FEh al 64h), el puerto **CF9h** (02h
y 06h) y un **triple fallo**. La llamada 66 (la que usan INSTALAR y el
asistente) va por aquí también.

**La batería en la bandeja** (`energia.cas`, `pinta_pila` y `ayuda_pila`).
Si el equipo declara batería (en un sobremesa no hay pila, ni sin ACPI), la
bandeja crece y, a la izquierda del reloj, sale **la pila** con lo que queda
(verde; ámbar por debajo del 25 %, rojo del 10 %), un **rayo** si está
enchufado, un aspa si no hay batería puesta, y el **porcentaje**. Con el
puntero **quieto medio segundo** encima sale, encima de la barra y centrado en
el puntero, el **recuadro de ayuda**, crema, como en Hispa-486
([VENTANAS.md](VENTANAS.md), «[AYUDA]»):

- sin cable: «Batería: 73 % · quedan 2 h 10 min» (los minutos, si el equipo
  los da); con cable: «Enchufado · cargando: 73 %» o «Enchufado · cargada
  (100 %)»; sin batería puesta, «Sin batería puesta · enchufado»;
- la **salud**: «Salud: 68 % (guarda 5.000 de 7.350 mAh de cuando era nueva)»
  (con dos baterías, «entre las 2 guardan ... de cuando eran nuevas»);
- los **ciclos de carga**, si el equipo los da (`_BIX`): «312 ciclos de carga»
  («312 y 45» con dos);
- por debajo del 50 % de salud, en terracota: «La batería está gastada: dura
  menos de la mitad que nueva».

Se va al sacar el puntero de la pila o al pulsar un botón (y no vuelve hasta
salir y entrar); mientras se ve, se pone al día solo (al enchufar, cambia sin
mover el puntero). Es una ventana sin marco «encima», del núcleo, que no toma
el foco.

**Lo que no se puede probar en QEMU**: el controlador embebido de verdad (el
del HP Mini y el del Toshiba, con sus tiempos), las llamadas a la BIOS (SMI)
de sus métodos y que la BIOS de cada uno apague con `SLP_EN`. Las pruebas
(sección 15, la parte 14 de `pruebas.sh`) usan la batería de mentira de las de Hispa-DOS
(`tests/acpi/bateria-qemu.aml`, con `-acpitable`), y apagan y reinician QEMU
con PIIX4 (`pc`) y con ICH9 (`q35`). Para el equipo: la imagen
`hispa-pentium-usb-0.8-hp-mini.zip` (o `-toshiba`, la misma), con todo lo de la 0.8 y su LEEME.

### Arrancar por UEFI (22/11, rama pentium-uefi; marcado «(UEFI)»)

Hasta aquí la memoria USB, el CD e INSTALAR arrancaban **solo por la BIOS**
(o el «Legacy»/«CSM» de un equipo UEFI), con GRUB y multiboot. Ahora la
memoria USB y el CD arrancan **también por UEFI**: de 64 bits (`BOOTX64.EFI`) y,
si en el equipo que hace la imagen está su GRUB, de 32 bits (`BOOTIA32.EFI`: los
Atom Bay Trail como el **Acer One 10** o el Medion, que tienen UEFI de 32 bits
con un procesador de 64). Lo elige el equipo; la memoria es la misma.

**La imagen** (`nucleo32/usb.sh`, `nucleo32/cd.sh` y lo común en
`nucleo32/uefi.sh`):

- **La memoria USB**: la tabla sigue siendo la del **MBR**, con una sola
  partición FAT16 (la de siempre, con el GRUB de la BIOS en el MBR y su hueco).
  En ella van **`\EFI\BOOT\BOOTX64.EFI`** (y `BOOTIA32.EFI`): un GRUB EFI hecho
  con `grub-mkimage`, con todo lo que usa el menú dentro (no hace falta la
  carpeta de módulos de EFI) y `-p /boot/grub` sin disco: busca su `grub.cfg` en
  la misma partición de la que lo cargó el firmware. Es lo de Rufus «MBR para
  BIOS o UEFI»: los firmwares buscan `\EFI\BOOT\` en cualquier partición FAT de
  una memoria USB (no hace falta que sea de clase `EFh`), y así el núcleo sigue
  viendo una sola unidad X: y la BIOS de los equipos viejos no ve nada nuevo.
  No hay ESP aparte ni GPT.
- **El CD**: `grub-mkrescue` sin `-d` hace las dos: el El Torito de la BIOS y
  otro de **UEFI** (`/efi.img`, una FAT con el GRUB EFI), y la tabla para
  grabarlo en una memoria con `dd`. La parte 16 sigue viendo su El Torito 1 de
  la BIOS igual.
- **El menú** es el mismo `grub.cfg` para las dos: con `$grub_platform` = `efi`
  salen las entradas de UEFI (`multiboot2` y `module2`; los mismos módulos,
  `a_module2`), y si no, las de siempre (`multiboot`), sin tocar. Por UEFI se
  cargan solo `efi_gop` y `efi_uga` (con `all_video`, en QEMU, GRUB usaría la
  VBE de Bochs por su cuenta). Hay además «Volver a la configuración del
  firmware» (`fwsetup`).
- **Sin GRUB EFI** en el equipo que hace la imagen (los paquetes
  `grub-efi-amd64-bin` y `grub-efi-ia32-bin`), o con `SIN_UEFI=1`, la imagen sale
  **como antes**, solo BIOS: el PC de Albinyana no los tiene, y sus pruebas siguen
  igual.
- **`LEEME-UEFI.TXT`** en la raíz (`nucleo32/uefi/LEEME-UEFI.TXT`): que hay que
  **apagar el Secure Boot** (no está firmado: sin shim), cómo se suele hacer (la
  tecla de la configuración, la pestaña Security/Boot, la contraseña de
  supervisor que piden los Acer para dejarlo cambiar, «Other OS»), que se puede
  **volver a encender** después, las teclas del menú de arranque y lo que cambia.

**El núcleo, por multiboot2.** Castel pone ahora en el núcleo **dos cabeceras**
(`ccastel.py` y `compilador/apoyo.cas`, `ARRANQUE_NUCLEO`, iguales): la de
multiboot de siempre (con el sitio del modo gráfico de `modo_grafico.py`, que
sigue en el mismo sitio) y detrás, alineada a 8, la de **multiboot2** (88
octetos, la suma ya hecha): las mismas direcciones (etiqueta 2), la misma
entrada (3) y la pantalla (5, optativa, sin medida: la que diga `gfxpayload`).
La entrada guarda la magia y la información igual; `multiboot.cas` da lo mismo
con una que con otra (`mb2()`):

| Lo que da | multiboot | multiboot2 (UEFI) |
|---|---|---|
| la línea | campo 4 | etiqueta 1 |
| los módulos | la lista del campo 3 | las etiquetas 3 (apuntadas la primera vez, hasta 2048) |
| el mapa de memoria | campo 6 | etiqueta 6 (cada entrada se ve como una `Región` contada 4 octetos antes: base, largo y clase caen igual) |
| la pantalla | campos 88-110 (la VBE) | etiqueta 8 (la del **GOP**) |
| la RSDP de ACPI | (no la da: ACPI.BIN la busca en la EBDA y en E0000h-FFFFFh) | etiqueta 15 (ACPI 2) o 14: `rsdp()` |
| ¿UEFI? | no | etiquetas 11/12 (la tabla del sistema de EFI): `arrancado_por_uefi()` |

`marcos.cas` no da como libre **toda** la información de multiboot2
(`largo_info()`: ahí van los nombres de los módulos, la línea y la copia de la
RSDP). GRUB sale de los servicios de arranque del firmware antes de entrar.

**Lo que usaba la BIOS, sin ella:**

- **La pantalla**: la deja el firmware (GOP) o GRUB se la pide antes de arrancar
  (`gfxpayload=auto`: la que dice la pantalla por su EDID o, si no, la que había;
  las entradas de 1024 x 600, 1366 x 768 y 1024 x 768, `ANCHOxALTOx32,…,auto`; la
  medida guardada en `PANTALLA.ENV`, igual que por la BIOS). No `keep`: con la
  consola de texto de EFI, GRUB no tiene modo que guardar y no da pantalla. **El
  cambio en marcha no se hace** (`se_cambia_en_marcha()` y `cambia_modo()` dicen
  que no con UEFI, aunque en QEMU esté la VBE de Bochs: así QEMU se porta como un
  PC de verdad); Configuración › Pantalla lo dice («Arrancado por UEFI: no se
  cambia en marcha, la pone el firmware al arrancar. Se guarda para el próximo
  arranque.») y va por «Guardar y reiniciar...». Si el GOP es **RGB** (el rojo
  abajo; casi todos son BGR), se dibuja en un lienzo aparte y `volcar()` le da la
  vuelta a cada punto (`pantalla_al_revés()`, `fila_al_revés`). El EDID por el
  GMBUS de Intel sigue valiendo.
- **El modo texto** no existe: **`textouefi.cas`** pasa la página de `0xB8000` a
  un marco de RAM (todo lo de texto —la consola del núcleo, el intérprete del
  arranque, INSTALAR, la llamada 60— sigue escribiendo ahí, como siempre) y una
  tarea del núcleo, `texto-uefi`, la **pinta en la pantalla del firmware** cada 4
  tics: 80 x 25 letras de 8 x 16 de la página 437 entera (`letra437.cas`, la de la
  HispaBIOS: `hazletra437.py`), los 16 colores de la VGA y el cursor, al doble o
  al triple si la pantalla da para ello, en el centro. Solo lo que cambia. Con el
  escritorio en marcha se calla. Lo que el núcleo dice antes de la paginación
  solo sale por el puerto serie.
- **ACPI**: el núcleo le pasa a `ACPI.BIN` la RSDP de GRUB detrás de la línea
  (`rsdp=XXXXXXXX`, la dirección física de la copia, dentro de la información
  de multiboot2); `maquina.c` la usa en vez de buscarla (`mq_pon_rsdp`).
- **Los puertos serie** del Administrador de dispositivos: sin la zona de datos
  de la BIOS (400h es memoria cualquiera), se miran por su registro de prueba.
- **int 13h, A20, la VBE**: el núcleo no los usa (GRUB hace lo suyo).
- **El 8259, el 8254 y la CMOS** siguen en casi todos los equipos UEFI aunque el
  CSM esté apagado (el bloque «legacy» del PCH). **Ojo**: en los Intel de 2015 en
  adelante (Skylake, el Monovate de Tiger Lake) el firmware puede **parar el
  reloj del 8254** para ahorrar (`8254CGE` del ITSS: lo que la HispaBIOS ya
  trata, `pit_avanza`); el núcleo, sin su tic, se quedaría parado. Haría falta
  el HPET o el reloj del APIC. Los Bay Trail lo tienen andando.
- **El teclado**: en muchos portátiles y 2 en 1 modernos el de dentro no es
  PS/2: por USB va (el teclado del Acer One 10 se engancha por USB); por
  **I2C-HID** (algunas tabletas), no. El LEEME dice que se enchufe uno USB.
- **Las zonas PCI por encima de 4 GB**: OVMF (y los PC con «Above 4G
  decoding») ponen las zonas de memoria de 64 bits de algunos aparatos (el xHCI
  de QEMU) por encima de los 4 GB, y el núcleo, de 32 bits, no las usa
  (`pci_memoria` da 0): sin USB. En las pruebas, OVMF va sin su ventana de 64
  bits (`-fw_cfg name=opt/ovmf/X-PciMmio64Mb,string=0`), como casi todos los
  portátiles; moverlas debajo (con la ventana del puente que dice ACPI) queda
  para más adelante.

**Lo de los primeros equipos de verdad (22/11 por la noche).**

- **ASUS ROG GL553V** (Kaby Lake, xHCI 8086:A12F): por UEFI al escritorio a
  1920 x 1080, pero el teclado de dentro (USB, de velocidad plena) y un ratón USB
  de velocidad plena no se dejaban enumerar (pasos 2 y 5). La causa encontrada
  en `xhci.cas`: tras un error que no fuera STALL (error de la transacción,
  «babble») el xHCI deja el extremo **parado** («Halted») y el núcleo mandaba
  «Stop Endpoint», que en un extremo parado no vale: los tres reintentos fallaban
  todos. Ahora se repone siempre (Reset Endpoint y el anillo, adelante). Y
  además, como Linux y Windows: 10 ms tras la dirección (con el EHCI ya se
  esperaban), los de velocidad plena empiezan con un paquete de 64 en el
  extremo 0 (luego, Evaluate Context con el suyo), y si un aparato no se deja,
  otro reinicio del puerto y otra vez. El registro dice ahora, en cada fallo,
  el **código del xHCI** (4: error de la transacción, 6: STALL, 3: babble,
  «se pasó el tiempo»...), lo que dio la petición y los 8 primeros octetos
  leídos, y si al reintentarlo fue bien.
- **El SMBIOS por UEFI** no está en F0000h: el núcleo lo busca en la tabla de
  configuración de la tabla del sistema de EFI (etiquetas 11/12 de multiboot2;
  los GUID de SMBIOS 3 y 2; GRUB 2.12 no da la etiqueta 13) y se lo pasa a
  `ACPI.BIN` (`smbios=`); `mq_smbios()` da su punto de entrada (el dado, o el de
  F0000h-FFFFFh con la BIOS). El registro de ACPI.BIN: «ACPI: SMBIOS en ...h».
- **ThinkPad A275** (el touchpad/TrackPoint PS/2 dejó de ir): el arranque del
  ratón PS/2 (`raton.cas`) tira antes lo que haya en el 8042 (un octeto que
  quedara se tomaba por la respuesta), y si el ratón no contesta a F6 se
  reinicia (FF, espera su AA) y se prueba otra vez. Y el registro lleva la línea
  **«ps2: controlador 8042 sí/no; prueba de la boca 1 (teclado) .., de la 2
  (ratón) ..; el ratón contesta .., id ..»**, por la BIOS y por UEFI.
- **La primera línea del registro** (ARRANQUE.TXT): «arranque: por UEFI (64
  bits, GOP 1366 x 768)» o «por la BIOS/CSM (VBE 800 x 600)» (o «modo texto»), y
  la línea del cargador (que dice la entrada del menú elegida). También en
  Acerca de («Arrancado por UEFI...»).

- **La pantalla negra de los PC de ahora** (ThinkPad E14 con i7-1355U,
  Raptor Lake; otro con i3-1115G4, Tiger Lake): GRUB sí, el núcleo nada. Las
  dos causas que se han arreglado (en QEMU no se pueden dar las dos de verdad):
  1. **El GOP por encima de los 4 GB** (0x4000000000...): `pantalla_del_cargador`
     la rechazaba, y sin pantalla ni la consola de texto se pintaba. Ahora
     (`Video.prepara_pantalla_alta`, desde `textouefi.cas`) las cuatro entradas
     del directorio de la zona de los gráficos pasan a ser **páginas de 4 MB con
     PSE-36** (los bits 32-39 de la dirección en los 13-20 de la entrada; CR4.PSE),
     sin PAE; `Video.vista()` da el desplazamiento dentro de la página de 4 MB.
     Probado con la RAM de por encima de 4 GB (`pruebapse36` en la línea, QEMU
     `-m 5G`: lo escrito llega a 0x100001234).
  2. **Sin 8254** (el firmware lo para con el CSM apagado): al encender las
     interrupciones, `relojhpet.cas` mira si llegan los tics; si no, el **HPET**
     (tabla «HPET» de ACPI) en modo de sustitución (su temporizador 0 por la
     IRQ 0, 100 por segundo); y si no hay HPET, el **temporizador del APIC
     local** (xAPIC o x2APIC), medido contra el reloj de ACPI (PM timer de la
     FADT), con el vector de la IRQ 0 y su «fin de interrupción» en el reloj
     de `tareas.cas` (`eoi_apic`). Probado en QEMU con `pit=off` y con
     `pit=off,hpet=off`.
  Y para saber dónde se queda: la consola de texto se pinta ya en cada paso
  del arranque (`pinta_ahora()`, también sin tic), y el menú de UEFI tiene
  **«Diagnóstico (UEFI)»**: `videoinfo`, `cpuid -l`, `lsacpi` (¿hay HPET?),
  `lsefisystab`, `lspci` y `lsmmap`, con paginador, para hacer fotos.
- **ia32**: con `grub-efi-ia32-bin` ya en el VPS, `usb.sh` y `cd.sh` ponen
  `BOOTIA32.EFI` solos y la parte 48 arranca la memoria con el OVMF de 32 bits.

**Lo que no se ha hecho:**

- ~~El disco instalado arranca solo por la BIOS.~~ Desde la rama
  `pentium-sdhci` (23/11), INSTALAR pone también el arranque por UEFI
  (sección 12); y la entrada de «el núcleo de antes» que añade PAQUETES al
  cambiar el núcleo sale también de las dos maneras si el `GRUB.CFG` ya las
  tiene.
- No firmado (sin shim): hay que apagar el Secure Boot.

**Probado** (parte 48, `SOLO=uefi`, `pruebas_uefi.sh`, 77 bien): con OVMF de 64 bits
(q35): la memoria con `BOOTX64.EFI` y su menú, el escritorio a la medida del GOP
(1280 x 800, la del EDID de QEMU), ACPI.BIN con la RSDP de GRUB y la batería de
la SSDT de prueba, el disco SATA (AHCI) y la memoria por el xHCI como X:, la
consola del núcleo pintada en la pantalla del firmware (con las letras al
doble) y su texto en el marco que dice; `PANTALLA.ENV` a 800 x 600 pedida al GOP
y Configuración › Pantalla diciendo que no se cambia en marcha; la misma memoria por SeaBIOS (multiboot
de siempre, 800 x 600, nada de UEFI); y el CD por UEFI al escritorio. El de 32
bits, si están OVMF32 y GRUB ia32. Y siguen pasando, con las imágenes híbridas
(VPS), las partes cd, pantalla, 06 y 07; y en el PC de Albinyana (sin GRUB EFI:
imágenes solo BIOS) castel32, 06, 07, cd, caliente, paquetes, acpi y pantalla.

## 12. Instalarlo en el disco duro

Desde la **0.7**, Hispa-Pentium se instala en el disco duro del PC y arranca de
él, sin la memoria USB. Son tres piezas: el programa **INSTALAR** (en pantalla
azul, en modo texto), el **arranque del disco** (GRUB, en el MBR) y el
**asistente del primer arranque** (una ventana del escritorio).

![La bienvenida de INSTALAR](pentium/instalar-bienvenida.png)

### El programa INSTALAR

`uinstala.cas` (`INSTALAR.BIN`): **un programa del anillo 3**, en Castel, como el
intérprete de órdenes. Se arranca con la última entrada del menú de la memoria
USB, **«Instalar Hispa-Pentium 0.7 en el disco duro»**: el núcleo en modo texto
con `instalar unidad=M` en su línea, que lo lanza él. La pantalla es la de las
instalaciones de siempre: fondo azul, el título arriba y, abajo, las teclas
(**INTRO** sigue, **F1** ayuda, **F3** sale). Los pasos:

1. **La bienvenida.** No se escribe nada en ningún disco hasta la última
   confirmación: con F3 se sale (lo pregunta) y el equipo se reinicia.
2. **Elegir el disco.** La lista de los **discos de dentro** del PC (IDE y
   SATA), cada uno con su tamaño, sus particiones (su clase —NTFS, FAT32,
   Linux, extendida, EFI...— y su tamaño; las de una tabla GPT también) y su
   **espacio sin usar**. Las **memorias USB** salen debajo, con un «no se toca»:
   **no se ofrecen nunca** (y el núcleo, además, no deja: más abajo).

   ![Elegir el disco: sus particiones y su espacio sin usar](pentium/instalar-discos.png)
3. **Dónde.** Según lo que tenga el disco:
   - **en blanco** (su primer sector, a cero): se usa entero, sin más preguntas
     que la confirmación del final;
   - con particiones y **espacio sin usar** (64 MB o más, sin partición, y un
     sitio libre en la tabla): se ofrece **instalar ahí**, en una partición
     nueva, **sin tocar lo que hay**;
   - siempre, **borrar el disco entero**: pide **dos confirmaciones**, en dos
     pantallas con el recuadro en rojo y el disco dicho por su nombre: una
     **S** y, después, **escribir la palabra BORRAR**. Con cualquier otra cosa
     se vuelve atrás sin haber tocado nada.

   ![La segunda confirmación de borrar el disco](pentium/instalar-borrar.png)
4. **«Todo listo para instalar»**: el disco, la partición que se va a hacer, lo
   que se copia y cómo queda el arranque. Al pulsar INTRO se empieza a escribir.
5. **Instalar**, con su barra:
   - **la partición**, en la tabla del **MBR** (de la clase 0C, FAT32, a megas
     enteros, la activa; hasta **32 GB**: una FAT32 mayor tarda mucho en
     repasarse con este núcleo, y lo que sobra queda sin usar);
   - **el formato FAT32, escrito desde cero**: el sector de arranque (con su
     copia), el sector de información, las dos FAT y la raíz; clusters de 512
     octetos hasta 260 MB, de 4 K hasta 8 GB, de 8 K hasta 16 y de 16 K de ahí
     arriba;
   - **el sistema, a `C:\HISPA`**: el núcleo (`NUCLEO.BIN`), los programas, el
     asistente, los textos (`LEEME.TXT`, también en la raíz, y `MANUAL.TXT`),
     el menú de arranque (`GRUB.CFG`) y `MBR.ANT`, el primer sector que tenía
     el disco, por si acaso. Los archivos van seguidos, uno detrás de otro;
   - **el arranque**: lo último, para que si algo falla antes el disco siga
     arrancando como arrancaba.

   ![La barra, dando formato](pentium/instalar-progreso.png)
6. **El final**: quitar la memoria USB e INTRO para reiniciar.

![Instalado](pentium/instalar-final.png)

**De dónde sale lo que se instala.** De la raíz de la unidad del sistema, que
con esa entrada es **M:**: GRUB trae como módulos todo lo que hay que instalar
(`NUCLEO.BIN` —la copia del núcleo que pide 800 x 600—, los programas,
`ASISTE.BIN`, los textos, `BOOT.IMG` y `CORE.IMG`). Así se puede instalar
aunque el USB de ese equipo no se deje leer por el núcleo, y **la memoria USB no
hace falta ni leerla**. (En la memoria, lo que solo vale para instalar —los textos
del sistema instalado, `BOOT.IMG`, `CORE.IMG` y `CARPETAS.TXT`— está en su
carpeta `\INSTALA`.)

**Lo que no va a `\HISPA`.** Todo va a `C:\HISPA`, menos lo que diga
**`CARPETAS.TXT`**, si viene entre los módulos: cada línea suya,
`ARCHIVO.EXT=CARPETA`, manda ese archivo a esa carpeta de la raíz del disco
(hasta cuatro carpetas; él no se instala). Es para **la oficina** (sección 10):
`usb.sh` añade a la entrada de instalar `HVPRUN.BIN` (que va con los programas,
a `\HISPA`: el núcleo lo encuentra ahí) y los programas y los datos de
`\OFICINA`, con su `CARPETAS.TXT`, y quedan en **`C:\OFICINA`**, como en la
memoria USB: en el sistema instalado, el grupo «Oficina» del menú Inicio y Mi
equipo los abren igual.

![Facturas, abierta desde el menú Inicio del sistema instalado](pentium/oficina-instalada.png)

**Cómo escribe.** INSTALAR no usa los archivos del núcleo para el disco nuevo
(el núcleo monta los volúmenes al arrancar, y ese todavía no existe): escribe
**sector a sector** (las llamadas 64 y 65) su propia FAT32, que es sencilla
porque el volumen nace vacío: cada archivo ocupa clusters seguidos.

**Lo que no hace todavía.** En un disco con tabla **GPT** solo instala
borrándolo entero (lee sus particiones y las enseña, pero no añade una: el disco
queda con tabla MBR). Añadirla no bastaría: los sistemas que viven en un disco
GPT arrancan por UEFI, y Hispa-Pentium arranca por la BIOS; para convivir con
ellos hace falta antes el arranque por UEFI. No mira dentro de una partición **extendida** (la cuenta
entera como ocupada); no deja elegir el **tamaño** de la partición ni usar una
que ya exista; y en un disco **de los de antes**, cuya primera partición
empieza en el sector 63, no hay sitio delante para el arranque: lo dice, y solo
ofrece borrarlo.

### El arranque del disco

**GRUB 2**, el mismo cargador de la memoria USB, por dos razones: es lo que ya
arranca este núcleo en los PC de verdad (multiboot, con el modo gráfico puesto
por él: sección 11), y deja en el menú una entrada para **el sistema que ya
hubiera** en el disco. El núcleo no puede «hacer» un GRUB, así que viene hecho
con el sistema (`usb.sh`):

- **`BOOT.IMG`**: el primer sector de GRUB. Sus 440 octetos de código van al
  **MBR** (la tabla de particiones no se toca); lleva dicho que el resto está
  desde el sector 1.
- **`CORE.IMG`** (unos 160 K): el resto de GRUB, **con todos sus módulos
  dentro** (los discos por la BIOS, las tablas MBR y GPT, la FAT, multiboot, el
  vídeo por VBE, `chainloader`...), porque en el disco instalado no hay carpeta
  de módulos. Va al **hueco** de delante de la primera partición (del sector 1
  en adelante; las particiones empiezan en el 2048). Lleva dentro dos órdenes:
  buscar en los discos el archivo `/HISPA/GRUB.CFG` y seguir lo que diga. No
  lleva escrito en qué disco ni en qué partición está: vale para cualquiera.

**`C:\HISPA\GRUB.CFG`**, el menú, lo escribe INSTALAR:

| Entrada | Qué arranca |
|---|---|
| Hispa-Pentium | `NUCLEO.BIN escritorio escritura`, con la medida de pantalla de la línea `set modo=` |
| el intérprete de órdenes (modo texto) | `NUCLEO.BIN ordenes escritura`, en modo texto |
| de emergencia | `NUCLEO.BIN escritorio sindisco sinusb`, con los programas como módulos (la unidad M:) |
| el sistema que ya estaba en el disco | (si se instaló junto a otro) `chainloader +1` de su partición |

La primera línea que cuenta, **`set modo=800x600x32,800x600,auto`**, es la medida
de la pantalla: la cambia el asistente (o se cambia a mano). Desde el 20/11, lo
que se elige en Configuración (`\HISPA\PANTALLA.ENV`) va por delante: la
primera vez que se guarda una medida, el escritorio le añade a `GRUB.CFG` lo que
la lee (sección 10, «La medida de la pantalla»).

**Sin GRUB**, otro camino para más adelante: un cargador propio (MBR y sector de
arranque de la partición) que lea el núcleo de la FAT32 y pida el modo a la VBE.

### El arranque por UEFI del disco instalado (SDHCI, 23/11)

Para las tabletas Bay Trail (sin BIOS), que llevan lo instalado en la tarjeta
SD. `usb.sh` y `cd.sh` (`instala_efi`, en `uefi.sh`) hacen para INSTALAR otros
dos GRUB EFI, **`BOOTIA32.EFI`** y **`BOOTX64.EFI`** (en `\INSTALA\EFI` de la
memoria), que llevan escrito dentro (`grub-mkimage -c`) «`configfile
/HISPA/GRUB.CFG`»: el menú del disco, el mismo que usa el GRUB de la BIOS.
Van entre lo que se instala, y `CARPETAS.TXT` los manda a **`\EFI\BOOT`**
(INSTALAR sabe ahora de carpetas de dos niveles fuera de `\HISPA`: `\EFI` y,
dentro, `BOOT`): ahí los busca el firmware en cualquier partición FAT (la
nuestra es de la clase 0C, en la tabla del MBR). Y si vienen, INSTALAR
escribe `GRUB.CFG` con las entradas **de las dos maneras**: con
`$grub_platform` = `efi`, `multiboot2` y `module2` (y la pantalla del
firmware, GOP); si no, `multiboot` y `module`, como siempre. La línea `set
modo=` (la del asistente) y lo de `PANTALLA.ENV` valen para las dos. La
pantalla «Todo listo» lo dice: «(arranca por la BIOS y por UEFI: \EFI\BOOT)».
Probado (parte 53): instalado en la tarjeta SD y arrancado por **UEFI de 32
bits** (OVMF ia32, como el Acer One 10) hasta el escritorio.

### El núcleo, instalado

- **La carpeta del sistema.** Un sistema instalado lleva sus programas en
  **`\HISPA`** y no en la raíz, como la memoria de arranque. La unidad del
  sistema se reconoce por `ORDENES.BIN` en la raíz **o en `\HISPA`**; y un
  programa que no está donde se pide **se busca en `\HISPA`** de la unidad del
  sistema (así el escritorio, la Consola y el intérprete lanzan lo de siempre
  sin saber dónde está, y `BLOC` vale desde cualquier carpeta).
- **`C:\HISPA\HISPA.INI`** (`ajustes.cas`): `usuario=`, `equipo=`, `teclado=`
  (`es` o `us`) y `modo=`. El núcleo lo lee al arrancar: pone el teclado y
  guarda el nombre, con el que **saluda el menú Inicio** («Hola, Carlos»).
- **Con `instalar` en la línea del cargador**, el permiso de escritura es al
  revés que con `escritura=usb`: **solo en los discos de dentro**; en las
  memorias USB no se escribe ni un sector (los dos cerrojos de la sección 7).
  Y solo entonces vale la llamada 65 (escribir sectores), en un disco de dentro
  que no lleve la unidad del sistema ni sea él mismo un medio de arranque (con
  el sistema en su raíz: la imagen de la memoria USB grabada en un disco de
  dentro): **nunca en una memoria USB**. Sin `instalar`, INSTALAR no encuentra
  ningún disco donde escribir.
- **Las llamadas nuevas** (60 a 68, sección 6): texto con color en la pantalla
  de texto y su cursor, un texto solo al puerto serie, lo que se sabe de un
  disco, leer y escribir sectores, reiniciar, poner en hora el reloj del PC y
  los ajustes.

### El asistente del primer arranque

`uasiste.cas` (`ASISTE.BIN`), una ventana del escritorio. El escritorio lo lanza
si el sistema está instalado y **no hay `HISPA.INI`**: la primera vez (o si se
cierra sin aceptar, o si se borra el archivo). Pregunta el **nombre** del
usuario y el del **equipo**, la **fecha y la hora** (las pone en el reloj del
PC, el de la CMOS), el **teclado** (español o de EE. UU.: cambia en el momento)
y la **medida de la pantalla** (800 x 600, 1024 x 600, 1024 x 768, 1280 x 800,
1366 x 768 o «la que prefiera el monitor»). Con el ratón o con el teclado: Tab
pasa de casilla en casilla, el espacio o las flechas cambian el teclado y la
pantalla, Intro acepta. Al aceptar guarda `HISPA.INI`, cambia la línea `set
modo=` de `GRUB.CFG` (la medida la pone GRUB **al arrancar**: se ve la próxima
vez) y le dice al núcleo que lea los ajustes.

![El asistente del primer arranque](pentium/asistente.png)

![El menú Inicio saluda con el nombre](pentium/inicio-saludo.png)

### Probarlo en QEMU

```
cd castel
nucleo32/usb.sh /dev/shm/usb.img                  # la memoria USB (como root)
truncate -s 2G /dev/shm/disco.img                 # un disco SATA en blanco
qemu-system-i386 -m 64 -rtc base=localtime -device qemu-xhci,id=u \
  -drive file=/dev/shm/usb.img,format=raw,if=none,id=m -device usb-storage,bus=u.0,drive=m,bootindex=1 \
  -device ahci,id=sata -drive id=d,file=/dev/shm/disco.img,format=raw,if=none -device ide-hd,drive=d,bus=sata.0,bootindex=2
# (la última entrada del menú, INTRO tres veces, y al final INTRO para reiniciar)
qemu-system-i386 -m 64 -rtc base=localtime \
  -device ahci,id=sata -drive id=d,file=/dev/shm/disco.img,format=raw,if=none -device ide-hd,drive=d,bus=sata.0
```

### El CD (o DVD) de instalación, y VirtualBox (20/11)

**`nucleo32/cd.sh IMAGEN.ISO [CLAVE_PRIVADA]`** hace el **CD de Hispa-Pentium**:
una ISO 9660 (unos 8 MB) que arranca **por la BIOS con El Torito «sin
emulación»** (`grub-mkrescue` con solo `i386-pc`, y `xorriso`; no hace falta
ser root). La misma imagen vale **grabada en un CD o en un DVD**, en un PC de
verdad, y en **VirtualBox** o QEMU como unidad óptica; y, como es híbrida,
grabada tal cual en una memoria USB también arranca.

**Por qué no hace falta ATAPI ni ISO 9660 en el núcleo.** GRUB lee el CD por
la BIOS y **carga en la memoria** todo lo que hace falta, como módulos: el
núcleo lo ve como la **unidad M:** (en memoria, de solo lectura), la misma de
la memoria USB cuando su USB no se deja (sección 7). Así vale cualquier unidad
de CD (IDE, SATA, USB) sin un controlador más, y el núcleo no crece; y el
programa INSTALAR copia de M: al disco como siempre. (Un controlador ATAPI y
la ISO 9660 solo servirían para leer el CD *después* de arrancar: para
instalar, no hacen falta.) Lo común con la memoria USB (compilar todo, el
núcleo y sus copias que piden el modo, los programas, ACPI, la oficina, los
textos, `BOOT.IMG`/`CORE.IMG`, los paquetes del sistema y las listas de
módulos) está en **`nucleo32/sistema.sh`**, que leen `usb.sh`, `cd.sh` y
`actualiza.sh`.

El menú de GRUB del CD (10 s):

| Entrada | Qué arranca |
|---|---|
| **Arrancar Hispa-Pentium 0.8 sin instalar** (la de por omisión) | `ESCRIT8.BIN escritorio unidad=M`, con los programas como módulos: el escritorio a 800 x 600; los discos se ven pero no se tocan |
| **Instalar Hispa-Pentium 0.8 en el disco duro** | `SEMILLA.BIN instalar unidad=M` con todo lo que se instala y **`MEDIO.TXT`** («CD»), que le dice a INSTALAR que es el CD: «sin el CD», «Saque ahora el CD (o el DVD)» (no lo instala) |
| sin instalar, a la medida de la pantalla | `gfxpayload=auto` |
| sin instalar, sin USB, discos, red ni ACPI | por si un equipo no arranca |
| el intérprete de órdenes (modo texto) | `SEMILLA.BIN ordenes unidad=M` |
| los modos de vídeo de la BIOS | `videoinfo` |
| arrancar del disco duro | `chainloader +1` del primer disco (si se ha dejado el CD puesto) |

En el CD van también, en `\PAQUETES`, los paquetes del sistema con su catálogo
(con `CLAVE_PRIVADA`, firmado).

**(UEFI)** Desde la rama pentium-uefi el CD arranca también por UEFI (sección
11, «Arrancar por UEFI»); el disco instalado, de momento, solo por la BIOS. En
VirtualBox, con «Habilitar EFI» quitado (lo está, para «Other») va por la BIOS,
como siempre.

**VirtualBox**, lo que trae de serie y cómo va:

| Pieza | En VirtualBox | Hispa-Pentium |
|---|---|---|
| el disco | SATA AHCI (ICH9) o IDE (PIIX3/PIIX4) | los dos (`ahci.cas`, `ata.cas`); el CD en AHCI (ATAPI) se ve y no se toca |
| el CD/DVD | en el mismo SATA o en el IDE secundario | GRUB lo carga para arrancar (M:); desde el 21/11 el núcleo lo lee también: es D: (`atapi.cas`, `ahcicd.cas`, sección 7) |
| la red | Intel PRO/1000 MT Desktop (82540EM, `8086:100E`) | la e1000 de `RED.BIN` (ya estaba en la lista) |
| el USB | OHCI (USB 1.1), con la tableta USB si se elige | OHCI no lo lleva: se deja quieto; teclado y ratón, por PS/2 (el ratón «PS/2» de VirtualBox) |
| la gráfica | VMSVGA o VBoxVGA, con VBE | el modo lo pone GRUB por la VBE; desde Configuración se cambia **en marcha** (las dos llevan la VBE de Bochs: sección 10) |
| ACPI | sí | `ACPI.BIN`: apagar de verdad |

**Probado en QEMU imitando a VirtualBox** (parte 15 de las pruebas): `-machine
pc` con el disco IDE, `-device pci-ohci` con una `usb-tablet` y la e1000
(`-nic user,model=e1000`): arranca sin instalar, con la red; instala en el disco
IDE y el disco arranca solo. `-machine q35` (ICH9: el disco y el CD en AHCI):
instala en el disco SATA y arranca. El LEEME de la carpeta del CD cuenta paso a
paso cómo hacer la máquina en VirtualBox.

```
castel/nucleo32/cd.sh /tmp/cd.iso
truncate -s 2G /tmp/d.img
qemu-system-i386 -machine q35 -m 256 -nic user,model=e1000 -cdrom /tmp/cd.iso \
  -drive file=/tmp/d.img,format=raw,if=none,id=d -device ide-hd,drive=d,bus=ide.0 -boot d
```

## 13. Los paquetes y las actualizaciones

Desde la **0.8** (20/11/2026), lo instalado en el disco se puede **poner al día,
añadir y quitar** sin volver a instalar el sistema: por **paquetes** (archivos
`.HPQ`), que maneja el programa **PAQUETES** (`upaquete.cas`, `PAQUETES.BIN`,
del anillo 3, en Castel) y que se hacen en el VPS con **`tools/hpq.py`**. Los
paquetes se traen de una carpeta (la de la memoria USB, la de otro disco...) o,
desde la tarde del 20/11, **de Internet**, con el catálogo **firmado**
(Ed25519): más abajo, «Por Internet», «La firma» y «El núcleo nuevo».

### La 0.8.1: la primera actualización de verdad

*20/11/2026, por la noche.* Lo que cambia desde el CD 0.8 llega por el
actualizador como **0.8.1**: solo suben los paquetes cuyo contenido ha cambiado
(comparados archivo a archivo con los del CD): **`base`** (el núcleo con la
llamada 99 del servicio TLS, cambiar la resolución desde Configuración, los
accesos de los paquetes en el menú Inicio y Mayús+Tab; y su MANUAL.TXT),
**`red`** (IPCONFIG, PING y DESCARGAR, que ya sabe `https://`) y el nuevo
**`tls`** (`TLS.BIN` y `HTTPS.BIN`, sección 14). Los demás siguen en la 0.8
(`VERSION_08` en `tools/hpq.py`). `tls` y `red` necesitan `base >= 0.8.1`; el
programa **ClicGest** (paquete `clicgest`, de su propio repositorio) necesita
`base`, `red` y `tls` 0.8.1. El núcleo sigue diciendo «versión 0.8» (los textos
de VER y del menú Inicio no cambian: lo que se instala lo dicen los paquetes).

Probado a mano en QEMU (un «q35» como el VirtualBox de Carlos): el sistema
instalado del CD 0.8 (el mismo `.iso`), con el catálogo firmado de verdad en un
servidor de aquí, avisa «Hay 2 actualizaciones», las pone, reinicia con el
núcleo nuevo («El núcleo nuevo ha arrancado bien»; el de antes, en
`NUCLEO.ANT`), instala `clicgest` (y con él `tls`) desde «Programas y
actualizaciones», ClicGest sale en el menú Inicio y, al entrar con una cuenta
que no existe, habla TLS 1.2 con clicgest.es (la cadena comprobada) y dice «El
correo o la contraseña no son correctos» (el 401 de su API).

### El paquete (.HPQ)

Un archivo con dos partes: **una cabecera de texto** (página 437, líneas con CR
LF) y, detrás, **los archivos tal cual**, uno detrás de otro, en el orden de la
cabecera:

```
HPQ 1
nombre=oficina
version=1.0
descripcion=La oficina de Hispa-386: Facturas, Pluma, Cuentas y Mirador
necesita=hvprun >= 0.7
choca=
archivo=\OFICINA\FACTURAS.HVP 172610 4c1d...e9 (su SHA-256, en 64 cifras)
archivo=\OFICINA\PLUMA.HVP 128402 90ab...17
...
fin
```

- **`nombre`**: hasta 8 letras (`a-z`, cifras, `-`, `_`): es también el nombre de
  su registro (`OFICINA.PQI`). **`version`**: números con puntos, que se comparan
  número a número (la 0.10 es más nueva que la 0.9).
- **`necesita`** (las **dependencias**) y **`choca`** (los **conflictos**): una
  lista separada por comas, cada uno con su versión si hace falta: `base >= 0.7,
  nucleo >= 0.8, hvprun` (con `>=`, `<=`, `=`, `>` y `<`; sin nada, cualquier
  versión). **`nucleo`** es el núcleo **que está en marcha** (su versión la da la
  llamada 15): un programa que use llamadas nuevas lo pide así.
- **`archivo`**: adónde va (una ruta entera de la unidad del sistema, en 8+3:
  `\HISPA\BLOC.BIN`, `\OFICINA\PLUMA.HVP`; no en `\HISPA\PAQUETES`, que es la base
  de lo instalado), lo que mide y su **SHA-256**.
- Lo que PAQUETES no conoce lo deja pasar: así caben cosas nuevas sin cambiar de
  formato. Lo que se firma es el **catálogo**, que lleva el SHA-256 de cada
  paquete entero (más abajo, «La firma»): el paquete no lleva firma propia.

El **SHA-256** está escrito en Castel (`nucleo32/sha256.cas`, el módulo `Sha256`:
`empezar`, `añadir` y `acabar`, de FIPS 180-4), para los programas del anillo 3.

### El catálogo (CATALOGO.TXT)

Al lado de los paquetes, uno por línea (puede haber varias versiones del mismo):

```
HPQ-CATALOGO 1
paquete=oficina 1.0 OFICINA.HPQ 798859 0d4f...a2 La oficina de Hispa-386: ...
```

El nombre, la versión, el archivo, **lo que mide y el SHA-256 del paquete
entero** (cabecera incluida) y la descripción. Un paquete que se trae por el
catálogo tiene que medir eso y dar esa suma, además de las de sus archivos.

**Los paquetes del sistema** (0.8.6): detrás, una línea `sistema=nombre` por
cada paquete que va con el sistema (los de `SISTEMA` de `tools/hpq.py` y
`escudo`: `DEL_SISTEMA`; no los opcionales, como navega, pdf, comprim,
mirador o clicgest, ni las firmas de Escudo, que trae Escudo). `PAQUETES
ACTUALIZA` (sin nombres: «Actualizar todo») **instala también los del sistema
que no estén** («Nuevo del sistema: accesori»): así un equipo que viene de una
versión de antes recibe los que salieron después (accesori, sonido y wifi en
la 0.8.5; escudo). Lo que se quita a propósito (`PAQUETES QUITA`) queda en
`C:\HISPA\PAQUETES\QUITADOS.TXT` y ACTUALIZA no lo vuelve a poner; `PAQUETES
INSTALA` lo borra de ahí. `PAQUETES ESTADO` los marca (`p|nombre||versión|...|tipo|nuevo`)
y la bandeja los cuenta entre las actualizaciones; en «Programas y
actualizaciones» salen en **Pendientes** con «(nuevo)» en la columna de lo
instalado. Un PAQUETES de antes no mira esas líneas: un equipo con la 1.2 se
pone al día en dos veces (la primera trae PAQUETES 1.3; tras reiniciar, la
bandeja avisa de los nuevos del sistema y «Actualizar todo» los pone).

**La serie** (22/11/2026, rama `usuarios`, por la revisión de seguridad: M3).
La segunda línea del catálogo firmado es `serie=N`: la pone `hpq.py firma` (y
`catalogo --clave`), dentro de lo firmado, y la sube cada vez (la de antes más
uno y, como poco, los segundos desde 1970: sube aunque `catalogo` haya rehecho
el archivo; `--serie N` para las pruebas). PAQUETES 1.4 apunta la más alta que
ha visto en `C:\HISPA\PAQUETES\SERIE.TXT` y **no usa un catálogo de Internet
con la serie más baja** (o sin serie, si ya ha visto una): «el catálogo de
Internet es más viejo (serie 50) que el último que se ha usado (serie 100): no
se usa». Así nadie le puede servir otra vez un catálogo viejo, firmado de
verdad, con versiones que tenían fallos ya arreglados. Uno de una carpeta del
equipo (el CD, una memoria USB) más viejo se usa, con un aviso (lo ha puesto ahí
quien está delante). Un PAQUETES de antes no mira esa línea.

**Los grupos** (25/11/2026, rama `paq-grupos`, para la 0.8.13: PAQUETES
**1.9**; Carlos: «poder instalar paquetes enteros como Toda la Oficina, Todo
Internet y redes»). Detrás de las de `sistema=`, una línea por grupo, firmada
con lo demás:

```
grupo=oficina pluma,cuentas,oficina,pdf,agenda,bloc,pintura,accesori Toda la Oficina|Pluma, Cuentas, ...
```

El código (hasta 12 letras: `PAQUETES INSTALA GRUPO=oficina`), sus paquetes
con comas (un paquete puede estar en varios grupos) y, tras un espacio, el
nombre y la descripción separados por `|`. Los grupos están en `GRUPOS` de
`tools/hpq.py` y `catalogo` solo escribe los paquetes que hay en la carpeta
(`hpq.py grupos [CARPETA]` los enseña). Los de ahora:

| Código | Nombre | Lleva |
|---|---|---|
| oficina | Toda la Oficina | pluma, cuentas, oficina, pdf, agenda, bloc, pintura, accesori |
| internet | Todo Internet y redes | red, tls, navega, correo, ssh, tailscal, wifi |
| juegos | Todos los juegos | juegos, sonido, win32 |
| multimedia | Multimedia | reproduc, sonido, mirador, pintura, pdf |
| herramientas | Herramientas | comprim, termo, compat, accesori, consola |
| seguridad | Seguridad | escudo, escbase, escmes, escdia |

- `PAQUETES GRUPOS`: cada grupo, cuántos tiene instalados, lo que falta (en K)
  y lo que lleva («(sí)» lo instalado; «(no está en el catálogo)»).
- `PAQUETES INSTALA GRUPO=oficina`: pone lo que falte, con lo que necesite
  delante (un solo plan, con sus sumas y su barra); lo que no se pueda (no
  está en el catálogo, o lo que necesita no se puede poner) va a los fallos y
  se sigue con lo demás. Al final: `Grupo oficina: 3 instalados, 4 ya
  estaban, 1 fallos.` y una línea `  fallo nombre: por qué` por cada uno.
- `PAQUETES QUITA GRUPO=oficina` (solo un administrador, como instalar): se
  quedan lo del sistema (`sistema=`), lo imprescindible, lo que es también de
  otro grupo que está entero y lo que necesita un programa que se queda; dice
  por qué se queda cada uno (`  se queda pluma: es también de «...», que está
  entero`).
- `PAQUETES FICHAS /CATALOGO` da `g|código|nombre|descripción|p1,p2...|lo que
  sale al quitarlo` para la ventana.
- **Un PAQUETES de antes de la 1.9 no mira las líneas `grupo=`** (solo
  conoce `paquete=`, `tipo=`, `sistema=` y `serie=`): sigue instalando igual
  con el catálogo nuevo; `INSTALA GRUPO=...` le parece un paquete que no está.
- **La ventana** («Programas y actualizaciones», PROGRAMA.BIN): una pestaña
  más, **Grupos (n)** (`PROGRAMA /GRUPOS`): cada grupo en el árbol, con
  `[+]`/`[-]` para ver lo que lleva, cuántos tiene («4 de 7») y su botón:
  «Instalar todo (N paquetes, X MB)», «Faltan 3 de 7: instalar lo que falta
  (X MB)» o «Ya está todo»; al acabar, el resumen en una ventanita
  (instalados, ya estaban y los fallos con su motivo). «Quitar grupo...»,
  solo para un administrador y con confirmación (dice lo que sale). A un
  usuario normal el botón le dice «Instalar: solo un administrador» y la
  ficha, que un usuario normal puede poner al día lo instalado.
- **(RUEDA) La rueda, en la ventana**: PROGRAMA.BIN no atendía el suceso de
  la rueda (desde que sustituyó a ACTUALIZ.BIN en la 0.8.5; en Pluma, el Bloc
  o Mi equipo, sí): ahora desplaza la lista que hay debajo de la flecha
  (tres renglones por paso), y fuera de ellas, el árbol; Ctrl+rueda, la
  letra. De paso: tampoco la atendían la Calculadora (la cinta), el Reloj
  (las vueltas del cronómetro) y el Wi-Fi (la lista de redes: cambia de red,
  una por paso); el Mapa de caracteres, el Panel de control y el Asistente
  no tienen nada que desplazar.

### Lo instalado: C:\HISPA\PAQUETES

Un **registro por paquete**, `NOMBRE.PQI`: **la cabecera de su paquete, tal
cual** (qué es, qué versión, qué necesita, qué archivos dejó y sus sumas). Con eso
se actualiza (lo que la versión nueva ya no trae se quita), se quita limpiamente
y se comprueba. Además, si hacen falta: `DIARIO.TXT` y `HECHO.TXT` (una
instalación a medias, abajo), `ORIGEN.TXT` (de dónde traer los paquetes, si no se
quiere que lo busque) y `BAJADAS` (lo traído de Internet).

**INSTALAR deja apuntado lo que instala**: `usb.sh` hace con `hpq.py` los
paquetes del sistema y sus registros, que van con lo que se instala (en la
memoria, en `\INSTALA\PAQUETES`), y `CARPETAS.TXT` los manda a
`HISPA\PAQUETES` (desde la 0.8, `CARPETAS.TXT` admite también una carpeta
**dentro de `\HISPA`**: `ARCHIVO.EXT=HISPA\CARPETA`). Así, en un sistema recién
instalado, `PAQUETES LISTA` ya dice los ocho paquetes del sistema y `PAQUETES
COMPRUEBA` los encuentra iguales.

### El programa PAQUETES

En el intérprete de órdenes (o en la Consola del escritorio):

| Orden | Qué hace |
|---|---|
| `PAQUETES LISTA` | lo instalado: nombre, versión y descripción |
| `PAQUETES CATALOGO` | lo que hay para instalar (la versión más nueva de cada uno), y si está instalado o hay una más nueva |
| `PAQUETES INSTALA nombre...` | lo instala del catálogo (la versión más nueva), **con lo que necesite, antes y en orden** |
| `PAQUETES INSTALA X:\PAQUETES\A.HPQ` | instala ese archivo (lo que necesite, del catálogo de su carpeta, si lo tiene, o del de siempre) |
| `PAQUETES ACTUALIZA [nombre...]` | pone al día todo lo instalado (o eso): lo que tenga una versión más nueva en el catálogo |
| `PAQUETES QUITA nombre...` | lo quita: sus archivos, su registro y las carpetas que se queden vacías; no, si otro lo necesita |
| `PAQUETES MIRA A.HPQ` | lo que lleva un paquete, y si está sano |
| `PAQUETES COMPRUEBA` | si los archivos instalados siguen como se instalaron (su SHA-256) |
| `PAQUETES ESTADO` | lo instalado y lo del catálogo, una línea por paquete, para otro programa (la ventana); desde la 1.1, con su tipo al final |
| `PAQUETES LISTA /TIPO` | (PROGRAMAS) lo instalado, por tipos (Sistema, Oficina, Internet y red...), y al final los programas sueltos |
| `PAQUETES REPARA [nombre...]` | (PROGRAMAS) comprueba las sumas de lo instalado (todo, o eso) y vuelve a poner **solo lo dañado** (lo cambiado y lo que falta), del paquete de la misma versión |
| `PAQUETES ARCHIVOS nombre` | (PROGRAMAS) sus archivos: lo que mide cada uno y si está `bien`, `CAMBIADO` o `FALTA` |
| `PAQUETES SUELTOS` | (PROGRAMAS) los programas que no son de ningún paquete (`.EXE`, `.BIN`, `.HVP` en la raíz, `\HISPA`, `\HISPA32` y `\PROGRAMS`, con sus subcarpetas) |
| `PAQUETES FICHAS [/CATALOGO]` | (PROGRAMAS) todo lo de lo instalado y lo suelto (y, con /CATALOGO, lo del catálogo), una línea cada uno, para la ventana |
| `PAQUETES QUITA nombre /DEPENDIENTES` | (PROGRAMAS) lo quita, y antes lo que lo necesite (y lo que necesite a eso), cada uno su todo o nada |
| `/DESDE=carpeta` o `/DESDE=http://...` | de dónde traer los paquetes |
| `/FORZAR` | quitar aunque otro lo necesite; poner una versión igual o más vieja que la instalada |

**De dónde.** Lo que diga `/DESDE=`; si no, la primera línea de
`C:\HISPA\PAQUETES\ORIGEN.TXT`; si no, la carpeta **`\PAQUETES`** de la primera
unidad que tenga un `CATALOGO.TXT` (primero las memorias USB: la de arranque de
la 0.8 lleva todos los paquetes del sistema); y si no, Internet:
`http://actualiza.hispados.es/pentium/`.

**Antes de tocar nada**, PAQUETES hace el plan entero: lo que se pide y lo que
necesita (la versión más nueva del catálogo que cumpla, si lo instalado no
cumple; las dependencias se siguen hasta 16 niveles, y una en círculo no se
repite), y mira que **nada choque** (con lo instalado o entre sí, en los dos
sentidos) y que **ningún archivo sea de otro paquete**. Luego **comprueba las
sumas** de todos los paquetes del plan (el paquete entero contra el catálogo, y
cada archivo contra su cabecera): con una sola mala, no se instala nada y el
disco queda igual. Y también **mira que quepa**.

**O todo o nada** (cada paquete): lo que se va a hacer se apunta antes en
**`DIARIO.TXT`** (las carpetas que hay que hacer, los archivos que se ponen
—diciendo si ya estaban— y los que se quitan); los archivos nuevos se escriben
**aparte**, en la carpeta de su destino (`HPQnnnnn.NUE`), volviendo a comprobar
su suma; y solo entonces se cambian: lo de antes se **aparta** (`HPQnnnnn.VIE`) y
lo nuevo se pone en su sitio, cambiando nombres. El registro (`NOMBRE.PQI`) es el
último. Con todo cambiado, el diario pasa a **`HECHO.TXT`**: desde ahí ya no se
deshace; se borra lo apartado, las carpetas vacías, y el diario. Si algo falla a
mitad (el disco lleno, un archivo que no se deja), se deshace en el momento. Y
si **se va la luz** a mitad, la próxima vez que se use PAQUETES (cualquier orden)
ve el diario y **lo deshace**: lo apartado vuelve a su sitio, lo nuevo se borra,
y lo dice. (Si se va mientras se escribe un `.NUE`, quedan clusters sueltos que
`fsck` recoge, como con cualquier archivo a medio escribir: lo instalado sigue
entero.) Cuando hay que instalar varios paquetes, cada uno es su propio todo o
nada, en orden: si falla el tercero, los dos primeros (lo que necesitaba) quedan
instalados, y se dice.

**El gancho de la red** (cómo era; hoy lo hace `DESCARGA.BIN`, el de verdad:
«Por Internet», abajo). PAQUETES no sabe de TCP/IP: para traer de Internet el
catálogo y cada paquete, a `C:\HISPA\PAQUETES\BAJADAS`, lanza el programa
**`DESCARGA.BIN`** (la orden de descargar de la red: su nombre tiene que caber en
8+3) con dos argumentos, **`URL DESTINO`**, lo espera, y vale si acaba con el
código 0 y el archivo está. Si no está, lo dice («hace falta la red»). Si la red
diera la descarga como **llamada al sistema** en vez de como programa, basta con
poner su número en `LLAMADA_DESCARGAR` (`upaquete.cas`): se llama con EBX = la
URL y ECX = el archivo de destino, y un error es lo de siempre. Lo traído se
comprueba igual (el SHA-256 del catálogo y los de los archivos). Las pruebas lo
ejercitan con un `DESCARGA` de mentira que copia de la memoria USB.

### El tipo de cada paquete (PROGRAMAS, 21/11/2026)

Cada paquete dice **de qué tipo es**: con eso, «Programas instalados» los
agrupa y el menú Inicio («Todos los programas», rama pentium-menu) hace sus
carpetas. Es un campo más de la cabecera del `.HPQ` (y, por tanto, del
registro `.PQI`):

```
HPQ 1
nombre=navega
version=0.2
descripcion=El Navegador: la web de hoy (NetSurf con JavaScript)...
tipo=internet
necesita=base >= 0.8.3, red >= 0.8.1, tls >= 0.8.1
...
```

y, en el catálogo, **una línea aparte por paquete**, detrás de las de
`paquete=` (un PAQUETES de antes no la mira, y la línea de cada paquete sigue
como era):

```
HPQ-CATALOGO 1
paquete=navega 0.2 NAVEGA.HPQ 9123456 3f0a... El Navegador: ...
paquete=clicgest 0.2.3 CLICGEST.HPQ 412345 9b1c... ClicGest: ...
tipo=clicgest terceros
tipo=navega internet
```

**Los tipos** (el código es lo que se escribe; en este orden salen):

| Código (`tipo=`) | Nombre (carpeta del menú, apartado de la ventana) | Paquetes |
|---|---|---|
| `sistema` | Sistema | base, paquetes, equipo, hvprun |
| `oficina` | Oficina | bloc, oficina, pdf |
| `internet` | Internet y red | red, tls, navega, ssh, tailscal, wifi |
| `juegos` | Juegos y emuladores | (los emuladores, cuando lleguen) |
| `multimedia` | Multimedia | sonido, mirador, pintura |
| `seguridad` | Seguridad | escudo |
| `windows` | Programas de Windows | win32 |
| `herramientas` | Herramientas | consola, accesori, comprim |
| `desarrollo` | Desarrollo | ejemplos |
| `terceros` | Programas de terceros | clicgest |
| `otros` | Otros | (el que no dice nada ni se sabe) |

Y aparte, solo en la ventana (no es un tipo de paquete): **«Programas de
terceros (sin paquete)»**, los programas copiados a mano.

- **Compatible hacia atrás.** Vale el código o el nombre (`tipo=Internet y
  red`), sin mirar mayúsculas. Si la cabecera no lo trae (los paquetes de antes
  de la 0.8.4, los de otros repositorios), vale el del catálogo y, al
  instalarlo, **PAQUETES lo apunta en su registro** (`tipo=...` antes del
  `fin` del `.PQI`); si tampoco, **se deduce del nombre** (la tabla de arriba:
  `TIPO_POR_NOMBRE` en `tools/hpq.py` y en `upaquete.cas`); y si no, `otros`.
  Así, en un sistema instalado antes, todo sale en su sitio sin reinstalar.
- **Para el menú Inicio** (pentium-menu): la carpeta de un programa es el
  `tipo=` del registro `.PQI` del paquete que deja su `.MNU` (o, si no lo
  dice, la tabla por nombre; si no, «Otros»). Un `.MNU` puede llevar su propio
  `tipo=` (el mismo código), que manda (accesos.cas e inicio.cas de
  pentium-menu, ya fusionada aquí, lo hacen así).
- **El tipo puede ir solo en el catálogo**: `hpq.py catalogo` pone la línea
  `tipo=` de cada paquete (de su cabecera o de la tabla), así que un paquete
  que no cambia (ClicGest 0.2.3) no hay que rehacerlo ni subirle la versión.
- `hpq.py crea ... --tipo internet` lo pone en la cabecera; `hpq.py tipos`
  dice la tabla; `hpq.py mira` dice el tipo; `hpq.py linea` da las dos líneas
  (la del paquete y la de su tipo). Los paquetes del sistema y los opcionales
  lo llevan todos (del nombre, con la tabla).
- **Imprescindibles**: `base`, `red` y `paquetes` no se quitan nunca (ni con
  `/FORZAR`): PAQUETES lo dice y por qué. Un paquete de otro puede pedirlo con
  `imprescindible=si` en su cabecera.

### La ventana: «Programas y actualizaciones» con pestañas (PROGRAMA.BIN)

![Programas y actualizaciones: Instaladas](pentium/programas1.png)
![Pendientes](pentium/programas-pendientes.png)
![Sin instalar](pentium/programas-sininstalar.png)
![Buscar](pentium/programas-buscar.png)
![Actualizar todo con un núcleo nuevo: reiniciar](pentium/programas-reiniciar.png)
![El menú Inicio: Programas instalados y Actualizar](pentium/programas-menu.png)

**Una sola ventana** para todo lo de los programas (petición de Carlos del
21/11: lo instalado por tipos para desinstalarlo, y las actualizaciones
organizadas): `PROGRAMA.BIN` (`uprogram.cas`, con los controles del sistema:
pestañas y rejilla; del paquete `paquetes` 1.2). Cuatro pestañas, cada una
con **cuántos tiene** («Pendientes (3)»):

| Pestaña | Qué tiene | Botones |
|---|---|---|
| **Pendientes** (la de por omisión) | lo instalado con una versión más nueva en el catálogo (columnas «Instalada» y «Hay»); sin nada, «Todo está al día» | **Actualizar** (el elegido), **Actualizar todo**, Ver archivos |
| **Al día** | lo instalado que ya está en su última versión | Desinstalar..., Reparar, Ver archivos |
| **Instaladas** | todo lo instalado y, al final, los programas sueltos | Desinstalar... (o Borrar...), Reparar, Ver archivos |
| **Sin instalar** | lo del catálogo que no está instalado (los opcionales: navega, clicgest, ssh, tailscal, win32...) | **Instalar** |

En todas, **un árbol por tipos** (cada tipo con cuántos tiene y lo que
ocupan; `[+]`/`[-]` lo abre y lo cierra). Arriba, **la búsqueda** (con su
lupa), común a las cuatro: filtra al escribir por nombre, qué es o tipo, sin
mirar tildes ni mayúsculas (`contiene` de controles.cas), y las cuentas de
las pestañas son las de lo que se encuentra; Esc la borra. A su derecha, de
dónde son los paquetes (y «firma buena»).

**Se abre** en la pestaña que toca: `PROGRAMA [/PENDIENTES | /ALDIA |
/INSTALADAS | /SININSTALAR]` (o `ACTUALIZ` con lo mismo). En el menú Inicio
nuevo (inicio.cas), «Actualizar» (columna derecha, y «Programas y
actualizaciones» en Todos los programas › Sistema), el dock y el aviso de la
bandeja («Verlas») lanzan `ACTUALIZ.BIN`, que abre esta ventana en
**Pendientes** (la ventana vieja de `uactual.cas` queda solo si
`PROGRAMA.BIN` no está; `ACTUALIZ /BANDEJA` sigue igual); «Programas
instalados» (columna derecha y Sistema: `ruta_instalados()` =
`\PROGRAMA.BIN /INSTALADAS`) y **Configuración › «Programas...»** la abren
en **Instaladas**.

Abajo, en «Detalles», el elegido: su paquete, su tipo, su versión (y la
nueva, si la hay), **lo que ocupa en el disco** (y cuántos archivos), **cuándo
se instaló** (la fecha de su registro), **lo que necesita** y **lo que lo
necesita**; de uno sin instalar, lo que se trae. A la derecha, sus botones y
**lo que ocupan todos los programas y lo libre en el disco** (con su barra).
Instalar y actualizar van con la barra de PAQUETES (bajando, comprobando,
instalando) y, si cambia el núcleo, ofrecen reiniciar.

- **Desinstalar...** pide confirmarlo. Si otros lo necesitan, lo dice y
  ofrece quitarlos también («Hay programas que necesitan letras: saludo,
  extra... ¿Quitarlos también?» › «Quitar los 3»: `PAQUETES QUITA letras
  /DEPENDIENTES`). Lo imprescindible (base, red, paquetes, y lo que lo
  necesite) no se puede quitar, y se explica. Mientras se quita, **una barra**
  con lo hecho (archivo a archivo: `AVANCE.TXT`); si se corta, el diario de
  PAQUETES lo deshace la próxima vez.
- **Reparar**: `PAQUETES REPARA nombre` (comprueba las sumas y vuelve a poner
  lo dañado).
- **Ver archivos**: la pestaña «Archivos», con cada uno y su estado
  (`PAQUETES ARCHIVOS`): lo cambiado o lo que falta, en naranja y con su
  palabra.
- **Los programas sueltos** (los `.EXE` de Windows, los `.BIN` y `.HVP`
  copiados a mano en la raíz, `\HISPA`, `\HISPA32` y `\PROGRAMS`, con sus
  subcarpetas, que no son de ningún paquete) salen en «Programas de terceros
  (sin paquete)», con **Borrar...**: a la Papelera del explorador
  (`EQUIPO /BORRAR`); sin Mi equipo instalado, se borra del todo (y se avisa
  antes).

![Desinstalar letras: otros lo necesitan](pentium/programas-dependen.png)
![La barra mientras se quita](pentium/programas-barra.png)
![Los archivos de un paquete: uno cambiado](pentium/programas-archivos.png)
![base no se puede quitar](pentium/programas-imprescindible.png)
![Un programa suelto: a la Papelera](pentium/programas-suelto.png)

Probado en QEMU (`castel/pruebas.sh`, parte 24, `SOLO=programas`: 19
comprobaciones de la Consola y del disco desde fuera y 18 capturas de la
ventana y del menú Inicio: Instaladas desde Configuración, Pendientes desde «Actualizar»,
Sin instalar e Instalar, la búsqueda, Actualizar, desinstalar con lo que lo
necesita y su barra, los archivos, reparar y borrar un suelto).

Con el teclado: las flechas andan por el árbol (izquierda y derecha cierran y
abren un tipo), Ctrl+Tab cambia de pestaña, escribir busca (Ctrl+F o F3: la
búsqueda; Esc la borra), Supr desinstala o borra, Intro abre un tipo, enseña
los archivos o instala, F5 busca novedades, Alt+P/V/Y los menús;
el botón derecho, el menú del programa. Como la de las actualizaciones, no sabe
de paquetes: lanza `PAQUETES FICHAS /CATALOGO` (una línea por paquete:
`f|nombre|versión|tipo|octetos|archivos|fecha|imprescindible (por qué)|necesita|lo necesitan|descripción`;
una por suelto, `s|ruta|octetos|fecha`; `u|letra|total K|libre K`; y, con
`/CATALOGO`, `o|de dónde|firmado` y la más nueva de cada uno del catálogo,
`c|nombre|versión|tipo|octetos|descripción`) con su
salida a `C:\HISPA\PAQUETES\PROGRAMA.TXT`. `PROGRAMA /LENTO` (para las
pruebas) hace que PAQUETES vaya despacio al quitar, para ver la barra.

### La ventana de antes: ACTUALIZ.BIN

*(PROGRAMAS, 21/11: desde la 1.2 de `paquetes`, `ACTUALIZ.BIN` abre la ventana
unificada de arriba, `PROGRAMA.BIN`, en «Pendientes»; lo que sigue es la
ventana de antes, que queda solo si `PROGRAMA.BIN` no está, y `ACTUALIZ
/BANDEJA`, que no cambia.)*

![Programas y actualizaciones](pentium/actualizaciones.png)

En el menú Inicio, **«Actualizar»** (encima de Configuración) abre
`ACTUALIZ.BIN` (`uactual.cas`): la lista de lo instalado y de lo que hay en el
catálogo, con la versión instalada, la que hay (en verde si es más nueva) y lo
que es; y tres botones: **Instalarlo** (o **Actualizarlo**, si ya está y hay una
más nueva), **Quitarlo** y **Actualizar todo**. Con el teclado: las flechas
eligen, Intro instala, Supr quita, F5 vuelve a mirar. La ventana no sabe de
paquetes: lanza PAQUETES (`PAQUETES ESTADO`, una línea por paquete fácil de
leer: `p|nombre|instalada|la del catálogo|descripción`; `PAQUETES INSTALA
nombre`...) con lo que escribe mandado a un archivo (`VENTANA.TXT`, en la base,
que luego borra), y enseña abajo las últimas líneas de lo que ha dicho: las
dependencias, las sumas y el todo o nada son los de PAQUETES.

**El intérprete encuentra lo instalado**: en un sistema instalado, el `PATH` de
fábrica de ORDENES lleva además `C:\HISPA` (`C:\;C:\HISPA`), así que un programa
que trae un paquete se lanza por su nombre desde cualquier carpeta.

### tools/hpq.py

```
python3 tools/hpq.py crea SALIDA.HPQ --nombre bloc --version 0.8 --descripcion "El Bloc de notas" \
        --necesita "base >= 0.7" BLOC.BIN='\HISPA\BLOC.BIN'
python3 tools/hpq.py catalogo CARPETA        # CATALOGO.TXT con los .HPQ de la carpeta
python3 tools/hpq.py mira A.HPQ              # lo que lleva, y sus sumas
python3 tools/hpq.py registro A.HPQ A.PQI    # su registro (la cabecera)
python3 tools/hpq.py sistema SALIDA CARPETA...   # los paquetes del sistema (lo usa usb.sh)
```

**Los paquetes del sistema** (`hpq.py sistema`, de lo mismo que se instala):

| Paquete | Versión | Lleva | Necesita |
|---|---|---|---|
| `base` | 0.8.3 | `NUCLEO.BIN`, `ORDENES.BIN`, `ASISTE.BIN`, `INSTALAR.BIN`, `LEEME.TXT` (en `\HISPA` y en la raíz), `MANUAL.TXT`, `BOOT.IMG`, `CORE.IMG` | — |
| `bloc` | 1.0 (BLOC: el Bloc de notas 1.0, sección 14 quindecies) | `BLOC.BIN` | base >= 0.7 |
| `consola` | 0.7 | `CONSOLA.BIN` | base >= 0.7 |
| `equipo` | 0.8.3 | `EQUIPO.BIN` (Mi equipo) y `DISPOSIT.BIN` (el Administrador de dispositivos) | base >= 0.8.3 |
| `ejemplos` | 0.8.2 | `HOLA.BIN`, `ECO.BIN`, `PRUEBA.BIN`, `BUCLE.BIN`, `MUESTRA.BIN` (los controles de las ventanas) | base >= 0.8.2 |
| `paquetes` | 1.2 | `PAQUETES.BIN`, `ACTUALIZ.BIN` (su ventana), `PROGRAMA.BIN` (la ventana con pestañas) | base >= 0.8.2, nucleo >= 0.7 |
| `hvprun` | 0.10 | `HVPRUN.BIN` | base >= 0.7 |
| `oficina` | 1.1 | `\OFICINA\`: `FACTURAS.HVP`, `PLUMA.HVP`, `CUENTAS.HVP`, `MIRADOR.HVP`, `DATOS.HVP`, `LECTOR.HVP`, `PUBLICA.HVP`, `PRESENTA.HVP`, `TIPOS.DAT`, `TIPOS12.DAT`, `TIPOS24.DAT`, `TIPOS32.DAT`, `DICCIO.DAT` | hvprun >= 0.10 |
| `pintura` | 1.0 | `\OFICINA\PINTURA.HVP` | hvprun >= 0.10 |

Y uno que no va con el sistema (`hpq.py opcionales`, la lista `OPCIONALES`: se
instala desde «Programas y actualizaciones»): `navega` 0.1, **el Navegador**
(`\HISPA\NAVEGA\...` y su acceso en `\HISPA\MENU`; necesita base >= 0.8.3,
red y tls: sección 14 ter).

(`GRUB.CFG`, `HISPA.INI` y `MBR.ANT` no son de ningún paquete: son de este equipo.)
Para publicar una actualización: hacer el paquete con su versión nueva, ponerlo
con los demás, `hpq.py catalogo` y subir la carpeta (a la memoria USB o, cuando
haya red, a `actualiza.hispados.es/pentium/`).

### Por Internet (la tarde del 20/11)

**El servidor.** `http://actualiza.hispados.es/pentium/` (el VPS sirve
`/www/hispados` con ese nombre; la carpeta `pentium` va al lado de los `.paq` de
Hispa-DOS): los `.HPQ`, su `CATALOGO.TXT` y la firma, `CATALOGO.FIR`. Lo hace
**`nucleo32/actualiza.sh CARPETA CLAVE_PRIVADA`** (los mismos paquetes que van
en la memoria USB y en el CD, hechos de lo que se instala, y el catálogo
firmado; al acabar comprueba la firma con la clave pública del sistema). Para
publicar una versión nueva: subir su número en `tools/hpq.py` (`SISTEMA`), hacer
`actualiza.sh` otra vez y copiar **la carpeta entera** (los paquetes y el
catálogo van juntos: si no, las sumas no cuadran y no se instala).

**De dónde.** Igual que antes (`/DESDE=`, `ORIGEN.TXT`, la carpeta `\PAQUETES` de
una unidad con catálogo, primero las memorias USB) y, si no, Internet. Lo trae
**`DESCARGA.BIN`** (la orden DESCARGAR de la sección 14) a
`C:\HISPA\PAQUETES\BAJADAS`: el catálogo, su firma y cada paquete, cada vez
(«Buscar novedades» es eso: traer el catálogo otra vez).

### La firma

Todo va por **HTTP sin cifrar**, así que cualquiera en el camino podría
cambiar lo que llega. Por eso el catálogo va **firmado con Ed25519** (RFC 8032):
el catálogo lleva el tamaño y el SHA-256 de cada paquete, y cada paquete los de
sus archivos, así que con firmar el catálogo queda atado todo.

- **`CATALOGO.FIR`**, al lado del catálogo: una línea, `ed25519 ` y las 128
  cifras hexadecimales de la firma de `CATALOGO.TXT` tal cual (octeto a octeto).
- **La clave pública va dentro del sistema**: `nucleo32/clave.cas` (el módulo
  `Clave`: sus 32 octetos y su huella, las 16 primeras cifras, que PAQUETES
  dice al comprobar). **La privada no está en el repositorio**: en el VPS, en
  `/root/.claude/Secretos/hispa-pentium-firma.key` (permisos 600). Sin ella no
  se puede publicar nada que un Hispa-Pentium acepte de Internet.
- **Comprobarla**: `nucleo32/firma.cas` (el módulo `Firma`, en Castel: unas 600
  líneas, de dominio público el camino —el de TweetNaCl— y GPL lo escrito). Lleva
  su **SHA-512** (los números de 64 bits hechos de dos de 32) y las cuentas de la
  curva con los números módulo 2^255 − 19 en **32 trozos de 8 bits**, cada uno en
  un `ent32`: así ninguna cuenta pasa de 32 bits (Castel no tiene números de 64)
  y no hace falta ensamblador. Comprueba que S < L (el orden del grupo, como pide la RFC 8032: desde el
  21/11, la revisión de seguridad; antes solo S < 2^253, y la misma firma con
  S + L también pasaba) y que la clave es un punto
  de la curva. Tarda unos **0,25 s** en QEMU (24-30 tics).
- **Cuándo**: lo traído **de Internet** tiene que llevar firma, y buena: si no
  la trae («el catálogo de Internet no trae su firma») o no es buena («la firma
  del catálogo NO es buena: no se usa nada de él»), no se usa **nada** del
  catálogo. De **una carpeta**, si trae `CATALOGO.FIR` se comprueba igual (y con
  una mala, nada); sin ella se usa, como antes (la ha puesto ahí quien maneja el
  equipo). `PAQUETES ESTADO` dice `origen|...|firmado` y la ventana pone
  «(firma buena)» al lado del origen.
- **`PAQUETES FIRMA ARCHIVO`**: si `ARCHIVO.FIR` (el mismo nombre, con `.FIR`)
  es su firma buena, con la clave del sistema.
- **`tools/hpq.py`**: `clave PRIVADA` (una nueva: la privada al archivo, 600, y
  dice la pública), `publica PRIVADA [clave.cas]` (y el módulo de Castel),
  `firma CARPETA PRIVADA [--serie N]` (antes pone la serie: arriba),
  `catalogo CARPETA --clave PRIVADA` (hace el catálogo y lo firma) y
  `comprueba CARPETA PUBLICA`. Usa el módulo `cryptography` de Python.
- **Cambiar de clave** (si la privada se perdiera o se supiera): una nueva con
  `hpq.py clave`, `hpq.py publica ... clave.cas`, y sacar un `paquetes` nuevo
  firmado aún con la vieja (que lleva ya la clave nueva); luego, todo con la
  nueva.

### El núcleo nuevo, y volver al de antes

Cuando un paquete cambia **`\HISPA\NUCLEO.BIN`** (el `base`):

1. El de antes **no se borra**: queda en **`\HISPA\NUCLEO.ANT`** (el de justo
   antes de la última actualización).
2. PAQUETES escribe **`\HISPA\GRUBENV`** (el «bloque de entorno» de GRUB: 1.024
   octetos, texto y `#` hasta el final) con **`nuevo=1`**, y, si `GRUB.CFG` aún
   no la tiene, le añade al final la entrada **«Hispa-Pentium con el núcleo de
   antes»** (`--id anterior`, `NUCLEO.ANT`) y unas líneas que leen y escriben
   `GRUBENV` (`load_env`, `save_env`: el `CORE.IMG` de la 0.8 lleva `loadenv`):

   | `nuevo=` | Qué hace GRUB al arrancar |
   |---|---|
   | 1 | lo pasa a **2** y arranca el núcleo nuevo, como siempre |
   | 2 | (el nuevo no llegó a decir que arrancó) lo pasa a **3** y arranca **el de antes** |
   | 3 o 4 | sigue arrancando el de antes |
   | 0 | lo de siempre |

3. PAQUETES dice `reiniciar|...` y la ventana ofrece **«Reiniciar ahora»** o
   **«Más tarde»** (la llamada 66, que vacía los discos antes).
4. Al arrancar el escritorio de un sistema instalado, **`ACTUALIZ /BANDEJA`**
   mira `GRUBENV`: con `nuevo=2`, el núcleo nuevo ha arrancado: lo pone a **0** y
   lo dice («El núcleo nuevo ha arrancado bien»); con `nuevo=3`, GRUB ha vuelto
   al de antes: lo pone a **4** (para decirlo una sola vez) y lo dice («El nuevo
   no llegó a arrancar: se usa el de antes»).

Así, un núcleo nuevo que se cuelga, o que reinicia, o que no llega al
escritorio: **al reiniciar (aunque sea a mano), GRUB arranca solo el de antes**.
Probado en QEMU con un núcleo que se queda en `hlt` (parte 15 de las pruebas).
Se sigue con el de antes hasta que se instale otro núcleo (`PAQUETES INSTALA
... /FORZAR`, o uno más nuevo). En un disco instalado con la 0.7 (su `CORE.IMG`
sin `loadenv`), GRUB dice que no conoce `load_env` y sigue: la entrada del de
antes está igual en el menú, pero hay que elegirla a mano.

### El aviso de la bandeja

Al arrancar el escritorio de un sistema instalado (con `HISPA.INI`: no en el
primer arranque, que es el del asistente), el núcleo lanza, si está,
**`\HISPA\ACTUALIZ.BIN /BANDEJA`** (lo único nuevo en el núcleo: tres líneas
en `escritorio.cas`). Sin molestar: lo de `GRUBENV` (arriba); luego espera a
la red (hasta 90 s; sin red, se acaba sin decir nada), hace `PAQUETES ESTADO`
a su archivo (`BANDEJA.TXT`) y, **solo si hay algo más nuevo** que lo
instalado (o algo que contar del núcleo), saca una **ventanita abajo a la
derecha, encima de la bandeja**: «Hay N actualizaciones», con **«Verlas»** (abre
la ventana) y **«Ahora no»**; se va sola a los 45 s. (Un icono propio en la
bandeja, como el de la red, pediría más núcleo: la ventanita es un programa
del anillo 3.)

![El aviso de la bandeja](pentium/actualiza-bandeja.png)

### La ventana, con su barra

«Programas y actualizaciones» lanza PAQUETES **sin quedarse parada**
(`acabada`, cada 15 tics) y con **`/AVANCE`**: PAQUETES escribe en
`C:\HISPA\PAQUETES\AVANCE.TXT` una línea `hecho total texto` («Comprobando
la firma del catálogo», «Bajando BASE.HPQ», «Comprobando base», «Instalando
base»), y `DESCARGA /AVANCE=archivo` la pone al día cada 16 K mientras baja un
paquete (con lo que dice `Content-Length`): la ventana la lee y pinta la
**barra** (sin total, una franja que corre). Botones: **Instalarlo**
(o Actualizarlo), **Quitarlo**, **Actualizar todo** y **Buscar novedades**
(F5). Abajo, lo que dice PAQUETES (sin lo que dice DESCARGA de cada archivo).
**A la medida de la ventana**: al cambiarla de tamaño o maximizarla, la lista,
los mensajes, la barra y los botones se recolocan a su ancho y su alto (la
lista enseña más renglones), y lo que no cabe se corta con «...» (antes, con
la ventana maximizada, las descripciones y los mensajes se salían de su
recuadro: lo vio Carlos con la red de verdad, 20/11). Si el servidor aún no
tiene nada publicado (el catálogo da 404: `DESCARGA` acaba entonces con el
código 4), PAQUETES lo dice en llano: «Todavía no hay actualizaciones
publicadas en el servidor.»

![La ventana, con lo nuevo de Internet](pentium/actualiza-ventana.png)

**Lo que falta**: HTTPS (sección 14); buscar novedades cada cierto tiempo (hoy,
al arrancar y al pulsar); que la ventana deje elegir el origen; las
diferencias (hoy se baja el paquete entero); y una firma por paquete, para
los que se instalan sueltos de una carpeta.

## 14. La red por cable (la 0.8)

*20/11/2026.* La base para que un Hispa-Pentium instalado (el HP Mini 5103 de
Carlos, el primero) sea un equipo útil: **la red por cable**. Con el cable
enchufado, el sistema pide la IP solo (DHCP), el icono de la bandeja se pone
verde y, en la Consola, `IPCONFIG`, `PING` y `DESCARGAR http://...`.

### Cómo está repartida: un servicio del anillo 3

La red de verdad **no está en el núcleo**: es un programa del anillo 3, el
**servicio de red** (`RED.BIN`, `ured.cas`), con los controladores de las
tarjetas y la pila TCP/IP enteros, escritos en Castel. Así el núcleo apenas
crece (un módulo de 500 líneas, `red.cas`, y nueve llamadas; CASTEL, el
compilador escrito en Castel, está cerca de los límites de sus tablas con el
núcleo) y un fallo de la red acaba con el servicio, no con el sistema.

```
  PING, IPCONFIG, DESCARGAR...  (redes.cas)
        │  llamada 90: un pedido (cabecera de 8 palabras + hasta 8 K)
        ▼
  el núcleo (red.cas): cartero; espera la respuesta
        │  llamadas 92 (el pedido siguiente) y 93 (contestar)
        ▼
  RED.BIN, el servicio de red (anillo 3, con IOPL 3)
     ured.cas    el bucle: la tarjeta, el tiempo, los pedidos
     rtcp.cas    TCP
     rpila.cas   Ethernet, ARP, IPv4, ICMP, UDP, DHCP, DNS
     rtarjeta.cas  las tarjetas (e1000, RTL8139) y lo común
     ryukon.cas  la Marvell Yukon 88E8059 (HP Mini 5103)
     rrtl.cas    la Realtek RTL8111/8168 (ASUS GL553VD, Toshiba NB250)
     rmovil.cas  (MÓVIL) el móvil por USB: RNDIS y CDC-NCM (sección 14 undetricies)
     rbase.cas   puertos, PCI, el registro, orden de red, sumas
        │  puertos de E/S (IOPL 3), registros (llamada 95), DMA (94), IRQ (98)
        ▼
  la tarjeta de red
```

**El hueco de un pedido se coge de una vez (0.8.18).** El cartero guarda
cada pedido en un «hueco» (16) hasta que el servicio contesta. Hasta la
0.8.17 el hueco seguía «libre» mientras el programa lo llenaba (se copian
hasta 8 K, con las interrupciones puestas): si el reloj cambiaba de tarea
justo ahí y otro programa pedía algo, cogía **el mismo hueco**, y los dos
pedidos se mezclaban. Con el cable no pasaba (pide un programa a la vez);
con el Wi-Fi, `WIFI.BIN` pide sin parar (le pasa las tramas a `RED.BIN` por
la 90) a la vez que `DESCARGA` lee su conexión, y en una descarga de decenas
de megas acababa pasando: uno de los dos se quedaba esperando para siempre
(`DESCARGA`: «Bajando ESCBASE.HPQ: 2 %» sin fin y sin poder cancelar; o
`WIFI.BIN`: «el Wi-Fi se ha bloqueado») y `RED.BIN` recibía un pedido sin
pies ni cabeza, daba por ido a `WIFI.BIN` («RED.BIN ya no conoce este
Wi-Fi»), bajaba el enlace y cortaba la conexión (RST). Era lo que dejaba a
medias las firmas del Escudo (21 y 25 MB) en el Acer One 10 por Wi-Fi, y
solo eso: lo demás mide menos de 2 MB. Ahora el hueco se marca
«llenándose» con las interrupciones quitadas, antes de copiar nada; al
servicio no se le da un pedido cuyo dueño se haya ido mientras se copiaba, y
los huecos de una tarea que acaba quedan libres. Lo prueba la parte 71
(`SOLO=wifitcp`, `castel/pruebas_wifitcp.sh`): 40 MB con pérdidas por el
Wi-Fi simulado y 20 MB con la RTL8723BS contra su modelo.

**Lo que pone el núcleo** (`red.cas`, módulo `Red`; las llamadas, de la 90 a la
98: otra sesión usa de la 110 en adelante):

| EAX | Quién | Qué | Devuelve |
|---|---|---|---|
| 90 | un programa | **pedir a la red**: EBX, la cabecera (ocho palabras: la orden, sus datos y, en la octava, cuántos octetos van; la respuesta se escribe encima); ECX, los octetos (los que van y donde se dejan los que vuelven); EDX, cuántos caben. El programa espera (bloqueado) hasta que el servicio conteste. Si no hay servicio, el núcleo lo pone en marcha (una vez) y vuelve a pedir | la primera palabra de la respuesta (`SIN_RED` si no hay servicio) |
| 91 | el servicio | **apuntarse como servicio de red** (solo uno, y solo un programa que se llame `RED.BIN`): el núcleo le pone **IOPL 3** en las banderas que repondrá `iretd` (los puertos de E/S, y `cli`/`sti` para el bus PCI) | 0, o `EN_USO` |
| 92 | el servicio | **el pedido siguiente**, a EBX (`Pedido_red`: el hueco, su número de serie, la tarea, cuánto cabe en la respuesta, cuántos octetos trae, la cabecera; detrás, los octetos: caben 64 + 8.192); con ECX tics de espera si no hay ninguno (dormido; un pedido nuevo o la interrupción de la tarjeta lo despiertan antes). También los **avisos**: una tarea que había usado la red ha acabado (la orden `0xFFFF`) | 1, o 0 si no hay |
| 93 | el servicio | **contestar** al hueco EBX con la `Respuesta_red` de ECX (la serie, dónde están los octetos y la cabecera). Si el programa ya no espera (Ctrl+C), la serie no cuadra y se tira | 0 |
| 94 | el servicio | **EBX páginas seguidas de memoria física** (hasta 16, a cero, desde los 16 MB: `reservar_seguidos` de `marcos.cas`) a su vista, en `0xA0000000` y siguientes; su dirección física, a ECX | dónde se ven |
| 95 | el servicio | **los registros de un aparato** (de la dirección física EBX, ECX octetos; solo por encima de la memoria de verdad) a su vista, sin caché | dónde se ven |
| 96 | el servicio | **cómo está la red** (EBX: `RED_SIN_TARJETA`, `RED_SIN_CABLE`, `RED_BUSCANDO`, `RED_CONECTADA`), su IP (ECX) y el aparato PCI que hace DMA (EDX) | 0 |
| 97 | cualquiera | cómo está la red (lo que dijo el servicio con la 96) y, a EBX, la IP | `RED_...` (`RED_NADA`: no hay servicio) |
| 98 | el servicio | **la interrupción de su tarjeta** (EBX: 3, 5, 7, 9, 10 u 11; 0: ninguna): cuando llega, el núcleo **tapa esa línea** en el 8259, despierta al servicio y la destapa en su siguiente llamada 92 (el servicio ya ha visto la causa en la tarjeta) | 0 |
| 99 | un programa | **pedir al servicio TLS** (`TLS.BIN`): como la 90, pero el pedido va al servicio de las conexiones cifradas (más abajo, «HTTPS: el servicio TLS»). Si no está en marcha, el núcleo lo pone (una vez) | la primera palabra de la respuesta (`SIN_TLS`, `0xFFFFFFE3`, si no hay servicio) |

Si el servicio se acaba (o lo acaban), el núcleo **apaga el DMA de su tarjeta**
(el bit 2 de la orden PCI) antes de que su memoria vuelva a los marcos libres,
quita los registros de su vista, tapa su interrupción y contesta `SIN_RED` a
los que esperaban.

**Cuándo se pone en marcha el servicio**: al arrancar el escritorio, si hay una
tarjeta de red PCI (clase 02h: por el icono de la bandeja); con `conred` en la
línea del cargador, siempre; y, si no, la primera vez que un programa pide algo
a la red. Con **`sinred`** no se pone nunca (el arranque de emergencia de la
memoria USB y del disco instalado lo lleva). El núcleo lo carga de la unidad
del sistema (`\RED.BIN`, o `\HISPA\RED.BIN` en un sistema instalado), sin
terminal ni archivo de salida: no escribe en la pantalla; lo que pasa lo
**apunta** (6.000 octetos en su memoria, que `IPCONFIG /TODO` enseña) y lo
manda por el puerto serie (`red: ...`, lo que leen las pruebas). Si dice que
no hay tarjeta, sigue en marcha para contestarlo (y no se relanza).

### Las tarjetas

| Tarjeta | PCI | Cómo |
|---|---|---|
| Intel PRO/1000 (la familia 8254x, «e1000»: la 82540EM de QEMU y VirtualBox; y la 82574L) | `8086:100E` y otras 30 | registros en memoria (BAR0, 128 K); 32 descriptores de recepción con búferes de 2 K y 8 de envío; la MAC de `RAL`/`RAH` (o de la EEPROM). **Probada en QEMU.** |
| Realtek RTL8139 (y la D-Link DFE-538TX) | `10EC:8139`, `1186:1300` | por los puertos; anillo de recepción de 8 K (con WRAP) y cuatro búferes de envío. **Probada en QEMU.** |
| Marvell Yukon 2 «Optima» 88E8059 (la del HP Mini 5103; y la 88E8079) | `11AB:4381`, `11AB:4382` | pasada de la de Hispa-DOS (`drivers/hspred.asm`, docs/RED.md «Marvell Yukon 88E8059»): el mismo orden de registros y los mismos valores, por memoria; tres anillos (estado, recepción, envío) en páginas propias. **Sin probar en el equipo**: QEMU no la emula (y la de Hispa-DOS tampoco se ha probado aún allí). Cada paso de su puesta en marcha se apunta. |
| Realtek RTL8111/8168 y su familia, «r8169» (la RTL8111H del ASUS GL553VD, 10EC:8168 rev. 15h; la RTL810xE del Toshiba NB250, 10EC:8136; 8169, 8101/8102/8105/8106, 8411, 8117; y la D-Link DGE-528T) | `10EC:8168`, `8169`, `8136`, `8167`, `8161`, `2502`, `2600`; `1186:4300` | `rrtl.cas` (23/11, marcado «(RTL8168)»): pasada de la de Hispa-DOS (`r68_*` de `drivers/hspred.asm`, la que va en el Toshiba) con lo que docs/RED.md, «RTL8168: lo que falta para las revisiones modernas», dice que hace r8169 en las 8111E-VL/F/G/H/EP. Registros por la memoria (el BAR de memoria por debajo de 4 GB: el BAR2 de 64 bits en la 8168) o por los puertos (BAR0; `RealtekPuertos=SI` en `RED.INI` lo obliga); 16 descriptores de recepción con búferes de 2 K y 8 de envío. **Probada en QEMU** contra la RTL8139 en modo C+ (abajo); **sin probar en la 8168 de verdad** (el ASUS). |

Antes de nada, la tarjeta pasa a **D0** (el estado de energía de trabajar) por
su capacidad PCI de gestión de energía, por si otro sistema la dejó dormida
al reiniciar. El enlace se mira cada cuarto de segundo: al llegar, se pide la
IP; al irse, lo pendiente acaba con `SIN_CABLE`. La Yukon no espera a la
autonegociación al arrancar (tarda de 2 a 4 s): lo hace su `yk_atender`.

La pila es común: **Ethernet**; **ARP** (16 vecinos; lo que espera a que
conteste uno, en una cola de 4 tramas; se contesta a quien pregunta por
nuestra IP); **IPv4** (sin trocear: lo partido se tira; la suma de la cabecera
se comprueba); **ICMP** (se contesta a los ping; y los hace, con el tiempo en
microsegundos: los tics y lo que lleva contado el 8253); **UDP** (8 puertos
para los programas, con su cola de 8 K); **DHCP** (DISCOVER, OFFER, REQUEST,
ACK, con el nombre `hispa-pentium`; se renueva a la mitad de la concesión; si
dicen que no, otra vez); **DNS** (la pregunta A, con reintentos, siguiendo los
CNAME de la respuesta; 8 nombres sabidos durante 5 minutos); y **TCP**
(`rtcp.cas`): 8 conexiones salientes, con 16 K de lo que se envía y 32 K de lo
que llega; el MSS (1.460) en el SYN; la ventana que se anuncia es lo libre de
lo recibido y se avisa cuando se abre; lo enviado se guarda hasta que llega su
ACK y, si no llega a tiempo, se manda otra vez desde ahí, cada vez esperando el
doble (de 1 a 16 s; al séptimo sin respuesta, unos 63 s, cortada: sección 14
vicies); con la ventana de la otra punta
cerrada, un octeto de vez en cuando para preguntar; lo desordenado se tira (se
repite el ACK); FIN en los dos sentidos, RST a lo que no es de ninguna
conexión. Sin escuchar en un puerto (de momento solo se conecta), sin
reensamblar desordenado ni retransmisión rápida.

### La RTL8111/8168 (rrtl.cas, 23/11)

La tarjeta de cable del **ASUS GL553VD** de Carlos (una RTL8111H, `10EC:8168`
revisión 15h, en 03:00.0, con el BAR2 de memoria de 64 bits) y la del
**Toshiba NB250** (`10EC:8136`). Es la de Hispa-DOS pasada a Castel (la
misma puesta en marcha, que en el Toshiba funciona desde el 15/11) y, solo
para las familias modernas, lo que hace distinto `r8169` de Linux 6.6 (la
tabla de docs/RED.md): nada copiado, los números de los registros escritos
de nuevo.

- **La familia**, por el «XID» (bits 20-31 de `TxConfig` sin el 4 y el 5, la
  tabla de `HSPRED /INFO`, en el orden en que la mira r8169), en tres grupos:
  **las de antes** (8169, 810x, 8168B/C/D/DP/E): exactamente lo de Hispa-DOS;
  **8168E-VL/F y 8411**: además `TXCFG_AUTO_FIFO` (bit 7 de `TxConfig`),
  `MaxTxPacketSize` 27h, `RxConfig` C70Eh, sin ASPM ni CLKREQ (`Config2`
  bit 7, `Config5` bit 0), `IntrMitigate` a cero y el PLL encendido (`PMCH`);
  **8168G/GU/EP/H/M, 8117 y 8411B** (la del ASUS): además `RX_EARLY_OFF`
  (`RxConfig` CF0Eh) y, antes del reinicio, lo de `rtl_hw_init_8168g`: la
  puerta de recepción cerrada (`MISC` bit 19, `RXDV_GATED_EN`), esperar a que
  se vacíen los FIFO, `NOW_IS_OOB` (`MCU` bit 7) quitado y el FIFO
  compartido rehecho por los registros OCP del MAC (E8DEh, esperando el bit
  13 de E00Eh); la puerta se **abre** al arrancar (si se queda cerrada no
  llega nada). El PHY se lee por OCP (`GPHY_OCP`, B8h, el MII en A400h) y no
  por `PHYAR`: si otro sistema lo dejó apagado (BMCR bit 11) o sin negociar,
  se enciende y negocia (BMCR 1200h).
- Todo lo que hace lo **apunta** (`IPCONFIG /TODO`, y el puerto serie):
  `realtek: revisión PCI 15, TxConfig ..., XID 541: RTL8168H/8111H`, si la
  encontró en `NOW_IS_OOB`, si el PLL o el PHY estaban apagados, el
  `PHYstatus` cada vez que cambia y si la tarjeta no suelta un descriptor de
  envío. Con eso se sabe qué ha pasado en el ASUS. Con **`Registro=SI`** en
  `RED.INI`, lo apuntado va también a **`RED.LOG`** (al lado de `RED.INI`,
  cada 2 s si ha cambiado): para los equipos en los que no se puede escribir
  `IPCONFIG /TODO` (el ASUS por UEFI, sin teclado: la memoria de prueba lo
  lleva).
- La interrupción, si su línea está entre la 3 y la 11 (con el APIC de los
  equipos de ahora suele ser 16 o más: entonces se mira en cada vuelta).

**Probarlo sin la tarjeta**: QEMU no emula la 8168, pero su RTL8139 tiene el
**modo C+** (el de la RTL8139C+), con **los mismos descriptores** (OWN, EOR,
FS, LS y el largo; la dirección en las palabras 2 y 3) y los mismos registros
de los anillos (20h y E4h). Con **`RealtekEnsayo=SI`** en `RED.INI`, la
RTL8139 de QEMU se lleva con este controlador: el aviso de envío va a D9h (en
la 8168, 38h), se enciende el C+ en `CPlusCmd` y el enlace se mira en 58h.
Así se prueban de verdad los anillos, el envío, la recepción, DHCP, PING y
DESCARGAR (por la memoria y, con `RealtekPuertos=SI`, por los puertos): la
parte 13 de `castel/pruebas.sh` (`SOLO=red`), con GRANDE.BIN y TROZOS.BIN
(unas 400 tramas recibidas y 470 enviadas: muchas vueltas a los dos anillos,
ninguna con error, lo bajado igual octeto a octeto). **Lo que solo se verá en
el ASUS**: el XID y su grupo, el PHY por OCP, `RXDV_GATED_EN`, `NOW_IS_OOB`,
el FIFO compartido, ASPM y la velocidad de 1000 Mbit/s.

### Los programas

Un programa usa la red con el módulo **`Redes`** (`redes.cas`): `estado_red`
(un `Info_red`: la tarjeta, la MAC, el enlace, la IP, la máscara, la puerta, el
DNS, el servidor y la concesión, las tramas), `resolver` (un nombre, o
«10.0.2.2» tal cual), `ping`, `conectar`, `enviar` (todo, aunque haya que
esperar), `recibir` (con su espera; 0 cuando la otra punta cierra),
`cerrar_conexión`, `udp_abrir`, `udp_enviar`, `udp_recibir`, `renovar`,
`registro_red`, y `ip_a_texto`/`texto_a_ip`. Si la red aún se está poniendo en
marcha (el enlace, la IP), espera hasta 10 s antes de dar el error. Los errores
(`SIN_TARJETA`, `SIN_CABLE`, `SIN_IP`, `TIEMPO`, `RECHAZADA`, `NO_RESUELVE`,
`CORTADA_RED`...) van de `0xFFFFFFE0` a `0xFFFFFFEF`, por debajo de los del
núcleo: `es_error_red` mira los dos, y `texto_error_red` los dice.

| Orden | En el disco | Qué |
|---|---|---|
| `IPCONFIG [/RENOVAR] [/TODO]` | `IPCONFIG.BIN` (`uipconf.cas`) | cómo está la red (si aún se pide la IP, espera); `/RENOVAR`, otra vez DHCP; `/TODO`, además lo apuntado por el servicio (para mandarlo si algo no va: `IPCONFIG /TODO > RED.TXT`) |
| `PING nombre [-n veces] [-l octetos] [-t]` | `PING.BIN` (`uping.cas`) | como el de siempre, con su resumen; Ctrl+C para (`-t`) y dice el resumen |
| `DESCARGAR http[s]://servidor[:puerto]/camino [archivo]` | `DESCARGA.BIN` (`udescarg.cas`) | HTTP/1.1, sin cifrar o (desde el 20/11, con `https://`) cifrado con el servicio TLS: `Content-Length`, en trozos (`chunked`) o hasta que se cierre; hasta 5 redirecciones; el archivo, con el nombre de lo último del camino en 8+3 (o el que se diga; `-`: a la pantalla); un punto cada 32 K y, al final, cuánto y en cuánto tiempo. Si el certificado no vale, no baja nada y dice por qué |
| `HTTPS [-X MÉTODO] [-d DATOS] [-H Cabecera:valor] [-i] [-o ARCHIVO] dirección...` | `HTTPS.BIN` (`uhttps.cas`) | un curl pequeño con la biblioteca `Https`: varias direcciones seguidas, por la misma conexión y con las galletas; `HTTPS /ESTADO` (la fecha que usa el servicio TLS, las autoridades) y `HTTPS /TODO` (lo que ha apuntado) |

El intérprete de órdenes, con un nombre de más de ocho letras que no
encuentra, prueba con las ocho primeras (como el DOS): `DESCARGAR` es
`DESCARGA.BIN`.

**El icono de la red** está en la bandeja, a la izquierda del reloj, mientras
haya servicio: una pantallita con una luz verde (conectada), ámbar (pidiendo
la IP), roja (sin cable) o gris (sin tarjeta). Con un clic, un aviso dice
cómo está y la IP. Se repinta cuando el servicio dice que algo ha cambiado (la
llamada 96 sube `cambios_red`).

### Probarlo

En QEMU, con `-netdev user` (QEMU hace de router: DHCP, la puerta `10.0.2.2`,
que es la máquina donde corre QEMU, y el DNS `10.0.2.3`, que pregunta al de
ella):

```
castel/nucleo32/disco.sh /tmp/d.img 16 red
QEMU_MAS="-nic user,model=e1000" ESCRIBE=1 DISCO=/tmp/d.img ARRANQUE=ordenes \
  castel/nucleo32/probar.sh "" ipconfig ":pausa 3" "ping 10.0.2.2" ":pausa 5"
```

(con `-netdev user,id=n0 -device rtl8139,netdev=n0`, la RTL8139). `probar.sh`
pone `-nic none` si no se le da una tarjeta: si no, QEMU pone una e1000 y el
escritorio pondría en marcha el servicio. Para descargar, un servidor HTTP en
esta máquina se ve en `10.0.2.2` (`nucleo32/servidor_prueba.py`, el de las
pruebas). En el VPS sale a internet: `ping actualiza.hispados.es` y
`descargar http://actualiza.hispados.es/ultima.txt -` también van.

### El Wi-Fi

Hecho el 21/11 (sección 14 octies): un segundo servicio, `WIFI.BIN`, con el
núcleo Wi-Fi de Hispa-486, que para `RED.BIN` es **una tarjeta más**.

### HTTPS: el servicio TLS (`TLS.BIN`)

*20/11/2026.* Para que los programas de Castel (el primero, ClicGest, que solo
va por HTTPS) hablen con un servidor de hoy: **TLS 1.2 de cliente**, con el
certificado del servidor comprobado hasta una autoridad raíz de confianza, SNI
y la fecha buena. Es lo de **HSPTLS** de Hispa-486 (`w32/tls/hsptls.c`,
docs/RED.md «HSPTLS.DLL»), pasado a este sistema: **BearSSL 0.6** (Thomas
Pornin, licencia MIT, `terceros/bearssl`: los mismos fuentes, sin cambiar
nada) compilado en C para el anillo 3, como `ACPI.BIN` con ACPICA.

**Un servicio aparte, no dentro de `RED.BIN`.** `RED.BIN` es Castel (lo compila
CASTEL32) y BearSSL es C: no se pueden enlazar juntos sin un enlazador que el
sistema no tiene. Y así un fallo del cifrado acaba con `TLS.BIN`, no con la
red, y lo que no usa HTTPS no paga sus 140 K. El precio es un salto más (el
programa → `TLS.BIN` → `RED.BIN`): nada al lado del apretón de manos.

```
  DESCARGAR, HTTPS, ClicGest...  (redes.cas: conectar_seguro, enviar, recibir...;
        │                         biblioteca32/https.cas: Https)
        │  llamada 99: un pedido, como la 90
        ▼
  el núcleo (red.cas): cartero de los dos servicios (cada hueco sabe a cuál va)
        │  llamadas 92 y 93
        ▼
  TLS.BIN, el servicio TLS (anillo 3; nucleo32/tls/: tls.c, libc.c, entrada.asm)
     BearSSL 0.6: TLS 1.2, X.509, ECDHE, ECDSA, RSA, ChaCha20-Poly1305, AES-GCM
        │  llamada 90: las conexiones TCP, como cualquier programa
        ▼
  RED.BIN, el servicio de red
```

Lo cambiado en el núcleo es poco y va marcado con «(TLS)»: en `red.cas`, cada
hueco lleva su destino (el de red o el TLS), un segundo servicio (`TLS.BIN` se
apunta con la 91, sin puertos ni DMA; coge sus pedidos con la 92 y contesta con
la 93) y los avisos de las tareas que acaban, para los dos; en `usuario.cas`, la
99 y `lanza_tls` (como `lanza_red`).

**Para los programas** (`redes.cas`), una conexión cifrada es como una TCP:

```
s := conectar_seguro("clicgest.es", 443, ESPERA_NORMAL)   ; resuelve, conecta, apretón de manos
si es_error_red(s) entonces escribir(texto_error_red(s)) ... fin
enviar(s, pedido, n)                 ; como siempre: enviar, enviar_texto, recibir, cerrar_conexión
n := recibir(s, búfer, 8192, 1000)   ; 0: el servidor ha cerrado
cerrar_conexión(s)
```

El número de una conexión cifrada va de `0x1000` en adelante (`es_segura(s)`):
`enviar`, `recibir` y `cerrar_conexión` lo ven y van a la 99 en vez de a la 90.
Además: `info_segura(s, texto, cabe, ms, marcas)` («TLS 1.2, ECDHE-ECDSA,
ChaCha20-Poly1305», lo que tardó el apretón y si se reanudó o la cadena ya
estaba comprobada), `estado_tls(texto, cabe)` y `registro_tls`. Los errores
nuevos: `TLS_CERTIFICADO` (`0xFFFFFFE5`: el certificado no vale), `TLS_FALLO`
(`E4`: la conexión segura no se ha podido hacer), `SIN_TLS` (`E3`: falta
`TLS.BIN`) y `TLS_SIN_HORA` (`E2`); para los tres de TLS, `texto_error_red` da
**el texto de `TLS.BIN`, en español y con el detalle**: «el certificado es de
otro sitio, no de 10.0.2.2», «el certificado de X no lo firma ninguna autoridad
conocida», «el certificado de X ha caducado o aún no vale (con la fecha
01/06/2050, del reloj del PC); compruebe la fecha del equipo», «el reloj del
equipo no está en hora y no se ha podido preguntar la hora a
actualiza.hispados.es: sin la fecha no se pueden comprobar los certificados»...

**La biblioteca `Https`** (`castel/biblioteca32/https.cas`; importa `Redes`, así
que un programa de fuera de `nucleo32/` se compila con `-I castel/nucleo32`):

| Función | Qué |
|---|---|
| `https_get(url, destino, cabe, r)` | GET: el cuerpo, a `destino` (acaba en 0 si cabe); da el código (200...) o un error |
| `https_post(url, clase, cuerpo, n, destino, cabe, r)` | POST con `Content-Type: clase` |
| `https_pedir(método, url, cabeceras, cuerpo, n, destino, cabe, r)` | cualquier método, con cabeceras propias (`"X-Uno: 1\r\nX-Dos: 2\r\n"`) |
| `https_abrir(...)` y `https_leer(trozo, cabe)` | lo mismo, pero el cuerpo a trozos (para lo grande); `https_cerrar()` si no se lee entero |
| `https_cabecera(nombre, destino, cabe)` | una cabecera de la última respuesta |
| `https_galleta(nombre, destino, cabe)`, `https_borrar_galletas()` | las galletas guardadas |
| `https_texto_error(e)` | el error, en español |

`r` es un `Respuesta_https`: `código`, `error`, `largo` (lo dejado en
`destino`), `total` (lo que traía), `redirigida`, `url` (la final) y
`contenido` (el `Content-Type`). Sigue hasta 5 redirecciones (con 303, y 301/302
tras un POST, pasa a GET; `sin_redirecciones := cierto` para no seguirlas);
entiende `Content-Length`, los trozos (`chunked`) y «hasta que se cierre»;
guarda las galletas (`Set-Cookie`: 16, con `Domain`, `Path`, `Secure` y
`Max-Age=0`; `Expires` no se mira: son de sesión; `sin_galletas := cierto`) y
las devuelve a ese servidor; y **deja la conexión abierta** (keep-alive) para
el pedido siguiente al mismo servidor, que así no repite el apretón de manos (si
el servidor la ha cerrado entretanto, lo intenta otra vez con una nueva). **Sin
gzip**: no se manda `Accept-Encoding` y los servidores mandan el cuerpo tal
cual (descomprimir costaría un inflado en Castel; no es barato).

**Dentro de `TLS.BIN`** (`nucleo32/tls/tls.c`):

- *El perfil* (el de HSPTLS): solo **TLS 1.2** —BearSSL 0.6 no tiene TLS 1.3, y
  clicgest.es e hispados.es (nginx) aceptan 1.2—; intercambio ECDHE (Curve25519,
  P-256, P-384), certificado del servidor ECDSA o RSA, y ChaCha20-Poly1305 o
  AES-GCM. Con **SNI**. Reanuda sesiones (4 servidores): la segunda conexión a
  clicgest.es no hace ni el intercambio de claves.
- *Las autoridades raíz*: las 20 de HSPTLS (`w32/tls/anclas.h`, hecho de
  `w32/tls/raices/*.pem` con `tools/mkanclas.sh`: ISRG Root X1, X2, **YE** y
  **YR** —la cadena de clicgest.es y de hispados.es acaba en ISRG Root YE—,
  DigiCert, GlobalSign, Sectigo, Amazon, Google...) y los `*.CER` (X.509 en DER,
  de autoridad) que haya en `\HISPA\RAICES` y en `\RAICES` de la unidad del
  sistema: así se añade una (las pruebas ponen ahí la suya).
- *La memoria de certificados* (la de HSPTLS): una cadena ya comprobada para un
  servidor (su resumen SHA-256 con el nombre) vale una semana sin volver a
  comprobar sus firmas; en la memoria del servicio y en `TLS.CCH`.
- *El azar*: no hay generador del sistema; se junta el contador de ciclos (TSC)
  cada vez que llega algo de la red, los tics y la fecha, y una semilla que se
  guarda de una vez para otra (`TLS.SEM`).
- *Sin hilos*: un bucle que atiende los pedidos y, de cada conexión, mueve los
  registros entre BearSSL y `RED.BIN`; lo que espera un programa (el apretón,
  lo que tiene que llegar) se contesta cuando está, y mientras tanto se atiende
  a los demás (8 conexiones a la vez; la memoria de cada una se pide al
  núcleo, llamada 17, la primera vez que hace falta).
- Lo que pasa lo **apunta** (`tls: ...` por el puerto serie; `HTTPS /TODO`).

`TLS.CCH`, `TLS.SEM`, `TLS.HOR` y `TLS.INI` van en `\HISPA` de la unidad del
sistema (o en su raíz si no hay `\HISPA`). **`TLS.HOR`** (21/11, la revisión de
seguridad): el último día en que una cadena se comprobó entera y valía con la
fecha del reloj del PC. La hora que se pide por HTTP sin cifrar (la cabecera
`Date`) no se cree si da una fecha anterior a ese día o al de la compilación de
`TLS.BIN`: quien esté en medio no puede llevar el reloj atrás para colar un
certificado caducado o revocado.

**La hora.** Para mirar las fechas de un certificado hace falta saber qué día
es. `TLS.BIN` usa **el reloj del PC** (la CMOS, por la llamada 15) si es
creíble: no antes del día en que se hizo ese `TLS.BIN` (lo pone `hacer.sh`:
el del último cambio de `tls.c`) ni 30 años después. Si no lo es (la pila del
reloj gastada: el HP Mini o el Toshiba arrancan en el 2000 o el 2009), pide la
hora por **HTTP sin cifrar** a `actualiza.hispados.es` (o al servidor que diga
una línea `hora=servidor[:puerto]` de `TLS.INI`) y toma la de su cabecera
`Date`. **Es un riesgo, y se apunta**: quien pueda cambiar esa respuesta (en la
red de en medio) puede hacer pasar por bueno un certificado caducado o aún no
válido —no uno falso: la firma y el nombre se siguen comprobando—. Lo mejor es
poner el reloj en hora (el asistente del primer arranque, llamada 67) y,
desde la 0.8.7, **la hora por Internet** (HORARED.BIN, NTP: sección 14
terdecies). (NTP) **Tampoco se fía de un reloj del PC de antes de TLS.HOR**:
si NTP mintiera y se le hiciera caso, no colaría un certificado caducado
antes de ese día. Si tampoco hay respuesta, no hay conexión: `TLS_SIN_HORA`.

**Lo que cuesta.** Medido en QEMU con `-icount shift=0` (el contador de ciclos
cuenta entonces instrucciones: es lo que `TLS.BIN` apunta como «M ciclos» de
BearSSL), con `-O2 -march=i586`:

| | Instrucciones (BearSSL) | Pentium a 133 MHz (estimado) |
|---|---|---|
| **Apretón de manos con clicgest.es, la primera vez** (la cadena: dos firmas ECDSA P-384; más P-256 y X25519) | **201 M** | **unos 3 s** (de 2,3 a 3,8) |
| El mismo con hispados.es | 211 M | unos 3 s |
| **Con la cadena ya comprobada** (`TLS.CCH`) | **25 M** | **unos 0,35 s** |
| **Sesión reanudada** (la segunda conexión al mismo servidor) | **menos de 1 M** | **menos de 10 ms** (más la ida y vuelta por la red) |
| Con el certificado de prueba (P-256) / RSA 2048 | 42 M / 30 M | 0,5 s / 0,35 s |
| Descifrar los datos: ChaCha20-Poly1305 (clicgest.es) | 94 por octeto | unos 0,9 MB/s |
| Descifrar los datos: AES-256-GCM (el servidor de prueba) | 239 por octeto | unos 0,3 MB/s |

La estimación, como la de HSPTLS para el 486 (docs/RED.md): unos 1,5 ciclos
por instrucción corriente en un Pentium (P5, con las dos tuberías a medias) y 10
por multiplicación de 32×32 bits (`MUL`), que son el 5 % de las instrucciones
de un apretón (las cuentas de HSPTLS); el margen, de 1,2 a 2 ciclos por
instrucción. Con keep-alive y la reanudación, lo normal de un programa como
ClicGest es pagar el apretón entero una vez por arranque (y ni eso con
`TLS.CCH`): luego, cada pedido, lo que tarde el servidor.

**La memoria.** `TLS.BIN` mide 102 K en el disco (BearSSL entero, las
autoridades y el servicio) y 37 K de variables; **cada conexión cifrada, 37 K**
más (los búferes de TLS: 16 K de lo que llega, 4 K de lo que sale, la cadena y
el estado de BearSSL), además de los 48 K de la conexión TCP de `RED.BIN`.

**Probarlo** (`castel/pruebas.sh`, parte 13 bis: `SOLO=tls`):

```
castel/nucleo32/disco.sh /tmp/d.img 16 red tls       # con TLS.BIN y HTTPS.BIN (hacer.sh: gcc -m32)
QEMU_MAS="-nic user,model=e1000" ESCRIBE=1 DISCO=/tmp/d.img ARRANQUE=ordenes \
  castel/nucleo32/probar.sh "" ":pausa 2" "descargar https://clicgest.es/ clic.htm" ":pausa 10" "https /estado"
```

Sin internet, `nucleo32/tls/servidor_https.py` hace una raíz de prueba
(`RAIZ.CER`, que se copia a `\RAICES\PRUEBA.CER` del disco) y cuatro servidores
HTTPS para «10.0.2.2» (ECDSA, RSA, uno de otro nombre y uno de una raíz que no
conoce nadie) y uno HTTP para la cabecera `Date`; `RELOJ=2001-01-01` en
`probar.sh` pone el reloj del PC donde se quiera. Lo descargado de
https://clicgest.es/ y https://hispados.es/ en QEMU es igual octeto a octeto que
lo que baja `curl`.

**En el sistema**: `TLS.BIN` y `HTTPS.BIN` van en la memoria USB y en el CD
(`nucleo32/sistema.sh`: en la raíz, como módulos, y a `\HISPA` al instalar) y
son el paquete **`tls`** de `tools/hpq.py` (necesita `base` y `red`), con los
demás del sistema en el catálogo firmado de `actualiza.sh`.

### Lo que falta

Reensamblar lo que llega desordenado y la retransmisión rápida (escuchar en un
puerto ya va: sección 14 ter); IPv6; una IP puesta a mano (`RED.INI`); varias tarjetas a
la vez (con el Wi-Fi, una u otra: sección 14 octies); TLS 1.3 (BearSSL no lo tiene), gzip en `Https` y la
hora por NTP (hecho: la 0.8.7, sección 14 quattuordecies); más tarjetas (la PCnet, NE2000: Hispa-DOS ya las lleva; la RTL8168 ya está:
«La RTL8111/8168», arriba). (El navegador, encima de esto, ya
está: sección 14 ter.)
(Las **actualizaciones** por la red ya van: sección 13.)

## 14 quinquies. SSH, WireGuard y Tailscale (rama pentium-tailscale)

*21/11/2026.* Lo que pidió Carlos: entrar en la terminal de Hispa-Pentium
desde cualquier otro equipo, y desde él en los demás, como hace ya con sus
MacBook: **SSH** (cliente y servidor) y **Tailscale** (cada equipo con su
nombre y su IP 100.x, esté donde esté), con **WireGuard** debajo, que también
vale suelto (un túnel como el de wg-quick).

```
  SSH.BIN, SSHD.BIN, WG.BIN, TAILSCAL.BIN   (C del anillo 3: nucleo32/hispac/hacer.sh)
     hispac/   hispa.c (llamadas, red, archivos, azar, ventanas, página 437), cripto.c
     ssh/      ssh.c (el transporte), sshc.c (SSH), sshd.c (SSHD)
     wg/       wg.c (el protocolo de WireGuard), wgmain.c (WG)
     tailscale/ ts.c (TAILSCALE), control.c (ts2021: Noise y HTTP/2), derp.c, json.c
     terceros/monocypher (X25519, Ed25519, ChaCha20, Poly1305)
        │ llamada 90 (TCP, UDP, la interfaz del túnel)     │ llamada 99 (TLS: DERP y el control por https)
        ▼                                                  ▼
  RED.BIN: TCP en escucha (SSH) y la interfaz del túnel ── TLS.BIN
```

**Por qué no Dropbear.** Se miró portarlo (MIT), pero Dropbear vive de POSIX:
`fork`, `select`, los pseudoterminales, `getpwnam`, los archivos de `/etc`;
hacerle una capa de todo eso era más código (y más fallos) que el propio SSH.
El SSH de Hispa-Pentium está **escrito aquí**, a partir de las RFC 4251 a 4254,
8709 y 8731 y de `PROTOCOL.chacha20poly1305` de OpenSSH (la descripción), con
la criptografía de **Monocypher 4.0.2** (BSD-2 o CC0, `terceros/monocypher`,
con su LEEME y su licencia). Lo mismo WireGuard (del documento de WireGuard y de
wireguard.com/protocol: sin código del núcleo Linux ni de wireguard-go) y
Tailscale (de su documentación y de su código, BSD-3, como referencia, sin
copiarlo; Headscale, BSD-3, solo para las pruebas).

### Lo que cambia en RED.BIN (marcado «(SSH)», «(TÚNEL)» y «(TAILSCALE)»)

- **TCP en escucha** (`rtcp.cas`): `O_ESCUCHAR` (20: un puerto; da el número
  de la escucha, de `0x40` en adelante) y `O_ACEPTAR` (21: espera a que llegue
  una conexión; da su número y, en `cab[1]` y `cab[2]`, la IP y el puerto de la
  otra punta). Un SYN a un puerto en escucha hace una conexión en
  `SYN_RECIBIDO`, que contesta SYN+ACK (otra vez si se pierde) y pasa a
  establecida con el ACK. Dos como mucho esperando a que se acepten, por
  puerto; la que no se acepta en 30 s, fuera. Al acabar el programa, sus
  escuchas se cierran (`tcp_acabó`).
- **La interfaz del túnel** (`rpila.cas`), para WireGuard y Tailscale:
  `O_TUNEL` (22: la IP propia del túnel y sus redes, pares red-máscara, hasta 8),
  `O_TUNEL_LEER` (23: el paquete IP siguiente que sale por él, con espera),
  `O_TUNEL_ENTRA` (24: uno que ha llegado, ya descifrado), `O_TUNEL_QUITAR` (25),
  `O_TUNEL_DNS` (26: los nombres de los equipos, «nombre ip» por línea) y
  `O_TUNEL_ESTADO` (27). Lo que va a una de sus redes no sale por la tarjeta:
  se pone en una cola de 16 para el servicio del túnel; la IP de origen (y la de
  las sumas de TCP y UDP) es la del túnel (`ip_propia`); el MSS por el túnel,
  1.240 (MTU de 1.280, la de Tailscale). Lo que entra por él solo vale si va a
  la IP del túnel y viene de una de sus redes. `resolver` mira antes los
  nombres del túnel (el corto, «mac3», o el entero, «mac3.red.ts.net»): es el
  MagicDNS de Tailscale. La interfaz es de quien la puso: si acaba, se quita.
- **La bandeja** (`red.cas`, `escritorio.cas`): RED.BIN dice con el bit 8 de la
  llamada 96 si hay túnel (`túnel_red`); el icono de la red lleva entonces cuatro
  puntos en la pantallita, y un clic abre la ventana de Tailscale. En
  **Configuración**, el botón «Red y Tailscale...» la abre también.
- **ORDENES /C orden** hace esa orden y acaba: lo que usa `ssh equipo orden`.

### SSH: el cliente (`SSH.BIN`)

```
SSH [-p puerto] usuario@equipo [orden]
SSH /LLAVE        hace la llave propia (ssh-ed25519) y enseña la pública
```

- Intercambio **curve25519-sha256**, llave del servidor **ssh-ed25519**, cifrado
  **chacha20-poly1305@openssh.com**, con **kex-strict** (la defensa contra
  Terrapin, CVE-2023-48795) y claves nuevas si la otra punta las pide. Es lo
  que hablan OpenSSH 6.5 y siguientes (Linux, macOS, Windows 10).
- **Los equipos conocidos**, en `\HISPA\SSH\CONOCIDO.TXT` (como known_hosts): la
  primera vez se enseña la huella («SHA256:...») y se pregunta; si luego
  cambia, no se entra y se dice por qué.
- **Entrar**: con la llave propia (`\HISPA\SSH\ID_ED.SSH`, la semilla secreta;
  `ID_ED.PUB`, la línea para el `~/.ssh/authorized_keys` del otro equipo) si la
  hay, y si no, con la contraseña (sin eco; se borra de la memoria al mandarla).
- **El terminal**: una ventana suya de 80 x 25 (sin escritorio, la pantalla de
  texto) que entiende lo de un **xterm**: los 16 colores, los 256 y los de 24
  bits (al más cercano), negrita, inverso, subrayado, mover el cursor, borrar,
  insertar y quitar líneas y letras, la zona de desplazamiento, la pantalla
  alternativa (nano, top, mc, less), las líneas del DEC y el UTF-8 (a la página
  437). Las teclas salen como las de un xterm (flechas, Inicio, Fin, RePág,
  AvPág, Supr, F1 a F12, Ctrl+letra). **«~.»** al principio de una línea corta.
- Con una **orden** detrás, la hace allí y enseña lo que salga en la Consola.

### SSH: el servidor (`SSHD.BIN`)

```
SSHD               cómo está (y la huella de la llave del equipo)
SSHD /ENCENDER     lo enciende (y queda encendido en los arranques)
SSHD /APAGAR       lo apaga
SSHD /CLAVE        pone la contraseña para entrar
SSHD /PUERTO=n     otro puerto (22 si no se dice)
```

**Apagado de fábrica**: no escucha hasta que el usuario lo enciende (aquí, o
con el botón de la ventana «Red y Tailscale»); encendido, en un sistema
instalado vuelve solo en los arranques siguientes (el escritorio lanza
`SSHD /ARRANQUE`, que mira `SSHD.INI`). La contraseña se guarda
**resumida** (`\HISPA\SSH\CLAVE.TXT`: PBKDF2-HMAC-SHA-256, 10.000 vueltas, sal de
16 octetos; nunca en claro) y las llaves que pueden entrar sin ella, en
`\HISPA\SSH\AUTORIZA.TXT` (o `authorized_keys`), como las de OpenSSH
(ssh-ed25519). La llave del equipo (`LLAVE.SSH`, secreta) se hace la primera
vez. El usuario tiene que ser el de `HISPA.INI` (si lo hay); tres contraseñas
malas y se corta (con espera entre una y otra).

Dentro, **la Consola de Hispa-Pentium**: SSHD hace un terminal del núcleo
(`terminal.cas`, llamada 37: lo que ya usa la Consola del escritorio; no ha
hecho falta nada nuevo en el núcleo) y lanza dentro ORDENES.BIN; lo que este
escribe sale por el canal en UTF-8 (con `\r\n`; el salto de página, «borrar la
pantalla»), y lo que se teclea al otro lado (UTF-8 y las secuencias de un
xterm) entra como las teclas de Hispa-Pentium. Ctrl+C acaba lo que corre
dentro. Una sesión a la vez (un terminal por programa). Lo que pasa se apunta
por el puerto serie (`sshd: ...`).

### WireGuard (`WG.BIN`)

```
WG                     cómo está (como «wg show»)
WG /ENCENDER [archivo] lo pone en marcha (\HISPA\WG\WG0.CNF si no se dice)
WG /APAGAR             lo quita
WG /LLAVE              una clave privada nueva y su pública
WG /PUBLICA clave      la pública de una privada
```

El archivo es el de wg-quick (`[Interface]` PrivateKey, Address, ListenPort;
`[Peer]` PublicKey, PresharedKey, Endpoint, AllowedIPs, PersistentKeepalive),
solo IPv4 y sin la ruta por defecto (0.0.0.0/0: todavía no; las demás redes
sí). El protocolo (`wg/wg.c`): el apretón **Noise_IKpsk2_25519_ChaChaPoly_BLAKE2s**
(como iniciador y como respondedor, con su marca de tiempo TAI64N que siempre
sube), mac1 y mac2 con las galletas (XChaCha20-Poly1305), los mensajes de datos
con su ventana contra repeticiones, las claves nuevas cada 2 minutos (las
viejas no valen a los 3), «sigo aquí» a los 10 s y el PersistentKeepalive. Los
paquetes van por UDP (un puerto de RED.BIN) y por la interfaz del túnel.

### Tailscale (`TAILSCAL.BIN`, la orden `TAILSCALE`)

```
TAILSCALE                  cómo está: el nombre, la IP 100.x y los equipos de la red
TAILSCALE /CONECTAR [url]  se conecta (con una url, a ese servidor: Headscale)
TAILSCALE /DESCONECTAR     se desconecta (y queda así en los arranques)
TAILSCALE /OLVIDAR         olvida las claves (la próxima vez, un equipo nuevo)
TAILSCALE /IP              la IP 100.x de este equipo
```

1. **Las claves**: la de la máquina, la del nodo (que es la de WireGuard) y la
   de «disco», en `\HISPA\TS\CLAVES.TS` (secretas; se hacen la primera vez).
2. **El servidor de control** (`control.c`): `GET /key` da su clave; luego
   **ts2021**: `POST /ts2021` con `Upgrade: tailscale-control-protocol` y el
   primer mensaje de **Noise_IK_25519_ChaChaPoly_BLAKE2s** en la cabecera
   `X-Tailscale-Handshake` (prólogo «Tailscale Control Protocol v113»); el
   servidor contesta 101 y su mensaje de Noise; desde ahí, registros cifrados
   (tipo 4, de hasta 4.096 octetos, nonce de mayor a menor). Dentro va **HTTP/2**
   con lo justo: el prefacio, los ajustes (sin «push», ventana de 4 MB), un
   pedido cada vez con las cabeceras en HPACK literal, PING y SETTINGS
   contestados, y de las cabeceras de la respuesta solo el «:status 200»
   (0x88). Lo «temprano» que manda el servidor antes de HTTP/2 se salta.
3. **El alta**: `POST /machine/register` con la clave del nodo y el Hostinfo
   (el nombre del equipo, de `HISPA.INI`, en minúsculas). Si el servidor da una
   **dirección de alta** (`AuthURL`), sale en la orden, en la ventana y en el
   registro: el usuario la abre en otro equipo con su cuenta y lo aprueba;
   mientras, el registro se repite con `Followup` (el servidor espera a que se
   apruebe). **El alta en la red de verdad de Carlos la hace él**: la dirección
   sale en pantalla.
4. **El mapa de la red**: `POST /machine/map` con `Stream: true`: mensajes de 4
   octetos de largo (de menor a mayor) y su JSON (`json.c`: un lector sin
   memoria, por trozos del texto): el nodo propio (su nombre y su IP 100.x), los
   relevos DERP (`DERPMap`), los equipos (`Peers`, `PeersChanged`,
   `PeersRemoved`, `PeersChangedPatch`, `OnlineChange`) y las reglas
   (`PacketFilter`). Con eso se pone la interfaz del túnel (100.64.0.0/10 y las
   subredes que anuncien), los nombres (MagicDNS) y un par de WireGuard por
   equipo. **Antes**, el mismo `POST /machine/map` como «actualización
   ligera» (`Stream: false`, `OmitPeers: true`; la respuesta solo trae el
   código): con `Stream: true` (y la versión 68 o más) el servidor lo toma como
   de solo leer y **no guarda** ni el `DiscoKey`, ni el Hostinfo (de su
   `NetInfo.PreferredDERP` sale el `HomeDERP` que ven los demás), ni los
   `Endpoints` (tailcfg, `MapRequest.Stream`). Sin eso los demás equipos ven
   el nodo sin clave de disco ni relevo y no llegan a él («unknown peer»; así
   pasaba el 23/11 con la red de Carlos). Cuando cambia el relevo de casa, otra
   vez las dos cosas (el flujo de antes se cierra con RST_STREAM).
5. **DERP** (`derp.c`): por HTTPS (TLS.BIN), `GET /derp` con `Upgrade: DERP`;
   el servidor se presenta (FrameServerKey: «DERP🔑» y su clave), uno dice quién
   es con una caja de NaCl (FrameClientInfo: X25519 + XSalsa20-Poly1305,
   `cripto.c`), y luego FrameSendPacket y FrameRecvPacket con la clave del
   otro; los Ping se contestan. El relevo de casa es el que antes conecta (o el
   de `derp=` en TS.INI), se le dice al servidor (`PreferredDERP`) y se guarda;
   lo de cada equipo va por el relevo de casa de él (hasta 4 a la vez).
6. **Las reglas**: lo que entra por el túnel solo pasa si lo dejan las reglas
   de la red (las ACL de Tailscale: origen, destino, puertos y protocolo) o si
   contesta a algo que salió de aquí; hasta que llegan las reglas, nada nuevo
   entra.

**Lo directo por UDP** (la perforación de NAT con los mensajes «disco») queda
para más adelante: todo va por DERP, que es más lento (unos 20 a 80 ms más por
ida y vuelta, según el relevo) pero llega siempre. Los mensajes disco que
llegan se ignoran; los demás equipos, al no recibir respuesta, siguen por DERP.

**La ventana** (`TAILSCALE /VENTANA`: Configuración > «Red y Tailscale...», o
el icono de la red con el túnel puesto): conectado o no, el nombre y la IP de
este equipo, la dirección de alta si falta, el botón Conectar/Desconectar, la
lista de equipos con su IP y su estado (en línea o no), y el servidor SSH con
su botón Encender/Apagar. Se repinta cada 2 s.

Lo suyo va en `\HISPA\TS`: TS.INI (`encendido=`, `servidor=`, `nombre=`,
`derp=`), CLAVES.TS y ESTADO.TXT (cómo está: lo leen la orden y la ventana).

### Probarlo

`castel/pruebas.sh`, parte 18 (`SOLO=ssh`, `SOLO=wg`, `SOLO=tailscale`):

- **SSHD contra el cliente OpenSSH** de esta máquina (QEMU con
  `hostfwd=tcp::P-:22`): una orden (`ssh -p P prueba@127.0.0.1 "echo ..."`) y
  una sesión con terminal; con llave.
- **SSH contra un sshd de OpenSSH** propio de la prueba (en un puerto alto, con
  su llave del equipo, su `authorized_keys` y un `ForceCommand` que pinta con
  colores y lee una línea: no da una shell): la huella, la llave propia, el
  terminal (en la pantalla de texto) y una orden.
- **WireGuard contra el del núcleo Linux**, en un espacio de nombres de red
  (`ip netns`, con QEMU dentro: no toca la red de la máquina): el apretón, ping
  en los dos sentidos y SSH por el túnel.
- **Tailscale contra Headscale 0.29** (un servidor de control libre, BSD) con su
  DERP dentro, en otro espacio de nombres, con un `tailscaled` de verdad como
  otro equipo (en modo de usuario, con su estado y su socket aparte: la
  Tailscale de la máquina no se toca): el alta con la dirección (la aprueba la
  prueba con `headscale auth register`), el mapa, DERP, ping y SSH en los dos
  sentidos por la red de Tailscale, por el nombre.

### Los paquetes

`ssh` (SSH.BIN y SSHD.BIN) y `tailscal` (TAILSCAL.BIN y WG.BIN: los nombres de
los paquetes son de 8 letras, por su registro `<NOMBRE>.PQI`), los dos de la
0.8.3 y con `base >= 0.8.3` y `red >= 0.8.3` (`tailscal`, además, `tls`); suben
`base` (ORDENES /C, la bandeja, Configuración) y `red` (la escucha y el túnel).

### Lo que falta

Lo directo por UDP de Tailscale (disco, STUN, perforar el NAT); IPv6 por el
túnel; la ruta por defecto por WireGuard; varias sesiones de SSHD a la vez;
reenviar puertos y `scp`/`sftp`; llaves RSA y ECDSA (solo ssh-ed25519); la
«tailnet lock»; y ponerlos en marcha al arrancar sin escritorio (con él, en un
sistema instalado, el escritorio lanza `SSHD /ARRANQUE` y `TAILSCALE /ARRANQUE`,
que solo se quedan si se dejaron encendidos).

## 14 quinquies bis. La consola remota «Dejar entrar a Claude» (rama pentium-remota)

*26/11/2026.* Lo que teníamos en Hispa-DOS 386/486 (CONSOLA, [CONSOLA.md](CONSOLA.md):
entrar desde el VPS por el router en los portátiles del taller, con un código
que solo se ve en la pantalla) y faltaba en Pentium (Carlos: «te conectabas a
los portátiles en Hispa-486 y no la has pasado a Pentium»). En Pentium va
**cifrada**: es el servidor SSH de SSHD.BIN (curve25519, ssh-ed25519,
chacha20-poly1305: sección 14 quinquies) con otra forma de entrar.

**Para Carlos, en 4 pasos:**

1. Menú Inicio › Sistema › **«Dejar entrar a Claude»** (o su icono del tapiz;
   desde la base 0.8.13, también Configuración › Red › «Dejar entrar a
   Claude...»).
   Pide **siempre** la contraseña de un administrador (aunque lo sea quien la
   abre: el nombre ya viene puesto).
2. La ventana enseña un **código de 6 cifras** grande, lo que le queda (60 s),
   la IP del equipo, la de Tailscale si la hay, el puerto (2323) y, **grande**,
   la huella de la llave del equipo (en colores: mayúsculas, minúsculas y
   cifras; la «l» con su pie).
3. Se le pasan a Claude el código y la huella (la primera vez con cada
   equipo): Claude no manda el código si la huella no es esa. El código vale
   para **una** conexión; si caduca, sale otro solo. Cuando entra, la ventana
   dice «CONECTADO: claude desde ...» y enseña el botón **«Echar»** (o la
   tecla E). Lo que se le quiera enseñar a Claude, en **`C:\REMOTA`**: es lo
   único que lee, además de los registros, y lo único donde escribe.
4. Al acabar, **Cerrar** (o Esc): el puerto deja de escuchar y ya no entra
   nadie.

### Por qué SSH y no el protocolo de CONSOLA

CONSOLA (386/486) va en claro por TCP: el código y todo lo de dentro (órdenes,
registros, las claves del Wi-Fi si se miran) se ven por el camino. Pentium ya
tenía un SSH escrito y probado, así que la consola remota **es** SSH: el
código de la pantalla es la contraseña de un solo uso, y el cliente es OpenSSH
(con `tools/remota_pentium.py`). Se mantiene lo que valía de CONSOLA: el
puerto **2323** (el mismo reenvío del router de la 486: `TU-ROUTER:2323`), el
código de 6 cifras solo en la pantalla, un solo uso, la caducidad, los tres
intentos con la pausa que crece y que sin código no entra nadie. El cliente
sabe también hablar con la CONSOLA de 386/486 (`consola486`).

### Cómo es por dentro (`SSHD /REMOTA`, `nucleo32/ssh/remota.c`)

- **Solo con la ventana abierta.** `SSHD /REMOTA` (lo que lanza el acceso,
  `\HISPA\MENU\REMOTA.MNU`) abre la ventana y escucha en el 2323
  (`/PUERTO=n` para otro); al cerrarla, el programa acaba y RED.BIN cierra su
  escucha (`tcp_acabó`). No arranca sola ni deja nada encendido (no toca
  SSHD.INI: el servidor SSH normal sigue como esté). Desde la Consola del
  escritorio se abre aparte (un terminal del núcleo por programa). Sin
  escritorio no se abre: lo que escribe el dueño de un terminal va a su tubo y
  el código no se vería.
- **El código.** 6 cifras (100000 a 999999) del azar de `h_azar` (el pozo del
  núcleo, la llamada 210, mezclado con BLAKE2b), sin sesgo (se descarta lo que
  no cabe en un múltiplo de 900.000) y nunca el anterior. Vale **60 s**
  (`/CADUCA=s`) para **una** conexión: al entrar se gasta, y al salir sale
  otro. Se compara entero (sin pararse en la primera cifra distinta); cada
  fallo espera 2 s; los fallos se cuentan **seguidos** (no vuelven a 0 con un
  código nuevo ni al caducar el anterior) y **por origen** (la IP): cada
  **tres seguidos**, otro código y una **pausa** sin aceptar a nadie de 30 s
  (y el doble cada vez que se quema otro sin que entre nadie, hasta 16 min);
  tres desde una IP, y esa IP no entra en su propia pausa (igual). Quien no da
  el código en 20 s cuenta como un fallo de su IP (que no ocupe la única
  puerta). El código **solo** está en la ventana: ni en el puerto
  serie, ni en REMOTA.LOG, ni en el disco. En SSH es el método «password» (el
  nombre da igual; se apunta): ni llaves ni las contraseñas de los usuarios.
- **Solo un administrador, y siempre con su contraseña.** Con usuarios, la
  ventana pide **cada vez** el nombre y la contraseña de un administrador (la
  comprueba el núcleo, la llamada 202: Argon2id), también si quien la abre lo
  es: un programa suyo no la abre sin que la persona de delante la escriba.
  Sin usuarios (no hay contraseñas), lo confirma el que está delante en la
  ventanita del núcleo (la 157, sin el modo administrador heredado).
- **Quien entra es una visita** (`Tarea.visita`, en el núcleo: la 202 con 2,
  antes de cada ORDENES). Lo que lanza SSHD para ella, y todo lo que lance eso
  (también lo suelto), va sin sello, sin el modo administrador (ADMIN se le
  niega) y sin nada de administrador (`persona_admin`, la 200 con 3): un
  PAQUETES, un SSHD /ENCENDER o un USUARIOS lanzado desde dentro es un
  programa más. Solo **lee** los registros (los `.LOG` de la raíz y de
  `\HISPA`, menos USUARIOS.LOG; `\ARRANQUE.TXT`, `\SDHCI.TXT`, `\SDIO.TXT` y
  `\HISPA\SSH\REMOTA.LOG`), `C:\REMOTA` y, para poder lanzarlos, los
  programas (los `.BIN` que no son secretos; corren como visita) y los
  nombres de la raíz y de `\HISPA`; y solo **escribe** dentro de
  `C:\REMOTA` (la carpeta de intercambio, que hace la ventana:
  `Permisos.visita_puede`). Nada de `\HISPA` (las llaves, AUTORIZA.TXT, las
  contraseñas, CORTAFUE.INI...), de `\USUARIOS` ni de las otras unidades.
  **«Echar», salir o cerrar** acaban todo lo que lanzó la visita (la 202 con
  5; y si SSHD acaba, el núcleo lo acaba igual): al cerrar no queda ninguna
  puerta.
- **Dentro**, por la misma conexión (canales uno detrás de otro: con
  ControlMaster, un código vale para toda la visita): la Consola (`ssh -t`),
  órdenes sueltas (`ORDENES /C`) y **copiar archivos**: `remota:leer RUTA`
  manda el archivo tal cual y `remota:escribir RUTA` lo escribe con lo que
  llegue hasta el EOF (en sshd.c, sin el intérprete; con las mismas reglas de
  la visita, que le dice el núcleo: la 202 con 3).
- **El registro**: `C:\HISPA\REMOTA.LOG` (la regla de permisos.cas, del núcleo
  de la base 0.8.13; con la base 0.8.12, que no la tiene, va a
  `C:\HISPA\SSH\REMOTA.LOG`): cuándo se abre y se cierra, quién entra (el
  nombre, la IP y el cliente), lo que hace, cuánto está, los códigos malos, los
  caducados y los echados. Las cuatro últimas cosas se ven en la ventana.
- **El cortafuegos** (RED.BIN, `rcorta.cas`): la excepción va por **quién
  escucha**, no por el puerto: solo SSHD.BIN (su sello) en el modo /REMOTA,
  mientras su ventana está abierta y se ha dado la contraseña (la 202 con 4;
  RED.BIN lo pregunta con la 158 y ECX = 1), entra desde todas partes si
  ninguna regla de CORTAFUE.INI habla de su puerto (y no se pregunta).
  Cualquier otro programa en el 2323 es uno más (sin regla no entra nada, y
  Escudo pregunta). Una regla del puerto («tcp 2323 nadie», «... red») manda.

### El cliente: `tools/remota_pentium.py` (el VPS)

```
remota_pentium.py abrir TU-ROUTER 123456 --huella SHA256:... --nombre toshiba   (o la IP 100.x de Tailscale)
remota_pentium.py orden "ver"
remota_pentium.py registros                (WIFI.LOG, RED.LOG, ARRANQUE.TXT, SDHCI.TXT, SDIO.TXT, BT.LOG, REMOTA.LOG)
remota_pentium.py leer '\HISPA\WIFI.LOG' wifi.log
remota_pentium.py escribir prueba.bin '\REMOTA\PRUEBA.BIN'   (solo en \REMOTA)
remota_pentium.py olvidar toshiba          (la llave guardada, si el equipo se ha vuelto a instalar)
remota_pentium.py consola                  (la Consola entera)
remota_pentium.py cerrar
remota_pentium.py consola486 IP CODIGO "ver" "mem"     (la CONSOLA de Hispa-DOS 386/486, en claro)
```

`abrir` hace la conexión maestra de OpenSSH (el código, por SSH_ASKPASS, nunca
en la línea de órdenes). **La huella, antes que el código:** la primera vez
con un equipo (o un `--nombre`) hay que darle `--huella` (la de la ventana,
con o sin «SHA256:» y espacios); trae la llave con una conexión que no se
autentica (sin mandar nada), la compara y, solo si es la misma, la guarda y
manda el código. Si no es la misma, alguien está en medio y no se manda nada.
Las veces siguientes, OpenSSH comprueba que no ha cambiado
(`StrictHostKeyChecking=yes`, nunca `accept-new`). Las llaves de los equipos,
en `~/.hispa_remota/conocidos`, por `--nombre` (detrás de un mismo router
puede haber varios portátiles con el mismo 2323).

### Sin abrir puertos: por Tailscale (la biblioteca, el HP Mini 2)

Hispa-Pentium ya tiene Tailscale (paquete `tailscal`, sección 14 quinquies). En
la biblioteca no hace falta tocar el router:

1. En el HP Mini: Configuración › «Red y Tailscale...» › **Conectar**. La
   primera vez sale una dirección de alta: Carlos la abre en otro equipo con
   su cuenta de Tailscale y lo aprueba (como sus MacBook).
2. Cuando diga «Conectado», el equipo tiene su IP **100.x** (y sale también en
   la ventana de «Dejar entrar a Claude»).
3. El VPS está en la misma red de Tailscale de Carlos: `remota_pentium.py
   abrir 100.x.y.z CODIGO --nombre hpmini2`. Por Tailscale va todo por los
   relevos DERP (cifrado dos veces), sin reenvíos en el router; las reglas de
   la red (ACL) tienen que dejar el puerto 2323 hasta ese equipo (las de
   fábrica de Tailscale lo dejan todo entre los equipos de una cuenta).
4. Queda conectado en los arranques siguientes (TS.INI); la consola remota,
   no: hay que abrir la ventana cada vez.

### Las pruebas

`castel/pruebas.sh`, parte 58 (`SOLO=remota`, `pruebas_remota.sh`): en el
escritorio, con usuarios (Ana, administradora con contraseña) y el cliente de
verdad por QEMU (`hostfwd` al 2323), el código y la huella leídos de las
capturas de la ventana (`ssh/pruebas/codigo_ppm.py` y `huella_ppm.py`): el
servidor SSH de siempre en el 2323, tirado por el cortafuegos; sin la ventana,
el puerto cerrado; la contraseña de Ana pedida siempre (con la mala, cerrado);
sin la huella o con otra, el cliente no manda el código; uno malo no entra, el
bueno sí; una orden, un registro, llevar y traer 70 KB al azar en `\REMOTA`,
«registros» y un archivo que no está; la visita no lee LLAVE.SSH ni
HISPA.INI, no escribe AUTORIZA.TXT ni en `\DOCUMENT`, no enciende SSHD ni
pide ADMIN; uno por conexión; caducado a los 60 s; «Echar» acaba lo que lanzó
la visita; dos malos, caducado y uno malo: la pausa (global y del origen) y el
siguiente; Esc cierra el puerto y no queda ninguna puerta; REMOTA.LOG, y
ningún código fuera de la ventana.

### La revisión del 28/11/2026 (rama `remota-segura`)

Lo que encontró la segunda vuelta de la auditoría y cómo quedó: **R1** el
cliente aceptaba la llave la primera vez y enseñaba la huella después (un
intermediario se quedaba con el código) → `--huella` obligatoria la primera
vez, comprobada antes de mandar el código, y la huella grande en la ventana.
**R2** el cortafuegos dejaba el 2323 a cualquier programa → la excepción, por
la tarea (SSHD /REMOTA con la ventana abierta). **R3** quien entraba era el
administrador, `remota:leer`/`escribir` no tenían límite (la llave del equipo,
AUTORIZA.TXT: el acceso seguía al cerrar) y «Echar» no acababa lo lanzado →
la visita del núcleo, `C:\REMOTA` y acabar todo lo suyo. **R4** un programa
del administrador la abría sin contraseña → siempre la contraseña, en la
ventana. **R5** la pausa se esquivaba esperando a que caducara el código →
los fallos, seguidos y por origen.

### Los paquetes

`ssh` 0.9 (SSHD.BIN con la consola remota y `\HISPA\MENU\REMOTA.MNU`, pide
`red >= 0.8.12.1`) y `red` 0.8.12.1 (el cortafuegos con el 2323). (La
revisión del 28/11: `ssh` 0.9.1, que pide `base >= 0.8.14` y `red >=
0.8.14`: la visita, la 202 con 2 a 5 y la 158 con ECX = 1 van en el
núcleo, `base` 0.8.14; y `red` 0.8.14, el cortafuegos por la tarea, que
también pide esa base. En la rama `remota-segura` eran la 0.8.13.1; al
juntarla en la 0.8.14, la 0.8.14: el núcleo solo da tres números.) Los dos son
del sistema: llegan con «Actualizar todo». La regla de REMOTA.LOG en
`\HISPA` (permisos.cas) va en el núcleo: sale con la base 0.8.13, que trae
también el botón **«Dejar entrar a Claude...»** en Configuración › Red (el
Panel de control, PANEL.BIN: lanza `SSHD /REMOTA`, como el acceso del menú
Inicio; sin el paquete `ssh` 0.9 lo dice).

## 14 bis. Hispa-Pentium se compila a sí mismo (CASTEL32)

*20/11/2026.* El núcleo y sus programas se pueden compilar **dentro de
Hispa-Pentium**: el compilador de Castel escrito en Castel, compilado para 32 bits,
es un programa del anillo 3 más (**CASTEL32.BIN**, con su ensamblador
**ENSAMB32.BIN**; [CASTEL32.md](../castel/docs/CASTEL32.md) §11). Con los fuentes
en el disco:

```
C:\NUC>\CASTEL32 SEMILLA.CAS -o \S\SEMILLA.ASM -I \BIB32 --gasto
C:\>ENSAMB32 S\SEMILLA.ASM S\NUCLEO.BIN
```

sale el mismo NUCLEO.BIN, octeto a octeto, que con ccastel.py y NASM (en QEMU, unos
8 s compilar y 3 ensamblar; el núcleo con sus 19 programas, 21 y 7). Y CASTEL32 se
compila a sí mismo dentro, hasta el punto fijo. Lo comprueba `castel/pruebas.sh`
en su parte 15 (`SOLO=castel32`).

## 14 ter. El Navegador (NAVEGA.BIN, la 0.8.3)

*21/11/2026.* Lo que faltaba (Carlos: «todavía le falta el explorador web»):
**un navegador de verdad**, que abre la web de hoy —ClicGest, hispados.es,
Google, Wikipedia— con sus hojas de estilo, sus imágenes, sus letras y su
JavaScript, en una ventana del escritorio, con pestañas, la rueda del ratón,
el portapapeles del sistema y descargas.

| | |
|---|---|
| ![ClicGest: entrar](pentium/navegador/01_clicgest_login.png) | ![hispados.es](pentium/navegador/02_hispados.png) |
| ![Google](pentium/navegador/03_google.png) | ![Wikipedia, con JavaScript](pentium/navegador/04_wikipedia.png) |
| ![El sitio de las pruebas: CSS de fuera con variables, JavaScript, fetch con galletas, PNG y JPEG](pentium/navegador/05_prueba.png) | ![El menú del botón derecho sobre un enlace](pentium/navegador/06_menu_enlace.png) |

**Es el Navegador completo de Hispa-486** ([NAVEGADOR2.md](486/NAVEGADOR2.md):
NetSurf 3.11 con lo nuestro —las variables de CSS, `@font-face` con WOFF y
WOFF2, grid, `gap`, esquinas redondas, sombras, 96 ppp y JavaScript con
QuickJS—), con un **frontal nuevo** sobre las llamadas de Hispa-Pentium. Los
fuentes de `w32/surf` (la red, las letras, las imágenes, el CSS, el
JavaScript) van **tal cual**; lo único que no sirve es su ventana de Hispa
Ventanas (`surf.c`). Así, lo que se arregle en uno vale para los dos.

### Cómo se maneja

Arriba, **las pestañas** (cada una con su «×»; la **+** abre otra con la
página de inicio) y **la barra**: Atrás, Adelante, Recargar (mientras carga,
Parar), Inicio, **la dirección** (con el candado verde en las cifradas: el
servidor en negro y lo demás en gris) y **el menú** (≡: Nueva pestaña, Cerrar
la pestaña, Copiar la dirección, Ver las descargas, Página de inicio, Acerca
del Navegador, Salir). Abajo, la línea de estado («Cargando…» en ocre,
«Conexión cifrada» en verde, el enlace de debajo del ratón, lo que lleva una
descarga). A la derecha, la barra de desplazamiento (el pulgar se arrastra).

| | |
|---|---|
| La rueda del ratón | mueve la página (o la caja con desplazamiento que hay debajo); con Mayús, a los lados |
| El botón derecho | en un enlace: Abrir el enlace en otra pestaña, Copiar la dirección del enlace, Descargar el enlace; siempre: Atrás, Adelante, Recargar, Copiar, Pegar, Seleccionar todo |
| F6 o Ctrl+L | a la dirección (elegida entera). Lo que no parece una dirección (con espacios, sin punto) se busca en Google; `C:\CARPETA\PAGINA.HTM` abre la del disco |
| F5 o Ctrl+R | recargar; Esc, parar |
| Ctrl+T, Ctrl+W | pestaña nueva, cerrar la de ahora (con el núcleo de la rama `controles-erp`, Ctrl+Tab y Ctrl+Mayús+Tab cambian de pestaña) |
| Ctrl+C, Ctrl+V, Ctrl+X, Ctrl+A | con **el portapapeles del sistema** (lo copiado en el Navegador se pega en el Bloc de notas, y al revés) |
| Flechas, Re Pág, Av Pág, Inicio, Fin, Espacio | mueven la página (en un campo, el cursor) |
| Retroceso | fuera de un campo: atrás |
| Tab, Mayús+Tab | en los formularios, al campo siguiente o al anterior |

`alert()` y `confirm()` de las páginas salen en un cuadro propio (otra
ventana, en el centro). **Las descargas** (lo que el servidor manda como
`attachment`, lo que no se puede enseñar, o «Descargar el enlace») van a
**`C:\DESCARGA`** con un nombre de 8+3 sacado del suyo («Informe anual
2026.zip» queda `INFORMEA.ZIP`; si ya hay uno, `INFORM~1.ZIP`), y la línea
de estado dice lo que lleva y, al acabar, dónde está.

**`NAVEGA.INI`** (junto al programa; todas las líneas son opcionales):
`Inicio=` (la página de arranque y del botón Inicio: `https://www.google.es/`
si no se dice; `resource:welcome.html` es la que va con el Navegador, sin
red), `Idioma=` (`es`: lo que se pide a las páginas) y `Descargas=`
(`C:\DESCARGA`). Las galletas que dicen hasta cuándo valen se guardan al
cerrar en `SURFGAL.TXT`, y lo de `localStorage` en `NAVEGA2.ALM`. Con un
`SURF.LOG` (aunque esté vacío) en la carpeta, apunta lo que hace (NetSurf en
`NS.LOG`, el JavaScript en `SURFJS.LOG`) y **F1** deja en `CAJAS.TXT` el árbol
de cajas y el de libdom de la página (así se encontró lo de Wikipedia).

### Dónde está: el paquete «navega»

Es un **paquete aparte** (no va con el sistema: el CD y la memoria USB no
crecen 2,4 MB), **`navega`** («navegador» no cabe: los nombres de paquete son
de 8 letras, como su registro `.PQI`), versión 0.1, que se instala desde
**«Programas y actualizaciones»** o con `PAQUETES INSTALA navega`. Necesita
`base >= 0.8.3` (el núcleo de abajo), `red` y `tls`. Lleva:

| | |
|---|---|
| `\HISPA\NAVEGA\NAVEGA.BIN` | el programa (2,0 MB) |
| `\HISPA\NAVEGA\NAVEGA.INI`, `LEEME.TXT` | las opciones; las licencias |
| `\HISPA\NAVEGA\RECURSOS\` | las hojas de estilo de NetSurf, sus textos en español, la página de inicio sin red y el diccionario de Brotli (para las letras WOFF2) |
| `\HISPA\NAVEGA\FUENTES\` | las letras DejaVu (Sans, Serif y Mono, normal y negrita), recortadas a las de Europa occidental (208 KB) |
| `\HISPA\MENU\NAVEGA.MNU`, `NAVEGA.ICP` | el acceso **«Navegador»** del menú Inicio y del tapiz (un globo con la flecha, de diseño propio: `navega/navega32.png`) |

Lo hace **`castel/nucleo32/navega/paquete.sh SALIDA`** (`NAVEGA.HPQ` y su
línea del catálogo, `CATALOGO.LIN`), con `tools/hpq.py opcionales` (la lista
`OPCIONALES`, para los paquetes que no van con el sistema) y `hpq.py linea`;
y `nucleo32/actualiza.sh` lo mete en el catálogo de Internet con los demás.
Sin instalar (las pruebas), en `\NAVEGA` y su acceso en `\MENU`
(`disco.sh ... navegador`).

Probado con PAQUETES (en QEMU: un sistema con base 0.8.2, red y tls, y una
memoria USB con el catálogo): `PAQUETES INSTALA navega` dice «Se va a
instalar: base 0.8.3 (en lugar de la 0.8.2), navega 0.1», comprueba las sumas,
los pone (con las carpetas de `\HISPA\NAVEGA`) y `PAQUETES COMPRUEBA` los da
por buenos; con el núcleo nuevo hay que reiniciar (sección 13).

### navega 0.2.2: «Acceder» y «Ver versión de ordenador» en clicgest.es

*22/11/2026, rama `navega-movil`.* Carlos, en el HP Mini (1024x600), no
encontraba en clicgest.es **dónde entrar** ni, tras pasar a la versión móvil,
**cómo volver a la de ordenador**. ClicGest no se toca: lo arregla el
Navegador. Las causas, todas del Navegador:

- **Sin SVG**: con menos de 1200 puntos, la cabecera de la portada
  (`navbar-expand-xl` de Bootstrap) pliega el menú, con «Acceder», tras el
  botón de las tres rayas, que es un **SVG en un `data:`**
  (`navbar-toggler-icon`): no se pintaba, el botón no se veía. Ahora las
  imágenes SVG se pintan con **NanoSVG** (`terceros/nanosvg`, zlib;
  `w32/surf/svgimagen.c`; `rgba()` se lee como `rgb()`). Al ponerlo salió un
  fallo viejo de la biblioteca de C: `truncf` y `roundf` (`w32/surf/apoyo.c`)
  se llamaban a sí mismas para siempre (gcc cambiaba `(float)trunc(x)` por
  `truncf(x)`): el Navegador se colgaba al pintar un trazo.
- **`position: fixed` con `bottom`**: lo fijo se colocaba respecto a la
  página, no a la ventana (`layout.c`, `layout_hispa_fijo`): la barra de abajo
  del modo teléfono (con «Más») y su hoja caían al final de la página y,
  como lo fijo se pinta respecto a la ventana, **no se veían nunca**.
- **`inset`** (libcss no lo conocía: `cssvar.c` lo cambia por top, right,
  bottom y left) y **`dvh`, `svh`, `lvh`** (y `*vw`: como `vh` y `vw`).
- **`<details>` cerrado**: salía desplegado si su hoja le daba `display`
  (`box_construct.c`: lo de dentro que no es `<summary>` no tiene caja); y
  `dialog:not([open])` no se ve (`default.css`).
- **Los clics sobre lo que está encima** (la hoja «Más», con `z-index`): se
  los llevaban los enlaces de la página de debajo que venían después en el
  árbol. Ahora `box_hispa_arriba` (`box_inspect.c`) busca primero lo de encima
  que está en el punto (el de `z-index` más alto) y solo cuenta lo suyo, para
  los clics, el botón derecho y la rueda (que, sobre algo fijo, ya no mueve
  la página de debajo).

Y, como red de seguridad, **el propio Navegador** ofrece en el menú ≡ y en el
botón derecho **«Ver la versión para móvil» / «Ver la versión de
escritorio»**: cambia el User-Agent de ese sitio (con `; Mobile`, también
`navigator.userAgent`), recarga y lo recuerda por servidor en `NAVEGA2.INI`
(`Movil=servidor`). En ClicGest manda su galleta `cg_vista` (la de su enlace),
así que allí se vuelve con «Ver versión de ordenador» de la hoja «Más».

Pruebas: `tests/run_surf_pintado_tests.sh` (en el anfitrión,
`tests/surf/movil.html`, con `surfppm -enlace X Y`, que dice el enlace de un
punto) y la parte `navegador` de `castel/pruebas.sh` a 1024x600
(`servidor_pruebas.py`: `/portada`, `/panel`, `/vista`, `/ua`, `/svg.html`).
Probado también contra clicgest.es y su demo, solo mirando.

**La 0.8.5** (21/11, rama `pentium-085`: las ramas `pentium-programas` —con
`pentium-menu` y `pentium-rueda`—, `pentium-letras` —por `menu-letras`—,
`pentium-protege`, `pentium-escudo`, `pentium-wifi`, `opengl`,
`pentium-accesorios` y `pentium-sonido` juntas). Lo que se tocó al juntar:

- **La zona protegida con lo de las demás ramas**: WIFI.BIN se apunta (91) por
  `SELLO_WIFI` y la 94/95 piden la marca de servicio; SONIDO.BIN, la 195 por
  `SELLO_SONIDO` y la 196-199 con la marca; `cargar_servicio` para `ESCUDO.BIN
  /VIGILAR` y `SONIDO.BIN /ARRANQUE`; en la tabla, lo del Navegador que
  faltaba (`SURFJS.LOG`, `NAVEGA2.ALM` —localStorage, secreto— y
  `NAVEGA2.INI`: con él instalado no podía escribir su registro de JavaScript).
- **La llamada 67** (poner el reloj del sistema) ya no es de cualquiera:
  atrasar la hora haría pasar certificados caducados (lo que la revisión de
  seguridad cerró en TLS). Solo los servicios, el asistente, INSTALAR y el
  modo administrador; el Reloj la pide con la 157 al «Poner en hora». La
  parte 25 lo prueba (el programa malo: acceso denegado).
- **La 96** junta el túnel (bit 8, Tailscale) y el Wi-Fi (bits 9, 12 y 13).
- **Configuración**, de 348 de alto en el mismo sitio (lo de arriba no se
  mueve): debajo del dock, «Red: Automático / Cable / Wi-Fi» y «Sonido:
  Volumen y sonidos...»; abajo, «Dispositivos...», «Red y Tailscale...» y
  «Cerrar». La bandeja: USB, red (o Wi-Fi), altavoz, pila y Escudo.
- **El teclado**: la tecla muerta con Mayús da Á, É, Í, Ó, Ú (y À, Â, Ë...)
  en la 437 de Hispa (`tools/hispa437.py`) y Alt Gr+E, el euro (F4h); el
  Navegador las traduce bien (`navega/frontal.c`, `alto437`).
- `usb.sh` con `USB_MB` (la memoria del HP Mini, de 256 MB: caben las firmas).
- **INSTALAR**: hasta 192 archivos y `CARPETAS.TXT` de 4 K (con el Wi-Fi, el
  sonido y los accesorios eran 98 y 1063 octetos, y se quedaban fuera
  `\HISPA\PAQUETES`, `\WIN32`, `\HISPA32` y el menú); si no caben, no
  instala a medias.
- **El menú Inicio con todo instalado** (el fallo de Carlos con la 0.8.4 en
  VirtualBox a 1282 x 724: el menú de antes crecía hacia abajo y tapaba la
  barra y «Apagar»): el nuevo, con navega, clicgest, win32, ssh, tailscal,
  escudo, wifi, sonido, accesori y 30 y tantos programas, a 1280 x 724 y a
  1024 x 600, queda siempre encima de la barra (la carpeta larga se desplaza
  con sus flechas), con «Inicio» y «Apagar equipo» a la vista; la parte 23 lo
  prueba también a 1280 x 724. Los accesorios no entran de salida entre los
  más usados (dejaban fuera la oficina): salen al usarlos.

Los paquetes: base, bloc, consola, ejemplos, red y tls **0.8.5**; paquetes
1.2; equipo 0.9.1; navega 0.2.1; win32 1.1 (OpenGL y DirectSound que suena);
hvprun 0.9 (el sonido); nuevos accesori 1.0, sonido 1.0, wifi 0.8.5, escudo
0.2 y sus firmas (escbase, escmes, escdia); ssh, tailscal, oficina y clicgest
0.2.5, iguales octeto a octeto a lo publicado. Probado en QEMU (`q35`, con
`intel-hda`) desde un disco instalado con el CD de la 0.8.4 y lo publicado
(con navega y clicgest), con el catálogo nuevo por HTTP: «Hay 11
actualizaciones» > «Actualizar todo» > «Reiniciar ahora» > «El núcleo nuevo
ha arrancado bien»; `PAQUETES INSTALA ESCUDO WIFI SONIDO ACCESORI` y las
firmas; tras reiniciar, el menú Inicio nuevo, el dock, la bandeja con el
altavoz y Escudo, «Revisar todo el equipo» (137 archivos, nada; los secretos
de otros no los lee), el Navegador con Google, ClicGest, Naves (suena),
`SSH` a otro equipo (recuerda su llave en `\HISPA\SSH`), `TAILSCALE`, la
alarma del Reloj (suena), «Poner en hora» (pregunta el modo
administrador), «ÁÉÍÓÚ €» en el Bloc, y `COPY` a `C:\HISPA`: acceso
denegado.

**La 0.8.12** (25/11, rama `pentium-0812`: las ramas `termo-fuerte`,
`informe-disp`, `usb-movil`, `bluetooth` y `wifi-sdio`, por ese orden, todas
sobre la 0.8.11). Lo que se tocó al juntar:

- **Una sola versión**: `VERSION_0812` en `hpq.py` (base, red y wifi) y
  `Usuario.VERSIÓN_TEXTO` («0.8.12»); `VERSION_BT`, la que pide el paquete
  `bluetoot` 0.1, es la misma (la rama la dejaba en la 0.8.11, que no tiene
  las llamadas del Bluetooth).
- **Las partes**: 19 bis (`informe`), 55 (`movil`), **56** (`bt`) y **57**
  (`rtl`): las tres ramas numeraban la suya 55. La sección del Bluetooth es
  la **14 tricies** (la rama la llamaba 14 undequadragies; el móvil es la 14
  undetricies).
- **Las llamadas**: 101 (el móvil: dentro de 90..101, la red), 224 con EBX =
  8 (la carga fuerte), 226, 8 (la ficha del SMBIOS, de cualquiera), 240 a
  248 (el Bluetooth); las 159, 160, 220-225 y 238, como estaban. Ninguna se
  pisa; `wifi-sdio` no añade ninguna (la SDIO va por la 160 y lo que ya
  daba la red al Wi-Fi).
- **`semilla.cas` y `usbcal.cas`**: el móvil (`Usbmovil`) y el Bluetooth
  (`Usbbt`), los dos, al enumerar y al desenchufar.
- **El Wi-Fi por SDIO arranca con el escritorio** (`wifi_por_sdio`, en
  `semilla.cas`): el escritorio solo ponía en marcha RED.BIN si había una
  tarjeta de red en el PCI (la clase 02), y el Wi-Fi de las tabletas no lo
  es; ahora también con la controladora SDIO de Bay Trail o Cherry Trail
  (8086:0F15, 8086:2295) en el PCI o, con su puente (8086:0F00, 8086:2280),
  con `\SDIO.TXT` o sin ninguna controladora SD en el PCI (el «modo ACPI»
  del Acer One 10). Es la misma regla de `busca_tarjeta` en `rwifi.cas`.
- **INSTALAR lleva `\SDIO.TXT` a la raíz** de lo instalado, como
  `\SDHCI.TXT` (WIFI.BIN y el núcleo lo buscan en la raíz del sistema o en
  la X:; en `\HISPA` no lo veían).
- **`usb.sh`** con `PRUEBA_SDHCI=1` y `PRUEBA_WIFI_SDIO=1` a la vez (la
  memoria de instalar del Acer One 10): el eMMC y la SD son las entradas 1 a
  4 y el Wi-Fi, la 5 a la 7 (las dos se numeraban desde la 1).
- **«fichaequipo»** (ACPI.BIN, para la pantalla táctil y el giro de la
  pantalla del Acer One 10): con esa palabra en la línea del cargador, al
  ponerse en marcha deja la ficha técnica en **`\EQUIPO`** de la unidad del
  sistema (las tablas ACPI, sin MSDM ni SLIC, y `PCI.TXT`: lo mismo que el
  Termómetro deja en `\TERMO\EQUIPO`, sin tocar lo suyo) y en `ACPI.TXT` una
  línea «ACPI: I2C (ficha):» por cada aparato con un I2cSerialBus en su
  `_CRS` (o en sus ResourceTemplate) o con un `_HID`/`_CID` de pantalla
  táctil o acelerómetro conocido (PNP0C50, MSSL1680, GDIX1001, EGA0001...;
  BOSC0200, KIOX000A, KXCJ9000, SMO8500, BMA250E...): su ruta, `_HID`,
  `_CID`, `_STA`, la dirección y la velocidad, la controladora, la GpioInt
  y la interrupción. Solo leer: ni `_INI` ni `_PS0` (`i2c_lista`, en
  `i2chid.c`). La llevan las entradas «con ACPI» de `PRUEBA_SDHCI` y
  `PRUEBA_WIFI_SDIO`; la parte 57 lo prueba con la SSDT de tableta
  (`hazsdhci.py ... sdio`: una I2C5 con un BOSC0200 y un MSSL1680 de `_STA`
  0).

Los paquetes: base **0.8.12**, red **0.8.12**, wifi **0.8.12**, termo **1.2**,
equipo **0.9.6**, el nuevo **bluetoot 0.1** (`base >= 0.8.12`); lo demás, tal
cual lo publicado.

**Las pruebas de la 0.8.12** (25 y 26/11, el código en 864338cc; después,
solo pruebas). En el PC de Albinyana (ya con KVM, `tools/pruebas_castel_pc.sh
-j 12`, en dos tandas, y otra vez las que fallaban con -j 6, 4 y 2) y en el
VPS (una a una, con `nice`, de noche): las 54 partes, **5202 bien, 0 mal**:
`16` 139/0, `06` 171/0, `07` 102/0, `castel32` 67/0, `castel64` 72/0,
`caliente` 79/0, `paquetes` 108/0, `red` 78/0, `acpi` 78/0, `tls` 72/0, `cd`
77/0, `pantalla` 98/0, `dispositivos` 104/0, `informe` 76/0, `ssh` 72/0,
`lectores` 79/0, `win32` 90/0, `rueda` 71/0, `menu` 95/0, `programas` 92/0,
`protege` 76/0, `wifi` 107/0, `accesorios` 81/0, `sonido` 109/0, `pluma`
79/0, `cuentas` 85/0, `pintura` 73/0, `pdf` 77/0, `navegador` 100/0, `zip`
118/0, `mirador` 75/0, `usuarios` 109/0, `panel` 108/0, `bloc` 119/0,
`reproductor` 111/0, `win32juegos` 118/0, `juegos` 98/0, `oficina` 101/0,
`correo` 193/0, `agenda` 91/0, `cortes` 88/0, `iconos` 95/0, `compat` 89/0,
`touchpad` 113/0, `punteros` 136/0, `i2chid` 96/0, `sdhci` 84/0, `intel`
63/0, `termo` 167/0, `movil` 89/0, `bt` 77/0, `rtl` 69/0, `escudo` 100/0 y
`uefi` 88/0. En el VPS: `informe`, `dispositivos` y `compat` (el PHP del PC
no tiene mbstring: `mb_check_encoding` da 500), `pluma`, `cuentas` y
`navegador` (sin qpdf, poppler ni ImageMagick en el PC), `sdhci` y `uefi`
(sin los GRUB EFI ni el OVMF de 32 bits en el PC: allí la `sdhci` da 82/0,
sin las dos del arranque por UEFI) y `termo` (en el PC, con la KVM dentro de
WSL, dos de la prueba de la RAM —los otros procesadores y Esc— fallan una
vez sí y otra también: 159/2; en el VPS, 167/0). La **32** no acaba en las
dos horas del guion (lleva todas las de la 0.8) y sigue con los 12 fallos
del explorador de la 0.8.8 (ninguno nuevo; la cifra de los programas de la
memoria USB, 41, estaba vieja: son 45).

Lo arreglado en las pruebas por el camino: la `sdhci` miraba el arranque
por UEFI de lo instalado sin el « sdhci=...» que INSTALAR pone desde la 0.8.10
(los 2 fallos «INSTALAR no deja bien el arranque por UEFI», también en la
principal: `EFI\BOOT` no estaba vacío, el `mdir` se cortaba); la `06` y la
`32`, 45 módulos (con BT.BIN); `pantalla` y `rueda`, el Administrador de
dispositivos desplegado con «*» (desde `informe-disp` se abre recogido); y
esperas que con la máquina cargada no llegaban: `ssh` (QEMU abre el puerto
después de compilar la semilla, más de 2 min: 120 s no daban, ya en la
0.8.11), WireGuard y Tailscale, el UHCI de la `06`, el escritorio y «Usar:
Cable» del `wifi`, y la 8d y la RAM del `termo`.

**La 0.8.13** (26 y 27/11, rama `pentium-0813`, sobre la 0.8.12): las ramas
`hpmini-radio`, `acer-instalar`, `termo-121`, `paq-grupos`, `p4b`, «Dejar
entrar a Claude» en Configuración › Red, `acer-wifi` (la RTL8723BS del Acer
One 10 ya conecta: la tabla RadioA con sus condiciones, las antenas del EFUSE,
la prueba de antenas) y `pentium-rtl8153` (la red por USB de cable, CDC-ECM,
parte **59**, `SOLO=redusb`). Suben base, wifi y red a la 0.8.13 (la red, por
encima de la 0.8.12.1 publicada), paquetes 1.9, accesori 1.1.1, hvprun
0.10.1, oficina 1.1.1 y navega 0.2.4. Al juntar, `usb.sh` (las memorias de
prueba `PRUEBA_WIFI_RADIO`, `PRUEBA_WIFI_RECIBE` y `PRUEBA_RED_USB`, todas).
`tableta-usb` (la tableta USB de QEMU y VirtualBox como ratón absoluto) se
queda fuera: con ella, `dispositivos` da 74/30 e `informe` 66/10 (las dos
usan la `usb-tablet` como el aparato «SIN CONTROLADOR»; hay que rehacer esas
pruebas antes). Las pruebas (27/11; PC de Albinyana, -j 12 en dos tandas, y
en el VPS `wifi`, `navegador`, `pintura` y `termo`, que en el PC fallaban por
la carga, el compilador o ImageMagick): las 56 partes, **5416 bien, 0 mal**
(`redusb` 84/0, `rtl` 69/0, `wifi` 119/0, `termo` 185/0).

**La 0.8.14** (28/11, rama `pentium-0814`, sobre la 0.8.13): las ramas
`remota-segura` (la consola remota con la revisión R1-R5: la huella antes del
código, el cortafuegos por la tarea, `Tarea.visita`, la contraseña siempre y
la pausa por fallos), `paq-sigue` (DESCARGAR con `.PAR`/`.PAI` y Range;
PAQUETES con `.PAS`), `ventana-unica` (`unica.cas`, el tope de 16 ventanas,
los cerrojos con nombre de la llamada 239; parte **60**, `SOLO=unica`) y
`acer-tactil` con TÁCTIL 2 (la pantalla táctil del Acer One 10, las I2C de
LPSS en modo ACPI, el giro con el acelerómetro, la batería sin ACPI y la
llamada 161; parte **61**, `SOLO=tactil`), y los arreglos de la auditoría
de Claude 1 sobre la 0.8.13 (P0 a P7, la 66 con permiso y la 41 con
`puede_lanzar`; sus pruebas, en las partes 8, `paquetes`, `ssh` y `panel`).
La base da tres números (DISPOSIT /ENVIAR, VER): la 0.8.14, no la 0.8.13.1
de las ramas. Suben base, red y wifi a la 0.8.14, ssh 0.9.1 (pide base y
red 0.8.14) y paquetes 1.9.1. Al juntar: `hpq.py`, `usuario.cas` (la 41 con
`puede_lanzar` antes de `ya_abierta`), `escritorio.cas` (importa `Unica` y
`Acel`) y `pruebas_uefi.sh` (lo del 8042, también de `X:\ARRANQUE.TXT`: por
la serie, la línea del núcleo y la de RED.BIN se mezclaban). Las pruebas
(28/11; PC de Albinyana, -j 12 en dos tandas, y en el VPS `termo`,
`navegador`, `pintura` y `ssh`; `panel`, `reproductor`, `dispositivos` y
`uefi`, otra vez solas, por la carga): 57 partes, **5448 bien, 0 mal**
(`tactil` 105/0, `unica` 77/0, `remota` 87/0, `paquetes` 121/0, `ssh` 73/0,
`uefi` 89/0). `termo` (185): con todo menos TÁCTIL 2 (cab6e72a), 185/0 en el
VPS; con TÁCTIL 2, cada comprobación bien en alguna de tres pasadas (VPS
183/2 y 182/3; PC 174/1 hasta el tope de 2 h): los fallos son líneas de la
serie mezcladas (`termoram` y TERMO.BIN escriben a la vez) y tiempos fijos
con el VPS cargado por otras sesiones.

**La 0.8.15** (28-29/11, rama `pentium-0815`, sobre la 0.8.14): los parches
de Claude 1 sobre la 0.8.14 (**P8**: escribir en todo el sistema y cambiar
las cuentas, solo con el modo administrador; la 157 con su motivo, el de
instalar solo para PAQUETES y el de las cuentas para USUARIOS.BIN; **P6**: los
secretos de cada usuario en `AJUSTES\NAVEGA`, `SSH` y `CORREO`, de su dueño
Y de su programa, con la mudanza a prueba de cortes), la rama
`pentium-multimedia` (`mmreloj.cas`, `multimedia.cas`, la llamada 250, los
mandos USB; parte **63**, `SOLO=multimedia`), lo de Pentium de `cd-musica`
(el CD de música de verdad; parte **62**, `SOLO=cdmusica`; y, del ASUS,
Mi equipo dentro del CD: «Pista 01.cda»... con su duración, y el
Reproductor desde la pista), el **cerrojo por línea** de la salida del
núcleo y la **vuelta 3 de la auditoría** (`\I2C.TXT`, `\SDIO.TXT` y
`\SDHCI.TXT`: solo de ACPI.BIN y de la unidad del sistema, y sus
direcciones solo en zonas de aparatos que no sean de otro; el modo HID
acotado; la 239 «PAQUETES», solo de PAQUETES; la ventana única por el sello;
la visita, sin portapapeles, tapiz, USB ni CD) y «Dejar entrar a Claude» sin
un administrador con contraseña (la ventanita del núcleo, motivo 3). Las
pruebas del Termómetro esperan a lo que toca («t:espera ...») en vez de
tiempos fijos, y `tq_informe` ya casa (LC_ALL=C). Lo del Acer One 10 de
verdad: el giro de la pantalla del lado que toca, la salud y los ciclos de la
batería por I2C, apagar sin ACPI por el PM1_CNT del chipset de Intel
(`energia.cas`, la base de ACPI del 00:1F.0 + 04h) y, en WIFI.BIN, el
tráfico cada 5 s en WIFI.LOG, el aviso si deja de oír, el WIFI.LOG de antes
en WIFIANT.LOG, volver a la red con un RED.BIN nuevo y el chip apagado de
verdad al relanzarlo. La revisión de Fable: los pedidos copiados una vez
(250,4, 134, 64/65, 34), el teclado de quien lo tiene (la contraseña del modo
administrador), la visita y otros usuarios fuera del escritorio del dueño,
los hijos de lo que se acaba, los programas de la raíz (\HISPA antes; los
\*.BIN de la raíz, de nadie) y las carpetas con secretos sellados (ni
renombrar ni borrar); y sus medios M1 (DESCARGA.BIN escribe en
`PAQUETES\BAJADAS` solo si lo lanza PAQUETES: lanzado por otro, sin su
sello), M2, M3 (un servicio no hereda el modo administrador de quien lo
despierta), M4, M5 (RNDIS: el desplazamiento y el largo de lo que dice el
móvil, sin sumas que den la vuelta) y M7 en lo que quedaba (los sectores en
crudo, la 64/65, para INSTALAR solo con el modo administrador pedido:
`admin_elevado`, no el tipo de cuenta; los renglones de SSH y de los
túneles, SOLO_ADMIN, siguen mirando el tipo de cuenta: para la 0.8.16). De la consola remota (R5 y el 8 de
la vuelta 3): el saludo y el intercambio de SSHD /REMOTA, en 20 s (antes 60)
y quien no llega cuenta como un fallo de su origen; 32 fichas de origen
(antes 8) y, con todas en pausa, la que llega no echa a ninguna (entra ya en
pausa). Y `registro.cas` sin renglón del módulo: dos tareas que apuntaban a
la vez (con el cerrojo por líneas, la primera puede esperar a media línea)
escribían en el mismo, y se perdía una línea (en las pruebas, «el
acelerómetro, derecha» del Acer de mentira). De la batería en el PC (con el
anfitrión cargado): en AC'97, la posición de la DMA con el CIV leído otra
vez tras el PICB (si cambiaba de trozo entre los dos, iba un trozo hacia
atrás); el retrazo de la VGA medido hasta tres veces antes de ir a ritmo
fijo; el Termómetro 1.2.2, cuyo resumen del envío dice el motivo del
archivo que no ha ido (antes, el del último: «un error (200: )»); y el
Navegador, que compila con GCC 14 o más (lo que faltaba por declarar). Y un arreglo de la rama multimedia: a un HID que no es
de arranque no se le dice nada (ni SET_IDLE) hasta ver que es un mando (con
el SET_IDLE, la tableta de QEMU se quedaba con el ratón). Suben base, wifi 0.8.15,
paquetes 1.9.2, ssh 0.9.2, navega 0.2.5, correo 1.0.4 (los tres piden la base
0.8.15), red 0.8.15, reproduc 1.1, equipo 0.9.7, sonido 1.1, win32 1.4 y termo 1.2.2. Quedan para la
0.8.16: lo demás del Wi-Fi del Acer de Fable (el flujo LPS al apagar, el
flanco del BB, GNT_BT, HISR entre agregados, el aborto de CMD53, las colas;
su simulador), su medio M6 (la red de la visita: decidir qué puede, porque
Claude la usa) y los bajos; y de Claude 1: las esperas con las interrupciones tapadas de `i2c.cas`,
el tope de `\REMOTA` y los hijos de la visita al acabar. La pausa para
todos tras tres códigos erróneos desde cualquier sitio (un bajo de R5) se
queda a propósito: sin ella, el código de 6 cifras se podría tantear desde
muchas IP a la vez.

**La 0.8.16** (29/11, rama `pentium-0816`, sobre la 0.8.15, que no se
publicó sola: Carlos, «júntalo todo»). Junta `acer-bluetooth` (el Bluetooth
de la UART del Acer, BLE y Mandos-1, sección 14 tricies), `pentium-consolas`
(Hispa-Nes, Hispa-System e Hispa-Spectrum, el paquete consolas 1.0: sección
14 duotricies), `pentium-tableta` (el modo tableta, TECLADO.BIN, la base y su
touchpad de precisión: 14 tertricies), `explorador-discos` (formatear y
particionar, la llamada 251: 14 quatertricies) y `pentium-ntfs-exfat` (NTFS de
solo lectura y exFAT, la 252: 14 quinquetricies). Lo que se ha hecho al
juntar: las partes de las pruebas, renumeradas (65 la tableta, 66 las
consolas, 67 los discos, 68 NTFS y exFAT; la 63 sigue siendo la multimedia) y
`SOLO=8` (lo de `SOLO=32` sin las de la 0.8, para repartir la batería en el
PC); el acelerómetro de mentira con lo de las dos ramas (las «derechas» antes
de girar, de la 0.8.15, y la ventana casi plana de la Tableta-3); los
sectores en crudo (64/65) con la copia única del pedido (Fable C1) y
`admin_elevado` (M7) de la 0.8.15, y **sin el modo administrador, solo un
sector y solo los de las tablas** (`se_lee_sin_admin`: el primero, lo de antes
de la primera partición de un MBR, la cabecera y las entradas de una GPT y su
copia del final, y el primero de cada partición; la rama dejaba leer los 34
primeros y los 34 últimos de cualquier disco, y en un MBR o un disco sin tabla
eso son archivos de un volumen; ni la visita de la consola remota);
TECLADO.BIN, que la rama solo hacía para sus pruebas, en los medios
(`sistema.sh`, como BT.BIN) y en la base; «¿Pasar a modo tableta?» se quita
sola cuando ya hay teclado y ratón (con un ratón que llega después, el primer
clic caía en «Sí»: la parte del USB en caliente); «Forma de uso» en
Configuración solo cuando hace falta, como el Bluetooth y los mandos (con una
pantalla táctil I2C o USB, un acelerómetro, la Tableta elegida o en tableta
ahora: `panel_forma`), así un PC de mesa sigue con el Panel de tres filas de
siempre (con ella siempre, se movía todo 48 puntos y fallaban las pruebas de
la pantalla, de Programas y de los dispositivos); las consolas en el grupo
«Todos los juegos»; y **CASTEL32**: un texto va en la lista de los datos por
su etiqueta T_n y no por su sitio en la tabla de los textos (`tablas.cas`,
`dato()`): con las letras del modo tableta en el núcleo (unos 700 K de bloques
«ensamblador», que CASTEL32 guarda como textos, ahora al 89 %) el sitio pasaba
de 7FFFh, se tomaba por una global y el texto no salía (T_40 sin definir); el
tope de la prueba del gasto, 95 % para los textos y 60 % para el árbol (lo que
falta: las referencias de 32 bits o las letras fuera del núcleo). Y **ENSAMB32**
(`montador.cas`): las etiquetas con nombre, en 512 K si hay memoria (en el DOS,
ENSAMBLA sigue con sus 192 K): con este núcleo, «demasiadas etiquetas». Lo
que salió con la batería: la forma de uso del escritorio se llamaba
`forma_vista` y `nombre_forma`, como la del puntero de Ventanas y Cursores, y
las tapaba (el puerto serie decía «puntero: forma 2 (Automático)»): ahora
`forma_uso_vista` y `nombre_forma_uso`; al apagar o reiniciar, el escritorio
no espera a la ventana del teclado en pantalla (TECLADO.BIN no atiende
«cerrar»: con él en la base, apagar se quedaba en «Estos programas no se han
cerrado»); las consolas leen los mandos configurados (MANDOS-1) en el orden de
dentro, tipo Xbox, por su sitio (el Círculo del DualShock 4 daba la B de la
NES); y en las pruebas, el Cuadrado del DualShock 4 es la X (la multimedia),
48 archivos en M: y `SOLO=8` solo con la octava. Y en la batería del PC: «Forma de uso» en la
columna del Panel (PANEL.BIN) también solo si hace falta (`AJ_HAY_FORMA`, el
ajuste 38 de solo leer, con `Preferencias.forma_hace_falta`: con ella siempre,
el Tabulador llevaba a otro sitio); la diferencia con la hora de Internet,
redondeada (`Zonas.texto_diferencia`: dos días justos salían «1 d 23 h»); y,
en las pruebas, el saludo de SSH del cortafuegos con 12 s por intento y
PRUEBA.BIN («ruido») con un rato entre línea y línea (en un anfitrión rápido,
el primero acababa antes de que corriera el segundo). En el PC no hay
`mkntfs`: la parte 68 (NTFS y exFAT) se queda sin la partición NTFS en QEMU y
no cuadra; en el VPS, 78/0. Suben base y wifi 0.8.16, equipo 0.9.8, bluetoot 0.2,
consolas 1.0 (nuevo), bloc 1.0.2, consola y ejemplos 0.8.16, accesori 1.1.2
(los campos dicen al núcleo dónde se escribe, para el teclado en pantalla) y
pluma 2.0.3 (el corrector común), además de lo de la 0.8.15 (red 0.8.15,
paquetes 1.9.2, ssh 0.9.2, navega 0.2.5, correo 1.0.4, reproduc 1.1, sonido
1.1, win32 1.4 y termo 1.2.2). Agenda, comprim, juegos, mirador, pdf y tls
cambian solo por la biblioteca común recompilada (llamadas.cas): se quedan
los publicados.

**La 0.8.17** (30/11, rama `pentium-0817`, sobre la 0.8.16 publicada,
6153208c). Junta, en este orden: `acer-firma` (PAQUETES 1.9.3: la carpeta
`\PAQUETES` que encuentra sola, una memoria o la SD, con la firma mala ya no
deja al equipo sin actualizaciones: no se usa nada de ella y se mira en
Internet; con `ORIGEN.TXT` o `/DESDE=`, como antes; lo que le pasó al Acer con
la memoria de prueba de la 0.8.16), `fable-escudo-0816` (la prueba del
cortafuegos cuenta desde que RED.BIN escucha en el 22, por `SERIE_VIVA`, y el
núcleo se compila una vez para las tres pasadas), `consolas-rapidas` (la
pantalla con escritura combinada por la PAT, `combina.cas`; `copiar_lienzo`
hacia delante salvo si se pisan; componer sin lo tapado; el brillo sin leer
la pantalla; consolas 1.1 con F9 y `/ESTIRAR`: sección 14 duotricies, «La
pantalla completa, tan fluida como la ventana»), `bay-trail-emmc` (las
tabletas Bay Trail aprenden solas el eMMC, la SD, las I2C y la UART sin
ACPI; el icono «Instalar Hispa-Pentium» con `X:\INSTALAR.ENV`; el resumen al
final de `ARRANQUE.TXT`; los iconos de los paquetes en la memoria sin
instalar: sección 7, «Las tarjetas SD y el eMMC», «Sin entradas raras») y `ntfs-escritura` (NTFS de leer
y escribir, `ntfsesc.cas`, con las fechas en UTC y la zona del sistema;
partes 68 y 69, `SOLO=ntfsescritura`; [NTFS.md](NTFS.md)). Al juntar: un
solo choque de verdad, la lista de `importar` de `semilla.cas` (las dos ramas
añadían módulos: Combina y Grafico, y Acel; van los tres); `castel/pruebas.sh`
y este documento se juntaron solos (lo de cada rama en su sitio: la parte 69
y su `SOLO`, el `SERIE_VIVA` del cortafuegos y las dos comprobaciones de
acer-firma). Y por la norma de matar procesos (30/11): el `sshd` de OpenSSH
de las pruebas de SSH y del Termómetro (que se va al fondo solo y no es hijo
de la prueba) se para por su PID exacto solo si es mayor que 1 y su
`/proc/PID/cmdline` lleva la configuración de esa prueba (`mata_sshd`);
antes, `kill` a lo que dijera el archivo del PID. Ningún guion del repositorio
mata por nombre ni hacia arriba. Suben base y consola 0.8.17 (la Consola:
`CONSOLA orden` hace esa orden con `ORDENES /K`, para el icono de instalar),
equipo 0.9.9 (NTFS de escribir; si no, el motivo), paquetes 1.9.3, consolas
1.1 y pdf 1.0.1. Lo que salió con la batería en el PC (14 partes a la vez):
**Hispa-PDF**, AES-256 (R6): el «hash 2.B» se paraba con `e[n-1] <= ronda - 32`
contando las rondas desde 0, una de menos que la norma (ISO 32000-2,
7.6.4.3.4; pdf.js, qpdf): cuando ese octeto era justo (rondas - 32) aquí se
seguía, y uno de cada veinte PDF cifrados no lo abría qpdf («invalid
password»: 16 de 300; ahora 0 de 300). Lo cifrado con la 1.0 se sigue
abriendo (`hash_r6` con r = 7, la manera de antes, si la buena no casa), y
la parte de Hispa-PDF cifra cien veces y los mira con qpdf. Y la prueba de
SSHD espera a que el puerto serie diga que escucha en el 22 (`SERIE_VIVA`,
como la del cortafuegos) y no a que QEMU abra el puerto en 600 s: con este
núcleo y el PC cargado, compilar pasaba de ahí («Connection refused»). Agenda,
bloc, comprim, ejemplos, juegos, mirador, red y tls cambian solo por los
textos nuevos de `llamadas.cas` (los motivos de NTFS): se quedan los
publicados.

**La contraseña del administrador** (0.8.17, «(CLAVES)»; lo que dijo Carlos
en el Acer, instalado con clics: «Nunca me preguntó la contraseña de la
cuenta de administración. Solo el nombre de usuario»). El asistente del
primer arranque (`uasiste.cas`) crea el primer usuario como
**administrador** y le pide la **contraseña dos veces** (al menos 6 letras;
«Las dos contraseñas no son iguales»), con «Mostrar la contraseña», el aviso
de Bloq Mayús, Ctrl+V y el teclado en pantalla en sus casillas (la tableta:
dice su casilla al núcleo con la llamada 260). Sin contraseña se puede, a
sabiendas: la casilla «Sin contraseña: cualquiera que encienda el equipo
podrá cambiarlo todo (no se aconseja)»; solo entonces vale «Entrar solo al
encender». Lo hace el núcleo: la llamada 201 con `PU_PRIMERO`, que solo
acepta del sello de `ASISTE.BIN` y solo mientras no hay `USUARIOS.TXT`
(`Usuario.crea_primer_usuario`: Argon2id con `ARGON2.BIN`, y una línea en
`USUARIOS.LOG`); el usuario va antes que `HISPA.INI`, así que si no se puede
(sin `ARGON2.BIN`, el disco sin escritura) el asistente vuelve a salir y
nunca queda un administrador sin la contraseña que se escribió. Después, la
pantalla de entrada la pide. Sin escritorio (la entrada de modo texto de lo
instalado; solo en lo que deja INSTALAR, con su `\HISPA\GRUB.CFG`: un
disco de pruebas hecho a mano no pregunta), el primer arranque en la consola hace lo mismo
(`Entrada.primer_usuario_en_texto`: el nombre, la contraseña dos veces o,
con Intro sola, «¿Seguro que no quiere contraseña? (S/N)» y «¿Entrar solo
al encender?») y escribe `HISPA.INI`. Antes, el usuario de `HISPA.INI`
quedaba administrador sin contraseña y entrando solo (lo de los sistemas de
antes de la 0.9, que sigue así para ellos). INSTALAR copia `ARGON2.BIN` y
`USUARIOS.BIN` a `\HISPA` (la parte de instalar lo comprueba).

**Las casillas de contraseña** (0.8.17, «(CLAVES)»; Carlos: «a la hora de
poner el wifi, no sé qué contraseña estoy poniendo»). Una sola manera en todo
el sistema (`campoclave.cas`; en las ventanas de controles,
`Controles.campo_clave`, `mostrar_clave`, `aviso_mayús` y `clave_tecla`):
«Mostrar la contraseña», una casilla con su aspa (no depende del color);
«Bloq Mayús está puesto», en palabras y con su borde, mientras se escribe
en ella (el dato 19 del núcleo, `DATO_BLOQ_MAYÚS`; Bloq Mayús no manda
tecla: las ventanas que esperan lo miran cada cuarto de segundo); y Ctrl+V
pega la primera línea del portapapeles. En el asistente, Configuración ›
Usuarios, el Wi-Fi (al lado de la contraseña, sin cambiar lo alto de la
ventana), Hispa-PDF (la contraseña para abrir), Correo 1.0.5 (la de la
cuenta: «Mostrar») y «Dejar entrar a Claude» (ssh 0.9.3). La pantalla de
entrada y la ventanita del modo administrador del núcleo no enseñan nunca la
contraseña. Suben wifi 0.8.17, correo 1.0.5 y ssh 0.9.3.

**Las pruebas de la 0.8.17** (01/12, en el PC). Con CLAVES, tres pruebas
daban fallos, y en los tres casos el fallo era de la prueba, no del sistema:
- PAQUETES con un núcleo nuevo: con `HISPA.INI`, Prueba es un administrador
  sin contraseña, así que el núcleo pregunta por el modo administrador y la
  prueba ahora contesta «S».
- La tarjeta SD instalada: con usuarios, la consola del núcleo es solo para
  un administrador, así que al salir de ORDENES la prueba vuelve a entrar
  como Prueba.
- MMPRUEBA: si el programa ha estado parado más de 0,3 s (la máquina
  cargada), un salto del cursor de DirectSound ya no se cuenta como «hacia
  atrás».

Resultados: paquetes 123/0, sdhci 98/0 y multimedia 76/0. Antes estaban en
verde usuarios 132/0, wifi 121/0 y otras 62 partes. Los fallos de la 8 de
r9 eran del entorno: el tmpfs compartido del PC se llenó («No space left on
device»). Por eso ahora cada tanda va en su propio tmpfs (`RAIZ=`). La 8
llevaba 172 OK y 0 FAIL cuando se paró; queda pasarla entera.

**Seguridad del Bluetooth** (02/12, de la auditoría del 02/12: un CRÍTICO y un ALTO): un aparato emparejado por BLE ya no se acepta por BR/EDR (no tiene clave de enlace de BR/EDR), y el SMP solo admite las claves del aparato en el reparto, ya cifrado y tras la confirmación; con prueba en `tests/bt`. Sube bluetoot 0.3.

**Los arreglos de la auditoría del 02/12** (ramas `seg-pentium-0817-2` y
`seg-apps-pentium`, juntadas en `pentium-0817`):

- PAQUETES: la cabecera del paquete que se instala tiene que ser la misma
  que la del archivo cuya suma firmada se acaba de comprobar (antes, un
  .HPQ cambiado entre la comprobación y la instalación podía colarse).
- NTFS: el trozo de una unidad comprimida nunca pasa del búfer (una memoria
  NTFS preparada podía escribir encima de las variables del núcleo).
- La red: los datos que se contestan a un programa se copian de una vez,
  sin interrupciones (si el programa se iba en medio, podían llegar a la
  tarea siguiente).
- El sonido (llamada 191): cada trozo se copia sin interrupciones y
  mirando otra vez el canal (otro hilo podía cerrarlo en medio).
- El escritorio: el renglón de «/BORRAR» y la ruta (lo que se suelta en la
  papelera del dock) cabe entero (con una ruta larga se salía).
- El Wi-Fi: un mensaje de grupo antes de tener la clave de la conexión se
  descarta; el MIC se compara en tiempo constante; con cuentas, el
  firmware solo se carga de las carpetas del sistema.
- El Navegador: la caché de guiones va por su CONTENIDO, no por su
  dirección (`w32/surf` y `w32/navega`): un guion de otra web ya no corre
  con el origen de la que se visita.
- Hispa-PDF: un PDF con /ToUnicode ya no desborda la pila (`pdf/fuente.c`).
- Hispa-PDF: al reparar un PDF, la tabla de objetos que crece ya no deja
  punteros viejos (`pdf/documento.c`).
- El Asistente de compatibilidad: el instalador de las DLL se lee una sola
  vez, se le vuelve a mirar la suma y se usa desde una carpeta que el
  usuario no puede tocar (`compat/redist.c`).
- Comprimidos: el nombre Unicode (campo extra 7075h) de un ZIP siempre cabe donde se copia (`comprim/zip.c`).
- El Reproductor: un OGG Vorbis con un «vendor» de largo imposible se rechaza (`reproductor/dvorbis.c`).
- El Correo: lo que se descodifica con uudecode cabe siempre en lo que se
  reserva (`correo/mime.c`; antes se salía con solo abrir el correo).
- El Correo: un trozo «chunked» enorme ya no se cuela por la suma que daba
  la vuelta (`correo/red.c`: «quiere > max - n»).
- Tailscale: en la tabla de nombres solo entran nombres limpios (letras,
  cifras y «-»; el de MagicDNS, con puntos): el Hostname de otro nodo ya no
  puede poner un nombre como `actualiza.hispados.es` antes que el DNS
  (`tailscale/ts.c`).

Suben base y wifi 0.8.17, paquetes 1.9.4, red 0.8.17.1 y correo 1.0.5 y Hispa-PDF 1.0.1 (ya
subían en la 0.8.17), navega 0.2.6, comprim 1.0.2, reproduc 1.1.1, compat 1.0.1 y tailscal 0.8.10.
También suben bloc 1.0.3, ejemplos 0.8.17, tls 0.8.9, agenda 1.0.1, mirador
1.0.2 y juegos 1.0.1: compilados en el VPS (el mismo gcc 13 y NASM 2.16 que
lo publicado) cambiaban de verdad frente a lo publicado (la biblioteca de los
programas) sin subir de versión, y a los equipos instalados no les llegaba.
Los demás que salían distintos compilados en el PC (gcc 15, NASM 3) son
iguales a lo publicado con el compilador del VPS. Con ellos va también el ratón USB
inalámbrico de arranque del HP Mini 5103 (vuelve a mover la flecha).

**La carga fuerte** (rama `termo-fuerte`, marcas «(TERMO-FUERTE)» en el
núcleo y «(TERMO 1.2)» en el Termómetro; sobre la 0.8.11). Para ver si una
fuente o un cargador frenan a un portátil (el MSI GT80 Titan, que se congela
y «no tiene fuerza» para cargar Windows): con la carga de siempre, x87, el
ASUS GL553VD de referencia (i5-7300HQ, PL1 45 W) solo llegaba a 17,2 W.

- **El SSE en el núcleo** (`tareas.cas`, `prepara_sse` y `cambia_coma`; la
  sección del Termómetro, «La carga fuerte»): con FXSAVE (CPUID 1, EDX bit
  24) se encienden CR4.OSFXSR y, con SSE, CR4.OSXMMEXCPT (CR0.EM a 0, MP a
  1), y la coma flotante de cada tarea es la de FXSAVE (512 octetos: x87,
  MMX, XMM0-7 y MXCSR, en `fx_zona`, una por ficha, alineada a 16); sin
  FXSAVE (Pentium, Pentium MMX), `fnsave`/`frstor` como antes. **Ya no es
  perezoso**: la de la tarea que sale se guarda siempre al cambiar; la que
  entra, si ya la ha usado, se pone; si no, se queda una limpia (x87 tras
  `fninit`, XMM a 0, MXCSR = 1F80h) con CR0.TS, y la excepción 7 se la da la
  primera vez. Así nunca hay en los registros nada de otro programa (ni
  leído por ejecución especulativa: LazyFP, CVE-2018-3665), y lo que no usa
  coma flotante no paga nada. **Nada de AVX** (pide XSAVE, CR4.OSXSAVE,
  XCR0 y el estado YMM: sección 16).
- **La carga fuerte del Termómetro** (1.2): SSE2 en la tarea hija y en los
  demás procesadores (`termo.cas`, `termo_ap_fuerte`), elegible con F
  («Carga: ligera / fuerte») y con «cargafuerte» en la línea del cargador;
  la ligera, igual que antes. Y «Enviar a Carlos» que dice cómo ha ido, la
  alimentación de cada prueba con todas sus lecturas y Calentar que espera
  a la primera lectura de ACPI.

Los paquetes (de esta rama): base **0.8.12**, termo **1.2** (`base >= 0.8.12`).

**El informe de los dispositivos** (rama `informe-disp`, sobre la 0.8.11). «Enviar informe
de los dispositivos que fallan» en Configuración › Dispositivos (sección
«Enviar informe de los dispositivos que fallan», en la del Administrador de
dispositivos): el botón, la vista de lo que se manda, «Enviar»/«Cancelar»,
«ENVIADO (número de informe ...)» o «NO ENVIADO: ...» y la copia en los
Documentos; la llamada **226, 8** (la ficha del equipo del SMBIOS, sin el
número de serie, el UUID, el SKU ni el inventario: de cualquiera); y el
receptor `tools/informe-disp/` (`informe.php`, `informe-mover.sh`, el bloque de
nginx e `INSTALAR.txt`; sin instalar: lo pone Carlos). Los paquetes: base
**0.8.12** (el núcleo) y equipo **0.9.6** (DISPOSIT.BIN). Las pruebas:
`SOLO=dispositivos` 104/0 (con la 19 bis nueva, `SOLO=informe`, y el árbol recogido).

**El móvil por USB** (rama `usb-movil`; sección 14 undetricies): el
«Anclaje de USB» de Android, RNDIS y CDC-NCM (`usbmovil.cas`, la llamada 101,
y `rmovil.cas` en RED.BIN), con la prioridad cable > móvil > Wi-Fi. **El
Bluetooth** (rama `bluetooth`; sección 14 tricies): `BT.BIN`, la pila (HCI,
SSP, L2CAP, SDP, HID), los teclados y ratones, el icono del Panel de control
con un adaptador; las llamadas 240 a 248. **El Wi-Fi por SDIO** (rama
`wifi-sdio`; en la sección del Wi-Fi, «La Realtek RTL8723BS por SDIO»): SDIO sobre la SDHCI y la
Realtek RTL8723BS del Acer One 10, sacada de Linux; ACPI.BIN aprende la SDIO
y cómo se enciende el chip en `\SDIO.TXT`.

**La 0.8.11** (25/11, rama `sin-admin`, empezada: este arreglo). El HP Mini
de la asociación con la 0.8.10 instalada y un solo usuario, «Biblio2»,
normal, sin ningún administrador; y su BCM4313 que «sigue sin encontrar
Wi-Fi», sin que Biblio2 pueda poner `Registro=SI`:

- **Sin ningún administrador** (sección 14 tredecies, «Sin ningún
  administrador»): la pantalla de entrada (y la entrada en texto) ofrece
  crear uno o hacer administrador a uno con contraseña, solo en la pantalla
  de verdad, y queda en `\HISPA\USUARIOS.LOG`; el núcleo ya no hace
  administrador al primero por su cuenta; el último administrador no se
  quita ni se hace normal (núcleo y Configuración › Usuarios).
- **Un usuario normal pone al día lo instalado** con el catálogo firmado
  (PAQUETES 1.8 y la llamada 200, 6); lo demás de PAQUETES, solo un
  administrador.
- **Lo que lanza ACTUALIZ /BANDEJA** («Verlas») es del que ha entrado, no del
  sistema (un usuario normal instalaba y quitaba por ahí).
- **El diagnóstico del Wi-Fi** (sección del Wi-Fi, «El diagnóstico, sin
  Registro=SI»): `WIFI.LOG` con un DIAGNÓSTICO al final cuando algo sale
  mal, que no se borra si `WIFI.BIN` arranca otra vez (RED.BIN: «/OTRA»), y
  la ventana dice qué tarjeta y dónde está.
- **Cómo pudo pasar** (mirado en el código de la 0.8.10, sin el disco del HP
  Mini delante): ni el Asistente ni INSTALAR crean usuarios (dejan el de
  `HISPA.INI`, administrador); la 201 ya no dejaba quitar ni degradar al
  último; y al leer un USUARIOS.TXT sin ningún «A», el núcleo hacía
  administrador al primero (solo en la memoria). Por esas vías no se llega a
  «ninguno»; sí, con un USUARIOS.TXT cuya línea del administrador no se lee
  (cortada o estropeada) o con un administrador
  cuya contraseña nadie sabe o no se puede comprobar (sin `ARGON2.BIN`). Al
  arrancar la 0.8.11, el registro dice cuántos administradores ve.

Los paquetes: base **0.8.11**, paquetes **1.8**, red **0.8.11** (RED.BIN, el
«/OTRA»), wifi **0.8.11** (WIFI.BIN y REDWIFI.BIN).

**Las pruebas** (25/11, en el VPS, una a una con `nice`): `usuarios` 109/0
(la sección 5 nueva: el HP Mini con solo Biblio2, en texto y con el
escritorio), `wifi` 107/0 (con «4 quater»), `paquetes` 108/0, `programas`
92/0 y `compat` 89/0 (estas tres, por lo que lanza ACTUALIZ /BANDEJA y el
PAQUETES nuevo).

**La 0.8.10** (24/11, rama `pentium-0810`: las ramas `termometro` —la de
después de la 0.8.9: la batería que se relee, SMBIOS 3, MSDM fuera, las zonas
PCI de 64 bits movidas debajo de los 4 GB, SMI_COUNT, Machine Check, el
traspaso del EHCI, «sin8042»...—, `prueba-asus-i2c` —el I2C-HID, probado en el
ASUS GL553VD—, `pentium-intelwifi` —la RTL8111/8168 y la Intel 7265, etapa
1— y `pentium-sdhci` —el eMMC y las SD, probado en el Acer One 10—, por ese
orden; y en la misma rama, lo que se vio en los equipos de verdad mientras
se juntaban). Lo que se tocó al juntar:

- **Una sola versión**: `VERSION_0810` en `hpq.py` y `Usuario.VERSIÓN_TEXTO`
  («0.8.10»: el tercer número de dos cifras, que `arreglo_de_la_versión` y
  `compara` de PAQUETES ya leen bien).
- **Las llamadas 159 (I2C-HID) y 160 (SDHCI)**, las dos en ACPI.BIN
  (`acpi/pentium/hacer.sh` compila `i2chid.c` y `sdhci.c`; `servicio.c` da
  primero los touchpads —«sini2c»— y luego las SD —«sinsdhci»—), en
  `usuario.cas` y en la tabla de las llamadas.
- **`registro_luego`** (semilla.cas): el bucle de los dos minutos de
  `termometro` y, al medio minuto, lo del USB y lo del I2C-HID.
- **Las partes**: 52 (`i2chid`), 53 (`sdhci`) y 54 (`intel`: las dos ramas
  la numeraban 53). La sección del I2C-HID es la **14 duodetricies** (la
  rama la llamaba 14 quinvicies, que es el Asistente).
- **I2C-HID, el Monovate con la memoria v2** (en su sección): el touchpad
  se arranca una sola vez (los de _STA 0 de la misma controladora ya no
  prueban las direcciones de reserva; la misma pareja controladora y
  dirección, nunca dos veces; tras «otro mandaba en el bus», nada más en esa
  controladora). La parte 52 lo prueba con «i2csim» (dos controladoras de
  mentira en `i2c.cas`) y la SSDT «monovate».
- **SDHCI, el Acer One 10 instalado en el eMMC** («No se puede abrir
  \EQUIPO.BIN: no hay disco»: arrancado sin ACPI, el núcleo no sabía de la
  controladora): INSTALAR lleva `\SDHCI.TXT` a la raíz y su controladora a la
  línea del núcleo de GRUB.CFG (« sdhci=9094F000:e,9094D000»; «:e», un eMMC),
  PAQUETES la conserva en la entrada del núcleo de antes, y si por UEFI no
  se ve ningún disco el núcleo dice por qué puede ser. Lo que se hace con
  `\SDHCI.TXT` queda siempre en ARRANQUE.TXT («no está en X:», «es de otro
  equipo (dice ...; este es ...)», «uso X:\SDHCI.TXT»). Parte 53: instalar
  con `\SDHCI.TXT` y arrancar lo instalado con su línea, «sdhcisinpci
  sinacpi».
- **Bloq Num empieza apagado** (el Acer One 10: el firmware lo deja
  encendido y el teclado del dock, USB 06CB:2968, emula el teclado numérico
  y da 4 5 6 1 2 3 0 en U I O J K L M): al 8042, EDh; cada teclado USB, el
  SET_REPORT de sus luces al ponerse en marcha y cada vez que cambian (antes
  no se mandaba nunca). Panel de control › Teclado › «Bloq Num al arrancar»:
  apagado (por omisión), encendido o como lo dejó el firmware (la BIOS:
  0x417; por UEFI no se sabe). Parte 06: las luces que siguen a Bloq Num.
- **La RTL8168H del ASUS GL553VD**: el FIFO compartido se mira en
  LINK_LIST_RDY (MCU, bit 1, como r8169: con el OCP E00Eh decía «no dice que
  esté listo» las dos veces); la 8168G/H sin EEE ni ALDPS ni el paso a L2/L3
  (el enlace se caía y bajaba a 100 y a 10 Mbit/s), y a negociar otra vez; el
  reparto de la red no elige un Wi-Fi que no está listo (sin firmware, MAC a
  0); el ACK de DHCP repetido no se dice dos veces.
- **La Intel 7265 del ASUS** (con su firmware ya escanea: 8 redes): el
  firmware se busca en X:\FIRMWARE, \FIRMWARE, \HISPA\FIRMWARE, C:\FIRMWARE y
  C:\HISPA\FIRMWARE, por su nombre largo o cualquier .UCO con la cabecera de
  iwlwifi, y si falta, WIFI.LOG dice dónde ha mirado y con qué nombres; la
  respuesta al escaneo sin estado no es un fallo. **Privacidad**: en WIFI.LOG,
  del BSSID solo los dos últimos octetos y el nombre solo de la red pedida
  (los BSSID y los nombres de los vecinos sitúan la casa en un mapa, y los
  registros van en los informes).
- **USB**: el aparato que no se deja enumerar, hasta dos reintentos (el
  segundo, tras medio segundo y con más tiempo tras el reinicio del puerto).
- **Las cuatro ramas del Termómetro** de la tarde (`termo-disco` 044968f,
  `termo-nvidia` ab32de3, `termo-potencia` be01d39 y `termo-ram` 5023692,
  sección 14 quatervicies): los discos de dentro (SMART, NVMe, la prueba de
  lectura: la llamada 238), las NVIDIA (225), la potencia (RAPL y los MSR de
  la lista) y la prueba de la memoria RAM (226). En `termo.c`, los cuatro
  veredictos y el INFORME con un búfer de 48000 (la RAM sola lleva hasta
  17000); la línea «Falta, para otra vez» solo dice la RAM si no se ha
  probado (lo de los discos va en DISCOS); en LEEME.TXT, la 10 los discos y
  la 11 la RAM. **La seguridad** (decisión del coordinador): la 226 (la
  ventana sobre la RAM alta deja leer restos de memoria) y la 238, solo con
  «termo» en la línea del cargador (la memoria del Termómetro) o en el modo
  administrador; de la 220 y la 225, leer sigue siendo de cualquiera, pero
  lo que escriben (borrar las marcas de freno, encender la gráfica), no.
- **Las pruebas que cambian**: la 06 con lo de `termometro` (el traspaso de
  la BIOS en la línea del EHCI; ARRANQUE.TXT está en la 437: con LC_ALL=C);
  la 52 y la 53 con el singular («1 teclado, 1 ratón») y el SCR que dé
  QEMU (la 10.2 del PC da otro que la 8.2 del VPS); la del Panel, con algo
  más de margen para la hora (con el PC cargado quedan tres minutos de los
  cinco).

Los paquetes: base **0.8.10**, paquetes **1.7** (el núcleo de antes también con
multiboot2 y con « sdhci=»), red y wifi **0.8.10**, termo **1.1** (pide la base
0.8.10: SMI_COUNT, Machine Check y la llamada 220 con EBX = 5, 6 y 7); lo
demás, tal cual lo publicado (tailscal sigue en la 0.8.9).

Y lo que se vio por la tarde en los equipos, en la misma rama: **las descargas
largas que se cortan** (ESCMES.HPQ, 25 MB, «al 12 %» en el HP Mini por Wi-Fi):
DESCARGA deja lo bajado en NOMBRE.PAR (con NOMBRE.PAI: la dirección, la ETag y
Last-Modified) y la próxima vez que se pide la misma dirección sigue desde
ahí (Range con If-Range); 5 intentos, con «Reintentando (2 de 5)» en la barra;
los 30 s sin datos, por el reloj. PAQUETES dice en corto por qué no hay lista
de paquetes (la red, la firma, otro servidor) y **Escudo 0.2.2** lo intenta
otra vez a los 10 s y lo dice en una línea que cabe. WPA renueva la clave por pares y
la de grupo (rama `wpa-renueva`: «Las claves se renuevan», en el Wi-Fi). Paquetes: red
0.8.10 lleva el DESCARGA nuevo; paquetes 1.7, el mensaje; escudo **0.2.2**.

**Las pruebas de la 0.8.10** (24/11). En el PC de Albinyana (sin KVM: WSL sin
virtualización anidada), con `tools/pruebas_castel_pc.sh -j 6`, las 42 partes
(las 39 de la 0.8.9 y `i2chid`, `sdhci` e `intel`) en 69ee02e (con las cuatro
ramas del Termómetro y su seguridad), y otra vez `cortes`, `paquetes`, `wifi`,
`red`, `tls` y `cd` con lo de las descargas (fd86e0e): **4042 bien, 0 mal**:
`16` 139/0, `06` 171/0, `07` 102/0, `castel32` 67/0, `castel64` 72/0,
`caliente` 79/0, `paquetes` 108/0, `red` 78/0, `acpi` 78/0, `tls` 72/0, `cd`
77/0, `pantalla` 98/0, `dispositivos` 85/0, `ssh` 70/0, `lectores` 79/0,
`win32` 90/0, `rueda` 71/0, `menu` 95/0, `programas` 92/0, `protege` 76/0,
`wifi` 96/0, `accesorios` 81/0, `sonido` 109/0, `zip` 118/0, `mirador` 75/0,
`usuarios` 94/0, `panel` 108/0, `bloc` 119/0, `reproductor` 111/0,
`win32juegos` 118/0, `juegos` 98/0, `oficina` 101/0, `correo` 193/0, `agenda`
91/0, `cortes` 88/0, `iconos` 95/0, `compat` 58/0, `touchpad` 113/0,
`punteros` 136/0, `i2chid` 96/0, `sdhci` 82/0, `intel` 63/0. En el VPS, una a
una (antes de las 16:30): `uefi` 88/0, `intel` 64/0 (con `IWL_FW`, el
firmware de verdad de la 7265), `pluma` 79/0, `cuentas` 85/0, `pintura` 74/0,
`pdf` 80/0, `navegador` 98/0. `termo` (con KVM, en el VPS): con las cuatro
ramas, 139/5 (cinco pruebas que miraban «el .LOG» de \TERMO, donde ahora
también están DISCOS.LOG...: arregladas en la prueba; la vez siguiente, esas
pasan). `escudo`: con la máquina cargada, la semilla (más grande con el
Termómetro) tardaba en compilarse más que lo que esperaba el que llama por
SSH desde fuera; con 240 s, en el PC, 86/1 (lo que falta es la zlib del PC
para compilar el motor en Linux, que el VPS sí tiene). Antes de juntar las
ramas del Termómetro, en el VPS: `escudo` 103/0 y `termo` 121/0. Lo que han
dejado al juntar: la parte 06 (ARRANQUE.TXT en la 437, el traspaso del
EHCI), la 52 y la 53 (el singular, el SCR del QEMU 10), la del Panel y la del
Wi-Fi (márgenes de tiempo con el PC cargado). La parte 32 (la octava) no se
ha pasado: ya fallaba en la 0.8.8 y la 0.8.9 (el explorador).


**La 0.8.9** (23/11, rama `pentium-089`: las ramas `pentium-uefi` —dentro de
`termometro`—, `termometro`, `compat`, `touchpad` y `punteros`, y luego en la
misma rama el reposo con MWAIT y el estado P; la `termometro` de después —el
USB de los Intel nuevos— queda para la 0.8.10). Lo que se tocó al juntar:

- **Una sola versión**: `VERSION_089` en `hpq.py` (la base; `VERSION_TOUCHPAD`
  y `VERSION_PUNTEROS` son la misma) y `Usuario.VERSIÓN_TEXTO` («0.8.9»).
- **Arrancar por UEFI** («Arrancar por UEFI», en la sección del arranque): la
  memoria USB y el CD, de 64 y de 32 bits (`BOOTIA32.EFI`), la pantalla del
  GOP (también por encima de 4 GB, con PSE-36), el tic del HPET o del APIC
  local sin 8254, el SMBIOS de la tabla de EFI y el USB de velocidad plena
  detrás de concentradores; parte 48 (`uefi`).
- **El Termómetro** (sección 14 quatervicies; `TERMO.BIN`, paquete nuevo
  `termo` 1.0, tipo herramientas; las llamadas 220 a 225 en la base), con los
  demás procesadores en la carga (INIT-SIPI): **el trampolín de los AP va en
  octetos** (ni `ensambla.py` ni ENSAMB32 ni ENSAMB64 saben `bits 16`, el
  salto lejano ni el x87; con él escrito en ensamblador, las partes 16,
  castel32 y castel64 decían que la semilla no salía igual que con NASM);
  parte 46 (`termo`).
- **El reposo con MWAIT** y **el estado P al arrancar** (en la sección del
  Termómetro, «(MWAIT)» y «(PSTATE)»): `ocioso=hlt`/`ocioso=mwait` y
  `sinpstate` en la línea del núcleo; las líneas «reposo:» y «procesador:» en
  el registro.
- **El Asistente de compatibilidad** (sección 14 quinvicies; `COMPAT.BIN`,
  paquete nuevo `compat` 1.0, tipo herramientas): «Comprobar compatibilidad» en
  Mi equipo (equipo **0.9.5**) y los ganchos al instalar o actualizar win32
  (paquetes **1.6**); parte 49 (`compat`).
- **El touchpad** (sección 14 sexvicies; `touchpad.cas`, `RATON.BIN` en la
  base) y **los punteros del ratón** (sección 14 septemvicies; la llamada 177,
  `PUNTERO.INI`): Panel de control › Ratón con Puntero y Touchpad; partes 50
  (`touchpad`) y 51 (`punteros`). Los programas que piden su puntero: bloc
  1.0.1, correo 1.0.3, pluma 2.0.2, pintura 2.0.1 (pide esta base) y navega
  0.2.3.
- **SSH 0.8.9**: el terminal nuevo (`ssh/vt.c`, xterm-256color, el tamaño con
  window-change) en su ventana, el mismo del Termómetro.
- **El montador** (`montador.cas`): `PARRAFOS_SIM` de 0x2000 a 0x3000 (192 K
  para las etiquetas con nombre): con la 0.8.9 la semilla pasaba de 128 K y
  ENSAMB32 y ENSAMB64 decían «demasiadas etiquetas» (partes castel32 y
  castel64).
- **Dos carreras al cargar un programa**, que salían con el equipo cargado:
  ARGON2.BIN espera (la llamada 209, hasta 100 tics) a que el núcleo apunte
  su número, o la contraseña buena «no valía» (parte `usuarios`); y la TEB
  del hilo principal de WIN32.BIN se pone al crear la tarea (dentro de
  `cargar_imagen`, sin interrupciones) y no al volver de `carga_de`: si el
  reloj le daba la vez antes, su primera llamada (la 183, 9, quitar las
  primeras 64 K) no valía sin TEB y el puntero nulo de un programa de
  Windows no fallaba (SEH, parte `win32juegos`, una vez sí y otra no).
- **Las pruebas que cambian**: la parte 07 acepta win32 1.x en la lista de
  PAQUETES (el sistema lleva la 1.3); la parte `acpi` acepta el indicador
  «> » delante de «escritorio: reiniciar».

Los paquetes: base y ssh **0.8.9**, paquetes 1.6, equipo 0.9.5, bloc 1.0.1,
correo 1.0.3, pluma 2.0.2, pintura 2.0.1, navega 0.2.3; nuevos compat 1.0 y
termo 1.0; lo demás, tal cual lo publicado (red, tls y wifi siguen en la
0.8.8; comprim y mirador 1.0.1 y win32 1.3, como se publicaron aparte;
tailscal 0.8.9 se publicó aparte, de `worktree-v0.1-nucleo`, que también
está fusionada aquí).

**Las pruebas de la 0.8.9** (23/11; en el PC de Albinyana con
`tools/pruebas_castel_pc.sh -j 5`, 39 partes, **3790 bien, 0 mal**): `16`
139/0, `06` 168/0, `07` 102/0, `castel32` 67/0, `castel64` 72/0, `caliente`
79/0, `paquetes` 108/0, `red` 72/0, `acpi` 78/0, `tls` 72/0, `cd` 77/0,
`pantalla` 98/0, `dispositivos` 85/0, `ssh` 70/0, `lectores` 79/0, `win32`
90/0, `rueda` 71/0, `menu` 95/0, `programas` 92/0, `protege` 76/0, `wifi`
96/0, `accesorios` 81/0, `sonido` 109/0, `zip` 118/0, `mirador` 75/0,
`usuarios` 94/0, `panel` 108/0, `bloc` 119/0, `reproductor` 111/0,
`win32juegos` 118/0 (y tres veces más sola, 118/0: antes del arreglo de la
TEB salía mal una vez sí y otra no), `juegos` 98/0, `oficina` 101/0,
`correo` 193/0, `agenda` 91/0, `cortes` 86/0, `iconos` 95/0, `compat` 58/0,
`touchpad` 113/0, `punteros` 136/0. En el VPS, una a una: `uefi` 88/0,
`pluma` 79/0, `cuentas` 85/0, `pintura` 74/0, `pdf` 80/0, `navegador` 98/0,
`escudo` 103/0, `termo` 104/0, y `ssh` 72/0 ya con Tailscale 0.8.9. En una
primera tanda del PC (que se cortó al reiniciarse WSL), `06` (la memoria
UHCI) y `sonido` (un tono) dieron 1 mal cada una con el PC cargado; solas en
el VPS, 168/0 y 109/0, y en la tanda buena, bien: es el tiempo, no el código.
`SOLO=32` (la octava; sin pasar desde la 0.8.4) no acaba en las 2 h de
`pruebas_castel_pc.sh`, ni con la 0.8.9 ni con la 0.8.8 (`pentium-088`, sola
en el PC: 483 bien y 15 mal hasta la parte del TLS). Se han puesto al día
cuatro cosas que habían cambiado: AZAR.SEM en la raíz (21 entradas, 18
archivos), el reloj de la bandeja (cualquier minuto de la sesión: probar.sh
compila antes la semilla), la selección del Bloc y LEEME.TXT abierto desde el
menú (la flecha nueva, la «I» del Bloc, tapaba lo que se mira). Con eso la
0.8.9 da en esa parte los mismos 12 mal que la 0.8.8 (el explorador: dos
clics en la unidad, la vista de detalles, copiar y pegar, F2, el recuadro, el
acceso en el tapiz, ATAJOS.INI y DOCK.INI) y la memoria USB con GRUB
(`usb.sh`, «41 programas»): vienen de antes, quedan para la 0.8.10.

**La 0.8.8** (22/11, rama `pentium-088`, corta: las ramas `agenda`, `cuentas32`,
`pintura32` y, al final, `red-cortes` e `iconos-escritorio`; `termometro` va
aparte). Lo que se tocó al juntar:

- **Una sola versión**: `VERSION_088` en `hpq.py` (la base) y
  `Usuario.VERSIÓN_TEXTO` («0.8.8»: el menú, «Acerca de» y VER).
- **La Agenda con usuarios** (sección 14 vicies): el vigilante (`AGENDA
  /VIGILAR`) lo lanza el escritorio al entrar cada usuario
  (`lanza_vigilante_agenda` en `lo_del_usuario`, como `CORREO /BANDEJA`): es
  suyo, usa su `\USUARIOS\<u>\AGENDA` (`Festivos.carpeta_agenda`, la llamada
  200, 4) y se acaba al cerrar su sesión; sin usuarios, al arrancar. El
  recuadro del reloj (`ayuda_agenda`) lee el `PROXIMA.TXT` de quien ha
  entrado (`Cuentas.carpeta_de(sesión)`); con usuarios, `busca_agenda` mira si
  está para que el reloj la abra. El paquete `agenda` pide la base 0.8.8.
- **Mi equipo** (`exoper.cas`, `de_paquetes`): .ICS y .VCF con la Agenda;
  .HOJ, .XLSX, .XLS, .ODS y .CSV con Cuentas 2 (también donde ASOCIA.TXT dice
  el `CUENTAS.HVP` de antes); .PCX con Pintura 2. El menú Inicio: con
  `\CUENTAS.BIN`, el Cuentas de Hispa-386 no sale en Oficina (como Pluma).
- **Pintura 2 sustituye a la 1.0 del sistema**: el paquete del sistema
  `pintura` 2.0 (`PINTURA.BIN` y `PINTURA.TXT` en `\HISPA`, `PINTURA.MNU`
  —tipo Multimedia, sin icono en el tapiz— y su icono en `\HISPA\MENU`); lo
  instala `sistema.sh` (solo en el sistema instalado, como la oficina) y ya no
  instala `PINTURA.HVP`; al actualizar desde la 0.8.7, PAQUETES quita el .HVP
  (no está en la 2.0). En el menú Inicio, la tabla fija de la oficina no
  enseña el .HVP de Pintura si existe `\PINTURA.BIN`, y Pintura 2 no entra de
  salida entre los más usados (desplazaba a Facturas: la parte 07). En Mi
  equipo, **una sola** «Editar con Pintura» (`uequipo.cas`): Pintura 2 si
  está (PNG, JPG, BMP, GIF, PCX, ICO, TGA) y, si no, la de la oficina (BMP y
  PCX); en «Abrir con...», el .HVP solo sin Pintura 2. equipo 0.9.4.
- **La biblioteca común** (`oficina/comun`): Cuentas añade sus iconos al enum
  de `ui.h` detrás de los de Pluma; Pintura dibuja los suyos aparte
  (`iconos_p.c`), así que no se pisan. Lo demás de las dos (memchr y
  strrchr; las TGA y `imagen_lee_max`; el fondo con la llamada 172) entra
  junto. **/Producer** de los PDF: era siempre «Pluma 2.0» (también los de
  Cuentas y Pintura); ahora `pdf_productor` (Pluma 2.0.1, Cuentas 2.0, Pintura
  2.0). Los tres se compilan con la biblioteca final: Pluma cambia de binario
  y sube a **2.0.1** (el ODT dice `PLUMA_VERSION`).
- **F11 y F12**: `so_pentium.c` da `SO_T_F11`/`SO_T_F12` con las teclas 0x157
  y 0x158 del núcleo (la 0.8.7); no había apaños que quitar.
- **Pintura: el asa de la esquina** (petición de Carlos): sección 14
  duovicies, «El asa de la esquina».
- **Los cortes de la red** (`red-cortes`, el HP Mini por Wi-Fi: la descarga
  colgada tras un corte, «Cancelar» que no cortaba, reiniciar que esperaba
  para siempre): su sección pasa a la **14 tervicies** (en su rama era la 14
  vicies, la de la Agenda); `VERSION_CORTES` y `VERSION_088` son la misma
  0.8.8; parte 37 (`cortes`). Se juntó sin más choques que `pruebas.sh` y
  `hpq.py` (escritorio.cas, usuario.cas y llamadas.cas, solos).
- **Los iconos del tapiz** (`iconos-escritorio`, sección «Los iconos del
  tapiz»): se juntó solo (escritorio.cas sin choques: `lo_del_usuario`
  queda con sus iconos, `CORREO /BANDEJA` y el vigilante de la Agenda); parte
  47 (`iconos`). Y lo que pidió Carlos: no hay Papelera en el tapiz porque
  **la Papelera está siempre en el dock, la última** (`dock.cas`,
  «(ICONOS)»: `papelera_al_final`; «Quitar del dock» sale apagado en ella y
  `quita` no la quita; arrastrarla no la mueve ni nadie pasa a su sitio; lo
  que se fija va delante; un DOCK.INI sin ella, o con ella en otro sitio, la
  recupera). Con el dock oculto, Mi equipo › Papelera y Ejecutar
  `\EQUIPO.BIN /PAPELERA`; la parte 47 lo comprueba.
- **Las secciones**: la Agenda es la 14 vicies, Cuentas 2 la 14 unvicies y
  Pintura 2 la 14 duovicies (en sus ramas, 14 terdecies y 14 quindecies, ya
  ocupadas). Las partes de las pruebas: 43 `agenda`, 44 `cuentas`, 45
  `pintura`. La de Pintura, «Editar con Pintura» en FIGURAS.PNG un sitio más
  allá (con `AZAR.SEM` en `C:\`).

Los paquetes: base, red, tls y wifi **0.8.8**, paquetes 1.5, equipo 0.9.4,
accesori 1.1 (el Reloj con los festivos de `festivos.cas`), pintura 2.0 (del
sistema), pluma 2.0.1; nuevos agenda 1.0 y cuentas 2.0; lo demás, tal cual
lo publicado (también correo 1.0.1, que se publicó aparte, y las firmas de
Escudo del día).

**Las pruebas de la 0.8.8** (22/11; en el PC de Albinyana con
`tools/pruebas_castel_pc.sh -j 4`, y en el VPS lo que necesita qpdf,
pdftotext, zlib o `convert`). Con todo junto (agenda, cuentas32, pintura32,
red-cortes, iconos-escritorio y la Papelera fija): `iconos` 95/0, `06`
168/0, `07` 102/0, `16` 139/0, `cd` 77/0, `paquetes` 108/0, `menu` 95/0,
`programas` 92/0, `pantalla` 98/0, `rueda` 71/0, `usuarios` 94/0, `agenda`
91/0, `cortes` 86/0, `acpi` 78/0 (una vez, en la batería cargada, «Reiniciar» no llegó a tiempo; sola, bien); tras red-cortes, `red` 72/0, `tls` 72/0,
`wifi` 96/0; de antes de juntar red-cortes (no los toca), `protege` 76/0,
`caliente` 79/0, `win32` 90/0, `win32juegos` 100/0, `sonido` 109/0,
`accesorios` 81/0, `mirador` 75/0, `zip` 118/0, `castel64` 72/0,
`castel32` 67/0, `oficina` 101/0, `bloc` 119/0, `correo` 185/0,
`dispositivos` 85/0, `ssh` 70/0, `lectores` 79/0, `juegos` 98/0,
`reproductor` 111/0; en el VPS, `pintura` 74/0, `cuentas` 85/0, `pluma`
79/0, `pdf` 80/0, `escudo` 103/0 y `navegador` 98/0; `panel` 107/1 (en el PC y en el VPS: el tema Grafito, «Verde (elegido)» que no sale en pn6 tras el clic; **falla igual con el código de la 0.8.7** —8afbfc2, pasado hoy en el VPS—: no es de esta versión; queda mirarlo aparte). Fallos que
se vieron y se arreglaron: las partes 06 y 07 (Pintura 2 entre los más
usados del menú Inicio desplazaba a Facturas), la 41 (/Producer «Pluma
2.0») y la 45 («Editar con Pintura» un sitio más allá por `AZAR.SEM`).

**La 0.8.8, por Internet** (22/11, en QEMU `pc` con el disco en IDE, como el
VirtualBox de Carlos): un disco instalado con el CD publicado de la 0.8.7, el
usuario Carlos **con contraseña**, y Correo, Pluma 2 y los juegos de lo
publicado; el catálogo de la 0.8.8 (firmado, `serie=` mayor que la publicada:
la 1.4 lo acepta) por HTTP: la pantalla de entrada, «Hay 11
actualizaciones» > Verlas > «Actualizar todo» (base, red, tls, wifi,
paquetes, equipo, accesori, pintura, pluma, correo 1.0.1 y escudo) >
«Reiniciar ahora» > la contraseña > «El núcleo nuevo ha arrancado bien»; VER,
«Hispa-Pentium 0.8.8»; `PAQUETES INSTALA agenda cuentas` (la 1.5) y
`PAQUETES COMPRUEBA`, «los 23 paquetes... como se instalaron»; el
`PINTURA.HVP` de la 1.0, quitado. Logo+L y otra vez dentro: el vigilante de
la Agenda, suyo, avisa de una cita de su `\USUARIOS\CARLOS\AGENDA` («AVISO
Reunion de la junta», 15 minutos antes) y el reloj de la bandeja dice
«Próxima cita: hoy...»; en Mi equipo, dos clics en un .HOJ abren Cuentas 2
(con su gráfico) y «Editar con Pintura» en un .PNG abre Pintura 2.

**La 0.8.7** (22/11, rama `pentium-087`: las ramas `usuarios`, `panel-control`,
`bloc-avanzado`, `reproductor`, `win32-juegos`, `pentium-oficina` y `correo`,
y la principal con `pentium-juegos` y `pluma32`; la `agenda` queda para la
0.8.8). Lo que se tocó al juntar:

- **Una sola versión**: `VERSION_087` en `hpq.py` (base, red, tls, ssh,
  tailscal y wifi 0.8.7); `Usuario.VERSIÓN_TEXTO` («0.8.7») la dicen el menú
  Inicio, Configuración, «Acerca de» y ahora también **la orden VER**
  («Hispa-Pentium 0.8.7: ...»): el dato `DATO_ARREGLO` (17) da el tercer
  número, sacado de `VERSIÓN_TEXTO` (un núcleo de antes da un error y VER
  dice «0.8» como siempre).
- **Soltar desde Mi equipo**: el Bloc (llamada 173) y el Reproductor (136)
  traían cada uno su llamada para el mismo `EV_SOLTADO` = 14. Se queda **una**:
  la **173** (`lo_soltado`, en `usuario.cas`; la ruta se da una vez y luego se
  olvida), con `suelta_en` de `ventanas.cas` (el punto, visto desde dentro).
  `so_pentium.c` del Reproductor pide la 173; **la 136 queda libre**.
- **El CD de música**: el Reproductor (llamada 134: `leer_toc` y `leer_sonido`
  de `cdrom.cas`, con la `Toc_cd`) y WIN32 (la 186, con su `toc()` y otro
  `leer_sonido` en `cdrom.cas`, que chocaban de nombre). Se queda **la 134**,
  que ahora acepta la letra 0 («el primer lector que haya»); `HispaCDAudio`
  (`win32/dx.c`) la pide y le pasa a WINMM.DLL la tabla como la da READ TOC
  (no cambia `winmm.c`). **La 186 queda libre.**
- **Los hilos (JUEGOS) y los usuarios**: un hilo de un programa de Windows
  hereda del proceso `uid`, `uid_hijo` y `remota` (si no, un hilo era «del
  sistema» y cerrar la sesión no lo acababa).
- **Los sellos** (`permisos.cas`): 20 REPRODUC, 21 PANEL, 22 HORA, 23 ARGON2,
  24 USUARIOS (en la rama `usuarios` eran 20 y 21; sus bits `B_ARGON2` y
  `B_USUARIOS`, 0x800000 y 0x1000000).
- **El Panel de control** gana el icono **Usuarios** (dos personas; abre
  USUARIOS.BIN), antes de «Acerca de»: 12 iconos; el botón «Usuarios...» de la
  Configuración de antes ya no está. El texto de abajo, sin taparse con «Cerrar».
- **Los iconos del tapiz al entrar un usuario**: `lo_del_usuario` los quitaba
  de la pantalla pero no de la lista, y salían dos veces (visto al actualizar
  desde la 0.8.6). Arreglado; y lee otra vez los accesos de los paquetes
  (lo instalado en la sesión de antes sale ya en el tapiz).
- **La llamada 181** (las teclas): escribía siempre 64 octetos (un búfer de 32
  en la pila se pisaba; lo encontró Pluma). Ahora ECX dice lo que cabe: 32, un
  mapa; 64 o más, los dos; 0, los 64 de antes (WIN32 1.1, juegos 1.0 y Pluma
  2.0 dan 0 con un búfer de 64: siguen valiendo). WIN32 1.2 da 64.
- **F11 y F12** llegan como teclas propias (`TECLA_F11` = 0x157, `TECLA_F12` =
  0x158; antes, nada). Ctrl+I, Ctrl+J y Ctrl+H siguen llegando como 9, 10 y 8,
  pero con `CON_CONTROL` en «c» de `EV_TECLA` (lo del Bloc), y Pluma lo mira
  en el mapa de la 181: se distinguen de Tab, Intro y Retroceso.
- **Pluma 2 y la oficina 1.1** (`exoper.cas`, `inicio.cas`): con el paquete
  `pluma` instalado, el Pluma del menú Oficina y los .PLU/.ODT/.DOCX/.RTF de
  Mi equipo abren Pluma 2, no el .HVP; con la oficina 1.1, Datos, Lector,
  Publicaciones, Presentaciones y Pintura (paquete del sistema).
- **Correo** (sección 14 undevicies): su sello es el 25 (`B_CORREO` 0x2000000;
  `CORREO\` secreto); los .EML se abren con él; adjunta también lo que se
  suelta desde Mi equipo en la ventana de redactar (`UE_SOLTADO` y
  `ui_soltado()`, la llamada 173: la misma de todos); y `CORREO /BANDEJA`, con
  usuarios, lo lanza el escritorio al entrar cada uno (`lanza_bandeja_correo`
  en `lo_del_usuario`: es suyo, guarda en `\USUARIOS\<u>\CORREO` y se acaba
  al cerrar su sesión); sin usuarios, al arrancar, como en su rama. El
  paquete pide base y tls 0.8.7 (STARTTLS va en TLS.BIN).
- **La tabla de los programas con sello** (`permisos.cas`): eran 24 como
  mucho; con CORREO.BIN son 25 y el último se quedaba sin el suyo (Correo no
  podía usar `\CORREO`). Ahora 32 (hay hasta 31 sellos).
- **Las pruebas que cambian por lo que hay ahora en la raíz**: con USUARIOS,
  ARGON2, PANEL y HORARED la entrada «como la 0.5» trae 43 archivos y en la
  lista de X: los archivos cambian de sitio (parte 06); en `C:\` sale también
  `AZAR.SEM` (la semilla del azar) y LINUX.ZIP baja una fila (parte 31). La
  del Panel espera 5 s tras cambiar el tema antes del clic en «Verde».
- **El Navegador**: la MSVCRT de WIN32 1.2 trae `asin`, `acos`, `frexp` y
  `strcoll`, que `w32/surf/apoyo.c` también definía: en Pentium, solo las de
  la MSVCRT (`#ifndef HISPA_PENTIUM`). Se publica el navega 0.2.2 de siempre.
- **Las partes de las pruebas**: 33 `win32juegos` (era `juegos` en su rama),
  34 `panel`, 35 `bloc`, 36 `reproductor`, 38 `usuarios`, 39 `juegos` (el
  paquete), 40 `oficina`, 41 `pluma`, 42 `correo`; libre la 37 (y la 43, para
  la `agenda`). La
  prueba del Panel acepta el reloj de 3 a 5 minutos adelantado (con el PC
  cargado QEMU tarda en arrancar).
- **La serie del catálogo**: desde esta versión todo catálogo firmado lleva
  `serie=` (los segundos desde 1970, o la de antes más uno). PAQUETES 1.3 (la
  0.8.6) no conoce la línea y la salta; la 1.4 apunta la más alta vista y no
  usa un catálogo de Internet con una menor (ni sin serie). El cron de Escudo
  (`escudo_firmas.py --publica`, que llama a `hpq.py catalogo --clave`) la pone
  sola **si usa el `hpq.py` de esta versión**: hay que fusionar en la
  principal antes de publicar.

Los paquetes: base, red, tls, ssh, tailscal y wifi **0.8.7**; paquetes 1.4;
bloc 1.0 (pide base 0.8.7); equipo 0.9.3; win32 1.2; hvprun 0.10; oficina
1.1; nuevos reproduc 1.0 (pide base 0.8.7), correo 1.0 (pide base y tls
0.8.7) y pintura 1.0 (del sistema); de lo
publicado, tal cual: accesori, consola, ejemplos, escudo, sonido, comprim,
mirador, pdf, navega 0.2.2, clicgest, juegos 1.0, pluma 2.0 y las firmas de
Escudo.

**Las pruebas de la 0.8.7** (22/11; el PC de Albinyana se apagó a media
batería, y lo que faltaba se pasó en el VPS, sin `make -j`, y luego otra vez
en el PC): en el VPS, `06` 168/0, `16` 139/0, `07` 102/0, `cd` 77/0,
`paquetes` 108/0, `menu` 95/0, `protege` 76/0, `programas` 92/0, `pantalla`
98/0, `correo` 185/0, `tls` 72/0, `red` 72/0, `caliente` 79/0, `acpi` 78/0,
`win32` 90/0, `win32juegos` 100/0, `sonido` 109/0, `accesorios` 81/0, `wifi`
96/0, `mirador` 75/0, `zip` 118/0, `pdf` 80/0, `castel64` 72/0, `castel32`
67/0, `oficina` 101/0, `bloc` 119/0, `panel` 108/0, `escudo` 103/0,
`navegador` 98/0 y `pluma` 79/0 (el PC no tiene qpdf ni pdftotext); en el PC,
`dispositivos` 85/0, `ssh` 70/0, `lectores` 79/0, `rueda` 71/0, `juegos`
98/0, `reproductor` 111/0, `usuarios` 93/0 y `panel` 108/0.

**La 0.8.7, por Internet** (22/11, en QEMU `pc` con el disco en IDE, como el
VirtualBox de Carlos): un disco instalado con el CD publicado de la 0.8.6 y,
con PAQUETES (1.3), navega, clicgest, escudo, escbase, escmes y escdia de lo
publicado; el catálogo de la 0.8.7 (firmado, con `serie=`: la 1.3 salta la
línea) por HTTP: «Hay 13 actualizaciones» > «Actualizar todo» (base, bloc,
equipo, hvprun, oficina, paquetes, red, ssh, tailscal, tls, wifi, win32 y la
nueva del sistema, pintura) > «Reiniciar ahora» > «El núcleo nuevo ha
arrancado bien»; entra solo el usuario de antes («el usuario de HISPA.INI
(Carlos), administrador, sin contraseña»), con los iconos una vez; la hora,
de un NTP de mentira (el reloj iba 5 minutos adelantado: «puesta en hora: -298
s»); VER, «Hispa-Pentium 0.8.7»; `PAQUETES INSTALA reproduc juegos pluma
correo`; el Panel con el icono Usuarios; el Bloc 1.0; el Reproductor con un
MP3 (en su ventana y en la Consola); `WIN32 COMPRUEBA C:\HISPA32`: los 8,
«no falta nada»; Naves suena (grabado con `-audiodev wav`); `USUARIOS /CLAVE
Carlos`, Logo+L, la pantalla de entrada y otra vez dentro con la contraseña:
los récords de Campo de minas en `C:\USUARIOS\CARLOS\AJUSTES\JUEGOS` y Correo
(su bandeja, lanzada al entrar) en `\USUARIOS\CARLOS\CORREO`. Y la serie: con
la 1.4 ya puesta, el catálogo firmado otra vez como lo hace el cron de Escudo
(`hpq.py catalogo --clave`: la serie, los segundos de ahora) se usa, y uno
firmado con la serie 100 no («más viejo... no se usa»).

**La 0.8.6** (22/11, rama `pentium-086`: las ramas `escudo-rapido`,
`pentium-pdf` y `pentium-zipvisor` juntas). Lo que se tocó al juntar y lo nuevo:

- **La lentitud de la 0.8.5** (`escudo-rapido`, sección 14 septies, «La
  0.8.6: lo que iba lento»): `fat.cas` de una vez por tramos seguidos, la
  memoria USB de 16 K en 16 K, PAQUETES 1.3 con avance, «Cancelar» y sin leer
  dos veces, Escudo 0.2.1 que no deja la ventana parada.
- **Hispa-PDF** (sección 14 undecies) y **Comprimidos y el Mirador** (sección
  14 duodecies), paquetes opcionales `pdf` (oficina), `comprim`
  (herramientas) y `mirador` (multimedia; pide base 0.8.6 por la llamada 172):
  sus tipos, en `TIPO_POR_NOMBRE` de `hpq.py` y de `upaquete.cas`. Mi equipo
  (`exoper.cas`, `de_paquetes`) abre los `.PDF` con Hispa-PDF, los `.ZIP` con
  Comprimidos y las imágenes (`.JPG`, `.PNG`, `.BMP`, `.GIF`, `.ICO`...) con el
  Mirador **si están instalados** (si no, lo de siempre: el Mirador de la
  oficina); el `.PDF` ya no va en lo de fábrica (sin Hispa-PDF abría un
  programa que no está). `FONDO.HPM` (el tapiz con imagen) en la zona
  protegida: solo lo escribe el núcleo, con la llamada 172 (que no choca: la
  170 y la 171 son del explorador, de la 180 a la 189 del WIN32 y de la 190 a
  la 199 del sonido). Las partes de pruebas
  del PDF, el ZIP y el Mirador son la 30, la 31 y la 32.
- **La versión de verdad**: el menú Inicio, Configuración y «Acerca de» dicen
  `Usuario.VERSIÓN_TEXTO` («0.8.6»), que la primera parte de las pruebas
  compara con la del paquete `base` de `hpq.py` (y las capturas la buscan así).
- **Los paquetes nuevos del sistema** (arriba, «El catálogo»): `sistema=` en
  el catálogo, `QUITADOS.TXT` y la ventana y la bandeja que los cuentan.
- **BAJADAS**: los PAQUETES de antes dejaban ahí todo lo traído (con las
  firmas de Escudo, unos 50 MB, que «Revisar todo el equipo» revisaba: 40 s).
  La 1.3 borra los `.HPQ` que quedan al instalar, actualizar o reparar, y la
  bandeja, al arrancar, con `PAQUETES ESTADO /LIMPIA`.
- **Escudo con un DIA.ESC vacío** (un día sin firmas nuevas; el de hoy):
  la 0.2.1 lo carga el primero y `crece()` daba el puntero nulo para cero
  disparadores: «no hay memoria para DIA.ESC: no se usa». Arreglado en el
  `CRECE` de `motor.c` (la parte 26 lo prueba).
- **WIFI.BIN igual octeto a octeto** cada vez: `__DATE__` con
  `SOURCE_DATE_EPOCH` en `wifi/hacer.sh` (cada día salía un octeto distinto).
- **Los 15 fallos del sonido** (5 por tarjeta, con `SOLO=sonido` y `SOLO=32`):
  eran de la prueba: el tono de 523 Hz de 9 s y la pausa de 4 s hacían que
  `P8.WAV` empezara justo al acabar aquel, según lo que se tardara en
  teclear; `oye.py` juntaba los dos en una ráfaga (con «un corte») y faltaba
  una, y todo lo de detrás salía corrido. Ahora 6 s y 6 s.

Los paquetes: base y red **0.8.6**, paquetes 1.3, equipo 0.9.2, escudo 0.2.1;
nuevos pdf 1.0, comprim 1.0 y mirador 1.0; los demás, iguales octeto a octeto
a lo publicado (accesori, bloc, consola, ejemplos, hvprun, oficina, sonido,
ssh, tailscal, tls, wifi, win32, navega, clicgest y las firmas de Escudo).

**Las pruebas de la 0.8.6** (22/11; en el PC de Albinyana con
`tools/pruebas_castel_pc.sh -j 5`, y en el VPS `cd`, `escudo` y `navegador`):
`paquetes` 108/0, `programas` 92/0, `sonido` 109/0 (antes 15 mal), `menu`
95/0, `pantalla` 98/0, `07` 102/0, `16` 139/0, `06` 168/0, `castel32` 67/0,
`castel64` 72/0, `caliente` 79/0, `red` 72/0, `acpi` 78/0, `tls` 72/0,
`dispositivos` 85/0, `ssh` 70/0, `lectores` 79/0, `win32` 90/0, `rueda`
71/0, `protege` 76/0, `wifi` 96/0, `accesorios` 81/0, `pdf` 77/0 (con el gcc del PC hizo falta declarar `frexp`), `zip`
118/0, `mirador` 75/0; en el VPS, `cd` 77/0, `escudo` 103/0 y `navegador`
83/0.

**La 0.8.6, por Internet** (22/11, en QEMU `pc` con el disco en IDE, como el
VirtualBox de Carlos): un disco instalado con el CD de la 0.8.5 y, con
PAQUETES, navega, clicgest, escudo y las firmas (escbase, escmes, escdia)
de lo publicado; el catálogo de la 0.8.6 por HTTP: «Hay 5 actualizaciones»
> «Actualizar todo» (26 s: base, equipo, escudo, paquetes, red) >
«Reiniciar ahora» > «El núcleo nuevo ha arrancado bien»; el menú Inicio dice
«versión 0.8.6»; Escudo carga las firmas del día (sin «no hay memoria») y
«Revisar todo el equipo», **139 archivos (7 MB) en 6 s** (con la 1.2 de
antes y lo que quedaba en BAJADAS, 150 archivos y 56 MB en 40 s);
`PAQUETES INSTALA pdf comprim mirador` (20 s); en Mi equipo, una foto se abre
con el Mirador («Usar como fondo de escritorio», con la zona protegida), un
.PDF con Hispa-PDF y un .ZIP con Comprimidos; el Navegador con Google,
ClicGest; `PAQUETES COMPRUEBA`: los 25 paquetes, bien. Lo que tarda instalar
escbase (21 MB, por HTTP; el VPS con otras dos pruebas a la vez):

| | 0.8.5 | 0.8.6 |
|---|---|---|
| sistema en el disco IDE | 60 s | 56 s |
| sistema en una memoria USB (EHCI) | 755 s (la bajada sola, 167 s a 126 K/s) | 97 s |

**Las pruebas de la 0.8.5** (21/11, en el PC de Albinyana con
`tools/pruebas_castel_pc.sh -j 5`, y en el VPS lo que el PC no tiene —zlib,
`convert`, el `xorriso` de `cd.sh`—): `sonido` 104/0, `accesorios` 76/0,
`protege` 71/0 (con la 67), `paquetes` 97/0, `16` 134/0, `07` 97/0, `menu`
90/0 (con 1280 x 724), `pantalla` 93/0, `programas` 87/0, `wifi` 91/0,
`win32` 85/0, `ssh` 65/0, `rueda` 66/0, `lectores` 74/0, `dispositivos`
80/0, `06` 117/0, `castel32` 62/0, `caliente` 74/0, `red` 67/0, `acpi`
73/0, `tls` 67/0; en el VPS, `cd` 72/0, `escudo` 93/0 y `navegador` 78/0.
Hispa-486: HispaGL en el PC contra Mesa (13 escenas) y en QEMU (GLPRUEBA,
ENGRANA, la sala), DirectX 24/24, GDI 12/12, ventanas Win32, Hispa-Nes,
Hispa-System, Hispa-Snes (también en HVPRUN de Pentium) e Hispa-Drive (14),
sin fallos. Sin CMOV ni FCOMI en ningún `.o` de Pentium ni en las DLL.

**Las pruebas de la 0.8.4** (21/11, en el PC de Albinyana con
`tools/pruebas_castel_pc.sh`, cada parte en su copia; y en el VPS): `SOLO=32`
621 bien; `castel32` 62/0 (CASTEL32 igual que ccastel.py y el punto fijo);
`acpi`, `dispositivos`, `lectores`, `win32`, `caliente`, `paquetes`, `red`,
`tls` y `ssh`, sin fallos; `pantalla` y `cd`, sin fallos en el VPS (en el PC,
con QEMU 10 y el `tail` de uutils, la memoria USB sin EDID y `cd.sh` salen
mal por el entorno). Lo que se ha arreglado al juntar: `ensambla.py` y
ENSAMBLA/ENSAMB32 aceptan hasta 1000 pasadas (el núcleo de la 0.8.4 pide unas
300 para asentar los saltos); el explorador ordena las unidades por la letra
(el lector de CD que QEMU pone de serie ya no sale delante de C:); el menú
Inicio del sistema instalado trae Naves (36 puntos más alto); «sin ACPI» con
`-machine acpi=off` (QEMU 10 ya no tiene `-no-acpi`); WINMM.DLL de Pentium y
las DLL de Hispa-486 sin CMOV ni FCOMI (`-march=i586` / `i486`).

**La 0.8.4, por Internet** (21/11, rama `pentium-084`: las ramas `pentium-cd`,
`pentium-tailscale`, `pentium-explorador`, `pentium-win32`, `pestanas-raton`,
`navega-fijo` y `pentium-edid` juntas): el catálogo firmado con base, red y ejemplos 0.8.4,
equipo 0.9 (el explorador, `MINIAT.BIN` y `DISPOSIT.BIN`; pide base >= 0.8.4),
ssh, tailscal 0.8.4 y win32 1.0 (nuevos), navega 0.2 y clicgest 0.2.3 tal como
están publicados, paquetes 1.1 y tls 0.8.4 (la revisión de seguridad), y los
demás iguales octeto a octeto a lo publicado (bloc, consola, hvprun, oficina). Probado en QEMU (`q35`) desde un
sistema instalado con el CD de la 0.8.3 y lo publicado de la 0.8.3 (navega
0.1, clicgest 0.2.1), con el catálogo por HTTP: la firma, buena; `PAQUETES
ACTUALIZA` pone base, ejemplos, equipo, red, paquetes, tls, navega y clicgest; `PAQUETES
INSTALA ssh tailscal win32`; `PAQUETES COMPRUEBA`: los 15 paquetes cuadran. Y
tras reiniciar: «El núcleo nuevo ha arrancado bien», el dock, Naves en el menú
Inicio, el explorador con el CD del lector (IDE en el `q35`, `ide-cd`), una
`.ISO` del CD montada con dos clics (E:) y Configuración > «Red y Tailscale...»:

| | | |
|---|---|---|
| ![El menú Inicio, con Naves](pentium/actualizado-084-menu.png) | ![Una .ISO del CD, montada](pentium/actualizado-084-iso.png) | ![Red y Tailscale](pentium/actualizado-084-tailscale.png) |

**La 0.8.3 entera, por Internet** (21/11): el catálogo firmado con base y
equipo 0.8.3 (el núcleo del Navegador y el Administrador de dispositivos),
navega 0.1, clicgest 0.2.1 y los demás como estaban (iguales octeto a octeto a
los publicados). Probado en QEMU desde un sistema con lo publicado de la 0.8.2
(base 0.8.2, equipo 0.8, clicgest 0.2.1...), sirviendo el catálogo por HTTP
(`PAQUETES ... /DESDE=http://10.0.2.2:...`): la firma, buena; `PAQUETES
ACTUALIZA` pone base y equipo 0.8.3 («Reinicie para usar el núcleo nuevo»),
`PAQUETES INSTALA navega` lo baja (2,4 MB) y lo pone; los 49 archivos de
`\HISPA` cuadran con sus registros; y con el núcleo nuevo, el menú Inicio
trae ClicGest y el Navegador, el Navegador abre Google y DISPOSIT, el
Administrador de dispositivos:

![Tras actualizar a la 0.8.3: el Navegador y el Administrador de dispositivos](pentium/navegador/08_actualizado_083.png)

### Cómo está hecho

```
castel/nucleo32/navega/
  frontal.c     la ventana (llamadas 32-36, 39, 40 y 80): pestañas (una ventana
                de NetSurf cada una), barra, dirección, desplazamiento, estado,
                ratón y rueda, teclado (de la página 437 a Unicode), portapapeles,
                menús emergentes, los cuadros de alert/confirm; y el bucle de los
                sucesos con el planificador de NetSurf
  descarga.c    las descargas (gui_download_table), con su nombre 8+3
  sistema.c     lo de Windows que piden los fuentes de Hispa-486, con las
                llamadas de Hispa-Pentium (abajo)
  entrada.asm   la cabecera HPU3 y la entrada (fninit); pentium.ld: 0x40000000
  navega.mk     cómo se compila (make -f, sin -j); hacer.sh: la carpeta entera
  paquete.sh    el paquete; servidor_pruebas.py: el sitio de las pruebas
  prueba_x87.c  X87.BIN (abajo)
w32/surf/       el Navegador completo de Hispa-486, sin su surf.c
w32/navega/http.c, w32/msvcrt.c, w32/js/ (QuickJS), terceros/netsurf, stb, brotli, dejavu
```

**Un programa del anillo 3 en C, como `TLS.BIN`**, pero de 2 MB: NetSurf
(-Os), QuickJS (-O2) y la biblioteca de C, con `gcc -m32 -march=i586
-ffreestanding` y enlazado con `ld --gc-sections` para `0x40000000`.

**Los fuentes de Hispa-486, sin tocar: `sistema.c`.** NAVEGA2.EXE era un
programa Win32 para HW32 y llamaba a KERNEL32, WSOCK32, HSPTLS y USER32. En
vez de reescribir su red, sus archivos y su memoria, `sistema.c` da **esas
mismas funciones** (con su nombre y su `stdcall`) hechas con las llamadas de
Hispa-Pentium, y todo lo demás compila igual:

| Lo de Windows | Con qué se hace aquí |
|---|---|
| `CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`, `FindFirstFileA`... | los archivos del núcleo (llamadas 7-9, 12, 13, 18-26, 28); 16 abiertos a la vez en todo el sistema |
| `VirtualAlloc`, `VirtualFree` | la llamada 17 (el final del programa); las zonas sueltas se apuntan y se vuelven a dar, la de arriba se devuelve |
| `HeapAlloc` (el `malloc` de MSVCRT) | el `malloc` de `w32/surf/memoria.c`: uno solo para todo el programa |
| `GetSystemTimeAsFileTime`, `GetTickCount`, `Sleep` | el reloj del PC (dato 10) y los tics (como HW32: sin huso) |
| `socket`, `connect`, `send`, `recv`, `select`, `gethostbyname` | las conexiones TCP de `RED.BIN` (llamada 90) |
| `TlsAbrir`, `TlsConectar`, `TlsLeer`... (HSPTLS) | las cifradas de `TLS.BIN` (llamada 99), que resuelve, conecta y hace el apretón de manos él: `http.c` dice antes si la que viene es https (un gancho `[PENTIUM]`) |
| `MessageBoxA` | el cuadro de `frontal.c` |

**La biblioteca de C** es `w32/msvcrt.c` (la MSVCRT.DLL de Hispa-486) con
su `malloc` con otro nombre (el de todos es el de `memoria.c`); **QuickJS**
(`w32/js`, la HSPJS.DLL) va dentro como iba en la DLL: se enlaza aparte y solo
se ve desde fuera lo que exportaba (`objcopy --keep-global-symbols`), así su
`malloc`, su `fprintf` y sus divisiones de 64 bits no chocan con los demás.

**El dibujo.** NetSurf pinta la página en un búfer de 32 bits (libnsfb) y lo
de la ventana (las pestañas, la barra, la dirección, el estado) se pinta en
otros tres, con **las mismas letras DejaVu** de la página (`letra.c`, de
cualquier tamaño, suavizadas) y rayas suavizadas para los iconos; todo se da
al núcleo con `OP_MAPA` (llamada 34), **solo lo que ha cambiado**. La rueda y
las flechas **mueven lo ya pintado** en el búfer y se pinta solo la franja que
entra.

**La red.** Las conexiones TCP las hace `RED.BIN` y las cifradas `TLS.BIN`
(con la cadena comprobada, la sesión reanudada y `TLS.CCH`: sección 14). Una
petición cada vez, por la conexión que se guarda abierta (la de NAVEGA2). El
apretón de manos se hace de una vez (unos 3 s la primera vez en un Pentium
133; luego, la sesión reanudada, nada): mientras, la ventana espera. El
User-Agent es **`HispaSurf/0.2 (NetSurf 3.11; Hispa-Pentium)`**: sin
«HispaNavegador», «(Hispa-486» ni «Hispa32», así ClicGest da su web normal
(no la ligera).

### El núcleo 0.8.3 (lo que necesita el Navegador)

Tres cambios, marcados «(NAVEGADOR)»:

- **La rueda del ratón** (`raton.cas`, `usbhid.cas`, `ventanas.cas`): el
  ratón PS/2 se pone en **IntelliMouse** (las frecuencias 200, 100 y 80; si
  luego dice que es el 3, manda cuatro octetos: el cuarto, la rueda) y el
  USB con protocolo de arranque da la suya en el cuarto octeto. El escritorio
  manda a la ventana que hay debajo de la flecha el suceso nuevo
  **`EV_RUEDA` (13)**: `a`, `b`, dónde; `c`, los pasos con signo en el octeto
  bajo (arriba, positivos) y `CON_MAYÚS`/`CON_CONTROL`. Al arrancar dice
  «escritorio: el ratón PS/2 tiene rueda». (En `llamadas.cas`, `EV_RUEDA`,
  para los programas de Castel.) Ojo en las pruebas: con cuatro octetos por
  paquete, en la cola PS/2 de QEMU (16 octetos) caben 4 paquetes por suceso
  (508 puntos, antes 635); lo que sobra de un `mouse_move` más grande llega
  con el suceso siguiente (el clic). `probar.sh` ya mueve de 50 en 50; los
  saltos a mano de `pruebas.sh`, en dos.
- **El x87 de cada programa** (`tareas.cas`): hasta ahora el núcleo no
  guardaba la coma flotante al cambiar de tarea, y dos programas que la
  usaran a la vez (el Navegador, QuickJS, lo de HVPRUN) se la pisaban. Ahora
  cada ficha lleva su x87 (108 octetos, `fnsave`/`frstor`) y se reparte **al
  usarlo**: al cambiar de tarea se enciende `CR0.TS` y, si la nueva usa coma
  flotante, la excepción 7 (`sin_x87`) guarda la de la otra y pone la suya (o
  una a estrenar). Lo que no la usa (casi todo, y el núcleo) no paga nada.
  Las instrucciones van como `db` (`clts`, `fninit`, `fnsave`, `frstor`), para
  que el núcleo se siga compilando igual con CASTEL32 y ENSAMB32 (sección 14
  bis). **`X87.BIN`** (`navega/prueba_x87.c`) lo prueba: se lanza a sí mismo
  dos veces y los tres dejan números distintos en la pila del x87 mientras
  duermen; con el núcleo de antes dice «MAL», con este «bien». (Desde la
  0.8.12, con FXSAVE y el SSE, y guardando siempre al salir de la tarea:
  «La carga fuerte», en la sección del Termómetro; y `XMM.BIN`.)
- **Programas de hasta 8 MB** (`MAX_PROGRAMA`, `usuario.cas`; antes 2 MB:
  NAVEGA.BIN mide 2.095.604 octetos).

`tools/hpq.py`: `base` y `equipo` (con el Administrador de dispositivos) pasan a la **0.8.3** (sobre la 0.8.2 de los controles; los demás siguen como estaban).

### Lo que se arregló por el camino (vale también para Hispa-486)

- **`vh` y `vw` estaban cambiados en libcss 0.9.2** (`100vh` daba el ancho de
  la ventana): la tarjeta de entrar de ClicGest (centrada en un `body` de
  `min-height: 100vh`) salía muy abajo, también en Hispa-486; ahora sale como
  en Chrome.
- **`opacity: 0`** no se pinta (ni lo de dentro): los botones de Google con su
  capa encima, lo que se enseña poco a poco (las `.reveal` de clicgest.es, que
  su JavaScript enseña). Lo de en medio (0,5) se sigue pintando entero.
- **`document.implementation.createHTMLDocument()`** (`w32/navega/dom.js`)
  daba el documento de la página: jQuery, al arrancar, prueba
  `body.innerHTML = "<form></form><form></form>"` en él y **se llevaba el
  cuerpo entero de la página** (Wikipedia salía en blanco con JavaScript).
  Ahora da uno aparte.
- Un campo que el JavaScript hace de texto (su `type`) después de hacer su
  caja tiene su textarea al maquetar (Wikipedia: un fallo de página).

### navega 0.2: position: fixed y sticky (21/11, por la tarde)

Carlos, con la 0.8.3 en VirtualBox: «cuando bajas el ratón para abajo, el
menú lateral se corta» (en ClicGest, dentro de la sesión). La barra lateral
de ClicGest es `position: fixed; top: 0; height: 100vh; overflow-y: auto`
(se ve desde 1025 puntos de ancho: por debajo, ClicGest da su diseño de
móvil). NetSurf 3.11 trataba `fixed` como `absolute`: se iba con la página y
debajo no quedaba nada. Arreglado (en el código común: vale también para
NAVEGA2.EXE de Hispa-486):

- **`position: fixed`**, respecto a la ventana: al pintar (`redraw.c`: la caja
  fija, donde iría sin desplazar) y al buscar dónde se ha dado con el ratón
  (`box_inspect.c`: los enlaces de la barra lateral se pulsan donde se ven).
- **`position: sticky`** (con `top`, cuando lo que se desplaza es la ventana):
  se pega al borde de arriba sin salirse de su caja de fuera, y se pinta
  encima de lo que tiene detrás (las cabeceras de tabla de Bootstrap).
- **`vh` y `vw`, sin redondear** (libcss redondeaba lo que vale una unidad:
  con 420 puntos de alto, 1vh eran 4 y 100vh, 400: la barra lateral se quedaba
  16 puntos corta).
- `frontal.c`: con cajas fijas, al desplazar se pinta la página entera (mover
  lo ya pintado se llevaba la barra lateral con la página).

| | |
|---|---|
| ![ClicGest, Socios, a 1360 x 768, desplazada 600 puntos: arriba la 0.1 (la barra lateral, cortada arriba), en medio la 0.2 y abajo Chrome](pentium/navegador/09_clicgest_fijo.png) | ![La página de las pruebas (cabecera y barra lateral fijas, sticky verde), desplazada 300: el Navegador y Chrome](pentium/navegador/10_fijo_prueba_chrome.png) |

Las pruebas: la parte 18 abre `/fijo.html` del sitio de prueba (una cabecera
fija, una barra lateral fija como la de ClicGest con un enlace abajo del todo,
un bloque sticky), la desplaza con la rueda, mira los colores y pulsa el
enlace de abajo de la barra; y `tests/run_surf_pintado_tests.sh`, en el
anfitrión, la pinta desplazada (`surfppm -y 300`, nuevo).

### Comparado con Chrome

A 1024 x 768 (la página, 970 x 588; Chrome a esa medida, `google-chrome
--headless`), en `pentium/navegador/`:

| Página | El Navegador | Chrome |
|---|---|---|
| https://clicgest.es/login | `01_clicgest_login.png` | `01_clicgest_login_chrome.png` |
| https://hispados.es/ | `02_hispados.png` | `02_hispados_chrome.png` |
| https://www.google.es/ | `03_google.png` | `03_google_chrome.png` |
| https://es.wikipedia.org/ | `04_wikipedia.png` | `04_wikipedia_chrome.png` |

ClicGest y hispados.es salen casi iguales (las letras de la web, las
esquinas, las sombras, los colores de las variables). Google da a quien no
conoce su página sencilla de siempre (a Chrome, que sale de un servidor en
Alemania, el aviso de las galletas): sin el icono de las aplicaciones (SVG).
Wikipedia, entera, con su JavaScript (el buscador y los menús de arriba, en
SVG, no salen). Lo que queda distinto es lo de NAVEGADOR2.md («Lo que queda
distinto»): sin SVG, sin `transform` ni animaciones (`position: fixed` y `sticky`, desde navega 0.2); aquí, en cambio, los colores son los de verdad (32 bits, no la
paleta de 256 de Hispa Ventanas).

### Medidas

En QEMU sin KVM (en el VPS va, para este código, como un Pentium de 200-300
MHz: NAVEGADOR2.md, «Medidas»), 128 MB, 1024 x 768, por la red de QEMU a
Internet; la memoria, la de `memoria.c` (en uso / lo más) y lo pedido al
sistema (`VirtualAlloc`), que dice la línea `navega: hecho ...` del puerto
serie:

| Página (por orden, en la misma pestaña) | Tiempo («Hecho») | En uso (KB) | Lo más (KB) | Del sistema (KB) |
|---|---|---|---|---|
| (al abrirlo: `about:blank`) | — | 3.196 | 3.253 | 3.264 |
| https://clicgest.es/login (la primera conexión cifrada: la cadena se comprueba; Bootstrap, sus dos letras de la web) | 4,1 s | 7.452 | 10.677 | 9.664 |
| https://hispados.es/ | 2,3 s | 8.877 | 12.092 | 11.200 |
| https://www.google.es/ (lleva a google.com) | 3,4 s | 7.066 | 12.105 | 16.340 |
| https://es.wikipedia.org/ (con 1,4 MB de JavaScript) | 33,5 s | 34.423 | 40.003 | 50.836 |

(Con la pestaña de Wikipedia abierta, una nueva con ClicGest: 3,5 s.) Lo que
cuesta el cifrado lo apunta `TLS.BIN`: el apretón de manos con la cadena ya
comprobada, 25 M instrucciones; con la sesión reanudada, menos de 1 M; los 1,4
MB del JavaScript de Wikipedia, 235 M (ChaCha20-Poly1305).

Con el programa (2,1 MB), su pila y los búferes de la ventana (a 1024 x 768,
unos 3,5 MB), el Navegador **arranca en unos 7 MB**. ClicGest, hispados.es y
Google caben de sobra en **64 MB** (probado: tras las tres, 7.827 marcos
libres, 31 MB); Wikipedia (1,4 MB de JavaScript) pide unos 50 MB al sistema:
con 64 MB sale entera, pero justísima (quedan 43 marcos libres: 172 KB); con
128 MB, holgada.
Un Pentium de verdad a 133 MHz es unas dos veces más lento que este QEMU:
ClicGest, unos 8 s la primera vez (la cadena de certificados se comprueba una
vez: luego, `TLS.CCH`); Wikipedia, más de un minuto.

### Probarlo

`castel/pruebas.sh`, **parte 18** (`SOLO=navegador`, unos 3 minutos; sin
Internet): `navega/servidor_pruebas.py` sirve el mismo sitio por HTTP y por
HTTPS (con su raíz de prueba en `\RAICES`) y apunta lo que le piden. Se
comprueba: el acceso del menú y su icono en el tapiz; la página por HTTPS, con
**la hoja de fuera con variables de CSS, un PNG, un JPEG, JavaScript (el DOM,
`setTimeout`, `localStorage`), `fetch` con las dos galletas** (la del servidor
y la de `document.cookie`) y su cabecera; el User-Agent; **la rueda**, Fin,
un **formulario POST con eñe** y su respuesta, **Atrás**, **el menú del botón
derecho** (abrir el enlace en otra pestaña), **F6** con una dirección sin
`http://` (por HTTP), **el portapapeles** (Ctrl+L, Ctrl+C y Ctrl+V en un campo
de otra pestaña), **una descarga** a `C:\DESCARGA\INFORMEA.ZIP` igual octeto a
octeto, cerrar la ventana, **las galletas guardadas** (`SURFGAL.TXT`: las que
duran, no las de sesión) y `localStorage`; y **X87.BIN** (el x87 de cada
programa). Para mirarlo a mano:

```
castel/nucleo32/disco.sh /tmp/d.img 32 red tls navegador
DISCO=/tmp/d.img ARRANQUE=escritorio MODULOS= MEMORIA=128 QEMU_MAS="-nic user,model=e1000" \
  castel/nucleo32/probar.sh "" ":pausa 3" ":doble 62 260" ":pausa 20" ":captura nav"
```

### Lo que falta

- **Que la ventana no espere** al apretón de manos de TLS (hoy se queda quieta
  ese momento: unos 3 s la primera vez en un Pentium 133); pedir varias cosas
  a la vez (hoy, una petición cada vez, como en Hispa-486).
- Lo de NetSurf que queda (NAVEGADOR2.md, «Lo que falta»): **SVG** (los iconos
  de Google, de Wikipedia, de Bootstrap), `transform`,
  `<details>`, la cursiva de verdad, los pesos de las letras variables, rehacer
  solo la parte de las cajas que cambia (en las páginas grandes, cada clic que
  cambia el árbol tarda).
- Letras de más escrituras (las DejaVu van recortadas a las de Europa
  occidental), imprimir, la forma de la flecha (el núcleo no deja cambiarla),
  arrastrar y soltar, el historial y los marcadores guardados, y preguntar
  dónde guardar una descarga.
- Nombres largos al descargar (el núcleo aún crea solo 8+3).

### La rueda del ratón en los programas (RUEDA)

*21/11/2026, por la tarde.* La rueda (`EV_RUEDA`, de la 0.8.3) ya no es solo
del Navegador: llega a la ventana que hay **debajo de la flecha** (aunque no
sea la activa, como en los sistemas de hoy) y la usan todos los programas que
tienen algo que desplazar. Un paso de la rueda son **tres renglones** (como en
Windows); hacia arriba, sube. Y, como en Windows, **desplazar no mueve lo
elegido ni el cursor**: en cuanto se pulsa una tecla (o se hace clic), lo que
se ve vuelve a seguir a lo elegido.

| Dónde | La rueda | Ctrl+rueda |
|---|---|---|
| Las **rejillas y listas** de `controles.cas` (MUESTRA, el Administrador de dispositivos, ClicGest...) | la rejilla que hay debajo de la flecha, tres renglones por paso | la letra: hacia arriba, más grande (normal, vez y media, doble); hacia abajo, más pequeña |
| El **Bloc de notas** | el texto, tres líneas por paso (el cursor se queda donde estaba; «Lín» no cambia) | (desde la 1.0) la letra: la del sistema y la de ancho fijo de 20, 24 y 32 |
| La **Consola** | el **historial**: lo que ha subido por arriba de la pantalla (las últimas 500 líneas), en un azul algo más claro, y el título dice cuántas líneas se ha subido («Consola - historial: 6 líneas más arriba»); al escribir algo el programa, al teclear o con un clic, otra vez abajo. También con **Mayús+Re Pág** y **Mayús+Av Pág** | — |
| **Mi equipo** (el explorador) | en el árbol, tres renglones; en los iconos y las miniaturas, una fila; en la lista, una columna; en los detalles, tres renglones de la rejilla | la vista, como en Windows: hacia arriba, más grande (detalles, lista, iconos, miniaturas); hacia abajo, más pequeña |
| **Programas y actualizaciones** | la lista de los paquetes | — |
| El **Navegador** | la página (o la caja con desplazamiento de debajo); con Mayús, a los lados | (lo de la 0.8.3) |

**Para los programas de Castel** (`controles.cas`): cada `rejilla()` pintada
se apunta, y en el bucle de los sucesos basta con

    sino si s.clase = EV_RUEDA entonces
        si rueda(s) entonces pinta() fin            ; la rejilla de debajo, sin mover la elegida
        ; y, si se quiere: rueda_letra(s) da 1 (Ctrl y hacia arriba), -1 o 0

Además, `pasos_rueda(c)` (los pasos con su signo), `rejilla_rueda(g, pasos)`
y `rejilla_bajo(x, y)`. La `Rejilla` lleva un campo nuevo al final,
`suelta` (desplazada con la rueda: `rejilla()` ya no la lleva a la
elegida); lo quitan las teclas, el clic, `rejilla_ir`, `rejilla_elegir_id`,
`rejilla_lista` y `rejilla_filtrar`. Los programas que se compilan con
`controles.cas` (ClicGest) tienen que volver a compilarse.

**ClicGest** (repositorio aparte, rama `rueda`): sus rejillas (socios,
cuotas, salidas, inscritos, biblioteca, tesorería) se desplazan con la rueda
y Ctrl+rueda cambia la letra (como Ver > Letra, y lo guarda); le hace falta
una línea en su bucle (la de arriba), así que sale en su versión siguiente. Es la **0.2.4** (sobre la 0.2.3 de las letras suavizadas; compilada con controles.cas de la rama menu-letras, que junta pentium-menu y pentium-letras; sus pruebas, 57 bien y 0 mal; el paquete, sin publicar).
Sus fichas no se desplazan (caben en la ventana, con sus subpestañas).

Los paquetes: `bloc` y `consola` 0.8.4, `paquetes` 1.1 (con la revisión de seguridad de pentium-084); `equipo` (Mi
equipo y el Administrador de dispositivos) y `ejemplos` (MUESTRA) cambian
también. Las pruebas: `SOLO=rueda ./pruebas.sh` (la parte 23 bis: la
Consola, el Bloc, Mi equipo en sus vistas, el Administrador de dispositivos
y MUESTRA, con la rueda de QEMU: `mouse_move 0 0 N`, un paso cada vez).

| | |
|---|---|
| ![La Consola con la rueda: el historial](pentium/rueda-consola.png) | ![Mi equipo: Ctrl+rueda, de los iconos a la lista](pentium/rueda-equipo.png) |
| ![El Administrador de dispositivos, desplazado sin mover lo elegido](pentium/rueda-dispositivos.png) | ![MUESTRA: la rejilla desplazada, la elegida fuera de la vista](pentium/rueda-muestra.png) |

## 14 quater. Los programas de Windows de 32 bits y DirectX (WIN32.BIN)

*21/11/2026, la rama `pentium-win32`. Todo, con la arquitectura y por qué, en
[pentium/WIN32.md](pentium/WIN32.md).*

| | |
|---|---|
| ![HOLA32, como ventana de Hispa-Pentium](pentium/win32-hola32.png) | ![Naves: DirectDraw a pantalla completa](pentium/win32-naves.png) |

Un `.EXE` de Windows de 32 bits se abre como cualquier programa (la Consola o
Mi equipo): el núcleo ve que empieza por «MZ» y lo corre
**`WIN32.BIN`** (`castel/nucleo32/win32/`, en C), que hace de cargador de PE y de
KERNEL32, USER32, GDI32, COMDLG32, ADVAPI32, SHELL32 y WSOCK32, con las DLL de
Hispa-486 que valen tal cual (MSVCRT, UCRT, COMCTL32 y DirectX: DDRAW, DSOUND,
DINPUT, WINMM, OLE32) en `\WIN32`. Corren NASM, TCC, FASM y FASMW, los ejemplos
de `\HISPA32` (CALC32, HOLA32, CTL32, MENU32, AVISO32) y **«Naves»**, que se
juega a pantalla completa con DirectDraw y DirectInput (y DirectSound, que suena
desde el 21/11: sección 14 decies); y Winsock sobre el servicio de red.

- **Cómo**: los programas de Windows corren con sus propios segmentos del anillo
  3, de base `0x40000000` (`cpu.cas`: `0x33`, `0x3B` y la TEB en `0x43`), así que
  su `0x400000` es la `0x40400000` de verdad; las interrupciones ponen los DS y ES
  planos al entrar y los del programa al volver (los dos compiladores de Castel);
  las llamadas 180 a 182 (`win32.cas`); el coprocesador de cada tarea, el de
  la 0.8.3 (`tareas.cas`, con CR0.TS); el mapa de las teclas (`consola.cas`);
  `V_COMPLETA` (`ventanas.cas`). Todo lo cambiado lleva la marca `[WIN32]`.
- **Cada ventana de Windows de primer nivel es una de Hispa-Pentium**; dentro, un
  lienzo de 32 bits donde WIN32.BIN pinta ella y sus controles. Los menús son el
  emergente del núcleo.
- **Los paquetes**: `win32` 1.0 (nuevo), que pide `base` 0.8.4 (en la 0.8.4, con el CD, SSH y el explorador: `base` 0.8.4 y `equipo` 0.9); Naves, en el menú Inicio del sistema instalado.
- **Falta**: escuchar en la red por TCP, HTTPS para ellos (por eso NAVEGA2.EXE
  aún no), Direct3D. (Los hilos de verdad, SEH, el registro y lo demás que
  pide un juego: sección 14 quater ter.) Ver [pentium/WIN32.md](pentium/WIN32.md).

### 14 quater bis. OpenGL (HispaGL, la rama `opengl`)

*21/11/2026: «Dale caña al OpenGL». Todo en [486/OPENGL.md](486/OPENGL.md).*

**`OPENGL32.DLL`** y **`GLU32.DLL`**: OpenGL 1.1 dibujado por programa (sin
aceleradora), **las mismas DLL que en Hispa-486** (HispaGL, `w32/gl/`, en C), en
`\WIN32`; con **GLPRUEBA** (texturas con mipmaps, luces, transparencias, niebla,
el texto con `wglUseFontBitmapsA`; `/COMPLETA`, a pantalla completa; `/SALA`, la
sala de medir con multitextura) y **ENGRANA** (los engranajes, con los cuadros
por segundo) en `\HISPA32`. Lo que tuvo que poner WIN32.BIN (marcas `[GL]`):

- `dx.c`: el puente de GDI32 (`HispaGLPuente`, que da OPENGL32 al cargarse, y
  `SwapBuffers`, `ChoosePixelFormat`, `SetPixelFormat`, `DescribePixelFormat` y
  `GetPixelFormat`, que le pasan la llamada);
- `user32.c`: `ChangeDisplaySettingsA`/`ExA` también al puente (el modo que pide
  el juego: si su ventana lo ocupa, OPENGL32 presenta a pantalla completa con
  DDRAW.DLL, como los juegos de DirectDraw);
- `hacer.sh` y `win32/disco.sh`: las dos DLL en `\WIN32` y los dos programas en
  `\HISPA32`; el paquete **`win32` pasa a la 1.1** (`tools/hpq.py`).

Pruebas: `castel/pruebas.sh`, parte 22 (`SOLO=win32`), el punto 5: GLPRUEBA en
su ventana y a pantalla completa, ENGRANA y la sala, desde la Consola, con sus
cuadros por segundo en QEMU (por la traza de HispaGL). Las del PC (contra Mesa)
y las de Hispa-486, en [486/OPENGL.md](486/OPENGL.md).

### 14 quater ter. Lo que pide un juego de Windows (JUEGOS, la rama `win32-juegos`)

*22/11/2026. Carlos probó su Half-Life 1 (de su CD) en la 0.8.5 y no
arrancaba: faltaban piezas. Lo que pide un juego de 1998-2000 (Win32, Visual
C++ 6, OpenGL o DirectDraw), hecho y probado con programas propios
(`tests/juegos/`), sin el juego. Todo, con el porqué, en
[pentium/WIN32.md](pentium/WIN32.md), «Lo que pide un juego».*

- **Qué falta, dicho claro**: si un programa llama a una función que aún no
  hay, un cuadro dice cuál (`WINMM.DLL!mixerOpen`) y desde dónde
  (`HW.DLL+0x1234`), y lo apunta en **`\USUARIOS\<usuario>\WIN32.LOG`** (también
  lo que importa y no hay, las DLL que no están, lo que se pide por
  `GetProcAddress` y no está, y las excepciones que nadie recoge). Y la orden
  **`WIN32 COMPRUEBA programa.exe`** (o una carpeta entera: todos sus `.EXE` y
  `.DLL`, también los de dentro) dice lo que falta sin ejecutarlo.
- **Hilos de verdad**: cada hilo es una tarea del núcleo en el mismo espacio
  (llamada 183), con el número de su proceso (sus archivos, ventanas, sonido y
  red son del proceso) y su propia TEB (el núcleo pone la base del descriptor
  0x43 de FS en cada cambio de tarea); `MAX_TAREAS` pasa a 32. Esperar en una
  dirección y despertar (184 y 185, como un «futex»). En WIN32.BIN, un cerrojo
  grande (cada función exportada entra por un trampolín que lo toma; las que
  esperan lo sueltan); CRITICAL_SECTION, mutex (con nombre, abandonados),
  eventos (también `PulseEvent`), semáforos, `WaitForMultipleObjects`, TLS
  por hilo y `__declspec(thread)`, `Interlocked*` atómicas.
- **SEH**: las excepciones del procesador de un programa de Windows van a su
  despachador (`seh.c`): la cadena de FS:[0], `RtlUnwind`, `RaiseException`,
  `SetUnhandledExceptionFilter`; `_except_handler3`, `_local_unwind2` y
  `_global_unwind2` de VC6 en MSVCRT. WIN32.BIN va desde 64 K y quita la
  primera página: un puntero nulo falla, como en Windows.
- **El registro** (ADVAPI32): HKCU en `\USUARIOS\<usuario>\REGISTRO.REG`, HKLM en
  `\USUARIOS\EQUIPO.REG` (fuera de la zona protegida; de texto, como REGEDIT4).
- **MSVCRT de VC6**: `_ftol`, las `_CI...`, new y delete de C++, `_findfirst`,
  `_beginthreadex`, `_splitpath`, lo de Unicode y unas 140 funciones más.
- **El juego**: `SetCursorPos` lleva la flecha (mirar con el ratón volviendo
  al centro), `ClipCursor`, `ShowCursor` la esconde, el ratón y
  `GetSystemMetrics` en el modo del juego a pantalla completa, DirectInput con
  lo movido de verdad, `QueryPerformanceCounter` y `timeGetTime` a 1 MHz que no
  se van, `LoadLibrary` con carpeta relativa a la del `.EXE`.
- **UDP** de cliente y de servidor (`bind`, sin bloqueo, `select`, la
  difusión); **el sonido**: la mezcla en su hilo (DirectSound en bucle no se
  corta), waveOut con sus avisos, y **el CD de sonido** por MCI («cdaudio»:
  READ TOC y READ CD del lector, la llamada 134 del Reproductor desde la 0.8.7).
- **Las llamadas nuevas** (win32.cas): 182, 8 a 10 (la flecha, lo movido de
  verdad, esconderla); 183 (los hilos, el despachador de SEH, ceder, quitar las
  primeras 64 K); 184 y 185 (esperar y despertar); la 186 (el CD de sonido) pasó al juntar
  la 0.8.7 a ser la 134, la del Reproductor: una sola para los dos.
  Todo lo cambiado lleva la marca **(JUEGOS)**; con un núcleo de antes,
  WIN32.BIN hace lo de siempre (un hilo corre entero, una excepción acaba el
  programa).
- **Pruebas**: la parte 33 de `castel/pruebas.sh` (`SOLO=win32juegos`; `SOLO=juegos` es la 39, la del paquete «juegos»).
- **Falta**: lo de C++ (`__CxxFrameHandler` no destruye los objetos al
  deshacer; un `throw` acaba el programa), MIDI, el CD de sonido probado en un
  lector de verdad (QEMU no tiene CD de música), las prioridades de los hilos
  (se guardan, no cambian el reparto), Direct3D.

### 14 quater quater. Lo que pedía Half-Life 1 (HL, la rama `win32-hl`)

*22/11/2026. Carlos pasó `WIN32 COMPRUEBA` sobre su Half-Life 1: «faltan
2642 funciones», casi 1.700 de mentira. Todo, en
[pentium/WIN32.md](pentium/WIN32.md), «Lo que pedía Half-Life 1».*

- **Las DLL, donde las busca Windows**: la carpeta del `.EXE` que arranca, la
  de trabajo, `\WIN32` y el `PATH` (no la de la DLL que importa: VGUI.DLL ya
  no sale como falta). `WIN32 COMPRUEBA carpeta` mira cada DLL desde las
  carpetas de arriba con un `.EXE`; `WIN32 COMPRUEBA HL.EXE /CON carpeta`,
  desde la del `.EXE`; `/MAQUINA`, una línea por hecho con tabuladores (con el
  SHA-256 de cada archivo) para el Asistente de compatibilidad. El aviso de lo
  que falta lleva «Comprobar compatibilidad» si está `\COMPAT.BIN`.
- **WSOCK32 y WS2_32 por número** (los de Windows; `GetProcAddress` con
  número también); `WSAAsyncGetHostByName`.
- **Nuevas**: KERNEL32 (`OpenFile`, `_lopen` y las de 16 bits,
  `OpenFileMapping` con nombre, `FatalAppExit`...), USER32
  (`GetLastActivePopup`, `ExcludeUpdateRgn`, DDE que falla limpio...), GDI32,
  WINSPOOL.DRV (sin impresoras), la seguridad de ADVAPI32 (todo permitido),
  WINMM (mmio de verdad, el mezclador con el volumen de SONIDO.BIN —
  `HispaDXSonido` 4—, waveIn/midiOut/aux sin dispositivo) y **WININET.DLL**
  (HTTP de verdad; HTTPS y FTP, aún no).
- **Paquete**: `win32` 1.3. **Pruebas**: la parte 33 (`SOLO=win32juegos`),
  con HLK32, HLORD, HLMM, HLNET, HLVEN y el juego de mentira `JUEGO99`.

## 14 sexies. La seguridad: la zona protegida, los secretos y los servicios (PROTEGE)

*21/11/2026, rama `pentium-protege`, por la revisión de seguridad de ese día
(«es para una asociación de jubilados»). Todo lo cambiado lleva la marca
«(PROTEGE)»; lo de dentro, en `castel/nucleo32/permisos.cas`.*

**Lo que pasaba.** Cualquier programa del anillo 3 podía reescribir los
archivos del sistema (`\HISPA\NUCLEO.BIN`, `RED.BIN`, `TLS.BIN`, las
autoridades de `\HISPA\RAICES`, `GRUB.CFG`, `GRUBENV`, `PANTALLA.ENV`, el menú)
y leer los secretos (las llaves de SSH, la semilla de TLS, la sesión de
ClicGest); y los servicios se reconocían por **el nombre** de la tarea: un
programa cualquiera que se llamara `RED.BIN` y se lanzara antes que el de
verdad recibía IOPL 3 (todos los puertos), y uno que se llamara `TLS.BIN` veía
el HTTPS de todos en claro.

### Cómo es ahora

- **El sello.** Al cargar un programa, el núcleo mira **de dónde** lo carga
  (la ruta de verdad, la del disco: `Fat.forma_de_ruta`): si es uno de la
  tabla y está en `\HISPA` de la unidad del sistema (o en la raíz de la memoria
  USB de arranque, que lleva ahí los programas; o en `M:`, los módulos del
  cargador), le pone su **sello** en la tarea (`Tarea.sello`, y
  `Tarea.servicio` a los servicios) **antes de que corra**. Su nombre da
  igual: `C:\OTRA\RED.BIN` es un programa más. El núcleo pone en marcha los
  servicios (`RED.BIN`, `TLS.BIN`, `ACPI.BIN`) **solo** de su ruta fija
  (`cargar_servicio`): un `RED.BIN` puesto en la raíz de un sistema instalado
  no se usa.
- **Los servicios, por su marca.** La 91 (`apuntarse`) mira el sello
  (`SELLO_RED`, `SELLO_TLS`), no el nombre; la 94, la 95 y la 98, además de ser
  la tarea apuntada, la marca de servicio; la 150 a la 152 y la 156, la marca.
  `RED.BIN` pregunta al núcleo (la 158) quién le pide la **interfaz del túnel**
  (solo `WG.BIN` y `TAILSCAL.BIN`) y quién quiere **escuchar en un puerto de
  debajo del 1024** (solo los servicios: que nadie se ponga en el 22 antes que
  SSHD a recoger contraseñas).
- **La zona protegida.** En la unidad del sistema: **toda la carpeta `\HISPA`**
  y, en ella o en la raíz, lo de la tabla (los archivos del arranque, los
  programas del sistema —también con su nombre en la raíz: un `ORDENES.BIN` ahí
  haría pasar el disco por una memoria de arranque—, `\RAICES`, `\BOOT`,
  `\WIN32`...). Ahí solo escriben (crear, escribir, borrar, cambiar de nombre,
  llevar a otra carpeta, hacer y borrar carpetas, cambiar los atributos)
  **PAQUETES e INSTALAR** (todo) y **cada servicio lo suyo**. Lo demás
  (`\DOCUMENT`, `\OFICINA`, la raíz, las otras unidades) es libre: **los
  datos del usuario van fuera de `\HISPA`**.
- **Los secretos** (en la tabla, «secreto») **solo los lee su dueño**.
- **El nombre, de verdad.** Las rutas se comparan como las entiende el disco:
  cada trozo, con el nombre corto de su entrada. No valen `\HISPA.\NUCLEO.BIN`,
  `\HISPá\...` (la FAT lleva la á a la A) ni un nombre largo.
- **Programas normales** (el Navegador fuera de su carpeta, ClicGest fuera de
  sus dos archivos, `WIN32.BIN` y los `.EXE` que corre, el Bloc de notas, Mi
  equipo, la Consola, ORDENES...): **«acceso denegado: es del sistema (para
  cambiarlo a mano: ADMIN)»** (`DENEGADO`, 0xFFFFFFF0; en Win32,
  `ERROR_ACCESS_DENIED`). Leer `\HISPA` sí pueden (menos los secretos).
- **El modo administrador.** Para el mantenimiento: la orden **`ADMIN`** de
  ORDENES (en la Consola; `ADMIN NO` lo deja; mientras dura, la petición dice
  `(admin) C:\>`) y **Herramientas › Modo administrador...** de Mi equipo (que
  al entrar en `\HISPA` avisa: «Carpeta del sistema: solo se puede mirar»).
  **Lo pregunta el núcleo, no el programa**: con el escritorio, una ventanita
  suya en medio de la pantalla («ORDENES.BIN pide el modo administrador»,
  «Sí, dárselo» / «No»: solo responden el ratón y el teclado de verdad; nada,
  en un minuto, es «No»); sin él, en la consola de texto («S» o cualquier otra
  tecla). Desde una sesión de SSH sin escritorio no hay a quién preguntar: no
  se da. Sin contraseña (aún no hay usuarios). Lo heredan los programas que
  lance (el Bloc de notas abierto desde una Consola en modo administrador
  guarda en `\HISPA`); con él se puede todo, también leer los secretos y los
  sectores en crudo.

### Quién puede escribir qué

Rutas desde `\HISPA` (o desde la raíz, en la memoria de arranque); vale el
primer renglón que casa. **PAQUETES e INSTALAR escriben en toda la zona**
(no leen los secretos). Lo que no está aquí y está en `\HISPA`: solo ellos.

| Ruta | Escriben (además de PAQUETES e INSTALAR) | Secreto (solo lo leen ellos) |
|---|---|---|
| `GRUB.CFG` | ASISTE (y el escritorio, que es el núcleo) | |
| `GRUBENV` | ACTUALIZ | |
| `HISPA.INI` | ASISTE (y Configuración, del núcleo) | |
| `PANEL.INI` | nadie (lo escribe el núcleo: los ajustes del Panel de control, la llamada 174; rama `panel-control`) | |
| `INICIO.INI` (rama `pentium-menu`), `DOCK.INI`, `ATAJOS.INI` | nadie (los escribe el núcleo: el menú Inicio y el dock) | |
| `PANTALLA.ENV`, `NUCLEO.BIN`, `NUCLEO.ANT`, `MBR.ANT`, `SEMILLA.BIN`, `ESCRIT*.BIN`, `BOOT\` | nadie (el escritorio, del núcleo, escribe `PANTALLA.ENV`) | |
| `TLS.SEM` | TLS | sí |
| `TLS.CCH`, `TLS.HOR` | TLS | |
| `TLS.INI`, `RAICES\` | nadie | |
| `RED.INI` | RED | |
| `WIFI.INI`, `WIFI.NUE`, `WIFI.LLV` | WIFI (rama `pentium-wifi`); **ni PAQUETES ni INSTALAR** (WIFIMEM: «propios», de este equipo) | sí |
| `BT.INI`, `BT.LLV` | BT (rama `bluetooth`); **ni PAQUETES ni INSTALAR** (WIFIMEM) | sí |
| `BT.LOG` | BT | |
| `WIFI.LOG` | WIFI | |
| `SONIDO.INI` | SONIDO (rama `pentium-sonido`) | |
| `ESCUDO\` | ESCUDO (rama `pentium-escudo`) | |
| `CUARENTE\`, `CUARENTENA\` | ESCUDO | sí |
| `SSH\LLAVE.SSH`, `SSH\CLAVE.TXT` | SSHD | sí |
| `SSH\SSHD.INI`, `SSH\AUTORIZA.TXT` | SSHD | |
| `SSH\ID_ED.SSH` | SSH | sí |
| `SSH\ID_ED.PUB`, `SSH\CONOCIDO.TXT` | SSH | |
| `SSH\` (lo demás, y la carpeta) | SSH y SSHD | |
| `SSHD.SEM`, `SSH.SEM`, `WG.SEM`, `TAILSCAL.SEM` | cada uno el suyo | sí |
| `WG\WG0.CNF` | WG | sí |
| `WG\` | WG | |
| `TS\CLAVES.TS` | TAILSCAL | sí |
| `TS\` | TAILSCAL | |
| `PAQUETES\BAJADAS\` | DESCARGA | |
| `PAQUETES\AVANCE.TXT` | ACTUALIZ, DESCARGA, PROGRAMA | |
| `PAQUETES\VENTANA.TXT`, `PAQUETES\BANDEJA.TXT` | ACTUALIZ | |
| `PAQUETES\PROGRAMA.TXT` | PROGRAMA (rama `pentium-programas`) | |
| `PAQUETES\`, `MENU\`, `INSTALA\`, `WIN32\` | nadie | |
| `NAVEGA\SURFGAL.TXT` (las galletas) | NAVEGA | sí |
| `NAVEGA\NAVEGA.INI`, `CAJAS.TXT`, `SURF.LOG`, `NS.LOG` | NAVEGA | |
| `NAVEGA\` | nadie | |
| `CLICGEST.SES` (la sesión guardada) | CLICGEST | sí |
| `CLICGEST.ANC` | CLICGEST | |
| `ASOCIA.TXT` | EQUIPO (Mi equipo) | |
| `CORREO\` (las cuentas, sus contraseñas guardadas y los mensajes; rama `correo`, «(CORREO)») | CORREO | sí |
| los programas del sistema (`ORDENES.BIN`, `RED.BIN`, `PAQUETES.BIN`... también en la raíz) y `HISPA\` en la raíz | nadie | |

Los sellos (`Permisos.SELLO_...`) son los de `PAQUETES.BIN`, `ACTUALIZ.BIN`,
`INSTALAR.BIN`, `ASISTE.BIN`, `DESCARGA.BIN`, `SSH.BIN`, `NAVEGA\NAVEGA.BIN`,
`CLICGEST.BIN`, `EQUIPO.BIN` y `PROGRAMA.BIN`; y, **servicios**, `RED.BIN`,
`TLS.BIN`, `ACPI.BIN`, `SSHD.BIN`, `WG.BIN`, `TAILSCAL.BIN`, `WIFI.BIN`,
`ESCUDO.BIN` y `SONIDO.BIN` (y, de la rama `panel-control`, sin ser servicios,
`PANEL.BIN` —la 174— y `HORARED.BIN` —la 174 y la 175—; los de las ramas que vienen ya están en la
tabla: si su programa no está, no casan). ClicGest no cambia: sigue guardando `CLICGEST.SES` y
`CLICGEST.ANC` en `\HISPA` (o en la raíz sin instalar), que son suyos.

### Lo que cambia para el usuario

- Lo de la asociación (documentos, facturas, fotos) va **fuera de `\HISPA`**
  (`C:\DOCUMENT`, `C:\OFICINA` o donde se quiera); en `\HISPA`, solo el sistema.
- Para tocar el sistema a mano (borrar un programa de `\HISPA`, poner un
  `WG0.CNF` o un `.CER` en `\HISPA\RAICES`, editar `ASOCIA.TXT`): `ADMIN` (o
  Herramientas › Modo administrador...), con la confirmación en la pantalla.
- `SSHD /CLAVE`, `WG /ENCENDER` y compañía siguen valiendo desde la Consola:
  el que escribe es el programa del sistema (con su sello), no la Consola.

### Lo que no cubre (aún)

- **Un programa del sistema lanzado por otro**: el sello va con la ruta, sea
  quien sea quien lo lance; así, un programa malo puede lanzar
  `\HISPA\SSHD.BIN /CLAVE` y teclearle una contraseña por un terminal suyo
  (llamada 37). PAQUETES está a salvo (solo instala lo firmado); SSHD,
  TAILSCAL y WG, no del todo. (USUARIOS) Con usuarios: lo que escriben
  PAQUETES e INSTALAR en toda la zona y la configuración de SSHD, WG y
  TAILSCAL valen solo si quien los lanza es administrador (o el sistema);
  SSHD dice que no a /ENCENDER, /APAGAR, /PUERTO y /CLAVE de un usuario normal.
- ~~**No hay usuarios ni contraseña** para el modo administrador: lo da quien
  esté delante del equipo.~~ Desde la rama `usuarios` (22/11), con usuarios,
  solo lo pide un administrador y con **su** contraseña (sección 14 tredecies).
- **La memoria USB de arranque** (con «escritura=usb»): su raíz no es toda
  zona protegida (sus documentos, sí se escriben), solo lo de la tabla.
- **Otras unidades** con un `\HISPA` (otro disco, una memoria USB) no están
  protegidas: no son las del sistema.

### Las pruebas

`SOLO=protege ./pruebas.sh` (la parte 25): un disco SATA instalado (C:\HISPA,
con un `WIFI.INI` y un `TLS.SEM` de mentira) y un programa «malo» puesto como
`C:\OTRA\RED.BIN` y `C:\OTRA\TLS.BIN` (y como `C:\RED.BIN`): no se apunta como
servicio (91), ni le dan memoria de DMA (94), ni dispositivos (156), ni ACPI
(151), ni el sello de otro (158), ni el disco en crudo (64); no escribe
`NUCLEO.BIN` (tampoco como `\HISPA.\` ni con la á), ni borra, ni cambia de
nombre, ni se lleva `RED.BIN`, ni mete nada en `\HISPA`, ni hace o borra
carpetas, ni oculta archivos, ni pone un `ORDENES.BIN` en la raíz; no lee
`WIFI.INI` ni `TLS.SEM` (sí `HISPA.INI`) y escribe en `C:\DOCUMENT`. Desde
ORDENES, lo mismo con COPY, DEL, TYPE y MD. Una copia de PAQUETES en
`C:\OTRA` no instala; el de `C:\HISPA`, sí. La red arranca con el `RED.BIN` de
`C:\HISPA` (no el de la raíz), SSHD hace su llave en `C:\HISPA\SSH` y escucha
en el 22, y su llave no la lee nadie más. `ADMIN` en modo texto (el núcleo
pregunta, S) deja escribir y leer los secretos, y `ADMIN NO` lo quita. Con el
escritorio, `ADMIN` en la Consola saca la ventanita del núcleo (captura), «Sí»
deja hacer `\HISPA` en la memoria de arranque, y Mi equipo avisa en
`C:\HISPA`. Desde fuera (mtools, fsck.fat): el disco sano, `NUCLEO.BIN` y
`RED.BIN` intactos, y nada de más. Las demás partes (paquetes, red, TLS,
SSH, ACPI...) siguen pasando con la zona protegida puesta (en la de los
paquetes, borrar `DESCARGA.BIN` de `C:\HISPA` se hace ahora con `ADMIN`).
## 14 septies. Escudo, el antivirus y el cortafuegos (ESCUDO.BIN, 21/11)

*Lo pidió el presidente de la asociación (21/11/2026): «un sistema antivirus»; y
Carlos, ese mismo día: «si se llama Escudo, añádele un cortafuegos». Rama
`pentium-escudo`. Lo de dentro, en `castel/nucleo32/escudo/LEEME.txt`.*

Hispa-Pentium es otro sistema: los virus de Windows no funcionan en él tal
cual. Pero abre programas de Windows de 32 bits (`WIN32.BIN`), descarga de
Internet, monta memorias USB y CD en caliente, y lo que pasa por él acaba en
los Windows de la asociación. **Escudo** sirve para las dos cosas: proteger el
propio Hispa-Pentium y ser la **estación donde se revisan las memorias y los
archivos** antes de llevarlos a un Windows. Y su **cortafuegos** decide qué
entra en el equipo desde la red.

### Cómo se maneja

- **Inicio › Escudo** o el **escudo de la bandeja** (a la derecha, junto al
  reloj): la ventana, con su estado arriba (`[OK] Firmas al día: del 21/11/2026
  (N firmas de ClamAV)`, o `[!]` y qué hacer) y sus pestañas:
  **Revisar** (todo el equipo, una unidad o una carpeta; con su barra, lo que
  lleva, lo que se ha encontrado y «Cancelar»; al acabar, cada hallazgo con
  «A cuarentena», «Borrarlo» o «Dejarlo»), **Cuarentena** (devolver a su sitio
  o borrar para siempre, con su pregunta), **Historial** (`REGISTRO.TXT`),
  **Cortafuegos** (más abajo) y **Opciones**. Con el teclado: Tab y Mayús+Tab,
  Intro o Espacio, las flechas, Ctrl+Tab de pestaña y Esc. Nada se dice solo
  con el color: `[OK]`, `[!]`, `[i]` y sus palabras; el control del teclado,
  con un borde grueso.
- Al **conectar una memoria USB o meter un CD**, «¿Revisar la memoria USB W:
  (MEMORIA)?» (`ESCUDO /VIGILAR`, que lanza el escritorio al arrancar, mira las
  unidades cada segundo con la llamada 131).
- Al acabar una **descarga del Navegador**, `ESCUDO /DESCARGA RUTA`: no dice
  nada si está limpia; si no, su cuadro («A cuarentena», «Borrarlo»,
  «Dejarlo»).
- Antes de abrir un **.EXE de Windows**, `ESCUDO /ANTES RUTA` («A cuarentena»,
  «No abrirlo», «Abrirlo igual»): el gancho, en `win32/principal.c`, justo
  antes de `cargar_exe` (`escudo/gancho_win32.h`). Lo que ya ha salido limpio
  queda en `REVISADO.TXT` (su MD5, su tamaño y el de las firmas) y no se mira
  otra vez: no se cargan las firmas cada vez que se abre el mismo programa.
- En la **Consola**: `ESCUDO RUTA` (archivos, carpetas, `X:`, o `*`: todo),
  `ESCUDO /LISTA`, `/CUARENTENA`, `/ESTADO`, `/ACTUALIZA`, `/RESTAURA n`,
  `/BORRA n`, `/CORTAFUEGOS [PUERTO DE | SI | NO]`. Da 0 si no hay nada y 1 si
  encuentra algo.
- La **cuarentena** es `C:\HISPA\CUARENTE` (la FAT de Hispa-Pentium solo
  escribe nombres de 8+3: «CUARENTENA» queda así; si ya hay una
  `CUARENTENA` con su nombre largo, se usa esa): cada archivo con sus octetos
  cambiados (XOR) para que no se pueda abrir ni lo «encuentre» otro antivirus,
  e `INDICE.TXT` (de dónde salió, qué firma, cuándo). Lo que se hace queda en
  `\HISPA\ESCUDO\REGISTRO.TXT`.
- **No hay «autorun»** en Hispa-Pentium (mirado: ni el núcleo ni el escritorio
  ni Mi equipo leen `AUTORUN.INF`, tampoco en la 0.8.4; una memoria o un CD
  solo se montan y se avisa). Escudo señala los `AUTORUN.INF` como aviso
  `[i]`: en un Windows viejo podrían abrir un programa solo al meter la memoria.

### El motor

Propio y pequeño (unas 3.300 líneas de C; `ESCUDO.BIN` entero, con la ventana
y el cortafuegos, 107 KB), con las **firmas de ClamAV en su formato**
(docs.clamav.net; libclamav es la referencia del formato, sin copiar nada de
su código): las sumas (`.hdb`, `.hsb`, `.mdb`/`.msb` de las secciones PE, las
limpias `.fp`/`.sfp`), los patrones del cuerpo (`.ndb`, con todos sus comodines
y desplazamientos, también el punto de entrada y las secciones de un PE), las
lógicas (`.ldb`, con sus modificadores, su expresión y sus cuentas), las
retiradas (`.ign2`), **dentro de los ZIP** (hasta tres niveles) y **EICAR**
siempre. Los `.cvd` se leen enteros: la cabecera, la **firma digital de
ClamAV** (RSA de 1024 bits sobre la MD5 de lo de detrás, con su clave pública;
la cuenta, con BearSSL) y el `.tar.gz` de dentro (deflate y gzip propios).
Probado con el `.cvd` de las pruebas de ClamAV (`test-3.cvd`, firmado con su
clave de verdad) y con los del espejo: buena; con un octeto tocado, mala y no
se usa.

Para el equipo, las firmas van en un índice propio, **FIRMAS.ESC** (versión
2): las **sumas**, en el disco, por tramos de tamaño y tipo (8 octetos cada
una; un mapa de 256 K dice si hay alguna de ese tamaño, y se busca por la mitad
en el disco); el **cuerpo y las lógicas**, en el disco, en bloques de 32 K
comprimidos (deflate); y en memoria, de cada firma, sus **disparadores** (12
octetos: 4 fijos y hasta 3 más, elegidos entre lo que menos se repite entre las
firmas y en los programas limpios). Si salta uno en lo que se mira, la firma
se lee del disco y se busca entera (todas las que han saltado en ese archivo,
juntas, en una pasada). Las firmas propias o de prueba (en texto) van en
memoria, con su ancla de tres octetos.

**Lo que se pierde** (detallado en el LEEME): el bytecode (`bytecode.cvd`: su
máquina virtual es enorme), lo que pide normalizar o desmontar antes (HTML,
correo, texto normalizado, macros de Office, iconos, PCRE, comparaciones de
octetos, YARA, phishing), los contenedores que no son ZIP (RAR, 7z, CAB,
UPX, el interior de los PDF), las PUA, lo que no se elige de las bases (más
abajo), y de un archivo grande (de 4 a 16 MB según la memoria; se cambia en
Opciones) los patrones solo miran el principio. Lo que importa para la
asociación (ejecutables de Windows, documentos y memorias con virus conocidos)
sí.

### Las firmas, por Internet

**Los equipos no bajan nada del CDN de ClamAV.** Su FAQ admite solo freshclam y
cvdupdate («las descargas con wget, curl u otras herramientas se deniegan»;
403 y 429 a quien no lo es o baja demasiado), y el CDN rechaza a un cliente con
un User-Agent propio (probado el 21/11: 403). Se hace como ClamAV recomienda
para muchos equipos: **un espejo propio en el VPS con cvdupdate** (aprobado por
Carlos el 21/11: `/opt/cvdupdate`, la base en `/var/lib/escudo-espejo`) y
**`tools/escudo_firmas.py`**, que comprueba la firma digital de `main.cvd` y
`daily.cvd`, elige y hace **tres paquetes** para el catálogo firmado de
`http://actualiza.hispados.es/pentium/`:

| Paquete | Qué | Mide | Cambia |
|---|---|---|---|
| `escbase` | `BASE.ESC`: lo elegido de main.cvd (y `COPYING.TXT`, la GPL-2 de las bases) | 21 MB | cuando cambia main.cvd (la última, diciembre de 2025) |
| `escmes` | `MES.ESC`: lo elegido de daily.cvd el día que se hace | 24 MB | cada mes (o antes, si el del día pasa de 3 MB) |
| `escdia` | `DIA.ESC`: lo nuevo de daily.cvd desde el del mes, y lo retirado (por su nombre) | de KB a pocos MB | cada día; pide `escmes` de esa versión |

Escudo los trae con PAQUETES (la primera vez `INSTALA escdia`, que trae los
otros dos; luego `ACTUALIZA`), desde la ventana o solo, una vez al día como
mucho. Lo que lleva el del mes (para hacer el del día) queda en `--estado`
(`MES.LST.gz`, `NOMBRES.gz` y `BASE.V`). El User-Agent de Hispa-Pentium no
lleva nada de Carlos.

**Con las bases de verdad** (main.cvd 63 y daily.cvd 28190, el 21/11/2026: 3,3
millones de sumas y 400.000 firmas del cuerpo y lógicas, 110 MB comprimidas)
la primera versión del índice pedía **medio GB de memoria** y 75 MB al día. Lo
que se elige ahora:

- **Lo que llega en memorias y descargas**: Windows (`Win.*`), los documentos
  (`Doc`, `Xls`, `Ppt`, `Rtf`, `Pdf`, `Onenote`, `Hwp`), los guiones (`Js`,
  `Vbs`, `Ps1`, `Py`, `Html`, `Php`, `Asp`, `Xml`, `Txt`), `Java`, `Lnk`,
  `Archive`, `Multios`, `Dos`, `Legacy`, `Emf`. Fuera: `Andr`, `Unix`,
  `Osx`/`Macos`, `Ios`, `Symbos`, `Email`, `Img`, `Swf`, phishing... (otras
  plataformas, o lo que no llega por una memoria), y lo que Escudo no sabe
  mirar (objetivos 2-7, 9 y 11; PCRE).
- **Las sumas de main**: las 600.000 que más valen de 3 millones (las de
  archivo entero; luego las de sección PE de las familias que siguen vivas en
  daily). Las de daily, todas.
- **Las lógicas que piden cinco cadenas a la vez** (`0&1&2&3&4`: casi todas
  las de daily), con cada cadena recortada a sus 24 octetos que más dicen (si
  son variadas). Las demás, enteras: recortar una sola cadena, una de `0|1` o
  una de `=0` dio avisos falsos en los programas de Windows de Open Watcom (y
  32 octetos de una de `Win.Trojan.Startpage` están en el gcc del VPS).
- **Los disparadores**, entre lo que menos se repite entre las firmas y en los
  programas limpios (los de Windows de Open Watcom, `--corpus`): «msvbvm» sale
  en 100.000 firmas de Visual Basic y en cualquier programa hecho con él.

En el equipo, con los tres paquetes, **unos 13 MB de memoria**; con lo que se
lee de cada archivo (4 MB con 64 MB de memoria, 8 con 128, 16 con más), unos
17 MB en un equipo de 64 MB. Probado en QEMU con 64 MB.

**Cobertura comprobada**: 10 muestras hechas de firmas de verdad (5 lógicas de
daily, 5 del cuerpo de main), encontradas; **ningún aviso falso** en los 3.995
EXE, DLL, PDF, DOC, XLS, ZIP y JS del VPS (2,1 GB, con todos los programas de
Windows y OS/2 de Open Watcom). Lo que se pierde: lo de otras plataformas, las
sumas de main que no caben (2,5 millones, casi todas de secciones PE de
familias viejas), y lo de siempre (más arriba).

### El cortafuegos

Lo hace **`RED.BIN`** (`rcorta.cas`, y lo que lo llama en `rtcp.cas`,
`rpila.cas`, `ured.cas` y `rbase.cas`, marcado «(CORTAFUEGOS)»); Escudo lo
enseña y lo cambia.

- Lo que sale y sus respuestas entran siempre (el Navegador, las
  actualizaciones, DHCP, DNS, Tailscale).
- **Una conexión TCP que no ha pedido el equipo** solo entra si hay una regla
  para su puerto que deje entrar desde donde viene: `todos`, `red` (la red
  local y la de Tailscale), `local`, `tailscale`, una red `a.b.c.d/n`, o
  `nadie`. Si no, **se tira sin contestar** (tampoco hay RST a los puertos
  cerrados: desde fuera no se ve ni que el equipo está) y se apunta.
- **El ping**: de todos, de la red (de fábrica) o de nadie.
- **Cuando un programa se pone a escuchar** en un puerto sin regla, RED.BIN lo
  deja pendiente y `ESCUDO /VIGILAR` pregunta: «¿Dejar que un programa reciba
  conexiones?» (*Desde la red*, *Desde todos*, *No*). Lo bloqueado va al
  registro de Escudo.
- Las reglas, en `\HISPA\ESCUDO\CORTAFUE.INI` (`activo=`, `ping=`, `avisar=`,
  `regla=tcp 22 red`); RED.BIN las lee al arrancar y con la orden
  **`O_CORTAFUEGOS`** (28: leerlas otra vez; el informe, con las reglas, lo que
  escucha por TCP y por UDP, lo pendiente y lo último bloqueado; olvidar lo
  pendiente).
- **Sin `CORTAFUE.INI`**, lo de fábrica: SSH (apagado hasta que se enciende)
  desde la red local y Tailscale, como se usa ahora; ping desde la red.
- UDP: solo entra a un puerto que haya abierto un programa (ya lo hacía la
  pila); sale en la lista, sin reglas.
- La pestaña **Cortafuegos**: encendido, avisar, ping; lo que escucha, con su
  regla («[!] TCP 22 (SSH): escucha (tarea 7); desde la red local y
  Tailscale») y tres botones (*Desde la red y Tailscale*, *Desde cualquier
  sitio*, *Que no entre*); lo último bloqueado; «Apagar SSH». Y en la Consola,
  `ESCUDO /CORTAFUEGOS`.
- Probado en QEMU con el SSHD de verdad y una conexión desde fuera (hostfwd):
  con lo de fábrica entra; con `regla=tcp 22 nadie` no llega nada y se apunta;
  y en el escritorio, la pregunta deja la regla y RED.BIN la lee.

### La revisión de seguridad (21/11)

Una revisión (con ASan y un fuzzer) encontró, y se arregló:
- **FIRMAS.ESC con la cabecera mentirosa** (cuentas enormes, una tabla de
  bloques al revés): escribían fuera del montón. Ahora todo lo de la cabecera
  se mide contra lo que mide el archivo, la tabla de bloques tiene que crecer y
  cada bloque no pasa de 128 K, `crece()` no da la vuelta, y un `.ESC` que
  falla a medias **se deja entero** (no se queda contado a medias).
- **Bombas ZIP de miembros solapados** (3,6 MB bloqueaban horas): como mucho
  64 MB descomprimidos y 1.024 miembros por archivo revisado, y dos miembros
  que usan los mismos octetos, el segundo fuera.
- Paréntesis sin fin en una `.ldb` (la pila): como mucho 32; variantes de un
  patrón (84 K pedían 1,28 GB): como mucho 64; leer más allá de una línea; la
  suma con signo de un PE hostil (con 64 bits); los nombres de un ZIP con
  saltos de línea en el registro (se escapan); y un `.cvd` más viejo que lo
  publicado (aunque esté bien firmado) no se usa.
- **El cortafuegos** decide «local» o «Tailscale» por la interfaz por la que
  llegó el paquete (no por su IP de origen), y tira lo que llegue por la
  tarjeta con origen de una red del túnel. La ventana avisa de que «la red
  local», en una Wi-Fi pública, es también la de los demás.
La parte 26 de las pruebas pasa los casos de la revisión
(`escudo/prueba/casos/`) y 2.000 archivos estropeados al azar
(`escudo/prueba/fuzz.py`) con el motor compilado con ASan y UBSan
(`hacer.sh --asan`).

### La 0.8.6: lo que iba lento (22/11, rama escudo-rapido)

En la 0.8.5, en VirtualBox, «Revisar todo el equipo» tardó 504 s en 145
archivos (unos 4 KB/s), «Actualizar las firmas» dejaba la ventana parada, y en
el HP Mini (el sistema en una memoria USB) instalar la base de firmas parecía
colgado. La causa, en el núcleo y no en Escudo: **`fat.cas` leía y escribía
de sector en sector** (una orden al disco por cada 512 octetos: en QEMU es
barato, pero en VirtualBox y en una memoria USB de verdad cada orden cuesta
milisegundos) y **la memoria USB iba de 4 K en 4 K**. Arreglado (marcado
«(RÁPIDO)»):
- `fat.cas`: los sectores enteros y seguidos en el disco van de una vez, hasta
  64 K por orden, derechos al sitio de quien lee o escribe (sin pasar por el
  sector de trabajo); al escribir, el cluster de al lado se añade a la cadena
  si está libre, para que lo escrito quede seguido.
- `usbalm.cas`: 16 K por orden (4 páginas seguidas y alineadas a 16 K: un solo
  qTD en la EHCI, sin cruzar 64 K en la xHCI).
- `uordenes.cas`: COPY, de 32 K en 32 K.
- PAQUETES 1.3: con la suma del catálogo buena no se vuelve a leer el paquete
  entero para las sumas de cada archivo (se miran al copiarlo); el avance va
  también dentro de un paquete grande (cada 512 K); «Cancelar» (la ventana deja
  `C:\HISPA\PAQUETES\CANCELA.TXT`: PAQUETES para y lo cambiado se deshace con
  el diario; DESCARGAR, con `/CANCELA=`, también para); mira si cabe antes de
  traer nada de Internet (lo traído y lo instalado: en una memoria de 256 MB,
  la base y el mes son unos 95 MB) y lo dice claro; y lo traído a `BAJADAS`
  se borra al acabar (antes se quedaba: 47 MB).
- «Programas y actualizaciones»: el tanto por ciento dentro de un paquete y
  el botón «Cancelar (Esc)».
- Escudo 0.2.1: «Actualizar las firmas» ya no deja la ventana parada (la
  barra, lo que hace y «Cancelar»; si no se puede, dice lo último de
  PAQUETES, p. ej. que no cabe); carga primero lo del día y del mes y luego la
  base, y un `.ESC` que no deje 8 MB de memoria libres no se carga (queda lo
  más nuevo); el archivo que más ha tardado de una revisión va al registro
  (si pasa de 2 s); el aviso de un `AUTORUN.INF` en un CD (o lo que no se
  puede mover) tiene «Dejarlo» por omisión, con «A cuarentena» y «Borrarlo»
  apagados; y su explicación va en dos líneas.

En QEMU (la parte 26 de las pruebas lo mide):

| | 0.8.5 | 0.8.6 |
|---|---|---|
| Revisar 21 MB en la memoria USB (EHCI) | 105 s | 5 s |
| Copiar 21 MB dentro de la memoria USB | 343 s | 110 s (COPY de 4 K); 16 MB con COPY de 32 K, 24 s |
| Instalar escudo + escbase (21 MB) desde la memoria USB al disco IDE | 295 s | 41 s |
| Revisar 16 MB del disco IDE | 1,7-2,8 MB/s | 4,2 MB/s |
| «Revisar todo el equipo» en la ventana (disco y un CD de 301 archivos) | | 4,5 s |

### Lo que tarda

| | |
|---|---|
| El mismo motor en Linux, con las bases de verdad, programas de Windows | unos 20-25 MB/s |
| En QEMU sin KVM, con las bases de verdad, programas de Windows (64 MB de memoria) | unos 0,25 MB/s |
| Cargar las bases de verdad, en QEMU | de 5 a 12 s (según lo cargado que esté el VPS) |
| El mismo motor en Linux, 16 MB al azar con 20.000 patrones | de 85 a 200 MB/s |
| En QEMU sin KVM, al azar, leyendo del disco IDE | de 1 a 2,8 MB/s |

En QEMU, con un programa de Windows, el tiempo se va en las sumas (leer los
tramos del disco: un 40 %) y en las firmas que hay que leer y descomprimir
porque ha saltado un disparador (unas 25 por programa: otro 50 %); buscar los
disparadores en sí es poco (un 5 %). Para eso: los bloques del cuerpo son de
8 K, hay caché de 32 páginas de 4 K de los `.ESC` y de 4 bloques, y el núcleo
recuerda lo que hay seguido de cada archivo abierto (`fat.cas`, marcado
«(ESCUDO)»: ir hacia atrás en un archivo grande ya no recorre la cadena de la
FAT desde el principio). En un Pentium a 133 MHz, del orden de la mitad o la
tercera parte que en QEMU en este VPS: unos 0,1 MB/s en programas de Windows
y algo más en documentos; una memoria con 100 MB de programas, un cuarto de
hora; con documentos, bastante menos. En el Toshiba (Atom a 1,6 GHz), unas
diez veces más deprisa.

### Dónde está: el paquete «escudo»

`escudo/hacer.sh` (y `paquete.sh`, `tools/hpq.py` en OPCIONALES: «escudo» 0.2,
necesita base 0.8.3, red y tls): `\HISPA\ESCUDO.BIN`, `\HISPA\ESCUDO\LEEME.TXT`
y el acceso del menú (`ESCUDO.MNU`, `ESCUDO.ICP`). `nucleo32/actualiza.sh` lo
pone en el catálogo con el Navegador (y las firmas, con `ESCUDO_CVD=carpeta`).
En el núcleo (marcado «(ESCUDO)»): el escudo de la bandeja y `ESCUDO /VIGILAR`
al arrancar (`escritorio.cas`), sin llamadas nuevas; en el Navegador,
`ESCUDO /DESCARGA` al acabar cada descarga (`navega/descarga.c`); en
`WIN32.BIN`, `ESCUDO /ANTES`; y el cortafuegos, en `RED.BIN` (paquete «red»).

### Lo que falta

- Medirlo en un Pentium de verdad (y en el Toshiba); y que salten menos
  disparadores en los programas limpios (cada uno que salta es una firma que
  se lee y se descomprime).
- Más contenedores: RAR (de solo lectura) y los `.EXE` comprimidos con UPX;
  el interior de los PDF (sus streams con deflate).
- Reglas para UDP en el cortafuegos (de momento, solo entra lo que pide un
  programa); el nombre del programa que escucha (hoy, su tarea); y «redes de
  confianza» (que «la red» sea solo la de casa o la de la asociación, no
  cualquier Wi-Fi).
- Revisar en segundo plano (hoy la ventana revisa ella misma).
- Que `/DESCARGA` no cargue las firmas cada vez (unos 12 s en QEMU): que se lo
  pida al residente (`/VIGILAR`). `/ANTES` ya recuerda lo revisado.

## 14 octies. El Wi-Fi (WIFI.BIN)

*21/11/2026* (rama `pentium-wifi`). Carlos quería el Wi-Fi en su HP Mini 5103
con Hispa-Pentium, como ya va en Hispa-486 (docs/WIFI.md: el HP Mini con su
Broadcom y el Toshiba NB250 con su Atheros AR9285, conectados por WPA2 de
verdad). Es **el mismo núcleo Wi-Fi de Hispa-486**, sin reescribir: `wifi/`
entero (la gestión 802.11 y WPA2 propias; `brcmsmac` y `bcma` de Linux para
las Broadcom BCM43224/43225 y, desde el 24/11, la BCM4313; `ath9k` de Linux para
las Atheros AR9285, AR9280, AR9287 y su familia; la radio de mentira de las pruebas), compilado como
programa del anillo 3 con `-DHL_PENTIUM`, como `TLS.BIN` con BearSSL.

| | |
|---|---|
| ![La ventana del Wi-Fi, sin conectar](pentium/wifi-redes.png) | ![Conectada por WPA2, con la IP de DHCP](pentium/wifi-conectada.png) |

### Cómo se usa

- **El icono de la red** de la bandeja, con una tarjeta Wi-Fi y la red sin ir
  por un cable conectado, son **cuatro rayitas de alto creciente** (lo dice la
  forma, no solo el color): llenas (blancas), las de la señal, de 1 a 4; las
  demás, huecas. Conectando: las cuatro huecas. Sin conectar: huecas y con un
  **aspa** arriba a la izquierda. Con la red por el cable, el icono de siempre.
- **Un clic** abre **la ventana del Wi-Fi** (`REDWIFI.BIN`, `uredwifi.cas`, con
  los controles de `controles.cas`): arriba, cómo está («Conectado a «red»» con
  la señal en rayitas, el canal y la IP; «Preparando la clave...»,
  «Conectando...», o por qué no conecta); **las redes a la vista**, la de más
  señal arriba, cada una con su señal en rayitas, un **candado** si pide
  contraseña, los dBm, la seguridad («WPA2», «abierta», «WPA (no admitida)»...)
  y «conectada» o «recordada»; el campo **Contraseña** (con asteriscos), la
  casillas **«Conectar automáticamente»** y **«Recordar la red»** (quitada, la
  red no se guarda: la contraseña se escribe cada vez), **Buscar**, **Conectar** (o dos clics,
  o Intro), **Desconectar** y **Olvidar**; y **«Usar: Automático / Cable /
  Wi-Fi»** (el elegido, verde y subrayado).
- **Configuración** tiene la misma fila, **«Red: Automático, Cable, Wi-Fi»**
  (desde la 0.8.7, en el Panel de control > Red y Wi-Fi: «Por dónde va la red»).
- Las redes conectadas se **recuerdan** y el equipo **se conecta solo** a la
  mejor que se vea (si se pierde, vuelve a buscarla cada 5 segundos). Tras
  conectar, la IP la pide `RED.BIN` por DHCP, como con el cable: `IPCONFIG`,
  `PING`, `DESCARGAR`, el Navegador... van igual.
- En la Consola, lo mismo en texto: `REDWIFI /REDES`, `REDWIFI /CONECTAR red
  [/AUTO] [/ABIERTA] [/NORECORDAR]` (la red por su nombre, entre comillas si
  lleva espacios, o por su número en la lista; **la contraseña la pregunta**,
  con asteriscos: no va en la orden, para que no quede en ninguna lista de
  tareas), `/ESTADO`, `/DESCONECTAR`, `/OLVIDAR red`, `/REGISTRO` y `/USAR
  AUTO|CABLE|WIFI`.

**Cable, Wi-Fi o Automático** (`Preferir=` en `RED.INI`, como en Hispa-486,
docs/RED.md «Cable o Wi-Fi»): con **Automático** (lo de siempre), la red va por
el cable si tiene enlace y, si no, por el Wi-Fi; al enchufar o quitar el cable
cambia sola (se mira cada cuarto de segundo) y pide la IP otra vez. **Wi-Fi**:
por el Wi-Fi aunque haya cable. **Cable**: `WIFI.BIN` ni se pone en marcha (y
si lo estaba, se para). Al contrario que en Hispa-486, **no hace falta
reiniciar** para cambiar.

Lo que admite es lo de Hispa-486: redes abiertas y **WPA2-Personal con AES**;
2,4 GHz, 802.11b/g. No: WEP, WPA (TKIP), WPA2-Empresa, WPA3. La BCM4313, en
pruebas: abajo, «La BCM4313».

### Cómo está hecho

```
  REDWIFI.BIN (la ventana)        IPCONFIG, PING, el Navegador...
        │ llamada 100                    │ llamada 90
        ▼                                ▼
  WIFI.BIN (anillo 3, C)  ── la 90: O_WIFI_CAMBIO ──►  RED.BIN (anillo 3, Castel)
     servicio.c   el bucle, la memoria,     las tramas Ethernet que llegan;   rwifi.cas: la tarjeta T_WIFI
                  WIFI.INI, conectarse      de vuelta, las que salen          (rtarjeta.cas, ured.cas)
     wifi/        w80211, wpa, brcmsmac,
                  bcma, ath9k (Hispa-486)
        │ IOPL 3 (PCI), 94 (DMA), 95 (registros), 96 (el icono)
        ▼
  la tarjeta (Broadcom, con BCM43XX.FW; o Atheros)
```

**El servicio** (`castel/nucleo32/wifi/servicio.c`) hace lo que en Hispa-486
hacían el residente (`drivers/hspwifi.asm`) y `wifi/nucleo/nucleo.c`:

- Se apunta con la **91** (solo un programa que se llame `WIFI.BIN`): el núcleo
  le da **IOPL 3** (los puertos: la configuración PCI, con las interrupciones
  cerradas entre `CF8h` y `CFCh`, porque `RED.BIN` y el núcleo también la usan).
- Pide con la **94 un bloque de 2 MB de memoria física seguida** (para
  `WIFI.BIN` la 94 da hasta 1.024 páginas; a `RED.BIN`, 16) y en él pone **el
  montón del controlador**: los anillos de DMA y los paquetes de brcmsmac y
  ath9k salen de ahí, así que la dirección física de cualquier cosa del montón
  es una suma. En Hispa-486 el núcleo Wi-Fi corría sin paginación con una base
  (`hl_virt` y `hl_fis` restaban o sumaban `hl_base`); aquí `hl_virt` y
  `hl_fis` son dos funciones de `servicio.c`. Es el único cambio en
  `wifi/compat/`, marcado `(PENTIUM)`, junto con el reloj y el PCI: con
  `HL_PENTIUM` sin definir, `base.c` da el mismo código que antes (comprobado:
  el mismo `.text`). Los **registros** de la tarjeta, a la vista con la **95**
  (`pci_iomap` e `ioremap`).
- El **TSC** se mide con los tics del núcleo (200 ms), no con el 8254: el
  reloj reparte el procesador y una espera medida a mano se alargaría.
- Arranca en los **tres pasos** de Hispa-486 (buscar la tarjeta; despertarla y
  montar el controlador, con el microcódigo de `BCM43XX.FW` y `BCM43XXH.FW`;
  encender la radio), y lo apunta en **`WIFI.LOG`** (en `\HISPA`, o en la raíz
  de la memoria USB), que mientras arranca **se escribe y se cierra en cada
  línea**: si algo se cuelga, lo último del archivo es lo último que se hizo.
  Cada línea va también al puerto serie (`wifi: ...`, lo que leen las pruebas).
- **Para `RED.BIN` es una tarjeta**: en cada vuelta de su bucle le manda la
  orden `O_WIFI_CAMBIO` (la llamada 90, como un programa) con las tramas
  Ethernet que han llegado por la radio (ya descifradas y pasadas de 802.11 a
  Ethernet por `w80211.c`), el enlace («asociada y con las claves puestas») y
  la señal; la respuesta trae las que hay que enviar. Si no hay nada que hacer,
  espera un tic en la 92. Y `RED.BIN` le dice ahí si se ha elegido el cable
  (entonces se para).
- Atiende a la ventana por la **llamada 100** (`pedir` de `red.cas` con un
  tercer destino, como la 99 del TLS): `WO_ESTADO`, `WO_BUSCAR`, `WO_REDES`,
  `WO_CONECTAR` (la contraseña se convierte en la clave de WPA2 —PBKDF2, 4.096
  vueltas— **a trozos**, sin parar el servicio; la contraseña se borra de la
  memoria en cuanto se usa), `WO_DESCONECTAR`, `WO_OLVIDAR`, `WO_AUTO` y
  `WO_REGISTRO` (los números, en `wifi/wifi.h`).
- **`WIFI.INI`**: una línea por red, `Red=1,<el nombre en hexadecimal>,2:<la
  clave>`, con un comentario delante con el nombre a la vista. **No se guarda
  la contraseña**: se guarda la clave ya preparada (la PMK, que solo vale para
  esa red), **cifrada (AES-128 en modo contador) y firmada (HMAC-SHA1)** con
  dos llaves sacadas de la de este equipo (`WIFI.LLV`, 16 octetos hechos al
  azar la primera vez): una clave cambiada en el archivo no se usa. **Esto es
  una ofuscación, no una protección de verdad**: la llave está en el mismo
  disco, así que protege de quien vea solo `WIFI.INI` (una copia, una foto),
  no de quien tenga el disco entero; y lo dice el propio archivo. Para no
  guardar nada, «Recordar la red» quitado (o `/NORECORDAR`). Una red nueva se
  recuerda **cuando conecta**: con la contraseña mal, ni se recuerda ni se
  insiste. (Los `WIFI.INI` del formato del principio, AES por bloques sin
  firma, se leen y se guardan en el nuevo.)
- **(WIFIMEM, 01/12/2026) Las redes no se pierden.** El Acer One 10 («hay que
  escribir la contraseña en cada actualización»): reiniciar y PAQUETES
  ACTUALIZA ya las conservaban (`C:\HISPA\WIFI.INI`); lo que las borraba era
  **INSTALAR**, que en cada versión de prueba se instalaba encima (formatea).
  Ahora: INSTALAR, antes de escribir, lee del sistema de antes del mismo
  disco (la unidad con `\HISPA`) `WIFI.INI` con `WIFI.LLV` (y `BT.INI` con
  `BT.LLV`), por pares y tal cual, y los pone en el `\HISPA` nuevo; si no
  hay, los de la memoria USB de arranque (`X:\`, los de su escritorio); lo
  dice en «Todo listo» («Se guardan: las redes Wi-Fi recordadas»). Son
  **del equipo** (`regla_propia` de `permisos.cas`): ni PAQUETES (ni con el
  catálogo firmado) ni INSTALAR los escriben por el sistema de archivos, y
  `hpq.py` no hace paquetes con ellos (ni con `USUARIOS.TXT`, `AZAR.SEM` o
  `HISPA.INI`). WIFI.BIN guarda en `WIFI.NUE` y luego le cambia el nombre
  (cortado a mitad: se usa `WIFI.NUE`); no rehace `WIFI.LLV` si está pero no
  se puede leer, ni escribe `WIFI.INI` si la llave nueva no ha quedado en el
  disco (un `WIFI.INI` sin su llave no se puede leer nunca). Pruebas: la
  parte 70 (`SOLO=wifimem`) y la 07 («instalar otra vez encima»).
- **Una red se elige por el nombre Y la seguridad** (revisión de seguridad,
  21/11): una red **abierta** que se llame como una **WPA2 recordada** (una
  falsa, para que el equipo se conecte a ella) **no se usa nunca**: ni al
  conectarse solo, ni pidiéndola (dice que puede ser falsa: para usarla, hay
  que olvidar antes la recordada), ni rebaja la recordada a abierta; la
  ventana enseña las dos por separado (la abierta, sin candado). Y en
  `w80211.c` (también para Hispa-486): con contraseña se elige el punto de
  acceso WPA2 aunque la abierta se oiga mejor. En `wpa.c`: un mensaje del
  acuerdo de claves **con el MIC mal se ignora** (cualquiera puede mandarlo)
  en vez de cortar y culpar a la contraseña; si el acuerdo no acaba y han
  llegado así, se dice eso (fallo `W_F_ACUERDO`); y **la misma clave de grupo
  otra vez no se vuelve a poner** ni vuelve su contador a cero (la variante
  de «KRACK» contra la clave de grupo); la nueva se pone con el contador que
  trae el mensaje (Key RSC).
- **Las claves se renuevan** (24/11, rama `wpa-renueva`; las descargas largas
  del HP Mini se cortaban a mitad: el punto de acceso pedía renovar la clave
  por pares, no se le contestaba y a los pocos segundos nos echaba). En
  `wpa.c`: un **paso 1 con las claves ya puestas** es una renovación: SNonce
  nuevo (el mismo solo si el punto de acceso repite el mismo paso 1), la PTK
  nueva aparte (la «TPTK») y lo de ahora sigue valiendo; el 2 va cifrado con
  la clave de ahora; el paso 3 se comprueba con la TPTK y, al ponerla, la de
  antes **se guarda** con sus contadores: el paso 4 sale cifrado con ella (el
  punto de acceso no pone la nueva hasta recibirlo) y las tramas que ya venían
  con ella se siguen aceptando (se prueba la nueva y, si no cuadra, la vieja:
  las dos llevan el KeyID 0) hasta que llega una con la nueva o pasan 10 s
  (`W_T_VIEJA`); la nueva empieza con los **números de paquete a cero** (los
  de envío y la ventana de repetidas), como manda 802.11i. Si se pierde
  nuestro 4, el punto de acceso repite el 3 (aún con la vieja) y se le
  repite el 4 sin volver a poner nada (KRACK). **La de grupo**, por KeyID: se
  guardan la de ahora y la de antes (el punto de acceso pasa del 1 al 2 y
  sigue con la de antes hasta que contestamos), con su contador cada una; un
  tercer KeyID quita la más vieja; el KeyID 0 no vale. En `w80211.c`: si el
  punto de acceso **nos echa estando conectados**, se vuelve a conectar a los
  0,3 s al mismo punto de acceso sin buscar antes (unos 2 s menos; si no sale,
  como siempre), para que `DESCARGA` siga con su «Range». En `WIFI.LOG`, una
  línea por renovación, sin claves ni nonces («WPA2: clave por pares renovada
  (n.º 3)», «WPA2: clave de grupo renovada (n.º 2, KeyID 1)»), escrita en el
  momento; las cuentas siguen tras reconectar. Las tarjetas que cifran ellas
  (la Intel 7265: `ADD_STA_KEY`) reciben las claves por `radio->clave`, después
  de mandar el 4: la de pares alternando las posiciones 0 y 1 del firmware
  (la vieja se quita después, como mac80211), las de grupo en la 2 + KeyID;
  la Broadcom y la Atheros no lo necesitan (CCMP va por programa). La radio
  simulada (`WifiSimulada=SI`, `CHIP` y `GEMELA`) renueva la de pares cada
  6 s y la de grupo cada 9 s, así que todas las pruebas con ella pasan por
  ahí.
- Le dice al núcleo con la **96** cómo está (sin tarjeta, sin conectar,
  conectando, conectada), **las barras** (de 1 a 4: -55, -67 y -75 dBm, las de
  `WIFI REDES` de Hispa-486) y su tarjeta PCI: si el servicio se acaba (o lo
  acaban), el núcleo **le apaga el DMA** y le quita los registros de la vista,
  como a `RED.BIN`; y el **Administrador de dispositivos** dice que la tarjeta
  Wi-Fi la lleva `WIFI.BIN` («Wi-Fi: conectada (señal -47 dBm); la red va por
  ella»).

**`RED.BIN`** (`rwifi.cas`, y lo marcado `(WIFI)` en `rtarjeta.cas`,
`ured.cas` y `rbase.cas`): al arrancar lee `RED.INI` y, si hay en el PCI una de
las tarjetas que lleva `WIFI.BIN` y no se ha elegido el cable, lo pone en
marcha (`lanzar_suelto`), antes de la tarjeta del cable. La tarjeta Wi-Fi es
`T_WIFI`: `enviar_trama` la deja en una cola de 24 tramas que se lleva
`WIFI.BIN` en su vuelta, `hay_enlace` es el enlace que dijo, la velocidad, 54
Mbit/s. **Cambiar de tarjeta** (cable ↔ Wi-Fi) es como quitar el cable de una
y enchufarlo en la otra: se corta lo que había (DHCP, ARP, las conexiones TCP
con `SIN_CABLE`), pasan a usarse la MAC y el nombre de la otra y, con su
enlace, se pide la IP otra vez. Mientras se va por el Wi-Fi, la tarjeta del
cable se sigue atendiendo (su interrupción vista y lo que le llega, tirado)
para saber si tiene enlace.

**El núcleo** (marcado `(WIFI)`): en `red.cas`, el tercer servicio (la 91 por
su nombre, la 92 y la 93 con su destino, la vista de la 94 y la 95 de cada
servicio por separado, la 96 de `WIFI.BIN`, la 100, y al acabar: el DMA
apagado y `SIN_WIFI` a los que esperaban), `pedir_preferencia` (Configuración:
un aviso a `RED.BIN`, `AVISO_PREFERIR`, que lo guarda en `RED.INI`) y lo que
dice `RED.BIN` en su 96 (el bit 9: va por el Wi-Fi; los 12 y 13: lo que se
prefiere); en `usuario.cas`, la 100; en `escritorio.cas`, el icono, el clic y
la fila de Configuración; en `dispositivos.cas`, la tarjeta Wi-Fi.

### El paquete «wifi»

Es un paquete **del sistema** (`tools/hpq.py`, 0.8.5: va en la memoria USB y en
el CD y se instala; necesita `base` y `red` 0.8.5, que suben con él): `WIFI.BIN`,
`REDWIFI.BIN`, `WIFI.TXT` (lo que es y las licencias, con la GPL-2.0 entera
detrás) y **el microcódigo de Broadcom** con su licencia (`BCM43XX.FW`,
`BCM43XXH.FW`, `BCM43XX.TXT`), aparte del programa y tal cual, como en
Hispa-486 (docs/WIFI.md, «El microcódigo»: se puede repartir completo y sin
modificar, con la licencia; no es software libre). **Licencias**: lo nuestro,
GPL-2.0 o posterior; brcmsmac, brcmutil y ath9k, ISC; bcma y cordic, GPL-2.0
«solo versión 2»: `WIFI.BIN` entero se reparte bajo la GPL-2.0 (wifi/LEEME.md).

| | |
|---|---|
| `WIFI.BIN` | 560 K en el disco (brcmsmac, bcma y ath9k con la gestión y WPA2) y 250 K de variables (el registro de 96 K, las colas) |
| Memoria de DMA | 2 MB seguidos (el montón: con la BCM43224, unos 320 K usados) |
| `REDWIFI.BIN` | 24 K |

### Probarlo

Sin tarjeta Wi-Fi en QEMU: `RED.INI` con **`WifiSimulada=SI`** y `WIFI.BIN`
usa la radio de mentira de `wifi/nucleo/sim.c` (una red «HispaPrueba», WPA2 con
«clave de prueba», y detrás DHCP, ARP y eco en 192.168.77.1; y otras dos, una
abierta y una WPA antigua). Con **`WifiSimulada=CHIP`** se pone en marcha
aunque no haya tarjeta en el PCI: es para **`WIFISIM.BIN`** (`wifi/hacer.sh
SALIDA chip`), que lleva dentro el modelo de la BCM43224 de
`tests/wifi/tarjeta_sim.c`; así se prueban **brcmsmac y bcma de verdad en el
anillo 3** (la SPROM, el microcódigo leído del disco, los anillos de DMA en la
memoria de la 94, WPA2, DHCP y PING):

```
castel/nucleo32/disco.sh /tmp/d.img 16 red wifisim
MEMORIA=64 DISCO=/tmp/d.img ARRANQUE=ordenes castel/nucleo32/probar.sh "" "redwifi /redes" ":pausa 2" \
  "redwifi /conectar HispaPrueba" "clave de prueba" ":pausa 2" "ping 192.168.77.1"
```

`castel/pruebas.sh`, parte 27 (`SOLO=wifi`): en el anfitrión, las normas y la
gestión de Hispa-486 (`build/prueba_wifi`: SHA-1, HMAC, PBKDF2, la PMK, PRF,
AES, el envoltorio de claves y CCMP con el vector de IEEE 802.11; y lo de la
revisión de seguridad: el MIC falso ignorado, la clave de grupo repetida sin
reinstalar, la WPA2 elegida con una abierta falsa al lado; y las renovaciones:
la de pares con una trama con la vieja justo tras el paso 4, que se acepta, y
otra después de una con la nueva, que no; el paso 4 perdido; los KeyID de la
de grupo; y una descarga de 25 MB con la de pares renovándose cada 2 s, la de
grupo cada 3 s y una expulsión a mitad, que llega entera y en orden) y brcmsmac contra
el modelo (`build/chip_sim`); con la radio de mentira y sin cable: buscar, la
contraseña preguntada con asteriscos (y en ningún sitio escrita), la
equivocada, conectar, DHCP, IPCONFIG y PING por `RED.BIN`, `WIFI.INI` sin la
contraseña (y uno cambiado a mano, que no se usa) y, al arrancar otra vez,
conectarse solo; con una red abierta falsa con el mismo nombre
(`WifiSimulada=GEMELA`): conecta a la WPA2, la lista enseña las dos, la
abierta no se usa ni rebaja la recordada, y al arrancar otra vez, a la WPA2; con la e1000: Automático (el cable), Wi-Fi (la IP otra vez y el PING por
el Wi-Fi) y Cable (`WIFI.BIN` se para y `RED.INI` lo guarda; al arrancar, ni
se pone en marcha); `WIFISIM.BIN`; y el escritorio: el icono (las rayitas
huecas con el aspa, y llenas al conectar), la ventana (la lista, la contraseña
con asteriscos, conectar) y la fila «Red» de Configuración.

**En el HP Mini** (sin probar todavía en la tarjeta de verdad desde
Hispa-Pentium; en Hispa-486 sí va): la imagen
`Pruebas/Pendientes/HP-Mini-5103/Pentium-WiFi/hispa-pentium-usb-wifi-hp-mini.zip`
con su `LEEME.TXT`: arrancar de la memoria, conectar a su Wi-Fi desde el
icono, `PING` y Google en el Navegador; si falla, `X:\WIFI.LOG`.

### El Wi-Fi de Intel (radio_iwl.c, 23/11; marcado «(INTEL)»)

Las Wi-Fi de Intel son las más comunes en los portátiles, y las de Carlos lo
son: el **ASUS GL553VD** lleva una **Wireless-AC 7265** (`8086:095A`, en
02:00.0), el **Monovate 14.1** (i3-1115G4, Tiger Lake) una CNVi con el
Bluetooth `8087:0AAA` (una 9560/9462, «Jefferson Peak») y el **ThinkPad E14
Gen 5** una CNVi con el Bluetooth `8087:0026` (una AX201). No hay controlador
de Linux que se pueda pasar como `brcmsmac` o `ath9k`: iwlwifi es enorme y
depende de mac80211. Así que es **un controlador nuevo**, escrito aquí
(`wifi/nucleo/radio_iwl.c`), que hace lo que hace iwlwifi con el firmware de
Intel, que es quien hace casi todo (iwlwifi es GPL-2.0/BSD; de allí solo se
han tomado los hechos —los números de los registros, los bits, la forma y el
orden de las órdenes—, cada paso con la función de Linux 6.6 de la que sale;
ni una línea de su código).

**Etapa 1 (hecha): la 7265 encuentra las redes.**

- **La tarjeta**: `iwl_reconoce` (las 7265, 3165 y 3168, y, para decirlo en
  `WIFI.LOG`, las 7260/3160, 8260/8265, las 9000 y las CNVi de Cannon Lake a
  Meteor Lake con su plataforma); `CSR_HW_REV` dice si es una **7265D** (tipo
  210h: `iwlwifi-7265D-29.ucode`) o una 7265 sin «D» (`iwlwifi-7265-17`).
  `RED.BIN` pone en marcha `WIFI.BIN` con cualquier Intel de la clase 0280h.
- **El firmware** (`wifi/nucleo/iwl_fw.c`, `iwl_fw.h`): su cabecera y sus TLV;
  las secciones de las imágenes INIT y RT (con el separador de la CPU2 y la
  memoria paginada), `PHY_SKU`, `DEF_CALIB`, las capacidades y las versiones
  de las órdenes. Desconfía de todo el archivo (largos, tablas llenas).
- **El transporte PCIe «gen1»** (el de la familia 7000): despertarla
  (`prepare_card_hw`, `apm_init` con lo de APMG, `nic_config` con el PHY_SKU),
  el «NIC access» pedido una vez y guardado (se sondea: sin ahorro de
  energía), la cola de recepción (256 RBD con 64 búferes de 4 K de verdad: la
  ranura *s* usa el *s* mod 64, y el puntero de escritura, de 8 en 8, nunca
  deja a la tarjeta dos ranuras con el mismo), la cola de órdenes (la 0, en el
  FIFO 7, por DQA: TFD de 128 octetos, el primer TB con una copia de los
  primeros 20 octetos, cabecera «ancha» de 8 octetos) y la carga del firmware
  por el canal de servicio del FH, en trozos de 32 K, con `LMPM_CHICK` en la
  zona extendida (40000h-57FFFh); al soltar la CPU, el ALIVE (con la base del
  planificador) y el planificador (SCD) en marcha.
- **MVM**: con la imagen **INIT**, BT_CONFIG, la MAC del NVM (sección 0,
  octeto 2Ah, de dos en dos al revés), los canales del NVM (sección 1),
  TX_ANT, PHY_CONFIGURATION con su calibración y guardar el **PHY DB** hasta
  INIT_COMPLETE; se para la tarjeta y, con la **RT**, se le devuelve el PHY DB
  (CFG, NCH, PAPD, TXP), TX_ANT, PHY_CONFIGURATION, BT_CONFIG, **DQA_ENABLE**,
  la **estación auxiliar** (la 1, con su cola 1 en el FIFO 5: la de los
  sondeos del escaneo), el contexto PHY 0, POWER_TABLE sin ahorro y el país
  por **LAR** (`MCC_UPDATE` «ZZ»: sin él el firmware no escanea), que dice qué
  canales valen.
- **El escaneo**: este firmware no tiene el escaneo UMAC, así que es la orden
  **LMAC** (`SCAN_OFFLOAD_REQUEST`, 1.772 octetos): los canales de 2,4 GHz que
  valen, activo con el SSID comodín, la plantilla del «probe request» con
  nuestra MAC y las velocidades. Cada baliza llega en dos paquetes: 0xC0 (el
  PHY: el canal y la energía de las dos antenas; la señal es la mejor) y 0xC1
  (la trama, con su estado: CRC bien). Van a `w80211.c` como las de las otras
  tarjetas, con su canal de verdad (`barre_sola` en `struct radio`: es el
  firmware quien salta de canal). La ventana del Wi-Fi y `REDWIFI /REDES`
  las enseñan igual.
- **El firmware de Intel no es libre** (su licencia deja repartirlo sin
  cambios, pero no es software libre): **no está en el repositorio ni en las
  imágenes ni en el paquete «wifi»**. `WIFI.BIN` lo busca, con el nombre de
  linux-firmware, en **`\HISPA\FIRMWARE\`** (o `\FIRMWARE\` en la raíz de
  la memoria USB; el sistema de archivos abre por nombre largo) y, si no está,
  lo dice en `WIFI.LOG` con el nombre y de dónde bajarlo
  (<https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/intel/iwlwifi>).
  `tools/firmware_intel.sh CARPETA` lo baja con su licencia
  (`LICENCE.iwlwifi_firmware`) a `CARPETA/FIRMWARE/`. **El plan para el
  paquete**: un paquete aparte, «fw-intel», del tipo de los opcionales, que
  no se hace en el repositorio sino al publicar (con ese guion, desde
  linux-firmware, con la licencia dentro) y se ofrece en «Programas y
  actualizaciones» con su licencia a la vista; el sistema no lo instala solo.
- **Memoria**: el firmware (1 MB) se lee al montón de 2 MB de `WIFI.BIN`; las
  colas, unos 420 K más.

**Probarlo sin la tarjeta** (`castel/pruebas.sh`, parte 54, `SOLO=intel`):
`build/iwl_analiza` prueba el lector con firmwares hechos a mano (cortados,
sin magia, con largos que se salen, demasiadas secciones) y, con un archivo,
dice lo que trae; `build/iwl_modelo` corre el controlador entero contra un
**modelo de la 7265D** (`tests/wifi/iwl_modelo.c`: sus registros, HBUS, el
canal de servicio, las colas por DMA y lo que haría el firmware: ALIVE, NVM,
el PHY DB, las respuestas y un escaneo con tres redes), que comprueba el
firmware octeto a octeto en su sitio, el «NIC access», las cabeceras, el
orden de las órdenes y el puntero de recepción, y al final la lista de
`w80211.c` (17 comprobaciones con el firmware de mentira; 31 si además va el de verdad,
`IWL_FW=iwlwifi-7265D-29.ucode`, bajado aparte). En QEMU no hay ninguna
Intel Wi-Fi: se prueba que con la e1000 (de Intel, pero de cable) `WIFI.BIN`
no se pone en marcha. **Lo que solo se verá en el ASUS**: todo lo de la
tarjeta de verdad. Lo que la especificación deja SIN CONFIRMAR, y es lo
primero que mirar en `WIFI.LOG` si no salen redes: si el escaneo LMAC va sin
un `MAC_CONTEXT` (Linux siempre tiene una interfaz antes de escanear), el
tamaño del ALIVE (0x44 o 0x74) y si EBS a cero vale.

**Etapa 2: conectarse (la 7265).** Lo que hace falta, con sus órdenes (todas
del grupo 1): `MAC_CONTEXT_CMD` (28h, una estación, `FW_MAC_TYPE_BSS_STA`),
`BINDING_CONTEXT_CMD` (2Bh), `TIME_QUOTA_CMD` (2Ch), `ADD_STA` del punto de
acceso (la 0), las colas de gestión y datos con `SCD_QUEUE_CFG`,
`TIME_EVENT_CMD` (29h) para que el firmware se quede en el canal durante la
autenticación y la asociación, `TX_CMD` (1Ch, con la tabla del planificador
de cada cola de datos al día) y `LQ_CMD` (4Eh, la tabla de velocidades: este
firmware no la hace solo). Y **WPA2**: el acuerdo de 4 pasos es el de
`wpa.c`, como hoy; el cifrado CCMP **lo hace la tarjeta** (`ADD_STA_KEY`,
17h, y `sec_ctl` CCM en `TX_CMD`; el PN lo pone y lo comprueba el
controlador), así que `wpa.c` solo da las claves. Con eso, `struct radio`
`enviar` deja de ser «aún no».

**Etapa 3: la 9560 del Monovate (CNVi, Tiger Lake).** Ojo: en Tiger Lake la
CNVi es `8086:A0F0` y **no** es de la familia 9000 sino de la **22000
(«QuZ»)**, con transporte **gen2**: la radio JF (la 9560) usa
`iwlwifi-QuZ-a0-jf-b0-NN.ucode`, la HR (la AX201) `iwlwifi-QuZ-a0-hr-b0-NN`;
lo dice `CSR_HW_RF_ID` (el Bluetooth `8087:0AAA` es USB y no lo dice). Gen2:
TFD de 256 octetos con TB de 64 bits, colas que se piden al firmware, la
recepción multicola (RFH) y el arranque por el **«context info»**: una
estructura en la memoria con las colas y la lista de las secciones del
firmware copiadas a la memoria (no por el canal de servicio), cuya dirección
se escribe en `CSR_CTXT_INFO_BA` antes de `UREG_CPU_INIT_RUN`; firmware
unificado (sin INIT aparte), escaneo **UMAC** (`SCAN_CFG_CMD` y
`SCAN_REQ_UMAC` con la versión que dice el TLV 48) y la MAC de los registros
`CSR` (no del NVM). Las 9560 de Cannon/Coffee Lake (`9DF0`, `A370`) sí son de
la 9000: transmisión gen1 (lo de ahora), recepción RFH y carga «estilo 8000»
(secciones seguras, CPU1 y CPU2, `FH_UCODE_LOAD_STATUS`, la memoria
paginada).

**Etapa 4: la AX201/AX211 del ThinkPad E14 Gen 5** (Raptor Lake: CNVi
`8086:51F0`/`7A70`…, familia AX210, «So», **gen3**): el context info gen3
con el IML (TLV 52) y el **PNVM** (`iwlwifi-so-a0-gf-a0.pnvm` /
`…-hr-b0`), que se carga tras el ALIVE. Es el mismo trabajo que la etapa 3
más el PNVM: primero la 3.

### La BCM4313 (el PHY LCN; 24/11, rama `wifi-bcm4313`, marcado «(BCM4313)»)

La **Broadcom BCM4313** (PCI `14E4:4727`; chip `0x4313` rev. 1, núcleo 802.11
rev. 24, **PHY LCN** rev. 1 con la radio **2064**; 802.11b/g/n, 1x1, solo
2,4 GHz) es la del otro HP Mini de la asociación. `WIFI.BIN` ya la encontraba
(`ids_brcm`), pero brcmsmac paraba al montar: faltaba su PHY.

- **Lo portado**: `phy_lcn.c` (5.151 líneas: la puesta en marcha de la radio
  2064 y su PLL, la RCAL, el cambio de canal 1 a 14 con su VCO, las
  calibraciones de TX IQ/LO y de RX IQ, la estimación de IQ, el control de
  potencia por temperatura o por TSSI, el sensor de temperatura y de
  tensión) y `phytbl_lcn.c` (3.170: las tablas) de **Linux 5.10** (etiqueta
  `v5.10`), **sin tocar**, con su aviso «Copyright (c) 2010 Broadcom
  Corporation» y la licencia **ISC** (como el resto de brcmsmac: compatible
  con la GPL-2.0; wifi/LEEME.md y WIFI.TXT lo dicen). `phy_qmath.c` y
  `phy_cmn.c` (lo común) ya estaban. En `wifi/nucleo/radio_brcm.c` se
  quitan las funciones vacías que hacían de PHY LCN. Ocupa unos 42 KB más
  en `WIFI.BIN` (y en `HSPWIFI.BIN` de Hispa-486, que la lleva igual).
- **El microcódigo**: nada nuevo. `BCM43XX.FW` (el `brcm/bcm43xx-0.fw` de
  linux-firmware que ya iba) lleva también las variantes de la LCN
  (`d11lcn0/1/2initvals24`, `d11lcn0/1/2bsinitvals24` y el microcódigo
  `bcm43xx_24_lcn`), y `ucode_loader.c` las carga siempre; `main.c` elige
  la LCN con el núcleo rev. 24. Misma licencia (repartible tal cual).
- **La antena y el Bluetooth**: lo que hace Linux, que lo decide la SPROM de
  la tarjeta: con `BFL_FEM` (amplificador de fuera, ePA) y `BFL_FEM_BT` (la
  antena compartida con el Bluetooth) se carga una u otra tabla de
  conmutación (`dot11lcn_sw_ctrl_tbl_4313`, `_epa`, `_bt_ipa`, `_bt_epa`,
  `_bt_epa_p250`), y `main.c` pone lo suyo (`ai_epa_4313war`, `MHF4_EXTPA`
  o `MHF5_4313_GPIOCTRL`). Hispa-DOS no tiene Bluetooth: como en Linux sin
  él, la tabla es la que diga la SPROM. `WIFI.LOG` dice cuál ha salido.
- **La potencia**: brcmsmac sobre bcma (Linux 5.10) no lee `tempsense_option`
  de la SPROM; con la LCN rev. 1 eso deja el **control por temperatura**
  (no el lazo cerrado por TSSI). Igual aquí.
- **`WIFI.LOG`**, al encender (solo mira, no mide): `PHY LCN rev. 1, radio
  2064 rev. N; amplificador de dentro (iPA)/de fuera (ePA); sin Bluetooth al
  lado / la SPROM dice que comparte la antena con el Bluetooth; tabla de la
  antena: …`, el modo de la potencia, el índice de potencia, el cristal y
  lo que han dado las calibraciones (TX IQ a/b, LO, RX IQ a0/b0).
- **El modelo** (`tests/wifi/tarjeta_sim.c` con `tsim_4313`): el mínimo para
  la 4313: el PCI `14E4:4727`, los núcleos (ChipCommon rev. 36, 802.11 rev.
  24, PCIe rev. 17), el chip `0x4313` encapsulado 8, una sola banda, la SPROM
  1x1 (sin indicadores; o, con `4313bt`, ePA y Bluetooth), el PHY LCN rev. 1,
  la radio 2064 (por `3D8h`/`3DAh`, como en los núcleos rev. 24, leída en
  «dirección | 0x200»), lo que se escribe al PHY con `write_phy_reg` (32 bits
  por `3FCh`) y los bits de «hecho» de las esperas (RCAL, IQ/LO, estimación
  de IQ, temperatura). **El modelo oye y emite en el canal que programa el
  PHY LCN** (lo saca de `657h`, el `ptcentreTs20` del canal): si el cambio
  de canal no llegase a la radio, la búsqueda no vería las redes de otros
  canales. Además, el MDIO del núcleo PCIe contesta «hecho» (también para la
  43224: se ahorran 0,8 s de esperas en vano). Las calibraciones dan lo que
  den con estos registros: se comprueba que el código las recorre, no que
  calibren.
- **Pruebas**: `chip_sim 4313` y `chip_sim 4313bt`, 28 comprobaciones cada
  una (las 25 de la 43224 y tres de la LCN: las calibraciones al encender,
  el PHY puesto en los canales 1 a 13 al buscar, y en el 6 al conectar); en
  la parte 27 (`SOLO=wifi`), esas dos y `WIFISIM.BIN` hecho con el modelo
  de la 4313 (`hacer.sh … chip4313`) en QEMU: se encuentra, monta el PHY
  LCN, conecta con WPA2, DHCP y cinco PING.
- **Sin verificar en el equipo**: todo lo de la radio de verdad (que la 2064
  sintonice y las calibraciones den valores buenos, la potencia, la
  sensibilidad, la tabla de antena de esa placa, el Bluetooth si lo
  lleva). La prueba la explica el `LEEME.TXT` de la memoria (EL WI-FI,
  «PRUEBA DE LA BROADCOM BCM4313»): `Registro=SI` en `RED.INI`, buscar,
  conectar, `PING`, una descarga y 10 minutos conectado; devolver
  `WIFI.LOG` y `RED.LOG`. (Desde la 0.8.11, `WIFI.LOG` no necesita
  `Registro=SI`, que solo puede poner un administrador: abajo, «El
  diagnóstico, sin Registro=SI».)

### La Realtek RTL8723BS por SDIO (las tabletas Bay Trail; 25/11, rama `wifi-sdio`, marcado «(RTL8723BS)»)

El Wi-Fi del **Acer One 10 S1002** y del **Medion S2217** (Atom Z3735F) es
una **Realtek RTL8723BS** (802.11b/g/n 1x1 y Bluetooth en el mismo chip) que
no va por el PCI sino por **SDIO**: la **tercera controladora SDHCI** de Bay
Trail (ACPI `80860F14` con `_UID 2`, o `INT33BB`; en el PCI, si el firmware
no la esconde, `8086:0F15`), con el chip como hijo ACPI (`OBDA8723`).

- **El SDIO** (`wifi/nucleo/sdio.c`, propio, según las normas públicas «SD
  Host Controller 3.00» y «SDIO 3.00»; la manera de arrancar la controladora
  es la de `sdhci.cas`): reinicio, la patilla de «hay tarjeta» forzada (la
  ranura del Wi-Fi no la tiene), la tensión, 400 kHz; CMD52 de reinicio de
  la E/S, CMD0, **CMD5** (el OCR: si no contesta, «la tarjeta no contesta a
  CMD5: ... el chip del Wi-Fi está apagado»), CMD3, CMD7; el **CCCR**, el
  **CIS** (`CISTPL_MANFID`: Realtek `024C`, `B723`) y el FBR de la función
  1; **4 bits** y **alta velocidad** (50 MHz) si los dos los saben; la
  función 1 encendida, con bloques de 512. **CMD52** (un octeto) y **CMD53**
  (de octeto en octeto hasta 512; por bloques si son más), por PIO. Sin
  interrupciones: se mira la de la tarjeta (DAT1) en el registro de avisos y,
  por si acaso, cada 20 ms el HISR del chip.
- **El controlador** (`wifi/nucleo/radio_rtl.c`) **sale del de Linux**,
  `drivers/staging/rtl8723bs` de **Linux 6.6** (GPL-2.0, Copyright Realtek y
  los contribuidores de Linux: el aviso va en el archivo). No entero (son
  58.000 líneas con su propia gestión 802.11, el modo punto de acceso, el
  ahorro de energía y la coexistencia con el Bluetooth): lo mínimo, con sus
  mismos registros, valores y orden, y en cada paso la función de Linux de la
  que sale. La traducción de direcciones de `sdio_ops.c` (local, IOREG, las
  colas HIQ/MIQ/LOQ y RX0) y su regla de CMD52/CMD53; encender
  (`CardEnable`: las secuencias `CARDDIS_TO_CARDEMU` y `CARDEMU_TO_ACT` de
  `hal_pwr_seq.h`); el **EFUSE** (los paquetes al mapa de 512: la **MAC**,
  las potencias, el cristal, la antena y el encapsulado); el **firmware**
  (`rtl8723b_FirmwareDownload`: por páginas de 4 K, de 4 en 4 octetos, el
  «checksum» y el arranque del 8051); el MAC, el BB y la radio con las
  **tablas** (`wifi/linux/rtl8723bs/tablas_8723b.c`: MAC_REG, PHY_REG,
  AGC_TAB y RadioA, tal cual de `HalHWImg8723B_*.c`), la radio por el LSSI
  (siempre con escrituras de 32 bits), la calibración LC, las colas, el LLT,
  la recepción con el estado del PHY; la **antena compartida con el
  Bluetooth**, para el Wi-Fi (`EXhalbtc8723b1ant_PowerOnSetting` e
  `InitHwConfig` «solo Wi-Fi», con sus órdenes al firmware 65h, 60h y 6Eh);
  el canal (RF 18h) y sus potencias; recibir (`RX0_REQ_LEN`, los
  descriptores de 24 octetos y la señal del estado del PHY: CCK por el LNA y
  el VGA, OFDM por el PWDB) y mandar (el descriptor de 40 octetos de
  `rtl8723b_fill_default_txdesc`: gestión por HIQ, datos por LOQ, a la
  velocidad que se dice, con la secuencia por hardware), con las páginas
  libres mirando antes. El **cifrado CCMP, por software** (`wpa.c`, como con
  las Broadcom y las Atheros): el chip, sin claves. La gestión 802.11 y WPA2
  (con sus renovaciones) son las de siempre (`w80211.c`, `wpa.c`).
- **Lo que no hace aún** (Linux sí): la **calibración IQ**
  (`PHY_IQCalibrate_8723B`, unas 1.000 líneas), el control dinámico (DIG,
  la potencia por temperatura), las potencias por velocidad (PHY_REG_PG),
  802.11n, el cifrado por hardware y el ahorro de energía. Los datos van a
  una velocidad fija (la mejor del punto de acceso hasta 24 Mbit/s; si se
  pierden, el chip baja solo). Si en la tableta se oye poco o se pierde
  mucho, lo primero será traer la IQK.
- **El firmware**: `rtl8723bs_nic.bin` de **linux-firmware** (`rtlwifi/`;
  allí es un enlace a `rtl8723bu_nic.bin`; 32.108 octetos, versión 35.0, SHA-256
  `a52b5a7be4841b4b2839eddf5122b3300a3610866abe4bb3c3c9e444c8ab7969`). Su
  licencia (`LICENCE.rtlwifi_firmware.txt`) deja repartirlo sin cambiarlo,
  pero **no va con el sistema** (ni en el repositorio): se busca como el de
  Intel, en `X:\FIRMWARE`, `\FIRMWARE`, `\HISPA\FIRMWARE`, `C:\FIRMWARE` y
  `C:\HISPA\FIRMWARE`, con su nombre largo o como cualquier `.BIN` con la
  cabecera de la 8723B (`53xxh`). Si falta, `WIFI.LOG` dice dónde ha mirado y
  de dónde se baja.
- **Dónde está la controladora** (`wifi/nucleo/radio_rtl_pc.c`): en el PCI
  (`8086:0F15`/`2295`: el Medion), o **lo que aprendió ACPI.BIN** en un
  arranque con ACPI (`\SDIO.TXT`, de este equipo). No se busca a ciegas: en
  un Bay Trail, leer los registros de un aparato apagado cuelga el equipo.
  **RED.BIN** pone en marcha `WIFI.BIN` en una tableta Bay Trail o Cherry
  Trail (`8086:0F00`/`2280`) sin controladoras SD en el PCI (el «modo
  ACPI»), con `\SDIO.TXT` o con la `0F15` en el PCI; y `WIFI.BIN`, si aún no
  la sabe o el chip no contesta, lo intenta otra vez cada 5 s durante un
  minuto (ACPI.BIN puede aprenderla en ese mismo arranque).
- **Encender el chip** (`acpi/pentium/sdio.c`): como Linux
  (`acpi_device_fix_up_power_extended`), **ACPI.BIN** ejecuta el `_PS0` de la
  controladora y el de sus hijos. En las DSDT de Intel, el de la
  controladora la pone en D0 (el PMCSR de su configuración PCI, que se ve en
  su «BAR1») y el del chip sube su patilla **WL_EN** por una región
  **GeneralPurposeIo**, que ACPICA no sabe atender: ACPI.BIN la atiende para
  las controladoras GPIO de Bay Trail (`INT33FC`: SCORE, NCORE y SUS, por su
  `_UID`), como `pinctrl-baytrail` de Linux (el registro `PAD_VAL` de cada
  patilla, como salida con su nivel; los números, datos del hardware
  comprobados con Linux). Y lo **aprende**: `\SDIO.TXT` lleva el equipo, la
  controladora (`sdio=`) y su BAR1 (`sdio1=`), el chip (`hijo=`) y cada
  escritura en las patillas (`gpio=`), con lo que se esperó entre una y otra
  (`espera=`). Sin ACPI (el Acer se congela con ACPI.BIN), `WIFI.BIN` pone la
  controladora en D0 por su BAR1 y repite las escrituras antes de tocarla.
  `sinsdio` en la línea del cargador: ACPI.BIN no toca la SDIO.
- **Probado** (parte 57, `SOLO=rtl`, `castel/pruebas_rtl.sh`), contra un
  **modelo** de la controladora, la tarjeta SDIO y lo esencial del chip
  (`tests/wifi/rtl_sim.c`: las esperas de las secuencias, el EFUSE, la
  descarga del firmware comparada octeto a octeto, el LSSI, el LLT, las
  órdenes al firmware, los filtros de recepción, las colas con sus
  descriptores) con el punto de acceso de mentira detrás: en el anfitrión
  (`build/rtl_prueba`: 30 comprobaciones, de CMD5 a WPA2 con renovaciones;
  con el firmware de verdad también) y en QEMU (`WIFISIM.BIN` con
  «chiprtl»: buscar, WPA2, DHCP y cinco PING; sin firmware, el aviso y el
  diagnóstico); y ACPI.BIN con una SSDT de tableta (`hazsdhci.py ... sdio`),
  que aprende la patilla con su espera de 20 ms, y `WIFI.BIN`, que lo lee
  sin ACPI. **El modelo dice lo que el controlador espera del chip, no lo que
  el chip hace**: lo de verdad, en el Acer (memoria de prueba en
  `Pruebas/Pendientes/Acer-One-10/Wifi-RTL8723BS/`).

### El diagnóstico, sin Registro=SI (la 0.8.11, «(SIN-ADMIN)»)

*El HP Mini de la asociación con la BCM4313 «sigue sin encontrar Wi-Fi» con
la 0.8.10, y su único usuario es normal: no puede poner `Registro=SI` en
`RED.INI`.*

- **`WIFI.LOG` va siempre** en `\HISPA` (lo escribe `WIFI.BIN`; lo lee
  cualquiera y lo puede copiar a una memoria USB: no es un secreto),
  **nuevo en cada arranque**: si RED.BIN pone en marcha `WIFI.BIN` otra vez
  en el mismo arranque (elegir Wi-Fi después de Cable...), le pasa «/OTRA» y
  el registro sigue detrás («---- WIFI.BIN otra vez en este arranque ----»),
  así no se pierde el de la primera vez. `Registro=SI` sigue siendo para
  `RED.LOG` (lo de RED.BIN).
- **El DIAGNÓSTICO**, al final, una vez por cada cosa que sale mal: la
  tarjeta está pero no se pone en marcha (no se monta el controlador o el
  PHY, no enciende la radio), **dos búsquedas seguidas sin ninguna red**, o no
  conecta por algo que no es la contraseña. Lleva la tarjeta («Broadcom
  14E4:4727», ya desde que se encuentra), dónde está en el PCI, el
  controlador, cuánto llevaba, el estado y el fallo de 802.11, las redes
  vistas, lo enviado y recibido, lo que cuenta la radio y su resumen (las
  Atheros); arriba quedan, paso a paso, los datos de fábrica, el PHY y sus
  calibraciones. Sin claves ni contraseñas; de los BSSID, como siempre, solo
  los dos últimos octetos.
- **La ventana del Wi-Fi** (y `REDWIFI /ESTADO`): «No se ha podido usar la
  tarjeta Broadcom 14E4:4727.» y debajo «El diagnóstico está en
  C:\HISPA\WIFI.LOG: páseselo a quien le ayude.»; con la tarjeta en marcha y
  sin redes, «No se ve ninguna red. Pulse «Buscar» (el diagnóstico, en
  C:\HISPA\WIFI.LOG).»
- **Prueba**: la parte 27, «4 quater»: la BCM4313 de mentira sin su
  microcódigo (no se pone en marcha): el diagnóstico en el registro y en
  `WIFI.LOG`, y lo que dice `REDWIFI /ESTADO`. Las búsquedas vacías y el
  no conectar no se ven en QEMU (el modelo siempre tiene redes).

### Lo que falta

- **Probarlo en el HP Mini** (y en el Toshiba, con la Atheros) y corregir con
  `WIFI.LOG`.
- La interrupción de la tarjeta (hoy se mira en cada vuelta, como en
  Hispa-486); con ella, `WIFI.BIN` no daría vueltas sin nada que hacer.
- **Probar la BCM4313** en el HP Mini de la asociación (arriba, «La BCM4313»).
- Lo que falta también en Hispa-486: 802.11n y 5 GHz, la clave de grupo TKIP
  (los routers en modo mixto), otras tarjetas
  (Realtek `rtw88`; las Intel, por etapas: arriba, «El Wi-Fi de Intel»).
- Redes ocultas por su nombre; una IP puesta a mano por red.

## 14 nonies. Los accesorios: la Calculadora, el Reloj y el Mapa de caracteres

*21/11/2026, la rama `pentium-accesorios` (marca «(ACCESORIOS)»). Tres programas
de ventana hechos con los controles de `controles.cas`, en el paquete
**`accesori`** 1.0 (tipo herramientas: salen en **Accesorios** del menú Inicio,
con su icono). Sin tocar el núcleo.*

| | |
|---|---|
| ![La Calculadora de oficina: el IVA y la cinta](pentium/accesorios-calc-oficina.png) | ![La Calculadora científica](pentium/accesorios-calc-cientifica.png) |
| ![El Reloj: la hora, el calendario y poner en hora](pentium/accesorios-reloj.png) | ![El aviso de la alarma](pentium/accesorios-alarma.png) |
| ![El Mapa de caracteres](pentium/accesorios-mapa.png) | |

### La Calculadora (`CALC.BIN`, `ucalc.cas`)

- **Las cuentas son decimales** (`decimal.cas`, un módulo que vale para
  cualquier programa que cuente dinero): 34 cifras significativas en base 10,
  así que **0,1 + 0,2 da 0,3** y no 0,30000000000000004; los euros se redondean
  **a la mitad hacia fuera** (2,675 da 2,68; 1,005, 1,01), como hace Hacienda.
  Las funciones científicas también van en decimal (Newton para la raíz;
  series de Taylor para el seno, el coseno, el arco tangente, la exponencial y
  el logaritmo, con la reducción de cada una) y se redondean a 30 cifras: así
  **sen 30° = 0,5**, **cos 90° = 0**, **tan 45° = 1** y **raíz de 16 = 4** justos, y
  tan 90° dice que no existe. Sin el x87: lo mismo en cualquier procesador.
- **Tres modos** (menú Ver): **Estándar** (las cuatro cuentas de izquierda a
  derecha, como las de bolsillo: 2 + 3 x 4 = 20; %, raíz, x², 1/x, ±, la
  memoria MC MR M+ M- MS); **Científica** (con la prioridad de siempre: 2 + 3 x
  4 = 14; paréntesis, seno, coseno, tangente y sus inversas con Inv, en grados
  o radianes, log, ln, e^x, 10^x, x^y, la raíz y-ésima, n!, pi, e y el
  exponente); y **Oficina**, la de la asociación: los euros con dos decimales,
  **+IVA** (le pone el IVA a una base) y **-IVA** (saca la base de un total con
  IVA), con el **tipo de IVA** elegido (21 %, 10 % o 4 %, con su marca), y **la
  cinta**: cada número con su operación, los totales y el desglose del IVA,
  que se copia entera al portapapeles. Los precios con más decimales (1,255
  €/l) se guardan tal cual y el resultado se redondea a céntimos.
- **El tanto por ciento**, como en Windows: con + o - pendiente, el % del
  número de antes (100 + 21 % = 121; 200 - 15 % = 170); si no, el número entre
  100 (50 x 10 % = 5). **«=» otra vez** repite la última operación.
- **Todo con el teclado**: las cifras (también las del teclado numérico; su
  punto hace de coma), + - * (o x) /, Intro o =, Retroceso, Supr (CE), Esc
  (C), %, F9 (±), R (1/x), @ (raíz), Q (x²); en la científica S C T, I (Inv),
  D (grados o radianes), L, N, ^, !, P, E, ( y ); en la de oficina I (+IVA), B
  (-IVA) y T (el tipo). **Ctrl+C** copia el número (sin los puntos de los
  miles, para pegarlo en otro programa) y **Ctrl+V** pega uno («1.234,56»,
  «3,5», «3.14» o «1,5E-3»). Ctrl+L, Ctrl+R, Ctrl+P, Ctrl+Q y Ctrl+M: MC,
  MR, M+, M- y MS. F1, las teclas.
- **Lo que se ve**: la cuenta encima del número; la coma española y los puntos
  de los miles (1.234,8); las teclas con su nombre (cifras en blanco,
  operaciones en azul claro, borrar en rojo claro, «=» en verde), la memoria
  con su «M», GRADOS o RADIANES con su palabra. Nada va solo por el color.
- **En la línea de órdenes**: `CALC /TECLAS secuencia [/OFICINA | /CIENTIFICA]
  [/RAD]` hace la cuenta sin ventana (las teclas tal cual y las demás entre
  llaves: `{raiz}`, `{sen}`, `{iva+}`...: la cabecera de `ucalc.cas`) y dice el
  resultado y la cinta. Es lo que usan las pruebas.

### El Reloj (`RELOJ.BIN`, `ureloj.cas`)

- **Reloj**: la hora grande (con los segundos: el reloj del PC da la hora de
  dos en dos segundos y los de en medio salen de los tics) y la fecha larga
  («Sábado, 21 de noviembre de 2026»); el **calendario del mes**, de lunes a
  domingo, con **hoy** en negro con «HOY» debajo y **los festivos nacionales**
  con «*» y su nombre debajo (también el Viernes Santo, que se calcula con la
  Pascua; (AGENDA, 22/11) desde la Agenda, también los de la comunidad y los
  locales elegidos en ella: la misma tabla, `festivos.cas`; y **dos clics en
  un día abren la Agenda en ese día**); se pasa de mes con < y > (o Re Pág y Av Pág) y de día con las
  flechas; Inicio o «Hoy» vuelven a hoy. Y **poner en hora el equipo** (fecha
  y hora; «Ahora» las rellena): la llamada 67, que en la 0.8.5 no pide el modo
  administrador (si lo pidiera, está apuntado dónde: `pon_en_hora`).
- **Alarma**: a una hora (hh:mm), con su mensaje, de una vez o todos los días.
  Suena **mientras el Reloj está abierto** (aunque esté minimizado): un aviso
  grande que parpadea (con la palabra ALARMA, no solo el color), el título de
  la ventana (y su botón de la barra de tareas) dice «ALARMA» y, si el equipo
  tiene sonido, el sonido de aviso del sistema cada dos segundos durante un
  minuto (la llamada 193 de la rama `pentium-sonido`, `sonar(SISTEMA_AVISO)`:
  con un núcleo sin sonido la llamada no existe y no pasa nada). «Parar» o
  «Posponer 5 minutos». `RELOJ /ALARMA 17:30 Reunión` lo abre con la alarma
  puesta (o `+mm[:ss]`: dentro de tanto).
- **Cronómetro**, con centésimas, y sus vueltas en una rejilla. **Cuenta
  atrás** (minutos y segundos, o 1, 5 o 10 minutos de un clic), con pausa; al
  llegar a cero, el mismo aviso.
- **En la línea de órdenes**: `RELOJ /HOY`, `RELOJ /CALENDARIO [mm/aaaa]` (el
  mes en texto) y `RELOJ /FESTIVOS [aaaa]`.

### El Mapa de caracteres (`CARACTER.BIN`, `ucaract.cas`)

- La rejilla con **las 166 letras que tienen dibujo** en la letra del sistema
  (la página 437 de Hispa, con Á, Í, Ó, Ú, À, Õ, Œ, ©, ®, el euro y los
  puntos suspensivos de más: `tools/hispa437.py`); las de la 437 que la letra
  no dibuja (los recuadros, ½, √...) no salen, porque se verían como una caja.
- La elegida, **en grande**, con su **nombre** en español («Eñe minúscula», «E
  con tilde (mayúscula)»), su **código** (164, A4h), su **Unicode** (U+00F1) y
  **cómo se escribe con el teclado** español del núcleo («tecla del acento y
  luego e», «Alt Gr + tecla 2», «Mayús + tecla ` y luego espacio»), o que no se
  puede (y entonces, a copiarla).
- **Copiar** (Ctrl+C) la deja en el portapapeles del sistema; Intro o dos
  clics la añaden al **texto para copiar** de abajo, que se copia entero.
  Tecleando una letra se va a ella.
- Los nombres, los Unicode y las teclas los hace `nucleo32/hazcaract.py` (en
  `caracnom.cas`, que no se edita) de `letra.cas` y de las tablas del teclado
  de `consola.cas`: si cambia la letra o el teclado, se vuelve a pasar.
- `CARACTER /INFO código` (o la letra) y `CARACTER /LISTA`, en texto.
- **Lo que el teclado del núcleo no da** (apuntado para quien lo toque): las
  mayúsculas con tilde (la tecla del acento y Mayús + A da «A», no «Á»: en
  `consola.cas`, `con_agudo` lleva A, I, O y U sin tilde) y el euro (no hay
  Alt Gr + E). Con el Mapa se copian.

### Dónde está

- Los programas, en `castel/nucleo32/` (`ucalc.cas`, `decimal.cas`,
  `ureloj.cas`, `ucaract.cas`, `caracnom.cas`); los accesos (`.MNU`, con
  `tipo=Accesorios`) y sus iconos (`.ICP`, dibujados en el propio script), de
  `nucleo32/accesorios.py`. `sistema.sh` los compila con los demás y los pone
  en `\HISPA` y `\HISPA\MENU` del sistema instalado (como NAVES.MNU).
- **El paquete** `accesori` 1.0 (`tools/hpq.py`, en SISTEMA; (AGENDA) la 1.1,
  con el Reloj de los festivos de `festivos.cas` y los dos clics), que pide `base`
  0.8.4: `CALC.BIN`, `RELOJ.BIN` y `CARACTER.BIN` en `\HISPA`, y sus `.MNU` y
  `.ICP` en `\HISPA\MENU`. Tipo **herramientas** (con el hpq.py de la 0.8.5,
  `--tipo herramientas`; el menú de la 0.8.5 los pone en Accesorios por el
  `tipo=Accesorios` de su `.MNU`).
- **Las pruebas**: `SOLO=accesorios ./pruebas.sh`, la parte 28.

## 14 decies. El sonido (SONIDO.BIN, rama pentium-sonido)

*21/11/2026, la rama `pentium-sonido` (sobre `pentium-084`). Carlos: «Vamos a
darle caña con todo». Lo que suena en Hispa-DOS y en Hispa-486 (HSPSND, el
Mezclador), en Hispa-Pentium. Lo cambiado fuera de lo nuevo lleva la marca
`(SONIDO)`.*

Hispa-Pentium **suena**: HD Audio (casi todos los portátiles: el IDT del HP
Mini 5103, el Realtek del Toshiba NB250, el Cirrus de los Mac, el STAC9221 de
VirtualBox, el códec de QEMU), AC'97 (las ICH de Intel y las compatibles —el
AD1980 de VirtualBox, el STAC9700 de QEMU—, la SiS 7012 y la VIA VT8233/35/37)
y la Sound Blaster 16 (la de QEMU, VirtualBox, Bochs y DOSBox). Salida estéreo
de 16 bits a 48 kHz (44,1 kHz con la Sound Blaster), con **varios programas a
la vez**, el **volumen general y el de cada programa**, el **silencio**, los
**auriculares** (con algo enchufado, los altavoces se callan) y los **sonidos
del sistema** (inicio, apagar, aviso y error, que se pueden quitar). En el
escritorio, **el altavoz de la bandeja** (la rueda del ratón encima sube y
baja el volumen; un clic, la ventanita; el botón secundario, «Silenciar» y la
configuración) y **Configuración > Sonido** (la tarjeta, el códec, la salida,
el volumen, probar el altavoz izquierdo y el derecho, los sonidos del sistema
y el volumen de cada programa que suena). **DirectSound y WinMM** de
WIN32.BIN suenan de verdad, y **HVPRUN** pasa el sonido de los programas de
Hispa Ventanas (Hispa-Snes, el Reproductor) a la tarjeta.

### Cómo está repartido: un servicio del anillo 3, y por qué

Como la red (`RED.BIN`) y ACPI (`ACPI.BIN`): la tarjeta, la mezcla y los
sonidos del sistema son de un programa del anillo 3, **el servicio de sonido
(`SONIDO.BIN`, `castel/nucleo32/sonido/`, en C)**, con el código de HSPSND
pasado a C (`hda.c`, `ac97.c`, `sb16.c`). En el núcleo solo queda
**`sonido.cas`** (unas 650 líneas): las colas de los programas, el volumen,
las órdenes para el servicio y lo que solo el servicio puede tener.

**No hace falta ni la interrupción de la tarjeta ni un módulo del núcleo con
ella**: el servicio mira en cada tic (100 por segundo) por dónde va la DMA
(`LPIB` en HD Audio; `CIV` y `PICB` en AC'97; el contador del canal 5 del
8237 con la Sound Blaster) y mezcla por delante hasta 80 ms, con 120 ms de
silencio detrás de lo mezclado: si el servicio se retrasa (otra tarea con el
procesador), suena silencio, nunca lo de la vuelta anterior. Así no hay que
compartir la línea de la interrupción (en los portátiles, la del HD Audio
suele ser de varios aparatos), el núcleo no crece (CASTEL va justo de tablas
con él) y un fallo de un controlador acaba con el servicio, no con el sistema.

```
  programas (Castel: llamadas.cas; C: sonido.h; WIN32.BIN; HVPRUN)
        │  190 abrir un canal · 191 dar muestras (espera si su cola de 64 K
        │  está llena) · 192 el canal · 193 el volumen y lo de todos · 194 un .WAV
        ▼
  el núcleo (sonido.cas): los canales, el volumen general, el silencio,
  los sonidos del sistema sí o no, las órdenes; la bandeja y Configuración
        │  198 el intercambio (cada tic, o cuando lo despiertan) · 199 sacar
        ▼  muestras de un canal · 195 apuntarse (IOPL 3) · 196 DMA · 197 registros
  SONIDO.BIN (anillo 3)
     servicio.c  el bucle, las órdenes, SONIDO.INI, los sonidos del sistema;
                 y la orden SONIDO
     mezcla.c    las voces (los canales, los .WAV, los tonos): cada una a 48 kHz
                 (interpolación lineal), con su volumen y el general, sumadas
     hda.c       HD Audio: el códec, sus caminos, EAPD, GPIO, Cirrus, VT-d
     ac97.c      AC'97: Intel y compatibles, SiS 7012, VIA VT8233
     sb16.c      la Sound Blaster 16 (DMA de 16 bits por debajo de los 16 MB)
     ventana.c   Configuración > Sonido y la ventanita de la bandeja
        │  la DMA sobre un anillo de 64 K
        ▼
  la tarjeta
```

### Las llamadas

| EAX | Quién | Qué | Devuelve |
|---|---|---|---|
| 190 | un programa | **abrir un canal**: EBX, la frecuencia (de 4.000 a 96.000 Hz); ECX, los canales (1 o 2) y, en los bits 8-15, los bits (8 sin signo o 16 con signo). Si no hay servicio, el núcleo lo pone en marcha (una vez) y espera a que diga su tarjeta | el canal (1 a 8), o `NO_HAY` (no hay tarjeta de sonido) |
| 191 | un programa | **dar muestras** al canal EBX (con el bit 31, sin esperar): ECX, los datos; EDX, los octetos. Si su cola (64 K) está llena, espera de tic en tic a que el servicio la vacíe | los que han entrado |
| 192 | un programa | **el canal** EBX: ECX, la orden: 0 cerrar, 1 volumen (EDX, de 0 a 100), 2 pausa (EDX 1 o 0), 3 vaciar la cola, 4 cuánto hay en la cola, 5 esperar a que se vacíe, 6 los octetos sacados desde que se abrió, 7 cerrarlo cuando se acabe la cola. Con el número de una voz de la 194, 0 la para | lo pedido |
| 193 | cualquiera | **lo de todos**: EBX, la orden: 0 el estado (un `Estado_sonido` a ECX: la tarjeta, el códec, la salida, los auriculares, la frecuencia, el volumen...); 1 el volumen general (EDX; `0xFFFFFFFF`: solo preguntar); 2 el silencio (EDX 0, 1, o 2: cambiarlo); 3 un sonido del sistema (EDX: 0 inicio, 1 apagar, 2 aviso, 3 error, 4 el «clic» del volumen); 4 probar un altavoz (EDX: 1 izquierdo, 2 derecho, 3 los dos); 5 los sonidos del sistema sí o no (EDX: 2 preguntar); 6 subir o bajar el volumen (EDX, con signo); 7 el volumen del canal ECX (EDX); 8 los canales (8 `Info_canal` a ECX: de quién, su forma, su volumen, lo que tiene en cola) | lo pedido (la 0: 1 si hay tarjeta) |
| 194 | un programa | **tocar un .WAV** (PCM de 8 o 16 bits, mono o estéreo) de nombre EBX: lo abre y lo toca el servicio, sin que el programa espere (y sigue aunque el programa acabe) | el número de su voz (`0x100` en adelante) |
| 195 | el servicio | apuntarse (solo `SONIDO.BIN`): IOPL 3, para los puertos | 0, o `EN_USO` |
| 196 | el servicio | EBX páginas seguidas de memoria física (hasta 16), a su vista desde `0xA0000000`; la dirección física, a ECX; con EDX = 1, por debajo de los 16 MB y sin cruzar 64 K (la DMA ISA: `reservar_seguidos_bajo` de `marcos.cas`) | dónde se ven |
| 197 | el servicio | los registros de la tarjeta (EBX la dirección física, ECX los octetos), sin caché | dónde se ven |
| 198 | el servicio | **el intercambio**: EBX, su `Estado_sonido` (0: nada nuevo); ECX, adónde va un `Para_servicio` (el volumen, el silencio, los sonidos del sistema, los 8 canales y las órdenes pendientes: un sonido del sistema, probar un altavoz, un .WAV, parar una voz, una tarea que ha acabado, callar para apagar); EDX, cuántos tics esperar si no hay nada (una orden o muestras nuevas lo despiertan antes) | cuántas órdenes |
| 199 | el servicio | sacar de la cola del canal EBX hasta EDX octetos, a ECX (si el programa pidió cerrarlo al acabar y ya no queda nada, se cierra) | los sacados |

Si el servicio se acaba (o lo acaban), el núcleo **apaga la DMA de su
tarjeta** (el bit 2 de la orden PCI; con la Sound Blaster, tapa el canal 5
del 8237) antes de que su memoria vuelva a los marcos libres, quita los
registros de su vista y cierra los canales. Cuando acaba un programa, se le
cierran los suyos.

En Castel (`llamadas.cas`): `abrir_canal(hz, canales, bits)`,
`dar_muestras`, `dar_muestras_ya`, `orden_canal` (con `SONIDO_VOLUMEN`,
`SONIDO_PAUSA`, `SONIDO_ESPERAR`...), `cerrar_canal`, `tocar_wav(ruta)`,
`volumen_general(v)` y `sonar(SISTEMA_AVISO)`. En C, `sonido/sonido.h`.

### El servicio

- **Cuándo se pone en marcha**: al arrancar el escritorio (con `/ARRANQUE`:
  suena el de inicio); si no, la primera vez que un programa abre un canal o
  toca un .WAV. Con **`sinsonido`** en la línea del cargador, nunca. Busca la
  tarjeta por este orden: HD Audio (clase PCI 0403), AC'97 (0401) y la Sound
  Blaster 16 (el DSP en 220h, 240h, 260h o 280h, versión 4 o más). Si no hay
  ninguna, lo dice y acaba (no se vuelve a lanzar, y no sale el altavoz en la
  bandeja). Lo que hace lo dice por el puerto serie (`sonido: ...`).
- **HD Audio** (`hda.c`, lo de HSPSND): los registros, la memoria y el bus
  master; TCSEL a 0 en las Intel, el «snoop» de las AMD/ATI; el enlace
  reiniciado; las órdenes al códec **inmediatas**, como HSPSND, y por
  **CORB/RIRB** si el códec no contesta así. El grupo de audio en D0; los
  pines que pueden sacar sonido, por su configuración (altavoces, luego
  auriculares, luego línea; hasta seis); desde cada uno, un camino hasta un
  DAC, directo o por mezcladores y selectores (dos niveles, como `find_dac`);
  todo el camino en D0 con sus amplificadores **a 0 dB** (el volumen se hace en
  la mezcla: así no depende del códec, que era lo que pasaba con el Realtek
  ALC269 del Toshiba NB250, docs/AUDICION.md [TOSHIBA]); **EAPD** encendido y
  las **GPIO a 1** (el amplificador de los altavoces de muchos portátiles); y
  si ningún pin dice lo que es (el ALC888 del MSI MS-7468 [SINCFG]), todos los
  que pueden sacar sonido a la vez. **Los Cirrus de los Mac** (CS4206/7/8,
  lib/cirrus.inc): las GPIO de sus amplificadores, su widget de proceso con sus
  coeficientes y la configuración de los pines del MacBook Air 6,x. **[VTD]**
  si el firmware dejó encendida la traducción de DMA de VT-d (el MacBook Air
  de 2017: la controladora no podía leer la memoria; docs/AUDICION.md, «La DMA
  cerrada por el firmware»), se apagan las regiones protegidas y la
  traducción de esa unidad (`MCHBAR` + 5410h), que es lo que haría un sistema
  al arrancar (aquí ya no está el firmware leyendo el disco). El flujo 1, a
  48 kHz, 16 bits, estéreo, sobre 16 trozos de 4 K. **Los auriculares**: si su
  pin sabe si hay algo enchufado, cada medio segundo se mira (con la orden de
  «mira ahora» si el códec la necesita); con ellos puestos, los pines de los
  altavoces se apagan. En `\HISPA\SONIDO.INI`, para un equipo raro, lo que
  AUDICION de Hispa-DOS averigua: `pines=14,1b` (en hexadecimal), `gpio=03`,
  `nogpio=1`, `eapd=0`.
- **AC'97** (`ac97.c`): las de Intel y compatibles, como HSPSND (los puertos
  encendidos también en las ICH4 y siguientes; reinicio en frío; el maestro,
  los auriculares y el PCM a 0 dB; 48 kHz con la frecuencia variable); la
  **SiS 7012** (lo mismo, con el estado y la cuenta cambiados de sitio, la
  cuenta en octetos y su salida abierta); y la **VIA VT8233/8235/8237** (su
  «SGD», otra cosa: el enlace por la configuración PCI, el códec por el
  registro 80h; **sin probar en un equipo**). EAPD encendido (con `eapd=1`,
  al revés: hay placas que lo llevan invertido). El anillo son las 32
  entradas de la lista, de 2 K; en cada vuelta, la última válida justo detrás
  de la que suena, para que no se pare nunca.
- **La Sound Blaster 16** (`sb16.c`): 44.100 Hz, 16 bits con signo, estéreo,
  por el canal 5 del 8237 en modo automático, sobre un anillo de 64 K por
  debajo de los 16 MB (la llamada 196 con EDX = 1); el mezclador al máximo.
- **La mezcla** (`mezcla.c`): hasta 16 voces (los canales de los programas,
  los .WAV de la 194, los sonidos del sistema y los tonos de prueba), cada
  una pasada a la frecuencia de la tarjeta con interpolación lineal (el paso
  en 16.16), con su volumen y el general **por la curva de HSPSND y del
  Mezclador de Hispa-486** (100 % = 0 dB y cada punto, 0,47 dB menos; el 0 %,
  silencio), sumadas y recortadas. En silencio las voces siguen avanzando
  (ningún programa se queda esperando). Lo que un canal ya había sacado de su
  cola cuando el programa lo cierra suena hasta el final.
- **Lo guardado** (`\HISPA\SONIDO.INI`): `volumen=`, `silencio=` y
  `sonidos=`, a los dos segundos de un cambio (y al apagar). **Los sonidos
  del sistema**: `INICIO.WAV` (do, mi, sol, do), `APAGAR.WAV` (sol, mi, do),
  `AVISO.WAV` («din-don») y `ERROR.WAV` (dos golpes graves), hechos aquí por
  `sonido/hazwav.py` (sintetizados: nuestros, y dados al dominio público,
  CC0); se pueden cambiar por otros `.WAV` con el mismo nombre. Suenan: al
  arrancar el escritorio; al apagar o reiniciar (el escritorio espera a que
  acabe, hasta 3 s, y luego le dice al servicio que **calle la tarjeta**: la
  DMA parada, los pines apagados y el códec en D3, para que no suene la
  «lluvia de interferencias» al reiniciar); con cada aviso del escritorio; con
  un programa que se acaba por un fallo; y con `MessageBox`/`MessageBeep` de
  los programas de Windows.

### La bandeja, Configuración y la orden SONIDO

- **El altavoz de la bandeja** (`escritorio.cas`), a la izquierda de la pila y
  a la derecha de la red, mientras haya servicio con tarjeta: el cono y tantas
  ondas como volumen (una cruz roja en silencio). **La rueda del ratón encima**
  lo sube o lo baja de 5 en 5 (con su «clic», como la campanita de Hispa
  Ventanas); **un clic** abre la ventanita del volumen (`SONIDO /BANDEJA`:
  arrastrar, la rueda, las flechas, «Silencio» y «Ajustes...»; se va al
  pinchar fuera); **el botón secundario**, «Silenciar» (o «Quitar el
  silencio») y «Configuración de sonido...».
- **Configuración > «Sonido...»** (`SONIDO /VENTANA`; desde la 0.8.7, el icono Sonido del Panel de control): la tarjeta, el códec y
  la salida (con los auriculares: «enchufados» o no), el volumen general
  (arrastrando, con la rueda o con las flechas), el silencio, «Probar:
  Izquierdo / Derecho» (un do por la izquierda; un mi por la derecha), los
  sonidos del sistema, y **los programas que suenan**, cada uno con su
  volumen. Se pone al día sola (con los auriculares que se enchufan, el
  volumen que cambia la bandeja...).
- **La orden `SONIDO`** (la Consola): sin nada, cómo está (la tarjeta, el
  códec, la salida, el volumen, los canales abiertos); `SONIDO archivo.wav`,
  lo toca (y espera); `/FONDO archivo.wav`, lo toca el servicio; `/TONO hz [ms]
  [I|D]`; `/VOLUMEN n`; `/SILENCIO [SI|NO]`; `/SISTEMA SI|NO`; `/PROBAR I|D`;
  `/AVISO`, `/ERROR`; y `/SUELTO` al final para seguir sin esperar (otro
  programa que suena a la vez).
- **El Administrador de dispositivos** dice que la tarjeta la lleva
  `SONIDO.BIN` («un servicio del anillo 3»), con el códec y la salida; una
  Sound Blaster 16, entre lo de la placa (`PNPB003`), con su puerto y su DMA.

### Los programas de Windows y los de Hispa Ventanas

- **DirectSound y WinMM** (`win32/dx.c`, `HispaDXSonido`): las DLL de
  Hispa-486 (DSOUND, WINMM) mezclan como siempre y dan sus trozos de 2.048
  tramas a un canal de 48 kHz, 16 bits y estéreo, dejando ir por delante
  como mucho tres (unos 130 ms, lo que un juego nota). Sin tarjeta, lo de
  antes: en silencio y el tiempo pasando como si sonara. `Beep` toca su tono
  de verdad; `MessageBeep` y `MessageBox` con icono, el sonido del sistema
  (el de error con `MB_ICONHAND`).
- **HVPRUN** (`hvprun/psonido.inc`): `snd_info`, `snd_pcm`, `snd_pcm2`,
  `snd_orden` (esperar, parar, el volumen, el silencio y «cuántos trozos
  caben», que deja ir 170 ms por delante) y `snd_campana`, las de HSPSND en
  Ventanas, sobre un canal con la forma de lo que se toca (si cambia, se abre
  otro y el de antes acaba de sonar solo); y `aj_leer 9` («¿hay sonido?»).
  **Hispa-Snes** suena en HVPRUN (ya no se calla allí: lo dice HVPRUN). Y
  **Hispa-Nes e Hispa-System corren ya en HVPRUN** (como Hispa-Snes con su
  `[HISPA-SNES]`: si `aj_leer 13`, el texto de la versión de Ventanas, da 0,
  están en HVPRUN y no piden el DPMI ni HSPJOY ni leen el 8254, sino el reloj
  fino de HVPRUN, `aj_leer 20`; Hispa-Nes pregunta la tarjeta con `snd_info`),
  a 60 cuadros por segundo en QEMU, y suenan. En la memoria USB, en
  `\JUEGOS` con sus ROM nuestras (`HISPA1.NES`, `BUZO.SMS`), junto a Hispa-Snes.

### Los paquetes

`sonido` 1.0 (nuevo: `SONIDO.BIN` y los cuatro `.WAV`, en `\HISPA`), que pide
la base con las llamadas 190 a 199 (`VERSION_SONIDO` en `tools/hpq.py`: la de
esta rama); suben `win32` (1.1) y `hvprun` (0.9). En la memoria USB y el CD,
como módulos (`sistema.sh`), y al instalar, a `\HISPA`.

### Probarlo

`SOLO=sonido castel/pruebas.sh` (la parte 29): QEMU graba lo que sale por la
tarjeta (`-audiodev wav`) y `nucleo32/sonido/oye.py` lo parte en ráfagas (lo
que dura cada sonido, su frecuencia, su nivel por cada lado, los cortes y,
con Goertzel, el nivel de las frecuencias que se le piden). Con `intel-hda` y
`hda-duplex`, `AC97` y `sb16`: el estado; un tono solo por la izquierda y
otro solo por la derecha; dos programas a la vez (se oyen los dos y se
suman); un WAV de 8 bits a 11.025 Hz a su frecuencia; el volumen al 40 %
(unos 19 dB menos); el silencio (nada) y un .WAV de la 194. El Administrador
de dispositivos. En el escritorio: el sonido de inicio, la rueda sobre el
altavoz (dos «clics», el segundo más fuerte), la ventanita, el menú del
botón secundario, Configuración > Sonido con «Izquierdo» y «Derecho», y el
sonido de apagar. DirectSound con `WINDX.EXE` (440 Hz en bucle y luego, con
`SetFrequency`, 660); Hispa-Snes en HVPRUN con la música de `PRUEBA.SFC`, y
Hispa-Nes (`HISPA1.NES`) e Hispa-System (`BUZO.SMS`), que corren y suenan.

A mano, en QEMU:

```
QEMU_MAS="-audiodev wav,id=s,path=/tmp/sale.wav -device intel-hda -device hda-duplex,audiodev=s" \
  MODULOS=ORDENES.BIN,SONIDO.BIN,INICIO.WAV ARRANQUE=ordenes castel/nucleo32/probar.sh SEMILLA.BIN "sonido" "sonido /tono 440 2000"
```

(`-device AC97,audiodev=s` o `-device sb16,audiodev=s` para las otras; con
`-audiodev pa` o `alsa`, suena de verdad.)

### Lo que falta

- **Probarlo en los equipos de verdad**: el IDT del HP Mini 5103 y el Realtek
  del Toshiba NB250 (el camino que eligió HSPSND es el que debería salir: está
  en docs/AUDICION.md, «Equipos probados»), el MacBook Air 2017 con el
  arreglo de VT-d, el MSI con todo abierto; VirtualBox (HD Audio con el
  STAC9221 y AC'97 con el AD1980); y la VIA, que no tiene emulador.
- Grabar (el micrófono y la línea); el mezclador por fuentes de HSPSND
  (`snd_mezcla`); el HDMI; más de un códec a la vez; cambiar de salida a mano.
- Los mandos (HSPJOY) en HVPRUN. (El reproductor de música y el CD de música:
  el Reproductor, §14 sexdecies.)

## 14 undecies. Hispa-PDF (PDF.BIN y su ventana, rama pentium-pdf)

*21/11/2026. Pedido de Carlos («herramienta de PDF propia», en lugar de
PDF24, que es de 64 bits y no es libre). Todo lo cambiado o nuevo fuera de
`castel/nucleo32/pdf/` y `uhpdf.cas` lleva la marca «(PDF)».*

| | |
|---|---|
| ![La ventana: A.PDF en miniatura](pentium/pdf/hp1.png) | ![La segunda, girada con R; la tercera, arrastrada al principio](pentium/pdf/hp3.png) |
| ![Tres PDF (uno con contraseña): 20 páginas](pentium/pdf/hp6.png) | ![Guardar: dónde, comprimir, contraseña, uno por página](pentium/pdf/hp7.png) |
| ![Una página, en grande](pentium/pdf/hp9.png) | |

**Qué hace.** Unir varios PDF; separar (una página por archivo, o por
trozos); sacar, quitar, ordenar y girar páginas; comprimir (los flujos otra
vez con Flate, los objetos sueltos en flujos de objetos con su tabla en un
flujo, y las fotos JPEG más pequeñas y con menos calidad); pasar las páginas
a imágenes (PNG o JPG) y a texto; hacer un PDF con fotos (JPG, PNG, BMP,
GIF, TGA, PNM); y poner y quitar contraseñas: lee RC4 de 40 a 128 bits, AES
de 128 (R4) y de 256 (R5 y R6), con la contraseña del usuario o la del
dueño; y cifra con AES-128 (de serie), AES-256 o RC4-128.

**La orden PDF** (la Consola; `PDF AYUDA`):

```
PDF INFO a.pdf                               PDF UNE a.pdf b.pdf ... /SALIDA=c.pdf
PDF SEPARA a.pdf [1-3,4-9] /SALIDA=p.pdf     (uno por página, o por trozo; /CADA=n) -> P1.PDF...
PDF EXTRAE a.pdf 3,1,5-7 /SALIDA=b.pdf       (ORDENA es lo mismo; /INVIERTE, al revés)
PDF QUITA a.pdf 2,4-5 /SALIDA=b.pdf          PDF GIRA a.pdf 90 [páginas] /SALIDA=b.pdf
PDF COMPRIME a.pdf /SALIDA=b.pdf [/CALIDAD=ALTA|MEDIA|BAJA]
PDF TEXTO a.pdf [/SALIDA=a.txt] [/PAGINAS=1-3] [/UTF8]
PDF IMAGENES a.pdf /SALIDA=pag.png [/PUNTOS=150] [/PAGINAS=..]       (o .jpg)
PDF CREA a.jpg b.png ... /SALIDA=c.pdf [/PAPEL=A4|A3|A5|CARTA|IMAGEN] [/MARGEN=10]
PDF CIFRA a.pdf /CLAVE=x [/DUENO=y] [/CIFRADO=AES128|AES256|RC4] /SALIDA=b.pdf
PDF DESCIFRA a.pdf /CLAVE=x /SALIDA=b.pdf
```

Las páginas: `1-3,5,8-` (`z` o `fin`, la última; `5-1`, al revés). `/CLAVE=`
abre los que llevan contraseña (con el código 2, si falta). Los nombres que
hace (P1.PDF, PAG01.PNG...) se cortan para caber en 8+3. El texto sale en la
página 437 con CR LF (para el Bloc de notas), o en UTF-8 con `/UTF8`.

**La ventana: `HISPAPDF.BIN`** (`uhpdf.cas`, en Castel, con los controles de
`controles.cas`; en el menú Inicio, «Hispa-PDF», del tipo Oficina; y Mi
equipo abre con ella los .PDF: la línea `PDF=` nueva de las asociaciones de
siempre, `exoper.cas`). A la izquierda, los archivos (cada uno con su color);
a la derecha, sus páginas en miniatura, en el orden en que irán: un clic
elige (con Control, varias; Espacio también), se arrastran para ordenarlas,
R y L giran, Supr quita, Intro (o dos clics) la ve en grande. «Añadir PDF»
abre un cuadro con las carpetas y los PDF (o se escribe la ruta entera);
«Añadir imágenes» hace de cada foto una página. Si un PDF lleva contraseña,
la pide. «Guardar» (o Herramientas > Unir y comprimir, Poner contraseña,
Separar) pregunta dónde (al lado del primero, NUEVO.PDF), si se comprime
(sin perder calidad, media o baja), una contraseña y si va cada página
aparte. Herramientas > Sacar el texto o Pasar a imágenes, del PDF de la
página elegida. El trabajo lo hace PDF.BIN: la ventana le escribe la orden en
un archivo (`PDF @X:\HPDF.ARG`: así no hay tope de 128 octetos) en la
primera unidad en la que se puede escribir (X: si la hay) y lo espera sin
pararse; las miniaturas llegan de seis en seis (`PDF MINIATURAS`, «HPMP»),
la página grande con `PDF PAGINA` («HPMI», como MINIAT.BIN) y lo de guardar
con `PDF HAZ lista` (una lista: SALIDA=, ARCHIVO=, CLAVE=, PAGINA=archivo
página giro, COMPRIME=, CIFRA=, SEPARA=).

### Cómo está hecho

```
castel/nucleo32/pdf/
  hpdf.h, so.h     el núcleo (C99 portable) y lo único que se pide al sistema
  objetos.c        la memoria de cada documento y el analizador (sin recursión: pila propia)
  documento.c      la tabla de objetos (la de siempre, en flujo, híbrida, /Prev), los
                   flujos de objetos, rehacer la tabla si miente, el árbol de páginas
  filtros.c        Flate (miniz), LZW, ASCIIHex, ASCII85, RunLength y los predictores
  cifra.c          MD5, RC4, AES, SHA-256/384/512 (propios) y el manejador estándar (R2-R6)
  escribe.c        copiar objetos de otros con su número nuevo, y escribir (tabla de
                   siempre, o flujos de objetos con la tabla en un flujo; cifrado)
  paginas.c        componer un documento con unas páginas (unir, separar, girar...)
  fuente.c         las letras: ToUnicode, codificaciones, anchos; su dibujo (stb_truetype,
                   con las TrueType comprobadas antes) o la DejaVu que se le parezca
  pinta.c          el pintor y el recorrido del contenido (también para el texto)
  texto.c          el texto de una página        imagen.c   fotos a PDF, JPEG más pequeños
  orden.c          la orden PDF                   util.c     formatear, la página 437
  so_pentium.c     Hispa-Pentium: la int 0x80, su memoria, el x87, lo de la biblioteca de C
  so_anfitrion.c   Linux (las pruebas, con ASan; y el modelo para Hispa-64)
  entrada.asm, pentium.ld, hacer.sh, anfitrion.sh, paquete.sh, haz_fuentes.py
  pruebas/fuzz.py, pruebas/haz_pdf.py
castel/nucleo32/uhpdf.cas   la ventana (HISPAPDF.BIN)
terceros/miniz (nuevo, MIT), terceros/stb/stb_image_write.h (nuevo), terceros/dejavu
```

**Por qué un núcleo propio en C y no qpdf.** qpdf es C++ con excepciones,
`std::shared_ptr`, `std::map` y la biblioteca de C++ entera (más zlib, libjpeg
y gnutls u OpenSSL): llevarlo al anillo 3 sería portar libstdc++ y montar las
excepciones sin sistema, para algo que en C son unas 11.000 líneas que se
entienden de cabo a rabo y que van igual en Hispa-64. Se ha usado como
referencia (y para comprobar lo que hace Hispa-PDF). Del «Lector» de la
oficina de Hispa-386 (ensamblador, `programas/lector`) se ha tomado la idea
(un PDF entero en memoria, la tabla rehecha buscando «obj» si miente); el
código es nuevo, en C.

**Leer un PDF.** El archivo, entero en memoria (hasta 96 MB). Desde
`startxref`: cada tabla (de siempre, en flujo, o las dos en un híbrido) y las
de antes por `/Prev` (las más nuevas mandan; un bucle se corta). Los objetos
se leen cuando hacen falta (y una vez): de su sitio o de su flujo de objetos.
Si la tabla miente (el objeto no está donde dice, o no hay tabla, o falta
`/Root`), se rehace buscando cada «N G obj» por todo el archivo, los flujos de
objetos que haya y el último trailer (o el catálogo). Un flujo cuyo `/Length`
no acaba en `endstream` se mide buscándolo. El cifrado se prepara antes de
leer nada más, y lo leído antes se vuelve a leer descifrado.

**La seguridad** (los PDF llegan de Internet): todo tiene su tope —el archivo
(96 MB), los objetos (4 M), lo anidado (64 niveles: lo más hondo no se lee),
los elementos de un arreglo, lo que crece un flujo al descomprimirlo (128
MB: las «bombas» se cortan), las tablas encadenadas (256), las páginas
(50.000), las órdenes de una página (4 M), los formularios y Type3 uno dentro
de otro (10), q dentro de q (64), los puntos de una imagen (8 M en Pentium)—
y nada se recorre con una recursión sin tope (el árbol de páginas y lo
anidado, con pila propia; las referencias, con su marca de «leyéndose»).
stb_truetype se fía de lo que lee: antes de usar la TrueType de un PDF se
comprueban sus tablas, `loca` y cada glifo (con sus compuestos, sin ciclos),
y el `cmap` se busca con una función propia que mira los límites; las CFF
van con la DejaVu. Lo que no se puede seguir (sin memoria, un límite) acaba
la orden con su mensaje (`so_marca`/`so_salta`, el setjmp de entrada.asm).
`pruebas/fuzz.py` estropea PDF a propósito (octetos, cortes, trozos
repetidos, números, nombres, «bombas» de Flate, árboles que se apuntan a sí
mismos, `/Length` que se apunta, q sin fin, formularios que se llaman,
imágenes de 60.000 x 60.000) y los pasa por INFO, TEXTO, IMAGENES, COMPRIME y
UNE con ASan y UBSan: 1.900 vueltas (9.500 ejecuciones); las 1.100 últimas,
sin un fallo, tras arreglar los dos que salieron (la TrueType sin comprobar;
lo muy anidado, que paraba la orden).

**Escribir.** Se copia lo que hace falta de cada documento con su número
nuevo; las páginas que no van y los nodos del árbol de páginas no se traen
(lo que apunte a ellos, a `null`; los enlaces a páginas que no van se
quitan). Cada página lleva lo que heredaba; el árbol nuevo, en grupos de 32.
Un documento entero en su orden (comprimir, cifrar, girar) conserva todo su
catálogo (marcadores, etiquetas, formularios); si no, los marcadores y el
formulario del primero (y los campos de los demás). `/Producer`: «Hispa-PDF
1.0 (Hispa-Pentium)».

**El pintor** (miniaturas, verlas en grande, `PDF IMAGENES`): caminos
rellenos y trazados con suavizado (4 subfilas por fila y lo que cubre cada
punto a lo ancho; las rayas, rectángulos con sus esquinas y tapas, guiones),
recortes (un rectángulo, o una máscara), imágenes (JPEG con stb_image; de
1 a 16 bits, gris, RGB, CMYK, indexadas, ICC, Separation y DeviceN con su
función —también la calculadora de PostScript—, máscaras, `/SMask` y color
clave), degradados axiales y radiales, transparencia (`ca`, `CA`), las
letras (las TrueType que trae el PDF; las demás, la DejaVu más parecida —sans,
serif o mono, normal o negrita— con el ancho de la suya), las Type3 y el
aspecto de las anotaciones (los campos rellenos). Lo que no sabe (JPX,
JBIG2, CCITT, mosaicos) sale en gris claro.

**El texto**: con ToUnicode, con la codificación (WinAnsi, MacRoman, la
estándar y las `/Differences`, con los nombres de las letras de Europa), en
el orden del contenido: un renglón nuevo cuando cambia de línea, un espacio
cuando hay hueco.

**Medidas.** PDF.BIN mide 484 KB (210 KB son las seis DejaVu). En el
anfitrión: un PDF de 45 páginas de Word, 3 páginas a 80 ppp en 0,6 s; el
corpus de 64 PDF (23,4 MB) comprimido con la calidad media, 18,8 MB (el 80%).
En QEMU sin KVM, UNE de 10 + 16 páginas, unos 10 s.

**El paquete** `pdf` 1.0 (OPCIONALES de `tools/hpq.py`, que necesita
`base >= 0.8.3`): `\HISPA\PDF.BIN`, `\HISPA\HISPAPDF.BIN`,
`\HISPA\PDF\LEEME.TXT` (con las licencias) y `\HISPA\MENU\HISPAPDF.MNU` y
`.ICP` (con `tipo=Oficina`); lo hace `castel/nucleo32/pdf/paquete.sh SALIDA`
(PDF.HPQ y CATALOGO.LIN). `hpq.py opcionales SALIDA CARPETA nombre...` hace
solo esos; sin nombres, se salta los que no tienen nada en esas carpetas
(como en la 0.8.5). Para que Mi equipo abra los .PDF con la ventana hace
falta el `equipo` con el `exoper.cas` de esta rama.

**Probarlo**: `castel/pruebas.sh`, parte 23 (`SOLO=pdf`): en el anfitrión con
ASan (todas las órdenes, lo escrito mirado por qpdf y pdftotext), la orden
en QEMU (y lo que deja, mirado desde fuera) y la ventana (miniaturas, girar,
arrastrar, añadir por la ruta, la contraseña, guardar —NUEVO.PDF, con sus 20
páginas en el orden de la ventana— y verla en grande): 75 bien, 0 mal (21/11). En el anfitrión, a
mano: `castel/nucleo32/pdf/anfitrion.sh` (deja `build/pdf-anfitrion/pdf`) y
`pruebas/fuzz.py PROGRAMA CORPUS VUELTAS`.

**Lo que falta**: las CFF y Type1 que trae el PDF (hoy, la DejaVu: se lee,
pero no es su letra), JPX/JBIG2/CCITT al pintar, los mosaicos y los
sombreados de malla, la escritura de derecha a izquierda y vertical en el
texto, leer las páginas por columnas, el orden de los marcadores al unir
varios (solo van los del primero), nombres largos al escribir (el núcleo,
8+3). (El Lector de la oficina de Hispa-386 va ya en el paquete `oficina` 1.1:
los .PDF se abren con Hispa-PDF si está y, si no, con el Lector.)
## 14 duodecies. Comprimidos y el Mirador (rama pentium-zipvisor)

*21/11/2026, la rama `pentium-zipvisor`: dos programas de la lista de metas
([pentium/METAS.md](pentium/METAS.md)), el **compresor ZIP** y el **visor de
imágenes**, con su sitio en el explorador. Lo cambiado fuera de sus carpetas
lleva la marca «(ZIP)» o «(MIRADOR)».*

| | | |
|---|---|---|
| ![Comprimidos: un ZIP como una carpeta](pentium/zipvisor/comprimidos.png) | ![«Comprimir en ZIP» en el explorador](pentium/zipvisor/comprimir-en-zip.png) | ![Con contraseña](pentium/zipvisor/contrasena.png) |
| ![El Mirador](pentium/zipvisor/mirador.png) | ![Una grande, ajustada](pentium/zipvisor/mirador-grande.png) | ![Una imagen de tapiz](pentium/zipvisor/tapiz.png) |

**Por qué en C, y no en Castel con `controles.cas`.** Lo pesado de los dos es
de formatos y de puntos: deflate, CRC-32, AES y SHA-1, ZIP64, decodificar
PNG/JPEG/GIF, escalar y girar. Para eso ya hay C probado (miniz, stb_image, y
el camino de `MINIAT.BIN` y `NAVEGA.BIN`: un programa del anillo 3 enlazado
para `0x40000000`), y el motor ZIP en C se compila **tal cual en Linux** para
probarlo contra el `zip` y el `unzip` de verdad y hacerle fuzz con ASan, cosa
que en Castel no se puede. La ventana que necesitan es poca (una lista con
columnas, una barra de botones, un lienzo, unos cuadros): `comprim/ui.c` la
pinta con las llamadas 32 a 39 y los colores y la forma de los botones de
`controles.cas`, para que se vean como los demás. Hacerlo en Castel habría
obligado a partirlo en dos programas (la ventana en Castel y un ayudante en C,
como Mi equipo y MINIAT) hablándose por archivos.

### Comprimidos (`COMPRIM.BIN`, el paquete «comprim»)

`castel/nucleo32/comprim/`: `zip.c` (el motor), `cifra.c` (ZipCrypto, AES,
SHA-1, HMAC y PBKDF2, escritos aquí), `ordenes.c` (ZIP y UNZIP), `comprim.c`
(la ventana y los modos), `plat.c` (los archivos, con las llamadas al núcleo),
`ui.c` y `base.c` (la poca biblioteca de C: `malloc` con `free` de verdad,
`vsnprintf`, las cuentas de 64 bits que gcc le pide a libgcc), `lanza.c`
(`ZIP.BIN` y `UNZIP.BIN`: lanzan `COMPRIM.BIN /ZIP ...`, así el motor está una
sola vez en el disco) y `anfitrion.c` (lo mismo en Linux). Deflate e inflate,
de **miniz 3.0.2** (`terceros/miniz`, MIT: solo `tdefl` y `tinfl`); lo demás,
nuestro. (El `inflar.c` de Escudo, de la rama `pentium-escudo`, no está en esta
base.)

- **La ventana**: dos clics en un `.ZIP` en Mi equipo lo abren como una
  carpeta (las carpetas delante, con lo que llevan; el nombre, el tamaño, lo
  comprimido y la fecha; candado en los que van con contraseña y en rojo los
  peligrosos). Dos clics en una carpeta entran; Retroceso o «Subir» salen.
  **Extraer todo** (pregunta la carpeta: al lado del ZIP, con su nombre; si ya
  está, si se reemplaza lo que haya) y **Extraer lo elegido** (Control y
  Mayús con el ratón, Espacio, Ctrl+A); **Añadir...** (un archivo o una
  carpeta entera, dentro de la carpeta del ZIP en la que se está) y **Quitar**
  (Supr), que rehacen el ZIP aparte (`COMPRIM.$$$`) copiando lo de antes tal
  cual, sin descomprimirlo (también lo cifrado, sin la contraseña), y lo
  cambian por el de antes; dos clics en un archivo lo sacan a
  `\COMPRIM.TMP` y lo abren con lo suyo (`EQUIPO /ABRIR`); **arrastrarlo
  fuera** de la ventana lo saca al lado del ZIP y, si se suelta en el tapiz, el
  escritorio le pone su acceso (la llamada 171); Propiedades; Nuevo y Abrir
  (el menú del botón secundario en lo vacío); la rueda; la barra de progreso
  con «Cancelar» (y Esc).
- **El explorador** (`uequipo.cas`, marcado «(ZIP)»): en el menú del botón
  secundario de cualquier archivo o carpeta, **«Comprimir en ZIP»** (lo
  elegido, a una lista `X:\ZIPLISTA.TMP`, y `COMPRIM /COMPRIMIR` la convierte
  en `NOMBRE.ZIP` al lado, sin pisar ninguno: `NOMBRE2.ZIP`...); y en un `.ZIP`,
  **«Extraer todo...»** (`COMPRIM /EXTRAER`: a la carpeta de al lado, y la
  abre). Mientras Comprimidos trabaja, el explorador no se queda parado y, al
  acabar, vuelve a mirar la carpeta. (Con ellas, el menú lleva 13 opciones: el
  tope de `emergente.cas` pasa de 12 a 16, «(ZIP)»; la 0.8.5 ya lo sube a 32.)
- **Las clases** (`exoper.cas`, «(ZIP) (MIRADOR)»): `de_paquetes` dice
  `ZIP=\COMPRIM.BIN` y las imágenes con el Mirador; vale **si el programa
  está** (en `\HISPA` o en la raíz de la unidad del sistema), donde
  `ASOCIA.TXT` no dice nada o dice lo de fábrica de antes (el Mirador de la
  oficina); lo que el usuario haya elegido con «Abrir con...» manda.
- **ZIP y UNZIP** (en la Consola y en el intérprete), al estilo de Info-ZIP:
  `ZIP [-0..-9] [-q] A.ZIP RUTA...` (las carpetas, con todo lo de dentro; lo
  que ya esté, se pone al día), `ZIP -d A.ZIP NOMBRE...` (con `*` y `?`),
  `UNZIP [-o] [-q] [-P CLAVE] [-d CARPETA] A.ZIP [NOMBRE...]`, `UNZIP -l` y
  `UNZIP -t`. Sin `-P`, la contraseña se pregunta (con asteriscos); Ctrl+C
  para.
- **Lo que lee**: deflate y guardado; **ZIP64** (el directorio y cada
  miembro); los nombres en **UTF-8** (con su marca o el extra 0x7075 de
  Info-ZIP) y en la **página 437** (lo de MS-DOS; los de Unix sin marca, si son
  UTF-8 válido, como UTF-8); **ZipCrypto** y el **AES de WinZip** (AE-1 y
  AE-2, de 128, 192 y 256 bits, con su verificador y su firma HMAC-SHA1);
  los autoextraíbles (lo de delante se corre). **Lo que hace**: deflate (nivel
  6; 0 a 9 en ZIP), guardado si no se gana, ZIP64 cuando hace falta, nombres
  en UTF-8 con su marca y «hecho en Unix» (así el `unzip` de Linux no los pasa
  de la página 437), carpetas con su fecha. Sin cifrar al escribir (no se pidió).
- **Los nombres de lo que se saca**, de **8+3** (el núcleo aún no escribe
  nombres largos): «Informe largo ñandú.txt» queda `INFORM~1.TXT` (como
  Windows, sin pisar ninguno que ya esté); los que ya son de 8+3 (`LEEME.TXT`,
  `NIÑO.TXT`) se quedan, y una carpeta que ya está se aprovecha. Las letras con
  tilde que la página 437 no tiene en mayúscula pierden la tilde; las fechas,
  las de ahora (no hay llamada para ponerlas).
- **La seguridad** (los ZIP vienen de Internet): los nombres con `..`, que
  empiezan por `/` o `\`, con letra de unidad o `:`, con letras de control,
  vacíos a medias o de más de 32 carpetas **se ven en rojo y no se sacan nunca**
  (lo bueno del mismo ZIP sí); los enlaces simbólicos, tampoco; los ZIP cuyos
  datos se pisan (la **bomba solapada** de Fifield: dos entradas sobre los mismos
  datos) no se abren; topes de **65000 miembros**, **2 GB** descomprimidos en
  una tanda y una proporción de 1100 a 1 en los de más de 16 MB; al
  descomprimir **nunca se escribe más de lo que dice el directorio** (un
  miembro que «miente» se para ahí y no se queda), y lo que sale mal se borra;
  al juntar carpetas se baja como mucho 32 niveles (y el ZIP que se está
  haciendo no se mete en sí mismo).

### El Mirador (`MIRADOR.BIN`, el paquete «mirador»)

`castel/nucleo32/mirador/mirador.c`, con **stb_image** (`terceros/stb`) y
la ventana y la biblioteca de C de Comprimidos. Lee BMP, PNG, JPG, **GIF
(animados: cada cuadro con su tiempo)**, TGA, PSD y PNM, y los **ICO y CUR**
con un lector propio (el más grande y de más colores de los que lleva: un PNG
dentro, o el BMP de doble alto con su máscara).

- **Ajustar** (a la ventana, sin agrandar las pequeñas) y **1:1**; la **rueda**
  acerca y aleja **donde está la flecha**; `+` y `-`; arrastrar la mueve. Al
  alejar se lee de la imagen a la mitad, a la cuarta parte... (cada punto, la
  media de cuatro) con el bilineal; al acercar, los puntos tal cual. Lo
  transparente, sobre cuadros grises.
- **Girar** (R, y Mayús+R al otro lado; todos los cuadros de un GIF); las
  **flechas**, las demás imágenes de la carpeta (Inicio y Fin: la primera y la
  última); **diapositivas** (F5: cada 4 segundos); **pantalla completa**
  (Intro, F, dos clics o «Completa»; Esc vuelve): una ventana sin marco que
  tapa la barra de tareas (la llamada 182, la de Win32). (F11 no llega: el
  núcleo da de F1 a F10.)
- **«Usar como fondo de escritorio»** (Más... o el botón secundario): la
  imagen, llenando la pantalla (lo que sobra, cortado por igual), va al
  núcleo con la **llamada 172** (nueva, `usuario.cas`), que la guarda en
  `FONDO.HPM` (con la cabecera de las miniaturas, «HPMI»; `\HISPA\FONDO.HPM`
  instalado, al lado de `DOCK.INI`: lo escribe el núcleo, así que en la 0.8.5 no
  choca con la zona protegida) y el escritorio la pinta (`escritorio.cas`,
  «(MIRADOR)»: centrada si la pantalla cambia de medida) y la vuelve a poner
  al arrancar. «Quitar el fondo de escritorio», o elegir Olas, Azul o Verde en
  Configuración, la quita (y borra `FONDO.HPM`).

### Los paquetes

| Paquete | Versión | Tipo | Lleva | Necesita |
|---|---|---|---|---|
| `comprim` | 1.0 | herramientas | `\HISPA\COMPRIM.BIN`, `ZIP.BIN`, `UNZIP.BIN`, `COMPRIM.TXT` (con la licencia de miniz), y su acceso `\HISPA\MENU\COMPRIM.MNU` y `.ICP` (en Herramientas) | base >= 0.8.4 |
| `mirador` | 1.0 | multimedia | `\HISPA\MIRADOR.BIN`, `MIRADOR.TXT` (con la de stb_image), y `\HISPA\MENU\MIRADOR.MNU` y `.ICP` (en Multimedia) | base >= 0.8.4 |

Los hacen `castel/nucleo32/comprim/paquete.sh` y `mirador/paquete.sh` (con
`HPQ=` el `hpq.py` de la 0.8.5, que pone el tipo con `--tipo`), y están en
`OPCIONALES` de `tools/hpq.py` (con lo de la 0.8.5 que salta los que no tienen
sus archivos, para que cada `paquete.sh` haga solo lo suyo; al juntar con la
0.8.5, `comprim` y `mirador` van a `TIPO_POR_NOMBRE`). El explorador nuevo
(«Comprimir en ZIP», las clases) va en `equipo`, y la llamada 172, en el núcleo
(`base`): con lo de antes, Comprimidos y el Mirador van igual (se abren desde
el menú Inicio) y «Usar como fondo» dice que no se ha podido.

### Probarlo

`SOLO=zip castel/pruebas.sh` (la parte 27, unos 6 minutos: el motor en Linux
con el fuzz, y dos arranques de QEMU) y `SOLO=mirador castel/pruebas.sh` (la
28, unos 2 minutos); el motor solo, `castel/nucleo32/comprim/prueba/prueba.sh
[VUELTAS]`. Lo que miran: un ZIP del `zip` de Linux sacado con el nuestro y
al revés, **igual octeto a octeto** (`diff -r`, con la carpeta vacía, el
archivo vacío y los nombres con eñe); `-0` y `-9`; ZipCrypto de `zip -P`; el AES
de WinZip (hecho en Python con `cryptography`: AE-1 y AE-2, 128, 192 y 256, y
uno con un octeto tocado, que descubre la firma); ZIP64 (el de `zipfile` y uno
nuestro de 4,2 GB disperso, que comprueba `unzip -t`); la página 437 y UTF-8;
añadir y quitar (también en uno con AES); los malos (`../`, `/etc/`, `C:/`,
`a\..\..\`, 40 carpetas, la bomba solapada, el tope de lo descomprimido, el que
miente y el CRC cambiado); y **el fuzz** (`prueba/fuzz.py`: ZIP cambiados al
azar que se abren, se prueban, se sacan y se rehacen con ASan y UBSan; 3000
vueltas sin un fallo). En Hispa-Pentium: las órdenes en el intérprete (lo
sacado, igual octeto a octeto que lo de Linux, y el ZIP hecho allí, bueno para
el `unzip` de Linux) y la ventana desde el explorador, con capturas; y el
Mirador con sus seis imágenes de prueba, el tapiz y otro arranque.

## 14 tredecies. Los usuarios, sus contraseñas y sus carpetas (USUARIOS)

*22/11/2026, rama `usuarios` («usuarios con contraseña y carpetas propias»,
METAS; y lo que quedaba de la revisión de seguridad del 21/11: la serie del
catálogo, el pozo del azar y SSHD con los usuarios). Lo cambiado en archivos
de todos lleva la marca «(USUARIOS)»; lo nuevo, en `cuentas.cas` (los
usuarios y la sesión), `entrada.cas` (la pantalla de entrada), `pozo.cas` (el
azar), `ucuentas.cas` (`USUARIOS.BIN`) y `hispac/argon2.c` (`ARGON2.BIN`).*

### Cómo se usa

- **La pantalla de entrada.** Con el escritorio: los usuarios, cada uno con su
  cara (un color y una señal de 1 a 10 puntos), su nombre y su tipo; el elegido,
  con un borde grueso, una flecha y su nombre en negrita (nada depende solo
  del color). Las flechas cambian de usuario; con contraseña se escribe (salen
  puntos) e Intro o «Entrar»; sin ella, Intro. Abajo, «Reiniciar» y «Apagar».
  Va por delante de todas las ventanas (también de las que salgan luego) y se
  lleva todas las teclas: ni el logo, ni Alt+Tab, ni Ctrl+Alt+Supr la saltan
  (`Ventanas.cortina`).
- **Entra solo** el usuario que lo tiene marcado y no tiene contraseña (la
  biblioteca del HP Mini: un usuario «Biblioteca», normal, sin contraseña y
  «Entra solo al encender»). Si no hay ninguno así, la pantalla.
- **Cerrar sesión** (menú Inicio, «Apagar el equipo» › Cerrar sesión, o
  logo+L): se cierran sus programas (los que queden se acaban: los suyos, no
  los del sistema) y sale la pantalla de entrada, para él o para otro (aunque
  haya uno que entra solo). Al entrar, lo suyo: el dock, lo fijado en el menú
  Inicio, los accesos del tapiz (de su carpeta de ajustes) y «Hola, Bea».
- **Configuración › «Usuarios...»** (`USUARIOS.BIN`; una sección aparte: el
  Panel de control la abre con `\USUARIOS.BIN`): la lista (nombre, tipo, si
  tiene contraseña, si entra solo; «(usted)» detrás del suyo), y del elegido: el nombre, el
  tipo, la imagen, entrar solo, guardar y quitar; la contraseña (la de ahora,
  si es la suya; la nueva dos veces), «Quitarla»; y «Usuario nuevo». Un
  administrador lo hace todo; uno normal, su contraseña y su imagen.
- **En la Consola** (y por SSH), las mismas cosas: `USUARIOS` (la lista; con el
  escritorio, la ventana), `USUARIOS /LISTA`, `USUARIOS /NUEVO nombre [/ADMIN]
  [/SOLO]` (pregunta la contraseña con asteriscos; Intro, sin ella), `USUARIOS
  /CLAVE nombre`, `/QUITA nombre`, `/TIPO nombre ADMIN|NORMAL`, `/IMAGEN nombre
  N`, `/SOLO nombre SI|NO`.
- **Sin escritorio** (`ordenes` en la línea del cargador): «Usuario:» y
  «Contraseña:» (con asteriscos) en la consola de texto (si entra uno solo, sin
  preguntar). Al acabar el intérprete (SALIR) se sale, y otra vez la entrada.
  **La consola del núcleo** (la de `lanzar`, `dir`... sección 9) es para un
  administrador: uno normal entra derecho al intérprete y, al salir, sale.
- **La migración**: un sistema de antes (sin `USUARIOS.TXT`) tiene el usuario de
  `HISPA.INI` como administrador, sin contraseña y entrando solo: todo sigue
  como estaba. `USUARIOS.TXT` no se escribe hasta que se cambia algo; entonces
  cada uno recibe su carpeta. Sin sistema instalado (la memoria USB de
  arranque, el CD) no hay usuarios.

### Lo de cada uno

- **Su carpeta**: `\USUARIOS\<CARPETA>\` (las letras y cifras del nombre, en
  mayúsculas, hasta 8: `ANA`, `BIBLIOTE`), con `DOCUMENT` (Mis documentos: el
  menú Inicio los busca ahí y, si no hay ninguno, abre esa carpeta en Mi
  equipo), `ESCRITOR` y `AJUSTES` (`DOCK.INI`, `INICIO.INI`,
  `ATAJOS.INI`, y `AUTORIZA.TXT`: sus llaves de SSH). **Solo la leen y la
  escriben su dueño y el modo administrador** (permisos.cas: «acceso
  denegado» al abrirla, verla, escribir, borrar, llevarse algo, lanzar un
  programa de ella); `\USUARIOS` se mira, pero solo el núcleo hace carpetas en
  él. Quitar un usuario no borra su carpeta.
- **Tipos**: el **administrador** instala, repara y quita programas (PAQUETES:
  «solo un administrador puede instalar, reparar o quitar programas»; y el
  núcleo, además, no deja a un PAQUETES lanzado por uno normal escribir en
  `\HISPA`, salvo su serie y lo bajado), cambia la hora (la 67), pide el modo
  administrador (la 157, **con su contraseña**: en la ventanita del núcleo,
  en la consola o en el terminal de SSH; sin contraseña, el «Sí, dárselo» de
  antes), da de alta a los demás y enciende SSHD. El **normal**, lo suyo, y
  (desde la 0.8.11) **poner al día** lo instalado con el catálogo firmado
  (abajo, «Sin ningún administrador»). Siempre
  queda al menos un administrador (abajo). Lo que escribe un programa del sistema
  lanzado por un usuario normal tampoco vale en lo delicado: `GRUB.CFG`,
  `GRUBENV` (qué núcleo arranca) y `HISPA.INI` (ASISTE, ACTUALIZ:
  `regla_admin`), la configuración de SSHD, WG y TAILSCAL, toda la zona de
  PAQUETES e INSTALAR; ni la hora (la 67) ni el disco en crudo (la 64) de
  ASISTE e INSTALAR.
- **Quién es cada programa**: `Tarea.uid` (tareas.cas): el de quien lo lanza;
  lo que lanza el escritorio, del que ha entrado; lo que pone en marcha el
  núcleo (los servicios, lo del arranque), 0, el sistema (que no entra en
  ninguna carpeta de usuario).

### Sin ningún administrador (la 0.8.11, rama `sin-admin`, «(SIN-ADMIN)»)

*El HP Mini de la asociación, con la 0.8.10 instalada en el disco: un solo
usuario, «Biblio2», normal, y ningún administrador. Nadie podía cambiar
`C:\HISPA` (`RED.INI` para `Registro=SI`), ni dar de alta a nadie, ni
encender SSHD.*

- **Nunca más**: el núcleo (la 201) no quita ni hace normal al **último
  administrador con el que se pueda entrar** (sin contraseña o con un resumen
  que se entiende: uno con la contraseña rota no cuenta), y Configuración ›
  Usuarios ni le deja cambiar el tipo ni enseña «Quitar usuario»
  («No se puede: es usted, el que está dentro o el único administrador»). El
  Asistente y una instalación nueva no tienen USUARIOS.TXT: su usuario (el de
  `HISPA.INI`) es administrador, como siempre.
- **Antes**, si USUARIOS.TXT no tenía ningún «A», el núcleo hacía
  administrador al primero, sin que nadie lo decidiera y sin guardarlo. Ya
  no: lo decide quien está delante.
- **Recuperarlo** (`Cuentas.sin_administrador`): con usuarios y sin ningún
  administrador con el que se pueda entrar, **nadie entra solo** y la
  pantalla de entrada pone arriba «Este equipo no tiene ningún
  administrador» con dos botones: **«Crear un administrador (F2)»** (el
  nombre y la contraseña dos veces, al menos 4 letras; Tab, Intro, Esc) y,
  si el usuario elegido tiene contraseña, **«Hacer administrador a X
  (F3)»** escribiendo antes su contraseña. Al acabar, entra él. Sin
  escritorio, lo mismo en la consola de texto («1 crear un administrador
  nuevo / 2 hacer administrador a un usuario que tiene contraseña /
  Intro: ahora no»). Quien no quiera, entra como siempre (Biblio2 sigue
  siendo normal y, en cuanto hay administrador, vuelve a entrar sola).
- **Solo en la pantalla de verdad**: lo hace el núcleo (`entrada.cas` y
  `Usuario.recupera_admin_nuevo` / `recupera_admin_de`) con el teclado y la
  pantalla del equipo; no hay llamada al sistema para esto, así que ni un
  programa, ni SSH, ni la red pueden pedirlo. Y solo mientras no haya
  ninguno.
- **Lo que se exige, y por qué**: para hacer administrador a uno que ya
  está, **su contraseña** (que es él); **a uno sin contraseña, no** (Biblio2
  entra sola: sería darle el equipo entero a quien lo encienda en la
  biblioteca; para eso, crear uno nuevo, con contraseña). Para crear uno no
  se puede pedir más que estar delante: el disco no está cifrado y quien
  tiene el equipo en la mano ya puede arrancar otra cosa y leerlo todo
  («Lo que no cubre»), así que esto no abre nada que no estuviera abierto, y
  se cierra en cuanto hay un administrador.
- **Queda apuntado**: en el registro del núcleo («cuentas: no había ningún
  administrador: se crea «Carlos» (administrador, con contraseña) en la
  pantalla de entrada») y en **`\HISPA\USUARIOS.LOG`** (con la fecha y la
  hora; lo lee cualquiera, solo lo escribe el núcleo). Al arrancar, el
  registro dice cuántos administradores hay («cuentas: 1 usuarios
  (USUARIOS.TXT); administradores: 0»).
- **Un usuario normal pone al día el sistema** (`PAQUETES ACTUALIZA`, «Actualizar
  todo» de Programas y actualizaciones): solo instala lo que ha firmado el
  proyecto, así que no da poder a nadie, y así un equipo con solo usuarios
  normales recibe los arreglos. Con un catálogo **firmado** (también el de
  una carpeta: sin `CATALOGO.FIR`, no) y con su serie sin ir atrás (tampoco
  el de una carpeta); sin `/FORZAR`; nada de `INSTALA`, `QUITA` ni `REPARA`.
  PAQUETES se lo dice al núcleo (la **llamada 200, 6**, solo con el sello de
  PAQUETES) tras comprobar la firma, y desde ahí esa tarea escribe en la zona
  del sistema (`Tarea.firmada`, permisos.cas). Con una base de antes, la 200, 6
  no está y PAQUETES 1.8 lo dice.
- **Lo que lanza ACTUALIZ /BANDEJA es del que ha entrado**: ACTUALIZ /BANDEJA
  lo pone en marcha el núcleo al arrancar (es «del sistema», el usuario 0) y su
  «Verlas» abría «Programas y actualizaciones» también como el sistema: un
  usuario normal podía instalar y quitar lo que quisiera (también de una
  carpeta sin firma). Desde la 0.8.11, lo que lanza un programa del usuario 0
  que no es un servicio, con alguien dentro, es de ese alguien.
- **Para el HP Mini, con la 0.8.10**: PAQUETES 1.7 no deja poner al día a
  Biblio2... salvo por ese «Verlas»: con el cable puesto, al arrancar, la
  ventanita de abajo a la derecha «Hay actualizaciones» (sale en cuanto hay
  red, hasta 90 s, y se va sola al medio minuto) › **«Verlas»** › **«Actualizar
  todo»**, y reiniciar; al arrancar con la 0.8.11, la pantalla de entrada
  ofrece crear el administrador.

### Las contraseñas

- **Nunca se guardan**: en `\HISPA\USUARIOS.TXT` (un secreto: solo lo lee el
  núcleo; con el modo administrador se ve) va su resumen **Argon2id** (RFC
  9106; 12 MB de memoria, 3 pasadas, un hilo: lo que pide la OWASP), con una
  sal de 16 octetos del pozo del azar: `u=1|A|0|0|ANA|Ana|argon2id$12288$3$<sal>$<resumen>`.
  Cada resumen lleva su memoria y sus pasadas (se pueden subir sin perder las
  de antes). Se escribe por `USUARIOS.NUE` (si se va la luz, queda uno entero).
- **Las resume `ARGON2.BIN`** (C, Monocypher 4: el núcleo es de Castel, sin
  números de 64 bits): el núcleo lo pone en marcha de `\HISPA` cada vez,
  le da el pedido por la llamada 209 (solo a esa tarea, con su sello: un
  ARGON2.BIN lanzado a mano no recibe nada) y recoge los 32 octetos; no toca
  el disco, y borra la memoria al acabar. La contraseña se resume en UTF-8
  (desde la pantalla, en la página 437, la pasa él): la misma por SSH. En QEMU
  tarda unos 0,7 s; en un Pentium M, algo menos.
- **Los intentos malos** (la pantalla, el modo administrador, SSH, todos
  juntos): desde el tercero seguido, una espera que dobla cada vez (hasta un
  minuto).
- **Sin `ARGON2.BIN`** no se puede entrar con contraseña («falta ARGON2.BIN»);
  sin contraseña, sí.

### Lo que no cubre (y por qué)

- **El disco leído desde otro sistema.** Las carpetas y `USUARIOS.TXT` los
  guarda el núcleo de Hispa-Pentium: quien saque el disco y lo lea en otro
  equipo (o arranque otro sistema desde una memoria USB, o cambie la línea de
  GRUB) lo lee todo, porque **no hay cifrado**. Las contraseñas no se pueden
  sacar del resumen (Argon2id, con su sal), pero los documentos están en
  claro. Para eso haría falta cifrar el disco o las carpetas (queda por hacer).
- **ClicGest**: su sesión guardada (`\HISPA\CLICGEST.SES`) es una para todo
  el equipo: quien abra ClicGest con otro usuario entra con la sesión de quien
  marcó «recordarme» (habría que llevarla a la carpeta de cada uno: en
  ClicGest, que tiene su repositorio). Y «Salir» no corta la sesión en el
  servidor: la API de ClicGest no tiene `/api/v1/admin/logout` (se corta desde la
  web, en las sesiones por equipo).
- Un servicio que lanza a mano un usuario (TAILSCALE /VENTANA desde la bandeja)
  es de ese usuario: si es normal, no cambia la configuración del túnel.

### El azar del núcleo (pozo.cas)

Cada interrupción (el reloj, el teclado, el ratón, la red) y cada lectura del
disco echan el momento exacto (el contador de ciclos) a un anillo; al pedir
azar se mezcla con SHA-256 con el estado de antes, el contador de ciclos,
RDRAND (si el procesador lo tiene), los tics y la fecha; lo que sale es el
SHA-256 del estado con un contador, y el estado cambia detrás. La semilla de
una vez a otra va en `\HISPA\AZAR.SEM` (secreto: solo el núcleo): se hace en
el primer arranque y se cambia al apagar (en los demás arranques el disco no se
toca: las pruebas que comparan el disco octeto a octeto siguen valiendo); dos
arranques con la misma semilla no dan el mismo azar, por el momento de cada
interrupción y RDRAND. Los programas lo piden con la **llamada 210**
(hasta 256 octetos); lo usan TLS.BIN (con lo suyo), SSH, SSHD, WG y TAILSCAL
(`h_azar`, en hispac/hispa.c), WIFI.BIN (las claves de WPA2: la SNonce;
`hl_azar`) y las sales de las contraseñas. Con un núcleo de antes, cada uno
sigue con su azar de siempre.

### SSH con los usuarios

`SSHD` (sección 14 quinquies), con usuarios: se entra con el nombre de un
usuario y **su** contraseña (la comprueba el núcleo, la llamada 202), o con
una llave de su `\USUARIOS\<CARPETA>\AJUSTES\AUTORIZA.TXT` (un administrador,
también con las de `\HISPA\SSH\AUTORIZA.TXT` de antes); los que no tienen
contraseña, solo con llave. El intérprete que se lanza es de ese usuario. La
contraseña de `SSHD /CLAVE` de antes vale solo para un administrador que aún no
tiene la suya (la migración); con usuarios, `SSHD /CLAVE` dice que se use la de
cada uno. Encender, apagar y el puerto, solo un administrador.

### Las llamadas (usuario.cas)

| | |
|---|---|
| 200 | lo de los usuarios: 0, cuántos (0: sin usuarios); 1, la ficha número ECX (64 octetos: `Ficha_usuario`) a EDX; 2, el número del de la tarea; 3, ¿administrador?; 4, su carpeta; 5, el que ha entrado; 6 (0.8.11, solo PAQUETES), un usuario normal pone al día con el catálogo firmado: desde ahí escribe en la zona del sistema |
| 201 | (solo `USUARIOS.BIN`) crear, quitar, cambiar, la contraseña: un `Pedido_usuario` |
| 202 | (solo `SSHD.BIN`) ¿es esa su contraseña? / el de una llave ya comprobada: el siguiente programa que lance será suyo |
| 209 | (solo el `ARGON2.BIN` que pone el núcleo) el pedido y el resumen |
| 210 | azar del pozo del núcleo (hasta 256 octetos) |

Los envoltorios, en `llamadas.cas` (`hay_usuarios`, `ficha_usuario`,
`mi_usuario`, `soy_administrador`, `mi_carpeta`, `pedir_usuarios`,
`azar_del_sistema`) y en `hispac/hispa.h` (`SC_USUARIOS`, `SC_ENTRAR_SSH`,
`SC_AZAR`).

### Las pruebas

`SOLO=usuarios castel/pruebas.sh` (la parte 38, `pruebas_usuarios.sh`):
ARGON2 en Linux con ASan y UBSan (el vector de la RFC 9106, la página 437 y
UTF-8, 2.000 pedidos al azar) y la serie de `hpq.py`; un sistema de antes que
da de alta usuarios (y el resumen de Ana hecho en QEMU es el mismo que el de
Linux; ni rastro de las contraseñas en el disco); el usuario normal que no lee
ni escribe la carpeta de otro, ni lanza sus programas, ni lee `USUARIOS.TXT`
ni `AZAR.SEM` ni el disco en crudo, ni pone la hora, ni pide el modo
administrador, ni instala, ni enciende SSHD; la entrada en texto (mala y
buena) y el modo administrador con su contraseña; el catálogo con la serie 50
rechazado tras el de la 100; el azar distinto en cada arranque; la pantalla de
entrada con el escritorio (capturas: Ctrl+Alt+Supr y el logo no la saltan; la
contraseña mala; cerrar la sesión y entrar como Bea, «Hola, Bea»); y SSH con
OpenSSH (Bea con su contraseña entra y es Bea, y no lee lo de Ana; con otra,
no; Biblioteca sin contraseña, no; Ana con la llave de su carpeta).

## 14 quattuordecies. El Panel de control y la hora por Internet (PANEL)

*22/11/2026. Todo lo cambiado lleva la marca «(PANEL)»; lo de la hora,
también «(NTP)». Lo pidió Carlos con la hoja de ruta (docs/pentium/METAS.md:
«Panel de control completo» y «NTP: la hora por Internet»).*

| | |
|---|---|
| ![Configuración: el Panel de control, con un icono por sección](pentium/panel/configuracion.png) | ![Fecha y hora: la zona, el horario de verano y la hora por Internet](pentium/panel/fecha.png) |
| ![Ratón: la velocidad, el doble clic con su prueba, zurdos y la rueda](pentium/panel/raton.png) | ![Personalización: el tema Grafito, con su contraste, y el tapiz verde](pentium/panel/personaliza.png) |
| ![«¡Ojo!»: Internet dice una hora muy distinta (aquí, un servidor que miente)](pentium/panel/salto.png) | ![Energía: apagar la pantalla, la batería baja y el botón de encendido](pentium/panel/energia.png) |
| ![Teclado: el latinoamericano, con «{ñ¡» en el campo de prueba](pentium/panel/teclado.png) | ![El botón de encendido (en QEMU, system_powerdown): «Apagar el equipo»](pentium/panel/boton.png) |

### Configuración es el Panel de control

**Configuración** (el menú Inicio, el del tapiz, el dock) ya no es un cuadro
de botones: es el **Panel de control**, un icono grande con su nombre por
sección (cada icono con su forma, `iconpanel.cas`: el calendario, la
pantalla, el altavoz, el ratón, el teclado, las rayitas de la señal, la
pila, la caja, la paleta, el chip y la «i»), con lo que hay arriba (la
versión, la pantalla y la memoria, como antes). Se abre con un clic, o con
las **flechas** (el borde azul grueso va de icono en icono) e **Intro**; Esc
lo cierra.

| Icono | Lo que abre |
|---|---|
| Fecha y hora | el Panel de control (`PANEL /FECHA`) |
| Pantalla | la medida de la pantalla, del núcleo (sección 10, como «Cambiar...» antes) |
| Sonido | `SONIDO /VENTANA` (sección 14 decies) |
| Ratón, Teclado, Red y Wi-Fi, Energía, Personalización | el Panel de control en esa sección (`/RATON`, `/TECLADO`, `/RED`, `/ENERGIA`, `/PERSONALIZA`) |
| Programas | «Programas y actualizaciones», en Instaladas (`PROGRAMA /INSTALADAS`, sección 13) |
| Dispositivos | el Administrador de dispositivos (`DISPOSIT.BIN`) |
| Acerca de | «Acerca de Hispa-Pentium», del núcleo |

El **Panel de control** (`PANEL.BIN`, `upanel.cas`, con `controles.cas` y la
letra grande) tiene las secciones a la izquierda (también con Ctrl+Tab, o
arriba y abajo) y lo de cada una a la derecha. **Todo se pone al momento y
se guarda**: el núcleo lo aplica y lo escribe en `PANEL.INI`, y lo vuelve a
poner al arrancar (`preferencias.cas`). Nada va solo por el color: lo
elegido lleva «(elegido)» o un borde grueso; las casillas, su X; la
velocidad, sus casillas y «5 de 10».

- **Fecha y hora**: la hora de ahora; la **zona horaria** (13: Europa/Madrid
  —la de siempre—, Canarias, Lisboa, Londres, París/Roma/Berlín, Atenas, UTC,
  Ciudad de México, Bogotá/Lima/Quito, Caracas, Buenos Aires/Montevideo,
  Nueva York y Los Ángeles: `zonas.cas`), **cambiar solo al horario de
  verano** (el de la UE o el de EE. UU.), **poner en hora por Internet**
  (al arrancar y cada 4 horas), **«Sincronizar ahora»**, cómo fue la última
  vez y **ponerla a mano** (dd/mm/aaaa y hh:mm:ss, con «Ahora»). Lo que mueve
  el reloj (la zona, el horario de verano, ponerla a mano y una hora de
  Internet muy distinta) **pide el modo administrador** (la 157: lo pregunta
  el núcleo). Al cambiar de zona, el reloj se mueve con ella (sigue siendo la
  misma hora universal).
- **Ratón**: la **velocidad de la flecha** (de 1 a 10: cada punto, de 2 a 22
  octavos, con lo que sobra guardado para el siguiente; `raton.cas`), el
  **doble clic** (de 0,2 a 0,9 s: `Ventanas.tics_doble`) con **una carpeta
  de prueba** que se abre con dos clics, **para zurdos** (los botones
  cambiados en el núcleo: para todos los programas) y **la rueda**: 3, 6, 9,
  12 o 15 renglones por paso (los programas desplazan tres por paso; el
  núcleo les da dos, tres... pasos por cada uno del ratón: vale para todos
  sin tocarlos, también el Navegador y los de Windows).
- **Teclado**: la **distribución** (española, **latinoamericana** —nueva en
  `consola.cas`: la ñ en su sitio, el acento a la derecha de la P, ¿ junto
  al 0, @ con Alt Gr y la Q— o de EE. UU.), el **retardo** y la **velocidad
  de repetición** (en el teclado PS/2, la orden F3h; en los USB,
  `usbhid.cas`), **Bloq Num al arrancar** (con su luz) y un campo para
  probarlo.
- **Red y Wi-Fi**: cómo está la red (con su IP), **por dónde va**
  (Automático, Cable o Wi-Fi: lo de la fila «Red» de antes, que guarda
  RED.BIN en RED.INI) y los botones «Redes Wi-Fi...» (REDWIFI.BIN) y
  «Tailscale...».
- **Energía**: **apagar la pantalla** tras 1, 5, 10, 15, 30 o 60 minutos sin
  tocar nada (o nunca, lo de siempre: se pone negra con una ventana encima
  de todo —sin DPMS aún: la luz de la pantalla sigue encendida— y vuelve con
  el ratón o una tecla); **con la batería baja, sin cable, apagar el
  equipo** (al 3, 5 —lo de siempre—, 10 o 15 %; avisa 5 puntos antes; dos
  lecturas seguidas, para que una mala no lo apague; el apagado de siempre,
  que espera a los programas sin guardar) y **el botón de encendido**:
  apagar (lo de siempre), preguntar («Apagar el equipo») o nada. El botón lo
  mira **ACPI.BIN** (la versión 2 de su `pe_energia`, con `boton`): PWRBTN_EN
  puesto y PWRBTN_STS mirado y borrado en cada vuelta. En QEMU va
  (`system_powerdown`); en los equipos que no pasan al modo ACPI hasta
  apagar, el botón lo atiende la BIOS (SMI) y no llega.
- **Personalización**: el **tema** de los colores —el título de la ventana
  activa, la barra de tareas, la bandeja y sus botones—: **Azul** (el de
  siempre, tal cual), **Azul intenso**, **Verde bosque**, **Grafito**,
  **Granate** y **Alto contraste** (negro, letra blanca, la ventana activa
  con su borde amarillo en la barra), con una muestra y **el contraste de la
  letra medido** (WCAG: la blanca sobre el color más claro de cada
  degradado, la barra, la bandeja y sus botones: 4,6 a 1 el que menos de los nuevos, 17,4 el alto contraste; el de
  siempre, 4,7 en medio del título y 3,4 arriba, se deja como estaba); el
  **tapiz** (Olas, Azul, Verde, o **«Una imagen...»**: abre el Mirador, que
  la pone con «Usar como fondo de escritorio») y **ver el dock**.

### Lo que pone el núcleo: `preferencias.cas` y la llamada 174

| EAX | Qué | Devuelve |
|---|---|---|
| 174 | (PANEL) **un ajuste del Panel de control**: EBX la clave (`AJ_...`), ECX el valor nuevo (0xFFFFFFFF: solo leerlo). Leer, cualquiera; cambiar, el Panel de control (su sello, `SELLO_PANEL`) o el modo administrador; la zona horaria y el horario de verano, solo el modo administrador; lo de la hora por Internet que enseña el Panel, también HORARED.BIN (`SELLO_HORA`) | el valor que queda, `DENEGADO` o `NO_VALE` |
| 175 | (PANEL, NTP) **la hora exacta**: EBX = 0, el reloj del PC en segundos desde el 1/1/2000 a las 0:00 (la FAT va de dos en dos); EBX = 1, ponerlo a ECX: lo de la 67 (los servicios, el asistente, INSTALAR y el modo administrador) y HORARED.BIN, que **no lo puede atrasar más de 2 horas** sin el modo administrador (una, el cambio al horario de invierno) | el reloj, o 0 / `DENEGADO` |

Las claves (`preferencias.cas` y, para los programas, `panelaj.cas`, aparte
de `llamadas.cas` para que los que no lo usan no cambien):

| Clave | | Valores (lo de siempre) | En PANEL.INI |
|---|---|---|---|
| 1 | velocidad del ratón | 1 a 10 (5) | `raton_velocidad` |
| 2 | doble clic | 20 a 90 centésimas (45) | `raton_doble` |
| 3 | zurdos | 0 o 1 (0) | `raton_zurdo` |
| 4 | renglones de la rueda | 3, 6, 9, 12, 15 (3) | `raton_rueda` |
| 5 | distribución del teclado | 0 EE. UU., 1 española, 2 latinoamericana (la de HISPA.INI) | `teclado` |
| 6, 7 | retardo y velocidad de repetición | 0 a 3 (1: 500 ms); 2 a 30 por segundo (25) | `teclado_retardo`, `teclado_ritmo` |
| 8 | Bloq Num al arrancar | 0 o 1 (1) | `bloq_num` |
| 9 | apagar la pantalla | minutos (0: nunca) | `pantalla_apagar` |
| 10 | apagar con la batería baja | % (5; 0: nunca) | `bateria_apagar` |
| 11 | el botón de encendido | 0 apagar, 1 preguntar, 2 nada (0) | `boton_encendido` |
| 12 | el tema | 0 a 5 (0) | `tema` |
| 13 | el tapiz | 0 olas, 1 azul, 2 verde (al leer, 3: una imagen) | `tapiz` (la línea del cargador, `tapiz=`, va antes) |
| 14, 15 | el dock; por dónde va la red | (en DOCK.INI y en RED.INI, como antes) | — |
| 16, 17, 18 | la zona; la hora por Internet; el horario de verano solo | 0 a 12 (0); 0 o 1 (1); 0 o 1 (1) | `zona`, `hora_internet`, `verano_automatico` |
| 19 | el reloj lleva el horario de verano | 0, 1 (2: no se sabe aún) | `verano_puesto` |
| 20, 21, 22 | la última puesta en hora, cómo fue, lo que iba mal | (solo en memoria) | — |

`PANEL.INI` va en `\HISPA` (sin instalar, en la raíz de la memoria) y **lo
escribe solo el núcleo** (en la zona protegida, `PANEL.INI`: nadie); guarda
también tal cual la línea **`ntp=`** (los servidores de la hora,
`nombre[:puerto],...`), que lee HORARED.BIN. El escritorio lo lee al
arrancar (`lee_preferencias`), después de `HISPA.INI` (su teclado va antes
que el del asistente). Los colores del tema van a `Ventanas` (el título) y a
`Preferencias.tema` (la barra, que pinta el escritorio); el ratón, a
`Raton.velocidad` y `Raton.zurdo`; el doble clic, a `Ventanas.tics_doble`;
la rueda, a `Ventanas.pasos_por_paso`; el teclado, a
`Consola.pon_distribución`, `pon_repetición` y `pon_bloq_num` y a
`Usbhid.repite_tras` y `repite_cada`.

### La hora por Internet: HORARED.BIN

`HORARED.BIN` (`uhorared.cas`, con `ntp.cas` y `zonas.cas`; el nombre, para
no chocar con la orden HORA del intérprete) es un cliente **SNTP** (RFC 4330:
NTP por UDP, el puerto 123) sobre los puertos UDP que RED.BIN ya daba a los
programas (`Redes.udp_abrir`, `udp_enviar`, `udp_recibir` y
`cerrar_conexión`: no ha hecho falta tocar RED.BIN; quien haga winsock UDP
—la rama win32-juegos— usa lo mismo). **No es un servicio**: tiene su sello
(`SELLO_HORA`, por la ruta, como los demás programas del sistema), que solo
le deja poner la hora (la 175) y apuntar lo suyo en el Panel (la 174).

- **El escritorio lo pone en marcha al arrancar** (`HORARED /VIGILAR`, de
  la carpeta del sistema; si no está, nada). En cuanto hay red (lo mira con
  la 97, sin despertar a RED.BIN), pregunta la hora y la pone; luego, **cada
  4 horas** (si falla, a los 15 minutos; sin red, mira cada 10 s); y **cada
  minuto mira el horario de verano** (en la UE, el último domingo de marzo a
  la 1:00 UTC y el de octubre: una hora más o una menos, justo al cambiar el
  segundo), aunque no haya red. Si el equipo estaba apagado al cambiar, lo
  pone al arrancar (lo que lleva el reloj se guarda: `verano_puesto`).
- **Los servidores**: `hora.roa.es` y `minuto.roa.es` (la hora oficial de
  España, del Real Instituto y Observatorio de la Armada), `es.pool.ntp.org`
  y `pool.ntp.org`; o los de la línea `ntp=` de PANEL.INI. Se pregunta a
  todos (2 s cada uno como mucho), con una galleta en el «transmit» que la
  respuesta tiene que traer en el «originate» (modo 4, estrato de 1 a 15,
  sin «no sincronizado»); la hora es la de su «transmit» más la mitad de la
  ida y vuelta (sin lo que tardó él).
- **El reloj del PC lleva la hora de aquí** (como el DOS y Windows: la FAT y
  la barra de tareas la usan tal cual): la universal más la zona y, en
  verano, una hora. **Se guarda en la CMOS** (la llamada 175, con los
  segundos de uno en uno, justo al empezar el segundo: un segundo arriba o
  abajo, lo que da la CMOS).
- **Ajuste suave**: hasta 2 minutos, un segundo cada diez (al cambiar el
  segundo del reloj, uno más o uno menos); más, de una vez.
- **En la Consola**: `HORARED` (cómo está: la zona, el verano, la última
  vez), `HORARED /AHORA [servidor[:puerto],...]` (ya; si la red no está en
  marcha, la pone), `HORARED /AHORA /FORZAR` (con ADMIN: aunque vaya muy
  distinta) y, para las pruebas, `HORARED /ATRASA h`. Lo que hace lo dice por
  la salida (`hora: ...`; en el escritorio, el puerto serie).

### NTP puede mentir: lo que se hace (la seguridad)

NTP va **sin cifrar ni firmar** (NTS, con TLS, sería lo siguiente): quien
esté en medio, o un servidor malo, puede decir la hora que quiera. Y la hora
la usa TLS.BIN para mirar las fechas de los certificados: **llevar el
reloj atrás haría pasar uno caducado** (o revocado y caducado); llevarlo
adelante, que ninguno valga. Lo que se hace, por capas:

1. **Varios servidores, y de acuerdo.** Si contestan dos o más, al menos dos
   tienen que decir lo mismo (2 s arriba o abajo); si no, **no se toca nada**
   («los servidores no dicen lo mismo»). Con uno solo (los demás callados), se
   le cree solo dentro de lo de abajo.
2. **Un suelo y un techo.** Nada de antes del día en que se hizo esta versión
   (`Zonas.DÍA_HECHO`, el 22/11/2026: como la fecha de compilación de
   TLS.BIN) **ni del último día en que TLS comprobó una cadena buena**
   (`TLS.HOR`), ni de 30 años después: «no puede ser: no se cree».
3. **Solo, poco.** Con el reloj del PC creíble (de después de ese suelo), la
   hora de Internet **solo se pone sola si va 15 minutos o menos** (arriba o
   abajo: un reloj de verdad no se va más, y el cambio de verano es aparte).
   Más, la decide quien está delante: **Panel de control > Fecha y hora >
   «Sincronizar ahora»** dice «Internet dice ...: el reloj del equipo va
   atrasado 2 d 0 h. ¿Ponerla? (Si no la espera, puede ser un engaño)», y
   «Ponerla» **pide el modo administrador**. Con el reloj del PC no creíble
   (la pila gastada: arranca en el 2000), se le cree a Internet (con el suelo
   de arriba): es el mismo riesgo que ya tenía TLS con la cabecera `Date`, y
   menor (varios servidores, el suelo de TLS.HOR).
4. **El núcleo, por si acaso.** La 175 no deja a HORARED.BIN atrasar el reloj
   **más de 2 horas** sin el modo administrador, aunque HORARED tuviera un
   fallo; y un HORARED.BIN que no sea el de la carpeta del sistema no tiene
   sello: ni pone la hora ni apunta nada.
5. **TLS no se fía de un reloj de antes de TLS.HOR** (nuevo en `tls.c`,
   marcado «(NTP)»): si el reloj del PC dice un día de antes del último con
   una cadena buena, no lo cree (lo apunta) y pide la hora por la cabecera
   `Date`, que tampoco puede ser de antes. Así, **aunque NTP mintiera y se
   le hiciera caso, no colaría un certificado caducado antes de ese día**.

Lo que queda: entre el último día bueno de TLS.HOR y hoy, un NTP que mienta
podría atrasar el reloj hasta 15 minutos (o lo que diga quien tenga el modo
administrador); y lo que se adelanta no tiene suelo (como mucho, que no
valga ningún certificado hasta que se arregle a mano). NTS (NTP con TLS) o
pedir la hora por HTTPS a actualiza.hispados.es (con la cadena ya
comprobada) lo cerrarían.

### Las pruebas

`SOLO=panel castel/pruebas.sh`, la **parte 34** (`castel/pruebas_panel.sh`;
la 33 es la de win32-juegos): con servidores NTP de mentira
(`nucleo32/ntp_prueba.py`: dos que dicen la hora de verdad, uno el
1/1/2001, uno dos días por delante y uno que no contesta) y los HTTPS de
`tls/servidor_https.py`, y el reloj de QEMU cinco minutos adelantado:

- **En la Consola**: una copia de HORARED.BIN fuera de la carpeta del
  sistema no pone la hora ni apunta (sin sello); dos de acuerdo la ponen
  (`-253 s`) y otra vez ya está en hora; el del 2001, no se cree; el de dos
  días, no se pone solo; uno bueno y uno malo, no se ponen de acuerdo; el
  callado; atrasar 3 horas, el núcleo no deja (1, sí; y para volver hace
  falta ADMIN y /FORZAR); y **HTTPS sigue yendo**. Con un TLS.HOR de dentro
  de diez días y el reloj dentro de cinco, **TLS no se fía del reloj** y
  HORARED no cree a quien diga hoy.
- **En el escritorio**: HORARED la pone sola al arrancar; Configuración con
  sus iconos (y las flechas); Fecha y hora; Ratón (más rápida y otra vez
  normal, el doble clic «Lento» de la lista, la prueba con dos clics, para
  zurdos —el izquierdo deja de pulsar y el derecho pulsa— y la rueda a 9);
  Teclado (el latinoamericano: «{ñ¡» con las teclas de «´ ñ ¡¿», y otra vez
  el español); Energía (la pantalla, negra al minuto y encendida con el
  ratón; el botón de encendido de QEMU, que pregunta); Personalización (el
  tema Grafito y el tapiz verde, con capturas); `PANEL.INI` con todo y la
  línea `ntp=`; el **horario de verano** sin red (el 25/10/2026 a las 3:00,
  las 2:00; el 28/03/2027 a las 2:00, las 3:00; y `verano_puesto` en
  PANEL.INI); y **al arrancar otra vez**, el tema y el tapiz. Con la
  batería de mentira al 4 % y sin cable, el equipo se apaga solo (S5). Y el
  contraste de los cinco temas nuevos, medido con la tabla de
  `preferencias.cas`.
- Las partes que usaban la Configuración de antes (el escritorio y la 0.5,
  la pantalla, los programas, los dispositivos, el sonido y el Wi-Fi) van
  ahora por sus iconos; la memoria USB y la unidad M: llevan 41 programas.
- **Lo que dieron** (22/11): la 34, 108 bien y 0 mal; en el PC de Albinyana,
  06 (168), 07 (102), caliente (79), paquetes (108), red (72), tls (72),
  acpi (78), cd (77), menu (95), protege (76) y castel32 (67: el núcleo se
  sigue compilando a sí mismo, con las tablas lejos del tope), todas sin un
  fallo; aquí, pantalla (98), dispositivos (85), sonido (109), programas
  (92), wifi, rueda (71) y accesorios (81), también.

### Los paquetes

`base` **0.8.7** (el núcleo con las llamadas 174 y 175, `PANEL.BIN` y
`HORARED.BIN` en `\HISPA`, ACPI.BIN con el botón de encendido) y `tls`
**0.8.7** (TLS.HOR también para el reloj del PC). `sistema.sh` los pone en
la memoria USB y en el CD; `disco.sh ... panel`, en los discos de prueba.

### Lo que falta

- **Usuarios** (otra sesión): cuando los haya, los ajustes podrán ser de
  cada uno (el ratón, el teclado, el tema) y los del equipo (la hora, la
  energía), del administrador.
- Apagar la pantalla de verdad (DPMS: en las Intel, por sus registros); la
  hibernación y suspender (ACPI S3/S4) en Energía; el botón de encendido en
  los equipos que no pasan solos al modo ACPI.
- NTS (NTP con TLS), o la hora por HTTPS de actualiza.hispados.es.
- Más zonas horarias (una tabla de la base tz), y más distribuciones del
  teclado (portugués, francés, catalán con su ŀl).
- Que el Bloc de notas, la Consola y los demás lean los renglones de la
  rueda (ahora, de tres en tres para todos).

## 14 quindecies. El Bloc de notas 1.0 (BLOC.BIN, BLOC)

*22/11/2026, pedido de Carlos: «actualizar nuestro Bloc de notas al nivel de
Notepad++».* Sin una línea ni un dibujo de Notepad++ (ni de Scintilla): todo
escrito aquí, en Castel, y en español. Sigue llamándose **Bloc de notas**, se
abre igual (`BLOC [ARCHIVO]`, dos clics en un .TXT, el menú Inicio) y un .TXT
de siempre se abre, se ve y se guarda **como antes** (en la 437, con CR LF, sin
números de línea y con las líneas largas partidas): las pruebas de antes que
lo usan siguen pasando sin tocarlas.

| | |
|---|---|
| ![Castel con sus colores, la negrita de las palabras clave, los números y los pliegues](pentium/bloc/bloc-colores.png) | ![Buscar (Ctrl+F) con sus casillas](pentium/bloc/bloc-buscar.png) |
| ![Pestañas: « *» en la que tiene cambios](pentium/bloc/bloc-pestanas.png) | ![Comparar: «-», «+» y «*» en el margen, el hueco rayado](pentium/bloc/bloc-comparar.png) |
| ![Buscar en una carpeta: la pestaña de lo encontrado](pentium/bloc/bloc-carpeta.png) | ![En columna: lo tecleado, en las tres líneas](pentium/bloc/bloc-columna.png) |
| ![Ctrl+rueda: la letra de ancho fijo, más grande](pentium/bloc/bloc-letra-grande.png) | ![Abrir (Ctrl+O): la carpeta y la ruta](pentium/bloc/bloc-abrir.png) |
| ![Plegado: el módulo entero, con «...»](pentium/bloc/bloc-plegado.png) | ![Al salir con cambios, la pregunta](pentium/bloc/bloc-salir.png) |

### Cómo se maneja

**La ventana**: la barra de menús (Archivo, Edición, Buscar, Ver, Formato,
Lenguaje, Ayuda; también con **Alt** y su inicial: Alt+A, Alt+E, Alt+B, Alt+V,
Alt+F, Alt+L, Alt+Y), los botones (Nuevo y Guardar, en su sitio de siempre, y
Abrir, Deshacer, Rehacer y Buscar si caben; Deshacer y Rehacer, en gris cuando
no hay nada), las **pestañas** (solo con dos o más documentos: con uno, el Bloc
se ve como siempre), el texto, el **panel de abajo** (buscar, reemplazar, ir a,
abrir...) y la barra de estado: el nombre, **«Lín L, Col C»** (de la línea del
archivo, no de la pantalla), «(sin guardar)», y a la derecha el lenguaje, la
página y los finales de línea («Castel | UTF-8 | LF»). Los menús llevan sus
atajos escritos al lado; **F1** abre la ayuda en una pestaña para leer.

| Tecla | Lo que hace |
|---|---|
| Ctrl+N, Ctrl+O, Ctrl+S (o F2), Ctrl+W | nuevo (otra pestaña), abrir, guardar (sin nombre: Guardar como), cerrar la pestaña (si tiene cambios: «¿Guardar los cambios de X?» con Guardar, No guardar y Cancelar) |
| Ctrl+Tab, Ctrl+Mayús+Tab | la pestaña siguiente y la de antes |
| Ctrl+Z, Ctrl+Y (o Ctrl+Mayús+Z) | deshacer y rehacer, **sin límite** (lo tecleado, palabra a palabra; un pegar, un «Reemplazar todas», de una vez); deshecho todo hasta lo guardado, el documento vuelve a estar «sin cambios» |
| Ctrl+A, Ctrl+C, Ctrl+X, Ctrl+V | con el **portapapeles del sistema** (en la 437, hasta 64 K); dentro del Bloc se guarda además entero y en UTF-8: lo que no cabe en la 437, o lo de más de 64 K, se pega sin perder nada |
| Mayús+flechas, arrastrar, dos clics, tres clics, Mayús+clic | seleccionar (letra, palabra, línea); un clic en los números, la línea entera |
| Ctrl+flechas, Ctrl+Inicio, Ctrl+Fin | de palabra en palabra; al principio y al final (con Mayús, seleccionando) |
| Inicio | en los programas, a la primera letra de la línea (otra vez: al principio) |
| Intro | en los programas, con la sangría de la línea de arriba |
| Tab, Mayús+Tab | espacios hasta la columna siguiente (o un tabulador: Formato); con varias líneas elegidas, las mete o las saca |
| Alt+arrastrar, Alt+Mayús+flechas | seleccionar **en columna** (en bloque): lo que se teclea va en todas las líneas (las cortas se rellenan con espacios); Retroceso y Supr, en todas; copiar un bloque y pegarlo, una línea en cada línea |
| Ctrl+D | duplicar la línea (o lo seleccionado) |
| Alt+Arriba, Alt+Abajo | subir o bajar las líneas elegidas |
| Ctrl+Q | comentar o descomentar las líneas, con el comentario del lenguaje (`;`, `//`, `#`, `'`, `REM`, `::`; en HTML y CSS, `<!-- -->` y `/* */` alrededor) |
| Ctrl+U, Ctrl+Mayús+U | minúsculas y MAYÚSCULAS (con tildes, ñ, ç...) |
| Ctrl+Mayús+R, Ctrl+Mayús+P | grabar una macro (otra vez: parar; arriba sale «GRABANDO» con letras) y repetirla |
| Ctrl+F, F3, Mayús+F3, Ctrl+H | buscar, lo siguiente, lo de antes, reemplazar |
| Ctrl+Mayús+F | buscar en los archivos de una carpeta |
| Ctrl+G, Ctrl+B | ir a la línea; ir al paréntesis pareja |
| Ctrl+rueda | la letra más grande o más pequeña (cuatro tamaños) |
| F8, Mayús+F8, Esc | comparando: lo distinto siguiente y el de antes; dejar de comparar |
| Esc | cierra el panel de abajo; deja la selección en bloque |

**Archivo**: Nuevo, Abrir..., Guardar, Guardar como..., Guardar todo, Cerrar,
Cerrar todo, Leer otra vez, **Vista de impresión** (en gris: «aún no hay
impresoras»; el sitio está hecho para cuando las haya) y Salir. **Abrir** y
**Guardar como** usan el panel de abajo: la ruta, y encima, en el sitio del
texto, la carpeta (las carpetas primero, con «[carpeta]» delante); las flechas
eligen, Intro abre (o entra en la carpeta), dos clics también. Guardar encima
de un archivo que ya está pide Guardar otra vez. **Edición**: Cortar, Copiar,
Pegar, Seleccionar todo, Deshacer, Rehacer, Duplicar línea, Subir y Bajar
líneas, (Des)comentar, Grabar y Repetir macro (el botón secundario saca casi lo
mismo). **Ver**: los números de línea, el ajuste de línea, los espacios y
tabuladores (· y ») y los finales de línea (¬), con «[x]» delante de lo que
está puesto; la letra; plegar y desplegar todo; comparar. **Formato**: las
páginas, los finales de línea, tabuladores y espacios, mayúsculas y ordenar.
**Lenguaje**: «Texto normal» y los que haya.

**Lo que se recuerda** (Carlos: «lo que el usuario confirma, el sistema lo
guarda y lo aplica solo»): las opciones de Ver y Formato y **los archivos
abiertos** (con su cursor y cuál estaba delante) van a `BLOC.INI`, en
`\USUARIOS\<usuario>\` de la unidad de trabajo (como el registro de WIN32:
fuera de la zona protegida). `BLOC` sin nada los vuelve a abrir. Lo de
siempre (NOTAS.TXT sola y las opciones de fábrica) no se escribe: así no
aparece `\USUARIOS` en un disco sin haber hecho nada.

**Arrastrar desde Mi equipo**: un archivo arrastrado y soltado encima del Bloc
se abre en otra pestaña (EV_SOLTADO, más abajo).

### Lo que se ve

- **Los números de línea**, en un margen gris a la izquierda (el de la línea
  del cursor, en negrita); por omisión, en los programas (en un .TXT, como
  antes, no salen: Ver > Números de línea los pone en todos, y se recuerda).
- **Los colores según el lenguaje**, y **nada solo por el color**: las palabras
  clave, los tipos, las directivas y las etiquetas van además **en negrita**;
  los comentarios, las cadenas, los números y las funciones de la biblioteca,
  cada uno de su color (con buen contraste sobre blanco).
- **Plegar**: un [-] en el margen donde empieza un bloque; un clic lo pliega
  (sale [+] y, detrás de la línea, «...» en un recuadro) y otro lo despliega.
  Buscar, ir a una línea o moverse dentro despliega lo que esconda el cursor.
- **El paréntesis pareja** del que está junto al cursor ( ) [ ] { }: los dos,
  dentro de un recuadro azul (no solo de color); solo cuentan los de fuera de
  cadenas y comentarios.
- **Las pestañas**: la de delante, blanca, con el nombre en negrita y una raya
  azul arriba; las que tienen cambios, con **« *»** detrás del nombre; cada una
  con su «x» para cerrarla; si no caben, ◄ y ► en los lados.
- **Lo que no se puede pintar** (un carácter que no está en la letra de Hispa,
  un octeto que no es UTF-8) sale como «?» dentro de un recuadro; los de
  control (^A...), con su dibujo en un recuadro gris.
- **La letra**: la del sistema (8x16, la de siempre) y, con Ctrl+rueda, la de
  **ancho fijo suavizada** (DejaVu Sans Mono, en renglones de 20, 24 y 32
  puntos, con su negrita: `letramono.cas`, hecho por `hazletramono.py` con
  FreeType en tiempo de compilación, como `letrasuave.cas`).

### Los archivos y las páginas

Al abrir se mira la página: **BOM de UTF-8**; todo ASCII (la 437: da igual);
**UTF-8** válido; y si no, por puntos entre **la 437 de Hispa** y **la 1252**
de Windows pensando en textos en español (`blocpag.cas`, `pag_detectar`). Y los
finales de línea: **CR LF** o **LF** (los que más haya; si hay de las dos
clases, se dice abajo y se guardarán todos iguales). Dentro, el texto va en
UTF-8; lo que no es UTF-8 válido se guarda «escapado» (U+DC00 + el octeto, como
el *surrogateescape* de Python) y al guardar vuelve a ser ese octeto: **no se
pierde nada**. Un ^Z al final (de los textos del DOS) se quita. Un documento
nuevo es de la 437 con CR LF (como los de siempre).

**Formato > Convertir a** UTF-8, UTF-8 con BOM, la 437 o la 1252: el texto no
cambia y se guardará en esa página; si hay letras que no caben, al guardar se
dice cuántas y **no se guarda**: Guardar otra vez las deja como «?» (o se elige
UTF-8). **Leer otra vez como**: lee el archivo con otra página (si no la ha
acertado). **Finales de línea** CR LF o LF; **tabuladores a espacios** (a sus
columnas) y **espacios de delante a tabuladores**; «El tabulador pone
espacios».

**Archivos grandes**: el texto está en un **búfer con hueco** (meter o quitar
en el mismo sitio no mueve nada), con un arreglo de dónde empieza cada línea
(cientos de miles), que se pone al día solo con lo que cambia (y se rehace de
una vez, en ensamblador, al leer). Un archivo de 11 MB (250.000 líneas) se lee
de una vez, sin copiarlo si ya está en UTF-8 o es ASCII. Las líneas de más de
1 MB se enseñan cortadas (el resto sigue ahí); las de más de 64 K, sin colores.

| Con 11 MB (250.000 líneas) | corre32 (el servidor) | QEMU sin aceleración |
|---|---|---|
| abrir, ir al final, buscar, reemplazar 250.000 de una vez y deshacerlo | menos de 1 s todo (873 ms) | abrir: 3,4 s (lo dice por el puerto serie: «bloc: abierto GRANDE.TXT, 10750000 octetos, en 3440 ms»); en un PC de verdad, mucho menos |

### Buscar y reemplazar

**Ctrl+F** abre abajo el panel: «Buscar:», Siguiente, Anterior, **Todos** (la
lista de lo encontrado) y las casillas **Mayúsculas** (que cuenten),
**Palabra entera**, **Expresión** (regular) y **Todos los abiertos**. Lo
seleccionado (si es corto) pasa al campo; lo que hay en el campo sale elegido,
y lo que se teclea lo sustituye. Intro (o F3) busca lo siguiente, Mayús+Intro (o
Mayús+F3) lo de antes; al llegar al final **vuelve a empezar por arriba** (y lo
dice). **Ctrl+H** añade «Por:», Reemplazar (si lo seleccionado es lo que se
busca, se cambia; y se busca lo siguiente) y **Todas** (en todo el documento;
con varias líneas elegidas, solo en ellas; con «Todos los abiertos», en todos):
un solo cambio en la historia, así que **un Ctrl+Z lo deshace entero**.
**Ctrl+Mayús+F**: buscar en los archivos de una carpeta («En:» y «Archivos:»,
con `*` y `?`, varios separados por espacios; «Con sus carpetas»). Lo
encontrado (en los abiertos o en la carpeta) va a una pestaña **«Encontrado»**,
para leer: la búsqueda, y de cada archivo su ruta y sus líneas («  12: lo que
pone»); **dos clics o Intro** en una de ellas abre el archivo, va a esa línea y
elige lo buscado. Los archivos con ceros al principio no se miran (no son
textos); hasta 20.000 líneas encontradas.

**Las expresiones regulares** (`blocexp.cas`, un motor propio: una máquina de
Pike, sin vuelta atrás exponencial, con un tope de pasos): `.` (un carácter
entero, no el salto de línea), `*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}` y sus
perezosos (`*?`...), `[a-zá-ú]`, `[^0-9]`, `^` y `$` (principio y final de
línea), `( )`, `(?: )`, `|`, `\b`, `\d \w \s \D \W \S`, `\n \t \\ \. \(`... En
el reemplazo, `\0` a `\9` (lo de cada paréntesis), `\n` y `\t`. Sin
mayúsculas, valen la ñ, las tildes y lo de Latin-1 y Latin Extended-A. Una
expresión mal escrita lo dice («La expresión no vale: un «[» sin cerrar»). No
hay referencias atrás en el patrón (`\1` solo en el reemplazo) ni miradas
adelante.

### Los lenguajes

Diez, con sus colores y su manera de plegar: **Castel**; **Hispa-BASIC /
GW-BASIC / QBasic** (los números de línea, `REM` y `'`, `IF ... THEN` de una
línea y de bloque, `END SUB`); **ensamblador NASM**; **C**; **HTML**, **CSS** y
**JavaScript**; **.BAT y CONFIG.SYS** (`REM`, `::`, las etiquetas, `%VARIABLES%`);
**INI** (las secciones); y **Python** (la sangría, las cadenas triples). Se
eligen por la **extensión** (o el nombre entero: CONFIG.SYS, AUTOEXEC.BAT) y
desde el menú **Lenguaje**. Cada uno es un **archivo de texto** `.LEN` (en
UTF-8), en `castel/nucleo32/bloc/lenguajes/`; los diez van además **dentro de
BLOC.BIN** (`blocdef.cas`, hecho por `hazblocdef.py`: así colorea aunque no
estén los archivos), y se leen antes los de **`\HISPA\BLOC\LENGUAJE\`** (los
del sistema) y **`\BLOC\LENGUAJE\`** (los que añada cada uno, fuera de la zona
protegida): si uno se llama igual que otro, vale el primero. (`LENGUAJES` no
cabe en un nombre 8+3, que es lo único que sabe hacer el FAT de Hispa-Pentium:
de ahí `LENGUAJE`; un `\HISPA\BLOC\LENGUAJES` hecho desde otro sistema, con su
nombre largo, también se lee.) **Para añadir uno**: copiar un `.LEN` y
cambiarlo. El formato (`bloclen.cas`; viene explicado entero en la cabecera de
CASTEL.LEN):

- UTF-8, una `clave=valor` por línea; las que empiezan por `;`, comentarios;
  las listas, separadas por espacios y repartidas en varias líneas con la
  misma clave.
- **Qué es**: `nombre`, `extensiones`, `archivos` (nombres enteros),
  `distingue=si|no` (las mayúsculas).
- **Comentarios**: `comentario` (de línea, hasta 4), `comentario_palabra` (REM),
  `al_principio=si`, `bloque=ABRE CIERRA`, `anida=si`.
- **Cadenas**: `comillas`, `largas` (las de varias líneas: `"""`, `'''`, la
  `` ` `` de JS), `escape`.
- **Palabras**: `claves` y `tipos` (en negrita), `propias` (la biblioteca),
  `letras` (las que van dentro de una palabra, como los `$%!#&` de BASIC),
  `inicio`; `operadores`, `numeros=si`, `prefijos` (&H, &O, &B).
- **Lo especial**: `directiva` (la línea entera: `#` de C, `%` de NASM),
  `directiva_palabra` (`@`), `etiquetas` (`dospuntos`, «x:»; `delante`, «:x»;
  `numeros`, los números de línea; `secciones`, «[x]»), `variables=%`,
  `modo=html|css|ini`.
- **Plegar**: `plegado=bloques|sangria|secciones`; `abre` y `cierra` (palabras),
  `signos_abre` y `signos_cierra` ({ }); `cierra_doble` (END SUB, END IF: el
  END y la palabra de detrás no abren otra vez), `abre_al_final` (el THEN de un
  IF de bloque), `no_abre_tras` (el «si» de «sino si»), `no_abre_ante`,
  `sueltas` (las etiquetas de HTML que no se cierran).
- El estado entre líneas (comentario de bloque con su anidamiento, cadena
  larga, dentro de una etiqueta o de unas llaves) cabe en 16 bits y se guarda
  de cada línea: colorear la que se ve no obliga a leer desde el principio
  más que una vez.

### Comparar, en columna y las macros

**Ver > Comparar con la de al lado**: la pestaña de ahora con la siguiente (o
la de antes), **lado a lado**, por líneas (`blocdif.cas`: Myers, el mínimo de
líneas tocadas, con un tope para no tardar; se compara el resumen de cada
línea). Lo quitado, con **«-»** y fondo rosa; lo añadido, con **«+»** y fondo
verde; lo cambiado, con **«*»** y fondo amarillo; donde a una le faltan líneas,
un hueco gris **rayado**. F8 y Mayús+F8 van de una diferencia a otra; la rueda
y las flechas mueven las dos a la vez; abajo, cuántos trozos distintos hay;
Esc lo deja (comparando no se escribe).

**En columna**: Alt y arrastrar (o Alt+Mayús y las flechas) elige un
rectángulo; abajo pone «(en bloque)». Lo que se teclea va en cada línea en esa
columna; Retroceso y Supr, en todas; Ctrl+C copia sus líneas; un Intro o una
flecha sin Alt lo deja.

**Las macros**: Ctrl+Mayús+R empieza a grabar las teclas (arriba,
«GRABANDO»), otra vez para; Ctrl+Mayús+P las repite (hasta 4.096 teclas).

### Lo que cambia en el núcleo (BLOC)

- **Las teclas de cambio, con cada tecla**: en `c` de `EV_TECLA` llegan ahora
  las que estaban pulsadas al repartirla (`MOD_MAYÚS` 1, `MOD_CONTROL` 2,
  `MOD_ALT` 4: el Alt de la izquierda; `modificadores()` de consola.cas lo
  dice ya). Así se distingue **Ctrl+H de Retroceso** (los dos daban 8),
  Ctrl+Mayús+R de Ctrl+R, Mayús+F3 de F3, Alt+flechas y Ctrl+flechas. Los
  programas de antes no miraban `c`: les da igual. En los sucesos del ratón,
  `CON_ALT` (0x400), para Alt+arrastrar.
- **Soltar en una ventana lo arrastrado desde Mi equipo**: el escritorio
  (`atiende_suelta`) ya no lo tira si cae encima de la ventana de un programa:
  le manda **`EV_SOLTADO`** (14, con el punto) y guarda la ruta, que el
  programa pide con **`lo_soltado(destino, cabe)`** (la llamada **173**; solo
  el dueño de esa ventana). (La 172 es la del fondo del escritorio, de la 0.8.6.)

### Cómo está hecho

| Módulo | Qué |
|---|---|
| `ubloc.cas` (BLOC.BIN) | el programa: las pestañas, los paneles, los menús, las teclas y el ratón, guardar, la sesión, las líneas (duplicar, mover, comentar, ordenar...), en columna, las macros, la ayuda; y el modo sin ventana para las pruebas (`BLOC /PRUEBA GUION`) |
| `bloctxt.cas` | el texto de un documento: el búfer con hueco, las líneas, el estado de cada línea (para colorear y plegar), los pliegues y la historia sin límite |
| `blocvis.cas` | lo que se ve: el lienzo, la letra, dónde cae cada letra (las filas, con el ajuste), el margen, los colores, la selección (también en bloque), la pareja y las dos columnas de comparar |
| `blocarc.cas` | leer y guardar (páginas y finales de línea), `BLOC.INI` y la lista de una carpeta |
| `blocbus.cas` | buscar, contar, reemplazar uno y todas; la lista de lo encontrado en los abiertos y en una carpeta |
| `blocexp.cas` | las expresiones regulares |
| `blocpag.cas` (+ `hazblocpag.py`) | las páginas: detectar, de y a UTF-8, la letra de cada carácter, mayúsculas y minúsculas |
| `blocdif.cas` | comparar por líneas (Myers) |
| `bloclen.cas`, `bloc/lenguajes/*.LEN`, `blocdef.cas` (+ `hazblocdef.py`) | los lenguajes: leer los .LEN, colorear una línea, lo que abre y cierra cada una |
| `letramono.cas` (+ `hazletramono.py`) | la letra de ancho fijo suavizada |
| `blocmem.cas` | la memoria: pedir y soltar trozos (con su lista de libres) sobre `más_memoria`, que solo crece |

BLOC.BIN mide unos 250 K (la letra grande y los lenguajes de serie, dentro);
arranca enseguida: lee el archivo de una vez y pinta solo lo que se ve. El
paquete **bloc** pasa a la **1.0** (solo BLOC.BIN: los lenguajes van dentro;
INSTALAR no hace carpetas dentro de las de `\HISPA`).

### Las pruebas (la parte 34, `SOLO=bloc`)

En Linux, con corre32: `blocprueba/prueba_bloc.sh` (BlocMem y BlocTxt al azar
—miles de cambios comparados con una copia, deshacer y rehacer todo—; el Bloc
sin ventana con seis guiones, cada uno con su `.ESP`: escribir y deshacer,
buscar y reemplazar, las páginas, las líneas, el código, las pestañas; y 11
MB), `prueba_exp.sh` (73 casos a mano, el tope con los patrones patológicos y
un **fuzz contra el `re` de Python**: miles de patrones al azar), `prueba_pag.sh`
(las 256 de cada página de ida y vuelta y un **fuzz** de octetos al azar,
también UTF-8 roto: vuelve idéntico), `prueba_dif.sh` (al azar contra Python:
el mínimo) y `prueba_len.sh` (las muestras de los diez lenguajes con lo que
tiene que salir, un .LEN roto y uno enorme); y CASTEL32 saca lo mismo que
ccastel.py. En el escritorio, con capturas (en `docs/pentium/bloc/`): lo de
arriba, la sesión otra vez, soltar desde Mi equipo y abrir 11 MB.

### Lo que falta

- Imprimir (cuando haya impresoras: el menú ya tiene su sitio).
- Los nombres largos al guardar (el FAT de Hispa-Pentium solo hace 8+3).
- Una sola ventana para todo (abrir un archivo desde Mi equipo con el Bloc ya
  abierto abre otro Bloc; arrastrarlo encima, una pestaña).
- Colorear JS y CSS dentro de un HTML; las expresiones regulares literales de
  JS; plegar por la sangría las líneas en blanco del medio, como Notepad++.
- La edición en columna con la letra proporcional (con la de ancho fijo va).
- Las líneas de más de 1 MB se enseñan cortadas.

## 14 sexdecies. El Reproductor (REPRODUC.BIN, rama reproductor)

*22/11/2026, la rama `reproductor` (sobre `worktree-v0.1-nucleo` con la
0.8.6). Carlos: «un Reproductor al estilo VLC para Hispa-Pentium, empezando
por la música» y, para el ecualizador, «Winamp tenía ecualizador». Nombre y
diseño propios (ni la marca ni el cono de VLC, ni el aspecto ni las pieles de
Winamp): **Reproductor**, con su icono (una corchea blanca sobre azul y el
triángulo verde de reproducir). Esta entrega es **la fase de la música**; el
vídeo, la siguiente (más abajo, «La fase del vídeo»). Lo cambiado fuera de su
carpeta lleva la marca «(REPRODUCTOR)».*

| | | |
|---|---|---|
| ![La lista sonando, con la carátula y el espectro](pentium/reproductor/lista.png) | ![El ecualizador: 10 bandas, el preamplificador y los preajustes](pentium/reproductor/ecualizador.png) | ![Añadir: las unidades y las carpetas](pentium/reproductor/anadir.png) |
| ![Opciones: sin huecos, el fundido, ReplayGain, la visualización, la velocidad](pentium/reproductor/opciones.png) | ![El modo pequeño](pentium/reproductor/pequeno.png) | ![En el escritorio de Hispa-Pentium (QEMU), con la nota en la bandeja](pentium/reproductor/escritorio.png) |

### Qué suena

- **MP3** (y MP2 y MP1) con **minimp3** (`terceros/minimp3`, CC0): trama a
  trama, leyendo el archivo a trozos de 32 K (un MP3 de una hora no va entero
  a la memoria). Lo de alrededor es nuestro (`dmp3.c`): el ID3v2 de delante y
  el ID3v1 de detrás, la cabecera **Xing/Info** (o VBRI) para la duración de los
  de tasa variable y su tabla para buscar, y la **etiqueta LAME** (el retraso y
  el relleno del codificador) para que no haya hueco entre canciones. Buscar
  en uno de tasa fija cae **en la muestra justa** (se mira dónde ha caído de
  verdad y se tiran dos tramas: la reserva de bits y el solape del IMDCT); en
  uno de tasa variable, por la tabla de Xing (una trama arriba o abajo).
- **OGG Vorbis** con **stb_vorbis** (`terceros/stb_vorbis`, dominio público o
  MIT): el archivo va entero a la memoria, de 64 K en 64 K mientras suena lo
  de antes.
- **FLAC** (y OGG FLAC) con **dr_flac** (`terceros/dr_flac`, dominio público o
  MIT-0), a trozos; de 8 a 24 bits, de 1 a 8 canales.
- **WAV**: PCM de 8, 16, 24 y 32 bits, coma flotante (32 y 64), **IMA-ADPCM**
  y **MS-ADPCM** (`decod.c`, nuestro).
- **Los módulos de los «trackers»**: **MOD, XM, S3M e IT** con **libxmp-lite**
  4.6.0 (`terceros/libxmp-lite`, MIT), a la frecuencia de la tarjeta (sin
  remuestrear), una vez (sin dar vueltas para siempre).
- **Los CD de música** (más abajo) y sus **imágenes**: una hoja **.CUE** con su
  **.BIN** en crudo (las pistas de sonido; MOTOROLA, al revés), o con un
  **FLAC o un WAV enteros** (el disco en un archivo: cada pista, su trozo).
- Más de dos canales, mezclados a estéreo; mono, a los dos lados.
- **Opus**, no en esta fase (libopus es grande: con el vídeo); los `.OPUS`
  no se añaden a la lista.

Las **etiquetas** (`etiquetas.c`): ID3v1, **ID3v2.2, 2.3 y 2.4** (con la
desincronización, los marcos comprimidos o cifrados saltados, Latin-1, UTF-16 y
UTF-8; `TXXX` del ReplayGain; `APIC`/`PIC`), los **comentarios de Vorbis** (de
los OGG Vorbis, los Opus y los FLAC; `METADATA_BLOCK_PICTURE` en base64), el
bloque **PICTURE** de FLAC y el **INFO** de los WAV (y su `id3 `). La
**carátula** (JPEG, PNG, GIF o BMP, con stb_image), la de dentro o, si no
lleva, `FOLDER.JPG`, `COVER.JPG`, `CARATULA.JPG` o `FRONT.JPG` de su carpeta,
a 128 x 128 con la media de los puntos. Todo se mira antes de tocarlo (los
largos, los finales, las codificaciones): el fuzz con ASan, abajo.

### Cómo está hecho: un programa en C portable (como Hispa-PDF)

`castel/nucleo32/reproductor/`, en C99: lo único del sistema va en **`so.h`**
(la memoria, los archivos a trozos, las carpetas, el tiempo, el sonido, el CD,
las ventanas, la bandeja y lo soltado), con **`so_pentium.c`** (la int 0x80, la
poca biblioteca de C y la coma flotante del x87) y **`so_anfitrion.c`** (Linux:
el sonido a un .WAV y la ventana a un lienzo con capturas; lo mismo valdrá
para empezar en **Hispa-64**). Lo demás no sabe dónde corre:

```
  decod.c (el origen, el formato, WAV, CD) · dmp3.c · dvorbis.c · dflac.c · dmod.c
        │  tramas de coma flotante, en estéreo, a su frecuencia
        ▼
  motor.c   ReplayGain -> velocidad (WSOLA) -> remuestrear a la de la tarjeta
            (seno cardinal con ventana de Kaiser, 16 coeficientes, 256 fases)
            => dos voces: la que suena y la siguiente (sin huecos y el fundido)
            -> ecualizador -> lo oído (para la visualización) -> 16 bits
        │  la cola del canal: SONIDO.BIN (las llamadas 190 a 193)
        ▼
  la tarjeta (HD Audio, AC'97, Sound Blaster 16)

  vista.c (la ventana) · dibujo.c (el lienzo y las letras) · imagen.c (la carátula)
  lista.c (la lista, M3U/PLS/CUE) · etiquetas.c · dsp.c · principal.c (REPRODUCE)
```

- **Un solo hilo, de a poco.** `motor_ciclo()` se llama en cada vuelta del
  bucle y llena la cola del sonido por delante (400 ms al empezar; si se queda
  casi vacía —otro programa gasta el procesador—, crece de 200 en 200 ms hasta
  1,2 s) a trozos de 1.024 tramas, sin pasar de lo que le dejan (30 ms); abrir
  la canción siguiente es también de a poco (`dec_paso`: leer 64 K de un OGG,
  buscar la primera trama de un MP3...), y lo que tarda (las etiquetas, la
  carátula, las duraciones de la lista, mirar las carpetas que se añaden) se
  hace solo con la cola llena. Al empezar y tras buscar, la tarjeta espera en
  pausa a que haya cola (sin ese silencio entre el primer trozo y el segundo).
- **Lo que se oye, de verdad**: cada trozo que se da lleva su marca (de qué
  canción, por dónde, a qué velocidad); lo que ha salido por la tarjeta (la
  llamada 192, «los octetos sacados») dice qué marca suena: el título, la
  barra, la carátula y la visualización cambian cuando se oye, no cuando se
  decodifica.
- **Sin huecos** (gapless): la siguiente se abre a falta de 12 s; al acabarse
  la de antes, si va a la misma frecuencia, el remuestreador y el estirador
  pasan a la siguiente con lo que tenían dentro (sigue como si fuera una sola);
  si no, se saca lo de dentro con ceros detrás, hasta lo que tocaba. Las dos
  mitades de un seno en WAV o FLAC salen como el seno entero (67 dB, lo del
  remuestreador).
- **El fundido** entre canciones (de 2 a 10 s, en Opciones): las dos voces a
  la vez, con ganancias de potencia constante (seno y coseno).
- **ReplayGain** (por canción o por disco, de la etiqueta), sin pasar del pico.
- **La velocidad** de 0,5× a 2× **sin cambiar el tono**: WSOLA (trozos de
  40 ms con la ventana de Hann, solapados por la mitad; cada uno, donde mejor
  casa con lo que seguía al de antes, con la correlación normalizada, de ocho
  en ocho y luego fina).
- **El ecualizador**: diez filtros de pico (biquad, los de Robert
  Bristow-Johnson, Q de 1,4) en **60, 170, 310, 600 Hz, 1, 3, 6, 12, 14 y
  16 kHz**, de -12 a +12 dB, y el **preamplificador**; las bandas a 0 dB no se
  calculan; los números desnormalizados, a cero (en el x87 son lentísimos).
  **18 preajustes** con nombre (Plano, Rock, Pop, Clásica, Jazz, Voz, Graves,
  Agudos, Graves y agudos, Baile, Directo, Fiesta, Suave, Reggae, Ska, Techno,
  Auriculares, Altavoz pequeño: valores nuestros), los **propios** («Guardar...»
  con un nombre, «Borrar») y el **automático por el género** de la canción
  (Rock, Pop, Classical, Jazz, Dance, Techno, Reggae...).
- **La visualización** (`espectro()`: FFT de 512 con la ventana de Hann):
  **24 barras** de 50 Hz a 16 kHz en escala logarítmica, de -60 a 0 dB, hechas
  de trocitos de 3 puntos (la altura se ve por la forma, no solo por el color:
  verde, amarillo, naranja) con su pico blanco que cae despacio; o la **onda**
  (el osciloscopio); un clic cambia, y **apagada** no gasta nada. A 20 cuadros
  por segundo, solo si suena, se ve y la cola va holgada.
- **Las letras**: DejaVu Sans y DejaVu Sans Bold (`terceros/dejavu`) a cinco
  tamaños, hechas puntos **al compilar** (`haz_letras.c` con stb_truetype, en el
  anfitrión): en marcha no se rasteriza nada.

### La ventana

- **La «pantalla»**, arriba (azul oscuro): la carátula (o un disco con su
  nota), el título, «artista — disco (año)», el formato («MP3 · 44,1 kHz ·
  estéreo · 192 kbit/s · ReplayGain -6,5 dB»), el estado con su símbolo
  («Sonando · canción 2 de 12») y la visualización.
- **La posición**: el tiempo, la barra (se arrastra; la rueda, 5 s) y el total
  (un clic: lo que falta).
- **Los botones grandes** (redondeados, con su **símbolo y su texto**: el
  daltonismo): Anterior, **Reproducir o Pausa** (verde, el principal), Parar
  (gris si no hay nada) y Siguiente; el **volumen** (un deslizador en cuña, con
  las ondas del altavoz y el número): es el de este programa en el mezclador
  de SONIDO.BIN (la llamada 192, el volumen del canal; sale en Configuración >
  Sonido). Debajo, **Aleatorio** («sí»/«no») y **Repetir** («no», «todo»,
  «una», con un 1 en el símbolo), encendidos con un borde claro además del
  color; **la velocidad** (1×, 1,25×... un clic, la siguiente) y **Pequeño**.
- **Las pestañas** (la elegida, en negrita y con una raya encima):
  - **Lista**: Añadir..., CD (las pistas del CD de música que haya), Abrir
    lista, Guardar lista (.M3U con `#EXTINF`, en UTF-8, con las rutas relativas
    a su carpeta; o .PLS), Quitar (Supr), Vaciar y Ordenar (por título, por
    artista, por carpeta). Las columnas: el número, el título, el artista y la
    duración; **lo que suena, en negrita con su triángulo**; lo elegido, con
    **una franja** a la izquierda; las que no se pueden tocar, «(no se puede
    tocar)» detrás. Dos clics, tocar; **arrastrar una fila, cambiarla de sitio**
    (una raya con su flecha dice dónde irá); Mayús y Control con el ratón;
    el botón secundario: Tocar, Quitar de la lista, Subir, Bajar. Las
    duraciones y las etiquetas se van rellenando solas.
  - **Ecualizador**: «Ecualizador activado», «Automático (por el género)»,
    «Todo a 0 dB»; la lista de los preajustes (el puesto, con su franja y su
    triángulo); y los once **deslizadores verticales** (el preamplificador en
    verde), con su valor encima, sus rayas de ±12 y 0 dB y lo subido en azul
    (lo bajado en naranja: además, se ve hacia dónde va). Arrastrar, la rueda
    (1 dB), dos clics (0 dB).
  - **Añadir**: las unidades (botones con su letra; los CD con su disco),
    «Subir», la carpeta, las carpetas (amarillas, con su pestaña y
    «(carpeta)») y las canciones y listas (con su nota y su tamaño): «Añadir
    lo elegido», «Añadir la carpeta» (con lo de dentro: de a poco, la barra de
    estado lo dice; con una hoja .CUE en la carpeta, sus pistas y no el .BIN o
    el FLAC entero) y «Tocar ahora». Para guardar la lista, aquí: el nombre y
    «Guardar aquí».
  - **Opciones**: sin huecos, el fundido (No, 2, 4, 6, 8, 10 s), el volumen
    igualado (No, Por canción, Por disco), la visualización (Espectro, Onda,
    Apagada), la velocidad (de 0,5× a 2×) y las teclas.
- **La barra de estado**: cuántas canciones y lo que duran, «mirando las
  carpetas...»; el ecualizador puesto; y los avisos (en naranja claro **con su
  franja**): lo que no se puede tocar, lo añadido, lo soltado, la lista
  guardada.
- **El modo pequeño** (Ctrl+M o «Pequeño»): una tira de 520 x 76 con el título
  que se desplaza, el tiempo, una raya con la posición (se pulsa), los cuatro
  botones con su símbolo, el volumen y «Grande».
- **Las teclas**: Espacio (tocar o pausa), N y P (siguiente, anterior), S
  (parar), las flechas izquierda y derecha (5 s; con Mayús, 30 s), arriba y
  abajo (la lista), Intro (tocar), + y - (el volumen), Ctrl+O
  (Añadir), Ctrl+S (guardar la lista), Ctrl+M (pequeño), Ctrl+L y Ctrl+E (la
  lista, el ecualizador), Ctrl+A (todas), Supr (quitar), Tab (otra pestaña),
  F1 (las teclas, en Opciones). **La rueda en todo**: la lista, las carpetas,
  los preajustes, cada banda, la posición y, en lo demás, el volumen.
- **Una sola copia**: dos clics en otra canción en Mi equipo con el
  Reproductor abierto la añaden y la tocan en el que hay (el que llega deja lo
  pedido en `REPRODUC.BUZ` y se va; el que está tiene `REPRODUC.LCK` abierto
  para escribir —nadie más puede abrirlo: «está en uso»— y mira el buzón cada
  medio segundo).
- **Minimizada sigue sonando**, con **la nota en la bandeja** (la llamada 135):
  un clic, la ventana; el botón secundario, «Reproducir» o «Pausa»,
  «Siguiente», «Anterior», «Parar», «Mostrar la ventana» y «Salir».
- **Lo guardado** (`\HISPA\REPRODUC\`, o `\REPRODUC\` sin instalar; el sello de
  REPRODUC.BIN en `permisos.cas`): `REPRODUC.INI` (el volumen, aleatorio,
  repetir, el ecualizador y sus bandas, la velocidad, el fundido, sin huecos,
  ReplayGain, la visualización, el modo, la pestaña, lo que mide la ventana y
  la canción y el punto en que se quedó), `ECUALIZA.TXT` (los preajustes
  propios) y `LISTA.M3U` (la lista de la última vez), a los dos segundos de un
  cambio y al cerrar.

### El CD de música (la llamada 134, para el Reproductor y para WIN32)

`cdrom.cas` (marcado «(REPRODUCTOR)») sabe ya **READ TOC entera** (formato 0,
en LBA, desde la pista 1: todas y el final del disco) y **READ CD** (BEh: la
clase esperada, CD-DA; lo de dentro de cada sector, que en uno de sonido son
los 2.352 octetos), por las tres vías (IDE: 13 sectores por orden, 32 K; SATA:
también; USB: uno). La llamada:

| EAX | EBX | ECX | EDX | Devuelve |
|---|---|---|---|---|
| 134 | la letra del lector | 0: la tabla de las pistas | una `Toc_cd` (808 octetos: `pistas`, `primera` y 100 `Pista_cd` de 8: el LBA, el control —bit 2: de datos— y el número; la de después de la última, 0xAA, es el final) | 0; `NO_HAY` (no es un lector); `MAL` (no contesta o no hay disco) |
| | | 1: leer sonido | una `Pide_sonido` (`lba`, `n` —de 1 a 64—, `destino`): `n` x 2.352 octetos, PCM de 16 bits estéreo a 44.100 Hz | 0; `NO_VALE`; `MAL` (un rayón: dos intentos) |
| | | 2: leer en crudo | lo mismo, sin mirar la clase del sector (los de datos salen enteros, con su sincronía y su cabecera: para las pruebas en QEMU, que no tiene CD de música) | |

En Castel, `cd_pistas(letra, destino)` y `cd_sonido(letra, lba, n, destino)`
(`llamadas.cas`). **Para WIN32.BIN** (la rama `win32-juegos`, el CD de música de
los juegos por MCI: `mciSendString("play cdaudio from 3")`): con la 134, ECX =
0, se sabe dónde empieza cada pista y, con ECX = 1, se leen sus sectores y se
dan a un canal de sonido (190 y 191), como hace `decod.c` (`dcdda_abre`). El
cerrojo de `cdrom.cas` deja que la tarea `cd-cambios` siga mirando el lector a
la vez. En el Reproductor, la pestaña Lista > «CD» (o `REPRODUCE D:`) añade
las pistas de sonido («Pista 1»...); al tocarlas se leen de 13 en 13 sectores
(75 ms) y un sector que no se lee suena a silencio y se sigue.

### Mi equipo, la bandeja y la Consola

- **Dos clics** en un `.MP3`, `.MP2`, `.OGG`, `.OGA`, `.FLA`, `.FLAC`, `.WAV`,
  `.M3U`, `.M3U8`, `.PLS`, `.CUE`, `.MOD`, `.XM`, `.S3M` o `.IT` en Mi equipo lo
  abren con el Reproductor si está instalado (`exoper.cas`, `de_reproductor`,
  como las de los paquetes de la 0.8.6: donde `ASOCIA.TXT` no dice otra cosa).
  Los nombres largos con espacios llegan sin comillas: se juntan los trozos
  hasta que existe.
- **Soltar en su ventana** lo que se arrastra desde Mi equipo (una canción, una
  carpeta, una lista): el escritorio (`escritorio.cas`, `atiende_suelta`), que
  antes solo lo ponía en el tapiz o en el dock, ahora se lo dice a la ventana
  que hay debajo (`EV_SOLTADO` = 14, con el punto dentro de ella) y el programa
  recoge la ruta con la **llamada 173** (EBX adónde, ECX cuánto cabe: da su
  largo, o un error). Sirve para cualquier programa. (En la rama era la 136;
  al juntar la 0.8.7 se quedó la 173 del Bloc de notas: un evento y una
  llamada para todos.)
- **La bandeja**: la **llamada 135** pone el icono de una ventana (suya) en la
  bandeja, a la izquierda del reloj (16 x 16 puntos `0xAARRGGBB`, una ayuda de
  48 y las opciones de su menú, hasta 160 con «|»; EBX la ventana, ECX el icono
  o 0 para quitarlo; dos como mucho); un clic le llega como `EV_BANDEJA` = 15
  con `a` = `SIN_ELEGIR`, y lo elegido en el menú del botón secundario, con su
  número. Al acabar el programa, su icono se va (`recoge_lo_suyo`).
- **La orden `REPRODUCE`** (la Consola: el nombre largo se queda en
  `REPRODUC.BIN`, como hace el intérprete con los de más de ocho letras):
  `REPRODUCE archivo|carpeta|lista|D: ... [/ALEATORIO] [/REPITE] [/VOLUMEN n]
  [/EQ Rock] [/VELOCIDAD 1,5] [/FUNDIDO s] [/VENTANA] [/MIDE]`: en una línea,
  «03:12 / 04:56  Artista - Título  80 %»; Espacio, N, P, las flechas, + y -, Q.
  En un terminal (la Consola, SSH: el **dato 15**, `DATO_TERMINAL`, nuevo) va
  así; desde el escritorio, la ventana (o con `/VENTANA`). `/MIDE` decodifica
  sin sonar y dice lo que cuesta cada segundo de sonido.

### Que no se corte

La cola de cada canal de `sonido.cas` es ahora de **256 K** (eran 64 K: 1,4 s
a 48 kHz en vez de 0,34 s; marcado «(REPRODUCTOR)»; los demás programas no lo
notan: DirectSound y HVPRUN ya miden lo que dejan ir por delante). Con eso y
el objetivo que crece, el Reproductor no se corta **con otro programa
gastando todo el procesador** (en la prueba, otra Consola con `REPRODUCE
/OCUPA 70`, que da vueltas sin parar 70 s) **y la ventana arrastrándose
por la pantalla**: lo que graba QEMU de la tarjeta es lo del anfitrión, trozo a
trozo, sin un salto (`pruebas/sigue.py`: 50 s, 500 trozos de 100 ms, la peor
correlación 0,99998). Se prueba con KVM (un procesador de verdad) o, donde no
lo hay (el WSL del PC de Albinyana), con el Atom N270 de QEMU y `-icount`: el
sonido de QEMU va entonces con el reloj de las instrucciones y lo que se mira
es si un Atom llega (el QEMU normal emula el x87 tan despacio que ahí sí se
corta: no es lo que pasará en el HP Mini).

### Lo que cuesta (el HP Mini 5103, Atom N455)

Medido en QEMU con **`-cpu n270 -icount shift=0`**: un Atom N270 (el mismo
núcleo Bonnell que el N455 del HP Mini 5103, sin CMOV de más: REPRODUC.BIN es
`-march=i586` y `hacer.sh` comprueba con `objdump` que no lleva CMOV ni FCOMI)
que hace **mil millones de instrucciones por segundo**: lo que dice es lo que
cuesta en instrucciones. El N455 va a 1,66 GHz; con lo que tarda su x87
(sin reordenar), cuente entre una y dos veces estos números.

| Qué | Lo que gasta |
|---|---|
| Decodificar MP3 de 192 kbit/s (`REPRODUCE /MIDE`) | 1,5-1,7 % |
| OGG Vorbis | 1,5 % |
| FLAC | 1,0 % |
| Un módulo MOD (a 48 kHz) | 0,5 % |
| **La ventana sonando, con el espectro** (decodificar, remuestrear a 48 kHz, pintar 20 cuadros por segundo, la barra y la lista) | **3,4-4,5 %** |
| El modo pequeño (el título que se desplaza y el tiempo) | 1,1-1,2 % |
| La Consola (`REPRODUCE`), sonando | menos del 1 % |

(Sin `-icount`, el QEMU normal emula el x87 con coma flotante «de programa»,
decenas de veces más despacio que un Atom: allí un MP3 cuesta el 30 %; por eso
la prueba de «con el procesador ocupado» se hace con KVM, abajo.)

### Probarlo

`SOLO=reproductor castel/pruebas.sh` (la parte 33, en `castel/pruebas_reproductor.sh`;
unos 11 minutos en el PC de Albinyana). En el anfitrión, con ASan y UBSan: los
13 formatos de prueba frente a ffmpeg (los sin pérdida, iguales octeto a
octeto; MP3, MP2 y Vorbis, por encima de 78 dB; IMA-ADPCM, 48 dB: la cuenta
de Microsoft, no la de ffmpeg), el 5.1 a estéreo, sin huecos en WAV, FLAC, MP3
y OGG, las imágenes de CD (.BIN y FLAC con su .CUE), el fundido, el MOD, buscar
(FLAC y MP3 de tasa fija, a la muestra justa), el ecualizador (+6 dB en cada
banda), el remuestreador, la velocidad, las etiquetas, las listas y **el fuzz**
(`pruebas/fuzz.py`: archivos cambiados al azar por los decodificadores, las
etiquetas, las listas y las hojas .CUE; encontró dos fallos de stb_vorbis con
archivos malos —se miran sus comentarios antes y su memoria es de un sitio
propio— y uno nuestro, ya arreglados). En QEMU: las tres tarjetas, el Atom, el
CD por IDE y por SATA, el escritorio con otro programa gastando el procesador,
Mi equipo (dos clics, soltar) y la bandeja. En el anfitrión, a mano:

```
castel/nucleo32/reproductor/anfitrion.sh /tmp/repro asan
python3 -I castel/nucleo32/reproductor/pruebas/haz_pruebas.py /tmp/p
/tmp/repro decodifica /tmp/p/escala.mp3 /tmp/o.wav       # a su frecuencia, para compararlo
REPRO_RG=1 /tmp/repro motor /tmp/m.wav /tmp/p/seno_a.flac /tmp/p/seno_b.mp3   # como suena (48 kHz)
/tmp/repro etiquetas /tmp/p/esc_vbr.mp3 ; /tmp/repro lista /tmp/p/TONOS.CUE ; /tmp/repro dsp
python3 -I castel/nucleo32/reproductor/pruebas/fuzz.py /tmp/repro /tmp/p 1000
REPRO_VENTANA=1 REPRO_SUCESOS=sucesos.txt REPRO_CAPTURA=v.ppm /tmp/repro ventana /tmp/p/esc_vbr.mp3
```

y en QEMU:

```
QEMU_MAS="-audiodev wav,id=s,path=/tmp/sale.wav,out.frequency=48000 -device intel-hda -device hda-duplex,audiodev=s" \
  MODULOS=ORDENES.BIN,SONIDO.BIN,REPRODUC.BIN,ESCALA.OGG ARRANQUE=ordenes castel/nucleo32/probar.sh SEMILLA.BIN "reproduce M:\ESCALA.OGG"
```

### Lo que falta (de la música)

- **Las radios de Internet** (Icecast y SHOUTcast en MP3 y OGG, por HTTP y
  HTTPS con RED.BIN y TLS.BIN, con los metadatos «StreamTitle»): no han dado
  tiempo en esta fase; van en la siguiente (las listas las saltan ya).
- **Opus** (libopus) y extraer un CD a WAV o FLAC.
- Probarlo en el HP Mini 5103 de verdad (el IDT y el Atom) y con un CD de
  música en un lector de verdad (IDE y SATA): en QEMU solo se ha podido
  probar READ CD en crudo sobre un CD de datos.
- La búsqueda exacta en los MP3 de tasa variable (hoy, por la tabla de Xing:
  una trama arriba o abajo).
- **La Sound Blaster 16 de QEMU**: con lo que da el Reproductor, el servicio
  repite de vez en cuando un trozo de 602 tramas (13,7 ms; siempre en los
  mismos sitios, también con KVM y con `-icount`: no es que no llegue el
  procesador); con `SONIDO archivo.wav` (el mismo canal, la misma frecuencia)
  no pasa. Con HD Audio y AC'97, nada. Queda mirarlo en `SONIDO.BIN`
  (`sb16.c`, la posición del 8237, y `rellena()`); la prueba lo dice y mira que
  suene todo.

### La fase del vídeo (el plan)

1. **Los decodificadores**: o **FFmpeg recortado** (libavcodec y libavformat
   con `--disable-everything` y solo MPEG-1/2 de vídeo, MPEG-4 parte 2 (DivX,
   Xvid), H.264 en Baseline/Main, VP8, MJPEG, AAC, AC-3 y Opus; los
   contenedores AVI, MP4/MOV, MKV/WebM, MPEG-PS/TS y OGG; LGPL 2.1, enlazado
   en un programa aparte), o **decodificadores sueltos** (pl_mpeg para
   MPEG-1 y MP2, de dominio público; libvpx o un VP8 propio; libmpeg2; un
   H.264 Baseline pequeño). Lo primero da casi todo de una vez y pesa (unos
   2-3 MB para el Pentium); lo segundo es más ligero y nuestro, pero no
   llega a lo de hoy (H.264 High). La propuesta: **pl_mpeg primero** (un .MPG
   y los VCD el primer día, en el Atom sin sudar) y luego **FFmpeg recortado**
   como paquete «multimedia» aparte, con `-march=i586` y sin ensamblador
   (en el Atom N455, H.264 a 480p va justo: medirlo con `/MIDE`).
2. **Dibujar el vídeo**: el YUV a RGB (por tablas) y escalado en el anillo 3,
   y a la ventana con `mapa` (la llamada 34) a trozos; luego, una llamada
   para dibujar directamente en el lienzo de la ventana (sin copiar dos
   veces); la pantalla completa (la 182 de WIN32, `COMPLETA`).
3. **La sincronía**: el reloj es el del sonido (las marcas y «los octetos
   sacados», como ahora); el vídeo, cuadro a cuadro detrás, tirando cuadros si
   no llega.
4. **DVD**: el lector ya lee los DVD de datos (UDF falta: `iso.cas` lee ISO
   9660, que casi todos los de vídeo llevan también); los `VIDEO_TS` (IFO y
   VOB: MPEG-2 y AC-3 o MP2), los menús sencillos y los capítulos; sin CSS
   (los discos protegidos no: no se puede ni se debe).
5. **Los subtítulos**: SRT y SSA/ASS (el texto) y los de DVD (VobSub), con las
   letras DejaVu y su borde; elegir la pista de sonido y la de subtítulos.
6. Las mismas piezas de esta fase: la lista, las teclas, la bandeja, el modo
   pequeño, la ventana en Hispa-64.

## 14 septendecies. Los juegos (el paquete «juegos», rama pentium-juegos)

*22/11/2026, la rama `pentium-juegos` (sobre la 0.8.6 con navega 0.2.2).
Carlos: «Los juegos tipo tetris, bloques... se quedaron atrás. También echo de
menos el juego de pinball» (y, de pinball, el estilo del de Windows: «3D
Pinball»; no esa mesa, sino el aspecto en perspectiva). Lo cambiado fuera de
lo nuevo lleva la marca `(JUEGOS2)`.*

| | |
|---|---|
| ![Hispa-Pinball: «La Feria», a 1024 x 600](pentium/juegos/pinball.png) | ![Inicio > Todos los programas > Juegos](pentium/juegos/menu.png) |
| ![Bloques: cada pieza con su color y su dibujo](pentium/juegos/bloques.png) | ![Rompemuros](pentium/juegos/rompemuros.png) |
| ![Solitario (las cartas de Hispa-386)](pentium/juegos/solitario.png) | ![Tragabolas](pentium/juegos/tragabolas.png) |
| ![Campo de minas](pentium/juegos/minas.png) | ![Culebra](pentium/juegos/culebra.png) |
| ![Almacén](pentium/juegos/almacen.png) | ![Hispa-Pinball: la bola, recién lanzada, contra una taza (con su tapa encendida)](pentium/juegos/pinball-lanzador.png) |
| ![Hispa-Pinball a 1280 x 720](pentium/juegos/pinball-1280.png) | ![Hispa-Pinball en una ventana, con su barra de menús](pentium/juegos/pinball-ventana.png) |

Ocho juegos, en **Inicio › Todos los programas › Juegos**, cada uno con su
icono (los de Hispa-386, los de su cabecera HVP; los nuevos, dibujados aquí):

| Juego | Programa | Qué es |
|---|---|---|
| **Hispa-Pinball: «La Feria»** | `PINBALL.BIN` | Una mesa de pinball propia, vista en perspectiva, con física de verdad (más abajo) |
| **Bloques** | `BLOQUES.BIN` | Las piezas que caen: el Bloques de Hispa-386 hecho otra vez, con lo que se espera hoy de un juego así |
| **Rompemuros** | `ROMPEMUR.BIN` | La pala, la bola y el muro: 24 niveles propios, premios y un editor de niveles |
| **Culebra** | `CULEBRA.BIN` | La de Hispa-386 |
| **Campo de minas** | `MINAS.BIN` | El de Hispa-386 |
| **Solitario** | `SOLITARI.BIN` | El de Hispa-386, con la baraja francesa o la española (sus dibujos) |
| **Tragabolas** | `TRAGABOL.BIN` | El de Hispa-386 (sus tres jardines) |
| **Almacén** | `ALMACEN.BIN` | El de Hispa-386 (sus 24 niveles) |

Nada es de nadie: ni nombres de marcas, ni músicas, ni colores registrados,
ni mesas de otros pinballs. Las melodías y los sonidos se sintetizan aquí;
las cartas, los jardines y los niveles de Almacén son los de Hispa-386.

### HVPRUN o programas de aquí: de aquí

HVPRUN ya corre los módulos `.HVP` de Hispa Ventanas (la oficina, los
emuladores), y los juegos de Hispa-386 correrían con él tal cual. Pero se han
hecho otra vez, en C, como programas de Hispa-Pentium (el anillo 3, cabecera
`HPU3`), porque así:

- **Guardan los récords donde deben.** Un `.HVP` escribe los suyos al lado del
  módulo (`CULEBRA.REC` junto a `CULEBRA.HVP`): en `\HISPA\JUEGOS`, la zona
  protegida (§14 sexies), eso es «acceso denegado»; en una carpeta libre, los
  de todos en el mismo archivo. Los de aquí los guardan en la carpeta de cada
  usuario (abajo).
- **Ganan la resolución y la ventana.** Los de Hispa Ventanas se pintan a 256
  colores y casi todos a un tamaño fijo (el Solitario ya se estiraba, a tres
  escalas); los de aquí, a 32 bits, en una ventana que se estira (lo de dentro
  crece con ella: las casillas, las cartas, el campo, la mesa) y a pantalla
  completa (F11).
- **Suenan por SONIDO.BIN** con música y sonidos propios (los de Hispa
  Ventanas no tenían sonido), y usan **la rueda del ratón** (Bloques gira con
  ella; Rompemuros mueve la pala).
- **Las teclas, de verdad.** Un juego de acción necesita saber qué teclas están
  pulsadas (los dos flippers a la vez, mantener el lanzador, mover sin esperar
  a la repetición del teclado): la llamada 181 da el mapa de las teclas
  pulsadas y lo pulsado desde la última vez (la de WIN32.BIN).

Lo que no cambia de los de Hispa-386: las reglas, los tableros, los niveles,
los jardines, los dibujos de las cartas y los iconos (los saca de sus fuentes
`castel/nucleo32/juegos/datos386.py` al compilar: no hay copias a mano).

### Lo común: `juego.c`, `dibujo.c` y `sintes.c`

- **La ventana y su lienzo** (`juego.c`). Cada juego pinta en un lienzo de 32
  bits de su memoria y sube a la ventana **solo lo que ha cambiado** (una lista
  corta de rectángulos sucios que se juntan si se tocan; si es casi todo, de una
  vez), con la llamada 34 (`OP_MAPA`). La **pantalla completa** es la ventana
  sin marco de la llamada 182 (`V_COMPLETA`), como la del Mirador.
- **El pulso y los cuadros.** Cada programa lleva su bucle: los sucesos sin
  esperar; el **pulso** del juego a 100 por segundo (el reloj del núcleo: el
  pinball da ahí cuatro pasos de física); y un **cuadro** cuando toca (60 por
  segundo) y algo ha cambiado. Luego duerme un tic (la llamada 3). Con
  `/MIDE`, cada 5 s dice por el puerto serie lo que gasta (los ciclos del
  procesador, `rdtsc`) y cuántos cuadros ha pintado, por partes: el juego,
  pintar y subirlo a la ventana.
- **Las teclas.** Las de jugar, por el mapa de la llamada 181 (`tecla(K_Z)`:
  pulsada ahora; `tecla_vino(K_ESPACIO)`: se acaba de pulsar, aunque ya se haya
  soltado, sin contar la repetición del teclado); las de los menús (F2, P,
  Esc...), como sucesos. F11 y F12 no llegan como sucesos (el teclado da de la
  F1 a la F10): se miran en el mapa. F12 dice el estado del juego por el
  puerto serie (las pruebas).
- **Dibujar** (`dibujo.c`): rectángulos, degradados, esquinas redondas,
  líneas, círculos y **polígonos con el borde suavizado** (cuatro renglones por
  fila y lo que tapa cada punto del borde), copiar, mezclar y la **letra de
  8x16** de Hispa Ventanas a cualquier escala entera (de `letra.cas`). Los
  textos van en UTF-8 en los fuentes y se pasan a la página 437 de Ventanas (con
  la Á, la Í, la Ó, la Ú y el euro).
- **Los menús** de la barra (Juego, Ayuda), con los menús emergentes del
  escritorio (la llamada 39), y **los cuadros** (un aviso, sí o no, elegir de
  una lista; la tabla de récords) pintados encima del juego, con su bucle.
- **Los récords y los ajustes**, un archivo de texto por juego
  (`BLOQUES.REC`: `clave=valor`, página 437, CR LF): en
  **`\USUARIOS\<CARPETA>\AJUSTES\JUEGOS`** si hay cuentas (la llamada 200, la
  de la rama `usuarios`: «su carpeta»), y si no (la principal de hoy, que no
  tiene cuentas), en **`\AJUSTES\JUEGOS`** de la unidad del sistema (fuera de
  `\HISPA`, que solo escriben PAQUETES e INSTALAR). Las tablas, los diez
  mejores con el nombre del que juega (la llamada 68: el usuario de
  `HISPA.INI`) y la fecha: `Puntos1=12345|Carlos|22/11/2026`. Una partida sin
  puntos no es récord.
- **El sonido** (`sintes.c`): un canal de 22.050 Hz, mono y 16 bits del
  servicio de sonido (la llamada 190; se le dan unos 50 ms por delante en cada
  pulso, sin esperar: la 191 con el bit 31). Si no hay servicio o tarjeta
  (`NO_HAY`, o un núcleo sin la llamada), «sin sonido» y en silencio: el juego
  no lo nota. Doce voces a la vez (cuadrada, triángulo, sierra, ruido, seno y
  campana), cada una con su barrido de frecuencia, su ataque y su caída, y que
  pueden esperar antes de sonar (los arpegios); y **la música**: dos voces
  leídas de una partitura en texto, como las de los BASIC de siempre (`T132 O5
  L8 V34 @1 e4 a b > c4 < b a | ...`). Cada juego, «Sonidos» y «Música» sí o
  no en su menú (se recuerda).

### Bloques

Por un pozo de **10 x 20** caen las siete piezas de cuatro casillas, con los
nombres que ya tenían en el Bloques de Hispa-386: **Viga, Losa, Pico,
Peldaño, Escalón, Gancho y Garfio**; con «Piezas variadas», las **once** de
Hispa-386 (también Barrita, Codo, Cruz y Cazo), en su pozo de 11 y con sus
filas de piedra (desde el nivel 5, cada 10 piezas sube del fondo una fila con
un hueco).

- **Cada pieza, su color y su dibujo** (para Carlos, que es daltónico: se
  distinguen sin mirar el color, y en «Ayuda › Las piezas» se dice cuál es cuál):

  | Pieza | Dibujo | Color |
  |---|---|---|
  | Viga | rayas tumbadas | terracota |
  | Losa | cuatro puntos | añil |
  | Pico | un rombo | mostaza |
  | Peldaño | rayas que suben | ciruela |
  | Escalón | rayas que bajan | oliva |
  | Gancho | rayas de pie | pizarra |
  | Garfio | cuadros | verde azulado |
  | Barrita, Codo, Cruz, Cazo | una cruz, un aro, un aspa, un marco | (las de Hispa-386) |
  | La piedra | motas | gris |

  Los colores son propios (ninguno es el de la misma pieza en otro juego) y las
  piezas son azulejos con su bisel. Los nombres de las siguientes y de la
  reserva se escriben debajo de cada una.
- **Girar con apoyos**: a la derecha (↑, X, la rueda, un clic) y a la
  izquierda (Z, Control). Si girada no cabe, se prueba una casilla a cada lado,
  una más arriba, en diagonal hacia arriba, dos a los lados (solo la Viga) y
  una más abajo; la Losa no gira.
- **Las tres siguientes**, la **reserva** (C o Mayús: guardar la pieza y sacar
  la guardada; una vez por pieza), **la sombra** (dónde caería; se puede
  quitar), **bajar deprisa** (↓: una casilla cada 30 ms, un punto cada una) y
  **de golpe** (Espacio o el botón derecho: dos puntos por casilla).
- **Mover sin esperar al teclado**: al pulsar, una casilla; si se deja
  pulsado, tras 160 ms, una cada 45.
- **Al tocar fondo**, medio segundo para moverla aún (15 movimientos como
  mucho).
- **Las piezas salen de una bolsa**: las siete (o las once) en un orden al
  azar, y otra bolsa.
- **Niveles**: cada 10 filas, uno más (hasta el 15; se puede empezar en el 1,
  3, 5, 7 o 10): 800 ms por casilla en el 1 y 50 en el 15.
- **Puntos**: 100, 300, 500 u 800 por una, dos, tres o cuatro filas a la vez
  («¡Doble!», «¡Triple!», «¡Cuádruple!»), por el nivel; 50 más por el nivel
  por cada vez seguida que se quitan filas; y 1.000 por el nivel si el pozo
  queda vacío («¡Limpio!»). Las filas hechas se ven en blanco un momento.
- **La música**: una melodía propia en la menor, en dos voces (la melodía en
  triángulo y el bajo), de 32 compases; M la quita y la pone. Los sonidos:
  mover, girar, encajar, soltar de golpe, las filas (un arpegio de campanas,
  más largo cuantas más filas), el nivel nuevo y el final.
- **Récords**: los diez mejores de cada forma de jugar (`Puntos1=` y
  `Variadas1=`), con el nivel inicial, las piezas, la música, los sonidos y la
  sombra, en `BLOQUES.REC`. P o Esc pausa (y sola, si la ventana deja de ser
  la activa).

### Rompemuros

Una pala, una bola y un muro de **13 columnas** de ladrillos. La pala sigue a
la flecha del ratón (o ← → con A D, más deprisa con Mayús, o la rueda); un
clic o Espacio suelta la bola (o dispara).

- **La bola sale de la pala** con un ángulo según dónde la toca (hasta 60
  grados), va algo más deprisa con cada golpe (hasta un tope) y cada nivel
  empieza un poco más rápido; nunca va casi de lado. La física: cuatro pasos
  por pulso (400 por segundo), primero en x y luego en y (así se sabe en qué
  cara ha dado).
- **Los ladrillos**, cada uno con su dibujo además de su color: los normales
  (rayas, puntos, un rombo, diagonales, cuadros, rayas de pie, aspas, liso:
  un golpe), los **duros** (remaches; dos golpes: con el primero se rajan),
  los **muy duros** (doble marco; tres), los de **metal** (tornillos y brillo:
  no se rompen, ni hacen falta), los **explosivos** (un aspa: se llevan los de
  alrededor, y los de alrededor de esos si también lo son) y los de **premio**
  (una estrella: siempre sueltan una cápsula). Al romperse, saltan trozos.
- **Los premios**: cápsulas que caen (uno de cada seis ladrillos), cada una con
  su **letra**, su dibujo y su color: **L** pala larga, **C** pala corta, **M**
  tres bolas, **P** pala pegajosa (la bola se queda en la pala hasta soltarla),
  **R** bola lenta, **D** disparos (dos cañones en la pala) y **V** una vida
  más. Duran un rato.
- **24 niveles propios**: Primeros ladrillos, Pirámide, Ajedrez, Corazón,
  Franjas duras, El disquete (el de Hispa-DOS), Almenas, Rombos, Barriles,
  Escalera, La flor, Pasillos de metal, La ola, El barco, Muro doble, El sol,
  La llave, Explosiones en cadena, El cactus, Laberinto, Arcoíris, La casa,
  Fortaleza y Gran final; cada uno con su fondo.
- **El editor** (Juego › Editor de niveles...): uno nuevo, vacío o desde el
  nivel en que se está, o uno de los guardados; un clic pone el ladrillo
  elegido (en la paleta de abajo, o con las teclas 1 a 9), el botón derecho lo
  quita; G guarda (hasta diez, en `ROMPEMUR.NIV`, al lado de los récords: un
  nivel por renglón), J lo juega y Esc sale. «Jugar mis niveles» juega los
  guardados uno tras otro.

### Hispa-Pinball: «La Feria»

Una mesa propia, de una **feria de pueblo de noche**: el suelo, un cielo
violeta con estrellas y la carpa de rayas rojas y blancas con su orla de
banderines; arriba, las tres **calles F, E y R** y las tres **tazas** (los
bumpers, como las de la atracción); a la izquierda, la **montaña rusa** (una
rampa que sube y suelta la bola arriba, junto a las calles); a la derecha, el
**tiro al blanco** (tres dianas que se tumban); en medio, la **tómbola** (un
agujero con su rueda de colores que se traga la bola, da un premio y la
devuelve) y la **noria**, pintada en el suelo, con las cinco misiones en sus
barquillas y la estrella de la Gran Feria en el eje; abajo, las dos hondas,
los pasillos **I** y **A**, los multiplicadores x2 a x5 y los dos flippers.
Nada es de otra mesa: ni la forma, ni el tema, ni los dibujos, ni los textos.

**Cómo se ve: en perspectiva, desde el jugador.** La mesa se proyecta como una
de verdad vista desde delante y desde arriba: cada fila de la pantalla es una
distancia de la mesa (lo de lejos, más estrecho y más oscuro), las piezas
tienen volumen (paredes de madera con el canto dorado, guías de metal,
postes, las tazas con su aro, su cuerpo y su tapa, las hondas de plástico
blanco con su goma, las dianas, la rampa de plástico azul con sus barandillas,
los flippers de goma roja con lo de arriba crema), con sus caras iluminadas
según hacia dónde miran, y un brillo de cristal en diagonal. La bola es de
acero (la luz de arriba a la izquierda, el reflejo de la mesa abajo y su
brillo) y lleva su sombra; en la rampa sube y se hace más grande. Las luces se
encienden de verdad (con su resplandor). Se adapta a la pantalla: a 1024 x 600
(el HP Mini) la mesa ocupa el alto, con **el cartel de la feria a la
izquierda** (con la **noria que gira**) y **el marcador a la derecha**: los
puntos y los mensajes en una matriz de puntos ámbar (los largos pasan de
derecha a izquierda), la bola, el multiplicador, el récord, las misiones (la
que toca, marcada; las hechas, con su señal) y las teclas. A 1280 x 720 o más,
todo más grande; en una ventana pequeña, sin el cartel.

**Cómo está hecho** (`pinball.c`, `pinmesa.c`, `pinfis.c`):

- **La física**, en el plano de la mesa (2D, en unidades de la mesa: 500 de
  ancho por 1000 de largo, unos milímetros; la bola, de 12,5 de radio):
  gravedad hacia el jugador (la de la mesa inclinada; más en la rampa, que
  sube), un poco de roce al rodar, y choques con **segmentos** (con su grosor:
  las paredes, las guías, las gomas, las dianas, la puerta de un solo sentido
  del lanzador), **círculos** (los postes y las tazas, que patean) y
  **flippers** (un palo que gira, más grueso en el eje que en la punta). Cada
  paso (400 por segundo) se parte en los **subpasos** que hagan falta para que
  ni la bola ni la punta de un flipper que se mueve avancen más de un cuarto del
  radio de la bola en uno (hasta 64): así su centro no puede cruzar una pared
  sin haber chocado antes, y **no atraviesa nada a ninguna velocidad** (las
  pruebas lo miran con miles de bolas de hasta 15.000 unidades por segundo).
  En cada choque, lo que va hacia la cosa se da la vuelta por su rebote, y en
  los flippers con lo que se mueve la goma en ese punto (así golpean: una bola
  parada en el flipper sale a unas 1.400 unidades por segundo); las hondas y
  las tazas dan además su patada. Dos bolas chocan entre sí. La rampa es otra
  «capa»: unas rayas (sensores) cambian la bola de capa al entrar y al salir.
  Una caja alrededor de cada segmento descarta casi todos sin hacer cuentas.
- **El fondo, una vez**: el dibujo del suelo se hace en la mesa (`mesa_suelo`:
  apagado, encendido y el mapa de qué punto es de qué luz) y se proyecta fila
  a fila con su textura (con las dos mezclas de los cuatro puntos de al lado);
  luego las piezas, de atrás adelante, en las dos versiones; y, de cada punto,
  **su profundidad** (para que la bola se esconda detrás de lo que tiene
  delante) y de qué luz es: cada luz son unos tramos de filas, que se copian de
  la versión encendida o de la apagada cuando cambia. Se rehace al cambiar el
  tamaño («Preparando la mesa...»).
- **En cada cuadro**, solo lo que se mueve (la bola con su sombra, los
  flippers, el émbolo) y solo si ha cambiado o le toca algo que ha cambiado:
  se borra de la base lo de antes y se pinta lo de ahora, de atrás adelante.
- **Las reglas**: tres bolas. Las calles F, E y R (al pasar por ellas) y los
  pasillos I y A encienden **FERIA**: con la palabra entera, el multiplicador
  del bonus sube (hasta x5). Los flippers corren las letras de arriba (el
  «cambio de calle»). **Cinco misiones**, una tras otra, con su texto en el
  marcador: encender F-E-R-I-A; subir 3 veces a la montaña rusa; tumbar las 3
  dianas del tiro; 20 golpes en las tazas; meter la bola en la tómbola. Cada
  una, 100.000 puntos por su número (y por la vuelta); con las cinco, **¡la
  Gran Feria!**: otra bola a la vez y los puntos al doble mientras haya dos.
  La tómbola da un premio (puntos, el multiplicador, una letra, más «otra
  vez»); tras el tiro al blanco, **la bola extra**. Al lanzar, la calle que
  parpadea vale el **tiro de habilidad**. Los primeros 10 s de cada bola, si
  se cuela, vuelve: **«¡Otra vez!»**. Al perder la bola, **el bonus**: las
  letras, las rampas, las dianas y las tazas de esa bola, por el
  multiplicador. Si una bola se queda quieta 3 s fuera de los flippers y del
  lanzador, un empujoncito («Buscando la bola...»).
- **Empujar la mesa** (X, el punto, la flecha arriba) da a la bola un poco de
  velocidad hacia un lado o hacia arriba; cada empujón suma «temblor», que se
  va pasando: con mucho, **«¡Cuidado!»** y luego **FALTA**: los flippers se
  apagan (grises) hasta que se pierde la bola, y no hay bonus.
- **Las teclas**: flipper izquierdo, **Z**, Mayús izquierda, Control izquierdo,
  ← o el botón izquierdo del ratón; derecho, **«-»** (donde otros teclados
  tienen la «/»), Mayús derecha, Control derecho, → o el botón derecho.
  **Lanzar**: mantener Espacio (o ↓, o Intro) y soltar: cuanta más fuerza, más
  rápido sale. P pausa; **Esc, el menú** (seguir, partida nueva, música,
  ventana o pantalla completa, récords, salir); F2 otra partida; F11 ventana o
  pantalla completa. Empieza a pantalla completa (`/VENTANA`: en una ventana).
- **Los sonidos** (sintetizados): los flippers, las tazas, las hondas, las
  dianas, la rampa, el muelle, la tómbola, la falta, la bola perdida, las
  campanillas de las letras y el organillo de las misiones; y **un vals de
  feria** propio, de fondo (M lo quita).
- `/SOLO` juega solo (los flippers saltan cuando la bola llega, y lanza solo):
  para las pruebas y para ver la mesa en marcha.

### Los de Hispa-386

Las mismas reglas y los mismos tableros, ahora con la ventana que se estira,
sonido y los récords en la carpeta del usuario (cada uno, su `.REC`):

- **Culebra** (28 x 18): las mismas velocidades (275, 220 y 165 ms por paso, y
  55 menos por nivel, cada cinco frutas), los mismos muros, los mismos puntos
  (5 por la suma de la velocidad, el nivel y los muros) y el mismo dibujo; los
  diez mejores sin muros y con muros. `/P`, paso a paso.
- **Campo de minas**: Pequeño, Mediano, Grande y Personalizado (el ancho, el
  alto y las minas, de unas listas); la primera losa nunca tiene mina; clic,
  botón derecho o Mayús+clic, dos clics en un número; teclado; el rombo (con
  su forma, además del color, al ganar y al perder: una marca o un aspa); los
  mejores tiempos de cada tablero. `/P`, el tablero de prueba de Hispa-386.
- **Solitario**: la baraja francesa o la española, con las cartas dibujadas
  en Hispa-386 (las pintas, los índices y las figuras), a la escala que pida
  la ventana; arrastrar (la carta o la escalera vuelve si no vale), dos clics
  o el botón derecho, Espacio, S, deshacer (512 pasos); las mismas claves de
  `SOLITARI.REC` (`Jugadas=`, `Ganadas=`, `Tiempo=`, `Movimientos=`, y los de
  la francesa con `Francesa ...`). `/CASI`, todo subido menos los reyes.
- **Tragabolas**: los tres jardines, los tres erizos con sus maneras (el
  granate va a por el Tragón, el añil al azar, el marrón le sale al paso), las
  campanas, las vueltas más rápidas; ahora el Tragón y los erizos van suaves de
  casilla a casilla.
- **Almacén**: los 24 niveles (tools/almacen_niveles.py los resuelve todos),
  deshacer, empezar otra vez, cambiar de nivel (al primero, a los resueltos y
  al siguiente), un clic en la fila o la columna del mozo; las cajas en su
  sitio, verdes **y con una marca blanca**; las marcas del suelo, un aro con
  un aspa. `ALMACEN.REC`: `Nivel=`, `Mejor1=` ... y `Empujones1=` ...

### Lo que gasta (el HP Mini 5103, Atom N455)

Medido como el Reproductor, en QEMU con **`-cpu n270 -icount shift=0`** (un
Atom N270, el mismo núcleo que el N455, haciendo mil millones de
instrucciones por segundo; los juegos son `-march=i586` y `hacer.sh` comprueba
con `objdump` que no llevan CMOV ni FCOMI): lo que dice `/MIDE` (los ciclos
del juego, de sus llamadas al sistema y de subir lo pintado; sin lo que el
escritorio tarda en componer la pantalla). El N455 va a 1,66 GHz; con lo que
tarda su x87, cuente hasta el doble.

| Qué | Lo que gasta | Cuadros por segundo |
|---|---|---|
| **Hispa-Pinball** a pantalla completa a 1024 x 600, jugando (`/SOLO`) | **3,7 %** (la física, 0,2 %; pintar, 2,8 %; subirlo, 0,6 %) | **60** |
| Rompemuros jugando (`/SOLA`) | 0,4 % | 60 |
| Hacer la mesa del pinball a 1024 x 600 (una vez, al abrirlo o cambiar el tamaño) | 286 millones de ciclos: un tercio de segundo | |

Al principio el pinball gastaba el 11 %: repintaba en cada cuadro los
flippers y el émbolo aunque no se movieran. Ahora cada cosa que se mueve se
repinta solo si ha cambiado (o si toca algo que ha cambiado).

### Dónde está

- `castel/nucleo32/juegos/`: `juego.h`, `juego.c`, `dibujo.c`, `sintes.c` (lo
  común); `bloques.c`, `rompemur.c`, `pinball.c` + `pinmesa.c` + `pinfis.c`,
  `culebra.c`, `minas.c`, `solitar.c`, `tragabol.c`, `almacen.c`;
  `datos386.py` (lo de Hispa-386 y la letra, a un `.h` al compilar),
  `hazicono.py` (los iconos `.ICP`), `hacer.sh CARPETA` (los ocho programas, y
  al lado sus `.MNU` con `tipo=Juegos` y sus `.ICP`; con la biblioteca de C y
  la entrada de Comprimidos: `../comprim/base.c`, `entrada.asm`,
  `pentium.ld`), `paquete.sh SALIDA`, `LEEME.txt` y `prueba/` (las pruebas en
  el anfitrión: `anfitrion.sh`, `prueba_pinball.c`, `prueba_sonido.c`, y un
  `pentium.h` de mentira).
- **El paquete «juegos» 1.0** (tipo juegos; `OPCIONALES` de `tools/hpq.py`,
  marcado `(JUEGOS2)`): los ocho en `\HISPA\JUEGOS`, sus accesos y sus iconos
  en `\HISPA\MENU` y `\HISPA\JUEGOS\LEEME.TXT`. Necesita base >= 0.8.4 (las
  llamadas 181 y 182); el sonido, si está.

### Probarlo

`SOLO=juegos castel/pruebas.sh` (la parte 39, en `castel/pruebas_juegos.sh`;
unos 16 minutos en el VPS, 14 en el PC de Albinyana; 98 comprobaciones): en el anfitrión, con ASan y UBSan, **la física del pinball** —4.000
bolas por la mesa de verdad, desde sitios y en direcciones al azar, de 100 a
15.000 unidades por segundo (sin el tope del juego), y ninguna sale por las
paredes de fuera, cruza la del lanzador ni se mete en un poste o una pared;
en una caja sin roce y con rebote 1, la rapidez sigue igual tras 30 s y más
de 120 choques; con la gravedad, la energía no se va más de un 3 %; con rebote
0,5, de frente sale a la mitad; 2.000 bolas soltadas por la mesa (una de
cada diez, encima del canal de la rampa), con los flippers abajo, caen todas
(no hay rincones ni repisas donde se quede quieta: así se encontraron dos, la
tapa del canal y el final de las guías de los pasillos); una bola quieta en cada flipper sale
disparada al pulsarlo; y 300 bolas de 1.500 a 4.200 por segundo contra el
flipper que sube, sin atravesarlo—, la música de `sintes.c` y los 24 niveles
de Almacén con solución. Luego los programas (sin CMOV ni FCOMI) y el
paquete; y en QEMU, en un disco con `\JUEGOS` y los accesos en `\MENU`: el
menú Inicio con la carpeta Juegos y sus ocho, uno abierto desde ahí; y cada
juego desde la Consola con teclas grabadas (Bloques: una Viga en el pozo de
prueba que quita cuatro filas a la vez —824 puntos y 1.000 del «¡Limpio!»—,
la reserva, la música por la tarjeta y la partida hasta el final; Culebra: a
la fruta y contra el borde; Campo de minas y Solitario, ganados; Tragabolas;
Almacén, el primer nivel; Rompemuros y el pinball, solos; el pinball también
a mano, con el lanzador mantenido, a 1024 x 600 y a pantalla completa), los
**récords** en `\AJUSTES\JUEGOS` del disco, **sin el servicio de sonido**
(en silencio, sin fallar) y **lo que gastan en el Atom N270** de QEMU.

### Lo que falta

- Probarlos en el HP Mini, el Toshiba y los Mac (el sonido y los 60 cuadros de
  verdad; con QEMU, el escritorio compone a 100 por segundo).
- Los mandos (joysticks) cuando el núcleo los tenga; el pinball con más mesas.
- Pintura (en Hispa-386 es un `.HVP`): con HVPRUN ya se puede abrir; hacerla
  de aquí, como los juegos.
- Las vibraciones de la pantalla al empujar la mesa del pinball.
## 14 duodevicies. Pluma 2 y la oficina de 32 bits (PLUMA.BIN, rama pluma32)

*22/11/2026. Carlos: «Ya que funcionarán los programas de oficina en 32
bits, podríamos darles una cara nueva y actualizarlos con funciones propias
de 32 bits». Se empieza por Pluma. Lo cambiado fuera de
`castel/nucleo32/oficina/` lleva la marca «(PLUMA32)».*

| | |
|---|---|
| ![Pluma 2 en QEMU: formato, una tabla y una imagen](pentium/pluma/pl1.png) | ![Exportado a PDF (la barra de estado lo dice)](pentium/pluma/pl2.png) |
| ![Ortografía (F7)](pentium/pluma/pl3.png) | ![Vuelto a abrir: PRUEBA.PLU](pentium/pluma/pl4.png) |
| ![El menú Formato (Alt+F): lo que aún no hay, en gris](pentium/pluma/pl5.png) | ![El cuadro Fuentes](pentium/pluma/pl6.png) |
| ![En el anfitrión (1024 x 700): estilos, tabla, imagen](pentium/pluma/h1.png) | ![El cuadro Fuentes, con su muestra](pentium/pluma/h3.png) |

**Qué es.** Pluma 2 es el procesador de textos nativo de Hispa-Pentium: un
programa del anillo 3 de 32 bits (`\HISPA\PLUMA.BIN`, unos 680 KB con las
seis DejaVu dentro), sin HVPRUN, en **C portable**: el mismo código se
compila para Hispa-64 cambiando solo `comun/so_*.c` (como Hispa-PDF). El
Pluma de Hispa-386 (`PLUMA.HVP`) sigue para Hispa-386 y para quien no tenga
el paquete; con el paquete `pluma` instalado, el menú Inicio (Oficina) y Mi
equipo (los `.PLU`, `.ODT`, `.DOCX`, `.DOC` y `.RTF`) usan Pluma 2.

**La cara nueva** (el croquis de Carlos, al estilo de Word 6): la barra de
menús con los menús que pidió el 16/11 (Archivo, Edición, Ver, Insertar,
Formato, Herramientas, Tabla, Ventana, ?: lo que aún no hay sale en gris),
la barra de herramientas (nuevo, abrir, guardar, imprimir, presentación
preliminar, ortografía, cortar, copiar, pegar, copiar formato, deshacer,
rehacer, tabla, imagen, salto de página, PDF, ¶, buscar, zoom) y la de
formato (Estilo, Fuente, Tamaño, N K S, color de la letra y resaltado,
alineación, numeración, viñetas, sangrías, bordes), con **iconos propios**
dibujados con rayas suavizadas a cualquier tamaño; la **regla** con las
sangrías (primera línea, izquierda, derecha) y las tabulaciones que se
arrastran (un clic pone una del tipo del botón de la izquierda; arrastrada
fuera, se quita); la **vista de página** (las hojas una debajo de otra, con
las esquinas de los márgenes) con **zoom** (Ctrl+rueda, la lista, Ver > Zoom,
ancho de página); la **presentación preliminar**; la barra de estado (página
X de Y, la línea en la página, las palabras, el idioma, lo que hace el
botón que hay debajo del ratón). Nada depende solo del color: lo activo va
hundido y con una raya debajo, el foco con un borde grueso, lo elegido de
una lista con una flecha, las faltas con un **trazo ondulado** (no una raya
roja). Los menús son los del sistema (la llamada 39; Alt+letra los abre y
las flechas pasan al de al lado).

**Lo que hace** (el documento, `pluma/doc.h`): párrafos con tramos de
formato (letra, tamaño, negrita, cursiva, subrayado, tachado, color,
resaltado, super y subíndice, versalitas); estilos con nombre (Normal,
Título, Título 1-3, Subtítulo, Cita, Párrafo de lista, Encabezado, Pie, Nota
al pie, Sin espaciado y los que se creen: Formato > Estilo, «Definir con lo
elegido»); alineación y justificado; sangrías (también francesa);
interlineado sencillo, 1,15, 1,5, doble, exacto o mínimo; espacio antes y
después; salto de página antes y «con el siguiente»; tabulaciones a la
izquierda, centradas, a la derecha y decimales, con relleno de puntos;
listas con viñetas, números, letras y romanos, con niveles (Tab y Mayús+Tab)
y número de inicio; **tablas** (insertar filas y columnas, quitarlas, unir y
dividir celdas a lo ancho y a lo alto, bordes, fondo de celda, ancho de
columna, fila de títulos; Tab pasa de celda y en la última hace otra fila);
**imágenes** PNG, JPG, BMP y GIF (stb_image), en la línea o con el texto
alrededor a un lado, que se agrandan arrastrando su esquina; saltos de
página; **encabezado y pie** con el número de página y de páginas (y sin
ellos en la portada); notas al pie (solo su número, de momento); deshacer y
rehacer **sin límite** (cada cambio guarda los párrafos que toca; las
palabras que se escriben seguidas van en un paso); buscar y reemplazar (sin
mirar mayúsculas ni tildes, o exacto); ir a una página; contar palabras;
cambiar mayúsculas; fecha, campos y símbolos; copiar formato con la brocha;
y el portapapeles del sistema (lo copiado dentro de Pluma se pega con su
formato).

**Letras de verdad**: TrueType con `stb_truetype` y grises (16 bits de
precisión, un poco de gamma), con un tercio de punto de precisión a lo
ancho: las seis DejaVu de dentro (Sans, Serif y Sans Mono, normal y
negrita; la cursiva se hace inclinando 12°, igual en la pantalla que en el
PDF) y las `.TTF` que el usuario ponga en `\DOCUMENT\LETRAS` (o `\LETRAS`),
comprobadas antes de usarlas (`comun/ttf.c`: la comprobación de Hispa-PDF;
stb_truetype no mira los límites). Una familia que no está («Times New
Roman», «Calibri», «Roble» de Hispa-386) se ve con la DejaVu más parecida y
se guarda con su nombre. **WYSIWYG**: todo se mide en twips con lo que
avanza cada letra en su TrueType, y `pluma/pinta_pag.c` recorre la página
igual para la pantalla que para el PDF.

**Formatos** (se conocen por lo de dentro, no por la extensión):

| | Leer | Escribir |
|---|---|---|
| `.PLU` | los de Hispa-386 (texto 437, formato, tipo y tamaño, tablas de 386) y los de Pluma 2 | delante, lo que entiende Pluma de 386 (que no mira lo de detrás); detrás («PLU2»), todo lo de Pluma 2: no se pierde nada |
| `.ODT` | texto, estilos, formato, listas, tablas con celdas unidas, imágenes, página, encabezado y pie con campos, notas, título y autor | lo mismo |
| `.DOCX` | lo mismo (numbering.xml, gridSpan/vMerge, la letra del tema) | lo mismo |
| `.RTF` | 1252/437 y \u, letras y colores, estilos, listas, tablas (\clmgf, \clvmgf), imágenes PNG/JPG, página, encabezado y pie | lo mismo (solo ASCII) |
| `.TXT` | 437 o UTF-8 | 437 con CR LF |
| `.PDF` | (no: Hispa-PDF) | **exportar**, con las TrueType incrustadas (subconjunto, CIDFontType2 con ToUnicode: se busca y se copia), marcadores con los títulos, imágenes JPEG tal cual |

El núcleo aún crea solo nombres 8+3: «Guardar como carta.docx» queda
`CARTA.DOC` (Pluma lo vuelve a abrir como DOCX, por lo de dentro) y lo dice
en la barra de estado. Los `.DOC` binarios de Word 97-2003 no se abren (se
dice por qué). **Imprimir**: aún no hay impresoras; Archivo > Imprimir lo
explica y lleva a Exportar a PDF.

**El corrector** (`comun/orto.c`): el de la oficina de Hispa-386
(`ortografia.inc`) pasado a C, con el mismo `DICCIO.DAT` (docs/ORTOGRAFIA.md)
y sus mismas respuestas (258.088 consultas comparadas, 0 distintas); subraya
mientras se escribe (no la palabra que se está escribiendo), propone con el
botón derecho (y «Añadir al diccionario», «Omitir todas») y F7 recorre el
documento (Cambiar, Cambiar todas, Omitir, Omitir todas, Añadir). Las
palabras del usuario, en `\DOCUMENT\PROPIAS.TXT`.

**Las teclas**: las de Word en español que pidió Carlos (Ctrl+U nuevo,
Ctrl+A abrir, Ctrl+G guardar, Ctrl+P imprimir, Ctrl+E todo, Ctrl+B buscar,
Ctrl+L reemplazar, Ctrl+N/K/S negrita, cursiva, subrayado, Ctrl+Q/T/D
izquierda, centro, derecha), Ctrl+Z/Y, Ctrl+X/C/V, Ctrl+R salto de página
(como en Pluma de 386), Ctrl+O/W letra más grande/más pequeña, F5 ir a, F7
ortografía, Mayús+Intro salto de línea; Ctrl+flechas y
Ctrl+Inicio/Fin (Control, del mapa de teclas de la llamada 181). Ctrl+I,
Ctrl+J y Ctrl+H no se pueden: el teclado las da como Tab, Intro y Retroceso.

### La oficina de 32 bits: la biblioteca común (`castel/nucleo32/oficina/comun`)

Lo que comparten Pluma 2 y los que vengan (Cuentas 2 la primera), en C
portable. Cada programa lista sus fuentes (`pluma/fuentes.lst`) y se compila
con `comun/so_pentium.c` (Hispa-Pentium) o `comun/so_anfitrion.c` (Linux:
las pruebas y el modelo de Hispa-64):

| Pieza | Qué da |
|---|---|
| `so.h`, `so_pentium.c`, `so_anfitrion.c` | lo único que cambia de un sistema a otro: memoria (la de Hispa-PDF), archivos y carpetas (rutas en UTF-8), la ventana (llamadas 32-36, 39, 40, 41, 80, 81, 181), los sucesos ya en Unicode (`so_suceso`), el portapapeles, la hora. En Linux, una **ventana de mentira** que se maneja con un guion (`OFI_GUION`: escribe, tecla, clic, doble, arrastra, rueda, elige, captura...) y deja capturas `.ppm`. (PINTURA32) El fondo del escritorio (`so_fondo_escritorio`: la llamada 172; en Linux, `fondo.ppm`), la pantalla entera (`so_pantalla_entera`) y en el guion `arrastra ... der|ctrl|mayus|pasos N` y `traza X1 Y1 X2 Y2 ...` |
| `entrada.asm`, `pentium.ld`, `inc/` | la cabecera HPU3 y la entrada (llama a `ofi_principal`), el enlace en 0x40000000, las cabeceras de C sin biblioteca |
| `texto.h` | UTF-8, UTF-32, la 437 de Hispa (con Á, Í, Ó, Ú, €), mayúsculas, un `printf` pequeño (`fmt`, `dice`) y el búfer que crece (`bufer`, `buf_xml`...) |
| `ttf.h` | las TrueType sin fiarse de ellas (comprobar, el glifo de una letra, la familia del `name`) y el **subconjunto** para un PDF |
| `letras.h` | las letras: las DejaVu de dentro (`haz_letras.py`) y las del usuario, la familia más parecida, lo que mide cada letra (en milésimas de em) y su dibujo con grises guardado |
| `lienzo.h` | dibujar en un lienzo 0x00RRGGBB: rectángulos, esquinas redondas, rayas y polígonos suavizados, imágenes a escala con alfa, la onda del corrector, texto |
| `ui.h`, `iconos.c` | la cara: barra de menús, barras de herramientas (botones, conmutadores, listas, colores), **regla**, barras de desplazamiento, barra de estado y **cuadros de diálogo** (rótulos, campos, números con flechas, botones, casillas, opciones, listas, desplegables, muestras); 37 iconos |
| `imagen.h` | PNG, JPG, BMP y GIF con stb_image (con topes); (PINTURA32) con otro tope (`imagen_lee_max`) y los TGA, que no tienen firma (`imagen_lee_tga`) |
| `zip.h`, `miniz_ofi.c` | leer y escribir ZIP con miniz (topes: 64 MB por archivo, 256 MB en total, 20.000 entradas) |
| `xml.h` | un XML seguro (sin recursión, sin DTD) en árbol, con caminos (`xml_camino(n, "w:body/w:p")`) y lo de escribirlo: para ODT/DOCX y luego ODS/XLSX |
| `pdfsal.h` | escribir PDF: páginas, texto con la x de cada letra, TrueType incrustadas, imágenes, rayas, rectángulos, marcadores y metadatos |
| `orto.h` | el corrector de español (`DICCIO.DAT`) |

Lo de los documentos de texto de ODF y OOXML que no es de Pluma (los
estilos, las medidas, los colores) va en `pluma/f_xmlcomun.c`, que valdrá
para ODS y XLSX.

### Cómo está hecho Pluma 2 (`castel/nucleo32/oficina/pluma`)

```
doc.h, doc.c        el documento: párrafos en UTF-32 con su formato por letra (los
                    formatos, sin repetir), estilos, tablas (cada celda un párrafo),
                    imágenes (el archivo tal cual), notas, la página
maqueta.c           partir en líneas (con lo que mide cada letra en twips) y repartir en
                    páginas: incremental (solo se rehace el párrafo que cambia; repartir
                    es sumar), así cientos de páginas van igual de ligeras
editar.c            los cambios y deshacer/rehacer sin límite
pinta_pag.c         el recorrido de una página: el mismo para la pantalla y el PDF
vista.c             la vista de página, el cursor, lo elegido, las faltas, el zoom
ventana.c           la ventana, los menús, las barras, el teclado y el ratón
dialogos.c          los cuadros (abrir y guardar, fuente, párrafo, tabulaciones, página,
                    tabla, imagen, buscar, encabezado y pie, estilos, ortografía...)
f_plu.c f_odt.c f_docx.c f_rtf.c f_pdf.c archivo.c   los formatos
orto_pluma.c        el corrector en Pluma         principal.c   la orden y --convierte
hacer.sh, anfitrion.sh, paquete.sh, fuentes.lst, LEEME.txt, pluma32.png, pruebas/
```

**Medidas.** En QEMU con la CPU de un Atom (`-cpu n270 -icount shift=1`:
unos 500 millones de instrucciones por segundo, menos de lo que da un N455
de verdad) y un documento de 101 páginas (`PLUMA --mide 100 40`): **24 ms
por letra** escrita en medio (maquetar y pintar la ventana; la peor, 30 ms)
y 36 ms cada Av Pág; unos 5,7 MB de memoria. Al principio eran 96 ms:
pintar las barras con sus iconos cada vez; ahora cada barra se repinta solo
si cambia (su «firma») y al sistema va solo la franja que cambia. En el
anfitrión, un PDF de 101 páginas, 152 KB en 57 ms.

**El paquete** `pluma` 2.0 (OPCIONALES de `tools/hpq.py`, tipo oficina,
`base >= 0.8.3`): `\HISPA\PLUMA.BIN`, `\HISPA\PLUMA\DICCIO.DAT`,
`\HISPA\PLUMA\LEEME.TXT` y `\HISPA\MENU\PLUMA.MNU` y `.ICP`;
`castel/nucleo32/oficina/pluma/paquete.sh SALIDA`. Para que el menú y Mi
equipo lo usen en vez del de 386 hace falta el núcleo (`inicio.cas`) y el
`equipo` (`exoper.cas`) de esta rama.

**Probarlo**: `castel/pruebas.sh`, parte 41 (`SOLO=pluma`,
`castel/pruebas_pluma.sh`): las pruebas de cada parte en el anfitrión con
ASan y UBSan (`pluma/pruebas/formatos.sh`, `pdf.sh`, `rtf.sh`, `orto.sh`,
con sus fuzz de ODT, DOCX, RTF y DICCIO.DAT), la ventana con un guion, la
ida y vuelta de lo guardado por ODT, DOCX y RTF, la ventana en QEMU (escribir
con formato, tabla, imagen, guardar, exportar, cerrar y abrir otra vez, el
corrector (F7), el menú Formato y el cuadro Fuentes; y lo guardado, mirado
desde fuera) y la medida en el Atom; todo bien el 22/11. En el VPS no está LibreOffice Writer (solo core, draw e
impress): las comparaciones con él se saltan, y los ODT y DOCX de prueba los
hace `pruebas/haz_docs.py` con la forma de los de LibreOffice y Word.

**Lo que falta**: imprimir (cuando haya impresoras); escribir el texto de
las notas al pie (se leen y se guardan, pero aún no se editan ni se pintan
abajo); columnas, secciones, sinónimos, autocorrección, combinar
correspondencia, control de cambios y comentarios; nombres largos al
guardar (el núcleo); imágenes en el encabezado; tablas dentro de tablas;
la cursiva de verdad de las DejaVu (hoy, inclinada).

### El plan para el resto de la oficina

Con el mismo patrón (núcleo en C portable sobre `oficina/comun`, la misma
cara, sus pruebas en el anfitrión y en QEMU, su paquete): **Cuentas 2**
(hecha: la sección siguiente), **Datos 2**, **Presentaciones 2** (ODP/PPTX y
pase a pantalla completa), **Publicaciones 2** (marcos sobre la maqueta de
Pluma) y **Facturas 2** (con el PDF de `pdfsal`; y las tablas y los formatos
de número de Cuentas 2). Los `.HVP` siguen para Hispa-386. Ver
docs/pentium/METAS.md.

## 14 undevicies. Correo (CORREO.BIN, rama correo)

*22/11/2026. Lo pidió Carlos («ya que tenemos conexión segura, podemos empezar
con el cliente de correo»). Todo lo nuevo, en `castel/nucleo32/correo/`; lo
cambiado fuera lleva la marca «(CORREO)»: `tls/tls.c` (STARTTLS),
`permisos.cas` (el sello y el secreto), `exoper.cas` (los .EML),
`escritorio.cas` (el aviso al arrancar), `tools/hpq.py` (el paquete) y
`pruebas.sh` (la parte 42).*

| | |
|---|---|
| ![El asistente: los servidores, encontrados solos](pentium/correo/asistente.png) | ![Tres paneles a 1024 x 600 (el HP Mini)](pentium/correo/tres-paneles.png) |
| ![La suplantación: «[!] Cuidado»](pentium/correo/suplantacion.png) | ![Un adjunto con EICAR: Escudo no lo deja abrir](pentium/correo/escudo.png) |
| ![Escribir: la libreta completa «lu»](pentium/correo/escribir.png) | ![Sin red, a 800 x 600: dos paneles y lo guardado](pentium/correo/sin-red.png) |
| ![El enlace engañoso, avisado arriba](pentium/correo/enlace.png) | ![Un adjunto, con su clip (se quita con la X)](pentium/correo/adjuntar.png) |
| ![El asistente (1 de 2): la contraseña de aplicación](pentium/correo/asistente-1.png) | |

**Qué hace.** Varias cuentas **IMAP4rev1** (con IDLE —el correo nuevo llega
solo—, UIDPLUS, MOVE, SPECIAL-USE y LITERAL+ si el servidor los tiene) o
**POP3**, y **SMTP** para enviar (AUTH PLAIN o LOGIN). **Siempre cifrado**:
TLS desde el principio (993, 995, 465) o **STARTTLS** (143, 110, 587), con el
certificado y el nombre comprobados por `TLS.BIN` y su almacén de autoridades;
si no vale, se dice por qué (el texto de TLS.BIN) y **la contraseña no sale**.
«Permitir sin cifrar» solo para un servidor de la red de casa (10.x, 192.168.x,
172.16-31.x, 127.x, .local, .lan), con su aviso rojo y con «[!]». Los
servidores se **buscan solos**: los proveedores de siempre (Gmail, Outlook,
Yahoo, iCloud, GMX, AOL, Zoho, Telefónica), el autoconfig del dominio
(`autoconfig.dominio` y su `.well-known`), la **ISPDB de Mozilla** (la de
Thunderbird; `ispdb=` en `CORREO.INI` la cambia), los **SRV** del DNS (RFC
6186/8314: `_imaps._tcp`, `_submissions._tcp`, por UDP con el DNS del equipo) y,
si no, probando `imap.`, `mail.` y el dominio (993/143) y `smtp.`, `mail.`
(465/587). El asistente explica que **Gmail, Outlook, Yahoo e iCloud piden una
«contraseña de aplicación»**; **OAuth2 queda para más adelante**.

- **Los mensajes por dentro** (`mime.c`, `juegos.c`, `construye.c`; el agente
  de esta rama): multipart mixed/alternative/related/digest, message/rfc822,
  base64, quoted-printable y uuencode, cabeceras RFC 2047 (también partidas,
  con lenguaje, mal hechas o con 8 bits crudos), parámetros RFC 2231 (con sus
  trozos y su juego), direcciones con comillas, comentarios y grupos, fechas
  raras; **30 juegos de caracteres** (UTF-8, ISO-8859-1 a 16, Windows-1250 a
  1258, IBM437, CP850, KOI8-R/U, Mac; como los navegadores, el latin1 se lee
  como 1252); y hacer los mensajes (RFC 5322, CRLF, el texto en QP, los
  adjuntos en base64, los nombres en RFC 2231 y RFC 2047).
- **El HTML, seguro** (`html.c`): **sin JavaScript** (los `<script>`, los
  `on...=`, `javascript:`, `vbscript:`, `data:text/html` y los `<iframe>`
  fuera), **sin las imágenes de fuera** hasta pulsar «Mostrar imágenes» (así el
  píxel de rastreo no dice que se ha leído; los 1x1, los ocultos, ni así); las
  de dentro (`cid:`) se pintan (stb_image). Es un conversor propio a «texto con
  formato» (negrita, cursiva, títulos, listas, citas, tablas, enlaces,
  imágenes), no el motor de NetSurf: NetSurf con su CSS es mucho para un
  Atom con poca memoria, y así no hay ni una línea de JavaScript que
  desactivar. El texto: las citas con «>», `format=flowed`, las direcciones
  como enlaces.
- **La seguridad**: el remitente que no cuadra («Banco Santander
  <soporte@bancosantander.es>» <alerta@malo.ejemplo>, varios From, un
  Reply-To de otro dominio) sale en un recuadro con **«[!] Cuidado:»** y su
  porqué, y con un dibujo de aviso en la lista; **un enlace que dice una
  dirección y lleva a otra** se avisa arriba y, al pulsarlo, se pregunta
  enseñando adónde va de verdad (también `https://banco.es@malo.ejemplo/` y las
  IP); un enlace se abre en el Navegador solo tras preguntar. **Los adjuntos
  pasan por Escudo** antes de abrirse (`ESCUDO /DESCARGA`: si encuentra algo,
  su cuadro —cuarentena, borrarlo o dejarlo— y no se abre); un programa
  (.EXE, .COM, .BAT, .SCR, .JS, .VBS, .MSI, .LNK...) se pregunta además en
  rojo; sin Escudo instalado, se avisa. Se sacan a `X:\CORREO.TMP` (o
  `C:\CORREO.TMP`) con un nombre de 8+3 y se abren con lo suyo (`EQUIPO
  /ABRIR`). Los nombres con carpetas (`../../etc/passwd`) se quedan sin ellas.
- **La ventana** (`ventana.c`, `vista.c`, `redacta.c`, `dialogos.c`,
  `iconos.c`; en C sobre las llamadas 32 a 40, con los colores y la forma de
  `controles.cas`): **tres paneles** —las carpetas de cada cuenta (los sin leer
  **en negrita y con su número**; la cuenta conectada, con su candado), la
  lista y el mensaje— que se adaptan al ancho (a 1024 x 600, el HP Mini: 180 +
  400 + lo demás) y, **por debajo de 900 puntos, dos**: la lista o el mensaje,
  con «< Volver a la lista». La lista: columnas De, Asunto, Fecha y Tamaño
  (por debajo de 560 puntos, sin el tamaño), **ordenar** pulsando la cabecera
  (con su ▲/▼ dibujado), **hilos** opcionales (por In-Reply-To y References;
  cada hilo por lo más nuevo), sin leer con un sobre y en negrita, **destacado
  con una estrella** (que se pulsa), adjuntos con un clip, respondido con su
  flecha; **nada solo con el color**. **Buscar** en el servidor (UID SEARCH
  TEXT, con CHARSET UTF-8 y literal si lleva tildes) y, sin red, en lo bajado
  (asunto, remitente y el texto, sin tildes ni mayúsculas). Marcar leído,
  destacar, **mover** (UID MOVE, o COPY + \Deleted + UID EXPUNGE), **borrar a la
  papelera** (y en la papelera, del todo, preguntando), varios a la vez
  (Control y Mayús). **Escribir**: Para, CC y CCO con el **autocompletado de la
  libreta** (por el nombre o la dirección, sin tildes, primero los más usados),
  asunto, el texto (cursor, seleccionar, copiar y pegar con el portapapeles del
  sistema), **adjuntar** (un cuadro con las unidades y las carpetas, que busca
  al teclear), la **firma** de la cuenta, **responder** (con «Re:», la cita «> »
  y el In-Reply-To/References), **a todos** (sin uno mismo), **reenviar** (con
  sus adjuntos), y **HTML sencillo** si se quiere (*negrita*, _cursiva_,
  listas con «- », [enlaces](https://...)); **borradores en el servidor**
  (APPEND a Borradores con \Draft; «Seguir el borrador») y lo enviado en
  **Enviados**. Arrastrar desde Mi equipo, aún no: la principal no tiene
  `EV_SOLTADO` (está el botón «Adjuntar...»). La **libreta** (`libreta.c`,
  `vcard.c`): nuevo, cambiar, quitar, **importar y exportar vCard** (2.1, 3.0
  y 4.0; escribe 3.0). Los **avisos**: arriba, «Correo nuevo: N mensajes» (y en
  el título), y con el escritorio, **`CORREO /BANDEJA`** (lo lanza el
  escritorio al arrancar un sistema instalado; si `CORREO.INI` dice
  `avisar=no` o no hay cuentas con la contraseña guardada, acaba): mira cada
  tantos minutos (STATUS, sin tocar lo guardado) y saca una ventanita abajo a
  la derecha con «Leerlo» y «Ahora no», como `ACTUALIZ /BANDEJA`.
- **Sin conexión** (`almacen.c`): lo bajado se guarda en la carpeta del correo
  —`\USUARIOS\<USUARIO>\CORREO` si hay usuarios (la llamada 200 de la rama
  `usuarios`), y si no **`\HISPA\CORREO`** (o `\CORREO` en la memoria de
  arranque), que es **un secreto de CORREO.BIN** (`permisos.cas`: el sello
  `SELLO_CORREO` = 25 y la regla `CORREO\`): **ni ORDENES, ni Mi equipo, ni
  otro programa lo leen** (las contraseñas guardadas tampoco). Con un `base`
  de antes de esta rama no hay sello: entonces va en la raíz, sin secreto, y se
  apunta. Por cuenta, `Cn`; por carpeta, `Fnnn` con **`INDICE.IDX`** (las fichas
  de 192 octetos por orden de UID: remitente, asunto, fecha, tamaño,
  banderas, dónde está el mensaje, los resúmenes del hilo; se escribe solo lo
  cambiado) y **`CUERPOS.DAT`** (los mensajes bajados, uno detrás de otro; lo
  borrado se quita al compactar): **50.000 mensajes son 9 MB de índice y no
  50.000 archivos en una carpeta FAT**. Poner al día una carpeta: SELECT, UID
  SEARCH ALL (lo que ya no está se quita), las banderas de lo que se tenía (de
  20.000 para arriba, de los 2.000 últimos) y **las fichas que faltan de las más
  nuevas a las más viejas, en tramos de 300**, guardando y repintando detrás de
  cada tramo. Los cambios hechos sin red (leído, destacado) se suben al
  conectar; lo que se envía sin red queda en la **bandeja de salida**
  (`Cn\SALIDA`) y sale al conectar. Topes en `CORREO.INI`: lo más grande que
  se baja (25 MB), lo más que se guarda por carpeta, cada cuántos minutos se
  mira.

**La 1.0.2: el mensaje a toda la ventana (22/11/2026).** Lo pidió Carlos (con
la 1.0.1 ya en su cuenta de verdad: «en segundos sin fallos»): **dos clics en
un mensaje de la lista (o Intro)** lo abren **a toda la ventana de Correo**, como
Outlook o Thunderbird: arriba, «< Volver a la lista», Responder, A todos,
Reenviar, Borrar, «< Anterior» y «Siguiente >»; el mensaje, de lado a lado (la
rueda, Av Pág, Re Pág, las flechas, Espacio, para leer). **Esc** (o Retroceso,
o el botón) vuelve a la lista **con el mismo mensaje elegido y la lista igual**;
F8 y F7, el siguiente y el anterior; Supr lo borra y pasa al siguiente; Ctrl+R,
Ctrl+T y Ctrl+L, como siempre. La ventana de Correo ya se puede maximizar (y
lo está de entrada en las pantallas de hasta 1100 puntos). Un clic sigue
abriéndolo en su panel (con tres paneles; el teclado sigue en la lista); con
dos paneles, dos clics, a toda la ventana. Lo prueba la parte 42 (dos clics, F8,
F7, Av Pág y Esc: el mismo elegido y la lista igual punto a punto).

![El mensaje a toda la ventana](pentium/correo/completo.png)

**La 1.0.1: sin parpadeo («(PARPADEO)», 22/11/2026).** Carlos, con la 0.8.7:
«cuando paso el ratón por encima, sin pulsar, los campos para poner los datos
de la cuenta desaparecen unos milisegundos y vuelven a aparecer» (y lo mismo la
ventana principal). **La causa**, en Correo (no en el núcleo: al mover el
puntero, `ventanas.cas` solo repone los puntos de debajo de la flecha desde su
doble búfer): el bucle de la ventana lo repintaba todo **cada 40 ms y con cada
suceso, también el ratón que solo se mueve**, y los cuadros (el asistente, las
preguntas, elegir...) repintaban el fondo entero y luego el cuadro con cada
suceso y cada 100 ms; y cada cosa iba a la ventana por separado (la llamada 34,
orden a orden), así que el escritorio, al componer lo «ensuciado» cuando le
tocaba, podía enseñar el fondo ya pintado y el cuadro todavía no. **El
arreglo**: (1) **un lienzo propio** (`lienzo.c`, con las mismas cuentas que
`grafico.cas` y la letra de 8x16 de `letra.cas`, sacada a `letra8x16.h` por
`haz_letra.py`): todo se pinta ahí, fuera de la pantalla, y `ui_suceso` lo
**vuelca de una vez** (un solo OP_MAPA con las filas que han cambiado) antes de
esperar; (2) **se repinta solo si algo cambia**: `ui_espera` no devuelve el
ratón que solo se mueve (ni entrar ni salir de la ventana), el bucle principal
lleva su «sucio», y los cuadros pintan lo de debajo sin contarlo como cambiado
(ya está así en la pantalla) salvo donde estaba el cuadro antes. Correo cuenta
los movimientos del ratón y los repintados por ellos (`ventana: el ratón se ha
movido N veces; repintados por él: 0`). **Otros programas**: los de
`controles.cas` (Pluma, Bloc, Panel, ClicGest, Hispa-PDF...) ya pintan en un
lienzo y lo vuelcan; **Comprimidos y el Mirador** (C, `comprim/ui.c`) también
repintaban entero con cada movimiento del ratón: ya no (1.0.1, el mínimo:
`pintar = 0` para el ratón que solo pasa; un repintado de verdad suyo aún va
orden a orden).

**STARTTLS en TLS.BIN («(CORREO)» en `tls.c`).** La orden de conectar lleva en
`cab[4]` el protocolo (1 IMAP, 2 SMTP, 3 POP3): el servicio conecta, espera el
saludo, manda `STARTTLS` (en SMTP, tras su `EHLO`; en POP3, `STLS`) y, si el
servidor dice que sí, sigue con el apretón de manos de siempre. Lo plano lo hace
el servicio y no el programa: **el programa no ve nunca la conexión sin cifrar**
y no puede mandar nada por ella. Si el servidor no ofrece STARTTLS, el error
lleva la marca `0x5354` en `cab[1]` (Correo lo dice como tal: «la conexión
iría sin cifrar»), y si manda algo de más detrás de su «sí» (la inyección de
órdenes de antes del cifrado), no se sigue.

**Cómo está hecho** (como Hispa-PDF: un núcleo en C99 portable que se compila
tal cual en Linux —las pruebas con ASan— y en Hispa-64):

```
castel/nucleo32/correo/
  so.h, ui.h        lo único que se pide al sistema (archivos, tiempo, red, programas) y a la ventana
  so_pentium.c      Hispa-Pentium: la int 0x80, RED.BIN (90), TLS.BIN (99), las ventanas (32-40, 80)
  libc_pentium.c    la memoria (la de Hispa-PDF) y lo poco de la biblioteca de C (snprintf con «%.*s»)
  so_anfitrion.c    Linux: POSIX y OpenSSL, con el STARTTLS como el de TLS.BIN (el modelo para Hispa-64)
  red.c             la conexión con su búfer (renglones con tope, literales), HTTP pequeño, SRV del DNS
  imap.c            IMAP4rev1 (respuestas enteras con sus literales, un analizador sin recursión, UTF-7)
  smtp.c, pop3.c    enviar (relleno de puntos) y POP3 (UIDL, RETR, DELE)
  autocfg.c         los servidores de una dirección; cuentas.c: CUENTAS.INI, CORREO.INI
  almacen.c         INDICE.IDX y CUERPOS.DAT; motor.c: poner al día, bajar, mover, enviar, borradores, IDLE, POP3
  mime.c, juegos.c, construye.c, html.c, vcard.c, interno.h, juegos_tablas.h (haz_juegos.py)
  libreta.c, imagenes.c (stb_image), orden.c (CORREO /ORDEN), principal.c
  ventana.c, vista.c, redacta.c, dialogos.c, iconos.c, correo32.png
  hacer.sh, anfitrion.sh, paquete.sh, FUENTES, LEEME.txt
  pruebas/          servidor_correo.py, haz_buzones.py, prueba_servidor.py, pruebas_mime.sh,
                    prueba_mime.c, so_minimo.c, fuzz.py, fuzz_imap.py, compara_email.py, casos/
```

**Lo que se aguanta** (lo que dice el servidor es hostil): un renglón de más de
1 MB o un literal de más del tope (25 MB) cortan la conexión; las respuestas se
miran con un analizador sin recursión (los paréntesis anidados, con su
cuenta); MIME con sus topes (512 partes, 24 niveles, 256 cabeceras, 64 MB), sin
recursión, en tiempo lineal (un mensaje de 2 MB o un HTML de 1 MB, en décimas de
segundo con ASan); los registros del DNS, mirando cada octeto (y los punteros
que se apuntan, con tope).

**Las órdenes** (en la Consola; las usan las pruebas): `CORREO /ORDEN cuenta
CORREO CLAVE [ENTRADA PUERTO MODO SALIDA PUERTO MODO] [/POP3] [/SINCIFRAR]`
(sin los servidores, los busca), `autocfg`, `cuentas`, `carpetas [N]`, `al-dia
[N] [CARPETA]`, `lista`, `lee UID`, `envia PARA ASUNTO TEXTO [ADJUNTO...]`,
`busca TEXTO`, `mueve UID CARPETA`, `marca UID leido|noleido|destacado`.
Teclas de la ventana: F5 recibir, Ctrl+N escribir, Ctrl+R responder, Ctrl+T a
todos, Ctrl+L reenviar, Supr borrar, Ctrl+K mover, Ctrl+F buscar, S destacar, M
leído; al escribir, Ctrl+E (o Ctrl+Intro) enviar, Ctrl+S guardar el borrador,
Ctrl+B negrita (con HTML).

**Medidas.** `CORREO.BIN` mide 333 KB. **Un buzón de 10.000 mensajes en un
Atom N455** (QEMU `-cpu n270 -icount shift=0`: una instrucción, un
nanosegundo; el servidor de pruebas, en Python, en la misma máquina): la
primera vez, traer las 10.000 fichas lleva **42 s** —en tramos de 300: los
300 más nuevos se ven en algo más de un segundo, y se puede leer mientras
llegan; en Linux, el programa gasta 0,34 s de procesador para lo mismo, así
que casi todo es esperar al servidor y descifrar (AES-GCM: unos 5 MB)—, y
**abrirlo otra vez, con lo guardado, 0,26 s** (UID SEARCH ALL, las banderas y
el índice de 1,9 MB). El índice de 50.000 mensajes mide 9,6 MB en memoria.
Conectar con la cadena ya comprobada, 0,2 M ciclos de BearSSL (sesión
reanudada).

**El paquete** `correo` 1.0 (OPCIONALES de `tools/hpq.py`, tipo
`internet`): `\HISPA\CORREO.BIN`, `\HISPA\CORREO.TXT` (el LEEME, con la
licencia de stb_image) y `\HISPA\MENU\CORREO.MNU` y `.ICP` (con su icono, un
sobre con un sello verde; también en el escritorio). Lo hace
`castel/nucleo32/correo/paquete.sh SALIDA`. Necesita `base >= 0.8.6`, `red` y
`tls`; **el secreto de `\HISPA\CORREO` y el STARTTLS llegan con el `base` y el
`tls` de esta rama** (al publicarlos, subir sus versiones y que `correo` los
pida): con los de antes, Correo va igual por TLS en 993/995/465, guarda en la
raíz y STARTTLS no se puede.

**Probarlo**: `SOLO=correo castel/pruebas.sh` (la parte 42,
`castel/pruebas_correo.sh`, unos 15 minutos). **No usa ningún servidor ni
cuenta de verdad**: el servidor es el de pruebas en Python
(`pruebas/servidor_correo.py`: IMAP4rev1 con IDLE, UIDPLUS, MOVE,
SPECIAL-USE; SMTP con STARTTLS y AUTH; POP3 con STLS; la autoconfiguración por
HTTPS; su raíz de prueba en `\RAICES` del disco; puertos para lo que no se debe
dejar: sin STARTTLS, de otro nombre, de una raíz que no conoce nadie), con
los buzones de `haz_buzones.py` (49 casos en la entrada: juegos de caracteres,
RFC 2047/2231, HTML con scripts, imágenes de fuera y píxel de rastreo, cid:,
enlace engañoso, suplantación, adjuntos con EICAR, PDF, PNG, ZIP, reenviados,
hilos, fechas raras, malformados, uno de 2 MB; y un buzón de 10.000 —o 50.000—
hecho al vuelo). **184 bien, 0 mal** (22/11; con el Atom, que se pasa sin `SIN_ATOM=1`, uno más), con 1.500 vueltas del fuzz de MIME/HTML/vCard y 1.000 del de IMAP (el agente dio además 5.200 de MIME sin un fallo).

**Lo que falta**: OAuth2 (Gmail y Microsoft lo piden cada vez más); arrastrar
adjuntos desde Mi equipo (cuando la principal tenga `EV_SOLTADO`); S/MIME y
OpenPGP; los juegos de caracteres de varios octetos (gb2312, big5, shift_jis,
iso-2022-jp, utf-16: se leen como UTF-8 o 1252); una imagen dentro de un
enlace no lleva el enlace; carpetas nuevas, renombrar y borrar carpetas del
servidor; las reglas (filtros); el HTML con su CSS de verdad (para eso, «Abrir
en el Navegador» sin scripts); nombres largos al guardar adjuntos (el núcleo,
8+3); las cuentas de Exchange (EWS) y JMAP.
## 14 vicies. La Agenda (AGENDA.BIN, rama agenda)

*22/11/2026. Carlos: «Mirando el reloj he visto que no tenemos calendario
para apuntar cosas». Paquete **`agenda`** 1.0 (tipo Oficina). Lo cambiado
fuera de sus archivos lleva la marca «(AGENDA)».*

| | |
|---|---|
| ![El mes, con la cita semanal importada y la leyenda de las categorías](pentium/agenda/ag3.png) | ![La ficha de una cita: aviso y «Cada semana» con sus días](pentium/agenda/ag4.png) |
| ![El aviso, con la Agenda cerrada o abierta: Posponer y Hecho](pentium/agenda/ag6.png) | ![La semana](pentium/agenda/ag7.png) |
| ![Los próximos 60 días, con los festivos](pentium/agenda/ag8.png) | ![Las tareas](pentium/agenda/ag9.png) |
| ![El día, abierto desde el Reloj con dos clics](pentium/agenda/ag12.png) | ![El reloj de la bandeja: la próxima cita](pentium/agenda/ag13.png) |
| ![Al arrancar: lo que se pasó con el equipo apagado](pentium/agenda/ag14.png) | ![La Agenda, recién abierta: el mes, hoy y la leyenda](pentium/agenda/ag1.png) |

### Cómo se maneja

- **Dónde**: Inicio › Oficina › Agenda; **un clic en el reloj de la
  bandeja** (y, con el ratón quieto encima, la próxima cita); **dos clics en
  un día del calendario del Reloj** (la abre en ese día); dos clics en un
  `.ICS` o un `.VCF` en Mi equipo (pregunta si se importa).
- **Las vistas** (pestañas, o las teclas 1 a 5): **Día** (lo del día en una
  rejilla: la hora, el título, el lugar, la categoría y el aviso), **Semana**
  (siete columnas, de lunes a domingo), **Mes**, **Próximos** (60 días, con
  los festivos en su sitio) y **Tareas** (por hacer y, si se quiere, las
  hechas). A la izquierda, el **mini calendario** (un clic salta a ese día;
  dos, a su vista del día; un puntito: hay algo apuntado) y la **leyenda de
  las categorías**. «<», «Hoy», «>» e «Ir a...» (Ctrl+G, «dd/mm/aaaa»).
- **Nada solo por el color** (Carlos es daltónico): hoy, con un **recuadro
  negro grueso, en negrita y la palabra HOY**; el día elegido, con un borde
  azul; los festivos, con **«*» y su nombre**; cada categoría, con su
  **símbolo** (Personal ●, Trabajo ■, Asociación ▲, Médico ✚, Familia ◆,
  Cumpleaños ✱, Viaje ➜, Otros ○) además del color, y su nombre en la
  leyenda; las tareas, con «[x]» o «[ ]». Los nombres de las categorías se
  cambian en Opciones.
- **Una cita** (Ctrl+N, «Nueva», dos clics en un día; dos clics en una cita
  la cambian): título, lugar, el día, **todo el día o la hora y lo que
  dura**, el **aviso** (a la hora, 5, 10, 15 o 30 minutos, 1 o 2 horas, 1 o 2
  días o 1 semana antes), la categoría, **la repetición** (cada día, cada N
  semanas con sus días, cada mes el mismo día o «el segundo martes» —el
  último, si cae en la última semana—, cada año; **hasta un día o N
  veces**) y las notas. De una que se repite: «Quitar solo este día» (una
  excepción, EXDATE) o borrar todas. Lo que viene de un `.ICS` con una regla
  que la ficha no sabe hacer (BYSETPOS, varios meses...) se ve «Como viene
  del .ICS» y se guarda tal cual.
- **Las tareas**: con fecha límite (o sin ella), «hecha» con la casilla (o
  Espacio en la vista de Tareas) y su aviso. **Los cumpleaños**: cada año,
  con los años que cumple («Cumpleaños de Pepa (75)») si se sabe el año (de
  antes de 1970 también); se importan de una libreta de direcciones en
  vCard (`BDAY`: 19500315, 1950-03-15, --0315), la del Correo cuando lo haya.
- **Importar y exportar** (Archivo): `.ICS` de Google Calendar, Outlook o el
  móvil, y `.VCF`. Lo que lleva el mismo UID que una que ya está, la cambia:
  importar dos veces no duplica. Exportar, todo o una categoría.
- **En la Consola**: `AGENDA /PROXIMOS`, `/LISTA dd/mm/aaaa [dd/mm/aaaa]`,
  `/TAREAS`, `/NUEVA`, `/TAREA`, `/HECHA`, `/BORRA`, `/IMPORTA`, `/EXPORTA`,
  `/FESTIVOS aaaa [comunidad]`, `/AVISOS`, `/UTC`, `/CASOS` (la cabecera de
  `uagenda.cas`); con `/CARPETA=` y `/AHORA=` delante, para las pruebas.

### Los avisos, aunque la Agenda esté cerrada

`AGENDA /VIGILAR`, **el vigilante** (`agvigia.cas`), lo lanza el escritorio
al arrancar (`escritorio.cas`, «(AGENDA)»: tres líneas, como `ESCUDO
/VIGILAR`; si no está `AGENDA.BIN`, nada). **Casi sin procesador**: calcula
cuándo salta el aviso siguiente y duerme hasta entonces (la llamada de
dormir: el procesador, para los demás), como mucho 30 segundos de cada vez;
al despertar mira el reloj y `AGENDA.GEN` (un número que la Agenda sube cada
vez que guarda: si ha cambiado, vuelve a leer). En el HP Mini, una vuelta
cada 30 s que lee 8 octetos.

Cuando salta: **el sonido de aviso del sistema** (`sonar(SISTEMA_AVISO)`,
SONIDO.BIN; cada 10 s durante el primer minuto; sin tarjeta, nada) y una
ventanita **«AVISO - Agenda»** con la franja amarilla y la palabra AVISO, la
cita (con su símbolo), el día y las horas, el lugar y cuánto falta; y
**Posponer 5 min, 10 min, 1 hora, Hecho y Abrir la Agenda** (Intro, Esc y
Tab también). Si saltan varios, uno detrás de otro («y 2 más»). Lo pospuesto
se guarda (`VISTO.TXT`): no se pierde al apagar.

**Al arrancar**: lo que tenía que avisar **mientras el equipo estaba
apagado** (desde lo último que vio, `VISTO.TXT`; hasta 31 días), en una
lista («AVISOS: mientras el equipo estaba apagado»). Si el reloj se
adelanta, salta lo de en medio; si se atrasa, sigue desde la hora nueva.

Y deja en **`PROXIMA.TXT`** la cita siguiente: el escritorio la enseña en el
recuadro de ayuda del reloj de la bandeja («Próxima cita: hoy Mar 24/11
09:40 Reunión de la junta (Casal d'Avis)» y «Un clic en el reloj: la
Agenda»), y un clic en el reloj abre la Agenda (`escritorio.cas`,
`ayuda_agenda` y el clic, «(AGENDA)»).

### Las horas y el cambio de hora

Las horas de las citas son **las de aquí, las de la pared (Europe/Madrid)**:
una cita de los lunes a las 10:00 sigue a las 10:00 después del cambio de
hora, como en Google. Para los avisos y para escribir en UTC se pasa al
instante de verdad (minutos desde 1970, en UTC) con las reglas de la UE (el
último domingo de marzo y el de octubre, a la 1:00 UTC). Las horas raras,
como dice RFC 5545: **las 2:30 del día del cambio de marzo no existen** (se
toman con la hora de antes: son las 3:30 de verano; un aviso de una hora
antes de las 3:00 de ese día salta a la 1:00); **las 2:30 del de octubre
pasan dos veces** (se toma la primera, la de verano). Lo que dura una cita
es lo que dura de verdad (la de las 2:00 a las 3:00 del día de octubre dura
dos horas en el reloj... y una de verdad: se guarda la de verdad).

Al importar, cada hora se pasa a la de Madrid: con su `TZID` (las
`VTIMEZONE` que trae el archivo, con sus reglas: también Nueva York o
Sídney; y, si no la trae, las de siempre por su nombre: las de Europa
—Madrid, Londres y Lisboa, Atenas...—, los nombres de Windows de Outlook
—«Romance Standard Time»—, UTC), en UTC («Z») o flotante (la de aquí).

### Los festivos: una sola tabla para el Reloj y la Agenda

`festivos.cas` (marcado «(AGENDA)»): el calendario (las fechas, la Pascua,
la fecha larga; antes dentro del Reloj) y **la tabla de los festivos**, que
usan los dos (el Reloj ya no lleva la suya: la de los nacionales se ha
movido aquí). En Opciones › Festivos se elige **la comunidad autónoma** (de
serie, **Cataluña**) y **el municipio** de las fiestas locales (de serie,
**Albinyana**); se guarda en `AGENDA.INI` y el Reloj lo lee igual.

- **Nacionales**: los diez de todos los años (con el Viernes Santo, contado
  desde la Pascua).
- **De cada comunidad**: para **2026 y 2027, las listas oficiales** (la
  Resolución de la Dirección General de Trabajo, BOE-A-2025-21667 y
  BOE-A-2026-21254; y, para Cataluña, las Ordres EMT/66/2025 y EMT/52/2026
  del DOGC), con los traslados de cada año (el 2/11 y el 7/12 de 2026 en
  muchas; Cataluña sin el 26/12 de 2027, que es domingo); para los demás
  años, **las reglas de siempre** (el Jueves Santo en todas menos Cataluña y
  la Comunitat Valenciana, el Lunes de Pascua donde toca, el día de cada
  una). Las fiestas insulares de Canarias no van (una por isla).
- **Locales de Albinyana**: el **16 de julio** (Mare de Déu del Carme) y el
  **24 de agosto** (Sant Bartomeu), que el Ajuntament mueve al viernes de
  antes o al lunes siguiente si caen en fin de semana: los de 2023 a 2026
  van tal cual salieron (Ordre EMT/208/2025 del DOGC para 2026; los datos
  abiertos de la Generalitat, «Calendari de festes locals a Catalunya», para
  los de antes); **los de 2027 aún no están publicados** (salen en el DOGC
  en diciembre de 2026): hasta entonces, el 16/7 y el 24/8.
- **Los suyos**: `FESTIVOS.TXT` en la carpeta de la Agenda, un renglón por
  festivo: `16/07|Mare de Déu del Carme` (cada año), `25/08/2025|Sant
  Bartomeu` (un año), `P+50|Lunes de Pentecostés` (desde la Pascua) o
  `-24/08/2025|` (quitar uno). Así se añaden los de otro pueblo; para que
  salga en la lista de Opciones, una línea `L:MUNICIPIO|...` en `festivos.cas`
  y su nombre en `MUNICIPIOS`.

### El .ICS (RFC 5545)

`agics.cas`. **Lee**: VEVENT y VTODO (SUMMARY, LOCATION, DESCRIPTION,
CATEGORIES, UID, DTSTART, DTEND, DURATION, DUE, STATUS), **RRULE** (FREQ
diaria, semanal, mensual y anual; INTERVAL, COUNT, UNTIL, BYDAY con sus
ordinales, BYMONTHDAY, BYMONTH, BYYEARDAY, BYSETPOS, WKST), **EXDATE**,
**RECURRENCE-ID** (la vez cambiada queda como cita suelta y su día, como
excepción de la otra, aunque venga antes), **VALARM** (TRIGGER antes del
principio, del final o a una hora) y **VTIMEZONE**; los renglones doblados,
los `\,` `\;` `\n` y el UTF-8 (a la página 437 de la casa; lo que no está,
«?»). Lo que no sabe (BYHOUR, HOURLY...), lo dice («repeticiones raras») y
la cita se queda con lo demás. **Escribe**: VCALENDAR 2.0 con la VTIMEZONE de
Europe/Madrid, DTSTART;TZID=Europe/Madrid (las de todo el día, VALUE=DATE),
su RRULE, sus EXDATE, su VALARM y las categorías; las tareas, VTODO; los
cumpleaños de antes de 1970, con su año; renglones de 75 octetos como mucho,
sin partir una letra, en UTF-8 y con CR LF. **La Agenda guarda así lo suyo**
(`AGENDA.ICS`): lo que guarda es lo que exporta, y se prueba cada vez.

**La carpeta** (una sola función, `Festivos.carpeta_agenda`): con usuarios
(la rama `usuarios`, la 0.8.7), `\USUARIOS\<CARPETA>\AGENDA` (la llamada 200,
4); si no (un núcleo sin usuarios, o un sistema sin instalar),
`\DOCUMENT\AGENDA` de la unidad del sistema. Dentro: `AGENDA.ICS`,
`AGENDA.GEN`, `AGENDA.INI`, `FESTIVOS.TXT`, `VISTO.TXT` y `PROXIMA.TXT`. Se
guarda por `AGENDA.NUE` (si se va la luz a medias, queda una entera). El
escritorio lee `PROXIMA.TXT` con la misma regla (`ayuda_agenda`): desde la
0.8.8, con usuarios, la de quien ha entrado (`Cuentas.carpeta_de(sesión)`); y
el vigilante (`AGENDA /VIGILAR`) lo lanza al entrar cada uno
(`lanza_vigilante_agenda` en `lo_del_usuario`, como `CORREO /BANDEJA`): es
suyo y se acaba al cerrar su sesión. Sin usuarios, al arrancar.

### Cómo está hecho

```
castel/nucleo32/
  festivos.cas   (AGENDA) el calendario y la tabla de los festivos: Reloj y Agenda
  agnucleo.cas   las citas, las reglas RRULE (leer, escribir, dar las veces), las zonas, los avisos
  agics.cas      leer y escribir .ICS; los cumpleaños de las vCard
  agcomun.cas    leer y guardar la agenda, AGENDA.GEN y AGENDA.INI; los símbolos; los textos
  agventa.cas    la ventana (las cinco vistas, la ficha y los cuadros)
  agvigia.cas    el vigilante de los avisos
  uagenda.cas    AGENDA.BIN: la línea de órdenes y a cuál de las tres
  agenda/        paquete.sh, icono.py (el icono, dibujado), LEEME.txt y pruebas/
                 (repite.py, casos.txt, fuzz.py, google.ics, libreta.vcf, exportado.ics)
```

**En Castel** (como el Reloj): lo de la Agenda es sobre todo ventana, que
son los controles de `controles.cas`, y las reglas y el .ICS son cuentas de
números y textos, que en Castel se escriben igual y van tal cual a Hispa-64
con Castel de 64 bits. Las veces de una regla se dan **de una en una** (una
`Vuelta`: el período —el día, la semana desde WKST, el mes o el año—, sus
días candidatos ordenados, BYSETPOS, y luego UNTIL y COUNT), como hace
python-dateutil; la de DTSTART va siempre (RFC 5545). Sin COUNT, salta
derecho al período de lo que se mira (el mes de 2040 no cuenta desde 2026);
todo con tope (el año 2200, 3000 períodos seguidos sin ninguna). Del
«Tareas» de la oficina de Hispa-386 (`programas/tareas.asm`) no se ha tomado
nada: es el Administrador de tareas (los programas en marcha), no una lista
de pendientes.

**El núcleo y los demás** (lo mínimo, marcado «(AGENDA)»): `escritorio.cas`
(lanzar el vigilante, el recuadro del reloj y su clic), `ureloj.cas` (los
festivos de `festivos.cas` —sus funciones de fechas se han ido allí— y los
dos clics), `exoper.cas` (los .ICS y .VCF, con la Agenda si está
instalada), `tools/hpq.py` (el paquete `agenda` y `accesori` 1.1) y
`pruebas.sh` (la parte 43).

### Los paquetes

- **`agenda` 1.0** (OPCIONALES de `tools/hpq.py`, tipo oficina, `base >=
  0.8.4`): `\HISPA\AGENDA.BIN`, `\HISPA\AGENDA\LEEME.TXT` y
  `\HISPA\MENU\AGENDA.MNU` y `.ICP` (con `tipo=Oficina`). Lo hace
  `castel/nucleo32/agenda/paquete.sh SALIDA` (AGENDA.HPQ y CATALOGO.LIN).
  **Los avisos con la Agenda cerrada piden el núcleo con «(AGENDA)»** (el que
  lanza el vigilante: la 0.8.7); con uno de antes, la Agenda va, pero el
  vigilante no arranca solo.
- **`accesori` 1.1**: el Reloj con `festivos.cas` y los dos clics.

### Probarlo

`SOLO=agenda ./pruebas.sh`, la parte 43 (`pruebas_agenda.sh`): con corre32,
**las repeticiones frente a python-dateutil** (`agenda/pruebas/repite.py`:
1.500 reglas al azar y las de siempre, cada una desde su principio y, sin
COUNT, también desde años más adelante: más de 2.000 casos; sin dateutil,
`casos.txt`), **el cambio de hora** (las dos noches de 2026 y sus avisos),
**un .ICS de Google** (`google.ics`: la cita semanal con COUNT, EXDATE y una
vez cambiada; UTC; Nueva York; tres días; la hora que no existe; un
cumpleaños de 1952; una tarea; VALARM; UTF-8) importado, exportado e
importado y exportado otra vez, **igual** (y lo exportado, mirado como dice
RFC 5545), **los cumpleaños de una vCard**, **los festivos** (Cataluña 2026 y
2027 como el DOGC, Albinyana, Madrid) y **el fuzz del lector .ICS**
(`fuzz.py`: 3.000 vueltas, 15.000 ejecuciones, sin un fallo, el 22/11; en
la parte, 400). En QEMU: el vigilante arranca con el escritorio, el icono
abre la Agenda, Archivo › Importar, **una cita nueva con su aviso y «Cada
semana»**, **el aviso a su hora con el reloj del PC puesto justo antes**
(RELOJ=), Posponer 5 min, la semana, los próximos, las tareas, el Reloj con
dos clics en un día, **el reloj de la bandeja con la próxima cita** y lo que
queda en el disco (fsck.fat). Las capturas, con `CAPTURAS_DOCS=1`, a
`docs/pentium/agenda/`.

### Lo que falta

**Sincronizar con CalDAV** (Google Calendar, Nextcloud, el móvil: leer y
escribir el calendario de un servidor, con HTTPS; apuntado en METAS),
varios calendarios a la vez (de colores, que se encienden y se apagan), las
horas dentro de las reglas (BYHOUR, BYMINUTE, HOURLY: hoy, una vez al día
como mucho), arrastrar una cita a otro día, imprimir el mes, la semana con
las horas en filas (hoy, una lista por día), y la libreta de direcciones del
Correo (hoy, los cumpleaños se importan de un .VCF).

## 14 unvicies. Cuentas 2, la hoja de cálculo de 32 bits (CUENTAS.BIN, rama cuentas32)

*22/11/2026. Carlos (16/11): Cuentas, «acercarlo lo más posible a Excel
5.0»; y (22/11) la oficina de 32 bits con cara nueva. Lo cambiado fuera de
`castel/nucleo32/oficina/cuentas/` lleva la marca «(CUENTAS32)».*

| | |
|---|---|
| ![Cuentas 2 en QEMU: números, fórmulas, € y un gráfico](pentium/cuentas/cu1.png) | ![Exportado a PDF](pentium/cuentas/cu2.png) |
| ![El cuadro Formato de celdas (Alt+F)](pentium/cuentas/cu3.png) | ![Vuelto a abrir: PRUEBA.HOJ](pentium/cuentas/cu4.png) |
| ![Y el .XLSX (PRUEBA.XLS por el 8+3)](pentium/cuentas/cu5.png) | ![En el anfitrión: combinar y centrar, €, gráfico con tramas, formato condicional](pentium/cuentas/h1.png) |
| ![Formato de celdas, pestaña Número](pentium/cuentas/h2.png) | ![La vista preliminar](pentium/cuentas/h3.png) |
| ![El autofiltro: solo «Peras» (el botón lleva un embudo)](pentium/cuentas/h4.png) | ![Ordenado por Datos > Ordenar: la fila de títulos queda arriba](pentium/cuentas/h5.png) |
| ![Ordenado, con la primera fila inmovilizada y a 120%](pentium/cuentas/h6.png) | |

**Qué es.** Cuentas 2 es la hoja de cálculo nativa de Hispa-Pentium: un
programa del anillo 3 de 32 bits (`\HISPA\CUENTAS.BIN`, unos 820 KB con las
seis DejaVu dentro), sin HVPRUN, en **C portable** sobre la biblioteca común
de la oficina (`oficina/comun`): el mismo código se compila para Hispa-64
cambiando solo `comun/so_*.c`. El Cuentas de Hispa-386 (`CUENTAS.HVP`)
sigue para Hispa-386 y para quien no tenga el paquete; con el paquete
`cuentas` instalado, el menú Inicio (Oficina) y Mi equipo (los `.HOJ`,
`.XLSX`, `.XLS`, `.ODS` y `.CSV`) usan Cuentas 2.

**La cara, la de Excel 5 en español**: la barra de menús (Archivo, Edición,
Ver, Insertar, Formato, Herramientas, Datos, Ventana, ?; lo que aún no hay,
en gris; Deshacer y Rehacer dicen qué deshacen), la barra **Estándar**
(nuevo, abrir, guardar, imprimir, vista preliminar, cortar, copiar, pegar,
copiar formato, deshacer, rehacer, **Σ autosuma**, **fx** asistente para
funciones, ordenar A→Z y Z→A, **asistente para gráficos**, autofiltro, PDF,
zoom, ayuda) y la de **Formato** (fuente, tamaño, N K S, alineación,
combinar y centrar, **moneda €**, **porcentaje**, millares, más y menos
decimales, bordes, relleno, color de la letra, comentario, inmovilizar), con
**iconos propios** nuevos en `comun/iconos.c` (Σ, fx, ordenar, gráfico, €,
%, 000, decimales, combinar, relleno, filtro, comentario, inmovilizar); la
**barra de fórmulas** con el **cuadro de nombres** (la celda, «3F x 2C»
mientras se elige, los nombres definidos con su flecha; escribir una
referencia o un nombre lleva a ella) y ✗ ✓ fx; los rótulos de columnas
(A... IV) y de filas (1... 65536); las **pestañas** de las hojas con sus
flechas y la de «+»; la barra de estado (Listo, Introducir, Modificar,
Señalar, Copiar formato; **Suma, Promedio y Recuento** de lo elegido; la
referencia circular, si la hay; el zoom). Nada depende solo del color: lo
elegido lleva un marco grueso y sus rótulos van hundidos y en negrita; la
pestaña activa, blanca, sin raya y en negrita; lo cortado, un marco de
trazos; lo señalado al escribir una fórmula, trazos y un borde doble; el
autofiltro activo, un embudo en su botón; el comentario, un triángulo; el
formato condicional, un **símbolo** (▲ ▼ ✓ ✗ ! ★ ● =) delante del número;
las series de los gráficos, **tramas y marcadores** distintos; los rellenos,
**tramas** además del color.

**Las teclas**: las de Excel en español: flechas, Tab y Mayús+Tab, Intro y
Mayús+Intro (tras escribir con Tab, Intro vuelve a la columna del primer
Tab), Inicio, Ctrl+Inicio, Ctrl+Fin, **Ctrl+flechas** (al borde de los
datos), Re Pág y Av Pág, Ctrl+Re Pág y Ctrl+Av Pág (las hojas), Mayús para
elegir, Ctrl+E todo, F2 corregir, **F4** ($A$1 → A$1 → $A1 → A1), F5 ir a,
F9 calcular, F11 gráfico, Mayús+F11 hoja nueva, F12 guardar como, Supr,
Ctrl+Intro (lo escrito, en todo lo elegido), Ctrl+1 formato de celdas,
Ctrl+; la fecha de hoy, Ctrl+U/A/G/P/B/L, Ctrl+N/K/S, Ctrl+Q/T/D
(alineación), Ctrl+X/C/V, Ctrl+Z/Y, Alt+letra los menús. **El ratón**:
elegir arrastrando (y con Mayús), los rótulos eligen filas y columnas
enteras, su borde se arrastra (ancho y alto; doble clic: autoajustar), el
**cuadradito de rellenar** se arrastra (series: números con la recta que
mejor pasa, fechas, meses y días en español o en inglés, «Producto 7»...;
y las fórmulas, corridas), el borde de lo elegido se arrastra para
**moverlo** (las fórmulas que lo piden se van con él), los gráficos se
eligen, se arrastran y se agrandan por su esquina (doble clic: el
asistente), el botón derecho da el menú de las celdas, de las columnas, de
las filas, de las pestañas o del gráfico, la rueda baja y sube (con Mayús,
a los lados; **con Ctrl, el zoom**). Escribiendo una fórmula, las flechas y
el ratón **señalan** las celdas (con Mayús, el rango; también de otra hoja).

**La hoja** (`cuentas/libro.h`): **65.536 filas por 256 columnas**, como
Excel 5, guardadas **dispersas**: solo las celdas que tienen algo, en un
montón con una tabla de dispersión por la clave fila·256+columna y un
**índice por columnas** (las celdas de cada columna, por filas: un rango se
recorre seguido, sin buscar), que se rehace solo cuando cambia qué celdas
hay. Varias hojas por libro (meter, quitar, cambiar el nombre, mover y
copiar; las fórmulas llevan el id de la hoja, no su posición); ancho de
columnas y alto de filas, ocultar; estilos de columnas y filas enteras (dar
formato a la columna A no crea 65.536 celdas); inmovilizar paneles;
combinar celdas; **formatos de número** con los códigos de siempre (General,
número, moneda €, porcentaje, fechas y horas en español —«d "de" mmmm "de"
aaaa», «dddd», «[h]:mm»—, científica, texto, personalizados con secciones,
colores y condiciones), guardados en inglés como en los .XLSX y enseñados con
la coma y el punto de quien usa Cuentas (`cuentas/numeros.c`); la letra (las
TrueType de `comun/letras`), alineación horizontal y vertical, ajustar el
texto, sangría, bordes (fino, medio, grueso, doble, puntos, guiones),
**relleno con trama** (11 tramas) y color; **formato condicional sencillo**
(mayor, menor, entre, igual, distinto, contiene) con negrita, color, relleno
y su símbolo; **comentarios** (con autor; se ven al pasar el ratón).
Lo tecleado se lee en español: 1.234,5; 12%; 3,50 €; (100); 22/11/2026;
22-nov-26; 14:30; 1,5E3; VERDADERO; 'texto; y si trae formato (%, €, fecha,
hora, millares) y la celda no tiene ninguno, se le pone.

**Las fórmulas** (`cuentas/formula.c`, `calculo.c`, `funciones.c`): se leen a
piezas en notación polaca inversa y se escriben de vuelta en español
(=SUMA(A1:A3;2,5)) o en inglés (=SUM(A1:A3,2.5)): Herramientas > Opciones;
**las dos se entienden siempre al escribir** (también `_xlfn.`). Prioridades
de siempre (-2^2 es 4), %, &, comparaciones; referencias relativas,
absolutas y mixtas (y F4), rangos, columnas y filas enteras, **de otras
hojas** ('Mi hoja'!A1:B5), el operador «:» entre referencias
(=SUMA(A1:INDICE(A:A;5))), **nombres definidos** (Insertar > Nombre; en el
cuadro de nombres). Al copiar se corren las referencias sin «$»; al meter o
quitar filas y columnas, o mover con el ratón o cortar y pegar, se arreglan
en todo el libro (las que desaparecen, #¡REF!). **Unas 160 funciones** con su
nombre en español y en inglés: SUMA, PROMEDIO, CONTAR, CONTARA,
CONTAR.BLANCO, MAX, MIN, PRODUCTO, MEDIANA, MODA, VAR, VARP, DESVEST,
DESVESTP, K.ESIMO.MAYOR, K.ESIMO.MENOR, JERARQUIA, SUMA.CUADRADOS,
SUMAPRODUCTO, SUMAR.SI, CONTAR.SI, PROMEDIO.SI, SUMAR.SI.CONJUNTO,
CONTAR.SI.CONJUNTO, SUBTOTALES; REDONDEAR, REDONDEAR.MAS, REDONDEAR.MENOS,
TRUNCAR, ENTERO, ABS, RAIZ, POTENCIA, RESIDUO, COCIENTE, SIGNO, PI,
ALEATORIO, ALEATORIO.ENTRE, EXP, LN, LOG, LOG10, las trigonométricas, FACT,
COMBINAT, MULTIPLO.SUPERIOR/INFERIOR, REDOND.MULT, M.C.D, M.C.M,
NUMERO.ROMANO; SI, Y, O, NO, VERDADERO, FALSO, SI.ERROR y las ES...;
BUSCARV, BUSCARH, BUSCAR, COINCIDIR, INDICE, ELEGIR, FILA, COLUMNA, FILAS,
COLUMNAS, INDIRECTO, DESREF, DIRECCION; CONCATENAR, IZQUIERDA, DERECHA,
EXTRAE, LARGO, MAYUSC, MINUSC, NOMPROPIO, ESPACIOS, ENCONTRAR, HALLAR (con
comodines), SUSTITUIR, REEMPLAZAR, REPETIR, TEXTO (con el código en
español: «#.##0,00», «dd/mm/aaaa»), VALOR, CARACTER, CODIGO, IGUAL, DECIMAL,
MONEDA, T, LIMPIAR; HOY, AHORA, FECHA, NSHORA, AÑO, MES, DIA, HORA,
MINUTO, SEGUNDO, DIASEM, DIAS360, FECHANUMERO, HORANUMERO, FIN.MES,
FECHA.MES, DIAS.LAB, DIA.LAB, NUM.DE.SEMANA, SIFECHA, DIAS; PAGO, VA, VF,
TASA, NPER, VNA, TIR, PAGOINT, PAGOPRIN, SLN, SYD, DDB (todas las del Cuentas
de Hispa-386 están). Errores #¡DIV/0!, #¡REF!, #¿NOMBRE?, #N/A, #¡VALOR!,
#¡NUM!, #¡NULO! y **#¡CIRC!** para las referencias circulares (y la barra de
estado dice cuál). Las fechas, los días desde el 30/12/1899 (como Excel y
LibreOffice: el 1/3/1900 es el 61).

**El recálculo por dependencias** (`calculo.c`): cada fórmula apunta de qué
depende (las celdas sueltas en una tabla de dispersión; los rangos, en una
lista por columna de la hoja, o en la de los anchos); al cambiar una celda
se marca lo que depende de ella (y lo que depende de eso), se cuenta cuántas
pendientes pide cada una y se calculan **solo esas, en el orden de sus
dependencias** (de Kahn); lo que queda está en un círculo y se calcula a
demanda, viendo el círculo (#¡CIRC!). Las volátiles (HOY, AHORA,
ALEATORIO, INDIRECTO, DESREF) se calculan cada vez. Al meter o quitar filas,
ordenar o abrir, se rehace todo. Coma flotante de 64 bits (como Excel; 0,1
+ 0,2 = 0,3 al compararlo y al verlo: 15 cifras).

**Gráficos** (`cuentas/grafico.c`): columnas (y apiladas), barras (y
apiladas), líneas, sectores y dispersión (X Y), **dentro de la hoja**
(anclados a una celda; se mueven y se agrandan con el ratón), con título,
rótulos de los ejes, escala «bonita» con números en español, rayas guía y
leyenda (a la derecha o abajo) con la muestra de cada serie: **su trama, su
marcador y su raya**, distintos en cada una. El asistente (F11) enseña el
gráfico mientras se cambia.

**Datos**: **ordenar** por hasta tres columnas (con la fila de títulos; las
fórmulas se corren con su fila; lo vacío, al final), **autofiltro** (el
botón de cada título: todas, las 10 más altas o más bajas, vacías, no
vacías o un valor; las filas que no casan se ocultan y SUBTOTALES no las
cuenta), **rellenar series** (el cuadradito, y Edición > Rellenar series:
lineal, geométrica, días, laborables, meses, años, con límite), **buscar y
reemplazar** (mayúsculas, celda entera, en fórmulas o en valores, por
filas o columnas), **pegado especial** (todo, fórmulas, valores, formatos,
comentarios; transponer) y el portapapeles del sistema (lo copiado va como
texto con tabuladores; lo de otros programas se pega por celdas), y
**deshacer y rehacer sin límite** (`cuentas/deshacer.c`: cada paso guarda
regiones de celdas y lo de la hoja; deshacer lo cambia por lo guardado y lo
guarda, y rehacer es lo mismo al revés; también las hojas y los nombres).

**Formatos** (`cuentas/archivo.c` y `f_*.c`; se conocen por lo de dentro):

| | Leer | Escribir |
|---|---|---|
| `.HOJ` | los de Cuentas de Hispa-386 (texto 437: celdas como se teclearon, formatos, anchos, altos, paneles, el gráfico, varias hojas, también las «plegadas») y los de Cuentas 2 | delante, lo que entiende Cuentas de 386 (que salta lo que no conoce: sus 64 columnas y 1000 filas, los bits de formato que tiene); detrás, en líneas «2x» en UTF-8, **todo** lo de Cuentas 2: no se pierde nada, y guardar dos veces da el mismo archivo |
| `.XLSX` | hojas, valores, textos compartidos, fórmulas (también las compartidas), estilos (letras, rellenos con sus tramas, bordes, alineación, formatos de número), anchos, altos, ocultas, combinadas, paneles, nombres, área de impresión, autofiltro, comentarios, condicionales, página, fechas de 1904 | lo mismo (con los comentarios en VML para Excel); los gráficos aún no |
| `.ODS` | hojas, valores (número, porcentaje, moneda, fecha, hora, lógico, texto en varias líneas), fórmulas `of:=`, estilos de celda y de número, anchos, altos, ocultas, unidas, anotaciones, nombres, área, autofiltro, paneles (las repeticiones enormes de filas vacías no se recorren) | lo mismo; las tramas quedan en su color, sin condicionales ni gráficos |
| `.CSV` | separador `;`, `,` o tabulador (el que más salga), UTF-8 (con o sin marca), Windows-1252 o 437 (la de Hispa), comillas y saltos de línea dentro | lo que se ve o las fórmulas, con el separador y la codificación que se elijan (cuadro al guardar) |
| `.PDF` | (no: Hispa-PDF) | **exportar**: papel (A4, carta, A3, A5, legal), apaisado, márgenes, escala o en N páginas, centrar, cuadrícula, encabezado y pie (&P, &N, &A, &F, &D), el **área de impresión** y los **saltos de página** puestos a mano, primero hacia abajo y luego a la derecha; las celdas y los gráficos pintados con lo mismo que la pantalla (`cuentas/pintor.c`, `celdas.c`), las TrueType incrustadas |

La **vista preliminar** (Archivo) enseña las páginas del PDF en la ventana.
Los `.XLS` binarios de Excel 97-2003 no se abren (se dice por qué). El núcleo
aún crea solo nombres 8+3: «Guardar como ventas.xlsx» queda `VENTAS.XLS`
(se vuelve a abrir como XLSX, por lo de dentro). **Imprimir**: aún no hay
impresoras; Archivo > Imprimir lo explica y lleva al PDF.

**Lo añadido a la biblioteca común** (marcado «(CUENTAS32)»): 15 iconos en
`iconos.c` (y su `enum` en `ui.h`, detrás de los de Pluma); en `pdfsal`,
polígonos y recortes (`pdf_poligono`, `pdf_guarda`, `pdf_recorta_rect`,
`pdf_recorta_poligono`, `pdf_restaura`); `memchr` y `strrchr` en
`so_pentium.c` e `inc/string.h`. Pluma 2 sigue igual (su `pdf.sh`, bien).

### Cómo está hecho Cuentas 2 (`castel/nucleo32/oficina/cuentas`)

```
libro.h, libro.c     el libro, las hojas dispersas (tabla de dispersión e índice por
                     columnas), los estilos sin repetir, los nombres, combinadas, comentarios...
numeros.c            leer lo tecleado, los códigos de formato, las fechas, los números de C exactos
formula.c            leer y escribir las fórmulas (español, inglés, .XLSX, .ODS), copiarlas, ajustarlas
calculo.c            las dependencias, el recálculo de lo que cambia y el evaluador
funciones.c          las ~160 funciones (con sus dos nombres: una lista X)
deshacer.c, operar.c deshacer sin límite y todo lo que se hace (filas, pegar, rellenar, ordenar...)
archivo.c, f_hoj.c, f_csv.c, f_xlsx.c, f_ods.c, f_pdf.c   los formatos
pintor.c, celdas.c, grafico.c   pintar en la pantalla y en el PDF lo mismo
vista.c, ventana.c, dialogos.c  la hoja en la ventana, la ventana y los cuadros
prueba.c             los guiones de prueba (CUENTAS --guion)      principal.c   las órdenes
hacer.sh, anfitrion.sh, paquete.sh, fuentes.lst, LEEME.txt, cuentas32.png, pruebas/
```

**Medidas.** En QEMU con la CPU de un Atom (`-cpu n270 -icount shift=1`) y
una hoja de **10.000 fórmulas** que dependen unas de otras (`CUENTAS --mide
10000`: B = A·2 + la B de antes, C = SUMA($A$1:A) acumulada, D = un SI):
la hoja se hace en 380 ms; **recalcularla entera, 960 ms**; cambiar A1, de la que
dependen todas, 930 ms (y escribir en A1, recalcular y pintar, un segundo);
cambiar la última fila, 3 fórmulas en menos de 1 ms (solo lo que depende);
**desplazarse con Av Pág, 64 ms** (pintar la ventana, 60 ms) y con las
flechas, lo mismo; unos 5 MB de memoria. En el anfitrión: recalcular las 10.000, 33 ms (eran 131 antes
del índice por columnas). La suma acumulada es cuadrática (como en Excel): la
mayor parte del tiempo es suya.

**El paquete** `cuentas` 2.0 (OPCIONALES de `tools/hpq.py`, tipo oficina,
`base >= 0.8.3`): `\HISPA\CUENTAS.BIN`, `\HISPA\CUENTAS\LEEME.TXT` y
`\HISPA\MENU\CUENTAS.MNU` y `.ICP`; `castel/nucleo32/oficina/cuentas/paquete.sh
SALIDA`. Para que el menú y Mi equipo lo usen en vez del de 386 hace falta
el núcleo (`inicio.cas`) y el `equipo` (`exoper.cas`) de esta rama.

**Probarlo**: `castel/pruebas.sh`, parte 44 (`SOLO=cuentas`,
`castel/pruebas_cuentas.sh`): en el anfitrión con ASan y UBSan, la batería
de fórmulas a mano (`cuentas/pruebas/formulas.txt`: 295 casos de
prioridades, errores, circulares, referencias, nombres, funciones, filas y
columnas, deshacer, series, ordenar y pegado especial) y la calculada con
Python (`pruebas/haz_formulas.py`: unos 2.300 casos de dinero, estadística,
redondeos con `decimal`, fechas con `datetime` y textos), el **fuzz** del
analizador de fórmulas (`pruebas/fuzz_formulas.py`: miles de fórmulas al
azar; lo que se lee bien tiene que escribirse y leerse igual: encontró dos
fallos de verdad, ya arreglados), los formatos (`pruebas/formatos.sh`: .HOJ
de 386 hechos a mano, .XLSX y .ODS de referencia hechos con Python como los
de Excel y LibreOffice —en el VPS no está LibreOffice Calc ni openpyxl—, ida
y vuelta por los cuatro, la validez de los ZIP y XML, y su fuzz), el PDF
(`pruebas/pdf.sh` y `prueba_dibujo.c`: qpdf, pdftotext, pdffonts, páginas,
área y saltos; las celdas y los gráficos pintados), la ventana con un guion
(escribir, formatos con la barra, combinar, gráfico, formato condicional,
comentario, autoajustar, guardar en los cuatro formatos, PDF, deshacer,
vista preliminar) y lo guardado mirado desde fuera; en QEMU, escribir
números y fórmulas, negrita, €, un gráfico, guardar .HOJ y .XLSX, exportar a
PDF, el cuadro Formato de celdas, cerrar y volver a abrir los dos, y lo del
disco mirado desde fuera; y la medida en el Atom. Las capturas, en
`docs/pentium/cuentas/`.

**Lo que falta**: imprimir (cuando haya impresoras); los gráficos en .XLSX y
.ODS; validación de datos, tablas dinámicas, subtotales automáticos,
autoformatos, proteger hojas, dividir la ventana y las matrices ({1;2;3} y
las fórmulas matriciales); el formulario de datos; las macros; los nombres
largos al guardar (el núcleo); los `.XLS` binarios; el corrector de
ortografía en las celdas (está en `comun/orto`).

## 14 duovicies. Pintura 2 (PINTURA.BIN, rama pintura32)

*22/11/2026. Carlos: «¿Tienes en cuenta el Paint de 32 bits?». Pintura 2 es
el programa de dibujo nativo, al estilo del Paint clásico de 32 bits pero
con lo que hoy se espera (sin su marca ni su aspecto). Lo cambiado fuera de
`castel/nucleo32/oficina/` lleva la marca «(PINTURA32)».*

| | |
|---|---|
| ![Pintura 2 en QEMU, a 1024 x 600](pentium/pintura/pi1.png) | ![El pincel, una elipse y un texto TrueType](pentium/pintura/pi2.png) |
| ![El menú Archivo: «Usar como fondo de escritorio»](pentium/pintura/pi3.png) | ![El dibujo, de fondo de escritorio](pentium/pintura/pi4.png) |
| ![DIBUJO.PNG, vuelto a abrir](pentium/pintura/pi5.png) | ![El editor de colores (RGB, HSV, opacidad, código #)](pentium/pintura/pi6.png) |
| ![En el anfitrión: el cuentagotas dice el nombre del color](pentium/pintura/hv1.png) | ![Un lienzo de 4096 x 4096](pentium/pintura/hv3.png) |
| ![Mi equipo: «Editar con Pintura»](pentium/pintura/pi7.png) | ![Lo que se prueba en el anfitrión: cada herramienta](pentium/pintura/esperadas.png) |

**Qué es.** Un programa del anillo 3 de 32 bits (`\HISPA\PINTURA.BIN`, unos
510 KB con las DejaVu dentro), sin HVPRUN, en **C portable** sobre la
biblioteca común de la oficina (`oficina/comun`): el mismo código se compila
para Hispa-64 cambiando solo `comun/so_*.c`. La Pintura de Hispa-386
(`PINTURA.HVP`, con HVPRUN) sigue para Hispa-386.

**La cara**: la barra de menús (Archivo, Edición, Ver, Imagen, Colores,
Herramientas y ?, con sus atajos); la **barra de opciones** (nuevo, abrir,
guardar, cortar, copiar, pegar, deshacer y rehacer; y lo de la herramienta:
forma y grosor del pincel, suavizado, contorno o relleno, tolerancia, lo que
deja el borrador, densidad, selección opaca o transparente, letra, tamaño,
negrita, cursiva y fondo del texto; y el zoom); a la izquierda, la **caja de
herramientas** con iconos propios (dibujados con rayas suavizadas: se
reconocen por la forma) y, debajo, el **nombre de la que está elegida** y su
grosor; al pasar el ratón, un **globo** con el nombre y su letra; las
**reglas** en puntos de la imagen (con la marca del ratón); abajo, la
**paleta**: el color 1 y el 2 **con su nombre y su código** siempre a la
vista («Rojo (#E02020)»), los 28 colores (en el que es el color 1 va un «1»
y en el del 2, un «2»: no solo el color), el botón de intercambiarlos y
«Editar colores...»; y la **barra de estado**: lo que hace lo que hay debajo
del ratón, **la posición y el nombre del color que hay en ella** («120, 45
px: Azul acero, casi (#4A80B0)»), el tamaño de lo elegido, el del lienzo y
el zoom. Lo activo va hundido, con borde doble y una raya debajo.

**El lienzo**: color verdadero de 32 bits con **transparencia** (0xAARRGGBB,
sin premultiplicar), de 1 x 1 a **4096 x 4096** si hay memoria (si no, lo
dice: «No hay memoria para una imagen de 4096 x 4096 (harían falta 65 MB)»);
lo transparente se ve sobre cuadros grises; **zoom** de 12,5 % a 3200 %
(Control y la rueda, donde está la flecha; + y -; la lupa; la lista;
«Ajustar a la ventana»), **rejilla** a 400 % o más, barras de
desplazamiento, la rueda (con Mayús, a los lados); y las **asas** del borde
del lienzo, que se arrastran para cambiar su tamaño.

**Las herramientas** (con el botón izquierdo, el color 1; con el derecho, el 2;
cada una con su letra): selección rectangular (S) y **a mano alzada** (M),
que se arrastran para moverlas (con Control, una copia), con las flechas
(Mayús: de 10 en 10), **opacas o transparentes** (lo del color 2 no tapa);
lápiz (L: un punto, el color exacto, también su alfa); **pincel** (P: redondo,
cuadrado o de barra inclinada a los dos lados, de 1 a 48 puntos, suavizado o
no); aerógrafo (A: rocía mientras se mantiene pulsado; radio y densidad);
borrador (B: con el color 2, o **deja transparente**); relleno (R: con
**tolerancia**; también lo transparente); **cuentagotas** (C: toma el color
y **dice su nombre más parecido y su código**; luego vuelve a la herramienta
de antes); **texto** (T: las TrueType de la biblioteca común —las DejaVu y
las de `\DOCUMENT\LETRAS`—, tamaño, negrita, cursiva, fondo transparente o
del color 2; varias líneas; la caja se arrastra; un clic fuera la deja en la
imagen, Esc la anula; Ctrl+V pega el texto del portapapeles); lupa (Z);
línea (I; con Mayús, a 0, 45 o 90 grados); curva (U: la raya y luego dos
dobleces, Bézier); rectángulo (Q), redondeado (O), elipse (E; con Mayús,
cuadrado y círculo) y polígono (G: un clic por vértice; dos clics, Intro o
el primer vértice lo cierran), con **solo el contorno, solo el relleno o los
dos** (el contorno con el color 1 y el relleno con el 2).

**Los colores**: la paleta de 28 con nombre propio en español (Negro, Gris
oscuro, Granate, Rojo, Naranja, Amarillo, Verde oliva, Verde, Verde azulado,
Azul, Azul marino, Morado, Marrón, Blanco, Gris claro, Gris perla, Rosa,
Salmón, Melocotón, Amarillo claro, Lima, Verde claro, Turquesa, Celeste, Azul
claro, Lavanda, Beis) y otros cien para el «más parecido» (la distancia de la
«media roja», que pesa cada canal como lo ve el ojo); dos clics en un color de
la paleta lo cambian; el **editor de colores**: el cuadro de saturación y
brillo, la barra de tonos, Rojo, Verde, Azul y Opacidad (0-255), Tono,
Saturación y Brillo (HSV), el **código #RRGGBB** (o #RRGGBBAA) y la muestra
con su nombre.

**Imagen y Colores**: cambiar el tamaño (en % o en puntos, con la proporción;
al reducir, la media del área de cada punto; al ampliar, el bilineal; con la
transparencia bien llevada), estirar e inclinar, girar 90° a los dos lados,
180° y **lo que se diga** (el lienzo crece; lo nuevo, del color 2), voltear,
**recortar a la selección**, atributos del lienzo (ancho, alto y de qué color
lo nuevo), borrar la imagen; invertir los colores, **escala de grises**,
**brillo y contraste**. Con algo elegido, todo eso se hace solo con lo
elegido. **Deshacer y rehacer sin límite práctico** (`historia.c`): la lámina
va en **baldosas de 64 x 64**; cada paso guarda solo las baldosas que de
verdad ha cambiado, como eran, todas juntas comprimidas con Flate (miniz); lo
que cambia el tamaño guarda la imagen entera comprimida; si la historia pasa
de 48 MB, se olvida lo más viejo. Una pincelada guarda también la
**cobertura** de cada punto: lo translúcido no se oscurece donde pasa dos
veces.

**El dibujo** (`dibujo.c`): las figuras se rasterizan con su **cobertura
exacta** (el área de cada punto que tapan, acumulada con signo, como font-rs
o stb_truetype 2: bordes suavizados sin supermuestrear), a franjas de 32
filas para no pedir memoria de más; los contornos, como anillos (el de fuera
menos el de dentro); las rayas y curvas, con las puntas y las uniones
redondas (la distancia de cada punto al trazo); el relleno, por tramos.

**Formatos** (`formatos.c`): abre **PNG, JPG, BMP** (también RLE4 y RLE8),
**GIF** (el primer cuadro), **TGA** y **ICO/CUR** (el lector del Mirador,
pasado a C portable y sin fiarse de nada) con stb_image, y **PCX** con un
lector propio en C (el de Pintura 1.0 de `pentium-oficina`, que era en asm:
8 bits con paleta o grises, 24 y 32 bits, 1 bit, de 2 a 4 planos, 2 y 4 bits;
RLE o no); guarda **PNG** sin pérdida (con miniz; con alfa solo si hace
falta), **JPG** con su **calidad** (lo pregunta; lo transparente, sobre
blanco), **BMP** (24 bits, o 32 con su alfa: BITMAPV5HEADER), **GIF**
(con 256 colores o menos, exacto; con más, corte por la mediana a 255 y
Floyd-Steinberg; el transparente; LZW propio) y **PCX** (8 bits con paleta
o 24 bits, RLE); **exporta a PDF** (la imagen en PNG, una página de su
tamaño a 96 puntos por pulgada, con `pdfsal`); y **«Usar como fondo de
escritorio»**: la imagen llenando la pantalla entera (lo que sobra, cortado
por igual), con la **llamada 172** del Mirador (el núcleo la guarda en
`FONDO.HPM`). El nombre se adapta a 8+3 mientras el núcleo no cree nombres
largos.

**El portapapeles**: copiar, cortar y pegar imágenes **dentro de Pintura**
(lo pegado, flotando, se arrastra; si no cabe, el lienzo crece), y
«Copiar a un archivo» y «Pegar desde un archivo». **Entre programas, aún
no**: el portapapeles del sistema (la llamada 40) es solo de texto (en
docs/pentium/METAS.md, pendiente del portapapeles con imágenes).

**La orden**: `PINTURA [imagen]`; `PINTURA --convierte ENTRADA SALIDA
[CALIDAD]`, `--info`, `--compara A B` (punto a punto, con el PSNR) y
`--mide [AN AL [PASOS]]`.

### Cómo está hecha Pintura 2 (`castel/nucleo32/oficina/pintura`)

```
lamina.c            la imagen: 0xAARRGGBB y la mezcla «encima» (con alfa, sin premultiplicar)
historia.c          deshacer y rehacer por baldosas comprimidas; la cobertura de la pincelada
dibujo.c            el rasterizado con cobertura exacta, las figuras, las pinceladas, el relleno,
                    el texto en la lámina
operaciones.c       tamaño (área y bilineal), inclinar, girar, voltear, lienzo, colores
formatos.c          leer y escribir PNG, JPG, BMP, GIF, PCX, ICO, TGA
colores.c           la paleta y los nombres, HSV, el código #
vista.c             el lienzo en la ventana (zoom, cuadros, rejilla, hormigas, asas), las reglas
herramientas.c      cada herramienta con el ratón, lo elegido, la caja de texto, el polígono, la curva
ventana.c           los menús, la barra de opciones, la caja, la paleta, la barra de estado, el bucle;
                    se pinta solo lo que cambia, y al sistema va solo eso (so_mapa por trozos)
dialogos.c          abrir y guardar, nueva, tamaño, inclinar, girar, atributos, brillo, colores...
archivo.c           abrir, guardar, PDF y el fondo     iconos_p.c   los iconos de las herramientas
principal.c         la orden    hacer.sh, anfitrion.sh, paquete.sh, fuentes.lst, LEEME.txt, pruebas/
```

**Medidas.** En QEMU con la CPU de un Atom (`-cpu n270 -icount shift=1`,
menos de lo que da el N455 del HP Mini), con la pantalla de 1024 x 600 y un
lienzo de **1600 x 1200** (`PINTURA --mide 1600 1200 200`): el **pincel**
(5 puntos, suavizado), **4 ms por paso** del ratón (el peor, 10 ms):
pintar el trozo en la lámina y llevar a la pantalla solo lo que cambia (y la
barra de estado y las reglas); pintar la ventana entera, 130 ms; deshacer la
pincelada, 60 ms; acercar o alejar, 100 ms; **rellenar el lienzo entero**,
1,5 s (casi todo, guardar sus 470 baldosas comprimidas para poder
deshacerlo); unos 10 MB de memoria. En el anfitrión, menos de 1 ms por paso.

**El paquete** `pintura` 2.0 (OPCIONALES de `tools/hpq.py`, tipo
multimedia, `base >= 0.8.6` por la llamada 172): `\HISPA\PINTURA.BIN`,
`\HISPA\PINTURA\LEEME.TXT` y `\HISPA\MENU\PINTURA.MNU` (tipo=Multimedia) e
`.ICP`; lo hace `castel/nucleo32/oficina/pintura/paquete.sh SALIDA`. Con él
instalado, el menú Inicio lo pone en Multimedia; Mi equipo abre con él los
`.PCX` (`exoper.cas`: `de_paquetes`, que el Mirador no lee) y en las
imágenes (PNG, JPG, BMP, GIF, PCX, ICO, TGA) el botón secundario lleva
**«Editar con Pintura»** (`uequipo.cas`; «Abrir» sigue siendo el Mirador).

**Al juntar con la 0.8.7** (pentium-087, que ya lleva `pentium-oficina` con
Pintura 1.0 por HVPRUN): (1) `tools/hpq.py`: la línea de `TIPO_POR_NOMBRE`
es la misma que la de OFICINA2; en `SISTEMA` sobra la entrada `('pintura',
'1.0', ...)` con `PINTURA.HVP`: el paquete `pintura` pasa a ser el 2.0 de
`OPCIONALES` (quien tenga el 1.0, se actualiza al 2.0); (2) `inicio.cas`: en
la tabla fija de la oficina (OFICINA2, `i = 8`), Pintura .HVP no sale si
existe `\PINTURA.BIN` (como Pluma con PLUMA32: `si i <> 8 o no
existe("\\PINTURA.BIN")`), porque Pintura 2 sale con su acceso; (3)
`uequipo.cas`: OFICINA2 y PINTURA32 añaden lo mismo (`menú_con_editar`,
`se_edita_con_pintura`, `edita_con_pintura`, el «caso 13»): se queda una
sola, la de PINTURA32 primero (`\PINTURA.BIN`, todas las imágenes) y, si no
está, la de OFICINA2 (BMP y PCX con `PINTURA.HVP`); (4) `exoper.cas`:
`hay_programa` público es la misma línea en las dos.

**El asa de la esquina** (petición de Carlos, 0.8.8: «una vez apuntas en la
esquina inferior derecha del lienzo, poder arrastrarlo a la medida que se
necesite»): las tres asas del marco (derecha, abajo y la esquina) miden 7 x 7
puntos de la pantalla con cualquier zoom y se cogen en 10 x 10. Con el ratón
encima, el asa se pone azul con doble borde, junto a la flecha del ratón sale
la de cambiar el tamaño (doble: en diagonal, en horizontal o en vertical;
desde la rama punteros, el puntero del sistema: la llamada 177) y la
barra de estado dice «Arrastre para cambiar el tamaño del lienzo (ahora, 320
x 200 píxeles)». Mientras se arrastra, el contorno nuevo con hormigas y en la
barra «Tamaño del lienzo: 424 x 254 píxeles (suelte para aplicarlo)»; al
soltar se aplica (se deshace con Ctrl+Z) y lo añadido es del color 2, o
transparente si el borrador está en «Deja transparente» (`ventana.c`,
`mira_asa`; `vista.c`, `flecha_tamano`; «(PINTURA32)»). Lo prueba
`pruebas/ventana.sh` (15 bis).

**Probarlo**: `castel/pruebas.sh`, parte 45 (`SOLO=pintura`,
`castel/pruebas_pintura.sh`): en el anfitrión con ASan y UBSan,
`pintura/pruebas/formatos.sh` (ida y vuelta de PNG, BMP, PCX y GIF
idénticos punto a punto, JPG con su PSNR, lo que escribe ImageMagick leído
igual y al revés, el **fuzz** de los siete lectores —también el PCX— y las
medidas enormes) y `pintura/pruebas/ventana.sh` (cada herramienta con un
guion, guardada en PNG y **comparada punto a punto con su imagen esperada**
de `pruebas/esperadas/`; deshacer y rehacer, lo elegido, el texto, Imagen y
Colores, el editor de colores y el cuentagotas por el nombre, guardar en
cada formato desde el cuadro, el PDF, el fondo, 4096 x 4096 y sin memoria);
en QEMU a 1024 x 600: pintar, una elipse, un texto, guardar `DIBUJO.PNG`,
el fondo de escritorio (`FONDO.HPM`, mirado desde fuera), cerrar y volver a
abrir, el editor de colores; y el pincel en el Atom; y, en QEMU, **«Editar con Pintura»** desde Mi equipo.
Todo bien el 22/11 en el VPS: **74 bien, 0 mal** (los formatos, 217 bien;
la ventana, 46 bien); la parte 41 (Pluma 2) sigue igual.

**Lo que falta**: copiar y pegar imágenes entre programas (el portapapeles
del sistema con imágenes); imprimir (cuando haya impresoras); capas; asas
para estirar lo elegido con el ratón; el texto se escribe al final (sin
mover el cursor por dentro); Pintura 1.0 (.HVP) y Pintura 2 juntas en el
menú hasta juntar con la 0.8.7 (arriba).

## 14 tervicies. Los cortes de la red (rama red-cortes, «(CORTES)»)

*22/11/2026.* Lo que vio Carlos en el **HP Mini 5103 con el Wi-Fi** (la 0.8.6
y la 0.8.7): si el Wi-Fi se corta a mitad de bajar una actualización, la
descarga se queda esperando para siempre aunque el Wi-Fi vuelva; «Cancelar»
no la para; y al reiniciar desde el menú Inicio el equipo espera a que se
cierre «Programas y actualizaciones», que no se cierra. (En el registro del
servidor se ve: `BASE.HPQ` cortado a los 455.655 octetos de 1.080.349, a las
18:24 del 22/11, y nada más hasta que se reinició el equipo, dos minutos
después.)

### Las causas

1. **Cancelar no llegaba a la espera.** DESCARGA solo miraba `CANCELA.TXT`
   cada 16 K que **llegaban**: parada la descarga, no lo veía nunca. PAQUETES
   esperaba a DESCARGA con `esperar` (parado) y la ventana solo dejaba el
   archivo: nadie podía acabar con una DESCARGA esperando a la red.
2. **La ventana no se cerraba mientras trabajaba.** «Programas y
   actualizaciones», con PAQUETES en marcha, no hacía caso del «cerrar»; y
   al apagar, el escritorio esperaba 2 s, decía «Hay un programa sin cerrar:
   ¿algo sin guardar?» y **no apagaba** (había que volver a pedirlo, sin
   saberlo): sin salida a la vista.
3. **TCP, con el camino muerto, tardaba o no acababa.** Lo enviado se
   repetía hasta 8 veces, de 1 a 32 s (más de dos minutos); y una conexión
   **que solo recibe** (una descarga: lo único que se manda son los ACK) no
   tenía nada que repetir, así que, si el Wi-Fi se iba sin que el enlace
   cayera del todo (o la IP cambiaba por DHCP), quedaba abierta para
   siempre: solo la espera de 30 s de DESCARGA la cortaba, y entonces la
   actualización fallaba entera (no se volvía a probar).
4. **Ni reintento ni seguir.** Cortada, DESCARGA acababa con un error y lo
   bajado no valía: con un Wi-Fi que va y viene, una actualización de 20 MB
   no llegaba nunca.

### Lo que se ha hecho

**TCP en `RED.BIN`** (`rtcp.cas`, `rpila.cas`, `ured.cas`):
- Lo que se manda y no confirma la otra punta, con **tope**: 1, 2, 4, 8, 16, 16
  y 16 s, y al séptimo sin respuesta (unos 63 s) cortada, y lo apunta
  («tcp: lo mandado al puerto N no llega (7 intentos): cortada»).
- **Keepalive**: una conexión que no oye nada de la otra punta en 15 s (sin
  nada por confirmar) le pregunta (un ACK con el número de antes, que obliga a
  contestar), cada 5 s; a la cuarta sin respuesta (35 s) está muerta:
  cortada con `CORTADA_RED` («tcp: la conexión con el puerto N no contesta
  desde hace 35 s: cortada»). Una viva sin datos sigue (contesta).
- **La red que cambia**: si DHCP da **otra IP u otra puerta de enlace** que
  las de antes (al renovar, o tras perderla), las conexiones que iban por la
  tarjeta se cortan con el error nuevo **`RED_CAMBIADA`** (`0xFFFFFFE0`: «la
  red ha cambiado (otra IP u otra puerta de enlace): la conexión se ha
  cortado»); las del túnel (WireGuard, Tailscale), no. Los vecinos (ARP),
  olvidados. Al caer el enlace (cable o Wi-Fi) ya se cortaban todas con
  `SIN_CABLE`, que ahora dice «la red no tiene enlace (¿está enchufado el
  cable? ¿se ha desconectado el Wi-Fi?)».

**DESCARGA** (`udescarg.cas`):
- Lo que llega se espera **de medio segundo en medio segundo**: entre uno y
  otro mira `CANCELA.TXT` (para **al momento**, llegue algo o no) y, a los
  **30 s sin un octeto**, la conexión se da por cortada («se ha cortado la
  conexión (30 s sin que llegue nada)»).
- **Reintento**: cortada (sin enlace, la red cambiada, el servidor que
  cierra, corta o calla, no contesta...), espera a que vuelva la red (hasta
  **2 minutos** cada vez: «sin red: se espera a que vuelva para seguir»; en la
  barra, «Sin red: esperando para seguir con BASE.HPQ») y un poco más cada
  vez (1, 2, 4, 8 y 15 s), y vuelve a probar: hasta **8 intentos**.
- **Sigue desde donde iba**: pide el resto con `Range: bytes=N-` e
  `If-Range` (el `ETag` o el `Last-Modified` de la primera respuesta: que sea
  el mismo archivo). Con `206` y su `Content-Range` desde N, sigue
  escribiendo detrás; si el servidor contesta `200` (no deja, o el archivo ha
  cambiado), **empieza de nuevo** (el archivo, a cero). El nginx de
  actualiza.hispados.es lo admite (`curl -r 100-199` da `206 Partial
  Content` con `Content-Range: bytes 100-199/7166`). Lo traído lo comprueba
  PAQUETES como siempre: el tamaño y el SHA-256 del catálogo firmado, y los
  de cada archivo.
- **Cancelado**: borra lo bajado a medias y acaba con el código **3**.

**PAQUETES** (`upaquete.cas`) espera a DESCARGA sin quedarse parado
(`acabada` cada décima): si se pide cancelar y DESCARGA no ha parado sola en
1,5 s, **la acaba** (la llamada 11 con ECX = 2, `acabar_hija`: nueva, solo
para las tareas que uno ha lanzado, y con ellas las suyas; despierta a la que
espera a la red o al disco). Lo traído a medias se borra y dice «cancelado:
lo traído a medias se ha borrado y todo queda como estaba».

**«Programas y actualizaciones»** (`uprogram.cas`): cerrarla (o apagar el
equipo) mientras trabaja **cancela** lo que hace y luego se cierra; y si
PAQUETES no para en 10 s tras «Cancelar» (5 si se ha cerrado la ventana), lo
acaba (y a DESCARGA): lo que hubiera cambiado lo deshace su diario la próxima
vez (sección 13).

**Apagar y reiniciar** (`escritorio.cas`): se avisa a los programas y se
espera 3 s; si alguno no se cierra, el cuadro **«Estos programas no se han
cerrado:»** (como el de Windows), con cada uno y si **no responde** (no ha
leído lo que se le ha mandado: su cola de sucesos tiene el «cerrar» sin leer)
o **espera una respuesta** (lo ha leído y pregunta algo, como el Bloc con
cambios sin guardar); «Si tienen algo sin guardar y se fuerza el cierre, se
pierde»; y **«Forzar el cierre»** (Intro) o **«Cancelar»** (Esc: no se
apaga). Si no se elige nada, **a los 15 s se fuerza** (a los 60 si alguno
está preguntando algo): nunca se queda esperando sin salida. Forzar es acabar
sus programas (sus archivos se cierran: lo escrito queda) y seguir como
siempre: el sonido, acabar lo que quede, **vaciar los discos** (`asentar`) y
apagar o reiniciar. Lo mismo al cerrar la sesión.

**Https** (`biblioteca32/https.cas`): con `https_reintentar := cierto` (lo
pone `HTTPS.BIN`; el Navegador no, que no puede quedarse esperando), un GET
(o HEAD) que se corta porque la red se va se vuelve a pedir cuando vuelve
(se espera `https_espera_red` tics, 30 s si no se dice; hasta 3 veces) y, con
`https_pedir`, sigue desde donde iba con `Range` (si no, desde el principio).

**WIFI.BIN**: al reconectar ya se lo decía a `RED.BIN` (el enlace, en cada
vuelta: `O_WIFI_CAMBIO`), que pide la IP por DHCP con la puerta y el DNS
nuevos; ahora, además, si la IP o la puerta son otras, corta lo de antes. Para
probarlo sin la tarjeta, **`REDWIFI /SIMCORTE segundos [IP11|IP10]`** (solo con
la radio simulada, `WifiSimulada=SI`): el punto de acceso de mentira
desaparece esos segundos (ni balizas) y DHCP da la 192.168.77.11 (o, otra vez,
la .10); `wifi/nucleo/sim.c` lleva `sim_ausente` y `sim_ip_otra`.

### Las pruebas: la parte 37 (`SOLO=cortes`, `castel/pruebas_cortes.sh`)

Con `nucleo32/servidor_cortes.py` (un servidor HTTP que, como nginx, admite
`Range` e `If-Range`, y que corta la primera vez que se pide cada archivo
grande: `/cierra/` manda la mitad y cierra, `/rst/` corta con un RST,
`/norango/` cierra y no deja seguir, `/calla/` manda la mitad y se calla sin
cerrar, `/lento/` va a unos 150 K/s):
1. DESCARGAR con cada clase de corte y con el enlace caído 15 s en plena
   descarga (`set_link nic0 off` en el monitor de QEMU): los cinco archivos,
   de 3 MB, iguales octeto a octeto a los del servidor; al servidor, el resto
   se le pide con `Range` una vez por corte.
2. TCP: una conexión viva sin datos sigue 60 s (los keepalive tienen
   respuesta); con el camino muerto y el enlace en pie (un `filter-buffer`
   de QEMU que se queda las tramas), cortada a los 35 s, y el programa lo sabe.
3. `PAQUETES INSTALA` de Internet un paquete de 3 MB con el enlace caído a
   mitad: sigue, comprueba las sumas e instala (lo instalado, igual al del
   paquete; BAJADAS, sin restos).
4. En el escritorio, «Programas y actualizaciones» con el servidor callado a
   mitad del .HPQ: **«Cancelar» corta la conexión en menos de 2 s** (lo mide
   el servidor: el cliente cierra), la ventana responde y nada queda a medias;
   y **«Reiniciar» del menú Inicio** en plena descarga parada: la ventana
   cancela, se cierra sola y el equipo reinicia.
5. Un programa colgado (no lee sus sucesos) al reiniciar: el cuadro con
   «(no responde)», «Forzar el cierre» y «Cancelar»; Cancelar no reinicia; sin
   elegir nada, a los 15 s se fuerza y reinicia; y el botón lo hace al momento.
6. El Wi-Fi simulado: el punto de acceso desaparece 12 s (WIFI.BIN lo nota,
   RED.BIN se queda sin enlace) y vuelve con otra IP (DHCP otra vez, IPCONFIG
   la dice, PING va); y la IP que cambia sin caer el enlace (`IPCONFIG
   /RENOVAR`): «la red ha cambiado».

### Lo que probará Carlos en el HP Mini (el Wi-Fi de verdad no se emula)

1. Con el Wi-Fi conectado, «Programas y actualizaciones» > Actualizar algo
   grande (o `DESCARGAR http://actualiza.hispados.es/pentium/ESCBASE.HPQ` en
   la Consola) y, a mitad, **apagar el router** (o alejarse): en unos 8-10 s,
   «Sin red: esperando para seguir con ...»; al volver el Wi-Fi (el icono con
   sus rayitas), «Se sigue desde el octeto N» y acaba bien (las sumas, buenas).
2. Lo mismo y, mientras espera, **«Cancelar» (Esc)**: para en menos de 2 s,
   la ventana responde y `C:\HISPA\PAQUETES\BAJADAS` queda vacía.
3. Lo mismo y, mientras espera, **Inicio > Reiniciar**: reinicia solo (como
   mucho, el cuadro «Estos programas no se han cerrado» unos segundos).
4. Con el Wi-Fi que vuelve con otra IP (otro punto de acceso, o el router
   reiniciado): `IPCONFIG` dice la nueva y el Navegador y `PING` van.
5. Si algo falla: `IPCONFIG /TODO > RED.TXT` y `X:\WIFI.LOG` (lo apuntan RED.BIN
   y WIFI.BIN: el enlace, DHCP, «tcp: ... cortada»).

## 14 quatervicies. El Termómetro (TERMO.BIN, rama termometro)

*22/11/2026. Una memoria USB que arranca sola y mide si un portátil ajeno se
calienta (y, desde la 1.0, también un programa normal: el paquete «termo»,
Inicio › Herramientas). Lo cambiado fuera de `castel/nucleo32/termo/` lleva
la marca «(TERMO)». Las llamadas 220 a 224 del núcleo (termo.cas: solo leer,
de una lista cerrada) van en la base 0.8.9; con una base de antes, TERMO.BIN
lo dice y no hace nada más. Las pruebas: la parte 46 (`SOLO=termo`).*

**Lo que mide.** El procesador (Intel: 19Ch/1B1h con la TjMax del 1A2h o de
la tabla de coretemp; AMD: como k10temp, con el registro de cada familia), las
zonas de ACPI (ACPI.BIN; el controlador embebido, de solo lectura mientras
tanto, y el porqué de cada zona sin dato en el .LOG), lo ocupado que está el
procesador (la tarea ociosa del núcleo; MPERF/TSC y C6 si los hay). El
veredicto (`veredicto.c`, el mismo en el anfitrión) se mide con el sensor del
procesador que más sube; una zona que no se mueve sale «fija» y no cuenta; un
sensor clavado o imposible es «sin lectura fiable» y no para la prueba ni
juzga nada; si el procesador no queda en reposo, no se juzga el enfriamiento.

**«Enviar a Carlos» y «Terminal».** La memoria lleva un testigo (32 octetos
al azar; el servidor solo guarda su SHA-256, `tools/termo-subida/`) para
subir por HTTPS la carpeta TERMO, y una llave Ed25519 propia para el botón
«Terminal»: SSH.BIN con el terminal nuevo de la ventana (`ssh/vt.c`:
xterm-256color, 24 bits, cajas, Braille, símbolos, 2026, 2004, el tamaño de
la ventana con window-change), lo bastante para Claude Code, htop, vim y less.

**El reposo con MWAIT (0.8.9, marcado «(MWAIT)»).** En el MacBook Air 2017 y
el ASUS GL553V el Termómetro daba **C6 = 0 %**: la tarea ociosa del núcleo
solo hacía `hlt`, que deja el procesador en C1, y tardaba en enfriarse. Desde
la 0.8.9 la tarea ociosa (`bucle_ocioso` de `tareas.cas`) llama a
`Cpu.reposar()`: `monitor` sobre una línea de caché que nadie escribe y
`mwait` con la pista más honda que da `cpuid 5` (EDX, de 4 en 4 bits: el C
más hondo con subestados, `((C - 1) << 4) + (subestados - 1)`; si el firmware
no deja tanto, el procesador lo rebaja solo). Solo despierta una interrupción,
como `hlt`; entre `sti` y `mwait` no se pierde ninguna. Lo decide
`mira_reposo` (`semilla.cas`) al arrancar, tras `mira_reloj`, y lo apunta en
ARRANQUE.TXT con la línea **«reposo:»**. Se usa **solo** si:

- es **Intel** (en AMD, `mwait` es C1: lo mismo que `hlt`);
- **no es un Atom** (Bonnell, Saltwell, Silvermont, Airmont, Goldmont,
  Tremont, Gracemont: los Bay Trail del Acer One 10 y el Medion se cuelgan en
  C6 —en Linux, `intel_idle.max_cstate=1`—; los N455 del HP Mini y el
  Toshiba, por si acaso tampoco);
- tiene MONITOR/MWAIT (`cpuid 1`, ECX bit 3) y sus pistas (`cpuid 5`, ECX bit 0);
- tiene **ARAT** (`cpuid 6`, EAX bit 2: el temporizador del APIC local no se
  para en C3 y más hondo; el tic puede ser suyo, `relojhpet.cas`) y el **TSC
  invariante** (`80000007h`, EDX bit 8: lo usan el Termómetro y los tiempos);
- **no es una máquina virtual** (el bit 31 de `cpuid 1`, ECX: VirtualBox puede
  tratar `mwait` como `nop` y gastar el procesador del anfitrión);
- y la pista es más honda que C1 (si no, `hlt`, que es lo mismo).

Si no, `hlt` como siempre, y «reposo:» dice por qué. **`ocioso=hlt`** en la
línea del cargador (la `e` de GRUB) lo quita en un equipo que dé problemas;
**`ocioso=mwait`** lo fuerza aunque no se cumpla lo de arriba (solo para
probar en QEMU). Los demás procesadores que despierta el Termómetro (los AP, solo para
la carga) siguen con su `hlt`.

**Medirlo**: en QEMU no se ve (no emula los estados C; con TCG y `-cpu max`
`mwait` es una espera como `hlt`): ahí solo se ha comprobado que con
`ocioso=mwait` el núcleo sigue contando el tiempo y contesta (la semilla, con
`hora` antes y después de esperar), y que sin el bit de MONITOR dice «reposo:
hlt (sin MONITOR/MWAIT...)». **Se mide en el equipo de verdad con el propio
Termómetro**: la columna C6 (los MSR 3FCh-3FEh, lo que lleva el núcleo en C3,
C6 y C7) debe pasar de 0 % a casi todo el tiempo en reposo en el MacBook Air
2017 (Broadwell), el MacBook 2012 (Ivy Bridge), el ASUS (Kaby Lake) y el GT80
(Haswell); en los Atom y en AMD, igual que antes.

**El estado P (0.8.9, marcado «(PSTATE)»).** La tableta **Medion S2217**
(Atom Z3735F, Bay Trail, por UEFI de 32 bits) iba **a 499 MHz todo el rato**,
en reposo y con los 4 procesadores al 100 % (la nominal es 1,33 GHz y la
ráfaga 1,83): Hispa-Pentium no ponía nunca el estado P y se quedaba el que
dejara el firmware (en los demás equipos salía la nominal porque su firmware
la deja, pero no es de fiar). Desde la 0.8.9, `mira_pstate` (`semilla.cas`,
tras `mira_reposo`) pide al arrancar la **nominal máxima** en
`IA32_PERF_CTL` (199h), como `intel_pstate` de Linux:

- **Core de Nehalem en adelante** (modelo 1Ah o más, no Atom): el ratio de
  `MSR_PLATFORM_INFO` (CEh, bits 15:8) en los bits 15:8 (bus de 100 MHz;
  133 en Nehalem/Westmere);
- **Silvermont y Airmont** (Bay Trail 37h; Cherry Trail/Braswell 4Ch): el
  ratio máximo de 66Ah (bits 22:16) con **su voltaje**, el más alto de 66Bh
  (bits 22:16), en los bits 15:8 y 6:0 (`atom_get_val` con la máxima); el bus,
  de `MSR_FSB_FREQ` (CDh: 83,3, 100, 133,3, 116,7 u 80 MHz);
- solo si es **Intel con SpeedStep** (`cpuid 1`, ECX bit 7), el firmware lo
  tiene **encendido** (`IA32_MISC_ENABLE`, 1A0h, bit 16) y **sin HWP** puesto
  (770h, bit 0: con HWP manda el procesador); con valores raros (ratio menor
  de 4 o mayor de 60, voltaje 0 o al revés) no se toca nada;
- los Atom de antes (el N455 del HP Mini y el Toshiba: solo por ACPI `_PSS`,
  pendiente), AMD y las máquinas virtuales: nada, y se dice.

Cada `rdmsr`/`wrmsr` va con `rdmsr_seguro`/`wrmsr_seguro` (`termo.cas`): un
#GP no para el núcleo (la excepción 13 de `semilla.cas` mira `recupera`). El
bit 32 de PERF_CTL (sin turbo) queda apagado: el turbo lo da el procesador si
puede. Solo el procesador del sistema (el BSP): en estos Intel los núcleos van
a la misma frecuencia y manda la petición más alta (pendiente: que los AP que
despierta el Termómetro pidan lo mismo). ARRANQUE.TXT lo dice en la línea
**«procesador: frecuencia puesta a X MHz (de Y; ratio N)»**, o por qué no.
**`sinpstate`** en la línea del cargador lo quita; `pstate=prueba` (solo para
QEMU) hace como si fuera un Core para pasar por las lecturas y la escritura.
En QEMU no hay estados P: sin SpeedStep dice «sin SpeedStep... la del
firmware», y con `pstate=prueba` llega a escribir 199h y sigue contando el
tiempo. **La medida de verdad, en la Medion S2217 y el Acer One 10** (la
columna MHz del Termómetro: de 499 a 1333 en reposo y hasta 1833 con carga).

**Equipos probados (de verdad).**

| Equipo | Procesador | Lo que salió | Lo arreglado |
|---|---|---|---|
| HP Mini 5103 | Atom N455 (06_1C, paso A) | lee; zona FDTZ clavada en 50 °C; 6 zonas «--» y 4 ventiladores sin datos | TjMax 100 (no 90); veredicto con el procesador; zona fija; el porqué de cada zona (EC); cada 2 s por el reloj |
| Toshiba NB250 | Atom N455 | el sensor clavado en 6 °C, también en carga; reloj en 2010 | «sin lectura fiable»; «no da la temperatura del procesador»; aviso de la fecha y hora por Internet |
| MacBook Air 2012 («Mac Nº3») | i5-3427U (Ivy Bridge, TjMax 105 del MSR) | lee bien; no bajaba al parar; el puntero parpadeaba | lo ocupado en cada línea; no se juzga el enfriamiento sin reposo; volcar solo lo que cambia (pendiente: EDID por GMBUS, SMC de Apple) |
| ThinkPad A275 | AMD PRO A12-8830B (15h, 60h+) | 114,3 °C fijos y PARADA DE SEGURIDAD falsa | el registro bueno (SMN D8200CA4h por B8h/BCh); nada de PELIGRO con lecturas no creíbles |
| **MSI GT80 Titan 2QD/2QE** (el objetivo, sin probar aún) | i7 Haswell HQ, 4 núcleos / 8 hilos, TjMax del MSR; 2 × GTX 970M/980M (GM204) en SLI | — | la carga en todos los procesadores (los AP, despertados solo para la prueba); un sensor por núcleo; las GPU por el BAR0 (solo leer, receta de nouveau); los frenos (PROCHOT, VR Therm Alert, PL1/PL2, 690h); el informe para el técnico; en el LEEME, Supr/F11 y CSM |

| **ASUS ROG GL553V** (de Carlos, objetivo) | i7-7700HQ Kaby Lake (4/8); GTX 1050/1050 Ti (GP107, Optimus) | — | la GPU Pascal (20460h, solo leer) sin despertarla si duerme (Optimus: el enlace del puerto); ventiladores y temperatura por el WMI de ASUS (DSTS, nunca DEVS); en el LEEME, Esc/F2 y «Launch CSM» |
| **ASUS ROG GL553VD** (real, 23/11 por UEFI) | i5-7300HQ Kaby Lake (4 núcleos / 4 hilos); GTX 1050 | GOP 1920x1080 | todo leído: núcleos 0-3 y paquete (26→54 °C), GPU 21→41 °C, THRM, ventilador del CPU por WMI (1900→2700 r.p.m.; antes de girar, «parado»), el de la GPU «no disponible»; la topología por CPUID 0Bh (decía «2 núcleos, 2 hilos»: CPUID 1/4 dan lo que cabe, no lo que hay); en el informe, el consumo (_BST) y la autonomía (bajó del 42 al 25 % en 9 min con la carga) |
| **Monovate 14.1** (real, 23/11 por UEFI) | i3-1115G4 Tiger Lake (2/4); firmware Insoluxia TN29V2.17; el 8254 parado (tic del HPET) | la batería, la misma lectura de principio a fin (enchufado o no); «de bien a templado» cada 2-4 s a 59-63 °C; «sin pantalla» con GOP; la hora del registro, 4 s atrás | el reloj de ACPI.BIN va con los tics del núcleo (antes, las vueltas del procesador medidas al arrancar: si el servicio se quedaba sin procesador mientras medía, su reloj iba lento y no releía); aviso si la batería no se relee en 40 s; 3 °C de margen al bajar de estado; el GOP aunque esté por encima de 4 GB; la hora del registro no va hacia atrás |
| **ThinkPad E14 Gen 5** (real, 23/11 por UEFI) | i7-1355U Raptor Lake (híbrido: 2 de rendimiento con 2 hilos + 8 eficientes) | «12 procesadores (10 núcleos, 2 hilos por núcleo)»; «equipo  , placa  , BIOS » vacíos | los hilos de cada núcleo (CPUID 07h EDX[15] y 1Ah): «10 núcleos: 2 de rendimiento (2 hilos cada uno) y 8 eficientes», también en el INFORME; el suceso de ACPI espera a su primera lectura (salía con el bloque a cero); SMBIOS 3 por encima de 4 GB: el de SMBIOS 2 |
| **Medion S2217** (batería muerta) | — | sin nada de la batería | «batería: no la encuentro o no está (va con el cable)» y el porqué, en el .LOG y en el INFORME |

**El MSI GT80 2QD de verdad (23/11, por la BIOS/CSM).** i7-5700HQ (Broadwell,
4/8), BIOS E1812IMS.117. El contador se quedaba congelado 3-4 s y saltaba; en
el .LOG, «leer y apuntar ha tardado 8640 ms» a los 18 s de carga y luego
2020-2030 ms cada pocos segundos; desde ahí, los núcleos 1-3 a «--» para
siempre, lo ocupado entre el 52 y el 67 % (también en reposo) y las líneas
DATOS «de dos en dos». Lo que dice el código (seguro): con el Termómetro más
de 6 s sin preguntar, el núcleo (termo.cas, la 224 con 0 que hace la hija)
**para la carga y duerme a los demás procesadores**; la hija acaba, y nadie lo
decía (la carga quedaba rota hasta el final y el veredicto la daba por
buena). Las líneas dobles no son dos bucles (solo hay uno, `pulso`): con un
apunte cada ~3 s (cada pulso de 2 s tardaba 2 s) y la hora de la CMOS de 2 en
2 s (DATO_FECHA), dos líneas seguidas salen con la misma hora; ahora llevan
`seg=` (por los tics). Lo que se deduce: los 8640 ms los midió el tic del
sistema, que en un SMI no cuenta (sus interrupciones esperan), y la carga de
300 s duró 302 s de CMOS: el equipo **no** estuvo parado entero (no fue un SMI
largo); fue el Termómetro el que se quedó sin poder correr (lo más probable,
dentro de una llamada: escribir en la memoria USB). Lo arreglado: MSR_SMI_COUNT
(34h) en la lista de la 220 y `smi=` en cada línea; el equipo entero parado
por el TSC frente a los tics (`parado=`, y la CMOS frente a los tics); en el
AVISO, en qué parte se ha ido el rato (los sensores, ACPI, escribir), los SMI,
quién ha tenido el procesador (la 224 con 7: los tics de cada tarea y las
órdenes lentas de la memoria USB, usbalm.cas); la carga rota se vuelve a poner
en marcha (la 224 con 6 despierta otra vez a los que se han parado solos) y,
si no se puede, el veredicto dice desde cuándo no es completa y no da la
temperatura por buena; en el INFORME, «PARONES DEL EQUIPO» y qué quiere decir
el «ya estaba anotado al abrir» de PL1/PL2. En el USB: el traspaso del EHCI
quita la BIOS si no suelta en 1 s (como Linux) y ARRANQUE.TXT dice cómo quedan
los SMI del USB (USBLEGCTLSTS) y, en las Intel, a quién van los puertos
(XUSB2PR, USB3_PSSEN). Por la BIOS, la primera entrada del menú pide 1920 x
1080, 1366 x 768 o 1024 x 768 (con «auto», la VBE de GRUB sin EDID da
640 x 480: así salió). La prueba: `PARON.PRU` en `\TERMO` («a b»: a los a s de
carga, b s sin poder correr) y QEMU parado con `stop`/`cont`.

Probado en QEMU: -smp 4 (con y sin KVM) para los demás procesadores; sin NVIDIA (que no se cuelga). La lectura de las GPU y de los frenos de Haswell, en el GT80 de verdad.

**Las gráficas NVIDIA (24/11, rama `termo-nvidia`, marca «(NVIDIA)»).** En el
GT80 el Termómetro veía una sola GTX 970M y sin temperatura. Ahora la 225
(`termo.cas`) recorre los 256 buses con todas sus funciones (también detrás
de los puertos PCI Express y de un conmutador PLX/PEX) y da una ficha larga de
cada NVIDIA de clase 03 (ID, subsistema, BAR0, estado de energía, enlace
actual y máximo, puerto del que cuelga) y otra de cada puerto PCI Express
(enlace, ranura con tarjeta o vacía, qué contesta detrás y el DEVEN del 0:0.0
de Intel, que dice qué puertos de gráficas del procesador ha dejado la BIOS).
La temperatura, como nouveau: Maxwell GM107/GM108/GM20x, `g84_temp_get`
(fusible 1A8h en BAR0+212A8h a 1 y BAR0+20400h; la 20460h es de Pascal, no de
Maxwell); Pascal GP10x, `gp100_temp_get` (20460h, válida con el bit 29); una
lectura 0BADFxxxh no es una temperatura. Lo único que se escribe, y volátil:
si el sensor de una Maxwell está apagado o forzado, lo de `g84_sensor_setup`
(20008h y 2000Ch, una vez, 20 ms); y, como `pci_enable_device`, el bit
«memoria» si el BAR0 cae en la ventana del puerto y D3hot→D0 solo con
No_Soft_Reset. Nada con `/SOLOLEER`. Los relojes no se leen (nouveau no tiene
«clk» para GM20x). Del ACPI (servicio.c), los objetos de energía de cada
puerto del bus 0 y de su hijo de _ADR 0 (_PR0, _PR3, _PS0, _PS3, _DSM, _ON,
_OFF: solo si existen) y, para leer, _PSC y el _STA del recurso de _PR0: con
el enlace caído y el recurso apagado, «la gráfica NVIDIA está apagada por
Optimus». No se enciende nunca (ni _PS0 ni _ON): tras D3cold la tarjeta vuelve
sin BAR ni configuración y habría que reentrenar el enlace y rehacerla, que es
cosa de su controlador; y en el GL553VD de verdad la GTX 1050 ya se leía (21→41
°C) porque en Hispa-Pentium nadie la apaga. En INFORME.TXT, «GRÁFICAS
(NVIDIA)»: cada GPU con la mínima, media y máxima de la carga, la de antes y
la de enfriando, «caliente sin trabajar» (65 °C o más en reposo) o «le llega
el calor del procesador» (15 °C o más de subida), y cada puerto; en el
resultado, «GRÁFICA EN PELIGRO» desde 90 °C y «NO RESPONDE» si deja de
contestar o hay una tarjeta puesta que no enlaza. Prueba en el anfitrión:
`termo/pruebas/nvidia_prueba.c` (fichas de mentira del GT80 y del GL553VD).

**Varias pruebas en el mismo arranque (1.1.1, 25/11/2026, rama `termo-pantalla`,
marca «(TERMO 1.1.1)»).** Carlos, en el ASUS GL553VD de verdad (Calentar 5 min
enchufado → Rendimiento → RAM rápida → Calentar con la batería, sin apagar):
«después de finalizar una prueba, al comenzar otra se queda el resultado de la
primera en pantalla». La causa: el cuadro del resultado se pintaba con
`fase == F_RESULTADO`, y esa fase solo la cambiaba Calentar; Rendimiento y la
RAM empezaban y acababan debajo del cuadro de la primera, sin decir nada en
él. Y el INFORME.TXT de las dos de Calentar salía mezclado: lo contado
(la batería con el cargador, el voltaje, los frenos por fases, los vatios de
RAPL, los parones, los SMI, los Machine Check) era de todo el arranque, así que
decía a la vez «Batería: 83 %, sin enchufar» y «con el cargador puesto, la
batería no ha bajado (del 92 %)», y la POTENCIA era la media de las dos. El
arreglo: cada prueba (Calentar enchufado / con batería, Rendimiento, Memoria
RAM, y los Discos cuando acaban de leerse solos) es una ficha (`struct hecha`:
la hora, el nombre, su veredicto en una línea y su sección del informe,
guardada tal cual al acabar en `archivo[]`). Al empezar Calentar se ponen a 0
las cuentas «durante la prueba» (`reinicia_durante`) y, al acabar, las de por
fases (`reinicia_despues`, con `po_nueva_prueba` en potencia.c), así que el
reposo de la siguiente es el de después de esta. En la pantalla: la franja de
abajo enseña la que está en marcha («CALENTANDO», «ENFRIANDO» o «EN MARCHA,
prueba N: Rendimiento/Memoria RAM: ...»), y al acabar cualquiera sale su
resultado con la lista de todas las del arranque (hora, nombre y veredicto en
una línea; la del cuadro, en negrita y con «>»: nunca solo el color); P la
vuelve a enseñar. Calentar ya no empieza con Rendimiento en marcha (se
falseaban las dos). En INFORME.TXT: «PRUEBAS DE ESTE ARRANQUE» (el índice),
la sección de cada una en orden («PRUEBA N DE ESTE ARRANQUE: ...», con su
alimentación, la carga usada, sus sensores, frenos, POTENCIA, alimentación,
parones, la batería en esa prueba y su resultado; la de Rendimiento con su
RENDIMIE.TXT y la de la RAM con su RAM.TXT de esa vez), «COMPARACIÓN DE LAS
PRUEBAS DE ESFUERZO» si hay dos o más de Calentar (alimentación, máxima,
subida, vatios del paquete, MHz, % frenado, vatios de la batería; y la frase
«enchufado frente a con la batería»), lo del equipo al escribirlo y un
RESULTADO con una línea por prueba. El .LOG sigue siendo uno por arranque, con
una línea «PRUEBA» al empezar y al acabar cada una (y RAM.TXT, RENDIMIE.TXT y
DISCOS.LOG, como antes). De paso: la tabla de sensores salía con «38s» delante
(`%-38.38s`: la biblioteca de `comprim/base.c` no sabía de precisiones; ahora
`%.Ns` y `%.*s` sí, y la columna se rellena por letras UTF-8), y lo de
ARRANQUE.TXT en CP437 («l\xA1nea») se pasa a UTF-8; y `termo/hacer.sh` mira las instrucciones de después del
Pentium desde `salto` (con más BSS, la cabecera HPU3 salía como un `cmovo`). La carga sigue siendo x87
(ligera: en el i5-7300HQ, 17 W de un PL1 de 45 W) y el informe lo dice; una
carga fuerte (SSE2/AVX) pide tocar la carga de los AP del núcleo
(`termo.cas`) y el guardado del estado SSE: va aparte. Pruebas: la 8b de la
parte termo (`termo_varias`): Calentar y Rendimiento en el mismo arranque (tres
capturas leídas con `mira_captura.py`, el puerto serie «termo: pantalla:
cuadro ...», el INFORME.TXT y el .LOG) y, con la batería de mentira, Calentar
sin enchufar y enchufado (cada una con lo suyo y la tabla que las compara).

**La carga fuerte y el SSE del núcleo (1.2, base 0.8.12, 25/11/2026, rama
`termo-fuerte`, marcas «(TERMO-FUERTE)» y «(TERMO 1.2)»).** Para ver si la
fuente o el cargador frenan (el MSI GT80 Titan 2QD: i7 Haswell, dos GTX 970M y
un cargador de 330 W, que se congela y no tiene fuerza para Windows) hay que
llegar a PL1 y PL2; la ligera (x87: una cadena de `fsqrt`, y en la hija raíz
y seno) dejó el ASUS GL553VD (i5-7300HQ, PL1 45 W) en 17,2 W.

- *El núcleo* (`tareas.cas`): `prepara_sse` (al arrancar, desde
  `prepara_tareas`) mira CPUID (con la bandera ID de EFLAGS); con FXSAVE
  enciende CR4.OSFXSR (bit 9) y, con SSE, OSXMMEXCPT (bit 10), y hace la
  plantilla limpia (`fninit`, `fxsave`, MXCSR = 1F80h, lo demás a 0).
  `Tareas.sse` dice lo encendido (1 FXSAVE, 2 SSE, 4 SSE2); la 224 con EBX =
  8 lo da a los programas (con 100h: un núcleo de antes da 0). Al cambiar de
  tarea (`cambia_coma`, desde `cambiar`): si la del procesador es de otra, se
  guarda en su ficha (`fxsave` en `fx_zona`, 512 octetos alineados a 16 por
  ficha; sin FXSAVE, `fnsave` en `x87`) y, si la que entra la ha usado, se
  pone la suya (`fxrstor`/`frstor`); si no, la limpia, y CR0.TS para que la
  excepción 7 (`sin_x87`) se la dé al usarla. Se eligió guardar siempre (no
  «perezoso», como la 0.8.3): con lo perezoso los registros de un programa
  se quedan en el procesador mientras corre otro, y eso se puede leer por
  ejecución especulativa (LazyFP, CVE-2018-3665); lo que cuesta (un `fxsave`
  y un `fxrstor` de 512 octetos, unos cientos de ciclos) solo lo pagan los
  cambios en que hay coma flotante de por medio, a 100 Hz. Los procesadores
  del núcleo no se cambian de procesador (los demás solo hacen la carga del
  Termómetro o la prueba de la RAM, fuera de las tareas): no hace falta más.
  Las instrucciones, como `db` (ENSAMB32 y `ensambla.py` siguen dando lo
  mismo que NASM). Una excepción de SSE sin enmascarar (la 19) acaba el
  programa como cualquier otra. **AVX, para después**: pide XSAVE/XRSTOR,
  CR4.OSXSAVE, XCR0 (x87, SSE y AVX) y una zona por tarea del tamaño que diga
  CPUID 0Dh (más de 832 octetos), y la carga fuerte con `vfmadd` (Haswell en
  adelante: el doble de vatios que con SSE2).
- *Los demás procesadores* (`termo.cas`): con ECX bit 1 en la 224 (EBX = 1)
  el trampolín (+44Ch = 1) hace la fuerte si el procesador tiene FXSAVE y
  SSE2: enciende la caché (CR0.CD y NW a 0, como cualquier sistema con sus
  procesadores; tras INIT se quedan como los dejó la BIOS: **la ligera los
  deja así**, como hasta ahora, y el informe avisa si alguno llegó con la
  caché apagada), el x87 (EM a 0; MP y NE), CR4.OSFXSR y OSXMMEXCPT, MXCSR,
  y siete cadenas de `x := x * a + c` (`mulpd` con un operando del bloque de
  1344 octetos de +A00h, `addpd` con XMM7), dos dobles por registro: las dos
  unidades de coma flotante ocupadas casi siempre, desde la caché L1. Con a
  entre 1 - 2^-14 y 1 - 2^-17 y c = 2^-13, x se queda entre 2 y 16: ni
  desbordes ni subnormales. Una vuelta (40.000 pasadas de 12 trozos) tarda
  como una de la ligera, así que el latido, el 19Ch y el vigía de 10 s van
  igual. En la tabla (EBX = 4): el cuarto número, la carga pedida; de cada
  procesador, en +28, su CR0 al llegar, con el bit 31 si hace la fuerte.
- *El Termómetro* (`termo.c`): la tecla F y el botón «Carga: ligera (F)» /
  «Carga: fuerte (F)» (marcado con la fuerte; solo si el núcleo ha encendido
  el SSE2), «cargafuerte» en la línea del cargador (o `/FUERTE`) para
  empezar en fuerte; la hija es `TERMO.BIN /CARGA=s /FUERTE` (`fuerte_vuelta`:
  lo mismo, con un bloque de 16 K, y cada vuelta mira que sus XMM siguen en
  lo que dan las cuentas: si no, «MAL» por el puerto serie). La prueba se
  llama «Calentar fuerte (...)»; el .LOG («EMPIEZA ... carga fuerte (SSE2)»),
  la línea del resultado («; carga fuerte (SSE2)» o «ligera (x87)»), la
  «Carga usada: FUERTE, SSE2 ...» de su sección de INFORME.TXT y la tabla que
  compara (avisa si una es ligera y otra fuerte) lo dicen. La parada de
  seguridad (el límite menos 10 °C, 95 °C sin límite; la misma para las
  gráficas) no cambia: se mira cada segundo, y la prueba la comprueba con la
  fuerte.
- *Más de la 1.2* (el ASUS GL553VD de verdad, con la 1.1.1). **La
  alimentación** de cada Calentar se decide con todas las lecturas de la
  carga (cada 2 s: _PSR y, si no lo dice, _BST), no con la primera: lo que
  ha sido la mayor parte del tiempo; «no se sabe» solo sin ninguna lectura;
  si ha habido de las dos, cuánto de cada; y la prueba se renombra con lo
  que ha sido (lo dice el .LOG). **Calentar espera a ACPI**: sin la primera
  lectura (la batería y las zonas: el ASUS recién arrancado daba «no se
  sabe» y la zona «sin dato» en el reposo), espera hasta 15 s y lo dice en
  la franja. **«Enviar a Carlos» (E)**: la tecla, también en la línea de
  abajo y en la ayuda; un cartel en letras («ENVIANDO A CARLOS...» con
  «Enviando... (archivo 3 de 9: ...)», «ENVIADO A CARLOS» o «NO ENVIADO»,
  con el motivo en llano —sin red, el DNS, no se puede conectar, el
  certificado, la hora, la memoria no reconocida (403), el tope del día
  (429)— y qué hacer, y que los archivos siguen en X:\TERMO para el FTP)
  hasta la siguiente tecla; y «Enviado a Carlos: sí/NO, ...» en el .LOG y en
  INFORME.TXT. Un servidor con el que no se llega a conectar con el primer
  archivo no se reintenta (antes, cuatro veces con esperas y 30 s cada una:
  minutos); hispados.es va antes que actualiza.hispados.es (que no tiene
  HTTPS), también con el ENVIO.INI de las memorias de antes.
- *Pruebas*: en la parte del Navegador (`XMM.BIN`, `navega/prueba_xmm.c`):
  tres programas a la vez, cada uno con sus XMM, su MXCSR (cada uno con su
  redondeo) y su x87, durmiendo entre medias, limpios al empezar, y unas
  cuentas con `mulpd` que dan lo mismo durmiendo que sin dormir; con
  `-cpu pentium`, el x87 con `fnsave` y «sin SSE2». En la parte termo: 8c
  (`termo_fuerte`: «cargafuerte», F, la fuerte en la hija y en los otros 3,
  la parada de seguridad a 91 °C, el INFORME y lo que corre), 8d
  (`termo_alimentacion`, con «acpitarde», solo de las pruebas: ACPI sin mirar
  los primeros 15 s) y en la 4 (`termo_enviar`): sin red, el primer servidor
  que no contesta, 403 y 429. `TERMO_SOLO="fuerte alimentacion enviar"` hace
  solo esas.
- *En QEMU*: no hay RAPL (ni con KVM, en QEMU 8.2): se mide lo que corre.
  En el VPS (AMD EPYC-Milan, KVM, `-cpu host -smp 4`, con otras pruebas a
  la vez): la fuerte da unos 2,9-3,4 GFLOPS en la hija (que comparte su
  procesador con el Termómetro) y 10,6-11,8 GFLOPS entre los otros 3; la
  parada de seguridad salta igual a los 63-69 s. Los vatios, en el ASUS y en
  el MSI de verdad (POTENCIA, RAPL).

**El ritmo de la carga y el envío (1.2.1, 26/11/2026, rama `termo-121`,
marca «(TERMO 1.2.1)»).** En el ASUS GL553VD de verdad, con la 1.2 sobre la
0.8.12 (y con la ligera: Carlos no había pulsado F), el contador de la
pantalla iba de 4 en 4 s, las líneas DATOS salían cada 2 a 6 s («Ratos de
2 s: 102 en carga» en 5 min, 201 en 10 min con la fuerte) y el núcleo llegó a
parar la carga porque el Termómetro no preguntaba en 6 s. El .LOG lo decía:
«leer y apuntar ha tardado 8100 ms: ... escribir en la memoria 7600 ms ...
303 órdenes» (25 ms por orden; con la 1.1, el mismo ASUS y la misma memoria,
de 1,6 a 5 ms). Cada línea del .LOG y del .CSV era abrir, añadir y cerrar
(con SYNCHRONIZE CACHE), y en el mismo segundo que la pantalla y la parada de
seguridad, después de ellas no: delante. En QEMU con la memoria rápida no se
ve; con la memoria USB a 40 órdenes por segundo (`throttling.iops-total=40`,
25 ms cada una, como la del ASUS), KVM, `-smp 4` y la fuerte, la 1.2 da
segundos de hasta 6,0 s y líneas DATOS a 1, 2 y 3 s. Por qué cada orden es
más lenta en el ASUS con la 0.8.12 que con la 0.8.11 no se ha podido ver en
QEMU: lo único nuevo del arranque es el Bluetooth (BT.BIN, el Intel 8087:0A2A
en el mismo xHCI); el AVISO de cada parón dice ahora también cuánto ha
estado el procesador sin nadie (para la próxima medida en el ASUS).

- *Lo del .LOG y el .CSV, de una vez*: `log_escribe` y `csv_linea` lo juntan
  en la memoria (48 K y 16 K) y `vuelca_diferido` lo escribe al final de
  cada segundo, después de leer los sensores, mirar la parada de seguridad y
  pintar la pantalla (que ahora se pinta dentro del segundo, antes de
  escribir). Si una tanda tarda 0,5 s o más, la siguiente espera 4 veces lo
  que tardó (10 s como mucho). Se escribe ya al cerrar, antes del INFORME.TXT
  y antes de «Enviar a Carlos». Si se va la luz, se pierde lo del último
  segundo (o el de esa espera). La pantalla que se guarda (INFORME.BMP, F12:
  32 K por segundo) espera a que acabe la carga.
- *La carga, de fondo* (el núcleo de esta rama, para la memoria del
  Termómetro y la próxima base): `Tareas.de_fondo`; `cambiar` elige la
  primera lista que no sea de fondo (`sacar_lista`) y la de fondo solo si no
  hay otra. La hija (`TERMO.BIN /CARGA`) lo pide con la 224, EBX = 9 (da
  200h); la 224 con EBX = 8 da 200h más si el núcleo lo sabe hacer. Así el
  Termómetro, la memoria USB, la red, ACPI.BIN y el escritorio no esperan los
  10 ms de la hija cada vez, y la hija hace más (en QEMU, de 280 a 576
  vueltas de la fuerte por segundo; en la 8c, 6,3 GFLOPS la hija y 22 los
  otros 3, frente a los 2,9-3,4 de la 1.2: antes se llevaba la mitad el
  Termómetro por turnos). Con la 0.8.12, la 224 con 9 no hace nada y todo va por turnos,
  como antes (el paquete termo 1.2.1 sigue pidiendo la base 0.8.12).
- *El ritmo, medido*: cada segundo (la pantalla y la parada de seguridad, que
  se mira en cada uno), cada pintada y cada lectura de 2 s, con su media, la
  más lenta y cuántas pasan de 1,5 s (3 s las lecturas): «termo: ritmo de la
  carga: ...» por el puerto serie y «Ritmo durante la carga: ...» en la
  sección de la prueba de INFORME.TXT.
- *Las lecturas de RAPL* (`potencia.c`, `po_lecturas`): cuántas en la carga,
  cuántas tarde (más de 3 s) y cuántas **perdidas**: si entre dos pasa más de
  lo que tarda el contador de 32 bits del paquete en dar la vuelta a la
  potencia más alta que puede haber (PL2, o el doble de lo visto, 30 W como
  poco: con 61 µJ, unos 48 min a 90 W), la resta ya no vale: ese rato no se
  cuenta en los vatios y se dice (por el puerto serie y en INFORME.TXT:
  «NINGUNA PERDIDA» u «OJO: N PERDIDAS»). Y el tiempo entre lecturas, sin
  desbordar con un rato muy largo (la cuenta en µs pasaba de 64 bits).
- *«Carga: LIGERA (pulse F para la fuerte)» / «Carga: FUERTE (pulse F para la
  ligera)»*, en grande, encima de los botones, antes de Calentar (y por el
  puerto serie, «termo: en pantalla: ...»). Y en el menú de arranque de la
  memoria, «Termometro con carga FUERTE» (por la BIOS y por UEFI:
  «cargafuerte» en la línea del cargador).
- *«Enviar a Carlos»*: el ASUS dijo «NO ENVIADO: el certificado del servidor
  no vale (el certificado del servidor no vale (el certificado es de otro
  sitio, no de actualiza.hispados.es))»: el motivo repetido y solo el del
  último servidor (actualiza.hispados.es, que no tiene HTTPS); lo de
  hispados.es, el primero, no se supo. Desde QEMU, con la memoria del
  Termómetro y la red de usuario, contra el hispados.es de verdad (la cadena
  ECDSA de Let's Encrypt de hoy: hispados.es <- YE1 <- Root YE cruzada por X2
  <- X2 cruzada por X1), TLS.BIN (20 autoridades, con Root YE) da «la cadena
  comprobada» y el receptor, 403 (el testigo de prueba no está dado de alta).
  Ahora: cada servidor con su motivo («en hispados.es: ...; en
  actualiza.hispados.es: ...»), sin repetir el texto; un servidor sin manera
  (el certificado, la hora, sin TLS.BIN) no se vuelve a probar y, si el otro
  falla por otra cosa, se vuelve al primero (hasta 4 intentos con cada uno);
  un 403, 429, 413, 415 o 400 sin «ERROR ...» (el de nginx) tampoco se repite.
  La línea de un archivo que no ha ido («...: no se ha podido enviar: ... no
  vale (...)») ya no la toma el Termómetro por el final (miraba «no vale» a
  secas; ahora «de ENVIO.INI no vale»). Y sin IP pero con enlace (RED.BIN
  pidiendo la IP: el ASUS, con el cable y la luz verde) dice «sin red todavía:
  hay cable (o Wi-Fi o el móvil), pero aún no hay dirección IP», no «no hay
  cable». En QEMU (e1000 y RTL8139, KVM, `-smp 4`, la fuerte), con el cable
  enchufado a los 15 s de la carga, la IP llega en 0,4-0,9 s, con la 1.2 y
  con la 1.2.1; lo del ASUS (8 min sin IP en la primera prueba, la segunda
  bien) no se ha reproducido: para la próxima, X:\RED.LOG y X:\BT.LOG.
- *Pruebas* (la parte termo): 8e (`termo_ritmo`, con KVM y `-smp 4`): la
  fuerte, la ligera y la fuerte con la memoria lenta (40 órdenes por
  segundo): cada segundo en 2,5 s como mucho y como mucho 2 de más de 1,5 s,
  las lecturas en 4 s, la carga de fondo y con sus vueltas, las líneas DATOS
  de 2 en 2 s (3 como mucho), «Carga: FUERTE/LIGERA» en pantalla, el menú de
  arranque y el INFORME.TXT; en la 4 (`termo_enviar`), el HTTPS de prueba con
  una cadena como la de Let's Encrypt (`tls_delante.py` con `TLS_CADENA=le`:
  la hoja P-256 <- YE1 P-384 <- Root YE cruzada por X2 <- X2 cruzada por X1
  RSA; el ancla, Root YE) y los dos servidores mal, cada uno con su motivo; y
  `potencia_prueba.c`, la lectura tan tarde que el contador ha podido dar la
  vuelta. Medido (QEMU, KVM, `-smp 4`, la fuerte, la memoria a 40 órdenes
  por segundo): con la 1.2, segundos de hasta 6,03 s y líneas DATOS a 1, 2 y
  3 s; con la 1.2.1, el segundo más lento 1,31 s, la pantalla 1,49 s, las
  lecturas 2,03 s, ninguno de más de 1,5 s y las líneas DATOS siempre de 2
  en 2 s. Con la memoria rápida: 1,00 s, 1,09 s y 2,00 s.

## 14 quinvicies. El Asistente de compatibilidad (COMPAT.BIN, rama compat)

*22/11/2026, la rama `compat`; aprobado por Carlos el 22/11. Todo lo cambiado
fuera de `castel/nucleo32/compat/` lleva la marca «(COMPAT)».*

| | |
|---|---|
| ![La ventana: el juego de mentira, agrupado por DLL](pentium/compat/ventana.png) | ![El consentimiento: exactamente lo que se manda](pentium/compat/consentimiento.png) |
| ![Los componentes de Microsoft](pentium/compat/componentes.png) | ![El aviso de la bandeja tras poner un win32 nuevo](pentium/compat/aviso.png) |

**Qué hace.** Dice qué le falta a un programa de Windows para correr con
WIN32.BIN, sin ponerlo en marcha, y lo dice claro: por programa, «Está todo» o
«Faltan N», agrupado por DLL y con para qué sirve cada una («WINMM.DLL: el
sonido, la música MIDI, el CD de música y el reloj fino»), y aparte lo que no
hace falta: el instalador y el desinstalador, el servidor dedicado, Glide de
3dfx, los actualizadores, lo de Steam, las DLL opcionales (A3D, EAX, IMM32...).
Se abre desde el menú Inicio (Herramientas), desde Mi equipo (botón derecho
en un `.EXE` > «Comprobar compatibilidad»), con `COMPAT ruta`  y con el botón
«Comprobar compatibilidad» del aviso de WIN32 cuando no puede seguir con un
programa (`COMPAT /FALLO`). El paquete: **`compat` 1.0** (tipo `herramientas`; necesita
`base >= 0.8.4, win32 >= 1.0`).

### Cómo está hecho

En **C portable con la biblioteca común de la oficina** (`oficina/comun`: la
ventana, los cuadros, las letras DejaVu), como Pluma 2: lo de cada sistema en
`compat/plat.h` (`plat_pentium.c`; `plat_anfitrion.c` en Linux, para las
pruebas y para Hispa-64). Las piezas:

| Archivo | Qué hace |
|---|---|
| `comprueba.c` | corre `WIN32 COMPRUEBA /MAQUINA "ruta"` con la salida a un archivo (la llamada 27, redirigir; 10 y 11, lanzar y esperar sin parar la ventana); un WIN32 de antes dice «/MAQUINA: no se encuentra» y sigue con lo de siempre, y se lee igual; mide cada archivo y saca su SHA-256 (a trozos: un `.EXE` de 100 MB no tiene que caber en la memoria) |
| `informe.c` | lee las dos salidas de COMPRUEBA (la de las personas y la `/MAQUINA`, abajo) |
| `saber.c` | las DLL de Windows (unas 100: tema, para qué sirve, si es opcional y lo que hay que saber) y los archivos que no hacen falta (por su nombre: `SETUP*.EXE`, `UNINS0*.EXE`, `HLDS.EXE`, `*DEDICATED*`, `GLIDE*.DLL`, `*UPDATE*.EXE`, `STEAM*`...) |
| `vista.c` | el resultado en renglones (para la ventana y para la Consola) |
| `historia.c` | lo comprobado de cada usuario, en su carpeta (`\USUARIOS\<USUARIO>\COMPAT`): `PROGRAMA.LST` (la ruta, el nombre, la versión de win32, cuántas faltan) y `P<número>.TXT` (lo que faltaba) |
| `revisa.c` | «avisar cuando ya esté» (abajo) |
| `enviar.c`, `http.c` | el informe y el envío por HTTPS (TLS.BIN) |
| `redist.c`, `cab.c`, `lzx.c`, `pe.c`, `sha256.c` | los componentes de Microsoft: la lista, bajar, la suma, la licencia, el CAB (sin comprimir, MSZIP con miniz y **LZX escrito aquí**), las DLL por su nombre de exportación |
| `ventana.c`, `principal.c` | la ventana y las órdenes |

**En la Consola**, lo mismo: `COMPAT /ORDEN comprueba RUTA` (y `informe`,
`envia RUTA /ACEPTO`, `lista`, `olvida`, `revisa [/FORZAR]`, `componentes`,
`baja ID`, `licencia ID`, `pon ID /ACEPTO`, `saca ARCHIVO ID CARPETA`, `cab
ARCHIVO [NOMBRE DESTINO]`).

### El informe (con permiso, cada vez)

«Enviar informe a Hispa-DOS...» vuelve a comprobar (con las sumas) y enseña
**exactamente** lo que va, renglón a renglón, con una casilla «He leído lo que
se manda y quiero mandarlo» (hasta marcarla, «Enviar» está apagado). Va esto y
nada más:

```
HISPA-COMPAT 1
hispa-pentium=0.8.7
win32=1.2
asistente=1.0
archivos=4
archivo=JUEGO.EXE<TAB>1536<TAB><sha256><TAB>ventanas<TAB>6<TAB>si
archivo=SETUP.EXE<TAB>1536<TAB><sha256><TAB>ventanas<TAB>2<TAB>instalador
falta=JUEGO.EXE<TAB>WINMM.DLL<TAB>mixerOpen
faltadll=JUEGO.EXE<TAB>PRUEBAC.DLL<TAB>5
fin
```

El nombre de cada archivo **sin su carpeta** (nunca una ruta: ahí podría ir el
nombre de quien lo usa) y solo con letras, cifras y `. _ -`; ni el nombre de
la carpeta del programa, ni nada de lo de dentro de los archivos. Por HTTPS
al receptor (`\HISPA\COMPAT\COMPAT.INI`: `https://actualiza.hispados.es/compat/informe.php`
y, si no, `https://hispados.es/compat/informe.php`), con el **testigo** del
equipo: 32 octetos al azar del núcleo (la llamada 210) hechos la primera vez,
en `COMPAT\TESTIGO.TXT` de la carpeta del usuario; el servidor solo guarda su
SHA-256.

**El receptor** (`tools/compat-subida/`, sin desplegar; las órdenes, en su
`INSTALAR.txt`): el mismo diseño que el de «Enviar a Carlos» del Termómetro
(un POST multipart, «OK ...» o «ERROR motivo», un pool de PHP-FPM con usuario
propio, los datos fuera de la web con 0600 y un cron de root que los pasa al
FTP). Lo distinto: el Asistente es para cualquiera, así que el testigo se
aprende la primera vez que llega, con topes (5 equipos nuevos al día por IP y
300 en total; 20 informes y 2 MB al día por equipo; 3000 y 100 MB entre
todos; 240 KB por informe); se mira la forma del informe renglón a renglón (lo
que no casa, fuera: una ruta, PHP disfrazado...); de la IP no se guarda nada
(nginx con `access_log off`; para el tope, un resumen con sal del día). El
cron (`compat-mover.sh`) lo pasa a `/root/FTP/HispaDOS/Compatibilidad/<AAAAMMDD>/`
y rehace el **resumen acumulado** (`compat-resumen.py`: `resumen.csv` y
`resumen.json`): por cada función (o DLL entera) que falta, en cuántos
programas distintos (cada programa una vez, con su último informe: lo que ya
se ha hecho deja de contar cuando llegan informes con el win32 nuevo), cuántos
de partes que no hacen falta, en cuántos informes y unos ejemplos. Así se sabe
qué hacer antes en WIN32.

### Avisar cuando ya esté

`COMPAT /REVISA`: si la versión de win32 (`\HISPA\PAQUETES\WIN32.PQI`) no es
la de cuando se comprobó cada programa de la lista del usuario, se vuelve a
comprobar solo y, si algo ha cambiado, una **ventanita abajo a la derecha**
(como la de las actualizaciones; se va sola a los 45 s): «Half-Life: ya no
falta nada; pruébelo de nuevo.» o «Half-Life: ahora faltan 12 (antes 142).»,
con «Verlo» (abre el Asistente con las novedades arriba) y «Ahora no»; sin
escritorio, en la Consola. Queda también en `COMPAT\AVISOS.TXT`. Lo lanzan:

- **PAQUETES**, al acabar de instalar si en lo instalado iba win32
  (`upaquete.cas`, una línea «(COMPAT)»: `lanzar_suelto("\\COMPAT.BIN", "/REVISA")`);
- **ACTUALIZ /BANDEJA**, al arrancar el escritorio (`uactual.cas`, otra
  línea): así cada usuario se entera en su sesión. Si no ha cambiado nada, no
  dice nada; si COMPAT.BIN no está, la llamada da error y ya.

### Los componentes de Microsoft (al estilo de winetricks)

«Componentes de Microsoft...»: los que muchos programas de antes instalan y
que Microsoft deja redistribuir. **No van en el paquete ni en el repositorio**:
`\HISPA\COMPAT\REDIST.LST` dice solo dónde están (`download.microsoft.com`),
lo que miden y su SHA-256; los baja quien los usa, se comprueba la suma, se
enseña **la licencia que traen dentro** (la de Visual C++ 2008 y 2010, en
español: `eula.3082.txt`, `3082\eula.rtf`; la de 2005, en inglés, el recurso
`LICENSE` de su ejecutable) y, si se acepta, se sacan **solo sus DLL** a
`\WIN32` (en el **modo administrador**, que pregunta el núcleo: `\WIN32` es de
la zona protegida). Nunca se pisa una DLL que ya está (las de win32, como
MSVCRT.DLL, son nuestras).

Por dentro son ejecutables que se extraen solos con un **CAB en LZX:21**
dentro y, en ese, otro CAB (`vc_red.cab`) o un `.MSI` con varios CAB (2005),
donde las DLL llevan nombres de Windows Installer (`F_CENTRAL_msvcr100_x86`):
se reconocen por el nombre de su directorio de exportaciones. El LZX
(`compat/lzx.c`) está escrito aquí, de la descripción pública del formato;
con los tres paquetes de verdad (bajados una vez, fuera del repositorio) da
las DLL con su suma PE (`CheckSum`) buena, todas.

**Cuáles valen** (investigado el 22/11/2026; las URL, vivas con `curl -I`; las
sumas, medidas: Microsoft no publica el SHA-256 y su ETag no lo es):

| Componente | Lo que se pone | Con WIN32 |
|---|---|---|
| **Visual C++ 2010 SP1** (8.993.744 octetos) | MSVCR100, MSVCP100, MFC100, MFC100U, ATL100, VCOMP100 | no tira de nada de dentro de NT; a MSVCR100 le faltan con win32 1.3 20 funciones de KERNEL32 (`EncodePointer` y `DecodePointer`, que llama al arrancar; las listas S de Interlocked; las colas de temporizadores...): se piden a win32-hl |
| **Visual C++ 2008 SP1** (4.483.040) | MSVCR90, MSVCP90, MFC90, MFC90U, ATL90, VCOMP90 | a MSVCR90 le faltan 7, ninguna de las que llama al arrancar; MSVCP90, nada. Comprueba si la cargan con un manifiesto (`FindActCtxSectionStringW`, por GetProcAddress: el R6034), pero solo si esa función existe: como en Windows 2000, sin ella no mira |
| **Visual C++ 2005 SP1** (2.710.520) | MSVCR80, MSVCP80, MFC80, MFC80U, ATL80, VCOMP | igual que la 2008 (le faltan 6) |

Y por qué los demás no: **MSVCM80/90 y MFCM80/90/100** piden .NET
(MSCOREE.DLL); **Visual C++ 6** (MFC42, MSVCP60) ya no está en
`download.microsoft.com` (404); **Visual Basic 6** (`vbrun60.exe`, que sí
está) necesita OLE de verdad (MSVBVM60 pide 73 funciones de OLE32 y su
OLEAUT32, el registro de clases): cuando WIN32 lo tenga; **DirectX de junio de
2010** (100 MB): D3DX9 sirve con Direct3D 9, que aún no hay; XAudio2 y XACT
son COM; XInput pide SETUPAPI y lo de los aparatos; X3DAudio sola no sirve
sin XAudio2; **MSXML 4 y 6**, ya no están en esas URL.

### Con WIN32 (win32 1.3, de la rama win32-hl)

1. **`WIN32 COMPRUEBA "ruta" /MAQUINA`** (docs/pentium/WIN32.md): una línea
   por hecho, con tabuladores: `PROGRAMA`, `ARCHIVO` (ruta, tipo, tamaño,
   SHA-256), `NOHAY`, `USA`, `FALTA`, `FALTADLL`, `RESUMEN` y, al final,
   `TOTAL`. El Asistente la pide siempre y la lee (`informe.c`): las rutas
   enteras, y el tamaño y la suma de cada archivo, que ya no tiene que medir
   él. Un WIN32 de antes dice «/MAQUINA: no se encuentra» y escribe lo de las
   personas: también se lee (la reserva).
2. **El botón «Comprobar compatibilidad»** del aviso de WIN32 cuando un
   programa no puede seguir (una función que llama y no hay, una DLL que no
   está) lanza `COMPAT.BIN /FALLO <ruta del .EXE>`, sin decir qué: el
   Asistente lo saca de lo último que WIN32 apuntó de ese programa en
   `WIN32.LOG` («LLAMA A UNA QUE FALTA: DLL!función» o «no se encuentra
   NOHAY.DLL»), lo pone arriba y comprueba la carpeta del programa. El cuadro
   es el de WIN32 (el Asistente no saca otro).

Para la próxima versión de win32 (apuntado):

1. **No exportar `FindActCtxSectionStringW`** (ni las de los contextos de
   activación) hasta que de verdad los haya: MSVCR80 y MSVCR90 la buscan por
   GetProcAddress y, si está y dice que no, acaban con el R6034.
2. Lo que les falta a las bibliotecas de Visual C++ (por si se quieren
   poner): a **MSVCR100**, `EncodePointer`, `DecodePointer` (las dos al
   arrancar), `FindFirstFileExW`, `CreateProcessW`,
   `InterlockedPushEntrySList`, `InterlockedPopEntrySList`,
   `InterlockedFlushSList`, `QueryDepthSList`, `CreateTimerQueue`,
   `CreateTimerQueueTimer`, `DeleteTimerQueueTimer`, `OutputDebugStringW`,
   `FreeLibraryAndExitThread`, `GetThreadTimes`, `GetTimeFormatW`,
   `GetDateFormatW`, `HeapQueryInformation`, `HeapWalk`, `PeekNamedPipe`,
   `CreatePipe`; a **MSVCP100**, `EncodePointer` y
   `DecodePointer`; a **MSVCR90**, `GetSystemWindowsDirectoryW`,
   `GetSystemDirectoryW`, `GetLongPathNameW`, `CreateProcessW`, `HeapWalk`,
   `PeekNamedPipe`, `CreatePipe` (a MSVCR80, las mismas menos la primera).

### Las pruebas (la parte 49, `SOLO=compat`, `castel/pruebas_compat.sh`)

Sin nada de Microsoft ni de ningún juego: un **juego de mentira**
(`compat/pruebas/haz_juego.py`: PE de 386 que no hacen nada, con las
importaciones justas: su programa, su DLL, una DLL que no hay —la trae un
win32 «nuevo» de prueba—, Glide, A3D, un `SETUP.EXE` y un `HLDS.EXE`), un
**WIN32 COMPRUEBA de mentira** para Linux (`falso_win32.py`, con lo que tiene
WIN32 sacado de sus fuentes, y sus dos salidas), un **redistribuible de
mentira** (un ejecutable con un CAB MSZIP que lleva la licencia y otro CAB
con las DLL con nombres de Windows Installer) servido por `php -S` como si
fuera `download.microsoft.com`, un **LZX hecho aquí** (`haz_lzx.py`: bloques
literales, alineados y sin comprimir —uno de largo impar—, uno que pasa de un
trozo de 32 K al siguiente, las tres repetidas, los códigos 17, 18 y 19 del
pre-árbol y la traducción E8) y el receptor con `php -S` detrás de un HTTPS de
prueba (`tls_delante.py`, el del Termómetro; su raíz en `\RAICES`):

1. En Linux (ASan y UBSan): lo agrupado, el informe (sin rutas, con las sumas
   de verdad), mandarlo, lo que el receptor no deja, el cron y el resumen, el
   aviso al cambiar win32, el redistribuible (la suma, la licencia, sin
   `/ACEPTO` nada, sin administrador nada, con él las DLL octeto a octeto) y
   el LZX octeto a octeto.
2. En QEMU, la Consola, con el WIN32.BIN de verdad: comprobar, el informe, el
   envío por HTTPS (TLS 1.2) al receptor de prueba, los componentes (con «S» al
   modo administrador: la DLL en `\WIN32`, octeto a octeto) y **PAQUETES
   ACTUALIZA** con un catálogo de prueba firmado con una clave de prueba que
   trae el win32 «nuevo»: el gancho lanza `COMPAT /REVISA` y avisa.
3. En QEMU, el escritorio (1024 x 600): la ventana, el consentimiento y el
   envío, los componentes y la licencia, el aviso de la bandeja tras PAQUETES
   ACTUALIZA y la ventana de `/FALLO`. Las capturas, en
   [pentium/compat](pentium/compat/) (`COMPAT_CAPTURAS=docs/pentium/compat`).

**28 bien, 0 mal** (22/11, con win32 1.3 y su `/MAQUINA`).

### Lo que falta

Poner las
versiones nuevas de los paquetes `equipo` (Mi equipo, el menú del `.EXE`) y
`paquetes` (los ganchos de PAQUETES y de ACTUALIZ /BANDEJA) para que lleguen;
el testigo es de cada usuario de cada equipo (no hay sitio del equipo en la
zona protegida para el Asistente sin tocar `permisos.cas`); nombres largos en
la lista (el núcleo crea 8+3); el nombre «bonito» del programa (hoy, el de su
carpeta); el resto de componentes cuando WIN32 tenga OLE de verdad y
Direct3D 9.

## 14 sexvicies. El touchpad (rama touchpad, «(TOUCHPAD)»)

*22/11/2026.* Pedido de Carlos: el touchpad del **HP Mini 5103** lleva dibujada
a la derecha una línea para usarla como **rueda**, y Hispa-Pentium no la
aprovechaba (el touchpad iba como un ratón PS/2, relativo y sin rueda). Ahora
los **Synaptics** (los de casi todos los portátiles de 2005 a 2015: el HP Mini y
el Toshiba NB250, firmware 7.2) van en **modo absoluto** y el núcleo hace de sus
paquetes el ratón, con el borde derecho para desplazar.

**Detectarlo** (`raton.cas`, al encender el ratón PS/2, antes del IntelliMouse):

- **Synaptics**: la «llamada especial» (E6 y cuatro E8 con el argumento de dos
  en dos bits, los altos primero) y E9; si el segundo octeto es **47h**, es un
  Synaptics. Luego se pregunta el modelo (03h), las capacidades (02h), las
  extendidas (09h y 0Ch, si las dice) y, si las tiene, las medidas máximas y
  mínimas (0Dh y 0Fh), como Linux. Al **registro del arranque** (y, con
  «registro», a `ARRANQUE.TXT`, que el escritorio guarda otra vez al poner el
  ratón): `ratón: Touchpad Synaptics 7.2 (PS/2): modelo ..., capacidades ...,
  extendidas ..., 0C ...; varios dedos: sí; palma: sí; clickpad: no; botón del
  medio: no` y `ratón: el touchpad mide de 1472 a 5472 de ancho y de 1408 a
  4448 de alto`. Así sabremos qué lleva cada portátil de Carlos.
- Con firmware 4 o más y capacidades extendidas, el **modo**: absoluto, 80
  paquetes por segundo, con W y sin los gestos del touchpad (el byte de modo
  C5h: la llamada especial y F3 14h), y F4. No se comprueba con la pregunta 01h
  (desde el firmware 7.5 da el número de placa); si no se ha puesto, sus
  paquetes no tienen la forma del modo absoluto y vuelve solo al relativo.
- Si no es Synaptics: **Elantech** (E6 tres veces y E9: 3C 03 C8) o **ALPS**
  (E8 00, E6 tres veces y E9: 00 00 0A/64; y lo mismo con E7: 33, 53, 60, 63 o
  73 en el primero). Solo se dice (`ratón: touchpad ALPS (PS/2; E6: ..., E7:
  ...): va como un ratón`): su modo absoluto (hay ocho protocolos de ALPS)
  queda para cuando haya uno en el taller. Un ratón de verdad no puede dar
  esas respuestas (el bit 3 de su estado es siempre 0, y tras E7 lleva el
  10h de la escala 2:1). Lo que no se queda en modo absoluto vuelve a estar
  como de fábrica (F6: las preguntas cambian la resolución) y sigue como
  antes: el **IntelliMouse** (200, 100 y 80) para la rueda de un ratón PS/2.
- En el **Administrador de dispositivos**, «Touchpad Synaptics 7.2» (SYN0002,
  `touchpad.cas`) en lugar de «Ratón PS/2», con lo que lleva.

**El analizador** (`touchpad.cas`, puro: no toca el equipo, y así se prueba en
Linux con corre32). `raton.cas` le da cada octeto de la IRQ 12 y, desde el
pulso del escritorio (100 veces por segundo, `tp_pulso`), el reloj; recoge lo
movido, los cambios de botones y la rueda:

| | Cómo |
|---|---|
| Los octetos, en su sitio | el primero de cada paquete, `10xx0xxx`; el cuarto, `11xx0xxx`. Si no, se tira lo que había y ese puede ser otro principio; más de 50 ms a medias, se empieza de nuevo; con **60 octetos malos seguidos**, perdido: el núcleo pone el modo 0 (relativo), F6 y F4, lo apunta y sigue como ratón (nada se queda pulsado) |
| El dedo | toca con Z ≥ 30, se suelta con Z < 25; sin paquetes 200 ms, se ha ido |
| Mover | lo movido por el dedo, de unidades a puntos (el ancho entero, unos 600 despacio), con **aceleración suave** (de 1 a 3 veces según lo deprisa), por la velocidad del touchpad y luego la del ratón (Panel de control) |
| Tocar para hacer clic | un toque de 180 ms como mucho y quieto: el botón se pulsa y, si no se vuelve a tocar en 180 ms, se suelta; tocar otra vez enseguida, el **doble clic**; tocar y, sin levantar, mover, **arrastrar**; con dos dedos, el **derecho**; con tres, el del medio |
| **El borde derecho** | el dedo que empieza en el 8 % derecho del ancho (5, 8, 12 o 16 %: Panel) y sube o baja da **pasos de rueda**, tantos como recorre (un paso, 1/20 del alto: de arriba abajo, unos 20), con los renglones por paso del Panel; un toque ahí es un clic |
| El borde de abajo | lo mismo, a los lados (quitado de salida: ver abajo) |
| Dos dedos | si el touchpad lo dice (W = 0 con «varios dedos»): desplazar, arriba y abajo o a los lados (lo primero que sale manda hasta levantarlos); un dedo que mueve y luego otro pasa a desplazar sin salto de la flecha |
| La palma | W ≥ 11 o Z ≥ 200: ese toque ni mueve ni hace clic |
| Al escribir | un toque que empieza menos de 0,5 s después de una tecla no hace nada (en los que van como ratón, ni se mueve ni pulsa) |
| Las medidas | lo que se ve más allá de lo que dijo el touchpad amplía el ancho y el alto (y el borde va con ellos) |
| Botones | los de verdad; en un clickpad, el click de todo el touchpad (abajo a la derecha, el derecho); el del medio; los de arriba y abajo de los antiguos, un paso de rueda |

**A los lados** no hay suceso propio: va como `EV_RUEDA` con **Mayús** (lo que
el Navegador entiende como desplazar a los lados; hacia arriba, a la
izquierda) y el bit nuevo `RUEDA_LADOS` (8000h en «c», `ventanas.cas`), para
que un programa los distinga más adelante. Los que no miran Mayús (el Bloc)
desplazarían arriba y abajo: por eso el borde de abajo sale quitado.

**Panel de control › Ratón › Touchpad** (`upanel.cas`, solo si hay uno; las
claves 23 a 31 de la llamada 174, `preferencias.cas` y `panelaj.cas`, en
`PANEL.INI`):

| Clave | | Valores (lo de siempre) | En PANEL.INI |
|---|---|---|---|
| 23 | tocar para hacer clic | 0 o 1 (1) | `touchpad_toque` |
| 24 | el borde derecho | 0 o 1 (1) | `touchpad_borde` |
| 25 | el borde de abajo | 0 o 1 (0) | `touchpad_borde_abajo` |
| 26 | dos dedos | 0 o 1 (1) | `touchpad_dos_dedos` |
| 27 | velocidad | 1 a 10 (5; el Panel da 2, 3, 5, 7 y 9) | `touchpad_velocidad` |
| 28 | quieto tras una tecla | centésimas (50; 0: no) | `touchpad_escribir` |
| 29 | el ancho del borde | 4 a 20 % (8) | `touchpad_zona` |
| 30 | (solo leer) el touchpad | 0 ninguno, 1 Synaptics, 2 Synaptics como ratón, 3 ALPS, 4 Elantech | — |
| 31 | (cualquiera) grabar | N segundos (1 a 60); 0, guardar `TOUCHPAD.TXT`; al leer, los que quedan; 1000 + octeto, inyectar (con `tp_simulado`) | — |

| ![Panel de control › Ratón, con la sección Touchpad](pentium/panel/touchpad.png) |
|---|

Uno que va como ratón (ALPS, Elantech, o un Synaptics sin modo absoluto) solo
tiene «Quieto mientras se escribe».

**RATON.BIN** (`uraton.cas`, en la base, `\HISPA`): `RATON` dice qué touchpad
hay y cómo está puesto; **`RATON /TOUCHPAD [s]`** graba lo que llega por la IRQ
12 durante s segundos (10; hasta 60) y lo deja en **`TOUCHPAD.TXT`** en la raíz
de la unidad del sistema (la memoria USB: `X:\TOUCHPAD.TXT`): lo que se sabe del
touchpad y cada paquete con su tic (`@123 o 80 24 3C C0 5E 9A`), para que
Carlos lo mande si algo no va. **`RATON /ANALIZA archivo`** pasa un archivo así
(o uno hecho a mano) por `touchpad.cas` y dice lo que sale: sirve en Linux con
corre32 y para mirar lo que mande. **`RATON /INYECTA archivo [/TRAS s]`** (con
**`tp_simulado`** en la línea del cargador: un Synaptics de mentira, con
varios dedos) le manda los octetos al núcleo como si llegaran: así se prueba en
QEMU, que no tiene touchpad.

**Probarlo**: `SOLO=touchpad castel/pruebas.sh` (la parte 50,
`castel/pruebas_touchpad.sh`):

1. Con corre32, 38 casos de `nucleo32/tpsintetico.py` (paquetes Synaptics
   hechos a mano): mover, la aceleración, la velocidad, tocar (y quitado),
   doble toque, arrastrar, uno largo, dos y tres dedos, el borde derecho
   abajo y arriba, el límite de la zona y la zona al 15 %, quitado, un toque en
   el borde, el borde de abajo, dos dedos (arriba y abajo, a los lados, de uno
   a dos, sin «varios dedos», quitado), la palma por W y por Z, al escribir,
   los botones, un botón con el dedo, el clickpad (y su esquina derecha),
   octetos de más, un cuarto octeto malo, medio paquete, perdido, las medidas
   que se aprenden y un dedo que se va sin su último paquete.
2. En QEMU, el ratón PS/2 de siempre: sigue con su rueda (IntelliMouse) tras
   las preguntas, no se toma por un touchpad, `RATON` lo dice, `RATON /TOUCHPAD
   3` graba y guarda (y `/ANALIZA` lo lee) y la rueda sigue moviendo la Consola.
3. En QEMU con `tp_simulado`: `RATON /INYECTA` con el borde derecho de arriba
   abajo baja el Bloc de notas 16 pasos (la línea 049 arriba), dos dedos hacia
   arriba lo suben 9 (la 022) y un toque encima de «Archivo» abre el menú; y el
   Panel de control › Ratón con la sección, cambiada y guardada en PANEL.INI.

En el PC de Albinyana (23/11): `touchpad` 113/0, `panel` 108/0, `rueda` 70/0,
`menu` 94/0, `programas` 92/0, `pantalla` 98/0, `dispositivos` 85/0, `castel32`
67/0 y `06` sin fallos (lo de la 9 cuenta ahora 44 módulos, con RATON.BIN). De
camino se arregló una carrera del Panel: tras elegir el tapiz (o el dock) se
repintaba antes de que el escritorio lo pusiera y enseñaba el de antes; ahora
la 174 da lo pedido mientras tanto (`preferencias.cas`).

**Lo que no se ha podido probar aquí**: un Synaptics de verdad (QEMU no lo
tiene). Lo probará Carlos en el HP Mini 5103 (y el Toshiba NB250):
`/root/FTP/HispaDOS/Pruebas/Pendientes/HP-Mini-5103/Touchpad/`. Si algo va
mal, lo primero es `ARRANQUE.TXT` (lo que ha dicho el touchpad) y `RATON
/TOUCHPAD` (lo que manda).
## 14 septemvicies. Los punteros del ratón (rama punteros, «(PUNTEROS)»)

*22/11/2026. Lo pidió Carlos («es más estética»): Configuración › Ratón,
cambiar el color, la forma y el tamaño del puntero; y luego, una mano con el
dedo índice como puntero normal (hacia arriba y en diagonal) y los punteros
en espejo para los zurdos. Todo lo cambiado lleva la marca «(PUNTEROS)».*

| | |
|---|---|
| ![Las 13 formas de la «Clásica» a 1x y a 3x, sobre claro y sobre oscuro](pentium/punteros/clasica.png) | ![Los seis juegos: Clásica, Moderna, Gruesa, Retro, Mano y Mano en diagonal](pentium/punteros/juegos.png) |
| ![Los once colores, con su nombre](pentium/punteros/colores.png) | ![Para zurdos: la flecha y la mano en espejo; la «I» y la cruz, iguales](pentium/punteros/zurdos.png) |
| ![Panel de control › Ratón › Puntero, con la vista previa](pentium/punteros/panel.png) | ![Localizar el puntero al pulsar Control: los anillos que se cierran](pentium/punteros/localizar.png) |

### Las formas

Hasta la 0.8.8 había una flecha (y las cuatro de cambiar el tamaño en los
bordes, de 1x): Pintura 2 dibujaba una flecha doble junto a la del ratón
porque el sistema no tenía otra. Ahora el núcleo tiene **13 formas**
(`cursores.cas`):

| | forma | quién la pone |
|---|---|---|
| 0 | la flecha | lo de siempre |
| 1-4 | cambiar el tamaño: de lado a lado, de arriba abajo y las dos diagonales | el núcleo, solo, en los bordes y las esquinas de una ventana que se puede estirar |
| 5 | la espera (el reloj de arena, o un círculo que da vueltas en «Moderna» y en las manos), **animada** | un programa que trabaja sin atender |
| 6 | la flecha con la espera | el núcleo, al abrir un programa, hasta que hace su ventana (o 3 s) |
| 7 | el texto (la «I») | el Bloc de notas sobre el texto; Pluma sobre la página; Correo sobre los campos y el texto; Pintura con la herramienta Texto; el Navegador en un campo |
| 8 | la mano (un enlace) | el Navegador sobre un enlace |
| 9 | mover (las cuatro flechas) | el núcleo, al mover una ventana desde su menú (Alt+Espacio › Mover) |
| 10 | la cruz de precisión | Pintura sobre el lienzo |
| 11 | prohibido | el Navegador (lo que no se puede soltar) |
| 12 | la ayuda (la flecha con «?») | el Navegador (`cursor: help`) |

Cada forma es un **dibujo vectorial propio** (polígonos, discos, anillos y
trazos redondos, en décimas de punto, con el punto activo en (0, 0)): no se
copia de Windows ni de macOS. Para pintarla se mide, en cada punto de la
pantalla, la distancia con signo a la silueta (en 64 avos de punto): lo que
queda a menos de medio punto de la orilla se suaviza, lo que está a más de
un borde de ella es relleno, y la «tinta» de dentro (las rayas entre los
dedos, la arena del reloj, los puntos que corren) va del color del borde.
Así cada tamaño sale **nítido** (no es la de 1x ampliada a bloques), y las
de siempre (la flecha y las cuatro dobles de la «Clásica» a 1x) siguen
siendo **las de antes, punto a punto**. Lo medido se guarda en una caché de
24 imágenes (forma, juego, tamaño, espejo y cuadro de la animación).

**Los juegos** (Panel › Ratón › Puntero › Forma), todos propios:

- **Clásica**: la flecha de siempre, con su cola.
- **Moderna**: una punta sin cola, con la base hacia dentro; la espera, un
  círculo.
- **Gruesa**: la clásica un 25 % más grande y con el borde doble (2 puntos a
  1x): para ver mal.
- **Retro (1990)**: lados rectos y **sin suavizar** (los puntos enteros).
- **Mano (el dedo hacia arriba)** y **Mano (el dedo en diagonal)**: el
  puntero normal es una mano con el índice apuntando, **con el punto activo
  en la punta del dedo**; en diagonal, arriba a la izquierda, como una
  flecha. En estos dos juegos la mano del **enlace no es la misma**: es la
  mano hacia arriba con un **destello** (tres rayitas junto a la punta), para
  que se note al pasar por un enlace.

**Los tamaños**: normal (1x), grande (1,5x), muy grande (2x) y enorme (3x).
El borde crece con el tamaño (es la misma silueta).

**Los colores**, cada uno con su nombre escrito en el Panel (no solo el
color: el daltonismo): blanco con borde negro (el de siempre), negro con
borde blanco, **invertido** (el contrario de lo de debajo; en un gris
medio, donde el contrario se parecería mucho, blanco o negro; y el borde, el
contrario del relleno), amarillo, verde lima, rojo, azul, naranja, rosa,
morado y cian, cada uno con el borde (negro o blanco) que más se distingue
de él: se ve sobre claro y sobre oscuro.

**Para zurdos** (Panel › Ratón › Puntero, «Para zurdos: en espejo»; y al
marcar «Para zurdos» de los botones en Ratón se marca también, y se puede
quitar): la flecha, la mano, la ayuda y la flecha con la espera, **en
espejo** (apuntan arriba a la derecha y el punto activo sigue en la punta;
el «?» y la espera van al otro lado, sin espejo: se leen igual); la «I», la
cruz, mover, las dobles y prohibido no cambian.

**El rastro** (opcional): por donde ha pasado en la última décima de
segundo, el mismo puntero cada vez más transparente. **Localizar al pulsar
Control** (opcional): Control pulsado y suelto, solo (sin otra tecla, ni un
clic, ni la rueda), dos anillos (blanco con borde oscuro) que se cierran
sobre el puntero en 0,6 s.

### Sin parpadeo y sin restos

Antes, `ventanas.cas` borraba la flecha (copiaba lo de debajo desde el
doble búfer) y la pintaba otra vez en la pantalla: entre una cosa y otra, un
instante sin flecha. Ahora lo que va encima de la pantalla (el puntero, el
rastro y los anillos) son **piezas**: cuando cambian (se mueve, cambia de
forma, de tamaño o de color, un cuadro de la animación) o se recompone algo
debajo, se pinta en una **baldosa** de 128 x 128 lo del doble búfer con las
piezas encima, y de ahí a la pantalla: cada punto se escribe **una sola vez
y ya con lo que tiene que tener**. Donde estaban y donde están, juntos si se
tocan; lo recompuesto que no toca las piezas, tal cual. Así no parpadea al
moverse ni al cambiar de forma, y un puntero grande que tapa más no deja
restos (lo comprueba la parte 51: después de moverlo deprisa por encima de
las zonas y los bordes, la pantalla, igual punto a punto). Vale para todas
las medidas de la pantalla y para las de 24 y 16 bits (la baldosa va al
lienzo de la pantalla y `volcar()` la pasa).

**Los juegos y lo que va a pantalla completa** (OpenGL, DirectX): manda el
juego. `ShowCursor` (WIN32, `flecha_escondida`) esconde todas las piezas
(también el rastro y los anillos) mientras su ventana es la activa. **La
consola de texto** (también la pintada en la pantalla del firmware por
UEFI) no tiene puntero: no aplica.

### Para los programas: la llamada 177

| EBX | lo que hace |
|---|---|
| 0 | la forma sobre lo de dentro de la ventana ECX (suya): EDX, la forma. Vale hasta que se pida otra |
| 1 | una **zona** de la ventana ECX con su forma: EDX apunta a una `Zona` (x, y, ancho, alto y forma; 20 octetos). La última que se pide es la que vale; la misma zona otra vez, cambia su forma; con ancho 0 se quitan todas. Hasta 16 por ventana. El núcleo la pone sin esperar al programa |
| 2 | los ajustes, a la `Ajustes_puntero` de ECX (24 octetos: juego, tamaño, color, rastro, localizar, espejo) |
| 3 | cambiarlos: solo el Panel de control (su sello) o el modo administrador; se ponen al momento y se guardan |
| 4 | pintar un puntero en un mapa de puntos del programa (la vista previa del Panel): EDX, un `Pinta_puntero` |
| 5 | la forma que se ve ahora |

En Castel, `ppuntero.cas` («modelo usuario»: `puntero_de_ventana`,
`zona_de_puntero`, `ajustes_puntero`, `poner_ajustes_puntero`,
`pinta_puntero`); en C, la oficina (`so_puntero` y `so_puntero_zona` en
`oficina/comun/so.h`: Pluma, Cuentas, Pintura...), Correo
(`so_puntero_zona`) y el Navegador (`v_puntero`, la `set_pointer` de
NetSurf). **Cómo usarla** en un programa nuevo:

- Sobre lo que se escribe, `P_TEXTO` con una **zona** (el núcleo la pone
  enseguida, aunque el programa esté ocupado): el Bloc la rehace cada vez
  que mide la ventana (`medidas()`), Correo cada vez que pinta.
- Lo que depende de dónde está el ratón dentro de algo dibujado por el
  programa (un enlace, un asa), con la forma de la ventana al recibir
  `EV_RATÓN_MUEVE` (y la flecha al salir): Pintura y Pluma, después de cada
  suceso del ratón; el Navegador, cuando NetSurf la pide.
- Mientras trabaja sin atender, `P_ESPERA` (y luego la de antes).
- Los bordes que cambian el tamaño de la ventana ya los pone el núcleo; un
  programa no los pide.

**Lo que se dice por el puerto serie** (las pruebas): `puntero: forma 7 (el
texto)` cada vez que cambia; `puntero: localizado (Control)`; `puntero:
juego 0, tamaño 0, color 0, rastro 0, localizar 0, zurdo 0` al arrancar o al
entrar un usuario, y con «(del Panel)» al cambiarlo.

### Dónde se guarda

En `PUNTERO.INI`, **por usuario**: en sus ajustes
(`\USUARIOS\CARLOS\AJUSTES\PUNTERO.INI`) o, sin usuarios, en `\HISPA`
(sin instalar, en la raíz de la memoria). Solo lo escribe el núcleo (la zona
protegida). Se lee al arrancar y al entrar cada usuario:

```
juego=4
tamano=1
color=3
rastro=0
localizar=1
zurdo=0
```

### El Panel de control › Ratón › Puntero

En Ratón, abajo, «Puntero: forma, color y tamaño...» (o `PANEL /PUNTERO`)
abre la página (`panelpun.cas`, aparte de `upanel.cas` para no cruzarse con
la sección «Touchpad» de la otra rama): Forma, Tamaño y Color (listas con su
nombre), las casillas del rastro, localizar con Control y para zurdos, y la
**vista previa** en el propio cuadro: la flecha, la «I», la mano, la
espera, la doble en diagonal y la ayuda, sobre claro y sobre oscuro (las
pinta el núcleo, la llamada 177, con lo elegido). Todo se pone al momento.

### Probarlo

`SOLO=punteros castel/pruebas.sh` (la parte 51, `castel/pruebas_punteros.sh`
y `nucleo32/mira_punteros.py`): el puntero de verdad, en QEMU, es lo que
cambia entre dos capturas (con él y con él lejos). A 800 x 600, la flecha
de siempre punto a punto, la «I» sobre el texto del Bloc, las cuatro dobles
en los bordes de su ventana y la flecha con la espera al abrirlo. A 1280 x
720, `PUNTEST.BIN` (`upuntest.cas`: 13 columnas, cada una con su forma, en
claro y en oscuro) con nueve `PUNTERO.INI`: las 13, distintas, a 1x y a 3x
(tres veces más altas, nítidas y no ampliadas a bloques); Moderna, Gruesa,
Retro (sin medios tonos), invertido (el contrario del fondo), Mano (la del
enlace, distinta), Mano en diagonal; los colores con su borde; para zurdos,
en espejo (y la «I» y la cruz, iguales); los anillos de Control, el rastro;
y **sin restos** tras moverlo deprisa, con el puntero normal y el enorme. Y
el Panel con el teclado: los once colores uno a uno (el puntero de verdad,
de ese color, en claro y en oscuro), el tamaño enorme, para zurdos;
`PUNTERO.INI` y al arrancar otra vez. Pintura (`pintura/pruebas/ventana.sh`)
comprueba que sobre el asa sale la doble en diagonal y sobre el lienzo la
cruz (en Linux, `so_anfitrion.c` dice la forma).

**Pasadas** (23/11/2026; PC de Albinyana, -j 2, y aquí): punteros 136/0,
06 168/0, panel 108/0, iconos 95/0, menu 95/0, rueda 71/0, programas 92/0,
pantalla 98/0, pintura 73/0, correo 189/0; bloc 119/0, pluma 79/0 y
navegador 98/0 aquí (en el PC faltan qpdf, poppler e ImageMagick: dan
fallos que no son de esto). En el Bloc, la captura de las pestañas (bl7)
aparta antes el ratón: la «I» tapaba su pie.

### Lo que falta

- La forma que pide un programa de Windows (`SetCursor`, `LoadCursor` con
  los IDC_ de siempre) y uno de Ventanas en HVPRUN: hoy, la flecha.
- Que Cuentas pida la cruz gruesa sobre las celdas y la Agenda la mano en
  sus enlaces (con la llamada 177 es una línea).
- Punteros de colores hechos por el usuario (un .CUR o un .ANI): por ahora,
  los seis juegos propios.

## 14 duodetricies. Los touchpads HID sobre I2C (rama pentium-i2chid, «(I2CHID)»)

*23/11/2026.* Los portátiles de 2015 en adelante (el ASUS GL553VD de Carlos,
Kaby Lake-H; el ThinkPad E14 Gen 5, Raptor Lake-U; los i3-1115G4, Tiger
Lake) no llevan el touchpad en el PS/2 sino en un bus **I2C** del PCH, con
el protocolo **HID sobre I2C** de Microsoft (1.0). Con Hispa-Pentium el
teclado (PS/2, del controlador embebido) iba y el touchpad no. Ahora va como
un ratón: mover, sus botones y, si el touchpad la da, la rueda. Son tres
piezas, como en Linux (`intel-lpss-pci`, `i2c-designware`, `i2c-hid-acpi`,
`hid-multitouch`; se ha mirado cómo lo hacen, sin copiar su código):

**1. La controladora** (`i2c.cas`). Las I2C de los PCH de Intel desde
Skylake son las de su «Low Power Subsystem» (LPSS), con el bloque I2C de
Synopsys **DesignWare** dentro:

- En el PCI son de Intel, **clase 1180h** (en algunos, 0C80h) y su modelo
  está en la tabla de `reloj_de`: series 100 (9D60-9D65, A160-A163) y 200
  (A2E0-A2E3), Apollo y Gemini Lake, Elkhart Lake, y Cannon, Comet, Ice,
  Jasper, Tiger, Alder, Raptor y Meteor Lake (xxE8-xxEB, xxC5-xxC6...). La
  misma clase la llevan otras cosas del PCH (el termómetro, A131 en el ASUS):
  **lo que no está en la tabla no se toca**.
- Primero, **encendida (PMCSR a D0)**: al salir de D3 sin «No_Soft_Reset»
  el aparato se reinicia y pierde sus registros base, así que antes de
  mirar o poner la zona (el registro dice «estaba en D3: a D0»).
- Su zona 0 (4 K). Si el firmware la pone por encima de los 4 GB (OVMF),
  `pci_memoria` la mueve debajo, como la del xHCI: «su zona estaba por
  encima de los 4 GB (...): movida a ...». **Si la deja sin poner (a 0)**,
  que es lo que hacen el Monovate 14.1 (Tiger Lake-UP3, AMI «ALASKA»
  TN29V2.17) y el ThinkPad E14 Gen 5 (Raptor Lake-U, TP-R2A 1.43) con sus
  I2C (el registro decía «sin zona de memoria: no se usa» en las cinco del
  Monovate, A0E8-A0EB y A0C5, y en las del E14, 51E8 y 51EA), `pci_memoria`
  **le da dirección** (`asigna_zona`, pci.cas, como el
  `pci_assign_unassigned_resources` de Linux) en el mismo hueco libre que
  usa para mover (fuera del mapa de memoria, de las zonas de los demás y de
  las ventanas de los puentes; primero entre y justo encima de las que ha
  repartido el firmware), y se apunta: «su zona 0 estaba sin poner (BAR
  00000004h, alta 0h): puesta en ...h (4 K)», y en el resumen del USB «pci:
  la zona del 00:15.0 (registro 10h: ...) estaba sin poner: puesta en ...;
  puestas, N». Si no se puede, el motivo y no se usa (y siempre el valor
  crudo del registro base). Con la orden PCI (memoria y bus); los registros «privados» de LPSS en 200h: **204h, el
  reinicio** (se suelta con 7), y 2FCh, que dice si es una I2C.
- `IC_COMP_TYPE` (FCh) tiene que decir **44570140h**; `IC_COMP_PARAM_1`,
  lo hondas que son sus colas.
- **El reloj** del bloque no se puede leer: el de la tabla de
  `intel-lpss-pci` de Linux, modelo a modelo: **120 MHz** en las series 100
  y 200, Comet Lake-V y **Tiger Lake-LP** (A0C5-A0C6, A0D8-A0D9, A0E8-A0EB:
  el Monovate); **216** en Cannon y Comet Lake; **133** en Broxton, Apollo y
  Gemini Lake, Ice, Jasper, Tiger Lake-H, **Alder y Raptor Lake** (51xx: el
  E14), Lakefield, Meteor y Arrow Lake; **100** en Elkhart Lake y los de
  después (Lunar, Panther, Wildcat y Nova Lake). (Antes se suponían 216 en
  todos los de Cannon Lake en adelante: en el Monovate, el bus habría ido a
  algo más de la mitad.) Los contadores del
  reloj SCL (`IC_SS_SCL_HCNT/LCNT` a 100 kHz, `IC_FS_SCL_HCNT/LCNT` a 400) y
  la retención de SDA salen de los métodos **SSCN y FMCN** de ACPI si la
  controladora los tiene; si no, se calculan de los tiempos de la norma I2C
  (alto 4,0 y 0,6 µs; bajo 4,7 y 1,3 µs; 300 ns de bajada).
- **Transferir**: maestro, 7 o 10 bits, una escritura y detrás una lectura
  con **repeated start** (`RESTART` en la primera lectura y `STOP` en la
  última orden de la cola), sin interrupciones de la controladora: se mira su
  estado, y las del procesador van tapadas durante la transferencia (que no
  se vacíe la cola a medias); nunca se piden más lecturas de las que caben
  en la cola de entrada. Lo que dice `IC_TX_ABRT_SOURCE` se traduce: nadie
  contesta (NACK de la dirección), no acepta un octeto, arbitraje perdido.

Al arrancar: `i2c: controladora 00:15.0 8086:A160 (Intel LPSS, zona en
DF42E000h, DesignWare 1.11*, colas de 64 y 64, reloj de 120 MHz supuesto)
en marcha`, o `i2c: no hay controladora I2C (Intel LPSS)`.

**2. ACPI** (`acpi/pentium/i2chid.c`, en ACPI.BIN). Qué hay en el bus y dónde
no lo dice el PCI sino la DSDT, y para eso ya estaba ACPI.BIN con ACPICA
(sección 11): en cuanto tiene el espacio de nombres (antes de la primera
lectura de la batería), busca los dispositivos con **_HID o _CID
«PNP0C50»** (o «ACPI0C50») y, de cada uno:

- su **_STA** y, si está presente, su **_INI** (ACPI.BIN, en el modo
  mínimo, no ejecuta los _INI; el de un touchpad suele decidir cuál es) y
  otra vez su _HID;
- su **_CRS**: el `I2cSerialBusV2` (la dirección, la velocidad, 7 o 10 bits y
  la ruta de su controladora) y la `GpioInt` (su interrupción: se apunta, aún
  no se usa). **Las DSDT de Intel solo dan la interrupción a quien no es
  Windows 8** (`If (OSYS < 0x07DC) Return (SBFI)`), y ACPI.BIN no se presenta
  como Windows (para no cambiar lo de la batería): si el _CRS no trae el
  I2cSerialBus, se leen los `ResourceTemplate` del propio dispositivo
  (`SBFB`, que su _INI ya ha puesto bien);
- su **_DSM** de HID sobre I2C (GUID 3CDFF6F7-4267-4555-AD05-B30A3D8938DE,
  revisión 1, función 1): **el registro del descriptor HID**;
- de la controladora (por la ruta del I2cSerialBus; **si esa ruta no
  existe** —las DSDT de Intel traen «NULL» en la plantilla y el _CRS solo
  la completa para Windows 8: el ThinkPad E14 Gen 5— o no se sabe qué
  aparato PCI es, **la de su padre**, como el `ACPI_COMPANION` de Linux: el
  touchpad cuelga de la suya, `\_SB.PC00.I2C0.TPD0`; en ACPI.TXT, «por NULL
  (no existe: la de su padre, \_SB_.PC00.I2C0, _ADR 00150000h)»): su **_ADR** (el
  aparato y la función del PCI; si no lo tiene, por su nombre: I2C0-3 son
  15.0-15.3, I2C4 19.2 e I2C5 19.1), **SSCN y FMCN**, y su _PS0 y el del
  touchpad (como hace Linux al encenderlos).

Lo apunta (`ACPI: I2C-HID: \_SB_.PCI0.I2C0.TPD0 ELAN1200 (_CID PNP0C50),
_STA Fh: I2cSerialBus 15h a 400000 Hz por \_SB.PCI0.I2C0, de su
ResourceTemplate (no del _CRS) (_ADR 00150000h), GpioInt ...; _DSM:
descriptor HID en 0001h`) y se lo da al núcleo con la **llamada 159** (solo
el servicio de ACPI; una ficha `pe_i2chid` / `Ficha_i2c` de 196 octetos por
dispositivo y una vacía al final). Los que su _STA dice que no están se
mandan también (detrás): con `OSYS` bajo hay DSDT que los esconden.

**3. HID sobre I2C** (`i2chid.cas`, con `hiddesc.cas`). Al llegar la ficha
vacía, una tarea del núcleo, por cada touchpad (primero los presentes):

1. pone su controladora a su velocidad (400 kHz como mucho);
2. lee el **descriptor HID** (30 octetos: se escribe el registro y se lee con
   repeated start) y lo comprueba (mide 30, versión 1.00, con registros).
   Si en la dirección y el registro que dice ACPI no hay nada, prueba los de
   siempre: 0001h y 0020h en la misma dirección, 15h/0001h (ELAN, FocalTech),
   2Ch/0020h y 20h/0020h (Synaptics);
3. **SET_POWER** (encendido) y **RESET**, y espera su contestación (un
   informe de largo 0) leyendo, hasta 1 s;
4. lee el **descriptor de informe** y lo analiza `hiddesc.cas` (el mismo de
   los ratones USB, que se ha sacado de `usbhid.cas` y ahora sabe más: Push y
   Pop, usos de 32 bits, X e Y en elementos distintos, la rueda, varios
   informes): el informe del **ratón** (X e Y relativos: todo touchpad de
   precisión lo lleva, y es lo que manda recién encendido), y el **modo de
   entrada** (Input Mode, 0D:52, una característica), que se pone a **0,
   ratón** con un SET_REPORT (Windows y Linux lo ponen a 3, los dedos);
5. y luego, cada 10 ms (y hasta cuatro seguidos si tenía guardados), **lee
   el registro de entrada** sin escribir antes, como manda la norma: dos
   octetos de largo y el informe. Largo 0 es que no había nada (la norma lo
   pide así para las interrupciones compartidas: por eso vale **leer sin la
   GpioInt**). Lo del ratón va a `raton.cas` como un ratón USB (y mientras
   se escribe, con lo de «Quieto mientras se escribe» del Panel, no se mueve).
   Si un touchpad da el mismo informe con movimiento una y otra vez (no lo
   debería hacer), se apunta y desde entonces solo cuenta lo que cambia.

El registro: `i2c-hid: touchpad \_SB_.PCI0.I2C0.TPD0 (ELAN1200, dirección
15h, 400 kHz; controladora 00:15.0, la dirección de su ResourceTemplate,
_DSM: 0001h)`, `i2c-hid:   el descriptor HID (15h, registro 0001h): bien:
04F3:xxxx, ...` (o «mal: ...» con sus 30 octetos), `RESET: contestado en
30 ms`, los octetos del descriptor de informe, `el ratón: informe 1, 2
botones, X e Y de 8 bits, rueda de 8 bits`, `el modo de entrada (informe 3)
a 0, ratón: bien` y `en marcha`; y al medio minuto, cuántos informes han
llegado. Todo eso va a `ARRANQUE.TXT` (con «registro»; al medio minuto se
guarda otra vez también si solo hay controladoras I2C) y lo de ACPI.BIN a
`ACPI.TXT`. Con **`sini2c`** en la línea del cargador, ni el núcleo ni
ACPI.BIN tocan nada de I2C. En el Administrador de dispositivos, la
controladora sale llevada por `i2c.cas`, con su velocidad y cuántos
touchpads cuelgan de ella.

**El ASUS GL553VD** (sus tablas de verdad, en `tests/acpi/asus-gl553vd/`,
sin la MSDM; desensambladas con `tools/amlver.py`, un desensamblador de AML
pequeño hecho para esto: no hay iasl). La única controladora I2C del PCI es
la **00:15.0 8086:A160** (I2C0; zona en DF42E000h). Su touchpad es
`\_SB.PCI0.I2C0.TPD0`, con `_CID "PNP0C50"` y `_HID "XXXX0000"`, que cambia
su **_INI** según lo que haya elegido la BIOS (`SDS0`, en la GNVS) y lo que
haya visto (los bits `ELAN` y `AWTP` de su CMOS, índice D2h por 72h/73h):

| SDS0 | La BIOS ha visto | _HID | Dirección | Registro del descriptor (_DSM) |
|---|---|---|---|---|
| 5 | ELAN | ELAN1200 | 15h | 0001h |
| 5 | FocalTech (AWTP) | FTE1200 | 15h | 0001h |
| 1 | — | SYNA2393 | 20h | 0020h |
| 2 | — | 06CB2846 | 20h | 0020h |
| 0 | — | (no está: _STA 0) | — | — |

Siempre a **400 kHz**, sin SSCN ni FMCN (los contadores se calculan para
120 MHz) y con su interrupción en una `GpioInt` de `\_SB.PCI0.GPI0`
(nivel, activa en bajo; el número de patilla lo pone su _INI con `GNUM
(GPDI)`). Su _CRS, a quien no es Windows 8, solo da la interrupción: por eso
se lee `SBFB`. La DSDT trae otro, `\_SB.PCI0.I2C1.TPL1` (en 4Ch), en una I2C1
que este equipo no tiene en el PCI. Lo más probable, por los ASUS de 2017,
es el **ELAN1200 en 15h**; cuál es de verdad lo dirá el registro del
arranque en el equipo.

**El ThinkPad E14 Gen 5** (Raptor Lake-U): el TrackPoint y sus botones van
por el PS/2 (y funcionan); el touchpad, `\_SB_.PC00.I2C0.TPD0` ELAN06C6 en
15h a 400 kHz (descriptor en 0001h, GpioInt 177), por I2C: sus controladoras
51E8 y 51EA estaban sin zona (a 0) y su I2cSerialBus dice «NULL» (las dos
cosas, arregladas el 23/11, arriba).

**El Monovate 14.1** (i3-1115G4, Tiger Lake-UP3): `\_SB_.PC00.I2C0.TPD1`
SYNA3602 en 2Ch a 400 kHz por `\_SB.PC00.I2C0` (_ADR 00150000h), descriptor
en 0020h, GpioInt 264; sus cinco I2C, sin zona (a 0): arreglado el 23/11.
El ASUS GL553VD (ELAN1200 en 15h por la 00:15.0 A160), **funciona en el
equipo** (se mueve y hace clic) y no cambia: su firmware sí le pone zona.

**El Monovate con la memoria v2 (24/11, para la 0.8.10)**: las controladoras
ya salen («su zona 0 estaba sin poner (BAR 00000004h, alta 0h): puesta en
80404000h») y el SYNA3602 de 2Ch contesta bien (0911:5288, descriptor de 475
octetos, RESET en 10 ms, el modo a ratón, «en marcha»), **pero la flecha no
se movía**: TPD0 y TPL1, con _STA 0 en la misma I2C0, caían en «se prueba
igual» con las direcciones de reserva, hallaban **el mismo aparato en 2Ch**
y lo arrancaban otra vez (tres «en marcha», cada uno con su RESET, que
deshace el modo del de antes, y tres lectores quitándose los informes). Y en
la I2C1 todos daban «otro mandaba en el bus» (aborto F801000h: arbitraje
perdido; sin resistencias de subida o con las patillas sin preparar, porque
nadie la usa). Desde la 0.8.10 (`i2chid.cas`): (1) uno con _STA 0 en una
controladora que ya tiene un touchpad en marcha solo prueba lo que dice ACPI,
sin las direcciones de reserva; (2) la misma pareja (controladora,
dirección) no se arranca nunca dos veces («es el mismo touchpad que ya está
en marcha»); (3) tras el primer «otro mandaba en el bus» en una controladora,
no se prueba nada más en ella y se dice una vez. Se prueba en QEMU con
`i2csim` en la línea del cargador (`i2c.cas` pone dos controladoras de
mentira: 00:15.0 con un touchpad HID en 2Ch y 00:15.1 con el bus perdido) y la
SSDT `monovate` de `tests/acpi/hazi2chid.py` (parte 52).

**Lo que falta**: la **GpioInt** (leer cada 10 ms gasta poco, pero el
informe llega hasta 10 ms tarde; para usarla hay que saber dónde está la
patilla en el controlador GPIO de cada PCH, como hace `pinctrl-intel` de
Linux); el **modo de los dedos** (Input Mode = 3: los contactos irían a
`touchpad.cas`, con tocar para hacer clic, el borde y dos dedos para
desplazar, como el Synaptics PS/2); las **pantallas táctiles** (también
PNP0C50, pero sin ratón: se dicen y no se usan); las controladoras I2C que
solo están en ACPI (Bay Trail y Cherry Trail, INT33C3/80860F41; AMD,
AMDI0010).

**Probarlo**: `SOLO=i2chid castel/pruebas.sh` (la parte 52,
`castel/pruebas_i2chid.sh`). QEMU no tiene ni controladora DesignWare ni
HID sobre I2C, así que:

1. con corre32, `HIDPRUEB.BIN` (`uhidprue.cas`) con los descriptores de
   informe de **siete touchpads y pantallas de verdad** (ELAN 04F3:300B,
   3045 y 313A; Synaptics 06CB:CE08 y 75DB; Dell XPS 9360; la pantalla táctil
   ELAN del XPS 9360; de las pruebas del núcleo Linux,
   `nucleo32/i2chid/reales.txt`) y con informes, descriptores HID y órdenes
   hechos a mano (`nucleo32/i2chid/sint.txt`);
2. con `build/acpi_sim -i2chid` (ACPICA en Linux, como en ACPI.BIN; la
   opción nueva `-m DIR VALOR` pone un octeto en la memoria, para las
   variables de la BIOS): la SSDT de prueba `tests/acpi/i2chid-qemu.aml`
   (hecha a mano por `tests/acpi/hazi2chid.py`: un ELAN con _CRS y _DSM, y
   un Synaptics ausente con el _CRS «de Intel»), las tablas del Toshiba (no
   tiene ninguno) y las del ASUS con cada elección de su BIOS;
3. en QEMU: sin controladora I2C, el arranque lo dice y sigue; con la SSDT
   de prueba (`-acpitable`), ACPI.BIN halla los dos touchpads y se los da al
   núcleo por la 159, que dice que no hay controladora; con `sini2c`, nada;
4. (23/11) las zonas sin poner y las altas, sin I2C en QEMU: en la línea
   del cargador, **`pci=cero`** pone a 0 la zona 0 de las controladoras USB
   (la del xHCI, de 64 bits; la del EHCI, de 32) antes de que las pida su
   driver, y **`pci=arriba`** sube la del xHCI por encima de los 4 GB (por la
   BIOS); `pci_memoria` tiene que darles dirección o bajarla y el teclado y el
   ratón USB tienen que ir. Y la SSDT «como la del E14»
   (`hazi2chid.py ... null`: «NULL» en el I2cSerialBus, un padre con _ADR y
   otro sin él, I2C3 = 15.3), con acpi_sim y en QEMU.

En el equipo, lo primero que mirar es `ARRANQUE.TXT` (las líneas `i2c:` e
`i2c-hid:`) y `ACPI.TXT` (las `ACPI: I2C-HID:`).

## 14 undetricies. El móvil por USB: el «Anclaje de USB» de Android (rama usb-movil, «(MÓVIL)», la 0.8.12)

*25/11/2026.* Para el **sábado 28/11** en el mercadillo: arrancar un portátil
viejo con la memoria del Termómetro, enchufar el móvil de Carlos (un **Xiaomi
Redmi Note 11**, Android/MIUI) por el cable USB y usar «Enviar a Carlos» sin
depender de la Wi-Fi (ni de la tarjeta de red) de cada portátil.

**En el móvil**: Ajustes › Conexión y compartir › **Anclaje de USB** (en
otros Android: Ajustes › Redes › Zona Wi-Fi y compartir conexión › Compartir
conexión por USB). El móvil se va del USB y vuelve con **otra cara**: casi
siempre **RNDIS** (la interfaz de control E0/01/03, EF/04/01 o 02/02/FF, y la
de datos CDC, 0Ah) y, en algunos, **CDC-NCM** (02/0D/00, con la de datos en su
variante 1). El móvil hace de router: da la IP por DHCP (192.168.42.x, u otra
red en los Android de ahora) y sale por sus datos o su Wi-Fi.

```
  RED.BIN (anillo 3)
     rmovil.cas  T_MOVIL: RNDIS (los mensajes y REMOTE_NDIS_PACKET_MSG) y NCM (NTB16)
        │  la llamada 101: 0 cómo está, 1 control, 2 enviar, 3 recibir (solo el servicio de red)
        ▼
  el núcleo
     usbmovil.cas  reconoce el móvil (solo esas clases), sus interfaces y extremos;
                   los búferes (16 K alineados); lanza RED.BIN si no está
     usb.cas       granel_abre/granel_pide/granel_mira: recibir a granel SIN esperar
     xhci.cas      el anillo del extremo (como las tuberías de interrupción, a otro búfer)
     ehci.cas      una tercera cola en la lista asíncrona (cabecera, trabajo y ésta),
                   con la alternancia en la cola
     uhci.cas      una tubería de la cadena con una fila de TD a granel (64 paquetes)
```

**Lo que hace el núcleo** (`usbmovil.cas`, «(MÓVIL)» en `usb.cas`,
`xhci.cas`, `ehci.cas`, `usbcal.cas`, `semilla.cas`, `red.cas`,
`usuario.cas` y `escritorio.cas`):

- **Solo un aparato de esas clases**: al enumerarlo (al arrancar o en
  caliente, por `usbcal.cas`) se mira si tiene la interfaz de control de
  RNDIS o de NCM y, detrás, una de datos con sus dos extremos a granel. Lo
  demás del USB no se toca; los adaptadores de red por USB (el RTL8153 por
  CDC-ECM, el que en un MacBook real dejaba sin teclado en Hispa-DOS) siguen
  sin usarse. `lee_configuración` apunta ahora también los extremos de la
  **variante 1** de una interfaz de datos CDC cuya variante 0 no tiene ninguno
  (la de NCM): así el xHCI los configura desde el principio.
- **En caliente**: el móvil se enchufa y, después, se activa el anclaje: el
  aparato de antes (MTP, cargar) se va y llega el nuevo. Cada móvil que llega
  es una **generación** nueva; RED.BIN la ve (cada cuarto de segundo) y lo pone
  en marcha otra vez; lo que pide con una generación vieja da `MV_NO_HAY`.
  Avisos: «Móvil conectado por USB: la red va por él» y «El móvil por USB se
  ha desconectado».
- **Si el servicio de red no está en marcha**, se pone (una tarea del núcleo,
  `lanza_red_movil`; con «sinred», no). Y el escritorio lo pone al arrancar si
  hay tarjeta PCI **o un móvil**.
- **Recibir sin esperar**: lo que se pide (16 K) llega mientras RED.BIN hace
  otra cosa; cuando lo recoge, se pide lo siguiente en el acto. En el xHCI es
  el anillo del extremo (`Xhci.tubo_pide_en`); en el EHCI, una cola propia en
  la lista asíncrona (`Ehci.asinc_*`; una por controladora), que sale de ella
  (con el timbre de avance) cuando el aparato se va. En la UHCI (el móvil en
  un USB 1.1, o lo de velocidad plena detrás de un EHCI con compañeras), una
  tubería de la cadena, como las de interrupción, con una fila de hasta 64
  TD a granel en una página propia (`Uhci.asinc_*`). (La primera prueba,
  recibiendo con `granel()` esperando 2 centésimas en la UHCI, dejaba el
  teclado USB de la misma controladora con una tecla pulsada: el cerrojo del
  USB, casi siempre ocupado.)
- **La llamada 101** (solo el servicio de red; `red.cas` mira que los punteros
  sean suyos): EBX = op + generación << 8; ECX, el puntero; EDX, cuántos.

| op | Qué | Da |
|---|---|---|
| 0 | cómo está, a ECX (16 palabras: generación, si está, clase 1 RNDIS / 2 NCM, fabricante y modelo, velocidad, controladora, el paquete de los dos extremos, las dos interfaces, la variante, si recibe sin esperar, recibidos, enviados, fallos, la clase de la de control) | la generación (0: no hay) |
| 1 | una petición de control al móvil: en ECX, pide, petición, valor, índice y n (hasta 1024), y detrás los datos | los octetos, o `MV_FALLO`/`MV_PARADA`/`MV_NO_HAY` |
| 2 | enviar los EDX octetos de ECX (hasta 16 K) a granel | los octetos |
| 3 | lo que haya llegado (una transferencia: uno o varios paquetes de RNDIS, o un NTB) a ECX (caben EDX) | los octetos; 0, aún nada |

**Lo que hace RED.BIN** (`rmovil.cas`, una tarjeta más: `T_MOVIL`):

- **RNDIS** (la norma pública de Microsoft, *Remote NDIS Specification*; el
  orden de los pasos, como `rndis_host.c` de Linux): los mensajes por
  SEND_ENCAPSULATED_COMMAND (21h/00h) y GET_ENCAPSULATED_RESPONSE (A1h/01h,
  hasta 40 veces, con un tic entre una y otra: si aún no está, el móvil dice
  STALL o da un octeto): **REMOTE_NDIS_INITIALIZE** (1.0, hasta 16 K de una
  vez), **QUERY** de `OID_802_3_PERMANENT_ADDRESS` (la MAC; si no,
  `OID_802_3_CURRENT_ADDRESS`), de `OID_GEN_MAXIMUM_FRAME_SIZE` (para el
  registro) y de `OID_GEN_MEDIA_CONNECT_STATUS`, y **SET** de
  `OID_GEN_CURRENT_PACKET_FILTER` a 2Dh (a mí, difusión, toda la
  multidifusión y promiscuo, como Linux). Las QUERY llevan un búfer de entrada
  a cero (como Linux: QEMU no quiere uno vacío). Cada trama va con su
  **REMOTE_NDIS_PACKET_MSG** de 44 octetos; las que llegan pueden venir varias
  en una transferencia (Android las junta, rellenas hasta 8): se parten; lo que
  no es un PACKET_MSG o está roto se tira (y se cuenta).
- **CDC-NCM** (la norma *Network Control Model* 1.0 del USB-IF; mirando
  `cdc_ncm.c`): GET_NTB_PARAMETERS (el divisor, el resto y la alineación de lo
  que sale), SET_NTB_INPUT_SIZE a 16 K si el móvil manda NTB más grandes, la
  MAC de la cadena **iMACAddress** del descriptor funcional de Ethernet,
  SET_INTERFACE de los datos a la variante 0 y a la 1, y
  SET_ETHERNET_PACKET_FILTER. Lo que llega: **NTB16** (la cabecera NTH16,
  sus NDP16 encadenados, «NCM0» o «NCM1», y los datagramas); lo que sale, un
  NTB16 por trama (el NDP16 en 12, el datagrama donde piden el divisor y el
  resto).
- Lo que sale y es un múltiplo del paquete del extremo lleva **un octeto de
  más** (a cero), para que acabe en un paquete corto (lo que hace Linux; el
  `f_ncm` de los Android lo sabe quitar).
- **La prioridad**: el cable de verdad (con enlace) > el móvil por USB > el
  Wi-Fi (con `Preferir=WIFI` en RED.INI, el Wi-Fi primero; con
  `Preferir=CABLE`, el cable o el móvil, sin el Wi-Fi). Si el cable pierde el
  enlace, la red pasa al móvil; si lo recupera, vuelve al cable.
- **Lo que se ve**: `IPCONFIG` dice `Tarjeta . . . : el móvil por USB
  (Android, RNDIS) (USB 2717:FF88)` y `Por . . . : el cable USB del móvil
  (Anclaje de USB)`; el icono de la red, al pulsarlo, «La red: por el móvil
  por USB (Android), con la IP ...»; la ventana del Wi-Fi, «la red va por el
  móvil por USB»; el bit 10 de la llamada 96 (`Red.por_movil`). Y todo lo que
  pasa, en `IPCONFIG /TODO` y en `RED.LOG` (con `Registro=SI`): `red: móvil
  por USB: RNDIS 1.0, medio 0, hasta 1580 octetos`, `... en marcha; MAC ...`,
  `la red va por el móvil por USB`; y en `ARRANQUE.TXT`, las líneas `usb:`
  del móvil (`usb: el móvil por USB (Android, RNDIS): aparato 2, 2717:FF88;
  interfaces 0 y 1 (clase E00103), extremos 81 y 01`).
- (De paso) el PING ya no dice `tiempo=4294961 ms`: cuando el 8253 ha vuelto
  a empezar y su tic aún no ha llegado, `ahora_us` va unos ms atrás (salía
  sobre todo con la red por USB).

**El Termómetro**: «Enviar a Carlos» espera a la red (`hay_red`, la llamada
97) y la usa: con la base y la red de la 0.8.12 en la memoria, el móvil vale
como un cable (si no hay servicio de red, el núcleo lo pone en marcha al
llegar el móvil). Lo único de `termo.c`/`envio.c`: el texto de «cómo
conectar» podría decir también «o el móvil por USB (Anclaje de USB)» (rama
termo-fuerte).

**Probarlo** (`castel/pruebas.sh`, parte 55: `SOLO=movil`; `pruebas_movil.sh`).
QEMU tiene `-device usb-net`, que da **RNDIS** en su primera configuración (la
que pone el núcleo: 02/02/FF y 0A, extremos 82 y 02) y CDC-ECM en la
segunda; es de velocidad plena:

```
QEMU_MAS="-device qemu-xhci,id=u -netdev user,id=n0 -device usb-net,netdev=n0,bus=u.0,mac=40:54:00:12:34:56" \
  ESCRIBE=1 DISCO=/tmp/d.img ARRANQUE=ordenes castel/nucleo32/probar.sh "" ":pausa 2" ipconfig "ping 10.0.2.2"
```

1. xHCI, el móvil enchufado al arrancar (y un teclado USB a la vez): RNDIS en
   marcha, DHCP (10.0.2.15), IPCONFIG, PING 3 de 3 y DESCARGAR de 400 K con el
   SHA-256 igual (en QEMU, unos 600 K/s).
2. EHCI con sus UHCI compañeras (el usb-net va a la UHCI): lo mismo, con un
   teclado USB en la misma UHCI que sigue tecleando bien.
3. En caliente: sin tarjeta; `device_add`: RED.BIN se pone en marcha solo,
   DHCP y PING; `device_del`: «se ha ido», sin tarjeta; otra vez con otra MAC
   (otra generación): otra IP y PING.
4. Cable (e1000) y móvil: el cable; `set_link` apagado: el móvil (PING va);
   encendido: el cable.
5. **NCM, con datos grabados** (QEMU no lo tiene): `UMOVILP.BIN`
   (`umovilp.cas`) parte y arma con `rmovil.cas` lo que hace
   `tests/movil_ncm.py`: NTB16 como los de `f_ncm` de Linux (el NDP16 al
   final), con el NDP16 delante, «NCM1», dos NDP encadenados, diez datagramas,
   uno roto, uno que se sale; RNDIS con tres paquetes juntos y rellenos; y lo
   que se arma (el NTB16 con divisor 4 y resto 0 o 2, el octeto de más).
6. **La cola asíncrona del EHCI** (el usb-net no la alcanza: es de velocidad
   plena): con `usbasinc` en la línea del cargador, `usbalm.cas` recibe lo de
   las memorias USB por ella: una memoria de alta velocidad en el EHCI, 300 K
   leídos y escritos, iguales, y fsck.fat.
7. El escritorio sin tarjeta PCI y con el móvil: RED.BIN al arrancar, y el
   aviso del icono.

Resultados del 25/11 (en el VPS): `SOLO=movil` 88/1 (la que faltaba, solo
la expresión de la prueba: corregida y comprobada a mano), `SOLO=red` 78/0 y
`SOLO=caliente` 79/0. La memoria de prueba, arrancada en QEMU con el usb-net:
el escritorio, la red por el móvil, `RED.LOG` y `ARRANQUE.TXT` escritos.

**Lo que solo se verá en el Xiaomi**: la clase de verdad (E0/01/03, casi
seguro), el RNDIS de Android (INITIALIZE con su MaxTransferSize, varias tramas
juntas), la alta velocidad (480 Mbit/s: EHCI con la cola asíncrona, o xHCI) y
el DHCP del móvil (192.168.42.x). Y NCM en un móvil de verdad. La memoria de
prueba: `Pruebas/Pendientes/Movil-USB/Anclaje-Android/`.
## 14 tricies. El Bluetooth (BT.BIN, rama `bluetooth`, «(BLUETOOTH)»)

*25/11/2026, la rama `bluetooth` (sobre `worktree-v0.1-nucleo`, la 0.8.11
en pruebas). Carlos: «vamos de sencillo para arriba». Etapa 1 (la base: el
HCI por USB, emparejar) y etapa 2 (los teclados y los ratones). Lo cambiado
fuera de lo nuevo lleva la marca `(BLUETOOTH)`.*

| | |
|---|---|
| ![La ventana del Bluetooth tras buscar](pentium/bt-buscar.png) | ![Emparejando un teclado: el código en grande](pentium/bt-codigo.png) |

### Cómo se usa

- Con un **adaptador Bluetooth USB** (los de dentro de los portátiles, que
  van por USB aunque estén soldados —el Intel `8087:0A2A` de la 7265 del
  ASUS GL553VD, el `8087:0AAA` del Monovate, el `8087:0026` del ThinkPad
  E14—, y los de enchufar: CSR, Realtek, Broadcom, `13D3:...`), el
  escritorio pone en marcha **`BT.BIN`** solo (también si se enchufa luego)
  y en **Configuración** sale un icono más, **«Bluetooth»** (sin adaptador
  no sale: el Panel de control queda como siempre). Su ventana: arriba,
  cómo está **en texto** («Encendido: Intel 8087:0A2A», «Apagado», «Sin
  adaptador», «No se ha podido poner en marcha», «Ocupado: poniendo en
  marcha el adaptador»), **Encender/Apagar**, **Buscar aparatos** (10 s,
  Bluetooth clásico y BLE a la vez), la lista (los emparejados primero;
  cada uno con su nombre, lo que es —teclado, ratón, teléfono...— y
  «emparejado, conectado», «sin emparejar; visto ahora (-55 dBm)»...; el
  elegido, con un borde y una flecha, no solo de otro color),
  **Emparejar**, **Conectar**, **Olvidar** y **Cerrar**. Con el teclado:
  las flechas, Intro, Supr, B y Esc.
- **Emparejar**: el aparato, en su modo de emparejar. Un **teclado**: sale
  el código **en grande**, «Escriba este código en el teclado y pulse
  Intro», con «Tecleadas: 3 de 6» (y las cifras ya tecleadas, en verde y
  subrayadas); un **ratón**: nada (Just Works); un teléfono: «¿Sale este
  mismo número en el otro aparato?» con **Sí** y **No**; un teclado de
  antes de Bluetooth 2.1: el PIN a teclear en él. Luego, «BIEN:
  emparejado» o «NO se ha podido emparejar» y por qué («no se ha aceptado
  el código», «no contesta (¿está en modo de emparejar?)»...). **Emparejar
  y olvidar, solo un administrador** (lo dice el núcleo al pasar el
  pedido, no el programa; sin usuarios, todos).
- Los emparejados **se reconectan solos al arrancar** (se les llama uno a
  uno; y si se despiertan ellos —una tecla—, se les deja entrar) y van
  como los USB: lo tecleado, a la consola (el teclado español, las
  repeticiones...), y el ratón, al puntero (con la rueda).
- En la Consola, **`BT`** (cómo está y la lista), `BT /BUSCAR`, `BT
  /EMPAREJAR n` (el número de la lista o la dirección), `BT /CONECTAR n`,
  `BT /OLVIDAR n`, `BT /ENCENDER`, `BT /APAGAR`, `BT /VENTANA`, `BT /?`.
- El **Administrador de dispositivos** dice que el adaptador lo lleva
  `BT.BIN`, con lo que dice el servicio: «Bluetooth: encendido; 2
  emparejados, 1 conectados (teclados: 1, ratones: 0)».

### Cómo está hecho

```
  BT /VENTANA, BT (ventana.c)        el teclado y el ratón (consola, puntero)
        │ 246 (el pedido; el núcleo         ▲  usbhid.cas: lo mismo que los USB
        ▼  dice si es administrador)        │  (hiddesc.cas para los descriptores)
  el núcleo: usbbt.cas ──────────────────────┤ 244 (alta, informe, baja)
        │ 247/248 (el buzón)   ▲ 241-243     │
        ▼                      │ (el USB)    │
  BT.BIN (anillo 3, C): servicio.c  BT.LOG, BT.INI/BT.LLV, el bucle
     hci.c    arrancar, buscar, conectar, SSP y el PIN, las claves
     l2cap.c  L2CAP (modo básico), el cliente SDP, HID (PSM 0x11 y 0x13)
     intel.c  los Intel: la versión, el parche (ROM), el firmware (cargador)
     claves.c BT.INI (las claves, con XChaCha20-Poly1305 de Monocypher)
        │ 242: órdenes por el extremo 0 (petición de clase 0x20), ACL por
        ▼ el de granel; 243: lo que llega por el de interrupción y el de entrada
  el adaptador (la clase USB E0/01/01)
```

**En el núcleo solo está el transporte** (`usbbt.cas`, unas 450 líneas),
como con la red y el sonido: un fallo de la pila acaba con `BT.BIN`, no con
el sistema. Busca entre lo enumerado (y lo que se enchufa: `usbcal.cas`)
las interfaces **E0/01/01** con un extremo de interrupción de entrada y dos
a granel; abre tuberías para los dos de entrada (`tubo_abre`: en el xHCI
valen para los de granel; con EHCI y UHCI van por la lista periódica: sin
probar con un adaptador) y guarda lo que llega, en trozos de 64 octetos
tal cual, en una cola de 16 K; los junta `BT.BIN` (por el largo de cada
suceso y de cada paquete ACL, como `btusb_recv_intr`/`_bulk`). Las
llamadas:

| EAX | Quién | Qué | Devuelve |
|---|---|---|---|
| 240 | `BT.BIN` | apuntarse (por su sello, `SELLO_BT`: el de la carpeta del sistema) | 0, `EN_USO`, `NO_VALE` |
| 241 | `BT.BIN` | el adaptador EBX: un `Bt_info` a ECX (VID, PID, el aparato, `cambios`) | cuántos hay |
| 242 | `BT.BIN` | mandar: EBX 1 una orden (extremo 0), 2 ACL (granel), 3 una orden por el granel (los Intel en su cargador); ECX, EDX los octetos (hasta 1024) | los mandados |
| 243 | `BT.BIN` | recibir lo siguiente, a EBX (caben ECX); si no hay, esperar EDX tics (con el bit 31, cediendo el procesador en vez de dormir) | n \| de << 16 (1 interrupción, 2 granel); 0; `NO_HAY` sin adaptador |
| 244 | `BT.BIN` | los teclados y ratones: EBX = op (1 alta, 2 informe, 3 baja) \| ranura << 8 \| clase << 16 (1 teclado, 2 ratón); ECX, EDX el descriptor o el informe | 0 |
| 245 | `BT.BIN` | cómo está (EBX: 0 nada, 1 sin adaptador, 2 apagado, 3 encendido, 4 fallo) y un texto (ECX, hasta 80): el Administrador de dispositivos | 0 |
| 246 | cualquiera | pedir al servicio: EBX un `bt_pedido` (hasta 256), ECX y EDX la respuesta (hasta 2048). De uno en uno, hasta 10 s | los octetos; `NO_HAY`; `EN_USO` (ocupado: poniendo en marcha el adaptador) |
| 247 | `BT.BIN` | el pedido siguiente (con la primera palabra puesta por el núcleo: 1 si quien pide es administrador) | su largo, o 0 |
| 248 | `BT.BIN` | contestarlo | 0 |

`usbhid.cas` lleva los teclados y ratones Bluetooth en su misma tabla (la
ficha con `bt`, sin tubería): el teclado con el protocolo de arranque (los
8 octetos de siempre: `informe_teclado`), el ratón con el de arranque o con
su descriptor (`hiddesc.cas`, como los ratones USB y los touchpads I2C); al
irse (o acabarse `BT.BIN`, o desenchufarse el adaptador) se sueltan las
teclas y los botones. `permisos.cas`: `SELLO_BT` (26), `BT.BIN` servicio;
`BT.INI` y `BT.LLV`, secretos que solo escribe y lee él; `BT.LOG`, suyo.
`usuario.cas` lo pone en marcha (`mira_bt` cada segundo desde el
escritorio; `lanza_bt` cuando alguien pide algo con la 246) y no dos veces
seguidas; con **`sinbt`** en la línea del cargador, nada.

**La pila** (en C; de BlueZ y Linux, los hechos, cada uno con su función de
Linux 6.6; el código, nuestro):

- **Arrancar** (`bt_arranca`, el orden de `hci_init1..4_sync`): lo del
  fabricante (abajo), `HCI_Reset`, la versión, la dirección, lo que sabe
  (LMP features: SSP, EIR, la señal, BLE), los búferes ACL, la máscara de
  sucesos (la de `hci_setup_event_mask`), SSP encendido, la búsqueda con
  EIR, la clase (un portátil), el nombre (el del equipo), 5,12 s para
  conectar, la política (cambiar de papel y «sniff») y lo de BLE. Encender
  es dejar que se conecten (Write_Scan_Enable 2: no se deja ver).
- **Buscar**: Inquiry (GIAC, 10,24 s) y el escaneo BLE activo a la vez; los
  nombres, del EIR o preguntados luego (Remote_Name_Request, de uno en
  uno); de lo BLE, el nombre, la apariencia y si anuncia HID (0x1812).
- **Emparejar** (el orden de BlueZ): Create_Connection,
  Authentication_Requested; sin clave, IO Capability «pantalla y Sí/No» con
  MITM si se puede: el teclado (solo teclado) da **Passkey Entry** (User
  Passkey Notification: el código en grande; las Keypress Notification, las
  tecleadas), el ratón (nada) **Just Works** (se acepta solo), un teléfono
  la **comparación numérica** (Sí/No); los de antes de 2.1, el **PIN** (un
  teclado, al azar y tecleado en él; lo demás, «0000»). La clave (Link Key
  Notification) se guarda; luego se cifra (Set_Connection_Encryption).
- **L2CAP** (modo básico, MTU 672): las señales (conectar, configurar,
  desconectar, eco, información), los canales que pedimos y los que pide el
  aparato (si aún no hay cifrado: «pendiente», y «sí» al cifrar, como
  BlueZ). **SDP**: ServiceSearchAttributeRequest del servicio HID (0x1124)
  con sus continuaciones: el descriptor (0x0206) y si tiene el protocolo de
  arranque (0x020E). **HID**: el canal de control (0x11) y el de
  interrupción (0x13); SET_PROTOCOL: el de arranque (teclados, y ratones
  que lo tienen) o el de informes con su descriptor; los informes (0xA1)
  al núcleo. Olvidar manda VIRTUAL_CABLE_UNPLUG.
- **Reconectar**: al arrancar, los emparejados HID de uno en uno (si no
  contestan, a los 5 s el siguiente); y el que llega solo (Connection
  Request de uno emparejado) se acepta, con su clave (Link Key Request).
  Uno que no está emparejado, no.
- **Los Intel** (`intel.c`, `btintel_setup_combined` en lo mínimo): la
  versión (0xFC05, la forma de antes, que vale hasta la familia 0x14). Los
  de **ROM** (familias 0x07 y 0x08: **el 8087:0A2A del ASUS**) funcionan sin
  nada; si está su parche (`ibt-hw-37.8.10-fw-1.10.3.11.e.bseq` y así), se
  pone en el modo de fabricante (0xFC11) orden a orden, comprobando cada
  respuesta, y si algo no cuadra se sale sin él. Los de **cargador** (0x0B,
  0x0C, 0x11 **JfP —el 0AAA—**, 0x12, 0x13 **HrP —el 0026—**, 0x14): si ya
  tienen su firmware puesto (0x23), nada; si no, los parámetros de
  arranque (0xFC0D), su firmware **`ibt-<familia>-<rev>-<rev>.sfi`** (en el
  0AAA, `ibt-17-16-1.sfi`; en el 0026, `ibt-19-0-4.sfi` o el que diga), la
  cabecera RSA (128 + 256 + 256), lo demás en trozos múltiplos de 4 (la
  0xFC09, **por el extremo a granel** mientras está en el cargador, y sus
  sucesos llegan también por ahí), el suceso del resultado, 0xFC01 con la
  dirección de arranque (de su orden 0xFC0E) y el aviso de que ha
  arrancado; luego su `.ddc` (0xFC8B) si está. Los firmwares de Intel **no
  van con el sistema** (no son libres): se buscan en `\HISPA\FIRMWARE`,
  `\FIRMWARE` de la unidad del sistema y `\FIRMWARE` de cada unidad, y si
  falta, `BT.LOG` dice cuál, dónde ha mirado y de dónde bajarlo. Los AX200
  y siguientes (la versión en TLV: 0029, 0032, 0033...) aún no.
- **`BT.INI`** (`claves.c`): `Encendido=SI|NO`, `Registro=TODO` (las órdenes
  y los sucesos, sin su contenido, a `BT.LOG`), y por aparato una línea
  `Aparato=` (la dirección, la clase, lo de HID, el nombre y la clave **cifrada
  y firmada** con XChaCha20-Poly1305 —llave sacada de `BT.LLV`, la dirección
  como dato asociado—: una clave cambiada o de otro equipo no se usa) y
  `Descriptor=`, con un comentario delante con el nombre a la vista. Como
  `WIFI.INI`: protege de quien vea solo `BT.INI`, no de quien tenga el disco.
- **`BT.LOG`** (en `\HISPA` o la raíz de la memoria): nuevo en cada
  arranque, escrito y cerrado en cada línea el primer minuto; **sin claves
  ni códigos** y con las direcciones recortadas a sus dos últimos octetos
  (`xx:xx:xx:xx:3F:21`); si no arranca, un «DIAGNOSTICO».

### El paquete «bluetoot»

Del sistema (`tools/hpq.py`; 8 letras, como `tailscal` y `accesori`) 0.1:
`BT.BIN` (unos 85 K; 1,5 MB de variables para el firmware de Intel) y
`BT.TXT` (lo que es y las licencias, con la GPL-2.0 entera). Pide la base
con las llamadas 240 a 248 (`VERSION_BT`: hoy la 0.8.11; al juntar la rama,
la que salga con ella). En la memoria USB y el CD, como módulo, y al
instalar, a `\HISPA`.

### Probarlo

QEMU **ya no tiene `-device usb-bt-dongle`** (lo quitó en la 5.0 con todo
su Bluetooth: el de aquí es la 8.2), así que:

- **`build/bt_prueba`** (`tests/bt/prueba.c`): la pila contra
  **`tests/bt/modelo.c`**, un controlador HCI de mentira con cinco aparatos
  (un teclado SSP de solo teclado, un ratón Just Works sin protocolo de
  arranque, un teléfono de comparación numérica, un teclado antiguo de PIN y
  un ratón BLE): buscar, los nombres, emparejar cada uno (y mal: el código
  equivocado, el «No», uno que no contesta), SDP en dos trozos, HID, lo
  tecleado y lo movido, `BT.INI` (y uno cambiado a mano, y con otra
  `BT.LLV`), apagar y arrancar otra vez (el teclado que se conecta solo
  antes de cifrar, el ratón al que se llama), olvidar; el 0A2A sin parche y
  con uno; el 0AAA sin firmware y con uno de mentira (llega entero, por el
  granel, con la clase de cada trozo, y arranca con la dirección de su
  0xFC0E). 57 comprobaciones. El modelo cuenta lo que el anfitrión hace mal.
- **`build/usbredir_bt PUERTO`** (`tests/bt/usbredir_bt.c`): el mismo modelo
  **enchufado a QEMU como aparato USB** por `usb-redir` (el protocolo de
  usbredir), con «una persona» que teclea el código de emparejar, luego
  «hola» e Intro, y mueve el ratón:

```
make build/usbredir_bt
build/usbredir_bt 47123 --estado /tmp/claves --teclea 'hola\n' &
castel/nucleo32/disco.sh /tmp/d.img 16 bt
QEMU_MAS="-device qemu-xhci,id=x -chardev socket,id=bt,host=127.0.0.1,port=47123 -device usb-redir,chardev=bt,bus=x.0" \
  MEMORIA=64 ESCRIBE=1 DISCO=/tmp/d.img ARRANQUE=ordenes castel/nucleo32/probar.sh "" "bt /buscar" \
  "bt /emparejar DE:AD:BA:BE:10:01" ":pausa 12" "bt"
```

  (`--clase intel-cargador --fw CARPETA`: el 0AAA en su cargador.)
- `castel/pruebas.sh`, parte 56 (**`SOLO=bt`**, `pruebas_bt.sh`): lo de
  arriba en el anfitrión, y en QEMU: el núcleo ve el adaptador y `BT.BIN` lo
  pone en marcha; `BT /BUSCAR` (el teclado por EIR, el ratón con su nombre
  preguntado, el BLE); emparejar el teclado (el código, no escrito en el
  registro) y **lo que teclea llega a ORDENES, que lanza HOLA.BIN**; el ratón
  con su descriptor (`hiddesc.cas`); `BT.INI` (secreto: ORDENES no lo lee);
  al arrancar otra vez, los dos se reconectan y el teclado teclea; el
  escritorio (el icono de Configuración, la ventana, buscar, emparejar con
  el código en grande); y el 0AAA con su firmware de mentira desde
  `C:\FIRMWARE`.

Las pruebas, el 25/11 en el VPS: `bt` 18/0 (la del Intel, comprobada en la
misma salida tras quitar el «^»: la línea va detrás del «C:\>»),
`caliente` 79/0, `dispositivos` 85/0, `protege` 76/0, `paquetes` 108/0 (con
18 paquetes del sistema), `panel` 108/0 (con el VPS muy cargado, sus tres de
la hora por Internet fallan: el arranque tarda más de lo que da su margen; con
la carga normal, bien).

**Lo que solo se verá en el ASUS** (la memoria
`Pruebas/Pendientes/ASUS-GL553V/Bluetooth/`): el 0A2A de verdad (su
versión, si contesta por el extremo 0 y el de interrupción, el reset), un
teclado y un ratón de verdad (sus capacidades al emparejar, su SDP, el
protocolo de arranque). Sin probar: el 0AAA y el 0026 con su firmware de
verdad (en QEMU, cargar uno de mentira de 33 K tarda unos 20 s: el de
verdad, de unos 600 K, irá más rápido en el USB de verdad, pero hay que
medirlo), los adaptadores por EHCI y UHCI, Realtek (sin su firmware
`rtl_bt`, con el de su ROM) y los clones de CSR.

### El Bluetooth de la UART: la RTL8723BS del Acer One 10 («(BT-UART)», 0.8.16, rama `acer-bluetooth`)

Carlos: «el Bluetooth será lo que más use en la tableta Acer». La Realtek
RTL8723BS lleva el Wi-Fi por SDIO y el Bluetooth **por la HSUART 1 de LPSS
en modo ACPI**, no por USB, con el **HCI de 3 hilos (H5)** y el firmware de
Realtek, como en Linux (`hci_h5.c` y `btrtl.c`). Lo que dice la DSDT del
Acer (la del 28/11, `EQUIPO\DSDT.BIN`):

- `\_SB.URT1`: `80860F0A` `_UID 1`, su zona de 4 K (la pone la BIOS en la
  GNVS: `U10A`), la `Interrupt` 39 (nivel, baja), los `FixedDMA` 2 y 3, su
  `_PS0` (el PSAT de su región KEYS, en `U11A + 84h`: D0) y `_STA` según
  `L13D`. La 2 (`URT2`, `_UID 2`, IRQ 40, DMA 4/5) lleva el GPS (`BCM4752`).
- Dentro de `URT1`, dos Bluetooth según `WIBT`: **`BTH1` `OBDA8723`** (la
  Realtek, `WIBT = 1`) con `UartSerialBusV2` a **115200 baudios, paridad par
  y RTS/CTS**, y tres GPIO por este orden: **GpioIo 25 de `GPO1`** (NCORE,
  «device-wake»), **GpioIo 24 de `GPO1`** («enable») y **GpioInt 17 de
  `GPO2`** (SUS, flanco alto: «host-wake»); y `BTH0` `BCM2E67` (Broadcom,
  `WIBT = 2`), que en el Acer no está.

Lo que se hace:

- **ACPI.BIN** (`acpi/pentium/uart.c`) aprende la HSUART (su zona, BAR1,
  IRQ, DMA, lo que escribe su `_PS0` en la memoria, 800h y 804h) y su
  Bluetooth (velocidad, paridad, flujo y el PAD_VAL de cada GPIO, con la
  tabla de `sdio.c`) y lo deja en **`\UART.TXT`** (`uart=`, `mem=`,
  `espera=`, `bt=`), solo si su `_STA` dice que está.
- **El núcleo sin ACPI** (`uartbt.cas`), con el criterio de la auditoría de
  `\I2C.TXT`: solo de la unidad del sistema y de este equipo, solo lo
  escribe ACPI.BIN (`permisos.cas`), la UART alineada y en la zona de un
  aparato, `mem=` solo en su zona y la página de detrás, las patillas solo
  PAD_VAL de la GPIO de Bay Trail, 2 s de esperas como mucho; si no, «NO se
  escribe». Pone la DesignWare en marcha (804h suelto, 820h, 808h si no
  tiene RTS/CTS automático), **el reloj M/N de 100 MHz** como
  `byt_set_termios` (115200: 9216/15625 y divisor 32; 1.500.000: 24/25 y
  divisor 4), 8E1 y el RTS/CTS automático; enciende el chip por sus
  patillas como `h5_btrtl_open` («enable» y «device-wake» a 0, 100 ms, a 1,
  500 ms). Sin IOAPIC ni DMA: lo que llega se recoge cuando BT.BIN pregunta
  (con el RTS/CTS, el chip espera con la cola de 64 llena). Para
  `usbbt.cas` es un adaptador más (`0BDA:8723`, `hc` FFh): clases 4 (los
  octetos), 5 (la velocidad) y 6 (reiniciar el chip).
- **BT.BIN** (`h5.c`, `rtl.c`): el H5 (SLIP, la cabecera con su suma, los
  fiables con ventana 4 y otra vez a los 250 ms, SYNC/CONFIG y el reinicio
  del par); la Realtek de ROM (LMP 8723h, revisión 000Bh), su ROM (FC6Dh),
  **`rtl8723bs_fw.bin` y `rtl8723bs_config-OBDA8723.bin` de `\FIRMWARE`**
  (de linux-firmware, carpeta `rtl_bt`: se pueden repartir con su licencia,
  pero no son libres, así que **no van con Hispa-Pentium**), la velocidad de
  su configuración (la de linux-firmware: **1.500.000 baudios con RTS/CTS**,
  FC17h) y el parche de su ROM con la configuración detrás, a trozos de 252
  (FC20h). Luego, lo de siempre (reset, buscar, emparejar, HID).
- **La coexistencia con el Wi-Fi** (los dos van por la misma antena):
  WIFI.BIN mira cada 2 s la DATO_BT del núcleo y, con el Bluetooth
  encendido, reparte la antena como `HalBtc8723b1Ant.c` de Linux: la PTA
  (948h), la tabla 0 sin nada conectado, y con un teclado o un ratón la
  tabla 5 y el PS-TDMA 6 (H2C 60h); sin Bluetooth, la antena es del Wi-Fi
  como hasta ahora (`radio_rtl.c`, `rtl_coex`).

**Bluetooth-2 (29/11, el Acer de verdad no encontraba nada)**: el firmware
cargaba y el Bluetooth arrancaba, pero al buscar no oía nada (ni el ratón
BLE de Carlos), con el Wi-Fi y sin él. Faltaba lo que Linux hace desde el
Wi-Fi al empezar con el Bluetooth (`halbtc8723b1ant_SetAntPath` con
`bInitHwCfg`): **«BT TRx Mask on»**, el registro 3Ch de la radio del
Bluetooth a 15h por el buzón del firmware del Wi-Fi (H2C 67h, el valor y
luego la dirección), además de la llave de la antena (GNT_BT, 76Eh, 67h,
39h, 974h, 944h, 930h) y el canal del Wi-Fi (H2C 66h). El Bluetooth lo
pierde cada vez que se le reinicia por su patilla, así que WIFI.BIN lo
manda cada vez que el Bluetooth aparece (la DATO_BT). Al buscar o
emparejar, el Bluetooth va primero (`ActionBtInquiry`); con
**`btantena`** en la línea del cargador, la antena fija para el Bluetooth
(`BTC_ANT_PATH_BT`, como `IpsNotify`: 948h 280h con la antena en S1); y al
pararse el Wi-Fi, la antena se queda para el Bluetooth. Sin WIFI.BIN nadie
puede hacerlo (los registros son del lado del Wi-Fi, por SDIO). La
búsqueda: 5 s de BLE solo y luego también la de siempre. BT.LOG apunta el
resultado de cada orden, los sucesos y anuncios BLE que llegan al buscar,
la antena (WIFI.BIN la dice al núcleo con la 249) y, de los mandos de
juegos, su descriptor HID (todavía no van al núcleo). Memoria:
`Pruebas/Pendientes/Acer-One-10/Bluetooth-2/` (la entrada 5, la antena
fija).

**Bluetooth-3 y 4 (29/11, el Acer ya oye; fallaba conectar y emparejar)**:
el ratón BLE daba 3Eh al conectar (ahora: 7,5-30 ms, 4 s de supervisión,
1,5 s para que WIFI.BIN deje la antena fija al emparejar sin red, y otra
vez tras un 3Eh) y luego no contestaba al SMP: **los ACL por LE iban con la
frontera 10 («start flushable», la de BR/EDR)**; por LE es la 00, como
Linux, con los búferes de LE Read Buffer Size (2002h). Además se contestan
la petición de parámetros de L2CAP por LE (CID 5, 12h → 13h y 2013h), las
preguntas a nuestro GATT (con un error), el Security Request (empareja) y
se piden los rasgos y la versión del otro; BT.LOG apunta cada ACL por LE.
Los anuncios: una línea por aparato y búsqueda, con su tipo (dirigido, sin
conexión...) y cuántos. Los mandos: el SDP pide todo el rango y mira todos
los registros (y, si no se deja recorrer, busca 0206h y 1124h a ojo); si no
dice HID pero es un periférico, sus canales HID igual (como Linux); y van al
núcleo como los USB (la 244 con la clase 3: `Usbhid.bt_alta_mando`; el
informe sencillo de Switch, 3Fh, con su descriptor). **«Probar mandos»**
(`BT /MANDO`, Configuración > Mandos de juego): cada mando del núcleo en
vivo (botones que se rellenan, palancas, cruceta, gatillos). Con red, al
buscar o emparejar, por turnos con el PS-TDMA 20 (con la tabla 7 sola se
perdía la red) y, al acabar, la llave de la antena entera otra vez.

**BLE (BT.BIN 0.2, `le.c`, `aes.c`)**: los ratones y teclados de bajo
consumo, con cualquier adaptador: conectar (LE Create Connection), el SMP
de antes (LE Legacy: el que saben todos y el único de la RTL8723BS, que es
Bluetooth 4.0): **Just Works** con los ratones y, con un teclado, **el
código de 6 cifras en grande para teclearlo en él**; cifrar, guardar su LTK
(`BT.INI`, «AparatoLE=», cifrada como las de siempre), el GATT del servicio
HID (1812h) con **el protocolo de arranque** (2A4Eh = 0; las entradas 2A22h
y 2A33h y sus avisos) y lo que mandan, al núcleo como un teclado o ratón
más. Los emparejados se conectan solos en cuanto se anuncian (la lista de
aceptados del adaptador, como BlueZ).

**(Bluetooth-5) El protocolo de informes por BLE, como hogp de Linux**: el
GATT apunta en BT.LOG la tabla de características del servicio HID (asas,
UUID y permisos), busca los descriptores de cada «Report» (2A4Dh) y de las
entradas de arranque (CCCD 2902h, Report Reference 2908h), lee las Report
Reference (número e «de entrada/salida/rasgos») y **el mapa de informes
(2A4Bh) entero, con Read Blob** mientras llega lleno. Con mapa (de ratón,
de mando, o sin entrada de arranque), **el protocolo de informes**
(2A4Eh = 1) y los avisos de **todas** las Report de entrada; al núcleo, con
su mapa, y cada informe con su número delante (ejes de 16 bits, rueda...);
sin mapa, el de arranque como antes. Las 20 primeras notificaciones, a
BT.LOG (asa y octetos). (El «BT5.0 Mouse» del Acer no mandaba nada por la
entrada de arranque.)

**(Bluetooth-5) Los mandos que vuelven**: nada corta un aparato emparejado y
cifrado por «quedarse a medias» (era el corte del mando a los 77 s, motivo
16h: lo cortaba BT.BIN a los 25 s de no llegar a «listo»); en cuanto manda
informes por su canal de interrupciones, está listo. Si se conecta él (se
despierta) y en 1 s no abre sus canales HID, **se abren desde aquí** (como
una consola); si los pedimos los dos a la vez, vale el suyo y el nuestro se
cierra. BT.LOG apunta cada señal L2CAP que llega. «Es un mando» se vuelve a
saber de su descriptor o su clase al volver de BT.INI. El núcleo pone
057E:2009 al del informe 3Fh de Switch y «Probar mandos» escribe el nombre
de cada botón conocido (B, A, Y, X, L, R, ZL, ZR, -, +, palancas, Home,
Captura; y los del DualShock 4) y llena del todo las barras de los gatillos
digitales (ZL, ZR). Buscando sin red, la antena fija para el Bluetooth
(con un mando conectado y la antena por turnos no llegaba ni un anuncio
BLE); BT.LOG dice el estado y si la antena está fija de verdad (bit 8 de la
249, desde WIFI.BIN).

Probarlo: `castel/pruebas.sh`, **parte 64 (`SOLO=btuart`,
`pruebas_btuart.sh`)**: `build/bt_prueba` con la RTL8723BS de mentira
(`tests/bt/h5_sim.c`: el H5, la velocidad, el firmware de mentira
comprobado octeto a octeto, paquetes perdidos) y los BLE del modelo;
acpi_sim con `tests/acpi/acer-bt.asl` (de la DSDT de verdad); QEMU con
ACPI (`\UART.TXT`) y sin ACPI con **`btserie=2F8`** (la UART es el COM2,
que va a `build/uart_bt`, la RTL8723BS de mentira con el modelo detrás):
firmware, buscar, emparejar el ratón, el teclado (lo que teclea llega a la
consola) y el ratón BLE; y un `\UART.TXT` malo. La memoria de prueba:
`Pruebas/Pendientes/Acer-One-10/Bluetooth/`.

**(MANDOS-1) «Probar mandos» con dibujo y «Configurar mando»**
(`bt/mando.c`, `amandos.cas`, `usbhid.cas`): la ventana enseña el mando en
un dibujo nuestro, con tres a elegir: «estilo PlayStation» (cruz, círculo,
cuadrado y triángulo; L1, R1, L2, R2; Share y Options; las palancas a la
misma altura), «estilo Xbox» (A, B, X, Y; LB, RB, LT, RT; View y Menu; la
palanca izquierda arriba y la cruceta abajo) y «sencillo» (la cruceta y
botones numerados, sin palancas ni gatillos). Lo pulsado se rellena oscuro
con el borde grueso (no solo el color). El asistente: primero una pantalla
de casillas grandes (con la palomita o la X) de lo que tiene el mando
(cruceta, L y R, gatillos, los del centro, Home, palancas 0/1/2) y luego un
paso por control con su nombre según el dibujo («Pulse ARRIBA en la
cruceta», «Pulse el Triángulo (el de arriba)», «Mueva la palanca izquierda
hacia la DERECHA», «Hunda la palanca derecha»...): lo pedido parpadea con
un recuadro grueso en el dibujo; al tocarlo, se tacha en la lista, se marca
en el dibujo y se pasa solo al siguiente. «Saltar», «Mi mando no tiene más»
(acaba y guarda; lo que falta, «no tiene»), «Volver a empezar» y «Qué
tiene». Se guarda (la 250, 8: solo BT.BIN o el administrador) en
`\HISPA\MANDOS.INI` (la escribe el núcleo; por VID:PID, o por la dirección
en Bluetooth: BT.BIN se la dice al núcleo con la 244, 4) y el núcleo la
aplica a ese mando desde entonces: los juegos ven los botones siempre en el
orden de dentro, tipo Xbox (A, B, X, Y, LB, RB, LT, RT, View, Menu, L3, R3,
Home, Captura; X/Y y Rx/Ry las palancas, Z y Rz los gatillos). El DualShock
4 y el mando de Switch (también el 3Fh por Bluetooth) vienen configurados
de fábrica; la 250, 6 da el mando tal cual y la 250, 7 su configuración.
BT.LOG: los ACL por BLE y los «aviso de...» (GATT), solo los 20 primeros
de cada enlace y luego cuántos cada 10 s; las desconexiones que corta este
equipo dicen por qué («Desconectado de ...: lo ha pedido el usuario
(olvidarlo)», al apagar el Bluetooth o al olvidar: el 16h que se ha pedido
no es un fallo). El ratón BLE del Acer («BT5.0 Mouse»: 5 botones, X e Y de
12 bits con signo juntas en 3 octetos, la rueda) está en el modelo, en QEMU
y en la prueba del analizador (`nucleo32/i2chid/reales.txt`, con lo que
mandaba de verdad: `00 01F0FF` +1/−1, `00 02E0FF` +2/−2, `00 FFAFFF`
−1/−6). La batería por I2C: las dos lecturas (la carga
llena y la DesignCapacity) a ARRANQUE.TXT cada vez que cambian.

### Lo que falta

- LE Secure Connections; un MTU mayor que 23 para el GATT.
- Los mandos XInput por USB (el núcleo aún no los lleva: no son HID).
- Los Intel de la versión en TLV (AX200, AX210/211...); el sonido (A2DP,
  con SBC: AVDTP y la mezcla del sonido del sistema), los mandos; las luces
  del teclado por Bluetooth (SET_REPORT por el canal de control).
- El Bluetooth de la UART: la interrupción (la 39 del IOAPIC) y el DMA de
  LPSS; dormir el chip («device-wake» a 0) y despertarlo por «host-wake».
- Un icono en la bandeja.

## 14 duotricies. Las consolas: Hispa-Nes, Hispa-System e Hispa-Spectrum (rama pentium-consolas, «(CONSOLAS)»)

*29/11/2026. Carlos: «Añade Nes y System a Pentium».* Los dos emuladores de
Hispa-386 (docs/HISPANES.md y docs/HISPASMS.md), que en Pentium solo corrían
como módulos de Hispa Ventanas en HVPRUN (sin mandos), son ahora **programas
nativos en C**: `HISPANES.BIN` e `HISPASMS.BIN`, en Inicio › Todos los programas
› Juegos, cada uno con su icono (un mando dibujado aquí, sin marcas). Lo que
cuenta: **los mandos del núcleo** (USB y Bluetooth, la 250, 5), con el Pro
Controller de Carlos por Bluetooth (el informe 3Fh de Switch).

### Cómo está hecho (`castel/nucleo32/consolas/`)

- **Las consolas**, traducidas a C de nuestro ensamblador de 386, sin llamadas al
  sistema ni malloc (se compilan igual para Pentium y como programa de Linux):
  `nes.c` (el 6502 con sus ciclos y las no oficiales, la imagen por líneas con el
  objeto 0 en su punto, el sonido entero, los cartuchos 0, 1, 2, 3, 4, 7 y 66) y
  `z80.c` + `psg.c` + `sms.c` (el Z80 entero, el VDP en modo 4 y los del TMS9918,
  el SN76489, los mapeadores de Sega y de Codemasters, PAL). Las dos con la
  interfaz de `consola.h` (cargar, reiniciar, un cuadro con los botones, la
  imagen en 32 bits, las muestras a la frecuencia que se pida, la RAM con pila).
  Son **las mismas, instrucción a instrucción**: la traza de cada instrucción
  (registros, banderas y tiempo) y la memoria de Cometas, CPUTEST y las MAPTEST
  son las del núcleo de 386, y las imágenes de Cometas y de Buzo, las guardadas
  punto por punto. (Una diferencia: el ruido del PSG de 386 sale siempre a la
  velocidad más rápida por un `shl ecx, cl` con ECX = 20h en
  `programas/comun/psg.inc`; en C está bien. Queda por arreglar en 386.)
- **La ventana** (`frontal.c`, compilado dos veces: `-DNES` y `-DSMS`), sobre el
  marco de los juegos (`../juegos/juego.c`, que gana `jg_ventana`, `jg_lienzo` y
  `de437` en `dibujo.c`), con su propio bucle:
  - **empieza en pausa** (corre un segundo y «En pausa»: cualquier tecla, un clic
    en la imagen o un botón del mando siguen; P, o Home/PS en el mando, para y
    sigue) y **se para sola y callada** cuando el teclado no es suyo (la 182, 7:
    un menú abierto, un diálogo, otra ventana);
  - **la imagen a escala entera** (Ver › Tamaño x1 a x4; F11, pantalla completa
    con la mayor que quepa, centrada; Esc vuelve), subida entera en cada cuadro y
    compuesta justo tras el retrazo (la 250, 2, con «componer»): **sin
    parpadeos**. Con un retrazo de verdad a menos de un 1,5 % de la consola, un
    cuadro por refresco y el sonido a la par; si no (por UEFI, el Acer), por el
    reloj de microsegundos (la 250, 0): 60,099 cuadros por segundo la NES; 59,922
    la Master System, o 49,701 en PAL (Ver › PAL);
  - **el sonido**, un canal del servicio de sonido a 44.100 Hz, siempre unos
    60 ms por delante, sin esperar nunca; parado, la cola se vacía;
  - **el teclado** por la 181 (las pulsadas de verdad), con los nombres del
    teclado español (la Ñ, la Ç, «Mayús»...) y **elegibles**: Mandos › Teclas y
    botones del mando (clic en una y pulsar la nueva);
  - **los mandos** (la 250, 5; con dos, el segundo es el jugador 2): la cruceta o
    la palanca izquierda; los botones según el mando (por su sitio: el de abajo
    y el de la izquierda hacen de B / botón 1, el de la derecha y el de arriba de
    A / botón 2): el **Pro Controller** (057E:2009, B/Y, A/X, «-» Select, «+»
    Start, Home pausa), el **DualShock 4** (Cruz/Cuadrado, Círculo/Triángulo,
    Share, Options, PS) y cualquier otro como en Hispa-386 (los botones 1 a 4);
    elegibles también, por mando (`Mando057E2009=` en los ajustes). Como se
    leen por la API del núcleo, lo que haga el asistente «Configurar mando» con
    `\HISPA\MANDOS.INI` les llegará solo;
  - **Abrir cartucho** (Ctrl+O): un diálogo propio con **las unidades** arriba
    (C:, D:, la memoria USB...), las carpetas y los `.NES` (`.SMS` y `.SG`), con
    sus nombres largos; empieza en la última carpeta (`Carpeta=` de los ajustes)
    o en la de los cartuchos; **no hay ninguna ruta fija** (las ROM de Carlos,
    en D:\ROMS\NES y D:\ROMS\SMS, se buscan desde ahí);
  - **los .SAV** al lado del cartucho, dos segundos tras el último cambio (o a
    los treinta), al cambiar de cartucho y al cerrar; si allí no se puede
    escribir (la zona protegida: Cometas en `\HISPA\JUEGOS\NES`), en la
    carpeta de ajustes del usuario;
  - **los ajustes**, `HISPANES.INI` e `HISPASMS.INI` en `\AJUSTES\JUEGOS` (o la
    carpeta del usuario), como los récords de los juegos.
- **Los cartuchos nuestros**: Cometas (`HISPA1.NES`), Buzo (`BUZO.SMS`) y dos
  nuevos, **`MANDOS.NES`** y **`MANDOS.SMS`** (`prueba/mandos_nes.s` y
  `mandos_sms.s`): pintan los mandos de la consola y cada botón pulsado sale en
  blanco (para ver que el mando llega; las pruebas comparan su imagen).
- Para las pruebas: `/GUION=ruta` (los botones por cuadros, sin pausa; «N
  suma» dice el CRC32 de la imagen y «N para» la deja quieta y dice dónde está
  en la pantalla), F12 (el estado por el puerto serie), `/MIRA=dir,...` (la RAM
  de la consola en el estado), `/MUDO`, `/X1`...`/X4`, `/COMPLETA`, `/RELOJ`.

### Hispa-Spectrum (`HISPAZX.BIN`): el ZX Spectrum 48K y 128K

Nuevo, escrito aquí desde la documentación pública del ordenador (el mapa de
la memoria y de los puertos, la ULA y su temporización) y de los formatos
públicos de sus archivos; el procesador es el Z80 de Hispa-System (`z80.c`).
`zx.c` + `ay.c` (el AY-3-8912, desde su hoja de datos), con la interfaz de
`consola.h`, y el mismo `frontal.c` con `-DZX`:

- **48K y 128K**: 312 líneas de 224 ciclos (o 311 de 228), la interrupción al
  principio del cuadro; la paginación de 7FFDh (banco en C000h, la pantalla
  del banco 5 o 7, la ROM 0 o 1 y el cerrojo); el **AY** por FFFDh y BFFDh;
  el **borde** por líneas; el altavoz (EAR y MIC). **La contención de la
  ULA**: en las 192 líneas de la imagen, los primeros 128 ciclos de cada
  una, un acceso a la memoria lenta (4000h-7FFFh, y en el 128K los bancos
  impares en C000h) o a un puerto de la ULA espera 6, 5, 4, 3, 2, 1, 0, 0
  según el ciclo, desde el 14.335 (o 14.361). `z80.c` gana para ello
  `z80_lento[]` y `z80_contiende` (en Hispa-System, todo a cero: las trazas
  siguen siendo las de 386). El momento de cada acceso dentro de la
  instrucción se estima (el código en su ciclo 0; los demás, de 3 en 3).
- **Los archivos**: `.Z80` (versiones 1, 2 y 3, comprimidos o no), `.SNA` (48K
  y 128K), y las cintas `.TAP` y `.TZX` (los bloques de datos; las demás
  piezas del TZX se saltan) con **carga rápida**: una trampa en LD-BYTES
  (0556h de la ROM del BASIC) copia cada bloque de una vez (`z80_trampa` en
  `z80.c`); al poner la cinta se teclea solo `LOAD ""` (48K) o Intro (el
  cargador del 128K).
- **Las ROM de Sinclair/Amstrad NO van** en el proyecto ni en el paquete. La
  primera vez se piden (un aviso y el diálogo de abrir, que busca `.ROM`):
  vale la carpeta de la elegida, con `48.rom` y `128-0.rom` + `128-1.rom` (o
  `128.rom` de 32 KB); se recuerda (`Roms=` en `HISPAZX.INI`; Archivo › Dónde
  están las ROM). Sin ROM, el programa lo dice y no se cuelga. No hay ROM
  libre de recambio: no se ha encontrado ninguna con una licencia clara y
  compatible con la GPL.
- **El teclado del Spectrum sobre el español**: cada letra y número en su
  sitio, Mayús = CAPS SHIFT, Control (y Alt Gr) = SYMBOL SHIFT; Retroceso,
  las flechas, «,» «.» «-» «+» con lo que piden. **F1**, una ventanita con
  las 40 teclas y lo que se pulsa para cada una. Por eso aquí la pausa es
  **F5** y abrir, **F3** (la P y Ctrl+O son del Spectrum).
- **El mando como joystick**: Kempston (puerto 1Fh), Sinclair 1 (6 a 0) o de
  cursores (5 a 8 y 0), en Mandos, **guardado por programa**
  (`JoyNOMBRE.Z80=` en los ajustes). Los botones, como en las otras (la
  250, 5; `\HISPA\MANDOS.INI` les llega igual).
- Archivo › Encender un 48K o un 128K: el BASIC de la ROM del usuario.
- Los programas nuestros, para probar sin nada comercial: `prueba/zx_prueba48.s`
  y `zx_prueba128.s` (con `zx_comun.s`: una casilla que se mueve con O y P, el
  Kempston y los joysticks de teclas; el fuego cambia el borde; el de 128K
  mira los ocho bancos y suena por el AY), `zx_tiempo.s` (la contención) y
  dos ROM **FALSAS** de prueba, `zx_rom.s` y `zx_rom0.s` (sin BASIC: la
  interrupción, un LD-BYTES que falla y un cargador de cinta), solo para las
  pruebas. `prueba/zx_haz.py` los empaqueta en `.Z80` (1, 2 y 3), `.SNA`,
  `.TAP` y `.TZX`.

### El paquete «consolas» 1.1

Tipo juegos, sin firmar: `\HISPA\JUEGOS\HISPANES.BIN`, `HISPASMS.BIN` e
`HISPAZX.BIN`, los cartuchos en `\HISPA\JUEGOS\NES` y `SMS`, `PRUEBA48.Z80` y
`PRUEB128.Z80` en `\HISPA\JUEGOS\ZX` (ninguna ROM), los accesos e iconos en
`\HISPA\MENU` y `\HISPA\JUEGOS\CONSOLAS.TXT` (`consolas/LEEME.txt`).
`consolas/paquete.sh SALIDA`. En una memoria de prueba: `CONSOLAS=1
nucleo32/usb.sh` (en `\JUEGOS` y `\MENU`).

### Probarlo

`SOLO=consolas castel/pruebas.sh` (la parte 66, `castel/pruebas_consolas.sh`): en
el anfitrión, con ASan y UBSan, `prueba/nes_pruebas.sh` y `prueba/sms_pruebas.sh`
(CPUTEST, las MAPTEST, la traza de 386, nestest si está bajado; la prueba nuestra
del Z80 `prueba/z80_prueba.s` con sus 78 sumas, que son las del Z80 de 386,
VDPTEST, TMSTEST, MAPTEST, zexdoc y zexall si están; Cometas y Buzo punto por
punto; el sonido; PAL); hacer.sh y el paquete; y en QEMU: el menú Inicio con
los dos y sus iconos; Cometas y Buzo con el guion de 386 (la suma de cada imagen
es la del anfitrión y lo que se ve en la pantalla es esa imagen, punto por
punto); el sonido por la tarjeta sin cortes; un DualShock 4 de mentira
(`tests/tools/usbmando.py`) con MANDOS.NES, MANDOS.SMS y la nave de Cometas; la
pausa sola con un menú; Abrir cartucho; la Ñ como tecla de A; F11; el .SAV; y
sin el servicio de sonido. Hispa-Spectrum: en el anfitrión,
`prueba/zx_pruebas.sh` (los formatos dan la misma imagen, los ocho bancos, el
teclado y los tres joysticks, la duración del cuadro y la contención con
`zx_tiempo.s`, el altavoz y el AY, los errores en español, ninguna `.rom` en
el proyecto); en QEMU, con las ROM falsas: la primera vez pide las ROM (el
aviso y el diálogo) y las recuerda, la P del teclado español mueve la casilla,
F1, PRUEB128.Z80 con el guion (las sumas del anfitrión y la pantalla punto
por punto), el AY por la tarjeta sin cortes, el DualShock 4 de mentira como
Kempston y el joystick guardado por programa.

### La pantalla completa, tan fluida como la ventana (consolas 1.1)

En el Acer One 10 (Atom Z3735F, GOP de 800 x 600) los emuladores perdían
muchos cuadros a pantalla completa. Las causas, todas del sistema (valen
también para el escritorio y los juegos de Windows):

1. **La pantalla iba sin caché (UC).** Sus páginas eran normales (PAT 0), así
   que mandaba el MTRR del firmware, que deja la memoria de la gráfica sin
   caché: cada escritura de 4 octetos, un viaje suelto por el bus. Ahora
   (`combina.cas`) la entrada 1 de la PAT es WC (escritura combinada, como
   Linux) y la pantalla va con PWT; en los Intel de la familia 6 de antes del
   Core 2 (la errata de la PAT), un MTRR variable WC si la zona no la toca otro
   MTRR y está alineada. Lo que ha hecho, y lo que decían los MTRR, al
   registro del arranque. Nunca se lee de la pantalla (el brillo bajado de
   la tableta la leía: ahora se oscurece al copiar).
2. **Las copias iban hacia atrás.** `copiar_lienzo` usaba `std; rep movsd`
   siempre que el destino estaba por encima del origen, aunque fueran
   lienzos distintos: la pantalla (0xE0000000) y el doble búfer (el montón)
   siempre lo están, y lo de los programas (0x40000000) también. Hacia atrás
   no hay camino rápido de las cadenas. Ahora, solo si se pisan de verdad.
3. **Se componía lo tapado.** Cada trozo sucio copiaba el tapiz y todas las
   ventanas; ahora empieza por la de más adelante que lo tapa entero (sin
   transparencia ni esquinas): a pantalla completa, una copia en vez de dos.

En las consolas (1.1): **F9** (o Ver > Contador de cuadros, o `/FPS`) enseña
las imágenes por segundo, los cuadros de la consola, lo que tarda cada imagen y
si la pantalla es WC; cada parte (emular, pintar, subir, componer: la 250/9)
va al puerto serie y al registro del arranque (la 250/10), a los 5 s de
cambiar de modo y luego cada 30 s. A pantalla completa la imagen va a escala
entera, centrada con bordes negros (nítida y barata), o **estirada** con su
proporción (Ver > Pantalla completa estirada, o `/ESTIRAR`), con tablas de
columnas y filas (nada de dividir por punto).

Para medir: `pantalla=mide` en la línea del cargador apunta lo que cuesta
escribir la pantalla entera sin caché y con escritura combinada, hacia
delante y hacia atrás, en la RAM y leerla (la mejor de tres, en el TSC);
`pantalla=uc` la pone sin caché a la fuerza y `componer=antes` copia como
hasta la 0.8.16 (`pantalla=wb`: lo que digan los MTRR).

### Componer rápido de verdad (rama componer-rapido, para la 0.8.18)

La medida de Carlos en el Acer One 10 con la 0.8.17 (Hispa-System, F9):
a pantalla completa (1024 x 768 en 1280 x 800) 7 img/s, de ellos **103-123
ms en componer**; en ventana x2, 30-37 ms. Unos 40 MB/s: la pantalla seguía
**sin caché**, y el registro decía «WC por la PAT». La causa, un nombre
repetido: `combina.cas` dejaba en `Combina.bits_pantalla` los bits de las
páginas (8, el PWT: la entrada 1 de la PAT, la WC), pero `video.cas` tiene su
propio `bits_pantalla` (los bits por punto: 0 al poner el modo, luego 32) y
el compilador da siempre lo del propio módulo antes que lo importado. Así
que las páginas de la pantalla iban con la entrada 0 de la PAT (WB) y
mandaba el MTRR del firmware: UC. `pantalla=mide` tampoco lo veía (ponía los
mismos bits malos en «como queda»).

1. **Los bits de las páginas, con su módulo**: `Combina.bits_páginas` (el
   nombre ya no se repite) en `a_la_vista`, `mapea_alta` (páginas de 4 MB:
   el bit PAT sería el 12; se usa solo el PWT, la entrada 1) y la medida.
   Se cambia CR3 después (no hay páginas globales en esa zona).
2. **Se comprueba de verdad**: después de ponerlas se lee la entrada de la
   tabla, se calcula qué entrada de la PAT eligen (PAT, PCD, PWT) y se lee
   el MSR de la PAT: al registro, «pantalla: sus páginas (0x0000000B) eligen
   la entrada 1 de la PAT: WC (escritura combinada)». Si no es WC con la PAT,
   lo dice («¡y tenía que ser WC!») y la 250/9 y el F9 ya no dicen WC.
3. **El camino directo**: si una ventana opaca tapa todo un trozo sucio y
   no hay nada encima (ni otra ventana ni su sombra), lo suyo va de su lienzo
   a la pantalla, sin pasar por el doble búfer: a pantalla completa, una
   copia de 4 MB en vez de dos (y de ellas, solo una a la pantalla). La flecha
   y lo que tapa siguen por el doble búfer. El doble búfer queda atrasado en
   ese rectángulo y se pone al día solo cuando hay que leerlo (las piezas,
   Impr Pant). Una vez, al registro: «ventanas: una ventana que lo tapa todo
   va directa a la pantalla, sin pasar por el doble búfer».
4. Lo demás ya estaba: nunca se lee de la pantalla, las filas van enteras con
   `rep movsd` hacia delante (con WC el Atom junta las escrituras en líneas de
   64 octetos: no hace falta SSE2/`movntdq`, y el núcleo no guarda el estado
   SSE), y en ventana solo se compone lo sucio.

Lo esperado en el Acer: componer de ~110 ms a unos pocos ms; con emular,
pintar y subir (~10 ms) da para los 60 img/s del ritmo fijo del GOP.
Prueba: `Pruebas/Pendientes/Acer-One-10/Componer-1/` (`pantalla=mide` en la
línea del cargador). Batería: consolas (parte 1 de las rápidas: las páginas
WC y el camino directo; la imagen a pantalla completa punto por punto).

### Lo que falta

- Probarlo en el Acer One 10 con el Pro Controller por Bluetooth (la memoria
  `Pruebas/Pendientes/Acer-One-10/Consolas-1/`), y Hispa-Spectrum con las ROM
  y los `.z80` de Carlos (Yie Ar Kung-Fu, 128K).
- Hispa-Spectrum: la carga de las cintas «a la antigua» (los pulsos, para
  los cargadores protegidos que no pasan por LD-BYTES); el +2A/+3; el bus
  flotante; guardar instantáneas.
- Abrir un `.NES` o `.SMS` con dos clics desde Mi equipo (la asociación).
- Guardar el estado en cualquier momento; más cartuchos de NES (9, 10, 11, 71);
  la Game Gear.

## 14 untricies. Una sola ventana, el tope y PAQUETES de uno en uno (rama ventana-unica, «(VENTANA-ÚNICA)»)

Carlos, en la tableta (Acer One 10), el 27/11/2026: «He abierto 20 ventanas de
Wi-Fi y no sé cuántas de antivirus. No hay límite.» Cada clic en el icono de la
red o en el del Escudo abría otra ventana del mismo programa, y dos ventanas
bajando a la vez se pisaban la descarga. Lo arregla el núcleo, de forma general
(`castel/nucleo32/unica.cas`), no cada programa:

- **Una sola ventana.** Antes de lanzar (el escritorio: menú Inicio, dock,
  bandeja, iconos, Ejecutar; y la llamada 41, la de un programa que lanza otro
  suelto), si el programa es «de una sola ventana» y ya está abierto con esos
  argumentos, su ventana pasa delante (y sale si estaba minimizada) y no se abre
  otra. Si se acaba de lanzar y aún no ha hecho su ventana (15 s), tampoco: «se
  está abriendo». Lo son el Wi-Fi (REDWIFI), la red con el túnel (TAILSCAL
  /VENTANA), el Escudo (ESCUDO /VENTANA, con cualquier pestaña), «Programas y
  actualizaciones» (PROGRAMA, con cualquier pestaña; ACTUALIZ, que la abre, cuenta
  como ella), el Panel de control (uno por página: /FECHA, /RATON...), el
  Administrador de dispositivos, el Termómetro, «Dejar entrar a Claude» (SSHD
  /REMOTA), la Agenda del reloj, el Reloj, el volumen y Configuración de sonido,
  el Bluetooth y los usuarios. Un paquete puede decirlo de su acceso con
  `unica=si` en su .MNU. Un programa que se lanza a sí mismo con otros argumentos
  (el Termómetro con /MIDE) no se para. Las formas de fondo (/BANDEJA, /VIGILAR,
  /ARRANQUE) llevan otros argumentos: no cuentan.
- **El tope.** Lo que sí puede tener varias (Bloc, Pluma, Mi equipo, la
  Consola...) sigue igual, hasta 16 ventanas de programas (`TOPE_VENTANAS`;
  el gestor tiene ahora 32 en vez de 24, para que quepan las del escritorio): la
  siguiente da el aviso «Hay demasiadas ventanas abiertas (16). Cierre alguna
  para abrir otra.». También si quedan menos de 4 tareas libres («Hay demasiados
  programas en marcha») o menos de 8 MB («Queda muy poca memoria»). Desde la
  llamada 41, el programa recibe SIN_MEMORIA y el aviso lo da el escritorio. Los
  servicios no tienen tope.
- **PAQUETES de uno en uno.** La llamada 239, los cerrojos con nombre del núcleo
  (EBX = 0, tomarlo: da 0 si es suyo o el número de la tarea que lo tiene; 1,
  soltarlo; 2, quién lo tiene; ECX, el nombre, hasta 15 letras). PAQUETES toma
  «PAQUETES» antes de tocar nada (antes de CANCELA.TXT y de recuperar lo cortado);
  si lo tiene otro (otra ventana, el Escudo trayendo sus firmas, ACTUALIZ
  /BANDEJA), escribe «ya se está actualizando (lo hace la tarea N): espero a que
  acabe...» y espera (como mucho media hora). El cerrojo es de la tarea: si se
  acaba, aunque sea a la fuerza, deja de tenerlo (no queda un archivo de cerrojo
  viejo). Con un núcleo de antes, PAQUETES sigue como siempre.

Las pruebas: la parte 60 (`SOLO=unica`, `castel/pruebas_unica.sh`).

## 14 tertricies. El modo tableta y el teclado en pantalla (rama pentium-tableta, «(TABLETA)»)

Carlos, el 29/11/2026, con la Acer One 10 (una 2 en 1 con su teclado y su
touchpad acoplables): «Con el dedo va a ser muy raro hacerlo todo y el
teclado virtual va a ser una locura. ¿Creamos otra interfaz seleccionable
tipo Android? El usuario decide cuál le va mejor: el teclado de la tablet y
el touchpad, o teclado y ratón Bluetooth, o, fuera de casa y cara al
público, el modo tableta». Es otra forma de usar el mismo sistema, de diseño
propio (nada de Android ni de su aspecto), con los mismos programas.

| | |
|---|---|
| ![La pantalla de inicio del modo tableta](pentium/tableta-inicio.png) | ![Los ajustes rápidos](pentium/tableta-ajustes.png) |
| ![Abiertas: una tarjeta por programa](pentium/tableta-abiertas.png) | ![«¿Pasar a modo tableta?»](pentium/tableta-pregunta.png) |
| ![El teclado en pantalla, con la ventana subida](pentium/tableta-teclado.png) | ![Manteniendo la a: á à ä â ª](pentium/tableta-variantes.png) |
| ![Girada 90 grados, de pie](pentium/tableta-girada.png) | ![El teclado en pantalla, en vertical](pentium/teclado-vertical.png) |
| ![La letra «Muy grande»](pentium/tableta-muy-grande.png) | |

### La forma de uso

**Configuración › «Forma de uso»** (un icono nuevo del Panel de control;
`PANEL /FORMA`): tres botones grandes (el elegido, con su borde grueso y
«(elegido)»):

- **Escritorio**, el de siempre;
- **Tableta**;
- **Automático** (el de fábrica): con un teclado de verdad (el del 8042 de un
  portátil, uno USB —el acoplable de la Acer lo es— o uno Bluetooth) y un
  ratón o un touchpad, el escritorio; sin teclado, el cuadro grande
  **«¿Pasar a modo tableta?»** (Sí / No, seguir en el escritorio / No volver
  a preguntar), como en los 2 en 1. Se pregunta una vez cada vez que se quita
  el teclado; si se pasó a tableta por eso y vuelve el teclado, se vuelve al
  escritorio solo («Teclado conectado: el escritorio»).

El cambio es **en caliente**, sin reiniciar: las ventanas pasan a pantalla
completa y vuelven a como estaban (`Ventanas.pon_tableta`). Lo elegido se
guarda en `PANEL.INI` (`forma_de_uso=0|1|2`, `tableta_no_preguntar=1`); y
también desde el propio modo: «Al escritorio» de los ajustes rápidos pone la
forma de uso en Escritorio, y «Pasar a modo tableta» del menú del tapiz, en
Tableta. En la misma sección: el **tamaño de la letra y los iconos** del
modo tableta (Normal, Grande, Muy grande: `tableta_letra=`) y el teclado en
pantalla (**el corrector** y **la corrección automática**, cada uno sí o no:
`teclado_corrector=`, `teclado_autocorrige=`). Las claves de la llamada 174:
`AJ_FORMA` (32) a `AJ_EN_TABLETA` (37, solo leer: si va en tableta ahora).

### Lo que se ve

- **La pantalla de inicio**, a pantalla completa (es el tapiz: los programas
  van por encima): los programas con **iconos grandes** en rejilla, por
  **páginas** y agrupados como el menú Inicio (Accesorios, Oficina, Internet,
  Multimedia, Juegos, Sistema, Seguridad, Desarrollo, Programas de Windows,
  de terceros y Otros: una página o más por carpeta, con su nombre arriba y
  «(2 de 3)» si tiene varias). Se pasa de página **deslizando el dedo** a los
  lados o con las dos **flechas grandes** de los lados; abajo, un punto por
  página (el de la de ahora, **relleno y más grande**). Tocar un icono lo abre.
  La medida: la unidad «u» es lo corto de la pantalla por 15/136 (en una de 10
  pulgadas, lo corto mide unos 136 mm: u = 15 mm; en la Acer, 88 puntos; a
  800 x 600, 66); el icono mide u (Normal), 1,25 u (Grande) o 1,5 u (Muy
  grande), y su celda, algo más, con el nombre en dos renglones.
- **La barra de arriba**: a la izquierda, lo que se ve (el título de la
  ventana de delante, o «Inicio»); a la derecha, el Wi-Fi (las rayitas llenas,
  las de la señal; huecas, las demás), «BT» (y «BT (con)» con algo
  conectado), la batería («80 %», «(carga)» con el cable, y la pila llena
  hasta lo que queda) y la hora. **Tocarla despliega los ajustes rápidos**, en
  botones grandes: Wi-Fi (abre su ventana), Bluetooth (la suya), **Brillo**
  (100, 75 o 50 %: se oscurece lo que se ve; la luz de la pantalla la lleva
  el firmware), **- Volumen** y **+ Volumen**, **Giro** (automático o
  bloqueado, con acelerómetro), **Girar ya** (90 grados más, a mano: para
  cuando el sensor no va; deja el giro bloqueado), **Teclado** (el teclado en
  pantalla, aunque haya uno de verdad o no haya campo), **Configuración**,
  **Al escritorio** y **Apagar** (que pregunta: Apagar, Reiniciar o
  Cancelar). Lo que está puesto va **relleno de blanco, con la letra oscura,
  un borde amarillo grueso y su texto** («Conectado», «Automático», «A la
  vista»): no solo el color.
- **La barra de abajo**, fija, con tres botones grandes (dibujo y nombre;
  desde Tableta-2, cuatro: también «Teclado»):
  **Atrás** (cierra lo de encima: los ajustes, las abiertas, el teclado en
  pantalla, un menú; si no, pide cerrar la ventana de delante —el programa
  puede preguntar si guarda—; y en la pantalla de inicio, a la primera
  página), **Inicio** (recoge todas las ventanas: la pantalla de inicio; el
  logo del teclado hace lo mismo) y **Abiertas**: cada programa abierto en una
  **tarjeta grande** con su título y su miniatura (lo que tiene dentro,
  reducido); el de delante, con un borde amarillo grueso. Tocar la tarjeta lo
  trae; la **X grande** (blanca sobre rojo, con su borde), o **deslizar la
  tarjeta a un lado**, lo cierra; «Cerrar todas», arriba.
- **Los programas, a pantalla completa y sin marco** (ni título ni botones
  pequeños: `Ventanas.TABLETA`), entre las dos barras; su nombre va en la de
  arriba. Los cuadros (FIJA: «¿Guardar?», Configuración) siguen siendo
  cuadros, en el centro. Al volver al escritorio, cada ventana vuelve a su
  sitio y su medida (y la que estaba maximizada, maximizada).
- **Los gestos**: tocar (un clic), **mantener** el dedo 0,8 s (el botón
  secundario: el menú de lo que hay debajo), **arrastrar** (en un programa a
  pantalla completa, **lo desplaza**: cada 24 puntos de dedo, un paso de la
  rueda, a lo alto y a los lados; en la pantalla de inicio y en las tarjetas,
  deslizar) y deslizar entre páginas. Con el dedo no se ve la flecha (con un
  ratón, sí). La pantalla táctil de la Acer (i2chid.cas) y las USB (un
  digitalizador con «tocando»: `usbhid.cas`, `Raton.toque_de_fuera`; y, con
  «tabletausb» en la línea del cargador, la tableta de QEMU, para las pruebas)
  marcan el arrastre del dedo (`Raton.toque_arrastre`, en cada cambio de los
  botones) y el gestor lo hace rueda (`empieza_rodar`, `rueda_de_dedo`).
- **El giro**: con el acelerómetro (lo de la 0.8.15: `vigila_giro`), o «Girar
  ya», **las dos barras, la pantalla de inicio, las ventanas a pantalla
  completa y el teclado en pantalla se rehacen a la medida girada**
  (`Tableta.recoloca`, `Tecladop.recoloca_pantalla`): en vertical, los
  ajustes en dos columnas, una tarjeta por fila y el teclado más alto. En el
  escritorio, el menú del tapiz tiene ahora **«Girar la pantalla 90 grados»**
  (y «Pasar a modo tableta»).

### El teclado en pantalla (TECLADO.BIN, `castel/nucleo32/teclado`)

Un programa del anillo 3 en C (como Pluma 2), con la biblioteca de la
oficina: **el corrector de Pluma** (`oficina/comun/orto.c`, el mismo
DICCIO.DAT) y las letras DejaVu. Lo lanza el escritorio al arrancar (solo el
de la carpeta del sistema: `cargar_servicio`; es el único que puede teclear)
y se queda esperando: **sale solo al tocar un campo de texto y se va al
terminar** (el foco en otra cosa, Atrás u «Ocultar»). **Si hay un teclado de
verdad, no sale** (salvo «Teclado» en los ajustes rápidos). Sale en los dos
modos (también en el escritorio de una tableta sin su teclado).

- La **distribución española QWERTY con la Ñ**, teclas grandes (unos 10 mm
  de alto en una de 10 pulgadas; más con la letra Grande y Muy grande), en
  horizontal y en vertical. **Mayús**: una vez (la letra siguiente), dos
  seguidas fijas («BLOQ», con su raya); puesta, rellena y con borde grueso y
  «MAYÚS». Abajo: «123», **la @ y la \ a la vista**, el espacio, «,» «.» e
  Intro. «123»: los números y los signos (@ # € % & - + ( ) / * " ' : ; ! ?
  \ _); «#+=»: ~ | ^ ` { } [ ] < > ¡ ¿ º ª $ ° « » = ç · ½ y las flechas
  ◀ ▶ (mover el cursor).
- **Los acentos, manteniendo la tecla** (las que tienen un puntito arriba a la
  derecha): a → á à ä â ª; e → é è ë ê €; i → í ï ì î; o → ó ò ö ô º; u → ú
  ü ù û; n → ñ; c → ç; \ → |; «,» → ;; «.» → : …; «"» → « »; ! → ¡; ? → ¿;
  - → _; € → $. Salen en una fila encima de la tecla; se toca la que se quiere.
- **No tapa el campo**: el programa dice dónde está su campo con el foco (la
  llamada 260: `controles.cas` lo hace solo en `volcar()`, así que vale para
  todos los programas con controles; el Bloc y la Consola dicen el renglón del
  cursor) y, con el teclado a la vista, **la ventana sube** lo justo para que
  el campo quede encima (`Ventanas.mira_subida`); al irse el teclado, baja.
- **La barra de las palabras**, encima del teclado: **tres propuestas
  grandes** de la palabra que se escribe (las correcciones del corrector y
  **completar** la palabra: `orto_completa`, nuevo en `orto.c`, las palabras
  del diccionario que empiezan por lo tecleado, las más cortas primero);
  tocar una la pone **con un espacio**. A la derecha, «Ocultar».
- **La corrección automática**, al pulsar el espacio, un signo o Intro, **solo
  de lo muy seguro**: dos letras vecinas trocadas («qeu» → «que»), solo las
  tildes («telefono» → «teléfono») o una sola propuesta. Lo que lleva
  mayúsculas por dentro («aÑo») o cifras no se toca, ni lo que ya es una
  palabra («ano», «estas»). **Se deshace** con la tecla de borrar justo
  después o tocando «Deshacer: qeu» en la barra; la palabra queda como se
  escribió y **se aprende** (no se vuelve a corregir): va a las palabras del
  usuario, **`\DOCUMENT\PROPIAS.TXT`, las mismas de Pluma** (lo que se
  aprende en uno vale en el otro: se vuelven a leer al cambiar de campo).
- **La mayúscula al empezar una frase** (al empezar el campo, tras «. », «? »,
  «! » o Intro) y **el doble espacio: punto y espacio**.
- Todo eso se apaga en Configuración › Forma de uso (el corrector; la
  corrección automática).

**La pieza común del corrector**: lo que hacía Pluma con el diccionario
(buscar DICCIO.DAT en `\HISPA\PLUMA`, `\OFICINA`, la raíz...) y con
PROPIAS.TXT (leerlo, aprender una palabra y guardarla) se ha sacado de
`pluma/orto_pluma.c` a **`oficina/comun/orto_usuario.c`** (`orto_inicia_sistema`,
`orto_relee_propias`, `orto_aprende`): Pluma y el teclado usan lo mismo,
sin copias.

**Las llamadas** (`tecladop.cas`, `usuario.cas`):

| Llamada | Quién | Lo que hace |
|---|---|---|
| 260 | cualquier programa | el campo de texto con el foco de una ventana suya: EBX la ventana; ECX, un puntero a x, y, ancho y alto (de lo de dentro), o 0 si ya no hay (`Llamadas.campo_de_texto`) |
| 261 | cualquiera | el estado, en 24 enteros (ECX): si hay campo con el foco en la ventana activa y dónde está en la pantalla, lo que mide la pantalla, si va en tableta, si hay un teclado de verdad, los «Teclado» y los «Atrás» pedidos, los cambios de campo, el tamaño de la letra, el alto de la barra de abajo, el giro... |
| 262 | solo TECLADO.BIN | una tecla (EBX: la letra en la 437 de Hispa o una TECLA_...), a la cola del teclado (`Consola.tecla_en_pantalla`) |
| 263 | solo TECLADO.BIN | su ventana: EBX = 0, hacerla (ECX, el alto); 1, enseñarla o esconderla; 2, otro alto. Al pie, a lo ancho, sin marco y por delante; nunca es la activa (las teclas siguen yendo al programa del campo) |

### Cómo está hecho

- `tableta.cas`, en el núcleo: lo pinta todo con la letra suavizada
  (`letrasuave.cas` para Normal y Grande; `letragrande.cas`, nueva, para Muy
  grande: DejaVu en el renglón de 44, la hace `hazletrasuave.py`), en
  ventanas del núcleo sin marco y por delante (las dos barras, los ajustes,
  las abiertas, la pregunta); la pantalla de inicio, en el tapiz (le llega por
  la ventana del fondo del escritorio). Lo que pide (abrir un programa, apagar,
  girar, volver al escritorio) lo deja en `pedido` y lo hace el escritorio
  (`atiende_tableta`); la lista de los programas, por carpetas, es la del menú
  Inicio (`Inicio.lista_tableta`).
- `ventanas.cas`: la bandera **TABLETA** (sin marco y a pantalla completa
  entre `arriba_tableta` y `alto_barra`), `pon_tableta` (todas, en caliente;
  las nuevas, al hacerse), la subida para el teclado, el desplazamiento con el
  dedo, las miniaturas y el **brillo** (`atenuar`, al pasar a la pantalla).
- `escritorio.cas`: `vigila_forma` (cada segundo: la forma de uso, si hay
  teclado y ratón, la pregunta), `pasa_a_tableta` y `pasa_a_escritorio` (la
  barra de tareas y el dock, fuera o dentro), `lanza_teclado`.
- Los registros, por el puerto serie: «tableta: icono NOMBRE en (X, Y)»,
  «tableta: ajuste NOMBRE en (X, Y)», «tableta: campo de texto en...»,
  «teclado: tecla NOMBRE X Y»... (las pruebas tocan ahí: `probar.sh`
  `:tocaicono`, `:tocaen`, `:tocatecla`).

### Las pruebas (la parte 65, `SOLO=tableta`, `castel/pruebas_tableta.sh`)

1. El teclado en el anfitrión (`teclado/prueba.c` con `tp_anfitrion.c`: un
   campo de mentira; ASan y UBSan): «año\@ áéí» sin el corrector (los acentos,
   manteniendo); «qeu tal estas» → «Que tal estas» con él; las propuestas
   («Qu» → Que, Qui, Qué); deshacer (borrar justo después y «Deshacer»); el
   doble espacio; «aÑo» sin tocar; «telefono,» → «Teléfono,»; las páginas; y
   sus capturas (letras, variantes y en vertical).
2. QEMU, Forma de uso = Tableta, con la tableta de QEMU como pantalla táctil
   (`tabletausb`; probar.sh la toca por QMP: `:toca`, `:mantiene`,
   `:desliza`...): la pantalla de inicio; tocar un icono abre el Bloc a
   pantalla completa y sin marco; Abiertas y su X; deslizar de página;
   arrastrar el dedo desplaza un programa; los ajustes rápidos; «Girar ya»
   (600 x 800, con todo a la medida); «Al escritorio» en caliente (y
   PANEL.INI).
3. QEMU, Automático y sin 8042 (sin teclado): la pregunta; Sí; enchufar un
   teclado USB (`device_add usb-kbd`): el escritorio; quitarlo: la pregunta
   otra vez; «No volver a preguntar» (y PANEL.INI).
4. QEMU, el teclado en pantalla sin teclado de verdad: sale al tocar el campo
   de CAMPOS.BIN (`ucampos.cas`, «Prueba del teclado en pantalla»: el campo
   abajo del todo), la ventana sube, «año\@ áéí» tecla a tecla (y las tildes
   manteniendo); con el corrector, «qeu tal estas» → «Que tal estas» y las
   propuestas; y el escritorio girado 90 grados desde el menú del tapiz.

### Tableta-2: lo que dijo la Acer de verdad (29/11, «(TABLETA-2)»)

| | |
|---|---|
| ![Pluma 2: tocar el documento saca el teclado, con la base puesta](pentium/tableta-pluma.png) | ![En la base: derecha, con la barra abajo](pentium/tableta-base.png) |

La primera prueba en la Acer (Tableta-1): Atrás, Inicio, Abiertas y el brillo,
bien. Lo que no:

- **El teclado en pantalla no salía en Pluma.** Dos causas, las dos
  arregladas: (a) con la base puesta hay un teclado de verdad y no salía; ahora,
  **en el modo tableta, sale al tocar un campo con el dedo aunque haya teclado**
  (como Windows en modo tableta: la llamada 261 dice, en el 19, si lo último ha
  sido un dedo; en el escritorio sigue sin salir con teclado), y se esconde al
  teclear en el de verdad. Y en la barra de abajo hay un **cuarto botón,
  «Teclado»**, para sacarlo y quitarlo a mano (con el teclado a la vista va
  relleno de blanco, con borde amarillo y «Teclado (sí)»). (b) El área de
  escribir de Pluma no es un campo de `controles.cas` y no avisaba: ahora
  **tocar donde el programa pone la «I» de escribir** (la forma del puntero
  P_TEXTO, la llamada 177: Pluma, Cuentas, el Navegador...) **es un campo**: el
  gestor lo mira un momento después del toque (`mira_campo_auto`: el programa
  pone la forma al ver la flecha ahí) y lo toma como el campo de esa ventana
  (el renglón tocado, a lo ancho), salvo que el programa diga el suyo con la
  260.
- **Los ajustes rápidos solo se cerraban con Atrás.** Ahora son como un menú:
  **tocar fuera** los cierra (y ese toque no hace nada más:
  `Ventanas.emergente_traga`), **tocar otra vez la barra de arriba** también, y
  **deslizar hacia arriba** los recoge. Los menús emergentes y las listas
  desplegables ya se cerraban tocando fuera.
- **Al ponerla en la base, la pantalla seguía girada** (la barra de tareas en
  vertical, a la derecha). Ahora el teclado de la base cuenta cuando lleva **2 s
  igual** (los contactos rebotan: `teclado_estable`) y entonces: «**base
  acoplada**» o «**base quitada**» en el puerto serie y en ARRANQUE.TXT (que se
  guarda al momento); con la base, **la pantalla vuelve a 0 grados** (el
  tamaño, la barra de tareas abajo, el tapiz: todo a 800 x 600 o lo que mida) y
  **el acelerómetro no la mueve** (inclinada en la base dice cosas raras; a
  mano, «Girar ya» o el menú del tapiz, sí); y en Automático, vuelve el
  escritorio.
- **La base no se veía al volver a ponerla** (el ARRANQUE.TXT de Carlos: el
  concentrador 05E3:0608 en el puerto 2 del xHCI, con el teclado y touchpad
  06CB:2968; al quitarla, «se desenchufa», bien; al ponerla, nada). Ahora
  `usbcal.cas` mira también **los puertos del xHCI con algo enchufado y sin
  aparato aunque no avisen** (sin el aviso de cambio, CSC): a los 2 s, se
  enumera («usb: el puerto N tiene algo enchufado que no ha avisado (intento
  K): se enumera»; hasta 8 veces, cada 3 s); y lo que se enchufa tiene que
  seguir enchufado 150 ms más antes de enumerarlo (los rebotes).
- **ARRANQUE.TXT se cortaba**: el registro era de 12.000 letras y se llenaba
  (acababa en «i2c»); ahora es de 48.000, y el escritorio lo vuelve a guardar
  cada 30 s si ha crecido (y en cada «base acoplada / quitada»).

Las pruebas (la parte 65): la 3 gira la tableta 90 grados antes de enchufar
el teclado USB (QEMU, `device_add usb-kbd`): «base acoplada», 0 grados, el
escritorio con la barra abajo (su captura) y ARRANQUE.TXT con las dos líneas;
la 5, nueva: **Pluma** con el 8042 (un teclado de verdad, como la base):
tocar el documento saca el teclado en pantalla y se escribe; «Teclado» lo
quita y lo saca; los ajustes se cierran tocando fuera, tocando la barra y
deslizando; y la 6, la base como en la Acer (un concentrador USB en el xHCI
con el teclado detrás): puesta, quitada y puesta otra vez, «base acoplada»
las dos veces. 49 bien, 0 mal. Los programas de la oficina de Hispa-386
(los .HVP, en HVPRUN) no dicen dónde se escribe: con ellos, el botón
«Teclado».

### Tableta-3: el giro nervioso, los toques y las tuberías (29/11, «(TABLETA-3)»)

Con Tableta-2 la base ya va (quitarla y ponerla, dos veces: «base acoplada»
y «base quitada»). El ARRANQUE.TXT de la Acer dijo tres cosas más:

- **El giro, nervioso**: el acelerómetro saltaba sin parar entre «plana»,
  «derecha» y «girada 270 grados» con lecturas casi iguales (X -3 Y -30 Z -50
  frente a X -3 Y -34 Z -57). Ahora `acel.cas` lee cada cuarto de segundo con
  **histéresis**: para quedar «plana» hace falta menos de 24 de lado (3/8 de
  g) y para dejar de estarlo, más de 40; para pasar de de pie a tumbada (o al
  revés), el otro eje tiene que ser vez y media mayor (unos 56 grados en vez
  de 45: **22 grados de banda muerta**); y **la postura nueva tiene que
  mantenerse 1 s** (cuatro lecturas). «Plana» no cambia el giro: se queda el
  último. Al registro, solo lo que de verdad cambia la pantalla («... (estable
  1 s)»); el escritorio gira en cuanto se lo dice.
- **Los toques**: muchos «mantenido: el botón secundario» y luego «2 s sin
  saber del dedo». Se perdía el informe de levantar el dedo: los informes más
  largos que lo que se lee (el máximo de su descriptor, o lo que cabe) se
  tiraban como «malos», y con ellos los de soltar. Ahora **lo leído se mira**
  (el primer dedo va al principio: «i2c-hid: informe de N octetos (se leen M):
  se mira lo leído», las 4 primeras veces); solo es malo un largo de menos de
  2 (y se apuntan sus primeros octetos, las 8 primeras veces). Con el dedo
  puesto llega un informe cada pocos ms: **si en 150 ms no llega ninguno, el
  dedo se ha levantado** (antes, 2 s; si era un toque, su clic). **Mantener**:
  0,6 s sin moverse más de unos 10 puntos (antes, 0,8 s y el 2,5 % de la
  pantalla: 32 puntos en la Acer). Lo mismo para las pantallas táctiles USB.
- **Las tuberías**: «0 informes de teclados y ratones, 9 fallos de sus
  tuberías» a los 30 s, tras quitar la base. Eran los fallos de la tubería del
  teclado desde que se desenchufa hasta que usbcal.cas lo ve (medio segundo):
  ahora, al soltarlo, se descuentan los que llevaba seguidos desde su última
  lectura buena.

Las pruebas: la parte 61 (`pruebas_tactil.sh`, «tactilsim=acer»: de 4 a 12 s
el acelerómetro de mentira salta como el de la Acer; ni un giro de más) y la
65 (la base en el xHCI: a los 30 s, 0 fallos de las tuberías).

### Tableta-4: el touchpad de la base (29/11, «(TABLETA-4)»)

Con Tableta-3, Carlos: «Todo genial» (el giro estable, los toques y la base).
Quedaba **el touchpad de la base, a trompicones** (un ratón USB iba fino). Es
el Synaptics 06CB:2968 por USB (interfaz 1, de ratón de arranque), un
**touchpad de precisión** (PTP): su descriptor tiene el informe 2, de ratón
relativo, y el 3, los dedos (digitalizador 0D:05, X de 0 a 1051, Y de 0 a
571, el tiempo de escaneo, cuántos dedos, el botón); el «modo de entrada»
(0D:52) va en la característica 4 (en su colección 0D:0E, «Device
Configuration»); la 8 lleva «Contact Count Maximum» y «Pad Type», y la 7, el
certificado de Synaptics. Iba en el protocolo de arranque: 3 octetos, a
tirones.

Ahora, como Windows y Linux (`usbhid.cas`, `prepara_ptp`): si un ratón USB es
un touchpad de precisión, **el protocolo de informes** (SET_PROTOCOL 1) y
antes, como Windows, **la característica 8** (GET_REPORT: cuántos dedos como
mucho), y **el modo de entrada a 3** (SET_REPORT de la característica en la
que esté, la 4 en el de la Acer: `Hiddesc.pon_modo_usb`); y sus dedos (el primero, cuántos y el botón:
`Hiddesc.botones_toque`) van **al mismo analizador que los Synaptics PS/2**
(`touchpad.cas` por `Raton.tp_de_usb`): la aceleración suave, tocar para hacer
clic (con dos dedos, el secundario; con tres, el del medio), dos dedos para la
rueda, los bordes y «quieto mientras se escribe», con lo de Configuración >
Ratón > Touchpad. Sus medidas se pasan a las de un Synaptics (4000 de ancho,
Y hacia arriba). Si no acepta el modo, va como un ratón (y lo dice).
ARRANQUE.TXT, a los 30 s: «el touchpad de precisión: N informes de los dedos
(hasta M en un segundo) y K de ratón».

Y lo de la FocalTech: los largos sin sentido (1, 12288, 51200, 65295...: lo
que da sin nada listo) son «aún no hay informe» (ni malos ni apuntados más de
dos veces).

La prueba (la parte 65, la 7): un touchpad de precisión de mentira por
usb-redir (`tests/tools/usbmando.py ptp`, con **el descriptor del de verdad**,
sacado del ARRANQUE.TXT de la Acer: sus 256 primeros octetos de 379, con sus
colecciones cerradas): le llegan el SET_PROTOCOL, el GET_REPORT de la 8 y el
SET_REPORT del modo en la 4; un dedo a la derecha mueve
la flecha y un toque con dos dedos saca el menú del tapiz.

### Lo que falta

- El brillo de verdad (la luz de la pantalla): sin ACPI no se sabe mover; es
  oscurecer lo que se ve.
- Varios dedos (pellizcar para agrandar, dos dedos para desplazar): la
  pantalla de la Acer da dos dedos; se lee el primero.
- La mayúscula al empezar sabe lo que se ha escrito con el teclado en
  pantalla, no lo que ya había en el campo.

## 14 quatertricies. Formatear y particionar (rama explorador-discos, «(DISCOS)», la 0.8.16)

Carlos, el 29/11/2026: crear particiones y formatear memorias USB, tarjetas SD y
discos dentro del explorador, como en Windows, y desde la Consola.

- **Mi equipo.** El botón secundario en una unidad lleva «Formatear...» y
  «Particiones...» (y Herramientas, «Discos y particiones...»). *Formatear*: el
  sistema de archivos (FAT32, o FAT16 hasta 2 GB; exFAT y NTFS no, porque el
  núcleo no los escribe), la etiqueta, «Formato rápido» (sin él, cada sector se
  escribe a cero y se lee: los que fallan quedan como malos en la FAT) y la
  barra. Si la unidad tiene algo, se dice en rojo («Se borrará todo lo que hay
  en X:») y hay que escribir BORRAR para «Empezar». *Particiones*: el disco (un
  desplegable con todos), su tabla (MBR o GPT, o en blanco, o un volumen sin
  tabla), cada partición (desde, tamaño, lo que lleva: FAT12/16/32, NTFS, exFAT
  u otra clase; su etiqueta y su unidad) y los trozos sin usar; «Crear...» en
  uno de ellos (el tamaño en MB, el formato y la etiqueta: la crea y le da
  formato), «Borrar...» (con BORRAR escrito), «Formatear...», «Hacerla activa»
  (MBR) y «Tabla MBR nueva» / «Tabla GPT nueva» en un disco sin particiones (si
  es un volumen sin tabla, con BORRAR). Nunca se cambia el tamaño de una
  partición.
- **La Consola.** `FORMATEAR X: [/FAT16 | /FAT32] [/ETIQUETA:NOMBRE] [/COMPLETO]`
  y `PARTICIONES [n [CREAR [MB] [/FAT16|/FAT32] [/ETIQUETA:X] | BORRAR k | ACTIVA k
  | TABLA MBR|GPT]]` (FORMATEA.BIN y PARTICIO.BIN: el intérprete deja en ocho
  letras los nombres largos, como DESCARGAR). Lo mismo que Mi equipo, con S/N o
  BORRAR escrito.
- **La seguridad, en el núcleo (la llamada 251).** Para escribir, un programa
  «toma» el disco (251, 2): solo en modo administrador (la 157: el núcleo lo
  pregunta; con usuarios, solo un administrador, con su contraseña), nunca el
  disco de la unidad del sistema, ni uno con un sistema en su raíz (la memoria
  de arranque), ni un CD o una imagen, ni uno desde el que hay una imagen
  montada, ni sin «escritura»; y no con archivos abiertos en él. Al tomarlo, lo
  pendiente de sus unidades va al disco y se desmontan (las ventanas reciben
  EV_UNIDADES); desde ahí, en él solo escribe esa tarea (`Discos.ocupado`: lo
  mira `escribir_sectores`, así que ni la FAT, ni INSTALAR, ni otro programa
  en modo administrador). Al soltarlo (251, 3), o si la tarea acaba sin
  soltarlo, el núcleo mira otra vez su tabla y monta lo que haya; la unidad que
  empieza donde empezaba una de antes, con su letra (`Unidades.vuelve_a_montar`).
  Sin el modo administrador se leen las tablas, de sector en sector: el
  primero (el MBR, o el de arranque de un volumen sin tabla), lo de antes de la
  primera partición de un MBR, la cabecera y las entradas de una GPT (antes de
  su primer sector usable) y su copia del final (después del último), y el
  primero de cada partición: para ver las particiones; nada de dentro de un
  volumen. (Integración 0.8.16: antes valían los 34 primeros y los 34 últimos
  de cualquier disco, y en un MBR o un disco sin tabla eso es de los archivos
  de un volumen; ni la visita de la consola remota, y el pedido se copia una
  vez, como en la 0.8.15.) 251, 0: dónde empieza la unidad de una letra; 251, 1:
  ¿se puede?, con el motivo (AD_...); y `Info_unidad.relleno[1]` lleva su disco
  (más uno).
- **Lo común** (`particiones.cas`): leer la tabla (lo que tenía INSTALAR, que ahora
  lo usa de aquí, con la misma FAT32), los trozos sin usar alineados a 1 MB, la
  GPT con sus dos copias y su CRC-32 (128 entradas de 128 octetos; una GPT de
  otra medida se ve, pero no se cambia), los identificadores del pozo del azar,
  la clase del MBR que va con el formato (0Ch FAT32, 0Eh FAT16), y el formato
  FAT16 (4 reservados, 512 entradas en la raíz, los clusters de la tabla de
  Microsoft) y FAT32 (el de INSTALAR; de 32 GB arriba, clusters de 32 K).

Las pruebas: la parte 67 (`SOLO=discos`, `castel/pruebas_discos.sh`), con
fsck.fat, mtools, sfdisk y sgdisk.

## 14 quinquetricies. NTFS y exFAT (rama pentium-ntfs-exfat, «(NTFS-EXFAT)»)

> (NTFS-ESCRITURA, 30/11/2026, rama `ntfs-escritura`) **NTFS ya se escribe**
> (`ntfsesc.cas`): crear, escribir, borrar, cambiar de nombre, carpetas, con el
> volumen marcado sucio mientras hay algo a medias y nunca en un volumen sucio, en
> hibernación o con el diario a medias. Todo, en [NTFS.md](NTFS.md); las pruebas, la
> parte 69 (`SOLO=ntfsescritura`). Lo de abajo, «de solo lectura», es de antes.

Carlos, el 29/11/2026: leer NTFS (los discos de Windows) y leer y escribir exFAT
(las tarjetas SD y las memorias USB de 64 GB en adelante), como unidades más, en el
Explorador, en Mi equipo y en la Consola.

Todo está escrito desde cero con la documentación pública de los dos formatos (la
norma de exFAT que publica Microsoft; para NTFS, lo que se sabe de su formato en
disco); no lleva nada de ntfs-3g, de Linux ni de ReactOS.

### Cómo está hecho

`fat.cas` sigue llevando los archivos abiertos de todos los volúmenes (los
manejadores, el cerrojo, la posición). Un volumen que no es FAT (`es_volumen`
falso) se prueba con `Exfat.monta` y, si no, con `Ntfs.monta` (`monta_ext`); en su
ficha queda `ext` = `EXT_EXFAT` o `EXT_NTFS`, y la clase, **64** (exFAT: «FAT64») o
**7** (NTFS: su clase en el MBR). Cada llamada pública de `fat.cas` (abrir, leer,
escribir, cortar, las entradas de una carpeta, borrar, cambiar de nombre, los
atributos, las carpetas, los clusters libres, «quitar con seguridad», los trozos
de un archivo para las imágenes de disco) mira `ext` lo primero y se lo pasa a
`exfat.cas` o a `ntfs.cas`, que guardan lo de cada archivo abierto en **su ficha
del mismo número que el manejador**. `nombres.cas` es lo común: las 128 letras de
arriba de la página 437, ida y vuelta con Unicode; una letra que no está sale como
«_» (una mayúscula con acento que la 437 no tiene, Á, Í, Ó, Ú..., su minúscula), y
al buscar un nombre, un «_» vale por una letra que no está en la 437 (así se abre lo
que se ve); el nombre 8+3 de cada nombre largo (DOCUME~1.TXT, como Windows: por él
también se abre); y las fechas de NTFS (cientos de nanosegundos desde 1601) en el
formato de la FAT.

`unidades.cas` solo cambia en la clase 07 del MBR (la GPT ya probaba todas sus
particiones) y en que la unidad del sistema nunca es exFAT ni NTFS (el sistema lo
arranca GRUB, de una FAT). Así, las particiones NTFS y exFAT **se montan solas al
arrancar y al enchufar** (la memoria USB en caliente pasa por el mismo
`monta_disco`), con las letras de siempre.

**exFAT** (`exfat.cas`):

- El arranque: «EXFAT   », los 53 octetos a cero, los tamaños y los sitios (que
  caben, que la FAT cabe, que el montón de clusters no se sale), y **la suma de los
  11 primeros sectores** (si no cuadra, se monta de solo lectura). Sectores de 512
  a 4096 (todo se lleva en los de 512 del disco).
- La raíz: el **mapa de bits** (el que manda: un cluster está en uso si su bit está
  a 1), la **tabla de mayúsculas** (comprimida: 0xFFFF y un número son tantas
  letras que se quedan como están; se guardan las 0x600 primeras, con su suma) y la
  etiqueta.
- Las carpetas: **conjuntos de entradas** de archivo (0x85), flujo (0xC0) y nombre
  (0xC1, 15 letras de UTF-16 cada una), con **su suma**; un conjunto con la suma
  mal, o con una secundaria crítica que no se conoce, no se ve.
- Las cadenas **sin FAT** (NoFatChain: los clusters, seguidos) y con FAT. El
  **tamaño de 64 bits**: los programas ven los primeros 4 GB de un archivo más
  grande (la llamada de mover va en 32 bits) y su tamaño, 4 GB menos 17 octetos; en
  `Entrada.tamaño` va 0xFFFFFFFF y en `Entrada.cluster` los 32 bits de arriba (el
  Explorador dice «4 GB o más»). Un archivo así no se abre para escribir (sí para
  vaciarlo: PARA_CREAR), con el motivo «mide más de 4 GB». Lo que pasa de
  ValidDataLength se lee a cero (y al abrirlo para escribir, se pone a cero de
  verdad).
- Escribir: crear (con nombres largos, acentos y ñ: los que no valen son los de
  control y `" * / : < > ? \ |`, y los que acaban en punto o espacio), escribir,
  alargar, cortar, borrar, cambiar de nombre (también de mayúsculas, y a otra
  carpeta: en exFAT las carpetas no llevan «..»), las carpetas y los atributos. Un
  archivo nuevo va **sin FAT** mientras sus clusters vayan seguidos; si el siguiente
  está ocupado, su cadena **pasa a la FAT** entera. El mapa de bits, la FAT, la suma
  del conjunto y la del nombre (con la tabla de mayúsculas del volumen) quedan
  siempre bien. Una carpeta que se llena crece un cluster (a cero) y su conjunto lo
  dice; la raíz, por la FAT.
- **Sucio**: antes de cambiar nada se pone el bit de VolumeFlags (en el sector de
  arranque; no va en su suma) y se asienta; al acabar cada cosa, si no queda nada
  abierto para escribir, todo va al disco, se quita y se pone PercentInUse. Si ya
  estaba sucio al montarlo, se deja, para que Windows lo revise (Mi equipo lo dice).
- De solo lectura: TexFAT (dos FAT), una revisión que no es la 1.x, MediaFailure, la
  tabla de mayúsculas o la suma del arranque mal, o un volumen que dice ser más
  grande que su disco.

**NTFS** (`ntfs.cas`), de **solo lectura**:

- El arranque («NTFS    », sectores de 512 a 4096, clusters de hasta 2 MB, los
  registros de la MFT de 1 K a 4 K y los de índice hasta 16 K) y la **MFT**, con
  sus trozos (los de `$MFT`, también por su `$ATTRIBUTE_LIST`). Cada registro FILE e
  INDX, con sus **correcciones de secuencia** (cada 512 octetos, los dos últimos
  han de ser el número de secuencia y se cambian por los de verdad; si no cuadra,
  el registro está roto y no vale).
- Los **atributos residentes y no residentes**, con sus **data runs** (la longitud
  y el desplazamiento con signo, de 1 a 8 octetos; los dispersos, sin
  desplazamiento) y **`$ATTRIBUTE_LIST`**: un atributo que está en otro registro, o
  partido en varios (un archivo muy partido o con muchos nombres).
- `$FILE_NAME`: los nombres largos en UTF-16; los del espacio de nombres **DOS** (los
  8+3 que Windows hace de más) no se enseñan, pero se puede abrir por ellos;
  `$STANDARD_INFORMATION` (los atributos de DOS) y `$DATA`.
- Las carpetas: el índice `$I30`, **`$INDEX_ROOT` y los registros INDX de
  `$INDEX_ALLOCATION`** (con su `$BITMAP`). Se busca **bajando por el árbol B+**
  (comparando como el índice: en mayúsculas, con `$UpCase`, letra a letra) y, si
  así no está, uno a uno (por si la tabla de mayúsculas no es la de siempre, y para
  los nombres con «_» o «~»). La lista de una carpeta va bloque a bloque (la raíz y
  cada INDX en uso), sin los archivos del sistema (`$MFT`...).
- **Comprimidos** (LZNT1, por unidades de 16 clusters: una unidad con todos sus
  clusters va tal cual; sin ninguno, a cero; si no, comprimida, trozo a trozo de
  4096) y **dispersos** se leen bien; lo que pasa de lo inicializado, a cero.
- Los **cifrados** (EFS) se ven en la lista pero no se abren: DENEGADO, y el
  programa dice «está cifrado (EFS, de Windows): no se puede abrir».
- Un volumen **sucio** (`$Volume`) o **en hibernación** (`\hiberfil.sys` empieza
  por «hibr»: Windows apagado con el «inicio rápido») se monta igual, de solo
  lectura, y se dice (al arrancar, en Mi equipo y en sus propiedades).
- Toda escritura se niega: PROTEGIDO, con el motivo **«NTFS: solo lectura en esta
  versión»**.

**El motivo** (la llamada **252**): cuando el error no lo dice todo, `fat.cas`
apunta el motivo (de qué tarea y con qué error); `Llamadas.texto_error` lo pide
(`motivo_del_error`) si el error es PROTEGIDO o DENEGADO, y dice «NTFS: solo
lectura en esta versión», «está cifrado (EFS...)» o «mide más de 4 GB...». Así lo
dicen todos los programas que usan `texto_error` (COPY, TYPE, Mi equipo...) sin
cambiarlos; con un núcleo de antes, la 252 da error y sale el texto de siempre.

**Robustez y seguridad.** Un disco hecho a propósito para romper no puede colgar
ni corromper el núcleo: cada tamaño, desplazamiento y longitud (del arranque, de un
registro, de un atributo, de un run, de una entrada de índice, de un conjunto de
entradas) se mira antes de usarlo; ningún sector fuera del volumen (ni del disco);
las cadenas de la FAT no pasan de los clusters del volumen (un bucle se corta); una
carpeta exFAT, de 256 MB como mucho; el árbol de un índice, 24 niveles; una lista
de atributos, 16 K; las rutas, 64 trozos; un LZNT1 que no tiene sentido, error. Se
ha probado con discos estropeados al azar (`fsprueba/estropea.py`).

**Lo que se ve.** Al arrancar: «disco 0: ..., NTFS (de solo lectura), exFAT
(SATA).» y «unidades: C: (disco 0, SATA, NTFS) D: (disco 0, SATA, exFAT)»; al
enchufar una memoria, «recién enchufado, W: (exFAT)». En Mi equipo, debajo de lo
libre, «NTFS, solo lectura» o «exFAT» (y «en hibernación» si lo está); en sus
propiedades, «Sistema de archivos: NTFS (de solo lectura en esta versión)» o
«exFAT», y si estaba sucio o en hibernación. `Info_unidad.clase` es 64 o 7, y
`relleno[0]`, 1 si estaba sucio y 2 si en hibernación. La orden `disco` de la
consola del núcleo dice «sistema de archivos: exFAT...».

**Formatear en exFAT** (para cuando se junte con la rama explorador-discos): lo
que hace falta está en `fsprueba/exfat.py haz` (la misma cuenta del tamaño de la
FAT y del montón alineado a su cluster, el mapa de bits, la tabla de mayúsculas
comprimida con su suma, la raíz con el mapa, la tabla y la etiqueta, y las dos
regiones de arranque de 12 sectores con su suma); pasarlo a `particiones.cas`
es escribir esos sectores con `escribir_disco`, como su FAT32, y la clase 07 en el
MBR (en la GPT, «Microsoft basic data»). Clusters: 4 K hasta 256 MB, 32 K hasta
32 GB y 128 K por encima (los de Windows).

### Las pruebas

La parte 68 (`SOLO=ntfsexfat`, `castel/pruebas_ntfsexfat.sh`):

1. **En Linux, con corre32** (`nucleo32/fsprueba`: `exfat.cas`, `ntfs.cas` y
   `nombres.cas` con un `Discos` de mentira, sobre un archivo de imagen; el
   programa `fsprueba.cas` lo lee todo con su CRC-32 a trozos de 60000 y de 3001, y
   escribe, borra, cambia de nombre...). En el VPS no hay mkfs.exfat ni fsck.exfat
   (y no se instala nada): **`fsprueba/exfat.py`** hace los volúmenes exFAT y los
   comprueba como un fsck (la suma del arranque, la tabla de mayúsculas, cada
   conjunto y su nombre, las cadenas, ningún cluster de dos, el mapa de bits justo,
   limpio). NTFS, con mkntfs y ntfs-3g (`fsprueba/hazntfs.py`: ñ y acentos, 2000
   archivos en una carpeta, comprimidos, disperso, `$ATTRIBUTE_LIST` con 41
   nombres para un archivo, uno «cifrado» con la marca puesta a mano, sucio, en
   hibernación, en una partición, clusters de 512 a 64 K). `fsprueba/compara.py`
   compara lo leído con lo que hay. Y discos estropeados al azar: ni se cuelga ni
   se sale.
2. **En QEMU**: un disco SATA con una partición NTFS y otra exFAT de 6 GB con un
   archivo de 4,7 GB: las dos se montan con su letra; **FSMIRA** (`ufsmira.cas`,
   solo para las pruebas) lo lee todo por las llamadas de siempre y cuadra; lo de
   al lado de los 4 GB se lee bien; escribir en NTFS da «NTFS: solo lectura en esta
   versión»; COPY (de lo comprimido y lo disperso de NTFS a exFAT), MD, REN, DEL,
   ECHO y 300 archivos a una carpeta nueva, y `exfat.py` lo da por sano y con lo
   escrito.
3. Una memoria USB exFAT **enchufada en marcha**: W:, se lee y se escribe, y
   quitada con seguridad, sana.
4. Un disco estropeado: el núcleo sigue.
5. Sin «escritura»: en exFAT no se escribe ni un sector.

### La memoria de prueba (Acer One 10)

`tools/mkprueba_ntfs_exfat.sh`: la memoria de siempre (`usb.sh` con
`PRUEBA_NTFS_EXFAT=1` y las SD/eMMC del Acer, `INSTALADO_SDHCI`), con
«escritura=usb» (en la SD y el eMMC no se escribe) y, detrás, una partición NTFS y
otra exFAT de prueba ya llenas, y FSMIRA.BIN. Sus entradas: el escritorio sin
ACPI, el intérprete de órdenes y el escritorio sin mirar el eMMC ni la SD. Va a
`Pruebas/Pendientes/Acer-One-10/NTFS-exFAT` con su LEEME.TXT.

### Lo que falta

- Escribir en NTFS.
- Leer más allá de los 4 GB de un archivo (hace falta una llamada de mover de 64
  bits) y escribir en uno de más de 4 GB.
- Formatear en exFAT (arriba: lo que hace falta).
- NTFS: los flujos con nombre (ADS), los puntos de reanálisis (los enlaces y las
  uniones de Windows se ven como lo que son, sin seguirlos) y las cuotas.

## 15. Las pruebas

`castel/pruebas.sh` (las partes 8 a 14; `SOLO=32 ./pruebas.sh` hace solo esas y la
de los errores; `SOLO=06`, solo la 9, lo de la 0.6; `SOLO=07`, solo la 10, instalar en el disco;
`SOLO=08`, las de la 0.8, de la 11 a la 14; y `SOLO=caliente`, `SOLO=paquetes`, `SOLO=red`,
`SOLO=tls` o `SOLO=acpi`, solo una de ellas) arranca el núcleo en QEMU varias veces y comprueba: que arranca, lee el
teclado, el reloj corre y la división por cero llega a su excepción; que el mapa de
memoria da los marcos; que la **paginación está activa** con la identidad; que un
**fallo de página se atiende** en la zona a la demanda; que el **montón no pierde**
ni bloques ni marcos tras 3000 vueltas y que **ve lo que lo estropea**; que **dos
tareas se alternan** con el reloj; que las dormilonas despiertan en orden; que un
**programa del anillo 3** escribe por la `int 0x80`, duerme y acaba con su código, y
que su espacio de direcciones vuelve entero; que la llamada al sistema no enseña la
memoria del núcleo; que un programa que lee la memoria del núcleo o hace `cli` se
acaba y el núcleo sigue; y que un fallo de página del núcleo se dice con su
dirección.

**Con disco** (imágenes hechas con `nucleo32/disco.sh`, dadas a QEMU como disco
IDE): que IDENTIFY dice el disco que hay; que la **FAT16 se monta**, se lee su raíz
y una carpeta (saltando los nombres largos); que un **programa se carga del disco**,
corre, recibe sus argumentos, acaba con su código y devuelve toda su memoria; que
lo que no es un programa o no está no se lanza. Que el **intérprete de órdenes**
(del anillo 3, cargado del disco) hace **AYUDA, VER, MEM, DIR, TYPE y CLS** (la
pantalla se mira), **lanza programas por su nombre** con sus argumentos (también de
una carpeta) y los espera, dice lo que no conoce, y sigue cuando un programa se
acaba a la fuerza. Desde dentro de un programa (`PRUEBA.BIN`): la **memoria que
crece** y se devuelve; **leer un archivo de varios clusters** a trozos de 777
octetos (la suma de sus octetos es la del archivo de verdad); la **pila que crece
sola** (200 llamadas anidadas con 4000 octetos cada una, y leer del disco a un
arreglo local sin estrenar) y la que se desboca, que acaba con el programa; el tope de archivos
abiertos; que las **direcciones que no son del programa no se tocan**; **lanzar dos
programas a la vez y esperarlos**; que **dos programas que escriben a la vez no se
mezclan** (240 líneas enteras: el cerrojo de la consola); que tocar memoria
devuelta acaba con el programa; y que, al salir, **el núcleo ha recogido** el
archivo que quedó abierto y el programa que nadie esperó (los mismos marcos libres,
ningún archivo abierto, solo las dos tareas del núcleo). Y lo mismo, en corto, con
**FAT12, FAT32 y un disco con tabla de particiones**; el arranque directo al
intérprete (`-append ordenes`); y el núcleo sin disco.

**Escribiendo en el disco** (cada prueba, en una copia de la imagen, con
`ESCRIBE=1`; luego la miran desde fuera `fsck.fat` y `mtools`), con **FAT16, FAT12,
FAT32 y la FAT16 de una partición**: desde dentro de un programa (`ESCRIBE.BIN`),
crear un archivo y escribirlo a trozos de 777 octetos, leerlo de vuelta igual,
escribir en medio, **cortarlo** (los clusters que sobran quedan libres),
**alargarlo dejando un hueco** (que se lee a cero), **añadir al final**, crear
encima y borrar; lo que no se puede (abrir dos veces para escribir, borrar o
renombrar lo abierto, nombres que no valen, carpetas que no están); **carpetas**:
hacerlas, entrar, meter 70 archivos (la carpeta crece), mover un archivo a otra,
cambiar nombres, vaciarlas y borrarlas, y que al final quedan **los mismos
clusters libres**. Con las órdenes: `ECHO ... >` y `>>`, `COPY` (uno, y varios con
comodines), `MD`, `CD`, `REN`, `DEL`, `RD`, un programa y `DIR` redirigidos a un
archivo, y lo que tienen que decir cuando no puede ser. En FAT12, además, **llenar
el disco** hasta el último cluster y vaciarlo. Después, que **`fsck.fat` da el
disco por sano** (las dos FAT iguales, el sector de información de FAT32 con su
cuenta, ningún cluster suelto), que **`mtools` ve lo mismo** (lo creado con sus
finales de línea, lo copiado igual que el original octeto a octeto, lo renombrado
y lo borrado), y que **al volver a arrancar** el núcleo lee lo que escribió.

**El intérprete**: `CD` y la carpeta de trabajo (en la petición, en las rutas, en
lo que se crea, heredada por los programas), carpetas dentro de carpetas, `PATH`
(con él, sin él y con varias carpetas), un **archivo .BAT** (sus líneas, `ECHO`,
`REM`, `PAUSE`, `%1`, programas y redirección dentro; `ECHO OFF` y `@`), la
**historia** y la corrección de la línea (lo que queda en la pantalla, deshaciendo
los retrocesos: `nucleo32/pantalla.py`), `FECHA` (la del reloj del PC). **Ctrl+C**
con un programa que da vueltas sin llamar al sistema, uno que duerme, uno que
espera teclas, uno lanzado desde un .BAT (que también se acaba), uno que escribía
en un archivo (queda cerrado, con su tamaño, y el disco sano), en `PAUSE`, sin
programa en marcha, y desde la consola del núcleo; y que después no quedan
archivos abiertos, ni tareas, ni memoria sin devolver.

**El teclado español**: una línea con todas sus letras y signos (`ñ ç ¿ ¡ º ª`,
los cuatro acentos con su tecla muerta, Alt Gr, Bloq Mayús) tecleada tecla a
tecla y mandada a un archivo, que se compara **octeto a octeto** con lo que tiene
que ser en la página 437; el cambio al de EE. UU. y vuelta. **Los nombres
largos**: `DIR` los enseña (también con eñe), se abre por ellos, y al renombrar o
borrar no quedan trozos sueltos (lo mira `fsck.fat`).

Además, como con todo lo de Castel: **CASTEL** (el compilador escrito en Castel,
dentro de Hispa-8086) saca el **mismo ensamblador** que `ccastel.py` para el núcleo
(con sus módulos nuevos), el intérprete de órdenes y los demás programas de
usuario, y **ENSAMBLA** da el **mismo binario que NASM**. (El lenguaje no se ha
tocado; de los compiladores, solo el arranque de `modelo usuario`, en los dos: ya
no pone la pila, que es del núcleo. En la tanda del 19/11 de madrugada, ni eso. En
la de la 0.4, cuatro palabras a cero en la cabecera multiboot de `modelo núcleo`,
en los dos: el sitio para pedir el modo gráfico, sección 11. En la de la 0.5, más
sitio para los textos en CASTEL: más abajo.)

**Sin disco, y sin permiso** (la tanda de la 0.4): con los programas como módulos
de multiboot y sin disco (la unidad en memoria, que desde la 0.6 es `M:`), `ordenes`
lanza el intérprete que venga, `DIR` enseña los módulos, `TYPE` los lee, los programas se lanzan por su nombre, y crear, borrar o
hacer carpetas se niega («es de solo lectura»); con un disco y sin `escritura`,
todo lo que escribe se niega y **la imagen queda idéntica octeto a octeto**; con
`sindisco`, los discos ni se miran.

**El escritorio**, con capturas de la pantalla (el `screendump` del monitor de
QEMU) que mira **`nucleo32/mira_captura.py`**: el tamaño, el color de puntos
sueltos y **textos** buscados con la propia letra del sistema, en cualquier color
(como las pruebas de Hispa Ventanas). Una sesión entera, con el ratón y el teclado
movidos por el monitor de QEMU: el escritorio recién arrancado (el tapiz, «Inicio»,
el reloj con la hora del PC, la flecha); el **menú Inicio** con sus dos columnas;
lanzar el **Bloc de notas**, teclear un texto con eñe, acentos y «¿?», **guardarlo
con F2** y que el archivo esté luego en la imagen del disco **octeto a octeto** (y
`fsck.fat` la dé por sana); **arrastrar** la ventana, **maximizarla** con dos
clics (y que el programa vuelva a pintar lo suyo), devolverla a su tamaño,
**minimizarla** y recuperarla con su botón de la barra; la **Consola** con el
intérprete dentro (una orden, un programa que da vueltas y Ctrl+C, `VER`) y que
`SALIR` la cierra; **Configuración** y el cambio de tapiz; **cerrar** el Bloc de
notas con su botón; y **«Apagar el equipo»**, que apaga. Además: la orden
`ESCRITORIO` del intérprete; abrir un documento del menú; 1024 x 768 con 24 bits
por punto; que sin tarjeta gráfica que valga se dice y la consola sigue; que
`modo_grafico.py` deja bien la cabecera; y la **memoria USB con GRUB** arrancada en
QEMU como tal (el modo, puesto por GRUB; los programas, de los módulos). Las
capturas se quedan en una carpeta con `CAPTURAS_A=carpeta ./pruebas.sh`.

**La 0.5**, en tres sesiones más (el botón secundario, `mouse_button 2`; el triple
clic; Mayús con un clic, con la tecla sujeta desde el monitor): los **iconos** del
tapiz y su menú, con «Cambiar el tapiz»; abrir el Bloc de notas con dos clics en
su icono; en él, **seleccionar** una palabra con dos clics (se mira el azul de lo
seleccionado punto a punto), el menú del botón secundario, **Cortar**, **Ctrl+V**,
Mayús con las flechas, **Ctrl+C**, la línea entera con tres clics, teclear encima
de lo seleccionado, Mayús con un clic, arrastrar, y el menú **Edición** de la
barra; **cambiar el tamaño** de la ventana por su esquina (y que el programa
repinta); «Abrir» con el botón secundario en el menú Inicio; y que lo copiado en
el Bloc **se pega en la Consola** (el portapapeles es del sistema). En la Consola:
seleccionar con dos clics y copiar con Ctrl+C, y pegarlo en el Bloc; el **menú de
la ventana** en su título (Maximizar, Cerrar) y en su botón de la barra de tareas
(Restaurar); estirarla. **Mi equipo**: las unidades, entrar en C:, y abrir un
texto con el Bloc de notas. «Acerca de Hispa-Pentium». Y a **1024 x 600**: el
escritorio a esa medida, llevar un icono a otro sitio y «Organizar iconos»,
Configuración diciendo la medida, y **«Mover»** desde el menú de una ventana.
**El explorador de archivos y el dock** (21/11): el dock con su borde; Mi
equipo con el árbol, el mosaico de C: (lo libre) y la Papelera; las vistas
de iconos y de detalles (la rejilla); las **miniaturas** de un BMP, un PNG y
un JPG (`MINIAT.BIN`, si hay gcc con `-m32`: el color de la miniatura);
copiar y pegar con Ctrl+C y Ctrl+V; F2 y F7 (los cuadros); Supr a la
Papelera, la Papelera del árbol y Restaurar; el menú del botón secundario;
Control y un clic, y el recuadro del ratón (los elegidos, en la barra de
estado); soltar un archivo en el tapiz (un acceso, que con dos clics lo abre
en el Bloc) y un programa en el dock (fijado); buscar con F3; el menú del
dock y «Ocultar el dock». Luego, en el disco (mtools): la copia con su
nombre nuevo igual al original, la carpeta restaurada, `\PAPELERA` oculta
con su índice vacío, `ATAJOS.INI` y `DOCK.INI`, y fsck.fat. De
la memoria USB, además: la entrada de **1024 x 600** arrancada en QEMU (el modo lo
pone GRUB por la cabecera de esa copia del núcleo) y que el menú trae las
entradas nuevas («a la medida de la pantalla», con `gfxpayload=auto`; los modos
de vídeo de la BIOS).

**La 0.6** (la parte 9 de `pruebas.sh`), todo en QEMU:

- **AHCI** (`-device ahci` con un disco `ide-hd`): la controladora se encuentra,
  IDENTIFY dice el disco y la FAT se monta encima; se leen una carpeta, un
  archivo de varios clusters (su suma, la de verdad) y programas; **escribiendo**
  (FAT32 y la FAT16 de una partición): el programa `ESCRIBE.BIN` entero (crear,
  escribir a trozos, cortar, alargar, 70 archivos en una carpeta, borrarlo todo:
  quedan los mismos clusters libres) y órdenes del intérprete, y después
  **`fsck.fat` da el disco por sano** y `mtools` ve lo escrito; **sin permiso**,
  la imagen queda idéntica octeto a octeto; y un disco con tabla **GPT** (hecha
  con `parted`), cuya partición se encuentra y se monta.
- **Dos discos a la vez** (el IDE, `C:`, y el SATA, `D:`): las rutas con letra
  (`DIR D:\TEXTOS`, `COPY C:\... D:\...`, lanzar un programa de la otra unidad),
  `D:` para cambiar de unidad (con su carpeta de trabajo y su petición), la
  unidad que no hay, y que de una a otra no se cambia de nombre; los dos discos
  quedan sanos y lo copiado es igual octeto a octeto.
- **El USB sin teclado ni ratón PS/2** (`-machine pc,i8042=off`: lo que se teclea
  por el monitor de QEMU llega por el teclado USB), con el **xHCI** y con el
  **EHCI**: las líneas de la enumeración (teclado, ratón, memoria); el **teclado
  español** entero por USB (eñe, acentos y diéresis con tecla muerta, `¿?`),
  **Ctrl+C** con un programa que da vueltas y las **flechas** (la historia); la
  **memoria USB como unidad X:**: leerla (el archivo de varios clusters, los
  programas) y **escribirla** (`ESCRIBE.BIN` entero y `COPY`), con `fsck.fat` y
  `mtools` después.
- **Un concentrador** (el de QEMU es de USB 1.1) en el xHCI, con el teclado, el
  ratón y la memoria detrás; **un EHCI con dos UHCI compañeras**, con el teclado
  y el ratón de USB 1.1 (se ceden a ellas y se enumeran allí) y la memoria en el
  EHCI; y **una UHCI sola** con la memoria en ella (leer y escribir a velocidad
  plena).
- **`escritura=usb unidad=X`** con un disco IDE y una memoria USB: en la memoria
  se escribe y se copia; en el disco de dentro, no («es de solo lectura»), y su
  imagen queda **idéntica octeto a octeto**. Y **`sinusb`**: ni una línea de USB.
- **El escritorio sin teclado ni ratón PS/2**: el **ratón USB** abre el menú
  Inicio y lanza el Bloc de notas; el **teclado USB** escribe en él; F2 guarda, y
  lo guardado está luego **en la imagen de la memoria USB**; **Mi equipo** enseña
  `C:` (el SATA de dentro, de solo lectura) y `X:` (la memoria USB), y se entra
  en `X:`.
- **La memoria USB con GRUB** (`usb.sh`), arrancada como tal de un xHCI y de un
  EHCI, sin 8042: GRUB carga el núcleo con la BIOS llevando el USB, el núcleo se
  lo quita, lee él la memoria (`X:`, la del sistema, con `M:` al lado), se lanza
  el Bloc de notas con el ratón USB, se teclea, se guarda, y en la imagen quedan
  `NOTAS.TXT` y **`ARRANQUE.TXT`** (el registro del arranque), con la FAT sana.

**La 0.7** (la parte 10 de `pruebas.sh`: instalar en el disco), todo en QEMU. Con
el núcleo arrancado con `-kernel`, `instalar unidad=M` y lo que se instala como
módulos (lo mismo que hace la entrada de la memoria USB), tecleando por el
monitor y mirando la **pantalla de texto** (`:texto` en `probar.sh`) y lo que
INSTALAR apunta por el puerto serie:

- **Un disco SATA en blanco**: la bienvenida (el título y el pie con sus
  teclas), la ayuda (F1), la lista de discos, «todo listo» y el final; después,
  desde fuera: la tabla (`parted`: una partición FAT32, la activa), **`fsck.fat`
  da el volumen por sano**, los archivos de `\HISPA` son **iguales octeto a
  octeto** que los originales (`mtools`), el MBR lleva `BOOT.IMG` y `CORE.IMG`
  está desde el sector 1; `GRUB.CFG` es el que tiene que ser; y lo que dice
  `CARPETAS.TXT` (dos archivos de prueba) está en su carpeta, `C:\COSAS`, y no
  en `\HISPA`. Y **otra vez encima** del disco recién instalado (que el núcleo
  ya monta como C:).
- **Un disco con la partición de otro sistema** (100 MB de datos al azar, de
  la clase de NTFS) **y espacio sin usar**: se enseña lo que tiene; **borrar pide
  sus dos confirmaciones**, y con la palabra mal escrita, con N o saliendo con
  F3 **el disco queda idéntico octeto a octeto**; instalando en lo libre, **la
  partición de antes queda idéntica**, la nueva es la segunda y la activa, el
  menú de arranque lleva la entrada del otro sistema y `MBR.ANT` es el primer
  sector de antes.
- **Un disco lleno**: solo se ofrece borrarlo; confirmado (S y BORRAR), queda
  instalado (199 MB: la FAT32 de clusters de 512 octetos). **Uno de los de
  antes** (la partición en el sector 63): se dice que no hay sitio para el
  arranque, y no se toca. **Uno con tabla GPT**: se leen sus particiones y solo
  se instala borrándolo (queda con tabla MBR). **Un disco IDE** de 2 GB
  (clusters de 4 K).
- **Sin `instalar`** en la línea del cargador (aunque haya `escritura`),
  INSTALAR no encuentra ningún disco donde escribir, y la imagen queda idéntica.

Y de verdad, **con la memoria USB arrancada como tal** (GRUB, de un **xHCI** y de
un **EHCI**) y un disco SATA en blanco de 2 GB: el menú trae la entrada
«Instalar...»; se instala; **la memoria USB no se ofrece como disco y queda
idéntica octeto a octeto**; el disco, sano y con el sistema. Después, **SOLO con
el disco**: la BIOS arranca **GRUB desde su MBR** y sale el menú de
`\HISPA\GRUB.CFG`; el núcleo lee el disco (C:, FAT32), arranca el escritorio y
lanza **el asistente**: con el teclado (el nombre, el equipo, la hora, la
pantalla a 1024 x 600) y, en la otra pasada, con el ratón (el teclado de
EE. UU., que cambia en el momento); `HISPA.INI` y la línea `set modo=` de
`GRUB.CFG` quedan como se ha dicho, el reloj de la barra marca la hora puesta,
**el menú Inicio saluda con el nombre**; en el **segundo arranque** ya no sale
el asistente y el escritorio está a **1024 x 600**; la entrada de modo texto
del disco arranca el intérprete, con el teclado guardado; y **la oficina, en el
disco instalado**: el menú Inicio abre Facturas (con `C:\HISPA\HVPRUN.BIN`) y
Mi equipo entra en `C:\OFICINA` y abre Cuentas.

Y en la instalación de verdad, desde la 0.8: **INSTALAR deja los registros** de
los ocho paquetes del sistema en `C:\HISPA\PAQUETES` (iguales a los de la
memoria), y en el sistema instalado `PAQUETES LISTA` los dice y `PAQUETES
COMPRUEBA` encuentra todos sus archivos como se instalaron (su SHA-256). En la
instalación con el núcleo de `-kernel`, un registro de prueba va a
`\HISPA\PAQUETES` por `CARPETAS.TXT` («HISPA\PAQUETES»).

**La 0.8: los paquetes** (la parte 12 de `pruebas.sh`, `SOLO=paquetes`), en QEMU, con
un disco SATA «instalado» (FAT32, con `C:\HISPA` y lo instalado: `base`) y una
memoria USB con paquetes de prueba hechos con `tools/hpq.py` (letras 1.0 y 1.1,
saludo 1.0 y 2.0 —que necesitan letras, base y el núcleo—, choque —que choca
con saludo— y malo —con un octeto cambiado—): `hpq.py` hace los paquetes, el
catálogo y los registros, y ve la suma mala; `PAQUETES LISTA` y `CATALOGO` (la
memoria USB, encontrada sola); **instalar un archivo de la memoria con lo que
necesita** (letras antes, la versión más nueva del catálogo) y lanzar el
programa nuevo por su nombre; **instalar por el nombre** (la versión más nueva);
**actualizar** (la 1.0 a la 2.0: un archivo cambia, otro llega y el que ya no va
se quita) y que después todo está al día; **una suma mala**, **un conflicto**,
**quitar lo que otro necesita** y lo que no hay: se dice y **el disco queda
idéntico octeto a octeto**; `COMPRUEBA` ve un archivo cambiado a mano;
**quitar** (con las carpetas que quedan vacías): el disco vuelve a tener los
mismos archivos y los mismos clusters que al principio; **un corte a mitad**
(`/CORTE=4`: tras el cuarto cambio de nombre se queda quieto y QEMU se apaga):
quedan el diario y lo apartado, y **al volver PAQUETES lo deshace** y el disco
está como antes del corte; **el gancho de la red** con un `DESCARGA` de mentira
(`/DESDE=http://...`: el catálogo y el paquete se traen a `BAJADAS` y se
instalan) y sin él («hace falta la red»); y **la ventana** desde el menú Inicio
(«Actualizar»): la lista, Instalarlo (con lo que necesita) y Quitarlo, con
capturas. Después de cada paso, `fsck.fat` da el disco por sano, `mtools`
compara lo instalado octeto a octeto y no quedan restos (`HPQ*.NUE`, `.VIE`,
el diario).

**La 0.8: la red** (la parte 13 de `pruebas.sh`; `SOLO=red ./pruebas.sh`,
la primera y la decimotercera, unos cinco minutos), con un servidor HTTP de esta
máquina (`nucleo32/servidor_prueba.py`, que QEMU deja ver en `10.0.2.2`) y un
disco hecho con `disco.sh ... red`:

- **La e1000**: el servicio se pone en marcha solo (la primera vez que se pide
  algo), encuentra la tarjeta y pide la IP por **DHCP**; **IPCONFIG** dice la
  tarjeta, la MAC, el enlace, la IP, la máscara, la puerta, el DNS y el
  servidor; **PING** a la puerta, tres respuestas; **DESCARGAR** con
  `Content-Length` (400 K), en trozos (`chunked`, con trozos de todos los
  tamaños), hasta que se cierra (HTTP/1.0), una redirección 302, un 404, a otra
  carpeta, `https://` sin `TLS.BIN` en el disco (se dice que falta) y sin nada; **Ctrl+C** en medio de
  una descarga que no llega (el programa acaba y la red sigue: `IPCONFIG
  /TODO` y `MEM`); y, desde fuera, que **lo descargado es igual octeto a
  octeto** que lo del servidor (los cuatro archivos) y el disco queda sano.
- **La RTL8139**: IPCONFIG y DESCARGAR, igual octeto a octeto. El **DNS** (el
  de QEMU, que pregunta al de esta máquina): un nombre que no existe se dice y
  uno de verdad (`actualiza.hispados.es`) se resuelve (si esta máquina no sale
  a la red, no se prueba).
- **Sin tarjeta** (el servicio lo dice, y PING también) y con **`sinred`** (ni se
  pone en marcha).
- **El escritorio** pone en marcha el servicio (hay tarjeta), el **icono**
  está en la bandeja con la luz verde, y un clic en él da el aviso con la IP.

Además, a mano, la memoria USB de `usb.sh` arrancada en QEMU con una e1000:
GRUB, el escritorio, el servicio en marcha y el icono en verde; y, en el VPS,
`ping actualiza.hispados.es` y `descargar http://actualiza.hispados.es/ultima.txt -`.
Lo que **no se prueba**: la Yukon (QEMU no la tiene), y TCP con pérdidas (la
red de QEMU no pierde nada: las retransmisiones solo se han visto en papel).

Lo que **no se puede probar en QEMU**: las transacciones partidas del EHCI (el
teclado y el panel de un MacBook: sección 11), el traspaso de verdad desde la
BIOS de cada equipo, y los discos SATA de verdad.

Los disquetes de las pruebas de los dos compiladores y los dos ensambladores van
ahora en **tres tandas** (la semilla de Hispa-Pentium en una y sus programas en
otra): el ensamblador de la semilla pasa de 600 K y ya no cabía con lo demás. Y a
CASTEL, el compilador escrito en Castel, se le ha subido **el sitio para los
textos** de un programa de 40 a 64 K (`compilador/base.cas`): el núcleo, con el
escritorio de la 0.5, ya no le cabía («demasiados textos»). Es el único cambio en
los compiladores de esta tanda; lo que sacan no cambia.

Con la 0.6 el núcleo ha crecido otra vez (el ensamblador de la semilla pasa de
900 K), y a CASTEL se le han subido tres tablas más: **48 módulos** por programa
(eran 24), **48 K para los nombres** (eran 40) y **160 K para el árbol** (eran
128). Sus tandas de Hispa-Pentium llevan ahora en B: un disquete de **2,88 MB**,
donde CASTEL deja su archivo temporal y la salida (en A:, los fuentes: solo los
módulos del núcleo en la segunda tanda, y los programas con los dos módulos que
usan en la tercera). Lo que sacan los dos compiladores sigue siendo lo mismo.

Con la 0.7 no ha hecho falta tocar los compiladores: lo de instalar son dos
programas del anillo 3 aparte (INSTALAR y el asistente), y el núcleo solo ha
crecido en un módulo corto (`ajustes.cas`) y nueve llamadas. CASTEL compila el
núcleo con sitio: de sus tablas usa 2.644 párrafos de 3.072 para los nombres,
2.809 de 4.096 para los textos y 8.718 de 10.240, lo más, para el árbol.

Con la 0.8 (todo junto) tampoco: el núcleo gana `usbcal.cas`, `red.cas` y
`energia.cas` (CASTEL los sigue compilando igual que `ccastel.py`, en la segunda
tanda), pero sus tablas, sí: el núcleo entero ya no le cabía («demasiados
nombres»: 3.075 párrafos de 3.072). Más memoria no le queda en Hispa-8086,
así que se ha repartido la misma: **52 K para los nombres** (eran 48) y **60 K
para los textos** (eran 64). Con la semilla usa 3.075 de 3.328 párrafos de
nombres, 3.171 de 3.840 de textos, 10.153 de 10.240, lo más, de árbol y 3.400
de 3.584 de lo declarado: casi sin margen (castel/docs/CASTEL32.md). PAQUETES, su ventana y
`sha256.cas` van con los demás programas, en la tercera; y la red son programas
del anillo 3 aparte, que van en una **cuarta tanda** (en A:, `RED.BIN` con sus
seis módulos e IPCONFIG, PING y DESCARGAR; en B:, lo que sale), lo mismo para
ENSAMBLA.

**La 0.8: HTTPS** (sección 14, «HTTPS: el servicio TLS»; la parte 13 bis de
`pruebas.sh`: **14 comprobaciones**, `SOLO=tls ./pruebas.sh`, unos tres
minutos y medio), con los servidores de `nucleo32/tls/servidor_https.py` y un
disco hecho con `disco.sh ... red tls`, con la raíz de prueba en `\RAICES`:
`TLS.BIN` se hace (`hacer.sh`) y se pone en marcha solo; **DESCARGAR
https://** con un certificado ECDSA y con uno RSA, con largo y en trozos, igual
octeto a octeto; la orden **HTTPS** (la biblioteca `Https`): las galletas
vuelven en el pedido siguiente por la misma conexión (un solo apretón de
manos), un POST con su cuerpo y una cabecera propia, una redirección en el
mismo servidor y otra a otro; los certificados que **no valen** (otro nombre,
una raíz desconocida y, con el reloj en el 2050, caducado), cada uno con su
texto; `HTTPS /ESTADO`; `TLS.CCH` guardado y usado al arrancar otra vez; **la
hora** con el reloj del PC en el 2001 (de la cabecera `Date`, avisado como
riesgo) y sin servidor de la hora (no hay conexión, y se dice). Si esta máquina
sale a internet, también **https://clicgest.es/ y https://hispados.es/**,
iguales octeto a octeto que con `curl`, con la hora de actualiza.hispados.es.

**La 0.8: apagar de verdad y la batería** (sección 11; la parte 14 de
`pruebas.sh`: **20 comprobaciones**, `SOLO=acpi ./pruebas.sh`, los errores y
esa parte: unos tres minutos). Con la batería de
mentira de las pruebas de Hispa-DOS (`tests/acpi/bateria-qemu.aml`, cargada
con `-acpitable`; la CMOS que lee se cambia por el monitor de QEMU con la
máquina parada un momento, orden `:monitor` de `probar.sh`): que el núcleo
lanza el servicio y este lee las tablas y la batería; la pila en la bandeja,
su recuadro (sin cable, con los minutos, la salud y los ciclos), que se pone
al día al enchufar, que un clic lo quita, la batería gastada; «Apagar» con el
Bloc de notas sin guardar (no se apaga y se dice) y otra vez (se apaga por
ACPI: QEMU termina); reiniciar con PIIX4 (por el teclado) y con ICH9 (`q35`:
apagar y reiniciar por el registro de la FADT); sin ACPI (`-no-acpi`: lo de
antes); un sobremesa (sin pila, y apaga por ACPI); y que un programa
cualquiera no puede usar las llamadas del servicio.

**La 0.8: la firma, el núcleo nuevo y el CD** (la tarde del 20/11). En la
parte 12 (`SOLO=paquetes`), PAQUETES se compila con una **clave de prueba**
(`hpq.py clave`, en la carpeta de la prueba; su `clave.cas` al lado de una
copia de `upaquete.cas`, que el compilador encuentra antes que el de
`nucleo32`) y el catálogo de prueba va firmado: `hpq.py` firma y comprueba;
`PAQUETES FIRMA` dice buena y mala; de Internet, firmado, se usa; cambiado
una letra, o sin `CATALOGO.FIR`, no se usa nada (tampoco de la carpeta que
trae la firma mala); un `base` que cambia `NUCLEO.BIN` deja `NUCLEO.ANT`,
`GRUBENV` (1.024 octetos, `nuevo=1`) y la entrada del de antes en `GRUB.CFG`
una sola vez, y pide reiniciar; y la ventana, con «Buscar novedades» y «(firma
buena)». La **parte 16** (`SOLO=cd`, unos ocho minutos) hace el CD con
`cd.sh` (El Torito sin emulación, menos de 650 MB) y, en QEMU como VirtualBox:
arranca sin instalar en un `pc` con IDE, OHCI con su tableta y la e1000 (con
la red); instala en el disco IDE y en el SATA de un `q35` (con el CD en AHCI)
y los dos discos arrancan (el asistente); y en el del `q35`, con un servidor
HTTP de aquí (`servidor_prueba.py` con RAIZ) y un catálogo firmado: el aviso
de la bandeja al arrancar, «Verlas», «Actualizar todo» con un núcleo nuevo,
«Reiniciar ahora», «El núcleo nuevo ha arrancado bien» (`nuevo=0`); y con un
núcleo que se queda en `hlt`, reiniciar a mano: GRUB elige solo el de antes,
el sistema lo dice y `GRUBENV` queda en `nuevo=4`.
La **parte 19** (`SOLO=dispositivos`, unos dos minutos) prueba el
**Administrador de dispositivos**: en un «pc» con la e1000, EHCI con teclado,
ratón, tableta (sin controlador) y una memoria, un disco SATA y la batería de
mentira, desde Mi equipo › Propiedades y desde Configuración; guardar el
informe en la memoria (y lo que dice: el PCI con sus zonas medidas, la red con
su MAC, el USB con sus nombres de verdad, los discos, lo de siempre con lo de
ACPI, la batería, lo que falta); las tres pestañas de las propiedades;
copiarlo. Y en un «q35» (ICH9, la RTL8139, xHCI con un concentrador), el
informe en texto; y con `sinusb` y `sinacpi`, lo desactivado.

La **parte 17** (`SOLO=pantalla`, unos seis minutos) prueba la medida de la
pantalla desde Configuración (sección 10): con `-kernel` (-vga std), la lista
(con lo que dice el EDID de QEMU), «Probar...», «Mantener», el Bloc de notas
maximizado a la medida nueva y la vuelta sola a los 15 s; el CD con el modo de
GRUB en un `pc` como VirtualBox, con `-vga std` y `-vga vmware` (la VMSVGA),
cambiado en marcha; instalado desde el CD con `-vga cirrus` (sin la VBE de
Bochs): `PANTALLA.ENV` y `GRUB.CFG`, «Reiniciar ahora», la prueba al arrancar y
«Mantener», y otra medida que no se da por buena y que GRUB deshace al
reiniciar a lo bruto; e instalado con `-vga std`: «Mantener» guardada; y con `-vga
vmware`, 1200 x 800 (que su BIOS no da) puesta por el núcleo al arrancar.
La **parte 21** (`SOLO=lectores`, unos cuatro minutos; 21/11) prueba los CD
y DVD y las imágenes de disco (sección 7) con una ISO de prueba hecha allí
mismo (genisoimage o xorriso, con Joliet y Rock Ridge: una carpeta con nombre
largo, otra dentro y un archivo de 300 K): como **VirtualBox** (`pc`, el disco
en SATA y el lector en el IDE secundario maestro), por **AHCI** (el `q35`, el
lector en un puerto SATA) y por **USB** (`usb-storage` con la ISO, al arrancar
y enchufado en marcha con `device_add`): DIR y TYPE con los nombres largos, y
lo copiado al disco, **comparado octeto a octeto** con lo de la ISO; sacar,
cambiar y volver a meter el disco con el monitor de QEMU (`eject`, `change`),
con sus avisos, y `EXPULSAR`; `MONTAR` la misma ISO, un disquete `.IMG` y una
`.CUE` con su `.BIN` en crudo (comparados también con lo de la ISO), una
imagen dentro del CD y otra en una memoria USB que se desenchufa (se desmontan
solas al irse su disco); y Mi equipo: el CD con su disco dibujado, una `.ISO`
montada con dos clics, el CD virtual en su marco de puntos y «Expulsar».
Desde esta rama, el lector de CD vacío que QEMU pone de serie (IDE secundario
maestro) sale en todas las pruebas: es un disco más (detrás de los discos y
las memorias del arranque: una memoria enchufada en marcha pasa a ser el disco
2), y la tarea `cd-cambios`, una tarea más del núcleo (las cuentas de tareas y
del montón de las partes 8 y 13 suben en una). Con ella, `SOLO=32` (rama
`pentium-cd`, 21/11) dio **517 bien, 1 mal**: el que falla es una línea del
servicio de red pegada a la petición del intérprete (`> red: DHCP...`) en la
parte 16, con la máquina cargada (tres suites a la vez); suelta (`SOLO=cd`), 72 bien, 0 mal.
Con ella, `SOLO=32` (rama `pentium-pantalla`, 20/11 por la noche) dio **479 bien,
0 mal**.
La **parte 18** (`SOLO=navegador`, unos tres minutos; rama `pentium-navegador`,
21/11) prueba **el Navegador** (sección 14 ter) contra el sitio de prueba de
`navega/servidor_pruebas.py` (HTTP y HTTPS) y el x87 de cada programa
(`X87.BIN`): **22 comprobaciones, 22 bien**.
La **parte 26** (`SOLO=escudo`, unos cuatro minutos; rama `pentium-escudo`,
21/11) prueba **Escudo** (sección 14 septies): el motor en Linux con la base
pequeña de prueba (`escudo/prueba/hazprueba.py`: 35 archivos, 21 firmas, cada
una con lo suyo del formato) y lo mismo desde FIRMAS.ESC; la firma digital del
`.cvd` de las pruebas de ClamAV (si hay red; y tocado, mala); en Hispa-Pentium
`ESCUDO /LISTA` (lo mismo que en Linux), la cuarentena y vuelta (igual octeto a
octeto); en el escritorio, una memoria USB en caliente con EICAR suelto, en un
ZIP y un `AUTORUN.INF`: el escudo de la bandeja, «¿Revisar la memoria?», lo
encontrado, la cuarentena y su pestaña; `ESCUDO /DESCARGA` con su cuadro; y lo
que tarda (MB/s, en Linux y en QEMU): **24 comprobaciones, 24 bien**. Con ella,
`SOLO=32` (rama `pentium-escudo`, 21/11) dio **577 bien, 0 mal**.

Con la firma, el núcleo nuevo y el CD, la pasada entera del 20/11 por la tarde (rama
`pentium-dvd`, con CASTEL32 ya dentro) dio **541 bien, 0 mal**; tras los
arreglos de la ventana y el paso a `actualiza.hispados.es`, `SOLO=08` (de la 11
a la 14 y la 16) dio **156 bien, 0 mal**.

Antes, `pruebas.sh` tenía **508 comprobaciones** (423 hasta la 0.7;
de la 0.8, los paquetes, el USB en caliente, la red, apagar de verdad y la
batería, y las del AHCI del ICH7). La memoria USB trae ahora **20 programas** (18 hasta la 0.8.1; la 0.8.2 añade MUESTRA.BIN y la 0.8.3, DISPOSIT.BIN)
como módulos (eran 9: PAQUETES y ACTUALIZ, RED, IPCONFIG, PING y DESCARGA,
ACPI.BIN y, desde el 20/11, TLS.BIN y HTTPS), y 10 paquetes del sistema (con
«red» y «tls»). Algo más de una hora
en el VPS. La última pasada entera (20/11/2026, con las cinco ramas juntas,
el arreglo del AHCI del ICH7 y las tablas de CASTEL repartidas) dio **508
bien, 0 mal**, y los dos compiladores sacan lo mismo en los 52 programas y
dicen igual los 54 errores. `SOLO=08` (las cuatro partes de la 0.8)
son unos doce minutos; `SOLO=caliente`, `SOLO=paquetes`, `SOLO=red` y
`SOLO=acpi`, cada una sola, de tres a cinco.

Hasta la 0.7, `pruebas.sh` tenía **423 comprobaciones** (369 con la 0.6, 13 de
la oficina de Hispa-386 dentro y 41 de instalar en el disco, dos de ellas de la
oficina en el disco instalado; unos cuarenta y cinco minutos en el VPS). La
última pasada entera (19-20/11/2026, con la 0.7 y la oficina juntas) dio **423
bien, 0 mal**; `SOLO=07 ./pruebas.sh` (los errores y la parte 10, instalar en el
disco) son unos cinco minutos; `SOLO=06` (la parte 9, lo de la 0.6 y la
oficina), unos diez, y `SOLO=16`, lo que no arranca el núcleo (de la parte 1 a
la 7, con los dos compiladores y los dos ensambladores), otros siete.

**[WIN32] Los programas de Windows** (la parte 18, `SOLO=win32`; también con
`SOLO=32` y `SOLO=08`): con el disco de `nucleo32/win32/disco.sh`, los de
consola de HW32 en el intérprete de órdenes (PEHOLA, HOLAC, K32PRUE con lo que da
Windows 98, una DLL), NASM, TCC y FASM (si se han bajado); en el escritorio,
HOLA32, AVISO32, CALC32 con el ratón y su menú, MENU32 y CTL32, mirando las
capturas; Naves desde Mi equipo, jugando (DirectDraw a pantalla completa,
DirectInput); el ejemplo DDRAW y FASMW abriendo y ensamblando HELLO.ASM; y
WSOCK32 (REDPRUE) contra el servidor HTTP de aquí. Ver
[pentium/WIN32.md](pentium/WIN32.md).

**(BLOC) El Bloc de notas 1.0** (la parte 35, `SOLO=bloc`; también con `SOLO=08`):
en Linux con corre32, los módulos (la memoria y el texto al azar, el fuzz de
las expresiones regulares contra Python y el de las páginas, comparar, los
diez lenguajes) y el Bloc sin ventana con sus guiones y 11 MB; en el
escritorio, lo de cada fase con sus capturas, la sesión, soltar desde Mi
equipo y abrir 11 MB (sección 14 quindecies). Las partes que ya abrían el Bloc
(el escritorio, la memoria USB, apagar, la pantalla, los accesorios, la
rueda, el menú) pasan sin tocarlas.

**(JUEGOS) Lo que pide un juego de Windows** (la parte 33, `SOLO=win32juegos`): los
programas de `tests/juegos/` (hechos por `nucleo32/win32/juegos.sh`): el
diagnóstico (FALTA, SINDLL, `WIN32 COMPRUEBA` y `WIN32.LOG`), los hilos y lo que
los sincroniza (HILOS), SEH (SEH, con el marco de VC6 a mano), el registro (REG,
dos veces, y los `.REG` del disco), MSVCRT de VC6 (CRT); en el escritorio, la
ventana del juego a pantalla completa con el ratón de QEMU (JUEGOV); UDP con un
eco y un cliente de aquí (REDUDP, `tests/juegos/eco_udp.py`), y el sonido
grabado (SONJ: DirectSound sin cortes aunque el programa no haga nada, waveOut,
el CD por MCI).

**(CORTES) Los cortes de la red** (la parte 37, `SOLO=cortes`,
`castel/pruebas_cortes.sh`, con `nucleo32/servidor_cortes.py`): DESCARGAR con
el servidor que cierra, corta, calla o no deja seguir y con el enlace caído a
mitad (sigue desde donde iba, con `Range`); TCP con el camino muerto
(keepalive); PAQUETES con el enlace caído; «Cancelar» en menos de 2 s y
«Reiniciar» en plena descarga en la ventana; «Forzar el cierre» de un programa
colgado al apagar; y el Wi-Fi simulado que se va y vuelve con otra IP
(sección 14 tervicies).

## 16. Por dónde seguir

**AVX** (después de la 0.8.12, que trae el SSE con FXSAVE): XSAVE/XRSTOR con
CR4.OSXSAVE y XCR0, la zona de cada tarea del tamaño de CPUID 0Dh, y la carga
fuerte del Termómetro con AVX2/FMA (`vfmadd231pd` en YMM, Haswell en
adelante), que es la que de verdad llega a PL2 en el MSI GT80 y el ASUS.

Hecho el 21/11 (la 0.8.3, rama `pentium-navegador`): **el Navegador** (sección
14 ter), con la rueda del ratón, el x87 de cada programa y programas de hasta 8
MB en el núcleo. Lo siguiente, allí: que la ventana no espere al apretón de
manos, SVG y probarlo en el HP Mini y en el Toshiba.

**Metas** (21/11): ~~**CD y DVD**~~ (hecho el 21/11: IDE, SATA y USB, ISO 9660
con Joliet, meter y sacar en marcha, «Expulsar»; sección 7) · **montar
imágenes** de disco (.ISO, .CUE/.BIN, .IMG): hecho el 21/11 · escuchar los CD
de música · UDF.

Hecho en la del 20/11 (la 0.8, cinco ramas juntas en `pentium-08`): el AHCI
del ICH7 (sección 7), el USB en caliente y apagar de verdad con la batería
(sección 11), los paquetes (sección 13) y **la red por cable** (sección 14).
Lo primero, **probarlo todo junto en el HP Mini y en el Toshiba** (la imagen
`hispa-pentium-usb-0.8-*.zip` de `Pruebas/Pendientes/<equipo>/Pentium-0.8-todo`,
con su LEEME): el disco SATA del NB250 con el arreglo del FIS, la Yukon del
HP Mini y que ACPI apague de verdad en los dos. Luego, lo de la red, allí mismo
(«Lo que falta», el Wi-Fi y HTTPS); y, encima de ella: **las actualizaciones** por
la red (el gancho de PAQUETES ya está: falta la firma del catálogo),
**los controladores** que faltan y el **Explorador**.

Hecho en la tanda del 18-19/11/2026: el disco (ATA) y la FAT, cargar programas del
disco, las llamadas al sistema nuevas, la consola con cerrojo, el intérprete de
órdenes del anillo 3, la memoria del usuario que crece (`más_memoria`) y la pila
que crece sola. Y en la del 19/11 de madrugada: **escribir en el disco** (ATA y
FAT12/16/32, con `COPY`, `DEL`, `REN`, `MD`, `RD` y la redirección), el
intérprete con **`CD`, `PATH`, archivos `.BAT`, historia y Ctrl+C**, el **teclado
español** y los **nombres largos** al leer. Y en la del 19/11 por la mañana (la
0.4): **el escritorio** (sección 10), la unidad en memoria, el permiso de escritura
y la memoria USB con GRUB (sección 11). Y en la del 19/11 a mediodía (la 0.5,
después de la primera prueba en un PC de verdad): los **menús del botón
secundario**, **seleccionar, cortar, copiar y pegar** con el portapapeles del
sistema, los **iconos del tapiz**, **Mi equipo**, las ventanas que **cambian de
tamaño**, la **barra de menús** y el escritorio **a la medida de la pantalla**. Y
en la del 19/11 por la tarde (la 0.6): los **discos SATA (AHCI)**, la **capa de
discos** con su permiso de escritura, la **FAT con varios volúmenes**, las
**unidades con letra** y el **USB** (xHCI, EHCI y UHCI; teclado, ratón,
concentradores y memorias). Y en la del 19/11 por la noche: **la oficina de
Hispa-386 dentro** (HVPRUN, sección 10) y, con la 0.7, **instalarlo en el disco
duro** (sección 12): INSTALAR, el arranque del disco y el asistente del primer
arranque. Lo siguiente:

0. **La instalación, más**: probarla **en un PC de verdad** (en un disco que no
   importe); añadir una partición a un disco con tabla **GPT** (con su partición
   de arranque de BIOS) en vez de borrarlo; elegir el **tamaño** de la partición
   y usar una que ya exista; las particiones **lógicas**; una orden para
   **reparar el arranque** (volver a poner `BOOT.IMG` y `CORE.IMG`, que ya están
   en `\HISPA`); `FORMAT` y hacer particiones desde el intérprete; un **cargador
   propio** en vez de GRUB; y el arranque por **UEFI**. En el escritorio: que
   Configuración deje cambiar lo del asistente, y usuarios con su carpeta.
   Y **los PC de verdad**: probar la 0.6 en el Mac de 2012 (el teclado y el panel
   por el EHCI con transacciones partidas), en el Toshiba y en el HP Mini; la
   **medida del panel** cuando la BIOS no la da por VBE (sección 11; la medida
   ya se elige desde Configuración, sección 10, pero en un PC de verdad solo
   entre las que da la BIOS, y al arrancar; el cambio en marcha por la BIOS, con
   V86 o un emulador, está evaluado allí y queda para cuando se pueda probar); **enchufar
   y desenchufar** el USB en marcha; las controladoras OHCI; **LBA de 48 bits**
   en el IDE (discos de más de 128 GB en modo IDE) y el canal IDE secundario;
   apagar de verdad (ACPI: hecho el 20/11, sección 11; falta probarlo en el HP
   Mini, el Toshiba y el ThinkPad A275). Y **el escritorio, más** (lo que falta, al final de
   la sección 10).

1. **El intérprete, más**: `IF`, `GOTO`, `FOR`, `CALL` y variables en los `.BAT`;
   la redirección de la entrada (`<`) y las tuberías (`|`); `COPY CON`, `MOVE`,
   `XCOPY`, `ATTRIB`; comillas para los nombres con espacios; `NUL`, `CON` y
   `PRN` como nombres de dispositivo.
2. **La FAT, más**: **crear nombres largos** (hoy se leen y se abre por ellos,
   pero lo nuevo es de 8+3); mover carpetas de una carpeta a otra; los atributos
   (`ATTRIB`); la marca de «volumen sin cerrar bien» y revisar el disco al
   arrancar; formatear.
3. **Páginas compartidas o copiadas al escribir**, cuando haya procesos que se
   dupliquen; y cargar los programas a la demanda (hoy se leen enteros).
4. **El disco, mejor**: una caché de sectores de verdad (hoy, uno de datos y uno de
   FAT: escribir un archivo grande va sector a sector, y con una memoria USB cada
   sector son tres transferencias), leer y escribir varios sectores de una vez, y
   la interrupción del disco (y las del USB) en vez de mirar el estado.
5. **El teclado, más**: las luces (Bloq Mayús, Bloq Num), el teclado numérico con
   Bloq Num, la repetición a medida, y otras distribuciones cargadas de un archivo.
   Una consola con otra página de códigos (la 850, para `Á Í Ó Ú`) pide cambiar
   también la letra de la pantalla.
6. **Prioridades y un planificador mejor**, semáforos y colas de mensajes entre
   tareas (los cerrojos ya están). Programas en segundo plano de verdad (hoy
   Ctrl+C acaba todos los que no lo atienden).
7. **El lenguaje**: llamar a funciones por su dirección, sumar a un arreglo como a
   un puntero y funciones de interrupción públicas (CASTEL32.md §10), que hoy se
   rodean a mano.
8. ~~**Más tarde**: el cargador de PE (los programas Win32 de Hispa-486, HW32) sobre
   este núcleo, que es la base de la gama XP.~~ Hecho (21/11/2026): WIN32.BIN,
   sección 14 ter. Lo que le falta: varias tareas por espacio de direcciones
   (los hilos) y pasarle al programa sus excepciones (SEH).
