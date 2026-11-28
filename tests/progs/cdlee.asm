; =============================================================================
;  CDLEE.COM - (para las pruebas) READ LONG por MSCDEX (INT 2Fh AX=1510h):
;  lee en crudo (2352 octetos por sector) 4 sectores desde el 16 de la
;  primera unidad de CD y los guarda en RAW.BIN; y en cocido (2048) el 16
;  en COCIDO.BIN. Las pruebas comparan con la imagen (tests/run_cdmusica_tests.sh).
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 386
        org 0x100
        mov ax, 0x1500
        xor bx, bx
        int 0x2F
        mov [letra], cl
        ; en crudo
        mov byte [pet+0x18], 1
        mov word [pet+0x12], 4
        call lee
        mov dx, n_raw
        mov cx, 4 * 2352
        call guarda
        ; en cocido
        mov byte [pet+0x18], 0
        mov word [pet+0x12], 1
        call lee
        mov dx, n_coc
        mov cx, 2048
        call guarda
        mov ax, 0x4C00
        int 0x21
lee:
        mov byte [pet], 0x1B
        mov byte [pet+2], 128
        mov byte [pet+0x0D], 0
        mov word [pet+0x0E], buf
        mov [pet+0x10], cs
        mov dword [pet+0x14], 16
        mov bx, pet
        movzx cx, byte [letra]
        mov ax, 0x1510
        int 0x2F
        mov ax, [pet+3]
        call hex
        ret
guarda:
        push cx
        xor cx, cx
        mov ah, 0x3C
        int 0x21
        pop cx
        mov bx, ax
        mov dx, buf
        mov ah, 0x40
        int 0x21
        mov ah, 0x3E
        int 0x21
        ret
hex:
        mov cx, 4
.l:     rol ax, 4
        push ax
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .d
        add al, 7
.d:     mov dl, al
        mov ah, 2
        int 0x21
        pop ax
        loop .l
        mov dl, ' '
        mov ah, 2
        int 0x21
        ret
letra   db 0
n_raw   db "A:\RAW.BIN", 0
n_coc   db "A:\COCIDO.BIN", 0
pet     times 32 db 0
        align 16
buf     times 4 * 2352 db 0
