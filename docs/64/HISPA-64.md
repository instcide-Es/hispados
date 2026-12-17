# Hispa-64 — el plan

*23/11/2026. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.*

Hispa-64 es el miembro de 64 bits de la familia Hispa-DOS: 8086 → 386 → 486 →
Pentium (gama XP, 32 bits) → **Hispa-64** (x86-64 de hoy) → Hispa-ARM. Su meta,
dicha por Carlos: **un sistema usable para una oficina de hoy en día**, en los
portátiles de ahora (UEFI, NVMe, xHCI, varios núcleos, Wi-Fi moderna), aunque
cueste un año.

Este documento es el plan: lo que se quiere, las decisiones de arquitectura con su
porqué, y las etapas, cada una con lo que se verá funcionar y cómo se prueba. Las
**etapas 0 a 9 están hechas** (secciones 6 a 15), la **12** también (sección 29: **instalar en el disco y actualizar**, junto a Windows, con dos copias del sistema que se prueban solas), y la **10** y la **11**, en su base (secciones 16 a 26: la 10 i, la última, con **el navegador para el uso diario** —los cuadros de las páginas, el selector de archivos, el menú del botón derecho, el zoom, buscar, los marcadores, el historial, las descargas, la página de inicio y la de «Sin conexión», en español—, **la WebCrypto sin OpenSSL** —sobre BearSSL y monocypher: 70 de 79 de las pruebas de Ladybird— y **pidfd**; la 10 h, con **Ladybird con ventana en el escritorio de Hispa-64** —NAVEGADOR, nuestra interfaz sobre el Hub de Ladybird: pestañas, barra de direcciones, teclado, ratón y rueda; https://hispados.es/ y https://github.com/—, mmap compartido de escribir de archivos —sqlite en modo WAL: la base de datos de Ladybird— y dos esperas perdidas: la de la prueba del eco y la de epoll_ctl; y la vuelta 2 de la auditoría: SCM_RIGHTS, SCM_CREDENTIALS, los sellos de memfd, los candados OFD, recvmsg).

---

## 1. Objetivos

1. **Hardware de hoy, con firmware de 64 bits y 4 GB o más.** UEFI de 64 bits,
   NVMe y AHCI, xHCI (USB 3), varios núcleos (también los híbridos P+E de Intel
   12.ª gen. en adelante), pantalla del GOP (aunque esté por encima de 4 GB),
   touchpads I2C-HID, Ethernet y, más tarde, Wi-Fi moderna. Sin 8254 ni PIC
   (HPET, APIC local y temporizador de ACPI).
2. **Un núcleo propio, en Castel.** Como Hispa-Pentium: el lenguaje de la casa,
   en español, compilado por los compiladores de la casa (ccastel.py, CASTEL64,
   CASTEL32). Lo que el lenguaje no sabe decir va en bloques `ensamblador`.
3. **Una capa POSIX** para traer el software de hoy sin reescribirlo: un
   navegador moderno (Ladybird o WebKit), la oficina (docx, xlsx, pdf), la
   impresión (IPP), TLS, las herramientas de siempre.
4. **Todo en español**, con los mensajes que se entienden (las excepciones del
   procesador ya se explican así desde la etapa 0).
5. **Probado en el taller de Carlos** además de en QEMU (sección 4).

Lo que **no** es objetivo: los equipos con firmware UEFI de 32 bits (Atom Bay
Trail: el Acer One 10 y la Medion S2217) ni los procesadores de 32 bits (el HP
Mini, Atom N455): se quedan con Hispa-Pentium. (Arrancar Hispa-64 desde un UEFI de
32 bits es posible —GRUB i386-efi y multiboot2, como hace Linux; el núcleo ya pasa
solo al modo largo y mira CPUID— pero tiene **prioridad baja**: quizá más adelante.)

---

## 2. Decisiones de arquitectura

### 2.1 El núcleo, en Castel 64

Castel ya genera x86-64 (castel/docs/CASTEL64.md): `nat64`, `ent64`, punteros de 8
octetos, funciones de interrupción que vuelven con `iretq`, ensamblador en línea con
r8–r15, y CASTEL64 (el compilador escrito en Castel) se compila a sí mismo hasta el
punto fijo. Para Hispa-64 hay ya un modelo propio, **`modelo hispa64`** (sección 6).

**Lo que le falta al compilador** y se hará cuando toque (cada cosa con sus
pruebas en pruebas64.sh, sin cambiar lo que sale para 16 y 32 bits):

| Falta | Para qué | Etapa |
|---|---|---|
| El **«modelo de núcleo» de direcciones** (el `-mcmodel=kernel` de gcc): el núcleo en los últimos 2 GB (`0xFFFFFFFF80000000`). Las direcciones de 32 bits con signo (`[G_x]` ya vale; `mov esi, T_3` pasa a `lea rsi, [T_3]`, en ccastel.py y Gen64; el `org` de 64 bits en ensambla.py y Montador) | el núcleo en la mitad alta | **hecho** (etapa 1; CASTEL64.md §10 bis) |
| **Llamar a C y que C llame** (System V AMD64: argumentos en RDI, RSI, RDX, RCX, R8, R9, pila alineada a 16): `externa función` con su puente | enlazar con código en C (ACPICA, musl, la oficina) | 4–7 (la etapa 2 lee ACPI sin ACPICA: sección 8) |
| **Números escritos de 64 bits** y constantes de 64 al compilar | las direcciones altas sin `nat64(x) << 32` | **hecho** (etapa 2; CASTEL64.md §10 ter: son `nat64`, sin calcular al compilar) |
| Variables **alineadas** (`alineado 4096`) | estructuras de los dispositivos | **hecho** (etapa 2, las del módulo sin valor inicial; CASTEL64.md §10 ter) |
| ~~`modelo usuario64`~~ `modelo linux64`: programas del anillo 3 con `syscall` (los de Linux corren tal cual: sección 10) | los programas de Castel en Hispa-64 | **hecho** (etapa 4) |

### 2.2 El arranque: multiboot2 de GRUB (recomendado), cargador UEFI propio más tarde

Dos caminos:

- **GRUB EFI + multiboot2** (lo que hace ya Hispa-Pentium por UEFI). GRUB
  (`BOOTX64.EFI`, hecho con `grub-mkimage` con lo que usa el menú dentro) lee el
  núcleo de la partición EFI, sale de los servicios de arranque del firmware y
  entra en el núcleo en modo protegido de 32 bits, dándole en las etiquetas de
  multiboot2 la pantalla del GOP, el mapa de memoria, la RSDP de ACPI, la línea
  de órdenes y los módulos (los archivos que se le pidan: el disco de arranque en
  memoria, más adelante).
- **Un cargador UEFI propio** (una aplicación PE32+ como HispaBIOS): más control
  (elegir el modo de pantalla, leer el EDID, guardar las tablas de UEFI que se
  quieran, quedarse con los servicios de ejecución de UEFI para la hora y las
  variables), sin GRUB por medio.

**Se recomienda multiboot2 con GRUB, ya**, por tres razones: (1) está probado en el
hardware de Carlos con Hispa-Pentium (los mismos portátiles, la misma memoria USB);
(2) el mismo núcleo arranca por UEFI de 64 bits, por la BIOS y, si algún día se
quiere, por UEFI de 32 bits; (3) es trabajo ya hecho: el esfuerzo va al núcleo.
Lo que GRUB no da (los servicios de ejecución de UEFI) se suple con ACPI y el CMOS.
El **cargador propio queda como etapa opcional** (la 13): conviene cuando haga falta
Secure Boot (con shim firmado) o los servicios de ejecución.

Detalle que importa: el núcleo se carga en 1 MB (como Hispa-Pentium). Si un equipo
tuviera ocupado ese sitio, GRUB lo dirá. Desde la etapa 1 corre en la mitad alta, y
lo único que depende de la dirección física es el arranque de 32 bits y las tablas
del núcleo (pagina64.cas): la etiqueta «relocatable» de multiboot2 (que GRUB lo cargue
donde haya sitio) pide que el arranque calcule dónde está (`call`/`pop`) y lo sume.
Se hará si algún equipo lo pide.

### 2.3 La memoria: 4 niveles de páginas y la mitad alta

| Dónde (virtual) | Qué | Desde |
|---|---|---|
| `0x0000000000000000` – `0x00007FFFFFFFFFFF` | **la mitad baja: los programas** (cada proceso la suya) | etapa 4 |
| `0xFFFF800000000000` – … | **el mapa directo**: la memoria física, tal cual, desplazada (física + `0xFFFF800000000000`); desde la etapa 1, solo la RAM, lo de ACPI y lo del cargador, sin ejecutar | etapa 0 (los 64 primeros GB, enteros); etapa 1 |
| `0xFFFFC00000000000` – … | los dispositivos, mapeados a propósito (con PAT: sin caché, o «escritura combinada» para la pantalla), cada uno en su GB | etapa 1 |
| `0xFFFFC80000000000` – … | los bloques grandes del montón (páginas propias, con una sin poner detrás) | etapa 1 |
| `0xFFFFD00000000000` – … | las pruebas de la memoria (prmem64.cas) | etapa 1 |
| `0xFFFFFFFF80000000` – `0xFFFFFFFFFFFFFFFF` | **el núcleo** (código de solo leer, datos y pila sin ejecutar, una página de guarda bajo la pila) | etapa 1 |

- **4 niveles** (PML4, PDPT, PD, PT): 48 bits de direcciones virtuales, 256 TB. La
  paginación de 5 niveles (LA57) no hace falta en portátiles.
- Páginas de 4 KB para los programas; de 2 MB y 1 GB para el mapa directo y el
  núcleo (menos tablas, menos fallos de TLB). Las de 1 GB las tiene todo procesador
  de 2010 en adelante (los del taller, todos); si no, de 2 MB.
- **NX** en los datos y la pila; **SMEP/SMAP** (que el núcleo no ejecute ni toque
  sin querer la memoria de los programas) cuando haya programas.
- La memoria física: un **mapa de bits** de marcos de 4 KB (hecho en la etapa 1: 1
  bit por marco, 32 KB por GB; con `pide_seguidos(n, alineación)` para lo que va
  seguido), y un **«buddy»** (bloques de 2^n páginas) si pedir trozos grandes
  seguidos llega a ser lento (las colas de NVMe y xHCI). El montón del núcleo, con
  casillas de tamaño fijo (32 … 2048 octetos) y, lo grande, en páginas propias.
- El núcleo deja de verse en la mitad baja cuando haya programas.

### 2.4 SMP desde el principio

Todo lo del núcleo se escribe **pensando en varios procesadores desde la etapa 1**
(aunque se arranquen en la 3): datos por procesador (con `GS` apuntando a su bloque
y `swapgs` al entrar del anillo 3), cerrojos de espera activa con orden (y sin
interrupciones mientras se tienen), contadores atómicos (`lock xadd`), y nada de
«variables globales de la tarea actual». Arrancar los demás procesadores: con la
tabla MADT de ACPI, INIT-SIPI-SIPI y un trampolín en modo real por debajo de 1 MB
(una página que se reserva del mapa de memoria). La topología, con CPUID 0xB/0x1F y,
en los híbridos, el tipo de núcleo (CPUID 0x1A: P o E).

### 2.5 El planificador

- **Hilos del núcleo y procesos** (un proceso = un espacio de direcciones + sus
  hilos). Una **cola por procesador** con prioridades (tiempo real, interactivo,
  normal, de fondo) y turnos; se roba trabajo de otra cola cuando la propia está
  vacía.
- **Expropiativo** con el temporizador del APIC local (en modo TSC-deadline si lo
  hay, calibrado con el HPET o el temporizador de ACPI: no hay 8254 en los equipos
  de ahora). Sin tic cuando el procesador está parado (`hlt` con el siguiente
  temporizador puesto: ahorra batería).
- **Híbridos**: los hilos interactivos prefieren los núcleos P; los de fondo, los E
  (Intel Thread Director más adelante, si merece).
- **Esperar sin gastar**: colas de espera y un `futex` (lo pedirán los hilos de
  POSIX).

### 2.6 Las llamadas al sistema: `syscall`/`sysret`

`syscall` es la forma rápida de x86-64 (los MSR STAR, LSTAR, FMASK; `swapgs` para
la pila del núcleo). **Los números y la forma, los de Linux x86-64** para la parte
POSIX (número en RAX; argumentos en RDI, RSI, RDX, R10, R8, R9; el error en
negativo): así la libc se porta casi sin tocarla, las herramientas de compilar
cruzado de `x86_64-linux-musl` valen tal cual y, de paso, muchos programas
estáticos de Linux correrían sin recompilar. Las llamadas propias de Hispa (la
pantalla, los sucesos de las ventanas) van en números altos, aparte. Cuidado
conocido: `sysret` con una dirección no canónica (el fallo de Intel): se comprueba
antes de volver.

### 2.7 Los ejecutables: ELF64

ELF64 (el de Linux y de casi todos): lo saca cualquier compilador de hoy, Castel lo
escribe ya a mano (`modelo linux64`) y hace falta para traer software. Al principio,
**estáticos**; luego, **dinámicos** con el cargador de musl (`ld-musl`) y bibliotecas
compartidas (las necesitará el navegador para no ocupar gigas). Los programas de
Castel (`modelo usuario64`) salen también como ELF64.

### 2.8 La capa POSIX: portar musl

**Portar musl (licencia MIT, compatible con GPL-2.0 o posterior)**, no escribir una
libc propia: musl es pequeña (~1 MB de fuentes), clara, correcta, estática y
dinámica, con hilos POSIX, y como Hispa-64 usa las llamadas de Linux (2.6), se porta
cambiando muy poco. Escribir una libc propia con la calidad que pide un navegador
son años.

El subconjunto de llamadas, por orden:

1. Archivos y carpetas: `open(at)`, `read`, `write`, `pread`, `lseek`, `close`,
   `fstat/stat`, `getdents64`, `mkdir`, `unlink`, `rename`, `dup`, `pipe`, `ioctl`
   (lo mínimo de `termios`).
2. Memoria: `mmap`, `munmap`, `mprotect`, `brk`.
3. Procesos: `fork` (copiar al escribir) o `vfork`/`posix_spawn`, `execve`, `wait4`,
   `exit_group`, `getpid`, `kill` y las señales (`rt_sigaction`, `rt_sigprocmask`,
   `rt_sigreturn`).
4. Hilos: `clone` con `CLONE_THREAD`, `futex`, `set_tid_address`, `arch_prctl`
   (FS para el TLS), `sched_yield`.
5. Tiempo: `clock_gettime` (con vDSO más tarde), `nanosleep`.
6. Esperar varias cosas: `poll`, `epoll` (lo usan los navegadores y casi todo).
7. Red: `socket`, `connect`, `bind`, `listen`, `accept`, `sendmsg`/`recvmsg`, con la
   pila TCP/IP del núcleo (etapa 9).

### 2.9 Los drivers, por prioridad

Por lo que hay en el taller y lo que pide una oficina:

1. **Pantalla del GOP** (hecha en la etapa 0) con escritura combinada (PAT).
2. **ACPI** (tablas: MADT, HPET, MCFG, FADT; y AML para apagar, la batería, las
   tapas, los botones): **portar ACPICA** (doble licencia BSD/GPLv2: compatible). Un
   intérprete de AML propio que funcione en portátiles de verdad son meses.
   **Desde la etapa 2**: las tablas las lee el núcleo él mismo (acpi64.cas, unas
   500 líneas) y ACPICA se porta cuando haga falta el AML de verdad (la batería,
   la tapa, dormir, el botón de los portátiles que lo llevan por el AML): con el
   puente con C y musl (etapas 4–7), en la 11. Ver la sección 8.
3. **APIC local, IOAPIC, HPET, temporizador de ACPI, TSC** (sin 8254 ni PIC).
4. **PCIe** con ECAM (MCFG), MSI y MSI-X; BAR de 64 bits (en 64 bits no hay que
   moverlos: se mapean donde estén, aunque sea por encima de 4 GB).
5. **NVMe** (el ThinkPad, el Monovate) y **AHCI** (el ASUS, los MacBook).
6. **xHCI** + HID (teclado, ratón) + almacenamiento masivo USB; **i8042** (teclado
   PS/2 de los portátiles); **I2C-HID** (los touchpads: el controlador I2C
   DesignWare de Intel LPSS, con lo aprendido en Hispa-Pentium).
7. **Red por cable**: Realtek RTL8111/8168 (PCIe), Intel I219 (e1000e) y el
   adaptador USB RTL8153.
8. **Sonido HDA** (Hispa-Pentium tiene uno) — los equipos con DSP (SOF) quedan para
   después.
9. **Wi-Fi moderna** (Intel AX201/AX211, Realtek 8821CE/8822CE…): es lo más caro
   (firmware cargable, 802.11ax, WPA2/WPA3); en el segundo semestre.
10. SDHCI/eMMC, lector de tarjetas, Bluetooth: después.

### 2.10 Los gráficos

**El marco del GOP**, sin cambiar de modo (la resolución que pone el firmware, que
en los portátiles es la del panel), con doble búfer en la memoria y copiando a la
pantalla solo lo que cambia, con escritura combinada. Un **compositor** sencillo
(ventanas en búferes propios, con transparencia) y el dibujo por programa con SIMD
(SSE2/AVX2, en C). Drivers de la gráfica (i915, amdgpu) para cambiar de modo y
acelerar: **no** en el primer año (son el trabajo más grande de un sistema); el
GOP basta para una oficina. Las ventanas de Hispa-Pentium (Castel, 32 bits) se
recompilan para 64 donde se pueda, y la oficina usa su `lienzo`/`ui` en C.

### 2.11 Reutilizar el C portable de Hispa-Pentium

`castel/nucleo32/oficina/comun` (Pluma, Cuentas, PDF, TTF, ZIP, XML, ortografía…)
está escrito para esto: solo cambia `so_pentium.c` por un **`so_hispa64.c`** que
pida las cosas por la capa POSIX (con `so_anfitrion.c`, el de Linux, como modelo:
casi vale tal cual). Igual con lo demás en C de Hispa-Pentium (TLS con BearSSL, el
cliente SSH, WireGuard): se compilan con el compilador cruzado `x86_64-linux-musl`
contra la musl de Hispa-64. De lo que está en Castel (los drivers xHCI, AHCI, HPET,
ACPI, PCI, la pila TCP/IP), se aprovecha **la lógica** y se adapta a 64 bits:
direcciones de 64, BAR por encima de 4 GB sin moverlos, MSI-X, varios procesadores.

### 2.12 Las aplicaciones de hoy

- **Navegador**: Ladybird (BSD-2, motor propio, en C++23) o WebKit (WPE, LGPL).
  Los dos piden lo mismo: C++ completo (libc++ o libstdc++), hilos, `mmap`,
  `epoll`, sockets, TLS, fuentes (FreeType, HarfBuzz), imágenes, ICU… Es la meta
  más dura del plan; mientras, el NetSurf con JS de Hispa-Pentium (surf-js)
  recompilado.
- **Oficina**: la de Hispa-Pentium (docx/xlsx/pdf) con `so_hispa64.c`.
- **Impresoras**: **IPP Everywhere** por la red (sin drivers: casi todas las
  impresoras de los últimos diez años), mandando PDF o PWG-raster; IPP-USB para las
  de cable.

---

## 3. Las etapas

Duraciones **honestas**, en semanas de trabajo de un agente con Carlos probando en
el taller, y contando con que en el hardware real siempre sale algo. Total hasta
«usable para una oficina» (etapa 12): **entre 12 y 15 meses**; el navegador moderno
y la Wi-Fi son lo que más puede alargarlo.

| Etapa | Qué | Duración | Acumulado |
|---|---|---|---|
| 0 | Arranque UEFI, modo largo, consola, mapa de memoria, excepciones | **hecha (23/11)** | — |
| 1 | Núcleo en la mitad alta, memoria física y virtual, montón | **hecha (23/11)** | — |
| 2 | ACPI (tablas propias), APIC, HPET, tiempo, PCIe, apagar | **hecha (23/11)** | — |
| 3 | SMP, planificador, hilos del núcleo | **hecha (23/11)** | — |
| 4 | Anillo 3, syscall/sysret, ELF64, procesos | **hecha (23/11)** | — |
| 5 | NVMe, AHCI, GPT, VFS, FAT32/exFAT | **hecha (24/11)** | — |
| 6 | xHCI, HID, i8042, I2C-HID, USB de almacenamiento; la consola y el intérprete | **hecha (24/11)** | — |
| 7 | musl, POSIX, herramientas de compilar cruzado | **hecha (24/11)** | — |
| 8 | Gráficos: compositor, ventanas, ratón, oficina | **hecha (24/11)** | — |
| 9 | Red por cable, TCP/IP, TLS; Wi-Fi en paralelo | **hecha (25/11)** (la Wi-Fi, en paralelo: 3–5 meses) | — |
| 10 | Navegador moderno (Ladybird o WebKit) | **la base, hecha (25/11)**: C++, la letra (FreeType y HarfBuzz), TCP de hoy; y lo que quedaba de la 9 (sección 16). **La base de la 10 b, hecha (25/11)**: curl 8.14.1 con BearSSL (la orden y libcurl, con «multi») e ICU 77.1 (con sus datos filtrados), readlink (sección 19). **La 10 c, hecha (26/11)**: una referencia al descriptor durante cada llamada, la causa de fondo de lo lento con varios procesadores (la TLB: la cuarentena del montón) y de los cortes del sonido, el compilador cruzado (GCC 14.3 con la libstdc++ para musl; C++ dinámico), **IPv6** (SLAAC, ND, ICMPv6, AF_INET6) y lo de la auditoría (sección 20). **La 10 d, hecha (26/11)**: los sockets de Unix (AF_UNIX, con SCM_RIGHTS y SCM_CREDENTIALS), `memfd_create` con sus sellos, un programa de C++23 que se habla con otro como los de Ladybird, el vigilante, el HPET de 32 bits y H4 y H11 de la auditoría (sección 21). **La 10 e, hecha (27/11)**: Skia m148 (la de Ladybird) con el procesador, las bibliotecas que pide Ladybird (17 en `terceros/`, con su prueba), AK, LibCore, LibFileSystem, LibThreading y LibTest de Ladybird con sus pruebas de AK (970 casos) dentro de Hispa-64, preadv y pwritev (sección 22). **La 10 f, hecha (27/11)**: Rust con nuestra musl, ICU 78.3, LibUnicode, LibURL, LibIPC, LibGfx (y LibRegex, LibCompress, LibTextCodec, LibImageDecoders, LibCrypto propia) con sus pruebas dentro de Hispa-64; el reloj del núcleo con el TSC, el vDSO, getrandom rápido y los programas de la unidad sin copiar (TestAK, de 25 s a 3 s con KVM), los cerrojos de fcntl y ARRANQUE.TXT al pararse (sección 23). **La 10 g, hecha (27/11)**: los enlaces simbólicos, 65.536 descriptores y regiones, mremap (la causa de TestURLPattern colgado), memfd con read y write, madvise de archivos, EDEADLK, flock, statfs, `__vdso_getcpu`; ensambla.py de 28 minutos a 1; MLB sin pendientes; **LibJS (8.449 pruebas) y Ladybird sin ventana dentro de Hispa-64** (texto, árbol, captura PNG, https://hispados.es/) (sección 24). **La 10 h, hecha (28/11)**: **Ladybird con ventana** (NAVEGADOR en VENTANAS: pestañas, barra de direcciones, teclado, ratón y rueda; en el menú Inicio), mmap MAP_SHARED de escribir de archivos y msync (sqlite en WAL: la base de datos y la caché de disco de Ladybird), epoll_ctl que avisa (RequestServer que no contestaba), la causa del fallo intermitente del eco (de la prueba) (sección 25). **La 10 i, hecha (28/11)**: el navegador para el uso diario (los cuadros, el selector de archivos, el botón derecho, el zoom, buscar, los marcadores, el historial, las descargas, la página de inicio y la de «Sin conexión»), la WebCrypto sin OpenSSL (BearSSL y monocypher) y pidfd (sección 26). Queda: Ed448, X448, ML-DSA y ML-KEM, vídeo | (8–12 sem.) |
| 11 | Impresión IPP, sonido HDA, energía (suspender, batería) | **la base, hecha (25/11)**: el planificador, TCP con congestión, la INTx, el tiempo de procesador y **el sonido (HD Audio, /dev/dsp)** (sección 17). **La 11 b, hecha (25/11)**: el tic estable (la calibración del APIC), **ACPICA en el núcleo** (la batería, el cable, el EC, apagar por `_S5`, el `_CRS` de los enlaces de los `_PRT`), el brillo y HWP (sección 18). **La 11 a, hecha (28/11)**: **la casa en el disco** (/casa: FAT32 con diario y comprobación, HOME=/casa, la partición CASA en la imagen), la batería en la barra con el aviso al 10 % y el apagado en orden al 3 %, la tapa, las teclas del brillo, /dev/energia, **suspender a la memoria (S3)** con los procesadores, los discos, el USB y la red otra vez, e **imprimir** (IMPRIMIR por IPP e ipps://, la orden PDF, «Imprimir» en Pluma, Cuentas y el Navegador) (sección 27). Quedan los P-states sin HWP, hibernar, los GPE y la mezcla del sonido | (en paralelo) |
| 12 | Instalar en el disco, actualizar, cuentas | **hecha (28/11)**: **INSTALAR** (en el intérprete y desde el escritorio; un disco vacío —GPT, UEFI y BIOS— o el espacio libre junto a Windows, en GPT o MBR, sin tocar lo suyo; la entrada del firmware con los servicios de UEFI; el primer usuario), **ACTUALIZAR** (el catálogo firmado con Ed25519, las descargas que siguen con Range, las dos copias del sistema: la nueva se prueba y, si no arranca, GRUB vuelve sola a la de antes; los paquetes) y la casa que crece (sección 29). Las cuentas de varios usuarios, en la etapa 13 (sección 31) | 3–4 sem. | (en paralelo) |
| 13 | Wi-Fi, varios usuarios, Secure Boot (sin shim, con clave propia); UEFI de 32 bits | **hecha (29/11)**: el Wi-Fi (Intel 7265, Atheros AR9285, Broadcom; sección 30), **varios usuarios** (sección 31), **Secure Boot** sin shim (sección 32), juntas en la 0.13.0 con la revisión de seguridad (sección 33); la 0.13.1, el parón de TCP y el vigilante de la pantalla (sección 34); la 0.13.2, la entrada de UEFI de 64 bits (el fallo de GRUB, de fondo) y lo de la revisión de seguridad que quedaba (sección 35); la 0.13.3, el cuelgue de VirtualBox con 4 procesadores (el último, sin hilos), el vigilante en el tic de todos y el latido (sección 36); la 0.14, todo lo de las ramas de estos días junto (la oficina de hoy, Archivos y Ajustes, el Terminal, Correo y Agenda, los accesorios, la multimedia, la seguridad, los juegos, el informe de los dispositivos, la estabilidad, la NVIDIA empezada y Pentium 0.8.16 dentro; sección 49). Queda: UEFI de 32 bits, el cargador propio | — |
| 14 | Driver de NVIDIA, de Turing en adelante, con `open-gpu-kernel-modules` y el firmware GSP; la RTX 3060 del PC de Albinyana de banco de pruebas (sección 20) | **empezada (30/11)**: la 14a, la sonda de solo leer (nvidia64, la llamada 620 y NVIDIAD; sección 48) | — |
| — | La multimedia (en paralelo) | **la base, hecha (30/11, rama `h64-multimedia`)**: el Mirador (fotos de hoy: WebP, AVIF y HEIC; la galería, el zoom suave, EXIF, las diapositivas), Pintura con capas y WebP, y el Reproductor (música, radio por Internet, podcasts y vídeo ligero), en el paquete «multimedia» (sección 44). Quedan el CD de música (cuando el núcleo lea ATAPI) y la pantalla completa de verdad (la de `h64-juegos`) | — |
| — | Los juegos (en paralelo) | **la base, hecha (30/11, rama `h64-juegos`)**: los mandos USB HID en el núcleo (`/dev/input/js*`, MANDOS.INI de Hispa-Pentium), SDL 2 con vídeo, sonido y mandos propios, Hispa-Nes, Hispa-System e Hispa-Spectrum, SERPIENTE, LADRILLOS, JUEGOS y «Configurar mando», en el paquete «juegos» (sección 46). Quedan los mandos XInput, OpenGL, el tic de una vez | — |
| — | Grabar CD, DVD y Blu-ray (en paralelo) | **etapas 1 a 3, hechas (11/12, rama `h64-grabar-discos`)**: el estudio de MMC-6, los lectores ATAPI por AHCI en el núcleo con las llamadas 650 a 656 (las órdenes que cambian el disco, solo con el permiso del usuario), el servicio GRABAD sin ser administrador, leer ISO 9660, Joliet y UDF, grabar una imagen de una vez (SAO/DAO) y comprobarla con SHA-256, borrar los regrabables, «Grabar disco» y la orden GRABAR (sección 78). Quedan la 4 (discos de datos de archivos; los discos en Archivos) y la 5 (Blu-ray completo, varias sesiones) | — |

Cada etapa acaba con: sus pruebas automáticas en QEMU (`castel/nucleo64/pruebas.sh`,
que llama `pruebas64.sh`), una imagen USB en
`/root/FTP/HispaDOS/Pruebas/Pendientes/<EQUIPO>/Hispa-64-etapa-N/` con su LEEME, y
lo que diga Carlos del taller.

### Etapa 0 — arrancar y decir qué hay (hecha)

Ver la sección 6.

### Etapa 1 — la memoria (hecha)

Ver la sección 7. Lo que cambió del plan al hacerla: los números escritos de 64 bits
y las variables alineadas no han hecho falta (quedan para la etapa 2); el montón son
casillas de tamaño fijo y, lo grande, páginas propias (no un «buddy»); las pruebas de
QEMU, con 128 MB, 3 GB y 8 GB (y `-cpu qemu64`, sin páginas de 1 GB, y `-cpu max`); y
se ha añadido lo que hace falta para que un fallo «se explique con el nombre de la
función»: los nombres van en un módulo del cargador (`HISPA64.SIM`).

### Etapa 2 — ACPI, interrupciones y tiempo (hecha: sección 8)

- ~~ACPICA portada~~ las tablas leídas por el núcleo (sección 8: ACPICA, en la 11);
  MADT, HPET, MCFG, FADT.
- APIC local (x2APIC si lo hay), IOAPIC, MSI; el temporizador del APIC calibrado
  con el HPET o el de ACPI (no hay 8254); TSC invariante; la hora del CMOS.
- PCIe por ECAM: la lista de dispositivos con sus BAR (también los de más de 4 GB).
- Apagar y reiniciar por ACPI (`_S5`), el botón de encendido.
- **Se verá**: la lista de PCI (con nombres), «8 procesadores (4 P + 4 E) según la
  MADT», la hora, un reloj que avanza; pulsar el botón de encendido apaga.
- **QEMU**: q35 con OVMF (HPET, IOAPIC), `-machine q35,hpet=off` (sin HPET: el de
  ACPI), `-smp 8`. **Taller**: los tres de antes y los MacBook Air (2012 y 2017:
  el firmware de Apple tiene sus cosas con ACPI).

### Etapa 3 — varios procesadores y el planificador (hecha: sección 9)

Lo que cambió del plan al hacerla: las pruebas de QEMU, con `-smp 1, 2, 4 y 8`
(no 16: el servidor tiene 4 núcleos y con el TCG de varios hilos 16 procesadores
serían 4 veces más lentos sin probar nada nuevo); «`hlt` sin tic» queda para la
etapa 11 (el tic sigue a 100 por segundo también en reposo: es el que despierta a
los dormidos y deja robar trabajo a los ociosos); y se ha añadido lo que pedía el
encargo: sucesos, semáforos y mutex, `mwait` en la tarea ociosa donde es seguro, y
que un pánico en cualquier procesador pare a todos y lo explique uno.

- Arrancar los demás procesadores; datos por procesador; cerrojos; IPI (vaciar el
  TLB de los demás).
- Hilos del núcleo, colas por procesador, prioridades, expropiación; `hlt` sin tic.
- **Se verá**: «8 procesadores en marcha», una prueba con cien hilos que cuentan a
  la vez y dan el número exacto, la carga de cada procesador en la consola.
- **QEMU**: `-smp 1, 2, 4, 16` y `-cpu max`; KVM no hay en el VPS (todo con TCG, que
  ya prueba carreras). **Taller**: el ThinkPad (híbrido) y el ASUS (4 núcleos, 8
  hilos).

### Etapa 4 — programas: anillo 3, `syscall`, ELF64 (hecha: sección 10)

Lo que cambió del plan al hacerla: **no hace falta un `modelo usuario64`**: los
programas de `modelo linux64` (ELF estáticos de Linux x86-64) corren tal cual,
porque Hispa-64 tiene las llamadas de Linux; **copiar al escribir** llega con
`fork` (etapa 7, con musl); las páginas de los programas se ponen **al tocarlas**
(menos lo que viene del archivo); el **intérprete de órdenes** en el anillo 3 pide
leer el teclado desde un programa (etapa 6): en la 4 el núcleo arranca él los
programas de la unidad en memoria y los espera. Y se ha añadido: SSE para los
programas (sus registros, guardados al cambiar), SMEP, SMAP y UMIP, PCID, y un CD
que arranca por BIOS y por UEFI.

- Espacio de direcciones por proceso, `syscall`/`sysret`, cargar ELF64 estáticos,
  las primeras llamadas (escribir, leer, salir, memoria).
- **Se verá**: programas que se arrancan y acaban; un programa que falla se explica
  y **no** tumba el sistema.
- **QEMU** y **taller**: lo mismo, con un disco en memoria (módulos de multiboot2).

### Etapa 5 — discos y archivos (hecha: sección 11)

Lo que cambió del plan al hacerla: la caché es **de bloques** (la de páginas, para
`mmap` de archivos, con musl: etapa 7); **exFAT, solo para leer** (escribirlo, en
la etapa 6, con las memorias USB); FAT12 y FAT16 no (FAT32 sí); NVMe con **una
cola por procesador** y MSI-X, AHCI con MSI, y las dos sin ellas mirando la cola;
el VFS con un solo mutex; los discos, **de solo leer salvo con `escribir`**; los
discos de 2 TB del plan son de **3 TB** (una partición más allá de 2^32 sectores),
por NVMe y por SATA; y se ha añadido arrancar un programa desde un disco.

- NVMe (colas con MSI-X), AHCI (de Hispa-Pentium), GPT, un VFS con caché de páginas,
  FAT32 y exFAT (las memorias USB y la partición EFI); leer NTFS y ext4, más tarde.
- **Se verá**: `dir` de la memoria USB y del disco interno, copiar a 1 GB/s en NVMe.
- **QEMU**: `-device nvme`, `-device ahci`, discos de 4 GB y 2 TB (GPT). **Taller**:
  ThinkPad y Monovate (NVMe), ASUS y MacBook (AHCI). **Nunca escribir en el disco
  interno de un equipo de Carlos sin su permiso**: las primeras versiones, solo leer.

### Etapa 6 — USB y la entrada (hecha: sección 12)

Lo que cambió del plan al hacerla: se ha añadido **la entrada para los programas**
(la consola como terminal, `fork`, `execve`, `wait4`, `poll` y `select`) y **el
intérprete de órdenes en el anillo 3** (ORDENES), que pedía la etapa 4; la
**escritura de exFAT y FAT12/FAT16** (de la etapa 5); el touchpad I2C-HID **sin
ACPICA** (los PNP0C50 buscados en las tablas sin interpretar el AML; ACPICA, en la
11); las memorias USB que se enchufan en marcha se ven al arrancar otra vez (los
discos en marcha, etapa 7).

- xHCI (de Hispa-Pentium, con el BAR donde esté), HID, almacenamiento masivo, i8042
  (teclado de los portátiles, con la distribución española), I2C-HID (touchpads).
- **Se verá**: el teclado del portátil y uno USB, el touchpad, un ratón USB, una
  memoria USB.
- **QEMU**: `-device qemu-xhci`, `usb-kbd`, `usb-tablet`, `usb-storage`.
  **Taller**: todos (cada uno tiene su touchpad y su teclado).

### Etapa 7 — POSIX y musl (hecha: sección 13)

Lo que cambió del plan al hacerla: **musl no se ha tenido que tocar** (las
llamadas son las de Linux: se compila tal cual, la 1.2.6 con sus parches de
seguridad, y el «compilador cruzado» es el guion `musl-gcc` de musl, en el
árbol de construcción); la herramienta de verdad es **Lua 5.5** (MIT), sin
cambiar nada (BusyBox es GPL-2.0 *solo*, que no casa con el «o posterior» de
Hispa; toybox, SQLite y `make`, más adelante); las pruebas de libc-test, en la
8; se ha añadido **AVX** (xsave) y los **ELF de posición libre** estáticos;
`mmap` de archivos **copia** lo del archivo (la caché de páginas compartida, más
adelante); los discos que se enchufan en marcha pasan a la 8.

- musl portada, las llamadas de 2.8 (1 a 6), hilos de POSIX, `epoll`; el compilador
  cruzado `x86_64-linux-musl` (gcc o clang) para hacer programas de Hispa-64 desde el
  servidor.
- **Se verá**: BusyBox (GPL-2.0) o las herramientas de toybox, Lua, SQLite, un
  `make` corriendo en Hispa-64; las pruebas de libc-test de musl.
- **QEMU**: las pruebas de libc-test. **Taller**: la misma imagen.

### Etapa 8 — gráficos, ventanas y la oficina (hecha: sección 14)

Lo que cambió del plan al hacerla: el compositor es **un programa del anillo 3**
(VENTANAS, en C con musl), no parte del núcleo: el núcleo da la pantalla
(`/dev/fb0`, con doble búfer), el teclado y el puntero (`/dev/input/event0`)
y la memoria compartida con nombre (`/dev/shm`), como Linux; el protocolo de
las ventanas es propio, por memoria compartida y futex. La oficina de
Hispa-Pentium (Pluma 2 y Cuentas 2) se compila **tal cual** con musl y
`so_hispa64.c`. Quedan para más adelante (sección 14): el lector de PDF, la transparencia de
las ventanas, el SIMD del dibujo y el touchpad en el escritorio del taller.

- Compositor, ventanas, cursor, la letra con suavizado (TTF de la oficina), el
  escritorio de Hispa; la oficina de Hispa-Pentium con `so_hispa64.c`.
- **Se verá**: Pluma abriendo un docx, Cuentas un xlsx, el lector de PDF, a la
  resolución del panel (1920×1080 en el ThinkPad).
- **QEMU**: capturas (`screendump`) comparadas en las pruebas. **Taller**: todos.

### Etapa 9 — la red (hecha: sección 15)

Lo que cambió del plan al hacerla: la pila TCP/IP es propia, en el núcleo y en
Castel 64 (la lógica de Hispa-Pentium; sin lwIP); los nombres los resuelve musl;
la red por USB (RTL8153) queda para la etapa 10, con IPv6 y la escala de
ventana de TCP; se añadieron virtio-net y la Realtek probada en QEMU con la
RTL8139C+. Ver la sección 15.


- Realtek 8111/8168, Intel I219, USB RTL8153; TCP/IP (lo de Hispa-Pentium o lwIP,
  BSD), DHCP, DNS, `socket` POSIX; TLS con BearSSL (como en Hispa-Pentium).
- **Wi-Fi en paralelo** (3–5 meses): Intel AX201/AX211 (firmware de Intel, que se
  carga como archivo aparte), WPA2-PSK primero; lo aprendido con el AR9285 y el
  Broadcom de Hispa-Pentium sirve para el 802.11 y el WPA.
- **Se verá**: descargar por HTTPS, NTP, SSH.
- **QEMU**: `-nic user,model=e1000e`, `rtl8139`, `usb-net`. **Taller**: cable en el
  ASUS (Realtek), el ThinkPad, el adaptador USB.

### Etapa 10 — el navegador moderno (la base, hecha: sección 16)

Lo hecho el 25/11 (sección 16): primero lo que dejó la 9 (la red por USB
CDC-ECM, setitimer y alarm, la hora de NTP al CMOS y /etc/localtime, las
INTx por el `_PRT`) y, de la 10, lo de abajo de todo: **C++** (la libstdc++
del sistema con musl, con un puente: `cxx.sh`), **FreeType y HarfBuzz**
(compilados con musl, la misma letra que en Linux), **TCP de hoy** (escala
de ventana, lo desordenado guardado, SACK) y los límites de un proceso (512
hilos, 256 descriptores). Queda (la «10 b», sección 16): ICU, curl, IPv6, la
libstdc++ compilada para musl y el navegador mismo. De la 10 b, la base
(sección 19): **curl** con BearSSL (la orden CURL y libcurl) e **ICU** (con
los datos de aquí, filtrados), y readlink para que ICU sepa la zona.

- C++ completo (libc++ y libunwind, o libstdc++), FreeType, HarfBuzz, ICU, curl,
  y Ladybird (o WPE WebKit) con su ventana sobre el compositor.
- **Se verá**: el correo web, ClicGest, la web del banco.
- Es la etapa con más riesgo: puede pedir más memoria, `mmap` con más formas,
  señales finas y hilos a cientos. De ahí los 8–12 semanas.

### Etapa 11 — imprimir, sonar, ahorrar (la base y el sonido, hechos: sección 17)

Lo hecho el 25/11 (sección 17): primero lo de fondo que dejó la 10 (el
fallo del planificador, los dos intermitentes de las pruebas, TCP con
NewReno y los SACK de la otra punta, la INTx del `_PRT` para los discos y
el USB, `select` de más de 64, ITIMER_VIRTUAL y PROF), lo que encontró KVM
(STAR sin el RPL 3) y, de la 11, **el sonido**: HD Audio en el núcleo y
/dev/dsp como OSS. La «11 b» (sección 18): el tic estable, ACPICA en el
núcleo (la batería, el cable, el EC, apagar por `_S5`, los enlaces de los
`_PRT`), el brillo y HWP. Quedan IPP (mDNS), suspender y los P-states sin HWP.

- IPP Everywhere (descubrir con mDNS, mandar PDF), HDA, suspender (S3 o S0ix con
  ACPICA), la batería, el brillo, HWP/P-states.

### Etapa 12 — instalar y mantener

- Instalar en el disco (al lado de Windows, con GRUB), actualizar desde
  actualiza.hispados.es, usuarios con Argon2id (como en Hispa-Pentium).

### Etapa 13 (opcional) — cargador UEFI propio

- Una aplicación PE32+ propia (como HispaBIOS) en vez de GRUB: el modo de pantalla
  elegido por el EDID, las variables de UEFI, Secure Boot con shim. Y, si se
  quisiera, arrancar desde UEFI de 32 bits.

---

## 4. El taller de Carlos

| Equipo | Para Hispa-64 | Qué prueba sobre todo |
|---|---|---|
| **ASUS GL553VD** (Intel 7.ª gen., Kaby Lake, 4 núcleos/8 hilos, gráfica Intel + NVIDIA) | **sí** | AHCI, i8042, Ethernet Realtek, el GOP con dos gráficas |
| **ThinkPad E14 Gen 5** (Intel 13.ª gen., híbrido P+E) | **sí: el de referencia** | NVMe, híbridos, I2C-HID, sin 8254, HWP, Wi-Fi Intel |
| **Monovate 14.1** (i3-1115G4, Tiger Lake, 11.ª gen.) | **sí** | el GOP y los BAR por encima de 4 GB (y aun de 64), NVMe/eMMC, sin 8254 |
| **MacBook Air 2012** (Ivy Bridge, Mac Nº3) | sí (se arranca con la tecla Opción) | el firmware de Apple, AHCI, el teclado y el trackpad por USB interno |
| **MacBook Air 2017** (Broadwell) | sí | lo mismo, AHCI por PCIe |
| **Medion S2217 / Acer One 10** (Atom Z3735F) | **no**: UEFI de 32 bits y 2 GB | se quedan con Hispa-Pentium (2.2, etapa 13) |
| **HP Mini 5103** (Atom N455) | **no**: el procesador es de 32 bits | Hispa-Pentium |
| **VirtualBox** (Carlos) | sí, con «Habilitar EFI» | lo primero que se prueba, antes del hardware |

Las imágenes, según la norma de Carlos: `Pruebas/Pendientes/<EQUIPO>/Hispa-64-etapa-N/`
con la imagen y un LEEME.TXT.

---

## 5. Cómo se prueba

- **QEMU con OVMF** (UEFI de 64 bits, `/usr/share/OVMF/OVMF_CODE_4M.fd`, sin
  instalar nada) y con `-kernel` (multiboot, para lo rápido); la salida por el
  puerto serie (en la página 437) se compara con lo esperado, y el código con el
  que acaba por el `isa-debug-exit` (el núcleo con «apagar» en la línea de
  órdenes). La pantalla se comprueba con un pantallazo (`screendump` por el monitor
  de QEMU). Ojo con lo que QEMU no tiene igual que el hardware: no hay GOP por
  encima de 4 GB, sí hay 8254 y COM1. Por eso cada etapa va también al taller.
- `castel/nucleo64/pruebas.sh` (solo, unos 8 minutos desde la etapa 5) y `SOLO=castel64 ./pruebas.sh`
  (CASTEL64 entero, que lo llama). **Los martes y jueves de 16:30 a 21:00, nada
  pesado en el servidor** (el bingo).

### Juntar cada versión de Hispa-Pentium (30/11/2026)

`castel/nucleo32/` (y `wifi/`, `acpi/`, el compilador) es **uno solo para
Pentium y para 64**: Hispa-64 no copia carpetas de Pentium, las junta con
`git merge`. La primera junta (rama `h64-junta-pentium`) trajo la principal
`hispados-0.9` con Hispa-Pentium 0.8.16 (b5e8f147) sobre la 0.13.2. Con cada
versión nueva de Pentium, cuando ya está en `hispados-0.9`:

1. Rama desde `hispa64` y `git merge <hispados-0.9>` (sin copiar nada a
   mano). Solo va en un sentido: Pentium no recibe lo de 64.
2. Los choques, entendiendo los dos lados: lo de 64 (`castel/nucleo64/`,
   `docs/64/`, los modelos `núcleo64`/`hispa64`/`linux64` de `ccastel.py` y
   del compilador, `so_hispa64.c`, `acpi/hispa64/`) queda como en `hispa64`;
   lo de Pentium, 8086, 386 y 486, como en la principal. En un archivo de los
   dos (`so.h`, `ccastel.py`, `wifi/nucleo/*`), las dos cosas. Si `hispa64`
   trajo un archivo de una rama de Pentium (los add/add de `wifi/`), se
   junta a tres bandas con esa rama como base (`git merge-file`).
   Lo que no choca también puede romper: si Pentium pide algo nuevo a la
   «máquina» de ACPI (`acpi/nucleo/nucleo.h`, las `mq_*`), va también en
   `acpi/hispa64/maquina.c` (en la primera, `mq_traza_mem` y
   `mq_traza_lee`, vacías). Si no, `acpi/hispa64/hacer.sh` no enlaza,
   `hazlos.sh` sigue sin ACPICA64.BIN y lo dice la etapa 11 b de las pruebas
   («no está ACPICA64.BIN en la unidad»): antes de la batería, compilar a mano
   `acpi/hispa64/hacer.sh`, `programas/wifi/hazwifi.sh` y
   `programas/hazventanas.sh`. Y al revés: lo que 64 cambie en lo común tiene
   que seguir compilando en Pentium (en la primera, el `iwl_modelo` del
   `Makefile`, el de `SOLO=intel`, no enlazaba sin `wifi/nucleo/sim.c`, que
   la etapa 13 sí ponía en `nucleo64/pruebas.sh`).
3. Los `.BIN` de Pentium, comparados: los de `nucleo32/sistema.sh` hechos con
   la principal y con la rama (un `$W` con `f/` e `i/` y `. sistema.sh`)
   tienen que salir iguales, salvo los que lleven código común que 64 haya
   cambiado a propósito, y esa diferencia se apunta. En la primera, 13 de
   171 distintos, todos explicados: `ACPI.BIN` (`acpi/nucleo/` preparado para
   64 bits: `uptr`, el aviso débil `nucleo_aviso`, `bateria_arranca`),
   `WIFI.BIN` (`radio_iwl.c`: la Intel 7265 de la etapa 13, que se conecta),
   `PINTURA.BIN` (el cuadro «¿Guardar los cambios?», arreglado en 64) y los
   `.PQI`, `.HPQ` y `CATALOGO.TXT` que los llevan.
4. Pruebas: `castel/nucleo64/pruebas.sh` entera (con `nice`, sin `make -j`);
   de Pentium, `SOLO=oficina`, `SOLO=paquetes` y `SOLO=consolas` de
   `castel/pruebas.sh`, y los de lo que haya salido distinto en el paso 3
   (en la primera: `acpi`, `wifi`, `intel` y `pintura`); un `SOLO` corto de
   Hispa-8086 (`h8086/prueba/prueba.sh`).
5. Las ramas de 64 que habían copiado algo de Pentium (`h64-juegos`,
   `consolas/`) lo dejan de copiar: juntan `hispa64` y su copia desaparece en
   la de la junta (si era igual, git no dice nada).

---

## 6. La etapa 0, hecha (23/11/2026)

### Qué hace

`castel/nucleo64/hispa64.cas` («modelo hispa64») y sus módulos:

| Archivo | Qué |
|---|---|
| `hispa64.cas` | el núcleo: lee lo del cargador (multiboot2 o multiboot), abre la consola, lo cuenta todo, provoca excepciones si se le pide |
| `pant64.cas` | la consola en la pantalla del GOP con la letra de Hispa (`nucleo32/letra.cas`, 8×16, página 437; 2×2 en pantallas de 1400 puntos de alto o más), 16 colores, texto guardado (sube sin leer de la pantalla) |
| `excep64.cas` | la IDT con las 32 excepciones, explicadas en español (qué es, dónde, el número de error, CR2 y el porqué en un fallo de página, los registros); la int3 se atiende y se sigue |
| `cpu64.cas` | CPUID: fabricante, nombre, familia/modelo, procesadores lógicos, páginas de 1 GB, NX, x2APIC, HWP, híbrido, bits de las direcciones físicas |
| `cifras64.cas` | escribir en hexadecimal y en KB/MB/GB |
| `imagen.sh` | el núcleo y la imagen de arranque (GPT + FAT32 con `\EFI\BOOT\BOOTX64.EFI` de GRUB y su menú) |
| `pruebas.sh`, `pantallazo.py` | las pruebas (sección 5) |

El arranque es del compilador (`ARRANQUE64['hispa64']` en ccastel.py, que
`compilador/haz_apoyo.py` copia a `compilador/32/apoyo64.cas` para el compilador en
Castel): cabeceras de multiboot (para `qemu -kernel`) y multiboot2 (pide a GRUB la
pantalla gráfica), el puerto serie, **comprueba el modo largo con CPUID** (si no lo
hay, lo dice por el puerto serie y se para; el menú de GRUB lo mira antes con
`cpuid -l`), sus **propias tablas de páginas dentro del núcleo** (PML4, una PDPT y
64 PD de páginas de 2 MB: los 64 primeros GB tal cual y otra vez en la mitad alta,
desde `0xFFFF800000000000`), el modo largo, una GDT propia y `principal()`. Lo que se
escribe va al puerto serie y a la función que el núcleo pone en `C_consola` (la
consola). Una pantalla más arriba de 64 GB (los Intel de 11.ª gen. la ponen a veces
en 256 GB) se añade con páginas de 1 GB (`alcanza`, hasta 128 TB, mirando los bits
físicos del procesador).

Lo que dice (QEMU con OVMF, 3 GB y `-cpu max`, abreviado):

```
Hispa-64 0.0.1 ─ Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
Etapa 0: el núcleo mínimo, en Castel de 64 bits.

Cargador: GRUB 2.12-1ubuntu7.3, multiboot2, con UEFI de 64 bits
Procesador: QEMU TCG CPU version 2.5+
  ...; 4 procesadores lógicos en el paquete (según CPUID)
  páginas de 1 GB: sí; NX: sí; x2APIC: no; HWP: no; híbrido (núcleos P y E): no
  direcciones físicas de 40 bits
Modo largo (64 bits): sí; paginación de 4 niveles, los 64 primeros GB tal cual
  y otra vez en la mitad alta (desde 0xFFFF800000000000): comprobada
Mapa de memoria (lo que dice el firmware):
  0x0000000000000000 - 0x000000000009FFFF  640 KB  disponible
  ...
Memoria disponible: 2,9 GB en 22 trozos; la más alta acaba en 0x140000000
Pantalla: 1280 x 800 puntos, 32 bits por punto, 5120 octetos por línea, en 0x80000000
  consola de 160 x 50 letras
ACPI: la RSDP (2.0 o más) la ha copiado el cargador; la XSDT/RSDT en 0x...
Excepciones: las 32 en la IDT, explicadas en español. Una int3 de prueba:
  Punto de parada (int3) número 1 en RIP=0x...: atendido, sigue.
Hispa-64 etapa 0: todo en orden.
```

(La raya del título es la «─» de la página 437, la que hay más parecida a la «—».)

Con `prueba=pagina` en la línea de órdenes:

```
*** Hispa-64 se ha parado: excepción 14 ***
Fallo de página (#PF): una dirección que no está en las tablas de páginas, o sin permiso
Al leer de 0x0000500000000000: la página no está (desde el núcleo).
Número de error: 0x0
RIP=0x...  CS=0x8  RFLAGS=0x16  RSP=0x...
RAX=... (los 16 registros)
El procesador queda parado. Apunte lo de arriba (o hágale una foto) y reinicie el equipo.
```

Ocupa 20 KB (más unos 490 KB que empiezan a cero: las tablas, la pila y el texto de la
consola).

### Cómo se ha probado

`castel/nucleo64/pruebas.sh` (13 pruebas con CASTEL64 y ENSAMB64, unos 35 s):

- se compila igual con ccastel.py + NASM, con ensambla.py y con CASTEL64 + ENSAMB64
  (y con CASTEL32 en corre32, en `pruebas64.sh`);
- por multiboot (QEMU `-kernel`): el saludo, el modo largo, la mitad alta
  comprobada, el mapa (255,4 MB de 256), la int3, «todo en orden» con el código 42;
- las excepciones `prueba=pagina`, `gp`, `division`, `ud`: cada una explicada;
- `prueba=alto`: con páginas de 1 GB pone 1 GB en 512 GB (una PDPT nueva) y lo lee;
  sin ellas dice que no se puede;
- un procesador sin modo largo (`-cpu qemu64,-lm`): lo dice y se para;
- por **UEFI de 64 bits (OVMF) con GRUB**: la pantalla del GOP a 32 bits, la
  consola, el mapa del firmware, la RSDP 2.0; con `-cpu max`, 4 núcleos y 3 GB
  (memoria por encima de 4 GB);
- un **pantallazo** de QEMU: la letra amarilla del título, la gris del texto y la
  verde de «todo en orden» están en la pantalla.

### Lo que la etapa 0 no hace (a propósito)

- El núcleo está aún en la mitad baja (en 1 MB): la mitad alta del núcleo pide el
  cambio del compilador de la etapa 1. El mapa directo de la mitad alta sí está.
- El mapa directo cubre los 64 primeros GB **enteros** (RAM y lo que no lo es), con
  la caché que digan los MTRR del firmware: en la etapa 1, solo la RAM, y los
  dispositivos con PAT.
- Sin TSS ni pilas IST: un doble fallo por la pila reinicia el equipo (etapa 1).
- Cuántos procesadores hay de verdad lo dirá la MADT (etapa 2): ahora es lo que dice
  CPUID del paquete.
- Sin entrada (teclado): se para con todo escrito; se apaga con el botón.

---

## 7. La etapa 1, hecha (23/11/2026): la memoria

### Qué hace

Hispa-64 0.1.0. El núcleo corre **en la mitad alta**: enlazado en
`0xFFFFFFFF80100000` (el «modelo de núcleo» de direcciones del compilador,
CASTEL64.md §10 bis), cargado en 1 MB. El arranque (de 32 bits, con las direcciones
físicas) pone unas tablas provisionales (los 64 primeros GB tal cual y en el mapa
directo, y el primer GB en `0xFFFFFFFF80000000`), pasa al modo largo y salta arriba.
Desde ahí, en Castel:

| Archivo | Qué |
|---|---|
| `gdt64.cas` | la GDT del núcleo (en la mitad alta; con los segmentos del anillo 3 que querrá `syscall`) y la **TSS con tres pilas IST**: el doble fallo (IST 1), el NMI (IST 2) y el fallo de máquina (IST 3) |
| `fisica64.cas` | **la memoria física**: un mapa de bits de marcos de 4 KB hecho con el mapa del firmware (multiboot2: el de UEFI o el de la BIOS; o el de multiboot). Solo es libre lo «disponible», y aun de eso se aparta el primer MB, el núcleo, la información del cargador, sus módulos, la pantalla y el propio mapa de bits. `pide`, `devuelve`, `pide_seguidos(n, alineación)`, `suelta_seguidos`; soltar un marco libre para el núcleo |
| `pagina64.cas` | **la memoria virtual**: `mapea` (páginas de 4 KB, 2 MB y 1 GB), `desmapea` (con `invlpg`), `traduce`, `marcas_de`; NX (EFER.NXE), WP, páginas globales, la **PAT** (1: escritura combinada; 3: sin caché); `mapea_disp` para los dispositivos. Y las tablas de verdad: el núcleo con el código de solo leer y los datos sin ejecutar, la página de guarda bajo la pila sin poner, el **mapa directo solo de la RAM** (y lo de ACPI y lo del cargador) con las páginas más grandes que se pueda, la pantalla con escritura combinada en `0xFFFFC00000000000`, y **sin la identidad de abajo**; las tablas del arranque (268 KB) vuelven a la memoria libre |
| `monton64.cas` | **el montón del núcleo**: `reserva(n)`/`libera(p)` de cualquier tamaño; casillas de 32 a 2048 octetos (en páginas del mapa directo) y, lo grande, en páginas propias en `0xFFFFC80000000000` con una sin poner detrás. Cabecera con marca y sello, 8 octetos de guarda detrás, lo liberado envenenado: se para y lo dice si se escribe de más, se libera dos veces, se libera algo que no es suyo o se escribe en un bloque liberado |
| `cerrojo.cas` | cerrojos de espera activa (con las interrupciones quitadas mientras se tienen): la memoria física, las tablas y el montón ya van con cerrojo, para la etapa 3 |
| `nombre64.cas`, `simbolos.py` | **los nombres de las funciones**: `simbolos.py` saca del mapa de NASM `HISPA64.SIM` («dirección Módulo.función»), que GRUB carga como módulo (`module2`) y QEMU con `-initrd`; una excepción o una parada dice en qué función ha pasado y **quién la ha llamado** (siguiendo los RBP; una función que se llama a sí misma se cuenta, no se repite) |
| `prmem64.cas` | las pruebas de cada arranque: páginas de 4 KB (puesta, leída, quitada y puesta en otro marco: si la TLB no se vaciase, se leería el de antes), de 2 MB y de 1 GB; las banderas del núcleo; el montón con 2.000 reservas al azar; y la larga (`prueba=monton`): 100.000, con 1.000 vivos a la vez, de 1 a 20.025 octetos, comprobando que al acabar no se ha perdido ni un marco |
| `excep64.cas` | además: las puertas del doble fallo, el NMI y el #MC con su IST; «la pila del núcleo se ha desbordado» cuando el doble fallo es por eso; las paradas del propio núcleo (`detén_ini`/`detén_fin`, código 98 en QEMU); una excepción dentro de otra (en la consola) sigue solo por el puerto serie |

Lo que dice (QEMU con OVMF y 256 MB, abreviado):

```
Memoria: 248,7 MB libres en 7 trozos (de 249,7 MB que da el firmware); 380 KB usados por el núcleo
  el núcleo, 312 KB (en 0xFFFFFFFF80100000); el mapa de los marcos, 8 KB; 15 tablas de páginas
  mapa directo (desde 0xFFFF800000000000), solo de la RAM y lo de ACPI, en páginas de 1 GB: 0; de 2 MB: 122; de 4 KB: 2011; sin ejecutar (NX: sí)
  sin la identidad de abajo: 1 MB ya no está en las tablas
  la pantalla, en 0xFFFFC00000000000, con escritura combinada (PAT)
  módulo del cargador: HISPA64.SIM, 5 KB en 0x1000: los nombres de 181 funciones (HISPA64.SIM)
El núcleo, en la mitad alta: 0xFFFFFFFF80100000 (código, de solo leer), los datos sin ejecutar desde 0xFFFFFFFF80108000
  la pila, de 0xFFFFFFFF8014E000 a 0xFFFFFFFF8015E000, con una página de guarda debajo
TSS con pilas propias (IST) para el doble fallo (0xFFFFFFFF80181D20), el NMI (...) y el fallo de máquina (...)
Páginas: de 4 KB, puesta, leída, quitada y puesta en otro marco (la TLB, al día); de 2 MB, también; de 1 GB, no (el procesador no las tiene)
  el código del núcleo, sin escribir: sí; los datos, sin ejecutar: sí; la guarda de la pila, sin poner: sí
Montón: 2000 reservas y liberaciones al azar (de 1 a 20025 octetos, 59 grandes; 64 a la vez), comprobadas; al acabar, 0 en uso y la memoria física, la de antes (el montón se queda 25 páginas)
Hispa-64 etapa 1: todo en orden.
```

Con `prueba=doble` (una función que se llama a sí misma sin fin):

```
*** Hispa-64 se ha parado: excepción 8 ***
Doble fallo (#DF): ha fallado al atender otra excepción
(Se atiende con su propia pila: la IST 1 de la TSS.)
La pila del núcleo se ha desbordado: RSP=0xFFFFFFFF8014DF68 está en la página de guarda (0xFFFFFFFF8014D000 - 0xFFFFFFFF8014DFFF),
que no está en las tablas a propósito.
En la función Hispa64.hondo+0x12
RIP=...  (los registros)
Llamada desde: Hispa64.hondo+0x32 (y 39 veces más, por lo menos)
```

Y con `prueba=dosveces`:

```
*** Hispa-64 se ha parado: el montón del núcleo está estropeado ***
En el bloque 0xFFFF800000121010: se libera dos veces
Llamada desde: Monton64.estropeado+0x50 <- Monton64.libera+0x79 <- Hispa64.provoca+0x1C7 <- Hispa64.principal+0x74F <- el arranque+0x10
```

Ocupa 40 KB (más unos 470 KB que empiezan a cero; de ellos, 268 KB de las tablas del
arranque, que se devuelven).

### Cómo se ha probado

`castel/nucleo64/pruebas.sh` (24 pruebas, 25 con CASTEL64 y ENSAMB64; unos 40 s; dentro de `SOLO=castel64
./pruebas.sh`, con CASTEL64 y ENSAMB64):

- se compila igual con ccastel.py + NASM, ensambla.py, CASTEL64 + ENSAMB64 y CASTEL32
  (corre32); el «modelo de núcleo»: ninguna etiqueta en un registro de 32 bits;
- por multiboot (QEMU `-kernel`, con `HISPA64.SIM` de módulo): con **128 MB** (126,5 MB
  libres), con **3 GB** y `-cpu max` (2,9 GB; el mapa directo y la prueba con páginas
  de 1 GB) y con **8 GB** y `qemu64` (7,9 GB; sin páginas de 1 GB, con 4.094 de 2 MB);
- `prueba=monton`: 100.000 reservas y liberaciones (3.233 grandes), sin perder nada;
- las excepciones, explicadas con el nombre de la función y quién la ha llamado:
  `pagina`, `gp`, `division`, `ud`, **`doble`** (IST 1, la pila desbordada),
  `identidad` (1 MB ya no está), `codigo` (escribir en el código: sin permiso), `nx`
  (ejecutar en el montón: sin permiso); y el **NMI** que manda el monitor de QEMU
  (IST 2);
- las paradas del montón: `corrupcion` (escribir un octeto de más) y `dosveces`;
- un procesador sin modo largo;
- por **UEFI de 64 bits (OVMF) con GRUB**: con 128 MB, con 3 GB, `-cpu max` y 4
  procesadores, y con 8 GB; el módulo `HISPA64.SIM`, la pantalla con escritura
  combinada, y un pantallazo con la consola.

### Lo que queda para la etapa 2 (y más adelante)

- Las tablas de ACPI que el firmware ponga en memoria «reservada» (no en la de ACPI)
  no están en el mapa directo: se mapearán con `mapea_disp` al leerlas (etapa 2).
- Las tablas de páginas que se quedan vacías al desmapear no se devuelven aún; la
  zona de los bloques grandes del montón no se reutiliza (avanza: hay 8 TB).
- La GDT, la TSS y sus pilas IST son de un procesador: en la etapa 3, una por cada uno
  (y la PAT, NX y WP puestos en cada uno); vaciar la TLB de los demás (IPI).
- La mitad alta de la PML4 se compartirá entre los procesos (etapa 4): conviene
  tener ya hechas sus 256 PDPT para que todos vean lo mismo.
- El compilador: los números escritos de 64 bits (2.1), el puente con C.
- El montón, sin cerrojo por procesador ni cachés por procesador (cuando haya SMP, si
  hace falta por velocidad).
- El fallo de máquina (#MC) va a su IST, pero no se lee aún lo que dicen los bancos
  (MCi_STATUS): etapa 2 o 3.

---

## 8. La etapa 2, hecha (23/11/2026): ACPI, las interrupciones, el tiempo y PCIe

### Las decisiones

- **Las tablas de ACPI, leídas por el núcleo; ACPICA, más tarde.** Lo que pide
  esta etapa son tablas fijas (MADT, FADT, HPET, MCFG): unas 500 líneas de Castel
  (acpi64.cas). ACPICA (unas 100.000 líneas de C) pide el puente con C, una capa de
  servicios del sistema (`AcpiOs*`: memoria, cerrojos, semáforos, hilos, las
  interrupciones) y, en la práctica, musl o algo parecido: lo de las etapas 3 a 7.
  Lo que sí pide AML (la batería, la tapa, dormir, el botón de los portátiles que
  lo llevan por el AML, el «_PRT» de las interrupciones de PCI) llega en la 11, con
  ACPICA. Para apagar basta con `\_S5` (un `Name` con un paquete: se busca en la
  DSDT y las SSDT sin intérprete, como hacen muchos sistemas pequeños).
- **El compilador**: los números escritos de 64 bits y `alineado` (CASTEL64.md
  §10 ter), en ccastel.py y en CASTEL (los de 16, 32 y 64 bits), con la misma
  salida. El núcleo ya los usa (el mapa directo, la base del núcleo, la PAT, el
  bloque del procesador alineado a 64). El puente con C, no: aún no hace falta.
- **Sin el 8259 ni el 8254**: el 8259 se tapa entero (con sus vectores en 0x20-0x2F,
  para que una espuria no parezca una excepción); el tic es el temporizador del
  APIC local, medido contra el HPET o, si no hay, el reloj de ACPI (el 8254, su
  canal 2, solo si no hay ninguno de los dos).
- **El IOAPIC se prueba de verdad**: el temporizador 0 del HPET (o, sin HPET, el
  8254) por una GSI, 20 veces.
- **Preparado para la etapa 3**: lo de cada procesador va en un bloque (PorCpu64,
  con GS apuntando a él: `yo()` es `mov rax, [gs:0]`): su APIC, sus tics, su GDT,
  su TSS y sus IST; el APIC local se pone con una función que llamará cada uno.
- **Con cuidado con el hardware de verdad**: antes de dejar pasar la SCI se
  apagan todos los GPE y todo lo de PM1 menos el botón (sin AML no se sabe
  atender lo demás; una SCI por nivel que nadie borra lo pararía todo), y si aun
  así llegan mil que no son el botón, se tapa.

### Qué hace

Hispa-64 0.2.0. Los módulos nuevos:

| Archivo | Qué |
|---|---|
| `acpi64.cas` | la RSDP (la de GRUB por multiboot2; por multiboot, buscada en la EBDA y en 0xE0000-0xFFFFF), la XSDT o la RSDT y cada tabla con su suma; lo «reservado» con `mapea_disp` (de 64 KB en 64 KB); la MADT (procesadores con APIC local y x2APIC, los que se pueden encender, IOAPIC, cambios de las IRQ de ISA, el NMI de LINT), la FADT (reloj de ACPI de 24 o 32 bits, SCI, SMI_CMD, PM1, GPE, el siglo del CMOS, IAPC_BOOT_ARCH, el reinicio, hardware reducido, la DSDT), HPET, MCFG; `\_S5`; pasar al modo ACPI, el botón, apagar (S5) y reiniciar |
| `reloj64.cas` | el HPET (a contar, sin sustituir al 8254) o el reloj de ACPI sumado en 64 bits: `ahora_ns()`; el canal 2 del 8254 para medir 10 ms si no hay otro; la frecuencia del TSC y si es invariante; la fecha y la hora del CMOS (BCD o no, 12 o 24 h, el siglo) |
| `apic64.cas` | el 8259 tapado; el APIC local (x2APIC si lo hay, por los MSR; si no, por su memoria sin caché): SVR, LINT0 tapada, el NMI por LINT según la MADT, los errores; su temporizador medido y a 100 por segundo (vector 0x40); los IOAPIC (todo tapado; una GSI o una IRQ de ISA a un vector, con su polaridad y su disparo); lo que se atiende: el tic, el teclado PS/2 (una cola de códigos), la SCI (el botón), la espuria, una prueba |
| `pci64.cas` | la configuración por ECAM (MCFG) o por 0xCF8; todos los buses del segmento 0; quién es cada función, su clase en español, su IRQ y sus BAR con su tamaño (de E/S, de 32 o de 64 bits, precargables; las de más de 4 GB se dejan donde están) |
| `porcpu64.cas` | el bloque de cada procesador (con GS); el del que arranca, en los datos; `nueva()` para los de la etapa 3 |
| `es64.cas` | los puertos de 8, 16 y 32 bits, los MSR, el TSC, la memoria de los dispositivos con el ancho justo, `sti`/`hlt`, a·b/c con 128 bits |

Lo que dice (QEMU con OVMF, q35, 4 procesadores; abreviado):

```
ACPI: 2.0 o más, de «BOCHS »; XSDT en 0x3F77D0E8, 7 tablas: FACP APIC HPET MCFG WAET BGRT DSDT (todas con la suma bien)
  procesadores (MADT): 4 encendidos (APIC 0, 1, 2, 3)
  APIC local en 0xFEE00000; con 8259 (se tapa)
  IOAPIC 0 en 0xFEC00000, GSI 0 a 23 (24 entradas, versión 0x20)
  IRQ de ISA cambiadas: 0 -> GSI 2; 5 -> GSI 5 por nivel, activa en alto; 9 -> GSI 9 por nivel, activa en alto; ...
  FADT: reloj de ACPI en el puerto 0x608 (24 bits), la SCI en la IRQ 9, 8042: sí, botón de encendido fijo, apagar (\_S5): SLP_TYP 0
  HPET en 0xFED00000
  MCFG: PCIe por ECAM en 0xE0000000, segmento 0, buses 0 a 255
Reloj: el HPET, a 100,0 MHz, 3 temporizadores, contador de 64 bits
  TSC: 1998 MHz; invariante: no
APIC local: en xAPIC, en 0xFEE00000, el de este procesador es el 0; versión 0x14; el 8259, tapado
  su temporizador: 630929 cuentas cada 10 ms (entre 16), medido con el HPET; el tic, 100 por segundo, al vector 0x40
Tic: 100 tics en 1 s (medido con el HPET); entre dos cambios del segundo del CMOS: 99 tics
IOAPIC: el temporizador 0 del HPET, por la GSI 16, al vector 0x3E: 20 de 20 interrupciones (cada 10 ms)
Teclado PS/2: la IRQ 1, por la GSI 1, al vector 0x31
Botón de encendido: en modo ACPI; la SCI por la GSI 9; pulsarlo apaga el equipo
PCI (PCIe, por ECAM): 6 funciones en los buses 0 a 255, 1 BAR por encima de 4 GB
  00:00.0 8086:29C0 puente: del anfitrión
  00:01.0 1234:1111 pantalla: VGA
      BAR0 0x80000000, 16,0 MB de memoria, precargable
  00:02.0 1AF4:1001 almacenamiento: SCSI, IRQ 11
      BAR4 0xC000000000, 16 KB de memoria de 64 bits (por encima de 4 GB), precargable
  00:1F.2 8086:2922 almacenamiento: SATA (AHCI), IRQ 10
  ...
Hora (CMOS): 23/11/2026 17:43:04
...
Hispa-64 etapa 2: todo en orden.
(Pulse teclas para ver sus códigos; el botón de encendido apaga el equipo.)
Reloj: 23/11/2026 17:43:10 (tics: 1234)
```

En el equipo de verdad no se para: enseña la hora cada segundo y el código de cada
tecla que se pulse, y el botón de encendido apaga el equipo por ACPI. Las entradas
nuevas del menú: «sin el temporizador del APIC» (`prueba=sintic`, por si se queda
en el tic) y «apagar el equipo por ACPI» (`prueba=acpiapagar`).

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: 33 pruebas (34 con CASTEL64 y ENSAMB64), unos 3
minutos. Las de la etapa 2:

- por multiboot con `-machine pc` (la RSDP buscada en la BIOS, ACPI 1.0, RSDT, sin
  MCFG: PCI por los puertos) y con `q35` y 4 procesadores (MCFG, ECAM, un puerto
  PCIe con un xHCI detrás: el bus 1 y su BAR de 64 bits);
- sin HPET (`-machine pc,hpet=off` y `q35,hpet=off`, con 4 procesadores): el reloj
  de ACPI, y el IOAPIC con el 8254;
- por UEFI (OVMF + GRUB): q35 con 128 MB; `-cpu max`, 4 procesadores y 3 GB (la
  MADT con 4, la BAR de 64 bits del disco virtio en 0xC000000000); q35 sin HPET; y
  `-machine pc` con 2 procesadores;
- en todas: el tic, **100 en 1 s (de 75 a 110, y de 50 por UEFI con 4 procesadores: con el servidor cargado el TCG de QEMU pierde tics; sin carga, 99 o 100) y otra vez entre dos cambios del segundo
  del CMOS** (otro reloj: no es el que lo ha medido); el IOAPIC, 20 de 20 (o 17 a
  23 con el 8254); y **la lista de PCI, la misma que da QEMU** («info pci» por su
  monitor);
- el teclado (`sendkey a`, `sendkey b` por el monitor de QEMU: 0x1E 0x9E 0x30 0xB0),
  el botón de encendido (`system_powerdown`: llega por la SCI y apaga por S5; QEMU
  acaba con 0) y `prueba=acpiapagar`.

Lo que QEMU no prueba: **x2APIC** (el TCG de QEMU 8.2 no lo tiene; el camino por
los MSR solo se probará en el taller: el ThinkPad y el Monovate lo tienen) y los
procesadores híbridos.

### Lo que queda para la etapa 3 (y más adelante)

- Arrancar los demás procesadores (INIT-SIPI-SIPI con el trampolín bajo 1 MB):
  cada uno con su bloque (`PorCpu64.nueva`), su GDT, su TSS y sus pilas IST (hoy
  las de gdt64.cas son del que arranca), su `pon_lapic()` y su tic; la PAT, NX y
  WP en cada uno; vaciar la TLB de los demás (IPI); qué núcleos son P y cuáles E
  (CPUID 0x1A en cada uno).
- El tic en modo TSC-deadline (si lo hay) y sin tic cuando no hay nada que hacer.
- MSI y MSI-X (para NVMe y xHCI, etapas 5 y 6); el `_PRT` de las interrupciones de
  PCI, con ACPICA (etapa 11); las BAR de más de 4 GB, mapeadas al usarlas.
- ACPICA (el puente con C): la batería, la tapa, dormir, el botón por el AML.
- Leer los bancos del fallo de máquina (MCi_STATUS).

---

## 9. La etapa 3, hecha (23/11/2026): varios procesadores y el planificador

### Las decisiones

- **El trampolín, en una página por debajo de 1 MB, y todo relativo a ella.**
  `trampolin.asm` (231 octetos; los ensambladores de la casa no saben de 16 bits,
  así que van como `db` en `smp64.cas` y `pruebas.sh` comprueba que son los que
  saca NASM) entra en modo real, pasa a 32 bits y a 64 con `retf` (sin saltos
  lejanos que haya que cambiar: EBX lleva su dirección), con su propia GDT, su
  pila en lo alto de la página y unas **tablas de páginas del trampolín** (en el
  núcleo, por debajo de 4 GB: la identidad de los 2 primeros MB, para el momento
  de encender la paginación, y la mitad alta copiada de las de verdad). EFER.NXE
  se pone **antes** de la paginación (las tablas del núcleo llevan NX: sin él,
  serían bits reservados). La página la da `Fisica64.pide_bajo` (disponible y sin
  pisar lo del cargador; el primer MB nunca se da a nadie).
- **De uno en uno**, INIT, 10 ms, SIPI, 200 µs, SIPI (si no ha llegado) y hasta 3
  s de espera; si no llega, otro INIT (que no se quede a medias con la página) y
  se cuenta como «no contesta». Cada uno, antes de salir del trampolín, tiene ya
  su bloque de PorCpu64, su pila (la que será la de su tarea ociosa) y las tres
  pilas IST, en la **zona de las pilas** (`0xFFFFE00000000000`: sitios de 32 KB,
  la pila arriba y 16 KB sin poner debajo: quien se desborde, falla, y Excep64 lo
  dice), y su GDT y su TSS en el montón. Como mucho 64 (MAX_CPUS); los de más se
  cuentan.
- **Una cola por procesador, con robo de trabajo** (no una sola con cerrojo). Con
  una sola cola, todos los procesadores tomarían el mismo cerrojo en cada tic y en
  cada cambio de hilo: con 8 o 16, lo que más se esperaría. Con una por
  procesador, cada uno toma de la suya, y solo el que se queda sin nada roba de la
  más larga de otro, **con `intenta()`** (sin esperar: dos que roben el uno del
  otro no se cruzan). Al despertar o crear un hilo se pone en uno en reposo (en
  los híbridos, los interactivos prefieren los P y los de fondo los E) o en el de
  menos trabajo, y se le avisa con un IPI.
- **Lo delicado, como en Linux**: el cerrojo de la cola se tiene durante el
  cambio de hilo y lo suelta el que entra (`tras_cambio`); así un hilo que está en
  una cola ya ha dejado del todo su procesador. Quien despierta a otro (con `lock
  cmpxchg` de DURMIENDO a LISTO) espera a que haya dejado su procesador (`en_cpu =
  0`) antes de ponerlo en una cola; entre ponerse a dormir y cambiar, las
  interrupciones están quitadas. A los que esperan a que acabe un hilo (`une`) los
  despierta el que entra tras él: así nadie suelta su pila mientras aún corre en
  ella (y uno normal que espera a uno de fondo no se queda dando vueltas delante).
- **Leer «lo de este procesador» desde un hilo, sin interrupciones**: entre leer
  el bloque (`yo()`) y leer de él, el tic puede quitarle el procesador al hilo y
  seguir en otro; `actual()` (el hilo que corre) lo hace con ellas quitadas. Lo
  enseñó la prueba de los 100 hilos con 8 procesadores por UEFI: un mutex creía
  que lo abría otro hilo.
- **Prioridades estrictas** (tiempo real, interactivo, normal, de fondo), turnos de
  20 ms dentro de cada una, expropiación con el tic de cada procesador o con el
  aviso de otro (V_PLAN, 0xF2) cuando despierta uno de más prioridad.
- **Vaciar la TLB de los demás**: `desmapea` quita la página de las tablas y de la
  TLB propia, suelta el cerrojo y llama a `Smp64.derriba`: un IPI al vector V_TLB
  (0xF1) y espera a que **cada** procesador en marcha diga que lo ha hecho (su
  `tlb_visto`, por número de aviso); solo después se da el marco a otro. Quien
  espera el cerrojo de los avisos atiende mientras los de los demás (no se cruzan
  dos que avisan). Regla: **no se llama a `desmapea` con un cerrojo tomado** (el
  montón ya suelta el suyo antes de quitar las páginas de un bloque grande;
  `desmapea_aquí` no avisa, para lo que nadie más ha visto).
- **Los pánicos**: el primero que se para (una excepción o una parada del núcleo)
  se queda con la parada (`lock cmpxchg`), manda un **NMI** a los demás (llega
  aunque tengan las interrupciones quitadas, dando vueltas en un cerrojo), espera
  hasta 100 ms (con el TSC) a que digan que se han parado y lo explica él solo,
  diciendo en qué procesador ha pasado. Los demás, al entrar en su NMI y ver que
  ya hay uno parándose, se quedan quietos sin escribir nada.
- **La tarea ociosa**: `hlt`, o `mwait` con la pista más honda de cpuid 5 donde es
  seguro, con la misma regla que la 0.8.9 de Hispa-Pentium «(MWAIT)»: solo Intel,
  no Atom, con MONITOR/MWAIT y sus pistas, ARAT, TSC invariante y no en una
  máquina virtual; `ocioso=hlt` lo quita y `ocioso=mwait` lo fuerza (así se prueba
  en QEMU). La despierta una interrupción (su tic o el IPI de otro): entre `sti` y
  `hlt`/`mwait` no se pierde ninguna.
- **El reloj de ACPI, con cerrojo**: se va sumando en 64 bits (`pm_suma`), así que
  dos procesadores no pueden leerlo a la vez; el HPET no lo necesita.

### Qué hace

Hispa-64 0.3.0. Los módulos nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `smp64.cas` y `trampolin.asm` | encender los de la MADT (INIT-SIPI-SIPI y el trampolín de 16 → 32 → 64 bits); en cada uno, `ap_entra`: las tablas de verdad, la PAT y las páginas globales (NX y WP, ya del trampolín), GS a su bloque, su GDT, su TSS y sus IST, la IDT, su APIC local y su tic, el tipo de núcleo (CPUID 1Ah: 0x40 de rendimiento, 0x20 eficiente) y a su tarea ociosa; `derriba` (vaciar la TLB de los demás); `para_los_demás` (el NMI de los pánicos); `lee_con_red` (leer sin pararse si la página no está: las pruebas de la TLB) |
| `hilos64.cas` | los hilos del núcleo (pila de 16 KB con guarda), el planificador (colas por procesador, robo, 4 prioridades, turnos, expropiación), `crea`, `termina`, `une`, `suéltalo` y `recoge`, `cede`, `duerme_ns`/`duerme_ms` (la lista de los dormidos, por orden), las colas de espera (`duerme_en`, `despierta_uno`, `despierta_todos`), la tarea ociosa (`hlt` o `mwait`) y lo que se cuenta (cambios, robos, el tiempo en reposo de cada uno) |
| `sinc64.cas` | sucesos (`espera`, `señala`, `rearma`), semáforos (`baja`, `sube`) y mutex (`cierra_mutex`, `abre_mutex`; abrir uno que no es suyo, o cerrar dos veces, para el núcleo y lo dice) |
| `prsmp64.cas` | las pruebas de cada arranque (abajo) y las de a mano: `prueba=panicoap`, `paradaap`, `pilahilo` |
| `cerrojo.cas` | además: `intenta`, `toma_sin`/`suelta_sin`, `suma_atómica` (`lock xadd`), `cambia_si` (`lock cmpxchg`), `pon_atómico`, `sin_ints`/`restaura` |
| `porcpu64.cas` | el bloque de cada procesador, con lo del planificador y los avisos; `cpu(n)`, `da_de_alta`; ya no importa el montón (lo usan las excepciones) |
| `gdt64.cas` | `monta(gdt, tss, ist1, ist2, ist3)`: la GDT y la TSS en cualquier sitio (las de cada procesador) |
| `pagina64.cas` | `desmapea` avisa a los demás (`desmapea_aquí`, no); la zona de las pilas (`pila_nueva`, `pila_suelta`); `prepara_este` (la PAT, CR3 y las páginas globales en otro procesador) |
| `excep64.cas` | el pánico de uno para a todos; «En el procesador N (APIC a); los otros N se han parado.»; las IST de cada procesador; los fallos de página «con red»; el desbordamiento de la pila de un hilo; quién ha llamado, también en las pilas de los hilos; `carga_idt` |
| `apic64.cas` | los IPI (`ipi`, `ipi_a_los_demás`; por el ICR del xAPIC o el MSR 830h del x2APIC) y `al_tic` (el planificador) |
| `fisica64.cas`, `reloj64.cas`, `monton64.cas` | `pide_bajo` (la página del trampolín); el cerrojo del reloj de ACPI; el montón quita las páginas de un bloque grande sin su cerrojo tomado |

Desde la etapa 3, lo que sigue en `hispa64.cas` (las pruebas a mano, el reloj y las
teclas del equipo de verdad) corre en el hilo «principal», que puede ir en
cualquier procesador; la línea del reloj dice además lo ocupado que está cada uno.
Las entradas nuevas del menú: «con un solo procesador» (`sinsmp`), «la tarea ociosa
con hlt» (`ocioso=hlt`) y «prueba de un fallo en otro procesador»
(`prueba=panicoap`).

Lo que dice (QEMU, q35, multiboot, 4 procesadores; abreviado):

```
Procesadores: 4 en marcha (APIC 0, 1, 2, 3)
  con INIT-SIPI-SIPI y el trampolín en 0x9E000 (16, 32 y 64 bits); cada uno con su GDT, su TSS y sus pilas IST, la PAT, NX y WP, su APIC local y su tic
Planificador: una cola por procesador, con robo de trabajo; 4 prioridades; turnos de 20 ms; la tarea ociosa, con hlt (sin MONITOR/MWAIT)
Hilos: 100 hilos que suman 1, 10000 veces cada uno, a la vez: con un cerrojo, 1000000 (exacto); con «lock xadd», 1000000; con un mutex (500 cada uno), 50000 (exacto); en 657 ms
  sin cerrojo (a propósito): 992798: se pierden sumas, porque corren a la vez de verdad
  al acabar, sus pilas y sus bloques, devueltos (pilas en uso: 13, las de antes)
Reparto: el trabajo de los sumadores, por procesador: 0: 26 % 1: 25 % 2: 25 % 3: 24 % (todos han trabajado)
  robos de trabajo: 55; expropiaciones: 0
Dormir: 8 hilos, de 20 a 160 ms, dos veces: ninguno antes de tiempo (0); el que más se pasa, 7,8 ms (el tic es de 10 ms); el principal, 100 ms: 106,4 ms
Suceso: 20 hilos lo esperan; antes de señalarlo, despiertos 0; después, 20
Semáforos: 4 productores y 4 consumidores, 10000 cosas por un búfer de 16: la suma, 50005000 (exacta)
Prioridades: en el procesador 3, uno normal y tres de fondo, sin parar, 300 ms: el normal hace el 100 % del trabajo
  y uno interactivo que duerme 10 ms, 10 veces, en ese mismo procesador: se pasa de media 1,7 ms (pasa por delante: 11 expropiaciones)
TLB de los demás: una página puesta en el procesador 0 y leída en el 3: lee 0x1111
  quitada sin avisar y puesta en otro marco (con 0x2222): el 3 aún lee 0x1111 (el de antes: su TLB no se ha vaciado)
  y, ya con el marco nuevo en su TLB (lee 0x2222), quitada con aviso (desmapea: 1 aviso por IPI): al 3 le falla la lectura (fallo de página en 0xFFFFD00100000000, con red), como debe
Carga (ocupado): 0: 90 % 1: 89 % 2: 89 % 3: 94 %
...
Hispa-64 etapa 3: todo en orden.
```

En un híbrido sale además una línea «híbrido: N de rendimiento (P: APIC ...) y M
eficientes (E: APIC ...)» (cada hilo de un núcleo P cuenta como uno). Con `prueba=panicoap` (un fallo de página en un hilo
fijo en el último procesador):

```
*** Hispa-64 se ha parado: excepción 14 ***
Fallo de página (#PF): una dirección que no está en las tablas de páginas, o sin permiso
En el procesador 3 (APIC 3); los otros 3 se han parado.
Al leer de 0x0000500000000000: la página no está (desde el núcleo).
En la función PrSmp64.pánico+0x20
...
Llamada desde: Hilos64.llama1+0xC <- Hilos64.arranque_hilo+0x31
```

El núcleo ocupa 88 KB.

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: 44 pruebas (45 con CASTEL64 y ENSAMB64), unos 4
minutos (dentro de `SOLO=castel64 ./pruebas.sh`, unos 7). Las de la etapa 3:

- los 231 octetos del trampolín de `smp64.cas` son los que saca NASM de
  `trampolin.asm`;
- las de cada arranque (`prsmp64.cas`, comprobadas línea a línea por `e3_bien`)
  con **1, 2, 4 y 8 procesadores**: por multiboot con 1 (`pc`), 2 (`-machine pc
  -smp 2`), 4 (q35; y sin HPET, con `pc` y con q35: el reloj de ACPI, con su
  cerrojo, en los cuatro) y 8 (`-cpu max`); por UEFI (OVMF + GRUB) con 1, 2
  (`pc`), 4 (`-cpu max`, 3 GB; y q35 sin HPET) y 8 (`-cpu max`, 8 GB). En todas:
  - **cien hilos que suman** 10.000 veces cada uno: con un cerrojo, **1.000.000
    exacto**; con `lock xadd`, 1.000.000; con un mutex (500 cada uno), **50.000
    exacto**; de 260 ms (1 procesador) a 1,1-1,6 s (8, con el TCG en los 4 núcleos
    del servidor); sin cerrojo, a propósito, se pierden entre 1.000 y 8.000 sumas
    con 2 o más (corren a la vez de verdad); al acabar, las pilas y los bloques de
    los hilos, devueltos;
  - **el reparto**: todos los procesadores trabajan (con 4, del 23 al 28 % cada
    uno; con 8, del 10 al 16 %), con entre 23 y 490 robos de trabajo;
  - **dormir**: 8 hilos de 20 a 160 ms, dos veces: ninguno antes de tiempo; el que
    más se pasa, de 1,6 a 12 ms (el tic es de 10 ms; la prueba admite 50);
  - el **suceso** (20 esperan; ninguno antes, los 20 después) y los **semáforos**
    (4 productores y 4 consumidores, 10.000 cosas por un búfer de 16: la suma,
    50.005.000, exacta);
  - **las prioridades**: en un procesador, uno normal y tres de fondo sin parar:
    el normal hace el 100 % (la prueba pide 90); uno interactivo que duerme 10
    ms, 10 veces, ahí mismo, les pasa por delante (11 expropiaciones; se pasa de
    media de 1,7 a 7 ms; la prueba admite 25);
  - **la TLB de los demás** (con 2 o más): la página puesta en el 0 se lee en el
    último; quitada **sin avisar** y puesta en otro marco, el último **aún lee el
    valor de antes** (su TLB: el TCG de QEMU la tiene como el hardware); con el
    marco nuevo en su TLB, quitada **con aviso** (`desmapea`: 1 IPI), **le falla
    la lectura** (fallo de página, con red);
- `ocioso=mwait` con `-cpu max` y 4 procesadores (la tarea ociosa con
  `monitor`/`mwait`: todo igual); `sinsmp` con 4 en la MADT (solo el que arranca);
- **los pánicos en otro procesador**, que se explican una sola vez: `panicoap` con
  4 («En el procesador 3 (APIC 3); los otros 3 se han parado.», el fallo de página
  y quién ha llamado: el hilo), `paradaap` con 2 (abrir un mutex ajeno: «el otro
  se ha parado»), `pilahilo` con 2 (el doble fallo en la IST 1 del procesador 1:
  «La pila de un hilo ... se ha desbordado»), y el **NMI del monitor de QEMU con 4
  procesadores** (llega a todos: uno lo explica, los otros 3 se paran);
- lo de las etapas 0, 1 y 2, igual (las pruebas de las excepciones, con
  `sinpruebas`).

Lo que QEMU no prueba: **x2APIC** (los IPI por el MSR 830h) y los **híbridos**
(CPUID 1Ah): en el taller (el ThinkPad). Y `mwait` de verdad (en QEMU es como
`hlt`). Los tics de la etapa 2 con el servidor cargado: con 4 procesadores y sin
HPET han salido 64 en 1 s (otra sesión con QEMU en marcha); se admite de 50 a 110,
como ya se hacía por UEFI con 4.

`SOLO=castel64` (CASTEL64 y ENSAMB64 sacan lo mismo que ccastel.py y NASM con los
módulos nuevos; CASTEL32 con corre32, también), `SOLO=castel32` y `SOLO=16`: 80 bien y 0 mal (7 min y medio), 73 y 0, y 145 y 0.

### Lo que queda para la etapa 4 (y más adelante)

- **Sin tic en reposo** (temporizador de una vez, o TSC-deadline, hasta el siguiente
  dormido): etapa 11 (la energía). Hoy dormir va de 10 en 10 ms (el tic).
- Esperas **con plazo** (un suceso o un semáforo con tiempo máximo) y despertar por
  señal: con los procesos (etapa 4).
- **Procesos**: un espacio de direcciones por proceso; el planificador ya cambia de
  pila, le faltará cambiar CR3 (y con PCID, sin vaciar la TLB) y que el aviso de
  vaciar la TLB vaya solo a los que tienen ese espacio en uso.
- La mitad alta de la PML4, compartida entre procesos (sus 256 PDPT hechas de
  antemano): hoy el trampolín copia las entradas que haya al encender.
- **x2APIC** y los **híbridos**, solo probados en el taller (el TCG de QEMU no los
  tiene); los MTRR de los demás procesadores se fían de lo que deja el firmware.
- El montón, con un solo cerrojo (cachés por procesador si hace falta); las
  prioridades son estrictas (sin «envejecer» a los de fondo); como mucho 64
  procesadores y 64 hilos esperando a que acabe uno.
- Las estadísticas (`robados`, `expropiaciones`) se suman sin `lock`: son para
  contar, no para decidir.

---

## 10. La etapa 4, hecha (23/11/2026): los programas (anillo 3, `syscall` y ELF64)

### Las decisiones

- **Los programas de Linux x86-64, tal cual.** Las llamadas al sistema tienen los
  números y la forma de Linux (2.6), y los ejecutables son ELF64 estáticos: un
  programa en C hecho con el gcc del servidor (`-static -nostdlib`) y uno de Castel
  de `modelo linux64` (CASTEL64.md §7) corren en Hispa-64 sin cambiar un octeto (y
  los dos corren igual en Linux). Por eso no hace falta un `modelo usuario64`.
- **`swapgs` en todas las entradas.** El núcleo lee lo de su procesador en `gs:[0]`;
  con programas, cualquier interrupción puede llegar en el anillo 3 con el GS que
  haya puesto el programa (con un `mov gs` basta: no se le puede impedir). Las
  funciones de interrupción de Castel no saben hacer `swapgs`, así que la IDT
  apunta a una entrada por vector (`entradas.cas`, 256, en ensamblador) que, si se
  viene del anillo 3, hace `swapgs` y pone debajo un **marco de `iretq` falso** que
  «vuelve» a `E64_salida` (que hace `swapgs` y el `iretq` de verdad); desde el
  núcleo, salta tal cual. El NMI, el doble fallo y el fallo de máquina (con su IST:
  pueden llegar entre un `swapgs` y un `sysret`) miran `GS_BASE` con `rdmsr`. Así
  no ha hecho falta tocar el compilador ni las funciones de interrupción que ya
  había: `Excep64.explica` reconoce el marco falso y busca el de verdad.
- **`syscall`/`sysret`**, con STAR (el núcleo en 0x08; los programas desde 0x10:
  datos 0x1B, código 0x23, como ya dejó la GDT de la etapa 1), LSTAR y SFMASK (IF,
  TF, DF, AC, NT fuera). La entrada guarda la pila del programa en el bloque del
  procesador, toma **la pila del núcleo del hilo** (la que pone el planificador al
  cambiar, igual que TSS.RSP0), arma el mismo marco que una interrupción y llama a
  `Sistema` **con las interrupciones puestas** (una llamada larga, como
  `nanosleep`, duerme el hilo y deja el procesador a otro). Vuelve con `sysret`, con
  las banderas limpiadas y la dirección comprobada (el fallo de `sysret` de Intel
  con una dirección no canónica no puede darse: un programa nunca tiene la última
  página de la mitad baja).
- **La mitad alta, la misma para todos**: sus 256 PDPT se hacen al arrancar, antes
  de encender los demás procesadores; cada PML4 de un programa copia esas 256
  entradas y el núcleo ya nunca añade una a la suya.
- **CR3 al cambiar de hilo, y el aviso de vaciar la TLB solo a quien lo tiene
  puesto.** El planificador llama a `Procesos.al_cambiar` cuando uno de los dos
  hilos es de un programa o lleva otro espacio: pone su CR3 (los hilos del núcleo,
  el del núcleo), TSS.RSP0, la pila de `syscall`, FS y el GS del programa, y sus
  registros x87/SSE. Quitar una página de un programa (`munmap`, `mprotect`,
  `brk` que mengua) avisa con un IPI **solo a los procesadores que tienen ese
  espacio puesto ahora** (`Smp64.derriba_espacio`); los demás, si vuelven a él,
  ven por la cuenta de avisos del espacio (`tlb_gen`) que su TLB no está al día.
  Con **PCID** (si lo hay), cada espacio lleva un número (1 a 63) y CR3 se carga
  sin vaciar la TLB cuando el procesador sabe que lo que tiene de ese número es de
  ese espacio (su id, que no se repite) y está al día. El TCG de QEMU no tiene
  PCID: ese camino se prueba en el taller, y por si acaso hay una entrada del menú
  «sin PCID» (`sinpcid`).
- **Comprobación estricta de los punteros de los programas**: el núcleo no toca
  nunca la mitad baja (con SMAP, si lo intentase, fallaría); cada octeto que lee o
  escribe de un programa lo busca en las tablas de **su** espacio (presente, con la
  marca de usuario y, para escribir, con permiso) o en una de sus regiones con
  permiso (y entonces pone la página), y lo toca **por el mapa directo**. Un
  puntero al núcleo, a nada, nulo, que da la vuelta o a algo de solo leer cuando
  se va a escribir da **-EFAULT** (los números de error, los de Linux).
- **Las páginas, al tocarlas.** Cada proceso tiene sus regiones (el programa, la
  pila de 8 MB, el montón de `brk`, lo de `mmap`), con sus permisos; un fallo de
  página de algo suyo que aún no está pone una página a cero y sigue. Solo lo que
  viene del archivo se copia al cargar. (Un programa de Castel lleva 16 MB de pila
  en lo que empieza a cero: solo se ponen las páginas que usa.)
- **Los fallos de los programas, explicados, y solo él cerrado**: «El programa MALO
  (proceso 13) ha intentado leer la dirección 0xFFFFFFFF80100000, y no es suya: es
  del núcleo.», con RIP y RSP, y el código con el que acaba es el de Linux (128 +
  SIGSEGV, SIGFPE, SIGILL...).
- **SSE para los programas** (los compiladores de hoy lo dan por hecho): CR0 y CR4
  con SSE, y el planificador guarda y pone los registros x87/SSE de cada programa
  (`fxsave64`/`fxrstor64`, 512 octetos por hilo). El núcleo no los usa. AVX
  (XSAVE) más adelante.
- **Un hilo por proceso** en esta etapa; los hilos de POSIX (`clone`), con musl.

### Qué hace

Hispa-64 0.4.0. Los módulos nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `entradas.cas` | las 256 entradas de la IDT (con `swapgs` y el marco falso), la de `syscall` (`E64_sistema`), `a_usuario` (el primer `iretq` al anillo 3) y lo de cada procesador para los programas (`prepara_cpu`: EFER.SCE, STAR, LSTAR, SFMASK, SMEP, SMAP, UMIP, PCID, SSE) |
| `espacios.cas` | los espacios de direcciones: la mitad alta hecha de antemano, `crea_espacio`, `mapea_u`, `quita_u`, `quita_rango`, `remarca_rango` (con el aviso a quien lo tiene puesto), `activa_espacio` (CR3, con PCID), `destruye_espacio` |
| `unidad64.cas` | la unidad en memoria: los módulos del cargador por su nombre |
| `procesos.cas` | los procesos: las regiones, los archivos abiertos, el cargador de ELF64 (PT_LOAD, lo que empieza a cero, la pila de Linux con argc, argv, envp y el vector auxiliar: AT_PHDR, AT_PHENT, AT_PHNUM, AT_PAGESZ, AT_ENTRY, AT_RANDOM, AT_PLATFORM, AT_CLKTCK...), tocar la memoria de un programa, `al_cambiar`, los fallos, salir y esperar |
| `sistema.cas` | las llamadas: read, write, open, close, lseek, mmap, mprotect, munmap, brk, ioctl (-ENOTTY), writev, sched_yield, nanosleep, getpid, exit, uname, getuid y compañía, arch_prctl (FS y GS), gettid, set_tid_address, clock_gettime, exit_group, openat; las demás, -ENOSYS (y se dicen); lo que se escribe en UTF-8 pasa a la página 437 |
| `prproc64.cas` | las pruebas de cada arranque (abajo) |
| `programas/` | los programas de prueba: `hola.c`, `memoria.c`, `cuenta.c`, `malo.c` (con `sis.h`: `syscall` directo), `holacas.cas` (Castel, `modelo linux64`), `saludo.txt`; `hazlos.sh` los hace |
| `excep64.cas` | la IDT apunta a Entradas; las excepciones del anillo 3 van a `Procesos` |
| `hilos64.cas` | lo del programa en cada hilo (su espacio, su proceso, FS, GS, los registros SSE), `crea_de_programa` y la llamada a `al_cambiar` |
| `smp64.cas` | `derriba_espacio` (el aviso solo a quien tiene el espacio puesto) y `prepara_cpu` en cada procesador |
| `porcpu64.cas` | la pila de `syscall`, el espacio puesto y hasta qué aviso está al día |
| `reloj64.cas` | `lee_fecha` y `segundos_unix` (CLOCK_REALTIME) |
| `imagen.sh` | los programas en `\boot\prog` (`module2`), la entrada «sin PCID» y el CD (`hispa64-cd.iso`, `grub-mkrescue`: BIOS y UEFI) |

Lo que dice (QEMU, q35, multiboot, 4 procesadores, `-cpu max`; abreviado):

```
Programas: syscall y sysret (los números de Linux x86-64), swapgs, una pila del núcleo por hilo
  SMEP: sí; SMAP: sí; UMIP: sí; PCID: no; la mitad alta, compartida: sus 256 PDPT, hechas al arrancar (254 nuevas)
Unidad en memoria: 6 archivos: CUENTA (9 KB) HOLA (14 KB) HOLACAS (0 KB) MALO (10 KB) MEMORIA (10 KB) SALUDO.TXT (0 KB)
Hola desde el anillo 3: soy HOLA, un programa en C (ELF64 estático, sin biblioteca)
  argc = 4: HOLA uno dos tres
  el vector auxiliar: AT_PAGESZ 4096, AT_ENTRY 0x0000000000401000, AT_PHDR con 6 segmentos, AT_RANDOM sí
  ...
HOLA: todo bien (33 pruebas)
Programa «HOLA uno dos tres»: acaba con el código 0, como debe (en 37 ms)
Hola desde el anillo 3: soy HOLACAS, un programa de Castel (modelo linux64)
...
MEMORIA: 29 pruebas, todas bien
CUENTA 1: proceso 4, 0x7F03F5F9F0925A31, 12188758, igual en las dos vueltas
...
A la vez: 8 procesos CUENTA: los 8 acaban con su código (10 a 80), sus registros intactos; en los procesadores 0, 1, 2, 3; en 119 ms
MALO punteros: 24 llamadas con punteros malos, todas con su error (-EFAULT, -EPERM...); sigue vivo
MALO leer: voy a leer la memoria del núcleo
El programa MALO (proceso 13) ha intentado leer la dirección 0xFFFFFFFF80100000, y no es suya: es del núcleo.
  (en RIP=0x000000000040172D, RSP=0x00007FFFFFFFEE50) Se cierra el programa; el sistema sigue.
El programa MALO (proceso 16) ha dividido entre cero.
El programa MALO (proceso 22) ha intentado leer la dirección 0x00007FFFFF7FE398, y no es suya: está justo debajo de su pila (se le ha desbordado la pila).
...
Malos: 11 programas que fallan, a la vez: todos cerrados con su señal (SIGSEGV 139, SIGFPE 136, SIGILL 132), en 140 ms; el sistema sigue
No se arrancan: «NOESTA»: no está en la unidad; «SALUDO.TXT»: no es un programa ELF
Después: 0 procesos, 0 espacios, 0 tablas de programas; 23 arrancados, 11 cerrados por un fallo, 426 llamadas al sistema, 2509 páginas puestas al tocarlas
  la memoria: la de antes; el montón: 11 bloques (los de antes); las pilas: 13 (las de antes)
TLB de un espacio: una página de un espacio de prueba, leída desde el procesador 1 y el 2: 0x1111; el 2 deja el espacio
  quitada (desde el procesador 0, sin el espacio puesto): 1 aviso por IPI; al 1 le falla la lectura: sí; al 2, al volver a ponerlo, también: sí
Hispa-64 etapa 4: todo en orden.
```

Los once de MALO: leer el núcleo, escribir en su mapa directo, el puntero nulo,
dividir entre cero, `ud2`, `cli`, `in al, 0x60`, ejecutar en la pila (NX),
escribir en su código, desbordar la pila y saltar al núcleo; los once a la vez, y
cada uno explicado y cerrado. Las 24 llamadas de `MALO punteros`: `write` desde el
núcleo, el mapa directo, nada, el puntero nulo, más allá de la mitad baja y dando
la vuelta; `read` al núcleo, al mapa directo y a su código (de solo leer); `open`,
`clock_gettime`, `uname`, `nanosleep`, `writev` y `arch_prctl` con punteros del
núcleo; `mmap` fijo en el núcleo y en la página 0; `munmap` y `mprotect` del
núcleo; `brk` hasta el núcleo: todas dan su error y el programa sigue.

El núcleo ocupa 124 KB.

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **53 pruebas** (54 con CASTEL64 y ENSAMB64), unos 6
minutos. Las de la etapa 4:

- los programas de prueba se hacen (`programas/hazlos.sh`: los cuatro en C con el
  gcc del servidor, `-static -nostdlib -ffreestanding`, y HOLACAS con ccastel.py y
  NASM) y van como módulos (`-initrd` con comas por multiboot; `module2` por GRUB);
- **por multiboot con 1 procesador** (`pc`, 128 MB), **2** (`pc`), **4** (q35) y
  **8** (`-cpu max`: con SMEP, SMAP y UMIP), y **por UEFI** (OVMF + GRUB) con 1 y
  con 4 (`-cpu max`, 3 GB). En todas (`e4_bien`): HOLA (28 comprobaciones propias:
  argv, la pila alineada, el vector auxiliar, getpid, set_tid_address, uname,
  nanosleep de 20 ms, CLOCK_REALTIME, un reloj que no hay, FS con arch_prctl y
  `%fs:0`, open/read/lseek/close de SALUDO.TXT, close dos veces, uno que no está,
  abrir para escribir, openat sin mirar mayúsculas, ioctl, writev, sched_yield, una
  llamada que no existe, coma flotante con SSE), HOLACAS (Castel: argv, getpid,
  uname, los acentos de la página 437), MEMORIA (29: brk que crece, mengua y no se
  pasa; mmap de 1 MB, munmap de un trozo, mmap fijo en el hueco, mprotect;
  64 MB con 64 páginas tocadas; MAP_32BIT; los errores), **ocho CUENTA a la
  vez** (cada uno hace su cuenta dos veces, de un tirón y cediendo el procesador:
  iguales, también la de coma flotante y FS; con 2 o más procesadores, en más de
  uno), **MALO punteros** (24 llamadas con punteros malos, todas con su error) y
  **los once MALO que fallan, a la vez** (cada uno explicado y cerrado con su
  señal: 139, 136, 132), lo que no se arranca, y **después, nada de más**: 0
  procesos, 0 espacios, 0 tablas de programas, y la memoria física, el montón y
  las pilas, los de antes; con 2 o más procesadores, **la TLB de un espacio**: el
  aviso de quitar la página va solo al procesador que lo tiene puesto (1 IPI), a
  ese le falla la lectura y al que lo había dejado también, al volver a él;
- **el CD** (`imagen.sh` con `CD=1`, `grub-mkrescue`): por la BIOS (`-cdrom`, 2
  procesadores) y por UEFI (OVMF, q35, 4 procesadores), con los programas y «todo
  en orden»;
- lo de las etapas 0 a 3, igual (las excepciones del núcleo, con `sinpruebas`, que
  quita también las de los programas).

`SOLO=castel64` (con CASTEL64 y ENSAMB64 el núcleo sale igual, octeto a octeto, y
CASTEL32 con corre32 también): **80 bien y 0 mal** (12 minutos, con el servidor
cargado). `SOLO=castel32` y `SOLO=16`, como antes: 73 bien y 0 mal, y 145 bien y 0 mal. Las imágenes de la carpeta del taller (el disco por UEFI con 4
procesadores y el CD por la BIOS), arrancadas en QEMU hasta «todo en orden».

En QEMU, con la pantalla gráfica (GOP o la de la BIOS), las pruebas de los
programas van de 10 a 20 veces más despacio que solo con el puerto serie (los once
avisos de MALO, 2,4 s en vez de 0,14): es la consola dibujada letra a letra y
desplazada por el TCG; en un equipo de verdad, la pantalla con escritura combinada
va mucho más deprisa.

Lo que QEMU no prueba: **PCID** (el TCG de QEMU 8.2 no lo tiene, ni con
`-cpu max,+pcid`): el camino con PCID (CR3 sin vaciar, el número de cada espacio y
hasta qué aviso llega) solo se prueba en el taller, con la entrada «sin PCID» por si
falla. Y, como antes, x2APIC y los híbridos.

### Lo que queda para la etapa 5 (y más adelante)

- **Discos y archivos** (etapa 5): NVMe, AHCI, GPT, el VFS con caché de páginas,
  FAT32 y exFAT; la unidad en memoria pasará a ser un sistema de archivos más del
  VFS (`open` y `openat` con carpetas, `stat`, `getdents64`, escribir).
- **El intérprete de órdenes en el anillo 3** pide leer el teclado desde un
  programa (`read` de la consola: hoy da 0): con la entrada (etapa 6), o antes con
  el teclado PS/2 que ya atiende el núcleo; y un `execve`/`wait4` para arrancar
  programas desde un programa.
- **musl** (etapa 7): `clone` (hilos de POSIX, varios hilos por proceso: el aviso
  de vaciar la TLB ya va a todos los que tienen el espacio puesto), `futex`,
  señales (`rt_sigaction`, `rt_sigprocmask`: hoy un fallo cierra el programa sin
  más), `fork` con **copiar al escribir**, `mmap` de archivos, `fstat`, los ELF
  dinámicos y PIE (`ld-musl`), y AVX (XSAVE).
- Esperas con plazo y despertar por señal (etapa 3, pendiente).
- Las tablas de páginas del núcleo que se quedan vacías siguen sin devolverse; las
  de los programas, sí (al acabar).
- Como mucho 48 regiones y 16 archivos abiertos por proceso; `brk` hasta 1 GB y
  `mmap` hasta 1 TB de una vez.

---

## 11. La etapa 5, hecha (24/11/2026): los discos y los archivos

### Las decisiones

- **NVMe, con una cola por procesador.** La cola de administración y, de E/S,
  una por procesador (hasta 8, o las que dé la controladora con «Set Features»):
  cada procesador manda por la suya sin esperar a los demás. Cada cola, de 64
  órdenes, con su mutex (una orden en marcha por cola: lo que hace falta mientras
  el VFS haga una cosa a la vez) y su suceso. Los datos, por DMA a memoria física
  seguida: PRP1, PRP2 o una lista de PRP (una página por cola), hasta 128 KB por
  orden (o lo que diga MDTS). «Flush» al vaciar, si tiene caché de escritura. La
  BAR 0 de 64 bits, donde esté (también por encima de 4 GB: la del ThinkPad y el
  Monovate).
- **AHCI, lo de Hispa-Pentium pasado a 64 bits.** El orden de la norma al
  preparar cada puerto (parar, sus tablas, FRE, limpiar, mirar TFD y, si el disco
  sigue ocupado, el COMRESET con FRE puesto: lo que pedía el ICH7 del Toshiba),
  pedir la controladora a la BIOS (BOHC), sin reiniciarla. READ/WRITE DMA EXT
  (LBA de 48 bits: los discos sin ella no se usan) y FLUSH CACHE EXT, un PRD de
  hasta 128 KB. Con CAP.S64A, las direcciones de 64 bits; sin él, lo que esté por
  encima de 4 GB pasa por una memoria de paso de debajo.
- **Las interrupciones por mensaje (MSI-X y MSI), con plan B.** NVMe usa MSI-X
  (la entrada 0 para todas las colas: la interrupción mira qué colas tienen
  respuesta y despierta a quien espera en ellas); AHCI, MSI. Sin ellas
  (`sinmsix`, `sinmsi`, o si el aparato no las tiene) **se mira la cola**,
  cediendo el procesador. Y con ellas, por si una se pierde: quien espera mira
  primero un momento (las órdenes rápidas no duermen), luego duerme en el suceso
  **con plazo** (20 ms: `Sinc64.espera_plazo`, nuevo, con `Hilos64.duerme_en_hasta`)
  y vuelve a mirar; a los 5 s sin respuesta, la orden falla (y se dice). Las
  patillas INTx y el `_PRT` del AML no hacen falta.
- **La caché de bloques, no una de páginas (aún).** Trozos de 4 KB de cada
  disco, una página física cada uno (el disco los deja ahí por DMA), buscados por
  (disco, bloque) en una tabla de dispersión, y el «reloj» para elegir cuál se
  va. 1/16 de la memoria libre, de 1 a 64 MB. **Escritura diferida**: escribir
  solo cambia la memoria; los bloques sucios van al disco cuando hace falta su
  sitio, al pedirlo fsync, sync o el apagado, y si no, el hilo «vaciador» los
  escribe a los 5 s. La caché de páginas (para `mmap` de archivos) llega con
  musl (etapa 7), encima de esta.
- **Un VFS sencillo y entero.** «/» es la unidad en memoria (un sistema de
  archivos más, de solo leer); cada volumen que se sabe leer se ve como
  «/nvme0p2», «/sata0p1»... (los nombres de Linux sin «n1»: «nvme0» es el espacio
  de nombres 1; el 2 sería «nvme0n2»). Las rutas se limpian antes («.», «..», «//»:
  no hay enlaces) y se busca el montaje más largo que encaje; dentro, sin mirar
  mayúsculas (como FAT y exFAT, también las de Latin-1: «CANCIÓN» = «canción»).
  Un nodo por archivo aunque se abra varias veces; lo abierto (posición y marcas)
  lo comparten los descriptores hechos con `dup`. **Un mutex para todo el VFS**
  (una operación a la vez): sencillo y seguro; los discos y la caché tienen los
  suyos. Cuando haya hilos de POSIX y un navegador, se afinará (etapa 7).
- **FAT32 entero (leer y escribir) y exFAT para leer.** FAT32: nombres largos
  (VFAT, en UTF-16; aquí UTF-8), los cortos con las minúsculas de Windows NT (si
  un nombre cabe en 8.3, corto; si no, el largo y «BASE~N» que no esté), las FAT
  todas iguales, FSInfo al día (se fía de él si está bien; si no, cuenta la FAT),
  borrar con el archivo abierto (como Linux: los cúmulos, al cerrarlo), mover
  carpetas (con su «..»). exFAT, para leer: la suma del sector de arranque y la de
  cada grupo de entradas, las cadenas de la FAT y los archivos seguidos
  («NoFatChain»), ValidDataLength. **La escritura de exFAT queda para la etapa 6**
  (el mapa de bits, las sumas y el «hash» del nombre con la tabla de mayúsculas),
  con las memorias USB, que es cuando hace falta.
- **Nada se escribe sin permiso.** Todos los discos son de solo leer salvo con
  `escribir` en la línea de órdenes (el menú lo pone como entrada aparte, «solo en
  VirtualBox o en discos de prueba»: el plan dice que nunca se escribe en el disco
  interno de un equipo del taller sin permiso). Y las pruebas solo escriben en los
  volúmenes que llevan la marca `HISPA64.PRB`, y a pelo solo en un disco que
  empieza por «HISPA64 CRUDO».
- **Los programas, también desde un disco.** `lanza` acepta una ruta
  («/sata0p1/boot/prog/HOLACAS»): el archivo se lee entero por el VFS y se carga
  igual que los de la unidad en memoria.
- **Las pilas de los hilos, de 32 KB** (eran 16): las llamadas de los archivos
  (VFS, FAT, caché, driver, esperas) son más hondas que las de la etapa 4.
- **La consola, sin quitar las interrupciones mientras se espera** (`toma_atento`):
  con la pantalla del GOP (dibujada letra a letra) y varios programas escribiendo a
  la vez, un procesador podía esperar el cerrojo más de 2 s sin atender el aviso de
  vaciar la TLB, y el núcleo se paraba («un procesador no contesta al aviso de
  vaciar su TLB»); salió en la prueba por UEFI con 4 procesadores de esta etapa. Era
  de la etapa 4.

### Qué hace

Hispa-64 0.5.0. Los módulos nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `msi64.cas` | MSI-X (la tabla de su BAR) y MSI (la capacidad de PCI), hacia el procesador que arranca; los vectores de los aparatos, desde 0x50 |
| `nvme64.cas` | NVMe: reiniciar, la cola de administración, Identify (la controladora y los espacios de nombres), una cola de E/S por procesador, Read/Write con PRP y lista de PRP, Flush; la interrupción (MSI-X) o mirar la cola |
| `ahci64.cas` | SATA por AHCI: el traspaso de la BIOS, cada puerto como dice la norma (con el COMRESET), IDENTIFY, READ/WRITE DMA EXT, FLUSH CACHE EXT; MSI o mirar el puerto; la memoria de paso sin S64A |
| `discos64.cas` | los discos y las particiones (GPT con su CRC32 y la copia del final; MBR con las lógicas de la extendida; un volumen sin tabla), la caché de bloques con escritura diferida y el hilo vaciador |
| `nodos64.cas` | lo común: los nodos, los montajes, los errores de Linux, los nombres (UTF-8/UTF-16, sin mirar mayúsculas), la hora del DOS, el mutex del VFS |
| `fat64.cas` | FAT32: montar, buscar, listar, leer, escribir, acortar, crear, borrar, renombrar y mover, carpetas; vaciar (FSInfo) |
| `exfat64.cas` | exFAT, para leer: montar (con la suma), buscar, listar, leer |
| `vfs64.cas` | el VFS: los montajes, las rutas, lo abierto, open/read/write/lseek/getdents64/stat/mkdir/unlink/rmdir/rename/ftruncate/fsync/sync, chdir; cargar un archivo entero (para arrancar un programa de un disco) |
| `prdisc64.cas` | las pruebas de cada arranque (abajo) |
| `sistema.cas` | las llamadas nuevas: 4 stat, 5 fstat, 6 lstat, 17 pread64, 18 pwrite64, 19 readv, 21 access, 32 dup, 33 dup2, 72 fcntl, 74 fsync, 75 fdatasync, 76 truncate, 77 ftruncate, 79 getcwd, 80 chdir, 81 fchdir, 82 rename, 83 mkdir, 84 rmdir, 87 unlink, 162 sync, 217 getdents64, 258 mkdirat, 262 newfstatat, 263 unlinkat (con AT_REMOVEDIR), 264 renameat, 269 faccessat, 292 dup3, 316 renameat2 (sin marcas); open y openat ya con O_CREAT, O_EXCL, O_TRUNC, O_APPEND y O_DIRECTORY; read y write a archivos |
| `procesos.cas` | los descriptores (32) apuntan a lo abierto del VFS y se cierran al salir; la carpeta actual; arrancar un programa por su ruta |
| `sinc64.cas`, `hilos64.cas` | esperar un suceso con plazo (`espera_plazo`, `duerme_en_hasta`) |
| `cerrojo.cas` | `toma_atento` (el cerrojo de la consola) |
| `pci64.cas` | lo de cada aparato para los drivers: la clase, las BAR, la configuración, las capacidades, habilitar DMA |
| `programas/` | `archivos.c` (ARCHIVOS: las pruebas de los archivos desde el anillo 3), `hazdiscos.sh` (los discos de prueba) y `hazexfat.py` (un volumen exFAT, sin mkfs.exfat) |
| `imagen.sh` | el disco, de 128 MB con una partición de pruebas (FAT32, con la marca); el VDI para VirtualBox (qemu-img); las entradas del menú «con escritura» y «sin MSI ni MSI-X» |

Lo que dice (QEMU, q35, multiboot, 4 procesadores, con `escribir`; abreviado):

```
Discos:
NVMe: 00:02.0 1B36:0010, «QEMU NVMe Ctrl» (serie hispa64), versión 1.4
  BAR 0 en 0xFEBF0000; 4 colas de E/S (una por procesador) de 64 órdenes; MSI-X; hasta 128 KB por orden; con caché de escritura
SATA (AHCI): 00:1F.2 8086:2922, AHCI 1.0, 6 puertos, direcciones de 64 bits; MSI; 1 disco
  la caché de bloques: 4037 bloques de 4 KB (15,7 MB), con escritura diferida (a los 5 s, o al vaciar)
  nvme0: «QEMU NVMe Ctrl», 112,0 MB (229376 sectores de 512 octetos), tabla GPT; se puede escribir
    nvme0p1: 40,0 MB, desde el sector 2048, EFI
    nvme0p2: 70,9 MB, desde el sector 83968, datos (Windows: FAT, exFAT o NTFS)
  nvme1: «QEMU NVMe Ctrl», 16,0 MB (32768 sectores de 512 octetos), sin tabla de particiones; se puede escribir
  sata0: «QEMU HARDDISK», 128,0 MB (262144 sectores de 512 octetos), tabla MBR; se puede escribir
    sata0p1: 84,0 MB, desde el sector 2048, FAT32
    sata0p5: 32,0 MB, desde el sector 182272, exFAT o NTFS
Archivos (el VFS): 5 montajes
  /: la unidad en memoria (7 archivos), de solo leer
  /nvme0p1: FAT32 «ESP», 39,3 MB en 80628 cúmulos de 512 octetos, 39,3 MB libres; de leer y escribir
  /nvme0p2: FAT32 «DATOS», 69,8 MB en 143076 cúmulos de 512 octetos, 69,5 MB libres; de leer y escribir
  /sata0p1: FAT32 «SATAFAT», 83,3 MB en 85332 cúmulos de 1 KB, 83,0 MB libres; de leer y escribir
  /sata0p5: exFAT «EXFATPRB», 31,9 MB en 8168 cúmulos de 4 KB; de solo leer
...
La caché: los primeros 4 KB de los 3 discos, iguales por la caché y a pelo
Disco crudo de pruebas: nvme1 (16,0 MB)
  escribir y leer a pelo: 1 sector, 8, 256 (128 KB), 500 (varias órdenes) y los 300 del final: iguales; más allá del final, no
  leerlo entero (de 128 KB en 128 KB): 16 MB en 29 ms (573 MB/s)
  4 hilos a la vez, cada uno en su procesador, 32 lecturas de 128 KB cada uno: bien; colas de NVMe usadas: 4
ARCHIVOS: 4 volúmenes en /: /nvme0p1 /nvme0p2 /sata0p1 /sata0p5
ARCHIVOS en /nvme0p2 (un disco de prueba):
  lee lo del anfitrión: LEEME.TXT, un nombre largo con acentos y PATRON.BIN (300000 octetos), bien
  la prueba en /nvme0p2/Prueba de Hispa-64: crear, escribir, leer, O_APPEND, pwrite, 1,2 MB, huecos, ftruncate, nombres largos, 40 archivos, rename, unlink abierto, *at, chdir, los errores
ARCHIVOS en /sata0p1 (un disco de prueba): ...
ARCHIVOS en /sata0p5 (un disco de prueba):
  lee lo del anfitrión: LEEME.TXT, un nombre largo con acentos y PATRON.BIN (300000 octetos), bien
  de solo leer (EROFS): no se escribe
ARCHIVOS: 3 discos de prueba (2 escritos); todo bien (192 pruebas)
Programa «ARCHIVOS auto»: acaba con el código 0, como debe (en ... ms)
/:
  ARCHIVOS (25960 octetos)
  ...
  nvme0p2/
    HISPA64.PRB (56 octetos)
    LEEME.TXT (51 octetos)
    PATRON.BIN (300000 octetos)
    Carpeta con nombre largo/
      Canción de cuna ñandú.txt (37 octetos)
    Prueba de Hispa-64/
      grande.bin (1234567 octetos)
      ...
Después de los archivos: 0 abiertos, 5 nodos (los de antes: las raíces), el montón como antes
Hispa-64 etapa 5: todo en orden.
Al apagar: 6 bloques sin escribir en la caché; vaciados (sync): 8 escritos
```

La prueba de ARCHIVOS en cada volumen de prueba (92 comprobaciones): mkdir con
nombre largo (y otra vez: EEXIST), crear, escribir y leer, stat, O_APPEND, fstat,
pwrite (sin mover la posición), O_CREAT|O_EXCL, un archivo de 1.234.567 octetos en
trozos de 64 KB con fsync, 100 octetos cambiados en medio con lseek y leído entero,
un hueco (pwrite más allá del final: lo de en medio, a cero), ftruncate más corto y
más largo (a cero), O_TRUNC, truncate por la ruta, un nombre largo con acentos
abierto en mayúsculas («ÁÉÍÓÚ», «Ñ»), 40 archivos con nombre largo en una carpeta
(con cúmulos de 512 octetos crece 8 veces) y 20 borrados, getdents64 (con «.» y
«..»), rename en la misma carpeta, a otra, de una carpeta, de una carpeta a otra
carpeta y vuelta, dentro de sí misma (EINVAL), encima de otro, unlink de uno
abierto (se sigue leyendo), openat, newfstatat (también con AT_EMPTY_PATH),
mkdirat, renameat, unlinkat (con y sin AT_REMOVEDIR), chdir y getcwd, rutas con
«.» y «..», y los errores: ENOENT, EISDIR, ENOTDIR (O_DIRECTORY, pasar por un
archivo, rmdir de un archivo, openat desde la consola), ENOTEMPTY, EINVAL (un
nombre con «:»), ENAMETOOLONG (300 letras), EXDEV (a otro montaje), EROFS (la
unidad en memoria), EBUSY (rmdir de un montaje); dup (comparten la posición), sync,
y ULTIMO.TXT escrito sin fsync, que lo vacía el apagado.

El núcleo ocupa 188 KB (eran 124).

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **62 pruebas, todas bien** (eran 53), unos 12 minutos
con el servidor (de ellos, unos 3 son de ensambla.py). Las de la etapa 5, con los
discos de `programas/hazdiscos.sh` (sin montar nada: sgdisk, sfdisk, mkfs.fat,
mtools y `hazexfat.py`, que hace el exFAT porque en el servidor no hay mkfs.exfat y no
se instala nada):

- **q35, 4 procesadores, con `escribir`**: un NVMe de 112 MB con GPT (la EFI y una de
  datos, FAT32 con cúmulos de 512 octetos), un NVMe crudo de 16 MB y un SATA de 128 MB
  con MBR (una FAT32 primaria y una exFAT lógica dentro de una extendida): NVMe con 4
  colas y MSI-X, AHCI con MSI, las particiones con sus tipos, los 5 montajes; la
  caché, igual que a pelo; el disco crudo escrito y leído a pelo (1, 8, 256, 500 y
  los 300 últimos sectores; más allá del final, no) y leído entero (**16 MB en 29 ms,
  unos 560 MB/s en QEMU**), y 4 hilos a la vez, cada uno en su procesador y por su
  cola (las 4 colas usadas); ARCHIVOS: **192 comprobaciones bien** en los tres
  volúmenes de prueba (la prueba entera en las dos FAT32; en la exFAT, leer lo del
  anfitrión y EROFS); «dir /» con el árbol; después, 0 abiertos, los nodos y el
  montón como antes; al apagar, los bloques sin vaciar, al disco; y la etapa 4
  entera, igual;
- **desde el anfitrión**, tras esa vuelta: `fsck.fat -n -v` sin quejas (también el
  resumen de los libres: FSInfo al día) en las dos FAT32 escritas y en la EFI, y
  con mtools lo que ha dejado ARCHIVOS: ULTIMO.TXT (escrito sin fsync: lo vació el
  apagado), adios.txt, el nombre largo con acentos, sub2/Dentro/movido.txt, los 20
  impares de Muchos (y solo ellos), grande.bin octeto a octeto (con sus 100 X),
  hueco.bin de 3 octetos, y que no queda nada de lo borrado;
- **dos discos de 3 TB** (dispersos), por NVMe y por SATA, con una partición desde el
  sector 4.999.999.488 (más allá de 2^32): la prueba entera en las cuatro (365
  comprobaciones), y fsck.fat y lo dejado, bien en las de arriba;
- **sin MSI ni MSI-X** (`sinmsix sinmsi`, `-machine pc` con la AHCI aparte): las tres
  controladoras mirando la cola, y todo igual;
- **sin `escribir`**: todo de solo leer (EROFS en las pruebas, el disco crudo sin
  tocar, nada al apagar) y los tres discos, **iguales octeto a octeto** (md5sum);
- `sinpruebas` con los discos;
- **por UEFI desde SATA** (OVMF, q35, 4 procesadores, la imagen de `imagen.sh` como
  disco SATA): la partición EFI a la vista (BOOTX64.EFI, HISPA64.BIN), HOLACAS
  arrancado desde ella (`programa=/sata0p1/boot/prog/HOLACAS`), la partición de
  pruebas escrita por ARCHIVOS, y fsck.fat bien en las dos.

`SOLO=castel64` (con CASTEL64 y ENSAMB64 el núcleo sale igual, octeto a octeto, y
sus 63 pruebas, bien): **80 bien y 0 mal** (15 minutos). Los módulos nuevos se
llaman con 8 letras como mucho (Discos64, Nodos64, PrDisc64...): CASTEL64 los busca
con los nombres del DOS. `ensambla.py` da los mismos octetos que NASM (hubo que cambiar un `si` de
`lista_apic`: con el núcleo más grande, NASM y ensambla.py elegían distinto un salto
que quedaba justo a 127 octetos; y `mfence`, que no saben ensambla.py ni ENSAMB64, va
en `db`). Las imágenes de la carpeta del taller (el VDI por UEFI en SATA, con 4
procesadores), arrancadas en QEMU hasta «todo en orden».

Lo que QEMU no prueba: los NVMe y las AHCI de verdad (los tiempos de encender un
puerto, los discos que tardan en girar, las controladoras sin S64A, los NVMe con
espacios de nombres de 4 KB, las BAR por encima de 4 GB: el código está, pero en
QEMU todo cae por debajo), los MSI-X de varios vectores (se usa uno) y la velocidad:
en el TCG de QEMU no se llega a 1 GB/s; eso, en el ThinkPad y el Monovate.

### Lo que queda para la etapa 6 (y más adelante)

- **USB de almacenamiento** (con xHCI, etapa 6): un disco más de Discos64 (la clase
  D_USB), con lo mismo encima (particiones, FAT32, exFAT); y entonces **escribir en
  exFAT** (el mapa de bits, las sumas, el «hash» del nombre) y **FAT12/FAT16** (las
  particiones EFI pequeñas y las memorias viejas).
- **Más velocidad**: leer de un tirón los cúmulos seguidos (hoy, de 4 KB en 4 KB por
  la caché), leer por delante, varias órdenes a la vez por cola (NCQ en SATA), un
  vector de MSI-X por cola, y cerrojos más finos en el VFS (con los hilos de POSIX,
  etapa 7).
- **La caché de páginas y `mmap` de archivos** (etapa 7, con musl), los permisos
  (uid, modo), los enlaces, `O_CLOEXEC` de verdad (hoy se acepta y no hace nada),
  `flock`, la hora local en FAT (hoy se escribe la del CMOS, que en QEMU es UTC).
- NTFS y ext4 para leer; TRIM; los discos que se enchufan en marcha; leer CD (ATAPI).
- La consola para escribir órdenes (el intérprete, con la entrada de la etapa 6).

---

## 12. La etapa 6, hecha (24/11/2026): el USB, la entrada y el intérprete

### Las decisiones

- **xHCI de 64 bits, desde cero pero con lo del taller.** Lo de Hispa-Pentium
  (xhci.cas y usb.cas, probados en los equipos de Carlos) pasado a 64 bits y a
  un núcleo con hilos: la BAR 0 donde esté (de 64 bits; con HCCPARAMS1.AC64 =
  0, las páginas de la controladora por debajo de 4 GB); el **traspaso de la
  BIOS** (USBLEGSUP: el semáforo del sistema, hasta 1 s para que la BIOS
  suelte, sus SMI fuera); en los PCH de Intel de las series 7 y 8, los puertos
  pasados del EHCI al xHCI (XUSB2PR y USB3_PSSEN, como Linux: aquí no hay
  EHCI); **varias controladoras** (hasta 4), cada una con su DCBAA, sus anillos
  y sus páginas de borrador; qué puertos son de USB 2 y cuáles de USB 3 (la
  capacidad «Supported Protocol»). Los de **velocidad plena** empiezan con un
  extremo 0 de 64 octetos y se les pone el que digan con **Evaluate Context**;
  tras un fallo, **Reset Endpoint** (si se ha parado) o Stop Endpoint (si se
  pasa el tiempo) y **Set TR Dequeue Pointer**; los **concentradores** (los de
  USB 1.1, 2 y 3: su descriptor 0x29 o 0x2A, SET_HUB_DEPTH, la cadena de ruta,
  el traductor de los de USB 1.x detrás de uno de alta velocidad, MTT); los de
  **USB 3** (SuperSpeed), sin reinicio si el enlace ya está entrenado (y con el
  reinicio «caliente», WPR, si no), con la ráfaga del compañero de su extremo.
- **Las interrupciones por mensaje, con plan B.** El interruptor 0 con MSI-X (o
  MSI): la interrupción recoge el anillo de sucesos (con un cerrojo: también lo
  recoge quien espera) y despierta a quien espera lo suyo (cada extremo, su
  suceso; las órdenes, el de la controladora) y al vigía. Quien espera mira
  primero un momento, luego duerme con plazo (20 ms) y vuelve a mirar; sin
  mensajes («sinmsix sinmsi», o si no los tiene) mira el anillo cediendo el
  procesador, y el vigía, cada 10 ms. Las órdenes, de una en una (un mutex y un
  contexto de entrada por controladora); las transferencias, una a la vez por
  aparato (su mutex) y a la vez entre aparatos.
- **El vigía del USB**: un hilo del núcleo que atiende lo que llega: los informes
  de los teclados, ratones y tabletas (pide otro al llegar cada uno), los
  cambios de los puertos raíz (el suceso de la controladora) y de los
  concentradores (su tubería de interrupción): **enchufar y desenchufar en
  marcha** los aparatos HID y los concentradores con lo que cuelga; y los LED
  del teclado cuando cambian. Las memorias que se enchufan en marcha se
  enumeran, pero el disco no aparece hasta el próximo arranque (Discos64 y el
  VFS aún no saben de discos nuevos en marcha: etapa 7).
- **HID por su descriptor de informe** (Hidesc64, el analizador de Hispa-Pentium
  ampliado: el teclado con sus modificadores y su arreglo de teclas o su mapa de
  bits, los LED, el ratón con rueda y «AC Pan», el puntero absoluto con su
  mínimo y su máximo, los identificadores de informe): con el protocolo de
  informes, que es el que da la rueda y la tableta; el de arranque, solo si el
  descriptor no se entiende. Las teclas, pulsadas y soltadas, a Teclas64 (el
  mapa español); el puntero, a Raton64 (relativo o absoluto, en puntos de la
  pantalla).
- **Las memorias USB, otro disco de Discos64** (la clase D_USB: «usb0»,
  «usb1»...): BOT con SCSI (INQUIRY, TEST UNIT READY con REQUEST SENSE hasta 3 s,
  READ CAPACITY 10 y 16, READ y WRITE 10 o 16, SYNCHRONIZE CACHE), los datos por
  DMA a la página de la caché, hasta 128 KB por orden en TRB que no cruzan 64 KB
  (con el «TD Size»), sectores de 512, 2048 o 4096 octetos; si se atasca,
  quitar la parada o el reinicio de la clase, y otra vez. Encima, lo mismo que
  en los otros discos: MBR o GPT, FAT y exFAT, y de solo leer salvo con
  «escribir».
- **El touchpad I2C-HID, sin ACPICA.** Hispa-64 aún no interpreta el AML, así
  que los PNP0C50 se buscan **recorriendo la DSDT y las SSDT como un árbol**
  (Aml64: Scope, Device, Name, If/Else fuera de los métodos; las expresiones se
  saltan): de cada uno, su `_HID`/`_CID` (texto o EISAID), su `_STA`, las
  plantillas de recursos con el **I2cSerialBusV2** (la dirección, la velocidad,
  7 o 10 bits y la controladora; si dice «NULL», como en el ThinkPad E14, la del
  padre), el GpioInt o Interrupt, el registro del descriptor HID que devuelve
  el `_DSM` y, cuando el `_INI` lo decide por variables del BIOS (el ASUS
  GL553VD: SYNA2393, 06CB2846, **ELAN1200**, FTE1200), **todos los
  candidatos**; la controladora, por su `_ADR` o por su nombre (I2C0 a I2C7), y
  sus SSCN/FMCN si son fijos. En el equipo se prueban los candidatos (dirección
  y registro) hasta que uno conteste con un descriptor HID de verdad (30
  octetos, versión 1.00). Las controladoras, Intel LPSS (DesignWare) con lo
  aprendido en Hispa-Pentium: **a D0 antes**, la **BAR sin poner** con dirección
  (`Pci64.asigna_bar`, como `pci_assign_unassigned_resources` de Linux), el
  **reloj por modelo** (la tabla de intel-lpss-pci). HID sobre I2C: SET_POWER,
  RESET, el descriptor de informe con Hidesc64, el touchpad en modo ratón, y se
  lee cada 10 ms (un hilo; el GpioInt aún no se usa). **Cuando llegue ACPICA**
  (etapa 11), rellenará la misma ficha evaluando de verdad `_STA`, `_INI`,
  `_CRS`, `_DSM`, SSCN/FMCN y `_PS0`, con un solo candidato; I2chid64 no
  cambia.
- **exFAT para escribir, y FAT12 y FAT16.** exFAT: el mapa de bits de los
  cúmulos, la tabla de mayúsculas (comprobada con su suma; con ella se
  comparan los nombres y se calcula el NameHash), SetChecksum rehecho en cada
  cambio, los archivos seguidos (NoFatChain) mientras se pueda y si no, a
  cadena de FAT (como Windows), ValidDataLength y DataLength, las horas con los
  10 ms y la zona, **VolumeDirty** al empezar a escribir y limpio al vaciar o
  apagar, PercentInUse; de solo leer si algo no se entiende (TexFAT, otra
  revisión). FAT12 y FAT16: la clase por el número de cúmulos (la norma), las
  entradas de 12 bits que cruzan sectores, la raíz fija (llena: ENOSPC).
- **El teclado, con el mapa español, en un solo sitio** (Teclas64): los códigos
  PS/2 (el juego 1, con 0xE0) se pasan a los usos HID de la página 7, y desde
  ahí todo va igual para el teclado del portátil y para uno USB: la ñ y la ç,
  los acentos muertos (´ ` ¨ ^, y con espacio, el acento solo), AltGr (| @ # ~ €
  ¬ [ ] { } \), Bloq Mayús, Bloq Num con el teclado numérico, Ctrl y Alt, y las
  flechas, Inicio, Fin, Supr, RePág, AvPág y F1–F12 como secuencias de VT100. La
  interrupción (o el vigía del USB) solo deja el código en una cola; lo demás,
  el hilo «teclado» (el eco escribe en la pantalla: no en una interrupción). La
  repetición del USB, aquí (a los 500 ms, cada 33 ms); los LED, al 8042 y a los
  teclados USB.
- **La consola es una terminal** (Tty64): modo canónico con eco y edición de
  línea (Retroceso borra una letra UTF-8 entera, Ctrl+U, las flechas, Inicio y
  Fin, 16 líneas de historia, Ctrl+D fin de archivo, Ctrl+C) y modo crudo
  (VMIN, VTIME); `read(0)` duerme el hilo; los `ioctl` de las terminales que
  usan musl e `isatty`; `/dev/tty` y `/dev/console`; la salida pasa de UTF-8 a
  la página 437 de la casa y entiende lo mínimo de VT100 (colores, borrar). Sin
  señales de verdad (etapa 7), **Ctrl+C cierra con 130** los programas del
  grupo de la consola al volver de su llamada al sistema.
- **Arrancar programas desde un programa, como Linux**: `fork` (y `vfork`, y
  `clone` con solo SIGCHLD) **copiando** las páginas que el padre tiene puestas
  (copiar al escribir, con musl: etapa 7), `execve` por el VFS (la unidad en
  memoria o cualquier disco), `wait4` con el estado de Linux, y los huérfanos y
  los zombis, recogidos. Con eso, **el intérprete de órdenes es un programa
  más** (ORDENES, en C, `-nostdlib`), en el anillo 3, en español.
- **El plazo del aviso de vaciar la TLB, 10 s** (eran 2): escribir en la consola
  se hace con las interrupciones quitadas, y por UEFI con «pc» y 2 procesadores,
  con el servidor cargado, la pantalla del GOP dibujada por el TCG pasó de 2 s
  una vez (MALO explicando sus fallos). En un equipo de verdad (escritura
  combinada) son milisegundos; dibujar sin quitar las interrupciones, más
  adelante (con las ventanas, etapa 8).

### Qué hace

Hispa-64 0.6.0. Los módulos nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `xhci64.cas` | las controladoras xHCI: tomarlas (el traspaso de la BIOS, los puertos de Intel, D0 y la BAR sin poner), los anillos, el de sucesos con su interrupción (MSI-X o MSI) o mirándolo, las órdenes (Enable Slot, Address Device, Evaluate Context, Configure Endpoint, Reset Endpoint, Stop Endpoint, Set TR Dequeue Pointer, Disable Slot), los puertos raíz, las transferencias de control, a granel y de interrupción |
| `usb64.cas` | los aparatos: enumerar (con el reintento), los descriptores (también el compañero de USB 3 y los textos), los concentradores (los de USB 2 y 3), quitar; las transferencias para las clases |
| `usbhid64.cas` | los teclados, ratones y tabletas USB: por su descriptor (Hidesc64) o por el protocolo de arranque; las teclas a Teclas64, el puntero a Raton64, los LED |
| `usbalm64.cas` | las memorias USB: BOT y SCSI, para Discos64 |
| `usbvigia.cas` | el USB entero al arrancar y el hilo vigía (los informes, enchufar y desenchufar, los concentradores, los LED) |
| `raton64.cas` | el puntero: la posición en la pantalla, los botones, la rueda |
| `hidesc64.cas` | el analizador de descriptores de informe HID (y lo de HID sobre I2C) |
| `prhid64.cas` | sus pruebas de cada arranque (los descriptores de verdad de `i2chid/reales.txt`, `sint.txt` y `qemu.txt`, metidos dentro por `i2chid/hazdatos.py`); `prueba=hid`, todo lo que dice |
| `aml64.cas` | los PNP0C50 en la DSDT y las SSDT, sin interpretar el AML |
| `i2c64.cas`, `i2chid64.cas` | las controladoras I2C Intel LPSS y el HID sobre I2C de Microsoft (el touchpad, cada 10 ms) |
| `teclas64.cas`, `tty64.cas` | el teclado con el mapa español y la consola como terminal |
| `discos64.cas` | la clase D_USB |
| `exfat64.cas`, `fat64.cas`, `nodos64.cas`, `vfs64.cas` | exFAT para escribir; FAT12 y FAT16 |
| `pci64.cas` | `pon_d0`, `asigna_bar` (una BAR sin poner, con dirección), `relee_bar` |
| `procesos.cas`, `espacios.cas`, `sistema.cas` | la tabla de procesos, `fork` (`copia_espacio`), `execve`, `wait4`; las llamadas nuevas: 7 poll, 13 rt_sigaction y 14 rt_sigprocmask (lo mínimo), 23 select, 56 clone (como fork), 57 fork, 58 vfork, 59 execve, 61 wait4, 109 setpgid, 110 getppid, 111 getpgrp, 112 setsid, 121 getpgid, 124 getsid, 270 pselect6, 271 ppoll; `read`, `ioctl` y `fstat` de la consola por Tty64; O_CLOEXEC de verdad |
| `apic64.cas` | la interrupción del teclado PS/2, a Teclas64 |
| `smp64.cas` | el plazo del aviso de la TLB, 10 s |
| `hispa64.cas` | el USB antes de la caché de bloques (las memorias son discos), el I2C-HID, la consola; `prueba=raton`; «ordenes» arranca el intérprete; sin «apagar», el intérprete en la consola |
| `programas/` | `ordenes.c` (el intérprete), `hijos.c` (HIJOS: fork, execve, wait4, poll, select, la terminal), `hazusb.sh` (las memorias de prueba), `teclas.py` (un texto a teclas de `sendkey` con el mapa español), `miraexfat.py` (el comprobador de exFAT del anfitrión); `hazdiscos.sh` con FAT12, FAT16 y otra exFAT |
| `i2chid/` | los datos de prueba: descriptores de touchpads de verdad, la SSDT de prueba y las tablas del ASUS GL553VD (partidas en SSDT de menos de 64 KB por `comossdt.py`, que QEMU no admite más) |
| `imagen.sh` | el menú de la 0.6.0: «sinusb», «sini2c», «prueba=raton», el USB sin MSI |

Lo que dice (QEMU, q35, 4 procesadores, con `escribir`; abreviado):

```
xHCI: 00:02.0 1B36:000D en 0xFEBF0000
  versión 1.00, 8 puertos (4 de USB 2 y 4 de USB 3), 63 ranuras, contextos de 32 octetos, direcciones de 64 bits; MSI-X
USB: 6 aparatos (1 concentradores) en 435 ms
  1-3: 46F4:0001 «QEMU USB HARDDRIVE», USB 3.0, velocidad SuperSpeed (5 Gbit/s), ranura 1, paquete del extremo 0: 512; almacenamiento (SCSI, Bulk-Only)
  1-4: 46F4:0001 «QEMU USB HARDDRIVE», USB 3.0, velocidad SuperSpeed (5 Gbit/s), ranura 2, paquete del extremo 0: 512; almacenamiento (SCSI, Bulk-Only)
  1-5: 0409:55AA «QEMU USB Hub», USB 1.1, velocidad plena (12 Mbit/s), ranura 3, paquete del extremo 0: 8; concentrador de 8 puertos
  1-5.1: 0627:0001 «QEMU USB Keyboard», USB 2.0, velocidad plena (12 Mbit/s), ranura 4, paquete del extremo 0: 8; HID: teclado (por su descriptor, con LED)
  1-5.2: 0627:0001 «QEMU USB Tablet», USB 2.0, velocidad plena (12 Mbit/s), ranura 5, paquete del extremo 0: 8; HID: tableta (por su descriptor, de 0 a 32767)
  1-6: 0627:0001 «QEMU USB Mouse», USB 2.0, velocidad alta (480 Mbit/s), ranura 6, paquete del extremo 0: 64; HID: ratón (por su descriptor, con rueda)
  usb0: «QEMU    QEMU HARDDISK» en 1-3, 64,0 MB (131072 sectores de 512 octetos)
  usb1: «QEMU    QEMU HARDDISK» en 1-4, 48,0 MB (98304 sectores de 512 octetos)
  ...
  usb0: «QEMU    QEMU HARDDISK», 64,0 MB (131072 sectores de 512 octetos), tabla MBR; se puede escribir
    usb0p1: 63,0 MB, desde el sector 2048, FAT32
  usb1: «QEMU    QEMU HARDDISK», 48,0 MB (98304 sectores de 512 octetos), sin tabla: un volumen entero; se puede escribir
  /usb1: exFAT «USBEXFAT», 47,8 MB en 12260 cúmulos de 4 KB, 47,4 MB libres; de leer y escribir
  /usb0p1: FAT32 «USBFAT», 62,0 MB en 127006 cúmulos de 512 octetos, 61,7 MB libres; de leer y escribir
...
ARCHIVOS: 2 discos de prueba (2 escritos); todo bien (183 pruebas)
...
Hispa-64 etapa 6: todo en orden.
/> ver
...
```

Con `prueba=raton` (10 s mirando el puntero) y el monitor de QEMU:

```
Puntero: (522, 404), botones 0, rueda 0 (ratón)
Puntero: (517, 407), botones 0, rueda 1 (ratón)
Puntero: (517, 407), botones 1, rueda 1 (ratón)
Puntero: (511, 191), botones 0, rueda 0 (tableta)
USB: se ha enchufado 1-6: 0627:0001 «QEMU USB Keyboard», USB 2.0, velocidad alta (480 Mbit/s), ...
USB: se ha desenchufado 1-5.3
```

Por UEFI, OVMF deja la BAR del xHCI por encima de 4 GB («xHCI: 00:02.0 1B36:000D en
0xC000004000 (por encima de 4 GB)»), y el núcleo la usa ahí, después de que el
firmware haya usado él el teclado y la memoria.

En las tablas de verdad del ASUS GL553VD, Aml64 encuentra `\_SB.PCI0.I2C0.TPD0`
(en la I2C 00:15.0, por su `_ADR`) con sus candidatos según el BIOS (SYNA2393 en
0x20, 06CB2846, **ELAN1200 en 0x15 a 400 kHz con el descriptor en 0x0001** y
FTE1200) y `\_SB.PCI0.I2C1.TPL1` (la pantalla táctil); «nada sin entender» en sus
14 tablas, con 224 dispositivos.

### Cómo se ha probado

El núcleo ocupa 304 KB (eran 188).

`castel/nucleo64/pruebas.sh`: **96 pruebas, todas bien** (eran 62), unos 23
minutos con el servidor (de ellos, unos 8 son de `ensambla.py`, que con el núcleo
de 83.000 líneas de ensamblador va despacio: da los mismos octetos que NASM). Las
de la etapa 6:

- **el USB** (q35, 4 procesadores, con `escribir`): un concentrador de USB 1.1 con
  el teclado y la tableta detrás (velocidad plena: el extremo 0 de 8 octetos, con
  Evaluate Context), el ratón de alta velocidad y **dos memorias de USB 3**
  (SuperSpeed) hechas por `programas/hazusb.sh`: una con MBR y FAT32 y otra exFAT
  sin tabla; las seis líneas de la lista, los HID por su descriptor (el teclado con
  LED, el ratón con rueda, la tableta de 0 a 32767), los dos discos con sus
  montajes, **ARCHIVOS entero en las dos** (191 comprobaciones) y la etapa 4 igual;
  **desde el anfitrión**, la FAT32 sin quejas de fsck.fat y lo dejado por ARCHIVOS
  con mtools, y el exFAT bien con `miraexfat.py` y lo dejado;
- **dos controladoras a la vez**: el nec-usb-xhci con **MSI** (sin MSI-X) y el
  qemu-xhci **mirando la cola**, una memoria en cada una, escritas por ARCHIVOS;
- **con el monitor de QEMU** (`prueba=raton`): el ratón (lo movido, la rueda y el
  clic, exactos) y las teclas USB; la tableta detrás del concentrador, movida por
  QMP (`input-send-event`: el `mouse_move` del monitor solo mueve en relativo) al
  medio, con el botón derecho, y a la esquina; **enchufar y desenchufar en
  marcha** un teclado (su tecla llega), un ratón detrás del concentrador, y quitar
  el concentrador con lo que cuelga; y `sinusb`;
- **por UEFI**: OVMF deja la BAR del xHCI por encima de 4 GB (0xC000004000) y el
  núcleo la usa ahí, con el teclado, la tableta y la memoria que ha usado antes el
  firmware;
- **el HID y el I2C-HID** (sin controladora I2C en QEMU): los 16 descriptores de
  prueba analizados en cada arranque (los touchpads de verdad de Dell, ELAN y
  Synaptics, la pantalla táctil del XPS 9360, los de QEMU, un ratón con AC Pan y
  un teclado NKRO hechos a mano; sus informes, los descriptores HID de I2C y las
  órdenes), la SSDT de prueba (el ELAN1200 y el Synaptics de su plantilla), la del
  ThinkPad E14 con «NULL», **las tablas de verdad del ASUS GL553VD** (el ELAN1200 en
  0x15 con el descriptor en 0x0001, en la I2C0), `sini2c` y una **BAR sin poner**
  (la del aparato `edu` de QEMU puesta a 0: `asigna_bar` le da 0xFBF00000 y se lee
  bien ahí);
- **HIJOS** con 1, 2, 4 y 8 procesadores (49 comprobaciones: fork, la copia de la
  memoria, execve con argv y envp, wait4 con WNOHANG y -ECHILD, un hijo que falla
  con su señal, los huérfanos, poll y select con plazo, isatty, TCGETS/TCSETS,
  TIOCGWINSZ, O_CLOEXEC); después, «0 procesos, 0 en la tabla, 0 espacios»;
- **el intérprete con las teclas del monitor de QEMU** (343 teclas PS/2, de
  `programas/teclas.py` con el mapa español, en unos 30 s): ver, dir, cd a un disco
  FAT32, mkdir, `echo ... > archivo`, type, cp, EROFS en «/», `HOLA uno dos`,
  `CUENTA 3` (dice el código 30), una orden que no está, «canción ñandú pingüino
  àlex a@b#c», Bloq Mayús, Retroceso, las flechas y la historia, Ctrl+U, Ctrl+C (en
  el indicador y a un programa), Ctrl+D y `salir`, que apaga; desde el anfitrión,
  el archivo copiado y fsck.fat; y **lo mismo con un teclado USB** (q35 sin 8042);
- lo de las etapas 0 a 5, igual (los discos de prueba de la etapa 5 ahora llevan
  además FAT12, dos FAT16 y otra exFAT: **670 comprobaciones de ARCHIVOS** en 7
  volúmenes, fsck.fat en las FAT y miraexfat.py en las exFAT).

Con CASTEL64 y ENSAMB64, el núcleo sale igual, octeto a octeto (el ensamblador y
el binario de 311.296 octetos). La imagen de la carpeta del taller (el disco por
UEFI en SATA, con 4 procesadores y un teclado USB), arrancada en QEMU hasta
«todo en orden», con `ver` y `salir` escritos en el intérprete por el teclado USB.

Lo que QEMU no prueba: **el touchpad I2C de verdad** (QEMU no tiene controladora
DesignWare ni HID sobre I2C: las transferencias, el reloj de cada modelo, los
candidatos del ASUS, el modo ratón; el código está y lo primero que hay que mirar
en el taller es qué dice «I2C-HID:»), el traspaso de la BIOS de verdad, los puertos
de Intel de las series 7 y 8, las controladoras sin direcciones de 64 bits, los
concentradores de USB 2 con traductor (MTT) y los de USB 3 (QEMU solo tiene uno de
USB 1.1), las memorias que tardan en estar listas o de sectores de 4 KB, y los
teclados de los portátiles (cada uno con lo suyo).

### Lo que queda para la etapa 7 (y más adelante)

- **Señales de verdad** (rt_sigaction con sus funciones, kill, Ctrl+C a un
  programa que no llama al sistema), **copiar al escribir** en `fork`, `clone` con
  hilos de POSIX, `futex`: con musl.
- **Los discos que se enchufan en marcha** (una memoria USB después de arrancar:
  hoy se enumera, pero el disco aparece en el próximo arranque) y quitarlos con
  seguridad.
- **ACPICA** (etapa 11): el touchpad con su `_STA`, `_INI`, `_CRS` y `_DSM`
  evaluados (un candidato, no varios), su GpioInt (hoy se lee cada 10 ms), `_PS0`.
- La consola: un cursor visible, borrar la pantalla de verdad (hoy sube el texto),
  las líneas más anchas que la pantalla, dibujar sin quitar las interrupciones.
- Más USB: UAS, los isócronos (sonido, cámaras), varios informes pedidos a la vez,
  Bluetooth, el adaptador de red RTL8153 (etapa 9), el i8042 de los portátiles que
  tienen un «touchpad PS/2» (hoy solo el teclado).
- Los nombres de más de 255 octetos en UTF-8 (exFAT y FAT admiten 255 letras
  UTF-16).

---

## 13. La etapa 7, hecha (24/11/2026): musl y POSIX

### Las decisiones

- **musl tal cual, sin instalar nada.** La 1.2.6 (la estable de musl.libc.org,
  con su firma comprobada) está entera en `terceros/musl/`, con los tres
  parches de seguridad que manda poner su página (CVE-2026-107891 de
  `regcomp`, CVE-2026-40200 de `qsort` y CVE-2026-6042 de `iconv`) y su
  LEEME. Se compila con el gcc del sistema, para x86-64, en `build/musl-obj`
  (`make -j1`), y se instala en `build/musl`: las cabeceras, `libc.a`,
  `libc.so` (que es también el cargador dinámico) y el guion `musl-gcc` de musl,
  que llama al gcc del sistema con lo de ese árbol. Ese es el **compilador
  cruzado** de Hispa-64 desde el servidor: como las llamadas al sistema son las
  de Linux x86-64 (2.6), musl no se ha tenido que tocar ni en una línea. Lo
  hace `programas/hazmusl.sh` (solo la primera vez: unos minutos).
- **Lua 5.5.1**, la herramienta de verdad: MIT, pequeña, en C portable, y
  útil (un lenguaje para guiones). En `terceros/lua/`, sin cambiar nada, se
  compila con `make linux` y `musl-gcc` (estática) y corre desde ORDENES, con
  un guion o a mano. BusyBox no: es GPL-2.0 *solo*, y Hispa es «2.0 o
  posterior»; toybox (0BSD) es la candidata para las órdenes de siempre.
- **Los hilos, en el hilo del núcleo** (Hilos64.Hilo): su número (el tid, de
  la misma cuenta que los procesos, como en Linux), sus registros, su FS, su
  máscara de señales, sus pendientes, su pila de señales, `CLONE_CHILD_CLEARTID`
  y la lista robusta. El proceso tiene la lista de sus hilos (64 como mucho) y
  lo compartido: el espacio, los archivos, las acciones de las señales y las
  pendientes de todo el proceso. `exit` acaba el hilo; el último acaba el
  proceso; `exit_group` (o una señal que lo cierra) marca el proceso y cada
  hilo acaba al volver al anillo 3 o de su llamada (a los que duermen se les
  despierta; a los que corren en otro procesador, un aviso por IPI). `execve`
  con varios hilos deja solo el que la hace (como Linux).
- **Las señales, donde las mira Linux: al volver al anillo 3.** Al acabar
  cada llamada al sistema (`antes_de_volver`) y **al volver de cada
  interrupción** que llegó en el anillo 3: la salida común de las entradas
  (`E64_salida`) guarda los quince registros en un marco como el de `syscall` y
  llama a `al_volver`. Así un `kill` o Ctrl+C le llegan también a un programa
  que no llama nunca al sistema: en el siguiente tic (o en el aviso de otro
  procesador). El marco que se pone en la pila del programa es el de Linux
  (`rt_sigframe`: `pretcode` = `sa_restorer`, el `ucontext` con los registros
  en el orden de `mcontext_t`, la máscara de antes y el puntero a los de x87,
  SSE y AVX, y `siginfo`), alineado como lo pide el ABI; `rt_sigreturn` lo
  deshace y vuelve con `iretq` (para poner también RCX y R11), comprobando
  antes lo que podría hacer fallar al núcleo (RIP fuera de lo suyo, las
  banderas, MXCSR y la cabecera de xsave). Una pendiente de cada número (las
  de tiempo real no se encolan aún).
- **Las esperas se interrumpen.** El hilo que duerme en una espera de las que
  se pueden interrumpir (la consola, `wait4`, un futex, una tubería, dormir,
  `pause`, `sigsuspend`, `poll`) lo dice en `interrumpible`; quien manda la
  señal lo saca de ella y lo despierta. La llamada devuelve ERESTARTSYS (o
  ERESTARTNOHAND), que se vuelve EINTR si se entra en una función sin
  `SA_RESTART`, o se repite (RIP − 2 y RAX = el número) si no hay función o la
  tiene; `nanosleep` da EINTR y lo que quedaba.
- **Los fallos del procesador son señales.** Si el programa tiene una función
  para SIGSEGV, SIGFPE, SIGILL, SIGBUS o SIGTRAP (y no la bloquea), el fallo se
  le entrega al volver (con `si_addr` y `si_code`: SEGV_MAPERR o SEGV_ACCERR,
  FPE_INTDIV, ILL_ILLOPN...); si no, se explica en español y se cierra, como
  desde la etapa 4. Sin función, lo que hace cada señal es lo de Linux (cerrar,
  o nada para SIGCHLD, SIGURG, SIGWINCH y SIGCONT); sin control de trabajos aún,
  SIGSTOP y compañía no paran.
- **futex**, en 64 cubos: la clave es el espacio y la dirección
  (`FUTEX_PRIVATE_FLAG`, lo de siempre en musl) o la dirección física (entre
  procesos); lo de cada uno que espera está en su pila mientras espera, y leer
  el valor y ponerse a esperar se hace con el cerrojo del cubo: un
  `FUTEX_WAKE` no se puede perder entre medias. WAIT, WAKE, WAIT_BITSET,
  WAKE_BITSET, REQUEUE y CMP_REQUEUE, con plazo.
- **fork con copiar al escribir**: `copia_espacio` comparte las páginas, de
  solo leer y con la marca COPIAR (el bit 9 de la entrada), y una tabla de 4
  octetos por marco de la RAM dice cuántos más tienen cada uno (se pide de una
  vez al preparar los procesos: 128 KB con 128 MB). Al escribir (el fallo de
  página, o el núcleo al escribir en la memoria del programa), `rompe_copia`:
  si ya no lo tiene nadie más, el mismo marco de escribir; si no, una copia.
  Soltar una página solo devuelve el marco cuando es el último. Las de
  `MAP_SHARED` llevan la marca COMPARTIDA (el bit 10) y se comparten de
  verdad. La memoria de cada proceso lleva un **mutex** (los fallos de página
  de varios hilos a la vez, `mmap`, `munmap`, `mprotect`, `brk`, `fork`, y las
  copias del núcleo desde y hacia el programa, para que nadie quite una página
  mientras se copia).
- **`clone` con `CLONE_VM` y `CLONE_VFORK`** (el `posix_spawn` de musl, y con
  él `system` y `popen`): el hijo usa el espacio del padre («prestado») y el
  padre espera a que el hijo haga `execve` o acabe; ninguno de los dos lo
  deshace.
- **`mmap` de un archivo copia lo que tiene**, al hacer el `mmap`: con
  `MAP_PRIVATE` es justo lo que pide POSIX, y con `MAP_SHARED` de solo leer
  también, mientras nadie escriba el archivo a la vez; lo de después del final,
  a cero. `MAP_SHARED` de escribir (que lo escrito vaya al archivo) pide la
  caché de páginas compartida con el VFS: aún no (da ENODEV; EACCES si el
  archivo no está abierto para escribir).
- **ELF de posición libre y dinámicos**: un PIE va en 0x555555554000 y su
  cargador (PT_INTERP) en 0x7F0000000000 (sin direcciones al azar aún); se
  empieza en el cargador, con AT_BASE, AT_ENTRY (la del programa), AT_PHDR,
  AT_HWCAP y AT_MINSIGSTKSZ en el vector auxiliar. El cargador de musl es
  `/lib/ld-musl-x86_64.so.1`: en Hispa-64, **/lib, /usr y /bin son la unidad en
  memoria** (donde están los módulos del cargador), y ahí busca también ld-musl
  las bibliotecas (`/lib`, `/usr/lib`), que carga con `open` y `mmap`.
- **AVX con xsave**: si el procesador tiene XSAVE y AVX, OSXSAVE y XCR0 con x87,
  SSE, AVX (y los tres de AVX-512 si están); cada hilo guarda lo que diga
  CPUID 0xD (832 octetos con AVX), alineado a 64, y la señal lo lleva entero en
  su marco. Sin AVX, `fxsave` como antes.
- **Las tuberías** (Tubos64): 64 KB por tubería, PIPE_BUF (4096) de una vez,
  O_NONBLOCK, EPIPE y SIGPIPE, el fin de archivo cuando ya no hay quien
  escriba, contadas por cada descriptor de cada extremo (dup, fork).
- **epoll** (lo que usan los navegadores y casi todo, 2.8): un descriptor
  con la lista de lo que se mira (hasta 64: el descriptor, lo que se pide y el
  dato del programa); `epoll_wait` lo mira como `poll` y duerme como `poll`
  (de 10 en 10 ms si hay tuberías, o hasta que haya teclas; una señal lo
  despierta). EPOLLONESHOT de verdad; EPOLLET, como si no (avisa mientras esté
  listo: no se pierde nada, pero despierta más veces).
- **getrandom**: RDRAND (con sus reintentos), o RDSEED, o, si no hay ninguna
  (el TCG de QEMU con «pc»), lo del TSC mezclado: entonces **no** es azar de
  criptografía, y así se dice aquí.

### Qué hace

Hispa-64 0.7.0. Los módulos nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `procesos.cas` | los hilos (`crea_hilo`, `arranca_clon`, `sal_hilo`, `sal`, `solo_este`), las señales (mandarlas a un proceso o a un hilo, `kill`, `tgkill`, Ctrl+C; sacarlas, entregarlas con su marco, lo que hacen sin función, `rt_sigreturn`; las esperas que se interrumpen), los fallos que son señales, el fallo de página con copiar al escribir y el mutex de la memoria, `fork` con copiar al escribir y con el espacio prestado (`CLONE_VFORK`), el cargador de ELF con PIE y PT_INTERP, xsave |
| `futex64.cas` | `futex`: las esperas por clave, en 64 cubos |
| `tubos64.cas` | `pipe` y `pipe2` |
| (en `sistema.cas`) | `epoll` |
| `espacios.cas` | copiar al escribir (COPIAR, COMPARTIDA, la tabla de compartidos, `rompe_copia`, `suelta_marco_u`), `mapea_u_tal` |
| `entradas.cas` | `al_volver` en la salida de las interrupciones al anillo 3; la vuelta de `syscall` por `iretq` (rt_sigreturn); XSAVE, XCR0 y lo de CPUID para AT_HWCAP |
| `hilos64.cas` | lo de POSIX de cada hilo; `interrumpe` (sacarlo de su espera, o avisar a su procesador) |
| `sistema.cas` | las llamadas nuevas (abajo), `mmap` de archivos y `MAP_SHARED`, `madvise`, las tuberías en `read`, `write`, `poll`, `select`, `fcntl`, `fstat`; Procesos.`antes_de_volver` al acabar cada llamada |
| `tty64.cas` | la espera de la consola se interrumpe con una señal (SA_RESTART) |
| `vfs64.cas`, `unidad64.cas` | /lib, /usr y /bin, la unidad; la unidad, hasta 64 archivos (y 64 módulos del cargador) |
| `prmusl64.cas` | las pruebas de cada arranque con los programas de musl (abajo); «sinmusl» las quita |
| `programas/hazmusl.sh` | musl y Lua en `build/`; los programas de `programas/musl/` |
| `programas/musl/` | `mhola.c`, `libsaludo.c`, `mhilos.c`, `msenales.c`, `mprocesos.c`, `mmapa.c`, `mbucle.c`, `prueba.lua` y `comun.h` |
| `terceros/musl/`, `terceros/lua/` | musl 1.2.6 y Lua 5.5.1, con sus licencias (MIT) y su LEEME |

Las llamadas nuevas: 13 `rt_sigaction` y 14 `rt_sigprocmask` de verdad, 15
`rt_sigreturn`, 22 `pipe`, 25 `mremap` (ENOMEM: musl copia), 28 `madvise`, 34
`pause`, 56 `clone` (hilos; `CLONE_VM` con `CLONE_VFORK`; como `fork`), 60
`exit` (el hilo), 62 `kill`, 95 `umask`, 96 `gettimeofday`, 97 `getrlimit`,
98 `getrusage`, 99 `sysinfo`, 127 `rt_sigpending`, 130 `rt_sigsuspend`, 131
`sigaltstack`, 160 `setrlimit`, 186 `gettid` (el del hilo), 200 `tkill`, 201
`time`, 202 `futex`, 203 y 204 `sched_setaffinity` y `sched_getaffinity`, 218
`set_tid_address` (del hilo), 229 `clock_getres`, 230 `clock_nanosleep`, 234
`tgkill`, 273 y 274 `set_robust_list` y `get_robust_list`, 293 `pipe2`, 302
`prlimit64`, 318 `getrandom`; 213 `epoll_create`, 291 `epoll_create1`, 233
`epoll_ctl`, 232 `epoll_wait`, 281 `epoll_pwait`; `clock_gettime` con los relojes de CPU; y 324,
334, 435 y 439 (`membarrier`, `rseq`, `clone3`, `faccessat2`) dan ENOSYS sin
decirlo (musl se las arregla sin ellas).

Lo que dice (QEMU, q35, por UEFI, 4 procesadores, `-cpu max`; abreviado: de los
dinámicos, solo lo que cambia):

```
musl: los programas de C de hoy, con la biblioteca de C de musl (estáticos, dinámicos con ld-musl y PIE)
  AVX: sí (xsave, XCR0 = 7, 832 octetos por hilo); RDRAND: sí; RDSEED: sí
MHOLA: hola desde musl (printf); estático
  uname: Hispa-64 0.7.0 x86_64 (etapa 7 (musl y POSIX))
  procesadores (sched_getaffinity): 4
  (esto va por stderr)
MHOLA: todo bien (19 pruebas)
Programa «MHOLA uno dos»: acaba con el código 0, como debe (en 747 ms)
MHOLA: hola desde musl (printf); dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000
  libsaludo.so: hola (42)
MHOLA: todo bien (20 pruebas)
MHOLA: hola desde musl (printf); estático de posición libre, en 0x555555554000
MHOLA: todo bien (19 pruebas)
MHILOS: los hilos de POSIX de musl; estático
  8 hilos que suman 2000 veces con un mutex: 16000 (exacto); tids de 77 a 84
  un productor y 8 consumidores (pthread_cond_wait, signal y broadcast): la suma, 2001000 (exacta)
  pthread_cond_timedwait de 50 ms: ETIMEDOUT en 55 ms
  AVX: 8 hilos con ymm0 a ymm7 llenos, cediendo el procesador 40 veces: intactos
MHILOS: todo bien (26 pruebas)
MHILOS: los hilos de POSIX de musl; dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000
  8 hilos que suman 2000 veces con un mutex: 16000 (exacto); tids de 111 a 118
  pthread_cond_timedwait de 50 ms: ETIMEDOUT en 51 ms
MHILOS: todo bien (26 pruebas)
MSENALES: las señales de verdad; estático
  raise y kill: la función de la señal, con su siginfo; la coma flotante, intacta
  sigprocmask: bloqueada no llega (sigpending la tiene); al desbloquearla, llega
  los fallos (SIGSEGV en 0x10 y en su código, SIGFPE, SIGILL), atendidos y salidos con siglongjmp
  sigaltstack y SA_ONSTACK: la función corre en la pila de las señales
  read de una tubería interrumpido: con SA_RESTART se repite; sin él, EINTR
  SIGCHLD al acabar un hijo: CLD_EXITED, con su pid y su código
  un hijo que no llama al sistema, cerrado con SIGTERM y con SIGINT
  SIG_IGN; SIGPIPE: ignorada, EPIPE; sin ignorarla, cierra el proceso
  pthread_kill (tgkill): la señal la atiende el hilo 153
MSENALES: todo bien (26 pruebas)
MSENALES: las señales de verdad; dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000
  pthread_kill (tgkill): la señal la atiende el hilo 163
MSENALES: todo bien (26 pruebas)
MPROCESOS: fork, execve, wait, tuberías y posix_spawn; estático
  fork con 16 MB: el hijo los lee y los cambia (copiar al escribir); el padre no ve sus cambios, ni el hijo los del padre
  100 KB por una tubería (y la suma de vuelta por otra, y el fin de archivo)
  epoll de una tubería: el plazo, EPOLLIN con su dato, EPOLLONESHOT, EPOLLHUP, EPOLL_CTL_DEL
  fork, dup2 y execve de /MHOLA: «MHOLA (por una tubería): estático, argc 2»
  posix_spawn (clone con CLONE_VM y CLONE_VFORK) de /MHOLA, con su salida por una tubería; y de uno que no está, ENOENT
  (el hijo de un proceso con 2 hilos: sigue con uno)
  fork y execve con varios hilos; cinco hijos con wait
MPROCESOS: todo bien (24 pruebas)
MPROCESOS: fork, execve, wait, tuberías y posix_spawn; dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000
MPROCESOS: todo bien (24 pruebas)
MMAPA: mmap de archivos y memoria compartida; estático
  mmap de 46464 octetos del programa: MAP_PRIVATE (de leer, con desplazamiento, de escribir sin cambiar el archivo) y MAP_SHARED de solo leer
  MAP_SHARED anónima: padre e hijo suman a la vez con atómicos: 40000 (exacto)
  munmap, mprotect (PROT_NONE y otra vez de leer) y MADV_DONTNEED, con SIGSEGV atendida; 64 MB tocados
MMAPA: todo bien (16 pruebas)
MMAPA: mmap de archivos y memoria compartida; dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000
MMAPA: todo bien (16 pruebas)
LUA: Lua 5.5 en Hispa-64 (con musl, sin cambiar nada)
LUA: todo bien (16 pruebas); hoy es 24/11/2026
Programa «LUA /PRUEBA.LUA uno dos»: acaba con el código 0, como debe (en 1074 ms)
Después de musl: 0 procesos, 0 en la tabla, 0 espacios, 0 tablas de programas, 0 tuberías; 74 hilos creados, 34 señales entregadas, 6927 esperas de futex, 20812 páginas compartidas al bifurcar (8360 copiadas al escribir, 193 sin copiar)
  la memoria: la de antes; el montón: 16 bloques (los de antes); las pilas: 15 (las de antes)
Hispa-64 etapa 7: todo en orden.
```

### Cómo se ha probado

El núcleo ocupa 336 KB (eran 304).

`castel/nucleo64/pruebas.sh`: **101 pruebas, todas bien** (eran 96), unos 29
minutos con el servidor. Las de la etapa 7:

- **musl y Lua se compilan** la primera vez (`programas/hazmusl.sh`: `configure`
  y `make -j1` en `build/musl-obj`, unos cinco minutos; Lua, con `make linux`
  en `build/lua-obj`) y los programas de prueba van como módulos, con el
  cargador dinámico (`ld-musl-x86_64.so.1`, la `libc.so` de musl) y
  `libsaludo.so`: la unidad en memoria tiene 25 archivos;
- **por multiboot con 1 procesador** («pc», 128 MB), **4** (q35) y **8**
  (`-cpu max`: con AVX), y **por UEFI** (OVMF y GRUB) **con 1** (128 MB) **y
  con 4** (`-cpu max`, 3 GB): en todas (`e7_bien`), **MHOLA** tres veces
  (estático; dinámico, con ld-musl en 0x7F0000000000, el programa en
  0x555555554000 y `libsaludo.so` cargada por ld-musl con `open` y `mmap`; y
  estático de posición libre): printf con todos sus formatos, strtod, malloc
  de 400 KB y realloc a 16 MB (musl prueba `mremap` y copia), qsort de
  100.000, 1000 malloc y free, calloc, time, nanosleep de 20 ms, fopen y fgets,
  ENOENT, uname, getpid y gettid, sysconf (el número de procesadores, con
  `sched_getaffinity`), isatty, getrandom; **MHILOS** dos veces (estático y
  dinámico): 8 hilos que suman con un mutex (16000, exacto), cada uno con su
  TLS y su tid, pthread_join con lo que devuelven, un productor y 8
  consumidores con `pthread_cond` (la suma, exacta), semáforos y una barrera,
  un hilo suelto que acaba con `pthread_exit`, `pthread_cond_timedwait` de 50
  ms (ETIMEDOUT a su hora) y, con AVX, 8 hilos con ymm0 a ymm7 llenos que ceden
  el procesador y dan vueltas sin llamar al sistema: intactos; **MSENALES**
  dos veces: raise y kill con su siginfo (SI_TKILL, SI_USER, si_pid), la coma
  flotante intacta al volver de la señal, la máscara (bloqueada no llega,
  sigpending la tiene, al desbloquearla llega), SIGSEGV en 0x10 (SEGV_MAPERR)
  y al escribir en su código (SEGV_ACCERR), SIGFPE (FPE_INTDIV) y SIGILL
  (ILL_ILLOPN) atendidas y salidas con siglongjmp, sigaltstack con
  SA_ONSTACK, `read` de una tubería interrumpido (con SA_RESTART se repite;
  sin él, EINTR), nanosleep interrumpido (EINTR y lo que quedaba), SIGCHLD
  (CLD_EXITED, si_pid, si_status), **un hijo que solo cuenta, sin llamar al
  sistema, cerrado con SIGTERM y con SIGINT**, sigsuspend (y la máscara de
  antes al volver), SIG_IGN, SIGPIPE ignorada (EPIPE) y sin ignorar (cierra al
  hijo), pthread_kill (la atiende ese hilo); **MPROCESOS** dos veces (24 pruebas): fork con
  16 MB (el hijo los lee y los cambia; el padre no ve sus cambios, ni el hijo
  los del padre: copiar al escribir), 100 KB por una tubería y la suma de
  vuelta por otra, el fin de archivo, poll de una tubería, fork + dup2 +
  execve de /MHOLA con su salida por una tubería, **posix_spawn** (clone con
  CLONE_VM y CLONE_VFORK) con su salida y de uno que no está (ENOENT),
  pipe2 con O_CLOEXEC (cerrado en el programa nuevo), cinco hijos con wait y
  luego ECHILD, fork con dos hilos y execve con tres (los otros acaban) y epoll de una tubería (el plazo, EPOLLIN con su
  dato, EPOLLONESHOT, EPOLLHUP, EPOLL_CTL_DEL);
  **MMAPA** dos veces: mmap del propio programa (MAP_PRIVATE de leer, con
  desplazamiento, de escribir sin cambiar el archivo, MAP_SHARED de solo leer,
  EACCES al pedir MAP_SHARED de escribir con O_RDONLY), un archivo corto (lo de
  después del final, a cero), MAP_SHARED anónima entre padre e hijo (40000
  sumas con atómicos, exactas), munmap y mprotect con SIGSEGV atendida,
  MADV_DONTNEED, 64 MB tocados y soltados; **Lua** con PRUEBA.LUA (16
  pruebas: los argumentos, string.format, utf8, table.sort de 10.000, las
  clausuras, las corrutinas, pcall, gsub, las cuentas, os.time, io.open, load
  y el recolector); y **después, nada de más**: 0 procesos, 0 espacios, 0
  tablas, 0 tuberías, y la memoria, el montón y las pilas, los de antes;
- **el intérprete con las teclas del monitor de QEMU**: además de lo de la
  etapa 6, `LUA /PRUEBA.LUA uno dos`, **Lua a mano** (`LUA`, su saludo,
  `print(6 * 7, "ñandú")` da «42 ñandú», y Ctrl+D) y **Ctrl+C a MBUCLE**, que
  da vueltas sin llamar nunca al sistema: «(MBUCLE se ha cerrado por la
  señal 2, SIGINT: Ctrl+C)»;
- las vueltas que no necesitan los programas de musl (sin HPET, con 2
  procesadores, mwait, 3 y 8 GB, los discos, el USB, UEFI con 8 GB...) llevan
  «sinmusl»; lo de las etapas 0 a 6, igual (HIJOS, con `fork` ahora de copiar
  al escribir, igual de bien).

`SOLO=castel64` (con CASTEL64 y ENSAMB64 el núcleo sale igual, octeto a
octeto, y CASTEL32 con corre32 también): **80 bien y 0 mal** (36 minutos; dentro,
`nucleo64/pruebas.sh` con CASTEL64 y ENSAMB64: 102 bien y 0 mal). Al hacerlo
salió que la línea de cada módulo del cargador se cortaba a 63 octetos (con
`-initrd` y una carpeta de trabajo de ruta larga, los nombres de la unidad
quedaban en «A», «C»...): ahora, hasta 255.

Las imágenes de la carpeta del taller
(`Pruebas/Pendientes/VirtualBox/Hispa-64-etapa-7/`): el disco por UEFI en SATA
(q35, 4 procesadores, `-cpu max`), arrancado en QEMU hasta «todo en orden» y,
en el intérprete, `LUA` a mano (`print(6 * 7, "ñandú")`: «42 ñandú»), Ctrl+D,
`MBUCLE` y Ctrl+C («se ha cerrado por la señal 2») y `salir`; y el CD por la
BIOS, hasta «todo en orden».

Con varios procesadores, el TCG de QEMU hace muy caro lo que los hilos se
esperan unos a otros (cada FUTEX_WAKE que despierta a uno de otro procesador es
un IPI y un `hlt`): MHILOS tarda de 0,8 s con uno a 4 s con cuatro, y por UEFI
con la pantalla del GOP una vez ha llegado a 32 s; en un equipo de verdad son
milisegundos.

Lo que QEMU no prueba: AVX-512 (el TCG de QEMU 8.2 no lo tiene: XCR0 = 7, 832
octetos por hilo), PCID con varios hilos, y los procesadores híbridos.

### Lo que queda para la etapa 8 (y más adelante)

- **La caché de páginas compartida con el VFS**: `mmap` de archivos sin copiar
  (las páginas, al tocarlas, y las mismas para todos los que las lean),
  `MAP_SHARED` de escribir (que lo escrito vaya al archivo, con `msync`), y
  los ejecutables y las bibliotecas compartidas de verdad entre procesos (hoy
  cada uno tiene su copia, compartida solo entre un padre y sus hijos de fork).
- **Lo que le falta a POSIX**: `rt_sigtimedwait` (`sigwait`), las señales de
  tiempo real encoladas (hoy, una pendiente de cada número), `setitimer` y
  `alarm`, el control de trabajos (SIGSTOP, SIGTSTP, SIGCONT de verdad; los
  grupos en primer plano con Ctrl+Z), la lista robusta recorrida al acabar
  un hilo, `/dev/null`, `/dev/zero` y `/proc` (lo que miran muchas
  herramientas), `mremap`, `epoll` con EPOLLET de verdad (hoy avisa mientras
  esté listo) y sin mirar las tuberías de 10 en 10 ms (también `poll`), `eventfd`, `timerfd` y `signalfd`
  (los navegadores), los enlaces (`symlink`, `readlink`), los permisos y los
  usuarios.
- **La tabla de los descriptores, con su cerrojo**: hoy dos hilos que abren y
  cierran archivos a la vez pueden pisarse (musl no lo hace en sus pruebas;
  los navegadores, sí).
- **Más herramientas de verdad**: toybox (0BSD), SQLite (dominio público),
  `make`, y las pruebas de libc-test de musl en cada arranque; un
  `musl-gcc` con `-static-pie` (hoy, a mano).
- **Direcciones al azar** (ASLR) para la pila, los PIE, el cargador y mmap.
- Los **discos que se enchufan en marcha** (de la etapa 6) y quitarlos con
  seguridad.
- **Gráficos, ventanas y la oficina** (la etapa 8 del plan): el compositor, el
  ratón, la letra con suavizado y la oficina de Hispa-Pentium; con musl, las
  bibliotecas de C de siempre (FreeType, libpng, zlib) se pueden traer ya.

---

## 14. La etapa 8, hecha (24/11/2026): la pantalla para los programas, las ventanas y la oficina

### Las decisiones

- **La consola la dibuja un hilo, con las interrupciones puestas.** Escribir
  en la consola (con el cerrojo de la consola, sin interrupciones) ya solo
  cambia el texto y apunta, por cada fila, de qué casilla a qué casilla hay
  que volver a dibujar (un `nat64` por fila, que el hilo toma y deja vacío de
  una vez con `xchg`: nada se pierde); el texto es un **anillo de filas**
  (subir es mover el principio, sin copiar). El hilo «pantalla» mira cada 20
  ms si hay algo y lo dibuja con un mutex que duerme, sin ningún cerrojo de
  espera activa. Antes de que haya hilos, y cuando Hispa-64 se para, se
  dibuja al momento, como antes. Con eso, **el plazo del aviso de vaciar la
  TLB vuelve a 2 s** (en la etapa 6 se subió a 10 s porque un procesador
  podía pasarse más de 2 s dibujando con las interrupciones quitadas).
- **El cursor se ve**: una raya de dos filas de la letra debajo de su
  casilla, de la tinta con la que se escribe (se ve por la forma, no por el
  color); `ESC [ ? 25 l` y `h` lo quitan y lo ponen. **Borrar la pantalla
  es borrar** (`ESC [ 2 J`, también `0 J`, `1 J` y `K`), y `ESC [ fila ; col
  H` y las flechas de VT100 (`A`, `B`, `C`) mueven el cursor.
- **Los dispositivos, los de Linux** (`disp64.cas`), para que los programas
  gráficos no necesiten llamadas propias:
  - **`/dev/fb0`** (fbdev): `FBIOGET_VSCREENINFO`, `FBIOGET_FSCREENINFO`,
    `FBIOPUT_VSCREENINFO` (sin cambiar de modo), `FBIOPAN_DISPLAY` y `mmap`,
    con **doble búfer**: lo que da `mmap` mide el doble (`yres_virtual` = 2 ×
    `yres`): la mitad de arriba es la pantalla (con escritura combinada) y la
    de abajo un búfer en la RAM; `FBIOPAN_DISPLAY` con `yoffset = yres`
    copia el de abajo a la pantalla (el GOP no sabe cambiar de búfer: se
    copia) y **`FBIO_HISPA_COPIA` (0x46E0, propio)** copia solo un
    rectángulo (cuatro `uint32_t`: x, y, ancho, alto), lo que ha cambiado.
    El primer programa que pone la pantalla en su memoria **la tiene** (otro
    recibe EBUSY) y la consola deja de dibujar (guarda lo escrito); al
    acabar ese programa, la consola se pinta entera otra vez. Las páginas de
    la pantalla llevan en sus tablas la marca **DISPOSITIVO** (el bit 11): no
    son de la RAM y nunca se sueltan ni se cuentan; las marcas de caché (la
    PAT) se respetan al cambiar los permisos.
  - **`/dev/input/event0`** (evdev): la `struct input_event` de Linux (24
    octetos); `EV_KEY` con los códigos de Linux (`KEY_*` desde los usos de
    HID; 1 pulsada, 0 soltada, 2 repetida) y `BTN_LEFT`, `BTN_RIGHT`,
    `BTN_MIDDLE`; **`EV_ABS` con `ABS_X` y `ABS_Y` en puntos de la
    pantalla** (venga de un ratón, de una tableta o del touchpad: el núcleo
    ya lleva la posición del puntero); `EV_REL` con `REL_WHEEL`; `EV_SYN`; y
    uno propio, **`EV_LETRA` (0x1E)**: la letra ya hecha con el mapa español
    del núcleo (acentos muertos, AltGr, mayúsculas, Bloq Mayús), en Unicode,
    o el control (13 Intro, 127 Retroceso, 9 Tab, 27 Esc, Ctrl+A..Z = 1..26):
    así los programas no repiten el mapa del teclado. Cada descriptor tiene
    su cola de 1024 sucesos; `EVIOCGRAB` hace que las teclas no vayan a la
    consola; `EVIOCGVERSION`, `EVIOCGID`, `EVIOCGNAME`; `read` espera (o
    EAGAIN con O_NONBLOCK) y `poll`, `select` y `epoll` lo miran (de 10 en
    10 ms, como las tuberías). Los avisos los da el ratón con su cerrojo
    tomado: por eso no despiertan a nadie (nada de tomar el cerrojo del
    planificador desde ahí).
  - **`/dev/shm/NOMBRE`**: memoria compartida con nombre, lo que usa
    `shm_open` de musl (`open`, `ftruncate`, `mmap` con `MAP_SHARED` de leer
    y escribir, `fstat`, `unlink`), **entre procesos que no son padre e
    hijo**. El objeto guarda sus marcos (y cuenta como uno más que los
    tiene, con la tabla de «compartidos» de la etapa 7); cada `mmap` suma
    uno; `unlink` le quita el nombre y se suelta cuando ya nadie lo tiene
    abierto, y cada marco, cuando ya nadie lo tiene puesto. Hasta 64 objetos
    de 128 MB.
  - **`/dev/null` y `/dev/zero`**, que pedían muchas herramientas.
- **El servidor de ventanas, un programa** (VENTANAS, en C con musl, en el
  anillo 3), no parte del núcleo: si falla, se cierra él y vuelve la
  consola. Compone en el búfer de atrás de `/dev/fb0` y copia a la pantalla
  solo los rectángulos que cambian. **El protocolo** (`hv.h`) es por
  memoria compartida y futex entre procesos: `/dev/shm/hispa-ventanas` con
  lo que mide la pantalla, el portapapeles y 32 huecos de ventana (el
  programa toma uno con `cmpxchg`); los puntos de cada ventana, en otra
  memoria compartida del programa (`/dev/shm/hv-PID-N`) que el servidor pone
  de solo leer en la suya; lo que pide el programa (título, maximizar,
  centrar, cerrar, un menú emergente, un búfer nuevo, lo que ha pintado),
  bits que el servidor toma de una vez; los sucesos, una cola en el hueco
  con su futex. Un programa que acaba sin cerrar su ventana se ve (`kill`
  con la señal 0 da ESRCH) y se le quita. Sin tuberías ni sockets: no hacía
  falta nada más del núcleo.
- **El escritorio, al estilo del de Hispa-Pentium**: el tapiz (azul, con
  olas y «Hispa-64»), la barra de abajo con el botón **Inicio** (verde,
  redondeado), un botón por ventana (la activa, subrayada; pulsarlo la trae
  delante o la minimiza) y el reloj; el **menú Inicio** con los programas
  que hay (Pluma, Cuentas, Notas) y «Salir del escritorio» (si un programa
  pregunta si se guarda lo cambiado, no se sale); la tecla del logo o
  Ctrl+Esc lo abren. Las ventanas: título (la activa, **oscura, en negrita
  y con una raya clara debajo**; las demás, claras: se distinguen por la
  luz y la forma, no por el color, para Carlos), los botones de minimizar,
  maximizar y cerrar **dibujados** (_ □ X), arrastrarlas por el título,
  cambiarles el tamaño por la esquina de abajo a la derecha (con sus tres
  rayitas), el doble clic en el título, Alt+F4, el foco al pulsar, el doble
  y el triple clic, la rueda, los menús emergentes de los programas
  (`so_menu`), la forma del puntero (flecha o la I del texto) y el
  portapapeles. Las letras, **las DejaVu con suavizado** de la oficina
  (`comun/letras.c` y `lienzo.c`).
- **La oficina, tal cual**: `castel/nucleo32/oficina/comun/so_hispa64.c` es
  la capa «so» de Hispa-64 (la memoria y los archivos como
  `so_anfitrion.c`, con las unidades de DOS: **`C:` es el disco de
  `$HISPA_C`, o el que tenga la carpeta DOCUMENT, o el primero que no sea
  el del arranque**; la ventana, con el protocolo de VENTANAS). Con ella,
  **Pluma 2 y Cuentas 2 se compilan sin cambiar ni una línea** con
  `musl-gcc` (estáticas: 0,8 MB cada una con sus letras). Y **NOTAS**, un
  bloc de notas nuevo y sencillo con la misma capa (UTF-8, la DejaVu Sans
  Mono, Ctrl+G guarda).
- **`escritorio`** en la línea del núcleo arranca VENTANAS en vez del
  intérprete (al salir de él, el intérprete); en el menú de GRUB es la
  primera opción (y otra con `escribir`, para guardar en los discos de
  prueba). Desde el intérprete: `VENTANAS`, o `VENTANAS NOTAS PLUMA` (los
  programas, arrancados al empezar; `NOTAS=/sata1/A.TXT`, con su archivo).
- Al hacerla salió **un fallo de la etapa 7 en las tuberías**: `cierra_`
  soltaba el cerrojo para despertar a los que esperan y lo volvía a tomar
  para ver si se soltaba la tubería; dos que cerraban a la vez (el
  `execve` con O_CLOEXEC del hijo de `posix_spawn` y el `close` del padre)
  podían soltarla dos veces (el núcleo se paraba en `Monton64.libera`). Ahora
  se decide con el cerrojo tomado, y mientras se despierta cuenta como «en
  uso».
- Y otro de la etapa 1: **las zonas apartadas de la memoria física** (el
  núcleo, la información del cargador, sus módulos, la pantalla) eran 32
  como mucho y las de más se perdían sin decir nada; con los 30 módulos de
  ahora, los últimos (`libsaludo.so`) se daban como memoria libre y se
  pisaban. Ahora son 96, las seguidas se juntan en una, y si no caben se
  para diciéndolo.
- Y uno de la etapa 4, que salió al pasar la batería con el servidor
  cargado: **`p.hilo` se ponía después de encolar el primer hilo** de un
  proceso (en `lanza` y en `fork`). El hilo puede correr y acabar en otro
  procesador en cuanto está en la cola: un programa que fallaba al momento
  (MALO, con 4 u 8 procesadores) se veía como «un hilo más», se soltaba
  solo, y `espera_proceso` hacía `une` de un hilo ya soltado: se quedaba
  esperando para siempre (los procesadores, todos en `hlt`) o lo liberaba
  dos veces. Ahora `crea_de_programa` lo apunta antes de encolarlo (y
  `vivos` se suma antes). Con tres QEMU a la vez (8, 8 y 4 procesadores),
  24 arranques de 24 bien; el núcleo de la etapa 7, en las mismas, fallaba
  en la mitad.
- Y una carrera de la propia prueba de MSENALES: el hijo que debía morir
  por SIGPIPE podía escribir antes de que el padre cerrase su lado de
  leer (con 8 procesadores, pasaba); ahora se cierra antes del `fork`.

### Qué hace

Hispa-64 0.8.0. Los módulos y programas nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `pant64.cas` | la consola: el anillo de filas, lo pendiente por fila, el hilo «pantalla», el cursor, borrar, mover el cursor, el modo gráfico |
| `disp64.cas` | `/dev/fb0` (con el búfer de atrás), `/dev/input/event0`, `/dev/shm`, `/dev/null`, `/dev/zero` |
| `sistema.cas` | los dispositivos en `open`, `read`, `write`, `close`, `dup`, `fcntl`, `fstat`, `stat`, `ftruncate`, `mmap`, `unlink`, `ioctl`, `poll`, `select`, `epoll`; uname 0.8.0 |
| `espacios.cas`, `procesos.cas` | la marca DISPOSITIVO; el núcleo no toca la pantalla de un programa por el mapa directo; al acabar un proceso, Disp64 lo sabe (la pantalla vuelve a la consola) |
| `teclas64.cas`, `raton64.cas` | los sucesos de `/dev/input/event0`; con EVIOCGRAB, las letras no van a la consola |
| `tty64.cas` | `ESC [ J`, `K`, `H`, `A`, `B`, `C`, `? 25 h/l` |
| `smp64.cas` | el aviso de la TLB, 2 s otra vez |
| `tubos64.cas` | la carrera al cerrar (arriba) |
| `hilos64.cas`, `procesos.cas` | `crea_de_programa` apunta el hilo antes de encolarlo (arriba) |
| `fisica64.cas` | las zonas apartadas, hasta 96 (arriba) |
| `hispa64.cas` | el hilo «pantalla», la opción `escritorio`, 0.8.0 |
| `programas/ventanas/` | `hv.h` (el protocolo), `hdisp.h` (fbdev y evdev para musl), `ventanas.c` (VENTANAS), `notas.c` (NOTAS) |
| `programas/hazventanas.sh` | VENTANAS, NOTAS, PLUMA y CUENTAS, con musl y la biblioteca común de la oficina (los objetos, en `build/ventanas-obj`) |
| `programas/musl/mdisp.c` | MDISP: las pruebas de los dispositivos (en cada arranque) y `MDISP sucesos N` |
| `nucleo32/oficina/comun/so_hispa64.c` | la capa «so» de la oficina para Hispa-64 |
| `pantallazo.py` | el comparador: `foto`, `cuenta` (los puntos de un color en un rectángulo), `oscuros`, `difiere` |
| `programas/teclas.py` | `{ctrl-LETRA}`, `{alt-f4}`, `{logo}`, `{ctrl-esc}` |


Lo que dice al arrancar (lo nuevo; QEMU, q35, por UEFI):

```
MDISP: los dispositivos (/dev/shm, /dev/fb0, /dev/input/event0, /dev/null, /dev/zero); estático
  /dev/shm: 256 KB compartidos con otro programa (execve), por su nombre
  /dev/fb0: 1280x800, 32 bits, 5120 octetos por línea, 8000 KB (con el búfer de atrás)
  /dev/input/event0: «Hispa-64: teclado y puntero»
MDISP: todo bien (29 pruebas)
```

Y en el escritorio (la salida de VENTANAS, por el puerto serie):

```
VENTANAS: en marcha: 1280x800, 1280 puntos por línea; el protocolo en /dev/shm/hispa-ventanas (293 KB)
VENTANAS: arranca /NOTAS (proceso 4)
VENTANAS: ventana nueva «Notas - NOTA.TXT» del proceso 4: 768x459
NOTAS: guardado (46 octetos)
VENTANAS: ventana «Notas - NOTA.TXT» movida a (240, 148)
VENTANAS: menú Inicio abierto
VENTANAS: arranca /PLUMA (proceso 5)
VENTANAS: ventana nueva «Pluma» del proceso 5: 1152x689
pluma: guardado C:\DOCUMENT\carta.PLU (PLU)
VENTANAS: Alt+F4: cerrar «carta.PLU - Pluma»
cuentas: guardado C:\DOCUMENT\libro.HOJ
VENTANAS: salir del escritorio
VENTANAS: fuera; la pantalla vuelve a la consola
```

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **105 pruebas, todas bien** (eran 101),
unos 31 minutos con el servidor. Lo de la etapa 8:

- **MDISP en cada arranque** (con las demás de musl, por multiboot sin
  pantalla —`/dev/fb0` da ENXIO, como debe— y por UEFI con ella): `/dev/null`
  y `/dev/zero`; **`/dev/shm` entre dos programas que no son padre e hijo**
  (el otro es el mismo MDISP arrancado con `execve`, que la abre por su
  nombre, comprueba los 256 KB y escribe los suyos, que el primero ve),
  O_EXCL (EEXIST), `shm_unlink` (luego ENOENT), `ftruncate` más corto con
  ella puesta; `/dev/fb0`: los dos ioctl, `mmap` de la pantalla y del búfer
  de atrás, **otro proceso no puede tenerla a la vez (EBUSY)**, un dibujo en
  el búfer de atrás copiado con `FBIO_HISPA_COPIA` y comprobado en la
  pantalla, `FBIOPAN_DISPLAY`; `/dev/input/event0`: EVIOCGNAME,
  EVIOCGVERSION, EAGAIN, `poll` con plazo, EVIOCGRAB. Y después, **nada de
  más**: «Después de musl» comprueba también que no queda memoria
  compartida, y la memoria (con el búfer de atrás ya soltado), la de antes.
- **Por UEFI, con el teclado del monitor de QEMU y la tableta USB por QMP**
  (una sola vuelta de unos 3 minutos, con un disco FAT32 con DOCUMENT y otro
  exFAT hecho con hazexfat.py):
  - `MDISP sucesos 7`: **la a** (KEY_A pulsada, EV_LETRA 97, KEY_A soltada),
    **la tableta en (640, 400)** (EV_ABS exactos) y **la ñ** (KEY_SEMICOLON:
    el sitio de la ñ);
  - `VENTANAS NOTAS=/sata2/NOTA.TXT`: escribir «Hola, exFAT: ñandú y
    pingüino.», Intro y otra línea, Ctrl+G: **NOTA.TXT en el disco exFAT,
    comprobado con miraexfat.py** (el volumen bien y lo escrito, con ñ y ü);
    el pantallazo: el título de la activa (unos 17.000 puntos del azul
    oscuro), la letra (cientos de puntos oscuros) y el botón Inicio;
  - **arrastrar la ventana** por el título con la tableta (de (300, 33) a
    (500, 133)): «movida a (240, 148)», y en el pantallazo el título está
    donde debe (y cambian unos 340.000 puntos);
  - **el menú Inicio con el ratón** (en el pantallazo, su cabecera) y desde
    él **Pluma 2**: escribir, Ctrl+G, «carta» e Intro: **DOCUMENT/carta.PLU
    en el disco FAT32** (1758 octetos); el pantallazo: la página blanca y lo
    escrito; Alt+F4 («pluma: adiós»);
  - **Cuentas 2** desde el menú: 12, 30 y `=A1*A2+1` (en el pantallazo, las
    cifras de A1 a A3), Ctrl+G, «libro»: **DOCUMENT/libro.HOJ**; Alt+F4;
    `fsck.fat -n` sin quejas;
  - **salir del escritorio** desde el menú: la consola vuelve entera (unos
    27.000 puntos grises en el pantallazo); **`cls` la borra de verdad**
    (quedan 32 puntos: «/> » y **el cursor, una raya de 8 × 2 justo debajo
    de la casilla 3**).
- Lo de las etapas 0 a 7, igual (las cuentas de la unidad en memoria, 30
  archivos ahora; uname 0.8.0); el aviso de la TLB con su plazo de 2 s otra
  vez, sin pasarse en ninguna de las vueltas (con varios procesadores, por
  UEFI y con MALO a la vez).

`SOLO=castel64` (con CASTEL64 y ENSAMB64 el núcleo sale igual, octeto a
octeto): **80 bien y 0 mal** (36 minutos; dentro, `nucleo64/pruebas.sh` con
CASTEL64 y ENSAMB64: 106 bien y 0 mal). Una primera pasada, a la vez que
los arranques del CD y del disco de la entrega y las pruebas de otras
sesiones, dio 79 y 1: tres cosas de tiempos con el servidor muy cargado
(un «dormir» que se pasó 72 ms, una tecla del monitor perdida); repetida
sin nada más mío a la vez, todo bien.

Los pantallazos se comprueban por lo que tienen (cuántos puntos de un color
en cada sitio, cuántos oscuros, cuántos cambian de uno a otro), no punto a
punto con uno guardado: el reloj de la barra cambia, y así una mejora del
dibujo no rompe las pruebas.

Las imágenes de la carpeta del taller
(`Pruebas/Pendientes/VirtualBox/Hispa-64-etapa-8/`): el disco por UEFI (q35, 2 procesadores,
`-cpu max`, la tableta USB), arrancado en QEMU con la entrada 1 hasta el
escritorio y el menú Inicio abierto con Ctrl+Esc (en el pantallazo: Pluma,
Cuentas, Notas y «Salir del escritorio»); y el CD por la BIOS, hasta el
escritorio también («VENTANAS: en marcha: 1280x800»). En la carpeta, un
LEEME.TXT con cómo crear la máquina, qué probar y qué devolver si falla
(el puerto serie a un archivo, una foto y el VBox.log).

Con varios procesadores y el servidor cargado salió el fallo de `p.hilo`
(arriba): la primera pasada dio 101 bien y 4 mal (todo en la vuelta de 8
procesadores: el de MSENALES), la segunda 96 y 9 (dos vueltas colgadas en
MALO); reproducido con tres QEMU a la vez y un guion que, si la salida se
para 40 s, saca los registros por el monitor (los procesadores, todos en
`hlt`), y también con el núcleo de la etapa 7. Arreglado: 105 y 0.

### Lo que queda para la etapa 9 (y más adelante)

- **La red** (la etapa 9 del plan): los drivers de cable (Realtek
  8111/8168, Intel I219 y e1000e en QEMU, USB RTL8153), TCP/IP con DHCP y
  DNS, `socket`, `connect`, `bind`, `accept` de POSIX (con `poll` y
  `epoll`), y TLS con BearSSL como en Hispa-Pentium; se verá con una
  descarga por HTTPS, NTP y SSH. La Wi-Fi (Intel AX201/AX211), en paralelo.
  `getrandom` ya está; faltan `/dev/urandom`, `eventfd` y `timerfd` (los
  piden las bibliotecas de red y los navegadores).
- **Despertar en vez de mirar**: `/dev/input/event0`, `poll`, `epoll` y el
  servidor de ventanas miran de 10 en 10 ms; con la red hará falta una
  espera que despierte desde los drivers (sin el cerrojo del ratón tomado).
- **El lector de PDF y abrir docx y xlsx de verdad en el taller**: Pluma y
  Cuentas ya los leen (su código es el de Hispa-Pentium); falta probarlos
  con archivos del taller y el lector de PDF (Hispa-PDF) con su capa «so».
- **El touchpad y el ratón del taller en el escritorio**: en QEMU va la
  tableta; el touchpad I2C-HID y los ratones USB dan EV_ABS igual (el núcleo
  lleva la posición), pero falta verlo en los portátiles. El ratón PS/2
  aún no está (en VirtualBox, «Tableta USB»).
- El dibujo con **SIMD** (copiar y mezclar con SSE2/AVX2), la
  **transparencia** de las ventanas y las sombras; **cambiar el tamaño**
  también por los bordes (hoy, la esquina); más **formas del puntero**.
- Una **consola en una ventana** (un emulador de terminal sobre `/dev/pts`):
  hoy, para volver al intérprete hay que salir del escritorio.
- **La caché de páginas compartida** (de la etapa 7): `mmap` de archivos sin
  copiar y los ejecutables compartidos entre procesos (Pluma y Cuentas,
  estáticas, ocupan 0,8 MB cada una por proceso).
- Lo demás de la etapa 7 que sigue pendiente (control de trabajos,
  `/proc`, la tabla de descriptores con cerrojo, ASLR...).
- La hora: el reloj de la barra es el del núcleo, que toma el de la CMOS como
  UTC; en los equipos con Windows la CMOS va en hora local (como en
  Hispa-Pentium, habrá que decidir una zona).

---

## 15. La etapa 9, hecha (25/11/2026): la red

### Las decisiones

- **La pila TCP/IP, en el núcleo y en Castel 64**, sin lwIP: la lógica es la de
  Hispa-Pentium (`castel/nucleo32/rpila.cas` y `rtcp.cas`), escrita otra vez
  para 64 bits y para un núcleo con varios procesadores. Todo lo de los
  protocolos y los sockets se toca con **un mutex, el de la red**
  (`Redcom64.red_m`); lo mueve **un hilo del núcleo, «red»**: lo despierta
  la interrupción de la tarjeta (o mira cada 10 ms si no llega), recoge lo
  que haya llegado (de 32 en 32 tramas, soltando el cerrojo entre medias), lo
  que queda en la cola de `lo`, los plazos (ARP, DHCP, los de TCP) y el enlace
  (cada medio segundo). Lo que mandan los programas sale desde su llamada,
  con el mutex cerrado (sin copias de más: la cabecera se pone delante, en el
  mismo búfer).
- **Despertar en vez de mirar** (`sondeo64.cas`): hay un número de cambios y
  una cola de espera; quien cambia algo que se puede esperar (las tuberías,
  la consola, los sockets, eventfd, la pila al tratar lo que llega) llama a
  `avisa()`; poll, select, epoll y las esperas de los sockets toman el número
  antes de mirar y duermen solo si no ha cambiado (con el cerrojo de la cola:
  nada se pierde). Los timerfd ponen su vencimiento como plazo de la espera.
  Solo `/dev/input/event0` sigue de 10 en 10 ms (sus avisos vienen con el
  cerrojo del ratón tomado).
- **Los sockets, los de Linux** (`red64.cas`): las llamadas 41 a 55 y 288,
  con sus números y sus formas; AF_INET con SOCK_STREAM (TCP), SOCK_DGRAM
  (UDP, y los «ping sockets» de ICMP de Linux, que no piden permisos: el
  núcleo pone el identificador y la suma) y SOCK_RAW de ICMP; AF_INET6 y
  AF_UNIX dan EAFNOSUPPORT (musl lo entiende). Los nombres los resuelve
  **musl** (getaddrinfo, con UDP y, si hace falta, TCP): el núcleo da
  `/etc/resolv.conf` (los DNS de DHCP), `/etc/hosts` (localhost, el equipo y
  los de `hosts=nombre:ip,...` de la línea del núcleo), `/etc/services`,
  `/etc/hostname`, `/etc/protocols`, `/proc/net/route` y `/proc/net/dev`
  (con la forma de Linux), hechos al abrirlos.
- **TCP sin escala de ventana ni SACK** (64 KB de búfer para cada lado): con
  la red de casa sobra; la escala, SACK e IPv6 quedan para la etapa 10 (el
  navegador). Lo desordenado se tira (la otra punta lo repite). El TIME_WAIT
  dura 2 s (y las pruebas de musl esperan a que acabe: sin perder memoria).
- **El azar, con ChaCha20** (`chacha64.cas`, RFC 8439, la clave borrada en cada
  pedido): getrandom, `/dev/urandom` y `/dev/random` (que nunca esperan, como
  en Linux desde la 5.6), los números de secuencia de TCP, los puertos, los
  identificadores de DHCP. La clave se mezcla en cada pedido con RDSEED y
  RDRAND (si los hay), el TSC y el reloj, y con lo que va echando la red.
- **La hora** (`hora64.cas`): el reloj del sistema es UTC y NTP lo pone
  (clock_settime, settimeofday); **el CMOS se toma por omisión como hora
  local** (los equipos del taller tienen Windows; `cmos=utc` si va en UTC);
  la zona, `zona=Europa/Madrid` (la de por omisión; también Atlántico/
  Canarias, Europa/Lisboa, Europa/Londres, UTC, los nombres en inglés, o una
  zona de POSIX tal cual), con el cambio de horario de las reglas «M» de
  POSIX: el núcleo la usa para leer el CMOS, y los programas la reciben en
  **TZ** (`TZ=CET-1CEST,M3.5.0,M10.5.0/3`): musl hace lo demás.
- **Los drivers**, cada uno con sus anillos de descriptores en memoria física
  y su interrupción (MSI si la tarjeta la tiene; si no, la patilla INTx por
  la línea que dejó el firmware, que en QEMU llega al IOAPIC por esa misma;
  y el hilo mira cada 10 ms igual, porque VirtualBox lleva las INTx a otras
  patillas que dice el AML, y el `_PRT` aún no se lee):
  - **Intel** (`intel64.cas`): la familia 8254x («e1000»: la 82540EM de QEMU
    y la **«Intel PRO/1000 MT Desktop», la tarjeta por omisión de VirtualBox**),
    las 8257x («e1000e»: la 82574L de QEMU, con MSI) y las de los chipsets
    (ICH y PCH: 82577/8/9, I217, I218, **I219**), todas con los descriptores
    de siempre.
  - **Realtek RTL8111/8168** (`rtl64.cas`) y su familia (8101/8102/8105/8106,
    8169, 8411, 8117): la de Hispa-Pentium con lo aprendido el 24/11 en el
    ASUS GL553VD (la 8111H): en las 8168G en adelante, el FIFO compartido
    mirado en LINK_LIST_RDY, sin EEE ni ALDPS ni el paso a L2/L3, y a
    negociar otra vez; sin ASPM ni CLKREQ. QEMU no tiene la 8168, pero su
    RTL8139 en «modo C+» usa los mismos descriptores: con `realtek=ensayo` se
    lleva con este driver, y así se prueban sus anillos.
  - **virtio-net** (`virtio64.cas`), por la forma de siempre (la de
    transición, 1AF4:1000): la «paravirtualizada» de QEMU y de VirtualBox.
- Al hacerla salió **un fallo de la etapa 7**: el bloque de los registros de
  la FPU de un hilo nuevo no se ponía a cero, y `xsave` no escribe los
  octetos 528 a 575 de su cabecera (reservados, que `xrstor` quiere a 0): con
  `-cpu max` (xsave) y un bloque del montón ya usado (un socket soltado), el
  núcleo se paraba con un #GP en `pon_fpu` al cambiar a ese hilo (MRED, con
  1 procesador también). Ahora `nuevo_fpu` lo pone a cero. Y en Sondeo64
  se despierta a cada uno con el cerrojo de la cola tomado (así no puede
  acabar su hilo entre sacarlo de la cola y despertarlo).
- La **red por USB (RTL8153, CDC-ECM/NCM)** no ha entrado: pide elegir otra
  configuración del aparato (la 1 de la RTL8153 es la propia de Realtek; la
  de CDC-ECM es otra), la variante 1 de la interfaz de datos y una
  recepción a granel que no tenga el mutex del aparato mientras espera (hoy
  `u_granel` lo tiene todo el rato). Queda para la etapa 10 (sección de
  abajo).

### Qué hace

Hispa-64 0.9.0. Los módulos y programas nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `redcom64.cas` | las interfaces (Ifz), los sockets (Sock: TCP dentro), el mutex de la red, el suceso del hilo, el orden de los octetos, la suma de IP, los anillos de los búferes |
| `ip64.cas` | Ethernet, ARP (32 vecinos, con el paquete que espera), IPv4, ICMP, UDP, DHCP (con renovación), `lo` (127.0.0.1 y la IP propia), las rutas, `ip=` (IP fija), el hilo «red» |
| `tcp64.cas` | TCP: conectar, escuchar y aceptar, la ventana, la retransmisión con su plazo medido (de 200 ms a 60 s), la rápida (tres ACK repetidos), la ventana a cero (persist), el cierre en las dos direcciones, RST; `red=traza` dice cada 2 s cómo está cada conexión |
| `red64.cas` | los sockets de POSIX, sus opciones, FIONREAD, FIONBIO y los SIOCGIF*, poll; los archivos de texto de la red |
| `sondeo64.cas` | la espera que despierta (arriba) |
| `objet64.cas` | eventfd (284, 290), timerfd (283, 286, 287), `/dev/urandom`, `/dev/random` y los textos |
| `chacha64.cas` | ChaCha20 (arriba) |
| `hora64.cas` | la hora y la zona (arriba) |
| `intel64.cas`, `rtl64.cas`, `virtio64.cas` | los drivers (arriba) |
| `prred64.cas` | las pruebas: lo que hay (las tarjetas, el azar, la hora y la zona) y, si en la unidad está `RED.PRB`, sus órdenes, mirando sus códigos; al acabar, que no quede ningún socket |
| `sistema.cas` | las llamadas nuevas (41-55, 288, 283-290, 227 clock_settime, 164 settimeofday), los sockets y los objetos en read, write, close, dup, fcntl, fstat, lseek, ioctl, poll, select y epoll; el reloj de Hora64; uname 0.9.0 |
| `procesos.cas` | TZ en el entorno de los programas; el bloque de la FPU a cero (arriba) |
| `tubos64.cas`, `tty64.cas` | avisan a Sondeo64 |
| `programas/red/` | PING, IFCONFIG, DESCARGA (HTTP y HTTPS con BearSSL), NTP, ECO y MRED (en C con musl; `hazred.sh`), y `servidores.py`: los servidores de las pruebas (HTTP, HTTPS, NTP, eco, DNS y los certificados) |

Lo que dice al arrancar (QEMU, q35, la e1000):

```
Red: 00:02.0 8086:100E Intel 82540EM (PRO/1000 MT Desktop, e1000), MAC 52:54:00:12:34:56, INTx por la GSI 11 (y mirando cada 10 ms)
Red: eth0: enlace a 1000 Mbit/s
Red: eth0: IP 10.0.2.15/24 (DHCP de 10.0.2.2, 86400 s); puerta 10.0.2.2; DNS 10.0.2.3
MRED: todo bien (123 pruebas)
Red: 1 tarjetas (y «lo», 127.0.0.1); TCP/IP en el núcleo (ARP, IPv4, ICMP, UDP, TCP, DHCP), los sockets de POSIX
  el azar: ChaCha20 con RDSEED/RDRAND; la hora: 24/11/2026 23:49:54 CET (UTC+1), zona Europa/Madrid (TZ=CET-1CEST,M3.5.0,M10.5.0/3), el CMOS en hora local
```

Y con los programas (las órdenes de `RED.PRB` de las pruebas; en el
intérprete, igual):

```
PING 10.0.2.2: 3 enviados, 3 recibidos, 0 % perdidos; tiempo mín/media/máx = 0,71/1,74/3,78 ms
DESCARGA: TLS 1.2 (suite 0xC02C), certificado de «anfitrion.prueba» bien
DESCARGA: 1048576 octetos en 0,63 s (1,6 MB/s); sha256 = ...
NTP: 10.0.2.2:55281 dice 24/11/2026 23:50:46 UTC (00:50:46 CET); el reloj iba 3600449 ms atrasado (estrato 2, ida y vuelta 2,9 ms); puesto en hora
ECO: 1000000 octetos de ida y vuelta, iguales, en 0,80 s
Después de la red: 0 sockets (15 hechos), 0 procesos; IP 4750 recibidos y 6965 enviados, 0 malos; TCP: 7 conexiones, 1 repeticiones, 6 RST; UDP 4 y 4; 0 objetos
```

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **110 pruebas, todas bien** (eran 105), unos
55 minutos con el servidor (de ellos, unos 20 de ensambla.py, que con el
núcleo de la etapa 9 —119.600 líneas— da muchas más pasadas). Lo de la etapa 9:

- **MRED en cada arranque** (con las demás de musl): 123 pruebas de las
  llamadas por 127.0.0.1, sin tarjeta: socket, bind (y el puerto que da),
  listen, connect y accept (bloqueantes y sin esperar: EINPROGRESS, poll
  POLLOUT y SO_ERROR), getpeername, 256 KB en las dos direcciones a la vez
  (dos hilos y poll), shutdown, ECONNREFUSED, EADDRINUSE, SO_REUSEADDR con
  TIME_WAIT, UDP (sendto y recvfrom con quién lo manda, MSG_DONTWAIT,
  connect, sendmsg y recvmsg con dos trozos), epoll de uno que escucha y de
  uno conectado, las opciones, getaddrinfo de `localhost`, eventfd, timerfd
  (con intervalo, poll y gettime) y el azar (`/dev/urandom`, `/dev/random`,
  getrandom: los 256 valores, distintos cada vez).
- **La red de verdad, con la de usuario de QEMU** (slirp: el anfitrión es
  10.0.2.2) y los servidores de prueba en el anfitrión (`servidores.py`:
  HTTP, HTTPS con una autoridad de prueba hecha con openssl, NTP con la hora
  adelantada una hora, eco, y un DNS de prueba en 127.0.0.1:53), cuatro
  vueltas: **e1000** con 1 procesador y DHCP; **e1000e** (MSI) con 2,
  `cmos=utc zona=UTC`; **virtio-net** con 4, IP fija (`ip=`) y el DNS de
  prueba; y **la Realtek** (la RTL8139C+ de QEMU con `realtek=ensayo`) con 8.
  En cada una: PING al anfitrión; IFCONFIG (las dos interfaces, la puerta,
  los DNS); DESCARGA de 1 MB por HTTP, a trozos (chunked) y por HTTPS (TLS
  1.2, el certificado comprobado con la autoridad de prueba y el nombre),
  **con el sha256 igual al del anfitrión**, y sin la autoridad, rechazado
  (código 4); con DNS, por su nombre (`anfitrion.prueba`) y uno que no
  existe (código 2); NTP (lo que iba atrasado: una hora, y puesto en hora);
  ECO de 1 MB de ida y vuelta contra el anfitrión, y de servidor (el
  anfitrión le habla por `hostfwd`); y después, ni un socket ni un objeto.
  La hora: en la primera vuelta (el CMOS de QEMU en la hora local del
  anfitrión, Europa/Madrid) sale la hora local con su zona, y NTP ve solo la
  hora adelantada del servidor; con `cmos=utc zona=UTC`, igual en UTC.
- Lo de las etapas 0 a 8, igual (la unidad en memoria lleva ahora 36
  archivos; uname 0.9.0, «etapa 9 (la red)»).
- Además, a mano, contra Internet de verdad (la red de usuario de QEMU sale
  por el servidor): `DESCARGA https://hispados.es/` (TLS 1.2 con ChaCha20,
  el certificado de verdad comprobado con las anclas de siempre),
  `DESCARGA http://hispados.es/` (que redirige a HTTPS), `NTP -n`
  (pool.ntp.org, estrato 1) y `PING -c 2 hispados.es`.

`SOLO=castel64` (con CASTEL64 y ENSAMB64 el núcleo sale igual, octeto a
octeto): **80 bien y 0 mal** (unos 85 minutos; dentro, `nucleo64/pruebas.sh`
con CASTEL64 y ENSAMB64: 111 bien y 0 mal). Para que CASTEL64 los encuentre, los
módulos se llaman con 8 letras como mucho (`objet64`, `redcom64`); y el del
azar, `chacha64` (`azar64.cas` es el programa de cuentas al azar de
pruebas64.sh).

Las imágenes de la carpeta del taller
(`Pruebas/Pendientes/VirtualBox/Hispa-64-etapa-9/`): el disco (`.vdi` y
`.img`) y el CD, con LEEME.TXT y LEEME-CD.TXT: la tarjeta de red de
VirtualBox **tal como viene** (NAT, «Intel PRO/1000 MT Desktop», la
82540EM), y qué probar desde el intérprete (la entrada 3): IFCONFIG, PING,
DESCARGA por HTTP y HTTPS y NTP. El disco, arrancado en QEMU por UEFI con la
e1000: DHCP, MRED, «todo en orden» y el escritorio.

### Lo que queda para la etapa 10 (y más adelante)

- **La red por USB** (la RTL8153 en CDC-ECM o NCM, y los demás adaptadores
  CDC): elegir la configuración de CDC (la 1 de la RTL8153 es la de Realtek),
  la variante 1 de la interfaz de datos, la recepción a granel sin tener el
  mutex del aparato mientras espera (como los informes de HID: pedir y
  mirar), y QEMU `-device usb-net` para las pruebas.
- **IPv6** (la etapa 10 lo pide para el navegador): ND, SLAAC, AF_INET6 en
  los sockets; y en TCP, la escala de ventana, SACK y los búferes mayores
  (para descargar deprisa por Internet), y guardar lo que llega desordenado.
- **Leer el `_PRT` del AML** para las INTx (VirtualBox, los equipos sin MSI):
  hoy se mira cada 10 ms y va, pero con 10 ms de más.
- **Las I219 de los portátiles**: el ULP (el PHY dormido al arrancar sin
  cable) y el K1, como e1000e; probarla en el taller.
- **El cliente SSH**: el de Hispa-Pentium (`castel/nucleo32/ssh/`) depende de
  su ventana y sus rutas; hay que separar la capa del terminal (con musl y
  el terminal de la consola).
- La **Wi-Fi** (Intel AX201/AX211), en paralelo, como dice el plan.
- `/etc/localtime` (TZif) para los programas que no miran TZ, y escribir la
  hora de NTP en el CMOS (con `cmos=` sabiendo cuál es).
- setitimer (38) y alarm, que MRED usa para su vigilante (hoy -ENOSYS).

---

## 16. La etapa 10, hecha la base (25/11/2026): lo que dejó la 9, C++, la letra y TCP de hoy

### Las decisiones

- **Primero lo que dejó la 9** (sección 15, «Lo que queda»), que es de la
  base y lo pide el navegador:
  - **La red por USB, CDC-ECM** (`usbred64.cas`): `Usb64.enumera` mira, si
    la primera configuración no es de una clase que se atienda (la de
    Realtek de la RTL8153, la RNDIS de `usb-net` de QEMU), si otra es de CDC
    Ethernet (clase 2, subclase 6), y se queda con esa; de la interfaz de
    datos (0x0A) lee la **variante 1** (la 0 no tiene extremos) y del
    descriptor de Ethernet, el texto de la MAC (iMACAddress). La clase:
    SET_INTERFACE, el filtro (SET_ETHERNET_PACKET_FILTER), **recibir con un
    pedido a granel siempre en marcha, sin el mutex del aparato** (como los
    informes de HID: pedir y mirar; al acabar, el xHCI señala también el
    suceso del hilo «red», `Ext.otro_aviso`: sin mirar cada 10 ms), mandar a
    granel con un octeto de más si la trama mide un múltiplo del paquete
    (como usbnet de Linux), y los avisos de enlace. Enchufar y desenchufar
    en marcha (el vigía USB se lo pasa a la red; el aparato desenchufado se
    queda marcado, como las memorias). NCM (la subclase 0x0D) no: la RTL8153
    y los adaptadores de casa traen ECM.
  - **setitimer, getitimer y alarm** (ITIMER_REAL): cada proceso lleva su
    vencimiento y su intervalo; el hilo del núcleo «alarmas» duerme hasta el
    primero (o hasta que lo cambien) y manda SIGALRM. ITIMER_VIRTUAL y
    ITIMER_PROF (tiempo de procesador) dan EINVAL. fork no la hereda.
  - **La hora de NTP, al CMOS** (clock_settime y settimeofday), en la hora
    que lleve (la local por omisión, como Windows; UTC con `cmos=utc`);
    `cmos=quieto`: no se toca. Y **/etc/localtime**: TZif de la versión 2,
    hecho al abrirlo, con un solo cambio (en 1901) y la zona de POSIX al
    final (musl la usa pasado el último cambio); musl lo mapea con `mmap`,
    así que los textos hechos al abrirlos se pueden mapear (una copia).
  - **Las INTx por el `_PRT`** (`aml64.cas`, `prt64.cas`): Aml64, en el
    mismo recorrido de las tablas (sin interpretar el AML), apunta los Name
    con paquetes de rutas, los `_PRT` (un Name, o un Method que nombra
    paquetes o los lleva dentro: «If (PICM) Return (AR00)…» de Intel y el
    `_PRT` con los paquetes escritos del HP Mini), los `_BBN` y los `_CRS`
    fijos; se queda con el paquete que se resuelve entero (las GSI
    escritas, o los enlaces de `_CRS` fijo: los GSIA-GSIH de QEMU q35); los
    enlaces de `_CRS` hecho por un método (los LNKA del modo PIC) no se
    resuelven y entonces va la línea de siempre (y mirando cada 10 ms).
    Prt64 sabe el bus de cada dueño (el `_BBN` del puente raíz, el bus
    secundario del puente de su `_ADR`) y, si un bus no tiene `_PRT`, sube
    girando la patilla. La e1000, la Realtek y virtio-net piden la GSI así
    (`pon_intx`); con MSI o con la GSI del `_PRT`, el hilo «red» espera de 50
    en 50 ms (los plazos de TCP, ARP y DHCP), no de 10 en 10. La que tenga
    otro vector no se pisa.
- **C++ con musl, con la libstdc++ del sistema** (`programas/cxx/`): no hay
  aquí fuentes de GCC para compilar una libstdc++ para musl, pero la del
  sistema (GCC 13, `libstdc++.a`, hecha para glibc) casi vale: `cxx.sh` es
  el «compilador cruzado» de C++ (como `musl-gcc` para C): las cabeceras de
  musl y las de la libstdc++, `puente.h` delante de todo y, al enlazar
  (estático), `libpuente.a` (`puente.c`) con lo que esa libstdc++ espera de
  glibc y musl no tiene: `__GLIBC_PREREQ` (como la 2.34: todo pthread en la
  biblioteca de C, sin los débiles; pero sin las `*f128`), el `locale_t`
  de glibc (la libstdc++ mira dentro: `__ctype_b`, `tolower`, `toupper`;
  `newlocale` y `duplocale`, envueltas con `--wrap`, dan un bloque con los
  6 punteros de musl delante y las tablas de musl —las mismas que las de
  glibc— donde las busca glibc), `strerror_r` de GNU (envuelta), los
  destructores de `thread_local` (`__cxa_thread_atexit_impl`), las esperas
  con reloj de la 2.30 (`pthread_cond_clockwait`…), las `_chk` de
  `_FORTIFY_SOURCE` (comprobando), las de LFS y `arc4random`. Es un puente
  (honesto: depende de la libstdc++ del sistema); lo de fondo es compilar
  GCC para `x86_64-linux-musl` (la 10 b).
- **La letra: FreeType y HarfBuzz** (en `terceros/`, sin cambiar nada:
  FreeType 2.13.3 con la GPL versión 2 de las dos que da; HarfBuzz 10.1.0,
  Old MIT), compilados en `build/` la primera vez (FreeType con musl,
  módulo a módulo; HarfBuzz de una vez, `harfbuzz.cc`, con `cxx.sh`, con
  FreeType y los hilos de pthread). Y DejaVu Sans entera (la original, para
  GSUB, GPOS y kern: las de Hispa-Pentium están recortadas).
- **TCP de hoy** (`tcp64.cas`, lo que el navegador pide para bajar deprisa
  por Internet): la **escala de ventana** (RFC 7323: la nuestra, 3) con
  búferes de **256 KB**; **lo desordenado se guarda** en su sitio del búfer
  de recibir (detrás de lo que va en orden: 8 trozos) y se junta al llegar
  lo que faltaba; **SACK** (RFC 2018) en los ACK sin datos (con datos, la
  trama se pasaría de la MTU) si la otra punta lo ofrece. Al mandar, los
  SACK de la otra punta no se miran (se repite desde lo primero sin
  confirmar). `red=pierde` tira uno de cada 23 segmentos con datos que
  llegan, para probarlo. La red de usuario de QEMU (slirp) no sabe de escala
  ni de SACK: eso se prueba de Hispa-64 a Hispa-64 (MRED, por 127.0.0.1).
- **Los límites de un proceso**: 512 hilos (eran 64: el navegador, a
  cientos), 256 descriptores (eran 32; `select`, hasta el 63: lo demás con
  `poll`) y 1024 regiones de memoria (eran 256).

### Qué hace

Hispa-64 0.10.0. Los módulos y programas nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `usbred64.cas` | la red por USB, CDC-ECM (arriba) |
| `prt64.cas` | las INTx por el `_PRT`: el bus de cada dueño, girar la patilla, `pon_intx`, quién tiene cada GSI |
| `aml64.cas` | los `_PRT`, `_BBN` y `_CRS` fijos, en el mismo recorrido (`busca_prt`) |
| `usb64.cas` | elegir la configuración de CDC-ECM, la variante 1 de los datos, la MAC; `texto_de` |
| `xhci64.cas` | `Ext.otro_aviso`: otro suceso que señalar al acabar una transferencia |
| `ip64.cas` | las tarjetas por USB (T_USB); el hilo «red», de 50 en 50 ms si nadie tiene que mirar |
| `tcp64.cas`, `redcom64.cas` | la escala de ventana, lo desordenado, SACK, `red=pierde` |
| `hora64.cas`, `reloj64.cas` | escribir en el CMOS (BCD o binario, 12 o 24 horas, el siglo); /etc/localtime (`tzif`) |
| `procesos.cas`, `sistema.cas` | setitimer, getitimer, alarm (el hilo «alarmas»); los límites; `mmap` de los textos |
| `intel64.cas`, `rtl64.cas`, `virtio64.cas` | la INTx con `pon_intx` |
| `prt/miraprt.cas` | MIRAPRT (modelo linux64): los `_PRT` de unas tablas de verdad, como los ve el núcleo; `prt/esperado.txt`, lo que da con las del ASUS, el Toshiba y el HP Mini |
| `programas/cxx/` | `cxx.sh`, `puente.h`, `puente.c`; MCXX (C++17) y MTEXTO (HarfBuzz y FreeType); `hazcxx.sh` |

Lo que dice al arrancar (QEMU, q35, la e1000 y un `usb-net`):

```
INTx: las rutas de ACPI (_PRT): 1 tablas resueltas, 128 entradas
Red: 00:02.0 8086:100E Intel 82540EM (PRO/1000 MT Desktop, e1000), MAC 52:54:00:12:34:56, INTx por la GSI 22 (del _PRT)
Red: USB 1-5 0525:A4A2 «RNDIS/QEMU USB Network Device», CDC-ECM (la configuración 1 de 2), MAC 40:54:00:12:34:56, a granel por los extremos 0x82 y 0x02 (de 64 octetos), con las interrupciones del xHCI
MCXX: todo bien (35 pruebas)
  hilos: 200 std::thread, thread_local (200 destruidos), condition_variable, async, promise, timed_mutex
MTEXTO: HarfBuzz 10.1.0 sobre FreeType, con /DEJAVU.TTF
  formas: 33 glifos para 42 letras; «fino», 3 glifos (sin la ligadura, 4); «AV», 2671 y 2802 (1/64 de punto, con y sin kerning)
  dibujado: 33 glifos en 640x64, 557 de avance; tinta 945961, 2504 puntos grises; suma FNV-1a 0xC23E97E8
  TCP [etapa 10]: 14 conexiones con escala de ventana, 637 trozos desordenados guardados y 25 juntados, 946 ACK con SACK (red=pierde: uno de cada 23 con datos, tirado)
  la hora, puesta 1 veces; el CMOS, escrito 1 veces: va 0 s del reloj (en hora local)
```

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **118 pruebas** (eran 110); en la última vuelta,
117 bien y 1 mal **intermitente** (abajo); en la de antes, todas las demás bien
(los dos fallos de aquella, de las propias pruebas, arreglados). Unos 65
minutos con el servidor cargado. Lo de la etapa 10:

- **MSENALES** (38 pruebas: eran 26): alarm (al segundo, lo que quedaba,
  quitarla), setitimer con intervalo (cinco SIGALRM), getitimer, ITIMER_VIRTUAL
  (EINVAL) y que el hijo de fork no la hereda. **MRED** (126: eran 123):
  /etc/localtime es TZif 2 con la zona de TZ al final, y `localtime` sin TZ
  da lo mismo que con ella (en invierno y en verano).
- **MCXX** (35 pruebas, en cada arranque con musl): lo global y
  `thread_local` con su destructor, las excepciones (entre funciones, por
  su base, `exception_ptr`, `out_of_range`, `bad_alloc`, `throw;`), RTTI y
  `dynamic_cast`, los contenedores y algoritmos, `optional` y `variant`,
  `string_view`, los flujos (`ifstream` de /SALUDO.TXT), `regex`, **200
  `std::thread` a la vez**, `condition_variable::wait_for`, `async`,
  `promise`, `timed_mutex`, `shared_ptr` y `weak_ptr`, 20.000 `new`.
- **MTEXTO**: la ligadura «fi» (GSUB), el kerning de «AV» (GPOS) y el texto
  dibujado con suavizado; **la suma del lienzo, la misma que da el mismo
  programa en Linux** (pruebas.sh lo corre en el anfitrión y compara).
- **La red por USB**: con `usb-net` detrás del xHCI de QEMU, como las demás
  tarjetas (DHCP, PING, IFCONFIG, DESCARGA por HTTP y HTTPS con su sha256,
  NTP, ECO de ida y vuelta y de servidor), y que elige la configuración de
  ECM (la 2.ª: la 1.ª es RNDIS) con la variante 1 y la MAC; y **enchufada y
  desenchufada en marcha** (device_add y device_del por el monitor): DHCP
  le da la IP, y al quitarla, sin enlace.
- **El `_PRT`**: MIRAPRT (en Linux) con las tablas de verdad del ASUS
  GL553VD (24 tablas: AR00 de 44 entradas y las de sus puentes), el Toshiba
  NB250 (6) y el HP Mini 5103 (6, con los paquetes dentro del método), igual
  que `prt/esperado.txt`; en QEMU q35, la e1000 por la GSI del `_PRT` (los
  GSIA-GSIH), con sus interrupciones y sin mirar cada 10 ms; con «pc» (los
  LNKA), la línea y mirando.
- **La hora**: después de NTP, el CMOS va con el reloj (0 s, en hora local
  y en UTC).
- **TCP**: con la e1000e y `red=pierde` (slirp manda; Hispa-64 guarda lo
  desordenado y lo junta: las descargas, con su sha256); y de Hispa-64 a
  Hispa-64 (MRED por 127.0.0.1 con `red=pierde`): la escala de ventana por
  las dos puntas, lo desordenado, los ACK con SACK, y los 256 KB de ida y
  vuelta, iguales.
- Lo de las etapas 0 a 9, igual (la unidad en memoria lleva 39 archivos;
  uname 0.10.0, «etapa 10 (C++ y la red de hoy)»).

`SOLO=castel64`: **79 bien y 1 mal**: CASTEL64 y ENSAMB64 sacan el núcleo de
la etapa 10 igual, octeto a octeto; el «mal» es `nucleo64/pruebas.sh` dentro,
con un solo fallo intermitente (abajo).

**Dos fallos intermitentes** (con el servidor cargado; cada uno ha salido una
vez y bien en las demás vueltas, y repetidos a mano salen bien): MDISP en
el CD por BIOS («lo copiado está en la pantalla»: la consola dibuja a la vez
en la misma pantalla) y el intérprete (una tecla mandada mientras CUENTA
aún escribe sale antes de su línea). Son de la etapa 8 y la 6; quedan
apuntados abajo.

Las imágenes de la carpeta del taller
(`Pruebas/Pendientes/VirtualBox/Hispa-64-etapa-10/`): el disco (`.vdi` y
`.img`) y el CD, con LEEME.TXT: qué probar en VirtualBox (la red como
viene, ahora por la GSI del `_PRT`: sin mirar cada 10 ms; MCXX y MTEXTO en
el arranque; NTP y el CMOS).

### Lo que queda para la 10 b y la 11

- **El navegador mismo** (Ladybird o WPE WebKit) con su ventana sobre el
  compositor; antes, **ICU** (Unicode, el corte de líneas) y **curl** (con
  BearSSL), y **IPv6** (ND, SLAAC, AF_INET6).
- **La libstdc++ compilada para musl** (las fuentes de GCC: un
  `x86_64-linux-musl-g++` de verdad), para quitar el puente de `cxx.sh`; y
  los programas de C++ dinámicos (libstdc++.so).
- TCP: mirar los SACK de la otra punta al repetir (hoy, desde lo primero
  sin confirmar); SACK también en los segmentos con datos; el control de
  congestión (hoy no hay ventana de congestión: se manda lo que deje la otra
  punta).
- La red por USB: NCM (la subclase 0x0D), y la RTL8153 con su configuración
  propia (r8152) si un día hace falta; probarla en el taller con el
  adaptador de Carlos (la de la etapa 9 mataba el teclado del MacBook).
- `_PRT`: las INTx de los demás drivers (xHCI, AHCI y NVMe sin MSI) con
  `pon_intx`; los enlaces de `_CRS` hecho por un método, con ACPICA (11).
- **Un fallo del planificador** que salió al hacer las alarmas: con **un
  solo procesador**, un hilo del núcleo INTERACTIVO despertado (`señala`)
  desde la llamada al sistema de un programa le quita el procesador y el
  programa **no vuelve** de la llamada (se reproduce con alarm(0) si el
  hilo «alarmas» es INTERACTIVO: por eso es NORMAL). El hilo «red» es
  INTERACTIVO y no lo hace (sus avisos llegan con otro camino); hay que
  encontrar la causa de fondo en Hilos64 (la expropiación al volver de
  `syscall`).
- Los dos intermitentes de las pruebas (MDISP y la pantalla de la consola
  a la vez; las teclas que se adelantan en el intérprete): que MDISP pare la
  consola mientras mira, y que la prueba del intérprete espere al indicador
  antes de cada orden.
- ITIMER_VIRTUAL e ITIMER_PROF (contar el tiempo de procesador de cada
  hilo); `select` de más de 64 descriptores.
- Lo de la sección 15 que sigue: las I219 en el taller (ULP y K1), el
  cliente SSH, la Wi-Fi en paralelo.

## 17. La etapa 11, hecha la base (25/11/2026): el planificador, los intermitentes, TCP con congestión, la INTx, el tiempo de procesador y el sonido

### Las decisiones

- **Primero, lo de fondo** (lo que dejó la 10 en la sección 16):
  - **El fallo del planificador.** La causa: `despierta_todos` era
    «mientras haya alguien esperando, despierta al primero», y el que
    despertaba a uno de más prioridad le daba el procesador **en el acto**
    (en `encola`). Con un procesador, el hilo «alarmas» (INTERACTIVO)
    despertado por `alarm(0)` corría, volvía a esperar en **el mismo
    suceso** (espera en bucle) antes de que el bucle de `despierta_todos`
    diera la vuelta, y el bucle lo encontraba otra vez: sin fin, y el
    programa no volvía de la llamada (con el procesador en el núcleo, sin
    interrupciones: lo enseñó «info registers» del monitor de QEMU, en
    `despierta_uno`, `encola` y `carga_cr3`). El hilo «red» no lo hacía
    porque lo despiertan las interrupciones, que no expropian en el acto.
    El arreglo, en Hilos64, en dos partes:
    1. `despierta_todos` despierta **a los que esperan ahora**, de una vez,
       con el cerrojo de la espera tomado (y `despierta_uno` también, como
       ya hacía Sondeo64: el despertado no puede irse ni soltarse entre
       sacarlo de la cola y despertarlo); uno que vuelve a esperar espera
       al cerrojo y queda para la próxima.
    2. **Los puntos de expropiar** (`expropia_aquí`, como el
       `need_resched` de Linux): despertar a uno que pasa por delante solo
       lo apunta (`expropiar`), y se le da el procesador después, en un
       punto seguro: al soltar el cerrojo de la espera (un hilo del núcleo),
       **al acabar la llamada al sistema** (el hilo de un programa: nunca en
       medio de ella) y **al volver de una interrupción al anillo 3** (si la
       interrupción ha despertado a uno, sin esperar al tic). Con las
       interrupciones quitadas, nunca.
    Con eso, «alarmas» va como INTERACTIVO.
  - **MDISP en el CD por BIOS** («lo copiado está en la pantalla», a
    veces). La causa: el hilo «pantalla» mira `modo_gráfico` al empezar a
    dibujar, y una vuelta ya empezada (toda la pantalla tras subir una
    línea: milisegundos, o más si se le quita el procesador a medias)
    seguía pintando encima de lo del programa que acababa de tomar
    /dev/fb0. Ahora `pon_modo_gráfico(cierto)` toma el mutex del pintor:
    al volver, nadie pinta.
  - **La tecla que se adelanta en el intérprete.** La causa: la prueba
    tecleaba la orden siguiente mientras la de antes (CUENTA) aún
    escribía, y el eco de la terminal (como en Linux) la ponía en medio de
    su salida. No es un fallo del sistema sino de la prueba: `teclas.py`
    sabe ahora `{indicador}` (espera a que el intérprete dé otra vez su
    indicador, mirando lo que sale por el puerto serie), y la prueba
    teclea cada orden al ver acabada la de antes, como una persona.
- **TCP al mandar** (`tcp64.cas`): el **control de congestión NewReno**
  (RFC 5681 y 6582: 10 segmentos al empezar, RFC 6928; el arranque lento y
  la evitación de la congestión; la recuperación rápida al tercer ACK
  repetido, con la ventana a la mitad e inflada en cada ACK repetido, los
  ACK parciales y el final al confirmarse todo lo de antes de la pérdida; al
  vencer el plazo, un segmento) y **los SACK de la otra punta** (RFC 2018 y
  lo de RFC 6675: lo que dice tener se apunta, y en la recuperación se
  repiten solo los huecos, no todo desde lo primero sin confirmar). SACK
  también en los segmentos con datos (con menos datos: la MSS no cuenta
  las opciones, RFC 6691). CUBIC, no: NewReno basta para la red de casa y
  es lo que piden las RFC; se puede cambiar en `confirma` sin tocar lo demás.
- **La INTx del `_PRT` para el xHCI, la AHCI y el NVMe** sin MSI
  (`Prt64.intx_prt`): solo si el `_PRT` dice su GSI y nadie más la tiene
  (una línea que no se sabe si es la buena, por nivel, podría no apagarse
  nunca); si no, se mira la cola, como antes. Por nivel: el xHCI y la AHCI
  la apagan al borrar sus avisos; el NVMe, con INTMS al llegar e INTMC
  antes de dormir el que espera. La que llega muchas veces seguidas sin
  nada (20.000) se tapa (`intx_vacía`). Y `pon_intx` ya no pisa la GSI de
  otro vector (antes, las interrupciones del otro iban a parar al nuevo).
- **`select` y `poll` de más de 64**: `fd_set` de 1024 (FD_SETSIZE; los
  descriptores abiertos llegan a 256) y `poll` de hasta 1024 entradas,
  mirándolas de 64 en 64.
- **El tiempo de procesador**: el tic sabe si ha llegado en el anillo 3
  (la entrada lo apunta en el bloque del procesador, `desde_usuario`, y la
  vuelta lo borra) y se lo cuenta al hilo y a su proceso (en el programa o
  en el núcleo, de 10 en 10 ms). Con eso: **ITIMER_VIRTUAL** (SIGVTALRM) e
  **ITIMER_PROF** (SIGPROF), que vencen en el tic y se mandan al volver al
  programa; `getrusage` (RUSAGE_SELF, RUSAGE_CHILDREN con los hijos
  recogidos, RUSAGE_THREAD) y el de `wait4`; CLOCK_PROCESS_CPUTIME_ID y
  CLOCK_THREAD_CPUTIME_ID (antes daban el tiempo en marcha).
- **De la 11 del plan, el sonido**: **HD Audio en el núcleo** (`hda64.cas`,
  lo de Hispa-Pentium —`nucleo32/sonido/hda.c`, que viene de HSPSND de
  Hispa-DOS— en Castel: el enlace, las órdenes inmediatas o CORB y RIRB,
  las GPIO, el camino de cada pin que suena hasta un DAC por mezcladores y
  selectores, EAPD) con **/dev/dsp como OSS** (lo más sencillo de POSIX
  para los programas: `write` de muestras de 16 bits; SETFMT, SPEED,
  CHANNELS, STEREO, SYNC, RESET, GETOSPACE, GETODELAY, GETBLKSIZE,
  GETFMTS): 48 y 44,1 kHz (los que tienen todas las tarjetas, sin
  remuestrear), mono (se dobla) o estéreo; uno a la vez (EBUSY). El
  anillo de 64 KB (341 ms) va por delante de por dónde va la tarjeta, y lo
  ya tocado se pone a cero en cuanto se ve: si el programa no da más,
  suena silencio y no lo de la vuelta anterior. Sin la interrupción de la
  tarjeta (el hilo «sonido» mira cada 10 ms), como en Hispa-Pentium. El
  flujo no se para al cerrar sino tras medio segundo de silencio: lo que la
  tarjeta ya ha leído (la de QEMU, unos 30 ms) tiene que salir.
- **Lo demás de la 11 del plan** (imprimir con IPP, suspender, la batería,
  el brillo, HWP) pide ACPICA (los métodos de AML) o mDNS e IPP: queda
  para la 11 b. Y de la 10 b, el navegador, ICU, curl, IPv6 y la libstdc++
  para musl siguen allí (el plan los pone en la 10 b: no se empiezan sin
  dejar cerrado lo de antes).
- **Con KVM** (lo encontró otra sesión con el disco de la etapa 10: con KVM
  se paraba siempre tras HOLACAS con un doble fallo; sin KVM, no). La
  causa: STAR decía 0x10 para el anillo 3, sin el RPL 3; `sysret` pone en
  SS ese + 8, y en los AMD tal cual: SS quedaba 0x18 (RPL 0) en el anillo
  3, y el `iretq` de vuelta de la primera interrupción que lo guardaba (el
  fallo de página de MEMORIA en su primera escritura) daba #GP(0x18); el
  #GP se atendía como del núcleo, fallaba otra vez, y así hasta desbordar
  la pila (lo enseñaron un punto de parada de gdb en `e13` y la pila del
  hilo). El TCG de QEMU no lo mira; los Intel ponen el RPL 3 solos (en
  VirtualBox con VT-x de Intel no pasaba). Ahora STAR lleva 0x13, como
  Linux. Y la batería tiene vueltas **con KVM** (si hay /dev/kvm): `-cpu
  host` con 4 procesadores, el de QEMU por omisión con uno, y por UEFI.
  De paso: con «sinred» no se ponía ni «lo», y un `connect` a 127.0.0.1
  esperaba para siempre; ahora «sinred» deja «lo» y el hilo «red».
- **El cuadro «¿Guardar los cambios?»** de Pluma, Cuentas y Pintura (el
  código de Hispa-Pentium, que se compila igual aquí): lo alto del cuadro
  se calculaba con el alto de la letra y de los controles (U y H) antes de
  que `nuevo_cuadro` los pusiera (los argumentos se calculan antes), así
  que, si era el primer cuadro, con 0: los botones tapaban la pregunta.

### Qué hace

Hispa-64 0.11.0. Los módulos y programas nuevos y lo que cambia:

| Archivo | Qué |
|---|---|
| `hilos64.cas` | `despierta_todos` y `despierta_uno` con el cerrojo de la espera; `expropia_aquí` (los puntos de expropiar); el tiempo de procesador de cada hilo en el tic |
| `sistema.cas`, `procesos.cas` | expropiar al acabar la llamada y al volver de una interrupción al programa; «alarmas», INTERACTIVO; ITIMER_VIRTUAL y PROF, getrusage, CLOCK_*_CPUTIME_ID; `select` y `poll` de más de 64 |
| `entradas.cas`, `porcpu64.cas` | STAR con el RPL 3 (KVM en AMD); la entrada apunta si la interrupción llega del anillo 3 (`desde_usuario`) |
| `pant64.cas` | la consola deja la pantalla con el mutex del pintor |
| `tcp64.cas`, `redcom64.cas` | NewReno, los SACK de la otra punta y los huecos; SACK con datos |
| `prt64.cas`, `msi64.cas`, `xhci64.cas`, `ahci64.cas`, `nvme64.cas` | la INTx del `_PRT` (`intx_prt`, `intx_vacía`, CON_INTX); `pon_intx` no pisa la GSI de otro |
| `hda64.cas` | HD Audio (nuevo) |
| `disp64.cas` | /dev/dsp (OSS) |
| `ip64.cas`, `hispa64.cas` | «sinred» con «lo» |
| `prsmp64.cas` | «Despertar en bucle» |
| `programas/musl/msonido.c` | MSONIDO (nuevo); MSENALES con ITIMER_VIRTUAL y PROF; MPROCESOS con select y poll de 100 tuberías |
| `programas/teclas.py` | `{indicador}` y `--serie` |
| `nucleo32/oficina/{pluma,cuentas,pintura}/dialogos.c` | el cuadro «¿Guardar los cambios?» |

Lo que dice al arrancar (QEMU, q35, `intel-hda` y `hda-output`):

```
Sonido: 00:02.0 8086:2668, HD Audio (GCAP 4401), el códec 1AF4:0012 (con las órdenes inmediatas); el pin 3 (línea) desde el DAC 2; /dev/dsp
Despertar en bucle: uno interactivo que espera un suceso en bucle, señalado 1000 veces por uno normal en el procesador 0: despierta 1000 veces y pasa por delante (1002 expropiaciones), en 6 ms
  ITIMER_VIRTUAL y ITIMER_PROF: SIGVTALRM y SIGPROF al gastar el procesador (50 ms medidos con CLOCK_PROCESS_CPUTIME_ID)
  select y poll de 100 tuberías (descriptores hasta el 201)
  TCP [etapa 11]: 26 recuperaciones rápidas (NewReno), 26 acabadas; 237 ACK con SACK leídos, 0 huecos repetidos por ellos; la ventana de congestión, hasta 28 KB
MSONIDO: todo bien (15 pruebas)
Interrupciones de los discos: NVMe 62 (0 esperas sin aviso), AHCI 4412 (0 sin aviso); GSI tapadas por no apagarse: 0   (sinmsix sinmsi)
```

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **124 pruebas** (eran 118). Tres vueltas
seguidas con el servidor cargado (otras sesiones con QEMU y KVM, carga de
4 a 6 en 4 procesadores), cada una con 122 bien y 2 mal, **y los mal,
distintos cada vez y todos del reloj del TCG de QEMU bajo carga**: con
`ocioso=mwait`, el interactivo se pasó de media 32 ms (el límite, 25); sin
HPET, 43 tics en 1 s (el mínimo, 50); por UEFI con `-cpu max`, 31 tics en 1
s. Lo demás de esos mismos arranques, bien. Y dos de las propias pruebas,
arreglados por el camino: el intérprete buscaba «a medias^C» con el `^`
sin escapar (el grep de hoy lo toma por ancla), y una conexión con
virtio-net que no se cerraba a tiempo (en la recuperación rápida no se
repetía el FIN: arreglado en `tcp64.cas`). `SOLO=castel64`: **79 bien y 1
mal** (CASTEL64 y ENSAMB64 sacan el núcleo de la 11 igual, octeto a octeto;
el mal, `nucleo64/pruebas.sh` dentro, con la conexión de virtio-net de
antes del arreglo del FIN). Unos 75 minutos cada vuelta. Lo de la
etapa 11:

- **El planificador**: «Despertar en bucle» con 1, 2, 4 y 8 procesadores
  (1000 despertares, una expropiación por señal); con el `despierta_todos`
  de antes, el sistema se queda ahí (probado a propósito: no acaba). Y
  MSENALES (alarm, setitimer) con «alarmas» INTERACTIVO y 1 procesador.
- **El intérprete**: cada orden tecleada al ver el indicador, y el
  teclado USB igual.
- **TCP**: de Hispa-64 a Hispa-64 por 127.0.0.1 con `red=pierde`: las
  recuperaciones rápidas (NewReno) y que acaban, los ACK con SACK leídos,
  la ventana de congestión, y los 256 KB de ida y vuelta, iguales; las
  descargas con pérdidas (e1000e), con su sha256.
- **La INTx**: q35 con `sinmsix sinmsi`: los dos NVMe, la AHCI y el xHCI
  por la GSI de su `_PRT`, con sus interrupciones, ARCHIVOS en los siete
  volúmenes y fsck.fat y miraexfat.py desde el anfitrión; el segundo xHCI
  de la prueba de dos controladoras, por su INTx.
- **select y poll** de 100 tuberías (MPROCESOS: 28 pruebas) e
  **ITIMER_VIRTUAL y PROF**, getrusage y CLOCK_PROCESS_CPUTIME_ID
  (MSENALES: 48), estáticos y dinámicos, con 1, 4 y 8 procesadores.
- **El sonido**: `intel-hda` con `hda-output` (2 procesadores) e
  `ich9-intel-hda` con `hda-duplex` (1): MSONIDO (15 pruebas) y lo que
  graba QEMU (`-audiodev wav`), mirado con `nucleo32/sonido/oye.py`: dos
  ráfagas, 1002 ms a 440 Hz y 501–504 ms a 1000 Hz (por los pasos por cero,
  435 y 985–995), **sin cortes**, al nivel escrito (9000).
- **Con KVM** (nuevo, si hay /dev/kvm): `-cpu host` con 4 procesadores
  (las etapas 4 y 7 enteras), el procesador por omisión con 1 y «sinred»
  (MRED por «lo»), y por UEFI con el disco de la imagen: todo en orden.
  Con el núcleo de la 10, el primero da el doble fallo de siempre.
- Lo de las etapas 0 a 10, igual (la unidad en memoria lleva 40 archivos;
  uname 0.11.0).

### Lo que queda para la 11 b (y más adelante)

- **De la 11 del plan**: imprimir (IPP Everywhere: mDNS para descubrir,
  mandar PDF), suspender (S3 o S0ix), la batería, el brillo y HWP/P-states:
  piden **ACPICA** (los métodos de AML: `_BST`, `_BCM`, `_PTS`...), que es
  lo siguiente de fondo; con ella, también los enlaces `_CRS` hechos por un
  método (los LNKA del modo PIC) para la INTx.
- **El sonido**: la mezcla de varios programas a la vez (hoy, uno con
  /dev/dsp; EBUSY para el segundo) y el volumen (en la mezcla, como en
  Hispa-Pentium), los auriculares (mirar si hay algo enchufado y callar los
  altavoces), los Cirrus de los Mac y SONIDO.INI de Hispa-Pentium; la
  entrada (el micrófono); probarlo en el taller (el Realtek del ASUS, el del
  Toshiba). Con KVM, la grabación de QEMU (`-audiodev wav`) pierde a veces
  hasta 130 ms del final de un trozo antes de cambiar la frecuencia (el
  flujo se para y se vuelve a poner): sin KVM, no; por mirar si es lo que
  guarda la tarjeta de QEMU con su temporizador (`use-timer`) o algo
  nuestro.
- **La expropiación al salir de una interrupción en el núcleo**: hoy, la
  que despierta a uno que pasa por delante mientras corre un hilo del
  núcleo le da el procesador en el tic siguiente (como mucho 10 ms); el
  aviso del otro procesador y la vuelta al anillo 3, ya en el acto.
- **El tiempo de procesador**, de 10 en 10 ms (el tic); más fino, con el
  TSC al cambiar de hilo. Y el de un fallo de página del programa cuenta
  como suyo (Linux lo cuenta del núcleo).
- **CUBIC** (si hiciera falta para enlaces largos y rápidos) y SACK al
  repetir tras vencer el plazo (hoy se olvida lo de SACK y se repite todo
  con un segmento de ventana).
- **De la 10 b**, sin empezar (el plan los pone allí): el navegador
  (Ladybird o WPE WebKit), ICU, curl, **IPv6** y la libstdc++ compilada
  para musl.
- Lo de la sección 15 que sigue: las I219 en el taller, el cliente SSH, la
  Wi-Fi en paralelo.

## 18. La etapa 11 b, hecha (25/11/2026): el tic estable, ACPICA, la batería, el brillo y HWP

### Las decisiones

- **Primero, el tic** (los mal de la 11, «sin HPET, 43 tics en 1 s (mínimo
  50)», «UEFI -cpu max, 31 tics en 1 s», «el interactivo, de media 32 ms»).
  No eran del reloj de QEMU, sino nuestros: **el temporizador del APIC se
  calibraba mal**. `mide()` ponía la cuenta y leía después la hora, y lo que
  pasara entre las dos (el TCG traduciendo el código la primera vez, o el
  anfitrión cargado sin darle su hilo al procesador) se contaba como del
  temporizador: salía cada 13,9 ms en vez de 10 (72 tics en 1 s en un
  arranque cualquiera, y menos con el servidor más cargado). Por eso nunca
  salían tics «de más», solo de menos. Ahora la cuenta del APIC, el TSC y
  la hora se leen **juntas** (la hora antes y después de la cuenta, la vez
  que menos hay entre las dos) y sobre 20 ms: 625.000 cuentas cada 10 ms
  (las de QEMU, exactas) con y sin carga. Igual la frecuencia del TSC.
- **Lo que sí es del anfitrión, contado** (no los límites subidos a ciegas):
  si el procesador está parado desde fuera (el anfitrión que no le da su
  hilo; en un equipo de verdad, el SMM), los tics que vencen mientras se
  juntan en uno (el APIC no guarda más de uno pendiente). El tic lo ve con
  el TSC: el temporizador va a su paso, así que desde el último tic que
  llegó a su hora («el ancla») tenían que haber llegado redondeo((ahora −
  ancla) / 10 ms), y los que faltan se han perdido; uno que llega tarde pero
  llega no cuenta (la primera versión contaba cada hueco de más de tic y
  medio, y un tic tarde seguido de uno a su hora salía perdido: 95 + 12 una
  vez). Va en el bloque del procesador (`perdidos`, `huecos`). La etapa 2 dice ahora «Tic: N tics en 1
  s (...), M que no han llegado (H huecos); entre dos cambios del segundo del
  CMOS: ...; el temporizador, cada 10,00 ms (contra el TSC)», y la batería
  pide: **el periodo contra el TSC de 9,80 a 10,20 ms** (lo programado de
  verdad: la relación tic/TSC, que no depende de la carga), los que llegan
  más los que no, **de 95 a 106** en 1 s (de 90 a 110 entre dos segundos
  del CMOS), y que lleguen al menos 30 (90 con KVM). El interactivo de la
  etapa 3 dice también lo que se pasa **sin esos tics** (lo que no es del
  planificador), y eso es lo que se mide (25 ms como mucho).
- **Con KVM, lo principal**: la vuelta de KVM con 4 procesadores pide ahora
  también el tic (90 o más) y la etapa 3 entera (el interactivo incluido).
- **MSENALES con KVM** («getrusage: el tiempo del programa (más de 80 ms)»,
  una vez): con KVM leer el HPET (`clock_gettime`) es salir a QEMU, y mucho
  del rato de ITIMER_PROF es del núcleo. Ahora se pide lo que de verdad se
  sabe: 50 ms del programa como poco (ITIMER_VIRTUAL) y, con lo del núcleo
  por él, 140 (50 + los 90 de ITIMER_PROF) menos lo que se va en contar de
  10 en 10 ms (110).
- **ACPICA, en el núcleo** (no como servicio del anillo 3, como ACPI.BIN de
  Hispa-Pentium). Lo piden cosas del núcleo y en el arranque: las rutas de
  las INTx antes de las tarjetas, apagar después de vaciar los discos y,
  luego, suspender; un servicio llegaría tarde y necesitaría llamadas nuevas
  para los puertos, la memoria física y la configuración PCI. Es lo que hace
  Linux. **El mismo ACPICA** (R2025_04_04, `acpi/acpica/`, bajo la GPL-2.0
  de su licencia triple) y **el mismo núcleo de C** de Hispa-DOS y
  Hispa-Pentium (`acpi/nucleo/`: la memoria, el registro, el controlador
  embebido, la batería y el cable), compilados para 64 bits (`-mcmodel=kernel
  -mno-red-zone -mgeneral-regs-only`) con lo de `acpi/hispa64/`: la entrada
  y la cabecera, la «máquina» (los puertos directos; la memoria física por
  el mapa directo o `mapea_disp`; la configuración PCI por Pci64; dormir y
  la hora, del núcleo) y las llamadas. Sale **ACPICA64.BIN** (161 KB), un
  binario plano enlazado para 0xFFFFFFFFC0000000, que va en la unidad en
  memoria: `acpica64.cas` lo copia ahí (el código de solo leer, los datos
  sin ejecutar), le da 4 MB de montón y lo llama siempre con su mutex (un
  hilo dentro cada vez: `ACPI_SINGLE_THREADED`), en la pila del hilo que
  llama; las funciones del núcleo, por `castel0`..`castel5` (los argumentos
  por la pila, como Castel). Sin el archivo, o si ACPICA no arranca, se
  sigue como antes (lo de las tablas, a ojo; «sinacpica» lo quita).
  Los cambios en `acpi/nucleo/` no cambian Hispa-DOS ni Hispa-Pentium (el
  simulador da lo mismo, octeto a octeto, con el Toshiba): los números de
  las direcciones (`ufis`, `uptr`), `achispa.h` con la rama de 64 bits,
  `bateria_arranca` y `bateria_lectura` por separado, y un gancho para los
  demás avisos (`nucleo_aviso`).
- **Lo que hace con ella**:
  - **el arranque**: las tablas, el espacio de nombres, los `_INI`, el
    controlador embebido (su `_REG`), `\_PIC(1)` (el modo APIC), a `_OSI`
    que sí a todos los Windows (como Linux);
  - **la batería y el cable**: `_STA`, `_BIF`/`_BIX` (con los ciclos),
    `_BST` y `_PSR`, con los Notify del equipo; el hilo «acpi» mira los
    avisos del controlador embebido (`_Qxx`) cada 250 ms y lee la batería
    cada 10 s o en cuanto el equipo avisa;
  - **el botón de encendido** que avisa con Notify (PNP0C0C, el de muchos
    portátiles, por el controlador embebido): como el «fijo» de la FADT,
    que sigue por la SCI;
  - **apagar de verdad**: `AcpiEnterSleepStatePrep(5)` (`\_S5` evaluado,
    `_PTS(5)`, `_SST`) y `AcpiEnterSleepState(5)`; si sigue encendido, lo de
    antes (`\_S5` buscado a ojo);
  - **el `_CRS` de los enlaces de los `_PRT`** que la 10 dejó a medias: las
    tablas que Aml64 no resuelve (los LNKA-LNKD, cuyo `_CRS` es un método
    que lee lo programado en el puente) las resuelve ACPICA
    (`AcpiGetIrqRoutingTable` y `AcpiGetCurrentResources`), con las marcas
    del `_CRS` (en «pc», por nivel y **activa en alto**), y Prt64 las usa
    como las demás;
  - **el brillo** (lo de la 11 b que «si da tiempo»): el primer dispositivo
    con `_BCM`; `_BCL` da los niveles y se pone el más cercano al pedido;
    `_BQC` lo lee.
- **HWP** (si da tiempo): si el procesador lo tiene (Intel desde Skylake),
  IA32_PM_ENABLE y, en cada procesador, IA32_HWP_REQUEST del más bajo al más
  alto, sin «deseado» y con la preferencia (EPP) a medias, como Linux: él
  elige la frecuencia y la baja en reposo. Sin HWP lo dice (los P-states de
  `_PSS`, para más adelante). En QEMU no hay HWP (ni con KVM en el EPYC del
  servidor): solo se ha probado que lo dice.
- **Las dos cosas que vio el coordinador en las capturas**: el reloj de la
  barra del escritorio marcaba la hora UTC (`gmtime_r`): ahora
  `localtime_r`, y las fechas de la oficina (`so_ahora`) también; el fondo
  dice la versión de uname en vez de «etapa 8».
- **El sonido** (la mezcla y el volumen) no ha cabido: sigue en lo que queda.

### Qué hace

Hispa-64 0.11.1.

| Archivo | Qué |
|---|---|
| `apic64.cas`, `reloj64.cas`, `porcpu64.cas` | la cuenta del APIC, el TSC y la hora leídos juntos; los tics que no llegan (`perdidos`, `huecos`); `periodo_tic_us` (contra el TSC) |
| `hispa64.cas`, `prsmp64.cas` | la etapa 2 con los que no llegan y el periodo; el interactivo sin ellos; ACPICA antes de las tarjetas; `apaga_todo`; HWP |
| `acpica64.cas` | ACPICA en el núcleo (nuevo): cargarlo, el hilo «acpi», las rutas, apagar, el brillo, `prueba=acpica` |
| `prt64.cas`, `aml64.cas` | los `_PRT` que no resuelve Aml64, por ACPICA (`ruta_disp`) |
| `acpi64.cas` | la RSDP leída, para ACPICA |
| `acpi/hispa64/` | ACPICA64.BIN (nuevo): `entrada.asm`, `maquina.c`, `servicio.c`, `hispa64.h`, `hispa64.ld`, `hacer.sh` |
| `acpi/nucleo/` | lo de 64 bits (sin cambiar Hispa-DOS ni Hispa-Pentium) |
| `tests/acpi/brillo-qemu.asl`, `haz_brillo.py` | el brillo de mentira (sin iasl: el AML, a mano) |
| `programas/ventanas/ventanas.c`, `nucleo32/oficina/comun/so_hispa64.c` | la hora local; la versión en el fondo |
| `programas/musl/msenales.c` | getrusage con lo del núcleo |

Lo que dice al arrancar (QEMU «pc», con la batería y el brillo de mentira):

```
Tic: 101 tics en 1 s (medido con el HPET), 0 que no han llegado (0 huecos); entre dos cambios del segundo del CMOS: 100 tics y 0 que no han llegado; el temporizador, cada 10,00 ms (contra el TSC)
ACPICA: ACPICA64.BIN, 161 KB (160 KB de código), en 0xFFFFFFFFC0000000 con 220 KB
Batería 1: \_SB_.HBAT
Adaptador de corriente: \_SB_.HACA
ACPICA: en marcha (55 KB de su montón; 0 avisos o errores de ACPICA); \_S5 (0, 0); el brillo, \_SB_.HLCD (50 %)
Energía: sin HWP (el procesador no deja que elija él la frecuencia): la que deja el firmware; en reposo, hlt o mwait
Prueba de ACPICA: la batería al 73 % y con el cable (CMOS 60h y 61h): 1 puesta(s), al 73 %, 3650 de 5000 mAh (de fábrica 7350), con el cable, cargando, 312 ciclos
  y al 41 % sin el cable: 1 puesta(s), al 41 %, 2050 de 5000 mAh (de fábrica 7350), sin el cable, 312 ciclos
  y quitada: 0 baterías puestas
Prueba de ACPICA: el brillo, \_SB_.HLCD, 10 niveles: a 30 % (_BCM) y leído (_BQC): 30; pedido el 77 %: 80 (el nivel de _BCL más cercano)
INTx: las rutas de ACPI (_PRT): 1 tablas resueltas (1 por ACPICA, con 128 entradas por enlaces de _CRS hecho por un método), 128 entradas
```

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **131 pruebas** (eran 124). **Dos vueltas
seguidas, 131 bien y 0 mal cada una**, con el servidor cargado (otras
sesiones con QEMU y, a la vez, `SOLO=castel64`: carga de 3 a 5 en 4
procesadores), y `SOLO=castel64` dos vueltas seguidas a la vez, **80 bien y 0
mal** cada una (CASTEL64 y ENSAMB64 sacan el núcleo igual, octeto a octeto,
con la batería de Hispa-64 dentro). En las dos vueltas, 91 medidas del tic
cada una: de 91 a 101 tics que llegan en 1 s, con 8 y 27 que no llegaron
(en 5 y 8 arranques; 56 y 74 huecos de un tic tarde, que no cuentan), y el
temporizador siempre de 9,99 a 10,00 ms contra el TSC. La 11 dio 31 y 43
tics. Antes de esas dos vueltas, dos con mal de las propias pruebas
(«  MAL» casaba con «MALO»; la INTx de «pc» de la etapa 10 ya no es la de
antes con ACPICA) y una con el recuento de los huecos de antes (95 + 12). Lo
nuevo:

- **El tic**: en cada arranque, el periodo contra el TSC (de 9,80 a 10,20
  ms), los que llegan más los que no (de 95 a 106; entre dos segundos del
  CMOS, de 90 a 110) y que lleguen 30 o más; con KVM, 90 o más, y la etapa
  3 entera (el interactivo, de 2 a 3 ms de media). El interactivo de cada
  arranque, sin los tics perdidos (25 ms como mucho).
- **ACPICA** en «pc» y en q35 con la batería de mentira
  (`tests/acpi/bateria-qemu.aml`, la de las pruebas de Hispa-DOS: sus
  métodos leen la CMOS, que cambia la prueba) y el brillo de mentira
  (`brillo-qemu.aml`): 73 % cargando con el cable, 41 % sin él, quitada; los
  ciclos de `_BIX`; el brillo a 30 y el pedido al 77 %, al 80 de `_BCL`; 0
  errores de ACPICA. ACPICA arranca también en todos los demás arranques
  (sin batería: «sin baterías»).
- **Apagar por ACPICA** (`prueba=acpiapagar`): `_PTS(5)`, AE_OK, y QEMU
  acaba con 0; y con `sinacpica`, lo de antes.
- **Los enlaces de «pc»**: el `_PRT` con los LNKA-LNKD (su `_CRS`, un
  método), resuelto por ACPICA: 128 entradas; la e1000 por la GSI 10 u 11
  de su enlace, sin mirar cada 10 ms; los discos sin MSI ni MSI-X (los dos
  NVMe y la AHCI) por su INTx (por nivel, activa en alto: unas 100
  interrupciones del NVMe y 4.400 de la AHCI, ninguna GSI tapada), ARCHIVOS, fsck.fat y
  miraexfat.py, bien; y con `sinacpica`, mirando la cola, como antes.
- **El reloj de la barra**: con el CMOS en hora local, la hora de Madrid
  (19:47 cuando en UTC eran las 18:46) y «versión 0.11.1» en el fondo.
- **Hispa-DOS y Hispa-Pentium sin cambios**: HSPACPI.BIN y el simulador se
  compilan; el simulador con las tablas del Toshiba da lo mismo, línea a
  línea, que antes de tocar `acpi/nucleo/`.
- Lo de las etapas 0 a 11, igual (la unidad en memoria lleva 41 archivos,
  con ACPICA64.BIN; uname 0.11.1).

### Lo que queda (y más adelante)

- **Suspender** (S3 con `_PTS(3)`, el vector de despertar de la FACS y
  volver a poner todo: APIC, IOAPIC, las tarjetas; o S0ix): con ACPICA ya
  se puede empezar, pero pide guardar y restaurar cada controlador.
- **Los P-states sin HWP** (`_PSS`, `_PCT`, `_PPC` por procesador, con un
  «gobernador» que baje en reposo) y los C-states de `_CST` (hoy, hlt o
  mwait C1); el AMD CPPC.
- **Los GPE y la SCI por ACPICA** (hoy, los avisos del controlador embebido
  se miran cada 250 ms y la SCI solo atiende el botón fijo): el EC por su
  GPE, las tapas de los portátiles (PNP0C0D), los Notify de los
  dispositivos que se enchufan.
- **Los enlaces sin IRQ puesta** (su `_PRS` y `_SRS`, programarlos): hoy
  se cuentan como «sin resolver» y se mira la cola.
- **Imprimir** (IPP Everywhere: mDNS para descubrir, mandar PDF).
- **El sonido**: la mezcla de varios programas y el volumen, los
  auriculares, los Cirrus de los Mac, el micrófono (lo de la sección 17).
- Probar ACPICA en el taller: la batería y el EC del Toshiba y el HP Mini
  (las mismas tablas que ya pasan por el simulador de Hispa-DOS), el brillo
  y el botón de los portátiles.
- De la 10 b y la 11, lo que sigue allí (de la 10 b, curl e ICU, hechos:
  sección 19).

## 19. La etapa 10 b, la base hecha (25/11/2026): curl con BearSSL e ICU

### Las decisiones

- **Por qué la 10 b y no la 12**: el plan pone el navegador (la 10) antes
  de instalar y mantener (la 12), y la 11 y la 11 b se adelantaron porque
  pedían cosas del núcleo que la 10 b no necesitaba (el planificador, la
  INTx, ACPICA). De la 10 b, lo de abajo de todo, lo que cualquier
  navegador (Ladybird o WPE WebKit) pide antes de dibujar una página:
  **bajar por HTTP y HTTPS** (curl) y **el texto de hoy** (ICU). El
  navegador mismo, IPv6 y la libstdc++ compilada para musl, después (abajo).
- **curl 8.14.1, la última con BearSSL** (la 8.15 lo quitó), y no otra
  biblioteca de TLS: BearSSL ya está en `terceros/` (DESCARGA, TLS.BIN,
  HSPTLS.DLL), es MIT, pequeña y sin hilos ni estado global. Las fuentes,
  sin cambiar nada; la configuración, la que saca **su configure** para
  `x86_64-linux-musl` con la musl de Hispa-64 (`lib/curl_config.h`, con las
  opciones en `terceros/curl/LEEME.txt`: HTTP/1.1, HTTPS, FTP, FILE y
  WebSocket; IPv6 pedido; el resolutor de nombres en su hilo), y luego **un
  gcc por archivo** (`hazcurl.sh`, como FreeType): sin autotools en las
  pruebas. Lo que curl pide de BearSSL además del perfil de TLS.BIN
  (`br_ssl_client_init_full`: todas las suites de cliente, 3DES, CBC, CCM,
  el intercambio por RSA, las de AES-NI y SSE2 que elige al arrancar) va
  aparte, en `terceros/bearssl/src64` (43 archivos del mismo
  bearssl-0.6.tar.gz): el Makefile, hazred.sh y los de Hispa-Pentium siguen
  compilando `src/` solo.
- **Las autoridades**: la orden CURL lleva dentro las de siempre
  (`w32/tls/raices`, las mismas que DESCARGA y TLS.BIN) con `CURL_CA_EMBED`;
  con `--cacert`, las de ese archivo. La de libcurl por omisión es
  `/etc/ssl/certs/ca-certificates.crt`, que aún no hay (cada programa le da
  la suya: `CURLOPT_CAINFO`). BearSSL no comprueba un certificado por su IP
  (curl lo dice: «host verification of IP address is not supported»): por
  su nombre, con DNS o con `--resolve`.
- **ICU 77.1** (la de marzo de 2025, Unicode 16), lo que piden Ladybird y
  WebKit para el texto: `source/common`, `source/i18n` y `stubdata` sin
  cambiar nada, compilados con `cxx.sh` (la libstdc++ con musl) un archivo
  cada vez en `build/icu-obj/libicu.a` (unos 5 minutos la primera vez).
  **Los datos, filtrados** con la herramienta de ICU
  (`ICU_DATA_FILTER_FILE`, `terceros/icu/filtro.json`) desde sus fuentes
  (icu4c-77_1-data.zip): los idiomas de aquí (español, catalán, gallego,
  euskera) y el inglés; sin transliteración, sin los diccionarios de cortar
  el tailandés o el chino, sin RBNF ni los nombres de los caracteres; de
  las conversiones, solo windows-1252 (UTF-8, UTF-16 y Latin-1 van dentro
  de ICU): **4 MB** (`icudt77l.dat`) en vez de 31. Van aparte, no dentro
  del programa: ICU los abre de `ICU_DATA` o de la carpeta que se le diga
  (MICU, la suya). Hechos en el PC de Albinyana (las herramientas de ICU
  para el anfitrión); cómo rehacerlos, en `terceros/icu/LEEME.txt`.
- **La zona de ICU**: ICU no entiende la TZ de POSIX que da Hispa-64
  (`CET-1CEST,M3.5.0,M10.5.0/3`) y busca el nombre con `realpath` de
  `/etc/localtime`, como en Linux. Hispa-64 no tiene enlaces simbólicos:
  **`readlink` y `readlinkat`** (eran ENOSYS) dan, de `/etc/localtime`,
  `/usr/share/zoneinfo/<zona>` (Europe/Madrid, Atlantic/Canary...: el
  nombre de la IANA de la `zona=` de la línea de órdenes, `Hora64.zona_iana`),
  ese archivo se abre también (el mismo TZif) y sus carpetas, `/etc`, `/dev`
  y `/proc` «están» (EINVAL: no son enlaces, que es lo que pide el
  `realpath` de musl para seguir); lo que existe da EINVAL y lo que no,
  ENOENT. Sin eso, ICU se quedaba con «CET».
- **Comprobar con lo de fuera**: MICU, compilado igual, corre también en
  Linux (es un programa estático de Linux: pruebas.sh lo corre antes) y sus
  líneas de resultados tienen que salir **iguales** en Hispa-64, como
  MTEXTO. Lo que espera cada prueba está escrito a mano y mirado (el orden
  de la RAE, «1234» sin el punto con NumberFormatter, «juliol del 2026» en
  catalán, el punycode de «ñandú»).
- **Un fallo de fondo que sacó curl: dos hilos se llevaban el mismo
  descriptor.** Con MCURL contra Internet quedaban a veces un socket o un
  texto al acabar y una vez falló un nombre («Could not resolve hostname»).
  Con un programa de prueba (hilos que abren y cierran a la vez) el núcleo
  **se paraba** con un fallo de página en `copia_mem`, leyendo de un bloque
  del montón ya suelto. La causa: `fd_libre` (y `fd_nuevo` de Red64)
  buscaban el primer descriptor libre **sin cerrojo** y la clase se ponía
  después; dos hilos veían libre el mismo, el segundo pisaba al primero (lo
  del primero se perdía: el socket o el texto que quedaban) y, al cerrar uno,
  el otro leía de lo cerrado. curl lo hace siempre: su resolutor de nombres
  va en un hilo (musl abre allí `/etc/resolv.conf` y el socket del DNS)
  mientras el principal abre los suyos. Ahora **se apartan** con el cerrojo
  del proceso (`Procesos.aparta_fd`: la clase `F_APARTADO`, que no vale para
  nada más: EBADF), quien lo pide lo **llena** con el objeto antes que la
  clase (`llena_fd`) o lo **devuelve** si falla (`devuelve_fd`); `close`, con
  el cerrojo (dos hilos no cierran dos veces lo mismo); `dup2` sobre uno
  apartado da EBUSY (como Linux); fork no hereda los apartados. MHILOS lo
  prueba en cada arranque (8 hilos que abren y cierran 800 sockets,
  eventfd, tuberías y `/etc/hosts`, ninguno repetido; con 6.000, el núcleo
  de antes se paraba con 2 y con 4 procesadores). Lo que no se arregla aquí:
  cerrar un descriptor mientras otro hilo está **dentro** de una llamada con
  él (un `read` a medias) aún suelta el objeto debajo; Linux le pone una
  referencia durante la llamada (`fget`/`fput`), y eso queda para después
  (abajo).
- Hispa-64 **0.11.2** (uname: «etapa 10 b (curl e ICU)»).

### Qué hace

| Archivo | Qué |
|---|---|
| `terceros/curl/` | curl 8.14.1 (lib, src, include, con `lib/curl_config.h` de su configure) |
| `terceros/icu/` | ICU 77.1 (common, i18n, stubdata) y `data/icudt77l.dat`, filtrado con `filtro.json` |
| `terceros/bearssl/src64/` | lo de BearSSL 0.6 que pide curl y no está en `src/` |
| `programas/hazcurl.sh` | BearSSL entero en `build/bearssl64-obj`, libcurl en `build/curl-obj`, CURL (con las autoridades dentro) y MCURL |
| `programas/red/mcurl.c` | MCURL: las pruebas de libcurl por 127.0.0.1, con un servidor de HTTP/1.1 dentro; y `MCURL [-c CA] [-r NOMBRE:PUERTO:IP] DIRECCIÓN...`, bajar a la vez con su sha256 |
| `programas/cxx/micu.cpp` | MICU: las pruebas de ICU |
| `programas/cxx/hazcxx.sh` | `libicu.a`, MICU e `icudt77l.dat` |
| `sistema.cas`, `hora64.cas`, `red64.cas` | readlink y readlinkat; `zona_iana`, `ruta_zona`; `/usr/share/zoneinfo/<zona>` |
| `prmusl64.cas` | MICU y MCURL con los de musl, en cada arranque |
| `procesos.cas`, `sistema.cas`, `red64.cas` | los descriptores apartados con cerrojo (`aparta_fd`, `llena_fd`, `devuelve_fd`, `F_APARTADO`); `close` con cerrojo; `dup2` y EBUSY |
| `programas/musl/mhilos.c` | 8 hilos que abren y cierran descriptores a la vez |

Lo que dicen (q35, 2 procesadores, con TCG):

```
MICU: ICU 77.1 (Unicode 16.0), con musl y la libstdc++ (cxx.sh)
  a la española: Ávila avión chico cosa llama luz nube nuez Nuño ñu zapato
  a la tradicional: Ávila avión cosa chico luz llama nube nuez Nuño ñu zapato
  letras: 4 grafemas en 15 unidades de UTF-16 (una bandera, una familia con ZWJ, e + tilde y ñ)
  palabras: Qué|tal|El|navegador|de|Hispa|64|corta|3,5|palabras
  líneas: Un /texto /largo, /con /«comillas» /y /guiones-/de-/unión, /que /se /parte /(bien).
  números: 1.234.567,891; 1.234 (NumberFormat), 1234 y 12.345 (NumberFormatter); 98.765,50 €; 1.234,50 €; en inglés, 1,234,567.891
  la fecha: miércoles, 25 de noviembre de 2026, 20:30; en catalán, 15 de juliol del 2026; en gallego, 15 de xullo de 2026
MICU: la zona del sistema: Europe/Madrid (readlink de /etc/localtime: /usr/share/zoneinfo/Europe/Madrid)
  IDNA: ñandú.Español.es -> xn--and-6ma2c.xn--espaol-zwa.es -> ñandú.español.es
  los idiomas: catalán, euskera
MICU: todo bien (28 pruebas)
MCURL: libcurl libcurl/8.14.1 BearSSL, con la interfaz «multi», por 127.0.0.1
  GET de 1 MB y cinco más por la misma conexión (0 nuevas)
  el plazo de 300 ms: vence a los 305 ms
  «localhost»: por 127.0.0.1
  curl_multi: 16 de 16 bien a la vez (3081400 octetos, la mitad a trozos), en 5795 ms y 7 vueltas de curl_multi_poll
MCURL: todo bien (20 pruebas)
```

MCURL prueba: GET de 1 MB comprobado octeto a octeto y cinco más por la
misma conexión (keep-alive), a trozos, tres redirecciones y
`CURLOPT_MAXREDIRS`, 404 (y con `FAILONERROR`), POST de 40.000 octetos
devuelto, sin `Content-Length` hasta que se cierra, el plazo de 300 ms,
conexión rechazada, «localhost» (con IPv6 pedido y sin IPv6 en el núcleo:
por IPv4), 16 a la vez con `curl_multi` (8 conexiones como mucho, la mitad
a trozos), `curl_url` (la ruta sin `..`, una relativa) y `curl_easy_escape`
con UTF-8. MICU: NFC, NFD y NFKC; ß → SS, la i turca, la sigma final,
foldCase y los títulos; ordenar a la española, a la tradicional (ch y ll
aparte) y sin tildes; los grafemas, las palabras y dónde se puede cortar la
línea (UAX 14); los números y los euros; leer «3,25»; la hora de Madrid en
invierno y en verano, la fecha en español, catalán y gallego, la semana
desde el lunes; los plurales; IDNA (UTS 46) de ida y vuelta; BiDi;
las escrituras; windows-1252; las expresiones regulares de ICU
(`\p{L}`); el nombre de los idiomas.

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **132 pruebas** (eran 131). **Dos vueltas
seguidas, 132 bien y 0 mal cada una**, con el servidor cargado por otras
sesiones (carga de 5 a 6 en 4 procesadores), y `SOLO=castel64` dos vueltas
seguidas después (CASTEL64 y ENSAMB64 sacan el núcleo igual: abajo). Antes
de esas, cinco vueltas con mal, todos de lo nuevo y arreglados: lo que
esperaban las pruebas (la memoria libre con 128 MB, de 110 MB a 100: los
programas de la unidad son ya 18,5 MB; el «=N» de RED.PRB; ORDENES, que dice
«etapa 10 b»), el euro y la Á de MICU por el puerto serie (la consola los
pasa a la página 437: ahora `\u{20AC}`), `sfence` (ensambla.py no la tiene),
MHILOS con 150 vueltas (99 s con 8 procesadores), el plazo de 20 s de MCURL
(16 a la vez llegaron a 25 s con el servidor cargado) y el sonido con cortes
dos veces de cuatro cuando MCURL iba justo antes (ahora va después de
MSONIDO, como en la 11 b). Lo nuevo:

- **MICU y MCURL en cada arranque con musl** (multiboot con 1, 4 y 8
  procesadores, «pc» y q35, 128 MB, UEFI con 1 y 4, y con KVM): MICU, 28
  pruebas, sus líneas iguales a las de Linux y la zona Europe/Madrid (de 630
  a 960 ms); MCURL, 20 pruebas: las 16 a la vez, 1,9 s con 1 procesador, 12,6
  con 4 y 18,3 con 8 (TCG: el mutex que espera al tic, abajo).
- **La red** (e1000e, 2 procesadores, IP fija y el DNS de prueba): MCURL
  baja cinco a la vez (HTTP, a trozos, 5 redirecciones, HTTPS con la
  autoridad de prueba y `-r`) con el sha256 del anfitrión (2,4 y 2,8 s); la
  orden CURL con `-L` (5 redirecciones), con `--cacert` y `--resolve`
  (`ssl_verify_result` 0), sin la autoridad de prueba (código 60), `-f`
  con un 404 (22), por su nombre con el DNS de prueba (por 10.0.2.2) y uno
  que no existe (6); ni un socket ni un objeto al acabar.
- **MHILOS**: 8 hilos que abren y cierran 800 descriptores a la vez,
  ninguno repetido, en cada arranque con musl (el núcleo de antes se paraba,
  o daba 362 repetidos: lo arreglado).
- Lo de las etapas 0 a 11 b, igual (la unidad en memoria lleva 45 archivos;
  uname 0.11.2).

`SOLO=castel64` (con CASTEL64 y ENSAMB64 el núcleo sale igual, octeto a
octeto): dos vueltas seguidas, **80 bien y 0 mal** cada una (dentro,
`nucleo64/pruebas.sh` con CASTEL64 y ENSAMB64: 133 bien y 0 mal).

El PC de Albinyana sirvió para hacer los datos de ICU (sus herramientas para
el anfitrión) y para buscar el fallo de los descriptores (varias QEMU a la
vez); `nucleo64/pruebas.sh` entero allí aún no vale: le faltan el GRUB de
x86_64-efi y su NASM saca otro trampolín (no es de Hispa-64).

Las imágenes de la carpeta del taller
(`Pruebas/Pendientes/VirtualBox/Hispa-64-etapa-10b/`): el disco (`.vdi` e
`.img`) y el CD, con LEEME.TXT: qué probar desde el intérprete (CURL, MCURL
con direcciones de verdad, MCURL y MICU solos).

Además, a mano, contra Internet de verdad (la red de usuario de QEMU sale
por el servidor): `CURL https://hispados.es/` (200, 88.935 octetos, el
certificado de verdad comprobado con las autoridades de dentro), `CURL -L
http://hispados.es/` (que redirige a HTTPS) y `MCURL https://hispados.es/
https://www.google.es/ https://curl.se/` dos veces seguidas (las tres a la
vez en 1,4 s; el sha256 de hispados.es y curl.se, el mismo que en el
anfitrión; ni un socket ni un objeto al acabar).

### Lo que queda (y más adelante)

- **IPv6** (lo siguiente de la red): ND y SLAAC (la de QEMU anuncia
  fec0::/64 y su DNS en fec0::3), ICMPv6 (el eco, los errores), y
  AF_INET6 para UDP y TCP. Hoy las direcciones son `nat32` en todo Ip64,
  Tcp64 y Red64: la forma es un tipo de 128 bits (dos `nat64`) en los
  sockets y las conexiones, con las de IPv4 como `::ffff:a.b.c.d`, para un
  solo camino; `getaddrinfo` de musl pide AAAA solo si hay una dirección
  IPv6 que no sea de enlace. curl ya va con IPv6 pedido (sin él en el
  núcleo, `socket(AF_INET6)` da EAFNOSUPPORT y curl sigue por IPv4).
- **La libstdc++ compilada para musl** y **C++ dinámico**: un
  `x86_64-linux-musl-g++` de verdad (GCC 13.3 con binutils del sistema, al
  estilo de musl-cross-make; gmp, mpfr y mpc solo para compilarlo), hecho
  una vez en el PC de Albinyana y guardado en `build/` (con las sumas de los
  archivos de GCC en un guion `hazgcc.sh`): quita el puente de `cxx.sh` y
  hace las pruebas independientes del GCC del anfitrión (el PC tiene GCC
  15 y el servidor, 13: la libstdc++ del sistema no es la misma);
  `libstdc++.so` con ld-musl para los programas grandes.
- **El navegador**: Ladybird (BSD-2) primero sin ventana (su
  `headless-browser` dibuja en un mapa de bits: se compara con un
  pantallazo), luego su ventana sobre el compositor. Pide además
  libjpeg-turbo, libpng, libwebp, woff2, simdutf, fast_float y Skia (o el
  pintor propio de antes); el JavaScript, su LibJS. WPE WebKit pediría glib,
  libsoup y EGL: más lejos.
- **curl**: `/etc/ssl/certs/ca-certificates.crt` para libcurl (hoy cada
  programa da las suyas, o `CURLOPT_CAINFO_BLOB`), HTTP/2 (nghttp2, MIT),
  `Content-Encoding` con zlib y brotli (están miniz y brotli en
  `terceros/`), los nombres con eñe (IDN) por ICU, y la lista de sufijos
  públicos (las cookies).
- **ICU**: una carpeta de datos fija (`/usr/share/icu/77.1/`), más idiomas
  si el navegador los pide (los datos enteros son 31 MB) y los diccionarios
  de cortar el chino, el japonés y el tailandés.
- **El mutex que se pasa a otro procesador espera al tic** (lo vio la
  prueba nueva de MHILOS): 8 hilos que abren y cierran a la vez sockets o
  tuberías, con 1 procesador, 1,2 ms cada uno; con 4 procesadores (TCG),
  17 ms (`socket` 21 s y `pipe` 20 s las 1.200; `eventfd`, 2 s; `getpid`,
  de 19 a 250 ms). Es lo de la sección 17: el que se despierta en otro
  procesador desde un hilo del núcleo no corre hasta su tic siguiente. Con
  muchos hilos (el navegador) se notará: despertarlo con el aviso entre
  procesadores (como al volver al anillo 3), y que el cerrojo de la red no
  sea uno solo para todo.
- **El núcleo**: una referencia al objeto mientras dura cada llamada con un
  descriptor (para que cerrarlo desde otro hilo no lo suelte debajo:
  `fget`/`fput` de Linux); `readlink` de `/proc/self/exe` (el Proceso solo
  guarda el nombre corto, no la ruta).
- De la 11 b, sin tocar: suspender (S3), los P-states sin HWP (`_PSS`), los
  GPE y la SCI por ACPICA, `_SRS`, imprimir (IPP) y la mezcla y el volumen
  del sonido (sección 18).

## 20. La etapa 10 c, hecha (26/11/2026): lo de fondo del núcleo, el compilador cruzado, IPv6 y la auditoría

### Las decisiones

- **Por qué la 10 c**: lo que la 10 b dejó para antes del navegador (sección
  19, «Lo que queda»): dos fallos de fondo del núcleo que con muchos hilos
  (el navegador) se iban a notar, el compilador de C++ propio (Ladybird pide
  GCC 14 o más, y las pruebas no pueden depender del GCC del anfitrión),
  IPv6 y, del camino, lo de la auditoría del PC de Albinyana (Claude 1) y lo
  que pidió Carlos del intérprete. Ladybird mismo, todavía no: abajo, lo que
  pide.
- **Una referencia al objeto mientras dura cada llamada** (`fget`/`fput` de
  Linux). Cada llamada que usa un descriptor en su primer argumento (read,
  write, recv, accept, ioctl, fstat, las `*at` con su carpeta...: `con_fd`
  en `sistema.cas`; y cada uno que miran poll, select y epoll) lo **toma**
  (`Procesos.toma_fd`: con el cerrojo de los descriptores, una cuenta de
  usos por número y su **generación**) y lo **deja** al acabar
  (`deja_fd`). `close` (y `dup2` encima) **vacía el número en el acto**,
  como Linux (`quita_fd`): si alguna llamada lo estaba usando, lo suyo pasa
  a la lista de **aplazados** del proceso (hasta 32 a la vez; si no cabe,
  `close` cede el procesador y vuelve a probar) y lo suelta la última que
  acaba. Antes, un `close` desde otro hilo a mitad de un `read` soltaba el
  objeto debajo. Primero se hizo de otra forma (el número «cerrado» y sin
  dar hasta que acabase la llamada) y no valía: `dup2` sobre él daba EBUSY y
  **musl repite `dup2` mientras dé EBUSY**: el programa se quedaba dando
  vueltas (lo vio la prueba nueva de MHILOS).
- **«El mutex que espera al tic» no era el mutex: era la TLB.** Midiendo (la
  espera de cada despertar, cuántos avisos de vaciar la TLB y lo que
  costaban) salió la causa de fondo: **cada página de un bloque grande del
  montón** (los de 64 KB o más: el búfer de un socket de UDP, una tubería, los
  de TCP, de 256 KB) **mandaba al liberarse su propio aviso a todos los
  procesadores y esperaba a que vaciasen su TLB**: cerrar un socket de UDP
  eran 17 avisos con su espera; con 4 procesadores y TCG, unos 3 ms cada uno.
  Ahora (`Monton64`) las páginas se quitan de aquí y sus físicas van a una
  **cuarentena** (hasta 2.048, 8 MB) que se devuelve de una vez, de 256 en
  256 con **un solo aviso** (la TLB entera, también lo global) cuando se
  llena o cuando alguien mide la memoria (`vacía_cuarentena`). Es seguro
  porque la zona de los bloques grandes no se reutiliza: una entrada vieja en
  la TLB de otro procesador solo puede llevar a una física que aún está en
  cuarentena, nunca a la de otro; y lo de la cuarentena sigue contando como
  del montón (las cuentas de «la memoria, la de antes» no cambian). Los de
  más de 512 KB, sin cuarentena, con un aviso por cada 64 páginas.
- Y dos más, del planificador, que también ayudan: **el mutex espera un poco
  sin dormir** (hasta 50 µs) si quien lo tiene está corriendo en otro
  procesador (como el «optimistic spinning» de Linux: dormirse y despertarse
  cuesta más que eso), y **uno de la misma prioridad que se despierta pasa
  por delante** del que corre en su procesador si este lleva ya 100 µs de su
  turno (con el aviso entre procesadores, `V_PLAN`; antes, solo si era de
  más prioridad, y si no esperaba al fin del turno del otro, hasta 20 ms).
- **Los cortes del sonido después de MCURL** (sección 19): la misma causa.
  MCURL deja sus conexiones en TIME_WAIT (2 s) y el hilo «red» las suelta
  mientras suena MSONIDO: 16 conexiones con sus búferes de 256 KB eran
  cientos de avisos de vaciar la TLB, cada uno con las interrupciones
  quitadas en un procesador mientras espera a los demás. Con la cuarentena
  son unos pocos (lo de cómo se ha probado, abajo).
- **El compilador cruzado, `x86_64-hispa64-linux-musl`** (con los nombres
  cortos `x86_64-hispa64-musl-gcc` y `-g++`; «hispa64-musl» a secas no lo
  admite el `config.sub` de GCC: el sistema tiene que ser `linux-musl` para
  que GCC use lo de musl). `programas/cxx/hazgcc.sh`, al estilo de
  musl-cross-make: **binutils 2.44, GCC 14.3.0** (C y C++; el 14 y no el
  13.3 que decía el plan porque Ladybird pide GCC 14 o más) y **musl 1.2.6**
  de `terceros/musl` (con sus parches) compilada con ese mismo GCC en su
  raíz; gmp 6.3.0, mpfr 4.2.2 y mpc 1.3.1 solo para compilarlo (y m4 1.4.19,
  que el PC no tiene). Los tar de GNU, con su SHA-256 en el guion (las
  firmas, comprobadas con `gnu-keyring.gpg`). Los programas del anfitrión
  van **estáticos** (corren en cualquier Linux x86-64: se hizo en el PC de
  Albinyana, con glibc 2.43, y se usa en el servidor, con la 2.39) y la
  carpeta se puede mover (todo relativo a ella). Con 12 hilos, unos 25
  minutos; deja `build/cruzado/` (253 MB) y `build/cruzado.tar.xz` (61 MB;
  `build/` no va a git: se rehace con `HILOS=12 hazgcc.sh` o se copia el tar).
- **`cxx.sh` ya no usa el GCC del anfitrión**: llama al cruzado
  (`-static` por omisión; `-dinamico` para enlazar con `libstdc++.so.6` y
  `libgcc_s.so.1`); sin él, dice cómo hacerlo (con `HISPA64_PUENTE=1`, lo de
  antes: el g++ del sistema y `puente.c`). La libstdc++ es la de GCC
  compilada para musl (el modelo de locale «generic»): sin puente para
  `newlocale` ni `strerror_r`. HarfBuzz, ICU, MCXX, MTEXTO y MICU, con él
  (lo compilado con otro compilador se rehace solo: `.compilador`).
- **C++ dinámico**: **MCXXD** (la misma prueba que MCXX) con
  `libstdc++.so.6` y `libgcc_s.so.1` en la unidad en memoria (`/lib`), por
  ld-musl.
- **IPv6, con un solo camino para las dos.** En vez de pasar a 128 bits
  todas las direcciones de Ip64, Tcp64 y Red64 (y las colas de los
  datagramas), cada dirección de IPv6 se guarda **una vez en una tabla**
  (`Redcom64.ficha_de`: 1.024, las de las interfaces fijas y las demás se
  reciclan, la más vieja, si ningún socket la usa y lleva un minuto sin
  verse) y los sockets, TCP y UDP llevan **su ficha**, un número de 32 bits
  del 240.0.0.0/8, la «clase E» que IPv4 no usa en ninguna red. Así, todo lo
  que ya sabía de direcciones (buscar la conexión, el puerto, la suma de la
  cabecera falsa, que ahora mira si es una ficha) vale para las dos sin
  tocarlo: `ip_envía` y `udp_envía` ven que «a» es una ficha y salen por
  IPv6; `entra_ip6` da a `entra_udp` y a TCP las fichas de quien manda y a
  quién. Las de IPv4, en un socket de IPv6, como **`::ffff:a.b.c.d`** solo
  en la frontera con el programa (`lee_dir`, `da_dir`).
- **Lo de IPv6**: la dirección **de enlace** (fe80:: y el identificador de la
  MAC, EUI-64) en cuanto hay enlace; **RS** (tres, de 4 en 4 s) y, con el
  **anuncio del router**, la dirección de **SLAAC** (su prefijo de /64 con la
  marca A), el router (si su vida no es 0), el MTU y el **DNS** (RDNSS, RFC
  8106: va a `/etc/resolv.conf` si la interfaz no tiene uno de IPv4); los
  **vecinos** (ND: NS a la dirección solicitada, NA con la MAC, el paquete
  que espera, tres intentos); **ICMPv6** (el eco, contestar a los ping, los
  «ping sockets» de `IPPROTO_ICMPV6`, «puerto inalcanzable» a UDP y lo que
  llega inalcanzable, a TCP y al UDP conectado); las cabeceras de extensión
  de salto a salto y de destino, saltadas. **AF_INET6** en los sockets:
  TCP, UDP y el ping; `IPV6_V6ONLY` (sin él, uno en `[::]` recibe también a
  los de IPv4, como Linux), `IPV6_UNICAST_HOPS`, `SO_DOMAIN`. Las e1000
  reciben ya toda la multidifusión (MPE: la de IPv6); las Realtek, virtio y
  las de USB ya lo hacían. «sinipv6» en la línea de órdenes lo apaga. Sin
  trozos, sin DAD (se da por buena la dirección), sin las direcciones
  temporales (RFC 8981) ni DHCPv6: abajo.
- **De la auditoría** (`auditorias/mejoras`, Claude 1): su parche, revisado
  y aplicado tal cual (H1, TCP según el RFC 5961: el límite de abajo de la
  ventana también con SYN o FIN, el RST solo justo en `rcv_nxt`, y un
  «challenge ACK» ante un SYN o un RST dentro de la ventana; H2, `sendmsg`
  sin dar la vuelta al sumar los trozos ni copiar más de lo reservado; H5,
  los LED de HID; H6, `wMaxPacketSize` 0; H7, `clone` con un TLS no
  canónico, EPERM; H8, el RIP de la señal en `al_volver_`; H9, el `mmap` de
  `/dev/fb0`), con sus pruebas nuevas en la batería (H2 en MRED6, H7 en
  MHILOS). Y de su sección 2: **la tabla de arreglos** (un `iretq` de vuelta
  al programa que falla en el anillo 0, ya con el GS del programa, cierra el
  programa con SIGSEGV en vez de parar el núcleo: Excep64 pone el GS del
  núcleo y sigue en `Entradas.E64_arreglo`; `prueba=salida` le pone a
  MBUCLE un RIP no canónico justo antes del `iretq`, y la prueba va con
  KVM: con TCG, QEMU deja pasar ese `iretq` y el fallo llega ya en el anillo
  3, por el camino de siempre; las copias hacia el programa ya
  van por el mapa directo, con el mutex de la memoria, y no pueden fallar; el
  `sysret` no canónico ya se mira antes); **el DNS** (el de musl: el id de
  cada pregunta, de `getrandom`, no de la hora, y la respuesta solo con su id
  **y su pregunta**, RFC 5452: `terceros/musl/parches-hispa/`) y **los
  puertos de salida, cada vez al azar** (RFC 6056; antes, seguidos desde uno
  al azar). TCP ya empezaba cada conexión con un número al azar entero
  (`azar32`, ChaCha20): más que lo que pide el RFC 6528.
- **ORDENES, en español** (lo pidió Carlos: «en una demostración no es
  español»): los nombres de Hispa-8086 y Hispa-386 (`listar`, `mostrar`,
  `eco` y `escribir`, `donde`, `creardir`, `borrardir`, `borrar`, `copiar`,
  `mover` y `renombrar`, `limpiar`, `ver`, `ayuda`, `salir`), en mayúsculas
  o minúsculas; los de siempre en inglés valen también, y `ayuda` los dice
  al final. Y **DEMO**, el programa de Castel de la captura de hispados.es
  (`programas/demo.cas`: saluda, 6 por 7, la fecha y la hora de Madrid con
  el cambio de horario de la UE, unos euros).
- Hispa-64 **0.11.3** (uname: «etapa 10 c (IPv6 y C++)»).

### Qué hace

| Archivo | Qué |
|---|---|
| `procesos.cas`, `sistema.cas` | `toma_fd`, `deja_fd`, `quita_fd`, los aplazados; `con_fd`; poll y epoll con cada descriptor tomado; `salida_mala`; `prueba=salida` |
| `monton64.cas` | la cuarentena de los bloques grandes (`vacía_cuarentena`) |
| `sinc64.cas`, `hilos64.cas`, `porcpu64.cas` | el mutex que espera un poco si el dueño corre; pasar por delante al despertar (`turno_tsc`, 100 µs) |
| `entradas.cas`, `excep64.cas` | la tabla de arreglos (`E64_iret1`, `E64_iret2`, `E64_arreglo`) |
| `redcom64.cas` | las fichas de IPv6 (`ficha_de`, `dir_de`, `es_ficha`, `escribe_ip6`); IPv6 en Ifz; `dom` y `v6solo` en Sock |
| `ip64.cas` | IPv6, ICMPv6, ND, SLAAC, RS y RA, RDNSS; los puertos al azar |
| `red64.cas`, `tcp64.cas` | AF_INET6, `sockaddr_in6`, ::ffff:, IPV6_V6ONLY, el ping de ICMPv6; la MSS con IPv6; el DNS de IPv6 en resolv.conf |
| `intel64.cas` | MPE (la multidifusión) |
| `programas/cxx/hazgcc.sh`, `cxx.sh`, `hazcxx.sh` | el compilador cruzado y su uso; MCXXD |
| `programas/red/mred6.c` | MRED6: IPv6 por ::1 (sin tarjeta) y, con `red NOMBRE PUERTO`, con la red |
| `programas/red/servidores.py` | `http6` (en ::1) y el AAAA de los `*6.prueba` |
| `programas/ordenes.c`, `programas/demo.cas` | las órdenes en español; DEMO |
| `terceros/musl/parches-hispa/` | el id del DNS y la pregunta |

Lo que dicen (q35, 2 procesadores, con KVM):

```
MRED6: IPv6 por ::1, sin tarjeta
  inet_pton, inet_ntop y getaddrinfo de «::1»
  TCP por [::1]:55558: connect, accept, getpeername, 200 KB de ida y vuelta en 272 ms
  los dos a la vez: uno de IPv6 en [::] recibe a 127.0.0.1 como ::ffff:127.0.0.1
  IPV6_V6ONLY: el de IPv4, rechazado
  UDP por [::1] y a ::ffff:127.0.0.1; el puerto inalcanzable (ICMPv6): ECONNREFUSED
  ping de ICMPv6 a ::1: contesta
  los errores: EAFNOSUPPORT, ENETUNREACH; sendmsg con trozos que dan la vuelta, rechazado
MRED6: todo bien (25 pruebas)
/> MBUCLE                         (con prueba=salida)
MBUCLE: doy vueltas sin llamar al sistema (Ctrl+C me para)
El programa MBUCLE (proceso 2) ha querido volver con unos registros que no valen (CS, SS o RIP de su marco): se cierra (SIGSEGV).
(MBUCLE se ha cerrado por la señal 11, SIGSEGV: una dirección que no es suya)
/> DEMO
Hola, soy un programa de Castel, el lenguaje en español de Hispa-DOS.
6 por 7 son 42.
Hoy es jueves, 26 de noviembre de 2026, y en Madrid son las 09:14 (horario de invierno).
```

### Cómo se ha probado

`castel/nucleo64/pruebas.sh`: **134 pruebas** (eran 132). **Dos vueltas
seguidas, 134 bien y 0 mal cada una** (66 y 67 minutos), con el servidor cargado por
otras sesiones. Antes, dos vueltas a medias, con lo que faltaba y arreglado:
la memoria libre con 128 MB (la unidad en memoria lleva 3,5 MB más:
desde 90 MB), la expresión de la tabla de arreglos, que con TCG el `iretq`
no falla (ahora con KVM), el `ud2` (ensambla.py no la tiene: en octetos) y
la línea del anuncio del router, mezclada con lo de otro procesador (ahora en
el resumen de la red). Y `CASTEL64` y `ENSAMB64` sacan el núcleo igual,
octeto a octeto (comprobado a mano: el ensamblador de CASTEL64, igual al de
ccastel.py, y lo de ENSAMB64, igual a lo de NASM). Lo nuevo:

- **MHILOS** (en cada arranque con musl): los 8 hilos que abren y cierran 800
  descriptores, con TCG en el servidor, de 105 a 144 ms con 1 procesador, 1,8
  s con 4 y de 1,9 a 2,5 s con 8 (la 10 b medía 17 ms por cada uno con 4:
  unos 21 s); **con KVM y 4 procesadores, de 770 ms a 41** (el núcleo de
  antes y el de ahora, el mismo MHILOS). En el PC de Albinyana (TCG, sin
  carga): con 4, de 7,5 s a 4,4; con 8, de 29 s a 12-14. Lo que costaba: de
  518 avisos de vaciar la TLB (1,5 s de espera) a 133 (0,25 s), y el
  despertar (de media 1,5 ms con TCG, 0,12 con KVM). Y cerrar una tubería
  mientras otro hilo lee de ella: EBADF para las llamadas nuevas, `dup2`
  encima vale enseguida (como Linux), el `read` de antes acaba con lo que se
  escribe después y, al acabar, la tubería se suelta (EPIPE). Y `clone` con un
  TLS no canónico: EPERM (auditoría H7).
- **El sonido después de MCURL**, otra vez en su orden: con el núcleo de
  antes, en el PC (TCG, seis a la vez), la segunda ráfaga salía cortada 3
  veces de 3 (609 a 627 ms en vez de 500, un corte); con el de ahora, 0 de 3
  (492 a 504 ms); en la batería, sin cortes.
- **MCXX y MCXXD** (el compilador cruzado; estático y dinámico): 35 pruebas
  cada uno, en cada arranque con musl; MICU, MTEXTO y MCURL, compilados con él,
  igual que antes (MICU y MTEXTO, las mismas líneas que en Linux).
- **MRED6**, 25 pruebas por ::1 en cada arranque con musl; y **IPv6 por la
  red de QEMU** (e1000e, 2 procesadores, IP fija y el DNS de prueba): la
  dirección de SLAAC (`fec0::5054:ff:fe12:3456/64`), el router (`fe80::2`;
  la red de usuario de QEMU no manda RDNSS), el AAAA de `anfitrion6.prueba`
  (fec0::2), tres pings de ICMPv6, un GET por TCP sobre IPv6 (1 MB en unos
  370 ms) y MCURL y CURL a `http://[fec0::2]:PUERTO/` con el sha256 del
  anfitrión; ni un socket al acabar.
- **ORDENES** con las órdenes en español (y DIR y echo, en inglés), `ayuda`
  y **DEMO** (6 por 7 y la hora de Madrid, la del anfitrión entre antes y
  después); y la **tabla de arreglos** con KVM (`prueba=salida`).
- Lo de las etapas 0 a 11 b y la 10 b, igual (la unidad en memoria lleva 50
  archivos; uname 0.11.3). curl_multi (16 a la vez, TCG): 2,7 s con 1
  procesador, 14,6 con 4 y 23,4 con 8 (como en la 10 b: lo de TCG, abajo).

El PC de Albinyana hizo el compilador cruzado (12 hilos, unos 25 minutos; y
otra vez la musl, con el parche del DNS), las medidas de MHILOS con 1, 4 y 8
procesadores y la prueba del sonido (los núcleos de antes y de ahora a la
vez). `nucleo64/pruebas.sh` entero allí sigue sin valer del todo: no tiene
KVM para carlos; el GRUB de x86_64-efi ya lo tiene y su NASM 3.01 se
sustituye por un 2.16.01 compilado en `/mnt/castelpc/h64/herr/nasm`.

Las imágenes de la carpeta del taller
(`Pruebas/Pendientes/VirtualBox/Hispa-64-etapa-10c/`): el disco (`.vdi` e
`.img`) y el CD, arrancados antes en QEMU (el disco por UEFI y el CD por la
BIOS: 0.11.3, la dirección de SLAAC, MRED6 y MCXX bien), con LEEME.TXT: cómo
crear la máquina en VirtualBox y qué probar (ayuda, DEMO, MCXX y MCXXD,
CURL por HTTPS, MRED6, IPv6 con la red, MHILOS).

### El navegador: lo que pide Ladybird sin ventana (el siguiente paso)

El primer paso del navegador, según el plan (sección 19), es **Ladybird sin
ventana**: su `headless-browser` (LibWeb y LibJS, sin Qt: el «chrome» de
Ladybird es aparte y en modo headless no se usa) carga una página y saca
**un PNG** (`--screenshot`) o **el texto** (`--dump-text`, `--dump-layout`),
que se comparan con lo que saca el mismo programa en Linux, como MICU y
MTEXTO. No cabía hoy; lo que hace falta, por orden:

1. **Lo del núcleo** (lo que Ladybird da por hecho de un POSIX de hoy):
   - **AF_UNIX** (`socketpair` y los de ruta), con **SCM_RIGHTS** (pasar
     descriptores): Ladybird es de varios procesos (WebContent,
     RequestServer, ImageDecoder) que se hablan por sockets de Unix y se
     pasan descriptores; hoy `socketpair` da EOPNOTSUPP. Es lo más grande.
   - **memoria compartida por descriptor**: `memfd_create` (o
     `shm_open` sobre `/dev/shm`, que ya hay) con `ftruncate` y `mmap
     MAP_SHARED` de verdad (Core::AnonymousBuffer: los mapas de bits que se
     pasan los procesos).
   - `readlink("/proc/self/exe")` (para encontrar los demás programas y sus
     recursos), `posix_spawn` con sus acciones de descriptores (ya va con
     clone y CLONE_VFORK), `pthread_setname_np`, `sched_getaffinity` con el
     número de verdad, `getrusage`, `timerfd`/`eventfd` (ya están).
   - Muchos hilos (cada proceso tiene los suyos): lo de esta etapa (el mutex,
     el despertar y la TLB) es lo que hacía falta para eso.
2. **El compilador**: GCC 14.3 con C++23 (`build/cruzado`, de esta etapa);
   CMake y Ninja en el anfitrión (para compilar: no van a Hispa-64), con un
   archivo de «toolchain» de CMake para `x86_64-hispa64-linux-musl`, en el
   PC de Albinyana (son varias horas de compilar con 12 hilos).
3. **Las bibliotecas de terceros** (todas con licencia compatible con la
   GPL-2.0; en `terceros/`, compiladas con el cruzado): **Skia** (BSD-3: lo
   que dibuja; la parte de la CPU, sin GPU ni Vulkan), libjpeg-turbo
   (BSD/IJG), libpng (libpng), libwebp (BSD-3), woff2 (MIT), simdutf
   (MIT/Apache-2.0), fast_float (MIT), SQLite (dominio público: las
   cookies y la caché), libxml2 (MIT), fontconfig (MIT, o buscar las letras
   a mano); **OpenSSL 3** (Apache-2.0: compatible con la GPL-3, **no** con
   la GPL-2.0 sola; Hispa es «GPL-2.0 o posterior», así que el conjunto
   puede ir como GPL-3, pero hay que decidirlo; si no, curl con BearSSL y
   la capa de Ladybird que usa OpenSSL para su LibCrypto hecha sobre
   BearSSL o monocypher). **Ya están**: FreeType y HarfBuzz (etapa 10), ICU
   (10 b), curl (10 b), zlib/brotli (miniz y brotli en `terceros/`).
   Sin ffmpeg (el vídeo y el audio de las páginas, más adelante), sin
   libavif ni libjxl al principio.
4. **Ladybird mismo** (BSD-2), la última versión fija que compile con GCC
   14: AK, LibCore (con el bucle de sucesos sobre `poll`), LibIPC, LibGfx
   (con Skia), LibJS, LibWeb, LibWebView y `headless-browser`; RequestServer
   (las descargas, con curl). Lo que no sea de Linux de verdad y Hispa-64 no
   tenga, con `#ifdef` en una capa propia (`Platform/Hispa64`), no
   cambiando Ladybird por dentro.
5. **La prueba**: `headless-browser --dump-text` de unas páginas de prueba
   (HTML, CSS, JavaScript, una imagen, una letra web), servidas por
   `servidores.py`, con el texto igual que en Linux; y `--screenshot`
   comparado con el de Linux (los mismos píxeles, o casi: el suavizado).

Después, su ventana sobre el compositor de la etapa 8 (con LibWebView y una
capa propia en vez de Qt) y el ratón y el teclado.

### La etapa futura: el driver de NVIDIA (Turing en adelante)

Para los equipos con una gráfica de NVIDIA de 2018 en adelante (Turing: las
RTX 20 y GTX 16; Ampere, Ada...): un driver de verdad (el modo de la
pantalla, el cursor y, más adelante, la aceleración) a partir de
**`open-gpu-kernel-modules`** de NVIDIA (el módulo de núcleo abierto, con
licencia doble MIT/GPL-2.0: la MIT nos vale), que hace casi todo hablando
con el **GSP** (el procesador que lleva la propia tarjeta) y su **firmware**
(`gsp_*.bin`, de `linux-firmware`, redistribuible tal cual). Lo nuestro
sería la capa del sistema que ese código pide (la memoria, el PCI, las
interrupciones MSI-X, los temporizadores, los cerrojos: su «os-interface»),
en un módulo propio, y cargar el firmware. **El banco de pruebas: la RTX
3060 (Ampere, GA106) del PC de Albinyana**, arrancando Hispa-64 desde una
memoria USB en ese mismo PC (con UEFI; el GOP de la tarjeta ya da la
pantalla mientras tanto). Pide antes: el cargador de módulos del núcleo (o
compilarlo dentro), y arrancar desde USB en ese PC (hoy se usa con
Windows y WSL). No se empieza todavía.

### Lo que queda (y más adelante)

- **El navegador**: lo de arriba (AF_UNIX con SCM_RIGHTS y `memfd_create`
  primero; Skia y las demás bibliotecas; Ladybird sin ventana).
- **IPv6**: los trozos (la cabecera de fragmentación: hoy se tiran), DAD (la
  detección de duplicados antes de usar la dirección), las direcciones
  temporales (RFC 8981), DHCPv6, MLD (para los conmutadores que filtran la
  multidifusión), las vidas de las direcciones y del router (hoy, para
  siempre), el MTU de la ruta (ICMPv6 «paquete demasiado grande»), y
  `::1 localhost` en `/etc/hosts` (no se ha puesto aún: los que piden
  «localhost» seguirían yendo por IPv4, pero cambiaría lo que eligen curl y
  musl); IFCONFIG, sin las de IPv6 (las dice el núcleo al tenerlas).
- **El núcleo**: `dup2` sobre un descriptor que otro hilo está **abriendo**
  da EBUSY (como Linux; musl lo repite); los aplazados, 32 por proceso; de
  la auditoría, **H3, H4 y H11 a H13** (los que piden cerrojos nuevos: hay
  que hacerlos con calma y con su prueba de carrera, como MHILOS para los
  descriptores), y la tabla de arreglos también para las copias si algún
  día dejan de ir por el mapa directo.
- **Con TCG** (QEMU sin KVM) y 4 u 8 procesadores, abrir y cerrar a la vez
  sigue costando (los avisos entre procesadores son lentos en TCG: lo que
  queda de MHILOS es eso; con KVM, 41 ms).
- El compilador cruzado: hacer también así lo de C (hoy, el gcc del
  anfitrión con las cabeceras de musl: `musl-gcc`), y que pruebas.sh lo
  rehaga solo si falta (hoy lo dice y no compila los de C++).
- De la 11 b, sin tocar: suspender (S3), los P-states sin HWP, los GPE y la
  SCI, `_SRS`, IPP y la mezcla del sonido.
- La etapa 14 (NVIDIA): sin empezar.

## 21. La etapa 10 d, hecha (26/11/2026): los sockets de Unix, la memoria compartida por descriptor y el vigilante

### Las decisiones

- **Por qué la 10 d**: es lo primero de la lista de la sección 20 («lo que
  pide Ladybird sin ventana»): Ladybird es de varios procesos (el navegador,
  WebContent, RequestServer, ImageDecoder) que se hablan por **sockets de
  Unix**, se pasan **descriptores** y comparten los mapas de bits por
  **memoria con descriptor** (Core::AnonymousBuffer: `memfd_create`,
  `ftruncate` y `mmap MAP_SHARED`).
- **Los sockets de Unix, un módulo propio** (`unix64.cas`, la clase de
  archivo abierto 17, `F_UNIX`), no dentro de Red64: no tienen nada de la
  pila de red. Sistema reparte cada llamada (41 a 55 y 288) por la clase del
  descriptor; `socket(AF_UNIX, ...)` y `socketpair` (53, antes EOPNOTSUPP) los
  hace Unix64. SOCK_STREAM, SOCK_DGRAM y SOCK_SEQPACKET, como Linux.
- **Una cola de mensajes por socket** (la del que recibe): cada envío es un
  mensaje (los de flujo, de hasta 64 KB cada uno), con quien lo manda (pid,
  uid y gid: SCM_CREDENTIALS), su nombre (para recvfrom) y los descriptores que
  viajan con él. En los de flujo se leen seguidos, pero un mensaje con
  descriptores no se junta con lo de antes y la lectura se para después de
  él, como Linux (así los descriptores llegan con su mensaje: LibIPC cuenta
  con eso). Lo que cabe en cada cola: 256 KB (contando 256 octetos por
  mensaje) y, en los de datagramas, 64 mensajes; poll da POLLOUT con la
  mitad libre (como `unix_writable` de Linux: el que espera a POLLOUT no
  vuelve para escribir un poco y quedarse otra vez sin sitio).
- **Un solo mutex para todos los sockets de Unix**: el otro extremo puede
  soltarse en cualquier momento (otro proceso lo cierra), y con el mutex
  tomado nadie se suelta mientras se mira; lo del programa se copia antes de
  tomarlo (al mandar) o después de soltarlo (al recibir), a un búfer del
  núcleo. Las esperas, en Sondeo64 (como la red): poll, select y epoll los
  ven con `listo_unix`.
- **Pasar descriptores (SCM_RIGHTS)**: al mandar, cada descriptor se toma
  (`toma_fd`, el de la 10 c) y se apunta su clase, su objeto y su
  O_NONBLOCK con una referencia más (`Procesos.otro_fd_obj`, nueva: como
  dup); al recibir, cada uno es un número nuevo del programa (con
  MSG_CMSG_CLOEXEC, FD_CLOEXEC). Si no caben en el búfer de control, los de
  más se cierran y se da MSG_CTRUNC (en CMSG_SPACE de uno caben dos, por el
  relleno hasta 8: igual que Linux). Al soltar un socket con mensajes en su
  cola, sus descriptores se cierran **sin el mutex** (cerrar uno puede soltar
  otro socket de Unix). Hasta 253 por mensaje (SCM_MAX_FD).
- **Los nombres**: bind a una ruta (relativa: desde la carpeta actual), a un
  nombre abstracto (el primer octeto, 0) o el automático (bind con solo la
  familia: «\0» y cinco cifras). **La ruta no crea un archivo en el disco**:
  es un nombre del núcleo; `stat` lo ve como S_IFSOCK, `unlink` lo quita (el
  socket sigue, con su nombre para getsockname) y se suelta al cerrarlo. Es
  lo que usan los programas (unlink antes de bind) sin tocar los discos, que
  casi siempre son de solo leer. connect a una ruta que no está: ENOENT; a un
  abstracto que no está, o a uno que no escucha: ECONNREFUSED, como Linux.
- **SO_PEERCRED** (el pid del otro al conectar o al hacer el socketpair),
  SO_PASSCRED, SO_TYPE, SO_DOMAIN, SO_PROTOCOL, SO_ERROR, SO_ACCEPTCONN,
  SO_SNDBUF y SO_RCVBUF, SO_RCVTIMEO y SO_SNDTIMEO; FIONREAD, FIONBIO,
  TIOCOUTQ; shutdown (el otro ve el final, o EPIPE); EPIPE con SIGPIPE salvo
  con MSG_NOSIGNAL; si un extremo se va con lo suyo sin leer, el otro recibe
  ECONNRESET una vez (como Linux).
- **`memfd_create` es la memoria de /dev/shm sin nombre** (Disp64, etapa 8):
  ya tenía `ftruncate`, `mmap MAP_SHARED` de verdad (las mismas físicas en
  cada proceso, con su cuenta en Espacios) y soltarse cuando nadie la tiene
  abierta ni puesta. memfd_create (319) hace una ya «borrada» (sin entrada en
  la tabla de nombres: no cuenta para sus 64). Con sus **sellos**
  (`F_ADD_SEALS`, `F_GET_SEALS`: SHRINK y GROW en ftruncate, WRITE y
  FUTURE_WRITE en un mmap de escribir; sin MFD_ALLOW_SEALING, ya sellada con
  F_SEAL_SEAL). Se pasa a otro proceso por SCM_RIGHTS como cualquier
  descriptor.
- **El cuelgue de la 0.11.3 en VirtualBox con 4 procesadores** («Despertar
  en bucle», con la BIOS y con UEFI; con 1 procesador, bien): no ha salido en
  QEMU en 290 arranques (KVM con 4 y 8 procesadores; con 4 procesadores en 1
  o 2 núcleos del anfitrión, que es lo que hace VirtualBox en un equipo
  cargado; PIIX sin HPET y sin x2APIC, como VirtualBox; y TCG). Lo que se ha
  hecho, en vez de adivinar:
  - **el vigilante** (Hilos64.vigila, desde el tic del procesador 0, que mira
    a los demás, y del 1, que mira al 0, cada medio segundo): un procesador
    en marcha cuyo tic no se mueve en 5 s se ha quedado con las
    interrupciones quitadas; se le manda un NMI y Excep64 dice, en la
    pantalla, «El vigilante: este procesador lleva 5 s sin atender su tic» y
    la función y quién la ha llamado (antes, el sistema se quedaba quieto sin
    decir nada). Uno ocioso con hilos en su cola 2 s seguidos sin cambiar de
    hilo (un aviso de replanificar perdido): se dice entre paréntesis y se le
    avisa otra vez. Y la hora del núcleo que va hacia atrás, también se dice.
    Con `prueba=vigilante` (un hilo que quita las interrupciones y da
    vueltas), en la batería;
  - **despertar con límite**: `Hilos64.despierta` esperaba sin fin a que el
    hilo despertado dejase su procesador; si en 5 s no lo deja, se para y lo
    dice (el hilo y el procesador);
  - **el HPET de 32 bits** se leía como si fuese de 64: a los 5 minutos (a
    14,3 MHz) la hora volvía atrás y los que dormían (también el hilo que
    pinta la pantalla) no despertaban. Ahora se suma como el reloj de ACPI.
    `hpet32` en la línea de órdenes lo hace pasar por ahí (y pone el
    contador a 4 s de dar la vuelta): en la batería, con 4 procesadores.
  Lo que diga en VirtualBox el vigilante (o que ya no se cuelgue) dirá la
  causa; la imagen va en `Pendientes/VirtualBox/Hispa-64-etapa-10c-arreglo/`.
- **De la auditoría (sección 20, «lo que queda»)**: **H11** (FUTEX_WAKE
  despertaba después de soltar el cerrojo del cubo: uno al que ya había
  despertado su plazo podía volver, acabar y soltarse entre medias, y
  `despierta` tocaba un hilo suelto; ahora con el cerrojo tomado, como
  Sondeo64 y REQUEUE) y **H4** (el hilo que sale, si no es el último, deja el
  espacio del programa y lo suyo del proceso antes de salir de la lista y
  con el cerrojo; antes, entre medias, el último podía destruir el espacio
  que aún tenía en su CR3 y soltar el proceso). Con su prueba de carrera
  (MUNIX). Y **H13** (el hijo de un vfork usa el mutex de la memoria de su
  padre, cuyo espacio tiene prestado: los demás hilos del padre siguen, y
  un munmap suyo a la vez que el hijo leía o escribía podía dejarle un marco
  ya soltado; es lo de `posix_spawn`, que Ladybird hace con muchos hilos en
  marcha). Y **H12** en parte: el aviso de vaciar la TLB de un espacio
  solo espera a los procesadores a los que se ha mandado (antes, uno que
  ponía ese espacio después de mirarlos también se esperaba, sin aviso que
  contestar: 2 s y el sistema se paraba; ese ya ve al ponerlo que su TLB no
  está al día y la vacía). H3 ya lo arregló la 10 c (`toma_fd`).
- **`/tmp`, de escribir siempre** (lo pidió Carlos: `curl -o` en la «/» daba
  «Read-only file system»): un disco en memoria (Discos64, la clase
  `D_MEM`, «tmp»: 32 MB de sectores de 512) con su FAT16 hecha al arrancar
  (8.179 cúmulos de 4 KB, 512 entradas en la raíz), que el VFS monta en
  `/tmp` como cualquier volumen y por el que pasa la caché de bloques como
  por los demás. Sus páginas, solo las que se escriben (leer lo no escrito da
  ceros); lo guardado cuenta como suyo en las cuentas de la memoria de las
  pruebas. Se pierde al apagar. `sintmp` lo quita.
- **La plantilla de los registros de los programas** (los de x87, SSE y AVX
  al empezar) se hacía con xsave sobre un bloque del montón sin poner a
  cero: xsave no escribe los octetos 528 a 575 de la cabecera, y lo que
  traía el bloque pasaba a cada programa nuevo; su xrstor daba #GP y el
  núcleo se paraba en `pon_fpu` (con `sinpruebas` y xsave: KVM con -cpu
  host, y en VirtualBox también). Ahora, a cero antes (como `nuevo_fpu`
  desde la etapa 9).
- **El menú Inicio** del escritorio: «Consola (salir a las órdenes)» (lo
  que antes decía «Salir del escritorio»: deja el intérprete). Y `ayuda` de
  ORDENES dice dónde guardar (`/tmp`, o, para que quede, con «escritura en
  los discos», la partición de pruebas del disco, `/sata0p2` en VirtualBox).
- **prctl** (157, antes ENOSYS): PR_SET_NAME y PR_GET_NAME (el nombre de
  cada hilo: `pthread_setname_np` y `pthread_getname_np` de musl, que
  Ladybird usa para sus hilos), PR_SET_PDEATHSIG, PR_SET_DUMPABLE y
  PR_SET_NO_NEW_PRIVS (aceptados); MIPC lo mira.
- Hispa-64 **0.11.4** (uname: «etapa 10 d (AF_UNIX y memfd)»).

### Qué hace

| Archivo | Qué |
|---|---|
| `unix64.cas` | los sockets de Unix: socket, socketpair, bind, listen, connect, accept, send/recv y sus formas, SCM_RIGHTS y SCM_CREDENTIALS, las opciones, ioctl, poll |
| `sistema.cas` | el reparto por la clase (`es_unix`), memfd_create (319), F_ADD_SEALS y F_GET_SEALS, unlink y stat de la ruta de un socket, readv/writev de una vez |
| `procesos.cas` | `otro_fd_obj`; H4 en `sal_hilo`; H13 en `cierra_mem` y `abre_mem` |
| `disp64.cas` | `memfd_crea`, `sellos_shm`, los sellos en ftruncate y mmap |
| `futex64.cas` | H11 |
| `hilos64.cas`, `excep64.cas`, `porcpu64.cas` | el vigilante, despertar con límite |
| `smp64.cas` | H12: solo se espera a los avisados |
| `reloj64.cas` | el HPET de 32 bits; `hpet32` |
| `prsmp64.cas` | `prueba=vigilante` |
| `discos64.cas`, `prdisc64.cas` | el disco en memoria de `/tmp` (`crea_tmp`, `mem_es`) |
| `procesos.cas` (`prepara_procesos`) | la plantilla de los registros, a cero |
| `programas/musl/munix.c` | MUNIX: 77 pruebas (también en Linux: las mismas) |
| `programas/cxx/mipc.cpp` | MIPC (C++23): dos procesos como los de Ladybird |
| `programas/cxx/hispa64.cmake` | el archivo de «toolchain» de CMake para el compilador cruzado (para Ladybird y sus bibliotecas) |
| `programas/ventanas/ventanas.c`, `programas/ordenes.c` | la consola en el menú Inicio; dónde guardar en `ayuda` |

Lo que dicen (q35, 4 procesadores, con KVM):

```
MUNIX: los sockets de Unix (AF_UNIX) y memfd_create; estático
  socketpair de flujo, datagramas y SOCK_SEQPACKET: MSG_PEEK, MSG_TRUNC, FIONREAD, el final, EPIPE y SIGPIPE
  O_NONBLOCK: EAGAIN al leer y con la cola llena (240 KB); poll y epoll (EPOLLIN, EPOLLRDHUP, EPOLLHUP)
  bind a una ruta (stat: S_IFSOCK, EADDRINUSE, unlink), listen, connect, accept, SO_PEERCRED; abstracto y automático; sendto y recvfrom
  SCM_RIGHTS a otro proceso (una tubería, un eventfd y un memfd hechos después del fork), MSG_CTRUNC; SCM_CREDENTIALS; memfd compartido y sus sellos; 300 pasados
  dos hilos: 2.000 mensajes de ida y vuelta en 138 ms; 4 MB por un socket de flujo, la suma bien
  carreras: 40 rondas de futex con plazo contra FUTEX_WAKE y 30 procesos que acaban con sus hilos saliendo a la vez
  /tmp: 100 KB escritos, leídos y borrados
MUNIX: todo bien (77 pruebas)
MIPC: dos procesos que se hablan como los de Ladybird (C++23, 14.3.0)
  posix_spawn con el socket en el 3 y SOCKET_TAKEOVER; mensajes de LibIPC con SCM_RIGHTS, desde un hilo que manda y un bucle con poll
  dos mapas de 256 x 256 compartidos (memfd): 60 cuadros pintados por el otro proceso, la suma bien, en 36 ms
MIPC: todo bien (9 pruebas)
```

MIPC hace lo que hace Ladybird al arrancar WebContent: un socketpair de
flujo, `posix_spawn` del otro con su extremo en el descriptor 3
(`posix_spawn_file_actions_adddup2`) y `SOCKET_TAKEOVER=WebContent:3` en el
entorno (LibCore); los mensajes con la forma de LibIPC (el largo, el número
y lo suyo, con los descriptores por SCM_RIGHTS) mandados desde un hilo con su
cola, su mutex y su condición (IPC::TransportSocket), y leídos en un bucle
con poll del socket y de un eventfd (Core::EventLoop); dos mapas de bits de
256 x 256 hechos con memfd (Core::AnonymousBuffer), pasados una vez, en los
que el otro proceso pinta 60 cuadros por turno y dice su suma, que el
primero mira en su memoria (la misma).

### Cómo se ha probado

- MUNIX y MIPC, en Linux (las mismas 77 y 9) y en Hispa-64 en cada arranque
  con musl (`nucleo64/pruebas.sh`, etapa 7: por multiboot y por UEFI, con 1
  y 4 procesadores y -cpu max); después, ni un socket de Unix (`mal` si
  queda alguno), ni memoria compartida, ni memoria ni montón perdidos.
- `prueba=vigilante` con 4 procesadores: el NMI, «El vigilante: ...», en
  `PrSmp64.atascado` y quién la llamó; `hpet32` con 4 procesadores, el
  contador dando la vuelta a los 4 s: todo en orden y el vigilante, callado.
- El cuelgue de VirtualBox: 290 arranques sin él (arriba); las imágenes, por
  UEFI desde el .vdi y por la BIOS desde el CD, con 4 procesadores: todo en
  orden y el escritorio.
- **La batería** (`castel/nucleo64/pruebas.sh`): **136 pruebas** (eran
  134: `prueba=vigilante` y `hpet32`). La primera vuelta, 131 bien y 5 mal,
  con dos causas, las dos arregladas: **ensambla.py y NASM sacaban el núcleo
  distinto** (un `je` de pruebas5 a 127 octetos justos: NASM lo deja largo y
  ensambla.py, que en otra pasada lo vuelve a corto, corto; los dos núcleos
  valen, pero la prueba pide que sean iguales octeto a octeto: se ha probado
  a hacer ensambla.py más como NASM —que un salto largo no vuelva a corto, o
  que lo que aún no se sabe sea largo— y cada forma arregla uno y estropea
  otro, así que el bucle de pruebas5 va a su función, `añade_arg`; queda
  apuntado abajo), y **el título de Pluma** que dice VENTANAS al verla
  (puede ser ya «Documento1 - Pluma»: depende de quién llegue antes; las
  cuatro de la etapa 8 caían por eso). La segunda, 135 bien y 1 mal: la
  red por USB, con el CMOS a 2 s del reloj en vez de 1 como mucho (el
  servidor cargado; en la vuelta de antes, bien). Y dos vueltas más con
  cosas de las pruebas, no del núcleo: el CMOS a 2 s otra vez (de 20
  arranques de la red en cuatro vueltas, 3: se escribe redondeado y se lee
  truncando; ahora vale de -1 a 2) y el arranque entero con 8 procesadores
  y TCG, que con MUNIX llegaba al plazo de 150 s (sus 10.000 mensajes de ida
  y vuelta eran 19 s con TCG: ahora 2.000; y 240 s de plazo). **La última
  vuelta, entera: 136 bien y 0 mal** (75 minutos, de 02:57 a 04:12 del 27).
  MUNIX, 2.000 mensajes de ida y vuelta: con KVM, de 123 a 211 ms; con TCG,
  de 2,5 a 3,7 s.

### Lo que queda (y más adelante)

- **El navegador**: lo siguiente de la lista de la sección 20 (ya van
  `readlink /proc/self/exe`, `pthread_setname_np` y `sched_getaffinity`;
  el archivo de «toolchain» de CMake, `programas/cxx/hispa64.cmake`, ya
  está: probado compilando MIPC con CMake), las bibliotecas (Skia, libjpeg-turbo, libpng, libwebp,
  woff2, simdutf, fast_float, SQLite, libxml2) y Ladybird sin ventana.
- **Los sockets de Unix**: la ruta de bind en el disco de verdad (hoy, un
  nombre del núcleo); el recolector de ciclos (un socket que viaja en su
  propia cola no se suelta nunca: Linux tiene `unix_gc`); SO_PEERSEC y
  SCM_PIDFD (no los pide Ladybird); read y write de un memfd (solo mmap).
- **`/tmp`**: devolver las páginas de lo que se borra (hoy se quedan hasta
  apagar: FAT no dice qué cúmulos quedan libres al disco de abajo).
- **De la auditoría**: de H12, el resto (un hilo que migra a mitad de un
  aviso: con el orden de `activa_espacio` y tlb_gen no debería quedar nada
  viejo, pero falta la prueba de carrera que lo provoque); de H13, que el
  hijo de un vfork siga con su copia de las regiones (ya con el mutex del
  padre).
- **VirtualBox**: lo que diga el vigilante en el equipo de Carlos.
- **ensambla.py frente a NASM**: en los saltos al borde (127 octetos), NASM
  no siempre se queda con el más corto que vale; ensambla.py sí. Hacer que
  elija igual que NASM en todos los casos pide copiar su forma de pasar por
  el archivo (hoy, cuando salga, se mueve el código: `añade_arg`).

## 22. La etapa 10 e, hecha (27/11/2026): Skia, las bibliotecas de Ladybird y AK

### Las decisiones

- **Por qué la 10 e**: lo siguiente de la lista de la sección 21 («las
  bibliotecas y Ladybird sin ventana»). La lista de bibliotecas no es la de
  memoria: es la del `vcpkg.json` de Ladybird (el commit 830fbef6 del
  26/11/2026), con **sus mismas versiones** (los «overrides»), y mirando en
  su código para qué usa cada una.
- **Skia m148**, la que fija Ladybird (su overlay-port: el commit e7c90ecc
  de google/skia), con **su gn** (gn 2175, el de `bin/fetch-gn`) y el
  compilador cruzado, en el PC de Albinyana: dibujar con el procesador (sin
  GL ni Vulkan; con Ganesh sin motores, para que estén las funciones que
  llama Ladybird), FreeType, HarfBuzz e ICU nuestros, PNG, JPEG y WebP con
  nuestras bibliotecas (abajo), sin fontconfig (las letras, por su ruta),
  sin PDF, SVG, Skottie, XPS, skparagraph, wuffs, DNG ni piex. Con el parche
  de Ladybird `010-always-build-pathops.patch` (pathops dentro de libskia:
  Ladybird lo usa; sin él, `Op` no estaba). Opciones en
  `terceros/skia/args.gn`.
- **Skia sin gn en las pruebas**: como con curl y FreeType, «un archivo cada
  vez». `skia-lista.py` saca de ninja (`-t commands` y `-t deps`) la lista
  de lo que se compila y con qué opciones (`terceros/skia/compila.txt`: 22
  grupos, 804 archivos) y las cabeceras que de verdad se usan (1.830): en
  `terceros/skia` van solo esos archivos (22 MB de 74). `hazskia.sh` la
  sigue (sin `-I/usr/include/freetype2` ni `harfbuzz`, que gn pone del
  anfitrión); con 10 hilos en el PC, 3 min 20 s; con uno en el servidor,
  más de una hora (los objetos se pueden copiar del PC: `build/skia-obj`).
  El libskia.a de hazskia.sh y el de gn dan el mismo dibujo, octeto a octeto.
- **El camino de Skia**: Skia elige al arrancar, según el procesador, SSE2,
  «ML3» (AVX2, BMI1, BMI2, F16C y FMA) o «ML4» (AVX-512). En las pruebas de
  QEMU sin KVM (el `qemu64`) va por SSE2; el servidor y el PC, por ML3. Los
  píxeles no son los mismos (el FMA), así que MSKIA dice su camino y el crc32
  de lo dibujado y del PNG (iguales a los de Linux si el camino es el mismo)
  y una **huella**: la media de cada cuadro de 16 x 16 en RGB (375 cuadros),
  que debe quedar a 2 como mucho de la de Linux con cualquier camino (con SSE2
  frente a ML3 sale igual: 0 de diferencia).
- **Las bibliotecas de las imágenes**, las que pide Skia (y Ladybird):
  zlib 1.4, libpng 1.6.59, libjpeg-turbo 3.2.1 (sin su SIMD de NASM, por
  ahora) y libwebp 1.6.0 (con demux y mux, lo de «anim» y «libwebpmux»; SSE2,
  y SSE4.1 y AVX2 si los hay). Lo que en ellas hace configure o CMake (las
  cabeceras de configuración), sacado una vez con `hispa64.cmake` y guardado;
  luego, `libs/hazimg.sh`, un archivo cada vez.
- **Las demás** (`libs/hazlibs.sh`): simdutf 9.5.0, fast_float 8.3.3, zmij
  1.2 (con el parche de Ladybird), mimalloc 2.2.7 (MI_SECURE=4, como el de
  Ladybird), sqlite 3.54.1 (FTS5 y las matemáticas), woff2 1.0.2 (con
  nuestro brotli), dav1d 1.5.4 (en C, sin ensamblador) y libavif 1.4.2,
  libpsl 0.23.3 (con la lista de Ladybird), simdjson 5.1.1, zstd 1.5.7 y
  libtiff 4.7.2. **wuffs, la 0.4 y no la 0.3**: `wuffs-v0.3.c` dice solo
  Apache-2.0 (lo mismo que OpenSSL: sin decidir); la 0.4 ya es «Apache-2.0 OR
  MIT», con las mismas funciones del GIF (en Ladybird habrá que cambiar el
  `#include` de su GIFLoader, en la capa `Platform/Hispa64`).
- **Las licencias** (todas compatibles con la GPL-2.0 o posterior): Skia,
  libwebp, libjpeg-turbo (también IJG y zlib), libtiff y zstd (BSD o GPL-2.0),
  BSD; dav1d y libavif, BSD-2 (con su trozo de libyuv, BSD-3); zlib, la de
  zlib; libpng, la suya (PNG v2); woff2, mimalloc, zmij y libpsl, MIT (la
  lista de libpsl, MPL-2.0, compatible por su 3.3); simdutf, simdjson y
  wuffs 0.4, MIT o Apache-2.0 (se elige la MIT); fast_float, MIT, Apache o
  BSL; sqlite, dominio público; Ladybird, BSD-2; llvm-libc, Apache-2.0 con
  la excepción de LLVM (hecha para casar con la GPL-2.0).
- **Lo de Ladybird mismo** (punto 3): AK, LibCore, LibFileSystem,
  LibThreading y LibTest (y la cabecera de LibMain), del mismo commit, en
  `terceros/ladybird` sin cambiar nada, con **sus opciones de GCC**
  (`Meta/CMake/compile_options.cmake`: C++23, `-fno-exceptions`,
  `-ffp-contract=off`, `-ftrivial-auto-var-init=zero`...; sin `-Werror`) y lo
  que hace su CMake hecho por `ladybird/hazak.sh` (Debug.h, Backtrace.h,
  BrowserVersion.h y los Export.h, en `build/ladybird-obj/gen`). Compila
  todo con GCC 14.3 y musl. Las cabeceras de Linux que el cruzado no trae
  (`<linux/fs.h>`: RENAME_NOREPLACE), en `ladybird/compat`. Las matemáticas
  de AK son las de llvm-libc (solo cabeceras: las 1.238 que incluye, en
  `terceros/llvm-libc`). Sus pruebas de AK, **TestAK** (un solo programa,
  como el `ladybird_test_suite` de Ladybird), y **MAK**, que lo corre con lo
  que dice a `/tmp` y da el resumen.
- **Sin LibUnicode, LibIPC ni LibGfx** (aún): LibUnicode pide ICU 78.3 (así,
  EXACT, en su `find_package`; tenemos la 77.1) y un «crate» de Rust (IDNA);
  **LibIPC** tiene su transporte en Rust (`libipc_rust`, salvo en Windows) y
  **LibGfx** su `libgfx_rust` y LibCrypto (OpenSSL). Ladybird ya no es solo
  C++: hace falta **Rust para x86_64-unknown-linux-musl** con nuestro
  enlazador (el cruzado) en el PC. Sin LibUnicode, fuera LibCore/TimeZone.cpp
  y las pruebas TestString y TestUtf16String (además, una llama a un
  constructor `consteval` de Utf16View por `construct_at` en tiempo de
  ejecución: clang lo deja pasar, GCC no lo emite).
- **TLS, sin OpenSSL** (Carlos aún no ha decidido): lo que la pide en Ladybird
  es poco. **LibCrypto** son 399 líneas (OpenSSL.cpp, HMAC, Hash, EC, RSA,
  EdwardsCurve: lo que usa LibWeb, sobre todo SHA para SRI y WebCrypto) y la
  enlazan LibGfx (sin llamarla) y LibWeb; **RequestServer** baja todo con
  curl y ya mira si curl usa la misma OpenSSL (`curl_uses_openssl()`): si
  no, **deja el TLS a curl** (el nuestro, con BearSSL); aparte usa OpenSSL
  para las cadenas de AIA (`AIA.cpp`: X509, PKCS7, PEM), las excepciones de
  certificados (`CertificateExceptions.cpp`) y `SSL_CTX` en `CURL.cpp`; y
  **WebContent** solo llama a `OSSL_set_max_threads`. El punto de enganche:
  una LibCrypto de `Platform/Hispa64` sobre BearSSL (SHA-1/2, HMAC, RSA,
  ECDSA P-256/384/521) y monocypher (Ed25519, X25519), con la misma
  interfaz; en RequestServer, `curl_uses_openssl()` falso (curl con BearSSL),
  AIA y las excepciones con el decodificador de X.509 de BearSSL; y en
  WebContent, sin `OSSL_set_max_threads`. Con OpenSSL (GPL-3 para el
  conjunto), nada de eso.
- **`readlink("/proc/self/exe")`** (y `/proc/PID/exe` con el suyo), de
  verdad: la sección 21 lo daba por hecho, pero solo estaba
  `/etc/localtime` (daba ENOENT; MSKIA y MICU se arreglaban con la carpeta
  actual). TestAK lo pide para encontrarse (LibTest) y, sin él, no corría
  ninguna prueba. Cada proceso guarda la ruta absoluta de su programa
  (`exe`: la de execve, normalizada, o «/» y su nombre si es de la unidad).
- **close_range** (436): Ladybird (Core::Process::spawn, en Linux con
  `clone(CLONE_VM | CLONE_VFORK)`) cierra en el hijo, antes de execve, los
  descriptores que no ha pedido; sin close_range lo hace leyendo
  `/proc/self/fd`, que no hay: TestAK no podía lanzar sus grupos
  (`Cannot start the suite`). Con CLOSE_RANGE_CLOEXEC, solo los marca.
- **El registro del arranque, ARRANQUE.TXT** (`registro64.cas`, lo pidió
  Carlos para el primer arranque en un equipo de verdad: sin puerto serie,
  lo que dice el núcleo solo se veía en fotos): todo lo que se escribe
  (también lo de los programas) se apunta además en memoria (32 KB hasta el
  montón; luego 1 MB, reservado después de su prueba) por la misma puerta
  que la consola (`C_consola`: `apunta_letra`, que lo pasa a la pantalla si
  la hay), y se guarda en la memoria USB (o el disco) de la que ha arrancado:
  en su partición de pruebas (la de HISPA64.PRB, la que Windows enseña con
  letra) o, si no, en la EFI (la de `/boot/HISPA64.BIN`), en la raíz,
  **en UTF-8 y con CRLF** (de la 437 de casa a Unicode, con su BOM). Solo
  esa partición se deja escribir, el rato de guardarlo (el disco y el
  montaje vuelven a como estaban; con fsync). Dos veces: con los discos ya
  vistos (si se queda después, ya hay algo) y al acabar las pruebas (con la
  última línea «(el arranque, entero)»). Con puerto serie (QEMU, VirtualBox
  con él puesto) no se guarda, salvo con `registro`; con `sinregistro`,
  nunca. Su prueba: por UEFI desde la imagen en SATA con `registro`: el
  archivo en /sata0p2, las mismas líneas que el puerto serie, el FAT bien
  (fsck.fat) y, en la imagen de la etapa 5 (sin `registro`), ningún archivo.
- **TestAK es lento en Hispa-64** (en Linux, 1,7 s; con KVM, 23 s; con TCG
  y 4 procesadores, 211 s): lanza un proceso de 5 MB por grupo (85), y cada
  arranque de un programa grande cuesta (con TCG, de 0,1 a 2 s; muy
  variable: los avisos entre procesadores al soltar y volver a pedir sus
  marcos). Lo hecho: **execve de un programa de la unidad ya no lo copia**
  al montón (`vfs_entero_o_unidad`: lo lee de donde lo dejó el cargador,
  como hace `lanza`). Y en las pruebas, **MAK corre 12 grupos** (334 casos)
  en cada arranque y **«MAK todas»** (los 85, 970 casos) en el de KVM, con
  `ak=todas` en la línea del núcleo. Medido de paso (con KVM anidado, el del
  servidor): una falta de página cuesta 3 µs, pero 70 µs en la memoria que
  el anfitrión aún no ha tocado (es el KVM anidado, no Hispa-64); y
  **`clock_gettime` cuesta de 50 a 90 µs** (es una llamada al sistema: no
  hay vDSO), lo que Ladybird hace a cada paso: queda apuntado abajo.
- **preadv, pwritev, preadv2 y pwritev2** (295, 296, 327 y 328: sqlite los
  pide) y **fchown** (93: los discos de Hispa-64 no guardan dueños; vale sin
  cambiar nada, como en un FAT de Linux), con su prueba en MUNIX (85 pruebas, con las de `/proc/self/exe` y close_range: eran 77).
- **ECO servidor** ya no se cae si un cliente se va sin leer lo suyo (SIGPIPE,
  ignorada; esa conexión no cuenta y se espera otra): en la batería, con la
  Realtek y 8 procesadores, uno de los intentos del cliente de prueba de antes
  de escuchar le llegaba ya cerrado (código 141).
- Hispa-64 **0.11.5** (uname: «etapa 10 e (Skia y las imágenes)»).

### Qué hace

| Archivo | Qué |
|---|---|
| `programas/libs/hazimg.sh`, `mimg.c` | zlib, libpng, libjpeg-turbo y libwebp; MIMG (16 pruebas) y PNGTEST.PNG |
| `programas/libs/hazlibs.sh`, `mlibs.cpp` | las otras 13; MLIBS (28 pruebas), letra.woff2 y colores.avif |
| `programas/cxx/hazskia.sh`, `mskia.cpp`, `skia-lista.py` | Skia (libskia.a con skshaper, skunicode y skcms); MSKIA (20 pruebas) |
| `programas/ladybird/hazak.sh`, `mak.c`, `compat/` | AK, LibCore, LibFileSystem, LibThreading y LibTest; TestAK y MAK (12 grupos; «MAK todas», los 85) |
| `programas/cxx/hazcxx.sh` | los llama, después de ICU |
| `prmusl64.cas`, `hispa64.cas` | MIMG, MLIBS, MSKIA y MAK en cada arranque con musl («MAK todas» con `ak=todas`) |
| `vfs64.cas`, `procesos.cas` | `vfs_entero_o_unidad`: execve de la unidad sin copiar |
| `registro64.cas`, `hispa64.cas` | el registro del arranque, ARRANQUE.TXT |
| `sistema.cas`, `procesos.cas` | preadv, pwritev, preadv2, pwritev2, fchown y close_range; `/proc/self/exe` (`exe` en Proceso) |
| `terceros/` | skia, zlib, libpng, libjpeg-turbo, libwebp, simdutf, fast_float, zmij, mimalloc, sqlite, woff2, wuffs, dav1d, libavif, libpsl, simdjson, zstd, tiff, ladybird y llvm-libc, cada una con su LEEME.txt (versión, de dónde, SHA-256, licencia, qué se ha quitado) |

Lo que dicen (q35, 4 procesadores, sin KVM):

```
MSKIA: Skia m148 (la de Ladybird) con el procesador, sin GPU; el camino: SSE2
  HarfBuzz (SkShaper) con DejaVu Sans: 52 glifos, 382 de ancho
  JPEG (calidad 90) y WebP sin pérdidas, de ida y vuelta
  PNGTEST.PNG de 91 x 69 (SkPngDecoder), a 1,5 veces con filtro lineal; un degradado, formas, una sombra, SkPathOps y SkSL
  dibujado (SSE2): 400 x 240, los píxeles con crc32 ea6f60f5; a PNG en 37727 octetos (crc32 8c0e4794), en /tmp/mskia.png
MSKIA: todo bien (20 pruebas)
MAK: las pruebas de AK de Ladybird (TestAK: C++23 con GCC 14.3 y musl), 12 grupos
  12 grupos, 334 casos: todos bien
MAK: todo bien (334 pruebas)
```

(Con ML3, en Linux y con KVM: los píxeles, crc32 45c3513c; el PNG, 37.728
octetos, crc32 d5e5283c. «MAK todas», con KVM: «85 grupos, 970 casos: todos
bien», en 23 s.) MIMG y MLIBS dicen cifras exactas de cada
biblioteca (tamaños, crc32 o FNV de lo que sale), las mismas en Linux y en
Hispa-64; MSKIA dibuja en 400 x 240 un degradado, un rectángulo redondeado
con sombra difuminada, un círculo con borde, la unión (SkPathOps) de una
estrella y una curva, una línea de rayas, un sombreador de SkSL (que Skia
compila en marcha), PNGTEST.PNG a 1,5 veces y «¡Señor Muñoz, qué pingüino
tan añejo! Ñandú y árbol.» colocado con HarfBuzz (SkShaper y SkUnicode
sobre ICU), y lo guarda en `/tmp/mskia.png`, que lee otra vez.

### Cómo se ha probado

- MIMG, MLIBS, MSKIA y MAK, los mismos programas (estáticos) en Linux (el
  servidor y el PC: lo mismo) y en Hispa-64 en cada arranque con musl
  (`pruebas.sh`, etapa 7: las líneas de Linux, tal cual; lo de MSKIA, con
  `skia_bien`), también con 1 procesador y 128 MB («pc»).
- **ARRANQUE.TXT** sin puerto serie, arrancando de una memoria USB (xHCI,
  usb-storage) por UEFI con KVM: en /usb0p2, el arranque entero, fsck.fat
  bien. Las imágenes, por UEFI desde el .vdi y por la BIOS desde el CD, con 4
  procesadores (KVM): todo en orden y el escritorio.
- **La batería** (`castel/nucleo64/pruebas.sh`): **137 pruebas** (eran 136:
  la del registro del arranque). Cinco vueltas: la primera y la segunda
  dijeron lo que había que ajustar en las pruebas (la unidad, de 52 a 60
  archivos; con 128 MB, menos memoria libre y MLIBS sin memoria en la de
  mimalloc; el pingüino de simdjson en la consola de la página 437; por UEFI,
  GRUB sin sitio para los 45 MB de la unidad con 128 MB; plazos más largos; y
  «MAK todas» en la de KVM); la tercera se paró por cambiar pruebas.sh
  mientras corría; la cuarta, 136 bien y 1 mal (ECO servidor, SIGPIPE: arriba).
  **La quinta, entera: 137 bien y 0 mal** (95 minutos, de 09:46 a 11:21 del 27).

### Lo que queda (y más adelante)

- **Rust** para `x86_64-unknown-linux-musl` con el cruzado de enlazador (en
  el PC; no en el servidor): lo piden LibIPC, LibGfx, LibUnicode, LibURL y
  LibJS de Ladybird.
- **ICU 78.3** (Ladybird la pide exacta) y HarfBuzz 10.2.0 y brotli 1.2.1
  (las suyas; tenemos la 10.1.0 y la 1.1.0).
- **LibUnicode, LibIPC, LibGfx** (con LibCrypto sobre BearSSL, arriba),
  luego LibJS, LibWeb, RequestServer, WebContent y `headless-browser`.
- **ANGLE**: el Compositor de Ladybird (el único proceso con Skia) pide
  `angle` (`pkg_check_modules(angle REQUIRED)`): hay que ver si va con
  SwiftShader o con el dibujo de Skia por el procesador.
- **fontconfig** (Ladybird lo pide en Linux para buscar las letras) o su
  `Platform/Hispa64` con las letras por su ruta.
- **Las cabeceras de Linux** («UAPI», `make headers_install`) en el cruzado
  (hazgcc.sh), en vez de `ladybird/compat`.
- **-march=x86-64-v2**: Ladybird se compila así en x86-64 (SSE4.2, POPCNT):
  no correría en el `qemu64` de QEMU sin KVM (sí en VirtualBox y en los
  equipos de verdad de 2009 en adelante). Para las pruebas, sin él.
- El SIMD de libjpeg-turbo (NASM) y el ensamblador de dav1d.
- **ARRANQUE.TXT cuando el sistema se para** (una excepción, el vigilante):
  hoy se guarda con los discos vistos y al acabar; guardarlo también al
  pararse (con cuidado: el disco, desde la parada).
- **La memoria mínima por UEFI**: con los 45 MB de la unidad (eran 23),
  GRUB ya no carga todos los módulos con 128 MB (los dos últimos se quedaban
  fuera): la prueba, con 192 MB (por multiboot, 128 siguen valiendo). Cargar
  los programas grandes desde el disco en vez de como módulos de GRUB.
- **La hora sin llamar al sistema** (un vDSO, o una página de solo leer con
  el TSC y su escala): `clock_gettime` cuesta hoy de 50 a 90 µs con KVM.
- **Arrancar programas grandes**: execve copia los segmentos página a página
  y, al acabar, sus marcos vuelven con aviso a los demás procesadores; con
  TCG, de 0,1 a 2 s por un programa de 5 MB (Ladybird lanza varios
  procesos de decenas de MB): mapear el archivo y compartir sus páginas.
- **Los cerrojos de fcntl** (F_SETLK, F_GETLK, F_OFD_*): hoy EINVAL; sqlite
  con su VFS de Unix los usa (MLIBS va con «unix-none»; LibDatabase de
  Ladybird los pedirá).
- Lo de antes (sección 21): los sockets de Unix en el disco, el recolector
  de ciclos, H12 y H13, VirtualBox, ensambla.py frente a NASM.

## 23. La etapa 10 f, hecha (27/11/2026): Rust, ICU 78.3, las bibliotecas de Ladybird, el reloj y el vDSO, los cerrojos de fcntl

### Las decisiones

- **Por qué la 10 f**: lo siguiente de la lista de la sección 22 hacia
  Ladybird sin ventana: Rust (Ladybird ya no es solo C++), ICU 78.3 (la pide
  exacta), LibUnicode, LibURL, LibIPC y LibGfx; y lo que la 10 e dejó medido
  en el núcleo (TestAK, 23 s con KVM frente a 1,7 s en Linux; `clock_gettime`,
  de 50 a 90 µs), los cerrojos de fcntl (sqlite) y ARRANQUE.TXT al pararse.

### Lo de los programas (Rust, ICU, Ladybird)

- **Rust 1.98.0** (la de `rust-toolchain.toml` de Ladybird), con rustup en el
  PC de Albinyana (en el servidor no se instala nada), para
  `x86_64-unknown-linux-musl` con **nuestro cruzado de enlazador y nuestra
  musl** (`-C link-self-contained=no`, estático; el desenrollador, el
  `libgcc_eh` de GCC: uno solo para C++ y Rust). `programas/rust/hazrust.sh`:
  con cargo, lo compila; sin él (el servidor), usa `build/rust-obj/MRUST`,
  copiado del PC (como los objetos de Skia). **MRUST** (26 pruebas: hilos,
  Mutex, RwLock, canales, `scope`, archivos, TCP y UDP, el tiempo, el
  entorno, un pánico recogido, un hijo con `Command`), igual en Linux y en
  Hispa-64, en cada arranque con musl. Le hizo falta al núcleo el ioctl
  FIONBIO de cualquier descriptor (Rust lo usa con las tuberías) y
  FIOCLEX/FIONCLEX.
- **ICU 78.3** en vez de la 77.1 (`terceros/icu`, el MD5 comprobado con el
  oficial), con los datos de siempre (`icudt78l.dat`: es, ca, gl, eu, en; 4,1
  MB); MICU, 28 de 28, igual que en Linux. Ladybird pide todos los idiomas y
  la transliteración: 27,5 MB (`terceros/icu/filtro-ladybird.json`; van dentro
  de TestLB). `hazcxx.sh` y `hazskia.sh` recompilan si cambia la versión (las
  funciones de ICU la llevan en el nombre).
- **Las cabeceras de Linux** 6.18.65 (UAPI, `make headers_install`) en el
  cruzado: un paso más de `hazgcc.sh` (y `hazgcc.sh --cabeceras` en uno ya
  hecho, sin recompilar GCC); fuera `ladybird/compat`.
- **Las bibliotecas de Ladybird** (830fbef6): LibUnicode, LibRegex, LibURL,
  LibTextCodec, LibCompress, LibIPC, LibGfx y LibImageDecoders, con sus crates
  de Rust (`programas/ladybird/hazlb.sh` hace a mano lo que hace su CMake: un
  workspace recortado, cada crate con `cargo rustc --lib`, su `RustFFI.h`, los
  `.ipc` con su generador). Las de crates.io, los 133 `.crate` tal cual en
  `terceros/rust-crates`, comprobados con el SHA-256 del `Cargo.lock`
  (`crates.py`). La capa propia, `programas/ladybird/hispa64/`: wuffs 0.4 (MIT)
  para el GIF en vez de la 0.3; lo del `consteval` de Utf16View que GCC no
  emite; y **LibCrypto propia** con la interfaz de Ladybird sobre BearSSL
  (SHA-1/2, RSA PKCS#1, ECDSA P-256/384/521) y monocypher (Ed25519), con SHA-3 y
  HMAC nuestros: **nada de OpenSSL**.
- **TestLB y MLB**: las pruebas de esas bibliotecas en un programa (46,5 MB,
  con los datos de ICU dentro; 35 grupos, 431 casos, con TimeZone de LibCore y
  TestString/TestUtf16String de AK) y MLB, que lo corre grupo a grupo con
  plazo (con los `test-inputs`, 8,5 MB, en `/tmp/lb`). En Linux, 430 bien y 1
  «conocido» (un píxel de una AVIF de 10 bits, con 2 de diferencia: Ladybird
  lo espera de la libyuv entera, aquí va el trozo de libavif). En Hispa-64 (KVM,
  4 procesadores, 512 MB): **31 grupos, 387 bien y 1 conocido**, y 4
  **pendientes** (se corren y se dicen, no cuentan): symlink (88), más
  descriptores (EMFILE con 256), el par cerrado de LibIPC
  (`sync_wait_on_a_closed_peer...`) y TestURLPattern, que se cuelga (LibRegex
  en Rust). TestLB y MLB van en la unidad solo en el arranque de KVM.

### Lo del núcleo

- **El reloj del núcleo, con el TSC** (`reloj64.cas`, `smp64.cas`): era la
  causa de fondo de lo lento con KVM (y también con TCG). `ahora_ns()` leía el
  HPET, un registro de un dispositivo: en una máquina virtual, cada lectura sale
  al anfitrión (con KVM anidado, el del servidor, de 50 a 90 µs; con TCG, el
  registro se lee con el cerrojo grande de QEMU, el de todos sus procesadores).
  Y `ahora_ns()` se llama en 206 sitios: el planificador, los plazos, `poll`,
  los futex, `clock_gettime`... Ahora, como Linux, el reloj del núcleo es el TSC
  (`rdtsc`, sin salir) si vale: **invariante** (los equipos de 2008 en adelante:
  los del taller), el de **KVM con su reloj estable** (pvclock con
  `PVCLOCK_TSC_STABLE_BIT`) o el de **QEMU sin KVM** (TCG: lo saca del reloj del
  anfitrión, el mismo para todos; CPUID 0x40000000, «TCGTCGTCGTCG»), y si **no
  va hacia atrás de un procesador a otro**: al encender cada uno, los dos (el
  que enciende y el encendido) leen 4.000 veces el TSC con un cerrojo y lo
  comparan con lo último que ha leído cualquiera (el «tsc warp test» de Linux);
  si alguno va hacia atrás, el de siempre. La cuenta: `ns0 + ((tsc - tsc0) ·
  mult) >> 32`, con el producto de 128 bits (la misma que hace el vDSO). Con
  **KVM sin el TSC estable** (KVM dentro de otra máquina virtual: el servidor de
  las pruebas va con kvm-clock, y la prueba ve el TSC ir hacia atrás 56 veces),
  el reloj de KVM: el pvclock de cada procesador (lo escribe el anfitrión en la
  memoria; se lee con el TSC, sin salir), con un `cmpxchg` que no deja dar
  nunca menos que lo último dado (como `pvclock_clocksource_read` de Linux).
  El HPET (o el de ACPI) sigue para medir y para el tic. Con `reloj=hpet`, el
  de antes; con `reloj=tsc`, el TSC aunque no se sepa si vale (las pruebas).
  Lo dice al arrancar: «el reloj del núcleo: el TSC (invariante, sin ir hacia
  atrás de un procesador a otro: 3 pruebas de 4000 vueltas por cada uno)».
- **El vDSO** (`vdso64.asm`, `vdso64.cas`): la página de código que cada
  programa tiene (AT_SYSINFO_EHDR), con `__vdso_clock_gettime`,
  `__vdso_gettimeofday` y `__vdso_time`: musl la busca y, si está,
  `clock_gettime` va por ella sin llamar al sistema. Es un ELF de posición
  libre de una página, hecho a mano en NASM (la cabecera, PT_LOAD y
  PT_DYNAMIC, DT_HASH, DT_SYMTAB, DT_STRTAB: lo que miran `__vdsosym` de musl y
  su cargador dinámico, que la toma como una biblioteca más); sus 708 octetos
  van en `vdso64.cas` y la batería mira que sean los de NASM. La página de
  después, de solo leer, con los datos (tsc0, ns0, mult y el desfase de
  REALTIME, con un número de secuencia); con un reloj que no es el TSC (el
  HPET, el de KVM), el vDSO llama al sistema. Los dos marcos son de todos: con
  la marca DISPOSITIVO (no se sueltan, al bifurcar se comparten) y
  `mprotect` no los deja escribir (EACCES).
- **`clock_gettime`**: con KVM anidado, de 50-90 µs a **0,5 µs** por la
  llamada al sistema (el reloj de KVM); con TCG y el vDSO, de unos 90 µs a
  **0,2-0,4 µs** (por la llamada, 9-15 µs: lo que cuesta entrar en el núcleo
  con TCG).
- **getrandom**: TestAK lo llama 332.000 veces (10 µs cada una: 3,6 s). El
  bloque de ChaCha20, en ensamblador (con el de Castel, unos 20.000 ciclos por
  pedido), y lo del procesador (RDSEED y RDRAND, que en una máquina virtual o
  con muchos a la vez cuesta miles de ciclos) se mezcla en la clave cada 50 ms
  o cada 4.096 pedidos, no en cada uno (Linux lo hace cada minuto): cada pedido
  sigue con su clave nueva («fast key erasure») y el TSC. Ahora, de 2 a 3 µs
  con KVM. Al arrancar, el bloque se compara con el vector del RFC 8439 (2.3.2).
- **Arrancar programas grandes** (`procesos.cas`, `espacios.cas`): execve
  copiaba el programa entero a la memoria del proceso, página a página, y antes
  ponía cada una a cero; con TCG, `rep movsb` y `rep stosb` van octeto a octeto:
  casi 1 s por programa de 5 MB. Ahora las páginas de los segmentos que no se
  escriben (el código, lo de solo leer) de un programa de la unidad en memoria
  **no se copian: se prestan** (la marca PRESTADA, el bit 52 de la entrada, con
  COPIAR: el marco es el de la unidad, de solo leer; si alguien lo escribe
  —`mprotect`, el núcleo—, `rompe_copia` le da una copia suya, siempre; al
  quitarlas no se suelta el marco, y al bifurcar no se cuenta), salvo la que
  tenga que acabar en ceros o se salga del archivo; también el cargador
  dinámico (ld-musl). Y copiar y poner a cero, de 8 en 8 octetos. Con KVM, de
  1,7 ms a 0,23 ms por execve; con TCG, de 921 ms a 1,5 ms.
- **Las medidas** (`medidas` en la línea del núcleo): lo que llevan execve,
  los fallos de página, deshacer los espacios y las 12 llamadas al sistema que
  más tiempo llevan (cuántas y cuánto, con lo que esperan). Así se ha visto lo
  de arriba.
- **Las cifras de TestAK entero** (`MAK todas`, 85 grupos y 970 casos): con
  KVM (anidado, 4 procesadores), de **25 s a 2,3-3,8 s** (en Linux, en el
  servidor sin anidar: 1,7 s); con TCG y 4 procesadores, de más de 20 minutos
  (no acababa en el plazo de la prueba) a 30 s. El arranque entero de las
  pruebas por multiboot con TCG (q35, 4 procesadores, sin «ak=todas»), de 4 min
  8 s a 57 s; MAK (12 grupos), de 49 s a 6 s.
- **Los cerrojos de fcntl** (`candados64.cas`): F_GETLK, F_SETLK y F_SETLKW
  (los de POSIX, del proceso) y F_OFD_GETLK, F_OFD_SETLK y F_OFD_SETLKW (los de
  lo abierto), los que usan sqlite con su VFS de Unix y la LibDatabase de
  Ladybird. Trozos de leer (compartidos) y de escribir; el mismo dueño cambia
  el tipo de un trozo (se parte) y se junta con los suyos de al lado; SEEK_SET,
  SEEK_CUR, SEEK_END, largo 0 y negativo; F_SETLKW espera (una señal la corta:
  EINTR, o se repite con SA_RESTART); los de POSIX se sueltan al cerrar
  cualquier descriptor del archivo (y al acabar); los OFD, con el último
  descriptor de lo abierto. Sin buscar abrazos mortales (EDEADLK): sqlite no
  espera nunca. Con su prueba, **MCANDADOS** (44, igual que en Linux, con
  sqlite de dos procesos: SQLITE_BUSY mientras el otro está en BEGIN
  EXCLUSIVE).
- **ARRANQUE.TXT también al pararse** (`registro64.cas`, `excep64.cas`): una
  excepción del núcleo, una parada (`detén_ini`), el vigilante. Antes de su
  última línea, con los demás procesadores ya parados, se guarda otra vez,
  **si es seguro escribir**: si ya se guardó en ese arranque (se sabe dónde,
  sin buscarlo), si no se estaba guardando ya, si la parada no es del montón
  (estropeado: lo que se escribiera podría estarlo) y si **nadie tiene tomado
  nada de lo que hace falta para escribir** (el montón, los marcos, el VFS, la
  caché de los discos, los mutex de AHCI y NVMe, los de xHCI, los de los
  aparatos USB y sus memorias: cada módulo dice si lo suyo está libre); como
  los demás procesadores ya no corren, nadie más lo puede tomar. Entonces, sin
  cambiar de hilo (`Hilos64.en_parada`) y sin interrupciones: los
  controladores miran sus anillos y sus registros dando vueltas (lo hacían ya
  antes de que hubiera planificador). La última línea dice por qué se paró
  («(parado: un hilo abre un mutex que no ha cerrado él)»). Su prueba: un disco
  de pruebas con `/boot/HISPA64.BIN` y la marca, `prueba=parada` (una parada
  en otro procesador) y `prueba=paradafallo` (un fallo de página del núcleo),
  con 4 procesadores: lo mismo que el puerto serie hasta «Guardando el
  registro...», el motivo al final y fsck.fat bien.
- Hispa-64 **0.11.6** (uname: «etapa 10 f (Rust, el vDSO y los cerrojos)»).


### Qué hace

| Archivo | Qué |
|---|---|
| `reloj64.cas`, `smp64.cas` | el reloj del núcleo con el TSC (y el de KVM, pvclock); la prueba del TSC entre procesadores |
| `vdso64.asm`, `vdso64.cas`, `hora64.cas`, `procesos.cas` | el vDSO: el ELF, sus datos y ponerlo en cada programa (AT_SYSINFO_EHDR) |
| `chacha64.cas` | ChaCha20 en ensamblador, la mezcla cada 50 ms; el vector del RFC 8439 |
| `procesos.cas`, `espacios.cas`, `sistema.cas`, `vfs64.cas` | las páginas prestadas de la unidad (execve y mmap), copiar y poner a cero de 8 en 8; las medidas |
| `candados64.cas`, `sistema.cas`, `procesos.cas` | los cerrojos de fcntl |
| `registro64.cas`, `excep64.cas`, `hilos64.cas` y los controladores | ARRANQUE.TXT al pararse |
| `unidad64.cas`, `hispa64.cas`, `fisica64.cas` | hasta 128 archivos en la unidad (eran 64: con los de la 10 f, el último se perdía) |
| `programas/musl/mreloj.c`, `mcandados.c` | MRELOJ y MRELOJD (20 pruebas), MCANDADOS (44) |
| `programas/rust/` | Rust, MRUST |
| `programas/ladybird/hazlb.sh`, `crates.py`, `mlb.c`, `hispa64/` | las bibliotecas de Ladybird, TestLB y MLB |
| `terceros/icu`, `terceros/rust-crates`, `terceros/ladybird` | ICU 78.3, las crates, lo nuevo de Ladybird |

### Las licencias nuevas

Todas compatibles con la GPL-2.0 o posterior. **Solo Apache-2.0:
calendrical_calculations 0.2.4** (el calendario de LibUnicode, dentro de
TestLB): compatible con la GPL-3, no con la 2; el conjunto queda en «GPL-2.0
o posterior» por la vía de la GPLv3. cbindgen (MPL-2.0) solo sirve para
compilar. Las crates que dan a elegir con Apache-2.0 se toman por MIT, BSD,
Zlib o Unicode-3.0. jxl, BSD-3; ICU4X e ICU 78.3, Unicode-3.0; las cabeceras de
Linux, GPL-2.0 con la Linux-syscall-note; la biblioteca de Rust, MIT o
Apache-2.0 (se elige la MIT).

### Cómo se ha probado

- MRELOJ, MRELOJD, MCANDADOS y MRUST, los mismos programas en Linux y en
  Hispa-64 (las líneas de Linux, tal cual, en `pruebas.sh`); MLB, en el
  arranque de KVM (con TestLB en la unidad), frente a lo que dice en Linux.
- El reloj: con TCG (q35, 4 procesadores) «el TSC (de QEMU sin KVM...)» y el
  vDSO sin llamar al sistema (unos 180 ns por lectura frente a 11 µs por la
  llamada); con KVM anidado (el servidor), el de KVM (pvclock: 0,5-0,6 µs por
  la llamada); con `reloj=hpet`, el de antes (la vuelta de KVM con «pc»). Con
  `reloj=tsc` y KVM anidado, la prueba entre procesadores ve el TSC ir hacia
  atrás (56 veces, hasta 41 cuentas) y se queda el de siempre: la prueba
  sirve.
- Los octetos del vDSO, los de NASM (y readelf: un ELF de posición libre);
  ensambla.py, los mismos octetos que NASM (no sabía `shrd` ni `lfence`: van
  sin `shrd` y con `db`).
- ARRANQUE.TXT al pararse: `prueba=parada` y `prueba=paradafallo`, con 4
  procesadores (arriba).
- Las imágenes: el .vdi por UEFI y el CD por la BIOS, con 4 procesadores y
  KVM: todo en orden y el escritorio; la memoria USB (xHCI, usb-storage) por
  UEFI sin puerto serie: ARRANQUE.TXT en /usb0p2, entero, fsck.fat bien.
- **La batería** (`castel/nucleo64/pruebas.sh`): **141 pruebas** (eran 137:
  el vDSO, el reloj con el TSC, las dos de ARRANQUE.TXT al pararse; MRUST,
  MRELOJ, MCANDADOS y MLB, dentro de las de la etapa 7 y la de KVM). Tres
  vueltas: la primera, parada (con los programas de la 10 f la unidad pasaba
  de 64 archivos: el último, libstdc++.so.6, se perdía; ahora, hasta 128); la
  segunda, 140 bien y 1 mal (el número de archivos de la unidad, fijo en la
  prueba: ahora, al menos los programas); **la tercera, entera: 141 bien y 0
  mal** (90 minutos, de 15:12 a 16:42 del 27; casi media hora es
  ensambla.py).

### Lo que queda (y más adelante)

- Los 4 pendientes de MLB: **symlink** (en FAT no hay: un enlace en memoria,
  o en /tmp), **más descriptores** (MAX_FD, 256: van dentro de cada Proceso),
  **el par cerrado de LibIPC** y **TestURLPattern colgado**.
- **LibJS, LibWeb, RequestServer, WebContent** y `headless-browser`; ANGLE (el
  Compositor) o el dibujo de Skia por el procesador; fontconfig o su capa.
- El **vDSO con el reloj de KVM** (pvclock en el vDSO, como Linux, cuando el
  TSC no es estable: hoy llama al sistema, 0,5 µs), y `__vdso_getcpu`.
- **madvise(MADV_DONTNEED)** en lo de un programa (no anónimo): hoy lo deja a
  cero (Linux lo vuelve a leer del archivo).
- Los abrazos mortales de F_SETLKW (EDEADLK); MLIBS sigue con «unix-none»
  (MCANDADOS ya prueba sqlite con el VFS de Unix).
- ARRANQUE.TXT al pararse antes de haber visto los discos (hoy, solo si ya se
  guardó una vez).
- Lo de antes: HarfBuzz 10.2.0 y brotli 1.2.1 (las de Ladybird),
  `-march=x86-64-v2`, el SIMD de libjpeg-turbo y dav1d, la memoria mínima por
  UEFI, los sockets de Unix en el disco, el recolector de ciclos, H12 y H13,
  VirtualBox, ensambla.py frente a NASM.

---

## 24. La etapa 10 g, hecha (27/11/2026): lo que le faltaba al núcleo para Ladybird, LibJS y el navegador sin ventana

### Las decisiones

- **Por qué la 10 g**: los 4 grupos pendientes de MLB (sección 23) y lo que
  quedaba del núcleo (madvise de archivos, EDEADLK, el vDSO), y de ahí,
  LibJS, LibWeb y el navegador sin ventana. Y ensambla.py, que se llevaba casi
  media hora de los 90 minutos de la batería.

### Lo del núcleo

- **TestURLPattern colgado, la causa**: `mremap` daba siempre ENOMEM. El
  `pthread_getattr_np` de musl, para el hilo principal, mide la pila bajando
  de página en página con `mremap(p, 4096, 8192, 0)` mientras dé ENOMEM
  (dentro de la pila) y para con el EFAULT de debajo (sin nada puesto): con
  ENOMEM siempre, no acababa nunca. Lo llama `AK::StackInfo` (LibRegex,
  LibJS: el límite de la recursión). Ahora **mremap** de verdad (`remapea`,
  sistema.cas): EFAULT si no hay nada puesto, EINVAL con marcas que no hay o
  mal alineado, achicar (lo de más, fuera), crecer en su sitio una región
  anónima y privada si lo de después está libre; moverla (MREMAP_MAYMOVE sin
  sitio, MREMAP_FIXED), ENOMEM (musl copia: es lo que haría con poca
  memoria).
- **Los enlaces simbólicos** (vfs64.cas): FAT y exFAT no tienen (en Linux,
  `symlink` en vfat da EPERM); /tmp, el disco en memoria, hace de tmpfs, que
  sí: sus enlaces van en una tabla en la memoria (256: la ruta absoluta del
  enlace, ya sin enlaces por en medio, y lo que dice, tal cual), y también en
  «/» (la unidad de solo leer: el enlace va en la tabla, como el `ln -s` de
  quien manda en Linux; así `/share` puede llevar a `/tmp/...`, que es donde
  Ladybird busca lo suyo: `../share/Lagom` desde el programa). Los siguen
  todas las rutas (`normaliza`, hasta 40 veces: ELOOP), y los ven
  `getdents64` (DT_LNK), `lstat` y `newfstatat` con AT_SYMLINK_NOFOLLOW
  (S_IFLNK, 0777, el largo), `readlink`/`readlinkat`, `unlink`, `rename` (del
  enlace, encima de uno, y la carpeta que los tiene: van con ella), `rmdir`
  (ENOTEMPTY con alguno dentro; de un enlace, ENOTDIR), `mkdir` (EEXIST) y
  `open` con O_NOFOLLOW (ELOOP) o O_CREAT y O_EXCL (EEXIST); `symlink` (88) y
  `symlinkat` (266). Lo único que no es como Linux: «..» se resuelve antes que
  los enlaces (en la ruta, sin mirar el disco).
- **Los descriptores** (procesos.cas): eran arreglos de 256 dentro del
  Proceso; Ladybird sube RLIMIT_NOFILE a 65.536 (LibMain) y LibIPC pasa
  hasta 16.000 en un mensaje (TestTransportSocket abre 32.000 a la vez).
  Ahora las seis tablas (`fd_clase`, `fd_obj`, `fd_cloexec`, `fd_nobloq`,
  `fd_uso`, `fd_gen`) van en un sitio fijo de la **zona de los
  descriptores** (desde 0xFFFFD00000000000, 2 MB por proceso, 1.024 sitios),
  en su sitio para 65.536, con solo las páginas de los que caben puestas
  (`fd_cap`, de 1.024 en 1.024: 28 KB al empezar). Crecen sin moverse (los
  demás hilos del proceso las leen sin cerrojo hasta `fd_cap`, que solo
  crece) y se sueltan con el Proceso (`libera_proceso`). **RLIMIT_NOFILE de
  verdad**: 1.024 al empezar, como Linux, hasta 65.536 (`setrlimit`,
  `prlimit64`; más, EPERM; lo de ahora más que lo más, EINVAL); se hereda;
  `dup2` por encima, EBADF; `F_DUPFD` por encima, EINVAL.
- **Un memfd con read y write** (disp64.cas): LibIPC manda lo grande (65 MB
  en TestConnection) en un memfd: `ftruncate`, `write`, los sellos, `fstat`,
  `lseek` con SEEK_HOLE y `mmap` compartido del otro lado. Antes, `write`
  daba EINVAL. Ahora read, write, pread, pwrite y lseek (SET, CUR, END, DATA
  y HOLE: sin huecos), con F_SEAL_WRITE y F_SEAL_GROW (EPERM). La posición es
  del objeto (la de un memfd es la de su única descripción).
- **El par cerrado de LibIPC**: en Hispa-64 ya era como Linux (poll: POLLIN,
  POLLHUP y POLLRDHUP; recv, lo que quedaba y 0; send, EPIPE; epoll,
  EPOLLIN, EPOLLHUP y EPOLLRDHUP: MPOSIX lo mira igual que en Linux). Lo que
  fallaba en TestConnection era el memfd de 65 MB.
- **madvise(MADV_DONTNEED)** de lo de un archivo: otra vez lo del archivo
  (lo privado que se hubiera escrito, perdido, como Linux). Cada mmap de un
  archivo deja un registro (lo abierto, con una referencia, la dirección y el
  desplazamiento: `pon_mapa`, `reg_arch`); los que ya no usa ninguna región se
  sueltan al quitar; al bifurcar se copian; en execve y al acabar, fuera. Lo
  anónimo y privado, a cero; lo anónimo compartido y lo de los
  dispositivos, como está (en Linux, igual).
- **EDEADLK en F_SETLKW** (candados64.cas), como `posix_locks_deadlock` de
  Linux: antes de esperar por uno de POSIX de otro proceso, se sigue la cadena
  de quién espera a quién; si vuelve a quien pide, EDEADLK. Los OFD, no (como
  Linux).
- **El vDSO**: `__vdso_getcpu` (con `rdtscp`: el núcleo pone en IA32_TSC_AUX
  el número de cada procesador, Entradas.pon_tsc_aux; sin rdtscp, la llamada)
  y la llamada **getcpu** (309), que no estaba. Del reloj de KVM sin el TSC
  estable, el vDSO sigue llamando al sistema: **es lo que hace Linux**
  (`vread_pvclock` da U64_MAX sin PVCLOCK_TSC_STABLE_BIT: cada procesador
  tiene su pvclock, y lo que asegura que no vaya hacia atrás de uno a otro es
  el `cmpxchg` del núcleo con lo último dado, que desde el programa no se
  puede); con el bit, el núcleo ya va con el TSC, y el vDSO también. Lo de la
  sección 23 («pvclock en el vDSO cuando el TSC no es estable») era un error.
- **MPOSIX** (programas/musl/mposix.c): 96 pruebas de todo lo de arriba, en
  cada arranque con musl, las mismas líneas que en Linux (el memfd, de 65 MB
  si hay memoria; si no, de 4 MB).
- **MLB**, sin pendientes: **35 grupos, 431 casos: 430 bien y 1 conocido**,
  lo mismo que en Linux, en 8 s (eran 35 s, con los plazos de los colgados).
- Hispa-64 **0.11.7** (uname: «etapa 10 g (Ladybird sin ventana)»).

### ensambla.py, de 28 minutos a 1

- Con el núcleo (150.000 líneas), 360 pasadas de 4 a 5 s. Ahora las pasadas
  de en medio (las que solo miden: no sacan octetos) no vuelven a leer la
  línea que haría lo mismo que la vez anterior. Lo que hace una línea (cuánto
  avanzan la dirección y la posición, y `bits` y `absolute`) depende solo de
  `bits` y `absolute` antes, de las etiquetas que lee (de su valor, solo en una
  cuenta que hay que saber ya —`times`, `resb`, `align`: `fijo`— o en un
  salto; en lo demás, como en NASM, un operando con una etiqueta va siempre en
  la forma larga: lo que ocupa no depende de su valor, solo de que esté), de
  un salto, solo de si llega en corto, y con `align`, de la posición. Se guarda
  eso de la última vez; si es lo mismo, se hace lo mismo. La primera pasada y
  la última (la de los octetos) van sin esto. Y una cuenta que es una
  etiqueta o un número solos, sin bajar por todos los niveles.
- Probado: el núcleo, los mismos octetos que NASM (y que la de antes); los 33
  archivos de las pruebas de Castel (ejemplos de 16, 32 y 64 bits, las formas,
  ENSAMBLA, la semilla de Hispa-Pentium —que la de antes no acaba en 15
  minutos—), iguales que con la de antes o que NASM.

### Lo que pidió después el navegador (al correrlo dentro)

Con `traza=rutas` en la línea del núcleo (lo que cada programa busca y no
está, y las llamadas que fallan, por el puerto serie):
- **Las regiones**: eran 1.024 por proceso (arreglos dentro del Proceso);
  LibJS y mimalloc pasan de eso (mmap daba ENOMEM y luego ICU,
  U_MEMORY_ALLOCATION_ERROR). Ahora sus tablas van en la misma zona que las
  de los descriptores (el sitio de cada proceso es de 4 MB), de 1.024 en
  1.024, hasta 65.536 (el `max_map_count` de Linux es 65.530); el proceso de
  paso de execve también tiene las suyas; al bifurcar se copian con el mutex
  de la memoria del padre.
- **mmap hasta todo el espacio** (era 1 TB): LibGC reserva 4 TB sin nada
  puesto (la jaula de lo primitivo) y 64 GB alineados.
- **/proc/self/status** (y /proc/PID/status del suyo): Name, State, Pid,
  PPid, TracerPid 0, FDSize, VmRSS, RssAnon, RssShmem, VmSwap, Threads (lo
  lee LibCore: «¿me están depurando?», y lo que gasta cada proceso).
- **flock** (73): el candado de BSD (de todo el archivo y de lo abierto,
  aparte de los de fcntl, como Linux), con LOCK_NB (EWOULDBLOCK); con los
  candados de fcntl (`pon_o_espera`, la parte de poner y esperar, para los
  dos).
- **statfs y fstatfs** (137, 138): el tipo (la unidad, RAMFS; /tmp, TMPFS;
  FAT; exFAT), el bloque, los bloques, los libres si se saben, ST_RDONLY.
- **chmod, fchmod, fchmodat**: en FAT no hay permisos: lo que está, 0.
- **mmap de escribir privado, hasta 1 TB** (como antes; MEMORIA mira que 2 TB
  den ENOMEM), salvo con MAP_NORESERVE; lo que solo reserva (PROT_NONE, de
  solo leer), sin límite. (El «overcommit» heurístico de Linux, con el límite
  en toda la memoria, no les deja a las pruebas de LibJS ni a RequestServer lo
  que piden con 3 GB.)
- **Sin memoria en un fallo de página**: antes de cerrar el programa, la
  cuarentena del montón (hasta 8 MB de bloques grandes ya soltados, que
  esperan para avisar a la TLB de todos de una vez) se devuelve y se vuelve a
  probar. MMAPA (64 MB con 128 MB) se quedaba sin memoria por eso.
- **Las tablas de un proceso** (descriptores y regiones) se sueltan al acabar,
  no al recogerlo (un zombi puede tardar).
- **«ladybird»** en la línea del núcleo: MJS y MWEB en el arranque (el de KVM
  de pruebas.sh y una entrada del menú de la imagen con el navegador).
- **HOME y XDG_RUNTIME_DIR**: en Hispa-64 no hay usuarios y «/» es de solo
  leer: MWEB los pone en /tmp/web (Ladybird crea ahí su perfil y sus
  sockets).

### Lo de los programas: LibJS, LibWeb y el navegador sin ventana

- **Con el CMake de Ladybird** (830fbef6, sin cambiar nada: `terceros/ladybird`
  ya lleva AK, Libraries, Services, Meta, Utilities, Base y Tests/LibJS, 126
  MB) y nuestra capa, `programas/ladybird/hispa64/`: `cmake/cadena.cmake` (el
  cruzado y musl, estático; Rust para x86_64-unknown-linux-musl),
  `cmake/check_for_dependencies.cmake` (las dependencias: nuestras
  bibliotecas de `build/*-obj` y sus cabeceras de `terceros/`; lo que no hay
  —OpenSSL, ANGLE, Vulkan, FFmpeg, SDL, fontconfig, D-Bus, PulseAudio, Qt—,
  vacío o solo sus cabeceras) y `cmake/raiz/CMakeLists.txt` (la raíz, sin
  Qt). Todos los generadores de código de Ladybird son de Python: no hay
  herramientas de C++ del anfitrión. `programas/ladybird/hazweb.sh` lo hace en
  el PC (2.771 piezas, unos 25 minutos con 12 hilos, sin red: las crates de
  `terceros/rust-crates`); sin cargo (el servidor), copia `build/web-obj/sal`
  y hace MJS y MWEB.
- **Sin OpenSSL**: LibCrypto, la nuestra (sobre BearSSL y monocypher);
  RequestServer con nuestros `CURL.cpp`, `AIA.cpp` y
  `CertificateExceptions.cpp`: curl con BearSSL comprueba la cadena y el
  nombre (con un archivo de autoridades malo, «SSL verification failed»); sin
  buscar los certificados intermedios que falten ni excepciones.
  `sinopenssl.c`: las 150 funciones de OpenSSL que se nombran; de verdad,
  solo el azar, el borrado seguro y los parámetros: la WebCrypto de las
  páginas y DNSSEC no van.
- **Sin ANGLE** (`singl.c`: no hay EGL; Skia dibuja con el procesador: no hay
  WebGL), **sin FFmpeg** (`LibMediaCodecs/FFmpegFunctions.cpp`: la tabla de
  sus funciones, vacías: WebContent arranca, sin vídeo ni sonido), **sin
  fontconfig** (`LibGfx/SystemFontMatcherHispa64.cpp`: sans-serif, DejaVu
  Sans; serif, DejaVu Serif; monospace, DejaVu Sans Mono; sin ella,
  WebContent se paraba al arrancar sin letra), sin D-Bus ni libedit (lo
  mínimo), sin la caja de arena (`--disable-sandbox`: Hispa-64 no tiene
  seccomp ni Landlock).
- **`pila.c`**: musl da al hilo principal, como pila, solo lo ya usado (lo
  mide con mremap, sección de arriba); LibJS decía «Maximum call stack size
  exceeded» al empezar. Como glibc: la de RLIMIT_STACK (8 MB).
- **MJS** (`mjs.c`): las pruebas de LibJS (`Tests/LibJS/Runtime`, 1.324
  archivos, dentro de MJS) con `test-js-runtime`. En Linux y en Hispa-64 (KVM,
  4 procesadores, 3 GB): **8.449 bien y 3 fallos esperados de 8.452**; el
  único grupo que falla, `gc-moving-cells.js`, pide el JIT, que va apagado. En
  Hispa-64, 170 s (en Linux, 50).
- **MWEB** (`mweb.c`): Ladybird sin ventana. En este Ladybird no hay
  `headless-browser`: lo hace el Hub con `--headless=text`, `layout-tree` o
  `screenshot`. MWEB lleva dentro los recursos (`Base/res`, lo que hace
  falta), las letras DejaVu, las autoridades (ISRG Root X1 y X2) y una página
  de prueba (HTML, CSS y JavaScript que cambia la página, con Intl en
  español); los deja en /tmp/web, hace el enlace `/share` -> `/tmp/web/share`
  (Ladybird busca lo suyo en `../share/Lagom` desde el programa, `/bin/Hub`)
  y lanza el Hub, que lanza WebContent, RequestServer, ImageDecoder y
  Compositor. **En Hispa-64: las 7 líneas de la página, como en Linux (2 s);
  el árbol de cajas; la captura (PNG de 800 x 600, octeto a octeto la misma
  que en Linux); y https://hispados.es/ con la red de QEMU (1,7 s)**.
  `MWEB URL [MODO [CA]]`: cualquier página.
- Con `--disable-sql-database`: la base de datos de Ladybird (sqlite en modo
  WAL) pone su `-shm` en memoria compartida con **mmap MAP_SHARED de escribir
  de un archivo**, que Hispa-64 aún no tiene («disk I/O error»).

### Las imágenes

- Las de siempre (`imagen.sh`: el disco de 128 MB, el .vdi y el CD), sin el
  navegador (no cabe: 490 MB más en la unidad en memoria).
- **Con el navegador**: `WEB=1 imagen.sh`: los programas de Ladybird en
  `\boot\prog` (los carga GRUB), el disco de 1,25 GB (la partición EFI, de 1,1
  GB), el .vdi y el CD; hacen falta 3 GB de memoria. Su menú lleva la entrada
  «con las pruebas de Ladybird al arrancar» (`ladybird`); y desde el
  intérprete, `MWEB https://hispados.es/` (con la red).

### Las licencias nuevas

Todas compatibles con la GPL-2.0 o posterior. **Por la vía de la GPLv3**
(Apache-2.0 sola): **flatbuffers** (dentro de WebContent) y parte de las
cabeceras de Khronos (las de ANGLE). **adblock**, MPL-2.0 (compatible con la
GPL; dentro de WebContent). Las cabeceras de **FFmpeg**, LGPL-2.1 o posterior
(solo cabeceras: nada de su código). Las demás crates nuevas, MIT o BSD (las
de «MIT o Apache-2.0», por la MIT), su tabla en `terceros/rust-crates/LEEME.txt`.
**Nada de OpenSSL, ni ring ni rustls** (las que solo hacen falta para que
cargo resuelva el «workspace» van sin código: `terceros/rust-crates/resolver/`).

### Qué hace

| Archivo | Qué |
|---|---|
| `vfs64.cas` | los enlaces simbólicos (en /tmp y en «/»), statfs |
| `procesos.cas` | la zona de las tablas: descriptores (65.536) y regiones (65.536); RLIMIT_NOFILE; los registros de los mmap de archivos |
| `sistema.cas` | mremap, symlink, lstat, readlink, madvise, getcpu, flock, statfs, chmod, /proc/self/status, `traza=rutas` |
| `disp64.cas` | read, write y lseek de un memfd |
| `candados64.cas` | EDEADLK; flock |
| `vdso64.asm`, `vdso64.cas`, `entradas.cas` | `__vdso_getcpu`, IA32_TSC_AUX |
| `programas/musl/mposix.c` | MPOSIX (105 pruebas, igual que en Linux) |
| `programas/ladybird/hazweb.sh`, `mjs.c`, `mweb.c`, `hispa64/` | Ladybird entero, MJS y MWEB |
| `castel/ensambla.py` | la memoria de cada línea entre pasadas |

### Cómo se ha probado

- MPOSIX, igual en Linux y en Hispa-64 (105 pruebas), en cada arranque con
  musl; MLB, 430 bien y 1 conocido (como en Linux), en el de KVM; y un
  arranque más con KVM y 3 GB con MJS y MWEB (en la batería).
- A mano, con la red de QEMU (e1000) y un disco FAT32: MWEB con el texto, el
  árbol, la captura (sacada del disco: la misma que en Linux) y
  https://hispados.es/.
- **La batería**: 142 pruebas (eran 141: el arranque de LibJS y Ladybird),
  en unos 60 minutos (eran 90: ensambla.py). Las dos últimas vueltas enteras:
  **141 bien y 1 mal**, la misma: la de la Realtek con 8 procesadores (TCG),
  y en ella solo el cliente del eco del anfitrión (el archivo `.eco`): el
  invitado dice que ha devuelto la conexión entera («ECO: servidor: 1
  conexiones, 102400 octetos devueltos») y todo lo demás de esa prueba sale.
  Sola, la misma prueba sale bien 6 de 6 veces (3 con el servidor cargado);
  en la vuelta de antes de los últimos cambios (las regiones en la zona), bien.
  Por mirar (lo primero de la 10 h).
- Las imágenes: la de siempre por UEFI (el .vdi) y por la BIOS (el CD), con 4
  procesadores y KVM: todo en orden; la memoria USB por UEFI sin puerto serie:
  ARRANQUE.TXT entero, fsck.fat bien; la del navegador por UEFI con la entrada
  «ladybird» (MJS 8.449 bien, MWEB 7 de 7) y su CD por la BIOS: todo en orden.

### Lo que queda (y más adelante)

- **La prueba de la Realtek con 8 procesadores dentro de la batería** (el eco
  desde el anfitrión: arriba).
- **mmap MAP_SHARED de escribir de un archivo** (las páginas del archivo,
  compartidas entre quienes lo mapean y lo que se lee y escribe): para la base
  de datos de Ladybird (sqlite en WAL) y para quitar `--disable-sql-database`.
- La WebCrypto y DNSSEC (las funciones de OpenSSL que pide Ladybird, sobre
  BearSSL), el vídeo y el sonido (FFmpeg, o dav1d y los suyos), WebGL.
- test262 entero (las pruebas de LibJS de Ladybird ya están).
- Ladybird con ventana (sobre /dev/fb0 o VENTANAS: el Compositor con Skia).
- Lo de antes: HarfBuzz 10.2.0 y brotli 1.2.1, `-march=x86-64-v2`, el SIMD de
  libjpeg-turbo y dav1d, la memoria mínima por UEFI, los sockets de Unix en el
  disco, el recolector de ciclos, H12 y H13, VirtualBox, ARRANQUE.TXT al
  pararse antes de haber visto los discos.

## 25. La etapa 10 h, hecha (28/11/2026): Ladybird con ventana, mmap compartido de escribir de archivos y dos esperas perdidas

### Las decisiones

- **Por qué la 10 h**: lo que dejó la 10 g (sección 24): el fallo
  intermitente de la batería, mmap MAP_SHARED de escribir de un archivo (la
  base de datos de Ladybird) y, sobre todo, **el navegador con ventana**.
- **El camino de la ventana: una interfaz propia, pequeña, sobre el Hub**.
  El Ladybird de hoy (830fbef6) se parte en el **Hub** (el navegador de
  verdad: pestañas, historial, ajustes, y quien lanza WebContent,
  RequestServer, ImageDecoder y el Compositor, que pinta con Skia por el
  procesador) y **la interfaz** (en Ladybird, la de Qt o la de AppKit), que
  le habla por su protocolo de IPC (`Services/Hub/HubServer.ipc` y
  `HubClient.ipc`). Lo más sencillo y sólido: una interfaz nuestra, **NAVEGADOR**
  (`programas/ladybird/hispa64/navegador/`), que hace lo mismo que
  `UI/Qt/HubConnection.cpp` y `RemoteView.cpp` de Qt pero contra las
  ventanas de Hispa-64 (VENTANAS). Nada de Ladybird se cambia: el Hub y los
  demás son los mismos programas que ya corrían sin ventana. Descartado:
  hacer de VENTANAS un «Wayland» o una «Qt» (mucho más, y para nada más);
  meter el Hub en el mismo proceso (Ladybird lo permite, pero el protocolo
  es el mismo y un fallo del Hub se llevaría la ventana).

### Lo primero: la causa del fallo intermitente de la Realtek con 8 procesadores

- No era del núcleo: **era de la prueba**. El cliente del eco del anfitrión
  (en pruebas.sh) se conectaba desde que arrancaba QEMU, antes de que el
  invitado tuviera red; slirp (la red de QEMU) acepta la conexión en el
  anfitrión y manda el SYN al invitado, y lo repite hasta 75 s. Sin
  respuesta en 30 s, el cliente lo dejaba y probaba otra vez, pero su
  conexión vieja seguía viva en slirp, con los 100 KB y el FIN que había
  mandado. Con 8 procesadores el invitado llega al `listen` a los ~30 s,
  justo el plazo del primer intento: si una repetición del SYN viejo llegaba
  justo después, el servidor ECO se quedaba con esa conexión, la devolvía
  entera («1 conexiones, 102400 octetos devueltos») a un cliente que ya no
  estaba, y al nuevo ya no lo atendía (solo atiende una): ningún `.eco`.
  Desde la 10 g (soltar las tablas al acabar), el arranque iba un poco más
  deprisa y caía en esa ventana. Comprobado con un cliente que apunta cada
  intento: en una vuelta buena, el invitado dice «conexión 1: write: Broken
  pipe (cortada por el otro lado: no cuenta)» —la vieja— y luego atiende la
  buena; en la mala, slirp ya lo había aceptado todo y no hay EPIPE (en
  Linux, igual).
- **El arreglo**: el cliente espera al «ECO: escuchando» del puerto serie
  antes de conectarse. Tres vueltas de la Realtek con 8 procesadores:
  bien, y el invitado ya no ve ninguna conexión vieja.

### mmap MAP_SHARED de escribir de un archivo y msync (vfs64.cas, procesos.cas, sistema.cas)

- **Las páginas compartidas del archivo** (`Vfs64.Comp`, colgado del Nodo:
  `n.comp`): un arreglo con el marco de cada página del archivo, desde la
  0, que se llena al tocarlas (con lo del disco; lo que pasa del final, a
  cero). Son las mismas para todos los que mapean el archivo (todos los
  procesos y todas sus regiones: el Nodo es uno por archivo). Mientras las
  hay, **son lo que vale del archivo en su trozo**: `read` las lee encima de
  lo del disco; `write` escribe en el disco y en ellas; `ftruncate` pone a
  cero lo que queda detrás del final nuevo (si luego crece, se ve a cero,
  como Linux). Lo de ellas va al archivo con **msync** (26; con MS_SYNC,
  también al disco), con fsync, con sync y al soltar el nodo (la última
  referencia: cada mmap tiene la suya, con lo abierto). Hasta 1 GB por
  archivo. Lo que se escribe en la memoria más allá del final, en la última
  página, no va al archivo (como Linux); tocar una página entera más allá
  del final, en Linux, da SIGBUS: aquí, ceros (lo único distinto).
- **Las regiones** `R_COMPARCH` (procesos.cas): se ponen al tocarlas
  (`pon_página`, con el registro del mmap de la 10 g: lo abierto y el
  desplazamiento), con la marca COMPARTIDA (se comparten al bifurcar, como
  las de /dev/shm); el marco, con una cuenta más por cada página puesta
  (`Espacios.comparte_marco`). madvise(MADV_DONTNEED) las deja como están
  (en Linux, lo compartido no se pierde). Los errores: de uno abierto sin
  O_RDWR, EACCES; de la unidad en memoria (de solo leer), EACCES.
- **msync**: mal alineado o MS_SYNC con MS_ASYNC, EINVAL; algo sin poner en
  medio, ENOMEM (después de volcar lo que sí, como Linux).
- **Las pruebas**: MPOSIX (121, eran 105): dos mmap del mismo archivo, read
  y write con lo mapeado, un hijo que escribe y el padre lo ve, msync y sus
  errores, ftruncate (a cero al crecer), lo escrito en el archivo al
  soltarlo, EACCES; y MCANDADOS (48, eran 44): **sqlite en modo WAL** con
  dos procesos (uno lee mientras el otro escribe, sin SQLITE_BUSY;
  checkpoint; integrity_check; abierta otra vez). Igual que en Linux.
- Y así, **fuera `--disable-sql-database`**: Ladybird ya tiene su base de
  datos (cookies, historial, localStorage...) y **su caché de disco**
  (`INDEX.db`, también en WAL).

### Lo que trajo la caché de disco: una espera perdida en epoll_ctl (sistema.cas)

- Con la caché de disco en marcha, una de cada tres o cuatro veces el Hub
  decía «Ending a helper process that did not respond in time» y «Failed to
  connect to RequestServer» (el navegador, con y sin ventana, no arrancaba).
  Para verlo sin cambiar los tiempos (con la traza de cada llamada,
  `trazaprog=NOMBRE`, nuevo, no fallaba), **`trazamata`**: cuando un proceso
  recibe SIGKILL, dice dónde estaba cada uno de sus hilos (la llamada en
  curso y sus argumentos: `Hilo.llam_n`). Salió: el hilo principal de
  RequestServer en `ppoll` y el de IPC en **`epoll_pwait`**, los dos sin
  plazo, con el mensaje del Hub ya en el socket.
- **La causa**: `epoll_ctl` no avisaba (Sondeo64.avisa). El hilo de IPC
  toma el número de cambios, mira la lista de su epoll y duerme; si en
  medio el hilo principal añade el socket del Hub —con su primer mensaje
  ya dentro: el número de cambios ya había subido antes—, nadie lo despierta
  nunca. En Linux, añadir a un epoll uno que ya está listo despierta a quien
  espera. Ahora `epoll_ctl` avisa (ADD, MOD y DEL), y ADD pone el sitio nuevo
  antes de subir la cuenta (quien mira a la vez no ve uno a medias).
  Antes del arreglo, 2 de 9 vueltas de MWEB (con KVM y 4 procesadores) colgadas; después, 12 de 12 bien.

### La auditoría de Claude 1 (vuelta 2, sobre la 0.11.6): los 5 medios y los 6 bajos

- **M1, SCM_RIGHTS en ciclo** (unix64.cas): un socket que viaja en su propia
  cola no se suelta (no hay recolector, como el `unix_gc` de Linux). Ahora
  lo que eso puede gastar tiene el límite de Linux sin recolector
  (`too_many_unix_fds`): los descriptores en vuelo (mandados y sin recibir),
  como mucho el RLIMIT_NOFILE de quien manda; más, **ETOOMANYREFS**. Se
  cuentan todos juntos (en Linux, por usuario; en Hispa-64 hay uno). El
  recolector, más adelante.
- **M2, SCM_CREDENTIALS sin validar**: el pid, el propio; el uid y el gid,
  0 (los propios: no hay usuarios); si no, **EPERM** (Linux, igual salvo
  privilegio).
- **M3, los sellos de memfd** (disp64.cas, procesos.cas): F_SEAL_WRITE con
  alguna página puesta por un mmap compartido, **EBUSY** (Linux cuenta todo
  mapeo compartido hecho antes del sello, porque puede pasar a escribir); lo
  que se ponga de un memfd ya sellado, de solo leer y `R_NUNCA_ESCRIBE`:
  mprotect(PROT_WRITE), **EACCES** (como Linux: VM_MAYWRITE quitado).
- **M4, candados OFD huérfanos** (candados64.cas, vfs64.cas): se miraba
  `ab.refs <= 1` sin el mutex del VFS; dos cierres a la vez dejaban un
  candado de un Abierto ya soltado. Ahora los OFD y los de flock los quita
  `vfs_cierra`, con su mutex, cuando de verdad suelta lo abierto
  (`Candados64.al_soltar`); `al_cierra` solo quita los de POSIX.
- **M5, recvmsg con EFAULT** (unix64.cas): los descriptores se ponían
  aunque no se pudiera escribir. Ahora, como Linux (`receive_fd_user`): se
  apartan los números, se escriben en el búfer de control y solo entonces
  se ponen; si el iov o el búfer de control no se pueden escribir, ninguno
  se pone (se cierran) y EFAULT.
- **Los bajos**: B6, uno solo no llena la tabla de candados de todos (la
  cuarta parte, como mucho, de un mismo dueño: ENOLCK); B7, quitar de en
  medio de uno sin sitio para el trozo de detrás, ENOLCK (antes lo perdía);
  B8, execve sin memoria para las tablas: fuera, en vez de repetir la
  página para siempre; B9, al fallar un fork, los descriptores del hijo se
  cierran con su id (antes, con el del padre: perdía sus candados); B10, la
  copia de la clave de ChaCha20 en la pila, borrada; B11, poner un candado
  (bajar a leer, achicar) despierta a los que esperan. El EDEADLK de B11 ya
  estaba (10 g). Y la prueba de «la tabla de arreglos» acepta también el
  #GP de los QEMU que lo dan sin KVM.
- **Las pruebas**: MUNIX (95, eran 85): EBUSY y EACCES de los sellos,
  recvmsg con EFAULT sin poner el descriptor, SCM_CREDENTIALS de otro
  (EPERM; en Linux como root, se deja), el límite de los descriptores en
  vuelo (con RLIMIT_NOFILE en 16; sin ciclos, para que lo de la cola se
  suelte al cerrar); MCANDADOS (49): 200 veces un descriptor y su dup
  cerrados a la vez desde dos hilos con un candado OFD: no queda huérfano.

### Lo que salió en la batería: el plazo de TCP, doblado de más (tcp64.cas)

- En una vuelta, MRED6 (200 KB de ida y vuelta por [::1], con
  `red=pierde`: uno de cada 23 segmentos tirado) tardó 102 s (lo normal, de
  250 a 400 ms) y no acabó. El plazo de reenvío (RTO) se doblaba en cada
  reintento y **no volvía al de la RTT al confirmarse lo nuevo**: solo con
  la siguiente medida, que con pérdidas seguidas se cancela una y otra vez
  (Karn). Con varias pérdidas, el plazo crecía hasta el máximo. Ahora,
  como BSD (`t_rxtshift = 0`) y Linux (`icsk_backoff = 0`): un ACK de algo
  nuevo deja el plazo en el de la RTT (SRTT + 4·RTTVAR).

### NAVEGADOR: Ladybird con ventana (programas/ladybird/hispa64/navegador)

- **`navegador.cpp`** (la interfaz): lanza el Hub (`/bin/Hub`, con
  `SOCKET_TAKEOVER=ipc:N`, `--ui-info=` lo que sabe hacer la interfaz y
  `--ui-pid=`, como la de Qt), le pide `initialize` y `create_view` por cada
  pestaña, y le dice el tamaño (`view_set_viewport`), que pinte en la
  memoria (`view_set_presents_from_cpu_memory`), cuál está delante, el foco
  y lo que hay que cargar (`view_load`). **Lo que se pinta**: los búferes
  que el Compositor deja en memoria compartida para cada página
  (`view_install_backing_stores`, `view_present_backing_store`; los lleva
  `WebView::PageBackingStores`, el mismo de Qt), copiados a la ventana
  (BGRA, que es el 0x00RRGGBB de VENTANAS) debajo de la barra; el que deja de
  estar delante vuelve al Compositor (`release_backing_store`).
- **La barra** (con la letra de la oficina, la DejaVu Sans con suavizado):
  las pestañas (con su título, «×» para cerrarla y «+» para otra), ← → y
  ↻ (o ✕ mientras carga; ↻ dibujado: la DejaVu recortada no lo tiene) y la
  **barra de direcciones** (escribir, con los acentos y la ñ; Inicio, Fin,
  las flechas, Retroceso, Supr, Ctrl+A, Ctrl+V; Intro: una dirección —con o
  sin https://— o, si no lo es, una búsqueda en DuckDuckGo; Esc, a la
  página). El título de la ventana, el de la página. El enlace bajo el
  ratón, abajo a la izquierda.
- **El teclado** a la página (KeyDown y KeyUp: las teclas de Hispa-64
  llegan al pulsarlas), con el texto (`should_insert_text`); **el ratón**
  (mover, los tres botones, el doble clic, salir de la página) y **la
  rueda** (tres líneas de 40 puntos por paso; con Mayús, de lado). Los
  atajos: Ctrl+L (la barra), Ctrl+T (una pestaña en blanco, con la barra
  para escribir), Ctrl+W (cerrarla), Ctrl+Tab (la siguiente), F5 o Ctrl+R
  (recargar). La forma del puntero (la I en el texto).
- **Las ventanas que abre una página** (target=_blank, window.open): una
  pestaña más. Los cuadros que aún no hay (alert, confirm, prompt, elegir
  archivo, color, fecha, un `<select>`, permisos): se contesta lo prudente
  (cerrado, no, nada), para que la página siga. Las descargas, a
  /tmp/web/descargas. El portapapeles, el de VENTANAS.
- **`conexion.h`**: la punta de la interfaz del protocolo
  (`IPC::ConnectionToServer<HubClientEndpoint, HubServerEndpoint>`), con los
  mensajes que se atienden; los otros ~110 (traducir, ortografía, mandos de
  juego...), **`talones.py`**: los saca de HubClient.ipc al compilar, vacíos
  (si Ladybird añade uno, sigue compilando).
- **`ventana.c`** (C): las ventanas (la capa «so» de la oficina,
  so_hispa64.c, dentro, con su `main` con otro nombre) y la letra (lienzo.c),
  con tipos de C sencillos (`ventana.h`): las cabeceras de la oficina no se
  cruzan con las de Ladybird. Los sucesos los espera otro hilo (en el futex
  de la ventana) y avisa al bucle de Ladybird (Core::EventLoop) por un tubo.
- **Al arrancar**: si no están, los recursos de Ladybird en /tmp/web (los
  deja **`MWEB --prepara`**, nuevo: lo mismo que para el navegador sin
  ventana) y la casa en /tmp/web/casa. Sin la bienvenida de Ladybird
  (about:welcome, en inglés: con el perfil en /tmp, saldría cada vez): abre
  https://hispados.es/ o lo que se le diga (`NAVEGADOR URL`).
- **En el menú Inicio**: «Navegador (páginas web)», el primero (solo si está
  NAVEGADOR: en la imagen de siempre no sale y el menú queda como antes). Y
  en la línea del núcleo, **`navegador`** o **`navegador=URL`** con
  `escritorio`: el escritorio con el Navegador abierto (la entrada «el
  escritorio con el Navegador» del menú de la imagen con el navegador).
- **Las letras y las autoridades** (hazweb.sh, en /tmp/web): la DejaVu Sans
  entera (no la recortada de la oficina: las páginas de hoy traen flechas,
  griego, cirílico...) y **las autoridades de Mozilla**
  (`terceros/autoridades-mozilla`, 120, MPL-2.0: compatible) en vez de solo
  las dos de Let's Encrypt (github.com va con Sectigo y USERTrust).
- **Visto a mano** (QEMU, KVM, 4 procesadores, 3 GB, la red de QEMU):
  https://hispados.es/ (con sus letras web y sus colores), https://github.com/
  escrito en la barra, la rueda, atrás, otra pestaña, una búsqueda de
  «ñandú» en DuckDuckGo y un enlace de sus resultados (Wikipedia contesta
  «429» a la IP del servidor: es de Wikipedia).

### La prueba de la ventana (pruebas.sh)

- Por UEFI (la pantalla del GOP, 1280 x 800) con KVM y 3 GB, sin tarjeta de
  red: la imagen con VENTANAS, NAVEGADOR y los programas de Ladybird
  (`imagen.sh` con **`PROGS_DE=`**, nuevo: los programas ya hechos, sin
  hacerlos otra vez) y `escritorio navegador=file:///tmp/web/paginas/ventana.html`
  (una página de la unidad: un enlace, un campo, un bloque más abajo y
  localStorage). Se mira en los pantallazos (los puntos de cada color en
  cada sitio: la barra, la pestaña, el fondo de la página, el enlace, lo que
  deja ver la rueda, la otra página) y en lo que dice NAVEGADOR (cada página
  cargada y cada título): escribir «ñandú y pingüino» en el campo (la página
  lo pone en su título), la rueda, el enlace con el ratón, el botón de
  atrás, Ctrl+T con una dirección escrita en la barra, Ctrl+W; y que no haya
  errores de sqlite.

### Las imágenes

- La de siempre y la **con navegador** (`WEB=1 imagen.sh`), como en la 10 g;
  la del navegador lleva NAVEGADOR (59 MB más) y la entrada «el escritorio
  con el Navegador».
- Hispa-64 **0.11.8** (uname: «etapa 10 h (Ladybird con ventana)»).
- **Probadas** (QEMU, KVM, 4 procesadores): la de siempre por UEFI (el
  disco) y por la BIOS (el CD), hasta el escritorio; la del navegador por
  UEFI con «el escritorio con el Navegador» (https://hispados.es/ en la
  ventana) y su CD por la BIOS, hasta el escritorio.

### Cómo se ha probado

- **La batería entera: 143 de 143** (eran 142: la de la ventana), dos veces
  enteras (la primera, antes de los arreglos de la auditoría; la última,
  con todo). En medio, una vuelta con 142 y 1 mal (MRED6 con pérdidas: el
  plazo de TCP, arriba). La de la Realtek con 8 procesadores, bien en
  todas.

### Qué hace

| Archivo | Qué |
|---|---|
| `castel/nucleo64/pruebas.sh` | el cliente del eco, cuando el invitado escucha; la prueba de la ventana; MPOSIX 121, MCANDADOS 49, MUNIX 95 |
| `vfs64.cas`, `nodos64.cas` | las páginas compartidas de los archivos (`Comp`): read, write, ftruncate, fsync, sync |
| `procesos.cas`, `sistema.cas` | `R_COMPARCH`, mmap MAP_SHARED de escribir, msync; epoll_ctl avisa; `trazaprog=`, `trazamata` |
| `hispa64.cas` | `navegador` y `navegador=URL` con `escritorio` |
| `unix64.cas`, `disp64.cas`, `candados64.cas`, `chacha64.cas` | la auditoría, vuelta 2: M1 a M5 y B6 a B11 |
| `tcp64.cas` | el plazo de reenvío, otra vez el de la RTT al confirmarse lo nuevo |
| `programas/musl/mposix.c`, `mcandados.c` | las pruebas del mmap compartido y de sqlite en WAL |
| `programas/ladybird/hispa64/navegador/` | NAVEGADOR: `navegador.cpp`, `conexion.h`, `talones.py`, `ventana.c` y `.h`, su CMake |
| `programas/ladybird/mweb.c`, `hazweb.sh` | `MWEB --prepara`, sin `--disable-sql-database`; NAVEGADOR, la DejaVu Sans entera, las autoridades de Mozilla |
| `programas/ladybird/hispa64/paginas/` | `ventana.html` y `otra.html` (la prueba de la ventana) |
| `programas/ventanas/ventanas.c` | «Navegador» en el menú Inicio |
| `imagen.sh` | `PROGS_DE=`; la entrada del escritorio con el Navegador |
| `terceros/autoridades-mozilla/` | las autoridades de Mozilla (MPL-2.0) |

### Lo que queda (y más adelante)

- **La WebCrypto** (`crypto.subtle`): la parte de Rust de LibCrypto de
  Ladybird (`Libraries/LibCrypto/Rust/src/sys.rs`) llama a ~90 funciones de
  OpenSSL 3 (EVP_MD, EVP_MAC, EVP_CIPHER, EVP_KDF, EVP_PKEY): hay que
  hacerlas sobre BearSSL (los resúmenes, HMAC, AES-GCM/CBC/CTR/KW, PBKDF2,
  HKDF, ECDSA y ECDH con P-256/384/521, Ed25519 y X25519 con monocypher,
  RSA). No dio tiempo en la 10 h; `crypto.getRandomValues` y `randomUUID`
  sí van (RAND_bytes).
- NAVEGADOR: los cuadros de diálogo (alert, confirm, prompt, `<select>`,
  elegir archivo), el menú del botón derecho, buscar en la página, el zoom,
  los marcadores, arrastrar las pestañas; la rueda del touchpad con
  precisión; las teclas al soltarlas (VENTANAS solo da las pulsaciones).
- `pidfd_open` (434: el Hub vigila a la interfaz con él; sin él, mira cada
  segundo con kill, como en los sistemas que no lo tienen).
- Lo de la sección 24: DNSSEC, vídeo y sonido, WebGL, test262 entero; y lo
  de antes.

## 26. La etapa 10 i, hecha (28/11/2026): el navegador de cada día, la WebCrypto sin OpenSSL y pidfd

### Las decisiones

- **Por qué la 10 i**: lo que dejó la 10 h (sección 25): rematar NAVEGADOR
  para usarlo cada día (los cuadros de las páginas, el menú del botón
  derecho, el zoom, buscar, los marcadores, el historial, las descargas, una
  página de inicio en español), la WebCrypto (`crypto.subtle`), `pidfd_open`
  y el fallo sin confirmar de «sinred».
- **Los cuadros, dentro de la ventana, con los de la oficina**: nada de
  ventanas aparte. ventana.c lleva `ui.c` (los cuadros de Pluma y Cuentas) y
  pinta el cuadro encima de la página atenuada; los menús, los del
  escritorio (`so_menu`, los de VENTANAS). Así se ven y se manejan igual que
  el resto de Hispa-64 (el teclado, el foco, Intro, Esc, Tab).
- **Nada de Ladybird cambia**: lo que se pinta en español (la página de
  «sin conexión», la de las carpetas) son sus plantillas, puestas otra vez
  en /tmp/web por hazweb.sh; lo demás, mensajes del Hub que la interfaz ya
  tenía que atender.

### pidfd (objet64.cas, procesos.cas, sistema.cas)

- **`pidfd_open` (434)** y **`pidfd_send_signal` (424)**, como Linux: un
  descriptor del proceso (con O_CLOEXEC siempre; PIDFD_NONBLOCK) que se pone
  listo para leer (POLLIN) cuando el proceso acaba (un zombi, listo ya);
  read, EINVAL; un pid que no está, ESRCH; marcas que no son, EINVAL; la
  señal, como kill (si ya ha acabado, ESRCH). Es una clase más de Objet64
  (`F_PIDFD`, 18): dup, close, poll, epoll y fstat van solos.
- **Quién despierta a los que esperan**: Procesos cuenta los que acaban
  (`acabados`, antes de `despierta_todos` de wait4) y un hilo del núcleo,
  **«pidfd»** (desde el arranque, con los procesos), espera ahí
  (`espera_acabado`) y, si hay algún pidfd abierto, avisa a poll y epoll
  (Sondeo64.avisa). Procesos no puede llamar a Sondeo64: Sondeo64 lo importa
  a él (Castel no deja importar en círculo).
- Así el Hub de Ladybird vigila a la interfaz como en Linux, en vez de mirar
  cada segundo con kill; y ya no sale «ha pedido la llamada al sistema 434».
- **Las pruebas**: MPOSIX (138, eran 121): 17 de pidfd, las mismas líneas en
  Linux y en Hispa-64 (poll sin plazo despierta a los 300 ms de acabar el
  hijo; epoll; el zombi; ESRCH después de wait; la señal).

### La WebCrypto, sin OpenSSL (hispa64/webcripto)

- La parte de Rust de LibCrypto de Ladybird (`sys.rs`) llama a unas 120
  funciones de OpenSSL 3. Ahora están de verdad, con los mismos nombres y la
  misma forma de llamarlas, sobre **BearSSL 0.6** y **monocypher 4** y con
  lo que no tienen hecho por nosotros:
  - resúmenes y MAC: SHA-1 y SHA-2 (BearSSL); SHA-3, SHAKE y el Keccak de
    KMAC (Keccak-f[1600] propio); HMAC de todos; KMAC128/256;
  - derivar claves: HKDF y PBKDF2, y Argon2 con monocypher;
  - cifrado simétrico: AES-CBC, AES-CTR con el contador de 128 bits, AES-GCM
    (BearSSL), AES-KW, AES-OCB y ChaCha20-Poly1305;
  - RSA: generar con i62 o i31 y operar en privado con el CRT de BearSSL (de
    tiempo constante); PKCS #1 v1.5, PSS y OAEP propios, también con SHA-3;
    sacar el CRT de una JWK que solo trae n, e y d; las comprobaciones de
    OpenSSL al importar (SP 800-56B);
  - curvas: ECDSA y ECDH con P-256/384/521 (la firma, con el número de RFC
    6979), con los puntos comprimidos; Ed25519 y X25519;
  - el DER de SPKI, PKCS #8, RSAPrivateKey, ECPrivateKey y las firmas.
- Lo que no hay (Ed448, X448, ML-DSA y ML-KEM) falla limpio, con
  NotSupportedError u OperationError. Lo que faltaba de BearSSL va en
  `terceros/bearssl/src64w`, sin cambiar (con su suma). `bn.c` (los BIGNUM)
  no es de tiempo constante: lo secreto lo hace BearSSL; bn.c solo lo raro
  (comprobar al importar, los puntos comprimidos, las JWK sin CRT, RSA de
  más de 4096 bits).
- **Las pruebas**: **MCRIPTO** (104, con los vectores de FIPS 180-4 y 202,
  SP 800-185, RFC 4231/2202, SP 800-38A, GCM, RFC 3394, 7253, 8439,
  6070/7914, 5869, 9106, 8032, 7748, 6979 y NIST CAVP) en cada arranque con
  musl, igual que en Linux; y **`MWEB --cripto`**, que sirve por 127.0.0.1
  las 80 pruebas de la WebCrypto de Ladybird (`Tests/LibWeb/Text/input/Crypto`,
  del commit 830fbef6, BSD-2) al navegador sin ventana con un «internals»
  nuestro y las compara con lo de Linux: **70 de 79 iguales** (las otras 9,
  de ML-DSA, ML-KEM y X448; SubtleCrypto-generateKey, saltada también por
  Ladybird).

### NAVEGADOR para el uso diario (navegador.cpp, ventana.c, conexion.h)

- **Los cuadros de las páginas**: alert («Mensaje de…», Aceptar), confirm
  (Aceptar y Cancelar; Esc es cancelar), prompt (con lo que propone la
  página), y «¿Salir de la página?» (onbeforeunload: Salir o Quedarse). Uno
  a la vez (los demás esperan en cola), encima de la página atenuada.
- **Subir un archivo** (`<input type=file>`): el selector de archivos de la
  oficina (la carpeta, Subir, la lista con las carpetas primero, el nombre:
  o una ruta entera); el archivo va a la página abierto (`IPC::File`). La
  carpeta de la última vez se recuerda.
- **Las listas `<select>`**: un menú del escritorio, con ✓ en la elegida y
  los grupos.
- **Las descargas**: a la carpeta **Descargas** de la casa
  (`/tmp/web/casa/Descargas`; con «nombre (2).ext» si ya está), con un
  aviso abajo al acabar (o si falla, en rojo) y el menú Descargas (cada una
  con su estado; abrir la carpeta).
- **El menú del botón derecho**: de un enlace (abrirlo en una pestaña nueva
  o aquí, copiar su dirección, guardarlo), de una imagen (abrirla, guardarla,
  copiar su dirección), de lo elegido (copiar, buscarlo en internet), de un
  campo (cortar, copiar, pegar, seleccionar todo), y siempre atrás,
  adelante, recargar y añadir a los marcadores.
- **El zoom**: Ctrl +, Ctrl -, Ctrl 0 y Ctrl con la rueda; el tanto por
  ciento, a la derecha de la dirección si no es el 100 %.
- **Buscar en la página** (Ctrl+F): una barra abajo, con «N de M» (o «No
  está», en rojo), ▲ ▼, Intro (la siguiente; con Mayús, la de antes), F3 y
  Esc.
- **Los marcadores**: Ctrl+D pone o quita la página (la estrella de la
  barra, llena); la estrella y Ctrl+B, la lista. **El historial** (Ctrl+H):
  lo visitado (`view_visited_page`), de más nuevo a más viejo, y borrarlo.
  Se guardan en la casa (`marcadores.txt`, `historial.txt`, de texto).
- **El menú ☰**: pestaña nueva, inicio, marcadores, historial, descargas,
  buscar, el zoom, recargar, cerrar la pestaña.
- **La página de inicio propia** (⌂, «+» y Ctrl+T): `inicio.html`, en
  español, hecha cada vez que cambian los marcadores o el historial: el
  buscador (DuckDuckGo), los marcadores, lo último visitado y las teclas. La
  barra no enseña su ruta. Al arrancar se sigue abriendo
  https://hispados.es/ (o lo que se diga).
- **Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+A, Ctrl+Z y Ctrl+Y**, como la interfaz de
  Qt (al Hub: el texto elegido, cortar, pegar...).
- **Los iconos** que la letra recortada de la oficina no tiene (☆ ★ ☰ ⌂),
  dibujados con polígonos suavizados.

### «sinred»: el fallo no sale; la página de «Sin conexión»

- Arrancado con «sinred» (y sin tarjeta, `-nic none`), el navegador
  arranca bien: el nombre no se encuentra en unos 2 s y Ladybird pone su
  página de error (en inglés). No se ha visto colgarse (KVM, 4
  procesadores, varias veces).
- **La página propia** (`hispa64/plantillas/error.html`, la de Ladybird con
  su estilo, en español): **«Sin conexión con hispados.es»** (el título,
  «Sin conexión (hispados.es)»), las causas que puede haber (sin red, la
  dirección mal escrita, el servidor que no contesta), el mensaje de
  Ladybird en «Ver los detalles» y «Probar otra vez» (un enlace: Ladybird
  no corre JavaScript en esta página, así que un solo texto para todos los
  errores de red). Y la de las carpetas (file:///...), «Carpeta …», «Subir a
  la carpeta de arriba».

### El teclado (teclas64.cas, ventanas.c)

- El núcleo daba Ctrl solo con las letras (los controles) y el espacio:
  con las demás teclas, nada. Ahora, con las que no son letras, da la letra
  misma (Ctrl + → «+»); VENTANAS le pone la marca de Control (salvo con
  AltGr pulsado: hay quien manda Ctrl izquierdo con AltGr, como Windows a
  VirtualBox) y así llegan Ctrl +, Ctrl - y Ctrl 0.
- Los menús emergentes de VENTANAS, con el teclado: ↑ ↓, Inicio, Fin (sin
  las rayas ni las grises) e Intro.

### La prueba (pruebas.sh)

- **[etapa 10 i] NAVEGADOR para el uso diario**: la imagen de la 10 h, con
  la red de QEMU y un servidor HTTP en el anfitrión; la página de los
  cuadros (`paginas/dialogos.html`): alert, confirm (Esc e Intro), prompt,
  subir un archivo (leído por la página), `<select>`, el menú del botón
  derecho de un enlace, buscar («2 de 4»), el zoom (110 % y 100 %),
  Ctrl+D (la estrella), Ctrl+B, Ctrl+H, ⌂ y una descarga por HTTP (300.000
  octetos, con su aviso); en los pantallazos, la página atenuada, el cuadro,
  el selector, el menú, lo encontrado en amarillo, la barra de buscar, la
  estrella, el aviso y la página de inicio. Y otro arranque con «sinred»
  (el grub.cfg de la imagen cambiado con mtools y vuelto a poner): la
  página de «Sin conexión (hispados.es)». Y que no falte pidfd_open.
- MPOSIX 138, MCRIPTO 104 (en la etapa 7) y la WebCrypto de Ladybird (70 o
  más de 79, en el arranque de la 10 g).

### Las imágenes

- Hispa-64 **0.11.9** (uname: «etapa 10 i (el navegador de cada día)»).
- La de siempre y la **con navegador** (`WEB=1 imagen.sh`), como en la 10 h.
- **Probadas** (QEMU, KVM, 4 procesadores): la de siempre por UEFI (el
  disco) y por la BIOS (el CD), hasta el escritorio; la del navegador por
  UEFI con «el escritorio con el Navegador» y su CD por la BIOS.
- Las capturas para la web (QEMU, 1280 x 800, con la red de QEMU):
  https://hispados.es/, https://github.com/ y una búsqueda de «ñandú».

### Cómo se ha probado

- **La batería entera: 145 de 145** (eran 143: la WebCrypto de Ladybird y
  la del navegador de cada día), en 81 minutos, en el servidor con KVM.

### Qué hace

| Archivo | Qué |
|---|---|
| `objet64.cas`, `procesos.cas`, `sistema.cas`, `hispa64.cas` | pidfd (`F_PIDFD`, el hilo «pidfd», 434 y 424); 0.11.9 |
| `teclas64.cas`, `programas/ventanas/ventanas.c` | Ctrl con las teclas que no son letras; los menús emergentes con el teclado |
| `programas/ladybird/hispa64/navegador/` | los cuadros, los menús, buscar, el zoom, los marcadores, el historial, la página de inicio, las descargas |
| `programas/ladybird/hispa64/plantillas/` | la página de «Sin conexión» y la de las carpetas, en español |
| `programas/ladybird/hispa64/webcripto/`, `sinopenssl.c` | la WebCrypto sobre BearSSL y monocypher |
| `programas/ladybird/mcripto.c`, `mwebcripto.c`, `mweb.c`, `hazweb.sh` | MCRIPTO y `MWEB --cripto`; las plantillas en /tmp/web |
| `programas/ladybird/hispa64/paginas/dialogos.html` | la página de prueba de los cuadros |
| `programas/musl/mposix.c`, `programas/teclas.py`, `pruebas.sh` | las pruebas de pidfd; {ctrl-mas}...; la prueba del navegador de cada día |
| `terceros/bearssl/src64w/`, `terceros/ladybird/Tests/LibWeb/` | lo que faltaba de BearSSL; las pruebas de la WebCrypto de Ladybird |

### Lo que queda (y más adelante)

- Ed448, X448, ML-DSA y ML-KEM (con PQClean, CC0, se podrían).
- Los textos de Ladybird que pinta LibWeb en inglés (el botón «Select
  file...» de `<input type=file>`, la tabla de las carpetas): habría que
  cambiar Ladybird o poner una capa.
- La casa en el disco (las descargas, los marcadores y el historial están en
  /tmp/web/casa, en la memoria: se pierden al apagar) cuando haya usuarios y
  una carpeta de verdad.
- Los permisos de las páginas (notificaciones, ubicación: aún «no»), el
  color y la fecha (aún cerrados), arrastrar las pestañas, la rueda del
  touchpad con precisión, las teclas al soltarlas.
- Lo de la sección 24: DNSSEC, vídeo y sonido, WebGL, test262 entero.

## 27. La etapa 11 a, hecha (28/11/2026): la casa en el disco, la batería, la tapa, el brillo, suspender e imprimir

### Las decisiones

- **Por qué la 11 a**: para usar Hispa-64 de verdad en un portátil hacía
  falta guardar en el disco (la casa del navegador y de la oficina estaba en
  /tmp, en la memoria), ver la batería y no quedarse sin ella a medias,
  cerrar la tapa y suspender, e imprimir.
- **La casa, FAT32 con diario** (no un sistema de archivos nuevo): la
  partición CASA del disco del que se arranca (la memoria USB, el SATA o el
  NVMe: el que tiene /boot/HISPA64.BIN) se lee también desde Windows y
  Linux. El diario va **en sus sectores reservados** (16 MB, del 64 al
  32.831; la marca de Casa64 en el 32), que nadie más toca. Solo esa
  partición se da por escribible (`deja_escribir_parte`): lo demás del disco
  sigue de solo leer, como siempre.
- **El diario está en la caché de bloques** (Discos64), no en Fat64: todo lo
  que se escribe en la casa (la FAT, las carpetas, los datos y el FSInfo)
  queda en la caché marcado «del diario» y solo lo escribe la confirmación:
  el descriptor (los números de los bloques y el CRC32 de cada uno), los
  bloques, la confirmación (con el CRC del descriptor), **una sola orden de
  vaciar la caché del disco**; después, cada bloque a su sitio y otra orden
  de vaciar. Si el corte llega antes de acabar la confirmación, algún CRC no
  casa y no se repite nada; si llega después, al montar se repite entera
  (repetirla otra vez no cambia nada). Al apagar bien, el descriptor se
  borra.
- **Se confirma entre dos operaciones del VFS** (con su mutex tomado): fsync
  y sync, el hilo «casa» cada 5 s, y Nodos64.abre_vfs cuando lo sucio llega
  a la mitad de lo que cabe (o a la cuarta parte de la caché). Lo grande se
  escribe a trozos de 1 MB (cada trozo, una escritura entera). Así lo
  confirmado es siempre un estado de después de una operación: un archivo
  puede quedar más corto, pero la FAT nunca a medias.
- **Y, por si acaso, comprobar**: la marca dice «en uso» mientras está
  montada; si al arrancar sigue así, no se apagó bien y Fat64.fat_comprueba
  mira todo (las cadenas rotas o cruzadas, los tamaños, las carpetas que
  empiezan mal, los cúmulos perdidos, los libres) y lo arregla, como
  fsck.fat.
- **HOME=/casa** para todos los programas (Procesos): la oficina, el
  navegador (Descargas, Documentos, `.config/navegador`) e IMPRIMIR lo usan
  (la rama «imprimir»: ver abajo). Sin casa, como antes (HOME=/).
- **La batería, la tapa y el brillo**, en ACPICA (acpi/hispa64/servicio.c):
  la tapa (PNP0C0D, su `_LID` y los Notify 80h), las teclas del brillo (los
  Notify 86h, 85h y 87h al dispositivo de `_BCM`: el núcleo sube o baja un
  10 %), `\_S3`. Acpica64 decide: sin el cable, al 10 % el aviso y al 3 %
  **se apaga en orden** (como el botón: los discos y la casa cerrados bien,
  `\_S5`). El escritorio lo ve en **/dev/energia** (una línea «clave=valor»;
  y se le escribe «brillo=NN», «suspender» o «apagar»).
- **Suspender (S3)**, sin firmware de por medio para los aparatos: los
  demás procesadores se «congelan» en un aviso (V_S3) guardando lo suyo
  (los registros, CR3, FS, KERNEL_GS, el RSP0 de su TSS y la coma flotante
  con xsave); el 0 guarda lo que pierde el equipo (los IOAPIC, la
  configuración PCI con MSI y la entrada 0 de MSI-X, los MTRR, el reloj) y
  escribe SLP_TYP | SLP_EN. El vector de despertar de la FACS es **el
  trampolín de Smp64** (de 16 a 64 bits): al volver, vuelve_bsp pone lo del
  procesador y salta adonde se quedó; luego todo lo de antes, `_WAK(3)`, los
  aparatos (la pantalla de Bochs en su modo, NVMe y AHCI con sus colas en
  las mismas páginas, el xHCI reiniciado —lo enchufado lo vuelve a ver el
  vigía como si se enchufara otra vez—, la Intel) y los demás procesadores
  (INIT-SIPI con vuelve_ap). El monótono no cuenta lo dormido (como Linux);
  la hora real suma lo dormido, del CMOS.
- **Imprimir** (lo hizo una rama aparte, en sus commits): IMPRIMIR (IPP/1.1
  sin CUPS: PDF tal cual, o PWG raster pintado por Hispa-PDF; ipps:// con
  BearSSL), la orden PDF, «Imprimir» en Pluma, Cuentas y el Navegador (a
  PDF o a la impresora de red).

### Qué hace

Hispa-64 0.11.10 (uname: «etapa 11 a (la casa, la batería y suspender)»).

| Archivo | Qué |
|---|---|
| `discos64.cas` | el diario (descriptor, confirmación, CRC32 con tabla, repetir al montar, cerrar); las particiones de escribir solas |
| `casa64.cas` (nuevo) | la casa: buscarla, la marca, montar /casa, repetir, comprobar, el hilo «casa», cerrar al apagar |
| `fat64.cas` | `fat_comprueba` (como fsck.fat) y `fat_relee_info` |
| `vfs64.cas`, `nodos64.cas`, `procesos.cas` | la confirmación entre operaciones, la escritura a trozos en la casa; HOME=/casa |
| `imagen.sh`, `programas/hazcasa.py` | la partición CASA (512 MB la imagen, 1,75 GB la del navegador), la marca; `--mira` y `--estropea` para las pruebas |
| `programas/musl/mcasa.c`, `menergia.c` | MCASA (y la prueba del corte: escribe, comprueba) y MENERGIA |
| `acpica64.cas`, `acpi/hispa64/servicio.c`, `hispa64.h` | la política de la batería, la tapa, las teclas del brillo, `_PTS(3)` y `_WAK(3)` |
| `disp64.cas` | /dev/energia |
| `suspende64.cas` (nuevo), `smp64.cas`, `apic64.cas`, `reloj64.cas`, `pci64.cas`, `pant64.cas` | suspender y volver |
| `nvme64.cas`, `ahci64.cas`, `xhci64.cas`, `usbvigia.cas`, `intel64.cas` | cada uno, otra vez después de S3 |
| `programas/ventanas/ventanas.c` | la batería en la barra, el aviso, el brillo, «Suspender el equipo» en el menú Inicio |
| `tests/acpi/haz_tapa.py`, `tapa-qemu.aml` | la tapa de mentira y los Notify del brillo |

### Las imágenes

- Hispa-64 **0.11.10**. La de siempre (512 MB: la casa, unos 374 MB) y la
  **con navegador** (1,75 GB: la casa, unos 634 MB); en VirtualBox, el .vdi
  no crece por lo vacío.
- **Probadas** (QEMU, KVM, 4 procesadores): la de siempre por UEFI (el
  disco, con /casa) y por la BIOS (el CD, sin casa), hasta el escritorio;
  la del navegador igual, y por UEFI «el escritorio con el Navegador»
  («NAVEGADOR: la casa, /casa (en el disco)», https://hispados.es/).
- En `Pendientes/VirtualBox/Hispa-64-etapa-11a/` (la 10 i, quitada) y la
  del navegador como memoria USB en `ASUS-GL553V` y `ThinkPad-E14`
  `/Hispa-64-primer-arranque/`, con lo que hay que mirar de la batería, la
  tapa y el brillo.

### Cómo se ha probado

- **La batería entera: 156 de 157** (eran 145: la casa, el corte de luz en
  sus dos momentos y a medias, la casa estropeada, la casa por UEFI,
  ACPICA con la tapa y las teclas del brillo, la batería baja, /dev/energia,
  S3 por UEFI con KVM, e imprimir), en el servidor con KVM. La que no: una
  vez, MRELOJ con «reloj=hpet» y KVM en «pc» con un procesador («4 hilos a
  la vez: ninguna lectura hacia atrás»); repetido tres veces aparte, bien
  las tres (intermitente, de antes: no toca nada de la 11 a). En la vuelta
  de antes, 155 de 157 (las dos que no, arregladas: la oficina en el
  escritorio con la casa, y xrstor de S3 por UEFI).
- **La casa**: MCASA; el corte (QEMU matado con kill -9 a mitad de MCASA
  escribe; «prueba=cortediario1», con el diario escrito sin la
  confirmación, y «2», confirmado sin poner en su sitio); al arrancar
  otra vez, lo del diario repetido (o no, en el 1), la comprobación y MCASA
  comprueba (lo guardado con fsync, entero; nada mal); hazcasa.py
  --estropea (3 cúmulos perdidos y un tamaño de más), arreglado; fsck.fat
  sin nada que decir después de cada una; y por UEFI la imagen: /casa es
  sata0p3.
- **La batería, la tapa y el brillo**: con tests/acpi/tapa-qemu.aml (nuevo)
  y los de antes, en «pc» y q35: Fn y subir (90 %), dos veces bajar (70 %),
  la tapa cerrada y abierta; la batería al 9 % (el aviso) y al 2 % (se
  apaga en orden; QEMU acaba con 0); MENERGIA.
- **S3**: por UEFI (OVMF), KVM, q35 con `ICH9-LPC.disable_s3=0`, 4
  procesadores, SATA con la casa, teclado y tableta USB: dormido,
  despertado con system_wakeup, y de vuelta un hilo en cada procesador, el
  disco de la casa escrito y leído, el USB enumerado otra vez, la pantalla
  con su modo (QEMU da el pantallazo de 640x480, con la letra), todo en
  orden y la casa cerrada bien. Por multiboot (SeaBIOS) también con NVMe.

### Lo que queda (y más adelante)

- **Suspender desde una memoria USB**: hoy no se ofrece (la memoria, al
  volver, se enumera como nueva y la casa se quedaría sin disco). Haría
  falta volver a atar la memoria enumerada otra vez a su disco de antes (por
  su número de serie) o el «Save/Restore State» del xHCI (CSS/CRS), que en
  un equipo de verdad conserva lo enchufado. Con Hispa-64 instalado en el
  disco (etapa 12) ya se puede.
- **La pantalla de verdad al volver de S3**: solo se pone otra vez la de
  Bochs (QEMU, VBoxVGA). En un portátil con gráfica Intel, sin su driver,
  puede volver negra (la GOP no se vuelve a encender sola).
- **La red al volver**: solo la Intel (e1000, e1000e, I219); la Realtek, la
  virtio y la USB, no (siguen sin red hasta reiniciar). Y el sonido (HD
  Audio) no se pone otra vez.
- **Hibernar** (S4: la memoria al disco): no.
- **Los GPE** (la SCI por ACPICA): la tapa y las teclas del brillo llegan
  si el firmware las manda por el controlador embebido (sus `_Qxx`, que se
  miran cada 250 ms); las que llegan por un GPE (algunos ASUS), aún no.
- **La casa más grande**: hoy es la partición de la imagen (unos 370 MB, o
  650 con el navegador); hacerla crecer hasta el final de la memoria USB al
  primer arranque. Y varios usuarios (/usuarios/NOMBRE), con la etapa 12.
- **La multidifusión IPv4** que pide la rama «imprimir» para encontrar las
  impresoras solas (mDNS de verdad): mandar a 224.0.0.0/4 sin ARP (la MAC
  01:00:5e…) e IP_ADD_MEMBERSHIP con IGMP. Hoy `IMPRIMIR -b` va contra una
  dirección de unicast.
- Imprimir: PWG raster desde el navegador sin pasar por PDF, las copias y
  la cara doble, probar con impresoras de verdad.

## 28. Adelgazar el navegador y la mezcla del sonido, hechas (28/11/2026)

(Rama `hispa64-adelgaza`, desde la 0.11.9, en paralelo con la 11 a: para
juntarla después.)

### Las decisiones

- **Por qué**: el CD con el navegador pesaba **538 MB** (564 millones de
  octetos): los seis procesos de Ladybird iban **enlazados estáticos**, cada
  uno con su copia de LibWeb, LibJS, Skia, ICU (con sus 27 MB de datos)...
  (WebContent 133 MB, NAVEGADOR 62, Hub 62, Compositor 54, ImageDecoder 48,
  RequestServer 41), y la imagen llevaba además los programas de prueba
  (test-js-runtime 48 MB, SystemProbe 43, MSKIA, MJS, TestAK, MLIBS...). Y
  /dev/dsp era de uno a la vez: el segundo programa, EBUSY.
- **Bibliotecas compartidas, como Ladybird en Linux**: `BUILD_SHARED_LIBS`
  (su CMake ya lo sabe hacer: `liblagom-*.so.0`, con su visibilidad escondida
  y sus `X_API`, `-fno-semantic-interposition` y
  `-Bsymbolic-non-weak-functions`), y las de terceros **todas en una**,
  `libh64terceros.so` (Skia con `SKIA_DLL`, como la de vcpkg con
  `is_component_build`; ICU con sus datos; FreeType, HarfBuzz, libjpeg,
  libpng, libwebp, libavif, dav1d, woff2, brotli, curl, BearSSL, libpsl,
  zstd, zlib, sqlite, simdjson, simdutf, zmij, mimalloc y lo de libh64capa:
  la pila, lo de OpenSSL, D-Bus y EGL, la WebCrypto). Los programas, PIE
  dinámicos con ld-musl. Una sola biblioteca de terceros: una tabla de
  símbolos que mirar y un mmap; con `-Bsymbolic-functions`, lo de dentro se
  llama sin la PLT. Descartado: un solo programa con todo («multicall», como
  busybox): más pequeño aún, pero no es lo que se pedía y cada servicio de
  Ladybird se busca por su nombre.
- **-fPIC en las de terceros** (hazlibs.sh, hazimg.sh, hazcxx.sh, hazskia.sh,
  hazcurl.sh): con el `--enable-default-pie` del cruzado los objetos eran
  PIE, y los PIE se llevan bien en una biblioteca compartida salvo con los
  datos de otra (`stderr`, `tzname`: R_X86_64_PC32, «recompile with -fPIC»).
  hazimg.sh ya no esconde los símbolos (LibGfx llama a libjpeg y a libwebp
  desde otra biblioteca). En los programas estáticos de prueba no cambia
  nada. Se rehacen solos (las marcas `.pic` y `.opciones`).
- **Sin LTO**: el cruzado es `--disable-lto --disable-plugin`.
- **El núcleo no cambia para esto**: ld-musl ya cargaba libstdc++.so.6, y
  mmap de un archivo de la unidad en memoria ya presta sus páginas sin
  copiarlas (etapa 10 f): las seis copias de LibWeb son ahora una, de verdad,
  en la memoria también (lo que se escribe al relocalizar, la copia al
  escribir de cada uno).
- **La imagen del usuario, sin pruebas**: `WEB=1 imagen.sh` deja solo lo del
  escritorio, la red, el navegador y sus bibliotecas; `WEB=1 BATERIA=1`, con
  todo. La partición EFI, de lo que pidan los programas más 40 MB (antes,
  1.100 MB fijos).
- **La mezcla en el núcleo** (Hda64), no en un servicio: /dev/dsp ya era
  del núcleo (OSS, como Linux) y así cada programa sigue escribiendo en su
  /dev/dsp sin saber de los demás; SONIDO.BIN de Hispa-Pentium es el modelo
  (las voces, cada una con su frecuencia y su volumen).

### Las cifras

- **El CD con el navegador: de 564.049.920 octetos (538 MiB) a 79.159.296
  (75,5 MiB)**, 7 veces menos; el .vdi, de 559 MB a 71 MB. Los programas de
  la unidad: de 523 MiB (76 archivos) a 210 MiB sin comprimir (65 archivos)
  y 60,7 MiB comprimidos con xz.
- Por archivo (MiB; antes, estáticos; después, sin comprimir y con xz):

| Archivo | Antes | Después | Con xz |
|---|---:|---:|---:|
| WebContent | 126,2 | 1,6 | 0,44 |
| NAVEGADOR | 59,0 | 2,2 | 0,47 |
| Hub | 58,9 | 2,1 | 0,35 |
| Compositor | 51,7 | 7,3 | 2,2 |
| ImageDecoder | 45,6 | 0,1 | — |
| RequestServer | 39,5 | 0,6 | 0,2 |
| SystemProbe | 41,3 | 0,03 | — |
| liblagom-web.so.0 (LibWeb y LibJS) | — | 83,7 | 21,3 |
| libh64terceros.so (Skia, ICU con sus datos, curl...) | — | 47,6 | 14,0 |
| las otras 33 liblagom-*.so.0 | — | 52,4 | 15,2 |
| test-js-runtime, MSKIA, MJS, TestAK, MLIBS, MICU, icudt78l.dat, MTEXTO, MIPC, MIMG, MCANDADOS, MCXX... (las pruebas) | 129 | (en la de la batería) | — |

- **Cómo**: las bibliotecas compartidas (538 → ~210 MiB) y la imagen sin las
  pruebas; y **los módulos de más de 256 KB comprimidos con xz**
  (`imagen.sh`, NOMBRE.xz: GRUB los abre al cargarlos, con xzio, y el núcleo
  los recibe tal cual, con su nombre): sin comprimir el CD saldría de unos
  215 MB.
- **El arranque, más rápido** (QEMU, KVM, 4 procesadores, UEFI, el disco;
  tres veces cada uno; el mismo núcleo; desde que VENTANAS arranca NAVEGADOR):
  - antes (estáticos): la ventana a los 0,81 a 1,61 s; la página
    (`ventana.html`) cargada a los **3,52 a 4,88 s** (4,18 de media); el
    firmware y GRUB, **40 a 44 s** (leer 523 MB);
  - después, la primera vez (sin -Bsymbolic-functions): 4,52 a 5,76 s (5,13):
    un segundo más lento. **La causa: las relocalizaciones con símbolo**: Ladybird
    pide `-Bsymbolic-non-weak-functions`, que es de lld; el ld de GNU 2.44 no
    lo sabe y CMake lo dejaba sin poner: 110.431 relocalizaciones con símbolo
    (R_X86_64_64, GLOB_DAT y JUMP_SLOT) que ld-musl buscaba, cada proceso, en
    45 bibliotecas. Con **`-Bsymbolic-functions`** (como Ubuntu en todos sus
    paquetes), 39.628; y libh64terceros, con `-z pack-relative-relocs` (sus
    26.714 RELATIVE, en RELR). No eran las páginas prestadas (las de la unidad
    ya se prestaban sin copiar, también en el mmap de ld-musl) ni la tabla de
    GNU (`--hash-style=gnu`);
  - después: la ventana a los 0,94 a 1,04 s; la página cargada a los **3,08 a
    4,47 s** (3,72 de media): algo antes que con los estáticos; y el firmware y
    GRUB, **19 a 20 s** (la mitad: lee 61 MB en vez de 523, y los
    descomprime).
- **La memoria**: con 1 GB arranca y carga https://hispados.es/ (antes
  hacían falta 3 GB: cada proceso, su copia de todo); se aconsejan 2 GB.
- **El núcleo**: la unidad en memoria, de 128 a 256 archivos y los nombres de
  31 a 63 letras (`liblagom-imagedecoderclient.so.0` tiene 32: ld-musl no la
  encontraba). Su tabla, en marcos de la memoria física (pide), no en los
  datos del núcleo: con los arreglos fijos más grandes (14 KB más en los
  datos), «TCP con pérdidas por 127.0.0.1» (MRED con `red=pierde`) se
  paraba más de 2 s la mitad de las veces (3 de 6; con el núcleo de la 10 i,
  0 de 7, y una vez 3,1 s en total; sin ese cambio, 0 de 5; con la tabla en
  marcos, 0 de 6). No es de la unidad: algo de TCP o de la red que depende
  de dónde caen las variables del núcleo (la mayoría, sin alinear); queda
  para buscarlo (ver «Lo que queda»).

### La mezcla (hda64.cas, disp64.cas)

- Cada /dev/dsp abierto es **una voz** (hasta 8; la novena, EBUSY): 16
  bits, de 8000 a 96000 Hz, mono o estéreo, y su volumen (izquierda y
  derecha, de 0 a 100: `SNDCTL_DSP_SETPLAYVOL` y `GETPLAYVOL`, los de OSS 4).
- La tarjeta va **siempre a 48 kHz en estéreo**; cada voz se pasa a 48 kHz
  interpolando entre dos tramas suyas (la fase en 32.32) y **se suma** en el
  anillo de la tarjeta donde va ella, siempre por delante de por dónde va la
  tarjeta. Las sumas van en 32 bits (128 KB, una por muestra del anillo) y
  en el anillo, la suma **saturada** (de -32.768 a 32.767): da lo mismo el
  orden en que lleguen las voces. Lo ya tocado se pone a cero, en el anillo y
  en las sumas.
- **GETODELAY** de una voz es lo suyo entre la posición de la tarjeta
  (LPIB, leído en ese momento) y lo último suyo, en su formato; **GETOPTR**
  (nuevo), lo ya tocado (y los bloques y dónde va): lo tocado más lo
  pendiente es lo escrito.
- Una voz que se queda sin datos (o que empieza) entra 40 ms por delante de
  la tarjeta; las demás siguen sonando igual.
- Antes, 44,1 kHz cambiaba la tarjeta de frecuencia; ahora la mezcla lo
  pasa a 48 kHz (con 1000 Hz, el nivel sale a 8.984 de 9.000).
- **SONAR** (`programas/musl/sonar.c`): hace sonar un .WAV (PCM de 8 o 16
  bits); y los sonidos del sistema de Hispa-Pentium, INICIO.WAV, APAGAR.WAV,
  AVISO.WAV y ERROR.WAV (`nucleo32/sonido/hazwav.py`), en la unidad
  (`programas/hazsonido.sh`).

### Las pruebas (pruebas.sh)

- **[adelgaza] la mezcla del sonido**: con «mezcla», MMEZCLA
  (`programas/musl/mmezcla.c`, 24 pruebas): 8 a la vez y la novena EBUSY,
  el volumen, 22.050 Hz; este programa (440 Hz, 48 kHz, estéreo, 2 s), un
  hijo (otro proceso: 1000 Hz, 22.050 Hz, mono, al 80 %) y SONAR con
  AVISO.WAV a la vez; GETODELAY baja en 150 ms lo que suenan 150 ms (±20 %:
  sale 29.016 de 29.184) y GETOPTR + GETODELAY = lo escrito; y dos cuadradas
  de 25.000 a la vez. Lo grabado por QEMU lo mira `oyemezcla.py`: el la
  siempre a 9.000, el hijo a 7.200 (el 80 %) y el aviso a la vez que él, sin
  cortes; donde coinciden las cuadradas, 32.767 o -32.768, y nunca la vuelta.
- MSONIDO sigue con sus 15 (el otro a la vez, ahora sí; SPEED de 4000 da
  8000).
- Las del navegador, con las bibliotecas compartidas en la unidad (y
  ld-musl, la libstdc++).
- **La batería entera: 146 de 146** (eran 145: la de la mezcla), en 68
  minutos, en el servidor con KVM. (La primera vuelta, 142: CURL con los
  objetos del PC y lo de TCP con la tabla de la unidad en los datos; ver
  arriba y «Lo que queda».)
- **Las imágenes, probadas** (QEMU, KVM, 4 procesadores, la red de QEMU): la
  del navegador por UEFI (el disco) y su CD por la BIOS, con «el escritorio
  con el Navegador»: https://hispados.es/ en la ventana, a los 37 s de
  encender; con 2 GB y con 1 GB.

### Qué hace

| Archivo | Qué |
|---|---|
| `programas/ladybird/hazweb.sh`, `hispa64/cmake/cadena.cmake`, `check_for_dependencies.cmake` | Ladybird con bibliotecas compartidas (-Bsymbolic-functions); libh64terceros.so (con RELR); las .so que piden los programas, con su SONAME |
| `programas/libs/hazlibs.sh`, `hazimg.sh`, `cxx/hazcxx.sh`, `cxx/hazskia.sh`, `hazcurl.sh` | las de terceros con -fPIC (Skia con SKIA_DLL) |
| `imagen.sh` | la del usuario sin los programas de prueba (BATERIA=1, con ellos); los módulos de más de 256 KB con xz (COMPRIMIR); la partición EFI a la medida |
| `unidad64.cas` | la unidad en memoria: 256 archivos, nombres de hasta 63 letras |
| `hda64.cas`, `disp64.cas` | la mezcla: las voces, GETOPTR, SETPLAYVOL y GETPLAYVOL |
| `prmusl64.cas`, `hispa64.cas` | MMEZCLA con «mezcla»; las voces y las saturadas en el resumen |
| `programas/musl/mmezcla.c`, `sonar.c`, `msonido.c`, `programas/hazsonido.sh`, `hazlos.sh`, `oyemezcla.py`, `pruebas.sh` | la prueba de la mezcla, SONAR y los sonidos del sistema |

### Lo que queda

- Que VENTANAS haga sonar INICIO.WAV, AVISO.WAV y ERROR.WAV (con SONAR):
  ventanas.c lo toca ahora la 11 a; al juntar las ramas.
- El sonido de Ladybird (AudioServer y LibMedia, sin FFmpeg hoy): cuando
  haya FFmpeg o los descodificadores, irá por /dev/dsp como uno más.
- SNDCTL_DSP_RESET deja sonar lo escrito (como SYNC), no lo tira.
- **Lo de TCP que depende de dónde caen las variables** (arriba, «El
  núcleo»): con `red=pierde`, a veces un hueco de 2 a 8 s (el plazo de
  reintento, doblado); con la 10 i también se vio uno de 3,1 s. Buscarlo con
  las variables alineadas a 8 (ccastel.py las pone seguidas: 900 de 1.140
  sin alinear) o con una traza del plazo de MRED.
- **No mezclar los objetos del PC con los del servidor**: los de
  `curl-obj/src` traídos del PC hacían un CURL que se paraba al arrancar
  (tool_read_cb desde config2setopts): las bibliotecas sí (libh64terceros.so
  se hace entera en el PC), pero CURL y MCURL se hacen en cada sitio con lo
  suyo.

## 29. La etapa 12, hecha (28/11/2026): instalar en el disco y actualizar

(Con la rama `hispa64-adelgaza` ya juntada: sección 28. Las imágenes de la
etapa 12 son las adelgazadas: con el navegador, la del usuario —sin los
programas de prueba— y los módulos grandes en xz.)

### Las decisiones

- **Instalar es copiar lo que ya está en marcha**: el núcleo, GRUB y los
  programas no se leen de la memoria USB ni del CD (Hispa-64 no lee
  ISO9660), sino de la unidad en memoria —los módulos que ha cargado GRUB— y
  de un módulo más, **HISPA64.INS** (un tar: el núcleo, HISPA64.SIM, el GRUB
  de UEFI y el `boot.img`/`core.img` de la BIOS; `programas/instalar/hazins.sh`,
  desde `imagen.sh`). Así se instala igual desde la memoria, el CD o lo que
  sea, y lo instalado es exactamente lo que se ha probado al arrancar.
- **El disco**: vacío (o borrado entero), **GPT** con cuatro: la de arranque
  de la BIOS (1 MB, el `core.img`), la **EFI** (100 MB, FAT32:
  `\EFI\HISPA64\GRUBX64.EFI` y, solo en un disco de Hispa-64,
  `\EFI\BOOT\BOOTX64.EFI`), la **del sistema** («HISPA64», FAT32: las dos
  copias, los paquetes, `grub.cfg` y `grubenv`; 1 GB como poco, cuatro veces
  el sistema y 256 MB) y **la casa** («CASA», FAT32 con el diario de Casa64:
  el resto). Arranca por UEFI y por la BIOS. **Junto a Windows**, solo en el
  espacio libre que ya tiene el disco (no se redimensiona nada): en GPT, la
  del sistema y la casa nuevas y GRUB en la EFI de Windows, al lado de
  `\EFI\Microsoft`; en **MBR** (los Windows de antes, por la BIOS), dos
  primarias nuevas y GRUB en la MBR —con la tabla y la firma del disco de
  siempre— y detrás de ella (el hueco hasta la primera partición). Las
  entradas de la tabla de Windows se vuelven a escribir **tal cual**, octeto
  a octeto (sus atributos, sus nombres).
- **El núcleo guarda lo de Windows**, no solo el programa: la **llamada 600**
  (`hispa_instala`, Instala64) abre el disco «entero» o «solo lo libre», y en
  «solo lo libre» no deja escribir **ningún sector de las particiones que
  tenía** al abrirlo (cada escritura se mira); después de leer otra vez la
  tabla, comprueba que siguen todas, iguales; la EFI de Windows solo se deja
  escribir si se pide (y si es la EFI). No se abre el disco del arranque (el
  de la casa, el del sistema en marcha o uno con `/boot/HISPA64.BIN`) ni uno
  con archivos abiertos. Las particiones nuevas se montan sin reiniciar
  (`Discos64.relee_tabla`: las de antes, muertas; `Vfs64.remonta_disco`), y
  los archivos se copian con el VFS de siempre (el FAT32 de Fat64); los
  FAT32 nuevos los hace INSTALAR a pelo (como `mkfs.fat`).
- **La entrada del firmware**, con los servicios de UEFI que siguen después
  de arrancar: GRUB da la tabla del sistema (la etiqueta 12 de multiboot2) y
  el mapa de UEFI (la 17); Instala64 pone lo «de tiempo de ejecución» en su
  sitio (la identidad) en un espacio de direcciones propio y llama a
  GetVariable y SetVariable en modo físico (GRUB no llama a
  SetVirtualAddressMap), con la llamada de Microsoft (RCX, RDX, R8, R9 y el
  quinto en la pila, 32 octetos de sombra), las interrupciones quitadas y el
  FPU guardado. INSTALAR escribe `Boot####` («Hispa-64»: HD() con el GUID de
  la partición EFI y File(`\EFI\HISPA64\GRUBX64.EFI`)) y la pone **primera
  en BootOrder**; si ya había una «Hispa-64», la misma. Solo se dejan
  escribir `Boot####`, `BootOrder` y `BootNext`.
- **GRUB encuentra el sistema** sin depender del orden de los discos: el de
  UEFI lee su `grub.cfg` corto de `\EFI\HISPA64` (que busca la partición del
  sistema por el número de serie de su FAT32); el de la BIOS lleva dentro
  `search --file --hint ${root}, /HISPA64.ID` (la partición con ese archivo,
  primero en el disco del que arranca). El núcleo, con `sistema=ID` en la
  línea, monta esa partición como **/sistema** (de escribir) y usa la casa de
  su disco.
- **Actualizar es escribir la otra copia** (`/boot/A` y `/boot/B`, cada una
  con su núcleo, HISPA64.SIM, sus programas y su `modulos.cfg`) y probarla
  **una vez**: el `grubenv` dice `actual`, `nueva` y `probar`. GRUB, con
  `probar=1`, pone `probar=2` (save_env, en su sitio) y arranca la nueva con
  «probando»; el núcleo, a los **15 s en marcha**, escribe el grubenv con
  `actual=` la nueva. Si no llega (no arranca, se para, se reinicia), GRUB
  encuentra `probar=2`: vuelve **solo** a la de antes, con `vuelta=` (el
  núcleo y ACTUALIZAR lo dicen). La copia en marcha no se toca nunca.
- **El catálogo, firmado como en Hispa-Pentium**: CATALOGO.TXT y
  CATALOGO.FIR (Ed25519, con monocypher; la clave pública de la familia, la
  de `castel/nucleo32/clave.cas`: las pruebas miran que sea la misma),
  `serie=` que no puede bajar (contra la vuelta atrás: `/sistema/ACTUALIZA.SER`),
  y en él el tamaño y la SHA-256 de cada archivo. Lo bajado va a
  `/sistema/descargas/ARCHIVO.PAR` con `ARCHIVO.PAI` (la dirección, la ETag,
  Last-Modified): la vez siguiente sigue donde se cortó (**Range** con
  **If-Range**; si el servidor lo manda entero porque ha cambiado, desde el
  principio); 5 intentos; 30 s sin datos, se corta. El sistema nuevo (un
  tar con SUMAS.TXT) se escribe en la otra copia, se lee otra vez y se
  compara archivo a archivo; mientras, `/sistema/ACTUALIZANDO`: si se va la
  luz, al arrancar se comprueba /sistema (Fat64.fat_comprueba) y sigue la
  de antes.
- **Los paquetes** (por ahora, programas que se añaden a la unidad): un tar
  con INFO.TXT y `prog/...` en `/sistema/paquetes/NOMBRE`; GRUB los carga
  con los demás (`/paquetes/modulos.cfg`). Se instalan, se quitan y se
  actualizan con ACTUALIZAR.
- **La casa crece**: en la imagen, sus FAT se hacen para 32 GB
  (`hazcasa.py --formatea`); al montarla, si es la última partición de una
  memoria USB y detrás hay sitio, la partición llega hasta el final (la GPT
  de delante y su copia al final, con sus CRC) y el FAT32 hasta llenar la
  partición (solo el número de sectores y los libres del FSInfo: las
  entradas nuevas de la FAT ya están a cero, y se mira). En un disco fijo,
  el FAT32 hasta llenar su partición. Más de 32 GB en la memoria: se queda
  en 32 GB (lo que caben en sus FAT).
- **Suspender** ya se ofrece con la casa en el disco instalado (desde la
  memoria USB, no: sección 27).

### Qué hace

Hispa-64 **0.12.0** (uname: «etapa 12 (instalar y actualizar)»).

| Archivo | Qué |
|---|---|
| `instala64.cas` (nuevo) | la llamada 600 (los discos, leer, abrir, escribir con la guarda de lo de antes, leer la tabla otra vez, la EFI de escribir, las variables de UEFI, el estado), los servicios de UEFI en modo físico, `/sistema` y la copia a prueba |
| `discos64.cas` | las particiones muertas, `relee_tabla`, `es_instala`, `gpt_agranda` |
| `vfs64.cas`, `nodos64.cas` | `remonta_disco` (montar las particiones nuevas); 32 montajes (eran 16) |
| `casa64.cas` | la casa del disco del sistema instalado; la casa crece |
| `hispa64.cas`, `sistema.cas` | las etiquetas 12 y 17 de multiboot2, `sistema=`, `ranura=`, `probando`, `vuelta=`; la llamada 600; 0.12.0 |
| `programas/instalar/instalar.c` (nuevo) | INSTALAR |
| `programas/instalar/actualizar.c` (nuevo) | ACTUALIZAR (libcurl con BearSSL, monocypher) |
| `programas/instalar/disco.c`, `disco.h` | lo común: la llamada 600, GPT y MBR, el FAT32 a pelo, el tar, el grubenv, `Boot####` y BootOrder |
| `programas/instalar/ui.c`, `ui.h` | lo que se ve: en texto (el intérprete) o en una ventana (el escritorio), lo mismo |
| `programas/instalar/hazins.sh`, `hazinstalar.sh` | HISPA64.INS; INSTALAR y ACTUALIZAR (desde `hazventanas.sh`; `CLAVE_PRUEBA=` para las pruebas) |
| `programas/instalar/catalogo64.py` | el sistema (.H64), los paquetes (.H64P), el catálogo y su firma |
| `programas/instalar/servidor.py` | el servidor de prueba (Range, If-Range, ETag; la descarga cortada) |
| `programas/ventanas/ventanas.c` | «Instalar…» o «Actualizar…» en la cabecera del menú Inicio; el nombre del primer usuario |
| `imagen.sh`, `programas/hazcasa.py` | HISPA64.INS en la unidad; la casa con sus FAT para 32 GB (`--formatea`) |

**Las órdenes**:

    INSTALAR                     pregunta: el disco, qué hacer, «BORRAR» o
                                 «INSTALAR» escrito, el nombre del usuario
    INSTALAR --lista             los discos y lo que tienen
    INSTALAR --disco sata1 --modo todo|libre --confirma BORRAR|INSTALAR [--usuario N]
    ACTUALIZAR                   mira el catálogo y actualiza el sistema y los paquetes
    ACTUALIZAR estado | lista | instala NOMBRE | quita NOMBRE
    ACTUALIZAR --desde URL --si  (otro servidor; sin preguntar)

Desde el escritorio: Inicio › «Instalar…» (arrancado de la memoria o el CD)
o «Actualizar…» (instalado). [h64-aviso-actualizar] Además, con Hispa-64 instalado, el vigía
de ACTUALIZAR mira cada día si hay algo nuevo y lo aconseja con un aviso
(sección 77). Lo de cada equipo, en `/boot/grub/local.cfg` de
la partición del sistema (`timeout`, `default`, `local_args`: lo que se
añade a la línea del núcleo).

### Lo que hay que publicar (actualiza.hispados.es/64/)

Nada está publicado: el servidor no se ha tocado. Para publicar una versión,
en el VPS, con la clave privada de la familia (la de hpq.py; no está en el
repositorio):

    I=castel/nucleo64/programas/instalar
    mkdir -p /ruta/de/actualiza/64
    python3 $I/catalogo64.py sistema /ruta/de/actualiza/64/SISTEMA-0.12.0.H64 0.12.0 \
        SALIDA/HISPA64.BIN SALIDA/HISPA64.SIM SALIDA/prog     # (de imagen.sh SALIDA)
    python3 $I/catalogo64.py catalogo /ruta/de/actualiza/64
    python3 $I/catalogo64.py firma /ruta/de/actualiza/64 /root/.claude/Secretos/hispa-pentium-firma.key
    python3 $I/catalogo64.py comprueba /ruta/de/actualiza/64 castel/nucleo32/clave.cas

y servir esa carpeta como `https://actualiza.hispados.es/64/` (que acepte
Range: nginx lo hace solo con los archivos). Los paquetes:
`catalogo64.py paquete SALIDA.H64P NOMBRE VERSIÓN "DESCRIPCIÓN" ARCHIVO...`
y otra vez `catalogo` y `firma`.

### Las imágenes

En `Pendientes/VirtualBox/Hispa-64-etapa-12/` (la 11 a, quitada), con su
LEEME.TXT (cómo instalarlo en VirtualBox en un segundo disco vacío), y la del
navegador como memoria USB en `ASUS-GL553V` y `ThinkPad-E14`
`/Hispa-64-primer-arranque/` (el LEEME dice que **no** se instale todavía en
esos portátiles).

### Cómo se ha probado

- **La batería entera: 171 de 171** (eran 157 en la 11 a y 146 en la
  adelgaza; juntas, y 13 nuevas de la etapa 12), en el servidor con KVM.
  Las de la etapa 12 (al final de pruebas.sh):
  - la clave de ACTUALIZAR es la de `clave.cas`; HISPA64.INS;
  - INSTALAR en el intérprete con las teclas, en un **NVMe vacío** de 4 GB:
    «borrar» mal escrito no toca nada; con «BORRAR», las cuatro
    particiones, fsck.fat sin quejas, el núcleo y los programas, el
    grubenv, GRUB y la casa con «nombre=Ana»; **arranca solo** por UEFI
    (OVMF, con unas variables nuevas: `\EFI\BOOT`) y por la **BIOS**
    (SeaBIOS), con la casa en el disco y «Suspender: se puede»;
  - **desde el escritorio de la memoria USB** (UEFI; «Instalar…» con el
    ratón, la ventana con las teclas), junto a un **Windows de mentira en
    GPT** (EFI, reservada, NTFS, recuperación): las cuatro de Windows y
    sus entradas de la tabla, iguales octeto a octeto; `\EFI\Microsoft` y
    `\EFI\BOOT` sin tocar; la entrada `Boot0003` «Hispa-64», primera; **sin
    la memoria**, arranca Hispa-64 (no el «Windows» de `\EFI\BOOT`) con
    «Windows» en el menú;
  - junto a un **Windows en MBR**, por la BIOS: lo de Windows, la firma del
    disco y sus entradas, iguales; arranca solo;
  - **ACTUALIZAR**: un catálogo con la firma mala y otro de una serie vieja,
    rechazados; la descarga **cortada al 40 %** sigue con Range e If-Range
    (206); la copia B, escrita y comprobada (SUMAS.TXT); un paquete;
    al reiniciar, la B a prueba y a los 15 s la de cada día;
  - un **corte de luz** a mitad de escribir la otra copia (QEMU matado con
    kill -9): al arrancar, /sistema comprobado y la de antes en marcha;
    ACTUALIZAR otra vez, bien; fsck.fat, bien;
  - un **núcleo que no arranca** (un triple fallo): GRUB lo prueba una vez y
    **vuelve solo** a la copia de antes (`vuelta=B`);
  - **la casa crece** hasta llenar una memoria USB de 2 GB (la GPT, bien
    con sgdisk -v) y, en un disco fijo, hasta llenar su partición.
- Al juntar la adelgaza: el Navegador de `build/web-obj/sal` se ha hecho
  otra vez en el PC de Albinyana con las fuentes de la 11 a (el «Imprimir…»
  y el menú de 12 opciones, que la adelgaza no tenía: salía de la 10 i).

### Lo que queda (y más adelante)

- **Las cuentas**: varios usuarios (`/usuarios/NOMBRE`, con su contraseña);
  hoy, el primer usuario es solo su nombre en la casa.
- **Redimensionar** Windows (encoger su NTFS) para hacer sitio: no se hace a
  propósito; hay que dejar el espacio libre desde Windows (Administración de
  discos, «Reducir volumen»).
- **Secure Boot**: GRUB no va firmado (etapa 13); hay que quitarlo (o la imagen firmada de la sección 32).
- La entrada del firmware en un equipo que no deje escribir sus variables:
  INSTALAR lo dice (y en un disco solo de Hispa-64 arranca igual por
  `\EFI\BOOT`).
- Los paquetes, solo programas de la unidad (sin dependencias entre ellos).
- La casa de más de 32 GB en una memoria USB (FAT más grandes en la imagen,
  o moverlas al crecer).

## 30. La etapa 13, el Wi-Fi (28/11/2026)

(La etapa 13 de la tabla era «opcional: cargador propio y Secure Boot»; la de
ahora junta el Wi-Fi —que iba «en paralelo» desde la 9—, las cuentas de
varios usuarios —lo que quedaba de la 12— y Secure Boot sin shim. Esta
sección es la del Wi-Fi; los usuarios, la 31; Secure Boot, la 32.)

### Las decisiones

- **El Wi-Fi de Hispa-Pentium, el mismo, en un programa**: el núcleo no
  lleva nada de 802.11. WIFID (`programas/wifi/servicio64.c`) es el WIFI.BIN
  de Hispa-Pentium (`castel/nucleo32/wifi/servicio.c`) escrito otra vez para
  Hispa-64, con **los mismos fuentes de `wifi/`**: la gestión 802.11 y el
  suplicante de WPA2 (`w80211.c`, `wpa.c`: el acuerdo de 4 pasos, las
  renovaciones de las claves, CCMP), el controlador propio de las **Intel
  7265/3165** (`radio_iwl.c`, como iwlwifi/MVM, con el firmware de Intel), las
  **Atheros AR9285** (ath9k de Linux, ISC) y las **Broadcom BCM43224/4313**
  (brcmsmac y bcma de Linux 5.10, ISC y GPL-2.0), compilados para 64 bits
  (`-DHL_H64`: la configuración PCI por el núcleo, el tiempo con
  `clock_gettime`, el registro en UTF-8; `BITS_PER_LONG` y `GENMASK` de 64
  bits en `hispa_linux.h`; `wifi/` y `tests/wifi/` traídos de la rama
  `pentium-0814`). Es un ELF64 estático **sin biblioteca** (el núcleo Wi-Fi
  trae sus `memcpy`, `snprintf`...), con las llamadas de Linux a pelo
  (`h64sis.h`). Un fallo en un controlador de Linux para el servicio, no el
  sistema.
- **Lo que el servicio necesita del núcleo, la llamada 610** (`wlan64.cas`,
  `hispa_wifi`), y nada más: apuntarse como el servicio (uno; desde la 31,
  solo el administrador); leer la configuración PCI (de los buses que se
  ven) y escribir la del aparato **tomado**; tomarlo (memoria y «bus
  master», sin INTx: se mira por sondeo, como en Pentium); **ver sus
  registros, solo los de sus BAR** (sin caché: `PCD`/`PWT`); y **un bloque
  de 4 MB de memoria física seguida por debajo de 4 GB**, alineado a 64 KB,
  para el montón del controlador (los anillos de DMA, los paquetes, el
  firmware): la física de cualquier cosa del montón es una suma, como en
  Pentium. El bloque se queda en el núcleo (`PRESTADA`: no se libera al
  acabar el programa) y es el mismo si el servicio vuelve a arrancar. **Si
  el servicio se acaba** (o se cuelga y se le mata), el núcleo le quita a la
  tarjeta la memoria y el DMA (el bit 2 de la orden PCI): una tarjeta no
  sigue escribiendo en una memoria que ya es de otro.
- **wlan0, una interfaz más de la pila** (`Redcom64.T_WLAN`): lo que manda la
  pila (con su mutex) va a una cola de 64 tramas que recoge el servicio
  (`HW_RECOGE`), que lo pasa a 802.11, lo cifra y lo manda por la radio; lo
  que llega lo descifra el servicio y lo entrega (`HW_ENTREGA`), y el hilo
  «red» lo trata como lo de una tarjeta de cable. El enlace es «asociado y
  con las claves puestas». **DHCP, el DNS (`/etc/resolv.conf`), ARP, IPv6
  (SLAAC, ND, ICMPv6, el DNS del anuncio), TCP, los sockets**: todo igual
  que con el cable, sin una línea más.
- **Los pedidos de los programas, por el núcleo** (`HW_PIDE`): la orden WIFI
  y la ventana dejan el pedido (como mucho 8 KB) y esperan la respuesta (15 s
  como mucho); el servicio los ve al despertar (`HW_ESPERA`: duerme hasta
  que hay una trama que mandar, un pedido o pasan 3 o 10 ms, lo que tarda
  en volver a mirar la radio). Sin sockets ni rutas que proteger: el
  pedido lo puede hacer cualquier programa (la lista de redes, conectar...),
  lo del servicio solo el servicio. Los pedidos son los de Pentium
  (`WO_ESTADO`, `WO_REDES`, `WO_CONECTAR`... en `wifi64.h`).
- **El núcleo solo arranca WIFID si hay una tarjeta de las que sabe** (la
  lista de `Wlan64.conocida`, la misma que la del servicio), o con
  `wifi=simula|chip|chip4313|edu` (las pruebas): en los equipos sin Wi-Fi
  (y en las 171 pruebas de antes) no cambia nada. Con `sinwifi`, nunca (y
  una entrada del menú de GRUB: «el escritorio sin el Wi-Fi»).
- **Lo que recuerda**, como en Pentium: WIFI.INI (el nombre y la PMK, nunca
  la contraseña), cifrada y firmada con la llave del equipo (WIFI.LLV, de
  `getrandom`), en `/casa/.hispa/wifi` (con usuarios, de solo el
  administrador); si no hay casa, en `/tmp/wifi` (no se guarda). El registro,
  `WIFI.LOG` al lado (y `WIFI registro` lo da a cualquiera, para mandarlo).
- **El firmware no va con el sistema** (no es libre): el de las Intel
  (`iwlwifi-7265D-29.ucode` en el ASUS GL553VD) y el microcódigo de las
  Broadcom (`bcm43xx-0.fw` y `bcm43xx_hdr-0.fw` de linux-firmware) se buscan
  en `/casa/firmware`, `/sistema/firmware`, y en las carpetas `firmware` y
  `EFI/HISPA64/firmware` de **cada partición montada** (la memoria USB, la
  EFI: lo que se ve desde Windows), y en la unidad (las pruebas). Si falta,
  el registro dice qué archivo, dónde se baja y dónde ponerlo, y la ventana
  lo avisa.

### Qué hace

Hispa-64 **0.13.0** (con los usuarios y Secure Boot: secciones 31 y 32).

| Archivo | Qué |
|---|---|
| `wlan64.cas` (nuevo) | la llamada 610, wlan0 (`wl_envía`, `wl_recoge`, `wl_enlace`), las colas, los pedidos, soltar la tarjeta si el servicio se acaba, arrancar WIFID |
| `redcom64.cas`, `ip64.cas` | `T_WLAN`; wlan0 en el envío, la recogida y el enlace («sin red Wi-Fi») |
| `sistema.cas`, `hispa64.cas` | la llamada 610; `wifi=`, `sinwifi` |
| `programas/wifi/servicio64.c` (nuevo) | WIFID |
| `programas/wifi/wifi.c` (nuevo) | la orden WIFI |
| `programas/wifi/redwifi.c` (nuevo) | REDWIFI, la ventana del Wi-Fi |
| `programas/wifi/wifi64.h`, `h64sis.h` (nuevos) | la llamada 610 y los pedidos; las llamadas de Linux para el servicio |
| `programas/wifi/hazwifi.sh` (nuevo) | WIFID, WIFI; WIFISIM y WIFISIM4313 (las pruebas) |
| `programas/ventanas/ventanas.c` | el icono del Wi-Fi en la barra (lo que dice el núcleo, sin esperar al servicio) y «Wi-Fi (las redes)» en Inicio |
| `wifi/compat/base.c`, `hispa_linux.h` | `HL_H64`: el PCI por la llamada 610, el TSC con `clock_gettime`, el registro en UTF-8, punteros de 64 bits, `__popcountdi2` |
| `wifi/nucleo/sim.c` | el punto de acceso de mentira, también router de IPv6 (el anuncio con fd77::/64 y su DNS, ND y el ping de ICMPv6) |

**La orden**:

    WIFI                          el estado (la tarjeta, la red, la señal, la IP de wlan0)
    WIFI redes                    busca y dice las redes que se ven
    WIFI conectar NOMBRE [CONTRASEÑA] [--no-sola] [--no-recordar]
                                  (sin la contraseña, si la red la pide, la pregunta sin verla;
                                  puede llevar espacios)
    WIFI desconectar              (y no se conecta sola hasta que se pida)
    WIFI olvidar NOMBRE · WIFI recordadas · WIFI sola NOMBRE si|no
    WIFI espera [S [IP]]          hasta estar conectado y con IP (para los guiones)
    WIFI registro                 lo que ha apuntado el servicio (para mandarlo)

**La ventana** (REDWIFI; el icono de la barra, a la izquierda de la batería,
o Inicio › «Wi-Fi (las redes)»): arriba, cómo está (conectado a qué red, la
señal y la IP, o lo último que ha dicho el servicio: la contraseña mal, falta
el firmware); la lista (la de más señal arriba, con candado o abierta, las
barras, la conectada y las recordadas); la contraseña (con puntos, o en claro
con «Ver»), «Conectar sola», «Recordar la red», y Buscar, Conectar,
Desconectar y Olvidar. Con las teclas: arriba y abajo, Intro conecta, lo que
se escribe va a la contraseña, F5 busca, Esc sale.

**Las tarjetas** (las del taller con 64 bits):

| Tarjeta | Equipo | En Hispa-64 |
|---|---|---|
| Intel Wireless-AC 7265 (8086:095A) | ASUS GL553VD | el controlador propio (`radio_iwl.c`, como iwlwifi/MVM), con `iwlwifi-7265D-29.ucode` de linux-firmware puesto por el usuario. **Nuevo en la etapa 13** (rama `hispa64-iwl`, juntada): además de escanear, **se asocia y pasa datos** (MAC_CONTEXT, PHY_CONTEXT, BINDING, ADD_STA, la cola 5 de DQA, TIME_EVENT, LQ_CMD, TIME_QUOTA, TX_CMD y REPLY_RX_MPDU; el cifrado CCMP en `wpa.c`, como iwlwifi con `swcrypto=1`). Probado contra el modelo (`tests/wifi/iwl_modelo.c`: 36 bien con el firmware de mentira, 69 con el de verdad: conectar con WPA2, DHCP, las renovaciones, 8 MB); **en el ASUS, sin probar**: la memoria WiFi-1 con PRUEBAWIFI, sección 76 (lo que mirar en WIFI.LOG: «iwl: TIME_EVENT N en marcha», «iwl: asociado (AID …)», «802.11: CONECTADO») |
| Intel AX201 / AX211 (CNVi) | ThinkPad E14, Monovate | **todavía no** (otra familia: la 22000, «gen2/gen3», otro transporte y otro firmware): se reconoce, lo dice y el servicio se queda para contestar |
| Atheros AR9285 | Toshiba NB250 (Atom de 64 bits) | ath9k de Linux (en Pentium, conectada con WPA2 en el equipo) |
| Broadcom BCM43224 / BCM4313 | HP Mini 5103 (1 y 2) | brcmsmac de Linux; probadas en 64 bits contra sus modelos (WIFISIM); el microcódigo, puesto por el usuario |

### Cómo se ha probado

Las pruebas nuevas, al final de `pruebas.sh` («[etapa 13] el Wi-Fi»), en el
servidor con KVM (7 pruebas, todas bien):

- **en el anfitrión, en 64 bits**: `prueba_wifi` (90 comprobaciones, 0
  fallos: SHA-1, HMAC, PBKDF2, PRF, AES, el envoltorio de claves, CCMP; la
  asociación, el acuerdo de 4 pasos, las renovaciones, la contraseña mal, la
  pérdida de la red, una descarga de 25 MB) e `iwl_modelo` (el controlador de
  la Intel 7265 contra el modelo de la tarjeta; con `IWL_FW=` y el firmware
  de verdad, también sus secciones);
- WIFID (ELF64 estático sin biblioteca), WIFI y REDWIFI en la unidad;
  WIFISIM y WIFISIM4313;
- **la llamada 610 con el aparato «edu» de QEMU** (`-device edu`, la «PCI de
  pruebas»): tomarlo (sin pedirlo a propósito, no), sus registros (la
  identidad 010000ED, el registro de vida; los de fuera de su BAR, no), **un
  DMA de ida y vuelta** de 4 KB con el bloque de memoria física del núcleo
  (de la memoria al aparato y de vuelta a otro sitio: iguales), y al acabar
  el servicio, el núcleo le quita el DMA;
- **la radio simulada** (`wifi=simula`, sin tarjeta de red en QEMU): la lista
  (3 redes), conectar sin contraseña («pide contraseña») o con una corta, con
  la mal (no se conecta y no se recuerda), con la buena: WPA2, wlan0 con
  DHCP en unos 2 s, `/etc/resolv.conf` con su DNS, PING; **IPv6** por SLAAC
  (fd77::…/64 del anuncio del router de mentira, su DNS) y tres pings de
  ICMPv6 a fd77::1 (MRED6); el punto de acceso fuera 8 s (`WIFI simcorte`):
  wlan0 sin enlace, se vuelve a conectar sola y DHCP da la IP nueva (la .11),
  PING otra vez; recordadas y olvidar; y lo del servicio (leer el PCI, el
  DMA, apuntarse, entregar tramas, tomar un aparato), negado a los demás
  programas;
- **brcmsmac y bcma de Linux en 64 bits contra los modelos de la BCM43224 y
  la BCM4313** (WIFISIM: el controlador de verdad, los anillos de DMA en el
  bloque del núcleo, el microcódigo de linux-firmware de `wifi/firmware/`
  como módulo de la prueba): la radio, WPA2, DHCP y PING por wlan0;
- **el escritorio**: el icono del Wi-Fi de la barra abre REDWIFI; con las
  teclas, «HispaPrueba» y una contraseña mal con ñ, @, € y \ (17 octetos: no
  conecta y la ventana dice por qué), la buena: conectada, con la IP de DHCP,
  y el icono con tres rayas.

QEMU no simula Wi-Fi: las tarjetas de verdad (la Intel del ASUS, las
Broadcom del HP Mini, la Atheros del Toshiba) quedan para el taller.

### Lo que queda

- **Probarlo en los equipos**: el ASUS GL553VD (la Intel 7265; en Pentium
  escanea pero aún no conecta), el HP Mini 5103 (BCM43224 y BCM4313) y el
  Toshiba (AR9285), con la memoria de la etapa 13.
- Las **Intel AX201/AX211** (el ThinkPad E14): el transporte «gen2/gen3» de
  iwlwifi y su firmware; mucho trabajo.
- Las interrupciones de la tarjeta (MSI) en vez del sondeo: el servicio
  mira la radio cada 3 o 10 ms (en los portátiles, gasta algo de batería).
- 5 GHz, WPA3 (SAE), WPA2-Empresa: lo mismo que en Pentium (no se admiten).
- La RTL8723BS por SDIO (el Acer One 10, el Medion) no va en Hispa-64: sus
  equipos tienen UEFI de 32 bits.

## 31. La etapa 13: varios usuarios (28/11/2026)

### Las decisiones

- **Quién es cada proceso, en el núcleo y como Linux**: cada Proceso tiene
  su uid y su gid real, efectivo y guardado, y hasta 32 grupos de más; se
  heredan al bifurcar (el Proceso se copia) y al ejecutar (execve los pasa
  al nuevo, con el guardado igual al efectivo). Las llamadas, con su
  semántica: getuid, geteuid, getgid, getegid, getresuid, getresgid,
  setuid, setgid, setreuid, setregid, setresuid, setresgid, getgroups,
  setgroups, setfsuid y setfsgid (estas dos dicen el efectivo: el de los
  archivos es siempre el efectivo). Cambiar a cualquiera, solo con el
  efectivo 0; si no, entre los suyos o EPERM. El vector auxiliar (AT_UID,
  AT_EUID, AT_GID, AT_EGID y AT_SECURE: 1 si el efectivo no es el real) y
  /proc/self/status (Uid, Gid y Groups) dicen los de verdad. kill y tgkill,
  solo a los suyos (si no es uid 0): EPERM. Lo que arranca el núcleo
  (ORDENES, VENTANAS), uid 0, como siempre.
- **Sin base de usuarios, todo como en la 0.12.0**: la casa de un solo
  usuario, HOME=/casa, uid 0, sin mirar permisos (la tabla del núcleo
  vacía: `vfs_permiso` sale enseguida). Las 171 pruebas de antes no
  cambian.
- **La base**: `/casa/.hispa/usuarios`, un texto con una línea por cuenta
  (`nombre:uid:administrador:nombre visible:contraseña`). Las contraseñas,
  en **Argon2id** (monocypher 4, `crypto_argon2` con `CRYPTO_ARGON2_ID`),
  con el formato PHC (`$argon2id$v=19$m=65536,t=3,p=1$SAL$HASH`): 64 MB y 3
  pasadas (en el servidor, 0,23 s; en un equipo viejo, uno o dos), la sal de
  16 octetos de getrandom, y los parámetros guardados con cada una, para
  poder cambiarlos sin estropear las de antes. La comprobación, en tiempo
  constante (`crypto_verify32`), y con límites a los parámetros (que una base
  cambiada no se coma la memoria). Los uid, desde 1000; el gid de cada uno,
  el mismo; los administradores, también en el grupo 10. La cuenta: letras
  sin acentos, cifras, «-» y «_», hasta 20, empezando por una letra (del
  nombre visible: «Ana María» da «anamaria»).
- **Una casa por usuario y los permisos por la ruta**: FAT32 no guarda
  dueños, así que el VFS decide por la ruta, ya absoluta, limpia (con «..»
  resuelto) y con los enlaces seguidos, sin mirar las mayúsculas (como FAT):
  lo de `/casa/NOMBRE/` es de NOMBRE (stat: su uid y gid, 0700 las carpetas
  y 0600 los archivos); otro que no es uid 0 recibe **EACCES** al abrir,
  listar, entrar, crear, borrar, renombrar (también sacar algo de la casa
  propia o meterlo en la de otro) y al mirar lo de dentro; `/casa/NOMBRE`
  misma se ve (stat, como en Linux), pero ni el dueño la borra ni la
  renombra. El nombre 8.3 de su carpeta («CAROLI~1», que FAT acepta al
  buscar) cuenta como el suyo (Fat64.fat_corto, al cargar la tabla), y uno
  con «~» que no sea de nadie se niega. Lo demás de /casa (/casa misma,
  /casa/firmware, para el firmware de la Wi-Fi Intel) lo leen todos y solo
  lo escribe uid 0; /casa/.hispa, ni leerlo. Y, con usuarios, **/sistema**
  (el sistema instalado) solo lo escribe uid 0, y en «/» (la unidad) solo
  uid 0 pone enlaces (un enlace ahí haría pasar un programa suyo por uno del
  sistema). Quién llama lo da Procesos (`vfs_al_uid`: el efectivo del
  proceso del hilo; los hilos del núcleo, 0). Las *at: la carpeta del
  descriptor es una ruta absoluta más, y se mira igual.
- **El núcleo solo sabe nombres y uid**: la tabla (32 como mucho) la carga
  Casa64 de la base al montar la casa, y otra vez con la **llamada 601**
  (`hispa_usuarios`: 1 la tabla otra vez, 2 pasar la casa de antes al
  primer usuario, ambas solo uid 0; 3 cuántos hay). Las contraseñas no las
  mira nunca el núcleo: las miran los programas que corren como uid 0.
- **Administrador = uid 0 por un momento, como sudo**: la **llamada 600**
  (Instala64: INSTALAR y ACTUALIZAR) solo con el efectivo 0. **ADMIN** y
  **USUARIOS** corren con el efectivo 0 (como un programa setuid de root),
  pero solo los de la unidad del sistema (`/ADMIN`, `/USUARIOS`: los
  módulos de GRUB, que nadie puede cambiar); AT_SECURE les pone 1. ADMIN
  pide la contraseña de un administrador (el que lo pide, si lo es; si no,
  la de uno de ellos), la comprueba y ejecuta el programa de la unidad (solo
  un nombre, y un archivo, no un enlace) como uid 0 (setgroups, setresgid y
  setresuid a 0; HOME=/casa); con una mala, nada, lo dice y espera 3 s.
- **La entrada en el escritorio**: VENTANAS sigue siendo uid 0 (tiene la
  pantalla y el teclado); con cuentas, empieza con la pantalla de entrada
  (los usuarios con ↑ ↓ o el ratón, la contraseña con un punto por letra,
  «Entrar»; teclado español: ñ, €, @, \, en UTF-8, lo mismo que en la
  consola). El que aún no tiene contraseña la pone ahí, dos veces. Los
  programas arrancan como el que ha entrado: **clone con CLONE_VM y
  CLONE_VFORK** (lo que hace posix_spawn de musl, que no cambia el uid), y en
  el hijo, con las llamadas a pelo, setgroups, setresgid, setresuid, la
  carpeta y execve con HOME=/casa/NOMBRE, USER y LOGNAME. La pantalla y el
  teclado se abren con O_CLOEXEC (los programas no los heredan). «Cerrar la
  sesión» (en el menú Inicio, con cuentas) cierra los programas (como salir)
  y vuelve a la entrada. «Instalar…» y «Actualizar…» pasan por `ADMIN
  --ventana` (la contraseña, en una ventanita). La cabecera del menú Inicio
  lleva el nombre visible del que ha entrado.
- **La entrada en la consola**: con cuentas, ORDENES, si corre como uid 0
  (lo arranca el núcleo), ejecuta antes **ENTRAR** (el usuario y la
  contraseña, sin eco; tras una mala, 2 s, 4, 6...; sin decir si lo malo es
  el usuario o la contraseña), que vuelve a ORDENES como él, en su casa. Así
  también «Consola (salir a las órdenes)» del escritorio pide entrar: no
  queda un intérprete de uid 0 sin contraseña.
- **La casa de antes pasa al primer usuario** (Casa64.casa_migra): todo lo
  de /casa (menos .hispa y firmware) se **renombra** a /casa/CUENTA, dentro
  del mismo FAT (sin copiar); CUENTA es la de «nombre=» de
  `/casa/.config/usuario.txt` (INSTALAR) o «usuario»; administrador y **sin
  contraseña** (la pone al entrar la primera vez). Contra el corte de luz:
  primero `/casa/.hispa/migra` (con el nombre), confirmado en el diario;
  luego cada renombre (una operación del VFS: el diario lo deja hecho o sin
  hacer); la base (`usuarios.nue` y renombrar); y al final se quita la
  marca. Si al arrancar sigue la marca, se acaba con el mismo nombre.
- **Cuándo**: para que lo de siempre siga igual (la memoria USB, el CD y lo
  instalado en modo texto con la 0.12.0), la casa de antes pasa a tener
  cuentas: (1) la primera vez que arranca **el escritorio de Hispa-64
  instalado** (con /sistema): el que se dio en INSTALAR pone su contraseña
  en la pantalla de entrada; (2) con `USUARIOS crea` en una casa sin cuentas
  (el primero, de usuario.txt o «usuario»; luego el pedido); (3) con
  **`usuarios`** en la línea del núcleo (al arrancar: las pruebas, o quien
  quiera las cuentas en una memoria USB); (4) con `INSTALAR --usuario N
  --clave C`, ya instalada así (la base con su Argon2id). INSTALAR
  preguntando sigue igual (el nombre; dice que pondrá la contraseña al
  arrancar el escritorio): una pregunta más en la ventana habría cambiado
  sus pruebas.

### Qué hace

| Archivo | Qué |
|---|---|
| `procesos.cas` | ruid, euid, suid, rgid, egid, sgid y los grupos en el Proceso; execve (ADMIN y USUARIOS de la unidad, con el efectivo 0); el vector auxiliar; `uid_vfs_` (Vfs64); kill y tgkill, solo a los suyos |
| `sistema.cas` | las llamadas 102, 104 a 108, 113 a 120, 122 y 123 (`credencial_`); la 600 solo con el efectivo 0; la 601 (`hispa_usuarios`); /proc/self/status |
| `vfs64.cas` | la tabla de los usuarios, `vfs_permiso` (en abrir, crear, stat, lstat, statfs, readlink, symlink, mkdir, unlink, rmdir, rename y chdir) y el dueño y el modo en stat |
| `fat64.cas` | `fat_corto` (el nombre 8.3 de una entrada) |
| `casa64.cas` | `carga_usuarios`, `casa_migra` (con la marca y el corte), «usuarios» y «prueba=cortemigra»; sin las carpetas de siempre en /casa si hay (o habrá) cuentas |
| `hispa64.cas` | «usuarios» y «prueba=cortemigra» en la línea |
| `programas/usuarios/cuentas.c`, `cuentas.h` (nuevos) | lo común: la base, Argon2id y PHC, la prueba de la RFC 9106, pasar a ser un usuario, leer una contraseña sin eco |
| `programas/usuarios/usuarios.c`, `admin.c`, `entrar.c` (nuevos) | USUARIOS, ADMIN y ENTRAR |
| `programas/usuarios/hazusuarios.sh` (nuevo) | los tres (desde `hazventanas.sh`) |
| `programas/ventanas/ventanas.c` | la pantalla de entrada, los programas como el usuario, «Cerrar la sesión», «Instalar…» con ADMIN, el nombre en el menú Inicio, la casa de antes al primer usuario (instalado) |
| `programas/ordenes.c` | ENTRAR antes, con cuentas y como uid 0 |
| `programas/instalar/ui.c`, `ui.h` | `ui_pide_clave` (sin eco en texto, puntos en la ventana, sin decirla por la salida) |
| `programas/instalar/instalar.c`, `actualizar.c`, `hazinstalar.sh` | sin ser uid 0, dicen que hace falta ADMIN; INSTALAR `--clave` |
| `programas/hazventanas.sh`, `hazmusl.sh`, `programas/musl/musuarios.c` (nuevo) | cuentas.o y monocypher en VENTANAS; MUSUARIOS, la prueba |

**Las órdenes**:

    USUARIOS [lista]                 quiénes hay
    USUARIOS crea NOMBRE [--admin] [--visible "Nombre"]
    USUARIOS borra NOMBRE [--casa]   (sin --casa, su casa se guarda en
                                     /casa/.hispa/borrados, que solo ve uid 0)
    USUARIOS clave [NOMBRE]          la propia (con la de ahora) o, un
                                     administrador, la de otro
    USUARIOS admin NOMBRE si|no      (no se quita el último administrador)
    USUARIOS prueba                  Argon2id con el vector de la RFC 9106
    ADMIN [--ventana] PROGRAMA [ARGUMENTOS...]    como administrador
    INSTALAR ... --usuario N --clave C            ya con la cuenta
    (núcleo) usuarios                la casa de antes, al primer usuario

Lo que no es «lista», «prueba» ni la contraseña propia pide la contraseña
del administrador que lo hace (como sudo); uid 0 (la casa de un solo
usuario), nada.

### Cómo se ha probado

En `pruebas.sh`, al final, «[etapa 13]» (solo estas, una máquina a la vez):

**9 de 9**, en el servidor con KVM (las de antes no se han pasado aquí:
las pasa quien junta; sin cuentas, un arranque con el intérprete sigue dando
«/> » sin entrada y MUSUARIOS ids, bien):

1. **la casa de antes, al primer usuario**: una casa de la 0.12 (Documentos/carta.txt,
   Descargas, .config con lo del navegador y `usuario.txt` «nombre=Ana María»,
   firmware) con «usuarios»: todo a /casa/anamaria (renombrar), firmware se
   queda, la base con «anamaria:1000:1:Ana María:»;
2. **la entrada en la consola** (ENTRAR, con las teclas por el monitor de QEMU):
   la administradora sin contraseña la pone (`Clave-ñ€@\1`) y entra (uid 1000,
   en /casa/anamaria); USUARIOS crea luis y carolinamaria (sin contraseña) con
   la de ella; la base con Argon2id en PHC;
3. **Argon2id**: el vector de la RFC 9106 (5.3), dentro de Hispa-64;
4. **MUSUARIOS ids** (como uid 0 con ADMIN): 24 comprobaciones, las mismas
   que da Linux (MUSUARIOS se ha corrido también en el anfitrión: igual, salvo
   que Linux ordena los grupos y no tiene las llamadas 600 y 601);
5. **ADMIN** con la contraseña mala (nada, 3 s) y con la buena; INSTALAR
   como usuario: la 600, negada, y el aviso de ADMIN; con ADMIN, la lista de
   los discos;
6. **la casa de cada uno**: 31 y 30 comprobaciones (anamaria contra luis;
   luis, desde uid 0 con ADMIN, contra anamaria): EACCES en todo lo de la de
   otro (también en mayúsculas, por «..», por un enlace de /tmp, con openat y
   por su nombre 8.3, CAROLI~1), stat de su casa misma (su uid, 0700), la
   propia entera (0600, suya), /casa y /casa/firmware de leer, /casa/.hispa
   nada, un enlace en «/», no;
7. **otro arranque**: luis con una contraseña mala («usuario o contraseña
   mala», 2 s) y con la buena; la casa de ella, EACCES («listar»: no hay
   permiso); ADMIN con la contraseña de la administradora: uid 0 lee la de luis;
8. **el corte de luz**: una casa sin «nombre=» con «prueba=cortemigra» (se
   para después de mover lo primero, confirmado) y QEMU matado con kill -9;
   al arrancar sin «usuarios», la marca hace que se acabe («acabando la que se
   cortó»): todo en /casa/usuario, la base, sin la marca; fsck.fat, bien;
9. **el escritorio** por UEFI con esa casa (tres cuentas): la pantalla de
   entrada (pantallazo: la caja), la contraseña mala (y 2 s) y la buena (la
   misma de la consola: ñ, €, @ y \ dan lo mismo en los dos sitios), el menú
   Inicio con «Hispa-64 · Ana María», NOTAS como uid 1000, «Cerrar la sesión»,
   carolinamaria pone su primera contraseña y entra, «Instalar…» con ADMIN en
   su ventanita: mala, nada; buena, INSTALAR como uid 0 (ve los discos).

Lo que se ha visto al probar: dos programas que escriben a la vez en el
puerto serie a veces juntan sus líneas (sin el salto entre ellas): por eso
las pruebas del escritorio no piden «^» en lo de ADMIN e INSTALAR.

### Lo que queda (y más adelante)

- **Las contraseñas en los programas**: Pluma, Cuentas y el Navegador no
  saben de cuentas (no les hace falta: cada uno, en su HOME); el llavero del
  navegador, sin cifrar con la contraseña.
- **Cambiar de usuario sin cerrar la sesión** (dos a la vez en el
  escritorio), y la pantalla de entrada después de suspender (hoy vuelve a
  la sesión sin pedirla).
- **/tmp con el bit «t»** (hoy, cualquiera borra lo de otro en /tmp) y
  /dev/shm con dueños: los sockets de Unix y la memoria compartida no miran
  quién es. Los dispositivos (/dev/energia, /dev/fb0) tampoco: el
  escritorio los tiene como uid 0 y los programas no los heredan.
- **Dos que cambian la base a la vez** (USUARIOS y la pantalla de entrada):
  sin cerrojo (gana el último que escribe: se pierde el cambio del otro).
- Más de 32 cuentas; los nombres con acentos (la cuenta va sin ellos; el
  nombre visible, con ellos); el uid y los permisos en exFAT o en otros
  discos (hoy, solo /casa y /sistema).
- INSTALAR preguntando la contraseña (hoy, solo con `--clave`; si no, la
  pone el escritorio la primera vez); y que la casa pase al primer usuario
  en un Hispa-64 instalado que solo se use en modo texto (hoy, con
  `USUARIOS crea` o `usuarios` en `local_args`).
- La versión: 0.13.0 al juntar la etapa 13 (sección 33).

## 32. La etapa 13: Secure Boot (sin shim)

(Las secciones 30 y 31 son las del Wi-Fi y las cuentas, de las otras ramas
de la etapa 13. Para el usuario, paso a paso: `castel/nucleo64/firma/LEEME.TXT`.)

### Las decisiones

- **Sin shim, con una clave propia**: el GRUB de UEFI va firmado (sbsign)
  con la «db» de una clave del usuario o de la familia
  (`firma/hazclave.sh`), que se **añade** a la db del firmware desde la
  configuración del equipo («Key Management» › db › «Append»: `db.cer`). Se
  quedan las de Microsoft (Windows y las ROM de las tarjetas siguen). Para
  quien quiera claves propias del todo, `hazclave.sh --todo` hace también
  PK y KEK y las `.auth` (PK.auth, KEK.auth, db.auth, db-anade.auth y
  noPK.auth para volver al «Setup Mode») sin efitools: `firma/efivar.py`
  escribe las EFI_SIGNATURE_LIST y las EFI_VARIABLE_AUTHENTICATION_2 (la
  firma PKCS#7 de openssl, solo el SignedData, como sign-efi-sig-list) y
  las comprueba. Con el shim de otro sistema, `MOK.cer` (mokutil --import;
  sin probar).
- **GRUB 2.12 de Ubuntu, el mismo de imagen.sh**, hecho con grub-mkimage y:
  - `--disable-shim-lock`: **el GRUB de Ubuntu sí exige shim** si no se
    quita: con Secure Boot, el verificador shim_lock está en el núcleo de
    GRUB y, sin el protocolo del shim, todo núcleo que se carga sale con
    «shim_lock protocol not found» (probado). Con la opción, no se pone;
  - `--pubkey grub.pub` (la parte pública de la clave GPG del usuario) y
    los módulos pgp, gcry_sha256, gcry_rsa: **cada archivo que lee GRUB
    necesita su `.sig`** (firma separada, binaria, SHA-256);
  - una configuración de dentro (`-c`) que pone `check_signatures=enforce`
    y `superusers` sin ninguna contraseña: **la consola y la edición del
    menú, cerradas** (sin eso, con la «c» se podía poner
    `check_signatures=no`: lo deja, probado) y las entradas con
    `--unrestricted`;
  - su SBAT (el de Ubuntu y `grub.hispa64,1`): solo lo mira un shim.
- **El lockdown de GRUB 2.12 deja multiboot2**: con Secure Boot, GRUB entra
  en «lockdown» (`lockdown=y`) y el verificador de lockdown **aplaza** el
  núcleo de multiboot (GRUB_FILE_TYPE_MULTIBOOT_KERNEL: «defer auth»):
  hace falta que otro verificador lo compruebe; sin shim_lock, el de pgp.
  Así multiboot2 y module2 van (probado en OVMF con Secure Boot). Los
  módulos (module2) no los aplaza el lockdown: los comprueba pgp porque
  check_signatures=enforce lo pide todo. **chainloader** (Windows): el
  lockdown lo aplaza y pgp pide `bootmgfw.efi.sig`; sin ella, «verification
  requested but nobody cares». Con Secure Boot, Windows se arranca desde
  el menú del firmware.
- **Los .xz**: GRUB comprueba lo que sale de xzio (probado: la firma del
  archivo comprimido es «bad signature»), así que la `.sig` de un `.xz` es
  la de lo de dentro.
- **Lo que GRUB lee sin firmar**, solo con `load_env --skip-sig` y con la
  lista de las variables, y comprobado con `regexp` antes de usarlo:
  `/boot/grubenv` (actual, nueva, probar, vuelta: A o B; `save_env` va con
  check_signatures=enforce, probado), `/boot/grub/id.env` (id, 16 cifras;
  windows) y `\EFI\HISPA64\grubenv` (el número de serie de la partición del
  sistema). Solo dejan elegir entre lo firmado.
- **El disco instalado**: los grub.cfg que hacía INSTALAR (con el número de
  serie, el id, Windows) no se pueden firmar en el equipo (la clave no
  está), así que con una imagen firmada son **fijos y firmados al hacer la
  imagen**: `firma/efi.cfg` (`\EFI\HISPA64\grub.cfg`), `firma/firmado.cfg`
  (`/boot/grub/firmado.cfg`: el menú, las dos copias, el «probar» de
  ACTUALIZAR) y `modulos-firmado.cfg` (la lista de los programas de cada
  copia, con `$c` por la copia: el listado de GRUB de un FAT da los nombres
  cortos en minúsculas, así que no vale un `for f in .../*`). El GRUB de la
  BIOS sigue con el `grub.cfg` y el `modulos.cfg` de siempre (INSTALAR los
  escribe también). `/boot/grub/local.cfg`, solo si lleva su `.sig`
  (`firma.sh CLAVE sig local.cfg`).
- **Las firmas de lo instalado**: INSTALAR copia los programas de la unidad
  en memoria (lo que ha cargado GRUB: ya sin xz), y la unidad no tiene las
  .sig. Van en un módulo más, **FIRMAS.TAR** (`firma.sh unidad`, antes de
  comprimir: `sig/NOMBRE.sig` de cada programa, HISPA64.BIN y HISPA64.SIM,
  y efi.cfg, firmado.cfg y modulos-firmado.cfg con las suyas). INSTALAR no
  copia FIRMAS.TAR como programa (`tar_busca` lee ahora hasta 1.024
  entradas: eran 64).
- **Nunca la parte privada en el repositorio ni en las imágenes**:
  `hazclave.sh` no deja hacer la clave dentro de un repositorio de git (lo
  mira antes de crear nada) y la deja con permisos 600/700; en la imagen
  van las firmas, `grub.pub` (dentro de GRUB) y el certificado (en la firma
  de sbsign). Las pruebas lo miran (ningún «PRIVATE KEY», ningún .key ni
  anillo de GPG en la partición EFI). `firma.sh` para el gpg-agent al
  acabar.

### Qué hay

| Archivo | Qué |
|---|---|
| `firma/hazclave.sh` (nuevo) | la clave: db (X.509 RSA 2048, .crt, .cer, .esl), con `--todo` PK y KEK y las .auth; la clave GPG (RSA 3072) y `grub.pub`; con `--db-de` una db que ya existe (las pruebas: la snakeoil) |
| `firma/efivar.py` (nuevo) | `esl`, `auth` (con `--anade`: APPEND_WRITE), `comprueba` (la firma PKCS#7 de una .auth, con openssl) y `mira` |
| `firma/firma.sh` (nuevo) | `grub` (el GRUB firmado), `sig`, `efi`, `comprueba`, `unidad` (FIRMAS.TAR) e `imagen` (las .sig de la partición EFI y `modulos-firmado.cfg`) |
| `firma/efi.cfg`, `firma/firmado.cfg` (nuevos) | los grub.cfg fijos del disco instalado |
| `firma/pruebas13.sh` (nuevo) | las pruebas (desde pruebas.sh, o solas) |
| `firma/LEEME.TXT` (nuevo) | para el usuario: la clave, firmar, inscribirla (ASUS GL553VD, ThinkPad E14 Gen 5), volver atrás |
| `imagen.sh` | `FIRMA=CARPETA`: BOOTX64.EFI firmado, FIRMAS.TAR, las .sig en la partición EFI, `--unrestricted`, el aviso de GRUB («GRUB: con Secure Boot (lockdown)...») en la de prueba; sin FIRMA, igual que antes |
| `programas/instalar/hazins.sh` | con FIRMA, el GRUBX64.EFI de HISPA64.INS, firmado |
| `programas/instalar/instalar.c` | con FIRMAS.TAR en la unidad: las .sig, efi.cfg, el grubenv de la EFI, firmado.cfg, id.env y modulos-firmado.cfg |
| `programas/instalar/actualizar.c` | `modulos.cfg` sin las .sig |
| `programas/instalar/catalogo64.py` | `sistema` lleva HISPA64.BIN.sig, HISPA64.SIM.sig y modulos-firmado.cfg si están |
| `programas/instalar/disco.c` | `tar_busca`, hasta 1.024 entradas |
| `pruebas.sh` | al final, la sección «[etapa 13] Secure Boot» (lee firma/pruebas13.sh) |

**Uso**:

    castel/nucleo64/firma/hazclave.sh /root/.claude/Secretos/hispa64-firma
    FIRMA=/root/.claude/Secretos/hispa64-firma WEB=1 castel/nucleo64/imagen.sh SALIDA
    castel/nucleo64/firma/firma.sh /root/.claude/Secretos/hispa64-firma comprueba SALIDA/BOOTX64.EFI

y `db.cer` a la db del firmware (LEEME.TXT, apartado 3).

### Cómo se ha probado

`firma/pruebas13.sh` (en el servidor, sola, con los programas ya hechos;
una máquina de QEMU a la vez, KVM). La db de prueba es la «snakeoil» de
OVMF (`OVMF_VARS_4M.snakeoil.fd` la tiene en la db; su privada, que Ubuntu
trae cifrada con «snakeoil», se descifra en la carpeta de trabajo y se
borra al acabar); Secure Boot con `OVMF_CODE_4M.secboot.fd`, q35 con SMM y
el pflash seguro.

**8 de 8** (unos 8 minutos):

1. `hazclave.sh`: la clave (la db, la snakeoil; la PK y la KEK, nuevas):
   db.cer, db.esl, PK.auth, KEK.auth, db.auth, db-anade.auth y noPK.auth,
   con su firma PKCS#7 bien (openssl; la de db, con la KEK y no con la PK);
   la clave GPG; dentro del repositorio, no (y no crea nada).
2. `imagen.sh` con FIRMA=: BOOTX64.EFI y el GRUBX64.EFI de HISPA64.INS,
   firmados con la db (sbverify); 83 .sig de 83 programas, el núcleo,
   HISPA64.SIM y grub.cfg, todas buenas (gpg); FIRMAS.TAR; ninguna clave
   privada en la imagen.
3. Con Secure Boot (la db con la snakeoil), hasta el intérprete: «GRUB: con
   Secure Boot (lockdown), check_signatures=enforce», multiboot2 y los 83
   módulos; «salir», apagado (código 85).
4. Un octeto del núcleo cambiado: «error: bad signature», no arranca; el
   grub.cfg cambiado: GRUB no lo lee y la consola pide «Enter username:».
5. El GRUB sin firmar (el de siempre) y uno firmado con otra clave: el
   firmware dice «Access Denied»; con las claves de Microsoft solas
   (`OVMF_VARS_4M.ms.fd`), el firmado tampoco.
6. Sin Secure Boot (el OVMF de siempre), la imagen firmada arranca igual.
7. INSTALAR desde la imagen firmada (por multiboot, en un NVMe vacío de 4
   GB): el GRUB firmado en `\EFI\HISPA64` y `\EFI\BOOT`, efi.cfg y el
   grubenv con el número de serie, firmado.cfg, id.env, el núcleo,
   HISPA64.SIM y los programas de /boot/A con sus .sig (FIRMAS.TAR no).
8. Lo instalado arranca solo con Secure Boot (con un local.cfg firmado por
   el usuario: «sistema=ID ranura=A sinpruebas sinred»); con un octeto del
   núcleo de la copia A cambiado, no.

Además, a mano: el GRUB de Ubuntu sin `--disable-shim-lock` da «shim_lock
protocol not found»; con `check_signatures=no`, chainloader da
«verification requested but nobody cares»; la `.sig` de un `.xz` tiene que
ser la de lo de dentro. Sin FIRMA, imagen.sh hace lo mismo que antes (el
mismo grub.cfg, HISPA64.INS con lo mismo, ninguna .sig). La batería
entera no se ha pasado en esta rama (se pasa al juntar).

### Lo que queda

- **Probarlo en los portátiles**: inscribir `db.cer` en el ASUS GL553VD y
  en el ThinkPad E14 Gen 5 (los menús del LEEME son los que suelen tener
  esas BIOS: hay que mirarlos en el equipo) y arrancar la memoria USB
  firmada. Las `.auth` (camino B) están comprobadas con openssl, no
  inscritas en un firmware de verdad (en OVMF haría falta escribir las
  variables, y no hay virt-fw-vars ni KeyTool en el servidor).
- **Los paquetes** con el GRUB firmado: cada uno tendría que traer su lista
  firmada (como `modulos-firmado.cfg`); hoy no se cargan.
- **ACTUALIZAR** con un sistema firmado: lleva las .sig y
  `modulos-firmado.cfg` (catalogo64.py), pero no está probado de punta a
  punta; si el sistema nuevo no va firmado, la copia nueva no arranca y
  GRUB vuelve sola a la de antes. `firmado.cfg` y `efi.cfg` no se
  actualizan (son de la instalación).
- **Windows desde el menú de GRUB** con Secure Boot (haría falta su .sig,
  que cambia con cada actualización de Windows): desde el del firmware.
- **El CD** firmado (grub-mkrescue hace su propio GRUB) y Hispa-64 en
  marcha no comprueba lo que ejecuta desde los discos (Secure Boot es solo
  el arranque).
- La clave sin contraseña (para firmar sin preguntar): guardarla bien.

## 33. La etapa 13, juntada: Hispa-64 0.13.0 (29/11/2026)

Las tres ramas de la etapa 13 en `hispa64`: el Wi-Fi (sección 30, ya
estaba), los usuarios (`hispa64-usuarios`, sección 31) y Secure Boot
(`hispa64-firma`, sección 32). La versión, **0.13.0** (`hispa64.cas`,
uname: «etapa 13 (Wi-Fi, usuarios y Secure Boot)», `imagen.sh`, las
pruebas).

### Lo que se ha hecho al juntar

- **El Wi-Fi con usuarios**: apuntarse como el servicio (la operación 1 de
  la llamada 610) pide `es_admin` (el euid 0: el WIFID que lanza el núcleo).
  Los pedidos (la orden WIFI, REDWIFI) los sigue haciendo cualquiera: la
  prueba de la radio simulada corre WIFI como uid 1000 (`MUSUARIOS como
  UID PROGRAMA`, nuevo): el estado, las redes, y apuntarse, EPERM.
- **La consola, de una línea a la vez** (`sistema.cas`, `consola_m`): write
  y writev a la consola van enteros, con un mutex. musl manda una línea en
  dos trozos (lo que tenía y lo nuevo) y, entre los dos, se metía lo de
  otro programa («... (de x 1182 a 1218)SONAR: sin sonido»): las líneas del
  puerto serie salían juntas (lo que hacía fallar el patrón de espera de la
  prueba del escritorio del Wi-Fi). **Y lo que escribe el núcleo**: cada
  `escribir` de Castel en el modelo hispa64 va entre `castel_linea_ini` y
  `castel_linea_fin` (`ccastel.py`): un cerrojo con dueño (el RSP de quien
  lo tiene) que deja entrar a lo anidado (una interrupción en la misma pila,
  un `escribir` dentro de los argumentos) y que, si no se suelta en unos ms
  (un procesador parado), se sigue sin él. Antes, «Suspender: los discos,
  otra vez: 0 de 0 NVMe y USB: se ha desenchufado 1-5» (dos hilos a la vez)
  hacía fallar la prueba de suspender. El núcleo, 12 KB más.
- **El menú Inicio con «Wi-Fi (las redes)»** es 40 puntos más alto: las
  pruebas que pulsaban sus opciones a ojo (la etapa 8: Pluma y Cuentas; la
  12: «Instalar…»; la 13: Notas, «Cerrar la sesión») las pulsan donde dice
  VENTANAS («menú Inicio: la cabecera en y=N», «la opción «PLUMA» en y=N»,
  ««Instalar…» en x=N y=N»).
- **MMAPA toca 48 MB** (eran 64): con 128 MB y la unidad de la 0.13.0 (el
  Wi-Fi y los usuarios: 1,7 MB más) ya no cabían, y la prueba de 128 MB
  salía mal (y con ella la 2, la 3, la 4, la 6 y la 7 de «pc»).
- `catalogo64.py catalogo`: quitado lo que la fusión de la firma había
  dejado repetido (un `NameError`: no se podía hacer un catálogo).
- Las versiones de prueba de ACTUALIZAR (la etapa 12), 0.13.1 a 0.13.3
  (eran 0.12.x: ACTUALIZAR no baja de versión, y con la 0.13.0 en marcha no
  se instalaba nada).
- La cabecera del menú Inicio lleva el nombre del que ha entrado solo si
  cabe al lado de «Instalar…» y «Suspender» (como estaba): la prueba del
  escritorio con cuentas lo acepta.

### La revisión de seguridad (Fable, 29/11/2026)

El informe: `INFORME.md` de la revisión (de solo leer, sobre este árbol).
Arreglado, cada uno con su prueba:

| N.º | Qué | El arreglo | La prueba |
|---|---|---|---|
| U1 (alto) | execve daba euid 0 por el **nombre** de la ruta y abría después (un enlace de /tmp cambiado entre medias) | `Procesos.elevado_abierto`: por **lo abierto** (los datos de la unidad son los de `ADMIN` o `USUARIOS`) | MUSUARIOS ids: un enlace de /tmp llamado ADMIN a /MUSUARIOS, como 1001, sigue con euid 1001 |
| F1 (alto) | `/dev/input/event0` (todo el teclado, también las contraseñas) y `/dev/fb0`, de cualquiera | con cuentas, solo euid 0 (VENTANAS): EACCES | como 1001: EACCES los dos |
| U2 (alto) | la contraseña de ADMIN `--ventana` pasaba por la memoria compartida de las ventanas | **la pide VENTANAS** en su pantalla de entrada («Hispa-64: como administrador», con las teclas de event0) y arranca INSTALAR o ACTUALIZAR como uid 0, con un entorno fijo; y **dueño en /dev/shm**: la de uid 0 (la de VENTANAS) la abren todos, pero solo uid 0 le quita el nombre; la de un usuario, solo él y uid 0 | el escritorio con cuentas: «Instalar…» como carolinamaria, la contraseña mala, Esc, la buena: INSTALAR como uid 0; MUSUARIOS: la memoria de 1001, 1002 ni la abre ni la borra |
| SB-1 (alto) | el GRUB firmado buscaba el sistema en todos los discos | `firma/efi.cfg`: solo en el disco de `$cmdpath` (si sale de otro, no arranca); el núcleo, si dos particiones tienen el mismo `/HISPA64.ID`, no toma ninguna | las de Secure Boot (lo instalado arranca con Secure Boot) |
| U3 | ADMIN pasaba el entorno entero (LD_PRELOAD, https_proxy...) y no enseñaba los argumentos | un entorno nuevo (HOME, USER, LOGNAME, PATH; TERM y LANG si son limpios), los descriptores de más cerrados, y «la orden entera» en el aviso y en el registro | «ADMIN: la orden entera: «MUSUARIOS ids»» |
| U4 | «Cerrar la sesión» dejaba los programas sin ventana | un hijo que pasa a ser él y `kill(-1, SIGKILL)` (el núcleo solo deja los suyos) | «los programas de «anamaria» que quedaban: ...» |
| U5 | una cuenta de administrador sin contraseña la tomaba el primero que llegaba | `USUARIOS crea --admin` pide la contraseña; al entrar (ENTRAR, VENTANAS), un administrador sin contraseña solo la pone si ningún otro la tiene (el primer usuario) | `prueba_cuentas.c` en el anfitrión |
| U6 | sin Secure Boot, con «e» en GRUB se ponía `sincasa`: uid 0 sin contraseña | el grub.cfg de INSTALAR: `set superusers=""` y `--unrestricted` (la consola y la edición, cerradas) | INSTALAR junto a Windows: el grub.cfg lo lleva |
| AC-1 | la clave de prueba de ACTUALIZAR podía quedar en el objeto de siempre | con `CLAVE_PRUEBA`, otro objeto (que se borra); `imagen.sh` no hace una imagen del usuario si ACTUALIZAR no lleva la clave de `clave.cas` | AC-1 en la etapa 12 |
| AC-2 | `catalogo64.py catalogo`, roto | ver arriba | ACTUALIZAR en la etapa 12 (hace el catálogo) |
| F3 | SO_PEERCRED daba 0 | el euid y el egid del otro extremo (connect, accept, socketpair); SCM_CREDENTIALS, los suyos (o uid 0) | MUSUARIOS: socketpair de 1001, uid y gid 1001 |
| F4 | los sockets de Unix con ruta no miraban permisos | `permiso_ruta`: la ruta limpia (también «..») por `vfs_permiso` al ligar y al conectar | MUSUARIOS: 1001 no liga ni conecta en /casa/anamaria; en la suya, sí |
| F8 | `clock_settime` y `settimeofday`, de cualquiera | solo euid 0 | MUSUARIOS: 1001, EPERM; uid 0, vale |

**Lo que queda de la revisión** (apuntado, sin hacer):

- **U2, el resto**: las colas de sucesos de todas las ventanas siguen en el
  bloque común (`/dev/shm/hispa-ventanas`), que leen y escriben todos los
  programas de la sesión: uno puede leer lo que se teclea en otra ventana
  o meter teclas en la de otro. Hace falta una cola por ventana que solo
  abra su proceso (un `memfd`/`socketpair` heredado) y el bloque común de
  solo leer. Lo de mientras (INSTALAR como uid 0 vuelve a pedir la
  contraseña a VENTANAS antes de borrar), hecho: ver «Lo que faltaba»,
  abajo. ACTUALIZAR no lo pide (no borra nada del usuario: escribe la otra
  copia, firmada).
- **SB-2, el resto**: la vuelta atrás de un núcleo firmado entero (con su
  lista y sus programas: hace falta un contador, SBAT o `minima=` del
  catálogo, SB-6). Lo demás de SB-2, hecho: ver «Lo que faltaba».
- **U6, en el núcleo**: con `sistema=` y cuentas, no atender `sincasa`,
  `escribir` ni `prueba=` (hoy lo frena GRUB cerrado; con otra memoria USB
  y sin cifrar el disco, nada lo frena).
- **U5, el resto**: una cuenta normal sin contraseña la sigue tomando el
  primero que llega (como dice la sección 31).
- **F5, F6** (IPv6): la tabla de 1.024 fichas se llena desde fuera; los
  anuncios de router no caducan ni tienen límite. **F7**: el Navegador lee
  las autoridades de `/tmp/web` (hay que rehacerlo en el PC de Albinyana).
- **SB-3** (sin «lockdown» en el núcleo), **SB-4** (el firmware Wi-Fi de
  cualquier partición), **W1** (WIFID, uid 0 con DMA: bajarlo a un uid
  propio), **W2** (cualquiera cambia la red de todos), **W3**.
- Los bajos: U7 (`vfs_permiso` falla abierto sin base), U8 (intentos de
  ADMIN y USUARIOS sin límite de verdad), U9 (las señales del hijo de
  VENTANAS antes de execve), U10 (las demás particiones se leen todas),
  U11, SB-5 a SB-7, AC-3 a AC-7, F9 a F24 (ver el informe).
- Y de la sección 31: la base de las cuentas sin cerrojo (dos que la
  cambian a la vez), /tmp sin el bit «t», los dispositivos de sonido y
  energía sin dueño (F18), y **suspender no pide la contraseña** al volver.

### El CD por UEFI de las pruebas (GRUB 2.12)

La prueba «el CD por UEFI» de la batería (el CD de `imagen.sh ... prueba`
con CD=1: los 86 programas sin comprimir) no arranca: el GRUB de
grub-mkrescue (2.12 de Ubuntu) para en «#UD» en 0x1014, antes del núcleo.
En 0x1000 están los nombres de HISPA64.SIM («FFFFFFFF80100235 el
arranque...»): GRUB pone un módulo (con multiboot2 los pone desde la
dirección 0) encima de su propio trampolín de relocator32 (que va en
[0x1000, 0x9A000)), y al copiar los módulos se pisa a sí mismo. Depende
de cómo le quede la memoria: el mismo CD con el título de la entrada
«Hispa-64 prueba» en vez de «Hispa-64 (prueba)», o sin HISPA64.INS,
arranca; con 256 MB, 384 MB o 1 GB, no. **Y no es solo el CD**: en una
de las baterías salió igual (`RIP 0x1014`) en el disco instalado (el GRUB de
grub-mkimage), al volver de la copia B rota («el núcleo nuevo que no
arranca»); en la siguiente batería, con el núcleo 12 KB más grande, esa
prueba fue bien. Por la BIOS, nunca.

Lo que dice el código de GRUB 2.12 (`grub-core/loader/multiboot.c`,
`grub_cmd_module`): con multiboot2, `lowest_addr` se queda en 0 (el 1 MB
y la «quirk» de después del núcleo son solo de multiboot 1), y los módulos
se piden con `avoid_efi_bootservices = 1`; el trampolín
(`grub_relocator32_boot`, `lib/i386/relocator.c`) se pide después, entre
0x1000 y 0x9A000, «lo más abajo», con `avoid_efi_bootservices = 0`. Es un
fallo de GRUB (los dos trozos acaban en el mismo sitio), que depende de
cómo le quede la memoria. (**Arreglado** antes de cerrar la 0.13.0, sin
tocar GRUB ni la entrada: los programas pequeños, juntos en un módulo de
más de 1 MB; ver «Lo que faltaba», abajo. Lo que se pensaba entonces:) la entrada de 64
bits de UEFI en la cabecera de multiboot2 (las etiquetas 7 «servicios de
arranque» y 9 «entrada EFI amd64»: GRUB salta con `grub_relocator64_efi_boot`
y no usa el trampolín de 32 bits; el núcleo llama él a ExitBootServices,
pasa a 32 bits y sigue por donde ahora), o un GRUB propio con los módulos
por encima de 1 MB. Mientras, los LEEME lo avisan (foto, y por la BIOS).

### Cómo se ha probado

La batería entera (`pruebas.sh`), en el servidor con KVM: **198 pruebas**
(eran 171 en la etapa 12; las nuevas: el Wi-Fi, los usuarios, Secure Boot
y las de la revisión de seguridad: la seguridad en MUSUARIOS, U5 en el
anfitrión, AC-1). La última pasada entera (29/11, 2 h 10 min): **195 bien y 3 mal**:

- **el CD por UEFI**: el fallo de GRUB de arriba (siempre);
- **el sonido (intel-hda)**: la ráfaga de 440 Hz duró 939 ms (como poco,
  950): es una prueba sin KVM y con el tiempo de verdad, y el servidor iba
  cargado (otras sesiones, carga 3,4 de 4). Otra vez, con el servidor
  tranquilo, las tres del sonido (intel-hda, ich9 y la mezcla): 3 de 3;
- **el escritorio con cuentas**: la prueba buscaba «Instalar…» con los tres
  puntos, y por el puerto serie salen cambiados (UTF-8 leído como CP437):
  pulsaba en otro sitio (Pluma). Arreglado el patrón: la sección de los
  usuarios otra vez, sola, **11 de 11**.

Es decir, **197 de 198**, y la que falta es GRUB. En las pasadas de antes
(las que han ido sacando lo que había que arreglar al juntar): la de 128 MB
(MMAPA), las del menú Inicio, ACTUALIZAR (las versiones de prueba), la de
suspender (las líneas juntas) y la del núcleo nuevo que no arranca (GRUB,
una vez).

### Las imágenes

En `Pendientes/VirtualBox/Hispa-64-etapa-13/` (la de la etapa 12, quitada),
con su LEEME.TXT (lo nuevo, y cómo probar las cuentas instalando en
VirtualBox en un segundo disco): la normal (el disco, la memoria USB y el CD)
y la del navegador (el disco y el CD). La normal va hecha con `COMPRIMIR=1`
(los módulos de más de 256 KB en xz, como la del navegador): sin comprimir,
su CD por UEFI daba el fallo de GRUB de arriba; comprimido, arranca. La del
navegador, como memoria USB, en `ASUS-GL553V` y `ThinkPad-E14`
`/Hispa-64-primer-arranque/` (la 0.12.0, quitada), con su LEEME: cómo
poner `iwlwifi-7265D-29.ucode` en la carpeta `firmware` de la unidad CASA
para la Intel del ASUS y qué mirar en WIFI.LOG; que la AX201 del E14 aún no
va; que no se instale todavía en esos portátiles.

Probadas en QEMU (KVM, 4 procesadores): los dos discos por UEFI, hasta el
escritorio; los dos CD por la BIOS, hasta el escritorio, y por UEFI, hasta
el intérprete (por UEFI el GRUB de grub-mkrescue no encuentra modo de
pantalla: el CD no tiene escritorio; ya era así). Ni firmware de Wi-Fi ni
claves dentro.

### Lo que faltaba (29/11/2026, después): el CD por UEFI, SB-2 y U2

**El CD por UEFI (el fallo de GRUB), arreglado sin tocar GRUB**: con la
depuración del relocator de GRUB (`set debug=relocator`) se ve que los
módulos pequeños llenan **toda** la memoria de debajo de 640 KB (de 0x1000
a 0x9F046, uno tras otro), y luego el trampolín de 32 bits, que tiene que
ir entre 0x1000 y 0x9A000, ya no cabe: GRUB lo pone igual encima de un
módulo. `paquete.py` (en `imagen.sh`, después de las firmas de la unidad)
junta los programas de menos de 1 MB en **HISPA64.PAQ**, un solo módulo
que pasa siempre de 1 MB (con ceros al final si hace falta): no cabe abajo.
La forma, sencilla: «H64PAQ1\n», cuántos, y de cada uno el nombre (48
octetos), dónde empieza y cuánto ocupa; los datos, cada uno desde el
principio de una página (la unidad hace mmap sin copiar). El núcleo
(`añade_paquete`) los pone en la unidad en memoria uno a uno, con su
nombre: para lo de después todo es como antes. Por la BIOS, igual. Con
`PAQUETE=0`, sueltos. HISPA64.SIM (77 KB) sigue suelto (es lo primero que
mira el núcleo), pero **relleno con ceros hasta pasar de 1 MB** (`imagen.sh`
y `catalogo64.py sistema`; el núcleo, `Nombre64.pon`, para en el primer
cero): en la batería salió otra vez «#UD» en 0x1014 con lo instalado, con
el paquete ya puesto y HISPA64.SIM solo en 0x1000; GRUB puso el trampolín
encima de él aun habiendo sitio de sobra. Con todo de más de 1 MB, abajo no
queda ningún módulo. En el CD de la batería: el trampolín, otra vez en su
sitio, y el CD por UEFI arranca y acaba («todo en orden», el código 85).
Y lo instalado igual: en la batería salió el mismo «#UD» en 0x1014 en el
disco instalado (la copia A que escribe ACTUALIZAR, con los programas
sueltos). INSTALAR (sin firmas) junta los pequeños en
`/boot/A/prog/HISPA64.PAQ` (en C, la misma forma) y `catalogo64.py sistema`
(lo que baja ACTUALIZAR) también (`paquete.junta`). Con firmas (Secure
Boot), sueltos todavía: cada uno lleva su .sig de FIRMAS.TAR, y FIRMAS.TAR
va dentro del paquete de la imagen; juntarlos ahí pide firmar el paquete
de lo instalado (lo siguiente).

**SB-2: la lista de la unidad, dentro del núcleo firmado**. Con `FIRMA=`,
`imagen.sh` (`lista.py`) escribe en HISPA64.BIN, antes de hacer
HISPA64.INS y de firmarlo, el nombre y el SHA-256 de cada archivo de la
unidad y de HISPA64.SIM (hasta 400, 80 octetos cada uno, en un hueco de
32 KB del código con su marca). El núcleo (`en_la_lista`, con `Sha256` de
nucleo32) no deja entrar en la unidad lo que no está o no es igual:
«Unidad en memoria: «ADMIN» no está en la lista firmada del núcleo, o no
es igual: no se usa». Un programa firmado de otra versión, o copiado con
su .sig encima de ADMIN, ya no vale. Sin lista (lo de siempre, sin firmar,
y las pruebas por multiboot), todo entra. HISPA64.INS (lleva el núcleo
dentro) y FIRMAS.TAR (las firmas) no pueden ir en ella; lo suyo lo
comprueba GRUB al arrancar lo instalado. Y:

- `local.cfg` ya no se lee: lo de cada equipo va en **`/boot/grub/local.env`**,
  un bloque de entorno de `grub-editenv`, firmado (`load_env` sin
  `--skip-sig`), y solo `local_args` (de una lista: sinpruebas, sinred,
  sinwifi, sinsmp, sinpcid, sinusb, sini2c, sinmsix, sinmsi, sinmusl,
  sinsonido, cmos=utc, ocioso=hlt, latido), `local_timeout` (0 a 99) y
  `local_default` (0 a 9), mirados con `regexp`. Antes valía cualquier
  archivo firmado con la clave, como el `grub.cfg` de la memoria USB.
- La imagen firmada no lleva las entradas de escribir en los discos ni las
  de prueba (`escribir`, `prueba=`): su `grub.cfg` va firmado con la misma
  clave que lo instalado.

La prueba (`firma/pruebas13.sh`, lo instalado con Secure Boot): HOLA, con
su .sig buena, puesto encima de ADMIN en `/boot/A/prog`: GRUB lo carga (la
firma vale) y el núcleo lo deja fuera («N bien, 1 fuera»); el local.env
firmado da «sinpruebas sinred» en la línea. Con 6 archivos y uno cambiado
por multiboot: «4 bien, 1 fuera».

**U2, lo de mientras**: a lo que VENTANAS arranca como uid 0 («Instalar…»
con la contraseña de un administrador) le da dos tubos (el 3 y el 4;
`HISPA_CONFIRMA=3,4`). Cuando INSTALAR ya tiene escrito «BORRAR» o
«INSTALAR» (en su ventana: eso lo puede haber puesto otro programa de la
sesión), pide por el 3 la contraseña de un administrador; VENTANAS abre su
pantalla de entrada («INSTALAR va a borrar todo el disco nvme1 (...)»), con
las teclas de event0, y contesta por el 4, que solo tiene él. Mala: nada
(y 3 s); Esc: «sin la contraseña de un administrador: nada tocado». Sin
cuentas (o en el intérprete), como antes. La prueba: el escritorio con
cuentas, con un NVMe vacío de 4 GB: «Instalar…», el disco, «Usar el disco
entero», BORRAR, la pantalla de VENTANAS, Esc: el disco, sin tocar.

## 34. Hispa-64 0.13.1 (29/11/2026): el parón de TCP por 127.0.0.1 y el vigilante de la pantalla

(Del informe de Fable sobre los dos fallos que no salían en QEMU: el parón de
TCP con pérdidas, «más de 2 s» y alguna vez 102 s en MRED6, y el cuelgue de la
0.11.3 en VirtualBox con 4 procesadores.)

### El parón de TCP: dos defectos que van juntos (`tcp64.cas`)

- **A**: al vencer un plazo, `snd_nxt` se rebobina a `snd_una`, y los ACK sin
  datos salían con esa secuencia; la otra punta, que ya había juntado lo
  desordenado, los veía viejos, los tiraba (`dentro = 0`) **sin mirar lo que
  confirmaban**, y contestaba con otro ACK. Con las dos rebobinadas a la
  vez, un ir y venir de ACK sin fin (unos 500.000 por segundo) hasta
  ETIMEDOUT: 0,2 + 0,4 + ... + 51,2 = 102,2 s.
- **B**: el que acepta no medía la RTT (solo el que conecta, con el SYN) y la
  medida volvía a empezar en cada segmento de una ráfaga (solo se medía al
  pararse el envío): el plazo se quedaba en 1 s, y lo doblado solo se
  quitaba con una medida (`srtt <> 0`): 1 s, 2 s, 4 s.

Arreglar solo B provoca el interbloqueo de A (con los dos plazos en 200 ms,
vencen en la misma vuelta). Los seis puntos, todos:

1. los ACK sin datos (`manda_ack`) y el RST de una conexión, con `snd_max`
   (como BSD);
2. lo viejo (no lo de más allá de la ventana) con ACK y sin SYN **pasa por
   `confirma`** (como si trajera datos: no cuenta como ACK repetido; la
   ventana, solo si es más nuevo), **y por lo de después** (`fin_confirmado`:
   si confirma nuestro FIN, FIN_WAIT_2, TIME_WAIT o acabar). Sin eso, en la
   primera batería, un FIN repetido del otro que confirmaba el nuestro dejaba
   la conexión en FIN_WAIT_1 para siempre, sin nada por reenviar: «quedan
   sockets» en la prueba de curl (lo vio Fable: «una marca "solo el ACK" que
   siga el camino normal... para no perder lo de `M_FIN_ENVIADO`»);
3. **los ACK a lo inaceptable, como mucho uno cada 500 ms por conexión**
   (RFC 5961 §5; `t_ack_fuera` en el Sock), salvo la pregunta de la ventana
   a cero (justo en `rcv_nxt`); escrito aquí (no estaba en la copia de
   Fable);
4. la RTT, un segmento cada vez (empieza solo si no hay una medida en
   marcha);
5. la RTT también en el que acepta (del SYN+ACK a su ACK, si no se ha
   repetido);
6. lo doblado se quita al confirmar algo nuevo aunque no haya medida
   (`RTO_INI`).

`red=ambos` (el gancho de Fable, en la línea del núcleo): de cada conexión
se tira dos veces el segundo segmento que llega en orden (el original y su
reenvío rápido), y así vence un plazo en las dos direcciones a la vez. La
línea nueva de las cuentas: «TCP [0.13.1]: N segmentos viejos que confirman
algo; N ACK a lo de fuera de la ventana, N callados (RFC 5961); el plazo más
largo, N ms; red=ambos: N tirados».

Medido (KVM, q35, 2 procesadores, solo MHOLA y MRED; los 256 KB en las dos
direcciones a la vez): con `red=ambos`, **278, 271, 312 y 266 ms**, el plazo
más largo 200 ms y 4 tirados en las cuatro (Fable, con el núcleo de antes:
1122, 1282, 1140 y 1081 ms y plazos de 1 s; y con solo B, un interbloqueo).
Con `red=pierde` y MRED6: MRED en 690, 372, 366 y 390 ms; **MRED6 en 195,
186, 184 y 390 ms** (eran a veces más de 2 s, y una vez 102 s). Y en la
batería, la prueba nueva («[0.13.1] TCP con un plazo en las dos direcciones
a la vez»): menos de 1 s y ningún plazo de más de 400 ms.

Lo que queda (el informe, 1.8): la ventana a cero acaba en ETIMEDOUT a los
~100 s (la pregunta arma el plazo de reenvío); la cola de «lo» tira en
silencio al llenarse (256 paquetes) y `manda` no mira lo que devuelve
`ip_envía`.

### Las líneas de la consola, mezcladas (sin arreglar)

Lo que escribe un programa en la consola (write, writev: `consola_m`) y lo
que escribe el núcleo (el cerrojo de línea, `castel_linea_ini/fin`) son dos
cerrojos distintos: en una batería, «REDWIFI: conectado a «HispaPrueba»» y
«Red: wlan0: IP ...» salieron mezcladas letra a letra, y la prueba del
Wi-Fi del escritorio no las encontró. Se probó a tomar el cerrojo de línea
también en lo de los programas (copiado antes, sin interrupciones mientras
sale): con 4 procesadores y sin KVM, un escribir del núcleo con las
interrupciones quitadas esperaba ese cerrojo más de 2 s (la espera de
`castel_linea_ini` es de 2.000.000 de vueltas) y otro procesador paraba
el sistema («no contesta al aviso de vaciar su TLB»). Quitado. Hace falta
un cerrojo de la consola único y corto para los dos (lo siguiente); la
prueba del Wi-Fi acepta, mientras, la línea del servicio («wifi: Conectado
a ...») y el final de la de la IP.

### El vigilante de la pantalla y el latido (`pant64.cas`, `hilos64.cas`)

La foto del cuelgue de VirtualBox (una línea cortada a medias) no decía si
estaba todo parado, o solo el hilo «pantalla» (el que dibuja cada 20 ms), o
el principal sin nada nuevo: lo que dice el vigilante iba por `escribir`
normal y, con el hilo «pantalla» parado, no se veía.

- **El vigilante de la pantalla**: desde el tic del procesador 0 (cada 10
  tics, `Hilos64.al_tic_pantalla`), cada segundo: si hay algo por dibujar y
  el hilo no ha dibujado en 1 s (dos miradas seguidas), la consola pasa a
  **dibujarse al momento** (como antes del hilo y al pararse), se dibuja
  entera, y lo dice («(El vigilante: el hilo «pantalla» no dibuja desde hace
  1 s...)»). `pant_paradas` cuenta las veces.
- **El latido** (`latido` en la línea; una entrada nueva en el menú de GRUB:
  «con el latido»): cada 10 tics, arriba a la derecha, dibujado desde el tic
  y sin tocar el texto de la consola, «c0:N c1:N ... v:N» (los tics de cada
  procesador y las vueltas del hilo «pantalla»). En la foto: si los tics de
  todos avanzan y v no, es el hilo; si los de uno no, ese procesador; si no
  avanza nada, todo.

Lo demás del apartado 2 del informe (el vigilante no ve a los dormidos que
no despiertan; el ocioso con las interrupciones quitadas; las comparaciones
de TSC entre procesadores; la espera del puerto serie; las variables sin
alinear) queda para después; y lo que hay que pedir a Carlos en la próxima
prueba de VirtualBox: la foto de «Planificador: ...» y de «el reloj del
núcleo: ...», el VBox.log, esperar 10 s si se queda quieto, y con 1, 2 y 4
procesadores (ahora, con la entrada «con el latido»).

### Cómo se ha probado (la 0.13.1)

La batería entera (`pruebas.sh`, KVM en el servidor; cinco pasadas, cada
una sacando lo siguiente): la última, **198 bien y 1 mal de 199** (2 h).
Las pruebas nuevas, bien: el CD por UEFI (con el paquete), TCP con
`red=ambos` (los 256 KB en unos 220 ms, el plazo más largo de 400 ms),
curl (ya sin «quedan sockets»: el FIN de `fin_confirmado`), INSTALAR con el
paquete, U2 (la confirmación en la pantalla de VENTANAS), SB-2 (la lista
firmada: «85 bien, 1 fuera») y el Wi-Fi del escritorio.

La que falta, **«el núcleo nuevo que no arranca no vuelve solo a la de
antes»**: al reiniciar después del triple fallo del núcleo roto (la copia
B), el GRUB del disco instalado para antes de saltar al núcleo, ahora en
«#GP» en 0x10D0 (antes, «#UD» en 0x1014): ya sin ningún módulo debajo de
1 MB (HISPA64.SIM en 0x2DB000, el paquete en 0x1780000). Es el mismo fallo
del relocator de GRUB 2.12 (su trampolín pisado), en ese arranque en
caliente; salía también en las baterías de la 0.13.0 (una de cada dos). Lo
de fondo, **para la 0.13.2**: la entrada de UEFI de 64 bits en la cabecera
de multiboot2 (las etiquetas 7 y 9) o un GRUB propio con el relocator
arreglado.

## 35. Hispa-64 0.13.2 (30/11/2026): la entrada de UEFI de 64 bits y lo que quedaba de la revisión

Una de arreglos, sin etapa nueva. Lo del cuelgue de VirtualBox con 4
procesadores (el vigilante y el latido, el apartado 2 del informe de Fable)
va aparte, en la rama `h64-4cpu`: aquí no se toca (se junta en la 0.13.3,
sección 36).

### El fallo de GRUB, de fondo: pedir memoria con los servicios de arranque ya cerrados

Lo de las secciones 33 y 34 («#UD» en 0x1014 en el CD; «#GP» en 0x10D0 en
lo instalado, en la prueba del núcleo nuevo que no arranca) **no era el
trampolín pisado**. Reproducido fuera de la batería (un disco como el
instalado: la partición EFI con el GRUBX64.EFI de HISPA64.INS y su grub.cfg
corto, la del sistema con las copias A y B de la etapa 12, `probar=1`,
`-nic none`: falla siempre, 8 de 8; con la red, no), con la memoria volcada
desde el monitor de QEMU en el momento del fallo (`pmemsave`) y la pila de
GRUB seguida por sus marcos (las direcciones, con los símbolos de
`kernel.img` y de los `.mod` de `/usr/lib/grub/x86_64-efi`):

    grub_relocator32_boot → grub_relocator_alloc_chunk_align → malloc_in_range
      → grub_calloc → grub_memalign → (el montón, lleno: crece)
      → grub_efi_find_mmap_size → grub_efi_allocate_any_pages
      → grub_efi_allocate_pages_real → call [BootServices + 0x28]

Para entonces GRUB ya ha llamado a `ExitBootServices` (lo hace al hacer la
información de multiboot2, en `grub_multiboot2_make_mbi`, antes del
relocator de 32 bits): la tabla del sistema ya no tiene servicios de
arranque (`R12 = 0` en el volcado), la llamada lee la dirección 0x28 (un
cero) y salta a 0; el procesador corre los ceros (`add [rax], al`, con RAX
fuera de la memoria) hasta lo primero que no lo es, en 0x1000: un módulo en
la 0.13.0 («#UD» en 0x1014) y la información de multiboot2 en la 0.13.1
(«#GP» en 0x10D0 o 0x1105). Que pase o no depende de si al montón de GRUB le
queda sitio para los arreglos de `malloc_in_range` (lo que se ha cargado,
la tarjeta de red del firmware...): de ahí que «fuese de cómo le quedaba la
memoria». Es un fallo de GRUB 2.12 (su montón que crece, de la 2.12, y el
relocator, que pide memoria después de cerrar los servicios). Juntar los
módulos (HISPA64.PAQ) y rellenar HISPA64.SIM cambiaban la memoria y
escondían el fallo, no lo quitaban.

**El arreglo: la entrada de UEFI de 64 bits de multiboot2** (las etiquetas 7,
«no cierres los servicios de arranque», y 9, «la entrada de 64 bits»; las
dos en la cabecera de `ccastel.py`, modelo hispa64). Con ellas GRUB carga lo
mismo pero **no cierra los servicios** y salta con `grub_relocator64_efi_boot`
(lo que usa Xen): todo lo que pide, lo pide con ellos abiertos. La entrada
(`C_efi64`, el trozo `hispa64_efi` de `ccastel.py`):

1. guarda la información de multiboot2 y busca las etiquetas 12 (la tabla
   del sistema) y 20 (la imagen de GRUB);
2. `GetMemoryMap` en `C_efi_mapa` (16 KB en los datos del núcleo: no se
   borra con lo de sin valor inicial) y `ExitBootServices` con su llave
   (hasta 8 veces, si el mapa ha cambiado entre medias);
3. deja el mapa como la etiqueta 17 de GRUB, quita las interrupciones y
   PCIDE, pasa al modo protegido de 32 bits (un descriptor de código de 32
   bits nuevo en `C_gdt`, el 0x18; `retfq`), quita la paginación y el modo
   largo, y sigue en `C_arranque` con la magia de multiboot2, como si viniera
   del GRUB de siempre.

Con esa entrada GRUB no da ni el mapa de memoria (la etiqueta 6) ni el de
UEFI (la 17): el núcleo (`lee_mb2`) hace los dos del que ha leído
(`mapa_de_efi`, los tipos como GRUB en `mmap/efi/mmap.c`, los trozos
seguidos del mismo tipo juntos). El mapa sale igual que el de GRUB
(comparados línea a línea en QEMU). La línea del cargador lo dice: «con UEFI
de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra
el núcleo)»; si no se pudieran cerrar, «MAL: no se han podido cerrar...».
Por la BIOS y por `-kernel` (multiboot), nada cambia: GRUB de la BIOS no
mira las dos etiquetas y la entrada de 32 bits es la de siempre. (Por UEFI
de 32 bits, que no es objetivo, GRUB i386-efi tampoco cerraría los
servicios: habría que hacerlo en 32 bits.)

En la reproducción: el núcleo nuevo como copia A y como B el núcleo roto de
la prueba (también con las etiquetas 7 y 9, como los de Hispa-64): 3 de 3,
GRUB prueba la B, triple fallo, reinicio, «ranura=A vuelta=B», sin ninguna
excepción. En la batería, la prueba del núcleo nuevo que no arranca, bien
(abajo). HISPA64.PAQ y el relleno de HISPA64.SIM se quedan (no estorban:
son menos módulos).

### Las líneas de la consola, ya sin mezclar (`tty64.cas`)

Lo de la sección 34 («Las líneas de la consola, mezcladas»): en la primera
pasada entera de la 0.13.2 salió en la prueba de imprimir del navegador
(«Red: ethN0A:V EIGPAvD6 OfRe: lca0 :c:asa...»: la línea de NAVEGADOR y la
de la IPv6 del núcleo, letra a letra). Lo de un programa va por
`tty_escribe` → `a_consola` → `escribir_car` (una letra cada vez, sin el
cerrojo de la línea) y lo del núcleo por `escribir` (con él). Ahora
`tty_escribe`, después del cerrojo de la consola (el orden del núcleo: los
avisos de Procesos toman ese y luego escriben), toma también el de la línea
(`C_linea`, con la pila de aquí de dueño: lo anidado entra). Lo que hizo
quitarlo en la 0.13.1 (con 4 procesadores y sin KVM, un escribir del núcleo
con las interrupciones quitadas esperaba más de 2 s y otro procesador paraba
el sistema por la TLB) no puede pasar: aquí se espera como mucho 200.000
vueltas, y si el que lo tiene no lo suelta (un hilo del núcleo que se ha
quedado sin procesador a mitad de un escribir), se sigue sin él, como antes.
Probado con 4 procesadores con KVM y sin él (TCG, `-cpu max`): todo en orden.
La prueba del Wi-Fi del escritorio sigue aceptando las dos formas.

### Lo que quedaba de la revisión de seguridad

| N.º | El arreglo | La prueba |
|---|---|---|
| U6 (el resto, en el núcleo) | con `sistema=` (lo instalado), `tiene()` no atiende `sincasa`, `escribir` ni `prueba=...`, y lo dice («(lo instalado no atiende «sincasa», «escribir» ni «prueba=»: son para las pruebas)») | la etapa 12: el `local.cfg` de lo instalado lleva `sincasa prueba=gp`; la casa sigue y no hay #GP |
| F5 (IPv6, la tabla de las fichas) | lo que llega a una dirección sin ficha no es nuestro: ni se apunta ni se apunta el origen (`busca_ficha`); al llenarse, se recicla la más vieja que no use ningún socket con 1 s sin verse (era 1 min), mirando solo las 8 más viejas | las de IPv6 (MRED6, ping6) |
| F6 (los anuncios de router) | con sus vidas (`pref6_hasta`, `puerta6_hasta`, `dns6_hasta`): otro anuncio no cambia el prefijo, el router ni el DNS mientras valgan; el mismo los alarga; un router con vida 0 se quita; lo que se deja ya no queda fijo (`suelta_ficha`) | las de IPv6 |
| SB-4 | WIFID, con cuentas (`/casa/.hispa/usuarios`), toma el firmware solo de `/casa/firmware`, `/sistema/firmware` y la unidad | las del Wi-Fi |
| F23 | con cuentas, WIFID no usa `/tmp/wifi` (las PMK y WIFI.LOG) | las del Wi-Fi |
| F18 | `/dev/energia` de escribir (apagar, suspender, el brillo), con cuentas, solo uid 0 (VENTANAS); leer, todos | MUSUARIOS ids: «[seguridad] F18» como 1001 |
| W1 (una parte) | la 610 no deja escribir las BAR (0x10 a 0x27) ni la ROM (0x30) del aparato tomado | las del Wi-Fi |
| F11, F12 (`wifi/nucleo/wpa.c`) | un EAPOL-Key de grupo antes de tener la PTK, fuera; el MIC, comparado en tiempo constante | las del Wi-Fi (también lo usan Hispa-386/486/Pentium) |

**Lo que sigue abierto**: U2, el resto (las colas de sucesos de cada
ventana, fuera del bloque común: rehacer cómo hablan VENTANAS y los
programas); SB-2, el resto (la vuelta atrás de un núcleo firmado entero:
SBAT o `minima=`); SB-3 (lockdown); U5, el resto (una cuenta normal sin
contraseña); W1 de fondo (WIFID con un uid propio) y W2, W3; F7 (el
Navegador y `/tmp/web`: hay que rehacerlo en el PC de Albinyana); y los bajos.

### Cómo se ha probado (la 0.13.2)

La batería entera (`pruebas.sh`, KVM en el servidor, con `nice`; tres
pasadas): la última, **199 bien y 0 mal de 199** (1 h 55 min). En las de
antes: la prueba del «modelo de núcleo» contaba las direcciones físicas de
la entrada de UEFI como etiquetas en registros de 32 bits (ahora no cuenta
las «X-0xFFFFFFFF80000000»), y la de imprimir del navegador, las líneas
mezcladas (arriba). Lo nuevo en las pruebas: las de UEFI miran que la línea
del cargador diga «por su entrada de 64 bits: los servicios de arranque los
cierra el núcleo»; el núcleo roto de la etapa 12 lleva las etiquetas 7 y 9
(con una entrada de 64 bits que también da el triple fallo), y la prueba de
la vuelta atrás sale bien; lo instalado, con `sincasa prueba=gp` en la línea
(U6); MUSUARIOS, F18. Además, en QEMU con 4 procesadores, con KVM y sin él
(TCG): todo en orden.

### Las imágenes

En `/root/FTP/HispaDOS/Pruebas/Pendientes/VirtualBox/Hispa64-0132/`, con su
LEEME.TXT: el disco para VirtualBox (VDI), la memoria USB (comprimida en
gzip) y el CD, hechas con `COMPRIMIR=1` como las de la 0.13.1. Probadas en
QEMU (UEFI, 4 procesadores): hasta el escritorio, con la línea nueva del
cargador; el teclado español (ñ, \ y @).

## 36. Hispa-64 0.13.3 (30/11/2026): el cuelgue de VirtualBox con 4 procesadores

Hecho en la rama `h64-4cpu` (sobre la 0.13.1) y juntado con la 0.13.2 en la
0.13.3 (al final de la sección, cómo).

Con 4 procesadores en VirtualBox (anfitrión Windows 11 con Hyper-V; tipo
«Other/Unknown 64-bit», EFI) el arranque se quedaba quieto justo al empezar
la prueba de las prioridades (la línea de «Despertar en bucle» a medio
dibujar); con 1 o 2, bien; en QEMU, nunca.

### La causa más probable: de VirtualBox, no del núcleo

Leído en el código de VirtualBox (ramas 7.0, 7.1 y 7.2), **sin comprobar
todavía en el equipo de Carlos**:

- `TM.cpp` (TMR3Init): `pVM->tm.s.idTimerCpu = pVM->cCpus - 1; /* The last
  CPU. */`. Las colas de temporizadores de toda la máquina (el temporizador
  del APIC de **todos** los procesadores virtuales y el reloj «virtual
  sync», del que sale el temporizador de ACPI) las ejecuta solo el hilo del
  **último** procesador virtual (`TMR3TimerQueuesDo` vuelve sin hacer nada
  en los demás).
- Con Hyper-V en el anfitrión (NEM), ese hilo está dentro de
  `WHvRunVirtualProcessor` sin plazo. Para sacarlo hace falta un aviso con
  POKE (`WHvCancelRunVirtualProcessor`). Lo manda el temporizador del
  anfitrión cada 10 ms, **pero solo si la bandera `VMCPU_FF_TIMER` no estaba
  ya puesta**; y los otros procesadores virtuales, al sondear
  (`tmTimerPollInternal`: al entrar o salir de `hlt`, tras cada salida),
  ponen esa bandera **sin avisar a nadie**. Si uno la pone antes que el
  temporizador del anfitrión, nadie saca al último de su bucle: no corren
  las colas, a ningún procesador le llega su tic, la hora se para y los que
  están en `hlt` no despiertan. Si el último sale por su cuenta (E/S, `hlt`,
  un acceso a su APIC), atiende las colas y todo sigue: por eso solo falla
  cuando el último procesador se queda en un **bucle sin salidas**.
- Es justo lo que hace `prueba_prioridades`: cuatro hilos que no paran,
  fijos en el último procesador, con los demás en `hlt`. Y con más
  procesadores en reposo hay más que sondean (con 1 no hay ninguno).
- El APIC lo emula VirtualBox (en NEM, xAPIC: «X2APIC is not supported by
  the WinHvPlatform API»); con el proveedor de paravirtualización «None» (el
  de «Other») no hay bit de hipervisor en CPUID, y con varios procesadores
  no se enseña MONITOR/MWAIT (la tarea ociosa va con `hlt`).
- Hay una incidencia abierta que lo describe igual (github.com/VirtualBox/
  virtualbox, n.º 1003): se descongela al pausar y reanudar la máquina o al
  hacer clic en su ventana.

Certeza: alta de que el defecto existe en VirtualBox y de que la prueba lo
provoca; **media** de que sea lo que ve Carlos, hasta que lo pruebe (la
entrada 2 del menú de la imagen de prueba es el arranque sin el remedio).

### El remedio: el último procesador de VirtualBox, sin hilos

En VirtualBox (el OEM de las tablas de ACPI empieza por «VBOX») y con 2
procesadores o más, el de APIC más alto se queda **reservado**
(`Hilos64.reserva_cpu`, `Cpu.reservado`): solo su tarea ociosa y las
interrupciones. En `hlt` sale al anfitrión cada vez y atiende los
temporizadores. `elige_cpu` no lo elige, no roba, lo que tuviera en su cola
pasa a los demás (`vacía_cola`), y un hilo que se pide fijo allí queda sin
fijar. Se dice al arrancar («VirtualBox: el último procesador (el N) se
queda sin hilos...»). `vbox=todos`: sin esto; `vbox=si`: forzado (las
pruebas). Con 2 procesadores en VirtualBox queda uno para los hilos.

No es un parche que esconda un fallo del núcleo: es un defecto del
anfitrión que desde dentro no se puede evitar de otra forma (con los tics
parados no hay quien avise a nadie), y solo se aplica allí.

### El latido, por filas

`latido` en la línea del núcleo: arriba a la derecha, una fila general y
una por procesador, dibujadas **desde el tic de cualquiera** (cada 10 de
los suyos; el que encuentre libre `lat_cerrojo`, con `intenta`: nadie
espera), con lo que cada uno apunta de sí mismo en su tic:

    LATIDO hora N ms pant N dormidos N (+N ms) reloj KVM|TSC|HPET|ACPI dibuja Pk n N
    P0 tic N hace N ms NOMBRE#id [R] cola N camb N perd N soc N rea N avp N lvt HHHHH ccr N
    BUCLE: un hilo lleva N s dando vueltas en Pk (por su TSC, sin tic); tics de Pk: N

`hace`: ms desde su último tic, según el que dibuja (en rojo desde 100 ms);
`R`: en reposo; `cola`: listos en la suya; `camb`: cambios de hilo; `perd`:
tics que no llegaron a su hora (por el TSC); `soc`, `rea`: socorros y
temporizadores puestos otra vez; `avp`: avisos de replanificar recibidos;
`lvt`, `ccr`: su temporizador. La fila BUCLE la dibuja el propio hilo que no
para (`Pant64.marca_bucle`, cada 4 millones de vueltas, una vez por
segundo), solo con el TSC y la memoria de la pantalla.

Cómo leer la foto si se queda quieto: todas las filas con «hace» pequeño y
BUCLE contando decenas de segundos: los tics han dejado de llegar a todos a
la vez y el núcleo sigue vivo (es lo de VirtualBox). Una fila en rojo: a ese
procesador no le llega su tic (su `lvt` y `ccr` dicen cómo está su
temporizador). Los tics avanzan y «pant» no: el hilo «pantalla». «dormidos
(VENCIDO hace N ms)»: no se despierta a los dormidos.

### Lo arreglado en el núcleo (los defectos reales, se vean o no en VirtualBox)

- **El vigilante, en el tic de todos** (antes, solo el 0 miraba a los demás
  y el 1 al 0):
  - *el socorro*: cada uno apunta la hora de su tic; el que ve que a otro
    no le llega desde hace 100 ms le manda un aviso (`V_SOCORRO`, 0xF3). El
    avisado mira el IRR: si su tic **estaba esperando**, no se ha perdido
    (es él quien llevaba ese rato sin atender interrupciones: se dice y
    nada más); si no, hace lo del tic y, con el temporizador tapado o
    parado (o desde 300 ms), **lo pone otra vez** y lo dice;
  - *la hora por detrás en un procesador* (más de 1 ms por detrás de la que
    ya ha leído otro, leída de nuevo en el momento): su TSC no va como el
    de los demás; el reloj del núcleo **deja el TSC** (`Reloj64.deja_tsc`,
    sin ir hacia atrás) y el vDSO lo sabe. La prueba de Smp64 al encender
    solo veía el desfase de ese momento;
  - la hora parada (la misma medio segundo de tics después) y un dormido
    vencido hace más de 1 s: se dicen.
- **`roba` mira todas las colas**, de la más larga a la más corta: antes
  solo la más larga, y si en esa todos eran fijos (los cuatro de la prueba)
  no se llevaba nada de las demás.
- **Aviso a uno en reposo** cuando el que corría vuelve a su cola
  (`avisa_a_uno_ocioso`): antes solo se enteraba con su propio tic.
- **Las comparaciones de TSC entre procesadores**: `turno_gastado` (si la
  resta no tiene sentido, mira el tic); el límite de `despierta`, con la
  hora del núcleo (antes, una parada falsa posible al cambiar de procesador).
- **La tarea ociosa recoge con las interrupciones puestas** (soltar una pila
  avisa de vaciar la TLB y espera).
- **El aviso de vaciar la TLB se repite** cada 100 ms sin contestar y el
  sistema se para a los 10 s, no a los 2.
- **El puerto serie que no vacía** se da por ausente a la primera letra que
  agota la espera (`castel_pon_car`, en los dos compiladores).
- **Las variables de módulo de 8 octetos o más, alineadas a 8** («modelo
  hispa64», en ccastel.py y en el compilador en Castel): de 147 cerrojos
  partidos entre dos líneas de caché (8 de las colas del planificador,
  `Pagina64.cerrojo`...) a 0; `cerrojos.py` lo comprueba en la batería.

- **Las pruebas del arranque, con un procesador reservado**: con 2
  procesadores en VirtualBox (uno para los hilos) la de la TLB de un espacio
  se quedaba para siempre (su lector, interactivo y dando vueltas, pasaba al
  único con hilos y no dejaba correr al principal) y la de los CUENTA daba
  «MAL»; las dos y la de la TLB de los demás cuentan ya sin el reservado.

- **El vector del socorro** era el 0xF3, el mismo que el de congelarse para
  S3 (`Suspende64.V_S3`, que se pone al final del arranque): desde entonces
  un socorro dejaba congelado al avisado. Salió en la primera batería
  entera (suspender: «2 de 4 procesadores»; INSTALAR junto a Windows: el NMI
  del vigilante en `congela_este`). Ahora es el 0xF4, no hay socorros
  mientras los demás están parados para S3 (`sin_socorro`), y
  `prueba=ticfin` tapa los temporizadores al final del arranque.

Lo que ha salido de paso y no se ha tocado: el socorro enseña que un
procesador pasa a veces de 100 a 220 ms sin atender interrupciones mientras
se escriben por el puerto serie los mensajes de los programas que fallan
(MALO, 11 a la vez), con las interrupciones quitadas (se cuenta siempre; se
dice en la pantalla solo desde medio segundo); y «sin los N tics que no han
llegado» puede salir con un número enorme (una resta de `c.perdidos`, que
puede bajar: solo es el texto de la prueba).

Lo que no se ha tocado: `Hispa64.carga` (los tantos por ciento de
«ocupado») resta el TSC de dos procesadores (solo es lo que se enseña); y
el temporizador sigue siendo periódico (de un solo disparo no cambia nada
de lo de arriba: en VirtualBox los temporizadores de todos los atiende el
mismo hilo).

### Las pruebas

`prueba=ticap` y `prueba=tic0` (el temporizador de los demás, o del que
arranca, tapado en su próximo tic), `prueba=sinipi` (uno de cada tres
avisos de replanificar, tirado), `reloj=tsc prueba=tscdesfase` (el TSC de un
procesador 3 s por detrás para el reloj; escribirlo de verdad con el MSR
0x10 no sirve en KVM: lo iguala al momento), `-machine q35,x-oem-id=VBOX`
con 4 y 2 procesadores y `vbox=todos`; todas en la batería, con el latido
en el pantallazo y `cerrojos.py`. A mano (QEMU con KVM, 4 procesadores):
identificadores de APIC no seguidos (0, 1, 2, 4 y 0, 1, 2, 4, 5, 6), sin el
bit de hipervisor, y el hilo de un procesador virtual parado desde fuera
(`kill -STOP`) 0,5, 2 y 3 s durante las pruebas de los hilos: el arranque
acaba bien y el vigilante dice qué procesadores han estado ese rato sin
atender (los que esperaban al parado con las interrupciones quitadas).

### La batería de la rama (30/11/2026)

`pruebas.sh` entera, con KVM en el servidor y `nice`, sobre el último commit
de la rama: **209 bien y 0 mal** (1 h 50 min), con 1, 2, 4 y 8 procesadores
en las etapas 3, 4 y 7 y las diez pruebas nuevas (las de «[0.13.3]», que en la rama se llamaban «[0.13.2]»). La primera
pasada entera dio 206 bien y 2 mal: las dos, por el vector del socorro
(arriba). La imagen de prueba para VirtualBox, en
`Pendientes/VirtualBox/Hispa64-4CPU/` (el disco y el CD, con LEEME.TXT).

### La 0.13.3: las dos ramas juntas

`h64-4cpu` (sobre la 0.13.1) juntada con la 0.13.2 (sección 35). Lo que
chocaba y cómo se ha dejado:

- **Las dos «sección 35»**: la de la 0.13.2 se queda como 35 y esta pasa a
  36 (también en los comentarios del código que la nombraban). Lo de la rama
  decía «[0.13.2]» (se hizo a la vez): ahora «[0.13.3]», que es donde entra.
- **`imagen.sh`**: la entrada del escritorio, la de la 0.13.3 (por omisión,
  y con el remedio de VirtualBox, que es automático con el OEM «VBOX» de
  ACPI); las dos de la prueba de los 4 procesadores, delante, solo con
  `MENU4CPU=1` (imágenes de prueba).
- **`ccastel.py`**: la entrada de UEFI de 64 bits de la 0.13.2 y las
  variables de módulo alineadas a 8 y el puerto serie que no vacía
  (`C_serie_no`) de la rama no se pisan. El texto de `hispa64_efi` pasaba de
  los 2.900 octetos que caben en una línea de ENSAMB64: la explicación va
  ahora en un comentario de Python delante.
- **El compilador en Castel, otra vez igual que `ccastel.py`** (con el núcleo
  entero, CASTEL32 con corre32: el mismo ensamblador, letra a letra). Estaba
  roto desde antes de juntar: la 0.13.2 no había vuelto a hacer
  `compilador/32/apoyo64.cas` (y `haz_apoyo.py` no conocía `hispa64_efi`) ni
  `Programa.escribe64` ponía la entrada de UEFI; y desde la etapa 13,
  `Gen64.llama_escribir` no ponía `castel_linea_ini`/`castel_linea_fin`
  alrededor de cada `escribir` (el cerrojo de la línea). Arreglados los tres
  (`l64_arranque_efi`, también en el Gen64 vacío del CASTEL de 16 bits) y
  `apoyo64.cas` hecho otra vez con `haz_apoyo.py`. Sigue sin ir, de antes:
  ENSAMB64 con el núcleo entero («demasiadas etiquetas»: el Montador tiene
  128 K para los nombres, compartido con el ENSAMBLA de 16 bits) y CASTEL64
  en Linux con los nombres largos de `nucleo64/` (solo lee 8.3).
- **`tty64.cas`** (el cerrojo de la línea en `tty_escribe`, de la 0.13.2) y
  el socorro de la rama: sin choque de texto; los dos juntos, en la batería.
- **`hispa64.cas`** (`lee_mb2` de la 0.13.2; el procesador reservado, el
  vigilante y las pruebas nuevas de la rama) y **`pruebas.sh`** (las pruebas
  de los dos lados, `PUERTO9`, el pantallazo con el latido y `-smp 2`): se
  juntan sin choque; la versión, 0.13.3 en todas.

### La batería de la 0.13.3 (en el ThinkPad E14, 30/11-1/12/2026)

`pruebas.sh` entera en el E14 (WSL2, KVM, NASM 2.16 y QEMU 8.2, como el
servidor; `nice`). La primera pasada de lo juntado dio **205 bien y 4
mal**; cada fallo, repetido solo, varias veces:

- **La red por USB (usb-net, 2 procesadores)**: «el CMOS va 3 s del reloj»
  (vale de -1 a 2). Es del E14: en WSL2 la hora del sistema da un salto de
  +2,93 s cada 35 s (`systemd-resolved: Clock change detected`, medido con
  `time.time() - time.monotonic()`), y el reloj de QEMU (el CMOS, con la
  hora del anfitrión) salta con ella mientras el HPET y el TSC del invitado
  no. Hubo un salto a las 22:24:30, durante la prueba. Sola, 5 de 5 bien en
  el E14 (0, 0, 0, 2 y 0 s) y 3 de 3 en el servidor (0, 0 y 1 s); en el
  servidor, ningún salto. No toca nada de la 0.13.3: el vigilante no dejó
  el TSC (0 veces) y sin el OEM «VBOX» no se reserva ningún procesador.
- **Junto a Windows en MBR**: en el E14 no está `mkntfs` (ntfs-3g): el
  Windows de mentira no es NTFS, INSTALAR no lo ve y GRUB queda sin la
  entrada «Windows». En el servidor, bien. La prueba lo dice ahora cuando
  falta («FALTA mkntfs»). La parada de 10 min de esa pasada fue la prueba
  anterior (INSTALAR desde el escritorio, que salió bien): QEMU no se apagó
  con el botón y esperó al plazo de 600 s; coincide con un salto de la hora
  del E14 (22:40:20) y no se ha repetido (en la última pasada, «Se apaga el
  equipo» al momento).
- **El Wi-Fi simulado**: de verdad, de la prueba y del punto de acceso de
  mentira, no del núcleo de la 0.13.3. El corte de la prueba (8 s) es lo
  mismo que tarda la estación en dar la red por perdida (`T_PERDIDA`, 8 s
  desde lo último oído): si lo último había llegado justo antes del corte,
  no se enteraba; el punto de acceso, al volver, ya no la tenía asociada y
  tiraba sus tramas sin decir nada, y se quedaba «conectada» y sin red. En
  el E14, 1 de cada 2. Arreglado de fondo en dos sitios: `wifi/nucleo/sim.c`
  echa (motivo 7, «Class 3 frame received from nonassociated STA», como
  hostapd) a la estación no asociada que manda datos, y ella se vuelve a
  conectar sola; y `Wlan64` recuerda que el enlace se ha caído (`wl_cayó`)
  hasta que lo mira la pila, que lo miraba cada medio segundo y se perdía
  las caídas más cortas (la reconexión enseguida): ahora siempre pide otra
  vez la IP por DHCP. En `tests/wifi/prueba_wifi.c`, el corte corto (3 s:
  no se entera, al mandar la echan, vuelve; con el `sim.c` de antes, 2
  fallos). Después, 10 de 10 bien en el E14 (6 por la echada y 4 por la
  pérdida).
- **hazclave.sh** («0, 0»): la copia del E14 no tiene `.git`, y la prueba
  de «dentro de un repositorio, no» usaba la carpeta de las fuentes (quedó
  una clave en `firma/no-clave` de la copia: borrada). Ahora la prueba hace
  un repositorio de usar y tirar (`git init` en la carpeta de trabajo); en
  el E14 y en el servidor, bien.

Y de paso, en la segunda pasada: **`prueba=ticap`** salió mal una vez
porque los avisos del vigilante de tres procesadores a la vez se mezclaban
en una línea (el cerrojo de la línea es de cada `escribir`, y el aviso iba
en tres): ahora cada aviso del vigilante va en un solo `escribir`. También
la prueba del trampolín acepta 66/67 en los dos órdenes (`pref6667`).

Y al probar las imágenes (QEMU con KVM, la entrada «con el latido», 2
procesadores): en 1 de 6 arranques, **un fallo de página en el tic**
(`Hilos64.apunta_latido`, nuevo en la 0.13.3): leía el nombre de un hilo
que acababa de dejar su programa (`Procesos.deja_programa` lo pone como
del núcleo, `usuario = 0`) y cuyo nombre apuntaba al `Proceso` (`p.nombre`),
ya soltado (un bloque grande del montón, 0xFFFFC800...). Ahora
`deja_programa` le pone el nombre «programa», del núcleo. Después, 12 de 12
arranques bien. Lo que no es de la 0.13.3: el escritorio, a veces (1 de cada
4 o 6, igual con la 0.13.2), no se apaga con el primer botón de encendido;
la SCI llega y se atiende (PWRBTN_STS borrado, PWRBTN_EN puesto, el IOAPIC
sin nada pendiente) y con el segundo, sí: queda para otro encargo. (**Sección
53: era la prueba**, que perdía la orden del monitor de QEMU.)

La última pasada en el E14, con todo eso: **207 bien y 2 mal** (1 h 2 min), los dos
del E14: el de MBR (sin `mkntfs`) y el tic de la etapa 2 con «q35» y 4
procesadores («entre dos cambios del segundo del CMOS: 47 tics»: arrancó a
las 23:54:43 y la hora del E14 saltó a las 23:54:48). Las demás de la
0.13.3 (ticap, tic0, ticfin, sinipi, tscdesfase, VBOX con 4 y 2), bien.

## 37. Liviano y estable: las medidas, la prueba de aguante y lo arreglado (30/11/2026, rama h64-estable)

(Rama `h64-estable`, desde la 0.13.2 (`hispa64`, d9f23464), en paralelo con
la 0.13.3 (el remedio de los 4 procesadores), la etapa 14 (NVIDIA) y los
juegos: para juntarla después. No toca `hilos64.cas`, `apic64.cas`,
`reloj64.cas`, `sinc64.cas`, `smp64.cas` ni `ccastel.py`.)

El objetivo de Carlos: «un sistema liviano y estable tanto para oficinas como
para juegos». Aquí, medirlo con números y arreglar de fondo lo que salga.

### Cómo se mide

- **Estado64** (`estado64.cas`, nuevo): con `estado=N` en la línea, un hilo
  del núcleo escribe por el puerto serie, cada N segundos, una línea
  `ESTADO` con lo de todo el sistema (los marcos libres, el montón del
  núcleo en bloques, KB y páginas, las tablas de páginas, las pilas, los
  espacios, los procesos, los hilos, lo abierto, las tuberías, los sockets
  de Unix y de red, /dev/shm, /tmp, la caché de bloques, el reposo de cada
  procesador en el rato, los cambios de hilo, las esperas de futex, los
  avisos de Sondeo64 y los sucesos del teclado y el ratón) y una `ESTADO-P`
  por proceso (su pid, su nombre, sus páginas, sus hilos y sus
  descriptores). Sin `estado=`, nada: ni el hilo. Las líneas van enteras
  (con el mutex de la consola de los programas: `Sistema.consola_m`, ahora
  público). Los descriptores y las páginas de cada proceso se leen con
  `lee_con_red` (Smp64): un proceso que acaba suelta sus tablas antes de
  quedar «terminado», y la primera versión paró el núcleo leyendo una tabla
  ya quitada (un fallo de página en `foto_procesos`, al cerrar el
  Navegador).
- **aguante.py** (`castel/nucleo64/aguante/`, nuevo; solo Python, QEMU, OVMF
  y mtools): copia la imagen del usuario (`WEB=1 imagen.sh`), le pone un
  grub.cfg de una entrada con la línea que se diga y la arranca en QEMU por
  UEFI, con KVM, q35, la tableta USB, el sonido (ich9-intel-hda, sin salida)
  y la red de usuario de QEMU (virtio-net); las páginas las da el propio
  aguante.py desde el anfitrión (10.0.2.2: una «pesada» de 2,2 MB con 400
  tarjetas con SVG, una tabla de 1.500 filas, rejilla de CSS y 3.000 párrafos
  hechos con JavaScript; otra ligera; y 2 MB de datos para CURL). Mueve el
  ratón y teclea por QMP y el monitor (`teclas.py`, el teclado español).
  - `aguante.py medir IMAGEN SALIDA [--mem MB] [--smp N] [--linea ...]`: el
    arranque (el firmware, GRUB, el núcleo hasta «VENTANAS: en marcha»), la
    memoria usada en reposo, con Pluma y Cuentas abiertos y con el Navegador
    en la página pesada; el procesador en reposo (el de QEMU en el
    anfitrión, de /proc, y el ocioso de Hispa-64, de Estado64), los cambios
    de hilo y las esperas de futex por segundo.
  - `aguante.py soak IMAGEN SALIDA --minutos M`: vueltas de uso, en orden al
    azar (con semilla): Pluma (escribir con ñ y ü, guardar en la casa con un
    nombre nuevo, Alt+F4), Cuentas (12, 30, =A1*A2+1, =SUMA(A1:A3), guardar,
    Alt+F4), el Navegador (la página pesada por la red, la rueda, Ctrl+T con
    la otra, Ctrl+W, Alt+F4); cada tres vueltas, la consola (salir del
    escritorio, SONAR /AVISO.WAV, CURL de 2 MB, PING, y VENTANAS otra vez); y
    cada cuatro, suspender (S3, del menú Inicio) y reanudar (QMP
    `system_wakeup`). Cada paso con su plazo (si no llega, «colgado»). Al
    acabar cada vuelta, con todo cerrado, el estado: y al final, la recta de
    cada cosa por hora (sin la primera vuelta: lo que se llena una vez),
    con su límite (la memoria, 8 MB/h; el montón, 512 KB/h; los hilos, lo
    abierto, los procesos, /dev/shm, los sockets, las tuberías, las pilas:
    nada), y la hora de Hispa-64 frente a la del anfitrión (que no se vaya
    más de 2 s). «AGUANTE bien|MAL» y aguante.json.
  - `aguante.py u2 IMAGEN SALIDA`: la prueba de U2 (abajo).
  - `aguante.sh [HORAS] [IMAGEN]`: la larga (3 horas si no se dice), aparte
    de la batería. No en el servidor los martes y jueves de 16:30 a 21:00.

### Lo que se ha visto y arreglado

Lo que salió al medir (la 0.13.2 con Estado64, KVM, 2 GB, 4 procesadores, en
reposo en el escritorio): **325 cambios de hilo por segundo y 68 esperas de
futex por segundo sin hacer nada**, el ocioso al 99,5 % y QEMU al 7,3 % de un
procesador del anfitrión; **304 MB usados en reposo**, de ellos 64 de la
caché de bloques (toda, desde el arranque) y unos 216 de la unidad en
memoria (los programas y las bibliotecas del navegador, que GRUB carga
siempre); del núcleo al escritorio, 9 a 10 s, casi la mitad en las pruebas
del arranque; y el RequestServer pidiendo `sendfile` (la 40, sin hacer). Lo
arreglado:

| Qué | Antes | El arreglo |
|---|---|---|
| VENTANAS en reposo | daba una vuelta cada 10 ms (un futex con plazo): leer /dev/input/event0, mirar los 32 huecos, los tubos de confirmar, la hora... 100 veces por segundo | **duerme en `poll()`** hasta que pasa algo: el teclado y el ratón (/dev/input/event0), el socket de cada programa (U2, abajo), los tubos de confirmar y, para los programas de antes, un tubo al que un hilo pasa el futex común (`hilo_aviso`: como mucho 500 veces por segundo aunque un programa lo suba sin parar); y como mucho hasta el minuto siguiente (el reloj de la barra) o 2 s (la batería y el Wi-Fi); 1 s si hay ventanas de programas de antes (si siguen vivos: antes, cada 64 vueltas). Si no se puede crear el hilo, como antes |
| `/dev/input/event0` en poll, select, epoll y read | no despertaba a nadie: quien esperaba en él miraba de 10 en 10 ms (Sistema.espera_hasta, Disp64.lee_sucesos) | `Disp64.sin()` (el final de cada suceso entero) llama a `Sondeo64.avisa()`; poll y epoll ya no ponen el plazo de 10 ms por él (sí por /dev/dsp y los demás, que no avisan), y read espera con `espera_cambio`. Se llama con el cerrojo del ratón tomado: Sondeo64 toma el suyo y el del planificador, que nunca se toman antes que ese. Además, el teclado y el ratón llegan antes a los programas (lo de los juegos) |
| El hilo principal del núcleo | miraba cada 20 ms si el escritorio o el intérprete habían acabado (50 veces por segundo) | `Procesos.espera_fin(p, 250)`: lo despierta el final del proceso (`hijos_espera`); el botón de encendido, como mucho 250 ms tarde |
| El hilo «pantalla» | volcaba la consola cada 20 ms, también con el escritorio (sin nada que volcar) | con un programa en la pantalla (`modo_gráfico`), cada 250 ms; en la consola, como antes |
| El hilo «suspender» | miraba cada 100 ms si se pedía suspender | espera en un `Suceso` (`Acpica64.suceso_suspender`): `pide_suspensión()` (la tapa, el menú, la prueba) lo despierta ya |
| El hilo de la red | una vuelta cada 50 ms siempre (los plazos de TCP, ARP, DHCP, IPv6 y el enlace) | cada 50 ms si hay conexiones TCP con plazos (`Ip64.tcp_con_plazos`, de `tcp_tic`); si no, cada 500 ms (lo de ARP, DHCP, IPv6 y el enlace ya era de 500 ms o más); lo que llega y un `connect` (`avisa_red`) despiertan antes |
| Los cambios de hilo en reposo | **325 por segundo** | **56 por segundo** (y las esperas de futex, de 68 a 1) |
| La caché de bloques | sus 16.384 páginas (64 MB) pedidas al arrancar, aunque no se leyese nada | **crece al usarse** (`Discos64.caja_nueva`, en `trae`: una nueva antes que echar otra, hasta el máximo de antes: 1/16 de la memoria libre, de 1 a 64 MB); al arrancar, 16. `cb_máx`, lo más; `cb_n`, las que hay. Las pruebas que miran que la memoria vuelva a ser la de antes (PrMusl64, PrProc64) cuentan sus páginas |
| Las pruebas del arranque en el escritorio de cada día | cada arranque: medir el tic contra el HPET y el CMOS (hasta 3 s esperando a que cambie su segundo), los cien hilos, dormir, las prioridades, el montón, los programas... | **`rapido`** en la línea es `sinpruebas sinmedir` (`Hispa64.tiene`): en la primera entrada del menú de GRUB de la imagen, en las del escritorio de lo instalado (INSTALAR) y en la del Wi-Fi y la del Navegador. Para el taller, al final del menú, «el escritorio con las pruebas del arranque» (sin `rapido`). Los números de las entradas de siempre no cambian (las pruebas eligen por número) |
| Suspender y volver | al volver de S3, «Se apaga el equipo»: el estado del botón de encendido (PWRBTN_STS) que ha despertado al equipo —y el que finge QEMU con `system_wakeup`— lo tomaba la SCI como «apagar» (el intérprete de `hispa64.cas` acababa con el botón). Lo vio la prueba de aguante (la de la batería de S3 arranca con «apagar» y no lo notaba). En un portátil de verdad, despertar con el botón lo apagaba | `Suspende64.suspende`: PWRBTN_STS y WAK_STS, borrados (PM1a y PM1b) antes de dejar entrar la SCI; y, ya de vuelta, lo que ACPICA haya contado de ese botón, visto (`Acpica64.olvida_botones`), y `botón`, como estaba antes de dormir |
| La red tras suspender | solo las Intel se ponían en marcha otra vez (`in_reanuda`); con una Realtek (la del Toshiba) o virtio-net (QEMU, VirtualBox), tras volver de S3, sin red (lo vio la prueba de aguante: «Unable to resolve host» después de suspender) | `rt_reanuda` (Rtl64: `pon_tarjeta(i, de_vuelta)`, lo mismo que al arrancar con la memoria de antes) y `vi_reanuda` (Virtio64: reiniciada, lo pedido, las colas de antes a cero y los búferes de recibir otra vez), con `red_m` tomado; desde `reanuda_aparatos`: «Suspender: la red, otra vez: 1 de 1 virtio-net» |
| sendfile (40) | ENOSYS: el RequestServer de Ladybird no podía servir lo de su caché de HTTP («error reading a cached HTTP response»: la imagen de hispados.es no salía la segunda vez) | **`Sistema.sendfile_`**: por un búfer de 64 KB puesto en la memoria del programa, con `lee` y `escribe` de siempre (cualquier clase de descriptor); con desplazamiento, como pread (y lo pone al día); sin él, la posición avanza solo lo escrito de verdad |

**U2, el resto (la revisión de seguridad), hecho: cada programa con su
socket y su bloque.** Las colas de sucesos (las teclas) de todas las
ventanas estaban en el bloque común (`/dev/shm/hispa-ventanas`), que leen y
escriben todos los programas; y los puntos de cada ventana, en
`/dev/shm/hv-PID-N`, que abre cualquiera del mismo usuario. Ahora (hv.h):

- A cada programa que arranca VENTANAS (todos los que tienen ventana: los del
  menú, los de la línea, INSTALAR y ACTUALIZAR como uid 0) le da **dos
  descriptores suyos**, el 10 y el 11 (`HISPA_VENTANAS=10,11,MARCA`): un
  **socket de Unix (SOCK_SEQPACKET)**, el suyo con VENTANAS, y un **memfd
  sellado** (`hv_bloque`: una marca, la de la variable, y 8 huecos de ventana
  con su cola de sucesos y su futex) que solo tienen él y VENTANAS.
  `so_hispa64.c` los mira al abrir la primera ventana (que el 11 sea un
  memfd del tamaño justo con la marca de la variable y el 10 un socket
  SEQPACKET: un nieto que herede la variable sin los descriptores no se
  confunde) y les pone FD_CLOEXEC. Lo del hijo va por encima del 64 en
  VENTANAS (`F_DUPFD_CLOEXEC`) antes de dup2: si no, el bloque de uno podía
  caer en el 10 y el primer dup2 lo pisaba (el segundo programa salía «por lo
  común»; se vio así).
- **Los puntos**, en un memfd del programa, sellado para que no encoja ni
  crezca (F_SEAL_SHRINK, GROW y SEAL), que se le pasa a VENTANAS por el
  socket (SCM_RIGHTS) con `{HV_M_BUFER, ranura, gen, ancho, alto}`; VENTANAS
  mira los sellos (`F_GET_SEALS`) y el tamaño antes de ponerlo (de solo
  leer), con MSG_CMSG_CLOEXEC, y cierra los descriptores de más.
- **Avisar** a VENTANAS: un mensaje `HV_M_AVISO` por el socket (sin esperar:
  si la cola está llena, ya tiene algo que mirar). **Cuando el programa
  acaba**, el socket se cierra y VENTANAS quita sus ventanas enseguida.
- VENTANAS **no se fía de nada de lo que lee de la memoria compartida**: lo
  puesto en cada cola es suyo (`ven.pon`: el `ev_toma` del programa solo
  puede dar «la cola, llena»), el tamaño de los búferes, del mensaje (de 1 a
  8.192 de lado), el menú emergente, copiado con su límite, el rectángulo
  sucio, recortado a la ventana, y el cerrojo de lo sucio (y el del
  portapapeles en los programas), con un límite de vueltas
  (`hv_toma_hasta`): un programa que no lo suelte ya no cuelga a VENTANAS.
  De los programas de antes, VENTANAS solo abre o borra `/hv-PID-N` con el
  pid del dueño (antes, el nombre que dijese el hueco, como uid 0), y mira
  que la memoria sea del tamaño dicho antes de ponerla.
- **Los programas de antes** (el Navegador hecho en el PC de Albinyana:
  incluye `so_hispa64.c`) siguen con los huecos del bloque común, que se
  queda para ellos, el tamaño de la pantalla y el portapapeles (que es de
  toda la sesión, como en cualquier sistema). Al rehacer el Navegador en el
  PC con este `so_hispa64.c`, pasa solo a lo suyo (su `ventana.c` usa
  `V[v].h`, que ahora apunta a su ranura). Hasta entonces, lo que se teclea
  en el Navegador lo podría leer otro programa de la sesión.
- La prueba: **MVENTANAS** (`programas/ventanas/mventanas.c`), el programa
  «malo»: mira los huecos del bloque común y prueba a abrir los búferes de
  los demás por su nombre. Con NOTAS abierta: «huecos de otros en lo común:
  0; búferes de otros abiertos: 0; el suyo: sí» (`aguante.py u2`). VENTANAS
  dice de cada ventana si va «por su socket: solo suya» o «en el bloque
  común».


### Las cifras (antes y después)

Con aguante.py medir, por UEFI con KVM, en el servidor (4 procesadores,
**cargado**: tres baterías de Hispa-64 a la vez, la carga entre 7 y 12): por
eso lo de QEMU en el anfitrión y lo de encender varían mucho de una vez a
otra (con 1 procesador salió al revés); lo de dentro de Hispa-64 (el
ocioso, los cambios de hilo, los futex, la memoria) no depende de eso.
«Antes»: la 0.13.2 con Estado64 (nada más), su primera entrada
(«escritorio»); «después»: esta rama, su primera entrada («escritorio
rapido»). Encender: desde que arranca QEMU (OVMF tarda de 10 a 20 s aquí, y
GRUB de 20 a 30 en leer los 61 MB de la unidad).

| | 2 GB, 4 proc.: antes | después | 4 GB, 4 proc.: antes | después | 2 GB, 2 proc.: antes | después | 2 GB, 1 proc.: antes | después |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Encender hasta el escritorio (s; el firmware y GRUB, aparte) | 34,1 | 29,6 | 33,0 | 30,9 | 37,2 | 27,6 | 33,6 | 28,6 |
| Del núcleo al escritorio (s) | 8,3 | 3,0 | 8,0 | 3,4 | 8,6 | 3,1 | 7,8 | 3,1 |
| Memoria usada en reposo (MB) | 304,3 | 240,6 | 308,4 | 244,7 | 304,0 | 240,3 | 303,8 | 240,1 |
| Con Pluma y Cuentas abiertos (MB) | 319,6 | 256,1 | 323,7 | 260,2 | 319,3 | 255,7 | 319,1 | 255,6 |
| Con el Navegador en la página pesada (MB) | — | 633,1 | 689,9 | 634,6 | 679,7 | 623,9 | 675,3 | 612,1 |
| Cargar la página pesada (s) | — | 22,4 | 21,9 | 23,7 | 19,3 | 19,4 | 22,2 | 22,7 |
| Ocioso en reposo (Hispa-64, %) | 99,5 | 99,6 | 99,6 | 99,6 | 99,1 | 99,2 | 98,6 | 98,5 |
| Cambios de hilo por segundo en reposo | 329 | 56 | 332 | 56 | 292 | 55 | 234 | 49 |
| Esperas de futex por segundo en reposo | 68 | 1 | 68 | 1 | 60 | 1 | 51 | 1 |
| QEMU en el anfitrión en reposo (% de un procesador) | 6,8 | 5,6 | 11,6 | 6,6 | 9,3 | 9,2 | 2,3 | 5,4 |
| QEMU con Pluma y Cuentas (%) | 7,2 | 5,7 | 8,3 | 8,2 | 7,0 | 8,4 | 2,7 | 5,2 |
| QEMU con el Navegador quieto (%) | — | 11,0 | 11,5 | 7,4 | 10,2 | 12,8 | 4,0 | 6,7 |

- **La imagen**: el CD, 79.618.048 → 79.632.384 octetos (lo mismo); el .vdi,
  75.501.568 (lo mismo); la unidad (lo de GRUB), 63,0 MB con xz (216 MB
  abiertos), lo mismo: la ligereza de aquí no quita nada.
- **Lo instalado**: lo mismo que la imagen más la casa (INSTALAR no cambia
  de tamaño).
- **La prueba de aguante corta** (la de la batería) y la larga: abajo.


### La batería (30/11, en el servidor)

`pruebas.sh` entera, con nice, en 215 minutos (con otras tres baterías de
Hispa-64 a la vez en los 4 procesadores del servidor: la carga entre 7 y
12): **187 bien, 15 mal**. De los 15:

- 13 son de tiempos (los mismos que dan, a la vez y en el mismo servidor,
  las baterías de la 0.13.3 y de su junta, que no llevan nada de esta rama):
  los tics que no llegan y lo que mide el reloj de ACPI sin HPET, las de 8
  procesadores y `-cpu max` (TCG), MRELOJ (dos lecturas del reloj a más de 5
  ms: «una lectura, 128.218 ns por musl» —la vCPU parada desde fuera—), el
  sonido con TCG (cortes), el CD por UEFI y las de KVM con 1 y 4
  procesadores (los mismos tics).
- «[etapa 12] la casa no crece en la memoria USB como debe»: lo que dice
  Hispa-64 está bien (la partición y el FAT32 crecen a 1,8 GB, «cerrada
  bien», montada 2 veces) y lo que falla es lo de fuera (sgdisk, fsck o
  hazcasa.py --mira); la imagen se borra al acabar y no se ha podido mirar.
  Puede ser la caché de bloques que crece al usarse (la casa crece en un
  arranque con muchos bloques del diario a la vez); **por mirar antes de
  juntar**: esa prueba sola, con el servidor tranquilo.
- «[estable] aguante»: la vuelta 2 suspende y, de vuelta, Control no llega
  (ver «Lo que queda»); desde entonces la de la batería no suspende
  (`--sins3`; S3 tiene su prueba). Con eso, en la imagen de la batería:
  «AGUANTE bien» en 10 minutos (8 vueltas, 0 pasos mal; de la 4 a la 8, los procesos, los hilos, los descriptores, el montón, /dev/shm, los sockets, las tuberías y las pilas, iguales; la hora, de -2 a -1 s; la memoria sin la caché, 251 → 253 MB: las tablas de páginas, abajo).

Lo de esta rama, en la batería, bien: medir («el escritorio a los 6,6 s
desde el núcleo; en reposo, 237 MB, el ocioso al 99,2 %, 56 cambios de hilo
por segundo»), U2 (MVENTANAS), el escritorio con cuentas de la etapa 13
(INSTALAR como uid 0 por su socket, la confirmación en la pantalla de
VENTANAS), las de la etapa 8 (Pluma, Cuentas, NOTAS), el Navegador de la
10 h y la 10 i (de los de antes, por el bloque común), S3 de la 11 a, la
caché de bloques en las de los discos, la red y TCP.

### Lo que quedaba, hecho (30/11, por la noche)

Los tres fallos que quedaron apuntados, con su causa de fondo:

**1. La fuga: las tablas de páginas del núcleo crecían sin parar.** Medido
por zonas (Estado64 dice ahora `tz=`: las tablas del núcleo según la zona
para la que se pidieron —el mapa directo, los dispositivos, los grandes del
montón, los descriptores, las pilas, lo demás—; `zona=`: lo gastado de la
zona de los grandes, los pedidos, los que han ido a un sitio ya usado, los
sitios libres y los perdidos; y `disp=`: lo gastado de la zona de los
dispositivos): en la 0.13.2 con la rama, cada vuelta del aguante (Pluma,
Cuentas y el Navegador) pide unos 7.500 bloques grandes al montón del núcleo
(las tuberías, los sockets, las tablas...), 304 MB de direcciones, y **las
152 tablas nuevas de cada vuelta son todas de esa zona** (de 143 a 295; las
de las otras cinco zonas, quietas: 9, 18, 30, 5 y 7). Era toda la fuga: ni
las tablas intermedias, ni mmap/munmap de los programas (sus tablas son de
su espacio y se devuelven con él), ni las pilas de los hilos (sus sitios ya
se reutilizaban). Y dos más pequeñas, de la zona de los dispositivos: la
tabla de MSI-X de cada aparato se ponía otra vez en cada `pon_msix` (el
xHCI, al volver de S3) y dos veces más en Suspende64 (al guardar y al
reponer): un GB de zona y dos tablas cada vez. El arreglo:

- **Monton64: los sitios se vuelven a usar.** Cada bloque grande ocupa un
  sitio de 2^k páginas (el menor en el que cabe con su página de guarda; la
  zona es de 8 TB: redondear no cuesta memoria, solo direcciones), y los
  sitios liberados de cada tamaño esperan en una fila (los nodos, de 32
  octetos, en páginas propias del montón). Un sitio se da a otro bloque solo
  cuando **la TLB de todos los procesadores se ha vaciado después de quitar
  sus páginas**: los de la cuarentena llevan el número del vaciado que se
  lleva sus marcos (`tlb_ini`, puesto con el cerrojo de la cuarentena) y
  valen cuando ha acabado uno de ese número o mayor (`tlb_hechas`); los de
  más de 128 páginas, que ya vaciaban la TLB al liberarse, enseguida. Sin
  juntar ni partir sitios (lo que dejaba a medias el intento de antes: uno
  pendiente junto a uno listo dejaba pendiente el conjunto): la zona y sus
  tablas crecen solo hasta lo más que haya habido a la vez de cada tamaño.
  Las tablas vacías no se devuelven (son las de ese máximo).
- **Pagina64.vacía_tlb(v, n)**: la TLB de todos, **también la del que
  llama**, con las interrupciones quitadas de principio a fin. `avisa_tlb`
  solo vacía la de los demás, y quien quitaba varias páginas con
  `desmapea_aquí` y avisaba al final podía cambiar de procesador a medias:
  el segundo se quedaba con las primeras en su TLB. Con sitios que se
  vuelven a usar eso es memoria pisada, y ya lo era (aunque muy difícil de
  ver) con las pilas de los hilos y las tablas de descriptores, cuyos sitios
  se reutilizaban: `desmapea`, `pila_suelta`, `suelta_trozo_fd` y el montón
  usan ahora `vacía_tlb`. (No toca Smp64: `derriba` ya atiende los avisos de
  otros mientras espera, con las interrupciones quitadas.)
- **Msi64.tabla_msix(i)**: la tabla de MSI-X de cada aparato, puesta una vez
  y guardada; la usan `pon_msix` y Suspende64.
- **Quien lo vigila**: en cada arranque con pruebas, `PrMem64.prueba_sitios`
  (1.800 bloques de 20 KB, 64 KB y 600 KB escritos y liberados: en la segunda
  mitad la zona crece 0 KB y las tablas, 0; «1634 en sitios ya usados»; la
  batería lo mira en la de 128 MB); y la prueba de aguante juzga ahora las
  tablas del núcleo (64 por hora como mucho), la zona de los grandes (32 MB
  por hora) y la de los dispositivos (nada).
- **Los números** (el mismo aguante, 2 GB y 4 procesadores, en el servidor):

  | | antes | después |
  |---|---:|---:|
  | Tablas de páginas del núcleo tras la vuelta 1 | 465 | 360 |
  | Tras la vuelta 2 | 617 | 362 |
  | Por vuelta, asentado | +152 | 0 a +3 (más programas a la vez) |
  | Zona de los grandes gastada por vuelta | 304 MB | 1 MB o menos |
  | Bloques grandes en sitios ya usados | 0 | el 96 % (41.365 de 42.985 a la vuelta 7) |

**2. Tras suspender (S3), Control no llegaba.** Con la traza nueva
(«teclado=traza»: cada código que llega, por el puerto serie) se ve que no
era Control: **al volver de S3 el teclado PS/2 mandaba el juego 2 de códigos
a pelo** (Ctrl+T: `14 2C F0 2C F0 14`, en vez de `1D 14 94 9D`), y Teclas64
entiende el juego 1: Ctrl (0x14) es la «t», y cada tecla, otra, dos veces.
La traducción al juego 1 la hace el 8042 (el bit 6 de su byte de órdenes),
la deja puesta el firmware al arrancar y **en el camino de vuelta de S3 el
firmware no toca el 8042**: en QEMU (`system_wakeup` reinicia los aparatos)
vuelve sin ella, y en los equipos cuyo 8042 pierde la corriente en S3,
igual. Como hace Linux (`i8042_controller_resume`): `Suspende64` lee el
byte de órdenes antes de dormir (con las interrupciones quitadas y los
demás procesadores parados: nadie más lee el 0x60) y lo repone al volver,
con el teclado puesto y mandando (0xAE y 0xF4): «Suspender: el teclado
PS/2, otra vez: el byte de órdenes del 8042, 0x67». Además,
`Teclas64.suelta_todo()` al volver: los modificadores, sueltos (lo que
estaba pulsado al dormirse no se suelta nunca), el 0xE0 a medias y la
repetición, fuera, y los LED, otra vez. «s3=sin8042» deja ver el fallo de
antes. Probado dos suspensiones seguidas, con y sin el arreglo: Ctrl+T, «a»,
«ñ» y «@» dan los mismos códigos antes y después. El aguante de la batería
vuelve a suspender (sin `--sins3`). Del teclado USB no era: en QEMU el
teclado del aguante es el PS/2 (la tableta sí es USB, y vuelve enumerada).

**3. «[etapa 12] la casa no crece en la memoria USB».** Repetida sola, falla
siempre y por lo mismo, y **no era Hispa-64, sino la prueba**: miraba que la
segunda vez no saliese « crece » en ninguna línea, y lo encontraba en la
línea nueva de esta rama, «la caché de bloques: hasta 15269 bloques de 4 KB
(59,6 MB; **crece al usarse**)». La casa crece bien (la partición y el
FAT32 a 1,8 GB; sgdisk, fsck.fat y hazcasa.py --mira, sin quejas; la segunda
vez, nada). Ahora mira solo las líneas de «Casa:». Sola, con el núcleo de
ahora: bien.

**Estado64, línea a línea**: el mutex de la consola de los programas se
toma y se suelta en cada línea ESTADO (un programa que escribe espera lo
que tarda una, no todas).

**Lo que sacó la prueba de aguante larga (y arreglado):**

- **VENTANAS: un programa se quedaba sin ventana, una vez de cada 700.** A
  la hora y media (vuelta 67, la ventana número 700 más o menos): «VENTANAS:
  no se puede poner el búfer de la ventana «Cuentas» ()», y Cuentas, en
  marcha pero sin ventana. Una carrera de lo de U2: el programa manda sus
  puntos por el socket (HV_M_BUFER) y enseguida pone el hueco LISTA; si lo
  hace justo entre `lee_clientes` y `mira_huecos` de una vuelta de VENTANAS
  (aquí, despierta por el minuto del reloj), VENTANAS ve el hueco LISTA sin
  haber leído aún el mensaje, y lo daba por malo para siempre. Ahora `nueva`
  lee el socket en el acto y, si aún no está, deja el hueco LISTA para la
  vuelta siguiente (hasta 3 s).
- **aguante.py y la tableta USB tras S3**: al volver de S3 el USB se enumera
  otra vez; lo que la prueba mandaba al ratón a medias, QEMU lo daba en 0,0
  (al reiniciarse la tableta olvida su posición) y el menú no se abría. Solo
  en el PC, más rápido que el servidor. La prueba espera ahora a «todo en
  marcha otra vez» y a «USB: se ha enchufado». No es de Hispa-64.

**El PC de Albinyana (para las baterías y la prueba larga) y GRUB 2.14.** El
PC lleva Ubuntu 26.04: GRUB 2.14, QEMU 10.2, OVMF 2025.11 y NASM 3.01 (el
servidor: GRUB 2.12, QEMU 8.2 y NASM 2.16.01). Dos cosas:

- GRUB 2.14 ya no trae `efi_uga`: imagen.sh y hazins.sh lo quitan de la
  lista si no está.
- **El BOOTX64.EFI hecho con ese GRUB 2.14 se cae en OVMF (#PF) si la
  máquina tiene un xHCI con algo enchufado** (la tableta USB de la prueba):
  «X64 Exception Type - 0E», nada más empezar GRUB. Con el GRUB 2.12 del
  servidor en la misma imagen, bien. No es de Hispa-64 (GRUB no llega a
  cargar el núcleo), pero **las imágenes que se publican hay que hacerlas
  con GRUB 2.12** (las del servidor) hasta mirarlo. En el PC, las pruebas
  de esta rama corren con el GRUB 2.12 del servidor puesto encima en un
  espacio de montajes propio (sin tocar el PC).

**La prueba de aguante larga, con todo lo de arriba** (`aguante.py soak`, 3
horas, en el PC de Albinyana con KVM, 2 GB y 4 procesadores, suspendiendo
cada cuatro vueltas): **138 vueltas en 184 minutos** (Pluma, Cuentas y el
Navegador cada una; la consola 46 veces; **34 suspensiones**), sin nada
colgado ni parado.

| | vuelta 1 | vuelta 4 | vuelta 69 | vuelta 138 |
|---|---:|---:|---:|---:|
| Memoria usada sin la caché (MB) | 254,1 | 249,8 | 255,5 | 249,4 |
| Tablas de páginas del núcleo | 364 | 368 | 370 | 372 |
| Zona de los grandes gastada (MB) | 79 | 83 | 88 | 91 |
| Bloques grandes pedidos (en sitios ya usados) | 9.589 | 32.784 | 547.327 | 1.095.644 (1.093.249: el 99,8 %) |
| Montón del núcleo (KB) | 6.738 | 6.749 | 6.749 | 6.749 |
| Hilos, procesos, pilas | 14, 1, 31 | 15, 2, 32 | 15, 2, 32 | 15, 2, 32 |
| Abiertos, /dev/shm, tuberías, sockets | 0, 1, 1, 0 | igual | igual | igual |
| Zona de los dispositivos (GB) | 9 | 9 | 9 | 9 |

Las rectas, por hora (de la vuelta 4 a la 138): la memoria, -0,0 MB; el
montón, 0; los hilos, los procesos, lo abierto, /dev/shm, las tuberías, los
sockets y las pilas, 0; **las tablas de páginas del núcleo, 1,2 por hora**
(antes, unas 7.000 con el mismo uso); la zona de los grandes, 2,3 MB por
hora (tamaños que aún no se habían pedido a la vez). El juicio dice «MAL»
por tres pasos (de unos 600) y por la hora:

- **El Navegador se cierra solo, 2 veces de 138** (vueltas 68 y 138): justo
  después de «cargada https://hispados.es/», al abrir la pestaña nueva
  (Ctrl+T), su ventana se va («la cierra el programa») y todos sus procesos
  acaban, sin una línea del núcleo (no es un fallo de página ni falta de
  memoria: esos se dicen) ni de Ladybird (solo «WebContent: Handling message
  while connection closed: DidLoseCompositor» de sus dos WebContent). Es el
  Navegador de antes (el hecho en el PC, por el bloque común). **Sin
  aclarar**: abajo, en lo que queda.
- **Una espera de la prueba** (vuelta 122): «todo en marcha otra vez» salió
  mezclado letra a letra con una línea ESTADO (el hilo de suspender y el de
  Estado64 escribiendo a la vez por el puerto serie; 1 de 31). No es un
  fallo de Hispa-64: aguante.py da ahora por bueno también que Estado64
  siga diciendo líneas enteras, y `estado()` no se fía de una línea
  estropeada.
- **La hora se va tras suspender: 6 s en 34 suspensiones** (de -3 a -9 s
  frente al anfitrión; sin suspender, quieta). Al volver se suma lo dormido
  en segundos enteros del CMOS: cada vez se gana o se pierde hasta un
  segundo, y se acumula. Pequeño, pero de verdad: abajo.

Y dos arreglos más del juicio, que en un equipo rápido daba fugas que no
hay: el aguante de la batería hace al menos 9 vueltas (con 6 en 8 minutos no
había cuatro después de la de la consola, y contaba como fuga el escritorio
que pasa a ser hijo del intérprete); y la recta de la memoria, en corridas
de minutos, solo cuenta si el último tercio está 4 MB por encima del primero
(baila 3 MB de una vuelta a otra). Las dos corridas largas de antes (91 y 71
minutos, 68 y 54 vueltas, cortadas para arreglar lo de VENTANAS y lo de la
prueba): lo mismo, las tablas de 362 a 370 y de 364 a 371.

**La batería** (pruebas.sh entera, en el PC de Albinyana, 1 h 55 min): **186
bien, 16 mal**; con el aguante de la batería repetido después con su
arreglo, bien (9 vueltas, 0 pasos mal, las tablas 368 → 368). Ninguno de los
16 es de carga (en el PC no hay prisa: las de tiempos del servidor —los tics,
MRELOJ, el sonido con TCG, las de 8 procesadores— salen todas bien) **ni del
núcleo**: 15 son del PC (otra NASM, otro QEMU, otro OVMF que el servidor),
los mismos que dan allí las baterías de las otras ramas, y 1 del juicio de
la prueba:

| Qué | Por qué (en el PC) |
|---|---|
| los octetos del trampolín no son los de NASM | NASM 3.01 (el servidor, 2.16.01) |
| I2C-HID con las tablas del ASUS (124) | con QEMU 10.2 y esos `-acpitable`, «no se encuentra la RSDP» |
| 3 por UEFI con `-cpu max` (TCG) | QEMU 10.2 |
| la red por USB | QEMU 10.2 da la MAC 52:54:00:12:34:56; la prueba espera la 40:54... de QEMU 8.2 |
| suspender (S3), código 1 | QEMU 10.2 se cae o no arranca con el teclado y la tableta USB a la vez en el xHCI; **con el teclado USB solo, repetida a mano: bien** (código 85, de vuelta, los 4 procesadores, el disco de la casa) |
| el escritorio con cuentas (139) | QEMU 10.2 se cae (SIGSEGV de QEMU) |
| INSTALAR desde el escritorio, sin la memoria, el núcleo que no arranca, la casa crece en la memoria USB | OVMF 2025.11 no arranca del disco USB («BdsDxe: failed to load Boot0002 UEFI QEMU USB HARDDRIVE») y arranca lo otro; la de la casa, **sola en el servidor con QEMU 8.2: bien** |
| por UEFI, la casa de la imagen (124) | el firmware no llega a arrancar nada (ni «BdsDxe»); repetida a mano, unas veces arranca y otras no, con la misma imagen (sana: fsck.fat y sgdisk, bien) |
| hazclave.sh y lo instalado con Secure Boot | las herramientas de firma del PC |
| [estable] aguante | el juicio, con 6 vueltas (arreglado: arriba) |

Queda por pasar la batería en el servidor (QEMU 8.2, GRUB 2.12 y NASM
2.16.01, los de siempre) cuando esté libre: allí se vio ya, sola, la de la
casa, y el aguante de 25 minutos con S3 (10 vueltas, bien).


### Lo que queda

- (**Hecho, sección 53**: era `poll` sin plazo, que volvía con 0.) **El Navegador se cierra solo al abrir una pestaña (2 de 138 vueltas).**
  Sin mensaje de nadie: una señal con su acción de siempre (SIGPIPE,
  SIGTERM, abort) no se dice en ninguna parte. Lo primero: que el núcleo lo
  pueda decir («traza=senales»: qué programa acaba, con qué señal o código),
  y la prueba de aguante con eso; y rehacer el Navegador con el
  `so_hispa64.c` de U2 (va aún por el bloque común).
- (**Hecho, sección 53**.) **La hora tras suspender**: en vez de sumar los segundos enteros del CMOS
  cada vez (el error se acumula: 6 s en 34 suspensiones), acotar la hora
  con el CMOS al volver (la relación entre la hora y el CMOS de la primera
  suspensión: lo sumado no puede irse más de 1 s de ella), o esperar al
  cambio de segundo; y deshacer esa relación cuando NTP o el usuario pongan
  la hora.
- **El puerto serie, letra a letra**: lo que escriben dos hilos del núcleo a
  la vez se mezcla (Estado64 y el de suspender). Un cerrojo por línea en
  `escribir` del núcleo (o que Estado64 calle mientras se suspende).
- **Las tablas de páginas vacías no se devuelven**: con los sitios que se
  vuelven a usar ya no crecen con el uso (1,2 por hora), pero las de un
  pico (muchos bloques grandes a la vez) se quedan.
- **GRUB 2.14 y un xHCI**: el BOOTX64.EFI hecho con GRUB 2.14 se cae en OVMF
  (arriba). Las imágenes, con GRUB 2.12 hasta mirarlo.
- **La batería en el servidor**, con sus herramientas de siempre (arriba).
- **Ctrl y el Navegador de antes**: el Navegador (hecho en el PC) mira
  Control con `so_control()` (el nivel de ahora, del bloque común), no con
  el suceso: si tarda más de lo que se tiene pulsado, Ctrl+tecla le llega
  sin Control. Al rehacerlo con `so_hispa64.c` de U2, que use `mods` del
  suceso.
- **La unidad perezosa (lo que más pesa en la memoria).** GRUB carga siempre los 25 módulos
  (61 MB con xz, 216 MB abiertos) y se quedan en la memoria: de los 240 MB
  usados en reposo, unos 216 son la unidad, y casi todo es del navegador
  (liblagom-web 84 MB, libh64terceros 48 MB, las otras liblagom 52 MB...),
  se abra o no. Y en QEMU, GRUB tarda 27 s en leerlos (con el servidor
  cargado; sin comprimir, 217 MB, no es más rápido: 32 s; lo que cuesta es
  leer, no descomprimir). Lo de fondo: que GRUB cargue solo lo del
  escritorio y la oficina, y el núcleo traiga lo del navegador del disco
  (sin comprimir, en la partición del sistema) a la unidad la primera vez
  que se arranque NAVEGADOR (con la lista firmada de SB-2, comprobando su
  SHA-256). Desde un CD (el núcleo no lee CD), como ahora. Unos 150 MB
  menos en reposo y unos 20 s menos al encender, en QEMU.
- **El tic sin ocioso.** En reposo, cada procesador sigue con su tic de 100
  por segundo (400 por segundo con 4): QEMU sigue entre el 5 y el 8 % de un
  procesador del anfitrión (con el servidor cargado) con Hispa-64 al 99,5 %
  ocioso. Lo de fondo: parar el tic del procesador ocioso hasta el próximo
  plazo (como NO_HZ_IDLE de Linux): en `apic64.cas` y `hilos64.cas`, que no
  se tocan en esta rama (los junta la 0.13.3); después de juntarla.
- **Lo que aún despierta en reposo** (56 cambios de hilo por segundo): el
  vigía del USB (10 veces por segundo, con MSI-X), el hilo «acpi» (4: los
  avisos de ACPICA; con la SCI se podría esperar a ella), la pantalla (4),
  el hilo principal (4), la red (2), el vaciador y la casa (1 y 1).
- **U2 del todo**: rehacer el Navegador en el PC de Albinyana con este
  `so_hispa64.c` (pasa solo a su socket y su bloque); entonces, quitar los
  huecos del bloque común para los programas (y el hilo del futex de
  VENTANAS).
- **La prueba larga**: aquí, con el servidor cargado (otras tres baterías a
  la vez), la más larga que ha salido entera es de 16 minutos sin suspender
  (`--sins3`): 12 vueltas (Pluma, Cuentas y el Navegador cada una, y la
  consola cada tres), sin un paso mal ni nada colgado; los procesos, los
  hilos, los descriptores, el montón del núcleo (6.749 KB, 64 bloques),
  /dev/shm, los sockets, las tuberías, las pilas y /tmp, iguales de la vuelta
  4 a la 12; la hora, a -2 s todo el rato (no se va); la memoria, unos 9 MB
  más (41 MB por hora en la recta: las tablas de páginas, arriba). `aguante.sh 8` en el PC de
  Albinyana (sin el servidor cargado) y en el taller, en un equipo de
  verdad (con «estado=30» en la línea: el puerto serie, si lo hay).
- Las líneas ESTADO, con el escritorio, van enteras; en la consola de texto
  se meten en lo que se teclea (el eco de la terminal no pasa por el mutex
  de la consola): con «estado=», mejor desde el escritorio.

## 38. La Oficina 64: la oficina de hoy (30/11/2026, rama `h64-oficina`)

Lo pidió Carlos: «La suite oficina estilo 64 bits. Cada arquitectura se
supone que tiene que mejorar en servicios como en estética». Hasta ahora
Hispa-64 llevaba la oficina de Hispa-Pentium tal cual (sección 14: Pluma 2 y
Cuentas 2 con `so_hispa64.c`), con su cara de Windows XP: la barra de menús y
dos barras de botones de colores. Las gamas de la familia son 8086 = el DOS de
los 80, 386 = DOS 6.22 y Ventanas, 486 = Windows 95/98, Pentium = Windows XP y
**Hispa-64 = el PC de hoy**: su oficina tiene que estar a la altura de un PC
de hoy, por encima de la de Pentium. Esta sección es el diseño (lo que mejora
y en qué orden), cómo se ha organizado el código para no romper la de
Pentium, y la primera tanda, hecha.

### El diseño: qué mejora respecto a la de Pentium

**La estética.** Un aspecto propio, de hoy, sin copiar el de nadie (ni los
nombres, ni los iconos, ni la disposición de la oficina de Microsoft):

| | Hispa-Pentium (estilo XP) | La Oficina 64 |
|---|---|---|
| Arriba | barra de menús + dos barras de iconos de colores | **la cinta**: una fila de pestañas con nombres propios y, debajo, una sola fila de botones de esa pestaña, con icono y nombre en los de más uso; a la derecha de las pestañas, **los rápidos** (guardar, deshacer, rehacer, el PDF al momento, claro u oscuro y la ayuda), que se ven siempre |
| Los menús de siempre | arriba | dentro de cada pestaña, al final («Archivo ▾», «Edición ▾», «Formato ▾»...), y con Alt+letra como siempre: no se pierde nada de lo que había |
| Lo que no cabe | se cortaba | pasa a «»», un menú con sus nombres (la ventana estrecha, la letra grande) |
| Los botones | con relieve, degradados | planos, con las esquinas redondeadas; lo encendido, con un fondo, un borde y **una raya gruesa debajo** |
| Los iconos | de muchos colores | **de una tinta y un acento** (los mismos dibujos, vectoriales, a cualquier tamaño: lo gris pasa a la tinta del tema y lo de color al acento); en el oscuro se dan la vuelta solos |
| Los cuadros | con la barra del título azul con degradado | una tarjeta plana con sombra suave; el título en negrita con una raya del acento a la izquierda |
| La regla, las barras de desplazamiento, la de estado | con cajas y marcos | planas: la regla redondeada; las barras, una píldora fina; la de estado, con los trozos separados por un punto medio |
| La mesa de Pluma | gris azulado con la página enmarcada | gris claro (u oscuro) con la página sin marco y una sombra suave |
| La hoja de Cuentas | las cabeceras hundidas | planas; la fila y la columna de la celda activa, en negrita y con una raya del acento del lado de las celdas; las hojas de abajo, pestañas planas con la activa marcada arriba |
| Claro y oscuro | — | **los dos**, con un botón (☾) que vale para toda la oficina y se guarda; en el oscuro, la página de Pluma sigue blanca (es papel: lo que sale impreso), y las celdas de Cuentas sin relleno se vuelven oscuras con la letra clara (las de un relleno propio lo guardan; y un color de letra o de borde que no se leería sobre el fondo oscuro —el negro de un .XLSX— pasa a la tinta del tema) |
| La letra | 13 puntos, siempre | **a la escala de la pantalla**: 14 hasta 999 de alto, 16 hasta 1299 (1920 × 1080), 20 hasta 1799 (2560 × 1440), 24 en 4K; con A− y A+ en «Ver» (de 11 a 24, guardada) |

Carlos es daltónico: **nada se distingue solo por el color**. La pestaña
elegida va en negrita y con una raya; lo encendido, con su raya; el foco, con
un borde grueso; la celda activa, con un marco grueso; las faltas, con el
trazo ondulado (una forma); el aspecto oscuro, con su icono. Y el contraste
se **mide** (las WCAG 2: 4,5:1 el texto, 3:1 los bordes, el foco y lo que se
pulsa), con la prueba de los temas (`comun/prueba_tema.c`): en el claro, el
texto con menos contraste está a 4,99:1; en el oscuro, a 5,64:1.

| El color | Claro | Oscuro |
|---|---|---|
| Las pestañas | `#EEF1F5` | `#17191D` |
| Los botones, la barra de estado | `#FBFCFD` | `#1F2329` |
| Los cuadros, la superficie | `#FFFFFF` | `#262B32` |
| La tinta | `#1A212B` | `#E6EAF0` |
| La tinta de lo secundario | `#5D6876` | `#9AA4B2` |
| El borde de lo que se pulsa | `#767F8C` | `#8B95A3` |
| El acento (el foco, lo elegido) | `#1F5FC4` | `#74AAFF` |
| La mesa de Pluma | `#E4E7EC` | `#121417` |
| Las celdas, su letra | `#FFFFFF`, negro | `#1A1D22`, `#E2E6EB` |

(El azul del acento se distingue bien también con deuteranopía y protanopía;
DeepSeek, preguntado aparte, propuso una paleta parecida y lo mismo para la
página blanca en el oscuro y para las celdas.)

**Los servicios**, por lo que más usa una oficina pequeña o una asociación
(las cartas, las circulares, las listas de socios y las cuotas, mandarlo
todo en PDF) y por lo que más duele perder:

| Prioridad | El servicio | Tanda |
|---|---|---|
| 1 | **Guardado automático y recuperar tras un cierre** (que no se pierda nada: un fallo, se va la luz, se cierra sin querer) | **la 1.ª, hecho** |
| 2 | **Exportar a PDF** (ya estaba: ahora, además, **al momento**, al lado del documento con su nombre, desde los rápidos) | **la 1.ª, hecho** |
| 3 | **El corrector de español mientras se escribe** (en Pluma ya estaba pero en Hispa-64 no tenía el diccionario; ahora va en la unidad; las palabras propias, las mismas para Pluma y Cuentas; y **Cuentas** subraya las faltas de las celdas de texto) | **la 1.ª, hecho** |
| 4 | Imprimir por IPP (ya está desde la etapa 11 a: «Imprimir» de la cinta) | ya estaba |
| 5 | Abrir y guardar .DOCX, .XLSX, .ODT y .ODS con más fidelidad (lo que más se nota: las listas de varios niveles y su numeración, las secciones con encabezados y pies distintos, las tablas con celdas unidas y anchos, las imágenes flotantes, los cuadros de texto, las notas al pie; en las hojas, el formato condicional, los formatos de número propios, la validación, las celdas combinadas, el área de impresión) y avisar de lo que no se puede guardar | la 2.ª |
| 6 | Plantillas (carta, circular, convocatoria y acta; lista de socios, cuotas, caja), con «Nuevo» que las ofrece | la 2.ª |
| 7 | El historial de versiones de cada documento (las copias que ya deja el guardado automático, guardadas con su fecha al guardar; volver a una) | la 2.ª |
| 8 | Sinónimos en español (el diccionario de sinónimos libre de LibreOffice, como el corrector) | la 2.ª |
| 9 | Buscar en todos los documentos (por el texto de dentro, con un índice) | la 3.ª |
| 10 | Comentarios y control de cambios (Pluma; Cuentas ya tiene comentarios) | la 3.ª |
| 11 | Más gráficos en Cuentas (ya hay de columnas, barras, líneas, sectores y dispersión: faltan los de áreas, los combinados y que se lean y guarden en .XLSX) | la 3.ª |
| 12 | Presentaciones (abrir, hacer y guardar .PPTX y .ODP) y el lector de PDF con ventana | más adelante |

### El código: la de Pentium no cambia

Lo más limpio es **un solo código** (los formatos, la maqueta, las fórmulas,
los arreglos valen para las dos gamas) con **dos capas** encima:

- **El tema, en tiempo de ejecución** (`comun/tema.h`, la tabla en `ui.c`):
  los colores de `ui.h` (`UI_FONDO`, `UI_TINTA`...) ya no son constantes,
  son los del tema de ahora (`ui_t->fondo`...). Hay tres: el **clásico**
  (los colores de Hispa-Pentium, punto por punto), el **claro de hoy** y el
  **oscuro de hoy**. Si un programa no pide otro, manda el clásico: así
  Hispa-Pentium, Pintura y el Navegador (que también usa `ui.c`) se ven
  igual que antes. Lo prueba `prueba_tema.c` (los colores del clásico) y la
  batería de Pluma, Cuentas y Pintura de Hispa-Pentium.
- **La capa de hoy, al compilar** (`OFI_HOY`): la cinta (`comun/cinta.c`), los
  ajustes, el guardado automático y la recuperación (`comun/hoy.c`) y, en
  Cuentas, el corrector (`comun/orto.c`) van en `fuentes_hoy.lst`, que solo
  leen `hazventanas.sh` (Hispa-64) y `anfitrion.sh` (Linux, las pruebas); y
  lo de Pluma y Cuentas que los usa va entre `#ifdef OFI_HOY`. `hacer.sh` de
  Hispa-Pentium no lo define: **PLUMA.BIN y CUENTAS.BIN no llevan nada
  nuevo** (lo de hoy usa POSIX, que allí no hay). En el anfitrión, sin
  `OFI_TEMA` sale el clásico (las pruebas de Hispa-Pentium, con sus guiones y
  sus coordenadas, siguen igual); con `OFI_TEMA=claro`, `oscuro` u `hoy` (el
  de los ajustes), el de hoy.
- Lo que pinta Pluma y Cuentas de su parte (la mesa, la hoja, las
  cabeceras, el editor de la celda) pregunta `ui_hoy()` y el tema; con el
  clásico, lo de siempre. Las celdas de Cuentas llevan el tema por
  `trozo_hoja` (`tema`, `fondo_auto`, `tinta_auto`, `orto`), que el PDF no
  pone: **lo impreso y el PDF salen siempre en papel blanco**.

Se descartó un «fork» de la oficina para 64 bits (dos códigos que se
separan: cada arreglo, dos veces) y un tema solo de colores (no da la cinta
ni la escala). Lo del núcleo y del compositor no se ha tocado.

### Lo hecho (la primera tanda)

- **La cinta** de Pluma: *Documento* (nuevo, abrir, guardar, guardar como,
  exportar a PDF, imprimir, vista previa, página, propiedades, Archivo ▾),
  *Redactar* (pegar, cortar, copiar, copiar formato; estilo, fuente,
  tamaño; negrita, cursiva, subrayado, color, resaltar; alinear; numeración,
  viñetas, sangrías; Edición ▾, Formato ▾), *Añadir* (tabla, imagen, salto de
  página, símbolo, fecha, campo, encabezado y pie, otro documento), *Tabla*,
  *Revisar* (ortografía, «al escribir», idioma, contar, buscar, reemplazar,
  ir a) y *Ver* (zoom, vista previa, marcas, regla, pantalla completa,
  oscuro, A−, A+). La de Cuentas: *Libro*, *Celdas* (lo de formato: fuente,
  N K S, alinear, combinar, bordes, relleno, color, moneda, porcentaje,
  millares, decimales), *Calcular* (suma, función, nombre, calcular ahora,
  ver las fórmulas, formato condicional), *Añadir* (gráfico, comentario,
  filas, columnas, celdas, hoja, salto), *Datos* (ordenar, filtro, mostrar
  todo, buscar, reemplazar, ir a) y *Ver* (con «Ortografía»: subrayar las
  faltas). Pulsar la pestaña elegida pliega los botones (como «Barras de
  herramientas»).
- **El tema claro y el oscuro**, la letra a la escala, A− y A+: en
  `$HOME/.config/oficina/ajustes.txt` (`tema=oscuro`, `letra=16`), los mismos
  para Pluma y Cuentas. `PLUMA --oscuro ARCHIVO` (y `--claro`), para esa vez.
- **El guardado automático**: 5 s después del último cambio, o al minuto de
  cambios seguidos, una copia en el formato propio (.PLU, .HOJ: no pierde
  nada) en `$HOME/.config/oficina/recupera/` (sin casa, `/tmp/oficina-UID`),
  con su `.inf` (de qué documento es, su formato, cuándo). **El documento no
  se toca nunca** solo. El programa espera con un plazo
  (`so_lee_suceso_plazo`, nueva: en Hispa-64 el futex de la cola de sucesos
  con su tiempo; en el anfitrión, el guion con «pasa N»), sin mirar sin
  parar. La copia se borra al guardar, y al salir sin guardar porque se ha
  dicho «No guardar».
- **La recuperación**: al abrir Pluma o Cuentas, si hay una copia de un
  programa que ya no está (un cierre de golpe), lo dice sin asustar
  («Pluma guardó *carta.odt* hoy a las 11:32, pero no llegó a guardarse con
  su nombre (se cerró antes). ¿Quiere abrir esa copia?») con tres botones:
  **Abrir la copia** (como estaba; con su nombre y su formato de antes, sin
  guardar todavía), **Ahora no** (se ofrece la próxima vez) y **Tirarla**.
- **El PDF al momento** (el botón PDF de los rápidos): al lado del
  documento, con su nombre y `.pdf`, sin preguntar; si aún no tiene nombre,
  el cuadro de exportar.
- **El corrector**: `DICCIO.DAT` va en la unidad (`/DICCIO.DAT`, 454 KB, el
  de la oficina de Hispa-386; su licencia, en `docs/ORTOGRAFIA.md`); Pluma y
  Cuentas lo cargan de ahí (o de `/sistema/oficina/`). Las palabras propias
  («Añadir al diccionario»), en `$HOME/.config/oficina/propias.txt`, las
  mismas para los dos (antes, en Documentos). Cuentas subraya con el trazo
  ondulado las faltas de las celdas de texto (en la pantalla, no en el PDF),
  con «Ortografía» en *Ver* para quitarlo.

| Archivo | Qué |
|---|---|
| `nucleo32/oficina/comun/tema.h` (nuevo), `ui.h`, `ui.c` | los temas (el clásico, el claro y el oscuro de hoy), el contraste de las WCAG, la escala; los colores de `ui.h`, del tema; el estilo de hoy de las barras, la regla, las barras de desplazamiento, la de estado y los cuadros (con `OFI_HOY`) |
| `comun/cinta.h`, `cinta.c` (nuevos) | la cinta, los botones de hoy, «»», `ui_cinta_dice` (dónde está cada cosa, para las pruebas) |
| `comun/hoy.h`, `hoy.c` (nuevos) | los ajustes, el guardado automático y la recuperación, el diccionario y las palabras propias |
| `comun/iconos.c` | los iconos de una tinta y un acento (con el tema de hoy); dos nuevos: el aspecto (☾) y recuperar |
| `comun/so.h`, `so_hispa64.c`, `so_anfitrion.c` | `so_lee_suceso_plazo`; en el anfitrión, «pasa N» en los guiones |
| `pluma/ventana.c`, `ventana.h`, `dialogos.c`, `vista.c`, `orto_pluma.c`, `principal.c`, `fuentes_hoy.lst` (nuevo) | la cinta de Pluma, el guardado automático, «Recuperar un documento», la mesa y la página de hoy, el diccionario de la unidad, `--oscuro` |
| `cuentas/ventana.c`, `ventana.h`, `dialogos.c`, `vista.c`, `celdas.c`, `celdas.h`, `principal.c`, `fuentes_hoy.lst` (nuevo) | lo mismo en Cuentas; las celdas del tema y las faltas de las celdas de texto |
| `comun/prueba_tema.c`, `oficina/pruebas_hoy.sh` (nuevos) | las pruebas en el anfitrión (abajo) |
| `nucleo64/programas/hazventanas.sh`, `imagen.sh` | la oficina con `OFI_HOY` y `fuentes_hoy.lst` (sus objetos, aparte: `ventanas-obj/ofi64`); `DICCIO.DAT` en la unidad |
| `nucleo64/capturas_oficina.sh` (nuevo) | los pantallazos de Pluma y Cuentas en QEMU, para Carlos |
| `nucleo64/pruebas.sh` | la etapa 8, con la oficina de hoy; y «[Oficina 64]», `pruebas_hoy.sh` |

### Cómo se ha probado

- **En el anfitrión** (`oficina/pruebas_hoy.sh`, con ASan y UBSan; la
  batería lo pasa como «[Oficina 64] en el anfitrión»): **10 bien y 0 mal**.
  Los temas: 74 comprobaciones del contraste y de la tabla (el texto con
  menos contraste, 4,99:1 en el claro y 5,64:1 en el oscuro; el tirador de
  las barras de desplazamiento salió a 2,70:1 la primera vez y se oscureció
  hasta 3,02:1). Pluma: la cinta, la falta subrayada, la copia a los 5 s
  (con «pasa 6» en el guion), cerrada de golpe (el guion se acaba con el
  cuadro de guardar abierto: el programa sale con el código 3), la vez
  siguiente «Recuperar un documento» → «Abrir la copia» → Ctrl+G: el texto
  en `recuperada.PLU` y la carpeta de recuperación vacía; la pestaña *Ver* y
  el botón del aspecto (oscuro, en `ajustes.txt`, y la vez siguiente
  oscuro); en 800 × 600, «»» con lo que no cabe; el PDF al momento
  (`pdftotext` lo lee). Cuentas: el oscuro (las celdas, la letra clara, las
  faltas de «llamarr» y «biene»), la copia, la recuperación y lo guardado
  (`--valores`). Y sin `OFI_TEMA`, el clásico (la barra de menús de
  siempre, sin cinta ni ajustes). Salieron y se arreglaron: un puntero de
  las celdas a la pila de una pintada anterior (ASan, *stack-use-after-return*
  al medir: ahora es una copia) y `pdf.sh` de Cuentas, que no enlazaba lo de
  `fuentes_hoy.lst`.
- **Hispa-Pentium sin cambios** (en este árbol, con lo común nuevo):
  `SOLO=pluma` 85 bien y 0 mal, `SOLO=cuentas` 91 y 0 (los mismos que en
  `d9f23464`), `SOLO=pintura` 79 y 1 (en `d9f23464`, 78 y 2: «en un Atom»,
  el tiempo con el servidor cargado, falla en los dos). PLUMA.BIN pasa de
  688.512 a 690.752 octetos (la tabla de los temas y los colores por el
  tema), CUENTAS.BIN de 824.544 a 827.240 y PINTURA.BIN de 518.732 a
  520.272: sin la capa de hoy.
- **En Hispa-64 de verdad** (QEMU, q35, UEFI, KVM, `capturas_oficina.sh`):
  Pluma y Cuentas con la cinta, «tema claro, letra 14», el corrector con
  `/DICCIO.DAT` (en la de antes, sin diccionario: ni una falta subrayada) y
  con `--oscuro`. La etapa 8 de la batería mira ahora también la cinta, el
  tema y el diccionario, con los sitios nuevos de la letra y las celdas en
  sus pantallazos.
- **La batería entera** (`pruebas.sh`, KVM, con `nice`): una pasada en el servidor, con
  carga 10-12 (cinco baterías de otras ramas a la vez), parada a las 20:30
  cuando Carlos pidió llevar lo pesado al PC de Albinyana: **138 bien y 5
  mal** de las primeras 143 (de unas 200). Lo de la oficina, **todo bien**:
  la etapa 8 (Pluma y Cuentas desde el menú Inicio, con los sitios nuevos),
  «[Oficina 64] Pluma y Cuentas con el aspecto de hoy en Hispa-64» y
  «[Oficina 64] en el anfitrión» (10 y 0). Los 5 mal son de tiempos con el
  servidor cargado y no tocan nada de esta rama: la etapa 2 sin HPET (93
  tics en 1 s), MRELOJ dentro de la etapa 5 por SATA (gettimeofday frente a
  REALTIME, sin KVM), el plazo de TCP de la 0.13.1 (258 ms de 200), y
  LibJS/Ladybird sin ventana y la WebCrypto (se acabó su plazo de 900 s). La
  pasada entera se lanzó en el PC de Albinyana (~/h64/h64-oficina), pero
  no vale: 99 bien y 95 mal en 4 h 32 min porque el build copiado lleva
  rutas del servidor (musl-gcc.specs de /root/proyectos/... sin permiso
  para la cuenta de carlos: no se hacen los programas, ni la imagen de la
  etapa 8) y sin KVM (la cuenta no está en el grupo kvm y no se pudo usar
  sudo). Aun así, allí también «[Oficina 64] en el anfitrión»: 10 bien y 0
  mal. Para pasarla entera en el PC hace falta un musl hecho allí (o el
  build con sus rutas) y KVM.

Los pantallazos para Carlos, en
`/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Oficina64-1/` (con su
LEEME.TXT): Pluma y Cuentas antes y después, claro y oscuro (de Hispa-64 en
QEMU), y la recuperación, la pestaña *Ver* y la letra en una pantalla de
1920 × 1080 (del anfitrión).

### Lo que queda para la tanda siguiente

- Los servicios de la 2.ª tanda (la tabla de arriba): la fidelidad de
  .DOCX y .XLSX, las plantillas, el historial de versiones y los sinónimos.
- **Los cuadros a la escala**: la letra crece, pero los cuadros tienen sus
  medidas en puntos de pantalla de siempre (caben hasta la letra 16; con 20
  o 24 algunos se quedan justos). Pasarlos a `ui_esc()`.
- Los menús emergentes los pinta VENTANAS (el compositor): siguen con su
  aspecto de antes y sin el oscuro. Hace falta que el protocolo lleve el
  tema (un cambio del compositor: se deja para cuando se junte con
  `h64-estable`).
- Pintura y Notas con la cinta y el tema; el Navegador, con el oscuro.
- La escala por los DPI de verdad (el EDID dice lo que mide la pantalla):
  hoy, por lo alto de la pantalla, con A− y A+.

## 39. Las memorias USB en caliente y expulsar (30/11/2026, rama `h64-archivos`)

Para el explorador Archivos (EQUIPO) y los Ajustes de la tanda 2: hasta ahora
una memoria USB enchufada después de arrancar se enumeraba, pero su disco no
salía hasta el arranque siguiente (sección 12, «Lo que queda»), y no había
forma de quitarla con seguridad.

### Las decisiones

- **Enchufar**: el vigía USB, al enumerar un aparato nuevo, le pregunta a
  Usbalm64 si es una memoria (INQUIRY, TEST UNIT READY, READ CAPACITY, como
  al arrancar) y, si lo es, llama a **Caliente64**: el disco a Discos64
  («usbK», con su tabla: «usbKpN») y sus volúmenes al VFS (/usbK o
  /usbKpN), con lo que dicen por el puerto serie («Discos: se ha enchufado
  usb0: …», «Discos: montado /usb0p1: FAT32 «USBFAT», …»). Lo hace el propio
  vigía: las órdenes USB esperan recogiendo ellas mismas los sucesos de la
  controladora, así que no se bloquea; mientras monta (unos cientos de ms),
  el teclado y el ratón USB esperan. Vale igual para las tarjetas de los
  lectores USB (son usb-storage). Detrás de un concentrador recién
  enchufado, también.
- **Las de en marcha se pueden escribir** sin «escribir» en la línea del
  núcleo (alguien la ha enchufado para usarla; las que ya estaban al
  arrancar siguen como antes). Con **`usbsololeer`**, de solo leer.
- **Quitar sin expulsar**: el disco y sus particiones, muertos (D_MUERTA; lo
  de la caché, también lo sucio, fuera: ya no se puede escribir, y así el
  vaciador no se queda reintentando ni una caja mala estorba a otro disco);
  sus montajes, fuera de «/»; lo que estuviera abierto da **EIO** y se
  cierra bien. El aparato USB se suelta entero (antes, el de una memoria se
  quedaba para siempre).
- **Los huecos se vuelven a usar** (las memorias de Usbalm64, 8; los discos
  de Discos64, 48; los montajes, 32): uno quitado se da a otro cuando ya no
  lo usa nadie (un montaje muerto, cuando se cierra lo último suyo). Las
  memorias, por turnos (la de un hueco recién soltado no se da enseguida a
  otra: ni una espera rezagada puede ir al aparato nuevo), y usb_es y
  usb_vacía vuelven a mirar dentro del mutex si la memoria sigue ahí.
- **Expulsar es `umount2`** (la 166 de Linux) sobre la raíz del montaje: lo
  suyo al disco (FSInfo o el VolumeDirty de exFAT, la caché de bloques de
  ese disco, SYNCHRONIZE CACHE) y fuera del VFS; si era el último montaje de
  esa memoria, **START STOP UNIT** con LoEj («la memoria usb0 parada: ya se
  puede quitar»). Los errores, los de Linux: **EBUSY** con algo suyo
  abierto (también su carpeta raíz), la casa o /tmp; **EINVAL** si no es la
  raíz de un montaje (o con marcas que no sean MNT_FORCE, MNT_DETACH o
  UMOUNT_NOFOLLOW, que se aceptan y no se hacen); **EPERM** si no es de una
  memoria USB y no lo pide uid 0 (un usuario expulsa sus memorias, como con
  udisks); **EIO** si no se puede escribir lo suyo (y sigue montado). No se
  mira la carpeta actual de los procesos (Linux daría EBUSY): el que esté
  dentro verá ENOENT. Expulsada, no se vuelve a montar sin quitarla y
  ponerla.
- **La etiqueta**: `ioctl(FS_IOC_GETFSLABEL)` (0x81009431) sobre cualquier
  descriptor de un volumen FAT o exFAT: la etiqueta en 256 octetos («» si no
  tiene; lo que no es ASCII, «_», como ya la guardaba exFAT). ENOTTY en lo
  demás.
- **El volumen general**: **/dev/mixer** de OSS: SOUND_MIXER_READ_VOLUME y
  WRITE_VOLUME (izquierda | derecha << 8, de 0 a 100, lo de más se queda en
  100), DEVMASK y STEREODEVS (solo el volumen), RECMASK, RECSRC y CAPS (0).
  Multiplica la ganancia de cada voz en la mezcla de Hda64 (sin tocar el
  volumen de cada una); vale para lo que se escribe desde ese momento. Sin
  tarjeta, ENODEV al abrir. No se guarda: al arrancar, 100 (lo guardará
  quien lo ponga: Ajustes).

Lo que usa EQUIPO: los montajes son carpetas de «/» con otro st_dev; los de
las memorias empiezan por «usb»; expulsar una memoria es `sync()` y
`umount2` de cada uno de sus volúmenes (/usbKpN): la memoria se para con el
último.

### Qué hace

| Archivo | Qué |
|---|---|
| `caliente64.cas` (nuevo) | lo de enchufar y quitar en marcha: el disco, sus volúmenes, lo que se dice; `usbsololeer` |
| `usbvigia.cas` | los dos ganchos (al_alm_nuevo, al_alm_ida): una memoria enchufada (también detrás de un concentrador), y al quitarla, su disco fuera y el aparato soltado |
| `usbalm64.cas` | alm_nuevo, alm_de, alm_suelta, usb_expulsa (START STOP UNIT); los huecos por turnos; el mutex mirado otra vez |
| `discos64.cas` | alta_usb, disco_usb, usb_muere (la caché, fuera; muertos), dk_usa, de_quita_y_pon, dk_expulsa; nuevo_disco reutiliza los huecos quitados |
| `vfs64.cas` | vfs_monta_disco, vfs_quita_disco, vfs_desmonta (umount2), vfs_etiqueta; los montajes muertos y sus huecos; escribe_montaje (una línea) |
| `sistema.cas` | la llamada 166 (umount2) y FS_IOC_GETFSLABEL en ioctl |
| `hda64.cas`, `disp64.cas` | /dev/mixer, el volumen general |
| `hispa64.cas` | prepara_caliente después del VFS y la casa (no con `sinusb`) |
| `programas/musl/mexpulsa.c`, `hazmusl.sh` | MEXPULSA, la prueba |
| `pruebas_caliente.sh` (nuevo), `pruebas.sh` | la prueba con el monitor de QEMU (después de las del USB de la etapa 6) |

### Cómo se ha probado

`pruebas_caliente.sh` (lo lee `pruebas.sh` después de las del USB de la etapa
6): por multiboot, q35, 2 procesadores, un xHCI vacío y una tarjeta HDA, sin
«escribir»; en el intérprete, `MEXPULSA USBFAT USBEXFAT`, que pide por la
salida lo que hay que enchufar o quitar, y la prueba lo hace con el monitor
de QEMU (`device_add`/`device_del` de usb-storage; la tercera con
`drive_add`):

1. la FAT32 de hazusb.sh enchufada: «Discos: se ha enchufado usb0 … se puede
   escribir», «montado /usb0p1»; otro st_dev, statfs de escribir, LEEME.TXT,
   la etiqueta «USBFAT» (de la raíz y de un archivo; ENOTTY de la unidad en
   memoria), NUEVO.TXT escrito; umount2 con él abierto y con la raíz abierta
   (EBUSY), de «/» (EINVAL), de /tmp (EBUSY), de un archivo (EINVAL), con
   marcas malas (EINVAL); cerrado, 0 («expulsado /usb0p1; la memoria usb0
   parada»), ya no está en «/», stat ENOENT, otra vez EINVAL; quitada: sin
   quejas;
2. la exFAT (sin tabla, /usb1), la etiqueta «USBEXFAT», LEEME.TXT abierto y
   quitada sin expulsar: «/usb1 fuera (…; 1 archivos o carpetas abiertos:
   darán EIO)», leer da EIO, se cierra bien, stat ENOENT;
3. la FAT32 otra vez, en otro hueco (/usb2p1): NUEVO.TXT sigue ahí (lo
   escribió el umount2 de antes, sin fsync); expulsada otra vez;
4. /dev/mixer: al 100 %, 50 y 80, leído, 150 se queda en 100, DEVMASK, EINVAL.

**MEXPULSA: todo bien (35 pruebas)**; las tres «se ha quitado» y los tres
desenchufados; el intérprete sigue y acaba bien; y desde el anfitrión,
**fsck.fat sin quejas** de la memoria expulsada y NUEVO.TXT con mtools
(«ñandú y pingüino»). Y la de la etapa 6 tal cual (las dos memorias al
arrancar con «escribir», ARCHIVOS en las dos): **191 pruebas bien**, todo en
orden, fsck.fat bien. La batería entera no se ha pasado en esta rama (el
servidor, con carga 20 en 4 núcleos; se pasa al juntar).

### Lo que queda

- Volver a montar una memoria expulsada sin quitarla (hoy, quitar y poner).
- La carpeta actual de un proceso dentro del montaje no frena umount2.
- El volumen general no se guarda (lo pondrá Ajustes al entrar).
- Que el vigía monte en otro hilo (hoy el teclado USB espera lo que tarda en
  montar, unos cientos de ms).

## 40. Archivos y Ajustes (30/11/2026, rama `h64-archivos`)

La tanda 2 del plan de llevar las herramientas de Hispa-Pentium a Hispa-64:
el **«Mi equipo»** de Pentium (`castel/nucleo32/uequipo.cas`, 4.887 líneas
de Castel) pasa a ser **Archivos** (el programa EQUIPO de la unidad), y el
**Panel de control** (`upanel.cas`, `panelaj.cas`, `panelpun.cas`) pasa a
ser **Ajustes** (AJUSTES). No se traducen línea a línea: se escriben otra
vez en C sobre la biblioteca de la oficina (`oficina/comun`: `lienzo`,
`letras`, `ui` y **el tema de hoy de la Oficina 64**, `tema.h` y `hoy.c`, de
la rama `h64-oficina`, juntada en esta), con lo que ya tenía Pentium y lo
que pide el PC de hoy.

### Las decisiones

- **Un solo estilo para los dos**: `programas/equipo/piezas.c` (nuevo) trae
  lo que les faltaba a `ui.c` para programas de sistema: los **iconos del
  sistema** de una tinta y un acento (carpetas con lo suyo encima, cada
  clase de archivo con su dibujo y, en grande, **su extensión escrita en la
  hoja**: «PDF», «XLSX»; discos, memoria USB, tarjeta, casa, Papelera...),
  un **campo de una línea** (UTF-8, con la ñ, @, € y \, elegir con Mayús y el
  ratón, copiar y pegar; y **secreto**, con un punto por letra, para las
  contraseñas), el botón, el **interruptor con «Sí»/«No» escrito**, el
  **deslizador con su número**, la barra de progreso y la fila de la barra
  lateral (la elegida, en negrita y con una raya del acento). Todo mide con
  `ui_esc`: crece con la letra. Va en archivos nuevos para no tocar
  `ui.c` (es de `h64-oficina`); al juntar las ramas puede pasar a
  `oficina/comun`.
- **Nada solo por el color** (Carlos es daltónico): lo elegido lleva fondo y
  borde; lo que va a recibir lo arrastrado, un borde grueso; el orden de una
  columna, una flecha; lo cortado y lo oculto, el icono aclarado; al lado del
  ratón, al arrastrar, **escrito** «copiar aquí (+)» o «mover aquí (→)»; los
  avisos, con su icono y su texto; la batería y la señal del Wi-Fi, en
  número.
- **Lo largo, en hilos** (pthreads de musl): copiar, mover, la Papelera,
  borrar, restaurar y vaciar (`ops.c`, un hilo por trabajo, que pregunta a
  la ventana lo que haga falta y espera); buscar en las carpetas de dentro;
  medir una carpeta; las miniaturas (un hilo con su cola). **La ventana no
  se para nunca**: mira cómo van cada 150 ms.
- **La Papelera, la de freedesktop.org** (la de Linux): `~/.local/share/Trash`
  en el volumen de la casa y `.Trash-UID` en la raíz de cada otro volumen (la
  memoria USB lleva la suya: tirar no copia nada a otro disco), con su
  `.trashinfo` (de dónde era y cuándo). Restaurar lo pone donde estaba (y si
  ya hay otro, pregunta).
- **Los volúmenes, por lo que ya da el núcleo**: las carpetas de «/» con otro
  `st_dev`, `statfs` (lo que mide, lo libre, FAT12/16/32 por el número de
  cúmulos como dice la norma, exFAT, y NTFS en cuanto `h64-discos` lo lea:
  `NTFS_SB_MAGIC`) y su etiqueta con **FS_IOC_GETFSLABEL**. **Expulsar** es
  `sync` y `umount2` de cada volumen de la memoria (el núcleo la para con el
  último). Lo del núcleo (las memorias en caliente, `umount2`, la etiqueta y
  `/dev/mixer`) está en la sección de arriba.
- **Formatear y NTFS, con su sitio**: el menú de un disco lleva
  «Formatear…», que llama a FORMATEAR con la ruta del volumen si está en la
  unidad (si no, sale en gris); lo hará el encargo de discos.
- **Ajustes, sin mandos de mentira**: lo que el sistema aún no sabe hacer no
  se ofrece como si se pudiera; se dice (la resolución la pone el firmware;
  sin brillo de ACPI, el deslizador sale apagado y lo explica).
- **Lo que pide ser administrador pasa por ADMIN** (`ADMIN --ventana`, que
  pide la contraseña en su ventanita): poner en hora (NTP), crear cuentas,
  ACTUALIZAR e INSTALAR. Cambiar la contraseña propia es de cada uno: los
  tres campos secretos van a `USUARIOS clave` por su entrada (nunca se
  guardan; el búfer se pone a cero).
- **El volumen general se guarda** en `~/.config/sonido.txt` y **VENTANAS lo
  pone al entrar** (o al arrancar sin cuentas): el núcleo lo deja al 100 %.

### Qué hace

**ARCHIVOS** (`EQUIPO [CARPETA]`, `EQUIPO /PAPELERA`, `EQUIPO /EQUIPO`,
`EQUIPO /ABRIR RUTA`; en el menú Inicio, «Archivos»):

- **pestañas** (Ctrl+T, Ctrl+W, Ctrl+Tab), cada una con su historia (Atrás,
  Adelante, Subir);
- **la ruta en migas** («Casa › Documentos › Cartas», con «…» delante si no
  cabe; cada una se pulsa y se le suelta encima lo arrastrado), que se
  escribe con un clic o Ctrl+L (también `~`, «casa», «equipo», «papelera»);
- **Buscar al escribir**: lo de la carpeta se filtra con cada letra (sin
  mayúsculas ni tildes: «cancion» halla «Canción»); con Intro, también en
  las de dentro, en un hilo, lo hallado según sale, con la carpeta de cada
  uno («Casa › Documentos»); empezar a escribir en la lista ya busca;
- **la barra lateral**: Casa, Documentos, Descargas, Imágenes, Música,
  Vídeos (las que hay), la Papelera (llena o vacía, por el dibujo), Equipo y
  los discos y memorias, con **expulsar** al lado de las USB;
- **tres vistas** (Ctrl+1, 2, 3): **iconos** con las **miniaturas** de las
  imágenes (PNG, JPEG, GIF, BMP: stb_image; hechas en un hilo y guardadas en
  `~/.cache/miniaturas`), **lista** y **detalles** (Nombre, Tamaño, Clase,
  Modificado; en la Papelera, «Estaba en» y «Borrado»; al buscar, «En la
  carpeta»; un clic en la cabecera ordena y la flecha dice hacia dónde); el
  orden es el **natural** («nota 2» antes que «nota 10»);
- **la vista previa** (Espacio): la imagen en grande con lo que mide en
  puntos, o el principio de un texto;
- **elegir**: Control, Mayús, el recuadro (la lista corre si se sale),
  Ctrl+A, las flechas (con Mayús);
- **arrastrar y soltar** en una carpeta, en las migas, en la barra lateral
  (también a la Papelera) y en otra pestaña: en el mismo disco se mueve, a
  otro se copia; con Control, siempre copia;
- **copiar, cortar y pegar** por el portapapeles de VENTANAS (de una ventana
  de Archivos a otra), con **la barra de progreso abajo**: lo que va, de
  cuánto, cuánto queda y un botón de cancelar; «¿Reemplazar?» con los dos
  tamaños y fechas, «Mantener los dos», «Saltar» y «Hacer lo mismo con los
  demás»; pegar en la misma carpeta da «nombre (copia).ext»; las fechas se
  conservan;
- **la Papelera**: Supr (Mayús+Supr, del todo, con pregunta), restaurar,
  borrar del todo, vaciar; si no se puede (un disco de solo leer), pregunta
  si se borra del todo;
- **deshacer** (Ctrl+Z, y el botón «Deshacer» del aviso): mover, cambiar el
  nombre, la Papelera, copiar (las copias, a la Papelera), la carpeta nueva;
- **carpeta nueva** (Ctrl+Mayús+N) y **documento de texto nuevo**, con el
  nombre para escribir al momento; **cambiar el nombre** (F2) en su sitio,
  con el nombre elegido sin la extensión;
- **propiedades** (Ctrl+Intro o el menú): de un archivo (la clase, dónde, el
  tamaño en octetos, la fecha, los permisos, lo que mide una imagen); de una
  carpeta o de varios, **medido en un hilo mientras se mira** («midiendo…»);
  de un disco, la etiqueta, el sistema de archivos, lo usado con su barra,
  y «Expulsar»;
- **Abrir** con lo suyo (Notas, Pluma, Cuentas, el Navegador para las webs y
  las imágenes, Sonar para los WAV) y **«Abrir con…»** con «abrir siempre los
  .x con este» (`~/.config/equipo/asociaciones.txt`);
- **Equipo**: los discos de dentro y, aparte, las memorias USB y tarjetas, en
  tarjetas con lo libre en una barra y en letra («3,2 GB libres de 7,4 GB»;
  casi llenos, en negrita); **las que se enchufan y se quitan en marcha salen
  y se van solas** (con un aviso y «Abrir»); **expulsar** (el botón, el menú o
  Ctrl+E): «Ya se puede quitar «KINGSTON» con seguridad», o por qué no
  (algo abierto: EBUSY); quitar sin expulsar lleva las pestañas que la
  miraban a Equipo;
- **el menú del botón derecho** (también Mayús+F10) y el menú ☰ (pestaña
  nueva, deshacer, los ocultos —Ctrl+H—, ordenar, vaciar la Papelera, los
  atajos);
- la carpeta que cambia por fuera se pone al día sola.

**AJUSTES** (`AJUSTES [pantalla|red|sonido|fecha|teclado|usuarios|energia|actualizaciones|acerca]`;
en el menú Inicio, «Ajustes»): una ventana con **Buscar** arriba a la
izquierda (por el nombre, por lo que hace o por palabras: «oscuro»,
«batería», «contraseña»; lo hallado sale con su sección, «Pantalla y
aspecto › Aspecto», y las secciones sin nada se aclaran) y las secciones:

| Sección | Qué |
|---|---|
| Pantalla y aspecto | la resolución; **claro u oscuro** y **el tamaño de la letra** (automática, 14, 16, 20, 24), al momento y guardados (`~/.config/oficina/ajustes.txt`, los de la Oficina 64); el brillo |
| Red y Wi-Fi | cada tarjeta con su enlace, IP y MAC; el Wi-Fi con su red, **la señal en dBm y en rayas**, el canal y la tarjeta; «Elegir red…» (REDWIFI), «Desconectar» |
| Sonido | **el volumen general** (/dev/mixer) con su número, silencio (vuelve al de antes), probar (AVISO.WAV); se guarda y VENTANAS lo pone al entrar |
| Fecha y hora | el reloj en grande y la fecha en letra; la zona (Europa/Madrid) y si es horario de verano o de invierno (UTC+1/+2); **cuándo cambia la hora** («pasa al horario de verano el domingo 28 de marzo de 2027»); poner en hora por Internet (NTP, como administrador) |
| Teclado | el español (lo que tiene) y **un sitio para probarlo** (ñ, @, €, \) |
| Usuarios | las cuentas (de `USUARIOS lista`), **cambiar mi contraseña** (campos con puntos), añadir una cuenta (con administrador o no) |
| Energía y batería | lo que queda, si carga, los minutos; el brillo; suspender |
| Actualizaciones | la versión; «Buscar actualizaciones…» (ACTUALIZAR) o «Instalar en el disco…» (INSTALAR) |
| Acerca de este equipo | el procesador (CPUID), los procesadores en marcha, la memoria, la pantalla, los discos con lo libre |

Todo se lleva con el teclado: arriba y abajo por las secciones, Tab o Intro
al contenido, las flechas cambian las opciones y los deslizadores (de 5 en
5), Espacio o Intro los interruptores y los botones, Esc vuelve (y, en la
lista, cierra); Ctrl+F, Buscar.

| Archivo | Qué |
|---|---|
| `programas/equipo/piezas.c`, `piezas.h` | las piezas comunes de los dos (arriba) |
| `programas/equipo/ops.c`, `ops.h` | las carpetas, los trabajos en hilos, la Papelera, los volúmenes, buscar, medir, las miniaturas |
| `programas/equipo/equipo.c`, `eq_pinta.c`, `eq_hace.c`, `eq.h` | ARCHIVOS: la ventana y los sucesos, el dibujo, lo que se hace |
| `programas/ajustes/ajustes.c` | AJUSTES |
| `programas/equipo/hazequipo.sh` | los dos, para Hispa-64 (musl) y para Linux (`--anfitrion`, con ASan); lo llama `hazventanas.sh` |
| `programas/equipo/pruebas_anfitrion.sh` | las pruebas en Linux |
| `pruebas_archivos.sh` | las pruebas en el escritorio (QEMU por UEFI); las dos las llama `pruebas.sh` |
| `programas/ventanas/ventanas.c` | «Archivos» y «Ajustes» en el menú Inicio; el volumen guardado al entrar |

### Cómo se ha probado

- **En Linux, con ASan y UBSan** (`programas/equipo/pruebas_anfitrion.sh`:
  la ventana de mentira de la oficina con su guion, una casa y dos
  «volúmenes» de mentira con `EQUIPO_RAIZ`, y `EQUIPO_ESPERA` para que lo de
  fondo acabe antes de cada suceso): la carpeta nueva con su nombre, buscar
  al escribir, copiar y pegar a otra carpeta, la Papelera (Supr, Ctrl+Z y
  restaurar desde ella con Mayús+F10: `files/` e `info/` vacías después),
  arrastrar y soltar (en el mismo disco se mueve; a la memoria de la barra
  lateral, se copia), buscar en las de dentro (3 hallados), Equipo y Ctrl+E;
  en AJUSTES, el teclado (ñandú@€\x), cambiar la contraseña (los tres campos
  por la entrada de USUARIOS, de mentira) y Buscar «oscu» con el tema oscuro
  guardado en `~/.config/oficina/ajustes.txt`; **12 bien y 0 mal**, sin
  quejas de ASan, UBSan ni fugas.
- **En el escritorio de Hispa-64** (`pruebas_archivos.sh`, QEMU q35 por UEFI
  con la tableta USB, en el PC de Albinyana): ARCHIVOS en /sata1/Documentos
  (buscar al escribir, la copia en la misma carpeta, la Papelera del
  volumen, Ctrl+Z), **una memoria USB enchufada en marcha** (device_add) que
  sale sola, pegar en ella, **Ctrl+E la expulsa** («la memoria usb0 parada:
  ya se puede quitar») y se quita (device_del); desde el anfitrión, fsck.fat
  sin quejas en los dos discos, las copias con mtools y `.Trash-0/info`
  vacía; AJUSTES: probar el teclado, el tema oscuro y el volumen al 40 % con
  las flechas (/dev/mixer): **2 bien y 0 mal**.
- Los pantallazos de QEMU (1280 × 800, claro y oscuro: `capturas_archivos.sh`)
  y los de Linux, en la carpeta de Carlos
  (`Pruebas/Pendientes/Capturas/Archivos-64` y `Ajustes-64`).

### Lo que queda

- Arrastrar **entre programas** (de Archivos a Correo, a Pluma): pide el
  protocolo de VENTANAS (tanda 1, «Arrastrar y soltar»); hoy se arrastra
  dentro de Archivos y entre sus pestañas, y se copia de una ventana de
  Archivos a otra por el portapapeles.
- **Abrir un .ZIP como carpeta** y la vista previa de un PDF (cuando estén
  `comprim` y el lector de PDF de 64).
- Que **el tema y la letra cambien al momento en los programas ya abiertos**
  (hoy, los que se abren después): el aspecto del sistema en VENTANAS
  (tanda 1).
- **Cambiar la zona horaria** desde Ajustes (Canarias, Lisboa...): el núcleo
  la toma de la línea de arranque (`zona=`) y no tiene llamada para
  cambiarla; la resolución, que la pone el firmware. Poner la hora a mano.
- Ajustes del ratón y del touchpad (la velocidad, el doble clic, para
  zurdos, el puntero de Pentium): pide que VENTANAS los lea.
- Las capturas a 1920 × 1080: el OVMF de las pruebas da 1280 × 800.

## 41. El Terminal, las terminales virtuales, la captura de pantalla y las notificaciones (30/11/2026, rama `h64-terminal`)

*([0.14] Las notificaciones de aquí son, desde la 0.14, las únicas de Hispa-64: se les han añadido los avisos fijos, la clave, las órdenes de los botones, el sonido y el uid de quien avisa (sección 49, «Las notificaciones, en una»).)*

Lo que el plan de los ports de Hispa-64 (tanda 1 y 2) pide como piezas del
sistema que Pentium no tenía: el **Terminal** (con lo que le faltaba al
núcleo: las **terminales virtuales**, `/dev/ptmx` y `/dev/pts`), la
**captura de pantalla** y las **notificaciones**. Con el estilo de la
Oficina 64 (`h64-oficina`, que se ha juntado en esta rama: `tema.h`, `ui.c`,
`hoy.c`); lo nuevo, en archivos nuevos.

### Las terminales virtuales (`pty64.cas`)

- **Con los números y las formas de Linux x86-64**, para que musl
  (`posix_openpt`, `grantpt`, `unlockpt`, `ptsname`, `openpty`) y los
  programas de siempre vayan tal cual: abrir `/dev/ptmx` da el lado del
  terminal (el «maestro», la clase 30 de los descriptores) con su número N
  (`TIOCGPTN`), cerrado hasta `unlockpt` (`TIOCSPTLCK`); `/dev/pts/N` es el
  del programa (el «esclavo», la clase 31), y **solo lo abre el usuario que
  hizo la terminal** (o uid 0). Hasta 64 a la vez.
- **La disciplina de línea, como Linux**: ICRNL, INLCR, IGNCR; ISIG (Ctrl+C
  manda SIGINT, Ctrl+\ SIGQUIT y Ctrl+Z SIGTSTP **al grupo de delante**,
  `TIOCSPGRP`; nunca a todos); el modo canónico con eco (ECHO, ECHOE,
  ECHOCTL: «^C»), Retroceso de una letra entera de UTF-8, Ctrl+U, Ctrl+W,
  Ctrl+D (el fin del archivo); el modo crudo con VMIN y VTIME; OPOST y ONLCR
  (lo que escribe el programa, «\n» como «\r\n»). **Y la edición de la
  consola de Hispa-64** (la de `tty64.cas`): las flechas mueven el cursor por
  la línea, Inicio, Fin y Supr, y arriba y abajo traen las 16 de antes; así
  ORDENES (que no edita la línea: la edita el núcleo) se usa igual en la
  consola y en el Terminal. En Linux eso es cosa de cada intérprete; los
  programas que quieren lo suyo (vim, less) ponen el modo crudo.
- **El tamaño** (`TIOCSWINSZ`, `TIOCGWINSZ`, filas, columnas y puntos) y
  SIGWINCH al grupo de delante cuando cambia. **La terminal de control**:
  `TIOCSCTTY`, o abrir el esclavo sin O_NOCTTY siendo el primero de su
  grupo; **`/dev/tty`**, en un proceso con un esclavo en el 0, el 1 o el 2 (o
  de esa sesión), es esa terminal, y si no, la consola, como antes.
- **Colgar**: cerrar el maestro manda SIGHUP (y SIGCONT) al grupo de delante;
  el esclavo lee 0 y escribir da EIO. Cerrar el último esclavo hace que
  leer del maestro dé EIO y `poll` POLLHUP: así sabe el Terminal que el
  intérprete ha acabado. La terminal se suelta cuando no la tiene nadie.
- Lo que va del programa al terminal, de 64 KB en 64 KB, como una tubería
  (escribir espera, o EAGAIN con O_NONBLOCK); `poll`, `select` y `epoll`
  despiertan por `Sondeo64`. `FIONREAD`, `TIOCOUTQ`, `TCFLSH`, `TIOCGSID`,
  `TIOCSIG` (del maestro), `TIOCPKT` (solo apagado); `fstat` y `stat`, de
  carácter (5, 2 y 136, N).
- En `sistema.cas`, solo los enganches (abrir, leer, escribir, `ioctl`,
  `fstat`, `stat`, `poll`, `fcntl`, `dup` y cerrar); lo demás, en el módulo.
  `teclas64.cas`: PetSis (0x54, lo que manda el teclado PS/2 con Alt+Impr
  Pant) es Impr Pant, como en Linux.

### El Terminal (`programas/terminal/`)

- **Pestañas**, cada una con su terminal virtual y su ORDENES (o el
  programa de `-e`): la activa, más clara, con la raya del acento arriba y
  el nombre en negrita (**no solo por el color**); «+» abre otra y «×» la
  cierra; Ctrl+Mayús+T y Ctrl+Mayús+W, Ctrl+Tab y Ctrl+RePág/AvPág. El título
  de la pestaña, el que pida el programa (OSC 0 y 2). Si el intérprete acaba
  con 0, se cierra su pestaña (con la última, la ventana); si no, lo dice
  en la pestaña, e Intro abre otra.
- **xterm-256color** con `vt64.c`, que **sale del de SSH.BIN de Pentium
  0.8.16** (`castel/nucleo32/ssh/vt.c`, tomado de la rama `pentium-0816`: lo
  que se entiende es lo mismo, lo que piden Claude Code, htop, vim, less, mc
  y tmux) con lo que le faltaba para un terminal con pestañas: una
  estructura por pestaña (sin nada estático), cualquier tamaño (hasta 1000 x
  500), **lo que sube guardado** (10.000 líneas, cada una sin los blancos del
  final, sabiendo si sigue en la de abajo para copiarla entera; ED 3 lo
  borra), el ratón para los programas (1000, 1002, 1003 y 1006) y el texto
  de las líneas (copiar y buscar). **Juntar los dos** (que SSH.BIN use
  `vt64.c`) queda para cuando la junta traiga Pentium 0.8.16.
- **La letra del sistema de ancho fijo** (DejaVu Sans Mono, con negrita y
  cursiva) a la escala de la pantalla (la de la interfaz más un punto);
  Ctrl++ y Ctrl+- (y Control con la rueda) la cambian y Ctrl+0 la deja como
  estaba; se guarda en `$HOME/.config/terminal/ajustes.txt`. **Las cajas, los
  bloques y el Braille se dibujan** (casan a cualquier tamaño: los marcos de
  mc y las gráficas de htop); lo demás, con la letra (y su respaldo).
- **Claro y oscuro**: el de la Oficina 64 (`hoy.c`, el mismo ajuste para
  todo; desde el menú se cambia). Cada tema con sus 16 colores
  (`paletas.h`): **todos con 4,5:1 o más contra su fondo** (el peor del
  claro, 4,63:1; del oscuro, 5,68:1; la tinta, 16,2:1 y 14,5:1), medido por
  `vt64_prueba.c` con la fórmula de las WCAG.
- **Copiar y pegar**: arrastrar elige (doble clic, la palabra; triple, la
  línea entera, con lo que envuelve el ancho; Mayús+clic, hasta ahí; con
  Mayús, aunque el programa quiera el ratón); lo elegido se ve **en vídeo
  inverso** (por la luz, no por el tono); Ctrl+Mayús+C y Ctrl+Mayús+V, el
  menú del botón derecho y el del «☰»; el botón del centro pega. El pegado
  entre corchetes (2004) si el programa lo pide; lo largo va por una cola.
- **El desplazamiento largo**: la rueda, Mayús+RePág/AvPág, Mayús+Inicio/Fin
  y la barra de la derecha; abajo, un aviso de lo que queda por debajo
  («↓ 120 líneas más abajo»); escribir vuelve abajo. En la otra pantalla
  (less, vim) sin ratón, la rueda manda flechas.
- **Buscar** (Ctrl+Mayús+F, o la lupa): en todo lo guardado, **sin mirar las
  tildes** («orden» encuentra «órdenes»; la ñ sí cuenta) y, si se pide
  («Aa»), las mayúsculas; cada resultado con un recuadro y el de ahora con
  uno grueso y una raya debajo (**no solo por el color**), «N de M»; Intro y
  Mayús+Intro, el anterior y el siguiente; mira también lo que va llegando.
- **Sin parpadeos**: el cursor no parpadea (sin el teclado, solo su marco);
  la campana no suena: el título de la pestaña lleva «♪» un momento.
- `TERMINAL [--claro|--oscuro] [--dir CARPETA] [-e PROGRAMA ARG...]`; en el
  menú Inicio, «Terminal (órdenes)».

### La captura de pantalla (`ventanas/captura_v.c`, `programas/captura/`)

- **Impr Pant**, la pantalla entera; **Alt+Impr Pant**, la ventana activa
  (con su marco); **Mayús+Impr Pant**, una zona: la pantalla se queda quieta
  y más oscura, la zona se elige arrastrando (clara, con un borde de trazos
  blancos y negros que se ve sobre cualquier fondo, y lo que mide escrito,
  «400 × 220»); Esc no hace nada e Intro se lleva la pantalla entera. **Sin
  el puntero.**
- VENTANAS deja lo capturado en una memoria compartida (`/dev/shm/
  hispa-captura-…`: «HCA1», el ancho, el alto y los puntos) y arranca
  **CAPTURA** como el usuario que ha entrado: hace el PNG (miniz), lo guarda
  en **`$HOME/Imágenes`** (sin casa de usuario, `/casa/Imágenes`) como
  «Captura de pantalla AAAA-MM-DD a las HH.MM.SS.png» (sin pisar ninguna),
  lo pone en **el portapapeles de las imágenes** y **avisa** (una
  notificación con el nombre y lo que mide).
- **El portapapeles de las imágenes** (`comun/papel_imagen.c`, nuevo: el de
  los textos es el de VENTANAS): `/dev/shm/hispa-papel-imagen` («HPI1», el
  ancho, el alto, cuándo y los puntos); `papel_imagen_pon` y
  `papel_imagen_toma`, para Pintura (pegar una captura) y lo que pegue
  imágenes.

### Las notificaciones (`comun/avisa.c`, `ventanas/avisos.c`, AVISA)

- **Un API pequeño para cualquier programa** (`comun/avisa.h`):
  `avisa(programa, icono, título, texto)` y, con hasta dos botones,
  `avisa_con_botones(...)` y `avisa_respuesta(fd, ms)` (1 o 2 el botón, 0 si
  se cierra sin elegir). **Por un socket de Unix de datagramas con nombre
  abstracto** («\0hispa-avisos»), no por el protocolo de las ventanas: así
  no depende de él (lo está cambiando `h64-estable`, U2), lo usa cualquier
  programa aunque no tenga ventana (Escudo, ACTUALIZAR, el Wi-Fi, una
  orden), y VENTANAS contesta los botones a quien avisó. El mensaje, en
  texto («HAV1», «clave=valor» por línea: el programa, el icono, el título,
  el texto, los botones, el tema del usuario), hasta 2 KB. Sin escritorio,
  `avisa` da -1 y el programa sigue.
- **Los iconos, cada uno con su forma** (no dependen del color): el círculo
  con la «i», el visto bueno, el triángulo con «!», el octógono con la «×»,
  el sobre, el calendario, la flecha a la bandeja, las esquinas de un
  recorte, la pila, el reloj y el escudo.
- **En VENTANAS**: un globo abajo a la derecha, encima de la barra (hasta
  tres, uno sobre otro), con el borde de la Oficina 64, el icono, el
  programa y la hora («ahora», «hace 3 min»), el título en negrita, el texto
  en tres renglones como mucho y los botones (el principal, relleno); la «×»
  o un clic lo quitan; se va solo a los 7 s (con botones, a los 20 s).
  **La campana de la barra** lleva **en cifras** los que no se han visto y
  abre **la lista de hoy** (con «Borrar todos» y **«No molestar»**, una
  casilla con su visto bueno: con ella no salen globos, pero se apuntan, y
  la campana sale tachada). Claro u oscuro, el del usuario que avisa.
- **AVISA**, para las órdenes y los guiones: `AVISA [-i ICONO] [-p
  PROGRAMA] [-b BOTÓN1 [-b BOTÓN2]] TÍTULO [TEXTO...]` (con botones, espera
  y dice cuál; el código de salida es el botón).
- **Para juntar con `h64-oficina`**: el plan ponía las notificaciones en
  `comun/avisa.c` con el protocolo de VENTANAS; están en `comun/avisa.c`,
  pero por su socket (arriba, por qué). El aviso de la batería de VENTANAS
  (el de la etapa 11 a) puede pasar a ser uno de estos.
- [h64-aviso-actualizar] `sesion=1` (solo los del sistema, uid 0): con la
  pantalla de entrada, el aviso se guarda y sale al entrar alguien; y la
  orden `/ACTUALIZAR=--ventana` solo vale de un aviso del sistema, y no se
  lanza tal cual: es «Actualizar…» del menú Inicio (sección 77).

### Cómo se ha probado

- **El arranque (MPTY, con las pruebas de musl)**: `programas/musl/mpty.c`,
  57 pruebas en Hispa-64 (51 en Linux: las mismas menos las de editar con
  las flechas, que son de Hispa-64): `posix_openpt`, `unlockpt` (EIO antes),
  `ptsname`, `isatty`, `stat` y `fstat`, termios de siempre, el eco, ICRNL,
  Retroceso de la ñ, Ctrl+U, Ctrl+W, Ctrl+D, las flechas, Inicio, Fin, Supr
  y la historia, OPOST, el modo crudo (Ctrl+C sin ISIG), VMIN 0,
  O_NONBLOCK, `poll`, FIONREAD, el tamaño; un hijo con `setsid` y su
  terminal de control: `/dev/tty`, Ctrl+C (SIGINT) y SIGWINCH a su grupo,
  256 KB sin perder nada, EIO y POLLHUP al acabar; cerrar el maestro; 40
  terminales a la vez. En QEMU: 57 de 57.
- **En el anfitrión** (`programas/terminal/pruebas_terminal.sh`, con ASan y
  UBSan): `vt64_prueba` (33 pruebas: lo guardado, envolver, ED 3, la otra
  pantalla, el tamaño, SGR, UTF-8 y letras anchas, DA1 y DSR, las teclas, el
  pegado, el ratón, el contraste de los dos temas); MPTY en Linux; el
  TERMINAL con la ventana de mentira y ORDENES de verdad en una terminal de
  Linux, en claro y en oscuro (escribir con ñ, buscar, elegir con doble clic,
  copiar, pegar, otra pestaña, la letra, otro tamaño, la rueda; el fondo del
  tema en las capturas); y `avisos_prueba` (avisa.c y avisos.c por el socket
  de verdad: los globos, los botones y su respuesta, la lista de hoy).
- **En QEMU** (`capturas_terminal.sh`, UEFI, q35, 1280 x 800, la tableta USB
  y el teclado español por el monitor), en claro y en oscuro: «VENTANAS
  TERMINAL»; escribir con ñ, tildes, @, \ y # y **que llegue igual a un
  programa** (`AVISA` desde el Terminal: el aviso llega a VENTANAS con «ñ @ \
  # € áéíóú ü»: el teclado, el Terminal, la terminal virtual, ORDENES y el
  socket, de una vez); otra pestaña; buscar; Impr Pant (el PNG en
  `/casa/Imágenes`, el portapapeles y el globo), Alt+Impr Pant (la ventana),
  Mayús+Impr Pant con una zona arrastrada con la tableta (400 x 220); la
  campana y la lista de hoy. Las capturas, para Carlos, en
  `Pruebas/Pendientes/Capturas/Terminal-64/`.

- **DeepSeek de abogado del diablo** (`pty64.cas`): una carrera de verdad
  (soltar la terminal mientras otro la abría por `/dev/tty`: ahora se mira
  otra vez con los dos cerrojos, en su orden), SIGHUP al cerrar el maestro
  aunque no quede nadie, vaciar lo que sale con Ctrl+C (sin NOFLSH), el CR
  sin ICRNL ya no da la línea y `/dev/pts/N` con 0620, como Linux.
  Contrastado con el código; lo demás que dijo es lo de las sesiones
  (abajo) o detalles sin efecto (EFAULT al leer).

### Lo que queda

- **Las sesiones de verdad**: el núcleo no guarda la sesión de cada proceso
  (`setsid` pone el grupo; `getsid` da el grupo), así que la terminal de
  control se apunta por el grupo del que la toma, y `/dev/tty` mira primero
  los descriptores 0, 1 y 2. Va para el Terminal y los intérpretes; para
  control de trabajos completo hará falta el campo de la sesión (es de
  `procesos.cas`: con la 0.13.3 o `h64-estable`).
- Juntar `vt64.c` con el `vt.c` de Pentium (que SSH.BIN y el Terminal usen
  uno) cuando llegue la junta de Pentium 0.8.16; el cliente SSH dentro del
  Terminal (el plan, tanda 7).
- Volver a acomodar lo guardado al cambiar de ancho (hoy no se reparte: como
  xterm); los enlaces (OSC 8) y el portapapeles por OSC 52; el protocolo de
  teclado de kitty.
- El control de trabajos del núcleo (parar con Ctrl+Z: hoy SIGTSTP llega,
  pero parar no para, como en la consola); SIGTTIN y SIGTTOU.
- Los ajustes del aspecto del sistema (`$HOME/.config/aspecto.txt`, del plan):
  `avisa.c` ya lo mira primero; VENTANAS pinta los avisos con el tema de
  quien avisa.
- Probar en el ASUS y el E14 (la tecla Impr Pant de cada uno y el touchpad
  para elegir la zona).

## 42. Correo y Agenda 64 (30/11/2026, rama `h64-correo`, tanda 3 del plan de las herramientas)

*([0.14] Las notificaciones de esta rama (`comun64/avisa.c` y `ventanas/avisos_v.c`, por memoria compartida) ya no están: Correo y Agenda usan las de todo el sistema, que se quedaron con sus botones con orden, sus avisos fijos y su clave (sección 49, «Las notificaciones, en una»).)*

Lo pidió Carlos (tanda 3 de `PLAN.md`): el Correo y la Agenda de
Hispa-Pentium en Hispa-64, **mejorados** y con el estilo de hoy de
`h64-oficina` (la rama sale de `hispa64` con `h64-oficina` juntada: la
cinta, el tema claro y oscuro, la letra a la escala).

### El Correo 64

**El código.** El motor del Correo de Hispa-Pentium (`castel/nucleo32/correo`:
IMAP con IDLE, SMTP, POP3, MIME, el HTML sin JavaScript, el almacén para
leer sin red, la bandeja de salida, la autoconfiguración, la libreta) se usa
**tal cual, sin tocar ni una línea**; lo de Hispa-64 va aparte, en
`castel/nucleo64/programas/correo64/`:

- `renombra.h` y `desrenombra.h`: el `so.h` del Correo y el de la oficina
  tienen funciones con el mismo nombre y otros argumentos (`so_lee_archivo`,
  `so_ahora`, `so_duerme`...; y `utf8_pon`, `utf8_cuenta` y `utf8_a_437`
  de `juegos.c` y `texto.c`). El motor se compila con `-include renombra.h`
  y sus llamadas al sistema pasan a ser `cso_*`; la ventana incluye el motor
  con los nombres cambiados y luego la oficina con los suyos.
- `so_correo64.c`: lo del sistema del motor con POSIX; las conexiones, con
  `comun64/tls64.c` y el STARTTLS hecho aquí (como TLS.BIN en Pentium: lo
  que llegue detrás del «sí» se corta). La carpeta, `$HOME/.config/correo`
  (0700; sin casa, `/tmp/correo-UID`).
- `comun64/tls64.c` (nuevo, para el Correo, la Agenda y los que vengan): TCP
  con plazo (IPv4 e IPv6) y TLS 1.2 con BearSSL (el perfil de DESCARGA e
  IMPRIMIR), las anclas de `w32/tls/anclas.h` y las del usuario
  (`$HOME/.config/autoridades.pem`): **«Confiar en este certificado»** (un
  servidor de casa con su certificado propio: se enseña la huella SHA-256 y
  de quién dice ser) y `CORREO --importa-autoridad X.pem`. Un certificado de
  otro nombre no se acepta nunca.
- La ventana de hoy (`ventana64.c`, `vista64.c`, `redacta64.c`,
  `cuadros64.c`) sobre la biblioteca de la oficina con `OFI_HOY`.
- `bandeja64.c`: `CORREO --bandeja`, sin ventana: IDLE (o cada `cada_min`)
  y la notificación del correo nuevo.

**Lo que mejora respecto al de Pentium:**

| | Pentium | Correo 64 |
|---|---|---|
| Aspecto | 8 × 16, colores fijos | la cinta (Correo, Ver, Cuentas y los rápidos), claro y oscuro, DejaVu a la escala; nada solo por el color: lo no leído con un punto y en negrita, lo elegido con su raya, el número de no leídos en una pastilla con borde |
| Carpetas | de la cuenta abierta | las de todas las cuentas a la izquierda, con los nombres de las especiales en español (Sent → Enviados...) |
| Lista | una fila | dos renglones (quién y cuándo; los iconos y el asunto); por **conversaciones** (una fila por hilo con cuántos lleva, y la conversación entera a la derecha) |
| Buscar | en el servidor | **al momento**, mientras se escribe, en todas las carpetas de la cuenta (lo guardado: vale sin red; sin tildes ni mayúsculas) |
| Leer | | el HTML con su formato (negritas, títulos, listas, citas con su raya, tablas, las imágenes de dentro), los avisos como tarjetas con icono y texto, los adjuntos como fichas |
| Adjuntos | por Escudo | se abren con el programa que toca (Pluma, Cuentas, Notas, el Navegador, la Agenda, el Correo); los programas (.exe, .sh, .js, .docm...) **nunca** se abren: se guardan avisando; con el botón derecho, a Documentos |
| Escribir | marcas (*negrita*) | **con formato de verdad** (negrita Ctrl+N, cursiva Ctrl+K, subrayado Ctrl+S, listas y citas) que va en HTML sencillo y en texto; o solo texto; completar las direcciones con la libreta y los contactos de la Agenda |
| Borradores | a mano | **se guardan solos** en el equipo a los 5 s (`hoy.c`): tras un cierre de golpe, «Recuperar un mensaje» al abrir; Ctrl+G, en Borradores del servidor |
| Correo nuevo | un aviso propio | la **notificación del escritorio** (abajo a la derecha, con «Leer»), también con el Correo cerrado |
| Seguridad | lo mismo | las imágenes de fuera, solo si se piden (y los píxeles espía, nunca); los enlaces engañosos con «⚠» y, al pulsarlos, adónde llevan; el remitente que no cuadra; solo se abren enlaces http(s) y mailto |

### Las notificaciones del escritorio (para todos)

`ventanas/avisos.h` (el protocolo: `/dev/shm/hispa-avisos`, con su cerrojo y
el futex de `hv_control`), `comun64/avisa.c` (pedirlas: `avisa()`,
`avisa_quita()`) y `ventanas/avisos_v.c` (dentro de `ventanas.c` con un
`#include` y cuatro llamadas: mirar, pintar, el clic y nada más). Tarjetas
planas abajo a la derecha (encima de la barra y del aviso de la batería),
la más nueva abajo, como mucho 3 y «+N más»; el icono de una tinta (sobre,
calendario, campana, escudo), el programa, el título, dos renglones y hasta
dos botones; las fijas (las citas) se quedan hasta que se pulsan, las otras
se van a los 8 s. Cada botón lleva una orden que VENTANAS lanza como el
usuario (`/AGENDA=--pospon=...`), así vale aunque el programa ya no esté;
**solo programas de la casa** (CORREO, AGENDA, PLUMA, CUENTAS, NOTAS,
NAVEGADOR, REDWIFI): la memoria de los avisos la puede escribir cualquiera.
Al entrar alguien, VENTANAS lanza `CORREO --bandeja` (si tiene correo) y
`AGENDA --vigia` (si tiene agenda). El Inicio tiene Correo y Agenda.
Falta para la tanda 1 (se junta con lo común): la lista de las de hoy en la
barra y «No molestar» (el campo ya está en el protocolo).

### La Agenda 64

En `castel/nucleo64/programas/agenda64/` (unas 8.200 líneas en C, reescrita
desde la de Castel de Pentium: `agcomun`, `agics`, `agnucleo`, `agventa`,
`agvigia`, `festivos.cas`), sobre la oficina de hoy:

- **Vistas** Día, Semana, Mes, Próximos y Contactos, con la cinta (Agenda,
  Ver, Contactos), claro y oscuro y la letra a la escala. Por el
  daltonismo: cada calendario con su **símbolo** además del color; HOY con
  un recuadro grueso y la palabra; los festivos con un banderín dibujado y
  los cumpleaños con un pastel; los fondos de las citas, ajustados hasta
  4,5:1.
- **Citas** con repetición (RRULE: diaria, semanal con días, mensual —«el
  último viernes», «el primer lunes»—, anual; hasta una fecha o tantas
  veces; «Quitar esta vez»), aviso, calendario y notas. Los **festivos** de
  Pentium (nacionales, de la comunidad, locales: 2026 de Cataluña y
  Albinyana).
- **Contactos** (vCard 3.0, uno por archivo en `$HOME/.config/contactos/`,
  conservando lo que no se entiende, como PHOTO): ficha y búsqueda; los
  cumpleaños salen en el calendario; el Correo completa las direcciones con
  ellos.
- **Sincronizar con el móvil** por **CalDAV y CardDAV** con el servidor que
  elija el usuario (descubre solo los calendarios y la libreta; por ETag en
  los dos sentidos; conflictos: gana lo más nuevo y lo perdido se guarda en
  `conflictos/`; la contraseña solo va al servidor de la cuenta, nunca tras
  una redirección a otro sitio; `http://` solo en la red de casa).
- **Avisos aunque esté cerrada**: `AGENDA --vigia` (lo lanza VENTANAS al
  entrar) con notificaciones fijas «Posponer 10 min» y «Hecho»; al
  arrancar, lo que se pasó con el equipo apagado.
- Órdenes: `AGENDA --orden proximos|lista|importa|exporta|festivos|cuenta|sincroniza|contactos|nueva|calendarios`.
- Falta: las zonas horarias que no son UTC ni Madrid, BYSETPOS, RDATE,
  RANGE=THISANDFUTURE, más de una alarma por cita y editar una sola vez de
  una serie.
- Pruebas: `agenda64/pruebas_agenda64.sh` (con `pruebas/servidor_dav.py`,
  CalDAV y CardDAV de prueba en Python): 40 bien y 0 mal, con ASan y UBSan.

### Cómo se prueba

- `correo64/pruebas/pruebas_correo64.sh` (Linux, ASan y UBSan; la batería lo
  pasa como «[Correo 64] en el anfitrión»), contra el servidor de pruebas
  del Correo de Pentium (`correo/pruebas/servidor_correo.py`: IMAP, SMTP y
  POP3 con su raíz de prueba; en su grupo, parado con `kill -- -PGID`).
  **14 bien y 0 mal**: IMAP con TLS y con STARTTLS, SMTP, los certificados
  de otra raíz y de otro nombre rechazados, ninguna clave sin cifrar, el
  aviso de la bandeja, la ventana en claro (1280 × 800) y en oscuro
  (1920 × 1080), el borrador guardado solo con «ñ», «\» y «@», recuperado
  y enviado (el asunto, el texto y el HTML con `<b>`), sin ASan ni UBSan.
- `correo64/pruebas/qemu_correo64.sh PROGRAMAS SALIDA`: en Hispa-64 de
  verdad (QEMU, UEFI, la red de usuario; en el PC de Albinyana, sin KVM),
  **10 bien y 0 mal**, en claro y en oscuro: la autoridad importada de un
  disco aparte, la cuenta por TLS (BearSSL) desde Hispa-64, la ventana, la
  **notificación del correo nuevo** (el anfitrión manda un correo, la
  bandeja lo ve por IDLE, VENTANAS lo enseña), escribir con el **teclado
  español** por el monitor (ñ, \ y @) y enviar (llega tal cual); la Agenda:
  una cita escrita por el teclado y el **aviso fijo del vigía** («Posponer
  10 min», «Hecho»).
- DeepSeek de abogado del diablo (TLS, avisos, STARTTLS): arreglado lo que
  se confirmó en el código (las autoridades del usuario sin seguir enlaces
  ni de otro dueño en /tmp; el certificado rechazado, solo el de esa
  conexión; una espera cumplida a medias ya no pasa por un cierre limpio;
  los avisos copian la orden con el cerrojo, acaban sus cadenas y solo
  lanzan los programas solos y las dos órdenes de la Agenda: un aviso no
  puede hacer `CORREO --importa-autoridad`).
- `imagen.sh` y `instalar/hazins.sh` quitan `efi_uga` si GRUB no lo trae
  (GRUB 2.14 del PC de Albinyana).
- Capturas para Carlos: `Pruebas/Pendientes/Capturas/Correo-64/` y
  `Agenda-64/` (las de QEMU y las del anfitrión).

Lo que queda: la lista de las notificaciones de hoy y «No molestar» en la
barra (tanda 1); la tarjeta de los avisos va siempre en claro (VENTANAS aún
no lee el tema); el campo oculto de `ui.c` (el Correo y la Agenda ponen los
puntos ellos mismos); Escudo para los adjuntos cuando llegue a Hispa-64;
OAuth2; el HTML por Ladybird sin scripts (ahora, el visor propio de
`html.c`).

## 43. Los accesorios de Hispa-64 (30/11/2026, rama `h64-accesorios`)

*([0.14] La ventanita de avisos de esta rama (`oficina/comun/avisa.c` de los accesorios) ya no está: el Reloj avisa con el globo de VENTANAS, fijo y con el sonido que insiste (sección 49, «Las notificaciones, en una»).)*

La tanda 3 del plan de llevar las herramientas de Hispa-Pentium a Hispa-64
(«mejoradas, dignas de x64»): los accesorios de Pentium (Calculadora, Reloj
y Mapa de caracteres, en Castel de 32 bits: `ucalc.cas`, `ureloj.cas`,
`ucaract.cas`), el Bloc de notas (`bloc*.cas`) y un **Lector de PDF con
ventana**, que Hispa-64 no tenía (solo la orden PDF; Ladybird no abre PDF).
No se han traducido línea a línea: están escritos otra vez en C, con la cara
de la Oficina 64 (rama `h64-oficina`: el tema claro y oscuro, la cinta, la
letra a la escala, los iconos de una tinta), aprovechando la lógica de los de
Pentium (los festivos, el formato de los lenguajes del Bloc, Myers para
comparar, el motor de Hispa-PDF tal cual). La rama sale de `h64-oficina`
(1036cb6b), que sale de `hispa64` (d9f23464).

### Lo común (`programas/accesorios/ap.c`)

- La ventana, el tema y la letra de los ajustes de la oficina (los mismos
  para todos: `hoy_inicia`); `--oscuro` y `--claro` para esa vez.
- La cinta: con pestañas y botones (Bloc y Lector) o **sencilla** (solo las
  pestañas, que son los modos, y los rápidos: Calculadora, Reloj, Mapa). Los
  rápidos de todos: A−, A+, oscuro, «☰» (el menú del programa) y la ayuda
  (F1). Ctrl+Tab y Alt con la letra, la pestaña siguiente.
- Un cuadro a la vez (el aviso, la pregunta de dos o tres botones, «Acerca
  de»), con lo de detrás atenuado; la barra de estado con el aviso y la
  ayuda de lo que tiene el ratón encima; los ajustes de cada programa en
  `$HOME/.config/<programa>/` (escritos a otro y renombrados).
- **La DejaVu Sans entera** (`ap_letras.c`): las letras de la oficina están
  recortadas a Europa occidental (no tienen √, π, ☰, ⌫, el griego ni el
  cirílico). Los accesorios cargan delante la de la unidad (`/DEJAVU.TTF`,
  unas 5.900 letras, que ya usaba el Navegador; si no está, la ponen
  `hazaccesorios.sh`), sin meter 750 KB en cada programa.
- Dos piezas nuevas para la biblioteca común (`oficina/comun`, para juntar
  con `h64-oficina`):
  - `avisa.c`: **las notificaciones**. Hasta que VENTANAS sepa pintarlas
    (el globo abajo a la derecha del plan, sección 3), una ventana pequeña
    centrada con su icono de una forma (la campana, el reloj de arena, la
    exclamación), el título, el texto y dos botones; suena con SONAR
    (`AVISO.WAV`), otra vez cada 5 s si se pide.
  - `archivo_hoy.c`: **el cuadro de abrir y guardar** de hoy: los sitios a
    la izquierda (Documentos, Casa, Descargas, los discos `/sata*`, `/usb*`,
    `/nvme*`), las carpetas primero y con «▸», el nombre, el tipo.

### La Calculadora (CALCULADORA)

Cuatro modos (las pestañas): **Estándar** (de bolsillo: de izquierda a
derecha, 2 + 3 × 4 = 20), **Científica** (con la prioridad de siempre: 2 + 3
× 4 = 14, paréntesis, sen/cos/tan y sus inversas en grados o radianes, log,
ln, 10ˣ, eˣ, xʸ, ʸ√x, n!, |x|, π, e, Exp; la cuenta entera a la vista),
**Oficina** (los euros con dos decimales redondeados como en el comercio, la
**cinta** que se copia, se guarda en Documentos y se borra, **+IVA** y
**−IVA** con el 21, 10, 4 o 0 % y la cuota a la vista, la **retención** del
15 %) y el **Conversor de unidades** (longitud, superficie —con la fanega y
el jornal—, volumen y cocina —cucharada, taza, vaso—, masa, temperatura,
velocidad, tiempo, datos —kB y KiB—, energía, potencia, presión, ángulo y
consumo de combustible; el valor en todas las unidades a la vez).
El **historial** de cada «=» (se pulsa y vuelve ese número). Las cuentas son
**decimales** (`decimal.c`: mantisa de 18 cifras, 128 bits por dentro): 0,1 +
0,2 = 0,3; lo que no es exacto (senos, logaritmos), con long double y 16
cifras, y los ángulos de siempre exactos (sen 30° = 0,5; tan 90°, «No
existe»). Todo con el teclado (las teclas de la de Pentium; Ctrl+C y Ctrl+V,
la memoria con Ctrl). Nada solo por el color: la memoria se ve con su valor
(«M = 12»), Inv y los grados con su rótulo, la tecla encendida con su raya.

### El Reloj (RELOJ)

- **Reloj**: con agujas y en cifras, la fecha larga, la semana ISO, el día del
  año, la zona (UTC+1, «horario de verano»), el festivo de hoy o el próximo,
  la alarma que viene.
- **Calendario**: el mes con las semanas; los festivos de España de la tabla
  de `festivos.cas` (los nacionales, los de cada comunidad con sus listas de
  2026 y 2027 y las reglas de siempre para los demás años, los locales de
  Albinyana; la comunidad y el municipio se eligen; los propios, en
  `festivos.txt`), marcados con su letra **N**, **C** o **L** y en negrita; hoy,
  con marco grueso; la lista del mes a la derecha.
- **Alarmas**: las que se quieran (una hora, un nombre, unos días o una vez),
  con un interruptor que dice «Sí» o «No». **Suenan aunque el Reloj esté
  cerrado**: las vigila `RELOJ --vigia`, un proceso pequeño sin ventana que
  arranca el Reloj cuando hay alguna encendida, duerme hasta la siguiente
  (mira el archivo cada 20 s por si cambian) y, a su hora, avisa con la
  notificación («Parar» o «Posponer 10 min»); las de una vez se apagan solas,
  y cuando no queda ninguna se va. Uno solo a la vez (`vigia.pid`).
- **Cronómetro** con vueltas (la mejor y la peor, con su palabra) que se copian.
- **Cuenta atrás** con lo de siempre a un clic (1, 3, 5, 10, 15, 30 min, 1 h) y
  el anillo que se vacía; si se cierra el Reloj con ella en marcha, la sigue
  el vigía.
- **Mundo**: la hora de las ciudades elegidas (75 en la tabla, `zonas.c`), con
  su horario de verano (las reglas de la UE, EE. UU., Chile, Australia, Nueva
  Zelanda, Israel y Egipto: Hispa-64 no lleva la base de las zonas), la
  diferencia, si allí es hoy, mañana o ayer, y de día o de noche (con un sol
  o una luna y la palabra).

### El Mapa de caracteres (CARACTERES)

Todas las letras de la DejaVu Sans (5.822), por bloques de Unicode con su
nombre en español, y «Usados hace poco». **Buscar mientras se escribe**: por
el nombre en español («eñe», «flecha a la derecha», «euro», «alfa
minúscula», hechos por `haznombres.py` como `hazcaract.py` de Pentium), por
el de Unicode en inglés («rightwards arrow»), por el código («U+00F1») o por
la letra misma; lo más parecido, primero. La elegida, en grande, con su
código, sus octetos en UTF-8, cómo se escribe en HTML y **con el teclado
español** («AltGr + E», «´ y luego A»). «Para copiar»: Intro o doble clic
van juntando letras, y «Copiar todo».

### El Bloc de notas (BLOC)

Más allá de NOTAS (que se queda: lo usan las pruebas de las etapas 8 y 13):
**pestañas** (con «•» si hay cambios; × para cerrar, + para otra), **buscar y
reemplazar** con mayúsculas o sin ellas, la palabra entera y **expresiones
regulares** de POSIX (Ctrl+R; \1 a \9 y & al reemplazar; «3 de 12»; lo
encontrado recuadrado y subrayado), **los colores de cada lenguaje** con las
tablas `.LEN` de Pentium (C, Castel, Python, JavaScript, HTML, CSS, INI,
BAT, NASM, BASIC; y las propias en `$HOME/.config/bloc/lenguajes/`): las
claves y los tipos además en negrita, los comentarios en cursiva; **UTF-8**
(y los de Latin-1/Windows-1252, que se abren bien y se guardan como
estaban), el BOM, LF o CRLF; **comparar** con otra pestaña o con un archivo
(una pestaña de solo leer con «−» y «+» delante de cada línea y F7 para ir
de un cambio a otro); el **guardado automático**: a los 5 s de dejar de
escribir (o al minuto seguido) una copia de cada pestaña con cambios en
`recupera/` de la carpeta de la oficina, sin tocar el archivo, y **recuperar**
la vez siguiente si se cerró de golpe; deshacer y rehacer por palabras, los
números de línea, sangrar varias líneas, mayúsculas/minúsculas, ordenar,
quitar los espacios del final, ir a una línea, la fecha (F5), la letra del
texto con Ctrl+rueda. Los atajos de hoy (Ctrl+N, O, S, W, F, H, A) y los de
Pluma (Ctrl+G, B, L, E). Lo que no hace todavía: abrir archivos grandes sin
cargarlos enteros (hasta 64 MB, enteros) y partir las líneas largas.

### El Lector de PDF (LECTOR)

Con el motor de Hispa-PDF (`castel/nucleo32/pdf`, sin cambiar: su pintor, su
texto, su cifrado; sus `fmt`, `dice`... se compilan con otro nombre para no
chocar con los de la oficina, `lector/puente.c` da lo que pide su `so.h`).
Las páginas una detrás de otra (la rueda, las flechas, RePág/AvPág, arrastrar
con el ratón), el zoom (al ancho, página entera, de 25 a 400 %, Ctrl+rueda),
**girar la vista**; a la izquierda las **miniaturas** (la de ahora con marco
grueso) o el **índice** (`/Outlines`, con los destinos con nombre); **buscar
en todo el documento** (sin mayúsculas ni tildes; recuadrado y subrayado en
la página, «1 de 2 · página 2»); **imprimir** (el PDF tal cual a la impresora
de IPP de siempre, con IMPRIMIR); copiar el texto de la página; las
propiedades; los PDF con contraseña (la pide). Y **rellenar los formularios
sencillos** (`formulario.c`): los campos de texto, las casillas y los botones
de opción del `/AcroForm` se ven recuadrados de punteado, se pulsan y se
escribe (Tab, el siguiente); al guardar, una **actualización incremental**:
el PDF de antes tal cual y detrás los objetos cambiados, cada campo de texto
con su aspecto `/AP` hecho aquí (Helvetica, WinAnsi), `/NeedAppearances` y una
tabla nueva con `/Prev` (también si la de antes es un flujo, PDF 1.5). Los
PDF cifrados no se guardan (se dice por qué).

### Lo que toca fuera de lo suyo

- `ventanas.c` (VENTANAS): cinco entradas más en el menú Inicio (Lector de
  PDF, Bloc de notas, Calculadora, Reloj y calendario, Mapa de caracteres;
  «Notas» pasa a «Notas (las rápidas)»), `N_PROGS` 10. Sale solo lo que está
  en la unidad.
- `hazventanas.sh` llama a `accesorios/hazaccesorios.sh`; `imagen.sh` los pone
  en la imagen del usuario.

### Cómo se ha probado

- **En el anfitrión** (`programas/accesorios/pruebas_accesorios.sh`, con ASan
  y UBSan; lo pasa la batería, en la etapa 8): **20 bien y 0 mal**. Las
  cuentas (0,1 + 0,2; la de bolsillo y la científica; el %, entre cero, sen
  30°, 2^10, ³√27, Exp), el IVA y la cinta (12,345 + 7,25 = 19,60), el
  conversor; los festivos (Cataluña 2026: 14; Madrid 2027) y los relojes del
  mundo con su verano (Nueva York, Sídney y Santiago el 22/11/2026); una
  alarma nueva con el teclado y el vigía que la hace sonar y se va; la cuenta
  atrás que sigue el vigía; el cronómetro y sus vueltas (con «pasa» del
  guion); buscar en el Mapa por «eñe», «U+20AC», «rightwards arrow», «alfa»;
  en el Bloc, comparar, los colores de C, escribir con ñ, \, @ y € y guardar,
  reemplazar todos con una expresión (\1), la copia a los 5 s, el cierre de
  golpe y «Recuperar»; el Lector: rellenar el formulario con la tabla clásica
  y con la de flujo (`qpdf --check` sin quejas y `pdftotext` lee el nombre con
  tildes de su aspecto), el índice, buscar, la ventana. Salieron y se
  arreglaron: el nombre del cuadro de guardar no se sustituía al escribir
  (el foco iba a otro control), el vigía posponía la cuenta atrás con el
  título de una alarma, un grupo de botones de opción se escribía antes de
  tener su /V, los avisos de `longjmp` (-Wclobbered).
- **En Hispa-64 de verdad** (la etapa 8 de `pruebas.sh`): la Calculadora y el
  Bloc desde el menú Inicio, con el teclado español del monitor de QEMU (12+30=
  da 42; «Año ñ \ @ €» guardado en el disco FAT32): pasado aparte, con lo
  mismo que la etapa 8, en QEMU con KVM (todo bien, y el menú Inicio con las
  nueve opciones y «Consola» en su sitio). La batería entera no se ha podido
  pasar en verde: el VPS iba a carga 25-30 (producción) y en el PC de
  Albinyana el usuario no puede abrir `/dev/kvm` (sin KVM, con TCG, las
  pruebas de tiempos se pasan del plazo: 104 bien y 6 mal al pararla, ninguna
  de los accesorios; y el trampolín, por su NASM más nuevo).
- **Las capturas** para Carlos (`capturas_accesorios.sh`: QEMU, UEFI, 1280 × 800,
  claro y oscuro): `/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Accesorios-64/`.

### Lo que queda

- Las notificaciones en VENTANAS (el globo de la esquina, la lista de hoy, «No
  molestar»): hoy son ventanas pequeñas centradas.
- El Lector: firmar, anotar, los campos de lista (`/Ch`), imprimir solo unas
  páginas, las páginas a la vez de dos en dos; el texto para elegir con el ratón.
- El Bloc: los archivos muy grandes sin cargarlos enteros, partir las líneas
  largas, plegar los bloques (las tablas ya lo dicen).
- El Mapa: los emoji en color (la DejaVu solo trae los de una tinta).

## 44. La multimedia de Hispa-64 (30/11/2026, rama `h64-multimedia`)

*(Sección sin número: la junta le pondrá el suyo, detrás de la de los juegos.)*

Lo que pidió Carlos: llevar a Hispa-64 el Mirador, Pintura y el Reproductor
de Hispa-Pentium (los paquetes `mirador`, `pintura` y `reproduc` de
`pentium-0816`), **mejorados**, con el aspecto de la Oficina 64. Van en el
paquete «multimedia» (`castel/nucleo64/programas/multimedia/`), que se hace
con `hazmultimedia.sh` (cada programa con su `haz64.sh`) y entra en la imagen
con `MULTIMEDIA=1` (`imagen.sh`, como `JUEGOS=1`); en el menú Inicio, si
están: «Mirador (fotos)», «Pintura (dibujo)» y «Reproductor (música, radio y
vídeo)».

### Las decisiones

- **El aspecto, el de la Oficina 64** (la rama `h64-oficina`, juntada aquí
  en su `1036cb6b`): `oficina/comun` (`tema.h`, `ui.c`, `hoy.c`, la cinta en
  Pintura; la «barra sencilla» —los botones y un menú ☰— en el Mirador y el
  Reproductor), el claro y el oscuro de los ajustes de cada usuario, la letra
  a la escala. Los colores, solo los del tema; el contraste de lo que pinta
  cada programa, medido (`--contraste` en el Mirador). Nada solo por el
  color: lo elegido con un marco grueso y en negrita, lo encendido con una
  raya debajo.
- **Compilado con el compilador cruzado** (`build/cruzado`, estático), con
  `multimedia/comun/oficina64.sh` (lo común de los tres `haz64.sh`).
- **Las imágenes de hoy, una sola biblioteca** (`multimedia/comun/imagenes.c`,
  para los tres): JPEG con libjpeg-turbo (descomprimido ya a 1/2, 1/4 u 1/8
  para las miniaturas; también CMYK), PNG, GIF animado, BMP, TGA, PSD y PNM
  con stb_image (sus funciones `static`: no chocan con las de Pintura), WebP
  con libwebp (también los animados; las miniaturas, ya pequeñas al
  descodificar), AVIF con libavif y dav1d (también las secuencias), y **HEIC**
  con `heif.c` (el contenedor HEIF, nuestro: `meta`, `iinf`, `iloc`, `iref`,
  `iprp`, `idat`; las rejillas de los iPhone, la transparencia «auxl», `clap`,
  `irot` e `imir`, los colores de `colr nclx` o del HEVC, el EXIF) y
  **libde265 1.1.3** para el HEVC, en el ayudante DE265 (abajo; los trozos,
  en 4 hilos con un ayudante cada uno). Escribir: PNG (stb_image_write con zlib), JPEG (libjpeg-turbo) y
  WebP (con y sin pérdida). Las bibliotecas que ya hizo Ladybird
  (`build/<nombre>-obj`) se usan tal cual y no se tocan; libde265 y las que
  falten, en `build/mm-h64` (`multimedia/comun/hazlibs.sh hispa64`); las del
  anfitrión, en `build/mm-anf` (`hazlibs.sh anfitrion`).
- **libde265 es LGPL-3.0 o posterior, y va aparte**: ni el Mirador ni Pintura
  ni el Reproductor la llevan dentro (siguen siendo GPL-2.0 o posterior). Va
  como biblioteca compartida, `libde265.so.0` (sustituible: lo que pide la
  LGPL), con un ayudante pequeño, **DE265** (`multimedia/comun/de265ayuda.c`,
  dinámico con ld-musl): `heif.c` le pasa los NAL de cada trozo por un
  `socketpair` (su descriptor 3; `send` con `MSG_NOSIGNAL`) y recibe los
  planos Y, Cb y Cr (lo que dice se comprueba: no se fía de él); los colores
  los pasa `heif.c`. Un ayudante por hilo en las rejillas. Sin DE265, las HEIC
  dicen «falta el ayudante DE265» y lo demás va. `hazmultimedia.sh` deja
  `DE265` y `libde265.so.0` en la unidad (con `MULTIMEDIA=1`).
- **EXIF**, nuestro (`multimedia/comun/exif.c`): la cámara, el objetivo, la
  fecha, la exposición, la distancia focal, el flash y el GPS, con cada
  desplazamiento comprobado.
- **Sin SDL**: el sonido del Reproductor va por `/dev/dsp` (OSS) directo, sin
  pasar por SDL 2 (lo de `h64-juegos`); aprovecha el `SNDCTL_DSP_SETFRAGMENT`
  de verdad que trae esa rama, sin depender de él.

### El Mirador (`multimedia/mirador`)

`MIRADOR [--oscuro|--claro] [--galeria] [--datos] [--sin-animacion] [FOTO | CARPETA]`.
Lo nuevo respecto al de Pentium: la **carpeta como galería** (G: miniaturas
en cuadrícula, las carpetas de dentro y «Subir»; las miniaturas en otro hilo,
primero las que se ven), la **tira de miniaturas** debajo de la foto, el
**zoom suave** (la rueda donde está la flecha, con una animación corta; al
alejar, la media de los puntos por capas a la mitad, a la cuarta parte...,
con el bilineal; al acercar, bilineal hasta el 400 % y luego los puntos tal
cual), **girar** (y la orientación de la cámara, sola), el **pase de
diapositivas** con fundido (F5), la pantalla completa (F11), los **datos de
la foto** (I: EXIF y el archivo), y los formatos de hoy (WebP, AVIF, HEIC).
Lo que hace, por la serie: «mirador: ...» (`lista`, `imagen`, `miniaturas`,
`zoom`...).

La pantalla completa es la ventana maximizada sin la barra ni la tira: la de
verdad (sin el marco ni la barra de tareas) vendrá con la de `h64-juegos`
(`completa()` de VENTANAS). «Usar como fondo de escritorio» no está: VENTANAS
aún no tiene fondo (`so_fondo_escritorio` da -1 en Hispa-64).

### Pintura 64 (`oficina/pintura` con `OFI_HOY`, y `multimedia/pintura/haz64.sh`)

Pintura 2 de Pentium, con lo de hoy solo al compilar para 64 (la de Pentium
se ve y se comporta igual; sus pruebas siguen pasando): la **cinta**
(Archivo, Herramienta, Imagen, Capas, Ver; los rápidos), el tema claro y
oscuro, las **capas** (panel a la derecha: ojo, miniatura, nombre,
opacidad; nueva, duplicar, borrar, subir, bajar, combinar, aplanar; la
activa se ve por la forma, la oculta con el ojo tachado y «(oculta)»), el
**deshacer sin límite** que también deshace lo de las capas, **OpenRaster**
(.ORA: las capas en un ZIP, el estándar de GIMP y Krita; también la copia
del guardado automático), **WebP** (abrir y guardar, con calidad o sin
pérdida), abrir AVIF y HEIC, y el guardado automático con «Recuperar una
imagen». Archivos nuevos: `capas.c`, `formatos_hoy.c`, `ventana_hoy.inc`,
`fuentes_hoy.lst`.

### El Reproductor 64 (`multimedia/reproductor`)

El motor de Pentium tal cual (MP3 y MP2, OGG Vorbis, FLAC, WAV, MOD, XM, S3M,
IT; sin huecos, fundido, ReplayGain, el ecualizador) con una cara nueva
sobre `oficina/comun` («barra sencilla») y lo de hoy: **biblioteca por
carátulas**, **listas**, **radio por Internet** (MP3 y Ogg Vorbis, los
metadatos ICY, http y https con el programa CURL de Hispa-64 por un tubo),
**podcasts** (RSS: escuchar en directo o bajar, escuchados y nuevos),
**vídeo** MPEG-1 con MP2 (pl_mpeg, MIT), y el CD de música con los ioctl de
Linux sobre `/dev/sr0` (dirá «sin lectores» hasta que el núcleo 64 lea
ATAPI). El motor y lo nuevo van en un objeto con solo los `rpx_*` a la vista
(`ld -r` y `objcopy -G`): sus `so_*` no chocan con los de la oficina y el
código de Pentium no se toca. El sonido por `/dev/dsp` sin SDL. En
`terceros/libxmp-lite/src/mix_all.c`, «`<< 8`» de un negativo pasa a
«`* 256`» (UBSan; el mismo resultado).

### Cómo se ha probado

En el anfitrión con ASan y UBSan (`multimedia/pruebas.sh`, en el PC de
Albinyana): Mirador 19 bien de 19 (y `imagenes.c` 19 de 19: JPEG, PNG, GIF,
WebP, AVIF y HEIC comparados con lo esperado —la HEIC en rejilla con irot a
40,6 dB—, EXIF, escribir, las orientaciones, el fuzz de 420 archivos),
Pintura 64 41 de 42 y luego 42 de 42 (lo que fallaba era la prueba de los
ICO con el ImageMagick 7 del PC: traída la de `pentium-0816`), Reproductor
22 de 22 (MP3, OGG, FLAC, WAV, ADPCM y MOD iguales muestra a muestra al motor
de Pentium; la radio con un servidor de prueba; los podcasts; el vídeo
frente a ffmpeg; el contraste). Las capturas, en
`/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/{Mirador,Pintura,Reproductor}-64/`.

Dentro de Hispa-64 (`prueba_multimedia.sh`; la imagen hecha en el PC de
Albinyana con `MULTIMEDIA=1`, 6 bien de 6): MIRADOR con la foto HEIC en
rejilla (el ayudante DE265 en 4 hilos; el pantallazo con los colores en su
sitio), las miniaturas de la carpeta, la galería y abrir desde ella; PINTURA
y REPRODUC con su ventana de hoy. Los tiempos: en el PC, sin KVM (su usuario
no puede abrir `/dev/kvm`: QEMU emula), la HEIC tarda 7,3 s y las 8
miniaturas 10,6 s; en el servidor con KVM, 159–281 ms y 504–553 ms (en el
anfitrión, con ASan, 72 ms y 238 ms). Los binarios, sin símbolos: MIRADOR
2,4 MB, PINTURA 2,7 MB, REPRODUC 3,0 MB, DE265 16 KB y libde265.so.0.

**Una parada del núcleo** (no es de la multimedia, pero la saca): en una
de las capturas (el servidor a carga 25, 4 procesadores con KVM) Hispa-64 se
paró con «un procesador no contesta al aviso de vaciar su TLB»
(`Smp64.derriba_espacio` ← `Espacios.quita_rango` ← `Sistema.desmapea_`,
mientras el Mirador hacía sus miniaturas y arrancaba los ayudantes en
varios hilos). Repetida, no salió. La serie, en
`Capturas/Mirador-64/serie/qemu-heic-claro-parada-TLB.serie.txt`: para
quien lleve el planificador y el APIC (0.13.3) o `h64-estable`.

**La batería entera** (`pruebas.sh`, en el PC de Albinyana, con 24 hilos y
sin KVM: QEMU emula; el PC, a carga 20–30 por las otras ramas): **180 bien y
12 mal**, en 3 h. Los 11 de fuera de la multimedia son del PC y no de la
rama (salen igual en las baterías de las otras ramas allí): el trampolín
(NASM 3.01 frente al 2.16 del servidor), cinco plazos cumplidos (código 124)
o tics que no llegan con QEMU emulando, la red por USB y TCP con
`red=ambos`, la Broadcom de mentira, la clave de `hazclave.sh` (gpg) y
Secure Boot. La multimedia: en el anfitrión, Mirador 18, Pintura 42 y
Reproductor 22, sin ningún mal; dentro de Hispa-64, el Mirador dio con la
parada de la TLB de arriba (con QEMU emulando y el PC cargado). Con el
servidor tranquilo y KVM, 3 de 3 bien (la HEIC en 150–301 ms). La parada
solo ha salido con el equipo muy cargado (los procesadores de QEMU sin
turno más de 2 s); aun así, queda apuntada para el núcleo.

## 45. La tanda 7: la seguridad y la red privada (30/11/2026, rama `h64-seguridad`)

Lo que tenía Hispa-Pentium (los paquetes escudo, escbase, escmes y escdia,
ssh y tailscal de la 0.8.16) llega a Hispa-64 mejorado, y con lo que pedía al
núcleo: el túnel (TUN), el cortafuegos y los avisos del antivirus. Lo de la
revisión de seguridad que toca a esto (F3-F8 de la parte 5, W2) se tiene en
cuenta: lo nuevo del núcleo solo lo abre uid 0, y lo que escribe en /tmp lo
hace sin seguir enlaces.

### Las decisiones

- **El túnel, como TUN de Linux** (`tun64.cas`, `/dev/net/tun`): TUNSETIFF
  (IFF_TUN, con o sin IFF_NO_PI) da `tun0` (y `tun1`: dos a la vez); la IP,
  la máscara y la MTU con un ioctl propio (TUNHISPAIP), las redes de más que
  van por él con otro (TUNHISPARUTAS: las AllowedIPs de WireGuard, las
  subredes de Tailscale; Ip64.ruta las mira después de las subredes de las
  tarjetas y antes de la puerta de enlace) y los nombres de la red con otro
  (TUNHISPANOMBRES: salen en /etc/hosts; MagicDNS sin servidor de DNS). read
  da un paquete IP; write mete uno como si hubiera llegado por la interfaz
  (pasa por el cortafuegos). Para la pila, el túnel es una tarjeta más
  (Redcom64.T_TUN): lo que sale va a su cola sin Ethernet ni ARP (sale_ip) y
  lo que entra llega con 14 octetos de mentira delante (entra_trama, como lo
  de cualquier tarjeta). Al cerrar el último descriptor, la interfaz se apaga
  y su hueco queda para la siguiente. Solo IPv4 por el túnel (Tailscale da
  100.x; IPv6 por él, más adelante). Solo uid 0 (los servicios WG y
  TAILSCALE).
- **El cortafuegos, en el núcleo y con estado** (`cortaf64.cas`), antes de
  UDP, TCP e ICMP, para lo que entra por las tarjetas y los túneles (nunca
  por «lo»): un SYN sin ACK solo pasa a un puerto abierto; lo de las
  conexiones que ya hay, sí (las que se abren desde aquí vuelven con SYN y
  ACK); UDP pasa si es la respuesta a lo que ha salido (el puerto propio, la
  otra IP y su puerto en los últimos 3 minutos: DNS, NTP, WireGuard, los
  relevos), DHCP y DHCPv6, o a un puerto abierto; el ping, si se deja; lo
  demás de ICMP e ICMPv6 (las respuestas, «no se llega», los vecinos y el
  router), siempre. Lo que llega por un túnel, todo si se confía en él (lo de
  siempre: es la red privada de uno). Las reglas, «PUERTO/tcp|udp:ámbito»
  (todos, local —10/8, 172.16/12, 192.168/16, 169.254/16, la misma subred;
  en IPv6 fe80::/10, fc00::/7 y el mismo prefijo— o tunel). Se habla con él
  por `/dev/cortafuegos`: leerlo da cómo está, las reglas y los 8 últimos
  bloqueos; escribirle órdenes (solo uid 0). Sin nada, apagado (como hasta
  ahora: así las pruebas de antes no cambian); «cortafuegos» en la línea del
  núcleo, encendido. Lo enciende SEGURIDAD al arrancar el escritorio con lo
  guardado (por omisión: encendido, el ping sí, el túnel de confianza).
  Lo bloqueado no contesta (ni RST ni «puerto inalcanzable»): el equipo no se
  deja ver. Es el «cortafuegos» de Pentium (CORTAFUE.INI de Escudo, que lo
  aplicaba RED.BIN), en el núcleo y con estado.
- **Los avisos para el antivirus** (`vigia64.cas`, `/dev/escudo`), como
  fanotify en sencillo: «E» cuando se cierra lo que se ha escrito (la última
  referencia: Vfs64 marca el Abierto al escribir) o se renombra un archivo
  (el «.part» de una descarga que pasa a ser el bueno); «X» antes de ejecutar
  lo que no es de la unidad del sistema. Si el lector lo pide
  («veredicto=si»), execve espera su respuesta («si ID» o «no ID»: EACCES)
  hasta 3 s; sin respuesta, corre: un antivirus colgado no deja el equipo sin
  poder arrancar nada. Un solo lector y solo uid 0; lo del propio lector y
  de sus hijos no se avisa. Llegan por ganchos (Procesos.al_ejecutar,
  Vfs64.al_escrito): Procesos y Vfs64 no pueden importar Vigia64. Lo que se
  ejecuta se revisa por su ruta: entre la revisión y la carga podría
  cambiar (como con fanotify sin FAN_OPEN_EXEC_PERM sobre el descriptor);
  el sitio de lo que se ejecuta fuera de la unidad es /casa y las memorias, y
  lo que se escribe ahí ya se ha revisado al cerrarse.
- **Los dispositivos nuevos, aparte**: `dispseg64.cas` reparte entre los
  tres; Disp64 solo le pregunta (una línea en cada función suya). Las
  clases de archivo abierto, 40 a 42 (lejos de las de las otras ramas).
- **Los programas de Pentium, enteros**: el transporte de SSH
  (`castel/nucleo32/ssh/ssh.c`), WireGuard (`wg/wg.c` y `wgmain.c`),
  Tailscale (`tailscale/ts.c`, `control.c` con ts2021, Noise y HTTP/2,
  `derp.c`, `json.c`) y la criptografía (`hispac/cripto.c`) se compilan sin
  tocarlos con una capa de 64 (`programas/seguridad/comun`: `hispa.h`, que
  se mete delante con `-include` y deja sin efecto la de Pentium, y
  `hispa_posix.c`: el registro, los archivos, el azar de getrandom, la red
  con sockets, TLS 1.2 con BearSSL y las autoridades de `w32/tls/anclas.h`,
  y el túnel con /dev/net/tun). `wgmain.c` y `ts.c` se incluyen en
  `red/wg64.c` y `red/ts64.c`, que les ponen la orden de 64: lo de Pentium y
  lo de 64 es el mismo código (la sección 4 del plan: un solo árbol).
- **Tailscale: el de C, no el de Go.** Go no tiene Hispa-64 entre sus
  sistemas; con lo de Linux (GOOS=linux, musl) necesitaría además lo que su
  runtime y tailscaled piden al núcleo y aquí no hay (netlink para las rutas
  y las direcciones, los ioctl de TUN de Linux enteros, /proc/net, epoll con
  todo lo de Go...), y en el VPS no hay Go (no se instala nada). El cliente
  de Pentium, en C y pequeño (300 KB), ya habla con controlplane.tailscale.com
  y con Headscale, por los relevos DERP; lo que le falta (lo directo por UDP
  con perforación de NAT, «disco») es lo mismo en las dos gamas.
- **SSH**: cliente y servidor nuevos para POSIX sobre el transporte de
  Pentium (el informe del encargo, más abajo).
- **El Escudo**: el motor propio de Pentium (motor.c, cvd.c, inflar.c,
  sumas.c: lee las firmas de ClamAV), no libclamav (pide OpenSSL y mucho
  más); el informe, más abajo.
- **SEGURIDAD**: los ajustes (la página «Seguridad» de Ajustes mientras no
  haya Ajustes: Inicio › Seguridad) y lo que lo pone todo en marcha al
  arrancar el escritorio (VENTANAS lanza `SEGURIDAD --arranque` como uid 0,
  antes de la pantalla de entrada).

### Qué hace

| Archivo | Qué |
|---|---|
| `tun64.cas` (nuevo) | /dev/net/tun: TUNSETIFF, TUNGETIFF, TUNHISPAIP, TUNHISPARUTAS, TUNHISPANOMBRES, FIONREAD; read, write, poll; para la pila: tun_sale, tun_recoge, tun_enlace, tun_ruta, tun_nombre |
| `cortaf64.cas` (nuevo) | el cortafuegos: cf_entra (lo que entra), cf_sale_udp (lo que sale por UDP: su respuesta podrá entrar), las reglas, /dev/cortafuegos |
| `vigia64.cas` (nuevo) | /dev/escudo: los avisos E y X, el veredicto con su plazo |
| `dispseg64.cas` (nuevo) | los tres dispositivos para Disp64 (clases 40, 41 y 42) |
| `redcom64.cas` | T_TUN; MAX_IFZ, de 6 a 8 |
| `ip64.cas` | el túnel en recoge_trama, mira_enlace, sale_ip (sin ARP), sale6 (aún no), ruta (sus redes); el cortafuegos en entra_ip y entra_ip6, y cf_sale_udp en udp_envía |
| `disp64.cas` | una línea por función: lo de DispSeg64 |
| `procesos.cas` | el gancho al_ejecutar en execve (lo que no es de la unidad) |
| `vfs64.cas` | el gancho al_escrito: al cerrar lo escrito (la marca ESCRITO en Abierto.marcas, que no ve F_GETFL) y al renombrar un archivo |
| `red64.cas` | /etc/hosts con los nombres de la red del túnel |
| `hispa64.cas` | prepara_cortafuegos («cortafuegos» en la línea) y prepara_vigia |
| `programas/seguridad/comun/` (nuevo) | `hispa.h` y `hispa_posix.c` (la capa de 64 de los programas de Pentium); `estilo.h` y `estilo.c` (los colores de hoy, claro y oscuro, los de `h64-oficina`, hasta juntarla) |
| `programas/seguridad/red/` (nuevo) | `wg64.c` (WG) y `ts64.c` (TAILSCALE) |
| `programas/seguridad/ajustes/seguridad.c` (nuevo) | SEGURIDAD: la orden, la ventana y el arranque |
| `programas/seguridad/escudo/` (nuevo) | ESCUDO y ESCUDOD |
| `programas/seguridad/ssh/` (nuevo) | SSH y SSHD |
| `programas/seguridad/hazseguridad.sh` (nuevo) | todo lo de arriba (desde `hazlos.sh`) |
| `programas/seguridad/pruebas/` (nuevo) | MSEG (la prueba del núcleo), `pruebas_seguridad.sh` (QEMU), `capturas_seguridad.sh`, `escudo.sh`, `ssh.sh` |
| `programas/ventanas/ventanas.c` | `SEGURIDAD --arranque` al empezar; «Seguridad» en el menú Inicio |
| `imagen.sh` | SEGURIDAD, WG, TAILSCALE, ESCUDO, ESCUDOD, SSH y SSHD en la imagen del usuario |

**Las órdenes**:

    SEGURIDAD                       cómo está todo
    SEGURIDAD --ventana             la ventana (cambiar algo pide la contraseña
                                    de un administrador: ADMIN --ventana)
    SEGURIDAD pon CLAVE=VALOR...    (administrador) cambiarlo, guardarlo y aplicarlo ya:
        cortafuegos=si|no  cf_ping=si|no  cf_tunel=confia|normal
        cf_abrir=22/tcp:local,...  escudo=si|no  sshd=si|no  sshd_puerto=N
        sshd_desde=local|tunel|todos  sshd_contrasena=si|no
    SEGURIDAD cortafuegos           lo que dice el núcleo
    WG [arriba [ARCHIVO] | abajo | llave | publica CLAVE]
    TAILSCALE [conectar [URL] | desconectar | olvidar | ip | equipos]

Lo guardado, en `/casa/.hispa/seguridad.txt` (solo uid 0). Los servicios
que arranca SEGURIDAD, con su pid en `/tmp/.hispa-seg/NOMBRE.pid` (los pid
de Hispa-64 no se repiten: pararlo es SIGTERM a ese, nada más) y lo que
dicen en `/tmp/.hispa-seg/NOMBRE.txt`; SSHD abre su puerto en el cortafuegos
(desde la red de casa, si no se dice otra cosa).

**La ventana** (capturas en claro y en oscuro en
`/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Seguridad-64/`): cuatro
tarjetas (Cortafuegos, Escudo, Entrar por SSH, Tailscale), cada una con su
estado (un icono de forma distinta —círculo con ✓, triángulo con !, círculo
con «i»— y su texto: nada solo por el color), sus casillas (con ✓) y sus
opciones (con su punto); los equipos de la red de Tailscale con un círculo
lleno («en línea») o vacío («desconectado») y la palabra. Todo con el
teclado: Tab, Mayús+Tab, Espacio, Esc; el foco, con un borde grueso del
acento. El contraste, medido (estilo_prueba: 18 pares, 4,5:1 el texto y
3:1 los bordes y los iconos, en los dos temas).

### SSH y SSHD (`programas/seguridad/ssh`)

- **SSH** (`ssh64.c`): `SSH [-p PUERTO] [-i LLAVE] [-l USUARIO] [-t|-T]
  [usuario@]equipo [ORDEN...]`; `SSH --llave` enseña la llave propia (y la
  hace si no la hay). La llave Ed25519, en `$HOME/.ssh/id_ed25519` con el
  formato de OpenSSH (0600, y su `.pub`), hecha sola la primera vez.
  `known_hosts` también como OpenSSH: la primera vez, la huella SHA256 y
  «¿Seguir y recordar? (s/n)»; si la llave del equipo cambia, un aviso grande
  y no se entra (código 255). Primero la llave; luego la contraseña, sin eco
  (3 intentos). Sin orden, la terminal del otro en modo crudo (pty-req y
  shell; `~.` al principio de una línea corta); con orden, la ejecuta allí y
  acaba con su código.
- **SSHD** (`sshd64.c`): `--servicio` (lo arranca SEGURIDAD con `sshd=si`;
  hasta 4 conexiones a la vez), `--una` (las pruebas), `--puerto N`; sin
  nada, el estado y la huella. Con cuentas, la llave de
  `/casa/NOMBRE/.ssh/authorized_keys` o la contraseña (Argon2id, con
  `usuarios/cuentas.c`; con `sshd_contrasena=no`, solo llave); sin cuentas,
  solo llave (`/casa/.ssh/authorized_keys`) y como uid 0. Tras una contraseña
  mala, 2, 4 y 6 s; con 3 malas o 6 fallos, fuera; 2 minutos para entrar; más
  de 10 conexiones por minuto desde la misma IP, no se atienden. Al entrar,
  el proceso pasa a ser el usuario (setgroups, setresgid, setresuid, como
  ENTRAR), con HOME, USER, LOGNAME y SSH_CONNECTION; `shell` es /ORDENES y
  `exec` ejecuta el programa de la unidad (con su código) o se lo pasa a
  ORDENES. Con `/dev/ptmx` (la rama h64-terminal), una terminal de verdad;
  sin ella, por tuberías, y SSHD hace de terminal (eco, Retroceso, Ctrl+C al
  grupo, Ctrl+D). La llave del equipo, en `/casa/.hispa/ssh/llave_equipo`
  (formato de OpenSSH, 0600). El registro, «sshd: entra ana (uid 1000) desde
  ... con su llave».
- El transporte es el de Pentium (`nucleo32/ssh/ssh.c`: curve25519-sha256,
  ssh-ed25519, chacha20-poly1305@openssh.com), sin tocar.

### El Escudo (`programas/seguridad/escudo`)

- **El motor, el de Pentium** (`nucleo32/escudo`: motor.c, inflar.c, cvd.c,
  sumas.c, sin tocar; compila sin avisos en 64 bits), no libclamav: libclamav
  pide OpenSSL, pcre2, libxml2, json-c, bzip2 y zlib, y nada de eso está
  para 64; el propio ya pasó la revisión de seguridad de Pentium. Con las
  firmas de verdad (1.048.990), unos 9,4 MB de memoria.
- **ESCUDO**, la orden y la ventana: `ESCUDO RUTA...`, `--lista`,
  `--cuarentena`, `--estado`, `--actualiza [ORIGEN]`, `--en-cuarentena`,
  `--restaura N`, `--borra N`, `--ventana [RUTA]`; 0 limpio, 1 encontrado,
  2 fallo; cada línea con [OK], [!] o [i]. La ventana: arriba el escudo con
  su signo y su palabra; las pestañas Revisar (la casa, las Descargas, cada
  memoria, una ruta escrita), Cuarentena, Registro y Opciones (la activa,
  subrayada y en negrita); A− y A+. Capturas en claro y oscuro en
  `/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Escudo-64/`.
- **ESCUDOD**, al momento: con los avisos del núcleo (/dev/escudo; con
  «veredicto=si» si está la opción «antes de ejecutar»); sin ellos (un
  núcleo de antes), mira cada 3 s las Descargas de cada casa y revisa cada
  memoria nueva. Trae las firmas una vez al día; SIGHUP vuelve a cargar.
  Lo arranca SEGURIDAD (`escudo=si`, lo de siempre).
- **La cuarentena**, por casa (`$HOME/.config/escudo/cuarentena`; lo que no
  es de nadie, la del sistema): el archivo con los octetos cambiados (que no
  se pueda abrir) y su índice; devolverlo lo deja permitido (su SHA-256).
  Los avisos, una línea `fecha|ruta|firma|qué se ha hecho` en
  `avisos.txt` (para las notificaciones, cuando estén).
- **Las firmas** (escbase, escmes, escdia: las de ClamAV de Pentium), del
  catálogo firmado de `actualiza.hispados.es/pentium/` con las mismas
  comprobaciones que PAQUETES (la firma Ed25519 del catálogo con la clave de
  la familia, la serie que no baja, el tamaño y el SHA-256 de cada paquete y
  de cada archivo, todo o nada). Van en `/sistema/escudo/firmas` (las
  escribe uid 0). **El HTTPS de actualiza.hispados.es no vale** (nginx da el
  certificado de *.clicgest.es): mientras no tenga el suyo, se traen por
  HTTP, y lo que vale es la firma del catálogo (como PAQUETES en Pentium).

### Cómo se ha probado

Con el servidor muy cargado (otras ramas compilando a la vez: la carga
media, de 20 a 28), primero lo de esta rama y luego la batería entera.

- **MSEG** (`pruebas/mseg.c`, en QEMU con RED.PRB, sin tarjeta):
  - `MSEG tun` (15): TUNSETIFF da tun0; TUNHISPAIP; un ping de ida y vuelta
    por el túnel (la pila contesta por él, con lo mismo dentro); UDP que entra
    (lo recibe el socket) y que sale (el paquete, por el túnel); el SYN de un
    connect sale por él; TUNHISPARUTAS (10.88.0.0/16: el SYN a 10.88.7.9 sale
    por el túnel); los nombres en /etc/hosts (y uno malo, fuera); tun1 a la
    vez; /proc/net/dev; al cerrarlo, sin nombres; otra vez tun0 (el hueco).
  - `MSEG cortafuegos` (17): con el túnel «normal», el ping no y sí; un SYN a
    un puerto que escucha sin regla, nada (ni RST); con «tunel» y con «local»,
    SYN y ACK; cerrado otra vez, nada; UDP sin pedirlo, no; la respuesta a lo
    que ha salido, sí; desde otro puerto, no; lo que dice (y los últimos
    bloqueos); una regla mal, EINVAL; como uid 1000, leer sí, cambiarlo
    EACCES y /dev/net/tun EPERM; con el túnel de confianza, todo.
  - `MSEG escudo` (9): el lector con veredicto; un segundo, EBUSY; «E» al
    cerrar lo escrito y al renombrar el «.part»; «X» con «no» (EACCES), con
    «si» (corre), sin respuesta (corre a los 3 s: 3.172 ms); lo de la unidad,
    sin esperar; ido el lector, otro puede abrirlo.
- **El cortafuegos por la tarjeta** (e1000 y la red de usuario de QEMU):
  UDP de fuera a un puerto sin regla, nada en 8 s; con «7003/udp:todos»,
  llega; encendido, DESCARGA por HTTP (sha256 bien) y NTP (la respuesta de
  UDP) van; el eco de TCP desde el anfitrión con «7000/tcp:local»; lo que
  dice: los bloqueados (36), las reglas y el último bloqueo («udp
  10.0.2.2:...>7002 eth0»); sin sockets al acabar.
- **WireGuard** contra el del núcleo Linux (un espacio de nombres con wg0,
  como la prueba de Pentium), con el cortafuegos encendido: el apretón de
  manos, tun0 10.9.0.2/24, PING a 10.9.0.1 por el túnel 15 de 15; desde
  fuera, ping a 10.9.0.2 por el túnel 3 de 3; WG abajo: sin sockets ni
  procesos al acabar.
- **Tailscale** contra Headscale (con su relevo DERP y un tailscaled de
  pares, en otro espacio de nombres; la autoridad de prueba con `--ca`): el
  alta (la dirección de Hispa-64, aprobada en Headscale), el nodo en la red,
  los nombres de la red en /etc/hosts (pares-vps), PING a pares-vps por el
  túnel (WireGuard por DERP) 8 de 10; desconectado, sin sockets.
- **SEGURIDAD** en el anfitrión (`capturas_seguridad.sh`, con so_anfitrion.c):
  las capturas en claro y en oscuro (y con el foco), el contraste (18 pares
  bien), la orden y un valor malo.
- **El Escudo** (`pruebas/escudo.sh`, en el anfitrión): 15 bien (la base de
  prueba de Pentium, 35 de 35; los 12 casos de la revisión, sin fallos ni
  cuelgues; cuarentena, devolver y borrar; ESCUDOD por sondeo con un ZIP con
  EICAR en las Descargas y una memoria; las firmas del catálogo firmado de
  verdad y por un servidor local, iguales; un catálogo cambiado y uno viejo,
  rechazados; la ventana con ñ, @ y \; el contraste, 38 de 38); y en QEMU
  (`escudo_qemu.sh`): ESCUDO, la cuarentena, devolver y ESCUDOD con
  /dev/escudo.
- **SSH** (`pruebas/ssh.sh`): 16 bien (SSHD contra el ssh de OpenSSH con llave
  y con contraseña con ñ, €, @ y \; SSH contra un sshd de OpenSSH; los dos
  nuestros; y SSHD dentro de Hispa-64 en QEMU con el ssh del anfitrión).

### Lo que queda (y más adelante)

- **Tailscale**: lo directo por UDP (disco y la perforación de NAT; hoy todo
  por DERP), IPv6 por el túnel, el nodo de salida y «Ir a este equipo» (abrir
  SSH o Archivos desde la lista: cuando estén el Terminal y Archivos).
- **SSH**: la terminal de verdad (con `/dev/ptmx`, rama h64-terminal: ya lo
  usa si está), «Dejar entrar a Claude» (remota.c de Pentium: el código de un
  solo uso, la ventana de lo que se hace y «Cortar»), las llaves con frase,
  los túneles de puertos.
- **El cortafuegos**: las reglas por programa (el plan: «este programa puede
  recibir»), IPv6 en los bloqueos con la dirección entera, y que el registro
  de lo bloqueado se vea en la ventana.
- **Los avisos**: lo que se abre (no solo lo que se escribe o se ejecuta) y
  el veredicto sobre el descriptor (no la ruta).
- **Para juntar**: los colores de `comun/estilo.c` son los de `h64-oficina`
  (tema.h y ui.c): al juntar, `estilo.h` pasa a ser `ui_t`; las
  notificaciones del Escudo (un globo) esperan a `comun/avisa.c`; la página
  «Seguridad» pasa a Ajustes cuando lo haya (h64-accesorios).

## 46. Los juegos, la base (30/11/2026, rama `h64-juegos`)

(Rama `h64-juegos`, desde la 0.13.2, en paralelo con la 0.13.3, la etapa 14
y la de estabilidad: para juntarla después.) El encargo de Carlos: **«un
sistema liviano y estable tanto para oficinas como para juegos»**. La
oficina ya estaba; los juegos, casi sin hacer. Esto es la base: los mandos
en el núcleo, SDL 2 y las tres consolas de Hispa-Pentium, con dos juegos
nuestros para probarlo todo, en un paquete aparte.

### Las decisiones

- **Los mandos, en el núcleo, como en Hispa-Pentium** (`mandos64.cas`,
  nuevo; Usbhid64 solo le pasa el descriptor de informe y cada informe: tres
  ganchos). El analizador de los mandos (`analiza_mando` y `lee_mando` de
  `hiddesc.cas`: los ejes X, Y, Z, Rx, Ry, Rz, deslizador y dial, la cruceta y
  los botones del primer informe que los lleva) y **la configuración de
  MANDOS.INI tal cual** (`usbhid.cas` y `amandos.cas` de la 0.8.16: las 32
  «fuentes» del orden de dentro, el de los mandos tipo Xbox —0 A, 1 B, 2 X, 3
  Y, 4 LB, 5 RB, 6 LT, 7 RT, 8 View, 9 Menu, 10 L3, 11 R3, 12 Home, 13
  Captura, 14–17 la cruceta, 18–25 las palancas—; 100h + n el botón n, 200h
  + 2k (+1 al revés) el eje k, 300h + d la cruceta) y la de fábrica del
  DualShock 4 y del mando Pro de Switch. **El mismo archivo**: un mando
  configurado en Hispa-Pentium vale en Hispa-64 (MANDOS lee el
  `\HISPA\MANDOS.INI` o el `\MANDOS.INI` de Hispa-Pentium de cualquier disco
  si no hay uno propio, y escribe el propio, en `$HOME/.config/MANDOS.INI`,
  con CRLF: se puede copiar de uno a otro).
- **La interfaz, la de joystick de Linux** (`/dev/input/js0` a `js3`), no
  evdev: es la más sencilla que entienden SDL y los programas de siempre (la
  `struct js_event` de 8 octetos —el tiempo en ms, el valor, el tipo y el
  número—, el estado al abrir con `JS_EVENT_INIT`, `JSIOCGVERSION`,
  `JSIOCGAXES`, `JSIOCGBUTTONS`, `JSIOCGNAME`; read que espera o EAGAIN, poll;
  el mando que se va: ENODEV y POLLERR). **Siempre 8 ejes**: 0 y 1 la palanca
  izquierda, 2 LT, 3 y 4 la derecha, 5 RT, 6 y 7 la cruceta (de -32767 a
  32767, arriba negativo, como Linux). Configurado, 14 botones en el orden de
  dentro (así todos los juegos ven el botón de abajo como A); sin
  configurar, el mando tal cual. Y **`/dev/input/mandos`**, lo propio (ioctl):
  el estado de cada mando tal cual y con su configuración (para «Configurar
  mando»), poner y quitar configuraciones y, **solo con `mandosim` en la
  línea del núcleo, mandos simulados**: un descriptor de informe de verdad y
  sus informes, que siguen el mismo camino que los del USB (QEMU no tiene
  mandos USB; así se prueba todo menos el cable). La clase de archivo, la 24
  (`F_MANDO`: deja sitio a las que vengan en las otras ramas).
- **SDL 2.32.10** (zlib), en `terceros/sdl2` (solo los 241 archivos que se
  compilan, mirado con `gcc -MM`), con **tres drivers nuestros**
  (`programas/juegos/sdl/`) y sin tocar las fuentes de SDL (`hazsdl.sh` las
  copia a `build/` y apunta los drivers en sus listas, una línea cada uno):
  - **el vídeo, «hispa64»**: cada SDL_Window es una ventana de VENTANAS; **los
    puntos de la ventana son la memoria compartida misma** (`/dev/shm/hv-…`):
    SDL pinta ahí (`SDL_GetWindowSurface` y el renderer por software) y
    `SDL_UpdateWindowSurface` solo dice el rectángulo sucio: ninguna copia de
    más en el programa. El teclado tal cual (las teclas pulsadas y soltadas,
    con la tabla de Linux de SDL) y el texto (las letras ya hechas con el mapa
    español: SDL_TEXTINPUT), el ratón, la rueda, el foco, cerrar, el tamaño, la
    pantalla completa y el puntero escondido. Sin OpenGL (el renderer por
    software de SDL);
  - **el sonido, «hispa64»**: `/dev/dsp` (cada programa, una voz de la mezcla
    del núcleo) con **poca latencia**: el núcleo respeta ahora
    `SNDCTL_DSP_SETFRAGMENT` como tope de lo que va por delante (antes la
    aceptaba sin hacer nada: un programa que escribe sin parar llenaba el
    anillo entero, más de medio segundo); SDL pide 4 bloques (con 512
    muestras a 48 kHz, unos 43 ms). Y `SNDCTL_DSP_GETERROR`, nuevo: los
    cortes de esa voz (las veces que la tarjeta la ha alcanzado), que cuenta
    Hda64;
  - **los mandos, «hispa64»**: `/dev/input/js*` y `/dev/input/mandos`; la
    cruceta, un «hat» de SDL; configurado, el driver le da a
    SDL_GameController la correspondencia (la misma para todos: el orden de
    dentro), con su firma propia en el GUID (la «h» minúscula era la de hidapi
    de SDL, que le ponía la suya y los botones salían cambiados);
  - estática y compartida: los programas del paquete usan
    `libSDL2-2.0.so.0` (973 KB) con ld-musl, como las bibliotecas de Ladybird;
    `ESTATICOS=1`, cada uno con su copia.
- **VENTANAS, lo justo para los juegos** (`hv.h`, `ventanas.c`): tres
  peticiones nuevas —`HV_P_CRUDAS` (la ventana quiere también las teclas tal
  cual: el suceso `HV_SO_CRUDA`, con el código de Linux, pulsada, soltada o
  repetida), `HV_P_COMPLETA` y `HV_P_VENTANA` (a pantalla completa: sin marco
  ni barra; la de arriba del todo tapa la pantalla y **el tapiz ni se copia**)—,
  la forma del puntero `HV_FORMA_OCULTO`, el búfer de otro tamaño que pide el
  programa (SDL_SetWindowSize: la ventana se pone a él, solo en las de SDL),
  «Juegos» en el menú Inicio (si está el paquete) y, al empezar, `MANDOS
  --carga` (MANDOS.INI al núcleo).
- **Las consolas, las de Hispa-Pentium tal cual** (`castel/nucleo32/consolas`:
  nes.c, sms.c, zx.c, z80.c, psg.c, ay.c), con **su ventana nueva**
  (`programas/juegos/consolas/frontal_sdl.c`, como `frontal.c` en
  Hispa-Pentium; se compila con -DNES, -DSMS y -DZX): la imagen **a escala
  entera copiando filas enteras** (`jg_escala`: la fila se hace una vez y se
  copia e-1 veces con memcpy) en la memoria de la ventana; a pantalla
  completa (F11) la mayor escala que quepa, centrada; al ritmo de cada
  consola por el reloj del núcleo; el sonido con `SDL_QueueAudio`, unos 60 ms
  por delante, **corrigiendo la frecuencia que se le pide a la consola** (como
  mucho un 0,5 %) según lo que haya en la cola, para que el reloj de la
  consola y el de la tarjeta no se separen; los mandos por su sitio, como en
  Hispa-Pentium (el de abajo y el de la izquierda, B en la NES y botón 1 en la
  Master System; el de la derecha y el de arriba, A y botón 2; Home pausa);
  el teclado español del Spectrum; abrir con una lista de las carpetas y los
  archivos (con el teclado o el mando); los .SAV; las ROM del Spectrum, las
  del usuario (se piden la primera vez y se recuerda su carpeta). En pausa,
  10 vueltas por segundo en vez de 60 (sin gastar el procesador).
- **Los juegos nuestros**, para probar SDL de punta a punta: **SERPIENTE** (el
  teclado, la cruceta, los pitidos, la mejor puntuación en
  `$HOME/.config`) y **LADRILLOS** (el ratón, la palanca analógica, a escala
  libre en la ventana o a pantalla completa). Los de terceros que se pensaron
  (SuperTux, OpenTTD...) pesan decenas de MB: quedan para cuando haya un
  catálogo de paquetes de juegos.
- **JUEGOS**, la lista (Inicio › Juegos): recuadros grandes que se eligen con el
  teclado, el ratón o el mando, para jugar desde el sofá; y **MANDOS**,
  «Configurar mando», el asistente de Hispa-Pentium: pide cada control (pulsar
  o mover; Tab, el mando no lo tiene), lo apunta en MANDOS.INI y se lo da al
  núcleo.
- **En un paquete aparte**, no en la base: `hazjuegos.sh` (y `imagen.sh` con
  `JUEGOS=1`; `catalogo64.py paquete` lo hace .H64P). En la base solo van el
  módulo del núcleo y MMANDOS (la prueba, 66 KB).
- **La letra**: SANS.TTF de `terceros/dejavu` (la DejaVu recortada, 38 KB), con
  stb_truetype, en `JUEGOS.TTF`.

### Lo que pidió el coordinador: la pantalla completa lenta de Pentium

En Hispa-Pentium (el Acer) las consolas van fluidas en una ventana y pierden
cuadros a pantalla completa. Aquí se ha mirado desde el principio:

- **la pantalla, con escritura combinada**: sí, en Hispa-64 (`Pagina64`: la
  PAT 1, WC; `mapea_dispo` de /dev/fb0 con `combinada()`); no falta;
- **escalar**: a escala entera, una fila hecha y copiada con memcpy, sin
  tocar punto a punto más que una vez;
- **las copias**: el programa pinta en la memoria compartida (ninguna copia
  suya); el compositor copia la ventana a su búfer de atrás (una) y de ahí a
  la pantalla (otra, a la memoria con WC); a pantalla completa, el tapiz ya
  no se copia antes (era otra copia entera de la pantalla en cada cuadro);
- **el retrazo**: no se espera (el GOP no lo da); cada cuadro, a su hora por
  el reloj;
- **medido**, con la cuenta de los cuadros por segundo (en la barra de la
  consola, «59 c/s», y por stderr cada segundo y al acabar): en QEMU con KVM
  y el servidor muy cargado (otras ramas compilando: carga de 8 a 10 en 4
  núcleos), **lo mismo en la ventana que a pantalla completa**: MSDL 59–60
  c/s en los dos (640×400 y 1280×800), Hispa-Nes 59–60 con el cambio a
  pantalla completa a mitad.

### Lo que se ha visto del núcleo (para la 0.13.3 y la de estabilidad)

- **El tic es de 10 ms**: `nanosleep` y los plazos despiertan en el tic
  siguiente. Para 60 cuadros por segundo, `jg_espera_hasta` duerme mientras
  quedan más de 11 ms y el resto cede el procesador (`sched_yield`). Va (59–60
  c/s), pero cuesta procesador y, con el equipo cargado, un 5–10 % de los
  cuadros llega más de 8 ms tarde (se recuperan: la cuenta es por la hora,
  no por cuadros). **Lo que arreglaría esto de fondo**: dormir con el
  temporizador de una vez (TSC-deadline o el APIC en modo de una vez) hasta
  el que antes tenga que despertar, no al tic. No se ha tocado (es del
  planificador y del reloj: la 0.13.3).
- **El write de /dev/dsp** espera de 5 en 5 ms (en realidad, al tic), y el read
  de `/dev/input/js*` de 4 en 4 (SDL no espera: lee sin esperar cada
  cuadro). Con un despertar de verdad (una espera que se señala al llegar el
  informe o al sonar un bloque) irían mejor.
- La llamada 143 (`sched_getparam`): SDL la usaba para la prioridad del hilo
  del sonido; ahora no la usa (`hazsdl.sh`), pero cualquier programa que la
  pida la verá con ENOSYS.

### Qué hay

| Archivo | Qué |
|---|---|
| `mandos64.cas` (nuevo) | los mandos: el descriptor, los informes, la configuración (MANDOS.INI y la de fábrica), /dev/input/js0..3, /dev/input/mandos, los simulados |
| `usbhid64.cas` | un mando (ni teclado, ni ratón, ni tableta, protocolo 0) se le pasa a Mandos64 (la clase H_MANDO) |
| `disp64.cas` | `F_MANDO` (la 24) en open, read, ioctl, poll, stat; `/dev/dsp`: SNDCTL_DSP_SETFRAGMENT de verdad (el tope) y SNDCTL_DSP_GETERROR |
| `hda64.cas` | los cortes de cada voz (`hda_vacías_de`) |
| `hispa64.cas`, `prmusl64.cas` | `mandosim`; `juego=PROGRAMA=ARG...` (el escritorio con ese programa; con comas, varios); MMANDOS en las pruebas |
| `programas/ventanas/hv.h`, `ventanas.c` | las teclas tal cual, la pantalla completa, el puntero escondido, el tamaño que pide el programa, «Juegos» en el menú Inicio, `MANDOS --carga` |
| `programas/juegos/mandos.h`, `mandos_ini.c` | la interfaz de los mandos para los programas; MANDOS.INI |
| `programas/juegos/sdl/` | la configuración de SDL y sus drivers: vídeo, sonido y mandos |
| `programas/juegos/hazsdl.sh` | SDL 2: `libSDL2-2.0.so.0` y `libSDL2.a` |
| `programas/juegos/comun/juego.c`, `juego.h` | lo común: la letra, escalar, los mandos, los pitidos, los cuadros por segundo, esperar a la hora |
| `programas/juegos/consolas/frontal_sdl.c` | HISPANES, HISPASMS e HISPAZX |
| `programas/juegos/serpiente.c`, `ladrillos.c`, `lista.c`, `mandos.c` | SERPIENTE, LADRILLOS, JUEGOS y MANDOS |
| `programas/juegos/mmandos.c`, `msdl.c`, `mjuegos.c`, `guion.py` | las pruebas |
| `programas/juegos/hazjuegos.sh`, `imagen.sh` (`JUEGOS=1`), `programas/hazlos.sh` (MMANDOS) | el paquete «juegos» |
| `oyejuegos.py` | los cortes en lo que graba QEMU |
| `terceros/sdl2` | SDL 2.32.10 (solo lo que se compila) |
| `castel/nucleo32/consolas` | las consolas de Hispa-Pentium (de la rama pentium-0816, tal cual) |

El paquete «juegos» (sin las pruebas): `libSDL2-2.0.so.0` 973 KB; HISPANES 137
KB, HISPASMS 88 KB, HISPAZX 100 KB, SERPIENTE, LADRILLOS, JUEGOS y MANDOS unos
50 KB cada uno; los cartuchos y programas nuestros (HISPA1.NES, MANDOS.NES,
BUZO.SMS, MANDOS.SMS, PRUEBA48.Z80, PRUEB128.Z80) y JUEGOS.TTF: **1,7 MB** en
total (estáticos, cada programa pesaba unos 950 KB: 6,6 MB).

### Cómo se ha probado

- **MMANDOS** (`mandosim`; en la batería, en el arranque de la mezcla del
  sonido): 33 pruebas con un DualShock 4 simulado (su descriptor de verdad: la
  configuración de fábrica, cruz = A, los gatillos, la cruceta en diagonal)
  y un mando genérico barato (DragonRise 0079:0006, con la X repetida en el
  descriptor: tal cual, y con un MANDOS.INI escrito como lo escribe
  Hispa-Pentium, leído, puesto en el núcleo, escrito y vuelto a leer); el
  estado al abrir; del informe al programa, menos de 0,1 ms (poll); 100
  informes seguidos sin perder ninguno; desenchufar (lo que quedaba se lee;
  luego ENODEV y POLLERR); otro mando en el mismo sitio.
- **En el escritorio** (la imagen con `JUEGOS=1`, UEFI, 4 procesadores, KVM,
  intel-hda grabando; MJUEGOS los corre uno tras otro):
  - **MSDL**: los tres drivers, el renderer por software (rectángulos y una
    textura que cambia cada cuadro), un DualShock 4 simulado que llega a SDL
    como GameController (A, el eje X, RT, la cruceta a la derecha) y se va,
    el teclado (el monitor de QEMU: «añ» y la flecha: la A pulsada y soltada,
    el texto «añ»), 4 s en la ventana y 4 a pantalla completa (el
    pantallazo: el verde de la ventana llega hasta abajo, sin la barra), el la
    de 440 Hz sonando todo el rato;
  - **las tres consolas con su guion** (`guion.py`): lo que dibujan, cuadro a
    cuadro, **las mismas sumas que nes_nativo, sms_nativo y zx_nativo en el
    anfitrión** con el mismo guion (Cometas, Buzo y PRUEBA48.Z80 con la ROM
    FALSA de prueba: 14 sumas); Hispa-Nes pasa a pantalla completa con F11
    a mitad (el pantallazo: la imagen ×3, centrada, negro abajo);
  - SERPIENTE y LADRILLOS (a pantalla completa) jugando solos;
  - **«Configurar mando»** (MANDOS) con un mando simulado sin configurar (16
    botones, la cruceta y cuatro ejes): MINYECTA hace lo que pide el
    asistente, paso a paso (Intro, del monitor de QEMU); los 26 controles,
    en MANDOS.INI y en el núcleo, y el eje Z del mando sale ya como la
    palanca derecha.
- Lo medido (con el servidor cargado, de 8 a 10): MSDL 59–60 c/s en la
  ventana y a pantalla completa; Hispa-Nes y Hispa-System 59–60, Hispa-Spectrum
  49–50 (el suyo es de 50); SERPIENTE y LADRILLOS 59–60. **El sonido**: 0 o 1
  cortes contados por el núcleo en cada programa (SNDCTL_DSP_GETERROR), y en
  lo grabado por QEMU, 0 cortes en los 17 s del la de MSDL (sin el primer y
  el último segundo, los de abrir y cerrar). Con 3 bloques por delante (32
  ms) en vez de 4, y con el servidor así de cargado, lo grabado tenía
  decenas de huecos de 30–50 ms: QEMU se queda sin procesador más que eso.
- **La batería entera** (`pruebas.sh`, en el ThinkPad E14, el juez de Hispa-64:
  NASM 2.16 y GRUB 2.12 como el servidor; con KVM y sin carga): **197 bien y 5
  mal**; los 4 que no son de esta rama (la red por USB, junto a Windows en MBR
  —falta mkntfs en el E14—, el Wi-Fi simulado y hazclave.sh) salen igual en la
  batería de la 0.13.3 en el mismo equipo; el quinto era de la prueba de los
  juegos (las sumas del anfitrión, con los cartuchos que van dentro de
  HISPA64.PAQ: ahora los hace la prueba), arreglado y vuelta a pasar esa parte:
  **2 bien, 0 mal**. En el E14, sin carga: MSDL **60 c/s en la ventana y 59–60
  a pantalla completa, 0 cuadros tarde**; Hispa-Nes 60, 0 tarde (el peor, 23
  ms); SERPIENTE y LADRILLOS 59–60. El sonido: 0 cortes contados por el
  núcleo; en lo grabado por QEMU, un hueco de casi 1 s justo después del
  primer segundo (cuando llega el mando simulado) que el núcleo no cuenta
  como corte: queda por mirar (¿el flujo de la tarjeta que se para y vuelve
  a empezar?). (En el PC de Albinyana no vale: NASM 3.01 y GRUB 2.14 sin
  efi_uga dan fallos falsos en todo lo de UEFI.)
- Una segunda opinión (DeepSeek) sobre el diseño: lo de la interfaz de joystick,
  bien; avisó de la latencia de 125 ms que tenía la cola de las consolas
  (bajada a 60 con la corrección de la frecuencia), de la deriva entre los
  relojes (corregida) y del tic de 10 ms (arriba); y de que, con el
  programa pintando en la misma memoria que lee el compositor, se puede ver
  un cuadro a medias (abajo: queda).

### Lo que queda (y más adelante)

- **Probarlo con mandos de verdad en el taller** (el DualShock 4 y el mando Pro
  de Carlos, por USB): en QEMU no hay mandos USB (los simulados siguen el
  mismo camino desde el descriptor, pero no el del cable). Lo primero que hay
  que mirar: «Mandos: mando de juegos 1 (USB ...)» en la consola.
- **Los mandos XInput** (Xbox 360 y los compatibles: la mayoría de los mandos
  de PC de hoy) no son HID: hace falta su clase (FFh/5Dh/01, informes de 20
  octetos fijos). Y el mando Pro de Switch por USB pide su saludo
  (0x80 0x02...) para mandar informes completos; por Bluetooth, Hispa-64 aún
  no tiene Bluetooth.
- **Un cuadro a medias**: el programa pinta en la memoria que lee el
  compositor; si coinciden, puede verse un instante la mitad de un cuadro y
  la mitad del anterior. Lo de fondo: dos búferes por ventana y cambiar de uno
  a otro al presentar (otra petición de hv.h).
- **El tic de 10 ms** (arriba): dormir al temporizador de una vez.
- La vibración de los mandos, los LED, los sensores; el sonido de grabar.
- OpenGL (Mesa con llvmpipe o el driver de la etapa 14): para los juegos en 3D.
- Más juegos: un catálogo de paquetes de juegos libres (que no engorden la
  imagen: cada uno, su paquete).

## 47. El primer arranque en el taller: el informe de los dispositivos (rama `h64-real`, 30/11/2026)

Hispa-64 no había arrancado nunca en un equipo de verdad. La primera prueba
del taller (el ASUS GL553VD y el ThinkPad E14 Gen 5) tiene que dar el máximo
de información con el mínimo esfuerzo de Carlos: grabar, arrancar, esperar y
mandar un archivo. Lo nuevo va en archivos propios (para juntarlo sin
choques con las otras ramas de 64) y no toca ni el planificador, ni el APIC,
ni el reloj.

### La entrada «informe» (`informe64.cas`, Informe64)

Con «informe» en la línea de órdenes, al acabar el arranque de siempre (las
pruebas incluidas), el núcleo:

1. **Quién es el equipo**: SMBIOS (de la tabla de configuración de UEFI, la
   de SMBIOS 3 o la 2; por la BIOS, de la zona 0xF0000): el fabricante, el
   modelo, su versión y familia, la placa y la BIOS. **Sin el número de
   serie ni el UUID** (no se leen). El arranque (UEFI de 64 bits o BIOS), el
   procesador y la pantalla.
2. **PCI**: cada función, con su clase en español y **qué controlador de
   Hispa-64 la ha tomado** (la tarjeta de red por la interfaz que la lleva,
   `Ifz.pci`; NVMe, AHCI, xHCI, HD Audio por `hda_pci`, las I2C de LPSS por
   `busca_i2c`, el Wi-Fi que lleva WIFID) o «FALTA: ...» (la NVIDIA, el DSP
   de Intel/SOF, las Wi-Fi que no se llevan, los lectores de tarjetas...).
3. **USB**: cada aparato (fabricante:producto, su nombre, la velocidad, la
   clase del aparato o de sus interfaces) y su dueño (usbhid64, usbalm64,
   usbred64, concentrador) o lo que falta (Bluetooth, la cámara, el lector
   de huellas).
4. **ACPI**: los `_HID` de la DSDT y las SSDT, leídos sin AML («Name (_HID,
   cadena)» o el identificador EISA comprimido), distintos y con cuántas
   veces, y qué son (la batería, la tapa, el botón, el EC, el teclado PS/2,
   el touchpad por I2C...) o «FALTA» (el ratón PS/2 o el TrackPoint, los
   botones de Intel HID).
5. **Las pruebas sin riesgo**: los discos (la lista de Discos64 y el primer
   bloque de cada uno, **solo leer**); la red (con cable y sin IP, hasta 20 s
   más para DHCP; sin la MAC); el Wi-Fi (WIFID); la batería, el cargador, la
   tapa y el brillo (ACPICA); **un pitido** de 0,6 s (880 Hz, triangular, a
   un quinto de la fuerza) por la mezcla de Hda64; y **el teclado y el
   touchpad**, si hay alguien delante: 30 s para escribir «ñ \ @» e Intro
   (dice BIEN para cada una) y lo que se ha movido el puntero; si no hay
   nadie, sigue solo.
6. **El resumen**: cuántos aparatos PCI, USB y de ACPI no tienen controlador
   y la lista de lo que falta.
7. Lo guarda en la **partición de pruebas de la memoria USB** de la que ha
   arrancado (la que Windows enseña como «PRUEBAS»): `INFORME.TXT` (solo el
   informe) y `ARRANQUE.TXT` (todo el arranque). Los discos de dentro siguen
   de solo leer. Dice «Ya está, puede apagar» y espera al botón de encendido
   (con «apagar», las pruebas, se apaga solo: 42 si se ha guardado).

El informe es el trozo del registro del arranque (Registro64) entre el
principio y el final: así vale lo que ya escriben los demás módulos (la lista
de los discos, el estado de ACPICA). Registro64 tiene dos funciones nuevas,
`largo_registro` y `guarda_trozo` (`guarda_en` toma ahora desde dónde y el
nombre del archivo); Tty64, `saca_núcleo` (lo que haya escrito en la
consola, desde el núcleo y sin esperar). «informe=rapido» (las pruebas): 3 s
para el teclado en vez de 30.

### La memoria USB también por la BIOS (`biosboot.py`, `BIOS=1`)

La memoria de `imagen.sh` arrancaba solo por UEFI. Con `BIOS=1`, una
partición más, la 4 (de arranque de BIOS, `ef02`, sectores 34 a 2047,
delante de la EFI: las demás no cambian de número), con el `core.img` de
GRUB i386-pc, y su `boot.img` en la MBR protectora (los 440 primeros
octetos; la tabla y la firma se quedan), como lo hace INSTALAR: dónde está
el core.img (0x5C), sin el salto que mira la unidad (0x66) y la lista de sus
sectores en su primer sector. El core.img busca la partición EFI de **esta**
memoria por una marca al azar (`/boot/H64Uxxxxxxxx.ID`) y lee el mismo
`grub.cfg`. Sin montar nada ni grub-install.

### Lo pequeño que habría fallado seguro

- **La pantalla por la BIOS, sin depender de lo que deje GRUB**: el
  `grub.cfg` ponía `gfxpayload=keep` también con la BIOS, donde la consola
  de GRUB es de texto. En QEMU (SeaBIOS) GRUB pone igualmente el modo
  gráfico que pide la cabecera del núcleo (1280 x 800 con «keep» y con
  «auto»: comprobado), pero con «keep» eso depende de GRUB y del firmware;
  ahora, por la BIOS, `gfxpayload=auto` (lo que pide el núcleo: 32 bits por
  punto), y por UEFI, como antes. Vale también para el CD.
- La entrada «informe de los dispositivos» en el menú de siempre (detrás de
  la del escritorio); con `INFORME=1`, la primera (la de las memorias del
  taller).
- `FIRMWARE=CARPETA`: el firmware no libre (el del Wi-Fi Intel, con su
  licencia) a la carpeta `firmware` de la partición de pruebas, donde ya lo
  busca WIFID. Solo en las memorias de prueba, nunca en el repositorio.
- `SOLO_USB=1`: sin el disco de VirtualBox ni el CD.

### Las piezas de cada equipo (lo que tiene Hispa-64, del inventario del taller)

| Pieza | ASUS GL553VD | ThinkPad E14 Gen 5 |
|---|---|---|
| Pantalla | GOP (Intel HD 630 `8086:591B`): sí; la GTX 1050 `10DE:1C8D`, no (h64-nvidia) | GOP (Iris Xe `8086:A7A1`): sí |
| Disco | AHCI `8086:A103`: sí (ahci64); el DVD, se ve, sin leer | NVMe SM2263 `1D79:2263`: sí (nvme64) |
| USB | xHCI `8086:A12F`: sí | 2 xHCI `8086:51ED`, `A71E`: sí |
| Teclado | USB interno ITE `0B05:1854`: sí (usbhid64) | 8042 PS/2: sí (teclas64) |
| Touchpad | ELAN1200 por I2C-HID (LPSS `8086:A160`, 120 MHz): sí (i2c64, i2chid64; sin su GpioInt: mirando) | ELAN06C6 por I2C-HID (LPSS `51E8`-`51EB`, 133 MHz): sí; el TrackPoint (PS/2): no |
| Sonido | HD Audio `8086:A171` + ALC235: sí (hda64) | DSP de Intel (SOF) `8086:51CA`: **no** |
| Red por cable | RTL8111H `10EC:8168` rev. 15: sí (rtl64, con lo de la 8168G+) | Intel I219 `8086:0DC6`: sí (intel64) |
| Wi-Fi | Intel 7265 `8086:095A`: sí (WIFID, radio_iwl, con `iwlwifi-7265D-29.ucode`) | Intel AX211 (CNVi) `8086:51F1`: **no** (se reconoce) |
| Bluetooth | Intel `8087:0A2A`: **no** | Intel (USB): **no** |
| ACPI: EC, batería, cargador, tapa, brillo | sí (ACPICA) | sí (ACPICA) |
| Suspender | S3, si lo declara (`\_S3`) | probablemente solo S0ix (moderno): no |
| Cámara, lector de tarjetas | UVC `13D3:5654`, RTS5229 `10EC:5229`: **no** | cámara USB, huellas: **no** |

Todo «sí» está probado solo en QEMU/VirtualBox (o contra un modelo del
chip): el informe dirá qué va de verdad.

### Cómo se ha probado (30/11 y 1/12/2026)

- **En QEMU, la memoria de verdad** (el `grub.cfg` del usuario, arrancando
  desde una memoria USB en el xHCI, con un teclado USB, HD Audio y e1000e):
  por UEFI (OVMF) y por la BIOS (SeaBIOS, q35): el informe entero, el pitido
  (115.200 de 115.200 octetos en la tarjeta), «ñ\@» tecleado con el mapa
  español (teclas.py: «ñ BIEN, \ BIEN, @ BIEN»), INFORME.TXT y ARRANQUE.TXT
  en `/usb0p2` y «Ya está, puede apagar» en la pantalla (pantallazo); con un
  NVMe con número de serie, que no sale en el informe. Por la BIOS sin AHCI
  ni USB (pc con IDE: Hispa-64 no lleva IDE), «NO se ha podido guardar...
  haga una foto» y apaga con 43, como debe.
- **pruebas.sh**: las dos nuevas («[h64-real] el informe de los
  dispositivos por UEFI» y «la memoria USB arranca por la BIOS»), bien.
- **La batería entera**: en el servidor (carga 15-29, seis baterías de otras
  ramas a la vez) llegó a 149 bien y 17 mal antes de pasarla al PC de
  Albinyana; en el PC (con el GRUB 2.12 y el NASM 2.16 del servidor en una
  carpeta propia, porque el del PC es GRUB 2.14 sin `efi_uga.mod` y NASM
  3.01), **182 bien y 8 mal de 190**. Ninguno de los mal toca lo de esta
  rama: los de 8 procesadores y `-cpu max` (MRELOJ, el `wait_for` de MCXX,
  HIJOS con 8: tiempos con la máquina cargada; fallan igual hoy en las
  baterías de otras ramas), y tres del PC que en el servidor salen bien o
  son de sus herramientas (las tablas del ASUS y la red RNDIS con QEMU 10.2,
  `hazclave.sh` con su gpg) y el Wi-Fi simulado (un plazo de 90 s).

### La memoria de la primera prueba en el taller

`Pruebas/Pendientes/ASUS-GL553V/Hispa64-1/` y `ThinkPad-E14/Hispa64-1/`
(la misma imagen, 512 MB, en zip de 18 MB; `INFORME=1 BIOS=1 COMPRIMIR=1
SOLO_USB=1 FIRMWARE=...` con los programas de la 0.13.2): el firmware de la
Intel 7265 (`iwlwifi-7265D-29.ucode`) y su licencia en `firmware` de la
partición PRUEBAS. Sustituye a `Hispa-64-primer-arranque` (0.13.0).

## 48. La etapa 14: la NVIDIA, de Turing en adelante (30/11/2026; empezada)

La etapa 14 del plan (la tabla de la sección 3; lo apuntado en la 20):
**un driver de verdad para las gráficas de NVIDIA de 2018 en adelante**
(Turing: RTX 20 y GTX 16; Ampere: RTX 30; Ada: RTX 40), a partir de
`open-gpu-kernel-modules` de NVIDIA y de nouveau (las dos, MIT: se
estudian y se escriben otra vez, con su aviso de licencia), con el firmware
GSP de linux-firmware. **El banco de pruebas: la RTX 3060 (Ampere, GA106,
12 GB) del PC de Albinyana**, arrancando Hispa-64 desde una memoria USB.
Según la norma de Carlos (solo drivers de lo que hay en el taller), de
Turing en adelante solo está la 3060; la GTX 1050 (GP107) del ASUS y las
GTX 970M (GM204) del GT80 son de antes y **no son de esta etapa** (la
sonda las reconoce, lo dice y no sigue).

### Las decisiones

- **Cómo es una NVIDIA de hoy.** Desde Turing, la tarjeta lleva su propio
  procesador, el **GSP** (un RISC-V), que corre el «RM» de NVIDIA (el
  *resource manager*: casi todo lo que antes hacía el driver). El lado del
  sistema es fino: **arrancar el GSP** (con su firmware, firmado por
  NVIDIA) y **hablarle por RPC** (dos colas de mensajes en la memoria del
  sistema). Es lo que hacen `open-gpu-kernel-modules` (el módulo abierto
  de NVIDIA) y nouveau con «r535». Se porta eso, no lo de antes del GSP.
- **El arranque del GSP, como nouveau (`nvkm/subdev/gsp/r535.c`)**, en este
  orden: (1) la **VBIOS** de la tarjeta (de la PROM) y, dentro, **FWSEC**
  (un programa firmado de NVIDIA para los falcon); (2) **FWSEC-FRTS** en el
  falcon del GSP: prepara la **WPR2**, la memoria protegida de la tarjeta
  donde irá el GSP-RM; (3) el firmware GSP (`gsp-535.113.01.bin`: un ELF de
  RISC-V de 38 MB) en la memoria del sistema, con su **tabla radix3**, los
  argumentos de libos y las colas; (4) el **booter** (`booter_load`) en el
  falcon **SEC2**: comprueba las firmas, copia el GSP-RM a la WPR2 y lo
  arranca; (5) esperar a que el GSP diga que está (`INIT_DONE`) y
  preguntarle (`GET_GSP_STATIC_INFO`). Para pararlo, `booter_unload`.
- **La versión del firmware: la 535.113.01** (la de nouveau, en
  linux-firmware: `nvidia/ga102/gsp/`, a la que apuntan ga103/4/6/7; la
  570.144 también está: más adelante). Los mensajes del RPC cambian de una
  versión a otra: se porta la de la 535.113.01 y se exige esa (la sonda lo
  mira: `.fwversion` del ELF y el SHA-256 de cada archivo).
- **El firmware no es libre** (redistribuible tal cual: LICENCE.nvidia):
  **nunca va en el repositorio ni en las imágenes publicadas**. Lo pone el
  usuario en la carpeta `firmware` de la memoria USB, de cualquier
  partición, o en `/casa/firmware` (con cuentas de usuario, solo
  `/casa/firmware`, `/sistema/firmware` y la unidad, como WIFID), con su
  nombre de linux-firmware, suelto o en `firmware/nvidia/ga106/gsp/`. En
  las memorias de prueba de Carlos sí va, con LICENCE.nvidia al lado (como
  el de Realtek en las del Acer).
- **El driver, en un programa: NVIDIAD** (`programas/nvidia`), como el
  Wi-Fi (WIFID): el código de NVIDIA es grande y de otros; un fallo es del
  servicio y no del sistema; y se prueba en Linux tal cual (la misma sonda,
  contra una tarjeta de mentira). **El núcleo pone lo que no puede hacer un
  programa** (la **llamada 620**, `nvidia64.cas`): el PCI, ver los
  registros de las BAR de la tarjeta (sin caché), la memoria para el DMA
  (en la 14 b), guardar los archivos de la prueba, y soltar la tarjeta si
  el servicio se acaba. Lo de la pantalla (Disp64, el compositor, las
  ventanas) no cambia: en la 14 c solo cambiará **dónde** está la pantalla
  y su tamaño (un modo puesto por el RM en vez del del GOP).
- **La tarjeta es la pantalla.** En el PC de Albinyana la 3060 es la única
  gráfica (el Xeon no tiene), y la pantalla del GOP está en su BAR1. Por
  eso, a diferencia del Wi-Fi, **al tomarla nunca se le quita la memoria**
  (la orden PCI se queda con el bit 1 aunque el servicio lo pida), ni se
  le pone «bus master» mientras no haga falta, y al acabar el servicio la
  orden vuelve a como estaba.
- **Primero mirar, luego tocar.** La primera pieza (esta tanda) es una
  **sonda que solo lee**: la única escritura es el bit 0 de 0x088050 (la
  «sombra» de la ROM: el espejo del registro 0x50 de la configuración PCI,
  lo mismo que hace nouveau para leer la PROM), y vuelve a como estaba. Lo
  que diga en la 3060 (y la VBIOS entera que guarda) es con lo que se
  programa la 14 b: contra la VBIOS de verdad, en el anfitrión, antes de
  tocar la tarjeta.
- **El riesgo de la 14 b** (nouveau y la segunda opinión de DeepSeek): si
  FWSEC o el booter fallan a medias, la WPR2 puede quedarse puesta y **un
  reinicio en caliente no basta**: hay que apagar del todo (y quitar la
  corriente unos segundos) antes de volver a Windows. Por eso la sonda
  mira antes de nada que la WPR2 esté sin poner y el RISC-V del GSP
  parado, y la 14 b no seguirá si no.

### Las tandas (lo que queda de la etapa, por orden)

| Tanda | Qué | Cómo se ve en la 3060 |
|---|---|---|
| **14 a** (esta) | la llamada 620; NVIDIAD como sonda: la tarjeta, su memoria, la VBIOS y FWSEC, los falcon, el firmware; la memoria de la prueba | NVIDIA.TXT: «RESUMEN: … listo para FRTS … firmware GSP bien» |
| 14 b | el DMA (memoria del sistema para el GSP: .fwimage en páginas sueltas con su radix3, las colas, libos; «bus master»); FWSEC-FRTS (la WPR2); el booter; las colas del RPC; `INIT_DONE`; preguntarle al GSP; pararlo (booter_unload) | «el GSP contesta: NVIDIA GeForce RTX 3060, 12288 MB» |
| 14 c | la pantalla por el RM (las cabezas, los conectores DP/HDMI, el EDID; cambiar de modo, el cursor); la pantalla en la VRAM por la BAR1 | el escritorio en la resolución del monitor, sin el GOP |
| 14 d | copiar con el motor de copia (CE) por un canal del RM: el compositor, más rápido | lo mismo, más deprisa |
| (otra etapa) | 3D y cálculo (Vulkan con NVK de Mesa), el vídeo (NVDEC) | — |

En cada tanda, el simulador crece con ella: en la 14 b, un falcon de
mentira que «corre» FWSEC (pone la WPR2) y un GSP de mentira que contesta
por las colas, contra los que se prueba el protocolo en el anfitrión y en
QEMU antes de la prueba en la 3060.

### Qué hace (la 14 a)

| Archivo | Qué |
|---|---|
| `nvidia64.cas` (nuevo) | la llamada 620; arrancar NVIDIAD si hay una NVIDIA de la clase 03 (o con `nvidia=simula` o `nvidia=edu`) y esperarlo (60 s como mucho); `sinnvidia` |
| `registro64.cas` | `guarda_archivo`: otro archivo al lado de ARRANQUE.TXT (NVIDIA.TXT, NVBIOS.ROM), en la misma partición, de escribir solo el rato de guardarlo |
| `sistema.cas`, `hispa64.cas` | la llamada 620; `nvidia=`; con `nvidia=…,apagar`, apagar el equipo al acabar la sonda (20 s después, por si se quiere hacer una foto) |
| `wlan64.cas` | `pon_en` (poner memoria física en un programa), pública: la usa también Nvidia64 |
| `programas/nvidia/nv.h`, `nv_chip.c` | los chips (Turing, Ampere, Ada; y los de antes que hay en el taller, para decirlo); los pasos 1, 2 y 4: PMC_BOOT_0 y PMC_BOOT_42, la VRAM (0x1183A4; en Turing, 0x100CE0), la «VGA workspace» (0x625F04) y dónde iría FRTS, la WPR2 (0x1FA824/8), el GSP (0x110000) y el SEC2 (0x840000; en Turing, 0x087000) |
| `programas/nvidia/nv_vbios.c` | el paso 3: la PROM (BAR0 + 0x300000), de imagen en imagen, con la sombra quitada y puesta; las imágenes (PCIR, NPDE; la «D» de tipo 0xE0), el BIT, la versión, la tabla de los falcon (BIT 'p'), **FWSEC** (v2 o v3), su DMEMMAPPER y la firma que vale con el fusible (0x8241C0) |
| `programas/nvidia/nv_fw.c` | el paso 5: buscar y leer los 4 archivos del firmware, su SHA-256 (los de linux-firmware, dentro), el ELF del GSP (`.fwimage`, `.fwversion`, `.fwsignature_ga10x`), el booter (`nvfw_bin_hdr`, `nvfw_hs_header_v2`, `nvfw_hs_load_header_v2`) y el cargador de RISC-V (`RM_RISCV_UCODE_DESC`) |
| `programas/nvidia/nv_sonda.c` | los 6 pasos, por orden, diciendo cuál empieza (y NVIDIAD lo guarda) antes de hacerlo; el resumen |
| `programas/nvidia/nv_sim.c` | la tarjeta de mentira: la GA106 (y apagada, GP107, la VBIOS mala, TU116, AD106, el GSP ya en marcha), con una VBIOS hecha con la forma de las de verdad; lleva la cuenta de lo que se escribe; y el firmware de mentira |
| `programas/nvidia/nvidiad.c` | NVIDIAD (con musl, estático): la busca (si hay varias, la que tiene la pantalla del GOP), dice su PCI (el enlace PCIe, la energía), la toma, sus BAR, la BAR0 a la vista, la sonda; `--prueba`: NVIDIA.TXT y NVBIOS.ROM a la memoria; `--simula`, `--edu` |
| `programas/nvidia/prueba_nvidia.c` | las pruebas en el anfitrión (y `NV_FW=`, `NV_ROM=`) |
| `programas/nvidia/haznvidia.sh` | NVIDIAD y prueba_nvidia (desde `hazlos.sh`) |

**La llamada 620** (`hispa_nvidia`): 1 apuntarse (el administrador; uno);
2 leer la configuración PCI; 3 escribir la del aparato tomado (ni sus BAR
ni su ROM; la orden, siempre con la memoria); 4 la NVIDIA k-ésima; 5
tomarla (solo NVIDIA de la clase 03, o el «edu» con `nvidia=edu`); 6 ver
sus registros (dentro de una BAR suya, 64 MB como mucho, sin caché); 7 lo
que mide la BAR k; 8 guardar un archivo en la memoria de la prueba (de
nombre `NV…`, 2 MB como mucho; sin nombre, ARRANQUE.TXT); 9 (cualquiera) el
estado; 10 dónde está la pantalla del GOP.

**Lo que dice** (cada línea, a la pantalla con «nvidia: » delante, a
ARRANQUE.TXT y, con `--prueba`, a NVIDIA.TXT):

    == paso 1 de 6: quién es (PMC_BOOT_0) ==
    PMC_BOOT_0 = 176000A1: chip 176 (GA106), revisión A1; familia Ampere
    == paso 2 de 6: su memoria (la VRAM, la WPR2) ==
    Memoria de la tarjeta (VRAM): 12288 MB
    WPR2: sin poner (00000000 00000000), como debe estar antes de arrancar el GSP
    == paso 3 de 6: la VBIOS (de la PROM) y FWSEC ==
    VBIOS: el BIT en 00600; la versión 94.06.2f.00.4a
    FWSEC: el DMEMMAPPER en DMEM+100: «DMAP» v3, …: se le puede pedir FRTS (0x15)
    FWSEC: el fusible (8241E0) = 00000001: vale la firma 2 de las 2
    == paso 4 de 6: los falcon (el GSP y el SEC2) ==
    == paso 5 de 6: el firmware GSP (535.113.01) ==
    Firmware: gsp-535.113.01.bin (…), 38061600 octetos, SHA-256 e30231ec0d317021...: el de linux-firmware
    == paso 6 de 6: el resumen ==
    RESUMEN: GA106 (Ampere), 12288 MB; VBIOS … bien; FWSEC listo para FRTS; firmware GSP bien; el GSP parado; WPR2 sin poner.

(La VBIOS va antes que los falcon: es lo que más vale tener, y los
registros de los falcon son los de más riesgo si estuvieran apagados.)

### Cómo se prueba sin la tarjeta

QEMU no tiene ninguna NVIDIA (ni hay cómo poner un aparato PCI con el
fabricante 10DE sin pasar una de verdad). Por eso, tres niveles:

- **En el anfitrión** (`prueba_nvidia`): la sonda entera contra la GA106 de
  mentira (sus registros y una VBIOS con la misma forma que las de
  verdad: la x86 con el BIT, la EFI y la «D» con FWSEC v3), y sus
  variantes; que solo se escribe la sombra de la ROM y como estaba, y que
  la PROM se lee con la sombra quitada (si no, la de mentira da basura).
  Con `NV_FW=carpeta`, el firmware de verdad (sus SHA-256 y cabeceras); con
  `NV_ROM=NVBIOS.ROM`, **la VBIOS que mande Carlos**: la 14 b se programa
  contra ella.
- **En QEMU**: `nvidia=simula` (la sonda dentro de Hispa-64, con el
  firmware de mentira en la unidad); `nvidia=edu` (la llamada 620 con el
  aparato «edu» de QEMU: tomarlo, sus registros, lo que no se deja, la
  orden PCI como estaba al acabar); sin NVIDIA (nada); `sinnvidia`; y la
  memoria de la prueba por UEFI (`nvidia=simula,prueba,apagar registro`:
  NVIDIA.TXT, NVBIOS.ROM y ARRANQUE.TXT en la partición PRUEBAS, y el
  equipo que se apaga solo).
- **En la 3060**: una prueba corta guiada (la memoria Hispa64-NVIDIA-1):
  enchufar, arrancar desde la memoria, esperar a que se apague sola y
  mandar NVIDIA.TXT.

### Cómo se ha probado

`prueba_nvidia` en el servidor: 27 bien, 0 mal (con `NV_FW=` y el firmware
de verdad de linux-firmware, 29: los SHA-256 y las cabeceras). En QEMU, las
seis pruebas nuevas de `pruebas.sh` («[etapa 14] la NVIDIA», al final).
La batería entera: ver abajo.

### La prueba en el PC de Albinyana

`/root/FTP/HispaDOS/Pruebas/Pendientes/PC-Albinyana/Hispa64-NVIDIA-1/`: la
memoria USB (con el firmware GSP 535.113.01 y LICENCE.nvidia en
`firmware\`, solo en esta memoria de prueba) y un LEEME.TXT corto. La
primera entrada del menú (la que arranca sola) es `nvidia=prueba,apagar
registro sinsmp sinwifi sinpruebas`: un solo procesador (el Xeon tiene 28
hilos y aquí no se prueba eso), sin el Wi-Fi ni las pruebas, la sonda, los
archivos a la partición PRUEBAS y el equipo se apaga solo. Lo que se pide a
Carlos: NVIDIA.TXT (y, si puede, NVBIOS.ROM y ARRANQUE.TXT) de la unidad
PRUEBAS de la memoria.

### Lo que queda

- La 14 b (el GSP), la 14 c (la pantalla) y la 14 d (la copia), por orden;
  la 3D y el cálculo, en otra etapa.
- Las interrupciones de la tarjeta (MSI-X) para el servicio: en la 14 b,
  con un «suceso» del núcleo que lo despierte (hasta entonces, mirando).
- La 570.144 del firmware (la de Linux 6.16 en adelante): cuando haga
  falta (Blackwell no lo tiene en la 535).

## 49. Discos: particionar y formatear (h64-discos, tanda 5, 30/11/2026)

Lo pedido (el plan de llevar las herramientas de Pentium a 64, tanda 5):
formatear y particionar como Hispa-Pentium 0.8.16 (MBR y GPT, crear, borrar,
la activa, FAT32 y exFAT, nunca el disco del sistema, modo administrador),
**mejorado**: una ventana «Discos» clara, con el mapa del disco y lo que hay
en cada partición.

### Las decisiones

- **Un programa, DISCOS, con la ventana y la orden.** Sin argumentos (o con
  `--ventana`), la ventana; con una orden, la consola (`DISCOS LISTA`,
  `CREAR`, `FORMATEAR`, `BORRAR`, `ACTIVA`, `TABLA`: para la Consola, las
  pruebas y quien prefiera escribir). En el menú Inicio, «Discos
  (particiones y formato)».
- **La ventana, con el estilo de hoy** (el de `h64-oficina`: `ui.c`,
  `tema.h`, `hoy.c`, la barra sencilla con los rápidos y «Más ▾»; claro y
  oscuro; la letra a la escala y con Ctrl++ y Ctrl+-). A la izquierda los
  discos (la memoria USB, el SATA, el NVMe, cada uno con su icono y, el del
  sistema, con un candado y «el del sistema» en letras); a la derecha el
  **mapa** del elegido (cada partición con un ancho a su tamaño —con un
  mínimo para leerla—, su formato, su tamaño y una barra de lo usado; lo sin
  usar, **rayado**), la lista de sus particiones (formato, etiqueta, tamaño,
  libre, dónde se ve) y abajo **lo que hay** en la elegida: lo usado (una
  barra y en letras: «3,2 GB usados de 14,9 GB (21 %)») y lo de su raíz
  (carpetas y archivos, con su tamaño). Nada se distingue solo por el color
  (Carlos es daltónico): lo elegido lleva un borde grueso y una marca debajo
  (en el mapa) o una raya a la izquierda y negrita (en la lista); lo sin
  usar, rayado y dicho; lo del sistema, el candado y el texto. Teclado: ↑ ↓
  la partición, Re Pág y Av Pág el disco, Intro crear o formatear, Supr
  borrar, F5 mirar otra vez, F1 la ayuda, Esc cierra los cuadros.
- **Lo que borra pide escribir el nombre** de lo que se borra (`usb0p1`,
  `usb0`), como pide el plan («confirmación con el nombre»): el botón está
  apagado hasta que el nombre es ese. En la consola, se pregunta (o
  `/SI:nombre`).
- **Formatos: FAT32 y exFAT.** FAT32 con el `formatea_fat32` de INSTALAR
  (`instalar/disco.c`) y el cúmulo que pone Windows por el tamaño (512 o 4 K
  hasta 8 GB, 8 K, 16 K, 32 K); exFAT escrito aquí (`discos/formato.c`) según
  la norma de Microsoft: las dos zonas de arranque con su suma, la FAT con
  las cadenas del mapa, de la tabla de mayúsculas y de la raíz, el mapa de
  bits, la **tabla de mayúsculas de todo el plano básico** (comprimida como
  la de Windows: `hazmayus.py`, con la de Unicode de Python, al compilar) y
  la raíz con la etiqueta (11 letras de Unicode); el cúmulo de Windows (4 K
  hasta 256 MB, 32 K hasta 32 GB, 128 K más). Lo que se propone: FAT32 hasta
  32 GB (lo lee todo: Windows, Mac, teles y radios del coche), exFAT más
  arriba (y siempre que se quiera: archivos de más de 4 GB). **NTFS no se
  formatea** (como en Pentium: un mkntfs propio, sin chkdsk para juzgarlo, no
  se arriesga); se lee y se escribe (sección siguiente).
- **Particiones: alineadas a 1 MB, nunca se cambia el tamaño** de una que ya
  está. GPT: 128 entradas, sus dos copias y su CRC-32 (`escribe_gpt` de
  INSTALAR: las entradas de antes, octeto a octeto), clase «datos básicos»
  y el nombre de la etiqueta. MBR: las cuatro primarias (las de antes, con
  sus octetos: solo cambian la activa y la clase), la clase que va con el
  formato (0Ch FAT32, 07h exFAT), la firma de disco al azar en una nueva;
  las lógicas se ven y se formatean, pero no se crean ni se borran, y lo sin
  usar de dentro de la extendida se dice y no se usa. «Tabla nueva» (GPT,
  recomendada; o MBR para los equipos viejos) borra el disco entero, y con
  «Hacer una partición con todo el disco» deja la memoria lista (lo de una
  memoria USB nueva, de un paso).
- **La seguridad, en el núcleo: la llamada 602** (`partes64.cas`, Partes64).
  Cualquiera ve los discos (INFO: el nombre, el modelo, las particiones, dónde
  está montada cada una, su formato, etiqueta, cúmulos y libres; nada de los
  archivos). Para cambiar, el programa **toma** el disco: solo el uid
  efectivo 0 (el modo administrador: si no lo es, la ventana lo dice y su
  botón «Como administrador…» se abre otra vez por `ADMIN --ventana DISCOS`,
  que pide la contraseña); **nunca el disco del sistema** (el del arranque,
  con `/boot/HISPA64.BIN`; el de la casa; el del sistema instalado: EPERM),
  ni uno con archivos abiertos (EBUSY), ni mientras INSTALAR tiene uno, ni
  dos a la vez. Al tomarlo, todo lo pendiente va al disco y sus volúmenes se
  desmontan; y **lo que había en sus particiones queda protegido**: el
  núcleo no deja escribir dentro (EPERM, y lo dice en el registro) salvo en
  la partición que el programa diga, **entera y exacta**, que va a formatear
  (PERMITE); la tabla y lo sin usar, sí. Así, aunque DISCOS se equivoque en
  una cuenta, nunca escribe en otra partición. Al **soltarlo**, el núcleo lee
  otra vez la tabla y monta lo que haya: lo nuevo o formateado, **de
  escribir** (como lo que instala INSTALAR, también sin «escribir» en la
  línea: quien lo ha formateado lo quiere usar); lo demás, como estaba. Si
  DISCOS se acaba sin soltarlo (se cierra, falla), lo suelta el núcleo
  (`Procesos.al_acabar_discos`).
- **Las ranuras de las particiones se vuelven a usar** (Discos64): al leer
  otra vez una tabla, las particiones de antes quedan «muertas» y las nuevas
  iban detrás; con 48 ranuras, cambiar muchas veces las tablas las acababa.
  Ahora una nueva toma la de una muerta del mismo disco (la caché es del
  disco de abajo y los montajes de las de antes ya se han quitado).

### Qué hace

| Archivo | Qué |
|---|---|
| `partes64.cas` | la llamada 602: INFO, TOMA, PERMITE, ESCRIBE, CEROS, LEE, SUELTA, ESTADO; lo protegido; soltarlo al acabar el programa |
| `discos64.cas` | `tomado1` (el disco que tiene DISCOS: INSTALAR no lo abre); las ranuras de las particiones muertas, otra vez |
| `instala64.cas` | `abierto` y `marcas_de`, públicos; no abre un disco mientras DISCOS tiene uno |
| `vfs64.cas` | `desmonta_disco` y `monta_volumen` (un disco sin tabla) |
| `procesos.cas` | el gancho `al_acabar_discos` |
| `sistema.cas` | la 602 |
| `programas/discos/` | DISCOS: `discos.c` (la ventana y la orden), `operar.c` (el mapa y las operaciones), `formato.c` (FAT32 y exFAT), `dk_hispa64.c` (la 602), `dk_anfitrion.c` (lo mismo sobre imágenes, para las pruebas en Linux), `hazmayus.py`, `haz.sh` (musl), `anfitrion.sh` (Linux, con ASan) |
| `programas/instalar/disco.c` | quien lee y escribe los sectores se puede cambiar (`disco_es`: DISCOS pone la 602; INSTALAR sigue con la 600) |
| `programas/ventanas/ventanas.c` | «Discos (particiones y formato)» en el menú Inicio |
| `pruebas_discos64.sh` | las pruebas (abajo) |

### Cómo se ha probado

`castel/nucleo64/pruebas_discos64.sh` (también al final de `pruebas.sh`):

- **En Linux** (`anfitrion.sh`, con ASan y UBSan), sobre imágenes: «Tabla
  nueva» GPT con una FAT32 en una memoria vacía (`sgdisk -v` sin problemas,
  `fsck.fat -n` bien); en un disco MBR con una FAT32 de antes, crear 100 MB
  FAT32, 60 MB sin formato y el resto exFAT (`sfdisk -d`: alineadas a 1 MB,
  las clases 0Ch y 07h), la activa, formatear a exFAT; `fsck.fat` y
  `miraexfat.py` bien; borrar con otro nombre escrito no hace nada; lo de
  antes y el disco del sistema, iguales octeto a octeto; y la ventana en claro
  y en oscuro (8 capturas: los discos, el mapa, Formatear… con el nombre
  escrito, Tabla nueva…), sin quejas de ASan ni UBSan.
- **En QEMU** (q35, 2 procesadores, sin «escribir»): un NVMe del sistema (con
  `/boot/HISPA64.BIN`), un SATA con MBR y una FAT32 de antes (con
  VIEJO.TXT) y una memoria USB vacía por xHCI. La 602: el del sistema, EPERM
  (y el registro lo dice); tomar dos veces, EBUSY; escribir en lo de antes
  sin permiso, EPERM; la partición entera permitida, sí; más allá del final,
  no; el programa que se acaba sin soltar el disco, suelto por el núcleo.
  DISCOS por la consola: TABLA (la memoria, con su partición montada en
  `/usb0p1`), CREAR (FAT32, sin formato, exFAT), ACTIVA, BORRAR (escribiendo
  el nombre cuando lo pregunta), FORMATEAR (a exFAT, la etiqueta «Año»);
  **sin «escribir», lo formateado se monta de escribir**: `hola.txt` en la
  memoria con «ñandú y pingüino @ \» tecleado con el teclado español, y una
  canción en la exFAT; la FAT32 de antes sigue de solo leer. Desde el
  anfitrión: `sgdisk -v`, `fsck.fat`, `miraexfat.py` de las dos exFAT (con
  el archivo escrito por Hispa-64), la MBR con la 2 activa y sin la 3, y lo
  de antes y el disco del sistema, iguales octeto a octeto.

**La batería entera** (`pruebas.sh`, con NTFS y Bluetooth ya juntos), en el PC
de Albinyana (KVM, `HILOS=8`, 1/12/2026): **223 bien y 15 mal**. Las tres
partes de esta rama, todas bien (DISCOS 16, NTFS y Bluetooth enteras). Los 15
son del PC y no de la rama: el trampolín (el PC tiene NASM 3.01, que saca otros
octetos que la 2.16 del servidor); GRUB 2.14 (sin `exit` en lo firmado, y lo
instalado por UEFI que no pasa de OVMF: etapa 12 y Secure Boot de la 13; por la
BIOS, lo mismo instalado arranca bien); gnupg (`hazclave.sh`); y plazos
cumplidos con el PC a carga 40 (I2C-HID, la casa por UEFI, S3, la red por USB,
el escritorio con cuentas y el del Wi-Fi). Para que hubiera imágenes en el PC,
`imagen.sh` y `instalar/hazins.sh` ya no piden `efi_uga` si el GRUB no lo trae
(GRUB 2.14 lo ha quitado). La etapa 12 y la 13, otra vez en el servidor al
juntar.

### Lo que queda

- Cambiar el tamaño de una partición (agrandar la última a lo sin usar, como
  hace Casa64 con `gpt_agranda`, sería lo primero) y crear lógicas.
- Formatear en NTFS (cuando haya un juez: chkdsk en el PC de Albinyana).
- El formato completo (escribir y leer cada sector, marcando los malos) y una
  barra de progreso: hoy, el rápido, que tarda poco.
- Discos de sectores de 4 K (se ven, no se cambian: lo dice la ventana).
- «Expulsar con seguridad» y avisar al enchufar una memoria: con Archivos
  (tanda 2).
- Los iconos de disco, memoria, candado, carpeta y archivo están en
  `discos.c`: pasarlos a `comun/iconos.c` al juntar con `h64-oficina`.

---

## 50. NTFS de leer y escribir (h64-discos, 30/11/2026)

Carlos: «NTFS no hay que descuidarlo porque lo necesitamos». Es el NTFS de
leer y escribir de Hispa-Pentium (rama `ntfs-escritura`, `docs/NTFS.md`)
llevado a Hispa-64 **con el mismo diseño y la misma seguridad** (lo que
dice su sección 6), escrito en Castel de 64 bits. Todo desde cero con la
documentación pública del formato; el código de ntfs-3g (GPL-2.0+) se ha
estudiado para entender el formato (como en Pentium), sin copiar nada; nada
de Microsoft.

### Los módulos

| Archivo | Qué |
|---|---|
| `ntfs64.cas` (Ntfs64) | montar (las medidas, la MFT, `$Volume`, `$UpCase` entera, los libres de `$Bitmap`), leer (los atributos residentes y no residentes, los dispersos, `$ATTRIBUTE_LIST`, LZNT1), buscar y listar las carpetas (el árbol B de `$I30`), y al montar, decidir si se puede escribir (`vols[v].ro`: 0 o el motivo) |
| `ntfses64.cas` (NtfsEs64) | escribir: crear, escribir, alargar, cortar, borrar y renombrar archivos y carpetas (el de `ntfsesc.cas`: los registros en la memoria con sus extensiones, la lista de atributos, las listas de trozos, `$Bitmap`, `$MFT:$BITMAP` y la MFT que crece, el árbol B que se parte y se rehace, las vistas de `$Extend`) |
| `vfs64.cas` | la clase `FS_NTFS` (de Ntfs64) en cada operación; `statfs` con `NTFS_SB_MAGIC` y el motivo de solo leer en `f_spare[0]`; el montaje: FAT, exFAT y, si no, NTFS |
| `discos64.cas` | `cb_escribe_ya`: escribir por la caché y esos bloques, ya en el disco (el orden de las escrituras de NTFS) |
| `pruebas_ntfs64.sh`, `programas/ntfsprb.c`, `programas/ntfs/` | las pruebas (abajo); en `programas/ntfs/`, `ntfsmira.py`, `juez.sh`, `azarntfs.py` y `hazntfs64.py` son copias de `nucleo32/fsprueba` de la rama `ntfs-escritura` (44df1a0f; `hazntfs64.py` con `--prueba`, `juez.sh` sin el CRC de los de más de 200 MB, que ntfsmira no lee enteros), y `esperado64.py`, lo que tiene que quedar |

### Lo que cambia de Pentium a 64

- **Los volúmenes son montajes del VFS** (`/nvme0p3`, `/sata0p2`, `/usb0p1`...)
  y cada archivo, un `Nodo`: su clave es su registro de la MFT más 1 (la raíz,
  0: el registro 5). Lo abierto lo lleva el VFS; lo que Pentium guardaba en
  sus fichas va al nodo: lo que mide, la hora, el trozo de la última lectura
  (y la generación del volumen: si se ha escrito, se tira) y las marcas de
  escribir (`Nodo.válido`). Hasta 8 volúmenes NTFS a la vez.
- **Posiciones y tamaños de 64 bits**: se leen y se **escriben** archivos de
  más de 4 GB (Pentium solo los leía). Los sectores del volumen, de 64 bits
  (más de 2 TB); los clusters, de 32 (hasta 2^32: 16 TB con los de 4 K).
- **Los huecos grandes, dispersos**: escribir más allá del final o alargar
  con `ftruncate` deja un hueco disperso si es de 1 MB o más (la marca de
  disperso en `$DATA`, con su cabecera de 72 octetos y lo que ocupa de
  verdad, y el atributo 0x200 en `$STANDARD_INFORMATION`, como hace
  ntfs-3g): escribir en la posición 6 GB de un archivo nuevo no escribe 6 GB
  de ceros ni pide 6 GB de disco.
- **Los nombres, en UTF-8** (en el disco, UTF-16 con las parejas de fuera del
  plano básico; una mitad suelta, que Windows deja poner, va y vuelve igual),
  sin mirar mayúsculas con la tabla `$UpCase` **entera** del volumen (se trae
  al montar: 128 K por volumen), no solo Latin-1. Los nombres de DOS (8+3) no
  se ven (los nombres cortos de mentira de Pentium, `DOCUME~1`, y su motivo
  11, sobran en 64). Un nombre que en UTF-8 pasa de 255 octetos no se lista
  (como Linux: NAME_MAX). Al crear: los de Windows (sin `" * / : < > ? \ |`,
  sin acabar en punto o espacio, ni CON, PRN, AUX, NUL, COM1..., LPT1...:
  EINVAL); más de 255 letras, ENAMETOOLONG.
- **El orden de las escrituras**: en 64 todo pasa por la caché de bloques,
  que escribe cuando quiere (el vaciador, a los 5 s). Lo de NTFS va por
  `cb_escribe_ya`: cada escritura, a su sitio en el disco en el momento y en
  el orden de `NTFS.md` §2 (lo que se ocupa antes que lo que lo usa; los
  datos antes que el registro; las extensiones antes que el base; al crear,
  el registro antes que su entrada; al borrar, la entrada primero). Asentar
  (la marca de sucio puesta, y la quitada) es `cb_vacía`: la caché y la del
  disco, vaciadas.
- **La marca de sucio**, como en Pentium: puesta (y asentada) antes del
  primer cambio de cada operación, y quitada al acabar si nada ha ido mal y
  **no queda nada abierto y escrito** en el volumen (los nodos con
  `NV_ESCRITO`: lo de cerrarlos —soltar los clusters de más, la hora, sus
  entradas en las carpetas al día— se hace al soltar el último, o en fsync,
  sync y al apagar, que lo dejan todo limpio). Lo que pide el VFS es una
  operación entera, con su mutex.
- **Borrar un archivo abierto**, como Linux (lo pide la prueba de ARCHIVOS):
  sus nombres salen de las carpetas en el momento y su registro (y sus
  clusters), al soltarlo el último. Si se va la luz en medio, chkdsk ve un
  registro en uso sin nombres y lo recoge.
- **El nombre de un archivo con varios** (enlaces duros): el VFS dice qué
  nodo y en qué carpeta; por qué nombre se llegó a él lo apunta Ntfs64 en
  cada búsqueda (las 8 últimas), y es el que sale al borrar o renombrar.
- **La lista de una carpeta** (getdents64) sigue el orden del índice y el
  último nombre que dio (como Pentium), por la galleta de cada vuelta: si se
  borra o se crea mientras se lista, no se salta ni se repite nada. «.» y
  «..», delante.
- **Las fechas en UTC**: el reloj del sistema de Hispa-64 ya es UTC
  (`Hora64.real_ns`: el CMOS se lee con su zona, `cmos=utc` si va en UTC, y
  NTP lo pone en hora); NTFS guarda UTC: se escribe tal cual, sin pasar por la
  zona (Pentium tenía que pasar la hora de aquí a UTC). Al leer, `stat` da la
  de `$STANDARD_INFORMATION` en segundos de Unix.

### Cuándo no se escribe (lo mismo que Pentium)

Se monta igual, de solo leer, y se dice por qué: en el arranque
(`/sata0p1: NTFS 3.1 «Datos», ...; de solo leer: no se cerró bien (sucio):
que lo revise Windows`) y por **statfs** (abajo). Sucio (`VOLUME_IS_DIRTY` o
Windows a medias con algo: 0x4036), en hibernación («hibr» en
`\hiberfil.sys`, o uno de menos de 4 K), el diario (`$LogFile`) sin vaciar,
`$MFTMirr` distinto, versión que no es la 3.1, registros que no son de 1 o 4
K, clusters de más de 64 K, índices de menos de 1 K, un volumen más grande
que su disco; y en 64, el disco sin «escribir» en la línea de órdenes. El
diario no se toca nunca. Un archivo cifrado (EFS) no se abre (EACCES); uno
comprimido (LZNT1) se lee y no se cambia (EPERM); un punto de análisis
(enlace de Windows, OneDrive) no se escribe (EPERM); los del sistema
(registros 0 a 23 y lo de `$Extend`), tampoco (EPERM).

**Cómo lo lee una ventana** (la de «Discos»): `statfs(ruta)` de cualquier
cosa del volumen da `f_type` = 0x5346544E (NTFS), `f_flags` con ST_RDONLY (1)
si es de solo leer, y en **`f_spare[0]`** (el octeto 88 de la `struct
statfs` de Linux x86-64) el motivo: 0 se puede escribir; 1 algo que no se
entiende; 4 sucio («no se cerró bien: que lo revise Windows»; también si algo
ha fallado a medias escribiendo y se ha dejado sucio); 5 en hibernación o con
el «inicio rápido»; 6 el diario con cambios sin pasar; 9 una versión o forma
de NTFS que no se escribe; 10 demasiado troceado; 12 el disco no se escribe
(sin «escribir»). Los textos, en `Ntfs64.texto_motivo`. En los que no son
NTFS, 0.

### Límites (además de los de Pentium, NTFS.md §4)

- 8 volúmenes NTFS montados a la vez; hasta 2^32 clusters; los libres se
  cuentan al montar si `$Bitmap` es de hasta 8 MB (64 M clusters: 256 GB con
  los de 4 K); si es más grande, se cuentan la primera vez que se escribe.
- No se formatea en NTFS ni se ponen al día `$UsnJrnl` ni las cuotas (como
  Pentium). No se cambian los atributos de DOS (Pentium sí, con su llamada;
  en 64 no hay quien lo pida).
- Lo de POSIX (NTFS.md §6): `stat` con lo que mide y la hora de su último
  cambio (la misma para las tres, como FAT en el VFS), y `rename` que solo
  cambia las mayúsculas, **sí**. Los permisos y el dueño (con `$Secure` o los
  EA de WSL), los enlaces simbólicos (los puntos de análisis se leen como lo
  que tengan en `$DATA`), el número de nombres en `st_nlink` y el espacio de
  nombres POSIX (dos nombres que solo cambian en mayúsculas en una carpeta),
  **no**: el VFS no tiene dónde ponerlos aún.

## 51. El Bluetooth (h64-discos, tanda 6; 30/11/2026)

El paquete «bluetoot» de Hispa-Pentium, llevado a Hispa-64 como en Pentium:
el núcleo solo pone el **transporte** (HCI por USB) y la pila entera va en un
**servicio de usuario**, `BTD`, en el anillo 3 (un fallo suyo acaba con él,
no con el sistema: el núcleo suelta sus teclados y ratones y lo vuelve a
lanzar). La pila es la de Hispa-Pentium **tal cual** (`castel/nucleo32/bt`:
`hci.c`, `l2cap.c`, `le.c`, `intel.c`, `claves.c`, `aes.c`; la pila «no sabe
dónde corre», `bt.h`), traída idéntica de la rama `pentium-0816`
(6153208c) con sus pruebas (`tests/bt/`) y su núcleo de 32 (`usbbt.cas`); lo
de 64 va aparte, en archivos nuevos.

### Lo del núcleo: `usbbt64.cas` y las llamadas 620 a 629

- **Los adaptadores**: cada aparato USB con una interfaz **E0/01/01** (la
  clase de la norma Bluetooth) y sus tres extremos (interrupción de
  entrada, granel de entrada y de salida) se queda para el Bluetooth
  (`Usb64.DE_BT`; el vigía USB no lo suelta mientras se usa). El Intel
  **8087:0A2A** de la Wireless 7265 del ASUS GL553VD es uno de estos (no
  hace falta nada más: es el chip del taller para 64).
- **Lo que llega**: un pedido siempre en marcha en cada extremo de entrada
  (del tamaño de su paquete, como btusb); al acabar, el xHCI señala el
  suceso del Bluetooth (`Ext.otro_aviso`, como la red por USB) y lo que ha
  llegado va a una cola de trozos `[de][largo][octetos]` (32 KB) que lee el
  servicio con la **623** (esperando hasta lo que diga, en ms). Lo junta la
  pila, como en Pentium.
- **Lo que sale** (**622**): las órdenes por el extremo 0 con la petición de
  clase (bmRequestType 0x20), los datos ACL por el de granel (y las órdenes
  de un Intel en su cargador, también por el de granel).
- **Los teclados, ratones y mandos** (**624**): lo que manda la pila va al
  núcleo **como si fuera USB**: los teclados con el protocolo de arranque
  (lo que cambia del informe, tecla a tecla, a `Teclas64.tecla_hid`: el
  **mapa español**, ñ, \ y @ con AltGr); los ratones por su descriptor
  (`Hidesc64.analiza` y `lee_ratón`, o `lee_absoluto`) o el de arranque, a
  `Raton64`; los **mandos** a `Mandos64` (`mando_nuevo`, `mando_informe`,
  `mando_se_va`: /dev/input/jsN, como los USB). `mandos64.cas` es el de la
  rama `h64-juegos` (a98aa383), traído **idéntico** para poder llamarlo;
  /dev/input/js y SDL llegan al juntar esa rama (su `disp64.cas`).
- **El servicio**: se apunta con la **620** (solo el administrador: el
  `BTD --serie` que lanza el hilo «bt» del núcleo cuando hay un adaptador y
  no hay servicio; tres veces seguidas como mucho); dice cómo está con la
  **625**; atiende los pedidos de los programas (**626**, de cualquiera:
  el núcleo pone si quien pide es administrador; **627** y **628**, del
  servicio). La **629** da a cualquiera lo del núcleo (el servicio, los
  adaptadores, el estado, los teclados, ratones y mandos, los informes).
  «sinbt» en la línea del núcleo: nada; «btlog=CARPETA»: BT.LOG también ahí.

### Lo de los programas: `programas/bt/` (con musl)

- **BTD** (`servicio64.c`): la capa de la plataforma de la pila (el reloj
  en centésimas, el USB por las llamadas, el azar con getrandom, los
  nombres en UTF-8) y el bucle del servicio de Pentium. Lo suyo en
  `/casa/.hispa/bt` (sin casa, en `/tmp/bt`: no se recuerda): **BT.INI**
  (los emparejados, BR/EDR y BLE, con la clave cifrada y firmada:
  XChaCha20-Poly1305 de Monocypher con la llave del equipo, **BT.LLV**),
  **BT.LOG** (sin claves ni códigos, con las direcciones recortadas a sus
  dos últimos octetos; con «--serie», también por la consola: las pruebas y
  ARRANQUE.TXT). Al arrancar, BT.INI y **reconectar** a los emparejados.
- **El firmware de Intel** (los `ibt-*` de linux-firmware: se puede repartir
  pero no es libre) **no va en el repositorio** ni en el sistema: se busca
  donde busca el suyo WIFID (`/casa/firmware`, `/sistema/firmware`, la
  carpeta `firmware` y `EFI/HISPA64/firmware` de cada partición si no hay
  cuentas, y la unidad). El **0A2A funciona con lo de su ROM** si falta su
  parche (`ibt-hw-37.8.*.bseq`), y BT.LOG lo dice («sin parche: funciona con
  el de su ROM»). En el VPS no está (no hay linux-firmware): la memoria del
  ASUS va sin él.
- **BT**, la orden (`bt.c`): `BT` (cómo está, los aparatos y lo del núcleo),
  `BT buscar`, `BT emparejar N|dirección`, `BT conectar N`, `BT olvidar N`,
  `BT encender|apagar`, `BT ventana` (y con «/BUSCAR»..., como en Pentium).
  Emparejar y olvidar piden ser administrador.
- **BLUETOOTH**, la ventana (`ventana64.c`, en el menú Inicio): con el
  **estilo de hoy** de la oficina (`tema.h` claro y oscuro, la letra a la
  escala de la pantalla, `ui.c`, los iconos de una tinta): la runa,
  «Bluetooth» y el interruptor **con su palabra** (Encendido / Apagado; la
  bola a un lado, rellena, o al otro, hueca), los botones (Buscar aparatos,
  Emparejar, Conectar, Olvidar: lo apagado, con el texto aclarado y sin
  borde fuerte), la lista con el **icono por su forma** (teclado, ratón,
  mando, auriculares, teléfono, ordenador: `iconos_bt.c`, aparte para no
  tocar `iconos.c`; al juntar pueden pasar allí), el nombre en negrita y
  cómo está **en palabras**; el elegido con un borde grueso y una barra; y
  al emparejar, un cuadro con **el código en grande** (las cifras ya
  tecleadas, en negrita, subrayadas y con «✓») o, al comparar, el número y
  «Sí, es el mismo» / «No». Nada solo por el color. Teclas: arriba/abajo,
  Intro (emparejar o conectar), F5 (buscar), Supr (olvidar), S/N, Esc.
  «--oscuro»/«--claro», o el de `~/.config/oficina/ajustes.txt`.

### Las pruebas: `pruebas_bt64.sh` (lo llama `pruebas.sh` al final)

1. En Linux, `bt_prueba`: la pila contra el modelo (`tests/bt/modelo.c`):
   buscar, SSP (código tecleado, Just Works, comparar), el PIN de antes, SDP,
   HID, BLE con SMP y el GATT de HID, BT.INI, reconectar, olvidar, los Intel.
2. En QEMU (multiboot, la casa en NVMe), el adaptador de mentira por
   usb-redir (`tests/bt/usbredir_bt.c`; QEMU ya no tiene
   «usb-bt-dongle»): el núcleo lo ve y lanza BTD; BT buscar; emparejar el
   teclado (el código lo teclea «la persona» del modelo), el ratón (Just
   Works, por su descriptor) y el ratón BLE; lo que teclea el teclado llega
   a la consola **con el mapa español** (`eco año@x\y`: el modelo teclea
   ahora la ñ, AltGr+2 y AltGr+º); BT.LOG sin el código; BT.INI.
3. Otra vez: se reconectan solos y el teclado teclea.
4. La clase `intel-rom` (8087:0A2A): su versión, sin parche, con la ROM.

5. El USB de siempre (un teclado y una tableta USB, sin adaptador): el
   teclado español por el USB y ni BTD ni Bluetooth.

Resultado (30/11/2026, VPS cargado: carga 20-25): **17 bien, 0 mal** (la pila
en el anfitrión: 116 comprobaciones, 0 fallos; el modelo, 0 cosas mal hechas
en los dos arranques). `capturas_bt64.sh` saca la ventana en claro y en
oscuro (la lista y el código en grande) por UEFI con el mismo adaptador de
mentira (con `IMAGEN=`, de una imagen ya hecha): en
`Pruebas/Pendientes/Capturas/Bluetooth-64/`. La memoria del ASUS:
`Pruebas/Pendientes/ASUS-GL553V/Hispa64-Bluetooth-1/` (la imagen de
siempre de `imagen.sh`, sin el parche de Intel; arrancada en QEMU con la
clase `intel-rom`: BTD, «sin parche: funciona con el de su ROM», encendido).

Lo que se ha visto de paso: lo que escriben a la vez el núcleo y un programa
por la consola se mezcla letra a letra (no es del Bluetooth; las pruebas
miran BT.LOG para lo de antes del indicador).

### Los auriculares (A2DP con SBC): el diseño (queda por hacer)

No ha dado tiempo en esta tanda; así se hará:
- **SDP**: buscar en el aparato el registro de «Audio Sink» (0x110B) y su
  PSM de AVDTP (0x0019); en la ventana, el icono de auriculares ya sale por
  su clase (mayor 4).
- **AVDTP** (en `l2cap.c`, un canal más, como los de HID): DISCOVER, GET
  CAPABILITIES (buscar un SEP de sumidero con SBC), SET CONFIGURATION (44,1
  o 48 kHz, estéreo conjunto, 16 bloques, 8 subbandas, «loudness», el
  bitpool que diga el aparato, entre 2 y 53), OPEN (y el segundo canal
  L2CAP, el de los datos), START; SUSPEND y CLOSE al acabar.
- **SBC propio** (escrito desde cero, `sbc.c`, con prueba en el anfitrión):
  el banco de análisis de 8 subbandas (polifase de 80 coeficientes; el
  prototipo, diseñado aquí con una ventana), los factores de escala, el
  reparto de bits («loudness» y SNR, como dice la norma), la cuantificación
  y la cabecera con su CRC-8 (polinomio 0x1D); las tramas, en paquetes RTP
  (cabecera de 12 octetos y uno con cuántas tramas) del tamaño del MTU del
  canal, al ritmo del reloj (no del ACL: con los créditos del controlador).
- **La salida**: un aparato nuevo del sonido de Hispa-64 que la mezcla
  (`/dev/dsp`, Hda64) pueda elegir como salida («Auriculares Bluetooth»):
  la mezcla le da a BTD lo mezclado (una cola en el núcleo, por una llamada
  nueva: las 620 a 629 ya están usadas; habrá que pedir otro número), con un retardo fijo de unos
  150 ms; y al cortarse, de vuelta al altavoz.

## 52. Hispa-64 0.14 (01/12/2026): todas las ramas de estos días, juntas

La 0.14 junta en `hispa64` (sobre la 0.13.3, 7f18f67c) las ramas de los
encargos del 30/11 y el 01/12, en este orden (rama `h64-014`, un commit de
junta por rama con sus choques en el mensaje):

| Rama | Lo que trae | Sección |
|---|---|---|
| `h64-junta-pentium` | Hispa-Pentium 0.8.16 (hispados-0.9) dentro de hispa64: un solo `castel/nucleo32` para las dos gamas | 5 |
| `h64-estable` | la fuga de las tablas de páginas, el 8042 tras S3, U2, `aguante.py`, `Estado64`, `sendfile` (la 40) | 37 |
| `h64-oficina` | el tema de hoy (claro y oscuro) y la cinta en Pluma y Cuentas | 38 |
| `h64-archivos` (con `h64-archivos-nucleo`) | ARCHIVOS y AJUSTES; las memorias USB en caliente, expulsar (`umount2`, la 166), `/dev/mixer` | 39, 40 |
| `h64-terminal` | las terminales virtuales (`pty64`), TERMINAL, CAPTURA y las notificaciones | 41 |
| `h64-correo` | Correo 64 y Agenda 64 (CalDAV y CardDAV) | 42 |
| `h64-accesorios` | Calculadora, Reloj, Mapa de caracteres, Bloc 64 y el Lector de PDF | 43 |
| `h64-multimedia` | el Mirador (WebP, AVIF, HEIC), Pintura con capas y el Reproductor | 44 |
| `h64-seguridad` | `tun64`, el cortafuegos, el vigía del Escudo, WireGuard y Tailscale en C, SSH y SSHD, ESCUDO | 45 |
| `h64-juegos` | los mandos (`mandos64`), SDL 2, Hispa-Nes, Hispa-System, Hispa-Spectrum, SERPIENTE, LADRILLOS | 46 |
| `h64-real` | el informe de los dispositivos (`informe64`), arrancar también por la BIOS | 47 |
| `h64-nvidia` | la etapa 14a: `nvidia64`, NVIDIAD (la sonda de solo leer); solo el código y el diseño | 48 |
| `h64-discos` (con `h64-discos-ntfs` y `h64-discos-bt`) | DISCOS (particionar y formatear), NTFS de leer y escribir, el Bluetooth (BTD, BT, BLUETOOTH) | 49, 50, 51 |

### Los choques y lo decidido

- **Las notificaciones, en una.** Había tres: la de `h64-terminal`
  (`oficina/comun/avisa.c` por el socket abstracto «\0hispa-avisos» y
  `ventanas/avisos.c`: los globos, la campana, la lista de hoy y «No
  molestar»), la de `h64-correo` (`comun64/avisa.c` y `ventanas/avisos_v.c`,
  por memoria compartida, con botones que lanzan una orden y avisos fijos) y
  la ventanita propia de `h64-accesorios`. Se queda la primera, con lo bueno
  de las otras: los avisos **fijos** (no se van solos y salen también con
  «No molestar»: las citas y las alarmas), la **clave** (uno nuevo con la
  misma sustituye al de antes; «HAV1Q» la quita), las **órdenes** del clic
  y de cada botón, que VENTANAS lanza como el usuario aunque el que avisó
  ya no esté (solo las de una lista: los programas de la casa y «posponer»
  y «hecho» de la Agenda; cualquiera puede mandar un aviso), el **sonido**
  al llegar y «insiste» (otra vez cada 5 s, hasta 12), **quién lo manda**
  (SO_PASSCRED: con alguien dentro, solo lo suyo y lo del sistema, uid 0; al
  entrar otro, la lista empieza de cero) y un clic en la lista de hoy abre
  lo suyo. Lo usan Correo (la bandeja), Agenda (el vigía), Reloj (las
  alarmas y la cuenta atrás: el vigía espera el botón; la ventana no se
  queda parada), Escudo (ESCUDOD, al poner algo en cuarentena; un clic abre
  Seguridad) y Captura. Los programas de fondo del que entra (la bandeja
  del Correo, el vigía de la Agenda y, nuevo, el del Reloj) los lanza
  VENTANAS (`de_fondo`). Fuera `comun64/avisa.c`, `comun64/avisa.h` y
  `ventanas/avisos_v.c`. Las pruebas: `avisos_prueba` (18, con ASan: lo de
  antes y los fijos, la clave, quitar, las órdenes y la orden que no vale),
  las de Correo y Agenda con `AVISA_ARCHIVO` (el icono, por su nombre) y las
  del Reloj con un VENTANAS de mentira en Python (`AVISA_NOMBRE`).
- **Las llamadas al sistema.** El Bluetooth (`h64-discos`) usa la 620 a la
  629 y la NVIDIA usaba la 620: la NVIDIA pasa a la **630**. Las de Hispa-64
  propias, por decenas (cada servicio la suya):

  | Llamada | Qué | De |
  |---|---|---|
  | 600 | `hispa_instala`: INSTALAR y ACTUALIZAR | etapa 12 |
  | 601 | `hispa_usuarios`: los usuarios | etapa 13 |
  | 602 | `hispa_discos`: DISCOS, particionar y formatear (`partes64`) | `h64-discos` |
  | 610 | `hispa_wifi`: WIFID y WIFI | etapa 13 |
  | 620 a 629 | `hispa_bt`: BTD, BT y BLUETOOTH (`usbbt64`; las 240 a 248 de Pentium) | `h64-discos` |
  | 630 | `hispa_nvidia`: NVIDIAD (`nvidia64`) | `h64-nvidia` |
  | 640 a 649 | `hispa_cam`: CAMARAD, el permiso y el aviso de la cámara (`usbcam64`; sección 75) | `hispa64-camara` |

  Las de Linux nuevas: la 40 (`sendfile`, `h64-estable`) y la 166
  (`umount2`, `h64-archivos`).
- **Las clases de descriptor** (lo abierto): `/dev/mixer` (`h64-archivos`)
  tenía la 24, la misma que los mandos (`h64-juegos`): pasa a la **25**. Las
  demás no se pisan: 1 a 19 las de antes, 24 los mandos, 25 el mezclador,
  30 y 31 las terminales virtuales, 40 a 42 la seguridad (TUN, el
  cortafuegos, el Escudo), 98 «apartado».
- **El menú Inicio**: `N_PROGS` se cuenta solo (`sizeof`; cada rama lo
  cambiaba a mano) y, con los 22 programas, las filas se encogen lo justo
  (de 40 a 26 puntos) para caber en 768 de alto; la consola sigue abajo, en
  su sitio.
- **GRUB sin `efi_uga`** (`imagen.sh`, `hazins.sh`): una sola versión, la de
  `h64-archivos` (fuera cualquier módulo que no traiga el GRUB del equipo).
- La imagen del usuario (`WEB=1`) quitaba lo que no estaba en su lista: se
  añaden EQUIPO, AJUSTES, CORREO, AGENDA, NVIDIAD, BTD, BT y BLUETOOTH (y lo
  de `MULTIMEDIA=1`, que se había quedado fuera al juntar).
- Pluma (`orto_pluma.c`, `ventana.c`): las dos cosas (el diccionario de la
  oficina de hoy y `orto_usuario` de Pentium; el puntero y la cinta).
  Correo 64 con los punteros de Pentium 0.8.16: `SO_P_FLECHA` y `SO_P_TEXTO`
  del `so.h` del Correo, fuera antes de la oficina (`desrenombra.h`).
- `disp64.cas` (los mandos, el mezclador y la seguridad), `usbvigia.cas` (la
  memoria en caliente y el adaptador Bluetooth), `hispa64.cas` y
  `sistema.cas` (las importaciones; BTD y NVIDIAD al arrancar),
  `ventanas.c` (la pantalla completa de los juegos con la `nueva(c, k)` de
  estable, la seguridad y los mandos al arrancar): las dos cosas.
- HISPA-64.md: las secciones de las ramas, numeradas por orden de llegada
  (36 a 51; las de archivos y seguridad habían quedado mezcladas línea a
  línea y se han rehecho de sus ramas).

### Lo arreglado al probar

- **SDL 2 con las ventanas de U2**: el vídeo de SDL (`h64-juegos`) hacía sus
  búferes «/hv-PID-sN» por lo común, y el VENTANAS de `h64-estable` solo
  acepta «/hv-PID-N» (`buf_suyo`): los juegos se quedaban sin ventana. Ahora
  van como `so_hispa64.c`: una ranura del bloque propio y un memfd sellado
  por su socket (y, si no lo arranca VENTANAS, «/hv-PID-N»).
- **ARCHIVOS**: los volúmenes de la barra lateral en un orden fijo (la casa,
  el sistema, los discos, el de arranque y las memorias USB), no el de
  `readdir` (en el E14 la prueba soltaba en el disco y no en la memoria).
- **La prueba de la imagen firmada** (etapa 13) daba MAL por el texto
  «PRIVATE KEY» de SSH y SSHD (leen y escriben las llaves de OpenSSH): ahora
  busca una clave de verdad (la cabecera de PEM con su base64).
- Correo 64 con los punteros de Pentium 0.8.16 (`SO_P_FLECHA`/`SO_P_TEXTO`).
- Las pruebas de SSH y SEGURIDAD en el anfitrión sin root (el E14): lo que
  necesita uid 0 se dice y se salta; lo de QEMU va siempre.
- `prueba_multimedia.sh` con `FOTOS_DE=` (las fotos hechas en otro equipo).
- SSH se anuncia «SSH-2.0-Hispa64_1.0» (`-DVERSION` en `hazssh.sh`).

### La batería (en el ThinkPad E14, con KVM)

La primera: 293 bien y 24 mal; con lo de arriba, la segunda: **295 bien y
8 mal**, todos de fuera de Hispa-64 menos uno ya conocido:

- del E14 (sin root ni paquetes): `pdftotext` (Pluma, el PDF al momento),
  `convert` de ImageMagick (las capturas de la Agenda; el Mirador y Pintura
  en el anfitrión), `qpdf` (el Lector rellena formularios), `ntfs-3g` sin
  root no monta (hazntfs64.py), y SSHD en QEMU (la llave de prueba se hacía
  en la parte de root: arreglado después, `ssh.sh` sola: 2 bien, 0 mal);
- la etapa 2 sin HPET con QEMU sin KVM (TCG): el temporizador contra el
  TSC, 9,16 ms en vez de 10, y 67 tics entre dos segundos del CMOS: el
  reloj de WSL2 (ya salía en la 0.13.3 en el E14);
- conocido de `h64-estable`: en el aguante, «la hora se va 6 s» tras
  suspender (sección 37, «lo que queda»); en la primera batería, una vez de
  nueve, la página pesada del Navegador no llegó.

«Junto a Windows en MBR» ya pasa (el E14 tiene ya `ntfs-3g` y `mkntfs`).
**El Mirador multihilo**, sin la parada «un procesador no contesta al aviso
de vaciar su TLB»: en la batería y tres veces más con el E14 cargado (10
procesos sin parar, carga 11 en 12 hilos; KVM, 4 procesadores): las
miniaturas en 4 hilos y la foto HEIC con libde265, bien las cuatro (el
vigilante de la 0.13.3).

### Las imágenes

`/root/FTP/HispaDOS/Pruebas/Pendientes/VirtualBox/Hispa64-014/`: el VDI, la
memoria USB (gzip) y el CD, con `COMPRIMIR=1 MULTIMEDIA=1 JUEGOS=1`, hechas
en el E14 con GRUB 2.12, y su LEEME. Probadas en QEMU (UEFI, 4
procesadores, KVM): hasta el escritorio, el menú Inicio con los 22
programas dentro de la pantalla, y en el intérprete «eco Año ñ \ @ €»
(sale igual).

### Lo que queda

- La NVIDIA: su
  memoria de prueba (otro encargo; ojo: la llamada ahora es la 630).
- La hora tras suspender y el Navegador que se cierra a veces con Ctrl+T
  (de `h64-estable`): **hechos, con su causa, en la sección 53**, y el botón
  de encendido de la 36.
- En el E14: instalar `poppler-utils`, `qpdf` e `imagemagick` (y correr la
  batería como root o con `uidmap`) para que esas pruebas cuenten allí.

## 53. Los tres fallos que se resistían (01/12/2026, rama `h64-resiste`)

(Rama `h64-resiste`, desde la 0.14 (`hispa64`, 615dea07). Tres fallos que
quedaban apuntados en las secciones 36, 37 y 52: el Navegador que se cierra
solo, el escritorio que no se apaga con el primer botón de encendido y la
hora que se va al suspender. Cada uno, con su causa de fondo, su arreglo y
una prueba que lo vigila. El método: la hipótesis con sus pruebas, DeepSeek
de abogado del diablo contra ella, y la respuesta a cada objeción con código
y mediciones.)

### El Navegador se cerraba solo: `poll` sin plazo volvía con 0

**Lo que se veía**: 2 veces de 138 vueltas de la prueba de aguante (con 4
procesadores), al abrir una pestaña, la ventana del Navegador se iba y todos
sus procesos acababan, sin una línea de nadie.

**Cómo se ha visto**: con la traza nueva del núcleo, **«traza=senales»**
(`Procesos`): cada señal que se manda (quién y a quién), cada programa cerrado
por una señal sin función y **cada programa que acaba, con su código, su
señal, la llamada en la que estaba y sus últimas llamadas al sistema con
error** (una rueda de las 1.024 últimas, de todos los programas). Con ella y
cuatro aguantes a la vez solo con el Navegador (`aguante.py --solo navegador`,
nuevo), el fallo salió a los 6 minutos, y otras 8 veces en 229 vueltas (1 de
cada 29):

```
[señales] acaba HUB (1595, de 1594; el hilo 1597): código 1, señal 0, en la llamada 231 (1)
[señales]   hace 5 ms, el hilo 1597: la llamada 15 (4) dio -4
[señales]   hace 9 ms, el hilo 1597: la llamada 35 (...) dio -4
[señales] NAVEGADOR (1594/1594) manda la señal 15 a HUB (1595/0)
VENTANAS: ventana fuera «Inicio - Navegador» (la cierra el programa)
[señales] acaba NAVEGADOR (1594, de 1; el hilo 1594): código 1, señal 0, en la llamada 231 (1)
```

Quien acaba es el **Hub** de Ladybird, con `exit_group(1)` desde su hilo
«UIExitWatcher» (`Services/Hub/main.cpp`): ese hilo espera a que acabe la
interfaz (NAVEGADOR) con `while (poll(&pidfd, 1, -1) < 0 && errno == EINTR);`,
luego duerme 10 s y termina el Hub con el código 1 **sin decir nada** (a
propósito: «un Hub atascado escribiendo nos impediría acabarlo»). Su
`nanosleep` interrumpido en la traza dice que ya estaba en esos 10 s: **el
`poll` sin plazo había vuelto con la interfaz viva**. (Cuando el Hub muere a
mitad de una llamada de la interfaz, el Navegador acaba con «VERIFICATION
FAILED: response at LibIPC/Connection.h:107»: la otra cara del mismo fallo.)

**La causa, en el núcleo**: `poll` (`Sistema.sondea`), `select`,
`epoll_wait` y `wait4` preguntaban dos veces `interrumpido(p)`: una para salir del
bucle de espera y otra, fuera, para decidir si devolver ERESTARTNOHAND. Una
señal mandada al **proceso** queda pendiente para todos sus hilos
(`p.s_pend`) y se la lleva el primero que vuelve al programa. Mientras el
hilo principal del Hub está dentro de `posix_spawn` (musl bloquea todas las
señales), el SIGCHLD de un hijo anterior —Ladybird prueba varias rutas de
cada ayudante: 12 a 15 hijos que acaban con 127 en cada sesión— despierta a
otro hilo: el que espera en `poll`. Este sale del bucle («sí, hay señal»); en
ese instante el principal desbloquea las señales y se lleva el SIGCHLD; la
segunda pregunta dice «no», y **`poll` sin plazo devuelve 0** (y `wait4` sin
WNOHANG, 0: «ningún hijo ha acabado»). La ventana son unas pocas
instrucciones entre las dos preguntas, con dos procesadores.

**La prueba de que es eso** (MSENALES, tres pruebas nuevas: 51): un hilo
espera sin plazo en una tubería vacía (con `poll`, `select` y `epoll_wait`)
y el principal, 60.000 veces con cada una, bloquea SIGUSR1, se la manda al
proceso, gira un rato al azar (de 0 a unos 100 µs) y la desbloquea. Con el
núcleo como antes (**«prueba=senalvieja»**): **`poll`, `select` y
`epoll_wait` sin plazo vuelven con 0 11, 435 y 37 veces**. Con el arreglo:
0, 0 y 0 (en 8 corridas de 180.000 señales). En Linux, 0.

**El arreglo** (`Procesos.interrumpido`): una vez que le dice «sí» a un hilo
se lo sigue diciendo hasta que acaba su llamada al sistema (`Hilo.s_vista`;
lo quitan `Sistema`, al entrar en cada llamada, y `antes_de_volver`). Es lo
que hace Linux con TIF_SIGPENDING (`signal_pending()` no se desdice dentro de
la llamada): las dos preguntas coinciden siempre, la llamada devuelve
ERESTARTNOHAND o ERESTARTSYS y, si al volver no hay señal para ese hilo (se
la llevó otro), **se repite sola**, como en Linux. Vale para las 46 esperas
del núcleo, no solo para las tres que preguntaban dos veces. `Estado64` dice
ahora `desdichas=`: las veces que, sin esto, una espera se habría desdicho.
Y tres cosas que salieron por el camino:

- **`select` dejaba vacíos los conjuntos del programa antes de devolver
  ERESTARTNOHAND**: si no había función que atender (SIGCHLD sin función, o
  la señal que se lleva otro hilo), la llamada se repetía con los conjuntos
  ya vacíos y, sin plazo, **no volvía nunca** (MSENALES se quedaba colgado:
  lo enseñó «traza=hilos»). Ahora vuelve sin tocarlos (como Linux,
  «out_nofds»).
- **`nanosleep`**: si la señal que lo despierta se la ha llevado otro hilo,
  sigue durmiendo hasta su hora (`Procesos.sigue_la_señal`; antes daba EINTR
  sin que ese hilo hubiera atendido nada: es lo que acortaba los 10 s del
  Hub).
- **«traza=hilos»**: con «estado=N», o cuando un programa de prueba del
  arranque no acaba en 20 s, lo que hace cada hilo de cada programa (su
  estado, su llamada al sistema y sus argumentos, sus señales pendientes y
  bloqueadas).

**Quien lo vigila**: MSENALES y MCANDADOS en cada arranque con pruebas (la
carrera, 180.000 señales, estático y dinámico; el `flock` sin dueño); y `aguante.py soak` arranca siempre
con «traza=senales» y da por malo **cualquier programa cerrado por una señal
y cualquiera del Navegador que acabe con un código que no sea 0** (el 127 de
los hijos del Hub es normal), lo note o no algún paso (`mal_acabados`).

**Lo que dijo DeepSeek y la respuesta**: que la traza no demostraba el 0 de
`poll` (cierto: lo demuestra MSENALES con «prueba=senalvieja»; y con la traza
ampliada —`pidfd_open`, `kill` y los `poll` de un descriptor que acaban con
algo listo o con error— no hay nada de eso antes del cierre); que un
«interrumpido» que no se desdice daría EINTR de más (no añade ninguno: las
esperas que preguntan una sola vez ya daban ERESTART o EINTR en ese caso; y
`nanosleep`, el que más se nota, ahora sigue durmiendo); que una llamada
repetida con plazo lo empieza de cero (cierto, y ya era así: queda apuntado);
y que sería mejor entregar la señal a un hilo concreto al mandarla (es una
mejora —menos despertares de más— pero no quita la carrera: en Linux la señal
del proceso también está en una cola común y se la lleva cualquiera; lo que
lo hace correcto allí es lo mismo que aquí ahora).

### Y el Navegador que no arrancaba: un `flock` que se quedaba puesto sin dueño

Con el arreglo de arriba, los aguantes ya no vieron al Navegador cerrarse
solo; pero «traza=senales» enseñó otro fallo, más raro (3 arranques de unos
600, también con el núcleo de antes), que la prueba de aguante apuntaba como
«la ventana del Navegador no llega»: el Hub nuevo espera 40 s y acaba con el
código 1 diciendo **«Another process has been starting on this profile for
too long»**. Ladybird guarda el arranque de cada perfil con un
`flock(LOCK_EX | LOCK_NB)` sobre `startup.lock`, y alguien lo tenía puesto...
sin que hubiera nadie: ni otro Hub ni ningún archivo abierto de más
(`abiertos=1` en Estado64, como siempre). El candado estaba en la tabla del
núcleo **sin dueño**.

**La causa** (`Candados64`): al soltarse un «abierto» se quitan sus candados
de `flock` y OFD (`al_soltar`), buscando en la tabla por el dueño (la
dirección del «abierto») y la clase... **sin mirar si el sitio estaba en
uso**. Un sitio ya libre conservaba el dueño de antes; cuando otro «abierto»
nacía en la misma dirección de memoria y se cerraba, ese sitio libre contaba
otra vez y **la cuenta de candados bajaba de más**. Con la cuenta a 0 y
candados puestos, `al_soltar` salía por su atajo («no hay ninguno») y **el
candado de lo que se cerraba después se quedaba puesto para siempre** (hasta
que otro «abierto» caía en la misma dirección y se lo llevaba: por eso se
arreglaba solo al cabo de uno o dos intentos). Ahora un sitio libre no tiene
dueño ni clase, `al_soltar` solo mira los sitios en uso y ya no tiene atajo.

**La prueba** (MCANDADOS, una más: 50): uno con su `flock` y otro abierto del
mismo archivo sin él; varios más con el suyo, cerrados en un orden y en otro
(400 veces); cerrado el primero, el otro tiene que poder poner el suyo sin
esperar. Con la cuenta como antes
(**«prueba=candadoviejo»**): «MAL: flock: lo abierto que se cierra no deja su
candado puesto»; con el arreglo, bien. En Linux, bien.

### La hora se iba al suspender: segundos enteros del CMOS, sumados cada vez

**La causa**: al volver de S3 se sumaba a la hora lo dormido, medido como la
resta de dos lecturas del CMOS **en segundos enteros**: cada vez, un error de
hasta un segundo (de −1 a +1), que se acumulaba (un paseo al azar: 6 s en 34
suspensiones). Y además se escribía la hora en el CMOS (`pon_real_ns`), con
ese error dentro. Medido con la prueba nueva y «hora=vieja» (lo de antes), 12
suspensiones seguidas: −423, −218, +281, −832, +66, +585, +685, −22, +483,
−621, −10 y −316 ms. (DeepSeek propuso un sesgo fijo por la fase repetida;
las medidas dicen que no: van a los dos lados.)

**El arreglo** (`Hora64`, `Suspende64`, `Reloj64`): el CMOS manda, y se lee
más fino que un segundo.

- Un hilo del núcleo, **«hora»**, mide la relación **D = hora real − CMOS**
  en un **cambio de segundo del CMOS** (lo mira cada 10 ms durante un segundo
  como mucho; el borde, a ±5 ms): al arrancar (y ahí asienta la hora: la del
  arranque se tomaba en segundos enteros, hasta 1 s atrasada), cuando alguien
  pone la hora (`clock_settime`, NTP: escribe el CMOS y D ya no vale) y cada 5
  minutos (los dos cuarzos se separan despacio; D solo cambia si se ha ido 50
  ms: así no se acumula el error de medirla).
- Al volver de S3 **no se escribe el CMOS** y la hora es **el CMOS + D**:
  primero, provisional, con los segundos enteros (va de 0 a 1 s atrasada,
  nunca por detrás de la de antes de dormir); y en el siguiente cambio de
  segundo —menos de 1 s después— el hilo «hora» la deja justa con un salto
  **hacia delante**. El error de cada suspensión es el de medir un borde y no
  se acumula. D va con el CMOS tal cual (sin la zona): un cambio de hora de
  verano con el CMOS en la hora local no la toca. Si D no casa con lo de antes
  de dormir (el CMOS ha cambiado por su cuenta), como antes: los segundos
  enteros, y D otra vez.
- **Un cerrojo para el CMOS** (`Reloj64`): el índice (0x70) y el dato (0x71)
  son de todos, y dos procesadores a la vez podían leer un registro por otro,
  o la fecha a medio escribir; con el hilo «hora» ya no era raro. Y las
  esperas a UIP, con tope (un RTC roto no cuelga a nadie).
- «hora=traza» (lo que hace el hilo, por el puerto serie) y «hora=vieja»
  (como antes: para ver el fallo).

**Quien lo vigila**: **`aguante/horas3.py`** y «prueba=horas3» (en la batería,
con la imagen de la prueba de S3): N suspensiones seguidas, despertando al
cabo de ratos distintos (de 0,3 a 7,9 s), con el reloj de QEMU en el monótono
del anfitrión (`-rtc clock=rt`); el núcleo dice su hora en ms antes de dormir
y al volver, y se compara con el anfitrión. Con el arreglo, **34 suspensiones
(las de la prueba de aguante en que se vio): de una a otra, 9 ms como mucho;
de la primera a la última, 0 ms** (antes, 6 s). La batería
hace 10 (150 ms de margen) y 8 con «hora=vieja», que tiene que verse mal. En
la prueba de aguante la hora se mide ahora en ms (`realms=` de Estado64), con
el margen de antes (2 s en toda la prueba: lo fino lo mira `horas3.py`).

**Y la hora que se iba con el equipo despierto: el TSC, mal medido** (lo
enseñó la prueba de aguante al medir la hora en ms): en el ThinkPad E14 la
hora de Hispa-64 se iba hasta 10 ms por segundo (36 s por hora), a un lado o
al otro según el arranque. El núcleo medía la frecuencia del TSC en 50 ms
contra el HPET (o el reloj de ACPI), y en una máquina virtual esa medida sale
mal: de un arranque a otro, **2585, 2613, 2623, 2627 y 2631 MHz para un TSC de
2611,209** (el HPET de QEMU va con el reloj del anfitrión, a tirones). Con KVM
y su reloj diciendo que el TSC es estable, **la frecuencia es la que dice KVM**
(la de su pvclock: su multiplicador y su desplazamiento), como hace Linux: «TSC:
2611 MHz (2611209 kHz, lo que dice KVM; medido, 2612729)». «tsc=medido», como
antes. Era lo que más pesaba en «la hora se va 6 s» de la batería de la 0.14
en el E14. Lo que queda allí (alrededor de 1 ms por segundo) es del anfitrión:
con WSL2 su reloj corregido (con el que va el CMOS de QEMU) y el de su TSC se
separan a ratos (20 s de CLOCK_MONOTONIC fueron 19,93 de CLOCK_MONOTONIC_RAW);
la prueba de aguante lo mide y lo suma a su margen, y `horas3.py` no lo nota
(compara la hora al volver de suspender, ya puesta con el CMOS). En un equipo
de verdad no cambia nada (sin KVM, la medida de siempre).

**Lo que dijo DeepSeek y la respuesta**: el cambio de hora con el CMOS en
hora local (cierto: por eso D va con el CMOS tal cual); dos suspensiones
seguidas antes de encontrar el borde (la hora se saca siempre del CMOS + D, no
de la de antes: no se acumula; el margen de la comprobación, ensanchado); el
hilo que no corre a tiempo (se descarta el borde y se busca otro, hasta un
minuto); NTP a medias del sondeo (un contador de cambios invalida el borde);
el cerrojo del CMOS (hecho); la prueba, corta (24 suspensiones con ratos
distintos, y el error de cada una); no esperar el borde con las
interrupciones quitadas (de acuerdo: provisional y salto hacia delante). Lo
que no tiene remedio: si el CMOS atrasa mientras se duerme, la hora también
(no hay otro reloj dormido), como en Linux.

### El botón de encendido que «no apagaba a la primera»: era la prueba

**La causa**: no era de Hispa-64. El guion de la prueba «pulsaba el botón»
abriendo el monitor de QEMU, escribiendo `system_powerdown` y **cerrando el
socket en el acto**; y QEMU, si ve el cierre antes de haber leído lo que
quedaba, **pierde la orden**. Medido sin invitado ninguno (`qemu -S`, con
`-trace qemu_system_powerdown_request`): cerrando en el acto llegan **184 de
200**; esperando el aviso «(qemu)» antes de escribir y antes de cerrar, 200
de 200. Con las trazas de QEMU en una vuelta «fallida»: un solo
`qemu_system_powerdown_request` para los dos botones mandados; con el que
llegó, Hispa-64 apagó a la primera. Lo de «la SCI llega y se atiende
(PWRBTN_STS borrado...)» era leer mal un invitado sano y ocioso: PWRBTN_STS
estaba a 0 porque nadie había pulsado nada. Con el guion original, 4 fallos
en 64 vueltas (lo que pierde QEMU); con la orden confirmada, 0 en unas 190.
(«Con el segundo, sí» a veces y «tampoco» otras: el segundo también se podía
perder.)

**El arreglo**, en las pruebas: `pantallazo.py` (orden, foto, captura) y
`teclas.py` (cada tecla) esperan el aviso del monitor antes de escribir y
antes de cerrar (`aviso`; de paso, sin las esperas a ojo: una orden, 35 ms en
vez de 0,8 s); y los dos sitios de `pruebas.sh` que cerraban en el acto (uno
ya llevaba un apaño: repetir el botón cada 3 s «porque el primero puede
llegar antes de que ACPI lo atienda») usan `pantallazo.py orden`. Es también
lo de «a veces se pierde el Ctrl+L» de la prueba de aguante.

**Quien lo vigila**: en la batería, **seis arranques del escritorio y un
solo botón** cada vez (al cabo de un rato distinto, la orden confirmada por
el monitor): tiene que apagarse a la primera las seis, en menos de 20 s.

**Lo que dijo DeepSeek**: que no podía refutarlo (las trazas de QEMU y la
medida sin invitado mandan); que 0 de 190 no descarta un fallo de 1 entre
1.000 (cierto; la prueba de la batería lo sigue mirando); y, para los equipos
de verdad, lo que hay que tener: PWRBTN_STS borrado antes de habilitar el
botón (`Acpi64.pon_botón` ya lo hace), borrar solo ese bit y antes del EOI
(así es), y el botón por el controlador embebido (ACPICA, PNP0C0C: está).

### La parada del montón: el hijo de `fork` se quedaba con descriptores ya cerrados

Tres veces en los aguantes del Navegador (dos con el núcleo de esta rama y
una con la 0.14 de antes: el fallo ya estaba), siempre igual:

```
*** Hispa-64 se ha parado: el montón del núcleo está estropeado ***
En el bloque 0xFFFF80001B149010: se ha escrito en él después de liberarlo
Llamada desde: Monton64.reserva <- Hilos64.nuevo <- Hilos64.crea_de_programa
               <- Procesos.bifurca_+0x4B6 <- Sistema.clone_ <- Sistema.atiende
```

justo después de acabar con 127 un hijo de `posix_spawn` del Hub de Ladybird
(un `execve` de algo que no está). La pila de llamadas es la de quien lo
**descubre** (el primero que reserva un bloque de esa clase), no la de quien
escribe; por eso `Monton64` apunta desde ahora, al liberar, quién libera el
bloque y su tamaño, y al pararse lo dice con lo que hay escrito en él.

**La causa.** `fork`, `vfork` y `posix_spawn` (`Procesos.bifurca_`) copiaban
las tablas de descriptores del padre (`fds_copia`) **sin el cerrojo de los
descriptores** y, bastante después (el espacio de direcciones, las regiones,
el bloque de la FPU...), recorrían la copia pidiendo «una referencia más» de
cada objeto (`otro_fd`). Si entre la copia y esa vuelta **otro hilo del
padre** cerraba un descriptor y era la última referencia, el objeto se
liberaba, y `otro_fd` trabajaba sobre un bloque ya liberado:

- un **socket de red** (`Sock`, 768 octetos, de la clase de 1024; `refs` es
  su primer campo): `refs := refs + 1` sobre el bloque libre, que pasa de
  0xDD…DD a 0xDD…DE. La lista de libres es una pila: el bloque recién liberado
  es el primero, y la siguiente reserva de esa clase es el `Hilo` del hijo
  (952 octetos), unas líneas más abajo en la misma llamada. De ahí la misma
  pila de llamadas las tres veces. Y por eso era tan rara: la ventana es
  estrecha y, si nadie reserva entre medias, el hijo al acabar hace `refs - 1`
  y borra la huella;
- una **tubería** (`Tubo`: su cerrojo es el primer campo): `toma` ve 0xDD…DD,
  cree que está tomado y da vueltas para siempre con las interrupciones
  quitadas (el NMI del vigilante a los 5 s); y el hijo, que se queda con un
  descriptor colgando, hace lo mismo al cerrarlo cuando acaba;
- si el bloque ya era de otro, `refs + 1` pisaba el primer campo de un objeto
  ajeno sin que nadie lo viera.

Lo mismo, más estrecho, en `dup`, `dup2`, `dup3` y `F_DUPFD`
(`Sistema.duplica` leía la tabla y pedía la referencia después, y además
dejaba ver el número nuevo antes de tenerla) y al mandar descriptores por un
socket de Unix (`SCM_RIGHTS`: tomaba el descriptor y luego leía la tabla, que
podía tener ya otra cosa).

**La prueba de que es eso.** MTORMENTA (`programas/musl/mtormenta.c`,
«tormenta=N» en la línea de órdenes): seis hilos de un proceso que, a la vez
y sin parar, hacen `posix_spawn` de un programa que no existe, `fork`, hilos
que nacen y mueren, y abren y cierran sockets de red y de Unix, `eventfd` y
tuberías. Con el núcleo de antes y 4 procesadores, **se para en segundos,
siempre** (9 de 9 arranques): el NMI en `Tubos64.otro_` desde
`bifurca_ <- otro_fd`, o en `Tubos64.cierra_` desde `cierra_todos` (el hijo
que acaba), o un fallo de página con el objeto a 0 (la copia a medias). Y con
solo sockets de red contra `fork` («tormenta=1060»), la parada de los
aguantes, tal cual (3 de 3 arranques; una, con la misma pila de llamadas
hasta `bifurca_+0x4B6`):

```
En el bloque 0xFFFF800000D5F410: se ha escrito en él después de liberarlo
  (era de 768 octetos; liberado desde Ip64.quita_sock <- Tcp64.suelta_si)
  ahora: 0xDDDDDDDDDDDDDDDE 0xDDDDDDDDDDDDDDDD ...
Llamada desde: Monton64.reserva <- Hilos64.nuevo <- Hilos64.crea_de_programa <- Procesos.bifurca_+0x4B6
```

**El arreglo** (`procesos.cas`, `sistema.cas`, `unix64.cas`). La regla: una
referencia nueva de lo abierto de un descriptor solo se pide con el
descriptor **tomado** (`fd_uso`, lo que ya hacen las llamadas en curso, como
`fget` y `fput`), y tomarlo y leer qué tiene es una sola cosa, con el cerrojo.

- `fds_copia` hace la foto de las tablas **con el cerrojo** y deja cada
  descriptor abierto de la foto tomado en el padre. `bifurca_` pide la
  referencia del hijo y después lo deja (`deja_fd`); si otro hilo del padre lo
  cerró entre medias, el cierre quedó aplazado (`quita_fd`) y lo del padre se
  suelta entonces. Si algo falla antes, se dejan todos (`fds_deja`). El hijo
  hereda lo que el padre tenía abierto en el instante de la foto, entero.
- `toma_fd_obj` (nueva): toma el descriptor y devuelve su clase y su objeto,
  leídos con el cerrojo. `duplica` y `SCM_RIGHTS` piden la referencia de eso
  (y `duplica`, antes de dejar ver el número nuevo).
- No se llama a ningún `otro_` con el cerrojo de los descriptores tomado (los
  de los sockets y los archivos duermen): por eso se toma y se deja.

DeepSeek, de abogado del diablo: que la pila es la de quien lo descubre y no
prueba quién escribe (cierto: lo prueba la reproducción con el chivato, 768
octetos de `Ip64.quita_sock` y …DE); que podía ser un `Hilo` liberado dos
veces o el propio montón (no: el bloque era un `Sock`, y lo escrito es su
`refs` más uno); que `close` podía quedarse esperando con los 32 cierres
aplazados llenos (cede el procesador y prueba otra vez, como ya hacía; quien
lo tiene tomado es el `fork`, que no espera a nadie que esté cerrando); que
crecer las tablas del padre a la vez podía no acabar (crecen de 1.024 en
1.024 hasta 65.536: 64 vueltas como mucho); que el hijo no corra antes de
tener sus referencias (no corre: se crea después). Lo que apuntó y queda:
`O_NONBLOCK` es de cada descriptor y no de lo abierto (como estaba), y abajo.

### Y detrás, otro: los hilos que acababan mientras otro hacía `fork` se quedaban esperando

Con lo anterior arreglado, MTORMENTA ya no paraba el núcleo, pero a los dos
minutos **se quedaba colgada** (4 de 4 corridas de 150 s): todos los hilos
esperando el mismo futex, `futex(0x40C930, FUTEX_WAIT, tid)`, y nadie
corriendo. Es el cerrojo de la lista de hilos de musl (`__thread_list_lock`):
lo toman `pthread_create`, `fork` y el hilo que acaba, y a este último no se
lo suelta él sino **el núcleo** al acabar (CLONE_CHILD_CLEARTID: un 0 y
FUTEX_WAKE de uno), sin FUTEX_PRIVATE.

**La causa** (`futex64.cas`): sin FUTEX_PRIVATE, la clave del futex era el
**marco** de la página, siempre, también en memoria privada. Y el marco de una
página privada cambia: después de un `fork` queda de copiar al escribir en el
padre y en el hijo, y el primero que escribe se lleva otra. El que esperaba
quedó apuntado con el marco de antes; el núcleo, al acabar el hilo que tenía
el cerrojo, escribe el 0 (esa misma escritura ya se lleva la copia) y
despierta con el marco nuevo: no encuentra a nadie. El cerrojo queda libre y
todos dormidos. Linux no lo tiene porque en un mapeo privado la clave de un
futex «compartido» es la misma que la del privado (el espacio y la
dirección); solo usa otra cosa si el mapeo es MAP_SHARED.

**El arreglo**: `Futex64.clave` hace eso mismo. Sin FUTEX_PRIVATE, la clave
es el marco solo si la región es compartida de verdad
(`Procesos.es_compartida`: MAP_SHARED anónima o de un archivo de escribir, un
dispositivo o un memfd); en memoria privada, el espacio y la dirección. Y al
acabar un hilo se despierta a uno entre las dos claves, no a uno de cada.

**La prueba** (MPROCESOS, 29 con esta: eran 28): un hilo espera en un futex sin
FUTEX_PRIVATE; el principal hace `fork`, escribe en esa página y despierta:
tiene que despertar a 1. Con «prueba=futexmarco» (la clave de antes)
despierta a 0, y MTORMENTA se cuelga; con el arreglo, 3 de 3 corridas de 150
s acaban (8.400 `posix_spawn`, 700 `fork` y 5.600 hilos cada una). DeepSeek:
que el 0 que escribe el núcleo ya es la escritura que cambia la página
(cierto: no hace falta otra); que podía ser un despertar perdido por otra
carrera (la prueba directa da 0 despertados sin ninguna carrera, y con la
clave de antes la tormenta se cuelga y con la nueva no); que juntar las dos
claves mezcla a los que esperan con y sin FUTEX_PRIVATE (en memoria privada
Linux también los junta). Queda apuntado: un archivo puesto con MAP_SHARED de
solo leer es aquí una copia, y un futex en él no se ve entre procesos.

### Y la espera de `CLONE_VFORK`, que era de todo el proceso

Leyendo `bifurca_` para lo anterior: el padre de un hijo de
`clone(CLONE_VM | CLONE_VFORK)` (el `posix_spawn` de musl: el hijo usa el
espacio de direcciones del padre) espera a que el hijo haga `execve` o
acabe, y la marca de esa espera (`esperando_vfork`) era **una para todo el
proceso**. Con dos hilos haciendo `posix_spawn` a la vez, el hijo que acababa
primero soltaba a los dos, y el segundo volvía con su hijo todavía dentro de
la memoria del padre: si entonces el padre acababa, su espacio se destruía
con el hijo corriendo en él. Ahora espera **el hilo** que hizo el `clone`
(`Hilo.vfork_espera`; el hijo lleva `vfork_hilo`), sin interrumpirse, y el
proceso no puede acabar mientras tanto. **La prueba** (MPROCESOS, 30): dos
hilos, uno con un hijo que duerme 400 ms y otro con uno que acaba en el
acto; el primero tiene que esperar al suyo (antes volvía a los 66 ms; ahora,
a los 402, como en Linux).

### Y las llamadas, que leían la tabla después de tomar el descriptor

Lo que quedaba de lo mismo, y también paraba el núcleo. Cada llamada con
descriptor lo toma al entrar (`toma_fd`: mientras dure, un `close` de otro
hilo no suelta el objeto, queda aplazado) pero después **leía la tabla**,
`p.fd_clase[fd]` y `p.fd_obj[fd]`, varias veces y sin cerrojo. Si otro hilo
cerraba el descriptor entre dos de esas lecturas, `read` veía la clase a 0 a
mitad de sus comparaciones, seguía como si fuese un archivo y llamaba a
`vfs_lee` con el objeto a 0; y si otro lo abría otra vez en ese número,
seguía con lo nuevo, sin tomarlo.

**La prueba**: MTORMENTA 2000 + N: dos hilos abren y cierran sin parar (un
archivo, una tubería, sockets, un `eventfd`) y cuatro usan a la vez los
números que han visto (`read`, `fstat`, `lseek`, `poll`, `dup`, `fcntl`,
`write`). Con el núcleo de antes, **parado en segundos, 3 de 3**: «excepción
14: al leer de 0x10 (desde el núcleo), en `Vfs64.vfs_lee` <- `Sistema.lee`»
(y en `vfs_fstat`).

**El arreglo**: lo que tiene el descriptor al tomarlo (su clase y su objeto,
leídos con el cerrojo) se apunta **en el hilo** (`Procesos.usa_fd`), y la
llamada lo lee de ahí (`clase_fd` y `obj_fd`) y no vuelve a mirar la tabla,
como una llamada de Linux con su `struct file`. Unas 140 lecturas de
`sistema.cas`, `red64.cas` y `unix64.cas`. Si al tomarlo no estaba abierto,
queda apuntado como cerrado y la llamada da EBADF aunque otro hilo lo abra
entretanto. Un segundo sitio para las llamadas con dos descriptores
(`sendfile`, `renameat`, `symlinkat`, `epoll_ctl` y `mmap`); `poll`, `select`
y `epoll` toman cada uno mientras lo miran (también en `mira_espera`, que
no lo hacía); y entran en la lista las que faltaban (`sendfile`, `flock`,
`fchmod`, `fstatfs`, `fchmodat`, `renameat2`, `pidfd_send_signal`). El
número de descriptor es un entero de 32 bits con signo, como en Linux (lo
que venga en la mitad alta del registro no cuenta). Con el arreglo, dos
corridas de 90 s: 795.000 pasadas de las siete llamadas contra 503.000
tandas de abrir y cerrar, sin parada. DeepSeek: que `fd + 1` daba la vuelta
con -1 y que el número no se normalizaba (cierto las dos: arreglado); que
`O_NONBLOCK` y `FD_CLOEXEC` siguen leyéndose de la tabla (son del número, no
del objeto: lo que queda abajo); que `poll` deja de tener tomado el
descriptor antes de dormirse (aquí se duerme en la cola de `Sondeo64`, que es
del sistema, no en una del objeto).

### La señal que llega justo cuando el hilo va a dormirse

Estaba apuntado en «Lo que queda». Las esperas que una señal puede
interrumpir hacen, con el cerrojo de la espera: «¿interrumpido? no» ->
`espera_interrumpible` -> `duerme_en`. Quien manda la señal pone la pendiente
y llama a `Hilos64.interrumpe`, que saca al hilo de su espera **si la ve
puesta**. Una señal que llegaba entre la pregunta y `espera_interrumpible`
(unas pocas instrucciones) no veía la espera, y el hilo se dormía con ella
pendiente: sin plazo, para siempre.

**El arreglo** (`hilos64.cas`): `interrumpe` deja además un aviso en el hilo
(`i_aviso`) **antes** de mirar su espera, y `duerme_en` (y `duerme_en_hasta`)
mira el aviso **después** de que la espera esté puesta; los dos escriben lo
suyo con `xchg` (que hace de barrera) y luego leen lo del otro, así que al
menos uno ve al otro: o `interrumpe` ve la espera y lo saca (con su cerrojo,
que el hilo tiene hasta que está dormido), o el hilo ve el aviso y no se
duerme: vuelve como despertado y quien llama mira otra vez (todas las esperas
de este tipo dan la vuelta y preguntan). Un aviso viejo solo cuesta una
vuelta de más.

Y de paso, otro bloque liberado: el cerrojo de la espera puede estar en un
bloque del montón (la `Espera` de una tubería es el principio del `Tubo`), e
`interrumpe` lo tomaba después de leer `h.interrumpible` sin nada que
impidiese que, entre medias, el hilo despertara por otra cosa, acabase y la
tubería se liberase. Ahora quien interrumpe tiene `h.i_cerrojo` mientras toca
la espera, y solo la toca (con `intenta`, sin quedarse esperando) mientras
`h.interrumpible` sea ella; el hilo, al quitarla, espera a que nadie tenga
`h.i_cerrojo`.

### `ppoll`, `pselect6` y `epoll_pwait`, con su máscara

`ppoll` y `pselect6` no miraban la máscara de señales que se les da (la
señal bloqueada fuera y abierta solo en la espera no las interrumpía: la
carrera que esas llamadas existen para cerrar), y `epoll_pwait` ponía la de
antes nada más acabar, de modo que la señal que la había interrumpido
quedaba bloqueada otra vez, sin entregar. Ahora las tres hacen lo de
`rt_sigsuspend` (`Sistema.másc_llamada`): la máscara de antes se guarda
(`s_guardada`), la señal se entrega con la de la llamada y la de antes
vuelve al acabar su función (`uc_sigmask`), o al volver si no la tiene; si
la llamada da su resultado sin señal, la de antes vuelve en el acto y lo que
solo abría la llamada sigue pendiente (como Linux). La máscara se cambia con
el cerrojo de las señales del proceso (también en `rt_sigsuspend`): quien
manda una señal pone la pendiente y mira la máscara del hilo con ese cerrojo,
y sin él los dos podían no verse (objeción de DeepSeek, que tenía razón).

**La prueba** (MSENALES, 57: eran 51): con SIGUSR2 bloqueada y pendiente,
`ppoll`, `pselect` y `epoll_pwait` con una máscara que la abre dan EINTR, la
función corre una vez y al volver sigue bloqueada; con algo listo, `ppoll`
da 1 y la señal sigue pendiente; y la carrera: un hilo en `ppoll` sin plazo
y otro que le manda la señal en un momento al azar justo al entrar. Con
«prueba=senalduerme» (el aviso apagado) se queda colgado **1 ronda de cada
15.000 a 20.000** (3 de 4 corridas lo cazan); con el arreglo, **0 de 74.000**.
DeepSeek: que el aviso viejo podía romper a quien no diese la vuelta
(repasadas todas: `nanosleep`, `wait4`, las tuberías, el futex y todo lo de
`Sondeo64.espera_cambio`, que ya despierta con cualquier cambio del sistema);
que la máscara de la función se pisaba al volver (no: `pon_marco` deja
`s_guardada` a 0 después de usarla); que `ppoll` sin función no debería
repetirse (Linux también la repite: ERESTARTNOHAND).

### Cómo se ha probado

Todo en el ThinkPad E14 (KVM, QEMU 8.2.2, GRUB 2.12, NASM 2.16.01), con 4
procesadores salvo donde se dice.

| Qué | Antes | Con el arreglo |
|---|---|---|
| El Navegador se cierra solo (el Hub acaba con 1 sin decir nada), aguantes solo con el Navegador | 7 veces en 242 vueltas (1 de cada 35) | 0 en 223 vueltas, y 0 en 865 más (tres aguantes de dos horas con el núcleo final: 289, 288 y 288 vueltas) |
| `poll`, `select` y `epoll_wait` sin plazo vuelven con 0 (MSENALES, 60.000 señales cada una) | 11, 435 y 37 veces («prueba=senalvieja») | 0, 0 y 0 (8 corridas) |
| `select` sin plazo no vuelve tras una señal sin función (MSENALES colgado) | 3 de 4 corridas | 0 de 8 |
| El Navegador no arranca («Another process has been starting...») | 3 arranques de unos 600 | 0 de 865 (los mismos tres aguantes) |
| El `flock` de lo cerrado queda puesto (MCANDADOS, 400 veces) | MAL («prueba=candadoviejo») | bien |
| La hora, de una suspensión a la siguiente (`horas3.py`) | hasta 832 ms (12 suspensiones, «hora=vieja») | 9 ms como mucho; 0 ms en total en 34 suspensiones |
| El botón de encendido apaga a la primera | 60 de 64 con el guion que cerraba el socket (lo que pierde QEMU: 16 órdenes de 200, sin invitado) | 190 de 190 con la orden confirmada; 6 de 6 en la batería |
| La tormenta de procesos, hilos y descriptores (MTORMENTA, 60 s, 4 procesadores) | el núcleo se para en segundos: 9 de 9 arranques (el NMI en el cerrojo de una tubería liberada; «se ha escrito en él después de liberarlo» con solo sockets) | no se para ni se cuelga: 3 de 3 corridas de 150 s y 2 de 2 de 300 s (en 300 s: 67.800 `posix_spawn`, 5.650 `fork`, 45.000 hilos y 90.000 tandas de descriptores cada una); con solo sockets contra `fork`, 131.000 `fork` en 300 s |
| Un futex sin FUTEX_PRIVATE en memoria privada, con un `fork` entre medias (MPROCESOS) | despierta a 0 («prueba=futexmarco»); MTORMENTA se cuelga a los dos minutos: 6 de 6 (cuatro de 150 s, una de 300 y una con «prueba=futexmarco») | despierta a 1; 3 de 3 acaban |
| Dos hilos con un hijo de `CLONE_VFORK` cada uno (MPROCESOS) | el del hijo lento vuelve a los 66 ms (su hijo duerme 400) | a los 402 ms |
| La parada del montón en los aguantes del Navegador | 3 en los aguantes del 01/12 (unas 2.700 vueltas con los núcleos de antes) | 0 en 1.451 vueltas (seis aguantes: 250, 250, 110 y 133 con lo de `fork`; 354 y 354 con todo lo de esta sección) |
| Usar descriptores mientras otros hilos los cierran (MTORMENTA 2000 + N) | el núcleo se para en segundos, 3 de 3 (un fallo de página en `Vfs64.vfs_lee`) | 2 de 2 corridas de 90 s: 795.000 pasadas contra 503.000 tandas de abrir y cerrar |
| La señal justo al dormirse (MSENALES, `ppoll` sin plazo) | 1 ronda colgada de cada 15.000 a 20.000 («prueba=senalduerme») | 0 de 74.000 |
| `ppoll`, `pselect` y `epoll_pwait` con su máscara (MSENALES) | no la miraban (`epoll_pwait`: la señal, sin entregar) | bien |

La batería de Hispa-64 en el E14 (`pruebas.sh`, con dos o tres aguantes a la
vez): con el árbol de los tres primeros arreglos (bac0018e), **302 bien y 3
mal**; con todo lo de esta sección (f134a2e4), **302 bien y 4 mal**. Los tres
de las dos veces son del E14 y ya estaban en la sección 52: sin `ffmpeg` (las
fotos de multimedia, en el anfitrión y en Hispa-64) y `ntfs-3g`, que sin root
no monta (`hazntfs64.py`). El cuarto es del reloj del propio E14: a las 21 h
el portátil se durmió unos minutos y, desde entonces, la frecuencia del TSC
que dice KVM (2.611 MHz) y la que se mide contra el HPET (2.655 a 2.670) ya
no coinciden; «el temporizador, cada 10,22 ms (contra el TSC)» pasa del
margen de la prueba (10,20). Repetida sola con el equipo sin carga: 10,17
las tres veces (antes de dormirse, 10,00 y 10,01). El núcleo sale «todo en
orden» en esa misma corrida. Queda apuntado abajo.

### Lo que queda

- **Una espera con plazo que se repite lo empieza de cero** (`poll`,
  `select` y `epoll_wait` que se repiten tras una señal sin función).
- **`O_NONBLOCK` es de cada descriptor** (`fd_nobloq`), no de lo abierto:
  `dup` y `fork` lo copian, pero cambiarlo después en uno no se ve en el
  otro; y una llamada en curso lo lee del número, que puede ser ya de otro.
- (**Hecho en la 0.15, sección 55**.) **El Hub que acaba con 1 al cerrar el Navegador** (3 veces en 1.451
  cierres de los aguantes de esta tanda, con el equipo muy cargado; con
  Alt+F4, cuando el Navegador ya se iba; no se ve desde fuera): su hilo
  `UIExitWatcher` espera a que acabe la interfaz y luego duerme unos segundos
  con `sleep` antes de cerrar el Hub a la fuerza. Los ayudantes acaban a la
  vez y sus SIGCHLD llegan seguidos: si uno llega mientras el hilo principal
  atiende el anterior (lo tiene bloqueado en su función), se le da al
  siguiente hilo que no lo bloquea, que es ese; `sleep` vuelve antes de
  tiempo y el Hub sale con 1. No es el cierre solo de antes (la interfaz ya
  había acabado). Linux también puede dárselo a otro hilo; lo que se puede
  hacer aquí es lo de abajo, y dejar pendiente para el principal la señal
  que él mismo está atendiendo.
- (**En parte en la 0.15, sección 55**: al arrancar.) **La frecuencia del TSC que dice KVM** (la que usa el reloj desde esta
  sección) deja de ser buena cuando el anfitrión se duerme y vuelve (el E14
  con WSL2: 1,7 % de diferencia con el HPET desde entonces, y la hora del
  aguante se va 151 s en dos horas y media). Mirarla contra el HPET de vez
  en cuando, o usar el reloj de KVM (pvclock) y no solo su frecuencia.
- (**Hecho en la 0.15, sección 55**.) **Entregar la señal del proceso a un hilo concreto** al mandarla (menos
  despertares de más; hoy despierta a uno y se la lleva cualquiera).
- **La hora, con el equipo despierto**, va con el TSC como lo mide el
  arranque (50 ms contra el HPET; con KVM, lo que dice KVM); sin NTP, se
  separa del CMOS lo que se separen los dos cuarzos. En un equipo de verdad,
  medirlo más rato (o con CPUID 15h, donde lo haya).
- **El Navegador** sigue hecho por el bloque común (U2 del todo: sección 37).

## 54. El Termómetro 64 y ClicGest como aplicación web (tanda 8, rama `h64-termo`, 01/12/2026)

La tanda 8 del plan de llevar las herramientas de Hispa-Pentium a Hispa-64:
el Termómetro de Pentium (`castel/nucleo32/termo`), mejorado para 64 bits,
y ClicGest como «aplicación web» (lo decidió Carlos: no un ClicGest nativo).

### Lo del núcleo (`termo64.cas`, nuevo)

- **`/dev/cpu/N/msr`** (como el `msr` de Linux): `pread(fd, &v, 8, MSR)`
  lee el registro MSR en el procesador N. **Solo el administrador** (el uid
  efectivo 0; los demás, EACCES), **solo para leer** (abrir para escribir:
  EPERM; `write`: EPERM) y **solo de una lista cerrada** (la de la llamada
  220 de Pentium: la temperatura 19Ch/1B1h, la TjMax 1A2h, APERF/MPERF, el
  estado P, los C-states, por qué se frena, RAPL y los límites, Machine
  Check; más HWP 770h/771h/774h y los P-states de AMD); otro, EPERM. Se lee
  EN su procesador: un hilo del núcleo fijo en él (`Hilos64.crea` con
  `fija`), que lee y acaba (`une`); si el procesador no tiene ese MSR, la
  excepción 13 se recoge con la red de Excep64 (una línea en `excep64.cas`:
  la red, que era solo para el fallo de página, vale también para la 13) y
  da EIO, sin pararse. El ioctl `TERMO_MSR_LISTA` (0x544D0001) lee hasta 16
  de una vez con un solo hilo.
- **`/dev/termo`** (de todos): un texto «clave=valor» con los procesadores
  (APIC, P o E, en marcha, el TSC en reposo: lo ocupado de cada uno), la
  batería entera (capacidad de fábrica y de la última carga: su salud; los
  ciclos, la tensión, el ritmo, el modelo; de Acpica64) y los discos. Y,
  solo uid 0, los ioctl de solo leer: `TERMO_SALUD` (IDENTIFY y SMART READ
  DATA/THRESHOLDS/LOG de los SATA; Identify y Get Log Page 02h de los NVMe:
  `sata_salud` en `ahci64.cas`, con el «rasgo» de la orden por disco, y
  `nvme_salud` en `nvme64.cas`), `TERMO_SMN` y `TERMO_PCI` (la temperatura
  de los AMD, con las direcciones de la 221/222 de Pentium).
- Las clases de archivo abierto 50 y 51; en Disp64 y Sistema (pread con la
  posición), una línea por función, como DispSeg64.

### TERMO (`programas/termo`)

En C, con la cara de la Oficina 64 (`ap.c` de los accesorios: tema claro y
oscuro, cinta sencilla, letra a la escala) y la lógica de Pentium **tal
cual** (`potencia.c`, `veredicto.c`, `disco.c`, `nvidia.c`, `ram_alg.c`).
Pestañas: **Resumen** (lo más caliente de cada cosa con su palabra —Fresco,
Templado, Caliente, Muy caliente— y su forma —círculo, círculo con raya,
triángulo, triángulo con «!»— y la gráfica de los 5 últimos minutos),
**Procesador** (cada núcleo, P o E: temperatura, MHz de verdad, % ocupado;
paquete, TjMax, si se frena, la potencia RAPL/PL1/PL2), **Gráfica** (la
NVIDIA por la llamada 630: Maxwell, Pascal y de Turing en adelante, SOLO
LEER: ni se enciende el sensor ni se despierta la tarjeta), **Discos** (BIEN,
ATENCIÓN o MAL y por qué), **Batería** (su salud y los ciclos), **Memoria**
(los patrones de memtest sobre un trozo de la memoria libre, con el
diagnóstico de `ram_alg.c`), **Esfuerzo** (Calentar 1, 5 o 10 minutos con
todos los procesadores; se para sola a 3 °C de la TjMax; el veredicto de
`veredicto.c`) e **Historial** (24 horas, minuto a minuto, en
`.config/termo/historial.csv`). Las gráficas: cada serie con su trazo
(continuo, rayas, puntos), su marca y su nombre con el valor (Carlos es
daltónico). Si se calienta 15 s seguidos, el globo de VENTANAS (uno cada 10
min; se apaga en ☰). En ☰: **Enviar el informe a Carlos** (por HTTPS con
CURL al receptor de Pentium, `tools/termo-subida/subir.php`, con el
ENVIO.INI de siempre: `.config/termo/envio.ini`, `/TERMO/ENVIO.INI`),
**Guardar el informe en Documentos** y **Abrir como administrador** (ADMIN
--ventana TERMO: sin ser uid 0 no hay MSR ni SMART). `--simula`: todo de
mentira y lo dice (QEMU no tiene sensores; las capturas).

### ClicGest como aplicación web

`NAVEGADOR --app=URL [--nombre=NOMBRE]`: la página en su ventana, **sin
barras** (ni pestañas, ni dirección, ni botones; Ctrl+L, Ctrl+T, los
marcadores y el historial, quitados), con el nombre de título («ClicGest —
la página»); lo de otro sitio se abre en el Navegador de siempre; el perfil
de Ladybird (las cookies) aparte, en `.config/app-clicgest.es`. En el menú
Inicio, «ClicGest» (`/NAVEGADOR=--app=https://clicgest.es/`, solo si está el
Navegador) y «Termómetro», con sus iconos (vectoriales). ClicGest no se toca.

### Pruebas

`pruebas_termo64.sh` (al final de la batería): en Linux con ASan y UBSan
(MTERMO simula, memoria con un fallo de mentira, carga; TERMO con guion en
claro y oscuro, Calentar entero, el informe) y en QEMU con un SATA y un NVMe
(MTERMO nucleo, sensores, memoria y carga con 1 y 4 procesadores, y el
arranque en orden). `capturas_termo.sh` y `capturas_clicgest.sh` (este, con
red de verdad: la demo t_1 de clicgest.es).

### Cómo se ha probado (01/12/2026)

- **La batería entera en el E14** (KVM): **317 bien y 4 mal**, los cuatro de
  fuera de esta rama y del E14: el aguante («la hora se va 7 s»: el reloj de
  WSL2, como en la 0.13.3), la multimedia en el anfitrión y en Hispa-64 (no
  hay `ffmpeg` en el E14) y los volúmenes NTFS de prueba (`ntfs-3g` sin FUSE
  ni root en WSL). Del Termómetro, las 18: en Linux con ASan y UBSan (se
  compila sin avisos; MTERMO simula, memoria —64 MB sin fallos; con un bit a
  1 de mentira, 384 fallos y «el mismo bit, un chip»— y carga; las 8
  pestañas en claro y en oscuro; Calentar entero; el informe) y en QEMU con
  1 y con 4 procesadores (MTERMO nucleo: MCG_CAP en cada procesador en el
  suyo, 64Fh que no tiene con EIO y sin pararse, 1.000 lecturas seguidas en
  83 ms, IDENTIFY y SMART del SATA, la salud del NVMe —50 °C—, lo que no es
  de leer con EPERM, y como uid 1000 EACCES; sensores con los dos discos;
  memoria; carga; el arranque entero en orden).
- **Las capturas** (`capturas_termo.sh`: 24 bien; `capturas_clicgest.sh`: 5
  bien, con la red de verdad, en el E14), en
  `/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Termometro-64/` y
  `ClicGest-64/`. En el VPS, `capturas_clicgest.sh` no vale: su DNS da
  127.0.0.1 para clicgest.es.
- **ClicGest en Ladybird de Hispa-64**: la demo (t_1, `/demo`) entra sola
  (la cookie de la sesión) y llega al panel; los listados (`/socios`) y la
  tesorería (`/tesoreria`) se ven bien. Lo que falla (de Hispa-64, no de
  ClicGest): **los emoji** (🎭, 👋 delante de «MODO DEMO» y de «Hola») salen
  como un cuadrado: la DejaVu no los tiene y Hispa-64 no lleva una letra de
  emoji (Noto Emoji, OFL: **hecho en la 0.15, sección 55**).

### Lo que queda

- (**Hecho en la 0.15, sección 55**.) NAVEGADOR (`navegador.cpp`): el de la imagen tiene que salir de `hazweb.sh`
  con cmake (lo de esta rama se compiló en el PC con las órdenes del árbol de
  `~/h64a`: `build/web-obj/sal/Navegador`).
- El Termómetro: los ventiladores (en cada portátil, por el EC: sin un
  driver por modelo no se pueden leer de forma segura), las zonas térmicas de
  ACPI (ACPICA64 aún no evalúa `_TMP`), el SMBIOS de la memoria y la
  autonomía de la batería (las de Pentium). Probarlo en el taller (E14,
  ASUS con la GTX 1050).
- Para juntar con `h64-oficina`: los umbrales y las formas de estado
  (`forma()` de `termo.c`) y `grafica.c` pueden ir a `oficina/comun`.


## 55. Hispa-64 0.15 (02/12/2026): `h64-resiste` y `h64-termo`, juntas, y lo que faltaba

La 0.15 (rama `hispa64-015`, sobre la 0.14.1 de `hispa64`, 615dea07) junta
las dos ramas del 01/12 y remata lo que dejaron en «Lo que queda»:

| Commit | Lo que trae |
|---|---|
| 05a436ad | junta `h64-resiste` (sección 53): `fork` y los descriptores, el futex sin `FUTEX_PRIVATE`, la espera de `CLONE_VFORK` por hilo, la señal al dormirse, `ppoll`/`pselect6`/`epoll_pwait` con su máscara, MTORMENTA |
| 54c5ff3b | junta `h64-termo` (sección 54): el Termómetro 64, `/dev/cpu/N/msr` y `/dev/termo`, `NAVEGADOR --app`, ClicGest y Termómetro en el menú Inicio. Choques: `sistema.cas` (la lectura de `/dev/cpu/N/msr` con `clase_fd`/`obj_fd`, como dejó `h64-resiste`) y este documento (las dos traían una sección 53) |
| f0d200d4 | la letra de emoji de reserva en el Navegador |
| 5c1ac818 | la frecuencia del TSC de KVM contra la medida; la señal del proceso al hilo principal; la versión, 0.15 |
| a3b91c18 | el periodo del tic contra el TSC: cinco medidas y la del medio |
| a7a2576f | la frecuencia del TSC, afinada contra el HPET con el equipo en marcha |

### Los emoji en el Navegador

`SystemFontMatcherHispa64.cpp`, `match_code_point` (lo que en Linux hace
fontconfig): si ninguna letra de la página tiene un carácter, **Noto Emoji**
(monocroma, OFL 1.1; la de los recursos de Ladybird, sin otra copia, con su
licencia al lado: `terceros/noto-emoji`, y `hazweb.sh` la deja en
`/tmp/web/share/Lagom/fonts`) y, si tampoco, la DejaVu Sans; solo si de
verdad tiene el carácter. El Navegador de la imagen ya sale de `hazweb.sh`
(cmake), no de las órdenes a mano de `h64-termo`.

**Las capturas** (`capturas_clicgest.sh` en el E14, con la red de verdad:
la demo t_1 de clicgest.es): **5 bien, 0 mal** (ClicGest como aplicación,
sin barras, llega al panel; el menú Inicio con ClicGest y el Termómetro; el
Navegador con `/demo`, `/socios` y `/tesoreria`). El 👋 delante de «Hola,
Admin Demo» y el de delante de «MODO DEMO» ya se ven (antes, un cuadrado).
En `/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/ClicGest-64/`.

### La señal del proceso, al hilo principal

`Procesos.señala_proceso_` (como `complete_signal` de Linux): la señal del
proceso va al hilo principal si no la bloquea; si no, al primero de los
demás que no la bloquee. Y si el principal la tiene bloqueada solo porque
está en su función (atendiendo la anterior: el SIGCHLD de dos hijos que
acaban seguidos; `s_atiende` en el hilo), se le deja pendiente a él y no se
despierta a nadie: la atiende al volver. Antes se la llevaba otro hilo, que
salía de su espera antes de tiempo: el `UIExitWatcher` del Hub de Ladybird
volvía de `sleep` y el Hub acababa con 1 al cerrar el Navegador (sección 53,
3 de 1.451 cierres). «prueba=repartoviejo»: como antes. MSENALES: 60
pruebas (3 nuevas). En los aguantes de abajo, 208 cierres del Navegador y
ningún programa del Navegador que acabe mal.

### La hora con KVM: la frecuencia del TSC

Lo de la sección 53 (con KVM y el TSC estable, la frecuencia que dice KVM)
se quedaba corto en el E14 (WSL2) después de dormirse el anfitrión: KVM
sigue diciendo 2.611 MHz y el TSC va a unos 2.660 contra el HPET (el reloj
del anfitrión).

1. **Al arrancar** (5c1ac818, `reloj64.cas`): la frecuencia se mide tres
   veces (50 ms cada una, contra el HPET o el reloj de ACPI) y vale la del
   medio; la medida es «de fiar» si las tres casi coinciden (un 0,2 %). Si
   la de KVM se va más de un 0,5 % de una medida de fiar, la medida, y lo
   dice el arranque («el medido: KVM dice ..., más de un 0,5 % de
   diferencia»).
2. **Pero la medida del arranque tampoco basta**: en el aguante del
   Navegador con ese núcleo, el arranque midió 2.678 MHz y **la hora se iba
   un 0,7 %**: de −0,9 s en la vuelta 1 a **−39,4 s en la 130** (una hora;
   más deprisa al final, cuando el anfitrión cambió otra vez). El TSC del
   anfitrión contra su reloj, medido en el E14, no se mueve (2.663 a 2.669
   MHz en ventanas de 4 ms, también con los 12 hilos ocupados): es lo que
   ve el invitado (KVM anidado en Hyper-V) y lo poco que dura la medida.
3. **El arreglo de fondo** (a7a2576f): **la frecuencia se afina contra el
   HPET con el equipo en marcha**, como el «refined calibration» de Linux
   pero sin parar. `Reloj64.afina_tsc`, desde el hilo **«tsc»** de Hora64 (a
   los 2 s la primera muestra, a los 7 la primera cuenta y luego cada 30 s):
   el TSC contra el contador de 64 bits del HPET desde la vez anterior (al
   menos 4 s; cada muestra, el TSC antes y después de leer el HPET, la de
   menos hueco de 8) y, si se ha ido más de 20 millonésimas (y menos de un
   5 %: si no, algo raro, no se toca), la frecuencia nueva **sin saltos**:
   `ns0` y `tsc0` pasan a lo de ahora con la de antes y desde ahí sigue con
   la nueva. `ahora_ns` lee `ns0`, `tsc0` y `tsc_mult` con un contador de
   secuencia (`reloj_sec`: impar mientras se cambian) y el vDSO se pone al
   día (el suyo ya lo tenía). Solo en máquinas virtuales (KVM y QEMU sin
   KVM), con el TSC de reloj y el HPET de 64 bits: en un equipo de verdad
   el TSC invariante es mejor cuarzo que el del HPET. Tras S3, la muestra
   empieza de nuevo (el HPET vuelve a 0). «tsc=sinafinar»: como antes;
   «hora=traza»: lo dice por el puerto serie («Reloj: el TSC, afinado
   contra el HPET: ... kHz (al arrancar, ... kHz)»); «prueba=tscmal»: la
   del arranque, un 1 % de más.

**Las pruebas**: en `pruebas.sh`, con «prueba=tscmal» (KVM, 2
procesadores, 50 s): 2.675.245 kHz al arrancar, **2.647.849 afinada** (un
1,03 % menos). El mismo aguante del Navegador con el núcleo nuevo: **de
−561 ms en la vuelta 1 a −1.089 ms en la 70** (media hora; con el de antes,
−9,7 s en la vuelta 50). `horas3.py` (6 suspensiones): 5 ms como mucho de
una a otra, 11 ms en total (el hilo «hora» sigue igual).

### El periodo del tic contra el TSC (QEMU sin KVM)

En la batería del E14 salía a veces MAL «por UEFI sin HPET» (TCG, el reloj
de ACPI): «el temporizador, cada 9,68 ms (contra el TSC)», con el tic bien
(101 en 1 s; 98 + 2 entre dos segundos del CMOS). Ya salía en la 0.13.3 y
en la sección 53. `Apic64.periodo_tic_us` (a3b91c18) mide ahora cinco veces
4 ms y da la del medio: una medida suelta mala no cuenta. En 14 arranques
seguidos sin HPET con TCG: 13 entre 9,97 y 10,00 ms, y uno a 9,72 (el
primero tras hacer la imagen: ahí son las cinco las que se van, es QEMU sin
KVM, que lleva el TSC y el reloj virtual por separado). **Arreglo de fondo
(ccccd513):** sin KVM, el periodo se mide contra el HPET o contra el reloj
de ACPI (que van con el reloj de QEMU, como el temporizador), y el arranque
dice contra cuál («(contra el HPET)»). En el VPS, QEMU sin KVM, q35 con 4
procesadores, 3 arranques con HPET y 3 sin él: 6 de 6 entre 9,99 y 10,00
ms; en el E14, «cada 9,99 ms (contra el HPET)».

### Cómo se ha probado (02/12/2026, en el ThinkPad E14 con KVM)

- **La batería** con lo juntado (13a9d5ed): **320 bien y 4 mal**: los tres
  del E14 de siempre (`ffmpeg` no está: el Mirador y el Reproductor en el
  anfitrión y en Hispa-64; `ntfs-3g` sin FUSE ni root en WSL) y el periodo
  del tic sin HPET de arriba.
- **La batería 4** (a7a2576f, con el TSC afinado): **320 bien y 5 mal**:
  los tres del E14 y dos ya arreglados, repetidos después en bien con
  ccccd513 y 922e5a1b: «etapa 2 con q35 y 4 procesadores» (el tic sin KVM,
  arriba) y «[0.15] la frecuencia del TSC no se afina», que era la prueba:
  el afinado iba bien (2.554 → 2.600 MHz, KVM decía 2.611), pero la prueba
  daba por buena la medida del arranque y no veía la línea tras «/> »;
  ahora pide que la afinada se aleje más de un 0,5 % de la del arranque y
  quede a menos de un 0,3 % de la medida o de la de KVM (repetida: 2.656 →
  2.633 MHz, bien).
- **La tormenta** (MTORMENTA, KVM, 4 procesadores, 300 s cada una, «todo
  bien (14 pruebas)» y código 0 las tres): todo a la vez (248.631
  `posix_spawn` de lo que no existe, 5.181 de MHOLA, 20.720 `fork`, 82.877
  hilos con `join` y otros tantos sueltos, 16.575 señales, 331.508 tandas
  de descriptores); solo sockets de red contra `fork` (225.881 `fork`,
  73.876 tandas); y usar descriptores mientras otros hilos los cierran
  (4.339.394 pasadas contra 2.179.391 tandas). El núcleo no se para.
- **El aguante del Navegador** (`aguante.py soak --solo navegador`, 4
  procesadores, 2 GB): con lo juntado, **una hora, 138 vueltas, 0 fallos**
  (el montón, los hilos, los descriptores y los procesos, quietos: 6.886 KB,
  17, 1, 2); con el TSC afinado, **media hora, 70 vueltas, 0 fallos**. Ni
  un cierre solo, ni una parada.
- **Las capturas de ClicGest**: 5 bien (arriba).

### Las imágenes

`COMPRIMIR=1 MULTIMEDIA=1 JUEGOS=1 imagen.sh` en el E14 (sin el Navegador,
como en la 0.14: no cabe en el CD):

| Archivo | Tamaño | SHA-256 |
|---|---|---|
| `00-cd-hispa64-0.15.iso` | 36.904.960 | `c4892c322a4e553bfa2d741d8fbcc85e1872531dc93df264de33564499bb9e5c` |
| `01-virtualbox-hispa64-0.15.vdi` | 34.605.568 | `a217cd53ebe5333022d9befc44795c47d8b0ac406d79cb34194338cd9dc44adb` |
| `02-usb-hispa64-0.15.img.gz` | 24.315.141 | `f9ad91ceb1adc53f02092eb2330771843cda284545a9a9da89400391b632fdca` |

El CD arranca con KVM (2 procesadores, 2 GB) hasta el escritorio con
«versión 0.15». La imagen para el navegador (QEMU en WebAssembly) se hace
con `haz-imagen-web.sh` desde la misma salida: `hispa64-web.iso`, 42,8 MB.

### Lo que queda

- El afinado sigue a la frecuencia nueva con unos segundos de retraso:
  cuando el anfitrión la cambia de golpe, se pierde algo (en el aguante,
  unos 300 ms entre las vueltas 40 y 50, cuando el otro aguante vio el
  salto). Corregir también lo ya perdido (como hace NTP), si hiciera falta.
- En un equipo de verdad, nada de esto (el TSC invariante); probar la hora
  en VirtualBox (su HPET es de 32 bits con PIIX3: ahí no se afina).
- Lo de la sección 53 que no se ha tocado: `O_NONBLOCK` por descriptor, el
  plazo que se repite desde cero.

## 56. Hispa-64 0.15.1 (02/12/2026): de seguridad

La 0.15.1 (rama `hispa64-0151`, sobre la 0.15 publicada, 2af038f8) solo
arregla tres fallos graves que encontró la auditoría del 02/12/2026. Los tres
estaban ya en la **0.14 y la 0.15**: conviene actualizar.

| | Dónde | Lo que pasaba | Lo arreglado |
|---|---|---|---|
| 1 | la red (`ip64.cas`, «puerto inalcanzable») | un paquete UDP con opciones de IP a un puerto cerrado, llegado de la red, escribía unos octetos de más en la pila del núcleo | el sitio de la respuesta cabe la cabecera de IP más larga (60) y los 8 de después |
| 2 | los grupos de procesos y `/dev/tty` (`sistema.cas`, `pty64.cas`) | un usuario podía entrar en el grupo de un proceso de otro y, con él, abrir su terminal | `setpgid`, solo a un grupo cuyos procesos sean todos del mismo usuario real (root, a cualquiera); `/dev/tty` hallada por la sesión, solo la del propio usuario |
| 3 | las terminales virtuales (`pty64.cas`, `TIOCSPGRP`) | con una terminal propia se podía poner delante el grupo de otro usuario y mandarle señales | `TIOCSPGRP`, solo un grupo propio (`Procesos.grupo_es_de`) |

Se mira el usuario **real** (como `kill` en Linux): un programa elevado
(`ADMIN`) lanzado por un usuario sigue siendo suyo, y su terminal lo pone
delante y lo para con Ctrl+C. No se mira el dueño de la terminal: `sshd` la
abre como root y el intérprete del usuario hace con ella el control de
trabajos (Ctrl+C, Ctrl+Z, `fg`/`bg`); por lo mismo, `/dev/tty` sigue dando la
terminal de los descriptores 0, 1 o 2 aunque sea de root. (El arreglo
primero miraba también el uid efectivo y el dueño de la terminal: eso rompía
el control de trabajos por SSH y con `ADMIN`; se cambió antes de publicar.)

**Las pruebas nuevas** (fallan con la 0.15 y pasan con la 0.15.1):

- `pruebas.sh`, «[0.15.1] UDP con 40 octetos de opciones de IP»:
  `programas/red/opciones_ip.py` hace las tramas en el anfitrión y las mete
  por un `-net socket` en el concentrador de la red de usuario de QEMU; el
  invitado tiene que contestar «puerto inalcanzable» con los 68 octetos y
  seguir vivo (contesta al eco y acaba bien).
- `MUSUARIOS ids`, cuatro «[seguridad] 0.15.1»: un intérprete de uid 0 con su
  terminal; 1001 no entra en su grupo ni abre su `/dev/tty`, ni lo pone
  delante en un `/dev/ptmx` suyo (EPERM), y el de uid 0 sigue vivo; y la
  terminal de `sshd` (de uid 0, usada por 1001) con `tcsetpgrp` y `/dev/tty`.

La versión, 0.15.1 (`hispa64.cas`, `uname`, `imagen.sh`, `avisos_prueba.c`,
`pruebas.sh`, `firma/pruebas13.sh`).

En el E14 (KVM): con la 0.15, la prueba de la red para el núcleo (doble
fallo) y MUSUARIOS da 2 MAL de los 4; con la 0.15.1, todo bien. La batería
entera: 318 bien y 9 mal: los 3 de siempre del E14 (ffmpeg ×2 y ntfs-3g),
AJUSTES (el guion del volumen) y 5 de dos arranques que se quedaron colgados
en la prueba del reparto de la señal de MSENALES (la de la 0.15: espera la
segunda señal sin plazo); repetida 6 veces aparte (3 con el núcleo de la 0.15
y 3 con el de la 0.15.1, 8 procesadores y `-cpu max`), las 6 bien. Queda
mirarla: no viene de estos arreglos.

## 57. Hispa-64 0.15.2 (02/12/2026): seguridad y la hora en QEMU

La 0.15.2 (rama `hispa64-0152`, sobre la 0.15.1 publicada, 166d79aa) junta
lo que quedaba de la auditoría del 02/12/2026 y arregla la hora en QEMU.

| | Dónde | Lo arreglado |
|---|---|---|
| 1 | `/dev/termo` y `/dev/energia` (`termo64.cas`, `disp64.cas`) | lo que se lee y se escribe va entero, de una vez (sin mezclas entre dos programas a la vez) |
| 2 | los sockets de AF_UNIX (`unix64.cas`) | las credenciales llevan el uid y el gid efectivos; al soltar sockets que se tienen unos a otros, sin recursión |
| 3 | los textos del núcleo (`objet64.cas`) | `lseek`, con su cerrojo |
| 4 | el Lector de PDF (`castel/nucleo32/pdf`) | un CRÍTICO (las fuentes con /ToUnicode, con su tope) y dos ALTOS (la tabla de objetos que crece al repararla ya no deja punteros viejos) |
| 5 | ZIP y OGG (`comprim/zip.c`, `reproductor/dvorbis.c`) | dos ALTOS: el nombre del ZIP, reservado a la medida; los comentarios del OGG, con su largo mirado |
| 6 | el Correo (`correo/mime.c`) | `uudecode` reserva lo que hace falta (de `seg-apps-pentium`; lo del navegador de Pentium no va en Hispa-64: aquí es Ladybird) |
| 7 | la prueba `MSENALES` | la carrera del reparto de la señal que colgaba a veces la batería |

**La hora una hora atrasada en QEMU.** El núcleo toma el reloj del CMOS
como hora local (como Windows y Hispa-Pentium: lo normal en un PC), pero
QEMU lo lleva en UTC si no se le dice otra cosa: el escritorio enseñaba la
hora UTC (las 09:46 con las 10:46 de España). Ahora, sin «cmos=utc» ni
«cmos=local», si el procesador dice que es QEMU (CPUID 0x40000000:
«KVMKVMKVM» o «TCGTCGTCGTCG»), el CMOS se toma en UTC; en un PC de verdad,
en VirtualBox, VMware o Hyper-V (que lo llevan en hora local), como antes.
«cmos=local» (nuevo) lo toma en hora local en cualquier caso (QEMU con
`-rtc base=localtime`); «cmos=utc», en UTC (Linux al lado). La zona por
omisión sigue siendo Europa/Madrid con su horario de verano; NTP («Poner en
hora por Internet») escribe luego el CMOS en el modo que lleve. Las pruebas
arrancan QEMU con `-rtc base=utc` (lo de QEMU por omisión) y la de la etapa
9 mira la hora de Madrid del anfitrión en los dos casos: QEMU en UTC sin
decir nada, y en hora local con «cmos=local».

La versión, 0.15.2 (`hispa64.cas`, `uname`, `imagen.sh`, `avisos_prueba.c`,
`pruebas.sh`, `firma/pruebas13.sh`).

## 58. Hispa-64 0.15.3 (03/12/2026): los MEDIOS de la auditoría

La 0.15.3 (rama `hispa64-0153`, sobre la 0.15.2 publicada, 4b7b308d) junta
los MEDIOS de seguridad de la auditoría del 02/12/2026 (rama `seg-hispa64-m`).

| | Dónde | Lo arreglado |
|---|---|---|
| 1 | `unlink` de la ruta de un socket de Unix (`unix64.cas`, `sistema.cas`) | con los permisos de esa ruta (EACCES), como `bind` y `connect`: nadie deja sin nombre el socket de otro |
| 2 | `sendto` y `sendmsg` de AF_UNIX a una ruta (`unix64.cas`) | con los permisos de la ruta, como `connect` (los nombres abstractos, «\0…», del escritorio y los avisos, como antes) |
| 3 | SOCK_RAW de ICMP (`red64.cas`) | solo euid 0 (EPERM), como Linux; PING sigue sin root por el ping socket (SOCK_DGRAM) |
| 4 | DHCPNAK (`ip64.cas`) | solo con una petición en curso (pidiendo o renovando) y xid distinto de 0: con IP fija, un NAK falso de la red ya no quita la IP |
| 5 | `/dev/console`, `/dev/tty0` y `/dev/tty` (`sistema.cas`) | con cuentas, solo euid 0; `/dev/stdin`, `/dev/stdout` y `/dev/stderr`, como antes; `/dev/tty` de una terminal virtual (Terminal, SSH), como antes; y `/dev/tty` también para quien ya tiene la consola abierta (el que entra con ENTRAR en la consola: `getpass`, PASSWD), que no lee nada que no leyera ya |
| 6 | escribir lejos del final en FAT y exFAT (`vfs64.cas`) | EFBIG antes de rellenar (FAT, más de 4 GB) y los ceros a trozos de 1 MB soltando el VFS entre uno y otro (antes, todo con el VFS parado) |

Pruebas nuevas en `MUSUARIOS ids` (etapa 13): SOCK_RAW de ICMP a 1001
(EPERM; el ping socket, sí; uid 0, sí); el socket de Unix de uid 0 en
`/casa/anamaria`, 1001 ni lo desliga ni le manda (EACCES; en su casa, sí;
uid 0 sigue mandándole); `/dev/console` y `/dev/tty0` a 1001, EACCES, y
`/dev/tty` sí con la consola heredada y EACCES sin ella.

La versión, 0.15.3 (`hispa64.cas`, `uname`, `imagen.sh`, `avisos_prueba.c`,
`pruebas.sh`, `firma/pruebas13.sh`).

## 59. Hispa-64 0.15.4 (04/12/2026): lo que quedaba de la auditoría

La 0.15.4 (rama `hispa64-0154`, sobre la 0.15.3 publicada, 586acebe) junta
lo que quedaba de la auditoría del 02/12/2026 (rama `seg-hispa64-m3`) y los
arreglos de dos bibliotecas de terceros.

| | Dónde | Lo arreglado |
|---|---|---|
| 1 | TCP, las conexiones a medio abrir (`tcp64.cas`) | como mucho 64 en todo el sistema y el SYN+ACK, 3 veces (antes, unos 4 minutos); con la cola llena, se suelta la más vieja a medio abrir: un aluvión de SYN ya no deja sin sockets al equipo |
| 2 | BearSSL (`terceros/bearssl`) | dos arreglos de 2026 de su repositorio: un registro CBC que no es múltiplo del bloque ya no pasa (7bea48e; curl ofrece CBC), y el lector de certificados no sigue tras un error (3479195) |
| 3 | Ctrl+C en la consola (`tty64.cas`, `procesos.cas`) | sin grupo delante, solo a los que tienen la consola (0, 1 o 2), no a los servicios; TIOCSPGRP de la consola, solo un grupo propio |
| 4 | vfork y posix_spawn (`procesos.cas`) | las regiones del padre se copian con el mutex de su memoria: un mmap de otro hilo a la vez ya no para el núcleo |
| 5 | stb_image 2.30 y stb_vorbis 1.22 (`terceros/stb`, `terceros/stb_vorbis`) | los arreglos de GHSL-2023-145 a 150 y 165 a 172 (de la rama `seg-stb-image`; las marcas [HISPA] dicen qué es propio) |

Pruebas: `tests/bearssl/prueba_cbc.sh` y `tests/stb/prueba.sh` (con ASan,
en el anfitrión); en QEMU, SSHD con un aluvión de SYN y una conexión buena a
la vez, y Ctrl+C en la consola con un servicio en marcha.

La versión, 0.15.4 (`hispa64.cas`, `uname`, `imagen.sh`, `avisos_prueba.c`,
`pruebas.sh`, `firma/pruebas13.sh`).

## 60. Las letras del sistema y la oficina de hoy, 2.ª tanda (04/12/2026, rama `h64-oficina2`)

Lo pidió Carlos el 04/12: «A Pluma y Cuentas les queda mucho para ser
aplicaciones de oficina de 64 bits [...] Tipos de letra que hay poquitas».
Hasta ahora la oficina llevaba solo las DejaVu (dentro de cada programa): un
.DOCX en Calibri o en Times New Roman se veía con la DejaVu, más ancha, y los
renglones y las páginas se cortaban en otro sitio que en Word o LibreOffice.
Esta tanda pone **las letras del sistema** (A), y en Pluma y Cuentas lo que
más se echaba de menos de la sección 38 (B y C). Lo de la sección 38 (la
cinta, el tema, el guardado automático, el PDF al momento, el corrector)
sigue igual; lo de Hispa-Pentium, también (todo lo nuevo va con `OFI_HOY`).

### Las letras del sistema

**60 letras libres** en `terceros/letras/` (sin cambiar ni un octeto; con su
versión, su origen y su SHA-256 en `LEEME.txt`, y su licencia en
`licencias/`). Todas con licencia **SIL OFL 1.1** (se pueden repartir con un
sistema GPL-2.0 o posterior: van como archivos aparte), todas TrueType (las
OpenType con CFF no las lee `oficina/comun/ttf.c`) y todas con las letras del
español y del catalán (á é í ó ú ü ñ ¿ ¡ € · ç à è ò ï « » º ª: lo comprueba
`haz_letras_sis.py --comprueba`):

| Familia | Para qué | Estilos | Juego |
|---|---|---|---|
| Liberation Sans | las medidas de Arial | 4 | básico: normal y negrita |
| Liberation Serif | las de Times New Roman | 4 | básico: normal y negrita |
| Liberation Mono | las de Courier New | 4 | básico: normal |
| Carlito | las de Calibri (los .DOCX y .XLSX de hoy) | 4 | básico: normal |
| Caladea | las de Cambria | 4 | básico: normal |
| Noto Sans, Noto Serif | muy completas | 4 + 4 | completo |
| Source Sans 3, Source Serif 4 | de Adobe | 4 + 4 | completo |
| EB Garamond | la Garamond clásica | 3 (su negrita no tiene acentos: fuera; se hace a mano) | completo |
| Lato | de títulos y carteles | 4 | completo |
| Atkinson Hyperlegible | la que mejor se lee con poca vista | 4 | completo |
| JetBrains Mono | la de ancho fijo de hoy | 4 | completo |
| Courier Prime | la de máquina de escribir | 4 | completo |
| Comic Neue | las de Comic Sans | 4 | completo |
| Patrick Hand | de mano | 1 | completo |
| Lobster | de rotulación | 1 | completo |

Se bajaron con `apt-get download` (Ubuntu 24.04) en una carpeta vacía, sin
instalar nada, y de sus repositorios oficiales (Adobe, google/fonts); se
descartaron las que solo vienen en OpenType con CFF (Inter, Montserrat,
Cabin, Linux Libertine, Dancing Script...), Open Sans (Apache-2.0: hay de
sobra con OFL) y las de fuentes variables (una sola cara).

**Cómo van en la unidad.** `haz_letras_sis.py` (lo llama `hazventanas.sh`)
las mete en dos tar sin comprimir: **LETRAS.TAR** (el juego básico, 7 letras,
2,53 MB) y **LETRAS2.TAR** (las otras 53, 17,2 MB), cada uno con su
`INDICE.TXT` («archivo|familia|negrita|cursiva|clase|licencia», leído como
lo lee `ttf.c`) y `licencias/`. `oficina/comun/letras.c` (con `OFI_HOY`)
busca los tar en `/`, `/boot/prog/` y `/sistema/letras/` (o en
`$OFI_LETRAS`, las pruebas), **apunta las letras por el índice sin
leerlas** (lee las cabeceras del tar con `so_lee_trozo`, nueva en
`so_hispa64.c` y `so_anfitrion.c`) y lee cada una la primera vez que se usa:
abrir Pluma no gasta los 20 MB, solo lo de las letras del documento. Es el
directorio de letras de **todos** los programas de la oficina (los de
`oficina/comun`: Pluma, Cuentas y lo que porte la otra rama: Publicaciones,
Presentaciones, Datos, Facturas); las DejaVu siguen dentro de cada programa
como respaldo, y las .TTF del usuario (`Documentos/LETRAS`), como antes. El
Navegador (Ladybird) no las usa todavía: tiene las suyas.

**La sustitución por medidas.** Si el documento pide una letra que no está,
`letra_cara` busca primero una de las mismas medidas (`letra_sustituta`):
Calibri → Carlito, Cambria → Caladea, Arial / Helvetica / Arimo → Liberation
Sans, Times New Roman / Times / Tinos → Liberation Serif, Courier New →
Liberation Mono, Comic Sans → Comic Neue; y del mismo aire: Garamond → EB
Garamond, Georgia / Palatino → Noto Serif, Segoe UI / Aptos / Open Sans /
Roboto → Noto Sans, Consolas / Cascadia / Menlo → JetBrains Mono, Verdana /
Tahoma → DejaVu Sans, Segoe Print → Patrick Hand... Lo que no está en la
tabla, con la Liberation de su clase (más parecida a lo que traen los
documentos que la DejaVu). **El documento sigue diciendo «Calibri»** (y así
se guarda); el PDF lleva Carlito dentro.

**El selector de letras con la vista previa.** `ui_control.letras`: una lista
que pinta cada familia con su letra (más alta). En Pluma, el cuadro Fuentes
lleva además un filtro (Todas las letras, Sin serifa, Con serifa, De ancho
fijo, De mano y de rótulo; la clase sale del índice), la muestra con «El veloz
murciélago hindú... ¿Sí? ¡Col·legi! 25 €» y, si la letra no está, «(«Cambria»
no está: se ve con Caladea, de las mismas medidas)». Cuentas (Formato de
celdas, Fuente): la lista con cada nombre en su letra, la de la celda aunque
no esté y el mismo aviso. `ui_cuadro.cambia` (nuevo): lo que depende de otro
control se rehace antes de pintar (el filtro).

**Lo que ocupa** (medido): en la unidad (en memoria), LETRAS.TAR 2.652.160
octetos, LETRAS2.TAR 18.032.640 y SINONIM.DAT 2.925.391; en el **CD** (los de
más de 256 KB van con xz), 917.724 + 5.090.900 + 449.508 = **6,1 MB más**. La
**imagen web** de «Arrancar aquí» (`/root/hispa64-web/scripts/haz-imagen-web.sh`,
sin xz) tiene que llevar solo el juego básico: con `QUITA` más
`LETRAS2.TAR SINONIM.DAT`, son **2,53 MB más** (Liberation Sans y Serif
normal y negrita, Liberation Mono, Carlito y Caladea; sin SINONIM.DAT,
«Sinónimos» sale apagado). Ese guion no se ha tocado.

### Pluma y Cuentas

- **Pluma, Sinónimos** (Revisar > Sinónimos, Mayús+F7; `PLUMA --sinonimos`):
  el diccionario de sinónimos libre de LibreOffice (`th_es_ES_v2.dat` de
  Marcelo Garrone, **LGPL-2.1**, del paquete `mythes-es` de Ubuntu 24.04;
  `terceros/sinonimos/`), pasado a UTF-8 como `/SINONIM.DAT`
  (`comun/sinonimos.c`, leído la primera vez). El cuadro: los significados a
  la izquierda (sus tres primeros sinónimos) y los sinónimos del elegido a la
  derecha; «Cambiar» (o doble clic) la pone en su lugar, con la mayúscula si
  la palabra la llevaba; prueba sin el plural (-s, -es).
- **Pluma, el índice automático** (Añadir > Índice; `PLUMA --indice`): los
  títulos de nivel 1 a 3 de después del cursor (los estilos Título 1-3 o el
  nivel de esquema de un .DOCX o .ODT), «Índice» en negrita, cada título con
  su sangría por nivel, una tabulación a la derecha con puntos y su página,
  mirada **después** de poner el índice (que también ocupa). Se guarda como
  texto con tabulaciones (en .DOCX y .ODT se ve igual en Word y LibreOffice).
- **Cuentas, funciones nuevas**: BUSCARX (XLOOKUP: exacta, la menor o la mayor
  siguiente, de la última a la primera, «si no está»), UNIRCADENAS (TEXTJOIN),
  PROMEDIO.SI.CONJUNTO (que estaba sin hacer), MAX.SI.CONJUNTO y
  MIN.SI.CONJUNTO; se guardan como `_xlfn.XLOOKUP` en el .XLSX y
  `COM.MICROSOFT.XLOOKUP` en el .ODS, como Excel y LibreOffice. Las otras de
  la lista de Carlos ya estaban (SUMA, PROMEDIO, SI, BUSCARV, CONTAR.SI,
  SUMAR.SI, fechas, texto, redondeo, PAGO, VA, VF, TASA, VNA, TIR...).
- Lo que el encargo pedía y **ya tenían** Pluma 2 y Cuentas 2 (sección 14 y
  38): estilos de párrafo, encabezado y pie con el número de página, tablas
  con bordes, fondo y celdas de varias líneas, imágenes con el texto
  alrededor, buscar y reemplazar, el corrector al escribir, zoom, vista
  previa, guardado automático y recuperación, deshacer sin límite, .ODT,
  .DOCX, .RTF, .TXT, PDF, imprimir; en Cuentas, varias hojas, formatos de
  número, moneda, fecha y condicional, inmovilizar, ordenar y filtrar,
  gráficos de columnas, barras, líneas, sectores y dispersión, .ODS, .XLSX,
  .CSV y PDF.
- `hacer.sh` de Pluma, Cuentas y Pintura (Hispa-Pentium): el CMOV se buscaba
  también en la cabecera HPU3, que son datos (sus direcciones: «14 2a 0f 40»
  se leía como un `cmovo`); ahora, desde el código. PLUMA.BIN y CUENTAS.BIN,
  sin nada nuevo de esta tanda.

### Cómo se ha probado

- **En el anfitrión**, `oficina/pruebas_letras.sh` (ASan y UBSan; la batería
  lo pasa como «[Oficina 64] las letras y la oficina de hoy en el
  anfitrión»): **15 bien, 0 mal**. Las 60 letras (TrueType, las letras del
  español y del catalán, su SHA-256 y su licencia); `comun/prueba_letras.c`
  (48 bien con todas: cada familia se lee y es la del índice, la negrita y la
  cursiva de verdad, la sustitución; 25 bien con el juego básico); los
  documentos de ejemplo hechos con Python (`ejemplos64/haz_ejemplos.py`: en
  el servidor no hay LibreOffice Writer ni Calc): Cuentas da lo esperado en
  las 34 fórmulas de `cuotas.xlsx` (sin los valores guardados: los calcula
  ella) y de `cuotas.ods`, igual de ida y vuelta (.XLSX → .ODS → .XLSX), y
  el PDF lleva Carlito; Pluma pasa `carta.docx` y `carta.odt` a PDF con
  Carlito, Caladea y las tres Liberation dentro, el texto con ñ ¿ ¡ € l·l, la
  celda de dos líneas, el encabezado y «Página 1»; vuelta a .DOCX, sigue
  diciendo Calibri, Cambria, Times New Roman...; el selector (21 familias en
  la lista; con «De mano», 3); Sinónimos de «casa» (4 significados,
  «edificación» en su lugar); el índice de `informe.docx` (1, 2 y 3).
  ASan encontró un título de cuadro en la pila (el de Sinónimos): arreglado.
  `pruebas_hoy.sh` (la sección 38), **10 bien, 0 mal** (un «tema» dentro de
  «letras del sistema» en lo que dice Pluma hacía fallar la prueba del
  clásico: ahora dice «letras: 60 de LETRAS.TAR»).
- **En Hispa-64 de verdad** (QEMU, q35, UEFI, KVM),
  `nucleo64/capturas_letras.sh PROGRAMAS SALIDA [1280x800 1920x1080]`: Pluma
  con `carta.docx` (claro y oscuro), el cuadro Fuentes, Sinónimos y Cuentas
  con `cuotas.xlsx`, a 1280 × 800 y a 1920 × 1080 (la VGA con xres/yres);
  cada programa dice «letras: 60 de LETRAS.TAR y LETRAS2.TAR (20 familias)».
  La etapa 8 de `pruebas.sh` mira también eso, y llama a `pruebas_letras.sh`.
- **La batería entera** va en el E14 o en el PC de Albinyana (no en el
  servidor): `cd castel/nucleo64 && nice bash pruebas.sh` (con KVM y un musl
  hecho allí).

### Lo que queda

- Pluma: las notas al pie con su texto abajo de la página, las columnas, los
  estilos de carácter con nombre, la vista de borrador, el índice que se
  actualiza solo (hoy: borrarlo y ponerlo otra vez), la cinta con iconos en
  todos los botones nuevos.
- Cuentas: las matrices dinámicas (FILTRAR, ORDENAR, UNICOS), los gráficos de
  áreas y combinados y que vayan dentro del .XLSX.
- Las letras en el Navegador y en Pintura/Notas (con `OFI_HOY`); la letra por
  omisión de los documentos nuevos (hoy, la DejaVu Serif de siempre: Carlito
  o Liberation Serif la dejarían como la de Word o LibreOffice; cambia los
  pantallazos de la etapa 8).

## 61. La oficina de hoy, 3.ª tanda (04/12/2026, rama `h64-oficina2`)

Lo que quedaba de la sección 60, por el orden que pidió el coordinador:

- **La letra de los documentos nuevos: Calibri 11.** Con `OFI_HOY` y Carlito
  en las letras del sistema (`letras_de_hoy()`), el Normal y los demás
  estilos de Pluma (`doc.c`) y la letra de Cuentas (`CU_FAMILIA`, `CU_TAM`)
  son «Calibri» a 11 puntos (los títulos, en Calibri con sus tamaños): se
  ven con Carlito, que mide lo mismo, y se guardan como Calibri, que es lo
  que esperan Word, Excel y LibreOffice (que la ve con su Carlito). Sin las
  letras del sistema (Hispa-Pentium, las pruebas sin `OFI_LETRAS`), lo de
  siempre. En Hispa-64 (QEMU, 1280 × 800), lo que mira la etapa 8 sigue
  dentro de lo suyo: la primera línea escrita da 995 puntos oscuros (pide
  más de 400), la página 387.889 blancos (más de 150.000) y las cifras de
  Cuentas 1.185 (más de 60): **no hay que cambiar la etapa 8**.
- **Pluma, las notas al pie de verdad.** `maqueta.c` les hace sitio abajo de
  la página de su llamada (`notas_linea`, `apunta_notas`; la línea que no
  cabe con sus notas pasa a la otra página) y `pinta_pag.c` las pinta, con
  una raya corta encima y su número, igual en la pantalla que en el PDF.
  Añadir > Nota al pie pone la llamada y abre «Nota al pie N» para escribir
  su texto; con el cursor detrás de una llamada, cambia su texto. Ya se
  leían y guardaban en .DOCX y .ODT.
- **Pluma, el índice al día**: «Actualizar índice» (Añadir) y solo, al
  guardar, imprimir y pasar a PDF (si los títulos o sus páginas han
  cambiado: si no, no toca el documento). Se reconoce el índice por
  «Índice» y los párrafos con la tabulación derecha con puntos, también al
  abrir el .DOCX otra vez.
- **Iconos** en los botones nuevos de la cinta: Índice, Actualizar índice,
  Nota al pie y Sinónimos (de los que ya había: lista numerada, flecha de
  recuperar, superíndice, bocadillo).
- **Cuentas, el gráfico de áreas** («Áreas» en el cuadro del gráfico y en
  `--guion`: `grafico areas A1:C5`): cada serie con su color **y su trama**
  (Carlos es daltónico), la primera detrás, como Excel.
- **Las letras del sistema en Pintura**: sale de `oficina/comun/letras.c`
  con `OFI_HOY`, así que la herramienta de texto las tiene (comprobado en el
  anfitrión: «pintura: letras: 60 de LETRAS.TAR y LETRAS2.TAR (20
  familias)»). El Navegador (Ladybird), no: tiene su propio sistema de
  letras; meterlas es otra tanda.

Las pruebas: `oficina/pruebas_letras.sh`, **19 bien, 0 mal** (con el índice
al día al guardar, la nota al pie abajo de la página 1 en el PDF y en
`word/footnotes.xml`, Calibri 11 en un documento y un libro nuevos, y el
gráfico de áreas); `capturas_letras.sh`, también un documento nuevo, una
nota y el índice, a 1280 × 800 y 1920 × 1080.

Lo que queda: las columnas de Pluma (2 y 3, con raya), los estilos de
carácter con nombre, la vista de borrador; en Cuentas, FILTRAR, ORDENAR y
UNICOS con matrices que se desbordan, los gráficos combinados y guardar y
leer los gráficos en .XLSX y .ODS; las letras en el Navegador.

## 62. Pluma 64: columnas, estilos de carácter y borrador (04/12/2026, rama `h64-oficina2`)

Lo que quedaba de Pluma en la sección 61. Todo con `OFI_HOY`: PLUMA.BIN de
Hispa-Pentium se sigue haciendo (`pluma/hacer.sh`) y no lleva nada nuevo.

- **Las columnas** (Formato > Columnas; el botón «Columnas» de la pestaña
  Documento, con su icono; `PLUMA --columnas ARCHIVO` abre el cuadro): una,
  dos o tres columnas iguales para todo el documento, el hueco entre ellas
  (1,25 cm, el de Word y LibreOffice) y, si se quiere, una raya en medio;
  el cuadro lleva una muestra. `maqueta.c` parte los párrafos al ancho de la
  columna (`doc_ancho_col`) y, al llenarla, sigue en la de al lado y luego
  en la página siguiente; las tablas y las imágenes más anchas que la
  columna se estrechan a ella (sin tocar el documento). Cada trozo lleva la
  x de su columna (`trozo.x`) y `pinta_pag.c` la suma: la pantalla y el PDF
  son lo mismo; la raya va de arriba hasta lo más bajo de la página. El
  clic busca la columna por la x; arriba y abajo pasan de lo bajo de una
  columna a lo alto de la siguiente (a la misma distancia de su borde); la
  regla enseña la de la columna del cursor; se deshace con lo de la página.
  Se guardan y se leen en .PLU (registro 11), .RTF (`\cols \colsx
  \linebetcol`), .DOCX (`<w:cols w:num w:space w:sep>`) y .ODT
  (`style:columns fo:column-count fo:column-gap` con `style:column-sep`).
- **Los estilos de carácter con nombre**: la lista «Carácter» de la pestaña
  Redactar (al lado del estilo del párrafo) pone a lo elegido Énfasis
  (cursiva), Énfasis intenso, Destacado (negrita), Cita en línea (cursiva
  gris) o Código (de ancho fijo); «Ninguno» lo quita (vuelve a la letra del
  estilo del párrafo) y «Nuevo, con la letra de lo elegido...» guarda con un
  nombre lo que la letra de lo elegido tiene de distinto. Sin nada elegido,
  vale para lo que se escriba; la lista dice el de lo del cursor; al
  cambiar el estilo del párrafo, el de carácter se queda; la brocha también
  lo copia. Cada letra lleva el suyo (`fmt_letra.ecar`). Se guardan en .PLU
  (registros 12 y 13), .DOCX (`w:style w:type="character"` y `w:rStyle`,
  con los nombres de Word: Emphasis, Strong, Intense Emphasis) y .ODT
  (`style:family="text"` y un `text:span` con su nombre por fuera del de su
  formato, con los de LibreOffice: Emphasis, Strong Emphasis, Quotation,
  Source Text), y se leen de los tres (también los de otros programas).
- **La vista de borrador** (Ver > Borrador en el menú de siempre y en la
  pestaña Ver; `PLUMA --borrador ARCHIVO`): el texto seguido en una tira
  blanca, sin los huecos entre las páginas, el encabezado, el pie, las
  notas al pie ni los márgenes de arriba y abajo, con una raya de trazos
  donde cambia de página. Es la misma maqueta (las páginas siguen siendo
  las del PDF: «Página 2 de 3»): cada página se pone con lo de arriba de su
  texto seguido de lo de la de antes (`pagina.usado`, `y_seguido`), así el
  cursor, el clic, arriba y abajo y elegir de una página a otra van como en
  la vista de página. Con columnas se ven las columnas. Vista previa,
  borrador y «Normal (diseño de página)» se excluyen.

Las pruebas: `oficina/pruebas_pluma64.sh` (nuevo; ASan y UBSan),
**13 bien, 0 mal**: el cuadro de las columnas (2 con raya, la pantalla con
letra a los dos lados y la raya), el clic y arriba y abajo entre columnas,
el PDF con las dos columnas (`pdftotext -layout`) y la raya, .PLU, .RTF,
.DOCX y .ODT de ida y vuelta con el mismo PDF, 3 columnas con una tabla y
una imagen que se estrechan (`pdftotext -bbox`, `pdfimages -list`); la lista
de los estilos de carácter (Énfasis, Destacado, Código, uno nuevo,
quitarlo, Título 1 encima), su `w:rStyle` y su `style:family="text"`, de
ida y vuelta por .ODT y .PLU; el botón del borrador, la raya de trazos sin
el gris de la mesa, el clic y arriba entre páginas, elegir de una a otra y
`carta.docx` sin encabezado. `pruebas_letras.sh` sigue en 19 bien y 0 mal;
`pruebas_hoy.sh`, 10 bien y 0 mal con las columnas y los estilos de
carácter (con el borrador, 9 y 1: el aviso al compilar
`cuentas/grafico.c`, de la tanda de Cuentas que va a la vez, no de Pluma).

Lo que queda: las columnas por secciones (hoy, de todo el documento) y
el salto de columna; igualar el largo de las columnas al final; el
borrador con una sola columna aunque el documento tenga varias, como Word.

## 63. Cuentas 64: matrices que se desbordan, gráficos combinados y gráficos en .XLSX y .ODS (04/12/2026, rama `h64-oficina2`)

Lo que quedaba de Cuentas en la sección 61, en tres commits (y uno para
esta sección). Todo es C portable: va también en CUENTAS.BIN de
Hispa-Pentium (no cambia nada de lo de antes: solo hay matrices si se
escriben esas funciones, y el gráfico combinado es un tipo nuevo); `hacer.sh`
sigue compilando (889.896 octetos).

- **Las matrices que se desbordan** (como Excel 365 y LibreOffice 24.8):
  `FILTRAR(matriz; incluir; [si_vacío])`, `ORDENAR(matriz; [índice];
  [orden]; [por_columna])` (el índice y el orden pueden ser varios: un rango
  de claves; estable; lo vacío al final) y `UNICOS(matriz; [por_columna];
  [solo_una_vez])` (sin mirar mayúsculas ni tildes, como las comparaciones
  de Cuentas), con los nombres de Excel en inglés (FILTER, SORT, UNIQUE). El
  resultado sale desde la celda de la fórmula a las de al lado: esas celdas
  llevan `CM_MATRIZ`, **se ven pero no se escriben** («F3 es de la matriz de
  E2: para cambiarla, cambie la fórmula de E2», abajo) y un marco de trazos
  enseña la matriz de la celda activa. Si choca con algo escrito (u otra
  fórmula u otra matriz), la fórmula da **#¡DESBORDAMIENTO!** (#SPILL!); al
  quitar lo que choca, se desborda sola. FILTRAR sin nada que dar (y sin
  `si_vacío`): **#¡CALC!** (#CALC!; TIPO.DE.ERROR 9 y 14, como Excel).
  Dentro de una fórmula con matrices, las cuentas con rangos van celda a
  celda: `=FILTRAR(A2:C9; (B2:B9="Centro")*(C2:C9>20))`, y SUMA, CONTARA...
  aceptan la matriz: `=SUMA(FILTRAR(...))`, `=CONTARA(UNICOS(...))`,
  `=ORDENAR(UNICOS(...))`.
  - Cómo va (`calculo.c`): el evaluador tiene un valor nuevo, `V_MAT` (una
    matriz en la memoria del cálculo); la celda de la fórmula guarda el
    primero, y la hoja, un apunte por fórmula que se desborda (`desborde`:
    dónde, cuánto mide, lo puesto). Las celdas no se crean a mitad del
    cálculo (hay punteros a ellas por todo el evaluador): se apuntan y
    `pon_desbordes` las pone al acabar la vuelta; lo que depende de esas
    celdas se calcula en otra vuelta (16 como mucho: una matriz que se pisa
    a sí misma). Lo que cambia dentro de una matriz (o donde querría
    desbordarse) vuelve a calcular su fórmula. Al meter o quitar filas, mover
    u ordenar (cuando se rehacen las dependencias) las matrices se quitan y
    se vuelven a poner. Deshacer no guarda lo de las matrices (lo pone su
    fórmula).
  - Los archivos: en **.HOJ**, la fórmula (las celdas de la matriz, vacías).
    En **.XLSX**, como Excel 365: `<c cm="1"><f t="array"
    ref="E2:F5">_xlfn._xlws.FILTER(...)</f>` (SORT con `_xlws.`; UNIQUE solo
    con `_xlfn.`), las celdas de la matriz con su valor detrás y
    `xl/metadata.xml` (XLDAPR, la matriz dinámica; con su relación y su tipo
    en [Content_Types]). En **.ODS**, como LibreOffice:
    `of:=COM.MICROSOFT.FILTER(...)` con `table:number-matrix-columns-spanned`
    y `rows-spanned`. Al leerlos, lo que traen las celdas de la matriz se
    deja (lo calcula Cuentas). Las de Ctrl+Mayús+Intro de siempre se leen
    como antes.
  - De paso: al mover celdas con fórmula (cortar y pegar, arrastrar) se
    perdía la memoria de sus dependencias (ASan lo vio con una matriz).

- **El gráfico combinado** («Combinado (columnas y línea)», el último del
  cuadro del gráfico; `GR_COMBINADO`): las primeras series en columnas (con
  su trama; también apiladas) y la última en línea (con sus trazos y su
  marcador; o las últimas: `lineas`). Con la casilla «Combinado: la línea,
  con su eje a la derecha» (puesta de ordinario), la línea lleva su propia
  escala, a la derecha, y **la leyenda lo dice**: «Socios (eje derecho)»
  (Carlos es daltónico: no solo el color ni el lado). En .HOJ, dos campos
  más en `2G` (los Cuentas de antes lo ven como columnas). Arreglado de
  paso: `gr_nombre_tipo` no tenía «Áreas».

- **Los gráficos en .XLSX y .ODS**, de ida y vuelta (antes se perdían):
  - .XLSX como Excel: `xl/charts/chartN.xml` (`c:barChart` de columnas y de
    barras, apiladas o no; `c:lineChart`, `c:areaChart`, `c:pieChart`,
    `c:scatterChart` con `c:xVal`; el combinado, `c:barChart` y
    `c:lineChart` con otro par de ejes y su `c:valAx` a la derecha), cada
    serie con su color **y su trama** (`a:pattFill`), su marcador y sus
    trazos; los rangos con su hoja y sus cachés; el título, el del eje X, la
    leyenda, las rayas guía. `xl/drawings/drawingN.xml` con
    `xdr:twoCellAnchor` (la celda, lo apartado y lo que mide), sus `.rels`,
    `<drawing r:id>` en la hoja y [Content_Types].
  - .ODS como LibreOffice: `table:shapes` con `draw:frame`/`draw:object` y
    «Object N/content.xml» (`chart:chart`: `chart:bar` —con
    `chart:vertical`, las barras; `chart:stacked`—, `line`, `area`,
    `circle`, `scatter` con `chart:domain`; el combinado, con
    `chart:class` por serie y `chart:attached-axis="secondary-y"`), las
    tramas con `draw:hatch` en «Object N/styles.xml» y el manifiesto. Al
    leer, también el marco dentro de una celda (como lo deja LibreOffice).
  - `grafico.c`: `gr_reparte` (el rango de un gráfico en series, nombres y
    categorías, como lo pinta Cuentas) y `gr_junta` (de vuelta). Los
    gráficos de otros con series sueltas (B y D) se leen como el rango que
    las abarca (B:D): Cuentas aún no tiene series sueltas.

Las pruebas (en el anfitrión, con ASan y UBSan):
`oficina/pruebas_cuentas64.sh` **14 bien, 0 mal**:
`cuentas/pruebas/matrices.txt` (163 comprobaciones), lo guardado por
dentro, un .XLSX como los de Excel 365 y un .ODS como los de LibreOffice
(`ejemplos64/haz_cuentas64.py`, con lo de la matriz viejo a propósito), la
ventana (F3 no se escribe; su pantallazo) y el PDF; el combinado
(`ejemplos64/combinado.guion`; el PDF con la línea verde y «(eje
derecho)»; la ventana: F11, Combinado, Crear); `cuentas/pruebas/graficos.txt`
(46: los siete tipos, en filas, apiladas, con su leyenda, su sitio y su
tamaño, los datos en otra hoja, en .XLSX, .ODS y .HOJ), lo guardado por
dentro, un .XLSX con gráficos como los de Excel (mc:AlternateContent, el eje
secundario) y un .ODS como los de LibreOffice (el marco en una celda),
leídos y pintados, y el fuzz de los lectores (200 vueltas; aparte, 1.500,
sin fallos). Las de Cuentas de siempre, sin fallos: fórmulas 311, Python
2.284, fuzz de fórmulas 3.000, formatos 37 (ahora comparan también los
gráficos en .XLSX y .ODS), PDF 123. `pruebas_letras.sh` y `pruebas_hoy.sh`:
19 y 0, y 10 y 0. En el servidor no hay Excel ni LibreOffice Calc (solo
`libreoffice-core`, que no abre hojas): lo de dentro se ha escrito con el
orden de los esquemas de OOXML y ODF y los ejemplos como los guardan ellos.

Lo que queda: las series sueltas en un gráfico; la referencia a la matriz
entera (`E2#`); las constantes de matriz (`{1;2}`); SI y las demás
funciones celda a celda dentro de una matriz; que las de Ctrl+Mayús+Intro
de siempre se calculen como matrices; el formato de número de la fórmula
en las celdas de su matriz (Excel tampoco lo pone).

## 64. Más letras: decorativas, manuscritas y caligrafía antigua (04/12/2026, rama `h64-oficina2`)

Carlos: «Pon más letras decorativas y manuscritas. Añade tipo de letra de
caligrafía a mano antigua». 40 archivos más (30 familias) de google/fonts,
todas OFL 1.1, con su licencia, su origen (el commit) y su SHA-256 en
`terceros/letras/LEEME.txt`, y todas con ñ ¿ ¡ € · ç à (`--comprueba`: 100
letras, 0 mal). Solo en LETRAS2.TAR (no en la imagen web).

- Decorativas: Abril Fatface, Bebas Neue, Alfa Slab One, Righteous, Bungee,
  Cinzel Decorative, Playfair Display, Fredoka (y Lobster, que ya estaba).
- Manuscritas: Caveat, Dancing Script, Kalam, Indie Flower, Shadows Into
  Light, Pacifico, Sacramento (y Comic Neue y Patrick Hand).
- Caligrafía antigua: UnifrakturMaguntia, UnifrakturCook, Grenze Gotisch,
  Pirata One, Uncial Antiqua, MedievalSharp, Almendra, Fondamento, IM FELL
  English, IM FELL DW Pica, Pinyon Script, Great Vibes, Tangerine,
  Italianno, Parisienne.
- Fuera: Satisfy (Apache-2.0). Caveat, Dancing Script, Playfair Display,
  Fredoka y Grenze Gotisch son variables: su estilo normal (la negrita, a
  mano).

El índice tiene dos clases nuevas (`deco`, `antigua`; `LC_DECO`,
`LC_ANTIGUA`), y el filtro del cuadro Fuentes: Manuscritas (9), Decorativas
(9) y Caligrafía antigua (15). `letra_cara`: una familia con solo negrita
(UnifrakturCook) ya no se cae a la Liberation. LETRAS2.TAR pasa a 24.279.040
octetos (7.330.644 con xz): **el CD, 8,7 MB más que la 0.15.4 en total** (antes
de estas, 6,1). La imagen de pruebas de `imagen.sh` (sin WEB=1) ya no cabía en
la EFI de 80 MB: ahora crece con los programas.

## 65. El menú Inicio nuevo (rama `h64-menu-inicio`, 04/12/2026)

Encargo de Carlos: «El menú de inicio de Hispa-64 es muy pobre». El menú sale
de `ventanas.c` a su propio archivo, `programas/ventanas/inicio.c` (con
`inicio.h`): VENTANAS le pasa la pantalla, el usuario y lo que sabe el equipo,
y el menú le devuelve lo elegido (un `ini_accion`). Diseño propio:

- **Cabecera**: la inicial del usuario en un círculo, su nombre y el día;
  «Mi carpeta» (Archivos en la casa), «Configuración» (Ajustes) e
  «Instalar…»/«Actualizar…» (como antes, por ADMIN con cuentas).
- **Buscar**: lo que se escribe con el menú abierto va al cuadro, sin
  pulsarlo. Busca sin tildes ni mayúsculas en los programas (nombre, lo que
  hacen, palabras sueltas), en las secciones de Ajustes (`AJUSTES=red`...)
  y en los nombres de los archivos de la casa (hasta 4 carpetas de hondo y
  1.500 archivos, una vez por apertura; se abren con `EQUIPO /ABRIR`). El
  primero queda elegido: Intro lo abre.
- **Fijados**: rejilla de iconos grandes; botón derecho (o Mayús+F10, o la
  tecla del menú): Abrir, Fijar en el menú, Quitar del menú, Mover antes o
  después. **Usados hace poco**: lo último abierto desde el menú.
- **Todos los programas** por categorías (Oficina, Internet, Multimedia,
  Juegos, Accesorios, Sistema, Herramientas), plegables con un clic,
  repartidas en 1 a 3 columnas de forma que la más larga sea la más corta.
- **Abajo**: Consola, Bloquear y Cerrar la sesión (con cuentas), Suspender
  (si el equipo sabe), Reiniciar y Apagar. Apagar y Reiniciar preguntan
  antes (cuántas ventanas hay abiertas); VENTANAS cierra los programas
  (`intenta_salir`: el que tiene cambios pregunta y entonces no se apaga, y
  se avisa) y lo pide al núcleo por `/dev/energia` (`apagar` o el nuevo
  `reiniciar`: `Apic64.reiniciar_pedido`; `hispa64.cas` guarda los discos,
  cierra la casa y reinicia con `Acpi64.reinicia`).
- **Bloquear**: la pantalla de entrada con solo el usuario de la sesión
  (`ent_admin = 3`); con su contraseña, todo sigue como estaba.
- Lo fijado, lo usado y lo plegado, en `$CASA/.config/inicio.txt` (de cada
  usuario, suyo con chown). Sin el archivo, lo de serie.
- **Teclado**: logo y Ctrl+Esc abren y cierran; flechas al vecino (también
  en la rejilla y entre columnas); Tab y Mayús+Tab de zona en zona; Inicio,
  Fin, Re Pág, Av Pág; Intro; Esc borra lo buscado y luego cierra.
- **Accesible**: lo elegido con borde doble y negrita; cada programa con su
  dibujo vectorial propio y su nombre; cada botón con icono y palabra. Tema
  claro u oscuro y tamaño de la letra, los de Ajustes (`oficina/ajustes.txt`
  de la casa); si no, la letra a la escala de la pantalla.
- **Rápido**: al moverse por el menú solo se vuelve a componer lo que
  cambia; al abrir solo se leen `inicio.txt` y `ajustes.txt`.

Para las pruebas, VENTANAS dice dónde está cada cosa: «la opción «RUTA» en
y=Y x=X», «el fijado…», «la categoría…», «fijados:/recientes:/plegadas:», y
las de la pregunta. Las pruebas: `pruebas_inicio64.sh PROGRAMAS [CARPETA]`
(dentro de `pruebas.sh`, al final), con sus capturas a 1280 × 800, 1024 × 768,
1920 × 1080 y en oscuro.

## 66. La Oficina 64, tanda 3: Presentaciones, Publicaciones, Datos y Facturas (04/12/2026, rama `h64-oficina3`)

Lo pidió Carlos el 04/12: «A Pluma y Cuentas les queda mucho para ser
aplicaciones de oficina de 64 bits. También faltan las demás aplicaciones
que tenemos en 386.» Y su norma del 30/11: cada gama mejora a la anterior,
en servicios y en estética. En Hispa-386 había Presentaciones, Publicaciones,
Datos y Facturas en ensamblador (HVP, rama `apps-facturas-pluma`); en
Hispa-Pentium, ninguno de los cuatro. No había nada en C que portar: los
cuatro están escritos de nuevo, en C (musl), con la cara de la Oficina 64
(sección 38: la cinta, el claro y el oscuro, la letra a la escala, nada solo
por el color) y lo que se espera de un programa de hoy: **deshacer sin
límite, el guardado automático con recuperar tras un cierre, el PDF al
momento e imprimir por IPP**. Las letras, las de la oficina (las DejaVu) y
las TrueType que haya en `/sistema/letras`, `$HOME/Letras`,
`$HOME/.fonts` o `$OFI_LETRAS` (`o64_letras`): lo que añada la tanda de las
letras sale solo en las listas.

Las líneas para el menú Inicio (`ventanas/ventanas.c`, la tabla `progs`;
las pone el encargo del menú):

```c
	/* [Oficina 64, tanda 3] (programas/oficina64) */
	{ "Presentaciones (diapositivas)", "/PRESENTA" },
	{ "Publicaciones (carteles y folletos)", "/PUBLICA" },
	{ "Datos (base de datos)", "/DATOS" },
	{ "Facturas", "/FACTURAS" },
```

### Cómo está hecho el código

| Archivo (en `nucleo64/programas/oficina64/`) | Qué |
|---|---|
| `o64.c`, `o64.h` | lo común de los cuatro: las letras, la pila de deshacer sin límite (fotos del documento, hasta 256 MB entre todas), el guardado automático y la pregunta de recuperar (con `hoy.h`), escribir de una vez (a otro y renombrar), el cuadro de abrir y guardar, el PDF e imprimir |
| `lamina.c`, `lamina.h` | las láminas, el documento de Presentaciones y de Publicaciones: páginas con cuadros de texto, imágenes y formas (rectángulo, redondeado, elipse, triángulo, rombo, flecha, estrella, línea); el texto con sus párrafos, niveles (los «\t» del principio) y viñetas, la alineación de lado y de arriba abajo, las columnas, la letra que encoge si no cabe; los marcos enlazados; los temas y las disposiciones; pintarlo a cualquier escala (las imágenes, con la media de los puntos al achicar) y el PDF con las mismas medidas |
| `lamina_txt.c` | el formato propio, `.HPRE` y `.HPUB`: un ZIP con `lamina.txt` (una orden por línea, legible) y las imágenes tal cual; se lee sin fiarse (topes en todo) |
| `lamina_odp.c` | `.ODP` (OpenDocument 1.2), leer y escribir: el tamaño de la página maestra, los marcos de texto con sus estilos (letra, tamaño, color, negrita, cursiva, subrayado, alineación) y sus listas con niveles, las formas de `draw:custom-shape`, `draw:rect`, `draw:ellipse` y `draw:line`, las imágenes, el fondo (color o degradado), las notas y la transición |
| `lamina_pptx.c` | `.PPTX` (ECMA-376), leer y escribir: el tamaño, las diapositivas en su orden, `p:sp` (con los marcadores que toman la caja de su diseño o de su patrón), `p:pic`, `p:cxnSp`, los grupos con su transformación, el texto con `a:rPr`, `a:pPr` (nivel, alineación, viñetas), el relleno y el borde, el fondo, las notas y las transiciones; al escribir, un paquete mínimo y válido (patrón, diseño, tema y patrón de notas) |
| `lamina_ed.c`, `lamina_ed.h` | el editor de las láminas, el mismo para los dos: elegir (el marco grueso y los ocho tiradores), mover y estirar (con Mayús, las proporciones; las imágenes, siempre), que se pegue a los bordes y al centro de la página, a los márgenes, a las guías, a los pliegues y a los demás objetos (con una raya de trazos que lo enseña; con Ctrl, sin pegarse), las flechas, escribir (el cursor, elegir con el ratón, doble y triple clic, Mayús+flechas, Ctrl+flechas por palabras, Tab y Mayús+Tab para el nivel), cortar, copiar y pegar, Tab para ir de un objeto a otro sin ratón |
| `presenta.c` | PRESENTA |
| `publica.c` | PUBLICA |
| `datos.c`, `datos_motor.c`, `datos_csv.c`, `datos_informe.c`, `datos.h`, `datos_int.h` | DATOS |
| `facturas.c`, `facturas_libro.c`, `facturas_pdf.c`, `facturas.h` | FACTURAS |
| `hazoficina64.sh` | los hace: `musl` para la unidad (lo llama `hazventanas.sh`), `anfitrion` y `asan` para Linux |
| `pruebas_presenta.sh`, `pruebas_publica.sh`, `pruebas_datos.sh`, `pruebas_facturas.sh` | las pruebas en el anfitrión (abajo) |
| `muestras/presenta/` | `muestra.odp` y `muestra.pptx`, hechos con LibreOffice desde un `.fodp` escrito a mano (`haz_muestras.py`): no los ha hecho Presentaciones |
| `nucleo64/capturas_oficina64.sh` | los pantallazos de los cuatro en Hispa-64 de verdad (QEMU) |

Fuera de la carpeta: `comun/so.h`, `so_hispa64.c` y `so_anfitrion.c` llevan
`so_pantalla_completa` (el `HV_P_COMPLETA` de los juegos: el pase de
Presentaciones); y `comun/zip.c` escribe lo que se guarda tal cual (el
`mimetype` de los ODF) con su CRC y sus medidas delante, sin descriptor
detrás: **LibreOffice no abría el .ODP** («source file could not be
loaded») por eso; vale también para los .ODT de Pluma. `hazventanas.sh`
hace los cuatro (con `SIN_OFICINA=1`, no) e `imagen.sh` los deja en la
imagen del usuario.

Nada es código de otros: los formatos, escritos desde las normas (OASIS
ODF 1.2, ECMA-376); LibreOffice solo se ha usado para hacer las muestras y
para comprobar que abre lo que escriben Presentaciones (en las pruebas, si
está). SQLite (`terceros/sqlite`) es de dominio público; miniz, stb y las
DejaVu, las de siempre de la oficina.

### Presentaciones (PRESENTA)

- **Plantillas** (Archivo › Nueva): En blanco, Charla o conferencia,
  Asamblea de la asociación (orden del día, cuentas, actividades, propuestas,
  ruegos y preguntas), Álbum de fotos y Curso o taller; cada una con su tema.
- **Ocho temas** (Diseño › Tema): Papel, Pizarra, Mar, Arena, Bosque,
  Noche, Asociación y Contraste alto; cambian el fondo (color o degradado),
  las letras y los colores de los títulos y del texto, y la raya del acento.
  **Seis disposiciones**: Título, Título y contenido, Dos columnas, Solo el
  título, Imagen y texto, En blanco. Los cuadros vacíos dicen qué va en
  ellos («Haga doble clic para escribir el título»), solo al editar.
- Cuadros de texto con viñetas por niveles (•, –, ▪), la letra que encoge si
  no cabe; imágenes; ocho formas con su texto; relleno y borde con colores
  **por su nombre** (Azul marino, Verde claro...: el nombre manda, no el
  color); al frente y al fondo.
- **Las miniaturas** a la izquierda (la elegida con marco grueso y el número
  en negrita; las ocultas, rayadas y con «oculta»; las de transición, con
  ✶), que se arrastran para ordenarlas; **el clasificador** (todas en una
  rejilla, arrastrar para ordenar, doble clic para abrir); **las notas del
  orador** debajo.
- **Transiciones**: ninguna, fundido, deslizar, cortina y acercar (unos 0,45 s,
  suavizadas), una a una o «A todas».
- **El pase** (F5; Mayús+F5 desde la de ahora), a pantalla completa: →,
  Espacio, Intro o el clic, la siguiente; ←, la anterior; un número e Intro,
  esa; B, la pantalla en negro; Esc, salir; tras la última, «Fin del pase».
  **La vista del orador** (O, o Presentar › Vista del orador): la de ahora
  en grande, la siguiente, las notas en letra grande y el reloj con lo que
  lleva el pase. *Hispa-64 tiene hoy una sola pantalla* (VENTANAS no sabe
  de una segunda): la vista del orador va en la misma; cuando el compositor
  sepa de dos, irá en la otra.
- Abrir y guardar `.HPRE` (todo), `.ODP` y `.PPTX` (lo básico: lo de la
  lista de arriba); el PDF (una diapositiva por página, con un marcador por
  título) y **el PDF con notas** (A4, la diapositiva arriba y sus notas
  debajo); imprimir.
- Teclas (las de Pluma): Ctrl+U nueva, Ctrl+A abrir, Ctrl+G guardar, Ctrl+P
  imprimir, Ctrl+M diapositiva nueva, Ctrl+Z y Ctrl+Y, Ctrl+N, K y S,
  Ctrl+Q, T, D y J, Ctrl+Mayús+D duplicar, Re Pág y Av Pág, F1 la ayuda.
- Sin ventana: `PRESENTA --plantilla N SALIDA`, `--convierte ENTRADA SALIDA
  [--notas]` (entre .HPRE, .ODP, .PPTX y .PDF), `--vuelca ARCHIVO`,
  `--pinta ARCHIVO N SALIDA.ppm ANCHO`.

### Publicaciones (PUBLICA)

- **Plantillas**: Cartel A4 y A3, Panfleto A5 (en dos columnas), Díptico y
  Tríptico (A4 apaisado, el exterior y el interior; las rayas de doblar se
  ven y todo se pega a ellas), Tarjetas de visita (85 × 55 mm) y Página en
  blanco; el papel se cambia (A4, A5, A3, carta, tarjeta, postal).
- **Marcos de texto enlazados**: elegir el primero, Marcos › «Enlazar
  con...» y hacer clic en el siguiente, en la misma página o en otra; lo que
  no cabe en uno sigue en el otro, al escribir y al cambiar el tamaño. El
  que no tiene sitio para todo lleva un cuadrito con «+» abajo a la derecha;
  el que sigue en otro, un triángulo (formas, no colores). El interior del
  tríptico de la plantilla ya va en tres marcos enlazados.
- Marcos en una, dos o tres columnas; el interlineado; imágenes y formas.
- **Las guías**: los márgenes (punteados), las guías (Ver › Guía vertical u
  horizontal: se arrastran; sacadas de la página, se quitan) y los
  pliegues (de trazos largos); no salen impresas.
- El PDF (y las tarjetas: **diez en cada A4, con las marcas de corte**);
  imprimir; `.HPUB`.
- Sin ventana: `PUBLICA --plantilla N SALIDA`, `--convierte ENTRADA
  SALIDA.pdf`, `--vuelca`, `--pinta`.

### Datos (DATOS)

Datos es la base de datos de la oficina, para lo que en una asociación se
lleva en listas: los socios, las cuotas, el inventario, los préstamos. Por
debajo va SQLite (terceros/sqlite, de dominio público), y el archivo es una
base de SQLite de verdad (`.sqlite`, `.db`): la abre también cualquier
herramienta libre. Lo propio de Datos va en dos tablas escondidas:
`_hispa_campos` (el tipo de cada campo) y `_hispa_consultas` (las consultas
con nombre).

**No hay «Guardar».** La base se lee entera a la memoria y, tras cada
cambio, se escribe entera de una vez (a otro archivo, que luego se
renombra): un corte de luz deja la de antes o la de después, nunca una
rota; así valen las rutas de la oficina y no hacen falta los cerrojos de
fcntl. Si no se puede escribir, la barra de estado lo dice y se vuelve a
intentar al salir.

| Lo que hay | Cómo |
|---|---|
| Tablas | cinco tipos: Texto, Número (1.234,5), Fecha (4/12/2026; se guarda en ISO), Sí/No (una casilla con su marca y la palabra) y Moneda (12,50 €); cambiar la estructura con cuidado (añadir, el nombre, el tipo, quitar; lo que no se deshace, se pregunta) |
| La hoja de datos | una rejilla que se escribe como una hoja de cálculo; abajo, la fila «Nuevo» |
| El formulario | un registro a la vez: Anterior, Siguiente, Nuevo, Borrar, «Registro 3 de 12» |
| Las consultas | hasta tres filtros (igual, contiene, empieza por, mayor, menor, entre, vacío...) sin mirar mayúsculas ni tildes, y el orden en español (la ñ después de la n); se guardan con nombre |
| Los informes | en PDF: título, de qué es, las columnas a su medida, grupos con subtotal, el total, «Página 2 de 5»; vertical o apaisado; imprimir |
| El CSV | importar (UTF-8 o Latin-1; el separador y los tipos adivinados; «03001» sigue siendo texto) y exportar (con «;», la coma decimal y el «€», como lo abre la hoja de cálculo en España; o con «,») |
| Deshacer | sin límite, lo de los registros (cambiar, añadir, borrar) |

La celda elegida va con un marco grueso; su fila y su columna, en negrita y
con una raya; la tabla o la consulta elegida, en negrita, con una barra y su
icono. Sin ventana: `--ejemplo`, `--csv-a-base`, `--tablas`, `--consulta`,
`--guarda-consulta`, `--exporta`, `--informe`, `--pon`.

### Facturas (FACTURAS)

Pensado para España: un autónomo, una pequeña empresa o una asociación.

| Lo que hay | Cómo |
|---|---|
| El libro | un archivo `.FAC` por empresa: texto UTF-8 legible («clave=valor» por secciones); se escribe de una vez |
| La empresa | nombre, NIF, dirección, IBAN (con su control), forma de pago, retención de serie, pie legal y logotipo PNG o JPG |
| Clientes | NIF, NIE o CIF comprobado; si no cuadra, se avisa con el porqué (y se puede guardar igual); en la lista, «¡no cuadra!» con el trazo ondulado; recargo de equivalencia |
| Series y números | «2026-» y «R2026-» (rectificativas), y las que se hagan; el número lo pone el programa: solo se puede quitar la última (nunca un hueco); una fecha anterior a la última, avisada; «Comprobar» busca huecos, repetidos y fechas desordenadas |
| Las cuentas | en céntimos enteros, el medio céntimo hacia fuera; la base y la cuota por cada tipo (21, 10, 5, 4 y 0 % con el motivo de la exención), el recargo (5,2 / 1,4 / 0,62 / 0,5 %), la retención de IRPF y el total |
| Rectificativas | citan la original y su fecha, con el motivo; las líneas en negativo |
| Cobrada o pendiente | con la fecha de cobro; en la lista, la palabra y un círculo lleno o un aro |
| El PDF | A4: el logotipo, los dos con sus NIF, la tabla (varios renglones y páginas si hace falta), el desglose, el total, la forma de pago con el IBAN y el pie legal; al momento, «Factura 2026-0001.pdf» al lado del libro; imprimir |
| El libro de facturas emitidas | CSV con «;» y la coma decimal (fecha, número, rectifica a, cliente, NIF, base, IVA, recargo, IRPF, total, estado) |

Sin ventana: `--totales`, `--pdf`, `--csv`, `--comprueba`, `--nif`,
`--nueva`, `--rectifica`, `--quita`, `--vuelca`, `--muestra`. No lleva
VeriFactu ni TicketBAI.

### Cómo se ha probado

- **En el anfitrión** (Linux, ASan y UBSan; la batería los pasa como
  «[Oficina 64, tanda 3] ... en el anfitrión», los cuatro en la misma
  carpeta):
  - `pruebas_presenta.sh`: **13 bien y 0 mal**. Las cinco plantillas; el
    PDF (6 páginas, las viñetas leídas con pdftotext, qpdf --check) y con
    notas (A4, «Diapositiva 2 de 6»); .ODP y .PPTX de ida y vuelta (los
    mismos textos en las mismas diapositivas); las muestras de LibreOffice
    (.ODP y .PPTX: las dos diapositivas, la imagen, la elipse con su texto,
    la línea, la lista con su nivel, las notas, el fundido y la cortina);
    LibreOffice abre lo que escribe Presentaciones (.ODP y .PPTX, 6
    diapositivas); en la ventana, escribir en un cuadro con ñ, \ y @, una
    estrella añadida y movida (pegada al centro), el tema, deshacer y
    rehacer, Ctrl+G; el clasificador arrastrando; el pase (F5, → →, la
    vista del orador, «5 Intro», Esc); el guardado automático, un cierre de
    golpe y la recuperación; las capturas.
  - `pruebas_publica.sh`: **5 bien y 0 mal**. Las siete plantillas (el
    tríptico, con el texto repartido en sus marcos enlazados); el PDF (el
    cartel, las tarjetas: 10 en un A4, el tríptico); en la ventana, dos
    marcos, un texto largo en el primero, «Enlazar con...» y el final en el
    segundo, una guía nueva arrastrada, Ctrl+G; las capturas.
  - `pruebas_datos.sh`: **16 bien y 0 mal**; `pruebas_facturas.sh`: **14
    bien y 0 mal** (lo que prueban, en sus cabeceras).
- **Comparado con LibreOffice** (mirado a ojo): la misma presentación
  pintada por Presentaciones, por LibreOffice desde el .ODP y desde el
  .PPTX que escribe Presentaciones, y por Presentaciones desde el .PPTX y
  el .ODP que escribe LibreOffice: salen iguales (lo que cambia es el
  ajuste de la letra de LibreOffice).
- **En Hispa-64 de verdad** (QEMU, q35, UEFI, KVM, la tableta USB;
  `capturas_oficina64.sh`): los cuatro desde la orden `VENTANAS PROGRAMA=ARCHIVO`
  con los archivos en un disco FAT32 (la asamblea en .HPRE, la muestra .PPTX
  de LibreOffice, el cartel y el tríptico en .HPUB, la base de socios y el
  libro de facturas), en claro y en oscuro: **10 bien y 0 mal a 1280 × 800
  y otros 10 bien y 0 mal a 1920 × 1080**. Hechos con musl en el PC de Albinyana (los
  programas de `hazlos.sh`) y la imagen y los QEMU en el servidor, con
  `nice`: en el PC, la imagen hecha allí no pasaba de GRUB (sin ninguna
  línea del núcleo por el puerto serie; queda por mirar por qué) y se usó la
  del servidor con los programas del PC.
- **Lo que pesan** (musl, estáticos, sin símbolos): PRESENTA 770.984
  octetos, PUBLICA 761.320, DATOS 1.407.304 (con SQLite) y FACTURAS
  696.392: **3,6 MB más en la unidad** (cada uno lleva la biblioteca de la
  oficina y las DejaVu recortadas, como Pluma y Cuentas).

La batería entera, para el E14 o el PC de Albinyana (con KVM y un musl
hecho allí):

```
cd castel/nucleo64 && nice ./pruebas.sh
```

(las cuatro de esta tanda van dentro, como «[Oficina 64, tanda 3] ... en el
anfitrión»; solas: `programas/oficina64/pruebas_presenta.sh CARPETA`, y lo
mismo con `publica`, `datos` y `facturas`; los pantallazos:
`ANFITRION=CARPETA/bin ./capturas_oficina64.sh PROGRAMAS SALIDA [1920x1080]`).

Los pantallazos para Carlos, en
`/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Oficina64-3/` (`presenta/`,
`publica/`, `datos/`, `facturas/` del anfitrión, y `qemu/` de Hispa-64).

### Lo que falta

- Presentaciones: el texto con estilos dentro de un mismo cuadro (hoy, la
  letra, el tamaño y el color son de todo el cuadro); las tablas y los
  gráficos en las diapositivas; las animaciones de cada objeto (solo hay
  transiciones entre diapositivas); los vídeos y el sonido; girar objetos;
  los folletos (varias diapositivas por hoja); de .ODP y .PPTX no se leen
  los patrones con sus fondos e imágenes ni los temas de Office (los
  colores de `schemeClr` van con los de Office de siempre); la vista del
  orador en la otra pantalla, cuando VENTANAS sepa de dos.
- Publicaciones: el texto que rodea las imágenes; la división de palabras
  (el justificado en columnas estrechas deja huecos); las marcas de corte y
  el sangrado de los carteles; abrir los .PUB de Hispa-386 y los de
  Microsoft Publisher; una raya que enseñe la cadena de los marcos
  enlazados.
- Datos: lo suyo en su apartado (relaciones entre tablas, formularios con
  diseño propio, la vista previa del informe).
- Facturas: VeriFactu y TicketBAI, presupuestos y albaranes, mandarla por
  Correo 64, varias empresas en una ventana.
- Los cuatro: las letras nuevas de la tanda de las letras se ven en las
  listas, pero no se ha probado con ellas; en el anfitrión, la letra de la
  interfaz no crece con `OFI_VENTANA=1920x1080` (es de lo común: allí la
  escala sale de `so_pantalla`, que da 1024 × 700).

## 67. Hispa-64 0.16 (04/12/2026): el menú Inicio nuevo y la oficina de hoy, juntos

La 0.16 (de pruebas; rama `hispa64-0.16`, sobre la 0.15.4, 38501223) junta
tres ramas:

| Rama | Lo que trae | Sección |
|---|---|---|
| `h64-menu-inicio` | el menú Inicio nuevo (buscar, fijados, categorías, Reiniciar en el núcleo) | 65 |
| `h64-oficina2` | 100 letras libres (OFL: LETRAS.TAR y LETRAS2.TAR), Sinónimos, Pluma y Cuentas mejoradas; la partición EFI crece si no caben los programas | 60 a 64 |
| `h64-oficina3` | Presentaciones, Publicaciones, Datos y Facturas; `so_pantalla_completa`; el `mimetype` de los ODF con su CRC (LibreOffice abre los .ODP y los .ODT) | 66 |

Los choques, solo en este documento: las tres ramas habían empezado su
sección en la 60. La oficina 2.ª tanda se queda en la 60 a 64, el menú pasa
a la 65 y la tanda 3 a la 66 (con las referencias de `inicio.c`,
`pruebas_inicio64.sh` y `pruebas.sh` puestas al día). El código se juntó
solo (`hazventanas.sh`, `imagen.sh`, `pruebas.sh` los tocaban las tres en
sitios distintos).

### Lo nuevo de la 0.16

- **Menú Inicio**: en Oficina, además de Pluma y Cuentas, **Presentaciones**
  (la pantalla en su pie con las barras), **Publicaciones** (la hoja con el
  titular, la foto y dos columnas), **Datos** (el cilindro de tres
  rodajas) y **Facturas** (el tique con el borde de sierra y el «€»): dibujos
  vectoriales propios, del mismo trazo que los de Pluma y Cuentas, cada uno
  de su color y siempre con su nombre. Se encuentran también buscando:
  «diapositivas», «proyector», «carteles», «folletos», «boletines», «base de
  datos», «fichas», «IVA», «IRPF», «facturas», «presupuestos»...
- **Atajos de la oficina, los mismos en los seis** (la norma es la de
  Pluma, la de siempre de los programas en español):

| Atajo | Pluma | Cuentas | Presentaciones | Publicaciones | Datos | Facturas |
|---|---|---|---|---|---|---|
| Ctrl+N negrita | sí | sí | sí (escribiendo o con el cuadro elegido) | sí (ídem) | — | — |
| Ctrl+K cursiva | sí | sí | sí | sí | — | — |
| Ctrl+S subrayado | sí | sí | sí | sí | — | — (antes, guardar) |
| Ctrl+U nuevo | documento | libro | presentación | publicación | **registro** (antes Ctrl+N) | **factura, cliente o producto**, según la pestaña (antes Ctrl+N) |
| Ctrl+A abrir | sí | sí | sí | sí | **sí** (antes Ctrl+O) | **sí** (antes Ctrl+O) |
| Ctrl+G guardar | sí | sí | sí (Ctrl+Mayús+G: como) | sí (ídem) | la consulta (lo demás se guarda solo) | sí (Ctrl+Mayús+G: como) |
| Ctrl+P imprimir | sí | sí | sí | sí | el informe en PDF | la factura en PDF |
| Ctrl+B buscar | sí | sí | — | — | en el campo elegido | — |
| Ctrl+E todo | sí | sí | **todo el texto del cuadro** (también sin estar escribiendo) | ídem | — (exportar a CSV pasa a Ctrl+Mayús+E) | — |
| Ctrl+Z / Ctrl+Y | sí | sí | sí | sí | sí | sí |
| Ctrl+X, C, V | sí | sí | sí | sí | — | — |

  «—»: el programa no tiene esa orden, y la tecla no hace otra cosa. Lo
  propio de cada uno sigue igual (Ctrl+L reemplazar en Pluma y Cuentas,
  añadir línea en Facturas; Ctrl+M diapositiva nueva; Ctrl+T tabla nueva y
  Ctrl+F filtrar en Datos; Ctrl+Q, T, D y J para alinear). En Datos y
  Facturas el atajo se ve en el menú «☰» y en la ayuda de cada botón.
- **La imagen del navegador** (`haz-imagen-web.sh`): sin LETRAS2.TAR ni
  SINONIM.DAT (solo el juego básico de letras: Pluma, sin ellas, se queda
  con las básicas y sin Sinónimos).
- La versión, 0.16 (`hispa64.cas`, `sistema.cas` (uname), `imagen.sh`,
  `avisos_prueba.c`, `pruebas.sh`, `firma/pruebas13.sh`).

### Lo arreglado al juntarlas

- **Las pruebas con poca memoria**: las letras (LETRAS.TAR y LETRAS2.TAR),
  SINONIM.DAT y los cuatro programas nuevos son unos 33 MB más en la unidad
  en memoria. Por multiboot con 128 MB quedaban 28,8 MB libres y MMAPA,
  MLIBS y MCURL se quedaban sin memoria; por UEFI con 192 MB, lo mismo; y
  con 3 y 8 GB salía 0,1 GB menos de lo que miran las pruebas. Las pruebas
  del núcleo no usan la oficina: `pruebas.sh` no los pasa por multiboot y
  `imagen.sh ... prueba` no los pone (salvo con `OFICINA_HOY=1`: la etapa 8,
  que mira las letras). Las imágenes del usuario y las de `PROGS_DE` (el
  menú, las capturas) los llevan todos. Con 128 MB quedan 60,5 MB libres
  (la prueba pide 60 o más: no queda mucho margen para lo que venga).
- **El CD por UEFI, sin pantalla gráfica**: el GRUB de UEFI del CD (el de
  `grub-mkrescue`) no trae dentro los módulos de la pantalla (los del disco
  van en BOOTX64.EFI): «error: no suitable video mode found» y VENTANAS sin
  `/dev/fb0`. Pasaba igual con el CD de la 0.15.4 (QEMU con OVMF). El
  `grub.cfg` del CD pone `efi_gop` y `efi_uga` delante (no `all_video`: con
  `video_bochs` la pantalla no salía de 32 bits).
- `pruebas_accesorios.sh`: el Mapa de caracteres, cortando por el espacio
  (`cut -c` cuenta letras en los coreutils nuevos; de la rama
  `seg-hispa64-pruebas`).
- `ipp_prueba.py` (la impresora de mentira de las pruebas): el texto de
  cada cadena del PDF con el ToUnicode de su letra (`/F0 9 Tf`). Con
  Carlito en las celdas y DejaVu en la cabecera, juntar todos los mapas
  cambiaba unas letras por otras («cRUEBAcágina»): el PDF de Cuentas estaba
  bien (pdftotext lo lee entero).
- `pruebas.sh`: lo que cuenta la unidad (`N_UNIDAD`, sin los siete de la
  oficina), la EFI de la etapa 5 del tamaño que tenga, y la MAC de `usb-net`
  de QEMU 8 (40:54:…) o de QEMU 10 (52:54:…).
- De la rama `seg-hispa64-pruebas` (Claude 1): `pruebas13.sh` acepta
  «CN=SnakeOil» sin espacios (OpenSSL 3.5).

### Cómo se ha probado (04/12/2026)

- **En el servidor, con KVM** (`nice`): `pruebas_inicio64.sh`: **10 bien y
  0 mal** (el menú con la Oficina completa, buscar, fijar, plegar, Apagar y
  Reiniciar, a 1024 × 768, 1280 × 800, 1920 × 1080 y en oscuro);
  `capturas_letras.sh` (1280 × 800): **10 bien y 0 mal**;
  `capturas_oficina64.sh` (1280 × 800): **10 bien y 0 mal**;
  `pruebas_presenta.sh` en el anfitrión: **13 bien y 0 mal** (LibreOffice
  24.2 abre el .ODP y el .PPTX).
- **El CD de la 0.16** (OVMF, KVM, 2 procesadores, 2 GB) y **la memoria USB**
  (por USB, 4 procesadores): hasta el escritorio con «versión 0.16».
- **La imagen del navegador**: QEMU con TCG, q35, 256 MB y la línea de la
  web («escritorio sinpruebas»): 211 MB libres y el escritorio.
- **La batería entera, en el E14 (el juez: KVM, TSC invariante, QEMU 8.2)**,
  con 09c41759: **340 bien y 3 mal**, los tres del entorno y los mismos que
  con la 0.15.4 en el E14: el Mirador y el Reproductor del anfitrión sin
  `ffmpeg` (`haz_fotos.py`), y los volúmenes NTFS de prueba (`ntfs-3g` no
  monta como usuario: código 21).
- **La batería entera, en el PC de Albinyana** (QEMU 10.2, OVMF 2025.11,
  LibreOffice 26.2, a la vez que la batería de otra rama): **306 bien y
  31 mal**. Cuatro ya están arreglados en la rama (la EFI de la etapa 5, la
  MAC de `usb-net`, la impresora de mentira con dos letras y «CN=SnakeOil»:
  el PC tenía el código de antes). Los demás son del entorno:
  - **QEMU 10.2 con KVM en el WSL del PC no saca el puerto serie** al
    archivo (`-serial file:`) si nadie despierta su bucle principal: el
    sistema arranca y hace lo suyo (se ve en la pantalla; «info status»
    dice «suspended» en la prueba de S3), pero el archivo se queda en los
    113 octetos del principio de OVMF. Con una orden cualquiera por el
    monitor cada 5 s, sale todo (55 KB). Es lo de «la imagen hecha en el PC
    se queda en GRUB sin salida serie» de la tanda 3. Las pruebas con KVM
    que solo esperan al puerto serie (S3, la hora al suspender, la
    tormenta, lo instalado de la etapa 12...) salen con «124» allí; la
    misma imagen hecha en el PC, en el servidor con KVM: S3, la hora al
    suspender y la tormenta, bien.
  - Las tablas del ASUS por multiboot: con QEMU 10.2 no se encuentra la
    RSDP (en el servidor, con QEMU 8.2: «todo en orden»).
  - LibreOffice 26.2 del PC no abre nada sin pantalla («source file could
    not be loaded», también un .txt).
  - La frecuencia del TSC (0.15): necesita un TSC invariante (el E14); ni el
    servidor ni el PC lo dan.

## 68. La entrada de UEFI con tablas de páginas propias (05/12/2026, rama `h64-grub-pf`)

En el PC de Albinyana (WSL2, QEMU 10.2.1, OVMF 2025.11, `-enable-kvm -cpu
host`) el arranque por UEFI se caía «a veces» nada más empezar: «X64
Exception Type 0E (#PF)», RIP en ImageBase + 0xA9E de una imagen sin PDB,
CR2 = RBX = 0x0000380000000040, CR3 = 0x4000. En el E14 y en el servidor,
nunca. **No era del entorno ni de cómo se hace el BOOTX64.EFI: es de GRUB,
y le pasa a cualquier equipo** cuyo firmware toque, con los servicios de
arranque abiertos, un registro que esté por encima de lo más alto de su mapa
de memoria.

### La causa

- La imagen que falla no es GRUB (su entrada está en + 0x1000; la de esta,
  en + 0xCE3): es **CpuIo2Dxe de OVMF**, y la instrucción, un `MmioRead32`.
- CR2 es un registro del **xHCI**: `info pci` da su BAR de 64 bits en
  **0x380000000000** (OVMF 2025 pone la ventana de PCI de 64 bits en el
  último octavo del espacio físico: con los 46 bits del Xeon del PC, ahí);
  + 0x40 es USBCMD (CAPLENGTH = 0x40).
- **CR3 = 0x4000 no es del firmware** (el suyo, antes de lanzar GRUB:
  0x3FC01000). Lo pone GRUB: en x86_64-efi, su «relocator»
  (`grub_cpu_relocator_preamble`, `grub-core/lib/i386/relocator_common_c.c`)
  empieza por `mov cr3` a **unas tablas suyas**, la identidad con páginas de
  2 MB solo hasta `find_max_size()`: 4 GB o lo más alto del mapa de memoria.
  Con la entrada de UEFI de 64 bits de multiboot2 (las etiquetas 7 y 9,
  sección 35) GRUB salta al núcleo así, **con sus tablas y con los servicios
  de arranque abiertos**.
- Con esas tablas, el firmware sigue trabajando: al cerrar los servicios
  (`ExitBootServices`) avisa a XhciDxe, que para el controlador
  (`XhcExitBootService` → `XhcHaltHC`: lee USBCMD) → **#PF** dentro del
  firmware, que se queda ahí. Y no solo al cerrar: con una espera de un
  segundo delante de `ExitBootServices` (núcleo de prueba, con una «A» antes
  y una «B» después por el puerto serie) el fallo sale **entre la A y la B**,
  en un aviso de reloj del firmware: CR2 = BAR + 0x440 (el estado de los
  puertos, que UsbBusDxe mira cada segundo) o BAR + 0x44 (USBSTS, con un
  teclado USB).
- Por qué «a veces» y por qué solo en el PC: **con el xHCI, siempre (6 de
  6); sin él, nunca (0 de 6)**. Y en el servidor (AMD EPYC, 40 bits) y con
  TCG (`qemu64`, que es «de AMD») QEMU añade al mapa lo reservado de debajo
  de 1 TB (0xFD00000000 - 0xFFFFFFFFFF), las tablas de GRUB llegan hasta ahí
  y cubren la BAR (0xC000000000) **de chiripa**. La misma imagen, en el
  servidor (QEMU 8.2, OVMF 2024.02, TCG) con `-cpu
  qemu64,vendor=GenuineIntel`: el mismo «#PF», CR2 = 0x800000040, CR3 =
  0x4000.

En un equipo de verdad es lo mismo: un firmware con «Above 4G decoding» y un
controlador (USB, NVMe, red) con la BAR por encima de la RAM, que lo toque al
cerrar los servicios o en un tic. Reintentar el arranque en la batería no
vale: no es azar, es fijo con ese aparato, y taparía un fallo que vería el
usuario.

### El arreglo: `C_efi_tab` (`ccastel.py`, el trozo `hispa64_efi2`)

Quitar la etiqueta 7 no se puede (sección 35: sin ella GRUB 2.12 pide memoria
con los servicios ya cerrados). Lo que hace ahora la entrada `C_efi64`, antes
de llamar a `GetMemoryMap`:

1. `cli` como primera instrucción (hasta que `RaiseTPL` vuelve).
2. `RaiseTPL(TPL_NOTIFY)`: mientras se hacen las tablas no corre ningún aviso
   de reloj del firmware.
3. Los bits físicos (CPUID 0x80000008; 47 como mucho, 36 como poco) y si hay
   páginas de 1 GB (CPUID 0x80000001, EDX bit 26); sin ellas, hasta 40 bits
   (como OVMF). Con 5 niveles (CR4.LA57) no se toca nada.
4. `AllocatePages` (EfiLoaderData: 129 páginas con 46 bits y páginas de 1 GB;
   1027 con 40 bits y de 2 MB) y **la identidad de todo el espacio físico**,
   como las tablas del firmware (DxeIpl de EDK II); `mov cr3`.
5. `RestoreTPL`: los avisos pendientes corren ya con las tablas nuevas. Y
   sigue como antes (`GetMemoryMap`, `ExitBootServices`, a 32 bits sin
   paginación: de esas tablas se sale enseguida, y su memoria queda libre).

Si `AllocatePages` falla, se sigue con las de GRUB, como hasta ahora. El
texto va en un trozo aparte (`hispa64_efi2`: `hispa64_efi` no cabía en los
2.900 octetos), con su `l64_arranque_efi2` en el compilador en Castel
(`gen64.cas` de 16 y de 32, `programa.cas`) y `apoyo64.cas` hecho otra vez
con `haz_apoyo.py`. Solo instrucciones que `ensambla.py` ya entiende.

**Lo que queda, y no es del núcleo**: las pocas instrucciones del trampolín
de GRUB entre su `mov cr3` y nuestro `cli` (y, si GRUB tuviera que mover el
núcleo o los módulos de sitio, esa copia, que hace con sus tablas y con las
interrupciones puestas: en OVMF no mueve nada). Cerrarlo del todo es de GRUB
(que no cambie de tablas con los servicios abiertos) o de un cargador de UEFI
propio que cargue el núcleo y cierre los servicios con las tablas del
firmware: queda apuntado como la solución de fondo.

### La segunda opinión (DeepSeek, de abogado del diablo)

- «Las pruebas no separan el disparador (¿`ExitBootServices` o un aviso de
  reloj?) y el arreglo cambia CR3, el nivel y la memoria a la vez»:
  **aceptado**; de ahí el núcleo de prueba con las marcas A y B (arriba): son
  los dos, y por eso el `cli` y `RaiseTPL` van antes que los CPUID (en una
  máquina virtual anidada cada CPUID son decenas de microsegundos).
- Sin guardas para LA57 ni para unos bits físicos absurdos: **aceptado**
  (puestas).
- «Rompe la ABI (RBX, RBP, RSI, RDI, R15)»: no; a GRUB no se vuelve, y el
  firmware guarda los suyos. «El MMIO debería ir sin caché»: lo deciden los
  MTRR, como en las tablas del firmware y en las de GRUB. «Sin NX, sin el
  bit C de SEV, PCID y páginas globales»: son tablas de unos milisegundos,
  identidad sobre identidad, y con SEV o TDX ya habrían fallado las de GRUB.
  «Por encima de 2^47 no se mapea»: con 4 niveles el firmware tampoco.
- Reintentar en la batería: tampoco le parece aceptable.

### Las pruebas

- En el PC (QEMU 10.2.1, OVMF 2025.11, KVM anidado), la imagen de la
  auditoría con el núcleo de la rama: con xHCI, tableta y teclado, **30 de
  30** (antes, 0 de 6); sin páginas de 1 GB (`-cpu host,-pdpe1gb`, la BAR en
  0xE000000000), **10 de 10** (antes, 0 de 3); con 4 GB y 4 procesadores, sin
  xHCI y con TCG «de Intel» (de 2 MB y de 1 GB), bien.
- En el servidor (QEMU 8.2, OVMF 2024.02, TCG, `nice`): con `-cpu
  qemu64,vendor=GenuineIntel`, sin el arreglo «#PF» y con él «todo en
  orden», de 2 MB y de 1 GB; con `qemu64` a secas, como siempre.
- `pruebas.sh`: dos pruebas nuevas tras la del USB por UEFI («[0.16.1] por
  UEFI con un procesador "de Intel"...», con páginas de 2 MB y de 1 GB): sin
  «X64 Exception», sin lo reservado de AMD en el mapa, el xHCI por encima de
  4 GB y «todo en orden». Fallan con el núcleo de antes si el BOOTX64.EFI es
  de GRUB 2.14; con el de GRUB 2.12 (el E14, el servidor) pasan con los dos
  núcleos (sección 69).
- `SOLO=castel64` (en el PC): CASTEL32 saca el mismo ensamblador que
  `ccastel.py` con Hispa-64 (el trozo nuevo incluido); `ensambla.py` da los
  mismos octetos que NASM con `C_efi_tab`.

Aparte, y sin tocar: en el PC, QEMU 10.2 no vuelca `-serial file:` si nadie
despierta su bucle principal (el «latido» de `qemu-latido.sh`, sección 67).
Eso sí es del entorno y no tiene que ver con este fallo.

## 69. Hispa-64 0.16.1 (05/12/2026): el arranque por UEFI con un controlador por encima de la memoria

La 0.16.1 (de pruebas; rama `hispa64-0.16.1`, sobre la 0.16 publicada,
6c41bdd8) es una versión de corrección. Junta:

| De dónde | Lo que trae | Sección |
|---|---|---|
| `h64-grub-pf` (88a5d25c) | la entrada de UEFI de 64 bits pone sus tablas de páginas (`C_efi_tab`) antes de cerrar los servicios de arranque: se acaba el «X64 Exception 0E» del firmware con un xHCI (o NVMe, o red) por encima de la memoria; dos pruebas nuevas en `pruebas.sh` | 68 |
| `seg-hispa64-pruebas` (f93e16ae y 5cd14cf0) | `qemu-latido.sh`, delante en el PATH de `pruebas.sh` (abajo) | — |

De `seg-hispa64-pruebas` lo demás ya estaba en la 0.16 (144d1453, 494ffc7d y
el arreglo de la MAC de `usb-net`, 0e9bc974, que es el d719d0f4 de la 0.16).
La versión, 0.16.1 donde se puso la 0.16 (`hispa64.cas`, el `uname` de
`sistema.cas`, `imagen.sh`, `avisos_prueba.c`, `pruebas.sh`,
`firma/pruebas13.sh`; fuera del repositorio, `haz-imagen-web.sh`).

### `qemu-latido.sh`

`pruebas.sh` pone en `$T/bin` un enlace `qemu-system-x86_64` a
`qemu-latido.sh` y lo pone delante en el PATH. El guion busca el QEMU de
verdad, le añade un segundo monitor por un socket y deja un «latido» que le
pregunta `info status` cada 5 s, y se cambia (`exec`) por QEMU: el mismo PID,
así que `timeout`, `kill` y `pgrep` siguen igual. Es por el PC de Albinyana:
QEMU 10.2 con KVM en el WSL no vuelca `-serial file:` si nadie despierta su
bucle principal. Sin `socat`, o con `QEMU_LATIDO=0`, es un `exec` directo
(en el E14 no hay `socat`: allí no cambia nada). Ninguna prueba usa
`-daemonize` (que le cambiaría el PID).

### Lo que se vio al probarla: el fallo es de GRUB 2.14, no de GRUB 2.12

La sección 68 dice que las dos pruebas nuevas «fallan con el núcleo de antes
en cualquier equipo». **No es así**: depende del GRUB que hace el
BOOTX64.EFI. En el servidor (QEMU 8.2, OVMF 2024.02, TCG, 512 MB, xHCI y
tableta, `-cpu qemu64,vendor=GenuineIntel`):

| Imagen | GRUB | Núcleo | Resultado |
|---|---|---|---|
| la del PC (Ubuntu 26.04) | 2.14-2ubuntu1 | 0.16 | «X64 Exception Type - 0E», CR3 = 0x4000 |
| la del PC, con el núcleo cambiado | 2.14-2ubuntu1 | 0.16.1 | «todo en orden» (de 2 MB y de 1 GB) |
| la publicada de la 0.16 (hecha en el servidor) | 2.12-1ubuntu7.3 | 0.16 | «todo en orden» y el escritorio |
| la de la 0.16.1 | 2.12-1ubuntu7.3 | 0.16.1 | «todo en orden» y el escritorio |

Es decir: **las imágenes publicadas de la 0.16 (GRUB 2.12) no tenían el
fallo en QEMU**; lo tiene quien haga la imagen con GRUB 2.14 (el PC, y las
distribuciones nuevas), y en un equipo de verdad puede depender también del
firmware. El arreglo es igual de necesario (no depender de las tablas que
deje el cargador), pero en el E14 y en el servidor (GRUB 2.12) **las dos
pruebas nuevas pasan también con el núcleo de antes**: allí no separan el
núcleo arreglado del viejo. Las que sí lo separan son las del PC (GRUB 2.14).
Queda apuntado: una prueba que lo separe en cualquier equipo necesita un
BOOTX64.EFI de GRUB 2.14 guardado aparte, o que el núcleo diga por el puerto
serie si ha puesto sus tablas.

### La segunda opinión (DeepSeek, de abogado del diablo)

Sobre `C_efi_tab`, `qemu-latido.sh` y la decisión de publicarla:

- «La prueba puede pasar sin reproducir el #PF»: **cierto** con GRUB 2.12
  (arriba); por eso la comprobación de la imagen del PC con el núcleo nuevo.
- «El `sti` tras `RaiseTPL` reabre el hueco»: no; con el nivel en
  TPL_NOTIFY el firmware no lanza los avisos de reloj (son los que tocan el
  xHCI), y el `sti` deja las interrupciones como las tenía GRUB. Una
  interrupción no cambia RAX.
- «Falta `cld`»: ya está, en la primera línea de `C_efi64`.
- La ABI, LA57, el tope de 1 TB sin páginas de 1 GB, la caché del MMIO, los
  demás procesadores (que siguen en el firmware con sus tablas): como en la
  sección 68.
- «El latido, solo cuando haga falta»: sin `socat` no hace nada, y con
  `QEMU_LATIDO=0` se quita; se queda como lo dejó Claude 1.
- «Sin probar en un equipo de verdad»: cierto; la 0.16.1 sale de pruebas.

### Cómo se ha probado

- **El CD de publicación por UEFI** (OVMF 2024.02 del servidor, q35, xHCI y
  tableta): con TCG y `-cpu qemu64,vendor=GenuineIntel`, la BAR del xHCI en
  0x800000000, hasta el escritorio con «versión 0.16.1»; con KVM y `-cpu
  host`, igual (la BAR en 0xC000000000).
- **La imagen del navegador**: QEMU con TCG, q35, 256 MB, por la BIOS: 211 MB
  libres y el escritorio con «versión 0.16.1».
- **La batería entera, en el E14** (el juez: KVM, TSC invariante, QEMU 8.2,
  sin `socat`), con d6d388e8: **342 bien y 3 mal** (las 340 de la 0.16 y
  las dos nuevas de la sección 68). Los tres MAL son del entorno y los mismos
  que con la 0.16 y la 0.15.4 en el E14: el Mirador y el Reproductor del
  anfitrión sin `ffmpeg` (`haz_fotos.py`: «No such file or directory:
  'ffmpeg'»), lo mismo en Hispa-64 (`haz_fotos.py falla`), y los volúmenes
  NTFS de prueba (`hazntfs64.py`: `ntfs-3g` no monta como usuario).
- **La imagen del PC (GRUB 2.14) con el núcleo de la 0.16.1**, en el
  servidor: «todo en orden» con páginas de 2 MB y de 1 GB; con el de la
  0.16, «X64 Exception 0E» (la tabla de arriba).

## 70. Hispa-64 0.16.2 (06/12/2026): la oficina ante archivos hostiles, Facturas con la numeración legal y el pegamento de ACPICA

La 0.16.2 (de pruebas; rama `hispa64-0.16.2`, sobre la 0.16.1 publicada,
6a86dff8) junta dos ramas de la auditoría de Claude 1:

| De dónde | Lo que trae |
|---|---|
| `seg-hispa64-pruebas` (939ec342) | el montón del núcleo de ACPI (`base.c`): sin sitio, la ronda vuelve al principio (antes podía dar dos veces la misma memoria); el cerrojo `m_pol` de `acpica64.cas` (`al_día`, la política y `avisos_11a`, del hilo «acpi» y de `lee_ya` a la vez: el brillo dos pasos, el apagado pedido dos veces); el aviso con más de 128 zonas de memoria física; sin HPET ni reloj de ACPI (`acpi=off`), el TSC medido con el canal 2 del 8254 desde el principio; la prueba del I2C-HID del ASUS sin contar un número fijo de tablas |
| `seg-oficina64` (b63b023c) | Datos sin desbordes con CSV (Latin-1) y SQLite de fuera, el CSV con comillas sin cerrar (no se importa y se dice la fila), los CSV exportados sin fórmulas (= + - @ con apóstrofo); `o64_escribe` ya no borra el original antes de renombrar (temporal por proceso; si falla, se queda la copia); Presenta saneada al leer .HPRE, .ODP y .PPTX y «Guardar» de un .ODP o .PPTX a un .HPRE al lado; **Facturas con la numeración legal** (RD 1619/2012, art. 6): borrador y emitida, el número al emitir (sin huecos), lo emitido no se cambia (rectificativa en serie R), la fecha de expedición la de hoy, la de la operación aparte, el formato «HISPA-FACTURAS 2» y el CSV del libro con «Fecha de la operación» |

El commit de «v1 con números repetidos» que podía llegar después de
b63b023c no estaba al fusionar (se miró justo antes): no entra.

La versión, 0.16.2 en los mismos sitios que la 0.16.1 (`hispa64.cas`, el
`uname` de `sistema.cas`, `imagen.sh`, `avisos_prueba.c`, `pruebas.sh`,
`firma/pruebas13.sh`; fuera del repositorio, `haz-imagen-web.sh`).

**Secure Boot: la imagen firmada se hace con GRUB 2.12; con GRUB 2.14 la
imagen firmada no arranca en lockdown (en estudio).** Por eso las imágenes
de la 0.16.2 se hacen en el servidor (GRUB 2.12-1ubuntu7.3, el mismo que el
E14) y no en el PC de Albinyana (GRUB 2.14), donde la etapa 13 da los dos
MAL que Claude 1 ya veía antes de esta versión.

### Cómo se ha probado

- **La oficina en el anfitrión** (ASan y UBSan): `pruebas_facturas.sh` 22
  bien, `pruebas_datos.sh` 18 bien, `pruebas_presenta.sh` 14 bien,
  `pruebas_publica.sh` 5 bien; ninguna mal.
- **El CD de publicación por UEFI** (OVMF 2024.02 del servidor, q35, TCG,
  `-cpu qemu64,vendor=GenuineIntel`, xHCI y tableta): GRUB 2.12, la BAR del
  xHCI en 0x800000000, hasta el escritorio con «versión 0.16.2».
- **La imagen del navegador**: QEMU con TCG, q35, 256 MB, por la BIOS: 210,9
  MB libres y el escritorio con «versión 0.16.2».
- **La batería entera, en el E14** (el juez: KVM, QEMU 8.2, GRUB 2.12), con
  72fbbc4d: **342 bien y 4 mal**. Son las 342 de la 0.16.1, todas bien
  (entre ellas la etapa 13 entera: Secure Boot con la imagen firmada por
  GRUB 2.12, lo cambiado rechazado, lo instalado arrancando solo con Secure
  Boot), los mismos 3 MAL del entorno del E14 (el Mirador y el Reproductor
  sin `ffmpeg`, `haz_fotos.py` en Hispa-64, y los volúmenes NTFS sin
  `ntfs-3g` de usuario) y uno de la prueba nueva de d17b0ae0, «sin ACPI»:
  arranca entero (código 85, «todo en orden»), pero el QEMU 8.2 del E14 deja
  el HPET con `acpi=off` (y con `hpet=off`, el reloj de ACPI; se probó a
  mano), y la prueba pedía «Reloj: ninguno», que solo da QEMU 10. Arreglado
  en la prueba (8ce87e70): con un QEMU que deja un reloj, se comprueba que
  arranca y se dice; el caso sin relojes sigue comprobándose con QEMU 10.
  Con eso, en el E14: 343 bien y los 3 del entorno.

## 71. El «#PF» del «boot» de GRUB 2.14 con el firmware de Secure Boot (06/12/2026, rama `h64-grub214-secboot`)

### Lo que pasaba

Con la imagen hecha en el PC de Albinyana (GRUB 2.14-2ubuntu2.1) y el OVMF
de Secure Boot (`OVMF_CODE_4M.secboot.fd`, OVMF 2025.11), al hacer «boot»
del núcleo por multiboot2:

```
!!!! X64 Exception Type - 0E(#PF - Page-Fault)  CPU Apic ID - 00000000 !!!!
ExceptionData - 0000000000000003  I:0 R:0 U:0 W:1 P:1 PK:0 SS:0 SGX:0
RIP  - 0000000017E21318 ...   CR2 - 0000000017E1E8EA, CR3 - 000000001BC01000
```

Una escritura en una página presente de solo leer. Igual con Secure Boot
encendido (la etapa 13: dos pruebas mal) que con ese mismo firmware sin
claves; con el OVMF de siempre (`OVMF_CODE_4M.fd`) y con GRUB 2.12, no.

### La causa (comprobada en el PC)

No es del núcleo: **el fallo salta dentro de GRUB, antes de que el núcleo
ejecute nada** (CR3 es todavía el del firmware, no el de `C_efi_tab`).

- El GRUB 2.14 de Ubuntu lleva los parches «nx» de Canonical: carga cada
  sección de un módulo en páginas aparte y, si el firmware tiene
  `EFI_MEMORY_ATTRIBUTE_PROTOCOL`, les pone permisos: el código (`.text`), de
  solo leer y ejecutar. En el volcado de `info mem` de QEMU en el momento del
  fallo se ve la memoria de GRUB a trozos alternos `-r-` y `-rw`; la página
  de CR2 (0x17E1E000-0x17E23000), `-r-`.
- El OVMF «secboot» da ese protocolo, con o sin Secure Boot; con el OVMF de
  siempre GRUB no llega a poner permisos (arranca). Por eso depende del
  firmware y no de las claves.
- En CR2 está el trampolín de `relocator.mod`: en 0x17E1E8D7,
  `48 83 E4 F0 48 B8 ...` (`and rsp,-16; movabs rax,...`), que es
  `grub_relocator64_efi_start` (0x8D7 dentro del `.text` del módulo); CR2 =
  0x8EA = `grub_relocator64_rax`, el inmediato de un `movabs`. GRUB guarda en
  el `.text` de `relocator.mod` las variables del trampolín con el que
  «boot» salta a un núcleo de multiboot o multiboot2
  (`grub_relocator64_rax`, `_rbx`, `_rcx`, `_rdx`, `_rip`, `_rsi`; y las de
  32 bits), y las rellena **en el sitio** antes de copiar el trampolín
  (`grub_relocator64_efi_boot`). La primera, `rax`: «#PF». RIP (0x17E21318)
  es 0x3318 del `.text` del módulo: `grub_relocator64_efi_boot`+0x7A, un
  `movabs %rax, grub_relocator64_rax` (visto con `objdump -dr`). No cambia
  aunque cambie la dirección de la imagen de GRUB porque es la de sus
  módulos, que van en otra reserva.
- Tres pruebas con la misma imagen y el mismo núcleo, en el firmware secboot
  sin claves: tal cual, «#PF»; con
  `-fw_cfg name=opt/org.tianocore/UninstallMemAttrProtocol,string=y` (el
  firmware sin el protocolo), arranca; con el `.text` de `relocator.mod`
  marcado de escritura, arranca.

Es un fallo de GRUB (de los parches «nx»: nadie arranca Linux por multiboot),
y le pasará igual a cualquier núcleo de multiboot2, **también en un equipo
de verdad** cuyo firmware tenga el protocolo (esto, deducido: no se ha
probado en ninguno), con Secure Boot o sin él, si la imagen se hizo con GRUB 2.14. Las imágenes
publicadas se hacen en el servidor con GRUB 2.12, que no pone permisos: por
eso no se había visto.

### El arreglo: `grubmods.py`

No se puede arreglar en el núcleo (no llega a ejecutarse); se arregla en
**cómo hacemos el GRUB**. `nucleo64/grubmods.py CARPETA` hace una carpeta de
módulos de x86_64-efi (enlaces a los de `/usr/lib/grub/x86_64-efi`) con una
copia de `relocator.mod` en la que la sección que tiene esas variables (la
de código en la que haya un símbolo `OBJECT` `grub_relocator*`) lleva además
la marca de escritura (`SHF_WRITE`): un octeto de la cabecera de secciones,
ni uno del código. GRUB 2.14 deja entonces esas páginas de leer, escribir y
ejecutar, como estaba toda la memoria en GRUB 2.12; GRUB 2.12 ni mira la
marca. Si un GRUB posterior trae las variables en una sección de datos, no
toca nada. La usan, con `grub-mkimage -d`:

- `imagen.sh` (el `BOOTX64.EFI` del disco) y `firma/firma.sh grub` (el
  firmado de la etapa 13);
- `programas/instalar/hazins.sh` (el `GRUBX64.EFI` que INSTALAR pone en el
  disco);
- el CD: el GRUB de UEFI de `grub-mkrescue` carga los módulos de
  `/boot/grub/x86_64-efi` del propio CD; `imagen.sh` pone ahí el
  `relocator.mod` arreglado (lo de su carpeta va encima de lo de
  `grub-mkrescue`).

Si no encuentra los módulos (otra distribución), todo sigue como antes, con
los del sistema. El arranque por la BIOS (i386-pc) no cambia: sin UEFI no
hay permisos.

### Lo instalado con Secure Boot y GRUB 2.14: `$cmdpath` vacío y `exit`

Quitado el «#PF», lo instalado desde la imagen firmada seguía sin arrancar
con GRUB 2.14 (con el 2.12, sí). Dos cosas de `firma/efi.cfg` (el
`\EFI\HISPA64\grub.cfg` firmado):

- El GRUB 2.14 de Ubuntu deja `$cmdpath` **vacío** (trae `$fw_path`; visto
  con un `grub.cfg` de prueba: `cmdpath=[] fw_path=[(hd0,gpt2)/EFI/BOOT]`).
  `efi.cfg` sacaba de `$cmdpath` el disco del arranque ([SB-1]): vacío, y
  «el sistema no está en el disco del arranque (; sale hd0,gpt3)». Ahora, de
  `$cmdpath`; si no, de `$fw_path`; si no, de `$root` (antes de `search` es
  la partición de la que el firmware cargó GRUB).
- Tras ese aviso hacía `exit`, que no está en nuestro GRUB («can't find
  command `exit'»), y **seguía adelante** leyendo `firmado.cfg` del otro
  disco: la guarda de [SB-1] no paraba nada (con ningún GRUB). Ahora
  `firmado.cfg` solo se lee dentro del `if`; si el disco no coincide o no se
  sabe, aviso y nada más.

### «No bootable option» en el PC: el latido

Y lo tercero, del entorno: con QEMU 10.2 y KVM en el WSL del PC, el firmware
no ve el NVMe más de la mitad de las veces («BdsDxe: No bootable option or
device was found»; con el mismo disco, 8 de 14 arranques, varios a la vez; sin KVM, ninguno de 3). Es
lo mismo de `qemu-latido.sh` (sección 69): con el latido, 6 de 6 bien.
`pruebas13.sh`, cuando va sola, lo pone delante en el PATH como hace
`pruebas.sh`.

### Las pruebas

- `firma/pruebas13.sh`, 6 b: con el firmware secboot **sin claves**, la
  imagen arranca hasta el intérprete sin «X64 Exception»; y `grubmods.py`
  deja `relocator.mod` bien, cambiando como mucho un octeto. Las dos de la
  etapa 13 que fallaban con GRUB 2.14 (la imagen firmada y lo instalado, con
  Secure Boot) pasan: en el PC, 9 bien y 0 mal.
- `pruebas.sh`, tras el CD por UEFI: el CD con el firmware secboot sin
  claves.

Con GRUB 2.12 todas pasaban ya (no pone permisos): quien las hace fallar si
se quita el arreglo es el GRUB 2.14 del PC de Albinyana.

## 72. Hispa-64 0.16.3 (06/12/2026): Secure Boot con GRUB 2.14 y el arreglo de seguridad de [SB-1]

La 0.16.3 (de pruebas; rama `hispa64-0.16.3`, sobre la 0.16.2 publicada,
2c6a10de) junta la rama `h64-grub214-secboot` de Fable (490480f6 y
3ae0fee9, hechos sobre la 0.16.1; aquí 4a8ee008 y 51369438). Lo que trae
está en la sección 71:

- `grubmods.py`: `relocator.mod` con la sección de las variables del
  trampolín marcada también de escritura, para que el GRUB 2.14 de Ubuntu con
  `EFI_MEMORY_ATTRIBUTE_PROTOCOL` no dé «#PF» en el «boot» de multiboot2.
- `firma/efi.cfg`: el disco del arranque sale de `$cmdpath`, de `$fw_path` o
  de `$root`; y **la guarda de [SB-1] ya no usa «exit»**.

### El arreglo de seguridad

La guarda de [SB-1] (lo instalado solo arranca el sistema del disco del que
ha arrancado el firmware) **no paraba nada con ningún GRUB**: tras el aviso
hacía `exit`, que no está en nuestro GRUB («can't find command `exit'»), y
`efi.cfg` seguía y leía `firmado.cfg` del otro disco. Con una memoria USB
con un FAT32 del mismo número de serie, se arrancaba lo de la memoria
(firmado, pero quizá una copia vieja). Ahora `firmado.cfg` solo se lee
dentro del `if`.

### La prueba del caso negativo (nueva: `firma/pruebas13.sh`, 7 b)

Dos NVMe con lo mismo instalado; en el del arranque (`bootindex=0`), el
FAT del sistema (gpt3) con otro número de serie (`mlabel -N`): `search` solo
lo encuentra en el otro disco.

- Con el `efi.cfg` de la 0.16.3: «Hispa-64: el sistema no está en el disco
  del arranque (hd0; sale hd1,gpt3): no se arranca.», y GRUB se queda en
  «Enter username:», sin cargar ningún núcleo.
- Con el `efi.cfg` de antes (el mismo texto, firmado con la misma clave):
  el mismo aviso, «error: can't find command `exit'.» y **el núcleo
  arranca** (y dice que el sistema «está en dos particiones»). Así se ve que
  la prueba coge el fallo. (Con el `efi.cfg` de antes, también con GRUB
  2.12 `$cmdpath` llegaba vacío a ese punto: «(; sale hd1,gpt3)».)

Lo de la prueba se deja como estaba (el número de serie y el `efi.cfg`)
antes de seguir con lo demás de la etapa 13.

### Las pruebas

| Dónde | GRUB | Resultado |
|---|---|---|
| E14, la batería entera | 2.12 | **345 bien, 3 mal**: los 3 del entorno de siempre (el Mirador y el Reproductor sin `ffmpeg`, `haz_fotos.py` en Hispa-64 y `hazntfs64.py` sin `ntfs-3g` de usuario). La 0.16.2: 343 y los mismos 3; las 2 de más, las de Fable (el CD y la imagen con el firmware secboot sin claves). Sin la 7 b (se copió antes) |
| Servidor, etapa 13 sola | 2.12 | **10 bien, 0 mal** (con la 7 b) |
| PC de Albinyana, etapa 13 sola, con el latido | 2.14 | **10 bien, 0 mal** (con la 7 b; Fable: 9 y 0) |
| Servidor, el CD de la publicación por UEFI (q35, procesador «Intel») | 2.12 | hasta el escritorio, «versión 0.16.3» |

Las imágenes publicadas se hacen en el servidor con GRUB 2.12, como
siempre (con `grubmods.py`: un octeto en la cabecera de `relocator.mod`,
que GRUB 2.12 no mira).

## 74. Hispa-64 0.16.4 (07/12/2026): los BAJOS de la auditoría (red, relojes, AF_UNIX) y la oficina

(La sección 73 es la de Hispa-Servidor, en su rama `hispa64-servidor`; aquí
se salta para no chocar al juntarlas.)

La 0.16.4 (de pruebas; rama `hispa64-0.16.4`, sobre la 0.16.3 publicada,
1ce77dea) junta dos ramas de la auditoría de Claude 1, las dos hechas sobre
1ce77dea:

| De dónde | Lo que trae |
|---|---|
| `seg-oficina64` (75559f28) | Presenta y Publica borran el PDF de imprimir al acabar, como Pluma (antes se quedaba en /tmp); Facturas con topes en las líneas (cantidad, precio, descuento e IVA: el producto se salía de 64 bits, y de 128) y en la base; un borrador con una línea fuera de ellos o con más de 8 tipos de IVA (la base del 9.º se sumaba al 8.º, con otro tipo) no se emite y se dice por qué |
| `seg-hispa64-bajos` (6107403b) | Red (`ip64.cas`): de fuera se tira lo que tiene origen 127/8, de 224 para arriba, 0 (salvo UDP, por DHCP) o la difusión de la subred; ni eco ni «inalcanzable» a la difusión de la subred ni a la multidifusión. Opciones de TCP (`tcp64.cas`) y de DHCP medidas antes de leerlas. `timerfd` con tope antes de multiplicar. Futex (`futex64.cas`): el tope de 10^6 s solo al plazo relativo, los absolutos ya no vencen en el acto, y `FUTEX_CLOCK_REALTIME` con la hora del sistema. `epoll_pwait` con `sigsetsize` distinto de 8: EINVAL, como Linux. `TERMO_MSR_LISTA` a cero lo no pedido (salían 124 octetos de la pila del núcleo). AF_UNIX (`unix64.cas`): tope global de lo guardado en las colas (la octava parte de la RAM). `sis.h`/`hijos.c` (EACCES y ETIMEDOUT) y la prueba de FUTEX_WAIT_BITSET con REALTIME, que se repite una vez si la hora se afina en medio |

La versión, 0.16.4 en los mismos sitios que la 0.16.3 (`hispa64.cas`, el
`uname` de `sistema.cas`, `imagen.sh`, `avisos_prueba.c`, `pruebas.sh`,
`firma/pruebas13.sh`; fuera del repositorio, `haz-imagen-web.sh`). Las
etiquetas «[0.16.3]» que Claude 1 puso a las pruebas nuevas de la red
(`pruebas.sh`, `opciones_ip.py`) pasan a «[0.16.4]», que es la versión en la
que salen.

### Cómo se ha probado

| Dónde | Qué | Resultado |
|---|---|---|
| PC de Albinyana (GRUB 2.14), Claude 1, sobre 6107403b | la batería entera | **348 bien, 0 mal** (con la etapa 13 entera) |
| PC de Albinyana (GRUB 2.14, QEMU sin pantalla, con nice), sobre la fusión (797d2216) | la batería entera | **348 bien, 0 mal** (2 h 50 min, a la vez que las baterías de Pentium) |
| Servidor, en el anfitrión (ASan y UBSan) | la oficina | `pruebas_facturas.sh` 23 bien (antes 22 y 1 mal: emitía la de 9 tipos), `pruebas_datos.sh` 18, `pruebas_presenta.sh` 14, `pruebas_publica.sh` 5; ninguna mal |
| Servidor (GRUB 2.12), sobre la fusión | la etapa 13 sola (`firma/pruebas13.sh`) | **10 bien, 0 mal** (con la 7 b, el caso negativo de [SB-1]) |
| Servidor, el CD de la publicación por UEFI (q35, TCG, `-cpu qemu64,vendor=GenuineIntel`, xHCI y tableta) | GRUB 2.12 | hasta el escritorio, «versión 0.16.4» (la BAR del xHCI en 0x800000000) |
| Servidor, la imagen del navegador por la BIOS (q35, TCG, 256 MB) | GRUB 2.12 | 210,9 MB libres y el escritorio con «versión 0.16.4» |

El E14 no se ha usado: está con el aguante de 2 semanas de Hispa-Servidor.
Las imágenes publicadas se hacen en el servidor con GRUB 2.12, como siempre.

## 75. La cámara: el vídeo isócrono del xHCI, el servicio CAMARAD y la Cámara (09/12/2026, rama `hispa64-camara`)

(Sobre la 0.16.4, 5749c9bf. De pruebas: sin publicar.) Encargo de Carlos del
09/12 («Vamos con todo»), después del estudio de SOMA
(`Estudios/SOMA-aprovechar.md`): la cámara web, que en Hispa no existía. El
primer paso (la lógica de las cámaras USB, `programas/camara/uvc.c`,
escrita por nosotros desde las normas) ya estaba (7309fa6c); aquí van los
pasos 2 y 3: el núcleo, el servicio y la aplicación. Como con SOMA en todo:
**su código no entra**. Lo nuestro está escrito, en Castel y con
interrupciones, según «eXtensible Host Controller Interface for USB» 1.2 y
«USB Device Class Definition for Video Devices» 1.5; de SOMA se ha mirado
cómo resuelve el envío isócrono (`xhci_proto.c`, que ellos han probado con
una cámara de verdad): los mismos campos del TRB; y una diferencia: en el
contexto del extremo pone las transacciones de más de la alta velocidad en
«Mult» y la ráfaga a 0, y aquí van en «Max Burst Size», como dice la norma
(6.2.3) y como hace Linux. Si la cámara del Asus no diera imagen con la
variante de 3 × 1.024, es lo primero que habría que mirar.

Decisiones de Carlos: grabar vídeo **solo en MJPEG** por ahora (ni H.264 ni
AAC: patentes); probar en el Asus GL553V desde una memoria USB; la voz, más
adelante.

### Las piezas

| Pieza | Dónde | Qué hace |
|---|---|---|
| El envío isócrono | `xhci64.cas` (`iso_abre`, `iso_empieza`, `iso_lee`, `iso_cierra`) | El flujo de vídeo: un extremo que se añade y se quita con el aparato ya configurado, y un anillo de TRB «Isoch» que da vueltas |
| El transporte y el permiso | `usbcam64.cas` (nuevo), las **llamadas 640 a 649** | Ver las cámaras (clase vídeo: 0E/01 y 0E/02), darle al servicio su descriptor y las peticiones de clase, y **encender**: solo el núcleo, y solo con el permiso del usuario |
| El servicio | `programas/camara/camarad.c` → `CAMARAD` | El trato con la cámara, juntar las tramas (`uvc.c`), darlas a los programas por un enchufe de Unix. Sin ser administrador |
| La pregunta y el aviso | `programas/ventanas/camara_v.c` (en `VENTANAS`) | «¿Dejar que «CAMARA» use la cámara?» y «Cámara encendida» en la barra |
| La aplicación | `programas/camara/camara.c` → `CAMARA` («Cámara», en Inicio › Multimedia) | Verse, hacer una foto (JPEG) y grabar vídeo (.AVI con MJPEG, `avi.c`) |

### El envío isócrono (`xhci64.cas`)

Hasta ahora el xHCI de Hispa-64 sabía de control, a granel y de interrupción.
El vídeo de las cámaras va por un extremo **isócrono**: un paquete cada
microtrama (125 µs), sin repetición ni parada; lo que no llega, se pierde.

- **El extremo se pone al encender, no al enumerar.** Las cámaras tienen su
  interfaz de flujo con una variante 0 sin extremos (no manda nada) y varias
  más con el mismo extremo isócrono, cada vez con más octetos por microtrama
  (la del Asus, hasta 3 × 1.024). `iso_abre` añade el extremo de la variante
  elegida con Configure Endpoint (solo su bandera de «añadir» y la de la
  ranura): el tipo «Isoch IN», sin reintentos (CErr 0), el intervalo
  (bInterval − 1; en velocidad plena, + 3), el paquete y la **ráfaga** (en
  alta velocidad, las transacciones de más por microtrama: los bits 11 y 12
  de wMaxPacketSize; en USB 3, bMaxBurst y Mult del compañero) y el «Max
  ESIT Payload». `iso_cierra` lo quita (Stop Endpoint y Configure Endpoint
  con «quitar») y suelta su memoria.
- **El anillo da vueltas.** Cada TRB «Isoch» es un intervalo (su TD), con su
  página (el ESIT cabe: hasta 3.072 octetos en alta velocidad; en USB 3,
  hasta 48 KB en páginas seguidas), «cuanto antes» (SIA), con ISP e IOC, y
  con TBC y TLBPC (xHCI 1.0). La recogida de sucesos (`iso_suceso`, en la
  interrupción) apunta en el sitio de cada uno lo que ha llegado; quien lee
  (`iso_lee`) se lleva los acabados en orden y los vuelve a poner. La
  ventana son 254 intervalos (32 ms a 8.000 por segundo).
- **Las interrupciones.** Los sucesos de siete de cada ocho TRB van sin
  interrupción (BEI): 1.000 por segundo en vez de 8.000. En el Panther Point
  de Intel (8086:1E31, el del MacBook Air de 2012) no se usa BEI (pierde
  interrupciones: Linux tampoco lo usa ahí). Sin MSI ni MSI-X («sinmsix
  sinmsi»), quien lee mira el anillo.
- **Lo que va mal.** Un intervalo con error, o los que la controladora se
  salta («Missed Service», anillo vacío o lleno), se dan por perdidos: al
  servicio le llega la marca 0xFFFF y tira la trama que estaba juntando. Un
  isócrono no se para nunca según la norma, pero por si una controladora lo
  para igual, o se pierden sucesos (el anillo de sucesos lleno) y los TRB
  en vuelo se quedan esperando con la ventana llena: `iso_repara` (desde
  quien lee, nunca desde la interrupción) mira el estado del extremo en el
  contexto de salida y si acaba alguno; si está parado o en «Error», o hay
  TRB en vuelo y no ha acabado ninguno en un cuarto de segundo, lo repone
  (Reset Endpoint o Stop Endpoint, lo que había en vuelo perdido, Set TR
  Dequeue Pointer) y sigue. Se prueba con `prueba=isotira` (300 sucesos del
  flujo tirados a propósito).
- **Al desenchufarla.** El extremo se para igual (Stop Endpoint vale sin
  aparato) antes de soltar su anillo y sus búferes: la ranura se
  deshabilita después, y hasta entonces la controladora podría seguir
  leyendo un anillo ya suelto.
- **Al suspender (S3).** Al volver, la controladora empieza de cero y las
  ranuras se reparten otra vez: un flujo de antes ya no vale, y una orden
  suya podría caer en la ranura de otro aparato. Así que la cámara se apaga
  **antes** de dormir (`Suspende64.s3_antes`, que pone `hispa64.cas`:
  `cam_al_dormir`); quien la usaba se entera («La cámara se ha apagado.») y
  la enciende otra vez si quiere: el permiso sigue siendo el suyo. Y por si
  acaso, ni `iso_lee` ni `iso_cierra` mandan nada a un extremo que la
  controladora ya no tiene apuntado como suyo.
  Y una precaución más, que no es solo de la cámara: al volver, los
  servicios se despiertan antes de que `usb_reanuda` reinicie las
  controladoras, y un aparato USB de antes aún no se ha dado por ido; lo que
  le pidieran entonces (el trato con la cámara, lo del Bluetooth) iba a una
  controladora sin reiniciar, con sus esperas de segundos y sus órdenes de
  reponer a ranuras que ya no son de nadie. Ahora, nada más volver y antes
  de dejar entrar interrupciones (`Suspende64.s3_pronto`), todos los
  aparatos USB de antes se dan por idos (`Usbvigia.usb_dormido`): quien les
  pida algo recibe el fallo enseguida, y el vigía los quita y los enumera
  otra vez al ver sus puertos, como siempre.

### Lo del núcleo: `usbcam64.cas` y las llamadas 640 a 649

Como el Bluetooth (sección 51): el núcleo solo lleva el transporte; lo demás,
un servicio. Pero con una diferencia que importa: **encender la cámara no se
le deja al servicio**. Encender es elegir la variante con el extremo (un
SET_INTERFACE) o leer del extremo a granel, y eso solo lo hace el núcleo, en
la llamada 644, y solo si el programa para el que se enciende tiene el
permiso del usuario. Al servicio se le dejan las peticiones de clase a las
dos interfaces de la cámara (la 643: el trato), que no la ponen a mandar.

| Llamada | Quién | Qué |
|---|---|---|
| 640 | CAMARAD (lanzado por el núcleo, uid 0; luego deja de serlo) | apuntarse como el servicio |
| 641, 642 | el servicio | lo que se sabe de la cámara; su descriptor de configuración entero (hasta 16 KB) |
| 643 | el servicio | una petición de clase (0x21 o 0xA1) a su interfaz de control o de flujo |
| 644 | el servicio | **encender** para un proceso: EACCES si no tiene el permiso |
| 645 | el servicio | lo que ha llegado: `[largo][paquete]...`; 0xFFFF: aquí se ha perdido algo |
| 646 | el servicio | apagar |
| 647 | el servicio | pedir el permiso para un proceso (espera la respuesta del usuario) |
| 648 | **solo el escritorio** (el `VENTANAS` que ha lanzado el núcleo; o, si no hay ninguno, uno del administrador arrancado desde la consola, que se presenta) | quién pide permiso; contestar sí o no; quitar el permiso (y la cámara se apaga); esperar novedades |
| 649 | cualquiera | cómo está: encendida o no, para qué programa, desde cuándo |

El permiso es de **un proceso** y dura lo que él. La cámara se apaga sola si
ese proceso acaba, si acaba el servicio, si se quita el permiso o si se
desenchufa (un hilo del núcleo, «cámara», lo mira cada 250 ms y vuelve a
lanzar CAMARAD si hace falta). Sin escritorio (la consola) no hay quien dé
el permiso: no se enciende, salvo con `camara=permitida` en la línea del
núcleo, que es solo para las pruebas (no vale con el sistema instalado, como
las demás opciones de prueba). `sincamara`: nada de esto.

Cada vez que se enciende y se apaga lo dice el núcleo («Cámara: ENCENDIDA
para «CAMARA» (pid)», «Cámara: APAGADA (...)» y cómo ha ido el flujo:
intervalos servidos, perdidos, veces repuesto). Para que eso llegue al
taller, **ARRANQUE.TXT se guarda ahora también al apagar** (`hispa64.cas`,
`en_marcha`): antes solo llevaba el arranque, y lo que pasaba luego en el
escritorio no quedaba en ningún sitio.

### El servicio: CAMARAD

Lo lanza el núcleo cuando hay una cámara. Se apunta, abre su enchufe
(`\0hispa-camara`) y **deja de ser administrador** (usuario 65534): quien
habla con la cámara, que es de fuera, no tiene con qué hacer daño si lo
engañan. Un programa a la vez. Lo que hace al pedirle encender:

1. pide al núcleo el permiso para el programa que lo pide (su pid, por
   SO_PEERCRED): **antes de decirle nada a la cámara**;
2. el trato («probe», lo que contesta la cámara, «commit»), con `uvc.c`;
3. elige el camino (la variante más estrecha que dé los octetos que pide la
   cámara, o el extremo a granel) y pide al núcleo que encienda;
4. un hilo recoge los paquetes, junta las tramas, comprueba que cada MJPEG
   empieza y acaba, le pone las tablas de Huffman (las cámaras no las mandan)
   y guarda la última; los programas se la llevan cuando quieren.

Con `--serie` (como lo lanza el núcleo) lo cuenta todo para el taller: lo
que ofrece la cámara (modos, caminos y **su descriptor en hexadecimal**), el
trato (lo pedido y lo contestado) y, cada 5 s, cómo va (tramas buenas y
rotas, paquetes vacíos, con la cabecera mal, con error).

### La intimidad: la pregunta y el aviso (`camara_v.c`, en VENTANAS)

- **La pregunta.** Cuando un programa pide la cámara, encima de todo:
  «¿Dejar que «CAMARA» use la cámara?», con «No» (lo de serie: Intro o Esc),
  «Sí, esta vez» (S) y «Sí, siempre a este programa» (su ruta se apunta en
  `~/.config/hispa/camara.txt`; la próxima vez no se pregunta, pero el aviso
  sale igual). En la pantalla de entrada, o a un programa de otro usuario:
  no, sin preguntar.
- **El aviso.** Mientras está encendida, en la barra: el dibujo de la cámara
  con su punto y «Cámara encendida» (la forma y la palabra, no solo el
  color). Al pulsarlo: quién la usa y «Apagar la cámara» (se le quita el
  permiso y el núcleo la apaga).

VENTANAS no da vueltas preguntando: un hilo suyo espera las novedades en el
núcleo (la 648) y lo despierta.

### La aplicación: Cámara (`camara.c`)

Con el estilo de hoy de la oficina. Al abrirse pide encender (y el sistema
pregunta); la imagen, a lo grande; arriba a la derecha, «● Cámara
encendida». «Hacer una foto» (Espacio): un JPEG en Imágenes, «Foto
AAAA-MM-DD HH.MM.SS.jpg» (el de la cámara tal cual; de una cámara sin MJPEG,
se hace). «Grabar vídeo» (G) y «Parar»: un `.avi` en Vídeos, con las
imágenes en JPEG (MJPG), su índice y el ritmo medido; sin sonido; hasta
1,9 GB. Mientras graba, «● Grabando 0:07». «Apagar la cámara» (A) y
«Encender la cámara» (Intro). «Espejo: sí» / «Espejo: no» (E): la imagen
de la ventana, volteada como en un espejo (lo de serie; más abajo, «El
espejo»). Al cerrar la ventana, la cámara se apaga. Tres hilos (desde la prueba Camara-1, abajo): el de la cámara
recoge las tramas y las reparte; el que guarda escribe la foto y el vídeo
(de una cola, sin cerrojos: el disco puede tardar); la ventana pinta y
atiende, y descomprime para verlas a lo que dé el equipo: en uno lento se
ven menos imágenes por segundo, pero el vídeo se graba con todas.

El `.avi` (`avi.c`, según el «AVI RIFF File Reference» de Microsoft): RIFF
«AVI », `hdrl` (avih y un flujo de vídeo, strh y strf con MJPG), `movi` con
un trozo `00dc` por imagen e `idx1`. Lo abren VLC, el reproductor de Windows
y ffmpeg.

### Cómo se ha probado

QEMU no trae una cámara USB emulada, pero sí `usb-redir` (el otro lado del
aparato, en un programa de fuera). `programas/camara/camara_falsa.py` es ese
otro lado: **una cámara de clase vídeo entera** (los descriptores de la de
`MCAMARA`, el trato, siete variantes isócronas y, con `--granel`, un extremo
a granel), que manda 24 imágenes MJPEG de verdad, sin tablas, a 8.000
paquetes por segundo, y apunta con su hora todo lo que le piden. Así se
prueba el camino entero (xHCI isócrono, núcleo, servicio, programa) y, desde
fuera, que la cámara solo manda cuando debe.

`castel/nucleo64/pruebas_camara64.sh` (en el PC de Albinyana, QEMU 10.2 con
KVM): **47 bien, 0 mal**.

| Dónde | Qué |
|---|---|
| Linux, ASan y UBSan | La lógica (`MCAMARA`: 51 comprobaciones; 600.000 entradas hostiles). El servicio con un núcleo de mentira (`camara_anfitrion.c`): 30 tramas **iguales octeto a octeto** que las de la cámara; con tramas malas (se tiran, las que se dan son buenas); a granel; sin permiso («no» y «nadie contesta»); apagada desde fuera; el vídeo sin comprimir (YUY2). El `.avi` y la foto, por dentro y con ffprobe y ffmpeg. La ventana, con su guion: verse, foto, grabar, parar, apagar; y con el vídeo sin comprimir (`--crudo`: la foto y el vídeo los hace ella en JPEG) |
| QEMU, la lógica | `MCAMARA` con musl dentro de Hispa-64, con 4 y con 1 procesador |
| QEMU, la cámara de mentira | 4 procesadores, con interrupciones: 60 tramas, apagar, un programa que acaba sin apagarla (la apaga el sistema) y otras 30: **93 tramas iguales, por su CRC-32, que las que salieron**. 1 procesador, sin interrupciones, por la variante de 800 octetos y con tramas malas (el bit de error; un paquete con error de transacción): se tiran las malas y las 60 que se dan son buenas. A granel: 40 tramas. Con 300 sucesos del flujo perdidos a propósito: se repone y siguen llegando. **Desenchufada con 20 tramas dadas** (por el monitor de QEMU): el núcleo la apaga, el programa se entera, y otra enchufada en caliente funciona con el mismo servicio. **Suspender (S3) con la cámara encendida** (por UEFI; lo despierta el monitor de QEMU): se apaga antes de dormir y, de vuelta, se enciende otra vez con el mismo permiso y da otras 10 tramas buenas. **Sin permiso: no se enciende**, y lo dice la propia cámara: ni el trato, ni una variante con vídeo, ni un paquete. `sincamara` |

`castel/nucleo64/capturas_camara64.sh` (Hispa-64 por UEFI, con el
escritorio): **5 bien, 0 mal**. La pregunta (y, mientras no se contesta, a
la cámara no le ha llegado nada y en la barra no hay aviso); con «S», se
enciende, se ve la imagen y sale el aviso en la barra; al cerrar la Cámara,
se apaga y el aviso se quita; con «N», no hay imagen, la Cámara dice «No se
ha dado permiso para usar la cámara.» y a la cámara no le llega ni el trato.
Lo que importa se mira en la pantalla, punto a punto (el borde rojo del
aviso en la barra; el fondo de «sin imagen» en la ventana), y en lo que
apunta la cámara de mentira: lo que escriben a la vez el núcleo y los
programas por la consola se mezcla letra a letra. Los pantallazos, en
`Pruebas/Pendientes/Capturas/Camara-64/`. Las dos pruebas van ya en la
batería (`pruebas.sh`).

Tres cosas del banco de pruebas, que no son de Hispa-64 y han costado un
rato: con `NUCLEO_DE=` el núcleo viene ya hecho y `HISPA64.SIM` tiene que
llevar su relleno hasta pasar de 1 MB (el de `imagen.sh`: sin él GRUB no
arranca por UEFI, sección 33; `capturas_camara64.sh` se lo pone); y el
firmware de QEMU (OVMF) con KVM dentro de otra máquina virtual, como en el
PC de las pruebas, se queda a ratos en su logotipo antes de cargar nada
(esa tarde, más de la mitad de las veces, con cámara y sin ella; sin KVM
no se ha visto): las capturas lo notan en 25 s, arrancan otra vez y, a la
cuarta, van sin KVM; y QEMU 10.2 acaba a veces con un fallo de segmento
suyo al cerrarlo con un aparato de `usb-redir` enchufado (lo apunta el
núcleo de Linux del PC): es al final, con la prueba ya hecha, y no cambia
nada.

La memoria del Asus, entera, como la va a usar Carlos (la primera entrada
del menú, el escritorio; Inicio › «cam»; la pregunta, «S»; la foto; diez
segundos de vídeo; cerrar; el botón de encendido), arrancada en QEMU con la
cámara de mentira: en la unidad CASA quedan `Imágenes/Foto ....jpg` y
`Vídeos/Vídeo ....avi` (ffprobe y ffmpeg los abren), y en la unidad PRUEBAS
`ARRANQUE.TXT` con todo lo de la cámara (lo que ofrece y su descriptor, la
pregunta y la respuesta, «ENCENDIDA», cómo fue el flujo, «APAGADA») hasta
«(al apagar)». El teclado español, en el Bloc de notas de esa misma
memoria: «ñ Ñ \ @ € ç ¿? áéíóú».

### El fallo de volver de suspender que encontró la cámara (no era suyo)

La prueba de suspender con la cámara encendida fallaba una de cada dos
veces con dos procesadores: al volver, después de «Suspender: el USB, otra
vez:», el equipo se reiniciaba sin decir nada. Primero se le echó la culpa
a QEMU (acaba a veces con un fallo de segmento, pero al cerrarlo) y luego a
un servicio que le pedía cosas al USB antes de tiempo; no era ninguna de
las dos. Parando QEMU en el reinicio (`-no-reboot -no-shutdown`) y mirando
dónde estaba cada procesador: el 0, en `Smp64.para_los_demás`, parado con
«un procesador no contesta al aviso de vaciar su TLB»; el 1, todavía en el
código del firmware. Lo que pasaba:

1. al suspender, los demás procesadores se paran; al volver, los enciende
   otra vez el hilo de suspender, **después** de los aparatos;
2. entre medias el procesador 0 ya reparte tiempo entre los hilos; un
   programa que suelta memoria (aquí, el servicio de la cámara y quien la
   usaba, nada más enterarse de que se había apagado) pide a los
   procesadores que tenían su espacio de direcciones que vacíen su TLB
   (`derriba_espacio`), y espera la respuesta **con las interrupciones
   quitadas**;
3. el que tenía que contestar está parado, y quien lo tiene que volver a
   encender es un hilo de ese mismo procesador 0, que ya no corre: a los
   10 s (del TSC) el núcleo se para a propósito y manda el NMI de las
   paradas a los demás, que siguen en el código del firmware, con su IDT:
   triple fallo, y el equipo se reinicia antes de que salga el mensaje.

No dependía de la cámara: cualquier programa de varios hilos que soltara
memoria en ese medio segundo (un navegador, por ejemplo) podía reiniciar el
equipo al abrir la tapa. Con un solo procesador no pasa (10 de 10).

El arreglo (`smp64.cas`, `suspende64.cas`): los procesadores parados para
dormir se apuntan (`Smp64.tlb_dormidos`, un bit cada uno) y ni `derriba` ni
`derriba_espacio` les avisan ni los esperan: vuelven con la TLB vacía (un
INIT y su CR3 otra vez), así que no hay nada que vaciarles. Se apuntan de
un tirón con pararlos, con las interrupciones quitadas (atendiendo
mientras lo que alguno pida vaciar aquí), y se borran al volver cada uno.
Con el arreglo, la misma prueba (suspender con la cámara encendida, dos
procesadores, sin KVM) pasada 14 veces seguidas: 14 bien (antes fallaba la
mitad); y la etapa 11 a de la batería (suspender con un teclado y una
tableta USB, 4 procesadores), pasada aparte con este núcleo: bien.

### Lo que ha salido en la batería

Con los cuatro programas nuevos (`CAMARA`, `CAMARAD`, `MCAMARA`, `MCAMSRV`)
la batería, que pasa todos los programas sueltos por multiboot (`-initrd`),
llegaba a 131 módulos del cargador, y el núcleo admitía 128
(`MAX_MÓDULOS`, `hispa64.cas`): los últimos se quedaban fuera de la unidad
en memoria, `libstdc++.so.6` entre ellos, y la etapa 12 (INSTALAR en el
NVMe vacío) lo notó: un programa de menos en `/boot/A/prog`. Ahora son 192
(256, los que admite la unidad, no puede ser: la tabla de sus nombres, con
256 octetos por línea, ya no cabría en un arreglo). En las imágenes no
pasaba: los programas pequeños van juntos en `HISPA64.PAQ`.

La batería entera (`pruebas.sh`) con el núcleo final, en el PC de Albinyana
(3 h, sin KVM): **398 bien y 2 mal**. Los dos son la prueba del corte de luz
de NTFS (sección 50), y no son de la cámara ni del núcleo: el corte cayó
justo entre cerrar un archivo y crear el siguiente, que es cuando el
volumen está limpio (al no quedar nada abierto para escribir se le quita la
marca de sucio), y la prueba lo espera sucio. Repetida sola dos veces con
el mismo núcleo: 10 bien y 0 mal las dos. Queda apuntado: esa prueba
debería dar por bueno el volumen limpio y entero.

### La primera prueba de verdad: Camara-1 en el ASUS GL553VD (10/12/2026)

Carlos la pasó de madrugada. **La cámara va**: el xHCI de verdad (8086:A12F)
da el ancho de banda al extremo isócrono a la primera, la cámara (13D3:5654,
UVC 1.00, 14 modos, variante 7: 3×1024 octetos por microtrama) acepta el
trato, se enciende su luz, se ve la imagen, la foto es buena, y en dos
minutos y medio encendida: 661 tramas, 0 rotas, 711.347 intervalos servidos
de 711.598 pedidos, 1 perdido. Pero: «En el vídeo hay un corte. En la
pantalla con grabación activa se congeló la grabación de vídeo. También por
segundos el ratón dejó de contestar mientras sí podía usar el teclado». Y
en ARRANQUE.TXT, cuatro cosas más. Una a una, con su causa:

**1. La cámara daba 7,5 imágenes por segundo, no 30.** No era nuestro: es
la exposición automática. Con poca luz (la foto de la prueba, de madrugada:
luz media 51 de 255, la décima parte de los puntos en negro), la cámara
alarga la exposición de cada imagen para que se vea más clara y da la
cuarta parte de las que dijo en el trato; los paquetes llegan bien (0 con
error) y medio vacíos (unos 530 octetos de 3.072: el ancho de banda sobra).
Es lo que hacen todas con el mando «Auto-Exposure Priority» de su terminal
de cámara a 1, que es como vienen [UVC 1.1, 4.2.2.1.3]. La del ASUS lo
tiene (sus `bmControls`: 0E: el modo, la prioridad y el tiempo de
exposición). Ahora:
- `uvc.c` lee del descriptor el terminal de la cámara y sus mandos;
- CAMARAD tiene una orden más, `CO_POCA_LUZ` (1, más clara: lo de serie; 0,
  más fluida: la prioridad a 0, el ritmo no baja y la imagen sale más
  oscura; 2, preguntar), y dice en el registro lo que hay al encender y,
  cada 5 s, las imágenes por segundo que llegan de verdad junto a las que
  dijo;
- la Cámara dice arriba, junto al nombre, las imágenes por segundo de
  verdad; si son menos del 70 % de las prometidas, abajo lo explica («Hay
  poca luz y la cámara va despacio...») y, si la cámara deja elegir, hay un
  botón, «Más fluida (L)» / «Más clara (L)». Lo elegido se guarda
  (`.config/camara.txt`) y la próxima vez se pone solo.
La cámara de mentira hace lo mismo con `--poca-luz` (y contesta a ese
mando), y `MCAMSRV luz` lo mide.

**2. El vídeo guardaba 3,4 imágenes por segundo de las 7,5 que llegaban, y
la ventana se quedaba parada.** Dos causas, una encima de otra:
- *La Cámara escribía el vídeo desde el hilo que recoge las tramas, y con
  el cerrojo que comparte con la ventana tomado.* Cada escritura lenta
  paraba las dos cosas: se perdían las tramas que llegaban mientras, y la
  ventana no pintaba ni atendía («se congeló», y los clics en sus botones
  no hacían nada: lo que desde fuera es «el ratón no contesta» mientras el
  teclado, con el menú Inicio, que es del escritorio, sí). Ahora son tres
  hilos: el de la cámara recoge y reparte; **el que guarda** saca de una
  cola (hasta 96 MB) y escribe, sin ningún cerrojo; la ventana pinta. Y el
  archivo se escribe a trozos de 1 MB (`setvbuf`), no trama a trama.
- *La casa de la memoria USB escribía a 200 KB/s.* La caché de bloques
  mandaba al disco cada bloque de 4 KB en una orden suya, y la casa, con su
  diario, cada bloque dos veces: en una memoria USB (tres envíos por orden,
  milésimas cada una) eso son 200 KB/s, y el vídeo eran 430. Ahora los
  bloques que van seguidos en el disco salen en una sola orden de hasta
  128 KB (`Discos64.ac_pon`, al vaciar y al confirmar el diario, con la
  lista de la transacción puesta por orden de bloque).
El «corte» del vídeo era la suma: el .AVI llevaba el ritmo medio (3,36 por
segundo) y las imágenes que faltaban no dejaban hueco. Ahora el vídeo va a
**30 casillas por segundo fijas**: cada imagen, en la casilla de su momento
(el reloj de cuando llegó); las casillas sin imagen (la cámara da menos, o
se ha perdido alguna) son trozos vacíos, que para todos los reproductores
quieren decir «sigue la de antes». Dura lo que duró y no da saltos.

**3. Confirmar el diario de la casa paraba a todos.** No es lo que vio
Carlos (el escritorio no abre archivos en su bucle), pero salió al mirar:
la confirmación (dos veces lo sucio y tres órdenes de vaciar) se hacía con
el mutex del VFS tomado: en una memoria USB, segundos en los que nadie más
puede abrir, cerrar ni leer un archivo. Ahora (`Discos64`, «la transacción
en vuelo») con el mutex solo se hace la foto de lo sucio (se copia a un
sitio de páginas seguidas, 4 MB) y la escribe el hilo «diario» sin ningún
mutex; lo que se escriba mientras en esas cajas es para la transacción
siguiente. fsync, sync, apagar y la caché llena confirman como siempre,
esperando antes a que el vuelo aterrice. En la primera prueba esto se quedó
parado para siempre (el hilo «diario» se ponía a la cola del mutex de la
caché para rematar un vuelo cuando otro ya había despegado, y quien tenía
el mutex lo esperaba a él): por eso ese hilo ya no toma nunca ese mutex, y
lo remata el siguiente que pase (o el hilo de la casa, cada segundo).

**4. El touchpad gastaba un tercio de un procesador sin que nadie lo
tocara.** El del ASUS (I2C, sin su interrupción: «repite el mismo informe
sin parar») daba cuatro lecturas «buenas» por vuelta, cada 10 ms, y cada
lectura es una transferencia de I2C entera con las interrupciones quitadas
(alrededor de 1 ms). Ahora, de uno que repite, una lectura por vuelta; y si
en 2 s no cambia nada, una vuelta cada 40 ms.

**5. «El disco es de solo leer».** Copiar la foto a la unidad PRUEBAS daba
ese error, que es verdad (ahí solo escribe el sistema su registro) pero no
decía qué hacer. Ahora: «ese disco es de solo leer: en él no se puede
guardar ni borrar nada. Elija otro sitio, como Mi carpeta» (Archivos, y lo
mismo al guardar desde los programas de la oficina).

**6. Para la siguiente prueba**, en ARRANQUE.TXT: al apagar, las cuentas
del USB (transferencias con fallo, las que no acabaron a tiempo, informes y
fallos de teclados, ratones y touchpads), de la caché de bloques y del
diario; y el escritorio dice si alguna vuelta suya ha tardado más de 0,3 s
(y en qué): si el puntero se para de verdad, quedará dicho dónde.

**Cómo se ha probado** (el PC de Albinyana; sin cámara de verdad otra
vez: eso es la memoria Camara-2). La cámara de mentira lleva ahora el
descriptor de verdad de la del ASUS (los 790 octetos, sacados de su
ARRANQUE.TXT) o tramas «gordas» (`--gorda 60000`: 60 KB, con comentarios
JPEG), y el disco de QEMU va contado (`throttling.iops-write`), como una
memoria USB:
- la memoria de la prueba tal cual era (Camara-1), con 100 órdenes de
  escribir por segundo y tramas de 58 KB a 30 por segundo, 20 s grabando:
  **67 imágenes** en el vídeo (3,3 por segundo): lo mismo que en el ASUS;
- con todo lo de arriba, igual: **593 imágenes en 603 casillas** (29,5 por
  segundo; el hueco más largo, una casilla), el puntero moviéndose en 48 de
  49 pantallazos, la casa cerrada bien y `fsck.fat` sin nada que decir; 52
  órdenes de varios bloques (9.140 bloques) y 30 de 32 confirmaciones del
  diario sin parar a nadie;
- con poca luz (`--poca-luz`): 7,1 por segundo en el servicio, 138
  imágenes en 603 casillas: el vídeo dura los 20 s;
- un corte de luz a media grabación (QEMU matado): al arrancar, «del
  diario, 488 bloques puestos otra vez en su sitio», «comprobada: todo
  bien», `fsck.fat` bien, y el vídeo a medias, en su carpeta;
- las pruebas de la casa de la batería (MCASA, el corte en un momento
  cualquiera, los dos momentos del diario, la casa estropeada), aparte y
  varias veces: bien todas (la primera vez, no: el interbloqueo de arriba);
- `pruebas_camara64.sh`: **50 bien, 0 mal** (con la de poca luz en QEMU: 7
  por segundo de serie, 29 con «más fluida», 7 otra vez; y el vídeo de la
  Cámara, con sus casillas vacías, por ffprobe y ffmpeg);
- `capturas_camara64.sh` tiene una parte más: grabar 15 s en el escritorio
  con la casa en un disco lento (200 órdenes por segundo y 6 MB/s), tramas
  de 60 KB y el ratón moviéndose (`raton_mira.py`): el vídeo con sus
  imágenes, el puntero sin pararse y la casa bien.

- la batería entera (`pruebas.sh`) con el núcleo final: **406 bien y 0
  mal**. La primera pasada dio 37 mal, 36 con «se ha perdido memoria»: el
  sitio para juntar bloques se pedía en la primera escritura, con el equipo
  en marcha, y las pruebas del arranque lo contaban como perdido; ahora se
  pide al preparar la caché.
(Sin KVM, cuando el firmware de QEMU no arranca con él, la misma grabación
deja unas 296 imágenes de 618 casillas: el servicio las recibe todas, 29,5
por segundo, pero el programa, emulado, no llega a pedirlas todas. Es del
banco de pruebas.)

Del ratón: no se ha podido reproducir que el puntero se pare (en QEMU, con
el disco lento y el fallo de la escritura entero, el puntero se movía en 47
de 49 pantallazos). El ratón (367B:1919) y el teclado (0B05:1854) van por
el mismo camino en el núcleo (el vigía del USB, `hid_mira`), y los 8.000
sucesos por segundo del flujo isócrono no lo retrasan (van por el mismo
anillo, que se vacía entero cada vez; 1 intervalo perdido de 711.598). Lo
que sí se paraba era la ventana de la Cámara (la causa 2), y con ella sus
botones.

### El espejo (Camara-3, 10/12/2026)

Carlos, con la Camara-2 en el ASUS: «Para la cámara hay que hacer efecto
espejo. Si pongo la cabeza a la derecha de la pantalla no se vea a la
izquierda». La cámara da la imagen como la ve ella (como le ven a uno los
demás); lo que se espera al mirarse es un espejo, y es lo que hacen todos
los sistemas (Windows, macOS, Android, las videollamadas). Ahora:

- **La vista va en espejo, de serie**: la ventana voltea de izquierda a
  derecha la imagen que pinta (`voltea_si_toca`, en el hilo de la ventana,
  una vez por imagen descomprimida: 640 × 480 cambios de sitio, nada al
  lado de descomprimirla). El hilo de la cámara y el que guarda no se
  enteran: nada de lo de Camara-2 (grabar sin cortes) se toca.
- **El botón «Espejo: sí (E)» / «Espejo: no (E)»**, en una segunda fila
  (con el de la poca luz): dice cómo está, con la palabra. Se guarda en
  `.config/camara.txt` (`espejo=si` / `espejo=no`, junto a `poca_luz=`; lo
  escriben dos hilos, con su cerrojo, y siempre las dos líneas) y la
  próxima vez sale como se dejó. La tecla E era antes encender y apagar
  (sin decirlo en el botón): ahora es «Apagar la cámara (A)» y, apagada,
  Intro la enciende.
- **La foto y el vídeo se guardan sin voltear**, como le ven a uno los
  demás (como Windows y Android): el texto se lee al derecho y lo que está
  a la izquierda de uno sale a su izquierda en la foto. Abajo lo dice:
  «Aquí se ve como en un espejo. Las fotos y los vídeos se guardan como le
  ven los demás.» No hay ajuste de «guardar también en espejo»: en la foto
  sería fácil (descomprimir, voltear y comprimir otra vez, en el hilo que
  guarda), pero en el vídeo habría que comprimir otra vez cada imagen
  (MJPEG no tiene forma de decir «voltéala» que entiendan los
  reproductores), con lo que tarda, y que la foto y el vídeo se guardaran
  distinto sería más lío que ayuda. La foto sigue siendo, octeto a octeto,
  la imagen de la cámara.

Cómo se ha probado: las tramas de la cámara de mentira (`MCAMARA tramas`)
llevan arriba a la izquierda un cuadrado magenta puro (ningún otro punto de
las tramas ni del escritorio es así), y `programas/camara/marca.py` dice en
qué lado de un pantallazo o de una foto está.
- `pruebas_camara64.sh` (Linux, con su guion): en la vista, la marca sale a
  la derecha; con E, a la izquierda; otra vez abierta, se acuerda (sin
  espejo) y E lo pone; `.config/camara.txt` dice `espejo=si`; y la foto
  hecha con el espejo puesto es la imagen de la cámara tal cual, con la
  marca a la izquierda (ffmpeg la descomprime).
- `capturas_camara64.sh` (QEMU, el escritorio de verdad): con la ventana
  en el centro de la pantalla, la marca sale en la mitad derecha y, con E,
  en la izquierda; y la foto hecha antes de grabar con la casa en el disco
  lento, sacada luego de la casa, con la marca a la izquierda.
- La memoria Camara-3 entera en QEMU (como la usará Carlos, por UEFI, la
  primera entrada; con la cámara de mentira con poca luz y tramas de 60 KB):
  encendida, la marca a la derecha; la foto; E, a la izquierda; grabar; en
  la casa, la foto y la primera imagen del vídeo con la marca a la
  izquierda (sin voltear); arrancada otra vez, la Cámara sale sin espejo
  (se acordaba) y E lo pone; y el teclado español en el Bloc de notas.
- En el PC de Albinyana (QEMU 10.2 con KVM): `pruebas_camara64.sh`, **52
  bien, 0 mal**; `capturas_camara64.sh`, **10 bien, 0 mal** (el disco
  lento, igual que antes: 186 imágenes en 466 casillas, el puntero movido
  en 37 de 37 pantallazos, la casa cerrada bien).

La memoria es `Pruebas/Pendientes/ASUS-GL553V/Camara-3/`. Lleva lo de
siempre: a la de Camara-2 se le colaron, en `\boot\prog`, las pruebas de las
bibliotecas de Ladybird (MCXX, MICU, MSKIA...), que la cámara no usa.

### Camara-4: brillo y color, temporizador, resolución, cámara, girar y cuadrícula (11/12/2026)

Carlos, con Camara-3 en el ASUS: el espejo va y las fotos se guardan sin
él. Dijo también «a la hora de reproducir en pantalla sí se pone en modo
espejo y se quita». Mirado: **la Cámara no tiene forma de revisar lo
guardado** (no hay galería ni vista de la última foto); las fotos se ven
con el visor y los vídeos con el reproductor, y ninguno de los dos lee
`.config/camara.txt` ni sabe del espejo (solo `camara.c` lo usa). Lo que se
pone y se quita con E es la vista en vivo, que es lo que tiene que hacer.
No hay nada que arreglar; si viera algo en espejo en el visor o el
reproductor, lo dirá con Camara-4 (el LEEME se lo pregunta).

El paquete que aprobó, cada cosa con su botón (que dice cómo está, con la
palabra) y su tecla:

| Tecla | Botón | Qué hace |
|---|---|---|
| C | «Cuadrícula: sí / no» | Las líneas de los tercios encima de la imagen (una raya blanca con su sombra: se ve sobre lo claro y lo oscuro). Solo en la ventana: la foto y el vídeo son las tramas de la cámara, sin pasar por el lienzo |
| T | «Temporizador: sin / 3 s / 5 s / 10 s» | «Hacer una foto en 3 s (Espacio)»: una cuenta atrás grande en el centro de la imagen («Foto en camino · Esc: no hacerla»); al llegar a cero, la foto es la imagen que llega entonces (la hace el hilo de la cámara, no la ventana). Esc, o el mismo botón (que mientras dice «No hacer la foto (Esc)»), la para: «Foto cancelada.». Si la cámara se apaga, también |
| I | «Brillo y color» | Una lista encima de la imagen con el brillo, el contraste y la saturación **de la propia cámara** (abajo), con [−], su pista (con la marca de lo de serie), [+] y el valor; flechas arriba y abajo para elegir, izquierda y derecha para cambiar (de 1/20 del recorrido en 1/20, en el paso de la cámara), «Restablecer (R)» y «Cerrar (Esc)». Solo salen los que tenga la cámara; si no tiene ninguno, lo dice |
| R | «Resolución: 640 × 480» | La lista de las que da la cámara, de mayor a menor, una por tamaño, «1280 × 720 · hasta 30 por segundo»: MJPEG si la hay; si de un tamaño solo la da sin comprimir, esa («· sin comprimir»). La de ahora, «· la de ahora». Flechas e Intro, o el ratón |
| M | «Cámara: nombre» | Solo si hay más de una enchufada (el núcleo lleva dos): cuál |
| V | «Girar 180°: sí / no» | Para una cámara montada al revés: la vista, la foto y el vídeo |

Arriba, junto al nombre de la cámara, la resolución de ahora y las imágenes
por segundo que llegan de verdad («· 1280 × 720 · 15 por segundo»; mientras
cambia, «cambiando...»). **Mientras se graba** no se deja cambiar la
resolución, la cámara ni el giro (el vídeo saldría a medias): los botones
salen en gris pero se pueden pulsar, y abajo dice por qué en llano
(«Mientras se graba no se puede cambiar la resolución. Pare de grabar (G) y
cámbiela.»). El brillo sí se deja (lo hace la cámara). Todo se recuerda en
`.config/camara.txt` (`girar=`, `cuadricula=`, `temporizador=`,
`resolucion=1280x720`, `camara=13D3:5654` y, de cada cámara, los mandos
que no estén como de serie: `mando=13D3:5654 brillo 12`; lo de una cámara
no vale para otra). Los botones van en tres filas (las acciones; cómo se
ve; la cámara) y, si una no cabe en el ancho de la ventana, sigue debajo.

**El brillo y el color, en la cámara (CAMARAD).** Los mandos de la unidad
de proceso [UVC 1.5, 4.2.2.3]: `uvc.c` lee del descriptor su número y su
`bmControls` (bit 0 el brillo, 1 el contraste, 3 la saturación); al
encender, CAMARAD pregunta de cada uno GET_INFO (que se lea y se cambie, y
que no lo lleve un automático), GET_MIN, GET_MAX, GET_DEF, GET_RES y
GET_CUR (dos octetos; el brillo, con signo), y los cambia con SET_CUR,
dentro de lo que deja y en su paso (órdenes nuevas `CO_MANDOS` y
`CO_MANDO`, solo para quien la tiene encendida). No se gasta procesador en
retocar ninguna imagen. «Restablecer» los pone a GET_DEF y los olvida. Al
encender, la Cámara pone los que el usuario dejó en esa cámara. Lo apunta
en ARRANQUE.TXT («los mandos de la imagen (la unidad de proceso 2...):
brillo de -64 a 64...» y cada cambio).

**La cámara del ASUS** (su descriptor, de la prueba Camara-2, con
`MCAMARA lista`): unidad de proceso 2, mandos 00157F: brillo, contraste,
tono, saturación, nitidez, gamma, temperatura del blanco, compensación del
contraluz, frecuencia de la red y temperatura del blanco automática. **Tiene
los tres** que se enseñan. Resoluciones en MJPEG: 1280 × 720, 640 × 480,
640 × 360, 352 × 288, 320 × 240, 176 × 144 y 160 × 120, todas hasta 30 por
segundo (sin comprimir, las mismas, y 1280 × 720 solo hasta 10: como hay
MJPEG, no salen en la lista). Una sola cámara: el botón «Cámara» no sale.

**La resolución y el ancho de banda.** Cambiar es apagar y encender con lo
nuevo sobre la misma conexión (el permiso es del proceso: no se pregunta
otra vez; el aviso de la barra se apaga y se enciende). Al apagar, el
núcleo quita el extremo isócrono (Configure Endpoint con «quitar») y pone
la variante 0, así que el ancho de banda queda libre; al encender, el trato
dice los octetos por microtrama que pide la cámara para lo nuevo y se elige
la variante más estrecha que los dé, con su Configure Endpoint. Si algo
falla (el USB no tiene ese ancho de banda, la cámara no acepta el trato),
se vuelve a la resolución y la cámara de antes y lo dice («No se ha podido
poner 1280 × 720 (...). Sigue como estaba: 640 × 480.»). Las imágenes por
segundo de verdad se miden otra vez desde el cambio. Solo se guarda lo que
ha salido bien.

**Varias cámaras (CAMARAD).** `CO_CAMARAS` (las enchufadas, con su número
del núcleo) y `CO_ELIGE` (con la cámara apagada; encendida, «ocupada»).
Todas las llamadas al núcleo llevan ya el número de la elegida (antes,
siempre la 0). Si la elegida se desenchufa, se pasa a la que quede.

**Girar 180°, sin descomprimir (`jgira.c`).** La vista se gira en la
ventana (con el espejo a la vez, es darle la vuelta de arriba abajo). Lo
guardado no se puede girar con una marca, como con el espejo: ni el JPEG
de las cámaras (que no lleva EXIF) ni el MJPEG del .AVI tienen forma de
decir «gírala» que entiendan los reproductores. Descomprimir, girar y
comprimir otra vez cada imagen costaría, a 1280 × 720 y 30 por segundo,
más de un procesador entero en el hilo que guarda (la cola se llenaría y
volverían los cortes de Camara-1) y la dejaría peor. La forma barata: un
JPEG son bloques de 8 × 8 con los coeficientes de su DCT, y girar 180° es
poner los bloques del revés y cambiar el signo de los coeficientes de
frecuencia impar (cos((2(7−x)+1)uπ/16) = (−1)^u cos((2x+1)uπ/16)). Solo hay
que deshacer y rehacer la codificación de Huffman, con las mismas tablas
(T.81, F.1.2 y F.2.2): sin perder nada (la imagen girada es la de la cámara
dada la vuelta, punto a punto) y en unos 2 ms a 1280 × 720. Vale para lo
que mandan las cámaras: «baseline» o secuencial de 8 bits, un barrido,
cualquier submuestreo, con o sin marcas de reinicio. Si la imagen no mide
un número entero de MCU (en el ASUS podría pasar con 640 × 360 o
160 × 120 si su MJPEG es 4:2:0: 360 y 120 no son múltiplos de 16), los
bloques del borde llevan relleno que girado quedaría a la vista, y esa
imagen se gira a mano (descomprimir, girar, comprimir a calidad 90): a esos
tamaños pequeños cuesta poco. El vídeo sin comprimir (YUY2) se gira antes
de comprimirlo, que ya se hacía. Lo hace el hilo que guarda: ni la cámara
ni la ventana se enteran.

**Cómo se ha probado.** La cámara de mentira (las dos: la de Linux,
`camara_anfitrion.c`, y la de QEMU, `camara_falsa.py`) contesta ahora a los
mandos de su unidad de proceso (brillo de −64 a 64, contraste de 0 a 95,
saturación de 0 a 100) y los apunta; manda las tramas del tamaño del trato
(`MCAMARA tramas` hace también las de 320 × 240, qNN, y 1280 × 720, gNN, con
la marca magenta escalada), y a 320 × 240 pide 800 octetos por microtrama
(la variante 5, como una de verdad); y puede ser otra (`--nombre`,
`--producto`; `CAM_DOS=1` en Linux).
- `MCAMARA gira` (Linux, ASan y UBSan): cinco imágenes (640 × 480 en 4:2:0
  y en 4:4:4, 320 × 240, 1280 × 720, 176 × 144), giradas sin descomprimir,
  se ven **iguales punto a punto** que la original dada la vuelta (se
  apartan 0); dos veces es, octeto a octeto, la misma imagen; sin tablas
  (como las manda la cámara) igual; con marcas de reinicio cada 3 MCU
  (puestas por el propio `jgira_recodifica`, porque en el PC no hay
  `cjpeg` ni `jpegtran`) igual; 100 × 100 dice «los bordes»; y 20.000
  imágenes rotas sin salirse de su sitio. 1280 × 720 en unos 11 ms con ASan
  (sin él, unos 2).
- `pruebas_camara64.sh` en el PC de Albinyana (QEMU 10.2 con KVM): **66 bien,
  0 mal** (las 32 de Linux, 14 más que Camara-3). En Linux, con su guion: la
  vista girada (con el espejo, la marca abajo a la izquierda; sin él, abajo
  a la derecha) y otra vez derecha; las rayas de la cuadrícula en la
  pantalla; el temporizador (la cuenta atrás; Esc la para y no hay foto; la
  otra foto, **octeto a octeto la de la cámara girada con `MCAMARA girala`**,
  sin cuadrícula); el vídeo girado, sus 161 imágenes todas así; la
  resolución (640 × 480, 320 × 240 y 1280 × 720; la foto a 1280 × 720, una
  de las de la cámara de ese tamaño; mientras graba no se deja y lo dice; la
  vez siguiente, la misma); el brillo y el contraste a la cámara, recordados
  para ella, puestos solos la vez siguiente y «Restablecer»; dos cámaras
  (la segunda, y la vez siguiente esa directamente); y MCAMSRV `camaras` y
  `mandos`. En QEMU, por el xHCI: **20 tramas de cada resolución, octeto a
  octeto las de su tamaño, por la variante 5 (320 × 240, 800 octetos) y la 7
  (3.072)**; los mandos por el USB (la cámara apunta el brillo 20, 64, que es
  su máximo, y 0); y **dos cámaras enchufadas a la vez**: el servicio dice
  las dos, se elige una y otra, cada una da sus 10 tramas y dice que la han
  encendido una sola vez.
- `capturas_camara64.sh` (Hispa-64 por UEFI, el escritorio): **15 bien, 0
  mal**. En la pantalla de verdad: C y V (la marca abajo a la derecha), la
  lista de resoluciones y 320 × 240 (la cámara, apagada y encendida por la
  variante 5), el brillo (la cámara apunta 6 y 12, y «Restablecer» 0, 32 y
  64), la cuenta atrás y su foto; y con la casa en el disco lento (200
  órdenes por segundo), tramas de 60 KB y el ratón moviéndose, una foto con
  espejo (sin voltear), otra girada y **15 s de vídeo girado: 402 imágenes
  en 461 casillas, el hueco más largo de 2**, el puntero movido en 37 de 37
  pantallazos y la casa bien: girar no cuesta imágenes (los cortes de
  Camara-1 no vuelven).
- La memoria Camara-4 entera en QEMU, como la usará Carlos (los pasos del
  LEEME, la cámara de mentira con poca luz y tramas de 60 KB): en la casa,
  cuatro fotos (la cancelada no está), **ninguna con las rayas de la
  cuadrícula**, dos de 640 × 480 y dos de 1280 × 720 (la última, girada),
  y dos vídeos de 1280 × 720 (el segundo, girado); en ARRANQUE.TXT, los
  mandos y cada cambio; arrancada otra vez, la Cámara sale a 1280 × 720, le
  pone a la cámara el brillo 12 y el contraste 28, y sigue girada; y el
  teclado español en el Bloc de notas («ñ Ñ \ @ € ç ¿? áéíóú»).

Lo que se vio al probar y se arregló: con poca luz, «(la cámara va
despacio)» detrás de las imágenes por segundo se metía debajo de la pastilla
«Cámara encendida»; se ha quitado (abajo ya se explica) y el nombre de la
cámara se acorta con «...» si no cabe. Una vez, al cambiar a 1280 × 720 con
la casa en la memoria, el escritorio dijo «una vuelta ha tardado 501 ms
(pintar, 479)»: es la ventana de la Cámara pintando a la vez que se
reparte la memoria del cambio; no se repite y no para el puntero.

No se ha pasado la batería entera (`pruebas.sh`): el núcleo no se ha tocado
(todo es de CAMARAD, la Cámara y las pruebas).

La memoria es `Pruebas/Pendientes/ASUS-GL553V/Camara-4/`.

### Lo que NO está probado

**Ninguna cámara de verdad.** Todo lo de arriba es con la cámara de mentira
de QEMU, que es obediente. La del Asus GL553VD (13D3:5654, de alta
velocidad, en el puerto 6 de su xHCI 8086:A12F; no hay EHCI en ese equipo)
se prueba con la memoria de
`Pruebas/Pendientes/ASUS-GL553V/Camara-1/`. Lo que más puede dar guerra ahí:
el Configure Endpoint del extremo isócrono en una controladora de verdad
(el ancho de banda), el trato con una cámara que no siga la norma al pie de
la letra, y los tiempos (si el servicio tarda más de 32 ms en leer, se
pierden intervalos: se vería en «tramas rotas»). Por eso el servicio y el
núcleo lo apuntan todo en ARRANQUE.TXT. Lo de reponer un extremo parado
(no el atascado, que sí) tampoco se ha visto nunca de verdad: en QEMU el
extremo no se para con un error de transacción.

Se le pidió a DeepSeek que hiciera de abogado del diablo con el isócrono de
`xhci64.cas`. De sus catorce pegas, comprobadas una a una contra la norma y
contra lo que hace Linux (`xhci-mem.c`, `xhci-ring.c`), once no lo eran
(TBC y TLBPC sí van en la palabra de control; en alta velocidad las
transacciones de más van en «Max Burst» y no en «Mult»; SIA en todos los
TD, como Linux con URB_ISO_ASAP; el «Max ESIT Payload» también en alta
velocidad; bInterval en velocidad plena es un exponente...). De las que sí:
el flujo atascado si se pierden sucesos, que es de donde sale `iso_repara`
con su vigilante.

Tampoco: cámaras de USB 3 (está escrito, sin probar), cámaras de velocidad
plena (lo mismo), el vídeo sin comprimir por el xHCI (probado en Linux con
el servicio y la ventana, no en QEMU: la cámara de mentira solo manda
MJPEG), cámaras con solo formatos crudos que no sean YUY2, el sonido del
vídeo, ni la cámara
en Hispa-Pentium (hace falta el isócrono en EHCI y UHCI). De Camara-4:
los mandos y el cambio de resolución en una cámara de verdad (el ancho de
banda de otra variante en el xHCI del ASUS), el giro sin descomprimir con
el MJPEG de verdad del ASUS (si sus imágenes no miden MCU enteras, se gira
a mano: ARRANQUE.TXT no lo dice; la Cámara lo dice con «--dice»), y dos
cámaras de verdad.

## 76. La prueba del Wi-Fi: PRUEBAWIFI, renovar DHCP ya y ACTUALIZAR mirar (en la 0.17, «ACTUALIZAR ver») (11/12/2026, rama `h64-prueba-wifi`)

Carlos quiere instalar Hispa-64 en el ASUS GL553VD (junto a Windows) con la
próxima versión, y antes: «miramos que el wifi sea estable para posibles
actualizaciones». El Wi-Fi de ese equipo (la Intel Wireless-AC 7265,
8086:095A, con `radio_iwl.c` y `iwlwifi-7265D-29.ucode`) se asocia y pasa
datos contra el modelo (sección 30), pero **nunca se ha conectado de verdad
con Hispa-64**. La memoria `Pruebas/Pendientes/ASUS-GL553V/WiFi-1/` es esa
prueba, sobre la rama de la cámara (la que ya arrancó bien en ese ASUS con
Camara-2: 0.16.4 con la cámara, los discos y el touchpad de después).

### PRUEBAWIFI

`programas/wifi/pruebawifi.c` (con musl, libcurl y BearSSL, como
ACTUALIZAR; lo hace `hazwifi.sh`). Espera a que wlan0 esté conectada y con
IP (el usuario elige su red en Ajustes › Red y Wi-Fi, o el icono de la
barra; si el cable tiene red, pide que se desenchufe: la ruta por omisión
sería la del cable) y entonces, durante 12 minutos (`--minutos`):

- **el estado, cada segundo**: WIFID (`WO_ESTADO`: conectado o no, la
  señal, el canal, las reconexiones, las tramas) y la IP de la interfaz;
  los cortes (cuándo y cuánto), el tiempo conectado; y las cuentas del
  núcleo (`HW_NUCLEO`: las tramas tiradas en la cola y las veces que se ha
  apuntado el servicio: si WIFID se para y vuelve, se ve);
- **un ping cada segundo** a la puerta de enlace y a 1.1.1.1 (el «ping
  socket», o el crudo si no se deja), con los números de 32 bits por dentro
  y 2 s para contestar: perdidos, la racha más larga sin respuesta, los
  tiempos de ida y vuelta;
- **DHCP cada 3 minutos**: la ioctl nueva 0x89F0 (abajo) y espera hasta 30 s
  a que suban las veces que se ha dado la IP;
- **HTTPS**: el catálogo (`CATALOGO.TXT` y `.FIR`) cada minuto; el sistema
  del catálogo (35 MB, `SISTEMA-0.16.4.H64`) dos veces, con su SHA-256
  comparado con el del catálogo; y 100 MB de
  `fsn1-speed.hetzner.com/100MB.bin` (si contesta con un error, el de
  Núremberg; lo del servidor no cuenta como fallo del Wi-Fi). La velocidad
  media, de las grandes;
- **ACTUALIZAR ver**, al empezar y al acabar;
- **WIFI.LOG**: lo nuevo se junta con `WO_REGISTRO` cada 5 s (las últimas
  8 KB: lo que va detrás de la última línea vista) y se cuentan las líneas
  de la prueba: «FALLO DEL FIRMWARE», «ERROR: iwl:», «iwl: (!)», otros
  «ERROR», «nos echa» (el punto de acceso), «AVISO del controlador».

Deja en la casa (la raíz de la partición CASA: lo que se ve desde Windows)
**PRUEBA-WIFI.TXT** (se reescribe cada 30 s, «A MEDIAS», por si se cuelga;
con CR LF y la coma decimal) y **WIFI.LOG** (el archivo entero del
servicio si se deja leer; si no, lo juntado), y una notificación al
acabar. El resumen: **ESTABLE**, o **INESTABLE** si hay algún corte, más
del 2 % de los ping a la puerta (o del 3 % a 1.1.1.1) sin respuesta, 5 s
seguidos sin respuesta de la puerta, una renovación de DHCP o una descarga
que falla (o que llega distinta), ACTUALIZAR que no puede, o un fallo del
firmware o del controlador; lo demás (unos pocos ping perdidos, avisos
«(!)», la señal floja) va como avisos. Sin datos personales: del nombre de
la red, las dos primeras letras («Mo…»; en WIFI.LOG, todo lo que va entre
«»), de las MAC los dos últimos octetos; la contraseña no la ve nunca. Ctrl+C
o cerrar la ventana: el informe de lo hecho. Código: 0 ESTABLE, 1
INESTABLE, 3 sin hacer.

### Lo del núcleo: renovar DHCP ya

`red64.cas`, dos ioctl de SIOCDEVPRIVATE sobre un socket, por el nombre de
la interfaz: **0x89F0** renueva ya la concesión (`Ip64.dhcp_renueva_ya`:
`dhcp_próximo := 0` con el cerrojo de la red, y el hilo «red» hace en la
vuelta siguiente lo mismo que a la mitad de la concesión: REQUEST al
servidor); -EAGAIN si la interfaz no tiene ahora una IP de DHCP con enlace.
No cambia nada que no pasara solo: la puede pedir cualquiera. **0x89F1**,
cómo va su DHCP (6 de 32 bits detrás del nombre: el estado, la concesión,
los segundos desde la última, las veces, la puerta y el servidor).

### ACTUALIZAR ver (en su rama, «mirar»)

`ACTUALIZAR ver [--desde URL]`: baja el catálogo, comprueba la firma
(Ed25519, la clave de la familia) y la serie, y dice qué sistema y qué
paquetes ofrece y cuál está en marcha (`uname`). No escribe nada (ni
`/sistema/ACTUALIZA.SER`), no hace falta el sistema instalado ni ser
administrador: es lo que se puede hacer desde la memoria USB.

### La memoria

`programas/wifi/hazprueba.sh SALIDA [CARPETA_DEL_FIRMWARE]`: imagen.sh
(solo el disco USB) con una entrada delante, la que arranca sola:
`escritorio rapido juego=TERMINAL=-e=/PRUEBAWIFI` (el escritorio con el
Terminal en PRUEBAWIFI). El firmware (`iwlwifi-7265D-29.ucode` y
`LICENCE.iwlwifi_firmware`, de linux-firmware), con `FIRMWARE=` de
imagen.sh, a «firmware» de la partición PRUEBAS, donde lo busca WIFID: no
es libre, va **solo en las memorias de prueba** del FTP privado, nunca en
el repositorio ni en lo publicado.

### Cómo se ha probado

En el PC de Albinyana, con KVM, la memoria tal cual (por USB, en el xHCI
de QEMU, como en el ASUS), cambiando solo la línea de la primera entrada:

- **por el cable de QEMU** (virtio-net con «user»; `PRUEBAWIFI --minutos 5
  --ifz eth0`): **ESTABLE**. 301 de 301 s con red; ping a la puerta 303 de
  304 y a 1.1.1.1 304 de 304; DHCP renovado 2 de 2 (unos 100 ms); el
  catálogo 5 de 5; el sistema del catálogo dos veces con su SHA-256 bueno
  y los 100 MB de Hetzner (unos 9 a 10 MB/s, lo de la red del PC);
  ACTUALIZAR ver bien al empezar y al acabar (la firma buena, «ofrece
  0.16.4; en marcha, 0.16.4»); la notificación; y, al acabar, «ñ\@»
  escrito en la ventana con el teclado español;
- **con la radio simulada** (`wifi=simula`, `--minutos 4 --simcorte 8`),
  como lo hará Carlos: el icono del Wi-Fi de la barra (con el ratón),
  «HispaPrueba» en la lista, una contraseña mal con ñ, \ y @ (15 octetos:
  «no es la de esta red») y la buena; la prueba empieza sola; a mitad, el
  punto de acceso se va 8 s: se pierden 10 ping seguidos, el servicio se
  conecta otra vez (la IP nueva por DHCP) e **INESTABLE**, con el porqué
  (los ping, la racha, la reconexión) y, en el apartado del controlador,
  «nos echa (motivo 7)». Sin Internet detrás del punto de acceso de
  mentira: el catálogo, las descargas y ACTUALIZAR, mal (y dicho en
  español: «no se encuentra el servidor (DNS)»). WIFI.LOG, con el nombre
  de la red tapado («Hi…») y la MAC con los dos últimos octetos;
- **el controlador de la 7265 contra el modelo** (`tests/wifi/iwl_modelo.c`)
  con el `iwlwifi-7265D-29.ucode` de verdad, el de la memoria: 69 bien, 0
  fallos;
- el firmware, de linux-firmware (kernel.org, `intel/iwlwifi/`), con el
  mismo SHA-256 en el espejo de GitLab y en la copia de la memoria de la
  red del ASUS de Hispa-Pentium (c52bcaa0…c617e); la licencia, la de
  `LICENSES/LICENCE.iwlwifi-firmware`.

En la primera pasada salieron tres cosas, arregladas: el Terminal cerraba
la ventana al acabar PRUEBAWIFI (ahora espera Intro), los fallos del
catálogo se mezclaban con las descargas grandes, y una reconexión rápida
(entre dos miradas del estado) no contaba (ahora, la cuenta del servicio).
La batería entera (`pruebas.sh`) no se ha pasado: lo del núcleo son dos
ioctl nuevas, a las que solo llega quien las pide.

### Lo que NO está probado

**La Intel 7265 de verdad.** Es justo lo que mide WiFi-1. Lo que puede salir
ahí: que el firmware no acepte alguna orden con un punto de acceso de
verdad (MAC_CONTEXT, TIME_EVENT, LQ_CMD...), que no oiga las balizas
(«(!) el firmware no oye las balizas»), las renovaciones de las claves de
un router real, el ahorro de energía del punto de acceso (DTIM), o que la
cola se llene con 100 MB seguidos. Todo eso queda en WIFI.LOG y en el
apartado 6 del informe. Tampoco: 5 GHz ni WPA3 (no se admiten), ni la
prueba con el cable enchufado a la vez (se pide quitarlo).


## 78. Grabar CD, DVD y Blu-ray: el lector ATAPI, el servicio GRABAD y «Grabar disco» (11/12/2026, rama `h64-grabar-discos`)

(Sobre `hispa64-camara`, 0bac1d0c: la cabeza que arranca en el Asus. De
pruebas: sin publicar.) Encargo de Carlos del 11/12: «Hispa-64 tiene que
aprender a grabar CD, DVD, Blu-ray». Hoy usa el Asus GL553VD con Windows
solo para grabar los CD de Hispa; la idea es instalar Hispa-64 en ese Asus.
Su grabadora es una **HL-DT-ST DVDRAM GUE1N** (LG, extraplana; la vio
Hispa-Pentium con HSPCD en el puerto SATA 2 de la AHCI 8086:A103): graba
CD-R/RW, DVD±R/RW, DVD+R DL y DVD-RAM; Blu-ray no.

Las etapas: **1** el estudio, **2** que el sistema sepa qué unidad hay, qué
disco tiene y qué graba, y leer los discos de datos, **3** grabar una
imagen ISO de una vez, comprobarla y borrar los regrabables, con la ventana
«Grabar disco» y la orden GRABAR (las tres, hechas aquí); **4** grabar un
disco de datos de archivos y carpetas y **5** el Blu-ray completo y los
discos de varias sesiones (planificadas, al final).

### El estudio (etapa 1)

Todo va por **MMC-6** («SCSI Multimedia Commands», T10/1836-D) sobre ATAPI:
la orden ATA PACKET (A0h) lleva un paquete SCSI de 12 octetos. En AHCI es
un FIS de orden con A0h, el bit «A» (ATAPI) en la cabecera de la orden, el
paquete en ACMD (0x40 de la tabla de la orden) y los datos por DMA (el
rasgo 1 del FIS); si falla, el registro de error da la clave y REQUEST
SENSE (03h), la clave, el ASC y el ASCQ. Las órdenes que hacen falta:

| Orden | Para qué |
|---|---|
| INQUIRY (12h), IDENTIFY PACKET DEVICE (A1h, ATA) | quién es |
| GET CONFIGURATION (46h) | **qué sabe**: la lista de perfiles (08h CD-ROM, 09h CD-R, 0Ah CD-RW, 10h DVD-ROM, 11h DVD-R, 12h DVD-RAM, 13h/14h DVD-RW, 15h/16h DVD-R DL, 1Ah DVD+RW, 1Bh DVD+R, 2Bh DVD+R DL, 40h BD-ROM, 41h/42h BD-R, 43h BD-RE) y los rasgos: 002Dh (pista a pista, TAO), 002Eh (disco de una vez, SAO; su bit BUF), 002Fh (DVD-R); la cabecera, el perfil del disco de ahora |
| TEST UNIT READY (00h) | la bandeja: 02/3A/02 abierta, 02/3A/01 sin disco, 02/04/xx «espere», 06/28 disco nuevo |
| READ DISC INFORMATION (51h) | vacío, abierto o cerrado; borrable; sesiones y pistas |
| READ TRACK INFORMATION (52h) | la siguiente dirección escribible (NWA) y lo que cabe |
| READ CAPACITY (25h), READ FORMAT CAPACITIES (23h) | lo que se lee; si un DVD+RW o un BD-RE está formateado y los formatos que admite |
| MODE SENSE/SELECT (5Ah/55h), página 05h | la forma de escribir: el tipo (1 TAO, 2 SAO/DAO), el modo de pista (4 datos en CD, 5 en DVD), el bloque (8: modo 1, 2048), **BUFE** (la protección contra los cortes), multisesión 00b (el disco queda cerrado) |
| SEND CUE SHEET (5Dh) | el pliego del CD de una vez: la entrada, la pista 1 (índice 0 en el −150 e índice 1 en el 0, datos de 2048) y la salida |
| RESERVE TRACK (53h) | el DVD-R de una vez (DAO): lo que va a medir |
| WRITE(10) (2Ah) / WRITE(12) (AAh) | escribir: 32 sectores (64 KB) cada vez |
| SYNCHRONIZE CACHE (35h) | que acabe de escribir lo que tiene en su memoria (con Immed, y esperar) |
| CLOSE TRACK/SESSION (5Bh) | cerrar la pista (001b), la sesión (010b) o el disco (110b, DVD+R y BD-R) |
| BLANK (A1h) | borrar CD-RW y DVD-RW (01b: lo mínimo, rápido) |
| FORMAT UNIT (04h) | formatear DVD+RW (26h) y BD-RE (30h, con zona de repuesto) |
| SET CD SPEED (BBh), SET STREAMING (B6h) | la velocidad (de serie, la que elige la unidad) |
| START STOP UNIT (1Bh), PREVENT ALLOW (1Eh) | sacar y meter la bandeja; no dejar sacarla mientras graba |

Cómo se graba cada disco, de una vez y cerrándolo: **CD-R/RW**, la página
05h con SAO y BUFE, el pliego, los 150 sectores del hueco desde el −150 (los
manda el equipo, ceros) y la imagen desde el 0 (como poco 300 sectores:
una pista de 4 s), y SYNCHRONIZE CACHE; si la unidad no sabe SAO, pista a
pista (TAO), con 150 sectores de relleno por la lectura anticipada, y
cerrar la pista y la sesión. **DVD-R, DVD-RW**: DAO, RESERVE TRACK y
escribir desde el 0. **DVD+R (DL), BD-R**: escribir seguido desde la NWA,
cerrar la pista y el disco. **DVD+RW, BD-RE, DVD-RAM**: formatear si hace
falta y escribir desde el 0. Mientras la unidad dice «espere, que tengo la
memoria llena» (02/04/08) se vuelve a mandar lo mismo; la protección
contra los cortes la lleva la unidad (BUFE), y si no la tiene y se corta,
03/0C/09: se dice («se ha cortado el chorro de datos: el disco no vale»).

De referencia, para entender lo que hacen las unidades de verdad, se ha
estudiado **libburn/cdrskin** (GPL-2.0 o posterior): el pliego de un CD de
datos de una pista (entrada con la forma 14h, el índice 0 de la pista 1 con
la forma 10h en el −150, que manda el equipo; la salida con 14h) es el mismo
que el nuestro; y «blank=fast» de un DVD+RW formateado es dejarlo sin
sistema de archivos. Nada de código de fuera: lo nuestro está escrito desde
la norma.

### Las piezas

| Pieza | Dónde | Qué hace |
|---|---|---|
| Los lectores ATAPI | `ahci64.cas` (`apunta_lector`, `manda_l`, `lect_paquete`) | Los puertos con la firma de ATAPI ya no se dejan: su página de tablas, 64 KB seguidos para los datos, IDENTIFY PACKET DEVICE, la orden PACKET por DMA, REQUEST SENSE si falla, su interrupción y, al volver de S3, otra vez en marcha. Hasta dos |
| El transporte y el permiso | `optico64.cas` (nuevo), las **llamadas 650 a 656** | Darle al servicio los paquetes **solo para los lectores** (nunca a los discos duros); las órdenes que cambian el disco, **solo con el permiso del usuario**; lanzar GRABAD |
| La lógica | `programas/grabar/mmc.c` | MMC-6: qué sabe la unidad, qué disco hay, grabar, comprobar (SHA-256, `sha256.c`), borrar, la bandeja. C portable: no sabe de dónde salen los paquetes |
| Leer discos de datos | `programas/grabar/discofs.c` | ISO 9660, sus nombres largos de Joliet y UDF (1.02 a 2.01, mapas de tipo 1), sin fiarse de lo que lee |
| El servicio | `programas/grabar/grabad.c` → `GRABAD` | El trato con la unidad, un trabajo a la vez en su hilo; sin ser administrador |
| La pregunta | `programas/ventanas/grabar_v.c` (en `VENTANAS`) | «¿Grabar el disco?» / «¿Borrar el disco?» con lo que va a pasar; «Grabando disco» en la barra |
| La ventana | `programas/grabar/grabadisco.c` → `GRABADISCO` («Grabar disco», en Inicio › Multimedia) | Tres pasos, la barra, el resultado |
| La orden | `programas/grabar/grabar.c` → `GRABAR` | Lo mismo en la consola, y LISTA y COPIAR de un disco de datos |

### Lo del núcleo: `optico64.cas` y las llamadas 650 a 656

Como la cámara (sección 75): el núcleo lleva el transporte y lo que no se le
puede dejar a un programa. Aquí eso es **cambiar el disco**.

| Llamada | Quién | Qué |
|---|---|---|
| 650 | GRABAD (lanzado por el núcleo, uid 0; luego deja de serlo) | apuntarse como el servicio |
| 651 | el servicio | lo que se sabe del lector (el puerto, el modelo de IDENTIFY) |
| 652 | el servicio | un paquete (64 octetos: el lector, la dirección, el paquete, los datos; salen lo movido y el sentido). Las de leer y preguntar pasan siempre; **las que cambian el disco** (WRITE, SYNCHRONIZE CACHE, CLOSE, RESERVE, SEND CUE SHEET, MODE SELECT, BLANK, FORMAT UNIT, SEND OPC, SEND DISC STRUCTURE), **solo mientras hay una grabación con permiso** (si no, EACCES); las demás (WRITE BUFFER, que cambia el programa de la unidad; las de cada fabricante), **nunca** (EPERM) |
| 653 | el servicio | pedir el permiso de grabar para un proceso, con el texto de lo que va a pasar (hasta 511 octetos): lo pregunta el escritorio |
| 654 | el servicio | la grabación ha acabado: ya no pasan |
| 655 | **solo el escritorio** que ha lanzado el núcleo (o uno del administrador desde la consola, si no hay otro) | quién pide permiso y su texto; contestar; esperar novedades |
| 656 | cualquiera | cómo está: el servicio, los lectores, si se graba y para quién |

Sin escritorio (la consola), da el permiso el administrador: la orden GRABAR
ya ha preguntado, y el núcleo lo da si quien lo pide es del administrador;
si no, no. `grabar=permitida` (solo las pruebas: no vale con el sistema
instalado, como `camara=permitida`); `singrabar`: nada de esto. Un hilo
del núcleo («grabadora») lanza GRABAD cuando hay un lector y no hay
servicio (hasta tres veces seguidas). Cada permiso y cada orden negada lo
dice el núcleo en la consola (ARRANQUE.TXT).

### El servicio: GRABAD

Se apunta, abre `\0hispa-grabar` y **deja de ser administrador** (65534). Al
empezar cuenta, aunque no se grabe nada, lo que es la unidad (IDENTIFY,
INQUIRY, **los perfiles y los rasgos de GET CONFIGURATION**, lo que lee y lo
que graba, si sabe SAO, TAO y BUF) y el disco; y **prueba la regla del
núcleo**: manda una orden de cambiar el disco (SYNCHRONIZE CACHE, que de
todos modos no cambia nada) sin permiso y dice si el núcleo la para («no
pasa: bien»). Lo que le piden los programas:

- `GO_ESTADO`: la unidad, el disco y el trabajo (fase, hecho, total,
  resultado, el porqué, el SHA-256 de la imagen y del disco).
- `GO_GRABAR`: el programa abre la imagen y **pasa su descriptor**
  (SCM_RIGHTS): el servicio no puede abrir los archivos del usuario. Mira
  el disco: si no hay, si la bandeja está abierta, si la unidad no lo
  graba, **si no está vacío** (un sobrescribible con un sistema de
  archivos tampoco), si no cabe: lo dice y **no pregunta ni toca nada**.
  Si se puede, pide el permiso con el texto («Se va a grabar «x.iso» (63 MB)
  en el CD-R vacío que hay en la grabadora. Lo que se grabe ya no se podrá
  cambiar ni borrar. Tardará unos 3 minutos y luego se comprobará
  leyéndolo.») y, con el sí, el trabajo: grabar, leer el disco y
  compararlo octeto a octeto con la imagen (y su SHA-256).
- `GO_BORRAR` (con su pregunta), `GO_BANDEJA`, `GO_SECTORES` (para leer
  discos de datos), `GO_COMPRUEBA`.

Con `--serie` (como lo lanza el núcleo) lo cuenta todo: el trabajo, cada 5 s
cómo va, y cómo acaba.

### La ventana: «Grabar disco» (GRABADISCO)

Para personas mayores: tres pasos numerados, la letra grande, cada botón con
su tecla, y nada solo por el color (lo apagado va con la letra aclarada y el
borde de puntos; el resultado, con su marca ✓ o ✗ **y** su frase).

1. **La imagen del disco**: «Elegir la imagen... (E)», el cuadro de abrir de
   siempre (Imágenes de disco, .ISO). Si no lleva ISO 9660 ni UDF, se
   avisa.
2. **El disco de la grabadora**, en llano: «Hay un CD-R vacío: caben 702
   MB.», «No hay ningún disco en la grabadora.», «El DVD+RW no está vacío
   (tiene «X»). No se tocará. Si quiere aprovecharlo, pulse «Borrar el
   disco».»; «Sacar la bandeja (S)» / «Meter la bandeja (S)», y «Borrar el
   disco (B)» si es un regrabable con algo.
3. **Grabar el disco (G)**: solo se puede pulsar si hay imagen, el disco está
   vacío y cabe; al lado, por qué no. Al pulsarlo, **el sistema pregunta**
   (la pregunta de VENTANAS, encima de todo, con el texto del servicio;
   «No» de serie). Luego el recuadro con la fase («Grabando el disco...»,
   «Acabando y cerrando el disco...», «Comprobando: leyendo el disco y
   comparándolo con la imagen...»), «No saque el disco ni apague el equipo
   hasta que acabe», la barra con su número y los MB; **la barra no se
   quita** hasta empezar otra cosa. Al acabar: «Grabado y comprobado:
   correcto» (con lo que tardó y el principio del SHA-256) o «No se ha
   grabado bien» y por qué.

`GRABADISCO --imagen RUTA` empieza con esa imagen elegida (para Archivos).

### La orden: GRABAR

`GRABAR` (qué grabadora hay, qué graba y qué disco tiene), `GRABAR IMAGEN
x.iso` (con `--sin-comprobar`, `--tao`, `--despacio`), `GRABAR BORRAR`,
`GRABAR COMPROBAR x.iso`, `GRABAR SACAR` / `METER`, `GRABAR LISTA
[/carpeta]` y `GRABAR COPIAR /ruta destino` (los discos de datos: ISO
9660, Joliet y UDF, por el servicio). Antes de grabar o borrar dice lo que
va a pasar y pide que se escriba SI; la barra, de texto; la última línea
dice cómo ha acabado («GRABAR: GRABADO Y COMPROBADO: CORRECTO»).

### Cómo se ha probado

QEMU no graba: su `ide-cd` (y `scsi-cd`) es de solo leer. Por eso hay una
**grabadora de mentira** (`programas/grabar/mmc_modelo.c`, como
`iwl_modelo.c` o MCAMARA): contesta las órdenes MMC como una de verdad
(la GUE1N del Asus: sus perfiles, SAO, TAO y BUF; o una de Blu-ray, un
lector de DVD, una sin SAO, una sin BUF), guarda lo grabado y **es
estricta**: escribir donde no toca (fuera de la NWA, sin la página 05h, sin
el pliego, sin reservar la pista), cerrar un SAO que no ha llegado a su
salida, borrar un CD-R... da el error que daría una unidad. Y con fallos a
propósito: el corte del chorro de datos (con BUFE la unidad lo salva; sin,
03/0C/09), «espere» (02/04/08), un sector defectuoso, un sector leído
distinto, el disco cambiado a mitad, la bandeja abierta, y una unidad
**hostil** (contesta a voleo).

`castel/nucleo64/pruebas_grabar64.sh` (en la batería: `pruebas.sh`): **99 bien, 0 mal**, 53 en Linux y 46 en QEMU. Se pasó en el VPS (QEMU 8.2 con KVM, con `nice`): el PC de Albinyana no contestaba esa mañana. Los pantallazos de la ventana (claro y oscuro), en `Pruebas/Pendientes/Capturas/Grabar-64/`. La memoria del Asus, arrancada en QEMU por UEFI (OVMF, como memoria USB) con un lector: el escritorio en marcha y GRABAD contando la unidad y el disco en el registro.

| Dónde | Qué |
|---|---|
| Linux, ASan y UBSan: MGRABAR | **180 comprobaciones**: la unidad (lo que graba), la bandeja; grabar y comprobar en CD-R (SAO; sin redondear; pequeña; TAO), CD-RW, DVD-R, DVD-RW, DVD+R, DVD+R DL, DVD+RW sin formatear, BD-R y BD-RE: **lo grabado es la imagen octeto a octeto** y su SHA-256; lo que no se toca (un CD-R grabado, un DVD+RW con datos, la bandeja abierta, sin disco, un DVD-ROM, un BD-R en una de DVD, un CD-R en un lector): **0 órdenes de escribir**; los fallos; borrar los cuatro regrabables y grabarlos después; 3.000 vueltas con la unidad hostil; ISO 9660, Joliet y UDF (con imágenes de genisoimage) y 2.000 discos de basura |
| Linux: el servicio y la orden | GRABAD de verdad con el núcleo de mentira (`grabar_anfitrion.c`, con la misma regla de la 652) y GRABAR: INFO; grabar en CD-R, DVD-R, DVD+R, DVD+RW, BD-R y en TAO, con lo grabado igual a la imagen y **una pregunta**; lo que no se toca **sin preguntar**; el usuario dice que no / nadie contesta: **nada escrito**; el texto de la pregunta; los fallos; borrar; LISTA y COPIAR de discos ISO 9660, Joliet y UDF; COMPROBAR; la bandeja |
| Linux: la ventana | GRABADISCO con la ventana de mentira de la oficina y su guion, en claro y en oscuro: grabar y comprobar («correcto»), con un disco grabado «Grabar» no hace nada, sin disco, sin permiso, borrar. Los pantallazos, en `Pruebas/Pendientes/Capturas/Grabar-64/` |
| QEMU (el lector de QEMU, `ide-cd` en la AHCI del q35), con 4 y con 1 procesador | Lo que va dentro, compilado con musl sin avisos; el núcleo ve el lector («QEMU DVD-ROM»); GRABAD arranca, deja de ser administrador, cuenta GET CONFIGURATION y el disco; **la regla del núcleo** (sin permiso no pasa; otro programa ni manda paquetes ni se hace el servicio); INFO; LISTA de un disco con Joliet (la ñ); COPIAR 1 MB; **COMPROBAR: el disco entero leído por DMA es igual que la imagen, con el mismo SHA-256 que en el anfitrión**; IMAGEN en un disco que no se graba: lo dice y no lo toca; BORRAR: no es regrabable; SACAR y METER; MGRABAR dentro de Hispa-64 (180 bien); el arranque entero en orden; sin disco; sin lector (`-nodefaults`), sin GRABAD |

### La prueba en el Asus: Grabar-1

`Pruebas/Pendientes/ASUS-GL553V/Grabar-1/`: la memoria USB (como Camara-3),
con `PRUEBA.ISO` (una imagen de unos 60 MB con un LEEME, en la unidad
PRUEBAS) y el LEEME en llano. **Lo primero no gasta discos**: al arrancar,
GRABAD apunta en ARRANQUE.TXT qué es la unidad y qué sabe grabar (GET
CONFIGURATION), y Carlos abre «Grabar disco» con el CD de música puesto (el
de la prueba CD-musica) y luego sin disco. Solo después, con un CD-R virgen
(y, si tiene, un DVD-R), grabar PRUEBA.ISO, mirar «Grabado y comprobado:
correcto» y leer el CD en Windows. El teclado español, en el Bloc de notas.

### Lo que no está (y las etapas 4 y 5)

- **Los discos de datos en Archivos.** Se leen por la orden GRABAR (LISTA y
  COPIAR); que salgan como una unidad más en Archivos pide un sistema de
  archivos de solo leer en el núcleo (ISO 9660/Joliet/UDF sobre los
  sectores de 2048 del lector, con el cambio de disco) o un puente del VFS
  al servicio: va con la etapa 4. UDF 2.50 (los BD con «metadatos») aún
  no: esos discos se leen por su ISO 9660 si lo llevan.
- **El CD de música** (READ CD, la extracción digital) tampoco, aunque el
  transporte ya está.
- **Cancelar a mitad** de una grabación no se deja (el disco no valdría);
  sí cerrar la ventana: el disco se graba hasta el final.
- **Ninguna grabación de verdad aún**: todo lo de arriba es con la
  grabadora de mentira y el lector de QEMU. Lo que más puede dar guerra en
  la GUE1N: el pliego del SAO (si la unidad lo rechaza, `GRABAR IMAGEN
  --tao` graba pista a pista), los tiempos de la calibración del láser (la
  primera escritura puede tardar segundos: el plazo es de 60 s), y las
  esperas largas de cerrar (hasta 40 minutos un DVD+R DL).

**Etapa 4 (planificada): grabar un disco de datos de archivos y carpetas.**
1. Hacer la imagen por dentro, sin archivo intermedio: un generador de ISO
   9660 (nivel 3, para archivos de más de 4 GB en trozos) con **Joliet**
   (nombres de hasta 103 letras, con ñ y tildes) y **Rock Ridge** (permisos
   y enlaces para Linux), y **UDF 1.02** puente (el mismo árbol, los mismos
   datos: lo leen Windows, macOS y los reproductores) para DVD y BD; el
   árbol de carpetas en memoria, los sectores de las carpetas y de cada
   archivo calculados antes, y luego se va escribiendo «al vuelo» por el
   mismo `mmc_graba` (su lector de la imagen pasa a ser el generador).
   Pruebas: genisoimage/xorriso y discofs.c leen lo hecho; `isoinfo -d`.
2. La ventana: «Grabar archivos» (arrastrar desde Archivos o elegir), con
   lo que ocupa contra lo que cabe, el nombre del disco, y la misma
   pregunta y la misma barra; la orden `GRABAR DATOS carpeta`.
3. Los discos en Archivos: el sistema de archivos de solo leer del núcleo
   (con discofs.c pasado a Castel o el puente del VFS al servicio), con el
   aviso de «disco nuevo» (GET EVENT STATUS NOTIFICATION) y expulsar desde
   Archivos.

**Etapa 5 (planificada): el Blu-ray completo y los discos de varias sesiones.**
1. Blu-ray: BD-R con formato (zona de repuesto, «defect management»: FORMAT
   UNIT 00h/32h con su lista) o sin él (lo de hoy), el modo POW de BD-R
   (pseudo-sobrescritura), BD-R DL/TL/QL (BDXL: 50, 100 y 128 GB), UDF 2.50
   con el archivo de metadatos (lo que lleva cualquier BD de datos), y la
   velocidad (SET STREAMING con las de GET PERFORMANCE).
2. Varias sesiones: añadir a un disco abierto (CD-R/RW TAO con multisesión
   01b; DVD+R/BD-R con CLOSE SESSION 010b sin cerrar el disco; DVD-R en
   incremental, tipo 0 con el tamaño de enlace), el ISO 9660 de la nueva
   sesión que enlaza con el de la anterior (las carpetas viejas copiadas y
   las nuevas añadidas), y la lectura de la última sesión (READ TOC, forma 1).
3. La ventana: «Añadir al disco» (si el disco está abierto) y «Cerrar el
   disco»; en un DVD+RW/BD-RE, hacer crecer el ISO en el sitio (como
   growisofs).
Para la 5 hace falta una grabadora de Blu-ray en el taller (la del Asus no
lo es).


## 75. El «Acerca de Hispa-64» (09/12/2026, rama `h64-acerca-de`)

Carlos (09/12): «He entrado en Hispa-64 y le he dado a Ayuda › Acerca de.
No sale el cuadro con mi nombre». **Por qué no salía**: Hispa-64 no tenía
«Acerca de» del sistema. El menú Inicio no tenía «Ayuda» (lo más parecido,
«Acerca de este equipo», solo salía buscando, y abría Ajustes: una lista de
filas, no un cuadro); Ajustes › Acerca de este equipo tampoco tenía un
cuadro (el copyright iba en una fila, «Derechos»); y los «Acerca de» de los
programas no eran iguales: los accesorios y la Oficina 64 decían «Es
software libre: GPL-2.0 o posterior» (no la línea de Carlos tal cual),
Pluma decía «de Hispa-Pentium (32 bits)», Cuentas partía la línea en dos,
el Mirador solo la ponía en la barra de abajo (sin punto final) y el
Reproductor ni siquiera llevaba el nombre de Carlos (un aviso abajo).

### ACERCA, el cuadro del sistema

`programas/accesorios/acerca.c` (con los accesorios: `hazaccesorios.sh`),
como el «Acerca de Hispa-Pentium» de `escritorio.cas` y el «winver» de
siempre, con más: arriba la franja azul del escritorio con el emblema (el
disquete del botón Inicio con «64»), «Hispa-64» en grande, «Versión X, del
D de MES de AAAA» (la de `uname`; la fecha, la de la compilación) y «El
sistema de 64 bits de la familia Hispa-DOS»; el equipo (nombre, procesador
con los que hay en marcha, memoria con la libre), cada dato con su nombre
delante; los derechos en su recuadro y en negrita, en un renglón si cabe
(si no, partidos por la frase, nunca a media): «Copyright (C) 2026 Carlos
Sanz y contribuidores. GPL-2.0 o posterior.»; y «Copiar los datos» (al
portapapeles) y «Aceptar» (Intro, Espacio o Esc). Sin el escritorio (la
consola) o con `--texto`, lo mismo escrito. Se abre:

- menú Inicio › **Ayuda** (botón nuevo, abajo al lado de Consola; si no
  cabe, arriba con Configuración) › «Acerca de Hispa-64» (y «Acerca de este
  equipo (Ajustes)»); y buscando «acerca», «winver», «versión», «licencia»;
- Ajustes › Acerca de este equipo › **«Acerca de Hispa-64…»** (la primera
  fila);
- la orden **`acerca`** (o `winver`) de ORDENES: en la consola, escrito; en
  el Terminal, el cuadro.

### Los «Acerca de» de los programas

`programas/comun64/acerca64.h` (solo cabecera): `H64_COPYRIGHT`, la línea
tal cual; `h64_version()`; y `h64_acerca_texto()`, el texto de todos
(«NOMBRE, de Hispa-64 VERSIÓN.», lo que hace, la línea, lo de más). Lo usan
`ap_acerca` (Calculadora, Reloj, Mapa de caracteres, Bloc de notas, Lector
de PDF, Presentaciones, Publicaciones, Datos, Facturas y Termómetro; título
«Acerca de NOMBRE», y el cuadro se ensancha para que la línea quepa
entera), Pluma, Cuentas y Pintura (con `OFI_HOY`: en Hispa-Pentium siguen
igual), Archivos, Correo (el cuadro, «Acerca del Correo»), Terminal, y el
Mirador y el Reproductor, que ahora tienen un cuadro con «Aceptar».

### Cómo se ha probado

`pruebas_acerca64.sh PROGRAMAS` (QEMU, en el PC de Albinyana; con `SIN_KVM=1`, que el KVM de WSL2 colgaba 3 de 4 arranques): la consola
(«acerca» y «winver»), Inicio › Ayuda › Acerca de Hispa-64, buscar
«winver», Ajustes y el Terminal, y en oscuro; y `pruebas_accesorios.sh`,
apartado 6 (ACERCA en el anfitrión con ASan, y el «Acerca de la
Calculadora»). Las capturas, en el FTP: `HispaDOS/Estudios/Hispa64-acerca-de/`.


---

## 76. Leer los discos de Linux: ext2, ext3 y ext4 (09/12/2026, rama `h64-ext4`)

(La sección 75 es la de la cámara, en la rama `hispa64-camara`.)

Carlos (09/12, con el estudio de SOMA delante, `Estudios/SOMA-aprovechar.md`):
«Vamos con todo»; y la regla: **el código de SOMA se estudia fuera del
repositorio y se reescribe; nunca entra**. Esto es leer los discos y las
memorias formateados en Linux (el Mac Nº3 de Carlos lleva Linux Mint), **de
solo leer**: abrir Mi equipo, entrar en el disco de Linux y abrir los
documentos. Escribir en ext4 no entra (ni está empezado).

Escrito desde cero con la documentación pública del formato (kernel.org,
`Documentation/filesystems/ext4`: «Data Structures and Algorithms»). No
lleva código de Linux ni de e2fsprogs (que solo hacen de juez en las
pruebas: `mke2fs`, `e2fsck` y `debugfs`), ni de SOMA: de su `src/core/ext4.c`
(MIT) se ha tomado **la idea** de tener la lógica separada del sistema para
probarla en un PC. El diseño es otro: el de SOMA va por rutas y con
retrollamadas, reproduce el diario en la memoria y no mira sumas ni usa el
índice de las carpetas; el nuestro va por inodos y con galletas (lo que pide
un VFS), comprueba todas las sumas, usa el htree y lee los datos en línea, y
no reproduce el diario.

### Los módulos

| Archivo | Qué |
|---|---|
| `ext464.cas` (Ext464) | **la lógica entera**, por números de inodo, sin saber nada del VFS: montar, los grupos, los inodos, el mapa de bloques (extents y el clásico), las carpetas (en lineal y por el índice), los datos en línea, los enlaces simbólicos, las sumas. Solo importa `Discos64` (`cb_lee`: no conoce ninguna función de escribir) y `Monton64` |
| `extvfs64.cas` (ExtVfs64) | lo que pide el VFS: la clase de montaje `FS_EXT` (5), un `Nodo` por inodo (la clave, su número; la raíz, 0, que es el inodo 2), buscar, leer, listar, lo de los enlaces, y lo que es de Linux pero no se puede leer |
| `vfs64.cas` | la clase `FS_EXT` en buscar, leer y listar; el montaje (FAT, exFAT, NTFS y, si no, ext); `statfs` (`EXT4_SUPER_MAGIC`; `f_spare[0]` = 1 si Linux no lo cerró bien, `f_spare[1]` = 2, 3 o 4); la etiqueta; y los enlaces simbólicos de los discos de Linux: `getdents64` da `DT_LNK`, `lstat` da `S_IFLNK` y `readlink` lo que dicen (`ext_enlace`) |
| `sistema.cas` | `readlink` también mira los discos de Linux (antes solo los enlaces de `/tmp`) |
| `partes64.cas` | la ficha de Discos (la llamada 602): «ext2/3/4» y «de Linux: solo se lee»; y, sin ruta, las particiones de Linux que no se pueden leer, con su porqué |
| `programas/equipo/` | Mi equipo: «Disco de Linux», «ext4 (Linux) · sata0p2 · solo leer», las propiedades; y una ficha para cada partición de Linux que no se puede leer (abajo) |
| `programas/ext4/` | las pruebas de fuera: `e4mira.cas` (E4MIRA), `anfitrion/` (el disco y el montón de mentira), `hazext4.sh`, `hazext4.py` |
| `programas/ext4prb.c` | EXT4PRB: las pruebas desde un programa, dentro de Hispa-64 |
| `pruebas_ext464.sh`, `pruebas_ext464_qemu.sh` | las pruebas (abajo) |

### Lo que se lee

- **El superbloque** (con su suma si hay `metadata_csum`), las revisiones 0 y
  1, **bloques de 1, 2, 4... hasta 64 K**, **inodos de 128 en adelante**
  (256 es lo normal; hasta el tamaño del bloque).
- **Los descriptores de grupo** de 32 y de 64 octetos (`64bit`), con
  `flex_bg` (para leer no cambia nada: la tabla de inodos está donde dice el
  descriptor) y con `meta_bg` (los descriptores repartidos por el disco: con
  `sparse_super`, las copias en el grupo 0, el 1 y las potencias de 3, 5 y
  7); su suma, crc32c con `metadata_csum` o crc16 con `uninit_bg`.
- **Los inodos**, con su suma (las dos mitades, si el inodo es de los
  grandes); tamaños de 64 bits (archivos de más de 4 GB); la hora con los
  bits de más de 2038.
- **El mapa de bloques de ext4**: el árbol de *extents*, hasta 5 niveles, con
  la suma de cada bloque del árbol; las tiradas pedidas y sin escribir
  (*uninit*) se leen a cero. **Y el clásico de ext2 y ext3**: los 12
  directos y los indirectos sencillo, doble y triple. Los huecos de los
  archivos dispersos, a cero. La última tirada vista se guarda, para leer
  seguido sin volver a bajar por el árbol.
- **Las carpetas**: en lineal (con la suma de cada bloque: su cola de 12
  octetos) y, las grandes, **por su índice (htree)**: el «hash» half-MD4 del
  nombre, con signo o sin él según diga el volumen, con la semilla del
  superbloque; uno, dos o tres niveles; la suma de cada bloque del índice.
  **Si el índice no da con el nombre, se mira en lineal**: un índice roto, o
  uno con un «hash» que aquí no se sabe (TEA, el antiguo, SipHash con
  `casefold`), nunca esconden un archivo. Los nombres, tal cual: UTF-8, hasta
  255 octetos, con mayúsculas y minúsculas distintas (como en Linux).
- **Los datos en línea** (`inline_data`): los archivos y las carpetas
  pequeños que van dentro del inodo (en `i_block` y en el atributo
  `system.data`).
- **Los enlaces simbólicos**: los cortos (dentro del inodo) y los largos (en
  un bloque). Al abrir o entrar **se siguen dentro del volumen** (los
  absolutos, desde su raíz: en el disco de un Linux, `/usr/bin` es su
  `/usr/bin`), con tope: 40 saltos por búsqueda y 8 anidados. Y **se dicen**:
  `getdents64` da `DT_LNK`, `lstat`, `S_IFLNK` y `readlink`, lo que dice el
  enlace; así los programas que recorren carpetas (copiar una carpeta
  entera, buscar) no entran por ellos ni dan vueltas con los que apuntan
  hacia arriba. Uno que no lleva a nada de ese volumen: «no existe».
- Con `bigalloc`, `huge_file`, `large_dir`, `casefold` (los nombres se
  buscan tal cual), `metadata_csum_seed`, `sparse_super2`, `mmp`: se lee
  igual.
- Los dispositivos, tubos y enchufes de Linux se ven en la lista y no se
  abren (EACCES).

### Lo que no

- **Escribir. Nada.** El montaje es siempre de solo leer: el VFS da `EROFS`
  antes de llegar al módulo, y el módulo no tiene con qué escribir.
- **El diario no se reproduce** (ni en el disco ni en la memoria). Un
  volumen que Linux no cerró bien (`needs_recovery`: se apagó de golpe, o
  está hibernado) **se monta igual y se avisa** (en el arranque, en Mi
  equipo y por `statfs`): puede faltar lo último que se escribió, o verse
  alguna carpeta a medias. Lo arregla arrancar ese Linux una vez.
- **Lo cifrado**: una partición con LUKS, o un ext4 con carpetas cifradas
  (`encrypt`, fscrypt). **LVM** (lo que pone el instalador de Mint si se
  elige «LVM» o «cifrar el disco»). Tampoco: comprimido, el diario en otro
  disco, `dirdata`, ni ninguna función «incompat» que no esté en la lista de
  arriba. Nada de eso cuelga ni se monta a medias: **se dice**. En el
  arranque («/sata0p3: de Linux, sin montar: cifrado (LUKS): no se puede
  leer»), en Discos y en **Mi equipo**, con una ficha «Partición de Linux»
  con el porqué, que al abrirla lo explica.
- Los atributos extendidos, las ACL, los dueños y los permisos de Linux: no
  se miran (se lee todo lo que hay, como desde un Linux arrancado de un CD).
- btrfs, XFS, ZFS: no son esto.

### Un disco hecho para romper

Cada número que viene del disco (tamaños, sitios, cuentas, niveles, largos)
se mira antes de usarlo, y cada bucle tiene tope (los niveles del árbol, los
saltos de los enlaces, lo que mide una carpeta: 1 GB). Una suma que no
cuadra no se da por buena: ese inodo no se abre, y ese bloque de carpeta se
salta (lo demás de la carpeta se sigue viendo). Como la lógica no depende
del núcleo, se castiga fuera (abajo): cientos de miles de imágenes
estropeadas en los octetos que de verdad se leen, la mitad sin hacer caso de
las sumas para llegar más adentro.

### Las pruebas (`pruebas_ext464.sh`)

**En Linux**: E4MIRA es `ext464.cas` (el mismo archivo del núcleo) como
programa de Linux («modelo linux64»), con un `Discos64` de mentira (la
imagen, en la memoria) y un `Monton64` de mentira que pega cada memoria a
una página prohibida (un octeto de más, y el programa cae en seco: lo que
hace ASan con el C) y cuenta las que quedan sin soltar.

- 23 variantes de imagen hechas con `mke2fs -d` sobre un archivo
  (sin ser root y sin montar nada) y repasadas con `e2fsck -fn`: ext4 con
  bloques de 1, 2, 4 y 64 K; inodos de 128, 256, 512 y 1024; sin
  `metadata_csum` (crc16), sin `64bit` ni `flex_bg`, sin *extents* ni
  diario, con `inline_data`, `bigalloc`, `meta_bg`, `metadata_csum_seed`,
  `casefold`, `sparse_super2` y `large_dir`; ext3 (4 K y 1 K); ext2 (4 K,
  1 K y la revisión 0); y dos con un archivo de 4,3 GB casi vacío (el
  indirecto triple con bloques de 4 K, y los tamaños de más de 32 bits).
- El árbol de prueba (2.914 entradas): archivos de todos los tamaños de
  frontera (lo que cabe en el inodo, un bloque, los 12 directos, el
  indirecto sencillo y el doble), dispersos (66 MB con tres trozos; todo
  hueco; un hueco al final), uno troceado en 1.100 trozos (el árbol de
  *extents* con tres pisos con bloques de 1 K), una carpeta de 2.640
  nombres (el índice, de dos niveles con bloques de 1 K), nombres con ñ,
  acentos, un emoji y de 255 octetos, 18 carpetas una dentro de otra,
  enlaces duros, un tubo, y 21 enlaces simbólicos (cortos, de 59 octetos,
  largos, de 900, en cadena, en bucle, absolutos, a carpetas, por otra
  carpeta enlazada, hacia arriba de la raíz, a nada, a través de un
  archivo).
- **El árbol entero tiene que salir igual que lo que se metió**: cada
  nombre, su clase, su tamaño y el CRC-32 de lo leído (el de zlib, por otro
  camino), lo que dice cada enlace y a qué lleva. Y cada nombre se busca
  además por su nombre: el índice se usa de verdad (2.642 de 2.642 por el
  índice en ext4; lo dice `debugfs` también).
- Los retoques (`hazext4.py toca`, con las sumas rehechas en Python, por
  otro camino): sin cerrar; cifrado; una tirada «sin escribir» (se lee a
  cero); un inodo y un bloque de carpeta con la suma rota (no se dan por
  buenos y lo demás se ve); algo que no es ext; una imagen cortada.
- **El castigo**: cada imagen (las 21 que no llevan el archivo de 4,3 GB),
  estropeada 2 × `EXT4_VUELTAS` veces (dos semillas; 10.000 veces si no se
  dice otra cosa), de 1 a 6 cambios cada vez en octetos de los que se leen (un octeto al azar, un
  bit, 0, 0xFF, más 1, o un número de 32 bits de los que hacen daño),
  montada y recorrida entera, y devuelta a como estaba. Ni una caída, ni un
  cuelgue, ni memoria sin soltar; y al final el árbol sale como al
  principio.

**En QEMU** (KVM), el núcleo entero con cinco discos de Linux (un NVMe con
GPT: ext4 de 4 K, una partición con LUKS y otra de LVM; un SATA con MBR:
ext3 de 1 K y un ext4 cifrado; un SATA sin tabla: ext2; un SATA con un ext4
sin cerrar; una memoria USB: ext4 con datos en línea), **arrancado con
«escribir»**: lo que dice el arranque; EXT4PRB (por `statfs`, lo que es cada
uno; crear, abrir para escribir, cortar, borrar, renombrar, enlazar y
`rmdir` dan `EROFS`; `pread` al final de uno disperso); el árbol entero de
cada uno visto desde un programa (`getdents64` de 600 en 600 octetos,
`lstat`, `readlink`, `stat`, leer), igual que lo que se metió; y los cinco
discos, **iguales octeto a octeto** después (md5sum).

### Cómo ha salido

| Dónde | Qué | Resultado |
|---|---|---|
| PC de Albinyana, en Linux (`EXT4_SOLO=linux EXT4_VUELTAS=10000`) | las 23 variantes (el árbol entero de cada una, igual), el índice, los retoques y el castigo | **61 bien, 0 mal**; **420.000 imágenes estropeadas** (20.000 por cada una de las 21) sin una caída, un cuelgue ni memoria sin soltar |
| PC de Albinyana, en QEMU con KVM (`EXT4_SOLO=qemu`) | el núcleo con los cinco discos de Linux, LUKS, LVM y el ext4 cifrado; EXT4PRB | **12 bien, 0 mal**: los cinco árboles (2.914 entradas; 2.913 en el de datos en línea) iguales, EROFS en todo lo que escribe, «Hispa-64 etapa 11: todo en orden», y los discos sin un octeto cambiado |
| Servidor, en el anfitrión (ASan y UBSan) | `programas/equipo/pruebas_anfitrion.sh` (Archivos y Ajustes, con la prueba nueva de las particiones que no se leen) | **13 bien, 0 mal** |
| Servidor, QEMU con KVM y OVMF | la imagen de la memoria del Mac, con un disco «como el del Mint» | Equipo, entrar, abrir un documento, el teclado; el disco, igual (abajo) |

Lo que **no** se ha pasado: la batería entera de Hispa-64 (`pruebas.sh`, unas
3 horas en el PC) con este núcleo; `pruebas_ext464.sh` ya está enganchada en
ella. Lo que toca del VFS de siempre es poco (el montaje prueba ext cuando
no es FAT, exFAT ni NTFS; `lstat` y `readlink` miran los discos de Linux
solo si la ruta cae en uno), pero hay que pasarla antes de juntar la rama.

Un hallazgo de paso: `mke2fs -d` con `inline_data` guarda mal el tamaño de
un archivo pequeño con un hueco detrás (pone 4096 donde eran 3 MB; `debugfs`
dice lo mismo que nosotros): ese archivo queda fuera de la comparación en
las dos variantes con datos en línea. Y DeepSeek, de abogado del diablo
sobre `ext464.cas`: preguntado dos veces, no llegó a contestar (se le acabó
el cupo razonando); no hay nada suyo que apuntar.

### La memoria para el Mac Nº3

`Pruebas/Pendientes/MacBook-Air-2012/Ext4-1/` (en el FTP): la imagen USB
(`hispa64-ext4-mac3.zip`, 512 MB al grabarla), `LEEME.TXT`, la suma y tres
capturas de cómo debe verse. Es la imagen de la 0.16.4 con este núcleo y
este Archivos: `COMPRIMIR=1 MULTIMEDIA=1 JUEGOS=1 SOLO_USB=1
NUCLEO_DE=<el núcleo ensamblado en el PC de Albinyana, con HISPA64.SIM
rellenado a 1052672> imagen.sh SALIDA`, hecha en el servidor (GRUB 2.12,
como las publicadas) con el `build/` de la 0.16.4.

Comprobada en QEMU (KVM, OVMF, la imagen como memoria USB en el xHCI y un
disco SATA «como el del Mint»: GPT con su partición EFI, un ext4 con
`/home/carlos/Documentos` y una partición con LUKS): el escritorio;
Archivos › Equipo enseña «Disco de Linux · ext4 (Linux) · sata0p2 · solo
leer» y «Partición de Linux · cifrado (LUKS): no se puede leer»; se entra en
`/sata0p2/home/carlos/Documentos`; se abre con Notas una carta a través de
una carpeta enlazada (`Escritorio/Mis_documentos -> ../Documentos`); el
teclado español (ñ, \, @ y € con un teclado USB); y el disco, igual octeto
a octeto después (md5sum).

En el Mac de verdad no se ha probado nada todavía, y **Hispa-64 no había
arrancado nunca en ese Mac**: el AHCI es el de Intel (8086:1E03) y el USB,
xHCI de Intel con los puertos pasados del EHCI (lo que ya hace
`xhci64.cas`), pero el firmware de Apple, su teclado y su trackpad están
por ver. El LEEME lo dice y pide el `ARRANQUE.TXT`.

### Lo que queda

- Reproducir el diario en la memoria (para los volúmenes sin cerrar): está
  estudiado (SOMA lo hace) y no hecho.
- Los «hash» TEA y el antiguo del índice (hoy esas carpetas van por lo
  lineal: se leen bien, más despacio).
- En el taller: el Mac Nº3 (MacBook Air 2012 con Linux Mint), con la
  memoria de `Pruebas/Pendientes/MacBook-Air-2012/Ext4-1/`.
- Llevarlo a Hispa-Pentium (la lógica vale; falta su VFS).


## 75. La retrocompatibilidad de la oficina: Hispa-64 abre los documentos de todas las gamas anteriores (09/12/2026, rama `h64-oficina-retro`)

Decisión de Carlos (09/12/2026): «Retrocompatibilidad con todos los sistemas
operativos, del más antiguo al más nuevo. Los más nuevos son los que heredarán la
retrocompatibilidad, que son los más completos». Cada programa de oficina de una
gama abre (y pasa a su formato al guardar) los documentos de **todas** las gamas
anteriores: Hispa-8086 → Hispa-386 → Hispa-486 → Hispa-Pentium → Hispa-64.
Hispa-64, la más nueva, lo hereda todo.

Son los **mismos fuentes** que en Hispa-Pentium (rama `oficina-pentium`; allí,
docs/PENTIUM.md, «La retrocompatibilidad de la oficina»), escritos una vez:

| Programa de Hispa-64 | Abre además | Lector (el mismo de Hispa-Pentium) |
|---|---|---|
| Pluma | los `.PLU` de PLUMA de Hispa-8086 y los `.TXT` de DOS en la página 858 (los `.PLU` de Hispa-386 y de Pluma 2 ya los abría) | `oficina/pluma/f_plu86.c` |
| Cuentas | los `.CTA` y `.DIF` de CUENTAS de Hispa-8086 (los `.HOJ` de Hispa-386 y de Cuentas 2 ya los abría) | `oficina/cuentas/f_cta.c` |
| Presentaciones | los `.PRE` de Hispa-386 y Hispa-486 | `oficina64/lamina_386.c` |
| Publicaciones | los `.PUB` de Hispa-386 y Hispa-486 | `oficina64/lamina_386.c` |
| Datos | los `.BDD` (con su diario `.BDJ`) de Hispa-386 y Hispa-486, a SQLite | `oficina64/datos_bdd.c` |
| Facturas | el `FACTURAS.DAT` de Hispa-386 y Hispa-486, y los `.FAC` de Facturas 2 de Hispa-Pentium con lo que traen de allí (versión 3) | `oficina64/facturas_386.c` |

Lo común (las firmas de los formatos, la página 858, la paleta de Hispa Ventanas,
los tipos de letra de Hispa-386) está en `oficina/comun/retro.h`. Los documentos
de la oficina 2 de Hispa-Pentium (`.HPRE`, `.HPUB`, `.SQLITE`, `.FAC`) son los
mismos formatos de aquí.

### Las reglas

- El formato se conoce por lo de dentro, no por la extensión.
- Se convierte en la memoria al abrir; al guardar, el cuadro «Guardar en el
  formato nuevo» (lo de serie), «Guardar como...» o Cancelar; va a un archivo
  nuevo a su lado. **El original no se toca nunca.** Datos, que no tiene
  «Guardar», pregunta al abrir y hace `NOMBRE.sqlite`.
- **Las facturas: nada se pierde ni se renumera**: cada emitida, con su número
  tal cual y sus importes al céntimo; las series siguen donde iban y con sus
  cifras («2026-003»); las de número puesto a mano o repetido, a una serie de
  «las de antes» que no admite nuevas; las recibidas, a las recibidas del
  libro; el IVA incluido se conserva. El libro se escribe «HISPA-FACTURAS 3»
  solo si lleva algo de eso. Un `.FAC` que ya esté no se pisa nunca.
- Se lee sin fiarse: un archivo cortado o malformado da un aviso en español,
  nunca un cuelgue.
- **Archivos** (Mi equipo, `equipo/eq_hace.c`) abre cada documento de la oficina
  con su programa: `.HPRE`, `.ODP`, `.PPTX` y `.PRE` con Presentaciones; `.HPUB`
  y `.PUB` con Publicaciones; `.SQLITE`, `.DB` y `.BDD` con Datos; `.FAC` y
  `FACTURAS.DAT` con Facturas; `.CTA` y `.DIF` con Cuentas.

### La tabla de compatibilidad

Lo que cada programa de oficina de cada gama **lee** y **escribe** (en negrita, lo
que entra con esta tanda). «←» es «abre los documentos de». La oficina de
Hispa-386 y la de Hispa-486 es la misma (rama `hispados-0.9`); la de Hispa-Pentium
1.x es Pluma 2, Cuentas 2 y Pintura 2 más la de Hispa-386 por HVPRUN.

| Programa | Hispa-8086 (0.18) | Hispa-386 / 486 (0.9.37) | Hispa-Pentium 1.x (hasta 0.8.22) | Hispa-Pentium 2.0 (0.8.23) | Hispa-64 |
|---|---|---|---|---|---|
| **Textos** | PLUMA: `.PLU` («PLUMA86»), `.TXT` (858), WordStar; exporta `.TXT`, UTF-8, `.RTF` | Pluma: `.PLU` («PLUMA1»), `.TXT` | Pluma 2: `.PLU` (el de 386 + lo suyo detrás), `.ODT`, `.DOCX`, `.RTF`, `.TXT`; PDF | Pluma 2: lo mismo + **`.PLU` de 8086** y **`.TXT` en la 858** | Pluma: lo de Pluma 2 + **`.PLU` de 8086**, **`.TXT` en la 858** |
| **Hoja de cálculo** | CUENTAS: `.CTA`, `.CSV`, `.DIF` | Cuentas: `.HOJ`, `.CSV` | Cuentas 2: `.HOJ` (el de 386 + lo suyo), `.XLSX`, `.ODS`, `.CSV`; PDF | Cuentas 2: lo mismo + **`.CTA`** y **`.DIF` de 8086** | Cuentas: lo de Cuentas 2 + **`.CTA`**, **`.DIF`** |
| **Presentaciones** | — | Presentaciones: `.PRE` | la de 386 (HVPRUN): `.PRE` | Presentaciones 2: `.HPRE`, `.ODP`, `.PPTX`; PDF + **`.PRE`** | Presentaciones: `.HPRE`, `.ODP`, `.PPTX`; PDF + **`.PRE`** |
| **Publicaciones** | — | Publicaciones: `.PUB` | la de 386: `.PUB` | Publicaciones 2: `.HPUB`; PDF + **`.PUB`** | Publicaciones: `.HPUB`; PDF + **`.PUB`** |
| **Base de datos** | — | Datos: `.BDD` (+ diario `.BDJ`); `.CSV` | la de 386: `.BDD` | Datos 2: `.SQLITE`, `.DB`; `.CSV`; PDF + **`.BDD` (con su `.BDJ`)** | Datos: `.SQLITE`, `.DB`; `.CSV`; PDF + **`.BDD` (con su `.BDJ`)** |
| **Facturas** | — | Facturas: `FACTURAS.DAT` (v1 y v2); exporta `.TXT`, `.CSV` | la de 386: `FACTURAS.DAT` | Facturas 2: `.FAC` (texto; **versión 3**: series con sus cifras, serie de las de antes, IVA incluido, recibidas); PDF, `.CSV` + **`FACTURAS.DAT`** | Facturas: `.FAC` (**y la versión 3**); PDF, `.CSV` + **`FACTURAS.DAT`** |
| **Lector de PDF** | — | Lector: `.PDF` | Hispa-PDF, el de 386 | Lector 2: `.PDF` | Lector: `.PDF` |
| **Dibujo** | — | Pintura: `.BMP` | Pintura 2: `.PNG`, `.JPG`, `.BMP`, `.GIF`, `.PCX`, `.ICO`, `.TGA` | lo mismo | Pintura: lo mismo |
| **Notas** | EDITAR: `.TXT` | Bloc: `.TXT` | Bloc: `.TXT` | lo mismo | Notas y Bloc: `.TXT` |
| **Agenda** | — | — | Agenda: `.ICS`, `.VCF` | lo mismo | Agenda: `.ICS`, `.VCF` |

Y por gamas, **antes** y **después** de esta tanda (✓ lo abre; — no lo abría):

| Documentos de... | en Hispa-Pentium, antes | en Hispa-Pentium, después | en Hispa-64, antes | en Hispa-64, después |
|---|---|---|---|---|
| Hispa-8086: `.PLU` de PLUMA | — (como texto, con los códigos a la vista) | ✓ Pluma 2 | — | ✓ Pluma |
| Hispa-8086: `.TXT` en la 858 | a medias (Á, Í, Ó, Ú y € salían como rayas) | ✓ Pluma 2 | a medias | ✓ Pluma |
| Hispa-8086: `.CTA` y `.DIF` de CUENTAS | — (el `.CSV`, sí) | ✓ Cuentas 2 | — | ✓ Cuentas |
| Hispa-386/486: `.PLU` y `.HOJ` | ✓ Pluma 2 y Cuentas 2 | ✓ | ✓ | ✓ |
| Hispa-386/486: `.PRE` | solo con el programa de 386 (HVPRUN) | ✓ Presentaciones 2 | — | ✓ Presentaciones |
| Hispa-386/486: `.PUB` | solo con el de 386 | ✓ Publicaciones 2 | — | ✓ Publicaciones |
| Hispa-386/486: `.BDD` (+ `.BDJ`) | solo con el de 386 | ✓ Datos 2 (a SQLite) | — | ✓ Datos (a SQLite) |
| Hispa-386/486: `FACTURAS.DAT` | solo con el de 386 | ✓ Facturas 2 (nada se renumera) | — («se abre con aquel programa») | ✓ Facturas |
| Hispa-386/486: `.BMP` de Pintura | ✓ Pintura 2 | ✓ | ✓ | ✓ |
| Hispa-Pentium 1.x: `.PLU`, `.HOJ` de Pluma 2 y Cuentas 2 | (los suyos) | (los suyos) | ✓ | ✓ |
| Hispa-Pentium 2.0: `.HPRE`, `.HPUB`, `.SQLITE` | (los suyos) | (los suyos) | ✓ (los mismos formatos) | ✓ |
| Hispa-Pentium 2.0: `.FAC` versión 3 (con lo que trae de 386) | — | (el suyo) | — | ✓ Facturas |

Lo que queda **sin cerrar**: en la gama de en medio, la oficina de Hispa-386 y
Hispa-486 (ensamblador, módulos .HVP) todavía no abre los `.PLU` ni los `.CTA` de
Hispa-8086 (sí sus `.TXT` y sus `.CSV`, que aquellos programas exportan); los
documentos de WordStar que abría PLUMA de Hispa-8086 (`/W`) no son un formato
de la familia y no se leen; y los programas de BASIC (`.BAS`) no son de oficina.

### Las pruebas

- **En el anfitrión, con ASan y UBSan** (`castel/nucleo32/oficina/retro/pruebas_retro.sh`,
  43 comprobaciones; las mismas de Hispa-Pentium, con la Oficina 64 de
  `hazoficina64.sh ... asan`): los documentos de verdad de Hispa-8086 0.18 y de
  Hispa-DOS 0.9.37 (`retro/muestras`, hechos con aquellos programas en QEMU)
  contra lo que exportaron aquellos programas y contra un lector aparte de cada
  formato, en Python (`retro/lee_viejos.py`); los de la oficina 2 de
  Hispa-Pentium (`muestras/hispa-pentium`); la pregunta al guardar y el
  original octeto a octeto; y más de 2.300 archivos estropeados sin un cuelgue
  ni un aviso de ASan.
- **En QEMU** (`castel/nucleo64/pruebas_retro64.sh PROGRAMAS SALIDA`; q35, UEFI):
  cada programa abre su documento viejo de un disco FAT32, Guardar pregunta
  «Guardar en el formato nuevo», y lo guardado se mira desde fuera; en Pluma se
  escribe «Año 2026: ñ, \ y @» con el teclado español.

### Lo que falta

- Las facturas recibidas se conservan en el libro, se ven con el botón
  «Recibidas» de Archivo (con su total; «Pagada o pendiente»; «Exportar CSV») y
  salen con `--recibidas`; lo que Facturas aún no hace es apuntar recibidas
  nuevas ni cambiar sus líneas (aquel Facturas sí).
- La oficina de Hispa-386 y Hispa-486 no abre aún los `.PLU` ni los `.CTA` de
  Hispa-8086 (no es de esta rama).


## 77. El aviso de las actualizaciones: el vigía de ACTUALIZAR (10/12/2026, rama `h64-aviso-actualizar`)

(Las secciones 75 y 76 las usan otras ramas: `h64-acerca-de`,
`h64-oficina-retro`, `hispa64-servidor`, `hispa64-camara`, `hispa64-wddm` y
`h64-ext4`; aquí se salta para no chocar al juntarlas.)

Lo pidió Carlos: en Hispa-64 instalado (un MacBook, por ejemplo), que **cada
día** se miren **en segundo plano** las actualizaciones y se **aconseje**
instalarlas. Hasta ahora ACTUALIZAR solo iba si se pedía (Inicio ›
«Actualizar…», Ajustes › Actualizaciones › «Buscar…» o la orden). Sobre la
rama `hispa64-0.16.4` (5749c9bf).

### Las decisiones

- **No es un servicio nuevo, es ACTUALIZAR**: `ACTUALIZAR --vigia`
  (`programas/instalar/vigia.c`, en el mismo programa: la misma clave, el
  mismo curl con BearSSL, la misma lectura del catálogo, sin copiar nada).
  No había un servicio de tareas periódicas que aprovechar (ESCUDOD trae sus
  firmas una vez al día, pero es del Escudo y de SEGURIDAD). Lo arranca
  VENTANAS, como SEGURIDAD, solo si hay `/sistema` (instalado) y
  `/ACTUALIZAR`; uno solo aunque VENTANAS vuelva a arrancar (un socket
  abstracto de candado, «\0hispa-actualizar-vigia»).
- **Cuándo**: a los 20 s de arrancar y luego cada 10 min mira si toca (si
  hace 24 h o más de la última vez, o si el reloj ha ido hacia atrás). Así
  vale lo mismo «una vez al día» que «al arrancar si hace más de un día»,
  sin perderse nada con la suspensión. Si al arrancar aún no hay red (el
  Wi-Fi tarda), mira cada minuto durante los primeros 15.
- **Solo el catálogo**: CATALOGO.TXT y CATALOGO.FIR de donde los baja
  ACTUALIZAR (`https://actualiza.hispados.es/64/`, o `/sistema/ACTUALIZA.URL`).
  La firma Ed25519 con la clave de la familia (huella 3ae4b4b9447dc1c4; con
  `CLAVE_PRUEBA` al compilar, la de las pruebas, como ACTUALIZAR) y la serie:
  ni más baja que la de `/sistema/ACTUALIZA.SER` (la de ACTUALIZAR) ni que
  la última que vio el vigía; si es más alta, la apunta también en
  ACTUALIZA.SER (el suelo contra la vuelta atrás sube antes). Lo compara con
  lo instalado: la versión de la copia en marcha (`/sistema/boot/A|B/VERSION`)
  y los paquetes (`/sistema/paquetes/*/INFO.TXT`). Si el sistema nuevo ya
  está escrito en la otra copia a la espera de reiniciar (grubenv
  `probar=1`), no se cuenta.
- **Los privilegios, separados** (como OpenSSH o ntpd): el vigía empieza
  como uid 0 porque lee el estado de lo instalado (la llamada 600) y apunta
  en `/sistema` (con cuentas, solo lo escribe uid 0). Lo de la red —curl y
  TLS, lo que lee lo que manda otro— lo hace un **hijo sin privilegios**:
  `setgroups(0)`, `setresgid` y `setresuid` a 65534, y comprueba que ya no
  puede volver a 0; le pasa al padre por una tubería solo los octetos del
  catálogo y de la firma (con tope: 1 MB y 4 KB; 240 s de plazo o se le
  para). **La firma la mira el padre antes de leer nada** de lo que dice el
  catálogo. «sinred»: sin más tarjetas que «lo» en `/proc/net/dev` (así
  arranca con «sinred», y sin tarjeta), ni lo intenta; con tarjeta pero sin
  ruta por omisión en `/proc/net/route`, tampoco.
- **El aviso**: el de siempre (la campana; `comun/avisa.c`), del programa
  «Actualizaciones», con el icono de la flecha a la bandeja (forma propia),
  «Hay 1 actualización» o «Hay N actualizaciones», el texto («Hispa-64 0.99.1
  (ahora tiene la 0.16.4) y 1 paquete (hola 1.1). No se baja ni se instala
  nada hasta que lo diga.») y dos botones con su palabra: **«Instalar
  ahora»** y **«Más tarde»**. Nada solo por el color. «Instalar ahora» es
  lo mismo que «Actualizar…» del menú Inicio: con cuentas, la contraseña de
  un administrador (ADMIN, en la pantalla de VENTANAS) y ACTUALIZAR en su
  ventana, que **pregunta antes de bajar el sistema**. Un clic en el aviso
  (no en un botón) **no instala nada**: abre Ajustes › Actualizaciones
  (un clic sin querer no puede poner en marcha una descarga). «Más tarde» lo
  quita; sigue en la lista de hoy.
- **Lo que cambia en VENTANAS** (`avisos.c`): la orden
  `/ACTUALIZAR=--ventana` solo vale de un aviso **del sistema** (uid 0, por
  SO_PASSCRED; de cualquier otro, no se lanza: cualquiera puede mandar un
  aviso) y no se lanza tal cual, sino como «Actualizar…» del menú Inicio
  (`avisos_sistema`); `/AJUSTES=actualizaciones`, a la lista de las órdenes
  de los avisos. Y **`sesion=1`** (campo nuevo de `avisa_dato`): un aviso del
  sistema que llega con la pantalla de entrada se guarda (hasta 4; el de la
  misma clave, sustituido) y sale al entrar alguien. Antes, el que llegaba
  con la pantalla de entrada se perdía al entrar (la lista empieza de cero
  con cada sesión), y el vigía mira a los 20 s de arrancar, normalmente
  antes de que se entre.
- **No repetir**: se apunta **de qué** se avisó (el sistema y los paquetes
  con su versión: «sistema 0.99.1;hola 1.1»), no solo la serie: un catálogo
  nuevo que no trae nada nuevo para este equipo no vuelve a avisar; si sale
  algo más nuevo, sí. Si no hay escritorio para avisar (VENTANAS no está),
  no se apunta y se intenta en la vuelta siguiente.
- **Callado** sin red, con el servidor caído o sin contestar (otra vez
  dentro de una hora); con la firma mala, la serie vieja o algo que no es
  un catálogo de Hispa-64, no avisa de nada y lo apunta con la razón.
- **El ajuste**: Ajustes › Actualizaciones › «Mirar cada día si hay
  actualizaciones» (un interruptor con «Sí»/«No» escrito; encendido por
  omisión) y «La última vez que se miró» (cuándo y qué vio). Es de todo el
  equipo, no de cada usuario, así que cambiarlo pasa por ADMIN (`ACTUALIZAR
  mirar si|no`); el vigía lo lee en cada vuelta.

Lo guardado, en `/sistema` (solo lo escribe uid 0):

| Archivo | Qué |
|---|---|
| `ACTUALIZA.CFG` | `mirar=si|no` (sin él: sí) |
| `ACTUALIZA.AVI` | `mirado=` (segundos desde 1970), `serie=`, `avisado=` (de qué), `avisado_cuando=`, `resultado=` (lo que enseña Ajustes); se escribe en `.nue` y se renombra, con `sync` |
| `ACTUALIZA.REG` | el registro, una línea con la fecha por cosa (a los 64 KB pasa a `ACTUALIZA.RE1`) |

Lo mismo sale por la salida (el puerto serie) con «ACTUALIZAR: vigía: ...».

**Las órdenes** (además de las de la sección 29):

    ACTUALIZAR --vigia            el vigía (lo arranca VENTANAS)
    ACTUALIZAR --vigia --una      mirar una vez, ahora (respeta el ajuste)
    ACTUALIZAR mirar [si|no]      (administrador) encender o apagar el vigía; sin nada, cómo está

### Qué hace

| Archivo | Qué |
|---|---|
| `programas/instalar/vigia.c` (nuevo) | el vigía: cuándo mirar, el hijo sin privilegios, la firma y la serie, lo instalado, el aviso, lo guardado, `ACTUALIZAR mirar` |
| `programas/instalar/actualizar.h` (nuevo) | lo de ACTUALIZAR que usa el vigía |
| `programas/instalar/serie.c`, `prueba_serie.c` (nuevos) | la serie vista (la mayor de .SER y .SNU) y su prueba en el anfitrión |
| `programas/instalar/actualizar.c` | `catalogo_de` (la firma y la lectura, sin red ni ventana), `pon_clave`, `pon_base`; `ultimo_fallo` (la red o el servidor); un 4xx no se reintenta; `--vigia` y `mirar` |
| `programas/instalar/hazinstalar.sh` | vigia.c y avisa.o en ACTUALIZAR |
| `programas/ventanas/avisos.c`, `avisos.h` | `sesion=1` (guardado hasta que entre alguien), `/ACTUALIZAR=--ventana` solo del sistema y por `avisos_sistema`, `/AJUSTES=actualizaciones` |
| `programas/ventanas/ventanas.c` | arranca `ACTUALIZAR --vigia` (instalado); «Instalar ahora» → «Actualizar…» |
| `oficina/comun/avisa.c`, `avisa.h` | el campo `sesion` |
| `programas/ajustes/ajustes.c` | «Mirar cada día si hay actualizaciones» y «La última vez que se miró»; y un arreglo de antes: como la capa «so» ignora SIGCHLD, `waitpid` del hijo de ADMIN daba ECHILD y Ajustes se quedaba en «aún está abierto lo de antes» (no volvía a leer nada; tampoco con «Buscar…» o la hora por Internet): ahora, con ECHILD, lo da por acabado y vuelve a leerlo |
| `programas/ventanas/avisos_prueba.c` | las pruebas nuevas de los avisos (abajo) |
| `programas/instalar/pruebas_aviso.sh` (nuevo) | la prueba en QEMU (abajo) |

### Cómo se ha probado

En el servidor, por la mañana (antes de las 16:30), con KVM y QEMU sin
pantalla (`-display none`), sobre los programas de esta rama (hazlos.sh
incremental, con lo compilado de la 0.16.4) y el núcleo de la 0.16.4 (este
trabajo no lo toca).

- **En el anfitrión** (`avisos_prueba`, ASan y UBSan, por el socket de
  verdad): **25 bien, 0 mal** (eran 19): el aviso de las actualizaciones
  llega; «Instalar ahora» de uid 0 llama a «Actualizar…» del menú Inicio y no
  lanza la orden tal cual; «Más tarde», nada; el mismo aviso mandado por el
  uid 65534: «Instalar ahora» no hace nada; con la pantalla de entrada, el
  de «sesion=1» espera y sale al entrar; uno sin «sesion=1», como antes.
- **En QEMU** (`programas/instalar/pruebas_aviso.sh PROGRAMAS NÚCLEO
  [CARPETA]`): ACTUALIZAR con una clave de PRUEBA hecha al empezar (se mira
  que no lleva la de la familia; la de verdad ni se lee), INSTALAR en un
  NVMe vacío (la usuaria Ana, que pone su contraseña en la primera entrada),
  y luego un arranque por día simulado (`-rtc base=`), con el servidor de
  prueba (`servidor.py`) y catálogos firmados con esa clave y sistemas de
  mentira:

| # | Qué | Resultado |
|---|---|---|
| 1 | sin novedad (el catálogo trae la 0.16.4) | VENTANAS arranca el vigía; el hijo baja como uid/gid 65534; firma buena, serie 100: «al día», sin aviso |
| 2 | al día siguiente, la 0.99.1 | un aviso, «Hay 1 actualización»; llega con la pantalla de entrada, espera y sale al entrar; «Instalar ahora» pide la contraseña de la administradora y abre ACTUALIZAR, que pregunta («Ahora no»): el servidor solo ve el catálogo |
| 3 | otro día, el mismo catálogo | «hay 1 (sistema 0.99.1), las mismas de las que se avisó el 11/12/2026 a las 11:00: no se repite» |
| 3 b | el mismo día, otro arranque | «mirado hace 239 min: la próxima vez, dentro de 21 h» (no baja nada) |
| 4 | otro día, la 0.99.2 | avisa otra vez (uno); un clic en el aviso abre Ajustes › Actualizaciones; la campana con la lista de hoy; ACTUALIZA.SER sube a 102 |
| 5 | la firma mala (cambiado después de firmar) | sin aviso; en el registro «MAL: la firma del catálogo no es buena»; la serie no se apunta |
| 6 | una serie más vieja (50 < 102, firma buena) | sin aviso; «MAL: la serie del catálogo baja (50 < 102)» |
| 7 | «sinred» (con la red de QEMU puesta), sin tarjeta, el servidor caído | ni lo intenta en los dos primeros (el servidor no recibe nada); el tercero, «no se ha podido mirar (no se llega al servidor): callado»; ningún aviso |
| 8 a | apagarlo en Ajustes | el interruptor pide la contraseña (ADMIN), `ACTUALIZAR mirar no` deja `mirar=no` y Ajustes enseña «No» |
| 8 | apagado, otro día | «está apagado»: no mira (el servidor no recibe nada) |
| 9 | encendido otra vez | mira; la 0.99.2 ya avisada, no se repite; Ajustes con «La última vez que se miró» |

**14 bien, 0 mal** (con las tres de antes: ACTUALIZAR con la clave de prueba, los servidores e INSTALAR), unos 20 minutos. Ningún QEMU ni servidor de prueba queda en marcha (QEMU con `setsid`, parado por su grupo; toda espera, con plazo).

Las capturas (la entrada sin el globo, el aviso, la contraseña de
«Instalar ahora», ACTUALIZAR preguntando, el aviso de la 0.99.2, Ajustes
abierto con un clic en el aviso, la campana, apagarlo en Ajustes y Ajustes
con «No» y con «Sí»), el registro de la prueba y la salida, en
`/root/FTP/HispaDOS/Estudios/Hispa64-aviso-actualizar/`.

### La revisión de Claude 1 (10/12/2026)

Ningún crítico ni alto; lo que importaba (la firma en el padre, la serie, la
orden solo de uid 0, las escrituras atómicas), bien. Arreglado en la rama, un
commit por hallazgo:

| | Lo que vio | El arreglo |
|---|---|---|
| B1, B2 | la razón que manda el hijo («E ...») se copiaba con `strcspn` sin mirar el final: con «E\nX», basura al registro; hasta el tope, lectura fuera del bloque; y se podían meter líneas falsas en ACTUALIZA.REG | solo «E red », «E servidor » y «E otro », hasta el salto de línea, 200 octetos como mucho, los caracteres de control como «?» (`razon_limpia`) |
| B3 | `waitpid` sin plazo: un hijo que cierra la tubería y no acaba colgaba al vigía (con el candado) | `espera_hijo`: WNOHANG, a los 10 s SIGKILL, 5 s más como mucho |
| B4 | `al_escribir` crecía sin tope y CAT_MAX se miraba al final | el tope en `al_escribir` (el catálogo 1 MB, la firma 4 KB; `ultimo_fallo` 3, sin reintentar); el hijo con RLIMIT_AS (256 MB: Hispa-64 lo acepta y aún no lo aplica) y RLIMIT_NOFILE (64) |
| B5 | ACTUALIZA.SER con O_TRUNC y sin mirar el resultado (un corte, el suelo a 0) | `escribe_serie`: ACTUALIZA.SNU con fsync, renombrar, sync y leído otra vez; en ACTUALIZAR y en el vigía |
| B6 | el candado, un socket abstracto: cualquiera podía atarlo antes y dejar el equipo sin vigía | flock de `/casa/.hispa/actualizar-vigia.lck` (con cuentas, solo lo abre uid 0) |
| inf. | — | el hijo cierra todo menos 0, 1, 2 y la tubería antes de bajar privilegios; comprueba también `getresgid` y que no quedan grupos; un catálogo que no vale (firma, serie) no cuenta como mirado: otra vez dentro de una hora |

Reproducido con un arnés como el suyo (ASan y UBSan, las funciones de
vigia.c tal cual): con «E\nX», con líneas falsas, llenando hasta el tope, con
\r y con 5.000 octetos, sin errores y la razón limpia; el hijo que no acaba,
parado a los 10 s (antes, para siempre). Después, `avisos_prueba` 25 bien y
`pruebas_aviso.sh` en QEMU **14 bien, 0 mal** (otra vez).

**B5, segunda vuelta** (Claude 1 comprobó los arreglos: B1 a B4, B6 y los
informativos, bien; B5, a medias). En Hispa-64, **renombrar encima de un
archivo que ya está no es atómico**: `vfs_renombra` borra primero el destino
(`fs_borra`, vfs64.cas) y luego renombra (`fs_renombra`; `fat_renombra`, en
fat64.cas, espera el destino ya borrado). Si se va la luz entre los dos,
ACTUALIZA.SER no está (queda ACTUALIZA.SNU, entero: se escribe con fsync
antes) y ACTUALIZAR leía la serie 0: sin el suelo contra la vuelta atrás.
Ahora (`programas/instalar/serie.c`, nuevo, en ACTUALIZAR y en el vigía):

- al leer la serie, la mayor de ACTUALIZA.SER y ACTUALIZA.SNU (`lee_serie`;
  un .SNU vacío o cortado al escribirlo no cuenta: .SER sigue entero);
- al escribirla, nunca menos que lo que ya haya en cualquiera de las dos;
- el estado del vigía: si falta ACTUALIZA.AVI, el ACTUALIZA.AVI.nue.

Probado en el anfitrión con `prueba_serie.c` (ASan y UBSan; `SIS=` una
carpeta de prueba): **8 bien, 0 mal**. Incluye «falta .SER y está .SNU»
(102, no 0), escribir una menor con ese .SNU (se queda 102), el .SNU vacío,
con basura o menor (sigue .SER) y escribir una mayor (sube y el .SNU se va).
`avisos_prueba`, 25 bien; `pruebas_aviso.sh` en QEMU, **14 bien, 0 mal**.

**Pendiente, del núcleo**: el renombrar atómico de verdad en vfs64.cas y
fat64.cas (cambiar la entrada del directorio de una vez, sin borrar antes el
destino). No se ha tocado: es del núcleo, y lo de arriba ya basta para la
serie y el estado del vigía.

### Lo que queda

- **Publicar**: la rama no se ha subido ni hay imagen; para que lo vea un
  equipo de verdad hace falta una versión con ella (la 0.16.5 o la 0.17).
- **El primer aviso tras actualizar a esta versión**: los equipos con la
  0.16.4 instalada no tienen el vigía; el primer aviso lo verán cuando
  instalen a mano la versión que lo traiga.
- Un recordatorio si se deja pasar mucho tiempo (por ejemplo, otra vez a los
  7 días con lo mismo) no se ha hecho: lo pedido era no repetir lo mismo.
