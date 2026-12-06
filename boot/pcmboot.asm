; =============================================================================
;  PCMBOOT.SYS - arrancar Hispa-DOS desde una tarjeta de disco PCMCIA (una
;  CompactFlash con su adaptador PC Card ATA) en un portátil cuya BIOS no
;  sabe arrancar de ella (el Compaq Armada 1130T y casi todos los de los 90).
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Va en un disquete (tools/mkpcmcia.py): su sector de arranque (boot/boot.asm
;  con -DPCMBOOT) lo carga en 0070:0000 con DL = la disquetera y DS:SI = su
;  copia (8000:0000). Entonces, antes de que haya ningún DOS:
;    1. busca el controlador PCMCIA, enciende la tarjeta, lee su CIS y la
;       configura (lib/pcic.inc, lo mismo que HSPPCM.SYS);
;    2. se queda arriba de la memoria convencional (baja 0:413h) con su
;       INT 13h: la tarjeta pasa a ser el disco 80h y los discos de la BIOS
;       van un número más arriba (el interno, 81h);
;    3. lee el sector 0 de la tarjeta en 0:7C00h y salta a él con DL = 80h:
;       arranca lo que haya en la tarjeta (el Hispa-486 instalado), que la
;       ve como su disco duro C:.
;  Si algo falla (o se pulsa Esc), apaga la tarjeta y arranca Hispa-DOS del
;  propio disquete (su sector de arranque de siempre va dentro de este
;  archivo), que carga HSPPCM.SYS y deja el informe con PCMCIA /INFORME.
;
;  INT 13h, disco 80h: 00h, 01h, 02h, 03h, 04h, 08h, 0Ch, 0Dh, 10h, 11h,
;  14h, 15h, 41h-44h, 47h y 48h (EDD 1.1, sin «extraíble»: es el disco del
;  sistema). La geometría (CHS) es la de la BPB de la partición, la que puso
;  quien la formateó. AX=DD00h con BX=5043h ('PC'): BX=4850h ('HP'),
;  ES:DI = la información (lib/pcic.inc, I_*), para PCMCIA.COM y HSPPCM.
; =============================================================================
        cpu 386
        bits 16
        org 0

VERSION     equ 0x0100
LOG_TAM     equ 1024

inicio:
        jmp init

; -----------------------------------------------------------------------------
;  Lo que se queda (se copia arriba de la memoria convencional)
; -----------------------------------------------------------------------------
firma       db "PCMB"
old13       dd 0
ubp         dw 0                    ; la ranura de la tarjeta
geo_h       dw 0                    ; cabezas
geo_s       dw 0                    ; sectores por pista
geo_c       dw 0                    ; cilindros
ultimo      db 0                    ; estado de la última operación
st13        db 0
sv_ah       db 0
sv_dl       db 0
eco         db 0

int13:
        cmp dl, 0x80
        je .mio
        jb .bios
        ; los discos de la BIOS: un número más arriba que para ella
        mov [cs:sv_ah], ah
        mov [cs:sv_dl], dl
        dec dl
        pushf
        call far [cs:old13]
        pushf
        cmp byte [cs:sv_ah], 0x08
        je .f08
        cmp byte [cs:sv_ah], 0x15   ; (CX:DX = tamaño)
        je .fret
        mov dl, [cs:sv_dl]
        jmp .fret
.f08:
        ; cuántos discos: los de la BDA (que ya cuentan la tarjeta); unas
        ; BIOS los leen de ahí y otras los llevan aparte
        push ds
        push word 0
        pop ds
        mov dl, [0x475]
        pop ds
.fret:
        popf
        retf 2
.bios:
        jmp far [cs:old13]
.mio:
        sti
        pushad
        push ds
        push es
        mov bp, sp
        ; [bp+0] ES, [bp+2] DS, [bp+4] EDI, [bp+8] ESI, [bp+20] EBX,
        ; [bp+24] EDX, [bp+28] ECX, [bp+32] EAX, [bp+40] indicadores
        mov byte [cs:st13], 0
        cld
        cmp ah, 0x02
        je f_lee
        cmp ah, 0x03
        je f_escribe
        cmp ah, 0x42
        je f_lee_ext
        cmp ah, 0x43
        je f_escribe_ext
        cmp ah, 0x08
        je f_param
        cmp ah, 0x15
        je f_tipo
        cmp ah, 0x41
        je f_hay_ext
        cmp ah, 0x48
        je f_param_ext
        cmp ah, 0x01
        je f_estado
        cmp ah, 0xDD
        je f_info
        cmp ah, 0x00
        je fin13
        cmp ah, 0x04
        je fin13
        cmp ah, 0x0C
        je fin13
        cmp ah, 0x0D
        je fin13
        cmp ah, 0x10
        je fin13
        cmp ah, 0x11
        je fin13
        cmp ah, 0x14
        je fin13
        cmp ah, 0x44
        je fin13
        cmp ah, 0x47
        je fin13
        mov byte [cs:st13], 0x01    ; función que no hay
fin13:
        mov al, [cs:st13]
        mov [cs:ultimo], al
        mov [bp+33], al             ; AH
        push ds
        push word 0
        pop ds
        mov [0x474], al             ; (el estado del disco en la BDA)
        pop ds
        and byte [bp+40], 0xFE
        test al, al
        jz .r
        or byte [bp+40], 1
.r:
        pop es
        pop ds
        popad
        iret
; AH = AL sin error (15h y 41h devuelven así su respuesta)
fin_ah:
        mov byte [cs:ultimo], 0
        mov [bp+33], al
        and byte [bp+40], 0xFE
        jmp fin13.r
; AH=15h: tipo 3 (disco fijo), CX:DX = sectores
f_tipo:
        push bp
        mov bp, [cs:ubp]
        mov eax, [cs:bp+R_SECT]
        pop bp
        mov [bp+24], ax
        shr eax, 16
        mov [bp+28], ax
        mov al, 3
        jmp fin_ah
; AH=01h: el estado de la anterior
f_estado:
        mov al, [cs:ultimo]
        mov [cs:st13], al
        jmp fin13
; AH=41h: ¿extensiones? (EDD 1.1, acceso por paquetes)
f_hay_ext:
        cmp bx, 0x55AA
        jne f_mal
        mov word [bp+20], 0xAA55
        mov word [bp+28], 0x0001
        mov al, 0x21
        jmp fin_ah
f_mal:
        mov byte [cs:st13], 0x01
        jmp fin13
; AH=08h: la geometría y cuántos discos hay
f_param:
        mov word [bp+32], 0         ; AX = 0
        mov ax, [cs:geo_c]
        dec ax
        mov ch, al
        mov cl, ah
        shl cl, 6
        or cl, [cs:geo_s]
        mov [bp+28], cx
        mov dh, [cs:geo_h]
        dec dh
        push ds
        push word 0
        pop ds
        mov dl, [0x475]
        pop ds
        mov [bp+24], dx
        jmp fin13
; AH=48h: los parámetros (EDD)
f_param_ext:
        cmp word [si], 26
        jb f_mal
        mov word [si], 26
        mov word [si+2], 0x0002     ; geometría válida (fijo, no extraíble)
        movzx eax, word [cs:geo_c]
        mov [si+4], eax
        movzx eax, word [cs:geo_h]
        mov [si+8], eax
        movzx eax, word [cs:geo_s]
        mov [si+12], eax
        push bp
        mov bp, [cs:ubp]
        mov eax, [cs:bp+R_SECT]
        pop bp
        mov [si+16], eax
        mov dword [si+20], 0
        mov word [si+24], 512
        jmp fin13
; AX=DD00h, BX=5043h: la información
f_info:
        cmp bx, 0x5043
        jne f_mal
        mov word [bp+20], 0x4850
        mov word [bp+28], VERSION
        mov word [bp+0], cs
        mov word [bp+4], info
        mov word [bp+32], 0
        jmp fin13
; AH=02h/03h: CHS
f_escribe:
        mov byte [cs:ata_dir], 1
        jmp f_chs
f_lee:
        mov byte [cs:ata_dir], 0
f_chs:
        ; C = CH + 2 bits altos de CL, S = CL & 3Fh, H = DH
        movzx eax, cl
        shl ax, 2
        mov al, ch
        movzx esi, dh
        movzx edi, cl
        and di, 0x3F
        jz .mal
        dec di
        cmp si, [cs:geo_h]
        jae .mal
        movzx ecx, word [cs:geo_h]
        mul ecx                     ; C * cabezas
        add eax, esi
        movzx ecx, word [cs:geo_s]
        mul ecx
        add eax, edi
        mov ebx, eax
        movzx cx, byte [bp+32]      ; AL = cuántos
        mov di, [bp+20]             ; ES:BX
        mov es, [bp+0]
        call rw13
        mov [bp+32], al             ; los hechos
        jmp fin13
.mal:
        mov byte [cs:st13], 0x04    ; sector no encontrado
        mov byte [bp+32], 0
        jmp fin13
; AH=42h/43h: por paquete (DS:SI)
f_escribe_ext:
        mov byte [cs:ata_dir], 1
        jmp f_ext
f_lee_ext:
        mov byte [cs:ata_dir], 0
f_ext:
        cmp dword [si+12], 0        ; LBA de 64 bits: más de 2 TB, no
        jne .mal
        mov ebx, [si+8]
        mov cx, [si+2]
        les di, [si+4]
        call rw13
        movzx ax, al
        mov ds, [bp+2]
        mov si, [bp+8]
        mov [si+2], ax
        jmp fin13
.mal:
        mov byte [cs:st13], 0x01
        jmp fin13

; EBX = sector, CX = cuántos, ES:DI = búfer -> AL = hechos; st13
rw13:
        push bp
        mov bp, [cs:ubp]
        mov ax, cx
        movzx edx, cx
        add edx, ebx
        jc .fuera
        cmp edx, [cs:bp+R_SECT]
        ja .fuera
        mov dx, [cs:bp+R_IO]
        mov [cs:ata_base], dx
        push ax
        call ata_rw
        pop ax
        jnc .ok
        sub ax, cx
        mov byte [cs:st13], 0x20    ; fallo de la controladora
        cmp byte [cs:ata_st], 0xFF
        jne .r
        mov byte [cs:st13], 0xAA    ; no preparada (¿sacada?)
        jmp .r
.ok:
        movzx edx, ax
        lea si, [bp+R_LEC]
        cmp byte [cs:ata_dir], 0
        je .c
        lea si, [bp+R_ESC]
.c:
        add [cs:si], edx
        jmp .r
.fuera:
        xor ax, ax
        mov byte [cs:st13], 0x04
.r:
        pop bp
        ret

%include "pcic.inc"

info:
            db "HPCM"
            db 1, 1                 ; formato, origen: PCMBOOT
            times I_TAM - 6 db 0
ranuras:    times MAXRAN * R_TAM db 0
sbuf:       times 512 db 0
log_buf:    times LOG_TAM db 0
res_fin:

; -----------------------------------------------------------------------------
;  La puesta en marcha (no se queda)
; -----------------------------------------------------------------------------
init:
        sti
        cld
        mov [cs:arr_dl], dl
        push cs
        pop ds
        mov word [cs:info+I_LOG], log_buf
        mov word [cs:info+I_RAN], ranuras
        mov word [cs:info+I_RTAM], R_TAM
        mov byte [cs:info+I_UNIDAD], 0xFF
        mov byte [cs:info+I_LETRA], 2  ; C:
        mov si, msg_hola
        call pon
        mov byte [cs:eco], 2
%ifdef PRUEBA_IDE
        ; [PRUEBA] solo para las pruebas en QEMU (que no tiene PCMCIA): la
        ; «tarjeta» es el disco maestro del canal IDE secundario (170h), que
        ; habla ATA como la CF configurada (lo mismo que tras pc_prepara).
        ; Así se prueba todo lo demás con el sistema de verdad: la INT 13h,
        ; el núcleo arrancando de ella, Hispa-486 entero, PCMCIA.COM.
        mov bp, ranuras
        mov byte [cs:info+I_NRAN], 1
        mov word [cs:bp+R_IO], 0x170
        mov word [cs:bp+R_PUERTO], 0x3E0
        mov byte [cs:bp+R_VCC], 50
        mov word [cs:ata_base], 0x170
        mov dx, 0x376
        mov al, 0x02
        out dx, al
        mov si, t_prueba_ide
        call log_s
        call ata_ident
        jc .ide_mal
        call pc_particion
        jc .ide_mal
        mov byte [cs:bp+R_ESTADO], RE_LISTA
        mov byte [cs:bp+R_FUNC], 4
        mov byte [cs:bp+R_ATA], 1
        mov word [cs:bp+R_VECES], 1
        mov [cs:ubp], bp
        mov byte [cs:info+I_UNIDAD], 0
        jmp .rf
.ide_mal:
        mov si, t_sintarjeta
        call log_s
        jmp fallo
%endif
        call pc_busca
        jnc .hay
        mov si, t_sinpcic
        call log_s
        jmp fallo
.hay:
        call pc_log_chip
        xor cx, cx
.r:
        cmp cl, [cs:info+I_NRAN]
        jae .rf
        imul bp, cx, R_TAM
        add bp, ranuras
        inc cx
        mov ax, PC_CSCINT | (0x08 << 8)
        call pc_wr
        call pc_prepara
        jc .r
        call pc_particion
        jc .nofat
        mov [cs:ubp], bp
        mov al, [cs:bp+R_NUM]
        mov [cs:info+I_UNIDAD], al
        jmp .rf
.nofat:
        call log_ranura
        mov si, t_nofat
        call log_s
        call log_nl
        call pc_apaga
        mov byte [cs:bp+R_ESTADO], RE_FALLO
        jmp .r
.rf:
        mov bp, [cs:ubp]
        test bp, bp
        jnz .tarjeta
        mov si, t_sintarjeta
        call log_s
        jmp fallo
.tarjeta:
        ; la geometría: la de la BPB de la partición (sbuf), si vale
        mov ax, [cs:sbuf+0x1A]      ; cabezas
        mov bx, [cs:sbuf+0x18]      ; sectores por pista
        test ax, ax
        jz .geo0
        cmp ax, 255
        ja .geo0
        test bx, bx
        jz .geo0
        cmp bx, 63
        jbe .geo
.geo0:
        mov ax, 255
        mov bx, 63
.geo:
        mov [cs:geo_h], ax
        mov [cs:geo_s], bx
        mul bx
        mov cx, ax                  ; sectores por cilindro
        mov eax, [cs:bp+R_SECT]
        xor edx, edx
        movzx ecx, cx
        div ecx
        cmp eax, 1024
        jbe .cil
        mov ax, 1024
.cil:
        test ax, ax                 ; (auditoría 02/12/2026) una tarjeta de
        jnz .cil1                   ; menos de un cilindro: 1 (con 0, AH=08h
        inc ax                      ; decía 1024)
.cil1:
        mov [cs:geo_c], ax
        ; el sector 0 de la tarjeta, en 0:7C00h
        mov ax, [cs:bp+R_IO]
        mov [cs:ata_base], ax
        xor ebx, ebx
        xor ax, ax
        mov es, ax
        mov di, 0x7C00
        mov cx, 1
        mov byte [cs:ata_dir], 0
        call ata_rw
        jc .noleo
        cmp word [es:0x7DFE], 0xAA55
        je .arranca
        mov si, t_noarranque
        call log_s
        jmp fallo
.noleo:
        mov si, t_noleer
        call log_s
        jmp fallo
.arranca:
        mov si, t_arranca
        call log_s
        movzx eax, word [cs:geo_c]
        call log_d
        mov al, '/'
        call log_c
        movzx eax, word [cs:geo_h]
        call log_d
        mov al, '/'
        call log_c
        movzx eax, word [cs:geo_s]
        call log_d
        mov si, t_arranca2
        call log_s
        ; Esc: arrancar del disquete
        mov cx, 20
.esc:
        mov ah, 1
        int 0x16
        jz .nada
        xor ah, ah
        int 0x16
        cmp al, 27
        je .escape
.nada:
        mov ax, 100
        call espera_ms
        loop .esc
        ; ---- quedarse arriba ----
        mov byte [cs:eco], 0
        xor ax, ax
        mov es, ax
        mov ax, [es:0x413]
        sub ax, (res_fin - inicio + 1023) / 1024
        mov [es:0x413], ax
        shl ax, 6
        mov [cs:nuevo], ax
        cli
        mov eax, [es:0x13*4]
        mov [cs:old13], eax
        push es
        mov es, [cs:nuevo]
        xor si, si
        xor di, di
        mov cx, res_fin
        rep movsb
        pop es
        mov word [es:0x13*4], int13
        mov ax, [cs:nuevo]
        mov [es:0x13*4+2], ax
%ifndef PRUEBA_IDE
        inc byte [es:0x475]         ; un disco duro más
%else
        ; (la BIOS de QEMU ya cuenta el disco secundario: el número no cambia)
%endif
        ; y a arrancar la tarjeta, como la BIOS: DL = 80h, 0:7C00h
        xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        sti
        mov dl, 0x80
        jmp 0:0x7C00
.escape:
        mov si, t_escape
        call log_s
        jmp fallo.disquete

; ---- no se puede: el disquete ----
fallo:
        mov si, t_fallo
        call log_s
        ; hasta 15 s o una tecla
        mov cx, 150
.t:
        mov ah, 1
        int 0x16
        jz .n
        xor ah, ah
        int 0x16
        jmp .disquete
.n:
        mov ax, 100
        call espera_ms
        loop .t
.disquete:
        mov byte [cs:eco], 0
        ; las ranuras, apagadas (HSPPCM empezará de cero)
        xor cx, cx
.ap:
        cmp cl, [cs:info+I_NRAN]
        jae .bs
        imul bp, cx, R_TAM
        add bp, ranuras
        call pc_apaga
        inc cx
        jmp .ap
.bs:
        mov si, msg_disquete
        call pon
        ; el sector de arranque de siempre (el que carga KERNEL.SYS) con la
        ; BPB de este disquete, en 0:7C00h
        xor ax, ax
        mov es, ax
        mov di, 0x7C00
        mov si, sector_dos
        mov cx, 512
        rep movsb
        push ds
        mov ax, 0x8000
        mov ds, ax
        mov si, 3
        mov di, 0x7C03
        mov cx, 59
        rep movsb
        pop ds
        mov dl, [cs:arr_dl]
        xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        jmp 0:0x7C00

; CS:SI -> pantalla (BIOS)
pon:
        push ax
        push bx
.l:
        mov al, [cs:si]
        test al, al
        jz .d
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        inc si
        jmp .l
.d:
        pop bx
        pop ax
        ret

arr_dl      db 0
nuevo       dw 0
msg_hola    db 13, 10, "Hispa-DOS: arranque desde la tarjeta PCMCIA (CompactFlash)", 13, 10, 0
msg_disquete db "Arrancando Hispa-DOS desde el disquete...", 13, 10, 0
t_sinpcic   db "PCMCIA: no hay controlador PCMCIA (82365 o compatible) en 3E0h ni en 3E2h.", 13, 10, 0
t_sintarjeta db "No hay ninguna tarjeta de disco preparada.", 13, 10, 0
t_nofat     db "la tarjeta no tiene ninguna partición FAT.", 0
t_noleer    db "No se puede leer el primer sector de la tarjeta.", 13, 10, 0
t_noarranque db "La tarjeta no tiene sector de arranque: grabe en ella la imagen de Hispa-486.", 13, 10, 0
t_arranca   db "Arrancando Hispa-DOS desde la tarjeta (disco 80h, C/H/S ", 0
t_arranca2  db ")...", 13, 10, "(Esc: arrancar desde el disquete)", 13, 10, 0
t_escape    db "Esc: no se arranca desde la tarjeta.", 13, 10, 0
t_fallo     db 13, 10, "No se puede arrancar desde la tarjeta. Pulse una tecla (o espere 15 s)", 13, 10
            db "para arrancar Hispa-DOS desde el disquete: dejará el informe en A:\PCMCIA.TXT.", 13, 10, 0
%ifdef PRUEBA_IDE
t_prueba_ide db "[PRUEBA] la tarjeta es el disco IDE secundario (170h).", 13, 10, 0
%endif
; los puentes CardBus: buscarlos y prepararlos (no se queda)
%include "pcic_cbini.inc"
sector_dos:
        incbin "boot.bin"
