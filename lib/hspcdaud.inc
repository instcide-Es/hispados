; =============================================================================
;  hspcdaud.inc - [CD-MÚSICA] HSPCD: los CD de música y la interfaz de MSCDEX
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Hecho a partir de la documentación pública: la especificación MMC de los
;  lectores (READ TOC, READ SUB-CHANNEL, PLAY AUDIO MSF, PAUSE/RESUME, STOP
;  PLAY/SCAN, READ CD, MODE SENSE/SELECT), la de las «Microsoft MS-DOS CD-ROM
;  Extensions» (las órdenes de los controladores de CD y sus bloques de IOCTL)
;  y la lista de interrupciones de Ralf Brown (INT 2Fh, AH = 15h). Ni una
;  línea de MSCDEX.
;
;  Lo que da:
;  1. Las órdenes de los controladores de CD de MS-DOS (las mismas que manda
;     MSCDEX al suyo), en la rutina de interrupción de HSPCD:
;       3   IOCTL de entrada: 0 la cabecera, 1 dónde está la cabeza, 4 los
;           canales de sonido, 5 los octetos del lector (aquí, su modelo),
;           6 el estado, 7 lo que mide un sector, 8 lo que mide el disco,
;           9 ¿cambiado?, 10 el disco (pistas y final), 11 una pista,
;           12 el canal Q (dónde va lo que suena), 15 el estado del sonido
;       12  IOCTL de salida: 0 expulsar, 1 cerrojo, 2 reiniciar, 3 los
;           canales de sonido (el volumen), 5 cerrar la bandeja
;       128 READ LONG (cocido: 2048 por sector; crudo: 2352, el sonido de un
;           CD de música tal cual: la EXTRACCIÓN DIGITAL, por READ CD)
;       130 READ LONG PREFETCH y 131 SEEK (no hacen nada)
;       132 PLAY AUDIO: el lector toca él, por su salida analógica
;       133 STOP AUDIO: la primera vez, pausa; la segunda, parar
;       136 RESUME AUDIO
;     Mientras el lector toca, todas las respuestas llevan el bit de
;     «ocupado» (bit 9 del estado), como pide la especificación.
;  2. La interfaz de MSCDEX (INT 2Fh, AH = 15h) para los programas de la
;     época (reproductores de CD, juegos, instaladores), con las letras que
;     el núcleo ha dado a las unidades de HSPCD (INT 21h AX=3369h, AL = 3):
;       1500h  BX = cuántos CD, CX = el primero (0 = A:)
;       1501h  ES:BX <- por cada uno: subunidad y cabecera del controlador
;       1508h  leer sectores (de 2048): CX unidad, ES:BX adónde, SI:DI el
;              primero, DX cuántos
;       150Bh  CX unidad -> AX <> 0 si es un CD; BX = ADADh
;       150Ch  BX = versión (2.23)
;       150Dh  ES:BX <- las letras (0 = A:)
;       1510h  CX unidad, ES:BX una petición de controlador: se le hace
;     Lo demás de AH = 15h, y las unidades que no son suyas, al anterior.
;
;  Las direcciones: HSG (sector lógico: el de LBA) o Red Book (un dword con
;  el cuadro en el octeto bajo, luego el segundo y el minuto; con los 150
;  cuadros de los dos segundos del principio). Las pistas y el índice del
;  canal Q, en BCD (como los da el canal Q del disco); los tiempos, en
;  binario.
; =============================================================================

; ---- la orden ATAPI genérica ----
x_unit      db 0
x_out       db 0                    ; 1: los datos van al lector (MODE SELECT)
x_nosense   db 0
x_impar_sv  db 0                    ; (la DMA a una dirección impar: el octeto de delante)
x_len       dd 0                    ; octetos de datos (0: sin datos)
x_dst       dd 0                    ; adónde (o de dónde): desplazamiento, segmento
x_rem       dd 0
x_pktsv     times 12 db 0
x_sv        times 10 db 0
xr_n        db 0
xr_w        db 0

; pkt_nuevo: pkt a ceros con la orden AL
pkt_nuevo:
        push cx
        push di
        push es
        push cs
        pop es
        push ax
        mov di, pkt
        xor ax, ax
        mov cx, 6
        cld
        rep stosw
        pop ax
        mov [cs:pkt], al
        pop es
        pop di
        pop cx
        ret

; xcmd: la orden de pkt a la unidad x_unit; los datos, x_len octetos en
; x_dst (hacia el lector si x_out). CF si falla (y entonces, en «sense», lo
; que dice REQUEST SENSE). Conserva todos los registros.
xcmd:
        push es
        push di
        push si
        push bx
        push cx
        push dx
        push eax
        push ecx
        movzx bx, byte [cs:x_unit]
        cmp bl, [cs:ncd]
        jae .no
        cmp byte [cs:cd_type+bx], 1
        jne .ide
        ; AHCI: los datos van directos por DMA a x_dst (dirección física)
        call ahci_vigila
        mov ax, [cs:x_dst+2]
        movzx eax, ax
        shl eax, 4
        movzx edx, word [cs:x_dst]
        add eax, edx
        ; la DMA de AHCI solo va a direcciones pares (el bit 0 de la dirección
        ; de la PRD no existe: los datos caían un octeto antes, encima de lo
        ; de delante; en el ASUS, el canal Q imposible y el cuelgue): a una
        ; dirección impar, un octeto antes y luego se suben
        test al, 1
        jnz .impar
        mov [cs:ac_dphys], eax
        mov al, [cs:x_out]
        mov [cs:ac_wr], al
        mov ecx, [cs:x_len]
        mov al, 0xA0
        call ahci_cmd
.ahci_fin:
        mov dword [cs:ac_dphys], 0
        mov byte [cs:ac_wr], 0
        jmp .fin
.impar:
        dec eax
        mov [cs:ac_dphys], eax
        les di, [cs:x_dst]          ; (normalizado: DI de 1 a 15 + lo que quepa)
        dec di
        mov al, [es:di]             ; lo que hay delante, para dejarlo igual
        mov [cs:x_impar_sv], al
        cmp byte [cs:x_out], 0
        je .imp_lee
        ; (hacia el lector: los datos, un octeto abajo antes de mandarlos)
        push ds
        push es
        pop ds
        mov si, di
        inc si
        mov ecx, [cs:x_len]
        cld
        rep movsb
        pop ds
        mov byte [cs:ac_wr], 1
        mov ecx, [cs:x_len]
        mov al, 0xA0
        call ahci_cmd
        pushf
        les di, [cs:x_dst]          ; (y otra vez a su sitio)
        mov ecx, [cs:x_len]
        jmp .imp_sube
.imp_lee:
        mov byte [cs:ac_wr], 0
        mov ecx, [cs:x_len]
        mov al, 0xA0
        call ahci_cmd
        pushf
        les di, [cs:x_dst]
        mov ecx, [cs:x_len]
.imp_sube:
        ; un octeto arriba, del final al principio
        push ds
        push es
        pop ds
        add di, cx
        dec di
        mov si, di
        dec si
        std
        rep movsb
        cld
        pop ds
        les di, [cs:x_dst]
        mov al, [cs:x_impar_sv]
        mov [es:di-1], al
        popf
        jmp .ahci_fin
.no:
        stc
        jmp .fin
.ide:
        call x_ide
.fin:
        jnc .ok
        cmp byte [cs:x_nosense], 0
        jne .bad
        call x_sense
.bad:
        stc
.ok:
        pop ecx
        pop eax
        pop dx
        pop cx
        pop bx
        pop si
        pop di
        pop es
        ret

; REQUEST SENSE de la unidad x_unit a «sense» (sin tocar la orden de pkt ni
; los datos que se iban a pedir)
x_sense:
        push si
        push di
        push cx
        push es
        push ds
        push cs
        pop ds
        push cs
        pop es
        cld
        mov si, pkt
        mov di, x_pktsv
        mov cx, 12
        rep movsb
        mov si, x_len
        mov di, x_sv
        mov cx, 8
        rep movsb
        mov al, [x_out]
        mov [x_sv+8], al
        mov di, sense
        mov cx, 18
        xor al, al
        rep stosb
        mov al, 0x03
        call pkt_nuevo
        mov byte [pkt+4], 18
        mov dword [x_len], 18
        mov word [x_dst], sense
        mov [x_dst+2], cs
        mov byte [x_out], 0
        mov byte [x_nosense], 1
        call xcmd
        mov byte [x_nosense], 0
        mov si, x_pktsv
        mov di, pkt
        mov cx, 12
        rep movsb
        mov si, x_sv
        mov di, x_len
        mov cx, 8
        rep movsb
        mov al, [x_sv+8]
        mov [x_out], al
        pop ds
        pop es
        pop cx
        pop di
        pop si
        call sense_cambio
        ret

; Lo que ha contestado el lector («sense») ¿es «atención» (06: disco
; cambiado, o el lector reiniciado) o «no preparado» (02: sin disco, la
; bandeja abierta, el disco cogiendo velocidad)? Entonces la tabla guardada
; ya no vale: no se espera a que caduque por el reloj (que además solo
; cuenta 16 bits: a la hora justa de leerla, la del disco de antes se daba
; por reciente). No cambia registros ni banderas.
sense_cambio:
        pushf
        push ax
        mov al, [cs:sense+2]
        and al, 0x0F
        cmp al, 6
        je .fuera
        cmp al, 2
        jne .r
.fuera:
        mov byte [cs:toc_unit], 0xFF
.r:
        pop ax
        popf
        ret

; xcmd con los reintentos de un lector de verdad: tras un cambio de disco
; («atención», 06) otra vez; si el disco se está poniendo a girar (02/04),
; esperar hasta 10 s
xcmd_r:
        mov byte [cs:xr_n], 4
        mov byte [cs:xr_w], 20
.t:
        call xcmd
        jnc .r
        push ax
        mov al, [cs:sense+2]
        and al, 0x0F
        cmp al, 6
        jne .nua
        pop ax
        dec byte [cs:xr_n]
        jnz .t
        stc
        ret
.nua:
        cmp al, 2
        jne .f
        cmp byte [cs:sense+12], 4
        jne .f
        dec byte [cs:xr_w]
        jz .f
        push cx
        mov cx, 9
        call wait_begin
.w:
        call wait_tick
        jnc .w
        pop cx
        pop ax
        jmp .t
.f:
        pop ax
        stc
.r:
        ret

; la orden de pkt por el canal IDE (PIO), BX = unidad
x_ide:
        mov al, [cs:cd_sel+bx]
        shl bx, 1
        mov dx, [cs:cd_port+bx]
        mov [cs:port], dx
        add dx, 6
        out dx, al
        call delay400
        call wait_idle
        jc .r
        mov dx, [cs:port]
        inc dx
        xor al, al
        out dx, al                  ; PIO
        mov eax, [cs:x_len]
        cmp eax, 0x8000
        jbe .l1
        mov eax, 0x8000
.l1:
        test ax, ax
        jnz .l2
        mov ax, 0x8000
.l2:
        add dx, 3
        out dx, al                  ; lo más por cada DRQ
        inc dx
        mov al, ah
        out dx, al
        add dx, 2
        mov al, 0xA0                ; PACKET
        out dx, al
        call delay400
        call wait_drq
        jc .r
        mov dx, [cs:port]
        mov si, pkt
        mov cx, 6
.p:
        mov ax, [cs:si]
        out dx, ax
        add si, 2
        loop .p
        mov eax, [cs:x_len]
        mov [cs:x_rem], eax
        les di, [cs:x_dst]
.ph:
        call delay400
        mov dx, [cs:port]
        add dx, 7
        mov cx, W_TICKS
        call wait_begin
.wb:
        in al, dx
        test al, 0x80
        jz .nb
        call wait_tick
        jnc .wb
        stc
        jmp .r
.nb:
        test al, 1
        jnz .e
        test al, 8
        jz .fin                     ; sin DRQ: ha acabado
        ; los octetos de este DRQ
        mov dx, [cs:port]
        add dx, 4
        in al, dx
        mov cl, al
        inc dx
        in al, dx
        mov ch, al
        inc cx
        shr cx, 1                   ; palabras
        jnz .hay
        mov cx, 1
.hay:
        ; ES:DI normalizado
        mov ax, di
        shr ax, 4
        mov si, es
        add si, ax
        mov es, si
        and di, 15
        ; las que caben en lo que queda
        mov eax, [cs:x_rem]
        shr eax, 1
        movzx esi, cx
        cmp esi, eax
        jbe .cabe
        mov esi, eax
.cabe:
        sub cx, si                  ; las que sobran (se leen y se tiran)
        push cx
        mov cx, si
        shl esi, 1
        sub [cs:x_rem], esi
        mov dx, [cs:port]
        cld
        cmp byte [cs:x_out], 0
        jne .sal
        rep insw
        jmp .resto
.sal:
        push ds
        push es
        pop ds
        mov si, di
        rep outsw
        mov di, si
        pop ds
.resto:
        pop cx
        test cx, cx
        jz .ph
.tira:
        cmp byte [cs:x_out], 0
        jne .cero
        in ax, dx
        loop .tira
        jmp .ph
.cero:
        xor ax, ax
        out dx, ax
        loop .cero
        jmp .ph
.fin:
        clc
        ret
.e:
        stc
.r:
        ret

; [HISPABIOS] con el firmware UEFI llevando la controladora, este (u otro
; arranque del firmware) puede haber reiniciado la controladora: si el puerto
; del lector ya no tiene nuestras tablas, se le vuelven a poner (BX = unidad)
ahci_vigila:
        cmp byte [cs:hb_uefi], 0
        je .r
        push eax
        push esi
        push fs
        call unreal
        jc .x
        call a20_open
        push bx
        shl bx, 2
        mov esi, [cs:cd_pbase+bx]
        pop bx
        push bx
        shl bx, 1
        mov ax, [cs:cd_mem+bx]
        pop bx
        call phys
        cmp [fs:esi+0x00], eax          ; CLB
        jne .re
        test dword [fs:esi+0x18], 1     ; ST
        jnz .ok
.re:
        ; parar, poner las tablas y arrancar
        and dword [fs:esi+0x18], ~0x11
        push ecx
        mov ecx, 0x400000
.st:
        test dword [fs:esi+0x18], 0xC000
        jz .sp
        dec ecx
        jnz .st
.sp:
        pop ecx
        mov [fs:esi+0x00], eax
        mov dword [fs:esi+0x04], 0
        add eax, 0x100
        mov [fs:esi+0x08], eax
        mov dword [fs:esi+0x0C], 0
        mov dword [fs:esi+0x14], 0
        mov dword [fs:esi+0x30], 0xFFFFFFFF
        mov dword [fs:esi+0x10], 0xFFFFFFFF
        or dword [fs:esi+0x18], 0x10
        or dword [fs:esi+0x18], 0x01
        inc byte [cs:hb_rehecho]
.ok:
        call a20_restore
.x:
        pop fs
        pop esi
        pop eax
.r:
        ret
hb_uefi     db 0                    ; arrancado con HispaBIOS (UEFI)
hb_rehecho  db 0

; ---- direcciones ----
; EAX = LBA -> EAX = Red Book (cuadro | segundo << 8 | minuto << 16)
lba_rb:
        push edx
        push ecx
        add eax, 150
        xor edx, edx
        mov ecx, 75
        div ecx                     ; EAX = segundos, EDX = cuadro
        push edx
        xor edx, edx
        mov ecx, 60
        div ecx                     ; EAX = minutos, EDX = segundos
        shl eax, 16
        shl edx, 8
        or eax, edx
        pop edx
        or eax, edx
        pop ecx
        pop edx
        ret
; EAX = Red Book -> EAX = LBA
rb_lba:
        push ebx
        push ecx
        movzx ebx, al               ; cuadro
        movzx ecx, ah               ; segundo
        shr eax, 16
        movzx eax, al               ; minuto
        imul eax, eax, 4500
        imul ecx, ecx, 75
        add eax, ecx
        add eax, ebx
        sub eax, 150
        pop ecx
        pop ebx
        ret
; AL = modo (0 HSG, 1 Red Book), EDX = dirección -> EAX = LBA
dir_lba:
        cmp al, 1
        mov eax, edx
        jne .r
        call rb_lba
.r:
        ret
; AL = modo, EAX = LBA -> EAX en ese modo
lba_dir:
        cmp al, 1
        jne .r
        call lba_rb
.r:
        ret
; EAX = LBA -> pkt[3..5] (M, S, F) en el sitio SI del paquete
lba_msf_pkt:
        push eax
        call lba_rb
        mov [cs:si+2], al           ; cuadro
        mov [cs:si+1], ah           ; segundo
        shr eax, 16
        mov [cs:si], al             ; minuto
        pop eax
        ret
; AL binario -> AL en BCD
a_bcd:
        push cx
        aam                         ; AH = decenas, AL = unidades
        mov cl, ah
        shl cl, 4
        or al, cl
        pop cx
        ret

; ---- la tabla de las pistas (de una unidad, la última que se ha leído) ----
toc_unit    db 0xFF
toc_first   db 0
toc_last    db 0
toc_tick    dw 0
toc_tbl     times 100*4 db 0        ; por pista (1..99): control, M, S, F; la 0: el final

; la tabla de x_unit al día (como mucho, dos segundos de vieja). CF si no se puede
toc_lee:
        push ax
        push bx
        push cx
        push si
        push es
        xor ax, ax
        mov es, ax
        mov ax, [es:0x46C]
        mov bl, [cs:x_unit]
        cmp bl, [cs:toc_unit]
        jne .lee
        mov cx, ax
        sub cx, [cs:toc_tick]
        cmp cx, 36
        jb .ok
.lee:
        mov [cs:toc_tick], ax
        mov byte [cs:toc_unit], 0xFF
        mov byte [cs:buf_unit], 0xFF ; (cdbuf deja de ser la caché)
        mov al, 0x43
        call pkt_nuevo
        mov byte [cs:pkt+1], 0x02   ; en MSF
        mov byte [cs:pkt+6], 1      ; desde la pista 1
        mov word [cs:pkt+7], 0x2403 ; 804 octetos (al revés: 03 24)
        mov dword [cs:x_len], 804
        mov word [cs:x_dst], cdbuf
        mov [cs:x_dst+2], cs
        mov byte [cs:x_out], 0
        call xcmd_r
        jc .r
        ; la tabla: las entradas desde cdbuf+4, de 8 en 8
        push di
        push cs
        pop es
        mov di, toc_tbl
        mov cx, 200
        xor ax, ax
        cld
        rep stosw
        pop di
        mov al, [cs:cdbuf+2]
        mov [cs:toc_first], al
        mov al, [cs:cdbuf+3]
        mov [cs:toc_last], al
        mov cx, [cs:cdbuf]
        xchg cl, ch
        add cx, 2
        cmp cx, 804
        jbe .n
        mov cx, 804
.n:
        mov si, cdbuf + 4
.e:
        lea ax, [si+8]
        sub ax, cdbuf
        cmp ax, cx
        ja .hecha
        movzx bx, byte [cs:si+2]    ; la pista
        cmp bl, 0xAA
        jne .np
        xor bx, bx                  ; el final, en la 0
.np:
        cmp bx, 99
        ja .sig
        shl bx, 2
        mov al, [cs:si+1]           ; ADR (alto) y control (bajo)
        rol al, 4                   ; MSCDEX: el control en el alto
        mov [cs:toc_tbl+bx], al
        mov al, [cs:si+5]
        mov [cs:toc_tbl+bx+1], al
        mov al, [cs:si+6]
        mov [cs:toc_tbl+bx+2], al
        mov al, [cs:si+7]
        mov [cs:toc_tbl+bx+3], al
.sig:
        add si, 8
        jmp .e
.hecha:
        mov al, [cs:x_unit]
        mov [cs:toc_unit], al
.ok:
        clc
.r:
        pop es
        pop si
        pop cx
        pop bx
        pop ax
        ret

; BL = pista (0: el final) -> EAX = Red Book (y CF si no está)
toc_rb:
        push bx
        movzx bx, bl
        cmp bx, 99
        ja .no
        shl bx, 2
        xor eax, eax
        mov al, [cs:toc_tbl+bx+1]   ; M
        shl eax, 16
        mov ah, [cs:toc_tbl+bx+2]   ; S
        mov al, [cs:toc_tbl+bx+3]   ; F
        test eax, eax
        jz .no
        pop bx
        clc
        ret
.no:
        pop bx
        stc
        ret

; ---- el canal Q (READ SUB-CHANNEL, la posición actual, en MSF) ----
            align 4                 ; (la DMA de AHCI: direcciones pares)
aq          times 16 db 0
a_subq:
        push di
        mov di, aq
        call a_subq_en
        pop di
        ret
a_subq_en:
        mov al, 0x42
        call pkt_nuevo
        mov byte [cs:pkt+1], 0x02
        mov byte [cs:pkt+2], 0x40   ; con el canal Q
        mov byte [cs:pkt+3], 0x01   ; la posición actual
        mov byte [cs:pkt+8], 16
        mov dword [cs:x_len], 16
        mov [cs:x_dst], di
        mov [cs:x_dst+2], cs
        mov byte [cs:x_out], 0
        mov dword [cs:di], 0
        call xcmd_r
        ret

; ---- el estado de lo que toca el lector ----
a_unit      db 0xFF                 ; la unidad que toca (o ha tocado)
a_play      db 0                    ; 1: se le ha dicho que toque
a_paused    db 0
a_resume    dd 0                    ; (LBA) por dónde seguir
a_end       dd 0                    ; (LBA) hasta dónde
a_vol       db 0, 0xFF, 1, 0xFF, 2, 0, 3, 0   ; los canales: entrada y volumen de cada salida

; ¿sigue tocando? -> CF = 0 sí (y el bit de ocupado)
a_ocupado:
        cmp byte [cs:a_play], 0
        je .no
        mov al, [cs:x_unit]
        cmp al, [cs:a_unit]
        jne .no
        call a_subq
        jc .no
        cmp byte [cs:aq+1], 0x11
        je .si
        mov byte [cs:a_play], 0     ; ha acabado (o se ha parado solo)
.no:
        stc
        ret
.si:
        clc
        ret

; ---- la entrada de las órdenes (DS:BX = la petición) ----
; las de sonido: comprobar la unidad; si no es buena, el error 1
aud_unidad:
        mov al, [bx+1]
        cmp al, [cs:ncd]
        jae .mal
        mov [cs:x_unit], al
        clc
        ret
.mal:
        stc
        ret

aud_err_unidad:
        mov word [bx+3], 0x8101
        jmp interrupt.out
aud_err_orden:
        mov word [bx+3], 0x8103
        jmp interrupt.out
; AL = error -> estado 8100h + AL (y ocupado si toca)
aud_err:
        mov ah, 0x81
        mov [bx+3], ax
        jmp interrupt.out
; el error de la última orden: «no preparado» (sin disco) o el que se diga en AL
aud_err_sense:
        push ax
        mov al, [cs:sense+2]
        and al, 0x0F
        cmp al, 2
        pop ax
        jne aud_err
        mov al, 2
        jmp aud_err
aud_ok:
        mov word [bx+3], 0x0100
        call a_ocupado
        jc .r
        or word [bx+3], 0x0200      ; ocupado: el lector está tocando
.r:
        jmp interrupt.out

; ---------------------------------------------------------- 3: IOCTL de entrada
aud_ioin:
        call aud_unidad
        jc aud_err_unidad
        les di, [bx+0x0E]
        mov al, [es:di]
        cmp al, 0
        je .c0
        cmp al, 1
        je .c1
        cmp al, 4
        je .c4
        cmp al, 5
        je .c5
        cmp al, 6
        je .c6
        cmp al, 7
        je .c7
        cmp al, 8
        je .c8
        cmp al, 9
        je .c9
        cmp al, 10
        je .c10
        cmp al, 11
        je .c11
        cmp al, 12
        je .c12
        cmp al, 15
        je .c15
        jmp aud_err_orden
.c0:
        mov word [es:di+1], 0
        mov [es:di+3], cs
        jmp aud_ok
.c1:
        call a_subq
        mov al, 0x0C
        jc aud_err_sense
        call aq_abs
        mov al, [es:di+1]
        call lba_dir
        mov [es:di+2], eax
        jmp aud_ok
.c4:
        call a_canales_lee
        push si
        mov si, a_vol
        mov cx, 8
.c4l:
        mov al, [cs:si]
        mov [es:di+1], al
        inc si
        inc di
        loop .c4l
        pop si
        jmp aud_ok
.c5:
        ; los octetos del lector: su modelo (IDENTIFY PACKET, 40 letras)
        push si
        movzx si, byte [cs:x_unit]
        imul si, si, 40
        add si, cd_modelo
        mov byte [es:di+1], 40
        mov cx, 40
.c5l:
        mov al, [cs:si]
        mov [es:di+2], al
        inc si
        inc di
        loop .c5l
        pop si
        jmp aud_ok
.c6:
        ; el estado: lee y toca sonido, crudo y cocido, HSG y Red Book, canales
        mov dword [es:di+1], 0x00000316
        mov al, 0x00
        call pkt_nuevo
        mov dword [cs:x_len], 0
        call xcmd_r
        jnc aud_ok
        mov al, [cs:sense+2]
        and al, 0x0F
        cmp al, 2
        jne aud_ok
        or word [es:di+2], 0x0008   ; bit 11: no hay disco
        jmp aud_ok
.c7:
        mov word [es:di+2], 2048
        cmp byte [es:di+1], 1
        jne aud_ok
        mov word [es:di+2], 2352
        jmp aud_ok
.c8:
        call toc_lee
        mov al, 2
        jc aud_err_sense
        push bx
        xor bl, bl
        call toc_rb
        pop bx
        jc .sin_final
        call rb_lba
        mov [es:di+1], eax
        jmp aud_ok
.c9:
        call media
        mov [es:di+1], al
        jmp aud_ok
.c10:
        call toc_lee
        mov al, 2
        jc aud_err_sense
        mov al, [cs:toc_first]
        mov [es:di+1], al
        mov al, [cs:toc_last]
        mov [es:di+2], al
        push bx
        xor bl, bl
        call toc_rb
        pop bx
        jc .sin_final
        mov [es:di+3], eax
        jmp aud_ok
.sin_final:
        mov al, 2
        jmp aud_err
.c11:
        call toc_lee
        mov al, 2
        jc aud_err_sense
        push bx
        mov bl, [es:di+1]
        test bl, bl
        jz .c11m
        call toc_rb
        jc .c11m
        mov [es:di+2], eax
        movzx bx, bl
        shl bx, 2
        mov al, [cs:toc_tbl+bx]
        mov [es:di+6], al
        pop bx
        jmp aud_ok
.c11m:
        pop bx
        mov al, 0x08                ; no está esa pista
        jmp aud_err
.c12:
        call a_subq
        mov al, 0x0C
        jc aud_err_sense
        mov al, [cs:aq+5]
        rol al, 4                   ; control en el alto, ADR en el bajo
        mov [es:di+1], al
        mov al, [cs:aq+6]
        call a_bcd
        mov [es:di+2], al
        mov al, [cs:aq+7]
        call a_bcd
        mov [es:di+3], al
        mov al, [cs:aq+13]          ; lo que lleva de la pista
        mov [es:di+4], al
        mov al, [cs:aq+14]
        mov [es:di+5], al
        mov al, [cs:aq+15]
        mov [es:di+6], al
        mov byte [es:di+7], 0
        mov al, [cs:aq+9]           ; lo que lleva del disco
        mov [es:di+8], al
        mov al, [cs:aq+10]
        mov [es:di+9], al
        mov al, [cs:aq+11]
        mov [es:di+10], al
        jmp aud_ok
.c15:
        mov al, [cs:x_unit]
        cmp al, [cs:a_unit]
        jne .c15n
        movzx ax, byte [cs:a_paused]
        mov [es:di+1], ax
        mov eax, [cs:a_resume]
        call lba_rb
        mov [es:di+3], eax
        mov eax, [cs:a_end]
        call lba_rb
        mov [es:di+7], eax
        jmp aud_ok
.c15n:
        mov word [es:di+1], 0
        mov dword [es:di+3], 0
        mov dword [es:di+7], 0
        jmp aud_ok

; la posición absoluta del canal Q (aq+8: 0, M, S, F) -> EAX = LBA
aq_abs:
        mov al, [cs:aq+9]
        movzx eax, al
        imul eax, eax, 4500
        push ecx
        movzx ecx, byte [cs:aq+10]
        imul ecx, ecx, 75
        add eax, ecx
        movzx ecx, byte [cs:aq+11]
        add eax, ecx
        pop ecx
        sub eax, 150
        jns .r
        xor eax, eax
.r:
        ret

; ---- los canales de sonido (MODE SENSE/SELECT, la página 0Eh) ----
            align 4
am_buf      times 24 db 0
; a_vol <- lo que dice el lector (si contesta)
a_canales_lee:
        call a_modo_lee
        jc .r
        push si
        push di
        push es
        push cs
        pop es
        mov si, am_buf + 8 + 8
        mov di, a_vol
        mov cx, 8
.l:
        mov al, [cs:si]
        mov [cs:di], al
        inc si
        inc di
        loop .l
        pop es
        pop di
        pop si
.r:
        ret
a_modo_lee:
        mov al, 0x5A                ; MODE SENSE (10)
        call pkt_nuevo
        mov byte [cs:pkt+2], 0x0E
        mov byte [cs:pkt+8], 24
        mov dword [cs:x_len], 24
        mov word [cs:x_dst], am_buf
        mov [cs:x_dst+2], cs
        mov byte [cs:x_out], 0
        call xcmd_r
        jc .r
        mov al, [cs:am_buf+8]
        and al, 0x3F
        cmp al, 0x0E
        je .r
        stc
.r:
        ret

; ---------------------------------------------------------- 12: IOCTL de salida
aud_ioout:
        call aud_unidad
        jc aud_err_unidad
        les di, [bx+0x0E]
        mov al, [es:di]
        cmp al, 0
        je .eject
        cmp al, 1
        je .lock
        cmp al, 2
        je aud_ok
        cmp al, 3
        je .chan
        cmp al, 5
        je .close
        jmp aud_err_orden
.eject:
        mov al, 0x1B
        call pkt_nuevo
        mov byte [cs:pkt+4], 2
.ss:
        mov dword [cs:x_len], 0
        call xcmd_r
        mov al, 0x0C
        jc aud_err_sense
        mov byte [cs:toc_unit], 0xFF
        jmp aud_ok
.close:
        mov al, 0x1B
        call pkt_nuevo
        mov byte [cs:pkt+4], 3
        jmp .ss
.lock:
        mov al, 0x1E
        call pkt_nuevo
        mov al, [es:di+1]
        and al, 1
        mov [cs:pkt+4], al
        mov dword [cs:x_len], 0
        call xcmd_r
        jmp aud_ok
.chan:
        ; los 8 octetos del programa, a a_vol y a la página 0Eh del lector
        push si
        push di
        xor si, si
.cl:
        mov al, [es:di+1]
        mov [cs:a_vol+si], al
        inc di
        inc si
        cmp si, 8
        jb .cl
        pop di
        pop si
        call a_modo_lee
        jc aud_ok                   ; (si no la tiene, se queda en a_vol)
        push si
        xor si, si
.cp:
        mov al, [cs:a_vol+si]
        mov [cs:am_buf+16+si], al
        inc si
        cmp si, 8
        jb .cp
        pop si
        mov word [cs:am_buf], 0     ; (largo de los datos: 0 en MODE SELECT)
        and byte [cs:am_buf+8], 0x3F
        mov al, 0x55                ; MODE SELECT (10), PF
        call pkt_nuevo
        mov byte [cs:pkt+1], 0x10
        mov byte [cs:pkt+8], 24
        mov dword [cs:x_len], 24
        mov word [cs:x_dst], am_buf
        mov [cs:x_dst+2], cs
        mov byte [cs:x_out], 1
        call xcmd_r
        mov byte [cs:x_out], 0
        jmp aud_ok

; ---------------------------------------------------------- 128: READ LONG
rl_mode     db 0                    ; 0: READ CD con la clase CD-DA; 1: en crudo (clase cualquiera, todo el sector)
rl_n        dw 0
rl_lba      dd 0
rl_crudo    db 0
rl_datos    db 0                    ; la pista de rl_lba es de datos

; rl_datos <- 1 si, según la tabla, rl_lba cae en una pista de datos
rl_es_datos:
        push eax
        push bx
        push cx
        call toc_lee
        jc .r
        movzx cx, byte [cs:toc_last]
.l:
        cmp cl, [cs:toc_first]
        jb .r
        push bx
        mov bl, cl
        call toc_rb
        pop bx
        jc .sig
        call rb_lba
        cmp [cs:rl_lba], eax
        jb .sig
        ; es esta pista
        movzx bx, cl
        shl bx, 2
        test byte [cs:toc_tbl+bx], 0x40
        jz .r
        mov byte [cs:rl_datos], 1
        jmp .r
.sig:
        dec cl
        jnz .l
.r:
        pop cx
        pop bx
        pop eax
        ret
aud_rlong:
        call aud_unidad
        jc aud_err_unidad
        mov al, [bx+0x0D]
        mov edx, [bx+0x14]
        call dir_lba
        mov [cs:rl_lba], eax
        mov al, [bx+0x18]
        mov [cs:rl_crudo], al
        mov ax, [bx+0x12]
        mov [cs:rl_n], ax
        ; ¿es de datos la pista? entonces, en crudo de verdad (la clase
        ; cualquiera y todo el sector): hay lectores (y QEMU) que con la
        ; clase CD-DA dan de un sector de datos solo sus 2048 de dentro.
        ; (Antes de poner x_dst: toc_lee lo usa para leer la tabla.)
        mov byte [cs:rl_datos], 0
        cmp byte [cs:rl_crudo], 0
        je .dst
        call rl_es_datos
.dst:
        mov eax, [bx+0x0E]
        mov [cs:x_dst], eax
        mov byte [cs:x_out], 0
        mov byte [cs:buf_unit], 0xFF
.l:
        cmp word [cs:rl_n], 0
        je aud_ok
        ; adónde, normalizado
        mov ax, [cs:x_dst]
        mov dx, ax
        shr ax, 4
        add [cs:x_dst+2], ax
        and dx, 15
        mov [cs:x_dst], dx
        ; cuántos esta vez (que quepan en 64 K)
        mov cx, [cs:rl_n]
        mov dx, 27                  ; 27 x 2352 = 63.504
        cmp byte [cs:rl_crudo], 0
        jne .k
        mov dx, 31                  ; 31 x 2048
.k:
        cmp cx, dx
        jbe .k2
        mov cx, dx
.k2:
        cmp byte [cs:rl_crudo], 0
        jne .crudo
        ; cocido: READ(10)
        mov al, 0x28
        call pkt_nuevo
        mov eax, [cs:rl_lba]
        call bswap_eax
        mov [cs:pkt+2], eax
        mov [cs:pkt+8], cl
        movzx eax, cx
        shl eax, 11
        mov [cs:x_len], eax
        call xcmd_r
        mov al, 0x0B
        jc aud_err_sense
        jmp .avanza
.crudo:
        call rl_readcd
        jnc .avanza
        ; ¿no acepta la clase CD-DA? en crudo, otra vez
        cmp byte [cs:rl_mode], 0
        jne .mal
        mov al, [cs:sense+2]
        and al, 0x0F
        cmp al, 5
        jne .mal
        mov byte [cs:rl_mode], 1
        call rl_readcd
        jnc .avanza
.mal:
        mov al, 0x0B
        jmp aud_err_sense
.avanza:
        movzx eax, cx
        add [cs:rl_lba], eax
        sub [cs:rl_n], cx
        imul ax, cx, 2048
        cmp byte [cs:rl_crudo], 0
        je .av
        imul ax, cx, 2352
.av:
        add [cs:x_dst], ax
        jmp .l
; READ CD de CX sectores desde rl_lba a x_dst (CF si falla)
rl_readcd:
        mov al, 0xBE
        call pkt_nuevo
        mov eax, [cs:rl_lba]
        call bswap_eax
        mov [cs:pkt+2], eax
        mov [cs:pkt+8], cl
        cmp byte [cs:rl_datos], 0
        jne .cr
        cmp byte [cs:rl_mode], 0
        jne .cr
        mov byte [cs:pkt+1], 0x04   ; la clase esperada: CD-DA
        mov byte [cs:pkt+9], 0x10   ; lo de dentro (en uno de sonido, los 2352)
        jmp .ln
.cr:
        mov byte [cs:pkt+9], 0xF8   ; todo el sector
.ln:
        movzx eax, cx
        imul eax, eax, 2352
        mov [cs:x_len], eax
        call xcmd_r
        ret

; ---------------------------------------------------------- 132: PLAY AUDIO
aud_play:
        call aud_unidad
        jc aud_err_unidad
        mov al, [bx+0x0D]
        mov edx, [bx+0x0E]
        call dir_lba
        mov [cs:a_resume], eax
        add eax, [bx+0x12]
        mov [cs:a_end], eax
        cmp dword [bx+0x12], 0
        je .para                    ; (cero sectores: parar, como dice la especificación)
        call a_toca
        jc .mal
        mov al, [cs:x_unit]
        mov [cs:a_unit], al
        mov byte [cs:a_play], 1
        mov byte [cs:a_paused], 0
        jmp aud_ok
.mal:
        mov al, 0x0C
        jmp aud_err_sense
.para:
        call a_para
        jmp aud_ok
; PLAY AUDIO MSF de a_resume a a_end
a_toca:
        mov al, 0x47
        call pkt_nuevo
        push si
        mov si, pkt + 3
        mov eax, [cs:a_resume]
        call lba_msf_pkt
        mov si, pkt + 6
        mov eax, [cs:a_end]
        call lba_msf_pkt
        pop si
        mov dword [cs:x_len], 0
        call xcmd_r
        ret
a_para:
        mov al, 0x4E                ; STOP PLAY/SCAN
        call pkt_nuevo
        mov dword [cs:x_len], 0
        call xcmd_r
        jnc .r
        ; (los lectores viejos no la tienen: una pausa)
        mov al, 0x4B
        call pkt_nuevo
        mov dword [cs:x_len], 0
        call xcmd_r
.r:
        mov byte [cs:a_play], 0
        mov byte [cs:a_paused], 0
        ret

; ---------------------------------------------------------- 133: STOP AUDIO
aud_stop:
        call aud_unidad
        jc aud_err_unidad
        call a_ocupado
        jc .parar
        ; tocando: pausa (y se apunta por dónde va)
        call aq_abs
        mov [cs:a_resume], eax
        mov al, 0x4B
        call pkt_nuevo
        mov dword [cs:x_len], 0
        call xcmd_r
        mov byte [cs:a_play], 0
        mov byte [cs:a_paused], 1
        jmp aud_ok
.parar:
        call a_para
        mov dword [cs:a_resume], 0
        mov dword [cs:a_end], 0
        jmp aud_ok

; ---------------------------------------------------------- 136: RESUME AUDIO
aud_resume:
        call aud_unidad
        jc aud_err_unidad
        cmp byte [cs:a_paused], 0
        mov al, 0x0C
        je aud_err
        mov al, 0x4B
        call pkt_nuevo
        mov byte [cs:pkt+8], 1      ; seguir
        mov dword [cs:x_len], 0
        call xcmd_r
        jnc .bien
        ; (si el lector ya no lo tiene en pausa: desde donde se quedó)
        call a_toca
        mov al, 0x0C
        jc aud_err_sense
.bien:
        mov byte [cs:a_play], 1
        mov byte [cs:a_paused], 0
        jmp aud_ok

; =============================================================================
;  INT 2Fh, AH = 15h: la interfaz de MSCDEX
; =============================================================================
old2f       dd 0
cdl_n       db 0
cdl         db 0, 0, 0, 0           ; la letra (0 = A:) de cada unidad
first_drv   db 0                    ; la que dijo el núcleo al cargar

; cdl <- las letras de las unidades de HSPCD (INT 21h AX=3369h, AL = 3; si el
; DOS no la tiene: la primera que dijo al cargar y las siguientes)
cd_map:
        pushad
        push ds
        push es
        mov byte [cs:cdl_n], 0
        xor dl, dl
.l:
        push dx
        mov ax, 0x3369
        xor bx, bx
        int 0x21
        pop dx
        cmp bx, 'HD'
        jne .fb
        cmp al, 3
        jne .n
        test ah, 8                  ; (las de HSPCDX no son nuestras)
        jnz .n
        movzx si, byte [cs:cdl_n]
        mov al, [cs:ncd]
        cmp byte [cs:cdl_n], al
        jae .n
        mov [cs:cdl+si], dl
        inc byte [cs:cdl_n]
.n:
        inc dl
        cmp dl, 26
        jb .l
        jmp .r
.fb:
        mov al, [cs:first_drv]
        xor si, si
.f:
        mov [cs:cdl+si], al
        inc al
        inc si
        mov cx, si
        cmp cl, [cs:ncd]
        jb .f
        mov [cs:cdl_n], cl
.r:
        pop es
        pop ds
        popad
        ret

; CL = letra -> SI = unidad, CF si no es nuestra
cd_de_letra:
        call cd_map
        xor si, si
.l:
        mov ax, si
        cmp al, [cs:cdl_n]
        jae .no
        cmp cl, [cs:cdl+si]
        je .si
        inc si
        jmp .l
.no:
        stc
        ret
.si:
        clc
        ret

i2f_cd:
        cmp ah, 0x15
        je .mio
.sigue:
        jmp far [cs:old2f]
.mio:
        cmp al, 0x00
        je .f00
        cmp al, 0x01
        je .f01
        cmp al, 0x08
        je .f08
        cmp al, 0x0B
        je .f0b
        cmp al, 0x0C
        je .f0c
        cmp al, 0x0D
        je .f0d
        cmp al, 0x10
        je .f10
        jmp .sigue
.f00:
        ; con otro que también da la interfaz de MSCDEX (HSPCDX, con el driver
        ; del lector; antes o después), se suman: cada uno contesta por sus
        ; letras y pregunta al de abajo por las demás
        call cd_map
        cmp byte [cs:cdl_n], 0
        je .sigue
        call abajo_n                ; BX, CX: los de abajo
        test bx, bx
        jz .f00s
        cmp cl, [cs:cdl]
        jbe .f00m
.f00s:
        movzx cx, byte [cs:cdl]
.f00m:
        add bl, [cs:cdl_n]
        iret
.f0c:
        mov bx, 0x0217              ; 2.23
        iret
.f0b:
        push si
        push ax
        call cd_de_letra
        pop ax
        pop si
        jc .f0bab
        mov ax, 0x5AD8              ; (cualquiera distinto de 0)
        mov bx, 0xADAD
        iret
.f0bab:
        call abajo_cd               ; ¿de otro de abajo?
        iret
.f0d:
.f01:
        ; 150Dh: las letras; 1501h: subunidad y cabecera. Las de abajo y las
        ; nuestras, en el orden de las letras
        pusha
        mov dx, ax                  ; DL = 0Dh o 01h
        mov di, bx
        call cd_map
        call abajo_n                ; BX = cuántas abajo, CX = la primera
        test bx, bx
        jz .dn
        cmp byte [cs:cdl_n], 0
        je .dn
        mov al, [cs:cdl]
        cmp al, cl
        jb .dantes
        cmp dl, 0x0D                ; las de abajo primero
        je .d1
        imul bx, bx, 5
.d1:
        push bx
        mov bx, di
        mov ax, dx
        pushf
        call far [cs:old2f]
        pop bx
        add di, bx
.dn:
        call poner_nuestras
        popa                        ; (AX = la función, como antes)
        iret
.dantes:
        call poner_nuestras         ; las nuestras primero
        mov bx, di
        mov ax, dx
        pushf
        call far [cs:old2f]
        popa
        iret
.f10:
        push si
        push ax
        call cd_de_letra
        jc .f10n
        mov ax, si
        mov [es:bx+1], al           ; la subunidad
        pop ax
        pop si
        ; como lo llamaría el DOS: estrategia (ES:BX) e interrupción
        push word [cs:req]
        push word [cs:req+2]
        mov [cs:req], bx
        mov [cs:req+2], es
        push cs
        call interrupt
        pop word [cs:req+2]
        pop word [cs:req]
        push bp
        mov bp, sp
        and byte [bp+6], 0xFE       ; CF = 0
        pop bp
        iret
.f10n:
        pop ax
        pop si
        jmp .otra
.f08:
        ; leer DX sectores de 2048 desde SI:DI a ES:BX, de la unidad CX
        push si
        push ax
        call cd_de_letra
        mov ax, si
        mov [cs:r_unit], al
        pop ax
        pop si
        jc .otra
        pushad
        push ds
        push es
        mov ax, si
        shl eax, 16
        mov ax, di
        mov ebp, eax                ; el sector
        mov di, bx
        cld
.s:
        test dx, dx
        jz .sb
        mov eax, ebp
        push dx
        push si
        call get_block
        pop si
        pop dx
        jc .sm
        push ds
        push cs
        pop ds
        mov si, cdbuf
        mov cx, 1024
        rep movsw
        pop ds
        inc ebp
        dec dx
        jmp .s
.sb:
        pop es
        pop ds
        popad
        push bp
        mov bp, sp
        and byte [bp+6], 0xFE
        pop bp
        xor ax, ax
        iret
.sm:
        pop es
        pop ds
        popad
        push bp
        mov bp, sp
        or byte [bp+6], 1
        pop bp
        mov ax, 21                  ; no preparado
        iret

; una letra que no es de HSPCD (1508h, 1510h): al de abajo si es suya
; (HSPCDX); si no, CF y AX = 15 (unidad no válida)
.otra:
        push ax
        push bx
        call abajo_cd
        test ax, ax
        pop bx
        pop ax
        jz .noval
        jmp .sigue
.noval:
        mov ax, 15
        push bp
        mov bp, sp
        or byte [bp+6], 1
        pop bp
        iret

; ES:DI <- las letras de HSPCD (DL = 0Dh) o subunidad y cabecera (01h);
; DI queda detrás (cd_map ya hecho)
poner_nuestras:
        push ax
        push si
        xor si, si
.p:
        mov ax, si
        cmp al, [cs:cdl_n]
        jae .pf
        cmp dl, 0x0D
        jne .pu
        mov al, [cs:cdl+si]
        mov [es:di], al
        inc di
        jmp short .pn
.pu:
        mov [es:di], al
        mov word [es:di+1], 0
        mov [es:di+3], cs
        add di, 5
.pn:
        inc si
        jmp .p
.pf:
        pop si
        pop ax
        ret
; los de abajo (otro con la interfaz de MSCDEX) -> BX = cuántas letras,
; CX = la primera (BX = 0: ninguno)
abajo_n:
        push ax
        mov ax, 0x1500
        xor bx, bx
        pushf
        call far [cs:old2f]
        pop ax
        ret
; CX = letra que no es de HSPCD -> AX <> 0 si es un CD de otro de abajo;
; BX = ADADh
abajo_cd:
        mov ax, 0x150B
        xor bx, bx
        pushf
        call far [cs:old2f]
        cmp bx, 0xADAD
        je .r
        mov bx, 0xADAD
        xor ax, ax
.r:
        ret
