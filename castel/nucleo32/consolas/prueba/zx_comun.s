; =============================================================================
;  zx_comun.s - (CONSOLAS) lo común de PRUEBA48 y PRUEBA128 (Hispa-Spectrum)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;  No llama a la ROM ni usa sus variables: corre igual con la ROM de verdad
;  que con la de prueba (DI, IM 2 con su propia tabla en BE00h-BF00h y su
;  rutina en BFBFh; la pila en BDFEh). La imagen solo depende de las teclas
;  y del mando: un fondo a cuadros con franjas de colores, un dibujo (una
;  casita) y una casilla roja que se mueve por la fila 12 (O y P, el
;  Kempston, o las teclas de los joysticks Sinclair 1 y de cursores: 6 o 5
;  a la izquierda, 7 u 8 a la derecha); el fuego (Espacio, 0 o el botón)
;  cambia los colores de las franjas del borde.
; =============================================================================
cuenta      = $BD00                 ; los cuadros (la interrupción)
cursor      = $BD01                 ; la columna de la casilla (0-31)
base        = $BD02                 ; el color de la primera franja del borde
fuego_ant   = $BD03
resultado   = $5B00                 ; (128K) 5Ah si los bancos van bien

; (la pila ya está en BDFEh: la pone el programa antes de llamar aquí)
prepara:
        di
        ld hl,$BE00                 ; la tabla de IM 2: 257 veces BFh
        ld de,$BE01
        ld bc,256
        ld (hl),$BF
        ldir
        ld a,$C3                    ; BFBFh: JP interrupcion
        ld ($BFBF),a
        ld hl,interrupcion
        ld ($BFC0),hl
        ld a,$BE
        ld i,a
        im 2
        xor a
        ld (cuenta),a
        ld (base),a
        ld (fuego_ant),a
        ld a,10
        ld (cursor),a
        ; la imagen: líneas alternas 55h y AAh (cuadros)
        ld hl,$4000
@i1:
        ld a,h
        and 1
        ld a,$55
        jr z,@i2
        ld a,$AA
@i2:
        ld (hl),a
        inc hl
        ld a,h
        cp $58
        jr nz,@i1
        ; los atributos: cada fila, su papel y su tinta; las pares, con brillo
        ld hl,$5800
        ld c,0                      ; la fila
@a1:
        ld a,c
        and 7
        rlca
        rlca
        rlca                        ; papel
        ld b,a
        ld a,c
        and 7
        xor 7                       ; tinta
        or b
        bit 0,c
        jr nz,@a2
        or $40                      ; brillo
@a2:
        ld b,32
@a3:
        ld (hl),a
        inc hl
        djnz @a3
        inc c
        ld a,c
        cp 24
        jr nz,@a1
        ; la casita: un tejado y la pared (en la fila 4 a 9, columnas 4 a 9)
        ld hl,casita
        ld de,$5800 + 4 * 32 + 4
        ld c,6
@c1:
        push bc
        ld bc,6
        ldir
        ex de,hl
        ld bc,26
        add hl,bc
        ex de,hl
        pop bc
        dec c
        jr nz,@c1
        call pon_cursor
        ret

; la casilla de la fila 12, columna «cursor»: roja con tinta blanca
pon_cursor:
        ld a,(cursor)
        ld l,a
        ld h,0
        ld de,$5800 + 12 * 32
        add hl,de
        ld (hl),$57
        ret
quita_cursor:
        ld a,(cursor)
        ld l,a
        ld h,0
        ld de,$5800 + 12 * 32
        add hl,de
        ld (hl),$63                 ; la de la fila 12 (papel 4, tinta 3, brillo)
        ret

; el mando: Kempston (1Fh) o las teclas O, P y Espacio
lee:
        in a,($1F)
        ld c,a                      ; bit 0 derecha, 1 izquierda, 4 fuego
        ld a,$DF                    ; P (bit 0) y O (bit 1)
        in a,($FE)
        cpl
        and 3
        ld b,a
        bit 0,b
        jr z,@l1
        set 0,c
@l1:
        bit 1,b
        jr z,@l2
        set 1,c
@l2:
        ld a,$EF                    ; 6 (izq.), 7 y 8 (der.), 0 (fuego): los
        in a,($FE)                  ; joysticks Sinclair 1 y de cursores
        cpl
        ld b,a
        and $0C                     ; 7 u 8
        jr z,@k1
        set 0,c
@k1:
        bit 4,b                     ; 6
        jr z,@k2
        set 1,c
@k2:
        bit 0,b                     ; 0
        jr z,@k3
        set 4,c
@k3:
        ld a,$F7                    ; 5 (izq., el de cursores)
        in a,($FE)
        bit 4,a
        jr nz,@k4
        set 1,c
@k4:
        ld a,$7F                    ; Espacio (bit 0)
        in a,($FE)
        bit 0,a
        jr nz,@l3
        set 4,c
@l3:
        bit 0,c
        jr z,@l4
        ld a,(cursor)
        cp 31
        jr z,@l4
        call quita_cursor
        ld hl,cursor
        inc (hl)
        call pon_cursor
@l4:
        bit 1,c
        jr z,@l5
        ld a,(cursor)
        or a
        jr z,@l5
        call quita_cursor
        ld hl,cursor
        dec (hl)
        call pon_cursor
@l5:
        ld a,c
        and $10
        ld b,a
        ld a,(fuego_ant)
        cpl
        and b                       ; recién pulsado
        jr z,@l6
        ld hl,base
        inc (hl)
@l6:
        ld a,b
        ld (fuego_ant),a
        ret

; las franjas del borde: tras 40 líneas, 16 franjas de 8 líneas; con
; SONIDO=1 (48K), el altavoz cambia a mitad de cada franja (un tono)
franjas:
        ld bc,ESPERA
@f0:
        dec bc
        ld a,b
        or c
        jr nz,@f0
        ld a,(base)
        ld e,a
        ld d,16
@f1:
        ld a,e
        and 7
        or SONIDO_A
        out ($FE),a
        ld b,MEDIA
@f2:
        djnz @f2
        ld a,e
        and 7
        or SONIDO_B
        out ($FE),a
        ld b,MEDIA
@f3:
        djnz @f3
        inc e
        dec d
        jr nz,@f1
        ld a,1                      ; el resto, azul
        out ($FE),a
        ret

interrupcion:
        push af
        ld a,(cuenta)
        inc a
        ld (cuenta),a
        pop af
        ei
        reti

; la casita, en atributos (6 x 6)
casita:
        .byte $00, $00, $10, $10, $00, $00
        .byte $00, $10, $10, $10, $10, $00
        .byte $10, $10, $10, $10, $10, $10
        .byte $38, $38, $08, $08, $38, $38
        .byte $38, $30, $08, $08, $30, $38
        .byte $38, $38, $08, $08, $38, $38
