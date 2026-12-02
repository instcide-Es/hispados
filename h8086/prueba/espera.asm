; =============================================================================
;  ESPERA.COM - (0.18, Ctrl+C) lee teclas con 08h sin fin: solo se sale con
;  Ctrl+C. Escribe «ESPERA: empieza» al principio.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        org 0x100
        mov dx, m_emp
        mov ah, 9
        int 0x21
.c:
        mov ah, 8
        int 0x21
        jmp .c
m_emp   db 13, 10, "ESPERA: empieza", 13, 10, "$"
