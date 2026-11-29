; =============================================================================
;  PRUEBA128 - (CONSOLAS) un programa nuestro para Hispa-Spectrum 128K
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;  Pinta como el de 48K (zx_comun.s), comprueba los ocho bancos de 7FFDh
;  (escribe en C000h de cada uno su número y lo lee después; si van bien,
;  5Ah en 5B00h y la franja de abajo de la pantalla verde; si no, roja) y
;  suena por el AY: el canal A, un la de fondo; el B, una melodía que cambia
;  cada 8 cuadros, con la envolvente; el C, ruido flojo. Va en 8000h;
;  zx_haz.py lo hace .Z80 (versión 3, con y sin comprimir) y .SNA de 128K.
; =============================================================================
ESPERA      = 351                   ; 40 líneas de 228 ciclos
MEDIA       = 67
SONIDO_A    = $00                   ; (el altavoz, callado)
SONIDO_B    = $00
nota        = $BD10
        .org $8000
inicio:
        di
        ld sp,$BDFE
        call prepara
        call bancos
        call ay_empieza
        ei
bucle:
        halt
        call franjas
        call lee
        call melodia
        jr bucle

; los bancos: el número de cada uno en su C000h, y luego se miran
bancos:
        ld e,7
@b1:
        ld a,e
        or $10
        ld bc,$7FFD
        out (c),a
        ld a,e
        xor $A5
        ld ($C000),a
        dec e
        jp p,@b1
        ld e,7
        ld d,$5A
@b2:
        ld a,e
        or $10
        ld bc,$7FFD
        out (c),a
        ld a,e
        xor $A5
        ld hl,$C000
        cp (hl)
        jr z,@b3
        ld d,$EE
@b3:
        dec e
        jp p,@b2
        ld a,$10                    ; otra vez el banco 0
        ld bc,$7FFD
        out (c),a
        ld a,d
        ld (resultado),a
        ld hl,$5800 + 23 * 32       ; la última fila: verde (bien) o roja
        ld b,32
        cp $5A
        ld a,$60                    ; papel verde, con brillo
        jr z,@b4
        ld a,$50                    ; papel rojo, con brillo
@b4:
        ld (hl),a
        inc hl
        djnz @b4
        ret

; R = registro (en A), valor en E
ay:
        ld bc,$FFFD
        out (c),a
        ld b,$BF
        out (c),e
        ret

ay_empieza:
        ld hl,ay_ini
        xor a
@y1:
        ld e,(hl)
        push af
        call ay
        pop af
        inc hl
        inc a
        cp 14
        jr nz,@y1
        xor a
        ld (nota),a
        ret

; la nota del canal B, cada 8 cuadros, y la envolvente otra vez
melodia:
        ld a,(cuenta)
        and 7
        ret nz
        ld a,(nota)
        inc a
        and 7
        ld (nota),a
        ld l,a
        ld h,0
        add hl,hl
        ld de,notas
        add hl,de
        ld e,(hl)
        ld a,2
        call ay
        inc hl
        ld e,(hl)
        ld a,3
        call ay
        ld e,$0E                    ; la envolvente (sube y baja)
        ld a,13
        call ay
        ret

ay_ini:
        .byte $FE, $00              ; A: un la (unos 440 Hz)
        .byte $7C, $01              ; B
        .byte $00, $00              ; C
        .byte $18                   ; el ruido
        .byte $1C                   ; tonos A y B; ruido en C
        .byte $0C, $10, $06         ; A a 12; B con la envolvente; C flojo
        .byte $00, $08              ; el periodo de la envolvente
        .byte $0E                   ; su forma
notas:
        .word $01AB, $017C, $0153, $013F, $011C, $00FE, $00E2, $00D5
        .include "zx_comun.s"
