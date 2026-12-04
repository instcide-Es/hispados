; =============================================================================
;  VELOCIDA.COM - la velocidad real del equipo (Hispa-8086)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Reconoce el procesador (8088, 8086, NEC V20 y V30, 80188 y 80186, 80286,
;  y si es de 32 bits) y el coprocesador (8087, 80287, 387 o ninguno), mide
;  los MHz de verdad con el temporizador del PC (el 8253, a 1,193182 MHz) y
;  pasa unas pruebas propias: enteros, coma flotante (con el coprocesador si
;  lo hay, y si no por programa), memoria, vídeo y disco (solo leyendo).
;  Compara con un IBM PC-XT (8088 a 4,77 MHz) = 1,00: de dónde salen esas
;  referencias lo cuenta docs/8086/VELOCIDAD.md.
;
;    VELOCIDA        mide y enseña el resultado
;    VELOCIDA /L     y además lo añade al final de VELOCIDA.TXT
;    VELOCIDA /S     la coma flotante por programa aunque haya coprocesador
;    VELOCIDA /T     y el resultado, en texto, por la salida (> PRN, > ARCHIVO)
;    VELOCIDA /C     (para la batería) la comprobación de las cuentas
;
;  Todo en modo real y con instrucciones del 8086 («cpu 8086»), salvo las
;  pocas de la detección que solo se ejecutan cuando ya se sabe que el
;  procesador las tiene. La pantalla se lee igual en monocromo (MDA,
;  Hércules) que en color: solo usa claro, normal y vídeo inverso.
; =============================================================================
        cpu 8086
        org 0x100
%ifdef MAPA
        [map symbols velocida.map]  ; (para prueba/velocidad_xt.py)
%endif

; los procesadores (p_tipo)
P_8088  equ 0
P_8086  equ 1
P_V20   equ 2
P_V30   equ 3
P_188   equ 4
P_186   equ 5
P_286   equ 6
P_386   equ 7
P_486   equ 8
P_586   equ 9

; los coprocesadores (f_tipo)
F_NO    equ 0
F_8087  equ 1
F_287   equ 2
F_387   equ 3

; los colores: los mismos en monocromo y en color
A_NOR   equ 0x07
A_CLARO equ 0x0F
A_INV   equ 0x70

; cuánto dura cada prueba, en tics del temporizador (1193182 = un segundo)
DUR_ENT equ 1193182
DUR_FLO equ 1193182
DUR_MEM equ 596591
DUR_VID equ 596591

MEM_PAL equ 2048                    ; la prueba de memoria copia 4 K
DISCO_PISTAS equ 4                  ; los cilindros que se leen del disco
DISCO_MAX equ 18                    ; lo más que se lee de una pista

; Una instrucción del coprocesador: el 8087 necesita un WAIT delante de cada
; una (el 287 y los siguientes ya esperan solos, y no les estorba)
%macro F 1+
        fwait
        %1
%endmacro

; =============================================================================
inicio:
        cld
        mov sp, pila_fin
        mov di, bss_ini             ; (lo que no va en el archivo, a cero)
        mov cx, (pila_fin - bss_ini) / 2
        xor ax, ax
        rep stosw
        mov word [crudo_i], crudo
        call lee_opciones
        cmp byte [o_ayuda], 0
        je .sigue
        mov dx, m_ayuda
        mov ah, 9
        int 0x21
        mov ax, 0x4C00
        int 0x21
.sigue:
        call cpu_reconoce
        call fpu_reconoce
        cmp byte [o_comprueba], 0
        je .normal
        jmp comprobacion
.normal:
        call video_reconoce
        call pit_modo2
        call pinta_marco
        call pinta_equipo
        ; el reloj
        mov si, m_midiendo_reloj
        call estado
        call mhz_mide
        call pinta_mhz
        ; las pruebas
        mov si, m_midiendo_ent
        call estado
        mov bx, ent_vuelta
        mov ax, DUR_ENT & 0xFFFF
        mov dx, DUR_ENT >> 16
        call banco
        mov di, r_ent
        call guarda_ritmo
        mov si, m_midiendo_flo
        call estado
        mov bx, flo_vuelta_prog
        cmp byte [f_usa], 0
        je .flo_prog
        mov bx, flo_vuelta_fpu
.flo_prog:
        mov ax, DUR_FLO & 0xFFFF
        mov dx, DUR_FLO >> 16
        call banco
        mov di, r_flo
        call guarda_ritmo
        mov si, m_midiendo_mem
        call estado
        mov bx, mem_vuelta
        mov ax, DUR_MEM & 0xFFFF
        mov dx, DUR_MEM >> 16
        call banco
        mov di, r_mem
        call guarda_ritmo
        mov si, m_midiendo_vid
        call estado
        call pantalla_guarda
        mov bx, vid_vuelta
        mov ax, DUR_VID & 0xFFFF
        mov dx, DUR_VID >> 16
        call banco
        mov di, r_vid
        call guarda_ritmo
        mov si, m_midiendo_dis
        call estado
        call disco_mide
        call pit_modo3
        ; el resultado
        mov si, m_vacio
        call estado
        call pinta_resultado
        cmp byte [o_lista], 0
        je .sin_lista
        call guarda_lista
.sin_lista:
        cmp byte [o_texto], 0
        je .sin_texto
        mov byte [o_lista], 2       ; (lo mismo, por la salida)
        call guarda_lista
.sin_texto:
        ; el cursor, debajo de todo, para que el indicador salga ahí
        mov ah, 2
        mov bh, [v_pagina]
        mov dx, 0x1700
        int 0x10
        mov ax, 0x4C00
        int 0x21

; ---- las opciones: /L, /S, /C y /? ----
lee_opciones:
        mov si, 0x81
        mov cl, [0x80]
        xor ch, ch
.lazo:
        jcxz .fin
        lodsb
        dec cx
        cmp al, '/'
        jne .lazo
        jcxz .fin
        lodsb
        dec cx
        and al, 0xDF                ; a mayúsculas
        cmp al, 'L'
        jne .no_l
        mov byte [o_lista], 1
.no_l:
        cmp al, 'S'
        jne .no_s
        mov byte [o_soft], 1
.no_s:
        cmp al, 'T'
        jne .no_t
        mov byte [o_texto], 1
.no_t:
        cmp al, 'C'
        jne .no_c
        mov byte [o_comprueba], 1
.no_c:
        cmp al, '?' & 0xDF
        jne .lazo
        mov byte [o_ayuda], 1
        jmp .lazo
.fin:
        ret

; =============================================================================
;  El procesador
; =============================================================================
; deja en [p_tipo] uno de los P_*. Cada prueba solo usa lo que ya se sabe que
; el procesador tiene
cpu_reconoce:
        pushf
        ; PUSH SP: hasta el 80186 (y los NEC) se guarda SP ya restado; del
        ; 286 en adelante, el de antes
        push sp
        pop ax
        cmp ax, sp
        jne .antiguo
        ; 286 o más: en el 286, en modo real, los bits 12 a 14 de las
        ; banderas se quedan siempre a cero
        mov byte [p_tipo], P_286
        pushf
        pop ax
        or ax, 0x7000
        push ax
        popf
        pushf
        pop ax
        test ax, 0x7000
        jz .fin
        ; 386 o más: el 486 deja cambiar el bit AC (18) de las banderas de
        ; 32 bits; y si deja cambiar el ID (21), tiene CPUID
        cpu 386
        mov byte [p_tipo], P_386
        mov [sp_guarda], sp
        and sp, 0xFFFC              ; (con AC puesto, la pila alineada)
        pushfd
        pop eax
        mov [efl], eax
        xor eax, 0x00040000
        push eax
        popfd
        pushfd
        pop eax
        push dword [efl]
        popfd
        xor eax, [efl]
        test eax, 0x00040000
        jz .fin32
        mov byte [p_tipo], P_486
        mov eax, [efl]
        xor eax, 0x00200000
        push eax
        popfd
        pushfd
        pop eax
        push dword [efl]
        popfd
        xor eax, [efl]
        test eax, 0x00200000
        jz .fin32
        ; tiene CPUID: la familia 5 o más es un Pentium o posterior
        xor eax, eax
        cpu 586
        cpuid
        cmp eax, 1
        jb .fin32
        mov eax, 1
        cpuid
        cpu 386
        and dl, 0x10                ; (el TSC: los MHz, con RDTSC)
        mov [p_tsc], dl
        shr ax, 8
        and al, 0x0F
        cmp al, 5
        jb .fin32
        mov byte [p_tipo], P_586
.fin32:
        mov sp, [sp_guarda]
        jmp .fin
        cpu 8086
.antiguo:
        ; el 80186 y el 80188 no desplazan más de 31 veces (33 se queda en
        ; 1); el 8086, el 8088 y los NEC, sí
        mov byte [p_tipo], P_188
        mov ax, 0xFFFF
        mov cl, 33
        shl ax, cl
        jnz .cola
        ; los NEC V20 y V30 hacen AAD siempre en base 10; los de Intel, en
        ; la base del octeto que le sigue (aquí, 16): 1*16+1 = 11h
        mov byte [p_tipo], P_V20
        mov ax, 0x0101
        db 0xD5, 0x10               ; AAD 16
        cmp al, 0x0B
        je .cola
        mov byte [p_tipo], P_8088
.cola:
        ; el bus: los de 8 bits (8088, V20, 80188) leen por delante 4
        ; octetos del programa; los de 16 (8086, V30, 80186), 6. REP STOSB
        ; hacia atrás cambia, ya con la cola llena, el INC DX que está 4
        ; octetos detrás de él por un NOP: la cola de 4 no lo tiene aún y
        ; lee el NOP; la de 6 ya tenía el INC DX y lo ejecuta
        push es
        push cs
        pop es
        mov di, .cola_nop + 7
        mov al, 0x90
        mov cx, 8
        xor dx, dx
        cli
        std
        rep stosb
.cola_ini:
        nop                         ; +0
        nop                         ; +1
        nop                         ; +2
        nop                         ; +3
.cola_nop:
        inc dx                      ; +4: aquí escribe el último STOSB
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        cld
        sti
        pop es
        mov byte [.cola_nop], 0x42   ; (vuelve a ser INC DX)
        add [p_tipo], dl            ; (+1: el de 16 bits de cada pareja)
.fin:
        popf
        ret

; =============================================================================
;  El coprocesador
; =============================================================================
; deja en [f_tipo] uno de los F_*, y en [f_usa] si la coma flotante va por él
fpu_reconoce:
        mov byte [f_tipo], F_NO
        mov byte [f_usa], 0
        fninit                      ; (sin WAIT: sin coprocesador no espera a nadie)
        mov cx, 40
.e1:    loop .e1
        mov word [f_cw], 0
        fnstcw [f_cw]
        mov cx, 40
.e2:    loop .e2
        mov ax, [f_cw]
        and ax, 0x103F
        cmp ax, 0x003F
        jne .fin
        mov word [f_sw], 0x5A5A
        fnstsw [f_sw]
        mov cx, 40
.e3:    loop .e3
        cmp byte [f_sw], 0
        jne .fin
        ; lo hay. Con un 8086, 8088, V20 o 80186 tiene que ser un 8087;
        ; con los demás, el infinito dice si es del 287 o de después: el
        ; 8087 y el 287 empiezan con el infinito «proyectivo» (+inf = -inf)
        mov byte [f_tipo], F_8087
        cmp byte [p_tipo], P_286
        jb .hay
        mov byte [f_tipo], F_287
        F fld1
        F fldz
        F fdivp st1, st0            ; 1/0 = infinito
        F fld st0
        F fchs                      ; - infinito
        F fcompp
        F fstsw [f_sw]
        fwait
        mov ah, [f_sw+1]
        sahf                        ; (C3 -> ZF)
        je .hay
        mov byte [f_tipo], F_387
.hay:
        F fninit
        fwait
        cmp byte [o_soft], 0
        jne .fin
        mov byte [f_usa], 1
.fin:
        ret

; =============================================================================
;  El temporizador: el canal 0 del 8253/8254 en modo 2 (cuenta de 65536 a 1
;  y vuelve a empezar: la misma interrupción de 18,2 veces por segundo que
;  pone la BIOS en modo 3, pero se puede leer sin trucos)
; =============================================================================
pit_modo2:
        cli
        mov al, 0x34                ; canal 0, los dos octetos, modo 2
        out 0x43, al
        xor al, al
        out 0x40, al
        out 0x40, al
        sti
        ret
pit_modo3:
        cli
        mov al, 0x36                ; el de la BIOS: modo 3
        out 0x43, al
        xor al, al
        out 0x40, al
        out 0x40, al
        sti
        ret
; el contador del canal 0 -> AX. Con las interrupciones cerradas
pit_lee:
        xor al, al                  ; se congela la cuenta
        out 0x43, al
        in al, 0x40
        mov ah, al
        in al, 0x40
        xchg al, ah
        ret
; la hora fina: DX:AX = tics del temporizador (los de la BIOS * 65536 + lo
; que lleva contado el canal 0). Si la interrupción del reloj está pedida y
; aún no atendida (el contador acaba de volver a empezar), el tic de la BIOS
; aún no se ha sumado: se suma aquí. Y nunca va hacia atrás: si da menos
; que la vez anterior (y por menos de un tic), es que el contador ha vuelto a
; empezar y la interrupción aún no ha llegado (en un PC de verdad no pasa; en
; los emuladores, sí, que la avisan tarde): se cuenta ese tic
lee_tiempo:
        push bx
        push es
        xor ax, ax
        mov es, ax
        cli
        call pit_lee
        neg ax                      ; lo contado desde el último tic
        mov dx, [es:0x46C]
        mov bx, ax
        mov al, 0x0A                ; (OCW3: leer las peticiones, IRR)
        out 0x20, al
        in al, 0x20
        test al, 1
        jz .listo
        cmp bx, 0x8000
        jae .listo
        inc dx
.listo:
        sti
        mov ax, bx
        mov bx, [t_ult]
        sub bx, ax
        mov bx, [t_ult+2]
        sbb bx, dx                  ; BX = lo que va hacia atrás, por arriba
        jnz .guarda                 ; (0: menos de un tic hacia atrás, o igual)
        cmp ax, [t_ult]
        je .guarda
        inc dx
.guarda:
        mov [t_ult], ax
        mov [t_ult+2], dx
        pop es
        pop bx
        ret

; =============================================================================
;  Los MHz: SHL AX,CL con CL = 31 tarda lo mismo siempre en cada procesador
;  de 16 bits (8088/8086: 8+4n = 132 ciclos; NEC: 7+n = 38; 80186/80188 y
;  286: 5+n = 36). Se cronometran dos bucles, uno con 16 y otro con 32
;  desplazamientos por vuelta: la diferencia son 16 por vuelta, sin lo que
;  cuesta dar la vuelta. Son dos octetos que tardan mucho: la cola siempre
;  está llena y el refresco de la memoria no los retrasa.
;  En el 386 y el 486 el SHL dura solo 3 ciclos y puede ir más deprisa de lo
;  que se lee el código (un 386SX, memoria con esperas): ahí los bucles se
;  cambian por AAM (D4 0A, también dos octetos), que dura 17 ciclos en el 386
;  y 15 en el 486. Y con TSC (Pentium, algunos 486) se cuentan los ciclos con
;  RDTSC durante el bucle largo: ya no depende de ninguna tabla.
;  Si la cifra sale por encima de lo que da ese procesador (mhz_tope) o por
;  debajo de 1 MHz, es un emulador o algo muy rápido: [mhz_raro] = 1.
; =============================================================================
mhz_mide:
        mov word [mhz10], 0
        mov word [mhz10+2], 0
        mov bl, [p_tipo]
        xor bh, bh
        mov al, [ciclos_shl+bx]
        xor ah, ah
        mov [m_ciclos], ax
        or ax, ax
        jz .fin                     ; (no se sabe: no se mide)
        cmp bl, P_386               ; de 32 bits: AAM en vez de SHL
        jb .calibra0
        mov ax, 0x0AD4
        push es
        push cs
        pop es
        mov di, mhz_corto.lazo
        mov cx, 16
        rep stosw
        mov di, mhz_largo.lazo
        mov cl, 32
        rep stosw
        pop es
.calibra0:
        ; cuántas vueltas: se dobla hasta que el bucle largo pase de 16384
        ; tics (unos 14 ms)
        mov word [m_n], 1
.calibra:
        mov cx, [m_n]
        call mhz_largo
        cmp ax, 16384
        jae .medida
        cmp word [m_n], 32768
        jae .medida
        shl word [m_n], 1
        jmp .calibra
.medida:
        cmp byte [p_tsc], 0
        je .tres
        ; con TSC: una medida del bucle largo, con sus ciclos contados
        mov cx, [m_n]
        call mhz_largo
        xor dx, dx
        call i2f
        mov [f_t1], ax
        mov [f_t1+2], dx
        mov ax, [m_tsc]
        mov dx, [m_tsc+2]
        jmp .ciclos
.tres:
        ; tres veces cada uno, y el menor de cada
        mov word [m_a], 0xFFFF
        mov word [m_b], 0xFFFF
        mov byte [m_vez], 3
.otra:
        mov cx, [m_n]
        call mhz_corto
        cmp ax, [m_a]
        jae .no_a
        mov [m_a], ax
.no_a:
        mov cx, [m_n]
        call mhz_largo
        cmp ax, [m_b]
        jae .no_b
        mov [m_b], ax
.no_b:
        dec byte [m_vez]
        jnz .otra
        mov ax, [m_b]
        sub ax, [m_a]
        jbe .fin
        ; MHz * 10 = vueltas * 16 * ciclos * 1,193182 * 10 / tics
        xor dx, dx
        call i2f
        mov [f_t1], ax
        mov [f_t1+2], dx
        mov ax, [m_ciclos]
        mov cl, 4
        shl ax, cl
        mul word [m_n]
.ciclos:
        call i2f
        mov [f_t2], ax
        mov [f_t2+2], dx
        mov si, f_t2
        mov di, k_pit10
        mov bp, f_t2
        call f_mul
        mov si, f_t2
        mov di, f_t1
        mov bp, f_t2
        call f_div
        mov si, f_t2
        call f2i_redondo
        mov [mhz10], ax
        mov [mhz10+2], dx
        ; ¿creíble? Entre 1 MHz y el tope de ese procesador (0: sin tope)
        mov byte [mhz_raro], 1
        or dx, dx
        jnz .fin
        cmp ax, 10
        jb .fin
        mov bl, [p_tipo]
        xor bh, bh
        mov cx, ax
        mov al, 100
        mul byte [mhz_tope+bx]      ; en décimas de MHz
        xchg ax, cx
        jcxz .creible
        cmp ax, cx
        ja .fin
.creible:
        mov byte [mhz_raro], 0
.fin:
        ret
; los dos bucles: CX vueltas -> AX tics
mhz_corto:
        mov bx, cx
        mov cl, 31
        cli
        call pit_lee
        mov [m_t0], ax
.lazo:
        times 16 shl ax, cl
        dec bx
        jnz .lazo
        call pit_lee
        sti
        neg ax
        add ax, [m_t0]
        ret
mhz_largo:
        mov bx, cx
        mov cl, 31
        cli
        call pit_lee
        mov [m_t0], ax
        cmp byte [p_tsc], 0
        je .lazo
        cpu 586
        rdtsc
        mov [m_tsc], eax
        cpu 8086
.lazo:
        times 32 shl ax, cl
        dec bx
        jnz .lazo
        cmp byte [p_tsc], 0
        je .sin_tsc
        cpu 586
        rdtsc
        sub eax, [m_tsc]
        mov [m_tsc], eax
        cpu 8086
.sin_tsc:
        call pit_lee
        sti
        neg ax
        add ax, [m_t0]
        ret

; =============================================================================
;  El banco de pruebas: llama a la rutina BX una vez y otra durante DX:AX
;  tics del temporizador. Deja las vueltas en [b_n] y los tics que han
;  pasado en [b_t] (los dos de 32 bits)
; =============================================================================
banco:
        mov [b_rut], bx
        mov [b_dur], ax
        mov [b_dur+2], dx
        xor ax, ax
        mov [b_n], ax
        mov [b_n+2], ax
        call lee_tiempo
        mov [b_t0], ax
        mov [b_t0+2], dx
.lazo:
        call [b_rut]
        add word [b_n], 1
        adc word [b_n+2], 0
        call lee_tiempo
        sub ax, [b_t0]
        sbb dx, [b_t0+2]
        cmp dx, [b_dur+2]
        jb .lazo
        ja .fin
        cmp ax, [b_dur]
        jb .lazo
.fin:
        mov [b_t], ax
        mov [b_t+2], dx
        ret
; las vueltas por segundo (b_n * 1193182 / b_t), en coma flotante, a [DI]
guarda_ritmo:
        push di
        ; (y las cifras tal cual, para VELOCIDA.TXT)
        mov di, [crudo_i]
        mov si, b_n
        mov cx, 4
        rep movsw
        mov [crudo_i], di
        mov ax, [b_n]
        mov dx, [b_n+2]
        call i2f
        mov [f_t1], ax
        mov [f_t1+2], dx
        mov ax, [b_t]
        mov dx, [b_t+2]
        call i2f
        mov [f_t2], ax
        mov [f_t2+2], dx
        pop bp
        mov si, f_t1
        mov di, k_pit
        call f_mul
        mov si, bp
        mov di, f_t2
        call f_div
        ret

; =============================================================================
;  La prueba de enteros: una vuelta hace un poco de todo lo que hace un
;  programa corriente (llamadas con parámetros en la pila, registros por
;  puntero, copiar y comparar texto, tablas, multiplicar y dividir, elegir
;  entre casos, contar letras). Es nuestra: no es el Dhrystone
; =============================================================================
ent_vuelta:
        ; una llamada con dos parámetros y dos variables locales, como en C
        push word [e_a]
        push word [e_b]
        call ent_suma
        add sp, 4
        mov [e_c], ax
        ; un registro, por puntero
        mov bx, e_reg
        mov [bx+2], ax
        mov cx, [bx+4]
        add cx, [bx+2]
        mov [bx+6], cx
        inc word [bx]
        ; copiar 30 letras y compararlas
        mov si, e_cad1
        mov di, e_cad2
        mov cx, 30
        rep movsb
        mov si, e_cad1
        mov di, e_cad2
        mov cx, 30
        repe cmpsb
        je .iguales
        inc word [e_mal]
.iguales:
        ; una tabla de diez: t[i] += 3*i
        xor si, si
        xor dx, dx
.tabla:
        add [e_tab+si], dx
        add dx, 3
        inc si
        inc si
        cmp si, 20
        jb .tabla
        ; una matriz de 10x10: m[i][j] += 1, con i*10 = i*8 + i*2
        mov ax, [e_i]
        mov bx, ax
        shl bx, 1
        shl ax, 1
        shl ax, 1
        shl ax, 1
        add bx, ax
        add bx, [e_j]
        inc byte [e_mat+bx]
        mov ax, [e_i]               ; i = (i + 7) mod 10
        add ax, 7
        cmp ax, 10
        jb .i_bien
        sub ax, 10
.i_bien:
        mov [e_i], ax
        mov ax, [e_j]               ; j = (j + 3) mod 10
        add ax, 3
        cmp ax, 10
        jb .j_bien
        sub ax, 10
.j_bien:
        mov [e_j], ax
        ; multiplicar y dividir
        mov ax, [e_c]
        mov cx, 7
        mul cx
        mov cx, 13
        div cx
        mov [e_d], ax
        add [e_d+2], dx
        ; elegir entre cuatro casos según la vuelta
        mov bx, [e_n]
        inc word [e_n]
        and bx, 3
        shl bx, 1
        jmp [e_casos+bx]
.caso0:
        add word [e_reg+6], 5
        jmp .casos_fin
.caso1:
        mov ax, [e_d]
        xor [e_reg+4], ax
        jmp .casos_fin
.caso2:
        dec word [e_reg+2]
        jmp .casos_fin
.caso3:
        mov ax, [e_tab+4]
        and ax, 0x00FF
        mov [e_tab], ax
.casos_fin:
        ; contar las vocales del texto
        mov si, e_cad2
        mov cx, 30
        xor dx, dx
.letra:
        lodsb
        cmp al, 'a'
        je .vocal
        cmp al, 'e'
        je .vocal
        cmp al, 'o'
        jne .no_vocal
.vocal:
        inc dx
.no_vocal:
        loop .letra
        add [e_vocales], dx
        ret
ent_suma:
        push bp
        mov bp, sp
        sub sp, 4
        mov ax, [bp+4]
        add ax, [bp+6]
        mov [bp-2], ax
        mov cx, [bp-2]
        shl cx, 1
        mov [bp-4], cx
        sub ax, [bp-4]
        neg ax
        mov sp, bp
        pop bp
        ret

; =============================================================================
;  La prueba de coma flotante: cuatro vueltas, desde los mismos valores,
;  de una cuenta del estilo de la del Whetstone (su «módulo 2»), con una
;  división: 12 sumas o restas, 3 multiplicaciones y 1 división por vuelta.
;  Por programa (precisión simple, IEEE) o con el coprocesador
; =============================================================================
flo_vuelta_prog:
        mov si, k_x
        mov di, x1
        mov cx, 8
        rep movsw
        mov byte [x_vez], 4
.vuelta:
        ; x1 = (x1 + x2 + x3 - x4) * t
        mov si, x1
        mov di, x2
        mov bp, f_a
        call f_add
        mov si, f_a
        mov di, x3
        call f_add
        mov si, f_a
        mov di, x4
        call f_sub
        mov si, f_a
        mov di, k_t
        mov bp, x1
        call f_mul
        ; x2 = (x1 + x2 - x3 + x4) * t
        mov si, x1
        mov di, x2
        mov bp, f_a
        call f_add
        mov si, f_a
        mov di, x3
        call f_sub
        mov si, f_a
        mov di, x4
        call f_add
        mov si, f_a
        mov di, k_t
        mov bp, x2
        call f_mul
        ; x3 = (x1 - x2 + x3 + x4) * t
        mov si, x1
        mov di, x2
        mov bp, f_a
        call f_sub
        mov si, f_a
        mov di, x3
        call f_add
        mov si, f_a
        mov di, x4
        call f_add
        mov si, f_a
        mov di, k_t
        mov bp, x3
        call f_mul
        ; x4 = (x2 + x3 + x4 - x1) / t2
        mov si, x2
        mov di, x3
        mov bp, f_a
        call f_add
        mov si, f_a
        mov di, x4
        call f_add
        mov si, f_a
        mov di, x1
        call f_sub
        mov si, f_a
        mov di, k_t2
        mov bp, x4
        call f_div
        dec byte [x_vez]
        jnz .vuelta
        ret

flo_vuelta_fpu:
        mov byte [x_vez], 4
        F fld dword [k_x]
        F fstp dword [x1]
        F fld dword [k_x+4]
        F fstp dword [x2]
        F fld dword [k_x+8]
        F fstp dword [x3]
        F fld dword [k_x+12]
        F fstp dword [x4]
.vuelta:
        F fld dword [x1]
        F fadd dword [x2]
        F fadd dword [x3]
        F fsub dword [x4]
        F fmul dword [k_t]
        F fstp dword [x1]
        F fld dword [x1]
        F fadd dword [x2]
        F fsub dword [x3]
        F fadd dword [x4]
        F fmul dword [k_t]
        F fstp dword [x2]
        F fld dword [x1]
        F fsub dword [x2]
        F fadd dword [x3]
        F fadd dword [x4]
        F fmul dword [k_t]
        F fstp dword [x3]
        F fld dword [x2]
        F fadd dword [x3]
        F fadd dword [x4]
        F fsub dword [x1]
        F fdiv dword [k_t2]
        F fstp dword [x4]
        dec byte [x_vez]
        jnz .vuelta
        fwait
        ret

; =============================================================================
;  La memoria: copiar 4 K (REP MOVSW), y el vídeo: escribir la pantalla
;  entera (la misma que hay: no se nota) en su memoria
; =============================================================================
mem_vuelta:
        mov si, mem_a
        mov di, mem_b
        mov cx, MEM_PAL
        rep movsw
        ret
vid_vuelta:
        push es
        mov es, [v_seg]
        mov si, pant_copia
        xor di, di
        mov cx, 2000
        rep movsw
        pop es
        ret
pantalla_guarda:
        push ds
        mov ds, [v_seg]
        xor si, si
        mov di, pant_copia
        mov cx, 2000
        rep movsw
        pop ds
        ret

; =============================================================================
;  El disco: se leen (solo leer) las primeras pistas de la unidad de la que
;  se ha lanzado el programa, A:, B: o C:, de una pista entera cada vez
; =============================================================================
disco_mide:
        mov byte [d_hay], 0
        mov ah, 0x19
        int 0x21
        add al, 'A'
        mov [d_letra], al
        cmp al, 'C'
        ja .fin
        mov dl, 0x80
        je .duro
        mov dl, al
        sub dl, 'A'
        mov [d_bios], dl
        ; un disquete: la geometría, de su sector de arranque
        mov cx, 0x0001
        xor dh, dh
        mov al, 1
        call disco_lee
        jc .fin
        mov ax, [bx+0x18]           ; sectores por pista
        mov dx, [bx+0x1A]           ; caras
        jmp .geometria
.duro:
        mov [d_bios], dl
        mov ah, 8
        push es
        int 0x13
        pop es
        jc .fin
        mov al, cl
        and ax, 0x003F
        mov dl, dh
        xor dh, dh
        inc dx
.geometria:
        or ax, ax
        jz .fin
        cmp ax, DISCO_MAX
        jbe .spt
        mov ax, DISCO_MAX
.spt:
        mov [d_spt], al
        or dx, dx
        jz .fin
        cmp dx, 2
        jbe .caras
        mov dx, 2
.caras:
        mov [d_caras], dl
        ; la primera pista, sin cronometrar: que arranque el motor y la
        ; cabeza vaya al principio
        mov cx, 0x0001
        xor dh, dh
        mov al, [d_spt]
        call disco_lee
        jc .fin
        call lee_tiempo
        mov [b_t0], ax
        mov [b_t0+2], dx
        mov word [d_octetos], 0
        mov word [d_octetos+2], 0
        mov byte [d_cil], 0
.cilindro:
        mov byte [d_cara], 0
.cara:
        mov ch, [d_cil]
        mov cl, 1
        mov dh, [d_cara]
        mov al, [d_spt]
        call disco_lee
        jc .fin
        mov al, [d_spt]
        xor ah, ah
        mov cl, 9
        shl ax, cl
        add [d_octetos], ax
        adc word [d_octetos+2], 0
        inc byte [d_cara]
        mov al, [d_cara]
        cmp al, [d_caras]
        jb .cara
        inc byte [d_cil]
        cmp byte [d_cil], DISCO_PISTAS
        jb .cilindro
        call lee_tiempo
        sub ax, [b_t0]
        sbb dx, [b_t0+2]
        mov [b_t], ax
        mov [b_t+2], dx
        mov ax, [d_octetos]
        mov dx, [d_octetos+2]
        mov [b_n], ax
        mov [b_n+2], dx
        mov di, r_dis
        call guarda_ritmo           ; (octetos por segundo)
        mov byte [d_hay], 1
.fin:
        ret
; lee AL sectores de la pista CH, sector CL, cara DH de [d_bios], al búfer
; (que no cruza una frontera de 64 K, por el DMA). Lo intenta tres veces.
; Vuelve BX = el búfer y CF si no ha podido
disco_lee:
        mov [d_n], al
        mov byte [d_intentos], 3
.otra:
        call disco_bufer
        mov dl, [d_bios]
        mov al, [d_n]
        mov ah, 2
        push cx
        push dx
        push bx
        int 0x13
        pop bx
        pop dx
        pop cx
        jnc .bien
        xor ah, ah
        int 0x13
        dec byte [d_intentos]
        jnz .otra
        stc
.bien:
        ret
; BX = un búfer de 9 K que no cruza una frontera de 64 K
disco_bufer:
        push ax
        push cx
        push dx
        mov ax, ds
        mov cl, 4
        shl ax, cl                  ; (la dirección física, sus 16 bits de abajo)
        add ax, disco_buf
        mov bx, disco_buf
        add ax, DISCO_MAX * 512
        jnc .bien                   ; no cruza
        jz .bien                    ; acaba justo en la frontera
        add bx, DISCO_MAX * 512
.bien:
        pop dx
        pop cx
        pop ax
        ret

; =============================================================================
;  Coma flotante por programa: números de precisión simple (IEEE, 32 bits),
;  con la mantisa cortada (sin redondear), sin infinitos de verdad ni
;  números «subnormales» (se quedan en cero). [BP] = [SI] op [DI]
; =============================================================================
; [SI] -> AX = mantisa baja, DL = mantisa alta (con su 1 delante),
; DH = signo (80h o 0), CH = exponente (0: es cero)
desempaqueta:
        mov ax, [si]
        mov dx, [si+2]
        mov cx, dx
        shl cx, 1
        or dl, 0x80
        and dh, 0x80
        ret
; DL:AX mantisa (con el bit 23 puesto), CX exponente (con signo), DH signo
; -> [BP]
empaqueta:
        cmp cx, 0
        jle .cero
        cmp cx, 255
        jge .grande
        mov [bp], ax
        and dl, 0x7F
        shr cx, 1
        jnc .par
        or dl, 0x80
.par:
        or cl, dh
        mov [bp+2], dl
        mov [bp+3], cl
        ret
.cero:
        xor ax, ax
        mov [bp], ax
        mov [bp+2], ax
        ret
.grande:                            ; (lo más grande que hay)
        mov word [bp], 0xFFFF
        mov al, 0x7F
        or al, dh
        mov byte [bp+2], 0x7F
        mov [bp+3], al
        ret

f_sub:
        mov byte [fs_cambia], 0x80
        jmp f_suma
f_add:
        mov byte [fs_cambia], 0
f_suma:
        push si
        mov si, di
        call desempaqueta           ; B
        xor dh, [fs_cambia]
        mov [fb_m], ax
        mov [fb_h], dl
        mov [fb_s], dh
        mov [fb_e], ch
        pop si
        call desempaqueta           ; A
        or ch, ch
        jnz .a_no_cero
        ; A = 0: el resultado es B
        mov ax, [fb_m]
        mov dl, [fb_h]
        mov dh, [fb_s]
        mov cl, [fb_e]
        xor ch, ch
        or cl, cl
        jz .cero
        jmp empaqueta
.cero:
        jmp empaqueta.cero
.a_no_cero:
        cmp byte [fb_e], 0
        jne .los_dos
        mov cl, ch                  ; B = 0: el resultado es A
        xor ch, ch
        jmp empaqueta
.los_dos:
        mov bx, [fb_m]
        mov cl, [fb_e]
        ; que A sea el de exponente mayor
        cmp ch, cl
        jae .orden
        xchg ax, bx
        xchg dl, [fb_h]
        xchg dh, [fb_s]
        xchg ch, cl
.orden:
        mov [fa_e], ch
        mov [fa_s], dh
        sub ch, cl                  ; cuánto se corre B
        cmp ch, 25
        jb .alinea
        mov cl, [fa_e]              ; B no llega a contar
        xor ch, ch
        jmp empaqueta
.alinea:
        mov dh, [fb_h]              ; B = DH:BX
        mov cl, ch
.ocho:
        cmp cl, 8
        jb .bits
        mov bl, bh
        mov bh, dh
        xor dh, dh
        sub cl, 8
        jmp .ocho
.bits:
        or cl, cl
        jz .alineado
.bit:
        shr dh, 1
        rcr bx, 1
        dec cl
        jnz .bit
.alineado:
        mov cl, [fa_e]
        xor ch, ch
        mov ch, [fa_s]
        cmp ch, [fb_s]
        jne .resta
        ; el mismo signo: se suman las mantisas
        xor ch, ch
        add ax, bx
        adc dl, dh
        jnc .suma_bien
        rcr dl, 1
        rcr ax, 1
        inc cx
.suma_bien:
        mov dh, [fa_s]
        jmp empaqueta
.resta:
        xor ch, ch
        sub ax, bx
        sbb dl, dh
        mov dh, [fa_s]
        jnc .resta_bien
        not ax                      ; B era mayor: se cambia el signo
        not dl
        add ax, 1
        adc dl, 0
        mov dh, [fb_s]
.resta_bien:
        mov bx, ax
        or bl, dl
        or bl, ah
        jz .cero
        ; se normaliza
.norm8:
        or dl, dl
        jnz .norm
        mov dl, ah
        mov ah, al
        xor al, al
        sub cx, 8
        jmp .norm8
.norm:
        test dl, 0x80
        jnz .normal
        shl ax, 1
        rcl dl, 1
        dec cx
        jmp .norm
.normal:
        jmp empaqueta

f_mul:
        push si
        mov si, di
        call desempaqueta           ; B
        mov bx, ax
        mov [fb_h], dl
        mov [fb_s], dh
        mov [fb_e], ch
        pop si
        call desempaqueta           ; A
        xor dh, [fb_s]
        mov [fa_s], dh
        or ch, ch
        jz .cero
        mov cl, [fb_e]
        or cl, cl
        jz .cero
        ; el exponente: ea + eb - 127
        mov al, ch
        xor ah, ah
        mov [fa_e2], ax
        mov al, cl
        add [fa_e2], ax
        sub word [fa_e2], 127
        mov ax, [si]                ; (la mantisa baja de A otra vez)
        mov [fa_m], ax
        mov [fa_h], dl
        ; el producto de las mantisas: (ah*2^16 + al) * (bh*2^16 + bl), de
        ; 48 bits; se quedan los 32 de arriba en DI:SI
        mul bx                      ; al * bl
        mov si, dx
        xor di, di
        mov al, [fa_h]
        xor ah, ah
        mul bx                      ; ah * bl
        add si, ax
        adc di, dx
        mov al, [fb_h]
        xor ah, ah
        mul word [fa_m]             ; bh * al
        add si, ax
        adc di, dx
        mov al, [fa_h]
        mul byte [fb_h]             ; ah * bh
        add di, ax
        mov cx, [fa_e2]
        test di, 0x8000
        jnz .alto
        shl si, 1
        rcl di, 1
        jmp .mantisa
.alto:
        inc cx
.mantisa:
        ; la mantisa: los 24 bits de arriba de DI:SI
        mov ax, si
        mov al, ah
        mov dx, di
        mov ah, dl
        mov dl, dh
        mov dh, [fa_s]
        jmp empaqueta
.cero:
        jmp empaqueta.cero

f_div:
        push si
        mov si, di
        call desempaqueta           ; B
        mov bx, ax
        mov [fb_h], dl
        mov [fb_s], dh
        mov [fb_e], ch
        pop si
        call desempaqueta           ; A
        xor dh, [fb_s]
        mov [fa_s], dh
        or ch, ch
        jz .cero
        mov cl, [fb_e]
        or cl, cl
        jz .grande
        ; el exponente: ea - eb + 127
        mov [fa_h], dl
        mov dl, ch
        xor dh, dh
        xor ch, ch
        sub dx, cx
        add dx, 127
        mov [fa_e2], dx
        ; resto = A (DX:AX), divisor = B (CX:BX)
        mov dl, [fa_h]
        xor dh, dh
        mov cl, [fb_h]
        xor ch, ch
        ; si A < B, A * 2 y un exponente menos
        cmp dx, cx
        ja .listo
        jb .dobla
        cmp ax, bx
        jae .listo
.dobla:
        shl ax, 1
        rcl dx, 1
        dec word [fa_e2]
.listo:
        xor si, si
        xor di, di
        mov byte [fd_n], 24
.bit:
        shl di, 1
        rcl si, 1
        cmp dx, cx
        jb .no
        ja .resta
        cmp ax, bx
        jb .no
.resta:
        sub ax, bx
        sbb dx, cx
        or di, 1
.no:
        shl ax, 1
        rcl dx, 1
        dec byte [fd_n]
        jnz .bit
        mov ax, di
        mov dx, si
        mov dh, [fa_s]
        mov cx, [fa_e2]
        jmp empaqueta
.cero:
        jmp empaqueta.cero
.grande:
        jmp empaqueta.grande

; DX:AX (sin signo) -> DX:AX en coma flotante
i2f:
        mov cx, ax
        or cx, dx
        jz .fin
        mov cx, 150
.baja:
        or dh, dh
        jz .sube
        shr dx, 1
        rcr ax, 1
        inc cx
        jmp .baja
.sube:
        test dl, 0x80
        jnz .listo
        shl ax, 1
        rcl dx, 1
        dec cx
        jmp .sube
.listo:
        push bp
        mov bp, f_i2f
        xor dh, dh
        call empaqueta
        mov ax, [f_i2f]
        mov dx, [f_i2f+2]
        pop bp
.fin:
        ret
; [SI] (positivo) -> DX:AX, redondeado
f2i_redondo:
        push si
        push bp
        mov di, k_medio
        mov bp, f_i2f
        call f_add
        mov si, f_i2f
        call f2i
        pop bp
        pop si
        ret
; [SI] (positivo) -> DX:AX, sin decimales
f2i:
        call desempaqueta
        xor dh, dh
        mov cl, ch
        xor ch, ch
        cmp cx, 127
        jb .cero
        sub cx, 150
        je .fin
        jb .derecha
        cmp cx, 8
        ja .tope
.izq:
        shl ax, 1
        rcl dx, 1
        loop .izq
        ret
.derecha:
        neg cx
.der:
        shr dx, 1
        rcr ax, 1
        loop .der
.fin:
        ret
.cero:
        xor ax, ax
        xor dx, dx
        ret
.tope:
        mov ax, 0xFFFF
        mov dx, ax
        ret

; =============================================================================
;  La pantalla: directa a la memoria de vídeo (B800 en color, B000 en
;  monocromo), con solo tres atributos que se leen igual en todas
; =============================================================================
video_reconoce:
        mov ah, 0x0F
        int 0x10
        mov [v_pagina], bh
        mov word [v_seg], 0xB800
        mov byte [v_tipo], 1        ; CGA
        cmp al, 7
        jne .color
        mov word [v_seg], 0xB000
        mov byte [v_tipo], 0        ; MDA
        ; la Hércules: el bit 7 del puerto 3BAh cambia con el retrazado
        ; vertical; en la MDA, no
        mov dx, 0x3BA
        in al, dx
        and al, 0x80
        mov ah, al
        mov cx, 0x8000
.herc:
        in al, dx
        and al, 0x80
        cmp al, ah
        jne .es_herc
        loop .herc
        jmp .ega
.es_herc:
        mov byte [v_tipo], 2
        jmp .ega
.color:
        cmp al, 2
        je .ega
        cmp al, 3
        je .ega
        mov ax, 0x0003              ; (en modo gráfico o de 40 columnas: el de 80)
        int 0x10
        mov byte [v_pagina], 0
.ega:
        ; la EGA contesta a INT 10h/12h (BL=10h), y la VGA a INT 10h/1Ah
        mov ah, 0x12
        mov bl, 0x10
        int 0x10
        cmp bl, 0x10
        je .fin
        mov byte [v_tipo], 3
        mov ax, 0x1A00
        int 0x10
        cmp al, 0x1A
        jne .fin
        mov byte [v_tipo], 4
.fin:
        ; la página que se ve (en la CGA, 4 K cada una)
        mov al, [v_pagina]
        xor ah, ah
        mov cl, 8
        shl ax, cl
        add [v_seg], ax
        ret

; borra la fila AL (0-24)
borra_fila:
        push es
        push di
        push cx
        mov es, [v_seg]
        mov ah, 160
        mul ah
        mov di, ax
        mov ax, (A_NOR << 8) | ' '
        mov cx, 80
        rep stosw
        pop cx
        pop di
        pop es
        ret
; escribe el texto de SI (acaba en 0) en la fila DH, columna DL, con el
; atributo [v_atr]. Deja DL en la columna siguiente
pon_texto:
        push es
        push ax
        push bx
        push di
        mov es, [v_seg]
        mov al, dh
        mov ah, 160
        mul ah
        mov di, ax
        mov al, dl
        xor ah, ah
        shl ax, 1
        add di, ax
        mov ah, [v_atr]
.lazo:
        lodsb
        or al, al
        jz .fin
        stosw
        inc dl
        jmp .lazo
.fin:
        pop di
        pop bx
        pop ax
        pop es
        ret
; un carácter AL, CX veces, en la fila DH, columna DL
pon_car:
        push es
        push ax
        push di
        push bx
        mov bl, al
        mov es, [v_seg]
        mov al, dh
        mov ah, 160
        mul ah
        mov di, ax
        mov al, dl
        xor ah, ah
        shl ax, 1
        add di, ax
        mov al, bl
        mov ah, [v_atr]
        add dl, cl
        rep stosw
        pop bx
        pop di
        pop ax
        pop es
        ret
; la línea de estado (fila 22): el texto de SI
estado:
        mov al, 22
        call borra_fila
        mov byte [v_atr], A_CLARO
        mov dx, 0x1602
        call pon_texto
        ret

pinta_marco:
        mov al, 0
.borra:
        push ax
        call borra_fila
        pop ax
        inc al
        cmp al, 25
        jb .borra
        mov byte [v_atr], A_INV
        mov al, ' '
        mov cx, 80
        xor dx, dx
        call pon_car
        mov si, m_titulo
        mov dx, 0x0002
        call pon_texto
        mov byte [v_atr], A_NOR
        mov al, 0xC4                ; ─
        mov cx, 80
        mov dx, 0x1500
        call pon_car
        ret

; el procesador, el coprocesador, la memoria, la BIOS y el vídeo
pinta_equipo:
        mov byte [v_atr], A_NOR
        mov si, m_procesador
        mov dx, 0x0202
        call pon_texto
        mov si, m_reloj
        mov dx, 0x0302
        call pon_texto
        mov si, m_copro
        mov dx, 0x0402
        call pon_texto
        mov si, m_equipo
        mov dx, 0x0502
        call pon_texto
        mov byte [v_atr], A_CLARO
        mov bl, [p_tipo]
        xor bh, bh
        shl bx, 1
        mov si, [nombres_cpu+bx]
        mov dx, 0x0211
        call pon_texto
        mov bl, [f_tipo]
        xor bh, bh
        shl bx, 1
        mov si, [nombres_fpu+bx]
        cmp byte [f_tipo], F_387
        jne .no_486
        cmp byte [p_tipo], P_486
        jb .no_486
        mov si, f_n_integrado
.no_486:
        mov dx, 0x0411
        call pon_texto
        cmp byte [f_tipo], F_NO
        je .sin_fpu
        cmp byte [o_soft], 0
        je .sin_fpu
        mov byte [v_atr], A_NOR
        mov si, m_con_s
        call pon_texto
.sin_fpu:
        ; la memoria (INT 12h), en K
        mov byte [v_atr], A_CLARO
        int 0x12
        xor dx, dx
        mov di, numero
        call pon_num
        mov si, m_k
        call copia
        mov si, numero
        mov dx, 0x0511
        call pon_texto
        ; la fecha de la BIOS (F000:FFF5, «mm/dd/aa»), como dd/mm/aa
        push ds
        mov ax, 0xF000
        mov ds, ax
        mov si, 0xFFF5
        mov di, bios_fecha
        mov cx, 8
        push es
        push cs
        pop es
        rep movsb
        pop es
        pop ds
        mov si, bios_fecha
        mov cx, 8
.comprueba:
        lodsb
        cmp al, ' '
        jb .sin_fecha
        cmp al, 0x7E
        ja .sin_fecha
        loop .comprueba
        mov ax, [bios_fecha]        ; mm <-> dd
        xchg ax, [bios_fecha+3]
        mov [bios_fecha], ax
        mov byte [v_atr], A_NOR
        mov si, m_bios
        mov dx, 0x051C
        call pon_texto
        mov byte [v_atr], A_CLARO
        mov si, bios_fecha
        call pon_texto
.sin_fecha:
        mov byte [v_atr], A_NOR
        mov si, m_video
        mov dx, 0x0532
        call pon_texto
        mov byte [v_atr], A_CLARO
        mov bl, [v_tipo]
        xor bh, bh
        shl bx, 1
        mov si, [nombres_video+bx]
        call pon_texto
        ret

pinta_mhz:
        mov byte [v_atr], A_CLARO
        mov ax, [mhz10]
        mov dx, [mhz10+2]
        mov cx, ax
        or cx, dx
        jz .no
        mov di, numero
        call pon_dec1
        mov si, m_mhz
        cmp byte [mhz_raro], 0
        je .medido
        mov si, m_mhz_emul
.medido:
        call copia
        mov si, numero
        mov dx, 0x0311
        call pon_texto
        ret
.no:
        mov si, m_mhz_no
        mov dx, 0x0311
        call pon_texto
        ret

; =============================================================================
;  El resultado: las veces que el IBM PC-XT, con barras, y las cifras
; =============================================================================
pinta_resultado:
        mov byte [v_atr], A_CLARO
        mov si, m_comparado
        mov dx, 0x0702
        call pon_texto
        ; las veces el XT de cada prueba: ritmo / referencia
        mov si, r_ent
        mov di, ref_ent
        mov bp, v_ent
        call f_div
        mov si, r_flo
        mov di, ref_flo
        mov bp, v_flo
        call f_div
        mov si, r_mem
        mov di, ref_mem
        mov bp, v_mem
        call f_div
        ; la escala: la primera que llega a la mayor de las tres
        mov si, v_ent
        call cien
        mov [v_max], ax
        mov [v_max+2], dx
        mov si, v_flo
        call cien_max
        mov si, v_mem
        call cien_max
        mov bx, escalas
.escala:
        mov ax, [bx]
        mov dx, [bx+2]
        cmp word [bx+4], 0          ; (la última: ya no hay más)
        je .esta
        cmp dx, [v_max+2]
        ja .esta
        jb .sig
        cmp ax, [v_max]
        jae .esta
.sig:
        add bx, 4
        jmp .escala
.esta:
        ; (el valor de la escala, por cien: 200 = 2,00)
        call i2f
        mov [f_escala], ax
        mov [f_escala+2], dx
        ; la regla: 0, 1/4, 1/2, 3/4 y la escala entera, cada 10 casillas
        mov byte [v_atr], A_NOR
        mov byte [regla_k], 0
.regla:
        mov al, [regla_k]
        xor ah, ah
        xor dx, dx
        call i2f
        mov [f_t1], ax
        mov [f_t1+2], dx
        mov si, f_t1
        mov di, f_escala
        mov bp, f_t1
        call f_mul
        mov si, f_t1
        mov di, k_cuarenta          ; (*k/4, y /10: de «por cien» a «por diez»)
        mov bp, f_t1
        call f_div
        mov si, f_t1
        call f2i_redondo
        mov di, numero
        call pon_dec1_corto
        mov si, numero
        mov al, [regla_k]
        mov ah, 10
        mul ah
        add al, 25
        mov dl, al
        mov dh, 13
        call pon_texto
        inc byte [regla_k]
        cmp byte [regla_k], 5
        jb .regla
        mov si, m_veces
        mov dx, 0x0D48
        call pon_texto
        mov al, 0xC4                ; la regla: └────┴────...
        mov cx, 41
        mov dx, 0x0C19
        call pon_car
        mov al, 0xC0
        mov cx, 1
        mov dx, 0x0C19
        call pon_car
        mov al, 0xC1
        mov cx, 1
        mov dx, 0x0C23
        call pon_car
        mov cx, 1
        mov dx, 0x0C2D
        call pon_car
        mov cx, 1
        mov dx, 0x0C37
        call pon_car
        mov cx, 1
        mov dx, 0x0C41
        call pon_car
        ; las tres barras
        mov si, m_b_ent
        mov di, v_ent
        mov dh, 9
        call barra
        mov si, m_b_flo
        mov di, v_flo
        mov dh, 10
        call barra
        mov si, m_b_mem
        mov di, v_mem
        mov dh, 11
        call barra
        ; las cifras
        mov byte [v_atr], A_NOR
        mov si, m_c_ent
        mov dx, 0x0F02
        call pon_texto
        mov si, r_ent
        call pon_ritmo
        mov si, m_vueltas
        call pon_texto
        mov si, m_c_flo
        mov dx, 0x1002
        call pon_texto
        mov si, r_flo
        call pon_ritmo
        mov si, m_vueltas
        call pon_texto
        mov si, m_por_programa
        cmp byte [f_usa], 0
        je .flo_como
        mov si, m_con_copro
.flo_como:
        call pon_texto
        mov si, m_c_mem
        mov dx, 0x1102
        call pon_texto
        mov si, r_mem
        mov di, k_kmem
        call pon_k
        mov si, m_k_copiando
        call pon_texto
        mov si, m_c_vid
        mov dx, 0x1202
        call pon_texto
        mov si, r_vid
        mov di, k_kvid
        call pon_k
        mov si, m_k_escribiendo
        call pon_texto
        mov si, m_c_dis
        mov dx, 0x1302
        call pon_texto
        mov al, [d_letra]
        mov [m_c_dis_letra], al
        mov si, m_c_dis_letra
        call pon_texto
        cmp byte [d_hay], 0
        je .sin_disco
        mov si, r_dis
        mov di, k_kilo
        call pon_k
        mov si, m_k_leyendo
        call pon_texto
        jmp .nota
.sin_disco:
        mov si, m_dis_no
        call pon_texto
.nota:
        mov si, m_nota_l
        cmp byte [o_lista], 0
        je .pon_nota
        mov si, m_nota_guardado
.pon_nota:
        mov dx, 0x1602
        call pon_texto
        ret
; [SI] * 100 -> DX:AX (redondeado)
cien:
        mov di, k_cien
        mov bp, f_t1
        call f_mul
        mov si, f_t1
        call f2i_redondo
        ret
; y si es mayor que [v_max], se queda
cien_max:
        call cien
        cmp dx, [v_max+2]
        jb .no
        ja .si
        cmp ax, [v_max]
        jbe .no
.si:
        mov [v_max], ax
        mov [v_max+2], dx
.no:
        ret
; una barra en la fila DH: el nombre de SI, las veces de [DI] (con dos
; decimales) y 40 casillas: llenas (█) hasta las veces, vacías (░) el resto
barra:
        push di
        mov byte [v_atr], A_NOR
        mov dl, 2
        call pon_texto
        pop si
        push si
        push dx
        call cien
        mov di, numero
        call pon_dec2
        ; (alineado a la derecha, acabando en la columna 23)
        mov si, numero
        call largo
        pop dx
        mov dl, 24
        sub dl, cl
        mov byte [v_atr], A_CLARO
        mov si, numero
        call pon_texto
        ; casillas = veces * 100 * 40 / escala (por cien)
        pop si
        push dx
        mov di, k_cuatromil
        mov bp, f_t1
        call f_mul
        mov si, f_t1
        mov di, f_escala
        mov bp, f_t1
        call f_div
        mov si, f_t1
        call f2i_redondo
        mov cx, dx
        pop dx
        or cx, cx
        jnz .llena
        cmp ax, 40
        jbe .cuenta
.llena:
        mov ax, 40
.cuenta:
        or ax, ax
        jnz .alguna
        mov ax, 1                   ; (siempre se ve algo)
.alguna:
        push ax
        mov dl, 25
        mov cx, ax
        mov al, 0xDB                ; █
        mov byte [v_atr], A_CLARO
        call pon_car
        pop ax
        mov cx, 40
        sub cx, ax
        jz .fin
        mov al, 0xB0                ; ░
        mov byte [v_atr], A_NOR
        call pon_car
.fin:
        ret
; el ritmo de [SI] (vueltas por segundo), sin decimales, en DH:DL
pon_ritmo:
        push dx
        call f2i_redondo
        mov di, numero
        call pon_num
        pop dx
        mov byte [v_atr], A_CLARO
        mov si, numero
        call pon_texto
        mov byte [v_atr], A_NOR
        ret
; [SI] (octetos por segundo) / [DI] (1024) -> «123,4» K, en DH:DL
pon_k:
        push dx
        mov bp, f_t1
        call f_div
        mov si, f_t1
        mov di, k_diez
        mov bp, f_t1
        call f_mul
        mov si, f_t1
        call f2i_redondo
        mov di, numero
        call pon_dec1
        pop dx
        mov byte [v_atr], A_CLARO
        mov si, numero
        call pon_texto
        mov byte [v_atr], A_NOR
        ret

; =============================================================================
;  Los números, a texto
; =============================================================================
; DX:AX en decimal, a [DI] (acaba en 0). Deja DI en el 0
pon_num:
        push bx
        push cx
        push si
        mov si, sp
        mov bx, 10
.divide:
        ; DX:AX / 10, de 16 en 16 bits
        mov cx, ax
        mov ax, dx
        xor dx, dx
        div bx
        xchg ax, cx
        div bx
        push dx                     ; (la cifra)
        mov dx, cx
        mov cx, ax
        or cx, dx
        jnz .divide
.saca:
        pop ax
        add al, '0'
        stosb
        cmp sp, si
        jne .saca
        mov byte [di], 0
        pop si
        pop cx
        pop bx
        ret
; DX:AX / 10 con una cifra decimal: «4,8». A [DI]
pon_dec1:
        mov cx, 10
        jmp pon_decimal
; DX:AX / 100 con dos: «1,20»
pon_dec2:
        mov cx, 100
pon_decimal:
        push cx
        push ax
        push dx
        ; la parte entera: DX:AX / CX (de 16 en 16 bits)
        mov bx, ax
        mov ax, dx
        xor dx, dx
        div cx
        mov si, ax
        mov ax, bx
        div cx
        mov bx, dx                  ; el resto: los decimales
        mov dx, si
        push bx
        call pon_num
        pop ax
        pop dx
        pop dx
        pop cx
        mov byte [di], ','
        inc di
        cmp cx, 10
        je .una
        mov bl, 10
        div bl
        add ax, '00'
        stosw
        mov byte [di], 0
        ret
.una:
        add al, '0'
        stosb
        mov byte [di], 0
        ret
; como pon_dec1, pero sin «,0»: «2» y «0,5»
pon_dec1_corto:
        call pon_dec1
        cmp byte [di-1], '0'
        jne .fin
        cmp byte [di-2], ','
        jne .fin
        mov byte [di-2], 0
.fin:
        ret
; copia el texto de SI al final del de DI
copia:
        lodsb
        stosb
        or al, al
        jnz copia
        dec di
        ret
; el largo del texto de SI -> CL
largo:
        xor cl, cl
.lazo:
        lodsb
        or al, al
        jz .fin
        inc cl
        jmp .lazo
.fin:
        ret

; =============================================================================
;  VELOCIDA /L: la pantalla (de la fila 2 a la 20), en texto sin acentos
;  (se lee en cualquier sitio), al final de VELOCIDA.TXT; con la fecha y la
;  hora delante
; =============================================================================
guarda_lista:
        ; la primera línea: «--- VELOCIDA 1.0, 30/11/2026 19:45 ---»
        mov di, linea
        mov si, m_l_cab
        call copia
        mov ah, 0x2A
        int 0x21
        push cx
        push dx
        mov al, dl
        call dos_cifras
        mov al, '/'
        stosb
        pop dx
        mov al, dh
        call dos_cifras
        mov al, '/'
        stosb
        pop ax
        xor dx, dx
        call pon_num
        mov al, ' '
        stosb
        mov ah, 0x2C
        int 0x21
        mov al, ch
        call dos_cifras
        mov al, ':'
        stosb
        mov al, cl
        call dos_cifras
        mov si, m_l_pie
        call copia
        ; con /T, a la salida (se puede mandar a un archivo o a la impresora)
        mov ax, 1
        cmp byte [o_lista], 2
        je .abierto
        ; abrir (o crear) y al final
        mov dx, n_lista
        mov ax, 0x3D02
        int 0x21
        jnc .abierto
        mov dx, n_lista
        xor cx, cx
        mov ah, 0x3C
        int 0x21
        jc .mal
.abierto:
        mov [l_h], ax
        mov bx, ax
        xor cx, cx
        xor dx, dx
        mov ax, 0x4202
        int 0x21
        call lista_linea_di
        ; las filas de la pantalla, sin acentos y sin espacios al final
        mov byte [l_fila], 2
.fila:
        mov al, [l_fila]
        push ds
        mov ah, 160
        mul ah
        mov si, ax
        mov di, linea
        mov cx, 80
        mov bx, l_traduce
        mov ds, [v_seg]
.car:
        lodsb
        inc si
        push ds
        push cs
        pop ds
        cmp al, 0x80
        jb .tal
        sub al, 0x80
        xlat
.tal:
        pop ds
        stosb
        loop .car
        pop ds
.quita:
        cmp di, linea
        je .vacia
        cmp byte [di-1], ' '
        jne .vacia
        dec di
        jmp .quita
.vacia:
        call lista_linea_di
.siguiente:
        inc byte [l_fila]
        cmp byte [l_fila], 21
        jb .fila
        ; y las cifras de las medidas, tal cual: «Datos: vueltas/tics» de
        ; enteros, coma flotante, memoria y vídeo, octetos/tics del disco,
        ; y del reloj: vueltas, tics del bucle corto y del largo y ciclos
        mov di, linea
        mov si, m_l_datos
        call copia
        mov si, crudo
.dato:
        cmp si, [crudo_i]
        jae .datos_fin
        mov al, ' '
        stosb
        lodsw
        mov dx, [si]
        inc si
        inc si
        call pon_num
        mov al, '/'
        stosb
        lodsw
        mov dx, [si]
        inc si
        inc si
        call pon_num
        jmp .dato
.datos_fin:
        mov si, m_l_reloj
        call copia
        mov si, m_n
        mov cx, 3
.reloj:
        mov al, ' '
        stosb
        lodsw
        xor dx, dx
        call pon_num
        loop .reloj
        mov al, ' '
        stosb
        mov ax, [m_ciclos]
        xor dx, dx
        call pon_num
        call lista_linea_di
        mov di, linea
        call lista_linea_di
        mov bx, [l_h]
        cmp bx, 1
        je .no_cierra
        mov ah, 0x3E
        int 0x21
.no_cierra:
        ret
.mal:
        mov si, m_lista_mal
        mov byte [v_atr], A_CLARO
        mov al, 22
        call borra_fila
        mov dx, 0x1602
        call pon_texto
        ret
; escribe de «linea» a DI, y el salto de línea
lista_linea_di:
        mov ax, 0x0A0D
        stosw
        mov cx, di
        mov dx, linea
        sub cx, dx
        mov bx, [l_h]
        mov ah, 0x40
        int 0x21
        ret
; AL en dos cifras, a [DI]
dos_cifras:
        xor ah, ah
        mov bl, 10
        div bl
        add ax, '00'
        stosw
        ret

; =============================================================================
;  VELOCIDA /C (la batería): una vuelta de cada prueba desde el principio,
;  y lo que dejan, en hexadecimal: así se comprueban las cuentas
; =============================================================================
comprobacion:
        mov dx, mc_cab
        mov ah, 9
        int 0x21
        ; el procesador y el coprocesador, como números
        mov al, [p_tipo]
        call hex_octeto
        mov al, [f_tipo]
        call hex_octeto
        call nl
        ; cien vueltas de enteros: e_c, e_d, e_d+2, e_vocales, e_reg, e_mal
        mov cx, 100
.ent:
        push cx
        call ent_vuelta
        pop cx
        loop .ent
        mov dx, mc_ent
        mov ah, 9
        int 0x21
        mov si, e_c
        mov cx, 7
        call hex_palabras
        mov si, e_reg
        mov cx, 4
        call hex_palabras
        call nl
        ; la coma flotante por programa: x1..x4
        call flo_vuelta_prog
        mov dx, mc_prog
        mov ah, 9
        int 0x21
        call hex_x
        ; y con el coprocesador, si lo hay
        cmp byte [f_tipo], F_NO
        je .sin
        call flo_vuelta_fpu
        mov dx, mc_fpu
        mov ah, 9
        int 0x21
        call hex_x
.sin:
        ; unas cuentas sueltas: 3 + 4, 3 - 4, 3 * 4, 3 / 4, 1e6 + 1, i2f(1193182)
        mov si, k_tres
        mov di, k_cuatro
        mov bp, f_a
        call f_add
        mov si, k_tres
        mov di, k_cuatro
        mov bp, f_a+4
        call f_sub
        mov si, k_tres
        mov di, k_cuatro
        mov bp, f_a+8
        call f_mul
        mov si, k_tres
        mov di, k_cuatro
        mov bp, f_a+12
        call f_div
        mov dx, mc_sueltas
        mov ah, 9
        int 0x21
        mov si, f_a
        mov cx, 8
        call hex_palabras_f
        mov ax, 0x34DE
        mov dx, 0x0012
        call i2f
        mov [f_t1], ax
        mov [f_t1+2], dx
        mov si, f_t1
        mov cx, 2
        call hex_palabras_f
        mov si, f_t1
        call f2i
        mov [f_t2], ax
        mov [f_t2+2], dx
        mov si, f_t2
        mov cx, 2
        call hex_palabras_f
        call nl
        mov ax, 0x4C00
        int 0x21
hex_x:
        mov si, x1
        mov cx, 8
        call hex_palabras_f
        call nl
        ret
; CX palabras de SI en hexadecimal (cada número de coma flotante, las dos
; palabras de arriba abajo: como se escribe en hexadecimal)
hex_palabras_f:
        shr cx, 1
.lazo:
        mov ax, [si+2]
        call hex_palabra
        lodsw
        call hex_palabra_sin
        lodsw
        loop .lazo
        ret
hex_palabras:
        lodsw
        call hex_palabra
        loop hex_palabras
        ret
hex_palabra:
        push ax
        mov dl, ' '
        mov ah, 2
        int 0x21
        pop ax
hex_palabra_sin:
        push ax
        mov al, ah
        call hex_octeto_sin
        pop ax
        call hex_octeto_sin
        ret
hex_octeto:
        push ax
        mov dl, ' '
        mov ah, 2
        int 0x21
        pop ax
hex_octeto_sin:
        push ax
        push cx
        mov cl, 4
        shr al, cl
        pop cx
        call hex_cifra
        pop ax
        and al, 0x0F
hex_cifra:
        push cx
        add al, '0'
        cmp al, '9'
        jbe .bien
        add al, 7
.bien:
        mov dl, al
        mov ah, 2
        int 0x21
        pop cx
        ret
nl:
        mov dx, m_nl
        mov ah, 9
        int 0x21
        ret

; =============================================================================
;  Los datos
; =============================================================================
; los ciclos de SHL AX,CL con CL = 31, de cada procesador (0: no se mide)
; los ciclos de una instrucción de los bucles de los MHz: SHL AX,CL (CL=31)
; en los de 16 bits; AAM en el 386 (17), el 486 (15) y un Pentium sin TSC (18)
ciclos_shl  db 132, 132, 38, 38, 36, 36, 36, 17, 15, 18
; lo más que da cada procesador, en decenas de MHz y con holgura (8088/8086 y
; NEC, 20; 80186 y 286, 30; 386, 50; 486, 150; Pentium o más, sin tope)
mhz_tope    db 2, 2, 2, 2, 3, 3, 3, 5, 15, 0

; las referencias: lo que da un IBM PC-XT (8088 a 4,77 MHz, sin
; coprocesador), en vueltas por segundo y en octetos por segundo (cómo se han
; sacado: docs/8086/VELOCIDAD.md; prueba/velocidad_xt.py las vuelve a sacar)
ref_ent     dd 724.542      ; REF_ENT (vueltas por segundo)
ref_flo     dd 50.592       ; REF_FLO (vueltas por segundo, sin coprocesador)
ref_mem     dd 90.588       ; REF_MEM (vueltas por segundo: 362 K por segundo)

k_pit       dd 1193182.0
k_pit10     dd 11.93182
k_medio     dd 0.5
k_cien      dd 100.0
k_diez      dd 10.0
k_kilo      dd 1024.0
k_kmem      dd 0.25          ; (4096 octetos por vuelta: K = vueltas * 4)
k_kvid      dd 0.256         ; (4000 octetos por vuelta)
k_cuarenta  dd 40.0
k_cuatromil dd 4000.0
k_tres      dd 3.0
k_cuatro    dd 4.0
; la coma flotante: los valores del principio, t y t2 (como en el Whetstone)
k_x         dd 1.0, -1.0, -1.0, -1.0
k_t         dd 0.499975
k_t2        dd 2.0
; las escalas de las barras (las veces, por cien); la última, con 0 detrás
escalas     dd 200, 400, 800, 2000, 4000, 8000, 20000, 40000, 80000
            dd 200000, 400000, 800000, 2000000, 4000000, 8000000, 20000000
            dw 0, 0, 0, 0

; las pruebas de enteros: sus datos
e_a         dw 1234
e_b         dw 567
e_c         dw 0
e_d         dw 0, 0
e_vocales   dw 0
e_mal       dw 0
e_n         dw 0
e_i         dw 0
e_j         dw 0
e_reg       dw 0, 0, 100, 0
e_tab       dw 0, 1, 2, 3, 4, 5, 6, 7, 8, 9
e_casos     dw ent_vuelta.caso0, ent_vuelta.caso1, ent_vuelta.caso2, ent_vuelta.caso3
e_cad1      db "una prueba de texto, la otra  "
e_cad2      db "------------------------------"

nombres_cpu dw c_8088, c_8086, c_v20, c_v30, c_188, c_186, c_286, c_386, c_486, c_586
c_8088      db "Intel 8088 (o compatible): bus de 8 bits", 0
c_8086      db "Intel 8086 (o compatible): bus de 16 bits", 0
c_v20       db "NEC V20: como el 8088, bus de 8 bits", 0
c_v30       db "NEC V30: como el 8086, bus de 16 bits", 0
c_188       db "Intel 80188: bus de 8 bits", 0
c_186       db "Intel 80186: bus de 16 bits", 0
c_286       db "Intel 80286 (o compatible)", 0
c_386       db "80386 (o compatible): de 32 bits", 0
c_486       db "80486 (o compatible): de 32 bits", 0
c_586       db "Pentium o posterior: de 32 bits", 0
nombres_fpu dw f_n_no, f_n_8087, f_n_287, f_n_387
f_n_no      db "no hay: la coma flotante va por programa", 0
f_n_8087    db "Intel 8087", 0
f_n_287     db "80287", 0
f_n_387     db "80387 o posterior", 0
f_n_integrado db "dentro del procesador", 0
nombres_video dw n_mda, n_cga, n_herc, n_ega, n_vga
n_mda       db "MDA", 0
n_cga       db "CGA", 0
n_herc      db "Hércules", 0
n_ega       db "EGA", 0
n_vga       db "VGA", 0

m_titulo    db "VELOCIDAD 1.0 · Hispa-8086 · la velocidad real de este equipo", 0
m_procesador db "Procesador", 0
m_reloj     db "Reloj", 0
m_copro     db "Coprocesador", 0
m_equipo    db "Memoria", 0
m_k         db " K", 0
m_bios      db "BIOS del ", 0
m_video     db "Vídeo ", 0
m_con_s     db " (sin usar: /S)", 0
m_mhz       db " MHz, medidos con el temporizador", 0
m_mhz_emul  db " MHz (emulado o muy rápido)", 0
m_mhz_no    db "no se puede medir en este procesador", 0
m_comparado db "Comparado con un IBM PC-XT (8088 a 4,77 MHz) = 1,00", 0
m_veces     db "veces", 0
m_b_ent     db "Enteros", 0
m_b_flo     db "Coma flotante", 0
m_b_mem     db "Memoria", 0
m_c_ent     db "Enteros:       ", 0
m_c_flo     db "Coma flotante: ", 0
m_c_mem     db "Memoria:       ", 0
m_c_vid     db "Vídeo:         ", 0
m_c_dis     db "Disco ", 0
m_c_dis_letra db "A:       ", 0
m_vueltas   db " vueltas por segundo", 0
m_por_programa db " (por programa)", 0
m_con_copro db " (con el coprocesador)", 0
m_k_copiando db " K por segundo, copiando", 0
m_k_escribiendo db " K por segundo, escribiendo", 0
m_k_leyendo db " K por segundo, leyendo", 0
m_dis_no    db "no se ha podido medir", 0
m_nota_l    db "VELOCIDA /L lo guarda en VELOCIDA.TXT.", 0
m_nota_guardado db "Guardado al final de VELOCIDA.TXT.", 0
m_lista_mal db "No se ha podido escribir VELOCIDA.TXT.", 0
m_midiendo_reloj db "Midiendo el reloj...", 0
m_midiendo_ent db "Midiendo los enteros...", 0
m_midiendo_flo db "Midiendo la coma flotante...", 0
m_midiendo_mem db "Midiendo la memoria...", 0
m_midiendo_vid db "Midiendo el vídeo...", 0
m_midiendo_dis db "Midiendo el disco (solo se lee)...", 0
m_vacio     db 0
m_l_cab     db "--- VELOCIDA 1.0, ", 0
m_l_pie     db " ---", 0
n_lista     db "VELOCIDA.TXT", 0
m_l_datos   db "Datos:", 0
m_l_reloj   db " Reloj:", 0
mc_cab      db "VELOCIDA /C$"
mc_ent      db "Enteros:$"
mc_prog     db "Programa:$"
mc_fpu      db "Copro:$"
mc_sueltas  db "Sueltas:$"
m_nl        db 13, 10, "$"
m_ayuda     db "VELOCIDA: la velocidad real del equipo (Hispa-8086).", 13, 10
            db "Dice qué procesador hay (8088 a Pentium) y a cuántos MHz va.", 13, 10
            db "  VELOCIDA      mide el procesador, el reloj, la memoria, el", 13, 10
            db "                vídeo y el disco, y lo compara con un IBM PC-XT", 13, 10
            db "  VELOCIDA /L   y lo añade al final de VELOCIDA.TXT", 13, 10
            db "  VELOCIDA /S   la coma flotante por programa (sin coprocesador)", 13, 10
            db "  VELOCIDA /T   y el resultado en texto, por la salida (> PRN)", 13, 10, "$"

; de la página 437 a letras sin acento, de 80h a FFh (para VELOCIDA.TXT)
l_traduce:
        db "CueaaaaceeeiiiAAE??ooouuyOUcL???"   ; 80-9F
        db "aiounNao???24!<>...|++++++|+++++"   ; A0-BF
        db "+--+--++++--+--++++++++++++#####"   ; C0-DF
        db "?s???????????????+><??/=o..???# "   ; E0-FF

        align 2
; ---- lo que no va en el archivo ----
        absolute $
bss_ini:
o_lista     resb 1
o_texto     resb 1
o_soft      resb 1
o_comprueba resb 1
o_ayuda     resb 1
p_tipo      resb 1
f_tipo      resb 1
f_usa       resb 1
v_tipo      resb 1
v_pagina    resb 1
v_atr       resb 1
d_hay       resb 1
d_letra     resb 1
d_bios      resb 1
d_spt       resb 1
d_caras     resb 1
d_cil       resb 1
d_cara      resb 1
d_n         resb 1
d_intentos  resb 1
x_vez       resb 1
m_vez       resb 1
regla_k     resb 1
l_fila      resb 1
fs_cambia   resb 1
fa_s        resb 1
fa_e        resb 1
fa_h        resb 1
fb_s        resb 1
fb_e        resb 1
fb_h        resb 1
fd_n        resb 1
            alignb 4
efl         resd 1
sp_guarda   resw 1
            alignb 2
v_seg       resw 1
f_cw        resw 1
f_sw        resw 1
m_ciclos    resw 1
m_n         resw 1
m_a         resw 1
m_b         resw 1
m_t0        resw 1
l_h         resw 1
fa_m        resw 1
fb_m        resw 1
fa_e2       resw 1
mhz10       resd 1
mhz_raro    resb 1
p_tsc       resb 1
m_tsc       resd 1
t_ult       resd 1
crudo_i     resw 1
crudo       resd 10
b_rut       resw 1
b_dur       resd 1
b_n         resd 1
b_t         resd 1
b_t0        resd 1
d_octetos   resd 1
r_ent       resd 1
r_flo       resd 1
r_mem       resd 1
r_vid       resd 1
r_dis       resd 1
v_ent       resd 1
v_flo       resd 1
v_mem       resd 1
v_max       resd 1
f_escala    resd 1
f_t1        resd 1
f_t2        resd 1
f_i2f       resd 1
f_a         resd 4
x1          resd 1
x2          resd 1
x3          resd 1
x4          resd 1
e_mat       resb 100
bios_fecha  resb 9
numero      resb 24
linea       resb 200
            alignb 2
mem_a       resw MEM_PAL
mem_b       resw MEM_PAL
pant_copia  resw 2000
disco_buf   resb DISCO_MAX * 512 * 2
            alignb 2
            resb 1024
pila_fin:
