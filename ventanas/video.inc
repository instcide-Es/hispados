; =============================================================================
;  Hispa Ventanas - driver de pantalla (modo protegido)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Interfaz del driver (lo único que usan las demás capas):
;    vid_detectar   (modo real, video16.inc) elige el modo
;    vid_abrir      pone el modo gráfico y la paleta. CF=1 si no se puede
;    vid_cerrar     vuelve al modo de texto que había
;    vid_presentar  lleva a la pantalla un rectángulo de la superficie
;                   EAX=x0 EBX=y0 ECX=x1 EDX=y1 (x1 e y1, fuera)
;    vid_ancho, vid_alto, vid_bits   lo que se ha puesto
;
;  Las capas de arriba dibujan siempre en la superficie (un byte por punto,
;  índices de la paleta de Hispa Ventanas); aquí se convierte al formato de la
;  pantalla: 8 bits (se copia), 15/16, 24 y 32 bits (por la tabla pal_nat) o
;  los cuatro planos de la VGA de 16 colores.
; =============================================================================

vid_abrir:
        cmp byte [vid_tipo], 1
        jne .vga
        mov esi, pt_t_poniendo      ; [CIRRUS] por si no vuelve
        call pt_anadir
        call pt_guardar
        mov dword [ban_actual], -1
        movzx eax, word [ban_seg]   ; [BANCA] la ventana, como puntero
        shl eax, 4
        sub eax, [base]
        mov [ban_ptr], eax
        cmp byte [vid_camino], VC_BANCA
        je .banca
        mov eax, [vid_paso]         ; marco lineal: hacerlo accesible (0800h)
        imul eax, [vid_alto]
        mov edi, eax
        mov esi, eax
        shr esi, 16
        mov ecx, [vid_fis]
        mov ebx, ecx
        shr ebx, 16
        mov ax, 0x0800
        int 0x31
        jc .sinmarco
        shl ebx, 16
        mov bx, cx
        sub ebx, [base]
        mov [vid_ptr], ebx
        mov eax, 0x4F02
        movzx ebx, word [vid_modo]
        cmp byte [vid_camino], VC_LINEAL
        jne .m1
        or bh, 0x40                 ; con marco lineal
.m1:
        int 0x10
        cmp ax, 0x004F
        jne .reserva
        cmp byte [vid_camino], VC_CIRRUS
        jne .lineal
        call cl_encender            ; [CIRRUS] la apertura lineal del chip
        call cl_comprobar
        jnc .cirok
        mov esi, pt_t_apmal         ; no es la memoria de la pantalla: por
        call pt_anadir              ; la ventana
        mov byte [vid_camino], VC_BANCA
        jmp .banpres
.cirok:
        mov esi, pt_t_apbien
        call pt_anadir
.lineal:
        movzx eax, byte [vid_octetos]
        mov eax, [pres_tabla+eax*4-4]
        mov [vid_presenta], eax
        jmp .paleta
.sinmarco:
        cmp byte [vid_camino], VC_CIRRUS
        jne .reserva
        mov byte [vid_camino], VC_BANCA     ; (la apertura no se puede usar)
.banca:
        mov eax, 0x4F02             ; [BANCA] el modo, sin marco lineal
        movzx ebx, word [vid_modo]
        int 0x10
        cmp ax, 0x004F
        jne .reserva
.banpres:
        cmp byte [ban_ok], 0
        je .reserva
        mov esi, pt_t_banca2
        call pt_anadir
        mov dword [vid_presenta], pres_banca
        jmp .paleta
.reserva:
        mov esi, pt_t_reserva
        call pt_anadir
        mov byte [vid_tipo], 0      ; VESA ha fallado: VGA de 16 colores
        mov dword [vid_ancho], 640
        mov dword [vid_alto], 480
        mov dword [vid_paso], 80
        mov byte [vid_bits], 4
        mov byte [vid_octetos], 1
.vga:
        mov eax, 0x0012
        int 0x10
        mov eax, 0x0F00
        int 0x10
        cmp al, 0x12
        jne .mal
        mov eax, 0xA0000
        sub eax, [base]
        mov [vid_ptr], eax
        mov dword [vid_presenta], pres_vga
        xor ebx, ebx                ; los 16 colores, a los registros 0-15 del DAC
.atr:
        mov eax, 0x1000
        mov bh, bl
        int 0x10
        inc bl
        cmp bl, 16
        jb .atr
.paleta:
        call vid_paleta
        call pt_guardar             ; [CIRRUS] lo que ha salido
        clc
        ret
.mal:
        stc
        ret

; =============================================================================
;  [CIRRUS] La apertura lineal de una Cirrus Logic GD54xx/GD754x (PCI)
;
;  Con los modos de VBE sin marco lineal (la VBE 1.2 de los portátiles con
;  GD7548, por ejemplo), se pone el modo por la ventana (4F02h sin el bit
;  14) y se escribe por la apertura lineal del chip, la BAR0 de PCI (que
;  video16.inc ha encontrado y encendido en el registro de órdenes). En los
;  chips PCI la apertura siempre descodifica la memoria de la pantalla; lo
;  que la puede estorbar son los modos de escritura extendidos del
;  controlador de gráficos (GR0B: bits 1 y 4 multiplican la dirección por 8
;  o por 16, el 2 son los modos 4 y 5 y el 3 los latches de 8 octetos), así
;  que se quitan. Escrito a partir de la documentación pública de los
;  registros de Cirrus Logic, mirando cómo lo hacen cirrusfb de Linux y la
;  Cirrus de QEMU (GPL-2.0), sin copiar nada.
; =============================================================================
cl_encender:
        push eax
        push edx
        mov dx, 0x3C4               ; SR6 = 12h: las extensiones, abiertas
        mov ax, 0x1206
        out dx, ax
        mov dx, 0x3CE               ; GR0B: sin modos de escritura extendidos
        mov al, 0x0B
        out dx, al
        inc dx
        in al, dx
        and al, 0xE1
        out dx, al
        pop edx
        pop eax
        ret

; ¿La apertura es la memoria de la pantalla? Se escribe por un lado y se lee
; por el otro (la ventana, en el principio de la memoria), en dos sitios.
; CF=1 si no. Sin ventana no se puede mirar: se da por buena
cl_comprobar:
        pushad
        cmp byte [ban_ok], 0
        je .bien
        xor edx, edx
        call ban_poner
        mov esi, [vid_ptr]
        mov edi, [ban_ptr]
        mov eax, [esi]              ; lo que había
        mov ebx, [esi+0x404]
        mov dword [esi], 0x5AC31E96
        cmp dword [edi], 0x5AC31E96
        jne .mal
        mov dword [edi+0x404], 0xA53CE169
        cmp dword [esi+0x404], 0xA53CE169
        jne .mal
        mov [esi], eax
        mov [esi+0x404], ebx
.bien:
        popad
        clc
        ret
.mal:
        popad
        stc
        ret

; =============================================================================
;  [BANCA] La pantalla por la ventana de 64 KB (VBE 1.x sin marco lineal)
;
;  Para las tarjetas VBE sin marco lineal ni apertura conocida (las de los
;  portátiles viejos: Toshiba, Acer, HP OmniBook...): se sigue dibujando en
;  la superficie de un octeto por punto y lo que cambia se lleva a la
;  pantalla por la ventana (A000h) de VBE, moviéndola con 4F05h (el
;  servidor DPMI la pasa a la BIOS) solo cuando hace falta. La ventana se
;  pone siempre al principio de un trozo de su tamaño (64 KB): así vale con
;  cualquier granularidad. Las filas que no son de 8 bits se convierten antes
;  en fila_buf.
; =============================================================================
; EDX = dónde empieza la ventana (múltiplo de su tamaño)
ban_poner:
        pushad
        mov [ban_actual], edx
        mov eax, edx
        xor edx, edx
        div dword [ban_gran]
        mov edx, eax
        mov eax, 0x4F05
        movzx ebx, byte [ban_ven]   ; (BH=0: poner)
        int 0x10
        popad
        ret

; ESI=de dónde, EAX=a qué octeto de la memoria de la pantalla, ECX=cuántos
ban_copiar:
.l:
        test ecx, ecx
        jz .x
        mov edx, [ban_tam]
        dec edx
        mov ebx, eax
        and ebx, edx                ; dentro de la ventana
        mov edx, eax
        sub edx, ebx                ; el principio de la ventana
        cmp edx, [ban_actual]
        je .ya
        call ban_poner
.ya:
        mov edi, [ban_ptr]
        add edi, ebx
        mov edx, [ban_tam]
        sub edx, ebx                ; lo que cabe hasta el final de la ventana
        cmp edx, ecx
        jbe .n
        mov edx, ecx
.n:
        add eax, edx
        sub ecx, edx
        push ecx
        mov ecx, edx
        shr ecx, 2
        rep movsd
        mov ecx, edx
        and ecx, 3
        rep movsb
        pop ecx
        jmp .l
.x:
        ret

pres_banca:
        mov esi, ebx
        imul esi, [sup_ancho]
        add esi, eax
        add esi, [sup_ptr]
        movzx ebp, byte [vid_octetos]
        imul eax, ebp
        mov edi, ebx
        imul edi, [vid_paso]
        add edi, eax                ; EDI: el octeto en la memoria de la pantalla
.f:
        push ecx
        push edx
        push esi
        push edi
        cmp ebp, 1
        je .copia
        mov edi, fila_buf           ; la fila, al formato de la pantalla
        push ecx
.p:
        movzx eax, byte [esi]
        inc esi
        mov eax, [pal_nat+eax*4]
        cmp ebp, 2
        je .o2
        cmp ebp, 3
        je .o3
        stosd
        jmp .s
.o2:
        stosw
        jmp .s
.o3:
        stosw
        shr eax, 16
        stosb
.s:
        dec ecx
        jnz .p
        pop ecx
        imul ecx, ebp
        mov esi, fila_buf
.copia:
        mov eax, [esp]
        call ban_copiar
        pop edi
        pop esi
        pop edx
        pop ecx
        add esi, [sup_ancho]
        add edi, [vid_paso]
        dec edx
        jnz .f
        ret

; =============================================================================
;  [CIRRUS] PANTALLA.TXT: el registro que empieza video16.inc
; =============================================================================
; ESI=texto, al final del registro
pt_anadir:
        pushad
        movzx ebx, word [pt_n]
.l:
        lodsb
        test al, al
        jz .x
        cmp ebx, PT_MAX - 1
        jae .x
        mov [pt_buf+ebx], al
        inc ebx
        jmp .l
.x:
        mov [pt_n], bx
        popad
        ret

; si pt_si=1, a PANTALLA.TXT (en la carpeta de VENTANAS.COM). Los errores,
; sin decir nada (un disquete protegido, por ejemplo)
pt_guardar:
        pushad
        cmp byte [pt_si], 0
        je .x
        call dir_propia_poner
        mov edi, pt_ruta
        mov esi, dir_propia
        call pon_cad
        mov esi, pt_nombre
        call pon_cad
        mov byte [edi], 0
        mov esi, pt_ruta
        call dos_crear
        jc .x
        mov ebx, eax
        mov esi, pt_buf
        movzx ecx, word [pt_n]
        call dos_escribir
        call dos_cerrar
.x:
        popad
        ret
pt_nombre   db "PANTALLA.TXT", 0
pt_t_poniendo db "Poniendo el modo...", 13, 10, 0
pt_t_apbien db "Apertura lineal de la Cirrus comprobada: bien", 13, 10, 0
pt_t_apmal  db "La apertura lineal de la Cirrus NO es la memoria de la pantalla: por ventanas", 13, 10, 0
pt_t_banca2 db "Por la ventana de VBE (4F05h)", 13, 10, 0
pt_t_reserva db "El modo no se ha podido poner: VGA de 640x480 y 16 colores", 13, 10, 0

vid_cerrar:
        movzx eax, byte [modo_ant]
        cmp al, 7
        je .m
        cmp al, 3
        jbe .m
        mov al, 3
.m:
        int 0x10
        mov byte [en_grafico], 0
        ret

; La paleta: los 16 colores de Hispa Ventanas (paleta16), un cubo de 6x6x6
; (16-231) y una escala de grises (232-255) para las etapas siguientes.
vid_paleta:
        pushad
        mov esi, paleta16
        mov edi, pal_rgb
        mov ecx, 16
.p16:
        movsw
        movsb
        xor al, al
        stosb
        loop .p16
        xor ebx, ebx                ; cubo: índice 16 + 36r + 6g + b
.cubo:
        mov eax, ebx
        xor edx, edx
        mov ecx, 36
        div ecx
        imul eax, 51
        stosb
        mov eax, edx
        xor edx, edx
        mov ecx, 6
        div ecx
        imul eax, 51
        stosb
        imul eax, edx, 51
        stosb
        xor al, al
        stosb
        inc ebx
        cmp ebx, 216
        jb .cubo
        xor ebx, ebx
.gris:
        imul eax, ebx, 11
        stosb
        stosb
        stosb
        xor al, al
        stosb
        inc ebx
        cmp ebx, 24
        jb .gris

        cmp byte [vid_octetos], 1
        jne .directo
        mov ecx, 256                ; el DAC de la VGA (6 bits por componente)
        cmp byte [vid_tipo], 0
        jne .dac
        mov ecx, 16
.dac:
        mov dx, 0x3C8
        xor al, al
        out dx, al
        inc dx
        mov esi, pal_rgb
.d1:
        lodsb
        shr al, 2
        out dx, al
        lodsb
        shr al, 2
        out dx, al
        lodsb
        shr al, 2
        out dx, al
        inc esi
        loop .d1
        popad
        ret
.directo:
        mov esi, pal_rgb            ; cada color, en el formato de la pantalla
        mov edi, pal_nat
        mov ebp, 256
.n1:
        xor ebx, ebx
        xor edx, edx
.n2:
        movzx eax, byte [esi+edx]
        mov cl, 8
        sub cl, [vid_masc+edx*2]
        shr eax, cl
        mov cl, [vid_masc+edx*2+1]
        shl eax, cl
        or ebx, eax
        inc edx
        cmp edx, 3
        jb .n2
        mov [edi], ebx
        add esi, 4
        add edi, 4
        dec ebp
        jnz .n1
        popad
        ret

; EAX=x0 EBX=y0 ECX=x1 EDX=y1: de la superficie a la pantalla
vid_presentar:
        cmp dword [dx_prog], 0      ; [DX] la pantalla es de un programa de DirectX
        je .dx
        call dx_tapa
        jz .dxno
.dx:
        pushad
        test eax, eax
        jns .a
        xor eax, eax
.a:
        test ebx, ebx
        jns .b
        xor ebx, ebx
.b:
        cmp ecx, [vid_ancho]
        jle .c
        mov ecx, [vid_ancho]
.c:
        cmp edx, [vid_alto]
        jle .d
        mov edx, [vid_alto]
.d:
        sub ecx, eax
        jle .x
        sub edx, ebx
        jle .x
        call [vid_presenta]
.x:
        popad
.dxno:
        ret

; Los presentadores reciben EAX=x EBX=y ECX=ancho EDX=alto, ya dentro de la
; pantalla.
            align 4
pres_tabla  dd pres_8, pres_16, pres_24, pres_32

; prepara ESI (superficie), EDI (pantalla) y los saltos de fin de fila
pres_prep:
        mov esi, ebx
        imul esi, [sup_ancho]
        add esi, eax
        add esi, [sup_ptr]
        mov edi, ebx
        imul edi, [vid_paso]
        movzx ebx, byte [vid_octetos]
        imul eax, ebx
        add edi, eax
        add edi, [vid_ptr]
        mov eax, [sup_ancho]
        sub eax, ecx
        mov [pr_salto_s], eax
        imul ebx, ecx
        mov eax, [vid_paso]
        sub eax, ebx
        mov [pr_salto_d], eax
        mov ebx, ecx
        ret

pres_8:
        call pres_prep
.f:
        mov ecx, ebx
        shr ecx, 2
        rep movsd
        mov ecx, ebx
        and ecx, 3
        rep movsb
        add esi, [pr_salto_s]
        add edi, [pr_salto_d]
        dec edx
        jnz .f
        ret

pres_16:
        call pres_prep
.f:
        mov ecx, ebx
.p:
        movzx eax, byte [esi]
        inc esi
        mov eax, [pal_nat+eax*4]
        mov [edi], ax
        add edi, 2
        dec ecx
        jnz .p
        add esi, [pr_salto_s]
        add edi, [pr_salto_d]
        dec edx
        jnz .f
        ret

pres_24:
        call pres_prep
.f:
        mov ecx, ebx
.p:
        movzx eax, byte [esi]
        inc esi
        mov eax, [pal_nat+eax*4]
        mov [edi], ax
        shr eax, 16
        mov [edi+2], al
        add edi, 3
        dec ecx
        jnz .p
        add esi, [pr_salto_s]
        add edi, [pr_salto_d]
        dec edx
        jnz .f
        ret

pres_32:
        call pres_prep
.f:
        mov ecx, ebx
.p:
        movzx eax, byte [esi]
        inc esi
        mov eax, [pal_nat+eax*4]
        stosd
        dec ecx
        jnz .p
        add esi, [pr_salto_s]
        add edi, [pr_salto_d]
        dec edx
        jnz .f
        ret

; VGA de 16 colores: cuatro planos de un bit. Se escribe por octetos enteros
; (8 puntos), plano a plano, con el modo de escritura 0.
pres_vga:
        add ecx, eax
        add ecx, 7
        and ecx, ~7
        and eax, ~7
        sub ecx, eax
        shr ecx, 3
        mov [pr_n], ecx
        mov [pr_alto], edx
        mov esi, ebx
        imul esi, [sup_ancho]
        add esi, eax
        add esi, [sup_ptr]
        mov edi, ebx
        imul edi, 80
        shr eax, 3
        add edi, eax
        add edi, [vid_ptr]
.fila:
        xor ecx, ecx                ; CL = plano
.plano:
        mov ax, 0x0102
        shl ah, cl
        mov dx, 0x3C4               ; máscara de planos del secuenciador
        out dx, ax
        push esi
        push edi
        mov ebx, [pr_n]
.octeto:
        mov ch, 8
.bit:
        mov al, [esi]
        inc esi
        shr al, cl
        shr al, 1
        rcl ah, 1
        dec ch
        jnz .bit
        mov [edi], ah
        inc edi
        dec ebx
        jnz .octeto
        pop edi
        pop esi
        inc cl
        cmp cl, 4
        jb .plano
        add esi, [sup_ancho]
        add edi, 80
        dec dword [pr_alto]
        jnz .fila
        mov dx, 0x3C4
        mov ax, 0x0F02
        out dx, ax
        ret
