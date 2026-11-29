; =============================================================================
;  PRUEBA48 - (CONSOLAS) un programa nuestro para Hispa-Spectrum 48K
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;  Pinta (zx_comun.s) y suena por el altavoz: cada franja del borde, un
;  medio periodo de un tono de unos 2 kHz. Va en 8000h; zx_haz.py lo hace
;  .Z80 (versión 1, comprimido), .SNA y .TAP.
; =============================================================================
ESPERA      = 344                   ; 40 líneas de 224 ciclos, de 26 en 26
MEDIA       = 66                    ; media franja (4 líneas), de 13 en 13
SONIDO_A    = $10                   ; EAR arriba
SONIDO_B    = $00
        .org $8000
inicio:
        di
        ld sp,$BDFE
        call prepara
        ei
bucle:
        halt
        call franjas
        call lee
        jr bucle
        .include "zx_comun.s"
