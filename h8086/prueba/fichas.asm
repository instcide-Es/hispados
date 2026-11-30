; =============================================================================
;  FICHAS.COM - (auditoría vuelta 2, N5) abre X.TXT hasta que no quedan fichas;
;  entonces crea (3Ch) Y.TXT, que ya existe: tiene que dar el error 4 SIN
;  vaciarlo antes. Escribe «FICHAS: 3Ch=NN».
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        org 0x100
inicio:
        mov cx, 70                  ; (más que FILES= puede dar)
.abre:
        push cx
        mov ax, 0x3D00
        mov dx, x_txt
        int 0x21
        pop cx
        jc .lleno
        loop .abre
.lleno:
        mov ah, 0x3C
        xor cx, cx
        mov dx, y_txt
        int 0x21
        jc .e
        xor ax, ax
.e:
        mov bl, 10
        div bl
        add ax, 0x3030
        mov [m_n], ax
        mov dx, mensaje
        mov ah, 9
        int 0x21
        mov ax, 0x4C00              ; (al acabar, el núcleo cierra lo abierto)
        int 0x21
x_txt   db "X.TXT", 0
y_txt   db "Y.TXT", 0
mensaje db 13, 10, "FICHAS: 3Ch="
m_n     dw 0
        db 13, 10, "$"
