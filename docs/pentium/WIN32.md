# Hispa-Pentium: los programas de Windows de 32 bits y DirectX (WIN32.BIN)

*Encargo de Carlos (21/11/2026): «DirectX y lo que necesitemos para estar a la
altura de un sistema operativo». Lo hecho en la rama `pentium-win32`. El
resumen, en [../PENTIUM.md](../PENTIUM.md), sección 14 ter.
Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.*

| | |
|---|---|
| ![HOLA32: un programa de Windows de ventanas, como ventana de Hispa-Pentium](win32-hola32.png) | ![CALC32, con su menú (el emergente del núcleo)](win32-calc32.png) |
| ![FASMW ensamblando HELLO.ASM dentro de Hispa-Pentium](win32-fasmw.png) | ![NASM, TCC y FASM en la Consola](win32-consola.png) |
| ![Naves: DirectDraw a pantalla completa, jugando](win32-naves.png) | ![El ejemplo DDRAW del flat assembler](win32-ddraw.png) |

## Qué hay

En Hispa-Pentium un `.EXE` de Windows de 32 bits (PE de 386) **se abre como
cualquier programa**: escribiendo su nombre en la Consola (o en el intérprete de
órdenes) o con dos clics en Mi equipo. Lo corre
`WIN32.BIN`. Lo que se ha probado:

- **Consola**: los de las pruebas de HW32 (PEHOLA, HOLAC, K32PRUE con lo que da
  Windows 98, una DLL propia); **NASM 2.16** (MinGW), **TCC 0.9.27** (compila un
  programa de C que luego corre ahí mismo) y **FASM 1.73**.
- **Ventanas**: los de `\HISPA32` de Hispa-486 (HOLA32, AVISO32, CALC32, MENU32,
  CTL32) y **FASMW**, el entorno del flat assembler: su editor propio, menús,
  aceleradores, pestañas y barra de estado (COMCTL32), el cuadro de abrir,
  ensamblar en «otro hilo» con su barra de progreso; y el `.EXE` que hace.
- **DirectX**: **«Naves»** (DirectDraw a pantalla completa con su paleta,
  DirectInput con el teclado, DirectSound: desde el 21/11 suena, con la rama pentium-sonido): se juega a 50 cuadros
  por segundo en QEMU; y el **ejemplo DDRAW del flat assembler** (ensamblado en
  Hispa-Pentium con FASM).
- **La red**: **WSOCK32/WS2_32** (Winsock 1.1 de cliente: TCP con y sin bloqueo,
  `select`, UDP, el DNS) sobre el servicio de red (`RED.BIN`): REDPRUE baja
  400 KB por HTTP con la suma bien.

## La arquitectura, y por qué

**El problema.** Un `.EXE` de Windows espera estar en su `ImageBase`, casi
siempre `0x400000`, y la mayoría no trae reubicados (`/FIXED`): hay que ponerlo
ahí. En Hispa-Pentium, de `0` a `0x3FFFFFFF` está la identidad (la memoria de
verdad, del núcleo) y los programas van de `0x40000000` a `0xBFFFFFFF`.

**Lo elegido: segmentos con base, como HW32.** Igual que HW32 de Hispa-486 (que
corre los programas con selectores de DPMI de base «bloque − ImageBase»), en
Pentium un programa de Windows corre con **sus propios segmentos del anillo 3,
de base `0x40000000`** (`cpu.cas`: código `0x33`, datos `0x3B`, la TEB `0x43`):
su dirección `0x400000` es la `0x40400000` de verdad, dentro de su espacio de
direcciones. Las direcciones del programa van de `0` a `0x7FFFFFFF` (el límite
del segmento), como en Windows. Lo que hubo que tocar en el núcleo es poco y
está todo marcado `[WIN32]`:

- **Las interrupciones** (`ccastel.py` y `compilador/sent.cas`, los dos
  compiladores: tienen que dar el mismo ensamblador): al entrar ponen los DS y ES
  planos de siempre (`0x23`); al volver, los del programa si su CS es el de Win32
  (`0x3B`), sin guardar nada más en el marco (se sabe por el CS que apiló el
  procesador: el marco de las tareas no cambia).
- **La pila con base** (`usuario.cas`, `semilla.cas`): por dónde va la pila de
  un programa de Windows, en direcciones de verdad (para la pila que crece).
- **Las llamadas 180 a 182** (`win32.cas`, módulo nuevo): poner y quitar páginas
  en cualquier sitio de la zona del programa (VirtualAlloc, la imagen donde la
  quiere), el mapa de las teclas pulsadas (DirectInput y las de pulsar y soltar
  de Windows, que el núcleo no daba: `consola.cas` las apunta) y las ventanas
  (hacerlas sin marco o a pantalla completa —`V_COMPLETA`, que puede ser la
  activa: `ventanas.cas`—, colocarlas, traerlas delante, dónde están, el ratón).
- **El coprocesador de cada tarea** (`tareas.cas`): FNSAVE y FRSTOR al cambiar
  de una tarea del anillo 3 a otra. Los programas de Windows usan el x87; sin
  esto, dos a la vez se pisaban los registros.
- **Los `.EXE` se lanzan solos** (`usuario.cas`, `carga_de`): si un programa
  empieza por «MZ», el núcleo carga `WIN32.BIN` (de la unidad del sistema o de su
  `\HISPA`) con la ruta del `.EXE` delante de sus argumentos, y la tarea lleva el
  nombre del `.EXE`. Así valen la Consola, Mi equipo, los accesos y `lanzar`.
  `ORDENES.BIN` busca también `NOMBRE.EXE` (`uordenes.cas`) y Mi equipo los
  abre (`uequipo.cas`).
- `uinstala.cas`: INSTALAR admite más archivos y carpetas (las de Win32).

Se descartó **mapear la imagen en `0x400000` de verdad** (quitando la identidad
de ese trozo en el espacio del programa): el núcleo toca los marcos por su
dirección física desde cualquier espacio, y los módulos del cargador están por
ahí; habría que haber apartado decenas de megas y vigilado todo el núcleo.
También se descartó **rehacer HW32 dentro de HVPRUN** (el USER32 y el GDI32 de
Hispa-486 son parte de Hispa Ventanas, en ensamblador de 16/32 bits con DPMI):
las ventanas de Windows habrían sido ventanas de Hispa Ventanas dentro de una
sola de Pentium, y habría hecho falta un LDT y guardar todos los segmentos en el
cambio de tarea.

**WIN32.BIN** (`castel/nucleo32/win32/`) es un programa del anillo 3 (cabecera
`HPU3`) hecho en C con `gcc -m32`, como `TLS.BIN` y `ACPI.BIN`, pero **enlazado
para la dirección 0 de los segmentos de Win32** (`pentium.ld`): lo primero que
hace (`entrada.asm`) es saltar a su segmento de código (`jmp 0x33:...`) y poner
los de datos, la pila y FS. Desde ahí, él, las DLL y el programa comparten las
mismas direcciones: sus funciones son las de KERNEL32, USER32... (un `.EXE` las
llama directamente), y al núcleo se le dan las direcciones de verdad (`LIN`,
`sys.c`). Lo hace `win32/hacer.sh`.

| Archivo | Qué |
|---|---|
| `entrada.asm`, `pentium.ld` | la cabecera, el paso a los segmentos de Win32 |
| `principal.c` | el arranque: la TEB y la PEB (en `0x7FBF0000`), el entorno (`\WIN32\ENTORNO.TXT` añade variables), la línea de órdenes, la carpeta de las DLL, la pila del programa (la que pide su cabecera, de su zona) y la entrada; TLS de la imagen |
| `cargador.c` | el cargador de PE: secciones, reubicados, importaciones (por nombre y por número), las DLL de fuera (de la carpeta del programa, de `\WIN32` o de la de trabajo) con sus `DllMain`, las de dentro (KERNEL32, USER32, GDI32, COMDLG32, ADVAPI32, SHELL32, WSOCK32, WS2_32, VERSION, WINSPOOL), los nombres de la UCRT (`api-ms-win-crt-*` a `UCRT.DLL`), los reenvíos, y un trampolín que dice «falta la función X (DLL)» |
| `monton.c` | las zonas (VirtualAlloc: `0x30000000` en adelante; la imagen; la pila) y el montón (HeapAlloc, malloc de MSVCRT, GlobalAlloc...: bloques con cabecera, cajas por tamaño, los vecinos se juntan; HeapSize da lo pedido) |
| `kernel32.c`, `archivos.c`, `k32.h` | KERNEL32 (unas 330 funciones), como el de Windows 98: archivos y carpetas con los números de error de Win32, búsquedas con nombres largos, la consola (la llamada 1 y las teclas), la hora (FILETIME), los módulos, los recursos, los `.INI`, los átomos, el entorno, los procesos (CreateProcess lanza y espera), los hilos como HW32 (uno: CreateThread corre el hilo entero), las letras (la 1252, Unicode y la del núcleo) |
| `user32.c`, `controles.c`, `menus.c`, `dialogos.c`, `recursos.c`, `ventanas.h` | USER32 (unas 400): ventanas, clases, mensajes, el pintado, el teclado y el ratón, el foco, los temporizadores, el cursor de texto, el portapapeles (el del sistema), las barras de desplazamiento; BUTTON, STATIC, EDIT, LISTBOX, COMBOBOX y SCROLLBAR; los menús; los cuadros de plantilla y MessageBox; iconos, cursores, mapas de bits, aceleradores y DrawText |
| `gdi32.c` | GDI32 (unas 200): DC, plumas, brochas, letras, mapas de bits y secciones DIB de 1 a 32 bits, regiones, paletas, BitBlt/StretchBlt con las ROP, StretchDIBits, el texto |
| `dx.c` | `HispaDXPantalla`, `HispaDXEntrada`, `HispaDXSonido` y `HispaDXTic`: lo que piden las DLL de DirectX de Hispa-486 |
| `comdlg32.c` | el cuadro de abrir y guardar (hecho con los controles de USER32) |
| `red.c` | WSOCK32 y WS2_32 sobre el servicio de red |
| `otros.c` | ADVAPI32 (lo que no es del registro), SHELL32 (ShellExecute lanza), VERSION, WINSPOOL |
| `diagnostico.c` | (JUEGOS) lo que falta: el registro de WIN32 (`\USUARIOS\<usuario>\WIN32.LOG`), el aviso de la función que falta y `WIN32 COMPRUEBA` |
| `hilos.c` | (JUEGOS) los hilos de verdad, el cerrojo grande (`gc_puente`), CRITICAL_SECTION, eventos, mutex, semáforos, las esperas, TLS |
| `seh.c` | (JUEGOS) SEH: el despachador de las excepciones, `RaiseException`, `RtlUnwind`, el filtro final, `IsBad*Ptr` |
| `registro.c` | (JUEGOS) el registro (ADVAPI32: HKCU, HKLM, HKCR) en archivos de texto |
| `juegos.sh` | (JUEGOS) los programas de prueba de `tests/juegos/` |
| `k32mas.c`, `procesos.c`, `colas.c` | (HL-ANTOLOGÍA) lo de KERNEL32 que pedía el Half-Life 1 «Anthology»: los tiempos, FoldStringW, la batería, GetModuleHandleEx, FormatMessageW, la versión; los procesos (CreateProcessW con CREATE_SUSPENDED, la memoria y la foto de los módulos); las colas de temporizadores, las esperas con aviso, QueueUserWorkItem y las SList |
| `user32mas.c` | (HL-ANTOLOGÍA) las W de USER32 que faltaban, la pantalla en Unicode, los avisos de aparatos, el portapapeles, SetWindowRgn; y de SHELL32 (SHGetFolderPathW, CommandLineToArgvW). La entrada en crudo y TrackMouseEvent, en `user32.c` |
| `pequenas.c`, `shlwapi.c` | (HL-ANTOLOGÍA) las DLL de dentro nuevas: IMM32, OLEAUT32 (con sus números), XINPUT9_1_0 (y XINPUT1_3/1_4), DWMAPI; SHLWAPI. IPHLPAPI, al final de `red.c` |
| `hazdatos.py`, `hazexp.py` | la letra de 8x16 (de `letra.cas`) y las tablas de letras; las tablas de lo que exporta cada DLL de dentro (de las funciones `API(...)` de cada archivo) |
| `disco.sh` | el disco de las pruebas |

**Las ventanas.** Cada ventana de primer nivel de Windows es **una ventana de
Hispa-Pentium** (su botón en la barra de tareas, moverla, cambiarle el tamaño,
minimizar, maximizar, cerrar: todo lo del núcleo). Si tiene título, el título y
el marco son los del núcleo; si no (`WS_POPUP`), es una ventana sin marco
(`V_COMPLETA`). Lo de dentro es un **lienzo de 32 bits de WIN32.BIN** donde se
pintan ella (su barra de menús, sus barras de desplazamiento) y todas sus hijas
(los controles); lo que cambia se le da al núcleo como un mapa de puntos (la
llamada 34) cada vez que el programa pide un mensaje. Los cuadros de diálogo y
MessageBox son ventanas aparte (modales: la de debajo no recibe nada). Los
menús que cuelgan de la barra y TrackPopupMenu son el **menú emergente del
núcleo** (la llamada 39), con las marcas y los submenús uno detrás de otro. La
letra es la de 8x16 del sistema (la de Hispa Ventanas), agrandada si se pide
grande; en los cuadros, una unidad de plantilla son 2 puntos.

**El teclado.** El núcleo da las letras (con el teclado español y los acentos)
como sucesos: son los `WM_CHAR`. Las teclas (`WM_KEYDOWN`/`WM_KEYUP`, también las
que se pulsan y se sueltan entre dos miradas, Alt y las demás que el núcleo no
mandaba) salen del mapa de la llamada 181; `TranslateMessage` no hace falta.
`ToAscii` usa las mismas tablas que el núcleo.

**DirectX.** Las DLL son las de Hispa-486 **sin tocar** (DDRAW, DSOUND, DINPUT,
OLE32), menos WINMM, que toma la hora de `GetTickCount` (no hay tics de la BIOS
que corran solos: `w32/dx/winmm.c`, `HISPA_PENTIUM`). A pantalla completa, la
ventana del juego pasa a ser una del núcleo sin marco, encima de todo y del
tamaño de la pantalla; su lienzo es el «marco lineal» donde DDRAW pinta (el
modo del juego, agrandado y en el centro, como en Hispa-486), y en cada vuelta
de mensajes se le da al núcleo lo que ha cambiado (la caja del juego). DirectInput
lee el mapa de las teclas. **DirectSound y WinMM suenan** (SONIDO, 21/11):
`HispaDXSonido` les da un canal del sonido de Hispa-Pentium (48 kHz, 16 bits,
estéreo; docs/PENTIUM.md §14 sexies); sin tarjeta, la de antes: una de
mentira de 8 bits a 22.050 Hz por la que el tiempo pasa como si sonara (los
juegos siguen igual).

## Cómo se usa

- En la Consola: `\HISPA32\NAVES` (o `NAVES` desde esa carpeta). Los de consola
  escriben en la Consola. Los de ventanas abren la suya (la Consola los espera:
  vuelve cuando se cierran).
- En Mi equipo, dos clics en un `.EXE`.
- En el menú Inicio, de momento, no: un acceso más alarga el menú y movía lo
  que miran las pruebas de los demás (y las de otras ramas). `win32/hacer.sh`
  ya sabe hacer el de Naves (`NAVES.MNU` y su icono `NAVES.ICP`, de
  `hazicono.py`) con su cuarto argumento: cuando se quiera, basta con
  añadirlo al paquete.
- `HISPA32=TRAZA` en `\WIN32\ENTORNO.TXT` (una variable por línea): lo que hace
  WIN32.BIN sale por el puerto serie; `TRAZA2`, además, cada llamada a las DLL de
  dentro con sus argumentos; `TRAZA3`, también las de las DLL de fuera.

## En el disco

- `\HISPA\WIN32.BIN` (en la memoria USB y en el CD, en la raíz).
- `\WIN32\`: `MSVCRT.DLL`, `UCRT.DLL`, `COMCTL32.DLL`, `WINMM.DLL`, `DDRAW.DLL`,
  `DSOUND.DLL`, `DINPUT.DLL`, `OLE32.DLL` y (OpenGL, `win32` 1.1) `OPENGL32.DLL` y
  `GLU32.DLL`.
- `\HISPA32\`: `CALC32.EXE`, `HOLA32.EXE`, `CTL32.EXE`, `MENU32.EXE`,
  `AVISO32.EXE`, `NAVES.EXE`, `GLPRUEBA.EXE` y `ENGRANA.EXE`.
- **Los paquetes** (`tools/hpq.py`): `win32` 1.0, nuevo (todo lo de arriba;
  necesita `base >= 0.8.2`); `base` pasa a la 0.8.2 (el núcleo y `ORDENES.BIN`)
  y `equipo` a la 0.8.2 (`EQUIPO.BIN`). INSTALAR los instala con el sistema.

## Lo que falta

- ~~Hilos de verdad~~ y ~~SEH~~: hechos (22/11/2026, «Lo que pide un juego»).
- Escuchar en la red (`listen`, `accept`): el servicio de red no lo da aún. HTTPS
  de los programas de Windows (HSPTLS.DLL de Hispa-486 usa la pila TCP/IP propia
  de su WSOCK32): habría que darles el servicio TLS. Por eso **NAVEGA2.EXE**
  (NetSurf para Hispa-486) aún no corre aquí.
- La letra es una sola (8x16, agrandada); los tamaños pequeños salen igual de
  grandes, así que algunos cuadros quedan más anchos que en Windows.
- Las listas desplegables y los menús son el emergente del núcleo: caben unos
  256 octetos de texto (las listas muy largas se cortan).
- ~~El registro~~: hecho (22/11/2026: en `\USUARIOS`).
- C++: `__CxxFrameHandler` no destruye los objetos al deshacer y un `throw` acaba
  el programa («una excepción de C++ que nadie recoge»); MIDI; las prioridades
  de los hilos (se guardan; el núcleo reparte igual).
- Direct3D, como en Hispa-486: no (DirectDraw 1 a 7 sí). **OpenGL 1.1, sí**
  (21/11/2026, rama `opengl`): `OPENGL32.DLL` y `GLU32.DLL` de HispaGL en `\WIN32`,
  GLPRUEBA y ENGRANA en `\HISPA32`; el puente de GDI32 en `dx.c` y
  `ChangeDisplaySettingsA` en `user32.c` ([../486/OPENGL.md](../486/OPENGL.md)).
- El sonido, cuando Hispa-Pentium lo tenga: `HispaDXSonido` (dx.c) es lo único
  que hay que cambiar.

## Lo que pide un juego (JUEGOS)

*22/11/2026, rama `win32-juegos`. Carlos probó su Half-Life 1 (su copia, del
CD) en la 0.8.5 y no arrancaba: lo esperado, faltaban piezas. Lo que pide un
juego de 1998-2000 (Win32, Visual C++ 6, OpenGL o el programa dibujando con
DirectDraw), según la documentación pública de Win32 y del SDK de los mods,
hecho y probado con programas propios (`tests/juegos/`, la parte 33 de las
pruebas), sin el juego: no se ha bajado ni copiado nada de él.*

**Lo primero: saber qué falta.** Si un programa llama a una función que aún no
hay, sale un cuadro: «Falta la función `WINMM.DLL!mixerOpen` · HL.EXE la ha
llamado (desde `HW.DLL+0x1234`) y Hispa-Pentium aún no la tiene · Queda
apuntado en `C:\USUARIOS\CARLOS\WIN32.LOG`. Mándenos una foto de este aviso.»
En ese archivo (de texto, con la fecha, la hora y el programa) va también lo que
cada `.EXE` y `.DLL` importa y no hay (aunque no lo llame), las DLL que no se
encuentran, lo que se pide por `GetProcAddress` y no está, y las excepciones que
nadie recoge (con los registros). Y sin ejecutar nada:

```
WIN32 COMPRUEBA HL.EXE
WIN32 COMPRUEBA C:\JUEGOS\HALFLIFE        (todos los .EXE y .DLL, con sus carpetas)
```

dice, por cada archivo, sus DLL y sus funciones, cuáles faltan
(`falta WINMM.DLL!mixerOpen`, `FALTA LA DLL A3D.DLL`) y el total; las DLL de
fuera que piden (de su carpeta o de `\WIN32`) se miran también.

**Cómo acaba cada programa (0.8.30, rama `pentium-hl`).** *16/12/2026: el
Half-Life de Steam (2023, instalado del «repack») arrancaba y a los pocos
segundos desaparecía; `WIN32.LOG` solo decía que no estaban
`CreateThreadpoolWork`, `SubmitThreadpoolWork`, `CloseThreadpoolWork` y
`AreFileApisANSI`, y nada de cómo había acabado.* Ahora `WIN32.LOG` lleva,
una línea por cosa:

- `ARRANCA: <línea de órdenes>` cada vez que arranca un programa de Windows.
- `ACABA: <cómo> con el código N; llamada desde A < B < C`, siempre:
  `ExitProcess`, `TerminateProcess (el suyo)`, `ExitThread del hilo
  principal`, `su entrada ha vuelto`, `FatalAppExit`, `excepción sin
  manejador`, `su filtro de excepciones lo ha decidido`, `__fastfail`, `ha
  llamado a una función que falta`... Con «llamada desde», las direcciones de
  vuelta de la pila de quien lo pidió (`MSVCRT.DLL+0x1a2b < HL.EXE+0x3c4d`):
  una pista de qué módulo ha decidido acabar. También `ACABA` cuando no se
  llega a cargar (Escudo, una DLL, la memoria de la pila).
- `EXCEPCIÓN 0x... en X, sin manejador: al filtro del programa (...)` antes
  de llamar al filtro de `SetUnhandledExceptionFilter` (el de informes de
  fallos de un juego, el de su biblioteca de C): antes, si el filtro decía
  «acaba», no quedaba nada apuntado. Y `UnhandledExceptionFilter: el
  programa informa de un fallo` (abort() de Visual C++ la llama).
- `__fastfail(N) en X`: la `int 29h` de Visual C++ 2012 en adelante (abort(),
  `std::terminate`, la pila estropeada) acaba en el acto, sin manejadores ni
  filtro, con `STATUS_STACK_BUFFER_OVERRUN` (0xC0000409), como en Windows.
  Antes iba al filtro como un puntero malo.
- `CreateProcess: <ruta> <argumentos>: lanzado (proceso N)` o `no se ha
  podido lanzar`, y `ShellExecute(open, steam://run/70): no hay programa para
  eso (31)`: un juego que lanza `steam.exe` (o pide `steam://`) y se cierra
  queda dicho.
- `MessageBox «título»: texto` (los del programa; los de WIN32 ya se
  apuntaban), `LoadLibrary(X): no se encuentra` y `TerminateProcess de otro
  proceso`.

Y `WIN32.LOG` va en **UTF-8 con BOM** (el Bloc lo lee, y Windows y Linux
también): antes iba en la 437 y, copiado a Windows, «no está» salía «no est »
(la «á» de la 437 es el espacio duro de la 1252). Uno de antes (sin BOM) o de
más de 512 KB se aparta como `WIN32.ANT` y se empieza otro.

> **Antes de mandar `WIN32.LOG` (o `WIN32.ANT`) a nadie, léalo.** Guarda la
> línea de órdenes completa de cada programa que arranca o se lanza
> (`ARRANCA`, `CreateProcess`, `ShellExecute`) y el texto de los cuadros de
> mensaje (`MessageBox`): si un programa recibe una contraseña, una clave o un
> código en su línea de órdenes, o lo enseña en un cuadro, queda escrito ahí
> tal cual. Bórrelo de la copia que mande (con el Bloc de notas) o no la mande.

**El «thread pool» de Vista (0.8.30).** La biblioteca de C++ de Visual C++
2015 en adelante (`std::async`, las tareas de PPL) pide por `GetProcAddress`
`CreateThreadpoolWork`, `SubmitThreadpoolWork`,
`WaitForThreadpoolWorkCallbacks` y `CloseThreadpoolWork`; están en `colas.c`,
como las colas de temporizadores: cada trabajo tiene un hilo mientras tiene
algo pendiente (sus llamadas, una detrás de otra). También los temporizadores
(`CreateThreadpoolTimer`, `SetThreadpoolTimer` con tiempo relativo, a una
hora o periódico, `IsThreadpoolTimerSet`, `WaitForThreadpoolTimerCallbacks`,
`CloseThreadpoolTimer`), `TrySubmitThreadpoolCallback` y lo de la instancia
(`SetEventWhenCallbackReturns`, `ReleaseMutexWhenCallbackReturns`,
`LeaveCriticalSectionWhenCallbackReturns`, `FreeLibraryWhenCallbackReturns`,
`CallbackMayRunLong`...). Y `AreFileApisANSI` (`TRUE`), `SetFileApisToANSI`
y `SetFileApisToOEM` (se guarda; los nombres siguen en la 1252). La prueba:
`HLFIN.EXE` (`tests/juegos/hlfin.c`, parte 33), que además acaba de cada
una de las maneras de arriba y mira que `WIN32.LOG` lo diga.

**Los hilos de verdad.** Un hilo es una tarea más del núcleo en el mismo espacio
de direcciones (`tareas.cas`, `crear_hilo`; la llamada 183): lleva el mismo
número de tarea que su proceso (así sus archivos, sus ventanas, su sonido y su
red son los del proceso) y uno suyo de hilo (`GetCurrentThreadId`). Cada uno
tiene su TEB (su pila, su cadena de SEH, sus TLS): en cada cambio de tarea el
núcleo pone su base en el descriptor 0x43 y vuelve a cargar FS. El proceso, al
acabar, acaba antes sus hilos y espera a que acaben (`acaba_hilos`); si un hilo
pide acabar el proceso (`ExitProcess`), se acaba el proceso con su código; un
fallo en un hilo acaba el proceso entero. Para esperar, la 184 (dormir mientras
en una dirección del programa haya un valor, con tiempo o sin fin) y la 185
(despertar a los que esperan ahí), como un «futex». `MAX_TAREAS`, de 16 a 32.

WIN32.BIN no está hecho para varios hilos a la vez (sus listas de ventanas, el
montón, los objetos...): lo guarda **un cerrojo grande**. Cada función que se
exporta entra por un trampolín (lo hace `hazexp.py`; `gc_puente`, en
`hilos.c`) que lo toma, apunta la vuelta en una pila de cada hilo y lo suelta
al volver; las que esperan (dormir, esperar un objeto o una tecla, un menú, la
red, el CD) lo sueltan entero mientras esperan. Si el programa sale de una de
las nuestras sin volver (un `longjmp`, un `__except` por encima), lo apuntado
por debajo de la pila de ahora se suelta en la siguiente llamada. Sin
cerrojo: las de las CRITICAL_SECTION (un entero de tres estados y la 184/185,
sin llamar al núcleo si nadie espera), `Interlocked*` (atómicas de verdad),
TLS y unas pocas más. Los objetos (eventos —también `PulseEvent`—, mutex
—recursivos, con nombre, abandonados—, semáforos, hilos y procesos) esperan
todos en un mismo contador de cambios, así que `WaitForMultipleObjects` vale
con uno o con todos. `CREATE_SUSPENDED` y `ResumeThread`, `TerminateThread`,
`GetExitCodeThread`, las prioridades (se guardan), `TlsAlloc` en cada TEB y
`__declspec(thread)` (cada hilo, su copia de la plantilla de la imagen, y sus
funciones TLS con `DLL_THREAD_ATTACH`/`DETACH`, como `DllMain`). Con un núcleo
de antes (sin la 183), lo de siempre: un hilo corre entero al crearlo.

**SEH.** Si el procesador no puede seguir con un programa de Windows (dividir
por cero, `ud2`, protección general, fallo de página) y su proceso ha dado su
despachador (la 183, 2), el núcleo no lo acaba: le deja en su pila lo que ha
pasado (el vector, el código de error, la dirección del fallo y los registros)
y lo manda al despachador (`win32.cas`, `a_su_despachador`). `seh.c` hace lo de
Windows: el `EXCEPTION_RECORD` (`ACCESS_VIOLATION` con si leía o escribía y
dónde, `INT_DIVIDE_BY_ZERO`, `ILLEGAL_INSTRUCTION`, `PRIV_INSTRUCTION`,
`BREAKPOINT`, `STACK_OVERFLOW`) y el `CONTEXT` (con la coma flotante), la
cadena de FS:[0] (solo los marcos que están en la pila, como Windows), y, si
uno dice que se siga, vuelve a donde diga el contexto (que el manejador puede
cambiar). `RaiseException` entra por el mismo sitio; `RtlUnwind` avisa y quita
los marcos de encima. Si nadie la quiere, el filtro de
`SetUnhandledExceptionFilter`, y si no, un aviso claro («HL.EXE ha fallado:
EXCEPTION_ACCESS_VIOLATION (un puntero que no vale) en HW.DLL+0x1234, al leer
de 0x00000010») y al registro. En MSVCRT, el `__try/__except` y el
`__try/__finally` de Visual C++ 6: `_except_handler3` (la tabla de ámbitos, los
filtros y los bloques con el EBP de la función, `[EBP-14h]` y `[EBP-18h]`),
`_local_unwind2`, `_global_unwind2`; y `longjmp` repone la cadena. **El puntero
nulo**: WIN32.BIN se enlaza desde 64 K (`pentium.ld`) y al empezar quita esas
primeras páginas (la 183, 9): leer o escribir en 0 falla, como en Windows (antes
caía en la cabecera de WIN32.BIN).

**El registro** (`registro.c`, ADVAPI32): un árbol en memoria que se lee al
primer uso y se guarda, si ha cambiado, al cerrar una clave, con `RegFlushKey`
y al acabar. HKEY_CURRENT_USER en `\USUARIOS\<usuario>\REGISTRO.REG` y
HKEY_LOCAL_MACHINE en `\USUARIOS\EQUIPO.REG` (de la unidad del sistema, fuera
de la zona protegida); HKEY_CLASSES_ROOT es `HKLM\Software\Classes`. De texto,
como los `.REG` de REGEDIT4 (se pueden mirar con el Bloc de notas). De fábrica,
lo que miran algunos instaladores (la versión de Windows 98, `ProgramFilesDir`,
DirectX 7). Las de siempre en A y en W: abrir, crear (con lo que dice si es
nueva), poner y leer (DWORD, texto, binario, el valor sin nombre; el búfer corto
da `ERROR_MORE_DATA` con lo que hace falta), enumerar, `RegQueryInfoKey`,
borrar valores y claves.

**MSVCRT de VC6** (`w32/msvcrt.c`, también la de Hispa-486): lo que pide un
programa de Visual C++ 6 enlazado con MSVCRT.DLL: `_adjust_fdiv`, `_ftol` y las
`_CIpow`, `_CIsqrt`... del compilador (con la pila del x87), new y delete de C++
(`??2@YAPAXI@Z`...), `_purecall`, `_findfirst`, `_splitpath`/`_makepath`,
`_getdrive`, `_ftime`, `_strdate`, `_beginthread(ex)`, `_ecvt`/`_fcvt`, las
`_mbs...` (con la 1252, de un octeto), las de Unicode (`wcs...`, `swprintf`),
`__wgetmainargs` y unas 140 más. Lo de antes, probado: el texto y lo binario de
stdio, `sprintf` con coma flotante, `qsort`, `atexit`, `__getmainargs`,
`_initterm`, `_acmdln` (de donde saca el arranque de VC6 el `lpCmdLine` de
`WinMain`).

**Lo de un juego en su ventana.** `SetCursorPos` lleva la flecha de verdad
(182, 8: solo si la ventana activa es suya): los motores que miran con el
ratón la vuelven al centro en cada vuelta y miden lo que se ha movido.
`ClipCursor` la deja en su recuadro; `ShowCursor(FALSE)` la esconde mientras su
ventana está delante (182, 10). Con una ventana a pantalla completa (DirectDraw
o OpenGL con `ChangeDisplaySettings`), para el programa la pantalla es la de su
modo: `GetCursorPos`, `SetCursorPos`, los `WM_MOUSEMOVE`, `GetSystemMetrics`,
`GetClientRect` y `GetWindowRect` van en 640 x 480 (o lo que sea) aunque se vea
agrandada en el centro. DirectInput toma lo que se ha movido el ratón de verdad
(182, 9: sin topar con el borde ni perder puntos al pasar al modo).
`QueryPerformanceCounter` da microsegundos (1 MHz) con los tics del núcleo y,
entre tic y tic, el TSC (con su ritmo medido en los tics de antes): no se va
aunque el TSC no corra como el reloj (QEMU, el ahorro de energía), y
`timeGetTime` sale de él. `LoadLibrary("valve\\cl_dlls\\client.dll")`: desde la
carpeta de trabajo y, si no está, desde la del `.EXE`; una DLL sin `.reloc`
(pero sin la marca de quitados) se pone donde quepa.

**UDP** (`red.c`): `bind` abre ya el puerto (un servidor recibe desde que lo
pide), `recvfrom` con bloqueo espera lo que haga falta y sin él dice
`WSAEWOULDBLOCK` al momento (RED.BIN contesta «no hay» sin esperar a la vuelta
de su reloj: `rpila.cas`), un datagrama se guarda entero con quién lo manda (para
`select` y `FIONREAD`), `WSAEADDRINUSE`, `WSAEMSGSIZE`, la difusión, y
`gethostbyname` del propio equipo da su IP sin el DNS. Mientras espera al
servicio de red, el cerrojo grande se suelta.

**El sonido** (`w32/dx/winmm.c`, `HISPA_PENTIUM`): con hilos de verdad, la
mezcla tiene su hilo (cada 10 ms): un búfer de DirectSound en bucle sigue
sonando aunque el programa pase un rato sin pedir mensajes (cargando un nivel),
y los búferes de waveOut vuelven hechos y avisan (función, evento o ventana)
como en Windows. **El CD de sonido** por MCI (`mciSendString` y
`mciSendCommand`, el «cdaudio» de los juegos: open, `set time format`
tmsf/msf/milliseconds, status —pistas, lo que dura cada una, por dónde va, el
modo, si hay disco, de qué es cada pista—, play from/to con `notify`
—`MM_MCINOTIFY` a la ventana, con lo que los juegos repiten la pista—, stop,
pause, resume, seek, close): las pistas (READ TOC) y sus muestras en crudo (READ
CD, 2352 octetos por sector) del lector (`cdrom.cas`, la llamada 134 del núcleo, la del CD de música del
Reproductor: en la rama era la 186, y al juntar la 0.8.7 se quedó una sola), a un
anillo de 4 s que suena como una voz más y que un hilo va llenando por delante.
Una pista de datos no se toca (como Windows). En QEMU no hay CD de música: allí
se prueba sin disco; con uno de verdad, falta probarlo en el lector de Carlos.

**Lo que falta** para un juego así, que se sepa: lo de C++ (si un juego lanza
excepciones de C++, acaba con «una excepción de C++ que nadie recoge»), MIDI,
Direct3D (los juegos de entonces con OpenGL o por programa no lo necesitan), y
lo que vaya diciendo `WIN32 COMPRUEBA` y `WIN32.LOG` con el juego de verdad.

## Lo que pedía Half-Life 1 (HL)

*22/11/2026, rama `win32-hl`. Carlos pasó `WIN32 COMPRUEBA` sobre su
Half-Life 1 (su copia instalada) en la 0.8.7: «faltan 2642 funciones». Casi
1.700 eran de mentira (VGUI.DLL sí estaba) y el resto, lo de abajo. Hecho y
probado con programas propios, sin el juego.*

**Las DLL, donde las busca Windows.** Un nombre sin carpeta se busca en la
carpeta del `.EXE` que arranca el programa (no en la de la DLL que lo
importa: la `valve\cl_dlls\client.dll` de un juego pide `VGUI.DLL`, que está
junto a `HL.EXE`), luego en la de trabajo, luego en la del sistema (`\WIN32`)
y luego en cada carpeta del `PATH` (`cargador.c`, `abrir_dll_desde`). Lo
mismo al cargar, con `LoadLibrary` y en `WIN32 COMPRUEBA`:

```
WIN32 COMPRUEBA C:\JUEGOS\HALFLIFE              (la carpeta del programa: la del .EXE)
WIN32 COMPRUEBA HL.EXE /CON C:\JUEGOS\HALFLIFE  (el .EXE que arranca, y todo lo de la carpeta)
WIN32 COMPRUEBA HL.EXE /MAQUINA                  (para otros programas: ver abajo)
```

Con una carpeta, cada DLL se mira desde las carpetas de arriba que tengan un
`.EXE` (la de más cerca primero: un juego dentro de `C:\JUEGOS` es de su
carpeta); con `/CON`, siempre desde la del `.EXE` que se nombra. Las que se
importan **por número** se miran también (antes salían todas como faltas).
Al final: «En total: N archivos; está todo (no falta nada).» El código de
salida es 0 si está todo, 1 si falta algo y 2 si no había nada que mirar.

**`/MAQUINA`** (para el Asistente de compatibilidad, `COMPAT.BIN`, y otros
programas): una línea por hecho, con los campos separados por un tabulador
(las rutas, en la página del sistema, como lo demás que se escribe):

| Línea | Campos |
|---|---|
| `PROGRAMA` | la carpeta del programa principal (si la hay) |
| `ARCHIVO` | ruta, tipo (`ventanas`, `consola`, `dll`, `otro` o `no-pe`), tamaño en octetos, SHA-256 (64 cifras hex) |
| `NOHAY` | ruta (no se encuentra) |
| `USA` | archivo, DLL, de dónde sale (su ruta, o `WIN32.BIN` si es de las de dentro) |
| `FALTA` | archivo, DLL, función (o `#número`) |
| `FALTADLL` | archivo, DLL, cuántas funciones pedía de ella |
| `RESUMEN` | archivo, DLL que importa, funciones que importa, cuántas faltan |
| `TOTAL` | archivos mirados, funciones que faltan, DLL que faltan (la última línea) |

**El botón «Comprobar compatibilidad».** Si un programa no puede seguir por
una función que falta (o una DLL que no está), el aviso lleva, además de
Aceptar, el botón «Comprobar compatibilidad» si en la unidad del sistema está
`\COMPAT.BIN` (o `\HISPA\COMPAT.BIN`): lanza `COMPAT.BIN /FALLO <ruta del
.EXE>`. Si no está, no sale.

**WSOCK32 y WS2_32 por número**, como los de Windows (comprobados con las
listas públicas de exportaciones de Wine, `dlls/wsock32/wsock32.spec` y
`dlls/ws2_32/ws2_32.spec`, solo como referencia de números): del 1 al 23, del
51 al 57, del 101 al 116, el 151 (`__WSAFDIsSet`) y el 500; los de WSOCK32
también del 1001 al 1142. Las dos difieren del 10 al 12 (WSOCK32: 10
`inet_addr`, 11 `inet_ntoa`, 12 `ioctlsocket`; WS2_32: 10 `ioctlsocket`, 11
`inet_addr`, 12 `inet_ntoa`). `GetProcAddress` con un número, también. Nuevas:
`WSAAsyncGetHostByName` y `...ByAddr` (de verdad: resuelve y avisa a la
ventana con su `hostent`), las otras `WSAAsync*` (avisan «no hay»),
`WSASetBlockingHook`, `getprotobynumber`, `WSARecvEx`, `inet_network`...
(`tools/elf2pe.py` importa por número con `-i DLL:nombre@N`.)

**Lo que faltaba**, todo con su prueba (`tests/juegos/hl*.c`):

- KERNEL32 (`archivos.c`, `kernel32.c`): `OpenFile` (con `OF_EXIST`,
  `OF_DELETE`, `OF_PARSE`, `OF_REOPEN`, `OF_CREATE`), `_lopen`, `_lcreat`,
  `_lread`, `_lwrite` (con 0, corta), `_llseek`, `_hread`, `_hwrite`;
  `OpenFileMappingA/W` (y `CreateFileMapping` con nombre: el mismo trozo de
  memoria, `ERROR_ALREADY_EXISTS`); `SetEnvironmentVariableW`,
  `SetVolumeLabelA/W` (`ERROR_NOT_SUPPORTED`), `GetProcessVersion` (la de la
  cabecera del `.EXE`), `FatalAppExitA/W` (el aviso, al registro, y acaba),
  `EnumSystemLocalesA/W`.
- USER32 (`user32.c`): `GetLastActivePopup`, `ExcludeUpdateRgn`,
  `WaitForInputIdle`, `ExitWindowsEx` (no: el equipo se apaga desde Inicio;
  `ERROR_PRIVILEGE_NOT_HELD` y al registro); DDE: se puede empezar y hacer
  cadenas y datos, pero conectar falla siempre limpio
  (`DMLERR_NO_CONV_ESTABLISHED`); `PackDDElParam`, `UnpackDDElParam`,
  `ReuseDDElParam`, `FreeDDElParam`.
- GDI32 (`gdi32.c`): `ScaleWindowExtEx`, `ScaleViewportExtEx` (en MM_TEXT, el
  único modo, no cambian nada, como en Windows), `Escape` y `ExtEscape`
  (`QUERYESCSUPPORT`: no), `GetBoundsRect`/`SetBoundsRect`.
- WINSPOOL.DRV (`otros.c`): `DocumentPropertiesA/W` y las demás: «no hay
  impresoras» (`ERROR_INVALID_PRINTER_NAME`).
- ADVAPI32, la seguridad (`otros.c`): como un Windows 98, sin seguridad en los
  objetos: los descriptores no tienen dueño ni DACL («todo permitido»),
  cambiarlos no hace nada y no falla; `OpenProcessToken` da
  `ERROR_CALL_NOT_IMPLEMENTED` (como en el 98), `AdjustTokenPrivileges` dice
  que sí; los SID y las ACL se hacen y se miran de verdad;
  `LookupPrivilegeValueA` con los nombres de los privilegios.
- WINMM (`w32/dx/winmm.c`, la misma de Hispa-486): **mmio** de verdad (el
  archivo va entero a la memoria al abrirlo, o es la del programa con
  `FOURCC_MEM`, y se escribe al cerrar si ha cambiado: `mmioRead`, `Write`,
  `Seek`, `Descend` con `FINDRIFF`/`FINDLIST`/`FINDCHUNK` dentro del de arriba,
  `Ascend` con el tamaño de lo escrito y el relleno, `CreateChunk`, y el
  acceso directo de `mmioGetInfo`, `SetInfo` y `Advance`); **el mezclador**
  (uno, con los altavoces —su volumen y su silencio son los generales del
  sistema, los de SONIDO.BIN: `HispaDXSonido` 4— y el sonido de onda, el de
  la mezcla del programa; los números de líneas y controles como los de
  Windows); `mciGetDeviceIDA`; `waveIn*` (no hay micrófono:
  `MMSYSERR_NODRIVER`), `midiOut*`, `midiStream*`, `midiIn*` (MIDI, aún no:
  `MMSYSERR_NODRIVER`) y `aux*` (`MMSYSERR_BADDEVICEID`).
- **WININET.DLL**, nueva (`wininet.c`): HTTP de verdad sobre el Winsock de
  WIN32.BIN (`InternetOpen`, `InternetOpenUrl` con las redirecciones,
  `InternetConnect`, `HttpOpenRequest`, `HttpSendRequest` con cuerpo,
  `HttpQueryInfo` —el código, el texto, las cabeceras, una por su nombre—,
  `InternetReadFile` con `Content-Length`, en trozos o hasta que se cierra,
  `InternetCrackUrl`, `InternetCombineUrl`...). Sin red,
  `InternetGetConnectedState` da FALSE y lo demás `ERROR_INTERNET_DISCONNECTED`;
  HTTPS y FTP, aún no («no se puede conectar», limpio).
- No hacen falta (lo dice el resumen de Carlos): `GLIDE2X.DLL` (las tarjetas
  3dfx), `LIBMYSQL.DLL` (HLTV), los servidores dedicados y los instaladores.

## Lo que pedía el Half-Life 1 «Anthology» (HL-ANTOLOGÍA)

*06/12/2026, rama `pentium-win32-hl`. Carlos pasó `WIN32 COMPRUEBA` en su Acer
One 10 sobre su «Half-Life 1 Anthology» (la versión de Steam de después de
2013, con SDL2, vgui2, tier0, vstdlib, avcodec y el steamclient con su
cargador): «faltan 648 funciones», casi todas del desinstalador (unins000),
de los servidores dedicados (hlds, hltv) y del navegador interno (libcef y
chromehtml), que no hacen falta para jugar. Lo que sí hacía falta, hecho
con la documentación pública de Win32 (nada de Wine ni de ReactOS, ni del
juego) y probado con programas propios. El criterio: cada función hace lo
que dice MSDN con lo que el sistema sabe hacer; si de verdad no se puede,
falla con el error documentado (nunca un «bien» de mentira).*

**El motor** (`hw.dll`, `sw.dll`, `swds.dll`, `vgui2.dll`, `vstdlib.dll`,
`tier0.dll`, `avcodec-53.dll`, `hl2.exe`):

- `GetProcessTimes` y `GetThreadTimes`: cuándo empezó (y acabó) y lo que ha
  corrido de verdad: **la 183, 10 del núcleo** (nueva: los tics de un hilo,
  o del proceso con sus hilos vivos; `tareas.cas`, `tics_de_proceso`). El
  núcleo no separa lo suyo de lo del programa: todo va como tiempo de usuario
  y el del núcleo es 0. Con un núcleo de antes, el del hilo que corre (la
  15, `DATO_MIS_TICS`); de otro proceso, `ERROR_ACCESS_DENIED`.
- GDI32: `GetGlyphOutlineA/W` (la letra de 8x16, agrandada como al escribir,
  en un mapa de un bit o de grises —`GGO_GRAY2/4/8_BITMAP`—, con su caja de
  verdad y sus medidas; contornos —`GGO_NATIVE`, `GGO_BEZIER`— no tiene una
  letra de puntos: `GDI_ERROR`, como Windows con las que no son TrueType; y
  solo con la matriz de identidad), `GetCharABCWidthsW`,
  `AddFontResourceExA/W` y `RemoveFontResourceExA/W` (los `.TTF` no se saben
  cargar: 0, como `AddFontResourceA`; vgui2 sigue con la letra del sistema),
  `CreateDCW`.
- KERNEL32: `FoldStringW` y la A (las cifras de otras escrituras, la zona de
  compatibilidad, las ligaduras, las letras con tilde compuestas o
  separadas; los errores de las banderas), `EncodePointer`/`DecodePointer`
  (con una llave del proceso, del pozo del azar), `DeviceIoControl` (aquí no
  se abren aparatos con `CreateFile`: `ERROR_INVALID_FUNCTION`), **`HeapWalk`**
  de verdad (la región y cada bloque del montón, usado o suelto),
  `GetModuleHandleExA/W` (por nombre o por dirección, con la cuenta de
  `LoadLibrary`), `OutputDebugStringW`, `GetThreadContext` (del hilo que
  corre, sus registros; de otro, `ERROR_NOT_SUPPORTED`: el núcleo no da los
  registros de otra tarea ni `SuspendThread` la para) y `SetThreadContext`
  (no se puede: `ERROR_NOT_SUPPORTED`).
- USER32: `CharLowerW` (y `CharUpperW` y las Buff: latín, griego, cirílico).
- **SHLWAPI.DLL**, nueva: `WIN32 COMPRUEBA` no dice cuál pedía vgui2 cuando
  falta la DLL entera, así que están las de siempre: las rutas (`PathFileExists`,
  `PathRemoveFileSpec`, `PathAppend`, `PathCombine`, `PathCanonicalize`,
  `PathMatchSpec`...), los textos (`StrStrI`, `StrCmpLogicalW`, `StrToIntEx`,
  `StrFormatByteSize`, `wnsprintf`...) y el registro (`SHGetValue`,
  `SHSetValue`, `SHDeleteKey`, `SHDeleteValue`), en A y en W. Si aún falta
  la suya, ahora `WIN32 COMPRUEBA` dirá su nombre.

**SDL2.dll:**

- La pantalla: `EnumDisplayDevicesW/A` (una tarjeta, `\\.\DISPLAY1`,
  principal y en el escritorio, con su monitor), `EnumDisplaySettingsW` y
  `...ExW` (los modos de siempre, con `DM_POSITION`; otra pantalla, no) y
  `ChangeDisplaySettingsExW`/`W` (el de siempre: el modo del juego con
  OpenGL). `GetMonitorInfoW` y `EnumDisplayMonitors`, de paso.
- **La entrada en crudo** (`user32.c`): `RegisterRawInputDevices` apunta el
  ratón (página 1, uso 2) y el teclado (1, 6); desde ahí, en cada vuelta de
  mensajes, lo que se ha movido el ratón de verdad (la 182, 9: sin topar con
  el borde; lo que SDL2 usa para el ratón relativo de los juegos), sus
  botones y las teclas llegan como `WM_INPUT` a su ventana (o a la del foco),
  y `GetRawInputData` da el `RAWINPUT` (la cabecera, `RAWMOUSE` o
  `RAWKEYBOARD`). Con `RIDEV_NOLEGACY`, los mensajes de siempre de ese
  aparato ya no llegan; con `RIDEV_INPUTSINK`, también sin ser la activa.
  `GetRegisteredRawInputDevices`, `GetRawInputDeviceList`, `DefRawInputProc`.
- `TrackMouseEvent`: `WM_MOUSELEAVE` al salir el ratón de la ventana (o al
  dejar de ser la activa) y `WM_MOUSEHOVER` con el ratón quieto encima.
- Las W: `GetPropW`/`SetPropW`/`RemovePropW`, `GetClassInfoW`/`ExW`,
  `UnregisterClassW`, `GetWindowTextLengthW`, `MapVirtualKeyW`.
  `RegisterDeviceNotificationW` (se apunta de verdad; aquí no llegan avisos
  de aparatos a un programa de Windows), `GetClipboardSequenceNumber` (cambia
  cuando cambia el portapapeles del sistema, de este programa o de otro),
  `SetWindowRgn` (las ventanas son rectángulos: quitar la región o una que
  cubre la ventana, sí; otra forma, `ERROR_NOT_SUPPORTED`).
- `GetSystemPowerStatus` (la batería que lee el servicio de ACPI, la 154),
  `FormatMessageW` (del sistema y de un texto con `%1`, `%2!d!`...),
  `DragQueryFileW`, WINMM (`waveOutGetErrorTextW`, `waveOutGetDevCapsW`).
- **IMM32.DLL**, nueva: no hay métodos de entrada (ImmGetContext da nulo;
  con un contexto hecho con `ImmCreateContext`, «no hay composición»).
- **OLEAUT32.DLL**, nueva: los BSTR y los VARIANT de verdad; se importan por
  número (2, 3, 4, 5, 6, 7, 8, 9, 10, 149 y 150, los de Windows).
- OLE32 (la de `\WIN32`, la misma de Hispa-486): `RegisterDragDrop`/
  `RevokeDragDrop` (se apuntan de verdad, con su `AddRef`/`Release`; sin
  `OleInitialize`, `E_OUTOFMEMORY` como dice MSDN; aquí nadie arrastra datos
  de OLE a un programa de Windows), `ReleaseStgMedium`, `CoSetProxyBlanket`
  (le pide al objeto su `IClientSecurity`; aquí no hay «proxies» de otros
  procesos: `E_NOINTERFACE`).

**steamclient.dll y steamclient_loader.exe:**

- `CreateProcessW`, y **`CREATE_SUSPENDED`** de verdad (también en la A): el
  núcleo lanza un programa y ya corre, así que el padre deja una «ficha»
  (`xxxxxxxx.ESP` en la carpeta del usuario, la de `WIN32.LOG`) y se la
  dice al hijo delante de sus argumentos; el `WIN32.BIN` del hijo la quita y,
  antes de cargar el `.EXE` y sus DLL, espera mientras esté. `ResumeThread`
  del hilo que da `CreateProcess` la borra. Así el cargador puede poner el
  registro antes de que empiece el juego. El hilo de `PROCESS_INFORMATION`
  es ahora uno de verdad (espera como el proceso; antes era un mutex).
  `TerminateProcess` de un hijo (la 11 con ECX = 2), `GetProcessId`.
  `CreateProcess` deja la carpeta de trabajo del padre como estaba y ya
  no cambia las «/» de los argumentos por «\» (un `/HIJO` llegaba como `\HIJO`).
- La memoria de un proceso: la propia, como `VirtualAlloc` y compañía
  (`VirtualAllocEx`, `VirtualProtectEx`, `VirtualQueryEx`,
  `ReadProcessMemory`, `WriteProcessMemory`: `ERROR_PARTIAL_COPY` si no hay
  memoria ahí); la de otro proceso, no (el núcleo no deja tocar otro
  espacio): `ERROR_ACCESS_DENIED`. `FlushInstructionCache` (en x86 no hay
  nada que hacer). La foto de los módulos del propio proceso
  (`CreateToolhelp32Snapshot` con `TH32CS_SNAPMODULE`, `Module32FirstW`...;
  de otro, `ERROR_ACCESS_DENIED`).
- **Las colas de temporizadores** (`CreateTimerQueue`,
  `CreateTimerQueueTimer`, `ChangeTimerQueueTimer`, `DeleteTimerQueueTimer`
  —sin esperar, esperando o con un evento—, `DeleteTimerQueue/Ex`; la de por
  defecto), **las esperas con aviso** (`RegisterWaitForSingleObject`,
  `UnregisterWait/Ex`) y `QueueUserWorkItem`, en `colas.c`: cada cola, su
  hilo (sus funciones, una detrás de otra); cada espera, el suyo; cada
  trabajo, uno nuevo. **Las SList** (`InterlockedPush/Pop/FlushSList`,
  `QueryDepthSList`): la cabeza de 8 octetos se cambia de una vez con
  `cmpxchg8b`, sin cerrojo.
- Lo demás de KERNEL32: `GetNumaHighestNodeNumber` y
  `GetLogicalProcessorInformation` (un núcleo, un paquete, un nodo),
  `FindFirstFileExW`, `GetDateFormatW`/`GetTimeFormatW` (con su dibujo:
  `yyyy'-'MM'-'dd`, `dddd`, `HH:mm`, `tt`..., en español),
  `SystemTimeToTzSpecificLocalTime` (con la zona y el horario de verano que
  se dan), `PeekNamedPipe` (aquí no hay tuberías: con un archivo,
  `ERROR_INVALID_FUNCTION`), `CreateFileMappingW`, `MapViewOfFileEx` (en otro
  sitio que el suyo, `ERROR_INVALID_ADDRESS`), `VerSetConditionMask` y
  `VerifyVersionInfoA/W` (somos un Windows 98: lo de después,
  `ERROR_OLD_WIN_VERSION`), `GetSystemDirectoryW`, `GetPrivateProfileStringW`,
  `FreeLibraryAndExitThread`. ADVAPI32: `SystemFunction036` (`RtlGenRandom`,
  del pozo del azar del núcleo, la 210).
- WS2_32: `getaddrinfo`/`freeaddrinfo` (y `GetAddrInfoW`/`FreeAddrInfoW`;
  IPv4: la red no habla IPv6), `inet_pton`/`inet_ntop` e `InetPtonW`/
  `InetNtopW` (IPv4 e IPv6, como texto), `WSAConnect` (sin datos de conexión
  ni calidad de servicio: TCP/IP no los tiene, `WSAEOPNOTSUPP`).
- USER32 y SHELL32: `SetProcessDPIAware` (aquí no se agranda nada: ya lo
  son), `UnregisterClassW`, `TrackMouseEvent`, `SHGetFolderPathW` (las
  carpetas de siempre en la del usuario: `APPDATA`, `APPDATA\LOCAL`...; con
  `CSIDL_FLAG_CREATE` se hacen), `CommandLineToArgvW` (con las reglas de las
  comillas y las barras de MSDN).
- DLL nuevas: **IPHLPAPI** (`GetAdaptersInfo`, `GetAdaptersAddresses` con la
  tarjeta del servicio de red: su MAC, su IP, la máscara, la puerta y el DNS;
  sin red, `ERROR_NO_DATA`; `GetBestInterface`), **XINPUT9_1_0** (y
  `XINPUT1_3`, `XINPUT1_4`: aún ningún mando por XInput,
  `ERROR_DEVICE_NOT_CONNECTED`; los mandos del sistema van por DirectInput)
  y **DWMAPI** (no hay composición de escritorio: `DwmIsCompositionEnabled`
  dice que no y lo que la necesita da `DWM_E_COMPOSITIONDISABLED`; el marco
  de una ventana es su rectángulo).

**Lo que no hace falta y lo que queda.** El desinstalador, `hlds`/`hltv` y
el navegador interno (`libcef.dll`, `chromehtml.dll`) no se han tocado. El
menú de Half-Life es de VGUI2 y no necesita el navegador; lo usan las
ventanas de HTML (el mensaje del día de un servidor). Una DLL a la que le
faltan funciones se carga igual (las que faltan tienen su trampolín): solo
si se llama a una sale el aviso «Falta la función». Si al probar sale ese
aviso con `LIBCEF.DLL`, se puede apartar `chromehtml.dll` (cambiarle el
nombre): sin ella el juego no tiene esas ventanas de HTML y sigue. Lo que
no se puede con este núcleo: tocar la memoria o los registros de **otro**
proceso (el cargador antiguo de steamclient que inyecta con
`WriteProcessMemory` y `SetThreadContext` en el hijo no funcionaría; el de
ahora pone el registro y espera a `ResumeThread`, y eso sí), las regiones
con forma, los métodos de entrada de Asia, los mandos por XInput y las
letras `.TTF`.

## Lo que pedían los instaladores «repack» (REPACK)

El instalador del Half-Life de Carlos (12/12/2026, Hispa-Pentium 0.8.25) es
un «repack»: Inno Setup con **ISDone.dll** (la DLL que extrae), la
**unarc.dll** de FreeArc y un códec **CLS-MSC.DLL**. Llegaba a la extracción
y se paraba: `GetProcAddress(SETUP.EXE, FreeArcExtract): no está` (es lo que
apunta `GetProcAddress` con un HMODULE **nulo**, que, como en Windows, es el
programa: ISDone había recibido NULL de su `LoadLibrary` de unarc.dll) y
luego saltos a 0x1 y a 0x0. Lo que había detrás (WIN32 1.8):

- **El cargador llamaba a DllMain sin protegerse.** Como Windows, ahora
  guarda EBX, ESI, EDI y EBP y vuelve a poner la pila al acabar
  (`seh_llama_dllmain`, `seh.c`). La entrada de CLS-MSC.DLL vuelve con un
  `ret` sin quitar sus 3 argumentos (o no guarda los registros): Windows lo
  aguanta; aquí la pila quedaba 12 octetos corrida, la carga de unarc.dll
  (que carga los `cls-*.dll` dentro de su DllMain) «volvía» con 0 y lo que
  seguía saltaba a los argumentos de DllMain tomados como direcciones (1 y
  0). La firma está en el registro de Carlos: EAX 1 (el TRUE de DllMain),
  EDX la base de la DLL (346C0000) y ECX su entrada (346C4584), los mismos
  que deja la prueba `DMRET` con el cargador de antes. Una excepción que se
  le escapa a una DllMain ya no sube a quien llamó a `LoadLibrary` (ISDone
  seguía en su manejador con la DLL a medias): se apunta en `WIN32.LOG`
  («la DllMain de X ha fallado: excepción ... en ...») y la carga falla con
  `ERROR_DLL_INIT_FAILED` (1114); si dice FALSE, igual (y antes se le dice
  `DLL_PROCESS_DETACH`). Las DLL que se importan al arrancar: «No se ha
  podido iniciar X (su DllMain ha fallado), que necesita Y».
- **Las vueltas de `gc_puente`.** Si una excepción saltaba por encima de una
  de nuestras funciones y se recogía más arriba (una DllMain que la recoge
  ella misma, un `try/except` de Delphi) y lo siguiente era la vuelta de
  otra de las nuestras de más arriba (la `LoadLibrary` que corría esa
  DllMain), se volvía a la dirección vieja de la que no volvió. Ahora
  `gc_vuelta` (`gc_sale`, `hilos.c`) toma la vuelta apuntada con su sitio de
  la pila y quita (soltando el cerrojo) las de llamadas que no volvieron.
- **La tabla de HANDLE era de 96.** unarc.dll pide más de 200 semáforos para
  los búferes de cada método de un `.arc` (y los «repack» encadenan
  varios): al llenarse, `CreateSemaphoreW` daba NULL y la extracción acababa
  en «failed CRC check» (-12) y «can't close file» (-6). Ahora hasta 15360
  (los HANDLE, de 0x1000 a 0xF000), en trozos de 256 que se piden al montón
  según hacen falta; si se llena, queda apuntado en `WIN32.LOG` («no quedan
  HANDLE»).
- **Lo que faltaba** (`repack.c` y en su sitio): KERNEL32 `RtlMoveMemory`,
  `RtlFillMemory`, `RtlZeroMemory` (también en NTDLL: los importan las DLL
  de Delphi), `GetConsoleTitleW`, `SetConsoleTitleW`,
  `GetProcessWorkingSetSize(Ex)`, `SetProcessWorkingSetSize`,
  `SetSearchPathMode`, `GetNativeSystemInfo`, `SearchPathW`,
  `GetTempFileNameW` (con estas dos, el compilador de Inno, `ISCC.EXE` con
  ISPP, compila dentro de Hispa-Pentium), `ExpandEnvironmentStringsW`,
  `FindResourceExW` (por idioma), `EnumResourceTypesA/W`,
  `EnumResourceNamesA/W` y `EnumResourceLanguagesA/W`; NTDLL
  `NtQueryInformationFile` (el nombre del archivo de un HANDLE —se guarda la
  ruta al abrirlo—, su tamaño, la posición...) y `NtQuerySystemInformation`
  (lo básico, la hora, el procesador y los HANDLE de archivos abiertos);
  USER32 `CharToOemW`, `OemToCharW` (y las `Buff`), `GetClipboardViewer`,
  `GetOpenClipboardWindow`, `GetProcessWindowStation`, `GetThreadDesktop` y
  `GetUserObjectInformationA/W`; ADVAPI32 `GetAce`, `GetFileSecurityW`,
  `SetFileSecurityW` y `LookupAccountSidA/W` (con los nombres de un Windows
  en español); SHELL32 `SHGetDesktopFolder` (un `IShellFolder`:
  `ParseDisplayName`, `BindToObject`, `CompareIDs`, `GetAttributesOf`,
  `GetDisplayNameOf`) y `SHGetDataFromIDListA/W`; OLEAUT32 las cuentas y
  conversiones que busca la unidad Variants de Delphi (`VarAdd`, `VarSub`,
  `VarMul`, `VarDiv`, `VarIdiv`, `VarMod`, `VarAnd`, `VarOr`, `VarXor`,
  `VarNeg`, `VarNot`, `VarCmp`, `VarI4FromStr`, `VarR4FromStr`,
  `VarR8FromStr`, `VarDateFromStr`, `VarCyFromStr`, `VarBoolFromStr`,
  `VarBstrFromCy`, `VarBstrFromDate`, `VarBstrFromBool`); MSVCRT `_lrotr`,
  `_lrotl`, `_rotr`, `_rotl` y `_wrmdir`.

**Probarlo sin el instalador de nadie.** `tests/thirdparty/fetch_repack.sh`
baja la unarc.dll de FreeArc y un `.arc` de prueba (del repositorio
SharpUnarc, MIT) e ISDone.dll 0.6 (gratuita pero **no libre**: solo para las
pruebas de aquí; nunca entra en el repositorio ni en un paquete). La parte 81
(`SOLO=repack`) lo usa si está: un instalador de Inno Setup 5.6.1 con ISDone
y unarc.dll (`tests/juegos/repack/PRUEBA.ISS`) se compila con `ISCC.EXE`
dentro de Hispa-Pentium y extrae el archivo.

### La lentitud de los «repack» y el ratón congelado (0.8.27)

Con la 0.8.26 el instalador del Half-Life de Carlos ya extraía en VirtualBox
(1 GB, un procesador), pero a un 0,2 % en 20 minutos, y el ratón se quedaba
quieto ratos cada vez más largos (4 s, 8 s, 20 s; casi un minuto al lanzar un
programa), también con 4 procesadores y 4 GB. **No era WIN32**: medido en QEMU
con KVM y el disco en la controladora IDE (la PIIX, la de VirtualBox), con un
`.arc` de FreeArc hecho aquí (`tests/juegos/repack/haz_arc_grande.py`:
rep+delta+lzma, lzma y storing) y la unarc.dll de verdad:

- **El perfil** (el EIP del procesador, por el monitor de QEMU, con el mapa de
  símbolos del núcleo): el 95 % de las muestras en `Ata.lleva_sector` y
  `Ata.trae_sector`. El disco IDE iba en PIO **palabra a palabra** (`in ax,
  dx` / `out dx, ax`), y en una máquina virtual cada palabra es una salida al
  anfitrión: unos 100 KB/s. Con la controladora SATA (AHCI, que ya iba por
  DMA) lo mismo tardaba 3 s en vez de 106.
- **El ratón**: el cerrojo de los archivos (`fat.cas`) se tenía lo que
  tardaba la orden entera. unarc.dll escribe a trozos de 8 MB, y el
  escritorio (el menú Inicio, sus iconos, lanzar un programa) esperaba
  detrás: con `LATENCIA.EXE` (otro programa que abre y lee un archivo cada
  20 ms mientras se extrae), hasta **43 s** de espera, 19 veces más de 1 s.

Lo arreglado (en el núcleo, no en WIN32): el **DMA de bus maestro** para el
IDE (`ata.cas`, READ DMA / WRITE DMA de 64 K, con vuelta a PIO si falla), `rep
insw` / `rep outsw` cuando hay que ir en PIO (también el CD ATAPI y la PC
Card), 64 K por orden en AHCI (antes 4 K), la FAT a trozos de 256 K soltando
el cerrojo entre uno y otro y, en WIN32, `ReadFile` y `WriteFile` sin el
cerrojo grande mientras trabaja el disco (los otros hilos del programa
siguen). Medido igual (KVM, IDE, 1 GB, 1 procesador):

| | 0.8.26 | 0.8.27 |
|---|---|---|
| `.arc` de 12 MB (5 MB comprimido) | 106 s (0,11 MB/s) | 1,8 s |
| `.arc` de 300 MB (128 MB comprimido) | 27 MB en 233 s (horas) | 24 s (12,5 MB/s) |
| lo mismo en SATA (AHCI) | 47 s | 20 s |
| la peor espera de otro programa por el disco | 43 s | 0,27 s |

Con 4 procesadores y 4 GB, igual (Hispa-Pentium usa uno). Sin KVM (QEMU
emulando el procesador) el de 12 MB, 9,5 s. La unarc.dll en un Windows de
verdad descomprime LZMA a unas decenas de MB/s: lo de aquí es del mismo
orden. La parte 81 lo comprueba (abajo: REPACK, 6).

**Una llamada desde la función de vuelta** (0.8.27). Midiendo la extracción
de un `.arc` con la unarc.dll de verdad, la DLL de prueba (`ISDPRUE.DLL`)
acababa, después de volver de `FreeArcExtract`, con
`EXCEPTION_ACCESS_VIOLATION en ISDPRUE.DLL+0x1588, al leer de 0x0000208c`
en un `GetTickCount`, y solo si su función de vuelta llamaba a WIN32. No era
de WIN32.BIN ni del cerrojo grande: era **de la prueba**. `j.h` declaraba
`extern FILE _iob[]` y `stdout` como `&_iob[1]`, pero `_iob` es un **dato**
de MSVCRT.DLL, y `elf2pe.py`, a todo símbolo importado tomado por su nombre,
le da la dirección de su salto (`jmp [iat]`, 8 octetos de código): `stdout`
era «el salto de `_iob` más 32», o sea, el salto de cuatro funciones más
allá, y `fflush(stdout)` lo tomaba por un `FILE` (sus banderas, los octetos
altos de la dirección del salto siguiente: según dónde se cargara la DLL,
«de lectura» —y entonces `cnt = 0; ptr = base`— o nada). Con la DLL en
0x30110000 el salto de `GetTickCount` pasaba de `FF 25 88 20 11 30 90 90` a
`FF 25 8C 20 00 00 00 00` (`jmp [0x208C]`). Lo enseñó un punto de vigilancia
en esos octetos (el gdbstub de QEMU): los escribe `fflush` de MSVCRT.DLL con
EBX = la dirección del salto. Ahora `stdout` se importa por su casilla de la
IAT (`__imp__iob`, como los programas de Visual C++) y `elf2pe.py` **no
enlaza** un dato de una DLL de `-l` tomado por su nombre (mira en qué
sección de la DLL está lo exportado: «`_iob` es un dato de MSVCRT.DLL, no
una función»). Y queda probado lo que importaba (parte 81): la función de
vuelta de `FreeArcExtract` llama a KERNEL32 y a USER32 (con el cerrojo
grande y sin él) mientras el hilo que extrae espera, como el guion de Inno
detrás de ISDone, y otra vez al volver; con la unarc.dll de verdad y con la
de mentira, que ahora trabaja como ella (un hilo que extrae y el de quien
llama diciendo los pasos, con dos sucesos).

### Los archivos de más de 2 GB (0.8.29)

Con la 0.8.27, el instalador del Half-Life de Carlos (Inno + ISDone +
unarc.dll + CLS-LOLZ.DLL, desde el CD D: de VirtualBox) llegaba al 50 % en
25 minutos y acababa con «Unable to read data! Unarc.dll returned an error
code: -6 / ERROR: file read operation failed» y, en `WIN32.LOG`,
`EXCEPCIÓN SIN MANEJADOR 0xc0000005 en UNARC.DLL+0x285a` (EDX = a742ab9eh).
Sus `.arc` miden 2.740.395 KB, 1.438.937 KB y 2.921 KB: el primero pasa de
2 GB, y **a742ab9eh = 2.806.164.382 octetos es su tamaño**. La función de
unarc que falla busca el pie del `.arc` («ArC\1» en los últimos 4 K):
`_filelengthi64`, y si mide más de 4 K, `_lseeki64(final - 4 K)` y `_read`
de 4 K a un búfer de la pila. Pero `_filelengthi64` de MSVCRT era
`return _filelength(fd)` (un `long`): 2,6 GB salían **negativos**
(-1.488.802.914), unarc tomaba el archivo por pequeño, leía «todo» (2,8 GB)
en su búfer de 4 K de la pila y fallaba. Toda la cadena iba en 32 bits con
signo:

- MSVCRT: `_lseeki64` era `_lseek(fd, (long)d, ...)` (la parte alta, tirada),
  `_filelengthi64`, `_ftelli64`, `_fseeki64`, `fgetpos`/`fsetpos` y
  `_fstati64`, igual; `_stati64` no miraba la parte alta del tamaño.
- KERNEL32: `SetFilePointer` daba error 87 con cualquier parte alta distinta
  de 0 o -1 (y no la ponía al día), `SetFilePointerEx` tiraba la alta,
  `GetFileSizeEx` no distinguía 0xFFFFFFFF de un error y `ReadFile`/`WriteFile`
  con OVERLAPPED no miraban `OffsetHigh`.
- El núcleo lleva las posiciones en 32 bits **sin signo** (hasta 0xFFFFFFEF),
  pero su llamada 19 (mover) toma el desplazamiento **con signo**: más de 2 GB
  desde el principio era «antes del principio».

Ahora (`archivos.c`, `sys.c`, `w32/msvcrt.c`): `mueve64` calcula la posición
en 64 bits desde el principio, desde donde está o desde el final, y la lleva
al núcleo con `sys_mover_a` (de 2 GB a 4 GB, en dos pasos: 2 GB - 1 desde el
principio y el resto desde ahí); `SetFilePointer` con su parte alta (y sin
ella, el desplazamiento con signo, como Windows), `SetFilePointerEx`,
`GetFileSize[Ex]` sin signo (`GetLastError` = 0 cuando 0xFFFFFFFF es un
tamaño), OVERLAPPED con `Offset`/`OffsetHigh`; en MSVCRT, `_lseeki64`,
`_telli64` (nueva), `_filelengthi64`, `_chsize_s` (nueva), `_fseeki64`,
`_ftelli64`, `fgetpos`/`fsetpos`, `_stati64`, `_fstati64` y
`_findfirsti64`/`_findnexti64` (nuevas) en 64 bits; las de 32 (`_lseek`,
`_tell`, `_filelength`, `ftell`, `fseek`) dan -1 y `EINVAL` si no cabe en un
`long`, como las de Microsoft. Más allá de lo que lleva el núcleo (4 GB menos
17 octetos), `SetFilePointer` da `INVALID_SET_FILE_POINTER` con el error 87,
sin mover. (`CopyFileA`, de paso, ya no da por buena una copia cuya lectura
ha fallado.)

**Un cerrojo por archivo** (AUDITORÍA rel-0827 [5]). Desde la 0.8.27,
`ReadFile` y `WriteFile` sueltan el cerrojo grande mientras trabaja el disco;
así, «mover y leer» de un OVERLAPPED ya no iban juntos (dos hilos con el
mismo HANDLE leían en el sitio del otro), una lectura de más de 256 K (que el
núcleo hace a trozos) se mezclaba con la de otro hilo, y otro hilo podía
cerrar el HANDLE a media lectura. Ahora cada objeto de archivo tiene su
cerrojo (`uso`, un futex sobre las llamadas 184/185): lo toman `ReadFile`,
`WriteFile`, `SetFilePointer[Ex]` y `CloseHandle`. Las de un mismo HANDLE van
de una en una; las de HANDLE distintos, a la vez.

**Lo que pedía además el registro de Carlos** (`k32mas.c`, `hilos.c`):
`IsWow64Process` (FALSE: no es un proceso de 32 bits en un Windows de 64) e
`IsWow64Process2`, `GetLargePageMinimum` (0), los cerrojos SRW
(`InitializeSRWLock`, `Acquire`/`Release`/`TryAcquireSRWLock*`), las
variables de condición (`InitializeConditionVariable`,
`SleepConditionVariableCS`/`SRW`, `Wake[All]ConditionVariable`: un contador
que sube con cada Wake; quien duerme espera mientras siga como lo vio antes
de soltar su cerrojo, así no se pierde un Wake), `InitOnceInitialize` e
`InitOnceExecuteOnce`, y las de la configuración regional por su nombre
(`LocaleNameToLCID`, `LCIDToLocaleName`, `LCMapStringEx`, `CompareStringEx`,
`GetLocaleInfoEx`, `GetUserDefaultLocaleName`, `GetSystemDefaultLocaleName`,
`IsValidLocaleName`: «es-ES» es 0C0Ah, y unos pocos más).

**Probarlo** (parte 82, `SOLO=grandes`, larga: `castel/pruebas_grandes.sh`):
`GRANDE.EXE` (`tests/juegos/grande.c`) con un archivo de 2.806.164.382
octetos (el tamaño del de Carlos) con marcas en 0, justo antes y después de
2 GB, en 2,5 GB y al final, desde el disco (FAT32), desde un CD del IDE y
desde uno de SATA; y la unarc.dll de verdad con un `.arc` de más de 2 GB
(`haz_arc_grande.py --relleno 2700`: un cuarto bloque «storing» escrito a
trozos), extraído entero desde el CD y desde el disco.

## Las pruebas

`castel/pruebas.sh`, parte 18 (`SOLO=win32 ./pruebas.sh`; también en `SOLO=32`
y `SOLO=08`): los de consola en el intérprete de órdenes; los de ventanas en el
escritorio, mirando las capturas; Naves desde Mi equipo, jugando; el ejemplo
DDRAW y FASMW si están los de otros (`tests/thirdparty/fetch_win32.sh`); y
REDPRUE contra el servidor HTTP de aquí.

(JUEGOS) La parte 33 (`SOLO=win32juegos`): los programas de `tests/juegos/`
(`nucleo32/win32/juegos.sh`: gcc -m32 -march=i586 y `tools/elf2pe.py`, con
MSVCRT.DLL; los PE son como los de MinGW): FALTA, SINDLL y `WIN32 COMPRUEBA`
(con `WIN32.LOG`), HILOS, SEH, REG (dos veces, y los `.REG` del disco con
mtools), CRT, JUEGOV en el escritorio (moviendo el ratón de QEMU: más que la
pantalla, volviendo al centro y con DirectInput), REDUDP (contra
`tests/juegos/eco_udp.py`, de cliente y de servidor por un puerto de QEMU) y
SONJ (grabando lo que suena: DirectSound 3,5 s sin un corte con 2 s sin llamar
a nada, waveOut, el CD por MCI sin disco).

(HL) También en la parte 33: HLK32 (KERNEL32, USER32, GDI32, WINSPOOL y la
seguridad de ADVAPI32), HLORD (Winsock por número), HLMM (mmio, el
mezclador y lo que no hay), HLNET (WININET sin red y contra el servidor
HTTP de aquí: un archivo grande, en trozos, una redirección), HLVEN (en el
escritorio: `GetLastActivePopup`, `ExcludeUpdateRgn`,
`WSAAsyncGetHostByName`) y el **juego de mentira** `JUEGO99` (el `.EXE` y su
`VGUI.DLL` en la raíz, las DLL del mod en `MOD\CL_DLLS` y `MOD\DLLS`
importando Winsock por número): `WIN32 COMPRUEBA` de su carpeta, con `/CON`
y con `/MAQUINA` (las sumas, comparadas con las de aquí) dice «está todo»,
y al correr carga las del mod por su ruta y la del cliente encuentra
`VGUI.DLL` junto al `.EXE`.

(HL-ANTOLOGÍA) También en la parte 33: HLAK32 (KERNEL32: los tiempos,
FoldStringW, HeapWalk, las fechas en W, la zona horaria, la versión, la foto
de los módulos, la memoria propia, `CreateProcessW` con `CREATE_SUSPENDED` y
su hijo, `TerminateProcess`, las colas de temporizadores, las esperas con
aviso, las SList con cuatro hilos...), HLASHL (SHLWAPI, IMM32, OLEAUT32 por
número, XINPUT, DWMAPI, la letra de GDI32, la pantalla en W, el portapapeles,
SHELL32, WINMM y OLE32), HLARED (con la red de QEMU: `getaddrinfo`,
`inet_pton`/`inet_ntop` con IPv6, `WSAConnect`, IPHLPAPI), HLAVEN (en el
escritorio: la ventana en Unicode, `SetWindowRgn`, **la entrada en crudo con
el ratón de QEMU moviéndose**, `TrackMouseEvent`, arrastrar y soltar de
OLE32, DWM) y el juego de mentira `HLANTO` (`tests/juegos/hlanto.py`: un
`.EXE` o una DLL por cada archivo del de Carlos —hw, sw, swds, vgui2,
vstdlib, tier0, avcodec-53, SDL2, steamclient, su cargador y `BIN\HL2.EXE`—
con lo que importaban y faltaba): `WIN32 COMPRUEBA C:\JUEGOS\HLANTO` dice
«está todo».

(ARCHIVOS GRANDES) La parte 82 (`SOLO=grandes` o `GRANDES=1`; larga, gasta
unos 6 GB de disco en `GRANDES_DIR`): lo de «Los archivos de más de 2 GB»,
arriba.

(REPACK) La parte 81 (`SOLO=repack`, `castel/pruebas_repack.sh`): REPACK
(las funciones nuevas una a una y 400 HANDLE a la vez), `REPACK /DLLMAIN`
(DMCDECL, DMRET, DMCOGE, DMFALLA y DMNO: DllMain que se portan mal),
`REPACK /ARC` con las DLL de mentira propias (`tests/juegos/repack/`:
ISDPRUE como ISDone, UNARC como la de FreeArc, con sus códecs cargados en su
DllMain y 300 semáforos; y la suma que no cuadra) y, si se han bajado, la
unarc.dll de verdad y el instalador de Inno compilado dentro. (0.8.27) Y la
velocidad: un `.arc` de 48 MB (`haz_arc_grande.py`) en un disco IDE de 400 MB
con 1 GB y un procesador, extraído con `LATENCIA.EXE` leyendo otro archivo
cada 20 ms a la vez: los archivos con su CRC, el arranque diciendo que el IDE
va por DMA, nadie esperando más de 1 s y, con KVM, al menos 4 MB/s
(`REPACK_MB`, `REPACK_MBS`).
