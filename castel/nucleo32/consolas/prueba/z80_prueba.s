; =============================================================================
;  Z80PRUEBA.SMS - una prueba propia del Z80 de Hispa-System (z80.c)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Hecha para las consolas de Hispa-Pentium (castel/nucleo32/consolas/): un
;  cartucho de 32 KB con RAM (mapeador de Sega) que
;  - comprueba a mano lo que dice el manual del procesador: sumas y restas
;    con sus banderas (también la 3 y la 5), DAA, LDIR, CPIR, giros de CB,
;    IX e IY con desplazamiento, DDCB (también la que copia a un registro),
;    EX AF,AF', EXX, la pila (PUSH, POP, CALL, RET, EX (SP),HL) e IM 1 con la
;    interrupción de cuadro del VDP y HALT;
;  - y hace sumas (CRC de 16 bits) de los registros y las banderas tras
;    miles de instrucciones con operandos de todo tipo: ALU de 8 bits con
;    todos los valores de A, INC, DEC, DAA, CPL, NEG, los giros de A, SCF y
;    CCF con todas las banderas de entrada, y una lista de instrucciones de
;    16 bits, CB, DD, FD, ED, DDCB y de bloque con registros al azar (un
;    azar fijo: siempre los mismos). Las sumas se comparan con las que da el
;    Z80 de Hispa-386 (programas/comun/z80.inc) con el mismo cartucho.
;  El resultado, en la RAM del cartucho (banco 0), como VDPTEST:
;    8000h: cuántas han fallado; 8001h-8003h: DEh B0h 61h (hay resultado);
;    8004h: el texto, una línea por fallo y al final «Z80PRUEBA BIEN» o
;    «Z80PRUEBA MAL», terminado en 0;
;    8100h: las sumas, una palabra por grupo (N_SUMAS).
;  Se ensambla con tools/asmz80.py.
; =============================================================================
VCTRL       = $BF
; ---- variables (RAM) ----
fallos      = $8000
txt_p       = $C002
crc         = $C004
cnt_int     = $C006
semilla     = $C008
r_af        = $C00A
r_bc        = $C00C
r_de        = $C00E
r_hl        = $C010
r_ix        = $C012
r_iy        = $C014
modo        = $C016
veces       = $C017
lista       = $C018
tras_halt   = $C01A
sumas_p     = $C01C
CODIGO      = $C200                 ; la instrucción que se prueba, y RET
BUF         = $C300                 ; la memoria de las de memoria
SUMAS       = $8100
TEXTO       = $8004

        .org $0000
        di
        im 1
        ld sp,$DFF0
        jp inicio
        .pad $0038
        push af
        in a,(VCTRL)                ; (leer el estado la borra)
        ld a,(cnt_int)
        inc a
        ld (cnt_int),a
        pop af
        ei
        reti
        .pad $0066
        retn

; ---- el resultado ----
; HL=texto (terminado en 0): lo añade
pon_texto:
        ld de,(txt_p)
@c:
        ld a,(hl)
        ld (de),a
        or a
        jr z,@x
        inc hl
        inc de
        jr @c
@x:
        ld (txt_p),de
        ret
; Z=1: la prueba ha ido bien; si no, HL=su nombre
resultado:
        ret z
        ld a,(fallos)
        inc a
        ld (fallos),a
        call pon_texto
        ld hl,t_nl
        jp pon_texto

; ---- la suma: CRC de 16 bits (polinomio 1021h, la del CCITT) ----
crc_a:
        push hl
        push bc
        ld hl,(crc)
        xor h
        ld h,a
        ld b,8
@b:
        add hl,hl
        jr nc,@n
        ld a,h
        xor $10
        ld h,a
        ld a,l
        xor $21
        ld l,a
@n:
        djnz @b
        ld (crc),hl
        pop bc
        pop hl
        ret
; A y F, a la suma (conserva todo)
crc_af:
        push af
        push bc
        push de
        push hl
        push af
        pop de
        ld a,d
        call crc_a
        ld a,e
        call crc_a
        pop hl
        pop de
        pop bc
        pop af
        ret
; HL, a la suma
crc_hl:
        ld a,h
        call crc_a
        ld a,l
        jp crc_a
; la suma del grupo, a SUMAS (sumas_p va por ellas) y otra vez a cero (conserva HL y DE)
guarda_suma:
        push hl
        push de
        ld de,(sumas_p)
        ld hl,(crc)
        ld a,l
        ld (de),a
        inc de
        ld a,h
        ld (de),a
        inc de
        ld (sumas_p),de
        pop de
        ld hl,$FFFF
        ld (crc),hl
        pop hl
        ret

; ---- el azar (fijo): semilla = semilla * 5 + 3619h ----
rnd:
        push de
        ld hl,(semilla)
        ld d,h
        ld e,l
        add hl,hl
        add hl,hl
        add hl,de
        ld de,$3619
        add hl,de
        ld (semilla),hl
        ld a,h                      ; (y algo de los bits altos en los bajos)
        xor l
        ld l,a
        pop de
        ret

; HL=la instrucción (su largo y sus octetos) -> en CODIGO, con RET detrás; HL detrás
pon_codigo:
        ld b,(hl)
        inc hl
        ld de,CODIGO
@c:
        ld a,(hl)
        ld (de),a
        inc hl
        inc de
        djnz @c
        ld a,$C9
        ld (de),a
        ret

; =============================================================================
inicio:
        ld a,$08                    ; la RAM del cartucho, en 8000h
        ld ($FFFC),a
        ld hl,$C000                 ; la RAM a cero
        ld de,$C001
        ld bc,$1FF0
        ld (hl),0
        ldir
        ld hl,$8000                 ; y lo del resultado
        ld de,$8001
        ld bc,$01FF
        ld (hl),0
        ldir
        ld hl,TEXTO
        ld (txt_p),hl
        ld hl,$FFFF
        ld (crc),hl
        ld hl,$1D2B
        ld (semilla),hl
        call a_mano
        ld hl,SUMAS
        ld (sumas_p),hl
        call grupo_alu
        call grupo_uno
        ld a,0
        ld (modo),a
        ld hl,lista_reg
        call grupo_azar
        ld a,1
        ld (modo),a
        ld hl,lista_mem
        call grupo_azar
        call grupo_im1
        ; ---- el final ----
        ld a,(fallos)
        or a
        ld hl,t_bien
        jr z,@b
        ld hl,t_mal
@b:
        call pon_texto
        ld hl,$8001
        ld (hl),$DE
        inc hl
        ld (hl),$B0
        inc hl
        ld (hl),$61
        di
@fin:
        halt
        jr @fin

; =============================================================================
;  A mano: lo que dice el manual
; =============================================================================
a_mano:
        ; ADD: 0Fh + 1 = 10h, H
        ld a,$0F
        add a,1
        push af
        pop bc
        ld a,b
        cp $10
        jr nz,@m1
        ld a,c
        cp $10
@m1:
        ld hl,t_add
        call resultado
        ; ADD: 7Fh + 1 = 80h: S, H, V
        ld a,$7F
        add a,1
        push af
        pop bc
        ld a,c
        cp $94
        ld hl,t_add_v
        call resultado
        ; SUB: 80h - 1 = 7Fh: H, V, N y las 3 y 5 (del resultado)
        ld a,$80
        sub 1
        push af
        pop bc
        ld a,b
        cp $7F
        jr nz,@m2
        ld a,c
        cp $3E
@m2:
        ld hl,t_sub
        call resultado
        ; XOR A: Z y P
        ld a,$55
        xor a
        push af
        pop bc
        ld a,c
        cp $44
        ld hl,t_xor
        call resultado
        ; DAA: 15h + 27h = 42h (en BCD), H y P
        ld a,$15
        add a,$27
        daa
        push af
        pop bc
        ld a,b
        cp $42
        jr nz,@m3
        ld a,c
        cp $14
@m3:
        ld hl,t_daa
        call resultado
        ; DAA tras restar: 42h - 15h = 27h
        ld a,$42
        sub $15
        daa
        cp $27
        ld hl,t_daa2
        call resultado
        ; CP: las 3 y 5, del operando (28h); A no cambia
        ld a,$00
        cp $28
        push af
        pop bc
        ld a,b
        or a
        jr nz,@m4
        ld a,c
        and $28
        cp $28
@m4:
        ld hl,t_cp
        call resultado
        ; ADC HL,DE: 7FFFh + 0 + 1 = 8000h: S, H, V
        ld hl,$7FFF
        ld de,0
        scf
        adc hl,de
        push af
        pop bc
        ld a,h
        cp $80
        jr nz,@m5
        ld a,c
        cp $94
@m5:
        ld hl,t_adc16
        call resultado
        ; SBC HL,DE: 0 - 1 = FFFFh: S, H, N, C y las 3 y 5
        ld hl,0
        ld de,1
        or a
        sbc hl,de
        push af
        pop bc
        ld a,l
        and h
        cp $FF
        jr nz,@m6
        ld a,c
        cp $BB
@m6:
        ld hl,t_sbc16
        call resultado
        ; LDIR: 5 octetos, BC = 0 y P = 0
        ld hl,t_add
        ld de,BUF
        ld bc,5
        ldir
        push af
        pop af
        jp pe,@f7                   ; (P/V tiene que quedar a 0)
        ld a,b
        or c
        jr nz,@m7
        ld hl,t_add
        ld de,BUF
        ld b,5
@l:
        ld a,(de)
        cp (hl)
        jr nz,@m7
        inc hl
        inc de
        djnz @l
        xor a
        jr @m7
@f7:
        or $FF
@m7:
        ld hl,t_ldir
        call resultado
        ; CPIR: busca 33h en 11h 22h 33h 44h: HL detrás, BC = 1, Z
        ld hl,BUF
        ld (hl),$11
        inc hl
        ld (hl),$22
        inc hl
        ld (hl),$33
        inc hl
        ld (hl),$44
        ld hl,BUF
        ld bc,4
        ld a,$33
        cpir
        jr nz,@m8
        ld a,c
        cp 1
        jr nz,@m8
        ld a,l
        cp (BUF + 3) & $FF
@m8:
        ld hl,t_cpir
        call resultado
        ; giros de CB: RLC 81h = 03h y C; SLL 80h = 01h y C; SRA 81h = C0h y C; RR 01h (sin C) = 00h, Z y C
        ld b,$81
        rlc b
        jr nc,@f9
        ld a,b
        cp $03
        jr nz,@m9
        ld c,$80
        sll c
        jr nc,@f9
        ld a,c
        cp $01
        jr nz,@m9
        ld d,$81
        sra d
        jr nc,@f9
        ld a,d
        cp $C0
        jr nz,@m9
        ld e,$01
        or a
        rr e
        jr nz,@m9
        jr nc,@f9
        xor a
        jr @m9
@f9:
        or $FF
@m9:
        ld hl,t_cb
        call resultado
        ; IX e IY con desplazamiento (también negativo)
        ld ix,BUF + 8
        ld iy,BUF + 20
        ld (ix+3),$5A
        ld (iy-5),$A5
        ld a,(BUF + 11)
        cp $5A
        jr nz,@m10
        ld a,(BUF + 15)
        cp $A5
        jr nz,@m10
        ld a,(iy-5)
        add a,(ix+3)
        cp $FF
@m10:
        ld hl,t_ixiy
        call resultado
        ; DDCB: SET 3,(IX+1); RLC (IX+2),B (el resultado también en B); BIT 7,(IY-1)
        ld ix,BUF
        ld (ix+1),0
        set 3,(ix+1)
        ld a,(BUF + 1)
        cp $08
        jr nz,@m11
        ld (ix+2),$81
        rlc (ix+2),b
        ld a,b
        cp $03
        jr nz,@m11
        ld a,(BUF + 2)
        cp $03
        jr nz,@m11
        ld iy,BUF + 3
        bit 1,(iy-1)
        jr z,@f11
        bit 7,(iy-1)
        jr nz,@m11
        xor a
        jr @m11
@f11:
        or $FF
@m11:
        ld hl,t_ddcb
        call resultado
        ; IXH e IXL
        ld ix,$1234
        ld a,ixh
        add a,ixl
        cp $46
        ld hl,t_ixh
        call resultado
        ; EX AF,AF' y EXX
        ld a,$11
        ex af,af'
        ld a,$22
        ld bc,$3333
        exx
        ld bc,$4444
        exx
        ex af,af'
        cp $11
        jr nz,@m12
        ld a,b
        cp $33
        jr nz,@m12
        exx
        ld a,b
        exx
        cp $44
@m12:
        ld hl,t_ex
        call resultado
        ; la pila: PUSH, POP, CALL, RET, EX (SP),HL
        ld (r_hl),sp
        ld bc,$1357
        push bc
        ld hl,$2468
        ex (sp),hl
        pop de
        ld a,h
        cp $13
        jr nz,@m13
        ld a,d
        cp $24
        jr nz,@m13
        ld hl,(r_hl)
        or a
        sbc hl,sp
        jr nz,@m13
        call @sub
        cp $77
        jr nz,@m13
        ld hl,(r_hl)
        or a
        sbc hl,sp
        jr @m13
@sub:
        ld a,$77
        ret
@m13:
        ld hl,t_pila
        call resultado
        ret

; =============================================================================
;  Las sumas
; =============================================================================
; ALU A,n: las ocho, con todos los A y uno de cada siete n; el acarreo, el
; bit 0 de A
alu_ops:
        .byte $C6, $CE, $D6, $DE, $E6, $EE, $F6, $FE
grupo_alu:
        ld hl,alu_ops
        ld b,8
@op:
        push bc
        ld a,(hl)
        ld (CODIGO),a
        ld a,$C9
        ld (CODIGO + 2),a
        push hl
        ld d,0
@a:
        ld e,0
@n:
        ld a,e
        ld (CODIGO + 1),a
        ld a,d
        rra
        ld a,d
        call CODIGO
        call crc_af
        ld a,e
        add a,7
        ld e,a
        jr nc,@n
        inc d
        jr nz,@a
        pop hl
        inc hl
        call guarda_suma
        pop bc
        djnz @op
        ret

; las de un octeto (o dos) con A y todas las banderas de entrada
uno_ops:
        .byte 1, $3C                ; INC A
        .byte 1, $3D                ; DEC A
        .byte 1, $27                ; DAA
        .byte 1, $2F                ; CPL
        .byte 2, $ED, $44           ; NEG
        .byte 1, $07                ; RLCA
        .byte 1, $0F                ; RRCA
        .byte 1, $17                ; RLA
        .byte 1, $1F                ; RRA
        .byte 1, $37                ; SCF
        .byte 1, $3F                ; CCF
        .byte 2, $ED, $4C           ; (NEG repetida)
        .byte 0
grupo_uno:
        ld hl,uno_ops
@op:
        ld a,(hl)
        or a
        ret z
        call pon_codigo
        push hl
        ld d,0
@a:
        ld e,0
@f:
        push de
        pop af
        call CODIGO
        call crc_af
        inc e
        jr nz,@f
        ld a,(CODIGO)
        cp $27
        ld a,d
        jr z,@todos                 ; (DAA: todos los A)
        add a,8
        jr @s
@todos:
        add a,1
@s:
        ld d,a
        jr nc,@a
        call guarda_suma
        pop hl
        jr @op

; cada instrucción de la lista, 256 veces con los registros al azar; con
; (modo) = 1, HL, IX e IY apuntan a BUF (y DE a BUF + 8), con sus 16
; octetos al azar. A la suma: AF, BC, DE, HL, IX, IY y, en modo 1, BUF
grupo_azar:
@op:
        ld a,(hl)
        or a
        ret z
        call pon_codigo
        ld (lista),hl
        xor a
        ld (veces),a
@vez:
        call rnd
        ld (r_af),hl
        call rnd
        ld (r_bc),hl
        call rnd
        ld (r_de),hl
        call rnd
        ld (r_hl),hl
        call rnd
        ld (r_ix),hl
        call rnd
        ld (r_iy),hl
        ld a,(modo)
        or a
        jr z,@carga
        ld hl,BUF
        ld (r_hl),hl
        ld hl,BUF + 2
        ld (r_ix),hl
        ld hl,BUF + 4
        ld (r_iy),hl
        ld hl,BUF + 8
        ld (r_de),hl
        ld b,16
        ld de,BUF
@m:
        call rnd
        ld a,l
        ld (de),a
        inc de
        djnz @m
@carga:
        ld bc,(r_bc)
        ld de,(r_de)
        ld ix,(r_ix)
        ld iy,(r_iy)
        ld hl,(r_af)
        push hl
        ld hl,(r_hl)
        pop af
        call CODIGO
        push iy
        push ix
        push hl
        push de
        push bc
        call crc_af
        pop hl
        call crc_hl
        pop hl
        call crc_hl
        pop hl
        call crc_hl
        pop hl
        call crc_hl
        pop hl
        call crc_hl
        ld a,(modo)
        or a
        jr z,@s
        ld hl,BUF
        ld b,16
@b:
        ld a,(hl)
        call crc_a
        inc hl
        djnz @b
@s:
        ld a,(veces)
        inc a
        ld (veces),a
        jp nz,@vez
        call guarda_suma
        ld hl,(lista)
        jp @op

lista_reg:
        .byte 2, $ED, $4A           ; ADC HL,BC
        .byte 2, $ED, $42           ; SBC HL,BC
        .byte 2, $ED, $5A           ; ADC HL,DE
        .byte 2, $ED, $6A           ; ADC HL,HL
        .byte 2, $ED, $52           ; SBC HL,DE
        .byte 1, $09                ; ADD HL,BC
        .byte 1, $29                ; ADD HL,HL
        .byte 2, $DD, $09           ; ADD IX,BC
        .byte 2, $FD, $29           ; ADD IY,IY
        .byte 2, $CB, $00           ; RLC B
        .byte 2, $CB, $09           ; RRC C
        .byte 2, $CB, $12           ; RL D
        .byte 2, $CB, $1B           ; RR E
        .byte 2, $CB, $24           ; SLA H
        .byte 2, $CB, $2D           ; SRA L
        .byte 2, $CB, $37           ; SLL A
        .byte 2, $CB, $38           ; SRL B
        .byte 2, $CB, $47           ; BIT 0,A
        .byte 2, $CB, $7F           ; BIT 7,A
        .byte 2, $CB, $5A           ; BIT 3,D
        .byte 2, $CB, $65           ; BIT 4,L
        .byte 2, $CB, $87           ; RES 0,A
        .byte 2, $CB, $FF           ; SET 7,A
        .byte 2, $ED, $44           ; NEG
        .byte 1, $08                ; EX AF,AF'
        .byte 1, $D9                ; EXX
        .byte 1, $EB                ; EX DE,HL
        .byte 2, $ED, $5F           ; LD A,R
        .byte 2, $ED, $57           ; LD A,I
        .byte 2, $DD, $84           ; ADD A,IXH
        .byte 2, $FD, $9D           ; SBC A,IYL
        .byte 2, $DD, $24           ; INC IXH
        .byte 2, $FD, $2D           ; DEC IYL
        .byte 2, $DD, $65           ; LD IXH,IXL
        .byte 2, $DD, $A4           ; AND IXH
        .byte 2, $DD, $78           ; LD A,B (con DD: el prefijo, solo)
        .byte 2, $ED, $70           ; IN F,(C)
        .byte 0
lista_mem:
        .byte 1, $34                ; INC (HL)
        .byte 1, $35                ; DEC (HL)
        .byte 2, $CB, $06           ; RLC (HL)
        .byte 2, $CB, $46           ; BIT 0,(HL) (las 3 y 5, de MEMPTR)
        .byte 2, $ED, $67           ; RRD
        .byte 2, $ED, $6F           ; RLD
        .byte 3, $DD, $34, $05      ; INC (IX+5)
        .byte 4, $DD, $CB, $02, $06 ; RLC (IX+2)
        .byte 4, $DD, $CB, $02, $00 ; RLC (IX+2),B
        .byte 4, $FD, $CB, $01, $BE ; RES 7,(IY+1)
        .byte 4, $FD, $CB, $01, $BB ; RES 7,(IY+1),E
        .byte 4, $DD, $CB, $FE, $46 ; BIT 0,(IX-2)
        .byte 4, $DD, $CB, $03, $7E ; BIT 7,(IX+3)
        .byte 3, $DD, $86, $03      ; ADD A,(IX+3)
        .byte 3, $FD, $9E, $FD      ; SBC A,(IY-3)
        .byte 3, $DD, $66, $01      ; LD H,(IX+1)
        .byte 3, $FD, $74, $02      ; LD (IY+2),H
        .byte 2, $ED, $A0           ; LDI
        .byte 2, $ED, $A8           ; LDD
        .byte 2, $ED, $A1           ; CPI
        .byte 2, $ED, $A9           ; CPD
        .byte 0

; IM 1: la interrupción de cuadro del VDP despierta de HALT, salta a 38h y
; vuelve detrás de HALT; tres veces
grupo_im1:
        xor a
        ld (cnt_int),a
        ld (tras_halt),a
        ld a,$20                    ; registro 1: la interrupción de cuadro
        out (VCTRL),a
        ld a,$81
        out (VCTRL),a
        in a,(VCTRL)                ; (la pendiente, borrada)
        im 1
        ei
        halt
        ld hl,tras_halt
        inc (hl)
        halt
        inc (hl)
        halt
        inc (hl)
        di
        ld a,$00
        out (VCTRL),a
        ld a,$81
        out (VCTRL),a
        ld a,(cnt_int)
        cp 3
        jr nz,@x
        ld a,(tras_halt)
        cp 3
@x:
        ld hl,t_im1
        jp resultado

t_nl:       .byte 10, 0
t_bien:     .byte "Z80PRUEBA BIEN", 0
t_mal:      .byte "Z80PRUEBA MAL", 0
t_add:      .byte "ADD", 0
t_add_v:    .byte "ADD V", 0
t_sub:      .byte "SUB", 0
t_xor:      .byte "XOR", 0
t_daa:      .byte "DAA", 0
t_daa2:     .byte "DAA RESTA", 0
t_cp:       .byte "CP 3 Y 5", 0
t_adc16:    .byte "ADC HL", 0
t_sbc16:    .byte "SBC HL", 0
t_ldir:     .byte "LDIR", 0
t_cpir:     .byte "CPIR", 0
t_cb:       .byte "GIROS CB", 0
t_ixiy:     .byte "IX IY", 0
t_ddcb:     .byte "DDCB", 0
t_ixh:      .byte "IXH IXL", 0
t_ex:       .byte "EX EXX", 0
t_pila:     .byte "PILA", 0
t_im1:      .byte "IM 1 HALT", 0

        .pad $7FF0, 0
        .cabecera_sega 0, 0, $4C
