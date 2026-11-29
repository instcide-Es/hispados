; =============================================================================
;  MANDOS.NES - (CONSOLAS) el mando, a la vista: una ROM nuestra de Hispa-Nes
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Se ensambla con tools/asm6502.py. Pinta un mando: la cruceta (cuatro
;  cuadros), Select y Start (dos rayas) y B y A (dos cuadros grandes); cada
;  botón pulsado del mando 1 se ve en blanco, y suelto, en gris. Abajo, una
;  fila igual para el mando 2. Así se prueba que lo que se pulsa en el
;  teclado o en el mando llega a la consola (y la imagen depende solo de los
;  botones: las pruebas la comparan por su suma).
;  Cartucho: 16 KB de programa y los dibujos en RAM (8 KB).
; =============================================================================
b1          = $00                   ; los botones del mando 1 (A B Sel Start Arr Ab Izq Der)
b2          = $01
listo       = $02

        .byte "NES", $1A, 1, 0, $00, 0
        .res 8, 0

        .org $C000
inicio:
        sei
        cld
        ldx #$FF
        txs
        inx
        stx $2000
        stx $2001
        lda #$40
        sta $4017
        bit $2002
@v1:
        bit $2002
        bpl @v1
@v2:
        bit $2002
        bpl @v2
        ; el dibujo 1 (en la RAM de los dibujos, 0010h): lleno, del color 3
        lda #$00
        sta $2006
        lda #$10
        sta $2006
        ldx #16
        lda #$FF
@d1:
        sta $2007
        dex
        bne @d1
        ; la tabla de nombres 2000h, todo el dibujo 0 (vacío: el fondo)
        lda #$20
        sta $2006
        lda #$00
        sta $2006
        ldy #4
        ldx #0
        lda #0
@n1:
        sta $2007
        inx
        bne @n1
        dey
        bne @n1
        ; la paleta: el fondo azul oscuro; los objetos: 0 blanco, 1 gris
        lda #$3F
        sta $2006
        lda #$00
        sta $2006
        ldx #0
@p1:
        lda paleta,x
        sta $2007
        inx
        cpx #32
        bne @p1
        ; los objetos, de la tabla (y, dibujo, atributos, x), a 0200h
        ldx #0
@o1:
        lda objetos,x
        sta $0200,x
        inx
        cpx #64
        bne @o1
@o2:
        lda #$F0                    ; (los demás, fuera)
        sta $0200,x
        inx
        bne @o2
        lda #0
        sta $2005
        sta $2005
        lda #$80                    ; la NMI en cada cuadro
        sta $2000
        lda #$10                    ; solo los objetos
        sta $2001
bucle:
        jmp bucle

; cada cuadro: leer los dos mandos y poner el color de cada botón
nmi:
        pha
        txa
        pha
        tya
        pha
        lda #1
        sta $4016
        lda #0
        sta $4016
        ldx #8
@l1:
        lda $4016
        lsr a
        rol b1
        lda $4017
        lsr a
        rol b2
        dex
        bne @l1
        ; del mando 1: el bit 7 es A ... el bit 0 es Derecha; los objetos 0-7
        ldx #0                      ; el objeto (x 4)
        lda b1
        jsr colores
        lda b2
        jsr colores
        lda #0
        sta $2003
        lda #$02
        sta $4014                   ; los objetos, de 0200h
        pla
        tay
        pla
        tax
        pla
        rti

; A = los ocho botones; X = el primer objeto x 4 (sale 32 más)
colores:
        ldy #8
@c1:
        asl a
        pha
        lda #1                      ; suelto: la paleta 1 (gris)
        bcc @c2
        lda #0                      ; pulsado: la 0 (blanco)
@c2:
        sta $0202,x
        pla
        inx
        inx
        inx
        inx
        dey
        bne @c1
        rts

irq:
        rti

paleta:
        .byte $01, $01, $01, $01, $01, $01, $01, $01, $01, $01, $01, $01, $01, $01, $01, $01
        .byte $01, $30, $30, $30, $01, $00, $00, $00, $01, $00, $00, $00, $01, $00, $00, $00

; los 16 objetos: y, dibujo, atributos, x; en el orden de los bits (A, B,
; Select, Start, Arriba, Abajo, Izquierda, Derecha), el mando 1 arriba y el 2 abajo
objetos:
        .byte 96, 1, 1, 200,   96, 1, 1, 176,  104, 1, 1, 112,  104, 1, 1, 136
        .byte 84, 1, 1, 48,   108, 1, 1, 48,    96, 1, 1, 36,    96, 1, 1, 60
        .byte 176, 1, 1, 200, 176, 1, 1, 176,  184, 1, 1, 112,  184, 1, 1, 136
        .byte 164, 1, 1, 48,  188, 1, 1, 48,   176, 1, 1, 36,   176, 1, 1, 60

        .pad $FFFA
        .word nmi, inicio, irq
