; =============================================================================
;  HSPPCM.SYS - PCMCIA (PC Card de 16 bits) para Hispa-DOS: las tarjetas de
;  disco «PC Card ATA» (CompactFlash con su adaptador, discos PCMCIA) como
;  una unidad más, con inserción y extracción en caliente.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  CONFIG.SYS:  DEVICE=C:\HISPADOS\HSPPCM.SYS [/Q] [/3V] [/P:hhh] [/M:hhhh]
;
;  El controlador es el «PCIC» de los portátiles de los 90: Intel 82365SL o
;  un compatible (Cirrus Logic CL-PD6710/672x/6729, Vadem, Ricoh...), por
;  los puertos 3E0h-3E1h (o 3E2h-3E3h). Lo de la tarjeta (encenderla, leer
;  su CIS, configurarla, el disco ATA) está en lib/pcic.inc, que comparte
;  con el arranque desde la tarjeta (boot/pcmboot.asm). docs/PCMCIA.md.
;
;  - Una unidad (la letra la da el núcleo: soporte extraíble, de la X: hacia
;    abajo): la primera tarjeta de disco que haya en cualquier ranura.
;  - Sin IRQ: la tarjeta se mira por sondeo (en cada «¿ha cambiado el
;    disco?» del núcleo) y el disco va por E/S programada.
;  - INT 2Fh AH=DDh (PCMCIA.COM): AL=00h ¿está? (AL=FFh, BX=4850h 'HP',
;    ES:DI = la información: lib/pcic.inc, I_*), AL=01h quitar con
;    seguridad (vacía la caché de la tarjeta y la apaga; AX=0 hecho, 1 no
;    hay tarjeta), AL=02h volver a mirar (AX=0 hay disco, 1 no).
;  /Q: sin el registro en pantalla al arrancar (solo la línea final).
;  /3V: la tarjeta a 3,3 V (solo con Cirrus Logic; por omisión, 5 V).
;  /P:hhh: los 16 puertos de la tarjeta (por omisión, el primer hueco libre
;  desde 100h). /M:hhhh: segmento de la ventana de 4 KB para leer el CIS
;  (por omisión, el primer hueco libre desde D000h).
;  Tarjetas de RED NE2000 (Accton EN2216 y demás de pcnet_cs; FUNCID 06h):
;  lib/pcic_red.inc les da 32 puertos (300h, 320h...; o /P:), una IRQ que
;  llegue de verdad (o /IRQ:n; /IRQ:0, ninguna: por sondeo) y su COR, y las
;  deja en las ranuras (R_ESTADO = RE_RED, R_IO, R_IRQ, R_MAC...) para HSPRED.
;  Y las 3Com EtherLink III (3C589; MANFID 0101h/0589h): lib/pcic_el3.inc les
;  da 16 puertos, el COR (en 10000h), la IRQ y la MAC de su EEPROM (R_CHIP).
;  Con -DPRUEBA_RED (HSPPCMR.SYS, solo para las pruebas en QEMU, que no tiene
;  PCMCIA): sin PCIC; la «tarjeta» es la ne2k_isa ya puesta en /P: (300h).
; =============================================================================
        cpu 386
        bits 16
        org 0

VERSION     equ 0x0102              ; 1.2 (tarjetas de red: NE2000 y 3Com 3C589)
%define PC_RED
LOG_TAM     equ 1536

header:
        dw 0xFFFF, 0xFFFF
        dw 0x0802                   ; bloque, soporte extraíble, sectores de 32 bits
        dw strategy
        dw interrupt
        db 1, "HSPPCM "

req         dd 0
bpb:        dw 512
            times 23 db 0
bpbarr      dw bpb
eco         db 0
ubp         dw 0                    ; la ranura de la unidad (0 = ninguna)
old2f       dd 0
cabia       db 0                    ; «ha cambiado» pendiente de decir

strategy:
        mov [cs:req], bx
        mov [cs:req+2], es
        retf

interrupt:
        pushad
        push ds
        push es
        lds bx, [cs:req]
        mov al, [bx+2]
        cmp al, 0
        je init
        cmp al, 1
        je .media
        cmp al, 2
        je .bpb
        cmp al, 4
        je .read
        cmp al, 8
        je .write
        cmp al, 9
        je .write
.done:
        mov word [bx+3], 0x0100
.out:
        pop es
        pop ds
        popad
        retf
.media:
        call mira_unidad
        cmp byte [cs:cabia], 0      ; (auditoría) un cambio visto al leer o escribir
        je .m1
        mov byte [cs:cabia], 0
        mov al, 0xFF
.m1:
        lds bx, [cs:req]
        mov [bx+0x0E], al
        jmp .done
.bpb:
        call asegura
        lds bx, [cs:req]
        jc .nrdy
        mov word [bx+0x12], bpb
        mov [bx+0x14], cs
        jmp .done
.nrdy:
        mov word [bx+3], 0x8102     ; unidad no preparada
        jmp .out
.read:
        mov byte [cs:ata_dir], 0
        jmp .rw
.write:
        mov byte [cs:ata_dir], 1
.rw:
        ; (auditoría 02/12/2026, ALTO) si la unidad tenía ya su tarjeta y esa
        ; se ha sacado o cambiado, no se busca otra aquí: el núcleo aún no lo
        ; sabe (lo ve en MEDIA CHECK) y leería o escribiría en la nueva con
        ; los sectores, la FAT y el directorio de la vieja. «No preparada»,
        ; y MEDIA CHECK dirá «cambiado»
        mov bp, [cs:ubp]
        test bp, bp
        jz .rw0
        cmp byte [cs:cabia], 0
        jne .cambiada
        call pc_mira
        jne .cambiada
        test byte [cs:bp+R_CSC], 0x08
        jnz .cambiada
        cmp byte [cs:bp+R_ESTADO], RE_LISTA
        jne .cambiada
.rw0:
        call asegura
        lds bx, [cs:req]
        jnc .rw1
        mov word [bx+0x12], 0
        jmp .nrdy
.cambiada:
        mov byte [cs:cabia], 1
        lds bx, [cs:req]
        mov word [bx+0x12], 0
        jmp .nrdy
.rw1:
        mov bp, [cs:ubp]
        movzx eax, word [bx+0x14]
        cmp ax, 0xFFFF
        jne .s
        mov eax, [bx+0x1A]
.s:
        ; que no se salga de la tarjeta ni dé la vuelta
        add eax, [cs:bp+R_PART]
        jc .range
        movzx ecx, word [bx+0x12]
        mov edx, eax
        add edx, ecx
        jc .range
        cmp edx, [cs:bp+R_SECT]
        ja .range
        mov ebx, eax
        mov ax, [cs:bp+R_IO]
        mov [cs:ata_base], ax
        les di, [cs:req]
        mov cx, [es:di+0x12]
        push cx
        les di, [es:di+0x0E]
        call ata_rw
        pop ax
        lds bx, [cs:req]
        pushf
        sub ax, cx                  ; los hechos
        movzx eax, ax
        lea si, [bp+R_LEC]
        cmp byte [cs:ata_dir], 0
        je .cuenta
        lea si, [bp+R_ESC]
.cuenta:
        add [cs:si], eax
        popf
        jnc .done
        mov [bx+0x12], ax
        mov al, [cs:ata_st]
        mov [cs:bp+R_ATAST], al
        mov al, [cs:ata_er]
        mov [cs:bp+R_ATAER], al
        ; ¿se ha sacado?
        call pc_mira
        je .err
        mov word [cs:ubp], 0
        mov byte [cs:bp+R_ESTADO], RE_VACIA
        jmp .nrdy
.err:
        mov word [bx+3], 0x810C     ; error general
        jmp .out
.range:
        mov word [bx+0x12], 0
        mov word [bx+3], 0x8108     ; sector no encontrado
        jmp .out

; ¿ha cambiado la tarjeta? -> AL = 1 la misma, FFh cambiada (o ninguna)
mira_unidad:
        mov bp, [cs:ubp]
        test bp, bp
        jz .cambio
        call pc_mira
        jne .fuera
        test byte [cs:bp+R_CSC], 0x08   ; sacada y metida otra
        jnz .otra
        cmp byte [cs:bp+R_ESTADO], RE_LISTA
        jne .cambio
        mov al, 1
        ret
.fuera:
        call pc_apaga
        mov byte [cs:bp+R_ESTADO], RE_VACIA
        mov word [cs:ubp], 0
        jmp .cambio
.otra:
        mov byte [cs:bp+R_ESTADO], RE_PUESTA
        mov word [cs:ubp], 0
.cambio:
        mov al, 0xFF
        ret

; que la unidad tenga una tarjeta de disco lista (si hace falta, se busca
; en todas las ranuras y se prepara) -> CS:[ubp]; CF si no hay
asegura:
%ifdef PRUEBA_RED
        stc                         ; (sin PCIC: ningún disco)
        ret
%endif
        mov bp, [cs:ubp]
        test bp, bp
        jz .busca
        call pc_mira
        jne .busca
        test byte [cs:bp+R_CSC], 0x08
        jnz .busca
        cmp byte [cs:bp+R_ESTADO], RE_LISTA
        jne .busca
        clc
        ret
.busca:
        mov word [cs:ubp], 0
        xor cx, cx
.l:
        cmp cl, [cs:info+I_NRAN]
        jae .no
        imul bp, cx, R_TAM
        add bp, ranuras
        inc cx
        call pc_mira
        je .hay
        ; vacía: si estaba encendida (o quitada), se apaga
        cmp byte [cs:bp+R_ESTADO], RE_VACIA
        je .l
        call pc_apaga
        mov byte [cs:bp+R_ESTADO], RE_VACIA
        jmp .l
.hay:
        mov al, [cs:bp+R_ESTADO]
        test byte [cs:bp+R_CSC], 0x08
        jnz .nueva
        ; la misma tarjeta: quitada con seguridad (hasta sacarla), de otra
        ; clase o que ya falló, no se vuelve a probar
        cmp al, RE_QUITADA
        je .l
        cmp al, RE_NODISCO
        je .l
        cmp al, RE_FALLO
        je .l
        cmp al, RE_RED              ; la de red ya está (es de HSPRED)
        je .l
.nueva:
        and byte [cs:bp+R_CSC], ~0x08
        push cx
        call pc_prepara
        jc .mal
        call pc_particion
        jc .nofat
        ; la BPB del sector de arranque de la partición
        push si
        push di
        mov si, sbuf + 0x0B
        mov di, bpb
        mov cx, 25
.cp:
        mov al, [cs:si]
        mov [cs:di], al
        inc si
        inc di
        loop .cp
        pop di
        pop si
        pop cx
        mov [cs:ubp], bp
        mov al, [cs:bp+R_NUM]
        mov [cs:info+I_UNIDAD], al
        clc
        ret
.nofat:
        mov byte [cs:bp+R_ESTADO], RE_FALLO
        call log_ranura
        push si
        mov si, t_nofat
        cmp byte [cs:bp+R_FALLO], FA_LEER
        jne .nf
        mov si, t_noleer
.nf:
        call log_s
        call log_nl
        pop si
.mal:
        pop cx
        jmp .l
.no:
        mov byte [cs:info+I_UNIDAD], 0xFF
        stc
        ret

; ---- INT 2Fh AH=DDh ----
int2f:
        cmp ah, 0xDD
        jne .otro
        cmp al, 2                   ; (auditoría 02/12/2026) solo 00h-02h; lo
        jbe .mio                    ; demás, al de antes (antes, cualquier AL
.otro:                              ; hacía lo de 02h)
        jmp far [cs:old2f]
.mio:
        cmp al, 0
        jne .a1
        mov al, 0xFF
        mov bx, 0x4850
        mov cx, VERSION
        push cs
        pop es
        mov di, info
        iret
.a1:
        pushad
        push ds
        push es
        cmp al, 1
        jne .a2
        ; quitar con seguridad: vaciar la caché de la tarjeta, pararla y
        ; apagar la ranura; hasta que se saque, no se vuelve a usar
        mov bp, [cs:ubp]
        mov ax, 1
        test bp, bp
        jz .ret
        mov ax, [cs:bp+R_IO]
        mov [cs:ata_base], ax
        call ata_vacia
        mov ax, 2                   ; (auditoría 02/12/2026) si no se ha podido
        jc .ret                     ; vaciar su caché, no se apaga ni se dice
                                    ; «hecho»: lo de la caché se perdería
        call pc_apaga
        mov byte [cs:bp+R_ESTADO], RE_QUITADA
        mov word [cs:ubp], 0
        mov byte [cs:info+I_UNIDAD], 0xFF
        call log_ranura
        mov si, t_quitada
        call log_s
        call log_nl
        xor ax, ax
        jmp .ret
.a2:
        call asegura
        mov ax, 0
        jnc .ret
        inc ax
.ret:
        mov bp, sp
        mov [bp+4+28], ax           ; el AX guardado por PUSHAD
        pop es
        pop ds
        popad
        iret

%include "pcic.inc"
%include "pcic_red.inc"

t_quitada   db "quitada con seguridad: ya se puede sacar.", 0
t_nofat     db "la tarjeta no tiene ninguna partición FAT (¿sin formato?).", 0
t_noleer    db "no se puede leer el primer sector de la tarjeta.", 0

info:
            db "HPCM"
            db 1, 0                 ; formato, origen: HSPPCM.SYS
            times I_TAM - 6 db 0
ranuras:    times MAXRAN * R_TAM db 0
sbuf:       times 512 db 0
log_buf:    times LOG_TAM db 0
resident_end:

; -----------------------------------------------------------------------------
;  Inicialización (se descarta tras cargar)
; -----------------------------------------------------------------------------
init:
        mov word [cs:info+I_LOG], log_buf
        mov word [cs:info+I_RAN], ranuras
        mov word [cs:info+I_RTAM], R_TAM
        mov byte [cs:info+I_UNIDAD], 0xFF
        mov byte [cs:info+I_LETRA], 0xFF
        call opciones
        jc .ayuda
        ; ¿arrancado desde la tarjeta? (PCMBOOT: INT 13h AX=DD00h) Entonces
        ; la ranura del disco es suya: tocarla dejaría el sistema sin disco.
        ; HSPPCM solo se queda para una tarjeta de RED en la otra ranura
        ; («solo red»: sin unidad, sin tocar la de PCMBOOT)
        mov ax, 0xDD00
        mov bx, 0x5043
        mov dl, 0x80
        push ds
        push es
        stc
        int 0x13
        mov [cs:pb_inf], di
        mov [cs:pb_inf+2], es
        pop es
        pop ds
        jc .sin_pcmboot
        cmp bx, 0x4850
        jne .sin_pcmboot
        mov dx, msg_pcmboot
        push es
        les di, [cs:pb_inf]
        mov al, 0
        cmp dword [es:di+I_FIRMA], 'HPCM'
        jne .pb_no                  ; (sin su información: no se toca nada)
        cmp byte [es:di+I_UNIDAD], MAXRAN
        jae .pb_no
        inc ax
.pb_no:
        pop es
        test al, al
        jz .no_carga
        mov byte [cs:solo_red], 1
        mov byte [cs:info+I_ORIGEN], 2
.sin_pcmboot:
        mov byte [cs:eco], 1
        cmp byte [cs:callado], 0
        je .eco
        mov byte [cs:eco], 0
.eco:
%ifdef PRUEBA_RED
        call prueba_red
        jmp .rf2
%endif
        call pc_busca
        jnc .hay
        mov byte [cs:eco], 0
        mov dx, msg_nopcic
        cmp byte [cs:solo_red], 0
        je .no_carga
        mov dx, msg_pcmboot
        jmp .no_carga
.hay:
        call pc_log_chip
        call pc_elige_mem           ; (auditoría 05/12/2026) la ventana, ya: es la nuestra
        ; ¿arrancado de la tarjeta por la BIOS (sin PCMBOOT)? Su ranura es
        ; el disco del sistema: como con PCMBOOT, ni tocarla
        cmp byte [cs:solo_red], 0
        jne .yaorig
        call de_la_bios
.yaorig:
        ; cada ranura: sin interrupción de cambios pero con su aviso (el
        ; bit de «tarjeta metida o sacada» del registro 04h solo se pone
        ; con él), apagada si estaba vacía
        xor cx, cx
.r:
        cmp cl, [cs:info+I_NRAN]
        jae .rf
        imul bp, cx, R_TAM
        add bp, ranuras
        cmp byte [cs:solo_red], 0
        je .rr
        call de_sistema             ; la del disco del sistema: ni tocarla
        jnc .rr
        inc cx
        jmp .r
.rr:
        mov ax, PC_CSCINT | (0x08 << 8)
        call pc_wr
        call pc_mira
        je .rn
        call log_ranura
        mov si, t_vacia
        call log_s
        call log_nl
        call pc_apaga
.rn:
        or byte [cs:bp+R_CSC], 0x08 ; la primera vez, como recién metida
        inc cx
        jmp .r
.rf:
        cmp byte [cs:solo_red], 0
        jne .rf1
        call asegura
.rf1:
        ; las demás tarjetas que aún no se han mirado (una de red en la otra
        ; ranura): se preparan ya, que HSPRED las quiere al cargarse. Un
        ; segundo disco se vuelve a apagar y espera (como «recién metido»)
        xor cx, cx
.o:
        cmp cl, [cs:info+I_NRAN]
        jae .rf2
        imul bp, cx, R_TAM
        add bp, ranuras
        inc cx
        cmp bp, [cs:ubp]
        je .o
        test byte [cs:bp+R_CSC], 0x08
        jz .o
        call pc_mira
        jne .o
        and byte [cs:bp+R_CSC], ~0x08
        push cx
        call pc_prepara
        pop cx
        cmp byte [cs:bp+R_ESTADO], RE_LISTA
        jne .o
        call pc_apaga
        mov byte [cs:bp+R_ESTADO], RE_PUESTA
        or byte [cs:bp+R_CSC], 0x08
        jmp .o
.rf2:
        call dice_red
        mov byte [cs:eco], 0
        ; con PCMBOOT, sin tarjeta de red no hace falta: no se queda
        cmp byte [cs:solo_red], 0
        je .gancho
        cmp byte [cs:hay_red], 0
        jne .gancho
        mov dx, msg_pcmboot
        cmp byte [cs:info+I_ORIGEN], 3
        jne .no_carga
        mov dx, msg_bios
        jmp .no_carga
.gancho:
        ; INT 2Fh
        push es
        mov ax, 0x352F
        int 0x21
        mov [cs:old2f], bx
        mov [cs:old2f+2], es
        pop es
        push ds
        push cs
        pop ds
        mov dx, int2f
        mov ax, 0x252F
        int 0x21
        pop ds
        ; la respuesta al núcleo
        lds bx, [cs:req]
        mov al, [bx+0x16]
        mov [cs:info+I_LETRA], al
        add al, 'A'
        mov [cs:msg_letra], al
        mov [cs:msg_letra2], al
        mov byte [bx+0x0D], 1
        cmp byte [cs:solo_red], 0
        je .uno
        mov byte [bx+0x0D], 0       ; con PCMBOOT: sin unidad
        mov byte [cs:info+I_LETRA], 0xFF
.uno:
        mov word [bx+0x0E], resident_end
        mov [bx+0x10], cs
        mov word [bx+0x12], bpbarr
        mov [bx+0x14], cs
        ; la línea final (también en el registro)
        mov si, msg_unidad
        cmp byte [cs:solo_red], 0
        je .su
        mov si, msg_solored
        cmp byte [cs:info+I_ORIGEN], 3
        jne .fin
        mov si, msg_solobios
        jmp .fin
.su:
        cmp byte [cs:info+I_UNIDAD], 0xFF
        jne .fin
        mov si, msg_espera
%ifdef PRUEBA_RED
        mov si, msg_prueba
%endif
.fin:
        mov byte [cs:eco], 1
        call log_s
        mov byte [cs:eco], 0
        jmp .ok
.ayuda:
        mov dx, msg_ayuda
.no_carga:
        push cs
        pop ds
        mov ah, 9
        int 0x21
        lds bx, [cs:req]
        mov byte [bx+0x0D], 0
        mov word [bx+0x0E], 0
        mov [bx+0x10], cs
.ok:
        lds bx, [cs:req]
        mov word [bx+3], 0x0100
        pop es
        pop ds
        popad
        retf

; las opciones de la línea de CONFIG.SYS -> CF con /?
opciones:
        push ds
        lds si, [bx+0x12]
        ; saltar el nombre
.nom:
        lodsb
        cmp al, ' '
        je .op
        cmp al, 9
        je .op
        cmp al, 13
        je .fin
        cmp al, 10
        je .fin
        test al, al
        jz .fin
        jmp .nom
.op:
        lodsb
        cmp al, 13
        je .fin
        cmp al, 10
        je .fin
        test al, al
        jz .fin
        cmp al, '/'
        jne .op
        lodsb
        and al, 0xDF
        cmp al, 'Q'
        jne .n3
        mov byte [cs:callado], 1
        jmp .op
.n3:
        cmp al, 0x13                ; '3' & DFh
        jne .np
        or byte [cs:info+I_OPC], IO_3V
        jmp .op
.np:
        cmp al, 'P'
        jne .nm
        call hex_op
        mov [cs:info+I_IOPED], ax
        jmp .op
.nm:
        cmp al, 'M'
        jne .ni
        call hex_op
        mov [cs:info+I_MEMPED], ax
        jmp .op
.ni:
        cmp al, 'I'                 ; /IRQ:n (0: sin IRQ)
        jne .nq
.ii:
        lodsb
        cmp al, ':'
        je .id
        cmp al, '='
        je .id
        cmp al, ' '
        jbe .op
        jmp .ii
.id:
        xor ax, ax
.idl:
        mov dl, [si]
        sub dl, '0'
        cmp dl, 9
        ja .ide
        inc si
        mov dh, al
        shl al, 2
        add al, dh
        add al, al                  ; ×10
        add al, dl
        jmp .idl
.ide:
        test al, al
        jnz .idn
        mov al, 0xFF                ; /IRQ:0 = ninguna
.idn:
        cmp al, 15
        jbe .ids
        cmp al, 0xFF
        jne .op
.ids:
        mov [cs:info+I_IRQPED], al
        jmp .op
.nq:
        cmp al, 0x1F                ; '?' & DFh
        jne .op
        pop ds
        stc
        ret
.fin:
        pop ds
        clc
        ret

; ":hhhh" en DS:SI -> AX (SI detrás)
hex_op:
        xor ax, ax
        cmp byte [si], ':'
        jne .r
        inc si
.l:
        mov dl, [si]
        cmp dl, '0'
        jb .r
        cmp dl, '9'
        jbe .d
        and dl, 0xDF
        cmp dl, 'A'
        jb .r
        cmp dl, 'F'
        ja .r
        sub dl, 7
.d:
        sub dl, '0'
        shl ax, 4
        or al, dl
        inc si
        jmp .l
.r:
        ret

; con PCMBOOT: si CS:BP es la ranura de su disco, se copia lo que sabe
; PCMBOOT de ella (para PCMCIA.COM) y queda RE_AJENA -> CF
de_pcmboot:
        pushad
        push ds
        lds si, [cs:pb_inf]
        mov al, [si+I_UNIDAD]
        cmp al, [cs:bp+R_NUM]
        jne .no
        movzx ax, al
        imul ax, [si+I_RTAM]
        mov cx, [si+I_RTAM]
        cmp cx, R_TAM
        jbe .t
        mov cx, R_TAM
.t:
        add ax, [si+I_RAN]
        mov si, ax
        mov al, [cs:bp+R_NUM]       ; (lo de esta ranura, sin pisar)
        mov ah, [cs:bp+R_OFF]
        mov dx, [cs:bp+R_PUERTO]
        mov di, bp
.c:
        mov bl, [si]
        mov [cs:di], bl
        inc si
        inc di
        loop .c
        mov [cs:bp+R_NUM], al
        mov [cs:bp+R_OFF], ah
        mov [cs:bp+R_PUERTO], dx
        mov byte [cs:bp+R_CSC], 0
        mov al, [cs:bp+R_NUM]
        mov [cs:info+I_UNIDAD], al
        call log_ranura
        mov si, t_ajena
        call log_s
        call log_nl
        pop ds
        popad
        stc
        ret
.no:
        pop ds
        popad
        clc
        ret

;  ¿la ranura CS:BP es la del disco del sistema? (PCMBOOT o la BIOS) -> CF
de_sistema:
        cmp byte [cs:info+I_ORIGEN], 3
        jne de_pcmboot
        push ax
        mov al, [cs:bp+R_NUM]
        cmp al, [cs:bios_ran]
        pop ax
        je .si
        clc
        ret
.si:
        stc
        ret

; (11/12/2026) Arrancado de la tarjeta POR LA BIOS (el ThinkPad 380XD tiene
; «PCMCIA» en su orden de arranque): la BIOS deja la tarjeta encendida, fuera
; de reinicio y con sus ventanas, y la usa por su INT 13h. Apagarla o
; volverla a configurar dejaría el sistema sin disco. Una ranura así (con
; ventanas de memoria, que HSPPCM siempre apaga, o de E/S fuera de los
; sitios que pone HSPPCM: 1F0h, 170h...) es de la BIOS: no se toca, como la
; de PCMBOOT (I_ORIGEN = 3, «solo red»). Una que dejó HSPPCM (un reinicio en
; caliente) está en uno de sus sitios y se prepara otra vez.
de_la_bios:
        pushad
        xor cx, cx
.l:
        cmp cl, [cs:info+I_NRAN]
        jae .r
        imul bp, cx, R_TAM
        add bp, ranuras
        inc cx
        call pc_mira
        jne .l
        mov al, PC_POWER
        call pc_rd
        test al, 0x10               ; con Vcc
        jz .l
        mov al, PC_INTCTL
        call pc_rd
        test al, 0x40               ; fuera de reinicio
        jz .l
        mov al, PC_ADDRWIN
        call pc_rd
        mov bl, al
        xor dx, dx
        test bl, 0x1F               ; ventanas de memoria: de la BIOS
        jnz .suya
        test bl, 0xC0               ; sin ventanas de E/S: nada que guardar
        jz .l
        mov al, PC_IO0
        test bl, 0x40
        jnz .w0
        mov al, PC_IO1
.w0:
        push ax
        call pc_rd
        mov dl, al
        pop ax
        inc al
        call pc_rd
        mov dh, al
        mov si, bios_nuestros
.n:
        mov ax, [cs:si]
        add si, 2
        test ax, ax
        jz .suya
        cmp ax, dx
        je .l                       ; uno de los nuestros
        jmp .n
.suya:
        mov al, [cs:bp+R_NUM]
        mov [cs:bios_ran], al
        mov [cs:info+I_UNIDAD], al
        mov [cs:bp+R_IO], dx
        mov byte [cs:bp+R_ESTADO], RE_LISTA
        mov byte [cs:bp+R_FUNC], 4
        mov byte [cs:bp+R_CSC], 0
        mov byte [cs:solo_red], 1
        mov byte [cs:info+I_ORIGEN], 3
        call log_ranura
        mov si, t_bios1
        call log_s
        mov ax, dx
        call log_h4
        mov si, t_bios2
        call log_s
        call log_nl
.r:
        popad
        ret
; los sitios donde pone HSPPCM sus tarjetas (disco, NE2000, 3Com)
bios_nuestros dw 0x100, 0x110, 0x120, 0x140, 0x160, 0x180, 0x1A0, 0x1C0, 0x1E0
            dw 0x300, 0x310, 0x320, 0x340, 0x350, 0x360, 0
bios_ran    db 0xFF
t_bios1     db "tarjeta preparada por la BIOS (E/S ", 0
t_bios2     db "h): se ha arrancado de ella; es el disco del sistema y no se toca.", 0

;  «PCMCIA: red NE2000 ... en E/S xxxxh, IRQ n.» por cada tarjeta de red
dice_red:
        mov byte [cs:eco], 1
        xor cx, cx
.l:
        cmp cl, [cs:info+I_NRAN]
        jae .r
        imul bp, cx, R_TAM
        add bp, ranuras
        inc cx
        cmp byte [cs:bp+R_ESTADO], RE_RED
        jne .l
        mov byte [cs:hay_red], 1
        mov si, msg_red1
        cmp byte [cs:bp+R_CHIP], RC_EL3
        jne .n3
        mov si, msg_red1e
.n3:
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .n4
        mov si, msg_red1w
.n4:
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
        mov si, msg_red2
        call log_s
        mov ax, [cs:bp+R_IO]
        call log_h4
        mov si, msg_red3
        call log_s
        movzx eax, byte [cs:bp+R_IRQ]
        test al, al
        jz .s
        call log_d
        mov si, msg_red4
        jmp .p
.s:
        mov si, msg_red5
        cmp byte [cs:bp+R_CHIP], RC_HERMES
        jne .p
        mov si, msg_red5w
.p:
        call log_s
        jmp .l
.r:
        mov byte [cs:eco], 0
        ret

%ifdef PRUEBA_RED
; sin PCIC: una «ranura» con la NE2000 ISA de QEMU en /P: (300h) y la
; configuración de la EN2216 (entrada 20h, IRQ 3-15); lo demás, lo de verdad
prueba_red:
        mov byte [cs:info+I_NRAN], 1
        mov bp, ranuras
        mov byte [cs:bp+R_NUM], 0
        mov byte [cs:bp+R_FUNC], 6
        mov dx, [cs:info+I_IOPED]
        test dx, dx
        jnz .p
        mov dx, 0x300
.p:
        mov [cs:bp+R_IO], dx
        mov word [cs:bp+R_CFGB], 0x3F8
        mov byte [cs:bp+R_IDX], 0x20
        mov byte [cs:bp+R_COR], 0x60
        mov byte [cs:bp+R_LINEAS], 5
        mov byte [cs:bp+R_ANCHO], 16
        mov byte [cs:red_n], 1
        mov byte [cs:red_ent+RE_E_IDX], 0x20
        mov byte [cs:red_ent+RE_E_LIN], 5
        mov word [cs:red_ent+RE_E_IRQ], 0xDEB8
        mov word [cs:red_e], red_ent
        mov si, t_prueba_n
        lea di, [bp+R_NOMBRE]
.n:
        mov al, [cs:si]
        mov [cs:di], al
        inc si
        inc di
        test al, al
        jnz .n
        call log_ranura
        mov si, t_prueba
        call log_s
        call log_nl
        call red_reinicia
        jnc .v
        call log_ranura
        mov si, t_r_nocont
        call log_s
        call log_nl
        mov byte [cs:bp+R_ESTADO], RE_FALLO
        mov byte [cs:bp+R_FALLO], FA_RED
        ret
.v:
        call red_irq
        mov byte [cs:bp+R_ESTADO], RE_RED
        call red_log
        ret
t_prueba_n  db "QEMU ne2k_isa", 0
t_prueba    db "(prueba sin PCIC: la NE2000 ISA de QEMU hace de tarjeta)", 0
msg_prueba  db "PCMCIA (prueba): sin disco.", 13, 10, 0
%endif

callado     db 0
solo_red    db 0                    ; con PCMBOOT: solo la tarjeta de red
hay_red     db 0
pb_inf      dd 0                    ; la información de PCMBOOT
t_ajena     db "el disco del sistema (PCMBOOT): no se toca.", 0
msg_solored db "PCMCIA: el sistema ha arrancado desde la tarjeta (PCMBOOT); HSPPCM se queda", 13, 10
            db "solo para la tarjeta de red.", 13, 10, 0
msg_unidad  db "PCMCIA: la tarjeta es la unidad "
msg_letra   db "X:. Antes de sacarla: PCMCIA /QUITAR", 13, 10, 0
msg_espera  db "PCMCIA: sin tarjeta de disco por ahora; al meterla será la unidad "
msg_letra2  db "X:.", 13, 10, 0
msg_red1    db "PCMCIA: red NE2000", 0
msg_red1e   db "PCMCIA: red 3Com EtherLink III", 0
msg_red1w   db "PCMCIA: Wi-Fi Hermes", 0
msg_red2    db " en E/S ", 0
msg_red3    db "h, IRQ ", 0
msg_red4    db "; la usará HSPRED.", 13, 10, 0
msg_red5    db "ninguna (por sondeo); la usará HSPRED.", 13, 10, 0
msg_red5w   db "ninguna (por sondeo); la usará HSPWIFI (WIFI REDES).", 13, 10, 0
msg_solobios db "PCMCIA: el sistema ha arrancado desde la tarjeta (por la BIOS); HSPPCM se", 13, 10
            db "queda solo para la tarjeta de red.", 13, 10, 0
msg_bios    db "PCMCIA: el sistema ha arrancado desde la tarjeta (por la BIOS) y no hay", 13, 10
            db "tarjeta de red: HSPPCM no hace falta y no se carga.", 13, 10, "$"
msg_pcmboot db "PCMCIA: el sistema ha arrancado desde la tarjeta (PCMBOOT) y no hay tarjeta", 13, 10
            db "de red: HSPPCM no hace falta y no se carga.", 13, 10, "$"
msg_nopcic  db "PCMCIA: no hay controlador PCMCIA (82365 o compatible) en 3E0h ni en", 13, 10
            db "3E2h; HSPPCM no se carga.", 13, 10, "$"
msg_ayuda   db "HSPPCM.SYS: tarjetas de disco PCMCIA (CompactFlash, PC Card ATA).", 13, 10
            db "  DEVICE=C:\HISPADOS\HSPPCM.SYS [/Q] [/3V] [/P:hhh] [/M:hhhh]", 13, 10
            db "  /Q     sin el registro en pantalla al arrancar", 13, 10
            db "  /3V    tarjeta a 3,3 V (solo Cirrus Logic; si no, 5 V)", 13, 10
            db "  /P:hhh puertos de la tarjeta (16; por omisión, el primer hueco desde 100h)", 13, 10
            db "  /M:hhhh segmento de 4 KB para leer el CIS (por omisión, desde D000h)", 13, 10
            db "  /IRQ:n la IRQ de la tarjeta de red (por omisión, una libre; 0: ninguna)", 13, 10
            db "  Las tarjetas de red NE2000 (Accton EN2216...) y 3Com 3C589 quedan listas", 13, 10
            db "  para HSPRED.", 13, 10
            db "  La orden PCMCIA enseña lo que hay y quita la tarjeta con seguridad.", 13, 10, "$"

; los puentes CardBus: buscarlos y prepararlos (solo al cargarse)
%include "pcic_cbini.inc"
