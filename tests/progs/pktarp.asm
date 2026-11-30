; PKTARP.COM - prueba de un packet driver en INT 60h, solo con tramas cortas:
; driver_info, access_type (ARP, 0806h), get_address, send_pkt de una
; petición ARP a 10.0.2.2 (QEMU) y la respuesta por el receptor; al final
; release_type. Una línea por paso:
;   INFO=OK clase=01 nombre=...   ACCESO=OK h=nnnn   MAC=xxxxxxxxxxxx
;   ENVIO=OK   RESPUESTA=SI|NO de=xxxxxxxxxxxx   SOLTAR=OK
; (Especificación de packet driver de FTP Software, 1.11.)
        org 0x100
        cpu 386
start:
        mov ax, 0x3560
        int 0x21
        lea di, [bx+3]
        mov si, firma
        mov cx, 8
        repe cmpsb
        je .hay
        mov dx, m_nohay
        call puts
        mov ax, 0x4C01
        int 0x21
.hay:
        push cs
        pop es
        ; driver_info
        push ds
        mov ax, 0x01FF
        xor bx, bx
        int 0x60
        mov ax, ds
        pop ds
        jc .e_info
        push ax
        push si
        mov dx, m_info
        call puts
        mov al, ch
        call hex8
        mov dx, m_nombre
        call puts
        pop si
        pop fs
.nl:
        mov al, [fs:si]
        test al, al
        jz .nf
        call putc
        inc si
        jmp .nl
.nf:
        call crlf
        ; access_type: clase 1, cualquier tipo de tarjeta, número 0, ARP
        mov ax, 0x0201
        mov bx, 0xFFFF
        xor dl, dl
        mov si, tipo_arp
        mov cx, 2
        mov di, receptor
        int 0x60
        jc .e_acc
        mov [h], ax
        mov dx, m_acc
        call puts
        mov ax, [h]
        call hex16
        call crlf
        ; get_address
        mov ah, 6
        mov bx, [h]
        mov di, trama+6
        mov cx, 6
        int 0x60
        jc .e_dir
        mov dx, m_mac
        call puts
        mov si, trama+6
        call mac6
        call crlf
        mov si, trama+6
        mov di, trama+22
        mov cx, 6
        rep movsb
        ; send_pkt
        mov ah, 4
        mov si, trama
        mov cx, 42
        int 0x60
        jc .e_env
        mov dx, m_env
        call puts
        ; esperar la respuesta (como mucho 2 s)
        mov ah, 0
        int 0x1A
        mov bx, dx
.esp:
        cmp byte [llego], 0
        jne .si
        sti
        hlt
        mov ah, 0
        int 0x1A
        sub dx, bx
        cmp dx, 36
        jb .esp
        mov dx, m_no
        call puts
        jmp .soltar
.si:
        mov dx, m_si
        call puts
        mov si, rx+6
        call mac6
        call crlf
.soltar:
        mov ah, 3
        mov bx, [h]
        int 0x60
        mov dx, m_soltar_mal
        jc .s
        mov dx, m_soltar
.s:
        call puts
        mov ax, 0x4C00
        int 0x21
.e_info:
        mov dx, m_e_info
        jmp .err
.e_acc:
        mov dx, m_e_acc
        jmp .err
.e_dir:
        mov dx, m_e_dir
        jmp .err
.e_env:
        mov dx, m_e_env
.err:
        call puts
        mov al, dh
        call hex8
        call crlf
        mov ax, 0x4C01
        int 0x21

; el receptor: AX=0 -> ES:DI (sitio para CX octetos); AX=1 -> ya está
receptor:
        test ax, ax
        jnz .listo
        cmp cx, 128
        ja .no
        push cs
        pop es
        mov di, rx
        retf
.no:
        xor di, di
        mov es, di
        retf
.listo:
        cmp word [cs:rx+20], 0x0200 ; ARP de respuesta (opcode 2)
        jne .r
        mov byte [cs:llego], 1
.r:
        retf

mac6:
        mov cx, 6
.l:
        lodsb
        call hex8
        loop .l
        ret
puts:
        push ax
        mov ah, 9
        int 0x21
        pop ax
        ret
putc:
        push dx
        push ax
        mov dl, al
        mov ah, 2
        int 0x21
        pop ax
        pop dx
        ret
crlf:
        mov al, 13
        call putc
        mov al, 10
        jmp putc
hex16:
        push ax
        mov al, ah
        call hex8
        pop ax
hex8:
        push ax
        shr al, 4
        call hex4
        pop ax
hex4:
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:
        jmp putc

firma       db "PKT DRVR"
tipo_arp    db 0x08, 0x06
m_nohay     db "NO HAY packet driver en INT 60h", 13, 10, "$"
m_info      db "INFO=OK clase=$"
m_nombre    db " nombre=$"
m_acc       db "ACCESO=OK h=$"
m_mac       db "MAC=$"
m_env       db "ENVIO=OK", 13, 10, "$"
m_si        db "RESPUESTA=SI de=$"
m_no        db "RESPUESTA=NO", 13, 10, "$"
m_soltar    db "SOLTAR=OK", 13, 10, "$"
m_soltar_mal db "SOLTAR=ERR", 13, 10, "$"
m_e_info    db "INFO=ERR $"
m_e_acc     db "ACCESO=ERR $"
m_e_dir     db "MAC=ERR $"
m_e_env     db "ENVIO=ERR $"
h           dw 0
llego       db 0
trama:
            db 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
            times 6 db 0
            db 0x08, 0x06
            db 0x00, 0x01, 0x08, 0x00, 6, 4, 0x00, 0x01
            times 6 db 0
            db 10, 0, 2, 15
            times 6 db 0
            db 10, 0, 2, 2
rx          times 128 db 0
