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
