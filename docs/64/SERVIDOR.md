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
  (por las marcas) y vuelve a arrancar los servicios. De los de
  `matar=proceso` (SSHD), solo el proceso principal (su pid, de
  `servicios.pids` en la casa, con la marca de cada uno): las sesiones de SSH
  abiertas siguen (auditoría 07/12/2026, B7).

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
| `intentos=` | 5 | más de tantos arranques en 10 minutos: **FALLIDO** (0: sin límite; de 63 para arriba cuenta como 63) |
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
las órdenes) y el de mirar, para que cualquiera vea `estado` (y `lista`): un
**nombre abstracto**, `\0hispa-servicios-estado` (auditoría 07/12/2026, M5;
antes era `/tmp/.hispa-servicios/estado`, que cualquier cuenta podía quitar).
No está en ninguna carpeta: nadie lo quita ni lo pone antes en un sitio; en
Hispa-64 conectar a una ruta pide poder escribir en ella (lo mismo que
quitarla), así que una carpeta de root no serviría para las cuentas. La orden
SERVICIO comprueba con `SO_PEERCRED` que el que contesta es uid 0 (si otro
cogiera el nombre antes, p. ej. tras `--recupera`, no se le habla, y el
gestor lo vuelve a intentar cada minuto), y el gestor mira con `SO_PEERCRED`
quién pide cada cosa. Por el de mirar, `estado NOMBRE` no enseña la orden ni
el archivo (B4: la orden puede llevar contraseñas). Una orden por conexión,
como mucho 16 a la vez, 5 s para acabar, sin bloquear al gestor; 4 huecos son
solo del de control, y por el de mirar, 3 a la vez por uid y 1 s para mandar
la orden: llenar el de mirar no deja al administrador sin gestor.

Las carpetas propias se apuntan con su uid en
`/casa/.hispa/servicios/carpetas.txt` (B8): si un servicio vuelve con el mismo
nombre y otro `usuario=`, la carpeta de antes se aparta a
`/casa/.hispa/servicios/viejas/NOMBRE.UID.FECHA` (solo root) y el nuevo
empieza de cero; la de un servicio quitado sigue siendo de su uid (también
tras encender: el gestor se la vuelve a dar), no queda a la vista de todos.
Un `arranca` o `activa` que llega mientras el servicio se está parando ya no
se pierde: al acabar, vuelve a arrancar (B1).

## 3. La hora por la red: HORAD (el servicio «hora»)

    HORAD --servicio               el servicio
    HORAD --una -n                 una consulta, sin tocar la hora (cualquiera)
    ADMIN HORAD --una --confirma   ponerla aunque sea un salto de más de 30 días
    HORAD                          lo configurado

`/casa/.hispa/hora.txt`: `servidores=` (hasta 6, separados por comas; por
omisión, `0.es.pool.ntp.org,1.es.pool.ntp.org,2.es.pool.ntp.org,time.cloudflare.com`:
con uno solo, la mayoría no protege de nada), `puerto=123`, `sondeo_min=64`,
`sondeo_max=1024`.

- **SNTP** (RFC 4330) con lo que se mira en cada respuesta: la marca de
  transmisión que se manda es al azar y tiene que volver como «origen»; de esa
  IP y de su puerto; modo 4, versión 3 o 4, estrato de 1 a 15, sin «sin
  sincronizar», y la **distancia a la raíz** (retardo raíz / 2 + dispersión
  raíz) de menos de 1 s. La primera ronda, hasta 4 consultas a cada servidor
  (la de menor ida y vuelta); luego, una por ronda; la segunda dirección de un
  nombre, solo si la primera no contesta. Una ronda, como mucho 60 s (el padre
  espera 120).
- **KoD** (estrato 0): se lee el código. `DENY` y `RSTR`: a ese servidor no se
  le pregunta más en un día; `RATE`: 15 minutos sin preguntarle y el sondeo,
  el más largo. Se dice en el registro.
- **Separación de privilegios**: un hijo baja a `hora` (uid 120) y es el único
  que habla con la red; al padre (uid 0) le manda, por ronda, una línea por
  servidor que ha contestado (y los KoD); el padre mira que tenga sentido (y
  que cada servidor sea de los configurados, una vez).
- **Lo que se cree** (auditoría 07/12/2026, M4): el grupo más grande de
  servidores que coinciden (a menos de 1 s), no la mediana.
- **Corrección suave**: hasta 0,5 s, con `adjtime` (el núcleo corrige 5 µs
  cada 10 ms: 500 ppm, como Linux y los BSD; la hora nunca salta). Más de
  0,5 s: de golpe, pero **solo si lo dicen dos rondas seguidas** (al
  arrancar, la segunda a los 10 s) y al menos la mitad de los que contestan:
  una respuesta falsa sola no mueve el reloj.
- **Los saltos grandes**: más de 1 h, solo si coincide **la mayoría de los
  servidores configurados** (3 de 4 por omisión); **nunca a antes de la fecha
  en que se compiló HORAD**; y más de 30 días con el reloj del equipo en una
  fecha razonable (entre la de compilación y 20 años después), no: hay que
  confirmarlo en la consola (`ADMIN HORAD --una --confirma`). Con el reloj
  CMOS sin pila (antes de la fecha de compilación), sí se salta (con la
  mayoría): es lo que hace falta al encender. Lo que no se hace se dice en el
  registro («NO SE TOCA: ...»).
- El sondeo, de 64 s, se dobla hasta 1024 s mientras se vaya menos de 50 ms;
  sin respuesta, también se dobla (no se insiste cada 64 s).
- Las pruebas en el anfitrión (sin root): `HISPA_HORA_PRUEBA=1` (el reloj no
  se toca; `sondeo_min` desde 1 s; `HISPA_HORA_COMPILADO` hace de fecha de
  compilación) y un SNTP falso en 127.0.0.x.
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
  `vetos=` y las vetadas. **Un veto de un solo puerto**: `veta=IP:SEGUNDOS:PUERTO/tcp`
  (y `veta=[IPv6]/64:SEGUNDOS:PUERTO/tcp`) cierra a esa IP solo ese puerto TCP;
  el ping y lo demás le siguen contestando (se lee «vetada=IP S 22/tcp»;
  `perdona=IP` quita todos los de esa IP). Lo usa SSHD (solo su puerto); el
  Panel (5 entradas malas) y el veto a mano del Panel siguen vetando la IP
  entera.
- **SSHD veta solo**: las conexiones que acaban sin entrar (llave o
  contraseña que no valen, o el tiempo) cuentan por IP; con **5 en 10
  minutos**, la IP queda vetada 10 minutos, y cada vez que vuelve a pasar, el
  doble (hasta 24 h; la reincidencia se olvida tras un día sin fallos).
  Las que se cierran **sin haber pedido entrar** (un sondeo del puerto,
  `ssh-keyscan`, un cliente que no se fía de la llave del equipo) cuentan
  una cuarta parte: hacen falta 20 (H-1, §20.5); las que no se atienden porque
  esa IP ya tiene 2 sin entrar, también (§20.6). **El veto de SSHD cierra solo
  el puerto de SSH** (22/tcp, o el de `--puerto`): el ping, el Panel y las
  webs le siguen contestando (§20.6). Se dice también por la consola del
  equipo: «SSHD: IP, vetada 600 s en el cortafuegos (…); no le contesta el
  SSH hasta entonces (el ping y lo demás, sí; …)».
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
a 8 y 14 a 42), ML-DSA puro (no HashML-DSA), con contexto («hispa64-catalogo-v1»
para el catálogo), la firma «hedged» por omisión (con 32 octetos del azar) y la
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
  por un socket de Unix —antes, 127.0.0.1:8090; ver PANEL.md §8.1—, con su nginx delante en el 8443 con TLS poscuántico) y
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

## 16. La edición Hispa-Servidor (fase 3)

*(Fase 3; rama `h64srv-edicion`, con `hispa64-servidor` = 2b6678e8 fusionada:
el Panel con su 3.ª vuelta y el arreglo del TCP.)* La edición propia: un CD (y una memoria USB) que
arranca en servidor, se instala en un disco y, la primera vez, guía paso a
paso en la consola.

### 16.1 La ISO: `imagen.sh` con `EDICION=servidor`

    EDICION=servidor CLAVE_PQ_PENDIENTE=1 castel/nucleo64/imagen.sh SALIDA

deja en SALIDA **`hispa64-servidor.iso`** (BIOS y UEFI, con grub-mkrescue,
como el CD de siempre) y **`hispa64-servidor.img`** (la memoria USB); sin el
disco de VirtualBox (con `VDI=1`, sí). Con `COMPRIMIR=1` por omisión (los
paquetes pesan; GRUB los abre al cargarlos).

- **El menú**: la primera entrada, y la de por omisión, es **el servidor**
  (`servidor rapido`); **el escritorio va aparte** («Hispa-Servidor: el
  escritorio (opcional)»), y las de siempre para equipos difíciles (sin red,
  cmos=utc, sin USB, sin MSI, un procesador, el latido, con las pruebas del
  arranque) con `servidor`.
- **Lo que lleva la unidad**: el servidor (ORDENES, ENTRAR, ADMIN, USUARIOS,
  INSTALAR, ACTUALIZAR, SERVICIO, HORAD, SSHD, SSH, SEGURIDAD, WG,
  TAILSCALE, ESCUDO, ESCUDOD, **PANEL**, CURL, PING, IFCONFIG, NTP,
  DESCARGA, ECO, LUA, ACPICA, el Wi-Fi) y lo justo del escritorio (VENTANAS,
  TERMINAL, NOTAS, BLOC, EQUIPO, AJUSTES, DISCOS, CAPTURA, AVISA, DejaVu y
  los sonidos). **Fuera**: la oficina (Pluma, Cuentas, Presentaciones...),
  el multimedia, los juegos, el navegador, Bluetooth, NVIDIA y los programas
  de prueba. Y `EDICION.TXT` («servidor»), que miran ENTRAR e INSTALAR.
- **Los tres `.servicio` del Panel** (`panel-ayudante`, `panel` y `cron`) van
  en la unidad (en todas las ediciones, si está PANEL); INSTALAR los pone en
  `/sistema/servicios` con **`arranque=no`**: no arrancan hasta la primera
  entrada (que los activa con `SERVICIO activa`).
- **Los paquetes de la pila** (nginx, php, acme y mariadb: los `.H64P` de
  `PAQUETES_DE`, por omisión `build/paquetes` y `build/mariadb`) van en la
  unidad como archivos (`nginx.H64P`...), **no metidos en el sistema**, con
  **`PAQUETES.TXT`**: una línea por paquete, la misma que el catálogo
  (`paquete=NOMBRE VERSIÓN ARCHIVO OCTETOS SHA256 DESCRIPCIÓN`). En el CD
  en marcha ocupan memoria (unos 110 MB): el CD pide 2 GB.
- **La clave ML-DSA-65** (decidido el 07/12/2026): mientras la familia no la
  tenga, solo imágenes de prueba con `CLAVE_PQ_PENDIENTE=1` (el aviso grande y
  `SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT`); sin eso, `imagen.sh` no la hace.
- **En el `grub.cfg` no salen todos**: los archivos de menos de 1 MB (ENTRAR,
  INSTALAR, SERVICIO, los `.servicio`, `EDICION.TXT`, `PAQUETES.TXT`...) van
  juntos en **`HISPA64.PAQ`** (sección 33 de HISPA-64.md); sueltos, solo los
  grandes (PANEL, ACTUALIZAR, `HISPA64.INS` y los `.H64P`). Para ver lo que
  lleva la unidad: `paquete.py --lista HISPA64.PAQ`.

### 16.2 El CD en marcha: solo instalar

Arrancado del CD (o la memoria) de Hispa-Servidor (en la unidad, `EDICION.TXT`
y `HISPA64.INS`; sin `/sistema`), **ENTRAR no da consola** (ni pide cuentas):
un menú con «1) Instalar Hispa-Servidor en un disco de este equipo» (INSTALAR),
«2) Apagar» y «3) Reiniciar». Al acabar INSTALAR, vuelve al menú.

### 16.3 INSTALAR con la edición servidor

INSTALAR instala la edición servidor si la unidad trae `EDICION.TXT` con
«servidor» (el CD de Hispa-Servidor), si se ha arrancado con `servidor`
(`/etc/hispa-edicion`) o con `--edicion servidor`. Entonces:

- el **grub.cfg** instalado arranca por omisión con **`servidor rapido`**; el
  escritorio, como entrada aparte; las de los equipos difíciles, en servidor;
  y «la otra copia» (la de antes de actualizar), también en servidor;
- los **paquetes del CD**, a **`/sistema/paquetes-cd/`** (no a la unidad: no
  se cargan al arrancar); `PAQUETES.TXT` va con el sistema (en la unidad de
  lo instalado, `/PAQUETES.TXT`);
- los **`.servicio`** de la unidad, a **`/sistema/servicios/`** con
  `arranque=no`;
- `/sistema/EDICION.TXT`; el tamaño de la partición del sistema cuenta los
  paquetes (tres veces: la copia del CD, lo instalado y lo que se baje);
- **no pregunta el primer usuario**: la cuenta la crea la consola del
  servidor (la primera entrada);
- crea `/casa/.hispa/servicios` y `/casa/.hispa/registro` (sin
  `/casa/.hispa`, el gestor de servicios deja su control, `activos.txt` y
  los registros en `/tmp`, y no duran).

**Las dos copias (A y B) y ACTUALIZAR, igual que siempre.** Lo nuevo de
**ACTUALIZAR**:

    ADMIN ACTUALIZAR lista-cd              los paquetes que trajo el CD
    ADMIN ACTUALIZAR instala-cd NOMBRE     instalar uno, sin red

`instala-cd` mira el tamaño y el **SHA-256** del archivo de
`/sistema/paquetes-cd` contra `/PAQUETES.TXT` (que es parte del sistema: la
copia A o B, que solo escribe uid 0; con Secure Boot, firmada) y lo instala
como uno del catálogo (`/sistema/paquetes/NOMBRE`, `modulos.cfg`). Y, ahora,
**al instalar un paquete** (del catálogo o del CD), **sus `.servicio`**
(`servicios/` y `prog/`) **van a `/sistema/servicios`**; al quitarlo, fuera.
Sus programas están en la unidad al reiniciar (como siempre).

### 16.4 La primera entrada guiada

En lo instalado (con `/sistema` y PANEL), ENTRAR la empieza al crear la
primera cuenta y, **si se cortó**, al entrar otra vez un administrador,
**hasta que se acaba** (la marca `/casa/.hispa/primera-entrada.txt`). Es
`PANEL --primera CUENTA` (uid 0; `programas/servidor/panel/primera.c`), en
la consola, en español, **un paso cada vez y con frases cortas**:

1. **La cuenta del administrador** (la crea ENTRAR: nombre, y la contraseña
   dos veces, de 8 o más). «Es la cuenta para la consola, SSH y el Panel.»
2. **El 2FA del Panel**: el QR en texto (ISO/IEC 18004, el de PANEL), el
   secreto en grupos de 4; **no se sigue hasta escribir un código bueno** (si
   no vale: «Mire que sea el de Panel Hispa y que la hora del móvil esté
   bien»; a la tercera, el secreto otra vez); el paso del código queda como
   usado; los 10 códigos de recuperación («apúntelos en un papel»). Si ya
   tenía 2FA: «¿hacerlo otra vez?» (no, por omisión).
3. **La llave SSH** (solo ed25519: lo único que sabe SSHD): **pegarla** (se
   mira entera: el tipo, las 68 letras de base64, sin «=», y los 51 octetos), o **de un archivo `.pub`
   de una memoria USB** (busca en la raíz, `ssh/` y `.ssh/` de lo montado, y
   los enseña en una lista; o la ruta a mano). Va a
   `/casa/CUENTA/.ssh/authorized_keys` (si no estaba). Con llave: **«¿Solo con
   llave?»** (sí, por omisión); sin llave, con contraseña.
4. **El nombre del equipo y el dominio**, los dos opcionales (en
   `/casa/.hispa/equipo.txt`). **El nombre es el del equipo de verdad**: la
   guía lo pone con `sethostname` y el núcleo lo toma de `equipo.txt` al
   montar la casa (16.4 bis). Con dominio: **la web en nginx** (como el
   Panel: `webs/DOMINIO/publico`, su `sitio.conf`, con PHP si está) y
   **acme.sh listo** (su carpeta): el certificado se pide desde el Panel
   cuando el dominio apunte al servidor; los puertos **80 y 443, abiertos a
   Internet** (en el paso 7). Y, con dominio, **«¿El Panel en panel.DOMINIO,
   con Let's Encrypt?»** (no, por omisión: el Panel lleva su certificado
   propio; con el de Let's Encrypt el navegador no avisa, pero hace falta que
   `panel.DOMINIO` apunte al servidor).
5. **Los paquetes** del CD: nginx (sí), php (sí) y mariadb (no), por
   omisión; **acme va con nginx** (el certificado del Panel y el de la web).
   Se instalan ya, sin red (`ACTUALIZAR instala-cd`).
6. **Desde dónde se abre el Panel**: **1) solo por Tailscale** (por omisión:
   la propuesta pendiente), **2) solo desde la red de casa** (`:local` del
   cortafuegos: 10/8, 172.16/12, 192.168/16, la misma subred...; desde
   Internet, no) o 3) desde cualquier sitio (hay que escribir «SI»). La 2 es
   también la de una **máquina virtual con reenvío de puertos** (VirtualBox
   en NAT, QEMU con `hostfwd`: lo que llega al invitado viene de 10.0.2.2) o
   con adaptador puente (la IP del router de casa). *(07/12/2026, imagen de
   prueba para Carlos: antes solo había 1 y 2, y en VirtualBox con NAT la
   única que dejaba entrar era «Internet»; y en el Panel, Seguridad, una
   casilla «abrir a Internet» que, con `desde=local`, al guardar lo pasaba a
   Tailscale. Ahora una lista con las tres; `ADMIN PANEL desde local`.)*
7. **El resumen** («esto es lo que se hace ahora… ¿Lo hago?») y se aplica:
   SSH como se ha dicho, la web y sus puertos, `panel.txt` (`desde=`) y el
   puerto del Panel en el cortafuegos (`8443/tcp:tunel` o `:todos`),
   `pendiente.txt`, `SERVICIO activa` el Panel, su ayudante y CRON, y la
   **marca**. Al final, **lo hecho y cómo cambiarlo después**:

        el 2FA:                 ADMIN PANEL 2fa CUENTA        (Panel: Seguridad)
        las llaves SSH:         /casa/CUENTA/.ssh/authorized_keys
        SSH solo con llave:     ADMIN SEGURIDAD pon sshd_contrasena=no   (o =si)
        los paquetes:           ADMIN ACTUALIZAR instala-cd NOMBRE   (Panel: Actualizaciones)
        las webs y su certificado: Panel, Webs
        desde dónde, el Panel:  ADMIN PANEL desde tunel|local|todos   (Panel: Seguridad)
        nginx delante del Panel: ADMIN PANEL nginx
        repetir esta guía:      ADMIN PANEL primera

   Si se ha instalado algún paquete, **se reinicia** (Intro; o «luego»).

**Si se corta a medias** (Ctrl+D, la luz; Ctrl+C no hace nada), **el equipo
no queda abierto**: lo primero que hace la guía es poner SSH **solo con
llave** (sin llaves, nadie entra por SSH: solo la consola); el Panel y su
ayudante no arrancan (`arranque=no`) hasta el paso 7; los puertos de la web y
del Panel se abren en el paso 7. Lo de antes (el 2FA, la llave, los
paquetes) no abre nada. La próxima vez que entre un administrador se sigue
(lo ya hecho se ve como hecho). Lo que dicen las acciones por dentro va a
`/casa/.hispa/registro/primera.log`, no a la pantalla.

**Lo que pide los paquetes** (nginx delante del Panel, con su certificado
propio hecho con `OPENSSL` del paquete acme) no se puede hacer hasta que
estén en la unidad (al reiniciar): la guía lo apunta en
`/casa/.hispa/panel/pendiente.txt` (`panel_nginx=si`) y **el ayudante lo hace
al arrancar** (`ayudante_pendiente`): `webs/_panel/sitio.conf`, el
certificado, `nginx -t` y reiniciar nginx; si sale bien, borra el pendiente.

Y **`panel.DOMINIO` con Let's Encrypt** (`panel_dominio=DOMINIO` en el mismo
`pendiente.txt`, que es «clave=valor»): el ayudante lo pide **al minuto de
arrancar** (la red, antes) **y luego cada hora**, hasta 24 veces por arranque
(`ayudante_pendiente_tic`: la misma acción `panel-dominio` de la web, con
acme.sh); cuando sale, se quita (también si se pide desde el Panel,
Seguridad). Mientras, el Panel sigue con el certificado propio. La **huella**
del propio, para compararla con la del navegador: **`ADMIN PANEL huella`**
(la guía lo dice al acabar).

**Órdenes nuevas de PANEL** (con ADMIN): `PANEL primera [CUENTA]` (repetir la
guía), `PANEL desde tunel|local|todos` (el ajuste del Panel y su puerto en el
cortafuegos, sin el navegador) y `PANEL nginx` (nginx delante del Panel).

### 16.4 bis El nombre del equipo, en el núcleo

Antes era siempre «hispa-64». Ahora (cambio en el núcleo, pequeño):

- `redcom64.cas`: `nombre_equipo()`, `largo_equipo()` y
  `pon_nombre_equipo(s, n)`: a-z, 0-9 y «-» (ni al principio ni al final),
  hasta 63; mientras no se diga otro, «hispa-64»;
- `casa64.cas`, `carga_equipo()` (al final de montar la casa): la línea
  `nombre=` de `/casa/.hispa/equipo.txt`. Así **dura al reiniciar**; y la casa
  se monta antes de que la red pida el DHCP;
- `sistema.cas`: **`sethostname`** (la llamada 170, `pon_equipo_`; solo uid 0;
  `EINVAL` si el nombre no vale), y `uname` da el nombre en `nodename` (era
  «hispa64»: `gethostname` de musl sale de ahí);
- `red64.cas`: `/etc/hostname` y `/etc/hosts`;
- `ip64.cas`: la opción 12 del DHCP.

En la consola del núcleo: «Equipo: se llama «NOMBRE» (de
/casa/.hispa/equipo.txt)» o «(sethostname, del proceso N)».

### 16.5 La prueba

`pruebas_servidor.sh T edicion` (no va en las de siempre: hace la ISO con
`imagen.sh`, `NUCLEO_DE=T`, y pide los paquetes en `build/paquetes` y
`build/mariadb`), en QEMU con KVM y el teclado español (`teclas.py`).
**22 comprobaciones; 22 bien y 0 mal**, dos vueltas seguidas (07/12/2026, en
el PC, unos 8 minutos cada una; con esta rama, las demás partes: «anfitrion pq
firma qemu tls panel», 197 bien y 0 mal; «pila datos», 30 y 0; «panel-pila
panel-sftp», 20 y 0):

1. **la ISO**: la primera entrada del menú; **la unidad de verdad** (los
   módulos del `grub.cfg` y lo de dentro de `HISPA64.PAQ`): PANEL, INSTALAR,
   ENTRAR, SERVICIO, SSHD, ACTUALIZAR, los `.servicio`, `EDICION.TXT`,
   `PAQUETES.TXT` y los paquetes, sí; la oficina y lo de prueba, no; y el
   aviso de `CLAVE_PQ_PENDIENTE=1` con `SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT`. Si
   algo falla, dice qué;
2. por **UEFI** (OVMF), sin discos: la entrada de servidor y el menú del CD;
   «2» apaga;
3. por la **BIOS** (SeaBIOS, `-cdrom`) con un NVMe vacío de 3 GB: «1»,
   INSTALAR (el disco, todo, «BORRAR»), y lo instalado (grub.cfg, paquetes-cd,
   `arranque=no`);
4. **lo instalado por UEFI** (la máquina **no sale a Internet**:
   `restrict=on`): arranca en `servidor rapido sistema=… ranura=A` y empieza
   la guía; **entera**: «Ana María» con una contraseña con **ñ, \ y @**; el
   2FA (un código malo, no; **el calculado en la prueba del secreto que sale
   en la consola**, sí); **la llave de `ssh-keygen` pegada** (con «@» en el
   comentario), solo con llave; «Servidor-Prueba» y **prueba.hispa**; **el
   Panel también en panel.prueba.hispa con Let's Encrypt** (sí); **nginx y
   php** (acme con ellos; mariadb no); el Panel solo por Tailscale; el
   resumen; la huella; **y reinicia** (sin que nginx ni php-fpm arranquen
   antes para nada);
5. después: **SSH con la llave**; `SERVICIO` **como cuenta normal** (nginx,
   php-fpm, panel, panel-ayudante, cron y sshd en marcha); `ADMIN SEGURIDAD`:
   solo con llave (y `SEGURIDAD` sin ADMIN no dice lo de por omisión); **el
   nombre del equipo** (antes de reiniciar, con `sethostname`; después, de
   `equipo.txt`: `/etc/hostname`, `/etc/hosts` y **la opción 12 del DHCP**,
   mirada en lo que manda por la red: «hispa-64» y luego «servidor-prueba»);
   **nginx sirve la web de prueba.hispa**; el 8443 **no contesta** desde
   fuera del túnel; `ADMIN PANEL desde todos` por SSH; **el Panel por nginx
   (HTTPS, TLS 1.3) con la contraseña y el 2FA** (con un código malo, no);
   Webs tiene prueba.hispa; **`ADMIN PANEL huella` = la huella del
   certificado que enseña nginx en el 8443**; **panel.prueba.hispa**: el
   ayudante lo pide al minuto (acme.sh), sin red no sale y sigue pendiente;
   **en la consola se entra sin la guía** (no pregunta otra vez); la marca en
   la casa y fsck.fat sin quejas.

(La línea `servicios=eco`, para ver los servicios en el puerto serie, se pone
en `/boot/grub/local.cfg` de lo instalado: lo de este equipo.)

**OVMF en el PC de las pruebas: el irqchip partido.** Las máquinas con OVMF
van con `-machine q35,kernel-irqchip=split` (el APIC local en KVM; el PIC, el
IOAPIC y el PIT, en QEMU). Con todo en KVM (lo de por omisión), en ese PC
(KVM anidado: WSL2 sobre Hyper-V; QEMU 10.2.1, OVMF 2025.11) **OVMF se queda
antes de arrancar del CD** 5 de cada 6 veces con varias máquinas a la vez (4
de 8, de una en una): no llega a decir «BdsDxe: loading», el menú de GRUB sale
en la pantalla pero no cuenta, y lo del puerto serie se queda guardado. **Con
una sola tecla (hasta Mayús) sigue todo como si nada**, desde «BdsDxe» y con
la cuenta atrás entera: el firmware espera una interrupción que no le llega.
No es de la ISO ni de Hispa-64 (es antes de GRUB; igual con el CD por SATA,
IDE o USB, con 1 o 2 procesadores, sin teclado PS/2, sin vídeo, sin HPET).
Con el irqchip partido: 22 arranques de 22. Qué pieza de KVM anidado pierde
la interrupción, no se ha llegado a ver (los registros del APIC, el PIC y el
puerto serie son iguales en las que van y en las que no). A mano «sí iba»
porque de una en una va la mitad de las veces; el reintento que tenía la
prueba se ha quitado.

**Lo que ha sacado la prueba al pasar entera** (todo arreglado):

- la prueba de la ISO buscaba INSTALAR como módulo suelto del `grub.cfg`, y va
  dentro de `HISPA64.PAQ`: daba MAL con la ISO bien hecha;
- **ninguna llave SSH de verdad valía**: la guía pedía 68 letras de base64
  «con un = al final» (de la revisión de DeepSeek), y los 51 octetos de una
  llave ed25519 son 68 letras justas, sin relleno;
- **la guía no reiniciaba** («falta el nombre del servicio»): pedía
  `reiniciar-equipo` al control del gestor, que no sabe de eso. Tampoco iban
  «Apagar» y «Reiniciar» del Panel. Ahora, `equipo_energia()`
  (`/dev/energia`, como `SERVICIO reiniciar-equipo`);
- al acabar, la guía mandaba «lee» al gestor y **nginx y php-fpm arrancaban
  antes de reiniciar**, sin sus programas en la unidad, hasta quedar
  «FALLIDO»;
- **`SERVICIO` como cuenta normal decía «el gestor no está en marcha»** (y
  `SEGURIDAD`, «SSHD no está en marcha» y «con contraseña o con llave» con
  SSH solo con llave): sin ser uid 0 no se ve `/casa/.hispa`, y los dos
  creían que no había casa. `SERVICIO` va ahora al socket de mirar del gestor
  (`/tmp/.hispa-servicios/estado`); `SEGURIDAD`, sin ADMIN, dice lo que ve y
  que lo guardado es con `ADMIN SEGURIDAD`;
- en la tabla de `SERVICIO`, «panel-ayudante» (14 letras) salía pegado al
  estado.

### 16.5 bis La imagen de prueba para Carlos (VirtualBox), 07/12/2026

Un disco ya instalado (`Pruebas/Pendientes/Hispa-Servidor-prueba/`, con
`CLAVE_PQ_PENDIENTE=1`): la ISO hecha en el VPS (GRUB 2.12) e instalada en
QEMU (UEFI, el disco en SATA AHCI, e1000, el reenvío 8443 y 22 de la
opción A); arranca en la primera entrada guiada. El recorrido entero, en
QEMU y con Chrome de verdad por el reenvío (`https://localhost:8443`):
la guía, el Panel con la contraseña y el TOTP, y el alta por la web con el
código de la consola. Lo que salió (arreglado):

- **El QR de la consola salía en cajitas**: la letra 8x16 de Hispa no
  trae «█», «▄» ni «▀» (0xDB, 0xDC, 0xDF de la 437): `pant64.cas` los
  dibuja aparte (como la «─»). Ahora el QR se lee (zbarimg, de la captura).
- **En VirtualBox con NAT (y en QEMU con `hostfwd`) el paso 6 no tenía
  opción buena**: lo que llega viene de 10.0.2.2, no del túnel; solo
  servía «Internet». Ahora «2) solo desde la red de casa» (`:local`).
- **El alta del 2FA por la web no acababa** («Ha pasado demasiado tiempo»):
  la respuesta de `alta-2fa` no traía el `pend` y la página mandaba
  «undefined»; la prueba de Python reutilizaba el de antes. Ahora lo trae
  (y la página guarda el de antes si falta; la prueba lo mira).
- Los paquetes de `build/paquetes` del PC (del 06/12) llevaban la
  configuración vieja (`nginx.conf`, `php.ini`, `php-fpm.conf` y los
  `.servicio`): para la imagen se han rehecho los `.H64P` con la de ahora,
  sin recompilar.

DeepSeek (abogado del diablo) sobre lo de `local`: *hecho caso* a que «la
misma subred» de un VPS con IP pública son otros clientes de Internet: el
paso 6 lo dice («en un VPS, NO; ahí, la 1»). *No aplica*: el reenvío de
VirtualBox va a 127.0.0.1 (lo dice el LEEME: solo este ordenador); el
prototipo de `desde_valido` está en `ayudante.h`; `arg()` nunca da NULL; el
Panel no va por el 443. *Queda, como antes*: `a_ajustes` no mira si
`asegura_puerto` pudo cambiar el cortafuegos (lo apunta en el registro).

Queda: al crear la primera cuenta, SSHD no se para en 10 s y el gestor le
manda SIGKILL (sale en la consola, en medio del paso 2; no rompe nada).

### 16.6 La revisión de DeepSeek (abogado del diablo, 07/12/2026)

Sobre la primera entrada (`primera.c`, el 2FA y `entrar.c`). **Hecho caso**:

- *La ventana entre crear la cuenta y cerrar SSH a las contraseñas*: ahora
  ENTRAR pone `sshd_contrasena=no` **antes** de crear la primera cuenta (si no
  se puede, no la crea).
- *El paso 7 no es de una pieza*: al empezar sin marca, el Panel se para
  (`desactiva`) por si una vez anterior llegó a ponerlo en marcha; si algo del
  paso 7 sale mal, **no hay marca** y el Panel se para otra vez.
- *El base64 de la llave, laxo*: ahora, exactamente 68 letras (la llave
  ed25519 entera, nada detrás). **Sin «=»**: DeepSeek pedía «un = al final», y
  con eso no valía ninguna llave de verdad (51 octetos son 68 letras justas;
  lo vio la prueba, 16.5).
- *Seguir con un 2FA que ya había sin probarlo*: solo con un código bueno de
  ahora.
- *Nombres de archivo de la memoria con secuencias de la consola*: lo que no
  se imprime sale como «?».

**No hecho caso, y por qué**:

- *La llave se guarda en el paso 3 (antes de acabar)*: es la del que está
  delante de la consola; con ella entra él. No abre nada a nadie más.
- *Sin nginx se abre igual el puerto del Panel*: PANELD solo escucha en
  su socket de Unix (desde el 07/12; antes, 127.0.0.1:8090); sin nginx, en el 8443 no hay nada (el cortafuegos lo deja
  pasar y nadie contesta).
- *Enlaces simbólicos y TOCTOU en authorized_keys, la marca, pendiente.txt y
  las memorias USB*: la casa y las memorias son FAT (sin enlaces), y
  `/casa/.hispa` solo la lee y la escribe uid 0 (lo niega el núcleo).
- *Los paquetes sin SHA-256*: `ACTUALIZAR instala-cd` sí lo mira (contra
  `/PAQUETES.TXT`, del sistema).
- *El secreto en la pantalla*: es lo que hay que hacer para darlo de alta; no
  va al registro (la guía manda lo de dentro a `primera.log`, y el secreto
  va solo a la pantalla).

### 16.7 Lo que queda, y las preguntas para Carlos

- Hecho (07/12): los valores del Panel decididos (8443, solo Tailscale, el
  código de alta de 15 minutos, la huella, `panel.DOMINIO`) y el nombre del
  equipo en el núcleo.
- **`panel.DOMINIO` con Let's Encrypt, de verdad**: la prueba llega hasta
  pedirlo sin red (no sale, y sigue pendiente). Con un dominio de verdad
  apuntando al servidor, no se ha probado en esta rama.
- **`link` (la llamada 86)** no está en el núcleo: al crear una web, el Panel
  la intenta para guardar el `sitio.conf` de antes y sigue por la otra vía
  (copiar); en la consola sale el aviso de «llamada que Hispa-64 aún no
  tiene». No rompe nada.
- **ACTUALIZAR del sistema** baja la imagen de siempre (con el escritorio
  entero) también en un Hispa-Servidor: falta un catálogo por edición.
- Preguntas (con la propuesta): ¿**dominio de verdad** para la imagen de
  prueba? (propuesta: ninguno; el que ponga cada uno en el paso 4); ¿**el
  puerto del panel**? (8443, lo decidido); ¿**abrirlo a Internet**? (no por
  omisión: solo Tailscale; abrirlo es una opción aparte con «SI»);
  ¿**panel.DOMINIO**, sí o no por omisión? (propuesta: no; con el Panel solo
  por Tailscale, el nombre público no llega al 8443).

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

## 19. La auditoría del 07/12/2026, fusionada y probada en QEMU (Claude 2)

`seg-servidor` (Claude 1, 5c9b466b: SSHD, HORAD, el gestor, SEGURIDAD, TLS,
ML-KEM, el catálogo, el núcleo y el Panel P1 + M1-M6) va fusionada en
`hispa64-servidor` (a07af9ec). Sin conflictos de texto: el commit fd641ba3
(«SERVICIO sin ADMIN lee /tmp...» y «nginx -s reload») ya estaba en la base de
`seg-servidor`, y lo de Claude 1 iba encima: el estado del gestor fuera de
`/tmp` (nombre abstracto con SO_PEERCRED) y la recarga suave del nginx del
panel solo tras comprobar su BLAKE2b. El SSHD nuevo necesita el núcleo nuevo
(PR_SET_NO_NEW_PRIVS de verdad): van juntos en la rama.

Después, `seg-servidor-r` (los mismos 9 arreglos rebasados sobre aac02069,
más cb9e6e85 y dfdc5c28) va fusionada también (abf53350 y f54aeaae). Lo de
cb9e6e85 (caduca= a 90 días, la serie inicial obligatoria, HORAD +1094/+1095)
ya estaba hecho aquí de forma equivalente: los conflictos eran esas mismas
líneas y se quedó lo de esta rama, sin cambiar el árbol. dfdc5c28 entra
limpio: **execve no eleva si el uid efectivo es de servicio** (antes solo
miraba el real; A3), **SSHD nunca veta el /64 por el que se llega a este
equipo** (getsockname: su red y la de su router; B4) y **un veto de /64 dura
como mucho 1 h y no se dobla** (B6).

### 19.1 Decisiones de Carlos, en el código

- **`caduca=` del catálogo: 90 días** por omisión (`catalogo64.py firma ...
  --dias N`), **7 de margen** pasada la fecha, y **ACTUALIZAR avisa cuando le
  quedan menos de 30** (con los 90, desde el día 60). `firmacat_vigente`
  devuelve 2 para ese aviso. Al firmar, `catalogo64.py` dice el calendario.
  El calendario para Carlos: `firma/LEEME.TXT` apartado 9 y HISPA-64.md §29.
- **La serie inicial es obligatoria** en la imagen del usuario
  (`SERIE_CATALOGO=` o `CATALOGO_PUBLICADO=`); sin ella `imagen.sh` no la hace,
  salvo las de pruebas (MODO prueba o `CLAVE_PQ_PENDIENTE=1`).
- **panel.DOMINIO no se ofrece por omisión**: la primera entrada lo pregunta
  con «no» por omisión (ya era así en el código; queda decidido).

### 19.2 Lo abierto del P1, cerrado

Ver PANEL.md §8.1: los `server` de las webs los escribe el ayudante (uid 0)
en `/casa/.conf/nginx-webs/` con sus ajustes en `/casa/.hispa/panel/webs/` y
su BLAKE2b comprobado antes de cada recarga; el núcleo reserva el 8443 y el
8089 para el uid 150 (`reserva=PUERTO/tcp:UID` en `/dev/cortafuegos`,
`cf_reserva` en SEGURIDAD; TCP y UDP; EACCES para los demás); PANELD ya no
escucha en 127.0.0.1:8090 (solo con `--puerto`, en las pruebas). DeepSeek lo
revisó (PANEL.md §8.1): 5 arreglos más, 2 que no aplican y 4 bajos a
sabiendas.

### 19.3 Lo que salió al probarlo en QEMU

La parte `panel-pila` ahora lleva **PHP-FPM de verdad** (con el `.servicio`,
`php-fpm.conf` y `php.ini` del repositorio: `PHP_INI_SCAN_DIR`), el puerto 80,
el `webs/_panel` de antes y una web de antes con su `sitio.conf` dentro, y un
reto de acme en la carpeta del nginx del panel. Espera a que el ayudante
escuche y a que el gestor tenga `nginx-panel` en marcha. Comprueba: el reto
por el 80 → 127.0.0.1:8089 → nginx del panel; la web de antes servida desde
`.conf/nginx-webs`; crear webs con PHP (`nginx -t` de las dos
configuraciones); el `open_basedir` de cada web por `[PATH=]`; que desde PHP
no se lee otra web ni su `server`; y que **desde PHP, escuchar en el 8443 o
el 8089 da EACCES** (en otro puerto, sí). Las pruebas cogen el `nginx.conf`
del repositorio, no el del paquete construido.

### 19.4 La batería entera sobre la fusión (f54aeaae)

En el PC de Albinyana: **622 bien, 3 mal** (antes, 564/1). Ninguno de lo
nuevo: «el registro» (viejo, igual con 2edbc396), «los vetos» (de tiempo:
la parte qemu repetida dos veces da 28/0) y el escritorio con cuentas de la
etapa 13 (las teclas con el PC cargado). Detalle en HISPA-64.md §75.

**El fallo que solo se veía en QEMU**: la configuración del nginx del panel
salía **cortada** (`jb_fmt` cortaba en silencio a 2047 octetos y ese texto es
más largo): nginx-panel no arrancaba nunca («unexpected end of file»). En el
anfitrión no se veía porque allí NGINX es de mentira. Arreglado en `jb_fmt`
(sin tope; vale para todo el Panel) y la prueba del anfitrión mira ya que la
configuración esté entera (acaba en «}», llaves que cuadran, el 8089).

## 20. Hispa-Servidor en un VPS (Hetzner Cloud cx23), 23/12/2026

*(Rama `h64srv-virtio`, sobre `hispa64-servidor`.)* Que Hispa-Servidor se
instale y arranque en un VPS normal de KVM. El candidato, un **Hetzner Cloud
cx23**, cuyo hardware se miró desde su sistema de rescate:

- QEMU **q35** (8086:29c0), **SeaBIOS** (arranca por la BIOS), 2 vCPU AMD
  EPYC-Rome, 4 GB, x2APIC, ACPI de BOCHS, HPET y MCFG;
- **todo virtio, solo por la forma de hoy** (virtio 1.x, revisión 1, sin
  puertos), cada aparato detrás de su **puerto raíz de PCIe** (1b36:000c,
  00:02.0 a 00:03.0, uno por bus), con BAR de 64 bits y MSI-X;
- el disco, **virtio-scsi** (1AF4:1048, bus 06) con un «QEMU HARDDISK» de
  38,1 GB, sectores de 512; GPT con BIOS-boot (1 MB) y una EFI de 256 MB;
- la red, **virtio-net** (1AF4:1041, bus 01): por DHCP, la IP en **/32**
  (máscara 255.255.255.255) y la puerta **172.31.1.1, fuera de la subred**
  (quizá con la opción 121); IPv6, un **/64 fijo** con la puerta **fe80::1**;
- además: AHCI (solo el DVD), xHCI, virtio-vga (la consola web del
  proveedor), virtio-rng, virtio-console y el globo.

**Antes** (el núcleo de `hispa64-servidor` en una máquina igual en QEMU):
«virtio-net: no se pone en marcha: sin la forma de siempre (legacy: sin
puertos en una BAR)», «Red: 0 tarjetas» y ningún disco (solo el DVD). Ni red
ni disco: no se podía ni instalar.

### 20.1 Lo que se ha hecho

En el núcleo (HISPA-64.md, sección 76; sala limpia, de la norma de OASIS
virtio 1.x y de SCSI):

- **el transporte de virtio por la forma de hoy** (`vtrans64.cas`), con la
  de siempre detrás;
- **virtio-net** por las dos formas (`virtio64.cas`, rehecho), pidiendo solo
  lo que usa (MAC y STATUS);
- **virtio-scsi y virtio-blk** (`vdisco64.cas`): discos «virtio0»... de
  Discos64, como NVMe y AHCI: INSTALAR, el arranque de lo instalado,
  ACTUALIZAR y los sistemas de archivos van igual;
- **DHCP**: la /32 con la puerta fuera de la subred ya iba (la ruta por
  omisión no mira la subred y la puerta se pregunta por ARP en el enlace); se
  añade la **opción 121** (rutas sin clase: si viene, manda sobre la 3);
- **`ip6=DIR/64[,PUERTA]`**: IPv6 fija (la puerta, fe80::1 por omisión);
- **la casa crece** sola en un disco mayor que su GPT (la imagen volcada en
  el disco de 38 GB), e INSTALAR deja la casa de un disco virtio lista para
  crecer hasta 256 GB.

En los programas:

- **SSHD sin cuentas, en lo instalado de la edición servidor** (con
  `/sistema` y PANEL, y la primera entrada por hacer: lo mismo que mira
  ENTRAR): con una llave de `/casa/.ssh/authorized_keys` (la que se deja
  desde el rescate), la sesión
  **no es un intérprete de uid 0** sino **ENTRAR**: crea la primera cuenta y
  sigue con la primera entrada guiada, igual que en la consola. Las órdenes
  sueltas («exec») y sftp, no: «SSHD: aún no hay ninguna cuenta. Entre sin
  orden (ssh -t) para crear la del administrador.» Al crear la cuenta, la
  casa de antes (con su `.ssh`) pasa a ser suya: la guía dice «ya tiene 1
  llave». Sin `/sistema` (arrancado por multiboot, las pruebas «qemu» de
  este archivo), lo de siempre: la casa de un solo usuario, uid 0 con la
  llave. *(La primera versión lo hacía en toda la edición servidor sin
  cuentas, y la parte «qemu» de `pruebas_servidor.sh`, que entra así, salió
  con 15 mal: corregido antes de entregar.)*
- **`imagen_vps.sh ISO SALIDA [TAMAÑO]`**: la imagen de disco ya instalada.
  Arranca la ISO de la edición servidor en QEMU como un cx23 (q35, SeaBIOS,
  virtio-scsi solo de hoy detrás de un puerto raíz) y hace la instalación de
  verdad (INSTALAR desde el menú del CD, el disco entero). Deja
  `hispa-servidor-vps.img` (4 GB, disperso: unos 275 MB ocupados),
  `hispa-servidor-vps.img.xz` (unos 27 MB) y `SHA256SUMS`. La imagen: GPT
  con 1 BIOS-boot (EF02, el core.img de GRUB), 2 EFI (EF00), 3 HISPA64 (el
  sistema, ranuras A y B, con los paquetes del CD) y 4 CASA (FAT32). Arranca
  por la BIOS (el boot.img en la MBR protectora y el core.img con biosdisk:
  **solo usa el int 13h del firmware**, no sabe de NVMe, AHCI ni virtio) y por
  UEFI. Sin cuentas: la primera entrada guiada, en el VPS.

### 20.2 El procedimiento: volcar la imagen desde el sistema de rescate

Para cuando se ensaye en el cx23 (no se ha tocado: lo hará Carlos o quien él
diga). **La imagen de este ensayo es de pruebas**: la ISO se hizo con
`CLAVE_PQ_PENDIENTE=1` (sin la clave ML-DSA-65 de las actualizaciones;
apartado 11.x): sirve para ensayar el volcado y el arranque, no para un
servidor de verdad ni para darla a nadie. Por eso `imagen_vps.sh`, con una
ISO así, la llama **`hispa-servidor-vps-ENSAYO.img`** y deja a su lado
`LEEME-ENSAYO.TXT` («DE ENSAYO: NO PARA PRODUCCIÓN», en `SHA256SUMS`). La de
verdad, con la ISO firmada (sin «-ENSAYO»). Lo que se necesita:
`hispa-servidor-vps-ENSAYO.img.xz` (en la de verdad, sin «-ENSAYO») y
`SHA256SUMS` (de `imagen_vps.sh`), una llave **ed25519** (SSHD solo sabe
esas). Abajo, el nombre de la de verdad.

1. **En la consola de Hetzner Cloud**: el servidor, «Rescue» → «Enable rescue
   & power cycle», con el sistema `linux64` y **la llave ed25519** elegida
   (así se entra al rescate, y la misma llave sirve luego para Hispa). Apuntar
   la IPv4 y el /64 de IPv6 que da (pestaña «Networking»).
2. **Entrar en el rescate**: `ssh root@IPV4`.
3. **Comprobar el disco** (que es el que se cree, y su tamaño):

        lsblk -o NAME,SIZE,MODEL /dev/sda      # sda, 38,1 GB, QEMU HARDDISK

4. **Traer la imagen** (desde donde esté publicada; o con `scp` desde otro
   equipo a `/root`, que en el rescate es memoria: 27 MB caben) y comprobarla:

        cd /root
        # curl -fLO https://.../hispa-servidor-vps.img.xz
        # curl -fLO https://.../SHA256SUMS
        sha256sum -c --ignore-missing SHA256SUMS   # «hispa-servidor-vps.img.xz: OK»

5. **Volcarla en el disco entero** (borra lo que haya):

        xz -dc hispa-servidor-vps.img.xz | dd of=/dev/sda bs=4M conv=fsync status=progress
        sync
        partprobe /dev/sda; lsblk /dev/sda      # sda1 1M, sda2 100M, sda3 1G (sistema), sda4 2,9G (casa)

   **No arreglar la GPT** aunque `sgdisk`/`fdisk` digan que la copia de la
   tabla no está al final del disco: así sabe Hispa que el disco ha crecido
   y, al arrancar, lleva la tabla al final y **la casa hasta el final del
   disco** (si se arregla con `sgdisk -e`, la casa se queda en ~2,8 GB).
6. **(Para entrar por SSH) la llave, en la casa** (la misma del rescate):

        mount /dev/sda4 /mnt
        mkdir -p /mnt/.ssh
        grep '^ssh-ed25519 ' /root/.ssh/authorized_keys > /mnt/.ssh/authorized_keys
        umount /mnt

   Sin este paso, la primera entrada se hace por la consola web de Hetzner.
7. **(IPv6, si se quiere ya) la dirección fija**, en el sistema:

        mount /dev/sda3 /mnt
        echo 'set local_args="ip6=2a01:4f8:XXXX:XXXX::1/64"' > /mnt/boot/grub/local.cfg
        umount /mnt

   (el /64 de la pestaña «Networking», con `::1` detrás; la puerta, fe80::1,
   no hace falta decirla). Sin esto, solo IPv4.
8. **Reiniciar**: `reboot` (Hetzner quita el rescate tras un arranque). Arranca
   por la BIOS desde el disco virtio-scsi; la IPv4 por DHCP.
9. **La primera entrada guiada**:
   - **por SSH** (con el paso 6): `ssh -t admin@IPV4` (el nombre da igual: aún
     no hay cuentas). Sale «Bienvenido a Hispa-Servidor» y los 7 pasos: la
     cuenta del administrador, el 2FA, la llave («ya tiene 1 llave»: Intro),
     solo con llave, el nombre y el dominio, los paquetes, desde dónde el
     Panel, el resumen. Al acabar se reinicia; luego, `ssh CUENTA@IPV4`.
   - **o por la consola web** de Hetzner (el mismo recorrido, pegando la llave
     en el paso 3).
   - **El Panel, en un VPS: la opción 1 (solo por Tailscale)**. La 2 («la red
     de casa») NO: en un VPS, sus vecinos de red contarían como de casa (la
     guía lo dice).
10. **Si algo va mal**: otra vez el rescate y, con la casa montada
    (`mount /dev/sda4 /mnt`), lo que dijo el sistema está en
    `/mnt/.hispa/registro/`; la imagen se puede volcar otra vez (paso 5).

### 20.3 Las pruebas

*(Tras la revisión de Claude 1, 20.5: todo otra vez con el núcleo y los
programas de la rama, en el PC, 23/12/2026 por la mañana: virtio **19/0**,
VPS **26/0**, servidor «qemu edicion» **50/0**, discos **16/0**.)*

**`nucleo64/pruebas_virtio64.sh T`** (multiboot; el núcleo de la rama; en el
PC, 23/12/2026): **19 bien, 0 mal**. Lo que mira, en HISPA-64.md, sección 76;
las cifras:

| Máquina | Lo que sale |
|---|---|
| Hetzner imitada, 1 CPU, 1 GB | virtio-scsi 06:00.0 1AF4:1048 (virtio 1.x), una cola de 128, MSI-X; 3 discos (112 MB, 184 MB, 16 MB); a pelo y entero (236 MB/s) y a la vez; ARCHIVOS en los 7 volúmenes de prueba; fsck.fat, bien. virtio-net 01:00.0 1AF4:1041, DHCP |
| Hetzner imitada, 2 CPU, 4 GB | lo mismo (288 MB/s) |
| virtio-scsi de transición (q35) | 1AF4:1004 (virtio 1.x), MSI-X (292 MB/s) |
| virtio-scsi de siempre (`disable-modern=on`, pc) | 1AF4:1004 (la forma de siempre), cola de 256, mirando la cola |
| virtio-scsi sin MSI-X (`sinmsix`) | la INTx de la GSI 22 del `_PRT` (243 MB/s) |
| virtio-blk solo de hoy, detrás de puertos raíz | 3 aparatos 1AF4:1042 (virtio 1.x), el primero en 01:00.0, MSI-X (242 MB/s) |
| virtio-blk de transición (pc, 1 CPU) | 1AF4:1001 (virtio 1.x), MSI-X (209 MB/s) |
| virtio-blk de siempre (q35) | 1AF4:1001 (la forma de siempre), INTx de la GSI 22 (225 MB/s) |
| sectores de 4096 (scsi y blk) | los 3 discos de 4096; el crudo, los mismos octetos que con 512 |
| virtio-net de transición y de siempre | DHCP |
| la red de Hetzner (`red_hetzner.py`) | IP 178.105.79.33/32, puerta 172.31.1.1: 3 ecos a 1.1.1.1 por la MAC de la puerta, 1 ARP; pide la 121 |
| la misma, con la 121 y una opción 3 falsa (10.9.9.9) | la ruta, la de la 121 (la 3, no): «puerta 172.31.1.1 (de la opción 121)» |
| la 121 solo con 172.31.1.1/32 (sin ruta por omisión) y la 3 de verdad | sin puerta, y lo dice: «puerta 0.0.0.0 (la opción 121, sin ruta por omisión: sin puerta, aunque venga la 3)»; 5 pings de fuera sin respuesta |
| la misma, con `ip6=2a01:4f8:1c1e:8f2a::1/64` | además, 3 ecos de IPv6 a 2a00:1450:4001::1 por la MAC de fe80::1 (preguntada por ND) |

**`nucleo64/pruebas_vps64.sh T ISO`** (la ISO de la edición servidor; en el
PC, con la ISO hecha con el núcleo de la rama): **26 bien, 0 mal** (eran 13; las
13 nuevas, de la revisión: la imagen de ensayo, S-1 ×2, S-2, S-3, S-4, los 5
cortes de C-1, C-2 y C-4):

- `imagen_vps.sh` (81 s; `hispa-servidor-vps-ENSAYO.img`, con su `LEEME-ENSAYO.TXT`): «INSTALAR: instalado en virtio0: sistema
  /virtio0p3, casa /virtio0p4, …, edición servidor»; 4 GB (275 MB ocupados),
  el .xz de 27 MB. La GPT: 1 BIOS (EF02, 1 MB), 2 EFI (EF00, 100 MB), 3
  HISPA64 (1 GB), 4 CASA (2,9 GB, FAT32 de cúmulos de 16 KB con las FAT para
  256 GB); fsck.fat, bien.
- volcada en un disco de 38 GB, en la máquina de Hetzner imitada (q35,
  SeaBIOS, 2 CPU, 4 GB, puertos raíz, virtio-scsi y virtio-net solo de hoy,
  virtio-vga, xHCI, virtio-serial, el globo y virtio-rng): **arranca por la
  BIOS del disco virtio-scsi** («servidor rapido sistema=… ranura=A»); **la
  casa crece**: «de 2,8 GB a 36,9 GB» (la partición) y «de 2,7 GB a 36,7 GB»
  (el FAT32);
- sin cuentas, con la llave dejada en la casa, una orden suelta por SSH no se
  ejecuta («SSHD: aún no hay ninguna cuenta…»);
- **la primera entrada guiada por SSH** (`guia_ssh.py`, `ssh -tt`): la
  cuenta, el 2FA, «ya tiene 1 llave», solo con llave, el equipo, nginx y php
  del CD (con acme), el Panel desde la red de casa (en QEMU, por `hostfwd`),
  y reinicia; tras reiniciar, SSH con la llave como la cuenta nueva, nginx,
  php-fpm, panel, nginx-panel y sshd en marcha, y el Panel contesta por HTTPS
  (HTTP 200);
- tras apagar: la casa, de 36 GB, con la GPT al final; fsck.fat, bien;
- otra copia, sin llave: **la primera entrada por la consola** (el teclado
  español de QEMU: «Luis Peña», la llave pegada); tras reiniciar, lo mismo;
- la misma imagen **por UEFI** (OVMF) del disco virtio-scsi, y **en
  virtio-blk** por la BIOS y por UEFI: arranca, la casa crece y llega a la
  primera entrada;
- lo de la revisión (20.5): antes de la guía solo cortafuegos, hora y sshd, y
  solo contesta el 22 («SSH-2.0-Hispa64_1.0»; 80, 443 y 8443, nada); dos
  ENTRAR a la vez, una cuenta; la llave de antes, fuera de `/casa/.ssh`, y
  la cuenta no puede volver a ponerla; con el archivo de cuentas roto o
  quitado, «Connection closed»; los 5 cortes de luz (la GPT bien, la casa de
  36 GB, el arranque y su copia iguales, fsck.fat bien); la cabecera de la
  GPT con tamaño 0x7FFFFFF0 y la casa con fsz = 0: ni parada ni escritura.
  **El corte 4 encontró un fallo de verdad**: `repara_copia` ponía bien la
  copia del arranque, pero la caché de bloques tenía aún el bloque de 4 KB
  de los sectores 0-7 de antes y, al guardar el FSInfo con el diario, volvía
  a escribir la copia vieja (fsck.fat: el arranque y su copia distintos). Arreglado (`cb_olvida` tras
  escribir), y la tanda entera otra vez: 26/0.

**Lo de antes, sin cambios** (en el PC, con el núcleo y los programas de la
rama, ya con lo de la revisión): `pruebas_servidor.sh T "qemu edicion"` **50 bien, 0 mal** (la parte «qemu», sin `/sistema`: SSHD sin cuentas da uid 0 con la llave, como siempre; «edicion»: la ISO, INSTALAR a un NVMe por la BIOS, el arranque por UEFI, la primera entrada por la consola, el Panel con 2FA, la e1000);
`pruebas_discos64.sh` (NVMe, SATA por AHCI y la memoria USB, con DISCOS) **16 bien, 0 mal**.

### 20.4 Lo que no se ha podido probar, y lo que queda

- **La máquina de verdad**: todo es en QEMU imitando el cx23 (la misma
  versión de virtio y la misma disposición de PCI que dio el rescate; QEMU
  10.2 en el PC, 8.2 en el VPS). El volcado en el cx23 (20.2) está por
  ensayar.
- La consola web de Hetzner es virtio-vga: Hispa usa el modo que deja la BIOS
  (VGA/VBE), como en QEMU con `-device virtio-vga`; el teclado de esa consola
  (PS/2 o USB por el xHCI) no se ha visto de verdad.
- El servicio de metadatos de Hetzner (169.254.169.254: la llave SSH, el
  nombre, IPv6) no se lee: la llave se pone a mano (20.2, paso 6) y la IPv6
  con `ip6=` (paso 7). Leerlo (como cloud-init) sería lo siguiente.
- virtio-blk y virtio-scsi con una sola cola y una petición a la vez.
- virtio-rng no se usa (el azar ya tiene RDRAND/RDSEED).
- **La capacidad del disco se lee una vez** (al ponerlo en marcha): si el
  proveedor agranda el disco con la máquina encendida (virtio-blk avisa con
  un cambio de configuración; virtio-scsi, con un «capacity data has
  changed»), no se ve hasta reiniciar; al reiniciar, la casa crece sola
  (Casa64.crece). No se atiende el aviso en caliente.

### 20.5 La revisión de Claude 1 (23/12/2026): lo arreglado y lo que se pregunta

**S-1. El archivo de cuentas que no se lee no es «sin cuentas».** Antes,
`cu_lee` < 0 (sin archivo, o que no se puede leer) era lo mismo, y en lo
instalado de la edición servidor llevaba a la rama de siempre: uid 0 con la
llave de `/casa/.ssh`. Ahora: `cu_lee` da -1 con su errno también si la
lectura falla a medias (`ferror`: una carpeta en su sitio, un fallo del
disco; nunca ENOENT); y SSHD (`conexion()`), en lo instalado de la edición
servidor (`instalado_servidor()`: edición servidor, `/sistema`, sin `-k`),
**cierra la conexión** si el error no es ENOENT, o si es ENOENT pero la
primera entrada ya se hizo (`/casa/.hispa/primera-entrada.txt`) o no toca
(`sin_cuentas_servidor()` falso): «el archivo de cuentas no se puede leer: no
entra nadie» en el registro. Solo «sin archivo y la primera entrada por
hacer» lleva a ENTRAR (nunca a un intérprete de uid 0). Fuera de lo instalado
(multiboot, las pruebas «qemu»), lo de siempre. Un archivo que se lee pero sin
ninguna línea buena da 0 cuentas: nadie entra (cu_busca no encuentra a
nadie). La prueba (`pruebas_vps64.sh`, 3): tras la primera entrada, desde
fuera, el archivo de cuentas cambiado por una carpeta, y luego quitado, con
la llave puesta otra vez en `/casa/.ssh/authorized_keys`: ni «admin» con esa
llave ni la cuenta entran.

**S-2. La llave de antes de las cuentas.** Al crear la primera cuenta,
`casa_migra` pasa la casa de antes (con su `.ssh`) a `/casa/CUENTA`: la llave
ya no está en `/casa/.ssh`. Si quedara (no se pudo mover), ENTRAR la aparta:
`rename` a `authorized_keys.usada`, y lo dice («ENTRAR: /casa/.ssh/authorized_keys
(la llave de antes de las cuentas), apartada»). **¿Quién puede escribir en
`/casa/.ssh` con cuentas?** Solo uid 0. En `vfs64.cas`, `vfs_permiso` →
`clase_casa`: `/casa` es la clase 1 (escribir: EACCES a todos menos uid 0),
`/casa/.ssh` la 2 y lo de dentro la 3, con dueño 0 (no es la carpeta de
ninguna cuenta: `dueño_trozo`), así que escribir da EACCES a toda cuenta
(también a un administrador sin ADMIN) y a los uid de servicio (que además no
escriben fuera de `/dev` y de lo suyo, `es_uid_servicio`, ni siquiera sin
cuentas). Sin cuentas, solo uid 0 (los de servicio, no). Y **SSHD no mira
esa llave nunca con cuentas** (`llave_vale`: `/casa/.ssh/authorized_keys`
solo con `n_usuarios < 0`) **ni si el archivo de cuentas falla** (S-1: se
cierra antes). La prueba: tras la guía, `/casa/.ssh/authorized_keys` no está
(ni dentro ni en el disco, con mtools), sí en `/casa/anamaria/.ssh`; y
«anamaria» (uid 1000) no puede `creardir /casa/.ssh` ni escribir
`/casa/.ssh/authorized_keys`.

**S-3. Dos ENTRAR a la vez (SSH y la consola).** La primera cuenta la crea
el núcleo (`cu_nucleo(2)` → `Casa64.casa_migra`), que ahora va **bajo un
mutex** (`migra_m`): la segunda espera, y luego ve `/casa/.hispa/usuarios` y
devuelve EEXIST (ya lo hacía si no hay una migración a medias); ENTRAR dice
«La primera cuenta ya se ha creado (en otra sesión): entre con ella.» y vuelve
a pedir usuario. (Un O_EXCL sobre el archivo de cuentas no bastaba: la
migración mueve la casa antes de escribirlo; el mutex cubre la migración
entera.) La prueba: con la guía por SSH ya en el paso 2, la consola escribe
otra cuenta («Pepe Consola»): sale ese aviso y en la base solo está
«anamaria».

**S-4. Lo que escucha antes de la primera entrada.** Arrancan solo
**cortafuegos** (abre solo el 22/tcp), **hora** (cliente de NTP: no escucha)
y **sshd** (el 22). El Panel, su ayudante y cron tienen `arranque=no` hasta
el paso 7 de la guía; nginx y php-fpm aún no están instalados (los pone el
paso 6). En el ensayo anterior, «el Panel contesta por HTTPS» se miró
**después** de la cuenta, la guía y el reinicio. La prueba nueva, antes de la
guía: las líneas «servicios: «X» arranca» son exactamente cortafuegos, hora y
sshd, el 22 da «SSH-2.0-Hispa64…», y el 80, el 443 y el 8443 (por `hostfwd`)
no contestan nada.

**V-1** `busca_moderno`: la capacidad tiene que caber, `p + largo_cap ≤
0x100`. **V-2** `pon_trozo`: con las 32 ventanas puestas, falla (antes
volvía a poner la BAR entera). **V-3** `pon_ctl` (vdisco64) y los fallos:
`suelta_ctl` devuelve lo reservado (colas, páginas, la tabla) y
`vt_abandona` pone FAILED, reinicia el aparato y le quita el bus master;
la memoria de una cola solo se suelta si el reinicio se vio hecho (si no, el
aparato aún podría escribir en ella: se queda sin soltar). **V-4** `scsi()`:
un plazo **total** de 30 s por petición (los reintentos de UNIT ATTENTION y
BUSY caben dentro: `x.plazo_fin`), no 20 × 30 s con el mutex tomado. **V-5**: la
capacidad se lee una vez (20.4).

**C-1. La casa que crece y los cortes de luz.** `gpt_creció` ya no lee otra
vez la firma: usa lo que `lee_gpt` validó (los CRC de la cabecera y de las
entradas): dónde estaba la cabecera buena (`dk_gpt_lba`) y dónde dice que
está la otra (`dk_gpt_otra`). Crece solo si la buena es la de delante (LBA 1)
y su copia está antes del último sector. `gpt_agranda` vuelve a comprobar los
dos CRC de lo que lee antes de escribir. El orden de escritura:

| Paso | Qué se escribe | Si la luz se va justo después |
|---|---|---|
| 1 | las entradas de la copia, al final del disco | la de delante, la de antes, vale; su copia, donde estaba: al arrancar, crece otra vez |
| 2 | la cabecera de la copia (último sector) | igual: lee_tabla toma la de delante (vale) y se hace otra vez |
| 3 | la cabecera y las entradas de delante, **en una sola escritura** (LBA 1 a 33) | la GPT nueva, entera; la partición ya es grande y el FAT32 no: Casa64.crece lo agranda al arrancar (no depende de `gpt_creció`). Si esta escritura quedara a medias, la de delante no valdría (su CRC) y se toma la copia, ya nueva |
| (Casa64) antes del 4 | los libres del FSInfo, a «no se sabe» (0xFFFFFFFF) | siempre vale: Fat64 los cuenta al montar |
| 4 | el sector de arranque del FAT32, con el tamaño nuevo | la copia (sector 6) dice el de antes: al arrancar, `repara_copia` la pone igual («la copia del arranque … puesta al día») |
| 5 | la copia del arranque (sector 6) | todo nuevo; los libres los cuenta Fat64 |
| 6 | los libres de verdad, en el FSInfo | — |

Las entradas de la FAT de los cúmulos nuevos ya están a cero (se mira antes
de tocar nada). La prueba (`pruebas_vps64.sh`, 6): para cada paso del 1 al 5,
la opción `prueba=cortecasaN` (en `/boot/grub/local.cfg` del sistema) deja el
núcleo parado en seco tras ese paso («prueba: corte de luz tras el paso N»),
QEMU se mata con `kill -9` (lo escrito, escrito, como en el disco), y se
arranca otra vez sin la opción: la GPT bien (`sgdisk -v`), la casa de 36 GB
con su FAT32 igual de grande (el arranque y su copia iguales) y `fsck.fat`
bien. *(Lo que no imita: una caché de escritura del disco que pierda lo ya
confirmado; virtio-blk/scsi de QEMU con `cache=writeback` lo guarda en el
anfitrión.)*

**C-2** `gpt_agranda` ya no se fía de la firma: antes de tocar nada exige
el tamaño de la cabecera entre 92 y 512 (el CRC no lee fuera del sector:
antes, con un tamaño enorme en el disco, leía memoria del núcleo), los dos
CRC buenos y que sea la de delante que validó `lee_gpt` (`dk_gpt_lba = 1`).
Vale igual para la memoria USB (Casa64.crece llama a `gpt_agranda` sin
`gpt_creció` en una USB: la guarda está en `gpt_agranda`). Prueba
(`pruebas_vps64.sh`, 7): la cabecera de delante con tamaño 0x7FFFFFF0 y la
copia buena al final: arranca con la copia, sin parada, y la GPT no se toca
(sectores 0-33 y los 33 últimos, iguales byte a byte). **C-3** Y coherente:
la cabecera en el LBA 1, su copia donde dijo al arrancar (`dk_gpt_otra`,
antes del final), primer utilizable ≥ 34 y ≤ último, último + 33 ≤ la copia
de antes; la entrada de la casa acaba donde la tiene Discos64 y está dentro
de lo utilizable; ninguna empieza detrás. **C-4** El montaje (Fat64) ya
rechaza fsz = 0 y nf = 0 (y nf > 4); como `crece` vuelve a leer el sector de
arranque (y en un FAT16 el fsz de 32 bits no está), se guarda también ahí:
sectores de 512, FAT32 (fsz16 = 0 y sin raíz fija), fsz ≥ 1, 1 ≤ nf ≤ 4,
reservados ≥ 1, spc potencia de 2. Prueba (7): la casa con fsz = 0 en el
arranque y su copia: no se monta, nada crece, sin parada. **C-5** Ahora se
mira a cero lo nuevo de **todas** las FAT (Fat64 escribe en todas y lee la
primera o la activa; fsck y otros sistemas miran también la segunda). Y
**`gpt_creció` vale para cualquier disco** (NVMe, SATA, virtio) cuya casa
sea la última partición de su GPT: es **querido** (un disco clonado a otro
mayor, o un disco virtual agrandado, gana el sitio solo, como la memoria
USB); solo la casa de Hispa (la partición que se monta como `/casa`), nunca
otra, y nunca si la copia de la GPT ya está al final (quien la «arregla» con
`sgdisk -e` decide no crecer).

**C-7 (segunda vuelta de Claude 1).** El arreglo de C-1 escribía la
cabecera y las entradas de delante de una vez desde `t + 3584`: una
dirección física **no alineada a 4 KB**. virtio la admite, pero `nvme_es`
pide la dirección alineada (con 5 páginas pone la lista de PRP con
desplazamiento 0xE00, que NVMe no admite): en un NVMe clonado a uno mayor la
casa no habría crecido nunca. Ahora `gpt_agranda` pide 16 páginas y monta
los 33 sectores en una zona alineada (`t + 40960`: la cabecera en el 0 y las
entradas en el 512) y escribe desde ahí. (AHCI y el xHCI de la memoria USB
admiten cualquier dirección, pero así va igual para todos.) Las demás
lecturas y escrituras de lo tocado (`gpt_agranda`, `Casa64.crece`,
`repara_copia`) van desde el principio de una página. Prueba
(`pruebas_vps64.sh`, 6 b): la imagen volcada en un **NVMe**, una **memoria
USB** (xHCI) y un disco **SATA** (AHCI) de 38 GB arranca y la casa crece
(GPT bien, fsck.fat bien); y los cinco cortes, en virtio-blk **y en NVMe**. Con
esto, `pruebas_vps64.sh` da **34 bien, 0 mal** (en el PC, 23/12/2026; y
virtio 19/0, servidor «qemu edicion» 50/0, discos 16/0, con el mismo núcleo).

**H-1 (el cx23 de verdad: 15 minutos sin ping ni 22 tras volcar).** Lo
medido: en QEMU, con un disco de 38 GB disperso, lleno (`fallocate`), sin
caché (`cache=none,aio=threads`) y lento (`throttling.iops-total=200`,
50 MB/s), el primer arranque —el que agranda la casa de 2,9 a 36 GB— tiene
el 22 contestando a los **9 s** (disperso) y a los **17-18 s** (lento): la
casa crece en 1-2 s, el GPT y el FAT32, y lo dice por la consola («Casa: la
partición … crece …», «Casa: el FAT32 crece …»). La red y SSHD no esperan a
nada más. Tampoco es DHCP (la espera más larga entre intentos es de 64 s).
Lo que sí deja el VPS **mudo 10 minutos** es **el veto de SSHD**: contaba
como fallo *cualquier* conexión acabada sin entrar (desde la auditoría del
07/12, también las cerradas antes del intercambio de claves), y con 5 en 10
minutos vetaba la IP en el cortafuegos del núcleo, que desde entonces no
deja pasar nada de ella: ni el 22 ni el ping (que además el cortafuegos de
serie no contesta). Mirar si el VPS ya contesta (un `nc -z`, `ssh-keyscan`,
o `ssh` con la llave del equipo de antes en known_hosts, que corta tras el
intercambio) son conexiones así: **reproducido en QEMU**, con 4 sondeos del
22 la 5.ª conexión ya no contesta y el puerto queda mudo los 600 s del veto.
Es la causa más probable de los 15 minutos del cx23 (el registro de SSHD de
allí, `ADMIN SERVICIO registro sshd`, lo diría: «…: N intentos fallidos:
vetada 600 s…»; no lo he mirado porque pide ADMIN). Lo arreglado (`sshd64.c`):
el monitor sabe si la otra punta ha pedido entrar (el hijo de la red le
avisa con el primer SSH_MSG_USERAUTH_REQUEST, y las preguntas de llave o
contraseña también lo dicen); un intento fallido de verdad o el tiempo
agotado pesan 4, una conexión cerrada sin pedir entrar pesa 1, y se veta con
`N × 4` (con lo de serie: 5 intentos, o 20 sondeos; el tope de 10 conexiones
por minuto desde una IP sigue). Y el veto **se dice por la consola** del
equipo (lo que ve la consola web de Hetzner): «SSHD: IP, vetada 600 s en el
cortafuegos (5 intentos fallidos en 12 s); no le contesta nada hasta
entonces (SERVICIO registro sshd)». De paso, otro fallo de SSHD que salió
al probarlo: los hijos acabados se recogían antes de esperar la conexión
siguiente y no después, así que una conexión que llegaba justo tras otra
recién cerrada encontraba su hueco aún ocupado («ya tiene 2 sin entrar: no
se atiende»); ahora se recogen también al llegar, y si aun así está lleno,
se espera hasta 0,3 s a las que ya se están cerrando. ¿Se repite en los arranques siguientes?
El crecimiento, no (la casa ya llena el disco: en QEMU el 2.º y el 3.º
arranque, SSH a los 20 s); los vetos viven en la memoria del núcleo y se
olvidan al reiniciar, así que solo vuelve a pasar si se vuelve a fallar.
Prueba (`pruebas_vps64.sh`, 3): 5 sondeos del 22 y 2 `ssh` con la llave del
equipo cambiada no vetan; 5 intentos con una llave que no vale, sí, y la
línea sale por la consola.

**H-2 (IFCONFIG sin IPv6).** `local.cfg` sí se lee: el `grub.cfg` de lo
instalado hace `source /boot/grub/local.cfg` y pasa `$local_args` al
núcleo (en el cx23, en `/sistema/boot/grub/grub.cfg`, y el `local.cfg` de 46
octetos está). Lo que faltaba era enseñarla: el núcleo no daba
`/proc/net/if_inet6` ni `/proc/net/ipv6_route` y IFCONFIG solo sabía de
IPv4. Ahora `red64.cas` da los dos (cada interfaz con su IPv6 global, la de
enlace —fe80:: de su MAC— y la ruta por omisión por la puerta IPv6), e
IFCONFIG dice «  IPv6 2a01:…::1/64 (global)», «  IPv6 fe80::…/64 (de
enlace)» y «puerta de enlace IPv6: fe80::1 (por eth0)». Prueba
(`pruebas_vps64.sh`, 3): `local.cfg` con `ip6=2001:db8:1:2::1/64` en la
partición del sistema del disco volcado; la línea de órdenes del núcleo lo
trae, la red lo pone («Red: eth0: IPv6 2001:db8:1:2::1/64 (fija, ip6=);
puerta fe80::1») e IFCONFIG lo enseña. Que llegue de verdad desde Internet
por IPv6 no se ha podido probar: ni este VPS ni el PC tienen IPv6. (Lo
que queda: en la consola, la línea «Red: eth0: IPv6 …» puede salir mezclada
con la del DHCP, que escribe otro hilo a la vez; es de la consola del núcleo
—no guarda las líneas enteras de dos hilos—, no de la IPv6, y la prueba mira
las dos mitades por separado.)

**H-3 (tras la guía por SSH, «Hispa-64: entrar» sin 2FA).** El 2FA es **del
Panel** (§«El Panel»: TOTP para entrar al Panel web); SSH entra con la llave
(o la contraseña, si se deja) y la consola con la contraseña, sin 2FA: es lo
querido. Lo que no era querido es que, en una sesión SSH, al acabar la guía
sin paquetes (no hace falta reiniciar) ENTRAR siguiera con su bucle de la
consola y pidiera «Usuario/Contraseña» en la misma sesión: entrar ahí era
entrar con contraseña por la puerta de la guía. Ahora SSHD, cuando da
ENTRAR sin cuentas, se lo dice (`HISPA_ENTRAR_SSH=1`) y ENTRAR, en cuanto
hay una cuenta, acaba: «ENTRAR: la primera entrada está hecha. Vuelva a
entrar con su cuenta y su llave: ssh NOMBRE@ESTE-EQUIPO», y la sesión se
cierra. Prueba (`pruebas_vps64.sh`, 4 b): la guía por SSH sin nginx ni php;
al acabar, la sesión se cierra sin «Hispa-64: entrar» ni «Usuario:».
Y (punto 1 de Claude 1) la guía ya no deja creer que el 2FA protege SSH o
la consola: el paso 2 se llama «el 2FA del PANEL (solo para entrar en el
Panel web)» y dice «Ojo: este 2FA es SOLO PARA EL PANEL. SSH entra con su
llave (paso 3) y la consola con la contraseña; ninguno de los dos pide este
código.»; el resumen, «SSH: solo con llave (sin 2FA).» y «2FA: solo para el
Panel (SSH y la consola no lo piden).»; y la línea de cambiarlo, «- el 2FA
del Panel: ADMIN PANEL 2fa CUENTA (Panel: Seguridad; solo el Panel)». La
prueba de la guía por SSH (`pruebas_vps64.sh`, 3) mira los cuatro textos.

**«salir» por SSH.** No apaga: en ORDENES `salir` es `exit_group` del
intérprete, así que por SSH cierra la sesión (solo el intérprete de la
consola sin cuentas, el primero del sistema, apaga el equipo al acabar). La
ayuda decía «se apaga el equipo» y hablaba de VirtualBox y de `/sata0p2`;
ahora: «salir [CÓDIGO] se acaba: cierra esta sesión (por SSH, o la de una
cuenta); solo el intérprete de la consola sin cuentas apaga el equipo», y
«Dónde guardar» habla de `/casa` y de `listar /`. Prueba
(`pruebas_vps64.sh`, 3): `salir` por SSH con terminal; otra sesión SSH
contesta después y QEMU sigue en marcha.

Con H-1, H-2, H-3 y «salir», `pruebas_vps64.sh` da **39 bien, 0 mal** (en
el PC, 23/12/2026); y virtio 19/0, servidor «qemu edicion» 50/0 (la prueba
de los vetos, con el arreglo de recoger los hijos) y discos 16/0, con el
mismo núcleo.

**N-1** `vi_recoge`: una tarjeta que devuelve más búferes de recibir de los
que tiene ya no deja la red muda sin decirlo: `averiada()` (FAILED,
reiniciada, sin bus master, fuera de uso) y «Red: virtio-net …: devuelve más
búferes de recibir de los que tiene: reiniciada y fuera de uso (sin red hasta
reiniciar el sistema)». **N-2** `vi_envía` lleva la cuenta **por búfer**
(`tx_dado[k]`): toma de la cola de lo usado QUÉ búfer devuelve la tarjeta
(uno no dado, descartado y contado; más de los dados, averiada) y envía por
uno libre. **N-3** `pon_tarjeta` (y «no caben más interfaces»): `vt_abandona`
antes de salir. Lo de la red (N-1 a N-3) es para una tarjeta que miente: no
hay forma de hacer mentir a la virtio-net de QEMU, así que **no tiene prueba
propia**; lo normal (enviar y recibir) sigue probado en todas las de
`pruebas_virtio64.sh`.

**D-1** Con la opción 121 sin ruta por omisión (0.0.0.0/0), no hay puerta
(la 3 no se mira: RFC 3442) y lo dice: «puerta 0.0.0.0 (la opción 121, sin
ruta por omisión: sin puerta, aunque venga la 3)»; con ella, «puerta X (de la
opción 121)». Prueba: `red_hetzner.py … 121sin` (la 121 solo con
172.31.1.1/32 y la 3 de verdad): la IP, sin puerta, y los pings de fuera sin
respuesta. **D-2** La puerta fuera de la subred: `ip64.cas`, `ruta()` (si el
destino no está en la subred de ninguna interfaz ni en un túnel, la primera
interfaz con IP, enlace y puerta: `salto := x.puerta`, sin mirar la subred)
y `ip_envía` → `sale_ip(i, salto, …)`, que pregunta la MAC del salto por ARP
en el enlace. Probado con `red_hetzner.py` (modo normal: /32 y puerta
172.31.1.1): 3 ecos a 1.1.1.1 por la MAC de la puerta tras 1 ARP.

**La imagen**: de una ISO con `CLAVE_PQ_PENDIENTE=1`, `imagen_vps.sh` la
llama `hispa-servidor-vps-ENSAYO.img(.xz)` y deja `LEEME-ENSAYO.TXT` («DE
ENSAYO: NO PARA PRODUCCIÓN»), los tres en `SHA256SUMS`.

### 20.6 La tercera revisión de Claude 1 (23/12/2026), y actualizar sin rescate

**Q-1 (la espera de 0,3 s con los huecos de una IP llenos).** La hacía el
único hilo que acepta, y antes del límite por minuto: una IP podía
entretenerlo. Ahora, tras `accept`, primero se recogen los hijos acabados y
se mira el límite por minuto (`demasiadas`); solo si la IP **no** pasa de él
y tiene sus 2 huecos llenos se espera, **como mucho 2 vueltas de 30 ms**
(recogiendo cada vez). Y la conexión que aun así no se atiende («ya tiene 2
sin entrar») **cuenta como un sondeo** (peso 1): una IP que abre conexiones
sin pedir entrar acaba vetada igual (20 de peso). Prueba (anfitrión,
`pruebas_servidor.sh`): con 2 conexiones mudas abiertas, 24 sondeos desde la
misma IP tardan menos de 6 s en total, la IP queda vetada («20 conexiones
cerradas sin pedir entrar: vetada 60 s», `veta=127.0.0.1:60:2222/tcp`) y otra
IP sigue recibiendo el saludo.

**SSHD saluda primero.** Ya lo hacía: `ssh_empieza` (nucleo32/ssh/ssh.c)
envía «SSH-2.0-Hispa64_1.0» nada más aceptar, antes de leer la línea del
otro (RFC 4253, 4.2: las dos puntas pueden enviarla sin esperar). Lo
prueban las de H-1 (`pruebas_vps64.sh`, 3: 5 conexiones que no escriben nada
y leen «SSH-2.0-») y la de Q-1 (24 conexiones mudas, cada una con el saludo).
No había nada que cambiar.

**El veto de SSHD, solo para el SSH.** El cortafuegos del núcleo
(`cortaf64.cas`) tiene ahora vetos de un puerto: `veta=IP:S:PUERTO/tcp` (cada
veto lleva `puerto`; 0 es todo, como antes); en la entrada, un veto con
puerto solo para el TCP a ese puerto. SSHD veta así su puerto (22, o el de
`--puerto`), también el /64 de IPv6: el ping, el Panel (8443) y las webs le
siguen contestando a esa IP, y la consola lo dice («no le contesta el SSH
hasta entonces (el ping y lo demás, sí; …)»). **Los demás que vetan, sin
cambiar** (vetan la IP entera, como antes): el ayudante del Panel tras 5
entradas malas al Panel (`ayudante.c`, también su /64) y el veto a mano desde
el Panel (`ayu_sis.c`); ESCUDO no veta. (El Panel lee «vetada=» con
`sscanf("%63s %ld")`: el puerto de detrás no le estorba.) Pruebas: en QEMU
(`pruebas_servidor.sh`), `veta=1.2.3.5:300:22/tcp`, uno sin puerto y uno de
IPv6 con el 2222 se leen bien; `:0/tcp`, `:22/udp`, `:70000/tcp` y `:22` dan
EINVAL; `perdona` los quita todos. Y en el VPS (`pruebas_vps64.sh`, 3), con
la IP vetada por SSHD (5 intentos con una llave mala), el 22 no contesta y
el Panel por HTTPS sí. El ping no se ha podido mirar (la red de QEMU sin
privilegios no lleva ICMP, y el cortafuegos de serie no contesta al ping).

**SSH con contraseña NO lleva segundo factor.** El 2FA es del Panel. Si en
la edición servidor se deja entrar por SSH con contraseña y alguna cuenta
tiene 2FA, se avisa claro: en la guía, al contestar «n» a «¿Solo con
llave?» («AVISO: SSH con contraseña NO lleva segundo factor: el 2FA del
paso 2 es solo para el Panel, y por SSH se entrará con la contraseña sola…»)
y en su resumen; y en `ADMIN SEGURIDAD pon sshd_contrasena=si` («SEGURIDAD:
AVISO: SSH con contraseña NO lleva segundo factor. El 2FA de «CUENTA» es
solo para el Panel…», mirando `/casa/.hispa/panel/2fa.txt`). En el Panel no
hay interruptor de la contraseña de SSH, así que no hay dónde avisar.
Pruebas: la guía por SSH sin paquetes contesta «n» y sale el aviso
(`pruebas_vps64.sh`, 4 b); `SEGURIDAD pon` con una cuenta con 2FA avisa, con
`=no` no, y sin 2FA tampoco (`pruebas_servidor.sh`, QEMU).

**El registro con la hora.** Ya la lleva: SERVICIO (`servicio.c`,
`escribe_reg`) pone delante de cada línea de cada servicio `AAAA-MM-DD
HH:MM:SS` (la hora local; p. ej. «2026-12-23 09:13:24 sshd: …»), y es lo que
hay en `/casa/.hispa/registro/`. El núcleo no escribe ahí un registro del
arranque aparte (lo suyo va por la consola, el puerto serie).

**La línea de la IPv6 cortada por la del DHCP** (lo que quedaba de H-2):
las dos líneas «Red: eth0: …» de `ip64.cas` (la del DHCP, del hilo de la
red, y la de `ip6=`) se escriben ahora enteras con el cerrojo de la consola
(`cerrojo_consola`, como las trazas de Procesos): ya no sale «puerta
fe8Red: eth0: IP …». Lo vio fallar una vez `pruebas_virtio64.sh` («la red de
Hetzner (6)», que mira la línea entera).

**SFTP en la edición servidor.** SFTPD (el subsistema «sftp» de SSHD: scp y
sftp) no estaba en la lista de programas de la unidad de la edición
servidor (`imagen.sh`): scp contra un Hispa-Servidor daba «Connection
closed» (SSHD: «No hay ninguna orden ni ningún programa que se llame
«SFTPD»»). Salió al preparar la actualización sin rescate. Ahora va; prueba
(`pruebas_vps64.sh`, 3): scp de 300.000 octetos a la casa de la cuenta y de
vuelta, iguales.

**Actualizar el servidor sin rescate (`actualiza_vps.sh`).** El cx23 lleva
la imagen de ensayo de 47b10aa5: su ACTUALIZAR no acepta ningún catálogo
(sin la clave ML-DSA-65) y **no tiene un modo local**. Lo que sí trae ese
sistema y hace falta: ADMIN (uid 0, solo programas de la unidad), los
paquetes del CD en `/sistema/paquetes-cd` (y `ACTUALIZAR instala-cd`, sin
red ni catálogo: los mira contra la lista de la unidad). No trae SFTPD (ver
arriba: scp no va), ORDENES no sirve por ADMIN (como uid 0, en la edición
servidor, salta a ENTRAR) y lo que entra como la cuenta no escribe
`/sistema`. El camino: el paquete
**acme** del CD trae **BusyBox** (ash, tar, sha256sum, dd…); instalado y
tras un reinicio está en la unidad: `BUSYBOX dd` (como la cuenta) sube los
archivos a su casa por la entrada de una orden SSH, y `ADMIN BUSYBOX sh
guion` corre como uid 0. El guion, `programas/instalar/copia_nueva.sh`, hace lo mismo que
ACTUALIZAR al escribir un sistema: la otra copia (`/sistema/boot/B`), borrada
y escrita con el `.H64`, SUMAS.TXT comprobado leyendo otra vez del disco, su
`modulos.cfg` y `version.cfg`, la marca `/sistema/ACTUALIZANDO` mientras, y
el grubenv en su sitio (1024 octetos) con `actual=A nueva=B probar=1`; la
copia A no se toca. Al reiniciar, GRUB arranca una vez la B
(«ranura=B probando»); a los 15 s en marcha el núcleo la deja como la de cada
día (`actual=B`); si no llega (un fallo que reinicia), GRUB vuelve sola a la
A. Para los que vienen después, ACTUALIZAR tiene ya **`local`**: `ADMIN
ACTUALIZAR local /RUTA/SISTEMA.H64` escribe la otra copia con un `.H64` de
este equipo, sin catálogo (avisa de que es sin firma; sin `--si`, pregunta),
con el mismo código que con el catálogo (`escribe_copia`). Solo uid 0, que
ya podía escribir `/sistema`: no abre nada nuevo.

El procedimiento exacto, desde un equipo con la llave de la cuenta
(«anamaria» en el ejemplo; `HISPA_CLAVE` es su contraseña, la que pide ADMIN:
la escribe `admin_ssh.py` por una pseudoterminal):

1. El sistema nuevo, de la imagen nueva (la misma que se volcaría):

        castel/nucleo64/actualiza_vps.sh sistema hispa-servidor-vps-ENSAYO.img SISTEMA.H64

2. Al servidor:

        HISPA_CLAVE='…' LLAVE=~/.ssh/id_ed25519 CONOCIDOS=~/.ssh/known_hosts \
          castel/nucleo64/actualiza_vps.sh servidor anamaria@IPV4 SISTEMA.H64

   Por dentro: (a) si no hay `/BUSYBOX`, `ADMIN ACTUALIZAR instala-cd acme
   --si` y `ADMIN SERVICIO reiniciar-equipo` (espera a que SSH vuelva);
   (b) `SISTEMA.H64` y `copia_nueva.sh` a la casa de la cuenta con
   `ssh anamaria@IPV4 "BUSYBOX dd of=/casa/anamaria/SISTEMA-NUEVO.H64 bs=65536" < SISTEMA.H64`
   (sin BusyBox, con scp), y su SHA-256 mirada allí (`BUSYBOX sha256sum`);
   (c) `ADMIN BUSYBOX sh /casa/anamaria/copia_nueva.sh
   /casa/anamaria/SISTEMA-NUEVO.H64` («copia_nueva: bien (la copia B …)»);
   (d) `ADMIN SERVICIO reiniciar-equipo`; (e) a los 20 s, `ADMIN ACTUALIZAR
   estado`: «En marcha: la copia B …». Lo mismo se puede hacer a mano, paso
   a paso, con `ssh -t`.
3. Si la copia nueva se queda colgada sin reiniciar (no ha pasado en las
   pruebas), «Reset» en la consola de Hetzner: GRUB ve `probar=2` y vuelve
   sola a la A. Si la nueva arranca pero algo no gusta: en el menú de GRUB
   (consola web) «la otra copia del sistema», o actualizar otra vez.
4. Las siguientes, ya con `local`: `actualiza_vps.sh local anamaria@IPV4
   SISTEMA.H64` (sin BusyBox: `ADMIN ACTUALIZAR --si local …`).

La prueba, `pruebas_actualiza_vps.sh T VIEJA.img NUEVA.img` (en QEMU, una
máquina como el cx23): la imagen instalada de la ISO de ensayo de 47b10aa5,
volcada en 38 GB con la llave, primera entrada con la guía de ese sistema
(nginx y php) y reiniciar; `actualiza_vps.sh servidor` (acme del CD,
reinicio, copia B, reinicio: «ranura=B probando», actual=B, el sistema nuevo
con la cuenta, la llave, nginx, php-fpm, acme y el Panel de antes); otro
reinicio (la B sin «probando»); `actualiza_vps.sh local` (la copia A); y un
núcleo que no arranca (un triple fallo) con `local`: QEMU se reinicia y GRUB
vuelve sola a la A («ranura=A vuelta=B»). Al acabar, fsck.fat del sistema y
de la casa. Resultado: **8 bien, 0 mal** (en el PC, 23/12/2026). (En una
tanda anterior, igual de bien salvo una comprobación —que tras actualizar
`ADMIN ACTUALIZAR --si local` sin ruta diga su «Uso:»— que falló una vez sin
que la prueba guardara la salida para saber por qué; ahora la guarda, y en
la tanda de la punta salió bien.)

**Lo no probado de esto.** No se ha ejecutado en el cx23 (como se pidió): el
procedimiento está probado en QEMU con la misma imagen de 47b10aa5, no en
Hetzner. Un cuelgue de la copia nueva sin reinicio no se ha provocado (el
núcleo roto de la prueba hace un triple fallo, que reinicia): ahí haría
falta el «Reset» de la consola.

Con todo esto (la punta de esta entrega), en el PC, 23/12/2026, con el mismo
núcleo: `pruebas_vps64.sh` **43 bien, 0 mal** (en la tanda junto a las otras
tres baterías dio 42/1: «[uefi, virtio-scsi]», la primera petición de
virtio-scsi por UEFI sin respuesta en 30 s; repetida sola, 43/0, y 75
arranques más por UEFI con virtio-scsi, con el PC cargado, sin ninguna. No
he encontrado la causa: el bucle de `ejecuta` mira la cola usada en cada
vuelta, así que no es una interrupción perdida; el aparato no contestó. Es
anterior a esta entrega (se da antes de la red) y queda por ver);
`pruebas_servidor.sh` «qemu edicion» **52/0**; `pruebas_virtio64.sh`
**19/0**; `pruebas_discos64.sh` **16/0**; `pruebas_actualiza_vps.sh` **8/0**.


### 20.7 La cuarta revisión de Claude 1 y el cx23 actualizado (23/12/2026)

El coordinador actualizó el cx23 real con `actualiza_vps.sh servidor`: a la
primera, 1 min 41 s con dos reinicios; en marcha la copia B (4e7a7928). Lo
que pidió Claude 1 después, cada cosa en su commit y con su prueba:

**`ACTUALIZAR local` en producción: con el catálogo firmado al lado.** Un
ACTUALIZAR con la clave de la familia (uno de producción) no escribe nada con
`local` si al lado del .H64 no están `CATALOGO.TXT` y `CATALOGO.FIR`, el
mismo catálogo de la red pero leído del disco (se hace igual:
`catalogo64.py catalogo` y `firma`). Se le hacen las mismas comprobaciones
que al de la red: las dos firmas (Ed25519 y ML-DSA-65), `caduca=` (con sus 7
días de margen), la serie contra la vuelta atrás, que el catálogo traiga ese
archivo, con su tamaño y su SHA-256; y además, que su versión no sea menor
que la de la copia de ahora («no se vuelve atrás»). El `local` sin firma solo
queda en las imágenes de ENSAYO (sin la clave ML-DSA-65 de la familia: las
de `CLAVE_PQ_PENDIENTE=1`), y su «Uso:» lo dice. `actualiza_vps.sh local`
sube `CATALOGO.TXT` y `CATALOGO.FIR` con el .H64 si están a su lado.
Prueba: `pruebas_actualiza_vps.sh`, paso 6. Se hace un ACTUALIZAR con una
clave de prueba (`hazinstalar.sh` con `CLAVE_PRUEBA` y `CLAVE_PRUEBA_PQ`, como
uno de producción) y se estrena en la copia B. Su `local` rechaza sin
catálogo, sin `.FIR`, con la firma de otra clave, con una versión menor y con
el catálogo caducado; y escribe el bueno. El lado del ensayo (acepta sin
firma, y su «Uso:» dice ENSAYO) está en los pasos 3 y 4.

**Los nombres de `prog/` en `modulos.cfg`.** Cada nombre va tal cual a una
línea de GRUB. Por eso `copia_nueva.sh` y `ACTUALIZAR` (`haz_modulos`) solo
admiten `[A-Za-z0-9._-]` y fallan si uno no cumple, sin tocar la copia de
ahora. `copia_nueva.sh` recorre `prog/*` (antes `$(ls)`, que partía los
nombres). `ACTUALIZAR` tampoco acepta una copia sin programas. Las
herramientas de ensayo (`copia_nueva.sh`, `actualiza_vps.sh` y
`admin_ssh.py`) no van en la imagen: se suben por SSH desde fuera. Se
comprobó dónde se empaquetan (en ningún sitio: `imagen.sh` solo copia los
programas hechos por `hazlos.sh` de la lista de la unidad), y
`pruebas_servidor.sh [edición]` ahora mira que no estén ni en la unidad ni en
la ISO, y que SFTPD sí esté.

**Veto por puerto y paquetes partidos** (comentario en `cortaf64.cas`). En un
trozo que no sea el primero no hay cabecera TCP, y lo que se leería como
puerto son datos. Hoy no llegan al cortafuegos: Ip64 tira los trozos
(IPv4 con MF o desplazamiento; IPv6 con la cabecera 44) y no recompone. Y
aunque pasaran, sin el primer trozo (que sí cae) no habría nada que
recomponer. Si algún día se recomponen, el veto de un puerto tiene que
mirarse con el paquete entero.

**V-6: una petición de virtio sin respuesta.** Antes, 30 s y el disco quedaba
«averiado» para siempre. Ahora, en `Vdisco64.ejecuta` (virtio-scsi y
virtio-blk comparten el transporte, `Vtrans64`), al segundo sin respuesta se
le avisa otra vez. Eso es inocuo: el aparato mira lo disponible y no hay nada
que hacer dos veces. En la consola sale la línea «virtio (disco): BDF: una
petición sin respuesta en 1 s: se le avisa otra vez (N.ª vez desde el
arranque); cola Q: disponibles idx …, usados idx …; el aparato: estado …,
ISR …, la cola habilitada: …, se avisa en +…» (`vt_dice_cola`). Si entonces
contesta: «con el segundo aviso, contesta (el primero se había perdido; S de
N desde el arranque)». Las dos cuentas salen también en la línea de
interrupciones de los discos («segundos avisos», «salvadas por él»). Si a
los 30 s sigue sin nada, antes de «averiado» se escribe el mismo estado. En
virtio-net no hace falta: nadie espera a una trama, el siguiente envío vuelve
a avisar, y los búferes de recibir avisan cada vez. Se explica en
`virtio64.cas`. Prueba: con `prueba=sinaviso` en la línea del núcleo, la
primera petición sale sin su primer aviso. `pruebas_virtio64.sh` (paso 4 b,
con virtio-scsi y con virtio-blk) mira que el segundo aviso la salva, que se
dice con el estado y se cuenta, y que los 3 discos siguen en uso.

**H-4: SFTP con la ruta entera.** En el cx23, `scp p.bin claude@IP:p.bin`
iba, pero `…:/casa/claude/p.bin` daba «No such file or directory». SFTPD
toma «/» como la casa, así que esa ruta era `/casa/claude/casa/claude/p.bin`.
Se ha hecho lo coherente con ORDENES: las rutas enteras son las de verdad.
`/casa/CUENTA/…` vale, y `REALPATH` (el «pwd» de sftp) dice
`/casa/CUENTA`. Una ruta entera que no empiece por la casa se toma, como
antes, desde la casa (`/p.bin` es `/casa/CUENTA/p.bin`), así que no se sale
nunca de ella: ni con «..» (se normaliza antes y no pasa de la casa) ni con
enlaces (no se siguen). **Qué ve SFTP:** solo la casa de la cuenta, con sus
permisos (SFTPD corre como ella). **Una cuenta administradora ve lo mismo:**
su casa, `/casa/CUENTA`. Por SFTP no hay ADMIN ni uid 0. Para tocar
`/sistema` o la casa de otro, `ADMIN` por SSH. Solo el uid 0 de un equipo sin
cuentas (la llave de `/casa/.ssh`) tiene `/casa` entera como casa. Pruebas:
`pruebas_servidor.sh [panel-sftp]` (rutas enteras de verdad y de antes; «..»
no sale; «pwd»: `/casa`) y `pruebas_vps64.sh [H-4]` (scp a
`/casa/anamaria/…`, sftp con mkdir, put y get en una carpeta, y
`/casa/../sistema`, no).

**Lo que salió al probarlo.** En la primera tanda, la línea de `ip6=` salió
partida («Red: eth0: IPv6 Red: eth0: enlace a 1000 Mbit/s…»): el hilo de la
red escribía «enlace a» y «sin enlace» sin el cerrojo de la consola. Ahora lo
toma, como la línea del DHCP y la de `ip6=`. Hubo también tres fallos de las
pruebas, no del sistema, arreglados en las pruebas:
- las conexiones de más de [H-4] y del paso 6 pasaban del tope de SSHD (10
  por minuto desde una IP);
- el catálogo caducado no se firmaba (catalogo64.py corre su main al
  cargarse);
- la serie del catálogo bueno tiene que ser la última: el de versión menor
  pasa las firmas y deja la suya en `/sistema/ACTUALIZA.SER`.

**Resultados.** Con la punta, en el PC, 23/12/2026, el mismo núcleo y la
misma ISO para todas, las cuatro baterías a la vez:

| Batería | Resultado | Notas |
|---|---|---|
| `pruebas_vps64.sh` | **44/0** | con [H-4] |
| `pruebas_servidor.sh` «qemu edicion» | **52/0** | |
| `pruebas_virtio64.sh` | **21/0** | con los dos de V-6 |
| `pruebas_discos64.sh` | **16/0** | |
| `pruebas_actualiza_vps.sh` | **10/0** | con los dos del paso 6 |
| `prueba_copia_nueva.sh` (en el anfitrión) | **5/0** | |

En toda la tanda no hizo falta ningún segundo aviso de virtio, así que el
fallo de V-6 no se repitió: queda sin causa conocida. Si vuelve, la consola
dirá con qué estado y si el segundo aviso lo salva.

### 20.8 La quinta revisión de Claude 1 (23/12/2026): L-1 y dos retoques

Claude 1 dio BIEN a 1ec26158 para ensayo, y el coordinador pasó el cx23 a
esa versión con `actualiza_vps.sh local`. Para producción faltaba esto.

**L-1: `local` escribía lo que había en la ruta al escribir, no lo
comprobado.** Antes se comprobaba el .H64 por su ruta (tamaño y SHA-256) y
luego `escribe_copia` lo volvía a abrir por la ruta. Ese archivo está en la
casa de una cuenta, así que otro proceso de esa misma cuenta, sin la
contraseña de ADMIN, podía cambiarlo entre la comprobación y el uso. Entonces
uid 0 escribiría en `/sistema` un sistema sin firmar. SUMAS.TXT no lo caza,
porque va dentro del propio tar. Ahora se hace como en el camino de la red:
- El .H64 se abre UNA vez (`O_NOFOLLOW`, y solo si es un archivo de verdad) y
  se copia a `/sistema/descargas/local-NOMBRE`, donde solo escribe uid 0.
- El tamaño y la SHA-256 se comprueban en la copia, y el tar se saca de la
  copia.
- La copia se borra al acabar, salga bien o no.
- CATALOGO.TXT y CATALOGO.FIR se abren una vez cada uno (`O_NOFOLLOW`) y se
  usa lo leído.
- En ensayo (sin firma) se hace igual.

Prueba en `pruebas_actualiza_vps.sh`, paso 6, caso «cambia». ACTUALIZAR
`local` corre sin `--si`, con el catálogo bueno. Cuando pregunta «¿Se
escribe?» (ya ha comprobado), la cuenta, desde otra sesión SSH y sin ADMIN,
pone en su sitio `roto.H64` (el núcleo que no arranca, 9.9.9), y se contesta
que sí. En la copia A tiene que quedar lo comprobado (su VERSION), no 9.9.9.
Con el código de antes, por cómo estaba hecho, ese caso habría escrito el
roto; no lo he corrido para verlo. Además, se mira que
`/sistema/descargas` no guarde ninguna `local-*`. (`admin_ssh.py` sabe ahora
contestar una pregunta de elegir, con `ADMIN_ELIGE` y `ADMIN_ANTES`.)

El caso de un enlace puesto en el sitio del archivo no tiene prueba propia.
La casa es FAT32 y no admite enlaces, así que no se puede crear allí. El
código lo cubre de todos modos: abre con `O_NOFOLLOW`, y de una carpeta
enlazada lo que cuenta es lo copiado.

**El mismo patrón en otros caminos (comprobar por la ruta y volver a abrir,
leyendo de donde escribe una cuenta).** Mirado en ACTUALIZAR y en INSTALAR:
- Lo bajado (sistema y paquetes, también con `--desde file://…`) va a
  `/sistema/descargas`, solo de uid 0. Se comprueba allí y se usa de allí.
- Los catálogos de la red se comprueban en la memoria.
- `instala-cd` lee de `/sistema/paquetes-cd`, solo de uid 0.
- INSTALAR no lee nada de una casa: lee de la unidad en memoria y del CD.
- `--cacert RUTA` solo elige en qué CA se confía para HTTPS; lo bajado sigue
  necesitando las dos firmas.

No queda ningún otro caso.

**V-6, comentario.** En `ejecuta()` se dice ahora que `vt_dice_cola` lee el
ISR, y que leerlo lo borra. No se pierde nada, porque ese bucle no depende de
la interrupción: mira la cola usada en cada vuelta y, como mucho, cada 20 ms.

**H-4, el texto del error.** Un error de SFTPD de «no está» o «no se puede»
trae ahora el texto «… (en SFTP solo se ve su casa: /casa/CUENTA)». Lo
enseñan los clientes que muestran el texto del servidor (FileZilla,
WinSCP…). El `sftp` y el `scp` de OpenSSH escriben el suyo a partir del
código y no lo enseñan. **En SFTP solo se ve su casa**, también siendo
administradora. Pruebas: `sftp_mensaje.py`, que habla SFTP a pelo por
`ssh -s sftp`, en `pruebas_servidor [panel-sftp]` (root sin cuentas: `/casa`)
y en `pruebas_vps64 [H-4]` (la administradora: `/casa/anamaria`).

**Resultados.** Con la punta, en el PC, 23/12/2026, el mismo núcleo y la
misma ISO para todas:

| Batería | Resultado | Notas |
|---|---|---|
| `pruebas_vps64.sh` | **44/0** | [H-4], con el texto del error |
| `pruebas_servidor.sh` «qemu edicion panel-sftp» | **55/0** | con [panel-sftp], que en la entrega anterior no corrió |
| `pruebas_virtio64.sh` | **21/0** | |
| `pruebas_discos64.sh` | **16/0** | |
| `pruebas_actualiza_vps.sh` | **10/0** | el paso 6 con el caso «cambia» de L-1 |

### 20.9 La sexta revisión de Claude 1 (25/12/2026): A-1, que una cuenta no escribe en /sistema

**A-1 (gravedad baja).** Fuera de `local` (L-1), todo lo que ACTUALIZAR
comprueba y luego vuelve a abrir vive en `/sistema/descargas`,
`/sistema/paquetes-cd`, `/sistema/servicios` o en la unidad del sistema
(`/PAQUETES.TXT`, `/ACTUALIZA.SER`); la serie vista, en
`/sistema/ACTUALIZA.SER`. Eso descansa en que una cuenta corriente no pueda
escribir ahí, y no había prueba de ello.

**Por qué no puede (el núcleo).** `vfs_permiso` (vfs64.cas), con cuentas:
fuera de `/casa`, escribir en `/sistema` (y lo de dentro; sin mirar las
mayúsculas, como FAT) solo lo hace uid 0; si no, `EACCES`. Lo miran `open`
para escribir o con `O_TRUNC` (también `truncate`, que abre así), `mkdir`,
`unlink`/`rmdir`, `rename` (las dos rutas) y `symlink`, y siempre con la
ruta ya resuelta: un enlace de `/tmp` que apunte a `/sistema` no sirve para
saltárselo. `link` (enlaces duros) no existe en Hispa-64. Además, en
`/sistema` (FAT) no puede haber enlaces: `symlink` da `EPERM` también a
uid 0. La unidad del sistema («/») no se cambia: sus archivos son de solo
leer (`EROFS`), y un enlace nuevo en «/» con cuentas, solo uid 0.

**La prueba** (`pruebas_actualiza_vps.sh`, paso 7, al final, con el sistema
ya actualizado y `/sistema/ACTUALIZA.SER` escrito por el paso 6). Uid 0
(`ADMIN BUSYBOX sh`) deja `a1-existe.txt` en cada carpeta (y crea la que no
esté; `ACTUALIZA.SER`, si no está). Luego la cuenta `anamaria` (uid 1000,
SIN ADMIN), con BusyBox, intenta en cada una de las cuatro rutas:
- (a) crear: `echo … > CARPETA/a1-nuevo.servicio`; en `ACTUALIZA.SER`,
  abrirlo para crearlo o vaciarlo (`>`);
- (b) cambiar: `echo … >> CARPETA/a1-existe.txt` (y `>> ACTUALIZA.SER`);
- (c) un enlace: `ln -s /casa/anamaria/a1-dest.txt CARPETA/a1-enlace` (y en
  el sitio de `ACTUALIZA.SER`).

Las doce tienen que dar «Permission denied» (`EACCES`, el error 13 de
Linux; el texto es el de musl). Después, uid 0 mira que `ACTUALIZA.SER`
diga lo mismo que antes, que los tres `a1-existe.txt` sigan con lo de antes
y que no haya nada nuevo, y lo quita. De más (otra comprobación): la cuenta
no borra `ACTUALIZA.SER` ni un archivo de `/sistema/descargas`; no escribe
por un enlace suyo de `/tmp`, ni con él en medio de la ruta
(`/tmp/a1-c` → `/sistema/descargas`) ni al final (`/tmp/a1-s` →
`/sistema/ACTUALIZA.SER`); y uid 0 no puede poner un enlace en
`/sistema/descargas` («Operation not permitted», `EPERM`).

**Y ACTUALIZAR deja de depender de ello.** Como en `local`:
`baja_archivo` abre el `.PAR` con `O_NOFOLLOW`; `saca_tar` abre el tar y
cada archivo que escribe con `O_NOFOLLOW`; y `sha256_archivo` (con la que se
comprueba todo lo bajado, lo del CD y lo escrito) también. Con un enlace en
el sitio, `ELOOP`: no se sigue. (Con `O_CLOEXEC` de paso.) Lo que va por
`disco.c` (`escribe_todo`, `lee_todo`, `grubenv_pon`: el `.PAI`,
`ACTUALIZA.SER`, `ACTUALIZANDO`, `modulos.cfg`, `version.cfg`, los
`.servicio`, `INFO.TXT`, `SUMAS.TXT`, `/PAQUETES.TXT`) sigue con `open` a
secas: es de INSTALAR también, y cambiarlo no es lo mismo; queda dicho.
`tam_de` usa `stat` (sigue un enlace), pero lo que se usa luego se abre ya
sin seguirlo.

**El enlace en el destino no tiene prueba propia**, y no se puede montar:
ni una cuenta ni uid 0 pueden poner un enlace en `/sistema` (FAT: `EPERM`,
lo mira la prueba de más). El `O_NOFOLLOW` es por si un día `/sistema`
fuera de un sistema de archivos con enlaces.

**Resultados.** Sin ejecutar todavía: el 25/12/2026 el PC estuvo sin
conexión toda la mañana. Comprobado solo esto: `actualizar.c` compila sin
avisos (gcc del anfitrión, `-fsyntax-only -Wall -Wextra`), y
`pruebas_actualiza_vps.sh` pasa `bash -n`. El guion de la cuenta, con la
BusyBox de Ubuntu como `nobody` contra una copia de las carpetas de solo
uid 0 en Linux, da las doce denegadas menos el enlace en el sitio de
`ACTUALIZA.SER` (Linux mira antes si existe: «File exists»). En Hispa-64,
`vfs_symlink` mira el permiso primero, así que ahí tendría que salir
«Permission denied»: está por ver.

### 20.10 El Panel en el VPS (27/12/2026): rama `h64srv-panel-vps`

**Lo que separaba a las ramas: nada.** `git merge-base hispa64-servidor
h64srv-virtio` es la punta de `hispa64-servidor` (f21d4933): `h64srv-virtio`
es `hispa64-servidor` + 43 commits (virtio, VPS, actualizar sin rescate,
S-/C-/V-/H-/L-/A-1). Y `seg-servidor`, `seg-servidor-r`, `h64srv-panel`,
`h64srv-edicion`, `h64srv-aguante30`, `h64srv-pila`, `h64srv-tls13`,
`h64srv-mldsa`, `h64srv-mariadb` y `h64srv-tcp150` ya están dentro (todas son
antepasadas de `h64srv-virtio`). La rama nueva sale de 83c22c3f sin fusión
ni conflictos. **La imagen del VPS ya lleva el Panel** (PANEL, sus servicios
y nginx/php/acme/mariadb en `/sistema/paquetes-cd`); en el cx23 no contesta
porque su primera entrada se hizo sin nginx y «solo por Tailscale».

Lo nuevo (el Panel a la vista de Internet: topes de nginx, la huella por SSH
sin ADMIN, el veto solo del 8443, `panel_vps.sh`, `pruebas_vps_panel.sh`),
en **PANEL.md §15**.

**K-1 (núcleo, de antes de esta rama): MAP_SHARED anónima no se comparte en
las páginas que se tocan después de `fork`.** `copia_nivel` (espacios.cas)
solo comparte con el hijo las páginas **ya puestas** de una región
R_COMPARTIDA; las que se tocan después las pone `pon_página` (procesos.cas)
**en cada proceso por su lado** (una página a cero nueva con COMPARTIDA). Así,
lo que el padre y el hijo escriben en esas páginas no lo ve el otro. nginx
(zonas `ssl_session_cache shared:`, `limit_conn_zone`, `limit_req_zone`): el
maestro prepara la cabecera de la zona antes de `fork`; el worker llena el
resto (sus páginas, solo suyas). Al **recargar**, el maestro reutiliza la zona
(en su vista, solo la cabecera, con punteros a páginas que para él están a
cero) y el worker nuevo se cae con SIGSEGV en la primera conexión (visto en
QEMU: «worker process 90 exited on signal 11», «shared memory zone "PANEL" was
locked by 90», «El programa NGINX … puntero nulo»; y en el anfitrión, Linux,
el mismo NGINX recarga tres veces sin nada). Lo mismo le pasaría a
cualquier programa que reparta memoria `MAP_SHARED|MAP_ANONYMOUS` entre
padre e hijos después de bifurcar (PHP-FPM con opcache: a revisar).
**Esquivado en el nginx del panel** (sin zonas compartidas). **Sin tocar**:
el nginx de las webs (`paquetes/nginx/nginx.conf`, `shared:TLS:2m`: tras
pedir un certificado, la recarga lo tumba) y el núcleo. **Plan propuesto**
(núcleo, para Claude 1 y Fable): al bifurcar, poner antes en el padre las
páginas que falten de cada región R_COMPARTIDA (o ponerlas todas al hacer el
`mmap` compartido anónimo), con su tope por RLIMIT_AS; una prueba con un
padre y un hijo que escriben después de `fork` y se leen; luego volver a
poner `limit_conn`/`limit_req` en el panel y la caché compartida en las
webs.

**Las baterías en el PC de Albinyana (QEMU/KVM, 27/12/2026)**: punta
339df897: `vps-panel` 34/0, `vps` 44/0, `actualiza` 12/0, `virtio` 21/0,
`DISCOS` 16/0, `servidor` (anfitrion pq firma qemu tls panel panel-pila
panel-sftp edicion) 298/5; con el veto otra vez de toda la IP (0e6d080a):
`vps-panel` 34/0 y `servidor` 300/3. Los 3 mal, de antes de esta rama (sin
tocar aquí SSHD, SFTPD ni esas pruebas): «Q-1» del anfitrión (la otra IP,
127.0.0.9, no recibe el saludo), y dos del `[sftp]` del anfitrión desde H-4
(c3109b87): gcc avisa `-Wformat-truncation` en `estado_errno` de `sftpd.c`, y
la prueba aún espera «Remote working directory: /» (ahora es la ruta entera).

**Llevarlo al cx23** (con el BIEN de Claude 1; no hecho):

1. `actualiza_vps.sh sistema hispa-servidor-vps-ENSAYO.img SISTEMA-NUEVO.H64`
   (de la imagen de esta rama);
2. `HISPA_CLAVE=… LLAVE=… CONOCIDOS=… actualiza_vps.sh local claude@IP
   SISTEMA-NUEVO.H64` (la otra copia; la de ahora queda de vuelta atrás);
3. `HISPA_CLAVE=… LLAVE=… CONOCIDOS=… panel_vps.sh claude@IP todos` (con
   CONOCIDOS que ya tenga la llave del cx23, comparada con la de `SSHD` en la
   consola de Hetzner; o
   `tunel`, tras `ADMIN TAILSCALE conectar`): nginx y acme del CD, reinicio,
   el nginx del panel, el puerto abierto y la huella;
4. en el navegador, `https://IP:8443/`: comparar la huella con la del paso 3
   (o `ssh claude@IP PANEL huella`), y entrar con la contraseña y el TOTP de
   la primera entrada.

### 20.11 K-1 arreglado en el núcleo (27/12/2026): rama `h64-k1-compartida`

**La causa, demostrada.** Una región `MAP_SHARED|MAP_ANONYMOUS` no tenía nada
detrás: era una región como las demás, con la marca R_COMPARTIDA. Al
bifurcar, `copia_nivel` (espacios.cas) daba al hijo las páginas **ya puestas**
(el mismo marco, de escribir); las que se tocaban después las ponía
`pon_página` (procesos.cas) con **un marco nuevo a cero en cada proceso**. La
prueba mínima, `MCOMUN` (`programas/musl/mcomun.c`, estática y dinámica; el
mismo programa dice lo mismo en Linux), en el núcleo de antes: **21 mal de
31** (lo que el hijo escribe en una página nueva no lo lee el padre, ni al
revés; el nieto; ocho regiones; 1 GB y 64 GB a saltos; tras `munmap` de un
trozo; `mprotect`; un hilo del hijo; seis hilos de tres procesos a la vez; un
semáforo entre procesos; `execve`; y dos de memfd, abajo). Con el arreglo,
todas bien, con 1, 4 y 8 procesadores, con TCG y con KVM.

La prueba tiene hoy **39 comprobaciones** (35 en Linux). Las de más:

- **lo privado sigue privado** (que el arreglo no comparta de más): padre,
  hijo y nieto escriben después de `fork` en el montón (el de `brk` y el de
  `mmap`), los datos, la pila, una `MAP_PRIVATE` sin tocar y una región
  privada puesta con `MAP_FIXED` encima de un trozo de la común; ninguno ve
  lo de otro, en ningún sentido, y a la vez lo común de los dos lados sí;
- **K-1 también fallaba callado**: un candado entre procesos
  (`PTHREAD_PROCESS_SHARED`) preparado por un hijo y un contador en una
  página nueva, 4 procesos y 80.000 sumas: ni una perdida. Con el núcleo de
  antes esta prueba **no acaba** (cada proceso con su página: el aviso de
  «ya» que pone uno no lo ve otro) y, de las anteriores, 25 mal;
- **la memoria, justa** (solo en Hispa-64 y con 1 GB libre o menos): un hijo
  escribe en la común del padre y luego toca más memoria común de la que
  queda: «necesita más memoria y no queda: se cierra» (SIGKILL a él); el
  padre sigue con lo suyo y con lo que el hijo dejó escrito, la memoria
  vuelve entera y un hijo nuevo la comparte;
- **la tabla de procesos, llena** (solo en Hispa-64): con una región común y
  otra de memfd puestas, hijos hasta que `fork` dice que no (EAGAIN: el
  proceso nuevo, que ya tenía copiados los registros de los mmap con sus
  referencias, no cabe en la tabla y se deshace: `cierra_todos` los suelta);
  vaciada la tabla, lo común sigue común y al acabar no queda ningún objeto.

**El arreglo: la memoria común** (`Espacios.Común`). Cada `mmap` compartido
anónimo crea un objeto que es de todos los que hereden la región:

- una **tabla de sus páginas** (un árbol de 1 a 4 niveles de 512 entradas,
  según el tamaño; las ramas se hacen al usarlas) con el marco de cada una;
- las páginas se ponen **al tocarlas**, no al pedir la región
  (`común_marco`): el primero que toca una, sea el padre, el hijo o un nieto,
  le pone un marco **a cero**; los demás, y los que nazcan después, se quedan
  con **ese mismo marco**. Dos que la tocan a la vez por primera vez en dos
  procesadores: lo decide el cerrojo del objeto (el marco que sobra se
  devuelve sin haber salido de ahí);
- cada proceso que tiene la región guarda **una referencia** al objeto en su
  registro del mmap (`Procesos.mapas`, el que ya llevaban los mmap de
  archivos; ahora cada registro dice de qué clase es su objeto). `fork` copia
  los registros con su referencia (si no puede, no hay hijo: ENOMEM);
  `munmap` de toda la región, `execve` y el final del proceso la sueltan;
- los marcos se cuentan como los de `/dev/shm` (el objeto tiene una cuenta y
  cada página puesta en un espacio, otra): con la última referencia el objeto
  suelta los suyos y cada marco queda libre cuando ya no lo tiene puesto
  nadie. Un proceso que acaba no rompe a los demás; al acabar todos no queda
  nada (la prueba mira `comunes_vivas`, `comunes_páginas` y `comunes_tablas`
  a cero y la memoria «la de antes»).

**Por qué así y no «ponerlas todas al pedirla» (ni antes de `fork`)**, que era
el plan de §20.10: ponerlas todas gasta la memoria que no se usa (una zona de
64 GB reservada y casi vacía es legítima; aquí gasta una página de tabla) y
deja que cualquiera agote la memoria del equipo con un `mmap` que no toca; y
ponerlas «en el padre antes de bifurcar» no arregla al nieto ni a las páginas
que el padre aún no tiene cuando el que bifurca es el hijo. Con el objeto
común, además, la región es la misma memoria por construcción, no por haber
copiado a tiempo las entradas de las tablas.

**Los límites.** `RLIMIT_AS` ya contaba la región al pedirla (`mmap` da
ENOMEM si no cabe). Lo nuevo: una región común **pesa entera** en el límite
del proceso mientras le quede algo de ella, aunque haya quitado trozos con
`munmap` (sus páginas siguen ocupando memoria hasta que la sueltan todos):
sin eso, pedir, tocar y quitar casi todo, una y otra vez, dejaba memoria
ocupada sin contarla (probado: con 24 MB de límite, se para). Si la memoria
física se acaba al tocar una página: lo de siempre («necesita más memoria y
no queda: se cierra», SIGKILL al que la toca; los demás siguen). No hay una
cuenta de memoria física por usuario (tampoco la había para la privada): lo
más que puede ocupar un usuario sigue siendo sus procesos (RLIMIT_NPROC) por
su RLIMIT_AS.

Dos cosas sabidas y dejadas así (auditoría de K-1):

- **las tablas del objeto no pesan en `RLIMIT_AS`**: en una región enorme
  tocada a saltos, cada página puesta puede traer hasta 3 páginas de tabla
  más (hasta 16 KB ocupados por cada 4 KB contados). Está acotado por la
  región, que sí pesa entera en el límite;
- **el hijo de `vfork`** usa el espacio del padre: si otro hilo del padre
  quita la región mientras el hijo aún no ha hecho `execve`, al hijo le
  falla la página y **se cierra él** (el padre sigue). Aceptable: es lo que
  pasa con cualquier memoria que el padre quite bajo los pies de ese hijo.

**La seguridad.** Al objeto solo se llega por el registro del mmap, y el
registro solo se hereda con `fork`: no hay nombre, ni descriptor, ni llamada
para engancharse a la región de otro (no hay `/proc/PID/mem`, `ptrace` ni
`process_vm_readv`). Una región nueva en la misma dirección es otro objeto
(probado: ni uno ve lo del otro). Las páginas salen a cero siempre.
La TLB: poner una página no la necesita (no había entrada); quitar y cambiar
permisos van por los caminos de siempre (`quita_rango`, `remarca_rango`, con
aviso a los demás procesadores).

**Lo que más estaba afectado** (los hermanos):

- **`/dev/shm` y memfd** (`mmap` de un `shm_open` o `memfd_create`): lo puesto
  con `mmap` **antes** de darle tamaño (`ftruncate`), y lo que crecía después,
  eran páginas privadas de cada proceso (2 de las 21). Ahora el registro del
  mmap guarda el objeto y la página sale de él al tocarla; el objeto sigue
  vivo mientras alguien lo tenga puesto. Sellado para escribir, una región
  que no sea de solo leer no recibe sus páginas así (los sellos, como antes).
  Queda como estaba: tocar más allá de su tamaño da una página a cero propia
  (en Linux, SIGBUS), y esa se queda aunque luego crezca.
- **`read` y `write` de un memfd** tocaban la memoria del programa con el
  mutex de `/dev/shm` tomado: el orden inverso al de `mmap` (dos hilos, uno
  con `read` y otro con `mmap`, podían esperarse para siempre). Ahora, sin
  él, con el marco sujeto.
- **`vfork`/`posix_spawn`**: la copia de las regiones del hijo llevaba los
  números de registro del padre, que en su tabla (vacía) no valían, o valían
  para otro mmap suyo. Ahora no los lleva y lo del padre se busca en el padre.
- `fork` que fallaba después de copiar los registros no los soltaba.
- **`RLIMIT_AS` se cuenta con el mutex de la memoria** (`mmap` lo miraba
  antes de tomarlo; la cuenta recorre ahora los registros de los mmap, que
  otro hilo puede estar cambiando).
- En `read`/`write` de un memfd, al copiar ya sin su mutex: la posición
  avanza antes de copiar cada trozo, los sellos de no escribir se miran en
  cada trozo y el objeto queda sujeto mientras dura la llamada.
- El registro de un memfd es solo para `MAP_SHARED`: con `MAP_PRIVATE` queda
  como estaba (lo que el objeto tenía al ponerlo; lo de después, no).
- **No estaban afectados**: `MAP_SHARED` de escribir de un archivo (ya tenía
  sus páginas compartidas, `Vfs64.Comp`; probado ahora también después de
  `fork`), los hilos (un solo espacio) y `MAP_PRIVATE` (probado: sigue
  privada, copiar al escribir en los dos sentidos). No hay `shmget`/`shmat`
  (System V) en Hispa-64.
- **Sigue igual, y no es K-1**: `MAP_SHARED` de **solo leer** de un archivo es
  una copia de lo que tenía al ponerlo (no ve lo que otro escriba después con
  `write` ni por su `MAP_SHARED` de escribir). Está dicho así desde la etapa
  7; arreglarlo es llevar todos los mmap de archivos por la caché de páginas
  del archivo.
- **PHP-FPM**: usa memoria compartida anónima para la tabla en la que el
  maestro ve a sus procesos (con `pm = dynamic`, para arrancar más cuando
  están ocupados). Prueba nueva en `pruebas_servidor.sh T pila`: 6 peticiones
  de 4 s a la vez las contestan al menos 4 procesos en menos de 10 s (con los
  2 del principio serían 12). El PHP del paquete va **sin opcache**
  (`--disable-opcache` en la receta: en 8.3 solo va como extensión
  compartida), así que no hay opcache que probar; cuando lo lleve, su
  memoria compartida es de la que ahora va bien.

**El nginx del panel, como antes del rodeo** (`ayu_webs.c`):
`ssl_session_cache shared:PANEL:1m`, `limit_conn` (20 por IP), `limit_req`
(10 por segundo, y 12 por minuto en entrar), con 429; los plazos y el cuerpo
de 64 KB siguen. `pruebas_vps_panel.sh`: en [A], los topes dando 429 (6 de 26
conexiones a la vez; las entradas seguidas); en [B], tráfico, una recarga
(`ADMIN PANEL nginx`), se entra y **los topes siguen dando 429 con el nginx
recargado** (`prueba_vps_panel.py topes`), sin que se caiga ningún NGINX.
Y que **limitan de verdad entre procesos** (lo que K-1 podía romper sin
caerse nada): la cuenta de entradas de una IP se llena con el proceso de
nginx de antes de recargar (`llena`: 429 tres veces seguidas) y, recargado,
el proceso nuevo la sigue (`sigue`: de 7 entradas seguidas pasan las que
tocan a una cada 5 s; con una cuenta por proceso pasarían las 7).

**El nginx de las webs** (`shared:TLS:2m`): prueba nueva en
`pruebas_servidor.sh T pila`: tres `nginx -s reload` con tráfico por TLS entre
medias, las 24 peticiones de después contestadas, ningún NGINX caído ni
vuelto a arrancar por SERVICIO, y la caché de sesiones compartida valiendo
entre conexiones (`openssl s_client -reconnect` con TLS 1.2: sesiones
reutilizadas); PHP por PHP-FPM sigue contestando.

Los resultados de las baterías con esta rama, en el informe de la entrega.

### 20.12 La junta: PV-1…PV-5, las pruebas de los «mal» y K-1 (28/12/2026)

Rama `h64srv-junta`: `h64-k1-compartida` (hasta b1a41561, MCOMUN con 39
pruebas), `h64srv-panel-vps` y `h64srv-pruebas-3mal`. El núcleo, el de
b1a41561 (la junta no toca ningún .cas). Las baterías:

| batería | resultado | máquina | commit |
|---|---|---|---|
| vps-panel | 50 bien, 0 mal | portátil (Ubuntu 26.04) | 45094772 |
| vps-panel | 47 bien, 0 mal | PC de Albinyana | 900ee8d7 |
| servidor entera (anfitrion pq firma qemu tls panel panel-pila panel-sftp edicion) | 304 bien, 0 mal | portátil | 45094772 |
| pila | 21 bien, 0 mal | portátil | 45094772 |
| [tls] sola, tres veces | 21 bien, 0 mal cada una | portátil | 45094772 |
| vps64 | 44 bien, 0 mal | PC | 900ee8d7 |
| actualiza (desde la ENSAYO 348a5fca) | 12 bien, 0 mal | PC | 900ee8d7 |
| virtio | 21 bien, 0 mal | PC | 900ee8d7 |
| discos | 16 bien, 0 mal | PC | 900ee8d7 |
| pruebas.sh (con el compilador cruzado) | 617 bien, 14 mal | PC | 900ee8d7 (45094772 solo cambia prueba_vps_panel.py) |

MCOMUN: «todo bien (39 pruebas)», estático y dinámico, en los seis arranques
de la etapa 7 (multiboot con 1, 4 y 8 procesadores, UEFI con 1 y 4, KVM).

Los 14 «mal» de pruebas.sh, ninguno de la junta:

- **seis, de un solo arranque** (multiboot, 128 MB, 1 procesador: las
  comprobaciones de 128 MB, etapas 2, 3, 4, 6 y 7 miran todas la misma salida
  y piden el código 85): `MLIBS` dio «MAL: sqlite: un archivo en /tmp» (2.000
  filas, cerrado y abierto otra vez: la cuenta, −1; `integrity_check`, ok) y
  el arranque acabó con 87. Repetido suelto, con el mismo prog y el mismo
  arranque: con el núcleo de la junta, 3 de 3 bien; con el MCOMUN de 38
  pruebas, bien; con el núcleo de 36772a57, bien; con el núcleo de 36772a57
  **y** el MCOMUN de 38, **mal** (el mismo −1). Es un fallo que va y viene,
  de antes de la junta y de b1a41561; queda por mirar (que `MLIBS` diga el
  error de sqlite);
- cuatro de la etapa 12, por `libstdc++.so.6` en `prog/` (un nombre que no
  vale para GRUB: la copia B no se usa): conocido, y solo sale con el
  compilador cruzado (sin él no hay programas de C++ y la etapa 12 pasa);
- `[etapa 11 a]` «montada 3 veces» y `[h64-archivos]` (la batería en tmpfs:
  `equipo/ops.c` se salta esos volúmenes): conocidos;
- `[etapa 13]` el Wi-Fi del escritorio: la línea «VENTANAS: la barra: el
  Wi-Fi, sin conectar» salió pegada a la del Escudo en la consola serie (no al
  principio de la línea) y la prueba, que la busca con «^», no siguió;
- NTFS, el corte de luz: la prueba mata QEMU tras «cerrado 60» y depende de
  dónde caiga el corte (en pruebas.sh, «$MFTMirr» distinto en el registro 3;
  `pruebas_ntfs64.sh` suelta, tres veces: 2 bien y 1 con el volumen
  «limpio»). Ni la junta ni K-1 tocan NTFS.

La batería del servidor de la cola del PC (167 bien, 4 mal) y la pila (0 y 1)
no valen: no se copió `prog/` a su carpeta y las partes de QEMU no corrieron;
la pila sin pebble en `build/descargas` (18 y 1) no instala acme ni BUSYBOX y
no puede mandar el SIGHUP de la recarga. La 1.ª servidor del portátil (303 y
1): `[tls]` datos grandes, s_server con 2.916.352 de 3.000.000 octetos al
pararlo, con otro agente compilando a la vez; luego, sola tres veces y la
servidor entera, bien.

### 20.13 La junta en el cx23 (28/12/2026)

Desplegada con `actualiza_vps.sh local` (la ENSAYO acepta sistemas sin
firma) y el panel con `panel_vps.sh claude@IP todos`. Antes, una copia de la
casa (`/casa/.hispa`, grub, grubenv y las VERSION de A y B) fuera del
servidor. La vuelta atrás, **probada de verdad**: junta a la copia A (arranca
A), la ENSAYO 348a5fca a la B (arranca B, con su núcleo y su PANEL, y los
servicios como antes) y la junta otra vez a la A (arranca A). Queda la B con
la 348a5fca, de vuelta atrás.

Desde fuera, solo contesta el 8443 (el 22 abierto a todos, **solo con
llave**: ni contraseña ni teclado interactivo; para la estable, **valorar
limitarlo** —a Tailscale o a unas IP— o al menos moverlo; en el de pruebas
se deja así para poder entrar desde cualquier sitio). El resto de puertos
probados (21, 23, 25, 53, 80, 110, 143, 443, 445, 993, 2222, 3306, 5432, 8080,
8888, 9000, 10000), sin respuesta. El certificado del panel es autofirmado:
quien entre compara la huella (PANEL.md §15.5); TLS 1.2 se deja con un solo
cifrado moderno a propósito; el grupo poscuántico no se ha podido comprobar
desde fuera (sí en QEMU). Memoria tras desplegar (lo que enseña el panel):
6.048 MB, libres ~3.900 MB; `/sistema` 1.022 MB con 863 libres.

Lo visto en el cx23 y arreglado en la rama (sin desplegar; con la siguiente
junta): el 502 entre el tope de nginx (33 MB) y el de PANELD (32 MB + 1 KB),
y el texto de `ADMIN PANEL nginx` (PANEL.md §15.5).

### 20.14 La memoria total, la RAM de verdad (rama `h64srv-memtotal`, 28/12/2026)

En el cx23 (4 GB), el Panel decía «6.048 MB» de memoria total. `sysinfo`
(sistema.cas, `sysinfo_`) daba `marcos * 4096`, y `marcos` (fisica64.cas,
`prepara_marcos`) llega hasta la dirección de RAM más alta: con q35 y 4 GB,
la RAM queda partida (unos 2 GB por debajo del hueco de PCI y el resto por
encima de 4 GB) y se contaba también el hueco. Ahora `totalram` es
`disponible`: la suma de los tramos que el firmware da por disponibles (lo
mismo que ya enseñaba `/proc/hispa/estado`). Lo usan el Panel (`mem_total`) y
Ajustes (el tamaño de la memoria).

**Cambio de comportamiento del núcleo:** el tope de lo que cabe en las colas
de los sockets de Unix (unix64.cas, `tope_colas`) era `(marcos * 4096) div 8`
y ahora es `disponible div 8`. En una máquina de 4 GB como el cx23 **baja de
unos 756 MB a unos 512 MB** (6.048 / 8 y 4.095 / 8). Por debajo del hueco de
PCI (las máquinas de menos de ~2,75 GB con q35, o 3 GB con «pc») no cambia
nada, porque ahí la RAM más alta y la disponible casi coinciden. Llena, la
cola se comporta como hasta ahora (EAGAIN o esperar).

La prueba, en `prueba_vps_panel.py` (la máquina de `pruebas_vps_panel.sh`, q35
con `-m 4096`, que tiene hueco): la memoria total del Panel tiene que estar
entre 3.584 y 4.096 MB. En el portátil (c4b418e2): **`vps-panel: 52 bien, 0
mal`**, con «4095 MB». Sin desplegar: va con la siguiente junta, tras pasar
`pruebas.sh` entera.

### 20.15 Entrar al Panel con certificado de cliente (28/12/2026): rama `h64srv-mtls`

Una segunda cerradura delante de la contraseña y el 2FA (PANEL.md §16): una
autoridad propia del equipo (P-256, con el `OPENSSL` del paquete `acme`),
`ADMIN PANEL cliente ca|nuevo|lista|quita|renueva|modo|crl`, un `.p12` por
cuenta y aparato (clave que sale una vez), la lista de revocados al día sola,
y tres modos: `apagado` (como antes), `exigido` (sin certificado, el nginx del
panel ni contesta; solo TLS 1.3) y `fuera` (exigido salvo por el túnel). El
ayudante, además, mira que el certificado sea de la cuenta que entra, ata la
sesión a él y la cierra si se revoca. Si te quedas fuera: por SSH o la
consola, `ADMIN PANEL cliente modo apagado`. Sin dependencias nuevas.

El protocolo entre PANELD y el ayudante gana un **sexto campo fijo** (el
certificado; `PANEL_CAMPOS_FIJOS` en `comun.h`): PANELD y el ayudante van en
el mismo binario (PANEL), así que no se mezclan versiones. Pruebas:
`pruebas_panel.sh` (con `NGINX_PAQ`, contra el NGINX del paquete de verdad) y
`pruebas_vps_panel.sh` parte C. Sin desplegar: pendiente de la revisión de
Claude 1.

### 20.16 La junta 3 (29/12/2026): rama `h64srv-junta3`

`h64-candidata` (la memoria apurada y la cuarentena del montón, NTFS, la
memoria total de §20.14, las etapas 11 a y 12 y la línea de la consola con
dueño: HISPA-64.md, sección 77) fundida con `h64srv-junta2` (el certificado
de cliente de §20.15 y «El sistema» = `/sistema`). Encima, dos cosas de la
auditoría de la consola: la línea que un programa no acaba nunca (C-1) y la
comprobación de las pilas al arrancar (C-2).

**Fallo conocido, sin arreglar aquí: el compilador escrito en Castel no puede
hacer hoy el núcleo que se despliega.** `castel/compilador/sent.cas`,
`MAX_CASOS = 200`: el `según` grande de `nucleo64/sistema.cas` (las llamadas
al sistema) tiene 201 valores en esta junta (219 en la 0.17 publicada; 187 en
la 0.16.4, la última en que cabía). CASTEL32 y CASTEL64 dicen
«SISTEMA.CAS: error: demasiados valores en un «según»» y no sacan el núcleo;
`ccastel.py` (el de Python, con el que se hacen las imágenes) no tiene ese
tope. Por eso la fila «CASTEL32 no saca lo mismo que ccastel.py en los de 64
bits: HISPA64» de `castel/pruebas.sh` (`SOLO=castel64`) **está en rojo**, y
la de CASTEL64 y ENSAMB64 de `nucleo64/pruebas.sh` (cuando se le dan) también.
CASTEL64 (en Linux, con los nombres largos) se para antes: «DISP64.CAS:52:
error: no encuentro el módulo «DispSeg64»: falta el archivo dispseg64.cas»
(el archivo está; `disp64.cas` y `dispseg64.cas` son de antes de esta junta).
La causa (30/12, reproducido en el VPS con el árbol entero: no es una carrera
ni falta nada): el compilador escrito en Castel busca cada módulo con el
nombre del DOS, las 8 primeras letras en mayúsculas y `.CAS`
(`compilador/sintactico.cas`, `archivo_de`), y en Linux prueba ese nombre y
el mismo en minúsculas (`biblioteca64/linux/archivos.cas`, `abre`):
«DispSeg64» es `DISPSEG6.CAS` o `dispseg6.cas`, y el archivo se llama
`dispseg64.cas`. Les pasa a todos los módulos del núcleo de más de 8 letras
(Instala64, del 28/11; DispSeg64, del 30/11; Registro64, Informe64,
Caliente64, Candados64, Suspende64): la fila está en rojo desde entonces, y
DispSeg64 es solo el primero que se importa. Con un alias de 8 letras por
archivo (enlaces en una carpeta aparte) CASTEL64 pasa de ahí y se para en
«SISTEMA.CAS:3474:18: error: demasiados valores en un «según»». CASTEL32 sí
los encuentra (sacó el núcleo entero con `MAX_CASOS = 400`; no se ha mirado
cómo casa los nombres). El arreglo, para
la misma vuelta que `MAX_CASOS`: que `busca` pruebe también el nombre entero
en minúsculas, como `ccastel.py`, o módulos de 8 letras como mucho (la regla
de la sección 11 de HISPA-64.md). Comprobado en una copia de trabajo con `MAX_CASOS = 400`:
CASTEL32 saca el núcleo de esta junta idéntico al de `ccastel.py` (265.004
líneas), así que la línea de la consola del compilador
(`compilador/32/apoyo64.cas`) está al día. El arreglo
toca los tres compiladores en Castel (el de 16 bits va justo de memoria) y
pide `castel/pruebas.sh` entera: queda para una vuelta propia.
