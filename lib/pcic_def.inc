; =============================================================================
;  Hispa-DOS - PCMCIA: los registros del 82365 y las estructuras que
;  comparten HSPPCM.SYS, PCMBOOT.SYS (lib/pcic.inc) y PCMCIA.COM
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================

; ---- registros del 82365 (por el índice 3E0h y el dato 3E1h) ----
PC_IDENT    equ 0x00            ; identificación y revisión (82h-8Fh)
PC_STATUS   equ 0x01            ; estado de la tarjeta
PC_POWER    equ 0x02            ; energía y salidas
PC_INTCTL   equ 0x03            ; interrupción y control general
PC_CSC      equ 0x04            ; cambios en la tarjeta (se borra al leerlo)
PC_CSCINT   equ 0x05            ; interrupción de los cambios
PC_ADDRWIN  equ 0x06            ; ventanas activas
PC_IOCTL    equ 0x07            ; control de las ventanas de E/S
PC_IO0      equ 0x08            ; ventana de E/S 0: inicio (2), final (2)
PC_IO1      equ 0x0C
PC_MEM0     equ 0x10            ; ventana de memoria 0: inicio, final, desplaz.
PC_MISC1    equ 0x16            ; Cirrus: control 1 (bit 1: Vcc a 3,3 V)
PC_MISC2    equ 0x1E            ; Cirrus: control 2 (bit 2: dormido)
PC_CHIP     equ 0x1F            ; Cirrus: información del chip

ST_DETECT   equ 0x0C            ; CD1 y CD2: la tarjeta, metida del todo
ST_WRPROT   equ 0x10
ST_READY    equ 0x20
ST_POWERON  equ 0x40

; ---- una ranura (CS:BP) ----
R_ESTADO    equ 0               ; RE_*
R_OFF       equ 1               ; desplazamiento en el índice (00h/40h/80h/C0h)
R_PUERTO    equ 2               ; puerto del índice (3E0h o 3E2h)
R_ST        equ 4               ; último estado (registro 01h)
R_POT       equ 5               ; lo escrito en el registro de energía
R_VCC       equ 6               ; 50 = 5 V, 33 = 3,3 V, 0 apagada
R_MISC1     equ 7               ; Cirrus: control 1 tal como estaba
R_IO        equ 8               ; puerto base de la tarjeta (16 puertos)
R_COR       equ 10              ; lo escrito en el COR (la configuración)
R_FUNC      equ 11              ; función del CIS (FUNCID; 4 = disco; FFh sin)
R_CFGB      equ 12              ; dirección del COR en la memoria de atributos
R_ATA       equ 14              ; 1 = el CIS dice «interfaz ATA» (FUNCE)
R_FALLO     equ 15              ; FA_*: por qué no está lista
R_SECT      equ 16              ; sectores de la tarjeta (IDENTIFY)
R_PART      equ 20              ; primer sector de la partición FAT
R_CSC       equ 24              ; cambios acumulados (registro 04h)
R_NUM       equ 25              ; número de ranura (0, 1)
R_ATAST     equ 26              ; último estado ATA
R_ATAER     equ 27              ; último error ATA
R_VECES     equ 28              ; veces que se ha preparado
R_LEC       equ 30              ; sectores leídos
R_ESC       equ 34              ; sectores escritos
R_CISN      equ 38              ; octetos del CIS guardados
R_MODELO    equ 40              ; IDENTIFY: modelo (40), serie (20), versión (8)
R_SERIE     equ 80
R_FW        equ 100
R_CIS       equ 108             ; el CIS tal cual (las direcciones pares)
CIS_TAM     equ 256
R_IDX       equ 364             ; índice de configuración elegido
R_LINEAS    equ 365             ; líneas de dirección de E/S de esa entrada
; ---- tarjeta de red (FUNCID 06h; solo HSPPCM: lib/pcic_red.inc) ----
R_IRQ       equ 366             ; IRQ de la tarjeta (0 = sin IRQ: por sondeo)
R_ANCHO     equ 367             ; 16 o 8 (bits de la ventana de E/S)
R_MAC       equ 368             ; MAC de la memoria de atributos (0 si no hay)
R_NOMBRE    equ 374             ; «Accton EN2216» (de VERS_1), 24 con el 0
R_CFGBH     equ 398             ; bits 16-23 de la dirección del COR (3Com: 10000h)
R_CHIP      equ 399             ; RC_*: qué chip de red es (con RE_RED)
RC_NE       equ 0               ; NE2000 (DP8390): Accton EN2216...
RC_EL3      equ 1               ; 3Com EtherLink III (3C589)
RC_HERMES   equ 2               ; Wi-Fi con el chip Hermes (Lucent WaveLAN/ORiNOCO): para HSPWIFI, no para HSPRED
; ---- puente CardBus (lib/pcic_cb.inc); solo si I_RTAM >= R_TAMCB ----
R_CB        equ 400             ; 1 = ranura de un puente CardBus (PCI)
R_CBFL      equ 401             ; CF_*: lo que se le ha puesto
R_CBBDF     equ 402             ; bus/dispositivo/función PCI
R_CBID      equ 404             ; fabricante (bajo) y modelo (alto)
R_CBBAR     equ 408             ; BAR0: los registros del zócalo (0, ninguno)
R_CBEST     equ 412             ; último estado del zócalo (registro 08h)
R_CBCTL     equ 416             ; control del zócalo (10h) escrito
R_TAMCB     equ 420
R_TAM       equ 420

RE_VACIA    equ 0
RE_PUESTA   equ 1               ; hay tarjeta, sin preparar
RE_LISTA    equ 2               ; disco ATA preparado
RE_NODISCO  equ 3               ; otra clase de tarjeta (módem, red...)
RE_FALLO    equ 4
RE_QUITADA  equ 5               ; «quitar con seguridad»: apagada hasta sacarla
RE_RED      equ 6               ; tarjeta de red configurada (HSPRED o, la Wi-Fi Hermes, HSPWIFI; R_CHIP dice cuál)

FA_ENERGIA  equ 1               ; no se enciende
FA_READY    equ 2               ; no dice «preparada»
FA_CIS      equ 3               ; sin CIS
FA_NODISCO  equ 4
FA_PUERTO   equ 5               ; sin puertos libres
FA_VENTANA  equ 6               ; sin hueco en la memoria superior
FA_ATA      equ 7               ; el disco no contesta
FA_LBA      equ 8               ; sin direcciones LBA
FA_FAT      equ 9               ; sin partición FAT
FA_LEER     equ 10              ; error al leer
FA_RED      equ 11              ; la tarjeta de red no contesta
FA_CARDBUS  equ 12              ; tarjeta CardBus de 32 bits (Hispa-Pentium)

; ---- CardBus: los registros del zócalo (BAR0) y del puente (PCI) ----
CB_EVENTO   equ 0x00            ; cambios (se borran escribiendo 1)
CB_MASCARA  equ 0x04            ; interrupción de los cambios
CB_ESTADO   equ 0x08            ; estado: tarjeta, clase y tensiones
CB_FUERZA   equ 0x0C            ; bit 14: volver a mirar las tensiones
CB_CONTROL  equ 0x10            ; Vcc (bits 6-4) y Vpp (bits 2-0)
CB_EXCA     equ 0x800           ; los registros ExCA del 82365
CE_CD       equ 0x00000006      ; CD1, CD2 (a 0: la tarjeta, metida)
CE_ENC      equ 0x00000008      ; con corriente
CE_16       equ 0x00000010      ; tarjeta de 16 bits (PC Card)
CE_CB       equ 0x00000020      ; tarjeta CardBus (32 bits)
CE_NOTARJ   equ 0x00000080      ; no se reconoce
CE_5V       equ 0x00000400      ; la tarjeta admite 5 V
CE_3V       equ 0x00000800      ; y 3,3 V
CF_BAR      equ 1               ; BAR0 puesta por HSPPCM/PCMBOOT
CF_LEGACY   equ 2               ; 44h (ExCA por puertos) puesto
CF_NOBAR    equ 4               ; BAR0 sin contestar: sin registros del zócalo
; ---- lo que se enseña (INT 2Fh AX=DD00h / INT 13h AX=DD00h) ----
I_FIRMA     equ 0               ; "HPCM"
I_VER       equ 4               ; formato: 1
I_ORIGEN    equ 5               ; 0 HSPPCM.SYS, 1 PCMBOOT (arranque), 2 HSPPCM solo para la red (con PCMBOOT), 3 lo mismo arrancado por la BIOS
I_PUERTO    equ 6
I_IDENT     equ 8               ; registro 00h
I_CHIP      equ 9               ; Cirrus: registro 1Fh
I_TIPO      equ 10              ; 0 82365 (o compatible), 1 PD6710, 2 PD672x
I_NRAN      equ 11
I_MEMSEG    equ 12              ; ventana de memoria usada para el CIS
I_LOG       equ 14              ; desplazamiento del registro (texto)
I_LOGN      equ 16              ; octetos escritos
I_RAN       equ 18              ; desplazamiento de las ranuras
I_RTAM      equ 20
I_UNIDAD    equ 22              ; ranura que lleva la unidad (FFh, ninguna)
I_LETRA     equ 23              ; letra de la unidad (0 = A:), FFh sin
I_OPC       equ 24              ; IO_*: opciones
I_IOPED     equ 26              ; /P: puerto pedido (0 = buscar uno libre)
I_MEMPED    equ 28              ; /M: segmento pedido (0 = buscar)
I_IRQPED    equ 30              ; /IRQ: la pedida (0 = buscar, FFh = sin IRQ)
I_TAM       equ 32

IO_3V       equ 1               ; /3V: 3,3 V (Cirrus)
IO_SIN3E2   equ 2

MAXRAN      equ 2

