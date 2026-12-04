; CDINIT0.COM - (auditoría 02/12/2026) INT 2Fh 1510h con la orden 0 (INIT)
; al primer CD (1500h): el código de INIT del controlador ya no está (se suelta
; al quedarse residente). Antes se saltaba ahí; ahora el estado tiene que ser
; 8103h («orden desconocida»). Escribe «ESTADO=xxxx» y «CDINIT-BIEN».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov ax, 1500h                   ; ¿cuántos CD y el primero?
        xor bx, bx
        int 2Fh
        test bx, bx
        jz .nada
        push cs
        pop es
        mov bx, pet
        mov ax, 1510h                   ; la petición, a esa letra (CX)
        int 2Fh
        mov dx, t_est
        mov ah, 09h
        int 21h
        mov ax, [pet + 3]
        push ax
        mov al, ah
        call hex
        pop ax
        call hex
        mov dx, t_fin
        mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h
.nada:  mov dx, t_nada
        mov ah, 09h
        int 21h
        mov ax, 4C01h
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

; la petición de INIT (23 octetos, como la del núcleo); estado a 0
pet     db 23, 0, 0
        dw 0
        times 18 db 0
t_est   db 13, 10, 'ESTADO=$'
t_fin   db 13, 10, 'CDINIT-BIEN', 13, 10, '$'
t_nada  db 13, 10, 'CDINIT: no hay ningun CD', 13, 10, '$'
