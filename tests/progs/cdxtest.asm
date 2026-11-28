; CDXTEST.COM - pregunta por la interfaz de MSCDEX (INT 2Fh 15xxh), como
; los juegos y los instaladores, y escribe lo que contesta:
;   1500 BX CX        (cuántas letras de CD y la primera: 0 = A:)
;   150C BX           (la versión)
;   150D l1 l2...     (las letras)
;   1501 s1 s2...     (la subunidad de cada una)
;   150B L AX BX      (¿es CD la letra L? AX ≠ 0 y BX = ADAD), de cada una
;   1508 L CF AX "CD001" (leer el sector 16 de L: el descriptor)
; y al final las dos de A:, que no es un CD (AX = 0; CF y AX = 15).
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
        mov si, letras
        mov cx, [n]
.l:     lodsb
        add al, 'A'
        call putc
        loop .l
        call crlf
        ; 1501h: la subunidad de cada una (con HSPCD y HSPCDX a la vez, las
        ; dos listas en el mismo orden)
        mov ax, 0x1501
        mov bx, lista
        int 0x2F
        mov dx, m1501
        call puts
        mov si, lista
        mov cx, [n]
.u:     mov al, [si]
        add al, '0'
        call putc
        add si, 5
        loop .u
        call crlf
        ; 150Bh y 1508h de cada letra (y de A:, que no es CD)
        mov si, letras
        mov cx, [n]
.cada:  push cx
        push si
        movzx ax, byte [si]
        mov [pri], ax
        call una
        pop si
        pop cx
        inc si
        loop .cada
        mov word [pri], 0
        call una
.fin:
        mov ax, 0x4C00
        int 0x21
; 150Bh y 1508h de la letra [pri]
una:
        mov ax, 0x150B
        mov cx, [pri]
        int 0x2F
        push bx
        mov dx, m150b
        call puts
        push ax
        mov al, [pri]
        add al, 'A'
        call putc
        call espacio
        pop ax
        call hex16
        call espacio
        pop ax
        call hex16
        call crlf
        mov dword [buf+1], '----'
        mov byte [buf+5], '-'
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
        mov al, [pri]
        add al, 'A'
        call putc
        call espacio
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
        ret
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
m1501   db "1501 $"
m1508   db "1508 $"
n       dw 0
pri     dw 0
cf      db 0
letras  times 26 db 0
lista   times 26*5 db 0
buf     times 2048 db 0
