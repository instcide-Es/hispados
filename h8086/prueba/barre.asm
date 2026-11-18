; =============================================================================
;  BARRE.COM - escribe sobre toda la memoria libre (de detrás de sí hasta el
;  final de la memoria convencional) y acaba
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Para prueba/lentitud.sh. En QEMU, las páginas de memoria donde ha corrido
;  un programa siguen apuntadas como «con código traducido» después de que
;  acaba; el siguiente que guarde sus datos ahí escribe por el camino lento
;  del emulador (el de detectar código que se cambia a sí mismo) y va hasta
;  cuarenta veces más despacio. Escribir encima de todo, una vez, hace que
;  QEMU tire esas traducciones. En un PC de verdad no cambia nada: es solo
;  para medir el núcleo sin ese efecto del emulador.
; =============================================================================
        cpu 8086
        org 0x100
        mov sp, pila_fin            ; la pila, dentro del programa (lo de
        int 0x12                    ; detrás también se barre) y la memoria, en K
        mov cl, 6
        shl ax, cl
        mov bx, ax                  ; el final, en párrafos
        mov dx, cs                  ; desde detrás de este programa (lo
        add dx, (fin - $$ + 0x100 + 15) / 16   ; que viene después es suyo)
.seg:
        cmp dx, bx
        jae .fin
        mov es, dx
        xor di, di
        mov cx, bx                  ; 64 K, o lo que quede (sin pasar del
        sub cx, dx                  ; final: detrás puede estar lo de la BIOS)
        cmp cx, 0x1000
        jb .poco
        mov cx, 0x1000
.poco:
        shl cx, 1                   ; párrafos -> palabras (x8)
        shl cx, 1
        shl cx, 1
        xor ax, ax
        rep stosw
        add dx, 0x1000
        jmp .seg
.fin:
        mov ax, 0x4C00
        int 0x21
        align 2
pila:   times 128 db 0
pila_fin:
fin:
