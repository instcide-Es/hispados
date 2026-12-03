# USB en Hispa-DOS: HSPUSB.SYS

`HSPUSB.SYS` lleva el USB sin la BIOS. Desde la versión 0.2 maneja las
**cuatro clases de controladora USB** que hay en un PC, y varias a la vez:

| Clase | USB | Dónde está | Cómo se le habla |
|---|---|---|---|
| **UHCI** | 1.0 / 1.1 | Intel (PIIX3/PIIX4, ICH) y VIA: Pentium, Pentium II/III/4, y las «compañeras» de los EHCI de Intel hasta 2010 | puertos de E/S |
| **OHCI** | 1.0 / 1.1 | SiS, ALi, NEC, AMD, NVIDIA, Apple, tarjetas PCI | registros en memoria |
| **EHCI** | 2.0 | casi todos los PC de 2002 a 2014 | registros en memoria |
| **xHCI** | 3.x | los PC actuales | registros en memoria |

Encima de cualquiera de ellas funciona lo mismo:

- **memorias USB** (almacenamiento masivo, Bulk-Only + SCSI) como una unidad
  de DOS (FAT12/FAT16), con cambio de memoria en caliente;
- **teclado y ratón** USB (HID, protocolo de arranque), entregados como si
  fueran PS/2 (o a HSPRATON, o al búfer de la BIOS si no hay 8042); hasta
  **dos teclados y dos ratones a la vez** (el de dentro y el de fuera de un
  portátil);
- **mandos de juego** (HID genéricos y tipo Xbox 360) para HSPJOY
  ([MANDOS.md](MANDOS.md));
- **adaptadores de red** USB-Ethernet con la clase estándar CDC-ECM (los
  Realtek RTL8152/RTL8153), como una tarjeta más de HSPRED
  ([RED.md](RED.md)); solo con la opción `/RED`;
- **concentradores** (hubs), también encadenados;
- el disco de arranque de la BIOS con `/U`.

## Uso

```
DEVICE=C:\HISPADOS\HSPUSB.SYS [/F] [/U] [/RED] [/INFO] [/V] [/2] [/?]
```

| Opción | Qué hace |
|---|---|
| (ninguna) | Seguro: si la BIOS está usando **alguna** controladora USB (es suya o la tiene en marcha), o el sistema ha arrancado de un disco USB de la BIOS, no se toca nada. **Salvo** en los equipos sin ratón PS/2 (ver «Equipos sin ratón PS/2»): ahí lo toma él solo. |
| `/F` | Tomar el USB aunque lo use la BIOS (teclado y ratón pasan a HSPUSB). |
| `/U` | Como `/F`, también cuando se ha arrancado de una memoria USB de la BIOS: HSPUSB la reconoce y atiende él la unidad 80h (INT 13h). |
| `/RED` | Usar también el adaptador de red USB-Ethernet (CDC-ECM), para HSPRED. **Sin `/RED` la red por USB está apagada**: HSPUSB hace exactamente lo que hacía antes de tenerla (no lee las demás configuraciones del adaptador, no le manda nada ni se queda con memoria para él) y solo dice, en una línea, que el adaptador está ahí y cómo se enciende. |
| `/INFO` | Enseña las controladoras (clase, fabricante:modelo, uso que les da la BIOS), los puertos con algo conectado de cada una y el árbol de aparatos. Espera 15 s. |
| `/V` | Mensajes detallados. |
| `/2` | Solo en los Intel de las series 7, 8 y 9 (ver más abajo): no encender el USB 3 de los puertos (`USB3_PSSEN` = 0), para que lo que se conecte vaya a alta velocidad (USB 2.0). Para probar un aparato de USB 3 que a supervelocidad no aparezca (un adaptador de red con su concentrador). Sin probar en un equipo de verdad. |
| `/?` | Ayuda (el driver no se carga). |

Se toman **todas** las controladoras o ninguna: no tendría sentido quitarle a
la BIOS el EHCI y dejarle sus compañeras.

## Equipos sin ratón PS/2 (MacBook): HSPUSB toma el USB él solo

`[USB-AUTO]` En un MacBook con Intel arrancado en modo BIOS (CSM) no hay
controlador de teclado 8042 (el puerto 64h lee FFh) y la BIOS solo emula el
teclado USB (por SMI, al búfer de la BIOS): ni el panel táctil ni un ratón
USB llegan a ningún sitio. Sin `/F`, HSPUSB no tocaba el USB (la BIOS lo
estaba usando) y no había ratón.

Ahora, sin `/F` ni `/U`, si la BIOS usa el USB se mira si hay ratón PS/2
(`auto_take`, `ps2_probe`):

| Equipo | Qué hace HSPUSB sin opciones |
|---|---|
| Sin 8042 (Mac, PC «sin legado») | Toma el USB (como `/F`) y, si se ha arrancado de una memoria USB, también ella (como `/U`). El teclado va como con la BIOS: al búfer de la BIOS. |
| Con 8042, sin nada en el puerto auxiliar (INT 11h sin ratón y INT 15h C201h falla) | Toma el USB como `/F`, salvo si se ha arrancado de una memoria USB (ahí el teclado ya va por la BIOS y perder el disco sería peor: `/U`). |
| Con ratón PS/2 (o la BIOS emula uno con el ratón USB) | Nada, como siempre. |

Criterio: donde la BIOS emula bien (hay 8042, real o emulado, y ratón PS/2
o su emulación) no cambia nada. Solo se toma donde nadie más puede dar un
ratón. Se dice en una línea al arrancar, y otra dice por qué controladora
van el teclado y el ratón («USB: teclado por EHCI 8086:1E26, ratón por xHCI
8086:1E31.»). Si sin 8042 no aparece el teclado USB, un AVISO dice que se
reinicie con F5.

## Intel series 7, 8 y 9: los puertos del EHCI, al xHCI

`[USB-INTEL]` En los PCH de Intel con xHCI y EHCI (Panther Point 1E31, Lynx
Point 8C31/9C31, Wildcat Point 8CB1/9CB1, Wellsburg 8D31, Bay Trail 0F35)
los puertos salen de fábrica por los EHCI. Con todas las controladoras ya
tomadas y antes de enumerar (`intel_routes`), los que también llegan al xHCI
se le pasan, como hacen los sistemas actuales (hojas de datos de Intel:
registros del espacio PCI del xHCI):

| Registro | Qué es |
|---|---|
| `D8h` USB3_PSSEN (máscara `DCh` USB3PRM) | terminaciones de USB 3 de cada puerto (se escribe primero) |
| `D0h` XUSB2PR (máscara `D4h` USB2PRM) | puerto de USB 2 por el xHCI (1) o por el EHCI (0) |

Después se espera (hasta 0,7 s) a que lo que había en esos puertos aparezca
en el xHCI. Con `/2` no se encienden las terminaciones de USB 3
(`USB3_PSSEN` = 0): los aparatos de USB 3 se conectan entonces por sus hilos
de USB 2, a alta velocidad (si la BIOS las había encendido, se esperan dos
segundos a que vuelvan a conectarse). `/2` vale también en los equipos de
esas series que ya no tienen EHCI. Con `/INFO` sale «Intel: puertos pasados del EHCI al xHCI: USB 2
XUSB2PR=… (de …), USB 3 USB3_PSSEN=… (de …)». Si HSPUSB no se queda, los
registros vuelven a como estaban (`intel_unroute`). `EQUIPO` enseña los
valores y las máscaras.

**Ojo**: en esos PCH el xHCI solo llega a **4** puertos de USB 2 (máscara
0Fh). Lo demás solo puede ir por un EHCI, detrás de su concentrador interno
(«rate matching hub», 8087:0024), y los aparatos de USB 1.x de ahí necesitan
**transacciones partidas**. En el MacBook Air de 2012 (MacBookAir5,2) las
tablas ACPI lo dicen: los puertos de fuera (A y B) se pueden pasar
(`MUXS`), pero el teclado y el panel, la cámara y el Bluetooth (puertos
internos, `_UPC` tipo FFh) cuelgan del puerto 8 del concentrador interno del
EHCI 00:1D.0 y del puerto 1 del de 00:1A.0, sin camino al xHCI. Así que en
el Mac el ratón de fuera y la memoria de arranque van por el xHCI y el
teclado y el panel por el EHCI, con transacciones partidas.

Para que en el EHCI no se repitan direcciones USB (los aparatos que no se
usan, como la cámara, se quedan con la suya), las controladoras clásicas dan
las direcciones una tras otra (`c_new_addr`), no la de la entrada de la
reserva.

## Paneles y ratones que no dan informes de arranque

`[USB-RATON]` `[RATON-UHCI]` Como en Windows y Linux, a un ratón se le lee
primero su descriptor de informe y, si se entiende (`lib/hidraton.inc`: X e
Y relativas y botones 1-3 en el mismo informe, con su identificador de
informe, y la rueda), se le pide el protocolo de informes (SET_PROTOCOL 1)
y cada informe se lee según ese mapa (`lib/hidratx.inc`, residente). Solo si
no tiene descriptor, o no se entiende, se le pide el de arranque (botones, X
e Y en los bytes 0-2). Hasta la 0.9.35 era al revés: el de arranque y, si
GET_PROTOCOL no lo confirmaba, el descriptor. Pero hay receptores baratos
que contestan 0 (arranque) a GET_PROTOCOL sin hacer caso de SET_PROTOCOL y
siguen mandando su informe; con 16 botones (dos bytes) delante de X e Y,
leído como de arranque, la X era el segundo byte de los botones (siempre 0)
y la Y, la X del ratón: en el HP OmniBook 4100 la flecha solo se movía en
vertical. Además, lo que no llega en un informe se pone a cero (no se lee
lo del anterior) y uno de 0 bytes no cuenta. Prueba:
`tests/run_usbraton_tests.sh` (UHCI de PIIX4 y `tests/tools/usbmando.py`
haciendo de ratón 367B:1919 y de ese receptor, `raton16`). Sin esto, el identificador de
informe que llevan delante algunos paneles saldría como el botón izquierdo
siempre pulsado. Lo absoluto (tabletas) no vale. `RATONTST` lo prueba con
varios descriptores.

El panel de los MacBook: por USB, el teclado y el panel son un aparato
(05AC:02xx) con una interfaz de teclado de arranque (03/01/01) y otra de
ratón (protocolo 2). Recién encendido el panel está en su modo HID de ratón
(movimiento relativo y el botón del clic físico; el modo multitáctil hay que
pedírselo con una orden propia de Apple, que no se usa). HSPUSB lleva las
dos interfaces del mismo aparato («teclado y ratón»). Tocar para hacer clic
y el desplazamiento con dos dedos no van (son del modo multitáctil).

## La rueda del ratón

`[RUEDA]` La rueda de un ratón USB llega a HSPRATON (INT 33h, la interfaz
de CuteMouse: suceso 80h y BH con los pasos; [VENTANAS.md](VENTANAS.md)):

- **Informes de arranque**: la norma solo fija los 3 primeros bytes
  (botones, X e Y), pero casi todos los ratones con rueda la mandan en el
  4.º también en el protocolo de arranque (es lo que lee, por ejemplo, el
  `usbmouse` de Linux; el `usb-mouse` de QEMU también). HSPUSB ya pedía 4
  bytes al ratón (`ip_len`); ahora lee el 4.º como la rueda y lo pone a
  cero al leerlo, así que un ratón que solo manda 3 no da pasos falsos.
  Desde `[RATON-UHCI]` solo se usa con los ratones sin descriptor de
  informe que se entienda: los demás van todos por el protocolo de informes.
- **Informes según su descriptor** (`[USB-RATON]`, `lib/hidraton.inc`): se
  busca también la rueda (página 1, uso 38h, relativa) en el informe del
  movimiento y `hr_extract` la da en BH. Así vale para los paneles y
  receptores que la tienen en su descriptor; el panel del MacBook en su
  modo HID de ratón no la tiene (el desplazamiento con dos dedos es del
  modo multitáctil, que no se usa).
- Se entrega en BH de la entrada privada `INT 33h AX=48D0h` (positivo hacia
  el usuario, como en CuteMouse: el signo de HID es el contrario). Sin
  HSPRATON (paquetes PS/2 por el 8042) no hay rueda: la BIOS no la entiende.
- Memoria residente: 34 bytes más.
- Prueba: `tests/run_rueda_tests.sh` (MOUSETST con el ratón USB en una xHCI
  y en una UHCI; en Hispa Ventanas, un programa de Windows y el Navegador);
  `RATONTST` (`tests/run_usbauto_tests.sh raton`) mira dónde encuentra la
  rueda en cada descriptor y lo que lee.

## Receptores de Bluetooth («HID proxy»)

`[USB-BT]` El Bluetooth de los Mac (y otros de Broadcom) se presenta, recién
encendido, como un teclado y un ratón USB de arranque (05AC:820A/820B,
0A5C:4502/4503) para los teclados y ratones Bluetooth emparejados, y en el
Mac cuelga del mismo concentrador interno que el teclado y el panel. Como
HSPUSB lleva un teclado y un ratón, se dejan para el final: solo se usan si
no ha aparecido otro (`proxy_retry` vuelve a reiniciar su puerto y los
enumera). Con `/INFO`: «Bluetooth (HID proxy): para después».

## Adaptadores de red (CDC-ECM)

`[USB-RED]` **Solo con `/RED`** (sin ella, `role_net` no pasa de mirar lo ya
leído para decir que el adaptador está ahí). Un adaptador USB-Ethernet con la clase estándar CDC-ECM
(interfaz de comunicaciones 02h/06h e interfaz de datos 0Ah) se pone en
marcha y queda a disposición de HSPRED, que lo usa como una tarjeta más: lo
que ve el usuario, los adaptadores que valen y la interfaz entre los dos
(INT 2Fh AX=DB00h) están en [RED.md](RED.md), «Adaptadores USB-Ethernet
(CDC-ECM)». Aquí, lo que toca a HSPUSB (`lib/usb_red.inc`):

- **El adaptador, lo último.** `[USB-TARDE]` Al enumerarlo solo se apunta
  (`role_net`, `nh_*`); se pone en marcha al acabar la enumeración
  (`net_late`), con la memoria que quede. Si no queda («Adaptador de red
  USB: no queda memoria para él...») no se usa y todo lo demás sigue igual:
  la red nunca le quita el sitio a un teclado, a un ratón ni a un
  concentrador que se enumere después.
- **Elegir la configuración.** HSPUSB solo leía la primera configuración de
  cada aparato. Para lo que no es concentrador, memoria, teclado, ratón ni
  mando, `role_net` lee las demás (`bNumConfigurations`) y se queda con la
  primera que traiga CDC-ECM completo (`net_parse`): los RTL8152/8153 lo
  traen en la 2. Con `/INFO`, la línea del aparato enseña las interfaces de
  la configuración elegida y «red (CDC-ECM)». Si es de red pero no trae
  CDC-ECM (alguna interfaz NCM o RNDIS, o está en la lista de adaptadores
  conocidos `nk_tab`): «adaptador de red que aún no se admite (sin
  CDC-ECM)», y una línea con su VID:PID aunque no se haya pedido `/INFO`.
- **Dos tuberías más**, que usan las mismas rutinas que las de interrupción
  (`pipe_queue`, y las de cada controladora) pero no entran en `usb_poll`:
  `PIPE_NET`, la de recepción (el extremo bulk de entrada, con un búfer de
  2 KB y transferencias de 1536 octetos a velocidad plena o 2048 a alta y
  súper: un múltiplo del paquete mayor que la trama), y `PIPE_NST`, la de
  avisos (el extremo de interrupción: el enlace). En la UHCI, que lleva un
  TD por paquete, la recepción son 24 TD seguidos (`n_uq`, `n_ucheck`); en
  el EHCI, la cola de recepción va en la lista periódica, atendida en las 8
  microtramas.
- **El bloque residente** (sección `.red`: sondeo, envío, eventos del xHCI,
  INT 2Fh e INT 16h; 1,7 KB) **solo se queda si hay adaptador**. Va en el
  fichero detrás de `.init`, ensamblado para la dirección 0; `net_setup` lo
  copia a la zona de trabajo y corrige sus llamadas a `.text`
  (macro `MCALL`, que apunta cada una en la tabla `red_fix`). Dentro del
  bloque los datos se nombran siempre con el registro que lleva su base
  (`[di+n_st]`). `tools/redcheck.py` lo comprueba al compilar: falla si el
  bloque llama a algo de fuera sin `MCALL` o nombra una etiqueta suya sin
  la base.
- **Sondeo** (`n_pump`): desde INT 08h, después de `usb_poll`, y desde
  INT 16h (AH=01h u 11h, mientras HSPRED esté escuchando), siempre con
  `busy` tomado y la pila de HSPUSB. En el xHCI la llegada de una trama es
  un evento más del anillo (`hid_event` se lo pasa a `n_event`, también en
  mitad de una transferencia de la memoria USB; la entrega espera al
  sondeo).
- **Envío** (`n_send`): síncrono, con el búfer de datos del disco (los dos
  se usan solo con `busy` tomado). Si la trama acaba justo en un paquete
  lleno, se manda un octeto más de relleno en vez del paquete vacío.
- Tras un error en el xHCI el extremo se reanuda (Reset Endpoint y Set TR
  Dequeue Pointer, `n_xrec`); en las clásicas se vuelve a pedir.

## Diseño: una capa común y cuatro controladoras

```
 almacenamiento   teclado/ratón   mandos   concentradores   enumeración
 ───────────────────────────────────────────────────────────────────────
   capa común de «controladora»            lib/usb_hc.inc
     control · bulk · pipe_queue / usb_poll · rp_get / rp_ack /
     port_enable · hc_time · dev_free
 ───────────────────────────────────────────────────────────────────────
   UHCI              OHCI              EHCI              xHCI
   lib/usb_uhci.inc  lib/usb_ohci.inc  lib/usb_ehci.inc  drivers/hspusb.asm
```

Lo de arriba no sabe qué hay debajo. Las operaciones (en `lib/usb_hc.inc`,
que las reparte con una tabla por clase):

| Operación | Qué hace |
|---|---|
| `control` | Transferencia de control al aparato actual (petición en `ctl_setup`, datos de entrada en `[ctl_buf]`). |
| `bulk` | Transferencia bulk de la memoria USB (entrada o salida, hasta 4 KB). |
| `pipe_queue` | Pedir el siguiente informe de una tubería de interrupción (0 teclado, 1 ratón, 2 y 3 mandos). |
| `usb_poll` | Recoger los informes que hayan llegado, de todas las controladoras (lo llama el reloj, INT 08h); cada uno va a `pipe_done` (teclado, ratón o mando). |
| `rp_get`, `rp_ack` | Estado de un puerto raíz (conectado, habilitado, ha cambiado) y darlo por visto. |
| `port_enable` | Reiniciar y habilitar un puerto raíz; da la velocidad. |
| `hc_time` | Reloj de la controladora en microtramas (para entregar a HSPJOY un informe reciente). |
| `dev_free` | Dar de baja un aparato. |

En el xHCI la propia controladora lleva las direcciones USB, los testigos de
alternancia (DATA0/DATA1) y el troceo en paquetes. En las otras tres
(«clásicas») los lleva la capa común: tabla de aparatos `dv_*` (controladora,
dirección, velocidad, paquete máximo y, para el EHCI, concentrador que le
traduce), datos de la transferencia en curso `xf_*`, y una reserva de
descriptores de transferencia que comparten todas, porque control y bulk son
**síncronos** (una transferencia cada vez en todo el driver). No se usan
interrupciones de hardware: todo se consulta.

### UHCI

Las 1024 entradas de la lista de tramas apuntan a la misma cadena de colas:
las tuberías de interrupción (una cola y un TD cada una; un informe por
trama) y, al final, la cola de control y bulk. Un TD por paquete, hasta 32
por tanda y en profundidad (varios por trama). Aparatos de velocidad plena y
baja (bit LS; el preámbulo lo pone la controladora). Puertos raíz: reinicio
de 50 ms, habilitación y velocidad. Se le quita a la BIOS con el registro
LEGSUP (C0h) y un reinicio global.

Una UHCI **sin nada conectado se queda «aparcada»**: parada y sin lista de
tramas (4 KB que no se gastan). Sus puertos se siguen viendo; si se conecta
una memoria se arranca con la lista de tramas de reserva, y si la memoria se
quita vuelve a aparcarse.

### OHCI

HCCA con las 32 entradas de interrupción apuntando a la cadena de tuberías
(un ED y dos TD que se turnan cada una), un ED en la lista de control y otro
en la de bulk, que se rellenan en cada transferencia. Un TD lleva una
transferencia entera (control son tres; bulk uno). Traspaso desde la BIOS
(SMM) con OwnershipChangeRequest, reinicio del bus y de la controladora, y
corriente a los puertos. Reinicio de puerto: tres de 10 ms seguidos.

### EHCI

Lista asíncrona con dos colas en anillo (la cabecera y la de trabajo, que se
rellena en cada transferencia de control o bulk); un qTD lleva una
transferencia entera. La lista periódica (4 KB) solo se crea cuando hay
alguna tubería de interrupción en el EHCI, y `[USB-TARDE]` **se reserva al
final de la inicialización** (`fl_fin`), no al abrir la primera tubería:
mientras tanto las colas se encadenan en `hc_per`, y lo residente rellena
la lista y arranca la planificación periódica en el primer tic del reloj
(`fl_late`). Traspaso desde la BIOS con USBLEGSUP (espacio de configuración
PCI), CONFIGFLAG = 1.

Por qué al final: mientras dura la inicialización la zona de trabajo acaba
en `INIT_ORG`, y la lista pide 4 KB **en una página**. En el MacBook Air de
2012, arrancando con un adaptador de red con concentrador ya puesto (dos
concentradores y el RTL8153 en el xHCI, además de la memoria de arranque),
ya no cabía: `fl_alloc` fallaba, nadie miraba el error, y el teclado
interno (en el EHCI) salía como «Teclado USB preparado» sin que la
controladora lo sondeara nunca. Enchufando el adaptador después no pasaba
porque entonces no se enumera. Reservada al final, la lista cae donde
estaba el código de inicialización (por eso no la puede escribir la
inicialización misma) y solo tiene que caber en la memoria que `init_go`
comprobó que había.

**Controladoras compañeras.** Al reiniciar un puerto raíz, si el aparato no
es de alta velocidad no queda habilitado: se cede a la compañera (UHCI u
OHCI) con el bit Port Owner y aparece en el puerto de ella, donde se enumera
como cualquier otro. Por eso el orden es xHCI, EHCI y, tras una pausa, UHCI
y OHCI.

**Aparatos de USB 1.x detrás de un concentrador de USB 2.0** (traductor de
transacciones, «split»): está programado según la norma (la cola lleva la
dirección y el puerto del concentrador; en las tuberías de interrupción,
inicio en la microtrama 0 y fin en las 2 a 4), pero **no se ha podido
probar**: QEMU solo tiene un concentrador de USB 1.1.

Revisado con la especificación EHCI 1.0 (3.6 y 4.12; noviembre de 2026),
punto por punto:

| Qué | Norma | HSPUSB |
|---|---|---|
| EPS (velocidad) | 0 plena, 1 baja, 2 alta | igual (`e_qh_set`) |
| C (endpoint de control) | 1 en el control de plena o baja | igual |
| DTC | 1 en control (el testigo, del qTD) | 1 en control y bulk, 0 en interrupción |
| RL (NAK) | 0 en las colas periódicas | 0 en todas (Linux también lo pone a 0 con traductor) |
| Mult | 1 a 3 (1 con traductor) | 1 |
| Hub Addr, Port Number | dirección del concentrador de alta velocidad y su puerto | igual; lo que cuelga de un concentrador de USB 1.x detrás lo hereda (`hub_port`) |
| S-mask en la lista asíncrona | 0 | 0 |
| S-mask / C-mask periódicas | inicio en X, fin en X+2..X+4 | 01h / 1Ch |
| estado de split y C-prog-mask | a 0 al empezar | el qTD se escribe con el estado a 0 y la cola, al reanudarla tras un error, conserva solo el testigo |

No se hace Clear_TT_Buffer tras abortar una transferencia por tiempo (solo
hace falta si se corta una transferencia de control o bulk a medias; en la
enumeración los fallos son STALL, que no dejan nada en el traductor).
Es el camino del teclado y del panel de un MacBook (y del Intel de la serie
6, que no tiene xHCI).


### xHCI

Como hasta ahora (anillos, contextos, Configure Endpoint, concentradores con
su cadena de ruta y su traductor). Se lleva **un** xHCI: el primero.

## Dos teclados y dos ratones

`[USB-DOS]` Un portátil con un teclado enchufado tiene dos teclados; antes
HSPUSB se quedaba con el primero que enumeraba (el xHCI va antes que los
EHCI: en un MacBook, el de fuera) y el otro no iba. Ahora hay dos tuberías
más (`PIPE_K2` y `PIPE_M2`): el segundo teclado lleva su propio informe
anterior (`oldrep2`) y el segundo ratón su propio mapa de informe (`hr2`,
que `mouse_report` cambia por el del primero mientras atiende el suyo). Las
teclas y los movimientos de los dos van al mismo sitio. Al arrancar: «Otro
teclado USB preparado (van los dos).» y «Otro ratón USB preparado (van los
dos).». Un tercero no se usa.

## Memoria

Lo que se queda residente es **lo de `.text`** (las transferencias, los
puertos, los informes, INT 13h, el reloj y lo necesario para reconocer una
memoria USB conectada después: unos 16 KB) y, detrás, **la zona de trabajo**,
alineada a una página, con todo lo que ven las controladoras. La
**inicialización** (sección `.init`: buscar y tomar las controladoras,
ponerlas en marcha, el teclado, el ratón y los mandos, el análisis del
descriptor de informe HID, el reconocimiento del adaptador de red, `/INFO` y
los mensajes; unos 17 KB) va en el fichero detrás de `.text`, pero se
ejecuta en `CS:INIT_ORG` (A700h; B000h hasta el 17/11/2026), por encima de
donde irá la zona, y **se descarta**: la zona se monta justo encima de lo
residente, donde estaba `.init` en el fichero. Detrás de `.init` va en el
fichero el bloque residente de la red (`.red`), que durante la
inicialización se guarda encima de ella (`red_hold`) y solo pasa a la zona
si hay adaptador.

| Qué | Cuánto |
|---|---|
| Búfer de datos del disco | 4 KB |
| Búferes comunes (descriptores, CBW/CSW, informes) | 640 bytes |
| xHCI (si lo hay): anillos y contexto de entrada | 7,2 KB, y 1 o 2 KB por aparato (según el tamaño de sus contextos) |
| Clásicas (si las hay): reserva de TD y colas de las tuberías | 1,5 KB |
| Cada UHCI | 16 bytes, y 4 KB (lista de tramas) si tiene algo conectado |
| Cada OHCI | 288 bytes |
| Cada EHCI | 192 bytes, y 4 KB si lleva teclado, ratón, mando o adaptador de red |
| Adaptador de red (si lo hay) | 1,7 KB del bloque residente, 2,1 KB de búfer de recepción y avisos, y 768 bytes (tres anillos del xHCI) o 320 (colas de las clásicas; 384 más de TD en una UHCI). El búfer de envío es el del disco. |

Medido en QEMU (xHCI y teclado, `DEVICE=HSPUSB.SYS /F`, 17/11/2026): sin
adaptador de red HSPUSB ocupa exactamente lo mismo que antes de tener la red
(los 115 octetos que ha crecido `.text` caben en el hueco hasta la página de
la zona; también con UHCI, y con `DEVICEHIGH` con xHCI y con EHCI); con el
adaptador, 7.232 octetos más (el bloque, tres anillos, el búfer de recepción
y otra entrada de reserva del xHCI).

Cuando hace falta memoria «de reserva» para lo que se conecte después (una
lista de tramas para una UHCI aparcada, o dos aparatos más en el xHCI), se
reserva al final de la inicialización, detrás de lo demás.

Mientras se inicializa hace falta memoria hasta `CS:red_hold + RED_LEN`
(unos 61,5 KB desde el principio del driver; 58 hasta el 17/11/2026).
Mientras tanto la zona no puede pasar de `CS:INIT_ORG`. `[USB-HUECO]` La
zona empieza en una página física, así que entre el final de lo residente
y ella queda un hueco de 0 a 4 KB (todo dentro de una página) que antes se
perdía: la zona útil bailaba entre 22,4 y 26,4 KB según dónde cargara DOS
el driver. Ahora `zalloc` mira primero en ese hueco (`gtop`, `gend`), y lo
que cabe ahí (colas, TD, contextos de aparato, el bloque de la red) no
gasta zona: entre los dos hay siempre unos 25 KB. Con el xHCI son 11,75 KB
fijos, 1 KB por aparato si sus contextos son de 32 octetos (2 KB si son de
64) y 2,5 KB del adaptador de red; con controladoras clásicas, 1,5 KB más,
y 4 KB de la lista de tramas de cada UHCI con algo conectado. Lo que no
hace falta hasta que la inicialización ha terminado se reserva al final y
puede caer por encima de `INIT_ORG`: las listas periódicas de los EHCI
(`fl_fin`) y el búfer de recepción del adaptador de red (`net_fin`).
Reparto cuando no cabe todo: primero lo que se enumera (teclados, ratones,
mandos, memoria, concentradores) y, lo último, el adaptador de red
(`net_late`). Con `/INFO`, una línea dice lo que queda al acabar la
enumeración: «Memoria de trabajo libre: N octetos en la zona y M en el
hueco. Aparatos en uso: K.» Con `DEVICEHIGH` en un bloque de memoria
superior más pequeño, HSPUSB dice «no me quedo, me falta memoria» sin tocar
nada (estado de INIT con el bit 9 puesto) y el núcleo lo carga abajo.

Lo que ocupa en la memoria superior, con `DEVICEHIGH` y HSPEMM, en las pruebas
de QEMU (`PARTE=C`; memoria USB y teclado):

| Controladora | Antes (todo residente) | Ahora |
|---|---|---|
| UHCI | 38.672 | 26.384 |
| OHCI | 34.848 | 22.560 |
| EHCI | 40.960 | 28.672 |
| EHCI + 3 UHCI (ICH9) | 38.896 | 32.768 |
| xHCI | 43.008 | 31.744 |

(Antes = HSPUSB 0.2 con todo residente; HSPUSB 0.1, que solo llevaba el xHCI, ocupaba 38.912 en la misma prueba.)

Dos reglas para quien toque el código:

- Lo de `.text` no puede usar nada de `.init` después del arranque. Lo
  comprueba `tools/initcheck.py` al compilar (falla si `.text` nombra una
  etiqueta de `.init` que no esté en su lista: las que solo se usan durante
  el arranque o tras comprobar `/V` o `/INFO`, que `rescan` apaga).
- `.init` tiene que acabar por debajo de F000h (lo comprueba el ensamblador;
  quedan unos 200 octetos: lo siguiente que crezca tendrá que bajar
  `INIT_ORG`, que es quitarle sitio a la zona).
  Las llamadas entre `.init` y `.text` son relativas de 16 bits y dan la
  vuelta a los 64 KB; con ese margen, origen y destino «sin la vuelta» nunca
  caen en la misma página de 4 KB, que es cuando QEMU 10 se salta la vuelta
  (lo hace al encadenar bloques traducidos de la misma página) y sigue
  ejecutando en `CS:1xxxxh`. En un procesador de verdad daría igual.

## Modo V86 (HSPEMM, EMM386)

[USB-V86] El acceso a la memoria física está en muy pocas rutinas:

| Rutina | Qué hace |
|---|---|
| `mrd`, `mwr` (hspusb.asm) | Los únicos accesos a registros en memoria (xHCI, OHCI y EHCI; `hc_rd` y `hc_wr` solo suman la base). En modo real, modo «irreal»; en V86 con VCPI, INT 15h AH=87h. |
| `phys`, `lphys` (hspusb.asm) | La única traducción a dirección física (de CS:desplazamiento y de dirección lineal); en V86, por VCPI (INT 67h AX=DE06h). Nada de lo que se entrega a una controladora cruza de página. |
| `fl_seg` (usb_hc.inc) | Dirección lineal de una lista de tramas a ES:DI, para rellenarla. |
| UHCI | No usa registros en memoria: solo IN/OUT. |

## Límites

- Un solo xHCI (el primero), 8 controladoras en total, 12 aparatos en uso a
  la vez (concentradores incluidos; de ellos, 8 como mucho en el xHCI), 8
  concentradores, una memoria USB, dos teclados, dos ratones, dos mandos y
  un adaptador de red. Eran 8 aparatos y 6 concentradores: un MacBook Air
  con un adaptador de red con concentrador los llenaba («USB: demasiados
  dispositivos» en el lector de tarjetas).
- Teclado, ratón, mandos y adaptador de red tienen que estar conectados al
  cargar el driver;
  la memoria USB se puede cambiar después (si no había ninguna al cargar, no
  hay unidad de DOS que ofrecer).
- En un EHCI sin controladoras compañeras ni traductor en el concentrador
  raíz, un aparato de USB 1.x conectado directamente no funciona (no hay
  quien lo lleve). Es raro: esos equipos traen un concentrador interno de
  USB 2.0 («rate matching hub»), y entonces va por el traductor.
- Transferencias isócronas (audio, cámaras): no.
- Memoria USB en una controladora clásica: si una orden falla por el
  transporte (un paquete perdido, un STALL, un error de fase), se hace la
  recuperación de Bulk-Only (Bulk-Only Mass Storage Reset, CLEAR_FEATURE de
  los dos endpoints, testigos a DATA0) y se repite una vez. En el xHCI no
  (el endpoint parado pediría Reset Endpoint y Set TR Dequeue Pointer).
- Aparatos de velocidad baja (bit LS de la UHCI, del ED de la OHCI y del QH
  del EHCI): hechos según la norma, **sin probar** (los teclados y ratones
  de QEMU son de velocidad plena).
- Las cuatro controladoras se sondean; no se usan sus interrupciones.

## Cómo probar

La red por USB: `tests/run_red_usb_tests.sh` (ver [RED.md](RED.md),
«Pruebas»): `-device usb-net` de QEMU en un puerto raíz y detrás de un
concentrador, con cada clase de controladora, en modo V86 y con los demás
aparatos a la vez. Ahí están también las pruebas de que el adaptador no
deja a nadie sin teclado, tecleando por el teclado USB con el `sendkey` del
monitor de QEMU: `tecladoehci` (lo del MacBook Air: el teclado en un EHCI y
el xHCI con memoria, dos concentradores, ratón y adaptador; con el HSPUSB
de antes el teclado no escribe), `dosteclados` y `dosratones`, `muchos` (10
aparatos en uso), `sinsitio` (`-DRED_SIN_SITIO`: el adaptador se queda sin
memoria y cede) y `sinlista` (`-DFL_FIN_FALLA`).

`tests/run_usbauto_tests.sh build/hispados.img [modo]`: RATONTST (el
descriptor de informe de los ratones), PC sin 8042 con xHCI y con EHCI
(HSPUSB sin opciones toma el USB; teclado al búfer de la BIOS, ratón con
HSPRATON y MOUSETST), el ratón leído según su descriptor (`descr`, con /INFO),
arranque de la imagen USB sin 8042 (toma también la memoria de arranque),
con 8042 y ratón PS/2 (no se toca nada), con 8042 sin ratón (`-DSIN_PS2=1`),
el traspaso de puertos de Intel (`-DINTEL_FAKE`: QEMU no tiene esos
registros; se simula un xHCI 8086:1E31 con máscaras 0Fh) y los receptores de
Bluetooth (`-DPROXY_TEST`: los aparatos de QEMU hacen de receptor). Lo que
**solo se puede probar en el equipo de verdad**: los registros de Intel en
sí (qué hace el PCH al pasar un puerto), la BIOS de Apple soltando el EHCI,
las transacciones partidas a través del concentrador interno, y el panel de
Apple en su modo HID.

En QEMU (tiene las cuatro):

```
tests/run_usbhc_tests.sh build/hispados.img [uhci|ohci|ehci|ehcicomp|xhci|mezcla|aparcar]
```

Con cada controladora: A) una memoria en un puerto raíz (leer, escribir,
carpeta, copiar, borrar, listar, `fsck.fat`); B) teclado, ratón, memoria y
mando, con un concentrador por medio (ratón, memoria y mando detrás); C) lo
mismo que A con HSPEMM (modo V86) y HSPUSB cargado con `DEVICEHIGH`, más el
teclado USB. `PARTE=A`, `B` o `C` hacen solo una parte. `mezcla` pone las
cuatro controladoras a la vez (teclado en la UHCI, ratón en la OHCI, memoria
en el EHCI y mando en el xHCI). En `ehci` (sin compañeras) no hay
concentrador: el de QEMU es de USB 1.1 y no se puede conectar a un EHCI
solo.
`ehcicomp` es un ICH9 (EHCI y tres UHCI compañeras); `aparcar` quita y pone
la memoria entre dos UHCI.

A mano:

```
qemu-system-i386 -drive file=build/hispados.img,format=raw,if=floppy -boot a \
    -device piix3-usb-uhci,id=u -device usb-kbd,bus=u.0 -device usb-mouse,bus=u.0
    (o -device pci-ohci, -device usb-ehci, -device qemu-xhci)
```

con `DEVICE=A:\HISPADOS\HSPUSB.SYS /F /INFO` en `CONFIG.SYS`.

En un PC de verdad: `/INFO` y una foto de la pantalla dicen qué
controladoras hay, cuáles usa la BIOS y qué se ha reconocido en cada puerto.

**Sin probar en hardware real**: nada de UHCI, OHCI ni EHCI se ha probado
todavía fuera de QEMU (traspaso desde una BIOS de verdad con SMM, tiempos de
los puertos, concentradores de USB 2.0 con traductor, aparatos de velocidad
baja reales).
