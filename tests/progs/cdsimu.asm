; =============================================================================
;  CDSIMU.COM - (para las pruebas) un CD de música simulado por la interfaz
;  de MSCDEX, leído de una imagen en crudo (QEMU no tiene CD de música)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  CDSIMU C:\TONOS.BIN [/L:R] [/NOANA]
;    la imagen: 2352 octetos por sector (tests/cdaudio/haz_cd.py), y al lado
;    su .TOC (una línea por pista: número, primer sector y cuántos)
;    /L:x    la letra del CD (R: si no se dice)
;    /NOANA  el lector «no tiene salida analógica»: PLAY AUDIO da error
;  Se queda residente y contesta INT 2Fh 1500h, 150Bh, 150Ch, 150Dh y 1510h
;  (IOCTL de entrada 5, 6, 7, 8, 10, 11, 12 y 15; IOCTL de salida; READ
;  LONG en crudo, del archivo; PLAY, STOP y RESUME AUDIO, con la posición
;  según el reloj, sin sonido). Lo demás, al anterior.
; =============================================================================
        cpu 386
        bits 16
        org 0x100

        jmp init

old2f       dd 0
letra       db 17
noana       db 0
npistas     db 0
inicio      times 101 dd 0          ; y el final detrás de la última
p_on        db 0                    ; tocando
p_pausa     db 0
p_desde     dd 0
p_hasta     dd 0
p_tic       dd 0
leidos      dd 0                    ; sectores leídos en crudo (para la prueba)
modelo      db "CDSIMU (simulado)                       "
fname       times 80 db 0

i2f:
        cmp ah, 0x15
        je .mio
.sigue:
        jmp far [cs:old2f]
.mio:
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
        jmp .sigue
.f00:
        mov bx, 1
        movzx cx, byte [cs:letra]
        iret
.f0b:
        xor ax, ax
        cmp cl, [cs:letra]
        jne .b
        mov ax, 0x5AD8
.b:
        mov bx, 0xADAD
        iret
.f0c:
        mov bx, 0x0217
        iret
.f0d:
        push ax
        mov al, [cs:letra]
        mov [es:bx], al
        pop ax
        iret
.f10:
        cmp cl, [cs:letra]
        jne .sigue
        pushad
        push ds
        push fs
        push cs
        pop ds
        call peticion
        pop fs
        pop ds
        popad
        iret

; ---- la petición ES:BX ----
peticion:
        mov [req_es_bx], bx
        mov [req_es_bx+2], es
        mov word [es:bx+3], 0x0100
        mov al, [es:bx+2]
        cmp al, 3
        je io_in
        cmp al, 12
        je .bien
        cmp al, 128
        je rlong
        cmp al, 131
        je .bien
        cmp al, 132
        je play
        cmp al, 133
        je stop
        cmp al, 136
        je resume
        mov word [es:bx+3], 0x8103
.bien:
        jmp ocupado
error:
        mov ah, 0x81
        mov [es:bx+3], ax
        ret

; ¿toca? -> el bit 9 del estado
ocupado:
        call posicion
        cmp byte [p_on], 0
        je .r
        or word [es:bx+3], 0x0200
.r:
        ret

; la posición (LBA) -> EAX, y p_on a 0 si ha llegado al final
posicion:
        cmp byte [p_on], 0
        jne .t
        mov eax, [p_desde]
        ret
.t:
        push edx
        push ecx
        push es
        xor ax, ax
        mov es, ax
        mov eax, [es:0x46C]
        pop es
        sub eax, [p_tic]
        imul eax, eax, 4120         ; 75 sectores por segundo, 18,2 tics
        xor edx, edx
        mov ecx, 1000
        div ecx
        add eax, [p_desde]
        cmp eax, [p_hasta]
        jb .r
        mov eax, [p_hasta]
        mov byte [p_on], 0
        mov [p_desde], eax
.r:
        pop ecx
        pop edx
        ret

; EAX LBA -> Red Book
lba_rb:
        push edx
        push ecx
        add eax, 150
        xor edx, edx
        mov ecx, 75
        div ecx
        push edx
        xor edx, edx
        mov ecx, 60
        div ecx
        shl eax, 16
        shl edx, 8
        or eax, edx
        pop edx
        or eax, edx
        pop ecx
        pop edx
        ret
rb_lba:
        push ebx
        push ecx
        movzx ebx, al
        movzx ecx, ah
        shr eax, 16
        movzx eax, al
        imul eax, eax, 4500
        imul ecx, ecx, 75
        add eax, ecx
        add eax, ebx
        sub eax, 150
        pop ecx
        pop ebx
        ret
; AL modo, EDX dirección -> EAX LBA
dir_lba:
        cmp al, 1
        mov eax, edx
        jne .r
        call rb_lba
.r:
        ret
a_bcd:
        aam
        shl ah, 4
        or al, ah
        ret

io_in:
        lfs di, [es:bx+0x0E]
        mov al, [fs:di]
        cmp al, 5
        je .c5
        cmp al, 6
        je .c6
        cmp al, 7
        je .c7
        cmp al, 8
        je .c8
        cmp al, 10
        je .c10
        cmp al, 11
        je .c11
        cmp al, 12
        je .c12
        cmp al, 15
        je .c15
        mov al, 3
        jmp error
.c5:
        mov byte [fs:di+1], 40
        mov si, modelo
        mov cx, 40
.c5l:
        lodsb
        mov [fs:di+2], al
        inc di
        loop .c5l
        jmp ocupado
.c6:
        mov dword [fs:di+1], 0x316
        jmp ocupado
.c7:
        mov word [fs:di+2], 2048
        cmp byte [fs:di+1], 1
        jne ocupado
        mov word [fs:di+2], 2352
        jmp ocupado
.c8:
        movzx si, byte [npistas]
        shl si, 2
        mov eax, [inicio+si]
        mov [fs:di+1], eax
        jmp ocupado
.c10:
        mov byte [fs:di+1], 1
        mov al, [npistas]
        mov [fs:di+2], al
        movzx si, byte [npistas]
        shl si, 2
        mov eax, [inicio+si]
        call lba_rb
        mov [fs:di+3], eax
        jmp ocupado
.c11:
        movzx si, byte [fs:di+1]
        test si, si
        jz .no
        cmp si, [npistas]
        ja .no
        dec si
        shl si, 2
        mov eax, [inicio+si]
        call lba_rb
        mov [fs:di+2], eax
        mov byte [fs:di+6], 0x01    ; sonido (control 0, ADR 1)
        jmp ocupado
.no:
        mov al, 8
        jmp error
.c12:
        call posicion
        mov edx, eax
        ; la pista de esa posición
        xor si, si
        mov cl, 1
.p:
        cmp cl, [npistas]
        jae .pe
        cmp edx, [inicio+si+4]
        jb .pe
        add si, 4
        inc cl
        jmp .p
.pe:
        mov byte [fs:di+1], 0x01
        mov al, cl
        call a_bcd
        mov [fs:di+2], al
        mov byte [fs:di+3], 1
        mov eax, edx
        sub eax, [inicio+si]
        add eax, 150                ; (lba_rb suma 150: se le quita)
        sub eax, 150
        push edx
        ; relativo: m, s, f sin los 150
        xor edx, edx
        mov ecx, 75
        div ecx
        mov [fs:di+6], dl
        xor edx, edx
        mov ecx, 60
        div ecx
        mov [fs:di+5], dl
        mov [fs:di+4], al
        pop edx
        mov byte [fs:di+7], 0
        mov eax, edx
        call lba_rb
        mov [fs:di+10], al
        mov [fs:di+9], ah
        shr eax, 16
        mov [fs:di+8], al
        jmp ocupado
.c15:
        movzx ax, byte [p_pausa]
        mov [fs:di+1], ax
        call posicion
        call lba_rb
        mov [fs:di+3], eax
        mov eax, [p_hasta]
        call lba_rb
        mov [fs:di+7], eax
        jmp ocupado

rlong:
        cmp byte [es:bx+0x18], 1
        je .crudo
        mov al, 0x0B                ; (cocido: un sector de sonido no se lee así)
        jmp error
.crudo:
        mov al, [es:bx+0x0D]
        mov edx, [es:bx+0x14]
        call dir_lba
        movzx ecx, word [es:bx+0x12]
        add [leidos], ecx
        imul eax, eax, 2352
        mov [pos_arch], eax
        imul cx, cx, 2352
        mov [cuantos], cx
        ; el archivo: abrir, ir, leer a la dirección de la petición y cerrar
        mov dx, fname
        mov ax, 0x3D00
        int 0x21
        jc .mal
        mov si, ax
        mov dx, [pos_arch]
        mov cx, [pos_arch+2]
        mov bx, si
        mov ax, 0x4200
        int 0x21
        les bx, [cs:req_es_bx]
        push ds
        lds dx, [es:bx+0x0E]
        mov cx, [cs:cuantos]
        mov bx, si
        mov ah, 0x3F
        int 0x21
        pop ds
        mov bx, si
        mov ah, 0x3E
        int 0x21
        les bx, [cs:req_es_bx]
        jmp ocupado
.mal:
        les bx, [cs:req_es_bx]
        mov al, 2
        jmp error
pos_arch    dd 0
cuantos     dw 0
req_es_bx   dd 0

play:
        cmp byte [noana], 0
        je .si
        mov al, 0x0C
        jmp error
.si:
        mov al, [es:bx+0x0D]
        mov edx, [es:bx+0x0E]
        call dir_lba
        mov [p_desde], eax
        add eax, [es:bx+0x12]
        mov [p_hasta], eax
        call tic_ya
        mov byte [p_on], 1
        mov byte [p_pausa], 0
        jmp ocupado
tic_ya:
        push es
        xor ax, ax
        mov es, ax
        mov eax, [es:0x46C]
        pop es
        mov [p_tic], eax
        ret
stop:
        cmp byte [p_on], 0
        je .parar
        call posicion
        mov [p_desde], eax
        mov byte [p_on], 0
        mov byte [p_pausa], 1
        jmp ocupado
.parar:
        mov byte [p_pausa], 0
        jmp ocupado
resume:
        cmp byte [p_pausa], 0
        jne .s
        mov al, 0x0C
        jmp error
.s:
        call tic_ya
        mov byte [p_pausa], 0
        mov byte [p_on], 1
        jmp ocupado

fin_residente:

; =============================================================================
init:
        mov si, 0x81
        ; el archivo
.e:
        lodsb
        cmp al, ' '
        je .e
        cmp al, 13
        je uso
        dec si
        mov di, fname
.n:
        lodsb
        cmp al, ' '
        jbe .nf
        stosb
        jmp .n
.nf:
        dec si
        mov byte [di], 0
        mov [fin_nombre], di
.o:
        lodsb
        cmp al, 13
        je .leer
        cmp al, '/'
        jne .o
        mov al, [si]
        and al, 0xDF
        cmp al, 'L'
        jne .o2
        mov al, [si+2]
        and al, 0xDF
        sub al, 'A'
        mov [letra], al
        jmp .o
.o2:
        cmp al, 'N'
        jne .o
        mov byte [noana], 1
        jmp .o
.leer:
        ; el .TOC: el mismo nombre con .TOC
        mov si, fname
        mov di, tocname
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        mov di, [fin_nombre]
        sub di, fname
        add di, tocname
        mov dword [di-3], 'TOC'
        mov dx, tocname
        mov ax, 0x3D00
        int 0x21
        jc sin_toc
        mov bx, ax
        mov dx, texto
        mov cx, 4000
        mov ah, 0x3F
        int 0x21
        mov si, ax
        mov byte [texto+si], 0
        mov ah, 0x3E
        int 0x21
        ; las líneas: número, primer sector, cuántos
        mov si, texto
        xor di, di
.lin:
        call numero                 ; la pista
        jc .hecho
        call numero                 ; el primero
        mov [inicio+di], eax
        call numero                 ; cuántos
        add eax, [inicio+di]
        mov [inicio+di+4], eax      ; (el final, por si es la última)
        add di, 4
        inc byte [npistas]
.sal:
        lodsb
        test al, al
        jz .hecho
        cmp al, 10
        jne .sal
        cmp di, 99*4
        jb .lin
.hecho:
        cmp byte [npistas], 0
        je sin_toc
        ; INT 2Fh
        mov ax, 0x352F
        int 0x21
        mov [old2f], bx
        mov [old2f+2], es
        mov dx, i2f
        mov ax, 0x252F
        int 0x21
        mov dx, msg_bien
        mov ah, 9
        int 0x21
        mov dx, (fin_residente - $$ + 0x100 + 15) / 16
        mov ax, 0x3100
        int 0x21
uso:
        mov dx, msg_uso
        mov ah, 9
        int 0x21
        mov ax, 0x4C01
        int 0x21
sin_toc:
        mov dx, msg_toc
        mov ah, 9
        int 0x21
        mov ax, 0x4C02
        int 0x21
; un número decimal de SI (saltando lo de delante) -> EAX, CF si no hay
numero:
        xor eax, eax
.s:
        mov bl, [si]
        test bl, bl
        jz .no
        cmp bl, '0'
        jb .sk
        cmp bl, '9'
        jbe .d
.sk:
        cmp bl, 10
        je .no
        inc si
        jmp .s
.d:
        movzx ebx, byte [si]
        sub bl, '0'
        cmp bl, 9
        ja .r
        imul eax, eax, 10
        add eax, ebx
        inc si
        jmp .d
.r:
        clc
        ret
.no:
        stc
        ret
fin_nombre  dw 0
msg_bien    db "CDSIMU: el CD de musica simulado, en su letra (INT 2Fh 15xxh)", 13, 10, "$"
msg_uso     db "uso: CDSIMU C:\TONOS.BIN [/L:R] [/NOANA]", 13, 10, "$"
msg_toc     db "CDSIMU: no se puede leer el .TOC de la imagen", 13, 10, "$"
tocname     times 80 db 0
texto       times 4002 db 0
