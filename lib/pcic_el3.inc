; =============================================================================
;  Hispa-DOS - PCMCIA: las tarjetas de RED 3Com EtherLink III de PC Card
;  (3C589, 3C589B/C/D): configurarlas para HSPRED (16 puertos, IRQ, COR) y
;  dejar publicado dónde están y su MAC (R_CHIP = RC_EL3).
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Lo incluye lib/pcic_red.inc (solo HSPPCM.SYS). Escrito con el estándar
;  PC Card, la documentación pública de la familia EtherLink III de 3Com
;  (registros por ventanas, la orden en +0Eh, la EEPROM) y, para ver qué
;  hace la tarjeta de verdad, el 3c589_cs.c de Linux (GPL-2.0), solo leído:
;  - el CIS dice MANFID 0101h (3Com) y 0589h (la tarjeta);
;  - 16 puertos en cualquier sitio alineado (Linux prueba de 300h en
;    adelante), de 16 bits (IO_DATA_PATH_WIDTH_16), y el índice 1 en el COR
;    con la interrupción por nivel;
;  - la MAC, en las palabras 0-2 de su EEPROM (ventana 0: +0Ah la orden
;    80h + palabra, +0Ch el dato), primero el octeto alto; 6060h en la
;    palabra 0 es que los puertos chocan con otro aparato;
;  - en la PC Card el registro de recursos (+08h de la ventana 0) va SIEMPRE
;    a 3F00h («IRQ 3»: la de verdad la lleva el PCIC) y en la ventana 0 la
;    tarjeta no interrumpe: la prueba de la IRQ se hace en la 1.
;  docs/PCMCIA.md, «Tarjetas de red»; docs/RED.md, «3Com 3C589».
; =============================================================================

; órdenes (en +0Eh; los 5 bits altos son la orden)
EL_VENTANA  equ 0x0800              ; + ventana
EL_ACK      equ 0x6800              ; + lo que se da por visto
EL_FALSA    equ 0x6000              ; una interrupción de mentira (IntReq)
EL_INTENB   equ 0x7000              ; + las que interrumpen
EL_STENB    equ 0x7800              ; + las que se ven en el estado

%macro EPORT 1
        mov dx, [cs:bp+R_IO]
        add dx, %1
%endmacro

; AX = orden -> a la tarjeta (+0Eh). Conserva todo menos DX.
el_orden:
        EPORT 0x0E
        out dx, ax
        ret

; ¿una 3Com EtherLink III de PC Card? La tupla MANFID (20h) del CIS:
; 0101h (3Com) y 0589h (3C589) -> CF = 1 si lo es
el_es_3com:
        pushad
        lea si, [bp+R_CIS]
        lea bx, [bp+R_CIS+CIS_TAM-2]
.t:
        cmp si, bx
        ja .no
        mov al, [cs:si]
        cmp al, 0xFF
        je .no
        test al, al
        jnz .n0
        inc si
        jmp .t
.n0:
        movzx cx, byte [cs:si+1]
        cmp cl, 0xFF
        je .no
        cmp al, 0x20
        jne .sig
        cmp cl, 4
        jb .sig
        cmp word [cs:si+2], 0x0101
        jne .no
        cmp word [cs:si+4], 0x0589
        jne .no
        popad
        stc
        ret
.sig:
        add si, 2
        add si, cx
        jmp .t
.no:
        popad
        clc
        ret

; -----------------------------------------------------------------------------
;  el_red: la 3C589 de CS:BP, encendida y con el CIS leído. Lo de la NE2000
;  (pc_red) pero con lo suyo: 16 puertos, el COR (también por encima de
;  FFFFh), «¿contesta?» por sus ventanas y la MAC de su EEPROM. La IRQ la
;  busca después red_irq (la prueba con una interrupción de mentira).
;  -> CF = 0 bien (en la ventana 1); CF = 1: SI = el motivo y R_FALLO.
; -----------------------------------------------------------------------------
el_red:
        mov byte [cs:bp+R_CHIP], RC_EL3
        mov byte [cs:bp+R_ANCHO], 16
        mov dword [cs:bp+R_MAC], 0
        mov word [cs:bp+R_MAC+4], 0
        ; la entrada: la primera con E/S; sin ninguna, la 1 (la de Linux)
        mov si, red_ent
        movzx cx, byte [cs:red_n]
        jcxz .def
.e:
        cmp byte [cs:si+RE_E_LIN], 0
        jne .tengo_e
        add si, 8
        loop .e
.def:
        mov si, el_ent_def
.tengo_e:
        mov [cs:red_e], si
        mov al, [cs:si+RE_E_IDX]
        mov [cs:bp+R_IDX], al
        mov al, [cs:si+RE_E_LIN]
        mov [cs:bp+R_LINEAS], al
        ; los 16 puertos: el de su rango si lo dice, si no el primer hueco
        test byte [cs:si+RE_E_ANCHO], 0x80
        jz .cand
        mov dx, [cs:si+RE_E_BASE]
        test dx, 0x0F
        jnz .cand
        cmp dx, 0x100
        jb .cand
        call pc_puertos_libres
        jnc .io
.cand:
        mov si, el_io_cand
.c:
        mov dx, [cs:si]
        add si, 2
        test dx, dx
        jz .noio
        call el_ajeno
        jc .c
        call pc_puertos_libres
        jc .c
.io:
        mov [cs:bp+R_IO], dx
        ; ---- el COR: el índice y la interrupción por nivel. Puede estar
        ; por encima de FFFFh (R_CFGBH): la página de 4 KB, de 24 bits ----
        movzx ax, byte [cs:bp+R_CFGBH]
        shl ax, 4
        mov dx, [cs:bp+R_CFGB]
        shr dx, 12
        or ax, dx
        call pc_mem_on
        push ds
        mov ds, [cs:info+I_MEMSEG]
        mov di, [cs:bp+R_CFGB]
        and di, 0x0FFF
        mov al, [cs:bp+R_IDX]
        and al, 0x3F
        or al, 0x40
        mov [cs:bp+R_COR], al
        mov [di], al
        pop ds
        call pc_mem_off
        mov ax, 10
        call espera_ms
        ; ---- la ventana de E/S 0: 16 puertos, de 16 bits (como Linux) ----
        mov dx, [cs:bp+R_IO]
        mov al, PC_IO0
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        add dx, 15
        inc al
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        mov al, PC_IOCTL
        call pc_rd
        and al, 0xF0
        or al, 0x01                 ; 16 bits, siempre
        mov ah, al
        mov al, PC_IOCTL
        call pc_wr
        mov ax, PC_ADDRWIN | (0x40 << 8)
        call pc_wr
        mov ax, PC_INTCTL | (0x60 << 8) ; tarjeta de E/S, aún sin IRQ
        call pc_wr
        mov ax, 20
        call espera_ms
        ; ---- ¿contesta? las ventanas cambian (bits 15-13 del estado) ----
        call el_contesta
        jc .nocont
        ; ---- encendida: el registro de recursos, como en la PC Card ----
        EPORT 0x04
        mov ax, 0x0001
        out dx, ax
        EPORT 0x08
        mov ax, 0x3F00
        out dx, ax
        ; ---- la MAC (EEPROM 0-2), el producto (3) y el fabricante (7) ----
        mov bl, 3
        call el_eeprom
        mov [cs:el_prod], ax
        mov bl, 7
        call el_eeprom
        mov [cs:el_fabe], ax
        xor bx, bx
        lea di, [bp+R_MAC]
.m:
        call el_eeprom
        xchg al, ah                 ; primero el octeto alto
        mov [cs:di], ax
        add di, 2
        inc bl
        cmp bl, 3
        jb .m
        mov si, t_el_choque
        cmp word [cs:bp+R_MAC], 0x6060
        je .nomac
        ; ni toda a FFh ni a 0
        lea si, [bp+R_MAC]
        mov cx, 6
        mov ax, 0xFF00
.v:
        and ah, [cs:si]
        or al, [cs:si]
        inc si
        loop .v
        mov si, t_el_nomac
        cmp ah, 0xFF
        je .nomac
        test al, al
        jz .nomac
        ; ---- las 16 primeras palabras de la EEPROM, para el registro ----
        xor bx, bx
.ee:
        call el_eeprom
        push bx
        shl bx, 1
        mov [cs:el_ee+bx], ax
        pop bx
        inc bl
        cmp bl, 16
        jb .ee
        ; ---- el nombre y, para la prueba de la IRQ, la ventana 1 ----
        call el_nombre
        mov ax, EL_VENTANA | 1
        call el_orden
        call el_calla
        clc
        ret
.noio:
        mov byte [cs:bp+R_FALLO], FA_PUERTO
        mov si, t_el_noio
        stc
        ret
.nocont:
        mov byte [cs:bp+R_FALLO], FA_RED
        mov si, t_el_nocont
        stc
        ret
.nomac:
        mov dword [cs:bp+R_MAC], 0
        mov word [cs:bp+R_MAC+4], 0
        mov byte [cs:bp+R_FALLO], FA_RED
        stc
        ret

; ¿los 16 puertos de DX son de la tarjeta de la otra ranura (ya preparada)?
; Ni se miran: leer en los de una NE2000 puede reiniciarla (+1Fh) -> CF
el_ajeno:
        push ax
        push cx
        push di
        movzx cx, byte [cs:info+I_NRAN]
        mov di, ranuras
.l:
        cmp di, bp
        je .s
        cmp byte [cs:di+R_ESTADO], RE_RED
        je .mira
        cmp byte [cs:di+R_ESTADO], RE_LISTA
        jne .s
.mira:
        mov ax, [cs:di+R_IO]
        add ax, 31
        cmp dx, ax
        ja .s
        mov ax, dx
        add ax, 15
        cmp ax, [cs:di+R_IO]
        jb .s
        stc
        jmp .r
.s:
        add di, R_TAM
        loop .l
        clc
.r:
        pop di
        pop cx
        pop ax
        ret

; ¿contesta? En la ventana 0 el estado (+0Eh) dice 0 en los bits 15-13 y en
; la 1, 001; FFFFh es que no hay nada. Queda en la ventana 0 y el registro
; 0 de esa ventana (el fabricante: 6D50h en las 3Com) en el_fab. -> CF si no
el_contesta:
        push ax
        push dx
        mov ax, EL_VENTANA | 1
        call el_orden
        in ax, dx
        mov [cs:el_st1], ax
        and ax, 0xE000
        cmp ax, 0x2000
        jne .no
        mov ax, EL_VENTANA | 0
        call el_orden
        in ax, dx
        mov [cs:el_st0], ax
        test ax, 0xE000
        jnz .no
        EPORT 0
        in ax, dx
        mov [cs:el_fab], ax
        pop dx
        pop ax
        clc
        ret
.no:
        pop dx
        pop ax
        stc
        ret

; la palabra BL de la EEPROM (ventana 0) -> AX. La lectura tarda unos
; 162 us: se espera a que se vaya «ocupada» (bit 15 de +0Ah) con un tope
el_eeprom:
        push cx
        push dx
        EPORT 0x0A
        movzx ax, bl
        or ax, 0x0080
        out dx, ax
        mov cx, 4000
.w:
        in ax, dx
        test ax, 0x8000
        jz .ok
        loop .w
.ok:
        EPORT 0x0C
        in ax, dx
        pop dx
        pop cx
        ret

; sin interrupciones, todo visto y todo lo del estado a la vista (en la
; ventana en la que esté)
el_calla:
        push ax
        push dx
        mov ax, EL_INTENB
        call el_orden
        mov ax, EL_STENB | 0xFF
        call el_orden
        mov ax, EL_ACK | 0xFF
        call el_orden
        pop dx
        pop ax
        ret

; la prueba de la IRQ (red_prueba_irq, con la ventana 1): una interrupción
; de mentira (FakeIntr pone IntReq, que con su permiso levanta la línea)
el_irq_pide:
        push ax
        push dx
        call el_calla
        mov ax, EL_INTENB | 0x41    ; IntLatch e IntReq
        call el_orden
        mov ax, EL_FALSA
        call el_orden
        pop dx
        pop ax
        ret

; «3Com 3C589D»: «3Com» y el producto de VERS_1 (la segunda cadena: «3Com
; Corporation» «3C589D» «TP/BNC LAN Card Ver. 2a»), hasta un espacio o guion
el_nombre:
        pushad
        lea di, [bp+R_NOMBRE]
        mov dword [cs:di], '3Com'
        mov byte [cs:di+4], ' '
        add di, 5
        mov dword [cs:di], '3C58'   ; (sin VERS_1: «3Com 3C589»)
        mov word [cs:di+4], '9'
        lea si, [bp+R_CIS]
        lea bx, [bp+R_CIS+CIS_TAM-2]
.t:
        cmp si, bx
        ja .r
        mov al, [cs:si]
        cmp al, 0xFF
        je .r
        test al, al
        jnz .n0
        inc si
        jmp .t
.n0:
        movzx cx, byte [cs:si+1]
        cmp al, 0x15
        je .v
        add si, 2
        add si, cx
        jmp .t
.v:
        lea dx, [si+2]
        add dx, cx                  ; fin de la tupla
        add si, 4
.m:
        cmp si, dx                  ; saltar la marca
        jae .r
        mov al, [cs:si]
        inc si
        cmp al, 0xFF
        je .r
        test al, al
        jnz .m
        lea bx, [bp+R_NOMBRE+23]
        mov cx, di                  ; (si no hay producto, se queda 3C589)
.p:
        cmp si, dx
        jae .f
        mov al, [cs:si]
        inc si
        cmp al, ' '
        jbe .f
        cmp al, '-'
        je .f
        cmp al, 0x7E
        ja .f
        cmp di, bx
        jae .f
        mov [cs:di], al
        inc di
        jmp .p
.f:
        cmp di, cx
        je .r
        mov byte [cs:di], 0
.r:
        popad
        ret

; al registro: lo que dice la tarjeta de sí misma
el_log:
        pushad
        call log_ranura
        mov si, t_el_l1
        call log_s
        mov ax, [cs:el_fab]
        call log_h4
        mov si, t_el_l2
        call log_s
        mov ax, [cs:el_fabe]
        call log_h4
        mov si, t_el_l3
        call log_s
        mov ax, [cs:el_prod]
        call log_h4
        mov si, t_el_l4
        call log_s
        mov ax, [cs:el_st0]
        call log_h4
        mov si, t_el_l5
        call log_s
        mov ax, [cs:el_st1]
        call log_h4
        mov si, t_el_l6
        call log_s
        call log_nl
        call log_ranura
        mov si, t_el_l7
        call log_s
        xor bx, bx
.e:
        mov ax, [cs:el_ee+bx]
        call log_h4
        mov al, ' '
        call log_c
        add bx, 2
        cmp bx, 32
        jb .e
        call log_nl
        popad
        ret

; los sitios para los 16 puertos (ni 200h-2FFh, de la Sound Blaster; ni
; 330h, el MPU-401; ni 370h-37Fh ni 1F0h, los del disquete y el IDE)
el_io_cand  dw 0x300, 0x310, 0x320, 0x340, 0x350, 0x360, 0x100, 0x120, 0x140, 0x180, 0x1A0, 0x1C0, 0
; sin entrada con E/S en el CIS: la 1, 16 bits, IRQ 3-15 menos la 8
el_ent_def  db 1, 4, 0x02, 0
            dw 0, 0xDEB8
el_fab      dw 0
el_fabe     dw 0
el_prod     dw 0
el_st0      dw 0
el_st1      dw 0
el_ee       times 16 dw 0

t_el_noio   db "no hay 16 puertos libres para la tarjeta de red (300h-360h, 100h-1C0h).", 0
t_el_nocont db "la tarjeta de red 3Com no contesta en sus puertos (sus ventanas no cambian).", 0
t_el_choque db "la EEPROM de la 3Com dice 6060h: sus puertos chocan con otro aparato.", 0
t_el_nomac  db "la EEPROM de la 3Com no da una MAC (toda a FFh o a 0).", 0
t_el_l1     db "3Com: fabricante ", 0
t_el_l2     db "h (EEPROM ", 0
t_el_l3     db "h), producto ", 0
t_el_l4     db "h; estado ", 0
t_el_l5     db "h en la ventana 0 y ", 0
t_el_l6     db "h en la 1.", 0
t_el_l7     db "3Com: EEPROM ", 0
