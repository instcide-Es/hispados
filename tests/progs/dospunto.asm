; DOSPUNTO.COM - (auditoría 05/12/2026, K8) un nombre con dos puntos y una
; ruta de más de 127. En la carpeta actual, con DATOS.DBF que ya tiene algo:
;  1) 3Ch «DATOS.DBF.BAK»: CF y AX; si abre, escribe «nuevo» y cierra
;  2) 3Dh «DATOS.DBF.BAK» (abrir): CF y AX
;  3) 3Ch «A.B.C»: CF y AX
;  4) 3Dh «.\» x 63 y «DAT» (129): recortada a 127 sería «...\D», que existe
;     (MS-DOS 6.22 no la recorta: error 2; Hispa-DOS, error 3)
;  5) 3Ch con la misma: tampoco puede vaciar D
; Lo apunta en RES.TXT: «crear=C,XXXX abrir=C,XXXX abc=C,XXXX largo=C,XXXX clargo=C,XXXX».
; (MS-DOS 6.22, probado como caja negra: crear, abrir y abc, error 2.)
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov ah, 3Ch
        xor cx, cx
        mov dx, n_dos
        int 21h
        mov di, r1
        call apunta
        jc .s1
        mov bx, ax
        mov ah, 40h
        mov cx, 5
        mov dx, nuevo
        int 21h
        mov ah, 3Eh
        int 21h
.s1:    mov ax, 3D00h
        mov dx, n_dos
        int 21h
        mov di, r2
        call apunta
        jc .s2
        mov bx, ax
        mov ah, 3Eh
        int 21h
.s2:    mov ah, 3Ch
        xor cx, cx
        mov dx, n_abc
        int 21h
        mov di, r3
        call apunta
        jc .s3
        mov bx, ax
        mov ah, 3Eh
        int 21h
.s3:    mov ax, 3D00h
        mov dx, n_largo
        int 21h
        mov di, r4
        call apunta
        jc .s4
        mov bx, ax
        mov ah, 3Eh
        int 21h
.s4:    mov ah, 3Ch
        xor cx, cx
        mov dx, n_largo
        int 21h
        mov di, r5
        call apunta
        jc .s5
        mov bx, ax
        mov ah, 3Eh
        int 21h
.s5:    mov ah, 3Ch
        xor cx, cx
        mov dx, n_res
        int 21h
        jc .fin
        mov bx, ax
        mov ah, 40h
        mov cx, fin_txt - txt
        mov dx, txt
        int 21h
        mov ah, 3Eh
        int 21h
.fin:   mov ax, 4C00h
        int 21h

apunta: mov byte [di], '0'
        jnc .s
        mov byte [di], '1'
.s:     add di, 2
        mov cx, 4
.d:     rol ax, 4
        push ax
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe .c
        add al, 7
.c:     mov [di], al
        inc di
        pop ax
        loop .d
        ret

n_dos   db "DATOS.DBF.BAK", 0
n_abc   db "A.B.C", 0
n_res   db "RES.TXT", 0
n_largo times 63 db ".\"
        db "DAT", 0
nuevo   db "nuevo"
txt     db "crear="
r1      db "C,XXXX abrir="
r2      db "C,XXXX abc="
r3      db "C,XXXX largo="
r4      db "C,XXXX clargo="
r5      db "C,XXXX", 13, 10
fin_txt:
