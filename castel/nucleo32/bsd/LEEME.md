# La capa BSD de Hispa-Pentium

*Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.*

Sirve para **usar controladores de BSD sin tocarlos**, en lugar de escribir
uno nuestro por cada aparato (el estudio: `Estudios/Drivers-originales.md`,
vía 2). El primer ensayo es el sonido: `autri` (ALi M5451, el del Acer
TravelMate 632XV) y `auich` (el AC'97 de Intel, el que QEMU imita), los dos
de OpenBSD, con su `ac97.c`.

El modelo es el de la capa de FreeBSD/OpenBSD de Haiku (licencia MIT):
cabeceras que imitan las del núcleo de origen y una biblioteca que las
sirve. **Está escrita desde cero**; no lleva código de Haiku, de Linux ni de
Microsoft.

## Qué hay y de quién es

| Carpeta | Qué | De quién | Licencia |
|---|---|---|---|
| `castel/nucleo32/bsd/` | La capa: `nucleo.c`, `audio.c`, `modulo.c`, `exporta.c`, `div64.c`, `capa.h` | Hispa | GPL-2.0 o posterior |
| `castel/nucleo32/bsd/include/` | Las cabeceras que un controlador de BSD espera encontrar (`sys/`, `machine/`, `dev/pci/`, `dev/audio_if.h`) y la ficha de un módulo (`hispa/modulo.h`) | Hispa | GPL-2.0 o posterior |
| `castel/nucleo32/bsd/modulos/` | La ficha de cada módulo (identificadores PCI, origen, licencia) | Hispa | GPL-2.0 o posterior |
| `castel/nucleo32/bsd/prueba/` | La prueba del anfitrión con un M5451 imitado | Hispa | GPL-2.0 o posterior |
| `castel/nucleo32/sonido/bsd.c` | Lo que une SONIDO.BIN con la capa | Hispa | GPL-2.0 o posterior |
| `terceros/bsd/openbsd/b7eb02e1/` | Los controladores, **tal cual** | sus autores (OpenBSD) | BSD de 2 y 3 cláusulas (`terceros/bsd/LICENCIAS.md`) |

Lo de fuera está solo en `terceros/bsd/`. Ahí no se toca nada: si un
controlador necesitara un cambio, se marca con `/* (Hispa) ... */` y se
apunta en `terceros/bsd/ORIGEN.md`. Hoy **no hay ningún cambio**.

## Cómo encaja

```
 programas ──> núcleo (sonido.cas: canales, volumen) ──> SONIDO.BIN (anillo 3)
                                                          │  servicio.c, mezcla.c
                                                          │
                              nuestros controladores ─────┤  hda.c ac97.c ali5451.c sb16.c lpe.c
                                                          │
                              sonido/bsd.c ───────────────┤  (struct tarjeta, como los demás)
                                   │ capa.h
                              bsd/audio.c    lo que en BSD es audio(4)
                              bsd/nucleo.c   autoconf, pci, bus_space, bus_dma, malloc, timeout...
                              bsd/modulo.c   busca y carga los .HBD
                              bsd/exporta.c  los nombres que ve un módulo
                                   │ (por nombre)
                              AUTRI.HBD, AUICH.HBD   autri.c / auich.c + ac97.c de OpenBSD
```

Para el resto del sistema no cambia nada: las llamadas del sonido (190 a
199), la bandeja, Configuración > Sonido y el Administrador de dispositivos
ven «una tarjeta que lleva SONIDO.BIN».

## Lo que da la capa (lo que pide un controlador de BSD)

| De BSD | Aquí | Notas |
|---|---|---|
| `printf`, `snprintf`, `panic`, `log` | `nucleo.c` | Lo que escribe un controlador va al registro del servicio («sonido: bsd: ...», y de ahí a ARRANQUE.TXT). Lleva `%b`. |
| `malloc(9)`, `free(9)`, `mallocarray` | `nucleo.c` | Trozos de tamaños fijos (32 octetos a 128 K) del montón del servicio. |
| `delay`, `DELAY`, `tsleep`, `tsleep_nsec`, `wakeup`, `microuptime`, `hz`, `ticks` | `nucleo.c` | `tsleep` duerme el rato entero: nadie despierta (un solo hilo). |
| `mtx_enter`/`mtx_leave`, `spl*` | `nucleo.c`, `machine/intr.h` | Un solo hilo y las interrupciones por sondeo: solo se cuentan (y se avisa si alguno queda tomado). |
| `timeout(9)` (el «callout») | `nucleo.c` | Los lanza `bsd_tic()`. |
| `autoconf(9)`: `struct device`, `cfdriver`, `cfattach`, match/attach | `nucleo.c` | Un «softc» por aparato; nombres como en BSD («autri0 at pci0 dev 6 function 0»). |
| `pci(9)`: `pci_conf_read/write`, `pci_mapreg_map` (mide el registro base), `pci_intr_map/establish`, `pci_matchbyid`, `pci_get_capability` | `nucleo.c` | La etiqueta del aparato es la de Hispa (bus, aparato, función). |
| `bus_space(9)` (puertos y memoria) | `nucleo.c` | Funciones, no código en línea: el mismo módulo vale con un aparato de mentira (las pruebas). |
| `bus_dma(9)` | `nucleo.c` | Memoria física seguida de la llamada 196 (hasta 64 K por petición), un segmento. |
| `audio(9)`: `audio_hw_if`, `audio_attach_mi`, el mezclador | `audio.c`, `dev/audio_if.h`, `sys/audioio.h` | Se eligió el marco de **OpenBSD**: es más sencillo que el de NetBSD (sin filtros ni formatos por tablas) y sus controladores están igual de vivos. |
| `loadfirmware` | `modulo.c` | Lee de `\HISPA\FIRMWARE`. Ningún controlador de hoy lo usa: está sin probar. |

### Las interrupciones: por sondeo

SONIDO.BIN no usa la interrupción de la tarjeta (mira en cada tic por dónde
va la DMA). La capa hace lo mismo: `pci_intr_establish` apunta la función
del controlador y `bsd_tic()` la llama en cada vuelta del servicio. La línea
INTx del aparato se apaga en su orden PCI (bit 10) para no molestar a quien
comparta la IRQ; un aparato viejo que no tenga ese bit (PCI 2.1, como el
M5451) deja la línea afirmada hasta el sondeo siguiente: el núcleo tiene esa
IRQ tapada salvo que la use la red, y la red tapa su línea al recibirla, así
que no hay tormenta; lo más, RED.BIN se despierta de más.

### Por dónde va la tarjeta

SONIDO.BIN mezcla 80 ms por delante de donde lee la tarjeta: tiene que
saberlo con unos 10 ms de error. En BSD el controlador no lo dice
(`audio_hw_if` no tiene con qué): solo avisa al acabar cada bloque, y aquí
ese aviso se ve con el retraso del sondeo. Hay tres maneras (`audio.c`,
arriba del todo, las explica) y se usa la mejor que se pueda:

| | Cuándo | Cómo | Error |
|---|---|---|---|
| **leída del aparato** | la ficha del módulo trae una función que lo lee (unas líneas nuestras junto al controlador, sin tocarlo: `modulos/autri_ficha.c`) | el registro del aparato | ninguno |
| **por la cuenta de avisos** | el controlador avisa una vez por bloque sin perder ninguno aunque se le sondee tarde (`HBD_AVISOS_EXACTOS`: `auich`) | avisos × bloque, más el reloj dentro del bloque (85 ms) | lo que dura un sondeo |
| **por el reloj** | cualquier otro | el reloj del sistema; el bloque es el anillo entero y cada aviso («ha pasado por el principio») pone la cuenta en su sitio y mide a cuánto va la tarjeta | lo de un sondeo, y un tropiezo posible si el reloj y la tarjeta se separan de golpe (hasta la vuelta siguiente, 341 ms) |

Por eso el servicio sondea en cada tic cuando la tarjeta es de BSD
(`tarjeta.siempre`). Al traer un controlador nuevo: funciona sin más por el
reloj; si su aparato tiene un registro de posición, diez líneas en su ficha
lo dejan exacto.

## Los módulos de controlador (.HBD)

Un controlador de BSD **no va dentro de SONIDO.BIN**: es un archivo aparte,
`NOMBRE.HBD`, que el servicio carga solo si en el PCI hay un aparato suyo.

- **Qué es:** un ELF de 32 bits reubicable (lo que deja `ld -r`): el
  controlador compilado tal cual, con una sección `.hispa.modulo` que lleva
  su **ficha** (`include/hispa/modulo.h`): la magia «HBSD», la versión de la
  capa para la que se hizo (`HBD_ABI`), la clase (sonido, red, Wi-Fi), el
  nombre, de dónde viene, su licencia, el microcódigo que pide, hasta 40
  identificadores PCI y lo que sabemos de él (si sus avisos son exactos; la
  función que lee la posición, si la tiene).
- **Dónde se buscan:** `\HISPA\DRIVERS\*.HBD` y, sin instalar (el CD), la
  carpeta del sistema.
- **Emparejar:** la ficha se lee sin cargar el módulo; se recorre el PCI y,
  si un aparato está en la lista de un módulo, se carga, y BSD decide
  (`match`) y se queda con él (`attach`).
- **Cargar:** poner sus secciones en memoria, resolver sus nombres sin
  definir contra `exporta.c` (si pide uno que la capa no tiene, no se carga
  y se dice cuál) y aplicar las reubicaciones (R_386_32, R_386_PC32,
  R_386_PLT32). Un archivo roto o cortado se rechaza (todo lo que se lee de
  él se comprueba contra su tamaño). **No es una barrera de seguridad:** un
  módulo que se carga es código dentro de SONIDO.BIN.
- **No se descargan:** para cambiar de módulo hay que reiniciar el servicio.
- **Hacer uno:** `bsd/hacer.sh` (compila contra `bsd/include`, junta con
  `ld -r`, y comprueba aquí mismo que no pida nombres que la capa no tenga).

### El paquete de un controlador (cómo sería)

Hoy los dos .HBD van sueltos en el CD de pruebas. El paquete de un
controlador sería un .HPQ normal (`tools/hpq.py`), firmado como los demás,
con:

```
\HISPA\DRIVERS\AUTRI.HBD     el módulo
\HISPA\DRIVERS\AUTRI.TXT     qué aparatos lleva, de dónde viene (sistema, versión, archivos),
                             su licencia entera (el aviso de BSD hay que repartirlo con el binario)
                             y, si pide microcódigo, qué archivos y dónde ponerlos
```

y en su registro (.PQI): `clase=sonido`, `capa=1` (el `HBD_ABI` que
necesita) y `pci=10B9:5451,1023:2000,...` (los mismos de la ficha), para
que Programas y actualizaciones pueda decir «para tu tarjeta hay un
controlador» sin abrir el módulo. Instalarlo o quitarlo no recompila nada:
el servicio lo ve la próxima vez que arranca.

El **microcódigo del fabricante** no va en el paquete ni en la imagen: el
usuario lo deja en `\HISPA\FIRMWARE` (`loadfirmware` solo mira ahí, y el
nombre no puede llevar rutas).

### Lo que falta para que un usuario instale el suyo

1. El paquete: que `hpq.py` sepa hacer paquetes de controlador y que
   PAQUETES los ponga en `\HISPA\DRIVERS` (hoy la carpeta se mira, pero
   nadie la crea).
2. Que el Administrador de dispositivos y «Enviar informe» digan, para un
   aparato sin controlador, si hay un paquete para él en el catálogo
   (emparejando por `pci=`).
3. Volver a mirar sin reiniciar: hoy el servicio busca los módulos al
   arrancar; tras instalar uno hay que reiniciar el servicio.
4. La firma: un .HBD se ejecuta dentro de SONIDO.BIN, que tiene los puertos
   (IOPL 3) y memoria de DMA. `\HISPA` es zona protegida (solo escribe el
   administrador o un paquete firmado), pero el módulo en sí no lleva firma.
   Antes de abrirlo a paquetes de terceros: comprobar su sello como se hace
   con los servicios.
5. USB y CardBus: la ficha solo lleva identificadores PCI.
6. Varias tarjetas a la vez: hoy la capa se queda con la primera de sonido
   (`bsd_ultimo`, un solo `audio_hw_if`).

## Lo que falta para la red y el Wi-Fi (de la revisión con DeepSeek)

La capa de hoy vale para el sonido. Para crecer hace falta, por este orden:

1. **`mbuf` e `ifnet`** (lo que un controlador de red entrega y recibe) y la
   unión con RED.BIN (que hoy lleva sus tarjetas en Castel). Es la pieza
   grande: una interfaz de red mínima, no la pila de BSD.
2. **`bus_dmamap_load` de memoria cualquiera** (los `mbuf` no viven en
   memoria de DMA): o una llamada del núcleo que diga la dirección física de
   una página del servicio, o copiar a zonas de DMA ya pedidas (lo que hace
   Haiku en algunos casos). Y más de 64 K por petición (anillos de
   recepción).
3. **`mii(4)`** (el PHY de las tarjetas de cable) y `config_found` de
   verdad (hoy devuelve «nadie»).
4. **Esperas de verdad** (`tsleep`/`wakeup`) y **tareas** (`taskq`): hoy
   `tsleep` duerme el rato entero. El Wi-Fi (`net80211`) las usa para todo;
   hará falta un pequeño planificador cooperativo dentro del servicio.
5. **La interrupción**: el sondeo en cada tic (10 ms) vale para el sonido;
   una tarjeta de red a 100 Mb/s llena su anillo de recepción entre tic y
   tic. Hará falta que el núcleo despierte al servicio con la IRQ (como hace
   ya con RED.BIN: tapa la línea y la destapa cuando el servicio la ha
   atendido).
6. **`net80211`** para el Wi-Fi: es grande (BSD de 2 cláusulas); se traería
   entero, como hace Haiku.

## Elegir el controlador de sonido

En `\HISPA\SONIDO.INI` (`sonido=...`) o en la línea del cargador:

| | |
|---|---|
| (nada) | nuestros controladores y, si ninguno lleva la tarjeta, los de BSD instalados |
| `sonido=bsd` | primero los de BSD; si ninguno, los nuestros |
| `sonido=solobsd` | solo los de BSD (para comparar: si no va, no suena) |
| `sonido=nuestro` | solo los nuestros |

`SONIDO` (la orden) y Configuración > Sonido dicen cuál lleva la tarjeta:
«Driver de BSD «autri» (10b9:5451)».

## Traer otro controlador

1. Mirar la licencia de **cada** archivo (cabecera incluida). Solo BSD de 2
   o 3 cláusulas, ISC o MIT. **Ojo:** en BSD hay cabeceras con la licencia de
   4 cláusulas (la de la «publicidad»), que no casa con la GPL: `pcireg.h`,
   `pcidevs.h`, `audio_if.h` y `audioio.h` lo son, y por eso las de aquí
   están escritas de nuevo.
2. Copiarlo a `terceros/bsd/<sistema>/<versión>/` con su ruta, y apuntarlo
   en `ORIGEN.md` y `LICENCIAS.md`.
3. Escribir su ficha en `bsd/modulos/` y añadirlo a `bsd/hacer.sh`.
4. Compilar: lo que falte sale como error (una cabecera o un nombre que la
   capa no tiene) y se añade a la capa, no al controlador. Los productos PCI
   que use, a `include/dev/pci/pcidevs.h`.

## Pruebas

`castel/pruebas_capabsd.sh` (`SOLO=capabsd` en `pruebas.sh`): la prueba del
anfitrión (`bsd/prueba/`: `autri` contra un M5451 imitado, con ASan) y, en
QEMU con su AC'97, lo mismo que la parte del sonido con nuestro `ac97.c` y
con `auich` de BSD.
