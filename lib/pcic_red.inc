; =============================================================================
;  Hispa-DOS - PCMCIA: las tarjetas de RED NE2000 (DP8390) de 16 bits, como
;  la Accton EN2216: configurarlas para HSPRED (puertos, IRQ, COR) y dejar
;  publicado dónde están (las ranuras R_*, por INT 2Fh AX=DD00h).
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Solo lo incluye HSPPCM.SYS (con PC_RED); PCMBOOT no lo lleva. Escrito con
;  el estándar PC Card (las tuplas CFTABLE_ENTRY: E/S, IRQ), la hoja de datos
;  pública del DP8390 y, para ver qué hacen las tarjetas de verdad, el
;  pcnet_cs.c de Linux (GPL-2.0), solo leído: la MAC en la memoria de
;  atributos (0FF0h) de algunas marcas, el reinicio por el puerto +1Fh, la
;  ventana de 32 puertos de 16 bits «automática» (IOIS16) y el COR con el
;  bit de interrupción por nivel. docs/PCMCIA.md, «Tarjetas de red».
;  Las 3Com EtherLink III (3C589) van aparte, en lib/pcic_el3.inc (R_CHIP).
; =============================================================================

RED_MAXENT  equ 8                   ; entradas CFTABLE que se guardan
; una entrada (8 octetos): índice, líneas de E/S, ancho (bit 0: 8 bits, bit
; 1: 16 bits, bit 7: lleva rango), -, base del rango, máscara de IRQ
RE_E_IDX    equ 0
RE_E_LIN    equ 1
RE_E_ANCHO  equ 2
RE_E_BASE   equ 4
RE_E_IRQ    equ 6

%macro RPORT 1
        mov dx, [cs:bp+R_IO]
        add dx, %1
%endmacro

; -----------------------------------------------------------------------------
;  pc_red: la tarjeta de CS:BP, encendida y con el CIS leído (FUNCID 06h).
;  -> CF = 0: configurada, R_ESTADO = RE_RED (todo en el registro);
;     CF = 1: SI = el motivo y R_FALLO puesto (pc_prepara la apaga).
; -----------------------------------------------------------------------------
pc_red:
        push eax
        push ebx
        push ecx
        push edx
        push edi
        call red_cis
        call red_nombre
        mov byte [cs:bp+R_CHIP], RC_NE
%ifndef PRUEBA_RED
        ; ¿una 3Com EtherLink III (3C589)? Lo suyo, en lib/pcic_el3.inc
        call el_es_3com
        jnc .ne
        call el_red
        jc .mal
        jmp .irq
.ne:
        ; ¿una Wi-Fi con el chip Hermes (Lucent WaveLAN/ORiNOCO)? Lo suyo, en
        ; lib/pcic_wl.inc: sin IRQ (la mira el núcleo Wi-Fi en cada tic)
        call wl_es_hermes
        jnc .nw
        call wl_red
        jc .mal
        jmp .lista
.nw:
%endif
        ; ---- la entrada y los 32 puertos ----
        mov si, red_ent
        movzx cx, byte [cs:red_n]
        jcxz .sin_ent
.e:
        mov al, [cs:si+RE_E_LIN]
        test al, al
        jz .sig
        cmp al, 5                   ; menos de 32 puertos: no es la NE2000
        jb .sig
        cmp al, 10
        jae .fija
        ; decodifica pocas líneas: vale cualquier sitio alineado a 32 (el
        ; primero libre; /P: es para la tarjeta de disco)
        push si
        mov si, red_io_cand
.c:
        mov dx, [cs:si]
        add si, 2
        test dx, dx
        jz .c_no
        call red_libres32
        jc .c
        pop si
        jmp .tengo
.c_no:
        pop si
        jmp .sig
.fija:
        ; decodifica la dirección entera: la de su rango
        test byte [cs:si+RE_E_ANCHO], 0x80
        jz .sig
        mov dx, [cs:si+RE_E_BASE]
        call red_libres32
        jnc .tengo
.sig:
        add si, 8
        loop .e
        mov byte [cs:bp+R_FALLO], FA_PUERTO
        mov si, t_r_noio
        jmp .mal
.sin_ent:
        mov byte [cs:bp+R_FALLO], FA_PUERTO
        mov si, t_r_noent
        jmp .mal
.tengo:
        mov [cs:bp+R_IO], dx
        mov [cs:red_e], si
        mov al, [cs:si+RE_E_IDX]
        mov [cs:bp+R_IDX], al
        mov al, [cs:si+RE_E_LIN]
        mov [cs:bp+R_LINEAS], al
        ; el ancho: 16 bits (con IOIS16: la tarjeta dice en cada acceso si
        ; es de 16) salvo que el CIS diga solo 8
        mov byte [cs:bp+R_ANCHO], 16
        mov al, [cs:si+RE_E_ANCHO]
        and al, 3
        cmp al, 1
        jne .an
        mov byte [cs:bp+R_ANCHO], 8
.an:
%ifndef PRUEBA_RED
        ; ---- el COR: el índice y el bit de la interrupción por nivel ----
        mov ax, [cs:bp+R_CFGB]
        shr ax, 12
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
        ; ---- la ventana de E/S 0: 32 puertos ----
        mov dx, [cs:bp+R_IO]
        mov al, PC_IO0
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        add dx, 31
        inc al
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        mov al, PC_IOCTL
        call pc_rd
        and al, 0xF0
        cmp byte [cs:bp+R_ANCHO], 8
        je .w8
        or al, 0x02                 ; 16 bits según IOIS16
.w8:
        mov ah, al
        mov al, PC_IOCTL
        call pc_wr
        mov ax, PC_ADDRWIN | (0x40 << 8)
        call pc_wr
        mov ax, PC_INTCTL | (0x60 << 8) ; tarjeta de E/S, aún sin IRQ
        call pc_wr
        mov ax, 20
        call espera_ms
%endif
        ; ---- ¿contesta? reinicio del DP8390 (leer y escribir +1Fh) ----
        call red_reinicia
        jnc .vive
        mov byte [cs:bp+R_FALLO], FA_RED
        mov si, t_r_nocont
        jmp .mal
.vive:
%ifndef PRUEBA_RED
        call red_mac_atrib
%endif
        ; ---- la IRQ ----
.irq:
        call red_irq
%ifndef PRUEBA_RED
        cmp byte [cs:bp+R_CHIP], RC_EL3
        jne .lista
        call el_calla               ; sin interrupciones hasta HSPRED
%endif
.lista:
        ; ---- lista ----
        mov byte [cs:bp+R_ESTADO], RE_RED
        mov byte [cs:bp+R_FALLO], 0
        mov byte [cs:bp+R_CSC], 0
        call red_log
        pop edi
        pop edx
        pop ecx
        pop ebx
        pop eax
        clc
        ret
.mal:
        pop edi
        pop edx
        pop ecx
        pop ebx
        pop eax
        stc
        ret

; ¿32 puertos libres desde DX? (todos se leen FFh) -> CF si no
red_libres32:
        call pc_puertos_libres
        jc .r
        add dx, 16
        call pc_puertos_libres
        lea dx, [edx-16]            ; (sin tocar CF)
.r:
        ret

; reiniciar el DP8390 y dejarlo parado -> CF si no contesta
red_reinicia:
        push ax
        push cx
        push dx
        RPORT 0
        in al, dx
        cmp al, 0xFF
        je .no
        mov al, 0x21                ; parado, sin DMA, página 0
        out dx, al
        RPORT 0x1F
        in al, dx
        out dx, al
        mov cx, 20
.w:
        RPORT 0x07
        in al, dx
        test al, 0x80               ; RST
        jnz .ok
        mov ax, 1
        call espera_ms
        loop .w
        jmp .no
.ok:
        mov al, 0xFF
        out dx, al
        RPORT 0x0F
        xor al, al
        out dx, al                  ; IMR = 0
        pop dx
        pop cx
        pop ax
        clc
        ret
.no:
        pop dx
        pop cx
        pop ax
        stc
        ret

; -----------------------------------------------------------------------------
;  Las CFTABLE_ENTRY del CIS guardado -> red_ent / red_n. La entrada «por
;  omisión» (bit 6) deja su E/S y su IRQ a las siguientes.
; -----------------------------------------------------------------------------
red_cis:
        pushad
        mov byte [cs:red_n], 0
        mov dword [cs:red_def], 0
        mov dword [cs:red_def+4], 0
        lea si, [bp+R_CIS]
        lea bx, [bp+R_CIS+CIS_TAM-2]
.t:
        cmp si, bx
        ja .fin
        mov al, [cs:si]
        cmp al, 0xFF
        je .fin
        test al, al
        jnz .n0
        inc si
        jmp .t
.n0:
        movzx cx, byte [cs:si+1]
        cmp cl, 0xFF
        je .fin
        cmp al, 0x1B
        jne .sig
        lea di, [si+2]
        call red_ent1
.sig:
        add si, 2
        add si, cx
        jmp .t
.fin:
        popad
        ret

; una entrada en CS:DI, CX octetos
red_ent1:
        pushad
        mov dx, di
        add dx, cx                  ; fin
        ; la entrada nueva, en red_tmp (con lo de la de por omisión)
        mov eax, [cs:red_def]
        mov [cs:red_tmp], eax
        mov eax, [cs:red_def+4]
        mov [cs:red_tmp+4], eax
        mov bl, [cs:di]
        mov [cs:red_ib], bl
        inc di
        mov al, bl
        and al, 0x3F
        mov [cs:red_tmp+RE_E_IDX], al
        test bl, 0x80
        jz .noif
        inc di
.noif:
        cmp di, dx
        jae .fin
        mov ah, [cs:di]             ; los campos
        mov [cs:red_ft], ah
        inc di
        mov cl, ah
        and cl, 3
.pw:
        test cl, cl
        jz .tm
        call cis_pw
        dec cl
        jmp .pw
.tm:
        test ah, 0x04
        jz .io
        mov al, [cs:di]
        inc di
        mov ch, al
        and al, 3
        cmp al, 3
        je .t1
        call cis_ext
.t1:
        mov al, ch
        shr al, 2
        and al, 7
        cmp al, 7
        je .t2
        call cis_ext
.t2:
        mov al, ch
        shr al, 5
        cmp al, 7
        je .io
        call cis_ext
.io:
        test ah, 0x08
        jz .irq
        cmp di, dx
        jae .fin
        mov al, [cs:di]
        inc di
        mov cl, al
        and cl, 0x1F
        mov [cs:red_tmp+RE_E_LIN], cl
        mov cl, al
        shr cl, 5
        and cl, 3                   ; bit 5: 8 bits, bit 6: 16 bits
        mov [cs:red_tmp+RE_E_ANCHO], cl
        mov word [cs:red_tmp+RE_E_BASE], 0
        test al, 0x80
        jz .irq
        ; los rangos: se guarda el primero
        mov al, [cs:di]
        inc di
        mov cl, al
        and cl, 0x0F
        inc cl                      ; cuántos
        mov ch, al
        shr ch, 4
        and ch, 3                   ; octetos de la dirección: 0, 1, 2, 4
        cmp ch, 3
        jne .s1
        inc ch
.s1:
        mov bh, al
        shr bh, 6                   ; octetos de la longitud
        cmp bh, 3
        jne .s2
        inc bh
.s2:
        or byte [cs:red_tmp+RE_E_ANCHO], 0x80
        push si
        xor si, si                  ; la base del primero
        mov bl, 1
.r:
        ; dirección
        push cx
        movzx cx, ch
        xor ax, ax
        cmp cx, 0
        je .ra
        mov al, [cs:di]
        cmp cx, 1
        je .ra
        mov ah, [cs:di+1]
.ra:
        add di, cx
        pop cx
        test bl, bl
        jz .rb
        mov si, ax
        xor bl, bl
.rb:
        push cx
        movzx cx, bh
        add di, cx
        pop cx
        dec cl
        jnz .r
        mov [cs:red_tmp+RE_E_BASE], si
        pop si
.irq:
        mov ah, [cs:red_ft]
        test ah, 0x10
        jz .fin
        cmp di, dx
        jae .fin
        mov al, [cs:di]
        inc di
        test al, 0x10               ; con máscara
        jz .uno
        mov ax, [cs:di]
        add di, 2
        mov [cs:red_tmp+RE_E_IRQ], ax
        jmp .fin
.uno:
        and al, 0x0F
        mov cl, al
        mov ax, 1
        shl ax, cl
        mov [cs:red_tmp+RE_E_IRQ], ax
.fin:
        ; por omisión: lo que sigue la hereda
        mov bl, [cs:red_ib]
        mov al, [cs:red_tmp+RE_E_IDX]
        test bl, 0x40
        jz .nd
        mov eax, [cs:red_tmp]
        mov [cs:red_def], eax
        mov eax, [cs:red_tmp+4]
        mov [cs:red_def+4], eax
        mov al, [cs:red_tmp+RE_E_IDX]
.nd:
        test al, al                 ; la 0 es la de memoria
        jz .r0
        movzx bx, byte [cs:red_n]
        cmp bx, RED_MAXENT
        jae .r0
        shl bx, 3
        add bx, red_ent
        mov eax, [cs:red_tmp]
        mov [cs:bx], eax
        mov eax, [cs:red_tmp+4]
        mov [cs:bx+4], eax
        inc byte [cs:red_n]
.r0:
        popad
        ret

; -----------------------------------------------------------------------------
;  El nombre corto, de VERS_1: «ACCTON» «EN2216-PCMCIA-ETHERNET» ->
;  «Accton EN2216» (la marca, si va toda en mayúsculas, con solo la primera;
;  el producto, hasta el primer guion o espacio). En R_NOMBRE.
; -----------------------------------------------------------------------------
red_nombre:
        pushad
        lea di, [bp+R_NOMBRE]
        mov byte [cs:di], 0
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
        add si, 4                   ; la marca
        lea bx, [di+23]             ; tope (deja el 0)
        ; ¿toda en mayúsculas?
        push si
        mov ah, 1
.m:
        cmp si, dx
        jae .me
        mov al, [cs:si]
        inc si
        test al, al
        jz .me
        cmp al, 'a'
        jb .m
        cmp al, 'z'
        ja .m
        xor ah, ah
        jmp .m
.me:
        pop si
        mov cl, 1                   ; primera letra
.c1:
        cmp si, dx
        jae .fin
        mov al, [cs:si]
        inc si
        test al, al
        jz .prod
        cmp al, 0xFF
        je .fin
        test ah, ah
        jz .p1
        test cl, cl
        jnz .p1
        cmp al, 'A'
        jb .p1
        cmp al, 'Z'
        ja .p1
        or al, 0x20
.p1:
        xor cl, cl
        call .pon
        jmp .c1
.prod:
        lea ax, [bp+R_NOMBRE]
        cmp di, ax
        je .c2
        mov al, ' '
        call .pon
.c2:
        cmp si, dx
        jae .fin
        mov al, [cs:si]
        inc si
        test al, al
        jz .fin
        cmp al, 0xFF
        je .fin
        cmp al, '-'
        je .fin
        cmp al, ' '
        je .fin
        call .pon
        jmp .c2
.fin:
        mov byte [cs:di], 0
.r:
        popad
        ret
.pon:
        cmp di, bx
        jae .pr
        cmp al, ' '
        jb .pr
        cmp al, 0x7E
        ja .pr
        mov [cs:di], al
        inc di
.pr:
        ret

; -----------------------------------------------------------------------------
;  La MAC en la memoria de atributos (0FF0h, octetos pares), como la ponen
;  Accton, Allied Telesis, Kingston... (lo que mira pcnet_cs): vale si
;  empieza por uno de los fabricantes conocidos. -> R_MAC (o ceros)
; -----------------------------------------------------------------------------
red_mac_atrib:
        pushad
        mov dword [cs:bp+R_MAC], 0
        mov word [cs:bp+R_MAC+4], 0
        xor ax, ax
        call pc_mem_on
        push ds
        mov ds, [cs:info+I_MEMSEG]
        mov si, 0x0FF0
        mov di, red_tmp
        mov cx, 6
.l:
        mov al, [si]
        mov [cs:di], al
        add si, 2
        inc di
        loop .l
        pop ds
        call pc_mem_off
        mov si, red_oui
.o:
        cmp byte [cs:si], 0xFF
        je .r
        mov ax, [cs:si]
        cmp ax, [cs:red_tmp]
        jne .n
        mov al, [cs:si+2]
        cmp al, [cs:red_tmp+2]
        je .si
.n:
        add si, 3
        jmp .o
.si:
        mov eax, [cs:red_tmp]
        mov [cs:bp+R_MAC], eax
        mov ax, [cs:red_tmp+4]
        mov [cs:bp+R_MAC+4], ax
.r:
        popad
        ret

; -----------------------------------------------------------------------------
;  La IRQ: la pedida (/IRQ:n; /IRQ:0, ninguna) o la primera de 10, 11, 9, 5
;  y 3 que admita el CIS, que no use nadie (enmascarada en el PIC, sin
;  puerto serie en la 3, ninguna tarjeta PCI en ella) y que LLEGUE de verdad:
;  se le pide a la tarjeta una interrupción (fin de un DMA remoto de 2
;  octetos) y se mira si entra. Sin ninguna: R_IRQ = 0 (HSPRED, por sondeo).
; -----------------------------------------------------------------------------
red_irq:
        pushad
        mov byte [cs:bp+R_IRQ], 0
        mov al, [cs:info+I_IRQPED]
        cmp al, 0xFF
        je .r
        test al, al
        jz .busca
        ; la pedida: tal cual (se prueba, pero se deja aunque no llegue)
        mov [cs:bp+R_IRQ], al
        call red_ruta
        call red_prueba_irq
        jnc .r
        mov byte [cs:red_nollega], 1
        jmp .r
.busca:
        mov si, [cs:red_e]
        mov ax, [cs:si+RE_E_IRQ]
        test ax, ax
        jz .r                       ; el CIS no pide IRQ
        call red_irq_libres         ; BX = las libres
        and bx, ax
        mov si, red_irq_cand
.c:
        movzx cx, byte [cs:si]
        inc si
        jcxz .r
        bt bx, cx
        jnc .c
        mov [cs:bp+R_IRQ], cl
        mov al, cl
        call red_ruta
        call red_prueba_irq
        jnc .r
        ; no llega: se apunta y a la siguiente
        call log_ranura
        push si
        mov si, t_r_irqno
        call log_s
        movzx eax, cl
        call log_d
        mov si, t_r_irqno2
        call log_s
        call log_nl
        pop si
        mov byte [cs:bp+R_IRQ], 0
        xor al, al
        call red_ruta
        jmp .c
.r:
        popad
        ret

; la IRQ AL (0 ninguna) por el PCIC: registro 03h
red_ruta:
%ifndef PRUEBA_RED
        push ax
        mov ah, al
        and ah, 0x0F
        or ah, 0x60                 ; sin reinicio, tarjeta de E/S
        mov al, PC_INTCTL
        call pc_wr
        pop ax
%endif
        ret

; -> BX = IRQ que nadie parece usar (bit n = IRQ n)
red_irq_libres:
        push eax
        push cx
        push dx
        push di
        push si
        push es
        in al, 0xA1
        mov ah, al
        in al, 0x21
        mov bx, ax                  ; enmascaradas = libres
        and bx, ~0x0007             ; 0, 1 y 2 nunca
        xor ax, ax
        mov es, ax
        mov ax, [es:0x402]          ; COM2
        or ax, [es:0x406]           ; COM4
        jz .pci
        and bx, ~0x0008
.pci:
        ; las tarjetas PCI (registro 3Ch) de los buses que diga la BIOS
        push bx
        mov ax, 0xB101
        xor edi, edi
        int 0x1A
        pop bx
        jc .r
        cmp edx, 0x20494350
        jne .r
        mov si, bx                  ; (lo que se va quitando)
        movzx ax, cl
        inc ax
        shl ax, 8
        mov [cs:red_tmp], ax        ; bdf tope
        xor bx, bx
.d:
        push bx
        mov ax, 0xB10A
        xor di, di
        int 0x1A
        pop bx
        jc .sd
        cmp cx, 0xFFFF
        je .sd
        test cx, cx
        jz .sd
        push bx
        mov ax, 0xB108
        mov di, 0x3C
        int 0x1A
        pop bx
        jc .sd
        cmp cl, 15
        ja .sd
        test cl, cl
        jz .sd
        mov ax, 1
        shl ax, cl
        not ax
        and si, ax
.sd:
        inc bx
        cmp bx, [cs:red_tmp]
        jb .d
        mov bx, si
.r:
        ; ni la de la tarjeta de red de la otra ranura (ISA: no se comparte)
        movzx cx, byte [cs:info+I_NRAN]
        mov di, ranuras
.o:
        cmp di, bp
        je .os
        cmp byte [cs:di+R_ESTADO], RE_RED
        jne .os
        movzx ax, byte [cs:di+R_IRQ]
        btr bx, ax
.os:
        add di, R_TAM
        loop .o
        pop es
        pop si
        pop di
        pop dx
        pop cx
        pop eax
        ret

; ¿llega la IRQ [R_IRQ]? -> CF si no
red_prueba_irq:
        pushad
        push es
        mov al, [cs:bp+R_IRQ]
        mov [cs:rp_irq], al
        mov ax, [cs:bp+R_IO]
        mov [cs:rp_base], ax
        movzx bx, byte [cs:rp_irq]
        add bx, 8
        cmp bx, 16
        jb .v
        add bx, 0x70 - 16
.v:
        shl bx, 2
        xor ax, ax
        mov es, ax
        cli
        mov eax, [es:bx]
        mov [cs:rp_viejo], eax
        mov word [es:bx], rp_isr
        mov [es:bx+2], cs
        in al, 0x21
        mov [cs:rp_m1], al
        in al, 0xA1
        mov [cs:rp_m2], al
        mov cl, [cs:rp_irq]
        mov ah, 1
        cmp cl, 8
        jae .esc
        shl ah, cl
        not ah
        in al, 0x21
        and al, ah
        out 0x21, al
        jmp .pr
.esc:
        sub cl, 8
        shl ah, cl
        not ah
        in al, 0xA1
        and al, ah
        out 0xA1, al
        in al, 0x21
        and al, ~0x04
        out 0x21, al
.pr:
        mov byte [cs:rp_visto], 0
        mov al, [cs:bp+R_CHIP]
        mov [cs:rp_chip], al
%ifndef PRUEBA_RED
        cmp al, RC_EL3
        jne .dp
        call el_irq_pide            ; la 3Com: una interrupción de mentira
        jmp .pedida
.dp:
%endif
        ; el DP8390: parado, en bucle, octetos; DMA remoto de 2 octetos
        RPORT 0
        mov al, 0x21
        out dx, al
        RPORT 0x0E
        mov al, 0x48
        out dx, al
        RPORT 0x0C
        mov al, 0x20
        out dx, al
        RPORT 0x0D
        mov al, 0x02
        out dx, al
        RPORT 0x07
        mov al, 0xFF
        out dx, al
        RPORT 0x0A
        mov al, 2
        out dx, al
        inc dx
        xor al, al
        out dx, al
        RPORT 0x08
        out dx, al
        inc dx
        out dx, al
        RPORT 0x0F
        mov al, 0x40                ; RDC
        out dx, al
        RPORT 0
        mov al, 0x0A                ; leer
        out dx, al
        RPORT 0x10
        in al, dx
        in al, dx
.pedida:
        sti
        mov cx, 10
.w:
        cmp byte [cs:rp_visto], 0
        jne .ya
        mov ax, 5
        call espera_ms
        loop .w
.ya:
        cli
%ifndef PRUEBA_RED
        cmp byte [cs:rp_chip], RC_EL3
        jne .dp2
        call el_calla
        jmp .fuera
.dp2:
%endif
        RPORT 0x0F
        xor al, al
        out dx, al
        RPORT 0x07
        mov al, 0xFF
        out dx, al
        RPORT 0
        mov al, 0x21
        out dx, al
.fuera:
        mov al, [cs:rp_m2]
        out 0xA1, al
        mov al, [cs:rp_m1]
        out 0x21, al
        mov eax, [cs:rp_viejo]
        mov [es:bx], eax
        sti
        pop es
        popad
        cmp byte [cs:rp_visto], 1   ; CF si 0
        ret

rp_isr:
        push ax
        push dx
        inc byte [cs:rp_visto]
        mov dx, [cs:rp_base]
%ifndef PRUEBA_RED
        cmp byte [cs:rp_chip], RC_EL3
        jne .dp
        add dx, 0x0E                ; 3Com: sin interrupciones (la línea
        mov ax, 0x7000              ; baja) y la de mentira, vista
        out dx, ax
        mov ax, 0x6841
        out dx, ax
        jmp .eoi
.dp:
%endif
        add dx, 0x0F
        xor al, al
        out dx, al                  ; IMR = 0: la línea baja
        sub dx, 0x0F - 0x07
        mov al, 0xFF
        out dx, al
.eoi:
        mov al, 0x20
        cmp byte [cs:rp_irq], 8
        jb .m
        out 0xA0, al
.m:
        out 0x20, al
        pop dx
        pop ax
        iret

; lo que ha quedado, en el registro
red_log:
        pushad
        call log_ranura
        mov si, t_r_red
        cmp byte [cs:bp+R_CHIP], RC_EL3
        jne .tn
        mov si, t_r_red3
.tn:
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .tw
        mov si, t_r_redw
.tw:
        call log_s
        cmp byte [cs:bp+R_NOMBRE], 0
        je .nn
        mov si, t_r_paren
        call log_s
        lea si, [bp+R_NOMBRE]
        call log_s
        mov al, ')'
        call log_c
.nn:
        mov si, t_r_conf
        call log_s
        mov al, [cs:bp+R_IDX]
        call log_h2
        mov si, t_r_cor
        call log_s
        mov al, [cs:bp+R_COR]
        call log_h2
        mov si, t_r_en
        call log_s
        mov al, [cs:bp+R_CFGBH]
        test al, al
        jz .cb
        call log_h2
.cb:
        mov ax, [cs:bp+R_CFGB]
        call log_h4
        mov si, t_r_es
        call log_s
        mov ax, [cs:bp+R_IO]
        call log_h4
        mov si, t_r_guion
        call log_s
        mov ax, [cs:bp+R_IO]
        add ax, 31
        cmp byte [cs:bp+R_CHIP], RC_EL3
        jne .n32
        sub ax, 16                  ; la 3Com: 16 puertos
.n32:
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .n64
        add ax, 32                  ; la Hermes: 64
.n64:
        call log_h4
        mov si, t_r_h
        call log_s
        movzx eax, byte [cs:bp+R_ANCHO]
        call log_d
        mov si, t_r_bits
        call log_s
        call log_nl
        call log_ranura
        mov si, t_r_irq
        call log_s
        movzx eax, byte [cs:bp+R_IRQ]
        test al, al
        jz .sond
        call log_d
        cmp byte [cs:red_nollega], 0
        je .mac
        mov si, t_r_pedida
        call log_s
        jmp .mac
.sond:
        mov si, t_r_sondeo
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .sd
        mov si, t_r_sondeow
.sd:
        call log_s
.mac:
        mov si, t_r_mac
        call log_s
        cmp dword [cs:bp+R_MAC], 0
        jne .hm
        cmp word [cs:bp+R_MAC+4], 0
        jne .hm
        mov si, t_r_prom
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .pr
        mov si, t_r_promw
.pr:
        call log_s
        jmp .f
.hm:
        lea si, [bp+R_MAC]
        mov cx, 6
.ml:
        mov al, [cs:si]
        inc si
        call log_h2
        cmp cx, 1
        je .mn
        mov al, ':'
        call log_c
.mn:
        loop .ml
        mov si, t_r_atrib
        cmp byte [cs:bp+R_CHIP], RC_EL3
        jne .ma
        mov si, t_r_eeprom
.ma:
        call log_s
.f:
        call log_nl
%ifndef PRUEBA_RED
        cmp byte [cs:bp+R_CHIP], RC_EL3
        jne .r
        call el_log                 ; la 3Com: lo que dice de sí misma
.r:
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .r2
        call wl_log                 ; la Hermes: cómo ha contestado
.r2:
%endif
        popad
        ret

red_io_cand dw 0x300, 0x320, 0x340, 0x360, 0x100, 0x120, 0x140, 0x160, 0x180, 0x1A0, 0x1C0, 0x1E0, 0
red_irq_cand db 10, 11, 9, 5, 3, 0
; los fabricantes que guardan la MAC en 0FF0h de los atributos
red_oui     db 0x00, 0x00, 0xE8         ; Accton
            db 0x00, 0x00, 0xF4         ; Allied Telesis
            db 0x00, 0x20, 0xE8         ; DataTrek
            db 0x00, 0x00, 0x48         ; Epson
            db 0x08, 0x00, 0x5A         ; IBM
            db 0x00, 0x04, 0xAC         ; IBM
            db 0x00, 0x06, 0x29         ; IBM
            db 0x00, 0x60, 0x87         ; Kansai
            db 0x00, 0xA0, 0xB0         ; I-O DATA
            db 0x00, 0xC0, 0xF0         ; Kingston
            db 0xE2, 0x0C, 0x0F         ; Kingston
            db 0x00, 0xA0, 0x0C         ; NE2000 compatibles
            db 0x00, 0x00, 0x65         ; Network General
            db 0x00, 0x80, 0x45         ; Panasonic
            db 0x00, 0x20, 0xCB         ; SCM
            db 0x00, 0x00, 0x4C         ; NEC
            db 0xFF
red_n       db 0
red_ib      db 0
red_ft      db 0
red_nollega db 0
red_e       dw 0
red_def     times 8 db 0
red_tmp     times 8 db 0
red_ent     times RED_MAXENT * 8 db 0
rp_irq      db 0
rp_visto    db 0
rp_m1       db 0
rp_m2       db 0
rp_base     dw 0
rp_chip     db 0
rp_viejo    dd 0

t_r_noio    db "no hay 32 puertos libres para la tarjeta de red (300h, 320h, 340h, 360h, 100h-1E0h).", 0
t_r_noent   db "el CIS de la tarjeta de red no tiene ninguna configuración de E/S.", 0
t_r_nocont  db "la tarjeta de red no contesta en sus puertos (¿no es una NE2000?).", 0
t_r_irqno   db "la IRQ ", 0
t_r_irqno2  db " no llega (se prueba otra).", 0
t_r_red     db "red NE2000", 0
t_r_red3    db "red 3Com EtherLink III", 0
t_r_redw    db "Wi-Fi Hermes", 0
t_r_sondeow db "ninguna (el núcleo Wi-Fi, HSPWIFI, mirará la tarjeta en cada tic del reloj)", 0
t_r_promw   db "la de su firmware (la lee HSPWIFI).", 0
t_r_eeprom  db " (de su EEPROM).", 0
t_r_paren   db " (", 0
t_r_conf    db ": configuración ", 0
t_r_cor     db "h (COR ", 0
t_r_en      db "h en ", 0
t_r_es      db "h), E/S ", 0
t_r_guion   db "h-", 0
t_r_h       db "h, ", 0
t_r_bits    db " bits.", 0
t_r_irq     db "IRQ ", 0
t_r_pedida  db " (pedida con /IRQ; la prueba no la ha visto llegar)", 0
t_r_sondeo  db "ninguna (HSPRED mirará la tarjeta en cada tic del reloj)", 0
t_r_mac     db ", MAC ", 0
t_r_prom    db "la de su PROM (la lee HSPRED).", 0
t_r_atrib   db " (de la memoria de atributos).", 0

%ifndef PRUEBA_RED
%include "pcic_el3.inc"
%include "pcic_wl.inc"
%endif
