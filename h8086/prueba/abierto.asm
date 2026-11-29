; =============================================================================
;  ABIERTO.COM - (auditoría vuelta 2, R1) con X.TXT abierto, borrarlo (41h) y
;  renombrarlo (56h) tienen que dar el error 32 (como DOS con SHARE); cerrado,
;  se borra. Escribe «ABIERTO: 41h=NN 56h=NN; cerrado, 41h=NN».
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        org 0x100
inicio:
        mov ax, 0x3D00
        mov dx, x_txt
        int 0x21
        jc .no
        mov [h], ax
        mov ah, 0x41
        mov dx, x_txt
        int 0x21
        call codigo
        mov [m41], ax
        push ds
        pop es
        mov ah, 0x56
        mov dx, x_txt
        mov di, y_txt
        int 0x21
        call codigo
        mov [m56], ax
        mov ah, 0x3E
        mov bx, [h]
        int 0x21
        mov ah, 0x41
        mov dx, x_txt
        int 0x21
        call codigo
        mov [m41b], ax
        mov dx, mensaje
        jmp short .di
.no:
        mov dx, m_no
.di:
        mov ah, 9
        int 0x21
        mov ax, 0x4C00
        int 0x21
; CF y AX -> dos cifras decimales en AX («00» si no hay error)
codigo:
        jc .e
        xor ax, ax
.e:
        mov ah, 0
        mov bl, 10
        div bl
        add ax, 0x3030
        ret
x_txt   db "X.TXT", 0
y_txt   db "Y.TXT", 0
h       dw 0
mensaje db 13, 10, "ABIERTO: 41h="
m41     dw 0
        db " 56h="
m56     dw 0
        db "; cerrado, 41h="
m41b    dw 0
        db 13, 10, "$"
m_no    db "ABIERTO: no se abre X.TXT", 13, 10, "$"
