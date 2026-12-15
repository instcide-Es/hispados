; WINSIM.COM - hace de Windows 386 mejorado en dos veces, para probar los
; residentes que entran en modo protegido por su cuenta (HSPACPI, HSPWIFI):
;   WINSIM A   INT 2Fh AX=1605h y la rutina del gestor de memoria (HSPEMM)
;              que apaga el modo V86: el equipo sigue en modo real (como el
;              DOS de Windows antes de arrancar) y se cargan residentes.
;              La rutina se apunta en 0000:04F0h (zona entre programas).
;   WINSIM B   la misma rutina, para encender otra vez el modo V86 (como
;              cuando Windows corre), e INT 2Fh AX=1606h.
; Dice «WINSIM A: modo real» o «WINSIM B: modo V86», o «WINSIM: FALLO ...».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        cpu 386
        bits 16
        org 0x100
        mov si, 0x81
.a:
        lodsb
        cmp al, ' '
        je .a
        and al, 0xDF
        cmp al, 'A'
        je apagar
        cmp al, 'B'
        je encender
        mov si, m_uso
        jmp sale1

apagar:
        xor bx, bx
        mov es, bx
        xor si, si
        mov ds, si
        xor cx, cx
        xor dx, dx                  ; modo 386 mejorado
        mov di, 0x030A
        mov ax, 0x1605
        int 0x2F
        mov ax, ds
        push cs
        pop ds
        test cx, cx
        jnz .no
        mov bx, ax
        or bx, si
        jz .no
        push es
        xor bx, bx
        mov es, bx
        mov [es:0x4F0], si
        mov [es:0x4F2], ax
        pop es
        mov [cb], si
        mov [cb+2], ax
        cli
        xor ax, ax
        call far [cb]
        sti
        jc .no
        smsw ax
        test al, 1
        jnz .no
        mov si, m_a
        jmp sale0
.no:
        mov ax, 0x1606
        xor dx, dx
        int 0x2F
        mov si, m_fa
        jmp sale1

encender:
        xor bx, bx
        mov es, bx
        mov eax, [es:0x4F0]
        test eax, eax
        jz .no
        mov [cb], eax
        mov dword [es:0x4F0], 0
        cli
        mov ax, 1
        call far [cb]
        sti
        jc .no
        smsw ax
        test al, 1
        jz .no
        mov ax, 0x1606
        xor dx, dx
        int 0x2F
        mov si, m_b
        jmp sale0
.no:
        mov si, m_fb
        jmp sale1

sale0:
        call puts
        mov ax, 0x4C00
        int 0x21
sale1:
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
cb      dd 0
m_uso   db "WINSIM A | WINSIM B", 13, 10, 0
m_a     db "WINSIM A: modo real", 13, 10, 0
m_b     db "WINSIM B: modo V86", 13, 10, 0
m_fa    db "WINSIM: FALLO, no se apaga el modo V86", 13, 10, 0
m_fb    db "WINSIM: FALLO, no se enciende el modo V86", 13, 10, 0
