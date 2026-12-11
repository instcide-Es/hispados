; =============================================================================
;  Hispa-DOS - PCMCIA: el controlador «PCIC» (Intel 82365SL y compatibles:
;  Cirrus Logic CL-PD6710/672x/6729, Vadem, Ricoh...), la tarjeta (encender,
;  reiniciar, leer su CIS, configurarla) y las tarjetas de disco PC Card ATA
;  (las CompactFlash con su adaptador) por E/S programada.
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Lo usan HSPPCM.SYS (drivers/hsppcm.asm, el controlador de CONFIG.SYS) y
;  PCMBOOT.SYS (boot/pcmboot.asm, el arranque desde la tarjeta). Escrito con
;  la documentación pública del 82365SL (registros «ExCA»), la de Cirrus Logic
;  de la familia PD67xx, el estándar PC Card (CIS: tuplas) y la norma ATA;
;  para comprobar los detalles, el i82365.c de Linux (GPL-2.0), solo leído.
;  docs/PCMCIA.md lo explica todo.
;
;  Todo va por CS: (el módulo que lo incluye puede tener otro DS). La ranura
;  con la que se trabaja la señala CS:BP (una estructura R_*). Quien lo
;  incluye define: info (I_*), ranuras (MAXRAN × R_TAM), sbuf (512 octetos),
;  log_buf/LOG_TAM y eco (0 nada, 1 por el DOS, 2 por la BIOS).
; =============================================================================

%include "pcic_def.inc"

; -----------------------------------------------------------------------------
;  Acceso a los registros de la ranura CS:BP
; -----------------------------------------------------------------------------
; AL = registro -> AL = valor
pc_rd:
        push dx
        pushf
        cli
        add al, [cs:bp+R_OFF]
        mov dx, [cs:bp+R_PUERTO]
        out dx, al
        inc dx
        in al, dx
        popf
        pop dx
        ret

; AL = registro, AH = valor
pc_wr:
        push dx
        push ax
        pushf
        cli
        add al, [cs:bp+R_OFF]
        mov dx, [cs:bp+R_PUERTO]
        out dx, al
        inc dx
        mov al, ah
        out dx, al
        popf
        pop ax
        pop dx
        ret

; -----------------------------------------------------------------------------
;  Esperas. AX = milisegundos. INT 15h AH=86h (la de la BIOS, en
;  microsegundos); si la BIOS no la tiene, por el reloj (0:46Ch, 55 ms).
; -----------------------------------------------------------------------------
espera_ms:
        pushad
        push es
        movzx eax, ax
        mov ebx, eax
        imul eax, eax, 1000
        mov dx, ax
        shr eax, 16
        mov cx, ax
        mov ah, 0x86
        stc
        int 0x15
        jnc .r
        ; por el reloj de la BIOS: los tics que tocan y uno más (el primero
        ; puede llegar enseguida); por si el reloj no anda, un tope de
        ; vueltas (unos 2 µs cada lectura del puerto 61h)
        sti
        mov eax, ebx
        xor edx, edx
        mov ecx, 55
        div ecx
        add ax, 2
        mov si, ax
        xor ax, ax
        mov es, ax
        mov di, [es:0x46C]
        imul ecx, ebx, 600
        inc ecx
.t:
        in al, 0x61
        mov ax, [es:0x46C]
        sub ax, di
        cmp ax, si
        jae .r
        dec ecx
        jnz .t
.r:
        pop es
        popad
        ret

; -----------------------------------------------------------------------------
;  El registro (texto, para el informe; con eco en pantalla si se pide)
; -----------------------------------------------------------------------------
; AL = carácter
log_c:
        push bx
        push ax
        mov bx, [cs:info+I_LOGN]
        cmp bx, LOG_TAM - 1
        jae .eco
        mov [cs:log_buf+bx], al
        inc word [cs:info+I_LOGN]
.eco:
        cmp byte [cs:eco], 1
        jb .r
        ja .bios
        push dx
        mov dl, al
        mov ah, 2
        int 0x21
        pop dx
        jmp .r
.bios:
        push bx
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        pop bx
.r:
        pop ax
        pop bx
        ret

; CS:SI = texto ASCIIZ
log_s:
        push ax
        push si
.l:
        mov al, [cs:si]
        test al, al
        jz .d
        call log_c
        inc si
        jmp .l
.d:
        pop si
        pop ax
        ret

log_nl:
        push ax
        mov al, 13
        call log_c
        mov al, 10
        call log_c
        pop ax
        ret

; AL -> dos cifras hexadecimales
log_h2:
        push ax
        shr al, 4
        call .c
        pop ax
        push ax
        and al, 15
        call .c
        pop ax
        ret
.c:
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:
        jmp log_c

; AX -> cuatro cifras hexadecimales
log_h4:
        xchg al, ah
        call log_h2
        xchg al, ah
        jmp log_h2

; EAX -> decimal
log_d:
        pushad
        mov ebx, 10
        xor cx, cx
.l:
        xor edx, edx
        div ebx
        push dx
        inc cx
        test eax, eax
        jnz .l
.p:
        pop ax
        add al, '0'
        call log_c
        loop .p
        popad
        ret

; «Ranura N: » al principio de la línea
log_ranura:
        push ax
        push si
        mov si, t_ranura
        call log_s
        mov al, [cs:bp+R_NUM]
        add al, '1'
        call log_c
        mov al, ':'
        call log_c
        mov al, ' '
        call log_c
        pop si
        pop ax
        ret

; -----------------------------------------------------------------------------
;  Buscar el controlador: el índice 3E0h (y, si ahí no hay nada, 3E2h), con
;  cuatro ranuras posibles en cada uno (00h, 40h, 80h y C0h: dos chips). Las
;  que contestan con una identificación del 82365 (82h-8Fh) van a «ranuras»
;  (MAXRAN como mucho). -> CF si no hay ninguna.
; -----------------------------------------------------------------------------
pc_busca:
        push ax
        push bx
        push bp
        mov byte [cs:info+I_NRAN], 0
        ; los puentes CardBus del PCI: quedan con sus ExCA en 3E0h (o 3E2h)
        ; y se encuentran aquí como un 82365 más (lib/pcic_cb.inc)
        call cb_busca
        mov word [cs:pb_puerto], 0x3E0
.puerto:
        xor bl, bl
.off:
        movzx ax, byte [cs:info+I_NRAN]
        cmp al, MAXRAN
        jae .fin
        imul bp, ax, R_TAM
        add bp, ranuras
        mov [cs:bp+R_OFF], bl
        mov ax, [cs:pb_puerto]
        mov [cs:bp+R_PUERTO], ax
        mov al, PC_IDENT
        call pc_rd
        mov ah, al
        and ah, 0xF0
        cmp ah, 0x80
        jne .no
        mov ah, al
        and ah, 0x0F
        cmp ah, 2
        jb .no
        cmp byte [cs:info+I_NRAN], 0
        jne .otra
        ; la primera: el chip
        mov [cs:info+I_IDENT], al
        mov ax, [cs:pb_puerto]
        mov [cs:info+I_PUERTO], ax
        call pc_cirrus
        jmp .vale
.otra:
        ; la segunda: ¿de verdad otra, o la misma repetida (un chip que no
        ; mira el bit 6 del índice)? Se escribe en el inicio de la ventana
        ; de E/S 1 de las dos y se mira si se pisan.
        call pc_espejo
        jc .no
        ; Cirrus de una sola ranura (PD6710): no hay segunda en 40h
        cmp byte [cs:info+I_TIPO], 1
        jne .vale
        cmp bl, 0x40
        je .no
.vale:
        mov al, [cs:info+I_NRAN]
        mov [cs:bp+R_NUM], al
        mov byte [cs:bp+R_ESTADO], RE_VACIA
        mov byte [cs:bp+R_FUNC], 0xFF
        call cb_asocia
        inc byte [cs:info+I_NRAN]
.no:
        add bl, 0x40
        jnz .off
        cmp byte [cs:info+I_NRAN], 0
        jne .fin
        cmp word [cs:pb_puerto], 0x3E2
        je .fin
        test byte [cs:info+I_OPC], IO_SIN3E2
        jnz .fin
        mov word [cs:pb_puerto], 0x3E2
        jmp .puerto
.fin:
        cmp byte [cs:info+I_NRAN], 1    ; CF si ninguna
        pop bp
        pop bx
        pop ax
        ret

; CS:BP = ranura nueva (la segunda) -> CF si es la primera repetida
pc_espejo:
        push ax
        push bx
        ; (11/12/2026) lo que había, se deja como estaba: si se ha arrancado
        ; de la tarjeta por la BIOS, sus ventanas son las del disco del sistema
        mov al, PC_IO1
        call pc_rd
        mov bl, al                  ; la nueva
        push bp
        mov bp, ranuras
        mov al, PC_IO1
        call pc_rd
        mov bh, al                  ; la primera
        pop bp
        mov ax, PC_IO1 | (0xA5 << 8)
        call pc_wr                  ; en la nueva, A5h
        push bp
        mov bp, ranuras
        mov ax, PC_IO1 | (0x5A << 8)
        call pc_wr                  ; en la primera, 5Ah
        pop bp
        mov al, PC_IO1
        call pc_rd                  ; la nueva: ¿sigue con A5h?
        push ax
        mov al, PC_IO1
        mov ah, bl
        call pc_wr
        push bp
        mov bp, ranuras
        mov ah, bh
        call pc_wr
        pop bp
        pop ax
        pop bx
        cmp al, 0xA5
        je .ok
        stc
        jmp .r
.ok:
        clc
.r:
        pop ax
        ret

; ¿Cirrus Logic? Su registro 1Fh: escrito con 0, los bits 7 y 6 se leen a 1
; y en la lectura siguiente a 0 (cambian en cada lectura). -> I_TIPO, I_CHIP
pc_cirrus:
        push ax
        mov byte [cs:info+I_TIPO], 0
        mov byte [cs:info+I_CHIP], 0
        mov ax, PC_CHIP
        call pc_wr
        call pc_rd
        and al, 0xC0
        cmp al, 0xC0
        jne .r
        mov al, PC_CHIP
        call pc_rd
        test al, 0xC0
        jnz .r
        mov [cs:info+I_CHIP], al
        mov byte [cs:info+I_TIPO], 1
        test al, 0x20               ; dos ranuras: PD672x
        jz .dormido
        mov byte [cs:info+I_TIPO], 2
.dormido:
        ; si está dormido (modo de ahorro), se despierta
        mov al, PC_MISC2
        call pc_rd
        test al, 0x04
        jz .r
        and al, ~0x04
        mov ah, al
        mov al, PC_MISC2
        call pc_wr
        mov ax, 50
        call espera_ms
.r:
        pop ax
        ret

; el nombre del chip en el registro
pc_log_chip:
        push ax
        push si
        mov si, t_pcic
        call log_s
        mov si, t_i82365
        cmp byte [cs:info+I_TIPO], 1
        jb .n
        mov si, t_pd6710
        je .n
        mov si, t_pd672x
.n:
        push bp
        mov bp, ranuras
        cmp byte [cs:bp+R_CB], 0
        je .isa
        call cb_log_nombre
        pop bp
        jmp .id
.isa:
        pop bp
        call log_s
.id:
        mov si, t_ident
        call log_s
        mov al, [cs:info+I_IDENT]
        call log_h2
        cmp byte [cs:info+I_TIPO], 0
        je .p
        mov si, t_chip
        call log_s
        mov al, [cs:info+I_CHIP]
        call log_h2
.p:
        mov si, t_en
        call log_s
        mov ax, [cs:info+I_PUERTO]
        call log_h4
        mov si, t_h_coma
        call log_s
        movzx eax, byte [cs:info+I_NRAN]
        call log_d
        mov si, t_ranuras
        cmp al, 1
        jne .pl
        mov si, t_ranura1
.pl:
        call log_s
        call log_nl
        pop si
        pop ax
        ret

; -----------------------------------------------------------------------------
;  Estado de la ranura CS:BP -> AL = registro de estado; los cambios se
;  acumulan en R_CSC (el chip los borra al leerlos). ZF=1 si hay tarjeta.
; -----------------------------------------------------------------------------
pc_mira:
        mov al, PC_CSC
        call pc_rd
        or [cs:bp+R_CSC], al
        mov al, PC_STATUS
        call pc_rd
        mov [cs:bp+R_ST], al
        push ax
        and al, ST_DETECT
        cmp al, ST_DETECT
        pop ax
        ret

; apagar la ranura (sin ventanas, sin interrupción, sin corriente)
pc_apaga:
        push ax
        mov ax, PC_ADDRWIN
        call pc_wr
        mov ax, PC_INTCTL
        call pc_wr
        mov ax, PC_CSCINT | (0x08 << 8) ; sin IRQ, con el aviso de metida/sacada
        call pc_wr
        mov ax, PC_POWER
        call pc_wr
        mov byte [cs:bp+R_VCC], 0
        mov byte [cs:bp+R_POT], 0
        cmp byte [cs:bp+R_CB], 0
        je .r
        call cb_vcc                 ; y el registro del zócalo, sin Vcc
.r:
        pop ax
        ret

; -----------------------------------------------------------------------------
;  La ventana de memoria 0, a la memoria de atributos de la tarjeta (un
;  trozo de 4 KB en el segmento [I_MEMSEG]). AX = página de la tarjeta (en
;  unidades de 4 KB). 8 bits, con todas las esperas (la memoria de atributos
;  es lenta).
; -----------------------------------------------------------------------------
pc_mem_on:
        push ax
        push bx
        push cx
        mov bx, [cs:info+I_MEMSEG]
        shr bx, 8                   ; página del equipo (A12-A23)
        mov cx, ax
        sub cx, bx                  ; desplazamiento: tarjeta - equipo
        and cx, 0x3FFF
        mov al, PC_MEM0
        mov ah, bl
        call pc_wr                  ; inicio, bajo
        inc al
        mov ah, bh
        and ah, 0x0F                ; 8 bits
        call pc_wr
        inc al
        mov ah, bl
        call pc_wr                  ; final, bajo (la misma página)
        inc al
        mov ah, bh
        and ah, 0x0F
        or ah, 0xC0                 ; tres esperas
        call pc_wr
        inc al
        mov ah, cl
        call pc_wr                  ; desplazamiento
        inc al
        mov ah, ch
        and ah, 0x3F
        or ah, 0x40                 ; REG: memoria de atributos
        call pc_wr
        mov al, PC_ADDRWIN
        call pc_rd
        or al, 0x01
        mov ah, al
        mov al, PC_ADDRWIN
        call pc_wr
        pop cx
        pop bx
        pop ax
        ret

pc_mem_off:
        push ax
        mov al, PC_ADDRWIN
        call pc_rd
        and al, ~0x1F
        mov ah, al
        mov al, PC_ADDRWIN
        call pc_wr
        pop ax
        ret

; ¿un trozo de 4 KB libre en la memoria superior? ES = segmento -> CF si
; algo contesta (memoria, ROM, otra tarjeta): libre es que todo se lee FFh
pc_hueco_libre:
        push ax
        push cx
        push di
        xor di, di
        mov cx, 2048
.l:
        cmp word [es:di], 0xFFFF
        jne .no
        add di, 2
        loop .l
        clc
        jmp .r
.no:
        stc
.r:
        pop di
        pop cx
        pop ax
        ret

; elige el segmento de la ventana (si no se dio con /M:) -> CF si no hay.
; (Auditoría 05/12/2026, MEDIO de PCMCIA y D3) Una vez elegida, se queda: es
; la nuestra (antes se buscaba otra vez en cada inserción, y con la tarjeta
; fuera se leía FFh y un gestor de memoria cargado luego la tomaba). Se elige
; ya al cargar HSPPCM, y HSPEMM, si se carga después, la deja fuera (INT 2Fh
; DD00h). Y nunca dentro del marco de EMS (sin páginas puestas también se lee
; FFh).
pc_elige_mem:
        push ax
        push si
        push es
        mov ax, [cs:info+I_MEMPED]
        test ax, ax
        jz .busca
        mov [cs:info+I_MEMSEG], ax
        clc
        jmp .r
.busca:
        cmp word [cs:info+I_MEMSEG], 0
        je .busca2
        clc                         ; (ya tenemos una)
        jmp .r
.busca2:
        call pc_marco
        mov [cs:marco_ems], ax
        mov si, mem_cand
.l:
        mov ax, [cs:si]
        test ax, ax
        jz .no
        add si, 2
        cmp word [cs:marco_ems], 0
        je .l2
        cmp ax, [cs:marco_ems]      ; (dentro del marco de EMS, no)
        jb .l2
        push ax
        sub ax, [cs:marco_ems]
        cmp ax, 0x1000
        pop ax
        jb .l
.l2:
        mov es, ax
        call pc_hueco_libre
        jc .l
        mov [cs:info+I_MEMSEG], ax
        clc
        jmp .r
.no:
        stc
.r:
        pop es
        pop si
        pop ax
        ret

; -> AX = el segmento del marco de EMS, o 0 si no hay gestor EMS (su
; vector, mirado en la tabla y no con INT 21h: esto se llama también al
; meter una tarjeta; su cabecera dice «EMMXXXX0»)
pc_marco:
        push bx
        push cx
        push si
        push di
        push ds
        push es
        xor ax, ax
        mov ds, ax
        les di, [0x67 * 4]
        mov ax, es
        test ax, ax
        jz .no
        mov di, 0x0A
        push cs
        pop ds
        mov si, n_emm
        mov cx, 8
        repe cmpsb
        jne .no
        mov ah, 0x41
        int 0x67
        test ah, ah
        jnz .no
        mov ax, bx
        jmp .r
.no:
        xor ax, ax
.r:
        pop es
        pop ds
        pop di
        pop si
        pop cx
        pop bx
        ret
n_emm       db "EMMXXXX0"
marco_ems   dw 0

; ¿16 puertos libres desde DX? (todos se leen FFh) -> CF si no
pc_puertos_libres:
        push ax
        push cx
        push dx
        mov cx, 16
.l:
        in al, dx
        cmp al, 0xFF
        jne .no
        inc dx
        loop .l
        clc
        jmp .r
.no:
        stc
.r:
        pop dx
        pop cx
        pop ax
        ret

; -----------------------------------------------------------------------------
;  Encender la tarjeta de CS:BP, reiniciarla, leer su CIS y, si es un disco
;  ATA, configurarla y preguntarle (IDENTIFY). -> CF si no queda lista
;  (R_ESTADO y R_FALLO dicen por qué); todo queda en el registro.
; -----------------------------------------------------------------------------
pc_prepara:
        pushad
        call log_ranura
        call pc_mira
        je .hay
        mov byte [cs:bp+R_ESTADO], RE_VACIA
        mov si, t_vacia
        call log_s
        call log_nl
        jmp .mal
.hay:
        inc word [cs:bp+R_VECES]
        mov byte [cs:bp+R_FALLO], 0
        mov byte [cs:bp+R_ESTADO], RE_PUESTA
        mov si, t_tarjeta
        call log_s
        ; primero, todo apagado (como la deje quien fuera)
        call pc_apaga
        mov ax, 100
        call espera_ms
        ; un puente CardBus: la tensión la dice la tarjeta (sus patillas VS)
        ; y la da el registro de control del zócalo; una CardBus de 32 bits
        ; no se enciende
        cmp byte [cs:bp+R_CB], 0
        je .isa
        call cb_tarjeta
        jnc .cb16
        mov byte [cs:bp+R_ESTADO], RE_NODISCO
        mov byte [cs:bp+R_FALLO], FA_CARDBUS
        call log_s
        call log_nl
        jmp .mal
.cb16:
        call cb_vcc                 ; -> AH = los bits de Vcc de 02h
        or ah, 0x40
        jmp .pot
.isa:
        ; la tensión: 5 V; 3,3 V solo si se pide (/3V) y el chip es Cirrus
        mov byte [cs:bp+R_VCC], 50
        cmp byte [cs:info+I_TIPO], 0
        je .v5
        mov al, PC_MISC1
        call pc_rd
        mov [cs:bp+R_MISC1], al
        and al, ~0x02
        test byte [cs:info+I_OPC], IO_3V
        jz .vm
        or al, 0x02
        mov byte [cs:bp+R_VCC], 33
.vm:
        mov ah, al
        mov al, PC_MISC1
        call pc_wr
.v5:
        ; corriente (sin salidas), 300 ms para que se asiente; después las
        ; salidas con la tarjeta en reinicio; se suelta y a esperar «lista»
        mov ah, 0x50
.pot:
        mov al, PC_POWER
        call pc_wr
        mov [cs:bp+R_POT], ah
        mov ax, 300
        call espera_ms
        mov ax, PC_INTCTL           ; reinicio (bit 6 a 0), tarjeta de memoria
        call pc_wr
        mov ah, [cs:bp+R_POT]
        or ah, 0x80
        mov al, PC_POWER
        call pc_wr
        mov [cs:bp+R_POT], ah
        mov ax, 20
        call espera_ms
        mov ax, PC_INTCTL | (0x40 << 8)
        call pc_wr
        mov ax, 50
        call espera_ms
        mov si, t_a
        call log_s
        mov al, [cs:bp+R_VCC]
        mov si, t_5v
        cmp al, 50
        je .tv
        mov si, t_33v
.tv:
        call log_s
        mov al, PC_STATUS
        call pc_rd
        mov [cs:bp+R_ST], al
        test al, ST_POWERON
        jnz .encendida
        mov byte [cs:bp+R_FALLO], FA_ENERGIA
        mov si, t_noenc
        jmp .falla
.encendida:
        ; «lista» (READY): hasta 5 s
        mov cx, 250
.rdy:
        mov al, PC_STATUS
        call pc_rd
        mov [cs:bp+R_ST], al
        test al, ST_READY
        jnz .lista
        mov ax, 20
        call espera_ms
        loop .rdy
        mov byte [cs:bp+R_FALLO], FA_READY
        mov si, t_noready
        jmp .falla
.lista:
        mov si, t_estado
        call log_s
        mov al, [cs:bp+R_ST]
        call log_h2
        mov si, t_h_fin
        call log_s
        call log_nl
        ; ---- el CIS ----
        call pc_elige_mem
        jnc .mem
        mov byte [cs:bp+R_FALLO], FA_VENTANA
        mov si, t_nomem
        jmp .falla_r
.mem:
        xor ax, ax
        call pc_mem_on
        push ds
        mov ds, [cs:info+I_MEMSEG]
        xor si, si
        lea di, [bp+R_CIS]
        mov cx, CIS_TAM
.cis:
        mov al, [si]
        mov [cs:di], al
        add si, 2
        inc di
        loop .cis
        pop ds
        call pc_mem_off
        mov word [cs:bp+R_CISN], CIS_TAM
        cmp byte [cs:bp+R_CIS], 0xFF
        jne .hay_cis
        mov byte [cs:bp+R_FALLO], FA_CIS
        mov si, t_nocis
        jmp .falla_r
.hay_cis:
        call pc_cis
        call pc_log_cis
%ifdef PC_RED
        ; una tarjeta de red (FUNCID 06h): la configura lib/pcic_red.inc
        ; (puertos, IRQ, COR) y queda RE_RED para HSPRED; vuelve con CF
        ; (no es un disco), como las de otra clase
        cmp byte [cs:bp+R_FUNC], 6
        jne .nored
        call pc_red
        jnc .mal
        jmp .falla_r                ; SI = el motivo
.nored:
%endif
        cmp byte [cs:bp+R_FUNC], 4
        je .disco
        cmp byte [cs:bp+R_ATA], 1
        je .disco
        mov byte [cs:bp+R_ESTADO], RE_NODISCO
        mov byte [cs:bp+R_FALLO], FA_NODISCO
        call log_ranura
        mov si, t_nodisco
        call log_s
        call log_nl
        call pc_apaga
        jmp .mal
.disco:
        ; ---- el puerto: el pedido (/P:) o el primero libre ----
        mov dx, [cs:info+I_IOPED]
        test dx, dx
        jnz .tengo_io
        mov si, io_cand
.io:
        mov dx, [cs:si]
        test dx, dx
        jz .sin_io
        add si, 2
        call pc_puertos_libres
        jc .io
        jmp .tengo_io
.sin_io:
        mov byte [cs:bp+R_FALLO], FA_PUERTO
        mov si, t_noio
        jmp .falla_r
.tengo_io:
        mov [cs:bp+R_IO], dx
        ; ---- el COR: la configuración elegida (E/S de 16 puertos) ----
        mov ax, [cs:bp+R_CFGB]
        shr ax, 12
        call pc_mem_on
        push ds
        mov ds, [cs:info+I_MEMSEG]
        mov si, [cs:bp+R_CFGB]
        and si, 0x0FFF
        mov al, [cs:bp+R_IDX]
        and al, 0x3F
        mov [cs:bp+R_COR], al
        mov [si], al
        pop ds
        call pc_mem_off
        mov ax, 10
        call espera_ms
        ; ventana de E/S 0: [R_IO, R_IO+15], el ancho lo dice la tarjeta
        ; (IOIS16: 16 bits para el dato, 8 para lo demás)
        mov dx, [cs:bp+R_IO]
        mov al, PC_IO0
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        add dx, 15
        inc al
        mov ah, dl
        call pc_wr
        inc al
        mov ah, dh
        call pc_wr
        mov al, PC_IOCTL
        call pc_rd
        and al, 0xF0
        or al, 0x02
        mov ah, al
        mov al, PC_IOCTL
        call pc_wr
        mov ax, PC_ADDRWIN | (0x40 << 8)
        call pc_wr
        mov ax, PC_INTCTL | (0x60 << 8) ; sin reinicio, tarjeta de E/S, sin IRQ
        call pc_wr
        mov ax, 20
        call espera_ms
        call log_ranura
        mov si, t_conf
        call log_s
        mov al, [cs:bp+R_COR]
        call log_h2
        mov si, t_puerto
        call log_s
        mov ax, [cs:bp+R_IO]
        call log_h4
        mov si, t_cor
        call log_s
        mov ax, [cs:bp+R_CFGB]
        call log_h4
        mov si, t_sinirq
        call log_s
        call log_nl
        ; ---- el disco ----
        mov ax, [cs:bp+R_IO]
        mov [cs:ata_base], ax
        call ata_ident
        jnc .ident
        mov byte [cs:bp+R_FALLO], FA_ATA
        mov si, t_noata
        jmp .falla_r
.ident:
        cmp dword [cs:bp+R_SECT], 0
        jne .lba
        mov byte [cs:bp+R_FALLO], FA_LBA
        mov si, t_nolba
        jmp .falla_r
.lba:
        mov byte [cs:bp+R_ESTADO], RE_LISTA
        mov byte [cs:bp+R_CSC], 0
        call log_ranura
        mov si, t_disco
        call log_s
        lea si, [bp+R_MODELO]
        call log_s
        mov si, t_coma
        call log_s
        mov eax, [cs:bp+R_SECT]
        shr eax, 11
        call log_d
        mov si, t_mb
        call log_s
        mov eax, [cs:bp+R_SECT]
        call log_d
        mov si, t_sect
        call log_s
        call log_nl
        popad
        clc
        ret
.falla_r:
        call log_ranura
.falla:
        call log_s
        call log_nl
        mov byte [cs:bp+R_ESTADO], RE_FALLO
        call pc_apaga
.mal:
        popad
        stc
        ret

; -----------------------------------------------------------------------------
;  El CIS guardado en R_CIS: las tuplas que hacen falta. -> R_FUNC, R_ATA,
;  R_CFGB (dirección del COR), R_IDX (la entrada con E/S de 16 puertos en
;  cualquier sitio: en las tarjetas ATA, la 1).
; -----------------------------------------------------------------------------
pc_cis:
        pushad
        mov byte [cs:bp+R_FUNC], 0xFF
        mov byte [cs:bp+R_ATA], 0
        mov word [cs:bp+R_CFGB], 0x200
        mov byte [cs:bp+R_CFGBH], 0
        mov byte [cs:bp+R_IDX], 0xFF
        mov byte [cs:bp+R_LINEAS], 0
        mov byte [cs:cis_defl], 0
        lea si, [bp+R_CIS]
        lea bx, [bp+R_CIS+CIS_TAM-2]    ; hasta aquí puede empezar una tupla
.t:
        cmp si, bx
        ja .fin
        mov al, [cs:si]
        cmp al, 0xFF                ; fin
        je .fin
        cmp al, 0x00                ; nula
        jne .no0
        inc si
        jmp .t
.no0:
        movzx cx, byte [cs:si+1]
        cmp cl, 0xFF
        je .fin
        lea di, [si+2]              ; los datos
        cmp al, 0x21                ; FUNCID
        jne .no21
        mov al, [cs:di]
        mov [cs:bp+R_FUNC], al
        jmp .sig
.no21:
        cmp al, 0x22                ; FUNCE: 01 01 = interfaz ATA
        jne .no22
        cmp byte [cs:bp+R_FUNC], 6  ; (en una de red, 01 01 es «tecnología:
        je .sig                     ; Ethernet», no ATA)
        cmp word [cs:di], 0x0101
        jne .sig
        mov byte [cs:bp+R_ATA], 1
        jmp .sig
.no22:
        cmp al, 0x1A                ; CONFIG: dónde está el COR
        jne .no1a
        mov al, [cs:di]
        and al, 3                   ; octetos de la dirección - 1
        xor edx, edx
        mov dl, [cs:di+2]
        test al, al
        jz .cfg
        mov dh, [cs:di+3]
        cmp al, 2                   ; 3 octetos o más: el COR por encima de
        jb .cfg                     ; FFFFh (las 3Com, en 10000h)
        mov ah, [cs:di+4]
        mov [cs:bp+R_CFGBH], ah
.cfg:
        mov [cs:bp+R_CFGB], dx
        jmp .sig
.no1a:
        cmp al, 0x1B                ; CFTABLE_ENTRY
        jne .sig
        call pc_cfent
.sig:
        add si, 2
        add si, cx
        jmp .t
.fin:
        ; sin entrada adecuada en un disco: la 1 (E/S contigua, la de todas
        ; las tarjetas ATA)
        cmp byte [cs:bp+R_IDX], 0xFF
        jne .r
        mov byte [cs:bp+R_IDX], 1
.r:
        popad
        ret

; una entrada CFTABLE_ENTRY en CS:DI (CX octetos): si tiene E/S con 4 líneas
; de dirección (16 puertos en cualquier sitio) y aún no hay elegida, esa.
; La entrada «por omisión» (bit 6) deja su campo de E/S a las siguientes.
pc_cfent:
        pushad
        mov dx, di
        add dx, cx                  ; fin de la tupla
        mov bl, [cs:di]             ; el índice (y sus bits)
        inc di
        test bl, 0x80
        jz .noif
        inc di                      ; interfaz
.noif:
        xor bh, bh                  ; E/S: 80h | líneas (0 = sin el campo)
        cmp di, dx
        jae .fin
        mov ah, [cs:di]             ; qué campos siguen
        inc di
        mov cl, ah
        and cl, 3                   ; descripciones de energía
.pw:
        test cl, cl
        jz .tm
        call cis_pw
        dec cl
        jmp .pw
.tm:
        test ah, 0x04               ; tiempos
        jz .io
        mov al, [cs:di]
        inc di
        mov ch, al
        and al, 3
        cmp al, 3
        je .t1
        call cis_ext
.t1:
        mov al, ch
        shr al, 2
        and al, 7
        cmp al, 7
        je .t2
        call cis_ext
.t2:
        mov al, ch
        shr al, 5
        cmp al, 7
        je .io
        call cis_ext
.io:
        test ah, 0x08
        jz .fin
        cmp di, dx
        jae .fin
        mov bh, [cs:di]
        and bh, 0x1F
        or bh, 0x80
.fin:
        test bl, 0x40
        jz .nodef
        mov [cs:cis_defl], bh
.nodef:
        test bh, bh
        jnz .tiene
        mov bh, [cs:cis_defl]       ; heredado de la de por omisión
.tiene:
        mov al, bl
        and al, 0x3F
        jz .r                       ; la 0 es la de memoria
        cmp byte [cs:bp+R_IDX], 0xFF
        jne .r                      ; ya hay una
        and bh, 0x1F
        cmp bh, 4
        jne .r
        mov [cs:bp+R_IDX], al
        mov [cs:bp+R_LINEAS], bh
.r:
        popad
        ret

; una descripción de energía en CS:DI (avanza DI)
cis_pw:
        push ax
        push cx
        mov al, [cs:di]             ; qué parámetros
        inc di
        mov cx, 7
.b:
        shr al, 1
        jnc .n
        call cis_ext
.n:
        loop .b
        pop cx
        pop ax
        ret

; un valor con extensiones (bit 7 = sigue otro octeto) en CS:DI
cis_ext:
        push ax
.l:
        mov al, [cs:di]
        inc di
        test al, 0x80
        jnz .l
        pop ax
        ret

; lo que dice el CIS, en el registro: el fabricante y el producto (VERS_1),
; la función y la configuración
pc_log_cis:
        pushad
        call log_ranura
        mov si, t_cis
        call log_s
        lea si, [bp+R_CIS]
        lea bx, [bp+R_CIS+CIS_TAM-2]
.t:
        cmp si, bx
        ja .fin
        mov al, [cs:si]
        cmp al, 0xFF
        je .fin
        cmp al, 0
        jne .n0
        inc si
        jmp .t
.n0:
        movzx cx, byte [cs:si+1]
        cmp cl, 0xFF
        je .fin
        cmp al, 0x15                ; VERS_1: versión y cadenas
        jne .sig
        lea di, [si+4]
        lea dx, [si+2]
        add dx, cx                  ; fin de la tupla
        mov al, '"'
        call log_c
.c:
        cmp di, dx
        jae .ce
        mov al, [cs:di]
        inc di
        cmp al, 0xFF
        je .ce
        test al, al
        jnz .cp
        cmp di, dx                  ; separador: un espacio si sigue otra
        jae .ce
        cmp byte [cs:di], 0xFF
        je .ce
        cmp byte [cs:di], 0         ; (cadenas vacías al final: nada)
        je .c
        mov al, ' '
        jmp .sal
.cp:
        cmp al, ' '
        jb .c
        cmp al, 0x7E
        ja .c
.sal:
        call log_c
        jmp .c
.ce:
        mov al, '"'
        call log_c
        mov al, ' '
        call log_c
.sig:
        add si, 2
        add si, cx
        jmp .t
.fin:
        mov si, t_func
        call log_s
        mov al, [cs:bp+R_FUNC]
        call log_h2
        mov al, 'h'
        call log_c
        cmp byte [cs:bp+R_ATA], 0
        je .na
        mov si, t_ata
        call log_s
.na:
        call log_nl
        popad
        ret

; -----------------------------------------------------------------------------
;  ATA por E/S programada (sin interrupción: nIEN), en [ata_base]
;  (16 puertos: 0-7 los de siempre, 0Eh el de control)
; -----------------------------------------------------------------------------
; espera a que BSY se vaya (hasta unos 10 s) -> AL = estado; CF si no
; (o si no hay nada: FFh, la tarjeta se ha sacado)
ata_nobsy:
        push ecx
        push dx
        push bx
        push es
        xor bx, bx
        mov es, bx
        mov bx, [es:0x46C]
        mov ecx, 20000000
        mov dx, [cs:ata_base]
        add dx, 7
.l:
        in al, dx
        cmp al, 0xFF
        je .no
        test al, 0x80
        jz .ok
        push ax
        mov ax, [es:0x46C]
        sub ax, bx
        cmp ax, 182
        pop ax
        jae .no
        dec ecx
        jnz .l
.no:
        mov [cs:ata_st], al
        stc
        jmp .r
.ok:
        mov [cs:ata_st], al
        clc
.r:
        pop es
        pop bx
        pop dx
        pop ecx
        ret

; espera DRQ tras BSY -> CF si error (ERR o DF) o no llega
ata_drq:
        call ata_nobsy
        jc .r
        test al, 0x21               ; ERR, DF
        jnz .e
        test al, 0x08
        jnz .r                      ; (CF=0)
.e:
        stc
.r:
        ret

; IDENTIFY DEVICE -> sbuf, R_SECT, R_MODELO, R_SERIE, R_FW; CF si no contesta
ata_ident:
        pushad
        push es
        mov dx, [cs:ata_base]
        add dx, 0x0E
        mov al, 0x02                ; nIEN: sin interrupción
        out dx, al
        sub dx, 0x0E - 6
        mov al, 0xA0
        out dx, al
        call ata_nobsy
        jc .mal
        mov dx, [cs:ata_base]
        add dx, 7
        mov al, 0xEC
        out dx, al
        call ata_drq
        jc .mal
        push cs
        pop es
        mov di, sbuf
        mov dx, [cs:ata_base]
        mov cx, 256
        cld
        rep insw
        call ata_nobsy
        ; sectores (LBA): palabras 60-61, si la 49 dice que hay LBA
        xor eax, eax
        test byte [cs:sbuf+99], 0x02
        jz .s
        mov eax, [cs:sbuf+120]
.s:
        mov [cs:bp+R_SECT], eax
        mov si, sbuf+54             ; modelo: palabras 27-46
        lea di, [bp+R_MODELO]
        mov cx, 20
        call ata_cadena
        mov si, sbuf+20             ; serie: 10-19
        lea di, [bp+R_SERIE]
        mov cx, 10
        call ata_cadena
        mov si, sbuf+46             ; versión: 23-26
        lea di, [bp+R_FW]
        mov cx, 4
        call ata_cadena
        pop es
        popad
        clc
        ret
.mal:
        mov al, [cs:ata_st]
        mov [cs:bp+R_ATAST], al
        pop es
        popad
        stc
        ret

; CX palabras de CS:SI (octetos cambiados) -> CS:DI, sin espacios al final,
; terminada en 0 (ocupa 2*CX octetos: el último se pisa con el 0)
ata_cadena:
        push ax
        push bx
        push di
        mov bx, di
.l:
        mov ax, [cs:si]
        xchg al, ah
        mov [cs:di], ax
        add si, 2
        add di, 2
        loop .l
        mov byte [cs:di-1], 0
        mov di, bx
.v:
        mov al, [cs:di]
        test al, al
        jz .t
        cmp al, ' '
        jb .q
        cmp al, 0x7E
        jbe .n
.q:
        mov byte [cs:di], '?'
.n:
        inc di
        jmp .v
.t:
        cmp di, bx
        je .r
        cmp byte [cs:di-1], ' '
        jne .r
        dec di
        mov byte [cs:di], 0
        jmp .t
.r:
        pop di
        pop bx
        pop ax
        ret

; leer (ata_dir = 0) o escribir (1) CX sectores desde EBX (LBA) en ES:DI
; -> CF si falla; CX = los que faltan
ata_rw:
        push eax
        push edx
        push si
        push es
        push di
        cld
.trozo:
        test cx, cx
        jz .ok
        mov ax, cx
        cmp ax, 128
        jbe .n
        mov ax, 128
.n:
        mov [cs:ata_n], ax
        call ata_nobsy
        jc .mal
        mov dx, [cs:ata_base]
        add dx, 2
        mov al, [cs:ata_n]
        out dx, al                  ; cuenta (128 como mucho)
        inc dx
        mov al, bl
        out dx, al                  ; LBA 0-7
        inc dx
        mov al, bh
        out dx, al                  ; 8-15
        inc dx
        mov eax, ebx
        shr eax, 16
        out dx, al                  ; 16-23
        inc dx
        mov al, ah
        and al, 0x0F
        or al, 0xE0                 ; LBA, maestro
        out dx, al
        inc dx
        mov al, 0x20                ; READ SECTORS
        cmp byte [cs:ata_dir], 0
        je .cmd
        mov al, 0x30                ; WRITE SECTORS
.cmd:
        out dx, al
        mov si, [cs:ata_n]
.sec:
        call ata_drq
        jc .mal
        ; puntero normalizado: un sector no puede dar la vuelta al segmento
        mov ax, di
        shr ax, 4
        mov dx, es
        add dx, ax
        mov es, dx
        and di, 15
        mov dx, [cs:ata_base]
        push cx
        mov cx, 256
        cmp byte [cs:ata_dir], 0
        jne .w
        rep insw
        pop cx
        jmp .sd
.w:
        push ds
        push si
        mov si, es
        mov ds, si
        mov si, di
        rep outsw
        mov di, si
        pop si
        pop ds
        pop cx
.sd:
        dec si
        jnz .sec
        ; el trozo, hecho: tras escribir, esperar a que lo guarde
        call ata_nobsy
        jc .mal
        test al, 0x21
        jnz .mal
        movzx eax, word [cs:ata_n]
        add ebx, eax
        sub cx, ax
        jmp .trozo
.ok:
        clc
        jmp .r
.mal:
        ; los sectores de este trozo que no se han hecho siguen en CX
        mov dx, [cs:ata_base]
        inc dx
        in al, dx
        mov [cs:ata_er], al
        stc
.r:
        pop di
        pop es
        pop si
        pop edx
        pop eax
        ret

; vaciar la caché de la tarjeta (FLUSH CACHE) y pararla (STANDBY IMMEDIATE),
; para sacarla sin perder nada. -> CF si no contesta
ata_vacia:
        push ax
        push dx
        call ata_nobsy
        jc .r
        mov dx, [cs:ata_base]
        add dx, 6
        mov al, 0xE0
        out dx, al
        inc dx
        mov al, 0xE7                ; FLUSH CACHE
        out dx, al
        call ata_nobsy
        jc .r
        mov dx, [cs:ata_base]
        add dx, 7
        mov al, 0xE0                ; STANDBY IMMEDIATE
        out dx, al
        call ata_nobsy
.r:
        pop dx
        pop ax
        ret

; -----------------------------------------------------------------------------
;  La partición de la tarjeta preparada (CS:BP): el sector 0 en sbuf, ¿FAT
;  directamente o tabla de particiones (la primera FAT)? -> R_PART, y sbuf
;  con el sector de arranque de la partición. CF si no hay FAT.
; -----------------------------------------------------------------------------
pc_particion:
        pushad
        push es
        mov dword [cs:bp+R_PART], 0
        xor ebx, ebx
        call pc_lee_sbuf
        jc .leer
        cmp word [cs:sbuf+510], 0xAA55
        jne .nofat
        cmp word [cs:sbuf+0x0B], 512
        jne .mbr
        cmp byte [cs:sbuf+0x26], 0x29       ; BPB extendido: sin particiones
        je .bpb
        cmp byte [cs:sbuf+0x15], 0xF0
        jae .bpb
.mbr:
        mov si, sbuf+0x1BE
        mov cx, 4
.pe:
        mov al, [cs:si+4]
        cmp al, 0x01
        je .gotp
        cmp al, 0x04
        je .gotp
        cmp al, 0x06
        je .gotp
        cmp al, 0x0E
        je .gotp
        cmp al, 0x0B
        je .gotp
        cmp al, 0x0C
        je .gotp
        add si, 16
        loop .pe
        jmp .nofat
.gotp:
        mov ebx, [cs:si+8]
        mov [cs:bp+R_PART], ebx
        call pc_lee_sbuf
        jc .leer
        cmp word [cs:sbuf+0x0B], 512
        jne .nofat
.bpb:
        ; ¿de verdad FAT? (como HSPUSB: un NTFS lleva también 512 en +0Bh)
        cmp byte [cs:sbuf+0x0D], 0
        je .nofat
        cmp word [cs:sbuf+0x0E], 0
        je .nofat
        cmp byte [cs:sbuf+0x10], 0
        je .nofat
        cmp word [cs:sbuf+0x16], 0
        jne .f16
        cmp word [cs:sbuf+0x11], 0          ; FAT32: sin raíz fija
        jne .nofat
        cmp dword [cs:sbuf+0x24], 0
        je .nofat
        cmp word [cs:sbuf+0x2A], 0
        jne .nofat
        jmp .si
.f16:
        cmp word [cs:sbuf+0x11], 0
        je .nofat
.si:
        pop es
        popad
        clc
        ret
.leer:
        mov byte [cs:bp+R_FALLO], FA_LEER
        jmp .mal
.nofat:
        mov byte [cs:bp+R_FALLO], FA_FAT
.mal:
        pop es
        popad
        stc
        ret

; EBX = sector -> sbuf; CF si falla
pc_lee_sbuf:
        push cx
        push di
        push es
        push cs
        pop es
        mov di, sbuf
        mov cx, 1
        mov byte [cs:ata_dir], 0
        call ata_rw
        pop es
        pop di
        pop cx
        ret

%include "pcic_cb.inc"

; ---- datos ----
pb_puerto   dw 0
ata_base    dw 0
ata_st      db 0
ata_er      db 0
ata_dir     db 0
ata_n       dw 0
cis_defl    db 0
; dónde buscar la ventana de memoria (4 KB) y los 16 puertos de la tarjeta
mem_cand    dw 0xD000, 0xD800, 0xDC00, 0xCC00, 0xC800, 0xE000, 0xE800, 0
io_cand     dw 0x100, 0x120, 0x140, 0x180, 0x1A0, 0x1C0, 0x300, 0x320, 0x340, 0

t_ranura    db "Ranura ", 0
t_pcic      db "PCMCIA: ", 0
t_i82365    db "controlador 82365 (o compatible)", 0
t_pd6710    db "Cirrus Logic CL-PD6710", 0
t_pd672x    db "Cirrus Logic CL-PD672x", 0
t_ident     db " (id. ", 0
t_chip      db "h, chip ", 0
t_en        db "h) en ", 0
t_h_coma    db "h, ", 0
t_ranuras   db " ranuras.", 0
t_ranura1   db " ranura.", 0
t_vacia     db "vacía.", 0
t_tarjeta   db "tarjeta metida; ", 0
t_a         db "encendida a ", 0
t_5v        db "5 V", 0
t_33v       db "3,3 V", 0
t_estado    db ", lista (estado ", 0
t_noenc     db " ... no se enciende (el controlador no da corriente).", 0
t_noready   db " ... no dice «lista» en 5 segundos.", 0
t_nomem     db "no hay hueco libre en la memoria superior para leer el CIS (pruebe /M:D000).", 0
t_nocis     db "la tarjeta no tiene CIS (la memoria de atributos se lee vacía).", 0
t_cis       db "CIS: ", 0
t_func      db "función ", 0
t_ata       db ", disco ATA", 0
t_nodisco   db "no es una tarjeta de disco: no se usa (se apaga).", 0
t_noio      db "no hay 16 puertos libres para la tarjeta (pruebe /P:100).", 0
t_conf      db "configuración ", 0
t_puerto    db "h, puertos ", 0
t_cor       db "h (COR en ", 0
t_sinirq    db "h), sin IRQ (por sondeo).", 0
t_noata     db "el disco de la tarjeta no contesta.", 0
t_nolba     db "el disco no admite direcciones LBA.", 0
t_disco     db "disco ", 0
t_coma      db ", ", 0
t_h_fin     db "h).", 0
t_mb        db " MB (", 0
t_sect      db " sectores).", 0
