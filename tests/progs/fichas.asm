; FICHAS.COM - (auditoría 05/12/2026, K7; el N5 de Hispa-8086) abre X.TXT
; hasta que no quedan handles; entonces crea (3Ch) Y.TXT, que ya tiene algo:
; tiene que dar el error 4 SIN vaciarlo antes. Y 5Ah (temporal) en la misma
; carpeta: el error 4 sin dejar un archivo creado y sin abrir.
; Escribe «FICHAS: 3Ch=CF,AX 5Ah=CF,AX» y «FICHAS-FIN».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov cx, 70                      ; (más de los que caben)
.abre:  push cx
        mov ax, 3D00h
        mov dx, x_txt
        int 21h
        pop cx
        jc .lleno
        loop .abre
.lleno: mov ah, 3Ch
        xor cx, cx
        mov dx, y_txt
        int 21h
        mov di, m_3c
        call apunta
        mov ah, 5Ah
        xor cx, cx
        mov dx, carpeta
        int 21h
        mov di, m_5a
        call apunta
        mov dx, mensaje
        mov ah, 09h
        int 21h
        mov ax, 4C00h                   ; (al acabar, el núcleo cierra lo abierto)
        int 21h

; CF y AX de la llamada -> «C,XXXX» en DI
apunta: mov byte [di], '0'
        jnc .s
        mov byte [di], '1'
.s:     add di, 2
        mov cx, 4
.d:     rol ax, 4
        push ax
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe .c
        add al, 7
.c:     mov [di], al
        inc di
        pop ax
        loop .d
        ret

x_txt   db "X.TXT", 0
y_txt   db "Y.TXT", 0
carpeta db "B:\", 0
        times 13 db 0                   ; (5Ah pone ahí el nombre)
mensaje db 13, 10, "FICHAS: 3Ch="
m_3c    db "C,XXXX 5Ah="
m_5a    db "C,XXXX", 13, 10, "FICHAS-FIN", 13, 10, "$"
