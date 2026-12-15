; DMATEST.COM - el DMA del 8237 con el búfer en el marco EMS de HSPEMM
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; La disquetera lee por el canal 2 del 8237 (INT 13h AH=02h, 2 sectores =
; 1 KB). El monitor da al controlador la física del principio del búfer; el
; 8237 sigue en física sin saber de páginas ni cambiar de página de 64 KB.
;   R  referencia: los sectores 1 y 2 a la memoria convencional.
;   C  control: al principio del marco (una página EMS): los mismos datos.
;   A  búfer que pasa de una página EMS a otra que en física NO es la de al
;      lado (las lógicas 1 y 0 en las físicas 0 y 1): o los datos llegan
;      enteros al búfer, o la BIOS da error (canal tapado). Nunca «bien»
;      con los datos en otra parte (la página lógica 2, la de al lado en
;      física de la 1, sigue intacta).
;   B  búfer seguido en física pero que cruza un límite de 64 KB en física
;      (y no en virtual): igual. Se busca con VDS 8103h (DX bit 4: error 02h
;      si cruza) entre las lógicas 4-11.
;   E  después, la disquetera sigue yendo (el canal se destapa).
; Cada caso dice «DMATEST x: OK ...» o «DMATEST x: FALLO ...».
        cpu 386
        bits 16
        org 0x100
NPAG    equ 12
        cld
        ; ¿EMS?
        mov ax, 0x3567
        int 0x21
        cmp dword [es:0x0A], 'EMMX'
        jne noems
        push cs
        pop es
        mov ah, 0x41
        int 0x67
        test ah, ah
        jnz noems
        mov [marco], bx
        mov ah, 0x43
        mov bx, NPAG
        int 0x67
        test ah, ah
        jnz noems
        mov [hnd], dx

        ; R) referencia
        mov bx, refb
        push cs
        pop es
        call leer
        jc .rfal
        mov si, m_r_ok
        call puts
        jmp .c
.rfal:
        mov si, m_r_f
        call puts
        jmp fin

.c:     ; C) control: lógica 0 en la física 0, búfer al principio del marco
        mov bx, 0
        mov al, 0
        call mapa
        mov es, [marco]
        xor di, di
        mov al, 0xEE
        mov cx, 0x400
        rep stosb
        xor bx, bx
        call leer
        jc .cfal
        xor di, di
        call igual
        jne .cfal
        mov si, m_c_ok
        call puts
        jmp .a
.cfal:
        mov si, m_c_f
        call puts

.a:     ; A) las lógicas 1 y 0 en las físicas 0 y 1; la 2 en la 2 con marca
        mov bx, 1
        mov al, 0
        call mapa
        mov bx, 0
        mov al, 1
        call mapa
        mov bx, 2
        mov al, 2
        call mapa
        mov es, [marco]
        xor di, di
        mov al, 0xEE
        mov cx, 0x8000
        rep stosb
        mov al, 0x5A
        mov cx, 0x4000
        rep stosb                   ; la física 2 (lógica 2): marca
        ; ¿de verdad no es seguido en física? (VDS 8103h: error 01h)
        mov ax, 0x3E00
        xor dx, dx
        call vds
        jc .ahay
        mov si, m_a_sc
        call puts
        jmp .b
.ahay:
        mov bx, 0x3E00
        call leer
        mov [cfle], ah
        setc [cfl]
        ; la marca de la lógica 2
        mov es, [marco]
        mov di, 0x8000
        mov al, 0x5A
        mov cx, 0x4000
        repe scasb
        jne .apis
        cmp byte [cfl], 0
        jne .aerr
        mov di, 0x3E00
        call igual
        jne .amal
        mov si, m_a_okd
        call puts
        jmp .b
.aerr:
        mov si, m_a_oke
        call puts
        mov al, [cfle]
        call hex2
        mov si, m_crlf
        call puts
        jmp .b
.apis:
        mov si, m_a_pis
        call puts
        jmp .b
.amal:
        mov si, m_a_mal
        call puts

.b:     ; B) búfer seguido en física que cruza 64 KB en física
        mov word [bpag], 4
.bpar:
        mov bx, [bpag]
        mov al, 0
        call mapa
        mov bx, [bpag]
        inc bx
        mov al, 1
        call mapa
        mov word [boff], 0x200
.bwin:
        ; que no cruce 64 KB en virtual
        movzx eax, word [marco]
        shl eax, 4
        movzx ecx, word [boff]
        add eax, ecx
        sub eax, 0x200
        lea ecx, [eax+0x3FF]
        xor ecx, eax
        test ecx, 0xFFFF0000
        jnz .bsig
        mov ax, [boff]
        sub ax, 0x200
        mov dx, 0x10                ; sin cruzar 64 KB
        call vds
        jnc .bsig
        cmp al, 2
        je .bhay
.bsig:
        add word [boff], 0x200
        cmp word [boff], 0x7E00
        jbe .bwin
        inc word [bpag]
        cmp word [bpag], NPAG-1
        jb .bpar
        mov si, m_b_sc
        call puts
        jmp .e
.bhay:
        mov si, m_b_en
        call puts
        mov ax, [bpag]
        call hex4
        mov al, ':'
        call putc
        mov ax, [boff]
        sub ax, 0x200
        call hex4
        mov si, m_crlf
        call puts
        mov es, [marco]
        xor di, di
        mov al, 0xEE
        mov cx, 0x8000
        rep stosb
        mov bx, [boff]
        sub bx, 0x200
        mov [bbuf], bx
        call leer
        mov [cfle], ah
        jc .berr
        mov di, [bbuf]
        call igual
        jne .bmal
        mov si, m_b_okd
        call puts
        jmp .e
.berr:
        mov si, m_b_oke
        call puts
        mov al, [cfle]
        call hex2
        mov si, m_crlf
        call puts
        jmp .e
.bmal:
        mov si, m_b_mal
        call puts

.e:     ; E) la disquetera sigue yendo (memoria convencional)
        push cs
        pop es
        mov di, refb2
        mov al, 0xEE
        mov cx, 0x400
        rep stosb
        mov bx, refb2
        call leer
        jc .efal
        push cs
        pop es
        mov si, refb
        mov di, refb2
        mov cx, 0x400
        repe cmpsb
        jne .efal
        mov si, m_e_ok
        call puts
        jmp fin
.efal:
        mov [cfle], ah
        mov si, m_e_f
        call puts
        mov al, [cfle]
        call hex2
        mov si, m_crlf
        call puts

fin:
        mov dx, [hnd]
        mov ah, 0x45
        int 0x67
        mov si, m_vivo
        call puts
        mov ax, 0x4C00
        int 0x21
noems:
        mov si, m_noems
        call puts
        mov ax, 0x4C01
        int 0x21

; leer los sectores 1 y 2 de A: en ES:BX -> CF, AH (si falla, se reinicia
; la disquetera, como hace el DOS)
leer:
        push es
        push bx
        mov ax, 0x0202
        mov cx, 0x0001
        xor dx, dx
        int 0x13
        pop bx
        pop es
        jnc .r
        push ax
        xor ax, ax
        xor dx, dx
        int 0x13
        pop ax
        stc
.r:
        ret

; la lógica BX del manejador en la física AL
mapa:
        mov ah, 0x44
        mov dx, [hnd]
        int 0x67
        ret

; ES:DI (1 KB) igual que la referencia? ZF
igual:
        push ds
        mov si, refb
        mov cx, 0x400
        repe cmpsb
        pop ds
        ret

; VDS 8103h de 1 KB en marco:AX con las marcas DX -> CF, AL = error
vds:
        mov dword [dds+0], 0x400
        movzx eax, ax
        mov [dds+4], eax
        mov ax, [marco]
        mov [dds+8], ax
        mov word [dds+0x0A], 0
        push es
        push cs
        pop es
        mov di, dds
        mov ax, 0x8103
        int 0x4B
        pop es
        jc .r
        push ax                     ; bloqueado: se suelta
        push es
        push cs
        pop es
        mov di, dds
        mov ax, 0x8104
        xor dx, dx
        int 0x4B
        pop es
        pop ax
        clc
.r:
        ret

hex4:
        push ax
        mov al, ah
        call hex2
        pop ax
hex2:
        push ax
        shr al, 4
        call hex1
        pop ax
hex1:
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe putc
        add al, 7
putc:
        push ax
        push dx
        mov dl, al
        mov ah, 2
        int 0x21
        pop dx
        pop ax
        ret
puts:
        push ax
.l:
        lodsb
        test al, al
        jz .r
        call putc
        jmp .l
.r:
        pop ax
        ret

m_noems db "DMATEST: no hay EMS", 13, 10, 0
m_r_ok  db "DMATEST R: OK, referencia leida", 13, 10, 0
m_r_f   db "DMATEST R: FALLO, no se lee la disquetera", 13, 10, 0
m_c_ok  db "DMATEST C: OK, en una pagina EMS", 13, 10, 0
m_c_f   db "DMATEST C: FALLO, en una pagina EMS", 13, 10, 0
m_a_sc  db "DMATEST A: FALLO, sin caso (las paginas salen seguidas)", 13, 10, 0
m_a_okd db "DMATEST A: OK, datos enteros en el bufer", 13, 10, 0
m_a_oke db "DMATEST A: OK, tapado, error ", 0
m_a_pis db "DMATEST A: FALLO, pisada otra pagina EMS", 13, 10, 0
m_a_mal db "DMATEST A: FALLO, sin error y los datos en otra parte", 13, 10, 0
m_b_sc  db "DMATEST B: FALLO, sin caso (nada cruza 64 KB en fisica)", 13, 10, 0
m_b_en  db "DMATEST B: cruza 64 KB en fisica en logica:desp ", 0
m_b_okd db "DMATEST B: OK, datos enteros en el bufer", 13, 10, 0
m_b_oke db "DMATEST B: OK, tapado, error ", 0
m_b_mal db "DMATEST B: FALLO, sin error y los datos en otra parte", 13, 10, 0
m_e_ok  db "DMATEST E: OK, la disquetera sigue yendo", 13, 10, 0
m_e_f   db "DMATEST E: FALLO, la disquetera no lee, error ", 0
m_vivo  db "DMATEST: sigue vivo", 13, 10, 0
m_crlf  db 13, 10, 0
marco   dw 0
hnd     dw 0
bpag    dw 0
boff    dw 0
bbuf    dw 0
cfl     db 0
cfle    db 0
dds     times 16 db 0
        align 16
refb    times 0x400 db 0
refb2   times 0x400 db 0
