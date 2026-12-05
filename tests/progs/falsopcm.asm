; FALSOPCM.SYS - (auditoría 05/12/2026, D3) un controlador que contesta a
; INT 2Fh AX=DD00h como HSPPCM (AL=FFh, BX=«HP», ES:DI = su información, con
; la ventana de memoria en +12, I_MEMSEG) y dice que su ventana es D000h. Para
; probar que HSPEMM, cargado después, la deja fuera de la memoria superior y
; del marco (en QEMU no hay controladora PCMCIA: HSPPCM no se queda).
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 0
        dd -1
        dw 0x8000                       ; de caracteres
        dw estrategia
        dw interrupcion
        db "FALSOPC$"

peticion dd 0
viejo2f  dd 0
info     times 12 db 0
         dw 0xD000                      ; I_MEMSEG: la ventana
         times 20 db 0

estrategia:
        mov [cs:peticion], bx
        mov [cs:peticion + 2], es
        retf

int2f:
        cmp ax, 0xDD00
        jne .otro
        mov al, 0xFF
        mov bx, 0x4850
        push cs
        pop es
        mov di, info
        iret
.otro:
        jmp far [cs:viejo2f]

residente_fin:

interrupcion:
        push ax
        push bx
        push dx
        push ds
        push es
        les bx, [cs:peticion]
        cmp byte [es:bx + 2], 0         ; INIT
        jne .hecho
        xor ax, ax
        mov ds, ax
        cli
        mov ax, [0x2F * 4]
        mov [cs:viejo2f], ax
        mov ax, [0x2F * 4 + 2]
        mov [cs:viejo2f + 2], ax
        mov word [0x2F * 4], int2f
        mov [0x2F * 4 + 2], cs
        sti
        mov word [es:bx + 0x0E], residente_fin
        mov [es:bx + 0x10], cs
        push cs
        pop ds
        mov dx, msg
        mov ah, 0x09
        int 0x21
.hecho:
        mov word [es:bx + 3], 0x0100
        pop es
        pop ds
        pop dx
        pop bx
        pop ax
        retf

msg     db "FALSOPCM: ventana de PCMCIA en D000", 13, 10, "$"
