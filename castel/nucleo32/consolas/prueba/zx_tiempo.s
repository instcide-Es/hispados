; =============================================================================
;  ZX_TIEMPO - (CONSOLAS) la prueba de la contención de Hispa-Spectrum
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;  Un programa nuestro (en 8000h, con IM 2 propia: no usa la ROM). Cuenta
;  cuántas vueltas da un bucle corto en un cuadro entero (de una
;  interrupción a la siguiente) con su código en sitios distintos:
;    5B10h: en 8000h-BFFFh (memoria rápida);
;    5B12h: en 6000h (la memoria lenta, la de la ULA);
;    y, si es un 128K (los bancos de 7FFDh se distinguen):
;    5B14h: en C000h con el banco 0 (rápido);
;    5B16h: en C000h con el banco 1 (lento en el 128K);
;    5B18h: 80h si es un 128K, 48h si no.
;  Sin contención, las cuatro cuentas son iguales; con ella, las lentas son
;  menos. Luego se queda parado (HALT).
; =============================================================================
cuenta      = $BD00
        .org $8000
inicio:
        di
        ld sp,$BDFE
        ld hl,$BE00                 ; la tabla de IM 2: 257 veces BFh
        ld de,$BE01
        ld bc,256
        ld (hl),$BF
        ldir
        ld a,$C3                    ; BFBFh: JP interrupcion
        ld ($BFBF),a
        ld hl,interrupcion
        ld ($BFC0),hl
        ld a,$BE
        ld i,a
        im 2
        xor a
        ld (cuenta),a
        ld hl,$5B10
        ld de,$5B11
        ld bc,15
        ld (hl),0
        ldir
        ei
        ; en la memoria rápida
        call mide
        ld ($5B10),de
        ; en la lenta: el bucle copiado a 6000h
        ld de,$6000
        call copia
        call $6000
        ld ($5B12),de
        ; ¿un 128K? (el banco 1 y el 0 en C000h son distintos)
        ld bc,$7FFD
        ld a,$11
        out (c),a
        ld a,$11
        ld ($C000),a
        ld a,$10
        out (c),a
        xor a
        ld ($C000),a
        ld a,$11
        out (c),a
        ld a,($C000)
        cp $11
        ld a,$48
        jr nz,fin
        ; el 128K: en C000h con el banco 0 y con el 1
        ld a,$10
        out (c),a
        ld de,$C000
        call copia
        call $C000
        ld ($5B14),de
        ld bc,$7FFD
        ld a,$11
        out (c),a
        ld de,$C000
        call copia
        call $C000
        ld ($5B16),de
        ld bc,$7FFD
        ld a,$10
        out (c),a
        ld a,$80
fin:
        ld ($5B18),a
@p:
        halt
        jr @p

; copia «mide» (de mide a mide_fin) a DE
copia:
        ld hl,mide
        ld bc,mide_fin - mide
        ldir
        ret

; las vueltas de un cuadro entero, en DE (todo relativo: se puede mover)
mide:
        halt
        ld a,(cuenta)
        ld b,a
        ld de,0
@m1:
        inc de
        ld a,(cuenta)
        cp b
        jr z,@m1
        ret
mide_fin:

interrupcion:
        push af
        ld a,(cuenta)
        inc a
        ld (cuenta),a
        pop af
        ei
        reti
