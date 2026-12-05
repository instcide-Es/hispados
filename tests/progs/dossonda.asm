; DOSSONDA.COM - (auditoría 05/12/2026, K7 y K8; lo pidió DeepSeek de abogado
; del diablo) los errores que da el DOS en los bordes; se corre igual en
; MS-DOS 6.22 (caja negra, en privado/) y en Hispa-DOS, y se comparan. En la
; carpeta actual (\K8 en un disco con DATOS.DBF, que tiene algo, y con la
; subcarpeta SUB vacía). Apunta en RES2.TXT, una línea por prueba, «nombre=C,XXXX»:
;  md2   39h «A.B.C»                 rd2  (no)            del2  41h «DATOS.DBF.BAK»
;  ff2   4Eh «A.B.C»                 ren2 56h DATOS.DBF -> «D.B.C»
;  sube  3Dh «SUB\..\DATOS.DBF»      l127 3Dh 127 letras («.\» x 59, «DATOS.DBF»)
;  l128  3Dh 128 letras              c132 3Ch 132 letras (recortada sería DATOS.DBF)
;  y, con los handles agotados: s5b 5Bh «DATOS.DBF» (ya existe), s3c 3Ch «A.B.C»
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov di, salida
        mov ah, 39h
        mov dx, n_abc
        int 21h
        mov si, t_md2
        call apunta
        mov ah, 41h
        mov dx, n_dos
        int 21h
        mov si, t_del2
        call apunta
        mov ah, 4Eh
        xor cx, cx
        mov dx, n_abc
        int 21h
        mov si, t_ff2
        call apunta
        push di
        mov ah, 56h
        mov dx, n_datos
        push ds
        pop es
        mov di, n_dbc
        int 21h
        pop di
        mov si, t_ren2
        call apunta
        mov ax, 3D00h
        mov dx, n_sube
        int 21h
        call cierra
        mov si, t_sube
        call apunta
        mov ax, 3D00h
        mov dx, n_127
        int 21h
        call cierra
        mov si, t_l127
        call apunta
        mov ax, 3D00h
        mov dx, n_128
        int 21h
        call cierra
        mov si, t_l128
        call apunta
        ; (antes de agotar los handles, el archivo del resultado)
        mov ah, 3Ch
        xor cx, cx
        mov dx, n_res
        int 21h
        jc .fin
        mov [h_res], ax
        mov ah, 3Ch
        xor cx, cx
        mov dx, n_132
        int 21h
        call cierra
        mov si, t_c132
        call apunta
        ; los handles, agotados
        mov cx, 70
.abre:  push cx
        mov ax, 3D00h
        mov dx, n_datos
        int 21h
        pop cx
        jc .lleno
        loop .abre
.lleno: mov ah, 5Bh
        xor cx, cx
        mov dx, n_datos
        int 21h
        mov si, t_s5b
        call apunta
        mov ah, 3Ch
        xor cx, cx
        mov dx, n_abc
        int 21h
        mov si, t_s3c
        call apunta
        mov ah, 40h
        mov bx, [h_res]
        mov cx, di
        sub cx, salida
        mov dx, salida
        int 21h
.fin:   mov ax, 4C00h                   ; (al acabar, el DOS cierra lo abierto)
        int 21h

; si CF=0 y AX es un handle, lo cierra (sin tocar CF ni AX)
cierra: jc .r
        pushf
        push ax
        push bx
        mov bx, ax
        mov ah, 3Eh
        int 21h
        pop bx
        pop ax
        popf
.r:     ret

; SI = «nombre=», CF y AX de la llamada -> «nombre=C,XXXX\r\n» en DI
apunta: pushf
        push ax
.c:     lodsb
        test al, al
        jz .n
        stosb
        jmp .c
.n:     pop ax
        popf
        mov byte [di], '0'
        jnc .s
        mov byte [di], '1'
.s:     mov byte [di + 1], ','
        add di, 2
        mov cx, 4
.d:     rol ax, 4
        push ax
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe .e
        add al, 7
.e:     stosb
        pop ax
        loop .d
        mov ax, 0A0Dh
        stosw
        ret

n_abc   db "A.B.C", 0
n_dos   db "DATOS.DBF.BAK", 0
n_datos db "DATOS.DBF", 0
n_dbc   db "D.B.C", 0
n_sube  db "SUB\..\DATOS.DBF", 0
n_res   db "RES2.TXT", 0
n_127   times 59 db ".\"
        db "DATOS.DBF", 0
n_128   times 59 db ".\"
        db "DATOS.DBFX", 0
n_132   times 59 db ".\"
        db "DATOS.DBFXXXXX", 0
t_md2   db "md2=", 0
t_del2  db "del2=", 0
t_ff2   db "ff2=", 0
t_ren2  db "ren2=", 0
t_sube  db "sube=", 0
t_l127  db "l127=", 0
t_l128  db "l128=", 0
t_c132  db "c132=", 0
t_s5b   db "s5b=", 0
t_s3c   db "s3c=", 0
h_res   dw 0
salida:
