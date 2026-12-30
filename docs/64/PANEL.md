# El Panel Hispa (Hispa-Servidor, fase 2)

Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

El panel web de Hispa-Servidor: lo que aaPanel hace en Linux, pero propio,
en español, accesible y con la seguridad por delante. Rama `h64srv-panel`
(sobre `hispa64-servidor`, fd07ed1f). Código en
`castel/nucleo64/programas/servidor/panel/`.

## 1. La idea en una línea

Un programa en C (**PANEL**, musl estático, sin PHP ni nada de fuera: si PHP
o MariaDB se rompen, el panel sigue) partido en **dos procesos que no se
fían el uno del otro**:

    navegador ──TLS 1.3 PQ──▶ nginx del panel :8443 ──socket de Unix──▶ PANELD ──socket de Unix──▶ AYUDANTE (uid 0)
                              (servicio nginx-panel,    (SO_PEERCRED)      (uid 150)                lista CERRADA de acciones
                               uid 150, NO el de las webs)

- **PANELD** (`PANEL --servicio`, servicio `panel`, usuario `panel` = uid
  150): habla HTTP/1.1 con el mundo (lo que llega de nginx), sirve la
  interfaz (HTML, CSS y JS propios, dentro del programa) y traduce cada
  petición de la API en **una acción** del ayudante. No tiene ningún
  privilegio: no lee las cuentas, ni los secretos del 2FA, ni las webs, ni
  los registros; como uid de servicio, el núcleo solo le deja escribir en su
  carpeta (`/casa/.servicios/panel`).
- **AYUDANTE** (`PANEL --ayudante`, servicio `panel-ayudante`, uid 0): escucha
  en un socket de Unix **dentro de la carpeta del panel**
  (`/casa/.servicios/panel/ayudante.sock`), comprueba con `SO_PEERCRED` que el
  que llama es uid 150 (y PANELD comprueba que el que contesta es uid 0), y
  solo hace **las acciones de su lista**, cada una con sus argumentos
  mirados (nombres con letras permitidas, rutas normalizadas y dentro de su
  sitio, sin «..», sin alias, tamaños con tope). **Sin intérprete de
  órdenes**: lo que ejecuta (SERVICIO, SEGURIDAD, NGINX -t, MARIADB-DUMP,
  ACTUALIZAR, acme.sh con BUSYBOX) va con `execve` y su `argv` fijo, con el
  usuario que toca (las pruebas de nginx como uid 130; las de MariaDB como
  uid 140).
- **La autoridad es el ayudante**: las contraseñas (Argon2id, la base de
  cuentas de Hispa: `programas/usuarios/cuentas.c`), el 2FA, **las sesiones
  y el token CSRF viven en el ayudante**. Cada acción lleva la sesión (y en
  las que cambian algo, el CSRF): si PANELD cae en manos de alguien, sin una
  sesión viva de un administrador no consigue nada del ayudante.

Lo de por qué dos servicios y no uno con `fork` (como SSHD): cada uno tiene
su registro, su usuario y su `SERVICIO estado`, y si PANELD se cae o se
para, el ayudante sigue (y al revés: PANELD dice «el ayudante no contesta»).

## 2. Entrar

1. **Usuario y contraseña**: los de las cuentas de Hispa (las de ENTRAR y
   USUARIOS); solo **administradores**. La comprueba el ayudante (Argon2id;
   1 o 2 s en un equipo viejo: hace de freno).
2. **El segundo paso (2FA), siempre**: **TOTP** (RFC 6238: HMAC-SHA1, 6
   cifras, 30 s, se acepta el paso de antes y el de después; un código ya
   usado no vale otra vez) o **un código de recuperación** (10, de un solo
   uso, guardados con BLAKE2b y su sal). **Sin 2FA no se entra.**
3. **Darse de alta en el 2FA** la primera vez. Por omisión (`alta_web=codigo`
   en `panel.txt`), **con un código de alta de la consola**: el administrador
   escribe en la consola del servidor `ADMIN PANEL alta CUENTA`, que da un
   código de 10 letras (`xxxxx-xxxxx`; **vale 15 minutos y una sola vez**: se borra al usarlo); en el panel,
   tras la contraseña buena, se escribe ese código, y solo entonces el panel
   enseña el QR (`otpauth://totp/...`, hecho en el propio panel, ISO/IEC
   18004, en SVG) y el secreto en base32 (160 bits, para teclearlo en Aegis,
   FreeOTP, Google Authenticator...); hay que escribir un código bueno para
   acabar, y salen los 10 códigos de recuperación (una vez). Así, quien solo
   tenga la contraseña no puede darse de alta él antes que el dueño. Otras
   maneras: `ADMIN PANEL 2fa CUENTA` lo da de alta en la consola (el QR en
   texto, el secreto y los códigos); `alta_web=si`, el alta en la web sin
   código (no recomendado); `alta_web=no`, solo por la consola. Si se pierde
   el móvil y los códigos: `ADMIN PANEL 2fa-quita CUENTA` (vale también para
   una cuenta que ya no es de administrador o que ya no existe: §17.3).
4. **La sesión**: un token de 256 bits al azar (`getrandom`), en la galleta
   `__Host-hispa` con `HttpOnly; Secure; SameSite=Strict; Path=/`; caduca a
   los **30 minutos sin usarla** y a las **12 horas** siempre; como mucho 32
   abiertas (la más vieja fuera). Lo que se guarda en el ayudante: el token
   (comparado en tiempo constante), el usuario, la IP, cuándo, el último uso,
   cuándo fue el último 2FA y el navegador (lo que dice, recortado).
5. **CSRF**: cada sesión tiene su token CSRF (128 bits); todo POST lleva la
   cabecera `X-Hispa-CSRF`; además, PANELD rechaza los POST con un `Origin`
   (o `Sec-Fetch-Site`) de otro sitio. Y SameSite=Strict.
6. **Lo delicado pide el 2FA reciente** (de los últimos 10 minutos; si no,
   el panel lo vuelve a pedir): cambiar la contraseña, quitar el 2FA, la
   terminal, restaurar una base de datos, importar de aaPanel, aplicar una
   actualización, apagar o reiniciar el equipo.
7. **Bloqueos** (como SSHD): cada contraseña mala o 2FA malo cuenta por IP;
   **5 en 10 minutos** vetan la IP **10 minutos en el cortafuegos del
   núcleo** (`/dev/cortafuegos`, `veta=IP:S`), y la vez siguiente el doble
   (hasta 24 h; la reincidencia se olvida tras un día sin fallos). **Por
   cuenta no se bloquea** (cualquiera lo usaría para dejar fuera al
   administrador): se frena, con 5 fallos en 10 minutos, una espera de 15 s
   que se dobla (hasta 4 minutos), **salvo desde las IP de siempre de la
   cuenta** (las que ya entraron bien: `conocidas.txt`). Lo que se rechaza
   por esa espera cuenta para la IP. **La IP** [auditoría srv-c, A1/M2]: el
   nginx del panel habla con PANELD por un socket de Unix
   (`/casa/.servicios/panel/nginx.sock`, en la carpeta del panel: en
   Hispa-64 solo la ven los procesos del uid 150) y PANELD mira con
   `SO_PEERCRED` que el otro lado sea su uid; solo por ahí se cree
   `X-Real-IP` (que pone nginx con `$remote_addr`). Por TCP (127.0.0.1:PUERTO, solo con
   `--puerto`, en las pruebas; desde el 07/12 no hay TCP en la edición de verdad) la IP es la de la conexión, diga lo que diga
   `X-Real-IP`. No hay marca secreta (la de antes, `X-Hispa-Nginx`, la podía
   leer PHP, y `/api/nginx-secreto` la daba sin sesión: fuera). nginx no sabe
   mandar el PROXY protocol en `proxy_pass` de HTTP (solo en `stream`, que no
   va compilado): por eso la cabecera, y la confianza, por el socket.
   **127.0.0.1 y ::1** no se vetan en el cortafuegos ni son «de siempre» de
   nadie, pero con 5 fallos en 10 minutos esperan en el ayudante (30 s que se
   doblan, hasta 15 min) [M3]. Tampoco se vetan 0.0.0.0, ::, multidifusión
   ni 255.255.255.255 [M2]. **IPv6**: cuando 3 direcciones distintas del
   mismo /64 han acabado vetadas, se veta el /64 entero
   (`veta=[PREFIJO::]/64:S`); si el núcleo aún no sabe esa orden (da error),
   se sigue vetando dirección a dirección. La tabla de fallos no olvida las
   que tienen una espera o un veto en marcha. La contraseña siempre pasa por
   Argon2id (también con una cuenta que no existe o que no es de
   administrador: el tiempo y el mensaje son los mismos).
   **Confirmar con el código** (`reconfirma`, el 2FA reciente): mira los
   vetos, y con 5 códigos malos la sesión se cierra [M4].
   **Las sesiones** se cierran (y con ellas, sus terminales: el ayudante mata
   el grupo de la shell) al salir, al caducar (lo mira cada segundo, aunque
   no haya peticiones), al cerrarlas desde Seguridad, al cambiar la
   contraseña (todas las terminales de la cuenta, también la de esta
   sesión) y si la cuenta deja de ser de administrador, se borra o pierde el
   2FA (se mira en cada petición) [M6, B5]. La terminal lleva el CSRF en
   `Sec-WebSocket-Protocol` (`hispa-terminal, csrf-…`), no en la dirección
   (que queda en los registros) [B8].
8. **Solo por Tailscale** (`Seguridad → Solo por Tailscale`): el puerto del
   panel (8443) se abre en el cortafuegos con `:tunel` (solo lo que llega por
   Tailscale o WireGuard) en vez de `:todos`. Desde Internet, el puerto ni
   contesta.
   **O solo desde la red de casa** (07/12/2026): `desde=local` en `panel.txt`,
   el puerto con `:local` (las redes privadas y la misma subred; también una
   máquina virtual con reenvío de puertos, que llega de 10.0.2.2). En
   Seguridad, una lista con las tres (antes, una casilla «abrir a Internet»);
   en la consola, `ADMIN PANEL desde tunel|local|todos`.

## 3. Lo que se guarda

| Dónde | Qué | Quién |
|---|---|---|
| `/casa/.hispa/panel/panel.txt` | los ajustes: `puerto=8443`, `desde=tunel\|todos`, `alta_web=codigo\|si\|no`, `sesion_min=30`, `cliente=apagado\|exigido\|fuera` (§16) | ayudante |
| `/casa/.hispa/panel/clientes/` | (§16) la autoridad de los certificados de cliente: `ca.key` (0600), `ca.pem`, `ca.cnf`, `index.txt` (lo emitido), `emitidos/`, `crl.pem`, `.cerrojo` | ayudante y la consola (root, 0700) |
| `/casa/.conf/nginx-panel/clientes-ca.pem`, `clientes.crl` | (§16) el certificado de la autoridad y la lista de revocados, a la vista del nginx del panel | ayudante (root, 644) |
| `/casa/CUENTA/panel-CUENTA.APARATO.p12` | (§16) el certificado de cliente recién hecho, para bajarlo por SFTP (y borrarlo) | la consola (de la cuenta, 0600) |
| `/casa/.hispa/panel/conocidas.txt` | las IP desde las que ha entrado bien cada cuenta (las 200 últimas); las de una cuenta que se borra o deja de ser de administrador, fuera (§17.3) | ayudante (y quien crea cuentas: `cu_olvida`) |
| `/casa/.hispa/panel/nginx-panel.hash` | el BLAKE2b de la configuración del nginx del panel (se mira antes de cada recarga) | ayudante (0600) |
| `/casa/.conf/nginx-panel/nginx.conf`, `openssl.cnf` | la configuración del nginx del panel (sin secretos) | ayudante (root; la leen todos) |
| `/casa/.conf/php/webs.ini` | el `open_basedir` de cada web (`[PATH=webs/DOMINIO]`) | ayudante (root; lo lee PHP-FPM) |
| `/casa/.servicios/nginx-panel/` | la clave y el certificado del panel, acme.sh del panel (`acme/`), el reto HTTP-01 (`reto/`) | uid 150 (ni nginx de las webs ni PHP la ven) |
| `/casa/.hispa/servicios/nginx-panel.servicio` | el nginx del panel (`usuario=panel`) | ayudante |
| `/casa/.hispa/panel/2fa.txt` | por cuenta: el secreto TOTP (base32), el último paso usado y los códigos de recuperación (BLAKE2b con sal); los códigos de alta de la consola (BLAKE2b, 15 minutos). Se escribe con el cerrojo de las cuentas y solo lo de una cuenta cada vez; lo de una cuenta que se borra o deja de ser de administrador, fuera (§17) | ayudante y la consola (0600); quien crea cuentas (`cu_olvida`) |
| `/casa/.hispa/usuarios`, `usuarios.cerrojo` | las cuentas (no es del panel: `programas/usuarios/cuentas.c`) y su cerrojo (flock): el panel solo cambia ahí la contraseña propia, con `cu_cambia` (§17.1) | USUARIOS, ENTRAR, VENTANAS y el ayudante (root) |
| `/casa/.hispa/panel/tareas/` | lo que dicen las tareas largas (copias, certificados, actualizaciones) | ayudante |
| `/casa/.hispa/panel/copias.txt`, `/casa/.hispa/servicios/cron.txt` | las copias programadas y las tareas programadas | ayudante |
| `/casa/.hispa/registro/panel.log`, `panel-ayudante.log` | lo que pasa (quién entra, desde dónde, qué cambia) | SERVICIO |
| `/casa/.servicios/panel/` | el socket del ayudante; nada más | uid 150 |

`/casa/.hispa` solo la lee uid 0 (el núcleo lo niega a los demás).

## 4. La API (de PANELD) y las acciones (del ayudante)

PANELD: `GET /` (la página), `GET /panel.css`, `GET /panel.js`, `GET
/qr.svg?...` (solo el de la sesión de alta), y `POST /api/ACCION` (formulario
`application/x-www-form-urlencoded`, o el cuerpo tal cual para subir
archivos), que contesta JSON. Cabeceras de siempre: `Content-Security-Policy:
default-src 'self'; img-src 'self' data:; frame-ancestors 'none';
form-action 'self'; base-uri 'none'`, `X-Content-Type-Options: nosniff`,
`Referrer-Policy: no-referrer`, `Cache-Control: no-store` en la API,
`X-Frame-Options: DENY`.

El HTTP: una petición de 16 KB de cabeceras como mucho, 64 líneas, cuerpo
con `Content-Length` (nada de `chunked`), 32 MB como mucho (subir
archivos) y 64 KB en lo demás; 15 s para llegar la petición entera; 16
conexiones a la vez (un proceso hijo por conexión, con su plazo); lo mal
formado, 400 y cerrar.

Entre PANELD y el ayudante: un mensaje es `u32 longitud` + campos (`u32
longitud` + octetos), 32 MB como mucho; el primer campo, la acción; luego la
sesión, el CSRF, la IP y el navegador (los ve el ayudante, no los decide
PANELD), y los argumentos `clave=valor`. La respuesta: `bien`/`mal`, el
texto para la persona y los datos (JSON).

Las acciones (la lista cerrada, la de `ayudante.c`): `entra`, `alta-2fa`,
`entra-2fa`, `sesion`, `sal`, `sesiones`, `cierra-sesion`, `reconfirma` (el
código otra vez: el 2FA reciente); `clave` (cambiar **la contraseña propia**),
`codigos` (códigos de recuperación nuevos), `dosf` (cuántos quedan),
`ajustes`, `equipo`; `estado` (Inicio); `servicios`, `servicio` (arranca,
para, reinicia, activa, desactiva), `registro-servicio`; `cortafuegos`,
`abre`, `cierra`, `veta`, `perdona`; `registros`, `registro`;
`actualizaciones`, `actualiza`; `tarea-mira` (lo que va diciendo una tarea
larga); `webs`, `web-crea`, `web-cambia` (PHP, redirección), `web-borra`,
`web-ssl`; `archivos`, `archivo-lee`, `archivo-baja`, `archivo-escribe`,
`puede-subir`, `archivo-sube`, `archivo-borra`, `carpeta-crea`,
`archivo-renombra`; `tareas`, `tarea-pon`, `tarea-quita`; `bases`,
`base-crea`, `base-borra`, `base-copia`, `base-restaura`; `copias`,
`copia-pon`, `copia-quita`, `copia-ya`, `copia-llave`; `importa`;
`panel-nginx`, `panel-dominio`; `terminal`.

**No hay ninguna acción de la web que quite ni que dé de alta el 2FA de una
cuenta que ya lo tiene** (aquí se citaba una `quita-2fa` que no ha existido
nunca), ni que toque otra cuenta: quitar el 2FA es de la consola
(`ADMIN PANEL 2fa-quita CUENTA`), y darlo de alta otra vez también
(`ADMIN PANEL 2fa CUENTA`, o `ADMIN PANEL alta CUENTA` y el alta en la web al
entrar). Las cuentas, hoy, solo con `USUARIOS` (§17).

Las rutas de Archivos: siempre dentro de `/casa/.servicios/nginx/webs/`
(normalizadas a mano, componente a componente: sin «..», sin «.», sin «//»,
sin letras de control ni «\»; el último componente no puede ser un enlace).

## 5. La interfaz: accesible

Carlos es daltónico, y hay que poder usarlo con prisa desde el móvil:

- **Nunca el color solo**: todo estado lleva **icono y texto**: «✔ En
  marcha», «✖ Parado», «⚠ FALLIDO», «⏳ Esperando», «✔ Hecho»; los avisos,
  «⚠ Cuidado: ...»; los errores, «✖ No se ha podido: ...». Los colores (verde
  azulado, gris, naranja oscuro) son un extra.
- **Letra grande** (base 19 px, títulos 24-28 px), **botones grandes** (48 px
  de alto como mínimo, 44 en el móvil), mucho contraste (más de 7:1 en el
  texto normal, en claro y en oscuro).
- **Modo claro y modo oscuro**: el del sistema (`prefers-color-scheme`) y un
  botón para cambiarlo (se guarda en el navegador).
- **El móvil**: el menú se pliega en un botón «☰ Menú»; las tablas pasan a
  fichas.
- **Teclado y lectores de pantalla**: el foco se ve (un borde grueso), todo
  se llega con Tab, cada botón dice lo que hace («Parar nginx», no «Parar»),
  los avisos van a una zona `aria-live`.
- **Todo en español** (ni «Dashboard», ni «Status», ni «Firewall»).
- **Nada de fuera**: sin CDN, sin letras de Google, sin bibliotecas: el panel
  no sale a Internet.

## 6. Los apartados

| Apartado | Qué hace | Estado |
|---|---|---|
| **Inicio** | CPU (uso, si el núcleo lo da: `/proc/stat`), memoria (`sysinfo`), disco (`statfs` de la casa y del sistema), red (`/proc/net/dev`: recibido y enviado por segundo), lo que lleva encendido, cuántos procesos; los servicios con su estado; se pone al día cada 3 s | hecho |
| **Servicios** | la lista de SERVICIO; arrancar, parar, reiniciar, al encender sí/no; ver su registro | hecho |
| **Cortafuegos** | encendido o no, los puertos abiertos (abrir uno: puerto, tcp/udp, desde dónde; cerrarlo), las IP vetadas (vetar a mano, perdonar), las SYN cookies | hecho |
| **Registros** | los registros de `/casa/.hispa/registro` (los últimos 200 renglones, con buscar) | hecho |
| **Webs** | las webs de nginx (`/casa/.servicios/nginx/webs/DOMINIO`): crear (con su carpeta y un `index.html`), PHP sí/no, redirección (a otra dirección, o de http a https), alias (www), borrar (a la papelera: `webs/.papelera/`); cada una, su `sitio.conf` (un `server`), comprobado con `NGINX -t` (como uid 130) antes de reiniciar nginx; si no pasa, se deja como estaba; SSL: pedirlo a Let's Encrypt con acme.sh (tarea larga; HTTP-01) | hecho (SSL: preparado; sin Internet no se ha probado la emisión: §12) |
| **Bases de datos** | MariaDB (127.0.0.1:3306), con su cliente como uid 140 y `root.cnf`: crear base y usuario (contraseña al azar), borrar (escribiendo su nombre, 2FA reciente), copia (`mariadb-dump`, tarea larga, a `/casa/.servicios/mariadb/copias/`) | hecho, también restaurar (§12) |
| **Archivos** | gestor dentro de las webs: ver carpetas, subir, bajar, editar texto (hasta 2 MB), crear carpeta, renombrar, borrar | hecho |
| **Seguridad** | las sesiones abiertas (cerrar una o todas las demás de la cuenta), desde dónde se abre el panel y cuánto dura la sesión, poner nginx delante y la huella del certificado, un dominio para el panel, el 2FA propio (si está activo, cuántos códigos de recuperación quedan y pedir códigos nuevos; **darlo de alta otra vez no se hace aquí**: en la consola, `ADMIN PANEL 2fa CUENTA`) y cambiar la contraseña propia | hecho |
| **Actualizaciones** | `ACTUALIZAR estado` y `lista`, y aplicar (`--si`, tarea larga; con el 2FA reciente) | hecho (sin probar en QEMU: §12) |
| **Tareas programadas** | CRON (servicio propio, §7): la lista, añadir (con el 2FA reciente) y quitar | hecho |
| **Copias programadas** | de una web (tar) o de una base (volcado SQL), con su «cuándo» (una línea de CRON: `PANEL --copia NOMBRE`), a `/casa/copias`, guardando las N últimas; «hacer ahora» | hecho, a disco y a otro servidor por SFTP (§12) |
| **FTP/SFTP** | SFTP (SFTPD, el subsistema de SSHD), con las cuentas de Hispa; FTP en claro, no | hecho (§12); por web, falta |
| **Terminal** | WebSocket + pty, ORDENES como la cuenta, solo con el 2FA reciente. **Desde ella se puede usar `ADMIN`** (con la contraseña de un administrador): todo lo que es «solo de la consola» se alcanza también por aquí (§17.6) | hecho (§12) |
| **Importar de aaPanel** | su `default.db` (SQLite): las webs (con www si lo tenía) y las bases (vacías, contraseñas nuevas); primero se mira, luego se importa; el aaPanel de origen no se toca | hecho |

## 7. CRON

Hispa-64 no tenía cron. **CRON** (`PANEL --cron`, servicio `cron`, uid 0):
lee `/casa/.hispa/servicios/cron.txt` (lo escribe el ayudante; también se
puede escribir a mano), una tarea por línea con el formato de crontab de 5
campos y el usuario:

    # minuto hora día-del-mes mes día-de-la-semana usuario orden...
    */15  *  *  *  *   web    /casa/.servicios/web/limpia.sh
    30    3  *  *  *   root   PANEL --copia-ya diaria

Los campos: `*`, números, listas `1,15`, rangos `1-5`, pasos `*/5` y `1-30/2`;
día del mes y día de la semana, con la regla de crontab (si los dos no son
`*`, vale cualquiera de los dos). El usuario: `root`, uno de servicio o una
cuenta. La orden, sin intérprete (las comillas agrupan, como en
`orden=` de SERVICIO). Cada ejecución, en su grupo de procesos, con el
usuario (y no puede volver a uid 0), 1 hora como mucho (luego SIGTERM y
SIGKILL al grupo); lo que dice va a `/casa/.hispa/registro/cron.log`.
Mira la hora cada minuto en punto; si el reloj salta hacia delante (HORAD),
no hace las de en medio; hacia atrás, no repite.

## 8. nginx delante del panel

[auditoría srv-c, A1] **El panel tiene su propio nginx** (otro proceso del
mismo programa `NGINX`, el servicio `nginx-panel`, como `panel`, uid 150),
no el de las webs. Antes iba en `webs/_panel/` del nginx de las webs, del uid
`web` (130), que es también el de PHP-FPM: cualquier web PHP comprometida
leía la clave TLS y la marca, y podía reescribir el `server` del panel. Con
los permisos no se arregla: el núcleo decide el dueño por la ruta (una
carpeta es de un solo uid y los demás ni la ven, SERVIDOR.md §10.1), y nginx
y PHP tienen que compartir las webs, así que tienen el mismo uid. Lo que se
separa es el panel:

- `/casa/.conf/nginx-panel/nginx.conf`: su configuración entera. La escribe
  el ayudante (root), la leen todos (no tiene secretos), nadie más la
  cambia; antes de cada recarga el ayudante la compara (BLAKE2b) con la que
  escribiría y con el apuntado, y si no es la suya, la rehace y lo apunta.
- `/casa/.servicios/nginx-panel/`: su carpeta (uid 150): `clave.pem` y
  `fullchain.pem` (la clave nace aquí: el certificado propio lo hace
  `OPENSSL` como `panel`; el de Let's Encrypt, acme.sh como `panel` con su
  casa en `acme/`), `reto/`, `tmp/`, `registros/`, `nginx.pid`.
- `/casa/.hispa/servicios/nginx-panel.servicio`: lo escribe el ayudante al
  poner nginx delante; el gestor lo lee (`lee`) y lo arranca (o
  `activa nginx-panel` si no estaba en marcha); las recargas, `NGINX -t` y
  `-s reload` como `panel`.

Su `server`: `listen 8443 ssl` (y `[::]`), `proxy_pass
http://unix:/casa/.servicios/panel/nginx.sock:;`, `X-Real-IP $remote_addr`,
`Upgrade`/`Connection` para la terminal, HSTS, 33 MB de cuerpo; y otro en
`127.0.0.1:8089` que solo sirve `/.well-known/acme-challenge/` de `reto/`: el
nginx de las webs, en el 80, le pasa los retos que no tiene
(`location @hispa_reto_panel` en `nginx.conf` del paquete y en el `server`
de cada web), y así acme.sh del panel no escribe en las webs. Al arrancar, si el
ayudante encuentra el `webs/_panel` de antes, lo pasa a la papelera de las
webs **sin la clave** y deja pendiente rehacer el nginx del panel con un
certificado nuevo (**la huella cambia**: `ADMIN PANEL huella`).

**El `open_basedir` de cada web**: `/casa/.conf/php/webs.ini` (del ayudante;
PHP-FPM lo lee por `PHP_INI_SCAN_DIR`, en `php-fpm.servicio`), una sección
`[PATH=…/webs/DOMINIO]` por web con `open_basedir` = su carpeta (y
`/autoridades.pem`), y sus sesiones y temporales dentro
(`webs/DOMINIO/.sesiones`, `.tmp`: nginx solo sirve `publico/`). Se rehace al
crear o borrar una web y al arrancar (y si cambia, se reinicia php-fpm si
estaba en marcha). Lo de `php-fpm.conf` (las webs enteras) queda como el
límite de fuera. **Ojo: no es aislamiento entre webs.** Todas son del
mismo uid (130): una web comprometida que consiga ejecutar fuera de PHP (o un
fallo de PHP) ve las demás. Por eso `php.ini` quita `system`, `exec`,
`proc_open`, `passthru`, `shell_exec`, `popen` y `pcntl_exec` (07/12/2026):
sin ellas, el `open_basedir` aguanta lo que hace PHP, pero sigue siendo un
freno, no una pared. Con más de 2000 webs, `webs.ini` no se rehace (falla
cerrado: no se escribe uno al que le falten); y si PHP-FPM no coge el nuevo
(no se reinicia), la web nueva se crea **sin PHP** y el Panel lo dice.

### 8.1 Lo que quedaba abierto del P1, cerrado (07/12/2026, Claude 2)

PHP y el nginx de las webs siguen siendo el mismo uid (130), y antes el
`server` de cada web era `webs/DOMINIO/sitio.conf`, suyo: una web comprometida
cambiaba el nginx de todas (p. ej. un `listen 8443` para quitarle el puerto
al del panel cuando este estuviera parado). Y aunque no tocara nginx, PHP
mismo podía escuchar en el 8443 (el núcleo no tenía puertos «de nadie»). Se
cierra por los dos lados:

1. **Los `server` de las webs, fuera de su alcance.** Lo escribe el ayudante
   (uid 0) y nginx solo lo lee:
   - `/casa/.hispa/panel/webs/DOMINIO.txt` (600, solo uid 0): sus ajustes
     (`php`, `www`, `https`, `redir`). Es lo que vale; `webs/DOMINIO/panel.txt`
     sigue (una copia, para que la copia de la web los lleve), pero si una
     web lo cambia no pasa nada.
   - `/casa/.conf/nginx-webs/DOMINIO.conf` (755/644): su `server`, hecho de
     esos ajustes (y de si hay certificado). `nginx.conf` del paquete incluye
     `/casa/.conf/nginx-webs/*.conf` (ya no `webs/*.*/sitio.conf`).
   - `/casa/.hispa/panel/nginx-webs.hash` (600): el BLAKE2b de cada `.conf`.
     **Antes de cada `nginx -t` y recarga** del nginx de las webs, el ayudante
     los compara (`sitios_mira`): si uno no es el apuntado, sobra (sin
     ajustes, o un nombre que no es de una web) o falta, los rehace todos
     desde los ajustes, quita lo que sobra y lo apunta en el registro. Igual
     que con la configuración del nginx del panel.
   - **Las webs de antes**: al arrancar, el ayudante pasa los ajustes de su
     `panel.txt` (mirados: la redirección con `redir_valida`) a
     `.hispa/panel/webs/`, quita los `webs/*/sitio.conf` (nginx ya no los
     lee), rehace los `server` y recarga nginx.
2. **El puerto del panel, reservado en el núcleo para el uid 150.**
   `/dev/cortafuegos` sabe `reserva=PUERTO/tcp:UID` y `libera=PUERTO/tcp`
   (hasta 8): un puerto reservado solo lo liga (bind) ese uid efectivo o
   uid 0; los demás, **EACCES** (y no sale nunca como puerto de salida).
   SEGURIDAD lo pone al arrancar, antes que nginx y PHP (`cf_reserva`; en la
   edición servidor, por omisión, `8443/tcp:150,8089/tcp:150`); el ayudante,
   otra vez al arrancar (con el puerto que diga su `panel.txt`; si no es el
   8443, lo guarda en `cf_reserva`). `borrar` no las quita. Leer
   `/dev/cortafuegos` da `reservado=8443/tcp:150` y `reservas_negadas=N`.
   Así, aunque el nginx del panel esté parado, ni PHP ni el nginx de las
   webs pueden escuchar en el 8443 ni en el 8089 (el reto de acme del panel:
   quien lo tuviera podría pedir un certificado de panel.DOMINIO).
3. **PANELD ya no escucha por TCP.** Antes, también en `127.0.0.1:8090`
   (desde el propio equipo, y por tanto desde PHP). Ahora solo su socket de
   Unix (el del nginx del panel, con SO_PEERCRED); por TCP solo con
   `--puerto PUERTO`, que es de las pruebas (avisa en el registro).

**DeepSeek de abogado del diablo (07/12/2026) sobre 1-3**, 12 puntos:

- *Arreglado*: (a) una carpeta nueva en `webs/` (la puede hacer PHP) con su
  `panel.txt` se daba de alta sola al listar o al arrancar: ahora las webs
  de antes se pasan **una sola vez** (marca `.hispa/panel/webs/.pasadas`) y
  después una carpeta sin ajustes no es una web del Panel (ni sale en la
  lista ni se le hace `server`); (b) al escribir un `server` se apuntaba el
  BLAKE2b de todos los demás tal cual: ahora antes se miran (y se rehacen);
  (c) la reserva vale también para UDP (nada de QUIC en el 8443); (d)
  php-fpm `necesita=cortafuegos` (como nginx): arrancan después de que
  SEGURIDAD haya reservado los puertos (lo que ya estuviera ligado antes de
  reservar, sigue: el núcleo no lo echa); (e) en SEGURIDAD, la línea para el
  cortafuegos con su tope comprobado.
- *No aplica*: la carrera entre reservar y `bind` (los dos van con el
  cerrojo de la red); dominios con mayúsculas (`dominio_valido` solo deja
  minúsculas).
- *Queda (BAJO, a sabiendas)*: la pasada única de las webs de antes se fía
  de su `panel.txt` (valores mirados; la redirección, sin `;{}` ni
  espacios); los certificados de cada web siguen en su carpeta (uid 130: una
  web comprometida puede romper el `nginx -t` de todas, como antes, pero no
  tocar el panel); `--puerto`/`--directo` siguen en el programa (solo los
  pone quien escribe el `.servicio`, que es root); si `cf_reserva` se vacía
  a mano, el ayudante lo vuelve a reservar al arrancar.

**La revisión del PANEL que comprobó Claude 1 (DeepSeek, 07/12/2026)**, en
QEMU de verdad (parte `panel-pila`):

- (1) `registros/` y `tmp/` del nginx del panel: los hace ya el ayudante.
  Y la configuración se escribe **antes** del `.servicio`, y el gestor lo lee
  al final (con el certificado hecho): antes, el primer arranque fallaba
  («nginx.conf: No such file»).
- (2) La migración de `webs/_panel` deja el pendiente «nginx delante del
  panel», que el ayudante hace al arrancar: en QEMU sale «bien» y nginx-panel
  queda en marcha (el que no arrancaba era por `jb_fmt`, SERVIDOR.md §19.3).
- (3) y (9): el 8090 y el `sitio.conf` de las webs, §8.1.
- (5) `disable_functions` en `php.ini` (y la prueba lo mira desde PHP); el
  aviso de que no es aislamiento, arriba.
- (6) Más de 2000 webs: `webs.ini` no se rehace (falla cerrado).
- (8) Si php-fpm no coge el `webs.ini` nuevo, la web se crea sin PHP (y se
  escribe el `webs.ini` antes de que nginx la sirva).
- (10) PANELD crea la carpeta de su socket si falta (0700).
- (11) X25519MLKEM768 y `http2 on`: `nginx -t` del nginx de Hispa-64 los
  acepta y `openssl s_client` negocia X25519MLKEM768 con el 8443.
- (12) Si no se puede borrar la clave del `webs/_panel` de antes, no se
  mueve a la papelera (se apunta y se reintenta al arrancar).
- (4) y (7): falsos (lo comprobó Claude 1).

(TLS 1.3 con X25519MLKEM768, como en `nginx.conf` del paquete.) El
certificado: uno propio (el navegador avisa la primera vez, como en aaPanel)
hecho con la orden `OPENSSL` del paquete `acme`, o el de panel.DOMINIO con
Let's Encrypt. Abrir el puerto: `cf_abrir=8443/tcp:tunel` (solo Tailscale) o
`:todos`.

Sin nginx (las pruebas, o si nginx se rompe): `PANEL --servicio --directo
IP:PUERTO` escucha en esa IP (solo con esa opción explícita, y avisa en el
registro de que va sin TLS); `--puerto PUERTO`, en 127.0.0.1 (lo mismo: solo
pruebas).

## 9. Cómo se usa

En el servidor (lo hará la imagen de Hispa-Servidor; mientras, a mano): el
programa `PANEL` en la unidad, y en `/sistema/servicios/` (o en
`/casa/.hispa/servicios/`) los tres archivos de
`programas/servidor/panel/servicios/`: `panel-ayudante.servicio` (uid 0),
`panel.servicio` (usuario `panel`, uid 150, `limite_memoria=512`,
`limite_procesos=40`) y `cron.servicio` (uid 0). Luego:

    ADMIN PANEL alta anamaria              (el código de alta del 2FA, 15 minutos)
    (en el panel: Seguridad → «Poner nginx delante (TLS)»: el nginx del panel,
     su certificado propio con OPENSSL y el puerto 8443 abierto solo por Tailscale)

y en el navegador, `https://IP-DE-TAILSCALE:8443/`. Sin nginx (o para probar):
`orden=PANEL --servicio --directo 0.0.0.0:8091` y abrir el 8091 (va SIN TLS:
solo pruebas).

## 10. Las pruebas

- **En el anfitrión** (`panel/pruebas/pruebas_panel.sh SALIDA`, Linux, sin
  root; 62 de 62 el 07/12/2026, en el VPS y en el PC de Albinyana): las piezas (SHA-1 de FIPS 180-2, HMAC-SHA1
  del RFC 2202, base32 del RFC 4648, **TOTP con los 6 vectores del RFC 6238**,
  la ventana de ±1 paso, la repetición, 30 peticiones HTTP buenas y malas,
  las rutas, el crontab, los dominios, el QR) y de punta a punta, con el
  gestor, el ayudante y PANELD de verdad: la página y sus cabeceras, sin
  Origin o de otro sitio no, la contraseña mala / de una cuenta que no es de
  administrador / de una que no existe (el mismo mensaje), el alta con el
  código de la consola, **el QR leído por zbarimg**, el TOTP, la galleta
  (HttpOnly, SameSite=Strict), Inicio, Servicios (sin CSRF no; parar y
  arrancar), Registros (sin «..»), Cortafuegos (vetar y perdonar), Webs (un
  dominio con «;include» no; una redirección con «;}» no; su `sitio.conf`),
  Archivos (texto con ñ, binario de 76 KB subido y bajado igual, «..» y
  `_panel` no), el 2FA reciente (403 y confirmar; el código ya usado no),
  Tareas (una con un salto de línea escondido, no), los códigos de
  recuperación (uno vale una vez), cerrar las demás sesiones, salir, los
  vetos (por TCP no se cree X-Real-IP y 127.0.0.1 espera tras 5 fallos; por
  el socket del nginx del panel, 5 fallos → `veta=IP:600`; 3 direcciones de un
  /64 → `veta=[PREFIJO::]/64:600`), lo de la auditoría srv-c (el nginx del
  panel aparte y su hash, el `webs/_panel` de antes fuera, `webs.ini`,
  M1, M4, M6, B1, B3, B5, B8), ninguna contraseña en los registros, **CRON** (una tarea de
  verdad en el minuto), una copia de una web (tar, se guardan N), las bases
  de datos con un MARIADB de mentira (lo que se le pide; un nombre con
  «\`; DROP», no) e **importar de un aaPanel** (un `default.db` de SQLite).
- **Segunda vuelta, en QEMU**: `panel-pila` 14 de 14 (nginx y MariaDB de
  verdad), `panel-sftp` 2 de 2, `panel` 48 de 48 (con la terminal: «MSERV
  yo» por el WebSocket dice uid 1000); en el anfitrión, 68 de 68.
- **En QEMU** (`pruebas_servidor.sh T panel`): Hispa-64 con `servidor` y la
  casa en NVMe; SERVICIO arranca el ayudante, PANELD (uid 150) y CRON; la
  misma prueba de punta a punta por la red de QEMU (directo, puerto 8091):
  entrar con contraseña + alta del 2FA (el código, por SSH: `PANEL alta`) +
  TOTP, Inicio con la CPU de `/proc/stat`, parar y arrancar un servicio,
  abrir y cerrar un puerto (SEGURIDAD), vetar a mano, un registro, Webs,
  Archivos; sin 2FA no se entra; 5 fallos desde 10.0.2.2: vetada en el
  cortafuegos del núcleo; y apagar. **47 de 47** (07/12/2026, PC de
  Albinyana, QEMU con KVM). El código de alta lo pone la prueba en la casa
  como lo dejaría `PANEL alta` (con cuentas en la casa, root no entra por SSH
  a pedirlo).
- **Capturas** (`panel/pruebas/capturas_qemu.sh` en QEMU y `capturas.js`, Chrome con
  playwright-core): cada apartado, claro y oscuro, escritorio y móvil.

## 11. La revisión de DeepSeek (abogado del diablo, 06/12/2026)

Lo que se ha hecho caso:

- **El alta del 2FA en la primera entrada (TOFU)**: ya no basta la
  contraseña; por omisión, el código de alta de la consola (§2.3).
- **Root escribiendo donde escribe una web**: todo lo de las webs y Archivos
  se hace en un hijo que baja a uid 130 (el núcleo impide lo demás); nada
  de uid 0 sigue enlaces de ahí.
- **Inyección en `sitio.conf`**: el dominio, solo letras, cifras, «-» y
  puntos (sin `_`, `*`, `;`, `{`, `$`, `#`, espacios ni saltos); la
  redirección, `https?://` + host + ruta con letras sin nada de eso; se
  escribe desde una plantilla fija; `_panel` y `.papelera`, reservados; y
  `NGINX -t` antes de reiniciar (si no pasa, se deja como estaba).
- **Cron de root**: cada tarea nueva pide el 2FA reciente; nada de saltos de
  línea ni letras de control; el «cuándo», analizado entero.
- **X-Real-IP**: solo por el socket del nginx del panel, con su uid (§2.7).
- **El bloqueo de la cuenta como arma**: no hay bloqueo, hay freno, y no
  frena desde las IP de siempre (§2.7).
- **Fijación de sesión**: la galleta solo existe tras el 2FA; lo de antes
  (la contraseña buena) es un billete aparte, de 3 minutos, de un uso, atado
  a la IP, 3 por IP como mucho; al cambiar la contraseña se cierran las
  demás sesiones.
- **Cambiar la contraseña** pide la de ahora y el 2FA reciente; **quitar el
  2FA**, solo en la consola.
- **Repetición del TOTP y de los códigos**: el ayudante hace una cosa cada
  vez y guarda el último paso (o quita el código) **antes** de dar la sesión.
- **Tiempos y enumeración**: Argon2id siempre (una contraseña falsa para la
  cuenta que no existe); el mismo mensaje.
- **aaPanel**: el `default.db` se lee con SQLite **en memoria**
  (`sqlite3_deserialize`, de solo leer), sin extensiones, sin
  disparadores ni vistas, `DEFENSIVE`, en un hijo de uid «nadie»; de lo que
  sale solo se usan los nombres, mirados otra vez; no se traen cuentas, ni
  contraseñas, ni cron, ni configuraciones.
- **CSRF**: sin `Origin` hace falta `Sec-Fetch-Site: same-origin`; si no, 403.
- **Lo secreto en los registros**: ni contraseñas, ni códigos, ni galletas,
  ni el secreto del TOTP (la prueba lo mira); `Cache-Control: no-store` en todo.

Lo que no, y por qué:

- «PANELD es parte de lo que hay que creerse»: cierto para las contraseñas
  que pasan por él mientras alguien entra (como cualquier servidor web); se
  documenta. Lo que se gana con el ayudante: sin una sesión viva y el 2FA
  reciente, un PANELD comprometido no hace nada de uid 0.
- «El socket en un sitio de root, 0660 root:panel»: el núcleo de Hispa-64 no
  deja a un uid de servicio conectar a un socket fuera de su carpeta (se
  mira como escribir ahí). En su carpeta, lo peor que puede hacer el panel es
  quitarse el socket a sí mismo. Cada lado mira al otro con SO_PEERCRED.
- `openat2(RESOLVE_BENEATH)`: el núcleo no lo tiene; lo mismo se consigue
  bajando a uid 130 (el núcleo pone los límites).
- «32 MB por conexión»: PANELD tiene `limite_memoria=512` y 16 conexiones; nginx
  delante corta antes (`client_max_body_size 33m`). Subir a trozos, más
  adelante.
- «La lista de nombres (Host)»: con TLS y SameSite=Strict, un nombre falso
  (DNS rebinding) no lleva la galleta; queda como mejora.

## 12. La segunda vuelta (07/12/2026): la pila de verdad, SFTP y la terminal

- **Detrás del nginx real** (paquete de h64srv-pila): `Seguridad → Poner nginx
  delante` (la acción `panel-nginx`, con el 2FA reciente) escribe
  (antes) `webs/_panel/sitio.conf` (como uid 130; ahora, el nginx del panel: §8), hace el certificado propio con la
  orden `OPENSSL` del paquete `acme` (P-256, 10 años, con su `openssl.cnf`),
  pasa `NGINX -t` como «web» y reinicia nginx. El panel queda en
  `https://…:8443` con **TLS 1.3 y X25519MLKEM768** (openssl s_client 3.5 lo
  dice), HSTS y la CSP del panel. PANELD sabe que una petición ha llegado por
  nginx (desde 127.0.0.1 y con la marca) y entonces pide `Origin: https://`;
  `X-Real-IP` la pone nginx (la del cliente, si la manda, se pisa) y sin la
  marca no se cree. Probado en QEMU con los paquetes de verdad
  (`pruebas_servidor.sh T panel-pila`).
- **MariaDB de verdad** (paquete de h64srv-mariadb, usuario «datos»): crear
  base y usuario, la lista y su tamaño, copia (`MARIADB-DUMP` como uid 140, a
  `/casa/.servicios/mariadb/copias/`; la carpeta la hace «datos», que el núcleo
  pone el dueño por la ruta), borrar (con el 2FA reciente) y **restaurar**
  (`MARIADB -e "source …"` como uid 140, con el 2FA reciente): la base vuelve.
- **SFTP**: **SFTPD** (`programas/seguridad/ssh/sftpd.c`), un servidor de
  SFTP propio, protocolo 3 escrito desde draft-ietf-secsh-filexfer-02 (INIT,
  OPEN, CLOSE, READ, WRITE, LSTAT, FSTAT, SETSTAT, FSETSTAT, OPENDIR, READDIR,
  REMOVE, MKDIR, RMDIR, REALPATH, STAT, RENAME; READLINK y SYMLINK, no): **«/»
  es la casa del usuario** (un «..» no pasa de ahí), sin enlaces (lstat de
  cada parte y O_NOFOLLOW), y lo demás lo pone el núcleo (corre como el
  usuario). **SSHD** lo arranca con `subsystem sftp` (como el usuario que ha
  entrado, en su casa, sin terminal). Probado con el `sftp` de OpenSSH:
  directo (`sftp -D`) en el anfitrión y contra SSHD de Hispa-64 en QEMU.
  Para las webs (el apartado FTP/SFTP): FTP en claro, no; SFTP, sí, con una
  cuenta de Hispa (su casa). Una cuenta de SFTP encerrada en la carpeta de
  una web (uid 130) queda para más adelante.
- **Copias a otro servidor**: el destino `sftp:USUARIO@EQUIPO:PUERTO:/ruta` en
  cada copia programada; `PANEL --copia` manda el archivo con un cliente de
  SFTP propio (OPEN, WRITE a trozos de 32 KB, CLOSE) por **`SSH -s`** (el
  cliente de Hispa-64, nuevo: `-s` pide un subsistema y `--acepta-nuevo`
  recuerda un equipo nuevo sin preguntar; si su llave cambia, no se entra),
  con la llave del panel (`/casa/.hispa/panel/.ssh/id_ed25519`; la pública,
  en Copias → «Ver la llave del panel», para el `authorized_keys` de allí).
  Probado en QEMU contra el sshd de OpenSSH del anfitrión (con sftp-server).
  DeepSeek revisó SFTPD: abrir solo archivos de verdad (O_NONBLOCK y S_ISREG:
  una tubería con nombre ya no lo cuelga), READDIR con fstatat desde la
  carpeta abierta y con tope de entradas por vuelta; la carrera con un enlace
  no da nada (SFTPD corre como el usuario).
- **La terminal web** (apartado «Terminal»): WebSocket (RFC 6455, el saludo
  con SHA-1 y base64 propios) en `GET /api/terminal?csrf=…` (Origin
  exacto, la galleta, el CSRF y el **2FA de los últimos 10 minutos**); el
  ayudante abre **ORDENES en un pty como la cuenta que ha entrado** (no root:
  lo de administrador, con `ADMIN` delante y la contraseña: **la terminal web
  puede usar `ADMIN`**, §17.6), 4 a la vez como mucho, y pasa el
  lado maestro a PANELD por el socket (`SCM_RIGHTS`); PANELD une los dos.
  Media hora sin nada, se cierra. La página: una línea para escribir y lo que
  sale (sin colores: `TERM=dumb`), Ctrl+C.

## 12 bis. La tercera vuelta (07/12/2026): lo de por omisión

- **Por omisión, el panel solo se ve por Tailscale (o WireGuard) y en el
  propio equipo**: `panel.txt` dice `desde=tunel` si no hay nada; **al
  arrancar**, el ayudante mira lo guardado en `seguridad.txt` y, si el puerto
  del panel (8443) está abierto de otra manera (por ejemplo `:todos`), lo
  deja en `8443/tcp:tunel` (con SEGURIDAD) y lo dice en su registro; lo mismo
  al poner nginx delante. PANELD, solo por su socket de Unix (antes, también 127.0.0.1:8090; §8.1). **Abrirlo a Internet**
  es una casilla de Seguridad, con un aviso claro, una pregunta y el 2FA
  reciente. Probado en QEMU: con «8443/tcp:todos» en la casa al instalar,
  tras arrancar queda «:tunel»; con nginx delante, desde fuera de Tailscale
  el 8443 ni contesta, y tras «abrir a Internet», sí.
- **El código de alta del 2FA**: de un solo uso (se borra de `2fa.txt` al
  usarlo) y **15 minutos** (antes, una hora). Probado: usado, no vale otra vez;
  pasado su tiempo, no vale (en el anfitrión, con un tiempo más corto solo en
  modo de prueba: `HISPA_PANEL_ALTA_S`).
- **El certificado propio** (P-256, el de por omisión) y **su huella SHA-256**
  (SHA-256 escrito desde FIPS 180-4): sale al hacerlo (en la respuesta y en el
  registro del ayudante, que es la consola con `servicios=eco`), en Seguridad,
  y con **`ADMIN PANEL huella`** en la consola. Probado: es la misma que da
  `openssl x509 -fingerprint -sha256` del certificado que sirve nginx.
- **Un dominio** (Seguridad → «Un dominio para el panel»): la acción
  `panel-dominio` pide **panel.DOMINIO** a Let's Encrypt (acme.sh como «web»,
  HTTP-01 por `webs/panel.DOMINIO/publico`) y lo pone en vez del propio. Sin
  probar contra pebble (queda acotado).
- **Las capturas**, desde **Hispa-64 en QEMU** con datos de ejemplo
  (`panel/pruebas/capturas_qemu.sh` en el PC y `capturas.js` con Chrome):
  nada del equipo donde se hacen. Se quita `capturas_panel.sh` (las sacaba
  en el anfitrión). Las pruebas del anfitrión no escriben nada del equipo en
  el repositorio (lo que dicen va a su carpeta de salida, fuera).
- **Pruebas** (07/12/2026): anfitrión 71 de 71; QEMU `panel` + `panel-pila`
  (con el anfitrión dentro) 138 de 138, en el PC de Albinyana.

## 13. Lo que falta o queda acotado

- **SSL de verdad** (Let's Encrypt) desde el panel: la acción está y el
  paquete acme.sh ya funciona contra pebble (parte «pila»), pero la acción
  del panel no se ha probado contra pebble.
- **Una cuenta de SFTP por web** (encerrada en `webs/DOMINIO`, como uid 130):
  falta (hoy, SFTP con las cuentas de Hispa, en su casa).
- **Copias**: a otro servidor se manda la última; las viejas de allí no se
  podan. Sin comprimir.
- **La terminal**: sin colores ni programas de pantalla completa (un VT100 en
  la página, más adelante).
- **Actualizaciones**: sin probar en QEMU (hace falta el servidor de
  actualizaciones de la prueba).
- **Un nombre para el panel** (Host permitido): con el dominio que decida Carlos.

## 14. «Nube y multimedia» (solo el diseño)

Nextcloud (AGPL-3.0) y Jellyfin (GPL-2.0) **no entran en Hispa**: son
paquetes aparte (formato de ACTUALIZAR, con su licencia al lado), que el
panel instala, arranca, para y copia, como hace con nginx o MariaDB.

- **Nube (Nextcloud)**: sobre la pila (nginx + PHP-FPM + MariaDB). El panel:
  instalar (baja el paquete firmado del catálogo), crear su web
  (`nube.DOMINIO`, PHP sí, su `sitio.conf` con lo que pide Nextcloud:
  `client_max_body_size 10g`, las rutas de `.well-known/caldav|carddav`), su
  base de datos y usuario (al azar), la primera cuenta (`occ`, como uid 130),
  el espacio usado, y meterla en las copias. Las apps oficiales (Android,
  Windows, Mac, Linux) y DAVx5 se conectan a `https://nube.DOMINIO`.
- **Películas (Jellyfin)**: un servicio aparte (`jellyfin.servicio`, su uid
  propio, `limite_memoria=`), en 127.0.0.1:8096, con nginx delante
  (`cine.DOMINIO` o solo por Tailscale). **Las bibliotecas, de solo leer**: el
  panel monta los discos de las películas (5 TB y 2 TB de CHARLIE-BOX) de
  solo leer y se los da a Jellyfin sin mover, copiar ni renombrar nada; los
  discos de las copias de ClicGest **no se montan nunca para esto** (el panel
  los reconoce por su etiqueta y no los ofrece). FFmpeg, del paquete
  (LGPL/GPL, aparte).
- **En el panel**: un apartado «Nube y multimedia» con cada uno: ✔ En
  marcha / ✖ Parado, instalar, arrancar, parar, la dirección, el espacio y
  sus copias.
- **Antes, en el núcleo**: .NET (Jellyfin) es grande: hace falta que el
  compilador cruzado y el núcleo lo aguanten (hilos, `mmap`, `epoll` por
  flancos); hasta entonces, la propuesta del plan sigue: Debian en
  CHARLIE-BOX para esto, y Hispa-Servidor madurando en otro equipo.

## 15. El Panel en un VPS, a la vista de Internet (27/12/2026)

*(Rama `h64srv-panel-vps`, sobre `h64srv-virtio` 83c22c3f, que ya lleva
entero `hispa64-servidor` —el Panel, `seg-servidor` de Claude 1 y las fases
1–4—: no había nada que juntar; ver SERVIDOR.md §20.10.)*

**Cómo estaba el cx23.** La imagen del VPS (`imagen_vps.sh`) ya lleva el
Panel (PANEL, sus tres servicios y los paquetes del CD en
`/sistema/paquetes-cd`). En el cx23 la primera entrada se hizo **sin nginx**
y con el Panel **«solo por Tailscale»**, y el cx23 no está en ninguna red de
Tailscale: por eso desde Internet no contesta ni el 8443 ni el 443 ni el 80.
No es un fallo: es lo que se eligió.

**Las tres maneras de abrirlo, de más a menos segura:**

1. **Solo por Tailscale** (`ADMIN PANEL desde tunel`, lo de por omisión):
   `ADMIN TAILSCALE conectar` en el servidor (la primera vez da una
   dirección para darlo de alta en la red de Carlos) y el Panel en
   `https://IP-100.x:8443/`. Desde Internet, el puerto ni contesta.
2. **Desde Internet con certificado de cliente** (`ADMIN PANEL cliente
   modo exigido`, o `fuera`: hecho, §16): quien no lo tiene no pasa del
   saludo de TLS; además, la contraseña y el 2FA.
3. **Desde Internet** (`ADMIN PANEL desde todos`, o la 3 y «SI» en la guía):
   contraseña (Argon2id) + 2FA TOTP siempre, vetos por IP en el cortafuegos,
   y desde ahora los **plazos y el tope de cuerpo** de nginx de abajo.
   **Ojo con el veto**: es de **toda la IP** (también SSH). Quien comparte
   IP con el administrador (CGNAT del operador, la wifi de un bar o de un
   hotel) puede dejarle sin SSH unos minutos fallando 5 contraseñas del
   panel. La otra puerta, entonces, es la **consola del proveedor** (la de
   Hetzner Cloud en el cx23), o esperar a que pase el veto.

**`panel_vps.sh CUENTA@EQUIPO tunel|local|todos`** (nuevo, desde fuera, por
SSH, como `actualiza_vps.sh`; la contraseña en `HISPA_CLAVE`): si faltan,
instala nginx y acme del CD (`ADMIN ACTUALIZAR instala-cd`, sin red) y
reinicia; luego `ADMIN PANEL nginx` (el nginx del panel con su certificado
propio, hecho en el servidor) y `ADMIN PANEL desde …`; y acaba con la huella.

### 15.1 Lo que cambia en el código

- **El nginx del panel, con plazos y con topes por IP** (los topes y la caché
  de sesiones compartida, quitados un día por K-1, **han vuelto** con el
  arreglo del núcleo: SERVIDOR.md §20.11)
  (`panel_conf_texto`, `ayu_webs.c`): `client_header_timeout` 10 s (también
  el saludo de TLS: este nginx no sabe `ssl_handshake_timeout`),
  `client_body_timeout` 20 s, `send_timeout` 30 s, `keepalive_timeout` 30 s,
  `reset_timedout_connection`; cabeceras de 1 KB (4 × 8 KB las grandes); el
  cuerpo, **64 KB** (lo mismo que ya cortaba PANELD) salvo `/api/archivo-sube`
  y `/api/importa` (33 MB). Antes: plazos de 60 s y 33 MB de cuerpo en
  cualquier ruta, sin sesión (nginx lo escribe en `tmp/` de la casa antes de
  que PANELD lo vea). **Los topes por IP**: `limit_conn` (20 conexiones a la
  vez por IP), `limit_req` (10 peticiones por segundo con ráfaga de 40; en
  entrar —`/api/entra`, `entra-2fa`, `alta-2fa`—, 12 por minuto con ráfaga de
  6), con **429**; y `ssl_session_cache shared:PANEL:1m`. Son zonas de
  memoria compartida de nginx: con K-1 se rompían al recargar (por eso
  estuvieron quitados entre 339df897 y el arreglo del núcleo).
  **Las dos subidas también van con estos topes** (las `location =` de
  `/api/archivo-sube` y `/api/importa` y sus internas de `auth_request` no
  llevan topes propios: heredan los del server). Cada subida son dos
  peticiones (la de permiso, una subpetición, y la de verdad), pero nginx
  cuenta los topes una vez por petición principal: medido en `vps-panel`, 20
  subidas seguidas y 30 a la vez pasan todas, y con 19 peticiones a medias de
  la IP la subida pasa (con 20, la siguiente, 429). **Más de 41 subidas de
  golpe desde una IP → 429** (la ráfaga de 40 más una; luego, 10 por segundo):
  medido, 45 en 0,1 s, 4 con 429 (justo 45 − 41).
- **Al arrancar el ayudante** (`panel_conf_al_arrancar`): si hay nginx delante
  del panel y su configuración no es la que escribiría ahora (un servidor que
  se actualiza), se rehace, `nginx -t` y se recarga; queda en el registro.
  Si nginx no la acepta, vuelve la de antes (y su BLAKE2b): el panel sigue
  abriéndose como antes. *(Salió al probar: la primera versión llevaba
  `ssl_handshake_timeout`, que el nginx de Hispa no conoce, y nginx-panel no
  arrancaba; se vio con el NGINX del paquete en el anfitrión, `nginx -t`.)*
- **La huella, a la vista**: `/casa/.conf/nginx-panel/huella.txt` (de root,
  644; la huella no es secreta) cada vez que se hace o se recarga el
  certificado y al arrancar. **`PANEL huella` sin ADMIN** la lee de ahí si no
  ve el certificado (la carpeta es del uid 150): `ssh CUENTA@IP PANEL huella`
  desde otro ordenador, para compararla con la del navegador. (PV-3) Solo la
  enseña si `/casa/.conf`, su `nginx-panel` y `huella.txt` son de root y
  nadie más puede escribirlos, el archivo es normal (no un enlace) y la línea
  es una huella entera (32 pares hexadecimales en mayúsculas con «:»); si no,
  «no es de fiar». Así, quien se haga con el uid 150 (PANELD, nginx-panel) no
  puede cambiar la huella que se compara. En Hispa-64 los discos (FAT) no guardan
  dueños ni permisos: `chown`/`chmod` devuelven 0 sin hacer nada y el dueño
  que se ve sale del modelo del sistema (las carpetas de servicio, del uid del
  servicio; lo demás, de root). La comprobación vale igual (y en Linux, en
  las pruebas del anfitrión, mira dueños y permisos de verdad). Probado en
  QEMU: la cuenta no puede leer el certificado (la carpeta del uid 150), la
  huella sale de `huella.txt`, y con una mal escrita, «no es de fiar». Y
  una cuenta normal no puede crear, renombrar ni enlazar nada en
  `/casa/.conf` (probado: `touch`, `mkdir`, `mv` de la carpeta, `ln -s`; nada
  cambia); los uid de servicio tampoco escriben fuera de su carpeta (la prueba
  «carpeta propia» de `pruebas_servidor.sh`). DeepSeek, de abogado del
  diablo, propuso abrir la cadena con `openat` anclado (`O_DIRECTORY|
  O_NOFOLLOW` en cada carpeta) contra carreras y enlaces intermedios: en
  Hispa-64 `openat` resuelve por la ruta de la carpeta (sistema.cas,
  `base_de`), así que no cerraría nada que no cierren ya los permisos; queda
  propuesto para cuando el núcleo ancle de verdad. **El modo prueba no es un riesgo**:
  `p_prueba()` (util.c) exige `HISPA_PANEL_PRUEBA` **y** uid y euid
  distintos de 0, así que lo que corre como administrador (el ayudante, ADMIN
  PANEL…) nunca entra en él; una cuenta que se ponga esas variables (y
  `HISPA_CASA`) solo hace que su propio «PANEL huella» lea un archivo suyo:
  se engaña a sí misma, en su sesión, y no cambia lo que ven las demás. Una
  prueba fija (vps-panel) mira que una cuenta normal no pueda crear,
  renombrar ni enlazar nada en `/casa/.conf`.
- **`panel_vps.sh` y la llave del servidor** (PV-4): con `CONOCIDOS=archivo`
  el servidor tiene que estar ya en él (`StrictHostKeyChecking=yes`; si no,
  MAL sin conectar). Antes de ponerlo ahí, comparar la huella de la llave de
  SSHD con la que da la orden `SSHD` en la consola del proveedor. Sin
  `CONOCIDOS` avisa y se fía de la primera llave (`accept-new`).
- **El veto del panel sigue siendo de toda la IP** (`veta=IP:S`, y el /64).
  Se probó vetarlo solo en su puerto (como SSHD solo el 22, para que quien se
  equivoca 5 veces con el 2FA no se quede también sin SSH), pero la batería
  `panel` de `pruebas_servidor.sh` (auditada) pide el veto entero y en
  seguridad manda lo más estricto: queda como estaba. Si alguien se veta a sí
  mismo, 10 minutos o la consola del proveedor. (Para Claude 1: si se quiere
  solo el puerto, es cambiar `veta_nucleo` y `red6_vetada` y esa prueba.)
- **PANELD**: los 32 MB de subida, solo con la ruta entera (antes,
  `/api/importaXYZ` también reservaba 32 MB).
- **PANELD** borra la galleta al salir solo si el ayudante ha cerrado la
  sesión (V-11); **las órdenes de consola** (`PANEL nginx`, `PANEL desde`)
  leen `panel.txt` antes (V-12).
- **La guía** (paso 6 y el final): «este equipo tiene que estar en su red de
  Tailscale: ADMIN TAILSCALE conectar» y «Desde otro ordenador, por SSH y sin
  ADMIN: ssh CUENTA@IP-DEL-SERVIDOR PANEL huella».

### 15.2 El certificado, con solo una IP

**Lo que hay (y se queda)**: un certificado propio P-256 hecho en el propio
servidor por `OPENSSL` del paquete acme como uid 150 (la clave nace en su
carpeta y no sale de allí), TLS 1.3 con X25519MLKEM768. El navegador avisa
la primera vez; se compara la huella SHA-256 que enseña con la de `ssh
CUENTA@IP PANEL huella` (canal ya autenticado por la llave SSH) y, si es la
misma, se acepta. Es lo correcto mientras no haya dominio: nadie de fuera
puede dar un certificado de confianza para una IP de un servidor recién
nacido sin que antes se pruebe que es suyo.

**Con dominio**: `panel.DOMINIO` con Let's Encrypt (ya está: guía paso 4, o
Panel → Seguridad; el reto HTTP-01 por el 80). Sin probar contra pebble.

**Propuesto, sin hacer:**
- poner en el propio la IP pública como `subjectAltName` (el navegador se
  queja solo de «autoridad desconocida», no también del nombre);
- Let's Encrypt para direcciones IP (certificados de pocos días; necesita
  el 80 o el 443 abiertos y que acme.sh lo admita): **comprobar** que ya se
  dan a todo el mundo antes de contar con ello;
- ~~**certificado de cliente (mTLS) como segundo candado**~~ **hecho
  (28/12/2026): §16.** Lo que se proponía: para `desde=todos`,
  lo que parece querer decir Carlos con «crear el certificado para entrar con
  él». nginx ya lo sabe hacer (`ssl_verify_client on`,
  `ssl_client_certificate`): una autoridad propia P-256 (su clave, solo de
  root, en `/casa/.hispa/panel/`), un certificado por navegador en un
  `.p12` con contraseña que se baja por SFTP y se instala en el navegador o
  en Android, y `ADMIN PANEL cliente nuevo|quita` (y su lista de revocados,
  `ssl_crl`). **Conviene**: sin él, todo Internet llega a PANELD y al
  ayudante (la página, el analizador de HTTP, Argon2id); con él, quien no lo
  tiene no pasa del saludo de TLS. No sustituye a la contraseña ni al 2FA (se
  suma). Coste: instalarlo en cada navegador, y si se pierde, entrar por SSH
  y hacer otro. Falta programarlo (acciones del ayudante, la configuración
  del nginx del panel, la guía y la prueba).

### 15.3 El Panel con ojos de atacante (lo flojo, con gravedad)

| # | Gravedad | Qué | Estado |
|---|---|---|---|
| V-1 | MEDIA | nginx del panel sin topes: 1 worker, 256 conexiones, plazos de 60 s: una sola IP lo dejaba sin servicio (conexiones a medias, saludos de TLS sin acabar) | **arreglado**: plazos de 10–30 s (probado: lo que se queda a medias se cierra a los 10 s) y, con K-1 arreglado, los topes por IP otra vez (`limit_conn` 20, `limit_req`; probado con 429, también después de recargar) |
| V-13 | ALTA (disponibilidad) | **K-1**: cualquier recarga del nginx del panel tras haber servido conexiones (otro `ADMIN PANEL nginx`, el certificado de `panel.DOMINIO`, cambiar el puerto) tumbaba el panel: el proceso nuevo se cae (SIGSEGV, «shared memory zone "PANEL" was locked») y el 8443 deja de contestar. De antes de esta rama; la causa, en el núcleo (SERVIDOR.md §20.10) | **arreglado en el núcleo** (la memoria común, SERVIDOR.md §20.11): el panel vuelve a llevar sus zonas compartidas (probado: tráfico, recarga, se entra y los topes siguen dando 429, sin caídas) y el nginx de las webs recarga tres veces con tráfico por TLS (`pruebas_servidor.sh T pila`) |
| V-2 | MEDIA | 33 MB de cuerpo sin sesión en cualquier ruta: nginx lo escribe en la casa antes de PANELD (256 × 33 MB) | **arreglado**: 64 KB salvo las dos subidas; y en ellas (PV-5) **`auth_request`** antes de leer el cuerpo: nginx pregunta a PANELD (`/api/puede-subir`, sin cuerpo: sesión y CSRF en el ayudante) y sin sesión contesta 401, sin CSRF 403 (en JSON), sin leer nada del cuerpo. El nginx de Hispa ya lleva `--with-http_auth_request_module` (receta.sh). Probado con nginx real (anfitrión, PANELD de mentira: la subpetición llega con 0 octetos) y en QEMU (30 MB anunciados sin mandarlos: 401/403 enseguida). El 2FA reciente de importar lo sigue mirando `importa` (la página espera su «2fa»). **Pendiente conocido (aceptado)**: con sesión y CSRF pero sin el 2FA reciente, `importa` aún lee los 33 MB antes de contestar «2fa» (es alguien ya dentro, con contraseña y 2FA de la sesión) |
| V-3 | MEDIA (disponibilidad) | muchas IP a la vez contra la contraseña: el ayudante es de un hilo y cada intento es un Argon2id: con una red de miles de IP se atasca el Panel (no se entra: falta el 2FA) | mitigado solo por el veto a los 5 fallos y el /64 (y el tope de 12 entradas por minuto y por IP de nginx, otra vez); de fondo: Tailscale o el certificado de cliente |
| V-4 | BAJA | el veto del panel corta también SSH a esa IP (y a quien la comparta: CGNAT, una wifi pública) | **queda así, a propósito** (0e6d080a: manda lo más estricto; probado que ni el 8443 ni SSH contestan a la vetada); la otra puerta, la consola del proveedor |
| V-5 | BAJA | PANELD reservaba 32 MB para `/api/importaXYZ` (prefijo) | **arreglado** |
| V-6 | BAJA | IPv6: los vetos van por dirección y dentro de un /64 se cambia de dirección | queda (el ayudante ya veta el /64 a la 3.ª); los `limit_*` (que ya han vuelto) van por dirección: falta agruparlos por /64 |
| V-7 | BAJA | la terminal web (la cuenta, con el grupo de administradores) queda a la vista de Internet con `desde=todos` (con 2FA reciente) | queda; propuesto: una casilla para apagarla cuando el Panel está abierto a Internet |
| V-8 | BAJA | el certificado propio, sin la IP en el nombre y de 10 años | queda (propuesto arriba); al ser fijado por la huella, los 10 años no restan |
| V-11 | BAJA | PANELD borraba la galleta con cualquier «sal», también uno rechazado (sin CSRF): el navegador «salía» y la sesión seguía viva en el ayudante hasta caducar | **arreglado** (salió en `pruebas_vps_panel.sh`) |
| V-12 | BAJA (funcional, con efecto en la seguridad) | «ADMIN PANEL nginx» no leía `panel.txt`: con `desde=todos` dejaba el puerto «solo por Tailscale» (cerraba de más); y «ADMIN PANEL desde» guardaba `alta_web` y `sesion_min` de por omisión (podía volver a `alta_web=codigo` o perder una caducidad más corta) | **arreglado** (leen los ajustes antes; probado en B) |
| V-9 | INFORMATIVA | HSTS en una IP: los navegadores no lo guardan para IP (con dominio, sí) | nada que hacer |
| V-10 | INFORMATIVA | `server_name _` sin mirar Host (reasignación de DNS): sin la galleta del sitio de verdad y sin contraseña y 2FA no da nada | queda |

Bien (comprobado leyendo y en la prueba): contraseña + 2FA siempre; el alta
del 2FA por la web solo con un código de la consola (15 min, un uso);
galleta `__Host-hispa` Secure, HttpOnly, SameSite=Strict, sin Domain; CSRF
por cabecera + Origin + SameSite; CSP estricta, `frame-ancestors 'none'`,
X-Frame-Options, nosniff, Referrer-Policy; sesión de 30 min sin usar y 12 h
como mucho; los vetos en el cortafuegos del núcleo con la IP de verdad (por
el socket de nginx, SO_PEERCRED); el ayudante de uid 0 con su lista cerrada y
sin intérprete; PANELD y el nginx del panel como uid 150, sin ver claves de
las webs; el 2FA reciente para lo delicado; TLS 1.2/1.3 con ECDHE y AEAD, y
X25519MLKEM768 primero.

### 15.4 La prueba: `pruebas_vps_panel.sh T ISO [IMAGEN]`

La imagen del VPS en la máquina como el cx23 (como `pruebas_vps64.sh`), con
`prueba_vps_panel.py` desde fuera por HTTPS:

- **A**: la guía por SSH con el Panel desde Internet (la 3 y «SI»); tras
  reiniciar, nginx-panel en marcha, la configuración con los topes por IP,
  la caché de sesiones compartida y los plazos, el 8443
  abierto a todos en `/dev/cortafuegos`, `PANEL huella` por SSH sin ADMIN igual
  a la del certificado servido, TLS 1.3 con X25519MLKEM768; las cabeceras,
  entrar (un código malo, no; el bueno, sí), la galleta, otro Origin y sin
  CSRF no, el cuerpo (413), las cabeceras y el saludo de TLS a medias (se
  cierran a los ~10 s), **las conexiones a la vez por IP (de 26, 6 con 429) y
  las entradas seguidas (429)**; y las subidas con los topes (PV-5 junto con
  K-1): 20 seguidas y 30 a la vez, todas pasan; con 19 peticiones a medias,
  la subida pasa y con 20 la siguiente es 429 (la interna de `auth_request`
  no cuenta doble).
- **A2**: con un `nginx.conf` de antes (sin topes ni plazos) en la casa, al arrancar
  queda igual que el nuevo; se entra; contraseñas malas vetan la IP **entera**
  (ni el 8443 ni SSH le contestan).
- **B**: como el cx23 (guía sin paquetes, «solo por Tailscale»: el 8443 ni
  contesta) y luego `panel_vps.sh … todos`: nginx y acme del CD, reinicio, el
  nginx del panel, abierto a todos; la huella que da es la servida; se entra
  con contraseña y 2FA; con tráfico, otro `ADMIN PANEL nginx` (recarga): sigue
  abierto a todos, ningún NGINX se cae (K-1), se sigue entrando y **los
  topes siguen dando 429 con el nginx recargado** (`prueba_vps_panel.py
  topes`).

Resultado en QEMU/KVM (PC de Albinyana, 27/12/2026, punta 339df897):
**`vps-panel: 34 bien, 0 mal`**. Con PV-1…PV-5 y las pruebas nuevas (punta
3c330a82, PC de Albinyana): **`vps-panel: 40 bien, 0 mal`**. (Antes del esquive de K-1: 28 bien, 2 mal:
el panel mudo tras la recarga y un texto mal buscado en la prueba.)

**La junta** (rama `h64srv-junta`: PV-1…PV-5 con K-1 arreglado en el núcleo,
la caché de sesiones compartida y los `limit_*` otra vez, 28/12/2026): en el
portátil (Ubuntu 26.04, KVM), punta 45094772, **`vps-panel: 50 bien, 0 mal`**
(en el PC, con 900ee8d7, sin las pruebas de las subidas: 47 bien, 0 mal). La
configuración generada lleva `ssl_session_cache shared:PANEL:1m;`, las tres
zonas (`limit_conn_zone … hispa_panel_con:1m`, `limit_req_zone …
hispa_panel_api:1m rate=10r/s`, `… hispa_panel_entra:1m rate=12r/m`),
`limit_conn hispa_panel_con 20;` y `limit_req zone=hispa_panel_api burst=40
nodelay;` en el server, `limit_req zone=hispa_panel_entra burst=6 nodelay;`
en entrar y `auth_request` en las dos subidas.

### 15.5 En el cx23 de verdad (28/12/2026): lo que se ve desde fuera

La junta (351484a8) en el cx23, con el 8443 abierto a todos y probado desde
otro servidor de Internet (salida entera en el informe del despliegue, sin
secretos). Tres cosas que, vistas desde fuera, **parecen** raras y no son
fallos:

- **403 o 401, según lo que lleve la petición.** Sin `Origin` (o con el de
  otro sitio) y sin la marca CSRF, el panel corta **antes**, en el filtro de
  origen: 403. Con `Origin` y CSRF buenos pero sin sesión, llega a la
  comprobación de la sesión: 401 «entra». En las dos subidas (`archivo-sube` e
  `importa`) las dos respuestas salen **antes de leer el cuerpo** (anunciando
  30 MB y sin mandar ni uno: 401 en 0,08 s), por el `auth_request` de PV-5.
  Que un `curl` a pelo reciba 403 y el navegador 401 es lo esperado.
- **El certificado de pruebas es autofirmado** (CN «Panel Hispa», 10 años):
  el navegador avisa, y quien entre **tiene que comparar la huella SHA-256**
  que enseña el navegador con la de `ADMIN PANEL huella` (o `PANEL huella`)
  en la consola o con la que dio `panel_vps.sh`. Con un dominio,
  `ADMIN PANEL dominio` pone uno de Let's Encrypt (§15.2).
- **TLS 1.2 se deja a propósito**, con **un solo cifrado moderno**
  (ECDHE-ECDSA-AES256-GCM-SHA384): por los navegadores y clientes que aún no
  hablan 1.3. TLS 1.0 y 1.1, rechazados. Por omisión se negocia TLS 1.3
  (TLS_AES_256_GCM_SHA384). **El grupo poscuántico (X25519MLKEM768) no se
  ha podido comprobar desde fuera**: el `openssl` del otro servidor no lo
  conoce y negoció X25519. En QEMU sí está probado (§15.4).

Y una que **sí** era un fallo, arreglada en la rama (sin desplegar: va con la
siguiente junta): **el tope de las subidas.** nginx dejaba pasar hasta 33 MB
(`client_max_body_size 33m`) y PANELD lee como mucho 32 MB y 1 KB
(`PANEL_MAX_SUBIDA + 1024`): entre los dos, PANELD cerraba la conexión y
nginx contestaba **502 Bad Gateway** (en el cx23: 32 MB + 2 KB a las dos
subidas, con sesión: 502 a los ~9,5 s). Ahora nginx corta en
`client_max_body_size 33555456` (lo de PANELD, con un `_Static_assert` que
lo ata a `PANEL_MAX_SUBIDA`) y contesta **413 en JSON** («Demasiado grande
(32 MB como mucho).»). `importa` mira también el tope (antes intentaba leer
32 MB y pico como SQLite). Medido en el cx23 antes del arreglo, con sesión:

| subida | 32 MB − 1 KB | 32 MB + 512 B | 32 MB + 2 KB | 33 MB + 1 KB |
|---|---|---|---|---|
| `archivo-sube` (en una web de prueba) | 200 «Hecho.» (12,9 s) | 422 «Demasiado grande» | **502** | 413 (nginx, HTML) |
| `importa` (ceros) | 422 «no es una base de SQLite» | 422 (igual: sin tope propio) | **502** | 413 (nginx, HTML) |

Las pruebas: `pruebas_panel.sh` (la configuración: 4 × `33555456`, 2 ×
`error_page 413`, el JSON; `importa` con 32 MB + 512 B: «Demasiado
grande»), `pruebas_vps_panel.sh` (la configuración) y `prueba_vps_panel.py`
(con sesión y CSRF, 32 MB + 1025 octetos anunciados: 413 «Demasiado grande»
en JSON enseguida, en las dos).

`ADMIN PANEL nginx` decía «en el puerto 8443 (solo por Tailscale)» por lo
**guardado**, y en el cx23 el paso siguiente de `panel_vps.sh` lo abría a
todos (y con «local» también decía Tailscale). Ahora lo cuenta de lo que
dice **el cortafuegos del núcleo** en ese momento (`/dev/cortafuegos`,
líneas `abrir=8443/tcp:…`): «ahora, según el cortafuegos: desde cualquier
sitio (Internet)», «… solo por Tailscale (o WireGuard)», «… solo desde la red
de casa» o «… cerrado; se abre con «PANEL desde»» (prueba en
`pruebas_panel.sh`: cerrado, a todos y por el túnel).

## 16. Entrar con certificado de cliente (mTLS, 28/12/2026)

Una **segunda cerradura delante** de la contraseña y el 2FA: el navegador
enseña un certificado hecho por **este** equipo, y sin él el nginx del panel
ni contesta (cierra la conexión en el saludo de TLS o justo después, sin
mandar nada). La contraseña (Argon2id) y el 2FA (TOTP) **siguen haciendo
falta siempre**: el certificado se suma, no los sustituye.

### 16.1 Cómo va

- **La autoridad** es del equipo y solo para esto: P-256, 10 años,
  `CA:TRUE, pathlen:0`, solo firma certificados y listas. Su clave, en
  `/casa/.hispa/panel/clientes/ca.key` (root, 0700/0600; sin cifrar, para que
  la lista de revocados se renueve sola). Se hace con el `OPENSSL` del paquete
  `acme` (el mismo que usa acme.sh): nada de fuera.
- **Cada certificado** es de **una cuenta de administrador y un aparato**:
  `CN=cuenta.aparato` (el aparato: `a-z 0-9 -`, hasta 16, sin `-` al
  principio). P-256, `CA:FALSE`, solo `clientAuth`, una serie al azar de 159
  bits, **365 días** por omisión (`dias=N`, de 1 a 825). Va en un `.p12` con
  una clave de 20 letras al azar (~100 bits) que **sale una sola vez** en la
  consola (no queda en ningún registro).
- **La lista de revocados** (CRL) vale 30 días y el ayudante la rehace sola
  cuando quedan menos de 15 (al arrancar y cada hora). **Si caduca o falta, no
  entra nadie con certificado** (falla cerrado; el camino de vuelta, abajo).
- **nginx** (`/casa/.conf/nginx-panel/nginx.conf`, lo escribe el ayudante):
  `ssl_client_certificate` con **solo** la autoridad del equipo (ni las del
  sistema ni la del certificado del servidor), `ssl_crl`,
  `ssl_verify_client on` (u `optional` en «fuera»), `ssl_verify_depth 1`,
  **solo TLS 1.3** (sin renegociar, y el certificado del cliente va cifrado),
  sin caché de sesiones ni tiques (cada conexión se mira con la lista de
  ahora), y 495/496 → `return 444`. La cabecera **`X-Hispa-Cliente`**
  («SERIE;CN=cuenta.aparato», o vacía) **la pone siempre nginx**, en todos
  los modos y también en las dos `location` internas del `auth_request` de las
  subidas: la que mande el navegador se pisa.
- **PANELD** solo la cree si llega por el socket de nginx (SO_PEERCRED); dos
  veces o con otra forma, 400. **El ayudante no se fía solo de nginx**: mira
  que el certificado sea de la cuenta que entra, que esté en `index.txt` sin
  revocar ni caducar, que el modo lo pida desde esa IP, que el segundo paso
  (2FA) llegue con el mismo certificado; ata la sesión a su certificado (con
  otro, o sin él, la sesión se cierra) y cada segundo cierra las sesiones
  cuyo certificado se ha revocado. Al registro: «entra (sesión X, con el
  certificado de cliente «ana.movil», serie …)».

**Los modos** (`ADMIN PANEL cliente modo …`, en `panel.txt`: `cliente=`):

| modo | qué hace |
|---|---|
| `apagado` (por omisión) | como antes: basta la contraseña y el 2FA (pero la cabecera la sigue poniendo nginx) |
| `exigido` | sin un certificado bueno, nada; desde cualquier sitio |
| `fuera` (**en pruebas**) | exigido salvo desde el túnel (Tailscale: `100.64.0.0/10`, `fd7a:115c:a1e0::/48`), y **solo con el 8443 abierto solo al túnel** (`PANEL desde tunel`, y `:tunel` en el cortafuegos del núcleo, que mira la interfaz). Con `todos` o `local` no se deja poner y, si se cambia luego por otro camino, no exime a nadie (como `exigido`). La red de casa por dirección no se exime. Nunca `127.0.0.1` ni `::1` |

> **Aviso sobre «fuera» (en pruebas).** nginx no sabe por qué interfaz
> llega una conexión: la excepción del túnel es **por dirección de origen**
> (`100.64.0.0/10`). Ese rango es el de Tailscale, pero **también lo usan
> operadores con CGNAT**, y cualquier aparato de la red de casa se lo puede
> poner. Por eso «fuera» **solo vale con el panel abierto solo al túnel**
> (`ADMIN PANEL desde tunel`): el cortafuegos del núcleo, que sí mira la
> interfaz, no deja llegar al 8443 a nada que no venga por el túnel, tenga la
> dirección que tenga. Con `todos` o `local`, `modo fuera` se niega; y si
> luego se cambia por otro camino (`ADMIN SEGURIDAD`, a mano), el ayudante lo
> ve en cada petición y en 10 s rehace la configuración de nginx sin
> exención (como `exigido`); si nginx no la coge, lo intenta en cada repaso.
> Lo que queda: si se abre a mano otra regla del 8443 para otra interfaz, la
> dirección vuelve a ser lo único que mira nginx. El arreglo de fondo
> (pendiente) está en el núcleo: tirar todo lo que llegue con origen
> `100.64.0.0/10` o `fd7a:115c:a1e0::/48` por una interfaz que no sea la del
> túnel (`castel/nucleo64/cortaf64.cas`, en `cf_entra`, línea 285, entre los
> vetos y la línea 308 `si no cf_activo`; con cuidado con los equipos cuya
> propia red sea CGNAT: solo si hay interfaz de túnel, o solo para el 8443).
> **Para un servidor en Internet sin túnel, lo recomendado es `exigido`.**

`exigido` y `fuera` no se dejan poner sin la autoridad, sin nginx delante
(PANELD no tiene TLS ni escucha en la red: solo su socket de Unix para el
nginx del panel; sin nginx, el certificado no llegaría nunca), y `exigido`
tampoco sin ningún certificado que valga (te quedarías fuera); si nginx no
acepta la configuración nueva, el modo vuelve al de antes.

### 16.2 Hacerlo (en la consola o por SSH, con ADMIN)

```
ADMIN PANEL cliente ca                          la autoridad (una vez)
ADMIN PANEL cliente nuevo ana portatil          → /casa/ana/panel-ana.portatil.p12 y su clave (apúntala)
ADMIN PANEL cliente nuevo ana iphone compatible (para iPhone/Mac de antes de 2023: 3DES y SHA-1 en el .p12)
ADMIN PANEL cliente lista                       nombre, serie, hasta cuándo, si vale
ADMIN PANEL cliente modo exigido                (o «fuera»)
```

Baja el `.p12` por SFTP (`sftp ana@servidor`, `get panel-ana.portatil.p12`)
y **bórralo del servidor** después (`rm panel-ana.portatil.p12`): con el
archivo y su clave, cualquiera tiene el certificado.

**En un servidor de verdad**: el `.p12` baja **directo al aparato de quien lo
va a usar** (su SFTP, desde ese aparato; sin pasar por el ordenador de otro,
ni por correo, ni por una nube) y **su clave no se guarda nunca en un archivo
al lado** (ni en una nota junto al `.p12`, ni en el mismo mensaje): se apunta
aparte, se teclea al importarlo y se olvida. El certificado es de ese aparato;
para otro aparato, otro certificado.

**La barrera real de estas órdenes** (29/12/2026). «En la consola o por SSH»
no quiere decir que desde la web no se llegue: la **Terminal del panel** abre
ORDENES como la cuenta que ha entrado, y ahí también se puede escribir
`ADMIN PANEL cliente nuevo …` o `ADMIN PANEL cliente modo apagado`. Lo que
protege las órdenes de certificado no es «hace falta SSH», sino: **una sesión
del panel (la contraseña + el 2FA + el certificado, si está en `exigido`) Y la
contraseña otra vez** en el `ADMIN` (más el 2FA de los últimos 10 minutos para
abrir la Terminal); o bien una sesión de SSH (su llave) y la contraseña en el
`ADMIN`. Quien tenga una sesión del panel abierta y la contraseña puede, por
tanto, hacerse otro certificado o apagar el mTLS (§17.6).

*Pendiente*: que `cliente modo …` y `cliente nuevo` hechos desde la Terminal
web queden en el registro como hechos «desde la web». Hoy el registro dice
«consola:» venga de donde venga, porque `PANEL` no sabe de dónde lo llaman:
`ADMIN` le da un entorno limpio, y una marca en el entorno la podría quitar o
poner quien teclea. Para hacerlo bien hay que mirarlo desde fuera del
proceso: que el ayudante, que es quien abre la terminal, apunte la sesión
(`getsid`) de cada terminal web, y que `PANEL` (uid 0) pregunte por la suya al
ayudante antes de apuntar. Mientras tanto se puede deducir: el registro del
ayudante apunta cada terminal web que se abre y se cierra, con su cuenta y su
IP, y la orden queda entre esas dos líneas.

### 16.3 Instalarlo

- **Firefox** (cualquier sistema): Ajustes → Privacidad y seguridad →
  Certificados → *Ver certificados* → pestaña **Sus certificados** →
  *Importar…* → el `.p12` y su clave. Al abrir el panel, Firefox pregunta qué
  certificado enseñar: «ana.portatil».
- **Chrome / Edge / Chromium**: en Windows, doble clic en el `.p12` (asistente
  de importación, «Usuario actual»); en Linux, `chrome://certificate-manager`
  → *Tus certificados* → *Importar*; en macOS, doble clic (lo pone en el
  Llavero «inicio de sesión»). Al abrir el panel, elige el certificado.
- **Android**: copia el `.p12` al teléfono → Ajustes → Seguridad → *Cifrado y
  credenciales* → *Instalar un certificado* → **Certificado de usuario de VPN
  y aplicaciones** (o «de cliente»; el nombre cambia según la marca) → la
  clave. Chrome lo ofrece al abrir el panel.
- **iPhone / iPad**: mándate el `.p12` (AirDrop, Archivos) → ábrelo → Ajustes
  → *Perfil descargado* → *Instalar* → la clave. Safari lo usa solo. Si iOS
  dice que la clave no vale o que el perfil no es válido, haz otro con
  `compatible` (los iOS/macOS anteriores a 2023 no abren el `.p12` moderno, con
  AES-256).

La primera vez el navegador sigue avisando del certificado **del servidor**
(autofirmado, §15.2): eso es aparte; compara la huella.

### 16.4 Quitar, renovar

```
ADMIN PANEL cliente quita ana.portatil      (o la serie): revocado, nginx recargado
ADMIN PANEL cliente renueva ana.portatil    uno nuevo (otro .p12) y el viejo revocado
ADMIN PANEL cliente crl                     rehacer la lista de revocados ya
```

Al quitarlo: la conexión nueva no pasa del saludo; la sesión que tenía
abierta, el ayudante la cierra en un segundo. **Los procesos viejos de nginx
conservan las conexiones que ya tenían** (la recarga es suave: keep-alive, la
terminal web) hasta que se cierran, y por ellas el certificado ya no se
vuelve a mirar: **eso lo cubre el ayudante**, que en cada petición mira que
el certificado siga valiendo (index.txt) y cierra la sesión. Esa segunda
comprobación no sobra: no se quita.

`renueva` acepta también `compatible`. Al borrar una cuenta o quitarle
ADMIN, el ayudante revoca sus certificados: solo si lo ve en **dos repasos
seguidos** (10 s y 20 s), con la base de cuentas leída entera y sin líneas
que no entienda (ni con más de 32 cuentas, que es lo que cabe: las de detrás
no se habrían leído; con 32 justas, sí: §17.4), y como mucho 4
por repaso (con una sola lista de revocados al final). **Revocar no tiene
vuelta: quitarle ADMIN a una cuenta más de 20 s le revoca los certificados
para siempre** (devolvérselo no los recupera: hay que hacer otros). Una cuenta sin ADMIN
no entra al panel de ninguna manera (la contraseña solo vale si es de
administrador, y además hace falta su 2FA). `ADMIN PANEL cliente estado`
avisa de los `.p12` que siguen en las casas. **Mejora futura**: admitir una
petición (CSR) hecha en el propio aparato, para que la clave no salga nunca
de él (hoy se hace en el servidor y viaja en el `.p12`).

### 16.5 Si te quedas fuera

Por **SSH** (o la consola del proveedor, o el teclado):

```
ADMIN PANEL cliente modo apagado
```

y se entra como antes (contraseña y 2FA). No hay ninguna puerta en la web:
ni una acción para emitir o cambiar el modo, ni una cabecera ni una IP que se
salte el certificado (salvo el túnel en «fuera», que es a propósito). Si la
lista de revocados ha caducado (el equipo estuvo apagado más de un mes),
`ADMIN PANEL cliente crl` (o reiniciar el ayudante: la rehace al arrancar).

### 16.6 Lo que hay que saber

- **Volver a una versión de antes** (la otra copia A/B, sin mTLS) rehace la
  configuración de nginx **sin** certificado de cliente: se queda en
  contraseña y 2FA (abierto, no cerrado).
- «fuera» y la dirección 100.64.x: el aviso de §16.1.
- Con `apagado`, la configuración de nginx **no** es idéntica a la de antes
  del mTLS: lleva siempre el `map` del certificado y el
  `proxy_set_header X-Hispa-Cliente` (para que la cabecera del navegador no
  pase nunca); lo que es idéntico es la de `apagado` antes y después de pasar
  por los otros modos.
- `index.txt` solo crece: la tabla del ayudante crece con él y `nuevo` se
  niega, con aviso, pasados 3 MB (unos 25.000 certificados). Una línea rota o
  con una fecha rara no vale y no estropea las demás (y `openssl ca` mismo se
  niega a seguir con un `index.txt` roto).
- Solo TLS 1.3 en `exigido` y `fuera` (los navegadores de los últimos años, sí).
- La clave de la autoridad está sin cifrar (solo root la lee): quien sea root
  en el equipo puede hacer certificados, como puede hacer todo lo demás.
- **El cerrojo de la autoridad**: emitir, revocar y rehacer la lista de
  revocados toman `clientes/.cerrojo` (flock; el núcleo de Hispa-64 lo tiene).
  Una orden de la consola espera hasta 150 s si otra lo tiene (y lo dice); el
  ayudante espera 2 s y, si no, lo intenta en un minuto (medido en QEMU: en
  Hispa-64, la segunda orden espera de verdad); al leer `index.txt`
  con el cerrojo ocupado se queda con lo leído antes. Si el cerrojo no se
  puede tomar, la orden **no se hace** (falla cerrado).
  `ADMIN PANEL cliente cerrojo-prueba N` lo tiene N segundos (para probarlo).

### 16.7 Las pruebas

`pruebas_panel.sh` lee `pruebas_mtls.sh` al final (con el `NGINX` del paquete
de verdad si se le da: `NGINX_PAQ=…/paquetes/nginx/paq/prog/NGINX`, y
`OPENSSL_PAQ` para emitir con el del paquete): la autoridad, emitir, los
nombres raros, los modos en la configuración, el ayudante sin certificado
y, por HTTPS de verdad, sin certificado / bueno / de otra autoridad con el
mismo nombre / el del servidor / caducado / revocado / TLS 1.2 / reanudar /
cabecera falsa / otra cuenta / sesión atada / CRL caducada o ausente /
«fuera» / vuelta a apagado; y tres mutantes de la configuración (sin
`ssl_crl`, `verify optional`, sin la cabecera) que alguna prueba caza.
Además, el cerrojo: una orden espera a otra, y 4 emisiones y una revocación a
la vez con el ayudante rehaciendo la lista cada segundo dejan `index.txt` y la
lista enteros. `pruebas_vps_panel.sh` (parte C): lo principal en Hispa-64 con
`ADMIN` por SSH, el cerrojo entre dos sesiones, y «fuera»: con el 8443
abierto a todos o a la red de casa se niega; desde 127.0.0.1 no se entra;
con `desde tunel` se pone, y ni desde 10.0.2.2 ni desde 100.64.0.2 (la red
de QEMU puesta en 100.64.0.0/24, que no es la interfaz del túnel) se llega,
aunque nginx eximiría esa dirección; y abierto luego a todos con
`ADMIN SEGURIDAD`, la configuración pierde la exención (desde 100.64.0.2, sin
certificado no; con él, sí). La exención con un túnel de verdad (Tailscale)
no está probada en QEMU. En el anfitrión, además: las cuentas sin ADMIN (ida y
vuelta en 4 s, base con una línea rara, 33 cuentas —cortada: nada—, y con 32
justas —llena— los 5 certificados en dos repasos) y nginx que no coge la
configuración de «fuera».

## 17. Las cuentas y el panel (E0, 29/12/2026)

Las cuentas no son del panel: son las de Hispa-64 (`/casa/.hispa/usuarios`,
`programas/usuarios/cuentas.c`; HISPA-64.md §31), y se llevan con `USUARIOS`
en la consola o por SSH. El panel solo las **lee** (para entrar hace falta
una cuenta de administrador) y cambia **la contraseña propia** (Seguridad).
Un menú «Cuentas» en la web no está hecho (hay un estudio; esta etapa, la
«E0», arregla lo que ya fallaba y es lo que ese menú necesita debajo).

### 17.1 El cerrojo de la base de cuentas

Antes, cada programa leía la base, esperaba (una contraseña que teclear, el
Argon2id; ENTRAR, días parado en «Usuario:») y la escribía entera **tal como
la leyó**: ganaba el último, una cuenta borrada mientras tanto resucitaba, y
de doce `USUARIOS crea` a la vez quedaba una. Ahora la base solo se escribe
con `cu_cambia` (cuentas.h): toma el cerrojo (`flock` en
`/casa/.hispa/usuarios.cerrojo`), lee la base **otra vez**, hace el cambio
sobre lo recién leído (mirando otra vez que la cuenta siga ahí y sea la
misma, que quien lo pide siga siendo administrador, que quede un
administrador) y la escribe. Lo lento va antes y sin el cerrojo, que se
tiene milésimas. Lo usan USUARIOS, ENTRAR, la pantalla de entrada de
VENTANAS y «cambiar mi contraseña» del panel; `cu_escribe` ya no se puede
llamar desde fuera. La consola espera el cerrojo 20 s como mucho; el
ayudante (un hilo), 2 s; si no se puede tomar, **no se escribe** y se dice
(«la base de cuentas está ocupada por otra orden»).

Además, **ENTRAR y ADMIN comprueban la contraseña contra la base de ahora**
(antes, contra la leída antes de esperar: valía la contraseña de antes de
cambiarla, y una cuenta ya borrada seguía entrando en una consola que
llevaba rato parada en «Usuario:»).

### 17.2 El nombre visible y una base rota

El nombre visible («Ana María») es un campo de la base. Vale con 1 a 63
octetos de UTF-8 entero, sin caracteres de control (ni U+007F ni los de
U+0080 a U+009F), sin «:», sin los saltos de línea de Unicode, sin órdenes ni
marcas de sentido de la escritura ni caracteres que no se ven, y con algo que
no sea un espacio (tampoco de los de Unicode). Si no, `USUARIOS crea` y la primera cuenta de
ENTRAR **lo niegan** (antes, con un salto de línea la cuenta se quedaba sin
su contraseña y se metía una línea de más; con un retorno de carro, la
cuenta se leía «sin contraseña»; con «:» en la primera cuenta del servidor,
no se podía entrar). Y por debajo, **nada se escribe en la base con campos
que rompan su formato** (nombre, uid de 1000 a 59999, nombre visible,
contraseña en PHC o vacía, sin nombres ni uid repetidos, 32 cuentas como
mucho y al menos un administrador), lo pida quien lo pida.

Al leer, una línea es una cuenta solo si tiene sus cinco campos justos y
buenos; las demás son «líneas raras»: no dan cuenta (ni el trozo que sobra
de una línea larguísima, ni una cuenta repetida, ni un uid «1012x»). Con
líneas raras o con más de 32 cuentas, **la base no se escribe** (se
perdería lo no leído): `USUARIOS` dice cuántas y cuál, y hay que arreglarla
a mano como uid 0 (en el servidor, `ADMIN BUSYBOX vi /casa/.hispa/usuarios`).

### 17.3 Lo que queda a nombre de una cuenta: el 2FA y las IP de siempre

El 2FA (`2fa.txt`) y las IP de siempre (`conocidas.txt`) van por el **nombre**
de la cuenta. Antes se quedaban al borrarla: otra cuenta hecha después con
el mismo nombre **heredaba el secreto TOTP** de la persona de antes. Ahora:

- **Al crear una cuenta** (`USUARIOS crea`, la primera de ENTRAR) se quita,
  en el mismo cambio y con el mismo cerrojo, todo lo que hubiera a ese nombre
  (`cu_olvida`); si no se puede quitar, la cuenta no se crea. Vale aunque el
  panel esté parado.
- **Al borrar una cuenta** (`USUARIOS borra`) se quita **en el momento**, con
  el mismo cerrojo (no depende de que el ayudante esté en marcha), y
  **después de escribir la base**: si la base no se puede escribir (el disco
  lleno), la cuenta sigue **con su 2FA** (olvidando primero quedaba una
  administradora viva y sin 2FA). Si lo que falla es el olvido, la cuenta ya
  está borrada: `USUARIOS` lo dice («Quítelos con: PANEL 2fa-quita NOMBRE») y
  lo recoge el repaso del ayudante. Al **crear**, al revés (primero se olvida
  lo de antes; si no se puede, no se crea).
- **Además**, al borrar una cuenta o quitarle ADMIN, el ayudante lo quita solo, con
  el mismo cuidado que revoca los certificados (§16.4): con la base leída
  entera, visto en dos repasos seguidos (10 s y 20 s; quitar y devolver ADMIN
  en un momento no quita nada) y mirándolo otra vez con el cerrojo. **Una
  cuenta que vuelve a ser de administrador tiene que dar de alta el 2FA otra
  vez.** Queda apuntado en el registro (sin el secreto).
- **A mano**: `ADMIN PANEL 2fa-quita CUENTA` vale ahora también para un nombre
  que ya no es de administrador o que ya no existe (antes se negaba: «no es
  una cuenta de administrador», y lo que quedaba no se podía quitar).

El repaso mira como mucho 64 nombres cada vez; si hay más de los que ya no
están, los demás entran en los repasos siguientes (los primeros, una vez
quitados, dejan sitio).

**Si `2fa.txt` no se puede leer, no se escribe.** «No existe» y «no se ha
podido leer» (un fallo del disco, sin permiso, mayor de 1 MiB, más cuentas de
las 32 que caben) eran lo mismo: «nadie tiene 2FA». Al guardar el de una
cuenta se escribía el archivo con **solo esa entrada** y se perdía el de
todos los demás administradores. Ahora, si no se ha leído entero, guardar
falla y lo dice («el archivo del 2FA no se puede leer entero…»).

`2fa.txt` tenía el mismo fallo que la base (el ayudante, `ADMIN PANEL 2fa` y
la primera entrada guiada lo escribían entero como lo leyeron): ahora se
escribe con el cerrojo de las cuentas, leído otra vez, y **solo la entrada
de una cuenta** cada vez; las IP de siempre (`conocidas.txt`), igual, con el
mismo cerrojo. Tras cambiar la base, `2fa.txt` o `conocidas.txt`, la carpeta
va al disco (con un corte de luz podía volver el archivo de antes). Y una
cuenta que se llame «alta» ya puede tener 2FA (su línea se tomaba por un
código de alta).

Lo que **no** se quita con la cuenta: sus certificados de cliente (§16.4) si
se borra y se crea otra con el mismo nombre antes de los dos repasos del
ayudante (20 s), o con el ayudante parado: el certificado `CUENTA.APARATO` de
la de antes seguiría pasando la puerta de TLS para la nueva (no entra: le
faltan la contraseña y el 2FA de la nueva). Al reutilizar un nombre:
`ADMIN PANEL cliente lista` y `quita`.

### 17.4 Con la base llena (32 cuentas)

La revocación de los certificados de una cuenta sin ADMIN (§16.4) exige la
base leída entera. Antes, con 32 cuentas justas —llena, pero entera— no se
revocaba nunca nada, porque no se podía saber si la lectura había cortado.
Ahora quien lee lo dice (`cu_lee_e` cuenta lo que sobra): con 32, se revoca;
con 33 o más (cortada), no.

**Los uid no se dan dos veces.** `USUARIOS crea` daba «el mayor más uno»:
borrar la última cuenta y crear otra le daba el mismo uid, y lo que quedara de
la primera fuera de su casa (en `/tmp`, en otro disco) pasaba a ser de la
nueva. Ahora hay un contador que no baja, `usuarios.uid`, al lado de la base
(el último uid dado; también se apunta el de la cuenta que se borra); sin él
—una base de antes— vale el mayor de la base, como siempre.

### 17.5 Las pruebas

`programas/usuarios/pruebas_usuarios.sh SALIDA` (anfitrión; USUARIOS y ENTRAR
compilados con `-DCU_PRUEBA`, que solo existe al compilar): lo de siempre de
USUARIOS, el cerrojo (una orden que espera mientras otra escribe, ENTRAR
parado, una cuenta borrada que no resucita, doce `crea` a la vez, el
mutante sin `flock`, el cerrojo ocupado), el nombre visible, la base rota,
ENTRAR contra la base de ahora y `cu_olvida`; `prueba_cuentas.c`, las piezas
y el mutante sin la defensa de fondo. `pruebas_panel.sh` lee además
`pruebas_cuentas.sh` (el 2FA y las IP de una cuenta que deja de administrar,
que se borra o que se crea con el nombre de otra; `2fa-quita` con nombres que
ya no están; la cuenta «alta») y, en `prueba_panel.py`, «cambiar mi
contraseña» con el cerrojo ocupado y a la vez que `USUARIOS clave`.

### 17.6 La terminal web puede usar ADMIN

Dicho claro: en este documento, «solo en la consola» o «solo con ADMIN»
quiere decir **con la contraseña de un administrador tecleada en un `ADMIN`**,
no «solo con un teclado enchufado al servidor». La Terminal del panel abre
ORDENES como la cuenta que ha entrado, y esa cuenta es de administrador: en
ella se puede escribir `ADMIN USUARIOS …`, `ADMIN PANEL 2fa-quita …`,
`ADMIN PANEL cliente modo apagado` o `ADMIN PANEL desde todos`, con la misma
contraseña que ya se usó para entrar. Lo que separa la web de eso es: la
sesión (con su certificado de cliente, si se exige), el **2FA de los últimos
10 minutos** para abrir la terminal, y volver a teclear la contraseña en cada
`ADMIN`. Quien tenga una sesión abierta, el 2FA reciente y la contraseña
puede, por tanto, todo lo que puede un administrador por SSH: crear otra
cuenta de administrador, quitar un 2FA, apagar el mTLS. Si eso no se quiere,
la manera de hoy es no dar la Terminal (no hay todavía un ajuste para
quitarla); es una decisión del dueño que queda abierta.

### 17.7 Una base dañada no es «equipo sin cuentas» (E0-1)

Quien decide «¿hay cuentas?» distingue ahora **tres** casos (`cu_hay`,
cuentas.h), no dos:

| La base (`/casa/.hispa/usuarios`) | Qué es | Qué pasa |
|---|---|---|
| no existe | sin cuentas, de verdad | lo de siempre: en el servidor, ENTRAR crea la primera cuenta; en el escritorio, la casa de un solo usuario |
| existe y da alguna cuenta | hay cuentas | se entra con las buenas; si además tiene líneas que no se entienden, queda un aviso en el registro (ENTRAR, ADMIN, SSHD, VENTANAS, USUARIOS) y no se puede cambiar hasta arreglarla (§17.2) |
| existe pero no da ninguna cuenta (vacía, solo comentarios, solo líneas raras) o no se puede leer (una carpeta en su sitio, un fallo del disco) | **dañada** | **falla cerrado**: ni primera cuenta, ni intérprete sin contraseña, ni escritorio abierto; se dice, y no entra nadie |

Antes, lo tercero era «sin cuentas»: con la base rota (un corte de luz, el
disco, una edición a mano), el escritorio abría el intérprete sin contraseña
y el servidor ofrecía en la consola «cree la cuenta del administrador». (En
el servidor no se llegaba a tomar el equipo: el núcleo, llamada 601 con «2»,
da `EEXIST` si el archivo existe y no había una migración a medias, y ENTRAR
se quedaba dando vueltas; pero ofrecerlo ya estaba mal, y ahora ENTRAR ni
llama al núcleo en ese caso.)

**Una base vacía (0 octetos) cuenta como dañada**, haya o no
`primera-entrada.txt`: ningún programa escribe una base sin cuentas (al
escribir hace falta al menos un administrador, y el núcleo y el instalador
la hacen con la primera cuenta), así que un archivo que existe y está vacío
solo puede ser un corte a medias o un disco malo. Y en el **servidor**, si el
archivo **no está** pero la primera entrada ya se hizo (hay
`primera-entrada.txt`: hubo cuentas), la consola tampoco ofrece la primera
cuenta: lo mismo que ya hacía SSHD.

SSHD: con el archivo presente y sin cuentas, no se autentica nadie (ni
cuentas, ni la llave de `/casa/.ssh`, ni ENTRAR) y queda apuntado; y si el
archivo no se puede leer, nadie entra **en ninguna edición** (antes, fuera
del servidor instalado, valía la llave de antes de las cuentas para un
intérprete de uid 0).

**Para arreglarla** no hay camino desde el propio equipo, a propósito:
arrancar desde otro medio (el de instalación, u otro sistema; en un VPS, su
sistema de rescate) y reparar o restaurar `/casa/.hispa/usuarios` (la casa
es FAT con diario: con el equipo apagado se llega con `mtools`). Lo demás de
la casa no se toca.

«alta» ya no se puede dar a una cuenta **nueva** (el Panel lo usa en
`2fa.txt`); una cuenta de antes que se llame así sigue valiendo (y su 2FA,
§17.3). Y la pantalla de entrada de VENTANAS comprueba la contraseña contra
la base de **ahora** (como ENTRAR y ADMIN, §17.1). Su pantalla «no se puede
entrar» con la base dañada se prueba en una máquina (`pruebas.sh`, etapa 13,
10, por UEFI con capturas: §17.8).

### 17.8 Si la base desaparece, la marca de la migración y el contador de uid

**«Aquí hubo cuentas».** Faltaba el caso en que la base no se rompe sino que
**desaparece**: en la edición de escritorio eso era «la casa de un solo
usuario» (ORDENES se quedaba de intérprete de uid 0 sin llamar a ENTRAR,
VENTANAS abría el escritorio y, con Hispa-64 instalado o «usuarios» en la
línea, el núcleo pasaba la casa otra vez «al primer usuario»: las casas de
todos dentro de la de «usuario», administrador sin contraseña). Ahora hay
una marca al lado de la base, **`/casa/.hispa/usuarios.hubo`**, para todas
las ediciones (en el servidor ya estaba `primera-entrada.txt`, que sigue):

- la ponen `cu_escribe`, **antes** de escribir la base (si no puede, no
  escribe; siempre hay ya una base: la primera la hace el núcleo), y el
  núcleo (`casa_migra_`) **nada más nacer la base** y antes de quitar la
  marca de la migración (con un corte entre medias, la pone al arrancar); y
  `cu_hay` al leer, si aún no estaba y hay algo donde la base, con cuentas o
  dañado (las bases de antes de este cambio: la primera vez que arrancan
  ENTRAR o VENTANAS, que son uid 0; si no se puede poner, lo dicen en el
  registro);
- `cu_hay`: **sin base pero con la marca = dañada** («ha desaparecido»). Lo
  usan ENTRAR, VENTANAS, USUARIOS y SSHD, que fallan cerrado igual que con
  la base rota;
- ORDENES pasa a ENTRAR también si solo queda la marca;
- el núcleo no pasa la casa a nadie si la marca está y la base no, **tampoco
  si sigue una marca de la migración**: en una migración a medias de verdad
  «hubo» aún no está (va después de la base), así que las dos juntas y sin
  base son una marca vieja que no se pudo quitar y una base perdida después.

La marca solo se quita a mano, como uid 0 desde otro medio (o con la casa
entera, al formatear): quitarla con la base perdida vuelve a ser «sin
cuentas», y eso solo lo decide quien tiene el equipo en la mano.

Lo que hay que saber para no quedarse fuera:

- **Reinstalar.** INSTALAR formatea siempre la casa nueva (las dos formas,
  «todo el disco» y «en lo libre», hacen su partición CASA y la formatean:
  `formatea_fat32(..., "CASA", ...)`, instalar.c): la marca se va con todo
  lo demás. No hay un «instalar conservando la casa»; ACTUALIZAR cambia el
  sistema y no toca la casa (ni la base ni la marca). Con `--clave`,
  INSTALAR escribe la base de la primera cuenta sin la marca: se la pone el
  primer arranque (`cu_hay`, desde ENTRAR, VENTANAS o SSHD, que son uid 0).
- **Volver a un solo usuario a propósito** (la casa sin cuentas): con el
  equipo apagado y desde otro medio, quitar **las dos**,
  `/casa/.hispa/usuarios` y `/casa/.hispa/usuarios.hubo` (con `mtools`:
  `mdel -i casa.part ::.hispa/usuarios ::.hispa/usuarios.hubo`). Si solo se
  quita la base, el equipo queda cerrado («ha desaparecido»). Las casas de
  cada uno siguen en `/casa/NOMBRE`.
- **Restaurar `/casa/.hispa` de una copia.** La base sin la marca (una copia
  de antes de este cambio): no pasa nada, la marca se repone sola al primer
  arranque. La marca sin la base (una restauración a medias, o una copia en
  la que faltaba el archivo): queda **cerrado**, a propósito. El remedio,
  desde otro medio: restaurar también `usuarios`; o, si de verdad se quiere
  la casa sin cuentas, quitar la marca.
- **Quién puede ponerla.** Solo uid 0: `/casa/.hispa` no la ve nadie más (el
  núcleo, vfs64.cas). `cu_hay` llamada por un programa sin uid 0 no puede
  ponerla (EACCES) y sigue igual; y el aviso de «no se puede poner la
  marca» solo lo dan ENTRAR y VENTANAS, y solo con euid 0 (USUARIOS no avisa).

**SSHD, con la misma regla.** SSHD leía con `cu_lee_e`: un enlace que no
lleva a ningún sitio donde va la base daba ENOENT y, fuera del servidor
instalado, era «sin cuentas» (valía la llave de `/casa/.ssh`). Ahora usa
`cu_hay` como los demás. (La casa es FAT, sin enlaces: es defensa de fondo;
la prueba, en el anfitrión, `seguridad/pruebas/ssh.sh`, 1 g.)

**La marca de la migración (`/casa/.hispa/migra`) y la base.** La marca la
escribe solo el núcleo, en el paso 1 de pasar la casa de antes al primer
usuario, y la quita en el 5, después de escribir la base (el 4). Un corte de
luz entre el 4 y el 5 la deja viva **con la base ya escrita**, y al arrancar
el núcleo «acababa» la migración otra vez: escribía la base de nuevo con un
solo administrador sin contraseña y metía en su casa todo lo demás de
`/casa`. En ese mismo arranque no se perdía nada (la base recién nacida era
igual), pero si la marca se quedaba (un `vfs_borra` que falla, una copia
restaurada con ella), cada arranque borraba las cuentas. Ahora, **con la
base presente no se toca nada**, esté como esté: si sigue la marca, se quita
y se dice. Sin base y con la marca, se acaba lo que quedaba, como siempre.

**El contador de uid (`usuarios.uid`, §17.4), cuando falla.** Si al borrar
una cuenta su uid no se puede apuntar, la cuenta se borra igual y USUARIOS
avisa («podría darse otra vez a una cuenta nueva»). Y un contador que está
pero no se puede leer o no trae un uid (basura, vacío) ya no cuenta en
silencio como «no hay contador»: USUARIOS avisa al crear y al borrar, que es
cuando se rehace. Si no lo hay (una base de antes), no es un fallo.

**VENTANAS, ejecutada.** `pruebas.sh`, etapa 13, 10, arranca el escritorio
por UEFI tres veces con la casa de las tres cuentas: con la base dañada (una
línea rara, puesta con el equipo apagado), con la base quitada y la marca, y
con la base de antes otra vez. Las dos primeras: «Hispa-64: no se puede
entrar», sin cuentas ni campo de contraseña; ni Intro, ni teclear una
contraseña, ni el ratón donde está «Inicio» abren nada; la base no se toca.
La tercera: la entrada de siempre y se entra. Las capturas quedan en
`CARPETA/capturas-cuentas/` (`entrada-rota.png`, `entrada-rota2.png`,
`entrada-falta.png`, `entrada-reparada.png`). Al ejecutarla por primera vez
se vio que el aviso se salía de la caja y que seguían el campo «La
contraseña:» y el botón «Entrar»: corregido.
