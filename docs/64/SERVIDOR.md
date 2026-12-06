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
| `limite_memoria=` | | [fase 1] MB de memoria (RLIMIT_AS: lo que suman sus regiones; pasarse da ENOMEM) |
| `limite_archivos=` | | [fase 1] descriptores abiertos (RLIMIT_NOFILE) |
| `limite_procesos=` | | [fase 1] procesos vivos de su usuario (RLIMIT_NPROC: fork da EAGAIN) |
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

## 10. Fase 1 (07/12/2026): usuarios de servicio, SSHD separado, TLS poscuántico, doble firma y la pila

Lo que se ha hecho en la fase 1, por etapas (rama `hispa64-servidor`).

### 10.1 Los usuarios de servicio, con su carpeta propia

Cada servicio que no es de root tiene **su carpeta propia**,
`/casa/.servicios/NOMBRE` (sin casa en el disco, `/tmp/.hispa-servicios/
carpetas/NOMBRE`). La crea el gestor al leer los servicios y le dice al
núcleo que es de su uid (la llamada 640, op 4, solo uid 0). Es su `HOME`, su
`TMPDIR` (`…/tmp`), está en `HISPA_CARPETA`, y es donde corre (salvo
`carpeta=`).

El núcleo decide el dueño por la ruta (FAT no guarda dueños), como con
`/casa/NOMBRE` de una cuenta:

- la carpeta y lo de dentro son **de su uid**: stat dice ese uid y 0700 (las
  carpetas) o 0600 (los archivos); los demás (que no sean uid 0) ni la abren
  ni la listan; el dueño no la borra ni la cambia de nombre;
- **un uid de servicio** (100 a 999, y `nadie`, 65534) **solo escribe en las
  carpetas de su uid** (dos servicios del mismo usuario se ven, p. ej. nginx
  y PHP-FPM con `web`) **y en `/dev`** (`/dev/null`...): ni en `/tmp`, ni en
  la casa, ni en `/sistema`, ni en otro disco. Leer lo del sistema, sí;
- un nombre con «~» debajo de `/casa/.servicios` (un alias 8.3 de FAT que
  llevaría a la carpeta de otro), negado a todos menos uid 0.

Los usuarios del sistema: `hora`=120, `web`=130, `datos`=140, `nadie`=65534,
`sshd`=110 (el hijo de la red de SSHD) y los de
`/casa/.hispa/servicios/usuarios.txt` («nombre:uid», 100 a 999). Los
sockets entre servicios de distinto usuario, por TCP en 127.0.0.1 (un socket
de Unix solo puede ir en la carpeta de su uid).

### 10.2 Los límites por servicio

`limite_memoria=MB`, `limite_archivos=N` y `limite_procesos=N`: el gestor los
pone con `setrlimit` (lo de ahora y lo más) **antes de bajar de usuario**: el
servicio ya no los puede subir. En el núcleo, nuevos: **RLIMIT_AS** (lo que
suman las regiones del proceso; `mmap`, `brk` y `mremap` dan ENOMEM al
pasarse) y **RLIMIT_NPROC** (los procesos vivos del uid real; `fork` da
EAGAIN; uid 0, sin tope); se heredan al bifurcar y al ejecutar. RLIMIT_NOFILE
ya estaba.

### 10.3 La cuota de todos los registros

Cada registro tiene su tope (`registro_max=`); todos juntos, como mucho
`registros_max_mb=` (en `/casa/.hispa/servicios/servicios.txt`; 64 MB por
omisión): el gestor lo mira al arrancar y cada minuto y, si se pasa, borra
los rotados (`NOMBRE.log.N`) más viejos y lo apunta en `servicios.log`.

### 10.4 SSHD con separación de privilegios, e IPv6

Como OpenSSH: por cada conexión,

- un **monitor** (uid 0), que tiene la llave del equipo y lee la base de las
  cuentas, y
- un **hijo de la red** que baja a `sshd` (uid 110; sin grupos;
  `PR_SET_NO_NEW_PRIVS`; como uid de servicio, el núcleo no le deja escribir
  nada) y es **el único que habla con la otra punta**: el saludo, el
  intercambio de claves (también el poscuántico) y la entrada.

El hijo le pregunta al monitor, por un `socketpair` con mensajes pequeños
(largo, tipo y lo suyo; el monitor mira cada largo):

- `F`: **firmar el resumen** del intercambio con la llave del equipo (el
  hijo no la tiene; `ssh.c` llama a `firma_fuera`). El primer resumen que
  firma el monitor es, para él, el identificador de la sesión;
- `P`: ¿vale esta llave para este usuario?;
- `K`: la llave y su firma: **el monitor rehace lo firmado con SU
  identificador de la sesión** (no con lo que diga el hijo) y la comprueba;
- `C`: una contraseña (Argon2id; la espera tras una mala y el «fuera» a la
  tercera, del monitor);
- `S`: ha entrado: el estado del transporte (las claves de la sesión, los
  números de secuencia, lo ya leído), sin nada del equipo.

Al entrar, el monitor abre la sesión en un proceso que **ya es del usuario**
(sus grupos, `setresgid`, `setresuid`); si el cliente vuelve a intercambiar
claves, la sesión también le pide la firma (como mucho una por minuto). Sin
ser uid 0 (las pruebas en el anfitrión sin root), sin separar; y con
`HISPA_SSHD_SIN_SEPARAR=1`, también (para comparar).

**IPv6**: SSHD escucha con un socket `AF_INET6` sin `IPV6_V6ONLY` (IPv6 e
IPv4 a la vez; si no hay IPv6, solo IPv4; `HISPA_SSHD_SOLO_IPV4=1`, solo
IPv4). Los vetos y el tope por minuto, por dirección de 16 octetos (las IPv4,
como `::ffff:a.b.c.d`); el veto al cortafuegos, con el texto IPv6.

Lo que queda: **chroot** del hijo de la red (el núcleo de Hispa-64 no tiene
`chroot`: el hijo puede leer lo que lee cualquiera, aunque no escribir).

### 10.5 Las pruebas de la fase 1

En `pruebas_servidor.sh` (en el PC de Albinyana, 07/12/2026): **40 de 40**
(el anfitrión 13, con la cuota de los registros; lo poscuántico 3; QEMU 24,
con la prueba de «apagar» arreglada: las líneas del puerto serie se mezclaban): la carpeta propia (escribe
en ella y en su TMPDIR; en /tmp, la casa, la carpeta de otro servicio o un alias
8.3, EACCES; ni leer la de otro; stat: uid 130 y 0700), los límites (mmap
de más de 64 MB, ENOMEM; 40 descriptores; 4 hijos y EAGAIN), SSHD separado
(el hijo de la red, uid 110/110) y por IPv6 ([::1]:22). Y
`seguridad/pruebas/ssh.sh` como root en el PC (SSHD separado con cuentas):
15 de 15 (llave, contraseña con ñ y €, contraseña mala con su espera, pty y
tuberías, SSH contra SSHD).

### 10.6 Dónde va la fase 1 (por si se corta el trabajo)

| Etapa | Estado | Dónde |
|---|---|---|
| 1. Usuarios de servicio, carpetas, límites, cuota | **hecha** | `hispa64-servidor` 8b8f3bb6, fd07ed1f |
| 2. SSHD separado e IPv6 | **hecha** | `hispa64-servidor` 5014992f |
| 3. TLS 1.3 poscuántico (X25519MLKEM768) | en marcha | rama `h64srv-tls13` |
| 4. Doble firma Ed25519 + ML-DSA-65 | en marcha | rama `h64srv-mldsa` |
| 5. La pila: nginx + OpenSSL 3.5, PHP-FPM, acme.sh | en marcha | rama `h64srv-pila` |
| 5. La pila: MariaDB | en marcha | rama `h64srv-mariadb` |
| Fase 2: el Panel Hispa | en marcha | rama `h64srv-panel` |

Cada rama sale de `hispa64-servidor` y se fusiona en ella al acabar.
