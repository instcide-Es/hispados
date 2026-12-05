; LLENAENT.COM - (auditoría 05/12/2026, S2; el V3-2 de Hispa-8086) el
; intérprete sin memoria para su entorno nuevo (/E): sigue con el heredado, que
; es pequeño, y un SET largo no puede escribir más allá; y (el arranque) con
; menos memoria de la que necesita, lo dice y sale (antes borraba su BSS y
; ponía la pila más allá de su bloque y se perdía). Para varios huecos
; (K párrafos libres, de 600h a D40h), se queda con el resto de la memoria y
; ejecuta «A:\COMMAND.COM /E:30000 /C SET XX=...» (100 letras); al volver,
; la cadena de MCB tiene que estar sana (48h con BX=FFFFh: error 8, no 7).
; Escribe una línea «K=XXXX: 48h=EE» por hueco y «LLENAENT-FIN».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov sp, pila_fin
        mov ah, 4Ah                     ; nos quedamos con lo nuestro
        mov bx, (fin - $$ + 100h + 15) / 16
        push cs
        pop es
        int 21h
        mov word [k], 600h
.otro:  mov ah, 48h                     ; ¿cuánto hay?
        mov bx, 0FFFFh
        int 21h
        sub bx, [k]                     ; todo menos K
        jbe .sig
        mov ah, 48h
        int 21h
        jc .sig
        mov [tapon], ax
        mov [pb_cmd + 2], cs            ; la línea de órdenes y los FCB del PSP
        mov [pb_cmd + 6], cs
        mov [pb_cmd + 10], cs
        mov ax, 4B00h
        mov dx, n_cmd
        mov bx, pb
        int 21h
        mov ax, cs                      ; (EXEC deja los registros)
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, pila_fin
        mov es, [tapon]                 ; soltar el tapón
        mov ah, 49h
        int 21h
        push cs
        pop es
        mov ah, 48h                     ; ¿la cadena, sana? (AX, el error)
        mov bx, 0FFFFh
        int 21h
        push ax
        mov di, t_k
        mov ax, [k]
        mov cx, 4
        call hex
        pop ax
        mov ah, al
        mov di, t_e
        mov cx, 2
        call hex
        mov dx, t_lin
        mov ah, 09h
        int 21h
.sig:   add word [k], 40h
        cmp word [k], 0D40h
        jbe .otro
        mov dx, t_fin
        mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h

; AX (CX cifras, de arriba abajo) -> DI
hex:    rol ax, 4
        push ax
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     mov [di], al
        inc di
        pop ax
        loop hex
        ret

k       dw 0
tapon   dw 0
n_cmd   db "A:\COMMAND.COM", 0
pb      dw 0                            ; el entorno: una copia del nuestro
pb_cmd  dw cola, 0
        dw 5Ch, 0, 6Ch, 0               ; los FCB: los de nuestro PSP
cola    db cola_fin - cola - 2, " /E:30000 /C SET XX="
        times 100 db 'A'
        db 13
cola_fin:
t_lin   db "K="
t_k     db "XXXX: 48h="
t_e     db "XX", 13, 10, "$"
t_fin   db "LLENAENT-FIN", 13, 10, "$"
        align 16
pila    times 256 db 0
pila_fin:
fin:
