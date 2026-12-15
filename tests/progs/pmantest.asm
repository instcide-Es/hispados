; PMANTEST.COM - prueba del IOCTL de entrada de HSPPMAN.SYS (PROTMAN$)
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; 1. INT 21h 4402h con CX = 2 (menos que el bloque de 14 octetos): el driver
;    no debe escribir detrás de lo pedido (centinela intacto) y la llamada
;    vuelve con error.
; 2. La misma consulta (GetProtocolManagerInfo) con CX = 14 sigue yendo.
        cpu 386
        bits 16
        org 0x100
        mov dx, s_pm
        mov ax, 0x3D02
        int 0x21
        jc .noabre
        mov [h], ax
        ; 1) cuenta corta
        mov di, blq
        mov cx, 32
        mov al, 0xA5
        rep stosb
        mov word [blq], 1               ; GetProtocolManagerInfo
        mov ax, 0x4402
        mov bx, [h]
        mov cx, 2
        mov dx, blq
        int 0x21
        setc [cf1]
        mov si, blq+2                   ; ¿el centinela sigue entero?
        mov cx, 30
.c1:
        lodsb
        cmp al, 0xA5
        jne .pisado
        loop .c1
        cmp byte [cf1], 0
        je .sinerr
        mov si, m_c_ok
        call puts
        jmp .t2
.pisado:
        mov si, m_c_pis
        call puts
        jmp .t2
.sinerr:
        mov si, m_c_ce
        call puts
.t2:
        ; 2) cuenta de 14: contesta
        mov word [blq], 1
        mov word [blq+2], 0xFFFF
        mov ax, 0x4402
        mov bx, [h]
        mov cx, 14
        mov dx, blq
        int 0x21
        jc .f2
        cmp word [blq+2], 0
        jne .f2
        cmp word [blq+12], 0x0102
        jne .f2
        mov si, m_n_ok
        call puts
        jmp .fin
.f2:
        mov si, m_n_f
        call puts
.fin:
        mov bx, [h]
        mov ah, 0x3E
        int 0x21
        mov si, m_vivo
        call puts
        mov ax, 0x4C00
        int 0x21
.noabre:
        mov si, m_noab
        call puts
        mov ax, 0x4C01
        int 0x21

puts:
        lodsb
        test al, al
        jz .r
        mov dl, al
        mov ah, 2
        int 0x21
        jmp puts
.r:
        ret

s_pm    db "PROTMAN$", 0
m_noab  db "PMANTEST: no se abre PROTMAN$", 13, 10, 0
m_c_ok  db "PMANTEST cuenta corta: OK", 13, 10, 0
m_c_pis db "PMANTEST cuenta corta: FALLO, pisa detras del bufer", 13, 10, 0
m_c_ce  db "PMANTEST cuenta corta: FALLO, sin error", 13, 10, 0
m_n_ok  db "PMANTEST cuenta de 14: OK", 13, 10, 0
m_n_f   db "PMANTEST cuenta de 14: FALLO", 13, 10, 0
m_vivo  db "PMANTEST: sigue vivo", 13, 10, 0
h       dw 0
cf1     db 0
blq     times 32 db 0
