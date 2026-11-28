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
        ; los de delante y detrás, intactos: «GUARDAS BIEN»
        cmp byte [buf-1], 0x5A
        jne .mal
        cmp byte [buf+4*2352], 0xA5
        jne .mal
        mov dx, m_bien
        mov ah, 9
        int 0x21
.mal:
        mov ax, 0x4C00
        int 0x21
m_bien  db "GUARDAS BIEN", 13, 10, "$"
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
        db 0x5A                     ; (lo de delante: no se tiene que tocar)
; a propósito en una dirección IMPAR: la DMA de AHCI solo va a las pares
; (HSPCD la hace un octeto antes y los sube; en el ASUS, sin eso, el canal Q
; salía imposible y el equipo se colgaba)
buf     times 4 * 2352 db 0
        db 0xA5                     ; (ni lo de detrás)
