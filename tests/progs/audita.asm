; AUDITA.COM - medidas de la auditoría de compatibilidad (docs/AUDITORIA-DOS.md)
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
; Escribe, en líneas «AUD clave=valor» (en hexadecimal), lo que un programa
; de la época mira del DOS por dentro: versión, lista de listas entera (de
; -12h a +6Fh), SDA (5D06h), cadena de la SFT, CDS de C:, servicios de INT
; 2Fh (SHARE, XMS, HMA, Windows, DPMI, MSCDEX...), enlace de UMB y el mayor
; bloque libre. No cambia nada del sistema (deja el enlace UMB como estaba).
        cpu 386
        bits 16
        org 0x100

start:
        ; ---- la memoria que le ha dado el DOS a este programa (.COM: el
        ; mayor bloque), en párrafos: PSP:02h - PSP ----
        mov si, m_blq
        call puts
        mov ax, [2]
        mov bx, cs
        sub ax, bx
        call hex4
        call nl
        ; ---- versión ----
        mov si, m_ver
        call puts
        mov ax, 0x3000
        int 0x21
        call hex4                   ; AL = mayor, AH = menor
        mov si, m_oem
        call puts
        mov al, bh
        call hex2
        mov si, m_true
        call puts
        mov ax, 0x3306
        xor bx, bx
        xor dx, dx
        int 0x21
        mov ax, bx
        call hex4
        mov al, ' '
        call putc
        mov ax, dx
        call hex4                   ; DL = revisión, DH = 10h si DOS en HMA
        call nl

        ; ---- lista de listas ----
        mov ah, 0x52
        int 0x21
        mov [lol_s], es
        mov [lol_o], bx
        mov si, m_lol
        call puts
        mov ax, es
        call hex4
        mov al, ':'
        call putc
        mov ax, bx
        call hex4
        call nl
        ; volcado de -12h a +6Fh, 16 octetos por línea
        mov di, -0x12
.ld:
        mov si, m_lold
        call puts
        mov ax, di
        call hex4
        mov al, ' '
        call putc
        mov cx, 16
.lb:
        push es
        mov es, [lol_s]
        mov bx, [lol_o]
        mov al, [es:bx+di]
        pop es
        call hex2
        mov al, ' '
        call putc
        inc di
        cmp di, 0x70
        jge .le
        loop .lb
        call nl
        jmp .ld
.le:
        call nl

        ; ---- SFT: bloques y entradas ----
        mov si, m_sft
        call puts
        mov es, [lol_s]
        mov bx, [lol_o]
        les bx, [es:bx+4]
        mov cx, 8
.sl:
        mov ax, es
        call hex4
        mov al, ':'
        call putc
        mov ax, bx
        call hex4
        mov al, '='
        call putc
        mov ax, [es:bx+4]
        call hex4
        mov al, ' '
        call putc
        cmp word [es:bx], 0xFFFF
        je .se
        les bx, [es:bx]
        loop .sl
.se:
        call nl

        ; ---- CDS de A: (entrada 0) ----
        mov si, m_cds
        call puts
        mov es, [lol_s]
        mov bx, [lol_o]
        les bx, [es:bx+0x16]
        add bx, 0*0x58
        mov ax, [es:bx+0x43]
        call hex4
        mov al, ' '
        call putc
        mov ax, [es:bx+0x47]
        call hex4
        mov al, ':'
        call putc
        mov ax, [es:bx+0x45]
        call hex4
        mov al, ' '
        call putc
        mov ax, [es:bx+0x4F]
        call hex4
        call nl

        ; ---- SDA: 5D06h y 5D0Bh ----
        mov si, m_sda
        call puts
        push ds
        mov ax, 0x5D06
        int 0x21
        mov ax, ds
        pop ds
        pushf
        call hex4
        mov al, ':'
        call putc
        mov ax, si
        call hex4
        mov si, m_cx
        call puts
        mov ax, cx
        call hex4
        mov si, m_dx
        call puts
        mov ax, dx
        call hex4
        mov si, m_cf
        call puts
        popf
        mov al, '0'
        adc al, 0
        call putc
        call nl
        mov si, m_sdb
        call puts
        push ds
        mov ax, 0x5D0B
        int 0x21
        mov ax, ds
        pop ds
        pushf
        call hex4
        mov al, ':'
        call putc
        mov ax, si
        call hex4
        mov si, m_cf
        call puts
        popf
        mov al, '0'
        adc al, 0
        call putc
        call nl

        ; ---- INT 2Fh: quién responde ----
        mov si, t2f
.t:
        lodsw
        test ax, ax
        jz .te
        push si
        mov [cur_ax], ax
        mov si, m_2f
        call puts
        mov ax, [cur_ax]
        call hex4
        mov al, '='
        call putc
        mov ax, [cur_ax]
        xor bx, bx
        xor cx, cx
        xor dx, dx
        xor di, di
        push es
        push ds
        push bp
        int 0x2F
        pop bp
        pop ds
        mov [r_es], es
        pop es
        mov [r_bx], bx
        mov [r_cx], cx
        mov [r_dx], dx
        mov [r_di], di
        call hex4
        mov si, m_bx
        call puts
        mov ax, [r_bx]
        call hex4
        mov si, m_cx
        call puts
        mov ax, [r_cx]
        call hex4
        mov si, m_dx
        call puts
        mov ax, [r_dx]
        call hex4
        mov si, m_esdi
        call puts
        mov ax, [r_es]
        call hex4
        mov al, ':'
        call putc
        mov ax, [r_di]
        call hex4
        call nl
        pop si
        jmp .t
.te:

        ; ---- nombres largos (7141h... con 71A0h) y FAT32 (7300h) ----
        mov si, m_lfn
        call puts
        mov ax, 0x71A0
        mov dx, s_raiz
        push cs
        pop es
        mov di, buf
        mov cx, 32
        stc
        int 0x21
        pushf
        call hex4
        mov si, m_cf
        call puts
        popf
        mov al, '0'
        adc al, 0
        call putc
        call nl
        mov si, m_f32
        call puts
        mov ax, 0x7302
        mov dl, 1
        push cs
        pop es
        mov di, buf
        mov cx, 0x3F
        stc
        int 0x21
        pushf
        call hex4
        mov si, m_cf
        call puts
        popf
        mov al, '0'
        adc al, 0
        call putc
        call nl

        ; ---- UMB y memoria ----
        mov si, m_umb
        call puts
        mov ax, 0x5800
        int 0x21
        call hex2
        mov al, ' '
        call putc
        mov ax, 0x5802
        int 0x21
        call hex2
        mov si, m_max
        call puts
        mov ah, 0x48
        mov bx, 0xFFFF
        int 0x21
        mov ax, bx
        call hex4
        call nl

        ; ---- funciones que MS-DOS 6.22 tiene: ¿responden? (inofensivas) ----
        mov si, tfun
.f:
        lodsw
        test ax, ax
        jz .fe
        push si
        mov [cur_ax], ax
        mov si, m_fn
        call puts
        mov ax, [cur_ax]
        call hex4
        mov al, '='
        call putc
        mov ax, [cur_ax]
        xor bx, bx
        xor cx, cx
        mov dx, buf
        push cs
        pop es
        mov di, buf
        mov si, buf + 64
        clc
        int 0x21
        pushf
        mov [r_dx], dx
        call hex4
        mov si, m_dx
        call puts
        mov ax, [r_dx]
        call hex4
        mov si, m_cf
        call puts
        popf
        mov al, '0'
        adc al, 0
        call putc
        call nl
        pop si
        jmp .f
.fe:
        mov ax, 0x4C00
        int 0x21

; ---- salida ----
putc:
        push ax
        push dx
        mov dl, al
        mov ah, 2
        int 0x21
        pop dx
        pop ax
        ret
puts:
        lodsb
        test al, al
        jz .r
        call putc
        jmp puts
.r:
        ret
nl:
        mov al, 13
        call putc
        mov al, 10
        jmp putc
hex4:
        push ax
        mov al, ah
        call hex2
        pop ax
hex2:
        push ax
        shr al, 4
        call .d
        pop ax
.d:
        push ax
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:
        call putc
        pop ax
        ret

m_blq   db "AUD BLOQUE(parrafos)=", 0
m_ver   db "AUD VER=", 0
m_oem   db " OEM=", 0
m_true  db " REAL(3306)=", 0
m_lol   db "AUD LOL=", 0
m_lold  db "AUD LOL", 0
m_sft   db "AUD SFT ", 0
m_cds   db "AUD CDSA flags/dpb/+4F=", 0
m_sda   db "AUD SDA(5D06)=", 0
m_sdb   db "AUD SDA(5D0B)=", 0
m_cx    db " CX=", 0
m_dx    db " DX=", 0
m_bx    db " BX=", 0
m_cf    db " CF=", 0
m_esdi  db " ES:DI=", 0
m_2f    db "AUD 2F ", 0
m_lfn   db "AUD LFN(71A0)=", 0
m_f32   db "AUD FAT32(7302)=", 0
m_umb   db "AUD UMB estrategia/enlace=", 0
m_max   db " MAYOR=", 0
m_fn    db "AUD 21 ", 0
s_raiz  db "A:\", 0
; INT 2Fh: SHARE, redirector, servicios internos del DOS, Windows, XMS, HMA,
; DPMI, MSCDEX, APPEND, DOSKEY, ANSI, KEYB, nombres largos de Windows 95
t2f     dw 0x1000, 0x1100, 0x1200, 0x1600, 0x1680, 0x1687, 0x4300, 0x4A01
        dw 0x4A02, 0x1500, 0xB700, 0x4800, 0x1A00, 0xAD80, 0xAE00, 0x0500
        dw 0x0600, 0x0800, 0x1400, 0x5500, 0x4F00, 0x4A10, 0x4680, 0
; INT 21h inofensivas: 18h, 1Dh, 1Eh, 20h (CP/M, AL=0), 2Eh (verify), 61h,
; 6300h (DBCS), 5E00h (nombre del equipo), 5F02h (lista de redirecciones),
; 6900h (número de serie: buf), 3305h (unidad de arranque), 6601h, 3700h
tfun    dw 0x1800, 0x1D00, 0x1E00, 0x2000, 0x6100, 0x6300, 0x5E00, 0x5F02
        dw 0x6900, 0x3305, 0x6601, 0x3700, 0x5D0A, 0
lol_s   dw 0
lol_o   dw 0
cur_ax  dw 0
r_bx    dw 0
r_cx    dw 0
r_dx    dw 0
r_di    dw 0
r_es    dw 0
buf     times 128 db 0
