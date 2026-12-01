; =============================================================================
;  HSPCDX.SYS - CD con el driver de DOS del lector (el de su fabricante), y
;  la interfaz de MSCDEX, para Hispa-DOS
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  CONFIG.SYS (detrás del driver del lector):
;      DEVICE=C:\CDROM\GSCDROM.SYS /D:MSCD000     (el del lector: el que sea)
;      DEVICE=C:\HISPADOS\HSPCDX.SYS /D:MSCD000
;
;  En MS-DOS, el driver del lector se usa con MSCDEX, que es un redirector
;  (INT 2Fh AH=11h) y lee la SDA en el segmento de la lista de listas:320h;
;  en Hispa-DOS esa zona es código, así que MSCDEX no puede ir. HSPCDX hace
;  lo mismo de otra forma: se presenta al núcleo como una unidad de bloque
;  (como HSPCD: sectores de 512, el núcleo reconoce el ISO 9660 del CD) y
;  cada bloque de 2048 se lo pide al driver del lector con READ LONG (orden
;  80h). Además da la interfaz de MSCDEX (INT 2Fh 15xxh) que miran los juegos
;  y los instaladores: 1500h, 1508h, 150Bh, 150Ch, 150Dh y 1510h.
;
;  Con la Ralf Brown's Interrupt List (INT 2Fh 1500h-1510h y el formato de
;  las peticiones a los drivers de CD): sin código de nadie.
; =============================================================================
        cpu 386
        bits 16
        org 0

MAXCD       equ 4
RAMAX       equ 8                   ; bloques por adelantado, como mucho (/A:)

header:
        dw 0xFFFF, 0xFFFF
        dw 0x0802                   ; bloque, sectores de 32 bits
        dw strategy
        dw interrupt
        db 1, "HSPCDX "

req         dd 0
ncd         db 0                    ; unidades
primera     db 0                    ; la primera letra (0 = A:)
lector      dd 0                    ; la cabecera del driver del lector
lec_estr    dd 0                    ; su estrategia
lec_int     dd 0                    ; su interrupción
ant2f       dd 0
buf_unit    db 0xFF
            db 0
buf_lba     dd 0xFFFFFFFF
; BPB ficticio: el núcleo detecta ISO 9660 leyendo el sector 16
bpb:
            dw 512
            db 4
            dw 1
            db 0                    ; sin FAT: el núcleo prueba ISO 9660
            dw 16
            dw 0
            db 0xF8
            dw 1
            dw 1
            dw 1
            dd 0
            dd 0x7FFFFFFF
bpbarr      dw bpb, bpb, bpb, bpb
; la petición READ LONG al driver del lector
rl:         db 0x1B                 ; +00 largo
rl_unit     db 0                    ; +01 subunidad
            db 0x80                 ; +02 READ LONG
rl_st       dw 0                    ; +03 estado
            times 8 db 0
            db 0                    ; +0D direccionamiento: HSG (lógico)
rl_buf      dd 0                    ; +0E destino
rl_n        dw 1                    ; +12 sectores
rl_lba      dd 0                    ; +14 primero
            db 0                    ; +18 modo: cocinado (2048)
            db 0, 0                 ; +19 entrelazado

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
        je .wp
        cmp al, 9
        je .wp
.done:
        mov word [bx+3], 0x0100
.out:
        pop es
        pop ds
        popad
        retf
.media:
        call media
        mov [bx+0x0E], al
        jmp .done
.bpb:
        mov word [bx+0x12], bpb
        mov [bx+0x14], cs
        jmp .done
.wp:
        mov word [bx+3], 0x8100     ; protegido contra escritura
        jmp .out
.read:
        movzx eax, word [bx+0x14]
        cmp ax, 0xFFFF
        jne .s
        mov eax, [bx+0x1A]
.s:
        mov [cs:r_lba], eax
        mov cx, [bx+0x12]
        les di, [bx+0x0E]
        mov al, [bx+1]
        mov [cs:r_unit], al
        cld
.l:
        jcxz .done
        mov ax, di                  ; ES:DI normalizado
        shr ax, 4
        mov dx, es
        add dx, ax
        mov es, dx
        and di, 15
        ; varios bloques enteros de una vez, directamente al destino (como
        ; MSCDEX): si el sector va al principio de un bloque y quedan 4 o más
        mov eax, [cs:r_lba]
        test al, 3
        jnz .uno
        cmp cx, [cs:directo_min]    ; menos: mejor por la caché (adelantada)
        jb .uno
        push cx
        shr cx, 2
        cmp cx, 30                  ; 30 × 2048 = 60 KB: sin pasar de 64 KB
        jbe .n
        mov cx, 30
.n:
        shr eax, 2
        push bx
        mov bx, di
        mov dl, [cs:r_unit]
        call leer_lector
        pop bx
        mov ax, cx                  ; bloques leídos
        pop cx
        jc .err
        shl ax, 2                   ; sectores
        sub cx, ax
        movzx eax, ax
        add [cs:r_lba], eax
        shl ax, 9                   ; octetos (como mucho 61440)
        add di, ax
        jmp .l
.uno:
        shr eax, 2
        call get_block
        jc .err
        mov ax, [cs:r_lba]
        and ax, 3
        shl ax, 9
        add si, ax
        push ds
        push cs
        pop ds
        push cx
        mov cx, 256
        rep movsw
        pop cx
        pop ds
        inc dword [cs:r_lba]
        dec cx
        jmp .l
.err:
        mov ax, [bx+0x12]
        sub ax, cx
        mov [bx+0x12], ax
        mov word [bx+3], 0x8102     ; unidad no preparada (sin disco)
        jmp .out
r_lba       dd 0
r_unit      db 0

; «media check»: la huella del descriptor de volumen (bloque 16: nombre y
; fecha), como HSPCD; como mucho una lectura por segundo y unidad.
; -> AL = 1 el mismo, FFh cambiado (o sin disco)
media:
        push bx
        push cx
        push si
        push di
        push es
        movzx si, byte [bx+1]
        mov ax, si
        mov [cs:r_unit], al
        xor ax, ax
        mov es, ax
        mov ax, [es:0x46C]
        mov di, si
        shl di, 1
        mov cx, ax
        sub cx, [cs:m_tick+di]
        cmp cx, 18
        jae .chk
        mov al, 1
        jmp .r
.chk:
        mov [cs:m_tick+di], ax
        mov byte [cs:buf_unit], 0xFF
        mov eax, 16
        call get_block
        mov al, 0xFF
        jc .r
        mov bx, si
        movzx di, byte [cs:r_unit]
        imul di, di, 49
        add di, m_fp
        push cs
        pop es
        lea si, [bx+0x28]
        mov cx, 32
        mov al, 1
.c1:
        mov ah, [cs:si]
        cmp ah, [es:di]
        je .s1
        mov [es:di], ah
        mov al, 0xFF
.s1:
        inc si
        inc di
        loop .c1
        lea si, [bx+0x32D]
        mov cx, 17
.c2:
        mov ah, [cs:si]
        cmp ah, [es:di]
        je .s2
        mov [es:di], ah
        mov al, 0xFF
.s2:
        inc si
        inc di
        loop .c2
.r:
        pop es
        pop di
        pop si
        pop cx
        pop bx
        ret
m_tick      dw 0, 0, 0, 0
m_fp        times 4*49 db 0

; EAX = bloque de 2048 de la unidad r_unit -> SI = dónde está en cdbuf; CF
; si falla. Con /A:n lee por adelantado n bloques en una sola READ LONG (el
; núcleo pide los sectores de uno en uno); si falla (el final del disco),
; solo el pedido. Por omisión 1: en QEMU, UDVD2 va en PIO y ahí varios
; sectores por orden van más despacio; con DMA, al revés (medir en físico).
get_block:
        push ax
        mov al, [cs:r_unit]
        cmp al, [cs:buf_unit]
        pop ax
        jne .leer
        push eax
        sub eax, [cs:buf_lba]
        cmp eax, [cs:buf_n]
        jae .fuera
        shl ax, 11
        add ax, cdbuf
        mov si, ax
        pop eax
        clc
        ret
.fuera:
        pop eax
.leer:
        push es
        push bx
        push cx
        push dx
        mov bx, cdbuf
        push cs
        pop es
        mov dl, [cs:r_unit]
        mov cx, [cs:ra_n]
        call leer_lector
        jnc .bien
        mov cx, 1
        call leer_lector
        jc .mal
.bien:
        mov [cs:buf_n], cx
        mov word [cs:buf_n+2], 0
        mov dl, [cs:r_unit]
        mov [cs:buf_unit], dl
        mov [cs:buf_lba], eax
        mov si, cdbuf
        pop dx
        pop cx
        pop bx
        pop es
        clc
        ret
.mal:
        mov byte [cs:buf_unit], 0xFF
        pop dx
        pop cx
        pop bx
        pop es
        stc
        ret
buf_n       dd 0
ra_n        dw 1
directo_min dw 0xFFFF              ; sectores desde los que se lee directo

; EAX = primer bloque, CX = cuántos, DL = subunidad, ES:BX = destino ->
; CF si el driver del lector da error. (READ LONG)
leer_lector:
        pushad
        push ds
        push es
        mov [cs:rl_unit], dl
        mov [cs:rl_lba], eax
        mov [cs:rl_n], cx
        mov [cs:rl_buf], bx
        mov [cs:rl_buf+2], es
        mov word [cs:rl_st], 0
        push cs
        pop es
        mov bx, rl
        call llamar_lector
        pop es
        pop ds
        test word [cs:rl_st], 0x8000
        popad
        jz .bien
        stc
        ret
.bien:
        clc
        ret

; ES:BX = una petición: estrategia e interrupción del driver del lector,
; con DS:SI en su cabecera (como el DOS)
llamar_lector:
        push ds
        push si
        lds si, [cs:lector]
        call far [cs:lec_estr]
        lds si, [cs:lector]
        call far [cs:lec_int]
        pop si
        pop ds
        ret

; =============================================================================
;  INT 2Fh: la interfaz de MSCDEX (AH=15h)
; =============================================================================
i2f:
        cmp ah, 0x15
        je .cdx
        jmp far [cs:ant2f]
.cdx:
        cmp al, 0x00
        je .instalado
        cmp al, 0x0B
        je .escd
        cmp al, 0x0C
        je .version
        cmp al, 0x0D
        je .letras
        cmp al, 0x08
        je .leer
        cmp al, 0x10
        je .peticion
        cmp al, 0x01
        je .lista
        jmp far [cs:ant2f]
; Con otro que también da la interfaz de MSCDEX (HSPCD, cargado antes o
; después), se suman: cada uno contesta por sus letras y pregunta al de
; abajo por las demás (docs/UNIDADES.md, «HSPCD y HSPCDX a la vez»).
; 1500h: BX = cuántas letras de CD, CX = la primera (0 = A:)
.instalado:
        call abajo_n                ; BX, CX: los de abajo
        test bx, bx
        jz .solo
        cmp cl, [cs:primera]
        jbe .suma
.solo:
        movzx cx, byte [cs:primera]
.suma:
        add bl, [cs:ncd]
        iret
; 150Bh: CX = letra -> AX ≠ 0 si es un CD, BX = ADADh
.escd:
        call nuestra                ; CX -> CF si no es nuestra
        jc .escd_abajo
        mov bx, 0xADAD
        mov ax, 0x5AD8
        iret
.escd_abajo:
        call abajo_cd               ; ¿de otro de abajo? (AX, BX como 150Bh)
        iret
; 150Ch: BX = la versión (2.21)
.version:
        mov bx, 0x0215
        iret
; 150Dh: ES:BX -> las letras de CD (un octeto cada una, 0 = A:); 1501h:
; ES:BX -> por cada una, la subunidad y la cabecera del driver (la del
; lector). Las de abajo y las nuestras, en el orden de las letras.
.letras:
.lista:
        pusha
        mov dx, ax                  ; DL = 0Dh o 01h
        mov di, bx
        call abajo_n                ; BX = cuántas abajo, CX = la primera
        test bx, bx
        jz .nuestras
        cmp [cs:primera], cl
        jb .antes
        cmp dl, 0x0D                ; las de abajo primero
        je .ab1
        imul bx, bx, 5
.ab1:
        push bx
        mov bx, di
        mov ax, dx
        pushf
        call far [cs:ant2f]
        pop bx
        add di, bx
.nuestras:
        call poner_nuestras
        popa
        iret
.antes:
        call poner_nuestras         ; las nuestras primero
        mov bx, di
        mov ax, dx
        pushf
        call far [cs:ant2f]
        popa
        iret
; 1508h: leer sectores: CX = letra, ES:BX = destino, SI:DI = primero,
; DX = cuántos -> CF y AX = 15 (unidad no válida) o 21 (no preparada)
.leer:
        call nuestra
        jc .otra
        push eax
        push cx
        push dx
        mov ax, si
        shl eax, 16
        mov ax, di
        sub cl, [cs:primera]
        mov cx, dx
        mov dl, cl
        mov dl, [cs:sub_actual]
        call leer_lector
        pop dx
        pop cx
        pop eax
        jc .noprep
        push bp
        mov bp, sp
        and byte [bp+6], 0xFE
        pop bp
        iret
; 1510h: pasar una petición: CX = letra, ES:BX = la petición
.peticion:
        call nuestra
        jc .otra
        push ax
        mov al, cl
        sub al, [cs:primera]
        mov [es:bx+1], al           ; la subunidad
        pop ax
        call llamar_lector
        push bp
        mov bp, sp
        and byte [bp+6], 0xFE
        pop bp
        iret
; una letra que no es nuestra: al de abajo si es suya; si no, AX = 15
.otra:
        push ax
        push bx
        call abajo_cd
        test ax, ax
        pop bx
        pop ax
        jz .noval
        jmp far [cs:ant2f]
.noval:
        mov ax, 15
        jmp short .cf
.noprep:
        mov ax, 21
.cf:
        push bp
        mov bp, sp
        or byte [bp+6], 1
        pop bp
        iret
; ES:DI <- las nuestras (DL = 0Dh: la letra; 01h: subunidad y cabecera del
; lector); DI queda detrás
poner_nuestras:
        push ax
        push cx
        movzx cx, byte [cs:ncd]
        xor ah, ah
.p:
        jcxz .pf
        mov al, [cs:primera]
        add al, ah
        cmp dl, 0x0D
        je .pl
        mov [es:di], ah
        push eax
        mov eax, [cs:lector]
        mov [es:di+1], eax
        pop eax
        add di, 4
        jmp short .pn
.pl:
        mov [es:di], al
.pn:
        inc di
        inc ah
        dec cx
        jmp .p
.pf:
        pop cx
        pop ax
        ret
; los de abajo (otro con la interfaz de MSCDEX) -> BX = cuántas letras,
; CX = la primera (BX = 0: ninguno)
abajo_n:
        push ax
        mov ax, 0x1500
        xor bx, bx
        pushf
        call far [cs:ant2f]
        pop ax
        ret
; CX = letra que no es nuestra -> AX ≠ 0 si es un CD de otro de abajo;
; BX = ADADh
abajo_cd:
        mov ax, 0x150B
        xor bx, bx
        pushf
        call far [cs:ant2f]
        cmp bx, 0xADAD
        je .r
        mov bx, 0xADAD
        xor ax, ax
.r:
        ret
; CX = letra (0 = A:) -> CF si no es una de las nuestras; [sub_actual]
nuestra:
        push ax
        mov al, cl
        sub al, [cs:primera]
        jb .no
        cmp al, [cs:ncd]
        jae .no
        mov [cs:sub_actual], al
        pop ax
        clc
        ret
.no:
        pop ax
        stc
        ret
sub_actual  db 0

cdbuf       times RAMAX*2048 db 0  ; se queda residente solo ra_n × 2048
fin_residente:

; =============================================================================
;  INIT: /D:NOMBRE, buscar el driver del lector en la cadena de dispositivos
; =============================================================================
init:
        push ds
        push bx
        lds si, [bx+0x12]           ; la línea del CONFIG.SYS
        ; /A:n (1 a 8): bloques leídos por adelantado
.ba:
        lodsb
        cmp al, 13
        jbe .bafin
        cmp al, '/'
        jne .ba
        mov al, [si]
        and al, 0xDF
        cmp al, 'A'
        jne .ba
        cmp byte [si+1], ':'
        jne .ba
        mov al, [si+2]
        sub al, '0'
        cmp al, 1
        jb .ba
        cmp al, RAMAX
        ja .ba
        movzx ax, al
        mov [cs:ra_n], ax
        cmp al, 1
        je .ba
        shl ax, 2
        mov [cs:directo_min], ax
        jmp .ba
.bafin:
        lds si, [bx+0x12]
        push cs
        pop es
        mov di, nombre
.b:
        lodsb
        cmp al, 13
        jbe .sinnombre
        cmp al, '/'
        jne .b
        mov al, [si]
        and al, 0xDF
        cmp al, 'D'
        jne .b
        cmp byte [si+1], ':'
        jne .b
        add si, 2
        mov cx, 8
.cn:
        lodsb
        cmp al, ' '
        jbe .cnf
        cmp al, 'a'
        jb .may
        cmp al, 'z'
        ja .may
        sub al, 32
.may:
        stosb
        loop .cn
.cnf:
        pop bx
        pop ds
        push cs
        pop ds
        ; la cadena de dispositivos: desde NUL (lista de listas + 22h)
        mov ah, 0x52
        int 0x21
        lea si, [bx+0x22]
.dv:
        mov ax, [es:si+4]
        test ax, 0x8000             ; de carácter
        jz .sig
        lea di, [si+10]
        push si
        mov si, nombre
        mov cx, 8
        repe cmpsb
        pop si
        je .esta
.sig:
        mov eax, [es:si]
        cmp ax, 0xFFFF
        je .noesta
        mov si, ax
        shr eax, 16
        mov es, ax
        jmp .dv
.esta:
        mov [lector], si
        mov [lector+2], es
        mov ax, [es:si+6]
        mov [lec_estr], ax
        mov [lec_estr+2], es
        mov ax, [es:si+8]
        mov [lec_int], ax
        mov [lec_int+2], es
        mov al, [es:si+0x15]        ; unidades del lector
        test al, al
        jnz .u
        mov al, 1
.u:
        cmp al, MAXCD
        jbe .u2
        mov al, MAXCD
.u2:
        mov [ncd], al
        ; INT 2Fh (MSCDEX)
        xor ax, ax
        mov es, ax
        cli
        mov eax, [es:0x2F*4]
        mov [ant2f], eax
        mov word [es:0x2F*4], i2f
        mov [es:0x2F*4+2], cs
        sti
        mov dx, m_ok
        mov ah, 9
        int 0x21
        lds bx, [cs:req]
        mov al, [cs:ncd]
        mov [bx+0x0D], al
        mov al, [bx+0x16]           ; la primera unidad que nos da el núcleo
        mov [cs:primera], al
        mov ax, [cs:ra_n]
        shl ax, 11
        add ax, cdbuf
        mov [bx+0x0E], ax           ; lo residente: hasta el búfer que hace falta
        mov [bx+0x10], cs
        mov word [bx+0x12], bpbarr
        mov [bx+0x14], cs
        mov word [bx+3], 0x0100
        jmp .fin
.sinnombre:
        pop bx
        pop ds
        push cs
        pop ds
        mov dx, m_uso
        jmp short .rechazo
.noesta:
        mov dx, m_noesta
.rechazo:
        mov ah, 9
        int 0x21
        lds bx, [cs:req]
        mov byte [bx+0x0D], 0
        mov word [bx+0x0E], 0
        mov [bx+0x10], cs
        mov word [bx+3], 0x0100
.fin:
        pop es
        pop ds
        popad
        retf

nombre      db "        "
m_ok        db "HSPCDX 0.2 - CD con el driver del lector e interfaz de MSCDEX", 13, 10, "$"
m_uso       db "HSPCDX: falta /D:NOMBRE (el del driver del lector)", 13, 10, "$"
m_noesta    db "HSPCDX: no se encuentra el driver del lector (/D:)", 13, 10, "$"
