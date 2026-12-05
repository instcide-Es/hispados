; =============================================================================
;  Hispa-DOS - PCMCIA: los puentes CardBus (PCI a PC Card: TI PCI1xxx,
;  O2Micro, Ricoh, ENE, ToPIC...) para las tarjetas de 16 bits
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Los portátiles Pentium II/III no llevan un 82365 en el bus ISA sino un
;  puente CardBus en el PCI, con los mismos registros «ExCA» del 82365 para
;  las tarjetas de 16 bits. Aquí se busca cada función de clase 0607h, se le
;  da lo que la BIOS no puso (la orden PCI, la BAR0 de los registros del
;  zócalo, el modo «legacy» que deja los ExCA en 3E0h/3E1h, las IRQ de las
;  tarjetas de 16 bits por ISA) y desde ahí lib/pcic.inc la trata como un
;  82365: la misma detección, el mismo CIS, la misma configuración. Lo que
;  cambia es la corriente: la da el registro de control del zócalo (Vcc a
;  5 o 3,3 V según lo que diga la tarjeta en sus patillas VS), y una tarjeta
;  CardBus de 32 bits no se enciende (eso es de Hispa-Pentium).
;  Escrito con el estándar PC Card y el manual público del TI PCI1250; para
;  ver qué hace cada puente, yenta_socket.c, ti113x.h e i82092.c de Linux
;  (GPL-2.0), solo leídos. docs/PCMCIA.md, «Puentes CardBus».
;  Esto es lo que se queda residente (la corriente y el estado del zócalo);
;  buscar y preparar los puentes, lib/pcic_cbini.inc (solo al arrancar).
; =============================================================================

%define CBIO_MEM
%include "pcic_cbio.inc"
%undef CBIO_MEM
%undef CBIO_PCI

; ---- los registros del zócalo de la ranura CS:BP (DX = registro) ----
cb_zrd:
        push esi
        mov esi, [cs:bp+R_CBBAR]
        movzx edx, dx
        add esi, edx
        call cb_mrd
        pop esi
        ret
cb_zwr:
        push esi
        mov esi, [cs:bp+R_CBBAR]
        movzx edx, dx
        add esi, edx
        call cb_mwr
        pop esi
        ret

; -----------------------------------------------------------------------------
;  Antes de dar corriente: ¿qué tarjeta es? (el estado del zócalo, 08h)
;  -> R_VCC (33 si la tarjeta admite 3,3 V; si no, 50); CF y SI = el motivo
;  si no es de 16 bits (CardBus de 32 bits, o no se reconoce)
; -----------------------------------------------------------------------------
cb_tarjeta:
        push eax
        push dx
        mov byte [cs:bp+R_VCC], 50
        cmp dword [cs:bp+R_CBBAR], 0
        je .ok                      ; sin registros del zócalo: 5 V por los ExCA
        mov dx, CB_ESTADO
        call cb_zrd
        test eax, CE_5V | CE_3V
        jnz .t
        ; sin tensiones: que el puente vuelva a mirar las patillas VS
        mov dx, CB_FUERZA
        mov eax, 0x4000
        call cb_zwr
        mov ax, 50
        call espera_ms
        mov dx, CB_ESTADO
        call cb_zrd
.t:
        mov [cs:bp+R_CBEST], eax
        test eax, CE_CB
        jnz .cb32
        test eax, CE_NOTARJ
        jnz .rara
        test eax, CE_3V
        jz .ok
        mov byte [cs:bp+R_VCC], 33
.ok:
        clc
        jmp .r
.cb32:
        mov si, t_cb32
        jmp .no
.rara:
        mov si, t_cb_rara
.no:
        stc
.r:
        pop dx
        pop eax
        ret

; la corriente por el registro de control del zócalo: Vcc según R_VCC (o
; nada con R_VCC = 0), sin Vpp. -> AH = los bits de Vcc del registro 02h de
; los ExCA (10h: 5 V, 18h: 3,3 V; los puentes «Yenta» los llevan a la par)
cb_vcc:
        push eax
        push dx
        xor eax, eax
        cmp byte [cs:bp+R_VCC], 0
        je .w
        mov al, 0x20                ; 5 V
        cmp byte [cs:bp+R_VCC], 33
        jne .w
        mov al, 0x30                ; 3,3 V
.w:
        mov [cs:bp+R_CBCTL], eax
        cmp dword [cs:bp+R_CBBAR], 0
        je .r
        mov dx, CB_CONTROL
        call cb_zwr
.r:
        pop dx
        pop eax
        mov ah, 0x10
        cmp byte [cs:bp+R_VCC], 33
        jne .x
        mov ah, 0x18
.x:
        ret

; ---- datos ----
t_cb32      db "tarjeta CardBus de 32 bits: la maneja Hispa-Pentium (en DOS no se usa).", 0
t_cb_rara   db "el puente no reconoce la tarjeta (estado del zócalo).", 0
