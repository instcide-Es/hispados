# Hispa-Pentium: novedades de cada versión

Lo que trae cada versión publicada, en pocas palabras. El detalle de cómo está
hecho va en [PENTIUM.md](../PENTIUM.md); las notas completas, en cada
[publicación de GitHub](https://github.com/instcide-Es/hispados/releases).
Los fallos de seguridad se cuentan sin detalles que sirvan para aprovecharlos.

**El Navegador sigue en pruebas**: mientras tanto, mejor no usarlo en páginas
que no sean de fiar.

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
