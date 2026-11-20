# Auditoría de Hispa-DOS por dentro: compatibilidad con MS-DOS 6.22, memoria y metas

*20/11/2026. Rama `auditoria-dos`, desde la cabeza de `v0.1-nucleo`
(0ac48f9). Solo se ha investigado y medido: no se ha tocado el sistema.
Las medidas se repiten con `tests/run_auditoria_mem_tests.sh`, que usa el
programa nuevo `tests/progs/audita.asm` (AUDITA.COM).*

## Para Carlos, en pocas palabras

**Por fuera, Hispa-DOS se parece mucho a MS-DOS. Por dentro, todavía no lo
es.** Los programas normales (juegos, utilidades, el propio Windows en lo
básico) funcionan porque usan las funciones de siempre (INT 21h). Los
programas que miran *dentro* del DOS, como Windows para Trabajo en Grupo,
las redes, los lectores de CD de la época, MEMMAKER o Norton, se encuentran
con cosas que no están donde las espera MS-DOS, o que están vacías.

Lo que ha visto el usuario con Windows para Trabajo en Grupo 3.11 tiene
explicación:

- **VSHARE.386 no carga** porque el núcleo se lo impide a propósito. VSHARE
  escribe en posiciones fijas de la memoria de MS-DOS, y en Hispa-DOS esas
  posiciones contienen otras cosas. El núcleo marca su segmento con un
  valor (0FFh en el octeto 4) que hace que VSHARE no se cargue, para evitar
  que lo estropee. Para que cargue hay que **ordenar los datos del núcleo
  igual que MS-DOS** (meta M3).
- **El SETUP dejó los cambios en .WIN** (no tocó CONFIG.SYS ni
  AUTOEXEC.BAT). La causa no está confirmada. Hay tres sospechosos y se
  pueden comprobar con `make TRACE=1`:
  - la lista de listas dice que la unidad de arranque es la «0»
    (LoL+43h = 0);
  - la función 0Dh (vaciar los discos) **devuelve a la raíz la carpeta
    actual de todas las unidades**;
  - la versión dice «fabricante EEh» en vez de «Microsoft» (FFh).
- **El ratón** lo arregla otra sesión (rama `win311-compat`).

**Memoria.** Medido en QEMU con 32 MB. «Libre» es la memoria que recibe de
verdad un programa: la ha comprobado AUDITA.COM con el bloque que le da el
DOS, y coincide con la cifra de MEM.

| Configuración | Hispa-DOS (medido) | MS-DOS 6.22 (cifras de referencia) |
|---|---|---|
| Sin CONFIG.SYS (F5) | **527 KB** | ≈ 575-580 KB |
| Solo XMS y `DOS=HIGH` | **608 KB** | ≈ 615-620 KB |
| «Normal» (CD, USB, ratón, teclado, sonido) | **560 KB** | ≈ 600-615 KB (todo abajo) |
| «Normal» con red | **545 KB** | ≈ 590-600 KB |
| «Juegos» (EMS, UMB, SB emulada, DPMI) | **551 KB** | ≈ 610-620 KB |
| «Normal» con todo en alto (`DOS=HIGH,UMB`, LH) | **607 KB**, pero **Windows 386 mejorado no arranca así** | ≈ 615-625 KB **y Windows arranca** (≈ 625-634 KB tras MEMMAKER) |

Las cifras de MS-DOS 6.22 no se han medido aquí (no se usa MS-DOS). Son las
habituales en la documentación y las revistas de la época para un PC con
VGA, con HIMEM, EMM386 y los controladores típicos. Valen como orden de
magnitud para fijar las metas.

Lo que más memoria se come:

1. **HSPSND gasta 40 KB abajo**, 56 KB con la Sound Blaster emulada. Casi
   todo son sus búferes de sonido (4 × 8 KB), que podrían ir en la memoria
   extendida.
2. **Windows y la memoria superior no conviven.** HSPEMM no sabe pasarle a
   Windows sus bloques de memoria superior (UMB), y por eso «Normal» no
   puede usarlos. Con MS-DOS, `HIMEM + EMM386 + DOS=HIGH,UMB + WIN` es lo
   normal.
3. **El núcleo deja abajo unos 25 KB** aunque esté en la HMA. MS-DOS deja
   unos 16-17 KB: además del código, sube a la HMA los búferes de disco.
4. **Sin memoria extendida, el intérprete de órdenes ocupa 50 KB.** Se
   parte en dos y deja libre la parte grande solo si hay XMS. COMMAND.COM de
   MS-DOS deja 3 KB residentes y vuelve a leer el resto del disco al
   acabar cada programa.

**¿Hay que rehacerlo desde cero?** No todo. **Sí** hay que rehacer desde
cero dos piezas:

- **los datos del núcleo y la parte que maneja ficheros y carpetas**: el
  «segmento de datos» con el mapa de MS-DOS, la CDS que se use de verdad,
  la SDA completa y el redirector de red y de CD;
- **la parte de memoria de HSPEMM**.

Lo demás está bien hecho y probado, y se arregla: FAT12/16/32, ISO 9660, la
consola, EXEC, los MCB, HSPXMS, HSPDPMI, el monitor V86 de HSPEMM y la
Sound Blaster emulada. Rehacer el núcleo entero tiraría mucho trabajo que
ya funciona, sin ganar nada.

**Las metas, en una línea cada una** (el detalle está en el apartado 4):

| | Meta | Prioridad |
|---|---|---|
| M0 | Arreglos rápidos que rompen hoy (0Dh, 63h, LoL, CDS+4Fh, 1Bh/1Ch...) | inmediata |
| M1 | Windows 3.11 y WfW 3.11: SETUP rápido aplica los cambios y arranca en 386 mejorado sin avisos, con VSHARE, ratón, red y varias sesiones MS-DOS | 1 |
| M2 | ≥ 620 KB libres en «Normal» (CD, ratón, teclado, sonido) **con Windows funcionando** | 1 |
| M3 | Datos del núcleo como MS-DOS 6.22: lista de listas, SFT, CDS, DPB y SDA | 1 |
| M4 | Redirector (INT 2Fh 11xxh/12xxh) y API de MSCDEX: CD, red de MS y la de WfW | 2 |
| M5 | HSPEMM 2: EMS 4.0, VCPI, UMB **y Windows 386 mejorado a la vez**, VDS, memoria dinámica | 1 |
| M6 | HSPXMS completo (copia rápida propia, opciones, 4309h) | 2 |
| M7 | Secciones críticas (INT 2Ah), ErrorMode y errores extendidos como 6.22 | 2 |
| M8 | FILES/BUFFERS de verdad, tabla de handles ampliable (67h) y herencia correcta | 2 |
| M9 | Dispositivos reales (PRN, LPTn, AUX, COMn, CLOCK$) e IOCTL completa | 3 |
| M10 | OPTIMIZA: el MEMMAKER de Hispa-DOS, con `/L:` y `/S` en DEVICEHIGH y LH | 2 |
| M11 | Pasar una batería de programas reales de la época (lista en M11) | continua |
| M12 | Programas de Windows en Hispa Ventanas: (a) aviso claro ya; (b) cargador NE, a largo plazo | (a) inmediata, (b) 4 |

---

## 1. Mapa del sistema

### Piezas, tamaño y para qué sirven

Tamaños de `build/` tras `make -s para-pruebas`. «Residente» es lo que se
queda en memoria, según MEM /C en QEMU.

| Pieza | Fuente (líneas) | Fichero | Residente | Qué hace |
|---|---|---|---|---|
| Sector de arranque, MBR | `boot/` (789) | — | — | Carga KERNEL.SYS en 0070:0000 |
| **Núcleo** | `kernel/kernel.asm` (16.533) | KERNEL.SYS 38.728 | 62 KB abajo sin HMA; ≈ 25 KB abajo + 40 KB en la HMA con `DOS=HIGH` | INT 21h/20h/23h-29h/2Fh, FAT12/16/32, ISO 9660, CONFIG.SYS con menús, F5/F8, carga de controladores, MCB/UMB, SHARE integrado, consola con historial |
| **Intérprete** | `shell/command.asm` (8.417) | COMMAND.COM 25.345 | ≈ 2 KB + entorno (con XMS: el resto se guarda en XMS al lanzar); 50 KB sin XMS | Órdenes internas (también MEM, LH), .BAT, cambio de cuerpo a XMS |
| HSPXMS.SYS | `drivers/hspxms.asm` (1.309) | 3.612 | ≈ 2 KB | XMS 3.0, A20, HMA |
| HSPEMM.SYS | `drivers/hspemm.asm` (4.719) | 15.456 | en «Juegos» va dentro de SISTEMA | Monitor V86: EMS 4.0, VCPI, UMB, puertos virtuales (SB, joystick, A20) |
| HSPDPMI.COM | `drivers/hspdpmi.asm` (6.182) | 23.434 | 28 KB (en UMB en «Juegos») | Servidor DPMI 0.9 de 16/32 bits (crudo o cliente VCPI) |
| HSPCD.SYS | `drivers/hspcd.asm` (1.230) | 5.267 | pequeño (dentro de SISTEMA) | Lectores de CD/DVD IDE y SATA (ISO 9660 la lee el núcleo) |
| HSPUSB.SYS | `drivers/hspusb.asm` (6.445) | 37.652 | según el equipo | UHCI/OHCI/EHCI/xHCI: memorias, teclado, ratón, mandos |
| HSPRATON.COM | `drivers/hspraton.asm` (2.722) | 7.523 | 2,8 KB | INT 33h (PS/2, serie, USB, rueda) |
| HSPSND.COM | `drivers/hspsnd.asm` (7.846) | 42.643 | **40 KB** (56 KB con /SB) | Sonido HD Audio, AC'97 y SB; SB16 emulada |
| HSPRED.COM | `drivers/hspred.asm` (6.857) | 22.254 | 14 KB | «Packet driver» para 6 familias de tarjetas |
| HSPWIFI.COM | `drivers/hspwifi.asm` (2.392) | 11.849 | — | Wi-Fi (sobre HSPRED) |
| HSPJOY.COM | `drivers/hspjoy.asm` (2.455) | 7.121 | solo si hay mando | Mandos de juego |
| HSPACPI.COM | `drivers/hspacpi.asm` (1.779) y `acpi/` | 6.677 + HSPACPI.BIN | — | Apagado ACPI (no funciona en V86) |
| HSPRAM.SYS | `drivers/hspram.asm` (388) | 891 | | Disco en RAM |
| TECLADO (KEYB) | `utils/keyb.asm` | 3.181 | 1,3 KB | Teclado español, aprendido (TECLAS.INI) |
| Utilidades | `utils/` (59.304 en 40 ficheros) | — | — | FORMAT, FDISK, SYS, XCOPIAR, INSTALAR, ACTUALIZAR... |
| Hispa Ventanas | `ventanas/` (55.815) | VENTANAS.COM 184.432 | lanzador ≈ 2,5 KB (en UMB si hay) | Entorno gráfico, cliente DPMI de 32 bits |
| Programas .HVP | `programas/` (128.070) | — | — | Oficina, juegos, Archivos, Navegador... |
| HW32 (486) | `utils/hw32.asm` y `w32/` | HW32.COM 36.784 + DLL | — | Cargador PE de Win32 sobre HSPDPMI |

### Quién depende de quién

```
BIOS (o HispaBIOS/UEFI)
 └─ boot ─> KERNEL.SYS ─────────────┬─> COMMAND.COM (sin XMS no se parte: 50 KB)
             │  (INT 13h directa:   │
             │   sus discos no van  └─> AUTOEXEC.BAT: TECLADO, HSPRATON, HSPSND...
             │   por un controlador)
             ├─ HSPXMS.SYS ──┬─> DOS=HIGH (el núcleo se sube a la HMA)
             │               ├─> COMMAND (guarda su cuerpo en XMS)
             │               └─> HSPEMM.SYS (V86) ──┬─> UMB (DOS=UMB, DEVICEHIGH, LH)
             │                                      ├─> EMS / VCPI (DOS/4GW, juegos)
             │                                      └─> HSPSND /SB (SB emulada por puertos)
             ├─ HSPCD.SYS (modo irreal: el SATA no va en V86)
             ├─ HSPUSB.SYS (con HSPEMM: MMIO por INT 15h 87h)
             └─ HSPDPMI.COM (crudo o cliente VCPI) ─┬─> VENTANAS.COM ─> .HVP
                                                    └─> HW32 (486) ─> DLL Win32
Windows 3.1x ─> necesita HSPXMS; en 386 mejorado NO con HSPEMM con UMB/EMS en uso
```

Dependencias que limitan:

- **«Normal» o «Juegos».** En «Normal» el procesador va en modo real: el CD
  SATA funciona, el sonido HD Audio también, y Windows arranca en 386
  mejorado. A cambio no hay memoria superior. «Juegos» tiene memoria
  superior pero no permite Windows ni el CD SATA. MS-DOS 6.22 con EMM386
  sí permite Windows y memoria superior a la vez.
- **Los discos del núcleo no pasan por un controlador.** El núcleo lee y
  escribe con INT 13h directamente. Los DPB apuntan a un controlador nulo
  (`dev_disk`). Una caché que se meta en la cadena de controladores no ve
  esos discos (SMARTDRV engancha INT 13h, y por eso sí funciona).
- **El intérprete depende de XMS** para dejar memoria libre.

---

## 2. Compatibilidad interna con MS-DOS 6.22, pieza a pieza

Referencias:

- Ralf Brown's Interrupt List (RBIL);
- «Undocumented DOS»;
- la API de MS-DOS 6.22;
- el código de FreeDOS (`kernel`, GPL): `hdr/lol.h`, `sft.h`, `cds.h`,
  `kernel/inthndlr.c`, `int2f.asm`, `ioctl.c`, `task.c`. FreeDOS copia las
  posiciones de MS-DOS 5/6 porque los programas las leen directamente.

No se ha usado ni descargado nada de Microsoft. Las líneas citadas son de
`kernel/kernel.asm` salvo que se diga otra cosa.

Leyenda: **hecho** = como 6.22; **parcial** = está, pero faltan casos;
**distinto** = responde, pero no como 6.22 (es lo más peligroso, porque el
programa cree que ha funcionado); **falta** = no existe.

### 2.0 Lo que ve un programa (medido con AUDITA.COM en «Normal»)

| Pregunta | Respuesta de Hispa-DOS | MS-DOS 6.22 | Estado |
|---|---|---|---|
| 3000h versión | 6.22, **OEM = EEh** | 6.22, OEM = FFh | distinto |
| 3306h versión verdadera | 6.22, rev. 0, DH=10h (en la HMA) | igual | hecho |
| 3305h unidad de arranque | DL = 1 (A:) | igual | hecho |
| LoL (52h) | 0070:0AE2; primer MCB 05E4h | DOS_DS:0026h | distinto (otra posición) |
| LoL −0Ch...−04h | **texto de un mensaje** («...tema detenido») | reintentos de compartición, búfer actual, entrada de CON | distinto |
| LoL +12h (búferes) | **0000:0000** | puntero al registro de búferes | falta |
| LoL +34h...+6Fh | **todo a cero** (unidad de arranque, XMS, BUFFERS, enlace y raíz de las UMB) | rellenos | falta |
| SFT | 2 bloques: 5 + 35 entradas | 5 + (FILES − 5) | parcial (FILES= no cuenta) |
| CDS de A:, +4Fh (posición de la barra raíz) | **0** | 2 | distinto (error) |
| SDA (5D06h) | 0070:0CD2, **CX = 80h**, DX = 18h | ≈ 7xxh octetos | falta casi toda |
| 5D0Bh | responde | error (solo existe en DOS 4.x) | distinto |
| 2F 1000h SHARE | AL=FFh (integrado) | FFh si hay SHARE | hecho (a su manera) |
| 2F 1200h servicios internos | **sin respuesta** | AL=FFh | falta |
| 2F 1500h MSCDEX | **sin respuesta, también con HSPCD cargado** | BX = lectores | falta |
| 2F 1A00h ANSI.SYS | sin respuesta | FFh con ANSI.SYS | falta |
| 2F 4A01h HMA libre | BX = 5FF0h (24 KB), en FFFF:A010 | lo que deje el DOS | hecho |
| 6300h DBCS | **CF=1, DS:SI sin tocar** | DS:SI = tabla (vacía) | falta |
| 6900h número de serie | **CF=1** | serie y etiqueta | falta |
| 5D0Ah poner error extendido | **CF=1** | lo pone | falta |
| 5E00h nombre de máquina | CF=1, **AX sin código de error** | CX=0 (sin red) | falta |
| 71A0h nombres largos | AX=7100h, CF=1 | igual | hecho |
| 7302h (FAT32) | funciona | no existe en 6.22 | extra (inofensivo) |

### 2.1 INT 21h, función a función

Referencias: RBIL (INT 21h), FreeDOS `kernel/inthndlr.c`, `ioctl.c`, `task.c`,
`kernel.asm` (SDA). Las líneas son de `kernel/kernel.asm` en la cabeza de
`v0.1-nucleo` (0ac48f9). Tabla de despacho: `fntable` (l. 15983), `MAXFN = 73h`
(l. 15936); entrada `int21` (l. 10587).

Leyenda: **hecho** = como 6.22 · **parcial** = lo básico, faltan casos ·
**distinto** = responde, pero no como 6.22 · **falta** = `fn_unsup` (CF=1, AX=0001h... AL=0).

#### Entrada, pilas y estado

| Cosa | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| Marco de registros como MS-DOS, PSP:2Eh = SS:SP del llamante | hecho | 10569-10690 | Bien: tres pilas (disco, E/S, auxiliar para INT 24h). |
| 33h/50h/51h/62h/64h sin cambiar de pila ni InDOS | hecho | 10601-10626 | Como MS-DOS. |
| Mitades altas de los registros de 32 bits intactas | hecho | K_LEAVE l. 54 | Necesario para DOS/4GW. |
| `InDOS` (SDA+1) | hecho | 10674 | |
| `ErrorMode` (SDA+0, «dentro de INT 24h») | **falta** | `sda` l. 16146; nunca se escribe (se usa `crit_on`, l. 16245) | Los residentes que miran `[34h]-1` antes de abrirse (SideKick, PRINT, TSR de captura, temporizadores de red) pueden saltar *durante* un INT 24h. |
| SDA+02h/03h/06h/07h/08h (unidad, lugar, acción, clase, ES:DI del error) | **falta** | l. 16149-16155 | Siempre 0. Ver 59h. |
| SDA+17h (BREAK extendido) | distinto | `break_flag` aparte | Quien lea la SDA ve 0 con BREAK=ON. |
| `last_err` al fallar | hecho | `ret_err` l. 10891 | Pero los fallos de FCB (AL=FFh) no lo ponen. |
| Vaciado de la FAT/FSInfo tras **cada** llamada | distinto (más seguro) | `i21_ret` l. 10850 | Sin caché diferida entre llamadas: lento con SMARTDRV ausente, pero no rompe. |

#### 00h-0Ch (consola y terminación)

| Fn | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| 00h terminar | hecho | 10908 | |
| 01h entrada con eco | hecho | 10923 | Ctrl+C → INT 23h. |
| 02h salida | hecho | 10929 | No devuelve AL = carácter (6.22 sí, sin documentar). |
| **03h** leer AUX | **falta** | `fntable` l. 15984 | Programas de terminal/BASIC antiguos (`OPEN "AUX"` no, pero sí 03h directo). Además AUX es NUL (ver abajo). |
| **04h** escribir AUX | **falta** | idem | |
| **05h** escribir PRN | **falta** | idem | Imprimir «a la antigua» (dBase `SET PRINT ON`, programas de BASIC compilado, algunos procesadores de texto) no hace nada. |
| 06h E/S directa | hecho | 10933 | |
| 07h/08h entrada sin eco | hecho | 10953/10947 | |
| 09h cadena `$` | hecho | 10957 | |
| 0Ah línea con búfer | hecho | 10971 | Redirigida: hasta CR, como DOS. |
| 0Bh estado de entrada | hecho | 11000 | |
| 0Ch vaciar y leer | parcial | 11008 | Solo vacía si la entrada es CON; AL no válido no devuelve AL=0. |

**Dispositivos de carácter del núcleo** (l. 16090-16124): solo CON es real.
`AUX`, `PRN`, `CLOCK$`, `COM1` y `LPT1` usan `dev_intr_null` (l. 10441): todo lo
que se escribe se tira y leer da 0 octetos. **No existen** `COM2`-`COM4`,
`LPT2`, `LPT3` ni `CONFIG$`: `OPEN "COM2"` o `COPY X COM2` crean un *fichero*
llamado COM2. Los handles 3 (stdaux) y 4 (stdprn) son NUL (l. 5420-5427).
Rompe: imprimir desde DOS (`COPY F PRN`, `PRINT`, programas que abren `LPT1`),
comunicaciones por `COMx` vía DOS (Kermit, Telix en modo DOS, MODE COM),
programas que leen la hora de `CLOCK$`.

#### 0Dh-2Eh

| Fn | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| **0Dh** reiniciar disco | **distinto (grave)** | 11033 | En 6.22 solo vacía búferes. Aquí **vuelve a recorrer todos los discos** (`drives_scan`, borra `drv_tab`) y **pone en la raíz la carpeta actual de C: a X:** (borra `cur_paths` desde la unidad 2). SMARTDRV, instaladores (el SETUP de Windows, de Office), compresores, Norton y muchos juegos llaman a 0Dh antes de escribir o al salir: tras ello el programa ya no está en su carpeta y abre ficheros relativos que «no existen». |
| 0Eh unidad actual | hecho | 11044 | AL = máx(unidades, LASTDRIVE). |
| 0Fh-17h, 21h-24h, 27h, 28h FCB | hecho/parcial | 14880-15411 | FCB normales y extendidos sobre la SFT principal (índice en FCB+18h, marca 'H'). `FCBS=` se ignora (l. 3500), la tabla `sft_fcb` está vacía. 11h/12h guardan el estado de búsqueda en el FCB *de entrada* (FCB+0Ch/0Eh/18h/1Ah), no solo en la DTA. Los fallos no ponen el error extendido. |
| 18h, 1Dh, 1Eh, 20h (nulas CP/M) | hecho | `fn_unsup` | Devuelven AL=0 como 6.22. (Ponen CF y error 1; 6.22 no toca CF: inocuo.) |
| 19h unidad actual | hecho | 11057 | |
| 1Ah DTA | hecho | 11072 | |
| **1Bh** info de asignación (unidad actual) | **falta** | `fntable` | Devuelve AL=0 en vez de sectores/clúster, y **no da DS:BX al byte de medio**: el programa lee basura. Usan 1Bh/1Ch: CHKDSK y utilidades viejas, Norton SI, instaladores que calculan sitio, programas de Turbo Pascal 3/QuickBASIC. |
| **1Ch** info de asignación (unidad DL) | **falta** | idem | idem |
| 1Fh / 32h DPB | hecho | 6854 / 6857 | DPB de DOS 4+ rehecho en cada llamada (ver auditoría de estructuras). En CD devuelve el DPB (6.22 con MSCDEX da AL=FFh). |
| 25h / 35h vectores | hecho | 11338 / 11350 | |
| 26h crear PSP | parcial | 13252 | Copia el PSP actual pero no pone PSP:02h (tope) ni los vectores 22h-24h actuales en 0Ah-15h. |
| 29h analizar nombre | hecho | 12050 | |
| 2Ah/2Bh/2Ch/2Dh fecha y hora | hecho | 11636-11760 | Validan como DOS (detección de DESQview con 2B01h). |
| 2Eh VERIFY | distinto | `fn_nop` | No guarda nada; 54h siempre da 0. Inocuo. |
| 2Fh DTA | hecho | 11078 | |

#### 30h-3Fh

| Fn | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| 30h versión | parcial | 11763 | 6.22, OEM = **EEh** (MS-DOS = FFh, IBM = 00h). Con AL=01h da BH=0 aunque el DOS esté en la HMA (3306h sí da 10h): incoherente. Sin SETVER (PSP:40h a 0, LoL+37h nulo). |
| 31h residente | hecho | 10917 | Mínimo 6 párrafos, como 6.22. |
| 3300h/3301h BREAK | hecho | 11775 | |
| **3302h** leer y poner BREAK | **falta** | 11789 (`ret` sin tocar nada) | La usan DOS4GW/DOS32A y otros extensores y TSR para guardar/restaurar el BREAK en una sola llamada: reciben DL sin cambiar. |
| 3305h unidad de arranque | hecho | | |
| 3306h versión verdadera | hecho | 11896 | BL=6, BH=22, DH=10h con DOS=HIGH. |
| 33xxh desconocida | distinto | | 6.22 devuelve AL=FFh; aquí AL intacto. |
| 3368h/3369h | propias | 11800-11895 | Extensiones de Hispa (letras): no chocan con nada conocido. |
| 34h InDOS | hecho | 11909 | Pero el byte anterior (ErrorMode) nunca se pone (ver arriba). |
| 36h espacio libre | hecho | 11084 | FAT32 recortado a 2 GB como 7.1. |
| 37h carácter de opción | parcial | 11913 | Solo 3700h. 3701h no guarda; 3702h/3703h (DEV\ prefijo) no responden. Inocuo. |
| 38h país | parcial | 11920 | Solo España (34), tabla fija con «EUR». `COUNTRY=` se ignora (l. 3503). Pedir otro país da error 2 (MS-DOS lo leería de COUNTRY.SYS). |
| 39h/3Ah/3Bh carpetas | hecho | 12976 / 13063 / 12172 | 3Bh actualiza `cur_paths` y rehace la CDS (la CDS es un *espejo*: escribir en ella no cambia nada; ver estructuras). |
| 3Ch/3Dh crear/abrir | hecho | 12926 / 12239 | Modos de compartición propios (SHARE integrado, l. 9505). En CD se deja abrir AL=2 como solo lectura (extensión deliberada). |
| 3Eh cerrar | hecho | 12285 | |
| 3Fh leer | parcial | 12294 | **CON siempre en modo «cocinado»**: no hay modo binario (ver 4401h). Un programa que pone la consola en crudo y lee el handle 0 de uno en uno (C con `setmode(0,O_BINARY)`, DJGPP, Kermit, editores portados de Unix) recibe líneas enteras y con eco. |

#### 40h-4Fh

| Fn | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| 40h escribir | hecho | 12410 | CX=0 trunca. A CON pasa por el driver CON instalado (`con_raw`, NANSI/ANSI valen). |
| 41h borrar | hecho | 12948 | Error 20h si está abierto (SHARE). |
| 42h mover puntero | hecho | 12463 | |
| 4300h/4301h atributos | hecho | 12497 | Cualquier AL≠0 se trata como 4301h (4302h+ deberían dar error 1). |
| 44h IOCTL | parcial | 12548 | Detalle en la tabla siguiente. |
| 45h/46h duplicar | hecho | 12809 / 12820 | Límite fijo de 20 handles. |
| 47h carpeta actual | hecho | 12192 | AX=0100h como MS-DOS. |
| 48h/49h/4Ah memoria | hecho | 13579-13608 | 4Ah pasa el bloque al proceso actual. Estrategias y UMB en `mcb_alloc` (ver memoria). |
| 4B00h/4B01h EXEC | hecho, con diferencias | 13751-14198 | Ver «EXEC y PSP». |
| 4B03h overlay | hecho | 14200 | |
| **4B05h** fijar estado de ejecución | **falta** | 13755 (error 1) | La usan los depuradores y cargadores que hacen 4B01h y luego saltan al programa (Turbo Debugger, CodeView, algunos lanzadores) para que el DOS ponga bien A20/versión. |
| 4Ch/4Dh | hecho | 10912 / 13610 | 4Dh solo una vez (como DOS). |
| 4Eh/4Fh buscar | hecho | 13617 / 13682 | DTA con marca propia en +11h ('DN') y clúster alto en +13h (FAT32); el resto como DOS. Los dispositivos «existen» en cualquier carpeta (IF EXIST X\NUL). |

#### IOCTL (44h)

| Sub | Estado | Nota / qué rompe |
|---|---|---|
| 4400h info | parcial | Ficheros: unidad + bit 6. CON: siempre 80D3h (**bit 5 «crudo» nunca**). Drivers externos: solo bits 0-4 del atributo + 80h; **falta el bit 14 (admite IOCTL)** que miran IFSHLP, MSCDEX-clientes y CTMOUSE antes de 4402h. |
| **4401h** poner info | **distinto** | Se acepta y **no hace nada** (l. 12795): sin modo crudo en CON ni en drivers. Rompe la E/S binaria por handles (ver 3Fh). |
| 4402h/4403h IOCTL de carácter | hecho | l. 12573 (lo usa IFSHLP). |
| **4404h/4405h** IOCTL de bloque | **falta** | Drivers de bloque con canal de control (DoubleSpace/DRVSPACE, Stacker, CD con drivers de bloque, cintas). |
| 4406h/4407h estado | distinto | Siempre FFh «listo». En un **fichero al final** 6.22 da 00h: un programa que lee la entrada redirigida mientras 4406h diga «hay» no acaba nunca. |
| 4408h extraíble | hecho | |
| 4409h unidad remota | parcial | Siempre DX=0 (local): sin bit 12/15 (red/SUBST). |
| **440Ah** handle remoto | **falta** | Programas de red y bases de datos (Clipper, dBase, Paradox) y la biblioteca de C de Microsoft al abrir. Error 1 → la mayoría lo toma por «local». |
| **440Bh** reintentos de compartición | **falta** | Programas de red y bases de datos al arrancar (algunos abortan si falla). |
| **440Ch** IOCTL genérica de carácter | **falta** | MODE CON (páginas de códigos, 5Fh/7Fh tamaño de pantalla), DISPLAY.SYS, KEYB de terceros. |
| 440Dh 60h/40h parámetros | parcial | 60h hecho (también 48h FAT32); **40h se acepta sin hacer nada**. Categoría (CH) no se comprueba. |
| 440Dh 66h/46h número de serie | hecho | |
| **440Dh 41h/61h/42h/62h/47h/67h/68h** | **falta** | Escribir/leer/formatear/verificar pista, bandera de acceso, tipo de medio: FORMAT, DISKCOPY y SYS de MS-DOS, Norton (NDD, Safe Format), PC Tools, copiadores de disquetes de juegos. |
| **440Eh/440Fh** mapa de letras lógicas | **falta** | CHKDSK/SCANDISK/DEFRAG, el Administrador de archivos de Windows al ver A:/B:. Error 1 en vez de AL=0. |
| 4410h/4411h consulta | falta (correcto) | Error = «no se admite»: es la respuesta esperada. |

#### 50h-5Fh

| Fn | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| 50h/51h/62h PSP | hecho | 12032 / 12028 | |
| 52h lista de listas | parcial | 12036 | Ver estructuras: +34h a +73h a cero (unidad de arranque, XMS, búferes, **raíz de UMB +66h = 0**). |
| **53h** BPB → DPB | **falta** | | Drivers de disco en RAM y de bloque que construyen su DPB (algunos RAMDRIVE/XMSDSK, DRIVER.SYS de terceros). |
| 54h VERIFY | distinto | 11974 | Siempre 0. |
| 55h PSP hijo | parcial | 13264 | Hereda los 20 handles **sin mirar el bit de «no heredar»**; no pone vectores 22h-24h. |
| 56h renombrar | hecho | 13137 | |
| 5700h/5701h fecha de fichero | hecho | 12843 | 5702h-5704h (atributos extendidos de DOS 4) no; inocuo. |
| 5800h-5803h estrategia y UMB | hecho | 11979 | |
| 59h error extendido | **parcial (grave para red)** | 12021 | AX bien, pero **clase=1, acción=1, lugar=1 siempre** (BH/BL/CH). 6.22 da p. ej. clase 0Ah/acción 02h (esperar y reintentar) para 20h/21h (compartición/bloqueo), clase 0Bh para «no preparada». Los programas que deciden por la acción (Clipper/dBase en red, Paradox, la RTL de Borland, instaladores) reintentan cuando deberían abandonar o al revés. Sin ES:DI de la etiqueta del disco. |
| 5Ah temporal | hecho | 13526 | Nombre «HSP?????.TMP»; MS-DOS usa 8 cifras hexadecimales sin extensión: inocuo salvo programas que borran `*.` |
| 5Bh crear nuevo | hecho | 12929 | |
| 5Ch bloqueos | hecho | 9626 | SHARE integrado; error 21h. |
| **5D00h** llamada de servidor | **falta** | 13507 | Servidores de red (NET SHARE de WfW en DOS, LANtastic, servidores de ficheros) y algunos programas que ejecutan DOS «en nombre de» otra máquina. |
| 5D01h-5D05h, 5D07h-5D09h | falta | | Cerrar ficheros por máquina, cola de impresión de red. |
| 5D06h SDA | **distinto (grave)** | 13515 | Devuelve CX=80h, DX=18h. La SDA de 6.22 mide **~0x700-0x800 octetos**: los búferes de nombre (SDA+9Eh y +11Eh), la entrada de directorio (+1B3h), la CDS temporal (+1D3h), el SFT actual (+27Eh), la CDS actual (+282h)… **no existen**. Los redirectores (MSCDEX, SHSUCDX, Novell NETX/VLM, LANtastic, Microsoft Network Client, INTERLNK) leen ahí el nombre de la operación; los conmutadores de tareas (DOSSHELL, DESQview, TaskMAX) y los TSR que guardan la SDA para llamar al DOS desde una interrupción guardan 128 octetos que no contienen el estado real del núcleo (`cur_paths`, `npath`, `w_*`, `fentry`, cachés): **reentrar al DOS desde un TSR mientras otro programa está dentro del DOS corrompe la operación interrumpida**. |
| **5D0Ah** poner error extendido | **falta** | | La usan los TSR bien hechos (y COMMAND, PRINT, KRNL386) para dejar el error extendido como estaba tras usar el DOS desde una interrupción. |
| 5D0Bh lista de zonas de la SDA | parcial | 13521 | Responde con dos zonas (18h siempre, 68h dentro del DOS) que no contienen el estado real (ver 5D06h). DOSMGR de Windows la usa para instanciar: funciona porque el resto del estado se declara aparte en 1605h (`win_inst`, l. 16180). |
| **5Eh** (nombre de máquina, impresoras de red) | **falta** | | 5E00h lo piden programas «de red» al arrancar; sin red, 6.22 da CX=0 (no instalado). |
| **5Fh** (redirecciones, NET USE) | **falta** | | 5F02h/5F03h/5F04h: NET USE, el Administrador de archivos, programas que listan unidades de red. 5F07h/5F08h (activar/desactivar unidad) los usa Windows y MSCDEX. Sin el interfaz de redirector de INT 2Fh 11xxh (el núcleo **nunca** llama a INT 2Fh 11xxh, ni mira el bit 8000h de la CDS) no puede haber unidades de red de terceros. |

#### 60h-6Ch, 71xxh, 73xxh

| Fn | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| 60h TRUENAME | parcial | 12217 | Bien para ficheros; para dispositivos 6.22 da «X:/CON». Sin SUBST/JOIN/red. |
| 61h (nula) | hecho | | |
| **63h** tabla DBCS | **falta** | | 6300h debe dar DS:SI a la tabla (vacía) de bytes iniciales DBCS. Aquí CF=1, AL=0 y **DS:SI sin tocar**: quien no mire CF lee basura. Lo llaman KRNL386/USER de Windows 3.1x, los compiladores de Microsoft (C 6/7, MASM) y bibliotecas de C. Arreglo trivial: la tabla ya existe para 6507h (`dbcs_tbl`). |
| 64h (interna) | hecho | ligera | |
| 65h NLS extendida | parcial | 13299 | 01h, 02h, 04h, 05h, 06h, 07h, 20h-23h. 23h acepta S/N además de Y/N (bien). Página fija 437 y país 34. Sin 03h (no existe en 6.22, correcto). |
| 6601h/6602h página de códigos | parcial | 12042 | Siempre 437; 6602h no cambia nada ni da error. |
| **67h** número de handles | **distinto (grave)** | 12046 (`ret`) | Devuelve «bien» **sin hacer nada**. Además la JFT tiene **20 entradas fijas** (`jft_alloc` l. 8681, `get_sft` l. 8562, `build_psp`, `do_term`): no se miran PSP:32h ni se amplía. `FILES=` se ignora (l. 3497) y la SFT es de **40 entradas fijas** (`NSFT`). Rompen: compiladores e IDE (Borland C++ 3.1, Watcom), bases de datos (Clipper con `F` alto, Paradox, dBase IV), DOS/4GW y DPMI con muchos ficheros, Windows 3.1x con muchas aplicaciones (KRNL386 pide FILES≥30-40 por VM), instaladores que abren muchos ficheros a la vez. |
| 68h/6Ah confirmar | hecho | 13239 | |
| **69h** número de serie | **falta** | | 6900h/6901h (DOS 4+): LABEL/VOL de terceros, programas de protección. 440Dh 66h sí está. |
| 6Bh (nula) | hecho | | |
| 6Ch abrir extendido | parcial | 12865 | Acciones bien; **BH (bit 5 confirmar, bit 6 sin INT 24h) se ignora**; al crear no aplica el modo de BL. |
| 71xxh LFN | hecho (como 6.22) | `fn_unsup` | AX=7100h y CF=1: los programas de LFN pasan al modo corto. Correcto. |
| 7302h/7303h/7305h FAT32 | extra | 11144 | Como MS-DOS 7.1 (6.22 no las tiene): inofensivo. 7300h/7301h/7304h dan error. |
| 6Dh-70h, 72h, ≥74h | hecho | `fn_unsup` | |

#### EXEC (4Bh) y PSP

| Cosa | Estado | Dónde | Nota / qué rompe |
|---|---|---|---|
| MZ/ZM, .COM ≤ FF00h, MINALLOC/MAXALLOC, carga arriba con 0/0 | hecho | 13800-13960 | Bien para KRNL386. |
| **Relleno hasta el segmento 1000h** («RELLENO») | **distinto** | 13904-13960 | Todo .EXE (salvo LZEXE y CS=FFF0h) se carga por encima de 64 KB: hace siempre de LOADFIX. Con memoria bien optimizada **se pierden hasta ~36 KB** de bloque libre para el programa (MEM y los juegos ven menos). Mejor: solo con EXEPACK detectado (firma «RB» en la cabecera de EXEPACK) o con una lista. |
| Registros al entrar | distinto | 14181-14189 | AX=0 siempre (6.22: AL/AH = FFh si la unidad del 1.er/2.º FCB no vale; lo miran programas que validan su argumento). BX=CX=SI=DI=BP=0 (6.22: CX=00FFh, DX=DS=ES=PSP, SI=IP, DI=SP, BP=091Ch; algunos protectores y empaquetadores se apoyan en ello). |
| Entorno con 0001h + ruta completa | hecho | 14307 | Doble cero si está vacío. Corta a 32 KB. |
| PSP 00h/02h/05h | parcial | 14378 | La llamada CP/M de PSP:05h apunta a 1000Ch (`0000:00C0` sin A20 o `FFFF:00D0` con A20), pero **ni 0:00C0 ni FFFF:00D0 tienen el salto** al DOS: `CALL 5` (programas portados de CP/M, algunos de los 80) cuelga. |
| PSP 0Ah-15h | hecho | | |
| PSP 16h, 2Ch, 2Eh, 32h, 34h, 38h, 50h, 5Ch, 6Ch, 80h | hecho | | 32h siempre 20. |
| PSP 3Ch-3Fh | distinto | 14097-14100 | Se usan para guardar la DTA del padre; en 6.22 son 3Ch (consola interina DBCS), 3Dh (APPEND/TRUENAME), 3Eh/3Fh (Novell). Con APPEND /X o NetWare puede chocar. |
| PSP 40h (versión de SETVER) | falta | | |
| Herencia de handles | **distinto** | `build_psp` l. 14420-14440 | Copia los 20 **sin mirar el bit 7 del modo** («no heredar», SFT_MODE): los hijos reciben ficheros que el padre quería guardarse (lo usan COMMAND, Windows, gestores de red). |
| Cierre al terminar | parcial | `do_term` l. 14510 | 20 handles fijos; luego FCB (`fcb_term`) y memoria del dueño. Bien. |
| Ctrl+C / INT 23h | parcial | `l_ctrlc` l. 13450 | IRET → repetir; RETF con CF=1 → terminar (4C03h, AH=1 en 4Dh). Pero RETF 2 con CF=1 (SP igual) se toma por «repetir» y 6.22 terminaría. El intérprete raíz no recibe INT 23h. |
| INT 24h | parcial | `crit_ask` l. 4321 | Sobre la pila del programa, BP:SI = cabecera, DI = código: bien. **AH siempre «zona de datos» (3) con todo permitido**: sin zona FAT/directorio/arranque, y **nunca para dispositivos de carácter** (bit 7: impresora sin papel), porque AUX/PRN son NUL. «Descartar» devuelve el código de E/S y no **53h** («fallo en INT 24h») como 6.22. |
| INT 20h/27h | hecho | 15434 / 15437 | Usan el PSP actual, no CS (6.22 exige CS=PSP; inocuo). |
| INT 25h/26h | hecho | 15457 | Paquete CX=FFFFh también. |

#### CONFIG.SYS que afecta a INT 21h

`FILES`, `BUFFERS`, `STACKS`, `FCBS`, `BREAK`, `COUNTRY` se **ignoran**
(`cfg_cmds` l. 3488-3510). `BREAK=ON` no pone el BREAK; `FILES=60` (lo que pide
el SETUP de Windows) no da más de 40 entradas de SFT ni más de 20 por proceso.

### 2.2 Estructuras internas y servicios para residentes

Fuente: `kernel/kernel.asm` en la rama `auditoria-dos` (cabeza 0ac48f9). Las
líneas citadas son de ese fichero. Referencia: Ralf Brown's Interrupt List
(RBIL), «Undocumented DOS» y el código de FreeDOS (`hdr/lol.h`, `hdr/sft.h`,
`hdr/cds.h`, `kernel/kernel.asm` líneas 484-1030, `kernel/inthndlr.c`
`int2F_12_handler`, `kernel/int2f.asm`), que reproduce las posiciones de
MS-DOS 5/6 porque los programas las leen directamente.

Leyenda: **Hecho** = igual que MS-DOS 6.22 en lo que se usa; **Parcial** =
existe pero faltan campos o casos; **Falta** = no existe; **Distinto** = existe
con otra forma o valores (peligroso: el programa cree que funciona).

Posiciones medidas ensamblando el núcleo con `-l` (KSEG = 0070h):

| Estructura | Hispa-DOS (KSEG:desp.) | MS-DOS 5/6 (segmento de datos del DOS) |
|---|---|---|
| Lista de listas (LoL) | 0070:0AEA (en la imagen medida con AUDITA: 0070:0AE2; cambia con cada versión) | DOS_DS:0026 |
| SDA (5D06h) | 0070:0CDC, 80h octetos | DOS_DS:0320, ~7xxh octetos |
| Octeto DS:0004 (formato SDA) | 0FFh adrede (l. 270-274) | 1 (formato DOS 4.0-6.x) |
| CDS | 0070:0F41 (26 × 58h, en .bss) | apuntada por LoL+16h |
| DPB | 0070:1831 (26 × 21h) | cadena desde LoL+00h |
| SFT | 0070:2BFB (5 + 35 entradas) | cadena desde LoL+04h |

El núcleo **no** está organizado como un segmento de datos de MS-DOS: LoL, SDA
y el resto están donde caen en el binario. Todo lo que mira a través de
punteros (LoL, 5D06h, 1607h) lo encuentra; lo que usa **desplazamientos fijos**
del segmento del DOS (VSHARE.386 y, según la documentación, partes de IFSMGR,
de redirectores de red y de algunos residentes) no. Para que VSHARE no se
equivoque, el núcleo pone 0FFh en DS:0004 (l. 270-274), y VSHARE se niega a
cargar. **Esa es la causa de «VSHARE.386 no carga» en WfW 3.11** (está
documentada en `docs/WINDOWS.md`, «Limitaciones»).

---

#### 2.2.1 Lista de listas (INT 21h AH=52h, `fn_52` l. 12036; tabla l. 16076-16093)

| Desp. | Campo (MS-DOS 6) | Hispa-DOS | Estado | Qué rompe |
|---|---|---|---|---|
| -0Ch | reintentos de compartición | texto de `msg_rootterm` | Distinto | SHARE/redirectores que lo leen o escriben: pisan un mensaje |
| -0Ah | demora de compartición | texto | Distinto | ídem |
| -08h | búfer de disco actual (dd) | texto | Distinto | utilidades que miran los búferes |
| -04h | puntero a la entrada de CON sin leer | texto | Distinto | residentes de teclado (raro) |
| -02h | primer MCB | `first_mcb` (se escribe en cada 52h, l. 12040) | Hecho | — |
| 00h | primer DPB | `cds_all` lo enlaza (l. 6820-6851) | Hecho | — |
| 04h | primera SFT | `sft_hdr` | Hecho | — |
| 08h | CLOCK$ | `dev_clock` (nulo); un CLOCK$ instalado lo sustituye (l. 3927) | Parcial | el CLOCK$ propio no lee ni escribe la hora |
| 0Ch | CON | `dev_con`; **no se actualiza** si un DEVICE= trae otro CON (l. 3920-3923 solo cambia `con_hdr`) | Parcial | programas que llaman a CON por LoL+0Ch se saltan ANSI/otro CON |
| 10h | sector máximo | 512 | Hecho | CD con sectores de 2048 vía controlador de bloque: si alguno pide más, desborda búferes |
| 12h | registro de búferes (DOS 5+) | 0:0 | Falta | lo que recorra los búferes lee la tabla de vectores |
| 16h | CDS | `cds_tab` | Hecho (puntero) | ver §3 |
| 1Ah | SFT de FCB | `sft_fcb`, 4 entradas vacías | Parcial | — (los FCB no usan SFT en Hispa) |
| 1Eh | FCB protegidos | 0 | Hecho | — |
| 20h | unidades de bloque | `ndrives` (l. 1156) | Hecho | — |
| 21h | LASTDRIVE | fijo 26; `LASTDRIVE=` va a otra variable (l. 3545) | Distinto (inocuo) | — |
| 22h | cabecera NUL | sí, 8004h | Hecho | — |
| 34h | unidades JOIN | 0 | Hecho (no hay JOIN) | — |
| 35h | lista SETVER (desp.) | 0 | Falta | SETVER |
| 37h | lista SETVER (dd) | 0 | Falta | SETVER |
| 3Bh | rutina A20 (DOS=HIGH) | 0 | Falta | casi nadie |
| 3Dh | PSP del último EXEC con DOS en HMA | 0 | Falta | casi nadie |
| 3Fh | BUFFERS x | **0** (BUFFERS= se ignora, l. 3498) | Falta | MEM/MSD/Norton SI muestran 0 búferes |
| 41h | BUFFERS y | 0 | Falta | ídem |
| 43h | **unidad de arranque** (1=A:) | **0** | Falta | MEMMAKER, MSD, instaladores que buscan CONFIG.SYS por la LoL (3305h sí funciona, l. ~fn_33 `.boot`); candidato a revisar en el SETUP de Windows |
| 44h | 386 (movimientos de 32 bits) | 0 | Falta | — |
| 45h | memoria extendida en KB | 0 | Falta | MSD, MEMMAKER, utilidades de información |
| 47h-62h | búferes, «lookahead», búfer de trabajo | 0 | Falta | utilidades de caché/búferes |
| 63h | enlace UMB activo | 0 (el núcleo usa `umb_link`, l. 5035) | Falta | MEM de MS-DOS, MEMMAKER, QEMM Manifest |
| 66h | **primer MCB de la memoria superior** | **0** (debe ser el segmento del puente o FFFFh) | Falta | MEMMAKER, MEM de MS, programas que buscan UMB por la LoL; leer 0000h como MCB se pasea por la tabla de vectores |
| 68h | párrafo donde empezar a buscar | 0 | Falta | — |

Arreglo: rellenar 34h-69h en el arranque y al cambiar UMB/HMA (barato). Mejor:
ver §10, rehacer el segmento de datos con las posiciones de MS-DOS.

#### 2.2.2 SFT (formato DOS 4-6, 3Bh octetos; l. 87-132, 5410-5440, 8587-8640)

Cadena: dos bloques (5 + 35) como MS-DOS, el segundo en KSEG+1 (l. 5415-5421).
`FILES=` **se ignora** (l. 3497): siempre 40 entradas.

| Desp. | MS-DOS 6 | Hispa-DOS | Estado |
|---|---|---|---|
| 00h | referencias | igual | Hecho |
| 02h | modo | igual | Hecho |
| 04h | atributo | igual | Hecho |
| 05h | información de dispositivo | ficheros: unidad + 40h; CON 80D3h; NUL 8084h; otros: atributos del driver & 1Fh + C0h (l. 8592-8605) | Hecho |
| 07h | DPB / driver | DPB propio / cabecera | Hecho |
| 0Bh | primer clúster | igual | Hecho |
| 0Dh/0Fh | hora/fecha | igual | Hecho |
| 11h | tamaño | igual | Hecho |
| 15h | posición | igual | Hecho |
| 19h | clúster relativo | igual (+ alto en 30h) | Hecho |
| 1Bh | sector del directorio | igual | Hecho |
| 1Fh | índice en el sector | igual | Hecho |
| 20h | nombre FCB | igual | Hecho |
| 2Bh | (SHARE) SFT anterior del mismo fichero, dd | **tipo interno** (2Bh), **unidad** (2Ch), **banderas** (2Dh), clúster alto FAT32 (2Eh-2Fh) | Distinto |
| 2Fh | número de máquina (red/Windows) | **parte alta del clúster FAT32** | Distinto, riesgo |
| 31h | PSP propietario | igual | Hecho |
| 33h | (SHARE) registro de compartición | parte alta del clúster en caché | Distinto |
| 35h | último clúster leído | igual | Hecho |
| 37h | puntero al IFS (0 = DOS) | **huella del volumen** (dword, l. 8880-8887) | Distinto, riesgo |

Riesgos de los campos propios:
- El núcleo decide si una entrada está libre o qué es por `SFT_TYPE` (2Bh), no
  por las referencias. Quien rellene o copie entradas a mano (redirectores,
  `INT 2Fh 1216h`-`1226h` en MS-DOS, residentes que «abren» ficheros copiando
  una SFT) deja un tipo que el núcleo no entiende.
- 2Fh es el número de máquina: si DOSMGR, VREDIR o una red lo escriben, en
  FAT32 se corrompe el primer clúster del fichero abierto. No se ha visto
  pasar, pero nada lo protege.
- 37h distinto de 0 dice «fichero de un IFS» a quien lo mire (IFSMGR del
  acceso de 32 bits de WfW 3.11 trabaja con la SFT). Sin probar.

#### 2.2.3 CDS (58h por unidad; `cds_update` l. 6699-6812)

| Desp. | Campo | Hispa-DOS | Estado |
|---|---|---|---|
| 00h | ruta actual (67) | `X:\` + `cur_paths` | Hecho (copia) |
| 43h | banderas | 4000h (física) si la unidad existe; nunca 8000h/2000h/1000h | Parcial |
| 45h | DPB | sí | Hecho |
| 49h | clúster de la carpeta actual | siempre FFFFh | Parcial |
| 4Bh | redirector / parámetro | FFFFh:FFFFh (cubre también 4Dh) | Hecho |
| 4Dh | datos del usuario | FFFFh | Hecho |
| **4Fh** | **posición de la barra raíz** (normalmente 2) | **0** | **Distinto (error)** |
| 51h | tipo de IFS (byte) | **2** (el 2 que debía ir en 4Fh, l. 6809) | Distinto (error) |

Lo grave no son los campos sino el **sentido**: la CDS de Hispa-DOS es un
**espejo de solo escritura**. El núcleo trabaja con `cur_paths` y rehace la
CDS entera (la borra con `rep stosb`, l. 6776-6780) cada vez que cambia algo.
Por eso:
- **SUBST, JOIN** (los de MS-DOS escriben en la CDS) y las unidades de red
  (8000h/C000h) no tienen efecto, y lo que escriban se borra.
- **MSCDEX, redirectores de red (NET de MS, LANtastic, NetWare), VREDIR de WfW
  e IFSMGR** marcan su unidad en la CDS y esperan que el DOS les pase las
  llamadas por INT 2Fh 11xxh: aquí no ocurre nunca (ver §7).
- La barra raíz en 0 (4Fh) confunde a quien construye la ruta mostrada desde la
  CDS (TRUENAME de otros intérpretes, 4DOS, gestores de ficheros).

#### 2.2.4 DPB (21h por unidad; l. 6705-6766)

| Desp. | Campo | Hispa-DOS | Estado |
|---|---|---|---|
| 00h-12h | geometría (unidad, 512, sectores/clúster-1, desplazamiento, reservados, FAT, raíz, primer sector de datos, clústeres+1, sectores/FAT, primer sector de la raíz) | correctos, relativos a la partición | Hecho (FAT32 recortado a FFF6h/FFFFh, como MS-DOS 7) |
| 13h | controlador | **`dev_disk` para todas**, incluidas las de controladores externos (l. 6760-6761) | Distinto |
| 17h | descriptor de medio | sí | Hecho |
| 18h | accedido | 0 | Hecho |
| 19h | siguiente | cadena de las que existen | Hecho |
| 1Dh | dónde buscar libres | parte baja de `D_HINT` | Hecho |
| 1Fh | clústeres libres | FFFFh (desconocido) | Parcial (válido) |

`dev_disk` (l. 16115-16119) es una cabecera de bloque **nula** (`dev_intr_null`):
el núcleo no hace la E/S de sus discos a través de un controlador, sino con
INT 13h directa. Quien llame al controlador del DPB (utilidades de disco,
cachés que se enganchan al controlador de bloque como hace SMARTDRV 4+, la
función 1607h CX=5 de DOSMGR) recibe «hecho» sin que se lea nada. Para las
unidades de HSPRAM/HSPUSB/HSPCD el DPB debería apuntar a su cabecera.

#### 2.2.5 SDA (INT 21h 5D06h/5D0Bh; `fn_5d` l. 13507-13525, datos l. 16146-16165)

5D06h devuelve DS:SI = KSEG:0CDC, CX = 80h, DX = 18h. Solo 00h-17h tienen
contenido; MS-DOS (y FreeDOS, que copia sus posiciones) tiene ~7xxh:

| Desp. | Contenido en MS-DOS 5/6 | Hispa-DOS | Quién lo usa |
|---|---|---|---|
| 00h | ErrorMode (en error crítico) | 0 siempre (el núcleo usa `crit_on`) | residentes que no deben saltar en un error crítico (InDOS-1, vía 34h) |
| 01h | InDOS | sí | Hecho |
| 02h-0Bh | error crítico: unidad, lugar, código, acción, clase, dispositivo | 04h (último error) sí; el resto, parcial | 59h, INT 24h |
| 0Ch | DTA | sí | Hecho |
| 10h | PSP | sí | Hecho |
| 12h | SP en INT 23h | sí | Hecho |
| 14h | código de retorno | sí | Hecho |
| 16h | unidad actual | sí | Hecho |
| 17h | BREAK extendido | **0** (el núcleo usa `break_flag`) | Distinto |
| 1Ah | AX de la última INT 21h | falta | redirectores |
| 1Eh | **número de máquina** | falta (Windows lo da en `win_userid`) | VREDIR, NET |
| 20h-2Dh | estrategia de memoria, ^C, etc. | falta | — |
| 3Ah-9Dh | peticiones a controladores (carácter, medio, E/S) | falta (el núcleo usa `dreq`) | DOSMGR instancia esta zona |
| **9Eh** | **primer nombre de fichero (128, completo)** | falta | **todo redirector**: MSCDEX, NET, VREDIR, LANtastic, NetWare |
| **11Eh** | **segundo nombre (renombrar)** | falta | redirectores |
| 19Eh | bloque de búsqueda (21) | falta | redirectores (4Eh/4Fh remotas) |
| 1B3h | entrada de directorio (32) | falta | redirectores |
| 1D3h | copia de la CDS actual (58h) | falta | redirectores |
| 24Dh/24Eh | atributo de búsqueda / modo de apertura | falta | redirectores |
| 25Ch | tipo de terminación | Hispa lo tiene en +7Fh (`term_type`, l. 152) | — |
| 264h | puntero al marco de INT 21h | el núcleo lo guarda en PSP:2Eh | — |
| 27Ah | dispositivo del nombre | falta | redirectores |
| **27Eh** | **SFT actual** | falta | redirectores, SHARE |
| **282h** | **CDS actual** | falta | redirectores |
| 286h | FCB del llamante | falta | — |
| 2CAh | BX/DS a la entrada de INT 21h | en `win_tmpbx`/`win_tmpds` (tabla de 1607h) | DOSMGR (lo pide por puntero: Hecho) |
| 2DDh-2E3h | apertura extendida (6Ch) | falta | redirectores |

Conclusión: la SDA basta para lo que DOSMGR pide por puntero (InDOS, PSP, DTA),
pero **no sirve a ningún redirector**. Además, el estado real del núcleo en una
llamada (nombres, `w_name`, `dreq`, `cur_drv`, cachés de búsqueda...) está en
variables sueltas fuera de la SDA: DOSMGR instancia 80h octetos que no lo
contienen. Con varias sesiones MS-DOS en Windows sin INT 2Ah (ver §8) el
riesgo de pisarse es real (ya anotado en `docs/WINDOWS.md`).

5D0Bh existe solo en DOS 4.x; MS-DOS 5/6 devuelve error. Hispa-DOS la contesta
(l. 13512): un programa que la use para distinguir 4.x de 5+ se confunde.

#### 2.2.6 MCB, UMB y entorno de los controladores

| Cosa | Hispa-DOS | Estado |
|---|---|---|
| Cadena 'M'/'Z', propietario, tamaño, nombre en +8 | sí (`mem_init` l. 4809-4866) | Hecho |
| Núcleo y sus datos antes del primer MCB | sí | Hecho |
| Bloque de sistema «SD» con submarcos D/F/X/B/L/S (drivers, FILES, FCBS, BUFFERS, CDS, STACKS) | no: cada DEVICE= va en su MCB, propietario 8, con el nombre del fichero (l. 3758-3799) | Distinto (MEM de MS, MEMMAKER y MSD no listan bien los controladores) |
| Puentes de UMB: propietario 8, «SC» | sí (l. 5150-5190) | Hecho |
| Enlace UMB (5803h): el último MCB bajo pasa a 'M'/'Z' | sí (`umb_setlink` l. 5032-5065) | Hecho |
| LoL+63h/66h | 0 | Falta (ver §1) |
| `win_umbhead` (último MCB convencional, para DOSMGR) | sí | Hecho |
| DEVICEHIGH | carga arriba si cabe; si no, abajo (l. 3746-3756) | Hecho (sin /L: ni /S) |
| INSTALLHIGH | se trata como INSTALL | Parcial |

#### 2.2.7 Interfaz de controladores de dispositivo (l. 3800-3990, 10327-10565)

| Aspecto | Hispa-DOS | Estado |
|---|---|---|
| Carga de .SYS y MZ con reubicación | sí | Hecho |
| Varios controladores en un fichero (cadena por +0) | sí | Hecho |
| INIT: +12h línea de órdenes, +16h primera unidad, +0Eh corte, +0Dh unidades, +12h BPB | sí | Hecho |
| INIT: +17h «avisar error en CONFIG.SYS» (DOS 5+) | no se mira | Falta (menor) |
| Carácter: se encadena tras NUL; si se llama CON, pasa a ser la consola | sí | Hecho |
| **Bloque: la cabecera se saca de la cadena** (+0 = FFFFh:FFFFh, l. 3922-3925) | MS-DOS la deja en la cadena | Distinto |
| Bloque: unidades | **máximo 4 en total** (`ext_count`, `cmp bx, 4`, l. 3928-3933); las demás se pierden sin aviso | Distinto |
| Discos propios en la cadena | no hay controlador de disco propio en la cadena (dev_disk está suelto) | Distinto |
| Cadena propia | NUL → CON → AUX → PRN → CLOCK$ → COM1 → LPT1 | Parcial |
| **AUX, PRN, COM1, LPT1, CLOCK$** | **todos `dev_intr_null`**: escribir no imprime nada y dice «hecho»; leer da 0 octetos | **Distinto** |
| COM2-COM4, LPT2, LPT3 | **no existen**: `COPY X LPT2` crea un fichero llamado LPT2 | Falta |
| Handles 3 (stdaux) y 4 (stdprn) | van a NUL (l. 5434-5439) | Distinto |
| Órdenes que el núcleo envía | 00h INIT, 01h media check, 03h/0Ch IOCTL (4402h/4403h), 04h, 05h, 08h | Parcial |
| Órdenes que no envía | 02h construir BPB (monta leyendo el sector 0), 06h/07h estado/vaciar entrada, 09h escribir y verificar, 0Ah/0Bh, 0Dh/0Eh abrir/cerrar (con el bit 0800h), 0Fh, 10h, 13h IOCTL genérico de carácter, 17h/18h unidad lógica, 19h | Falta |
| Peticiones con el formato de DOS 4+ (sector de 32 bits en 1Ah) | sí (l. 10398-10403) | Hecho |
| INT 2Fh 0800h-0803h (DRIVER.SYS, DRIVPARM) | no | Falta |

Qué rompe: impresión desde programas de DOS (lo que use PRN/LPTn por el DOS),
programas de comunicaciones que abren COMn, controladores de CD que esperan
abrir/cerrar, y cualquiera que busque controladores de bloque en la cadena.

#### 2.2.8 INT 2Fh (`int2f` l. 15611-15800)

El núcleo es el manejador base. Contesta solo 1302h, 4A01h, 4A02h, 1000h y 16xxh.

| Función | Hispa-DOS | Estado | Qué rompe |
|---|---|---|---|
| 0500h (mensajes de error crítico) | no | Falta | COMMAND de terceros (menor) |
| 0800h-0803h DRIVER.SYS | no | Falta | DRIVER.SYS, DRIVPARM |
| **1000h SHARE** | contesta AL=FFh: «instalado» (los modos y bloqueos los hace el núcleo) | Parcial | VSHARE/SHARE reales no se instalan; quien llame a 1080h y siguientes no obtiene nada |
| **11xxh redirector** | el núcleo **no llama nunca** a INT 2Fh 11xxh | **Falta** | **MSCDEX, NET de MS, red de WfW (VREDIR) en sesiones DOS, LANtastic, NetWare, SHSUCDX, unidades de red** |
| 1200h-1231h servicios internos del DOS | no | **Falta** | redirectores, MSCDEX, SHARE, 4DOS/NDOS, residentes que abren ficheros desde INT 28h (1216h/1220h), utilidades de RBIL; FreeDOS las implementa casi todas (inthndlr.c l. 2270-3370) |
| 1302h manejador de INT 13h | sí | Hecho | — |
| 1500h-1510h API de MSCDEX | **no la da nadie** (ni el núcleo ni HSPCD) | **Falta** | **juegos e instaladores en CD que preguntan por MSCDEX** (1500h nº de lectores, 150Bh, 1510h audio CD); MSCDEX real no puede funcionar (ver 11xxh) |
| 1600h ¿Windows? | lo contesta Windows | Hecho | — |
| 1605h inicio de Windows | sí: encadena `win_info` (versión 3.0, instancias en `win_inst`), CX intacto, ignora DOSX (bit 0 de DX) | Hecho |
| 1606h fin | sí | Hecho |
| 1607h BX=15h (DOSMGR) | CX=0,1,3,5 sí; 2 y 4 sin respuesta (como 6.22, según `docs/WINDOWS.md`) | Hecho |
| 1608h/1609h | sin respuesta (MS-DOS tampoco hace nada) | Hecho |
| 1680h-1682h | sin respuesta; FreeDOS contesta 1681h/1682h fuera de Windows | Parcial (menor) |
| 1A00h ANSI.SYS | no hay ANSI.SYS en Hispa-DOS | Falta | programas y .BAT con secuencias ESC[ |
| 4300h/4310h XMS | HSPXMS | Hecho (otro apartado) |
| 4800h/4810h DOSKEY | el núcleo tiene su historial en 0Ah; COMMAND no llama a 4810h | Distinto (inocuo) |
| 4A01h/4A02h HMA | sí (l. 15747-15781) | Hecho |
| 4A10h SMARTDRV | lo da la caché si se carga | Hecho |
| 4F00h KEYB / AD80h | KEYB propio usa AD80h | Hecho |
| 5500h COMMAND | no | Falta (menor) |
| AE00h/AE01h órdenes instalables | COMMAND no las emite | Falta | APPEND, DOSKEY de terceros, residentes que añaden órdenes |
| B700h APPEND | no hay APPEND | Falta | menor |

#### 2.2.9 Otras interrupciones

| INT | Hispa-DOS | Estado | Notas |
|---|---|---|---|
| 23h | por omisión termina (4C03h); el núcleo la llama con la pila y la semántica de MS-DOS (IRET repite, RETF con CF=1 termina; l. 13465-13486) | Hecho | — |
| 24h | por omisión «descartar» (AL=3); se llama sobre la pila del programa, AH con zona/permisos, DI código, BP:SI cabecera (l. 4321-4440) | Hecho | SDA+00h (ErrorMode) no se pone a 1 durante la llamada: un residente que mire InDOS-1 puede saltar en mitad de un error crítico |
| 25h/26h | sí, con CX=FFFFh (paquete); ponen InDOS y usan la pila de disco; dejan los indicadores en la pila (RETF) | Hecho | más que 6.22: aceptan la forma corta en particiones >32 MB (6.22 da error); FAT32 rechazado (como 7.1) |
| 28h | se llama al esperar tecla (l. 5819, `l_int28` l. 15900) | Hecho | — |
| 29h | sí | Hecho | — |
| **2Ah** | **el núcleo no la llama nunca**: ni 80h/81h/82h (secciones críticas, fin de llamada) ni 84h (espera de teclado) | **Falta** | redes (LANtastic, NetWare, LAN Manager) en segundo plano, PRINT, residentes multitarea y **varias sesiones MS-DOS en Windows** (DOSMGR usa las secciones críticas para serializar el DOS) |

#### 2.2.10 Diagnóstico y recomendación

1. **VSHARE.386 no carga por diseño** (DS:0004 = 0FFh). Para que cargue hace
   falta que el segmento de datos del núcleo tenga las **posiciones de MS-DOS
   5/6** (LoL en DS:0026h, SDA en DS:0320h con su contenido, DS:0004 = 1), que
   es lo que hace FreeDOS. Antes de nada: observar con QEMU (puntos de
   vigilancia, como se hizo con DOSMGR) qué posiciones lee y escribe VSHARE.
2. **No hay interfaz de redirector** (11xxh, 12xxh, SDA+9Eh/27Eh/282h, CDS
   viva). Sin ella no hay MSCDEX, ni red en DOS ni la red de WfW en sesiones
   DOS. Es la mayor pieza que falta para ser «MS-DOS por dentro».
3. **La CDS es un espejo**: el núcleo debe trabajar **con** la CDS (como
   MS-DOS y FreeDOS), no con `cur_paths`; eso trae SUBST/JOIN y redirectores
   gratis y quita la copia de `cur_paths` de `win_inst`.
4. **LoL +34h..69h a cero**: arreglo pequeño (unidad de arranque, XMS,
   búferes, UMB +63h/+66h) que necesitan MEMMAKER y las utilidades.
5. **Dispositivos de la época**: AUX/PRN/COMn/LPTn reales (INT 14h/17h),
   COM2-4/LPT2-3, CLOCK$ real, controladores de bloque en la cadena y sin el
   tope de 4 unidades, DPB apuntando al controlador de verdad, órdenes
   0Dh/0Eh/02h.
6. **INT 2Ah 80h/81h/82h** en las secciones críticas y al final de cada
   INT 21h, y ErrorMode (SDA+0) durante INT 24h.
7. **API de MSCDEX (1500h-1510h)** en HSPCD, para juegos en CD.
8. FILES= y BUFFERS= de verdad (FILES fijo en 40; 67h no hace nada, ver el
   apartado de INT 21h).

¿Rehacer o arreglar? Los puntos 1-3 tocan la **disposición de los datos del
núcleo** y la forma de resolver rutas: conviene **rehacer el segmento de datos
del núcleo (DOSDATA) desde cero** con el mapa de MS-DOS 5/6 (LoL, SDA completa,
CDS viva, SFT sin campos propios en la zona de SHARE: llevar FAT32-alto, tipo,
unidad y huella a una tabla paralela por índice de SFT) y hacer que el código
use esas estructuras como fuente de verdad. Encima de eso, el redirector y
2Fh 12xxh salen casi directos (FreeDOS es el modelo de qué hace cada
subfunción). Los puntos 4-8 son arreglos sobre el código actual.

## 3. Gestión de la memoria RAM

### 3.1 Medidas en QEMU

Las medidas se hicieron con `tests/run_auditoria_mem_tests.sh`: QEMU con
32 MB, VGA, Intel HD Audio y el disquete de uso (`build/hispados-disquete.img`).
En cada configuración se ejecutan MEM, MEM /C y AUDITA. Hay que tener en
cuenta tres cosas:

- **La memoria convencional total es 639 KB** (654.336 octetos), porque
  SeaBIOS se reserva 1 KB (la EBDA). Con MS-DOS se vería igual.
- **«Mayor programa»** es lo que dice MEM. AUDITA lo ha comprobado:
  coincide con el bloque que le da el DOS a un programa (PSP:02h).
- En **MEM /C**, COMMAND sale con 52 KB. Es su cuerpo, que está arriba del
  todo mientras espera órdenes y se guarda en XMS al ejecutar un programa.
  Por eso «Libre» en MEM /C es unos 50 KB menos que «Mayor programa».

| Caso | Mayor programa | Abajo (además del núcleo y COMMAND) | En memoria superior |
|---|---|---|---|
| limpio (F5, sin nada) | 539.248 (**527 KB**) | SISTEMA 62 KB; COMMAND 50 KB **entero** (sin XMS no se parte) | — |
| xms (HSPXMS + `DOS=HIGH`) | 623.136 (**608 KB**) | SISTEMA 27 KB | — |
| normal (opción del menú) | 573.296 (**560 KB**) | SISTEMA 31 KB, **HSPSND 40 KB**, HSPRATON 3 KB, TECLADO 1 KB | — |
| red (normal + `HSPRED /AUTO`) | 558.544 (**545 KB**) | lo de «normal» + **HSPRED 14 KB** | — |
| juegos (opción del menú) | 564.048 (**551 KB**) | SISTEMA 29 KB, **HSPSND /SB 56 KB** (no cabe arriba) | 68 KB: HSPDPMI 28 KB, HSPRATON, TECLADO; quedan 32 KB libres en trozos |
| umb (normal con HSPEMM NOEMS, `DOS=HIGH,UMB`, DEVICEHIGH y LH) | 621.568 (**607 KB**) | SISTEMA 29 KB | 132 KB: HSPSND 56 KB, HSPRATON, TECLADO; quedan 68 KB libres. **Windows 386 mejorado no arranca así** |

### 3.2 Comparación con MS-DOS 6.22 (referencia)

Las cifras de MS-DOS 6.22 son las de la documentación y las revistas de la
época. No se han medido aquí.

| | MS-DOS 6.22 | Hispa-DOS | Diferencia | Por qué |
|---|---|---|---|---|
| Núcleo abajo, sin HMA | ≈ 45-60 KB | 62 KB | similar | — |
| Núcleo abajo con `DOS=HIGH` | ≈ 16-17 KB (MSDOS en MEM /C), con BUFFERS en la HMA | ≈ 25 KB (+2 KB de HSPXMS) | **≈ 8-10 KB** | BUFFERS, CDS (26 × 58h), pilas, DPB y SFT se quedan abajo; LASTDRIVE fijo en 26 |
| HIMEM / HSPXMS | ≈ 1,1 KB | ≈ 2 KB | 1 KB | tabla de 48 entradas |
| COMMAND residente | ≈ 3 KB + entorno, también **sin** XMS | ≈ 2 KB + entorno **solo con XMS**; 50 KB sin XMS | 0 / **47 KB** | MS-DOS vuelve a leer el resto del disco (COMSPEC); Hispa lo guarda en XMS |
| Ratón | MOUSE.COM ≈ 15-17 KB (CTMOUSE ≈ 3 KB) | 2,8 KB | a favor | — |
| Teclado | KEYB ≈ 6 KB | 1,3 KB | a favor | — |
| CD | ATAPI.SYS ≈ 10 KB + MSCDEX ≈ 25 KB (arriba) | HSPCD pequeño, sin API de MSCDEX | a favor en memoria, en contra en compatibilidad | — |
| Sonido | (los juegos traen el suyo; SB = sin residente) | **40 KB (56 KB con /SB)** | **−40 KB** | 32 KB de búferes de DMA en la memoria convencional |
| Memoria superior con Windows | sí (EMM386 entrega sus UMB a Windows) | **no** | **todo se queda abajo en «Normal»** | falta GEMMIS en HSPEMM |
| EXEC de .EXE | donde haya sitio | **siempre por encima de 1000h** (un LOADFIX permanente) | hasta ≈ 36 KB si hay poca cosa abajo | protección contra «Packed file corrupt» aplicada a todos |

**Conclusiones de las medidas:**

1. Sin residentes, Hispa-DOS se queda a unos 10 KB de MS-DOS (608 frente
   a ≈ 617 KB).
2. **En «Normal» faltan unos 50-60 KB para llegar a 620 KB.** Se pierden
   en tres sitios:
   - HSPSND: 40 KB;
   - no poder usar UMB con Windows: unos 10-20 KB más, lo que hoy está
     abajo;
   - los datos del núcleo que siguen abajo: unos 8-10 KB.
3. **En «Juegos», HSPSND /SB no cabe arriba** (56 KB). Se queda abajo y la
   memoria libre baja a 551 KB. Es menos que en «Normal».
4. La red (HSPRED) quita 14 KB. Se puede subir arriba en «Juegos», pero no
   en «Normal».

### 3.3 Qué podría bajar cada residente

| Residente | Hoy | Meta | Cómo |
|---|---|---|---|
| HSPSND (HD Audio) | 40 KB | **≤ 8 KB** | búferes de DMA en XMS bloqueada (XMS 0Ch da la dirección física; el HD Audio lee por DMA de 32 bits desde cualquier sitio) o en un UMB; abajo, solo el código. En V86 (HSPEMM), páginas físicas por VCPI DE06h o VDS |
| HSPSND /SB | 56 KB | **≤ 20 KB** y en UMB | lo mismo; la emulación de SB necesita además el búfer de 4 KB alineado |
| Núcleo con `DOS=HIGH` | ≈ 25 KB | **≤ 17 KB** | BUFFERS a la HMA (quedan 24 KB libres en ella), CDS según LASTDRIVE (5 unidades: 440 octetos, no 2,3 KB), SFT de FILES en un bloque de sistema que pueda subir a UMB (como MS-DOS con `DOS=UMB`) |
| COMMAND sin XMS | 50 KB | **≈ 3 KB** | partirse también sin XMS: el cuerpo se vuelve a leer de COMSPEC (como MS-DOS) o va a EMS o a disco |
| HSPRED | 14 KB | ≤ 10 KB y en UMB en «Normal» | búferes de recepción fuera de la memoria convencional; necesita M5 |
| HSPDPMI | 28 KB | ≤ 16 KB | tablas (GDT/IDT/páginas) en XMS, solo el conmutador abajo o arriba |
| Lanzador de Ventanas | 2,5 KB | igual | ya sube a UMB si hay |

### 3.4 A20, HMA, mapa E820 y reparto de UMB

- **A20:** HSPXMS la abre por INT 15h 2401h, después por el 8042 y después
  por el puerto 92h, comprobando cada vez. No tiene `/A20CONTROL` ni
  `/MACHINE:` para forzar un método. El núcleo vuelve a abrirla en cada
  INT 21h si está en la HMA, y eso funciona también dentro de las sesiones
  de Windows.
- **HMA:** con `DOS=HIGH` el núcleo pide la HMA entera y usa unos 40 KB
  (4A01h dice que hay 24 KB libres desde FFFF:A010). Los BUFFERS caben en
  ese hueco.
- **E820:** HSPXMS mide con E820h, después con E801h y después con 88h.
  Los huecos los guarda como bloques «de la BIOS» (hasta 16). Está bien
  hecho. INT 15h 88h devuelve 0 KB, como HIMEM.
- **UMB:** HSPEMM busca en C000-DFFF, en B000-B7FF (la VGA en color no lo
  usa) y en E000-EFFF si E820 lo da libre. Admite hasta 8 bloques, con
  `I=`, `X=` y `NOEMS` (que suma el marco de 64 KB). Es más agresivo que
  EMM386, lo que está bien.

  Lo que falta:
  - ROM en sombra (F000);
  - `HIGHSCAN`;
  - **entregar los UMB a Windows**;
  - que la lista de listas diga dónde empiezan (LoL+66h = 0).
- **Reparto de UMB:** DEVICEHIGH y LH ponen la estrategia 40h y, si el
  programa no cabe, lo cargan abajo. No hay `/L:región,tamaño` ni `/S`, ni
  un optimizador que ordene los controladores para que quepan más arriba.
  En «Juegos», HSPSND /SB (56 KB) no cabe en el mayor bloque (24 KB): se
  queda abajo y pierde 56 KB de memoria convencional.
- **MEMMAKER / optimizador:** no hay. Hace falta M10 (OPTIMIZA). Antes
  necesita los campos de UMB de la LoL, `/L:` y `/S`, y saber cuánto ocupa
  cada residente al cargarse y cuánto se queda (MEM /C ya lo sabe).

### 3.5 Detalle de los gestores de memoria

Copia leída: rama `auditoria-dos` (cabeza de `v0.1-nucleo`, 0ac48f9). Solo
lectura de código (las medidas están en 3.1). Referencias:
especificación XMS 3.0, LIM EMS 4.0, VCPI 1.0, DPMI 0.9/1.0, Ralf Brown's
Interrupt List (RBIL), y `hdr/lol.h` de FreeDOS para la lista de listas.

Leyenda: **hecho** = como en MS-DOS 6.22 / la especificación; **parcial** =
está pero le falta algo; **falta**; **distinto** = funciona de otra forma.

#### 3.5.1 HSPXMS.SYS (drivers/hspxms.asm, 1.309 líneas)

| Pieza | Estado | Dónde | Comentario / qué rompe |
|---|---|---|---|
| Instalación INT 2Fh 4300h/4310h | hecho | 86-99 | |
| 4308h (info de HIMEM), 4309h (tabla de handles), 430Ah… | falta | — | MEM.EXE de 6.22 y algunas utilidades no ven los bloques XMS |
| 00h versión | distinto | 162-167 | dice 3.00 / revisión 3.50 «para que el SETUP de Windows lo acepte»; DX=1 (HMA existe) siempre |
| 01h/02h HMA | parcial | 169-184 | no mira DX ni /HMAMIN; no hay 90h («no existe HMA») ni 92h (DX < HMAMIN). Con DOS=HIGH el núcleo la pide entera: correcto |
| 03h-06h A20 global/local | hecho | 186-208 | contador local de 16 bits |
| 07h consultar A20 | hecho | 209-212 | prueba 0000:0500 frente a FFFF:0510 |
| A20: método | hecho | 856-930 | INT 15h 2401h, luego 8042 (D1h/DFh), luego puerto 92h, comprobando cada vez. Sin `/A20CONTROL` ni `/MACHINE:` para forzarlo |
| 08h / 88h memoria libre | hecho | 224-262 | 08h recorta a 64 MB (como pide la especificación) |
| 09h / 89h reservar | hecho | 384-438 | 32 handles fijos (HIMEM: 32 por omisión, `/NUMHANDLES=` hasta 128) |
| 0Ah liberar, 0Ch/0Dh bloquear | hecho | 468-522 | |
| 0Bh mover | parcial | 671-795 | por INT 15h AH=87h: interrupciones cerradas durante cada trozo de 64 KB (en SeaBIOS y en la mayoría de BIOS reales). Solapes: copia hacia atrás en trozos; < 256 octetos de distancia → error A8h (HIMEM lo hace bien) |
| 0Eh / 8Eh información | hecho | 524-552 | |
| 0Fh / 8Fh cambiar tamaño | hecho | 607-668 | se muda con contenido si no cabe |
| 10h-12h UMB | distinto | 141, 214-220 | 10h → B1h; 11h y 12h → 80h. Correcto si no hay HSPEMM; HSPEMM engancha el punto de entrada y las da (hspemm.asm:307-314, 1540-1558) |
| Medida: E820h → E801h → 88h | hecho | 976-1025, 1134-1300 | trozos por encima de 1 MB y bajo 4 GB, huecos como bloques «de la BIOS» (hasta 16). Bien pensado |
| INT 15h AH=88h → 0 KB | hecho | 73-84 | como HIMEM. **No** engancha E801h ni E820h: un programa que mida así cree que tiene toda la memoria (HIMEM 6.22 tampoco las engancha; las de Windows 9x sí) |
| Base fija 1088 KB (HBASE) | hecho | 26 | |
| Opciones de la línea DEVICE= | falta | — | ninguna |
| Tamaño residente | — | `resident_end` 971 | ~2 KB (tabla de 48 entradas) — similar a HIMEM 6.22 (~1,1 KB en baja con DOS=HIGH) |

**Veredicto HSPXMS: ARREGLAR, no rehacer.** Lo que falta es acotado:
copia propia (modo irreal o protegido de 32 bits con `STI` entre trozos de
4-16 KB), opciones `/NUMHANDLES` `/A20CONTROL` `/HMAMIN`, 4309h, 90h/92h.
Opcional a medio plazo: fundir HSPXMS y HSPEMM en un solo gestor (como
JEMMEX de FreeDOS/Japheth) para que la copia y el A20 los lleve uno solo.

#### 3.5.2 HSPEMM.SYS (drivers/hspemm.asm, 4.719 líneas)

##### 3.5.2.1 EMS 4.0 (INT 67h, `ems_table` 3341-3344)

| Función | Estado | Comentario |
|---|---|---|
| 40h-48h (estado, marco, páginas, reservar, mapear, liberar, versión 4.0, guardar/restaurar) | hecho | 46h devuelve 40h |
| 49h, 4Ah | falta (84h) | obsoletas de EMS 3.0 (reservadas en 4.0): sin efecto real |
| 4Bh-4Dh | hecho | |
| 4Eh 00-03 mapa completo | hecho | |
| 4Fh 00-02 mapa parcial | hecho | |
| 50h 00/01 mapear varias | hecho | |
| 51h cambiar tamaño | hecho | |
| 52h atributos | hecho | solo handles volátiles (91h si piden no volátil): igual que EMM386 |
| 53h, 54h nombres/directorio | hecho | 64 handles (EMM386: 64 por omisión, `H=` hasta 255) |
| **55h, 56h** mapear y saltar / llamar | **falta (84h)** | pocos programas (overlays de algún compilador, DESQview). Bajo |
| 57h mover/intercambiar | hecho | 4151 |
| 58h páginas físicas | parcial | solo las 4 del marco; EMM386 añade las de memoria convencional mapeables (no las usa casi nadie salvo DESQview) |
| 59h hardware | hecho | 0 juegos de registros alternativos |
| 5Ah reservar estándar/bruto | hecho | páginas de 16 KB en los dos casos |
| 5Bh juegos alternativos | parcial | solo el 0, como EMM386 sin `ALTBOOST` |
| 5Ch preparar reinicio | hecho (nada) | |
| 5Dh funciones del SO | hecho | |
| Marco de página | hecho | 64 KB elegidos en el mayor hueco; `FRAME=`; sin `Pnnnn=` ni marcos partidos |
| Reserva de páginas | **distinto** | **fija al arrancar**: la mitad de la XMS libre, como mucho 32 MB (690-716). EMM386 6.x: dinámica (`MIN=`), lo que no se usa sigue siendo XMS |
| `NOEMS` (EMMQXXX0) | hecho | |
| `RAM`, `I=`, `X=`, `NOUMB` | hecho | `I=B000-B7FF` y E000-EFFF libres en E820 por omisión: más agresivo que EMM386 |
| `HIGHSCAN`, `WIN=`, `NOHI`, `ROM=` (sombra), `D=` (búfer DMA), `L=`, `ALTBOOST`, `NOVCPI`, `AUTO`/`ON`/`OFF` | falta | |

##### 3.5.2.2 VCPI 1.0

| Función | Estado | Dónde |
|---|---|---|
| DE00h-DE0Ch desde V86 | hecho | `vcpi_table` 4298 |
| Entrada de modo protegido (DE03h, DE04h, DE05h, DE0Ch) | hecho | 4450-4475 |
| Páginas VCPI | parcial | salen del mismo depósito fijo que EMS |

Juegos con DOS/4GW, DOS32A, PMODE/W, CWSDPMI (como cliente VCPI) y Strike
Commander/Origin (VCPI propio): deberían ir; docs/HSPEMM.md cuenta Doom y
Duke 3D probados.

##### 3.5.2.3 Monitor V86

| Pieza | Estado | Comentario |
|---|---|---|
| Paso a V86 con paginación, IOPL 3 | hecho | 1847. Con IOPL 3 las `INT n` van directas al monitor; `CLI/STI/PUSHF` no se atrapan (como EMM386) |
| Emular A20 (8042 D1h/DFh/DDh, puerto 92h) | hecho | 2545-2555 |
| DMA 8237: traducir direcciones de UMB/marco | parcial | 2593-2720: traduce, pero no hay búfer de rebote (EMM386 `D=`) si el bloque cruza páginas físicas no seguidas |
| **VDS (INT 4Bh 8102h-810Ch, bit 5 de 40:7Bh)** | **falta** | SCSI/ASPI, tarjetas bus-master, SMARTDRV `/DOUBLE_BUFFER` |
| INT 15h AH=87h emulado | hecho | 166-180; lo usan HSPXMS y HSPUSB para MMIO |
| INT 15h AH=89h, LOADALL, `MOV CR0` de un programa | distinto | el programa se termina con un aviso (571). EMM386 hace lo mismo («violación de privilegio») |
| Modo irreal (Ultima VII «Voodoo», algunos demos) | falta (imposible en V86) | como con EMM386: esos juegos piden arrancar sin EMM. En Hispa-DOS van en «Normal» |
| HispaBIOS (UEFI) | falta | se niega a instalarse (630-645) |
| SATA (AHCI) de HSPCD en V86 | falta | HSPCD usa modo irreal; podría usar el truco de 87h de HSPUSB |

##### 3.5.2.4 Memoria superior (UMB)

| Pieza | Estado | Comentario |
|---|---|---|
| Búsqueda C000-DFFF, B000-B7FF (color), E000-EFFF según E820 | hecho | |
| Hasta 8 bloques (`NUMB`) | parcial | suficiente casi siempre |
| XMS 10h/11h/12h (enganche del punto de entrada) | hecho | 307-420; mejor ajuste |
| ROM en sombra / F000 libre | falta | |

##### 3.5.2.5 Windows en 386 mejorado (INT 2Fh 1605h)

| Pieza | Estado | Dónde | Comentario |
|---|---|---|---|
| 1605h modo estándar (DX bit 0) | hecho | 189-191 | no hace nada: DOSX usa VCPI |
| 1605h: rutina de apagar/encender V86 en DS:SI | hecho | 196-249 | es la interfaz «sin importación» de EMM386 4.x |
| **Importación global de EMM (GEMMIS / EMM_Import, IOCTL de lectura 02h sobre EMMXXXX0 y la cadena de instancias con versión 3)** | **falta** | 202-230 | sin ella, Windows no puede quedarse con los UMB ni el EMS: HSPEMM se niega (CX=1) si hay algo entregado |
| Renombrar a EMMQXXX0 mientras corre Windows | distinto | 212-213, 186-189 | truco para que Windows no pida la importación |
| IOCTL del dispositivo (orden 3, la que usan EMM386.EXE ON/OFF, MEMMAKER y Windows) | falta | 128-147 | solo atiende INIT, 4, 8 y 9 |
| El depósito EMS fijo durante Windows | distinto | 714-725 | sigue cogido: Windows ve menos XMS |

**Veredicto HSPEMM: REHACER la parte de memoria (depósito y relación con
Windows) sobre el monitor actual, que se puede conservar.** El monitor V86
(excepciones, puertos, VCPI, 87h, MMIO de HSPUSB/HD Audio, SB emulada) es
trabajo bueno y probado. Pero el diseño de la memoria es de «foto fija»:
depósito reservado al arrancar, tablas de páginas propias sin formato
exportable, y Windows tratado como algo que hay que esquivar. Para
`DOS=HIGH,UMB` + Windows 386 mejorado hace falta:

1. Depósito dinámico: EMS y VCPI piden páginas a XMS cuando las necesitan
   (o un gestor único XMS+EMM, estilo JEMMEX).
2. La importación global (GEMMIS 1.11): IOCTL 02h de EMMXXXX0 que devuelve
   la estructura con los mapeos de UMB y las páginas EMS de cada handle, y
   la cadena de 1605h con la versión 3 de Win386_Startup_Info. Referencia
   abierta: el código de Jemm386/JemmEx (Japheth, FreeDOS), que la
   implementa.
3. VDS (INT 4Bh) y búfer de DMA (`D=`).
4. IOCTL de control (ON/OFF/AUTO) para un `EMM` de órdenes y para el futuro
   MEMMAKER.

Esfuerzo estimado: 3-5 semanas de trabajo concentrado (la importación GEMMIS
es la parte delicada: probarla con WfW 3.11 en QEMU y en un equipo real).

#### 3.5.3 HSPDPMI.COM (drivers/hspdpmi.asm, 6.182 líneas)

Servidor DPMI 0.9 residente. En modo real conmuta «en crudo» por CR0, sin
paginación ni memoria virtual; con HSPEMM se hace cliente VCPI. Tabla
`svc_tab` 3828-3843 (38 servicios).

| Grupo | Hay | Falta / comentario |
|---|---|---|
| 0000h-000Dh descriptores | 0000-0003, 0006-000D | 0004/0005 (no documentadas de 0.9), 000Eh/000Fh (1.0) |
| 0100h-0102h memoria DOS | todas | |
| 0200h-0205h vectores | todas | |
| 0300h-0306h traducción y callbacks | todas | 16 callbacks |
| 0400h versión | sí | 0401h (1.0) falta |
| 0500h-0503h memoria | todas | 0504h-050Bh (1.0) faltan |
| 0600h-0604h bloqueo | sí (sin efecto: no hay paginación) | correcto sin memoria virtual |
| 0700h/0701h | faltan | (0.9 las marca obsoletas/reservadas) |
| 0702h/0703h | sí (sin efecto) | |
| 0800h/0801h | sí | marco lineal VESA de Ventanas |
| 0900h-0902h | sí | |
| 0A00h API del fabricante | falta (8001h) | correcto: los clientes lo toleran |
| **0B00h-0B03h puntos de parada** | **faltan** | son de 0.9: Turbo Debugger/TD32, WD de Watcom con DOS/4GW. Bajo |
| 0E00h/0E01h coprocesador | faltan | 1.0 |
| INT 2Fh 1687h / 1686h | sí | 341, 2259 |
| Clientes de 16 y 32 bits, anidados | sí | |
| Convivencia: DOS4GW, DOS32A, CWSDPMI | por diseño sí | cogen el servidor que haya (1687h); docs dicen Doom probado |
| INT 2Fh 1605h (Windows) | falta | si Windows arranca con un cliente DPMI activo, nadie le avisa. Con HSPDPMI cargado sin clientes no molesta (Windows da su propio DPMI) |
| `cpu 586` en la cabecera | ojo | revisar que no haya instrucciones de Pentium sin comprobar en 386/486 |

**Veredicto HSPDPMI: ARREGLAR.** Para DOS basta; añadir 0B00h-0B03h,
contestar a 1605h (negarse si hay clientes) y probar en 386/486 reales.

#### 3.5.4 Núcleo: asignación de memoria, HMA y carga en alto

| Pieza | Estado | Dónde | Comentario |
|---|---|---|---|
| MCB 'M'/'Z', dueño, nombre (DOS 4+) | hecho | 4808-4860 | |
| 48h/49h/4Ah | hecho | 13579-13610, 4868-5016, 5259-5346 | 4Ah se queda con el hueco aunque no llegue, como MS-DOS. 4Ah cambia el dueño al proceso actual (MS-DOS no lo hace siempre: revisar con programas que redimensionan bloques ajenos) |
| 5800h/5801h estrategia 00-02, 40h-42h, 80h-82h | hecho | 11979-12020 | |
| 5802h/5803h enlace UMB | hecho | 5031-5060 | puente 'SC' (dueño 8) como MS-DOS, aunque cogiendo 1 párrafo del último bloque libre en vez de 9FFFh fijo |
| 58h con AL > 3 | distinto | 11990 | vuelve sin error (MS-DOS: error 1) |
| LoL+63h (enlace UMB), +66h (primer UMB / FFFFh), +68h | **falta** | 16110-16130 | quedan a 0. **0 en +66h se lee como «la memoria superior empieza en 0000h»**: utilidades que recorren los UMB desde ahí (MEM de terceros, Manifest, MEMMAKER, SYSINFO) se lían |
| LoL+3Fh/41h BUFFERS, +43h arranque, +44h 386, +45h KB extendida | falta | ídem | (la parte de estructuras la cubre otra sección) |
| Variables de Windows: último MCB convencional | hecho | 16196, 5130 | `win_umbhead` |
| DOS=HIGH | parcial | 1282-1470 | sube código (.text) y HRES. Abajo quedan pilas del núcleo (2,3 KB), SFT, CDS (26×88 = 2,3 KB), DPB, búferes de sector, SDA. MS-DOS sube además BUFFERS a la HMA |
| INT 2Fh 4A01h/4A02h | hecho | 15643-15790 | lo libre de la HMA para otros |
| A20 abierta en cada entrada (a20_gate) | hecho | 15805-15830 | |
| DOS=UMB | hecho | 5065-5193 | se piden todos los UMB a XMS 10h (hasta 8) |
| DEVICEHIGH | parcial | 3690-3760 | estrategia 40h; si no cabe (tamaño del fichero + 2 párrafos) o falla, abajo. **Sin `/L:` ni `SIZE=`** |
| Controladores .EXE (MZ) en DEVICE= | hecho | ~3812 | |
| LH / LOADHIGH | parcial | command.asm 4397-4430, 7433 | estrategia 40h durante toda la ejecución; error 8 → abajo. **Sin `/L:` ni `/S`** |
| MEM /C /F /D /M /P | hecho | command.asm 2461- | interna del intérprete. Falta `/X`/«tabla de XMS» (4309h) y el resumen de EMS de MEM 6.22 |
| MEMMAKER | **falta** | — | |
| LOADFIX | hecho | utils/loadfix.asm | |

#### 3.5.5 Qué programas sufren cada falta

| Falta | Rompe o empeora |
|---|---|
| GEMMIS en HSPEMM | Windows 3.1/WfW 3.11 en 386 mejorado con `DOS=UMB`/`DEVICEHIGH`/`LH` o con EMS: no arranca. Obliga a elegir entre memoria convencional y Windows |
| Depósito EMS fijo | Windows (menos XMS), SMARTDRV grandes, juegos XMS (con 8 MB de RAM, solo ~3,5 MB de XMS) |
| Copia por INT 15h 87h | SMARTDRV/cachés: lentitud y pérdidas de IRQ (sonido por DMA, serie a 115200, ratón serie) |
| VDS | ASPI/SCSI, tarjetas de red bus-master, SMARTDRV /DOUBLE_BUFFER bajo HSPEMM |
| LoL+63h/+66h | MEM/Manifest/MEMMAKER/QEMM Optimize/SYSINFO de Norton: no ven la memoria superior o la recorren mal |
| Sin `/L:` `/S` ni MEMMAKER | no se puede afinar a mano el reparto de UMB como en 6.22 |
| BUFFERS abajo | 20 búferes × ~530 B ≈ 10 KB de convencional que en 6.22 van a la HMA |
| Sin 4309h | MEM.EXE de 6.22 / SYSINFO no listan bloques XMS |
| Sin 55h/56h EMS | algún gestor de overlays/DESQview |
| Sin 0B00h-0B03h DPMI | depuradores de modo protegido |
| Modo irreal bajo HSPEMM | Ultima VII, Ultima Underworld (en parte), algunos demos: solo en «Normal» (igual que con EMM386) |

#### 3.5.6 Qué rehacer y qué arreglar

| Pieza | Decisión | Por qué |
|---|---|---|
| HSPXMS | arreglar | completo y sencillo; falta copia propia rápida, opciones, 4309h |
| HSPEMM: monitor V86 | conservar | sólido, probado, mucho trabajo de periféricos encima (SB, HD Audio, USB) |
| HSPEMM: memoria (depósito, UMB, relación con Windows) | **rehacer** | el diseño fijo impide GEMMIS y la memoria dinámica; añadir VDS e IOCTL. Valorar fundir HSPXMS+HSPEMM en un gestor único |
| HSPDPMI | arreglar | 0.9 casi completo |
| Núcleo: MCB, 58h, UMB | arreglar | rellenar LoL+3Fh-+68h; error en 58h AL>3 |
| Núcleo: DOS=HIGH | ampliar | BUFFERS (y quizá CDS/SFT extra) a la HMA con búfer de rebote para DMA |
| DEVICEHIGH/LH | ampliar | `/L:r1[,min];r2 /S` como 6.22 (necesario para un MEMMAKER) |
| MEMMAKER | hacer nuevo | depende de lo anterior: medir cada residente (tamaño de carga y residente), probar permutaciones en regiones, escribir CONFIG/AUTOEXEC con `/L:` |

## 4. Metas

Cada meta tiene cómo se comprueba, el esfuerzo estimado y si conviene
rehacer o arreglar. El esfuerzo está en semanas de trabajo concentrado, con
sesiones de Claude y las pruebas automáticas de siempre. Las metas están
ordenadas por lo que más rompe hoy.

### M0. Arreglos rápidos que rompen hoy (inmediata)

| Arreglo | Dónde | Por qué es urgente |
|---|---|---|
| 0Dh solo vacía búferes: no vuelve a recorrer los discos ni manda a la raíz las carpetas actuales | `fn_0d`, l. 11033 | Lo llaman los SETUP (Windows, Office), SMARTDRV y Norton. Es sospechoso de los .WIN de WfW |
| 6300h devuelve DS:SI a `dbcs_tbl` (ya existe para 6507h) | `fntable` | KRNL386/USER de Windows, compiladores de Microsoft |
| 1Bh/1Ch con DS:BX al octeto de medio, AL, CX y DX | `fntable` | CHKDSK de terceros, Turbo Pascal 3, instaladores |
| 3302h (leer y poner BREAK a la vez) | l. 11789 | DOS/4GW, DOS32A y residentes |
| 6900h/6901h (número de serie; 440Dh 66h ya está) | `fntable` | LABEL/VOL de terceros, protecciones |
| LoL +34h...+69h rellenos: BUFFERS, arranque (+43h), 386 (+44h), KB de XMS (+45h), enlace UMB (+63h), primer UMB (+66h, FFFFh si no hay); +12h apuntando a un registro de búferes válido; −0Ch...−04h sin texto encima | tabla `lol`, l. 16076 | MEMMAKER, MSD, MEM de terceros, Norton SI, ¿SETUP de Windows? |
| CDS +4Fh = 2 (hoy el 2 va a +51h) | `cds_update`, l. 6809 | 4DOS, gestores de ficheros, TRUENAME de terceros |
| `fn_unsup`: AX = 0001h con CF=1 en las funciones que deben dar error; AL=0 sin CF en las nulas de CP/M (18h, 1Dh, 1Eh, 20h, 61h) | l. 10897 | programas que miran AX tras CF |
| 30h: OEM FFh (y BH=10h con AL=1 si está en la HMA), como 3306h | l. 11763 | instaladores que piden «MS-DOS de Microsoft» |
| 58h con AL > 3 → error 1 | l. 11990 | — |
| INT 21h 5D0Ah (poner error extendido) | `fn_5d` | KRNL386, PRINT, residentes bien hechos |

- **Cómo se comprueba:** AUDITA.COM en la suite, con las respuestas
  esperadas: LoL+43h = 1, LoL+66h = FFFFh o el segmento del puente, CDS+4Fh
  = 2, 6300h con CF=0... Además una prueba de 0Dh: `CD C:\X`, se llama a
  0Dh y `CD` tiene que seguir dando `C:\X`.
- **Esfuerzo:** 2-3 días. **Arreglar.**

### M1. Windows 3.11 y Windows para Trabajo en Grupo 3.11, completos (prioridad 1)

Meta: con el CD de WfW 3.11 en español, el **SETUP rápido**:

- aplica los cambios a CONFIG.SYS y AUTOEXEC.BAT, sin dejar .WIN;
- arranca en **386 mejorado sin ningún aviso**, con `device=vshare.386`
  activo;
- da ratón en Windows y en las sesiones MS-DOS en ventana;
- deja abrir **tres sesiones MS-DOS a la vez** que copian ficheros sin
  estropear nada;
- da red de Trabajo en Grupo entre dos QEMU (compartir una carpeta);
- y todo funciona también con `DOS=HIGH,UMB` y los controladores en alto
  (depende de M5).

- **Cómo se comprueba:** una prueba nueva, `tests/run_wfw_tests.sh`, sobre
  una **copia** del disco del usuario. No se distribuye: la prueba solo
  corre si el disco está en la máquina. Comprueba:
  - que no hay CONFIG.WIN ni AUTOEXEC.WIN tras el SETUP;
  - que no sale el aviso de VSHARE;
  - el ratón, con eventos por el monitor de QEMU;
  - tres sesiones con un .BAT que copia ficheros, y que después las sumas
    de control son correctas;
  - la red, con dos QEMU en un `-netdev socket`.
- **Depende de:** M0 (0Dh y LoL+43h, sospechosos del .WIN), M3 (VSHARE), M7
  (INT 2Ah, varias sesiones), M4 (la red de WfW en las sesiones DOS usa el
  redirector) y M5 (Windows con UMB).
- **Primer paso, de 1 día:** con `make TRACE=1`, ver qué INT 21h/2Fh llama
  el SETUP de WfW justo antes de escribir CONFIG.WIN. Así se sabe cuál de
  los sospechosos es el culpable.
- **Esfuerzo:** es la suma de las metas de las que depende, más 1-2 semanas
  de pruebas.

### M2. ≥ 620 KB de memoria convencional libre en «Normal», con Windows (prioridad 1)

Meta: en «Normal», con CD, USB, ratón, teclado y sonido, MEM da **≥ 620 KB
(634.880 octetos) del mayor programa**, y Windows arranca en 386 mejorado
en esa misma configuración. Metas intermedias:

- «Juegos»: ≥ 615 KB, con la SB emulada y DPMI;
- con red: ≥ 610 KB;
- sin CONFIG.SYS: ≥ 575 KB.

- **Cómo se comprueba:** `tests/run_auditoria_mem_tests.sh` con umbrales
  (hoy solo apunta las cifras), más el arranque de Windows en la
  configuración «Normal» nueva (prueba de M1).
- **Pasos, con lo que gana cada uno (estimado):**
  1. Búferes de HSPSND fuera de la memoria convencional: +32 KB
     (560 → ≈ 592 KB).
  2. UMB compatibles con Windows (M5), con «Normal» en
     `DOS=HIGH,UMB` y todo arriba: +15-20 KB (→ ≈ 610 KB).
  3. BUFFERS a la HMA y CDS según LASTDRIVE: +8-10 KB (→ ≈ 620 KB).
  4. COMMAND partido también sin XMS: +47 KB en el arranque limpio.
  5. EXEC sin el relleno hasta 1000h salvo con EXEPACK: lo que haga falta
     en máquinas con poco abajo.
- **Esfuerzo:**
  - pasos 1, 3, 4 y 5: 2-3 semanas;
  - paso 2: dentro de M5.

  **Arreglar** (HSPSND, núcleo, COMMAND).

### M3. Datos del núcleo idénticos a MS-DOS 6.22 (prioridad 1, REHACER)

Meta: **un segmento de datos del DOS (DOSDATA) con el mapa de MS-DOS
5/6**, como hace FreeDOS:

- DS:0004 = 1 (formato SDA de DOS 4-6), sin el 0FFh que hoy impide VSHARE;
- la LoL en DS:0026h, completa (de −0Ch a +6Fh);
- la **SDA en DS:0320h con su contenido real**: ErrorMode, InDOS, error
  crítico, AX de la llamada, número de máquina, peticiones a
  controladores, los dos búferes de nombre (+9Eh/+11Eh), SDB, entrada de
  directorio, CDS temporal, SFT y CDS actuales (+27Eh/+282h) y apertura
  extendida. Su tamaño en 5D06h debe ser como el de 6.x;
- **todo el estado de una llamada dentro de la SDA**, de modo que guardarla
  y reponerla (DOSMGR, conmutadores de tareas, residentes) baste de
  verdad;
- **una CDS viva**: el núcleo resuelve las rutas con ella y no con
  `cur_paths`. Así funcionan SUBST/JOIN, se ve el bit de red 8000h y se
  quita una copia de `win_inst`;
- **una SFT sin campos propios** en la zona de SHARE ni en 2Fh/37h: el
  tipo, la unidad, las banderas, la parte alta del clúster FAT32 y la
  huella pasan a una tabla paralela por índice de SFT, y una entrada está
  libre cuando sus referencias valen 0, como en MS-DOS;
- un **DPB que apunte al controlador de verdad**, con discos propios en la
  cadena de controladores (los de INT 13h, como el IO.SYS de MS-DOS).

- **Por qué rehacer y no arreglar:**
  - hoy las estructuras son **espejos** que el núcleo rellena y no lee: la
    CDS se borra y se rehace en cada cambio, y la SDA no tiene el estado;
  - el estado real está en variables sueltas por todo `kernel.asm`;
  - arreglarlo campo a campo deja dos fuentes de verdad, y cada redirector
    o VxD nuevo destapará otra diferencia;
  - es la base de M1, M4 y M7.

  Se rehace **la capa de datos y la resolución de rutas** (lo que va entre
  INT 21h y la FAT). La FAT, el ISO 9660, la consola, EXEC y los MCB se
  conservan adaptados.
- **Cómo se comprueba:**
  - AUDITA.COM compara posición a posición con una tabla esperada (la de
    RBIL y FreeDOS);
  - VSHARE.386 carga (M1);
  - SUBST y JOIN propios, sencillos, funcionan escribiendo en la CDS;
  - las pruebas de siempre (`run_tests.sh`, `run_fs_tests.sh`,
    `run_fat32_tests.sh`, `run_share_tests.sh`) siguen bien.
- **Esfuerzo:** 3-5 semanas.

### M4. Redirector y API de MSCDEX (prioridad 2)

Meta:

- el núcleo llama a **INT 2Fh 11xxh** para las unidades marcadas de red en
  la CDS (como MS-DOS) y da los **servicios internos 1200h-1226h**
  (FreeDOS los implementa casi todos);
- **5Eh/5Fh** (nombre de máquina, lista de redirecciones, 5F07h/5F08h);
- **HSPCD da la API de MSCDEX** (2F 1500h-1510h): número de lectores,
  150Bh, lectura de sectores y audio de CD.

- **Cómo se comprueba:**
  - SHSUCDX (libre, de FreeDOS) sobre HSPCD;
  - los juegos e instaladores en CD que preguntan por MSCDEX;
  - un redirector libre de prueba (por ejemplo, la unidad de red de
    EtherDFS) da una unidad que se puede usar con DIR, COPY y EDIT;
  - una prueba propia con un redirector mínimo en `tests/progs/`.
- **Esfuerzo:** 3-4 semanas, después de M3. **Hacer nuevo** (no existe).

### M5. HSPEMM 2: EMS 4.0, VCPI y UMB que convivan con Windows 386 mejorado (prioridad 1)

Meta: con `DEVICE=HSPEMM.SYS` (con EMS o NOEMS), `DOS=HIGH,UMB` y todo en
alto:

- **Windows 3.11/WfW arranca en 386 mejorado** y se queda con los UMB y
  las páginas EMS (importación global, GEMMIS);
- la memoria EMS/VCPI **se pide a XMS cuando hace falta**, no la mitad de
  golpe al arrancar;
- hay **VDS** (INT 4Bh) y búfer de DMA;
- hay IOCTL del dispositivo (ON/OFF/AUTO, la que usan MEMMAKER y Windows).

- **Cómo se comprueba:**
  - M1 con UMB;
  - `run_emm_tests.sh` y `run_memjuegos_tests.sh` siguen bien (Doom,
    Duke 3D);
  - una prueba de VDS (`tests/progs/`);
  - con 8 MB de RAM, la XMS libre con HSPEMM cargado y sin EMS en uso es
    casi toda la que había.
- **Por qué rehacer la parte de memoria:** el diseño de «foto fija»
  (depósito reservado al arrancar, tablas propias sin formato exportable,
  Windows tratado como algo que hay que esquivar) no admite GEMMIS.
  **El monitor V86** (excepciones, puertos, VCPI, INT 15h 87h, MMIO de
  HSPUSB y HD Audio, SB emulada) **se conserva**.

  Vale la pena estudiar **juntar HSPXMS y HSPEMM en un solo gestor**
  (como JemmEx, de código abierto, que además sirve de referencia para
  GEMMIS).
- **Esfuerzo:** 3-5 semanas (lo delicado es GEMMIS: probarlo con WfW 3.11
  en QEMU y en un equipo real).

### M6. HSPXMS completo (prioridad 2, arreglar)

Meta:

- copia propia (modo irreal o protegido de 32 bits, con STI entre trozos
  de 4-16 KB) en lugar de INT 15h 87h;
- opciones `/NUMHANDLES=`, `/HMAMIN=` y `/A20CONTROL`;
- 4309h (tabla de handles) y los errores 90h/92h.

- **Cómo se comprueba:**
  - `run_xms_tests.sh`, ampliado;
  - medir los MB/s de 0Bh;
  - el sonido por DMA no da saltos mientras SMARTDRV trabaja.
- **Esfuerzo:** 1 semana (menos si se junta con HSPEMM en M5).

### M7. Secciones críticas, ErrorMode y errores extendidos (prioridad 2)

Meta:

- INT 2Ah 80h/81h/82h alrededor de las zonas críticas y al final de cada
  INT 21h, y 84h al esperar el teclado;
- **ErrorMode (SDA+0) = 1 durante INT 24h**;
- 59h con **clase, acción y lugar como 6.22** (tabla de RBIL por código);
- INT 24h con la zona correcta (FAT, directorio, datos) y con los
  dispositivos de carácter;
- «Fallar» con el código 53h.

- **Cómo se comprueba:**
  - un residente de prueba cuenta las INT 2Ah;
  - una tabla de 59h por código de error;
  - tres sesiones MS-DOS de Windows copiando a la vez (M1).
- **Esfuerzo:** 1-2 semanas (mejor dentro de M3). **Arreglar.**

### M8. Ficheros abiertos: FILES, BUFFERS y handles (prioridad 2)

Meta:

- `FILES=` crea las entradas de SFT pedidas (hasta 255);
- `BUFFERS=` es real (y va a la HMA con `DOS=HIGH`);
- **67h amplía la JFT** (PSP:32h/34h, hasta 65.535);
- la herencia respeta el bit «no heredar»;
- 6Ch respeta BH;
- 4406h da «no listo» al final de un fichero;
- 4401h pone el **modo crudo** en CON.

- **Cómo se comprueba:** `tests/progs/` con un programa que abre 100
  ficheros tras 67h; Borland C++ 3.1 o OpenWatcom compilan un proyecto
  grande; un programa en C con `setmode(0, O_BINARY)` lee teclas de una en
  una.
- **Esfuerzo:** 1-2 semanas, dentro de M3 o después.

### M9. Dispositivos e IOCTL (prioridad 3)

Meta:

- **PRN/LPT1-3** sobre INT 17h, **AUX/COM1-4** sobre INT 14h y **CLOCK$**
  real;
- 03h/04h/05h;
- controladores de bloque que se quedan en la cadena y sin el tope de 4
  unidades;
- se envían las órdenes 02h, 0Dh/0Eh, 06h/07h y 09h-0Bh;
- IOCTL 4404h/4405h, 440Ah-440Ch, 440Eh/440Fh y la de pistas de 440Dh
  (41h/61h/42h/62h/47h/67h/68h);
- el bit 14 en 4400h;
- un ANSI.SYS propio (2F 1A00h).

- **Cómo se comprueba:**
  - `COPY F PRN` sale por el puerto paralelo de QEMU (`-parallel file:`);
  - `COPY F COM2` sale por `-serial`;
  - DISKCOPY y FORMAT de FreeDOS funcionan;
  - una prueba de 440Dh por pistas.
- **Esfuerzo:** 2-3 semanas. **Arreglar.**

### M10. OPTIMIZA, el MEMMAKER de Hispa-DOS (prioridad 2)

Meta:

- `DEVICEHIGH /L:r1[,min][;r2...] /S` y `LH /L: /S` como 6.22;
- un bloque de sistema «SD» con submarcos (D, F, X, B, L, S) para que MEM
  de terceros vea los controladores;
- **OPTIMIZA**: mide lo que ocupa cada residente al cargarse y lo que se
  queda, prueba combinaciones de regiones, escribe CONFIG.SYS y
  AUTOEXEC.BAT con `/L:`, reinicia y comprueba. Guarda las copias .ANT y
  pone «Deshacer», como INSTALAR.

- **Cómo se comprueba:** en QEMU, OPTIMIZA sobre «Juegos» deja ≥ 615 KB y
  todo lo que cabe en UMB; F5 y «Deshacer» devuelven lo de antes.
- **Esfuerzo:** 2 semanas, después de M0 (LoL) y de M5 (para que sirva
  también en «Normal»). **Hacer nuevo.**

### M11. Batería de programas reales de la época (continua)

Meta: una lista fija de programas que tienen que funcionar. Los libres van
en pruebas automáticas. Los comerciales los aporta cada usuario y se
prueban a mano en la lista de comprobación de cada versión.

| Grupo | Programas |
|---|---|
| Libres (automáticas) | FreeDOS: SHSUCDX, CTMOUSE, FDAPM, MEM, DEBUG, EDIT, FORMAT, DISKCOPY, XCOPY; DJGPP (GCC, BASH); OpenWatcom (DOS4GW/DOS32A); 4DOS; Kermit; EtherDFS; Arachne; Doom shareware |
| Windows | Windows 3.1, Windows 3.11 y WfW 3.11 (SETUP rápido, 386 mejorado, red); SMARTDRV; Word 6 y Excel 5 dentro de Windows |
| Utilidades | Norton Utilities 8 (NDD, SI, NCD, DISKEDIT), PC Tools, QEMM 8 + Optimize, Stacker/DRVSPACE (lectura), PKZIP/ARJ |
| Programación | Turbo Pascal 7, Borland C++ 3.1, QBasic/QuickBASIC 4.5, MASM 6 |
| Oficina | WordPerfect 5.1, Lotus 1-2-3, dBase IV / Clipper con 60 ficheros |
| Juegos | Doom, Duke 3D, Wing Commander, Ultima VII (en «Normal»), Monkey Island, X-COM, Commander Keen, juegos en CD con MSCDEX |
| Redes | Microsoft Network Client 3.0, NetWare (VLM), LANtastic |

- **Cómo se comprueba:** `docs/COMPATIBILIDAD.md` (nuevo), con una tabla
  de programa, versión de Hispa-DOS, funciona o no, y la meta que lo
  arregla. Primer objetivo: el 90 % del grupo libre y Windows completo.
- **Esfuerzo:** continuo, con un día de prueba por versión.

### M12. Programas de Windows desde Hispa Ventanas

El usuario quiso instalar Word para Windows 3.x (SETUP.EXE, de 16 bits,
formato NE) desde Hispa Ventanas de 386. Dice que «la pantalla se pone
0,2 s de color negro y vuelve al escritorio sin error aparente». Hispa
Ventanas lo lanza como programa de DOS (`lz_exec`, `ventanas/ventanas.asm`
l. 160). El «stub» de DOS del .EXE escribe «This program requires Microsoft
Windows» y termina, y el lanzador vuelve a cargar Ventanas enseguida. La
pausa de «Pulse una tecla» solo sale si el acceso la tiene (`lz_band`
bit 2), así que el mensaje no se llega a ver.

**(a) Aviso claro (inmediata).**

- **Ventanas:** antes de lanzar un .EXE, se lee su cabecera. Si es MZ, el
  desplazamiento de la tabla de reubicación (+18h) es ≥ 40h y en
  `e_lfanew` (+3Ch) hay «NE» o «PE», no se lanza. En su lugar:
  - con «NE» se muestra un diálogo: «Es un programa de Windows 3.x. Ábralo
    dentro de Windows 3.11.» Si `WIN.COM` está en el PATH, se ofrece
    «Abrir con Windows», que ejecuta `WIN programa`;
  - con «PE» en Hispa-486 se abre con HW32; en 386 se avisa: «Es un
    programa de Windows de 32 bits.»
  - Además, para cualquier programa de DOS que acabe en menos de 1 s con
    un código distinto de 0, se pide una tecla antes de volver, para que se
    vea lo que ha escrito.
- **Línea de órdenes:** COMMAND hace la misma comprobación en `run_prog` y
  escribe en español «Este programa es de Windows 3.x (NE): ejecútelo
  dentro de Windows (WIN programa).», o lo deja correr para que se vea su
  stub. En 486, si es PE, lo lanza con HW32.
- **Cómo se comprueba:** `tests/run_ventanas_ne_tests.sh` con un NE y un
  PE mínimos hechos en NASM. El de 486 ya existe en `tests/progs/pehola.asm`;
  el NE es nuevo. Se mira que salga el diálogo o el texto y que no se haya
  ejecutado el stub.
- **Esfuerzo:** 1-2 días.

**(b) Etapa 4 de `docs/VENTANAS.md`: cargador NE con KERNEL, USER y GDI de
16 bits.**

- **Qué es:**
  - cargar NE: segmentos, reubicaciones, importaciones por ordinal y por
    nombre, recursos y DLL;
  - KERNEL de 16 bits: memoria global y local con selectores móviles,
    tareas, perfiles .INI, ficheros e INT 21h desde modo protegido;
  - USER y GDI de 16 bits sobre lo que ya hay en Ventanas (mensajes,
    ventanas, controles, dibujo).
- **Lo que pide Word 6:**
  - varios cientos de funciones de KERNEL, USER y GDI;
  - COMMDLG, SHELL, DDEML, TOOLHELP;
  - las DLL de **OLE 2** que trae el propio Word (COMPOBJ, STORAGE,
    OLE2...), que corren encima de KERNEL si este es fiel;
  - **TrueType** en GDI (Word 6 depende de él);
  - controladores de impresora;
  - cientos de comportamientos no documentados que Wine tardó años en
    reproducir.
- **El SETUP de Windows no es una buena prueba** para esta etapa. Su parte
  de DOS ya funciona en Hispa-DOS, y su parte gráfica arranca el KRNL386
  del propio Windows. Las pruebas buenas son **el SETUP de Word 6**
  (programa NE de 16 bits), Write/Notepad/Calc de un Windows 3.1, y los
  programas NE propios.
- **Esfuerzo estimado:**
  - programas NE sencillos (los nuestros, Calc, Notepad): 2-3 meses;
  - Write y programas medianos: 3-4 meses más;
  - **Word 6 y Excel 5 usables: 6-12 meses** de trabajo concentrado, con
    riesgo alto.
- **Frente a «usar Windows 3.11 de verdad sobre Hispa-DOS»:** Windows real
  necesita M0, M1, M3, M5 y M7, unas **8-14 semanas** en total. Con eso
  funcionan *todos* los programas de Windows 3.x, con su impresión, OLE y
  TrueType. **Conviene primero Windows real** (además arregla el DOS para
  todo lo demás) y dejar la etapa 4 como proyecto de largo plazo, con
  objetivos modestos al principio. La etapa 4 tiene sentido por la sala
  limpia y el aspecto propio, no por la compatibilidad.

---

## 5. Plan por fases (empezando por lo que más rompe)

| Fase | Contenido | Metas | Duración estimada | Se ve |
|---|---|---|---|---|
| **0. Arreglos rápidos** | 0Dh, 63h, 1Bh/1Ch, 3302h, 69h, 5D0Ah, LoL +34h-+69h, CDS +4Fh, `fn_unsup`, OEM; aviso de NE/PE en Ventanas y COMMAND; AUDITA en la suite con valores esperados; con `make TRACE=1`, averiguar por qué el SETUP de WfW deja .WIN | M0, M12a, primer paso de M1 | 1 semana | El usuario puede instalar WfW sin .WIN (si era 0Dh o LoL+43h); Word avisa en vez de parpadear |
| **1. Memoria rápida** | Búferes de HSPSND en XMS o UMB; COMMAND partido sin XMS; BUFFERS a la HMA; CDS según LASTDRIVE; EXEC sin relleno salvo EXEPACK | M2 (pasos 1, 3, 4 y 5) | 2-3 semanas | «Normal»: 560 → ≈ 600 KB sin tocar Windows |
| **2. DOSDATA nuevo (rehacer)** | Segmento de datos con el mapa de MS-DOS 5/6, SDA completa con el estado real, CDS viva, SFT limpia, FILES/BUFFERS de verdad, 67h, ErrorMode, 59h, INT 2Ah | M3, M7, M8 | 4-6 semanas | VSHARE carga; varias sesiones MS-DOS seguras; SUBST/JOIN |
| **3. HSPEMM 2 (rehacer la memoria)** | Depósito dinámico, GEMMIS, VDS, IOCTL; estudiar juntarlo con HSPXMS; copia rápida de XMS | M5, M6 | 4-6 semanas | «Normal» con UMB y Windows 386 mejorado: **≥ 620 KB y Windows a la vez** |
| **4. Redirector y CD** | INT 2Fh 11xxh, 12xxh, 5Eh/5Fh; API de MSCDEX en HSPCD | M4 | 3-4 semanas | SHSUCDX, juegos en CD, red de WfW en las sesiones DOS, Microsoft Network Client |
| **5. Dispositivos e IOCTL** | PRN/LPT/AUX/COM/CLOCK$ reales, órdenes de controlador, IOCTL de pistas, ANSI.SYS | M9 | 2-3 semanas | Imprimir desde DOS; DISKCOPY; Kermit por COM2 |
| **6. OPTIMIZA** | `/L:` y `/S`, bloque SD, el optimizador | M10 | 2 semanas | Un clic para dejar la máxima memoria libre |
| **Siempre** | Batería de programas reales | M11 | un día por versión | `docs/COMPATIBILIDAD.md` |
| **Largo plazo** | Etapa 4 de Ventanas (NE) | M12b | 6-12 meses | Programas de Windows 3.x sin Windows |

Total hasta tener «MS-DOS por dentro» (fases 0-6): **unas 18-25 semanas**.
Las fases 0 y 1 dan resultados en días. Las fases 2 y 3 son las que
cambian Hispa-DOS de verdad, y se pueden llevar en paralelo en dos ramas:
la 2 toca el núcleo y la 3 los controladores.

## Anexo: cómo repetir las medidas

```
make -s para-pruebas                       # (sin -j)
tests/run_auditoria_mem_tests.sh           # los seis casos
tests/run_auditoria_mem_tests.sh build/hispados-disquete.img normal   # solo uno
SALIDA=/tmp/x tests/run_auditoria_mem_tests.sh   # deja en /tmp/x/auditoria-mem/ el texto completo (MEM, MEM /C y AUDITA)
```

AUDITA.COM escribe líneas `AUD clave=valor` en hexadecimal:

- `BLOQUE`: los párrafos que le ha dado el DOS;
- `VER`: 3000h y 3306h;
- `LOL`: volcado de −12h a +6Fh;
- `SFT`: los bloques de la cadena con su número de entradas;
- `CDSA`: banderas, DPB y +4Fh de A:;
- `SDA`: 5D06h y 5D0Bh;
- `2F xxxx`: lo que contesta cada servicio de INT 2Fh;
- `LFN`/`FAT32`: 71A0h y 7302h;
- `UMB`: estrategia, enlace y mayor bloque;
- `21 xxxx`: funciones de INT 21h que no hacen daño.

Para comparar con otro DOS (FreeDOS, por ejemplo), basta con ejecutar
AUDITA.COM en él.
