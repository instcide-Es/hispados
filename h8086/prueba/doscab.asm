; =============================================================================
;  DOSCAB.SYS - (auditoría vuelta 2, N8) un controlador con DOS cabeceras: la
;  primera («DOSCAB1») se instala; la segunda («DOSCAB2») no (deja su tope
;  donde empieza el archivo). La memoria de la primera tiene que quedarse:
;  antes se daba a los programas (COMMAND.COM se cargaba encima) y al
;  escribir en DOSCAB1 se corría lo que hubiera ahí.
;  Al escribir en DOSCAB1 dice «DOSCAB1: me han escrito» (por la BIOS).
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        org 0
cab1:   dw cab2, 0                  ; la siguiente cabecera de este archivo
        dw 0x8000
        dw estrategia
        dw interrupcion1
        db "DOSCAB1 "
cab2:   dd -1
        dw 0x8000
        dw estrategia
        dw interrupcion2
        db "DOSCAB2 "
peticion    dd 0
estrategia:
        mov [cs:peticion], bx
        mov [cs:peticion+2], es
        retf
interrupcion1:
        push ax
        push bx
        push si
        push es
        les bx, [cs:peticion]
        mov word [es:bx+3], 0x0100
        mov al, [es:bx+2]
        test al, al
        jnz .n0
        mov word [es:bx+14], fin    ; iniciar: me quedo hasta el final
        mov [es:bx+16], cs
        jmp short .x
.n0:
        cmp al, 8
        jne .x
        ; (N11) gasta 300 octetos de pila, como algunos de verdad: con la
        ; pila del programa que escribe, se la pisaría
        push cx
        push di
        push es
        sub sp, 300
        mov di, sp
        push ss
        pop es
        mov cx, 300
        mov al, 0xAA
        cld
        rep stosb
        add sp, 300
        pop es
        pop di
        pop cx
        mov si, mensaje
.l:
        mov al, [cs:si]
        test al, al
        jz .x
        mov ah, 0x0E
        xor bx, bx
        int 0x10
        inc si
        jmp .l
.x:
        pop es
        pop si
        pop bx
        pop ax
        retf
interrupcion2:
        push bx
        push es
        les bx, [cs:peticion]
        mov word [es:bx+3], 0x0100
        cmp byte [es:bx+2], 0
        jne .x
        mov word [es:bx+14], 0      ; iniciar: no me instalo (el tope, donde empiezo)
        mov [es:bx+16], cs
.x:
        pop es
        pop bx
        retf
mensaje db 13, 10, "DOSCAB1: me han escrito", 13, 10, 0
fin:
