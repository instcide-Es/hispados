; FCBRANCI.COM - (auditoría 05/12/2026, K9) un FCB con el índice de la SFT de
; un archivo abierto con un handle (VICTIMA.TXT, en la carpeta actual): 15h
; (escribir) con ese FCB no puede escribir en VICTIMA.TXT. Antes, fcb_sft solo
; miraba que la SFT estuviera en uso. Escribe «FCB15=XX» (AL) y «FCBRANCI-FIN».
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
        org 100h
        mov ax, 3D02h                   ; VICTIMA.TXT, para leer y escribir
        mov dx, victima
        int 21h
        jc .mal
        mov bx, ax                      ; su índice de SFT, en la JFT del PSP
        mov al, [bx + 18h]
        inc al
        mov [fcb + 18h], al             ; el FCB «abierto» con esa SFT
        mov byte [fcb + 19h], 'H'
        mov ah, 1Ah                     ; la DTA: 128 «X»
        mov dx, malo
        int 21h
        mov ah, 15h
        mov dx, fcb
        int 21h
        mov ah, al
        mov dx, t_al
        call hex8
        mov dx, t_res
        mov ah, 09h
        int 21h
        mov ax, 4C00h
        int 21h
.mal:   mov dx, t_mal
        mov ah, 09h
        int 21h
        mov ax, 4C01h
        int 21h

; AH -> dos cifras en t_al
hex8:   mov al, ah
        shr al, 4
        call cifra
        mov [t_al], al
        mov al, ah
        and al, 0Fh
        call cifra
        mov [t_al + 1], al
        ret
cifra:  add al, '0'
        cmp al, '9'
        jbe .s
        add al, 7
.s:     ret

victima db "VICTIMA.TXT", 0
fcb     db 0, "OTRO    TXT"         ; unidad actual, el nombre
        dw 0, 128                       ; bloque 0, registros de 128
        dd 0                            ; tamaño
        times 20h - ($ - fcb) db 0      ; (fecha, hora, reservados y el registro actual)
        db 0, 0, 0, 0, 0                ; el registro actual y el aleatorio
malo    times 128 db 'X'
t_res   db 13, 10, "FCB15="
t_al    db "XX", 13, 10, "FCBRANCI-FIN", 13, 10, "$"
t_mal   db 13, 10, "FCBRANCI: no se abre VICTIMA.TXT", 13, 10, "$"
