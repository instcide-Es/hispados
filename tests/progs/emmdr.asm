; EMMDR.COM - los registros de depuración y CR0 desde el modo V86 (HSPEMM
; los emula en el anillo 0). Cada caso, solo (si el monitor se para, no hay
; más):
;   EMMDR G   DR7 con GD (bit 13) y luego leer DR6: con GD puesto, el MOV
;             DRn del propio monitor daba #DB en el anillo 0
;   EMMDR B   un punto de parada de escritura (DR0/DR7) sobre un búfer del
;             programa, y que lo escriba el monitor (EMS 4Eh: el mapa de
;             páginas en ES:DI): #DB en el anillo 0
;   EMMDR N   CR0 con NW y sin CD (no válido: #GP en el anillo 0)
; Si sigue, dice «EMMDR x: sigue»; antes, el monitor se paraba con «error
; interno del monitor».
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
        mov [m_sig+6], al
        cmp al, 'G'
        je t_gd
        cmp al, 'B'
        je t_bp
        cmp al, 'N'
        je t_nw
        mov si, m_uso
        call puts
        mov ax, 0x4C01
        int 0x21

t_gd:
        mov eax, 0x2000             ; GD
        mov dr7, eax
        mov eax, dr6
        xor eax, eax
        mov dr7, eax
        jmp sigue

t_bp:
        xor eax, eax
        mov ax, cs
        shl eax, 4
        add eax, mapa
        mov dr0, eax
        mov eax, 0x000D0001         ; L0, escritura (01b), 4 octetos (11b)
        mov dr7, eax
        push cs
        pop es
        mov di, mapa
        mov ax, 0x4E00              ; el mapa de páginas, en ES:DI (lo escribe el monitor)
        int 0x67
        xor eax, eax
        mov dr7, eax
        jmp sigue

t_nw:
        mov eax, cr0
        and eax, ~0x40000000        ; sin CD
        or eax, 0x20000000          ; con NW
        mov cr0, eax
        mov eax, cr0
        and eax, ~0x20000000
        mov cr0, eax
        jmp sigue

sigue:
        mov si, m_sig
        call puts
        mov ax, 0x4C00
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
m_uso   db "EMMDR G | B | N", 13, 10, 0
m_sig   db "EMMDR x: sigue", 13, 10, 0
        align 4
mapa    times 256 db 0
