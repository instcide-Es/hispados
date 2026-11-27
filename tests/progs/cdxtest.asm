; CDXTEST.COM - pregunta por la interfaz de MSCDEX (INT 2Fh 15xxh), como
; los juegos y los instaladores, y escribe lo que contesta:
;   1500 BX CX        (cuántas letras de CD y la primera: 0 = A:)
;   150C BX           (la versión)
;   150D l1 l2...     (las letras)
;   150B AX BX        (¿es CD la primera? AX ≠ 0 y BX = ADAD)
;   1508 CF AX "CD001" (leer el sector 16 de la primera: el descriptor)
        org 0x100
        cpu 386
start:
        mov ax, 0x1500
        xor bx, bx
        int 0x2F
        mov [n], bx
        mov [pri], cx
        mov dx, m1500
        call puts
        mov ax, bx
        call hex16
        call espacio
        mov ax, cx
        call hex16
        call crlf
        cmp word [n], 0
        je .fin
        mov ax, 0x150C
        xor bx, bx
        int 0x2F
        mov dx, m150c
        call puts
        mov ax, bx
        call hex16
        call crlf
        mov ax, 0x150D
        push ds
        pop es
        mov bx, letras
        int 0x2F
        mov dx, m150d
        call puts
        mov al, [letras]
        add al, 'A'
        call putc
        call crlf
        mov ax, 0x150B
        mov cx, [pri]
        int 0x2F
        push bx
        mov dx, m150b
        call puts
        call hex16
        call espacio
        pop ax
        call hex16
        call crlf
        mov ax, 0x1508
        mov cx, [pri]
        push ds
        pop es
        mov bx, buf
        xor si, si
        mov di, 16
        mov dx, 1
        int 0x2F
        setc [cf]
        push ax
        mov dx, m1508
        call puts
        mov al, [cf]
        add al, '0'
        call putc
        call espacio
        pop ax
        call hex16
        call espacio
        mov si, buf+1
        mov cx, 5
.c:     lodsb
        call putc
        loop .c
        call crlf
.fin:
        mov ax, 0x4C00
        int 0x21
espacio:
        mov al, ' '
        jmp putc
crlf:
        mov al, 13
        call putc
        mov al, 10
putc:
        push dx
        push ax
        mov dl, al
        mov ah, 2
        int 0x21
        pop ax
        pop dx
        ret
puts:
        push ax
        mov ah, 9
        int 0x21
        pop ax
        ret
hex16:
        push ax
        mov al, ah
        call hex8
        pop ax
hex8:
        push ax
        shr al, 4
        call hex4
        pop ax
hex4:
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:     jmp putc
m1500   db "1500 $"
m150c   db "150C $"
m150d   db "150D $"
m150b   db "150B $"
m1508   db "1508 $"
n       dw 0
pri     dw 0
cf      db 0
letras  times 26 db 0
buf     times 2048 db 0
