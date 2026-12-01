# La API multimedia de Hispa-Pentium: el contrato

Lo que necesita un juego, un reproductor o una emulación, y quién lo pone.
La idea: **el sistema da poco y exacto** (las señales que solo él puede saber);
**la biblioteca hace el resto** (el estado, la mezcla, el blit, la paleta). Las
mismas DLL de DirectX (`w32/dx/`) van encima en Hispa-486 y en Hispa-Pentium; en
Pentium, el sistema es el núcleo (`castel/nucleo32/multimedia.cas`, la llamada
250) y WIN32.BIN (`castel/nucleo32/win32/dx.c`).

Desde la 0.8.15 de Hispa-Pentium. Con un núcleo o un SONIDO.BIN de antes, todo lo
nuevo dice «no hay» y se hace lo de siempre.

## Lo que da el sistema

| Qué | Cómo | Dónde |
|---|---|---|
| **Reloj** en µs | 64 bits desde el arranque; nunca va hacia atrás | 250/0 |
| **Dormir** fino | por µs, también por debajo del tic de 10 ms | 250/1 |
| **Señal de refresco** | esperar al retrazo siguiente (de verdad o a ritmo fijo, y dice cuál) y componer justo después | 250/2 y 250/3 |
| **Sucesos con hora** | una cola de teclado, ratón y mando, cada uno con su hora en µs | 250/4; la 35 con el bit 1 |
| **Muestras sonadas** | lo que ha salido de verdad por el DAC de cada canal | 192, `C_SONADOS` (8) |
| **Mandos** | el estado de los mandos USB HID (hasta 4) | 250/5 |
| **Cómo va la pantalla** | lo que tardó el último «componer ya» (ciclos del TSC), si la pantalla es de escritura combinada (WC) y cómo | 250/9 |
| **Al registro** | una línea de un programa en el registro del arranque (ARRANQUE.TXT), hasta 240 octetos; 8 KB entre todos | 250/10 |
| **Superficie** | memoria, ancho, alto, octetos por línea (stride) y formato | `HispaDXPantalla 0` (HXPANT) |
| **Hilos** | crear, esperar y despertar | 183 a 185 (solo programas de Windows) |

### Reloj

El tic del núcleo es de 10 ms. En cada tic, la interrupción apunta el TSC
(`mmreloj.cas`) y lleva la media de los ciclos por tic: el TSC queda calibrado
solo, también si el procesador cambia de frecuencia.

- **La hora**: `tics × 10 000 + lo corrido desde el último tic`, como mucho
  9 999 µs. Así no se adelanta a los tics y nunca va hacia atrás.
- **Sin TSC**: los tics solos.

`QueryPerformanceCounter` (a 1 MHz) y `timeGetTime` la usan.

### Dormir

- **Lo largo**: de tic en tic, hasta unos 2 ms antes.
- **Lo corto**: cediendo el procesador y mirando el reloj (no hay otro
  temporizador).

En Win32, `Sleep` duerme así solo si el programa ha pedido `timeBeginPeriod`
de menos de 10 ms, como en Windows. Si no, de tic en tic.

### Señal de refresco

| Arranque | Qué espera | Lo que dice |
|---|---|---|
| BIOS (VBE de Bochs/QEMU, GRUB, VESA) | el retrazo vertical de verdad: bit 3 del puerto 3DAh | 1 («de verdad») |
| UEFI (GOP), o si el puerto no da un retrazo | un ritmo fijo de 60 Hz con el reloj | 2 («sin vsync real») |

- **Cuándo vale el puerto**: se comprueba la primera vez (unos 90 ms). Tiene
  que subir a un ritmo de pantalla (de 20 a 125 Hz) y estar poco rato en el
  retrazo.
- **Si deja de llegar**: tres esperas sin retrazo y pasa a ritmo fijo.
- **Componer**: con `ECX = 1`, después de esperar, el núcleo compone ya lo
  pintado. Mientras el programa siga haciéndolo, el escritorio no compone por
  su cuenta (no hay corte de imagen).
- **250/3** da seis números: las banderas (1 de verdad, 2 ahora en el
  retrazo, 4 hay pantalla gráfica), el periodo en µs, los Hz × 100, la hora
  del último refresco (baja y alta) y la fila por la que va.

Lo usan:

- **DirectDraw**: `Flip` (salvo `DDFLIP_NOVSYNC`), `WaitForVerticalBlank`,
  `GetVerticalBlankStatus`, `GetScanLine` y `GetMonitorFrequency`;
- **las operaciones 3, 5, 8 y 9 de `HispaDXPantalla`**.

En QEMU, el retrazo de verdad sale con `-vga std,retrace=precise`. Sin
`retrace=precise`, el bit cambia en cada lectura y el núcleo lo descarta.

### Sucesos con hora

Cada tecla que se pulsa o se suelta, cada movimiento, botón o rueda del ratón,
y los mandos, se apuntan **cuando llegan**: en la interrupción, o al leer el
informe USB.

- **Dónde**: en una cola de 256 (`mmreloj.cas`), de 24 octetos cada uno:

  ```
  hora_lo, hora_hi   la hora en µs
  clase              bits 0-15 la clase, bits 16-31 el código
  valor, valor2
  seq                su número (seguidos)
  ```

- **Clases**:

  | Clase | Número | Código | Valores |
  |---|---|---|---|
  | `TECLA` | 1 | la tecla, como en la llamada 181 (+128 si va con 0xE0) | valor: 1 pulsada, 0 suelta |
  | `RATÓN` | 2 | los botones como quedan | valor, valor2: dx y dy |
  | `RUEDA` | 3 | — | valor: los pasos |
  | `MANDO_EJE` | 4 | el mando en los bits 8-15, el eje en los bajos | valor: de −32768 a 32767 |
  | `MANDO_BOTÓN` | 5 | el mando en los bits 8-15, el botón en los bajos | valor: 1 pulsado, 0 suelto |
  | `MANDO_CRUCETA` | 6 | el mando en los bits 8-15 | valor: centésimas de grado, o 0xFFFFFFFF en el centro |

- **Leerla (250/4)**: con un cursor (`desde`; con 0xFFFFFFFF, desde ahora).
  Solo los lee quien tiene la ventana activa, y solo los llegados desde que lo
  es.
- **Los sucesos de las ventanas** (la 35) llevan la hora de la tecla, el clic
  o el movimiento que los produce; con el bit 1 de `EDX`, va detrás (8
  octetos más).

En Win32:

- **los mensajes**: `GetMessageTime` da esa hora. `WM_KEYDOWN` y `WM_KEYUP`
  la toman de la cola.
- **DirectInput**: el teclado y el ratón relativo leen la cola. Los
  `DIDEVICEOBJECTDATA` llevan la hora de verdad y el orden de verdad, y no se
  pierden las teclas que se pulsan y se sueltan entre dos lecturas.

### Mandos

Los mandos USB HID genéricos (joystick, mando o multieje) se reconocen por su
descriptor de informe (`hiddesc.cas`, `usbhid.cas`): ejes de X a dial con sus
límites, la cruceta y hasta 32 botones. Los mandos tipo Xbox 360 no son HID:
aún no.

- **250/5** (`ECX` el mando, de 0 a 3; `EDX` adónde) da 16 números: si está,
  cuántos ejes y botones, si hay cruceta, el fabricante y el producto, los
  botones pulsados, la cruceta (0 a 7 desde arriba, a derechas; 8 en el
  centro) y los 8 ejes (de −32768 a 32767).
- **Cada cambio** va a la cola de sucesos con hora: los ejes de 1/256 en
  1/256 (lo que tiembla una palanca quieta, no), los botones y la cruceta.
- **En Win32**: `HispaDXEntrada 2` lo da como el mando de HSPJOY a WINMM
  (`joyGetPos`, `joyGetPosEx`) y a DirectInput.

### Muestras sonadas

SONIDO.BIN sabe por dónde va la DMA: LPIB en HD Audio, CIV y PICB en AC'97, el
8237 con la Sound Blaster.

- **Qué manda**: en cada vuelta (cada tic) le dice al núcleo, de cada canal,
  lo sacado de la cola que aún no ha sonado y, de eso, lo ya mezclado. Va
  detrás de su `Estado_sonido`, versión 2.
- **Qué da `C_SONADOS`**: los octetos del canal que han salido ya.

  ```
  lee − pendiente  +  lo que ha corrido a su ritmo desde entonces (sin pasar de lo mezclado)
  ```

  En tramas enteras, y nunca hacia atrás.

En Win32:

- **`HispaDXSonido 5`**: da las tramas sonadas y las dadas.
- **`HispaMezSonada(voz)`** (WINMM): la trama de la voz que suena ahora.
  Retrocede lo que va por delante la mezcla (dadas − sonadas, con el paso de
  la voz).
- **`IDirectSoundBuffer::GetCurrentPosition`**: el cursor de lectura es eso.
  El de escritura es lo ya mezclado.
- **`waveOutGetPosition`**: también es lo que suena.

### Superficie

`HispaDXPantalla 0` da un `HXPANT`:

```
ancho, alto, paso (octetos por línea), bits, octetos por punto, lfb (la memoria), máscaras
```

- **En Pentium**: es el lienzo de 32 bits de la ventana del juego
  (`V_COMPLETA`). Al presentar, el gestor de ventanas la compone.
- **En Hispa-486**: la pantalla de Hispa Ventanas.

### Hilos

- **Win32**: `CreateThread`, `WaitForSingleObject`, `SetEvent`… sobre las
  llamadas 183 (hilos), 184 (esperar en una dirección) y 185 (despertar).
- **Castel nativo**: aún no.

## Lo que va en la biblioteca, no en el sistema

| | Dónde |
|---|---|
| El estado de DirectX (superficies, búferes, dispositivos) | las DLL `w32/dx/` |
| Copiar un rectángulo con color transparente (clave de color) | DDRAW.DLL |
| La paleta de 8 bits (en Pentium, por software, a 32 bits) | DDRAW.DLL |
| Escalar el modo del juego a la pantalla | DDRAW.DLL (`SetDisplayMode`) |
| La mezcla de las voces (`HxVoz`), volumen, panorama, frecuencia | WINMM.DLL (`HispaMez*`) |
| La mezcla de varios programas y la tarjeta | SONIDO.BIN (un servicio, no el núcleo) |
| Lo 3D (OpenGL 1.1 por software) | OPENGL32.DLL (HispaGL), sobre la superficie |

## Las operaciones nuevas de `HispaDX*` (0.8.15)

En Hispa-486, y con un sistema de antes, dan 0 y se hace lo de antes.

| Llamada | Qué hace | Lo que da |
|---|---|---|
| `HispaDXPantalla(8)` | presenta en el refresco siguiente | 1 de verdad, 2 a ritmo fijo, 0 no |
| `HispaDXPantalla(9, &HXREFRESCO)` | cómo es el refresco | 1, o 0 |
| `HispaDXEntrada(6, &HXPIDE)` | los sucesos con hora (con 0: ¿los hay?) | cuántos |
| `HispaDXEntrada(7, ms)` | la resolución que pide el programa (`timeBeginPeriod`; 0, `timeEndPeriod`) | 1, o 0 |
| `HispaDXSonido(5, &HXSONADO)` | lo ya sonado de verdad | 1, o 0 |

Las estructuras están en `w32/dx/dx.h`. Para los programas nativos:
`llamadas.cas` (`reloj_us`, `dormir_us`, `esperar_refresco`, `info_refresco`,
`sucesos_con_hora`, `suceso_con_hora`) y `hispac/hispa.h` (`h_reloj_us`,
`h_dormir_us`, `h_refresco`, `h_info_refresco`, `h_sucesos_mm`).

## Las pruebas

`SOLO=multimedia castel/pruebas.sh` corre MMPRUEBA.EXE (`tests/progs/mmprueba.c`)
dos veces:

- **HD Audio** con `-vga std,retrace=precise`: retrazo de verdad;
- **AC'97** con la VGA de siempre: ritmo fijo.

Mira:

- que el reloj no va hacia atrás y cuadra con `GetTickCount`;
- que `Sleep(1)` duerme 1 ms con `timeBeginPeriod(1)`, y 10 sin él;
- que el cursor de DirectSound avanza a 44 100 octetos por segundo;
- que `Flip` y `WaitForVerticalBlank` esperan un refresco;
- que la hora de las teclas pulsadas sin mirar crece, no pasa de ahora y
  separa las pulsaciones como se hicieron; y la del ratón por DirectInput.

Y una tercera vez, con un DualShock 4 de mentira (`tests/tools/usbmando.py`
por el `usb-redir` de QEMU): que el núcleo lo reconoce, que `joyGetPosEx` ve
sus ejes, botones y cruceta, y que sus cambios llegan a la cola con hora.

## «Copiar el CD» (el Reproductor de Hispa-Pentium, COPIAR-CD)

Carlos: «Tenemos un súper reproductor de música que lee y reproduce pistas en
CD, pero ¿puede pasarlas a MP3?». Sí: el Reproductor copia las pistas de un CD
de música a **MP3**, **FLAC**, **OGG Vorbis** o **WAV**, con sus nombres y
etiquetas, en `Música\Artista\Disco\NN - Título.ext` (y una lista
`Disco.m3u` para tocarlo entero).

### Dónde está

| Pieza | Archivo | Qué hace |
|---|---|---|
| La copia | `castel/nucleo32/reproductor/copiar.c` (`copiar.h`) | la tabla, las pistas marcadas, la lectura fiable, los nombres de archivo, el avance; trabaja a trozos (`copia_paso(c, ms)`) para que la ventana siga viva |
| Los nombres | `cddb.c` | el CD-Text, gnudb.org (CDDBP) y el identificador de FreeDB |
| Los codificadores | `cod.h`, `cod.c` (WAV, ID3v2.3, comentarios de Vorbis, MD5), `cflac.c` (FLAC propio), `cmp3.c` (LAME), `cshine.c` (shine), `cvorbis.c` (libvorbis) | todos reciben lo mismo: estéreo de 16 bits a 44.100 Hz |
| La ventana | `vista.c`: la pestaña «Copiar el CD» | sale con un CD de música en la lista |
| La Consola | `principal.c`: `REPRODUCE /COPIAR` | lo mismo sin ventana |
| El sistema | `so.h`: `so_cd_lee` (READ CD), `so_cd_texto`, `so_red_*` | en `so_pentium.c` (llamadas 134 y 90) y en `so_anfitrion.c` (Linux: un archivo y BSD sockets) |
| El núcleo | `cdrom.cas` (`leer_cdtext`), `usuario.cas` (la 134 con ECX = 3) | READ TOC con el formato 5 |

### La lectura fiable (a la manera de cdparanoia, escrita aquí)

READ CD da 2352 octetos por sector (588 tramas estéreo). Se lee de 13 en 13
sectores (unos 30 K: lo que trae una orden por IDE y SATA; por USB el núcleo
pide de uno en uno; el núcleo ya repite dos veces si falla).

- **Si la lectura falla** (un rayón), esos sectores se leen de uno en uno,
  hasta 20 veces cada uno, y vale el primero que **sale igual en dos
  lecturas** (se guardan las 4 últimas para comparar). Si nunca salen dos
  iguales: la última lectura buena (o silencio, si no salió ninguna), y la
  pista queda «CON FALLOS» (con cuántos sectores, en la lista y en el
  resumen).
- **Con «Lectura segura»**, cada tramo se lee **dos veces**, con un sector
  lejano en medio (12.000 sectores más allá o más acá: para que el lector no
  dé lo de su caché), y los sectores que no salen iguales se tratan como los
  rayones. Es más lento, pero ve lo que el lector no dice: los lectores tapan
  muchos errores (interpolan) sin avisar.
- Las cuentas: sectores releídos, dudosos (los que hubo que comprobar) y sin
  arreglo.

Lo que no hace (aún): corregir el desfase de lectura de cada modelo de lector
(«read offset», unas decenas de tramas: no cambia lo que se oye) ni comprobar
contra AccurateRip; ni el «jitter» de los lectores de los años 90 sin
«accurate stream» (cdparanoia solapa las lecturas para eso): los de este siglo
lo tienen todos.

### Los codificadores, y por qué esos

| Formato | Cómo | Calidad | Licencia |
|---|---|---|---|
| MP3 | **LAME 3.100** (por omisión, VBR V2: unos 190 kbps) | 128, 192, 256, 320 kbps o VBR | LGPL-2.0+ |
| MP3 «rápido» | **shine 3.1.1** (coma fija) | 128 a 320 kbps fijos | LGPL-2.0 |
| FLAC | **propio** (`cflac.c`) | nivel 0 a 8 (como `flac -0`…`-8`; 5 por omisión) | GPL-2.0+ |
| OGG | **libvorbis 1.3.7 + libogg 1.3.5** | calidad 0 a 10 (6 por omisión, ~192 kbps) | BSD |
| WAV | tal cual | — | — |

- **La LGPL de LAME y shine**: el Reproductor es GPL-2.0 o posterior (la LGPL-2
  deja pasarla a GPL). Aun así, van aparte: en `terceros/lame` y
  `terceros/shine` sin cambios, en sus propios objetos
  (`build/reproductor-pentium/lame_*.o`, `shine_*.o`), y solo `cmp3.c` y
  `cshine.c` los nombran: se cambian por otra versión cambiando la carpeta y
  volviendo a enlazar (`hacer.sh`). LAME va sin su decodificador
  (`mpglib_interface.c`) ni su ID3: la etiqueta la escribe `cod.c` y la
  cabecera de LAME (Xing/Info: la duración exacta, sin huecos) se reescribe al
  acabar sobre el primer cuadro.
- **Por qué LAME por omisión y no shine**: con tonos puros, shine a 192 kbps da
  18 dB de SNR (lo mismo con su propio `shineenc`: es shine) y LAME VBR V2,
  53 dB; y en x87 (Pentium y Atom, sin SSE: `-march=i586`) LAME VBR V2 no es
  más lento que shine: 58 veces lo que dura frente a 68-80 (el PC de
  Albinyana, Xeon E5-2680 v4, con el mismo código de 32 bits y x87). shine se
  queda como «Rápido» para un equipo muy lento.
- **El FLAC propio**: un CD es siempre lo mismo (estéreo, 16 bits, 44.100 Hz),
  y un codificador entero cabe en 800 líneas: bloques de 4096 tramas;
  CONSTANT, VERBATIM, FIXED (órdenes 0 a 4) y LPC (autocorrelación con la
  ventana de Tukey(0,5), Levinson-Durbin, coeficientes cuantizados como
  libFLAC, con 32 o 64 bits según quepa); Rice en particiones (parámetros de 4
  o 5 bits); la mejor pareja de canales (independientes, izquierdo y
  diferencia, derecho y diferencia, medio y diferencia); el STREAMINFO con el
  MD5 y los tamaños, reescrito al acabar. Sale **idéntico bit a bit** al
  decodificarlo (nuestro dr_flac y ffmpeg) y del tamaño de `ffmpeg
  -compression_level 5` (2.331.412 frente a 2.332.522 octetos con 30 s de
  música sintética).

### Lo que tarda (medido el 01/12/2026)

El codificador solo (sin leer ni escribir), en veces lo que dura el sonido:

| Formato | Atom N270 de QEMU (`-cpu n270 -icount shift=0`: mil millones de instrucciones por segundo) | Xeon E5-2680 v4 (QEMU con KVM) | QEMU sin KVM (x87 «de programa») |
|---|---|---|---|
| FLAC nivel 5 | 9,5 | 47-66 | 3,2 |
| MP3 LAME VBR V2 (por omisión) | 11,7 | 43-52 | 0,6 |
| MP3 LAME 320 kbps | 7,6 | — | — |
| MP3 shine 192 kbps | 12,9 | 53-74 | 4,8-5,6 |
| OGG Vorbis calidad 6 | 8,8 | 41-46 | 0,5 |

Lo que se puede esperar (estimado a partir del Atom de QEMU, como en «El
Reproductor» de PENTIUM.md):

- **Atom Z3735F** (Silvermont a 1,33-1,83 GHz, con reordenación): unas 1,5-2
  veces el Atom de QEMU: el MP3 por omisión, **15-20 veces lo que dura** (un CD
  de una hora, en 3-4 minutos de codificar; manda el lector).
- **Pentium II a 300 MHz** (unos 0,3 mil millones de instrucciones por
  segundo con este x87): unas 0,3 veces el Atom de QEMU: **MP3 VBR V2 unas
  3,5 veces lo que dura**, FLAC 2,8, shine 3,9, OGG 2,6, MP3 320 kbps 2,3. Un
  CD de una hora, en unos 17-25 minutos.

En QEMU lo que tarda la copia entera lo marcan otras cosas: el lector de
mentira por USB (`lector_usb.py`, un sector por orden: 19 veces lo que dura) y,
con KVM, escribir en el disco IDE de QEMU (el FAT escribe en el momento, por
PIO: ~0,5 MB/s con KVM; por eso lo codificado va al disco de 256 K en 256 K):
la copia entera, 3-9 veces lo que dura con KVM.

### Los nombres

1. **CD-Text** (si el disco lo lleva y el lector lo da: READ TOC formato 5,
   la llamada 134 con ECX = 3): los paquetes 0x80 (títulos) y 0x81
   (intérpretes) del primer bloque, ISO-8859-1, con su CRC; el tabulador
   («igual que el anterior»).
2. **gnudb.org** (si hay red): CDDBP por TCP a `gnudb.gnudb.org:8880`, sin
   cuenta: `cddb hello`, `proto 6` (UTF-8), `cddb query` con el identificador
   de FreeDB (la suma de las cifras de los segundos de cada pista, la duración
   y cuántas), las posiciones y la duración; `cddb read` del primero que
   conteste. «Artista / Disco», DYEAR, DGENRE, TTITLEn (en varias líneas si
   hace falta; «Artista / Título» en los discos de varios: si más de la mitad
   lo llevan). Con `/CDDB servidor:puerto`, otro servidor.
3. Si no: «Artista desconocido», «CD xxxxxxxx» (el identificador) y «Pista 01».

**Los nombres largos.** El FAT de Hispa-Pentium (`fat.cas`) lee los nombres
largos pero **solo crea 8+3** (también en la 0.8.17). Así que, si la carpeta
no se puede hacer con su nombre largo, `copiar.c` pasa a 8+3: sin tildes, en
mayúsculas, solo letras y cifras: `MUSICA\ORQUESTA\TONOSDEP\01LAPRIM.FLA`
(el FLAC con la extensión de tres, `.FLA`, que el Reproductor y
`ASOCIA.TXT` ya conocen); las etiquetas llevan los nombres enteros, que es lo
que enseña el Reproductor. Cuando el núcleo sepa crear nombres largos (VFAT:
las entradas 0x0F con su suma del nombre corto), saldrá solo
`Música\Orquesta Hispa\Tonos de prueba\01 - La primera.flac` (como ya sale
en el anfitrión). Si no hay carpeta de música (`MUSICA`, `MÚSICA`, `MUSIC` o
`DOCUMENT\MUSICA` en la unidad del sistema), se hace `\MUSICA`.

Los nombres pasan también a las canciones del CD en la lista (se ve el título
al tocarlo). Las etiquetas: ID3v2.3 en UTF-16 (TIT2, TPE1, TALB, TPE2, TRCK
«n/total», TYER, TCON) en los MP3; los comentarios de Vorbis (TITLE, ARTIST,
ALBUM, ALBUMARTIST, TRACKNUMBER, TRACKTOTAL, DATE, GENRE, CDDB) en FLAC y
OGG; LIST INFO en los WAV. Los nombres de archivo: sin `\ / : * ? " < > |`
(los dos puntos, guion), sin espacios ni puntos al final, hasta 80 letras por
trozo; lo que la página del sistema no tiene (los «?» de `so_de_utf8`), «_».

### La ventana y la Consola

Con un CD de música en la lista sale la pestaña **«Copiar el CD»** (y Tab
llega a ella): a la izquierda, las pistas con su casilla (marcadas: con su
señal; se cuenta con «Marcar todas» y «Ninguna»), su duración, su título y, al
copiar, cómo va cada una con palabras («copiando 45 %», «hecha», «CON
FALLOS», «no copiada»); a la derecha, el formato y la calidad (botones de
opción), «Rápido (shine)», «Lectura segura», la carpeta («Otra»: se elige en
Añadir, «Copiar aquí») y «Copiar el CD» (o Intro). Copiando: la pista y su
barra con el tanto por ciento escrito, el total igual, lo que queda (por lo
que va tardando) y «Cancelar» (o Esc: la pista a medias se borra). Al acabar:
el resumen, «Abrir la carpeta» (Mi equipo) y «Volver». La barra de estado dice
cómo va desde cualquier pestaña. Nada va solo por el color (Carlos es
daltónico): las marcas, las palabras y los números.

```
REPRODUCE /COPIAR [D:] [/FORMATO MP3|FLAC|OGG|WAV] [/CALIDAD 192|V2|5]
          [/MOTOR LAME|SHINE] [/ESFUERZO 2..7] [/PISTAS 1,3-5]
          [/DESTINO carpeta] [/SEGURA] [/SINRED] [/CDDB servidor:puerto]
```

Dice lo que ve (las pistas, de dónde salen los nombres, el formato), la línea
del avance (pista, total, lo que queda; Q o Esc cancela) y el resumen de cada
pista y de todo: lo que ha tardado y cuántas veces lo que dura, lo que ha
gastado en leer y en codificar, y los sectores releídos, dudosos y sin
arreglo.

### Las pruebas

- **En el anfitrión** (`anfitrion.sh`): `repro codifica FORMATO CALIDAD
  ENTRADA SALIDA` (y lo que tarda) y `repro principal /COPIAR ...` con un CD
  de mentira (`REPRO_CD`, `REPRO_TOC`; `REPRO_CDTEXT`, los paquetes;
  `REPRO_CD_RAYAS` y `REPRO_CD_RUIDO`, «lba:veces», los fallos).
- **En QEMU**: `SOLO=copiarcd castel/pruebas.sh` (la parte 62 bis, en
  `castel/pruebas_cdmusica.sh`), con el lector de CD por USB de las pruebas
  del CD de música (`tests/cdaudio/lector_usb.py`, que ahora sabe además de
  CD-Text, `--cdtext`, de rayones, `--rayas`, y de ruido, `--ruido`) y un CD
  de tonos de 45 s; lo copiado se saca del disco con mtools y lo mira
  `tests/cdaudio/mira_copia.py` (nuestros decodificadores y ffmpeg, la SNR, la
  duración, las etiquetas); gnudb, con `tests/cdaudio/cddb_falso.py` por la
  red de QEMU (guestfwd). Con `COPIARCD_KVM=1`, con KVM (para medir); con
  `COPIARCD_CAPTURAS=carpeta`, las capturas de la ventana se guardan allí.
  El 01/12/2026 en el PC de Albinyana: sin KVM, 18 bien y 0 mal (con las 5
  medidas del Atom); con KVM, 13 bien y 0 mal.

### Para Hispa-64 (el Reproductor 64 de la rama h64-multimedia)

El Reproductor 64 (`castel/nucleo64/programas/multimedia/reproductor/`) va
sobre el motor de Pentium (este C de `castel/nucleo32/reproductor/`), así que
`copiar.c`, `cddb.c`, `cod*.c`, `cflac.c`, `cmp3.c`, `cshine.c` y `cvorbis.c`
pasan tal cual (son C portable, sin nada del sistema). Lo que hay que poner en
su `so_*.c`: `so_cd_lee` (READ CD por su ATAPI/USB, cuando lo tenga),
`so_cd_texto` (READ TOC formato 5) y `so_red_conecta/envia/recibe/cierra`
(BSD sockets: el de `so_anfitrion.c` vale casi entero). En 64 bits conviene
compilar LAME y libvorbis con SSE2 (sin `-march=i586`): irán más deprisa que
en x87. Y en Hispa-64, con su red y su TLS, se puede añadir MusicBrainz
(HTTPS) además de gnudb.
