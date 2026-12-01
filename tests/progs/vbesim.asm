; =============================================================================
;  VBESIM - (pruebas) la VBE 1.2 del Compaq Armada 1130T (Cirrus GD-7548)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Residente que se pone delante de la BIOS de vídeo de QEMU y contesta como
;  la del Armada (tests/progs/armada_vbemodos.bin: lo que sacó EQUIPO en el
;  portátil de Carlos): 4F00h dice VBE 1.2, 960 KB y sus 9 modos; 4F01h da
;  los 256 octetos de cada uno (ninguno con marco lineal, ventana de 64 KB
;  con granularidad de 4 KB); 4F15h, sin EDID. Poner el modo (4F02h) va a la
;  BIOS de verdad (los números de VESA son los mismos en la Cirrus y en la
;  «std» de QEMU) y 4F05h, también, pasando la posición de la ventana de la
;  granularidad del Armada a la de la BIOS de verdad.
;  Uso: VBESIM (queda residente). Para run_cirrus_tests.sh.
; =============================================================================
        org 0x100
        jmp instalar

NMODOS      equ 9
ant10       dd 0
gran_real   dw 64                   ; KB (la de la BIOS de verdad)
GRAN_SIM    equ 4                   ; KB (la del Armada)
oem         db "Cirrus Logic GD-7548 VGA", 0
lista       dw 0x0102, 0x0103, 0x0100, 0x0101, 0x0111, 0x0114, 0x0110, 0x0113, 0x0102, 0xFFFF
modos:      incbin "armada_vbemodos.bin"

int10:
        cmp ax, 0x4F00
        je .f00
        cmp ax, 0x4F01
        je .f01
        cmp ax, 0x4F15
        je .no
        cmp ax, 0x4F05
        je .f05
.sigue:
        jmp far [cs:ant10]
.no:
        mov ax, 0x014F
        iret
.f00:
        push cx
        push di
        push ax
        mov cx, 256
        xor ax, ax
        cld
        rep stosw
        pop ax
        pop di
        pop cx
        mov dword [es:di], 'VESA'
        mov word [es:di+4], 0x0102
        mov word [es:di+6], oem
        mov [es:di+8], cs
        mov word [es:di+0x0E], lista
        mov [es:di+0x10], cs
        mov word [es:di+0x12], 15   ; 960 KB
        mov ax, 0x004F
        iret
.f01:
        push si
        push cx
        push di
        push ds
        push cs
        pop ds
        mov si, modos
        mov ax, NMODOS
.b:
        cmp [si], cx
        je .hay
        add si, 258
        dec ax
        jnz .b
        pop ds
        pop di
        pop cx
        pop si
        jmp .no
.hay:
        add si, 2
        mov cx, 128
        cld
        rep movsw
        pop ds
        pop di
        pop cx
        pop si
        mov ax, 0x004F
        iret
.f05:
        test bh, bh
        jnz .sigue                  ; (leerla: no hace falta)
        push ax
        push bx
        mov ax, dx                  ; DX * 4 / la de verdad
        mov bx, GRAN_SIM
        mul bx
        div word [cs:gran_real]
        mov dx, ax
        pop bx
        pop ax
        jmp .sigue

instalar:
        mov ax, 0x4F01              ; la granularidad de verdad (modo 101h)
        mov cx, 0x0101
        mov di, buf
        int 0x10
        cmp ax, 0x004F
        jne .g
        mov ax, [buf+4]
        test ax, ax
        jz .g
        mov [gran_real], ax
.g:
        mov ax, 0x3510
        int 0x21
        mov [ant10], bx
        mov [ant10+2], es
        mov dx, int10
        mov ax, 0x2510
        int 0x21
        mov dx, m_listo
        mov ah, 0x09
        int 0x21
        mov dx, (instalar - $$ + 0x100 + 15) / 16
        mov ax, 0x3100
        int 0x21
m_listo     db "VBESIM: la VBE 1.2 del Armada 1130T, puesta", 13, 10, "$"
buf:
