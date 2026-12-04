; =============================================================================
;  MHZ.COM - qué procesador hay y a cuántos MHz va
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;       MHZ         dice el procesador, su frecuencia y a qué equipo se parece
;       MHZ /?      la ayuda
;
;  El procesador, con las pruebas de siempre (cada una solo usa lo que ya se
;  sabe que el procesador tiene):
;    - PUSH SP: hasta el 80186 se guarda SP ya restado; del 286 en adelante,
;      el de antes.
;    - 286: en modo real, los bits 12 a 14 de las banderas no se ponen a uno.
;    - 486: deja cambiar el bit AC (18) de las banderas de 32 bits; con el
;      bit ID (21), CPUID, que dice la familia (5 o más: Pentium) y si hay TSC.
;    - 80186/80188: no desplaza más de 31 veces (SHL con CL=33 deja algo).
;    - NEC V20/V30: AAD siempre en base 10 (el 8086 usa el octeto que sigue).
;    - La cola de instrucciones: 4 octetos en 8088, V20 y 80188 (bus de 8
;      bits); 6 en 8086, V30 y 80186. Se escribe en el código que viene
;      justo detrás: con la cola de 6 eso ya estaba dentro y no se ve.
;
;  La frecuencia: se cuenta con el canal 2 del temporizador (8253/8254, que
;  va a 1.193.182 Hz en todos los PC; el canal 0, el del reloj, no se toca)
;  lo que tarda un bucle de AAM, que no lee ni escribe la memoria y dura
;  siempre lo mismo: 83 ciclos en 8086/8088, 15 en V20/V30, 19 en
;  80186/80188, 16 en 286, 17 en 386 y 15 en 486. Se mide con 64 AAM y con
;  32 en cada vuelta, y se restan: lo del bucle se va y quedan 32 AAM justas
;  por vuelta. Como AAM no usa el bus (el código ya está en la cola), el
;  refresco de la memoria del PC, que se lo roba a ratos, no la retrasa. Las
;  vueltas se doblan (1, 2, 4... hasta 32768) hasta que la medida pasa de
;  16384 ticks (unos 14 ms). En un Pentium o
;  en un 486 con TSC se cuentan los ciclos con RDTSC durante la misma medida.
;
;  En un emulador (v86, QEMU) la cifra no es la de un equipo de verdad: si
;  sale fuera de lo que puede dar ese procesador, lo dice («emulado o muy
;  rápido»); si ni se puede calcular, también. Nunca divide por
;  cero ni se queda dando vueltas: lo más que mide son 15 doblajes.
;
;  Solo instrucciones del 8086 (salvo las de 386 y Pentium, que solo se
;  ejecutan después de saber que el procesador las tiene).
; =============================================================================
        cpu 8086
        org 0x100

        cld
        mov di, bloque              ; el bloque de 64 AAM y un RET (se
        mov ax, 0x0AD4              ; hace aquí: son 129 octetos menos en
        mov cx, 64                  ; el disco)
        rep stosw
        mov byte [di], 0xC3
        mov si, 0x81                ; ¿/? en la línea? -> la ayuda
.arg:
        lodsb
        cmp al, 13
        je detecta
        cmp al, '?'
        jne .arg
        mov dx, m_uso
        jmp fin_txt

; ---- el procesador -> [tipo] (0 8088, 1 8086, 2 V20, 3 V30, 4 80188,
; 5 80186, 6 286, 7 386, 8 486, 9 Pentium o más) ----
detecta:
        pushf
        push sp
        pop ax
        cmp ax, sp
        jne .antiguo
        mov byte [tipo], 6          ; 286 o más
        pushf
        pop ax
        or ax, 0x7000
        push ax
        popf
        pushf
        pop ax
        test ax, 0x7000
        jz .ya
        cpu 386
        mov byte [tipo], 7          ; 386 o más
        mov bp, sp
        and sp, 0xFFFC
        mov ecx, 0x00040000         ; AC: 486
        call cambia
        jz .ya32
        mov byte [tipo], 8
        mov ecx, 0x00200000         ; ID: CPUID
        call cambia
        jz .ya32
        mov eax, 1
        cpu 586
        cpuid
        and dl, 0x10                ; TSC
        mov [tsc], dl
        and ah, 0x0F
        cmp ah, 5
        jb .ya32
        mov byte [tipo], 9
.ya32:
        mov sp, bp
        jmp short .ya
        cpu 8086
.antiguo:
        mov bl, 4                   ; 80188/80186: no desplaza 33 veces
        mov ax, 0xFFFF
        mov cl, 33
        shl ax, cl
        jnz .cola
        mov bl, 2                   ; V20/V30: AAD en base 10
        mov ax, 0x0101
        db 0xD5, 0x10               ; AAD 16 (en el 8086, 17; en NEC, 11)
        cmp al, 0x0B
        je .cola
        mov bl, 0
.cola:
        ; la cola: se escriben 3 STI hacia atrás desde .q_fin, encima del
        ; INC CX y de un NOP. Con la cola de 4 octetos, el INC CX se lee ya
        ; cambiado (CX = 0); con la de 6 ya estaba en la cola (CX = 1)
        mov di, .q_fin
        mov al, 0xFB                ; STI
        mov cx, 3
        std
        cli
        rep stosb
        cld
        nop
        nop
        nop
        inc cx
.q_fin:
        sti
        add bl, cl
        mov [tipo], bl
.ya:
        popf

; ---- la frecuencia ----
        mov si, 1                   ; SI = vueltas
.dobla:
        mov bx, bloque              ; 64 AAM
        call mide
        cmp ax, 16384
        jae .medido
        shl si, 1
        jnz .dobla
        rcr si, 1                   ; ni con 32768 vueltas llega: rapidísimo.
        cmp ax, 2048                ; Si al menos pasa de 1,7 ms, vale
        jb raro                     ; (algo menos precisa)
.medido:
        mov [t64], ax
        cmp byte [tsc], 0
        je .aam
        cpu 586                     ; con TSC: los ciclos contados en la
        mov eax, [tsc_d]            ; misma medida (y sus ticks, en BX)
        mov [num], eax
        cpu 8086
        mov bx, [t64]
        jmp short .calc
.aam:
        mov bx, bloque + 64         ; 32 AAM
        call mide
        mov bx, [t64]
        sub bx, ax                  ; los ticks de 32 AAM x vueltas
        jbe raro
        mov al, [tipo]              ; ciclos = vueltas x 32 x (los de un AAM)
        cbw
        xchg ax, di
        mov al, [ciclos+di]
        cbw
        mov cl, 5
        shl ax, cl
        mul si
        mov [num], ax
        mov [num+2], dx
.calc:
        ; MHz x 10 = ciclos x 1.193.182 / ticks / 100.000
        ;          = ciclos x 11.932 / ticks / 1.000 (redondeado)
        mov ax, [num]
        mov dx, [num+2]
        mov cx, dx
        mov di, 11932
        mul di
        mov [num], ax
        mov [num+2], dx
        xchg ax, cx
        mul di
        add [num+2], ax
        adc dx, 0
        mov [num+4], dx
        call divide                 ; entre los ticks (BX, nunca 0)
        add word [num], 500
        adc word [num+2], 0
        adc word [num+4], 0
        mov bx, 1000
        call divide
        mov ax, [num]               ; MHz x 10
        cmp word [num+2], 0
        jne raro
        mov [mhz10], ax
        call procesador
        mov dx, m_frec
        call txt
        mov ax, [mhz10]
        xor dx, dx
        mov bx, 10
        div bx
        push dx
        call pon_num
        mov dl, ','
        call car
        pop ax
        call pon_num
        mov dx, m_mhz
        call txt
        ; a qué se parece. Por debajo de 1 MHz o por encima de lo que da ese
        ; procesador (maximo, en decenas de MHz; 0: sin tope), no es de verdad
        mov bl, [tipo]
        xor bh, bh
        mov al, 100
        mul byte [maximo+bx]        ; AX = el tope, en décimas de MHz
        mov cx, ax
        mov ax, [mhz10]
        mov dx, p_emul
        cmp ax, 10
        jb .pon
        jcxz .bien
        cmp ax, cx
        ja .pon
.bien:
        mov dx, p_pc
        cmp bl, 3                   ; 8088, 8086, V20, V30
        ja .p186
        cmp ax, 60
        jb .pon
        mov dx, p_turbo
        jmp short .pon
.p186:
        mov dx, p_186
        cmp bl, 5
        jbe .pon
        mov dx, p_at
        cmp bl, 6
        ja .p386
        cmp ax, 125
        jbe .pon
        mov dx, p_at2
        jmp short .pon
.p386:
        mov dx, p_386
        cmp bl, 7
        je .pon
        mov dx, p_486
        cmp bl, 8
        je .pon
        mov dx, p_586
.pon:
        push dx
        mov dx, m_parece
        call txt
        pop dx
fin_txt:
        call txt
        mov ax, 0x4C00
        int 0x21

        cpu 386
; ¿se deja cambiar en EFLAGS el bit de ECX? -> ZF=0 si sí (y lo deja como estaba)
cambia:
        pushfd
        pop eax
        mov ebx, eax
        xor eax, ecx
        push eax
        popfd
        pushfd
        pop eax
        push ebx
        popfd
        xor eax, ebx
        test eax, ecx
        ret
        cpu 8086

; la cifra no es de fiar (emulador, o un procesador muy rápido)
raro:
        call procesador
        mov dx, m_raro
        jmp short fin_txt

; «Procesador: ...»
procesador:
        mov dx, m_cpu
        call txt
        mov bl, [tipo]
        xor bh, bh
        shl bx, 1
        mov dx, [nombres+bx]
txt:
        mov ah, 9
        int 0x21
        ret
car:
        mov ah, 2
        int 0x21
        ret
; AX en decimal
pon_num:
        mov bx, 10
        xor cx, cx
.d:
        xor dx, dx
        div bx
        push dx
        inc cx
        test ax, ax
        jnz .d
.c:
        pop dx
        add dl, '0'
        call car
        loop .c
        ret

; [num] (3 palabras) entre BX, en su sitio
divide:
        mov di, num + 4
        xor dx, dx
        mov cx, 3
.d:
        mov ax, [di]
        div bx
        mov [di], ax
        dec di
        dec di
        loop .d
        ret

; ---- una medida: SI vueltas de «CALL BX» -> AX = ticks del temporizador
; (y, con TSC, [tsc_d] = los ciclos) ----
mide:
        cli
        mov al, 0xB4                ; canal 2, dos octetos, modo 2, binario
        out 0x43, al
        xor al, al
        out 0x42, al
        out 0x42, al                ; cuenta 0 = 65536
        in al, 0x61
        and al, 0xFC                ; el altavoz, callado
        or al, 1                    ; y la puerta del canal 2, abierta
        out 0x61, al
        mov cx, si
        call cuenta
        mov bp, ax
        cmp byte [tsc], 0
        je .v
        cpu 586
        rdtsc
        mov [tsc_d], eax
        cpu 8086
.v:
        call bx
        loop .v
        cmp byte [tsc], 0
        je .t
        cpu 586
        rdtsc
        sub eax, [tsc_d]
        mov [tsc_d], eax
        cpu 8086
.t:
        call cuenta
        sub bp, ax                  ; cuenta hacia atrás
        xchg ax, bp
        sti
        ret
; la cuenta del canal 2 -> AX
cuenta:
        mov al, 0x80                ; congelarla para leerla
        out 0x43, al
        in al, 0x42
        mov ah, al
        in al, 0x42
        xchg al, ah
        ret


; ciclos de un AAM y lo más que puede dar cada procesador, en decenas de MHz
; y con holgura (8088/8086 y V20/V30, 20; 80186 y 286, 30; 386, 50; 486, 150;
; Pentium o más, sin tope)
ciclos      db 83, 83, 15, 15, 19, 19, 16, 17, 15, 18
maximo      db 2, 2, 2, 2, 3, 3, 3, 5, 15, 0
nombres     dw c0, c1, c2, c3, c4, c5, c6, c7, c8, c9
c0          db "8088$"
c1          db "8086$"
c2          db "NEC V20$"
c3          db "NEC V30$"
c4          db "80188$"
c5          db "80186$"
c6          db "80286$"
c7          db "80386$"
c8          db "80486$"
c9          db "Pentium o posterior$"
m_cpu       db "Procesador: $"
m_frec      db 13, 10, "Frecuencia: $"
m_mhz       db " MHz", 13, 10, "$"
m_parece    db "Parecido a: $"
m_raro      db 13, 10, "Frecuencia: no se puede medir bien (emulado o muy rápido)", 13, 10, "$"
p_pc        db "IBM PC o XT (4,77 MHz)", 13, 10, "$"
p_turbo     db "XT turbo (8-10 MHz)", 13, 10, "$"
p_186       db "PC con 80186 (Tandy 2000, 8 MHz)", 13, 10, "$"
p_at        db "IBM AT (6-12 MHz)", 13, 10, "$"
p_at2       db "AT rápido (16-25 MHz)", 13, 10, "$"
p_386       db "PC 386 (16-40 MHz)", 13, 10, "$"
p_486       db "PC 486 (25-100 MHz)", 13, 10, "$"
p_586       db "Pentium o posterior", 13, 10, "$"
p_emul      db "emulado o muy rápido (la cifra no es la de un equipo real)", 13, 10, "$"
m_uso       db "MHZ - qué procesador hay y a cuántos MHz va", 13, 10
            db "  MHZ      el procesador (8088, 8086, NEC V20/V30, 80188/80186,", 13, 10
            db "           286, 386, 486 o Pentium), su frecuencia y a qué equipo", 13, 10
            db "           se parece", 13, 10
            db "Mide con el temporizador. En un emulador la cifra no es real.", 13, 10, "$"
tsc         db 0

        absolute $
tipo        resb 1
t64         resw 1
mhz10       resw 1
tsc_d       resd 1
num         resw 3
bloque      resb 129
