# PCMCIA: tarjetas de disco (CompactFlash), de red (NE2000, 3Com 3C589) y Wi-Fi (Lucent WaveLAN) en Hispa-386 e Hispa-486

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
| `lib/pcic_red.inc` | Las tarjetas de **red** NE2000 (Accton EN2216...): puertos, IRQ, COR, MAC y nombre para HSPRED. Solo en HSPPCM. Ver «Tarjetas de red». |
| `lib/pcic_el3.inc` | Las tarjetas de **red 3Com EtherLink III** (3C589, 3C589B/C/D): 16 puertos, el COR en 10000h, la IRQ, la MAC de su EEPROM. Solo en HSPPCM. Ver «3Com EtherLink III (3C589)». |
| `lib/pcic_wl.inc` | Las **Wi-Fi con el chip Hermes** (Lucent WaveLAN/IEEE, ORiNOCO Silver/Gold, PC24E-H-ET): 64 puertos de 16 bits, el COR (3E0h), sin IRQ; las mueve HSPWIFI. Solo en HSPPCM. Ver «Wi-Fi Hermes (Lucent WaveLAN)». |
| `lib/pcic.inc`, `lib/pcic_def.inc` | Lo común: el controlador 82365, la tarjeta (encender, CIS, configurar) y el disco ATA. Lo usan `HSPPCM.SYS` y `PCMBOOT.SYS`; `pcic_def.inc` (los registros y las estructuras) también `PCMCIA.COM`. |
| `lib/pcic_cbini.inc`, `lib/pcic_cb.inc`, `lib/pcic_cbio.inc` | Los **puentes CardBus** del PCI (TI PCI1xxx, O2Micro, Ricoh, ENE...): buscarlos y prepararlos (al arrancar), la corriente por el registro del zócalo (residente) y lo común con `PCMCIA.COM` (configuración PCI, registros en la memoria, nombres). Ver «Puentes CardBus». |
| `tools/mkpcmcia.sh` | Los medios: el disquete (`build/pcmcia-disquete.img`) y la imagen de Hispa-486 para la CF (`build/hispa486-cf.img` y `.zip`). `make pcmcia-medios`. |
| `sistema/pcmcia/` | `CONFIG.SYS`, `AUTOEXEC.BAT` y `LEEME.TXT` del disquete. |
| `tests/pcmcia/pcic_sim.py`, `tests/pcmcia/el3_sim.py`, `tests/run_pcmcia_tests.sh` | Las pruebas (abajo). |
| `tools/mkred_pcmcia.sh`, `sistema/pcmcia/red/` | El disquete de la red PCMCIA para un Hispa-DOS ya instalado (`INSTALA.BAT`). |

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

## Puentes CardBus (HP OmniBook 4100 y los portátiles Pentium II/III)

Los portátiles de después de 1997 no llevan un 82365 en el bus ISA sino un
**puente CardBus** en el PCI (clase 0607h; el OmniBook 4100, un **TI
PCI1250**, 104C:AC16, con una función por ranura: 00:04.0 y 00:04.1). Para
las tarjetas de **16 bits** (las CF de disco, la NE2000) llevan los mismos
registros «ExCA» del 82365, así que todo lo de arriba vale igual; lo que
hay que hacer antes (`cb_busca`, en `pc_busca`, por la BIOS PCI, INT 1Ah
AX=B1xxh), en cada función:

- **La orden PCI** (04h): E/S, memoria y bus master (como Linux). Sin la
  E/S y la memoria, las ventanas de la tarjeta no contestan.
- **El control del puente** (3Eh): las IRQ de las tarjetas de 16 bits **por
  ISA** (bit 7) y sin el reinicio de CardBus (bit 6).
- **TI** (104Ch): el modo de las IRQ (92h, bits 2-1) si es «solo PCI» (00),
  a «ISA en serie» (10; si la BIOS puso otro, se deja: el OmniBook trae 11,
  todo en serie, y el PIIX4 tiene la IRQ en serie activa, 64h = D0h); en
  los PCI1250/1251/1450, el diagnóstico (93h) sin la IREQ ni los cambios
  por PCI (bits 6 y 5; el OmniBook trae 61h); en los PCI1130/1131, el
  control de la tarjeta (91h) sin los bits 5-3. Es lo que hace Linux
  (`ti113x.h`) cuando no hay IRQ de PCI (el OmniBook no la tiene: 3Ch = FFh).
- **Los ExCA en un puerto** (registro 44h, «16-bit legacy mode base», del
  estándar: lo comparten las dos funciones; la ranura de la función 1 va
  en el índice 40h): si la BIOS no lo puso (el OmniBook sí: 3E1h), 3E0h, o
  3E2h si en 3E0h ya contesta otro. Así `pc_busca` encuentra cada ranura
  como un 82365 (identificación 84h) y lo demás (CIS, ventanas, COR, ATA,
  red, en caliente) es lo de siempre, también en modo V86. Un puente que no
  deja el 44h: «sin ExCA por puertos», y no se usa.
- **La BAR0** (los registros del zócalo, 4 KB; los ExCA también están en
  +800h): la de la BIOS o, si no puso ninguna (el OmniBook), **4 KB por
  encima de la memoria**: el final de la RAM por INT 15h E820h (E801h si
  no), redondeado a 16 MB y 16 MB más (en el OmniBook, 160 MB: 0B000000h y
  0B001000h; sin el bit 20, sin A20), lejos de las BAR de los demás (se
  supone que ninguna pasa de 256 MB). Se comprueba que **contesta**:
  escribiendo un registro ExCA por el puerto y leyéndolo por la memoria (si
  la dirección fuera RAM, no lo seguiría); si no, se vuelve a dejar a 0 y
  la ranura va sin registros del zócalo (5 V por el 02h de los ExCA). Por
  debajo de 16 MB no se puede: ahí está la RAM. Se llega a ella con el modo
  «irreal» (modo real) o con INT 15h AH=87h (modo V86: HSPEMM). El zócalo,
  sin interrupciones (04h = 0: todo por sondeo, como siempre), los cambios
  borrados y las páginas altas de las ventanas de memoria (ExCA 40h-44h,
  solo en la memoria) a 0.

**La corriente**, en cada tarjeta: el estado del zócalo (08h) dice qué es.
**CardBus de 32 bits** (bit 5): no se enciende; «tarjeta CardBus de 32
bits: la maneja Hispa-Pentium (en DOS no se usa)». **De 16 bits**: Vcc a
**3,3 V** si la tarjeta lo admite (bit 11, sus patillas VS) y si no a **5 V**
(bit 10); sin ninguno de los dos, se le pide al puente que las vuelva a
mirar (registro 0Ch, bit 14: CVSTEST). La da el **control del zócalo** (10h:
20h 5 V, 30h 3,3 V, Vpp nunca) y el 02h de los ExCA lleva lo mismo (bits
4-3: 10h o 18h, más las salidas: D0h o D8h). `/3V` no cuenta aquí. Al
apagar, los dos a 0.

El registro (y `PCMCIA /INFORME`) lo dice así:

    Puente CardBus 00:04.0 TI PCI1250 (104C:AC16): orden 0007h, control 03C0h->0380h, TI 92h=66h, 93h=61h->01h, ExCA por 03E0h+00h, BAR0 0B000000h (puesta).
    PCMCIA: puente CardBus TI PCI1250 (104C:AC16) (id. 84h) en 03E0h, 2 ranuras.

`PCMCIA /INFORME` añade, con HSPPCM o sin él, cada función 0607h del PCI:
su espacio de configuración (256 octetos) y, si tiene BAR0, los registros
del zócalo (0-1Fh) y los ExCA de la memoria (800h-83Fh, sin el 804h, que se
borra al leerlo); y en cada ranura de un puente, la función, la BAR0 y el
estado y el control del zócalo en ese momento.

**El IBM ThinkPad 380XD** lleva, según las fuentes, un **TI PCI1131**
(104C:AC15: la guía del usuario de IBM dice «Texas Instruments PCI-1131
CardBus Controller», dos líneas en el Administrador de dispositivos) o un
PCI1250A (104C:AC16, en algún foro). **Los dos los sabe HSPPCM** (el 1131,
con su 91h; el 1250, con su 93h) y los dos están en las pruebas con la
3C589D (`tests/pcmcia/el3_sim.py`, «380XD»). El PCI1130/1131 en modo «ISA»
(92h = 02h, las IRQ por patillas paralelas) se deja como lo deje la BIOS;
solo «solo PCI» (00) se cambia a «ISA en serie». **Sin probar en el
equipo**: cuál es lo dirá la primera línea del registro («Puente CardBus
00:xx.x TI PCI1131 (104C:AC15)...»). Los INF del Windows 98 que trae el
380XD (en francés) tienen los dos (`PCMCIA.INF`: AC12h, AC15h, AC16h), sin
decir cuál es el suyo.

Escrito con el estándar PC Card (el puente CardBus) y el manual público del
TI PCI1250; para ver qué hace cada puente, `yenta_socket.c`, `ti113x.h` e
`i82092.c` de Linux (GPL-2.0), solo leídos. **El 82365 ISA del Armada sigue
igual** (sin BIOS PCI o sin puentes, `cb_busca` no hace nada). Ocupa ~0,9 KB
más residente (HSPPCM, PCMBOOT: 8 KB).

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

    DEVICE=C:\HISPADOS\HSPPCM.SYS [/Q] [/3V] [/P:hhh] [/M:hhhh] [/IRQ:n]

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
- Una tarjeta de **red** NE2000 o 3Com 3C589 (FUNCID 06h) se configura para
  HSPRED y queda encendida (ver «Tarjetas de red»); una de otra clase (un módem) se
  apunta en el registro y se apaga; una que falla no se vuelve a probar
  hasta sacarla.
- Si el sistema ha arrancado **desde la tarjeta** (PCMBOOT, ver abajo), la
  ranura del disco es de PCMBOOT y tocarla dejaría el sistema sin disco: sin
  tarjeta de red, HSPPCM no se carga; con una de red en la otra ranura (la
  CF en una y la EN2216 en la otra, en el Armada), se queda **solo para la
  red**: sin unidad, sin tocar la ranura de PCMBOOT (de ella copia lo que
  sabe PCMBOOT, para PCMCIA.COM) y con su INT 2Fh para HSPRED
  (`I_ORIGEN` = 2; PCMCIA.COM lo trata como PCMBOOT).
- Ocupa unos **12,8 KB** (el código, también el de las tarjetas de red, las
  dos ranuras con su CIS, un sector y 1,5 KB de registro; eran 7,3 KB antes
  de la red, 11,2 KB con los puentes CardBus y 1,6 KB más con la 3Com
  3C589). Admite DEVICEHIGH.
- `/IRQ:n`: la IRQ de la tarjeta de red (por omisión, la primera libre que
  llegue; `/IRQ:0`, ninguna: HSPRED por sondeo).

### INT 2Fh AH=DDh

- **AX=DD00h**: ¿está? AL=FFh, BX=4850h ('HP'), CX=versión, ES:DI = la
  información (`lib/pcic_def.inc`: la cabecera `I_*`, «HPCM», con las
  ranuras `R_*` y el registro de texto).
- **AX=DD01h**: quitar con seguridad la tarjeta de la unidad. AX=0 hecho,
  1 no hay ninguna.
- **AX=DD02h**: volver a mirar las ranuras. AX=0 hay disco, 1 no.

## Tarjetas de red

Las NE2000 de PC Card (16 bits, el DP8390 de National o un clónico) como la
**Accton EN2216** del Compaq Armada 1130T, y las demás que lleva `pcnet_cs`
en Linux. `lib/pcic_red.inc`, escrito con el estándar PC Card, la hoja de
datos pública del DP8390 y, para ver qué hacen las tarjetas de verdad, el
`pcnet_cs.c` de Linux (GPL-2.0), solo leído. Cuando el CIS dice **FUNCID
06h** (red), `pc_prepara` le pasa la tarjeta a `pc_red`:

1. **Las entradas** `CFTABLE_ENTRY` enteras (la de por omisión deja su E/S
   y su IRQ a las siguientes): el índice, las líneas de dirección, el ancho
   (8/16 bits), el primer rango de E/S y la máscara de IRQ. Vale la primera
   con **32 puertos** (5 líneas o más). Si decodifica menos de 10 líneas, va
   en cualquier sitio alineado: el primer hueco de 32 puertos que se lea
   todo FFh entre **300h, 320h, 340h, 360h** y 100h-1E0h; si decodifica la
   dirección entera, en el de su rango. (`/P:` es solo para la de disco.)
2. **El COR** (en la dirección de la tupla CONFIG; en las NE2000, 3F8h): el
   índice con el bit 6, la interrupción **por nivel** (como hace Linux).
3. **La ventana de E/S 0** sobre los 32 puertos: 16 bits según IOIS16
   (07h = 02h) o de 8 si el CIS solo dice 8; tarjeta de E/S (03h = 60h).
4. **¿Contesta?** Se reinicia el DP8390 (leer y escribir +1Fh) y se espera
   su bit RST; si no, «la tarjeta de red no contesta» y se apaga.
5. **La MAC**: algunas marcas la guardan en la memoria de atributos, en
   0FF0h (octetos pares): si empieza por uno de sus fabricantes (Accton
   00:00:E8, Allied Telesis, Kingston, IBM...: la tabla de `pcnet_cs`), se
   apunta; si no, HSPRED leerá la de la PROM.
6. **La IRQ**: con `/IRQ:n`, esa (0: ninguna). Si no, la primera de **10,
   11, 9, 5 y 3** que admita el CIS y que nadie parezca usar (enmascarada en
   el PIC, sin puerto serie COM2/COM4 en la 3 y sin ninguna tarjeta PCI en
   ella: el registro 3Ch de todas, por la BIOS PCI) y que **llegue de
   verdad**: se lleva por el PCIC (registro 03h), se engancha un momento su
   vector y se le pide a la tarjeta una interrupción (el fin de un DMA
   remoto de 2 octetos, RDC); si no entra en 50 ms, se apunta «la IRQ n no
   llega» y se prueba la siguiente. Sin ninguna, **IRQ 0**: HSPRED irá por
   sondeo (en cada tic del reloj).
7. **El nombre** corto, de VERS_1: «ACCTON» «EN2216-PCMCIA-ETHERNET» →
   «Accton EN2216».

La ranura queda en **`RE_RED`** (6) con `R_IO`, `R_IRQ`, `R_ANCHO`,
`R_MAC` y `R_NOMBRE` (`lib/pcic_def.inc`), que HSPRED lee por INT 2Fh
AX=DD00h (docs/RED.md, «NE2000 PCMCIA e ISA»). Al cargarse, además del
registro, una línea por tarjeta (también con `/Q`):

    PCMCIA: red NE2000 (Accton EN2216) en E/S 0300h, IRQ 10; la usará HSPRED.

La tarjeta de red tiene que estar puesta **al arrancar**: HSPPCM la prepara
al cargarse (en la ranura que sea, también si en la otra hay una CF) y
HSPRED la toma al cargarse; meterla después la prepara HSPPCM en el
siguiente «¿ha cambiado?» del disco, pero HSPRED ya no se entera. `PCMCIA`
la enseña («tarjeta de red NE2000 lista (para HSPRED), Accton EN2216, E/S
0300h, IRQ 10»).

Con **dos tarjetas de red** (una en cada ranura), la segunda no mira los
puertos de la primera (leer en los de una NE2000 puede reiniciarla: +1Fh) ni
toma su IRQ (en ISA no se comparte). HSPRED usa la primera.

### Las tarjetas de red de PC Card

| Tarjeta | Chip | Estado |
|---|---|---|
| Accton EN2216 (y las NE2000 de `pcnet_cs`: EN2212, Allied Telesis, Kingston, IBM...) | NE2000 (DP8390) | ⚠️ Hecha el 02/12/2026 para el Compaq Armada 1130T; **sin probar en la tarjeta de verdad**. Probada contra el modelo y en QEMU (`ne2k_isa`). |
| **3Com 3C589D** (y 3C589, 3C589B/C: MANFID 0101h/0589h) | EtherLink III | ⚠️ Hecha el 11/12/2026 para el **IBM ThinkPad 380XD**; **sin probar en la tarjeta de verdad**. Probada contra un modelo (`tests/pcmcia/el3_sim.py`), también de punta a punta (DHCP, PING, DESCARGAR). QEMU no tiene EtherLink III. |
| **Lucent WaveLAN/IEEE, ORiNOCO Silver/Gold** (PC24E-H-ET; MANFID 0156h/0002h) | Hermes I (Wi-Fi 802.11b) | ⚠️ Hecha el 12/12/2026 para el **IBM ThinkPad 380XD**; **sin probar en la tarjeta de verdad**. Probada contra modelos (`tests/pcmcia/wl_sim.py` y el del firmware, `tests/wifi/hermes_modelo.c`), también de punta a punta (WEP, DHCP, PING) en QEMU. Solo abierta y WEP: docs/WIFI.md, «Lucent WaveLAN / ORiNOCO». |
| 3Com 3C562 (red y módem), 3C574 (Fast EtherLink), 3CCFE575 (CardBus) | — | No se hacen (no hay ninguna en el taller): la 3C562 y la 3C574 se parecen a la 3C589 pero con otras cosas (dos funciones, MII); la 3CCFE575 es CardBus de 32 bits (Hispa-Pentium). |

### 3Com EtherLink III (3C589)

La **3Com EtherLink III 3C589D-TP** de Carlos, para el **IBM ThinkPad
380XD**. `lib/pcic_el3.inc`, escrito con el estándar PC Card, la
documentación pública de la familia EtherLink III de 3Com y, para ver qué
hace la tarjeta, el `3c589_cs.c` de Linux (GPL-2.0), solo leído. Cuando el
CIS dice FUNCID 06h y **MANFID 0101h (3Com) / 0589h**, `pc_red` le pasa la
tarjeta a `el_red` en vez de tratarla como NE2000:

1. **La entrada**: la primera `CFTABLE_ENTRY` con E/S (la 1 en las 3C589;
   sin ninguna, la 1, como Linux).
2. **Los 16 puertos**: los de su rango si el CIS los dice (y están libres);
   si no, el primer hueco de 16 que se lea todo FFh entre **300h, 310h,
   320h, 340h, 350h, 360h** y 100h-1C0h (nunca 200h-2FFh, de la Sound
   Blaster, ni 330h, el MPU-401). La tarjeta no mira la dirección: Linux
   también la pone donde quiere.
3. **El COR**, en la dirección de la tupla CONFIG, que en las 3Com es
   **10000h** (3 octetos: `R_CFGBH` lleva los bits 16-23; la ventana de
   memoria se pone en esa página): el índice con el bit 6 (interrupción por
   nivel).
4. **La ventana de E/S 0** sobre los 16 puertos, **siempre de 16 bits**
   (07h = 01h, como el `IO_DATA_PATH_WIDTH_16` de Linux); tarjeta de E/S.
5. **¿Contesta?** Sus registros van por **ventanas** (la orden en +0Eh,
   `SelectWindow`): en la ventana 1 el estado (+0Eh) dice 001 en los bits
   15-13 y en la 0, 000. Si no cambian, «la tarjeta de red 3Com no
   contesta» y se apaga.
6. **Encendida**: +04h = 1 y el **registro de recursos** (+08h) a 3F00h,
   como manda Linux para la PC Card (la IRQ de verdad la lleva el PCIC).
7. **La MAC**: las palabras 0-2 de su **EEPROM** (ventana 0: +0Ah la orden
   80h + palabra, se espera a que se vaya «ocupada», bit 15, y +0Ch el
   dato), el octeto alto primero. 6060h en la primera es que los puertos
   chocan con otro aparato (lo dice y se apaga); toda a FFh o a 0, tampoco.
8. **La IRQ**: como en la NE2000 (`/IRQ:n`, o la primera de 10, 11, 9, 5 y 3
   que admita el CIS, que no use nadie y que llegue de verdad), pero la
   interrupción de prueba es una **de mentira** (la orden `FakeIntr`, que
   pone IntReq, con su permiso), en la ventana 1 (en la 0 la tarjeta no
   interrumpe). Después, la tarjeta se queda callada (sin permiso de
   interrupción) hasta HSPRED.
9. **El nombre**: «3Com» y el producto de VERS_1 («3Com Corporation»
   «3C589D» «TP/BNC LAN Card Ver. 2a» → «3Com 3C589D»).

La ranura queda en `RE_RED` con **`R_CHIP` = 1** (`RC_EL3`; 0 es la
NE2000), y HSPRED la toma sola (docs/RED.md, «3Com 3C589 (PC Card)»). Al
cargarse, en el registro:

    Ranura 1: red 3Com EtherLink III (3Com 3C589D): configuración 01h (COR 41h en 010000h), E/S 0300h-030Fh, 16 bits.
    Ranura 1: IRQ 10, MAC 00:60:08:12:AB:CD (de su EEPROM).
    Ranura 1: 3Com: fabricante 6D50h (EEPROM 6D50h), producto 9058h; estado 0000h en la ventana 0 y 2000h en la 1.
    PCMCIA: red 3Com EtherLink III (3Com 3C589D) en E/S 0300h, IRQ 10; la usará HSPRED.

y `PCMCIA` la enseña como «tarjeta de red 3Com EtherLink III lista (para
HSPRED), 3Com 3C589D, E/S 0300h, IRQ 10».

Y un arreglo de paso: la `FUNCE` 01h 01h de una tarjeta de red es
«tecnología: Ethernet», no «interfaz ATA»; ya no se toma por un disco (en
PCMBOOT, que no lleva lo de la red, una tarjeta así habría pasado por
disco).

**HSPPCMR.SYS** (`-DPRUEBA_RED`, solo para las pruebas): QEMU no tiene
PCMCIA; sin PCIC, publica la `ne2k_isa` de QEMU (300h) como la tarjeta de
red de la ranura 1, con la misma prueba de la IRQ, para probar HSPRED de
punta a punta (DHCP, PING, DESCARGAR) tal como en el Armada.

### Wi-Fi Hermes (Lucent WaveLAN)

La **Lucent WaveLAN/ORiNOCO PC24E-H-ET** de Carlos, para el **ThinkPad
380XD**. `lib/pcic_wl.inc`, escrito con el estándar PC Card, la
documentación pública del Hermes/Prism y, para ver qué hace la tarjeta, el
`orinoco_cs.c`/`hermes.c` de Linux (GPL-2.0), solo leídos. HSPPCM solo
**prepara la ranura**; lo de dentro (el firmware: buscar, WEP, enviar) lo
lleva el núcleo Wi-Fi (`wifi/nucleo/radio_hermes.c`, docs/WIFI.md). Cuando
el CIS dice FUNCID 06h y **MANFID 0156h (Lucent/Agere) / 0002h** (o, sin
MANFID, «WaveLAN» u «ORiNOCO» en VERS_1), `pc_red` se la pasa a `wl_red`:

1. **La entrada**: la primera `CFTABLE_ENTRY` con 64 puertos o más (6
   líneas de dirección); si no, la primera con E/S; sin ninguna, la 1.
2. **Los 64 puertos**: los de su rango si el CIS los dice (alineados a 64,
   libres y sin pisar la otra ranura); si no, el primer hueco de 64 que se
   lea todo FFh entre **100h, 180h, 300h y 140h** (ni 200h-2FFh, de la Sound
   Blaster; 140h el último: en el 380XD la BIOS pone la CF de arranque en
   170h). La tarjeta no mira la dirección.
3. **El COR**, en la dirección de la tupla CONFIG (en las Lucent, **3E0h**):
   el índice con el bit 6. Se vuelve a leer, para el registro.
4. **La ventana de E/S 0** sobre los 64 puertos, **siempre de 16 bits**
   (07h = 01h): el Hermes solo habla por palabras. Tarjeta de E/S **sin
   IRQ** (03h = 60h).
5. **¿Contesta?** Hasta 1 s a que el registro de órdenes deje de leerse
   FFFFh (el firmware arranca tras el COR); luego **SWSUPPORT0** (+28h)
   tiene que guardar lo que se le escribe (7D1Fh y 1234h; queda 7D1Fh, la
   marca de Linux). Si no, «la tarjeta Wi-Fi Hermes no contesta en sus
   puertos» y se apaga.
6. **Callada**: sin interrupciones de la tarjeta (+32h = 0) y todo visto
   (+34h = FFFFh). La MAC, no: está en el firmware y la lee el núcleo.
7. **El nombre**: la primera palabra del fabricante y el producto de VERS_1
   («Lucent Technologies» «WaveLAN/IEEE» → «Lucent WaveLAN/IEEE»).

La ranura queda en `RE_RED` con **`R_CHIP` = 2** (`RC_HERMES`), `R_IRQ` = 0 y
`R_MAC` a cero. **HSPRED no la toma** (`find_pcm` la salta: es de HSPWIFI) y
`rp_wifi_pcm` (`lib/redpref.inc`) la encuentra para HSPWIFI (su puerto),
HSPRED /AUTO y WIFI (hay Wi-Fi). Al cargarse, en el registro:

    Ranura 1: Wi-Fi Hermes (Lucent WaveLAN/IEEE): configuración 01h (COR 41h en 03E0h), E/S 0100h-013Fh, 16 bits.
    Ranura 1: IRQ ninguna (el núcleo Wi-Fi, HSPWIFI, mirará la tarjeta en cada tic del reloj), MAC la de su firmware (la lee HSPWIFI).
    Ranura 1: Hermes: registro de órdenes 0000h, sucesos 0000h, SWSUPPORT0 7D1Fh (contesta); COR leído 41h.
    PCMCIA: Wi-Fi Hermes (Lucent WaveLAN/IEEE) en E/S 0100h, IRQ ninguna (por sondeo); la usará HSPWIFI (WIFI REDES).

y `PCMCIA` la enseña como «tarjeta Wi-Fi Hermes lista (para HSPWIFI),
Lucent WaveLAN/IEEE, E/S 0100h, IRQ ninguna (por sondeo)».

**Para otras tarjetas de 16 bits**: el camino es el mismo para todas las de
red (FUNCID 06h): `pc_red` lee las entradas del CIS (`red_cis`), mira el
MANFID y se la pasa a la rutina de su familia (`el_red`, `wl_red` o la
NE2000), que elige los puertos (`pc_puertos_libres`, sin pisar la otra
ranura), escribe el COR (también por encima de FFFFh), abre la ventana de
E/S y comprueba que contesta; y la publica con su `R_CHIP` para el
controlador que la mueve. Una familia nueva es un `pcic_xxx.inc` con esas
tres o cuatro rutinas, un `RC_` nuevo y sus textos.

Y un arreglo de paso: el `R_CHIP` de la Hermes no lo toma HSPRED, y en un
puente CardBus (el modelo del TI PCI1250), la ventana de E/S 1 de la ranura
que dejó la BIOS pierde el octeto alto de su final (0Fh: 03h → 00h) también
con la 3Com: en el 380XD de verdad ya vale 00h (su `PCMCIA.TXT`), así que no
cambia nada allí; está apuntado para mirarlo.

### El disquete para el Armada (y el 380XD)

`tools/mkred_pcmcia.sh` hace `build/red-disquete.img` (con
`TARJETA=3c589`, el LEEME de la 3Com 3C589D, `sistema/pcmcia/red/LEEME3C.TXT`;
lo demás, igual): HSPPCM.SYS,
PCMCIA.COM y HSPRED.COM nuevos, `INSTALA.BAT`, `PRUEBRED.BAT` y `LEEME.TXT`
(`sistema/pcmcia/red/`). `A:\INSTALA`, en un Hispa-DOS instalado en C::

- copia los tres a `C:\HISPADOS` (los de antes, la primera vez, como
  `.ANT`) y `PRUEBRED.BAT` a `C:\`;
- añade al final de `C:\CONFIG.SYS` (en su `[common]`)
  `DEVICE=C:\HISPADOS\HSPPCM.SYS`, si no estaba (copia: `C:\CONFIG.ANT`);
- pone delante en `C:\AUTOEXEC.BAT` `HSPRED /AUTO /DEPURA:C:\RED.LOG` y
  `PCMCIA /INFORME C:\PCMCIA.TXT /CALLA` (copia: `C:\AUTOEXEC.ANT`);
- dos veces seguidas no añade nada dos veces.

`PRUEBRED` deja en `C:\RED.TXT` `HSPRED /INFO`, `CONFRED` y dos `PING`.

## Arrancado de la tarjeta por la BIOS (ThinkPad 380XD)

Algunas BIOS de portátil saben arrancar de una tarjeta PC Card ATA: la del
**IBM ThinkPad 380XD** tiene «PCMCIA» en su orden de arranque. La BIOS
enciende la tarjeta, la configura (normalmente en los puertos del IDE, 1F0h
o 170h, o con una ventana de memoria) y la usa por su INT 13h: el sistema
corre desde ella sin PCMBOOT. Si HSPPCM la apagara o la volviera a
configurar, el sistema se quedaría sin disco. Así que, al cargarse (desde
el 11/12/2026):

- una ranura con la tarjeta **encendida, fuera de reinicio y con ventanas**
  de memoria (HSPPCM siempre apaga las suyas) o de E/S **fuera de los sitios
  donde las pone HSPPCM** (100h-1E0h y 300h-360h) es **de la BIOS**: no se
  toca nada (ni sus registros del PCIC, ni su COR, ni el disco). En el
  registro: «Ranura 1: tarjeta preparada por la BIOS (E/S 01F0h): se ha
  arrancado de ella; es el disco del sistema y no se toca.»;
- HSPPCM se queda, como con PCMBOOT, **solo para la tarjeta de red** de la
  otra ranura (`I_ORIGEN` = 3, sin unidad); sin tarjeta de red, no se queda;
- `PCMCIA` dice «arranque desde la tarjeta, por la BIOS» y `/QUITAR` no la
  quita;
- una tarjeta que dejó configurada el propio HSPPCM (un reinicio en
  caliente) está en uno de sus sitios y se prepara como siempre.

De paso, la búsqueda del segundo chip (`pc_espejo`) deja la ventana de E/S 1
de las dos ranuras como estaba (antes la dejaba a 0: la del puerto de
control, 3F6h, de una tarjeta de la BIOS).

**La prueba del 380XD** (`tools/mkprueba_380xd.sh`, «Hispa486-1»): la imagen
de la CF de «Los medios» pero de **256 MiB** (`CFMB`; FAT16, dentro de los
1024 cilindros y los 504 MB de las BIOS de entonces; en una CF de 1 GB el
resto queda sin usar), con HSPPCM en CONFIG.SYS (detrás de HSPXMS: el núcleo
lee solo 4 KB), HSPRED con `/DEPURA` y, antes del escritorio (`VENTANAS
/800`), la primera vez, `\PRUEBA\PRUEBA.BAT` (`sistema/pcmcia/380xd/`): la PC
Card (`PCMCIA` y su informe), `HSPRED /INFO`, `CONFRED`, `PING`, `DESCARGAR`
de 4,7 MB, el sonido (`HSPSND /INFO`, un pitido con `SONAR` y la pregunta),
el teclado español (Ñ, AltGr+º, AltGr+2 con `ELEGIR`, cada pregunta con 30
s de plazo) y `EQUIPO /INFORME`, todo en `\PRUEBA` y `\INFORMES` de la
misma tarjeta. Con el disquete de PCMBOOT de plan B, por si la BIOS no
arranca de la tarjeta.

**Lo que no se sabe**: si el arranque por la BIOS usa las extensiones de
INT 13h (LBA). Los sectores de arranque de Hispa-DOS leen por LBA si las hay;
si no, por CHS con la geometría del BPB (16 cabezas y 63 sectores, la que
pone PARTIR en QEMU): si la BIOS diera otra (una CF de 1 GB tiene más de 1024
cilindros y podría traducirla), «Disk?». Entonces, el disquete de PCMBOOT.

## PCMBOOT: arrancar desde la tarjeta

El **disquete de arranque PCMCIA** (`build/pcmcia-disquete.img`): su sector
de arranque carga `PCMBOOT.SYS` (en 0070:0000, como el núcleo) y este, sin
DOS:

1. busca el controlador, prepara la primera tarjeta de disco y lee su
   partición (todo lo de arriba, con lo mismo que HSPPCM: `lib/pcic.inc`);
2. lee el sector 0 de la tarjeta en 0:7C00h; si no lleva la firma 55AAh, no
   arranca de ella;
3. dice lo que ha visto y espera **2 s** (Esc: arrancar del disquete);
4. se queda **arriba de la memoria convencional** (baja 0:413h 8 KB: el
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
   **CardBus**: un TI PCI1250 por PCI (las dos funciones con el espacio de
   configuración que trae la BIOS del OmniBook, `PCI\00_04_0.BIN`; la BIOS
   PCI, E820h/E801h e INT 15h AH=87h simuladas), sus registros del zócalo
   y sus ExCA en la BAR0 y en el puerto del 44h, la corriente a la par por
   el zócalo y el 02h, las patillas VS, las IRQ solo por ISA si el puente
   las deja salir y la orden PCI para las ventanas. Prueba: detectarlo y
   prepararlo (la BAR0 a 0B000000h y 0B001000h, 3Eh, 93h), una CF a 3,3 V
   (leer la raíz, `AÑO.TXT` con la ñ, escribir y mtools lo lee), una solo de
   5 V, quitarla en caliente (sin corriente), una CardBus de 32 bits (no se
   enciende, lo dice; también PCMCIA), una BIOS que no deja nada (pone el
   44h, la orden, 92h; la BAR0 lejos de otra BAR en 0B000000h; CVSTEST),
   modo V86 (por INT 15h AH=87h), una BAR0 que no contesta, un puente sin
   44h, la NE2000 con la IRQ 10 por ISA y HSPRED de verdad, PCMBOOT
   arrancando de la CF del puente, y el informe de PCMCIA (el espacio de
   configuración y los registros).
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
   **La red** (con `HSPRED.COM` como sexto argumento): una tarjeta NE2000
   con el CIS de la EN2216 (VERS_1 «ACCTON» «EN2216-PCMCIA-ETHERNET»,
   FUNCID red, COR en 3F8h, entradas 20h-23h de 32 puertos con su máscara
   de IRQ), la MAC en 0FF0h de los atributos y un **DP8390** (registros,
   PROM, DMA remoto que da la vuelta al anillo, envío, recepción con su
   anillo, IREQ que el PCIC lleva a la IRQ de su registro 03h, solo por las
   que están «cableadas»). HSPPCM la configura (300h, IRQ 10, COR 60h, la
   línea, INT 2Fh, PCMCIA la enseña) y **HSPRED corre de verdad** en la
   misma máquina: la toma de HSPPCM, envía (par e impar), recibe 36 tramas
   dando la vuelta al anillo, `/INFO`, `/U`. Y: la IRQ 10 de una tarjeta PCI
   y la 11 sin cablear (se queda la 9; la MAC de la PROM); `/IRQ:0` (HSPRED
   por sondeo, enganchado al reloj); una NE1000 de 8 bits en un 82365SL
   con una CF en la otra ranura y 300h ocupado (va a 320h, DCR 48h, anillo
   26h-40h); arrancado desde la CF con PCMBOOT (uno de antes, con las
   ranuras de 368 octetos) y la de red en la otra ranura (sin unidad, la de
   PCMBOOT intacta, HSPRED por la ranura 2) y sin ella (no se queda); una
   que no contesta.
   **La 3Com 3C589D** (`tests/pcmcia/el3_sim.py`, sobre lo de
   `pcic_sim.py`): un modelo de la tarjeta con el CIS de una 3C589D (VERS_1
   «3Com Corporation» «3C589D»..., MANFID 0101h/0589h, las FUNCE de red, el
   COR en 10000h, la entrada 1 de 16 puertos con su máscara de IRQ), sus
   ventanas 0, 1, 2, 4 y 6, la orden y el estado (con «ocupada»), la
   EEPROM (162 µs por palabra), el FIFO de envío (el largo, la trama y el
   relleno a 4) y el de recepción (estado, leer, `RxDiscard`), los filtros,
   el medio (el pulso del enlace) y la interrupción de la forma **más
   estricta**: IntLatch solo cuando sube una causa con permiso, la línea
   solo con IntLatch y en la ventana 0 nada (y otra prueba con la lectura
   contraria: cualquier causa con permiso la levanta). El modelo se queja
   de órdenes con la tarjeta ocupada, FIFO fuera de la ventana 1, tramas sin
   rellenar a 60 o con octetos de más, leer de más, la dirección con
   accesos de 16 bits, el registro de recursos que no sea 3F00h... Prueba:
   HSPPCM la configura (el COR en 10000h, 300h-30Fh de 16 bits, la IRQ 10
   con la interrupción de mentira, la MAC de la EEPROM, el registro, INT 2Fh
   con `R_CHIP` = 1, PCMCIA y su informe con el CIS) y **HSPRED de verdad**:
   la toma, envía (15 tramas de 60 a 1504 octetos), recibe 40 de una en una
   y a ráfagas, las que llegan **mientras atiende la interrupción** (sin la
   de mentira al acabar, se quedaban esperando: la prueba lo ve), una con
   error (se tira), un «fallo del adaptador» (RxReset y en marcha otra vez),
   `/INFO` con el enlace (y sin el cable), `/U` y volver a cargarlo. Y: la
   IRQ 10 de una tarjeta PCI y la 11 sin cablear (la 9, en la ranura 2);
   `/IRQ:0` (por sondeo); con una CF en la otra ranura y un CIS con el COR
   en 800h y la E/S en 340h; 300h ocupado (310h); la EEPROM con 6060h; una
   que no contesta; **la NE2000 y la 3Com a la vez** (300h-31Fh e IRQ 10;
   320h e IRQ 11: ni los puertos ni la IRQ de la otra); los dos puentes que
   puede llevar el **ThinkPad 380XD** (TI PCI1131, con su 91h, y PCI1250)
   con HSPRED; y **de punta a punta** con una «red de casa» hecha en el
   simulador (ARP, DHCP, eco ICMP y un servidor HTTP con su TCP): `CONFRED`
   (DHCP: 10.0.2.15), `PING 10.0.2.2 /N:3`, `DESCARGAR` de 150.000 octetos
   (idéntico al original) y un 404, con las sumas de IP, ICMP y TCP
   comprobadas. Unos 25 segundos. Probado que la prueba caza el fallo:
   quitando la interrupción de mentira de HSPRED, 10 MAL.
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
5. **El disquete de la red** en la CF instalada (QEMU): `A:\INSTALA` dos
   veces (copias `.ANT`, CONFIG.SYS con una línea más al final, AUTOEXEC.BAT
   con tres delante y lo demás igual); y, cambiando en C: HSPPCM.SYS por
   HSPPCMR.SYS con una `ne2k_isa` en 300h/IRQ 10, el arranque: la línea de
   HSPPCM, HSPRED desde AUTOEXEC.BAT, el escritorio, `PRUEBRED` con DHCP,
   `C:\RED.TXT`, `C:\RED.LOG`, `C:\PCMCIA.TXT` y el teclado español.

De punta a punta por la red (DHCP, PING, DESCARGAR, DNS): `tests/run_red_tests.sh`
(docs/RED.md, «Pruebas»).

### Lo que no demuestran

Que la 3C589D de Carlos y el puente del ThinkPad 380XD se porten como los
modelos: ¿el COR está en 10000h?, ¿da la tarjeta 6D50h y 9058h?, ¿cómo
lleva la línea de la interrupción (IntLatch o cualquier causa: las dos se
prueban)?, ¿llegan las IRQ del puente por ISA (el modo de 92h que deje la
BIOS de IBM)?, ¿la ventana del CIS pasa al puente? Para eso, el informe de
la prueba (`PCMCIA.TXT`, con el CIS en hexadecimal, y `RED.LOG`), ver
docs/RED.md, «3Com 3C589 (PC Card)».

Que el TI PCI1250 del OmniBook se porte como el modelo (¿el 02h de los
ExCA a la par del zócalo?, ¿llega la IRQ en serie?, ¿la ventana del CIS en
la memoria superior pasa del 440BX al puente?): el informe de
`/root/FTP/HispaDOS/Pruebas/Pendientes/HP-OmniBook-4100/PCMCIA-1/`.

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

- Lo de «Puentes CardBus» (arriba) es el primer paso también allí: la orden,
  la BAR0, el 44h o mejor los ExCA **en la memoria** (BAR0 + 800h, con
  modo protegido no hace falta el puerto), las IRQ y la corriente por el
  zócalo. Lo de `lib/pcic.inc` vale casi tal cual si `pc_rd`/`pc_wr` pasan
  a ser un acceso por memoria (una función por puente) y las ventanas de
  memoria van encima de 16 MB con la página alta (ExCA 40h + ventana): dejan
  de pisar la memoria superior. En Castel: `pcmcia.cas` con un «acceso
  ExCA» por puerto o por memoria, y el CIS, la configuración y el ATA de
  aquí.
- Las tarjetas **CardBus de 32 bits** (la Wi-Fi, red, USB 2.0) son PCI de
  verdad detrás del puente, y para que aparezcan hay que configurar el
  puente como un puente PCI (lo que hace `yenta_socket` en Linux): los
  números de bus (18h: primario, **secundario** y subordinado; el OmniBook
  los trae a 0/0/0), las dos **ventanas de memoria** (1Ch-28h) y las dos
  **de E/S** (2Ch-38h) del puente con sitio libre, la IRQ de PCI de la
  función (por el PIIX4, 60h-63h, y la tabla $PIR de la BIOS; en TI, 92h y
  MFUNC/GPIO3 para que INTA salga), dar corriente por el zócalo (3,3 V),
  soltar el reinicio (3Eh, bit 6) y **recorrer el bus secundario** como
  uno más: la tarjeta aparece como una función PCI (con su CIS en el
  espacio de configuración, CISPTR 28h) a la que se le asignan sus BAR
  dentro de las ventanas del puente. Luego, el controlador de la tarjeta
  (Wi-Fi) es el mismo que si fuera PCI. Con el puente «en caliente»:
  la interrupción de cambio del zócalo (04h, CDMASK) en vez del sondeo.
- En Hispa-Pentium el disco de la tarjeta iría a la capa de discos (como
  las memorias USB, con «quitar con seguridad» y la interrupción de cambio
  del puente en vez del sondeo). PCMBOOT no haría falta si el cargador de
  Hispa-Pentium sabe leer la tarjeta; mientras no, el disquete de PCMBOOT
  sirve también para arrancar un Hispa-Pentium instalado en la CF (es un
  disco 80h por INT 13h).
- El Armada 1130T, con 32 MB y un Pentium sin MMX, va justo para
  Hispa-Pentium: la gama que le toca es Hispa-486.
