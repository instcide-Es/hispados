# Hispa-Servidor — fase 0: el núcleo, listo para hacer de servidor

Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

Hispa-Servidor es la edición servidor de Hispa-64. El plan entero (con el
«Panel Hispa» al estilo de aaPanel, la pila web y la nube) está en el plan del
02/12/2026; esto es la **fase 0**: lo que el núcleo y el sistema base necesitan
para hacer de servidor de verdad, antes de poner encima nginx, PHP o MariaDB
(eso es la fase 1).

Rama `hispa64-servidor`, sobre Hispa-64 0.16.3 (`hispa64` = 1ce77dea; empezada sobre la 0.16.2, 2c6a10de).

## 1. Cómo se arranca

Con **`servidor`** en la línea del núcleo (en el menú de GRUB de la imagen:
«Hispa-Servidor (fase 0, de pruebas)», que lleva `servidor rapido`):

- el **cortafuegos, encendido desde el primer momento**, sin nada abierto
  (lo que entra sin pedirlo se queda fuera; ni contesta);
- todos los programas que arranca el núcleo llevan
  `HISPA_EDICION=servidor` en su entorno (SEGURIDAD y SSHD cambian lo de por
  omisión: entrar por SSH, encendido y desde cualquier sitio);
- el núcleo arranca, como uid 0, el **gestor de servicios**
  (`SERVICIO --gestor`) y la **consola** (ORDENES, que siempre pide entrar:
  **sin cuentas no hay consola de uid 0**; ENTRAR pide crear antes la primera
  cuenta, de administrador, con su contraseña de 8 letras o más; sin casa en
  el disco, donde guardarla, la consola se queda cerrada);
- si la consola acaba («salir»), vuelve a salir otra vez (como el getty de
  Linux): el servidor no se apaga por salir de la consola;
- se apaga con el **botón** o con **`ADMIN SERVICIO apagar`** (o
  `reiniciar-equipo`), que escriben en `/dev/energia`;
- al apagar, el núcleo manda SIGTERM al gestor, que para los servicios **en
  orden** (los que dependen de otro, antes), y lo espera hasta 120 s (si no,
  SIGKILL); luego mata lo que quede con marca de servicio, vacía la caché y
  cierra la casa;
- si el gestor cae sin que se esté apagando, el núcleo lo vuelve a arrancar
  con `--recupera` (como mucho 5 veces en 10 minutos): para todo lo de antes
  (por las marcas) y vuelve a arrancar los servicios.

Otras palabras de la línea: `servicios=eco` (lo que dicen los servicios sale
también por la consola, con su nombre delante: para el taller y las
pruebas), `tcp=galletas` (las SYN cookies siempre: las pruebas) y
`tcp=singalletas` (sin ellas, como antes).

## 2. El gestor de servicios: SERVICIO

Como systemd o runit, pero sencillo y en español. Un solo proceso (uid 0) con
`poll()`, sin hilos.

### Las órdenes

    SERVICIO [estado]            cómo están todos (cualquiera)
    SERVICIO estado NOMBRE       cómo está uno, y por qué
    SERVICIO arranca NOMBRE      arrancarlo (y antes, lo que necesita)
    SERVICIO para NOMBRE         pararlo (y antes, lo que lo necesita)
    SERVICIO reinicia NOMBRE     pararlo y arrancarlo (también uno FALLIDO)
    SERVICIO activa NOMBRE       que arranque al encender, y arrancarlo ya
    SERVICIO desactiva NOMBRE    que no arranque al encender, y pararlo ya
    SERVICIO registro NOMBRE [N] las N últimas líneas de su registro (30)
    SERVICIO registro servicios  el registro del propio gestor
    SERVICIO lee                 volver a leer los archivos de servicio
    SERVICIO --comprueba ARCHIVO mirar un archivo de servicio
    SERVICIO apagar              apagar el equipo (los servicios, en orden)
    SERVICIO reiniciar-equipo    reiniciarlo

Todo lo que cambia algo (y ver un registro) es de administrador:
`ADMIN SERVICIO arranca web`. Un ejemplo de `SERVICIO`:

    SERVICIO      ESTADO                      AL ENCENDER DESCRIPCIÓN
    cortafuegos   hecho                       sí          El cortafuegos: lo guardado en Seguridad (...)
    hora          en marcha (2 h 13 min)      sí          La hora por la red (SNTP), con corrección suave y el reloj CMOS al día
    sshd          en marcha (2 h 13 min)      sí          Entrar por SSH (las sesiones abiertas siguen si se para)
    web           FALLIDO                     sí          Mi web de pruebas
                     [i] ha acabado con el código 1; 6 veces en 10 minutos: no se vuelve a arrancar solo

Los estados: **parado**, **esperando** (a lo que necesita, o el rato antes de
volver a arrancarlo), **en marcha**, **parando**, **hecho** (uno de «una
vez» que ha acabado bien), **acabado** (uno continuo que acabó bien y no se
vuelve a arrancar) y **FALLIDO**.

### Los archivos de servicio

Texto «clave=valor», uno por servicio, `NOMBRE.servicio` (el nombre: letras
minúsculas sin acentos, cifras, «-» y «_»). Por orden, el mismo nombre
sustituye al de antes:

1. los **de serie**, dentro del propio SERVICIO: `cortafuegos`, `hora` y
   `sshd`;
2. `/sistema/servicios/*.servicio` (lo del sistema instalado);
3. `/casa/.hispa/servicios/*.servicio` (lo del administrador).

`/casa/.hispa/servicios/activos.txt` («nombre=si|no») guarda lo de `activa`
y `desactiva` (lo escribe solo el gestor, entero y con `fsync`).

| Campo | Por omisión | Qué |
|---|---|---|
| `descripcion=` | | lo que se ve en la lista |
| `orden=` | (hace falta) | el programa y sus argumentos, sin intérprete de órdenes (las comillas agrupan); sin «/», un programa de la unidad |
| `usuario=` | `root` | `root`, un usuario del sistema (`hora`=120, `web`=130, `datos`=140, `nadie`=65534, o los de `/casa/.hispa/servicios/usuarios.txt`, «nombre:uid», 100 a 999) o una cuenta de la casa |
| `tipo=` | `continuo` | `continuo` o `una-vez` (hace algo y acaba: «hecho» si acaba con 0) |
| `necesita=` | | otros servicios, separados por comas: arranca después de ellos y se para antes; si uno falla, se queda esperando y lo dice |
| `reinicio=` | `si-falla` | `si-falla` (código que no es 0, o una señal), `siempre` o `nunca` |
| `espera=` | 1 | segundos antes de volverlo a arrancar; se dobla cada vez seguida... |
| `espera_max=` | 60 | ...hasta esto. Si ha durado un minuto en marcha, vuelve a empezar |
| `intentos=` | 5 | más de tantos arranques en 10 minutos: **FALLIDO** (0: sin límite) |
| `parada=` | 10 | segundos entre SIGTERM y SIGKILL al pararlo |
| `matar=` | `grupo` | `grupo`: al pararlo o al acabar, todos sus procesos; `proceso`: solo el principal (SSHD: las sesiones abiertas siguen) |
| `carpeta=` | `/` | dónde corre (y su HOME) |
| `entorno=` | | `CLAVE=VALOR` (hasta 8 líneas) |
| `registro_max=` | 512 | KB de su registro antes de rotarlo |
| `arranque=` | `si` | arrancar al encender |

Un ejemplo, `/casa/.hispa/servicios/web.servicio`:

    descripcion=Mi web de pruebas
    orden=/casa/web/SERVIDOR --puerto 8080
    usuario=web
    necesita=cortafuegos
    reinicio=siempre
    espera=2
    espera_max=120

(y abrir su puerto: `ADMIN SEGURIDAD pon cf_abrir=8080/tcp:todos`).

### Cómo arranca cada servicio

`fork`; en el hijo: las señales como al principio, `setsid`, `umask 022`, la
**marca del servicio** del núcleo (abajo), la entrada de `/dev/null`, la
salida y los errores a una tubería del gestor, todo lo demás cerrado; si no es
root, `setgroups(0)`, `setresgid` y `setresuid` al usuario, y se comprueba
que **no puede volver a uid 0** (si pudiera, no se arranca);
`PR_SET_NO_NEW_PRIVS`; la carpeta; un entorno limpio (`PATH=/`, `HOME`, `TZ`,
`HISPA_EDICION`, `HISPA_SERVICIO=nombre`, `USER`, `LOGNAME` y lo de
`entorno=`), y `execve`. Un servicio corre en primer plano (no se «demoniza»).

### Las marcas de servicio (como un cgroup, en sencillo)

Un grupo de procesos no basta para parar un servicio: un proceso puede hacer
`setsid` y escaparse. Por eso el núcleo tiene **la llamada 640**
(`hispa_servicio`, solo uid 0): el gestor le pone a cada servicio su marca
antes de bajar de usuario; se hereda al bifurcar y al ejecutar, y el proceso
no se la puede quitar. Con ella, el gestor para **todos** los procesos de un
servicio (también los escapados), sabe cuántos quedan, y en `--recupera` (o
el núcleo al apagar) para todo lo que lleve marca, sin fiarse de ningún
archivo de pid. En Linux (las pruebas del anfitrión) no hay llamada 640 y se
usan los grupos de procesos.

### El registro

Cada línea que escribe un servicio, con la fecha y la hora delante, en
`/casa/.hispa/registro/NOMBRE.log` (sin casa, en `/tmp/.hispa-servicios/
registro`; solo uid 0 lo lee). Al llegar a `registro_max`, se rota:
`NOMBRE.log.1` a `.3`. Las líneas de más de 1000 octetos se parten; de cada
servicio se leen como mucho 64 KB por vuelta (uno que escribe sin parar no
deja sin turno a los demás). El del gestor, `servicios.log` (1 MB y rotado).

### El control

Dos sockets de Unix: `/casa/.hispa/servicios/control` (solo uid 0 llega: todas
las órdenes) y `/tmp/.hispa-servicios/estado` (para que cualquiera pueda
mirar; solo `estado`). En /tmp cualquiera podría quitarlo y poner otro: la
orden SERVICIO comprueba con `SO_PEERCRED` que el que contesta es uid 0, y el
gestor mira con `SO_PEERCRED` quién pide cada cosa. Una orden por conexión,
como mucho 8 a la vez, 5 s para acabar, sin bloquear al gestor.

## 3. La hora por la red: HORAD (el servicio «hora»)

    HORAD --servicio     el servicio
    HORAD --una -n       una consulta, sin tocar la hora (cualquiera)
    HORAD                lo configurado

`/casa/.hispa/hora.txt`: `servidores=es.pool.ntp.org` (por omisión; hasta 6,
separados por comas), `puerto=123`, `sondeo_min=64`, `sondeo_max=1024`.

- **SNTP** (RFC 4330) con lo que se mira en cada respuesta: la marca de
  transmisión que se manda es al azar y tiene que volver como «origen»; de esa
  IP y de su puerto; modo 4, versión 3 o 4, estrato de 1 a 15, sin «sin
  sincronizar» ni KoD. 4 consultas por dirección (la de menor ida y vuelta) y,
  entre servidores, la mediana.
- **Separación de privilegios**: un hijo baja a `hora` (uid 120) y es el único
  que habla con la red; al padre (uid 0) solo le manda una línea por ronda,
  que el padre mira que tenga sentido.
- **Corrección suave**: hasta 0,5 s, con `adjtime` (el núcleo corrige 5 µs
  cada 10 ms: 500 ppm, como Linux y los BSD; la hora nunca salta). Más de
  0,5 s: de golpe, pero **solo si lo dicen dos rondas seguidas** (al
  arrancar, la segunda a los 10 s): una respuesta falsa sola no mueve el
  reloj.
- El sondeo, de 64 s, se dobla hasta 1024 s mientras se vaya menos de 50 ms.
- **El reloj CMOS, al día**: el núcleo lo escribe al poner la hora de golpe y
  al acabar cada corrección suave.

En el núcleo: **adjtimex** (159) y **clock_adjtime** (305) con
`ADJ_OFFSET_SINGLESHOT` (solo uid 0; sustituye a la anterior y devuelve lo
que quedaba) y `ADJ_OFFSET_SS_READ`; el hilo «desliz» la aplica.

## 4. El cortafuegos de serie, los vetos y las SYN cookies

- **Encendido de serie** en la edición servidor: el núcleo lo enciende al
  arrancar; el servicio `cortafuegos` (`SEGURIDAD --cortafuegos`) pone lo
  guardado en `/casa/.hispa/seguridad.txt` desde cero (borra y pone: si se ha
  quitado un puerto, queda cerrado). Por omisión en la edición servidor: solo
  entra **SSH (22/tcp, desde cualquier sitio)**, el ping sí. Lo demás, lo que
  abra el administrador: `ADMIN SEGURIDAD pon cf_abrir=80/tcp:todos,443/tcp:todos`
  (se guarda y se aplica ya). Las respuestas de lo que sale (DNS, NTP) entran
  solas (el cortafuegos tiene estado).
- **Los vetos (como fail2ban)**, en el núcleo: `veta=IP:SEGUNDOS` (IPv4 o IPv6;
  hasta 7 días), `perdona=IP`, `perdona=todos` en `/dev/cortafuegos` (solo uid
  0). Lo vetado no pasa en nada; caducan solos; hasta 256 (lleno: se sustituye
  el que antes caduca); nunca lo de «lo». `SEGURIDAD cortafuegos` enseña
  `vetos=` y las vetadas.
- **SSHD veta solo**: las conexiones que acaban sin entrar (llave o
  contraseña que no valen, o el tiempo) cuentan por IP; con **5 en 10
  minutos**, la IP queda vetada 10 minutos, y cada vez que vuelve a pasar, el
  doble (hasta 24 h; la reincidencia se olvida tras un día sin fallos).
  `SSHD --veta N/S` o `sshd_veta=N/S` en seguridad.txt; `--veta no`, sin
  vetos. Siguen los límites de antes: 4 conexiones a la vez, 10 por minuto
  desde la misma IP, 2 minutos para entrar, y la espera tras una contraseña
  mala.
- **SYN cookies**: con la cola de la escucha llena o con 32 conexiones a
  medio abrir en todo el sistema, el SYN+ACK no gasta memoria: su número de
  secuencia es una galleta, `(t mod 32) << 27 | índice de la MSS << 24 |
  SipHash-2-4(clave al azar, las IP, los puertos, t, el ISN del otro) mod
  2^24`, con `t` = segundos / 64. Su ACK se comprueba con `t` y `t-1` (64 a
  128 s de vida) y la conexión se hace ya establecida (sin la escala de la
  ventana ni SACK, que no caben en la galleta). `SEGURIDAD cortafuegos`
  enseña `galletas=enviadas,buenas,malas`.

## 5. El sistema de archivos

No hacía falta nada nuevo: **la casa ya tiene diario** (Hispa-64, sección 27
de HISPA-64.md: FAT32 con el diario en sus sectores reservados, repetido al
montar si se cortó la luz, y la comprobación tipo fsck.fat si no se apagó
bien), y el sistema (la unidad, /sistema) es de solo leer o se cambia solo con
ACTUALIZAR (dos copias que se prueban). Lo de Hispa-Servidor que se escribe
(activos.txt, los pid) va con «escribir aparte y renombrar» y `fsync`; los
registros, con O_APPEND. Al apagar, el núcleo no cierra la casa hasta que han
acabado los servicios (o los ha matado).

## 6. SSH poscuántico

El transporte de SSH (`castel/nucleo32/ssh/ssh.c`, el de Pentium) lleva ahora,
con `SSH_MLKEM` (lo pone `hazssh.sh` en Hispa-64), el intercambio híbrido
**`mlkem768x25519-sha256`** (el de OpenSSH 9.9 en adelante; OpenSSH 10 lo
usa por omisión), el primero que se ofrece; `curve25519-sha256`, detrás (para
los OpenSSH de antes). ML-KEM-768 (`mlkem768.c`) está escrito desde FIPS 203,
con su Keccak; sin ramas que dependan de lo secreto, con la comprobación de la
clave pública (todos los coeficientes < q) y el rechazo implícito. Probado
contra OpenSSH 10.2 en las dos direcciones (SSHD de Hispa-64 con el ssh de
OpenSSH, y el SSH de Hispa-64 con un sshd de OpenSSH que solo deja ese
intercambio). En Hispa-Pentium (sin `SSH_MLKEM`), como antes.

Lo que queda de lo poscuántico (fase 1): TLS 1.2/1.3 con X25519+ML-KEM-768
por omisión (BearSSL no lo trae) y la doble firma de las actualizaciones
(Ed25519 + ML-DSA, válida solo con las dos).

## 7. Las pruebas

- **`programas/servidor/pruebas/pruebas_servidor.sh T`** (en la batería,
  `pruebas.sh`, tras la seguridad): el gestor en el anfitrión (dependencias,
  esperas, FALLIDO, órdenes, registro rotado, `lee`, activa, socket de mirar,
  parada en orden, `--comprueba`), ML-KEM y el SSH de Hispa-64 contra OpenSSH
  con solo `mlkem768x25519-sha256`, y Hispa-64 en QEMU con `servidor` y la
  casa en un NVMe (todo con SYN cookies): los servicios de serie y de la casa,
  sus usuarios, el cortafuegos de serie y abrir un puerto, la hora contra un
  SNTP del anfitrión (+30 s: dos rondas y de golpe) y `adjtime` (500 ppm),
  SERVICIO por SSH, SSHD con el ssh de OpenSSH poscuántico, el gestor
  matado (`--recupera`), los vetos de SSHD y `SERVICIO apagar`.
- **`aguante/servidor.py T SALIDA --horas H`**: el aguante (abajo).

## 8. El aguante

`aguante/servidor.py` deja el servidor horas (o días) en QEMU con uso de
servidor desde el anfitrión: algo por SSH cada pocos segundos, un eco de 100
KB por un puerto abierto, un servicio que se cae cada 3 minutos, `reinicia`
cada 10, una entrada con una llave mala cada 5, y la hora por un SNTP del
anfitrión. El núcleo dice su estado cada minuto (`estado=60`); al final, la
recta por hora de la memoria (sin la caché), el montón del núcleo, los
procesos, los hilos, los descriptores, los sockets, las tuberías, las pilas y
las tablas de páginas, y la memoria y los descriptores del gestor, de SSHD y
de HORAD; con su límite (lo de aguante.py), y **una alarma si algo crece sin
parar**. También lo que se va la hora de la del anfitrión, los fallos de SSH
y que al final el gestor acabe con 0 y la casa se cierre bien.

    python3 -I castel/nucleo64/aguante/servidor.py T /tmp/aguante-servidor --horas 3
    python3 -I castel/nucleo64/aguante/servidor.py T /tmp/aguante-servidor --horas 168   (una semana, en el E14)

## 9. Lo que queda de la fase 0, y lo de la fase 1

Ver la sección 73 de HISPA-64.md (el estado de cada cosa, con fechas).

## La base de datos: MariaDB (fase 1, etapa 5; rama `h64srv-mariadb`)

MariaDB **12.3.4** (la LTS más nueva, con soporte hasta 06/2029; GPL-2.0) es
un **paquete aparte**, `mariadb`, con el formato de ACTUALIZAR (INFO.TXT,
`prog/...` y SUMAS.TXT): sus fuentes no están en el repositorio.

### La receta

`castel/nucleo64/paquetes/mariadb/receta.sh` (en el PC; `HILOS=10`):

1. baja MariaDB 12.3.4, PCRE2 10.49 y {fmt} 12.2.0 (lo que el CMake de
   MariaDB bajaría él solo; aquí, de lo ya bajado) y ncurses 6.5, y
   **comprueba la SHA-256 de cada uno** (en la receta);
2. ncurses estático para Hispa-64, sin base de terminfo (linux, vt100,
   xterm, xterm-256color y screen, dentro): lo pide readline del cliente;
3. MariaDB para el anfitrión, solo sus programas de hacer
   (`import_executables`: comp_err, gen_lex_hash...);
4. MariaDB para Hispa-64 con el compilador cruzado (`programas/cxx/hispa64.cmake`,
   estático): **InnoDB y Aria** (y lo que MariaDB no deja quitar: MyISAM,
   MEMORY, CSV, MRG_MyISAM; y particiones), **sin** Galera, performance_schema,
   RocksDB, Spider, CONNECT, Mroonga, ColumnStore, S3, OQGraph, plugins
   dinámicos, systemd, jemalloc, NUMA, io_uring ni libaio; TLS en el servidor
   con wolfSSL (el de dentro);
5. el paquete: `build/mariadb/mariadb-12.3.4-hispa1.H64P` (y
   `build/mariadb/paquete/prog`, para las pruebas).

El parche `parches/01-conector-sin-tls.patch`: con wolfSSL de dentro, el
conector de C (el de `MARIADB` y `MARIADB-DUMP`) pedía GnuTLS; ahora va **sin
TLS** (habla con 127.0.0.1) y hace los resúmenes (SHA-1 de
`mysql_native_password`) con wolfCrypt. Por eso el cliente de Hispa-64 solo
entra con `mysql_native_password` (y `mysql_clear_password`, `dialog`): las
cuentas, con `IDENTIFIED BY` de siempre. PHP (mysqlnd) no usa este conector.

### Lo que lleva el paquete

| En la unidad | Qué |
|---|---|
| `MARIADBD` | el servidor |
| `MARIADB` | el cliente (`-e`, `< ARCHIVO`, y con su línea de órdenes) |
| `MARIADB-DUMP` | las copias en SQL |
| `MARIADB-SERVICIO` | lo que arranca el servicio (nuestro, `mariadb-servicio.c`) |
| `MARIADB.CNF` | la configuración de Hispa |
| `MARIADB-SISTEMA.SQL` | la base del sistema (`mysql`), como mariadb-install-db, sin las tablas de la ayuda, sin `sys` y sin `test` |
| `errmsg.sys` | los mensajes (en inglés) |
| `mariadb.servicio`, `MARIADB-LICENCIA.TXT` | el servicio y las licencias (GPL-2.0 y las de lo de dentro) |

### El servicio

    descripcion=MariaDB, la base de datos (127.0.0.1:3306)
    orden=MARIADB-SERVICIO
    usuario=datos
    reinicio=si-falla
    parada=60
    limite_archivos=2048

`MARIADB-SERVICIO` (sin intérprete de órdenes, que Hispa-64 no tiene para
esto): en la carpeta del servicio, `/casa/.servicios/mariadb` (del usuario
`datos`, uid 140, 0700), crea `tmp/` y, **la primera vez** (sin
`datos/mysql`), la base del sistema: en `datos.nuevo`, con `MARIADBD
--bootstrap` y por su entrada `MARIADB-SISTEMA.SQL` y la contraseña de
`root` (24 letras al azar, de getrandom; `mysql_native_password` en
`localhost`, `127.0.0.1` y `::1`), que antes se guarda en
`/casa/.servicios/mariadb/root.cnf` (0600, `[client]`). Si todo va bien,
`datos.nuevo` pasa a `datos` (renombrar: si se corta a medias, la vez
siguiente se empieza otra vez; un `datos` sin `mysql` no se toca). Luego se
**convierte** (execve) en `MARIADBD --defaults-file=/bin/MARIADB.CNF`, en
primer plano: el gestor lo para con SIGTERM (MariaDB acaba bien,
«Shutdown complete»; 60 s antes del SIGKILL).

`MARIADB.CNF`, lo principal: todo en la carpeta del servicio (`datadir`,
`socket`, `pid-file`, `tmpdir`), **`bind-address=127.0.0.1`**, puerto 3306,
`skip-name-resolve`, **utf8mb4** (`utf8mb4_uca1400_ai_ci`),
**`lower_case_table_names=1`** (la casa es FAT32: no distingue mayúsculas en
los nombres), InnoDB de serie con **64 MB** de buffer pool y 48 MB de redo
(cabe en un QEMU de 1 GB), sin O_DIRECT, O_DSYNC, mmap del redo ni aio del
núcleo (`innodb_*_buffering=ON`, `*_write_through=OFF`,
`innodb_log_file_mmap=OFF`, `innodb_use_native_aio=0`: la caché de la casa y
fsync), `innodb_flush_log_at_trx_commit=1`, doublewrite, sin binlog, sin
`LOAD DATA LOCAL`. Los mensajes van al registro del servicio (`SERVICIO
registro mariadb`). Lo del administrador, en
`/casa/.servicios/mariadb/mariadb.cnf` (se lee al final: manda).

Para entrar, como administrador:

    ADMIN MARIADB --defaults-extra-file=/casa/.servicios/mariadb/root.cnf -h 127.0.0.1

y desde PHP, `mysqli`/PDO a `127.0.0.1:3306` con una cuenta propia
(`CREATE USER 'web'@'127.0.0.1' IDENTIFIED BY '...'`).

### Lo que le faltaba al núcleo

| Archivo | Qué |
|---|---|
| `sistema.cas` | **rt_sigtimedwait** (128, `sigtimedwait_`): sigwait, sigwaitinfo y sigtimedwait de musl (el hilo de las señales de MariaDB espera así SIGTERM y SIGHUP); **fallocate** (285): EOPNOTSUPP en archivos (FAT y exFAT no reservan sin escribir; InnoDB escribe entonces los ceros); **fadvise64** (221): nada, 0; **times** (100, `times_`: el tiempo de procesador en tics de 100 por segundo, y los tics desde el arranque); **chown**, **lchown** y **fchownat** (92, 94 y 260): como fchown, sin cambiar nada (FAT no guarda dueños; MariaDB copia el dueño de sus registros) |
| `procesos.cas` | `saca_de`, `abre_para_esperar` y `cierra_tras_esperar` (para rt_sigtimedwait: como Linux, las señales esperadas, abiertas mientras duerme, y sacadas sin entregarlas) |

Y fuera del núcleo: **mkdir de una carpeta que ya está**, dentro de una donde
el uid no puede escribir, da EACCES en Hispa-64 (Linux da EEXIST, porque mira
antes si está). MARIADB-SERVICIO mira con stat antes de mkdir; si se cambia
en `vfs64.cas`, que sea como Linux.

### La prueba

`PARTES=datos` de `programas/servidor/pruebas/pruebas_servidor.sh` (no va en
las de siempre: necesita el paquete hecho; `MARIADB_PAQ=` dice dónde, si no
es `build/mariadb/paquete/prog`). Hispa-64 con `servidor`, la casa en un
NVMe (640 MB), QEMU con 1 GB y 2 procesadores; el cliente, por SSH con
`MARIADB --defaults-extra-file=/casa/.servicios/mariadb/root.cnf -h 127.0.0.1
-e "source ARCHIVO"` (SSHD no tiene «<»):

1. MariaDB arranca con SERVICIO (usuario `datos`) y la primera vez crea la
   base del sistema: listo a los ~25 s de arrancar QEMU (con KVM);
2. una base y una tabla InnoDB con **eñes y acentos** («Íñigo Muñoz»,
   «Begoña Ibáñez», «Ñandú Güemes», «Ávila €»): se leen igual, y con `HEX()`,
   guardadas en UTF-8;
3. las variables: utf8mb4, `lower_case_table_names=1`, 127.0.0.1:3306, 64 MB;
   los motores: Aria, CSV, InnoDB, MEMORY, MRG_MyISAM y MyISAM (nada más);
4. `SERVICIO para mariadb`: SIGTERM, «Shutdown complete», sin SIGKILL;
   arrancada otra vez, los datos siguen, sin recuperación;
5. **SIGKILL a mitad de escrituras** (`MSERV mata mariadb`, con un
   procedimiento que inserta filas de una en una, cada una su transacción):
   el gestor lo vuelve a arrancar, InnoDB se recupera del redo («Starting
   crash recovery»), no se pierde **ninguna fila confirmada** (la primera
   vez: 683 contadas antes del SIGKILL, 715 después; la última, 747 y 776),
   `CHECK TABLE` bien;
6. `MARIADB-DUMP` saca la tabla con sus eñes;
7. `SERVICIO apagar`: MariaDB se para bien antes de cerrar la casa;
   `fsck.fat` de la casa, sin quejas;
8. MARIADBD no pide ninguna llamada al sistema que Hispa-64 no tenga.

### Lo que queda

- **El paquete en /sistema/paquetes/mariadb** con ACTUALIZAR (el .H64P ya
  sale de la receta; falta publicarlo en el catálogo, firmado) y que su
  `mariadb.servicio` vaya a `/sistema/servicios/` al instalarlo (ahora, en la
  prueba, se copia a `/casa/.hispa/servicios/`).
- **`limite_memoria=`**: sin poner. InnoDB reserva espacio de direcciones
  para crecer el buffer pool (`innodb_buffer_pool_size_max`, que sale
  enorme si no se dice); para ponerle un RLIMIT_AS habrá que fijar también
  `innodb_buffer_pool_size_max` y medir.
- El cliente sin TLS ni `caching_sha2_password`/`ed25519`/`parsec` (las
  cuentas, con `mysql_native_password`); PHP con mysqlnd no depende de esto.
- La prueba de aguante con MariaDB dentro (`aguante/servidor.py`).
- «failed to retrieve the MAC address» al arrancar (ioctl SIOCGIFHWADDR, para
  el server_uid): solo un aviso.

Resultado (07/12/2026, PC de Albinyana, con KVM): `pruebas_servidor.sh T
"anfitrion qemu datos"`, **49 bien, 0 mal** (las 39 de antes y las 10 de
MariaDB).

    castel/nucleo64/paquetes/mariadb/receta.sh                       (el paquete; ~15 min con HILOS=10)
    bash castel/nucleo64/programas/servidor/pruebas/pruebas_servidor.sh T datos
