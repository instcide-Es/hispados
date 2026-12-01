; =============================================================================
;  ZX_ROM0 - (CONSOLAS) la ROM 0 de PRUEBA, FALSA, del 128K de Hispa-Spectrum
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;  Hecha aquí, solo para las pruebas (no es la del 128K): pone la ROM 1 (la
;  de zx_rom.s) y sigue allí, en 0008h.
; =============================================================================
        .org $0000
        di
        ld bc,$7FFD
        ld a,$10
        out (c),a                   ; (la siguiente instrucción ya es de la ROM 1: 0008h)
        .pad $0038
        ei
        ret
        .pad $0066
        retn
        .pad $4000
