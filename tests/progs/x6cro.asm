; X6CRO.COM - (auditoría 02/12/2026, K4) 6Ch «sustituir» (DX=0012h) sobre
; RO.TXT, que es de solo lectura: escribe «X6C: CF=n AX=nnnn».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 0x100
        mov ax, 0x6C00
        xor bx, bx
        xor cx, cx
        mov dx, 0x0012
        mov si, nombre
        int 0x21
        mov byte [m_cf], '0'
        jnc .b
        mov byte [m_cf], '1'
.b:
        mov di, m_ax
        mov cx, 4
.h:
        rol ax, 4
        push ax
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .d
        add al, 7
.d:
        mov [di], al
        inc di
        pop ax
        loop .h
        mov dx, msg
        mov ah, 9
        int 0x21
        mov ax, 0x4C00
        int 0x21
nombre  db "RO.TXT", 0
msg     db "X6C: CF="
m_cf    db "?"
        db " AX="
m_ax    db "????", 13, 10, "$"
