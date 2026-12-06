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

    navegador ──TLS 1.3 PQ──▶ nginx :8443 ──HTTP──▶ PANELD 127.0.0.1:8090 ──socket de Unix──▶ AYUDANTE (uid 0)
                                (uid 130)            (uid 150, «panel»)                       lista CERRADA de acciones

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
3. **Darse de alta en el 2FA** la primera vez: tras la contraseña buena, si
   la cuenta no tiene 2FA, el panel enseña el QR (`otpauth://totp/...`, hecho
   en el propio panel, ISO/IEC 18004, en SVG) y el secreto en base32 (para
   teclearlo en la app: Aegis, FreeOTP, Google Authenticator...); hay que
   escribir un código bueno para acabar. Sale la lista de los 10 códigos de
   recuperación (una vez). Por consola: `ADMIN PANEL 2fa USUARIO` (da el
   secreto y el QR en texto) y `ADMIN PANEL 2fa-quita USUARIO` (si se pierde
   el móvil y los códigos). Con `alta_web=no` en `panel.txt`, el alta solo
   por la consola.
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
   (hasta 24 h). Por cuenta: 10 fallos en 10 minutos la bloquean 15 minutos
   (contra el que prueba desde muchas IP). La IP es la de la conexión; detrás
   de nginx, la de `X-Real-IP`, **solo** si la conexión viene de 127.0.0.1
   (nginx). Nunca se veta 127.0.0.1 (el núcleo no deja).
8. **Solo por Tailscale** (`Seguridad → Solo por Tailscale`): el puerto del
   panel (8443) se abre en el cortafuegos con `:tunel` (solo lo que llega por
   Tailscale o WireGuard) en vez de `:todos`. Desde Internet, el puerto ni
   contesta.

## 3. Lo que se guarda

| Dónde | Qué | Quién |
|---|---|---|
| `/casa/.hispa/panel/panel.txt` | los ajustes: `puerto=8443`, `desde=tunel|todos`, `alta_web=si|no`, `sesion_min=30` | ayudante |
| `/casa/.hispa/panel/2fa.txt` | por cuenta: el secreto TOTP (base32), el último paso usado y los códigos de recuperación (BLAKE2b con sal) | ayudante (0600) |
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

Las acciones (la lista cerrada): `entra`, `entra-2fa`, `alta-2fa`, `sesion`,
`sal`, `sesiones`, `cierra-sesion`; `estado` (Inicio); `servicios`,
`servicio` (arranca, para, reinicia, activa, desactiva), `registro`;
`cortafuegos`, `abre`, `cierra`, `veta`, `perdona`; `registros`; `webs`,
`web-crea`, `web-borra`, `web-cambia` (PHP, redirección), `web-ssl`;
`bases`, `base-crea`, `base-borra`, `base-copia`, `base-restaura`;
`archivos`, `archivo-lee`, `archivo-escribe`, `archivo-sube`,
`archivo-borra`, `carpeta-crea`, `archivo-renombra`; `clave`, `quita-2fa`,
`ajustes`; `actualizaciones`, `actualiza`; `tareas`, `tarea-pon`,
`tarea-quita`; `copias`, `copia-pon`, `copia-quita`, `copia-ya`; `importa`;
`tarea-mira` (lo que va diciendo una tarea larga).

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
| **Webs** | las webs de nginx (`/casa/.servicios/nginx/webs/DOMINIO`): crear (con su carpeta y un `index.html`), PHP sí/no, redirección (a otra dirección, o de http a https), alias (www), borrar (a la papelera: `webs/.papelera/`); cada una, su `sitio.conf` (un `server`), comprobado con `NGINX -t` (como uid 130) antes de reiniciar nginx; si no pasa, se deja como estaba; SSL: pedirlo a Let's Encrypt con acme.sh (tarea larga; HTTP-01) | hecho (SSL: preparado; sin Internet no se ha probado la emisión de verdad) |
| **Bases de datos** | MariaDB (127.0.0.1:3306): crear base y usuario (con contraseña al azar), borrar, copia (`mariadb-dump` a `/casa/.hispa/panel/copias/`), restaurar | ver §9 |
| **Archivos** | gestor dentro de las webs: ver carpetas, subir, bajar, editar texto (hasta 2 MB), crear carpeta, renombrar, borrar | hecho |
| **Seguridad** | el 2FA (dar de alta otra vez, códigos nuevos), cambiar la contraseña, solo por Tailscale, las sesiones abiertas (cerrar una o todas las demás) | hecho |
| **Actualizaciones** | `ACTUALIZAR lista` y aplicar (tarea larga; con el 2FA reciente) | ver §9 |
| **Tareas programadas** | CRON (servicio propio, abajo) | ver §9 |
| **Copias programadas** | de webs y bases, a disco y a otro servidor | ver §9 |
| **FTP/SFTP** | ver §9 | acotado |
| **Terminal** | ver §9 | acotado |
| **Importar de aaPanel** | ver §9 | ver §9 |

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

Con el paquete `nginx` (rama h64srv-pila), el ayudante escribe
`/casa/.servicios/nginx/webs/_panel/sitio.conf`:

    server {
        listen 8443 ssl;  listen [::]:8443 ssl;  http2 on;
        server_name _;
        ssl_certificate     /casa/.servicios/nginx/webs/_panel/certificado/fullchain.pem;
        ssl_certificate_key /casa/.servicios/nginx/webs/_panel/certificado/clave.pem;
        client_max_body_size 32m;
        location / {
            proxy_pass http://127.0.0.1:8090;
            proxy_http_version 1.1;
            proxy_set_header Host $host;
            proxy_set_header X-Real-IP $remote_addr;
            proxy_set_header Upgrade $http_upgrade;
            proxy_set_header Connection $connection_upgrade;
            proxy_read_timeout 300s;
        }
    }

(TLS 1.3 con X25519MLKEM768, lo de `nginx.conf` del paquete.) El
certificado: uno propio (el navegador avisa la primera vez, como en aaPanel)
hecho con la orden `OPENSSL` del paquete `acme`, o el de un dominio de
verdad (acme.sh). Abrir el puerto: `cf_abrir=8443/tcp:tunel` (solo
Tailscale) o `:todos`.

Sin nginx (las pruebas, o si nginx se rompe): `PANEL --servicio --directo
IP:PUERTO` escucha en esa IP (solo con esa opción explícita, y avisa en el
registro de que va sin TLS).

## 9. Lo que falta o queda acotado

(Se pone al día al acabar cada paso; ver el final del documento.)

## 10. «Nube y multimedia» (solo el diseño)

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
