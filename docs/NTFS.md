# NTFS de leer y escribir (Hispa-Pentium, rama `ntfs-escritura`)

*30/11/2026. Carlos: «NTFS no hay que descuidarlo porque lo necesitamos». Este
documento dice cómo está hecho, para revisarlo y para llevarlo luego a Hispa-64.*

Dos módulos de Castel en `castel/nucleo32/`:

- **`ntfs.cas`** (Ntfs): leer (desde la 0.8.16) y, al montar, decidir si se puede
  escribir (`vols[v].ro`: 0, o el motivo).
- **`ntfsesc.cas`** (NtfsEsc): escribir. Lo llama `fat.cas` (con su cerrojo), como a
  `exfat.cas`; lo de leer lo sigue haciendo `ntfs.cas`, y cada vez que se escribe un
  registro se le dice que olvide lo que tenía en la memoria (`olvida_cachés`).

Todo escrito desde cero con la documentación pública del formato (la de Linux-NTFS y
la de Microsoft). El código de ntfs-3g (GPL-2.0+) se ha **estudiado** para entender el
formato y lo que Windows espera (el orden de las colaciones, el `link_count`, el
descriptor de seguridad de «todos», el diario limpio); de él no se ha copiado nada.
Nada de código cerrado de Microsoft.

## 1. Qué escribe y qué no

| Se puede | No se puede (y se dice por qué) |
|---|---|
| Crear archivos y carpetas (nombres de hasta 255 letras, con ñ y acentos) | Escribir en un volumen sucio, en hibernación o con el diario a medias |
| Escribir, añadir, cortar y alargar (lo nuevo se lee a cero) | Cambiar archivos comprimidos (LZNT1) o cifrados (EFS): se leen |
| Borrar archivos y carpetas vacías (también los que tienen identificador de objeto, `$OBJECT_ID`, y los enlaces de Windows, puntos de análisis `$REPARSE_POINT`: su entrada sale de `$Extend\$ObjId:$O` o de `$Extend\$Reparse:$R`) | Escribir en un punto de análisis (un enlace, un archivo de OneDrive o deduplicado): se dice por qué |
| Cambiar de nombre (también de mayúsculas, y a otra carpeta; también carpetas enteras) | Escribir en archivos de más de 4 GB (las posiciones de las llamadas son de 32 bits): se leen sus primeros 4 GB, se cambian de nombre y se borran |
| Los atributos de DOS (solo lectura, oculto, sistema, archivar) | Los archivos del sistema (los registros 0 a 23 y lo de `$Extend`) |
| Archivos con varios nombres (*hard links*), con lista de atributos, muy troceados, dispersos (sus huecos se llenan), con flujos alternativos (se escribe el de siempre) | Formatear en NTFS (de momento, no: FORMATEAR y Mi equipo dan FAT16 o FAT32; un mkntfs propio pide `$UpCase`, `$Secure`, `$AttrDef` y `$Extend` hechos aquí, y sin chkdsk para juzgarlo no se ha querido arriesgar) |

Los motivos van por la llamada 252 (los mismos números en `ntfs.cas`,
`llamadas.cas` y `fat.cas`): 4 sucio, 5 hibernación, 6 diario, 7 comprimido, 8
especial, 9 versión o forma que no se escribe, 10 demasiado troceado, 11 un nombre
corto de varios archivos (y 2 cifrado, 3 más de 4 GB). Mi equipo dice «NTFS» si se puede escribir, o «NTFS, solo lectura (…)»
con el porqué; el arranque (`disco 0: …, NTFS (SATA)`) dice «(de solo lectura)» solo
si lo es.

## 2. Los datos, lo primero

**Cuándo no se escribe nada** (lo mira `ntfs.cas` al montar; el volumen se monta igual,
de solo lectura, y se dice):

- `$Volume` sucio (`VOLUME_IS_DIRTY`), o Windows a medias con algo (cambiar el tamaño
  del diario, ponerse al día, borrar el diario de cambios, chkdsk en marcha: las
  marcas `0x4036`);
- en hibernación: `\hiberfil.sys` empieza por «hibr»/«HIBR», o mide menos de 4 K (como
  hace ntfs-3g: no se puede mirar, se da por hibernado);
- el diario (`$LogFile`) sin vaciar: se buscan sus dos páginas de reinicio («RSTR», o
  «CHKD» si las tocó chkdsk) en 0, 512, 1024… hasta 64 K, con sus correcciones; de la
  más nueva (mayor LSN), su zona de reinicio: si tiene clientes en uso y no lleva la
  marca de limpio, Windows dejó cambios sin pasar. Todo a `0xFF` es un diario vaciado
  (limpio). Lo que no se entiende, por si acaso, sucio;
- `$MFTMirr` distinto de los primeros registros de la MFT (sector a sector);
- una versión que no es la 3.1, registros que no son de 1 K ni de 4 K, clusters de
  más de 64 K, bloques de índice de menos de 1 K, un volumen que dice ser más grande
  que su disco.

El diario no se toca nunca (como ntfs-3g con un diario limpio): Windows lo ve limpio y
no repite nada.

**La marca de sucio**: antes del primer cambio de una operación, `$Volume` se marca
sucio (y su copia en `$MFTMirr`) y se asienta en el disco (`asentar`: la caché del
disco, vaciada). Al acabar la operación, si no queda nada abierto para escribir en el
volumen y nada ha ido mal, todo se asienta y la marca se quita (y se asienta otra vez).
Es lo mismo que hace `exfat.cas`. Así, si se va la luz con algo a medias, el volumen se
queda sucio y Windows lo revisa (chkdsk) al arrancar; y mientras está sucio, aquí no se
vuelve a escribir en él. Si algo falla a medias (el disco, un registro roto), el volumen
se queda sucio y ya no se escribe en él hasta desmontarlo.

**El orden de las escrituras** (no hay diario: el orden es lo que hace que un corte
solo pueda dejar cosas que chkdsk arregla sin perder nada de lo ya cerrado):

- lo que se ocupa (los bits de `$Bitmap` y de `$MFT:$BITMAP`) va antes que lo que lo
  usa; lo que se suelta, después de que ya nada lo use en el disco (se apunta y se
  suelta al acabar, tras asentar): nunca un cluster de dos archivos;
- los datos de un archivo, antes que su registro (que dice cuánto mide);
- los registros de extensión, antes que el registro base que los nombra;
- al crear, el registro del archivo antes que su entrada en la carpeta; al borrar, la
  entrada primero, luego el registro (sin usar, con la secuencia siguiente), luego sus
  clusters;
- al cambiar de nombre: la entrada nueva, luego fuera las viejas, luego el registro;
- al partir un nodo del índice: el bloque nuevo, luego el viejo, luego el padre.

Si algo falla antes de escribir ningún registro, lo cogido se devuelve (`deshaz`); si
ya se había escrito alguno, no (el volumen se queda sucio).

## 3. Cómo está hecho

**Los archivos en la memoria** (`Ino`, casillas `S_ARCH`, `S_DIR`, `S_DIR2`, `S_MFT`): el
registro base y todos sus registros de extensión (los que nombra su
`$ATTRIBUTE_LIST`, hasta 12), del montón (`Monton.reservar`, 192 K la primera vez que
se escribe). Cada operación trae lo que necesita, lo cambia en la memoria y lo guarda
(`guarda`: las extensiones primero, el base el último; las extensiones que se quedan
vacías, sin usar). Si ha cambiado dónde están los atributos, la lista de atributos se
rehace entera (ordenada por tipo, nombre y primer VCN), residente si cabe en el
registro base y si no en clusters (y se quita si ya no hay extensiones).

**Los atributos de un registro** se mantienen en orden (tipo; con el mismo tipo, el
nombre por la tabla de mayúsculas; los trozos de un no residente, por VCN), cada uno con
su número (`instance`, del contador del registro). Un `$DATA` residente pasa a no
residente cuando ya no cabe (o pasa de medio registro); al revés, nunca.

**Las listas de trozos** («data runs»): se leen enteras a la memoria (hasta 4000
trozos), se cambian y se vuelven a escribir. La longitud y el desplazamiento van con
signo (el bit de arriba, a 0 en los positivos: si no, ntfs-3g y Windows no los leen).
Si no caben en el registro, el atributo va a registros de extensión, a trozos (y el
archivo tiene lista de atributos). `allocated_size` = los clusters; `initialized_size`
≤ `data_size` ≤ `allocated_size`; en los dispersos, `compressed_size` = los clusters de
verdad.

**Los clusters** (`$Bitmap`): se busca justo detrás del último trozo del archivo (para
que no se trocee); si no, el primer hueco donde quepa todo desde la pista; si no, el más
grande. Al escribir se coge un poco de más (un octavo, hasta 16 MB) y al cerrar se
suelta lo que sobra. Los datos nuevos van detrás de la «zona de la MFT» (un octavo del
volumen tras su principio), como hace Windows, para que la MFT pueda crecer seguida.

**La MFT**: un registro libre se busca en `$MFT:$BITMAP` del 64 en adelante (los de
antes son del sistema o están reservados, como en ntfs-3g); su secuencia, la que tenga
(al soltarlo se le suma uno). Si no hay, la MFT crece 64 registros: los clusters (detrás
de los suyos si se puede), los registros nuevos con forma de «sin usar», su `$BITMAP`
si no le caben los bits (en octetos de 8 en 8), y al final el registro 0 (y su copia).
Una MFT con lista de atributos no crece (se dice: demasiado troceado).

**Las carpetas** (`$I30`, un árbol B por el orden de NTFS: por la tabla de mayúsculas
`$UpCase` entera —se trae al escribir, 128 K—; si son iguales así, el más corto; si
también, la primera letra distinta tal cual):

- **meter**: se baja por el árbol hasta la hoja; si no cabe, el nodo se parte (las de
  la izquierda, a un bloque nuevo; las de la derecha se quedan; la del medio sube al
  padre, con la izquierda como hijo), y así hacia arriba; si se llena la raíz (que vive
  en el registro y se queda con 512 octetos libres), sus entradas bajan a un bloque
  nuevo y ella se queda con el final apuntándolo (y se hacen `$INDEX_ALLOCATION` y
  `$BITMAP` si no los tenía). `$INDEX_ALLOCATION` crece un cuarto cada vez;
- **quitar**: si la entrada está en una hoja que no se queda vacía (o en la raíz), sin
  más; si no (una entrada de un nodo de dentro, una hoja que se vaciaría), **se rehace
  el índice entero**: las entradas en orden a la memoria (del montón), y un árbol nuevo
  de abajo arriba, con los nodos llenos, en los bloques que ya tenía (y los que falten);
  la raíz, la última; los bloques que sobran, sin usar. Si cabe todo en la raíz, la
  carpeta se queda sin bloques. Nunca queda un nodo con solo la entrada del final;
- **las vistas de `$Extend`** (`$ObjId:$O`, los identificadores de objeto, y
  `$Reparse:$R`, los puntos de análisis) son el mismo árbol B, con otra clave (números
  de 32 bits, por orden: el GUID; la etiqueta y la referencia del archivo): al borrar un
  archivo que está en ellas, su entrada se quita igual (si se rehace, se rehace);
- lo que se repite del archivo en sus entradas (las fechas, lo que mide, los atributos)
  se pone al día al cerrarlo, en las entradas de **todos** sus nombres (como ntfs-3g), y
  lo que mide, también en sus `$FILE_NAME`.

**Los nombres**: de la página 437 a UTF-16. Valen los de Windows (sin `" * / : < > ?
\ |`, sin los de control, sin acabar en punto o espacio, ni CON, PRN, AUX, NUL, COM1…,
LPT1…). Un 8+3 en mayúsculas va en el espacio «Win32 y DOS» (3); los demás, en «Win32»
(1), sin nombre corto aparte (como Windows 8 y después en los discos de datos). Al
borrar o cambiar de nombre, se van el nombre dicho y su pareja (el DOS de un Win32, o
al revés). El número de nombres del registro (`link_count`) cuenta todos los
`$FILE_NAME`, también los de DOS (como ntfs-3g y Windows).

**Los nombres cortos**: aquí no se guardan nombres de DOS; los programas que solo saben
de 8+3 ven uno sacado del largo (`DOCUME~1.TXT`, siempre `~1`: `ntfs.cas` los abre por
él). Como no son únicos, para cambiar, borrar o cambiar de nombre por uno de esos (o por
un nombre con `_` en vez de las letras que no están en la página 437) tiene que ser de
un solo archivo de la carpeta; si es de varios, no se toca ninguno (PROTEGIDO, motivo 11:
«use el nombre largo»; al crear, se hace un archivo nuevo con ese nombre tal cual). Y
ORDENES (la Consola) copia y borra con comodines por el nombre largo.

**La seguridad**: un archivo nuevo lleva el identificador de seguridad de su carpeta
(`$STANDARD_INFORMATION` de 72 octetos) si ella lo tiene; si no (las carpetas que hizo
mkntfs o ntfs-3g), un `$STANDARD_INFORMATION` de 48 y un `$SECURITY_DESCRIPTOR` propio
con «todos, todo» (el mismo que pone ntfs-3g). No se añade nada a `$Secure`.

**Las fechas**: NTFS las guarda en UTC (cientos de nanosegundos desde 1601). El reloj
del PC lleva la hora de aquí (como la FAT); al escribir se pasa a UTC y al leer se vuelve
a la de aquí, con la zona horaria del sistema y su horario de verano (las del Panel de
control: `preferencias.cas` las deja en `Fecha.zona` y `Fecha.con_verano`; la cuenta,
la de `zonas.cas`, como el resto de Hispa-Pentium; `Nombres.utc_a_local` y
`local_a_utc`). En la hora que se repite al acabar el verano se toma la de verano.

## 4. Límites

- Volúmenes de hasta 2 TB (sectores de 32 bits) y clusters de 32 bits; archivos que
  se escriben, de menos de 4 GB.
- Para escribir: clusters de hasta 64 K, registros de 1 K o de 4 K, NTFS 3.1.
- Hasta 4000 trozos por atributo, 12 registros por archivo, 16 niveles en un índice,
  4096 bloques por índice al rehacerlo.
- No se pone al día el diario de cambios (`$UsnJrnl`) ni las cuotas (como ntfs-3g): los
  programas de Windows que lo usan (el buscador) notan que falta algo y vuelven a mirar.
- Si se va la luz mientras se rehace un índice, ese índice queda roto: el volumen está
  sucio y chkdsk lo rehace con los `$FILE_NAME` de los archivos (no se pierde ninguno).

## 5. Los jueces y las pruebas

`castel/pruebas_ntfsescritura.sh` (la parte 69: `SOLO=ntfsescritura ./pruebas.sh`). Lo que
escribe Hispa-Pentium se lo damos a jueces de fuera (`nucleo32/fsprueba/juez.sh`):

- `ntfsmira.py`: un chkdsk de solo mirar, escrito aquí desde la documentación (no
  usa ntfs-3g): las correcciones de cada registro; los atributos (orden, números,
  medidas, trozos seguidos, tamaños); cada cluster de un solo dueño y marcado en
  `$Bitmap`; `$MFT:$BITMAP`; `$MFTMirr`; cada índice en orden y un árbol B de verdad
  (hojas a la misma altura, bloques usados una vez y con su bit); cada entrada con su
  `$FILE_NAME` y cada `$FILE_NAME` con su entrada; el número de nombres; la marca de
  sucio. Con `--arbol`, el CRC de cada archivo (también los comprimidos);
- ntfs-3g: `ntfsfix -n`, `ntfsresize --check` (los clusters, uno a uno) y montarlo con
  ntfs-3g y leerlo todo: tiene que ver lo mismo que ntfsmira.

Además, `fsprueba/azarntfs.py` hace órdenes al azar (crear, añadir, cortar, alargar con
hueco, borrar, cambiar de nombre, carpetas) y lo que tiene que quedar: lo que queda es
justo eso, archivo a archivo (su CRC), y sano para los jueces.

**La lista de una carpeta** (`Ntfs.entrada`) va en el orden del índice (el de Windows) y
sigue por el último nombre que dio, no por dónde estaba: así `DEL *.TXT` (que borra
mientras lista) o copiar dentro de la carpeta que se está listando no se saltan nada
aunque el índice se parta o se rehaga.

chkdsk de Windows, en el PC de Albinyana: no ha podido ser (en su WSL está apagada la
«interop», `/etc/wsl.conf`: sin `cmd.exe`; y conectar un VHD pide ser administrador). Para
cuando se pueda: `fsprueba/hazvhd.py` hace de una imagen un VHD fijo (la imagen y el pie
de 512 octetos) que Windows conecta sin más, y en el PC, en
`~/ntfs-escritura/para-chkdsk/`, hay uno escrito por Hispa-Pentium con su `LEEME.txt`
(conectarlo y `chkdsk X:` **sin /f**: solo mira).

**Los cortes de luz**: con corre32, el disco de mentira (`fsprueba/discos.cas`) deja de
escribir tras N escrituras (`corte:N`; quien escribe no se entera, como en un corte de
verdad) en mitad de crear, escribir, borrar 60 archivos y cambiar de nombre. Siempre:
el volumen queda sucio, ningún cluster cruzado, ntfsfix lo procesa y, montado con ntfs-3g,
todo lo que ya estaba cerrado sigue entero; lo que se queda a medias es de lo que se
estaba haciendo (un archivo nuevo sin su entrada: chkdsk lo devuelve a su carpeta; un
bloque de índice que no llegó: chkdsk rehace el índice con los `$FILE_NAME`). En QEMU,
apagado de golpe (`quit` del monitor) a mitad de una copia: lo mismo; ahí se ve también
un bloque de índice escrito a medias (sus correcciones de secuencia lo delatan).

Lo que no puede arreglar nadie sin diario: si se va la luz justo mientras se escribe el
registro de un archivo que ya existía (al añadirle datos, al cerrarlo), y el disco deja
ese registro a medias, chkdsk lo da por roto. Para que sea muy difícil, cada registro (1
K o 4 K) y cada bloque de índice va al disco en una sola orden si sus sectores van
seguidos (lo normal). ntfs-3g tiene el mismo límite.

## 6. Para Hispa-64

El código es Castel, y Castel tiene parte de atrás de 64 bits (`modelo núcleo64`,
`modelo linux64`): `ntfs.cas` y `ntfsesc.cas` se pueden compilar para Hispa-64 con lo
mismo que necesitan aquí, que es poco y está aparte:

- `Discos`: `leer_sectores`, `escribir_sectores`, `asentar`, `se_puede_escribir`,
  `discos[d].sectores` (en `fsprueba/discos.cas` hay uno de mentira sobre un archivo:
  el mismo servirá en Linux/musl para probar);
- `Monton`: `reservar`, `liberar`; `Fecha`: `ahora` (FAT); `Nombres`; `Mem32`/`Textos32`.

Lo que cambiaría en Hispa-64: las posiciones de 64 bits (escribir archivos de más de 4
GB: `escribe_datos` y `corta_datos` ya llevan los tamaños de 64 bits en el disco; falta
que la llamada los traiga), los nombres en UTF-8 (en vez de la 437), y lo de POSIX: los
permisos y el dueño (con `$Secure`, o con los EA de WSL como hace ntfs-3g), los enlaces
simbólicos (puntos de análisis) y los nombres que solo cambian en mayúsculas (el
espacio POSIX, 0).
