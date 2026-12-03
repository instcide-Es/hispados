; =============================================================================
;  Hispa-DOS - PCMCIA: buscar y preparar los puentes CardBus (solo al
;  arrancar: HSPPCM.SYS y PCMBOOT.SYS lo ponen tras lo que se queda)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Lo explica lib/pcic_cb.inc; docs/PCMCIA.md, «Puentes CardBus».
; =============================================================================

%define CBIO_PCI
%include "pcic_cbio.inc"
%undef CBIO_MEM
%undef CBIO_PCI

; una función de puente (cb_tab)
CT_BDF      equ 0
CT_ID       equ 2
CT_BAR      equ 6
CT_PUERTO   equ 10
CT_OFF      equ 12
CT_FL       equ 13
CT_TAM      equ 14
CB_MAX      equ 4


; -----------------------------------------------------------------------------
;  Buscar y preparar los puentes (antes de buscar el 82365 en 3E0h)
; -----------------------------------------------------------------------------
cb_busca:
        pushad
        mov byte [cs:cb_n], 0
        call cb_hay_pci
        jc .r
        xor bx, bx
.d:
        mov di, 0x08
        call cb_cfg_rd
        jc .s
        shr ecx, 16
        cmp cx, 0x0607              ; puente CardBus
        jne .s
        movzx si, byte [cs:cb_n]
        cmp si, CB_MAX
        jae .s
        imul si, si, CT_TAM
        add si, cb_tab
        mov [cs:si+CT_BDF], bx
        inc byte [cs:cb_n]
        call cb_pon
.s:
        inc bx
        cmp bx, [cs:cb_tope]
        jb .d
.r:
        popad
        ret

; CS:SI = la entrada de cb_tab, BX = la función. Se apunta en el registro.
cb_pon:
        pushad
        mov byte [cs:si+CT_FL], 0
        mov word [cs:si+CT_PUERTO], 0
        push si
        mov si, t_cb_puente
        call log_s
        pop si
        mov al, bh
        call log_h2
        mov al, ':'
        call log_c
        mov al, bl
        shr al, 3
        call log_h2
        mov al, '.'
        call log_c
        mov al, bl
        and al, 7
        add al, '0'
        call log_c
        mov al, ' '
        call log_c
        xor di, di
        call cb_cfg_rd
        mov [cs:si+CT_ID], ecx
        mov eax, ecx
        push si
        call cb_nombre
        call log_s
        mov si, t_cb_par
        call log_s
        pop si
        mov ax, [cs:si+CT_ID]
        call log_h4
        mov al, ':'
        call log_c
        mov ax, [cs:si+CT_ID+2]
        call log_h4
        ; la orden PCI: E/S (las ventanas de E/S), memoria (las de memoria y
        ; la BAR0) y bus master, como Linux
        push si
        mov si, t_cb_orden
        call log_s
        pop si
        mov di, 0x04
        call cb_cfg_rd
        mov ax, cx
        call log_h4
        or cx, 0x0007
        call cb_cfg_w16
        ; el puente: las IRQ de las tarjetas de 16 bits por ISA (bit 7) y sin
        ; el reinicio de CardBus (bit 6)
        push si
        mov si, t_cb_ctl
        call log_s
        pop si
        mov di, 0x3C
        call cb_cfg_rd
        shr ecx, 16
        mov ax, cx
        call log_h4
        and cx, ~0x0040
        or cx, 0x0080
        mov di, 0x3E
        call cb_cfg_w16
        mov ax, cx
        push si
        mov si, t_cb_flecha
        call log_s
        pop si
        call log_h4
        call cb_ti
        ; los ExCA por los puertos de siempre (registro 44h)
        call cb_legacy
        ; la BAR0 (los registros del zócalo)
        call cb_bar
        mov al, '.'
        call log_c
        call log_nl
        popad
        ret

; ---- TI (104Ch): las IRQ de las tarjetas de 16 bits, por ISA ----
cb_ti:
        cmp word [cs:si+CT_ID], 0x104C
        jne .r
        push si
        mov si, t_cb_ti
        call log_s
        pop si
        ; control del dispositivo (92h), bits 2-1: el modo de las IRQ. Solo
        ; PCI (00) no deja salir las ISA: a «ISA en serie» (10), como Linux
        ; cuando las de PCI no llegan. Los demás, como los dejó la BIOS.
        mov di, 0x92
        call cb_cfg_rb
        call log_h2
        test al, 0x06
        jnz .dc
        or al, 0x04
        mov cl, al
        call cb_cfg_w8
        push si
        mov si, t_cb_flecha
        call log_s
        pop si
        call log_h2
.dc:
        mov ax, [cs:si+CT_ID+2]
        ; PCI1130/1131: control de la tarjeta (91h), sin la IRQ ni los
        ; cambios por PCI (bits 5-3)
        cmp ax, 0xAC12
        je .t113x
        cmp ax, 0xAC15
        je .t113x
        ; PCI1250/1251/1450: diagnóstico (93h), sin IREQ ni cambios por PCI
        ; (bits 6 y 5: Linux los quita si no hay IRQ de PCI)
        cmp ax, 0xAC16
        je .t1250
        cmp ax, 0xAC1D
        je .t1250
        cmp ax, 0xAC1F
        je .t1250
        cmp ax, 0xAC1B
        je .t1250
        jmp .r
.t113x:
        mov di, 0x91
        mov ah, ~0x38
        jmp .quita
.t1250:
        mov di, 0x93
        mov ah, ~0x60
.quita:
        push si
        mov si, t_cb_reg
        call log_s
        mov cx, di
        mov al, cl
        call log_h2
        mov si, t_cb_igual
        call log_s
        pop si
        push ax
        call cb_cfg_rb
        call log_h2
        pop cx
        mov cl, al
        and cl, ch
        cmp cl, al
        je .r
        call cb_cfg_w8
        push si
        mov si, t_cb_flecha
        call log_s
        pop si
        mov al, cl
        call log_h2
.r:
        ret

; ---- el registro 44h: los ExCA en un puerto (índice, y dato en el siguiente).
; Lo comparten las dos funciones de un mismo puente; la ranura de la función
; 1 va en el índice 40h. Si la BIOS no lo puso: 3E0h (o 3E2h si 3E0h ya es
; de otro). -> CT_PUERTO (0 si no se puede), CT_OFF
cb_legacy:
        mov al, bl
        and al, 7
        cmp al, 1
        ja .no
        shl al, 6
        mov [cs:si+CT_OFF], al
        mov di, 0x44
        call cb_cfg_rd
        and ecx, 0xFFFE
        jnz .tiene
        ; ¿otra función de este mismo puente, ya puesta?
        mov di, si                  ; (hasta esta)
        push si
        mov si, cb_tab
.otra:
        cmp si, di
        jae .nueva
        mov ax, [cs:si+CT_BDF]
        xor ax, bx
        and ax, 0xFFF8
        jnz .sig
        mov cx, [cs:si+CT_PUERTO]
        test cx, cx
        jnz .usa
.sig:
        add si, CT_TAM
        jmp .otra
.nueva:
        mov cx, 0x3E0
.prueba:
        call cb_puerto_libre
        jnc .usa
        add cx, 2
        cmp cx, 0x3E2
        jbe .prueba
        pop si
        jmp .no
.usa:
        pop si
        movzx ecx, cx
        mov di, 0x44
        call cb_cfg_w32
        call cb_cfg_rd
        and ecx, 0xFFFE
        jz .no
        or byte [cs:si+CT_FL], CF_LEGACY
.tiene:
        mov [cs:si+CT_PUERTO], cx
        push si
        mov si, t_cb_exca
        call log_s
        pop si
        mov ax, cx
        call log_h4
        mov al, 'h'
        call log_c
        mov al, '+'
        call log_c
        mov al, [cs:si+CT_OFF]
        call log_h2
        mov al, 'h'
        call log_c
        ret
.no:
        push si
        mov si, t_cb_noexca
        call log_s
        pop si
        ret

; CX = puerto: ¿libre? (ni otro puente de cb_tab ni algo que conteste como un
; 82365 en sus índices 00h y 40h) -> CF si no
cb_puerto_libre:
        push ax
        push dx
        push si
        mov si, cb_tab
        movzx dx, byte [cs:cb_n]
.t:
        test dx, dx
        jz .isa
        cmp [cs:si+CT_PUERTO], cx
        je .no
        add si, CT_TAM
        dec dx
        jmp .t
.isa:
        mov dx, cx
        xor al, al
.i:
        out dx, al
        inc dx
        push ax
        in al, dx
        and al, 0xF0
        cmp al, 0x80
        pop ax
        je .no
        dec dx
        add al, 0x40
        jnz .i
        clc
        jmp .r
.no:
        stc
.r:
        pop si
        pop dx
        pop ax
        ret

; ---- la BAR0: la de la BIOS o, si no puso ninguna, 4 KB libres por encima
; de la memoria. Se comprueba que contesta (los ExCA de +800h, comparados
; con los del puerto) -> CT_BAR (0 si no hay)
cb_bar:
        push si
        mov si, t_cb_bar
        call log_s
        pop si
        mov dword [cs:si+CT_BAR], 0
        mov di, 0x10
        call cb_cfg_rd
        and ecx, 0xFFFFF000
        jnz .tiene
        call cb_hueco
        test ecx, ecx
        jz .no
        call cb_cfg_w32
        call cb_cfg_rd
        and ecx, 0xFFFFF000
        jz .no
        or byte [cs:si+CT_FL], CF_BAR
.tiene:
        mov [cs:si+CT_BAR], ecx
        mov eax, ecx
        call log_h8
        mov al, 'h'
        call log_c
        test byte [cs:si+CT_FL], CF_BAR
        jz .comprueba
        push si
        mov si, t_cb_puesta
        call log_s
        pop si
.comprueba:
        call cb_contesta
        jnc .zocalo
        push si
        mov si, t_cb_nocont
        call log_s
        pop si
        or byte [cs:si+CT_FL], CF_NOBAR
        test byte [cs:si+CT_FL], CF_BAR
        jz .nob
        xor ecx, ecx                ; la que se puso, otra vez a 0 (como estaba)
        mov di, 0x10
        call cb_cfg_w32
.nob:
        mov dword [cs:si+CT_BAR], 0
        ret
.zocalo:
        ; el zócalo: sin interrupción de los cambios (todo por sondeo), los
        ; cambios borrados y las páginas altas de las ventanas de memoria
        ; (40h-44h de los ExCA, solo en la memoria) a 0: por debajo de 16 MB
        push esi
        mov esi, [cs:si+CT_BAR]
        xor eax, eax
        add esi, CB_MASCARA
        call cb_mwr
        dec eax
        sub esi, CB_MASCARA - CB_EVENTO
        call cb_mwr
        inc eax
        add esi, CB_EXCA + 0x40
        call cb_mwr
        add esi, 4
        call cb_mwr
        pop esi
        ret
.no:
        push si
        mov si, t_cb_sinbar
        call log_s
        pop si
        ret

; ¿contesta la BAR0 (ECX)? Los ExCA por el puerto y por la memoria tienen
; que ser los mismos: se escribe el final de la ventana de E/S 1 (0Fh) por
; el puerto y se lee por la memoria (si la BAR cae en la RAM, no lo sigue).
; Sin puerto, el registro 00h por la memoria (82h-8Fh). -> CF si no
cb_contesta:
        pushad
        mov dx, [cs:si+CT_PUERTO]
        mov bl, [cs:si+CT_OFF]
        mov esi, ecx
        add esi, CB_EXCA + 0x0C
        test dx, dx
        jz .sinp
        mov ah, 0x5A
        call .prueba
        jc .r
        mov ah, 0xA5
        call .prueba
        jc .r
        xor ah, ah
        call .pon
        clc
        jmp .r
.sinp:
        sub esi, 0x0C
        call cb_mrd
        and al, 0xF0
        cmp al, 0x80
        je .r
        stc
.r:
        popad
        ret
.pon:                               ; AH -> 0Fh por el puerto
        mov al, 0x0F
        add al, bl
        out dx, al
        inc dx
        mov al, ah
        out dx, al
        dec dx
        ret
.prueba:
        call .pon
        mov ch, ah
        call cb_mrd
        shr eax, 24
        cmp al, ch
        je .ok
        stc
        ret
.ok:
        clc
        ret

; -> ECX = 4 KB libres para una BAR0 (0 si no hay): por encima de la memoria
; del equipo (en múltiplos de 16 MB: sin el bit 20, que no hace falta A20) y
; lejos de las BAR de los demás (se supone que ninguna pasa de 256 MB). Las
; siguientes, a continuación.
cb_hueco:
        mov ecx, [cs:cb_sig]
        test ecx, ecx
        jnz .da
        push eax
        push edx
        call cb_tom
        add eax, 0x01FFFFFF         ; redondeado arriba, y 16 MB de margen
        and eax, 0xFF000000
.prueba:
        cmp eax, 0xF0000000
        jae .no
        call cb_choca
        jnc .vale
        lea eax, [edx+0x10FFFFFF]
        and eax, 0xFF000000
        jmp .prueba
.no:
        xor eax, eax
.vale:
        mov ecx, eax
        pop edx
        pop eax
        test ecx, ecx
        jz .r
.da:
        push ecx
        add ecx, 0x1000
        mov [cs:cb_sig], ecx
        pop ecx
.r:
        ret

; EAX = dirección: ¿cae en una BAR de memoria de otro (supuesta de 256 MB)?
; -> CF y EDX = esa BAR
cb_choca:
        push bx
        push ecx
        push di
        push si
        xor bx, bx
.d:
        xor di, di
        call cb_cfg_rd
        jc .s
        cmp cx, 0xFFFF
        je .s
        mov di, 0x0C
        call cb_cfg_rd
        shr ecx, 16
        and cl, 0x7F
        mov si, 6                   ; BAR según la cabecera: 0, 6; 1, 2; 2, 1
        cmp cl, 0
        je .b0
        mov si, 2
        cmp cl, 1
        je .b0
        mov si, 1
        cmp cl, 2
        jne .s
.b0:
        mov di, 0x10
.b:
        call cb_cfg_rd
        test cl, 1                  ; de E/S
        jnz .sb
        and ecx, 0xFFFFFFF0
        cmp ecx, 0x00100000
        jb .sb
        cmp eax, ecx
        jb .sb
        mov edx, eax
        sub edx, ecx
        cmp edx, 0x10000000
        jb .choca
.sb:
        add di, 4
        dec si
        jnz .b
.s:
        inc bx
        cmp bx, [cs:cb_tope]
        jb .d
        clc
        jmp .r
.choca:
        mov edx, ecx
        stc
.r:
        pop si
        pop di
        pop ecx
        pop bx
        ret

; -> EAX = el final de la memoria (INT 15h E820h: lo más alto por debajo de
; F0000000h; si no, E801h; si no, 16 MB)
cb_tom:
        push ebx
        push ecx
        push edx
        push esi
        push edi
        push es
        push cs
        pop es
        xor esi, esi
        xor ebx, ebx
.e:
        mov eax, 0xE820
        mov edx, 0x534D4150         ; 'SMAP'
        mov ecx, 20
        mov di, cb_e820
        int 0x15
        jc .e801
        cmp eax, 0x534D4150
        jne .e801
        cmp dword [cs:cb_e820+4], 0
        jne .sig
        mov eax, [cs:cb_e820]
        cmp eax, 0xF0000000
        jae .sig
        add eax, [cs:cb_e820+8]
        jc .tope
        cmp dword [cs:cb_e820+12], 0
        je .m
.tope:
        mov eax, 0xF0000000
.m:
        cmp eax, esi
        jbe .sig
        mov esi, eax
.sig:
        test ebx, ebx
        jnz .e
.e801:
        test esi, esi
        jnz .fin
        mov ax, 0xE801
        xor cx, cx
        xor dx, dx
        int 0x15
        jc .k
        test cx, cx
        jnz .cd
        test dx, dx
        jnz .cd
        mov dx, bx
.cd:
        movzx esi, dx
        shl esi, 16
.k:
        add esi, 0x01000000
.fin:
        mov eax, esi
        pop es
        pop edi
        pop esi
        pop edx
        pop ecx
        pop ebx
        ret

; ---- la ranura CS:BP que acaba de encontrar pc_busca: ¿de un puente? ----
cb_asocia:
        pushad
        mov byte [cs:bp+R_CB], 0
        mov si, cb_tab
        movzx cx, byte [cs:cb_n]
.l:
        jcxz .r
        mov ax, [cs:si+CT_PUERTO]
        cmp ax, [cs:bp+R_PUERTO]
        jne .s
        mov al, [cs:si+CT_OFF]
        cmp al, [cs:bp+R_OFF]
        jne .s
        mov byte [cs:bp+R_CB], 1
        mov al, [cs:si+CT_FL]
        mov [cs:bp+R_CBFL], al
        mov ax, [cs:si+CT_BDF]
        mov [cs:bp+R_CBBDF], ax
        mov eax, [cs:si+CT_ID]
        mov [cs:bp+R_CBID], eax
        mov eax, [cs:si+CT_BAR]
        mov [cs:bp+R_CBBAR], eax
        ; como Linux al empezar: el control global (1Eh) y el general (16h)
        ; de los ExCA a 0
        mov ax, 0x1E
        call pc_wr
        mov al, 0x16
        call pc_wr
        jmp .r
.s:
        add si, CT_TAM
        dec cx
        jmp .l
.r:
        popad
        ret

; «puente CardBus TI PCI1250 (104C:AC16)» de la ranura CS:BP
cb_log_nombre:
        push eax
        push si
        mov si, t_cb_nom
        call log_s
        mov eax, [cs:bp+R_CBID]
        call cb_nombre
        call log_s
        mov si, t_cb_par
        call log_s
        mov ax, [cs:bp+R_CBID]
        call log_h4
        mov al, ':'
        call log_c
        mov ax, [cs:bp+R_CBID+2]
        call log_h4
        mov al, ')'
        call log_c
        pop si
        pop eax
        ret

; EAX en hexadecimal (8 cifras)
log_h8:
        push eax
        shr eax, 16
        call log_h4
        pop eax
        jmp log_h4

; ---- datos ----
cb_n        db 0
cb_sig      dd 0
cb_e820     times 20 db 0
cb_tab      times CB_MAX * CT_TAM db 0

t_cb_puente db "Puente CardBus ", 0
t_cb_par    db " (", 0
t_cb_orden  db "): orden ", 0
t_cb_ctl    db "h, control ", 0
t_cb_flecha db "h->", 0
t_cb_ti     db "h, TI 92h=", 0
t_cb_reg    db "h, ", 0
t_cb_igual  db "h=", 0
t_cb_exca   db "h, ExCA por ", 0
t_cb_noexca db "h, sin ExCA por puertos (44h no se deja)", 0
t_cb_bar    db ", BAR0 ", 0
t_cb_puesta db " (puesta)", 0
t_cb_nocont db " no contesta: sin registros del zócalo", 0
t_cb_sinbar db "sin hueco en la memoria", 0
t_cb_nom    db "puente CardBus ", 0

