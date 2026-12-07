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
| 1. Usuarios de servicio, carpetas, límites, cuota | **hecha** | 8b8f3bb6, fd07ed1f (apartados 10.1-10.3) |
| 2. SSHD separado e IPv6 | **hecha** | 5014992f (10.4) |
| 3. TLS 1.3 poscuántico (X25519MLKEM768) | **hecha** | rama `h64srv-tls13`, fusionada (apartado 12) |
| 4. Doble firma Ed25519 + ML-DSA-65 | **hecha** (falta la clave de verdad: decide Carlos) | rama `h64srv-mldsa`, fusionada (apartado 11) |
| 5. La pila: nginx + OpenSSL 3.5, PHP-FPM, acme.sh | **hecha** | rama `h64srv-pila`, fusionada (apartado 14) |
| 5. La pila: MariaDB 12.3 | **hecha** | rama `h64srv-mariadb`, fusionada (apartado 13) |
| Fase 2: el Panel Hispa | en marcha | rama `h64srv-panel` |

**La fase 1, entera y junta** (07/12/2026, en el PC de Albinyana, KVM; el núcleo
con los cambios de todas las etapas): `pruebas_servidor.sh T "anfitrion pq
firma qemu tls datos pila"` → **106 bien, 0 mal**. Con la prueba nueva de la
pila con MariaDB en la misma máquina: **PHP habla con MariaDB** por
127.0.0.1:3306 («mysqli: 1+1=2 (12.3.4-MariaDB)», «PDO: 1+1=2»); y esta vez
las 150 conexiones a la vez, todas (la que se perdía a veces, apartado 14,
sigue apuntada como pendiente hasta verlo varias vueltas seguidas).

**Con el Panel fusionado** (07/12/2026, todas las partes: anfitrion pq firma
qemu tls datos pila panel): **214 bien, 1 mal**; el mal, otra vez «150 a la
vez: 149 bien, 1 TimeoutError» (sin galletas): un fallo del TCP del núcleo con
muchas conexiones a la vez, que se investiga aparte (rama `h64srv-tcp150`).

Cada rama sale de `hispa64-servidor` y se fusiona en ella al acabar.

## 11. La doble firma de las actualizaciones (Ed25519 + ML-DSA-65) (fase 1, etapa 4)

*(Fase 1, etapa 4; rama `h64srv-mldsa`.)* El catálogo de las actualizaciones
de Hispa-64 (`CATALOGO.TXT`, el que lee ACTUALIZAR) va ahora firmado **dos
veces**, y ACTUALIZAR **solo lo usa si las dos firmas son buenas**: Ed25519
(la de siempre, la de la familia) y **ML-DSA-65** (FIPS 204, agosto de 2024:
la firma poscuántica de la norma). Para colar un catálogo falso habría que
romper las dos; un ordenador cuántico grande rompería Ed25519, pero no
ML-DSA.

**ML-DSA-65** (`castel/nucleo32/ssh/mldsa65.c` y `.h`, junto a ML-KEM-768):
escrito desde la norma (KeyGen, Sign y Verify, y las internas, algoritmos 1
a 8 y 14 a 42), ML-DSA puro (no HashML-DSA), con contexto (vacío para el
catálogo), la firma «hedged» por omisión (con 32 octetos del azar) y la
determinista. Los coeficientes siempre en [0, q) con correcciones por
máscara y la reducción de Montgomery; Decompose, Power2Round, MakeHint, la
norma infinito y el cambio de sitio de SampleInBall, sin ramas ni accesos
que dependan de lo secreto; las comprobaciones de cada vuelta de la firma se
hacen todas (no se ve cuál rechaza); lo secreto de la pila, borrado. Â no se
guarda (cada A[r][s] se saca de ρ cuando hace falta): la comprobación usa
unos 12 KB de pila. El **Keccak** es el de ML-KEM-768, sacado a
`castel/nucleo32/ssh/keccak.h` (solo cabecera, `static inline`) para los dos:
`mlkem768.c` lo incluye y ya no lleva su copia (nada más cambia en ML-KEM).
Compila sin avisos con gcc y con musl (`-Wall -Wextra`).

**Probado con los vectores oficiales de NIST** (ACVP,
`usnistgov/ACVP-Server`, los de ML-DSA-65 puro, todos: 25 keyGen, 90 sigGen
—deterministas y «hedged», con la interfaz de fuera, la de dentro y μ ya
hecho— y 45 sigVer), en `castel/nucleo32/ssh/pruebas/mldsa65/acvp.txt.gz`
(1,6 MB; de dónde salen, en su LEEME.TXT), con `kat.c`: **172 de 172 bien**
(los 160 de NIST y 12 propios: SHAKE de nada, la autoprueba —las constantes,
la NTT contra el producto a mano, Decompose y Power2Round con los 8.380.417
valores—, la «hedged» da firmas distintas y buenas, la determinista la
misma, el contexto de 255 y 256 octetos, 27 bits cambiados en la firma y uno
en la clave). También con `-fsanitize=address,undefined`.

**CATALOGO.FIR** trae dos líneas: `ed25519 <128 cifras>` (primero) y
`mldsa65 <6618 cifras>`. `programas/instalar/firmacat.c` (lo usa ACTUALIZAR;
las pruebas lo usan tal cual) exige las dos: si falta una, una está mal
hecha, o una no es buena, no vale nada, y dice cuál en
español («La firma del catálogo no es buena (la poscuántica, ML-DSA-65): o no
es de la familia, o el catálogo se ha cambiado por el camino. No se usa nada
de él.»; en el registro, `ACTUALIZAR: MAL: la firma del catálogo no es buena
(ML-DSA-65)`). De cada algoritmo puede haber hasta 3 líneas y vale la que
case con la clave de dentro: así, el día que haya que **cambiar de clave**,
el catálogo va firmado con la vieja y con la nueva y lo aceptan los equipos
de las dos (más de 3, o una cortada: mal hecho). Las líneas de otro
algoritmo no cuentan (para uno que venga después). La Ed25519 va primero porque **el ACTUALIZAR de antes solo mira la
primera línea**: los equipos que ya tienen Hispa-64 siguen actualizando con
el CATALOGO.FIR nuevo (probado).

**Las claves.** Las públicas, dentro de ACTUALIZAR: la Ed25519 de
`castel/nucleo32/clave.cas` (como antes) y la ML-DSA-65 de
`castel/nucleo64/firma/clave_mldsa65.h` (su huella: las 16 primeras cifras
de la SHA3-256 de la pública). La privada ML-DSA-65 es su semilla ξ (32
octetos: «ML-DSA-65 » y 64 cifras; cabe en un papel). **La clave ML-DSA-65
de verdad no existe todavía (la crea Carlos)**: `clave_mldsa65.h` está
vacía; ese ACTUALIZAR no acepta ningún catálogo (lo dice) e `imagen.sh` no
hace la imagen del usuario sin ella (con `CLAVE_PQ_PENDIENTE=1`, sí, para
probar: lo ponen `aguante/aguante.sh` y `programas/nvidia/hazmemoria.sh`).
Cómo se crea (en un equipo sin red), cómo se guarda fuera de línea, qué se
cambia (solo `clave_mldsa65.h`, con `FIRMAPQ cabecera`) y cómo se firma al
publicar: `castel/nucleo64/firma/LEEME.TXT`, apartado 8. Para las pruebas,
`catalogo64.py clave PRIVADA` hace un par de prueba (Ed25519 y
PRIVADA.mldsa65) y `hazinstalar.sh` con `CLAVE_PRUEBA=` y `CLAVE_PRUEBA_PQ=`
(las dos o ninguna) hace el ACTUALIZAR de prueba, en su objeto aparte.

**Las herramientas.** `castel/nucleo64/firma/firmapq.c` (**FIRMAPQ**, en el
anfitrión): `clave`, `publica`, `huella`, `cabecera`, `firma` (la «hedged»;
`--determinista`; comprueba la firma antes de darla) y `comprueba`.
`catalogo64.py` la compila sola (`build/firmapq/FIRMAPQ`, o la de la
variable `FIRMAPQ`) y la usa: `firma CARPETA PRIVADA [PRIVADA_PQ]` firma con
las dos (y las comprueba antes de dejar CATALOGO.FIR); `comprueba CARPETA
PUBLICA [PUBLICA_PQ]` dice cuál falla; `publicapq PRIVADA`, la pública
ML-DSA-65.

**La transición** (cómo, sin romper a nadie): (1) Carlos crea la clave y su
pública entra en `clave_mldsa65.h`; (2) se publica una versión con ese
ACTUALIZAR en un catálogo ya firmado con las dos (los equipos de antes lo
aceptan por la Ed25519 y se actualizan); (3) desde ahí, siempre las dos.
**Pregunta para Carlos**: ¿crea ya la clave (y se firma en un equipo sin red
o en el VPS, como la Ed25519 de ahora)? Mientras no exista, ¿(A) lo de ahora
(no sale ninguna imagen del usuario nueva) o (B) un modo de transición (el
ACTUALIZAR sin clave ML-DSA-65 acepta solo la Ed25519, diciéndolo, hasta la
versión que la traiga)?

**El Escudo** (`programas/seguridad/escudo/actualiza.c`) también comprueba
un catálogo con la clave Ed25519 de la familia, pero es **el de Hispa-Pentium**
(`actualiza.hispados.es/pentium/`, las firmas de ClamAV en paquetes .HPQ), el
mismo que lee PAQUETES de Pentium (en Castel). No se ha tocado: su lector
mira el principio de CATALOGO.FIR (`ed25519 ` y 128 cifras), así que seguiría
valiendo con un CATALOGO.FIR de dos líneas; la doble firma allí pediría
ML-DSA-65 también en Castel (PAQUETES de Pentium): queda para después.

**Las pruebas.** `pruebas_servidor.sh T firma` (en el anfitrión; está en
las de siempre): los vectores (172 de 172), sin avisos con musl, FIRMAPQ y
catalogo64.py firman con las dos, y firmacat.c: las dos buenas, sí; sin la
ML-DSA-65, sin la Ed25519, un bit cambiado en cada una, el catálogo cambiado,
4 líneas ML-DSA-65 o una cortada, otra clave ML-DSA-65 y sin clave, no; dos
ML-DSA-65 (de otra clave y la buena: el cambio de clave), sí; una línea de
otro algoritmo, no cuenta; el aviso en español; y el ACTUALIZAR de antes con el
CATALOGO.FIR nuevo, sí (**18 bien y 0 mal** con la parte `pq`, en el PC, con musl). En la batería
(`pruebas.sh`, etapa 12), ACTUALIZAR en el Hispa-64 instalado en QEMU, con
servidor.py: solo con la Ed25519, con la ML-DSA-65 mala y con la Ed25519
mala, rechazado sin bajar nada; con las dos buenas, como antes (y AC-1: la
pública ML-DSA-65 de prueba va solo en el ACTUALIZAR de prueba). La batería
entera no se ha pasado (06/12); lo mismo de la etapa 12, aparte en el PC
(INSTALAR por multiboot en un NVMe, lo instalado arranca por UEFI, ACTUALIZAR
del sistema contra servidor.py): sin la ML-DSA-65, ML-DSA-65 mala, Ed25519
mala y el catálogo cambiado, rechazados sin bajar nada; con las dos buenas,
la lista y el paquete `hola` instalado: **2 bien y 0 mal**.

**DeepSeek de abogado del diablo** (el código de `mldsa65.c` y el diseño;
`/root/.claude/jobs/h64srv/mldsa-ds/`). Hecho caso: **el cambio de clave**
(hasta 3 líneas de cada algoritmo; antes, una repetida se rechazaba y no se
podía firmar con la vieja y la nueva a la vez) y lo de **guardar las dos
privadas por separado** (LEEME.TXT). No, y por qué: que el número de vueltas
de la firma y el muestreo de s1/s2 (RejBoundedPoly) dependan de lo secreto
es lo que la norma deja ver (lo descartado no dice nada de la clave; todas
las implementaciones de referencia lo hacen igual); `>>` de negativos es
«definido por la implementación» y gcc (gnu11, el único compilador de
Hispa) lo define aritmético; `prepara()` sin cerrojo: ACTUALIZAR y FIRMAPQ
tienen un solo hilo (escriben los mismos valores; si un día se usa con
hilos, llamar antes a `mldsa65_autoprueba()` o poner `pthread_once`); un
`#error` con la cabecera vacía rompería las pruebas y la batería (lo
para `imagen.sh`, que es lo que llega al usuario); el contexto ML-DSA no
vacío («hispa64-catalogo-v1») sería mejor separación de dominios, pero el
encargo pide contexto vacío y la clave será solo para el catálogo (otra
**pregunta para Carlos**: si la clave ML-DSA-65 fuera a firmar otras cosas,
poner contexto antes de crearla). Lo que dice y es verdad pero ya se sabe:
**mientras dure la transición, los equipos de antes solo están protegidos
por Ed25519** (el primer ACTUALIZAR con ML-DSA-65 les llega firmado solo con
lo que comprueban); el límite de tamaño de CATALOGO.TXT y el contador de la
serie son de ACTUALIZAR, no de la firma (sin tocar).

### 11.x Decidido el 07/12/2026

- **El contexto** de las firmas ML-DSA-65 del catálogo es
  **«hispa64-catalogo-v1»** (`MLDSA65_CTX_CATALOGO` en `mldsa65.h`):
  separación de dominios; una firma de la misma clave sin él no vale (la
  prueba «firma» lo comprueba). Lo de «contexto vacío» de arriba queda
  sustituido por esto.
- **Sin modo de transición** (la opción A): mientras la familia no tenga su
  clave ML-DSA-65, no hay imagen del usuario. Las de prueba, con
  `CLAVE_PQ_PENDIENTE=1`: aviso grande y `SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT` en
  la salida.
- **La clave de verdad**: la crea Carlos (firma/LEEME.TXT, apartado 8).

## 12. TLS 1.3 poscuántico (X25519MLKEM768) (fase 1, etapa 3)

*(Fase 1, etapa 3; rama `h64srv-tls13`.)* El TLS de Hispa-64 era BearSSL
0.6, que solo llega a TLS 1.2; el intercambio híbrido poscuántico solo existe
en TLS 1.3. Ahora Hispa-64 tiene **su propio TLS 1.3**, escrito desde la RFC
8446 (sin copiar ninguna implementación), en
`castel/nucleo64/programas/seguridad/tls13/` (GPL-2.0 o posterior):

- `tls13.c` — el protocolo: el registro, el saludo del cliente y del
  servidor, el programa de claves, KeyUpdate y las alertas. Y el servidor de
  TLS 1.2 para los clientes viejos (abajo).
- `tls13_cripto.c` — lo que no trae BearSSL 0.6: HKDF (RFC 5869) y
  HKDF-Expand-Label, el PRF de TLS 1.2, la comprobación de RSASSA-PSS (RFC
  8017, con MGF1) y la firma ECDSA de r‖s a DER.
- `tls13_pem.c` — leer PEM: las autoridades, la cadena y la clave EC.
- `mtls.c` — **MTLS**, la prueba: servidor (eco, y HTTP si llega `GET `) y
  cliente (eco grande, mandar, recibir, `GET /`, KeyUpdate).
- `haztls13.sh` — lo construye con musl (lo llama `hazseguridad.sh`):
  `build/tls13-obj/libtls13.a`, `libbearssl13.a` y `MTLS`.

Debajo: las primitivas de BearSSL (AES-GCM con AES-NI y PCLMUL si hay,
ChaCha20-Poly1305, SHA-256/384/512, HMAC, X25519, P-256, ECDSA, RSA y X.509
con `br_x509_minimal`) y **ML-KEM-768 de Hispa** (`castel/nucleo32/ssh/
mlkem768.c`, FIPS 203, el mismo del SSH). De BearSSL hace falta además
`x509/skey_decoder.c` (en `terceros/bearssl/src64t/`, sin cambiar; MIT).

**Qué sabe.**
- Grupos: **X25519MLKEM768** (0x11EC; el primero y el de por omisión),
  X25519 y secp256r1. El híbrido como dice draft-ietf-tls-ecdhe-mlkem: la
  clave del cliente es la de encapsular de ML-KEM-768 (1184 octetos) y luego
  la de X25519 (32); la del servidor, el texto cifrado (1088) y luego su
  X25519 (32); el secreto, el de ML-KEM (32) y luego el de X25519 (32).
- HelloRetryRequest (con `message_hash` en el resumen y la cookie si la
  manda el servidor). El servidor **prefiere el híbrido**: si el cliente lo
  admite pero solo ha mandado la clave de X25519, le pide la del híbrido.
- Suites: TLS_AES_128_GCM_SHA256, TLS_AES_256_GCM_SHA384 y
  TLS_CHACHA20_POLY1305_SHA256. SNI, ALPN (`h2,http/1.1`...), KeyUpdate
  (y una clave nueva sola antes de 2^24 registros con AES-GCM), el modo de
  compatibilidad con los cortafuegos (legacy_session_id y ChangeCipherSpec).
- Firmas que acepta el cliente: ECDSA P-256/384/521 y RSA-PSS (rsae) con
  SHA-256/384/512 (y PKCS#1 solo en la cadena). El servidor firma con
  ECDSA P-256 (su certificado tiene que ser P-256).
- Lo que comprueba (las de la RFC): las longitudes exactas de cada clave
  (1216/1120 el híbrido, 32 X25519, 65 P-256), **la clave ML-KEM del
  cliente** (todos los coeficientes < q, FIPS 203 7.2), X25519 que da ceros,
  puntos de P-256 fuera de la curva, el aviso de rebaja (`DOWNGRD` en el
  azar del servidor), legacy_session_id devuelto, suite y grupo ofrecidos,
  sin compresión, extensiones repetidas, extensiones que no se han pedido,
  pre_shared_key la última, ALPN de la lista, los Finished y la firma de
  CertificateVerify, los mensajes que cruzan un cambio de claves, registros
  demasiado largos, datos antes de acabar el saludo, y el certificado
  (`br_x509_minimal`: la cadena, el nombre y las fechas, con la hora del
  sistema).
- Lo que no hace, a propósito: 0-RTT, PSK y reanudar (no da billetes y tira
  los que le dan), certificados de cliente (a un CertificateRequest contesta
  con un Certificate vacío). El cliente solo habla TLS 1.3.

**El servidor y TLS 1.2.** Con `tls12 = 1`, a un cliente que no sabe TLS 1.3
lo atiende el mismo `tls13.c` con TLS 1.2 (RFC 5246): solo
ECDHE_ECDSA con AES-128/256-GCM o ChaCha20-Poly1305 (RFC 5289 y 7905),
X25519 o P-256, con el secreto maestro extendido (RFC 7627), sin
renegociar (RFC 5746: `renegotiation_info` vacía y `no_renegotiation`), y
**con `DOWNGRD\1` al final de su azar** (RFC 8446, 4.1.3). TLS 1.0 y 1.1,
fuera (`protocol_version`); y TLS_FALLBACK_SCSV (RFC 7507), fuera
(`inappropriate_fallback`). *Por qué no el motor de servidor de BearSSL:*
BearSSL saca el azar del servidor de su generador por dentro, sin dejar
poner el aviso de rebaja, que TLS 1.3 obliga a poner; con ECDHE y AEAD
solamente, el TLS 1.2 propio son unas 250 líneas sobre lo mismo.

**Cómo se usa** (`tls13.h`): bloqueante, sobre un descriptor conectado (o
con `leer`/`escribir` propios):

    tls13_conf c = { 0 };
    c.nombre = "ejemplo.es"; c.anclas = anclas; c.n_anclas = n;   /* cliente */
    /* servidor: c.servidor = 1; c.cadena, c.n_cadena, c.clave (P-256); c.tls12 = 1 */
    char e[240];
    tls13 *t = tls13_abre(fd, &c, e, sizeof e);    /* NULL: e dice por qué */
    tls13_escribe(t, datos, n);  tls13_lee(t, b, sizeof b);  /* 0: close_notify */
    tls13_actualiza(t, 1);       /* KeyUpdate pidiendo el del otro */
    tls13_cierra(t);             /* close_notify; el descriptor, no */

**MTLS:**

    MTLS prueba
    MTLS servidor 4433 /casa/tls/srv.pem /casa/tls/srv.key -12 -a h2,http/1.1
    MTLS cliente ejemplo.es 443 -c autoridades.pem -H
    MTLS cliente 10.0.2.2 4433 -N prueba.hispa -c ca.pem -b 8000000 -u

**Las pruebas:** la parte `tls` de `pruebas_servidor.sh` (con OpenSSL 3.5 o
más en el anfitrión; en el PC, 3.5.5): el cliente de Hispa contra `openssl
s_server -groups X25519MLKEM768` (s_server: «Shared groups:
X25519MLKEM768»), con HRR (s_server solo X25519), con un certificado RSA
(RSA-PSS) y ChaCha20; los certificados que no valen (otro nombre, otra
autoridad); `openssl s_client -groups X25519MLKEM768` contra el servidor de
Hispa («Negotiated TLS1.3 group: X25519MLKEM768»), HRR (s_client con la clave
de X25519 que admite el híbrido), X25519 sola, AES-256 y ChaCha20+P-256;
TLS 1.2 (con EMS y `DOWNGRD\1` en el azar), TLS 1.1 y el SCSV, fuera; curl
(OpenSSL) con `--curves X25519MLKEM768` y con `--tls-max 1.2`; y datos
grandes: 3 MB en cada sentido con s_server y con s_client, y 8 MB de eco por
suite entre los de Hispa con un KeyUpdate cada MB. En QEMU: Hispa-64 con
`servidor`, el servicio `tls` (MTLS servidor, usuario web), el 4433 cerrado
por el cortafuegos de serie hasta `SEGURIDAD pon cf_abrir=4433/tcp:todos`;
`openssl s_client` desde el anfitrión por el reenvío de QEMU con el híbrido,
con HRR y con TLS 1.2; 4 MB de eco; y Hispa-64 de cliente contra un
`openssl s_server` del anfitrión (10.0.2.2) con el híbrido y 3 MB.

**La revisión de DeepSeek** (abogado del diablo, en dos partes: la máquina
de estados con el programa de claves, y el registro con el híbrido y TLS
1.2). Hecho caso: el segundo ClientHello tras HRR se mira más (los grupos y
las firmas siguen, y sin `early_data`). No hecho caso, y por qué: «HKDF con
la sal y la salida en el mismo sitio» (BearSSL copia la clave en el contexto
de HMAC antes de escribir: no se pisa); «el CCS de TLS 1.2 se acepta antes
de tiempo» (solo se deja tras el ClientKeyExchange, `ccs_ok`); «renegociación
insegura» (no se renegocia nunca); «no se mira lo que devuelve
mlkem_desencapsula» (no devuelve nada: con el rechazo implícito siempre da
un secreto); «registros de TLS 1.2 de hasta 2^14+2048» (es lo que dice la
RFC 5246); «KeyUpdate sin límite» (cada uno cuesta un registro al otro y dos
HMAC aquí); «legacy_version del ClientHello» (con supported_versions la RFC
dice que no se use para negociar).

**Lo que queda.**
- *curl y ACTUALIZAR.* Los dos usan libcurl con el vtls de BearSSL (TLS
  1.2). Para que vayan poscuánticos: un vtls nuevo, `hispatls.c`, en el
  lugar de `bearssl.c` (la misma forma: `Curl_ssl_hispatls` con connect,
  recv, send, shutdown, close, data_pending, random y sha256sum), con la E/S
  de `tls13_conf.leer/escribir` sobre `Curl_conn_cf_recv/send(cf->next)`.
  Para eso `tls13.c` necesita una vuelta: que la lectura no bloquee (que
  `leer` pueda decir «aún no» y el registro a medias se guarde en `t->in`
  para seguir después) y que `tls13_lee` devuelva «aún no» en vez de
  esperar, que es lo que curl quiere de su recv; el saludo puede seguir de
  una vez dentro de connect (esperando con `SOCKET_READABLE` y el plazo de
  curl). Con eso CURL, DESCARGA, ACTUALIZAR y el navegador irían con
  X25519MLKEM768 contra los servidores que lo tengan (actualiza.hispados.es
  lo tendrá cuando su nginx vaya con OpenSSL 3.5 o más). Para los servidores
  que solo saben TLS 1.2, el cliente tendría que volver a BearSSL (o
  aprender TLS 1.2 de cliente) **sin** quitar el aviso de rebaja.
- El servidor con certificado RSA (firmar con RSA-PSS) y Ed25519; el cliente
  con Ed25519 (br_x509_minimal no entiende esas claves).
- El nginx de la pila va con OpenSSL 3.5 (programa aparte), que ya trae el
  híbrido; este TLS es el de los programas de Hispa-64.
## 13. La base de datos: MariaDB (fase 1, etapa 5)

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
## 14. La pila web: nginx, PHP-FPM y acme.sh (fase 1, etapa 5)

(Fase 1, etapa 5; rama `h64srv-pila`. Claude 2 lo integrará y numerará.)

Tres **programas aparte**, cada uno un paquete de ACTUALIZAR (`NOMBRE.H64P`:
`INFO.TXT`, `prog/...`, `servicios/NOMBRE.servicio`, `licencias/` y
`SUMAS.TXT`) con su licencia al lado. Nada de su código entra en Hispa: en el
repositorio solo está **la receta** (`castel/nucleo64/paquetes/NOMBRE/`:
`receta.sh`, que baja la versión exacta y comprueba su SHA-256, los parches,
la configuración, el `.servicio`, `LEEME.txt`); lo bajado y compilado, en
`build/descargas` y `build/paquetes` (en el PC). Todo **estático con musl**
(el compilador cruzado, `build/cruzado`; `comun.sh` lo envuelve con
`-static`, y así las pruebas de los `configure` corren en el anfitrión).

| Paquete | Qué lleva | Licencias |
|---|---|---|
| `nginx` | nginx 1.30.8 (la estable), con OpenSSL 3.5.10 (LTS), PCRE2 10.49 y zlib 1.4; `nginx.conf`, `fastcgi_params` | BSD-2, Apache-2.0, BSD-3, zlib |
| `php` | PHP 8.3.37 (`PHP-FPM` y la orden `PHP`), con OpenSSL, libcurl 8.23 y zlib; `php-fpm.conf`, `php.ini`, `autoridades.pem` (las de Mozilla) | PHP 3.01, curl, Apache-2.0, zlib |
| `acme` | acme.sh 3.1.7, BusyBox 1.38.0 (`BUSYBOX`), la orden `OPENSSL` 3.5; `acme-renueva.sh` | GPL-3.0, GPL-2.0, Apache-2.0 |

    bash castel/nucleo64/paquetes/nginx/receta.sh     (también hace OpenSSL)
    bash castel/nucleo64/paquetes/php/receta.sh
    bash castel/nucleo64/paquetes/acme/receta.sh

### nginx

`nginx.servicio`: `NGINX -p /casa/.servicios/nginx/ -c /nginx.conf`, como
`web` (uid 130), `limite_archivos=4096`. En primer plano (`daemon off`,
`master_process on`, un trabajador); los errores, a su salida de errores
(`SERVICIO registro nginx`); las peticiones, a `registros/acceso.log`. Su
carpeta:

    /casa/.servicios/nginx/
      webs/DOMINIO/publico         la web de DOMINIO (por el nombre que se pide:
                                   una carpeta nueva es una web nueva, sin tocar nada)
      webs/DOMINIO/certificado/    fullchain.pem y clave.pem (HTTPS)
      webs/DOMINIO/sitio.conf      un «server» propio, si hace falta algo distinto
      registros/  tmp/             (las crea nginx al arrancar: el parche
                                   01-hispa-carpetas.patch)

**TLS**: `ssl_protocols TLSv1.2 TLSv1.3`; `ssl_ecdh_curve
X25519MLKEM768:X25519:prime256v1` (**poscuántico por omisión**: el híbrido
X25519 + ML-KEM-768 de OpenSSL 3.5, el de los navegadores de hoy; quien no lo
sabe, X25519 o P-256); en TLS 1.2, solo ECDHE con AEAD (AES-GCM y
ChaCha20-Poly1305); sin «tickets». El certificado se elige **por SNI en cada
conexión** (`ssl_certificate` con `$ssl_server_name`): al renovar no hace falta
reiniciar nginx. HTTP/2 por ALPN. Lo que empieza por punto (salvo
`.well-known`), 404. PHP: `location ~ [^/]\.php(/|$)` a `127.0.0.1:9000`
(con `try_files`: un `.php` que no existe no llega a PHP).

**`use poll`**: el epoll de Hispa-64 avisa siempre que algo está listo (como
el modo por niveles) y nginx lo pide por flancos (`EPOLLET`): con epoll, su
trabajador no dormiría nunca (toda conexión está lista para escribir). poll
llega a 1.024 descriptores en Hispa-64 (el epoll, a 64). Cuando el núcleo
tenga EPOLLET de verdad (y más de 64), se puede volver a epoll.

Abrir los puertos: `ADMIN SEGURIDAD pon cf_abrir=80/tcp:todos,443/tcp:todos`.

### PHP-FPM

`php-fpm.servicio`: `PHP-FPM -F -O -p /casa/.servicios/php-fpm -y
/php-fpm.conf -c /php.ini`, como `web` (el mismo uid que nginx: ve las webs),
`limite_procesos=64`. Escucha en **127.0.0.1:9000** (solo desde el propio
equipo), `pm = dynamic` (2 a 8 hijos), `events.mechanism = poll` (lo mismo que
nginx); `-O`: lo que dice, también al registro del servicio. Las sesiones, en
`sesiones/`, y lo subido, en `tmp/` (las crea PHP-FPM: su parche); con
`open_basedir` (las webs de nginx y su carpeta). Las extensiones: ctype, json,
mbstring (sin mbregex), openssl, PDO y pdo_mysql, mysqli, mysqlnd, session,
filter, zlib, curl, fileinfo, y hash, random, pcre, tokenizer, posix, bcmath,
sockets, iconv. **Sin opcache** (en 8.3 solo como extensión compartida; en 8.5
va dentro). Para MariaDB (127.0.0.1:3306): `paquetes/php/hola-mariadb.php`
(SELECT 1+1 con mysqli y con PDO).

### acme.sh

acme.sh es un guion POSIX, y **Hispa-64 no tiene intérprete POSIX** (ORDENES
es el suyo, y Lua). El paquete `acme` lleva lo que le falta, todo aparte:
**BusyBox** (ash y las órdenes de siempre en un programa; con
`FEATURE_SH_STANDALONE` y `FEATURE_PREFER_APPLETS`, «sed» dentro de un guion es
el de BusyBox sin enlaces en /bin; se vuelve a ejecutar como /BUSYBOX) y
la orden **openssl** 3.5; para HTTP usa **CURL**, el de Hispa-64. Pedir uno
(HTTP-01, nginx sirve el reto desde `publico/.well-known`):

    ADMIN BUSYBOX sh /acme.sh --home /casa/.servicios/acme --issue -d ejemplo.es \
      -w /casa/.servicios/nginx/webs/ejemplo.es/publico --keylength ec-256 --server letsencrypt
    ADMIN BUSYBOX sh /acme.sh --home /casa/.servicios/acme --install-cert -d ejemplo.es --ecc \
      --key-file /casa/.servicios/nginx/webs/ejemplo.es/certificado/clave.pem \
      --fullchain-file /casa/.servicios/nginx/webs/ejemplo.es/certificado/fullchain.pem

El servicio `acme` (`BUSYBOX sh /acme-renueva.sh`, como `web`) corre
`acme.sh --cron` una vez al día: renueva y vuelve a dejar los archivos; nginx
los lee en la siguiente conexión.

### La prueba

`pruebas_servidor.sh T pila` (no va en las de siempre: pide los paquetes en
`build/paquetes`; y para acme.sh, `T/prog/CURL` y pebble en
`build/descargas`): Hispa-64 en QEMU con `servidor`, los paquetes como
módulos, sus `.servicio` en la casa; desde el anfitrión, HTTP y HTTPS (con una
autoridad de la prueba), `openssl s_client` 3.5 sin pedir nada → «Negotiated
TLS1.3 group: X25519MLKEM768»; sin ML-KEM → X25519; TLS 1.2 solo AEAD; CBC y
TLS 1.1, rechazados; HTTP/2; gzip y un archivo grande; 150 conexiones a la
vez; PHP por PHP-FPM y sus extensiones; acme.sh contra **pebble** 2.10.3 (el
ACME de pruebas de Let's Encrypt, en el anfitrión, con un DNS de la prueba que
lo manda todo a 127.0.0.1; pebble se llama `10.0.2.2.sslip.io`, porque el CURL
de Hispa-64, con BearSSL, no comprueba un certificado por su IP): el
certificado pedido, instalado y servido sin reiniciar; `SERVICIO
reinicia/para/arranca nginx`, su registro, y apagar.

### Lo que se ha tocado del núcleo

- `unix64.cas` (`ioctl_unix`) y `red64.cas` (`ioctl_sock`): **FIOASYNC** se
  acepta (sin mandar SIGIO); `sistema.cas` (`fcntl_`): **F_SETOWN/F_GETOWN**
  de un socket, 0. nginx los pone en el canal con cada trabajador y, si
  fallan, no lo arranca.
- `red64.cas` (`getsockopt_`): **TCP_INFO** (los primeros 104 octetos de
  `struct tcp_info`: estado con los números de Linux, MSS y, de uno que
  escucha, las que esperan y la cola). PHP-FPM lo mira cada segundo.
- `sistema.cas` (`atiende`): **utimensat, utime y utimes** (como chmod: la
  hora no se guarda). `touch` de BusyBox crea el archivo solo con ENOENT.
- `vfs64.cas` (`llena_stat`): los archivos de la **unidad, 0755** (0555): un
  intérprete no ejecuta lo que no tiene el bit x.
- `redcom64.cas`: **COLA_ESCUCHA de 32 a 128**.

Lo que queda: EPOLLET de verdad (y más de 64 en un epoll), para volver a
epoll en nginx y PHP-FPM; `execve` de `/proc/self/exe` (BusyBox se ejecuta como
`/BUSYBOX`); `/dev/stderr` es la consola y no el descriptor 2 (PHP-FPM usa
`-O`); opcache (PHP 8.5); y **una de 150 conexiones abiertas a la vez se
queda sin contestar** (casi siempre; sin galletas: el núcleo no las usa ahí;
nginx no llega a ver su petición: 149 en `acceso.log`), por mirar en la red
del núcleo. El resultado de `pruebas_servidor.sh T pila` el 07/12/2026: 17
bien y esa mal; `anfitrion qemu` con estos cambios del núcleo, 38 bien.
## 15. [fase 2] El Panel Hispa

El panel web de administración (como aaPanel, pero propio, en español y
accesible). Todo, en **`docs/64/PANEL.md`**; aquí, lo corto:

- **PANEL** (`programas/servidor/panel/`, C, musl estático; sin PHP ni nada
  de fuera), en tres servicios: **`panel-ayudante`** (`PANEL --ayudante`, uid
  0: la autoridad, con una lista cerrada de acciones por un socket de Unix en
  `/casa/.servicios/panel/`, solo para el uid 150), **`panel`** (`PANEL
  --servicio`, usuario `panel` = uid 150, nuevo de serie en SERVICIO: HTTP/1.1
  en 127.0.0.1:8090, con nginx delante en el 8443 con TLS poscuántico) y
  **`cron`** (`PANEL --cron`, uid 0: las tareas programadas de
  `/casa/.hispa/servicios/cron.txt`, crontab de 5 campos con su usuario).
- **Entrar**: una cuenta de administrador de Hispa (Argon2id) **y siempre el
  2FA** (TOTP del RFC 6238; el alta, con un código de la consola: `ADMIN
  PANEL alta CUENTA`; o entera en la consola: `ADMIN PANEL 2fa CUENTA`);
  códigos de recuperación; sesión en una galleta HttpOnly, Secure y
  SameSite=Strict; CSRF; el 2FA reciente para lo delicado; 5 fallos desde una
  IP la vetan en el cortafuegos del núcleo; «solo por Tailscale» (el puerto
  del panel con `:tunel`).
- **Apartados**: Inicio (CPU, memoria, discos, red, servicios, en vivo),
  Servicios, Cortafuegos (puertos y vetos), Registros, Webs (nginx: un server
  por web, PHP, redirecciones, SSL con acme.sh), Bases de datos (MariaDB),
  Archivos, Tareas programadas, Copias, Actualizaciones, Seguridad e
  Importar de aaPanel.
- **En el núcleo**: `/proc/stat` (el uso de los procesadores; `red64.cas`).
- **En SERVICIO**: el usuario `panel` (150) y la orden `lista` (una línea por
  servicio, con tabuladores, para los programas).
- **Pruebas**: `pruebas_servidor.sh T panel` (el anfitrión y QEMU).

## 17. El TCP con muchas conexiones a la vez

**El fallo.** En la parte «pila» de la prueba, el anfitrión abre 150
conexiones a nginx (por el reenvío de slirp, con la tarjeta e1000 de QEMU) y
luego manda las 150 peticiones de golpe. Casi siempre una se quedaba sin
respuesta (`TimeoutError` a los 10 s) y nginx no llegaba a verla.

**La causa**, medida con un pcap de lo que pasa entre slirp y la tarjeta
(`-object filter-dump`) y con `red=traza`: no era la pila TCP ni poll, sino
el **driver de la tarjeta** (`intel64.cas`). El anillo de recibir tenía 64
descriptores y el hilo «red» lo vaciaba trama a trama, haciendo todo el
trabajo de TCP entre una y otra. Las 150 peticiones llegan en 4 ms: el
anillo se desborda y la tarjeta tira lo que no cabe (en QEMU,
`e1000_receive_iov` devuelve −1 sin descriptor libre y, al vaciar su cola,
lo encolado se pierde; en una tarjeta de verdad es su cuenta de «missed
packets»). Nadie lo veía: el driver no leía esa cuenta. En cada vuelta se
perdían unas 110 de las 150 peticiones, y slirp las repetía a los 1,5 s: por
eso «149 bien», pero tarde.

La que no volvía es la que perdía **el ACK del saludo y su petición** (una
de las últimas en abrirse, cuyo saludo coincide con la ráfaga): Hispa-64
la tiene aún a medio abrir y, como manda la norma, repite el SYN+ACK al
segundo. Y ahí slirp tiene un defecto: con un SYN+ACK repetido vuelve a
tratar su opción MSS (`tcp_dooptions` → `tcp_mss` → `sbreserve`) y **vacía
su búfer de envío**: la petición, sin confirmar, desaparece y no la repite
nunca. Con un TCP de verdad al otro lado (Linux), la petición se repetiría
sola; por eso el TCP de Hispa-64 no se toca para esto.

**El arreglo** (en el núcleo):

- `intel64.cas`: el anillo de recibir, de **1024** descriptores (cuatro
  páginas seguidas; 2 MB de búferes) y el de enviar, de 256; el sitio se
  devuelve a la tarjeta (RDT) **cada 16 tramas y al vaciar el anillo**, no
  trama a trama (cada escritura es una salida de la máquina virtual); y lo
  que la tarjeta tira por no tener sitio (RXO → la cuenta MPC) se suma a
  **`rx_tirados`**, la columna «drop» de `/proc/net/dev` (que ahora separa
  sus columnas con un blanco: una cuenta larga se pegaba a la de al lado).
  `red=anillo64` deja el anillo como antes, para ver la diferencia.
- `redcom64.cas`: `MAX_SOCK`, de 256 a **1024** sockets (con 300 conexiones
  a la vez no cabían), y `COLA_ESCUCHA`, de 128 a **512** (nginx pide 511).
- `tcp64.cas` (`tcp_entra`): el ACK de una galleta **con datos** hace la
  conexión y los datos entran (antes se tiraban y había que repetirlos:
  con 300 de golpe, 1 de cada 12 peticiones llegaba un segundo tarde). Y,
  con `red=traza`, una línea `TCPC` con las cuentas (sockets, lo tirado al
  abrir y por qué, repeticiones, RST, galletas, lo tirado por la tarjeta).

**Las cifras** (QEMU/KVM, 2 procesadores, e1000, slirp):

| | antes (anillo de 64) | después |
|---|---|---|
| 150 a la vez, vueltas con alguna petición perdida | 14 de 24 | 0 de 20 |
| peticiones que slirp tiene que repetir | 2.384 de 3.302 | 0 de 3.001 |
| tiempo de las 150 peticiones | 1,5 s o más | 0,2 s |
| 300 abiertas de golpe (0,2 s), 20 vueltas | — | 6.000 de 6.000, 0 repetidas, 0,6 s por vuelta |
| tramas tiradas por la tarjeta (`drop`), en 12 vueltas de 150 | 1.494 | 0 |

**La prueba**: `programas/servidor/pruebas/prueba_muchas.sh T SALIDA
[VUELTAS] [N] [red=anillo64]` (con `NP=7`, ocho reenvíos al puerto 80: slirp
escucha con backlog 1 y por uno solo entran 2 o 3 conexiones por segundo;
con ocho, las 300 entran en 0,2 s). La parte «pila» de `pruebas_servidor.sh`
sigue con sus 150, y con las partes «qemu» (las SYN cookies con
`tcp=galletas`) y «pila» enteras: 44 bien, 0 mal.

**Lo que queda**: una ráfaga de más de 1024 tramas sin vaciar seguiría
desbordando el anillo (ahora se ve en `drop`, y TCP lo repone); los
drivers de Realtek (`rtl64.cas`, 64) y virtio (`virtio64.cas`, 64 búferes)
tienen el mismo tamaño de antes y no se han tocado (virtio en QEMU no tira:
espera); y cada socket TCP reserva de entrada sus dos búferes de 256 KB:
con 1024 sockets son 512 MB (si no hay memoria, la conexión no se hace y
el otro lado reintenta).

## 18. El aguante de 30 días (fase 4)

*(Fase 4; rama `h64srv-aguante30`, sobre `hispa64-servidor` = 2b6678e8. Claude 2
lo integrará y numerará.)* El aguante del apartado 8 corre en QEMU y mira el
puerto serie. Este es el de verdad: **un Hispa-Servidor instalado en un PC del
taller (la ISO de la fase 3), 30 días seguidos con trabajo de servidor, medido
desde otro equipo por la red**. La prueba la lanza Carlos; los pasos, en
llano, en `castel/nucleo64/aguante/LEEME-AGUANTE-30-DIAS.txt`.

### 18.1 El guion: `aguante/servidor30.py`

    servidor30.py CONFIG SALIDA [--dias 30 | --horas H] [--rapido]
    servidor30.py CONFIG SALIDA --informe       (el juicio de lo que haya, en cualquier momento)
    servidor30.py --ejemplo                     (un CONFIG de ejemplo)

Corre en otro equipo (Linux o WSL; solo python3, ssh, sftp y openssl).
`CONFIG` («clave=valor», 0600): la IP del servidor, la cuenta de prueba
(usuario y contraseña, para ADMIN y el Panel), **el secreto TOTP** de su 2FA
(el de la primera entrada), la llave SSH, el dominio de prueba y la dirección
del Panel; `puerto_ssh`, `puerto_http`, `puerto_https` y `puertos_rafaga` si se
llega por otros puertos (QEMU).

**La preparación** (la primera vez, sola, por el Panel; si ya está, nada): la
web del dominio (`web-crea`, con PHP), su certificado propio (lo hace con
openssl y lo sube a `certificado/`: el guion lo comprueba en cada HTTPS), la
base `aguante30` (`base-crea`), `index.html`, `grande.txt` (≈150 KB),
`aguante.php` y `cae.php` (con `archivo-sube`), los puertos 80 y 443 abiertos
a todos, y la **copia programada** de la base (`copia-pon`: CRON, cada 4 h;
`--rapido`, cada 5 min). `web-crea` y `web-cambia` reinician nginx: con el
Panel detrás de nginx, la respuesta se pierde con la conexión; el guion entra
otra vez y mira lo hecho.

**El trabajo** (normal / `--rapido`):

| Qué | Cada | Qué se mira |
|---|---|---|
| HTTP y HTTPS a la web estática (`/`, `grande.txt`), PHP que lee de MariaDB | 2 s / 1 s | el código, el sha256 de lo estático; que la última fila confirmada siga ahí |
| PHP que escribe una fila (500 octetos al azar, eñes) | 4 / 12 por minuto | la tabla crece despacio (≈170.000 filas, ≈100 MB en 30 días) |
| una ráfaga de 100 a 300 conexiones a la vez | 2 h / 7 min | todas, con su sha256; mediana, p99 y lo que tarda |
| `ADMIN SERVICIO lista` y `ADMIN LUA aguante30.lua` por SSH | 5 min / 1 min | los servicios (FALLIDO), `/proc/hispa/estado`, `/proc/stat`, `/proc/net/dev` |
| SFTP: subir y bajar 64-512 KB al azar | 15 min / 3 min | el sha256 |
| el Panel: entrar (contraseña + TOTP), Inicio, Copias, salir | 30 min / 5 min | la memoria, los discos (la casa), las copias hechas |
| PHP-FPM se cae (`cae.php`: SIGKILL a su proceso principal) | 6 h / 12 min | que el gestor lo levante, y en cuánto |
| la hora (`microtime` de PHP, con la ida y vuelta) | 1 min / 20 s | lo que se separa de la de este equipo |

SSHD deja 10 conexiones por minuto desde una IP: el guion no pasa de 6. El
TOTP, un paso cada vez (un código ya usado no vale). Con la contraseña mal,
el Panel vetaría la IP: la preparación lo vuelve a intentar a los 5 minutos,
no antes.

**Lo que guarda** (en SALIDA): `medidas.jsonl` (cada medida), `horas/
AAAAMMDD-HH.json` (las latencias de cada clase, su mediana y su p99, los
fallos con su hora, las ráfagas, las copias, las caídas, la hora), `dias/
AAAAMMDD.json` y `resumen.txt` (una línea por día), `sucesos.jsonl` (cortes,
reinicios, caídas, FALLIDO, filas perdidas), `panel.jsonl`, `registro.txt` y
`juicio.json`. Todo se escribe con fsync (o «escribir aparte y renombrar»):
tras un apagón del equipo que mide, se lanza igual con la misma SALIDA y
**sigue** (los 30 días cuentan desde el principio).

**Los cortes y los reinicios**: sin respuesta de nada en 60 s, un «corte»
(hasta que vuelve, con lo que ha durado). Un **reinicio** del servidor se ve
en su hora de arranque (`real - t` de `/proc/hispa/estado`) que cambia,
también si el guion estaba parado entonces. Los fallos dentro de un corte o
alrededor de un reinicio (de 4 minutos antes a 5 después del arranque) no
cuentan como fallos de la web; un reinicio o un corte largo sí cuenta en
contra **salvo que esté apuntado** en `SALIDA/explicados.txt` («AAAA-MM-DD
HH:MM qué pasó»: la luz, uno a mano).

### 18.2 El juicio: «AGUANTE-30 bien|MAL»

Al acabar, o con `--informe`. MAL si:

- la web (HTTP, HTTPS, grande, PHP, escribir): más del **0,1 %** de fallos
  (sin los de cortes, reinicios y la caída a propósito); SSH, la medida, SFTP
  o el Panel: más del **1 %**; **un archivo de SFTP distinto**; **una fila
  confirmada que falta**;
- por hora, la **mediana** pasa de 200 ms (HTTPS 300, PHP 500, escribir 800)
  o el **p99** de 2 s (PHP 3 s, escribir 4 s) en más del 1 % de las horas; o
  va a peor (la mediana del último tercio de las horas, más del doble de la
  del primero);
- las ráfagas: más del 0,1 % mal;
- las copias: menos del 90 % de las que tocaban, una vacía, o la última de
  hace más de dos periodos;
- PHP-FPM no vuelve en 60 s; algún servicio FALLIDO;
- la hora: más de 1 s de la de este equipo en más del 1 % de las veces, o
  más de 5 s alguna vez;
- **algo crece sin parar** (por tramos entre reinicios, sin el primer día):
  la recta de mínimos cuadrados **por día** pasa de su límite, el final está
  por encima del principio y el último tercio, de media, por encima del
  primero. Los límites por día: la memoria sin la caché 24 MB, el montón
  2 MB, los hilos 2, los descriptores 4, los procesos 1, los sockets 2,
  unix 1, las tuberías 1, las pilas 2, las tablas de páginas 128, la zona de
  los grandes 64 MB; de cada programa (SERVICIO, SSHD —el principal—, HORAD,
  NGINX, PHP-FPM, MARIADBD, PANEL), su memoria 4 MB y sus descriptores 2.
  Con `--rapido`, por hora y con los límites de aguante.py;
- la tarjeta tira más de 1.000 tramas al día (`drop` de `/proc/net/dev`); la
  casa baja del 10 % libre;
- reinicios sin explicar, o cortes de más de 10 minutos sin explicar.

### 18.3 En el núcleo: `/proc/hispa/estado`

En un equipo de verdad no hay puerto serie: las líneas ESTADO (`estado=N`) no
se ven. Por eso, **`/proc/hispa/estado`**: lo mismo que la línea ESTADO y una
línea ESTADO-P por proceso (hasta 160), con la misma forma (las lee el mismo
analizador), **solo para uid 0** (EACCES a los demás: dice los procesos de
todos), sin hilo ni `estado=`: se hace al abrirlo. Sin lo que es «desde la
última vez» (el reposo, los cambios de hilo, futex, sondeo: el reposo ya está
en `/proc/stat`); con `cpus=`. El guion lo lee con `ADMIN LUA aguante30.lua`
(la contraseña por la entrada de ADMIN; el guioncito lo sube por SFTP).

| Archivo | Qué |
|---|---|
| `estado64.cas` | `texto_estado()` (con su mutex y sus propias tablas: no se pisa con el hilo de `estado=N`) y `prepara_proc()` |
| `sistema.cas` (`abre`) | `/proc/hispa/estado`: EACCES si `euid` no es 0; `texto_estado_f` y `llama_texto` (Sistema no puede importar Estado64, que lo importa a él: se llama por su dirección, como `llama0` de apic64) |
| `hispa64.cas` | `prepara_proc()` al arrancar, siempre |

En un commit aparte (25c3af66).

### 18.4 La prueba corta en QEMU: `aguante/prueba_servidor30.sh`

    bash castel/nucleo64/aguante/prueba_servidor30.sh T SALIDA [MINUTOS] [REINICIO_MIN]

Hispa-Servidor en QEMU (KVM, 2 procesadores, 2 GB, e1000) con los paquetes de
verdad (nginx, PHP-FPM, MariaDB, OPENSSL de acme), el Panel y CRON, la casa
(1 GB) en un NVMe con una cuenta de administrador y su llave; lo de la primera
entrada a mano (el alta del 2FA con el código de la consola, nginx delante del
Panel y abierto a todos); `/proc/hispa/estado` sin ADMIN (no) y con ADMIN
(sí); luego `servidor30.py --rapido` MINUTOS, con `ADMIN SERVICIO
reiniciar-equipo` a los REINICIO_MIN (apuntado en `explicados.txt`); al final,
su juicio y apagar. Con ocho reenvíos al 80 para las ráfagas (`puertos_rafaga`:
slirp deja entrar 2 o 3 conexiones por segundo por cada uno).

**Las cifras** (07/12/2026, PC de Albinyana, KVM; el núcleo de 2b6678e8 con
/proc/hispa/estado; 44 minutos con `--rapido` y un reinicio a los 17):
`prueba_servidor30.sh`, **7 bien, 1 mal**; el mal es el juicio del guion.

| | |
|---|---|
| web (HTTP, HTTPS, grande, PHP, escribir) | 2.409 peticiones, 0 fallos fuera de las ventanas; estática, mediana 7 ms y p99 43 ms; HTTPS 11/31 ms; PHP+MariaDB 12/213 ms; escribir 26/190 ms |
| SSH / la medida (ADMIN LUA) / SFTP / Panel | 48/48, 44/44, 15/15 (sha256 igual), 9/9 |
| copias de la base por CRON (cada 5 min) | 8 hechas, tocaban 7; ninguna vacía |
| PHP-FPM tirado con SIGKILL | 4 veces; el gestor lo levanta en 2,1-2,5 s |
| el reinicio | lo nota (la hora de arranque cambia), sin cortes de más de 60 s; la casa cerrada bien al reiniciar y al apagar |
| la hora | de −218 a +734 ms de la del PC (126 veces; lo grande, al arrancar) |
| `/proc/hispa/estado` | uid 1000 sin ADMIN: no; con ADMIN LUA: sí, 17 procesos |
| ráfagas | 7 (de 114 a 299 a la vez): **1.452 bien y 14 mal** |

**Lo que ha encontrado** (para mirar aparte):

1. **Ráfagas**: en 3 de las 7, de 1 a 8 conexiones vuelven **vacías** (0
   octetos, cerradas sin respuesta) y la ráfaga tarda 12 s en vez de 2; sin
   nada tirado por la tarjeta (`drop` 0). Pasa con la misma receta de
   `prueba_muchas.sh` (ocho reenvíos de slirp), pero con la web, PHP y SSH
   trabajando a la vez. Sin aclarar si es slirp o el TCP de Hispa-64: en el
   PC del taller (sin slirp) se verá. Por eso el juicio de la prueba corta
   sale «MAL».
2. **SERVICIO como cuenta** (sin ADMIN): «el gestor de servicios no está en
   marcha». El socket de mirar (`/tmp/.hispa-servicios/estado`) solo se
   busca «con casa», y una cuenta no puede mirar `/casa/.hispa` (el núcleo
   se lo niega): parece que decide que no hay casa. El guion usa `ADMIN
   SERVICIO lista`.
3. **El Panel detrás de nginx**: `web-crea` y `web-cambia` reinician nginx y
   la respuesta se pierde (la conexión del propio panel va por ese nginx);
   el navegador vería un error aunque se ha hecho. Mejor `nginx -s reload`.
4. Lo que «crece» en la prueba corta (la memoria sin caché +7 MB, NGINX
   +600 KB en 16 minutos tras el reinicio) es lo de calentar (MariaDB llena
   su buffer pool): con menos de 30 min (`--rapido`) o 3 días, el juicio lo
   deja como nota.

**Lo que queda**: la prueba de verdad, 30 días en un PC del taller (Carlos);
una vuelta corta con la ISO de la fase 3 en vez de multiboot, cuando esté
fusionada; y con el núcleo de 3167e155 (fusionado en la rama, compila; sin
pasar aún la prueba corta).
