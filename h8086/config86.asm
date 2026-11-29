; =============================================================================
;  CONFIG86.BIN - Hispa-8086: lo que lee CONFIG.SYS (FILES=, BUFFERS=, SHELL=,
;  REM; y los DEVICE=, que guarda para el núcleo), aparte de NUCLEO86.SYS (0.17:
;  menos de 16 K). El núcleo (config.inc, cfg86_carga) lo carga en lo alto de
;  su segmento (CFG_ORG) y lo llama una vez, al arrancar, antes de hacer sus
;  tablas; los DEVICE= los carga él después (config_device), así que esta
;  pieza no estorba a los controladores, y ese sitio vuelve a ser memoria
;  libre. Usa las rutinas y las variables del núcleo por su nombre:
;  nucleo_sim.inc, que hace el Makefile con el mapa de NUCLEO86.SYS (sim86.py).
;  Si este archivo no está, el núcleo arranca sin CONFIG.SYS y lo dice.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        cpu 8086
        bits 16
%include "nucleo_sim.inc"
        org CFG_ORG
cfg86_entra:
        jmp strict near config_pasada   ; (el núcleo llama aquí: CFG_ORG; 3 octetos)
        db "C86"                    ; la cabecera: que es CONFIG86.BIN...
        dw CFG_SELLO                ; ...y de este núcleo (nucleo.asm)

; lee CONFIG.SYS entero, línea a línea
config_pasada:
        mov byte [cf_fin], 0
.linea:
        mov di, linea
        xor cx, cx
.car:
        push cx                     ; un octeto del archivo
        push di
        mov [es_seg], cs
        mov word [es_off], red_car
        mov byte [es_op], 0
        mov bx, [cf_ficha]
        mov cx, 1
        call h_es
        pop di
        pop cx
        jc .eof
        test ax, ax
        jz .eof
        mov al, [red_car]
        cmp al, 0x1A
        je .eof
        cmp al, 10
        je .hecha
        cmp al, 13
        je .car
        cmp al, 9                   ; (el tabulador, como un espacio)
        jne .c1
        mov al, ' '
.c1:
        cmp cx, LIN_MAX
        jae .car
        stosb
        inc cx
        jmp .car
.eof:
        mov byte [cf_fin], 1
.hecha:
        mov byte [di], 0
        call config_linea
        cmp byte [cf_fin], 0
        je .linea
        ret

; una línea de CONFIG.SYS (en `linea`, acabada en 0)
config_linea:
        mov si, linea
        call cf_esp
        cmp byte [si], 0
        je .x0
        mov di, t_device
        call cf_clave
        jne .otras
        call cf_igual
        jne .mal0
        jmp dev_guarda              ; (0.17) se guarda: lo carga el núcleo
.mal0:
        jmp .mal
.otras:
        cmp byte [cf_pasada], 1     ; lo demás, solo la primera vez
        je .rem
.x0:
        ret
.rem:
        mov di, t_rem
        call cf_clave
        jne .files
        cmp byte [si], ' '          ; «REM» a secas o seguido de un espacio
        jbe .x0
        jmp .mal
.files:
        mov di, t_files
        call cf_clave
        jne .buffers
        call cf_igual
        jne .mal0
        call cf_numero
        cmp ax, N_ARCH
        jae .f1
        mov ax, N_ARCH
.f1:
        cmp ax, FILES_MAX
        jbe .f2
        mov ax, FILES_MAX
.f2:
        mov [cf_files], al
        ret
.buffers:
        mov di, t_buffers
        call cf_clave
        jne .shell
        call cf_igual
        jne .mal
        call cf_numero
        cmp ax, BUF_MAX
        jbe .b1
        mov ax, BUF_MAX
.b1:
        mov [cf_bufs], al
        mov byte [cf_bufs_hay], 1
        ret
.shell:
        mov di, t_dos               ; DOS=ALTO (o HIGH), DOS=BAJO (o LOW)
        call cf_clave
        jne .proc
        call cf_igual
        jne .mal
        mov al, [si]
        call mayus
        mov ah, 1
        cmp al, 'A'
        je .d1
        cmp al, 'H'
        je .d1
        dec ah
        cmp al, 'B'
        je .d1
        cmp al, 'L'
        jne .mal
.d1:
        mov [dos_alto], ah
        ret
.proc:
        mov di, t_procesador        ; PROCESADOR=8086: como si no hubiera 286
        call cf_clave
        jne .shell2
        call cf_igual
        jne .mal
        cmp word [si], '80'
        jne .mal
        cmp word [si+2], '86'
        jne .mal
        mov byte [como_8086], 1
        ret
.shell2:
        mov di, t_shell
        call cf_clave
        jne .mal
        call cf_igual
        jne .mal
        cmp byte [si], 0
        je .mal
        mov di, sh_ruta             ; el programa, hasta el primer espacio...
        mov cx, RUTA_MAX - 1
.s1:
        mov al, [si]
        cmp al, ' '
        jbe .s2
        stosb
        inc si
        loop .s1
.s2:
        mov byte [di], 0
        mov di, sh_cola + 1         ; ...y lo demás, como lo recibe un programa:
        xor cx, cx                  ; cuántas letras, las letras y un retorno
.s3:
        lodsb
        test al, al
        jz .s4
        cmp cx, 60
        jae .s4
        stosb
        inc cx
        jmp .s3
.s4:
        mov byte [di], 13
        mov [sh_cola], cl
        ret
.mal:
        mov si, m_cf_no
        jmp cf_dice

; el número de SI -> AX (hasta 999); SI queda detrás
cf_numero:
        xor ax, ax
.n:
        mov bl, [si]
        sub bl, '0'
        cmp bl, 9
        ja .x
        cmp ax, 100
        jae .n1
        mov bh, 10
        mul bh
        xor bh, bh
        add ax, bx
.n1:
        inc si
        jmp .n
.x:
        ret


; (0.17) guarda el DEVICE= de `linea` (SI: detrás del «=») para el núcleo, que
; los carga después de hacer sus tablas (config.inc): en dv_lineas, el sitio
; de SI en la línea y la línea con su 0. Si no caben, se dice y no se carga
dev_guarda:
        mov dx, si
        sub dx, linea               ; DL: dónde empieza la ruta, en la línea
        mov si, linea
        xor cx, cx
.mide:
        inc cx                      ; CX: lo que mide la línea, con su 0
        lodsb
        test al, al
        jnz .mide
        mov di, [dv_fin]
        mov bx, dv_lineas + DV_TAM
        sub bx, di                  ; lo que queda (hace falta CX + 1)
        cmp cx, bx
        jae .no
        mov al, dl
        stosb
        mov si, linea
        rep movsb
        mov [dv_fin], di
        ret
.no:
        mov si, m_cf_dev
        jmp cf_dice

; SI salta los espacios
cf_esp:
        cmp byte [si], ' '
        jne .x
        inc si
        jmp cf_esp
.x:
        ret
; ¿empieza SI por la palabra de DI (en mayúsculas), sin mirar mayúsculas?
; ZF=1 y SI detrás de ella, si es así; si no, SI no cambia
cf_clave:
        push ax
        push bx
        mov bx, si
.c:
        mov ah, [di]
        test ah, ah
        jz .x                       ; (ZF=1)
        mov al, [si]
        call mayus
        inc si
        inc di
        cmp al, ah
        je .c
        mov si, bx                  ; (ZF=0)
.x:
        pop bx
        pop ax
        ret
; detrás de la palabra tiene que venir «=» (con o sin espacios). ZF=1 y SI
; detrás, si es así
cf_igual:
        call cf_esp
        cmp byte [si], '='
        jne .x
        inc si
        call cf_esp
        cmp al, al
.x:
        ret

t_rem       db "REM", 0
t_files     db "FILES", 0
t_buffers   db "BUFFERS", 0
t_shell     db "SHELL", 0
t_device    db "DEVICE", 0
t_dos       db "DOS", 0
t_procesador db "PROCESADOR", 0
m_cf_no     db "no se entiende esta línea: ", 0
