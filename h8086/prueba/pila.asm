; =============================================================================
;  PILA.COM - (auditoría vuelta 2, N11) con una pila pequeña (160 octetos, y
;  una marca justo debajo), escribe en DOSCAB1, que gasta 300 octetos de pila.
;  Si el núcleo llama al controlador sobre la pila del programa, la marca se
;  pisa; si lo llama sobre la suya, no. Dice «PILA: la marca, intacta» o
;  «PILA: la marca, PISADA».
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        org 0x100
inicio:
        cld
        mov di, marca               ; la marca: 64 octetos de 55h
        mov cx, 64
        mov al, 0x55
        rep stosb
        mov ax, 0x3D01              ; abrir DOSCAB1 para escribir
        mov dx, nombre
        int 0x21
        jc .no
        mov bx, ax
        cli
        mov [sp_viejo], sp
        mov sp, pila_fin            ; la pila pequeña, encima de la marca
        sti
        mov ah, 0x40
        mov cx, 3
        mov dx, nombre
        int 0x21
        cli
        mov sp, [sp_viejo]
        sti
        mov ah, 0x3E
        int 0x21
        mov si, marca
        mov cx, 64
.m:
        lodsb
        cmp al, 0x55
        jne .pisada
        loop .m
        mov dx, m_bien
        jmp short .di
.pisada:
        mov dx, m_mal
        jmp short .di
.no:
        mov dx, m_no
.di:
        mov ah, 9
        int 0x21
        mov ax, 0x4C00
        int 0x21
nombre  db "DOSCAB1", 0
m_bien  db 13, 10, "PILA: la marca, intacta", 13, 10, "$"
m_mal   db 13, 10, "PILA: la marca, PISADA", 13, 10, "$"
m_no    db "PILA: no se abre DOSCAB1", 13, 10, "$"
sp_viejo dw 0
marca   times 64 db 0
pila    times 160 db 0
pila_fin:
