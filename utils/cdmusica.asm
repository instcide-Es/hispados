; =============================================================================
;  CDMUSICA.COM - el reproductor de CD de música de Hispa-DOS (y de WAV)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  CDMUSICA [R:] [/DIGITAL | /ANALOGICA] [/PISTA:n]
;  CDMUSICA archivo.WAV
;  CDMUSICA /DIAG [/LOG:archivo]   prueba el lector: lo que es, las pistas,
;                                  las dos formas de tocar (pregunta si ha
;                                  sonado) y lo apunta en el archivo
;  CDMUSICA /PRUEBA /PISTA:n /SEGUNDOS:s [/DIGITAL|/ANALOGICA] [/LOG:a]
;                                  (para las pruebas) toca s segundos y sale
;
;  El CD, por la interfaz de MSCDEX (INT 2Fh, AX=1510h: lo da HSPCD 0.2, o
;  cualquier MSCDEX): la tabla de las pistas (IOCTL 10 y 11), el modelo del
;  lector (IOCTL 5), y dos formas de tocar:
;   - la ANALÓGICA: el lector toca él (PLAY AUDIO) y el sonido sale por su
;     salida de auriculares o por el cable que va a la tarjeta de sonido (en
;     los PC de los 90); el canal Q dice por dónde va;
;   - la DIGITAL (la extracción digital): se leen los sectores de sonido tal
;     cual (READ LONG en crudo, 2352 octetos: 588 tramas de 16 bits en
;     estéreo a 44.100 Hz) y se mandan a la tarjeta de sonido con HSPSND
;     (INT 2Fh AX=D700h: Sound Blaster, AC'97 o HD Audio). Es la que vale en
;     los portátiles y los PC de hoy, que no llevan ese cable.
;  Sin /DIGITAL ni /ANALOGICA elige sola y dice por qué: con HD Audio o
;  AC'97, la digital; con una Sound Blaster o sin HSPSND, la analógica; si
;  la elegida no va (el lector no la tiene), la otra.
;  Las teclas: flechas arriba y abajo (elegir), Intro (tocar la elegida),
;  Espacio (pausa), N y P o flechas a los lados (siguiente y anterior), S
;  (parar), + y - (volumen), D y A (cambiar a digital o analógica), Esc
;  (salir).
; =============================================================================
        cpu 386
        bits 16
        org 0x100

SECVEZ      equ 4                   ; sectores por vez en la forma digital (2.352 tramas)
TROZO       equ 8192                ; lo que se manda a HSPSND de una vez: 2.048 tramas. HSPSND
                                    ; rellena de silencio el último búfer de cada llamada (los
                                    ; de HD Audio y AC'97 son de 2.048 tramas; los de la Sound
                                    ; Blaster 16, de 1.024): solo trozos enteros, o se oyen huecos
F_DIG       equ 1
F_ANA       equ 2

start:
        mov sp, pila_fin
        cld
        ; lo de .bss, a cero (el DOS no lo limpia: con basura, wavname o
        ; logname parecían puestos)
        mov di, bss_ini
        mov cx, bss_fin - bss_ini
        xor al, al
        rep stosb
        call args
        cmp byte [wavname], 0
        jne wav_main
        mov si, msg_titulo
        call puts
        call busca_cd
        jc fin_mal
        call lee_toc
        jc .sin_toc
        call busca_snd
        call elige
        cmp byte [o_diag], 0
        jne diag
        cmp byte [o_prueba], 0
        jne prueba
        jmp ui
.sin_toc:
        mov si, msg_sintoc
        call puts
        jmp fin_mal

fin_bien:
        call log_cierra
        mov ax, 0x4C00
        int 0x21
fin_mal:
        call log_cierra
        mov ax, 0x4C01
        int 0x21

; ============================================================== argumentos
args:
        ; (el final, por el largo de 80h: desde un .BAT la línea no siempre
        ; acaba en CR)
        movzx ax, byte [0x80]
        add ax, 0x81
        mov [fin_args], ax
        mov bx, ax
        mov byte [bx], 13
        mov si, 0x81
.l:
        cmp si, [fin_args]
        jae .r
        lodsb
        cmp al, 13
        je .r
        cmp al, ' '
        jbe .l
        cmp al, '/'
        je .op
        ; ¿una letra («R:»)?
        cmp byte [si], ':'
        jne .arch
        cmp byte [si+1], ' '
        ja .arch
        call mayus
        sub al, 'A'
        mov [o_letra], al
        mov byte [o_hay_letra], 1
        inc si
        jmp .l
.arch:
        ; un archivo (el WAV)
        dec si
        mov di, wavname
.a:
        lodsb
        cmp al, ' '
        jbe .ae
        stosb
        jmp .a
.ae:
        dec si
        mov byte [di], 0
        jmp .l
.op:
        call palabra                ; -> opal (en mayúsculas)
        mov di, opal
        mov bx, ops
.c:
        mov dx, [bx]
        test dx, dx
        jz .l                       ; (desconocida: nada)
        push si
        push di
        mov si, dx
.cc:
        mov al, [si]
        test al, al
        jz .igual
        cmp al, [di]
        jne .no
        inc si
        inc di
        jmp .cc
.igual:
        mov al, [di]
        pop di
        pop si
        call [bx+2]
        jmp .l
.no:
        pop di
        pop si
        add bx, 4
        jmp .c
.r:
        ret
; la palabra de la opción (hasta espacio, ':' incluido) -> opal; el valor
; detrás de ':' queda en SI
palabra:
        mov di, opal
.l:
        lodsb
        cmp al, ' '
        jbe .f
        call mayus
        stosb
        cmp al, ':'
        jne .l
        mov byte [di], 0
        ret
.f:
        dec si
        mov byte [di], 0
        ret
op_dig:
        mov byte [o_forma], F_DIG
        ret
op_ana:
        mov byte [o_forma], F_ANA
        ret
op_diag:
        mov byte [o_diag], 1
        ret
op_prueba:
        mov byte [o_prueba], 1
        ret
op_pista:
        call num
        mov [o_pista], al
        ret
op_seg:
        call num
        mov [o_seg], ax
        ret
op_log:
        mov di, logname
.l:
        lodsb
        cmp al, ' '
        jbe .f
        stosb
        jmp .l
.f:
        dec si
        mov byte [di], 0
        ret
num:
        xor ax, ax
.l:
        mov bl, [si]
        sub bl, '0'
        jb .r
        cmp bl, 9
        ja .r
        imul ax, ax, 10
        movzx bx, bl
        add ax, bx
        inc si
        jmp .l
.r:
        ret
mayus:
        cmp al, 'a'
        jb .r
        cmp al, 'z'
        ja .r
        sub al, 32
.r:
        ret

ops         dw k_dig, op_dig, k_ana, op_ana, k_ana2, op_ana, k_diag, op_diag, k_pru, op_prueba
            dw k_pista, op_pista, k_seg, op_seg, k_log, op_log, 0
k_dig       db "DIGITAL", 0
k_ana       db "ANALOGICA", 0
k_ana2      db "ANALOGICO", 0
k_diag      db "DIAG", 0
k_pru       db "PRUEBA", 0
k_pista     db "PISTA:", 0
k_seg       db "SEGUNDOS:", 0
k_log       db "LOG:", 0

; ============================================================== el CD (MSCDEX)
busca_cd:
        mov ax, 0x1500
        xor bx, bx
        int 0x2F
        test bx, bx
        jnz .hay
        mov si, msg_sincd
        call puts
        stc
        ret
.hay:
        cmp byte [o_hay_letra], 0
        jne .l
        mov [o_letra], cl
.l:
        mov ax, 0x150B
        movzx cx, byte [o_letra]
        int 0x2F
        cmp bx, 0xADAD
        jne .nole
        test ax, ax
        jz .nole
        ; el modelo (IOCTL 5: los octetos del lector)
        mov byte [blq], 5
        mov cx, 42
        call ioctl_in
        jc .sm
        movzx cx, byte [blq+1]
        cmp cx, 40
        jbe .m
        mov cx, 40
.m:
        mov si, blq + 2
        mov di, modelo
        rep movsb
        mov byte [di], 0
.sm:
        clc
        ret
.nole:
        mov si, msg_noescd
        call puts
        stc
        ret

; petición por INT 2Fh AX=1510h: [peticion] ya llena con su largo y orden
; -> AX = estado, CF si error
mscdex:
        push bx
        push cx
        push es
        mov word [peticion+3], 0
        push cs
        pop es
        mov bx, peticion
        movzx cx, byte [o_letra]
        mov ax, 0x1510
        int 0x2F
        mov ax, [peticion+3]
        mov [estado], ax
        pop es
        pop cx
        pop bx
        test ah, 0x80
        jz .r
        stc
.r:
        ret
; IOCTL de entrada / de salida del bloque blq, CX octetos
ioctl_in:
        mov al, 3
        jmp ioctl
ioctl_out:
        mov al, 12
ioctl:
        call pet_limpia
        mov byte [peticion], 0x1A
        mov [peticion+2], al
        mov word [peticion+0x0E], blq
        mov [peticion+0x10], cs
        mov [peticion+0x12], cx
        jmp mscdex
pet_limpia:
        push di
        push ax
        push cx
        mov di, peticion
        mov cx, 32
        xor al, al
        rep stosb
        pop cx
        pop ax
        pop di
        ret

; la tabla: pistas y dónde empieza cada una (LBA)
lee_toc:
        mov byte [blq], 10
        mov cx, 7
        call ioctl_in
        jc .r
        mov al, [blq+1]
        mov [primera], al
        mov al, [blq+2]
        mov [ultima], al
        mov eax, [blq+3]
        call rb_lba
        mov [final], eax
        movzx cx, byte [primera]
.p:
        cmp cl, [ultima]
        ja .ok
        mov byte [blq], 11
        mov [blq+1], cl
        push cx
        mov cx, 7
        call ioctl_in
        pop cx
        jc .r
        mov eax, [blq+2]
        call rb_lba
        movzx bx, cl
        shl bx, 2
        mov [inicio+bx], eax
        movzx bx, cl
        mov al, [blq+6]
        mov [control+bx], al
        inc cx
        jmp .p
.ok:
        movzx bx, byte [ultima]
        inc bx
        shl bx, 2
        mov eax, [final]
        mov [inicio+bx], eax
        clc
.r:
        ret
; EAX Red Book -> LBA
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
; ¿es de sonido la pista AL? (ZF = 1 sí)
de_sonido:
        movzx bx, al
        test byte [control+bx], 0x40
        ret
; los sectores de la pista AL -> EAX
sectores:
        movzx bx, al
        shl bx, 2
        mov eax, [inicio+bx+4]
        sub eax, [inicio+bx]
        ret

; ---- tocar por la salida analógica ----
; desde EAX (LBA) hasta el final del disco -> CF si no
ana_toca:
        call pet_limpia
        mov byte [peticion], 0x16
        mov byte [peticion+2], 132
        mov byte [peticion+0x0D], 0
        mov [peticion+0x0E], eax
        mov edx, [final]
        sub edx, eax
        mov [peticion+0x12], edx
        jmp mscdex
ana_para:
        call pet_limpia
        mov byte [peticion], 0x0D
        mov byte [peticion+2], 133
        jmp mscdex
ana_sigue:
        call pet_limpia
        mov byte [peticion], 0x0D
        mov byte [peticion+2], 136
        jmp mscdex
; el canal Q -> q_pista (binaria), q_lba (absoluto); CF si no
; Se comprueba: la pista tiene que existir y el sector caer dentro de ella
; (si no, con lo que lleva de la pista); si nada cuadra, CF (y otra vez,
; hasta 3, por si el lector aún no tenía el canal Q de la posición)
ana_donde:
        mov byte [q_veces], 3
        mov byte [q_rel], 0
.otra:
        mov byte [blq], 12
        mov cx, 11
        call ioctl_in
        jc .r
        mov al, [blq+2]             ; BCD
        mov ah, al
        shr ah, 4
        and al, 15
        aad
        mov [q_pista], al
        cmp al, [primera]
        jb .mal
        cmp al, [ultima]
        ja .mal
        movzx eax, byte [blq+8]
        imul eax, eax, 4500
        movzx ecx, byte [blq+9]
        imul ecx, ecx, 75
        add eax, ecx
        movzx ecx, byte [blq+10]
        add eax, ecx
        sub eax, 150
        mov [q_lba], eax
        movzx bx, byte [q_pista]
        shl bx, 2
        cmp eax, [inicio+bx]
        jb .rel
        cmp eax, [inicio+bx+4]
        jb .bien
.rel:
        ; con lo que lleva de la pista (blq+4: M, S, F)
        movzx eax, byte [blq+4]
        imul eax, eax, 4500
        movzx ecx, byte [blq+5]
        imul ecx, ecx, 75
        add eax, ecx
        movzx ecx, byte [blq+6]
        add eax, ecx
        add eax, [inicio+bx]
        cmp eax, [inicio+bx+4]
        jae .mal
        mov [q_lba], eax
        mov byte [q_rel], 1
.bien:
        clc
.r:
        ret
.mal:
        dec byte [q_veces]
        jz .no
        mov cx, 2
        call espera_tics
        jmp .otra
.no:
        stc
        ret
; el volumen del lector: AL = 0..100 %
ana_vol:
        movzx ax, al
        imul ax, ax, 255
        mov bl, 100
        div bl
        mov byte [blq], 3
        mov byte [blq+1], 0
        mov [blq+2], al
        mov byte [blq+3], 1
        mov [blq+4], al
        mov word [blq+5], 2
        mov word [blq+7], 3
        mov cx, 9
        call ioctl_out
        ret

; ---- la forma digital ----
; READ LONG en crudo: CX sectores desde EAX (LBA) a pcm -> CF si no
dig_lee:
        call pet_limpia
        mov byte [peticion], 0x1B
        mov byte [peticion+2], 128
        mov byte [peticion+0x0D], 0
        push ax
        mov ax, pcm
        add ax, [pend]
        mov [peticion+0x0E], ax
        pop ax
        mov [peticion+0x10], cs
        mov [peticion+0x12], cx
        mov [peticion+0x14], eax
        mov byte [peticion+0x18], 1
        jmp mscdex
; [pend] octetos más en pcm (tras dig_lee de CX sectores); manda los trozos
; enteros que haya y deja el resto al principio
dig_junta:
        push cx
        imul cx, cx, 2352
        add [pend], cx
.l:
        cmp word [pend], TROZO
        jb .r
        mov cx, TROZO
        call snd_manda
        sub word [pend], TROZO
        push si
        push di
        mov si, pcm + TROZO
        mov di, pcm
        mov cx, [pend]
        rep movsb
        pop di
        pop si
        jmp .l
.r:
        pop cx
        ret
; lo que quede (al acabar), aunque no sea un trozo entero
dig_vacia:
        mov cx, [pend]
        jcxz .r
        and cx, ~3
        call snd_manda
.r:
        mov word [pend], 0
        ret

; ============================================================== HSPSND
busca_snd:
        mov byte [snd_tipo], 0
        mov ax, 0xD700
        int 0x2F
        cmp al, 0xFF
        jne .r
        mov [snd], bx
        mov [snd+2], es
        push cs
        pop es
        mov ah, 0
        call far [snd]
        mov [snd_tipo], al
        mov [snd_ver], bx
        push cs
        pop es
.r:
        ret
; ¿cabe otro trozo en la cola? (CF = 0 sí)
snd_cabe:
        cmp word [snd_ver], 3
        jb .si                      ; (sin la función 08h: 01h espera)
        mov ah, 8
        call far [snd]
        cmp al, 2
        jb .no
.si:
        clc
        ret
.no:
        stc
        ret
; manda CX octetos de pcm (44.100 Hz, 16 bits, estéreo)
snd_manda:
        mov si, pcm
        mov dx, 44100
        mov al, 3
        mov ah, 1
        call far [snd]
        ret
snd_para:
        cmp byte [snd_tipo], 0
        je .r
        mov ah, 3
        call far [snd]
.r:
        ret

; ============================================================== elegir la forma
; -> forma (F_DIG / F_ANA) y porque (el texto)
elige:
        mov al, [o_forma]
        test al, al
        jz .sola
        mov [forma], al
        mov word [porque], msg_p_pedida
        cmp al, F_DIG
        jne .r
        cmp byte [snd_tipo], 0
        jne .r
        mov byte [forma], F_ANA
        mov word [porque], msg_p_sinsnd
        ret
.sola:
        mov al, [snd_tipo]
        cmp al, 3
        jae .digital
        mov byte [forma], F_ANA
        mov word [porque], msg_p_sinsnd
        test al, al
        jz .r
        mov word [porque], msg_p_sb
        ret
.digital:
        ; ¿lee el lector el sonido? (un sector de la primera de sonido)
        call primera_de_sonido
        call dig_prueba
        jc .nodig
        mov byte [forma], F_DIG
        mov word [porque], msg_p_hda
        cmp byte [snd_tipo], 3
        jne .r
        mov word [porque], msg_p_ac97
.r:
        ret
.nodig:
        mov byte [forma], F_ANA
        mov word [porque], msg_p_noext
        ret
; AL = la primera pista de sonido
primera_de_sonido:
        mov al, [primera]
.l:
        push ax
        call de_sonido
        pop ax
        jz .r
        inc al
        cmp al, [ultima]
        jbe .l
        mov al, [primera]
.r:
        ret
; ¿va la extracción digital? (un sector de la pista AL) -> CF si no
dig_prueba:
        movzx bx, al
        shl bx, 2
        mov eax, [inicio+bx]
        mov cx, 1
        jmp dig_lee

; ============================================================== /DIAG
diag:
        call log_abre
        mov si, msg_d_cab
        call lputs
        ; cómo ha arrancado: por la BIOS (o el CSM) o por UEFI con HispaBIOS
        mov si, msg_d_arr
        call lputs
        mov ax, 0x4842
        int 0x15
        mov si, msg_d_bios
        jc .arr
        cmp ax, 0x6862
        jne .arr
        mov si, msg_d_uefi
.arr:
        call lputs
        mov si, msg_d_lector
        call lputs
        mov si, modelo
        call lputs
        call lcrlf
        mov si, msg_d_unidad
        call lputs
        mov al, [o_letra]
        add al, 'A'
        call lputc
        mov al, ':'
        call lputc
        call lcrlf
        call l_pistas
        mov si, msg_d_snd
        call lputs
        call l_tarjeta
        call lcrlf
        mov si, msg_d_elige
        call lputs
        call l_forma
        ; las dos formas, una tras otra: 10 segundos de la primera pista de sonido
        call primera_de_sonido
        mov [pista], al
        ; ---- la analógica ----
        mov si, msg_d_ana
        call lputs
        movzx bx, byte [pista]
        shl bx, 2
        mov eax, [inicio+bx]
        call ana_toca
        jc .ana_no
        mov cx, 182                 ; 10 s
        call espera_tics
        call ana_donde
        pushf
        call ana_para
        call ana_para
        ; lo que dio el lector (IOCTL 12, tal cual), para ver si cuadra
        mov si, msg_d_qraw
        call lputs
        mov si, blq + 1
        mov cx, 10
.qr:
        lodsb
        push ax
        shr al, 4
        call lhexd
        pop ax
        call lhexd
        mov al, ' '
        call lputc
        loop .qr
        call lcrlf
        popf
        jc .ana_noq
        mov si, msg_d_q
        call lputs
        mov eax, [q_lba]
        call lnum
        mov si, msg_d_q2
        call lputs
        movzx eax, byte [q_pista]
        call lnum
        cmp byte [q_rel], 0
        je .qa
        mov si, msg_d_qrel
        call lputs
.qa:
        call lcrlf
        jmp .ana_q_hecho
.ana_noq:
        mov si, msg_d_qmal
        call lputs
.ana_q_hecho:
        call pregunta
        mov si, msg_d_sono_si
        jnc .ana_r
        mov si, msg_d_sono_no
.ana_r:
        call lputs
        jmp .dig
.ana_no:
        mov si, msg_d_ana_mal
        call lputs
        mov ax, [estado]
        call lhex
        call lcrlf
.dig:
        ; ---- la digital ----
        mov si, msg_d_dig
        call lputs
        mov al, [pista]
        call dig_prueba
        jc .dig_no
        mov si, msg_d_dig_lee
        call lputs
        cmp byte [snd_tipo], 0
        je .dig_sin
        mov al, [pista]
        mov word [segundos], 10
        call dig_toca_un_rato
        jc .dig_no
        mov si, msg_d_dig_bien
        call lputs
        call pregunta
        mov si, msg_d_sono_si
        jnc .dig_r
        mov si, msg_d_sono_no
.dig_r:
        call lputs
        jmp .hecho
.dig_sin:
        mov si, msg_d_dig_sinsnd
        call lputs
        jmp .hecho
.dig_no:
        mov si, msg_d_dig_mal
        call lputs
        mov ax, [estado]
        call lhex
        call lcrlf
.hecho:
        mov si, msg_d_fin
        call lputs
        jmp fin_bien

; la pregunta de si ha sonado (en /PRUEBA no se pregunta: «no se sabe»)
pregunta:
        cmp byte [o_prueba], 0
        jne .ns
        mov si, msg_d_preg
        call puts
.k:
        mov ah, 0
        int 0x16
        call mayus
        cmp al, 'S'
        je .si
        cmp al, 'N'
        jne .k
        mov si, msg_no
        call puts
        stc
        ret
.si:
        mov si, msg_si
        call puts
        clc
        ret
.ns:
        stc
        ret

; las pistas, al registro
l_pistas:
        mov si, msg_d_pistas
        call lputs
        movzx eax, byte [primera]
        call lnum
        mov si, msg_d_a
        call lputs
        movzx eax, byte [ultima]
        call lnum
        call lcrlf
        mov cl, [primera]
.l:
        cmp cl, [ultima]
        ja .r
        mov si, msg_d_pi
        call lputs
        movzx eax, cl
        call lnum
        mov si, msg_d_desde
        call lputs
        movzx bx, cl
        shl bx, 2
        mov eax, [inicio+bx]
        call lnum
        mov si, msg_d_dura
        call lputs
        mov al, cl
        call sectores
        call l_mmss
        mov si, msg_d_ctl
        call lputs
        movzx bx, cl
        mov ah, [control+bx]
        mov al, ah
        shr al, 4
        call lhexd
        mov al, ah
        call lhexd
        mov al, cl
        call de_sonido
        mov si, msg_d_son
        jz .s
        mov si, msg_d_datos
.s:
        call lputs
        inc cl
        jmp .l
.r:
        mov si, msg_d_final
        call lputs
        mov eax, [final]
        call lnum
        call lcrlf
        ret
; EAX sectores -> «m:ss» al registro
l_mmss:
        push ecx
        xor edx, edx
        mov ecx, 75
        div ecx
        xor edx, edx
        mov ecx, 60
        div ecx
        push edx
        call lnum
        mov al, ':'
        call lputc
        pop eax
        cmp al, 10
        jae .n
        push ax
        mov al, '0'
        call lputc
        pop ax
.n:
        call lnum
        pop ecx
        ret
l_tarjeta:
        movzx bx, byte [snd_tipo]
        cmp bx, 4
        jbe .k
        xor bx, bx
.k:
        shl bx, 1
        mov si, [nom_snd+bx]
        call lputs
        ret
l_forma:
        mov si, msg_f_dig
        cmp byte [forma], F_DIG
        je .s
        mov si, msg_f_ana
.s:
        call lputs
        mov si, msg_parent
        call lputs
        mov si, [porque]
        call lputs
        mov si, msg_parent2
        call lputs
        ret

; ============================================================== /PRUEBA
prueba:
        call log_abre
        mov al, [o_pista]
        test al, al
        jnz .p
        call primera_de_sonido
.p:
        mov [pista], al
        mov si, msg_d_elige
        call lputs
        call l_forma
        mov ax, [o_seg]
        test ax, ax
        jnz .s
        mov ax, 10
.s:
        mov [segundos], ax
        cmp byte [forma], F_DIG
        jne .ana
        mov al, [pista]
        call dig_toca_un_rato
        jc .mal
        mov si, msg_d_dig_bien
        call lputs
        jmp fin_bien
.ana:
        movzx bx, byte [pista]
        shl bx, 2
        mov eax, [inicio+bx]
        call ana_toca
        jnc .ana_va
        ; el lector no toca por su salida: la digital, si hay tarjeta
        cmp byte [snd_tipo], 0
        je .mal
        mov byte [forma], F_DIG
        mov word [porque], msg_p_noana
        mov si, msg_d_cambio
        call lputs
        call l_forma
        mov al, [pista]
        call dig_toca_un_rato
        jc .mal
        mov si, msg_d_dig_bien
        call lputs
        jmp fin_bien
.ana_va:
        mov cx, [segundos]
        imul cx, cx, 18
        call espera_tics
        call ana_donde
        call ana_para
        call ana_para
        mov si, msg_d_q
        call lputs
        mov eax, [q_lba]
        call lnum
        call lcrlf
        jmp fin_bien
.mal:
        mov si, msg_d_dig_mal
        call lputs
        mov ax, [estado]
        call lhex
        call lcrlf
        jmp fin_mal

; toca por HSPSND [segundos] de la pista AL, sin pantalla -> CF si falla la lectura
dig_toca_un_rato:
        movzx bx, al
        shl bx, 2
        mov eax, [inicio+bx]
        mov [pos], eax
        mov ax, [segundos]
        movzx eax, ax
        imul eax, eax, 75
        add eax, [pos]
        ; (como mucho, hasta el final de la pista)
        cmp eax, [inicio+bx+4]
        jbe .h
        mov eax, [inicio+bx+4]
.h:
        mov [hasta], eax
.l:
        mov eax, [pos]
        cmp eax, [hasta]
        jae .fin
        call snd_cabe
        jc .l
        mov eax, [pos]
        mov ecx, [hasta]
        sub ecx, eax
        cmp ecx, SECVEZ
        jbe .n
        mov ecx, SECVEZ
.n:
        call dig_lee
        jc .mal
        call dig_junta
        movzx ecx, cx
        add [pos], ecx
        jmp .l
.fin:
        call dig_vacia
        cmp word [snd_ver], 3
        jb .ok
        mov ah, 2                   ; que acabe de sonar
        call far [snd]
.ok:
        clc
        ret
.mal:
        stc
        ret

; ============================================================== la pantalla
ui:
        ; el modo de texto: dónde está la pantalla
        mov ah, 0x0F
        int 0x10
        mov word [vseg], 0xB800
        cmp al, 7
        jne .c
        mov word [vseg], 0xB000
.c:
        mov ah, 1                   ; sin cursor
        mov cx, 0x2000
        int 0x10
        mov al, [primera]
        mov [elegida], al
        mov byte [pista], 0
        mov byte [toca], 0
        mov byte [vol], 80
        cmp byte [snd_tipo], 0
        je .vv
        mov ah, 6
        call far [snd]
        mov [vol], al
.vv:
        mov al, [o_pista]
        test al, al
        jz .pint
        mov [elegida], al
        call tocar_elegida
.pint:
        call pinta_todo
.bucle:
        call tick
        mov ah, 1
        int 0x16
        jz .bucle
        mov ah, 0
        int 0x16
        cmp al, 27
        je .salir
        cmp ah, 0x48
        je .arriba
        cmp ah, 0x50
        je .abajo
        cmp ah, 0x4D
        je .sig
        cmp ah, 0x4B
        je .ant
        cmp al, 13
        je .intro
        cmp al, ' '
        je .pausa
        call mayus
        cmp al, 'N'
        je .sig
        cmp al, 'P'
        je .ant
        cmp al, 'S'
        je .parar
        cmp al, 'Q'
        je .salir
        cmp al, '+'
        je .mas
        cmp al, '-'
        je .menos
        cmp al, 'D'
        je .a_dig
        cmp al, 'A'
        je .a_ana
        jmp .bucle
.arriba:
        mov al, [elegida]
        cmp al, [primera]
        jbe .pint
        dec byte [elegida]
        jmp .pint
.abajo:
        mov al, [elegida]
        cmp al, [ultima]
        jae .pint
        inc byte [elegida]
        jmp .pint
.intro:
        call tocar_elegida
        jmp .pint
.sig:
        mov al, [pista]
        test al, al
        jnz .s1
        mov al, [elegida]
        dec al
.s1:
        inc al
        cmp al, [ultima]
        ja .pint
        mov [elegida], al
        call tocar_elegida
        jmp .pint
.ant:
        mov al, [pista]
        test al, al
        jnz .a1
        mov al, [elegida]
        inc al
.a1:
        dec al
        cmp al, [primera]
        jb .pint
        mov [elegida], al
        call tocar_elegida
        jmp .pint
.pausa:
        call pausa
        jmp .pint
.parar:
        call parar
        jmp .pint
.mas:
        mov al, [vol]
        add al, 5
        cmp al, 100
        jbe .v
        mov al, 100
        jmp .v
.menos:
        mov al, [vol]
        sub al, 5
        jnc .v
        xor al, al
.v:
        mov [vol], al
        call pon_vol
        jmp .pint
.a_dig:
        cmp byte [snd_tipo], 0
        je .pint
        call parar
        mov byte [forma], F_DIG
        mov word [porque], msg_p_pedida
        jmp .pint
.a_ana:
        call parar
        mov byte [forma], F_ANA
        mov word [porque], msg_p_pedida
        jmp .pint
.salir:
        call parar
        mov ax, 0x0003
        int 0x10
        jmp fin_bien

pon_vol:
        mov al, [vol]
        cmp byte [forma], F_DIG
        jne .a
        mov ah, 5
        call far [snd]
        ret
.a:
        call ana_vol
        ret

; tocar la pista elegida (en la forma que toque)
tocar_elegida:
        call parar
        mov al, [elegida]
        call de_sonido
        jnz .datos
        mov al, [elegida]
        mov [pista], al
        movzx bx, al
        shl bx, 2
        mov eax, [inicio+bx]
        mov [pos], eax
        mov byte [pausado], 0
        cmp byte [forma], F_DIG
        je .dig
        call ana_toca
        jc .mal
        mov byte [toca], 1
        ret
.dig:
        mov byte [toca], 1
        ret
.mal:
        ; el lector no toca por su salida: la digital, si hay tarjeta
        mov byte [toca], 0
        cmp byte [snd_tipo], 0
        je .r
        mov byte [forma], F_DIG
        mov word [porque], msg_p_noana
        mov byte [toca], 1
.r:
        ret
.datos:
        mov word [aviso], msg_es_datos
        ret

pausa:
        cmp byte [toca], 0
        je .r
        xor byte [pausado], 1
        cmp byte [forma], F_DIG
        je .r
        cmp byte [pausado], 0
        je .sigue
        call ana_para
        ret
.sigue:
        call ana_sigue
.r:
        ret

parar:
        cmp byte [toca], 0
        je .r
        mov byte [toca], 0
        mov byte [pausado], 0
        mov byte [pista], 0
        cmp byte [forma], F_DIG
        je .d
        call ana_para
        call ana_para
        ret
.d:
        mov word [pend], 0
        call snd_para
.r:
        ret

; lo de cada vuelta: la forma digital manda sonido; cada medio segundo, la
; pantalla al día (y la analógica pregunta por dónde va)
tick:
        cmp byte [toca], 0
        je .t
        cmp byte [pausado], 0
        jne .t
        cmp byte [forma], F_DIG
        jne .t
        call snd_cabe
        jc .t
        ; el final de la pista: la siguiente (o se acaba)
        movzx bx, byte [pista]
        shl bx, 2
        mov eax, [pos]
        cmp eax, [inicio+bx+4]
        jb .lee
        mov al, [pista]
        inc al
        cmp al, [ultima]
        ja .acaba
        push ax
        call de_sonido
        pop ax
        jnz .acaba
        mov [pista], al
        mov [elegida], al
.lee:
        mov eax, [pos]
        movzx bx, byte [pista]
        shl bx, 2
        mov ecx, [inicio+bx+4]
        sub ecx, eax
        cmp ecx, SECVEZ
        jbe .n
        mov ecx, SECVEZ
.n:
        call dig_lee
        jc .falla
        call dig_junta
        movzx ecx, cx
        add [pos], ecx
        jmp .t
.falla:
        inc word [fallos]
        add dword [pos], SECVEZ     ; (un rayón: se salta)
        jmp .t
.acaba:
        mov byte [toca], 0
        mov byte [pista], 0
        jmp .pinta
.t:
        xor ax, ax
        mov es, ax
        mov ax, [es:0x46C]
        push cs
        pop es
        mov dx, ax
        sub dx, [ult_tic]
        cmp dx, 9
        jb .r
        mov [ult_tic], ax
        cmp byte [toca], 0
        je .pinta
        cmp byte [forma], F_ANA
        jne .pinta
        call ana_donde
        jc .pinta
        mov al, [q_pista]
        test al, al
        jz .pinta
        mov [pista], al
        mov eax, [q_lba]
        mov [pos], eax
        ; ¿ha acabado? (sin el bit de ocupado y sin pausa)
        test word [estado], 0x0200
        jnz .pinta
        cmp byte [pausado], 0
        jne .pinta
        mov byte [toca], 0
        mov byte [pista], 0
.pinta:
        call pinta_todo
.r:
        ret

; ---- pintar ----
A_TIT       equ 0x1F
A_NOR       equ 0x07
A_ELE       equ 0x70
A_SUENA     equ 0x0E
A_PIE       equ 0x30

pinta_todo:
        push es
        mov es, [vseg]
        ; arriba
        mov dh, 0
        mov byte [attr], A_TIT
        call fila_limpia
        mov si, msg_ui_tit
        mov dl, 1
        call en
        ; el lector y la forma
        mov byte [attr], A_NOR
        mov dh, 2
        call fila_limpia
        mov si, msg_ui_lector
        mov dl, 1
        call en
        mov si, modelo
        call en
        mov si, msg_ui_letra
        call en
        mov al, [o_letra]
        add al, 'A'
        call en_c
        mov al, ':'
        call en_c
        mov dh, 3
        call fila_limpia
        mov si, msg_ui_forma
        mov dl, 1
        call en
        mov si, msg_f_dig
        cmp byte [forma], F_DIG
        je .f
        mov si, msg_f_ana
.f:
        call en
        mov dh, 4
        call fila_limpia
        mov dl, 3
        mov si, [porque]
        call en
        ; las pistas (hasta 15 en pantalla)
        mov dh, 6
        call fila_limpia
        mov si, msg_ui_cab
        mov dl, 3
        call en
        mov al, [elegida]
        sub al, 14
        jc .p0
        cmp al, [primera]
        jae .p1
.p0:
        mov al, [primera]
.p1:
        mov [desde_p], al
        mov byte [fila_i], 0
.pl:
        mov dh, 7
        add dh, [fila_i]
        mov al, [desde_p]
        add al, [fila_i]
        mov [p_cur], al
        mov byte [attr], A_NOR
        call fila_limpia
        mov al, [p_cur]
        cmp al, [ultima]
        ja .ps
        cmp al, [elegida]
        jne .pe
        mov byte [attr], A_ELE
        jmp .pe2
.pe:
        cmp al, [pista]
        jne .pe2
        cmp byte [toca], 0
        je .pe2
        mov byte [attr], A_SUENA
.pe2:
        mov dl, 3
        mov al, ' '
        call en_c
        mov al, ' '
        mov bl, [p_cur]
        cmp bl, [pista]
        jne .nm
        cmp byte [toca], 0
        je .nm
        mov al, 16                  ; la flecha: la que suena
.nm:
        call en_c
        movzx eax, byte [p_cur]
        mov cl, 3
        call en_num_w
        mov si, msg_ui_esp
        call en
        mov al, [p_cur]
        call sectores
        call en_mmss
        mov al, [p_cur]
        call de_sonido
        mov si, msg_ui_son
        jz .ds
        mov si, msg_ui_dat
.ds:
        call en
        mov al, ' '
        call en_c
.ps:
        inc byte [fila_i]
        cmp byte [fila_i], 15
        jb .pl
        ; lo que suena
        mov byte [attr], A_NOR
        mov dh, 22
        call fila_limpia
        mov dl, 1
        cmp byte [toca], 0
        je .parado
        mov si, msg_ui_suena
        cmp byte [pausado], 0
        je .s1
        mov si, msg_ui_pausa
.s1:
        call en
        movzx eax, byte [pista]
        mov cl, 0
        call en_num_w
        mov si, msg_ui_esp
        call en
        ; lo que lleva
        movzx bx, byte [pista]
        shl bx, 2
        mov eax, [pos]
        sub eax, [inicio+bx]
        jns .ll
        xor eax, eax
.ll:
        call en_mmss
        mov si, msg_ui_de
        call en
        mov al, [pista]
        call sectores
        call en_mmss
        jmp .vol
.parado:
        mov si, msg_ui_parado
        call en
.vol:
        mov si, msg_ui_vol
        call en
        movzx eax, byte [vol]
        mov cl, 0
        call en_num_w
        mov si, msg_ui_pct
        call en
        cmp word [aviso], 0
        je .pie
        mov dh, 21
        call fila_limpia
        mov dl, 1
        mov si, [aviso]
        call en
        mov word [aviso], 0
.pie:
        mov dh, 24
        mov byte [attr], A_PIE
        call fila_limpia
        mov dl, 0
        mov si, msg_ui_teclas
        call en
        pop es
        ret

; la fila DH, de AH entera
fila_limpia:
        push ax
        push cx
        push di
        movzx di, dh
        imul di, di, 160
        mov ah, [attr]
        mov al, ' '
        mov cx, 80
        rep stosw
        pop di
        pop cx
        pop ax
        ret
; el texto SI en la fila DH, columna DL (avanza), color AH
en:
        push ax
.l:
        lodsb
        test al, al
        jz .r
        call en_c
        jmp .l
.r:
        pop ax
        ret
en_c:
        push di
        push bx
        push ax
        mov ah, [attr]
        cmp dl, 80
        jae .r
        movzx di, dh
        imul di, di, 160
        movzx bx, dl
        shl bx, 1
        add di, bx
        mov [es:di], ax
        inc dl
.r:
        pop ax
        pop bx
        pop di
        ret
; EAX en decimal, al menos CL cifras (con espacios delante)
en_num_w:
        push si
        push eax
        push cx
        movzx bx, cl
        call a_texto
        sub bx, cx                  ; (CX = cifras: de a_texto)
        pop cx
        jle .s
.e:
        push ax
        mov al, ' '
        call en_c
        pop ax
        dec bx
        jnz .e
.s:
        mov si, numtxt
        call en
        pop eax
        pop si
        ret
; EAX sectores -> «mm:ss» (DX: la fila y la columna, que avanza)
en_mmss:
        push ecx
        push ebx
        push dx
        xor edx, edx
        mov ecx, 75
        div ecx
        xor edx, edx
        mov ecx, 60
        div ecx
        mov ebx, edx                ; los segundos
        pop dx
        mov cl, 2
        call en_num_w
        mov al, ':'
        call en_c
        cmp bl, 10
        jae .n
        mov al, '0'
        call en_c
.n:
        movzx eax, bl
        mov cl, 0
        call en_num_w
        pop ebx
        pop ecx
        ret
; EAX -> numtxt (ASCIIZ), CX = cifras
a_texto:
        push es                     ; (en la pantalla ES es la memoria de vídeo:
        push ds                     ; numtxt se escribía allí y salía vacío)
        pop es
        push eax
        push ebx
        push edx
        push di
        mov di, numtxt + 11
        mov byte [di], 0
        mov ebx, 10
        xor cx, cx
.l:
        xor edx, edx
        div ebx
        add dl, '0'
        dec di
        mov [di], dl
        inc cx
        test eax, eax
        jnz .l
        ; al principio de numtxt
        push si
        mov si, di
        mov di, numtxt
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        pop si
        pop di
        pop edx
        pop ebx
        pop eax
        pop es
        ret

; ============================================================== WAV
wav_main:
        mov si, msg_titulo
        call puts
        call busca_snd
        cmp byte [snd_tipo], 0
        jne .hay
        mov si, msg_w_sinsnd
        call puts
        jmp fin_mal
.hay:
        mov dx, wavname
        mov ax, 0x3D00
        int 0x21
        jc .nf
        mov [wh], ax
        ; RIFF....WAVE
        mov bx, ax
        mov dx, pcm
        mov cx, 12
        mov ah, 0x3F
        int 0x21
        jc .mal
        cmp dword [pcm], 'RIFF'
        jne .mal
        cmp dword [pcm+8], 'WAVE'
        jne .mal
.trozo:
        mov bx, [wh]
        mov dx, pcm
        mov cx, 8
        mov ah, 0x3F
        int 0x21
        jc .mal
        cmp ax, 8
        jb .mal
        mov eax, [pcm+4]
        mov [w_largo], eax
        cmp dword [pcm], 'fmt '
        je .fmt
        cmp dword [pcm], 'data'
        je .datos
        ; saltar el trozo (con su relleno)
        mov edx, eax
        inc edx
        and edx, ~1
        mov cx, dx
        shr edx, 16
        xchg cx, dx
        mov bx, [wh]
        mov ax, 0x4201
        int 0x21
        jmp .trozo
.fmt:
        mov bx, [wh]
        mov dx, pcm + 8
        mov cx, 16
        mov ah, 0x3F
        int 0x21
        cmp word [pcm+8], 1         ; PCM
        jne .nopcm
        mov ax, [pcm+10]
        mov [w_can], ax
        mov eax, [pcm+12]
        mov [w_hz], eax
        mov ax, [pcm+22]
        mov [w_bits], ax
        mov eax, [w_largo]
        sub eax, 16
        jbe .trozo
        inc eax
        and eax, ~1
        mov edx, eax
        mov cx, dx
        shr edx, 16
        xchg cx, dx
        mov bx, [wh]
        mov ax, 0x4201
        int 0x21
        jmp .trozo
.datos:
        cmp word [w_can], 0
        je .mal
        ; el formato para HSPSND: bit 0 16 bits, bit 1 estéreo
        xor al, al
        cmp word [w_bits], 16
        jne .b
        or al, 1
.b:
        cmp word [w_can], 2
        jne .c
        or al, 2
.c:
        mov [w_fmt], al
        mov si, msg_w_suena
        call puts
        mov si, wavname
        call puts
        mov si, msg_w_teclas
        call puts
.l:
        mov ah, 1
        int 0x16
        jz .nk
        mov ah, 0
        int 0x16
        cmp al, 27
        je .fin
        call mayus
        cmp al, 'S'
        je .fin
        cmp al, ' '
        jne .nk
        xor byte [pausado], 1
.nk:
        cmp byte [pausado], 0
        jne .l
        cmp dword [w_largo], 0
        je .acaba
        call snd_cabe
        jc .l
        mov ecx, 8192
        cmp ecx, [w_largo]
        jbe .k
        mov ecx, [w_largo]
.k:
        mov bx, [wh]
        mov dx, pcm
        mov ah, 0x3F
        int 0x21
        jc .acaba
        test ax, ax
        jz .acaba
        movzx eax, ax
        sub [w_largo], eax
        mov cx, ax
        mov si, pcm
        mov dx, [w_hz]
        mov al, [w_fmt]
        mov ah, 1
        call far [snd]
        jmp .l
.acaba:
        cmp word [snd_ver], 3
        jb .fin
        mov ah, 2
        call far [snd]
.fin:
        call snd_para
        mov si, msg_crlf
        call puts
        jmp fin_bien
.nf:
        mov si, msg_w_noesta
        call puts
        jmp fin_mal
.nopcm:
        mov si, msg_w_nopcm
        call puts
        jmp fin_mal
.mal:
        mov si, msg_w_mal
        call puts
        jmp fin_mal

; ============================================================== utilidades
puts:
        push ax
        push dx
.l:
        lodsb
        test al, al
        jz .r
        cmp al, 10
        jne .c
        mov dl, 13
        mov ah, 2
        int 0x21
        mov al, 10
.c:
        mov dl, al
        mov ah, 2
        int 0x21
        jmp .l
.r:
        pop dx
        pop ax
        ret
; espera CX tics (18,2 por segundo); Esc la corta
espera_tics:
        push es
        xor ax, ax
        mov es, ax
        mov bx, [es:0x46C]
.l:
        mov ax, [es:0x46C]
        sub ax, bx
        cmp ax, cx
        jae .r
        sti
        hlt
        jmp .l
.r:
        pop es
        ret

; ---- el registro: a la pantalla y, con /LOG, al archivo ----
log_abre:
        cmp byte [logname], 0
        je .r
        mov dx, logname
        mov ax, 0x3D01              ; si está, se añade al final
        int 0x21
        jnc .fin
        mov dx, logname
        xor cx, cx
        mov ah, 0x3C
        int 0x21
        jc .r
        mov [lh], ax
        ret
.fin:
        mov [lh], ax
        mov bx, ax
        xor cx, cx
        xor dx, dx
        mov ax, 0x4202
        int 0x21
.r:
        ret
log_cierra:
        mov bx, [lh]
        test bx, bx
        jz .r
        mov ah, 0x3E
        int 0x21
        mov word [lh], 0
.r:
        ret
lputs:
        push ax
.l:
        lodsb
        test al, al
        jz .r
        cmp al, 10
        jne .c
        mov al, 13
        call lputc
        mov al, 10
.c:
        call lputc
        jmp .l
.r:
        pop ax
        ret
lputc:
        pusha
        mov [ch1], al
        mov dl, al
        mov ah, 2
        int 0x21
        mov bx, [lh]
        test bx, bx
        jz .r
        mov dx, ch1
        mov cx, 1
        mov ah, 0x40
        int 0x21
.r:
        popa
        ret
lcrlf:
        push si
        mov si, msg_crlf
        call lputs
        pop si
        ret
lnum:
        push si
        push cx
        call a_texto
        mov si, numtxt
        call lputs
        pop cx
        pop si
        ret
; la cifra hexadecimal de AL (lo bajo) al registro
lhexd:
        push ax
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .d
        add al, 7
.d:
        call lputc
        pop ax
        ret
lhex:
        push cx
        mov cx, 4
.l:
        rol ax, 4
        push ax
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .d
        add al, 7
.d:
        call lputc
        pop ax
        loop .l
        mov al, 'h'
        call lputc
        pop cx
        ret

; ============================================================== textos
msg_titulo      db "CDMUSICA 1.0 - el CD de música de Hispa-DOS", 10, 0
msg_sincd       db "No hay ningún CD: hace falta HSPCD (DEVICE=HSPCD.SYS en CONFIG.SYS) o un MSCDEX.", 10, 0
msg_noescd      db "Esa unidad no es un lector de CD.", 10, 0
msg_sintoc      db "No se puede leer la tabla de las pistas: ¿hay un CD de música en el lector?", 10, 0
msg_f_dig       db "extracción digital (READ CD) por la tarjeta de sonido", 0
msg_f_ana       db "salida analógica del lector (PLAY AUDIO)", 0
msg_parent      db 10, "  (", 0
msg_parent2     db ")", 10, 0
msg_p_pedida    db "la que se ha pedido", 0
msg_p_sinsnd    db "no hay driver de sonido (HSPSND): el lector toca él, por sus auriculares o su cable a la tarjeta", 0
msg_p_sb        db "tarjeta Sound Blaster: en los PC de su época el lector va con su cable a la tarjeta", 0
msg_p_hda       db "HD Audio: los portátiles y los PC de hoy no llevan cable del lector a la tarjeta", 0
msg_p_ac97      db "AC'97: el lector casi nunca lleva cable a la tarjeta; el sonido se lee y se manda a ella", 0
msg_p_noext     db "el lector no permite la extracción digital: uso la salida analógica", 0
msg_p_noana     db "el lector no tiene salida analógica: uso la extracción digital", 0
msg_es_datos    db "Esa pista es de datos (no de sonido).", 0
nom_snd         dw ns0, ns1, ns2, ns3, ns4
ns0             db "ninguna (HSPSND no está cargado: al cargarse dice por qué; HSPSND /INFO)", 0
ns1             db "Sound Blaster", 0
ns2             db "Sound Blaster 16", 0
ns3             db "AC'97", 0
ns4             db "HD Audio", 0
msg_d_cab       db "=== CDMUSICA /DIAG: la prueba del lector de CD ===", 10, 0
msg_d_lector    db "Lector: ", 0
msg_d_arr       db "Arranque: ", 0
msg_d_bios      db "por la BIOS (o el CSM)", 10, 0
msg_d_uefi      db "por UEFI, con HispaBIOS", 10, 0
msg_d_unidad    db "Unidad: ", 0
msg_d_pistas    db "Pistas: de la ", 0
msg_d_a         db " a la ", 0
msg_d_pi        db "  pista ", 0
msg_d_desde     db ": desde el sector ", 0
msg_d_dura      db ", ", 0
msg_d_ctl       db ", control ", 0
msg_d_son       db " (de sonido)", 10, 0
msg_d_datos     db " (de datos)", 10, 0
msg_d_final     db "  final del disco: sector ", 0
msg_d_snd       db "Tarjeta de sonido (HSPSND): ", 0
msg_d_elige     db "Forma elegida: ", 0
msg_d_ana       db "--- 1. La salida analógica: 10 segundos de la primera pista (PLAY AUDIO) ---", 10, 0
msg_d_cambio    db "PLAY AUDIO falla. Forma: ", 0
msg_d_ana_mal   db "PLAY AUDIO: FALLA (el lector no toca por su salida). Estado ", 0
msg_d_q         db "El lector dice que va por el sector ", 0
msg_d_q2        db ", pista ", 0
msg_d_qraw      db "Canal Q (IOCTL 12: control, pista, índice, en la pista M S F, 0, en el disco M S F): ", 0
msg_d_qrel      db " (por lo que lleva de la pista: lo del disco no cuadraba)", 0
msg_d_qmal      db "El canal Q no cuadra con la tabla del disco (ni la pista ni el sector): no se usa", 10, 0
msg_d_dig       db "--- 2. La extracción digital: 10 segundos por la tarjeta (READ CD + HSPSND) ---", 10, 0
msg_d_dig_lee   db "READ CD (2352 octetos por sector): BIEN, el lector da el sonido en crudo", 10, 0
msg_d_dig_bien  db "READ CD (2352 octetos por sector): BIEN, mandado a la tarjeta", 10, 0
msg_d_dig_mal   db "READ CD: FALLA (el lector no da el sonido en crudo). Estado ", 0
msg_d_dig_sinsnd db "Sin HSPSND no se puede: falta el driver de sonido.", 10, 0
msg_d_preg      db "¿Ha sonado? (S/N) ", 0
msg_d_sono_si   db "Ha sonado: SÍ", 10, 0
msg_d_sono_no   db "Ha sonado: NO (o no se ha preguntado)", 10, 0
msg_d_fin       db "=== fin de la prueba ===", 10, 0
msg_si          db "S", 10, 0
msg_no          db "N", 10, 0
msg_crlf        db 10, 0
msg_ui_tit      db "CDMUSICA 1.0 - el CD de música de Hispa-DOS", 0
msg_ui_lector   db "Lector: ", 0
msg_ui_letra    db "   Unidad ", 0
msg_ui_forma    db "Forma: ", 0
msg_ui_cab      db "  Pista  Duración", 0
msg_ui_esp      db "  ", 0
msg_ui_son      db "  sonido", 0
msg_ui_dat      db "  datos", 0
msg_ui_suena    db "Sonando la pista ", 0
msg_ui_pausa    db "En pausa la pista ", 0
msg_ui_de       db " / ", 0
msg_ui_parado   db "Parado", 0
msg_ui_vol      db "     Volumen ", 0
msg_ui_pct      db " %", 0
msg_ui_teclas   db " Intro=Tocar Espacio=Pausa N/P=Siguiente/Anterior S=Parar +/-=Volumen D/A=Forma Esc=Salir", 0
msg_w_sinsnd    db "Para los WAV hace falta HSPSND (el driver de sonido).", 10, 0
msg_w_noesta    db "No se encuentra ese archivo.", 10, 0
msg_w_nopcm     db "Ese WAV no es PCM (solo PCM de 8 o 16 bits).", 10, 0
msg_w_mal       db "Ese archivo no es un WAV.", 10, 0
msg_w_suena     db "Sonando: ", 0
msg_w_teclas    db "   (Espacio=Pausa, Esc=Salir)", 0

; ============================================================== datos
fin_args    dw 0x81
o_letra     db 0
o_hay_letra db 0
o_forma     db 0
o_diag      db 0
o_prueba    db 0
o_pista     db 0
o_seg       dw 0
forma       db F_ANA
porque      dw msg_p_pedida
snd         dd 0
snd_tipo    db 0
snd_ver     dw 0
lh          dw 0
vseg        dw 0xB800
aviso       dw 0
ult_tic     dw 0
fallos      dw 0
pend        dw 0                    ; octetos de sonido en pcm que aún no se han mandado
pausado     db 0
toca        db 0
pista       db 0
elegida     db 0
desde_p     db 0
fila_i      db 0
p_cur       db 0
attr        db 0x07
vol         db 80
q_pista     db 0
q_lba       dd 0
q_veces     db 0
q_rel       db 0                    ; 1: q_lba sale de lo que lleva de la pista
pos         dd 0
hasta       dd 0
segundos    dw 0
estado      dw 0
primera     db 1
ultima      db 1
final       dd 0
ch1         db 0
wh          dw 0
w_largo     dd 0
w_can       dw 0
w_hz        dd 0
w_bits      dw 0
w_fmt       db 0

section .bss
bss_ini:
peticion    resb 32
blq         resb 64
modelo      resb 44
opal        resb 32
numtxt      resb 16
logname     resb 80
wavname     resb 80
inicio      resd 101
control     resb 101
            alignb 16
pcm         resb SECVEZ * 2352 + TROZO + 64
bss_fin:
            resb 1024
pila_fin:
