; =============================================================================
;  CDSIMW.COM - un CD de música simulado, para las pruebas (QEMU no tiene CD
;  de música): contesta la interfaz de MSCDEX (INT 2Fh, AH=15h) como si hubiera
;  un lector con un disco de sonido, con las muestras de una imagen en crudo
;  (2.352 octetos por sector, como un .BIN de CD) y la tabla de sus pistas.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Uso:  CDSIMW imagen.BIN pistas.TOC letra
;        pistas.TOC: los lba donde empieza cada pista y, el último, el final
;        del disco, separados por espacios (p. ej. «0 225 450 675»)
;
;  Lo que contesta (de la documentación pública de las extensiones de CD-ROM
;  de MS-DOS, sin código de nadie):
;    1500h  BX = 1 lector, CX = su unidad (0 = A:)
;    150Bh  CX = unidad -> AX <> 0 si es la suya; BX = ADADh
;    150Ch  BX = 0217h (la versión 2.23)
;    150Dh  ES:BX <- su letra
;    1510h  CX = unidad, ES:BX = petición al controlador:
;           orden 3 (IOCTL de entrada): bloque 6 (estado), 9 (¿cambiado?),
;             10 (el disco: primera y última pista y el final en Red Book),
;             11 (una pista: su principio en Red Book y su control: sonido)
;           orden 128 (READ LONG): en crudo, HSG o Red Book, desde la imagen
;           órdenes 12, 13, 14, 131, 132, 133, 136: hecho (no hace nada)
;  Lo demás, al de antes.
; =============================================================================
        cpu 386
        bits 16
        org 0x100

        jmp instala

viejo2f     dd 0
unidad      dw 0                    ; 0 = A:
mango       dw 0
psp_mio     dw 0
psp_otro    dw 0
npistas     dw 0
lbas        times 101 dd 0          ; lbas[0..n-1] las pistas, lbas[n] el final

nuevo2f:
        cmp ah, 0x15
        je .nuestro
.viejo:
        jmp far [cs:viejo2f]
.nuestro:
        cmp al, 0x00
        je .f00
        cmp al, 0x0B
        je .f0b
        cmp al, 0x0C
        je .f0c
        cmp al, 0x0D
        je .f0d
        cmp al, 0x10
        je .f10
        jmp .viejo
.f00:
        mov bx, 1
        mov cx, [cs:unidad]
        iret
.f0b:
        mov bx, 0xADAD
        xor ax, ax
        cmp cx, [cs:unidad]
        jne .r
        mov ax, 0x5AD8              ; (cualquiera distinto de 0)
.r:
        iret
.f0c:
        mov bx, 0x0217
        iret
.f0d:
        push ax
        mov al, [cs:unidad]
        mov [es:bx], al
        pop ax
        iret
.f10:
        cmp cx, [cs:unidad]
        je .peticion
        mov ax, 15                  ; unidad no válida
        stc
        retf 2
.peticion:
        pushad
        push ds
        push es
        push cs
        pop ds
        mov di, bx                  ; ES:DI = la petición
        mov word [es:di + 3], 0x0100    ; hecho
        mov al, [es:di + 2]
        cmp al, 3
        je ioctl_entrada
        cmp al, 128
        je read_long
        cmp al, 12
        je fin_pet
        cmp al, 13
        je fin_pet
        cmp al, 14
        je fin_pet
        cmp al, 131
        je fin_pet
        cmp al, 132
        je fin_pet
        cmp al, 133
        je fin_pet
        cmp al, 136
        je fin_pet
        mov word [es:di + 3], 0x8103    ; orden desconocida
fin_pet:
        pop es
        pop ds
        popad
        clc
        retf 2

; EAX = lba -> EAX en Red Book (cuadro, segundo, minuto, 0)
red_book:
        push ebx
        push ecx
        push edx
        add eax, 150
        xor edx, edx
        mov ecx, 75
        div ecx                     ; EAX = segundos, EDX = cuadro
        mov bl, dl
        xor edx, edx
        mov ecx, 60
        div ecx                     ; EAX = minutos, EDX = segundo
        mov bh, dl
        movzx ecx, al
        shl ecx, 16
        movzx eax, bx
        or eax, ecx
        pop edx
        pop ecx
        pop ebx
        ret

ioctl_entrada:
        les si, [es:di + 0x0E]      ; el bloque de control
        mov al, [es:si]
        cmp al, 6
        je .estado
        cmp al, 9
        je .cambiado
        cmp al, 10
        je .disco
        cmp al, 11
        je .pista
        mov si, di
        jmp .desconocido
.estado:
        mov dword [es:si + 1], 0x00000212   ; sin cerrojo, toca sonido, Red Book
        jmp .bien
.cambiado:
        mov byte [es:si + 1], 1     ; el mismo disco
        jmp .bien
.disco:
        mov byte [es:si + 1], 1
        mov ax, [npistas]
        mov [es:si + 2], al
        movzx bx, al
        shl bx, 2
        mov eax, [lbas + bx]
        call red_book
        mov [es:si + 3], eax
        jmp .bien
.pista:
        movzx bx, byte [es:si + 1]
        test bx, bx
        jz .mala
        cmp bx, [npistas]
        ja .mala
        dec bx
        shl bx, 2
        mov eax, [lbas + bx]
        call red_book
        mov [es:si + 2], eax
        mov byte [es:si + 6], 0     ; control: sonido, dos canales
        jmp .bien
.mala:
        pop es
        push es
        mov word [es:di + 3], 0x8103
        jmp fin_pet
.desconocido:
        pop es
        push es
        mov word [es:di + 3], 0x8103
        jmp fin_pet
.bien:
        jmp fin_pet

read_long:
        mov eax, [es:di + 0x14]     ; el principio
        cmp byte [es:di + 0x0D], 1
        jne .hsg
        ; Red Book -> lba
        movzx ebx, al               ; cuadro
        movzx ecx, ah               ; segundo
        shr eax, 16
        movzx eax, al               ; minuto
        imul eax, eax, 60
        add eax, ecx
        imul eax, eax, 75
        add eax, ebx
        sub eax, 150
.hsg:
        mov [r_lba], eax
        movzx eax, word [es:di + 0x12]
        mov [r_n], eax
        mov eax, [es:di + 0x0E]
        mov [r_dest], eax
        mov [r_pet], di
        mov [r_pet + 2], es
        ; con nuestro PSP (el mango es nuestro)
        mov ah, 0x51
        int 0x21
        mov [psp_otro], bx
        mov ah, 0x50
        mov bx, [psp_mio]
        int 0x21
        ; al sector: lba * 2352
        mov eax, [r_lba]
        imul eax, eax, 2352
        mov dx, ax
        shr eax, 16
        mov cx, ax
        mov ax, 0x4200
        mov bx, [mango]
        int 0x21
        jc .error
.sector:
        cmp dword [r_n], 0
        je .hecho
        push ds
        lds dx, [r_dest]
        mov cx, 2352
        mov ah, 0x3F
        mov bx, [cs:mango]
        int 0x21
        pop ds
        jc .error
        cmp ax, 2352
        jne .error
        add word [r_dest], 2352     ; (el siguiente; sin dar la vuelta al segmento:
        jnc .s1                     ;  se pasa al segmento siguiente)
        add word [r_dest + 2], 0x1000
.s1:
        dec dword [r_n]
        jmp .sector
.error:
        les di, [r_pet]
        mov word [es:di + 3], 0x810F    ; error general
        jmp .psp
.hecho:
.psp:
        mov ah, 0x50
        mov bx, [psp_otro]
        int 0x21
        les di, [r_pet]
        jmp fin_pet

r_lba       dd 0
r_n         dd 0
r_dest      dd 0
r_pet       dd 0
residente:

; =============================================================================
instala:
        mov [psp_mio], cs
        ; los tres argumentos
        mov si, 0x81
        call salta
        mov di, nom_bin
        call copia_arg
        call salta
        mov di, nom_toc
        call copia_arg
        call salta
        lodsb
        or al, 0x20
        sub al, 'a'
        cmp al, 25
        ja uso
        mov [unidad], al
        add al, 'A'
        mov [msg_letra], al
        cmp byte [nom_bin], 0
        je uso
        cmp byte [nom_toc], 0
        je uso
        ; las pistas
        mov ax, 0x3D00
        mov dx, nom_toc
        int 0x21
        jc no_toc
        mov bx, ax
        mov ah, 0x3F
        mov cx, 1000
        mov dx, buf_toc
        int 0x21
        jc no_toc
        mov si, buf_toc
        add si, ax
        mov byte [si], 0
        mov ah, 0x3E
        int 0x21
        mov si, buf_toc
        xor bx, bx                  ; cuántos números
.num:
        call salta_todo
        cmp byte [si], '0'
        jb .fin
        cmp byte [si], '9'
        ja .fin
        xor eax, eax
.dig:
        movzx ecx, byte [si]
        sub cl, '0'
        cmp cl, 9
        ja .uno
        imul eax, eax, 10
        add eax, ecx
        inc si
        jmp .dig
.uno:
        cmp bx, 100
        ja .fin
        push bx
        shl bx, 2
        mov [lbas + bx], eax
        pop bx
        inc bx
        jmp .num
.fin:
        cmp bx, 2
        jb no_toc
        dec bx
        mov [npistas], bx
        add bl, '0'
        mov [msg_n], bl
        ; la imagen (abierta para siempre)
        mov ax, 0x3D00
        mov dx, nom_bin
        int 0x21
        jc no_bin
        mov [mango], ax
        ; INT 2Fh
        mov ax, 0x352F
        int 0x21
        mov [viejo2f], bx
        mov [viejo2f + 2], es
        mov ax, 0x252F
        mov dx, nuevo2f
        int 0x21
        mov dx, msg_bien
        mov ah, 9
        int 0x21
        mov dx, (residente - $$ + 0x100 + 15) / 16
        mov ax, 0x3100
        int 0x21
uso:
        mov dx, msg_uso
        jmp sale
no_toc:
        mov dx, msg_toc
        jmp sale
no_bin:
        mov dx, msg_bin
sale:
        mov ah, 9
        int 0x21
        mov ax, 0x4C01
        int 0x21

salta:
        cmp byte [si], ' '
        jne .r
        inc si
        jmp salta
.r:
        ret
salta_todo:
        mov al, [si]
        test al, al
        jz .r
        cmp al, '0'
        jb .s
        cmp al, '9'
        jbe .r
.s:
        inc si
        jmp salta_todo
.r:
        ret
copia_arg:
        lodsb
        cmp al, ' '
        je .f
        cmp al, 13
        je .f
        test al, al
        jz .f
        stosb
        jmp copia_arg
.f:
        dec si
        mov byte [di], 0
        ret

msg_bien    db "CDSIMW: un CD de música simulado en "
msg_letra   db "?: ("
msg_n       db "? pistas)", 13, 10, "$"
msg_uso     db "Uso: CDSIMW imagen.BIN pistas.TOC letra", 13, 10, "$"
msg_toc     db "CDSIMW: no se puede leer la tabla de las pistas", 13, 10, "$"
msg_bin     db "CDSIMW: no se puede abrir la imagen", 13, 10, "$"
nom_bin     times 80 db 0
nom_toc     times 80 db 0
buf_toc     times 1002 db 0
