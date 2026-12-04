; INT10LIM.COM - (auditoría 02/12/2026) los límites de INT 10h de HispaBIOS:
; AH=02h con la fila y la columna fuera de la pantalla (200, 200) tiene que
; quedar dentro (24, 79: «CURSOR=18,4F»); AH=0Eh escribe ahí (antes, fuera del
; texto: la EBDA y la BIOS); AH=06h con la ventana al revés no hace nada (antes
; el alto y el ancho daban la vuelta). Acaba con «INT10-BIEN».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov ah, 02h                     ; el cursor, fuera
        xor bh, bh
        mov dx, 0C8C8h
        int 10h
        mov ah, 03h                     ; y leerlo
        xor bh, bh
        int 10h
        mov [pos], dx
        mov ax, 0E58h                   ; una «X» donde esté
        xor bx, bx
        int 10h
        mov ax, 0601h                   ; la ventana al revés: (24,24) a (0,0)
        mov bh, 07h
        mov cx, 1818h
        xor dx, dx
        int 10h
        mov ah, 02h                     ; el cursor, a un sitio normal
        xor bh, bh
        mov dx, 0500h
        int 10h
        mov dx, t_cur
        mov ah, 09h
        int 21h
        mov al, [pos + 1]
        call hex
        mov dl, ','
        mov ah, 02h
        int 21h
        mov al, [pos]
        call hex
        mov dx, t_fin
        mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h

hex:    push ax
        shr al, 4
        call cifra
        pop ax
        and al, 0Fh
cifra:  add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     mov dl, al
        mov ah, 02h
        int 21h
        ret

pos     dw 0
t_cur   db 13, 10, 'CURSOR=$'
t_fin   db 13, 10, 'INT10-BIEN', 13, 10, '$'
