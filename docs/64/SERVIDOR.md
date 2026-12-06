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

## TLS 1.3 poscuántico (X25519MLKEM768)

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
