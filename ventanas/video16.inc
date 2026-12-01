; =============================================================================
;  Hispa Ventanas - driver de pantalla, parte de modo real: elegir el modo
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Se hace antes de entrar en modo protegido porque las funciones de VBE
;  4F00h, 4F01h y 4F15h escriben en un búfer de memoria convencional.
;  Escrito a partir de las especificaciones públicas VBE 2.0/3.0 y VBE/DDC
;  1.1 y del formato EDID 1.3 de VESA.
;
;  [PANTALLA] Cómo se elige el modo (docs/VENTANAS.md, «La pantalla»):
;   0. [CIRRUS] cl_buscar mira si hay una Cirrus Logic GD54xx/GD754x por PCI
;      (su apertura lineal, la BAR0): con ella, los modos de VBE sin marco
;      lineal (VBE 1.2 de los portátiles) van por la apertura del chip
;      («Cirrus nativo»); sin ella, por la ventana de 64 KB de VBE («por
;      ventanas», ban_* de video.inc). Lo que se ve, a PANTALLA.TXT.
;   1. vl_listar apunta en vl_tabla las resoluciones que da de verdad la
;      tarjeta (VESA 1.2 o más: con marco lineal, por la apertura de la
;      Cirrus o por ventanas; de 640x480 a 2560x1600) y, de cada
;      una, en qué colores: 256 (8 bits), 32.768 o 65.536 (15 o 16) y 16,7
;      millones (24 o 32). Configuración › Resolución enseña esta lista.
;   2. vl_edid lee el EDID de la pantalla (VBE/DDC, 4F15h): su resolución
;      nativa (la del primer «detailed timing»), en edid_an y edid_al.
;   3. La resolución: la pedida (opción /1024, /800, /640 o /MODO:AxB de la
;      línea de órdenes; si no, «Modo=» de [Pantalla] en VENTANAS.INI, que
;      ya ha leído vid_ini) si la tarjeta la da; si no se ha pedido ninguna
;      o no existe en este equipo, la automática (vl_auto): la nativa de la
;      pantalla si la tarjeta la da (hasta 1920x1200) o, si no, la mayor que
;      quepa en ella; sin EDID, 800x600 como siempre (un monitor de tubo
;      viejo puede no ver más).
;   4. Los colores: los pedidos (/8 /15 /16 /24 /32 o los de «Modo=») si
;      esa resolución los tiene (16 vale por 15 y 32 por 24 y al revés); si
;      no, 256 colores (lo más rápido) o, con /COLOR, los más que haya.
; =============================================================================

VL_MAX      equ 32                  ; resoluciones apuntadas, como mucho
VL_TAM      equ 16                  ; cada una: ancho, alto, colores (bits:
VL_AN       equ 0                   ;   0 8, 1 15, 2 16, 3 24, 4 32) y el
VL_AL       equ 2                   ;   número de modo de cada uno
VL_MASC     equ 4
VL_MODOS    equ 6                   ; 5 palabras

VC_LINEAL   equ 0                   ; [CIRRUS] vid_camino: marco lineal de VBE 2.0,
VC_CIRRUS   equ 1                   ;   la apertura lineal de la Cirrus (VBE sin
VC_BANCA    equ 2                   ;   marco) o la ventana de 64 KB de VBE

; Elige el modo. Deja vid_tipo (1 VESA, 0 VGA), vid_modo, vid_ancho,
; vid_alto, vid_paso, vid_bits, vid_octetos, vid_fis y las máscaras.
; CF=1: no hay ni VGA.
vid_detectar:
        mov word [pt_n], 0          ; [CIRRUS] el registro (PANTALLA.TXT)
        mov si, pt_t_cab
        call pt_s
        cmp byte [op_vga], 0
        jne .vga
        call cl_buscar
        mov dword [vbe_info], 'VBE2'
        mov ax, 0x4F00
        mov di, vbe_info
        int 0x10
        push cs
        pop es
        cmp ax, 0x004F
        jne .sinvbe
        cmp dword [vbe_info], 'VESA'
        jne .sinvbe
        mov ax, [vbe_info+4]
        mov [vbe_ver], ax
        call pt_vbe
        cmp word [vbe_ver], 0x0100
        jb .sinvbe
        call vl_listar
        call vl_edid
        call pt_edid
        mov si, [op_ancho]          ; ¿se ha pedido una resolución?
        test si, si
        jz .auto
        mov di, [op_alto]
        call vl_buscar
        jnc .res
.auto:
        mov byte [vl_autosi], 1
        call vl_auto
        jc .ninguno
.res:
        mov [vl_elegida], bx
        call vl_colores             ; -> CX=modo
        call vid_info_modo
        jc .ninguno
        mov [vid_modo], cx
        mov [vid_bits], al
        mov [vid_paso], bx
        mov al, [modo_info+0x19]
        add al, 7
        shr al, 3
        mov [vid_octetos], al
        mov eax, [modo_info+0x28]   ; el marco lineal de VBE 2.0...
        mov dl, [vim_camino]
        mov [vid_camino], dl
        cmp dl, VC_LINEAL
        je .fis
        mov eax, [cl_bar]           ; ... o la apertura de la Cirrus
        cmp dl, VC_CIRRUS
        je .fis
        xor eax, eax                ; (por ventanas: sin marco)
.fis:
        mov [vid_fis], eax
        mov eax, [di]
        mov [vid_masc], eax
        mov ax, [di+4]
        mov [vid_masc+4], ax
        mov byte [vid_tipo], 1
        mov ax, [modo_info+0x12]
        mov [vid_ancho], ax
        mov ax, [modo_info+0x14]
        mov [vid_alto], ax
        call pt_elegido
        push cs
        pop es
        clc
        ret
.sinvbe:
        mov si, pt_t_sinvbe
        call pt_s
        jmp .vgapt
.ninguno:
        mov si, pt_t_ninguno
        call pt_s
.vgapt:
        mov byte [pt_si], 1         ; (sin VESA que valga: que se sepa por qué)
.vga:
        push cs
        pop es
        mov ax, 0x1A00              ; ¿hay VGA?
        int 0x10
        cmp al, 0x1A
        jne .no
        cmp bl, 7
        je .sivga
        cmp bl, 8
        jne .no
.sivga:
        mov byte [vid_tipo], 0
        mov word [vid_ancho], 640
        mov word [vid_alto], 480
        mov word [vid_paso], 80
        mov byte [vid_bits], 4
        mov byte [vid_octetos], 1
        clc
        ret
.no:
        stc
        ret

;   (interna) CX=modo: 4F01h en modo_info y, si vale para Hispa Ventanas
; (admitido, gráfico, un plano, 8 bits de paleta o color directo de 15, 16,
; 24 o 32), AL=bits (8, 15, 16, 24 o 32), BX=octetos por línea, DI=las
; máscaras (las «lineales» de VBE 3.0 si las hay) y vim_camino: VC_LINEAL
; (marco lineal de VBE 2.0), VC_CIRRUS (sin él, por la apertura de la Cirrus)
; o VC_BANCA (por la ventana de 64 KB; también ban_*). CF=1 si no vale.
; /NATIVO (pruebas) no hace caso del marco lineal de VBE; /BANCA, ni de él
; ni de la Cirrus. Conserva CX, SI y FS
vid_info_modo:
        push si
        push fs
        push cx
        mov ax, 0x4F01
        mov di, modo_info
        push cs
        pop es
        int 0x10
        pop cx
        pop fs
        pop si
        cmp ax, 0x004F
        jne .no
        mov ax, [modo_info]         ; admitido y gráfico
        and al, 0x11
        cmp al, 0x11
        jne .no
        cmp word [vbe_ver], 0x0102  ; (en VBE 1.0 y 1.1 el tamaño es opcional)
        jae .v12
        test byte [modo_info], 0x02
        jz .no
.v12:
        cmp byte [modo_info+0x18], 1
        jne .no
        call ban_mirar              ; la ventana, por si hace falta
        mov byte [vim_camino], VC_LINEAL
        test byte [modo_info], 0x80 ; ¿marco lineal de VBE 2.0?
        jz .sinlin
        cmp word [vbe_ver], 0x0200
        jb .sinlin
        cmp byte [op_camino], 0
        je .camino
.sinlin:
        mov byte [vim_camino], VC_CIRRUS
        cmp dword [cl_bar], 0
        je .banca
        cmp byte [op_camino], 2
        jne .camino
.banca:
        mov byte [vim_camino], VC_BANCA
        cmp byte [ban_ok], 0
        je .no
.camino:
        mov di, modo_info+0x1F      ; máscaras (las «lineales» en VBE 3.0)
        mov bx, [modo_info+0x10]
        cmp byte [vim_camino], VC_LINEAL
        jne .v2
        cmp word [vbe_ver], 0x0300
        jb .v2
        cmp word [modo_info+0x32], 0
        je .v2
        mov di, modo_info+0x36
        mov bx, [modo_info+0x32]
.v2:
        test bx, bx
        jz .no
        mov al, [modo_info+0x19]    ; bits por punto
        mov ah, [modo_info+0x1B]    ; modelo de memoria
        cmp ah, 4                   ; puntos empaquetados: solo 8 bits
        jne .directo
        cmp al, 8
        jne .no
        clc
        ret
.directo:
        cmp ah, 6                   ; color directo
        jne .no
        mov ah, [di]                ; bits de rojo + verde + azul
        add ah, [di+2]
        add ah, [di+4]
        cmp al, 32
        je .d32
        mov al, ah
        cmp al, 15
        je .si
        cmp al, 16
        je .si
        cmp al, 24
        je .si
.no:
        stc
        ret
.d32:
        cmp ah, 24
        jne .no
.si:
        clc
        ret

; (interna) [BANCA] la ventana del modo de modo_info por la que se puede
; escribir (la A o, si no, la B): ban_ok=1 y ban_ven, ban_seg, ban_tam y
; ban_gran (en octetos). Hace falta que el modo tenga ventanas (bit 6 de los
; atributos a 0), que el tamaño sea una potencia de 2 (64 KB casi siempre) y
; la granularidad no pase de él. Conserva todo menos AX
ban_mirar:
        push bx
        push dx
        mov byte [ban_ok], 0
        test byte [modo_info], 0x40
        jnz .x
        xor bx, bx                  ; BL = la ventana (0 A, 1 B)
        mov al, [modo_info+0x02]
        and al, 0x05                ; existe y se puede escribir
        cmp al, 0x05
        je .ven
        inc bx
        mov al, [modo_info+0x03]
        and al, 0x05
        cmp al, 0x05
        jne .x
.ven:
        mov [ban_ven], bl
        shl bx, 1
        mov ax, [modo_info+0x08+bx] ; su segmento
        test ax, ax
        jnz .seg
        mov ax, 0xA000
.seg:
        mov [ban_seg], ax
        movzx eax, word [modo_info+0x06]    ; tamaño (KB)
        test ax, ax
        jz .x
        mov dx, ax
        dec dx
        test ax, dx
        jnz .x
        cmp ax, 64
        ja .x
        shl eax, 10
        mov [ban_tam], eax
        movzx edx, word [modo_info+0x04]    ; granularidad (KB)
        test dx, dx
        jz .x
        shl edx, 10
        cmp edx, eax
        ja .x
        mov [ban_gran], edx
        mov byte [ban_ok], 1
.x:
        pop dx
        pop bx
        ret

; (interna) [CIRRUS] ¿una Cirrus Logic GD54xx/GD754x por PCI (BIOS PCI,
; INT 1Ah B1xxh)? cl_id (el dispositivo), cl_bdf (bus, dispositivo y
; función) y cl_bar: su apertura lineal (la BAR0 de memoria; si la BAR0 es
; de puertos, la BAR1), 0 si no hay. Si el chip tiene apagada la memoria en
; el registro de órdenes de PCI, la enciende
cl_buscar:
        mov dword [cl_bar], 0
        cmp byte [op_camino], 2     ; (/BANCA: como si no la hubiera)
        je .x
        mov ax, 0xB101
        xor edi, edi
        int 0x1A
        jc .x
        cmp edx, 0x20494350         ; «PCI »
        jne .x
        mov si, cl_ids
.id:
        mov cx, [si]
        jcxz .x
        add si, 2
        push si
        mov ax, 0xB102
        mov dx, 0x1013              ; Cirrus Logic
        xor si, si
        int 0x1A
        pop si
        jc .id
        test ah, ah
        jnz .id
        mov [cl_id], cx
        mov [cl_bdf], bx
        mov di, 0x10                ; BAR0
        call cl_leer
        test cl, 1
        jz .mem
        mov di, 0x14                ; (de puertos: la memoria, en la BAR1)
        call cl_leer
        test cl, 1
        jnz .x
.mem:
        and ecx, 0xFFFFFFF0
        jz .x
        mov [cl_bar], ecx
        mov ax, 0xB109              ; el registro de órdenes: memoria encendida
        mov bx, [cl_bdf]
        mov di, 0x04
        int 0x1A
        jc .x
        mov [cl_orden], cx
        test cl, 0x02
        jnz .x
        or cl, 0x02
        mov ax, 0xB10C
        mov bx, [cl_bdf]
        mov di, 0x04
        int 0x1A
.x:
        push cs
        pop es
        ret
cl_leer:
        mov ax, 0xB10A
        mov bx, [cl_bdf]
        int 0x1A
        jnc .x
        xor ecx, ecx
.x:
        ret
; GD5430/5440, 5432, 5434, 5434 (8 MB), 5436, 5446, 5480; GD7548, 7555,
; 7556; GD7542, 7543, 7541
cl_ids      dw 0x00A0, 0x00A2, 0x00A4, 0x00A8, 0x00AC, 0x00B8, 0x00BC
            dw 0x0038, 0x0040, 0x004C, 0x1200, 0x1202, 0x1204, 0

; (interna) la lista de modos de la tarjeta, a vl_tabla (vl_n resoluciones)
vl_listar:
        mov word [vl_n], 0
        lfs si, [vbe_info+0x0E]     ; lista de modos
.m1:
        mov cx, [fs:si]
        add si, 2
        cmp cx, 0xFFFF
        je .x
        call vid_info_modo
        call pt_modo                ; (al registro; conserva todo)
        jc .m1
        mov dx, [modo_info+0x12]    ; de 640x480 a 2560x1600
        cmp dx, 640
        jb .m1
        cmp dx, 2560
        ja .m1
        mov dx, [modo_info+0x14]
        cmp dx, 480
        jb .m1
        cmp dx, 1600
        ja .m1
        call vl_bit                 ; AL=bits -> BX=su número (0-4)
        push si
        mov si, [modo_info+0x12]
        mov di, [modo_info+0x14]
        push bx
        call vl_buscar
        pop dx
        jnc .ya
        mov ax, [vl_n]              ; nueva
        cmp ax, VL_MAX
        jae .lleno
        inc word [vl_n]
        imul bx, ax, VL_TAM
        add bx, vl_tabla
        mov [bx+VL_AN], si
        mov [bx+VL_AL], di
        mov word [bx+VL_MASC], 0
.ya:
        mov si, dx                  ; (el primero de cada uno: el que vale)
        bts [bx+VL_MASC], si
        jc .lleno
        shl si, 1
        mov [bx+VL_MODOS+si], cx
.lleno:
        pop si
        jmp .m1
.x:
        ret

; (interna) AL=bits (8, 15, 16, 24, 32) -> BX=0-4
vl_bit:
        xor bx, bx
        cmp al, 8
        je .x
        inc bx
        cmp al, 15
        je .x
        inc bx
        cmp al, 16
        je .x
        inc bx
        cmp al, 24
        je .x
        inc bx
.x:
        ret

; (interna) SI=ancho DI=alto -> BX=su resolución en vl_tabla; CF=1 si no está
vl_buscar:
        push cx
        mov bx, vl_tabla
        mov cx, [vl_n]
        jcxz .no
.b:
        cmp [bx+VL_AN], si
        jne .s
        cmp [bx+VL_AL], di
        jne .s
        pop cx
        clc
        ret
.s:
        add bx, VL_TAM
        loop .b
.no:
        pop cx
        stc
        ret

; (interna) el EDID de la pantalla (VBE/DDC 4F15h, función 01h, bloque 0):
; su resolución nativa, a edid_an y edid_al (0 si no se sabe)
vl_edid:
        mov word [edid_an], 0
        mov word [edid_al], 0
        mov di, dos_buf
        mov cx, 64
        xor ax, ax
        rep stosw
        mov ax, 0x4F15
        mov bx, 0x0001
        xor cx, cx
        xor dx, dx
        mov di, dos_buf
        push cs
        pop es
        int 0x10
        push cs
        pop es
        cmp ax, 0x004F
        jne .x
        cmp dword [dos_buf], 0xFFFFFF00     ; la cabecera: 00 FF FF FF FF FF FF 00
        jne .x
        cmp dword [dos_buf+4], 0x00FFFFFF
        jne .x
        cmp word [dos_buf+54], 0    ; el primer «detailed timing» (reloj <> 0)
        je .x
        mov al, [dos_buf+58]        ; ancho: 8 bits bajos en 56, altos en 58 (4-7)
        mov ah, al
        shr ah, 4
        mov al, [dos_buf+56]
        mov bx, ax
        mov al, [dos_buf+61]        ; alto: en 59 y 61 (4-7)
        mov ah, al
        shr ah, 4
        mov al, [dos_buf+59]
        cmp bx, 640
        jb .x
        cmp ax, 480
        jb .x
        mov [edid_an], bx
        mov [edid_al], ax
.x:
        ret

; (interna) la resolución automática -> BX=en vl_tabla; CF=1 si no hay
; ninguna. Con EDID: la nativa, si la da la tarjeta y no pasa de 1920x1200;
; si no, la mayor (en puntos) que quepa en la nativa y en 1920x1200. Sin
; EDID (o si no cabe ninguna): 800x600, 640x480 o 1024x768, la primera que
; haya; si no, la primera de la lista
vl_auto:
        mov si, [edid_an]
        test si, si
        jz .sin
        mov di, [edid_al]
        cmp si, 1920
        ja .mayor
        cmp di, 1200
        ja .mayor
        call vl_buscar
        jnc .x
.mayor:
        cmp si, 1920
        jbe .m1
        mov si, 1920
.m1:
        cmp di, 1200
        jbe .m2
        mov di, 1200
.m2:
        xor eax, eax                ; EAX=los puntos de la mejor, DX=ella
        xor dx, dx
        mov bx, vl_tabla
        mov cx, [vl_n]
        jcxz .sin
.c:
        cmp [bx+VL_AN], si
        ja .cs
        cmp [bx+VL_AL], di
        ja .cs
        push eax
        push edx
        movzx eax, word [bx+VL_AN]
        movzx edx, word [bx+VL_AL]
        imul eax, edx
        mov ebp, eax
        pop edx
        pop eax
        cmp ebp, eax
        jbe .cs
        mov eax, ebp
        mov dx, bx
.cs:
        add bx, VL_TAM
        loop .c
        mov bx, dx
        test bx, bx
        jnz .si
.sin:
        mov si, 800
        mov di, 600
        call vl_buscar
        jnc .x
        mov si, 640
        mov di, 480
        call vl_buscar
        jnc .x
        mov si, 1024
        mov di, 768
        call vl_buscar
        jnc .x
        cmp word [vl_n], 0
        je .no
        mov bx, vl_tabla
.si:
        clc
.x:
        ret
.no:
        stc
        ret

; (interna) BX=resolución en vl_tabla -> CX=el modo con los colores que
; tocan: los pedidos (op_bpp, o su pareja: 15/16, 24/32) y, si no, 256
; colores o (con /COLOR) los más que haya
vl_colores:
        mov dx, [bx+VL_MASC]
        mov al, [op_bpp]
        test al, al
        jz .orden
        push bx
        call vl_bit
        mov si, bx
        pop bx
        bt dx, si
        jc .ya
        test si, si                 ; la pareja: 15/16 (1, 2) y 24/32 (3, 4)
        jz .orden
        cmp si, 2
        ja .p34
        xor si, 3
        jmp .p2
.p34:
        xor si, 7
.p2:
        bt dx, si
        jc .ya
.orden:
        mov di, vl_pref
        cmp byte [op_color], 0
        je .o1
        mov di, vl_pref_color
.o1:
        mov cx, 5
.o2:
        movzx si, byte [di]
        inc di
        bt dx, si
        jc .ya
        loop .o2
        xor si, si                  ; (no pasa: alguno hay)
.ya:
        shl si, 1
        mov cx, [bx+VL_MODOS+si]
        ret
vl_pref     db 0, 4, 3, 2, 1        ; 256 colores; si no, los más que haya
vl_pref_color db 4, 3, 2, 1, 0      ; /COLOR

; =============================================================================
;  [PANTALLA] «Modo=» de [Pantalla] en VENTANAS.INI (al lado de VENTANAS.COM)
;  y la opción /MODO: AxB, AxBxC (C: 8, 15, 16, 24 o 32 bits) o AUTO
; =============================================================================
; Lee VENTANAS.INI; si tiene «Modo=», lo pone en lo que no haya dicho la
; línea de órdenes (la resolución, los colores o los dos)
vid_ini:
        cmp byte [op_vga], 0
        jne .x
        mov es, [env_seg]           ; la ruta propia: tras el doble cero del entorno
        xor di, di
        xor al, al
.e1:
        mov cx, 0xFFFF
        repne scasb
        cmp [es:di], al
        jne .e1
        add di, 3
        mov si, ruta
        mov bx, si
.c1:
        mov al, [es:di]
        inc di
        mov [si], al
        inc si
        cmp al, '\'
        jne .c2
        mov bx, si
.c2:
        cmp si, ruta + 110
        jae .c3
        test al, al
        jnz .c1
.c3:
        push cs
        pop es
        mov di, bx
        mov si, vi_n_ini
        mov cx, 13
        rep movsb
        mov ax, 0x3D00
        mov dx, ruta
        int 0x21
        jc .x
        mov bx, ax
        mov ah, 0x3F
        mov cx, 2047
        mov dx, dos_buf
        int 0x21
        jnc .l
        xor ax, ax
.l:
        mov si, ax
        mov byte [dos_buf+si], 0
        mov ah, 0x3E
        int 0x21
        mov si, dos_buf
        xor dl, dl                  ; DL=1: dentro de [Pantalla]
.linea:
        lodsb
        test al, al
        jz .x
        cmp al, ' '
        jbe .linea
        dec si
        cmp al, '['
        jne .clave
        mov di, vi_s_pan
        call vi_igual
        setz dl
        jmp .salta
.clave:
        test dl, dl
        jz .salta
        mov di, vi_k_modo
        call vi_igual
        jne .salta
.k1:
        lodsb
        cmp al, ' '
        je .k1
        cmp al, '='
        jne .salta
.k2:
        lodsb
        cmp al, ' '
        je .k2
        dec si
        mov byte [vi_ini], 1
        call vid_modo_texto
        jmp .x
.salta:
        lodsb
        test al, al
        jz .x
        cmp al, 10
        jne .salta
        jmp .linea
.x:
        push cs
        pop es
        ret

; (interna) ¿empieza SI por DI (en minúsculas, acabado en 0)? ZF=1 si sí,
; y SI pasa detrás; si no, SI no cambia
vi_igual:
        push si
.c:
        mov al, [di]
        test al, al
        jz .si
        mov ah, [si]
        cmp ah, 'A'
        jb .c1
        cmp ah, 'Z'
        ja .c1
        or ah, 0x20
.c1:
        cmp al, ah
        jne .no
        inc si
        inc di
        jmp .c
.si:
        add sp, 2
        cmp al, al
        ret
.no:
        pop si
        ret

; SI=texto: «AUTO», «AxB» o «AxBxC». vi_ini=1: viene de VENTANAS.INI (no
; cambia lo que ya ha puesto la línea de órdenes). Lo que no se entiende,
; no cuenta (se queda la automática)
vid_modo_texto:
        mov di, vi_auto
        call vi_igual
        jne .num
        cmp byte [vi_ini], 0
        jne .x
        mov word [op_ancho], 0      ; /MODO:AUTO (la de Configuración, al probarla)
        mov byte [op_res], 1
        mov byte [op_bpp], 0
.x:
        ret
.num:
        call vi_num
        mov cx, ax
        cmp cx, 640
        jb .x
        cmp cx, 2560
        ja .x
        call vi_por
        jne .x
        call vi_num
        mov dx, ax
        cmp dx, 480
        jb .x
        cmp dx, 1600
        ja .x
        xor bx, bx
        call vi_por
        jne .pon
        call vi_num
        mov bx, ax
.pon:
        cmp byte [vi_ini], 0
        je .r
        cmp byte [op_res], 0        ; (de VENTANAS.INI: lo de la línea, manda)
        jne .b
        mov byte [vl_origen], 1
.r:
        mov [op_ancho], cx
        mov [op_alto], dx
        mov byte [op_res], 1
.b:
        test bx, bx
        jz .x
        cmp byte [vi_ini], 0
        je .b2
        cmp byte [op_bpp], 0
        jne .x
.b2:
        mov [op_bpp], bl
        ret

; (interna) SI=dígitos -> AX=número (SI avanza)
vi_num:
        xor ax, ax
.d:
        mov bl, [si]
        sub bl, '0'
        cmp bl, 9
        ja .x
        imul ax, ax, 10
        xor bh, bh
        add ax, bx
        inc si
        jmp .d
.x:
        ret

; (interna) ¿una «x» (o «X», «*»)? ZF=1 y SI la pasa
vi_por:
        mov al, [si]
        or al, 0x20
        cmp al, 'x'
        je .si
        cmp al, '*' | 0x20
        jne .x
.si:
        inc si
        cmp al, al
.x:
        ret

vi_n_ini    db "VENTANAS.INI", 0
vi_s_pan    db "[pantalla]", 0
vi_k_modo   db "modo", 0
vi_auto     db "auto", 0

; =============================================================================
;  [CIRRUS] El registro de la pantalla: PANTALLA.TXT, al lado de VENTANAS.COM
;  (lo escribe pt_guardar, de video.inc, si pt_si=1: sin marco lineal de VBE,
;  con una Cirrus o en la VGA de reserva). Lo que ha visto: VBE, la Cirrus,
;  cada modo y su camino, el EDID y el modo elegido. En ASCII, para mandarlo
;  tal cual si la pantalla no va.
; =============================================================================
; (internas, de modo real) AL / SI=texto / AX en hex. / EAX en hex. / AX en
; decimal / fin de línea, al final de pt_buf. Conservan todo
pt_c:
        push bx
        mov bx, [pt_n]
        cmp bx, PT_MAX - 1
        jae .x
        mov [pt_buf+bx], al
        inc word [pt_n]
.x:
        pop bx
        ret
pt_s:
        push ax
        push si
.l:
        lodsb
        test al, al
        jz .x
        call pt_c
        jmp .l
.x:
        pop si
        pop ax
        ret
pt_h8:
        push eax
        shr eax, 16
        call pt_h4
        pop eax
pt_h4:
        push cx
        push ax
        mov cx, 4
.l:
        rol ax, 4
        push ax
        and al, 0x0F
        add al, '0'
        cmp al, '9'
        jbe .d
        add al, 7
.d:
        call pt_c
        pop ax
        loop .l
        pop ax
        pop cx
        ret
pt_d:
        pusha
        xor cx, cx
        mov bx, 10
.l:
        xor dx, dx
        div bx
        push dx
        inc cx
        test ax, ax
        jnz .l
.e:
        pop ax
        add al, '0'
        call pt_c
        loop .e
        popa
        ret
pt_nl:
        push ax
        mov al, 13
        call pt_c
        mov al, 10
        call pt_c
        pop ax
        ret

; (interna) «VBE x.y, nnn KB, OEM: ...» y la Cirrus, si la hay
pt_vbe:
        pusha
        push fs
        mov si, pt_t_vbe
        call pt_s
        mov ax, [vbe_ver]
        movzx ax, ah
        call pt_d
        mov al, '.'
        call pt_c
        mov al, [vbe_ver]
        xor ah, ah
        call pt_d
        mov si, pt_t_mem
        call pt_s
        mov ax, [vbe_info+0x12]
        shl ax, 6
        call pt_d
        mov si, pt_t_oem
        call pt_s
        lfs bx, [vbe_info+6]
        mov cx, 48
.o:
        mov al, [fs:bx]
        inc bx
        cmp al, ' '
        jb .of
        cmp al, '~'
        ja .of
        call pt_c
        loop .o
.of:
        call pt_nl
        mov si, pt_t_nocl
        cmp dword [cl_bar], 0
        je .clx
        mov si, pt_t_cl
        call pt_s
        mov ax, [cl_id]
        call pt_h4
        mov si, pt_t_en
        call pt_s
        mov ax, [cl_bdf]
        call pt_h4
        mov si, pt_t_bar
        call pt_s
        mov eax, [cl_bar]
        call pt_h8
        mov si, pt_t_orden
        call pt_s
        mov ax, [cl_orden]
        call pt_h4
        mov si, pt_t_cierra
.clx:
        call pt_s
        mov si, pt_t_modos
        call pt_s
        pop fs
        popa
        ret

; (interna) el modo CX que acaba de mirar vid_info_modo (CF=1: no vale) y
; AL=sus bits. Conserva todo, también CF
pt_modo:
        pushf
        pusha
        sbb di, di                  ; DI=-1 si no vale
        cmp word [pt_n], PT_LISTA   ; (que quepa lo de después)
        jae .fin
        mov dx, ax
        mov al, ' '
        call pt_c
        call pt_c
        mov ax, cx
        call pt_h4
        test di, di
        jnz .no
        mov al, ' '
        call pt_c
        mov ax, [modo_info+0x12]
        call pt_d
        mov al, 'x'
        call pt_c
        mov ax, [modo_info+0x14]
        call pt_d
        mov al, 'x'
        call pt_c
        movzx ax, dl
        call pt_d
        mov al, ' '
        call pt_c
        movzx bx, byte [vim_camino] ; (aquí, el nombre corto)
        shl bx, 1
        mov si, [pt_cortos+bx]
        call pt_s
        jmp .x
.no:
        mov si, pt_t_novale
        call pt_s
.x:
        call pt_nl
.fin:
        popa
        popf
        ret

; (interna) el nombre del camino de vim_camino (y, por ventanas, la ventana)
pt_camino:
        pusha
        movzx bx, byte [vim_camino]
        shl bx, 1
        mov si, [pt_caminos+bx]
        call pt_s
        cmp byte [vim_camino], VC_LINEAL
        je .x
        cmp byte [ban_ok], 0
        je .x
        mov si, pt_t_ven
        call pt_s
        mov eax, [ban_tam]
        shr eax, 10
        call pt_d
        mov si, pt_t_gran
        call pt_s
        mov eax, [ban_gran]
        shr eax, 10
        call pt_d
        mov si, pt_t_kb
        call pt_s
.x:
        popa
        ret

; (interna) el EDID
pt_edid:
        pusha
        mov si, pt_t_edid
        call pt_s
        mov ax, [edid_an]
        test ax, ax
        jz .no
        call pt_d
        mov al, 'x'
        call pt_c
        mov ax, [edid_al]
        call pt_d
        call pt_nl
        jmp .x
.no:
        mov si, pt_t_noedid
        call pt_s
.x:
        popa
        ret

; (interna) el modo elegido y su camino. pt_si=1 si no es el marco lineal de
; VBE o si hay una Cirrus
pt_elegido:
        pusha
        mov si, pt_t_eleg
        call pt_s
        mov ax, [vid_modo]
        call pt_h4
        mov al, ' '
        call pt_c
        mov ax, [vid_ancho]
        call pt_d
        mov al, 'x'
        call pt_c
        movzx ax, byte [vid_bits]
        push ax
        mov ax, [vid_alto]
        call pt_d
        mov al, 'x'
        call pt_c
        pop ax
        call pt_d
        mov si, pt_t_por
        call pt_s
        call pt_camino
        call pt_nl
        cmp byte [vid_camino], VC_LINEAL
        jne .si
        cmp dword [cl_bar], 0
        je .x
.si:
        mov byte [pt_si], 1
.x:
        popa
        ret

pt_caminos  dw pt_t_lineal, pt_t_cirrus, pt_t_banca
pt_cortos   dw pt_c_lineal, pt_c_cirrus, pt_c_banca
pt_c_lineal db "lineal", 0
pt_c_cirrus db "Cirrus", 0
pt_c_banca  db "ventana", 0
pt_t_cab    db "Hispa Ventanas: registro de la pantalla (PANTALLA.TXT)", 13, 10, 0
pt_t_vbe    db "VESA VBE ", 0
pt_t_mem    db ", memoria ", 0
pt_t_oem    db " KB, OEM: ", 0
pt_t_nocl   db "Sin Cirrus Logic por PCI", 13, 10, 0
pt_t_cl     db "Cirrus Logic por PCI: 1013:", 0
pt_t_en     db " en bus/disp. ", 0
pt_t_bar    db ", apertura lineal (BAR) ", 0
pt_t_orden  db ", orden ", 0
pt_t_cierra db 13, 10, 0
pt_t_modos  db "Modos (numero, ancho x alto x bits, camino: lineal de VBE, Cirrus nativo o por ventana):", 13, 10, 0
pt_t_novale db " (no vale)", 0
pt_t_lineal db "marco lineal de VBE", 0
pt_t_cirrus db "Cirrus nativo (apertura lineal del chip)", 0
pt_t_banca  db "por ventanas", 0
pt_t_ven    db ", ventana de ", 0
pt_t_gran   db " KB, granularidad ", 0
pt_t_kb     db " KB", 0
pt_t_edid   db "EDID: ", 0
pt_t_noedid db "no (la automatica: 800x600 si esta)", 13, 10, 0
pt_t_eleg   db "Elegido: modo ", 0
pt_t_por    db ", camino: ", 0
pt_t_sinvbe db "Sin VESA: VGA de 640x480 y 16 colores", 13, 10, 0
pt_t_ninguno db "Ningun modo de VESA vale: VGA de 640x480 y 16 colores", 13, 10, 0
