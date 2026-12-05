; FICHAS2.COM - (auditoría 05/12/2026, K7; lo pidió DeepSeek) la SFT llena y
; la JFT con sitio: abre X.TXT con FCB (0Fh) hasta que no quedan entradas de
; la SFT; entonces 3Ch sobre Y2.TXT y 16h (crear con FCB) sobre Y3.TXT, que ya
; tienen algo: el error, y los dos COMO ESTABAN. Escribe «FICHAS2: 3Ch=C,XXXX
; 16h=XX» y «FICHAS2-FIN».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov cx, 60                      ; (más de las 40 de la SFT)
.abre:  push cx
        mov byte [fx + 18h], 0          ; (otro FCB cada vez: que no recicle el de antes)
        mov byte [fx + 19h], 0
        mov ah, 0Fh
        mov dx, fx
        int 21h
        pop cx
        cmp al, 0FFh
        je .lleno
        loop .abre
.lleno: mov ah, 3Ch
        xor cx, cx
        mov dx, y2
        int 21h
        mov di, m_3c
        call apunta
        mov ah, 16h
        mov dx, fy
        int 21h
        mov ah, al
        mov di, m_16
        call hex8
        mov dx, mensaje
        mov ah, 09h
        int 21h
        mov ax, 4C00h                   ; (al acabar, el núcleo suelta lo abierto con FCB)
        int 21h

apunta: mov byte [di], '0'
        jnc .s
        mov byte [di], '1'
.s:     add di, 2
        mov cx, 4
.d:     rol ax, 4
        push ax
        and al, 0Fh
        call cifra
        mov [di], al
        inc di
        pop ax
        loop .d
        ret
hex8:   mov al, ah
        shr al, 4
        call cifra
        mov [di], al
        mov al, ah
        and al, 0Fh
        call cifra
        mov [di + 1], al
        ret
cifra:  add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     ret

y2      db "Y2.TXT", 0
fx      db 0, "X       TXT"
        times 37 - 12 db 0
fy      db 0, "Y3      TXT"
        times 37 - 12 db 0
mensaje db 13, 10, "FICHAS2: 3Ch="
m_3c    db "C,XXXX 16h="
m_16    db "XX", 13, 10, "FICHAS2-FIN", 13, 10, "$"
