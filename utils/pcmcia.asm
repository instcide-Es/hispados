; =============================================================================
;  Hispa-DOS PCMCIA.COM - las tarjetas PCMCIA: qué hay, el informe y
;  «quitar con seguridad»
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  PCMCIA              qué controlador hay, qué tarjeta hay en cada ranura y
;                      qué letra tiene la de disco
;  PCMCIA /INFORME [archivo]   todo lo que ha visto el controlador (modelo,
;                      tensiones, el CIS de la tarjeta, su registro) en un
;                      archivo; sin nombre, \PCMCIA.TXT en la tarjeta (o en
;                      la unidad de arranque si la tarjeta no se lee)
;  PCMCIA /QUITAR      vacía lo pendiente y apaga la tarjeta: ya se puede
;                      sacar
;  PCMCIA /MIRAR       volver a mirar las ranuras
;  /CALLA              sin nada en pantalla si no hay PCMCIA (AUTOEXEC.BAT)
;
;  Pregunta a HSPPCM.SYS (INT 2Fh AX=DD00h) o, si se arrancó desde la
;  tarjeta, a PCMBOOT (INT 13h AX=DD00h, BX=5043h). docs/PCMCIA.md.
; =============================================================================
        cpu 386
        bits 16
        org 0x100

%include "pcic_def.inc"

start:
        cld
        mov word [salida], buf
        ; las opciones
        mov si, 0x81
.op:
        lodsb
        cmp al, 13
        je .fin_op
        cmp al, '/'
        jne .op
        lodsb
        and al, 0xDF
        cmp al, 'I'
        je .inf
        cmp al, 'Q'
        je .qui
        cmp al, 'M'
        je .mir
        cmp al, 'C'
        je .cal
        cmp al, 0x1F                ; ?
        je ayuda
        jmp .op
.inf:
        mov byte [modo], 1
        call salta_letras
        call nombre_archivo
        jmp .op
.qui:
        mov byte [modo], 2
        call salta_letras
        jmp .op
.mir:
        mov byte [modo], 3
        call salta_letras
        jmp .op
.cal:
        mov byte [calla], 1
        call salta_letras
        jmp .op
.fin_op:
        call busca
        jnc .hay
        cmp byte [modo], 1
        jne .nadie
        cmp byte [calla], 0
        je informe_sin
.nadie:
        cmp byte [calla], 0
        jne .sale
        mov dx, msg_nada
        call pon_dos
.sale:
        mov ax, 0x4C01
        int 0x21
.hay:
        cmp byte [modo], 2
        je quitar
        cmp byte [modo], 3
        jne .nm
        mov ax, 0xDD02
        cmp byte [origen], 0
        jne .nm
        int 0x2F
        call busca
.nm:
        cmp byte [modo], 1
        je informe
        ; ---- en pantalla: lo corto ----
        call resumen
        call vuelca_pantalla
        mov ax, 0x4C00
        int 0x21

ayuda:
        mov dx, msg_ayuda
        call pon_dos
        mov ax, 0x4C00
        int 0x21

; ---- quitar con seguridad ----
quitar:
        cmp byte [origen], 0
        je .q
        mov dx, msg_sistema
        call pon_dos
        mov ax, 0x4C01
        int 0x21
.q:
        mov ah, 0x0D                ; lo pendiente del DOS, al disco
        int 0x21
        mov ax, 0xDD01
        int 0x2F
        test ax, ax
        jz .hecho
        cmp ax, 2                   ; (auditoría 02/12/2026) no se ha podido
        jne .nq                     ; vaciar su caché: que no se saque
        mov dx, msg_novacia
        call pon_dos
        mov ax, 0x4C02
        int 0x21
.nq:
        mov dx, msg_nadaq
        call pon_dos
        mov ax, 0x4C01
        int 0x21
.hecho:
        mov si, msg_quitada
        call sal_s
        mov al, [quit_ran]
        add al, '1'
        call sal_c
        mov si, msg_quitada2
        call sal_s
        call vuelca_pantalla
        mov ax, 0x4C00
        int 0x21

; ---- buscar a quien lleva la PCMCIA -> inf_off/inf_seg; CF si nadie
busca:
        push es
        mov ax, 0xDD00
        xor bx, bx
        int 0x2F
        cmp bx, 0x4850
        jne .boot
        mov byte [origen], 0
        cmp byte [es:di+I_ORIGEN], 2    ; HSPPCM solo para la red, con PCMBOOT
        jb .tengo                       ; (2) o arrancado de la tarjeta por la
        mov byte [origen], 1            ; BIOS (3): su información (las dos
        cmp byte [es:di+I_ORIGEN], 3    ; ranuras), pero el disco es el del
        jne .tengo                      ; sistema
        mov byte [origen], 2
        jmp .tengo
.boot:
        mov ax, 0xDD00
        mov bx, 0x5043
        mov dl, 0x80
        stc
        int 0x13
        jc .no
        cmp bx, 0x4850
        jne .no
        mov byte [origen], 1
.tengo:
        mov [inf_off], di
        mov [inf_seg], es
        pop es
        lfs bx, [inf_off]
        cmp dword [fs:bx+I_FIRMA], 'HPCM'
        jne .no2
        mov al, [fs:bx+I_UNIDAD]
        mov [quit_ran], al
        clc
        ret
.no:
        pop es
.no2:
        stc
        ret

; ---- lo corto (pantalla) ----
resumen:
        lfs bx, [inf_off]
        call linea_chip
        movzx cx, byte [fs:bx+I_NRAN]
        xor dx, dx
.r:
        cmp dx, cx
        jae .f
        call ranura_dx
        mov si, t_ranura
        call sal_s
        mov al, dl
        add al, '1'
        call sal_c
        mov si, t_dp
        call sal_s
        call estado_texto
        call sal_nl
        inc dx
        jmp .r
.f:
        call linea_unidad
        ret

; FS:BP = la ranura DX (de FS:BX)
ranura_dx:
        push ax
        mov ax, dx
        imul ax, [fs:bx+I_RTAM]
        add ax, [fs:bx+I_RAN]
        mov bp, ax
        pop ax
        ret

linea_chip:
        mov si, t_ctrl
        call sal_s
        ; un puente CardBus (la primera ranura): su nombre
        cmp word [fs:bx+I_RTAM], R_TAMCB
        jb .isa
        cmp byte [fs:bx+I_NRAN], 0
        je .isa
        push bp
        mov bp, [fs:bx+I_RAN]
        cmp byte [fs:bp+R_CB], 0
        je .isa_bp
        call sal_cb_nombre
        pop bp
        jmp .nn
.isa_bp:
        pop bp
.isa:
        mov si, t_82365
        cmp byte [fs:bx+I_TIPO], 1
        jb .n
        mov si, t_pd6710
        je .n
        mov si, t_pd672x
.n:
        call sal_s
.nn:
        mov si, t_en
        call sal_s
        mov ax, [fs:bx+I_PUERTO]
        call sal_h4
        mov si, t_h_coma
        call sal_s
        movzx eax, byte [fs:bx+I_NRAN]
        call sal_d
        mov si, t_nranuras
        call sal_s
        mov si, t_lleva_drv
        cmp byte [origen], 0
        je .o
        mov si, t_lleva_boot
        cmp byte [origen], 2
        jne .o
        mov si, t_lleva_bios
.o:
        call sal_s
        call sal_nl
        ret

; la letra de la tarjeta de disco
linea_unidad:
        cmp byte [fs:bx+I_UNIDAD], 0xFF
        jne .hay
        mov si, t_sinunidad
        call sal_s
        cmp byte [origen], 0
        jne .r
        cmp byte [fs:bx+I_LETRA], 0xFF
        je .r
        mov si, t_seria
        call sal_s
        mov al, [fs:bx+I_LETRA]
        add al, 'A'
        call sal_c
        mov al, ':'
        call sal_c
        mov al, '.'
        call sal_c
.r:
        call sal_nl
        ret
.hay:
        mov si, t_unidad
        call sal_s
        call letra_tarjeta
        call sal_c
        mov si, t_unidad2
        call sal_s
        mov al, [fs:bx+I_UNIDAD]
        add al, '1'
        call sal_c
        mov si, t_unidad3
        cmp byte [origen], 0
        je .q
        mov si, t_unidad3b
.q:
        call sal_s
        call sal_nl
        ret

; -> AL = la letra de la tarjeta ('C' para PCMBOOT: la de arranque)
letra_tarjeta:
        cmp byte [origen], 0
        je .drv
        push bx
        push dx
        mov ax, 0x3305
        int 0x21
        mov al, dl
        add al, 'A' - 1
        pop dx
        pop bx
        ret
.drv:
        mov al, [fs:bx+I_LETRA]
        add al, 'A'
        ret

; el estado de la ranura FS:BP, en palabras
estado_texto:
        movzx si, byte [fs:bp+R_ESTADO]
        cmp si, 6
        jbe .v
        mov si, 4
.v:
        shl si, 1
        mov si, [t_estados+si]
        cmp byte [fs:bp+R_ESTADO], RE_RED
        jne .e3
        cmp byte [fs:bp+R_CHIP], RC_EL3
        jne .e3
        mov si, t_e6e
.e3:
        cmp byte [fs:bp+R_ESTADO], RE_RED
        jne .e4
        cmp byte [fs:bp+R_CHIP], RC_HERMES
        jne .e4
        mov si, t_e6w
.e4:
        call sal_s
        cmp byte [fs:bp+R_ESTADO], RE_LISTA
        jne .nl
        mov si, t_coma
        call sal_s
        lea si, [bp+R_MODELO]
        call sal_fs
        mov si, t_coma
        call sal_s
        mov eax, [fs:bp+R_SECT]
        shr eax, 11
        call sal_d
        mov si, t_mb_a
        call sal_s
        movzx eax, byte [fs:bp+R_VCC]
        call sal_volt
        ret
.nl:
        cmp byte [fs:bp+R_ESTADO], RE_RED
        jne .nr
        ; la de red: el nombre, los puertos y la IRQ
        cmp byte [fs:bp+R_NOMBRE], 0
        je .rn
        mov si, t_coma
        call sal_s
        lea si, [bp+R_NOMBRE]
        call sal_fs
.rn:
        mov si, t_red_es
        call sal_s
        mov ax, [fs:bp+R_IO]
        call sal_h4
        mov si, t_red_irq
        call sal_s
        movzx eax, byte [fs:bp+R_IRQ]
        test al, al
        jz .rs
        call sal_d
        ret
.rs:
        mov si, t_red_sond
        jmp sal_s
.nr:
        cmp byte [fs:bp+R_ESTADO], RE_FALLO
        je .f
        cmp byte [fs:bp+R_ESTADO], RE_NODISCO
        jne .r
.f:
        movzx si, byte [fs:bp+R_FALLO]
        cmp si, FA_CARDBUS
        jbe .fv
        xor si, si
.fv:
        shl si, 1
        mov si, [t_fallos+si]
        call sal_s
.r:
        ret

; AL = 50 o 33 -> «5 V» / «3,3 V» / «apagada»
sal_volt:
        mov si, t_5v
        cmp al, 50
        je .p
        mov si, t_33v
        cmp al, 33
        je .p
        mov si, t_apagada
.p:
        jmp sal_s

; ---- el informe ----
informe:
        lfs bx, [inf_off]
        mov si, t_inf_tit
        call sal_s
        call fecha
        call sal_nl
        call linea_chip
        mov si, t_id
        call sal_s
        mov al, [fs:bx+I_IDENT]
        call sal_h2
        mov si, t_chip
        call sal_s
        mov al, [fs:bx+I_CHIP]
        call sal_h2
        cmp byte [fs:bx+I_TIPO], 0
        je .nc
        ; Cirrus: revisión (bits 4-2) y ranuras (bit 5)
        mov si, t_rev
        call sal_s
        mov al, [fs:bx+I_CHIP]
        shr al, 2
        and al, 7
        movzx eax, al
        call sal_d
.nc:
        mov si, t_ventana
        call sal_s
        mov ax, [fs:bx+I_MEMSEG]
        call sal_h4
        mov al, 'h'
        call sal_c
        call sal_nl
        call linea_unidad
        movzx cx, byte [fs:bx+I_NRAN]
        xor dx, dx
.r:
        cmp dx, cx
        jae .log
        call ranura_dx
        call informe_ranura
        inc dx
        jmp .r
.log:
        call informe_pci
        call sal_nl
        mov si, t_registro
        call sal_s
        ; el registro, tal cual
        push ds
        mov si, [fs:bx+I_LOG]
        mov cx, [fs:bx+I_LOGN]
        mov di, [salida]
        push fs
        pop ds
        rep movsb
        pop ds
        mov [salida], di
        call sal_nl
        ; a un archivo
        cmp byte [archivo], 0
        jne .arch
        ; sin nombre: X:\PCMCIA.TXT en la tarjeta o en la de arranque
        cmp byte [fs:bx+I_UNIDAD], 0xFF
        je .arr
        call letra_tarjeta
        jmp .pon
.arr:
        mov ax, 0x3305
        int 0x21
        mov al, dl
        add al, 'A' - 1
.pon:
        mov [nom_def], al
        mov si, nom_def
        mov di, archivo
        mov cx, 14
        rep movsb
.arch:
        mov dx, archivo
        xor cx, cx
        mov ah, 0x3C
        int 0x21
        jc .mal
        mov bx, ax
        mov dx, buf
        mov cx, [salida]
        sub cx, buf
        mov ah, 0x40
        int 0x21
        jc .mal
        mov ah, 0x3E
        int 0x21
        ; y en pantalla, lo corto y dónde está el informe
        mov word [salida], buf
        call resumen
        mov si, t_guardado
        call sal_s
        mov si, archivo
        call sal_s
        call sal_nl
        call vuelca_pantalla
        mov ax, 0x4C00
        int 0x21
.mal:
        mov word [salida], buf
        call resumen
        mov si, t_noguarda
        call sal_s
        mov si, archivo
        call sal_s
        call sal_nl
        call vuelca_pantalla
        mov ax, 0x4C02
        int 0x21

; ---- /INFORME sin nadie que lleve la PCMCIA: lo que se ve en los puertos
; del 82365 (para saber si el equipo lo tiene y dónde) ----
informe_sin:
        mov si, t_inf_tit
        call sal_s
        call fecha
        call sal_nl
        mov si, t_sin1
        call sal_s
        mov dx, 0x3E0
.p:
        mov si, t_sangria
        call sal_s
        mov ax, dx
        call sal_h4
        mov si, t_sin2
        call sal_s
        xor bl, bl
.o:
        mov al, ' '
        call sal_c
        mov al, bl
        out dx, al
        inc dx
        in al, dx
        dec dx
        call sal_h2
        add bl, 0x40
        jnz .o
        call sal_nl
        add dx, 2
        cmp dx, 0x3E2
        je .p
        mov si, t_sin3
        call sal_s
        call informe_pci
        cmp byte [archivo], 0
        jne .arch
        mov ax, 0x3305
        int 0x21
        mov al, dl
        add al, 'A' - 1
        mov [nom_def], al
        mov si, nom_def
        mov di, archivo
        mov cx, 14
        rep movsb
.arch:
        mov dx, archivo
        xor cx, cx
        mov ah, 0x3C
        int 0x21
        jc .mal
        mov bx, ax
        mov dx, buf
        mov cx, [salida]
        sub cx, buf
        mov ah, 0x40
        int 0x21
        mov ah, 0x3E
        int 0x21
        mov dx, msg_nada
        call pon_dos
        mov word [salida], buf
        mov si, t_guardado
        call sal_s
        mov si, archivo
        call sal_s
        call sal_nl
        call vuelca_pantalla
        mov ax, 0x4C01
        int 0x21
.mal:
        mov dx, msg_nada
        call pon_dos
        mov ax, 0x4C02
        int 0x21

; una ranura (FS:BP; DX = su número) con todo
informe_ranura:
        push cx
        call sal_nl
        mov si, t_ranura
        call sal_s
        mov al, dl
        add al, '1'
        call sal_c
        mov si, t_dp
        call sal_s
        call estado_texto
        call sal_nl
        mov si, t_ind
        call sal_s
        mov ax, [fs:bp+R_PUERTO]
        call sal_h4
        mov si, t_ind2
        call sal_s
        mov al, [fs:bp+R_OFF]
        call sal_h2
        mov si, t_st
        call sal_s
        mov al, [fs:bp+R_ST]
        call sal_h2
        mov si, t_st2
        call sal_s
        mov al, [fs:bp+R_ST]
        mov si, t_st_metida
        test al, ST_DETECT
        jnz .s1
        mov si, t_st_fuera
.s1:
        call sal_s
        test al, ST_POWERON
        jz .s2
        mov si, t_st_enc
        call sal_s
.s2:
        test al, ST_READY
        jz .s3
        mov si, t_st_lista
        call sal_s
.s3:
        test al, ST_WRPROT
        jz .s4
        mov si, t_st_wp
        call sal_s
.s4:
        mov al, ')'
        call sal_c
        call sal_nl
        mov si, t_pot
        call sal_s
        mov al, [fs:bp+R_POT]
        call sal_h2
        mov si, t_vcc
        call sal_s
        mov al, [fs:bp+R_VCC]
        call sal_volt
        lfs bx, [inf_off]
        cmp byte [fs:bx+I_TIPO], 0
        je .nm1
        mov si, t_misc1
        call sal_s
        mov al, [fs:bp+R_MISC1]
        call sal_h2
        mov si, t_misc1b
        call sal_s
        mov al, [fs:bp+R_MISC1]
        and al, 1
        add al, '0'
        call sal_c
        mov al, ')'
        call sal_c
.nm1:
        call sal_nl
        call informe_cb_ranura
        cmp word [fs:bp+R_VECES], 0
        je .fin
        mov si, t_veces
        call sal_s
        movzx eax, word [fs:bp+R_VECES]
        call sal_d
        call sal_nl
        cmp byte [fs:bp+R_FUNC], 0xFF
        je .cis
        mov si, t_func
        call sal_s
        mov al, [fs:bp+R_FUNC]
        call sal_h2
        mov si, t_disco
        cmp al, 4
        je .fn
        mov si, t_esred
        cmp al, 6
        je .fn
        mov si, t_nodisco
.fn:
        call sal_s
        cmp byte [fs:bp+R_ATA], 0
        je .fa
        mov si, t_ata
        call sal_s
.fa:
        call sal_nl
        cmp word [fs:bp+R_IO], 0
        je .cis
        mov si, t_puertos
        call sal_s
        mov ax, [fs:bp+R_IO]
        call sal_h4
        mov si, t_h_guion
        call sal_s
        mov ax, [fs:bp+R_IO]
        add ax, 15
        cmp byte [fs:bp+R_FUNC], 6  ; la de red: 32 puertos (la NE2000; la
        jne .p16                    ; 3Com, 16)
        cmp byte [fs:bp+R_CHIP], RC_EL3
        je .p16
        add ax, 16
        cmp byte [fs:bp+R_CHIP], RC_HERMES
        jne .p16
        add ax, 32                  ; (la Wi-Fi Hermes, 64)
.p16:
        call sal_h4
        mov si, t_cor
        call sal_s
        mov al, [fs:bp+R_COR]
        call sal_h2
        mov si, t_cor2
        call sal_s
        mov al, [fs:bp+R_CFGBH]     ; (3Com: 010000h)
        test al, al
        jz .cb
        call sal_h2
.cb:
        mov ax, [fs:bp+R_CFGB]
        call sal_h4
        mov si, t_cor3
        call sal_s
        ; la IRQ: la de la tarjeta de red (R_IRQ); el disco va sin IRQ
        mov si, t_cor4
        cmp byte [fs:bp+R_ESTADO], RE_RED
        jne .ci
        movzx eax, byte [fs:bp+R_IRQ]
        test al, al
        jz .ci
        mov si, t_cor5
        call sal_s
        call sal_d
        jmp .cf
.ci:
        call sal_s
.cf:
        call sal_nl
        cmp dword [fs:bp+R_SECT], 0
        je .cis
        mov si, t_modelo
        call sal_s
        lea si, [bp+R_MODELO]
        call sal_fs
        mov si, t_serie
        call sal_s
        lea si, [bp+R_SERIE]
        call sal_fs
        mov si, t_fw
        call sal_s
        lea si, [bp+R_FW]
        call sal_fs
        mov si, t_cierra
        call sal_s
        call sal_nl
        mov si, t_sectores
        call sal_s
        mov eax, [fs:bp+R_SECT]
        call sal_d
        mov si, t_sect2
        call sal_s
        mov eax, [fs:bp+R_SECT]
        shr eax, 11
        call sal_d
        mov si, t_mb
        call sal_s
        mov eax, [fs:bp+R_PART]
        call sal_d
        call sal_nl
        mov si, t_leidos
        call sal_s
        mov eax, [fs:bp+R_LEC]
        call sal_d
        mov si, t_escritos
        call sal_s
        mov eax, [fs:bp+R_ESC]
        call sal_d
        mov si, t_ataest
        call sal_s
        mov al, [fs:bp+R_ATAST]
        call sal_h2
        mov si, t_ataer
        call sal_s
        mov al, [fs:bp+R_ATAER]
        call sal_h2
        mov al, 'h'
        call sal_c
        call sal_nl
.cis:
        cmp word [fs:bp+R_CISN], 0
        je .fin
        call cis_informe
.fin:
        pop cx
        ret

; el CIS: en hexadecimal (16 por línea, hasta la tupla de fin) y las tuplas
cis_informe:
        push cx
        push dx
        mov si, t_cis_tit
        call sal_s
        ; hasta dónde: la tupla FFh (o los 256)
        lea si, [bp+R_CIS]
        xor cx, cx
.fin:
        cmp cx, CIS_TAM
        jae .tf
        mov al, [fs:si]
        cmp al, 0xFF
        je .tf1
        test al, al
        jnz .nn
        inc cx
        inc si
        jmp .fin
.nn:
        movzx ax, byte [fs:si+1]
        add ax, 2
        add cx, ax
        add si, ax
        jmp .fin
.tf1:
        inc cx
.tf:
        cmp cx, CIS_TAM
        jbe .c
        mov cx, CIS_TAM
.c:
        lea si, [bp+R_CIS]
        xor dx, dx
.lin:
        cmp dx, cx
        jae .tuplas
        mov si, t_sangria
        call sal_s
        mov ax, dx
        shl ax, 1                   ; dirección en la memoria de atributos
        call sal_h4
        mov al, ':'
        call sal_c
        push cx
        sub cx, dx
        cmp cx, 16
        jbe .n16
        mov cx, 16
.n16:
        lea si, [bp+R_CIS]
        add si, dx
        add dx, cx
.h:
        mov al, ' '
        call sal_c
        mov al, [fs:si]
        inc si
        call sal_h2
        loop .h
        pop cx
        call sal_nl
        jmp .lin
.tuplas:
        mov si, t_tuplas
        call sal_s
        lea si, [bp+R_CIS]
        lea di, [bp+R_CIS+CIS_TAM-2]
.t:
        cmp si, di
        ja .tfin
        mov al, [fs:si]
        cmp al, 0xFF
        je .tfin
        test al, al
        jnz .t1
        inc si
        jmp .t
.t1:
        push si
        mov si, t_sangria
        call sal_s
        pop si
        call sal_h2
        mov al, 'h'
        call sal_c
        mov al, ' '
        call sal_c
        ; el nombre
        push si
        mov ah, al
        mov al, [fs:si]
        mov si, nombres_tuplas
.bn:
        cmp byte [si], 0
        je .bnn
        cmp [si], al
        je .bnf
.bns:
        inc si
        cmp byte [si], 0
        jne .bns
        inc si
        jmp .bn
.bnn:
        mov si, t_tupla_otra
        jmp .bnp
.bnf:
        inc si
.bnp:
        call sal_s
        pop si
        mov al, ' '
        call sal_c
        mov al, '('
        call sal_c
        movzx eax, byte [fs:si+1]
        call sal_d
        mov al, ')'
        call sal_c
        ; VERS_1: las cadenas
        cmp byte [fs:si], 0x15
        jne .t2
        call vers1
.t2:
        call sal_nl
        movzx ax, byte [fs:si+1]
        cmp al, 0xFF
        je .tfin
        add si, ax
        add si, 2
        jmp .t
.tfin:
        pop dx
        pop cx
        ret

; las cadenas de VERS_1 (FS:SI = la tupla)
vers1:
        push si
        push cx
        push di
        movzx cx, byte [fs:si+1]
        lea di, [si+2]
        add di, cx                  ; fin
        add si, 4
        mov al, ':'
        call sal_c
.c:
        cmp si, di
        jae .r
        mov al, ' '
        call sal_c
        mov al, '"'
        call sal_c
.l:
        cmp si, di
        jae .q
        mov al, [fs:si]
        inc si
        cmp al, 0xFF
        je .q2
        test al, al
        jz .q
        cmp al, ' '
        jb .l
        cmp al, 0x7E
        ja .l
        call sal_c
        jmp .l
.q:
        mov al, '"'
        call sal_c
        jmp .c
.q2:
        mov al, '"'
        call sal_c
.r:
        pop di
        pop cx
        pop si
        ret

; la fecha y la hora
fecha:
        mov ah, 0x2A
        int 0x21
        push cx
        push dx
        movzx eax, dl
        call sal_d2
        mov al, '/'
        call sal_c
        pop dx
        movzx eax, dh
        call sal_d2
        mov al, '/'
        call sal_c
        pop cx
        movzx eax, cx
        call sal_d
        mov al, ' '
        call sal_c
        mov ah, 0x2C
        int 0x21
        movzx eax, ch
        call sal_d2
        mov al, ':'
        call sal_c
        movzx eax, cl
        call sal_d2
        ret

; ---- la salida (todo va al búfer; luego a la pantalla o al archivo) ----
sal_c:
        push di
        mov di, [salida]
        cmp di, buf_fin
        jae .r
        mov [di], al
        inc word [salida]
.r:
        pop di
        ret
sal_s:
        push ax
        push si
.l:
        lodsb
        test al, al
        jz .d
        call sal_c
        jmp .l
.d:
        pop si
        pop ax
        ret
; FS:SI = texto
sal_fs:
        push ax
        push si
.l:
        mov al, [fs:si]
        inc si
        test al, al
        jz .d
        call sal_c
        jmp .l
.d:
        pop si
        pop ax
        ret
sal_nl:
        push ax
        mov al, 13
        call sal_c
        mov al, 10
        call sal_c
        pop ax
        ret
sal_h2:
        push ax
        shr al, 4
        call .c
        pop ax
        push ax
        and al, 15
        call .c
        pop ax
        ret
.c:
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:
        jmp sal_c
sal_h4:
        xchg al, ah
        call sal_h2
        xchg al, ah
        jmp sal_h2
sal_d:
        pushad
        mov ebx, 10
        xor cx, cx
.l:
        xor edx, edx
        div ebx
        push dx
        inc cx
        test eax, eax
        jnz .l
.p:
        pop ax
        add al, '0'
        call sal_c
        loop .p
        popad
        ret
sal_d2:
        cmp eax, 10
        jae sal_d
        push ax
        mov al, '0'
        call sal_c
        pop ax
        jmp sal_d

vuelca_pantalla:
        mov dx, buf
        mov cx, [salida]
        sub cx, dx
        mov bx, 1
        mov ah, 0x40
        int 0x21
        ret

; DS:DX = texto con '$'
pon_dos:
        mov ah, 9
        int 0x21
        ret

; saltar el resto de la palabra de la opción (/INFORME -> tras la E)
salta_letras:
.l:
        mov al, [si]
        cmp al, ' '
        jbe .r
        cmp al, '/'
        je .r
        inc si
        jmp .l
.r:
        ret

; tras /INFORME, ¿un nombre de archivo? -> archivo
nombre_archivo:
        push si
.b:
        cmp byte [si], ' '
        jne .n
        inc si
        jmp .b
.n:
        cmp byte [si], 13
        je .no
        cmp byte [si], '/'
        je .no
        mov di, archivo
        mov cx, 79
.c:
        lodsb
        cmp al, ' '
        jbe .f
        cmp al, '/'
        je .f
        stosb
        loop .c
.f:
        mov byte [di], 0
        dec si
        add sp, 2
        ret
.no:
        pop si
        ret

modo        db 0                    ; 0 resumen, 1 informe, 2 quitar, 3 mirar
calla       db 0
origen      db 0                    ; 0 HSPPCM, 1 PCMBOOT, 2 la BIOS (arrancado de la tarjeta)
quit_ran    db 0
inf_off     dw 0
inf_seg     dw 0
salida      dw 0
archivo     times 80 db 0
nom_def     db "?:\PCMCIA.TXT", 0

t_estados   dw t_e0, t_e1, t_e2, t_e3, t_e4, t_e5, t_e6
t_e6        db "tarjeta de red NE2000 lista (para HSPRED)", 0
t_e6e       db "tarjeta de red 3Com EtherLink III lista (para HSPRED)", 0
t_e6w       db "tarjeta Wi-Fi Hermes lista (para HSPWIFI)", 0
t_red_es    db ", E/S ", 0
t_red_irq   db "h, IRQ ", 0
t_red_sond  db "ninguna (por sondeo)", 0
t_esred     db "h, red", 0
t_e0        db "vacía", 0
t_e1        db "tarjeta metida (sin preparar)", 0
t_e2        db "tarjeta de disco lista", 0
t_e3        db "tarjeta que no es de disco (no se usa)", 0
t_e4        db "tarjeta que no se ha podido preparar", 0
t_e5        db "quitada con seguridad (ya se puede sacar)", 0
t_fallos    dw t_f0, t_f1, t_f2, t_f3, t_f4, t_f5, t_f6, t_f7, t_f8, t_f9, t_f10, t_f11, t_f12
t_f12       db ": tarjeta CardBus de 32 bits (la maneja Hispa-Pentium)", 0
t_f11       db ": la tarjeta de red no contesta", 0
t_f0        db "", 0
t_f1        db ": no se enciende", 0
t_f2        db ": no dice «lista»", 0
t_f3        db ": sin CIS", 0
t_f4        db "", 0
t_f5        db ": sin puertos libres (/P:)", 0
t_f6        db ": sin hueco en la memoria superior (/M:)", 0
t_f7        db ": el disco no contesta", 0
t_f8        db ": el disco no admite LBA", 0
t_f9        db ": sin partición FAT", 0
t_f10       db ": no se puede leer", 0

t_ranura    db "  Ranura ", 0
t_dp        db ": ", 0
t_coma      db ", ", 0
t_mb_a      db " MB, a ", 0
t_5v        db "5 V", 0
t_33v       db "3,3 V", 0
t_apagada   db "apagada", 0
t_ctrl      db "PCMCIA: ", 0
t_82365     db "controlador 82365 (o compatible)", 0
t_pd6710    db "Cirrus Logic CL-PD6710", 0
t_pd672x    db "Cirrus Logic CL-PD672x", 0
t_en        db " en ", 0
t_h_coma    db "h, ", 0
t_nranuras  db " ranura(s)", 0
t_lleva_drv db " (HSPPCM.SYS)", 0
t_lleva_boot db " (arranque desde la tarjeta, PCMBOOT)", 0
t_lleva_bios db " (arranque desde la tarjeta, por la BIOS)", 0
t_sinunidad db "Sin tarjeta de disco preparada.", 0
t_seria     db " Al meterla será la unidad ", 0
t_unidad    db "La tarjeta de disco es la unidad ", 0
t_unidad2   db ": (ranura ", 0
t_unidad3   db "). Antes de sacarla: PCMCIA /QUITAR", 0
t_unidad3b  db "): el disco del sistema; apague antes de sacarla.", 0
t_inf_tit   db "Informe de PCMCIA de Hispa-DOS (PCMCIA.COM 1.0), ", 0
t_id        db "Identificación (registro 00h): ", 0
t_chip      db "h; información del chip (1Fh): ", 0
t_rev       db "h, revisión ", 0
t_ventana   db "; ventana para el CIS: ", 0
t_registro  db "Registro del controlador:", 13, 10, 0
t_guardado  db "Informe guardado en ", 0
t_noguarda  db "No se ha podido guardar el informe en ", 0
t_ind       db "    Registros: índice ", 0
t_ind2      db "h + ", 0
t_st        db "h; estado (01h): ", 0
t_st2       db "h (", 0
t_st_metida db "metida", 0
t_st_fuera  db "sin tarjeta", 0
t_st_enc    db ", con corriente", 0
t_st_lista  db ", lista", 0
t_st_wp     db ", protegida contra escritura", 0
t_pot       db "    Energía (02h): ", 0
t_vcc       db "h; Vcc: ", 0
t_misc1     db "; Cirrus control 1 (16h) al empezar: ", 0
t_misc1b    db "h (detección de 5 V: ", 0
t_veces     db "    Veces preparada: ", 0
t_func      db "    Función (FUNCID): ", 0
t_disco     db "h, disco", 0
t_nodisco   db "h, no es disco", 0
t_ata       db ", interfaz ATA (FUNCE)", 0
t_puertos   db "    Puertos: ", 0
t_cor       db "h; configuración (COR) ", 0
t_cor2      db "h, en la dirección ", 0
t_cor3      db "h de atributos; ", 0
t_cor4      db "sin IRQ (sondeo)", 0
t_cor5      db "IRQ ", 0
t_modelo    db "    Disco: «", 0
t_serie     db "», serie «", 0
t_fw        db "», versión «", 0
t_sectores  db "    Tamaño: ", 0
t_cierra    db "»", 0
t_h_guion   db "h-", 0
t_sect2     db " sectores (", 0
t_mb        db " MB); la partición empieza en el sector ", 0
t_leidos    db "    Leídos: ", 0
t_escritos  db " sectores; escritos: ", 0
t_ataest    db "; último estado ATA: ", 0
t_ataer     db "h, error: ", 0
t_cis_tit   db "    CIS (memoria de atributos, direcciones pares):", 13, 10, 0
t_tuplas    db "    Tuplas:", 13, 10, 0
t_sangria   db "      ", 0
t_tupla_otra db "?", 0
t_sin1      db "No hay controlador de PCMCIA cargado (HSPPCM.SYS) ni arranque desde la", 13, 10
            db "tarjeta. Lo que contestan los puertos del 82365 (registro 00h de las", 13, 10
            db "ranuras 00h, 40h, 80h y C0h; un 82365 da 82h-8Fh, nada da FFh):", 13, 10, 0
t_sin2      db "h:", 0
t_sin3      db "Si HSPPCM.SYS está en CONFIG.SYS y no se ha quedado, al arrancar dijo por qué.", 13, 10, 0
nombres_tuplas:
            db 0x01, "DEVICE", 0
            db 0x10, "CHECKSUM", 0
            db 0x13, "LINKTARGET", 0
            db 0x14, "NO_LINK", 0
            db 0x15, "VERS_1", 0
            db 0x17, "DEVICE_A", 0
            db 0x18, "JEDEC_C", 0
            db 0x19, "JEDEC_A", 0
            db 0x1A, "CONFIG", 0
            db 0x1B, "CFTABLE_ENTRY", 0
            db 0x1C, "DEVICE_OC", 0
            db 0x1D, "DEVICE_OA", 0
            db 0x20, "MANFID", 0
            db 0x21, "FUNCID", 0
            db 0x22, "FUNCE", 0
            db 0x40, "VERS_2", 0
            db 0

msg_nada    db "No hay PCMCIA: ni HSPPCM.SYS en CONFIG.SYS ni arranque desde la tarjeta.", 13, 10, "$"
msg_sistema db "La tarjeta es el disco del sistema (se ha arrancado de ella): apague el", 13, 10
            db "equipo antes de sacarla.", 13, 10, "$"
msg_novacia db "La tarjeta no contesta: no se ha podido vaciar su caché. NO LA SAQUE todavía:", 13, 10
            db "pruebe otra vez (PCMCIA /QUITAR) dentro de un momento.", 13, 10, "$"
msg_nadaq   db "No hay ninguna tarjeta de disco que quitar.", 13, 10, "$"
msg_quitada db "Listo: ya puede sacar la tarjeta de la ranura ", 0
msg_quitada2 db ".", 13, 10, 0
msg_ayuda   db "PCMCIA: las tarjetas PCMCIA (CompactFlash con adaptador, PC Card ATA).", 13, 10
            db "  PCMCIA                   qué hay en cada ranura y la letra de la tarjeta", 13, 10
            db "  PCMCIA /INFORME [archivo] todo en un archivo (por omisión \PCMCIA.TXT", 13, 10
            db "                           en la tarjeta o en la unidad de arranque)", 13, 10
            db "  PCMCIA /QUITAR           dejarla lista para sacarla (quitar con seguridad)", 13, 10
            db "  PCMCIA /MIRAR            volver a mirar las ranuras", 13, 10
            db "  /CALLA                   sin aviso si no hay PCMCIA", 13, 10
            db "Necesita HSPPCM.SYS en CONFIG.SYS, o arrancar desde la tarjeta.", 13, 10, "$"

; ---- los puentes CardBus ----
%define CBIO_PCI
%define CBIO_MEM
%include "pcic_cbio.inc"

; «puente CardBus TI PCI1250 (104C:AC16)» de la ranura FS:BP
sal_cb_nombre:
        push eax
        push si
        mov si, t_cb_nom
        call sal_s
        mov eax, [fs:bp+R_CBID]
        call cb_nombre
        call sal_s
        mov si, t_cb_par
        call sal_s
        mov ax, [fs:bp+R_CBID]
        call sal_h4
        mov al, ':'
        call sal_c
        mov ax, [fs:bp+R_CBID+2]
        call sal_h4
        mov al, ')'
        call sal_c
        pop si
        pop eax
        ret

sal_h8:
        push eax
        shr eax, 16
        call sal_h4
        pop eax
        jmp sal_h4

; BX = bus/disp./función -> «00:04.0»
sal_bdf:
        push ax
        mov al, bh
        call sal_h2
        mov al, ':'
        call sal_c
        mov al, bl
        shr al, 3
        call sal_h2
        mov al, '.'
        call sal_c
        mov al, bl
        and al, 7
        add al, '0'
        call sal_c
        pop ax
        ret

; la ranura FS:BP de un puente: la función, la BAR0 y el zócalo (ahora)
informe_cb_ranura:
        lfs bx, [inf_off]
        cmp word [fs:bx+I_RTAM], R_TAMCB
        jb .r
        cmp byte [fs:bp+R_CB], 0
        je .r
        mov si, t_cbr
        call sal_s
        push bx
        mov bx, [fs:bp+R_CBBDF]
        call sal_bdf
        pop bx
        mov si, t_cb_bar
        call sal_s
        mov eax, [fs:bp+R_CBBAR]
        call sal_h8
        mov al, 'h'
        call sal_c
        test byte [fs:bp+R_CBFL], CF_BAR
        jz .z
        mov si, t_cb_puesta
        call sal_s
.z:
        mov eax, [fs:bp+R_CBBAR]
        test eax, eax
        jz .nl
        mov si, t_cbz
        call sal_s
        mov esi, eax
        add esi, CB_ESTADO
        call cb_mrd
        call sal_h8
        mov si, t_cbz2
        call sal_s
        mov esi, [fs:bp+R_CBBAR]
        add esi, CB_CONTROL
        call cb_mrd
        call sal_h8
        mov al, 'h'
        call sal_c
.nl:
        call sal_nl
.r:
        ret

; todas las funciones de clase 0607h del PCI: el espacio de configuración y,
; si tienen BAR0 y la memoria activa, los registros del zócalo y los ExCA de
; la memoria (sin el 04h, que se borra al leerlo)
informe_pci:
        pushad
        push fs
        call cb_hay_pci
        jc .r
        xor bx, bx
.d:
        mov di, 0x08
        call cb_cfg_rd
        jc .s
        shr ecx, 16
        cmp cx, 0x0607
        jne .s
        call sal_nl
        mov si, t_cbp
        call sal_s
        call sal_bdf
        mov al, ' '
        call sal_c
        xor di, di
        call cb_cfg_rd
        mov eax, ecx
        call cb_nombre
        call sal_s
        mov si, t_cb_par
        call sal_s
        mov ax, cx
        call sal_h4
        mov al, ':'
        call sal_c
        shr ecx, 16
        mov ax, cx
        call sal_h4
        mov si, t_cbp2
        call sal_s
        ; el espacio de configuración, 16 por línea
        xor di, di
.l:
        mov si, t_sangria
        call sal_s
        mov ax, di
        call sal_h2
        mov al, ':'
        call sal_c
.o:
        mov al, ' '
        call sal_c
        call cb_cfg_rb
        call sal_h2
        inc di
        test di, 15
        jnz .o
        call sal_nl
        cmp di, 256
        jb .l
        ; el zócalo
        mov di, 0x04
        call cb_cfg_rd
        test cl, 2
        jz .s
        mov di, 0x10
        call cb_cfg_rd
        and ecx, 0xFFFFF000
        jz .s
        mov si, t_cbzt
        call sal_s
        mov eax, ecx
        call sal_h8
        mov si, t_cbzt2
        call sal_s
        mov edx, ecx
        xor di, di
.zl:
        mov si, t_sangria
        call sal_s
        mov ax, di
        call sal_h4
        mov al, ':'
        call sal_c
        mov cx, 4
.zo:
        mov al, ' '
        call sal_c
        cmp di, CB_EXCA + 4         ; (el 04h de los ExCA se borra al leerlo)
        je .salta
        mov esi, edx
        movzx eax, di
        add esi, eax
        call cb_mrd
        call sal_h8
        jmp .zs
.salta:
        mov si, t_cbsalta
        call sal_s
.zs:
        add di, 4
        loop .zo
        call sal_nl
        cmp di, 0x20
        jne .z2
        mov di, CB_EXCA
.z2:
        cmp di, CB_EXCA + 0x40
        jb .zl
.s:
        inc bx
        cmp bx, [cb_tope]
        jb .d
.r:
        pop fs
        popad
        ret

t_cb_nom    db "puente CardBus ", 0
t_cb_par    db " (", 0
t_cb_bar    db ", BAR0 ", 0
t_cb_puesta db " (puesta por HSPPCM/PCMBOOT)", 0
t_cbr       db "    Puente CardBus: función ", 0
t_cbz       db "; zócalo: estado (08h) ", 0
t_cbz2      db "h, control (10h) ", 0
t_cbp       db "Puente CardBus ", 0
t_cbp2      db "), espacio de configuración PCI:", 13, 10, 0
t_cbzt      db "  Registros del zócalo (BAR0 ", 0
t_cbzt2     db "h; 0000h-001Fh y los ExCA, 0800h-083Fh):", 13, 10, 0
t_cbsalta   db "--------", 0

buf:
buf_fin     equ 0xF000
