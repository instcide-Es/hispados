; TECLAECO.COM - para las pruebas del teclado español (tests/run_teclado_es_tests.sh)
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
; Lee teclas por INT 16h AH=00h hasta Intro y escribe, de cada una, su código
; de exploración y su carácter en hexadecimal («27:A4 ...»); al final,
; «TECLAECO-FIN». Con V (TECLAECO V) pide antes a TECLADO las letras de Hispa
; Ventanas (INT 2Fh AX=AD82h BL=1: el euro, AltGr+E, sale como F4h) y al
; acabar lo deja como estaba (BL=0).
        cpu 386
        bits 16
        org 100h
        mov si, 81h
.arg:   lodsb
        cmp al, 13
        je .leer
        or al, 20h
        cmp al, 'v'
        jne .arg
        mov byte [vent], 1
        mov ax, 0AD82h
        mov bl, 1
        int 2Fh
.leer:  mov dx, t_ini
        mov ah, 9
        int 21h
.otra:  xor ah, ah
        int 16h
        cmp al, 13
        je .fin
        push ax
        mov al, ah
        call hex
        mov dl, ':'
        mov ah, 2
        int 21h
        pop ax
        call hex
        mov dl, ' '
        mov ah, 2
        int 21h
        jmp .otra
.fin:   cmp byte [vent], 0
        je .f2
        mov ax, 0AD82h
        xor bl, bl
        int 2Fh
.f2:    mov dx, t_fin
        mov ah, 9
        int 21h
        mov ax, 4C00h
        int 21h
; AL -> dos cifras hexadecimales
hex:    push ax
        shr al, 4
        call .c
        pop ax
        and al, 0Fh
.c:     add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:     mov dl, al
        mov ah, 2
        int 21h
        ret
vent    db 0
t_ini   db 'TECLAECO: $'
t_fin   db 13, 10, 'TECLAECO-FIN', 13, 10, '$'
