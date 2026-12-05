; XMSH0.COM - (auditoría 05/12/2026, D2) XMS 0Bh (mover) con el destino en el
; handle 0 (la memoria convencional, seg:desp) y una longitud que se pasa del
; primer mega y la HMA: 1 MB desde 9000:0000 (hasta 190000h). Tiene que dar
; error (AX=0, BL=A6h: el desplazamiento del destino) sin escribir nada; antes
; se copiaba entero, por encima de la HMA y del primer EMB. Escribe
; «XMSH0: AX=XXXX BL=XX» y «XMSH0-FIN».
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
        mov ah, 09h                     ; un EMB de 1 MB
        mov dx, 1024
        call far [xms]
        test ax, ax
        jz .nada
        mov [m_h], dx                   ; el origen: ese EMB
        mov ah, 0Bh
        mov si, mover
        call far [xms]
        mov [r_ax], ax
        mov [r_bl], bl
        mov ah, 0Ah                     ; soltarlo
        mov dx, [m_h]
        call far [xms]
        mov ax, [r_ax]
        mov di, t_ax
        mov cx, 4
        call hex
        mov al, [r_bl]
        mov ah, al
        mov di, t_bl
        mov cx, 2
        call hex
        mov dx, t_res
        jmp .fin
.nada:  mov dx, t_nada
.fin:   mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h

; AX (con CX cifras, las de arriba primero) -> DI
hex:    rol ax, 4
        push ax
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     mov [di], al
        inc di
        pop ax
        loop hex
        ret

xms     dd 0
r_ax    dw 0
r_bl    db 0
mover   dd 100000h                      ; 1 MB
m_h     dw 0                            ; origen: el EMB, desde 0
        dd 0
        dw 0                            ; destino: el handle 0, 9000:0000
        dd 90000000h
t_res   db 13, 10, "XMSH0: AX="
t_ax    db "XXXX BL="
t_bl    db "XX", 13, 10, "XMSH0-FIN", 13, 10, "$"
t_nada  db 13, 10, "XMSH0: no hay XMS o no da el EMB", 13, 10, "XMSH0-FIN", 13, 10, "$"
