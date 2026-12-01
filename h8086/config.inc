; =============================================================================
;  Hispa-8086 - CONFIG.SYS
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Al arrancar, antes de lanzar el intérprete, el núcleo lee \CONFIG.SYS de la
;  unidad de arranque, si existe: un texto con una orden por línea.
;
;       FILES=n         cuántos archivos pueden estar abiertos a la vez (de 8,
;                       que es lo que hay sin decir nada, a 64). Cada uno son
;                       28 octetos de memoria.
;       BUFFERS=n       cuántos sectores guarda la reserva de sectores de
;                       disco.inc (de 0, sin reserva, a 30; sin decir nada,
;                       4). Cada uno son 516 octetos de memoria.
;       DEVICE=ruta ... carga un controlador de dispositivo (ver más abajo).
;       SHELL=ruta ...  el intérprete de órdenes que se lanza en vez de
;                       \COMMAND.COM, y lo que se le pasa detrás (para que
;                       ejecute AUTOEXEC.BAT hay que ponerle /P, como en DOS).
;       REM ...         un comentario. Las líneas vacías no cuentan.
;  Lo que no se entiende se dice y se sigue con la línea siguiente.
;
;  DEVICE=. El archivo (un binario con su cabecera de dispositivo al
;  principio, como los .SYS de DOS, o un .EXE, al que se le quita la cabecera
;  y se le aplican las reubicaciones) se carga en lo alto del núcleo, detrás
;  de la tabla de archivos y de la reserva; se llama a su rutina de inicio
;  (orden 0) con la línea (acabada en retorno y salto, como en MS-DOS), la
;  unidad que le tocaría y hasta dónde puede llegar; devuelve hasta dónde se
;  queda, y:
;    - se enlaza detrás de NUL (la cadena de INT 21h/52h);
;    - si es de carácter, se abre por su nombre; si
;      dice ser la consola (bits 0 y 1, un ANSI.SYS), la consola va por él;
;    - si es de bloque, cada unidad que diga tener recibe la letra siguiente
;      (de D: a H:) con las medidas (BPB) que dé. Se le piden los sectores de
;      uno en uno (órdenes 4 y 8), y antes se le pregunta si han cambiado el
;      disco (orden 1) y, si lo han cambiado, sus medidas nuevas (orden 2)
;      (dispositivos.inc, dev_medio).
;  Por eso CONFIG.SYS se lee dos veces: primero todo lo demás, que decide lo
;  que miden la tabla y la reserva, y luego los DEVICE=, que van detrás.
; =============================================================================
config_lee:
        mov byte [cf_files], N_ARCH
        mov byte [cf_bufs], BUF_DEF
        mov byte [cf_uni], 3
        mov byte [cf_pasada], 1
        mov si, t_config
        mov di, ruta
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        call abre_ruta
        mov word [cf_ficha], 0
        jc .medidas                 ; no hay CONFIG.SYS: lo de siempre
        mov [cf_ficha], bx
        mov word [dv_fin], dv_lineas    ; (0.17) aún no hay DEVICE= guardados
        call cfg86_carga            ; lo que lee CONFIG.SYS, aparte: CONFIG86.BIN
        jc .cerrar
        call CFG_ORG                ; (la primera pasada: guarda los DEVICE=)
.cerrar:
        mov bx, [cf_ficha]
        call h_cierra
.medidas:
        ; ¿un 286 con memoria extendida? Entonces hay gestor (alta.inc); y si
        ; el núcleo va a subir a la HMA, la reserva de sectores puede ser
        ; mayor sin gastar memoria convencional
        call xms_ini
        mov al, [xms_hay]
        and al, [dos_alto]
        jz .tabla
        cmp byte [cf_bufs_hay], 0
        jne .tabla
        mov byte [cf_bufs], BUF_ALTO
.tabla:
        ; la tabla de archivos abiertos, del tamaño pedido: lo que crece, a cero
        mov al, [cf_files]
        mov [n_arch], al
        sub al, N_ARCH
        mov ah, H_TAM_F
        mul ah
        mov cx, ax
        mov di, fichas + N_ARCH * H_TAM_F
        xor al, al
        rep stosb
        ; detrás, la reserva de sectores, vacía
        mov [cache_p], di
        mov cl, [cf_bufs]
        xor ch, ch
        jcxz .sin
.b:
        mov byte [di+C_UNI], 0xFF
        add di, C_TAM
        loop .b
.sin:
        mov al, [cf_bufs]
        mov [n_cache], al
        call alto_sube              ; (con DOS=ALTO, a la memoria alta)
        cmp byte [alto], 0
        je .abajo
        mov di, bajo_fin            ; arriba: abajo solo queda el puente
.abajo:
        add di, 15                  ; y detrás, los controladores
        mov cl, 4
        shr di, cl
        mov ax, [bajo_seg]
        add ax, di
        mov [cf_tope], ax
        ; (0.17) los DEVICE=, los que ha guardado CONFIG86.BIN (cada uno: dónde
        ; empieza la ruta, en la línea, y la línea): a `linea` y a cargarlo
        mov si, dv_lineas
.dev:
        cmp si, [dv_fin]
        jae .x
        lodsb
        xor ah, ah
        push ax
        mov di, linea
.dc:
        lodsb
        stosb
        test al, al
        jnz .dc
        pop ax
        push si
        mov si, linea
        add si, ax
        call config_device
        pop si
        jmp .dev
.x:
        ret

; (0.17) carga \CONFIG86.BIN (lo que lee CONFIG.SYS: config86.asm) en lo alto
; del segmento del núcleo (CFG_ORG). Si no está, CONFIG.SYS no se lee (se
; dice). CF=1 si no está
cfg86_carga:
        mov si, t_cfg86
        mov di, ruta
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        call abre_ruta
        jc .no
        mov [es_seg], cs
        mov word [es_off], CFG_ORG
        mov byte [es_op], 0
        mov cx, CFG_TAM
        push bx
        call h_es
        pop bx
        pushf
        push ax
        call h_cierra
        pop ax
        popf
        ; (que sea de este núcleo: si no, sus llamadas irían a otro sitio y no
        ; se arrancaría) leída entera, con su cabecera «C86» y el sello
        jc .malo
        cmp ax, 8
        jb .malo
        cmp word [CFG_ORG+3], 'C8'
        jne .malo
        cmp byte [CFG_ORG+5], '6'
        jne .malo
        cmp word [CFG_ORG+6], CFG_SELLO
        jne .malo
        clc
        ret
.malo:
        mov si, m_mal_cfg86
        jmp short .di
.no:
        mov si, m_sin_cfg86
.di:
        call pon_cad
        stc
        ret

; DEVICE=ruta parámetros (SI: detrás del «=»): carga el controlador
config_device:
        mov [cf_arg], si
        mov di, ruta
        mov cx, RUTA_MAX - 1
.r:
        mov al, [si]
        cmp al, ' '
        jbe .rf
        stosb
        inc si
        loop .r
.rf:
        mov byte [di], 0
        call abre_ruta
        jnc .abierto
.no_carga:
        mov si, m_cf_dev
.dice:
        jmp cf_dice
.abierto:
        ; tiene que caber: menos de 64 K y dejando sitio a los programas
        cmp word [bx+H_TAM+2], 0
        jne .grande
        mov ax, [bx+H_TAM]
        mov cl, 4
        shr ax, cl
        add ax, [cf_tope]
        add ax, 0x1000              ; (64 K, por lo menos, para lo demás)
        jc .grande
        mov dx, [mem_kb]
        mov cl, 6
        shl dx, cl
        cmp ax, dx
        jb .cabe
.grande:
        call h_cierra
        jmp .no_carga
.cabe:
        mov ax, [cf_tope]
        mov [es_seg], ax
        mov word [es_off], 0
        mov byte [es_op], 0
        mov cx, [bx+H_TAM]
        mov [cf_lon], cx
        push bx
        call h_es
        pop bx
        pushf
        call h_cierra
        popf
        jc .no_carga
        ; un controlador en formato .EXE (como los de MS-DOS 5 en adelante):
        ; se le aplican las reubicaciones y se le quita la cabecera, y queda
        ; como uno binario, con su primera cabecera de dispositivo al principio
        push ds
        mov bp, [cf_tope]
        mov ds, bp
        mov es, bp
        cmp word [0], 0x5A4D        ; «MZ»
        jne .bin
        mov dx, [8]                 ; los párrafos de la cabecera
        mov cx, [6]                 ; cuántas reubicaciones
        mov si, [0x18]              ; y dónde están
        jcxz .mueve
.reub:
        lodsw                       ; cada una: desplazamiento y segmento,
        xchg ax, bx                 ; contados desde detrás de la cabecera
        lodsw
        add ax, dx
        add ax, bp
        mov es, ax
        add [es:bx], bp
        loop .reub
.mueve:
        mov cl, 4
        shl dx, cl
        mov si, dx
        xor di, di
        mov es, bp
        mov cx, [cs:cf_lon]
        sub cx, si
        jb .bin
        rep movsb
.bin:
        pop ds
        mov si, [cf_arg]
.fl:
        lodsb                       ; la línea acaba en retorno y salto, como
        test al, al                 ; en MS-DOS (hay controladores que leen
        jnz .fl                     ; sus parámetros hasta ahí)
        mov word [si-1], 0x0A0D
        mov [si+1], al
        xor si, si                  ; SI = la cabecera (puede haber varias)
        mov [cf_bueno], si          ; (auditoría vuelta 2, N8) nada instalado aún
.cab:
        mov es, [cf_tope]
        push word [es:si+D_SIG]     ; (la siguiente del archivo, antes de
        push cs                     ; enlazar esta)
        pop es
        ; la orden 0, iniciar: le decimos dónde está su línea y qué unidad
        ; le tocaría; nos dice hasta dónde se queda y, si es de bloque,
        ; cuántas unidades tiene y sus medidas
        mov byte [pet+P_ORDEN], 0
        mov byte [pet+1], 0
        mov byte [pet+P_MEDIO], 0
        mov word [pet+P_DONDE], 0   ; (y hasta dónde puede llegar, como en
        mov ax, [mem_kb]            ; MS-DOS 5: dejando 64 K a lo demás)
        mov cl, 6
        shl ax, cl
        sub ax, 0x1000
        mov [pet+P_DONDE+2], ax
        mov ax, [cf_arg]
        mov [pet+18], ax
        mov [pet+20], cs
        mov al, [cf_uni]
        mov [pet+22], al
        mov ax, si
        mov dx, [cf_tope]
        call dev_llama
        mov ax, [pet+P_DONDE]       ; hasta dónde se queda: si no pasa de
        add ax, 15                  ; donde empieza, es que no se instala
        mov cl, 4
        shr ax, cl
        add ax, [pet+P_DONDE+2]
        mov [cf_tope2], ax          ; (el tope nuevo)
        mov dx, [mem_kb]            ; (y que deje 64 K, por lo menos)
        mov cl, 6
        shl dx, cl
        sub dx, 0x1000
        cmp ax, dx
        ja .no_inst
        cmp ax, [cf_tope]
        ja .instala
.no_inst:
        pop si                      ; (lo de la pila, fuera: SI se pisa ahora)
        ; (auditoría vuelta 2, N8) si una cabecera de antes, de este mismo
        ; archivo, ya está en la cadena, su memoria se queda (si no, se daba a
        ; los programas y se pisaba un controlador en uso)
        mov ax, [cf_bueno]
        test ax, ax
        jz .nada_inst
        mov [cf_tope], ax
        mov al, [cf_uni]
        mov [sv_nbloq], al
.nada_inst:
        mov si, m_cf_dev2
        jmp .dice
.instala:
        mov ax, [cf_tope2]          ; (N8) hasta dónde llega lo ya instalado
        mov [cf_bueno], ax
        mov es, [cf_tope]
        mov ax, [dev_nul+D_SIG]     ; a la cadena, detrás de NUL (como en
        mov [es:si+D_SIG], ax       ; MS-DOS, también los de bloque)
        mov ax, [dev_nul+D_SIG+2]
        mov [es:si+D_SIG+2], ax
        mov [dev_nul+D_SIG], si
        mov [dev_nul+D_SIG+2], es
        test byte [es:si+D_ATR+1], 0x80
        jz .bloque
        test byte [es:si+D_ATR], 3  ; ¿es la consola (un ANSI.SYS)? Desde
        jz .sig                     ; ahora, la consola va por él
        mov [con_dev], si
        mov [con_dev+2], es
        mov [sv_con], si
        mov [sv_con+2], es
        jmp short .sig
.bloque:
        ; de bloque: a cada unidad suya, una letra (mientras queden)
        mov cl, [pet+P_MEDIO]       ; cuántas tiene
        xor ch, ch
        jcxz .sig
        xor dx, dx                  ; DX = cuál, dentro del controlador
.u:
        mov al, [cf_uni]
        cmp al, N_UNI
        jae .sig
        push cx
        push es
        push cs
        pop es
        mov ah, U_TAM
        mul ah
        add ax, u_guardadas
        mov di, ax
        mov bx, ax
        mov cx, U_TAM
        xor al, al
        rep stosb
        pop es
        pop cx
        mov byte [bx + (u_bios - u_ini)], 0x80      ; (no se cambia: como un disco duro)
        mov [bx + (u_dev - u_ini)], si
        mov [bx + (u_dev - u_ini) + 2], es
        mov [bx + (u_sub - u_ini)], dl
        push es                     ; sus medidas: la tabla que ha dado tiene
        push si                     ; un puntero por unidad
        les si, [pet+18]
        add si, dx
        add si, dx
        mov ax, [es:si]
        mov [bx + (u_bpb - u_ini)], ax
        mov [bx + (u_bpb - u_ini) + 2], es
        pop si
        pop es
        mov bl, [cf_uni]
        xor bh, bh
        mov byte [u_hay+bx], 1
        inc byte [cf_uni]
        inc dx
        loop .u
.sig:
        push cs
        pop es
        pop si                      ; ¿hay otra cabecera en el archivo?
        cmp si, 0xFFFF
        je .fin
        jmp .cab
.fin:
        mov ax, [cf_tope2]
        mov [cf_tope], ax
        mov al, [cf_uni]            ; (para la lista de INT 21h/52h)
        mov [sv_nbloq], al
        ret

; «CONFIG.SYS: », el mensaje SI y la línea que se ha leído (una sola vez para
; todos los de CONFIG.SYS: adelgazar, auditoría vuelta 2)
cf_dice:
        push si
        mov si, m_cf
        call pon_cad
        pop si
        call pon_cad
        mov si, linea
        call pon_cad
        jmp pon_nl

t_config    db "\CONFIG.SYS", 0
m_cf        db "CONFIG.SYS: ", 0
m_cf_dev    db "no se puede cargar el controlador: ", 0
m_cf_dev2   db "el controlador no se ha instalado: ", 0
t_cfg86     db "\CONFIG86.BIN", 0
m_sin_cfg86 db "Sin CONFIG86.BIN: no se lee CONFIG.SYS.", 10, 0
m_mal_cfg86 db "CONFIG86.BIN no es de este núcleo: no se lee CONFIG.SYS.", 10, 0
