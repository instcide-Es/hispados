; =============================================================================
;  MANDOS.SMS - (CONSOLAS) el mando, a la vista: una ROM nuestra de Hispa-System
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Se ensambla con tools/asmz80.py. Pinta los dos mandos de la consola con
;  objetos: la cruceta (cuatro cuadros) y los botones 1 y 2; cada botón
;  pulsado se ve en blanco y, suelto, en gris. Arriba, un cuadro más que
;  cambia cada vez que se pulsa Pausa (la NMI). La imagen depende solo de
;  los botones (y de las veces que se ha pulsado Pausa): las pruebas la
;  comparan por su suma. Sin interrupciones: se espera al final del cuadro
;  mirando el estado del VDP.
; =============================================================================
VDATOS      = $BE
VCTRL       = $BF
MANDO1      = $DC
MANDO2      = $DD
pausas      = $C000
botones     = $C001                 ; los del mando 1, 1 = pulsado (Arr Ab Izq Der 1 2)
botones2    = $C002

        .org $0000
        di
        im 1
        ld sp,$DFF0
        jp inicio

        .pad $0038
        ei
        reti

        .pad $0066
nmi:
        push af
        ld a,(pausas)
        inc a
        ld (pausas),a
        pop af
        retn

; B=registro C=valor
vdp_reg:
        ld a,c
        out (VCTRL),a
        ld a,b
        or $80
        out (VCTRL),a
        ret
; HL=dirección de la VRAM para escribir
vdp_esc:
        ld a,l
        out (VCTRL),a
        ld a,h
        or $40
        out (VCTRL),a
        ret

inicio:
        xor a
        ld (pausas),a
        ld hl,regs
        ld b,0
@r:
        ld c,(hl)
        push hl
        push bc
        call vdp_reg
        pop bc
        pop hl
        inc hl
        inc b
        ld a,b
        cp 11
        jr nz,@r
        ; toda la VRAM a cero (dibujos vacíos, nombres al dibujo 0)
        ld hl,$0000
        call vdp_esc
        ld bc,$4000
@z:
        xor a
        out (VDATOS),a
        dec bc
        ld a,b
        or c
        jr nz,@z
        ; la paleta: el fondo azul oscuro; los objetos: 1 blanco, 2 gris
        xor a
        out (VCTRL),a
        ld a,$C0
        out (VCTRL),a
        ld hl,paleta
        ld b,32
@p:
        ld a,(hl)
        out (VDATOS),a
        inc hl
        djnz @p
        ; los dibujos 256 (lleno del color 1) y 257 (lleno del color 2), en 2000h
        ld hl,$2000
        call vdp_esc
        ld b,8
@d1:
        ld a,$FF
        out (VDATOS),a
        xor a
        out (VDATOS),a
        out (VDATOS),a
        out (VDATOS),a
        djnz @d1
        ld b,8
@d2:
        xor a
        out (VDATOS),a
        ld a,$FF
        out (VDATOS),a
        xor a
        out (VDATOS),a
        out (VDATOS),a
        djnz @d2
        ; las Y de los 13 objetos y el final (D0h)
        ld hl,$3F00
        call vdp_esc
        ld hl,objetos_y
        ld b,14
@y:
        ld a,(hl)
        out (VDATOS),a
        inc hl
        djnz @y
        ld bc,$0140                 ; 1: la imagen, sin interrupciones, 8x8
        call vdp_reg
bucle:
@w:
        in a,(VCTRL)                ; el final del cuadro (y leerlo lo borra)
        and $80
        jr z,@w
        in a,(MANDO1)
        cpl
        ld e,a                      ; E: Arr Ab Izq Der 1 2 (del 1) y Arr Ab (del 2)
        in a,(MANDO2)
        cpl
        ld d,a                      ; D: Izq Der 1 2 (del 2)
        ld a,e
        and $3F
        ld (botones),a
        ; las X y los dibujos: el mando 1 (los bits 0-5 de E)
        ld hl,$3F80
        call vdp_esc
        ld hl,objetos_x
        ld c,e
        ld b,6
        call pares
        ; el mando 2: Arr y Ab de E (bits 6 y 7), luego Izq Der 1 2 de D
        ld a,e
        rlca
        rlca
        and $03
        ld c,a
        ld a,d
        add a,a
        add a,a
        and $3C
        or c
        ld c,a
        ld (botones2),a
        ld b,6
        call pares
        ; la Pausa: el cuadro cambia con cada pulsación
        ld a,(hl)
        out (VDATOS),a
        ld a,(pausas)
        and 1
        out (VDATOS),a
        jr bucle

; B objetos; C sus botones (bit 0 el primero); HL las X: escribe X y dibujo
pares:
        ld a,(hl)
        out (VDATOS),a
        inc hl
        ld a,c
        cpl
        and 1                       ; pulsado: el 256 (blanco); suelto: el 257
        out (VDATOS),a
        srl c
        djnz pares
        ret

regs:
        .byte $06                   ; 0: modo 4
        .byte $00                   ; 1: la imagen apagada (hasta acabar)
        .byte $FF                   ; 2: los nombres en 3800h
        .byte $FF, $FF
        .byte $FF                   ; 5: los objetos en 3F00h
        .byte $FF                   ; 6: sus dibujos, desde el 256
        .byte $00                   ; 7: el borde
        .byte $00, $00
        .byte $FF                   ; 10

paleta:
        .byte $10, $10, $10, $10, $10, $10, $10, $10, $10, $10, $10, $10, $10, $10, $10, $10
        .byte $10, $3F, $15, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00

; (Arriba, Abajo, Izquierda, Derecha, 1, 2) del mando 1, lo mismo del 2, y la Pausa
objetos_y:
        .byte 79, 103, 91, 91, 91, 91
        .byte 139, 163, 151, 151, 151, 151
        .byte 59, $D0
objetos_x:
        .byte 48, 48, 36, 60, 176, 200
        .byte 48, 48, 36, 60, 176, 200
        .byte 124

        .pad $7FF0, 0
        .cabecera_sega 0, 1, $4C
