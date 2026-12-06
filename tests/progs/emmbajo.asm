; EMMBAJO.COM - (auditoría del 02/12/2026, los BAJO de HSPEMM) las funciones
; que escriben en la memoria del programa no pasan del primer mega más la HMA
; (10FFF0h: más allá están el directorio de páginas y las tablas del monitor),
; y XMS 12h no encoge un bloque de memoria superior a 0 párrafos:
;  dd04  INT 67h AX=DD04h (los puertos para HSPDPMI, hasta 54 octetos) con
;        ES:DI = FFFF:FFF0: error A3h (antes, 00h)
;  dd03  INT 67h AX=DD03h (dónde anotar un canal de DMA: 13 octetos) con
;        ES:DI = FFFF:FFF8: error A3h (antes, 00h: lo anotaba y escribía allí)
;  vds   INT 4Bh AX=8103h (bloquear) con la DDS en FFFF:FFF4 (la dirección
;        física, en +0Ch, caería en 10FFF0h): CF=1 y AL=07h (antes, CF=0)
;  5b01  INT 67h AX=5B01h (el puntero del contexto alternativo, 16 octetos)
;        con ES:DI = FFFF:FFF8: error A3h (antes, 00h; y 5B00h escribía allí)
;  5b00  INT 67h AX=5B00h después: 00h (no hay puntero puesto)
;  x12   XMS 12h con BX = 0 sobre un bloque de memoria superior: AX=0, BL=B2h
;        (antes, AX=1: la entrada quedaba en uso con 0 párrafos y su
;        memoria, libre para otro)
;  x11   XMS 11h (soltarlo) después: AX=1
; Escribe «EMMBAJO: dd04=AH dd03=AH vds=CF,AL 5b01=AH 5b00=AH x12=AX,BL
; x11=AX» y «EMMBAJO-FIN». Va con HSPXMS y HSPEMM (y A20 encendida, para que
; FFFF:xxxx sea la HMA y no lo de abajo).
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        cpu 386
        org 100h
        mov ax, 4300h                   ; ¿hay XMS?
        int 2Fh
        cmp al, 80h
        jne .nada
        mov ax, 4310h
        int 2Fh
        mov [xms], bx
        mov [xms + 2], es
        push cs
        pop es
        mov ah, 05h                     ; A20 encendida (local)
        call far [xms]
        ; dd04
        mov ax, 0FFFFh
        mov es, ax
        mov di, 0FFF0h
        mov ax, 0DD04h
        int 67h
        push cs
        pop es
        mov al, ah
        mov di, r_dd04
        call hx
        ; dd03: el canal 1
        mov ax, 0FFFFh
        mov es, ax
        mov di, 0FFF8h
        mov bx, 1
        mov ax, 0DD03h
        int 67h
        push cs
        pop es
        mov al, ah
        mov di, r_dd03
        call hx
        xor di, di                      ; (y fuera otra vez: ES:DI = 0)
        mov es, di
        mov bx, 1
        mov ax, 0DD03h
        int 67h
        push cs
        pop es
        ; vds: la DDS en FFFF:FFF4 (tamaño 200h, 0000:1000; +0Ah, 0)
        mov ax, 0FFFFh
        mov es, ax
        mov di, 0FFF4h
        mov dword [es:di], 200h
        mov dword [es:di + 4], 1000h
        mov word [es:di + 8], 0
        mov word [es:di + 0Ah], 0
        xor dx, dx
        mov ax, 8103h
        stc
        int 4Bh
        push cs
        pop es
        mov ah, '0'
        adc ah, 0
        mov [r_vds], ah
        mov di, r_vds + 2
        call hx
        ; 5b01 y 5b00
        mov ax, 0FFFFh
        mov es, ax
        mov di, 0FFF8h
        mov dword [es:di], 0FFFFFFFFh   ; (sin mapear, lo que se ve de ello)
        mov dword [es:di + 4], 0FFFFFFFFh
        xor bx, bx
        mov ax, 5B01h
        int 67h
        push cs
        pop es
        mov al, ah
        mov di, r_5b01
        call hx
        mov ax, 5B00h
        int 67h
        push cs
        pop es
        push ax
        xor di, di                      ; el puntero, a 0 otra vez
        mov es, di
        xor bx, bx
        mov ax, 5B01h
        int 67h
        push cs
        pop es
        pop ax
        mov al, ah
        mov di, r_5b00
        call hx
        ; x12 y x11: un bloque de memoria superior de 10h párrafos
        mov ah, 10h
        mov dx, 10h
        call far [xms]
        test ax, ax
        jz .sinumb
        mov [umb], bx
        mov ah, 12h
        mov dx, [umb]
        xor bx, bx
        call far [xms]
        add al, '0'
        mov [r_x12], al
        mov al, bl
        mov di, r_x12 + 2
        call hx
        mov ah, 11h
        mov dx, [umb]
        call far [xms]
        add al, '0'
        mov [r_x11], al
.sinumb:
        mov ah, 06h                     ; A20 como estaba
        call far [xms]
        mov dx, t_res
        jmp .fin
.nada:  mov dx, t_nada
.fin:   mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h

; AL -> dos cifras hexadecimales en DI
hx:     push ax
        shr al, 4
        call .c
        pop ax
        and al, 0Fh
.c:     add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     mov [di], al
        inc di
        ret

xms     dd 0
umb     dw 0
t_res   db 13, 10, "EMMBAJO: dd04="
r_dd04  db "?? dd03="
r_dd03  db "?? vds="
r_vds   db "?,?? 5b01="
r_5b01  db "?? 5b00="
r_5b00  db "?? x12="
r_x12   db "?,?? x11="
r_x11   db "?", 13, 10, "EMMBAJO-FIN", 13, 10, "$"
t_nada  db 13, 10, "EMMBAJO: no hay XMS", 13, 10, "EMMBAJO-FIN", 13, 10, "$"
