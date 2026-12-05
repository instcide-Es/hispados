; =============================================================================
;  Hispa-DOS - PCMCIA: los puentes CardBus (PCI a PC Card), lo común: su
;  espacio de configuración (por la BIOS PCI, INT 1Ah AX=B1xxh), los
;  registros del zócalo en la memoria (BAR0, por encima de 1 MB: modo
;  «irreal» en modo real; INT 15h AH=87h en modo V86) y los nombres.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Lo usan lib/pcic_cb.inc (HSPPCM.SYS y PCMBOOT.SYS) y PCMCIA.COM (el
;  informe). Escrito con el estándar PC Card (el puente CardBus: los
;  registros del zócalo y el 44h, «16-bit legacy mode base») y el manual
;  público del TI PCI1250; para ver qué hace cada puente, yenta_socket.c,
;  ti113x.h e i82092.c de Linux (GPL-2.0), solo leídos. docs/PCMCIA.md.
;  Todo va por CS:. Dos partes: CBIO_MEM (los registros en la memoria: lo
;  que se queda residente) y CBIO_PCI (la configuración y los nombres: solo
;  al arrancar); quien lo incluye define una o las dos.
; =============================================================================

%ifdef CBIO_PCI
; ---- el espacio de configuración: BX = bus/disp./función, DI = registro ----
; -> ECX = el registro de 32 bits que contiene DI (alineado); CF si falla
cb_cfg_rd:
        push ax
        push di
        and di, 0xFC
        mov ax, 0xB10A
        int 0x1A
        pop di
        pop ax
        ret

; -> AL = el octeto DI (AH se pierde)
cb_cfg_rb:
        push cx
        mov ax, 0xB108
        int 0x1A
        mov al, cl
        pop cx
        ret

; CL, CX o ECX -> el registro DI (octeto, palabra o doble palabra)
cb_cfg_w8:
        push ax
        mov ax, 0xB10B
        jmp cb_cfg_w
cb_cfg_w16:
        push ax
        mov ax, 0xB10C
        jmp cb_cfg_w
cb_cfg_w32:
        push ax
        mov ax, 0xB10D
cb_cfg_w:
        int 0x1A
        pop ax
        ret

; ¿BIOS PCI? -> CF si no; si la hay, [cb_tope] = primer bus/disp./función
; que ya no existe (el último bus + 1, por 256)
cb_hay_pci:
        pushad
        mov ax, 0xB101
        xor edi, edi
        int 0x1A
        jc .no
        test ah, ah
        jnz .no
        cmp edx, 0x20494350         ; 'PCI '
        jne .no
        movzx ax, cl
        inc ax
        shl ax, 8
        mov [cs:cb_tope], ax
        popad
        clc
        ret
.no:
        popad
        stc
        ret

; ---- el nombre: EAX = fabricante (bajo) y modelo (alto) -> CS:SI ----
cb_nombre:
        push bx
        push edx
        mov bx, cb_nombres
.l:
        mov edx, [cs:bx]
        test edx, edx
        jz .gen
        lea si, [bx+4]
        cmp edx, eax
        je .r
        cmp dx, ax
        jne .sig
        shr edx, 16
        cmp dx, 0xFFFF              ; (cualquier modelo de ese fabricante)
        je .r
.sig:
        add bx, 4
.z:
        mov dl, [cs:bx]
        inc bx
        test dl, dl
        jnz .z
        jmp .l
.gen:
        mov si, cb_n_gen
.r:
        pop edx
        pop bx
        ret

; los de yenta_socket.c de Linux (los que se encuentran en los portátiles)
cb_nombres:
        dd 0xAC12104C
        db "TI PCI1130", 0
        dd 0xAC15104C
        db "TI PCI1131", 0
        dd 0xAC13104C
        db "TI PCI1031", 0
        dd 0xAC16104C
        db "TI PCI1250", 0
        dd 0xAC17104C
        db "TI PCI1220", 0
        dd 0xAC18104C
        db "TI PCI1260", 0
        dd 0xAC19104C
        db "TI PCI1221", 0
        dd 0xAC1A104C
        db "TI PCI1210", 0
        dd 0xAC1B104C
        db "TI PCI1450", 0
        dd 0xAC1C104C
        db "TI PCI1225", 0
        dd 0xAC1D104C
        db "TI PCI1251A", 0
        dd 0xAC1E104C
        db "TI PCI1211", 0
        dd 0xAC1F104C
        db "TI PCI1251B", 0
        dd 0xAC50104C
        db "TI PCI1410", 0
        dd 0xAC51104C
        db "TI PCI1420", 0
        dd 0xAC52104C
        db "TI PCI1451", 0
        dd 0xAC53104C
        db "TI PCI1421", 0
        dd 0xAC55104C
        db "TI PCI1520", 0
        dd 0xAC56104C
        db "TI PCI1510", 0
        dd 0xAC57104C
        db "TI PCI1530", 0
        dd 0xAC58104C
        db "TI PCI1515", 0
        dd 0xFFFF104C
        db "Texas Instruments", 0
        dd 0xFFFF1217
        db "O2Micro", 0
        dd 0xFFFF1180
        db "Ricoh", 0
        dd 0xFFFF1524
        db "ENE", 0
        dd 0xFFFF1179
        db "Toshiba ToPIC", 0
        dd 0x11101013
        db "Cirrus Logic CL-PD6832", 0
        dd 0
cb_n_gen    db "puente CardBus", 0

cb_tope     dw 0
%endif

%ifdef CBIO_MEM
; ---- los registros del zócalo (en la memoria) ----
; ESI = dirección física -> EAX (un acceso de 32 bits)
cb_mrd:
        pushf
        cli
        push ebx
        smsw bx
        or bl, [cs:cb_v86]
        test bl, 1
        jnz .v
        push fs
        call cb_irreal
        call cb_a20_abre
        mov eax, [fs:esi]
        call cb_a20_deja
        pop fs
        jmp .r
.v:
        push edi
        call cb_lin
        mov edi, ebx
        call cb_copia
        mov eax, [cs:cb_val]
        pop edi
.r:
        pop ebx
        popf
        ret

; ESI = dirección física, EAX = valor
cb_mwr:
        pushf
        cli
        push ebx
        smsw bx
        or bl, [cs:cb_v86]
        test bl, 1
        jnz .v
        push fs
        call cb_irreal
        call cb_a20_abre
        mov [fs:esi], eax
        call cb_a20_deja
        pop fs
        jmp .r
.v:
        push esi
        push edi
        mov [cs:cb_val], eax
        mov edi, esi
        call cb_lin
        mov esi, ebx
        call cb_copia
        pop edi
        pop esi
.r:
        pop ebx
        popf
        ret

; EBX = dirección lineal de CS:cb_val
cb_lin:
        xor ebx, ebx
        mov bx, cs
        shl ebx, 4
        add ebx, cb_val
        ret

; modo V86 (HSPEMM, EMM386): 4 octetos de la física ESI a la EDI con
; INT 15h AH=87h (descriptores de 32 bits: el octeto alto de la base en +7).
; HSPEMM lo hace con un único MOVSD (docs/HSPEMM.md, «HSPUSB en modo V86»).
cb_copia:
        push eax
        push cx
        push si
        push es
        mov [cs:cb_i15+0x12], esi
        mov eax, esi
        shr eax, 24
        mov byte [cs:cb_i15+0x15], 0x93
        mov byte [cs:cb_i15+0x16], 0
        mov [cs:cb_i15+0x17], al
        mov [cs:cb_i15+0x1A], edi
        mov eax, edi
        shr eax, 24
        mov byte [cs:cb_i15+0x1D], 0x93
        mov byte [cs:cb_i15+0x1E], 0
        mov [cs:cb_i15+0x1F], al
        push cs
        pop es
        mov si, cb_i15
        mov cx, 2
        mov ah, 0x87
        int 0x15
        pop es
        pop si
        pop cx
        pop eax
        ret

; modo real: FS con límite de 4 GB (modo «irreal»). Interrupciones cerradas.
cb_irreal:
        push eax
        push bx
        xor eax, eax
        mov ax, cs
        shl eax, 4
        add eax, cb_gdt
        mov [cs:cb_gdtr+2], eax
        lgdt [cs:cb_gdtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp short .pm
.pm:
        mov bx, 8
        mov fs, bx
        and al, 0xFE
        mov cr0, eax
        jmp short .rm
.rm:
        xor bx, bx
        mov fs, bx
        pop bx
        pop eax
        ret

; la línea A20 (puerto 92h), abierta solo si la dirección ESI tiene el bit
; 20 (las que pone HSPPCM no lo tienen) -> BH = 1 si se ha abierto, BL antes
cb_a20_abre:
        xor bh, bh
        test esi, 0x00100000
        jz .r
        push ax
        in al, 0x92
        mov bl, al
        test al, 2
        jnz .ya
        or al, 2
        and al, 0xFE
        out 0x92, al
        mov bh, 1
.ya:
        pop ax
.r:
        ret
cb_a20_deja:
        test bh, bh
        jz .r
        push ax
        mov al, bl
        and al, 0xFE
        out 0x92, al
        pop ax
.r:
        ret

; ---- datos de CBIO_MEM ----
            db "CBV86"              ; [PRUEBA] el simulador busca esto
cb_v86      db 0                    ; (1: hacer como en modo V86)
            align 4
cb_val      dd 0
cb_i15      times 16 db 0
            dw 0xFFFF, 0, 0x9300, 0
            dw 0xFFFF, 0, 0x9300, 0
            times 16 db 0
cb_gdtr     dw 15
            dd 0
            align 8
cb_gdt      dq 0
            dw 0xFFFF, 0
            db 0, 0x92, 0xCF, 0
%endif
