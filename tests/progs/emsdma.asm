; EMSDMA.COM - (auditoría 02/12/2026, HSPEMM D1) DMA del disquete desde y
; hacia el marco EMS con páginas lógicas NO seguidas: en el marco, la página
; lógica 2 en la física 0 y la 0 en la 1; un búfer de 8 K en marco:3000h
; (cruza de la física 0 a la 1). Escribe 16 sectores en B: (C=3 H=0 S=1)
; desde el búfer, lo borra, los vuelve a leer y compara. Dice:
;   «EMSDMA: escribir AH=nn», «EMSDMA: leer AH=nn», «EMSDMA: igual» o
;   «EMSDMA: distinto en nnnn».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 0x100
        mov ah, 0x41                ; el marco
        int 0x67
        test ah, ah
        jnz near sin_ems
        mov [marco], bx
        mov ah, 0x43                ; 4 páginas
        mov bx, 4
        int 0x67
        test ah, ah
        jnz near sin_ems
        mov [hnd], dx
        mov ax, 0x4400              ; física 0 <- lógica 2
        mov bx, 2
        mov dx, [hnd]
        int 0x67
        mov ax, 0x4401              ; física 1 <- lógica 0
        xor bx, bx
        mov dx, [hnd]
        int 0x67
        ; el patrón
        mov es, [marco]
        mov di, 0x3000
        mov cx, 8192
        xor bx, bx
.p:
        mov al, bl
        mov ah, 7
        mul ah
        add al, 13
        xor al, bh
        stosb
        inc bx
        loop .p
        ; escribir en B:
        mov ax, 0x0310
        mov cx, 0x0301              ; C=3, S=1
        mov dx, 0x0001              ; H=0, B:
        mov bx, 0x3000
        int 0x13
        mov al, ah
        mov si, m_esc
        call dice_ah
        ; borrarlo y leerlo otra vez
        mov di, 0x3000
        mov cx, 8192
        xor al, al
        rep stosb
        mov ax, 0x0210
        mov cx, 0x0301
        mov dx, 0x0001
        mov bx, 0x3000
        int 0x13
        mov al, ah
        mov si, m_lee
        call dice_ah
        ; comparar con el patrón
        mov si, 0x3000
        xor bx, bx
        mov cx, 8192
.c:
        mov al, bl
        mov ah, 7
        mul ah
        add al, 13
        xor al, bh
        cmp al, [es:si]
        jne .mal
        inc si
        inc bx
        loop .c
        mov dx, m_igual
        jmp .fin
.mal:
        mov ax, bx
        mov di, m_dnum
        call hex4
        mov dx, m_dist
.fin:
        push cs
        pop ds
        mov ah, 9
        int 0x21
        mov ah, 0x45                ; soltar
        mov dx, [hnd]
        int 0x67
        mov ax, 0x4C00
        int 0x21
sin_ems:
        mov dx, m_sin
        mov ah, 9
        int 0x21
        mov ax, 0x4C01
        int 0x21
; AL -> «EMSDMA: <SI> AH=nn»
dice_ah:
        push es
        push cs
        pop es
        mov di, si
        add di, 20                  ; (el «??» de «EMSDMA: escribir AH=??»)
        push ax
        shr al, 4
        call nib
        pop ax
        and al, 15
        call nib
        mov dx, si
        mov ah, 9
        int 0x21
        pop es
        ret
nib:
        add al, '0'
        cmp al, '9'
        jbe .n
        add al, 7
.n:
        stosb
        ret
hex4:
        push es
        push cs
        pop es
        mov cx, 4
.h:
        rol ax, 4
        push ax
        and al, 15
        call nib
        pop ax
        loop .h
        pop es
        ret
marco   dw 0
hnd     dw 0
m_esc   db "EMSDMA: escribir AH=??", 13, 10, "$"
m_lee   db "EMSDMA: leer     AH=??", 13, 10, "$"
m_igual db "EMSDMA: igual", 13, 10, "$"
m_dist  db "EMSDMA: distinto en "
m_dnum  db "????", 13, 10, "$"
m_sin   db "EMSDMA: sin EMS", 13, 10, "$"
