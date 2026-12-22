# Hispa-Pentium: novedades de cada versión

Lo que trae cada versión publicada, en pocas palabras. El detalle de cómo está
hecho va en [PENTIUM.md](../PENTIUM.md); las notas completas, en cada
[publicación de GitHub](https://github.com/instcide-Es/hispados/releases).
Los fallos de seguridad se cuentan sin detalles que sirvan para aprovecharlos.

**El Navegador sigue en pruebas**: mientras tanto, mejor no usarlo en páginas
que no sean de fiar.

## 0.8.31 (en preparación, de pruebas): toda la memoria del equipo, el arranque seguro, un escritorio más suelto, el Dell Chromebook 11 y el zoom del Navegador

**Todavía sin publicar**: falta probar la memoria de prueba en equipos de
verdad con 2 GB o más, y lo del Dell Chromebook 11 (la memoria de encima de
los 4 GB, el sonido y el botón del firmware de la Wi-Fi) en el propio equipo.
Lo que sigue dice en cada caso si está probado solo en la mesa.

**Más de 1 GB de memoria**

- **Hispa-Pentium usa ya la memoria de encima de 1 GB**: hasta unos 3-3,5 GB
  (la que cabe debajo de los 4 GB en un sistema de 32 bits; en VirtualBox
  con 4 u 8 GB, unos 3,5 GB). Antes se quedaba en 1 GB aunque el equipo
  tuviera 8. La de encima de 1 GB es para los programas; la de abajo sigue
  siendo la del núcleo y la de los aparatos (discos, USB, red, sonido), que
  la necesitan ahí. Lo de encima de los 4 GB, con PAE (el apartado siguiente).
- El Administrador de tareas, «Acerca de», el Panel de control y la orden MEM
  dicen la memoria que se usa de verdad.
- Los programas de Windows viejos que preguntan cuánta memoria hay reciben
  como mucho 2 GB, como en Windows (con 3 GB, algunos se creían sin memoria).
- Si algo fallara con tanta memoria, «sinmemoriaalta» en la línea del
  arranque vuelve a lo de antes (1 GB).

**La memoria de encima de los 4 GB (PAE)**

- **Con PAE, Hispa-Pentium usa también la memoria que el equipo tiene por
  encima de los 4 GB** (el Dell Chromebook 11 de 4 GB tiene 2 GB ahí y se
  quedaba en 1967 MB). El núcleo sigue siendo de 32 bits. PAE solo se enciende
  si el procesador lo tiene **y** hay memoria ahí arriba: en los demás
  equipos todo sigue igual. Con NX (lo que no es programa no se puede
  ejecutar) si el procesador lo tiene. **Probado en QEMU; en un equipo de
  verdad, todavía no.**
- El Administrador de tareas y la orden MEM dicen si PAE está en uso y
  cuánta memoria hay encima de los 4 GB.
- En la línea del arranque: «sinpae» (como antes), «sinnx» (PAE sin NX) y
  «conpae» (PAE aunque no haya memoria arriba).
- **El arranque de las memorias hechas con GRUB 2.14** en equipos con UEFI
  como ese Chromebook (se quedaban en negro al entrar en el núcleo): la
  imagen del cargador lleva ahora los módulos que hacen falta, sea cual sea
  el GRUB con que se haga. Y el arranque deja un rastro en la pantalla
  («paso 1» a «paso 5») para saber dónde se queda si se queda.

**El Dell Chromebook 11 (3120, «Candy»)**

- El teclado de dentro, la fila de arriba (atrás, el volumen...), el
  touchpad de Elan, la batería, la tapa y el botón de
  encendido, que **pregunta antes de apagar** (con «Cancelar» elegido; esto,
  en todos los equipos).
- **El sonido** (el LPE de Intel con el chip MAX98090 y el firmware libre
  SOF): altavoces, auriculares y la salida a mano en Configuración > Sonido.
  **Sin probar todavía en el equipo de verdad.**
- **El Wi-Fi de Intel (7260): el botón «Descargar el firmware de la
  Wi-Fi»**. Ese firmware no es libre y no va con Hispa-Pentium; el botón
  enseña la licencia de Intel y, si se acepta, lo baja de kernel.org,
  comprueba su huella y pone el Wi-Fi en marcha sin reiniciar. Sin red:
  «Copiar desde una memoria USB».

**Los programas instalados y la carpeta del sistema**

- **Caben 128 accesos de programas** en el menú Inicio y en el tapiz (eran
  32: con todos los grupos del catálogo instalados, los últimos —ClicGest,
  Escudo— no salían, sin decir nada). Y «Programas y actualizaciones» avisa
  si el acceso de un paquete no va a salir.
- **La carpeta del sistema (C:\HISPA), como en Windows XP**: a una persona
  administradora ya no se le niega cambiar algo ahí con Mi equipo o con la
  Consola: sale un aviso del sistema («Continuar» / «Cancelar», con Cancelar
  elegido; la contraseña, la primera vez de la sesión). A un usuario normal
  se le sigue negando.

**El Navegador (0.3.0) y abrir desde Internet**

- **Zoom**: Ctrl +, Ctrl −, Ctrl 0, Ctrl con la rueda, y un botón con el
  porcentaje en la barra. Vuelve a colocar la página (no agranda los puntos)
  y se recuerda por sitio.
- **Botón derecho sobre una imagen o un enlace**: «Guardar imagen como...»,
  «Copiar imagen», «Guardar enlace como...» y copiar su dirección.
- **El cuadro de Abrir** de Pluma, Cuentas, Pintura, Presentaciones,
  Publicaciones, Facturas, Datos, el Lector de PDF y el Mirador **acepta una
  dirección http:// o https://**: la baja (hasta 64 MB), la pasa por Escudo
  y la abre. Un programa no se abre nunca así. Si Escudo no ha podido
  revisar lo bajado, se pregunta antes de abrirlo (**Escudo 0.2.5**: ya no
  da por limpio lo que no ha mirado; antes, un archivo con un espacio en el
  nombre se quedaba sin revisar. Lo mismo en los adjuntos de **Correo
  1.0.10**).
- Con cuentas de usuario, **al cerrar la sesión se vacía el portapapeles**
  (el texto y la imagen): lo copiado no es para el que entra después.
- Las descargas grandes del Navegador siguen aunque se cierre.
- **Descargas, el gestor de descargas** (paquete nuevo, **gestdesc 0.8.31**;
  Inicio > Internet > Descargas): se pegan una o varias direcciones web y
  las baja en cola; se pueden pausar y seguir, poner un límite de velocidad
  y comprobar la huella SHA-256. Lo grande del Navegador va a su lista.

**El arranque seguro**

- Si un controlador (la red, el Wi-Fi, el sonido, el Bluetooth o ACPI) hace
  que el equipo no llegue a arrancar **dos veces seguidas**, a la tercera no
  se pone en marcha y el escritorio lo dice, con un botón **«Volver a
  activarlo»** (con usuarios, pide la contraseña de un administrador). Si se
  estaban cargando varios a la vez, el aviso dice que puede que no sea ese.
- En el menú del arranque, la entrada nueva **«a prueba de fallos»** arranca
  sin ninguno de esos cinco. `DISPOSIT /ARRANQUE` dice cómo está y
  `DISPOSIT /REACTIVAR` vuelve a activar uno.
- Con el disco de solo lectura (el CD) no se lleva la cuenta.

**Un escritorio más suelto**

- **La flecha del ratón no se para** aunque el escritorio esté ocupado: se
  sigue moviendo mientras un programa lo tiene trabajando.
- **El escritorio repinta solo lo que cambia**: al mover o tapar ventanas se
  dibuja mucho menos (en la prueba con cinco programas, unas diez veces menos
  puntos). Los vídeos y las consolas en una ventana van igual de rápido que
  antes.
- **ESCRITORIO LATENCIA** y la pestaña «Latencia» del Administrador de
  tareas dicen qué programa, tecla o clic causó un parón del escritorio (sin
  apuntar qué tecla era: solo «una tecla»).

**Las consolas y el sonido**

- **En Hispa-Nes, Hispa-System e Hispa-Spectrum manda el reloj y el sonido se
  ajusta solo**: cada cuadro a su hora, sin cortes ni tirones aunque la
  tarjeta de sonido vaya un poco más deprisa o más despacio que el reloj. F9
  y /FPS dicen los tirones por minuto y cómo va el sonido.
- **Ya no se oye un pequeño corte al empezar un tono o un sonido corto**
  (pasaba desde la 0.8.29), ni un hueco en el segundo sonido de un programa
  que deja el canal abierto; y el sonido de los programas de Windows ya no
  «va hacia atrás» con búferes en bucle cortos.

**Lo que queda para la 0.8.32**

- Lo que lanza el propio escritorio todavía cuenta como lanzado por el
  sistema para encender WireGuard, SSH y Tailscale.
- Al cambiar de red, la IP de la red anterior puede tardar en soltarse.
- Un servidor de Tailscale que conteste muy despacio, a trocitos, aún puede
  alargar la espera del principio.
- Una imagen PNG pequeña que al descomprimirse crece muchísimo todavía puede
  pedir mucha memoria al abrirla.
- Una pulsación de Control muy corta (más corta que una vuelta del
  escritorio) puede perderse.

**Los paquetes que suben**: **base 0.8.31** (el núcleo: la memoria alta y
PAE, el arranque seguro, el puntero de rescate, el compositor por zonas,
ESCRITORIO LATENCIA, el Chromebook, los 128 accesos y el aviso de la carpeta
del sistema), **Mi equipo 0.9.20** (DISPOSIT /ARRANQUE y /REACTIVAR; el aviso
de la carpeta del sistema), **Sonido 1.5.2** (y el MAX98090), **Programas de
Windows (win32) 1.9.4**, **Consolas 1.2.2**, **Red 0.8.31** (el motor de las
descargas), **HTTPS (tls) 0.8.31**, **Wi-Fi 0.8.31** (el botón del firmware),
**Programas y actualizaciones (paquetes) 1.9.11**, **Pintura 2.0.7**,
**Navegador 0.3.0**, **Pluma 2.0.9**, **Cuentas 2.0.6**, **Presentaciones**,
**Publicaciones**, **Facturas** y **Datos 2.0.4**, **Lector de PDF 2.0.3**,
**Mirador 1.0.6**, **Termómetro 1.2.4**, **Escudo 0.2.5**, **Correo
1.0.10** y el nuevo **Descargas (gestdesc) 0.8.31**. Los demás, como en la 0.8.30.

## 0.8.30 (de pruebas y de seguridad)

**Lo que se nota: con cuentas de usuario, WireGuard, el servidor SSH y
Tailscale se encienden desde ORDENES o la Consola en el modo administrador.**
En un equipo con usuarios, `WG /ENCENDER`, `SSHD /ENCENDER` (y `/APAGAR`,
`/PUERTO` y `/CLAVE`) y `TAILSCALE /CONECTAR` hay que escribirlos en ORDENES
o en la Consola **después de pedir el modo administrador** (la orden `ADMIN`).
Sin él, o desde otro programa (aunque sea de la sesión de un administrador),
se niegan («Eso solo lo puede hacer un administrador…»). Sin usuarios, como siempre.

Otra versión de arreglos: sobre todo, **los discos dañados**. La revisión del
16/12 estropeó a propósito unas 9.100 imágenes de disco pequeñas (FAT, exFAT,
NTFS e ISO, un campo cada vez) y encontró que un solo dato mal puesto, con
una orden corriente, podía escribir fuera del volumen, borrar archivos de
otros o parar el núcleo. Lo encontrado está arreglado. **No quiere decir que
los discos dañados estén cubiertos del todo**: está mirado el código de los
sistemas de archivos con esas imágenes y con las pruebas nuevas; queda sin
mirar lo que pasa dentro del núcleo en general, las listas de atributos de
NTFS, los archivos comprimidos de NTFS, los discos de sectores que no son de
512 octetos y la carpeta $Extend.

**Discos dañados**

- **FAT**: un archivo cuyo primer cluster no es del volumen ya no escribe
  detrás del volumen (en un disco de verdad, en la partición de al lado) ni
  contesta «bien»: da error. Un archivo cuya cadena de clusters está rota da
  error al leerlo (antes la copia salía más corta sin avisar) y al alargarlo.
  Una cadena que da vueltas se ve enseguida (antes se recorría hasta tantas
  veces como clusters tiene el volumen: en una memoria de 8 GB, más de un
  minuto con el disco parado). Un volumen cuya FAT no llega a todos sus
  clusters se lee con los que caben, y de solo lectura (como en Linux); una
  FAT32 con la raíz fuera del volumen no se monta. En FAT32, un archivo que
  dice empezar en la carpeta raíz no se escribe ni se corta, y al borrarlo la
  raíz se queda.
- **exFAT**: un archivo que dice medir más que todo el volumen ya no pisa ni
  da por libres los archivos de otros al escribir en él o al borrarlo (al
  borrarlo se quita su entrada; su sitio queda ocupado hasta que se repare el
  disco). Y antes de poner a cero lo que va de lo válido a lo que mide, se
  mira que ese sitio esté en uso en el mapa de bits.
- **NTFS**: un nombre de 0 letras, un atributo con un largo imposible o un
  registro que dice reservar otra cosa ya no paran el núcleo ni lo cuelgan al
  escribir o cambiar de nombre: el archivo da error. Una carpeta con el
  índice desordenado ya no se lista sin fin: da error.
- **NTFS, más**: un registro que dice reservar más de lo que mide, o la raíz
  de un índice con un tamaño que da la vuelta, ya no hacen que crear un
  archivo o una carpeta pare el núcleo: da error.
- **FAT, cambiar de nombre**: un REN cuya entrada vieja quedaba partida entre
  dos clusters de la carpeta podía, a veces, dejarla duplicada (lo que se
  sabía «seguido» de otra carpeta se tomaba por de esta). Ya no.
- **CD (ISO 9660)**: un registro de carpeta imposible da error en vez de
  saltarse sin decir nada lo que quedaba de ese sector; y un disco de varias
  sesiones cuyo primer descriptor solo cuenta la última se lee otra vez (la
  0.8.29 lo daba por «carpeta no válida»).
- Lo mismo que la 0.8.29 en un disco sano: las pruebas nuevas comparan, octeto
  a octeto, lo que queda en volúmenes FAT12, FAT16, FAT32, exFAT y NTFS sanos
  tras crear, añadir, borrar, hacer carpetas y cambiar de nombre.

**Lo que la 0.8.29 dejó a medias**

La 0.8.29 anunció arreglos que la revisión de después (15/12) encontró
incompletos. Ahora sí:

- **El túnel de WireGuard y los servicios que se encienden a mano**: un
  programa cualquiera de la sesión de un administrador aún podía montar el
  túnel por otro camino (WG /ENCENDER). Ahora WireGuard, el servidor SSH y
  Tailscale solo se encienden, o se apagan o cambian, si los lanza el modo
  administrador (o el escritorio; sin usuarios, como siempre).
- **La reserva del sistema**: un programa aún se podía quedar los canales
  de sonido de la reserva lanzando muchas veces SONIDO.BIN. Ahora la reserva
  va por quién lanza, no por qué se lanza.
- **Las redes Wi-Fi guardadas**: la marca de que todas van firmadas está
  también fuera de WIFI.INI (WIFI.FIR); y el nombre de una red ya no mete
  caracteres de control en WIFI.LOG (la 0.8.29 lo anunciaba, y aún pasaba).
- **FAT con carpetas en ciclo**: ver «Discos dañados» (la cadena que da
  vueltas).

**Más arreglos**

- HSPRED, HSPWIFI y HSPACPI ya no se descargan con /U mientras Windows está
  en marcha (decían «descargado» y la tarjeta podía seguir escribiendo en la
  memoria): piden salir antes de Windows.
- Las imágenes BMP de cabecera nueva (V4 y V5) con máscaras de colores se
  cargan otra vez en los programas de Windows (la 0.8.29 las rechazaba).
- Un controlador USB 3 que dice no tener puertos, una tabla ACPI vacía, una
  miniatura de alto 0 o un equipo sin aparatos en la lista ya no hacen dar al
  núcleo (o al programa) cuatro mil millones de vueltas; y pedir los
  registros de un aparato con un tamaño que da la vuelta, tampoco.

**Tailscale y la red**

- Tailscale: lo que mande el servidor de control se lee sin salirse de lo que
  mide (un mensaje mal hecho ya no puede tumbar el servicio), y la respuesta
  del principio tiene plazo. Las opciones de TCP y de DHCP y lo que manda un
  aparato Bluetooth, también dentro de lo que miden; una oferta de DHCP con
  una IP imposible se descarta; y una dirección https muy larga ya no se sale
  de su sitio.

**Programas de Windows**

- WIN32.LOG dice cómo arranca y cómo acaba cada programa (lo que ha lanzado,
  sus mensajes de aviso) y WIN32 tiene ya las funciones del «thread pool» y
  AreFileApisANSI que pedía Half-Life: es para saber por qué no arranca, no
  quiere decir que ya arranque.
- **Antes de mandar WIN32.LOG a nadie, léalo**: guarda la línea de órdenes
  completa de cada programa que arranca o se lanza y el texto de sus cuadros
  de mensaje, y ahí puede haber una contraseña o una clave. Bórrela de la
  copia o no la mande.

**Lo que queda para la 0.8.31**

- Al empezar un tono o un sonido muy corto puede oírse un pequeño corte (no
  es nuevo: ya pasaba en la 0.8.29).
- Lo que lanza el propio escritorio todavía cuenta como lanzado por el
  sistema para encender esos servicios; se afina en la 0.8.31.
- Al cambiar de red, la IP de la red anterior puede tardar en soltarse.
- Un servidor de Tailscale que conteste muy despacio, a trocitos, aún puede
  alargar la espera del principio.
- Una imagen PNG pequeña que al descomprimirse crece muchísimo todavía puede
  pedir mucha memoria al abrirla.

**Los paquetes que suben**: **base 0.8.30** (el núcleo: discos dañados,
cuentas sin signo, el modo administrador para los servicios), **Red 0.8.30**,
**HTTPS (TLS) 0.8.30**, **Wi-Fi 0.8.30**, **Bluetooth 0.6.2**, **SSH 0.9.6**,
**Tailscale 0.8.13**, **Mi equipo 0.9.19**, **Programas de Windows (win32)
1.9.3** e **Hispa-PDF 1.0.8**. Los demás, como en la 0.8.29.

## 0.8.29 (de pruebas y de seguridad)

Una versión de arreglos: lo que encontraron las revisiones del 14 y el 15/12
(el núcleo, los aparatos, el Bluetooth, el Wi-Fi, las letras y los programas).
Nada cambia en el uso de cada día; se nota en que el sistema aguanta mejor los
programas que se portan mal, los aparatos raros y los archivos preparados.

**El núcleo (base 0.8.29)**

- **Programas con varios hilos**: varias llamadas del núcleo que dos hilos
  de un mismo programa podían pedir a la vez (la prueba de la memoria del
  Termómetro, las gráficas NVIDIA, la unidad en memoria M:, esperar a una
  tarea hija) van ahora de una en una. Antes, en el peor caso, se estropeaba
  memoria del núcleo y el equipo se paraba.
- **La memoria**: un programa ya no puede dejar al núcleo sin memoria (le
  queda siempre un suelo) ni quedarse él solo casi toda; y si un programa
  quita o protege a medias una página en la que el núcleo está escribiendo, se
  acaba ese programa, no el sistema.
- **Cuotas**: un programa ya no puede llenar las tablas del núcleo (tareas,
  hilos, archivos abiertos, canales de sonido, conexiones de red) hasta que
  nadie más pueda lanzar ni abrir nada: cada programa tiene su cuota, y el
  sistema se guarda una reserva.
- **La coma flotante y los programas de Windows**: en los Pentium sin FXSAVE
  (el Pentium y el Pentium MMX, como el Compaq Armada) un programa nuevo
  ya no ve los números que dejó el anterior; y cada programa conserva sus
  registros FS y GS (antes, uno podía romper a los programas de Windows que
  corrían a la vez).
- **La unidad del sistema**: lo que el sistema lee o lanza de sus carpetas
  (\HISPA, \WIN32, el firmware del Wi-Fi y del Bluetooth...) sale siempre de
  la unidad del sistema, y no de una memoria USB que esté delante; los
  servicios se reconocen también por quién los lanza; la letra del sistema la
  da una sola función en todos los programas.
- **El intérprete de órdenes**: el PATH de fábrica es el del sistema, y en
  modo administrador el sistema va antes que la carpeta de trabajo.
- **Discos y aparatos**: FAT con carpetas en ciclo, NTFS con índices
  enrevesados, CD (ISO 9660) con carpetas desmesuradas, ATAPI, UHCI, xHCI,
  memorias USB que no contestan (se dejan en 20 s), discos LBA28, CardBus y el
  control del móvil: todos con topes, sin salirse de lo que miden.
- **La hora y ACPI**: el reloj del equipo (la CMOS) se lee de una vez; si
  el ACPI del equipo también lo usaba, a veces se leía otro dato (una
  temperatura que salía con el valor de los minutos, o la hora mal).
- Quitar un USB, expulsar el CD, los cerrojos con nombre y el volumen de otro
  canal de sonido ya no los puede tocar cualquier programa.

**Aparatos**

- **Bluetooth 0.6.1**: solo se empareja lo que se ha pedido (por BLE y por
  BR/EDR); cancelar y olvidar cortan la conexión pendiente; BT.LOG ya no
  apunta lo tecleado en un teclado Bluetooth ni trozos de las claves; los
  paquetes de un aparato mal hecho (sucesos, SDP, GATT, la UART) se leen sin
  salirse.
- **Wi-Fi 0.8.29**: las redes guardadas en WIFI.INI van firmadas también las
  abiertas; el nombre de una red ya no mete caracteres de control en
  WIFI.LOG; el microcódigo de las Broadcom y la ventana del Wi-Fi, con topes.
- **Sonido 1.5.1**: un .WAV con la cabecera estropeada ya no cuelga el
  servicio, y un programa ya no se queda las 16 voces.
- **Baterías**: las sumas de lo que dicen las baterías, con tope.

**Los controladores para MS-DOS** (HSPEMM, HSPXMS, HSPPMAN, HSPACPI,
HSPWIFI, HSPRED y HSPSND)

- El DMA con memoria EMS o superior: el búfer entero se mira en memoria
  física; si no se puede hacer bien, el canal se tapa y el programa recibe
  un error en vez de pisar memoria de otro.
- Con Windows 3.11 en modo 386 mejorado en marcha, los residentes de ACPI,
  Wi-Fi y red ya no tumban Windows: esperan a que se salga de él.
- Copias de memoria XMS, el IOCTL de HSPPMAN, FRAME= de HSPEMM, los registros
  de depuración y el archivo HSPACPI.BIN, con topes; y el HD Audio con la
  tarjeta por encima de 4 GB ya no escribe en la memoria baja.

**Programas**

- **Letras TrueType**: los tres fallos de las letras que quedaban de la 0.8.28
  y el mismo en el Lector de PDF están cerrados, con una sola comprobación de
  las TrueType para la oficina, el PDF y el Navegador (**Pluma 2.0.8**,
  **Cuentas 2.0.5**, **Presentaciones 2.0.3**, **Publicaciones 2.0.3**,
  **Facturas 2.0.3**, **Datos 2.0.3**, **Lector de PDF 2.0.2**,
  **Hispa-PDF 1.0.7**).
- **Navegador 0.2.12** (sigue en pruebas): las imágenes PNG, JPEG y GIF se
  miden antes de descodificarlas; las letras de la web pasan por la misma
  comprobación que las de la oficina; la hoja de estilo se lee sin salirse; y
  la carpeta de trabajo, con su letra.
- **Programas de Windows (Win32 1.9.2)**: un .EXE ajeno (sus cabeceras, sus
  recursos: textos, iconos, mapas de bits y cursores) se lee sin salirse de lo
  que mide el archivo, también en «WIN32 COMPRUEBA». Y, **lo más
  importante de esta parte**: el antivirus Escudo no llegaba a mirar los
  programas de Windows al lanzarlos (el aviso de Win32 a Escudo no le
  llegaba nunca); ahora sí.
- **Correo 1.0.9**: CUENTAS.INI ya no se corta (se perdía la contraseña
  guardada), y sus archivos se guardan enteros o nada; los temporales del
  Correo y de Mi equipo (**Mi equipo 0.9.18**), en la unidad del sistema.
- **Miniaturas, Mirador 1.0.5, Pintura 2.0.6 y Reproductor 1.2.3**: la imagen
  se mide antes de descodificarla, y los BMP de arriba abajo y las fotos
  corrientes vuelven a tener miniatura; un .CUE raro ya no desborda el
  Reproductor.
- **Termómetro 1.2.3**: sus programas auxiliares salen siempre del sistema,
  nunca de la carpeta de trabajo.
- **Red 0.8.29**: cada programa con su cuota de conexiones, puertos y
  escuchas.
- Con la letra del sistema al día, suben también **TLS 0.8.29**, **SSH 0.9.5**, **Tailscale 0.8.12**, **Comprimidos 1.0.5**,
  **Juegos 1.0.2**, **Consolas 1.2.1** y el **Asistente de compatibilidad
  1.1.3**.


## 0.8.28 (14/12/2026, de pruebas y de seguridad)

Lo principal (instaladores con archivos de más de 2 GB, el CD en VirtualBox,
las memorias USB y los CD preparados, el modo administrador, los usuarios y
sus carpetas, los programas de Windows y el núcleo) está en las
[notas de la 0.8.28](https://github.com/instcide-Es/hispados/releases/tag/hispa-pentium-0.8.28).
Además, y no se dijo con estas palabras en todos los sitios:

- **Navegador 0.2.11**: una página con una imagen de medidas enormes o una
  tabla con un número de columnas desorbitado ya no hace escribir al Navegador
  fuera de su sitio (NV1 y NV2 de la auditoría).
- **Correo 1.0.8**: el servidor de una cuenta ya no puede cambiar los ajustes
  de las demás con un nombre de carpeta con saltos de línea, ni desbordar la
  lista de mensajes de POP3 con un recuento absurdo (CO1 y CO2).
- **Asistente de compatibilidad**: el CAB de dentro de un instalador se saca
  junto al .EXE comprobado, y el descompresor LZX ya no se sale de su sitio con
  un archivo preparado (D1 y D2).
- **Miniaturas**: con topes de puntos, de memoria y de tiempo (10 s).
- **Letras TrueType**: en la 0.8.28 solo se cerró uno de los cuatro fallos de
  las letras (el glifo de respaldo de la oficina). Los otros tres y el mismo
  fallo en el Lector de PDF quedaron para la 0.8.29.
