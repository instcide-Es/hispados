# VELOCIDA: la velocidad real del equipo

Programa aparte de Hispa-8086 (`h8086/ordenes/velocida.asm`, unos 7,5 K), en
el disquete del sistema. No es CheckIt ni copia nada suyo: las pruebas, la
pantalla y las referencias son nuestras.

    VELOCIDA        mide y enseña el resultado
    VELOCIDA /L     y lo añade al final de VELOCIDA.TXT (texto sin acentos)
    VELOCIDA /S     la coma flotante por programa aunque haya coprocesador
    VELOCIDA /T     y el resultado en texto por la salida (> PRN, > ARCHIVO)

## Qué reconoce

| Prueba | Cómo |
|---|---|
| 286 o más | `PUSH SP`: hasta el 80186 se guarda SP ya restado; del 286 en adelante, el de antes |
| 286 / 386 | en el 286, en modo real, los bits 12-14 de las banderas no se pueden poner a uno |
| 386 / 486 / Pentium | el bit AC (18) de EFLAGS; el ID (21) y CPUID: familia 5 o más |
| 80186-80188 | desplazan como mucho 31 veces (`SHL` por 33 deja 1); los demás, no |
| NEC V20-V30 | hacen `AAD` siempre en base 10 (el de Intel usa el octeto siguiente) |
| bus de 8 o de 16 | la cola: 4 octetos (8088, V20, 80188) o 6 (8086, V30, 80186). `REP STOSB` hacia atrás cambia, con la cola ya llena, el `INC DX` que está 4 octetos detrás de él: la cola de 4 no lo tiene y lee el `NOP` nuevo; la de 6 ya lo tenía |
| coprocesador | `FNINIT` y `FNSTCW`/`FNSTSW` (sin `WAIT`): la palabra de control `03xx`. Con un 286 o más, el infinito: el 8087 y el 287 empiezan con el «proyectivo» (+inf = -inf), el 387 no |

Delante de cada instrucción del coprocesador va un `WAIT`: el 8087 lo
necesita (NASM no lo pone solo).

## Los MHz

El canal 0 del 8253 pasa a modo 2 (cuenta de 65536 a 1 a 1,193182 MHz: la
misma interrupción de 18,2 veces por segundo, pero se lee sin trucos) y se
cronometran, con las interrupciones cerradas, dos bucles: uno con 16 y otro con
32 `SHL AX,CL` (CL = 31) por vuelta. La diferencia son 16 desplazamientos por
vuelta, sin lo que cuesta dar la vuelta. `SHL reg,CL` tarda siempre lo mismo:

| Procesador | ciclos (CL = 31) | |
|---|---|---|
| 8088, 8086 | 8 + 4·31 = 132 | manual de Intel |
| NEC V20, V30 | 7 + 31 = 38 | manual de NEC |
| 80188, 80186, 80286 | 5 + 31 = 36 | manuales de Intel |
| 386 | `AAM`: 17 | (desde el 04/12/2026) |
| 486 | `AAM`: 15 | |
| Pentium (y los 486 con TSC) | lo que cuenta el TSC | |

Son dos octetos que tardan mucho: la cola siempre está llena y el refresco de
la memoria del XT no los retrasa. Se mide tres veces y vale la menor. Al
acabar, el canal 0 vuelve al modo 3 de la BIOS.

En el 386 y el 486 el `SHL` dura solo 3 ciclos y puede ir más deprisa de lo
que se lee el código (un 386SX, o memoria con esperas): por eso, en ellos, los
bucles se cambian al empezar por `AAM` (`D4 0A`, también dos octetos, que no
toca la memoria y dura 17 y 15 ciclos), y la cifra ya no es «aproximada». Si
el procesador tiene TSC (CPUID, función 1, bit 4 de EDX: todos los Pentium y
algunos 486), se cuentan los ciclos con `RDTSC` durante el bucle largo, y no
hace falta ninguna tabla. Esto viene de MHZ, una orden que se hizo aparte el
04/12/2026 y no llegó a entrar: hacía lo mismo que VELOCIDA.

**Emuladores.** Si los MHz salen por debajo de 1 o por encima de lo que puede
dar ese procesador (con holgura: 20 MHz para 8088, 8086, V20 y V30; 30 para
80186 y 286; 50 para el 386; 150 para el 486; el Pentium, sin tope), dice
«MHz (emulado o muy rápido)». En el v86 de la web o en QEMU la cifra no es la
de un equipo real.

**La cuenta, comprobada.** Con `-icount shift=7`, QEMU hace cada instrucción
en 128 ns de su reloj (7,8125 millones por segundo) y el temporizador va con
ese reloj: el 486 sale a 7,8125 × 15 = **117,2 MHz** justos, y el Pentium,
con el TSC de QEMU (1 GHz), a **1000 MHz** (999,9). Con `shift=3`, el 486
sale a 1875 MHz y lo da por «emulado o muy rápido». Lo prueba
`prueba/partes_velocidad.sh`.

## Las pruebas

| Prueba | Una «vuelta» |
|---|---|
| Enteros | lo de un programa corriente: una llamada con parámetros en la pila y variables locales, un registro por puntero, copiar y comparar 30 letras, una tabla, una matriz, multiplicar y dividir, elegir entre cuatro casos, contar vocales |
| Coma flotante | cuatro vueltas de la cuenta del «módulo 2» del Whetstone, con una división: 48 sumas o restas, 12 multiplicaciones y 4 divisiones, en precisión simple. Con el coprocesador si lo hay; si no (o con `/S`), por programa (IEEE de 32 bits, mantisa cortada) |
| Memoria | copiar 4 K (`REP MOVSW`) |
| Vídeo | escribir la pantalla entera, la misma que hay, en su memoria (B800 o B000) |
| Disco | leer, solo leer, 4 cilindros (por las dos caras) de la unidad de la que se lanza el programa (A:, B: o C:), de una pista entera cada vez, por la BIOS |

Cada prueba se repite durante un segundo (medio la memoria y el vídeo) y se
cronometra con el 8253: vueltas por segundo.

## La referencia: el IBM PC-XT = 1,00

El IBM PC-XT (8088 a 4,77 MHz, sin coprocesador) no lo tenemos, ni 86Box ni
PCem. Las referencias que lleva VELOCIDA (`REF_ENT`, `REF_FLO`, `REF_MEM`)
salen de `h8086/prueba/velocidad_xt.py`: un 8088 escrito para esto que
ejecuta el mismo VELOCIDA.COM (sus rutinas y su banco de pruebas, tal cual) y
cuenta los ciclos como el de verdad:

- cada instrucción, con los ciclos del manual de Intel del 8086 (los de la
  dirección, EA, aparte), y 4 más por cada palabra que lee o escribe: el 8088
  la pasa en dos veces por su bus de 8 bits;
- la cola de 4 octetos: el 8088 lee el programa por delante, un octeto cada 4
  ciclos, cuando el bus está libre. Si la instrucción siguiente no ha llegado,
  espera: las instrucciones cortas van al paso del bus, no al de sus ciclos;
- un salto vacía la cola;
- el refresco de la memoria: el DMA se lleva el bus 5 ciclos cada 72;
- la interrupción del reloj, 18,2 veces por segundo: 650 ciclos.

| | vueltas por segundo | ciclos por vuelta |
|---|---|---|
| Enteros | 724,5 | 6.588 |
| Coma flotante (por programa) | 50,6 | 94.353 |
| Memoria | 90,6 (362 K por segundo) | 52.703 |

Dos comprobaciones del modelo: 1000 `SHR AX,1` seguidos le salen a 8,6
ciclos cada uno (1,8 µs): van al paso del bus (4 ciclos por octeto, lo que
Michael Abrash llama en «Zen of Assembly Language» el devorador de ciclos de
la cola), y no a los 2 ciclos del manual.
Y con el refresco a 4 ciclos en vez de 5 las referencias cambian menos de un
1,2 %.

La batería comprueba que ese 8088 hace las mismas cuentas que QEMU (bit a
bit, con `VELOCIDA /C`) y que las referencias del programa son las que da.
Si se cambia una prueba, hay que volver a sacarlas:

    cd h8086
    python3 ../tools/cp437.py ordenes/velocida.asm /tmp/v.asm
    (cd /tmp && nasm -DMAPA -f bin -o v.com v.asm)
    python3 prueba/velocidad_xt.py /tmp/v.com /tmp/velocida.map

El vídeo y el disco no se comparan con el XT (dependen de la tarjeta y de la
unidad, no del procesador): salen en K por segundo.

### Contraste con PCjs

PCjs (en el PC de Albinyana) emula el IBM 5160 con los ciclos del manual pero
sin la lectura del programa por el bus de 8 bits (y con la multiplicación y la
división rebajadas a mano para que el índice de Norton salga 1,0). Ahí
VELOCIDA da, el 30/11/2026:

| Máquina de PCjs | VELOCIDA dice | Enteros | Coma flotante | Memoria |
|---|---|---|---|---|
| IBM 5160 (XT) | Intel 8088, 4,8 MHz (4,773), sin coprocesador, MDA, BIOS del 08/11/82; disquete 22,7 K/s | 1,26 | 1,40 | 1,68 |
| IBM 5160 con 8087 | Intel 8088, 4,8 MHz, Intel 8087 | 1,26 | (*) | 1,68 |
| IBM 5170 (AT) | Intel 80286, 8,0 MHz, sin coprocesador, CGA, BIOS del 15/11/85 | 5,13 | 6,42 | 10,50 |
| IBM 5170 con 287 | Intel 80286, 8,0 MHz, «80387 o posterior» (*) | 5,13 | (*) | 10,50 |

(*) El coprocesador de PCjs no es completo: sus cuentas dan cero y su
infinito no es el «proyectivo» del 287 (por eso lo toma por un 387). Las
cuentas del coprocesador se comprueban en QEMU (`VELOCIDA /C`, contra Python).

Que el XT de PCjs salga más rápido que 1,00 es lo esperado: no cobra la cola.
Los MHz sí salen exactos (4,773 y 8,0), y la detección, la que toca.

## La pantalla

80×25 de texto, directa a la memoria de vídeo, con solo tres atributos
(normal, claro e inverso): se lee igual en MDA, Hércules, CGA, EGA y VGA, y
no depende del color. Las barras van con `█` (lleno) y `░` (vacío), 40
casillas, con su regla y su escala. En VELOCIDA.TXT, `#` y `.`; y una línea
de «Datos:» con las cifras tal cual (vueltas y tics de cada prueba, y las
del reloj), para rehacer las cuentas.
