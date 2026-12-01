# PCMCIA: tarjetas de disco (CompactFlash) en Hispa-386 e Hispa-486

Para los portátiles de los 90 con ranuras PCMCIA (PC Card de 16 bits), como
el **Compaq Armada 1130T** del taller: una tarjeta CompactFlash con su
adaptador pasivo (Transcend TS0MCF2PC: CF tipo I → PC Card ATA) es un
disco más, que se mete y se saca en marcha, y del que se puede **arrancar**
Hispa-486 aunque la BIOS no sepa arrancar de la ranura (casi ninguna de la
época sabe).

| Pieza | Qué es |
|---|---|
| `HSPPCM.SYS` (`drivers/hsppcm.asm`) | El controlador de CONFIG.SYS: la tarjeta de disco como una unidad (X:, de la X: hacia abajo, como las memorias USB), en caliente. |
| `PCMCIA.COM` (`utils/pcmcia.asm`) | La orden: qué hay en cada ranura, el informe (`/INFORME`) y «quitar con seguridad» (`/QUITAR`). |
| `PCMBOOT.SYS` (`boot/pcmboot.asm`) | El arranque desde la tarjeta: antes de que haya DOS, pone la tarjeta como disco 80h de la BIOS y arranca de ella. Va en un disquete. |
| `bootpcm.bin` (`boot/boot.asm` con `-DPCMBOOT`) | El sector de arranque de ese disquete: el de siempre, pero carga `PCMBOOT.SYS` en vez de `KERNEL.SYS`. |
| `lib/pcic.inc`, `lib/pcic_def.inc` | Lo común: el controlador 82365, la tarjeta (encender, CIS, configurar) y el disco ATA. Lo usan `HSPPCM.SYS` y `PCMBOOT.SYS`; `pcic_def.inc` (los registros y las estructuras) también `PCMCIA.COM`. |
| `tools/mkpcmcia.sh` | Los medios: el disquete (`build/pcmcia-disquete.img`) y la imagen de Hispa-486 para la CF (`build/hispa486-cf.img` y `.zip`). `make pcmcia-medios`. |
| `sistema/pcmcia/` | `CONFIG.SYS`, `AUTOEXEC.BAT` y `LEEME.TXT` del disquete. |
| `tests/pcmcia/pcic_sim.py`, `tests/run_pcmcia_tests.sh` | Las pruebas (abajo). |

`HSPPCM.SYS` y `PCMCIA.COM` van en `\HISPADOS` de las imágenes USB (las dos
gamas) y, por tanto, en lo que instala INSTALAR. No se cargan solos: hay que
poner `DEVICE=C:\HISPADOS\HSPPCM.SYS` en CONFIG.SYS.

Escrito con la documentación pública del Intel 82365SL (los registros
«ExCA»), la de Cirrus Logic de la familia CL-PD67xx, el estándar PC Card
(el CIS y sus tuplas) y la norma ATA. Para los detalles dudosos se miró (sin
copiar nada) el `i82365.c` de Linux (GPL-2.0).

## El controlador (PCIC 82365 y compatibles)

Dos puertos: el **índice** (3E0h) y el **dato** (3E1h). Cada ranura tiene 64
registros; la ranura va en los bits 7-6 del índice (00h, 40h; un segundo chip
en el mismo puerto, 80h y C0h). Si en 3E0h no hay nada se mira 3E2h-3E3h
(otro chip), como hace Linux.

- **Detección**: el registro 00h (identificación y revisión) vale 82h-8Fh en
  un 82365 o compatible; sin nada, FFh. Una segunda ranura que sea **la
  primera repetida** (chips que no miran el bit 6 del índice) se descarta:
  se escribe en el inicio de la ventana de E/S 1 (0Ch) de las dos y se mira
  si se pisan. Como mucho, dos ranuras.
- **Cirrus Logic** (CL-PD6710 una ranura, PD6720/6722 dos, PD6729 en PCI):
  el registro 1Fh, escrito con 0, se lee con los bits 7-6 a 1 y en la
  lectura siguiente a 0; su bit 5 dice si tiene dos ranuras; los bits 4-2 la
  revisión. Si está dormido (control 2, 1Eh, bit 2) se despierta.
- **Energía** (02h): primero todo apagado (100 ms); Vcc sin salidas (50h) y
  **300 ms** para que se asiente; las salidas con la tarjeta en reinicio
  (D0h y 03h a 00h), 20 ms; se suelta el reinicio (03h a 40h), 50 ms; y se
  espera «lista» (READY, bit 5 del estado 01h) hasta **5 s**. Vpp, nunca (un
  disco no la necesita).
- **5 V o 3,3 V**: por omisión **5 V**. Las ranuras de esa época son de 5 V
  (las tarjetas solo de 3,3 V llevan otra muesca y no entran), las CF
  admiten las dos y el adaptador es pasivo. En un Cirrus, `/3V` pone
  3,3 V (control 1, 16h, bit 1); en un 82365 de Intel no hay 3,3 V y se
  queda en 5 V. Linux tampoco detecta el 3,3 V en los PD672x.
- **El aviso de «metida o sacada»**: el registro 05h con el bit 3 (sin IRQ:
  los bits 7-4 a 0). Sin él el chip no pone el bit 3 del registro 04h
  (cambios), que se borra al leerlo: `pc_mira` lo va acumulando por ranura.

## La tarjeta

1. **El CIS**: la ventana de memoria 0, 4 KB, sobre la **memoria de
   atributos** (bit «REG» del desplazamiento, 15h bit 6), de 8 bits y con
   las tres esperas (es lenta). El sitio de la ventana: el primer trozo de
   4 KB de la memoria superior que se lea entero FFh (nada ahí: ni ROM, ni
   memoria superior de HSPEMM, ni otra tarjeta) entre D000h, D800h, DC00h,
   CC00h, C800h, E000h y E800h; o el de `/M:hhhh`. Se copian 256 octetos
   (las direcciones pares, que es donde está el CIS) y la ventana se apaga:
   solo se usa al preparar la tarjeta.
2. **Las tuplas** que se miran: `FUNCID` (21h: 04h = disco), `FUNCE`
   (22h: 01 01 = interfaz ATA), `CONFIG` (1Ah: dónde está el COR,
   normalmente 200h) y las `CFTABLE_ENTRY` (1Bh: se recorren la energía, los
   tiempos y la E/S, con la herencia de la entrada «por omisión»). Se elige
   la primera entrada (que no sea la 0, la de memoria) con **E/S de 16
   puertos en cualquier sitio** (4 líneas de dirección): en las tarjetas ATA
   es la **1** («E/S contigua»); sin ninguna, la 1. La 2 y la 3 (1F0h y 170h,
   los canales IDE de siempre) no se usan: ahí están el disco y el CD del
   portátil. `VERS_1` (15h, el fabricante y el producto) va al registro.
3. **Los puertos**: 16 seguidos, alineados, que se lean todos FFh, desde
   100h (100h, 120h, 140h, 180h, 1A0h, 1C0h, 300h, 320h, 340h; nada entre
   200h y 2FFh: ahí sondea HSPSND la Sound Blaster) o los de `/P:hhh`.
4. **Configurar**: el índice elegido en el COR (memoria de atributos); la
   ventana de E/S 0 sobre los 16 puertos con el ancho que diga la tarjeta
   (IOIS16: 16 bits para el dato, 8 para lo demás; 07h = 02h); ventana
   activa (06h = 40h); y «tarjeta de E/S» sin IRQ (03h = 60h).
5. **El disco**: ATA por E/S programada, **sin interrupción** (nIEN en el
   registro de control, +0Eh) y **sin IRQ** en el PCIC: todo por sondeo, como
   la BIOS. Así no hay que buscar una IRQ libre en un equipo que no se
   conoce, ni pelearse con los que ya las usan. `IDENTIFY DEVICE` (el modelo,
   la serie, la versión y los sectores, en LBA: las CF siempre lo admiten);
   `READ SECTORS`/`WRITE SECTORS` (20h/30h) de 128 en 128, LBA de 28 bits.
   Esperas con el reloj de la BIOS (unos 10 s) y un tope de vueltas por si
   el reloj no anda; un estado FFh es que la tarjeta ya no está.
6. **La partición**: el sector 0 con tabla de particiones (la primera FAT:
   01h, 04h, 06h, 0Eh, 0Bh, 0Ch) o con la FAT directamente (sin tabla, como
   un disquete grande), comprobada como hace HSPUSB (que no sea un NTFS).

Las esperas usan INT 15h AH=86h (la de la BIOS); si no la tiene, el reloj
de 0:46Ch.

## HSPPCM.SYS

    DEVICE=C:\HISPADOS\HSPPCM.SYS [/Q] [/3V] [/P:hhh] [/M:hhhh]

- **Una unidad**: la primera tarjeta de disco de cualquier ranura. Es de
  **soporte extraíble** (bit 11 de los atributos): el núcleo le da la letra
  de la X: hacia abajo (docs/UNIDADES.md), le pregunta «¿ha cambiado?» antes
  de usarla y UNIDADES la llama «Tarjeta PCMCIA (HSPPCM)».
- Al cargarse enseña su registro (el chip, cada ranura, el CIS, la
  configuración, el disco) y la letra; `/Q`, solo la línea de la letra. Sin
  tarjeta se queda igual y dice qué letra tendrá.
- **En caliente**: en cada «¿ha cambiado?» (MEDIA CHECK) se mira la ranura
  (el estado y el aviso de cambio): sacada, «cambiada» y la ranura se apaga;
  metida otra (aunque sea entre dos accesos, por el aviso), «cambiada» y se
  prepara en el siguiente acceso (BUILD BPB, leer o escribir), en la ranura
  que sea. Leer sin tarjeta: «unidad no preparada».
- **Quitar con seguridad** (`PCMCIA /QUITAR`): INT 21h AH=0Dh (el núcleo
  escribe lo pendiente: la FAT y el FSInfo) y la del controlador: `FLUSH
  CACHE` y `STANDBY IMMEDIATE` a la tarjeta y la ranura sin corriente. Hasta
  que se saque, no se vuelve a usar.
- Una tarjeta que no es de disco (un módem, una de red) se apunta en el
  registro y se apaga; una que falla no se vuelve a probar hasta sacarla.
- Si el sistema ha arrancado **desde la tarjeta** (PCMBOOT, ver abajo), no se
  carga: el controlador ya es de PCMBOOT y tocarlo dejaría el sistema sin
  disco.
- Ocupa unos **7,3 KB** (el código, las dos ranuras con su CIS, un sector y
  1,5 KB de registro). Admite DEVICEHIGH.

### INT 2Fh AH=DDh

- **AX=DD00h**: ¿está? AL=FFh, BX=4850h ('HP'), CX=versión, ES:DI = la
  información (`lib/pcic_def.inc`: la cabecera `I_*`, «HPCM», con las
  ranuras `R_*` y el registro de texto).
- **AX=DD01h**: quitar con seguridad la tarjeta de la unidad. AX=0 hecho,
  1 no hay ninguna.
- **AX=DD02h**: volver a mirar las ranuras. AX=0 hay disco, 1 no.

## PCMBOOT: arrancar desde la tarjeta

El **disquete de arranque PCMCIA** (`build/pcmcia-disquete.img`): su sector
de arranque carga `PCMBOOT.SYS` (en 0070:0000, como el núcleo) y este, sin
DOS:

1. busca el controlador, prepara la primera tarjeta de disco y lee su
   partición (todo lo de arriba, con lo mismo que HSPPCM: `lib/pcic.inc`);
2. lee el sector 0 de la tarjeta en 0:7C00h; si no lleva la firma 55AAh, no
   arranca de ella;
3. dice lo que ha visto y espera **2 s** (Esc: arrancar del disquete);
4. se queda **arriba de la memoria convencional** (baja 0:413h 7 KB: el
   código, la información y el registro) con su **INT 13h**: la tarjeta es
   el **disco 80h** y los discos de la BIOS van **un número más arriba** (el
   interno pasa a 81h; la BIOS sigue viéndolo como 80h); 0:475h cuenta uno
   más;
5. salta a 0:7C00h con DL=80h, como la BIOS: el MBR de la tarjeta arranca
   Hispa-486, que la tiene como **C:** (es el disco de arranque y no es
   USB: docs/UNIDADES.md) y el disco interno, si tiene FAT (Windows 98),
   como D:.

Si algo falla (sin controlador, sin tarjeta, sin FAT, sin sector de
arranque) o se pulsa Esc, lo dice, espera una tecla (o 15 s), apaga las
ranuras y arranca **Hispa-DOS del disquete** (con el sector de arranque de
siempre, que va dentro de `PCMBOOT.SYS`, y la BPB del disquete): CONFIG.SYS
carga HSPPCM.SYS y AUTOEXEC.BAT deja el informe en `A:\PCMCIA.TXT` (y en la
tarjeta, si HSPPCM la lee).

La INT 13h del disco 80h: 00h, 01h, 02h, 03h (CHS), 04h, 08h, 0Ch, 0Dh, 10h,
11h, 14h, 15h, 41h-44h, 47h y 48h (EDD 1.1, «geometría válida», **no
extraíble**: es el disco del sistema). La geometría (CHS) es la de la BPB de
la partición, la que puso quien la formateó (la imagen, INSTALAR en QEMU);
el MBR y los sectores de arranque de Hispa-DOS van por LBA de todos modos.
AH=08h devuelve en DL los discos de 0:475h (también para los de la BIOS:
unas BIOS lo leen de ahí y otras lo llevan aparte). **AX=DD00h con
BX=5043h** ('PC'): BX=4850h y ES:DI = la información, como la INT 2Fh de
HSPPCM (para PCMCIA.COM, y para que HSPPCM sepa que no debe cargarse).

Con PCMBOOT no hay «en caliente»: la tarjeta es el disco del sistema
(`PCMCIA /QUITAR` dice que se apague antes).

## PCMCIA.COM

    PCMCIA                      qué hay en cada ranura y la letra de la tarjeta
    PCMCIA /INFORME [archivo]   todo en un archivo
    PCMCIA /QUITAR              quitar con seguridad
    PCMCIA /MIRAR               volver a mirar las ranuras
    /CALLA                      sin aviso si no hay PCMCIA (AUTOEXEC.BAT)

El informe (por omisión `\PCMCIA.TXT` en la tarjeta o, si no se lee, en la
unidad de arranque) lleva: quién lleva la PCMCIA (HSPPCM o PCMBOOT), el chip
(identificación, registro 1Fh y revisión), la ventana del CIS, la letra; por
ranura, los registros de índice, estado, energía y Vcc, el control 1 de
Cirrus (con su bit de detección de 5 V), las veces que se ha preparado, la
función, los puertos y el COR, el disco (modelo, serie, versión, sectores,
partición), los sectores leídos y escritos y el último estado ATA; **el CIS
en hexadecimal** con sus tuplas (y las cadenas de VERS_1); y el **registro**
del controlador. Sin HSPPCM ni PCMBOOT, `/INFORME` escribe igualmente lo que
contestan los puertos 3E0h y 3E2h (registro 00h de las cuatro ranuras).

## Los medios para el Armada

`make pcmcia-medios` (`tools/mkpcmcia.sh`, en el PC: instala en QEMU):

- `build/pcmcia-disquete.img`: el disquete (sector de arranque PCMBOOT,
  `PCMBOOT.SYS`, `KERNEL.SYS`, `COMMAND.COM`, el CONFIG.SYS y el AUTOEXEC.BAT
  de `sistema/pcmcia/`, y en `\HISPADOS` HSPPCM, PCMCIA, TECLADO, UNIDADES y
  EDITAR). AUTOEXEC.BAT pone `TECLADO SP`.
- `build/hispa486-cf.img` (y `.zip`): **Hispa-486 instalado** por INSTALAR
  en QEMU desde `hispa486-usb.img` en un disco de **900 MiB** (cabe en
  cualquier CF de «1 GB», que según la marca tienen de unos 960 a 1.030
  MB). Partición FAT16 desde el sector 63. Su
  AUTOEXEC.BAT lleva, antes del escritorio, `PCMCIA /INFORME /CALLA`: al
  arrancar desde la tarjeta deja `C:\PCMCIA.TXT`; desde un disco IDE no
  hace nada. Se graba con balenaEtcher (el `.zip` tal cual), Rufus («Imagen
  DD») o dd: **se borra la tarjeta**.

## Las pruebas

`tests/run_pcmcia_tests.sh` (en `make test`):

1. **El simulador** (`tests/pcmcia/pcic_sim.py`, KVM, como
   `tests/cdaudio/hspcd_sim.py`): los programas de verdad en modo real en la
   máquina mínima de `tests/yukon_sim.py`, con la memoria superior sin
   memoria (lo que se lee ahí lo contestan las ventanas del PCIC simulado).
   El PCIC es un 82365SL (A o B), un CL-PD6722 o un CL-PD6710 (que repite la
   ranura); las tarjetas, una CF con el CIS de las de verdad (DEVICE,
   VERS_1, MANFID, FUNCID, FUNCE, CONFIG y las cuatro entradas: memoria, E/S
   contigua, primaria y secundaria), su COR y su disco ATA (IDENTIFY,
   READ/WRITE SECTORS, FLUSH, STANDBY, con BSY y DRQ) sobre imágenes hechas
   con mtools; y un módem. El modelo se queja si se toca la memoria de
   atributos sin corriente o en reinicio, si se lee el dato con 8 bits o por
   una ventana de 8, si se manda una orden con el disco ocupado, si se pone
   Vpp... Prueba: detección de cada chip, tensiones (5 V; 3,3 V con /3V en
   Cirrus; una tarjeta de 5 V a 3,3 V no llega a «lista»), el CIS, los
   puertos y la ventana cuando los primeros están ocupados, `/P:` y `/M:`,
   leer (la raíz con `AÑO.TXT`, su contenido con la ñ, 300 sectores de una
   vez), escribir (desde 7000:0FF0, y mtools lo lee), fuera del disco,
   sacar, meter otra en la otra ranura (FAT32 sin tabla), cambiarla entre dos
   accesos, quitar con seguridad, PCMCIA (resumen, informe, quitar); sin
   tarjeta al arrancar, sin controlador, con PCMBOOT, sin formato, `/?`. Y
   **PCMBOOT entero**: el disquete hecho con mtools (con `bootpcm.bin`) desde
   su sector 0, la tarjeta arrancada (su sector 0 en 0:7C00h con DL=80h), la
   memoria (0:413h), y su INT 13h: 08h, 41h, 15h, 02h (CHS), 42h, 43h (con
   la ñ), 48h, DD00h, el interno como 81h, el 82h que no existe, el disquete
   sin tocar; PCMCIA /INFORME tras arrancar; y los fallos: sin tarjeta, sin
   controlador, Esc, sin sector de arranque (al disquete, con su
   `KERNEL.SYS`).
2. **QEMU, el disquete PCMCIA sin PCMCIA**: PCMBOOT lo dice, con una tecla
   arranca Hispa-DOS del disquete, HSPPCM no se queda y dice por qué,
   `A:\PCMCIA.TXT` con los puertos, y el teclado español (ñ, \, @, Ñ).
3. **QEMU, Hispa-486 desde la «tarjeta»**: QEMU no tiene PCMCIA, pero una CF
   ya configurada habla ATA como un disco IDE. `PCMBIDE.SYS` (PCMBOOT con
   `-DPRUEBA_IDE`) se salta el PCIC y usa como «tarjeta» el disco maestro del
   canal secundario (170h) con la imagen de la CF; todo lo demás es lo de
   verdad: su INT 13h, el núcleo arrancando de ella, Hispa Ventanas,
   UNIDADES (C: la tarjeta, de arranque; D: el disco interno), PCMCIA, el
   informe `C:\PCMCIA.TXT`, escribir `C:\AÑO.TXT` con la ñ (y leerlo con
   mtools en la imagen) y el teclado español.
4. **La imagen de la CF, sola** como disco IDE: arranca al escritorio y, sin
   PCMCIA, no deja informe.

### Lo que no demuestran

Que el PCIC del Armada (¿PD6720, PD6722, PD6729?), su BIOS (¿deja el chip
despierto?, ¿INT 15h AH=86h?) y la CF SMART se porten como los modelos.
Para eso, el informe `PCMCIA.TXT` de la primera prueba en el equipo
(`/root/FTP/HispaDOS/Pruebas/Pendientes/Compaq-Armada-1130T/PCMCIA-1/`). Lo
que hay que mirar en él si falla:

- sin «PCMCIA: ... en 03E0h»: el chip no contesta en 3E0h (¿apagado por la
  BIOS, PD6729 sin su BAR?): el informe sin controlador dice qué leen los
  puertos;
- «no se enciende» / «no dice lista»: la energía (registro 02h y el estado
  01h, con su bit 6);
- CIS vacío (todo FFh): la ventana de memoria (pruebe `/M:` con otro
  segmento) o las esperas;
- «el disco no contesta»: los puertos (pruebe `/P:`) o el ancho de la
  ventana (07h);
- arranca HSPPCM pero no PCMBOOT: la INT 13h (el registro de PCMBOOT va en
  `C:\PCMCIA.TXT` solo si ha arrancado).

## Para Hispa-Pentium

- Los puentes **CardBus** de los portátiles Pentium II/III (TI PCI1xxx,
  O2Micro OZ6xxx, Ricoh R5C4xx, ToPIC) llevan **los mismos registros ExCA**
  del 82365 para las tarjetas de 16 bits, **en memoria**: BAR0 + 800h (y a
  menudo, también por 3E0h si la BIOS lo deja así: el modo «legacy»). Lo de
  `lib/pcic.inc` vale casi tal cual si `pc_rd`/`pc_wr` pasan a ser un
  acceso por memoria (una función por puente) y las ventanas se programan
  igual (más el registro de la página alta de la memoria, 40h + ventana, en
  CardBus: la ventana puede ir encima de 16 MB y deja de pisar la memoria
  superior). Ese sería el primer paso en Castel: `pcmcia.cas` con un
  «acceso ExCA» por puerto o por memoria, y el CIS, la configuración y el
  ATA de aquí.
- Las tarjetas **CardBus** de 32 bits (red, USB 2.0, CF CardBus) son PCI de
  verdad detrás del puente: hay que asignarles bus, memoria e IRQ (lo que
  hace `yenta_socket` en Linux); es otro trabajo.
- En Hispa-Pentium el disco de la tarjeta iría a la capa de discos (como
  las memorias USB, con «quitar con seguridad» y la interrupción de cambio
  del puente en vez del sondeo). PCMBOOT no haría falta si el cargador de
  Hispa-Pentium sabe leer la tarjeta; mientras no, el disquete de PCMBOOT
  sirve también para arrancar un Hispa-Pentium instalado en la CF (es un
  disco 80h por INT 13h).
- El Armada 1130T, con 32 MB y un Pentium sin MMX, va justo para
  Hispa-Pentium: la gama que le toca es Hispa-486.
