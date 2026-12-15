# HSPEMM.SYS: EMS, VCPI y memoria superior

`HSPEMM.SYS` es el «EMM386» de Hispa-DOS: un monitor de modo virtual 8086
escrito desde cero en NASM a partir de las especificaciones públicas (LIM EMS
4.0, VCPI 1.0, XMS 3.0 y el manual del programador del Intel 386). Da:

- **EMS 4.0** (INT 67h): los juegos y programas que piden memoria expandida
  (Aladdin: «EMS allocation error» sin ella).
- **VCPI 1.0** (INT 67h AX=DExxh): los extensores de DOS (DOS/4GW de Doom,
  Duke Nukem 3D, Mortal Kombat…) y `HSPDPMI`, que con HSPEMM cargado pasa a
  ser cliente VCPI (Hispa Ventanas sigue funcionando).
- **Memoria superior (UMB)**: `DOS=UMB`, `DEVICEHIGH=` y `LH`/`LOADHIGH`.

## Uso

En `CONFIG.SYS`, justo después de `HSPXMS.SYS`:

    DEVICE=C:\HISPADOS\HSPXMS.SYS
    DEVICE=C:\HISPADOS\HSPEMM.SYS
    DOS=HIGH,UMB
    DEVICEHIGH=C:\HISPADOS\HSPCD.SYS

| Opción | Efecto |
|---|---|
| *número* | KB para EMS y VCPI (por omisión, la mitad de la memoria extendida libre, 32 MB como mucho) |
| `NOEMS` | sin marco de página: no hay EMS (el dispositivo se llama `EMMQXXX0`), pero sí VCPI y 64 KB más de memoria superior |
| `NOUMB` | no ofrece memoria superior |
| `FRAME=xxxx` | segmento del marco de página (por omisión, el sitio de 64 KB libres que deja el mayor bloque de memoria superior seguido; normalmente D000) |
| `I=xxxx-yyyy` | incluir esa zona en la búsqueda de memoria superior libre (por omisión C000-DFFF; B000-B7FF si el vídeo es de color; y las páginas de E000-EFFF que el mapa de memoria de la BIOS, INT 15h E820h, no reserva) |
| `X=xxxx-yyyy` | excluirla (una tarjeta con memoria propia; `X=B000-B7FF` si se usa una pantalla monocromo o un programa que la busca) |

Zonas que se miran por omisión (en cada página de 4 KB se comprueba además
que no haya una ROM y que esté vacía: toda a FFh o a 00h):

- **C000-DFFF**, como siempre.
- **B000-B7FF**, la memoria del vídeo monocromo (MDA, Hercules): una VGA en
  color no la usa. Solo si la BIOS dice vídeo en color (INT 11h) y no está en
  un modo monocromo (7 o 0Fh). Como `I=B000-B7FF` en EMM386: si un programa
  pone el modo 7 o busca una tarjeta monocromo escribiendo ahí, se para el
  equipo; para esos, `X=B000-B7FF`.
- **E000-EFFF**, solo las páginas que la BIOS no reserva en su mapa de memoria
  (INT 15h E820h); sin mapa, ninguna. En los portátiles y PC con BIOS de
  128 KB (E0000-FFFFF reservada) no se toca; en QEMU (SeaBIOS) salen unos 28 KB.

El marco de página EMS se pone donde deje el mayor bloque de memoria superior
seguido (si empatan, el segundo mayor; si no, el más bajo: normalmente D000).

Al arrancar dice lo que ha encontrado:

    HSPEMM 0.1: EMS 4.0 y VCPI, 15664 KB; marco de página en D000; memoria superior: 68 KB ( B000-B7FF CE00-CFFF E000-E6FF)

`MEM` y `MEM /C` enseñan la memoria superior; `LH programa` carga un programa
en ella (si no cabe, abajo, como siempre) y `DEVICEHIGH=` un controlador (si
no cabe o al instalarse arriba falla, se carga abajo).

Un controlador cargado con `DEVICEHIGH` que decide no quedarse residente (no
encuentra su aparato) no se vuelve a cargar abajo: repetiría sus mensajes.
Solo se repite si dice que lo que le falta es memoria: devuelve el estado de
INIT con el bit 9 («ocupado») puesto, como hacen `HSPUSB` (su zona de trabajo
no cabe en el bloque) y `HSPRAM`. El núcleo le da el final de la memoria
disponible en el campo de la dirección de corte, como MS-DOS 5+. `HSPSND`,
que es un programa, hace lo equivalente con `LH`: si sus bloques de DMA no
caben en el bloque de memoria superior, se carga él mismo abajo.

## Lo que no funciona en modo V86

Con HSPEMM el procesador está en modo protegido y DOS corre en modo V86. Lo
que necesita el modo real «de verdad» no puede funcionar, y lo dice:

- `HSPCD` con lectores **SATA (AHCI)**; los IDE funcionan.
- (`HSPSND` con **Intel HD Audio** ya funciona en modo V86: HSPEMM le
  mapea los registros de la tarjeta en una página de su memoria. Y con
  `HSPSND /SB` emula una Sound Blaster para los juegos: ver
  [HSPSB.md](HSPSB.md).)
- Programas que pasan a modo protegido por su cuenta (sin VCPI ni DPMI): el
  monitor los termina con «HSPEMM: el programa quiere pasar a modo
  protegido por su cuenta…».
- `HSPDPMI` con HSPEMM necesita que HSPEMM esté cargado justo tras HSPXMS.
  En un Pentium identifica la memoria con páginas de 4 MB; en un 386 o 486
  (sin PSE), con tablas de páginas de 4 KB que pone en un bloque de XMS: 4 KB
  por cada 4 MB de RAM pasados los 4 primeros, más 32 KB de reserva para la
  memoria física que piden los programas con DPMI 0800h (el marco lineal de
  VESA de Hispa Ventanas), y hasta 3 KB para alinearlas (con 8 MB, 39 KB; con
  32 MB, 63 KB; con 64 MB, 95 KB). En memoria convencional, lo mismo que en
  el Pentium (el directorio y la primera tabla).
- **Windows en modo 386 mejorado** arranca con HSPEMM cargado (probado con
  Windows para Trabajo en Grupo 3.11): al arrancar pregunta (INT 2Fh
  AX=1605h) y HSPEMM le entrega la rutina que apaga el modo V86 y lo vuelve
  a encender al salir (lo mismo que hace EMM386); mientras Windows está en
  marcha el dispositivo pasa a llamarse `EMMQXXX0` (si Windows ve un
  `EMMXXXX0` exige la «importación global de EMM», que no está hecha) y el
  EMS de las sesiones de MS-DOS lo da el propio Windows. Al salir, EMS y VCPI
  siguen como estaban. Solo puede apagarse si no hay memoria superior
  entregada (`DOS=UMB`, `DEVICEHIGH`, `LH`) ni páginas EMS/VCPI en uso; si
  las hay, HSPEMM lo avisa y Windows no arranca: quite `DOS=UMB` para usar
  Windows con HSPEMM.

Por lo anterior, en los `CONFIG.SYS` de la distribución HSPEMM solo se carga
en la opción «Juegos» del menú de arranque; «Normal» sigue en modo real.

## VDS: los drivers con DMA en la memoria superior

Con HSPEMM, la memoria superior y el marco EMS son páginas de otra RAM: la
dirección que ve un programa cargado con `LH` o `DEVICEHIGH` (por ejemplo
CE01:0000) **no es la física**. Para el DMA del ISA (el 8237: disquete, Sound
Blaster) HSPEMM ya le da al controlador la dirección de verdad, pero una
tarjeta que hace el DMA ella misma (*bus master*: las de red PCI, como la AMD
PCnet, las controladoras SCSI) escribiría en otro sitio. Esos drivers piden
la dirección física a **VDS** (*Virtual DMA Services*, INT 4Bh AX=81xxh), como
con el EMM386 de MS-DOS.

HSPEMM tiene VDS (especificación de Microsoft 1.0, tal como la recoge la
Interrupt List de Ralf Brown, INT 4Bh), con el bit 5 de 0040:007Bh puesto:

| Función | Qué hace |
|---|---|
| 8102h (DX=0) | la versión: AX=0100h (1.0), BX=4853h («HS»), CX=1, DX=0 (sin búfer ni remapeo), SI:DI=0 (no hay búfer) |
| 8103h | bloquear una región (ES:DI → DDS: +0 tamaño, +4 desplazamiento, +8 segmento): si es contigua en la memoria física, su dirección (+0Ch) y el búfer 0; si no, error 01h con lo más largo que sí lo es; con DX bit 4 o bit 5, error 02h si cruza un límite físico de 64 KB o 128 KB (y en el tamaño, lo que cabe hasta él) |
| 8104h | soltarla (sin búferes: solo el identificador 0) |
| 810Bh / 810Ch | no traducir / volver a traducir el canal BX (0-7) del 8237 (hasta 255 veces; 810Ch da ZF=1 al volver a 0) |
| 8105h-810Ah | error 0Fh («no admitida»): ni *scatter/gather* ni búferes de DMA, todavía |

Errores: CF=1 y AL=código (01h no contigua, 02h cruza un límite, 03h página
que no está, 07h región no válida —más allá de los 4 primeros MB—, 0Ah
búfer no válido, 0Ch canal no válido, 0Dh/0Eh cuenta de 810Bh/810Ch, 0Fh no
admitida, 10h bits reservados en DX). Si HSPEMM no está activo (Windows en
marcha), INT 4Bh sigue a quien la tuviera antes.

Probado con el *packet driver* PCNTPK de Crynwr (GPL, de FreeDOS) en la
memoria superior (`LH PCNTPK INT=0x60`) y la AMD PCnet de QEMU: sin VDS no le
llegaba nada; con VDS, DHCP, PING y DESCARGAR como sin HSPEMM
(`tests/run_pktdrv_terceros_tests.sh`, con `CRYNWR=`); y con `VDSTEST.COM`
(`tests/run_vds_tests.sh`).

## HSPUSB en modo V86

`HSPUSB` sí funciona con HSPEMM (memorias, teclado, ratón y mandos USB, con
o sin `/F` y `/U`, y cargado con `DEVICEHIGH`). En modo real llega a los
registros del xHCI (que están por encima de 1 MB) con el modo «irreal»; en
modo V86 no puede, y hace esto otro, sin nada especial en HSPEMM:

- **Registros (MMIO)**: cada lectura o escritura es una llamada a
  **INT 15h AH=87h** con dos palabras, que el monitor atiende (`phys_copy`):
  mapea la página física en su ventana y hace un único acceso de 32 bits
  (`MOVSD`), que es lo que piden los registros. Se llama con las
  interrupciones cerradas y el monitor no se interrumpe, así que vale igual
  desde el manejador del reloj (INT 08h), que es donde HSPUSB recoge los
  informes del teclado, el ratón y los mandos.
- **Direcciones físicas de DMA**: los anillos, los contextos y los búferes
  están en la memoria del propio driver. Abajo la dirección lineal es la
  física, pero en un UMB no: HSPUSB pregunta la de cada página por **VCPI
  (INT 67h AX=DE06h)** cada vez que entrega una dirección al controlador.
  Nada de lo que entrega cruza una página de 4 KB (la zona está alineada y
  los datos van en trozos de 4 KB), así que no hace falta que las páginas
  del UMB sean contiguas.
- **UHCI, OHCI y EHCI** ([USB.md](USB.md)): igual. OHCI y EHCI tienen sus
  registros en memoria y pasan por las mismas dos rutinas (`mrd`/`mwr`); la
  UHCI usa puertos de E/S, que el monitor deja pasar. Sus colas,
  descriptores y listas de tramas salen de la misma traducción (`phys`,
  `lphys`).
- **Páginas de trabajo del xHCI** (los controladores de verdad las piden):
  salen de XMS, bloqueadas; la memoria de XMS es física = lineal también
  bajo el monitor. Se ponen a cero y se apuntan con INT 15h AH=87h.
- El modo se mira en cada entrada al driver: modo real → irreal; V86 con
  VCPI → lo anterior; V86 sin VCPI (una sesión de MS-DOS de Windows 386
  mejorado) → no hace nada, como antes.

No depende de HSPEMM: INT 15h AH=87h y VCPI son interfaces estándar, así que
debería ir igual con otros gestores (EMM386, QEMM), aunque solo se ha probado
con HSPEMM y en QEMU. Cada acceso a un registro cuesta dos entradas al
monitor: de sobra para el teclado, el ratón y los mandos; leer una memoria
USB va algo más lento que en modo real.

## Diseño

Un solo fichero, `drivers/hspemm.asm`, con tres partes:

1. **Parte residente** (modo V86, unos 1,6 KB de memoria convencional): la
   cabecera de dispositivo `EMMXXXX0` (los programas detectan el EMS
   abriéndolo y mirando el segmento del vector 67h), el vector de INT 67h, el
   de INT 15h (AH=87h), el de INT 2Fh (Windows), el gestor de UMB y las dos
   rutinas de cambio de modo. Llama al monitor con una instrucción no válida
   en modo V86 (`ARPL`), que el monitor reconoce por el segmento.
2. **Inicialización** (se descarta): mira la memoria superior (ROM de
   ampliación con firma 55 AA y páginas de contenido uniforme), elige el
   marco y los UMB, pide a HSPXMS un bloque bloqueado, monta en él el
   directorio y las tablas de páginas, copia el monitor (con la función de
   mover de XMS) y pasa a modo V86.
3. **Monitor** (32 bits, anillo 0), en la dirección lineal 110000h:
   - IOPL = 3: `CLI`, `STI`, `PUSHF`, `POPF`, `INT` e `IRET` no se atrapan;
     `INT n` entra por la IDT (256 puertas abiertas al anillo 3) y se
     **refleja** a la tabla de vectores del modo real, igual que las IRQ (el
     PIC sigue en 08h/70h). Excepción o interrupción se distinguen por la
     profundidad de la pila de anillo 0 (código de error o no).
   - #GP: se emulan `HLT` (con el procesador parado de verdad hasta la
     siguiente interrupción), `MOV` con CR0/CR2/CR3 y DR0-DR7, `CLTS`, `LMSW`
     y la E/S de los puertos vigilados. `LGDT`/`LIDT` terminan el programa
     (o reinician el equipo si es la BIOS quien lo hace).
   - **A20 virtual**: puertos 92h y 60h/64h (órdenes D0h, D1h, DDh, DFh). La
     línea de verdad está siempre abierta; cerrarla es mapear el mega 17
     sobre el primero, así que la HMA sigue funcionando (y `DOS=HIGH`).
   - **INT 15h AH=87h** (los movimientos de HSPXMS): copia con dos ventanas
     de 17 páginas; las direcciones del primer mega son las que ve el
     programa (con sus UMB y su marco).
   - **DMA (8237)**: los registros de dirección y de página se vigilan; si
     la dirección cae en un UMB o en el marco EMS se programa la dirección
     física (y se devuelve la «virtual» al leerla). El búfer entero (con la
     cuenta) tiene que estar seguido en física, sin cruzar 64 KB (128 KB en
     los canales 4-7) en física y bajo 16 MB; si no, y si la transferencia
     escribe en memoria, el canal se queda con la máscara puesta aunque el
     programa la quite (la BIOS da error de plazo en vez de pisar memoria de
     otro; las de lectura, como el sonido, siguen). Además el núcleo pasa por
     un búfer bajo las lecturas y escrituras de disco de la BIOS con destino
     por encima de A000 (DMA de la disquetera, controladoras USB/AHCI).
   - **8254**: los modos 6 y 7 se escriben como 2 y 3 (son lo mismo, pero
     QEMU deja el temporizador parado con ellos; Aladdin usa el 7).
   - **Apoyo a `HSPSND /SB`** (lo marcado con `[SB]`; INT 67h AH=DDh):
     puertos vigilados que se convierten en llamadas a una rutina del modo
     V86, páginas del primer mega que apuntan a memoria física (registros
     del HD Audio) y canales de DMA «cedidos» (el monitor anota modo,
     máscara, dirección y cuenta, y contesta las lecturas). La emulación
     está en HSPSND: ver [HSPSB.md](HSPSB.md).
   - **EMS**: 40h-48h, 4Bh-54h, 57h-5Dh. `pagemap` es una permutación de las
     páginas: tramos de cada handle, libres y, al final, las de VCPI.
   - **VCPI**: DE00h-DE0Ch y la entrada de modo protegido (DE03h-DE05h,
     DE0Ch). Las páginas de 4 KB salen de las de EMS libres (cuatro por
     página).

Mapa lineal: primer mega identidad salvo UMB y marco; 100000-10FFFF la HMA (o
el espejo); 110000-123FFF el monitor (también en la primera tabla de páginas
de los clientes VCPI); 400000… las ventanas.

En el núcleo: `DOS=UMB` (pide todos los UMB a XMS 10h y los cuelga de la
cadena de MCB con «puentes» de dueño 8 y nombre `SC`, como MS-DOS),
INT 21h AX=5800h-5803h (estrategia: primer, mejor y último ajuste, solo
arriba o arriba primero; y enlace), `DEVICEHIGH` y el búfer bajo del disco.
En el intérprete: `LH`/`LOADHIGH` y `MEM`.

### Con DOS=HIGH

`DOS=HIGH,UMB` funciona con HSPEMM: el núcleo en la HMA y la memoria superior
en la cadena de MCB. `DOS=` se lee antes que el resto de CONFIG.SYS, así que
da igual en qué línea esté.

- La HMA es memoria de verdad (identidad) bajo el monitor. «Cerrar A20» en
  modo V86 es mapear el primer mega sobre ella: el código del núcleo deja de
  verse, igual que en modo real, y los trozos de entrada del núcleo (que
  están abajo) lo notan por la firma de FFFF:0010 y la vuelven a abrir por
  XMS 05h; HSPXMS lo hace por INT 15h o los puertos 92h/60h/64h, que el
  monitor atiende. `HMATEST /A` y `/C` pasan con HSPEMM cargado.
- Todo lo que añade HSPEMM al núcleo en datos está en `.bss` (memoria baja):
  la tabla de zonas de UMB, la estrategia, el enlace y el búfer de paso de
  los sectores (la BIOS necesita direcciones físicas por debajo de A000).
  El código va en `.text` (se va a la HMA con el resto).
- La memoria superior se cuelga de la cadena cuando el código del núcleo ya
  está en su sitio definitivo (en la HMA, o abajo si no la hay): mientras
  espera en lo alto de la memoria convencional, el final de la cadena de MCB
  todavía va a cambiar.
- Windows 386 mejorado: apagar el modo V86 no afecta a la HMA.

## Pruebas

- `tests/run_modojuegos_tests.sh`: el menú de arranque y la opción «Juegos»
  del disquete y de la memoria USB; HSPUSB en modo V86 con una memoria, un
  teclado, un ratón y un mando USB (también cargado en un UMB y con páginas
  de trabajo), a la vez que EMS y la Sound Blaster.
- `tests/run_emm_tests.sh`: EMSTEST, VCPITEST, UMBTEST y EMMMISC
  (`tests/progs/`), opciones, HSPDPMI sobre VCPI, avisos.
- `tests/run_emmhigh_tests.sh`: `DOS=HIGH,UMB` + HSPEMM + `DEVICEHIGH` + `LH`,
  A20 cerrada con el núcleo en la HMA, y la estrategia de reserva
  (`EMMMISC S`), con y sin memoria superior.
- `tests/run_sbemu_tests.sh`: la Sound Blaster emulada (`HSPSND /SB`) con
  HD Audio y con AC'97, y HD Audio en modo V86 sin `/SB`.
- `EMM=1 tests/run_dpmi_tests.sh`, `EMM=1 tests/run_sound_tests.sh` (Sound
  Blaster con `LH HSPSND`: el búfer de DMA en un UMB),
  `EMM=1 tests/run_ventanas_tests.sh` (y `_ventanas3_`, `_ventanas4_`).
- Juegos (con copias propias, fuera del repositorio):
  `tests/tools/emm_game.sh` y `tests/tools/mkhdd.py`. Probados en QEMU:
  Aladdin (EMS), Doom, Duke Nukem 3D y Mortal Kombat (DOS/4GW por VCPI).

## Pendiente

- Importación global de EMM para Windows 386 mejorado con UMB en uso.
- 55h/56h de EMS (mapear y saltar/llamar) y juegos de registros alternativos.
- `INSTALLHIGH`; `DEVICEHIGH /L:` y `LH /L:` (se cargan sin más).
- Liberar las páginas VCPI de un cliente que termina sin devolverlas.
- Búfer de rebote para el DMA hacia páginas EMS por encima de 16 MB o que
  crucen páginas no seguidas (ahora el canal se tapa y la BIOS da error).
