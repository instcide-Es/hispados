# El Termómetro en Hispa-64: estudio de huecos frente al de Hispa-Pentium

Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

Rama `termo-64` (sale de `hispa64-0.17`, dcf60a55, con `termo-arreglos-gt80`,
891b57bf, fusionada). Fecha: 20/12/2026.

## 0. Lo primero: el Termómetro 64 YA EXISTE

El encargo partía de que no había Termómetro en Hispa-64. **Sí lo hay** desde
la tanda 8 (`h64-termo`, 01/12/2026, dentro de la 0.15; `docs/64/HISPA-64.md`,
sección 54):

- **Núcleo**: `castel/nucleo64/termo64.cas`: `/dev/cpu/N/msr` (solo uid 0,
  solo leer, lista cerrada, cada MSR leído EN su procesador), `/dev/termo`
  (texto «clave=valor»: procesadores, batería entera, discos) y los ioctl
  `TERMO_MSR_LISTA`, `TERMO_SALUD` (IDENTIFY + **SMART** de los SATA; Identify
  y registro de salud de los NVMe: `sata_salud` en `ahci64.cas`, `nvme_salud`
  en `nvme64.cas`), `TERMO_SMN` y `TERMO_PCI` (la temperatura de los AMD).
- **Programa**: `castel/nucleo64/programas/termo/` (`termo.c`, `sensores.c`,
  `carga.c`, `grafica.c`, `mtermo.c`, `haztermo.sh`): TERMO (con ventana, 8
  pestañas) y MTERMO (las pruebas). **Compila la lógica de Pentium tal cual**
  desde `castel/nucleo32/termo/` (`potencia.c`, `veredicto.c`, `disco.c`,
  `nvidia.c`, `ram_alg.c`): lo que se arregla allí en esos cinco archivos
  llega solo a Hispa-64.
- **Pruebas**: `pruebas_termo64.sh` (Linux con ASan/UBSan + QEMU con un SATA y
  un NVMe, 1 y 4 procesadores) y `capturas_termo.sh`.

De los cuatro huecos del encargo, pues:

| Hueco del encargo | Cómo está de verdad |
|---|---|
| 1. «No hay `nucleo64/termo`» | Lo hay: `programas/termo` + `termo64.cas`. |
| 2. «Faltan las pruebas de esfuerzo» | Calentar (todos los procesadores, parada a 3 °C de la TjMax, enfriar, veredicto) y Memoria están. **Faltan** Rendimiento y la **prueba de lectura de los discos**. No hace falta el modelo padre/hija (ver 2.9). |
| 3. «Temperatura de CPU» | Está (Intel por MSR 19Ch/1B1h/1A2h; AMD por SMN/PCI). **Faltan** las zonas térmicas de ACPI y los ventiladores. |
| 4. «SMART» | Está (SATA y NVMe). Lo que **no** estaba es justo lo que cazó el disco del GT80: la **prueba de lectura** (atascos, trozos ilegibles, MB/s). **Hecha en la fase 1 de esta rama.** |

Lo que sigue es, por tanto, la diferencia real entre el Termómetro de
Pentium (1.2.1 + lo del GT80) y el de Hispa-64.

## 1. Qué da ya nucleo64 (para no pedir de más)

| Cosa | Dónde | Quién |
|---|---|---|
| MSR de la lista (temperatura, TjMax, APERF/MPERF, RAPL y límites, frenos 690h/6B0h/6B1h/64Fh, **SMI 34h**, residencias C, **Machine Check 179h/17Ah/400h-47Fh**, HWP, P-states AMD) | `/dev/cpu/N/msr`, `TERMO_MSR_LISTA` | uid 0 |
| Procesadores (APIC, P/E, en marcha, TSC ocioso), `tsc_hz` | `/dev/termo` | todos |
| Batería entera (diseño, llena, queda, ritmo, voltaje, ciclos, modelo) | `/dev/termo` (Acpica64) | todos |
| Discos SATA y NVMe: lista, IDENTIFY, SMART, registro de salud | `/dev/termo` + `TERMO_SALUD` | uid 0 |
| Todos los discos de abajo (también USB), con modelo y tamaño | llamada 602 `INFO` (Partes64) | todos |
| **Leer sectores de cualquier disco, sin caché** | llamada 602 `LEE` (64 K de una vez) | uid 0 |
| NVIDIA: BAR0 a la vista, solo la primera | llamada 630 (Nvidia64) | uid 0 |
| Hilos, afinidad, reloj monótono, red con TLS (CURL) | musl / POSIX | todos |
| Inventario PCI/USB/ACPI y SMBIOS del equipo | **solo** `informe64.cas`, **solo** al arrancar con «informe», al registro del arranque | — |
| Zonas térmicas, ventiladores, SMBIOS, lista PCI **para un programa** | **no hay** | — |

## 2. Parte por parte

Esfuerzo: **P** = horas (un encargo corto), **M** = un día, **G** = varios días.
«Programa» = se rellena en C en `programas/termo`; «Núcleo» = hay que tocar `.cas`
(y/o `acpi/hispa64`).

### 2.1 Rendimiento («cuánto corre», `rendimiento.c`)

- **Pentium**: tarea hija `/MIDE`: SHA-256 y criba (enteros), matrices (x87),
  todos los procesadores, memoria (leer/escribir/copiar/latencia), la memoria
  USB, pintar por CPU, y «puntuación bajada por calor»; tabla de equipos en
  `RENDIMIE.TXT` (HP Mini 5103 = 100).
- **Hispa-64**: **no está**.
- **Necesita**: reloj, hilos, memoria, un archivo: todo lo da ya musl.
- **Dónde**: Programa. Las cargas son C puro; se sacan de `rendimiento.c` a un
  archivo sin llamadas (como se hizo con `ram_alg.c`) para que las compartan
  los dos y las puntuaciones sean comparables entre Pentium y 64 (ojo: x87
  frente a SSE2: hay que fijar las banderas o la referencia no vale).
- **Esfuerzo**: M. **Riesgo**: bajo.

### 2.2 Memoria RAM (`ram.c` + `ram_alg.c`)

- **Pentium**: toda la memoria física (llamada 226, ventana por encima de
  4 GB), con todos los núcleos, lo no probado dicho, la ranura por SMBIOS, los
  errores corregidos (Machine Check), aviso si se colgó probando.
- **Hispa-64**: los mismos patrones (`ram_alg.c`), pero sobre **un trozo de la
  memoria libre del proceso** (un cuarto, hasta 1 GB; la completa, la mitad,
  hasta 4 GB), **en un solo hilo**, sin direcciones físicas ni ranura.
- **Huecos**: (a) varios hilos a la vez (Programa, P); (b) más cobertura con
  `mmap` + `mlock` de casi todo lo libre (Programa, P; el núcleo ya da
  `sysinfo`); (c) la dirección **física** de un fallo y los módulos del SMBIOS
  (Núcleo: un ioctl «virtual→física» de solo leer para uid 0 y SMBIOS tipo 17
  en `/dev/termo`; M); (d) probar también lo que usa el núcleo: no se puede
  desde un programa; sería un modo de arranque (G) y no lo recomiendo: para eso
  ya está la memoria USB de Pentium.
- **Esfuerzo**: (a)+(b) P; (c) M.

### 2.3 Discos: salud (SMART) y prueba de lectura (`disco.c`)

- **Pentium**: SATA, IDE, NVMe y eMMC; SMART + RETURN STATUS + registro de
  errores; prueba de lectura de 1 minuto por disco (256 MB a saltos + 256 MB
  seguidos; MB/s, media, p99, la peor, errores, reintentos, atascos), con lo
  del GT80 (el tope tras **cada** lectura; cortar si ya es MAL y los atascos
  suman 10 s); veredicto «puede ser la causa de los parones».
- **Hispa-64 antes de esta rama**: SMART de SATA y NVMe con el juicio de
  `disco.c`. Sin prueba de lectura, sin `di_veredicto` en el informe.
- **Hecho en la fase 1 (esta rama)**: la prueba de lectura (`lectura.c`), con
  la llamada 602 `LEE` que **ya existía**: **ni una línea de núcleo**.
- **Huecos que quedan**: SMART RETURN STATUS (B0h/DAh) — `sata_salud` solo
  deja ECh/D0h/D1h/D5h (Núcleo, P); eMMC e IDE (Hispa-64 no tiene esos
  controladores: fuera); SMART de discos USB por SAT (Núcleo, M; tampoco lo
  hace Pentium); el número de reintentos del controlador (Pentium lo saca del
  núcleo; aquí solo se cuenta el reintento propio: Núcleo, P).
- **Diferencia a saber**: en Pentium «lo leído no sale del núcleo» (llamada
  238). Con la 602 lo leído pasa por el programa (uid 0), que lo tira sin
  mirarlo ni guardarlo. Si se quiere la misma garantía, una operación nueva
  «602 MIDE» que lea y no copie (Núcleo, P).

### 2.4 Carga / prueba de esfuerzo («Calentar»)

- **Pentium**: 5/10/15 min, carga LIGERA (x87) o FUERTE (SSE2) en todos los
  procesadores, parada a 10 °C del límite, enfriado 3 min, veredicto, varias
  pruebas por arranque con tabla comparativa (enchufado frente a batería).
- **Hispa-64**: 1/5/10 min, hilos (coma flotante vectorizada + enteros),
  parada a 3 °C de la TjMax, enfriado, `veredicto.c`. Una sola prueba
  recordada por sesión.
- **Huecos**: la lista de pruebas de la sesión y la tabla comparativa
  (Programa, P-M); 15 min (trivial); una carga AVX2 «FUERTE» de verdad con
  nombre (Programa, P). La parada mira solo el procesador: cuando haya zonas
  de ACPI y más de una GPU, también ellas.
- **Esfuerzo**: P-M. Sin núcleo.

### 2.5 Temperatura, potencia y frenos (`potencia.c`, sensores)

- **Pentium**: DTS/paquete/TjMax, AMD, **zonas térmicas de ACPI** (`_TMP`,
  `_CRT`, `_PSV`, `_HOT`), **ventiladores** (`_FST`; ASUS por WMI),
  RAPL/PL1/PL2, por qué se frena y en qué fase, sensor clavado («no fiable»),
  Atom aproximado, decisión «no parece temperatura: mirar la alimentación».
- **Hispa-64**: DTS por núcleo y paquete, TjMax, AMD, frecuencia de verdad,
  ocupación por núcleo, P/E, `potencia.c` entero (RAPL, límites, frenos).
- **Huecos**:
  - **Zonas térmicas y ventiladores**: `acpi/hispa64/servicio.c` no los
    evalúa. Núcleo: una llamada `H64_TERMO` en el servicio de ACPICA (portar
    de `acpi/pentium/servicio.c` lo que rellena `struct termo_acpi`: zonas,
    `_FST`, WMI de ASUS de solo leer, puertos PEG), su envoltorio en
    `acpica64.cas` y sus líneas en `/dev/termo`. **M-G, riesgo MEDIO**: evaluar
    `_TMP` mueve el controlador embebido; en Pentium hubo que poner el EC «de
    solo leer mientras se leen las zonas» (`acpi/nucleo/ec.c`). Solo en
    hardware de verdad se sabe si va (QEMU no tiene zonas: hace falta una
    tabla de prueba como `tests/acpi/bateria-qemu.aml`).
  - Sensor clavado / no fiable y «apunta a la alimentación»
    (`decide_alimentacion`, `mira_alimentacion`): Programa, P (es lógica de
    `termo.c` de Pentium; mejor sacarla a `veredicto.c` para los dos).
- **Esfuerzo**: zonas M-G (núcleo); lo demás P.

### 2.6 NVIDIA (`nvidia.c`)

- **Pentium**: todas las NVIDIA de todos los buses (**las dos del GT80**),
  enciende el sensor como nouveau (salvo `/SOLOLEER`), el estado de cada
  puerto PCI Express y lo que dice ACPI de cada uno, sección «GRÁFICAS».
- **Hispa-64**: **solo la primera** NVIDIA (la 630 `op 4` da una), solo leer,
  no despierta ni enciende nada. El informe pone una línea.
- **Huecos**: la segunda GPU (Núcleo, P: que la 630 enumere; Programa, P:
  `TM.g[]` ya tiene sitio para 4); `nv_informe` con los puertos PCIe
  (necesita leer configuración PCI de los puentes: hoy `TERMO_PCI` es una
  lista cerrada de 6 registros → Núcleo, P-M, junto con 2.7).
- **Esfuerzo**: M en total.

### 2.7 Inventario PCI con nombres y el equipo (SMBIOS)

- **Pentium**: fabricante/modelo/placa/BIOS en la cabecera del informe; «lo
  que ha encontrado el sistema al arrancar»; `TERMO\EQUIPO` (tablas ACPI y
  `PCI.TXT`).
- **Hispa-64**: `informe64.cas` lo sabe todo (SMBIOS sin serie ni UUID, cada
  aparato PCI y USB con su controlador o «FALTA», los `_HID`), pero **solo en
  el arranque «informe»** y al registro. El Termómetro no puede pedirlo: su
  informe no dice ni qué equipo es.
- **Hueco**: Núcleo, **P-M, riesgo bajo** (solo leer, datos que ya están en
  memoria): hacer públicas en `informe64.cas` las funciones que ya escriben
  el SMBIOS y la lista PCI/USB con su dueño, y darlas por `/dev/termo` (o un
  `/dev/informe` de texto, que TEXTO_MAX = 8192 se queda corto). Programa, P:
  cabecera «Equipo/Placa/BIOS» y sección «LO QUE HAY EN EL EQUIPO» en el
  informe; los nombres de `udisposi.cas` no hacen falta si el núcleo ya da el
  texto.
- **Esfuerzo**: M.

### 2.8 Envío por red (`envio.c`)

- **Pentium**: TLS propio, manda toda la carpeta `TERMO` (CSV, LOG, TXT, BMP,
  ARRANQUE.TXT), reintentos, «solo lo nuevo», motivo por servidor.
- **Hispa-64**: CURL (BearSSL) al mismo receptor con el mismo `ENVIO.INI`;
  manda `INFORME.TXT` e `HISTORIA.CSV`.
- **Huecos**: mandar también la captura de la ventana y el registro de la
  sesión cuando exista (2.9); varios servidores. Programa, P. Sin núcleo.

### 2.9 El modelo padre/hija, `estado()`, la FAT y el vigilante de 5 minutos

- **Pentium** lo necesita porque el núcleo de 32 no tiene hilos para los
  programas: cada prueba es una tarea hija que habla por archivos
  (`MIDE.EST`, `RAM.EST`, `DISCOS.EST`) en una FAT con un solo cerrojo
  `EN_USO`; de ahí el vigilante («no ha dicho nada en 5 minutos») y lo del
  GT80-A (la hija que no puede escribir su «Hecho»).
- **Hispa-64** tiene hilos POSIX: cada prueba es un **hilo** del mismo
  proceso y el estado es memoria compartida. **Ese hueco no existe y no hay
  que portarlo**: ni `hija.h`, ni los `.EST`, ni el vigilante. La clase de
  fallo GT80-A no puede darse. Lo único que se conserva del espíritu es que
  una prueba atascada no congele la ventana (ya es así: hilo aparte) y que
  diga por dónde va (el estado de `lectura.c`, `CM` de la memoria).
- **Lo que sí falta de esa zona** (Programa, M, sin núcleo):
  - el **registro continuo** (`.LOG`/`.CSV` cada 1-2 s en disco, escrito al
    momento) y, con él, «**la última vez no se cerró bien**: se apagó en tal
    fase a tal temperatura» (`mira_anterior`). Hoy Hispa-64 solo guarda el
    historial de minuto en minuto. Es lo que más valor de diagnóstico tiene
    después de los discos: un equipo que se apaga solo;
  - los **parones** (`mira_parones`: saltos del reloj, `SMI_COUNT` 34h, la
    carga rota) y Machine Check (`mira_mca`): los MSR ya están en la lista;
  - la **autonomía** de la batería (`informe_autonomia`): los datos ya están
    en `/dev/termo`.

### 2.10 Resumen de huecos

| Parte | En Hispa-64 | Falta | Dónde | Esfuerzo | Riesgo |
|---|---|---|---|---|---|
| Discos: prueba de lectura + veredicto | **hecho (fase 1)** | — | Programa | — | — |
| Registro continuo + «no se cerró bien» + parones + MCA + autonomía | historial por minuto | todo eso | Programa | M | bajo |
| Rendimiento | no | todo | Programa | M | bajo |
| Equipo (SMBIOS) + inventario PCI/USB en el informe | solo al arrancar | darlo a los programas | Núcleo (P-M) + Programa (P) | M | bajo |
| Segunda NVIDIA + puertos PCIe | solo la primera | enumerar, leer puentes | Núcleo (P-M) + Programa (P) | M | bajo-medio |
| Zonas térmicas ACPI + ventiladores | no | `H64_TERMO` | Núcleo + ACPICA | M-G | **medio** (EC) |
| Memoria: hilos, cobertura, dirección física, ranura | un hilo, un trozo | ver 2.2 | Programa (P) + Núcleo (M) | M | bajo |
| Esfuerzo: lista de pruebas, comparar | una | ver 2.4 | Programa | P-M | bajo |
| Envío: más archivos | informe + historial | ver 2.8 | Programa | P | bajo |
| Padre/hija, `.EST`, vigilante | no aplica | **nada** | — | 0 | — |

## 3. Plan por fases (lo de más valor y menos riesgo, primero)

1. **Fase 1 — HECHA en esta rama: la prueba de lectura de los discos.** Lo
   del disco moribundo del GT80, con sus topes, en la pestaña Discos y en el
   informe, con el veredicto de `disco.c`. Solo programa; el núcleo no se
   toca. (Detalle en el apartado 4.)
2. **Fase 2 — el registro de la sesión y los parones** (solo programa): `.LOG`
   y `.CSV` continuos en `.config/termo/`, «la última vez no se cerró bien»,
   parones (reloj + SMI), Machine Check, autonomía, sensor clavado y «apunta a
   la alimentación». Con esto, un equipo que se apaga o se congela deja rastro
   también en Hispa-64.
3. **Fase 3 — el equipo y el inventario** (núcleo, solo leer): SMBIOS y la
   lista PCI/USB con su controlador desde `informe64.cas` a un texto que el
   Termómetro mete en su informe. De paso, la segunda NVIDIA y la
   configuración PCI de los puentes.
4. **Fase 4 — Rendimiento** (solo programa): las cargas de `rendimiento.c`
   compartidas con Pentium y la tabla de equipos.
5. **Fase 5 — zonas térmicas y ventiladores** (núcleo + ACPICA): la de más
   riesgo; con una tabla AML de prueba para QEMU y luego en el taller (E14,
   ASUS GL553V, GT80), equipo a equipo.
6. **Fase 6 — remates**: memoria con hilos y más cobertura (y la dirección
   física/ranura si la fase 3 dejó el SMBIOS a mano), lista de pruebas de la
   sesión y comparación, más archivos en el envío, RETURN STATUS.

## 4. Fase 1: lo hecho

- `lectura.c` / `lectura.h` (nuevos): la prueba de lectura de Pentium
  (`prueba_lectura` de `disco.c`) con un hilo en vez de una tarea hija:
  256 trozos de 1 MB repartidos + hasta 256 MB seguidos, en lecturas de 64 K
  sin caché (llamada 602 `LEE`), 1 minuto por disco como mucho; el tope se
  mira tras **cada** lectura y se deja el disco (cortada 2) si ya es MAL y
  los atascos suman 10 s (GT80-B); espera mientras dura «Calentar» (lo
  esperado no cuenta en los MB/s); se puede parar sin que la ventana se
  quede esperando al disco. Discos de más de 2 TB y sectores de 4 K, bien
  (cuentas de 64 bits). El lector es cambiable: el de la 602, uno de mentira
  (`--simula`) y uno de guion para las pruebas (un atasco de 16,9 s no se
  espera de verdad: el reloj de la prueba se adelanta).
- `sensores.c`: `tm_discos()` guarda el tamaño de verdad de cada disco y, al
  releer el SMART, conserva lo medido y lo juzga con ello (`di_juzga`: la
  prueba de lectura manda sobre lo que diga el disco).
- `termo.c`: en Discos, «Probar la lectura» / «Parar la lectura», cómo va y,
  en la tarjeta de cada disco, los MB/s y la peor lectura; en el informe, lo
  de `di_informe` («Prueba de lectura: …») y una línea «RESULTADO DE LOS
  DISCOS» con `di_veredicto`; `TERMO --informe=RUTA --lectura` (sin
  ventana); `--lectura-ya` (las capturas y las pruebas).
- `mtermo.c`: `MTERMO lectura` (la lógica con el lector de guion; corre igual
  en Linux y en Hispa-64) y `MTERMO lee N` (en Hispa-64: la 602 de verdad
  sobre los discos, más allá del final, con el hilo, y como uid 1000).
- `pruebas_termo64.sh`: todo ello, en Linux (ASan y UBSan) y en QEMU (un SATA
  y un NVMe, con 1 y con 4 procesadores).
- Fusionada `termo-arreglos-gt80` (un solo commit, 891b57bf, sin tocar nada
  de Pentium aquí): con él, el `disco.c` que comparten los dos dice «cortada
  antes de acabar (el disco se atascaba…)».

Decisiones que conviene saber:

- **No arranca sola** al abrir el Termómetro, como en Pentium: allí es una
  memoria de diagnóstico; aquí es un programa del escritorio de un sistema
  instalado, y leer 512 MB de cada disco cada vez que se abre no viene a
  cuento. Es un botón (y `--lectura` para el informe sin ventana).
- **Solo el administrador** (la 602 `LEE` es de uid 0); sin serlo, el botón
  está apagado y dice por qué («Abrir como administrador», en ☰).
- **Solo SATA y NVMe** (los de `/dev/termo`). Las memorias y discos USB
  (602 `INFO`, clase 4) se podrían leer igual: queda para la fase 6.
- Lo leído **pasa por el programa** (64 K que se pisan en cada lectura, ni
  se miran ni se guardan). En Pentium no sale del núcleo (apartado 2.3).

**Sin probar en hardware de verdad.** Todo lo de esta fase ha corrido en
Linux y en QEMU (KVM). Falta: un disco que se atasque de verdad (el SanDisk
del GT80) y ver cuánto tarda el AHCI de Hispa-64 en rendirse con una lectura
colgada (ese tope es del núcleo: una lectura ya pedida no se corta desde el
programa, y mientras dura tiene cogido el cerrojo de la 602: DISCOS
esperaría); un disco de sectores de 4 K nativos; un disco de más de 2 TB; y
las cifras de MB/s en un SATA y un NVMe reales (en QEMU: 92 MB/s el SATA y
unos 250 MB/s el NVMe, sobre imágenes de 64 MB).
