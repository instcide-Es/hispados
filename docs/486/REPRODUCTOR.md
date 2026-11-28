# El Reproductor en Hispa-486

*Encargo de Carlos (28/11/2026): «¿no lo podemos portar?». Rama `cd-musica-w32`
(sale de `cd-musica`). Copyright (C) 2026 Carlos Sanz y contribuidores.
GPL-2.0 o posterior.*

![El Reproductor de Hispa-Pentium en Hispa Ventanas (Hispa-486), con la lista que dejó el de Hispa-Pentium](reproductor/lista-486.png)

![El CD de música (simulado: tres pistas de tonos) abierto por DeviceIoControl y MSCDEX](reproductor/cd-486.png)

## Qué es

`C:\HISPA32\REPRODUC.EXE` es **el Reproductor de Hispa-Pentium** (el paquete
«reproduc» 1.0: MP3, OGG, FLAC, WAV, MOD, XM, S3M, IT, los CD de música y sus
imágenes .CUE, la lista, el ecualizador y la visualización) hecho programa de
Windows de 32 bits, que se abre dentro de Hispa Ventanas como los demás de
Hispa32 (y también en un Windows de verdad, del 95 en adelante).

**Es el mismo código.** De `castel/nucleo32/reproductor/` solo cambia la capa
del sistema: `so_pentium.c` (las llamadas del núcleo de Hispa-Pentium) en
Hispa-Pentium y **`so_w32.c`** (el API de Win32) aquí. El motor, los
decodificadores, la lista, el ecualizador, el dibujo y la ventana (`vista.c`)
son una sola copia para los dos, así que:

- **los mismos archivos**: `REPRODUC.INI` (los ajustes), `ECUALIZA.TXT` (los
  ajustes del ecualizador guardados), `LISTA.M3U` (la lista de la última
  vez), las listas .M3U/.M3U8/.PLS que se guardan (en UTF-8, con rutas
  relativas a la carpeta de la lista y «\»), las carátulas (`FOLDER.JPG`,
  `COVER.JPG` o la de dentro de la canción). Una lista hecha en Hispa-Pentium
  se abre en Hispa-486 y al revés (la prueba lo mira, con un nombre con eñe);
- **las mismas teclas**: Espacio, N, P, S, las flechas (5 s; con Mayús, 30 s),
  + y -, Ctrl+O, Ctrl+S, Ctrl+M, Ctrl+L, Ctrl+E, Supr, Tab...;
- **la misma pantalla**, dentro de lo que dé la resolución (Hispa Ventanas la
  pasa a sus 256 colores).

Lo suyo lo guarda en `X:\HISPADOS\REPRODUC\` (la unidad del programa, si
tiene `\HISPADOS`; si no, en `REPRODUC\` al lado del programa). En esa carpeta
deja también `REGISTRO.TXT` (lo que en Hispa-Pentium va al puerto serie: cada
vez, desde el principio) y `SALIDA.TXT` (lo que dice `/MIDE`, `/?`...).

## Cómo se arranca

- En el **Centro de programas**, grupo **Hispa32**, «Reproductor».
- Con argumentos (en «Parámetros» de un acceso, o desde otro programa):
  `REPRODUC.EXE canción|carpeta|lista|D: ... [/PEQUENO] [/SINVIS] [/MIDE]`
  (lo mismo que `REPRODUCE` en Hispa-Pentium; `D:`: el CD de música de esa
  unidad).
- Si ya hay uno abierto, el segundo le pasa lo pedido y se acaba (como en
  Hispa-Pentium: `REPRODUC.LCK` y `REPRODUC.BUZ` en su carpeta).

## Cómo está hecho (so_w32.c)

| De so.h | En Win32 |
|---|---|
| la memoria | `HeapAlloc` del montón del proceso (y `malloc`/`free` de las bibliotecas, lo mismo) |
| los archivos y las carpetas | `CreateFileA`, `ReadFile`, `SetFilePointer`, `FindFirstFileA`... |
| las unidades | `GetLogicalDrives` y `GetDriveTypeA` (de la C: a la Z:: las disqueteras no, que girarían) |
| los nombres | en Hispa-486, la página 437 (la de los discos de Hispa-DOS, la misma que en Hispa-Pentium); en un Windows, la 1252 |
| el tiempo | `timeGetTime` (en Hispa-486, mirar la hora mueve también la mezcla de WINMM) y `Sleep`; los ciclos, con RDTSC si lo hay y si no (un 486) `QueryPerformanceCounter` |
| la ventana | un lienzo de 32 bits llevado a la ventana con `SetDIBitsToDevice`; los sucesos, de los mensajes (teclas, ratón, rueda, tamaño, `WM_DROPFILES`); los menús, `TrackPopupMenu` |
| el sonido | `waveOut` de WINMM: 64 cabeceras de 1.024 tramas (1,5 s a 44,1 kHz), estéreo de 16 bits, a la frecuencia de la mezcla de WINMM (la de la tarjeta: no se remuestrea dos veces) |
| el CD de música | como en Windows: `CreateFileA("\\.\D:")` y `DeviceIoControl` con `IOCTL_CDROM_READ_TOC` e `IOCTL_CDROM_RAW_READ` (CDDA, 2.352 octetos por sector) |
| la bandeja | no hay icono: minimizado, ya está en la barra de tareas |

Lo que el C del Reproductor pide de la biblioteca de C viene casi todo de
`MSVCRT.DLL` (la de Hispa-486, o la de Windows); `so_w32.c` pone lo que la de
Windows no tiene (`strcasecmp`, las de `float`, las divisiones de 64 bits de
gcc) y lo que tiene que dar lo mismo que en Hispa-Pentium (los textos con
formato y el azar). Se hace con `castel/nucleo32/reproductor/hacer_w32.sh`
(`make build/REPRODUC.EXE`): gcc `-m32 -march=i486` y `tools/elf2pe.py`.
Necesita el coprocesador (un 486DX, o un 486SX con su 487).

### El CD en Hispa-486: KERNEL32 y MSCDEX

El KERNEL32 de Hispa-486 (`utils/hw32k.inc`, el mismo en HW32 y dentro de
Hispa Ventanas) entiende ahora los lectores como Windows:

- `CreateFileA("\\.\X:")` da un mango del lector si la unidad es un CD de
  MSCDEX (INT 2Fh 150Bh);
- `DeviceIoControl`: `IOCTL_CDROM_READ_TOC` (la tabla de las pistas, en MSF,
  con IOCTL de entrada 10 y 11 de MSCDEX), `IOCTL_CDROM_RAW_READ` (READ LONG en
  crudo, de 5 en 5 sectores por el búfer de DOS) e `IOCTL_STORAGE_EJECT_MEDIA`;
- `GetDriveTypeA` da `DRIVE_CDROM` (5) para los lectores de MSCDEX, y
  `GetLogicalDrives` cuenta también las letras de MSCDEX (150Dh), aunque DOS
  no las tenga por unidades (las de un redirector).

Por debajo, todo es la interfaz de MSCDEX (INT 2Fh 1510h: una petición al
controlador del lector), que dan HSPCD y cualquier MSCDEX.

Con eso, **WINMM** (`w32/dx/winmm.c`) también tiene en Hispa-486 el CD de
sonido de los juegos (MCI «cdaudio»: `open`, `status ... number of tracks`,
`length track n`, `play from/to`, `pause`, `resume`, `stop`, `close`), que
antes solo estaba en Hispa-Pentium: lo lee por `DeviceIoControl` y suena
como una voz más de la mezcla.

## Lo que cuesta: ¿llega un 486?

Medido el 28/11/2026 con `REPRODUC /MIDE` (un MP3 de 30 s, 128 kb/s, estéreo
a 44,1 kHz; decodificar sin sonar):

| Dónde | Lo que cuesta 1 s de MP3 |
|---|---|
| El 486 de QEMU con `-icount shift=0` (una instrucción por ns: los ms son millones de instrucciones del i486) | **18 millones de instrucciones** (30 s en 549 ms) |
| El mismo REPRODUC.EXE en KVM (el procesador del anfitrión) | 32 ms (3,2 % del procesador) |
| El anfitrión, x86-64 con SSE (para comparar) | 8 millones de instrucciones |

En un 486 de verdad: el decodificador (minimp3, en coma flotante) va lleno de
operaciones del x87, que en el 486 cuestan de 8 a 20 ciclos (FADD 8-20, FMUL
11-16, FLD/FST 3-7); el resto, de 1 a 3. Con un 40 % de x87, salen unos 5-6
ciclos por instrucción: **unos 100 millones de ciclos por segundo de MP3**, y
el remuestreo y el ecualizador encima. Así que:

- **486DX2-66** (66 millones de ciclos por segundo): **no llega** al MP3
  estéreo a 44,1 kHz (le hace falta como 1,5 veces más);
- **486DX4-100**: justo en el límite, sin margen para la ventana ni el
  ecualizador: en la práctica, se corta;
- un **Pentium 75** o más, sí (como en Hispa-Pentium);
- lo que sí va en cualquier 486DX: **WAV**, **CD de música** (sin
  decodificar: solo copiar y remuestrear) y los **módulos** (MOD, XM...); un
  MP3 **mono o a 22 kHz** cuesta la mitad o menos (llega en un DX4-100).

Cuando el equipo no llega (la cola se vacía tres veces en la misma canción
aunque ya vaya todo lo por delante que puede), el Reproductor lo dice en la
barra de estado: «Este equipo no llega a tocar MP3 en tiempo real: se corta.
Mejor un WAV, un CD o un MP3 mono.» (igual en Hispa-Pentium). Bajar la
calidad sobre la marcha no es fácil con minimp3 (no decodifica a media
frecuencia ni en mono: los dos canales salen siempre), así que se dice y no
se ofrece.

Lo encontrado de paso, en el código común (arreglado para los dos): si la
siguiente canción de la lista era un WAV, el motor la cerraba y la volvía a
abrir en cada vuelta (comparaba los orígenes con `memcmp`, y el WAV pone su
largo al abrirse). En Hispa-Pentium, con el disco rápido, no se notaba; en
Hispa-486, con el disco por PIO, la canción que sonaba se cortaba.

## Las pruebas

`tests/run_reproductor486_tests.sh` (en QEMU, con la AC'97; `CARD=hda|sb16`):

- **A**: la lista que deja el Reproductor de Hispa-Pentium (rutas relativas
  con «\», UTF-8, un nombre con eñe que en el disco va en la página 437) se
  abre con sus tres canciones y suena entera y en orden (WAV, MP3 y el de la
  eñe: se mide el tono de lo que graba QEMU);
- **B**: al cerrar guarda su lista y sus ajustes en el formato de
  Hispa-Pentium, y la lista la lee el `lista.c` de siempre (el programa del
  anfitrión);
- **C**: el CD de música: `CDSIMW.COM` (`tests/progs/cdsimw.asm`, un CD de
  tres pistas de tonos que contesta MSCDEX desde una imagen) como la R:;
  `REPRODUC R:` lo abre por `DeviceIoControl` y suenan las tres pistas en
  orden;
- **E**: el MCI «cdaudio» de WINMM (`tests/progs/mcicd.c`): tres pistas, lo
  que mide la 2, y que «play from 2 to 3» toca solo la 2 y acaba al principio
  de la 3 (como en Windows: en TMSF, «to 3» es el principio de la pista 3);
- **F**: la misma lista en el 486 de QEMU (sin KVM): o suena entera, o el
  Reproductor dice que el equipo no llega (hoy suena entera);
- **D**: `/MIDE` con un MP3 de 30 s en un 486 de QEMU con `-icount` (el
  acceso se abre con un clic e Intro: con `-icount` los dos clics no salen).
