; XMSH0.COM - (auditoría 05/12/2026, D2; los bordes y el testigo, tras
; DeepSeek) XMS 0Bh (mover) con el handle 0 (la memoria convencional, seg:desp)
; y una longitud que se pasa del primer mega y la HMA (10FFF0h):
;  d1    destino 9000:0000, 1 MB (hasta 190000h): error A6h, y el testigo que
;        hay en 9000:0000 sigue ahí (antes se copiaba entero, por encima de la
;        HMA y del primer EMB, y se colgaba)
;  borde destino FFFF:0000, 64 KB (justo hasta 10FFF0h): vale (la HMA es
;        memoria a la que el procesador llega: XMS 3.0 lo permite con el handle 0)
;  pasa  destino FFFF:0000, 64 KB + 2: error A6h
;  orig  origen 9000:0000, 1 MB: error A4h
; Escribe «XMSH0: d1=A,BL borde=A,BL pasa=A,BL orig=A,BL testigo=SI|NO» y
; «XMSH0-FIN» (A, el AX de 0Bh: 1 vale, 0 no).
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov ax, 4300h                   ; ¿hay XMS?
        int 2Fh
        cmp al, 80h
        jne .nada
        mov ax, 4310h
        int 2Fh
        mov [xms], bx
        mov [xms + 2], es
        mov ah, 09h                     ; un EMB de 1 MB (el otro lado)
        mov dx, 1024
        call far [xms]
        test ax, ax
        jz .nada
        mov [h], dx
        mov ax, 9000h                   ; el testigo, en 9000:0000
        mov es, ax
        mov dword [es:0], 'TEST'
        push cs
        pop es
        ; d1: EMB -> 9000:0000, 1 MB
        mov dword [m_len], 100000h
        mov ax, [h]
        mov [m_sh], ax
        mov dword [m_so], 0
        mov word [m_dh], 0
        mov dword [m_do], 90000000h
        mov di, r_d1
        call mueve
        ; borde: EMB -> FFFF:0000, 64 KB
        mov dword [m_len], 10000h
        mov dword [m_do], 0FFFF0000h
        mov di, r_borde
        call mueve
        ; pasa: 64 KB + 2
        mov dword [m_len], 10002h
        mov di, r_pasa
        call mueve
        ; orig: 9000:0000 -> EMB, 1 MB
        mov dword [m_len], 100000h
        mov word [m_sh], 0
        mov dword [m_so], 90000000h
        mov ax, [h]
        mov [m_dh], ax
        mov dword [m_do], 0
        mov di, r_orig
        call mueve
        mov ah, 0Ah                     ; soltar el EMB
        mov dx, [h]
        call far [xms]
        mov ax, 9000h
        mov es, ax
        cmp dword [es:0], 'TEST'
        push cs
        pop es
        jne .roto
        mov word [r_test], 'SI'
.roto:  mov dx, t_res
        jmp .fin
.nada:  mov dx, t_nada
.fin:   mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h

; 0Bh con «mover»; «A,BL» en DI
mueve:  push di
        mov ah, 0Bh
        mov si, mover
        call far [xms]
        pop di
        add al, '0'
        mov [di], al
        mov ah, bl
        add di, 2
        mov cx, 2
.h:     rol ax, 4
        push ax
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     mov [di], al
        inc di
        pop ax
        loop .h
        ret

xms     dd 0
h       dw 0
mover:
m_len   dd 0
m_sh    dw 0
m_so    dd 0
m_dh    dw 0
m_do    dd 0
t_res   db 13, 10, "XMSH0: d1="
r_d1    db "?,?? borde="
r_borde db "?,?? pasa="
r_pasa  db "?,?? orig="
r_orig  db "?,?? testigo="
r_test  db "NO", 13, 10, "XMSH0-FIN", 13, 10, "$"
t_nada  db 13, 10, "XMSH0: no hay XMS o no da el EMB", 13, 10, "XMSH0-FIN", 13, 10, "$"
