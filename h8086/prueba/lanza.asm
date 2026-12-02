; =============================================================================
;  LANZA.COM - (0.18) lanza «A:\COMMAND.COM /C» con lo que se le pasa (como
;  el system() de C) y, a la vuelta, escribe «LANZA: vuelve, código NN».
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        org 0x100
        mov sp, pila_fin
        mov bx, (pila_fin - $$ + 0x100 + 15) / 16
        mov ah, 0x4A                ; lo demás, para el que se lanza
        int 0x21
        ; la cola: « /C » y lo que nos han pasado
        mov si, 0x81
        mov di, cola + 1
        mov ax, '/C'                ; (NASM: «/» en AL, «C» en AH)
        mov byte [di], ' '
        mov [di+1], ax
        add di, 3
        xor cx, cx
        mov cl, [0x80]
        rep movsb
        mov byte [di], 0x0D
        mov ax, di
        sub ax, cola + 1
        mov [cola], al
        mov [pb_cola+2], cs
        mov [pb_f1+2], cs
        mov [pb_f2+2], cs
        mov dx, comspec
        mov bx, pblq
        mov ax, 0x4B00
        int 0x21
        jc .mal
        mov ah, 0x4D
        int 0x21
        jmp short .pon
.mal:
        mov al, 0xEE
.pon:
        xor ah, ah
        mov bl, 10
        div bl
        add ax, 0x3030
        mov [m_n], ax
        mov dx, mensaje
        mov ah, 9
        int 0x21
        mov ax, 0x4C00
        int 0x21
comspec db "A:\COMMAND.COM", 0
mensaje db 13, 10, "LANZA: vuelve, código "
m_n     dw 0
        db 13, 10, "$"
pblq    dw 0
pb_cola dw cola, 0
pb_f1   dw 0x5C, 0
pb_f2   dw 0x6C, 0
cola    times 130 db 0
        times 256 db 0
pila_fin:
