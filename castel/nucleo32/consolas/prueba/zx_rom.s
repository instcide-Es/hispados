; =============================================================================
;  ZX_ROM - (CONSOLAS) una ROM de PRUEBA, FALSA, para Hispa-Spectrum
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Hecha aquí con tools/asmz80.py, solo para las pruebas: NO es la ROM del
;  Spectrum ni lleva nada de ella (no tiene BASIC ni letras). Lo mínimo para
;  que corran nuestros programas:
;   - 0038h: la interrupción de IM 1 (cuenta los cuadros en 5C78h);
;   - 0556h: «LD-BYTES» que falla siempre (vuelve sin acarreo): en
;     Hispa-Spectrum la carga rápida para el procesador antes de esa
;     instrucción y lo hace ella;
;   - al encender: la pantalla en blanco, el borde blanco y, si hay cinta,
;     un cargador propio: la cabecera (17 octetos, bandera 00h) y el bloque
;     (bandera FFh) a la dirección de su cabecera, y salta allí. Sin cinta,
;     se queda esperando (borde blanco); si falla, borde rojo.
;  La versión de 128K (zx_rom0.s) solo pasa a esta (la ROM 1) y sigue en 0008h.
; =============================================================================
        .org $0000
        di
        jp arranque
        .pad $0008
        jp arranque                 ; (desde la ROM 0 del 128K de prueba)

        .pad $0038
        push hl
        ld hl,($5C78)
        inc hl
        ld ($5C78),hl
        pop hl
        ei
        ret

        .pad $0066
        retn

        .pad $0556
ld_bytes:
        and a                       ; sin acarreo: no se ha cargado
        ret

arranque:
        ld sp,$7FF0
        im 1
        ld a,7
        out ($FE),a
        ld hl,$4000                 ; la imagen, a cero
        ld de,$4001
        ld bc,$17FF
        ld (hl),0
        ldir
        ld hl,$5800                 ; los atributos: papel blanco, tinta negra
        ld de,$5801
        ld bc,$02FF
        ld (hl),$38
        ldir
        ld hl,0
        ld ($5C78),hl
        ei
        ; la cabecera
        ld ix,$5B00
        ld de,17
        xor a
        scf
        call ld_bytes
        jr nc,espera
        ; el bloque, a la dirección de la cabecera (13-14), de su largo (11-12)
        ld ix,($5B0D)
        ld de,($5B0B)
        ld a,$FF
        scf
        call ld_bytes
        jr nc,falla
        ld hl,($5B0D)
        jp (hl)
falla:
        ld a,2
        out ($FE),a
espera:
        halt
        jr espera

        .pad $4000
