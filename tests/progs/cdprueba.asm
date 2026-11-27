; =============================================================================
;  CDPRUEBA.COM - ayuda para la prueba del CD en un equipo real
;  (tools/mkprueba_cd.sh: la memoria USB que compara HSPCD, UDVD2+HSPCDX y
;  UDVD2+SHSUCDX). No sabe de qué CD se trata: elige él los archivos.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;    CDPRUEBA /ELIGE R: X:\CD\ELEGIDO.BAT
;        Busca en R:\ y en sus carpetas de primer nivel (hasta 16) el
;        archivo más grande de hasta 4 MB y uno de texto (TXT, INF, INI...)
;        de hasta 32 KB, y escribe en el .BAT:
;            SET CDF=R:\CARPETA\ARCHIVO.EXT
;            SET CDT=R:\LEEME.TXT          (vacío si no hay ninguno)
;        ERRORLEVEL 1 si no ha encontrado ningún archivo (o no se lee R:).
;    CDPRUEBA /COMPARA A B
;        Lee los dos archivos y los compara octeto a octeto; escribe el
;        tamaño, la suma (CRC-32) de cada uno, lo que ha tardado en leer A
;        (el del CD) y «IGUALES» o dónde difieren. ERRORLEVEL 1 si difieren
;        o no se pueden leer.
;    CDPRUEBA /PANTALLA
;        Escribe lo que hay en la pantalla de texto (lo que dijeron los
;        drivers al arrancar), para dejarlo en el registro.
; =============================================================================
        org 0x100
        cpu 386

MAXCARP     equ 16
MAXTAM      equ 0x400000            ; 4 MB
MAXTXT      equ 32768
TROZO       equ 16384

start:
        cld
        mov ah, 0x1A                ; la DTA, nuestra
        mov dx, dta
        int 0x21
        mov si, 0x81
        call salta
        lodsb
        cmp al, '/'
        jne uso
        lodsb
        and al, 0xDF
        mov bl, al
.resto:                             ; el resto de la palabra
        lodsb
        cmp al, ' '
        ja .resto
        dec si
        cmp bl, 'E'
        je elige
        cmp bl, 'C'
        je compara
        cmp bl, 'P'
        je pantalla
uso:
        mov dx, m_uso
        call puts
        mov ax, 0x4C02
        int 0x21

; SI -> salta espacios
salta:
        cmp byte [si], ' '
        je .s
        cmp byte [si], 9
        jne .r
.s:     inc si
        jmp salta
.r:     ret

; SI -> copia una palabra a DI (ASCIIZ, en mayúsculas); CF si no hay
palabra:
        call salta
        cmp byte [si], ' '
        jbe .no
.c:     lodsb
        cmp al, ' '
        jbe .f
        cmp al, 'a'
        jb .m
        cmp al, 'z'
        ja .m
        sub al, 32
.m:     stosb
        jmp .c
.f:     dec si
        mov byte [di], 0
        clc
        ret
.no:    stc
        ret

; =============================================================================
;  /ELIGE
; =============================================================================
elige:
        mov di, letra
        call palabra
        jc uso
        mov di, salida
        call palabra
        jc uso
        mov al, [letra]
        mov [raiz], al
        mov [carpeta], al
        mov word [carpeta+1], 0x5C3A  ; «:\»
        ; la raíz: archivos y carpetas
        mov byte [enraiz], 1
        mov word [prefijo], 3       ; «R:\»
        mov si, raiz
        call busca
        mov byte [enraiz], 0
        ; las carpetas, si falta algo
        xor bx, bx
.carp:
        cmp bx, [ncarp]
        jae .fin
        push bx
        ; carpeta = «R:\NOMBRE\*.*»
        mov di, carpeta + 3
        imul si, bx, 13
        add si, carpetas
.cc:    lodsb
        test al, al
        jz .ccf
        stosb
        jmp .cc
.ccf:   mov al, '\'
        stosb
        mov ax, di
        sub ax, carpeta
        mov [prefijo], ax
        mov si, comodin
        mov cx, 4
        rep movsb
        mov si, carpeta
        call busca
        pop bx
        inc bx
        jmp .carp
.fin:
        ; escribir el .BAT
        mov ah, 0x3C
        xor cx, cx
        mov dx, salida
        int 0x21
        jc .nobat
        mov [h1], ax
        mov si, m_setf
        call fputs
        mov si, mejor
        call fputs
        mov si, m_fcrlf
        call fputs
        mov si, m_sett
        call fputs
        mov si, texto
        call fputs
        mov si, m_fcrlf
        call fputs
        mov ah, 0x3E
        mov bx, [h1]
        int 0x21
        ; lo elegido, a la pantalla (o al registro)
        mov dx, m_elegf
        call puts
        cmp byte [mejor], 0
        je .nada
        mov si, mejor
        call putz
        mov dx, m_parab
        call puts
        mov eax, [mejor_tam]
        call dec32
        mov dx, m_octetos
        call puts
        jmp .t
.nada:
        mov dx, m_ninguno
        call puts
.t:
        mov dx, m_elegt
        call puts
        cmp byte [texto], 0
        je .nadat
        mov si, texto
        call putz
        mov dx, m_crlf
        call puts
        jmp .vistos
.nadat:
        mov dx, m_ninguno
        call puts
.vistos:
        mov dx, m_vistos
        call puts
        mov eax, [vistos]
        call dec32
        mov dx, m_vistos2
        call puts
        movzx eax, word [ncarp]
        call dec32
        mov dx, m_crlf
        call puts
        cmp byte [mejor], 0
        je .err1
        mov ax, 0x4C00
        int 0x21
.nobat:
        mov dx, m_nobat
        call puts
.err1:
        mov ax, 0x4C01
        int 0x21

; SI = patrón (ASCIIZ); [prefijo] = largo de la carpeta (con su «\»)
busca:
        mov dx, si
        mov [patron], si
        mov ah, 0x4E
        mov cx, 0x17                ; archivos, ocultos, de sistema y carpetas
        int 0x21
        jc .r
.uno:
        cmp byte [dta+0x1E], '.'
        je .sig
        test byte [dta+0x15], 0x10
        jz .arch
        ; una carpeta (solo en la raíz)
        cmp byte [enraiz], 0
        je .sig
        mov bx, [ncarp]
        cmp bx, MAXCARP
        jae .sig
        imul di, bx, 13
        add di, carpetas
        mov si, dta + 0x1E
        mov cx, 13
        rep movsb
        inc word [ncarp]
        jmp .sig
.arch:
        test byte [dta+0x15], 0x08  ; (la etiqueta del volumen)
        jnz .sig
        inc dword [vistos]
        mov eax, [dta+0x1A]
        test eax, eax
        jz .sig
        ; ¿de texto?
        cmp byte [texto], 0
        jne .bin
        cmp eax, MAXTXT
        ja .bin
        call es_texto
        jne .bin
        mov di, texto
        call ruta
.bin:
        mov eax, [dta+0x1A]
        cmp eax, MAXTAM
        ja .sig
        cmp eax, [mejor_tam]
        jbe .sig
        mov [mejor_tam], eax
        mov di, mejor
        call ruta
.sig:
        mov ah, 0x4F
        int 0x21
        jnc .uno
.r:     ret

; DI <- carpeta (los [prefijo] primeros del patrón) + nombre de la DTA
ruta:
        mov si, [patron]
        mov cx, [prefijo]
        rep movsb
        mov si, dta + 0x1E
.c:     lodsb
        stosb
        test al, al
        jnz .c
        ret

; ¿el nombre de la DTA es de un archivo de texto? ZF=1 si sí
es_texto:
        mov si, dta + 0x1E
.p:     lodsb
        test al, al
        jz .no
        cmp al, '.'
        jne .p
        mov bx, exts
.e:     cmp byte [bx], 0
        je .no
        mov eax, [si]               ; la extensión y su 0
        and eax, 0x00FFFFFF
        cmp eax, [bx]
        je .si
        cmp ax, [bx]                ; las de dos letras (y su 0)
        jne .sig
        cmp byte [si+2], 0
        jne .sig
        cmp byte [bx+2], 0
        je .si
.sig:   add bx, 4
        jmp .e
.si:    cmp al, al
        ret
.no:    or al, 1
        ret

; =============================================================================
;  /COMPARA
; =============================================================================
compara:
        mov di, nombre_a
        call palabra
        jc uso
        mov di, nombre_b
        call palabra
        jc uso
        mov ax, 0x3D00
        mov dx, nombre_a
        int 0x21
        jc .noa
        mov [h1], ax
        mov ax, 0x3D00
        mov dx, nombre_b
        int 0x21
        jc .nob
        mov [h2], ax
        mov eax, 0xFFFFFFFF
        mov [crc_a], eax
        mov [crc_b], eax
.lee:
        ; un trozo de A, cronometrado
        push ds
        xor ax, ax
        mov ds, ax
        mov eax, [0x46C]
        pop ds
        mov [t0], eax
        mov ah, 0x3F
        mov bx, [h1]
        mov cx, TROZO
        mov dx, buf_a
        int 0x21
        jc .erra
        mov [n_a], ax
        push ds
        xor dx, dx
        mov ds, dx
        mov edx, [0x46C]
        pop ds
        sub edx, [t0]
        add [ticks], edx
        mov ah, 0x3F
        mov bx, [h2]
        mov cx, TROZO
        mov dx, buf_b
        int 0x21
        jc .errb
        mov [n_b], ax
        ; las sumas
        mov si, buf_a
        mov cx, [n_a]
        mov eax, [crc_a]
        call crc32
        mov [crc_a], eax
        mov si, buf_b
        mov cx, [n_b]
        mov eax, [crc_b]
        call crc32
        mov [crc_b], eax
        ; comparar (lo que tengan los dos)
        cmp byte [distinto], 0
        jne .cuenta
        mov cx, [n_a]
        cmp cx, [n_b]
        jbe .cmp
        mov cx, [n_b]
.cmp:
        mov si, buf_a
        mov di, buf_b
        jcxz .igu
        push cx
        repe cmpsb
        pop dx
        je .igu
        mov byte [distinto], 1
        sub dx, cx                  ; (DX-CX = posición + 1)
        dec dx
        movzx edx, dx
        add edx, [tam_a]
        mov [donde], edx
        jmp .cuenta
.igu:
        mov ax, [n_a]
        cmp ax, [n_b]
        je .cuenta
        mov byte [distinto], 2      ; uno se acaba antes
.cuenta:
        movzx eax, word [n_a]
        add [tam_a], eax
        movzx eax, word [n_b]
        add [tam_b], eax
        mov ax, [n_a]
        or ax, [n_b]
        jnz .lee
        ; el informe
        mov dx, m_a
        call puts
        mov si, nombre_a
        mov eax, [tam_a]
        mov edx, [crc_a]
        call linea
        mov dx, m_leido
        call puts
        call velocidad
        mov dx, m_b
        call puts
        mov si, nombre_b
        mov eax, [tam_b]
        mov edx, [crc_b]
        call linea
        cmp byte [distinto], 0
        jne .dist
        mov dx, m_iguales
        call puts
        mov ax, 0x4C00
        int 0x21
.dist:
        cmp byte [distinto], 2
        je .largo
        mov dx, m_distintos
        call puts
        mov eax, [donde]
        call dec32
        mov dx, m_crlf
        call puts
        jmp .e1
.largo:
        mov dx, m_largo
        call puts
        jmp .e1
.noa:
        mov dx, m_noa
        jmp .m
.nob:
        mov dx, m_nob
        jmp .m
.erra:
        mov dx, m_erra
        jmp .m
.errb:
        mov dx, m_errb
.m:     call puts
.e1:    mov ax, 0x4C01
        int 0x21

; «nombre: N octetos, CRC-32 XXXXXXXX»  (SI nombre, EAX tamaño, EDX crc)
linea:
        push edx
        push eax
        call putz
        mov dx, m_dos
        call puts
        pop eax
        call dec32
        mov dx, m_octcrc
        call puts
        pop eax
        not eax
        call hex32
        mov dx, m_crlf
        jmp puts

; «  leído en N,N s (K KB/s)»
velocidad:
        mov eax, [ticks]
        test eax, eax
        jnz .t
        mov dx, m_rapido
        jmp puts
.t:
        ; décimas de segundo = ticks * 10 / 18,2 = ticks * 100 / 182
        imul eax, eax, 100
        xor edx, edx
        mov ecx, 182
        div ecx
        push eax
        xor edx, edx
        mov ecx, 10
        div ecx
        push edx
        call dec32
        mov al, ','
        call putc
        pop eax
        add al, '0'
        call putc
        mov dx, m_seg
        call puts
        ; KB/s = (tamaño / 1024) * 182 / (ticks * 10)
        mov eax, [tam_a]
        shr eax, 10
        imul eax, eax, 182
        mov ecx, [ticks]
        imul ecx, ecx, 10
        xor edx, edx
        div ecx
        call dec32
        mov dx, m_kbs
        call puts
        pop eax
        ret

; EAX = crc, DS:SI datos, CX cuántos -> EAX
crc32:
        jcxz .r
.o:     xor al, [si]
        inc si
        push cx
        mov cx, 8
.b:     shr eax, 1
        jnc .n
        xor eax, 0xEDB88320
.n:     loop .b
        pop cx
        loop .o
.r:     ret

; =============================================================================
;  /PANTALLA: la pantalla de texto (B800h; filas y columnas de la BIOS)
; =============================================================================
pantalla:
        push ds
        xor ax, ax
        mov ds, ax
        mov cx, [0x44A]             ; columnas
        mov al, [0x484]             ; filas - 1
        pop ds
        cmp cx, 40
        jb .c80
        cmp cx, 132
        jbe .cok
.c80:   mov cx, 80
.cok:   mov [cols], cx
        inc al
        cmp al, 25
        jb .f25
        cmp al, 60
        jbe .fok
.f25:   mov al, 25
.fok:   xor ah, ah
        mov [filas], ax
        ; la última fila con algo. La pantalla, en B800h; con HispaBIOS
        ; (equipos UEFI) está en otro sitio: INT 10h AH=FEh (como en
        ; TopView) da ES:DI; las BIOS que no la tienen no tocan ES:DI.
        push ax
        mov ax, 0xB800
        mov es, ax
        xor di, di
        mov ah, 0xFE
        int 0x10
        mov [pbase], di
        pop ax
        mov bx, [filas]
.ult:   test bx, bx
        jz .fin
        dec bx
        call fila
        test cx, cx
        jz .ult
        inc bx
        mov [filas], bx
        xor bx, bx
.l:     cmp bx, [filas]
        jae .fin
        call fila                   ; -> lin_pant, CX caracteres
        mov di, cx
        mov word [lin_pant+di], 0x0A0D
        add cx, 2
        mov ah, 0x40
        push bx
        mov bx, 1
        mov dx, lin_pant
        int 0x21
        pop bx
        inc bx
        jmp .l
.fin:   mov ax, 0x4C00
        int 0x21
; BX = fila -> [lin_pant] sus caracteres sin los espacios del final, CX cuántos
fila:
        push bx
        mov ax, [cols]
        mul bx
        shl ax, 1
        add ax, [pbase]
        mov si, ax
        mov cx, [cols]
        xor di, di
        xor dx, dx                  ; el largo sin espacios al final
.c:     mov al, [es:si]
        add si, 2
        cmp al, 0
        jne .n
        mov al, ' '
.n:     mov [lin_pant+di], al
        inc di
        cmp al, ' '
        je .e
        mov dx, di
.e:     loop .c
        mov cx, dx
        pop bx
        ret

; =============================================================================
;  salida
; =============================================================================
; SI = ASCIIZ -> al archivo [h1]
fputs:
        mov dx, si
        xor cx, cx
.l:     cmp byte [si], 0
        je .w
        inc si
        inc cx
        jmp .l
.w:     jcxz .r
        mov ah, 0x40
        mov bx, [h1]
        int 0x21
.r:     ret
; SI = ASCIIZ -> pantalla
putz:
        lodsb
        test al, al
        jz .r
        call putc
        jmp putz
.r:     ret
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
        mov ah, 9
        int 0x21
        pop ax
        ret
; EAX en decimal, con puntos de millar
dec32:
        push ebx
        push ecx
        push edx
        mov ebx, 10
        xor cx, cx
.d:     xor edx, edx
        div ebx
        push dx
        inc cx
        test eax, eax
        jnz .d
.p:     pop ax
        add al, '0'
        call putc
        dec cx
        jz .f
        mov ax, cx
        push cx
        mov cl, 3
        div cl
        pop cx
        test ah, ah
        jnz .p
        mov al, '.'
        call putc
        jmp .p
.f:     pop edx
        pop ecx
        pop ebx
        ret
hex32:
        push eax
        shr eax, 16
        call hex16
        pop eax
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
.p:     jmp putc

m_uso       db "Uso: CDPRUEBA /ELIGE R: X:\CD\ELEGIDO.BAT", 13, 10
            db "     CDPRUEBA /COMPARA ARCHIVO-DEL-CD COPIA", 13, 10
            db "     CDPRUEBA /PANTALLA", 13, 10, "$"
m_setf      db "SET CDF=", 0
m_sett      db "SET CDT=", 0
m_crlf      db 13, 10, "$"
m_fcrlf     db 13, 10, 0
m_elegf     db "Archivo elegido para COPY: $"
m_elegt     db "Archivo de texto para TYPE: $"
m_parab     db " ($"
m_octetos   db " octetos)", 13, 10, "$"
m_ninguno   db "(ninguno)", 13, 10, "$"
m_vistos    db "Archivos vistos: $"
m_vistos2   db "; carpetas en la raíz: $"
m_nobat     db "CDPRUEBA: no se puede escribir el .BAT", 13, 10, "$"
m_a         db "CD:    $"
m_b         db "Copia: $"
m_dos       db ": $"
m_octcrc    db " octetos, CRC-32 $"
m_leido     db "       leído en $"
m_rapido    db "menos de 0,1 s", 13, 10, "$"
m_seg       db " s ($"
m_kbs       db " KB/s)", 13, 10, "$"
m_iguales   db "IGUALES: la copia es idéntica al archivo del CD", 13, 10, "$"
m_distintos db "DISTINTOS: difieren en el octeto $"
m_largo     db "DISTINTOS: no tienen el mismo largo", 13, 10, "$"
m_noa       db "CDPRUEBA: no se puede abrir el archivo del CD", 13, 10, "$"
m_nob       db "CDPRUEBA: no se puede abrir la copia", 13, 10, "$"
m_erra      db "CDPRUEBA: error al leer el archivo del CD", 13, 10, "$"
m_errb      db "CDPRUEBA: error al leer la copia", 13, 10, "$"
comodin     db "*.*", 0
; extensiones de texto (3 letras y 0, o 2 letras y dos 0)
exts        db "TXT", 0, "INF", 0, "INI", 0, "DIZ", 0, "NFO", 0, "DOC", 0
            db "HTM", 0, "BAT", 0, "1ST", 0, "ME", 0, 0, "LOG", 0, "CFG", 0
            db "LST", 0, "CSV", 0, "XML", 0, "TOC", 0, 0
raiz        db "R:\*.*", 0
mejor_tam   dd 0
vistos      dd 0
ncarp       dw 0
mejor       db 0
            times 79 db 0
texto       db 0
            times 79 db 0
distinto    db 0
tam_a       dd 0
tam_b       dd 0
ticks       dd 0

section .bss
letra       resb 80
salida      resb 80
carpeta     resb 40
nombre_a    resb 80
nombre_b    resb 80
carpetas    resb MAXCARP*13
dta         resb 128
patron      resw 1
prefijo     resw 1
enraiz      resb 1
h1          resw 1
h2          resw 1
n_a         resw 1
n_b         resw 1
crc_a       resd 1
crc_b       resd 1
donde       resd 1
t0          resd 1
cols        resw 1
pbase       resw 1
filas       resw 1
lin_pant       resb 140
            alignb 16
buf_a       resb TROZO
buf_b       resb TROZO
