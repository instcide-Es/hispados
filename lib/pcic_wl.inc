; =============================================================================
;  Hispa-DOS - PCMCIA: las tarjetas Wi-Fi de PC Card de 16 bits con el chip
;  Hermes (Lucent WaveLAN/IEEE, ORiNOCO Silver/Gold, PC24E-H-ET...):
;  configurarlas para HSPWIFI (64 puertos, COR, sin IRQ) y dejar publicado
;  dónde están (R_CHIP = RC_HERMES). La tarjeta la mueve después el núcleo
;  Wi-Fi (wifi/nucleo/radio_hermes.c); aquí solo se prepara la ranura.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Lo incluye lib/pcic_red.inc (solo HSPPCM.SYS). Escrito con el estándar PC
;  Card, la documentación pública del Hermes/Prism (los registros en los 64
;  puertos, SWSUPPORT0) y, para ver qué hace la tarjeta de verdad, el
;  orinoco_cs.c y hermes.c de Linux (GPL-2.0), solo leídos:
;  - el CIS dice FUNCID 06h (red) y MANFID 0156h/0002h (Lucent, Agere);
;  - la entrada con 64 puertos (6 líneas de dirección) va en cualquier sitio
;    alineado, de 16 bits (el Hermes solo habla por palabras);
;  - el COR, normalmente en 3E0h, con el índice y la interrupción por nivel;
;  - ¿contesta?: lo que se escribe en SWSUPPORT0 (+28h) se vuelve a leer.
;  La tarjeta lleva su firmware en la flash: no hay que cargarle nada.
;  docs/PCMCIA.md, «Wi-Fi Hermes»; docs/WIFI.md, «Lucent WaveLAN (Hermes)».
; =============================================================================

WL_SW0      equ 0x28                ; SWSUPPORT0: un registro libre para el programa
WL_CMD      equ 0x00
WL_EVSTAT   equ 0x30
WL_INTEN    equ 0x32
WL_EVACK    equ 0x34
WL_MAGIA    equ 0x7D1F

%macro WPORT 1
        mov dx, [cs:bp+R_IO]
        add dx, %1
%endmacro

; ¿una tarjeta Wi-Fi con Hermes? La tupla MANFID (20h) del CIS en wl_ids; o,
; sin ella, VERS_1 con «WaveLAN» u «ORiNOCO» -> CF = 1 si lo es
wl_es_hermes:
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
        jne .v1
        cmp cl, 4
        jb .sig
        mov ax, [cs:si+2]
        mov dx, [cs:si+4]
        mov di, wl_ids
.id:
        cmp word [cs:di], 0
        je .sig
        cmp ax, [cs:di]
        jne .id2
        cmp dx, [cs:di+2]
        je .si
.id2:
        add di, 4
        jmp .id
.v1:
        cmp al, 0x15                ; VERS_1: «WaveLAN» u «ORiNOCO» en el texto
        jne .sig
        push si
        push cx
        add si, 2
.vb:
        cmp cx, 7
        jb .vno
        mov di, wl_t_wavelan
        call wl_igual7
        je .vsi
        mov di, wl_t_orinoco
        call wl_igual7
        je .vsi
        inc si
        dec cx
        jmp .vb
.vno:
        pop cx
        pop si
        jmp .sig
.vsi:
        pop cx
        pop si
.si:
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

; ¿CS:SI empieza por los 7 octetos de CS:DI (sin mirar mayúsculas)? -> ZF
wl_igual7:
        push ax
        push cx
        push si
        push di
        mov cx, 7
.l:
        mov al, [cs:si]
        or al, 0x20
        mov ah, [cs:di]
        or ah, 0x20
        cmp al, ah
        jne .r
        inc si
        inc di
        loop .l
        cmp al, al                  ; (inc ha tocado ZF: iguales)
.r:
        pop di
        pop si
        pop cx
        pop ax
        ret

; -----------------------------------------------------------------------------
;  wl_red: la tarjeta Hermes de CS:BP, encendida y con el CIS leído. Lo de
;  la NE2000 (pc_red) con lo suyo: 64 puertos de 16 bits, el COR y
;  «¿contesta?» por SWSUPPORT0. Sin IRQ: el núcleo Wi-Fi la mira en cada tic
;  (como todas las de HSPWIFI). La MAC la lee el núcleo (está en el firmware).
;  -> CF = 0 bien; CF = 1: SI = el motivo y R_FALLO.
; -----------------------------------------------------------------------------
wl_red:
        mov byte [cs:bp+R_CHIP], RC_HERMES
        mov byte [cs:bp+R_ANCHO], 16
        mov byte [cs:bp+R_IRQ], 0
        mov dword [cs:bp+R_MAC], 0
        mov word [cs:bp+R_MAC+4], 0
        ; la entrada: la primera con E/S de 64 puertos o más (6 líneas); si
        ; no, la primera con E/S; sin ninguna, la 1 (la de las Lucent)
        mov si, red_ent
        movzx cx, byte [cs:red_n]
        jcxz .def
        push cx
        push si
.e64:
        cmp byte [cs:si+RE_E_LIN], 6
        jae .tengo64
        add si, 8
        loop .e64
        pop si
        pop cx
.e:
        cmp byte [cs:si+RE_E_LIN], 0
        jne .tengo_e
        add si, 8
        loop .e
.def:
        mov si, wl_ent_def
        jmp .tengo_e
.tengo64:
        add sp, 4
.tengo_e:
        mov [cs:red_e], si
        mov al, [cs:si+RE_E_IDX]
        mov [cs:bp+R_IDX], al
        mov al, [cs:si+RE_E_LIN]
        mov [cs:bp+R_LINEAS], al
        ; los 64 puertos: el de su rango si lo dice (alineado y libre); si
        ; no, el primer hueco de 64 que se lea todo FFh
        test byte [cs:si+RE_E_ANCHO], 0x80
        jz .cand
        mov dx, [cs:si+RE_E_BASE]
        test dx, 0x3F
        jnz .cand
        cmp dx, 0x100
        jb .cand
        call wl_ajeno
        jc .cand
        call wl_libres64
        jnc .io
.cand:
        mov si, wl_io_cand
.c:
        mov dx, [cs:si]
        add si, 2
        test dx, dx
        jz .noio
        call wl_ajeno
        jc .c
        call wl_libres64
        jc .c
.io:
        mov [cs:bp+R_IO], dx
        ; ---- el COR: el índice y la interrupción por nivel (la página de
        ; 4 KB de la dirección de CONFIG, que puede pasar de FFFFh) ----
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
        mov al, [di]                ; lo que queda en el COR, para el registro
        mov [cs:wl_cor_leido], al
        pop ds
        call pc_mem_off
        mov ax, 10
        call espera_ms
        ; ---- la ventana de E/S 0: 64 puertos, de 16 bits ----
        mov dx, [cs:bp+R_IO]
        mov al, PC_IO0
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        add dx, 63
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
        mov ax, PC_INTCTL | (0x60 << 8) ; tarjeta de E/S, sin IRQ
        call pc_wr
        ; el Hermes tarda en arrancar su firmware tras el COR: hasta 1 s
        ; mirando el registro de órdenes (FFFFh: aún no contesta)
        mov cx, 50
.arr:
        mov ax, 20
        call espera_ms
        WPORT WL_CMD
        in ax, dx
        cmp ax, 0xFFFF
        jne .contesta
        loop .arr
.contesta:
        mov [cs:wl_cmd0], ax
        WPORT WL_EVSTAT
        in ax, dx
        mov [cs:wl_ev0], ax
        ; ---- ¿contesta? SWSUPPORT0 guarda lo que se le escribe ----
        WPORT WL_SW0
        mov ax, WL_MAGIA
        out dx, ax
        in ax, dx
        mov [cs:wl_sw0], ax
        cmp ax, WL_MAGIA
        jne .nocont
        mov ax, 0x1234              ; y otra, por si fuera un eco del bus
        out dx, ax
        in ax, dx
        cmp ax, 0x1234
        jne .nocont
        mov ax, WL_MAGIA
        out dx, ax
        ; ---- callada: sin interrupciones de la tarjeta y todo visto ----
        WPORT WL_INTEN
        xor ax, ax
        out dx, ax
        WPORT WL_EVACK
        mov ax, 0xFFFF
        out dx, ax
        call wl_nombre
        clc
        ret
.noio:
        mov byte [cs:bp+R_FALLO], FA_PUERTO
        mov si, t_wl_noio
        stc
        ret
.nocont:
        mov byte [cs:bp+R_FALLO], FA_RED
        mov si, t_wl_nocont
        stc
        ret

; ¿64 puertos libres desde DX? (todos se leen FFh) -> CF si no
wl_libres64:
        push dx
        push cx
        mov cx, 4
.l:
        call pc_puertos_libres
        jc .r
        add dx, 16
        loop .l
        clc
.r:
        pop cx
        pop dx
        ret

; ¿los 64 puertos de DX pisan los de la tarjeta de la otra ranura (ya
; preparada)? Ni se miran: leer en los de una NE2000 puede reiniciarla -> CF
wl_ajeno:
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
        add ax, 63                  ; (la otra: como mucho 64 puertos)
        cmp dx, ax
        ja .s
        mov ax, dx
        add ax, 63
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

; el nombre: la primera palabra del fabricante y el producto de VERS_1
; («Lucent Technologies» «WaveLAN/IEEE» -> «Lucent WaveLAN/IEEE»); sin
; VERS_1, «Lucent WaveLAN»
wl_nombre:
        pushad
        lea di, [bp+R_NOMBRE]
        mov si, wl_t_defecto
.d:
        mov al, [cs:si]
        mov [cs:di], al
        inc si
        inc di
        test al, al
        jnz .d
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
        lea di, [bp+R_NOMBRE]
        lea bx, [bp+R_NOMBRE+23]
        ; la marca, hasta el primer blanco
.m:
        cmp si, dx
        jae .f
        mov al, [cs:si]
        inc si
        test al, al
        jz .prod
        cmp al, 0xFF
        je .f
        cmp al, ' '
        jbe .saltam
        cmp al, 0x7E
        ja .m
        cmp di, bx
        jae .m
        mov [cs:di], al
        inc di
        jmp .m
.saltam:
        ; el resto de la marca, sin copiar
        cmp si, dx
        jae .f
        mov al, [cs:si]
        inc si
        test al, al
        jnz .saltam
.prod:
        cmp di, bx
        jae .f
        mov byte [cs:di], ' '
        inc di
.p:
        cmp si, dx
        jae .f
        mov al, [cs:si]
        inc si
        cmp al, ' '
        jbe .f
        cmp al, 0x7E
        ja .f
        cmp di, bx
        jae .f
        mov [cs:di], al
        inc di
        jmp .p
.f:
        lea ax, [bp+R_NOMBRE]
        cmp di, ax
        je .r                       ; (nada: se queda el de por omisión)
        cmp byte [cs:di-1], ' '
        jne .z
        dec di
.z:
        mov byte [cs:di], 0
.r:
        popad
        ret

; al registro: lo que dice la tarjeta al prepararla
wl_log:
        pushad
        call log_ranura
        mov si, t_wl_l1
        call log_s
        mov ax, [cs:wl_cmd0]
        call log_h4
        mov si, t_wl_l2
        call log_s
        mov ax, [cs:wl_ev0]
        call log_h4
        mov si, t_wl_l3
        call log_s
        mov ax, [cs:wl_sw0]
        call log_h4
        mov si, t_wl_l4
        call log_s
        mov al, [cs:wl_cor_leido]
        call log_h2
        mov si, t_wl_l5
        call log_s
        call log_nl
        popad
        ret

; fabricante y tarjeta (MANFID) de las Hermes conocidas; 0 = fin
wl_ids      dw 0x0156, 0x0002       ; Lucent / Agere: WaveLAN/IEEE, ORiNOCO Silver y Gold (PC24E-H-ET...)
            dw 0
wl_t_wavelan db "wavelan"
wl_t_orinoco db "orinoco"
wl_t_defecto db "Lucent WaveLAN", 0
; los sitios para los 64 puertos (alineados a 64; ni 200h-2FFh, de la Sound
; Blaster; ni 140h-17Fh, donde la BIOS del 380XD pone la CF de arranque, ni
; 1C0h-1FFh, el IDE; 300h solo si los 64 están libres: 330h es el MPU-401)
wl_io_cand  dw 0x100, 0x180, 0x300, 0x140, 0
; sin entrada con E/S en el CIS: la 1, 64 puertos de 16 bits, IRQ 3-15 menos la 8
wl_ent_def  db 1, 6, 0x02, 0
            dw 0, 0xDEB8
wl_cmd0     dw 0
wl_ev0      dw 0
wl_sw0      dw 0
wl_cor_leido db 0

t_wl_noio   db "no hay 64 puertos libres para la tarjeta Wi-Fi (100h, 180h, 300h, 140h).", 0
t_wl_nocont db "la tarjeta Wi-Fi Hermes no contesta en sus puertos (SWSUPPORT0 no guarda lo escrito).", 0
t_wl_l1     db "Hermes: registro de órdenes ", 0
t_wl_l2     db "h, sucesos ", 0
t_wl_l3     db "h, SWSUPPORT0 ", 0
t_wl_l4     db "h (contesta); COR leído ", 0
t_wl_l5     db "h.", 0
