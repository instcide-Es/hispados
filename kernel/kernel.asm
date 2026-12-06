; =============================================================================
;  Hispa-DOS kernel (KERNEL.SYS)
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
;
;  Núcleo compatible con la API de MS-DOS 6.22 escrito desde cero a partir de
;  documentación pública (Ralf Brown's Interrupt List, especificación FAT,
;  formato MZ). No contiene código de Microsoft.
;
;  Carga: 0070:0000. Entrada: DL = unidad, DS:SI = sector de arranque (BPB).
; =============================================================================
        cpu 386
        bits 16
        org 0
%include "version.inc"          ; VER_STR: la versión del sistema (un solo sitio)

KSEG            equ 0x0070
HISPA_MAJOR      equ 0
HISPA_MINOR      equ 1
DOS_MAJOR       equ 6
DOS_MINOR       equ 22

; --- marco de registros del llamante en INT 21h (SS:BP) ---
%define F_AX bp+0
%define F_AL bp+0
%define F_AH bp+1
%define F_BX bp+2
%define F_BL bp+2
%define F_BH bp+3
%define F_CX bp+4
%define F_CL bp+4
%define F_CH bp+5
%define F_DX bp+6
%define F_DL bp+6
%define F_DH bp+7
%define F_SI bp+8
%define F_DI bp+10
%define F_BP bp+12
%define F_DS bp+14
%define F_ES bp+16
%define F_IP bp+18
%define F_CS bp+20
%define F_FL bp+22
; (solo en la copia del marco en la pila del núcleo)
%define F_USP bp+24                 ; pila del llamante (su marco)
%define F_USS bp+26
%define F_OWN bp+28                 ; marca «en uso» de la pila tomada o 0
KS_DISK         equ 0
KS_IO           equ 2
KS_AUX          equ 4
KS_DISK_LEN     equ 1024
KS_IO_LEN       equ 768
KS_AUX_LEN      equ 512

; salir de INT 21h: soltar la pila del núcleo, devolver el marco a la pila
; del llamante y volver a ella (quedan por sacar los registros). BP = marco.
%macro K_LEAVE 0
        ; las mitades altas de los registros de 32 bits, como llegaron (las
        ; guarda la entrada de INT 21h justo debajo del marco). MS-DOS no las
        ; toca nunca; este núcleo y sus drivers sí usan EAX, ECX... y los
        ; extensores de DOS de 32 bits (DOS/4GW) cuentan con que vuelvan
        ; intactas: DOOM lanzado desde el CD se quedaba colgado al cargar.
        mov eax, [bp-4]
        mov ebx, [bp-8]
        mov ecx, [bp-12]
        mov edx, [bp-16]
        mov esi, [bp-20]
        mov edi, [bp-24]
        push word [bp-26]
        push bp
        pop ebp                     ; (BP sigue siendo el marco)
        cli
        dec byte [indos]
        mov bx, [F_OWN]
        test bx, bx
        jz %%n
        mov byte [bx], 0
%%n:
        les di, [F_USP]
        mov si, bp
        mov cx, 12
        rep ss movsw
        sub di, 24
        mov ax, es
        mov ss, ax
        mov sp, di
%endmacro

; --- tabla de ficheros del sistema (SFT), formato de DOS 4+ ---
; (Windows la recorre desde la lista de listas y la modifica directamente)
SFT_REF         equ 0x00            ; handles que la usan (palabra)
SFT_MODE        equ 0x02            ; modo de apertura (palabra)
SFT_ATTR        equ 0x04
SFT_DEVI        equ 0x05            ; información de dispositivo (palabra)
SFT_DPTR        equ 0x07            ; DPB (ficheros) o driver (dispositivos)
SFT_CLUS        equ 0x0B            ; primer cluster
SFT_TIME        equ 0x0D
SFT_DATE        equ 0x0F
SFT_SIZE        equ 0x11            ; (dispositivos: también el driver)
SFT_POS         equ 0x15
SFT_CIX         equ 0x19            ; cluster relativo en caché (24 bits con SFT_CIXH)
SFT_DSEC        equ 0x1B            ; sector de su entrada de directorio (dword,
                                    ; como en DOS; ISO: carpeta e índice)
SFT_DIDX        equ 0x1F            ; número de la entrada dentro del sector
SFT_NAME        equ 0x20            ; nombre en formato FCB (11)
SFT_TYPE        equ 0x2B            ; propio (zona de SHARE): tipo
SFT_DRV         equ 0x2C            ; propio: unidad
SFT_FLAGS       equ 0x2D            ; propio
SFT_CLUSH       equ 0x2E            ; propio: parte alta del primer clúster (FAT32;
                                    ; ISO 9660: del sector inicial)
SFT_CIXH        equ 0x30            ; propio: octeto alto del clúster relativo
SFT_CCLH        equ 0x33            ; propio: parte alta del clúster en caché
SFT_PSP         equ 0x31            ; PSP propietario
SFT_CCL         equ 0x35            ; cluster absoluto en caché
SFT_VSER        equ 0x37            ; propio: huella del disco al abrir (dword)
E_EXISTS        equ 80
E_CURDIR        equ 16
E_NOTSAME       equ 17
SFT_LEN         equ 0x3B
SFT_N1          equ 5           ; entradas del primer bloque de la SFT
; La SFT va en dos bloques, como en MS-DOS (5 entradas y el resto): los VxD
; de Windows 3.11 recorren la cadena dando por hecho que hay al menos dos y
; que ninguno esta vacio. La cabecera del segundo (6 octetos) queda entre la
; entrada 4 y la 5: tras multiplicar el indice por SFT_LEN hay que saltarla.
%macro SFT_GAP 1
        cmp %1, SFT_N1*SFT_LEN
        jb %%s
        add %1, 6
%%s:
%endmacro
NSFT            equ 40

T_FREE          equ 0
T_CON           equ 1
T_FILE          equ 2
T_NUL           equ 3
T_DEV           equ 4

; --- errores DOS ---
E_FUNC          equ 1
E_NOFILE        equ 2
E_NOPATH        equ 3
E_NOHANDLES     equ 4
E_ACCESS        equ 5
E_SHARE         equ 0x20            ; violación de compartición
E_HANDLE        equ 6
E_MCB           equ 7
E_NOMEM         equ 8
E_BLOCK         equ 9
E_FORMAT        equ 11
E_DRIVE         equ 15
E_NOTREADY      equ 21
E_NOMORE        equ 18

NPATH_MAX       equ 66
PATHLEN         equ 68
HIST_N          equ 10
HIST_LEN        equ 128
CDS_LEN         equ 0x58
NCDS            equ 26
DPB_LEN         equ 0x21
SDA_LEN         equ 0x80
%define indos     sda+0x01
%define last_err  sda+0x04
%define dta_off   sda+0x0C
%define dta_seg   sda+0x0E
%define cur_psp   sda+0x10
%define last_ret  sda+0x14
%define cur_drive sda+0x16
%define brk_sp    sda+0x12          ; SP al llamar a INT 23h
%define term_type sda+0x7F          ; 1 = el proceso termina por Ctrl+C
CFG_MAX         equ 4096
SET_MAX         equ 512
INST_MAX        equ 256
ENV_ROOT        equ 768

; --- unidades (A:, B:, C:...) ---
D_FLAGS         equ 0
D_BIOS          equ 1
D_PTYPE         equ 2
D_MEDIA         equ 3
D_START         equ 4
D_SIZE          equ 8
D_SPT           equ 12
D_HEADS         equ 14
D_SPCW          equ 16
D_EPC           equ 18
D_BPC           equ 20
D_FATLBA        equ 22
D_NFATS         equ 26
D_FATFL         equ 28              ; FAT32: indicadores del BPB (FAT activa)
D_ROOTENT       equ 30
D_ROOTLBA       equ 32
D_ROOTSECS      equ 36
D_DATALBA       equ 38
D_FSINFO        equ 42              ; FAT32: sector FSInfo (0 = no tiene)
D_ROOTCLUS      equ 44              ; FAT32: primer clúster de la raíz
D_DRVHDR        equ 48
D_UNIT          equ 52
D_BPBPTR        equ 56
D_HIDDEN        equ 60              ; sectores ocultos que se declaran (BPB)
D_NCLUS         equ 64              ; clústeres de datos (dword)
D_HINT          equ 68              ; por dónde buscar el siguiente libre (dword)
D_SPF           equ 72              ; sectores por FAT (dword)
DF_DRIVER       equ 32
NEXT            equ 6
DRV_LEN         equ 76
NDRV            equ 24              ; [LETRAS] de la A: a la X: (la memoria USB es X:)

DF_EXISTS       equ 1
DF_MOUNTED      equ 2
DF_LBA          equ 4
DF_FIXED        equ 8
DF_FAT16        equ 16
DF_ISO          equ 64
DF_FAT32        equ 128
CLUS_EOC        equ 0x0FFFFFF7      ; de aquí arriba: fin de cadena (o malo)
CLUS_END        equ 0x0FFFFFFF      ; lo que devuelve fat_next al acabar
ISO_ND          equ 24
ISO_DL          equ 13              ; extensión, tamaño, unidad, último uso

%define spcw    cur_drv+D_SPCW
%define epc     cur_drv+D_EPC
%define bpc     cur_drv+D_BPC
%define nclus   cur_drv+D_NCLUS
%define rootent cur_drv+D_ROOTENT

; =============================================================================
        section .low start=0 vstart=0
        section .bss nobits follows=.low align=16
        section .ibss nobits follows=.bss align=16
        section .text follows=.low vfollows=.ibss align=16 valign=16
        section .init follows=.text vstart=INIT_ORG
; Disposición (ver «DOS=HIGH» más abajo):
;   .low   datos con valor inicial y trozos de entrada: siempre en KSEG
;   .bss   datos sin valor inicial: siempre en KSEG, detrás de .low
;   .ibss  datos que solo hacen falta al arrancar (el texto de CONFIG.SYS,
;          el sector de arranque): van delante del código y con él.
;   .text  el código. En el fichero va detrás de .low; al arrancar se sube
;          detrás de .ibss. Corre en el segmento [code_seg]: KSEG (DOS=LOW),
;          la HMA (DOS=HIGH) o, mientras tanto, lo alto de la memoria
;          convencional. Sus desplazamientos son los mismos en los tres.
;   HRES   datos «altos» sin valor inicial: van detrás del código, en su
;          mismo segmento, y se leen con CS:. Solo lo que nadie de fuera
;          mira ni la BIOS llena.
;   .init  código y datos que solo hacen falta al arrancar, antes de repartir
;          la memoria (el menú de configuraciones de CONFIG.SYS). En el
;          fichero va detrás de .text; al arrancar se copia a KSEG:INIT_ORG,
;          por encima de todo lo demás, y ahí se ejecuta (CS = DS = KSEG).
;          No se queda en la memoria: ni abajo (DOS=LOW) ni en la HMA.
; Lo que se mueve junto («la imagen») va de img_start a hbss_end:
;   .ibss + .text + HRES. Empieza y acaba con más de 4 KB que ni se ejecutan
;   ni se escriben a menudo (por delante .ibss; por detrás los textos del
;   arranque, la tabla de funciones y HRES): así ninguna página de 4 KB tiene
;   a la vez código del núcleo y datos que cambian sin parar (las pilas, la
;   memoria del programa que venga detrás). Escribir en una página con
;   código sale muy caro en los emuladores (QEMU vuelve a comprobar el
;   código traducido en cada escritura: DIR tardaba diez veces más) y
;   tampoco es gratis en los procesadores de verdad.
%assign HOFF 0
%macro HRES 2                       ; nombre, octetos
%1      equ text_end + HOFF
%assign HOFF HOFF + %2
%endmacro
HMA_SIG         equ 0x21534F44      ; primeros octetos de la HMA con el DOS dentro
INIT_ORG        equ 0xF0C0          ; .init, al arrancar (ver «Reparto de KSEG al arrancar»)
        section .low
start:
        jmp short .go
        db 0, 0
        ; +04: en MS-DOS, este octeto del segmento de datos vale 0 o 1 e
        ; identifica su disposicion interna; VSHARE.386 (Windows 3.11) lo mira
        ; y, si lo reconoce, usa desplazamientos fijos de MS-DOS. Aqui no
        ; valen: con otro valor, VSHARE no se carga y Windows sigue sin el.
        db 0xFF
.go:
        cli
        cld
        ; ¿386 o mejor? Hasta saberlo, solo instrucciones del 8086
        pushf
        pop ax
        mov bx, ax
        and ax, 0x0FFF
        push ax
        popf
        pushf
        pop ax
        and ax, 0xF000
        cmp ax, 0xF000
        je .vieja                   ; 8086/186: bits 12-15 siempre a 1
        mov ax, bx
        or ax, 0x7000
        push ax
        popf
        pushf
        pop ax
        push bx
        popf
        test ax, 0x7000
        jnz .cpu_ok                 ; 286: no se pueden poner a 1
.vieja:
        sti
        push cs
        pop ds
        mov si, msg_cpu386
.vm:
        lodsb
        test al, al
        jz .vh
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        jmp .vm
.vh:
        hlt
        jmp .vh
.cpu_ok:
        ; copia del sector de arranque (DS:SI) y pila provisional fuera del
        ; segmento del núcleo (BOOT_SEG, ver «Reparto de KSEG al arrancar»):
        ; así lo alto de KSEG queda entero para .init
        mov ax, BOOT_SEG
        mov es, ax
        mov ss, ax
        mov sp, BOOT_SP
        xor di, di
        mov cx, 256
        rep movsw
        mov ax, KSEG
        mov es, ax
        mov ds, ax
        ; el código de arranque (.init), a su sitio: en el fichero está
        ; donde va a caer el código al subir
        mov si, section..init.start
        mov di, INIT_ORG
        mov cx, init_end - init_start
        rep movsb
        ; subir el código detrás de la zona .bss (de arriba abajo: se solapan)
        std
        mov si, section..text.start + (text_end - text_start) - 1
        mov di, text_end - 1
        mov cx, text_end - text_start
        rep movsb
        cld
        ; poner a cero las zonas .bss e .ibss y los datos altos (la BIOS no
        ; las deja limpias)
        mov di, bss_start
        mov cx, text_start
        sub cx, di
        shr cx, 1
        xor ax, ax
        rep stosw
        mov di, hbss_start
        mov cx, (hbss_end - hbss_start) / 2
        rep stosw
        mov dword [img_start], HMA_SIG
        mov ax, BOOT_SEG
        mov ds, ax
        xor si, si
        mov di, bootsec
        mov cx, 256
        rep movsw
        mov ax, KSEG
        mov ds, ax
        mov ss, ax
        mov sp, kstack_top
        sti
        jmp kinit
BOOT_SEG        equ 0x2000          ; copia provisional del sector de arranque
BOOT_SP         equ 0x0400          ;   y pila, en 2000:0000-03FF (fuera de KSEG)

        section .text
text_start:
kinit:
        mov [boot_drive], dl

        call serial_init
        mov si, msg_banner
        call kputs
        call drives_scan
        call boot_select
        jnc .bootok
        mov si, msg_fatbad
        call kputs
        jmp halt
.bootok:
        mov byte [crit_gave], 0xFF
        call vectors_init
        call clock_init
        call config_load            ; CONFIG.SYS, F5/F8 y DOS=HIGH: antes de
        call mem_init               ; repartir la memoria
        call root_psp_init
        call config_run
        call hma_final
        call build_root_env
        call install_run

.shell:
        mov ax, KSEG
        mov ds, ax
        mov es, ax
        mov dx, shell_path
        mov bx, shell_pb
        mov ax, 0x4B00
        int 0x21
        jc .noshell
        mov si, msg_reshell
        call kputs
        jmp .shell
.noshell:
        mov ax, KSEG
        mov ds, ax
        mov si, msg_noshell
        call kputs
halt:
        sti
        hlt
        jmp halt

; -----------------------------------------------------------------------------
;  Unidades: disquetes (A:, B:) y particiones FAT de los discos duros (C:...)
; -----------------------------------------------------------------------------
; DL = unidad BIOS -> AX = cilindros, CX = sectores/pista, DX = cabezas; CF
bios_geom:
        push bx
        push di
        push es
        push bp
        mov ah, 8
        xor di, di
        mov es, di
        call KSEG:l_int13
        pop bp
        pop es
        pop di
        pop bx
        jc .r
        mov [bg_count], dl
        movzx ax, cl
        and al, 0xC0
        shl ax, 2
        mov al, ch
        inc ax
        and cx, 0x3F
        movzx dx, dh
        inc dx
        clc
.r:
        ret

; DL = unidad BIOS: ¿admite las extensiones LBA de INT 13h?
check_ext:
        push ax
        push bx
        push cx
        push dx
        mov ah, 0x41
        mov bx, 0x55AA
        push bp
        call KSEG:l_int13
        pop bp
        jc .no
        cmp bx, 0xAA55
        jne .no
        test cl, 1
        jz .no
        or byte [cur_drv+D_FLAGS], DF_LBA
.no:
        pop dx
        pop cx
        pop bx
        pop ax
        ret

; recorrer disquetes y tablas de particiones -> drv_tab, ndrives
drives_scan:
        pushad
        push es
        ; Sin aviso de error crítico mientras se miran los discos: un disco
        ; sin medio (el lector de tarjetas vacío de un MacBook Air, que la
        ; BIOS cuenta como disco 81h) da error al leer su sector 0, y eso no
        ; es un fallo: no hay unidad y ya está. Al arrancar no se preguntaba
        ; (se está fuera de INT 21h), pero al volver a mirar con la función
        ; 0Dh (APAGAR, REINICIAR, FORMAT, PARTIR...) salía «Error al leer la
        ; unidad C: no se encuentra el sector» con la letra de otra unidad.
        mov al, [crit_off]
        push ax
        mov byte [crit_off], 1
        push ds
        pop es
        mov di, drv_tab
        mov cx, NDRV*DRV_LEN/2
        xor ax, ax
        rep stosw
        mov dword [cache_lba], 0xFFFFFFFF
        mov dword [fatc_lba], 0xFFFFFFFF
        mov byte [ndrives], 2
        mov byte [hd_total], 0
        mov byte [hd_int], 0
        ; disquetes según la lista de equipo de la BIOS
        int 0x11
        test al, 1
        jz .hdd
        shr al, 6
        and al, 3
        inc al
        movzx si, al
        cmp si, 2
        jbe .fl
        mov si, 2
.fl:
        xor dl, dl
.flop:
        movzx bx, dl
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        mov byte [bx+D_FLAGS], DF_EXISTS
        mov [bx+D_BIOS], dl
        mov word [bx+D_SPT], 18
        mov word [bx+D_HEADS], 2
        mov dword [bx+D_SIZE], 2880
        push dx
        call bios_geom
        jc .fdef
        test cx, cx
        jz .fdef
        mov [bx+D_SPT], cx
        mov [bx+D_HEADS], dx
        movzx eax, ax
        movzx ecx, cx
        imul eax, ecx
        movzx edx, dx
        imul eax, edx
        mov [bx+D_SIZE], eax
.fdef:
        pop dx
        inc dl
        dec si
        jnz .flop
.hdd:
        mov dl, 0x80
        call bios_geom
        jc .done
        mov al, [bg_count]
        test al, al
        jz .done
        ; Algunas BIOS, arrancando desde una memoria USB, cuentan solo esa
        ; memoria en INT 13h 08h: se pregunta a los siguientes (80h+n...) con
        ; AH=15h, que dice «disco duro» (AH=3) solo si existe.
.probe:
        cmp al, 8
        jae .counted
        push ax
        mov dl, al
        add dl, 0x80
        mov ah, 0x15
        push bp
        call KSEG:l_int13
        pop bp
        mov bl, ah
        pop ax
        jc .counted
        cmp bl, 3
        jne .counted
        inc al
        jmp .probe
.counted:
        mov [hd_total], al
        ; [LETRAS] cuál es el disco duro interno (para él, la C:), cuáles son
        ; memorias USB (de la X: hacia abajo) y en qué orden se recorren
        call hd_plan
        ; Letras como en MS-DOS: primero las particiones primarias de cada
        ; disco y después las unidades lógicas (las de la partición
        ; extendida) de cada disco. Dos pasadas por los discos.
        mov byte [scan_pass], 0
.pass:
        mov byte [hd_count], 0
.disk:
        movzx bx, byte [hd_count]
        mov dl, [hd_ord+bx]
        mov [hd_cur], dl
        call bios_geom
        jc .nextdisk
        push ax
        push cx
        mov di, cur_drv
        mov cx, DRV_LEN/2
        xor ax, ax
        rep stosw
        pop cx
        pop ax
        mov bl, [hd_cur]
        mov [cur_drv+D_BIOS], bl
        mov [cur_drv+D_SPT], cx
        mov [cur_drv+D_HEADS], dx
        mov byte [cur_drv+D_FLAGS], DF_EXISTS | DF_FIXED
        movzx eax, ax
        movzx ecx, cx
        imul eax, ecx
        movzx edx, dx
        imul eax, edx
        mov [cur_drv+D_SIZE], eax
        mov dl, [hd_cur]
        call check_ext
        ; leer el MBR
        xor eax, eax
        mov bx, secbuf
        call read_sector
        mov dword [cache_lba], 0xFFFFFFFF
        jc .nextdisk
        cmp word [secbuf+510], 0xAA55
        jne .nextdisk
        ; ¿unidad sin particiones (superfloppy)? sector 0 = arranque FAT
        cmp word [secbuf+0x0B], 512
        jne .ptab
        mov al, [secbuf+0x0D]
        test al, al
        jz .ptab
        cmp byte [secbuf+0x15], 0xF0
        jb .ptab
        cmp byte [secbuf+0x10], 1
        jb .ptab
        cmp byte [secbuf+0x10], 2
        ja .ptab
        ; todo el disco es una unidad FAT
        cmp byte [scan_pass], 0
        jne .nextdisk
        mov si, sf_entry
        mov byte [si+4], 0x06
        mov dword [si+8], 0
        mov eax, [cur_drv+D_SIZE]
        ; (un disco grande no cabe en la geometría de INT 13h 08h: vale el
        ; total del sector de arranque)
        cmp word [secbuf+0x13], 0
        jne .sfs
        cmp eax, [secbuf+0x20]
        jae .sfs
        mov eax, [secbuf+0x20]
.sfs:
        mov [si+12], eax
        mov cx, 1
        mov al, 0x06
        jmp .add
.ptab:
        cmp byte [scan_pass], 0
        jne .logs
        mov si, secbuf+0x1BE
        mov cx, 4
.part:
        ; entrada coherente: estado 00h/80h, inicio y tamaño distintos de 0
        mov al, [si]
        and al, 0x7F
        jnz .np
        cmp dword [si+8], 0
        je .np
        cmp dword [si+12], 0
        je .np
        mov al, [si+4]
        call is_fat_type
        je .add
        jmp .np
.add:
        mov edx, [si+8]             ; sectores ocultos = inicio absoluto
        call drv_add
.np:
        add si, 16
        loop .part
        jmp .nextdisk
        ; ---- unidades lógicas: la primera partición extendida del disco
        ; (05h, 0Fh con LBA, 85h de Linux) es una cadena de sectores (EBR)
        ; con una tabla cada uno: la entrada 1 es una unidad lógica, que
        ; empieza a tantos sectores de ese EBR, y la 2 lleva al siguiente
        ; EBR, contado desde el principio de la partición extendida
.logs:
        mov si, secbuf+0x1BE
        mov cx, 4
.le:
        mov al, [si]
        and al, 0x7F
        jnz .ln
        mov al, [si+4]
        call is_ext_type
        je .lfound
.ln:
        add si, 16
        loop .le
        jmp .nextdisk
.lfound:
        mov eax, [si+8]
        test eax, eax
        jz .nextdisk
        mov [ebr_base], eax
        mov [ebr_cur], eax
        mov byte [ebr_n], 64        ; (tope, por si la cadena hace un bucle)
.ebr:
        mov eax, [ebr_cur]
        mov bx, secbuf
        call read_sector
        mov dword [cache_lba], 0xFFFFFFFF
        jc .nextdisk
        cmp word [secbuf+510], 0xAA55
        jne .nextdisk
        mov si, secbuf+0x1BE
        mov al, [si+4]
        call is_fat_type
        jne .lnext
.ladd:
        mov edx, [si+8]             ; sectores ocultos: desde su EBR
        test edx, edx
        jz .lnext
        cmp dword [si+12], 0
        je .lnext
        mov ecx, [ebr_cur]
        add [si+8], ecx             ; inicio absoluto
        call drv_add
.lnext:
        mov si, secbuf+0x1CE
        mov al, [si+4]
        call is_ext_type
        jne .nextdisk
        mov eax, [si+8]
        test eax, eax
        jz .nextdisk
        add eax, [ebr_base]
        mov [ebr_cur], eax
        dec byte [ebr_n]
        jnz .ebr
.nextdisk:
        inc byte [hd_count]
        mov al, [hd_count]
        cmp al, [hd_total]
        jb .disk
        inc byte [scan_pass]
        cmp byte [scan_pass], 2
        jb .pass
.done:
        call c_reserva
        call nd_top
        mov al, [ndrives]
        mov [bios_nd], al
        call append_ext
        pop ax
        mov [crit_off], al
        pop es
        popad
        ret

; AL = tipo de partición: ZF si es una de DOS con FAT (FAT12, FAT16 y, como
; en MS-DOS 7.1, FAT32: 0Bh y 0Ch)
is_fat_type:
        cmp al, 0x01
        je .r
        cmp al, 0x04
        je .r
        cmp al, 0x06
        je .r
        cmp al, 0x0E
        je .r
        cmp al, 0x0B
        je .r
        cmp al, 0x0C
.r:
        ret

; AL = tipo de partición: ZF si es una extendida
is_ext_type:
        cmp al, 0x05
        je .r
        cmp al, 0x0F
        je .r
        cmp al, 0x85
.r:
        ret

; nueva unidad de disco duro: copia de cur_drv (el disco) con AL = tipo,
; [SI+8] = primer sector (absoluto), [SI+12] = sectores y EDX = sectores
; ocultos que se declaran. No hace nada si la tabla está llena.
drv_add:
        push bx
        push di
        call hd_slot
        jc .r
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        push si
        push cx
        mov si, cur_drv
        mov di, bx
        mov cx, DRV_LEN/2
        rep movsw
        pop cx
        pop si
        mov [bx+D_PTYPE], al
        mov eax, [si+8]
        mov [bx+D_START], eax
        mov eax, [si+12]
        mov [bx+D_SIZE], eax
        mov [bx+D_HIDDEN], edx
.r:
        pop di
        pop bx
        ret

; -----------------------------------------------------------------------------
;  [LETRAS] El reparto de las letras (docs/UNIDADES.md)
;    A: y B:  disquetes
;    C:       el disco duro interno: su primera partición FAT o, si no tiene
;             (sin particiones, sin formato, de otro sistema), RESERVADA
;    D:...    las demás particiones de los discos internos, en el orden de
;             MS-DOS, y detrás, en la primera libre, los lectores de CD/DVD
;             (HSPCD) y los demás drivers de bloque
;    X:, W:.. las memorias USB (la de arranque, la primera), hacia abajo
;  En CONFIG.SYS, LETRAS=CD:R,USB:U cambia la letra del CD y la de las
;  memorias USB, y LETRAS=CLASICO lo deja como siempre (MS-DOS): todo
;  seguido desde la C: en el orden de la BIOS.
; -----------------------------------------------------------------------------
; clasificar los discos de la BIOS -> hd_class (1 = memoria USB o extraíble),
; hd_let (lo mismo, para las letras), hd_int (el interno; 0 = no hay) y
; hd_ord (el orden: el interno primero)
hd_plan:
        pushad
        mov byte [boot_ext], 0
        xor bx, bx
.c:
        cmp bl, [hd_total]
        jae .cd
        mov dl, bl
        add dl, 0x80
        mov [hd_ord+bx], dl
        xor al, al
        call disk_usb
        jnc .cn
        inc al
        cmp dl, [boot_drive]
        jne .cn
        mov byte [boot_ext], 1
.cn:
        mov [hd_class+bx], al
        mov [hd_let+bx], al
        inc bx
        jmp .c
.cd:
        cmp byte [uni_modo], 0
        jne .r
        ; el interno: el primero que no es una memoria USB
        xor bx, bx
.i:
        cmp bl, [hd_total]
        jae .noint
        cmp byte [hd_class+bx], 0
        je .int
        inc bx
        jmp .i
.noint:
        ; solo hay memorias USB: la de arranque hace de disco interno (C:)
        mov bl, [boot_drive]
        sub bl, 0x80
        jb .r
        cmp bl, [hd_total]
        jae .r
        xor bh, bh
        mov byte [hd_let+bx], 0
.int:
        mov al, bl
        add al, 0x80
        mov [hd_int], al
        ; orden: el interno y luego los demás como los da la BIOS
        mov [hd_ord], al
        mov di, 1
        mov ah, 0x80
        xor cx, cx
.o:
        cmp cl, [hd_total]
        jae .r
        cmp ah, al
        je .on
        mov [hd_ord+di], ah
        inc di
.on:
        inc ah
        inc cx
        jmp .o
.r:
        popad
        ret

; DL = disco de la BIOS: CF=1 si es una memoria USB (o un disco extraíble):
; lo dice la BIOS (INT 13h 48h, EDD 3.0: interfaz USB o 1394, o la bandera
; de «extraíble») o, si es el de arranque, lo dice su sector de arranque
; (el de las imágenes para memorias USB lleva «HISPAUSB» en el nombre OEM)
disk_usb:
        pushad
        cmp dl, [boot_drive]
        jne .edd
        cmp dword [cs:bootsec+3], 'HISP'
        jne .edd
        cmp dword [cs:bootsec+7], 'AUSB'
        je .yes
.edd:
        mov [du_dl], dl
        mov ah, 0x41
        mov bx, 0x55AA
        push bp
        call KSEG:l_int13
        pop bp
        jc .no
        cmp bx, 0xAA55
        jne .no
        test cl, 1
        jz .no
        push ax
        mov di, secbuf
        mov cx, 0x4A / 2
        xor ax, ax
        rep stosw
        mov dword [cache_lba], 0xFFFFFFFF
        pop ax
        mov word [secbuf], 0x1E
        cmp ah, 0x30
        jb .v
        mov word [secbuf], 0x42
.v:
        mov ah, 0x48
        mov dl, [du_dl]
        mov si, secbuf
        push bp
        call KSEG:l_int13
        pop bp
        jc .no
        cmp word [secbuf], 0x1A
        jb .no
        test byte [secbuf+2], 4     ; «el medio es extraíble»
        jnz .yes
        cmp word [secbuf], 0x42
        jb .no
        cmp word [secbuf+0x1E], 0xBEDD
        jne .no
        mov eax, [secbuf+0x28]
        and eax, 0x00FFFFFF
        cmp eax, 'USB'
        je .yes
        cmp eax, '139'              ; 1394 (FireWire)
        je .yes
.no:
        popad
        clc
        ret
.yes:
        popad
        stc
        ret

; hueco (letra) para una partición del disco [hd_cur] -> BX; CF si no queda
hd_slot:
        push ax
        push di
        mov bx, 2
        cmp byte [uni_modo], 0
        jne .asc
        mov al, [hd_cur]
        movzx di, al
        sub di, 0x80
        cmp byte [hd_let+di], 0
        jne .usb
        cmp al, [hd_int]
        je .asc                     ; el interno: desde la C:
        cmp byte [hd_int], 0
        je .asc
        mov bx, 3                   ; los demás: desde la D:
.asc:
        call slot_asc
        jmp .r
.usb:
        call slot_desc
.r:
        pop di
        pop ax
        ret

; primer hueco libre desde BX hacia arriba -> BX; CF si no hay
slot_asc:
        cmp bx, NDRV
        jae .no
        push bx
        imul bx, bx, DRV_LEN
        test byte [drv_tab+bx+D_FLAGS], DF_EXISTS
        pop bx
        jz .ok
        inc bx
        jmp slot_asc
.no:
        stc
        ret
.ok:
        clc
        ret

; primer hueco libre desde la X: (o la de LETRAS=USB:) hacia abajo, hasta la
; D: -> BX; CF si no hay
slot_desc:
        movzx bx, byte [usb_base]
        test bx, bx
        jnz .l
        mov bx, 'X' - 'A'
.l:
        push bx
        imul bx, bx, DRV_LEN
        test byte [drv_tab+bx+D_FLAGS], DF_EXISTS
        pop bx
        jz .ok
        dec bx
        cmp bx, 3
        jae .l
        stc
        ret
.ok:
        clc
        ret

; ndrives = la última unidad que existe, más una
nd_top:
        push ax
        push bx
        mov bx, (NDRV-1)*DRV_LEN
        mov al, NDRV
.l:
        test byte [drv_tab+bx+D_FLAGS], DF_EXISTS
        jnz .r
        sub bx, DRV_LEN
        dec al
        cmp al, 2
        ja .l
.r:
        mov [ndrives], al
        pop bx
        pop ax
        ret

; la C: es del disco duro interno aunque no tenga ninguna partición FAT:
; queda reservada (existe, pero no se puede montar: «sin formato») hasta que
; PARTIR y FORMATEA (o INSTALAR) la preparen. Es todo el disco, sin tipo.
c_reserva:
        cmp byte [uni_modo], 0
        jne .r
        cmp byte [hd_int], 0
        je .r
        test byte [drv_tab+2*DRV_LEN+D_FLAGS], DF_EXISTS
        jnz .r
        pushad
        mov dl, [hd_int]
        call bios_geom
        jc .n
        push ax
        push cx
        mov di, cur_drv
        mov cx, DRV_LEN/2
        xor ax, ax
        rep stosw
        pop cx
        pop ax
        mov [cur_drv+D_SPT], cx
        mov [cur_drv+D_HEADS], dx
        movzx eax, ax
        movzx ecx, cx
        imul eax, ecx
        movzx edx, dx
        imul eax, edx
        mov [cur_drv+D_SIZE], eax
        mov dl, [hd_int]
        mov [cur_drv+D_BIOS], dl
        mov byte [cur_drv+D_FLAGS], DF_EXISTS | DF_FIXED
        call check_ext
        mov si, cur_drv
        mov di, drv_tab + 2*DRV_LEN
        mov cx, DRV_LEN/2
        rep movsw
.n:
        popad
.r:
        ret

; ¿la unidad seleccionada (cur_drv) es la C: reservada, sin partición? ZF=1 sí
es_reserva:
        push ax
        mov al, [cur_drv+D_FLAGS]
        and al, DF_FIXED | DF_DRIVER
        cmp al, DF_FIXED
        jne .r
        cmp byte [cur_drv+D_PTYPE], 0
.r:
        pop ax
        ret

; añadir las unidades de los drivers de bloque tras las de la BIOS
append_ext:
        pushad
        push es
        ; unidades de los drivers de bloque de CONFIG.SYS
        mov si, ext_tab
        movzx cx, byte [ext_count]
        jcxz .noext
.ext:
        push es
        push di
        les di, [si]
        call ext_slot               ; [LETRAS] CD: la D:; USB: la X:...
        pop di
        pop es
        jc .noext
        mov [ae_slot], bl
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        mov byte [bx+D_FLAGS], DF_EXISTS | DF_DRIVER | DF_FIXED
        ; soporte extraíble (bit 11 de los atributos del driver, como los
        ; lectores de CD): no es fija y se le pregunta si cambia el disco
        push es
        push di
        les di, [si]
        test word [es:di+4], 0x0800
        pop di
        pop es
        jz .fixed
        and byte [bx+D_FLAGS], ~DF_FIXED
.fixed:
        ; identificador propio para las cachés (no es una unidad de la BIOS)
        mov al, [ae_slot]
        or al, 0xE0
        mov [bx+D_BIOS], al
        mov eax, [si]
        mov [bx+D_DRVHDR], eax
        mov al, [si+4]
        mov [bx+D_UNIT], al
        mov eax, [si+5]
        mov [bx+D_BPBPTR], eax
        push es
        push di
        les di, [si+5]
        movzx eax, word [es:di+8]
        test eax, eax
        jnz .t16
        mov eax, [es:di+21]
.t16:
        mov [bx+D_SIZE], eax
        mov ax, [es:di+13]
        mov [bx+D_SPT], ax
        mov ax, [es:di+15]
        mov [bx+D_HEADS], ax
        mov al, [es:di+10]
        mov [bx+D_MEDIA], al
        pop di
        pop es
        add si, 9
        dec cx
        jnz .ext
.noext:
        call nd_top
        mov al, [ndrives]
        mov [lol+0x20], al
        call cds_all
        pop es
        popad
        ret

; tras cargar un driver de bloque: solo sus unidades, sin volver a pedir
; nada a la BIOS (un driver USB nativo puede haber tomado el controlador)
drives_ext:
        pushad
        push es
        push ds
        pop es
        ; [LETRAS] fuera las unidades de los drivers (están salteadas)
        mov di, drv_tab
        mov dx, NDRV
.q:
        test byte [di+D_FLAGS], DF_DRIVER
        jz .qn
        push di
        mov cx, DRV_LEN/2
        xor ax, ax
        rep stosw
        pop di
.qn:
        add di, DRV_LEN
        dec dx
        jnz .q
        pop es
        call append_ext
        popad
        ret

; [LETRAS] ES:DI = cabecera de un driver de bloque -> BX = el hueco (letra)
; para su siguiente unidad; CF si no queda. Con el reparto de siempre, el
; primero libre desde la C:. Si no: los de soporte extraíble que no son
; HSPCD (HSPUSB: las memorias USB), de la X: hacia abajo; HSPCD (los
; lectores de CD/DVD), el primero libre desde la D: (o desde la letra de
; LETRAS=CD:); el resto (HSPRAM...), el primero libre desde la D:. La C: es
; del disco duro: solo si el equipo no tiene ninguno se da a un driver.
ext_slot:
        mov bx, 2
        cmp byte [uni_modo], 0
        jne slot_asc
        cmp byte [hd_int], 0        ; (sin disco duro, la C: está libre)
        je .c
        inc bx
.c:
        call es_hspcd
        jne .nocd
        cmp byte [cd_base], 0
        je slot_asc
        mov bl, [cd_base]
        call slot_asc
        jnc .r
        mov bx, 3                   ; (de ahí arriba no queda: desde la D:)
        cmp byte [hd_int], 0
        jne slot_asc
        dec bx
        jmp slot_asc
.r:
        ret
.nocd:
        test word [es:di+4], 0x0800
        jnz slot_desc
        jmp slot_asc

; ES:DI = cabecera de un driver: ZF=1 si es HSPCD
es_hspcd:
        cmp dword [es:di+11], 'HSPC'
        jne .r
        cmp byte [es:di+15], 'D'
.r:
        ret

config_run:
        mov byte [lastdrive], 5
        cmp byte [boot_clean], 0
        jne .none
        mov word [cfg_line], 0
        mov byte [cfg_inmenu], 0
        mov si, cfgbuf
.line:
        cmp byte [cs:si], 0
        je .done
        inc word [cfg_line]
        ; copiar la línea en cfgl (terminada en CR LF 0)
        mov di, cfgl
.cl:
        cs lodsb
        test al, al
        jz .ce0
        cmp al, 10
        je .ce
        cmp al, 13
        je .cl
        cmp al, 0x1A
        je .ce0
        cmp di, cfgl + 160
        jae .cl
        mov [di], al
        inc di
        jmp .cl
.ce0:
        dec si
.ce:
        mov word [di], 0x0A0D
        mov byte [di+2], 0
        ; ¿desactivada en el menú de arranque?
        mov bx, [cfg_line]
        cmp bx, MAXCL
        jae .on
        cmp byte [cs:cfg_dis+bx], 0
        jne .line
.on:
        push si
        call config_line
        call hma_try                ; (como MS-DOS: en cuanto haya XMS)
        call umb_try                ; DOS=UMB: ¿ya hay quien dé memoria superior?
        pop si
        jmp .line
.done:
.none:
        ret

; -----------------------------------------------------------------------------
;  DOS=HIGH: el código del núcleo, en la HMA
; -----------------------------------------------------------------------------
; Con DOS=HIGH en CONFIG.SYS el código (.text) y sus datos altos (HRES) acaban en
; la HMA (FFFF:0010-FFFF:FFFF), que se pide al gestor XMS (función 01h) en
; cuanto lo carga un DEVICE=, como hace MS-DOS. Abajo, en KSEG, se queda lo
; que tienen que ver los programas, la BIOS y Windows: los vectores y los
; trozos de entrada (l_int21...), la lista de listas, la SDA, la CDS, los
; DPB, la SFT, las cabeceras de los dispositivos, los búferes de sector
; (la BIOS no puede llevar un disquete por DMA por encima de 1 MB), las
; pilas del núcleo y los datos de instancia de Windows.
;
; El código se ensambla una sola vez: en la HMA corre con CS = F000h+algo
; y los mismos desplazamientos que abajo (img_start cae en FFFF:0010). Por
; eso el código no puede dar por hecho que CS = DS: los datos se leen por DS
; (= KSEG) y los datos altos, con CS:.
;
; La línea A20 tiene que estar abierta mientras se ejecuta código de la HMA:
; el núcleo se apunta una apertura local (XMS 05h) y, como los programas
; pueden cerrarla, cada entrada desde fuera (a20_gate) lo comprueba y la
; vuelve a abrir. Lo mismo al volver de un controlador de dispositivo, de
; INT 13h, INT 23h, INT 24h e INT 28h, que se llaman desde abajo.

; copiar el código y sus datos a ES:DI y seguir corriendo allí, con CS = DX
; (DX:img_start = ES:DI). CF=1 si la copia no queda igual (no se cambia).
code_move:
        push ds
        push si
        push di
        push cx
        pushf
        cli
        cld
        mov cx, hbss_end + 1
        sub cx, img_start
        shr cx, 1
        push cx
        push di
        mov ds, [code_seg]
        mov si, img_start
        rep movsw
        pop di
        pop cx
        mov si, img_start
        repe cmpsw
        jne .bad
        mov cx, KSEG
        mov ds, cx
        mov [code_seg], dx
        push dx
        push word .here
        retf
.here:
        popf
        pop cx
        pop di
        pop si
        pop ds
        clc
        ret
.bad:
        popf
        pop cx
        pop di
        pop si
        pop ds
        stc
        ret

; ¿está abierta A20? CF=1 si no: lo que se escribe en FFFF:0010 aparece
; en 0000:0000. Se prueba con dos valores y se deja todo como estaba.
a20_check:
        push ds
        push es
        push ax
        push bx
        pushf
        cli
        xor ax, ax
        mov ds, ax
        dec ax
        mov es, ax
        mov ah, [es:0x0010]         ; AH = lo que había
        xor bx, bx                  ; BX = veces que coincide
        mov al, ah
        not al
        mov [es:0x0010], al
        cmp [0x0000], al
        jne .n1
        inc bx
.n1:
        mov al, ah
        xor al, 0x55
        mov [es:0x0010], al
        cmp [0x0000], al
        jne .n2
        inc bx
.n2:
        mov [es:0x0010], ah
        popf
        cmp bx, 2                   ; las dos veces: es la misma memoria
        pop bx
        pop ax
        pop es
        pop ds
        je .closed
        clc
        ret
.closed:
        stc
        ret

; ¿hay ya gestor XMS? Entonces pedirle la HMA y pasar allí el código
hma_try:
        cmp byte [dos_tmp], 0
        jne .go
        ret
.go:
        pushad
        push es
        mov ax, 0x4300
        int 0x2F
        cmp al, 0x80
        jne .r
        mov ax, 0x4310
        int 0x2F
        mov [xms_entry], bx
        mov [xms_entry+2], es
        mov ah, 0x01                ; pedir la HMA entera
        mov dx, 0xFFFF
        call far [xms_entry]
        cmp ax, 1
        jne .busy
        mov ah, 0x05                ; A20 abierta (cuenta local)
        call far [xms_entry]
        cmp ax, 1
        jne .rel
        mov ah, 0x07                ; ¿abierta de verdad?
        call far [xms_entry]
        cmp ax, 1
        jne .rel6
        call a20_check              ; (y se comprueba aquí también: con
        jc .rel6                    ; A20 cerrada la copia pisaría 0000:0000)
        mov ax, 0xFFFF
        mov es, ax
        mov di, 0x0010
        mov dx, img_start
        shr dx, 4
        neg dx                      ; DX:img_start = FFFF:0010
        call code_move
        jc .rel6
        ; el resto, para INT 2Fh 4A01h/4A02h: desde la página siguiente
        ; (los datos de otros no comparten página con el final del código)
        mov ax, hbss_end + 0x0FFF
        sub ax, img_start
        and ax, 0xF000
        add ax, 0x0010
        mov [hma_free], ax
        mov byte [dos_high], 1
        mov byte [dos_tmp], 0
        call tmp_release
        jmp .r
.rel6:
        mov ah, 0x06
        call far [xms_entry]
.rel:
        mov ah, 0x02
        call far [xms_entry]
.busy:
        mov byte [hma_busy], 1      ; hay XMS, pero no da la HMA
.r:
        pop es
        popad
        ret

; fin de CONFIG.SYS sin HMA: aviso y el código se queda en la memoria
; convencional, en un bloque del sistema detrás de los controladores
hma_final:
        call hma_try
        cmp byte [dos_tmp], 0
        jne .go
        ret
.go:
        pushad
        push es
%ifndef FORCEHIGH
        mov si, msg_nohma_x
        cmp byte [hma_busy], 0
        je .m
        mov si, msg_nohma_b
.m:
        call kputs
        mov si, msg_nohma
        call kputs
%endif
        mov byte [dos_tmp], 0
        mov bx, [tmp_paras]
        call mcb_alloc
        jc .stay                    ; (sin sitio: se queda arriba)
        push ax
        dec ax
        mov es, ax
        mov word [es:1], 8          ; del sistema
        mov dword [es:8], 'HISP'
        mov dword [es:12], 'ADOS'
        pop ax
        mov es, ax
        xor di, di
        mov dx, img_start
        shr dx, 4
        neg dx
        add dx, ax
        call code_move
        jnc .moved
        call mcb_free               ; (ES = el bloque) se queda arriba
        jmp short .stay
.moved:
        call tmp_release
.stay:
        pop es
        popad
        call umb_try
        ret

; devolver a la cadena de MCB el sitio provisional del código
tmp_release:
        push ax
        push bx
        push es
        mov bx, [tmp_paras]
        mov ax, [first_mcb]
.l:
        mov es, ax
        cmp byte [es:0], 'Z'
        je .last
        add ax, [es:3]
        inc ax
        jmp .l
.last:
        cmp word [es:1], 0
        jne .new
        add [es:3], bx              ; el último bloque está libre: crece
        jmp .top
.new:
        mov byte [es:0], 'M'
        mov es, [mem_top]
        mov byte [es:0], 'Z'
        mov word [es:1], 0
        dec bx
        mov [es:3], bx
        inc bx
.top:
        add [mem_top], bx
        mov ax, [mem_top]
        mov es, [root_psp]
        mov [es:2], ax
        pop es
        pop bx
        pop ax
        ret


; =============================================================================
;  Arranque: F5 = limpio (sin CONFIG.SYS ni AUTOEXEC.BAT), F8 = menú propio.
;  SWITCHES=/N las desactiva y SWITCHES=/F quita la espera, como en MS-DOS.
; =============================================================================
MAXCL       equ 160                 ; líneas de CONFIG.SYS que se pueden desactivar
MAXIT       equ 16                  ; elementos visibles del menú
BOOT_WAIT   equ 27                  ; ~1,5 s

        section .init
; ---- solo al arrancar (antes de mem_init): en .init ----
init_start:
; elegir la unidad de arranque como unidad actual
boot_select:
        mov al, [boot_drive]
        cmp al, 0x80
        jae .hd
        movzx bx, al
        cmp bx, 1
        jbe .fl
        xor bx, bx
.fl:
        mov ax, bx
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        test byte [bx+D_FLAGS], DF_EXISTS
        jnz .set
        mov byte [bx+D_FLAGS], DF_EXISTS
        mov [bx+D_BIOS], al
        mov word [bx+D_SPT], 18
        mov word [bx+D_HEADS], 2
        mov dword [bx+D_SIZE], 2880
        jmp .set
.hd:
        mov ecx, [bootsec+0x1C]
        mov bx, drv_tab + 2*DRV_LEN
        mov ah, 2
.find:
        cmp ah, [ndrives]
        jae .first
        cmp [bx+D_BIOS], al
        jne .nx
        cmp [bx+D_START], ecx
        je .found
.nx:
        add bx, DRV_LEN
        inc ah
        jmp .find
.first:
        mov ah, 2
.found:
        mov al, ah
.set:
        mov [cur_drive], al
        mov [boot_letter], al
        add al, 'A'
        mov [shell_path], al
        mov [env_l1], al
        mov [env_l2], al
        sub al, 'A'
        jmp select_drive

; (Lo que sigue hasta select_raw solo se usa al arrancar: va junto, al
; principio del código, para que las páginas vecinas -datos por delante-
; no compartan página con código que se ejecuta a menudo: un emulador
; como QEMU, y también los procesadores, penalizan escribir en una página
; de la que se está ejecutando código.)
; -----------------------------------------------------------------------------
;  CONFIG.SYS
; -----------------------------------------------------------------------------
config_load:
        mov word [cur_psp], 8
        mov al, [cur_drive]
        add al, 'A'
        mov [cfg_path], al
        push ds
        pop es
        mov byte [cfgbuf], 0
        mov si, cfg_path
        call open_path
        jc .choose
        mov byte [di+SFT_REF], 0
        cmp byte [di+SFT_TYPE], T_FILE
        jne .choose
        mov bx, cfgbuf
        mov cx, CFG_MAX - 1
        call file_read
        mov bx, ax
        mov byte [cfgbuf+bx], 0
.choose:
        mov byte [bm_want], 0
        mov bx, s_menu              ; ¿CONFIG.SYS con menú ([menu])?
        call blk_find
        jc .plain
        mov byte [boot_clean], 0
        mov byte [boot_noauto], 0
        call cfg_switches
        call cfg_menu               ; elegir y dejar solo las líneas elegidas
        jmp .f8
.plain:
        call boot_choice            ; F5 / F8
.f8:
        cmp byte [boot_clean], 0
        jne .scan
        cmp byte [bm_want], 0
        je .scan
        call boot_menu              ; F8: el menú paso a paso
.scan:
        call uni_scan               ; LETRAS=
        jmp dos_scan                ; DOS=HIGH

; [LETRAS] LETRAS= en CONFIG.SYS, con una o varias de estas, entre comas:
;   CLASICO  las letras como siempre (MS-DOS: seguidas desde la C: en el
;            orden de la BIOS, el disco de arranque el primero)
;   INTERNO  el reparto normal (el disco duro interno es la C:)
;   CD:R     el primer lector de CD/DVD, la R: (si está ocupada, la siguiente)
;   USB:U    las memorias USB, desde la U: hacia abajo
; Las letras se vuelven a repartir aquí mismo, antes de cargar nada.
uni_scan:
        cmp byte [boot_clean], 0
        jne .r
        xor bx, bx
        mov si, cfgbuf
.line:
        cmp byte [cs:si], 0
        je .r
        inc bx
        call .skip
        cmp bx, MAXCL
        jae .on
        cmp byte [cs:cfg_dis+bx], 0
        jne .eol
.on:
        mov eax, [cs:si]
        and eax, 0xDFDFDFDF
        cmp eax, 'LETR'
        jne .eol
        mov ax, [cs:si+4]
        and ax, 0xDFDF
        cmp ax, 'AS'
        jne .eol
        add si, 6
        call .skip
        cmp byte [cs:si], '='
        jne .eol
        inc si
.item:
        call .skip
        mov eax, [cs:si]
        and eax, 0x00DFDFDF
        cmp eax, 'CLA'
        jne .i1
        mov byte [uni_modo], 1
        jmp .next
.i1:
        cmp eax, 'INT'
        jne .i2
        mov byte [uni_modo], 0
        jmp .next
.i2:
        cmp eax, 0x001A4443         ; «CD:» (los dos puntos, sin el bit 5)
        jne .i3
        mov al, [cs:si+3]
        call .letra
        jc .next
        mov [cd_base], al
        jmp .next
.i3:
        cmp eax, 'USB'
        jne .next
        cmp byte [cs:si+3], ':'
        jne .next
        mov al, [cs:si+4]
        call .letra
        jc .next
        mov [usb_base], al
.next:
        mov al, [cs:si]
        cmp al, ','
        je .comma
        cmp al, ' '
        jb .redo
        inc si
        jmp .next
.comma:
        inc si
        jmp .item
.redo:
        push bx
        push si
        call drives_scan
        call boot_select
        pop si
        pop bx
.eol:
        mov al, [cs:si]
        test al, al
        jz .r
        inc si
        cmp al, 10
        jne .eol
        jmp .line
.r:
        ret
; AL = letra -> AL = número de unidad (de la D: a la X:); CF si no vale
.letra:
        and al, 0xDF
        sub al, 'A'
        cmp al, 3
        jb .lno
        cmp al, NDRV - 1
        ja .lno
        clc
        ret
.lno:
        stc
        ret
.skip:
        mov al, [cs:si]
        cmp al, ' '
        je .s1
        cmp al, 9
        jne .sr
.s1:
        inc si
        jmp .skip
.sr:
        ret


; buscar DOS=HIGH entre las líneas activas de CONFIG.SYS -> dos_want
dos_scan:
        mov byte [dos_want], 0
        mov byte [dos_umb], 0
%ifdef FORCEHIGH
        ; (pruebas: como si todos los CONFIG.SYS llevaran DOS=HIGH)
        mov byte [dos_want], 1
        ret
%endif
%ifdef TRACE
        ret                         ; (la traza de INT 2Fh llama al código)
%endif
        cmp byte [boot_clean], 0
        jne .r
        xor bx, bx                  ; línea
        mov si, cfgbuf
.line:
        cmp byte [cs:si], 0
        je .r
        inc bx
        call .skip
        cmp bx, MAXCL
        jae .on
        cmp byte [cs:cfg_dis+bx], 0
        jne .eol
.on:
        mov eax, [cs:si]
        and eax, 0x00DFDFDF
        cmp eax, 'DOS'
        jne .eol
        add si, 3
        call .skip
        cmp byte [cs:si], '='
        jne .eol
        inc si
.arg:
        call .skip
        mov eax, [cs:si]
        and eax, 0xDFDFDFDF
        cmp eax, 'HIGH'
        jne .nh
        mov byte [dos_want], 1
.nh:
        and eax, 0x00FFFFFF
        cmp eax, 'UMB'              ; DOS=UMB, DOS=HIGH,UMB (NOUMB: nada)
        jne .nu
        mov byte [dos_umb], 1
.nu:
        cmp eax, 'LOW'
        jne .next
        mov al, [cs:si+3]
        cmp al, ','
        je .lo
        cmp al, ' '
        ja .next
.lo:
        mov byte [dos_want], 0
.next:
        mov al, [cs:si]
        cmp al, ','
        je .comma
        cmp al, ' '
        jb .eol
        inc si
        jmp .next
.comma:
        inc si
        jmp .arg
.eol:
        mov al, [cs:si]
        test al, al
        jz .r
        inc si
        cmp al, 10
        jne .eol
        jmp .line
.r:
        ret
.skip:
        cmp byte [cs:si], ' '
        je .s
        cmp byte [cs:si], 9
        jne .sr
.s:
        inc si
        jmp .skip
.sr:
        ret


boot_choice:
        mov byte [boot_clean], 0
        mov byte [boot_noauto], 0
        call cfg_switches
        test byte [sw_flags], 2     ; /N
        jnz .r
        mov si, msg_bootkeys
        call kputs
        mov cx, BOOT_WAIT
        test byte [sw_flags], 1     ; /F
        jz .w
        mov cx, 1
.w:
        push es
        xor ax, ax
        mov es, ax
        mov dx, [es:0x46C]
        pop es
.l:
        mov ah, 1
        int 0x16
        jnz .key
        ; ¿llega algo por el puerto serie? (no esperar más)
        cmp byte [ser_ok], 0
        je .t
        push dx
        mov dx, 0x3FD
        in al, dx
        pop dx
        test al, 1
        jnz .r
.t:
        push es
        xor ax, ax
        mov es, ax
        mov ax, [es:0x46C]
        pop es
        sub ax, dx
        cmp ax, cx
        jb .l
.r:
        ret
.key:
        cmp ah, 0x3F                ; F5
        je .f5
        cmp ah, 0x42                ; F8
        jne .r                      ; otra tecla: se queda para después
        xor ah, ah
        int 0x16
        mov byte [bm_want], 1       ; (el menú paso a paso: config_load)
        ret
.f5:
        xor ah, ah
        int 0x16
        mov byte [boot_clean], 1
        call no_autoexec
        mov si, msg_clean
        jmp kputs

; añadir /D a la línea del intérprete: no ejecutará AUTOEXEC.BAT
no_autoexec:
        cmp byte [boot_noauto], 0
        jne .r
        mov byte [boot_noauto], 1
        movzx bx, byte [shell_tail]
        cmp bx, 120
        ja .r
        mov dword [shell_tail+1+bx], 0x0D442F20     ; " /D", CR
        add byte [shell_tail], 3
.r:
        ret

; buscar SWITCHES= en CONFIG.SYS: /F -> bit 0, /N -> bit 1
cfg_switches:
        mov byte [sw_flags], 0
        mov si, cfgbuf
.line:
        call cfg_skip
        mov eax, [si]
        and eax, 0xDFDFDFDF
        cmp eax, 'SWIT'
        jne .next
        mov eax, [si+4]
        and eax, 0xDFDFDFDF
        cmp eax, 'CHES'
        jne .next
.o:
        lodsb
        cmp al, 13
        je .line
        cmp al, 10
        je .line
        test al, al
        jz .r
        cmp al, '/'
        jne .o
        mov al, [si]
        and al, 0xDF
        cmp al, 'F'
        jne .on
        or byte [sw_flags], 1
.on:
        cmp al, 'N'
        jne .o
        or byte [sw_flags], 2
        jmp .o
.next:
        lodsb
        test al, al
        jz .r
        cmp al, 10
        jne .next
        jmp .line
.r:
        ret

; =============================================================================
;  Menú de configuraciones de CONFIG.SYS, como en MS-DOS 6.22:
;
;       [menu]
;       MENUITEM=bloque[,texto]         una opción (si el bloque existe)
;       SUBMENU=bloque[,texto]          otro bloque de menú
;       MENUDEFAULT=bloque[,segundos]   la opción por omisión y la espera
;       MENUCOLOR=texto[,fondo]         colores (0-15)
;       NUMLOCK=ON|OFF
;       [common]                        líneas para todas las opciones
;       [bloque]                        líneas de esa opción
;       INCLUDE=bloque                  las líneas de otro bloque, aquí
;
;  Las líneas de antes del primer bloque son comunes. La opción elegida queda
;  en la variable de entorno CONFIG (para AUTOEXEC.BAT: GOTO %CONFIG%).
;  En el menú, F5 = arranque limpio y F8 = además, el menú paso a paso.
;
;  Todo esto va en la sección .init (ver «Disposición»): no ocupa memoria
;  después de arrancar.
;
;  Se hace antes de repartir la memoria (CS = DS = KSEG): se elige la opción
;  y se rehace el texto de CONFIG.SYS en cfgbuf solo con las líneas que le
;  tocan (las demás se dejan vacías, para que los números de línea de los
;  mensajes de error sigan valiendo; los INCLUDE se sustituyen por las líneas
;  de su bloque). El resto del arranque (DOS=HIGH, el menú F8, config_run)
;  no sabe nada de bloques.
; =============================================================================
CFG_TMPSEG  equ 0x3000              ; 4 KB de paso: memoria todavía sin dueño
MN_MAX      equ 9
MN_ROW      equ 4                   ; fila de la primera opción

; AL: ¿acaba un nombre de bloque? (ZF = 1)
mn_term:
        test al, al
        jz .r
        cmp al, 13
        je .r
        cmp al, 10
        je .r
        cmp al, ' '
        je .r
        cmp al, 9
        je .r
        cmp al, ','
        je .r
        cmp al, '='
        je .r
        cmp al, ']'
.r:
        ret
mn_up:
        cmp al, 'a'
        jb .r
        cmp al, 'z'
        ja .r
        sub al, 32
.r:
        ret
; SI, BX = nombres de bloque: ¿el mismo? (ZF = 1), sin distinguir mayúsculas
mn_same:
        push si
        push bx
        push ax
.l:
        mov al, [si]
        call mn_term
        je .e
        call mn_up
        mov ah, al
        mov al, [bx]
        call mn_up
        cmp al, ah
        jne .x
        inc si
        inc bx
        jmp .l
.e:
        mov al, [bx]
        call mn_term
.x:
        pop ax
        pop bx
        pop si
        ret
; SI -> principio de la línea siguiente (o el cero final)
mn_eol:
        lodsb
        test al, al
        jz .z
        cmp al, 10
        jne mn_eol
        ret
.z:
        dec si
        ret
; BX = nombre -> SI = la línea que sigue a su cabecera [nombre]; CF si no hay
blk_find:
        mov si, cfgbuf
.line:
        cmp byte [si], 0
        je .no
        call cfg_skip
        cmp byte [si], '['
        jne .next
        inc si
        call mn_same
        jne .next
        call mn_eol
        clc
        ret
.next:
        call mn_eol
        jmp .line
.no:
        stc
        ret
; SI = línea (sin espacios delante), BX = palabra clave en mayúsculas ->
; CF = 0 y BX = su valor (tras el «=») si la línea es de esa palabra
mn_kw:
        push si
        push ax
.l:
        mov ah, [bx]
        test ah, ah
        jz .end
        mov al, [si]
        call mn_up
        cmp al, ah
        jne .no
        inc si
        inc bx
        jmp .l
.end:
        mov al, [si]
        cmp al, '='
        je .ok
        cmp al, ' '
        je .ok
        cmp al, 9
        jne .no
.ok:
        call cfg_skip
        cmp byte [si], '='
        jne .v
        inc si
        call cfg_skip
.v:
        mov bx, si
        pop ax
        pop si
        clc
        ret
.no:
        pop ax
        pop si
        stc
        ret
; SI = cifras -> AX = número, SI detrás
mn_num:
        push bx
        xor ax, ax
.l:
        mov bl, [si]
        sub bl, '0'
        cmp bl, 9
        ja .r
        xor bh, bh
        imul ax, ax, 10
        add ax, bx
        inc si
        jmp .l
.r:
        pop bx
        ret
; SI = valor -> SI = lo que sigue a la coma (CF si no hay coma)
mn_comma:
        mov al, [si]
        test al, al
        jz .no
        cmp al, 13
        je .no
        cmp al, 10
        je .no
        inc si
        cmp al, ','
        jne mn_comma
        call cfg_skip
        clc
        ret
.no:
        stc
        ret

; elegir la opción (con los submenús) y rehacer cfgbuf
cfg_menu:
        mov byte [mn_attr], 0x07
        mov word [mn_blk], s_menu
        mov byte [mn_hops], 16      ; submenús seguidos como mucho (uno que
.again:                             ; se apunta a sí mismo, con su cuenta
                                    ; atrás, no acababa nunca)
        call mn_parse
        mov word [mn_chosen], s_none
        cmp word [mn_n], 0
        je .flat                    ; sin opciones: solo lo común
        call mn_choose
        cmp byte [boot_clean], 0
        jne .r
        mov bx, [mn_sel]
        mov al, [mn_type+bx]
        shl bx, 1
        mov bx, [mn_name+bx]
        mov [mn_chosen], bx
        test al, al
        jz .flat
        mov [mn_blk], bx            ; un submenú
        dec byte [mn_hops]
        jnz .again
        mov word [mn_chosen], s_none ; (sin las líneas del propio menú)
.flat:
        call cfg_flatten
.r:
        ret

; las opciones del bloque de menú [mn_blk]
mn_parse:
        mov word [mn_n], 0
        mov word [mn_def], 0
        mov word [mn_tmo], 0xFFFF   ; sin cuenta atrás
        mov bx, [mn_blk]
        call blk_find
        jc .r
.line:
        cmp byte [si], 0
        je .r
        call cfg_skip
        cmp byte [si], '['
        je .r
        xor dl, dl
        mov bx, k_menuitem
        call mn_kw
        jnc .item
        inc dl
        mov bx, k_submenu
        call mn_kw
        jnc .item
        mov bx, k_menudef
        call mn_kw
        jnc .def
        mov bx, k_menucolor
        call mn_kw
        jnc .color
        mov bx, k_numlock
        call mn_kw
        jnc .numlock
.next:
        call mn_eol
        jmp .line
.item:
        cmp word [mn_n], MN_MAX
        jae .next
        mov di, bx                  ; el bloque tiene que existir
        push si
        call blk_find
        pop si
        jc .next
        mov bx, [mn_n]
        mov [mn_type+bx], dl
        shl bx, 1
        mov [mn_name+bx], di
        push si
        mov si, di
        call mn_comma
        jc .notext
        mov di, si
.notext:
        pop si
        mov [mn_text+bx], di
        inc word [mn_n]
        jmp .next
.def:
        mov [mn_def], bx
        push si
        mov si, bx
        call mn_comma
        jc .dn
        mov al, [si]
        sub al, '0'
        cmp al, 9
        ja .dn
        call mn_num
        cmp ax, 90
        jbe .d90
        mov ax, 90
.d90:
        mov [mn_tmo], ax
.dn:
        pop si
        jmp .next
.color:
        push si
        mov si, bx
        call mn_num
        and al, 0x0F
        mov dl, al
        call mn_comma
        jc .c1
        call mn_num
        and al, 0x07
        shl al, 4
        or dl, al
.c1:
        mov al, dl                  ; texto y fondo iguales: no se vería
        shr al, 4
        xor al, dl
        test al, 0x0F
        jz .c2
        mov [mn_attr], dl
.c2:
        pop si
        jmp .next
.numlock:
        mov al, [bx+1]
        and al, 0xDF
        push es
        push word 0x40
        pop es
        cmp al, 'N'
        jne .nf
        or byte [es:0x17], 0x20
.nf:
        cmp al, 'F'
        jne .nx
        and byte [es:0x17], 0xDF
.nx:
        pop es
        jmp .next
.r:
        ret

; enseñar el menú y esperar la elección -> mn_sel (o boot_clean con F5)
mn_choose:
        mov word [mn_sel], 0
        mov bx, [mn_def]
        test bx, bx
        jz .d0
        xor cx, cx
.df:
        cmp cx, [mn_n]
        jae .d0
        mov si, cx
        shl si, 1
        mov si, [mn_name+si]
        call mn_same
        je .dh
        inc cx
        jmp .df
.dh:
        mov [mn_sel], cx
.d0:
        cmp word [mn_tmo], 0        ; MENUDEFAULT=bloque,0: sin preguntar
        je .ret
        call mn_draw
        call mn_tick
        mov [mn_t0], ax
.loop:
        mov ah, 1
        int 0x16
        jnz .key
        cmp byte [ser_ok], 0        ; la consola por el puerto serie
        je .tm
        mov dx, 0x3FD
        in al, dx
        test al, 1
        jz .tm
        mov dx, 0x3F8
        in al, dx
        xor ah, ah
        cmp al, 10
        jne .k
        mov al, 13
        jmp .k
.tm:
        cmp word [mn_tmo], 0xFFFF
        je .loop
        call mn_tick
        sub ax, [mn_t0]
        cmp ax, 18
        jb .loop
        add word [mn_t0], 18
        dec word [mn_tmo]
        jz .done
        call mn_showtime
        jmp .loop
.key:
        xor ah, ah
        int 0x16
.k:
        mov word [mn_tmo], 0xFFFF   ; cualquier tecla para la cuenta atrás
        test al, al
        jz .ext
        cmp al, 0xE0
        je .ext
        cmp al, 13
        je .done
        sub al, '1'
        movzx cx, al
        cmp cx, [mn_n]
        jae .loop
        ; un número basta: se marca esa opción y se arranca (sin Intro;
        ; Carlos: «da a confusión pensando que solo hay que pulsar una tecla»)
        mov ah, [mn_attr]
        call mn_hl
        mov [mn_sel], cx
        call mn_showsel
        jmp .done
.ext:
        mov cx, [mn_sel]
        cmp ah, 0x48                ; flecha arriba
        jne .e1
        test cx, cx                 ; (jcxz no llega: salto corto)
        jz .loop
        dec cx
        jmp .set
.e1:
        cmp ah, 0x50                ; flecha abajo
        jne .e2
        inc cx
        cmp cx, [mn_n]
        jae .loop
        jmp .set
.e2:
        test byte [sw_flags], 2     ; SWITCHES=/N: sin F5 ni F8
        jnz .loop
        cmp ah, 0x3F                ; F5
        je .f5
        cmp ah, 0x42                ; F8
        jne .loop
        xor byte [bm_want], 1
        call mn_showf8
        jmp .loop
.set:
        mov ah, [mn_attr]
        call mn_hl
        mov [mn_sel], cx
        call mn_showsel
        jmp .loop
.f5:
        mov byte [boot_clean], 1
        call no_autoexec
.done:
        mov ax, 0x0003
        int 0x10
        mov al, 13                  ; (en la consola serie: línea nueva)
        call ser_putc
        mov al, 10
        call ser_putc
        cmp byte [boot_clean], 0
        je .ret
        mov si, msg_clean
        call kputs
.ret:
        ret

; contador de tics de la BIOS -> AX
mn_tick:
        push es
        xor ax, ax
        mov es, ax
        mov ax, [es:0x46C]
        pop es
        ret

mn_draw:
        mov ax, 0x0003
        int 0x10
        mov bh, [mn_attr]
        cmp bh, 0x07
        je .nc
        mov ax, 0x0600              ; toda la pantalla con los colores pedidos
        xor cx, cx
        mov dx, 0x184F
        int 0x10
.nc:
        mov si, mn_title
        call kputs
        xor cx, cx
.it:
        cmp cx, [mn_n]
        jae .ite
        mov si, mn_ind
        call kputs
        mov al, cl
        add al, '1'
        call con_out
        mov si, mn_dot
        call kputs
        mov bx, cx
        shl bx, 1
        mov si, [mn_text+bx]
        mov dx, 66
.tx:
        lodsb
        test al, al
        jz .txe
        cmp al, 13
        je .txe
        cmp al, 10
        je .txe
        call con_out
        dec dx
        jnz .tx
.txe:
        mov si, msg_crlf
        call kputs
        inc cx
        jmp .it
.ite:
        mov si, mn_ask
        call kputs
        call mn_getcur
        mov [mn_cur], dx
        mov al, ' '
        call con_out
        cmp word [mn_tmo], 0xFFFF
        je .nt
        mov si, mn_time
        call kputs
        call mn_getcur
        mov [mn_curt], dx
        mov si, mn_seg                  ; «00 s»: las cifras se pintan encima
        call kputs
.nt:
        test byte [sw_flags], 2
        jnz .nk
        mov si, msg_crlf
        call kputs
        mov dx, 0x1800
        call mn_setcur
        mov si, mn_keys
        call kputs
        call mn_getcur
        sub dl, 2
        mov [mn_curf], dx
.nk:
        cmp word [mn_tmo], 0xFFFF
        je mn_showsel
        call mn_showtime
; marcar la opción elegida y poner su número tras la pregunta
mn_showsel:
        mov ah, [mn_attr]
        ror ah, 4
        and ah, 0x7F
        call mn_hl
        mov al, [mn_sel]
        add al, '1'
        mov dx, [mn_cur]
        ; AL en la posición DX (solo en la pantalla), y el cursor tras la
        ; pregunta
mn_at:
        call mn_setcur
        push bx
        push bp
        mov ah, 0x0E
        mov bx, 0x0007
        int 0x10
        pop bp
        pop bx
        mov dx, [mn_cur]
mn_setcur:
        push ax
        push bx
        push bp
        mov ah, 2
        xor bh, bh
        int 0x10
        pop bp
        pop bx
        pop ax
        ret
mn_getcur:
        push ax
        push bx
        push cx
        push bp
        mov ah, 3
        xor bh, bh
        int 0x10
        pop bp
        pop cx
        pop bx
        pop ax
        ret
mn_showtime:
        mov ax, [mn_tmo]
        mov bl, 10
        div bl
        push ax
        add al, '0'
        mov dx, [mn_curt]
        call mn_at
        pop ax
        mov al, ah
        add al, '0'
        mov dx, [mn_curt]
        inc dl
        jmp mn_at
mn_showf8:
        mov al, 'N'
        cmp byte [bm_want], 0
        je .n
        mov al, 'S'
.n:
        mov dx, [mn_curf]
        jmp mn_at
; AH = atributo para la fila de la opción mn_sel
mn_hl:
        push es
        push di
        push cx
        imul di, [mn_sel], 160
        add di, MN_ROW * 160 + 2 * 2 + 1
        mov cx, 0xB800
        mov es, cx
        mov cx, 76
.l:
        mov [es:di], ah
        add di, 2
        loop .l
        pop cx
        pop di
        pop es
        ret

; rehacer cfgbuf: lo común y el bloque [mn_chosen], con los INCLUDE puestos
cfg_flatten:
        push es
        mov ax, CFG_TMPSEG
        mov es, ax
        xor di, di
        mov byte [mn_act], 1
        mov si, cfgbuf
.line:
        cmp byte [si], 0
        je .end
        mov bp, si
        call cfg_skip
        cmp byte [si], '['
        jne .nohdr
        inc si
        mov byte [mn_act], 1
        mov bx, s_common
        call mn_same
        je .drop
        mov bx, [mn_chosen]
        call mn_same
        je .drop
        mov byte [mn_act], 0
.drop:
        mov si, bp
        call mn_eol
        mov al, 10
        call cfg_put
        jmp .line
.nohdr:
        cmp byte [mn_act], 0
        je .drop
        mov bx, k_include
        call mn_kw
        jc .copy
        mov byte [mn_depth], 0
        call cfg_incl
        jmp .drop
.copy:
        mov si, bp
.c:
        lodsb
        test al, al
        jz .ce
        call cfg_put
        cmp al, 10
        jne .c
        jmp .line
.ce:
        dec si
        mov al, 10
        call cfg_put
.end:
        mov si, [mn_chosen]         ; SET CONFIG=bloque
        cmp byte [si], 0
        je .ns
        mov si, mn_setcfg
.s1:
        lodsb
        test al, al
        jz .s2
        call cfg_put
        jmp .s1
.s2:
        mov si, [mn_chosen]
.s3:
        lodsb
        call mn_term
        je .s4
        call cfg_put
        jmp .s3
.s4:
        mov al, 10
        call cfg_put
.ns:
        xor al, al
        stosb
        mov cx, di
        push ds
        push es
        pop ds
        pop es
        xor si, si
        mov di, cfgbuf
        rep movsb
        push es
        pop ds
        pop es
        ret
cfg_put:
        cmp di, CFG_MAX - 2
        jae .r
        stosb
.r:
        ret
; las líneas del bloque BX (INCLUDE=), con sus propios INCLUDE
cfg_incl:
        cmp byte [mn_depth], 4
        jae .r
        inc byte [mn_depth]
        push si
        push bp
        call blk_find
        jc .x
.line:
        cmp byte [si], 0
        je .x
        mov bp, si
        call cfg_skip
        cmp byte [si], '['
        je .x
        mov bx, k_include
        call mn_kw
        jc .copy
        call cfg_incl
        mov si, bp
        call mn_eol
        jmp .line
.copy:
        mov si, bp
.c:
        lodsb
        test al, al
        jz .x0
        call cfg_put
        cmp al, 10
        jne .c
        jmp .line
.x0:
        mov al, 10
        call cfg_put
.x:
        pop bp
        pop si
        dec byte [mn_depth]
.r:
        ret

; ---- textos y variables del menú ----
s_menu      db "MENU", 0
s_common    db "COMMON", 0
s_none      db 0
k_submenu   db "SUBMENU", 0
k_menucolor db "MENUCOLOR", 0
mn_setcfg   db "SET CONFIG=", 0
mn_title    db 13, 10, "  Men", 0xA3, " de arranque de Hispa-DOS", 13, 10
            db "  ", 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD
            db 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 13, 10, 13, 10, 0
mn_ind      db "    ", 0
mn_dot      db ". ", 0
mn_ask      db 13, 10, "  Elija una opci", 0xA2, "n (pulse su n", 0xA3, "mero): ", 0
mn_time     db "    Sin tocar nada, la marcada en: ", 0
mn_seg      db "00 s", 0
mn_keys     db "F5=Arranque limpio   F8=Men", 0xA3, " paso a paso [N]", 0
bm_want     db 0                    ; F8: enseñar el menú paso a paso
mn_act      db 0
mn_depth    db 0
mn_attr     db 0
mn_n        dw 0
mn_sel      dw 0
mn_def      dw 0
mn_tmo      dw 0
mn_t0       dw 0
mn_blk      dw 0
mn_chosen   dw 0
mn_hops     db 0
mn_cur      dw 0
mn_curt     dw 0
mn_curf     dw 0
mn_name     times MN_MAX dw 0
mn_text     times MN_MAX dw 0
mn_type     times MN_MAX db 0

; ---- menú F8 (solo al arrancar: en .init) ----
boot_menu:
        ; líneas de CONFIG.SYS que se muestran (ni vacías, ni REM, ni secciones)
        xor cx, cx                  ; elementos
        mov si, cfgbuf
        mov word [bm_num], 0
.scan:
        cmp byte [si], 0
        je .sd
        inc word [bm_num]
        push si
        call cfg_skip
        mov al, [si]
        cmp al, 13
        je .skip
        cmp al, 10
        je .skip
        cmp al, ';'
        je .skip
        cmp al, '['
        je .skip
        mov eax, [si]
        and eax, 0x00DFDFDF
        cmp eax, 'REM'
        je .skip
        cmp cx, MAXIT - 1
        jae .skip
        cmp word [bm_num], MAXCL
        jae .skip
        mov bx, cx
        shl bx, 1
        mov [bm_off+bx], si
        mov ax, [bm_num]
        mov [bm_line+bx], ax
        inc cx
.skip:
        pop si
.eol:
        lodsb
        test al, al
        jz .sd0
        cmp al, 10
        jne .eol
        jmp .scan
.sd0:
        dec si
.sd:
        mov [bm_n], cx              ; + AUTOEXEC.BAT al final
        mov word [bm_sel], 0
        mov ax, 0x0003
        int 0x10
        mov ah, 1                   ; sin cursor
        mov cx, 0x2000
        int 0x10
.draw:
        call bm_draw
.espera:                            ; preguntar antes de leer (INT 16h 01h): la
        mov ah, 1                   ; espera de INT 16h 00h no vuelve nunca con
        int 0x16                    ; el teclado USB del CSM de Apple (MacBook
        jz .espera                  ; Air 2012: el menú F8 se quedaba sin teclado)
        xor ah, ah
        int 0x16
        cmp ah, 0x48
        je .up
        cmp ah, 0x50
        je .down
        cmp al, ' '
        je .toggle
        cmp al, 13
        je .go
        cmp ah, 0x3F                ; F5: limpio
        je .clean
        cmp al, 27                  ; Esc: normal (todo activado)
        je .normal
        jmp .draw
.up:
        cmp word [bm_sel], 0
        je .draw
        dec word [bm_sel]
        jmp .draw
.down:
        mov ax, [bm_sel]
        cmp ax, [bm_n]
        jae .draw
        inc word [bm_sel]
        jmp .draw
.toggle:
        mov bx, [bm_sel]
        cmp bx, [bm_n]
        je .ta
        shl bx, 1
        mov bx, [bm_line+bx]
        xor byte [cfg_dis+bx], 1
        jmp .draw
.ta:
        ; AUTOEXEC.BAT: sí -> no -> paso a paso (2: el intérprete pregunta
        ; cada línea, como en MS-DOS 6.22) -> sí
        inc byte [bm_noauto]
        cmp byte [bm_noauto], 3
        jb .draw
        mov byte [bm_noauto], 0
        jmp .draw
.clean:
        mov byte [boot_clean], 1
        call no_autoexec
        jmp .end
.normal:
        push di
        push es
        push ds
        pop es
        mov di, cfg_dis
        mov cx, MAXCL
        xor al, al
        rep stosb
        pop es
        pop di
        mov byte [bm_noauto], 0
.go:
        cmp byte [bm_noauto], 1
        jb .end
        ja .step
        call no_autoexec
        jmp .end
.step:
        ; paso a paso: " /Y" en la línea del intérprete (como /D)
        movzx bx, byte [shell_tail]
        cmp bx, 120
        ja .end
        mov dword [shell_tail+1+bx], 0x0D592F20     ; " /Y", CR
        add byte [shell_tail], 3
.end:
        mov ax, 0x0003
        int 0x10
        cmp byte [boot_clean], 0
        je .r
        mov si, msg_clean
        call kputs
.r:
        ret

; dibujar el menú directamente en la memoria de vídeo
BM_TITLE    equ 0x4E                ; amarillo sobre rojo
BM_TEXT     equ 0x07
BM_ON       equ 0x0F
BM_OFF      equ 0x08
BM_HEAD     equ 0x0E
BM_SEL      equ 0x1F
BM_INFO     equ 0x0B
BM_KEYS     equ 0x70
bm_draw:
        push es
        mov ax, 0xB800
        mov es, ax
        ; fondo
        xor di, di
        mov cx, 80*25
        mov ax, (BM_TEXT << 8) | ' '
        rep stosw
        ; título
        xor di, di
        mov cx, 80
        mov ax, (BM_TITLE << 8) | ' '
        rep stosw
        mov di, 2
        mov ah, BM_TITLE
        mov si, bm_t1
        call bm_puts
        ; cabeceras
        mov di, (2*80 + 2) * 2
        mov ah, BM_HEAD
        mov si, bm_hcfg
        call bm_puts
        mov di, (2*80 + 56) * 2
        mov si, bm_hmem
        call bm_puts
        ; panel derecho: memoria
        mov di, (4*80 + 56) * 2
        mov ah, BM_TEXT
        mov si, bm_conv
        call bm_puts
        int 0x12
        movzx eax, ax
        mov di, (4*80 + 69) * 2
        call bm_kb
        mov di, (5*80 + 56) * 2
        mov si, bm_ext
        call bm_puts
        call bm_extkb
        mov di, (5*80 + 69) * 2
        call bm_kb
        mov di, (6*80 + 56) * 2
        mov si, bm_upp
        call bm_puts
        xor eax, eax
        mov di, (6*80 + 69) * 2
        call bm_kb
        ; línea vertical
        mov di, (2*80 + 53) * 2
        mov cx, 21
.vl:
        mov word [es:di], (BM_OFF << 8) | 0xB3
        add di, 160
        loop .vl
        ; elementos
        xor cx, cx
        mov word [bm_count], 0
.it:
        cmp cx, [bm_n]
        ja .ite
        mov ax, cx
        add ax, 4
        cmp cx, [bm_n]
        jne .row
        inc ax                      ; AUTOEXEC.BAT: una fila más abajo
        push ax
        mov di, ax
        dec di
        imul di, di, 160
        add di, 4
        push cx
        mov ah, BM_HEAD
        mov si, bm_hauto
        call bm_puts
        pop cx
        pop ax
.row:
        imul di, ax, 160
        add di, 4
        ; activado / desactivado
        mov bl, 1
        cmp cx, [bm_n]
        je .ia
        mov bx, cx
        shl bx, 1
        mov bx, [bm_line+bx]
        mov bl, [cfg_dis+bx]
        xor bl, 1
        jmp .ib
.ia:
        mov bl, [bm_noauto]
        xor bl, 1                   ; (paso a paso: 3, sale «?»)
.ib:
        mov ah, BM_ON
        test bl, bl
        jnz .ic
        mov ah, BM_OFF
.ic:
        test bl, bl
        jz .id
        inc word [bm_count]
.id:
        cmp cx, [bm_sel]
        jne .ie
        mov ah, BM_SEL
        ; barra de selección
        push di
        push cx
        push ax
        sub di, 2
        mov cx, 50
        mov al, ' '
        rep stosw
        pop ax
        pop cx
        pop di
.ie:
        mov al, '['
        stosw
        mov al, 0xFE                ; ■
        cmp bl, 3
        jne .ig
        mov al, '?'                 ; AUTOEXEC.BAT paso a paso
.ig:
        test bl, bl
        jnz .if
        mov al, ' '
.if:
        stosw
        mov al, ']'
        stosw
        mov al, ' '
        stosw
        ; texto
        push cx
        cmp cx, [bm_n]
        je .ta
        mov bx, cx
        shl bx, 1
        mov si, [bm_off+bx]
        mov cx, 45
.tl:
        mov al, [si]
        cmp al, 13
        je .tle
        cmp al, 10
        je .tle
        test al, al
        jz .tle
        cmp al, 9
        jne .tc
        mov al, ' '
.tc:
        stosw
        inc si
        loop .tl
.tle:
        pop cx
        jmp .nx
.ta:
        mov si, bm_tauto
        call bm_puts
        pop cx
.nx:
        inc cx
        jmp .it
.ite:
        ; descripción de la línea elegida
        mov di, (9*80 + 56) * 2
        mov ah, BM_HEAD
        mov si, bm_hdesc
        call bm_puts
        call bm_desc                ; SI = descripción
        mov di, (11*80 + 56) * 2
        mov ah, BM_INFO
        call bm_wrap
        ; resumen
        mov di, (22*80 + 2) * 2
        mov ah, 0x0A
        mov si, bm_s1
        call bm_puts
        mov ax, [bm_count]
        call bm_2dig
        mov si, bm_s2
        call bm_puts
        mov ax, [bm_n]
        inc ax
        call bm_2dig
        mov si, bm_s3
        call bm_puts
        ; teclas
        mov di, 24*160
        mov cx, 80
        mov ax, (BM_KEYS << 8) | ' '
        rep stosw
        mov di, 24*160 + 2
        mov ah, BM_KEYS
        mov si, bm_keys
        call bm_puts
        pop es
        ret

; AX = número (hasta 99) -> ES:DI en verde
bm_2dig:
        mov bl, 10
        div bl
        test al, al
        jz .u
        push ax
        add al, '0'
        mov ah, 0x0A
        stosw
        pop ax
.u:
        mov al, ah
        add al, '0'
        mov ah, 0x0A
        stosw
        ret

; SI = texto (0) -> ES:DI con atributo AH
bm_puts:
        lodsb
        test al, al
        jz .r
        stosw
        jmp bm_puts
.r:
        ret
; SI = texto -> líneas de 23 columnas desde ES:DI (columna 56)
bm_wrap:
        mov cx, 23
.l:
        lodsb
        test al, al
        jz .r
        cmp al, '|'                 ; salto de línea
        je .nl
        stosw
        loop .l
.nl:
        add di, 160 - 46
        add di, cx
        add di, cx
        cmp byte [si], '|'          ; línea llena justo antes de un salto
        jne bm_wrap
        cmp cx, 0
        jne bm_wrap
        inc si
        jmp bm_wrap
.r:
        ret

; EAX KB -> "31.552 KB" alineado a la derecha (8 columnas) en ES:DI
bm_kb:
        push ebx
        push ecx
        push edx
        push si
        mov si, bm_num_e
        mov ebx, 10
        xor cl, cl
.d:
        xor edx, edx
        div ebx
        cmp cl, 3
        jne .nc
        dec si
        mov byte [si], '.'
        xor cl, cl
.nc:
        add dl, '0'
        dec si
        mov [si], dl
        inc cl
        test eax, eax
        jnz .d
        ; relleno
        mov cx, bm_num_e
        sub cx, si
        neg cx
        add cx, 7
        jle .p
        mov ax, (BM_TEXT << 8) | ' '
        rep stosw
.p:
        mov ah, BM_ON
        call bm_puts
        mov ah, BM_TEXT
        mov si, bm_kbs
        call bm_puts
        pop si
        pop edx
        pop ecx
        pop ebx
        ret

; memoria extendida de la BIOS (KB) -> EAX
bm_extkb:
        push ebx
        push ecx
        push edx
        mov ax, 0xE801
        int 0x15
        jc .old
        test ax, ax
        jnz .e
        mov ax, cx
        mov bx, dx
.e:
        movzx eax, ax
        movzx ebx, bx
        shl ebx, 6
        add eax, ebx
        jmp .r
.old:
        mov ah, 0x88
        int 0x15
        movzx eax, ax
.r:
        pop edx
        pop ecx
        pop ebx
        ret

; descripción de la línea elegida -> SI
bm_desc:
        push es
        push di
        push ds
        pop es
        call .d
        pop di
        pop es
        ret
.d:
        mov bx, [bm_sel]
        cmp bx, [bm_n]
        jne .c
        mov si, d_auto
        ret
.c:
        shl bx, 1
        mov si, [bm_off+bx]
        call cfg_skip
        ; palabra clave en mayúsculas en bm_key (8)
        mov di, bm_key
        mov cx, 8
.k:
        mov al, [si]
        cmp al, 'a'
        jb .k1
        cmp al, 'z'
        ja .k1
        sub al, 32
.k1:
        mov [di], al
        inc si
        inc di
        loop .k
        mov bx, d_tab
.f:
        mov si, [bx]
        test si, si
        jz .other
        mov di, bm_key
        mov cx, [bx+2]
        push si
        repe cmpsb
        pop si
        je .hit
        add bx, 6
        jmp .f
.hit:
        mov si, [bx+4]
        cmp si, d_device
        jne .r
        call bm_drvdesc
.r:
        ret
.other:
        mov si, d_other
        ret

; DEVICE=: según el nombre del driver
bm_drvdesc:
        mov bx, [bm_sel]
        shl bx, 1
        mov si, [bm_off+bx]
.l:
        mov al, [si]
        cmp al, 13
        je .gen
        test al, al
        jz .gen
        mov eax, [si]
        and eax, 0xDFDFDFDF
        cmp eax, 'HSPX'
        je .xms
        cmp eax, 'HSPC'
        je .cd
        cmp eax, 'HSPU'
        je .usb
        cmp eax, 'HSPR'
        je .ram
        inc si
        jmp .l
.xms:
        mov si, d_xms
        ret
.cd:
        mov si, d_cd
        ret
.usb:
        mov si, d_usb
        ret
.ram:
        mov si, d_ram
        ret
.gen:
        mov si, d_device
        ret
init_end:
        section .text

; una línea de CONFIG.SYS en cfgl
config_line:
        mov si, cfgl
        call cfg_skip
        mov al, [si]
        cmp al, 13
        je .r
        cmp al, ';'
        je .r
        cmp al, '['
        je .section
        cmp byte [cfg_inmenu], 0
        jne .r
        ; palabra clave
        mov di, cfg_key
        mov cx, 15
.k:
        mov al, [si]
        cmp al, '='
        je .ke
        cmp al, ' '
        je .ke
        cmp al, 9
        je .ke
        cmp al, 13
        je .ke
        cmp al, 'a'
        jb .k1
        cmp al, 'z'
        ja .k1
        sub al, 32
.k1:
        mov [di], al
        inc di
        inc si
        loop .k
.ke:
        mov byte [di], 0
        call cfg_skip
        cmp byte [si], '='
        jne .nv
        inc si
.nv:
        call cfg_skip
        mov [cfg_val], si
        ; buscar en la tabla
        mov bx, cfg_cmds
.find:
        mov di, [bx]
        test di, di
        jz .unk
        push si
        mov si, cfg_key
.c:
        mov al, [si]
        cmp al, [di]
        jne .n
        test al, al
        jz .hit
        inc si
        inc di
        jmp .c
.n:
        pop si
        add bx, 4
        jmp .find
.hit:
        pop si
        jmp [bx+2]
.unk:
        mov si, msg_cfgunk
        call kputs
        call cfg_lineerr
.r:
        ret
.section:
        ; (solo en un CONFIG.SYS con bloques y sin [menu]: si hay menú,
        ; cfg_menu ya ha dejado solo las líneas de la opción elegida)
        mov byte [cfg_inmenu], 0
        cmp dword [si+1], 'MENU'
        je .menu
        cmp dword [si+1], 'menu'
        jne .r
.menu:
        mov byte [cfg_inmenu], 1
        ret

cfg_skip:
        cmp byte [si], ' '
        je .s
        cmp byte [si], 9
        jne .r
.s:
        inc si
        jmp cfg_skip
.r:
        ret

cfg_lineerr:
        mov si, msg_cfgline
        call kputs
        movzx eax, word [cfg_line]
        call kputnum
        mov si, msg_crlf
        jmp kputs

; EAX -> decimal por la consola
kputnum:
        push eax
        push ebx
        push edx
        push cx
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
        call con_out
        loop .p
        pop cx
        pop edx
        pop ebx
        pop eax
        ret

        section .low
cfg_cmds:
        dw k_device, cfg_device
        dw k_devhigh, cfg_device
        dw k_install, cfg_install
        dw k_insthigh, cfg_install
        dw k_shell, cfg_shell
        dw k_set, cfg_set
        dw k_lastdrive, cfg_lastdrive
        dw k_rem, cfg_ignore
        dw k_files, cfg_ignore
        dw k_buffers, cfg_ignore
        dw k_stacks, cfg_ignore
        dw k_fcbs, cfg_ignore
        dw k_break, cfg_ignore
        dw k_dos, cfg_ignore
        dw k_country, cfg_ignore
        dw k_numlock, cfg_numlock
        dw k_switches, cfg_ignore
        dw k_menuitem, cfg_ignore
        dw k_menudef, cfg_ignore
        dw k_include, cfg_ignore
        dw k_letras, cfg_ignore
        dw 0, 0
k_device    db "DEVICE", 0
k_devhigh   db "DEVICEHIGH", 0
k_install   db "INSTALL", 0
k_insthigh  db "INSTALLHIGH", 0
k_shell     db "SHELL", 0
k_set       db "SET", 0
k_lastdrive db "LASTDRIVE", 0
k_rem       db "REM", 0
k_files     db "FILES", 0
k_buffers   db "BUFFERS", 0
k_stacks    db "STACKS", 0
k_fcbs      db "FCBS", 0
k_break     db "BREAK", 0
k_dos       db "DOS", 0
k_country   db "COUNTRY", 0
k_numlock   db "NUMLOCK", 0
k_switches  db "SWITCHES", 0
k_menuitem  db "MENUITEM", 0
k_menudef   db "MENUDEFAULT", 0
k_include   db "INCLUDE", 0
k_letras    db "LETRAS", 0
        section .text

cfg_ignore:
        ret

cfg_lastdrive:
        mov si, [cfg_val]
        mov al, [si]
        and al, 0xDF
        sub al, 'A' - 1
        cmp al, 1
        jb .r
        cmp al, 26
        ja .r
        mov [lastdrive], al
.r:
        ret

; NUMLOCK=ON|OFF: Bloq Num al arrancar (la BIOS enciende la luz en la
; siguiente llamada a INT 16h)
cfg_numlock:
        mov si, [cfg_val]
        mov al, [si+1]
        and al, 0xDF
        push es
        push word 0x40
        pop es
        cmp al, 'N'                 ; ON
        jne .off
        or byte [es:0x17], 0x20
        jmp .r
.off:
        cmp al, 'F'                 ; OFF
        jne .r
        and byte [es:0x17], 0xDF
.r:
        pop es
        ret

; SET NOMBRE=valor -> setbuf
cfg_set:
        mov si, [cfg_val]
        mov di, [set_end]
        test di, di
        jnz .h
        mov di, setbuf
.h:
        mov bx, di
.n:
        lodsb
        cmp al, 13
        je .bad
        cmp al, '='
        je .eq
        cmp al, 'a'
        jb .n1
        cmp al, 'z'
        ja .n1
        sub al, 32
.n1:
        cmp di, setbuf + SET_MAX - 2
        jae .bad
        mov [cs:di], al
        inc di
        jmp .n
.eq:
        mov byte [cs:di], '='
        inc di
.v:
        lodsb
        cmp al, 13
        je .ve
        cmp di, setbuf + SET_MAX - 2
        jae .bad
        mov [cs:di], al
        inc di
        jmp .v
.ve:
        mov byte [cs:di], 0
        inc di
        mov [set_end], di
        ret
.bad:
        mov [set_end], bx
        ret

; SHELL=ruta argumentos
cfg_shell:
        mov si, [cfg_val]
        mov di, shell_path
        mov cx, 63
.p:
        lodsb
        cmp al, ' '
        je .pe
        cmp al, 13
        je .pe0
        mov [di], al
        inc di
        loop .p
.pe0:
        dec si
.pe:
        mov byte [di], 0
        ; argumentos
        mov di, shell_tail + 1
        xor cx, cx
.a:
        lodsb
        cmp al, 13
        je .ae
        cmp cx, 120
        jae .a
        mov [di], al
        inc di
        inc cx
        jmp .a
.ae:
        cmp cx, 0
        je .noargs
        ; DOS pasa la cola con un espacio delante
        mov byte [di], 13
        mov [shell_tail], cl
        ret
.noargs:
        mov byte [shell_tail], 0
        mov byte [shell_tail+1], 13
        ret

; INSTALL=programa argumentos -> se ejecutan tras los drivers
cfg_install:
        mov si, [cfg_val]
        mov di, [inst_end]
        test di, di
        jnz .h
        mov di, instbuf
.h:
.c:
        lodsb
        cmp al, 13
        je .e
        cmp di, instbuf + INST_MAX - 2
        jae .e
        mov [cs:di], al
        inc di
        jmp .c
.e:
        mov byte [cs:di], 0
        inc di
        mov [inst_end], di
        ret

; DEVICE=ruta argumentos. DEVICEHIGH: lo mismo, pero en la memoria superior
; si la hay y el controlador cabe.
cfg_device:
        mov byte [dh_on], 0
        cmp byte [cfg_key+6], 'H'
        jne .go
        cmp word [umb_first], 0
        je .go
        mov byte [dh_on], 1
        mov al, 1
        call umb_setlink
        mov byte [alloc_strat], 0x40
.go:
        call cfg_device_do
        cmp byte [dh_on], 0
        je .r
        mov al, [alloc_strat]       ; 40h: se cargó arriba
        push ax
        mov byte [alloc_strat], 0
        xor al, al
        call umb_setlink
        pop ax
        cmp al, 0x40
        jne .r
        cmp byte [ld_ok], 0
        jne .r
        jmp cfg_device_do           ; arriba no ha podido instalarse: abajo
.r:
        ret
cfg_device_do:
        mov byte [ld_ok], 0
        mov si, [cfg_val]
        mov di, dpath
        mov cx, 79
.p:
        lodsb
        cmp al, ' '
        je .pe
        cmp al, 13
        je .pe
        cmp al, 9
        je .pe
        mov [di], al
        inc di
        loop .p
.pe:
        mov byte [di], 0
        push ds
        pop es
        mov si, dpath
        call open_path
        jc .missing
        mov byte [di+SFT_REF], 0
        cmp byte [di+SFT_TYPE], T_FILE
        jne .missing
        mov eax, [di+SFT_SIZE]
        cmp eax, 0xFFF0
        ja .missing
        mov [ld_size], ax
        ; memoria: el bloque libre más grande
        mov bx, 0xFFFF
        call mcb_alloc
        cmp byte [alloc_strat], 0x40
        jne .al2
        mov ax, [ld_size]           ; DEVICEHIGH: ¿cabe arriba?
        shr ax, 4
        add ax, 2
        cmp bx, ax
        jae .al2
        mov byte [alloc_strat], 0
        mov bx, 0xFFFF
        call mcb_alloc
.al2:
        call mcb_alloc
        jc .missing
        mov [ld_seg], ax
        mov [ld_paras], bx
        push es
        dec ax
        mov es, ax
        mov word [es:1], 8
        ; nombre del bloque = nombre del fichero
        push di
        mov di, 8
        mov cx, 8
        xor al, al
        rep stosb
        pop di
        mov si, dpath
        mov bx, si
.bn:
        lodsb
        test al, al
        jz .bne
        cmp al, '\'
        je .bs
        cmp al, ':'
        jne .bn
.bs:
        mov bx, si
        jmp .bn
.bne:
        mov si, bx
        mov di, 8
.bc:
        lodsb
        test al, al
        jz .bce
        cmp al, '.'
        je .bce
        cmp di, 16
        jae .bce
        mov [es:di], al
        inc di
        jmp .bc
.bce:
        pop es
        ; leer el fichero
        push ds
        pop es
        mov si, dpath
        call open_path
        mov byte [di+SFT_REF], 0
        mov es, [ld_seg]
        xor bx, bx
        mov cx, [ld_size]
        call file_read
        ; ¿formato MZ?
        mov es, [ld_seg]
        mov ax, [ld_seg]
        mov [ld_img], ax
        cmp word [es:0], 'MZ'
        jne .raw
        mov ax, [es:8]
        add ax, [ld_seg]
        mov [ld_img], ax
        mov cx, [es:6]
        mov si, [es:0x18]
.rl:
        jcxz .raw
        push es
        mov bx, [es:si]
        mov ax, [es:si+2]
        add ax, [ld_img]
        mov es, ax
        mov ax, [ld_img]
        add [es:bx], ax
        pop es
        add si, 4
        dec cx
        jmp .rl
.raw:
        ; inicializar cada driver del fichero
        mov ax, [ld_seg]
        add ax, [ld_paras]
        mov [ld_end], ax
        mov word [ld_used], 0
        mov word [dc_hdr], 0
        mov ax, [ld_img]
        mov [dc_hdr+2], ax
.drv:
        les di, [dc_hdr]
        mov ax, [es:di]
        mov [ld_next], ax
        ; petición INIT
        call dreq_zero
        mov byte [dreq], 0x17
        mov byte [dreq+2], 0
        mov word [dreq+0x0E], 0
        mov ax, [ld_end]
        mov [dreq+0x10], ax
        mov ax, [cfg_val]
        mov [dreq+0x12], ax
        mov [dreq+0x14], ds
        push es
        push di
        push bx
        les di, [dc_hdr]
        call ext_slot               ; [LETRAS] la letra que le va a tocar
        mov al, bl
        ; la letra pedida para el CD (LETRAS=CD:) está ocupada: se avisa
        test word [es:di+4], 0x8000
        jnz .lok
        call es_hspcd
        jne .lok
        cmp byte [uni_modo], 0
        jne .lok
        mov ah, [cd_base]
        test ah, ah
        jz .lok
        cmp ah, al
        je .lok
        add ah, 'A'
        mov [msg_letocu_a], ah
        mov ah, al
        add ah, 'A'
        mov [msg_letocu_b], ah
        push si
        push ax
        mov si, msg_letocu
        call kputs
        pop ax
        pop si
.lok:
        pop bx
        pop di
        pop es
        mov [dreq+0x16], al
        push dword [dc_hdr]         ; (su INIT puede llamar a otro driver,
        call dev_call               ; como NE2000.DOS a PROTMAN$ por IOCTL)
        pop dword [dc_hdr]
        test word [dreq+3], 0x8000
        jnz .initerr
        ; memoria usada hasta la dirección de corte
        mov ax, [dreq+0x0E]
        add ax, 15
        shr ax, 4
        add ax, [dreq+0x10]
        sub ax, [ld_seg]
        jbe .decline
        cmp ax, [ld_paras]
        ja .initerr
        cmp ax, [ld_used]
        jbe .nu
        mov [ld_used], ax
.nu:
        les di, [dc_hdr]
        test word [es:di+4], 0x8000
        jz .block
        ; carácter: enlazar tras NUL
        mov eax, [dev_nul]
        mov [es:di], eax
        mov eax, [dc_hdr]
        mov [dev_nul], eax
        cmp dword [es:di+10], 'CON '
        jne .nc
        mov [con_hdr], eax
.nc:
        test word [es:di+4], 0x0008
        jz .nextdrv
        mov [lol+8], eax
        jmp .nextdrv
.block:
        mov dword [es:di], 0xFFFFFFFF
        movzx cx, byte [dreq+0x0D]
        les si, [dreq+0x12]
.unit:
        jcxz .bdone
        movzx bx, byte [ext_count]
        cmp bx, 4
        jae .bdone
        imul bx, bx, 9
        add bx, ext_tab
        mov eax, [dc_hdr]
        mov [bx], eax
        mov al, [dreq+0x0D]
        sub al, cl
        mov [bx+4], al
        mov ax, [es:si]
        mov [bx+5], ax
        mov [bx+7], es
        inc byte [ext_count]
        add si, 2
        dec cx
        jmp .unit
.bdone:
        call drives_ext
.nextdrv:
        mov ax, [ld_next]
        cmp ax, 0xFFFF
        je .fin
        mov [dc_hdr], ax
        jmp .drv
.fin:
        ; dejar solo la memoria que el driver necesita
        mov byte [ld_ok], 1
        mov es, [ld_seg]
        mov bx, [ld_used]
        call mcb_resize
        ret
.decline:
        ; el driver no quiere quedarse residente: se descarga sin mensaje
        cmp word [ld_used], 0
        jne .fin
        ; Con DEVICEHIGH solo se vuelve a probar abajo si el controlador
        ; dice que lo que le falta es memoria (bit 9, «ocupado», en el
        ; estado de INIT: lo ponen los de Hispa-DOS). Si no se queda porque
        ; no encuentra su aparato, cargarlo otra vez solo repetiría sus
        ; mensajes.
        test word [dreq+3], 0x0200
        jnz .dfree
        mov byte [ld_ok], 1
.dfree:
        mov es, [ld_seg]
        call mcb_free
        ret
.initerr:
        mov es, [ld_seg]
        call mcb_free
        mov si, msg_drverr
        call kputs
        mov si, dpath
        call kputs
        mov si, msg_crlf
        jmp kputs
.missing:
        mov byte [ld_ok], 1
        mov si, msg_missing
        call kputs
        mov si, dpath
        call kputs
        mov si, msg_crlf
        call kputs
        jmp cfg_lineerr

; entorno inicial: COMSPEC, PATH y PROMPT (si CONFIG.SYS no los fija) + SET
build_root_env:
        mov es, [root_psp]
        push es
        mov es, [es:0x2C]
        call mcb_free
        pop es
        mov bx, (ENV_ROOT + 15) / 16
        call mcb_alloc
        jc .r
        mov es, [root_psp]
        mov [es:0x2C], ax
        push ax
        dec ax
        mov es, ax
        mov ax, [root_psp]
        mov [es:1], ax
        pop es
        xor di, di
        mov si, s_comspec
        call .str
        mov si, shell_path
        call .strz
        mov si, s_path
        call .has
        jnc .np
        mov si, s_path
        call .str
        mov al, [cur_drive]
        add al, 'A'
        stosb
        mov ax, '\:'
        xchg al, ah
        stosw
        xor al, al
        stosb
.np:
        mov si, s_prompt
        call .has
        jnc .npr
        mov si, s_prompt
        call .str
        mov si, s_pg
        call .strz
.npr:
        ; [LETRAS] ARRANQUE=X: la unidad de la que se arrancó (la memoria
        ; USB puede ser la X:): %ARRANQUE%\HISPADOS en AUTOEXEC.BAT
        mov si, s_arranque
        call .has
        jnc .narr
        mov si, s_arranque
        call .str
        mov al, [boot_letter]
        add al, 'A'
        mov ah, ':'
        stosw
        xor al, al
        stosb
.narr:
        ; variables de SET
        mov si, setbuf
.sv:
        cmp si, [set_end]
        jae .end
        call .strzh
        jmp .sv
.end:
        xor al, al
        stosb
.r:
        push ds
        pop es
        ret
; copiar SI sin el cero final / con el cero final
.str:
        lodsb
        test al, al
        jz .sr
        stosb
        jmp .str
.sr:
        ret
.strz:
        lodsb
        stosb
        test al, al
        jnz .strz
        ret
.strzh:                             ; (de setbuf: con el código, CS:)
        cs lodsb
        stosb
        test al, al
        jnz .strzh
        ret
; ¿setbuf define la variable SI (con "=")? CF=0 si sí
.has:
        push di
        mov bx, setbuf
.hl:
        cmp bx, [set_end]
        jae .hno
        push si
        mov di, bx
.hc:
        mov al, [si]
        test al, al
        jz .hyes
        cmp al, [cs:di]
        jne .hn
        inc si
        inc di
        jmp .hc
.hn:
        pop si
.hs:
        inc bx
        cmp byte [cs:bx-1], 0
        jne .hs
        jmp .hl
.hyes:
        pop si
        pop di
        clc
        ret
.hno:
        pop di
        stc
        ret

; ejecutar las líneas INSTALL=
install_run:
        mov si, instbuf
.l:
        cmp si, [inst_end]
        jae .r
        ; ruta
        mov di, ipath
.p:
        cs lodsb
        test al, al
        jz .pe0
        cmp al, ' '
        je .pe
        mov [di], al
        inc di
        jmp .p
.pe0:
        dec si
.pe:
        mov byte [di], 0
        mov di, itail + 1
        xor cx, cx
        mov byte [di], ' '
        inc di
        inc cx
.a:
        cs lodsb
        test al, al
        jz .ae
        mov [di], al
        inc di
        inc cx
        jmp .a
.ae:
        mov byte [di], 13
        mov [itail], cl
        push si
        mov ax, KSEG
        mov ds, ax
        mov es, ax
        mov dx, ipath
        mov bx, inst_pb
        mov ax, 0x4B00
        int 0x21
        mov ax, KSEG
        mov ds, ax
        mov es, ax
        pop si
        jnc .l
        push si
        mov si, msg_missing
        call kputs
        mov si, ipath
        call kputs
        mov si, msg_crlf
        call kputs
        pop si
        jmp .l
.r:
        ret

; AL = unidad -> cur_drv = copia de su entrada (sin montarla); CF si no existe
select_raw:
        cmp al, NDRV
        jae .bad
        push cx
        push si
        push di
        push es
        movzx si, al
        imul si, si, DRV_LEN
        add si, drv_tab
        test byte [si+D_FLAGS], DF_EXISTS
        jz .badp
        push ds
        pop es
        mov di, cur_drv
        mov cx, DRV_LEN/2
        rep movsw
        mov [sel_drv], al
        pop es
        pop di
        pop si
        pop cx
        clc
        ret
.badp:
        pop es
        pop di
        pop si
        pop cx
.bad:
        stc
        ret

; AL = unidad -> seleccionada y montada; CF si no tiene sistema de ficheros
select_drive:
        mov byte [io_nrdy], 0
        call select_raw
        jc .r
        call media_check            ; ¿han cambiado el disco?
        test byte [cur_drv+D_FLAGS], DF_MOUNTED
        jnz .ok
        call mount
        jc .r
.ok:
        clc
.r:
        ret

; ¿ha cambiado el disco de la unidad seleccionada (extraíble y montada)?
; Disqueteras: INT 13h AH=16h. Drivers: petición «media check» (orden 1).
; Si ha cambiado: se desmonta, se vacían las cachés y la carpeta actual de la
; unidad vuelve a la raíz; el siguiente acceso la monta otra vez.
media_check:
        test byte [cur_drv+D_FLAGS], DF_MOUNTED
        jz .r
        test byte [cur_drv+D_FLAGS], DF_FIXED
        jnz .r
        pushad
        push es
        test byte [cur_drv+D_FLAGS], DF_DRIVER
        jnz .drv
        mov dl, [cur_drv+D_BIOS]
        mov ah, 0x16
        push ds
        call KSEG:l_int13
        pop ds
        cmp ah, 6                   ; «cambiado»
        je .changed
        jmp .done
.drv:
        call dreq_zero
        mov byte [dreq], 0x13
        mov al, [cur_drv+D_UNIT]
        mov [dreq+1], al
        mov byte [dreq+2], 1        ; media check
        mov al, [cur_drv+D_MEDIA]
        mov [dreq+0x0D], al
        mov eax, [cur_drv+D_DRVHDR]
        mov [dc_hdr], eax
        call dev_call
        test word [dreq+3], 0x8000
        jnz .done
        cmp byte [dreq+0x0E], 1     ; FFh cambiado, 0 no se sabe, 1 igual
        je .done
        cmp byte [dreq+0x0E], 0     ; «no se sabe», como en MS-DOS: cambiado
        jne .bb                     ; si no hay nada a medio escribir (SRDISK
        cmp byte [fat_dirty], 0     ; lo dice así al cambiar de tamaño)
        jne .done
.bb:
        ; cambiado: como en MS-DOS, se le piden las medidas del disco nuevo
        ; (orden 2, BUILD BPB; con el búfer de sector) y se apunta la BPB que da
        mov byte [dreq+2], 2
        mov word [dreq+0x0E], secbuf
        mov [dreq+0x10], ds
        mov dword [cache_lba], 0xFFFFFFFF
        call dev_call
        test word [dreq+3], 0x8000
        jnz .changed
        mov eax, [dreq+0x12]
        test eax, eax
        jz .changed
        mov [cur_drv+D_BPBPTR], eax
.changed:
        ; (auditoría 05/12/2026, K6) la FAT a medio escribir: si es de otra
        ; unidad, a su disco ya; si es de esta, se decide en .reset, cuando ya
        ; se sabe si el disco es otro (muchas disqueteras avisan sin cambio:
        ; entonces es la buena y se escribe luego, como siempre)
        mov al, [fatc_drv]
        cmp al, [sel_drv]
        je .misma
        call fat_flush
.misma:
        ; puede haber cambiado: fuera las cachés y se vuelve a leer el disco.
        ; Si el número de serie del volumen es el mismo, es el mismo disco
        ; (muchas disqueteras avisan sin haberlo cambiado): se sigue en la
        ; misma carpeta; si no, a la raíz.
        and byte [cur_drv+D_FLAGS], ~(DF_MOUNTED | DF_ISO)
        call drv_store
        mov dword [cache_lba], 0xFFFFFFFF
        mov dword [fatc_lba], 0xFFFFFFFF
        movzx di, byte [sel_drv]
        shl di, 2
        xor eax, eax
        xchg eax, [vol_ser+di]
        mov [mc_old], eax
        call mount
        jc .reset
        movzx di, byte [sel_drv]
        shl di, 2
        mov eax, [mc_old]
        test eax, eax
        jz .reset
        cmp eax, [vol_ser+di]
        je .done
.reset:
        ; (K6) es otro disco (o no se ha podido montar): la FAT a medias de
        ; esta unidad es del de antes y no va a este (antes, sí)
        mov al, [fatc_drv]
        cmp al, [sel_drv]
        jne .r2
        mov byte [fat_dirty], 0
.r2:
        movzx di, byte [sel_drv]
        imul di, di, PATHLEN
        mov byte [cur_paths+di], 0  ; a la raíz
        mov al, [sel_drv]
        call cds_update
.done:
        pop es
        popad
.r:
        ret

; ---- error crítico ----
; Pregunta a INT 24h qué hacer con el error de la última E/S de disco.
; -> AL = 0 ignorar, 1 reintentar, 2 anular, 3 descartar
crit_ask:
        mov al, 3
        cmp byte [crit_on], 0       ; ya estamos en uno
        jne .r
        cmp byte [crit_off], 0      ; INT 25h/26h
        jne .r
        cmp byte [indos], 0         ; fuera de INT 21h (arranque, drivers)
        je .r
        push ax
        mov al, [sel_drv]
        cmp al, [crit_gave]         ; ya dijeron «descartar» con esta unidad
        pop ax
        je .r
        pushad
        push ds
        push es
        mov byte [crit_on], 1
        ; la pila del programa (su marco de INT 21h) para llamar a INT 24h;
        ; 0 si esta llamada ya se atiende sobre la pila del llamante
        xor eax, eax
        cmp word [F_OWN], 0
        je .nousr
        mov eax, [F_USP]
.nousr:
        mov [crit_usp], eax
        ; código de error de DOS
        mov bl, [io_derr]
        cmp byte [io_isdrv], 0
        jne .code
        mov al, [io_st]             ; estado de INT 13h
        mov bl, 2                   ; no preparada
        cmp al, 0x80
        je .code
        cmp al, 0xAA
        je .code
        cmp al, 0xC0
        je .code
        cmp byte [io_nrdy], 0       ; (20h en una disquetera)
        jne .code
        mov bl, 0                   ; protegido contra escritura
        cmp al, 0x03
        je .code
        mov bl, 15                  ; cambio de disco no válido
        cmp al, 0x06
        je .code
        mov bl, 8                   ; sector no encontrado
        cmp al, 0x04
        je .code
        mov bl, 4                   ; CRC
        cmp al, 0x10
        je .code
        mov bl, 6                   ; búsqueda
        cmp al, 0x40
        je .code
        mov bl, 11                  ; lectura
        cmp byte [io_cmd], 3
        jne .code
        mov bl, 10                  ; escritura
.code:
        movzx di, bl
        ; AH: zona de datos (3), se permite descartar, reintentar e ignorar
        mov ah, 0x38 | (3 << 1)
        cmp byte [io_cmd], 3
        jne .rd
        or ah, 1
.rd:
        mov al, [sel_drv]
        mov si, crit_hdr
        cmp byte [io_isdrv], 0
        je .h
        mov si, [cur_drv+D_DRVHDR]
        mov bp, [cur_drv+D_DRVHDR+2]
        jmp .hd
.h:
        mov bp, KSEG
.hd:
        ; las llamadas anidadas a INT 21h pisan la pila guardada en el PSP
        mov es, [cur_psp]
        push word [es:0x2E]
        push word [es:0x30]
        ; como MS-DOS, INT 24h se llama sobre la pila del programa, justo en
        ; el marco de registros de su INT 21h (un manejador puede volver al
        ; programa retirando ese marco); las funciones 01h-0Ch que llame
        ; van a la pila auxiliar
        cmp dword [crit_usp], 0
        je .i24
        mov [crit_ksp], sp
        mov [crit_ksp+2], ss
        cli
        mov ss, [crit_usp+2]
        mov sp, [crit_usp]
        sti
        ; (INT 24h se hace desde abajo, sin dejar nada más en la pila del
        ; programa; a la vuelta se comprueba A20 y se sigue en .i24b)
        jmp KSEG:l_i24_user
.i24:
        jmp KSEG:l_i24_same
.i24b:
        mov bx, KSEG                ; (el manejador pudo cambiar DS)
        mov ds, bx
        mov es, [cur_psp]
        pop word [es:0x30]
        pop word [es:0x2E]
        mov [crit_res], al
        mov byte [crit_on], 0
        pop es
        pop ds
        popad
        mov al, [crit_res]
        cmp al, 3
        jbe .g
        mov al, 3
.g:
        cmp al, 2
        jb .r
        push ax
        mov al, [sel_drv]
        mov [crit_gave], al         ; anular o descartar: no insistir
        pop ax
.r:
        ret

; anular: terminar el programa (tipo 2, error crítico); el intérprete
; principal no se puede terminar: para él es «descartar»
crit_abort:
        push es
        push ax
        mov es, [cur_psp]
        mov ax, [es:0x16]
        cmp ax, [cur_psp]           ; su propio padre
        je .shell
        cmp ax, [root_psp]          ; el intérprete principal de Hispa-DOS
        je .shell
        pop ax
        pop es
        jmp .term
.shell:
        pop ax
        pop es
        stc
        ret
.term:
        mov sp, bp                  ; volver al marco de INT 21h
        mov ax, 0x0200
        jmp do_term

; cabecera de dispositivo de bloque del núcleo (para BP:SI de INT 24h)
        section .low
crit_hdr    dd 0xFFFFFFFF
            dw 0x0000, 0, 0
            db 1, "HSPDISK"
        section .text

; guardar cur_drv en su entrada de la tabla
drv_store:
        push cx
        push si
        push di
        push es
        push ds
        pop es
        movzx di, byte [sel_drv]
        imul di, di, DRV_LEN
        add di, drv_tab
        mov si, cur_drv
        mov cx, DRV_LEN/2
        rep movsw
        pop es
        pop di
        pop si
        pop cx
        ret

; leer el BPB de la unidad seleccionada y calcular su geometría FAT
mount:
        pushad
        push es
        push ds
        pop es
        mov byte [mnt_try], 0
        call es_reserva             ; [LETRAS] la C: reservada: sin formato
        je .fail2
        xor eax, eax
        mov bx, secbuf
        call read_sector
        mov dword [cache_lba], 0xFFFFFFFF
        jnc .parse
        cmp byte [io_nrdy], 0
        jne .fail2                  ; no hay disco: no vale el BPB viejo
        jmp .bad
.parse:
        cmp word [secbuf+0x0B], 512
        jne .bad
        movzx ax, byte [secbuf+0x0D]
        test ax, ax
        jz .bad
        mov cx, ax
        dec cx
        test cx, ax
        jnz .bad
        ; grupos de 64 KB (128 sectores, FAT16 de NT/2000/XP): los octetos
        ; por grupo no caben en D_BPC (16 bits) y las divisiones de leer y
        ; escribir fallarían; MS-DOS 6.22 tampoco los monta
        cmp ax, 64
        ja .bad
        mov [cur_drv+D_SPCW], ax
        mov cx, ax
        shl cx, 4
        mov [cur_drv+D_EPC], cx
        shl cx, 5
        mov [cur_drv+D_BPC], cx
        movzx eax, word [secbuf+0x0E]
        test eax, eax
        jz .bad
        mov [cur_drv+D_FATLBA], eax
        movzx ecx, byte [secbuf+0x10]
        test ecx, ecx
        jz .bad
        cmp ecx, 2
        ja .bad
        mov [cur_drv+D_NFATS], cx
        and byte [cur_drv+D_FLAGS], 0xFF ^ (DF_FAT16 | DF_FAT32)
        mov word [cur_drv+D_FSINFO], 0
        movzx edx, word [secbuf+0x16]
        test edx, edx
        jz .f32
        mov [cur_drv+D_SPF], edx
        imul edx, ecx
        add eax, edx
        mov [cur_drv+D_ROOTLBA], eax
        movzx ecx, word [secbuf+0x11]
        test ecx, ecx
        jz .bad
        mov [cur_drv+D_ROOTENT], cx
        add ecx, 15
        shr ecx, 4
        mov [cur_drv+D_ROOTSECS], cx
        add eax, ecx
        mov [cur_drv+D_DATALBA], eax
        movzx edx, word [secbuf+0x13]
        test edx, edx
        jnz .ts
        mov edx, [secbuf+0x20]
.ts:
        sub edx, eax
        jbe .bad
        mov eax, edx
        xor edx, edx
        movzx ecx, word [cur_drv+D_SPCW]
        div ecx
        test eax, eax
        jz .bad
        cmp eax, 65524
        ja .bad
        cmp eax, 4085               ; (el tipo, por los del BPB)
        jb .t12
        or byte [cur_drv+D_FLAGS], DF_FAT16
.t12:
        ; que la FAT tenga sitio para todos: si el BPB dice más grupos de
        ; los que caben en ella, no se monta (sus entradas caerían en la
        ; raíz o en los datos)
        lea ecx, [eax+2]
        test byte [cur_drv+D_FLAGS], DF_FAT16
        jz .c12
        add ecx, ecx                ; FAT16: 2 octetos por grupo
        jmp .cc
.c12:
        lea ecx, [ecx+ecx*2]        ; FAT12: 1,5
        shr ecx, 1
.cc:
        mov edx, [cur_drv+D_SPF]
        shl edx, 9
        cmp ecx, edx
        ja .bad
        mov [cur_drv+D_NCLUS], eax
        jmp .f12
        ; ---- FAT32 (MS-DOS 7.1): sin sectores por FAT de 16 bits. La FAT
        ; mide [+24h] sectores, la raíz es una cadena de clústeres que
        ; empieza en [+2Ch] y el sector [+30h] (FSInfo) lleva la cuenta de
        ; los libres. El BPB de un driver (25 octetos) no llega para esto.
.f32:
        cmp byte [mnt_try], 0
        jne .bad
        cmp word [cur_drv+D_SPCW], 64       ; (clústeres de 64 KB: no)
        ja .bad
        mov edx, [secbuf+0x24]
        test edx, edx
        jz .bad
        cmp word [secbuf+0x2A], 0           ; versión 0.0
        jne .bad
        cmp word [secbuf+0x11], 0
        jne .bad
        mov [cur_drv+D_SPF], edx
        mov bx, [secbuf+0x28]
        mov [cur_drv+D_FATFL], bx
        push edx
        imul edx, ecx
        add eax, edx                        ; EAX = primer sector de datos
        pop edx
        jc .bad
        test bl, 0x80
        jz .mirror
        ; sin espejo: solo vale (y solo se escribe) la FAT que dice el BPB
        and ebx, 0x0F
        cmp ebx, ecx
        jae .bad
        imul ebx, edx
        add [cur_drv+D_FATLBA], ebx
        mov word [cur_drv+D_NFATS], 1
.mirror:
        mov [cur_drv+D_ROOTLBA], eax
        mov [cur_drv+D_DATALBA], eax
        mov word [cur_drv+D_ROOTENT], 0
        mov word [cur_drv+D_ROOTSECS], 0
        movzx edx, word [secbuf+0x13]
        test edx, edx
        jnz .ts32
        mov edx, [secbuf+0x20]
.ts32:
        sub edx, eax
        jbe .bad
        mov eax, edx
        xor edx, edx
        movzx ecx, word [cur_drv+D_SPCW]
        div ecx
        test eax, eax
        jz .bad
        cmp eax, 0x0FFFFFF5
        ja .bad
        ; la FAT tiene que llegar para todos los clústeres
        mov edx, [cur_drv+D_SPF]
        cmp edx, 0x00200000
        jae .fok                            ; (128 entradas por sector)
        shl edx, 7
        sub edx, 2
        cmp eax, edx
        ja .bad
.fok:
        mov [cur_drv+D_NCLUS], eax
        mov edx, [secbuf+0x2C]
        cmp edx, 2
        jb .bad
        sub edx, 2
        cmp edx, eax
        jae .bad
        add edx, 2
        mov [cur_drv+D_ROOTCLUS], edx
        mov ax, [secbuf+0x30]
        cmp ax, 0xFFFF
        je .nofsi
        cmp ax, [secbuf+0x0E]               ; dentro de los reservados
        jae .nofsi
        mov [cur_drv+D_FSINFO], ax
.nofsi:
        or byte [cur_drv+D_FLAGS], DF_FAT32
.f12:
        mov dword [cur_drv+D_HINT], 0
        movzx di, byte [sel_drv]
        mov byte [fs_dirty+di], 0
        mov byte [fs_full+di], 0
        shl di, 2
        mov dword [fs_free+di], 0xFFFFFFFF  ; libres: sin contar todavía
        mov al, [secbuf+0x15]
        mov [cur_drv+D_MEDIA], al
        test byte [cur_drv+D_FLAGS], DF_FIXED
        jnz .fixed
        mov ax, [secbuf+0x18]
        test ax, ax
        jz .fixed
        mov [cur_drv+D_SPT], ax
        mov ax, [secbuf+0x1A]
        mov [cur_drv+D_HEADS], ax
.fixed:
        ; número de serie del volumen (0 si no tiene o si el BPB es del driver)
        xor eax, eax
        cmp byte [mnt_try], 0
        jne .ns
        push si
        push cx
        mov si, secbuf+0x26
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .sg
        mov si, secbuf+0x42                 ; FAT32: 1Ch más allá
.sg:
        cmp byte [si], 0x29
        je .serie
        ; (auditoría 05/12/2026, K5) sin número de serie (antes de DOS 4): la
        ; huella, del nombre OEM y la BPB (3h a 1Dh); antes era 0 y no se veía
        ; ningún cambio de disco (dos formateados igual siguen sin verse: tampoco
        ; los ve MS-DOS)
        mov si, secbuf+3
        mov cx, 0x1B
        xor eax, eax
        jmp short .lb
.serie:
        ; huella: número de serie mezclado con la etiqueta (+2Bh, 11 octetos)
        mov eax, [si+1]
        add si, 5
        mov cx, 11
.lb:
        rol eax, 5
        xor al, [si]
        inc si
        loop .lb
        test eax, eax
        jnz .ns0
        inc eax
.ns0:
        pop cx
        pop si
.ns:
        movzx di, byte [sel_drv]
        shl di, 2
        mov [vol_ser+di], eax
        or byte [cur_drv+D_FLAGS], DF_MOUNTED
        call drv_store
        call fsinfo_load                    ; (FAT32: libres y por dónde buscar)
        mov al, [sel_drv]
        call cds_update
        pop es
        popad
        clc
        ret
.bad:
        ; drivers de bloque: usar el BPB que dio el driver
        test byte [cur_drv+D_FLAGS], DF_DRIVER
        jz .fail
        cmp byte [mnt_try], 0
        jne .fail
        mov byte [mnt_try], 1
        push ds
        lds si, [cur_drv+D_BPBPTR]
        mov di, secbuf+0x0B
        mov cx, 25
        rep movsb
        pop ds
        jmp .parse
.fail:
        test byte [cur_drv+D_FLAGS], DF_DRIVER
        jz .fail2
        call iso_mount
        jc .fail2
        pop es
        popad
        clc
        ret
.fail2:
        pop es
        popad
        stc
        ret

; -----------------------------------------------------------------------------
;  Vectores de interrupción
; -----------------------------------------------------------------------------
vectors_init:
        push es
        xor ax, ax
        mov es, ax
        cli
        mov si, vec_table
.l:
        lodsb
        cmp al, 0xFF
        je .done
        movzx bx, al
        shl bx, 2
        lodsw
        mov [es:bx], ax
        mov word [es:bx+2], KSEG
        jmp .l
.done:
        ; [REINICIO-SILENCIO] INT 15h: Ctrl+Alt+Supr, con el sonido callado
        mov eax, [es:0x15*4]
        mov [old15], eax
        mov word [es:0x15*4], l_int15
        mov word [es:0x15*4+2], KSEG
        ; manejador de INT 13h de la BIOS (lo cambia INT 2Fh AX=1302h)
        mov eax, [es:0x13*4]
        mov [i13_cur], eax
        mov [i13_halt], eax
        sti
        pop es
        ret

        section .low
vec_table:
        db 0x00
        dw l_int00
        db 0x20
        dw int20
        db 0x21
        dw l_int21
        db 0x22
        dw int22
        db 0x23
        dw int23
        db 0x24
        dw int24
        db 0x25
        dw l_int25
        db 0x26
        dw l_int26
        db 0x27
        dw int27
        db 0x28
        dw int_iret
        db 0x29
        dw l_int29
        db 0x2A
        dw int_iret
        db 0x2F
        dw int2f
        db 0xFF
        section .text

; -----------------------------------------------------------------------------
;  Memoria: cadena de MCB (Memory Control Blocks)
; -----------------------------------------------------------------------------
mem_init:
        int 0x12                    ; AX = KB de memoria convencional
        shl ax, 6
        mov [mem_top], ax
        mov bx, hbss_end + 15       ; DOS=LOW: la memoria libre empieza
        shr bx, 4                   ; detrás del código y sus datos
        add bx, KSEG
        cmp byte [dos_want], 0
        je .low
        ; DOS=HIGH: el código sale ya de en medio, a lo más alto de la
        ; memoria convencional, hasta que haya HMA (hma_try) o se vea que
        ; no la hay (hma_final); la memoria libre empieza detrás de .bss
        mov cx, hbss_end + 15
        sub cx, img_start
        shr cx, 4                   ; CX = párrafos del código y sus datos
        mov dx, ax
        sub dx, cx                  ; DX = adonde va
        mov si, img_start
        shr si, 4
        add si, KSEG                ; SI = primer párrafo libre
        mov di, si
        add di, 0x1000              ; (si no quedan ni 64 KB, no se intenta)
        cmp dx, di
        jbe .low
        mov [tmp_paras], cx
        mov [mem_top], dx
        mov [first_mcb], si
        mov es, dx
        xor di, di
        mov ax, img_start
        shr ax, 4
        sub dx, ax                  ; el segmento con el que corre allí
        call code_move
        jnc .moved
        mov ax, [mem_top]           ; (la copia no sale igual: como DOS=LOW)
        add ax, [tmp_paras]
        mov [mem_top], ax
        mov bx, hbss_end + 15
        shr bx, 4
        add bx, KSEG
        jmp short .low
.moved:
        mov byte [dos_tmp], 1
        mov ax, [mem_top]
        mov bx, [first_mcb]
.low:
        mov [first_mcb], bx
        mov es, bx
        mov byte [es:0], 'Z'
        mov word [es:1], 0
        sub ax, bx
        dec ax
        mov [es:3], ax
        ret

; BX = párrafos -> CF=0: AX = segmento | CF=1: AX=8, BX = mayor bloque
; Con memoria superior enlazada (INT 21h AX=5803h) manda la estrategia de
; AX=5801h: 4xh = solo en la superior, 8xh = primero en la superior y, si no
; cabe, en la convencional; si no, la cadena entera de abajo arriba.
mcb_alloc:
        push cx
        push dx
        push si
        push di
        push bp
        push es
        xor dx, dx                  ; el mayor libre
        xor bp, bp                  ; el elegido
        xor di, di                  ; 0 = todo, 1 = solo arriba, 2 = solo abajo
        cmp word [umb_first], 0
        je .scan
        cmp byte [umb_link], 0
        je .scan
        test byte [alloc_strat], 0xC0
        jz .scan
        mov di, 1
.scan:
        mov ax, [first_mcb]
.l:
        mov es, ax
        cmp word [es:1], 0
        jne .next
        cmp di, 1
        jne .f2
        cmp ax, [umb_first]
        jb .next
.f2:
        cmp di, 2
        jne .f3
        cmp ax, [umb_first]
        jae .next
.f3:
        mov cx, [es:3]
        cmp cx, dx
        jbe .nl
        mov dx, cx
.nl:
        cmp cx, bx
        jb .next
        ; cabe: según la estrategia (bits 0-1: 0 el primero, 1 el más
        ; ajustado, 2 el último)
        mov cl, [alloc_strat]
        and cl, 3
        cmp cl, 2
        je .cand
        cmp cl, 1
        je .best
        mov bp, ax
        jmp .found
.best:
        test bp, bp
        jz .cand
        push es
        mov es, bp
        mov si, [es:3]
        pop es
        cmp [es:3], si
        jae .next
.cand:
        mov bp, ax
.next:
        cmp byte [es:0], 'Z'
        je .end
        cmp byte [es:0], 'M'
        jne .corrupt
        add ax, [es:3]
        inc ax
        jmp .l
.end:
        test bp, bp
        jnz .found
        cmp di, 1                   ; arriba no cabe: ¿se puede abajo?
        jne .fail
        test byte [alloc_strat], 0x80
        jz .fail
        mov di, 2
        jmp .scan
.found:
        mov ax, bp
        mov es, ax
        mov cx, [es:3]
        cmp cx, bx
        je .take
        mov dl, [alloc_strat]
        and dl, 3
        cmp dl, 2
        je .lastfit
        push ax
        mov si, ax
        add si, bx
        inc si
        mov al, [es:0]
        push es
        mov es, si
        mov [es:0], al
        mov word [es:1], 0
        sub cx, bx
        dec cx
        mov [es:3], cx
        pop es
        mov byte [es:0], 'M'
        mov [es:3], bx
        pop ax
        jmp .take
.lastfit:
        ; último ajuste: el bloque sale del final del hueco (como MS-DOS)
        mov dl, [es:0]
        sub cx, bx
        dec cx
        mov [es:3], cx
        mov byte [es:0], 'M'
        add ax, cx
        inc ax
        mov es, ax
        mov [es:0], dl
        mov [es:3], bx
.take:
        mov si, [cur_psp]
        mov [es:1], si
        inc ax
        pop es
        pop bp
        pop di
        pop si
        pop dx
        pop cx
        clc
        ret
.corrupt:
        mov ax, E_MCB
        xor bx, bx
        jmp .out
.fail:
        mov bx, dx
        mov ax, E_NOMEM
.out:
        pop es
        pop bp
        pop di
        pop si
        pop dx
        pop cx
        stc
        ret

; ES = MCB: ZF = 1 si la cadena sigue tras él (también por el puente a la
; memoria superior cuando no está enlazada: al liberar y al unir se recorre
; entera)
mcb_more:
        cmp byte [es:0], 'M'
        je .r
        push ax
        mov ax, es
        add ax, [es:3]
        inc ax
        cmp ax, [umb_first]
        pop ax
.r:
        ret

; AL = 1 enlazar / 0 desenlazar la memoria superior: el último MCB
; convencional pasa a 'M' o a 'Z' (como MS-DOS)
umb_setlink:
        push ax
        push bx
        push es
        mov [umb_link], al
        mov bx, [first_mcb]
.l:
        mov es, bx
        mov ax, bx
        add ax, [es:3]
        inc ax
        cmp ax, [umb_first]
        je .found
        cmp byte [es:0], 'M'
        jne .out
        mov bx, ax
        jmp .l
.found:
        mov al, 'Z'
        cmp byte [umb_link], 0
        je .set
        mov al, 'M'
.set:
        mov [es:0], al
.out:
        pop es
        pop bx
        pop ax
        ret

; DOS=UMB: en cuanto hay un gestor XMS que da memoria superior (HSPEMM), se
; le pide toda y se cuelga de la cadena de MCB. Tras el último bloque
; convencional va un MCB «puente» (dueño 8, nombre SC) que tapa el hueco hasta
; el primer UMB, y otro al final de cada zona hasta la siguiente.
umb_try:
        cmp byte [dos_umb], 0
        je .r0
        cmp word [umb_first], 0
        jne .r0
        ; con DOS=HIGH, mientras el código del núcleo espera en lo alto de
        ; la memoria convencional (dos_tmp) el final de la cadena de MCB aún
        ; va a cambiar: se deja para cuando esté en la HMA o en su sitio
        cmp byte [dos_tmp], 0
        jne .r0
        pushad
        push es
        mov ax, 0x4300
        int 0x2F
        cmp al, 0x80
        jne .out
        mov ax, 0x4310
        int 0x2F
        mov [umb_xms], bx
        mov [umb_xms+2], es
        mov word [umb_n], 0
.get:
        cmp word [umb_n], 8
        jae .got
        mov ah, 0x10
        mov dx, 0xFFFF
        call far [umb_xms]
        cmp ax, 1
        je .have
        cmp bl, 0xB0
        jne .got
        cmp dx, 4
        jb .got
        mov ah, 0x10
        call far [umb_xms]
        cmp ax, 1
        jne .got
.have:
        mov si, [umb_n]
        shl si, 2
        mov [umb_reg+si], bx
        mov [umb_reg+si+2], dx
        inc word [umb_n]
        jmp .get
.got:
        mov cx, [umb_n]
        test cx, cx
        jz .out
        ; ordenar por segmento
.sort:
        xor dx, dx
        xor si, si
        mov cx, [umb_n]
        dec cx
        jz .sorted
.s1:
        mov eax, [umb_reg+si]
        mov ebx, [umb_reg+si+4]
        cmp ax, bx
        jbe .s2
        mov [umb_reg+si], ebx
        mov [umb_reg+si+4], eax
        inc dx
.s2:
        add si, 4
        loop .s1
        test dx, dx
        jnz .sort
.sorted:
        ; el último bloque convencional tiene que estar libre: cede un párrafo
        mov ax, [first_mcb]
.z:
        mov es, ax
        cmp byte [es:0], 'M'
        jne .zend
        add ax, [es:3]
        inc ax
        jmp .z
.zend:
        cmp word [es:1], 0
        jne .giveup
        cmp word [es:3], 1
        jb .giveup
        dec word [es:3]
        add ax, [es:3]
        inc ax                      ; AX = el puente
        mov [umb_first], ax
        mov [win_umbhead], ax
        mov di, ax
        xor si, si
        mov cx, [umb_n]
.reg:
        mov es, di
        mov byte [es:0], 'M'
        mov word [es:1], 8
        mov bx, [umb_reg+si]
        mov ax, bx
        sub ax, di
        dec ax
        mov [es:3], ax
        mov dword [es:8], 'SC'
        mov dword [es:12], 0
        mov es, bx
        mov word [es:1], 0
        mov dword [es:8], 0
        mov dword [es:12], 0
        mov ax, [umb_reg+si+2]
        cmp cx, 1
        je .last
        sub ax, 2
        mov [es:3], ax
        mov byte [es:0], 'M'
        lea di, [bx+1]
        add di, ax                  ; último párrafo de la zona: otro puente
        add si, 4
        loop .reg
.last:
        dec ax
        mov [es:3], ax
        mov byte [es:0], 'Z'
        jmp .out
.giveup:
        mov byte [dos_umb], 0
.out:
        pop es
        popad
.r0:
        ret

; unir bloques libres contiguos
mcb_coalesce:
        push ax
        push bx
        push cx
        push es
        mov ax, [first_mcb]
.l:
        mov es, ax
        call mcb_more
        jne .done
        mov bx, ax
        add bx, [es:3]
        inc bx
        cmp word [es:1], 0
        jne .adv
        push ds
        mov ds, bx
        cmp word [ds:1], 0
        jne .nm
        mov cl, [ds:0]
        mov bx, [ds:3]
        pop ds
        mov [es:0], cl
        inc bx
        add [es:3], bx
        jmp .l
.nm:
        pop ds
.adv:
        mov ax, bx
        jmp .l
.done:
        pop es
        pop cx
        pop bx
        pop ax
        ret

; ES = segmento de datos del bloque -> CF en error (AX)
mcb_free:
        push es
        push ax
        mov ax, es
        dec ax
        mov es, ax
        mov al, [es:0]
        cmp al, 'M'
        je .ok
        cmp al, 'Z'
        je .ok
        pop ax
        pop es
        mov ax, E_BLOCK
        stc
        ret
.ok:
        mov word [es:1], 0
        pop ax
        pop es
        call mcb_coalesce
        clc
        ret

; ES = bloque, BX = nuevo tamaño -> CF: AX=error, BX=máximo
mcb_resize:
        push cx
        push dx
        push si
        push es
        mov ax, es
        dec ax
        mov es, ax
        mov al, [es:0]
        cmp al, 'M'
        je .ok
        cmp al, 'Z'
        je .ok
        mov ax, E_BLOCK
        jmp .err
.ok:
        mov cx, [es:3]
        cmp bx, cx
        jbe .shrink
        ; crecer: ¿el siguiente está libre?
        cmp byte [es:0], 'Z'
        je .nogrow
        mov si, es
        add si, cx
        inc si
        push ds
        mov ds, si
        cmp word [ds:1], 0
        jne .nogrow_ds
        mov dx, [ds:3]
        mov al, [ds:0]
        pop ds
        add dx, cx
        inc dx                  ; tamaño unido
        cmp dx, bx
        jb .toosmall
        mov [es:0], al
        mov [es:3], dx
        mov cx, dx
        jmp .shrink
.nogrow_ds:
        pop ds
.nogrow:
        mov bx, cx
        mov ax, E_NOMEM
        jmp .err
.toosmall:
        ; como MS-DOS: aunque no llegue, el bloque se queda con todo el
        ; hueco que le sigue (hay programas que piden FFFFh y dan por suyo
        ; el máximo que se les devuelve en BX)
        mov [es:0], al
        mov [es:3], dx
        mov bx, dx
        mov ax, E_NOMEM
        jmp .err
.shrink:
        cmp bx, cx
        je .done
        mov si, es
        add si, bx
        inc si
        mov al, [es:0]
        mov byte [es:0], 'M'
        mov [es:3], bx
        push es
        mov es, si
        mov [es:0], al
        mov word [es:1], 0
        sub cx, bx
        dec cx
        mov [es:3], cx
        pop es
        call mcb_coalesce
.done:
        pop es
        pop si
        pop dx
        pop cx
        clc
        ret
.err:
        pop es
        pop si
        pop dx
        pop cx
        stc
        ret

; liberar todos los bloques cuyo dueño es AX
mcb_free_owner:
        push bx
        push es
        mov bx, [first_mcb]
.l:
        mov es, bx
        cmp [es:1], ax
        je .f
        ; ¿el relleno de un .EXE de este proceso? (ver fn_4b: «RELLENO»)
        cmp word [es:1], 8
        jne .n
        cmp [es:5], ax
        jne .n
        cmp dword [es:8], 'RELL'
        jne .n
        mov word [es:5], 0
.f:
        mov word [es:1], 0
.n:
        call mcb_more
        jne .done
        add bx, [es:3]
        inc bx
        jmp .l
.done:
        pop es
        pop bx
        call mcb_coalesce
        ret

; -----------------------------------------------------------------------------
;  PSP raíz (el del propio núcleo) y entorno inicial
; -----------------------------------------------------------------------------
root_psp_init:
        mov word [cur_psp], 8
        mov bx, 16
        call mcb_alloc
        mov [root_psp], ax
        mov es, ax
        xor di, di
        mov cx, 128
        xor ax, ax
        rep stosw
        mov ax, es
        mov word [es:0], 0x20CD
        mov dx, [mem_top]
        mov [es:2], dx
        mov [es:0x16], ax
        mov di, 0x18
        mov cx, 20
        mov al, 0xFF
        rep stosb
        mov byte [es:0x18], 0
        mov byte [es:0x19], 0
        mov byte [es:0x1A], 0
        mov byte [es:0x1B], 1
        mov byte [es:0x1C], 2
        mov word [es:0x32], 20
        mov word [es:0x34], 0x18
        mov [es:0x36], es
        mov dword [es:0x38], 0xFFFFFFFF
        mov word [es:0x50], 0x21CD
        mov byte [es:0x52], 0xCB
        ; SFT estáticas: CON, AUX(NUL), PRN(NUL)
        ; dos bloques (ver SFT_GAP). El segundo se enlaza con otro segmento
        ; que apunta al mismo sitio: DOSMGR busca el primer bloque que no esta
        ; en el segmento del DOS, como los que crea FILES= en MS-DOS
        mov word [sft_hdr], sft_hdr2 - 16
        mov word [sft_hdr+2], KSEG + 1
        mov word [sft_hdr+4], SFT_N1
        mov dword [sft_hdr2], 0xFFFFFFFF
        mov word [sft_hdr2+4], NSFT - SFT_N1
        mov dword [sft_fcb], 0xFFFFFFFF
        mov word [sft_fcb+4], 4
        mov byte [sft_table+SFT_REF], 3
        mov byte [sft_table+SFT_TYPE], T_CON
        mov byte [sft_table+SFT_LEN+SFT_REF], 1
        mov byte [sft_table+SFT_LEN+SFT_TYPE], T_NUL
        mov byte [sft_table+2*SFT_LEN+SFT_REF], 1
        mov byte [sft_table+2*SFT_LEN+SFT_TYPE], T_NUL
        push di
        mov di, sft_table
        mov word [di+SFT_DPTR], dev_con
        mov word [di+SFT_DPTR+2], KSEG
        call sft_dev_fill
        mov di, sft_table + SFT_LEN
        mov word [di+SFT_DPTR], dev_nul
        mov word [di+SFT_DPTR+2], KSEG
        call sft_dev_fill
        mov di, sft_table + 2*SFT_LEN
        mov word [di+SFT_DPTR], dev_nul
        mov word [di+SFT_DPTR+2], KSEG
        call sft_dev_fill
        pop di
        ; entorno inicial
        mov bx, (root_env_end - root_env + 15) / 16
        call mcb_alloc
        push es
        mov es, ax
        xor di, di
        mov si, root_env
        mov cx, root_env_end - root_env
        rep movsb
        pop es
        mov [es:0x2C], ax
        mov ax, es
        mov [cur_psp], ax
        mov [dta_seg], ax
        mov word [dta_off], 0x80
        ; el entorno pertenece al PSP raíz
        mov ax, [es:0x2C]
        dec ax
        push es
        mov dx, es
        mov es, ax
        mov [es:1], dx
        pop es
        ret

        section .low
root_env:
        db "COMSPEC="
env_l1: db "A:\COMMAND.COM", 0
        db "PATH="
env_l2: db "A:\", 0
        db "PROMPT=$P$G", 0
        db 0
root_env_end:
        section .text

; -----------------------------------------------------------------------------
;  Consola: BIOS (INT 10h / INT 16h) + espejo en el puerto serie COM1
; -----------------------------------------------------------------------------
serial_init:
        mov dx, 0x3FF
        mov al, 0x5A
        out dx, al
        in al, dx
        cmp al, 0x5A
        jne .none
        mov dx, 0x3F9
        xor al, al
        out dx, al
        mov dx, 0x3FB
        mov al, 0x80
        out dx, al
        mov dx, 0x3F8
        mov al, 1
        out dx, al
        inc dx
        xor al, al
        out dx, al
        mov dx, 0x3FB
        mov al, 3
        out dx, al
        mov dx, 0x3FA
        mov al, 0xC7
        out dx, al
        mov dx, 0x3FC
        mov al, 3
        out dx, al
        mov byte [ser_ok], 1
.none:
        ret

ser_putc:
        cmp byte [ser_ok], 0
        je .r
        push ax
        push cx
        push dx
        mov ah, al
        mov dx, 0x3FD
        mov cx, 0xFFFF
.w:
        in al, dx
        test al, 0x20
        jnz .go
        loop .w
.go:
        mov al, ah
        mov dx, 0x3F8
        out dx, al
        pop dx
        pop cx
        pop ax
.r:
        ret

; AL -> pantalla y serie
con_out:
        cmp al, 9
        jne con_raw
        push ax
.tab:
        mov al, ' '
        call con_raw
        test byte [col], 7
        jnz .tab
        pop ax
        ret

con_raw:
        cmp word [con_hdr+2], 0
        je con_out_bios
        push eax
        push bx
        push cx
        push dx
        call dreq_keep
        mov [so_ch+1], al
        mov eax, [dc_hdr]
        push eax
        mov eax, [con_hdr]
        mov [dc_hdr], eax
        mov al, 8
        mov dx, ds
        mov bx, so_ch+1
        mov cx, 1
        call dev_rw
        pop eax
        mov [dc_hdr], eax
        call dreq_back
        pop dx
        pop cx
        pop bx
        pop eax
        ; la columna se sigue llevando (los tabuladores dependen de ella:
        ; si no avanzaba, un TAB podía no acabar nunca)
        jmp short con_col
con_out_bios:
        push ax
        push bx
        push bp
        call ser_putc
        mov ah, 0x0E
        mov bx, 0x0007
        int 0x10
        pop bp
        pop bx
        pop ax
con_col:
        cmp al, 13
        je .cr
        cmp al, 8
        je .bs
        cmp al, 32
        jb .r
        inc byte [col]
.r:
        ret
.cr:
        mov byte [col], 0
        ret
.bs:
        cmp byte [col], 0
        je .r
        dec byte [col]
        ret

; Guardar / reponer la petición en curso alrededor de una llamada al driver
; CON: puede estar a medias la de otro driver (su INIT escribe el rótulo con
; INT 21h y después lee de la petición su línea de CONFIG.SYS).
dreq_keep:
        push si
        push di
        mov si, dreq
        mov di, dreq_sav
        jmp short dreq_copy
dreq_back:
        push si
        push di
        mov si, dreq_sav
        mov di, dreq
dreq_copy:
        push cx
        push es
        pushf
        push ds
        pop es
        cld
        mov cx, 16
        rep movsw
        popf
        pop es
        pop cx
        pop di
        pop si
        ret

; mirar sin esperar: CF=1 si hay carácter, AL = carácter (lo consume)
con_poll:
        cmp byte [pend_scan], 0
        je .k
        mov al, [pend_scan]
        mov byte [pend_scan], 0
        stc
        ret
.k:
        push bp
        mov ah, 1
        int 0x16
        pop bp
        jz .ser
        push bp
        xor ah, ah
        int 0x16
        pop bp
        cmp al, 0xE0
        jne .k1
        test ah, ah
        jz .k1
        xor al, al
.k1:
        test al, al
        jnz .got
        mov [pend_scan], ah
        test ah, ah
        jnz .got
        mov byte [pend_scan], 3
.got:
        mov byte [ser_last], 0
        stc
        ret
.ser:
        cmp byte [ser_ok], 0
        je .none
        push dx
        mov dx, 0x3FD
        in al, dx
        test al, 1
        jz .nos
        mov dx, 0x3F8
        in al, dx
        pop dx
        cmp al, 10
        jne .notlf
        cmp byte [ser_last], 13
        mov byte [ser_last], 10
        je .none
        mov al, 13
        stc
        ret
.notlf:
        mov [ser_last], al
        cmp al, 127
        jne .sgot
        mov al, 8
.sgot:
        stc
        ret
.nos:
        pop dx
.none:
        clc
        ret

; ZF=0 si hay un carácter esperando (no lo consume); queda en [peek_ch]
con_check:
        cmp word [con_hdr+2], 0
        je con_check_bios
        ; con un driver CON (DEVICE=) se le pregunta a él (orden 5, leer sin
        ; retirar): si se miraba la BIOS, la tecla se quedaba aquí y el
        ; driver, que es quien lee, no la veía nunca
        call dreq_keep
        push eax
        push cx
        push di
        push es
        push dword [dc_hdr]
        mov eax, [con_hdr]
        mov [dc_hdr], eax
        call dreq_zero
        mov byte [dreq], 0x0E
        mov byte [dreq+2], 5
        call dev_call
        pop dword [dc_hdr]
        pop es
        pop di
        pop cx
        pop eax
        mov al, [dreq+0x0D]
        mov [peek_ch], al
        mov ax, [dreq+3]
        call dreq_back
        test ax, 0x8200                 ; error u ocupado: no hay tecla
        jnz .none
        or al, 1
        ret
.none:
        xor al, al
        ret
con_check_bios:
        cmp byte [peek_ok], 0
        jne .yes
        ; como el CON de MS-DOS: si la BIOS tiene una tecla, solo se MIRA
        ; (INT 16h 01h) y se deja en su búfer. Muchos programas preguntan por
        ; INT 21h 0Bh y después la leen directamente con INT 16h 00h (el
        ; instalador de Creative, los de Microsoft C y Borland C): si aquí se
        ; retiraba, no la encontraban nunca y se colgaban o iban una tecla por
        ; detrás. (Lo mismo para Ctrl+C: brk_check mira por aquí.)
        cmp byte [pend_scan], 0     ; segunda mitad de una tecla extendida
        jne .yes
        push bp
        mov ah, 1
        int 0x16
        pop bp
        jz .viejo
        cmp al, 0xE0
        jne .pk
        test ah, ah
        jz .pk
        xor al, al
.pk:
        mov [peek_ch], al
        jmp .yes
.viejo:
        ; sin tecla de la BIOS: la consola serie, como siempre
        call con_poll
        jnc .no
        mov [peek_ch], al
        mov byte [peek_ok], 1
.yes:
        or al, 1
        ret
.no:
        xor al, al
        ret

; esperar un carácter -> AL (driver CON si lo hay)
con_getc:
        cmp word [con_hdr+2], 0
        je con_getc_bios
        push bx
        push cx
        push dx
        call dreq_keep
        push dword [dc_hdr]
        mov eax, [con_hdr]
        mov [dc_hdr], eax
        mov al, 4
        mov dx, ds
        mov bx, so_ch+1
        mov cx, 1
        call dev_rw
        pop dword [dc_hdr]
        call dreq_back
        mov al, [so_ch+1]
        pop dx
        pop cx
        pop bx
        ret
con_getc_bios:
        cmp byte [peek_ok], 0
        je .wait
        mov byte [peek_ok], 0
        mov al, [peek_ch]
        ret
.wait:
        call con_poll
        jc .r
        ; como MS-DOS: mientras una función de INT 21h espera una tecla se
        ; llama a INT 28h (los residentes trabajan ahí y los programas de
        ; ahorro de energía y Windows saben que el sistema está parado)
        cmp byte [indos], 0
        je .idle
        call KSEG:l_int28
.idle:
        ; sin tecla: el procesador descansa hasta la próxima interrupción
        ; (reloj 18 veces por segundo, teclado, ratón...) en vez de dar
        ; vueltas al 100 %: los portátiles van más frescos y gastan menos
        sti
        hlt
        jmp .wait
.r:
        ret

; mover el cursor un sitio atrás. Con la BIOS, el retroceso (08h) no sube de
; línea al llegar a la columna 0: en una línea que ha pasado del ancho de la
; pantalla hay que colocar el cursor al final de la fila de arriba. Por el
; puerto serie (y con un driver CON) va un retroceso normal.
con_back:
        push ax
        cmp word [con_hdr+2], 0
        jne .bs
        push bx
        push cx
        push dx
        push bp
        mov ah, 0x0F                ; AH = columnas, BH = página
        int 0x10
        push ax
        mov ah, 3                   ; DH = fila, DL = columna
        int 0x10
        pop ax
        test dl, dl
        jnz .nb
        test dh, dh
        jz .nb
        dec dh
        mov dl, ah
        dec dl
        mov ah, 2
        int 0x10
        pop bp
        pop dx
        pop cx
        pop bx
        mov al, 8
        call ser_putc
        call con_col
        pop ax
        ret
.nb:
        pop bp
        pop dx
        pop cx
        pop bx
.bs:
        mov al, 8
        call con_raw
        pop ax
        ret

; ES:DI = búfer estilo 0Ah ([max][cuenta][datos...])
; Edición de la línea (como DOSKEY): BX = longitud, SI = posición del cursor.
;   flechas izquierda/derecha, Inicio, Fin, Ctrl+flechas (por palabras),
;   Supr, Retroceso, Insertar (insertar/sobrescribir; empieza insertando),
;   flechas arriba/abajo y F3 (historial), Esc (borrar la línea), Tab.
line_input:
        push ax
        push bx
        push cx
        push dx
        push si
        movzx cx, byte [es:di]
        test cx, cx
        jz .out
        xor bx, bx
        xor si, si
        mov byte [hist_pos], 0
        mov byte [le_ovr], 0
.l:
        call con_getc
        cmp al, 9
        je .tab
        mov byte [tab_on], 0        ; otra tecla: se acaba el autocompletado
        test al, al
        jnz .nx
        ; tecla extendida: historial de órdenes y edición (como DOSKEY)
        call con_getc
        cmp al, 0x48                ; flecha arriba
        je .up
        cmp al, 0x50                ; flecha abajo
        je .down
        cmp al, 0x3D                ; F3: repetir la última
        je .f3
        cmp al, 0x4B                ; flecha izquierda
        je .left
        cmp al, 0x4D                ; flecha derecha
        je .right
        cmp al, 0x47                ; Inicio
        je .home
        cmp al, 0x4F                ; Fin
        je .end
        cmp al, 0x53                ; Supr
        je .del
        cmp al, 0x52                ; Insertar
        je .insk
        cmp al, 0x73                ; Ctrl+flecha izquierda
        je .wleft
        cmp al, 0x74                ; Ctrl+flecha derecha
        je .wright
        jmp .l
.up:
        mov al, [hist_pos]
        cmp al, [hist_count]
        jae .l
        inc byte [hist_pos]
        call .recall
        jmp .l
.down:
        cmp byte [hist_pos], 1
        jbe .dclr
        dec byte [hist_pos]
        call .recall
        jmp .l
.dclr:
        mov byte [hist_pos], 0
        call .clear
        jmp .l
.f3:
        cmp byte [hist_count], 0
        je .l
        mov byte [hist_pos], 1
        call .recall
        jmp .l
.left:
        call .left1
        jmp .l
.right:
        call .right1
        jmp .l
.home:
        call .left1
        jnc .home
        jmp .l
.end:
        call .right1
        jnc .end
        jmp .l
.del:
        call .delc
        jmp .l
.insk:
        xor byte [le_ovr], 1
        jmp .l
; una palabra atrás: salta los espacios y luego la palabra
.wleft:
        test si, si
        jz .l
        call .prev
        cmp al, ' '
        jne .wl2
        call .left1
        jmp .wleft
.wl2:
        test si, si
        jz .l
        call .prev
        cmp al, ' '
        je .l
        call .left1
        jmp .wl2
; una palabra adelante: salta la palabra y luego los espacios
.wright:
        cmp si, bx
        jae .l
        call .at
        cmp al, ' '
        je .wr2
        call .right1
        jmp .wright
.wr2:
        cmp si, bx
        jae .l
        call .at
        cmp al, ' '
        jne .l
        call .right1
        jmp .wr2
.nx:
        cmp al, 13
        je .cr
        cmp al, 8
        je .bs
        cmp al, 27
        je .esc
        cmp al, 3
        jne .nc
        cmp byte [indos], 0
        jne do_ctrlc
.nc:
        cmp al, 0x1A
        je .store
        cmp al, 32
        jb .l
.store:
        cmp si, bx
        jae .ins
        cmp byte [le_ovr], 0
        je .ins
        ; sobrescribir el carácter de debajo del cursor
        call .set
        inc si
        call con_out
        jmp .l
.ins:
        mov dx, bx
        inc dx
        cmp dx, cx
        jae .bell
        ; hacer sitio: lo que hay desde el cursor, un lugar a la derecha
        push bx
.i1:
        cmp bx, si
        jbe .i2
        mov ah, [es:di+1+bx]
        mov [es:di+2+bx], ah
        dec bx
        jmp .i1
.i2:
        pop bx
        call .set
        inc bx
        inc si
        call con_out
        xor dx, dx
        call .tail
        jmp .l
.bell:
        mov al, 7
        call con_raw
        jmp .l
.tab:
        call line_tab
        jmp .l
.bs:
        call .left1
        jc .l
        call .delc
        jmp .l
.esc:
        call .clear
        jmp .l
; AL = el carácter de debajo del cursor / el de antes / ponerlo
.at:
        push bx
        mov bx, si
        mov al, [es:di+2+bx]
        pop bx
        ret
.prev:
        push bx
        mov bx, si
        mov al, [es:di+1+bx]
        pop bx
        ret
.set:
        push bx
        mov bx, si
        mov [es:di+2+bx], al
        pop bx
        ret
; el cursor un sitio a la izquierda (CF=1 si ya está al principio)
.left1:
        test si, si
        jz .no1
        dec si
        call con_back
        clc
        ret
.no1:
        stc
        ret
; el cursor un sitio a la derecha (CF=1 si ya está al final): se vuelve a
; escribir el carácter, que es lo que avanza en la pantalla y en el eco
.right1:
        cmp si, bx
        jae .no1
        push ax
        call .at
        call con_out
        pop ax
        inc si
        clc
        ret
; volver a escribir desde el cursor hasta el final, tapar DX caracteres
; sobrantes con espacios y dejar el cursor donde estaba
.tail:
        push ax
        push cx
        push dx
        push si
        xor cx, cx
.t1:
        cmp si, bx
        jae .t2
        call .at
        call con_out
        inc si
        inc cx
        jmp .t1
.t2:
        test dx, dx
        jz .t3
        mov al, ' '
        call con_out
        inc cx
        dec dx
        jmp .t2
.t3:
        jcxz .t4
.t3l:
        call con_back
        loop .t3l
.t4:
        pop si
        pop dx
        pop cx
        pop ax
        ret
; borrar el carácter de debajo del cursor
.delc:
        cmp si, bx
        jae .dr
        push ax
        push dx
        push si
.d1:
        mov dx, si
        inc dx
        cmp dx, bx
        jae .d2
        inc si
        call .at
        dec si
        call .set
        inc si
        jmp .d1
.d2:
        pop si
        dec bx
        mov dx, 1
        call .tail
        pop dx
        pop ax
.dr:
        ret
; borrar la línea escrita
.clear:
        call .left1
        jnc .clear
        push dx
        mov dx, bx
        xor bx, bx
        call .tail
        pop dx
        ret
; poner en la línea la entrada del historial hist_pos (1 = la última)
.recall:
        call .clear
        push si
        movzx si, byte [hist_head]
        movzx ax, byte [hist_pos]
        sub si, ax
        jns .rpos
        add si, HIST_N
.rpos:
        shl si, 7
        add si, hist_buf
        movzx dx, byte [cs:si]      ; longitud
        inc si
.rc:
        test dx, dx
        jz .rd
        mov ax, bx
        inc ax
        cmp ax, cx
        jae .rd
        mov al, [cs:si]
        mov [es:di+2+bx], al
        call con_out
        inc bx
        inc si
        dec dx
        jmp .rc
.rd:
        pop si
        mov si, bx                  ; el cursor, al final
        ret
.cr:
        call .right1                ; el cursor al final: el salto de línea
        jnc .cr                     ; tiene que salir de la última fila
        mov byte [es:di+2+bx], 13
        mov [es:di+1], bl
        mov al, 13
        call con_out
        call hist_save
.out:
        pop si
        pop dx
        pop cx
        pop bx
        pop ax
        ret

; ---- Tab con el cursor en medio de la línea ----
; ES:DI = búfer de 0Ah, BX = longitud, SI = cursor, CX = máximo (con el CR).
; Se completa la palabra que acaba en el cursor: lo que hay detrás se aparta
; al fondo del búfer, se completa como si la línea acabara en el cursor
; (line_tab_fin) y se vuelve a poner detrás de la palabra completada.
; -> BX = longitud nueva, SI = cursor (detrás de lo completado)
line_tab:
        push ax
        push cx
        push dx
        mov [tab_cur], si
        mov dx, bx
        sub dx, si                  ; lo que hay detrás del cursor
        mov [tab_tl], dx
        mov [tab_ol], bx
        mov si, cx
        dec si
        sub si, bx                  ; cuánto se aparta
        mov [tab_dlt], si
        add si, di
        test dx, dx
        jz .go
        push cx
        mov cx, dx
.m1:
        dec bx
        mov al, [es:di+2+bx]
        mov [es:bx+si+2], al
        loop .m1
        pop cx
.go:
        sub cx, dx                  ; sitio que queda para la palabra
        mov bx, [tab_cur]
        call line_tab_fin           ; -> BX = dónde acaba lo completado
        mov cx, [tab_tl]
        jcxz .r0
        ; lo de detrás, a continuación de lo completado
        mov si, [tab_dlt]
        add si, [tab_cur]
        sub si, bx
        add si, di                  ; BX+SI apunta a lo apartado
        push bx
.m2:
        mov al, [es:bx+si+2]
        mov [es:di+2+bx], al
        inc bx
        loop .m2
        pop si                      ; el cursor, detrás de lo completado
        ; repintar lo de detrás y tapar lo que sobre si la línea ha encogido
        mov dx, [tab_ol]
        sub dx, bx
        jnc .rp
        xor dx, dx
.rp:
        call line_input.tail
        jmp .r
.r0:
        mov si, bx
.r:
        pop dx
        pop cx
        pop ax
        ret

; ---- Tab: completar el nombre que se está escribiendo ----
; ES:DI = búfer de 0Ah, BX = longitud escrita, CX = máximo (con el CR).
; Usa las búsquedas del propio núcleo (4Eh/4Fh) con una DTA propia; los
; registros del programa (marco F_) y su DTA quedan como estaban.
line_tab_fin:
        push ax
        push cx
        push dx
        push si
        mov [tab_max], cx
        cmp byte [tab_on], 0
        jne .next
        ; principio de la palabra: tras el último espacio (o «|»)
        mov si, bx
.ws:
        test si, si
        jz .wsd
        push bx
        mov bx, di
        add bx, si
        mov al, [es:bx+1]
        pop bx
        cmp al, ' '
        je .wsd
        cmp al, '|'
        je .wsd
        dec si
        jmp .ws
.wsd:
        mov [tab_ws], si
        ; ¿es la orden (primera palabra de la línea o tras «|»)? Entonces
        ; solo se ofrecen programas (.COM, .EXE, .BAT)
        mov byte [tab_prog], 1
        push si
.fw:
        test si, si
        jz .fwd
        push bx
        mov bx, di
        add bx, si
        mov al, [es:bx+1]
        pop bx
        dec si
        cmp al, ' '
        je .fw
        cmp al, '|'
        je .fwd
        mov byte [tab_prog], 0      ; hay algo antes: es un parámetro
.fwd:
        pop si
        ; copiar lo escrito a tab_pref y buscar dónde acaba la carpeta
        push di
        push bx
        mov cx, bx
        sub cx, si
        cmp cx, 120
        jbe .cl
        mov cx, 120
.cl:
        mov [tab_pl], cx
        mov word [tab_dl], 0
        mov byte [tab_dot], 0
        xor bx, bx
.cp:
        cmp bx, cx
        jae .cpd
        push bx
        add bx, si
        add bx, di
        mov al, [es:bx+2]
        pop bx
        mov [tab_pref+bx], al
        inc bx
        cmp al, '\'
        je .sl
        cmp al, ':'
        je .sl
        cmp al, '.'
        jne .cp
        mov byte [tab_dot], 1
        jmp .cp
.sl:
        mov [tab_dl], bx            ; la carpeta llega hasta aquí
        mov byte [tab_dot], 0
        jmp .cp
.cpd:
        mov byte [tab_pref+bx], 0
        ; en la orden, las carpetas solo si se ha escrito una ruta (para
        ; poder llegar al programa); sin ruta, solo programas
        mov byte [tab_pdir], 0
        cmp word [tab_dl], 0
        je .cpd2
        mov byte [tab_pdir], 1
.cpd2:
        pop bx
        pop di
        ; patrón: lo escrito + «*.*» (o «*» si ya lleva punto)
        push di
        push es
        push ds
        pop es
        mov si, tab_pref
        mov di, tab_pat
        mov cx, [tab_pl]
        rep movsb
        mov al, '*'
        stosb
        cmp byte [tab_dot], 0
        jne .pz
        mov ax, '.*'
        stosw
.pz:
        mov byte [di], 0
        pop es
        pop di
        mov word [tab_idx], 0
        mov byte [tab_on], 1
        jmp .find
.next:
        inc word [tab_idx]
.find:
        mov byte [tab_wrap], 0
.again:
        call tab_search             ; -> CF si no hay; tab_name, tab_isdir
        jnc .got
        cmp word [tab_idx], 0
        je .none
        cmp byte [tab_wrap], 0
        jne .none
        mov byte [tab_wrap], 1      ; se acabaron: otra vez la primera
        mov word [tab_idx], 0
        jmp .again
.none:
        mov byte [tab_on], 0
        mov al, 7
        call con_raw
        jmp .r
.got:
        ; borrar desde el principio de la palabra
.er:
        cmp bx, [tab_ws]
        jbe .erd
        dec bx
        call con_back
        mov al, ' '
        call con_raw
        call con_back
        jmp .er
.erd:
        ; la carpeta tal como se escribió y el nombre encontrado
        xor si, si
.wd:
        cmp si, [tab_dl]
        jae .wn
        mov al, [tab_pref+si]
        call .put
        inc si
        jmp .wd
.wn:
        mov si, tab_name
.wn2:
        lodsb
        test al, al
        jz .wdir
        call .put
        jmp .wn2
.wdir:
        cmp byte [tab_isdir], 0
        je .r
        mov al, '\'
        call .put
.r:
        pop si
        pop dx
        pop cx
        pop ax
        ret
; AL -> línea (si cabe)
.put:
        mov dx, bx
        inc dx
        cmp dx, [tab_max]
        jae .pr
        mov [es:di+2+bx], al
        inc bx
        call con_out
.pr:
        ret

; la coincidencia número tab_idx de tab_pat (sin «.» ni «..»)
; -> CF si no hay; tab_name (ASCIIZ) y tab_isdir
tab_search:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        push es
        push word [F_AX]
        push word [F_CX]
        push word [F_DX]
        push word [F_DS]
        push word [F_FL]
        push word [dta_off]
        push word [dta_off+2]
        mov word [dta_off], tab_dta
        mov [dta_off+2], ds
        mov [F_DS], ds
        mov word [F_DX], tab_pat
        mov word [F_CX], 0x16       ; también carpetas, ocultos y de sistema
        and byte [F_FL], 0xFE
        call fn_4e
        mov word [tab_cnt], 0
.l:
        test byte [F_FL], 1
        jnz .no
        cmp byte [tab_dta+0x1E], '.'
        je .nx                      ; «.» y «..»
        cmp byte [tab_prog], 0
        je .ok1
        call tab_esprog             ; en la orden: solo programas
        jc .nx
.ok1:
        mov ax, [tab_cnt]           ; (4Fh no conserva los registros)
        cmp ax, [tab_idx]
        je .yes
        inc word [tab_cnt]
.nx:
        and byte [F_FL], 0xFE
        call fn_4f
        jmp .l
.yes:
        push ds
        pop es
        mov si, tab_dta+0x1E
        mov di, tab_name
        mov cx, 13
        rep movsb
        mov byte [tab_isdir], 0
        test byte [tab_dta+0x15], 0x10
        jz .ok
        mov byte [tab_isdir], 1
.ok:
        clc
        jmp .r
.no:
        stc
.r:
        pop word [dta_off+2]
        pop word [dta_off]
        pop word [F_FL]
        pop word [F_DS]
        pop word [F_DX]
        pop word [F_CX]
        pop word [F_AX]
        pop es
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        pop ax
        ret

; ¿sirve el nombre de tab_dta para la orden? Programa (.COM, .EXE, .BAT)
; o, si se ha escrito una ruta, carpeta. -> CF si no sirve
tab_esprog:
        push ax
        push si
        test byte [tab_dta+0x15], 0x10
        jz .fi
        cmp byte [tab_pdir], 0
        jne .si
        jmp .no
.fi:
        mov si, tab_dta+0x1E
.pt:
        lodsb
        test al, al
        jz .no
        cmp al, '.'
        jne .pt
        cmp byte [si+3], 0
        jne .no
        mov ax, [si]
        and ax, 0xDFDF              ; a mayúsculas
        cmp ax, 'CO'
        jne .e
        mov al, [si+2]
        and al, 0xDF
        cmp al, 'M'
        je .si
        jmp .no
.e:
        cmp ax, 'EX'
        jne .b
        mov al, [si+2]
        and al, 0xDF
        cmp al, 'E'
        je .si
        jmp .no
.b:
        cmp ax, 'BA'
        jne .no
        mov al, [si+2]
        and al, 0xDF
        cmp al, 'T'
        je .si
.no:
        stc
        jmp .r
.si:
        clc
.r:
        pop si
        pop ax
        ret

; guardar la línea ES:DI+2 (BX bytes) en el historial si no está vacía
; y no es igual que la última
hist_save:
        test bx, bx
        jz .r
        cmp bx, HIST_LEN - 1
        jbe .len
        mov bx, HIST_LEN - 1
.len:
        pusha
        ; ¿igual que la última?
        cmp byte [hist_count], 0
        je .new
        movzx si, byte [hist_head]
        dec si
        jns .p
        add si, HIST_N
.p:
        shl si, 7
        add si, hist_buf
        cmp [cs:si], bl
        jne .new
        mov cx, bx
        push di
        add di, 2
        inc si
.cmp:
        mov al, [cs:si]
        cmp al, [es:di]
        jne .diff
        inc si
        inc di
        loop .cmp
        pop di
        jmp .done
.diff:
        pop di
.new:
        movzx si, byte [hist_head]
        shl si, 7
        add si, hist_buf
        mov [cs:si], bl
        inc si
        mov cx, bx
        push di
        add di, 2
.cp:
        mov al, [es:di]
        mov [cs:si], al
        inc si
        inc di
        loop .cp
        pop di
        inc byte [hist_head]
        cmp byte [hist_head], HIST_N
        jb .h
        mov byte [hist_head], 0
.h:
        cmp byte [hist_count], HIST_N
        jae .done
        inc byte [hist_count]
.done:
        popa
.r:
        ret

; imprimir cadena ASCIIZ DS:SI
kputs:
        push ax
        push si
.l:
        lodsb
        test al, al
        jz .d
        call con_out
        jmp .l
.d:
        pop si
        pop ax
        ret

; -----------------------------------------------------------------------------
;  Estructuras internas de DOS 4+: CDS (carpeta actual por unidad) y DPB
;  (parámetros de disco), enlazadas desde la lista de listas
; -----------------------------------------------------------------------------
; AL = unidad -> rellenar su DPB (si está montada) y su CDS
cds_update:
        pushad
        push es
        push ds
        pop es
        movzx bx, al
        mov [cu_drv], al
        ; DPB
        mov di, bx
        imul di, di, DPB_LEN
        add di, dpb_tab
        mov [di], al
        cmp bx, NDRV
        jae .nodpb
        push bx
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        test byte [bx+D_FLAGS], DF_MOUNTED
        jz .dpbpart
        mov word [di+0x02], 512
        mov ax, [bx+D_SPCW]
        dec al
        mov [di+0x04], al
        ; desplazamiento = log2(sectores por clúster)
        inc al
        xor cl, cl
.lg:
        shr al, 1
        jz .lgd
        inc cl
        jmp .lg
.lgd:
        mov [di+0x05], cl
        mov ax, [bx+D_FATLBA]
        mov [di+0x06], ax
        mov ax, [bx+D_NFATS]
        mov [di+0x08], al
        mov ax, [bx+D_ROOTENT]
        mov [di+0x09], ax
        mov ax, [bx+D_DATALBA]
        mov [di+0x0B], ax
        mov eax, [bx+D_NCLUS]
        inc eax
        cmp eax, 0xFFF6             ; (FAT32: el DPB de DOS 4-6 no da más;
        jbe .dn                     ; el de verdad, con INT 21h 7302h)
        mov ax, 0xFFF6
.dn:
        mov [di+0x0D], ax
        mov eax, [bx+D_SPF]
        cmp eax, 0xFFFF
        jbe .ds
        mov ax, 0xFFFF
.ds:
        mov [di+0x0F], ax
        mov ax, [bx+D_ROOTLBA]
        mov [di+0x11], ax
        mov word [di+0x1F], 0xFFFF
        mov ax, [bx+D_HINT]
        mov [di+0x1D], ax
.dpbpart:
        mov al, [bx+D_UNIT]
        mov [di+0x01], al
        mov word [di+0x13], dev_disk
        mov word [di+0x15], KSEG
        mov al, [bx+D_MEDIA]
        mov [di+0x17], al
        mov byte [di+0x18], 0
        pop bx
.nodpb:
        ; CDS
        mov di, bx
        imul di, di, CDS_LEN
        add di, cds_tab
        push di
        mov cx, CDS_LEN
        xor al, al
        rep stosb
        pop di
        cmp bx, NDRV
        jae .r
        push bx
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        test byte [bx+D_FLAGS], DF_EXISTS
        pop bx
        jz .r
        mov al, bl
        add al, 'A'
        mov [di], al
        mov byte [di+1], ':'
        mov byte [di+2], '\'
        push di
        add di, 3
        mov si, bx
        imul si, si, PATHLEN
        add si, cur_paths
.cp:
        lodsb
        stosb
        test al, al
        jnz .cp
        pop di
        mov word [di+0x43], 0x4000          ; unidad física
        mov ax, bx
        imul ax, ax, DPB_LEN
        add ax, dpb_tab
        mov [di+0x45], ax
        mov word [di+0x47], KSEG
        mov word [di+0x49], 0xFFFF
        mov dword [di+0x4B], 0xFFFFFFFF
        mov word [di+0x51], 2
.r:
        pop es
        popad
        ret

; rehacer todas las CDS y DPB y enlazar los DPB
cds_all:
        pushad
        xor al, al
.l:
        call cds_update
        inc al
        cmp al, NCDS
        jb .l
        ; cadena de DPB: solo las unidades que existen
        mov word [lol], 0xFFFF
        mov word [lol+2], 0xFFFF
        mov si, lol
        xor bx, bx
.c:
        cmp bx, NDRV
        jae .ce
        push bx
        imul bx, bx, DRV_LEN
        test byte [drv_tab+bx+D_FLAGS], DF_EXISTS
        pop bx
        jz .cn
        mov ax, bx
        imul ax, ax, DPB_LEN
        add ax, dpb_tab
        mov [si], ax
        mov word [si+2], KSEG
        mov si, ax
        add si, 0x19
        mov word [si], 0xFFFF
        mov word [si+2], 0xFFFF
.cn:
        inc bx
        jmp .c
.ce:
        popad
        ret

; ---- 1Fh / 32h: DPB de la unidad por defecto / de DL ----
fn_1f:
        xor al, al                  ; (sin tocar el DL del llamante)
        jmp short fn_32.u
fn_32:
        mov al, [F_DL]
.u:
        test al, al
        jnz .d
        mov al, [cur_drive]
        inc al
.d:
        dec al
        call select_drive
        jc .bad
        call cds_update
        movzx bx, al
        imul bx, bx, DPB_LEN
        add bx, dpb_tab
        mov word [F_DS], KSEG
        mov [F_BX], bx
        mov byte [F_AL], 0
        ret
.bad:
        mov byte [F_AL], 0xFF
        ret

; -----------------------------------------------------------------------------
;  ISO 9660 (CD y DVD de datos), solo lectura
;  Los sectores de 2048 bytes llegan del driver como cuatro de 512.
;  Carpetas: "manejador" de 16 bits (0 = raíz) en una tabla de extensiones.
; -----------------------------------------------------------------------------
iso_deny:
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .ok
        mov ax, E_ACCESS
        stc
        ret
.ok:
        clc
        ret

; ¿la unidad seleccionada lleva ISO 9660? -> CF si no
iso_mount:
        pushad
        mov eax, 16 * 4             ; descriptor primario de volumen
        call cache_read
        jc .no
        cmp byte [secbuf], 1
        jne .no
        cmp dword [secbuf+1], 'CD00'
        jne .no
        cmp byte [secbuf+5], '1'
        jne .no
        mov eax, [secbuf+156+2]
        mov [cur_drv+D_ROOTLBA], eax
        mov eax, [secbuf+156+10]
        mov [cur_drv+D_DATALBA], eax
        mov eax, [secbuf+80]        ; bloques del volumen
        shl eax, 2
        mov [cur_drv+D_SIZE], eax
        ; huella del disco (nombre del volumen, tamaño y fecha de creación):
        ; como el número de serie en FAT, sirve para saber si un aviso de
        ; «disco cambiado» es otro disco de verdad. Sin ella, el primer aviso
        ; del lector (siempre llega uno) devolvía la carpeta actual a la raíz.
        mov eax, [secbuf+80]
        mov si, secbuf+40
        mov cx, 32
.h1:
        rol eax, 5
        xor al, [si]
        inc si
        loop .h1
        push eax
        mov eax, 16 * 4 + 1
        call cache_read
        pop eax
        jc .hd
        mov si, secbuf+813-512
        mov cx, 17
.h2:
        rol eax, 5
        xor al, [si]
        inc si
        loop .h2
.hd:
        test eax, eax
        jnz .hs
        inc eax
.hs:
        movzx di, byte [sel_drv]
        shl di, 2
        mov [vol_ser+di], eax
        and byte [cur_drv+D_FLAGS], 0xFF ^ DF_FAT16
        or byte [cur_drv+D_FLAGS], DF_ISO | DF_MOUNTED
        mov word [cur_drv+D_SPCW], 4
        mov word [cur_drv+D_BPC], 2048
        mov byte [isob_drv], 0xFF
        call drv_store
        popad
        clc
        ret
.no:
        popad
        stc
        ret

; bloque de 2048 EAX de la unidad seleccionada -> isobuf
iso_block:
        mov dl, [sel_drv]
        cmp dl, [isob_drv]
        jne .rd
        cmp eax, [isob_lba]
        je .ok
.rd:
        pushad
        mov [isob_lba], eax
        mov [isob_drv], dl
        shl eax, 2
        mov di, isobuf
        mov cx, 4
.l:
        call cache_read
        jc .err
        push cx
        push es
        push ds
        pop es
        mov si, secbuf
        mov cx, 256
        rep movsw
        pop es
        pop cx
        inc eax
        loop .l
        popad
.ok:
        clc
        ret
.err:
        mov byte [isob_drv], 0xFF
        popad
        stc
        ret

; AX = manejador -> [ife_ext], [ife_size]
iso_dir:
        test ax, ax
        jnz .t
        mov eax, [cur_drv+D_ROOTLBA]
        mov [ife_ext], eax
        mov eax, [cur_drv+D_DATALBA]
        mov [ife_size], eax
        ret
.t:
        push bx
        movzx bx, al
        dec bx
        imul bx, bx, ISO_DL
        add bx, iso_dirs
        mov eax, [bx]
        mov [ife_ext], eax
        mov eax, [bx+4]
        mov [ife_size], eax
        inc dword [iso_tick]        ; recién usada
        mov eax, [iso_tick]
        mov [bx+9], eax
        pop bx
        ret

; EAX = extensión, EDX = tamaño -> AX = manejador
; La tabla tiene ISO_ND entradas {extensión, tamaño, unidad, último uso}. Solo
; se apunta la carpeta en la que se entra (walk), no las que salen al listar,
; y cuando no cabe se quita la que lleva más tiempo sin usarse: así una
; carpeta que se está recorriendo no pierde su manejador aunque tenga
; decenas de subcarpetas.
iso_handle:
        cmp eax, [cur_drv+D_ROOTLBA]
        jne .s
        xor ax, ax
        ret
.s:
        push bx
        push cx
        push si
        push edi
        mov si, iso_dirs
        mov cx, 1
        mov edi, 0xFFFFFFFF
.l:
        cmp [si], eax
        jne .n
        push ax
        mov al, [sel_drv]
        cmp [si+8], al
        pop ax
        je .hit
.n:
        cmp [si+9], edi
        jae .n2
        mov edi, [si+9]             ; candidata a salir
        mov bx, si
        mov [ih_new], cx
.n2:
        add si, ISO_DL
        inc cx
        cmp cx, ISO_ND
        jbe .l
        mov si, bx
        mov cx, [ih_new]
        mov [si], eax
        mov al, [sel_drv]
        mov [si+8], al
.hit:
        mov [si+4], edx
        inc dword [iso_tick]
        mov eax, [iso_tick]
        mov [si+9], eax
        mov ax, cx
        pop edi
        pop si
        pop cx
        pop bx
        ret

; fentry es una carpeta ISO recién encontrada -> AX = manejador
iso_dirh:
        push edx
        movzx eax, word [fentry+20]
        shl eax, 16
        mov ax, [fentry+26]
        mov edx, [ife_dsize]
        call iso_handle
        pop edx
        ret

; fentry es una carpeta -> EAX = su clúster (FAT) o su manejador (ISO)
dir_clus:
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz fent_clus
        call iso_dirh
        movzx eax, ax
        ret

; como find_entry: AX = carpeta, CX = índice inicial, SI = patrón, DL = atrib.
iso_find_entry:
        push eax
        push bx
        push si
        push di
        push dx
        push es
        push ds
        pop es
        mov [ife_pat], si
        mov [ife_attr], dl
        mov [ife_start], cx
        ; etiqueta de volumen (solo con atributo 08h)
        cmp dl, 0x08
        jne .dir
        test cx, cx
        jnz .nf
        mov eax, 16 * 4
        call cache_read
        jc .nf
        mov si, secbuf+40
        mov di, fentry
        mov cx, 11
        rep movsb
        mov byte [fentry+11], 0x08
        xor cx, cx
        jmp .found
.dir:
        call iso_dir
        xor ebx, ebx                ; posición dentro de la carpeta
        mov word [ife_n], 0
.loop:
        cmp ebx, [ife_size]
        jae .nf
        mov eax, ebx
        shr eax, 11
        add eax, [ife_ext]
        call iso_block
        jc .nf
        mov si, bx
        and si, 2047
        add si, isobuf
        movzx ax, byte [si]
        test ax, ax
        jnz .rec
        ; relleno al final del bloque: saltar al siguiente
        or ebx, 2047
        inc ebx
        jmp .loop
.rec:
        movzx eax, ax
        add ebx, eax
        mov cx, [ife_n]
        inc word [ife_n]
        cmp cx, [ife_start]
        jb .loop
        call iso_record             ; SI = registro -> fentry
        ; filtro de atributos (como en FAT)
        mov al, [ife_attr]
        not al
        and al, [fentry+11]
        test al, 0x16
        jnz .loop
        ; nombre
        mov si, [ife_pat]
        mov di, fentry
        push cx
        mov cx, 11
.c:
        mov al, [si]
        cmp al, '?'
        je .ok
        cmp al, [di]
        jne .bad
.ok:
        inc si
        inc di
        loop .c
        pop cx
.found:
        pop es
        pop dx
        pop di
        pop si
        pop bx
        pop eax
        clc
        ret
.bad:
        pop cx
        jmp .loop
.nf:
        pop es
        pop dx
        pop di
        pop si
        pop bx
        pop eax
        stc
        ret

; registro de directorio ISO en SI -> fentry (nombre 8.3, atributos, fecha)
iso_record:
        push eax
        push bx
        push cx
        push si
        push di
        mov di, fentry
        mov cx, 16
        xor ax, ax
        rep stosw
        mov di, fentry
        mov cx, 11
        mov al, ' '
        rep stosb
        movzx cx, byte [si+32]
        lea bx, [si+33]
        cmp cx, 1
        jne .name
        cmp byte [bx], 1
        ja .name
        mov byte [fentry], '.'
        cmp byte [bx], 0
        je .attr
        mov byte [fentry+1], '.'
        jmp .attr
.name:
        mov di, fentry
        xor dx, dx                  ; columna dentro de la parte
        mov ah, 8
.n:
        jcxz .attr
        mov al, [bx]
        inc bx
        dec cx
        cmp al, ';'
        je .attr
        cmp al, '.'
        jne .ch
        mov di, fentry+8
        xor dx, dx
        mov ah, 3
        jmp .n
.ch:
        cmp al, 'a'
        jb .up
        cmp al, 'z'
        ja .up
        sub al, 32
.up:
        cmp dl, ah
        jae .n
        mov [di], al
        inc di
        inc dx
        jmp .n
.attr:
        mov al, 0x01                ; solo lectura
        test byte [si+25], 2
        jz .f
        mov al, 0x11                ; carpeta
.f:
        test byte [si+25], 1
        jz .h
        or al, 0x02                 ; oculto
.h:
        mov [fentry+11], al
        ; fecha y hora
        movzx ax, byte [si+18]      ; años desde 1900
        sub ax, 80
        jae .y
        xor ax, ax
.y:
        shl ax, 4
        or al, [si+19]
        shl ax, 5
        or al, [si+20]
        mov [fentry+24], ax
        movzx ax, byte [si+21]
        shl ax, 6
        or al, [si+22]
        shl ax, 5
        mov cl, [si+23]
        shr cl, 1
        or al, cl
        mov [fentry+22], ax
        ; extensión y tamaño
        mov eax, [si+2]
        mov edx, [si+10]
        mov [fentry+28], edx
        test byte [fentry+11], 0x10
        jz .file
        mov [ife_dsize], edx        ; carpeta: el tamaño va aparte (se enseña 0)
        mov dword [fentry+28], 0
.file:
        mov [fentry+26], ax
        shr eax, 16
        mov [fentry+20], ax
        pop di
        pop si
        pop cx
        pop bx
        pop eax
        ret

; leer de un fichero ISO (contiguo); mismo contrato que el bucle de file_read
iso_file_read:
.loop:
        cmp word [fr_left], 0
        je .out
        mov eax, [di+SFT_SIZE]
        sub eax, [di+SFT_POS]
        jbe .out
        push eax
        call sft_first
        shl eax, 2                  ; bloques de 2048 -> sectores de 512
        mov edx, [di+SFT_POS]
        shr edx, 9
        add eax, edx
        call cache_read
        pop eax
        jc .err
        mov si, [di+SFT_POS]
        and si, 511
        mov cx, 512
        sub cx, si
        movzx ecx, cx
        cmp eax, ecx
        jae .c1
        mov ecx, eax
.c1:
        cmp cx, [fr_left]
        jbe .c2
        mov cx, [fr_left]
.c2:
        push es
        push di
        les di, [fr_off]
        add si, secbuf
        push cx
        rep movsb
        pop cx
        mov [fr_off], di
        pop di
        pop es
        movzx ecx, cx
        add [di+SFT_POS], ecx
        sub [fr_left], cx
        add [fr_done], cx
        jmp .loop
.out:
        clc
        ret
.err:
        stc
        ret

; -----------------------------------------------------------------------------
;  Disco: lectura y escritura de sectores por BIOS INT 13h (CHS o LBA)
; -----------------------------------------------------------------------------
; EAX = sector relativo a la unidad seleccionada, ES:BX = búfer -> CF
read_sector:
        mov byte [io_cmd], 2
        jmp disk_io
write_sector:
        mov byte [io_cmd], 3
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .w
        stc                         ; un CD/DVD no se puede escribir
        ret
.w:
        call disk_io
        jnc .r
        ; No se ha podido escribir (disco protegido, quitado o estropeado).
        ; Se apunta para que la función de INT 21h en curso termine con
        ; error en vez de decir que todo fue bien (wr_check), y la caché se
        ; da por mala: lo que hay en memoria ya no es lo que hay en el disco.
        mov dword [cache_lba], 0xFFFFFFFF
        push ax
        mov al, 0x1D                ; fallo de escritura
        test byte [cur_drv+D_FLAGS], DF_DRIVER
        jnz .drv
        cmp byte [io_st], 3
        jne .c
        mov al, 0x13                ; protegido contra escritura
        jmp .c
.drv:
        cmp byte [dreq+3], 0
        jne .c
        mov al, 0x13
.c:
        cmp byte [io_nrdy], 0
        je .s
        mov al, 0x15                ; unidad no preparada
.s:
        mov [wr_fail], al
        pop ax
        stc
.r:
        ret

; Al acabar una función de INT 21h: si alguna escritura en disco falló y la
; función iba a decir que todo fue bien, devuelve el error (CF y AX = 13h
; protegido, 15h no preparada, 1Dh fallo de escritura; AL = FFh o 1 en las
; de FCB). MS-DOS lo avisa con el error crítico (Anular, Repetir, Fallo).
wr_check:
        cmp byte [wr_fail], 0
        jne .f
        ret
.f:
        mov al, [wr_fn]
        mov si, wr_fns
.l:
        mov ah, [si]
        inc si
        test ah, ah
        jz .fcb
        cmp al, ah
        jne .l
        test byte [F_FL], 1
        jnz .r                      ; ya salía con error
        cmp al, 0x3C
        je .cl
        cmp al, 0x5A
        je .cl
        cmp al, 0x5B
        je .cl
        cmp al, 0x6C
        jne .err
.cl:
        ; se creó (o se vació) a medias: el handle no se entrega
        mov bx, [F_AX]
        call get_sft
        jc .err
        mov al, 0xFF
        call jft_set
        mov byte [di+SFT_REF], 0
.err:
        movzx ax, byte [wr_fail]
        jmp ret_err
.fcb:
        cmp al, 0x10
        je .ff
        cmp al, 0x13
        je .ff
        cmp al, 0x16
        je .ff
        cmp al, 0x17
        je .ff
        cmp al, 0x15
        je .f1
        cmp al, 0x22
        je .f1
        cmp al, 0x28
        jne .r
        mov word [F_CX], 0
.f1:
        mov byte [F_AL], 1
        ret
.ff:
        mov byte [F_AL], 0xFF
.r:
        ret
        section .low
wr_fns      db 0x39, 0x3A, 0x3C, 0x3E, 0x40, 0x41, 0x43, 0x56, 0x5A, 0x5B, 0x68, 0x6C, 0
        section .text
; con aviso de error crítico (INT 24h) si falla dentro de INT 21h
disk_io:
        call disk_io_raw
        jnc .r
        call crit_ask               ; -> AL: 0 ignorar, 1 reintentar, 2 anular, 3 descartar
        cmp al, 1
        je disk_io
        cmp al, 0
        je .ign
        cmp al, 2
        je crit_abort
        stc
.r:
        ret
.ign:
        clc
        ret

disk_io_raw:
        mov byte [io_isdrv], 0
        test byte [cur_drv+D_FLAGS], DF_DRIVER
        jz .bios
        mov byte [io_isdrv], 1
        jmp drv_block_io
.bios:
        ; Destino en la memoria superior o en el marco EMS (con HSPEMM son
        ; páginas que apuntan a otra RAM): la BIOS trabaja con direcciones
        ; físicas (DMA de la disquetera, controladoras USB/AHCI), así que el
        ; sector pasa por un búfer del núcleo, en memoria convencional.
        ; Lo mismo si el sector cruza una frontera de 64 KB: el DMA de la
        ; disquetera no puede (la BIOS da el error 09h). Los búferes del
        ; núcleo no la cruzan, pero INT 25h/26h y las lecturas directas van
        ; al búfer del programa, esté donde esté.
        push ax
        mov ax, es
        cmp ax, 0x9FE0
        jae .bnc
        shl ax, 4
        add ax, bx
        cmp ax, 0xFE00
        ja .bnc
        pop ax
        jmp .lowbuf
.bnc:
        pop ax
        push es
        push bx
        push si
        push di
        push cx
        cld
        cmp byte [io_cmd], 3
        jne .bn1
        push ds
        mov si, bx
        mov di, bnc_buf
        push es
        push ds
        pop es
        pop ds
        mov cx, 256
        rep movsw
        pop ds
.bn1:
        push ds
        pop es
        mov bx, bnc_buf
        call disk_io_raw
        pop cx
        pop di
        pop si
        pop bx
        pop es
        jc .bnr
        cmp byte [io_cmd], 2
        jne .bnok
        push si
        push di
        push cx
        mov si, bnc_buf
        mov di, bx
        mov cx, 256
        cld
        rep movsw
        pop cx
        pop di
        pop si
.bnok:
        clc
.bnr:
        ret
.lowbuf:
        pushad
        add eax, [cur_drv+D_START]
        mov di, 3
.retry:
        test byte [cur_drv+D_FLAGS], DF_LBA
        jz .chs
        mov byte [dap], 16
        mov byte [dap+1], 0
        mov word [dap+2], 1
        mov [dap+4], bx
        mov [dap+6], es
        mov [dap+8], eax
        mov dword [dap+12], 0
        push eax
        mov ah, [io_cmd]
        or ah, 0x40
        xor al, al
        mov dl, [cur_drv+D_BIOS]
        mov si, dap
        push bp
        call KSEG:l_int13
        pop bp
        mov [io_st], ah
        pop eax
        jnc .ok
        jmp .err
.chs:
        push eax
        xor edx, edx
        movzx ecx, word [cur_drv+D_SPT]
        test ecx, ecx
        jz .chsbad
        div ecx
        inc dx
        mov cx, dx
        xor edx, edx
        movzx esi, word [cur_drv+D_HEADS]
        test esi, esi
        jz .chsbad
        div esi
        cmp eax, 1023
        ja .chsbad
        mov dh, dl
        mov ch, al
        shl ah, 6
        or cl, ah
        mov dl, [cur_drv+D_BIOS]
        mov ah, [io_cmd]
        mov al, 1
        push bp
        call KSEG:l_int13
        pop bp
        mov [io_st], ah
        pop eax
        jnc .ok
.err:
        cmp byte [io_st], 0x80      ; sin respuesta: no hay disco
        je .nr
        cmp byte [io_st], 0xAA
        je .nr
        cmp byte [io_st], 0xC0      ; sin disco (algunas BIOS)
        je .nr
        cmp byte [io_st], 0x20      ; SeaBIOS: disquetera vacía
        jne .er
        cmp byte [cur_drv+D_BIOS], 0x80
        jae .er
.nr:
        mov byte [io_nrdy], 1
.er:
        push eax
        xor ax, ax
        mov dl, [cur_drv+D_BIOS]
        push bp
        call KSEG:l_int13
        pop bp
        pop eax
        dec di
        jnz .retry
        popad
        stc
        ret
.chsbad:
        pop eax
        popad
        stc
        ret
.ok:
        popad
        clc
        ret

; EAX = sector relativo -> copia en secbuf (caché de un sector)
cache_read:
        push edx
        mov edx, eax
        add edx, [cur_drv+D_START]
        cmp edx, [cache_lba]
        jne .miss
        push ax
        mov al, [cur_drv+D_BIOS]
        cmp al, [cache_bios]
        pop ax
        je .hit
.miss:
        push es
        push bx
        push ds
        pop es
        mov bx, secbuf
        call read_sector
        pop bx
        pop es
        jc .err
        mov [cache_lba], edx
        mov [cache_rel], eax
        push ax
        mov al, [cur_drv+D_BIOS]
        mov [cache_bios], al
        pop ax
.hit:
        mov [cache_rel], eax
        pop edx
        clc
        ret
.err:
        mov dword [cache_lba], 0xFFFFFFFF
        pop edx
        stc
        ret

; -----------------------------------------------------------------------------
;  FAT12 / FAT16 (la FAT se lee por sectores, con su propia caché)
; -----------------------------------------------------------------------------
; EAX = sector de FAT relativo -> fatsec
fat_load_sec:
        push edx
        mov edx, eax
        add edx, [cur_drv+D_START]
        cmp edx, [fatc_lba]
        jne .m
        push ax
        mov al, [cur_drv+D_BIOS]
        cmp al, [fatc_bios]
        pop ax
        je .h
.m:
        call fat_flush
        push es
        push bx
        push ds
        pop es
        mov bx, fatsec
        call read_sector
        pop bx
        pop es
        jc .e
        mov [fatc_lba], edx
        mov [fatc_rel], eax
        push ax
        mov al, [sel_drv]
        mov [fatc_drv], al
        pop ax
        push ax
        mov al, [cur_drv+D_BIOS]
        mov [fatc_bios], al
        pop ax
.h:
        pop edx
        clc
        ret
.e:
        mov dword [fatc_lba], 0xFFFFFFFF
        pop edx
        stc
        ret

; ECX = desplazamiento dentro de la FAT -> DL = byte; CF
fat_byte:
        push eax
        push ecx
        push bx
        mov eax, ecx
        shr eax, 9
        add eax, [cur_drv+D_FATLBA]
        call fat_load_sec
        jc .e
        mov bx, cx
        and bx, 511
        mov dl, [fatsec+bx]
        clc
.e:
        pop bx
        pop ecx
        pop eax
        ret

; Los números de clúster van en registros de 32 bits. En FAT12 y FAT16 solo
; cuenta la mitad baja (la alta se pone a cero aquí): quien llama con AX
; sigue valiendo.
%macro CLUS32 2                     ; registro de 32 bits, su mitad baja
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jnz %%s
        movzx %1, %2
%%s:
%endmacro

; EAX = clúster -> EAX = siguiente (CLUS_END = fin de cadena o error; así
; AX = 0xFFFF, como antes). Lo de CLUS_EOC para arriba es «no hay más».
fat_next:
        push ecx
        push edx
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jnz .f32
        movzx ecx, ax
        test byte [cur_drv+D_FLAGS], DF_FAT16
        jnz .f16
        mov edx, ecx
        shr edx, 1
        add ecx, edx
        push ax
        call fat_byte
        jc .e12
        mov [fn_lo], dl
        inc ecx
        call fat_byte
        jc .e12
        mov [fn_lo+1], dl
        pop ax
        test al, 1
        movzx eax, word [fn_lo]
        jz .even
        shr ax, 4
        jmp .c12
.even:
        and ax, 0x0FFF
.c12:
        cmp ax, 0x0FF7
        jb .r
        jmp .end
.e12:
        pop ax
        jmp .end
.f16:
        shl ecx, 1
        call fat_byte
        jc .end
        mov [fn_lo], dl
        inc ecx
        call fat_byte
        jc .end
        mov [fn_lo+1], dl
        movzx eax, word [fn_lo]
        cmp ax, 0xFFF7
        jb .r
.end:
        mov eax, CLUS_END
.r:
        pop edx
        pop ecx
        ret
        ; FAT32: 128 entradas de 32 bits por sector (los 4 bits altos, que
        ; están reservados, no cuentan)
.f32:
        mov ecx, eax
        sub ecx, 2
        cmp ecx, [cur_drv+D_NCLUS]
        jae .end                    ; fuera del disco
        mov ecx, eax
        shr eax, 7
        add eax, [cur_drv+D_FATLBA]
        call fat_load_sec
        jc .end
        and ecx, 127
        mov eax, [fatsec+ecx*4]
        and eax, 0x0FFFFFFF
        cmp eax, CLUS_EOC
        jb .r
        jmp .end

; EAX = clúster -> CF si no es uno de los de datos del disco (2...)
clus_ok:
        push eax
        sub eax, 2
        cmp eax, [cur_drv+D_NCLUS]
        cmc
        pop eax
        ret

; EAX = clúster -> EAX = primer sector relativo
clus_lba:
        push edx
        CLUS32 eax, ax
        sub eax, 2
        movzx edx, word [cur_drv+D_SPCW]
        imul eax, edx
        add eax, [cur_drv+D_DATALBA]
        pop edx
        ret

; clústeres libres de la unidad seleccionada -> EAX. Se cuentan una vez por
; montaje (en FAT32 vale la cuenta del sector FSInfo, como en MS-DOS 7.1) y
; después se llevan al día en fat_set.
fat_free_count:
        push bx
        movzx bx, byte [sel_drv]
        shl bx, 2
        mov eax, [fs_free+bx]
        cmp eax, 0xFFFFFFFF
        jne .r
        push ecx
        push edx
        push si
        xor edx, edx                ; libres
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jnz .f32
        mov ecx, 2
.l:
        mov eax, ecx
        sub eax, 2
        cmp eax, [cur_drv+D_NCLUS]
        jae .d
        mov eax, ecx
        call fat_next
        test eax, eax
        jnz .n
        inc edx
.n:
        inc ecx
        jmp .l
        ; FAT32: sector a sector (una FAT de 200 GB son 6 millones de entradas)
.f32:
        mov ecx, [cur_drv+D_NCLUS]
        add ecx, 2                  ; entradas que quedan (con las 2 primeras)
        mov eax, [cur_drv+D_FATLBA]
.s:
        call fat_load_sec
        jc .d
        mov si, fatsec
.e:
        test dword [si], 0x0FFFFFFF
        jnz .u
        inc edx
.u:
        add si, 4
        dec ecx
        jz .d
        cmp si, fatsec+512
        jb .e
        inc eax
        jmp .s
.d:
        mov eax, edx
        mov [fs_free+bx], eax
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .nd
        shr bx, 2
        mov byte [fs_dirty+bx], 1   ; al sector FSInfo
        mov byte [fs_any], 1
        shl bx, 2
.nd:
        pop si
        pop edx
        pop ecx
.r:
        pop bx
        ret

; FAT32, al montar: la cuenta de libres y el siguiente libre del sector
; FSInfo, si son creíbles (firmas en su sitio y valores dentro del disco)
fsinfo_load:
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .r
        cmp word [cur_drv+D_FSINFO], 0
        je .r
        pushad
        movzx eax, word [cur_drv+D_FSINFO]
        call cache_read
        jc .x
        call fsinfo_sig
        jne .x
        movzx bx, byte [sel_drv]
        shl bx, 2
        mov eax, [secbuf+488]
        cmp eax, [cur_drv+D_NCLUS]
        ja .nf
        mov [fs_free+bx], eax
.nf:
        mov eax, [secbuf+492]
        mov edx, eax
        sub edx, 2
        cmp edx, [cur_drv+D_NCLUS]
        jae .x
        mov [cur_drv+D_HINT], eax
        call drv_store
.x:
        popad
.r:
        ret

; ¿secbuf es un sector FSInfo? -> ZF
fsinfo_sig:
        cmp dword [secbuf], 0x41615252
        jne .r
        cmp dword [secbuf+484], 0x61417272
        jne .r
        cmp dword [secbuf+508], 0xAA550000
.r:
        ret

; llevar al disco la cuenta de libres de las unidades FAT32 que la han
; cambiado (al acabar la función de INT 21h en curso)
fsinfo_flush:
        cmp byte [fs_any], 0
        jne .go
        ret
.go:
        pushad
        mov byte [fs_any], 0
        mov al, [sel_drv]
        mov [fsf_sel], al
        xor bx, bx
.l:
        cmp byte [fs_dirty+bx], 0
        je .n
        mov byte [fs_dirty+bx], 0
        mov al, bl
        call select_raw
        jc .n
        mov al, [cur_drv+D_FLAGS]
        and al, DF_FAT32 | DF_MOUNTED
        cmp al, DF_FAT32 | DF_MOUNTED
        jne .n
        cmp word [cur_drv+D_FSINFO], 0
        je .n
        movzx eax, word [cur_drv+D_FSINFO]
        call cache_read
        jc .n
        call fsinfo_sig
        jne .n
        mov si, bx
        shl si, 2
        mov eax, [fs_free+si]
        mov edx, [cur_drv+D_HINT]
        cmp edx, 2
        jae .h
        mov edx, 0xFFFFFFFF         ; (no se sabe)
.h:
        cmp eax, [secbuf+488]
        jne .w
        cmp edx, [secbuf+492]
        je .n
.w:
        mov [secbuf+488], eax
        mov [secbuf+492], edx
        call cache_write
.n:
        inc bx
        cmp bl, [ndrives]
        jb .l
        mov al, [fsf_sel]
        call select_raw
        popad
        ret

; -----------------------------------------------------------------------------
;  Directorios
; -----------------------------------------------------------------------------
; EAX = clúster del directorio (0 = raíz), CX = índice -> SI = entrada en secbuf
; CF=1 si el índice sale del directorio. En FAT32 la raíz es una cadena de
; clústeres como las demás carpetas (empieza en D_ROOTCLUS).
dir_get:
        push eax
        push ebx
        push cx
        push dx
        mov [dg_idx], cx
        CLUS32 eax, ax
        test eax, eax
        jnz .sub
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .root
        mov eax, [cur_drv+D_ROOTCLUS]
        jmp .sub
.root:
        cmp cx, [cur_drv+D_ROOTENT]
        jae .end
        movzx eax, cx
        shr eax, 4
        add eax, [cur_drv+D_ROOTLBA]
        jmp .read
.sub:
        mov ebx, eax
        mov ax, cx
        xor dx, dx
        div word [cur_drv+D_EPC]
        mov cx, ax
        mov eax, ebx
        mov [dg_in], dx
.walk:
        call clus_ok
        jc .end
        jcxz .got
        call fat_next
        dec cx
        jmp .walk
.got:
        call clus_lba
        movzx edx, word [dg_in]
        shr edx, 4
        add eax, edx
.read:
        call cache_read
        jc .end
        mov si, [dg_idx]
        and si, 15
        shl si, 5
        add si, secbuf
        pop dx
        pop cx
        pop ebx
        pop eax
        clc
        ret
.end:
        pop dx
        pop cx
        pop ebx
        pop eax
        stc
        ret

; fentry -> EAX = su primer clúster (en FAT32, con la parte alta de +20)
fent_clus:
        movzx eax, word [fentry+26]
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .r
        mov ax, [fentry+20]
        shl eax, 16
        mov ax, [fentry+26]
.r:
        ret

; SI = entrada de directorio (en secbuf), EAX = primer clúster -> apuntado
ent_setclus:
        mov [si+26], ax
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .r
        push eax
        shr eax, 16
        mov [si+20], ax
        pop eax
.r:
        ret

; EAX = directorio, CX = índice -> EAX = sector de esa entrada y DL = su
; número dentro del sector (lo que identifica a un fichero abierto); CF
dir_ident:
        push si
        call dir_get
        pop si
        jc .r
        mov eax, [cache_rel]
        mov dl, cl
        and dl, 15
.r:
        ret

; find_entry con lo que deja walk: la carpeta (w_dir) desde el principio y
; el nombre (w_name); DL = 16h, o el que ya traiga DL (find_wname_dl)
find_wname:
        mov dl, 0x16
find_wname_dl:
        mov eax, [w_dir]
        xor cx, cx
        mov si, w_name
; EAX = directorio, CX = índice inicial, SI = patrón (11), DL = atributos
; -> CF=0: CX = índice encontrado, fentry = copia de la entrada
find_entry:
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .fat
        jmp iso_find_entry
.fat:
        push eax
        push bx
        push si
        push di
        push es
        CLUS32 eax, ax
        mov [fe_dir], eax
        mov [fe_pat], si
        push ds
        pop es
.next:
        mov eax, [fe_dir]
        call dir_get
        jc .nf
        mov bl, [si]
        test bl, bl
        jz .nf
        cmp bl, 0xE5
        je .skip
        mov bh, [si+11]
        cmp bh, 0x0F
        je .skip
        test bh, 0x08
        jz .notlab
        test dl, 0x08
        jz .skip
        jmp .cmp
.notlab:
        cmp dl, 0x08
        je .skip
        mov al, dl
        not al
        and al, bh
        test al, 0x16
        jnz .skip
.cmp:
        push cx
        push si
        mov di, [fe_pat]
        mov cx, 11
.c:
        mov al, [di]
        cmp al, '?'
        je .cok
        cmp al, [si]
        jne .bad
.cok:
        inc si
        inc di
        loop .c
        pop si
        pop cx
        mov di, fentry
        push cx
        mov cx, 16
        rep movsw
        pop cx
        pop es
        pop di
        pop si
        pop bx
        pop eax
        clc
        ret
.bad:
        pop si
        pop cx
.skip:
        inc cx
        jnz .next                   ; (65536 entradas: no hay más)
.nf:
        pop es
        pop di
        pop si
        pop bx
        pop eax
        stc
        ret

; componente DS:SI -> nombre 8.3 en DS:DI (11 bytes). SI avanza.
to11:
        push ax
        push bx
        push cx
        push di
        mov bx, di
        mov cx, 11
.f:
        mov byte [di], ' '
        inc di
        loop .f
        mov di, bx
        mov cx, 8
.n:
        mov al, [si]
        test al, al
        jz .done
        cmp al, '\'
        je .done
        inc si
        cmp al, '.'
        je .ext
        cmp al, '*'
        jne .nc
.nf:
        jcxz .n
        mov byte [di], '?'
        inc di
        dec cx
        jmp .nf
.nc:
        jcxz .n
        mov [di], al
        inc di
        dec cx
        jmp .n
.ext:
        lea di, [bx+8]
        mov cx, 3
.e:
        mov al, [si]
        test al, al
        jz .done
        cmp al, '\'
        je .done
        inc si
        cmp al, '.'                 ; otro punto: lo que sigue no cabe en 8.3
        jne .e1                     ; (y un '.' dentro del nombre lo estropea)
        xor cx, cx
        jmp .e
.e1:
        cmp al, '*'
        jne .ec
.ef:
        jcxz .e
        mov byte [di], '?'
        inc di
        dec cx
        jmp .ef
.ec:
        jcxz .e
        mov [di], al
        inc di
        dec cx
        jmp .e
.done:
        cmp byte [bx], 0xE5         ; (auditoría 02/12/2026, K3) la σ del
        jne .d5                     ; principio (E5h, la marca de borrado) se
        mov byte [bx], 0x05         ; guarda como 05h, como MS-DOS
.d5:
        pop di
        pop cx
        pop bx
        pop ax
        ret

; nombre de 11 bytes DS:SI -> "NOMBRE.EXT",0 en ES:DI
; (solo se quitan los espacios del final: una etiqueta puede tenerlos dentro)
from11:
        push ax
        push cx
        push si
        push bx
        mov bx, di                  ; (K3: dónde empieza)
        mov cx, 8
        call .part
        add si, 8
        cmp byte [si], ' '
        jne .ext
        cmp word [si+1], '  '
        je .end
.ext:
        mov al, '.'
        stosb
        mov cx, 3
        call .part
        jmp .end
; CX octetos de DS:SI sin los espacios del final -> ES:DI
.part:
        push si
        push bx
        mov bx, cx
.t:
        cmp byte [si+bx-1], ' '
        jne .c
        dec bx
        jnz .t
.c:
        mov cx, bx
        jcxz .pd
.pc:
        lodsb
        stosb
        loop .pc
.pd:
        pop bx
        pop si
        ret
.end:
        xor al, al
        stosb
        cmp byte [es:bx], 0x05      ; (auditoría 02/12/2026, K3) 05h en el disco
        jne .e5                     ; es la σ (E5h)
        mov byte [es:bx], 0xE5
.e5:
        pop bx
        pop si
        pop cx
        pop ax
        ret

; ruta ES:SI del llamante -> npath absoluta (sin unidad ni "\" inicial)
; CF=1 y AX = error
normalize:
        push bx
        push cx
        push si
        push di
        mov di, tmpath
        mov cx, 128                 ; (K8) 127 letras y su 0 (con 127, la de 127 justas se rechazaba)
.cp:
        mov al, [es:si]
        inc si
        cmp al, '/'
        jne .c1
        mov al, '\'
.c1:
        call upcase437              ; también ñ, ç, vocales con acento...
        mov [di], al
        inc di
        test al, al
        jz .cpd
        loop .cp
        jmp .badpath                ; (auditoría, K8) más de 127: error 3, no recortada
.cpd:
        mov si, tmpath
        cmp byte [si], 0
        je .badpath
        mov al, [cur_drive]
        cmp byte [si+1], ':'
        jne .nodrv
        mov al, [si]
        sub al, 'A'
        jb .baddrv
        cmp al, NDRV
        jae .baddrv
        add si, 2
.nodrv:
        mov [op_drv], al
        call select_drive
        jc .baddrv
        mov di, npath
        cmp byte [si], '\'
        jne .rel
        inc si
        mov byte [di], 0
        jmp .loop
.rel:
        push si
        movzx si, byte [op_drv]
        imul si, si, PATHLEN
        add si, cur_paths
.rc:
        lodsb
        mov [di], al
        test al, al
        jz .rcd
        inc di
        jmp .rc
.rcd:
        pop si
.loop:
        mov al, [si]
        test al, al
        jz .ok
        cmp al, '\'
        jne .comp
        inc si
        jmp .loop
.comp:
        cmp al, '.'
        jne .app
        mov al, [si+1]
        test al, al
        jz .dot
        cmp al, '\'
        je .dot
        cmp al, '.'
        jne .app
        mov al, [si+2]
        test al, al
        jz .dotdot
        cmp al, '\'
        je .dotdot
        jmp .app
.dot:
        inc si
        jmp .loop
.dotdot:
        add si, 2
        cmp di, npath               ; por encima de la raíz no hay nada
        je .badpath
.rb:
        cmp di, npath
        je .rbd
        dec di
        cmp byte [di], '\'
        jne .rb
.rbd:
        mov byte [di], 0
        jmp .loop
.app:
        mov bh, 1                   ; (auditoría, K8) un punto por componente
        cmp di, npath
        je .ca
        mov byte [di], '\'
        inc di
.ca:
        mov al, [si]
        test al, al
        jz .ce
        cmp al, '\'
        je .ce
        cmp al, '.'                 ; (K8) el segundo: «DATOS.DBF.BAK» no es
        jne .cb                     ; DATOS.DBF (lo vaciaba); error 2, como
        dec bh                      ; MS-DOS 6.22
        js .dos
.cb:
        mov [di], al
        inc di
        inc si
        cmp di, npath + NPATH_MAX
        jae .badpath
        jmp .ca
.ce:
        mov byte [di], 0
        jmp .loop
.ok:
        pop di
        pop si
        pop cx
        pop bx
        clc
        ret
.baddrv:
        mov ax, E_DRIVE
        cmp byte [io_nrdy], 0
        je .err
        mov ax, E_NOTREADY
        jmp .err
.dos:
        mov ax, E_NOFILE
        jmp .err
.badpath:
        mov ax, E_NOPATH
.err:
        pop di
        pop si
        pop cx
        pop bx
        stc
        ret

; recorrer npath -> w_dir (directorio padre), w_name (último), w_has
walk:
        push bx
        push cx
        push dx
        push si
        push di
        mov dword [w_dir], 0
        mov byte [w_has], 0
        mov si, npath
        cmp byte [si], 0
        je .ok
.comp:
        mov di, w_name
        call to11
        cmp byte [si], 0
        je .last
        inc si
        push si
        call find_wname
        pop si
        jc .dev
        test byte [fentry+11], 0x10
        jz .nf
        call dir_clus
        mov [w_dir], eax
        jmp .comp
; \DEV\NOMBRE: como en MS-DOS, la carpeta «DEV» de la raíz (si no existe de
; verdad) es la de los dispositivos: «\DEV\PROTMAN$» es PROTMAN$ (los
; drivers NDIS 2 de Microsoft abren así el gestor de protocolos). Solo si lo
; que sigue es el último trozo y es un dispositivo.
.dev:
        cmp si, npath+4             ; el primer trozo, de 3 letras...
        jne .nf
        cmp word [w_name], 'DE'     ; ...«DEV»
        jne .nf
        cmp byte [w_name+2], 'V'
        jne .nf
        mov di, w_name
        call to11
        cmp byte [si], 0
        jne .nf
        call check_device
        jnc .nf
.last:
        mov byte [w_has], 1
.ok:
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        clc
        ret
.nf:
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        mov ax, E_NOPATH
        stc
        ret

; ruta ES:SI -> AX = clúster del directorio (para CHDIR)
resolve_dir:
        call normalize
        jc .r
        call walk
        jc .r
        mov eax, [w_dir]
        cmp byte [w_has], 0
        je .ok
        push cx
        push dx
        push si
        mov si, w_name
        xor cx, cx
        mov dl, 0x16
        call find_entry
        pop si
        pop dx
        pop cx
        jc .nf
        test byte [fentry+11], 0x10
        jz .nf
        call dir_clus
.ok:
        clc
.r:
        ret
.nf:
        mov ax, E_NOPATH
        stc
        ret


; -----------------------------------------------------------------------------
;  Ficheros: SFT y tabla de handles del PSP (JFT)
; -----------------------------------------------------------------------------
; get_sft con el BX del programa
get_sft_bx:
        mov bx, [F_BX]
; BX = handle -> DI = SFT; CF=1 (AX=6) si no es válido
get_sft:
        cmp bx, 20
        jae .bad
        push es
        mov es, [cur_psp]
        les di, [es:0x34]
        movzx di, byte [es:di+bx]
        pop es
        cmp di, 0xFF
        je .bad
        cmp di, NSFT
        jae .bad
        imul di, di, SFT_LEN
        SFT_GAP di
        add di, sft_table
        cmp byte [di+SFT_REF], 0
        je .bad
        clc
        ret
.bad:
        mov ax, E_HANDLE
        stc
        ret

; formato DOS de una entrada de dispositivo DI (tipo en SFT_TYPE, driver en
; SFT_DPTR): información de dispositivo, nombre y propietario
sft_dev_fill:
        push ax
        push si
        push cx
        push es
        mov ax, [cur_psp]
        mov [di+SFT_PSP], ax
        mov ax, 0x80D3              ; CON
        cmp byte [di+SFT_TYPE], T_CON
        je .s
        mov ax, 0x8084              ; NUL
        cmp byte [di+SFT_TYPE], T_NUL
        je .s
        les si, [di+SFT_DPTR]
        mov ax, [es:si+4]
        and ax, 0x001F
        or ax, 0x00C0
.s:
        mov [di+SFT_DEVI], ax
        ; nombre del driver (8) + 3 espacios
        les si, [di+SFT_DPTR]
        add si, 10
        mov cx, 8
        push di
        add di, SFT_NAME
.n:
        mov al, [es:si]
        mov [di], al
        inc si
        inc di
        loop .n
        mov word [di], '  '
        mov byte [di+2], ' '
        pop di
        pop es
        pop cx
        pop si
        pop ax
        ret

; DI = entrada de la SFT -> AX = índice
sft_index:
        push dx
        push cx
        mov ax, di
        sub ax, sft_table
        cmp ax, SFT_N1*SFT_LEN
        jb .b1
        sub ax, 6
.b1:
        xor dx, dx
        mov cx, SFT_LEN
        div cx
        pop cx
        pop dx
        ret

; -> DI = SFT libre, AL = índice
sft_alloc:
        mov di, sft_table + 3*SFT_LEN
        mov al, 3
.l:
        cmp byte [di+SFT_REF], 0
        je .ok
        add di, SFT_LEN
        inc al
        cmp al, SFT_N1
        jne .nb
        add di, 6
.nb:
        cmp al, NSFT
        jb .l
        mov ax, E_NOHANDLES
        stc
        ret
.ok:
        push ax
        push cx
        push di
        push es
        push ds
        pop es
        mov cx, SFT_LEN
        xor al, al
        rep stosb
        pop es
        pop di
        pop cx
        pop ax
        clc
        ret

; -> BX = handle libre en el PSP actual
jft_alloc:
        push es
        push di
        mov es, [cur_psp]
        les di, [es:0x34]
        xor bx, bx
.l:
        cmp byte [es:di+bx], 0xFF
        je .ok
        inc bx
        cmp bx, 20
        jb .l
        pop di
        pop es
        mov ax, E_NOHANDLES
        stc
        ret
.ok:
        pop di
        pop es
        clc
        ret

; BX = handle, AL = índice SFT
jft_set:
        push es
        push di
        mov es, [cur_psp]
        les di, [es:0x34]
        mov [es:di+bx], al
        pop di
        pop es
        ret

; DI = SFT, ES:BX = destino, CX = bytes -> AX = leídos; CF en error de disco
file_read:
        push bx
        push cx
        push dx
        push si
        mov [fr_off], bx
        mov [fr_seg], es
        mov [fr_left], cx
        mov word [fr_done], 0
        push ax
        mov al, [di+SFT_DRV]
        call select_drive
        pop ax
        jc .err
        call sft_disk_ok
        jc .err
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .loop
        call iso_file_read
        jc .err
        jmp .out
.loop:
        cmp word [fr_left], 0
        je .out
        mov eax, [di+SFT_SIZE]
        sub eax, [di+SFT_POS]
        jbe .out
        push eax
        mov eax, [di+SFT_POS]
        xor edx, edx
        movzx ecx, word [bpc]
        div ecx
        call sft_seek_clus
        jc .errp
        mov si, dx
        movzx ecx, si
        shr ecx, 9
        call clus_lba
        add eax, ecx
        call cache_read
        jc .errp
        and si, 511
        mov cx, 512
        sub cx, si
        pop eax
        movzx ecx, cx
        cmp eax, ecx
        jae .c1
        mov ecx, eax
.c1:
        cmp cx, [fr_left]
        jbe .c2
        mov cx, [fr_left]
.c2:
        push es
        push di
        les di, [fr_off]
        add si, secbuf
        push cx
        rep movsb
        pop cx
        mov [fr_off], di
        pop di
        pop es
        movzx ecx, cx
        add [di+SFT_POS], ecx
        sub [fr_left], cx
        add [fr_done], cx
        jmp .loop
.errp:
        pop eax
.err:
        mov ax, [fr_done]
        pop si
        pop dx
        pop cx
        pop bx
        stc
        ret
.out:
        mov ax, [fr_done]
        pop si
        pop dx
        pop cx
        pop bx
        clc
        ret

; DI = SFT -> EAX = su primer clúster
sft_first:
        movzx eax, word [di+SFT_CLUSH]
        shl eax, 16
        mov ax, [di+SFT_CLUS]
        ret
; DI = SFT, EAX = su primer clúster
sft_setfirst:
        mov [di+SFT_CLUS], ax
        ror eax, 16
        mov [di+SFT_CLUSH], ax
        ror eax, 16
        ret
; DI = SFT -> EBX = clúster relativo en caché (24 bits; FFFFFFh = ninguno) y
; ECX = ese clúster
sft_cache_get:
        movzx ebx, byte [di+SFT_CIXH]
        shl ebx, 16
        mov bx, [di+SFT_CIX]
        movzx ecx, word [di+SFT_CCLH]
        shl ecx, 16
        mov cx, [di+SFT_CCL]
        ret
sft_cache_set:
        mov [di+SFT_CIX], bx
        mov [di+SFT_CCL], cx
        ror ebx, 16
        mov [di+SFT_CIXH], bl
        ror ebx, 16
        ror ecx, 16
        mov [di+SFT_CCLH], cx
        ror ecx, 16
        ret
sft_cache_bad:
        mov word [di+SFT_CIX], 0xFFFF
        mov byte [di+SFT_CIXH], 0xFF
        ret

; DI = SFT de un fichero recién escrito o recortado: las otras SFT abiertas
; sobre la misma entrada de directorio toman su primer clúster, tamaño,
; fecha y hora (y olvidan su clúster en caché). Antes cada una seguía con lo
; suyo: al cerrar ganaba la última (tamaño viejo encima del nuevo) y, en un
; fichero vacío, cada handle reservaba su propia cadena (grupos perdidos).
sft_sync:
        cmp byte [di+SFT_TYPE], T_FILE
        jne .rr
        pushad
        mov eax, [di+SFT_DSEC]
        cmp eax, 0xFFFFFFFF
        je .r
        mov dl, [di+SFT_DIDX]
        mov bh, [di+SFT_DRV]
        mov si, sft_table
        xor bl, bl
.l:
        call sft_same
        jc .r
        cmp si, di
        je .n
        push di
        push si
        lea si, [di+SFT_CLUS]       ; primer clúster, hora, fecha y tamaño
        pop di                      ; (0Bh-14h, seguidos)
        push di
        add di, SFT_CLUS
        mov cx, SFT_SIZE + 4 - SFT_CLUS
        push es
        push ds
        pop es
        rep movsb
        pop es
        pop si
        pop di
        mov cx, [di+SFT_CLUSH]
        mov [si+SFT_CLUSH], cx
        mov word [si+SFT_CIX], 0xFFFF
        mov byte [si+SFT_CIXH], 0xFF
.n:
        call sft_step
        jmp .l
.r:
        popad
.rr:
        ret

; DI = SFT, EAX = índice de clúster dentro del fichero -> EAX = clúster
sft_seek_clus:
        push ebx
        push ecx
        push edx
        mov edx, eax
        call sft_cache_get
        cmp edx, ebx
        jae .walk
        call sft_first
        mov ecx, eax
        xor ebx, ebx
.walk:
        mov eax, ecx
        call clus_ok
        jc .fail
        cmp ebx, edx
        je .done
        call fat_next
        mov ecx, eax
        inc ebx
        jmp .walk
.done:
        call sft_cache_set
        mov eax, ecx
        pop edx
        pop ecx
        pop ebx
        clc
        ret
.fail:
        pop edx
        pop ecx
        pop ebx
        stc
        ret

; rellenar la SFT DI con fentry (índice CX en w_dir)
sft_fill_file:
        mov byte [di+SFT_REF], 1
        ; huella del disco en el que está: si luego cambian el disquete con
        ; el fichero abierto, no se toca el disco nuevo (sft_disk_ok)
        push bx
        movzx bx, byte [sel_drv]
        shl bx, 2
        mov eax, [vol_ser+bx]
        mov [di+SFT_VSER], eax
        pop bx
        mov al, [sel_drv]
        mov [di+SFT_DRV], al
        ; formato DOS: unidad + "no escrito", DPB, nombre y propietario
        movzx ax, al
        or al, 0x40
        mov [di+SFT_DEVI], ax
        movzx ax, byte [sel_drv]
        imul ax, ax, DPB_LEN
        add ax, dpb_tab
        mov [di+SFT_DPTR], ax
        mov word [di+SFT_DPTR+2], KSEG
        mov ax, [cur_psp]
        mov [di+SFT_PSP], ax
        push si
        push di
        push cx
        push es
        push ds
        pop es
        mov si, fentry
        add di, SFT_NAME
        mov cx, 11
        rep movsb
        pop es
        pop cx
        pop di
        pop si
        mov byte [di+SFT_TYPE], T_FILE
        mov al, [fentry+11]
        mov [di+SFT_ATTR], al
        mov ax, [fentry+26]
        mov [di+SFT_CLUS], ax
        xor ax, ax
        test byte [cur_drv+D_FLAGS], DF_FAT32 | DF_ISO
        jz .lo
        mov ax, [fentry+20]         ; parte alta del clúster (FAT32) o del
.lo:                                ; sector inicial (ISO 9660)
        mov [di+SFT_CLUSH], ax
        mov eax, [fentry+28]
        mov [di+SFT_SIZE], eax
        mov dword [di+SFT_POS], 0
        call sft_cache_bad
        ; quién es: el sector de su entrada de directorio y su número en él
        test byte [cur_drv+D_FLAGS], DF_ISO
        jnz .iso
        push edx
        mov eax, [w_dir]
        call dir_ident
        jnc .idok
        mov eax, 0xFFFFFFFF
.idok:
        mov [di+SFT_DSEC], eax
        mov [di+SFT_DIDX], dl
        pop edx
        jmp .idd
.iso:
        mov [di+SFT_DSEC], cx
        mov ax, [w_dir]
        mov [di+SFT_DSEC+2], ax
.idd:
        mov ax, [fentry+22]
        mov [di+SFT_TIME], ax
        mov ax, [fentry+24]
        mov [di+SFT_DATE], ax
        ; si ya estaba abierto y escrito por otra SFT, lo de esa manda (su
        ; tamaño y su cadena van por delante de la entrada del disco)
        test byte [cur_drv+D_FLAGS], DF_ISO
        jnz .r
        pushad
        mov eax, [di+SFT_DSEC]
        mov dl, [di+SFT_DIDX]
        mov bh, [di+SFT_DRV]
        mov si, sft_table
        xor bl, bl
.al:
        call sft_same
        jc .na
        cmp si, di
        jne .got
        call sft_step
        jmp .al
.got:
        mov di, si
        call sft_sync
.na:
        popad
.r:
        ret

; DI = SFT de un fichero cuya unidad se acaba de seleccionar -> CF si el
; disco que hay ahora no es el que había al abrirlo. MS-DOS pide que se
; vuelva a poner («cambio de disco no válido»); aquí la operación falla, que
; es lo que importa: no se lee ni se escribe en el disco equivocado.
sft_disk_ok:
        push eax
        push bx
        movzx bx, byte [di+SFT_DRV]
        shl bx, 2
        mov eax, [vol_ser+bx]
        cmp eax, [di+SFT_VSER]
        pop bx
        pop eax
        je .ok
        stc
        ret
.ok:
        clc
        ret

; abrir ES:SI -> DI = SFT rellena (no asigna handle). CF/AX
open_path:
        call normalize
        jc .r
        call walk
        jc .r
        cmp byte [w_has], 0
        je .nf
        call name_nowild
        jc .nf
        call sft_alloc
        jc .r
        call check_device
        jnc .file
        mov byte [di+SFT_REF], 1
        mov [di+SFT_TYPE], al
        mov eax, [cd_hdr]
        mov [di+SFT_SIZE], eax
        mov [di+SFT_DPTR], eax
        call sft_dev_fill
        clc
        ret
.file:
        push si
        call find_wname
        pop si
        jc .nf
        test byte [fentry+11], 0x10
        jnz .acc                    ; una carpeta no se abre: acceso denegado
        call sft_fill_file
        clc
.r:
        ret
.acc:
        mov ax, E_ACCESS
        stc
        ret
.nf:
        mov ax, E_NOFILE
        stc
        ret

; -----------------------------------------------------------------------------
;  Escritura: FAT, directorios y ficheros
; -----------------------------------------------------------------------------
; escribir secbuf en su sector
cache_write:
        push eax
        push bx
        push es
        push ds
        pop es
        mov eax, [cache_rel]
        mov bx, secbuf
        call write_sector
        pop es
        pop bx
        pop eax
        ret

; EAX = sector relativo -> secbuf a cero y asociado a ese sector
cache_blank:
        push eax
        push cx
        push di
        push es
        push ds
        pop es
        mov di, secbuf
        mov cx, 256
        push ax
        xor ax, ax
        rep stosw
        pop ax
        mov [cache_rel], eax
        add eax, [cur_drv+D_START]
        mov [cache_lba], eax
        mov al, [cur_drv+D_BIOS]
        mov [cache_bios], al
        pop es
        pop di
        pop cx
        pop eax
        ret

; escribir el sector de FAT modificado en todas las copias
fat_flush:
        cmp byte [fat_dirty], 0
        jne .go
        ret
.go:
        pushad
        push es
        mov al, [sel_drv]
        push ax
        mov al, [fatc_drv]
        cmp al, [sel_drv]
        je .same
        call select_raw
.same:
        mov eax, [fatc_rel]
        movzx cx, byte [cur_drv+D_NFATS]
        push ds
        pop es
        mov bx, fatsec
.l:
        call write_sector
        jnc .wok
        mov dword [fatc_lba], 0xFFFFFFFF    ; la copia en memoria no vale
.wok:
        add eax, [cur_drv+D_SPF]
        loop .l
        mov byte [fat_dirty], 0
        pop ax
        cmp al, [sel_drv]
        je .ns
        call select_raw
.ns:
        pop es
        popad
        ret

; ECX = desplazamiento en la FAT, BL = máscara AND, BH = valor OR
fat_mod_byte:
        push eax
        push ecx
        push si
        mov eax, ecx
        shr eax, 9
        add eax, [cur_drv+D_FATLBA]
        call fat_load_sec
        jc .e
        mov si, cx
        and si, 511
        and [fatsec+si], bl
        or [fatsec+si], bh
        mov byte [fat_dirty], 1
.e:
        pop si
        pop ecx
        pop eax
        ret

; EAX = clúster, EDX = valor (0 = libre, CLUS_END = fin de cadena)
fat_set:
        push bx
        push ecx
        push edx
        push si
        push eax
        CLUS32 eax, ax
        CLUS32 edx, dx
        call clus_ok                ; (auditoría 02/12/2026, K2) fuera de la FAT,
        jc .r                       ; nada (en FAT12/16 no se miraba: se cambiaba
                                    ; un sector de detrás de la FAT)
        ; la cuenta de libres, al día: ¿estaba libre?, ¿queda libre?
        movzx si, byte [sel_drv]
        shl si, 2
        cmp dword [fs_free+si], 0xFFFFFFFF
        je .nc
        push eax
        call fat_next
        test eax, eax
        pop eax
        jnz .used
        test edx, edx
        jz .nc
        dec dword [fs_free+si]
        jmp .cd
.used:
        test edx, edx
        jnz .nc
        inc dword [fs_free+si]
.cd:
        shr si, 2
        mov byte [fs_dirty+si], 1
        mov byte [fs_any], 1
        shl si, 2
.nc:
        test edx, edx
        jnz .nf
        shr si, 2
        mov byte [fs_full+si], 0
.nf:
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jnz .f32
        movzx ecx, ax
        test byte [cur_drv+D_FLAGS], DF_FAT16
        jnz .f16
        and dx, 0x0FFF
        shr ecx, 1
        add cx, ax
        test al, 1
        jnz .odd
        mov bl, 0
        mov bh, dl
        call fat_mod_byte
        inc ecx
        mov bl, 0xF0
        mov bh, dh
        call fat_mod_byte
        jmp .r
.odd:
        mov bl, 0x0F
        mov bh, dl
        shl bh, 4
        call fat_mod_byte
        inc ecx
        shr dx, 4
        mov bl, 0
        mov bh, dl
        call fat_mod_byte
        jmp .r
.f16:
        shl ecx, 1
        mov bl, 0
        mov bh, dl
        call fat_mod_byte
        inc ecx
        mov bh, dh
        call fat_mod_byte
.r:
        pop eax
        pop si
        pop edx
        pop ecx
        pop bx
        ret
.f32:
        mov ecx, eax
        sub ecx, 2
        cmp ecx, [cur_drv+D_NCLUS]
        jae .r
        push eax
        mov ecx, eax
        shr eax, 7
        add eax, [cur_drv+D_FATLBA]
        call fat_load_sec
        pop eax
        jc .r
        and ecx, 127
        and edx, 0x0FFFFFFF
        and dword [fatsec+ecx*4], 0xF0000000    ; (reservados: se conservan)
        or [fatsec+ecx*4], edx
        mov byte [fat_dirty], 1
        jmp .r

; EAX = clúster anterior (0 = ninguno) -> EAX = clúster nuevo (fin de cadena)
; CF = 1 si el disco está lleno
fat_alloc:
        push ebx
        push ecx
        push edx
        CLUS32 eax, ax
        push eax
        movzx bx, byte [sel_drv]
        cmp byte [fs_full+bx], 0    ; ya se recorrió entera y no había
        jne .full
        mov ecx, [cur_drv+D_NCLUS]
        mov ebx, [cur_drv+D_HINT]
        mov edx, ecx
        inc edx                     ; EDX = último clúster
        cmp ebx, 2
        jb .h0
        cmp ebx, edx
        jbe .l
.h0:
        mov ebx, 2
.l:
        mov eax, ebx
        call fat_next
        test eax, eax
        jz .found
        inc ebx
        cmp ebx, edx
        jbe .n
        mov ebx, 2
.n:
        dec ecx
        jnz .l
        movzx bx, byte [sel_drv]
        mov byte [fs_full+bx], 1
.full:
        pop eax
        pop edx
        pop ecx
        pop ebx
        stc
        ret
.found:
        mov eax, ebx
        mov edx, CLUS_END
        call fat_set
        pop eax
        test eax, eax
        jz .nolink
        mov edx, ebx
        call fat_set
.nolink:
        mov eax, ebx
        inc ebx
        mov [cur_drv+D_HINT], ebx
        call drv_store
        pop edx
        pop ecx
        pop ebx
        clc
        ret

; EAX = primer clúster -> liberar toda la cadena
fat_free_chain:
        push eax
        push edx
        CLUS32 eax, ax
.l:
        call clus_ok
        jc .d
        push eax
        call fat_next
        mov edx, eax
        pop eax
        push edx
        xor edx, edx
        call fat_set
        pop eax
        jmp .l
.d:
        pop edx
        pop eax
        ret

; EAX = clúster -> llenarlo de ceros
zero_cluster:
        push eax
        push cx
        call clus_lba
        mov cx, [cur_drv+D_SPCW]
.l:
        call cache_blank
        call cache_write
        inc eax
        loop .l
        pop cx
        pop eax
        ret

; -> AX = hora DOS, DX = fecha DOS
dos_now:
        push ebx
        push ecx
        push esi
        push eax                    ; (se conservan las mitades altas)
        push edx
        call clock_cs
        xor edx, edx
        mov ecx, 200
        div ecx                     ; EAX = pares de segundos
        xor edx, edx
        mov ecx, 30
        div ecx
        mov bx, dx                  ; segundos / 2
        xor edx, edx
        mov ecx, 60
        div ecx                     ; EAX = horas, EDX = minutos
        shl dx, 5
        or bx, dx
        shl ax, 11
        or bx, ax
        mov ax, [k_days]
        call days_ymd
        sub cx, 1980
        shl cx, 9
        movzx si, dh
        shl si, 5
        xor dh, dh
        or si, dx
        or si, cx
        pop edx
        mov dx, si
        pop eax
        mov ax, bx
        pop esi
        pop ecx
        pop ebx
        ret

; EAX = directorio -> CX = índice de una entrada libre (amplía subdirectorios
; y, en FAT32, también la raíz). CF y AX = error si el directorio raíz está
; lleno o el disco lleno
dir_free_slot:
        push eax
        push si
        CLUS32 eax, ax
        xor cx, cx
.l:
        call dir_get
        jc .end
        cmp byte [si], 0
        je .ok
        cmp byte [si], 0xE5
        je .ok
        inc cx
        jnz .l
        jmp .full                   ; 65536 entradas: no caben más
.end:
        test eax, eax
        jnz .grow
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .full
        mov eax, [cur_drv+D_ROOTCLUS]
.grow:
        ; ampliar el directorio con un clúster nuevo
        push cx
        push ebx
.last:
        mov ebx, eax
        call fat_next
        call clus_ok
        jnc .last
        mov eax, ebx
        call fat_alloc
        pop ebx
        pop cx
        jc .full
        call zero_cluster
.ok:
        pop si
        pop eax
        clc
        ret
.full:
        pop si
        pop eax
        mov ax, E_ACCESS
        stc
        ret

; EAX = directorio, CX = índice, SI = nombre (11), BL = atributos,
; EDX = primer clúster -> entrada nueva con la fecha y hora actuales
dir_make:
        push eax
        push di
        push es
        push si
        push edx
        call dir_get
        pop edx
        jc .r
        CLUS32 edx, dx
        mov di, si
        pop si
        push si
        push ds
        pop es
        push cx
        mov cx, 11
        rep movsb
        pop cx
        mov [di], bl
        push edx
        push di
        push cx
        inc di
        xor ax, ax
        mov cx, 5
        rep stosw
        pop cx
        pop di
        call dos_now
        mov [di+11], ax
        mov [di+13], dx
        pop edx
        mov [di+15], dx
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .lo
        ror edx, 16
        mov [di+9], dx              ; parte alta del clúster
        ror edx, 16
.lo:
        mov dword [di+17], 0
        call cache_write
.r:
        pop si
        pop es
        pop di
        pop eax
        ret

; actualizar la entrada de directorio de la SFT DI
dir_update:
        pushad
        mov al, [di+SFT_DRV]
        call select_drive
        jnc .sel
        mov byte [wr_fail], 0x15    ; no hay disco: la entrada no se guarda
        jmp .r
.sel:
        call sft_disk_ok
        jnc .same
        mov byte [wr_fail], 0x22    ; es otro disco: no se toca
        jmp .r
.same:
        mov eax, [di+SFT_DSEC]
        cmp eax, 0xFFFFFFFF
        je .r
        call cache_read
        jc .r
        movzx si, byte [di+SFT_DIDX]
        shl si, 5
        add si, secbuf
        call sft_first
        call ent_setclus
        mov eax, [di+SFT_SIZE]
        mov [si+28], eax
        mov ax, [di+SFT_TIME]
        mov [si+22], ax
        mov ax, [di+SFT_DATE]
        mov [si+24], ax
        or byte [si+11], 0x20
        call cache_write
        and byte [di+SFT_FLAGS], 0xFE
.r:
        popad
        ret

; soltar una referencia a la SFT DI (al llegar a cero, guardar la entrada)

; =============================================================================
;  SHARE propio: bloqueos de zonas (INT 21h 5Ch) y modos de compartición al
;  abrir (bits 4-6 del modo). Word y Excel lo necesitan.
; =============================================================================
NLOCKS      equ 32
LK_LEN      equ 12                  ; SFT+1 (0 = libre), -, PSP, inicio, fin

; DI = SFT recién abierta (modo en SFT_MODE) -> CF si choca con otra apertura
; del mismo fichero. El modo «compatibilidad» (0) no niega nada a nadie.
share_open:
        cmp byte [di+SFT_TYPE], T_FILE
        jne .ok
        push ax
        push bx
        push cx
        push si
        mov si, sft_table
        xor cx, cx                  ; índice
.l:
        cmp cl, NSFT
        jae .free
        cmp si, di
        je .n
        cmp byte [si+SFT_REF], 0
        je .n
        cmp byte [si+SFT_TYPE], T_FILE
        jne .n
        mov al, [si+SFT_DRV]
        cmp al, [di+SFT_DRV]
        jne .n
        push eax
        mov eax, [si+SFT_DSEC]
        cmp eax, [di+SFT_DSEC]
        pop eax
        jne .n
        mov al, [si+SFT_DIDX]
        cmp al, [di+SFT_DIDX]
        jne .n
        ; mismo fichero: ¿la otra apertura niega lo que pedimos, o al revés?
        mov bl, [si+SFT_MODE]       ; su modo
        mov bh, [di+SFT_MODE]       ; el nuestro
        mov al, bl
        mov ah, bh
        call share_denies           ; su compartición contra nuestro acceso
        jc .bad
        mov al, bh
        mov ah, bl
        call share_denies           ; nuestra compartición contra su acceso
        jc .bad
.n:
        add si, SFT_LEN
        inc cl
        cmp cl, SFT_N1              ; salto a la segunda tabla
        jne .l
        add si, 6                   ; cabecera del segundo bloque
        jmp .l
.free:
        pop si
        pop cx
        pop bx
        pop ax
.ok:
        clc
        ret
.bad:
        pop si
        pop cx
        pop bx
        pop ax
        stc
        ret

; AL = modo de quien comparte, AH = modo de quien accede -> CF si lo niega
share_denies:
        push ax
        shr al, 4
        and al, 7                   ; 1 todo, 2 escritura, 3 lectura, 4/0 nada
        and ah, 3                   ; 0 leer, 1 escribir, 2 leer y escribir
        cmp al, 1
        je .no
        cmp al, 2
        jne .r
        cmp ah, 0
        jne .no                     ; niega escribir
        jmp .yes
.r:
        cmp al, 3
        jne .yes
        cmp ah, 1
        jne .no                     ; niega leer
.yes:
        pop ax
        clc
        ret
.no:
        pop ax
        stc
        ret

; DI = SFT que se cierra del todo: quitar sus bloqueos
share_close:
        push ax
        push bx
        push cx
        call sft_index
        inc al
        mov bx, lock_tab
        mov cx, NLOCKS
.l:
        cmp [cs:bx], al
        jne .n
        mov byte [cs:bx], 0
.n:
        add bx, LK_LEN
        loop .l
        pop cx
        pop bx
        pop ax
        ret

; 5Ch: AL=0 bloquear / 1 desbloquear la zona CX:DX, longitud SI:DI, del
; fichero BX. Choque -> error 21h (violación de bloqueo)
fn_5c:
        cmp byte [F_AL], 1
        ja .func
        call get_sft_bx
        jc ret_err
        cmp byte [di+SFT_TYPE], T_FILE
        jne .done                   ; dispositivos: no hay nada que bloquear
        call sft_index
        inc al
        mov [lk_sft], al
        mov ax, [F_CX]
        shl eax, 16
        mov ax, [F_DX]
        mov [lk_start], eax
        mov ax, [F_SI]
        shl eax, 16
        mov ax, [F_DI]
        test eax, eax
        jz .done
        add eax, [lk_start]
        jnc .e
        mov eax, 0xFFFFFFFF
.e:
        mov [lk_end], eax
        cmp byte [F_AL], 0
        jne .unlock
        ; bloquear: ninguna zona bloqueada puede solaparse
        mov bx, lock_tab
        mov cx, NLOCKS
        xor si, si                  ; primera entrada libre
.l:
        cmp byte [cs:bx], 0
        jne .used
        test si, si
        jnz .n
        mov si, bx
        jmp .n
.used:
        call lk_same                ; los bloqueos de otros ficheros no cuentan
        jne .n
        mov eax, [lk_start]
        cmp eax, [cs:bx+8]
        jae .n
        mov eax, [cs:bx+4]
        cmp eax, [lk_end]
        jb .viol
.n:
        add bx, LK_LEN
        loop .l
        test si, si
        jz .full
        mov al, [lk_sft]
        mov [cs:si], al
        mov ax, [cur_psp]
        mov [cs:si+2], ax
        mov eax, [lk_start]
        mov [cs:si+4], eax
        mov eax, [lk_end]
        mov [cs:si+8], eax
.done:
        ret
.unlock:
        ; desbloquear: la misma zona, del mismo fichero
        mov bx, lock_tab
        mov cx, NLOCKS
        mov al, [lk_sft]
.ul:
        cmp [cs:bx], al
        jne .un
        mov edx, [lk_start]
        cmp edx, [cs:bx+4]
        jne .un
        mov edx, [lk_end]
        cmp edx, [cs:bx+8]
        jne .un
        mov byte [cs:bx], 0
        ret
.un:
        add bx, LK_LEN
        loop .ul
.viol:
        mov ax, 0x21                ; violación de bloqueo
        jmp ret_err
.full:
        mov ax, 0x24                ; búfer de compartición lleno
        jmp ret_err
.func:
        mov ax, 1
        jmp ret_err

; BX = bloqueo en uso, DI = SFT -> ZF si el bloqueo es del mismo fichero
; (la misma entrada de directorio, aunque sea otra apertura)
lk_same:
        push si
        push ax
        movzx si, byte [cs:bx]
        dec si
        imul si, si, SFT_LEN
        SFT_GAP si
        add si, sft_table
        mov al, [si+SFT_DRV]
        cmp al, [di+SFT_DRV]
        jne .r
        push eax
        mov eax, [si+SFT_DSEC]
        cmp eax, [di+SFT_DSEC]
        pop eax
        jne .r
        mov al, [si+SFT_DIDX]
        cmp al, [di+SFT_DIDX]
.r:
        pop ax
        pop si
        ret

sft_release:
        cmp byte [di+SFT_REF], 0
        je .r
        dec byte [di+SFT_REF]
        jnz .r
        call share_close
        cmp byte [di+SFT_TYPE], T_FILE
        jne .r
        test byte [di+SFT_FLAGS], 1
        jz .r
        call dir_update
.r:
        ret

; DI = SFT, EAX = índice de clúster -> EAX = clúster (amplía la cadena)
sft_seek_alloc:
        push ebx
        push ecx
        push edx
        mov edx, eax
        call sft_first
        test eax, eax
        jnz .have
        call fat_alloc
        jc .full0
        call sft_setfirst
        mov ecx, eax
        xor ebx, ebx
        call sft_cache_set
.have:
        call sft_cache_get
        cmp edx, ebx
        jae .walk
        call sft_first
        mov ecx, eax
        xor ebx, ebx
.walk:
        cmp ebx, edx
        je .done
        mov eax, ecx
        call fat_next
        call clus_ok
        jnc .nx
        mov eax, ecx
        call fat_alloc
        jc .full1
.nx:
        mov ecx, eax
        inc ebx
        jmp .walk
.done:
        mov eax, ecx                ; (auditoría 02/12/2026, K1) también el primero
        call clus_ok                ; (índice 0) y el de la caché: uno fuera de
        jc .full0                   ; rango escribía fuera del área de datos
        call sft_cache_set
        mov eax, ecx
        pop edx
        pop ecx
        pop ebx
        clc
        ret
.full1:
        call sft_cache_set
.full0:
        pop edx
        pop ecx
        pop ebx
        stc
        ret

; marcar la SFT como modificada con la fecha y hora actuales
sft_touch:
        push ax
        push dx
        call dos_now
        mov [di+SFT_TIME], ax
        mov [di+SFT_DATE], dx
        or byte [di+SFT_FLAGS], 1
        pop dx
        pop ax
        ret

; DI = SFT, ES:BX = origen, CX = bytes -> AX = escritos
file_write:
        push bx
        push cx
        push dx
        push si
        mov [fr_off], bx
        mov [fr_seg], es
        mov [fr_left], cx
        mov word [fr_done], 0
        mov al, [di+SFT_DRV]
        call select_drive
        jc .out
        call sft_disk_ok
        jnc .same
        mov byte [wr_fail], 0x22    ; han cambiado el disco
        jmp .out
.same:
        call sft_touch
        ; un fichero no pasa de 4 GB - 1 (FAT32): lo que no cabe no se
        ; escribe (antes la posición daba la vuelta y se escribía al principio)
        mov eax, [di+SFT_POS]
        movzx ecx, word [fr_left]
        add ecx, eax
        jnc .loop
        not eax                     ; = FFFFFFFFh - posición (< CX)
        mov [fr_left], ax
.loop:
        cmp word [fr_left], 0
        je .out
        mov eax, [di+SFT_POS]
        xor edx, edx
        movzx ecx, word [cur_drv+D_BPC]
        div ecx
        call sft_seek_alloc
        jc .full
        mov si, dx
        movzx ecx, si
        shr ecx, 9
        call clus_lba
        add eax, ecx
        and si, 511
        mov cx, 512
        sub cx, si
        cmp cx, [fr_left]
        jbe .c1
        mov cx, [fr_left]
.c1:
        ; sector entero: no hace falta leerlo
        test si, si
        jnz .rd
        cmp cx, 512
        jne .rd
        call cache_blank
        jmp .cp
.rd:
        call cache_read
        jc .out
.cp:
        push ds
        push es
        push di
        push si
        mov ax, ds
        mov es, ax
        lea di, [secbuf+si]
        lds si, [fr_off]
        push cx
        rep movsb
        pop cx
        pop si
        pop di
        pop es
        pop ds
        add [fr_off], cx
        call cache_write
        jc .out                     ; no se pudo escribir (wr_check da el error)
        movzx ecx, cx
        add [di+SFT_POS], ecx
        mov eax, [di+SFT_POS]
        cmp eax, [di+SFT_SIZE]
        jbe .ns
        mov [di+SFT_SIZE], eax
.ns:
        sub [fr_left], cx
        add [fr_done], cx
        jmp .loop
.full:
        ; disco lleno. Si se escribía más allá del final, el hueco quedó a
        ; medio reservar: se devuelve para que la cadena case con el tamaño
        mov eax, [di+SFT_POS]
        cmp eax, [di+SFT_SIZE]
        jbe .out
        call sft_trim
.out:
        cmp word [fr_done], 0
        je .out2
        call sft_sync
.out2:
        mov ax, [fr_done]
        pop si
        pop dx
        pop cx
        pop bx
        ret

; DI = SFT -> el fichero termina en la posición actual
file_truncate:
        pushad
        mov al, [di+SFT_DRV]
        call select_drive
        jc .r
        call sft_disk_ok
        jnc .same
        mov byte [wr_fail], 0x22    ; han cambiado el disco
        jmp .r
.same:
        call sft_touch
        mov eax, [di+SFT_POS]
        cmp eax, [di+SFT_SIZE]
        ja .grow
        mov [di+SFT_SIZE], eax
        call sft_trim
        jmp .r
.grow:
        dec eax
        xor edx, edx
        movzx ecx, word [cur_drv+D_BPC]
        div ecx
        call sft_seek_alloc
        jc .full
        call sft_cache_bad
        mov eax, [di+SFT_POS]
        mov [di+SFT_SIZE], eax
        jmp .r
.full:
        call sft_trim               ; disco lleno: se queda como estaba
.r:
        call sft_sync
        popad
        ret

; DI = SFT (unidad seleccionada) -> la cadena queda con los clústeres
; justos para SFT_SIZE; lo que sobre se libera
sft_trim:
        pushad
        mov eax, [di+SFT_SIZE]
        test eax, eax
        jnz .part
        call sft_first
        call fat_free_chain
        xor eax, eax
        call sft_setfirst
        jmp .r
.part:
        dec eax
        xor edx, edx
        movzx ecx, word [cur_drv+D_BPC]
        div ecx
        call sft_seek_clus
        jc .r
        mov ebx, eax
        call fat_next
        cmp eax, CLUS_EOC
        jae .r                      ; ya termina ahí
        push eax
        mov eax, ebx
        mov edx, CLUS_END
        call fat_set
        pop eax
        call fat_free_chain
.r:
        call sft_cache_bad
        popad
        ret

; crear o vaciar el fichero de la ruta ES:SI, atributos CL
; AL = 1: fallar si ya existe -> DI = SFT abierta (lectura/escritura)
create_file:
        mov [cf_attr], cl
        mov [cf_new], al
        call normalize
        jc .r
        call iso_deny
        jc .r
        call walk
        jc .r
        cmp byte [w_has], 0
        je .nopath
        call check_device
        jnc .notdev
        push ax
        call sft_alloc
        pop dx
        jc .r
        mov byte [di+SFT_REF], 1
        mov [di+SFT_TYPE], dl
        mov byte [di+SFT_MODE], 2
        mov eax, [cd_hdr]
        mov [di+SFT_SIZE], eax
        clc
        ret
.notdev:
        ; nombre válido (sin comodines)
        mov si, w_name
        cmp byte [si], ' '
        je .nopath
        mov cx, 11
.chk:
        cmp byte [si], '?'
        je .nopath
        inc si
        loop .chk
        ; (auditoría 05/12/2026, K7; el N5 de Hispa-8086) que haya una entrada
        ; de la SFT ANTES de vaciar o crear nada: sin ella, error 4 y el
        ; archivo como estaba (sft_alloc solo busca y la pone a cero)
        call sft_alloc
        jc .r
        call find_wname
        jc .new
        cmp byte [cf_new], 0
        jne .exists
        test byte [fentry+11], 0x19
        jnz .acc
        ; abierto por otro handle: vaciarlo dejaría a ese handle leyendo (o
        ; escribiendo) grupos ya libres; MS-DOS con SHARE lo niega (20h).
        ; Las aperturas por FCB del mismo proceso sin cerrar (lo normal en
        ; los programas de FCB) se sueltan antes, como recicla MS-DOS.
        call fcb_drop_open
        jnc .nodrop
        call find_wname
        jc .new
.nodrop:
        call file_is_open
        jc .shr
        ; vaciar el fichero existente: (auditoría 02/12/2026) la entrada, a
        ; 0 y escrita, y después la cadena vieja (la de fentry), como en 41h
        mov eax, [w_dir]
        call dir_get
        jc .acc
        xor eax, eax
        call ent_setclus
        mov dword [si+28], 0
        mov al, [cf_attr]
        and al, 0x27
        mov [si+11], al
        call cache_write
        call fent_clus
        call fat_free_chain
        jmp .open
.new:
        mov eax, [w_dir]
        call dir_free_slot
        jc .r
        mov si, w_name
        mov bl, [cf_attr]
        and bl, 0x27
        xor edx, edx
        call dir_make
        jc .acc
.open:
        ; releer la entrada creada en fentry
        push cx
        mov eax, [w_dir]
        call dir_get
        mov di, fentry
        push es
        push ds
        pop es
        push cx
        mov cx, 16
        rep movsw
        pop cx
        pop es
        pop cx
        call sft_alloc
        jc .r
        call sft_fill_file
        mov byte [di+SFT_MODE], 2
        call sft_touch
        clc
.r:
        ret
.exists:
        mov ax, E_EXISTS
        stc
        ret
.shr:
        mov ax, E_SHARE
        stc
        ret
.acc:
        mov ax, E_ACCESS
        stc
        ret
.nopath:
        mov ax, E_NOPATH
        stc
        ret

; siguiente SFT de fichero abierta sobre la entrada de directorio EAX/DL
; (sector y número) de la unidad BH, desde SI (su número, BL) incluida ->
; CF=0 y SI, BL la que es; CF=1 si no hay más. sft_step pasa a la siguiente.
sft_same:
        cmp bl, NSFT
        jae .no
        cmp byte [si+SFT_REF], 0
        je .n
        cmp byte [si+SFT_TYPE], T_FILE
        jne .n
        cmp bh, [si+SFT_DRV]
        jne .n
        cmp eax, [si+SFT_DSEC]
        jne .n
        cmp dl, [si+SFT_DIDX]
        jne .n
        clc
        ret
.n:
        call sft_step
        jmp sft_same
.no:
        stc
        ret
sft_step:
        add si, SFT_LEN
        inc bl
        cmp bl, SFT_N1
        jne .r
        add si, 6
.r:
        ret

; la entrada CX de [w_dir] (unidad seleccionada) -> EAX/DL/BH para sft_same,
; SI = sft_table, BL = 0; CF si no se puede identificar
same_start:
        mov eax, [w_dir]
        call dir_ident              ; EAX = su sector, DL = entrada
        mov bh, [sel_drv]
        mov si, sft_table
        mov bl, 0                   ; (sin tocar CF)
        ret

; soltar las SFT abiertas por FCB por el proceso actual sobre la entrada CX
; de [w_dir] (unidad seleccionada) -> CF si se ha soltado alguna
fcb_drop_open:
        pushad
        call same_start
        jc .no
        xor bp, bp                  ; BP = soltadas
.l:
        call sft_same
        jc .e
        test byte [si+SFT_FLAGS], 2
        jz .n
        mov cx, [cur_psp]
        cmp cx, [si+SFT_PSP]
        jne .n
        pushad
        mov di, si
        mov byte [di+SFT_REF], 1
        call sft_release
        popad
        inc bp
.n:
        call sft_step
        jmp .l
.e:
        cmp bp, 1                   ; CF si BP > 0
        cmc
        jmp .r
.no:
        clc
.r:
        popad
        ret

; ¿alguien tiene abierto el fichero de la entrada CX de [w_dir] (unidad
; seleccionada)? -> CF si sí. Borrarlo o moverlo entonces rompería el disco:
; sus clústeres pasarían a otro fichero y al cerrar se reescribiría una
; entrada de directorio que ya no es suya. Con SHARE, MS-DOS lo niega.
file_is_open:
        pushad
        call same_start
        jc .no
        call sft_same
        cmc                         ; encontrada: CF=1
        jmp .r
.no:
        clc
.r:
        popad
        ret

; w_name sirve para crear: no está vacío ni lleva comodines -> CF si no
name_ok:
        cmp byte [w_name], ' '
        jne name_nowild
        stc
        ret
; w_name sin comodines -> CF si los lleva (abrir, borrar, renombrar... no
; los admiten: con ellos se tocaría el primer fichero que coincidiera)
name_nowild:
        push si
        push cx
        mov si, w_name
        mov cx, 11
.c:
        cmp byte [si], '?'
        je .bad
        inc si
        loop .c
        pop cx
        pop si
        clc
        ret
.bad:
        pop cx
        pop si
        stc
        ret

; ruta ES:SI -> fentry, CX = índice, [w_dir]; CF/AX (atributos DL)
find_path:
        call normalize
        jc .r
        call walk
        jc .r
        cmp byte [w_has], 0
        je .nf
        call name_nowild
        jc .nf
        mov eax, [w_dir]
        xor cx, cx
        mov si, w_name
        call find_entry
        jc .nf
        clc
.r:
        ret
.nf:
        mov ax, E_NOFILE
        stc
        ret

; -----------------------------------------------------------------------------
;  Entrada y salida estándar (handles 0 y 1 del proceso: admiten redirección)
; -----------------------------------------------------------------------------
; BX = handle -> AL = tipo (T_CON si no es válido), DI = SFT
std_type:
        push ax
        call get_sft
        pop ax
        jc .con
        mov ah, [di+SFT_TYPE]
        ret
.con:
        mov ah, T_CON
        ret

; AL -> salida estándar
std_out:
        push ax
        push bx
        push cx
        push di
        push es
        mov bx, 1
        call std_type
        cmp ah, T_FILE
        je .file
        cmp ah, T_NUL
        je .r
        cmp ah, T_DEV
        je .dev
        call con_out
        jmp .r
.dev:
        mov [so_ch], al
        mov eax, [di+SFT_SIZE]
        mov [dc_hdr], eax
        mov al, 8
        mov dx, ds
        mov bx, so_ch
        mov cx, 1
        call dev_rw
        jmp .r
.file:
        test byte [di+SFT_MODE], 3
        jz .r
        mov [so_ch], al
        push ds
        pop es
        mov bx, so_ch
        mov cx, 1
        call file_write
.r:
        pop es
        pop di
        pop cx
        pop bx
        pop ax
        ret

; -> AL desde la entrada estándar (1Ah al final de un fichero)
std_in:
        push bx
        push cx
        push di
        push es
        mov bx, 0
        call std_type
        cmp ah, T_FILE
        je .file
        cmp ah, T_NUL
        je .eof
        call con_getc
        jmp .r
.file:
        push ds
        pop es
        mov bx, so_ch
        mov cx, 1
        call file_read
        test ax, ax
        jz .eof
        mov al, [so_ch]
        jmp .r
.eof:
        mov al, 0x1A
.r:
        pop es
        pop di
        pop cx
        pop bx
        ret

; ZF=0 si la entrada estándar tiene algo que leer
std_check:
        push bx
        push di
        mov bx, 0
        call std_type
        cmp ah, T_FILE
        je .file
        cmp ah, T_NUL
        je .no
        pop di
        pop bx
        jmp con_check
.file:
        mov eax, [di+SFT_POS]
        cmp eax, [di+SFT_SIZE]
        jae .no
        or al, 1
        pop di
        pop bx
        ret
.no:
        xor al, al
        pop di
        pop bx
        ret

; ¿la entrada estándar es la consola? ZF=1 si sí
std_in_is_con:
        push ax
        push bx
        push di
        mov bx, 0
        call std_type
        cmp ah, T_CON
        pop di
        pop bx
        pop ax
        ret

; -----------------------------------------------------------------------------
;  Drivers de dispositivo: cabeceras, peticiones y cadena
; -----------------------------------------------------------------------------
; llamar al driver [dc_hdr] con la petición KSEG:dreq
dev_call:
        pushad
        push ds
        push es
        les bx, [dc_hdr]
        mov ax, [es:bx+6]
        mov [dc_far], ax
        mov [dc_far+2], es
        mov ax, [es:bx+8]
        mov [dc_far2], ax
        mov [dc_far2+2], es
        mov ax, KSEG
        mov es, ax
        mov bx, dreq
        call KSEG:l_devcall         ; estrategia e interrupción, desde abajo
        mov ax, KSEG
        mov ds, ax
        pop es
        pop ds
        popad
        ret

; la petición (dreq) a cero, con ES = DS; AX y CX no cambian
dreq_zero:
        push ds
        pop es
        push ax
        push cx
        mov di, dreq
        mov cx, 15
        xor ax, ax
        rep stosw
        pop cx
        pop ax
        ret

; AL = orden, DX:BX = búfer, CX = cuenta -> AX = transferido; CF si error
dev_rw:
        push di
        push es
        call dreq_zero
        mov byte [dreq], 0x16
        mov [dreq+2], al
        mov [dreq+0x0E], bx
        mov [dreq+0x10], dx
        mov [dreq+0x12], cx
        call dev_call
        pop es
        pop di
        mov ax, [dreq+0x12]
        test word [dreq+3], 0x8000
        jz .ok
        stc
        ret
.ok:
        clc
        ret

; E/S de sector por un driver de bloque (EAX, ES:BX como disk_io)
drv_block_io:
        pushad
        mov ecx, [cur_drv+D_DRVHDR]
        mov [dc_hdr], ecx
        push es
        call dreq_zero
        pop es
        mov byte [dreq], 0x1E
        mov cl, [cur_drv+D_UNIT]
        mov [dreq+1], cl
        mov cl, [io_cmd]
        cmp cl, 2
        mov cl, 4
        je .rd
        mov cl, 8
.rd:
        mov [dreq+2], cl
        mov cl, [cur_drv+D_MEDIA]
        mov [dreq+0x0D], cl
        mov [dreq+0x0E], bx
        mov [dreq+0x10], es
        mov word [dreq+0x12], 1
        cmp eax, 0xFFFF
        jae .big
        mov [dreq+0x14], ax
        jmp .go
.big:
        mov word [dreq+0x14], 0xFFFF
        mov [dreq+0x1A], eax
.go:
        call dev_call
        test word [dreq+3], 0x8000
        jnz .err
        popad
        clc
        ret
.err:
        mov al, [dreq+3]
        mov [io_derr], al
        cmp al, 2
        jne .e2
        mov byte [io_nrdy], 1
.e2:
        popad
        stc
        ret

; rutinas de los dispositivos propios del núcleo
        section .low
dev_strat:
        mov [cs:dev_reqp], bx
        mov [cs:dev_reqp+2], es
        retf
dev_intr_null:
        push ds
        push bx
        lds bx, [cs:dev_reqp]
        cmp byte [bx+2], 4
        jne .d
        mov word [bx+0x12], 0
.d:
        mov word [bx+3], 0x0100
        pop bx
        pop ds
        retf
        section .text
dev_intr_con:
        pushad
        push ds
        push es
        mov ax, KSEG
        mov ds, ax
        les bx, [dev_reqp]
        mov al, [es:bx+2]
        mov word [es:bx+3], 0x0100
        cmp al, 4
        je .read
        cmp al, 5
        je .peek
        cmp al, 8
        je .write
        cmp al, 9
        je .write
        jmp .r
.read:
        mov cx, [es:bx+0x12]
        push es
        push bx
        les di, [es:bx+0x0E]
.rl:
        jcxz .rd
        call con_getc_bios
        stosb
        dec cx
        jmp .rl
.rd:
        pop bx
        pop es
        jmp .r
.peek:
        call con_check_bios
        jz .busy
        mov al, [peek_ch]
        mov [es:bx+0x0D], al
        jmp .r
.busy:
        mov word [es:bx+3], 0x0300
        jmp .r
.write:
        mov cx, [es:bx+0x12]
        push ds
        lds si, [es:bx+0x0E]
.wl:
        jcxz .wd
        lodsb
        push ds
        push ax
        mov ax, KSEG
        mov ds, ax
        pop ax
        call con_out_bios
        pop ds
        dec cx
        jmp .wl
.wd:
        pop ds
.r:
        pop es
        pop ds
        popad
        retf

; ¿w_name es un dispositivo de la cadena? CF=1: AL = tipo, cd_hdr = cabecera
check_device:
        push si
        push di
        push cx
        push es
        mov word [cd_hdr], dev_nul
        mov word [cd_hdr+2], KSEG
.l:
        les di, [cd_hdr]
        lea di, [di+10]
        mov si, w_name
        mov cx, 8
        repe cmpsb
        je .yes
        les di, [cd_hdr]
        mov eax, [es:di]
        cmp ax, 0xFFFF
        je .no
        mov [cd_hdr], eax
        jmp .l
.yes:
        les di, [cd_hdr]
        mov ax, es
        cmp ax, KSEG
        jne .ext
        mov al, T_NUL
        cmp di, dev_con
        jne .t
        mov al, T_CON
        jmp .t
.ext:
        mov al, T_DEV
.t:
        pop es
        pop cx
        pop di
        pop si
        stc
        ret
.no:
        pop es
        pop cx
        pop di
        pop si
        clc
        ret

; =============================================================================
;  INT 21h
; =============================================================================
; Como MS-DOS, el núcleo no trabaja sobre la pila del programa: en ella solo
; quedan los registros del llamante (18 octetos, además de los 6 de la
; interrupción), en el orden de MS-DOS (AX BX CX DX SI DI BP DS ES IP CS
; indicadores), y PSP:2Eh apunta a ese marco. El trabajo se hace en una de
; las tres pilas del núcleo:
;   - k_stk_io:   funciones 01h-0Ch (consola); desde ella se llama a INT 28h
;   - k_stk_aux:  funciones 01h-0Ch llamadas desde un manejador de INT 24h
;   - k_stk_disk: las demás (y INT 25h/26h)
; con una copia del marco (F_AX...F_FL, que al salir vuelve a la pila del
; programa) seguida de F_USP/F_USS (la pila del programa) y F_OWN (la marca
; «en uso» de la pila tomada). Si la pila que toca está en uso (reentrada:
; un residente desde INT 28h, un manejador de INT 24h que llama a otra
; función, un controlador de dispositivo), la llamada se atiende sobre la
; pila del llamante, como se hacía antes. Las funciones 33h, 50h, 51h, 62h
; y 64h se atienden sin cambiar de pila ni tocar InDOS (los residentes las
; llaman en cualquier momento).
int21:
        cld
        push es
        push ds
        push bp
        push di
        push si
        push dx
        push cx
        push bx
        push ax
        mov bp, sp
        mov bx, KSEG
        mov ds, bx
        cmp ah, 0x33
        je .light
        cmp ah, 0x50
        je .light
        cmp ah, 0x51
        je .light
        cmp ah, 0x62
        je .light
        cmp ah, 0x64
        jne .heavy
.light:
        sti
        and byte [F_FL], 0xFE
        movzx bx, ah
        shl bx, 1
        call [cs:fntable+bx]
        pop ax
        pop bx
        pop cx
        pop dx
        pop si
        pop di
        pop bp
        pop ds
        pop es
        iret
.heavy:
        cli
        cmp byte [indos], 0
        jne .inuse
        mov word [k_busy], 0        ; fuera del DOS no hay ninguna en uso
        mov word [k_busy+2], 0
        mov word [k_busy+4], 0
.inuse:
        mov si, KS_DISK
        test ah, ah
        jz .pick
        cmp ah, 0x0C
        ja .pick
        mov si, KS_IO
        cmp byte [crit_on], 0
        je .pick
        mov si, KS_AUX
.pick:
        mov cx, ss                  ; CX:DX = marco en la pila del llamante
        mov dx, sp
        xor di, di                  ; DI = marca de la pila tomada (0: ninguna)
        cmp byte [k_busy+si], 0
        jne .same
        ; (un error de división dentro del núcleo vuelve a entrar desde la
        ; propia pila: no se puede volver a tomar)
        cmp cx, bx
        jne .take
        cmp dx, [k_base+si]
        jb .take
        cmp dx, [k_tops+si]
        jbe .same
.take:
        lea di, [k_busy+si]
        mov byte [di], 1
        mov ss, bx
        mov sp, [k_tops+si]
.same:
        push di                     ; F_OWN
        push cx                     ; F_USS
        push dx                     ; F_USP
        sub sp, 24
        mov di, sp
        push ss
        pop es
        mov ds, cx
        mov si, dx
        mov cx, 12
        rep movsw
        mov ds, bx
        mov bp, sp
        ; mitades altas de los registros de 32 bits (ver K_LEAVE); hasta aquí
        ; solo se han tocado registros de 16 bits. Quedan en [bp-4]...[bp-28]
        push eax
        push ebx
        push ecx
        push edx
        push esi
        push edi
        push ebp
        inc byte [indos]
        sti
        mov ax, [cur_psp]
        cmp ax, 0x40
        jb .nosave
        mov es, ax
        mov ax, [F_USP]
        mov [es:0x2E], ax
        mov ax, [F_USS]
        mov [es:0x30], ax
.nosave:
        and byte [F_FL], 0xFE
        cmp byte [indos], 1         ; (no en las llamadas desde INT 24h)
        jne .nowr
        mov byte [wr_fail], 0       ; fallos de escritura en disco (wr_check)
        mov al, [F_AH]
        mov [wr_fn], al
.nowr:
%ifdef TRACE
        mov al, '['
        call ser_putc
        mov al, [F_AH]
        call trace_hex
        mov al, [F_AL]
        call trace_hex
        ; memoria y procesos (48h-4Ah, 26h, 31h, 55h): BX, DX y ES
        mov al, [F_AH]
        cmp al, 0x26
        je .tm
        cmp al, 0x31
        je .tm
        cmp al, 0x55
        je .tm
        cmp al, 0x48
        jb .tm0
        cmp al, 0x4A
        ja .tm0
.tm:
        mov al, ' '
        call ser_putc
        mov ax, [F_BX]
        call trace_hex16
        mov al, ' '
        call ser_putc
        mov ax, [F_DX]
        call trace_hex16
        mov al, ' '
        call ser_putc
        mov ax, [F_ES]
        call trace_hex16
.tm0:
        ; nombre de fichero en DS:DX
        mov al, [F_AH]
        cmp al, 0x09
        jne .t9
        push es
        push si
        push cx
        mov es, [F_DS]
        mov si, [F_DX]
        mov cx, 300
.t9l:
        mov al, [es:si]
        cmp al, '$'
        je .t9e
        call ser_putc
        inc si
        loop .t9l
.t9e:
        pop cx
        pop si
        pop es
        jmp .tnd
.t9:
        cmp al, 0x3D
        je .tn
        cmp al, 0x3C
        je .tn
        cmp al, 0x4B
        je .tn
        cmp al, 0x4E
        je .tn
        cmp al, 0x41
        je .tn
        cmp al, 0x43
        je .tn
        cmp al, 0x5B
        je .tn
        jmp .tnd
.tn:
        push es
        push si
        push cx
        mov es, [F_DS]
        mov si, [F_DX]
        mov al, ' '
        call ser_putc
        mov cx, 60
.tl:
        mov al, [es:si]
        test al, al
        jz .te
        call ser_putc
        inc si
        loop .tl
.te:
        ; 4Bh: también la línea de órdenes (ES:BX -> bloque, +2 = cola)
        cmp byte [F_AH], 0x4B
        jne .tt
        mov al, '|'
        call ser_putc
        mov es, [F_ES]
        mov si, [F_BX]
        les si, [es:si+2]
        movzx cx, byte [es:si]
        jcxz .tt
        inc si
.tq:
        mov al, [es:si]
        call ser_putc
        inc si
        loop .tq
.tt:
        pop cx
        pop si
        pop es
.tnd:
%endif
        movzx bx, byte [F_AH]
        cmp bx, MAXFN
        ja .bad
        shl bx, 1
        call [cs:fntable+bx]
        jmp i21_ret
.bad:
        call fn_unsup
i21_ret:
%ifdef TRACE
        mov al, '='
        call ser_putc
        mov al, [F_AH]
        call trace_hex
        mov al, [F_AL]
        call trace_hex
        cmp byte [F_AH], 0x48       ; (48h/4Ah con error: BX = mayor bloque)
        jb .tnb
        cmp byte [F_AH], 0x4A
        ja .tnb
        mov al, ' '
        call ser_putc
        mov ax, [F_BX]
        call trace_hex16
.tnb:
        test byte [F_FL], 1
        jz .tnc
        mov al, 'C'
        call ser_putc
.tnc:
        mov al, ']'
        call ser_putc
%endif
        cmp byte [indos], 1
        jne .nofl
        call fat_flush
        cmp byte [F_AH], 0x40       ; (escribir: al cerrar o al confirmar)
        je .nofs
        call fsinfo_flush
.nofs:
        call wr_check
.nofl:
        K_LEAVE
        pop ax
        pop bx
        pop cx
        pop dx
        pop si
        pop di
        pop bp
        pop ds
        pop es
        iret

%ifdef TRACE
; AX -> cuatro cifras hexadecimales por el puerto serie
trace_hex16:
        push ax
        mov al, ah
        call trace_hex
        pop ax
; AL -> dos cifras hexadecimales por el puerto serie
trace_hex:
        push ax
        shr al, 4
        call .d
        pop ax
        and al, 15
.d:
        add al, '0'
        cmp al, '9'
        jbe .o
        add al, 7
.o:
        jmp ser_putc
%endif

ret_err:
        mov [F_AX], ax
        mov [last_err], ax
        or byte [F_FL], 1
        ret

fn_unsup:
        ; como MS-DOS: AL = 0, AH sin tocar (7100h para las funciones LFN)
        mov byte [F_AL], 0
        mov word [last_err], E_FUNC
        or byte [F_FL], 1
        ret

fn_nop:
        ret

; ---- 00h / 4Ch / 31h: terminar ----
fn_00:
        xor al, al
        xor ah, ah
        jmp do_term
fn_4c:
        mov al, [F_AL]
        xor ah, ah
        xchg ah, [term_type]        ; tipo 1 si lo ha terminado Ctrl+C
        jmp do_term
fn_31:
        mov al, [F_AL]
        mov ah, 3
        jmp do_term

; ---- consola ----
fn_01:
        call std_in
        cmp al, 3
        je do_ctrlc
        mov [F_AL], al
        jmp std_out
fn_02:
        call brk_check
        mov al, [F_DL]
        jmp std_out
fn_06:
        mov al, [F_DL]
        cmp al, 0xFF
        jne std_out
        call std_check
        jz .none
        call std_in
        mov [F_AL], al
        and byte [F_FL], 0xBF
        ret
.none:
        mov byte [F_AL], 0
        or byte [F_FL], 0x40
        ret
fn_08:
        call std_in
        cmp al, 3
        je do_ctrlc
        mov [F_AL], al
        ret
fn_07:
        call std_in
        mov [F_AL], al
        ret
fn_09:
        call brk_check
        mov es, [F_DS]
        mov si, [F_DX]
.l:
        mov al, [es:si]
        cmp al, '$'
        je .d
        call std_out
        inc si
        jmp .l
.d:
        mov byte [F_AL], '$'
        ret
fn_0a:
        mov byte [crit_gave], 0xFF  ; orden nueva: se vuelve a preguntar
        mov es, [F_DS]
        mov di, [F_DX]
        call std_in_is_con
        je line_input
        ; entrada redirigida: leer hasta CR
        movzx cx, byte [es:di]
        xor bx, bx
.l:
        call std_in
        cmp al, 0x1A
        je .end
        cmp al, 10
        je .l
        cmp al, 13
        je .end
        inc bx
        cmp bx, cx
        jae .full
        mov [es:di+1+bx], al
        jmp .l
.full:
        dec bx
        jmp .l
.end:
        mov byte [es:di+2+bx], 13
        mov [es:di+1], bl
        ret
fn_0b:
        call brk_check
        call std_check
        mov byte [F_AL], 0
        jz .r
        mov byte [F_AL], 0xFF
.r:
        ret
fn_0c:
        call std_in_is_con
        jne .e
.fl:
        call con_check
        jz .e
        call con_getc
        jmp .fl
.e:
        mov al, [F_AL]
        cmp al, 0x01
        je fn_01
        cmp al, 0x06
        je .f6
        cmp al, 0x07
        je fn_07
        cmp al, 0x08
        je fn_08
        cmp al, 0x0A
        je fn_0a
        ret
.f6:
        jmp fn_06

; ---- unidades ----
; ---- 0Dh: restaurar disco. Como en MS-DOS, solo vacía los búferes (y
; olvida las copias en memoria: los extraíbles se vuelven a leer en el
; siguiente acceso); las carpetas actuales se conservan. Muchos programas
; la llaman tras escribir. Volver a mirar los discos y las particiones
; (FDISK, FORMAT) es la función propia AX=336Ah (disk_rescan).
fn_0d:
        call fat_flush
        call fsinfo_flush
        mov dword [cache_lba], 0xFFFFFFFF
        mov dword [fatc_lba], 0xFFFFFFFF
        mov si, drv_tab
        mov cx, NDRV
.l:
        test byte [si+D_FLAGS], DF_FIXED
        jnz .n
        and byte [si+D_FLAGS], ~(DF_MOUNTED | DF_ISO)
.n:
        add si, DRV_LEN
        loop .l
        test byte [cur_drv+D_FLAGS], DF_FIXED
        jnz .r
        and byte [cur_drv+D_FLAGS], ~(DF_MOUNTED | DF_ISO)
.r:
        ret

; volver a mirar los discos (lo que hacía antes 0Dh): las unidades y sus
; particiones de nuevo, y las carpetas actuales de C: en adelante, a la raíz
disk_rescan:
        call fat_flush
        call fsinfo_flush
        call drives_scan
        push es
        push ds
        pop es
        mov di, cur_paths + 2*PATHLEN
        mov cx, (NDRV-2)*PATHLEN
        xor al, al
        rep stosb
        pop es
        call cds_all
        ret
fn_0e:
        mov al, [F_DL]
        call select_raw
        jc .r
        mov [cur_drive], al
.r:
        mov al, [ndrives]
        cmp al, [lastdrive]
        jae .s
        mov al, [lastdrive]
.s:
        mov [F_AL], al
        ret
fn_19:
        mov al, [cur_drive]
        mov [F_AL], al
        ret

; BL del llamante (0 = actual, 1 = A:...) -> AL = unidad
bl_drive:
        mov al, [F_BL]
        test al, al
        jnz .d
        mov al, [cur_drive]
        ret
.d:
        dec al
        ret
fn_1a:
        mov ax, [F_DX]
        mov [dta_off], ax
        mov ax, [F_DS]
        mov [dta_seg], ax
        ret
fn_2f:
        mov ax, [dta_off]
        mov [F_BX], ax
        mov ax, [dta_seg]
        mov [F_ES], ax
        ret
fn_36:
        mov al, [F_DL]
        test al, al
        jnz .d
        mov al, [cur_drive]
        inc al
.d:
        dec al
        call select_drive
        jc .bad
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .fat
        mov word [F_AX], 4
        mov word [F_BX], 0
        mov word [F_CX], 512
        mov eax, [cur_drv+D_SIZE]
        shr eax, 2
        cmp eax, 0xFFFF
        jbe .t
        mov ax, 0xFFFF
.t:
        mov [F_DX], ax
        ret
.fat:
        ; Un disco FAT32 no cabe en estos registros: como MS-DOS 7.1, se
        ; dan clústeres «más grandes» (hasta 32 KB) y, si aun así no cabe,
        ; se recorta a 2 GB. Lo de verdad, con la función 7303h.
        call fat_free_count
        mov edx, [cur_drv+D_NCLUS]
        mov cx, [cur_drv+D_SPCW]
.sc:
        cmp edx, 0xFFF6
        jbe .fit
        cmp cx, 64
        jae .clip
        shl cx, 1
        shr edx, 1
        shr eax, 1
        jmp .sc
.clip:
        mov edx, 0xFFF6
        cmp eax, edx
        jbe .fit
        mov eax, edx
.fit:
        mov [F_BX], ax
        mov [F_AX], cx
        mov word [F_CX], 512
        mov [F_DX], dx
        ret
.bad:
        mov word [F_AX], 0xFFFF
        ret

; ---- 73h: las funciones de FAT32 de MS-DOS 7.1 ----
;   7302h  DPB extendido de la unidad DL -> ES:DI (CX = tamaño del búfer)
;   7303h  espacio libre de la unidad de la ruta DS:DX -> ES:DI (CX = tamaño)
;   7305h  leer o escribir sectores absolutos: DL = unidad (1 = A:), CX = FFFFh,
;          SI bit 0 = escribir, DS:BX -> {dd sector, dw cuenta, dd búfer}
; Valen con cualquier FAT; las demás (7300h, 7301h, 7304h) no están.
fn_73:
        mov al, [F_AL]
        cmp al, 0x02
        je .dpb
        cmp al, 0x03
        je .free
        cmp al, 0x05
        je .abs
        mov byte [F_AL], 0          ; (como una función que no existe)
        mov ax, 0x7300
        jmp ret_err
.baddrv:
        mov ax, E_DRIVE
        jmp ret_err
.small:
        mov ax, 0x18                ; longitud de estructura incorrecta
        jmp ret_err
; -- 7303h --
.free:
        cmp word [F_CX], 0x2C
        jb .small
        mov es, [F_DS]
        mov si, [F_DX]
        mov al, [cur_drive]
        cmp byte [es:si+1], ':'
        jne .fd
        mov al, [es:si]
        and al, 0xDF
        sub al, 'A'
.fd:
        call select_drive
        jc .baddrv
        mov es, [F_ES]
        mov di, [F_DI]
        push di
        mov cx, 0x2C
        xor al, al
        rep stosb
        pop di
        mov word [es:di], 0x2C
        mov dword [es:di+0x08], 512
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .ffat
        mov dword [es:di+0x04], 4
        mov eax, [cur_drv+D_SIZE]
        mov [es:di+0x18], eax
        shr eax, 2
        mov [es:di+0x10], eax
        mov [es:di+0x20], eax
        ret
.ffat:
        movzx ecx, word [cur_drv+D_SPCW]
        mov [es:di+0x04], ecx
        call fat_free_count
        mov [es:di+0x0C], eax
        mov [es:di+0x1C], eax
        imul eax, ecx
        mov [es:di+0x14], eax
        mov eax, [cur_drv+D_NCLUS]
        mov [es:di+0x10], eax
        mov [es:di+0x20], eax
        imul eax, ecx
        mov [es:di+0x18], eax
        ret
; -- 7302h --
.dpb:
        cmp word [F_CX], 0x3F
        jb .small
        mov al, [F_DL]
        test al, al
        jnz .dd
        mov al, [cur_drive]
        inc al
.dd:
        dec al
        call select_drive
        jc .baddrv
        test byte [cur_drv+D_FLAGS], DF_ISO
        jnz .baddrv
        call cds_update             ; (el DPB de siempre, al día)
        movzx si, al
        imul si, si, DPB_LEN
        add si, dpb_tab
        mov es, [F_ES]
        mov di, [F_DI]
        mov word [es:di], 0x3D
        add di, 2
        push di
        mov cx, DPB_LEN
        rep movsb                   ; los 21h primeros octetos son los mismos
        mov cx, 0x3D - DPB_LEN
        xor al, al
        rep stosb
        pop di
        call fat_free_count
        mov [es:di+0x1F], ax
        shr eax, 16
        mov [es:di+0x21], ax
        mov eax, [cur_drv+D_DATALBA]
        mov [es:di+0x29], eax
        mov eax, [cur_drv+D_NCLUS]
        inc eax
        mov [es:di+0x2D], eax
        mov eax, [cur_drv+D_SPF]
        mov [es:di+0x31], eax
        mov eax, [cur_drv+D_HINT]
        mov [es:di+0x39], eax
        mov word [es:di+0x25], 0xFFFF
        mov word [es:di+0x27], 0xFFFF
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .dr
        ; FAT32: los campos de 16 bits del DPB viejo que no valen, a cero
        mov word [es:di+0x09], 0
        mov word [es:di+0x0F], 0
        mov ax, [cur_drv+D_FATFL]
        mov [es:di+0x23], ax
        mov ax, [cur_drv+D_FSINFO]
        test ax, ax
        jz .nfi
        mov [es:di+0x25], ax
.nfi:
        mov eax, [cur_drv+D_ROOTCLUS]
        mov [es:di+0x35], eax
        xor eax, eax
        call cache_read
        jc .dr
        mov ax, [secbuf+0x32]       ; copia del sector de arranque
        test ax, ax
        jz .dr
        mov [es:di+0x27], ax
.dr:
        ret
; -- 7305h --
.abs:
        cmp word [F_CX], 0xFFFF
        jne .afn
        mov al, [F_DL]
        dec al
        js .baddrv
        call select_raw
        jc .baddrv
        call fat_flush              ; (K6) la FAT a medias, antes (no se olvida después)
        mov es, [F_DS]
        mov bx, [F_BX]
        mov eax, [es:bx]
        mov cx, [es:bx+4]
        les bx, [es:bx+6]
        mov byte [crit_off], 1
        jcxz .aok
.al:
        cmp eax, [cur_drv+D_SIZE]
        jae .aerr
        test byte [F_SI], 1
        jnz .aw
        call read_sector
        jmp .ac
.aw:
        call write_sector
.ac:
        jc .aerr
        inc eax
        mov dx, es
        add dx, 0x20
        mov es, dx
        loop .al
.aok:
        mov byte [crit_off], 0
        test byte [F_SI], 1
        jz .ar
        call olvida_unidad
.ar:
        mov byte [wr_fail], 0
        ret
.aerr:
        mov byte [crit_off], 0
        mov byte [wr_fail], 0
        mov ax, 0x1E                ; fallo de lectura
        test byte [F_SI], 1
        jz ret_err
        call olvida_unidad
        mov ax, 0x1D                ; fallo de escritura
        jmp ret_err
.afn:
        mov ax, E_FUNC
        jmp ret_err
; se ha escrito por debajo del sistema de ficheros: lo que hubiera en las
; cachés ya no vale y la unidad se vuelve a montar en el próximo acceso
; (auditoría 05/12/2026: una sola vez, también para INT 25h/26h, que la
; repetían dos veces más)
olvida_unidad:
        mov dword [cache_lba], 0xFFFFFFFF
        mov dword [fatc_lba], 0xFFFFFFFF
        and byte [cur_drv+D_FLAGS], 0xFF ^ DF_MOUNTED
        jmp drv_store

; ---- vectores ----
fn_25:
        movzx bx, byte [F_AL]
        shl bx, 2
        xor ax, ax
        mov es, ax
        mov ax, [F_DX]
        mov dx, [F_DS]
        cli
        mov [es:bx], ax
        mov [es:bx+2], dx
        sti
        ret
fn_35:
        movzx bx, byte [F_AL]
        shl bx, 2
        xor ax, ax
        mov es, ax
        mov ax, [es:bx]
        mov [F_BX], ax
        mov ax, [es:bx+2]
        mov [F_ES], ax
        ret

; ---- fecha y hora (RTC por INT 1Ah) ----
bcd2bin:
        push cx
        mov cl, al
        shr al, 4
        mov ch, 10
        mul ch
        and cl, 0x0F
        add al, cl
        pop cx
        ret

; -----------------------------------------------------------------------------
;  Reloj. Como en MS-DOS, la fecha la lleva el núcleo (k_days, días desde el
;  1-1-1980, tomada del reloj de tiempo real al arrancar) y la hora sale de
;  los tics de la BIOS (0040:006Ch, 18,2 por segundo: así hay centésimas).
;  Al pasar la medianoche la BIOS pone a cero los tics y lo anota en
;  0040:0070h; INT 1Ah AH=00h devuelve esa marca en AL (y la borra) y aquí
;  se suma a la fecha. 2Bh y 2Dh cambian la fecha del núcleo, los tics y el
;  reloj de tiempo real (INT 1Ah AH=05h/03h).
; -----------------------------------------------------------------------------
; -> EAX = centésimas desde medianoche; pone al día k_days
clock_cs:
        push ecx
        push edx
        push bp
        xor ah, ah
        int 0x1A                    ; CX:DX = tics, AL = medianoches pasadas
        pop bp
        xor ah, ah
        add ax, [k_days]
        cmp ax, DAYS_MAX
        jbe .d
        mov ax, DAYS_MAX
.d:
        mov [k_days], ax
        mov ax, cx
        shl eax, 16
        mov ax, dx
        cmp eax, 1573040            ; un día
        jb .ok
        mov eax, 1573039
.ok:
        mov edx, 8640000            ; centésimas de un día
        mul edx
        mov ecx, 1573040
        div ecx
        pop edx
        pop ecx
        ret

; CX = año (1980-2099), DH = mes, DL = día -> AX = días desde el 1-1-1980;
; CF si la fecha no existe
ymd_days:
        push bx
        push cx
        push dx
        push si
        cmp cx, 1980
        jb .bad
        cmp cx, 2099
        ja .bad
        cmp dh, 1
        jb .bad
        cmp dh, 12
        ja .bad
        cmp dl, 1
        jb .bad
        movzx bx, dh
        mov al, [mdays+bx-1]
        cmp bl, 2
        jne .nf
        test cl, 3                  ; (de 1980 a 2099, bisiesto = múltiplo de 4)
        jnz .nf
        inc al
.nf:
        cmp dl, al
        ja .bad
        sub cx, 1980
        mov ax, 365
        push dx
        mul cx
        pop dx
        mov si, cx
        add si, 3
        shr si, 2                   ; bisiestos anteriores
        add ax, si
        ; meses anteriores
        mov si, 1
.m:
        cmp si, bx
        jae .md
        push bx
        movzx bx, byte [mdays+si-1]
        add ax, bx
        pop bx
        cmp si, 2
        jne .mn
        test cl, 3
        jnz .mn
        inc ax
.mn:
        inc si
        jmp .m
.md:
        xor dh, dh
        add ax, dx
        dec ax
        clc
        jmp .r
.bad:
        stc
.r:
        pop si
        pop dx
        pop cx
        pop bx
        ret

; AX = días desde el 1-1-1980 -> CX = año, DH = mes, DL = día
days_ymd:
        push ax
        push bx
        push si
        xor dx, dx
        mov bx, 1461                ; cuatro años (el primero, bisiesto)
        div bx
        shl ax, 2
        mov cx, ax
        add cx, 1980
        mov ax, dx
        cmp ax, 366
        jb .y
        sub ax, 366
        xor dx, dx
        mov bx, 365
        div bx
        inc ax
        add cx, ax
        mov ax, dx
.y:
        ; AX = día del año (desde 0)
        mov si, 1
.m:
        movzx bx, byte [mdays+si-1]
        cmp si, 2
        jne .n
        test cl, 3
        jnz .n
        inc bx
.n:
        cmp ax, bx
        jb .d
        sub ax, bx
        inc si
        jmp .m
.d:
        mov dx, si
        mov dh, dl
        mov dl, al
        inc dl
        pop si
        pop bx
        pop ax
        ret
        section .low
mdays   db 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
        section .text
DAYS_MAX equ 43829                  ; 31-12-2099

; AL -> BCD
bin2bcd:
        push cx
        xor ah, ah
        mov cl, 10
        div cl
        shl al, 4
        or al, ah
        pop cx
        ret

; al arrancar: la fecha del reloj de tiempo real (si la hay y vale)
clock_init:
        mov word [k_days], 16802    ; 1-1-2026
        push bp
        mov ah, 4
        int 0x1A
        pop bp
        jc .r
        mov al, ch
        call bcd2bin
        mov bl, 100
        mul bl
        mov bx, ax
        mov al, cl
        call bcd2bin
        xor ah, ah
        add bx, ax
        ; si el siglo no vale (hay relojes que no lo llevan), se deduce del
        ; año: 80-99 = 19xx, 00-79 = 20xx
        cmp bx, 1980
        jb .cen
        cmp bx, 2099
        jbe .cok
.cen:
        mov bx, 1900
        cmp al, 80
        jae .c19
        mov bx, 2000
.c19:
        add bx, ax
.cok:
        mov al, dh
        call bcd2bin
        mov dh, al
        mov al, dl
        call bcd2bin
        mov dl, al
        mov cx, bx
        call ymd_days
        jc .hora
        mov [k_days], ax
.hora:
        ; la hora: hay BIOS que ponen mal los tics al encender (la de QEMU
        ; pierde la parte alta del contador según la hora del día): se toman
        ; del reloj de tiempo real, que es el que vale
        push bp
        mov ah, 2
        int 0x1A                    ; CH:CL:DH = hora en BCD
        pop bp
        jc .r
        mov al, ch
        call bcd2bin
        cmp al, 23
        ja .r
        movzx eax, al
        imul eax, eax, 60
        push eax
        mov al, cl
        call bcd2bin
        cmp al, 59
        ja .rp
        movzx ebx, al
        pop eax
        add eax, ebx
        imul eax, eax, 60
        push eax
        mov al, dh
        call bcd2bin
        cmp al, 59
        ja .rp
        movzx ebx, al
        pop eax
        add eax, ebx                ; segundos desde medianoche
        mov edx, 1573040            ; tics = segundos * 1573040 / 86400
        mul edx
        mov ebx, 86400
        div ebx
        cmp eax, 1573040
        jb .t
        mov eax, 1573039
.t:
        mov dx, ax
        shr eax, 16
        mov cx, ax
        push bp
        mov ah, 1
        int 0x1A
        pop bp
        jmp .r
.rp:
        pop eax
.r:
        ret

fn_2a:
        call clock_cs
        mov ax, [k_days]
        call days_ymd
        mov [F_CX], cx
        mov [F_DX], dx
        add ax, 2                   ; el 1-1-1980 fue martes
        xor dx, dx
        mov cx, 7
        div cx
        mov [F_AL], dl
        ret

fn_2c:
        call clock_cs
        xor edx, edx
        mov ecx, 100
        div ecx
        mov [F_DL], dl
        xor edx, edx
        mov ecx, 60
        div ecx
        mov [F_DH], dl
        xor edx, edx
        div ecx
        mov [F_CL], dl
        mov [F_CH], al
        ret
fn_set_ok:
        mov byte [F_AL], 0
        ret

; ---- 2Bh / 2Dh: poner fecha y hora. Los valores se validan como en MS-DOS
; (AL=FFh si no valen): hay programas que detectan DESQview con una fecha
; imposible (AX=2B01h, CX='DE', DX='SQ') y esperan FFh
fn_2b:
        mov cx, [F_CX]
        mov dx, [F_DX]
        call ymd_days
        jc fn_set_bad
        push ax
        call clock_cs               ; (una medianoche pendiente no cuenta ya)
        pop ax
        mov [k_days], ax
        ; reloj de tiempo real
        mov ax, cx
        mov bl, 100
        div bl                      ; AL = siglo, AH = año
        mov bh, ah
        call bin2bcd
        mov ch, al
        mov al, bh
        call bin2bcd
        mov cl, al
        mov al, dh
        call bin2bcd
        mov dh, al
        mov al, dl
        call bin2bcd
        mov dl, al
        push bp
        mov ah, 5
        int 0x1A
        pop bp
        jmp fn_set_ok
fn_2d:
        mov cx, [F_CX]
        mov dx, [F_DX]
        cmp ch, 23
        ja fn_set_bad
        cmp cl, 59
        ja fn_set_bad
        cmp dh, 59
        ja fn_set_bad
        cmp dl, 99
        ja fn_set_bad
        call clock_cs               ; la medianoche pendiente pasa a la fecha
        ; tics de la BIOS = centésimas * 1573040 / 8640000, hacia arriba (la
        ; hora leída después no queda por debajo de la puesta)
        movzx eax, ch
        imul eax, eax, 60
        movzx ebx, cl
        add eax, ebx
        imul eax, eax, 60
        movzx ebx, dh
        add eax, ebx
        imul eax, eax, 100
        movzx ebx, dl
        add eax, ebx
        mov edx, 1573040
        mul edx
        add eax, 8640000 - 1
        adc edx, 0
        mov ebx, 8640000
        div ebx
        cmp eax, 1573040
        jb .t
        mov eax, 1573039
.t:
        mov dx, ax
        shr eax, 16
        mov cx, ax
        push bp
        mov ah, 1
        int 0x1A                    ; (borra también la marca de medianoche)
        pop bp
        ; reloj de tiempo real
        mov al, [F_CH]
        call bin2bcd
        mov ch, al
        mov al, [F_CL]
        call bin2bcd
        mov cl, al
        mov al, [F_DH]
        call bin2bcd
        mov dh, al
        xor dl, dl                  ; sin horario de verano
        push bp
        mov ah, 3
        int 0x1A
        pop bp
        jmp fn_set_ok
fn_set_bad:
        mov byte [F_AL], 0xFF
        ret

; ---- versión y varios ----
fn_30:
        ; AL=0: BH = número de OEM. AL=1: BH = indicador de versión (08h =
        ; DOS en ROM, 10h = en la HMA): ninguno de los dos
        mov bx, 0xEE00
        cmp byte [F_AL], 1
        jne .oem
        xor bx, bx
.oem:
        mov word [F_AX], DOS_MAJOR | (DOS_MINOR << 8)
        mov [F_BX], bx
        mov word [F_CX], 0
        ret
fn_33:
        mov al, [F_AL]
        cmp al, 0
        je .get
        cmp al, 1
        je .set
        cmp al, 5
        je .boot
        cmp al, 6
        je .ver
        cmp al, 0x68
        je .letras
        cmp al, 0x69
        je .quees
        cmp al, 0x6A
        je .rescan
        ret
        ; AX=336Ah (propia): volver a mirar los discos y las particiones
        ; (FDISK, FORMAT). Devuelve BX = 'HD' (en un DOS sin ella, BX igual)
.rescan:
        call disk_rescan
        mov word [F_BX], 'HD'
        ret
.get:
        mov al, [break_flag]
        mov [F_DL], al
        ret
.set:
        mov al, [F_DL]
        and al, 1
        mov [break_flag], al
        ret
.boot:
        mov al, [boot_letter]
        inc al
        mov [F_DL], al
        ret
        ; [LETRAS] AX=3368h (propia de Hispa-DOS): el medio de arranque y el
        ; reparto de las letras. BX = 'HD', DL = unidad de arranque (1 = A:),
        ; DH = su disco de la BIOS, CH = el disco duro interno (0 = no hay),
        ; CL: bit 0 = se arrancó de una memoria USB (o disco extraíble),
        ; bit 1 = reparto nuevo (interno C:, CD D:, USB X:), bit 2 = la C:
        ; está reservada (el interno no tiene partición FAT)
.letras:
        mov word [F_BX], 'HD'
        mov al, [boot_letter]
        inc al
        mov ah, [boot_drive]
        mov [F_DX], ax
        mov cl, [boot_ext]
        cmp byte [uni_modo], 0
        jne .lc
        or cl, 2
        mov al, [drv_tab+2*DRV_LEN+D_FLAGS]
        and al, DF_EXISTS | DF_FIXED | DF_DRIVER
        cmp al, DF_EXISTS | DF_FIXED
        jne .lc
        cmp byte [drv_tab+2*DRV_LEN+D_PTYPE], 0
        jne .lc
        or cl, 4
.lc:
        mov ch, [hd_int]
        mov [F_CX], cx
        ret
        ; [LETRAS] AX=3369h (propia): qué es la unidad DL (0 = A:). BX = 'HD',
        ; AL = 0 no existe, 1 disquete, 2 partición de un disco de la BIOS,
        ; 3 CD/DVD (HSPCD), 4 de un driver de soporte extraíble (HSPUSB),
        ; 5 de otro driver, 6 la C: reservada (sin partición). AH: bit 0 = es
        ; la de arranque, bit 1 = del disco duro interno, bit 2 = de una
        ; memoria USB (disco de la BIOS). CL = disco de la BIOS, CH = tipo de
        ; partición, SI:DI = su primer sector, DX = tamaño en MB. Con AL = 3,
        ; AH bit 3 = de HSPCDX (el driver del lector), no de HSPCD.
.quees:
        mov word [F_BX], 'HD'
        mov word [F_AX], 0
        movzx bx, byte [F_DL]
        cmp bx, NDRV
        jae .qr
        mov ah, 1
        cmp bl, [boot_letter]
        je .qb
        xor ah, ah
.qb:
        imul bx, bx, DRV_LEN
        add bx, drv_tab
        mov dl, [bx+D_FLAGS]
        test dl, DF_EXISTS
        jz .qr
        mov al, 1
        test dl, DF_DRIVER
        jnz .qdrv
        test dl, DF_FIXED
        jz .qs
        inc al
        mov cl, [bx+D_BIOS]
        mov ch, [bx+D_PTYPE]
        mov [F_CX], cx
        cmp cl, [hd_int]
        jne .qni
        or ah, 2
.qni:
        movzx si, cl
        cmp byte [hd_class+si-0x80], 0
        je .qnu
        or ah, 4
.qnu:
        test ch, ch
        jnz .qs
        mov al, 6
        jmp .qs
.qdrv:
        push es
        push di
        les di, [bx+D_DRVHDR]
        mov al, 3
        call es_hspcd
        jne .qno
        cmp byte [es:di+16], 'X'    ; [CD-MÚSICA] HSPCDX: CD, pero del driver
        jne .qd                     ; del lector (AH bit 3): HSPCD no la toma
        or ah, 8
        jmp short .qd
.qno:
        inc al
        test word [es:di+4], 0x0800
        jnz .qd
        inc al
.qd:
        pop di
        pop es
.qs:
        mov [F_AX], ax
        mov eax, [bx+D_START]
        mov [F_DI], ax
        shr eax, 16
        mov [F_SI], ax
        mov eax, [bx+D_SIZE]
        shr eax, 11
        mov [F_DX], ax
.qr:
        ret
.ver:
        mov word [F_BX], DOS_MAJOR | (DOS_MINOR << 8)
        mov word [F_DX], 0
        cmp byte [dos_high], 0
        je .vr
        mov byte [F_DH], 0x10       ; el DOS está en la HMA
.vr:
        ret
fn_34:
        mov word [F_ES], KSEG
        mov word [F_BX], indos
        ret
fn_37:
        cmp byte [F_AL], 0
        jne .r
        mov byte [F_DL], '/'
        mov byte [F_AL], 0
.r:
        ret
fn_38:
        ; país pedido: AL (FFh: en BX); 0 = el actual. Solo hay uno (34)
        movzx ax, byte [F_AL]
        test al, al
        jz .cur
        cmp al, 0xFF
        jne .code
        mov ax, [F_BX]
.code:
        cmp ax, 34
        jne .nf
.cur:
        ; DX = FFFFh: fijar el país (no hay nada que copiar: antes se
        ; escribía la tabla en DS:FFFFh, encima del PSP del llamante)
        cmp word [F_DX], 0xFFFF
        je .r
        mov es, [F_DS]
        mov di, [F_DX]
        mov si, country
        mov cx, 34
        rep movsb
        mov word [F_BX], 34
        mov word [F_AX], 34
.r:
        ret
.nf:
        mov ax, E_NOFILE
        jmp ret_err
        section .low
; rutina de mayúsculas del país (llamada lejana, AL >= 80h -> AL)
country_upcase:
        cmp al, 0x80
        jb .r
        push bx
        movzx bx, al
        mov al, [cs:upper_tbl+2+bx-0x80]
        pop bx
.r:
        retf
country:
        dw 1                    ; fecha: dd/mm/aa
        db "EUR", 0, 0
        db ".", 0
        db ",", 0
        db "/", 0
        db ":", 0
        db 0                    ; símbolo delante
        db 2                    ; decimales
        db 1                    ; 24 h
        dw country_upcase, KSEG ; rutina de mayúsculas
        db ";", 0
        times 10 db 0
        section .text

fn_54:
        mov byte [F_AL], 0
        ret
; 5800h/5801h: estrategia de reserva; 5802h/5803h: enlace de la memoria
; superior (UMB) a la cadena de MCB
fn_58:
        mov al, [F_AL]
        test al, al
        jz .g
        cmp al, 1
        je .s
        cmp al, 2
        je .link
        cmp al, 3
        je .setlink
        ret
.s:
        mov bl, [F_BL]
        mov al, bl
        and al, 0x3F
        cmp al, 2
        ja .bad
        cmp bl, 0xC0
        jae .bad
        mov [alloc_strat], bl
        ret
.link:
        mov al, [umb_link]
        mov [F_AL], al
        ret
.setlink:
        ; sin memoria superior (UMB) no se puede enlazar
        cmp word [umb_first], 0
        je .bad
        mov al, [F_BL]
        cmp al, 1
        ja .bad
        call umb_setlink
        ret
.bad:
        mov ax, E_FUNC
        jmp ret_err
.g:
        movzx ax, byte [alloc_strat]
        mov [F_AX], ax
.r:
        ret
fn_59:
        mov ax, [last_err]
        mov [F_AX], ax
        mov word [F_BX], 0x0101
        mov byte [F_CH], 1
        ret
fn_62:
fn_51:
        mov ax, [cur_psp]
        mov [F_BX], ax
        ret
fn_50:
        mov ax, [F_BX]
        mov [cur_psp], ax
        ret
fn_52:
        mov word [F_ES], KSEG
        mov word [F_BX], lol
        mov ax, [first_mcb]
        mov [lol-2], ax
        ret
fn_66:
        mov word [F_BX], 437
        mov word [F_DX], 437
        ret
fn_67:
        ret

; ---- 29h: analizar nombre a FCB ----
fn_29:
        push gs                     ; GS es del programa: se conserva
        call .body
        pop gs
        ret
.body:
        mov es, [F_DS]
        mov si, [F_SI]
        mov ax, [F_ES]
        mov gs, ax
        mov di, [F_DI]
        test byte [F_AL], 1
        jz .noskip
.sk:
        mov al, [es:si]
        cmp al, ' '
        je .sk1
        cmp al, 9
        je .sk1
        cmp al, ':'
        je .sk1
        cmp al, ';'
        je .sk1
        cmp al, ','
        je .sk1
        cmp al, '='
        je .sk1
        cmp al, '+'
        je .sk1
        jmp .noskip
.sk1:
        inc si
        jmp .sk
.noskip:
        mov byte [F_AL], 0
        test byte [F_AL+0], 0
        mov byte [gs:di], 0
        cmp byte [es:si+1], ':'
        jne .nodrv
        mov al, [es:si]
        and al, 0xDF
        sub al, 'A'-1
        mov [gs:di], al
        add si, 2
.nodrv:
        push di
        inc di
        mov cx, 8
        call .field
        pop di
        push di
        add di, 9
        cmp byte [es:si], '.'
        jne .noext
        inc si
        mov cx, 3
        call .field
        jmp .ed
.noext:
        mov cx, 3
.sp:
        mov byte [gs:di], ' '
        inc di
        loop .sp
.ed:
        pop di
        mov [F_SI], si
        ret
.field:
        mov al, [es:si]
        cmp al, 'a'
        jb .f1
        cmp al, 'z'
        ja .f1
        sub al, 32
.f1:
        cmp al, '*'
        je .star
        cmp al, '?'
        je .q
        cmp al, '!'
        jb .pad
        cmp al, '.'
        je .pad
        cmp al, '\'
        je .pad
        cmp al, ':'
        je .pad
        cmp al, '/'
        je .pad
        jcxz .skipc
        mov [gs:di], al
        inc di
        dec cx
.skipc:
        inc si
        jmp .field
.q:
        mov byte [F_AL], 1
        jcxz .skipc
        mov [gs:di], al
        inc di
        dec cx
        jmp .skipc
.star:
        mov byte [F_AL], 1
        inc si
.st:
        jcxz .field
        mov byte [gs:di], '?'
        inc di
        dec cx
        jmp .st
.pad:
        jcxz .pd
        mov byte [gs:di], ' '
        inc di
        loop .pad
.pd:
        ret

; ---- directorios ----
; ¿la carpeta de npath cabe como carpeta actual? Como en MS-DOS, 63 letras
; como mucho (sin «C:\»): es lo que cabe en el búfer de 64 de 47h y en la
; CDS (antes se dejaba hasta 65 y 47h desbordaba en 2 octetos el búfer del
; programa) -> CF y AX = 3 si no
npath_dir_ok:
        push si
        mov si, npath
.l:
        cmp byte [si], 0
        je .e
        inc si
        jmp .l
.e:
        cmp si, npath + 63
        pop si
        ja .bad
        clc
        ret
.bad:
        mov ax, E_NOPATH
        stc
        ret

fn_3b:
        mov es, [F_DS]
        mov si, [F_DX]
        call resolve_dir
        jc ret_err
        call npath_dir_ok
        jc ret_err
        mov [cur_clus], ax
        push ds
        pop es
        mov si, npath
        movzx di, byte [op_drv]
        imul di, di, PATHLEN
        add di, cur_paths
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        mov al, [op_drv]
        call cds_update
        ret
fn_47:
        mov al, [F_DL]
        test al, al
        jnz .d
        mov al, [cur_drive]
        inc al
.d:
        dec al
        call select_raw
        jc .bad
        movzx si, al
        imul si, si, PATHLEN
        add si, cur_paths
        mov es, [F_DS]
        mov di, [F_SI]
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        mov word [F_AX], 0x0100
        ret
.bad:
        mov ax, E_DRIVE
        jmp ret_err
fn_60:
        mov es, [F_DS]
        mov si, [F_SI]
        call normalize
        jc ret_err
        mov es, [F_ES]
        mov di, [F_DI]
        mov ax, ':\'
        mov [es:di+1], ax
        mov al, [op_drv]
        add al, 'A'
        mov [es:di], al
        add di, 3
        mov si, npath
.c:
        lodsb
        stosb
        test al, al
        jnz .c
        ret

; ---- handles ----
fn_3d:
        mov es, [F_DS]
        mov si, [F_DX]
        call open_path
        jc ret_err
        mov al, [F_AL]
        mov [di+SFT_MODE], al
        call share_open             ; ¿choca con otra apertura?
        jnc .shok
        mov byte [di+SFT_REF], 0
        mov ax, E_SHARE
        jmp ret_err
.shok:
        mov al, [F_AL]
        test al, 3
        jz .ok
        cmp byte [di+SFT_TYPE], T_FILE
        jne .ok
        test byte [di+SFT_ATTR], 1
        jz .ok
        ; En un CD/DVD todo es de solo lectura, pero muchos juegos abren sus
        ; datos para leer y escribir (AL=2) aunque solo lean: se les deja, con
        ; el handle de solo lectura (lo que se intente escribir da «acceso
        ; denegado»). Abrir solo para escribir (AL=1) sigue sin poderse.
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .deny
        and al, 3
        cmp al, 2
        jne .deny
        and byte [di+SFT_MODE], 0xFC
        jmp .ok
.deny:
        mov byte [di+SFT_REF], 0
        mov ax, E_ACCESS
        jmp ret_err
.ok:
        call jft_alloc
        jc .nohand
        call sft_index
        call jft_set
        mov [F_AX], bx
        ret
.nohand:
        mov byte [di+SFT_REF], 0
        jmp ret_err

fn_3e:
        call get_sft_bx
        jc ret_err
        mov al, 0xFF
        call jft_set
        call sft_release
        ret

fn_3f:
        call get_sft_bx
        jc ret_err
        mov al, [di+SFT_TYPE]
        cmp al, T_FILE
        je .file
        cmp al, T_CON
        je .con
        cmp al, T_DEV
        je .dev
        mov word [F_AX], 0
        ret
.dev:
        mov eax, [di+SFT_SIZE]
        mov [dc_hdr], eax
        mov al, 4
        mov dx, [F_DS]
        mov bx, [F_DX]
        mov cx, [F_CX]
        call dev_rw
        mov [F_AX], ax
        ret
.file:
        mov es, [F_DS]
        mov bx, [F_DX]
        mov cx, [F_CX]
        call file_read
        jnc .rok
        test ax, ax
        jnz .rok                    ; algo se leyó antes del error: se entrega
        ; error de disco sin nada leído: no es un fin de fichero
        mov ax, 0x1E                ; fallo de lectura
        cmp byte [io_nrdy], 0
        je ret_err
        mov ax, E_NOTREADY
        jmp ret_err
.rok:
        mov [F_AX], ax
        ret
.con:
        mov es, [F_DS]
        mov bx, [F_DX]
        mov cx, [F_CX]
        call con_read
        mov [F_AX], ax
        ret

; lectura "cocinada" de la consola: una línea con CR LF
con_read:
        push bx
        push cx
        push di
        push es
        mov ax, [conq_pos]
        cmp ax, [conq_len]
        jb .have
        push es
        push ds
        pop es
        mov di, conline
        mov byte [di], 126
        call line_input
        pop es
        mov al, 10
        call con_out
        ; como MS-DOS: una línea que empieza por Ctrl+Z es el fin de fichero
        ; (0 octetos leídos); sin esto, COPY CON, SORT o MORE leyendo del
        ; teclado no acababan nunca
        cmp byte [conline+1], 0
        je .line
        cmp byte [conline+2], 0x1A
        jne .line
        mov word [conq_len], 0
        mov word [conq_pos], 0
        xor ax, ax
        pop es
        pop di
        pop cx
        pop bx
        ret
.line:
        movzx ax, byte [conline+1]
        mov di, conline+2
        add di, ax
        mov byte [di], 13
        mov byte [di+1], 10
        add ax, 2
        mov [conq_len], ax
        mov word [conq_pos], 0
.have:
        pop es
        push es
        mov di, bx
        xor bx, bx
.cp:
        test cx, cx
        jz .d
        mov si, [conq_pos]
        cmp si, [conq_len]
        jae .d
        mov al, [conline+2+si]
        mov [es:di], al
        inc di
        inc word [conq_pos]
        inc bx
        dec cx
        jmp .cp
.d:
        mov ax, bx
        pop es
        pop di
        pop cx
        pop bx
        ret

fn_40:
        call get_sft_bx
        jc ret_err
        mov al, [di+SFT_TYPE]
        cmp al, T_CON
        je .con
        cmp al, T_NUL
        je .nul
        cmp al, T_DEV
        jne .notdev
        mov eax, [di+SFT_SIZE]
        mov [dc_hdr], eax
        mov al, 8
        mov dx, [F_DS]
        mov bx, [F_DX]
        mov cx, [F_CX]
        call dev_rw
        mov [F_AX], ax
        ret
.notdev:
        test byte [di+SFT_MODE], 3
        jz .acc
        mov cx, [F_CX]
        jcxz .trunc
        mov es, [F_DS]
        mov bx, [F_DX]
        call file_write
        mov [F_AX], ax
        ret
.trunc:
        call file_truncate
        mov word [F_AX], 0
        ret
.acc:
        mov ax, E_ACCESS
        jmp ret_err
.con:
        call brk_check
        mov es, [F_DS]
        mov si, [F_DX]
        mov cx, [F_CX]
        jcxz .nul
.l:
        mov al, [es:si]
        call con_out
        inc si
        loop .l
.nul:
        mov ax, [F_CX]
        mov [F_AX], ax
        ret

fn_42:
        call get_sft_bx
        jc ret_err
        cmp byte [di+SFT_TYPE], T_FILE
        jne .dev
        mov ax, [F_CX]
        shl eax, 16
        mov ax, [F_DX]
        mov bl, [F_AL]
        cmp bl, 0
        je .set
        cmp bl, 1
        je .cur
        cmp bl, 2
        je .end
        mov ax, E_FUNC
        jmp ret_err
.cur:
        add eax, [di+SFT_POS]
        jmp .set
.end:
        add eax, [di+SFT_SIZE]
.set:
        mov [di+SFT_POS], eax
        mov [F_AX], ax
        shr eax, 16
        mov [F_DX], ax
        ret
.dev:
        mov word [F_AX], 0
        mov word [F_DX], 0
        ret

fn_43:
        cmp byte [F_AL], 0
        jne .set
        mov es, [F_DS]
        mov si, [F_DX]
        call normalize
        jc ret_err
        call walk
        jc ret_err
        cmp byte [w_has], 0
        je .nf
        call name_nowild
        jc .nf
        call find_wname
        jc .nf
        movzx ax, byte [fentry+11]
        mov [F_CX], ax
        mov [F_AX], ax
        ret
.nf:
        mov ax, E_NOFILE
        jmp ret_err
.set:
        mov es, [F_DS]
        mov si, [F_DX]
        mov dl, 0x16
        call find_path
        jc ret_err
        call iso_deny
        jc ret_err
        test byte [fentry+11], 0x08
        jnz .sacc
        mov eax, [w_dir]
        call dir_get
        jc .sacc
        mov al, [F_CL]
        and al, 0x27
        mov ah, [si+11]
        and ah, 0x10
        or al, ah
        mov [si+11], al
        call cache_write
        ret
.sacc:
        mov ax, E_ACCESS
        jmp ret_err

fn_44:
        mov al, [F_AL]
        cmp al, 0
        je .info
        cmp al, 1
        je .ok
        cmp al, 6
        je .ready
        cmp al, 7
        je .ready
        cmp al, 8
        je .rem
        cmp al, 9
        je .remote
        cmp al, 0x0D
        je .gen
        cmp al, 2
        je .ioctl_rw
        cmp al, 3
        je .ioctl_rw
        jmp fn_unsup
.baddrv:
        mov ax, E_DRIVE
        jmp ret_err
; 4402h / 4403h: datos de control de un driver de carácter (IOCTL de entrada
; o de salida, órdenes 3 y 0Ch del driver); IFSHLP.SYS de Windows lo usa
.ioctl_rw:
        call get_sft_bx
        jc ret_err
        cmp byte [di+SFT_TYPE], T_DEV
        jne .iobad
        mov eax, [di+SFT_SIZE]          ; driver
        mov [dc_hdr], eax
        push es
        les si, [di+SFT_SIZE]
        test word [es:si+4], 0x4000     ; ¿admite IOCTL?
        pop es
        jz .iobad
        mov al, 3
        cmp byte [F_AL], 2
        je .iocmd
        mov al, 0x0C
.iocmd:
        mov dx, [F_DS]
        mov bx, [F_DX]
        mov cx, [F_CX]
        call dev_rw
        jc .ioerr
        mov [F_AX], ax
        ret
.ioerr:
        mov ax, 0x1F                    ; fallo general
        jmp ret_err
.iobad:
        mov ax, 1                       ; función no válida
        jmp ret_err
.gen:
        cmp byte [F_CL], 0x60
        je .getp
        cmp byte [F_CL], 0x40
        je .ok
        cmp byte [F_CL], 0x66
        je .getid
        cmp byte [F_CL], 0x46
        je .setid
        jmp fn_unsup
; número de serie, etiqueta y sistema de ficheros del sector de arranque
.getid:
        call bl_drive
        call select_drive
        jc .baddrv
        xor eax, eax
        call cache_read
        jc .baddrv
        mov es, [F_DS]
        mov di, [F_DX]
        mov word [es:di], 0
        add di, 2
        call ebr_off
        lea si, [bx+1]
        mov cx, 4 + 11 + 8
        rep movsb
        ret
.setid:
        call bl_drive
        call select_drive
        jc .baddrv
        xor eax, eax
        call cache_read
        jc .baddrv
        call ebr_off
        cmp byte [bx], 0x29
        jne .baddrv
        lea di, [bx+1]
        push ds
        mov ds, [F_DS]
        mov si, [F_DX]
        add si, 2
        push ds
        pop ax
        push es
        push ds
        mov ax, KSEG
        mov es, ax
        pop ds
        mov cx, 4 + 11 + 8
        rep movsb
        pop es
        pop ds
        call cache_write
        ret
.getp:
        call bl_drive
        call select_raw
        jc .baddrv
        test byte [cur_drv+D_FLAGS], DF_MOUNTED
        jnz .gm
        call mount
.gm:
        ; CD/DVD (ISO 9660): no es un disco FAT; como MS-DOS con MSCDEX,
        ; la función no existe (DOSX de Windows usa entonces 512 bytes)
        test byte [cur_drv+D_FLAGS], DF_ISO
        jz .gfat
        mov ax, 1
        jmp ret_err
.gfat:
        mov es, [F_DS]
        mov di, [F_DX]
        push di
        add di, 1
        mov cx, 6 + 25
        cmp byte [F_CH], 0x48
        jne .gz
        mov cx, 6 + 53
.gz:
        xor al, al
        rep stosb
        pop di
        mov byte [es:di+1], 7
        mov word [es:di+2], 0
        test byte [cur_drv+D_FLAGS], DF_FIXED
        jz .gfl
        mov byte [es:di+1], 5
        mov word [es:di+2], 1
.gfl:
        test byte [cur_drv+D_FLAGS], DF_MOUNTED
        jz .gnobpb
        xor eax, eax
        call cache_read
        jc .gnobpb
        push di
        add di, 7
        mov si, secbuf+0x0B
        mov cx, 25
        cmp byte [F_CH], 0x48       ; categoría de FAT32 (MS-DOS 7.1): el
        jne .gb                     ; BPB ampliado, de 53 octetos
        mov cx, 53
.gb:
        rep movsb
        pop di
        jmp .gcommon
.gnobpb:
        mov word [es:di+7], 512
        mov byte [es:di+7+10], 0xF8
        test byte [cur_drv+D_FLAGS], DF_FIXED
        jnz .gtot
        mov byte [es:di+7+10], 0xF0
.gtot:
        mov eax, [cur_drv+D_SIZE]
        cmp eax, 0xFFFF
        ja .g32
        mov [es:di+7+8], ax
        jmp .gcommon
.g32:
        mov [es:di+7+21], eax
        ; partición FAT32 (0Bh/0Ch) sin formato: como IO.SYS de MS-DOS 7.1,
        ; el BPB de la categoría 48h es de FAT32 (raíz en el clúster 2):
        ; así FORMAT sabe qué sistema de ficheros le toca
        cmp byte [F_CH], 0x48
        jne .gcommon
        mov al, [cur_drv+D_PTYPE]
        sub al, 0x0B
        cmp al, 1
        ja .gcommon
        mov byte [es:di+7+33], 2
.gcommon:
        mov ax, [cur_drv+D_SPT]
        mov [es:di+7+13], ax
        mov ax, [cur_drv+D_HEADS]
        mov [es:di+7+15], ax
        mov eax, [cur_drv+D_HIDDEN]
        mov [es:di+7+17], eax
        ; cilindros
        mov eax, [cur_drv+D_SIZE]
        movzx ecx, word [cur_drv+D_SPT]
        movzx edx, word [cur_drv+D_HEADS]
        imul ecx, edx
        jecxz .gnc
        xor edx, edx
        div ecx
        cmp eax, 0xFFFF
        jbe .gc
        mov ax, 0xFFFF
.gc:
        mov [es:di+4], ax
.gnc:
        ret
.info:
        call get_sft_bx
        jc ret_err
        mov al, [di+SFT_TYPE]
        cmp al, T_FILE
        je .finfo
        cmp al, T_CON
        je .cinfo
        cmp al, T_DEV
        jne .ninfo
        push es
        les di, [di+SFT_SIZE]
        mov ax, [es:di+4]
        pop es
        and ax, 0x001F
        or ax, 0x0080
        mov [F_DX], ax
        mov [F_AX], ax
        ret
.ninfo:
        mov word [F_DX], 0x8084
        mov word [F_AX], 0x8084
        ret
.cinfo:
        mov word [F_DX], 0x80D3
        mov word [F_AX], 0x80D3
        ret
.finfo:
        mov ax, [di+SFT_DEVI]
        mov [F_DX], ax
        mov [F_AX], ax
        ret
.ok:
        ret
.ready:
        mov byte [F_AL], 0xFF
        ret
.rem:
        call bl_drive
        call select_raw
        jc .baddrv
        mov ax, 1
        test byte [cur_drv+D_FLAGS], DF_FIXED
        jnz .rr
        xor ax, ax
.rr:
        mov [F_AX], ax
        ret
.remote:
        mov word [F_DX], 0
        ret

fn_45:
        call get_sft_bx
        jc ret_err
        call jft_alloc
        jc ret_err
        call sft_index
        call jft_set
        inc byte [di+SFT_REF]
        mov [F_AX], bx
        ret
fn_46:
        call get_sft_bx
        jc ret_err
        push di
        mov bx, [F_CX]
        cmp bx, 20
        jae .bad
        call get_sft
        jc .free
        call sft_release
.free:
        pop di
        call sft_index
        mov bx, [F_CX]
        call jft_set
        inc byte [di+SFT_REF]
        ret
.bad:
        pop di
        mov ax, E_HANDLE
        jmp ret_err

fn_57:
        call get_sft_bx
        jc ret_err
        cmp byte [F_AL], 0
        jne .set
        mov ax, [di+SFT_TIME]
        mov [F_CX], ax
        mov ax, [di+SFT_DATE]
        mov [F_DX], ax
        ret
.set:
        cmp byte [F_AL], 1
        jne .r
        mov ax, [F_CX]
        mov [di+SFT_TIME], ax
        mov ax, [F_DX]
        mov [di+SFT_DATE], ax
        or byte [di+SFT_FLAGS], 1
.r:
        ret

fn_6c:
        ; el nombre va en DS:SI: se pasa por DX a 3Dh/3Ch y al volver el
        ; llamante recupera su DX (MS-DOS lo conserva)
        push word [F_DX]
        call .body
        pop word [F_DX]
        ret
.body:
        mov al, [F_DL]              ; la acción, antes de pisar DX
        mov [x6c_act], al
        mov ax, [F_SI]
        mov [F_DX], ax
        mov al, [F_BL]
        mov [F_AL], al
        call fn_3d
        test byte [F_FL], 1
        jnz .notopen
        mov al, [x6c_act]
        and al, 0x0F
        jz .exists
        cmp al, 2
        jne .opened
        ; sustituir: vaciar
        mov bx, [F_AX]
        call get_sft
        jc .opened
        test byte [di+SFT_ATTR], 1  ; (auditoría 02/12/2026, K4) de solo lectura:
        jz .vacia                   ; no se vacía (error 5, y el handle, cerrado)
        mov al, 0xFF
        call jft_set
        call sft_release
        mov ax, E_ACCESS
        jmp ret_err
.vacia:
        mov dword [di+SFT_POS], 0
        call file_truncate
        mov word [F_CX], 3
        ret
.opened:
        mov word [F_CX], 1
        ret
.exists:
        mov bx, [F_AX]
        call get_sft
        jc .e80
        mov al, 0xFF
        call jft_set
        call sft_release
.e80:
        mov ax, E_EXISTS
        jmp ret_err
.notopen:
        cmp word [F_AX], E_NOFILE
        jne .r
        test byte [x6c_act], 0x10
        jz .r
        and byte [F_FL], 0xFE
        call fn_3c
        test byte [F_FL], 1
        jnz .r
        mov word [F_CX], 2
.r:
        ret

; ---- 3Ch / 5Bh: crear fichero ----
fn_3c:
        xor al, al
        jmp fn_create
fn_5b:
        mov al, 1
fn_create:
        call jft_alloc              ; (K7) un handle libre antes de tocar nada (solo busca)
        jc ret_err
        mov es, [F_DS]
        mov si, [F_DX]
        mov cl, [F_CL]
        call create_file
        jc ret_err
        call jft_alloc              ; (K7) el handle (ya se ha visto que lo hay)
        call sft_index
        call jft_set
        mov [F_AX], bx
        ret

; ---- 41h: borrar fichero ----
fn_41:
        mov es, [F_DS]
        mov si, [F_DX]
        mov dl, 0x16
        call find_path
        jc ret_err
        call iso_deny
        jc ret_err
        test byte [fentry+11], 0x11 ; solo lectura o carpeta: acceso denegado
        jnz .acc
        call file_is_open
        jc .shr
        ; (auditoría 02/12/2026) primero la entrada, marcada y escrita, y
        ; después la cadena: si no se puede releer la entrada, nada liberado
        ; (antes, la cadena libre y la entrada apuntando a ella: cruces)
        mov eax, [w_dir]
        call dir_get
        jc .acc
        mov byte [si], 0xE5
        call cache_write
        call fent_clus              ; (fentry: la copia de la entrada)
        call fat_free_chain
        ret
.shr:
        mov ax, E_SHARE
        jmp ret_err
.acc:
        mov ax, E_ACCESS
        jmp ret_err

; ---- 39h: crear directorio ----
fn_39:
        mov es, [F_DS]
        mov si, [F_DX]
        call normalize
        jc ret_err
        call npath_dir_ok
        jc ret_err
        call iso_deny
        jc ret_err
        call walk
        jc ret_err
        cmp byte [w_has], 0
        je .acc
        call name_ok
        jc .acc
        call find_wname
        jnc .acc
        xor eax, eax
        call fat_alloc
        jc .acc
        mov [md_clus], eax
        call zero_cluster
        ; "." y ".."
        call clus_lba
        call cache_read
        mov di, secbuf
        push es
        push ds
        pop es
        mov al, ' '
        mov cx, 64
        push di
        rep stosb
        pop di
        mov byte [di], '.'
        mov byte [di+32], '.'
        mov byte [di+33], '.'
        mov byte [di+11], 0x10
        mov byte [di+32+11], 0x10
        xor ax, ax
        push di
        lea di, [di+12]
        mov cx, 10
        rep stosb
        pop di
        push di
        lea di, [di+32+12]
        mov cx, 10
        rep stosb
        pop di
        pop es
        call dos_now
        mov [di+22], ax
        mov [di+24], dx
        mov [di+32+22], ax
        mov [di+32+24], dx
        mov si, di
        mov eax, [md_clus]
        call ent_setclus
        add si, 32
        mov eax, [w_dir]            ; (la raíz, también en FAT32, es el 0)
        call ent_setclus
        mov dword [di+28], 0
        mov dword [di+32+28], 0
        call cache_write
        ; entrada en el directorio padre
        mov eax, [w_dir]
        call dir_free_slot
        jc .free
        mov si, w_name
        mov bl, 0x10
        mov edx, [md_clus]
        call dir_make
        ret
.free:
        push ax
        mov eax, [md_clus]
        call fat_free_chain
        pop ax
        jmp ret_err
.acc:
        mov ax, E_ACCESS
        jmp ret_err

; ---- 3Ah: borrar directorio ----
fn_3a:
        mov es, [F_DS]
        mov si, [F_DX]
        mov dl, 0x16
        call find_path
        jc .np
        call iso_deny
        jc ret_err
        test byte [fentry+11], 0x10
        jz .np
        ; no puede ser el directorio actual de la unidad
        push cx
        movzx si, byte [op_drv]
        imul si, si, PATHLEN
        add si, cur_paths
        mov di, npath
.cmp:
        mov al, [di]
        test al, al
        jz .pref
        cmp al, [si]
        jne .notcur
        inc si
        inc di
        jmp .cmp
.pref:
        mov al, [si]
        test al, al
        jz .cur
        cmp al, '\'
        je .cur
.notcur:
        pop cx
        ; ¿vacío?
        mov [md_idx], cx
        call fent_clus
        test eax, eax               ; (una entrada rota que apunta a la raíz)
        jz .np
        mov [md_clus], eax
        mov cx, 2
.l:
        call dir_get
        jc .empty
        mov bl, [si]
        test bl, bl
        jz .empty
        cmp bl, 0xE5
        je .n
        cmp byte [si+11], 0x0F
        je .n
        mov ax, E_ACCESS
        jmp ret_err
.n:
        inc cx
        jmp .l
.empty:
        ; (auditoría 02/12/2026) la entrada antes que la cadena, como en 41h
        mov eax, [w_dir]
        mov cx, [md_idx]
        call dir_get
        jc .np
        mov byte [si], 0xE5
        call cache_write
        mov eax, [md_clus]
        call fat_free_chain
        ret
.cur:
        pop cx
        mov ax, E_CURDIR
        jmp ret_err
.np:
        mov ax, E_NOPATH
        jmp ret_err

; ---- 56h: renombrar / mover ----
fn_56:
        mov es, [F_DS]
        mov si, [F_DX]
        mov dl, 0x16
        call find_path
        jc ret_err
        call iso_deny
        jc ret_err
        test byte [fentry+11], 0x08
        jnz .acc
        call file_is_open
        jc .shr
        mov [rn_idx], cx
        mov eax, [w_dir]
        mov [rn_dir], eax
        mov al, [op_drv]
        mov [rn_drv], al
        push es
        push ds
        pop es
        mov si, fentry
        mov di, rn_ent
        mov cx, 16
        rep movsw
        pop es
        ; destino
        mov es, [F_ES]
        mov si, [F_DI]
        call normalize
        jc ret_err
        mov al, [op_drv]
        cmp al, [rn_drv]
        jne .nsame
        call walk
        jc ret_err
        cmp byte [w_has], 0
        je .acc
        call name_ok
        jc .acc
        call find_wname
        jnc .acc
        mov eax, [w_dir]
        cmp eax, [rn_dir]
        je .inplace
        test byte [rn_ent+11], 0x10
        jnz .acc
        ; mover a otro directorio
        call dir_free_slot
        jc ret_err
        call dir_get
        jc .acc
        push es
        push ds
        pop es
        mov di, si
        mov si, rn_ent
        push cx
        mov cx, 16
        rep movsw
        pop cx
        sub di, 32
        mov si, w_name
        mov cx, 11
        rep movsb
        pop es
        call cache_write
        mov eax, [rn_dir]
        mov cx, [rn_idx]
        call dir_get
        jc .acc
        mov byte [si], 0xE5
        call cache_write
        ret
.inplace:
        mov cx, [rn_idx]
        call dir_get
        jc .acc
        push es
        push ds
        pop es
        mov di, si
        mov si, w_name
        mov cx, 11
        rep movsb
        pop es
        call cache_write
        ret
.nsame:
        mov ax, E_NOTSAME
        jmp ret_err
.shr:
        mov ax, E_SHARE
        jmp ret_err
.acc:
        mov ax, E_ACCESS
        jmp ret_err

; ---- 68h / 6Ah: confirmar escritura ----
fn_68:
        call get_sft_bx
        jc ret_err
        cmp byte [di+SFT_TYPE], T_FILE
        jne .r
        test byte [di+SFT_FLAGS], 1
        jz .r
        call dir_update
.r:
        ret

; ---- 26h / 55h: crear PSP ----
fn_26:
        mov es, [F_DX]
        push ds
        mov ds, [cur_psp]
        xor si, si
        xor di, di
        mov cx, 0x80
        rep movsw
        pop ds
        mov word [es:0x34], 0x18
        mov [es:0x36], es
        ret
fn_55:
        mov es, [F_DX]
        push ds
        mov ds, [cur_psp]
        xor si, si
        xor di, di
        mov cx, 0x80
        rep movsw
        pop ds
        mov ax, [F_SI]
        mov [es:2], ax
        mov ax, [cur_psp]
        mov [es:0x16], ax
        mov word [es:0x32], 20
        mov word [es:0x34], 0x18
        mov [es:0x36], es
        ; los handles heredados cuentan una referencia más
        mov di, 0x18
        mov cx, 20
.inh:
        movzx bx, byte [es:di]
        cmp bx, NSFT
        jae .ni
        imul bx, bx, SFT_LEN
        SFT_GAP bx
        test byte [sft_table+bx+SFT_MODE], 0x80 ; abierto «sin heredar» (bit
        jz .ih                      ; 7 de 3Dh): el hijo no lo tiene
        mov byte [es:di], 0xFF
        jmp .ni
.ih:
        inc byte [sft_table+bx+SFT_REF]
.ni:
        inc di
        loop .inh
        mov ax, es
        mov [cur_psp], ax
        mov byte [F_AL], 0xF0
        ret

; ---- 65h: información de país extendida ----
fn_65:
        mov al, [F_AL]
        cmp al, 0x20
        jae .caps
        mov es, [F_ES]
        mov di, [F_DI]
        cmp al, 1
        je .ext
        mov bx, upper_tbl
        cmp al, 2
        je .ptr
        cmp al, 4
        je .ptr
        mov bx, fnterm_tbl
        cmp al, 5
        je .ptr
        mov bx, coll_tbl
        cmp al, 6
        je .ptr
        mov bx, dbcs_tbl
        cmp al, 7
        je .ptr
        jmp fn_unsup
.ptr:
        mov [es:di], al
        mov [es:di+1], bx
        mov word [es:di+3], KSEG
        mov word [F_CX], 5
        ret
.ext:
        ; como mucho CX octetos (antes se escribían siempre 41, aunque el
        ; búfer del programa fuera menor: hay quien pide solo 7 para saber
        ; el país y la página de códigos)
        mov cx, [F_CX]
        cmp cx, 5
        jb .short
        cmp cx, 41
        jbe .len
        mov cx, 41
.len:
        mov [F_CX], cx
        mov bx, cx
        mov si, .ext_head
        cmp cx, 7
        jbe .e1
        mov cx, 7
.e1:
        sub bx, cx
        push di
        rep movsb
        mov cx, bx
        mov si, country
        rep movsb
        pop di
        mov ax, [F_CX]
        sub ax, 3
        mov [es:di+1], ax           ; tamaño de lo que sigue
        ret
.short:
        mov ax, E_FUNC
        jmp ret_err
        section .low
.ext_head:
        db 1
        dw 38, 34, 437
        section .text
.caps:
        cmp al, 0x20
        je .c1
        cmp al, 0x21
        je .cs
        cmp al, 0x22
        je .cz
        cmp al, 0x23
        je .yn
        jmp fn_unsup
.c1:
        mov al, [F_DL]
        call upcase437
        mov [F_DL], al
        ret
.cs:
        mov es, [F_DS]
        mov di, [F_DX]
        mov cx, [F_CX]
.csl:
        jcxz .r
        mov al, [es:di]
        call upcase437
        mov [es:di], al
        inc di
        dec cx
        jmp .csl
.cz:
        mov es, [F_DS]
        mov di, [F_DX]
.czl:
        mov al, [es:di]
        test al, al
        jz .r
        call upcase437
        mov [es:di], al
        inc di
        jmp .czl
.yn:
        mov al, [F_DL]
        call upcase437
        mov word [F_AX], 1
        cmp al, 'Y'
        je .r
        cmp al, 'S'
        je .r
        mov word [F_AX], 0
        cmp al, 'N'
        je .r
        mov word [F_AX], 2
.r:
        ret

; AL -> mayúscula (página 437)
upcase437:
        cmp al, 'a'
        jb .hi
        cmp al, 'z'
        ja .hi
        sub al, 32
        ret
.hi:
        cmp al, 0x80
        jb .r
        push bx
        movzx bx, al
        mov al, [upper_tbl+2+bx-0x80]
        pop bx
.r:
        ret

; ---- Ctrl+C dentro de INT 21h: salir con los registros del usuario,
;      llamar a INT 23h y, si vuelve con IRET, repetir la función ----
do_ctrlc:
        mov al, '^'
        call con_out
        mov al, 'C'
        call con_out
        mov al, 13
        call con_out
        mov al, 10
        call con_out
        mov word [conq_len], 0
        mov word [conq_pos], 0
        call fat_flush
        K_LEAVE
        pop ax
        pop bx
        pop cx
        pop dx
        pop si
        pop di
        pop bp
        pop ds
        pop es
        sti
        ; El manejador puede volver con IRET (se repite la función) o con
        ; RETF, que deja los indicadores en la pila: entonces CF=1 pide
        ; terminar el programa y CF=0 seguir, como en MS-DOS.
        ; sin proceso (un controlador o el núcleo durante CONFIG.SYS): no
        ; hay a quién avisar ni qué terminar; solo se repite la función
        jmp KSEG:l_ctrlc            ; (sigue abajo: INT 23h es del programa)
        section .low
l_ctrlc:
        push ax
        mov ax, [cs:cur_psp]
        cmp ax, [cs:root_psp]
        pop ax
        je l_int21
        mov [cs:brk_sp], sp
        clc
        int 0x23
        jc .cf
.again:
        mov sp, [cs:brk_sp]
        jmp l_int21
.cf:
        cmp sp, [cs:brk_sp]
        je .again                   ; IRET o RETF 2: se repite
        mov sp, [cs:brk_sp]
        mov byte [cs:term_type], 1
        mov ax, 0x4C03
        jmp l_int21
        section .text

; ¿hay un Ctrl+C esperando en el teclado? MS-DOS lo mira en cada función de
; salida por consola (02h, 09h, 40h) y en la 0Bh: así se puede cortar un
; programa que escribe sin parar o que calcula mirando el teclado con 0Bh.
; Solo dentro de INT 21h (BP = marco del llamante).
brk_check:
        push ax
        call con_check
        jz .r
        cmp byte [peek_ch], 3
        jne .r
        call con_getc               ; retirarlo
        jmp do_ctrlc                ; (rehace la pila desde BP)
.r:
        pop ax
        ret

; ---- 5Dh: SDA (06h) y lista de zonas de la SDA (0Bh) ----
fn_5d:
        mov al, [F_AL]
        cmp al, 0x06
        je .sda
        cmp al, 0x0B
        je .list
        jmp fn_unsup
.sda:
        mov word [F_DS], KSEG
        mov word [F_SI], sda
        mov word [F_CX], SDA_LEN
        mov word [F_DX], 0x18
        ret
.list:
        mov word [F_DS], KSEG
        mov word [F_SI], sda_list
        ret

; ---- 5Ah: crear un fichero temporal con nombre único en DS:DX ----
fn_5a:
        mov es, [F_DS]
        mov di, [F_DX]
        ; final de la ruta
.e:
        cmp byte [es:di], 0
        je .end
        inc di
        jmp .e
.end:
        mov [tmp_end], di
.try:
        mov di, [tmp_end]
        mov eax, 'HSP0'
        mov [es:di], eax
        inc word [tmp_count]
        mov ax, [tmp_count]
        ; cuatro cifras hexadecimales del contador
        mov cx, 4
        add di, 3
.h:
        rol ax, 4
        push ax
        and al, 15
        add al, 'A'
        mov [es:di], al
        inc di
        pop ax
        loop .h
        mov dword [es:di], '.TMP'
        mov byte [es:di+4], 0
        and byte [F_FL], 0xFE
        mov byte [F_AL], 1
        call jft_alloc              ; (K7) un handle libre antes de crear (solo busca)
        jc ret_err
        mov si, [F_DX]
        mov cl, [F_CL]
        mov al, 1
        call create_file
        jnc .ok
        cmp ax, E_EXISTS
        je .try
        jmp ret_err
.ok:
        call jft_alloc              ; (K7) el handle (ya se ha visto que lo hay)
        call sft_index
        call jft_set
        mov [F_AX], bx
        ret

; ---- memoria ----
fn_48:
        mov bx, [F_BX]
        call mcb_alloc
        jc .err
        mov [F_AX], ax
        ret
.err:
        mov [F_BX], bx
        jmp ret_err
fn_49:
        mov es, [F_ES]
        call mcb_free
        jc ret_err
        ret
fn_4a:
        mov es, [F_ES]
        mov bx, [F_BX]
        call mcb_resize
        jc .err
        ; como MS-DOS: el bloque pasa a ser del proceso actual
        mov ax, es
        dec ax
        mov es, ax
        mov ax, [cur_psp]
        mov [es:1], ax
        ret
.err:
        mov [F_BX], bx
        jmp ret_err

; ---- 4Dh: código de retorno ----
fn_4d:
        mov ax, [last_ret]
        mov [F_AX], ax
        mov word [last_ret], 0
        ret

; ---- buscar ficheros ----
fn_4e:
        mov es, [F_DS]
        mov si, [F_DX]
        call normalize
        jc ret_err
        call walk
        jc ret_err
        ; la etiqueta de volumen se busca siempre en la raíz
        cmp byte [F_CL], 0x08
        jne .nolab
        mov dword [w_dir], 0
.nolab:
        les di, [dta_off]
        mov al, [op_drv]
        inc al
        mov [es:di], al
        cmp byte [w_has], 0
        jne .pat
        mov si, all11
        jmp .cpp
.pat:
        ; nombre de dispositivo (NUL, CON...): existe en cualquier carpeta
        ; que exista (el clásico IF EXIST carpeta\NUL); 4Fh no da más
        call check_device
        jnc .nodev
        mov word [es:di+17], 0
        mov byte [es:di+0x15], 0x40
        xor eax, eax
        mov [es:di+0x16], eax
        mov [es:di+0x1A], eax
        mov si, w_name
        add di, 0x1E
        mov cx, 8
.dn:
        lodsb
        cmp al, ' '
        je .dne
        stosb
        loop .dn
.dne:
        xor al, al
        stosb
        ret
.nodev:
        mov si, w_name
.cpp:
        push di
        inc di
        mov cx, 11
        rep movsb
        pop di
        mov al, [F_CL]
        mov [es:di+12], al
        mov word [es:di+13], 0
        mov eax, [w_dir]
        mov [es:di+15], ax
        shr eax, 16
        mov [es:di+19], ax          ; (parte alta del clúster: FAT32)
        mov word [es:di+17], 0x444E
        call find_step
        jnc .r
        mov ax, E_NOMORE            ; como MS-DOS: 12h si nada coincide
        jmp ret_err
.r:
        ret
fn_4f:
        les di, [dta_off]
        cmp word [es:di+17], 0x444E
        jne .nm
        call find_step
        jnc .r
.nm:
        mov ax, E_NOMORE
        jmp ret_err
.r:
        ret

; DTA en ES:DI -> busca desde el índice guardado y rellena el resultado
find_step:
        mov al, [es:di]
        dec al
        call select_drive
        jnc .sel
        ret
.sel:
        push es
        push di
        lea si, [di+1]
        push ds
        mov ax, es
        mov ds, ax
        mov bx, pat_tmp
        push es
        mov ax, KSEG
        mov es, ax
        mov di, bx
        mov cx, 11
        rep movsb
        pop es
        pop ds
        pop di
        push di
        mov ax, [es:di+19]
        shl eax, 16
        mov ax, [es:di+15]
        mov cx, [es:di+13]
        mov dl, [es:di+12]
        mov si, pat_tmp
        call find_entry
        pop di
        pop es
        jc .nf
        inc cx
        mov [es:di+13], cx
        mov al, [fentry+11]
        mov [es:di+0x15], al
        mov ax, [fentry+22]
        mov [es:di+0x16], ax
        mov ax, [fentry+24]
        mov [es:di+0x18], ax
        mov eax, [fentry+28]
        mov [es:di+0x1A], eax
        push di
        add di, 0x1E
        mov si, fentry
        call from11
        pop di
        clc
        ret
.nf:
        stc
        ret

; ---- 4Bh: cargar y ejecutar ----
fn_4b:
        mov byte [crit_gave], 0xFF
        mov al, [F_AL]
        mov [ex_mode], al
        cmp al, 0
        je .go
        cmp al, 1
        je .go
        cmp al, 3
        jne .bad
        jmp exec_overlay
.bad:
        mov ax, E_FUNC
        jmp ret_err
.go:
        mov ax, [F_BX]
        mov [ex_pb], ax
        mov ax, [F_ES]
        mov [ex_pb+2], ax
        mov es, [F_DS]
        mov si, [F_DX]
        call normalize
        jc ret_err
        ; ruta completa del programa para el entorno
        push ds
        pop es
        mov di, ex_path
        mov al, [op_drv]
        add al, 'A'
        mov ah, ':'
        stosw
        mov al, '\'
        stosb
        mov si, npath
.cpn:
        lodsb
        stosb
        test al, al
        jnz .cpn
        mov ax, di
        sub ax, ex_path
        mov [ex_plen], ax
        call walk
        jc ret_err
        cmp byte [w_has], 0
        je .nf
        mov eax, [w_dir]
        xor cx, cx
        mov si, w_name
        mov dl, 0x06
        call find_entry
        jc .nf
        mov di, ex_sft
        call sft_fill_file
        ; cabecera
        push ds
        pop es
        mov bx, ex_hdr
        mov dword [ex_hdr+28], 0    ; (la marca del compresor: ver .gotexe)
        mov cx, 32
        call file_read
        mov word [ex_isexe], 0
        cmp ax, 28
        jb .com
        mov ax, [ex_hdr]
        cmp ax, 'MZ'
        je .exe
        cmp ax, 'ZM'
        je .exe
        jmp .com
.exe:
        mov word [ex_isexe], 1
.com:
        call build_env
        jc ret_err
        mov [ex_env], ax
        cmp word [ex_isexe], 0
        jne .exe_alloc
        ; .COM: toda la memoria disponible
        mov bx, 0xFFFF
        call mcb_alloc
        mov eax, [ex_sft+SFT_SIZE]
        cmp eax, 0xFF00
        ja .toobig
        add eax, 0x100 + 0x100 + 15 ; (en 32 bits: con 16 se desbordaba)
        shr eax, 4
        cmp bx, ax
        jb .nomem
        call mcb_alloc
        jc .nomem
        mov [ex_psp], ax
        mov [ex_size], bx
        jmp .allocd
.toobig:
        mov ax, E_FORMAT
        jmp .fail_env
.exe_alloc:
        mov word [ex_pad], 0
        ; tamaño de la imagen
        movzx eax, word [ex_hdr+4]
        shl eax, 9
        movzx ecx, word [ex_hdr+2]
        test ecx, ecx
        jz .full
        sub eax, 512
        add eax, ecx
.full:
        movzx ecx, word [ex_hdr+8]
        shl ecx, 4
        sub eax, ecx
        jb .bad_exe
        mov [ex_img], eax
        add eax, 15
        shr eax, 4
        add eax, 0x10
        mov [ex_need], eax
        movzx ecx, word [ex_hdr+0x0A]
        add eax, ecx
        cmp eax, 0xFFFF
        ja .nomem_e
        mov [ex_min], ax
.exe_again:
        ; MINALLOC = MAXALLOC = 0: como MS-DOS, el programa recibe el bloque
        ; libre mayor entero y la imagen se carga al final (el PSP queda al
        ; principio). KRNL386.EXE de Windows 3.1x depende de ello: da por
        ; libre la memoria que sigue al PSP.
        mov byte [ex_high], 0
        mov ax, [ex_hdr+0x0A]
        or ax, [ex_hdr+0x0C]
        jnz .exe_low
        mov bx, 0xFFFF
        call mcb_alloc                  ; falla: BX = bloque mayor
        cmp bx, [ex_min]
        jb .nomem
        call mcb_alloc
        jc .nomem
        mov byte [ex_high], 1
        jmp .gotexe
.exe_low:
        mov eax, [ex_need]
        movzx ecx, word [ex_hdr+0x0C]
        add eax, ecx
        cmp eax, 0xFFFF
        jbe .mx
        mov eax, 0xFFFF
.mx:
        ; MAXALLOC menor que MINALLOC: manda MINALLOC
        cmp ax, [ex_min]
        jae .mx2
        mov ax, [ex_min]
.mx2:
        mov bx, ax
        call mcb_alloc
        jnc .gotexe
        cmp bx, [ex_min]
        jb .nomem
        call mcb_alloc
        jc .nomem
.gotexe:
        ; Ningún .EXE se carga en los primeros 64 KB (lo que hace LOADFIX en
        ; MS-DOS): los comprimidos con EXEPACK y algunos cargadores de juegos
        ; salen con «Packed file is corrupt» si su segmento es menor que
        ; 1000h, y con el núcleo en la HMA y el intérprete partido los
        ; programas ya quedan tan abajo. El hueco hasta 1000h se queda como
        ; un bloque del sistema («RELLENO») apuntado al programa: se libera
        ; cuando termina (mcb_free_owner). No puede ser del propio programa:
        ; hay cargadores que liberan todos sus bloques y luego reservan, y lo
        ; que piden caería en ese hueco pequeño.
        cmp ax, 0x1000
        jae .segok
        cmp word [ex_pad], 0
        jne .segok
        ; (un .EXE con CS = FFF0h, es decir, CS = PSP, es un .COM con
        ; cabecera, como VENTANAS.COM: se carga donde iría un .COM)
        cmp word [ex_hdr+0x16], 0xFFF0
        je .segok
        ; Los comprimidos con LZEXE (marca «LZ09» o «LZ91» en la cabecera:
        ; Commander Keen 4, 5 y 6 y muchos juegos más) no tienen ese fallo, y
        ; el relleno les quita memoria: con los controladores en la memoria
        ; superior son hasta 36 KB, y Keen cuenta lo que le queda tras
        ; cargarse («Memory Available to Game»).
        cmp word [ex_hdr+0x1C], 'LZ'
        jne .rell
        cmp word [ex_hdr+0x1E], '09'
        je .segok
        cmp word [ex_hdr+0x1E], '91'
        je .segok
.rell:
        mov es, ax
        mov dx, ax
        call mcb_free
        mov bx, 0x1000
        sub bx, dx
        call mcb_alloc
        jc .exe_again               ; (no debería: se acaba de liberar más)
        mov [ex_pad], ax
        jmp .exe_again
.segok:
        mov [ex_psp], ax
        mov [ex_size], bx
        ; el relleno: bloque del sistema con el PSP del programa apuntado
        mov dx, [ex_pad]
        test dx, dx
        jz .nopad
        push es
        dec dx
        mov es, dx
        mov word [es:1], 8
        mov [es:5], ax
        mov dword [es:8], 'RELL'
        mov dword [es:12], 'ENO'
        pop es
.nopad:
        jmp .allocd
.bad_exe:
        mov ax, E_FORMAT
        jmp .fail_env
.nomem_e:
.nomem:
        mov ax, E_NOMEM
.fail_env:
        cmp word [ex_isexe], 0
        je .fe2
        cmp word [ex_pad], 0
        je .fe2
        push ax
        mov es, [ex_pad]
        call mcb_free
        mov word [ex_pad], 0
        pop ax
.fe2:
        push ax
        mov es, [ex_env]
        call mcb_free
        pop ax
        jmp ret_err
.allocd:
        ; dueños: el nuevo PSP
        mov ax, [ex_psp]
        mov bx, ax
        dec bx
        mov es, bx
        mov [es:1], ax
        mov bx, [ex_env]
        dec bx
        mov es, bx
        mov [es:1], ax
        call build_psp
        ; nombre del programa en el MCB de su PSP
        mov ax, [ex_psp]
        dec ax
        mov es, ax
        mov di, 8
        mov si, w_name
        mov cx, 8
.mn:
        lodsb
        cmp al, ' '
        jne .mn1
        xor al, al
.mn1:
        stosb
        loop .mn
        ; cargar la imagen
        cmp word [ex_isexe], 0
        jne .load_exe
        mov dword [ex_sft+SFT_POS], 0
        mov es, [ex_psp]
        mov bx, 0x100
        mov cx, [ex_sft+SFT_SIZE]
        mov di, ex_sft
        call file_read
        jc .ioerr
        mov ax, [ex_psp]
        mov [ex_cs], ax
        mov [ex_ss], ax
        mov word [ex_ip], 0x100
        mov ax, 0xFFFE
        cmp word [ex_size], 0x1000
        jae .sp
        mov ax, [ex_size]
        shl ax, 4
        sub ax, 2
.sp:
        mov [ex_sp], ax
        mov es, [ex_psp]
        mov bx, ax
        mov word [es:bx], 0
        jmp .launch
.load_exe:
        movzx eax, word [ex_hdr+8]
        shl eax, 4
        mov [ex_sft+SFT_POS], eax
        mov ax, [ex_psp]
        add ax, 0x10
        cmp byte [ex_high], 0
        je .ld_low
        mov ax, [ex_psp]                ; al final del bloque
        add ax, [ex_size]
        sub ax, [ex_need]
        add ax, 0x10
.ld_low:
        mov [ex_load], ax
        mov [ex_cur], ax
.chunk:
        mov eax, [ex_img]
        test eax, eax
        jz .reloc
        cmp eax, 0x8000
        jbe .last
        mov eax, 0x8000
.last:
        mov cx, ax
        sub [ex_img], eax
        mov es, [ex_cur]
        xor bx, bx
        mov di, ex_sft
        call file_read
        jc .ioerr
        add word [ex_cur], 0x800
        jmp .chunk
.reloc:
        movzx eax, word [ex_hdr+0x18]
        mov [ex_sft+SFT_POS], eax
        mov cx, [ex_hdr+6]
.rl:
        jcxz .rdone
        push cx
        push ds
        pop es
        mov bx, ex_rel
        mov cx, 4
        mov di, ex_sft
        call file_read
        pop cx
        jc .ioerr
        cmp ax, 4                   ; .EXE truncado: sin la reubicación entera
        jb .ioerr                   ; (antes se usaba la anterior)
        mov ax, [ex_rel+2]
        add ax, [ex_load]
        mov es, ax
        mov bx, [ex_rel]
        mov ax, [ex_load]
        add [es:bx], ax
        dec cx
        jmp .rl
.rdone:
        mov ax, [ex_hdr+0x16]
        add ax, [ex_load]
        mov [ex_cs], ax
        mov ax, [ex_hdr+0x14]
        mov [ex_ip], ax
        mov ax, [ex_hdr+0x0E]
        add ax, [ex_load]
        mov [ex_ss], ax
        mov ax, [ex_hdr+0x10]
        mov [ex_sp], ax
.launch:
        ; guardar la pila del padre y su DTA
        mov es, [cur_psp]
        mov ax, [F_USP]
        mov [es:0x2E], ax
        mov ax, [F_USS]
        mov [es:0x30], ax
        mov es, [ex_psp]
        mov ax, [dta_off]
        mov [es:0x3C], ax
        mov ax, [dta_seg]
        mov [es:0x3E], ax
        ; dirección de terminación (INT 22h) = vuelta del EXEC
        mov ax, [F_IP]
        mov [es:0x0A], ax
        mov ax, [F_CS]
        mov [es:0x0C], ax
        cmp byte [ex_mode], 1
        jne .run
        ; 4B01h: devolver SS:SP y CS:IP iniciales sin ejecutar
        ; DOS deja el AX inicial en la pila y devuelve SP-2
        push es
        mov es, [ex_ss]
        mov bx, [ex_sp]
        sub bx, 2
        mov word [es:bx], 0
        mov [ex_sp], bx
        pop es
        les di, [ex_pb]
        mov ax, [ex_sp]
        mov [es:di+0x0E], ax
        mov ax, [ex_ss]
        mov [es:di+0x10], ax
        mov ax, [ex_ip]
        mov [es:di+0x12], ax
        mov ax, [ex_cs]
        mov [es:di+0x14], ax
        mov ax, [ex_psp]
        mov [cur_psp], ax
        mov [dta_seg], ax
        mov word [dta_off], 0x80
        ret
.run:
        mov ax, [ex_psp]
        mov [cur_psp], ax
        mov [dta_seg], ax
        mov word [dta_off], 0x80
        ; dejar el marco del padre en su pila (al terminar el hijo se vuelve
        ; por él) y soltar la pila del núcleo
        les di, [F_USP]
        mov si, bp
        mov cx, 12
        rep ss movsw
        cli
        jmp KSEG:.exe_go
        ; El salto al programa se da desde un trozo que siempre está abajo
        ; (este código puede correr en la HMA), y sin tocar la pila del
        ; programa, como MS-DOS: hay .EXE que empiezan con SP = 2 (lanzadores
        ; de juegos); apilar ahí CS:IP para un RETF daba la vuelta a SP,
        ; pisaba SS:0000 y podía saltar a 0000:0000.
        section .low
.exe_go:
        mov bx, [F_OWN]
        test bx, bx
        jz .nown
        mov byte [bx], 0
.nown:
        dec byte [indos]
        mov dx, [ex_psp]
        mov ax, [ex_ss]
        mov bx, [ex_sp]
        mov ss, ax
        mov sp, bx
        sti
        mov es, dx
        xor ax, ax
        xor bx, bx
        xor cx, cx
        xor si, si
        xor di, di
        xor bp, bp
        mov ds, dx
        jmp far [cs:ex_ip]
        section .text
.ioerr:
        mov ax, [ex_psp]
        call mcb_free_owner
        mov ax, E_FORMAT
        jmp ret_err
.nf:
        mov ax, E_NOFILE
        jmp ret_err

; 4B03h: cargar un overlay en ES:BX -> {seg de carga, factor de reubicación}
exec_overlay:
        mov es, [F_ES]
        mov bx, [F_BX]
        mov ax, [es:bx]
        mov [ov_seg], ax
        mov ax, [es:bx+2]
        mov [ov_fact], ax
        mov es, [F_DS]
        mov si, [F_DX]
        call normalize
        jc ret_err
        call walk
        jc ret_err
        cmp byte [w_has], 0
        je .nf
        mov eax, [w_dir]
        xor cx, cx
        mov si, w_name
        mov dl, 0x06
        call find_entry
        jc .nf
        mov di, ex_sft
        call sft_fill_file
        push ds
        pop es
        mov bx, ex_hdr
        mov cx, 28
        call file_read
        cmp ax, 28
        jb .com
        mov ax, [ex_hdr]
        cmp ax, 'MZ'
        je .exe
        cmp ax, 'ZM'
        je .exe
.com:
        mov dword [ex_sft+SFT_POS], 0
        mov eax, [ex_sft+SFT_SIZE]
        mov [ex_img], eax
        jmp .load
.exe:
        movzx eax, word [ex_hdr+4]
        shl eax, 9
        movzx ecx, word [ex_hdr+2]
        test ecx, ecx
        jz .full
        sub eax, 512
        add eax, ecx
.full:
        movzx ecx, word [ex_hdr+8]
        shl ecx, 4
        sub eax, ecx
        mov [ex_img], eax
        mov [ex_sft+SFT_POS], ecx
.load:
        mov ax, [ov_seg]
        mov [ex_cur], ax
.chunk:
        mov eax, [ex_img]
        test eax, eax
        jz .reloc
        cmp eax, 0x8000
        jbe .last
        mov eax, 0x8000
.last:
        mov cx, ax
        sub [ex_img], eax
        mov es, [ex_cur]
        xor bx, bx
        mov di, ex_sft
        call file_read
        add word [ex_cur], 0x800
        jmp .chunk
.reloc:
        cmp word [ex_hdr], 'MZ'
        je .rl0
        cmp word [ex_hdr], 'ZM'
        jne .done
.rl0:
        movzx eax, word [ex_hdr+0x18]
        mov [ex_sft+SFT_POS], eax
        mov cx, [ex_hdr+6]
.rl:
        jcxz .done
        push cx
        push ds
        pop es
        mov bx, ex_rel
        mov cx, 4
        mov di, ex_sft
        call file_read
        pop cx
        jc .trunc
        cmp ax, 4                   ; .EXE truncado
        jb .trunc
        mov ax, [ex_rel+2]
        add ax, [ov_seg]
        mov es, ax
        mov bx, [ex_rel]
        mov ax, [ov_fact]
        add [es:bx], ax
        dec cx
        jmp .rl
.done:
        ret
.trunc:
        mov ax, E_FORMAT
        jmp ret_err
.nf:
        mov ax, E_NOFILE
        jmp ret_err

; entorno para el hijo -> AX = segmento
build_env:
        push es
        les si, [ex_pb]
        mov ax, [es:si]
        test ax, ax
        jnz .src
        mov es, [cur_psp]
        mov ax, [es:0x2C]
.src:
        mov [ex_esrc], ax
        xor cx, cx
        test ax, ax
        jz .len0
        mov es, ax
        xor si, si
.s:
        cmp byte [es:si], 0
        je .se
.ss:
        inc si
        cmp si, 0x7F00
        jae .se
        cmp byte [es:si-1], 0
        jne .ss
        jmp .s
.se:
        mov cx, si
.len0:
        mov [ex_elen], cx
        mov bx, cx
        add bx, 4
        add bx, [ex_plen]
        add bx, 15
        shr bx, 4
        call mcb_alloc
        jc .err
        mov es, ax
        xor di, di
        mov cx, [ex_elen]
        push ds
        mov si, [ex_esrc]
        test si, si
        jz .noc
        mov ds, si
        xor si, si
        rep movsb
.noc:
        pop ds
        xor al, al
        stosb
        ; un entorno vacío son dos ceros (los programas buscan el doble
        ; cero para encontrar su nombre)
        cmp word [ex_elen], 0
        jne .ne
        stosb
.ne:
        mov ax, 1
        stosw
        mov si, ex_path
        mov cx, [ex_plen]
        rep movsb
        mov ax, es
        pop es
        clc
        ret
.err:
        pop es
        stc
        ret

; construir el PSP en ex_psp (tamaño ex_size)
build_psp:
        mov es, [ex_psp]
        xor di, di
        xor ax, ax
        mov cx, 128
        rep stosw
        mov word [es:0], 0x20CD
        mov ax, [ex_psp]
        add ax, [ex_size]
        mov [es:2], ax
        ; +05: llamada lejana de CP/M; su desplazamiento (+06) es el tamaño
        ; utilizable del segmento, y los programas antiguos lo leen para
        ; saber cuánta memoria tienen (con 0 creen que no hay ninguna)
        mov ax, [ex_size]
        cmp ax, 0x20
        jb .nop6
        cmp ax, 0x1000
        jb .p6
        mov ax, 0x1000
.p6:
        sub ax, 0x11
        mov bx, 0x000C              ; (1000Ch - AX: segmento:desplazamiento
        sub bx, ax                  ;  = 10000Ch, que con la A20 es 0000:00C0)
        shl ax, 4
        mov byte [es:5], 0x9A
        mov [es:6], ax
        mov [es:8], bx
.nop6:
        push ds
        xor ax, ax
        mov ds, ax
        mov eax, [ds:0x22*4]
        mov [es:0x0A], eax
        mov eax, [ds:0x23*4]
        mov [es:0x0E], eax
        mov eax, [ds:0x24*4]
        mov [es:0x12], eax
        pop ds
        mov ax, [cur_psp]
        mov [es:0x16], ax
        ; heredar handles
        push ds
        mov ds, ax
        lds si, [ds:0x34]
        mov di, 0x18
        mov cx, 20
        rep movsb
        pop ds
        mov di, 0x18
        mov cx, 20
.inh:
        movzx bx, byte [es:di]
        cmp bx, NSFT
        jae .ni
        imul bx, bx, SFT_LEN
        SFT_GAP bx
        test byte [sft_table+bx+SFT_MODE], 0x80 ; abierto «sin heredar» (bit
        jz .ih                      ; 7 de 3Dh): el hijo no lo tiene
        mov byte [es:di], 0xFF
        jmp .ni
.ih:
        inc byte [sft_table+bx+SFT_REF]
.ni:
        inc di
        loop .inh
        mov ax, [ex_env]
        mov [es:0x2C], ax
        mov word [es:0x32], 20
        mov word [es:0x34], 0x18
        mov [es:0x36], es
        mov dword [es:0x38], 0xFFFFFFFF
        mov word [es:0x50], 0x21CD
        mov byte [es:0x52], 0xCB
        ; FCB y cola de órdenes desde el bloque de parámetros
        push ds
        lds si, [ex_pb]
        mov bx, si
        lds si, [bx+6]
        mov ax, ds
        test ax, ax
        jz .nf1
        mov di, 0x5C
        mov cx, 16
        rep movsb
.nf1:
        pop ds
        push ds
        lds si, [ex_pb]
        mov bx, si
        lds si, [bx+10]
        mov ax, ds
        test ax, ax
        jz .nf2
        mov di, 0x6C
        mov cx, 16
        rep movsb
.nf2:
        pop ds
        push ds
        lds si, [ex_pb]
        mov bx, si
        lds si, [bx+2]
        mov ax, ds
        test ax, ax
        jz .nt
        movzx cx, byte [si]
        cmp cx, 126
        jbe .tl
        mov cx, 126
.tl:
        mov di, 0x80
        mov [es:di], cl
        inc si
        inc di
        rep movsb
        mov byte [es:di], 13
        jmp .td
.nt:
        mov byte [es:0x81], 13
.td:
        pop ds
        ret

; ---- terminar el programa actual (AL = código, AH = tipo) ----
do_term:
        mov [last_ret], ax
        mov bx, [cur_psp]
        mov es, bx
        mov cx, [es:0x16]
        cmp cx, bx
        je .root
        cmp ah, 3
        jne .free
        mov bx, [F_DX]
        cmp bx, 6
        jae .tsz
        mov bx, 6
.tsz:
        call mcb_resize
        jmp .rest
.free:
        ; cerrar sus handles
        push cx
        mov cx, 20
        les di, [es:0x34]
.cl:
        movzx bx, byte [es:di]
        cmp bx, NSFT
        jae .cn
        imul bx, bx, SFT_LEN
        SFT_GAP bx
        push di
        lea di, [sft_table+bx]
        call sft_release
        pop di
.cn:
        mov byte [es:di], 0xFF
        inc di
        loop .cl
        pop cx
        call fcb_term               ; y lo que abrió con FCB sin cerrar
        mov ax, [cur_psp]
        call mcb_free_owner
.rest:
        mov es, [cur_psp]
        mov eax, [es:0x0A]
        mov [term_addr], eax
        ; restaurar INT 22h-24h y la DTA del padre
        push ds
        xor ax, ax
        mov ds, ax
        mov eax, [es:0x0A]
        mov [ds:0x22*4], eax
        mov eax, [es:0x0E]
        mov [ds:0x23*4], eax
        mov eax, [es:0x12]
        mov [ds:0x24*4], eax
        pop ds
        mov ax, [es:0x3C]
        mov [dta_off], ax
        mov ax, [es:0x3E]
        mov [dta_seg], ax
        mov [cur_psp], cx
        mov word [conq_len], 0
        mov word [conq_pos], 0
        mov es, cx
        ; el marco del padre (el de su EXEC, en su pila) pasa a ser el de
        ; esta llamada: se vuelve por él
        mov sp, bp
        push ds
        lds si, [es:0x2E]
        mov [F_USP], si
        mov [F_USS], ds
        push ss
        pop es
        mov di, bp
        mov cx, 12
        rep movsw
        pop ds
        mov byte [indos], 1         ; (lo que el proceso dejara a medias)
        and byte [F_FL], 0xFE
        mov eax, [term_addr]
        test eax, eax
        jz .keep
        mov [F_IP], eax
.keep:
        ; volver con interrupciones activas y sin paso a paso
        mov word [F_FL], 0x0202
        jmp i21_ret
.root:
        mov si, msg_rootterm
        call kputs
        jmp halt

; =============================================================================
;  FCB (bloques de control de fichero, API de DOS 1.x)
;  FCB: +00 unidad, +01 nombre(8), +09 ext(3), +0C bloque, +0E tamaño de
;  registro, +10 tamaño, +14 fecha, +16 hora, +18 reservado (SFT+1, 'H'),
;  +20 registro actual, +21 registro aleatorio. Extendido: FF,5 x 0,atrib.
; =============================================================================
; -> [fcb_off] = parte normal del FCB del llamante (ES = su segmento)
fcb_setup:
        mov es, [F_DS]
        mov di, [F_DX]
        mov byte [fcb_ext], 0
        mov byte [fcb_attr], 0
        cmp byte [es:di], 0xFF
        jne .n
        mov byte [fcb_ext], 1
        mov al, [es:di+6]
        mov [fcb_attr], al
        add di, 7
.n:
        mov [fcb_off], di
        ret

; nombre del FCB -> fcb_name ("X:NOMBRE.EXT"), normalize + walk
fcb_resolve:
        mov es, [F_DS]
        mov si, [fcb_off]
        mov al, [es:si]
        test al, al
        jnz .d
        mov al, [cur_drive]
        inc al
.d:
        add al, 'A' - 1
        mov [fcb_name], al
        mov byte [fcb_name+1], ':'
        push ds
        push es
        pop ds
        inc si
        mov di, fcb_n11
        push es
        mov ax, KSEG
        mov es, ax
        mov cx, 11
        rep movsb
        pop es
        pop ds
        push es
        push ds
        pop es
        mov si, fcb_n11
        mov di, fcb_name+2
        call from11
        mov si, fcb_name
        call normalize
        pop es
        jc .r
        call walk
        jc .r
        cmp byte [w_has], 0
        je .bad
        ; la etiqueta de volumen vive siempre en la raíz
        cmp byte [fcb_attr], 0x08
        jne .nolab
        mov dword [w_dir], 0
.nolab:
        ; el nombre conserva los '?' del FCB
        push es
        push ds
        pop es
        mov si, fcb_n11
        mov di, w_name
        mov cx, 11
        rep movsb
        pop es
        clc
.r:
        ret
.bad:
        stc
        ret

; -> DI = SFT abierta por este FCB; CF si no está abierto. (Auditoría 05/12/2026,
; K9) el índice va en el FCB, que es del programa: solo vale una SFT abierta
; con un FCB y con el mismo nombre que el FCB (antes, con un índice rancio o
; inventado, 14h/15h/21h/22h/27h/28h leían o escribían en el archivo de otro
; handle u otro FCB, y 10h lo cerraba). No se mira el proceso: MS-DOS deja
; usar el FCB a un hijo (EXEC) o a un residente (lo vio DeepSeek). Pisa CX.
fcb_sft:
        mov es, [F_DS]
        mov bx, [fcb_off]
        cmp byte [es:bx+0x19], 'H'
        jne .bad
        movzx di, byte [es:bx+0x18]
        test di, di
        jz .bad
        dec di
        cmp di, NSFT
        jae .bad
        imul di, di, SFT_LEN
        SFT_GAP di
        add di, sft_table
        cmp byte [di+SFT_REF], 0
        je .bad
        test byte [di+SFT_FLAGS], 2     ; (K9) abierta con un FCB
        jz .bad
        cmp byte [di+SFT_TYPE], T_FILE  ; (un dispositivo -CON, AUX, NUL- no
        jne .ok                         ; guarda el nombre del FCB; tampoco hace falta)
        push si                         ; (K9) y con su nombre
        push di
        lea si, [di+SFT_NAME]
        lea di, [bx+1]
        mov cx, 11
        repe cmpsb                      ; DS:SI (SFT) con ES:DI (FCB)
        pop di
        pop si
        jne .bad
.ok:
        clc
        ret
.bad:
        stc
        ret

; rellenar el FCB abierto con la SFT DI
fcb_fill:
        mov es, [F_DS]
        mov bx, [fcb_off]
        call sft_index
        inc al
        mov [es:bx+0x18], al
        mov byte [es:bx+0x19], 'H'
        cmp byte [es:bx], 0
        jne .dk
        mov al, [op_drv]
        inc al
        mov [es:bx], al
.dk:
        mov word [es:bx+0x0C], 0
        mov word [es:bx+0x0E], 128
        mov eax, [di+SFT_SIZE]
        mov [es:bx+0x10], eax
        mov ax, [di+SFT_DATE]
        mov [es:bx+0x14], ax
        mov ax, [di+SFT_TIME]
        mov [es:bx+0x16], ax
        mov byte [es:bx+0x20], 0
        ret

; -> ECX = tamaño de registro (128 si es 0)
fcb_recsize:
        mov es, [F_DS]
        mov bx, [fcb_off]
        movzx ecx, word [es:bx+0x0E]
        test ecx, ecx
        jnz .r
        mov cx, 128
        mov [es:bx+0x0E], cx
.r:
        ret

; registro secuencial actual -> EAX
fcb_seqrec:
        mov es, [F_DS]
        mov bx, [fcb_off]
        movzx eax, word [es:bx+0x0C]
        shl eax, 7
        movzx edx, byte [es:bx+0x20]
        add eax, edx
        ret

; EAX = registro -> bloque y registro actual del FCB
fcb_setrec:
        mov es, [F_DS]
        mov bx, [fcb_off]
        push eax
        mov dl, al
        and dl, 0x7F
        mov [es:bx+0x20], dl
        shr eax, 7
        mov [es:bx+0x0C], ax
        pop eax
        ret

; registro aleatorio -> EAX (3 bytes si el registro es de 64 o más)
fcb_randrec:
        call fcb_recsize
        mov eax, [es:bx+0x21]
        cmp ecx, 64
        jb .r
        and eax, 0x00FFFFFF
.r:
        ret

; DI = SFT, EAX = registro, CX = número de registros -> leer en la DTA
; -> AL = 0 bien, 1 fin, 3 parcial; DX = registros leídos
fcb_read_recs:
        mov [fcb_n], cx
        push eax
        call fcb_recsize
        pop eax
        mov [fcb_rs], ecx
        mul ecx
        mov [di+SFT_POS], eax
        movzx eax, word [fcb_n]
        mul dword [fcb_rs]
        cmp eax, 0xFFFF
        jbe .c
        mov eax, 0xFFFF
.c:
        mov cx, ax
        mov [fcb_want], cx
        les bx, [dta_off]
        xor al, al
        call fcb_xfer
        mov [fcb_got], ax
        ; registros completos y relleno del último
        xor dx, dx
        div word [fcb_rs]
        test dx, dx
        jz .full
        ; rellenar con ceros hasta el final del registro
        push ax
        mov cx, [fcb_rs]
        sub cx, dx
        les di, [dta_off]
        add di, [fcb_got]
        xor al, al
        rep stosb
        pop ax
        inc ax
        mov dx, ax
        mov al, 3
        ret
.full:
        mov dx, ax
        mov al, 0
        cmp dx, [fcb_n]             ; menos de los pedidos: fin de fichero
        jae .r
        mov al, 1
.r:
        ret

; E/S de un FCB según lo que haya abierto: DI = SFT, ES:BX = búfer, CX =
; octetos, AL = 0 leer / 1 escribir -> AX = octetos. Un FCB abierto sobre
; CON, PRN, AUX o NUL va a su dispositivo (antes iba siempre al disco de la
; SFT: la unidad A:)
fcb_xfer:
        cmp byte [di+SFT_TYPE], T_FILE
        jne .nf
        test al, al
        jnz .fw
        jmp file_read
.fw:
        jmp file_write
.nf:
        ; un dispositivo (también CON y NUL: SFT_SIZE lleva su cabecera)
        push dx
        mov edx, [di+SFT_SIZE]
        mov [dc_hdr], edx
        mov dx, es
        shl al, 2
        add al, 4                   ; 4 leer, 8 escribir
        call dev_rw
        pop dx
        ret

; DI = SFT, EAX = registro, CX = registros -> escribir desde la DTA
; -> AL = 0 bien, 1 disco lleno; DX = registros escritos
fcb_write_recs:
        mov [fcb_n], cx
        push eax
        call fcb_recsize
        pop eax
        mov [fcb_rs], ecx
        mul ecx
        mov [di+SFT_POS], eax
        movzx eax, word [fcb_n]
        mul dword [fcb_rs]
        mov cx, ax
        les bx, [dta_off]
        push cx
        mov al, 1
        call fcb_xfer
        pop cx
        mov [fcb_got], ax
        cmp byte [di+SFT_TYPE], T_FILE
        jne .nosz                   ; (un dispositivo no tiene tamaño)
        ; tamaño en el FCB
        push es
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov edx, [di+SFT_SIZE]
        mov [es:bx+0x10], edx
        pop es
.nosz:
        mov ax, [fcb_got]
        xor dx, dx
        div word [fcb_rs]
        mov dx, ax
        mov al, 0
        cmp [fcb_got], cx
        jae .r
        mov al, 1
.r:
        ret

; -> BX = dónde está en secbuf (el sector de arranque de la unidad
; seleccionada) la marca 29h del registro ampliado: tras ella van el número
; de serie, la etiqueta y el nombre del sistema de ficheros
ebr_off:
        mov bx, secbuf+0x26
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jz .r
        mov bx, secbuf+0x42
.r:
        ret

; SI = etiqueta (11) -> copiarla en el sector de arranque si tiene BPB extendido
boot_label:
        pushad
        push es
        xor eax, eax
        call cache_read
        jc .r
        call ebr_off
        cmp byte [bx], 0x29
        jne .r
        push ds
        pop es
        lea di, [bx+5]
        mov cx, 11
        rep movsb
        call cache_write
.r:
        pop es
        popad
        ret
        section .low
noname11    db "NO NAME    "
        section .text

fn_0f:
        call fcb_setup
        call fcb_reuse
        call fcb_resolve
        jc .fail
        ; ¿dispositivo (CON, NUL...)?
        call check_device
        jnc .file
        push ax
        call sft_alloc
        pop dx
        jc .fail
        mov byte [di+SFT_REF], 1
        mov [di+SFT_TYPE], dl
        mov byte [di+SFT_MODE], 2
        mov eax, [cd_hdr]
        mov [di+SFT_SIZE], eax
        call fcb_mark
        call fcb_fill
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov dword [es:bx+0x10], 0
        mov byte [F_AL], 0
        ret
.file:
        mov dl, [fcb_attr]
        call find_wname_dl
        jc .fail
        test byte [fentry+11], 0x18
        jnz .fail
        call sft_alloc
        jc .fail
        call sft_fill_file
        mov byte [di+SFT_MODE], 2
        call fcb_mark
        call fcb_fill
        mov byte [F_AL], 0
        ret
.fail:
        mov byte [F_AL], 0xFF
        ret

; marcar la SFT DI como abierta con FCB por el proceso actual
fcb_mark:
        push ax
        or byte [di+SFT_FLAGS], 2
        mov ax, [cur_psp]
        mov [di+SFT_PSP], ax
        pop ax
        ret

; antes de abrir o crear con un FCB: si ese mismo FCB ya tenía una SFT
; abierta (mismo proceso y mismo nombre), se suelta. Los programas de FCB
; abren muchas veces sin cerrar y MS-DOS recicla esas entradas.
fcb_reuse:
        call fcb_sft                ; (de FCB y con el mismo nombre: lo mira fcb_sft)
        jc .r
        mov byte [es:bx+0x18], 0
        call sft_release
.r:
        ret

; al terminar un proceso: soltar las SFT que abrió con FCB y no cerró
; (no están en su tabla de handles; sin esto se quedan ocupadas para siempre)
fcb_term:
        pushad
        push es
        mov dx, [cur_psp]
        mov di, sft_table
        xor cl, cl
.l:
        cmp byte [di+SFT_REF], 0
        je .n
        test byte [di+SFT_FLAGS], 2
        jz .n
        cmp [di+SFT_PSP], dx
        jne .n
        mov byte [di+SFT_REF], 1
        call sft_release
.n:
        add di, SFT_LEN
        inc cl
        cmp cl, SFT_N1
        jne .nb
        add di, 6
.nb:
        cmp cl, NSFT
        jb .l
        pop es
        popad
        ret

fn_10:
        call fcb_setup
        call fcb_sft
        jc .r
        call sft_release
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov byte [es:bx+0x18], 0
.r:
        mov byte [F_AL], 0
        ret

fn_16:
        call fcb_setup
        test byte [fcb_attr], 0x08
        jnz .label
        call fcb_reuse
        call fcb_resolve
        jc .fail
        push ds
        pop es
        mov si, fcb_name
        mov cl, [fcb_attr]
        xor al, al
        call create_file
        jc .fail
        call fcb_mark
        cmp byte [di+SFT_TYPE], T_FILE
        jne .dev
        call fcb_fill
.dev:
        mov byte [F_AL], 0
        ret
.label:
        ; etiqueta de volumen: entrada con atributo 08h en la raíz
        call fcb_resolve
        jc .fail
        call iso_deny
        jc .fail
        ; solo puede haber una
        mov eax, [w_dir]
        xor cx, cx
        mov si, all11
        mov dl, 0x08
        call find_entry
        jnc .fail
        mov eax, [w_dir]
        call dir_free_slot
        jc .fail
        mov si, w_name
        mov bl, 0x08
        xor edx, edx
        call dir_make
        mov si, w_name
        call boot_label
        mov byte [F_AL], 0
        ret
.fail:
        mov byte [F_AL], 0xFF
        ret

; 13h: borrar (admite comodines y etiquetas con FCB extendido)
fn_13:
        call fcb_setup
        call fcb_resolve
        jc .fail
        call iso_deny
        jc .fail
        mov word [fcb_cnt], 0
        xor cx, cx
.l:
        mov eax, [w_dir]
        mov si, w_name
        mov dl, [fcb_attr]
        call find_entry
        jc .end
        test byte [fentry+11], 0x10
        jnz .n
        test byte [fentry+11], 0x08
        jnz .del
        test byte [fentry+11], 0x01
        jnz .n
        call file_is_open
        jc .n
.del:
        ; (auditoría 02/12/2026) la entrada antes que la cadena, como en 41h
        mov eax, [w_dir]
        call dir_get
        jc .end
        mov bl, [si+11]             ; (cache_write no conserva los indicadores)
        mov byte [si], 0xE5
        call cache_write
        test bl, 0x08
        jz .free
        mov si, noname11            ; (SI se vuelve a poner en .l)
        call boot_label
        jmp .nolab
.free:
        call fent_clus
        call fat_free_chain
.nolab:
        inc word [fcb_cnt]
.n:
        inc cx
        jmp .l
.end:
        cmp word [fcb_cnt], 0
        je .fail
        mov byte [F_AL], 0
        ret
.fail:
        mov byte [F_AL], 0xFF
        ret

; 17h: renombrar; nombre nuevo en FCB+11h ('?' conserva el carácter)
fn_17:
        call fcb_setup
        mov es, [F_DS]
        mov si, [fcb_off]
        add si, 0x11
        push ds
        push es
        pop ds
        mov di, fcb_new11
        push es
        mov ax, KSEG
        mov es, ax
        mov cx, 11
        rep movsb
        pop es
        pop ds
        call fcb_resolve
        jc .fail
        call iso_deny
        jc .fail
        mov word [fcb_cnt], 0
        xor cx, cx
.l:
        mov eax, [w_dir]
        mov si, w_name
        mov dl, [fcb_attr]
        call find_entry
        jc .end
        ; nombre resultante
        push cx
        mov si, fcb_new11
        mov di, fcb_res11
        mov bx, fentry
        mov cx, 11
.m:
        mov al, [si]
        cmp al, '?'
        jne .k
        mov al, [bx]
.k:
        mov [di], al
        inc si
        inc di
        inc bx
        loop .m
        ; ¿ya existe?
        mov eax, [w_dir]
        xor cx, cx
        mov si, fcb_res11
        mov dl, 0x16
        call find_entry
        pop cx
        jnc .fail
        mov eax, [w_dir]
        call dir_get
        jc .fail
        push es
        push ds
        pop es
        mov di, si
        mov si, fcb_res11
        push cx
        mov cx, 11
        rep movsb
        pop cx
        pop es
        call cache_write
        inc word [fcb_cnt]
        inc cx
        jmp .l
.end:
        cmp word [fcb_cnt], 0
        je .fail
        mov byte [F_AL], 0
        ret
.fail:
        mov byte [F_AL], 0xFF
        ret

; 11h / 12h: buscar con FCB; el resultado (FCB sin abrir) va a la DTA
fn_11:
        call fcb_setup
        call fcb_resolve
        jc .fail
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov eax, [w_dir]
        mov [es:bx+0x0C], ax
        shr eax, 16
        mov [es:bx+0x1A], ax        ; (parte alta del clúster: FAT32)
        mov word [es:bx+0x0E], 0
        mov al, [op_drv]
        mov [es:bx+0x18], al
        mov byte [es:bx+0x19], 'S'
        jmp fcb_find_step
.fail:
        mov byte [F_AL], 0xFF
        ret
fn_12:
        call fcb_setup
        mov es, [F_DS]
        mov bx, [fcb_off]
        cmp byte [es:bx+0x19], 'S'
        jne fn_11.fail
        mov al, [es:bx+0x18]
        mov [op_drv], al
        call select_drive
        jc fn_11.fail
        ; nombre buscado desde el FCB
        push ds
        push es
        pop ds
        lea si, [bx+1]
        mov di, w_name
        push es
        mov ax, KSEG
        mov es, ax
        mov cx, 11
        rep movsb
        pop es
        pop ds
        mov ax, [es:bx+0x1A]
        shl eax, 16
        mov ax, [es:bx+0x0C]
        mov [w_dir], eax
fcb_find_step:
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov cx, [es:bx+0x0E]
        mov eax, [w_dir]
        mov si, w_name
        mov dl, [fcb_attr]
        call find_entry
        jc fn_11.fail
        inc cx
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov [es:bx+0x0E], cx
        ; DTA: [FF 0 0 0 0 0 atrib] unidad + entrada de directorio
        les di, [dta_off]
        cmp byte [fcb_ext], 0
        je .noext
        mov byte [es:di], 0xFF
        mov dword [es:di+1], 0
        mov byte [es:di+5], 0
        mov al, [fcb_attr]
        mov [es:di+6], al
        add di, 7
.noext:
        mov al, [op_drv]
        inc al
        stosb
        mov si, fentry
        mov cx, 16
        rep movsw
        mov byte [F_AL], 0
        ret

fn_14:
        call fcb_setup
        call fcb_sft
        jc .eof
        call fcb_seqrec
        mov cx, 1
        call fcb_read_recs
        mov [F_AL], al
        cmp al, 1
        je .r
        call fcb_seqrec
        inc eax
        call fcb_setrec
.r:
        ret
.eof:
        mov byte [F_AL], 1
        ret

fn_15:
        call fcb_setup
        call fcb_sft
        jc .full
        call fcb_seqrec
        mov cx, 1
        call fcb_write_recs
        mov [F_AL], al
        test al, al
        jnz .r
        call fcb_seqrec
        inc eax
        call fcb_setrec
.r:
        ret
.full:
        mov byte [F_AL], 1
        ret

fn_21:
        call fcb_setup
        call fcb_sft
        jc fn_14.eof
        call fcb_randrec
        push eax
        call fcb_setrec
        pop eax
        mov cx, 1
        call fcb_read_recs
        mov [F_AL], al
        ret

fn_22:
        call fcb_setup
        call fcb_sft
        jc fn_15.full
        call fcb_randrec
        push eax
        call fcb_setrec
        pop eax
        mov cx, 1
        call fcb_write_recs
        mov [F_AL], al
        ret

fn_27:
        call fcb_setup
        call fcb_sft
        jc fn_14.eof
        call fcb_randrec
        mov cx, [F_CX]
        push eax
        call fcb_read_recs
        mov [F_AL], al
        mov [F_CX], dx
        pop eax
        movzx edx, dx
        add eax, edx
        call fcb_store_rand
        ret

fn_28:
        call fcb_setup
        call fcb_sft
        jc fn_15.full
        call fcb_randrec
        mov cx, [F_CX]
        test cx, cx
        jnz .w
        ; CX = 0: fijar el tamaño en el registro aleatorio
        push eax
        call fcb_recsize
        pop eax
        mul ecx
        mov [di+SFT_POS], eax
        call file_truncate
        mov es, [F_DS]
        mov bx, [fcb_off]
        mov eax, [di+SFT_SIZE]
        mov [es:bx+0x10], eax
        mov byte [F_AL], 0
        ret
.w:
        push eax
        call fcb_write_recs
        mov [F_AL], al
        mov [F_CX], dx
        pop eax
        movzx edx, dx
        add eax, edx
        call fcb_store_rand
        ret

; EAX -> registro aleatorio del FCB (y bloque/registro actual)
fcb_store_rand:
        push eax
        call fcb_recsize
        pop eax
        cmp ecx, 64
        jb .four
        mov [es:bx+0x21], ax
        shr eax, 16
        mov [es:bx+0x23], al
        shl eax, 16
        mov ax, [es:bx+0x21]
        jmp fcb_setrec
.four:
        mov [es:bx+0x21], eax
        jmp fcb_setrec

fn_23:
        call fcb_setup
        call fcb_resolve
        jc .fail
        mov dl, [fcb_attr]
        call find_wname_dl
        jc .fail
        call fcb_recsize
        mov eax, [fentry+28]
        add eax, ecx
        dec eax
        xor edx, edx
        div ecx
        mov [es:bx+0x21], eax
        mov byte [F_AL], 0
        ret
.fail:
        mov byte [F_AL], 0xFF
        ret

fn_24:
        call fcb_setup
        call fcb_seqrec
        call fcb_store_rand
        ret

; =============================================================================
;  Otras interrupciones
; =============================================================================
; INT 00h: error de división. Como MS-DOS, se avisa y se termina el programa
; (con el manejador de la BIOS, un IRET, la división se repetía sin fin y el
; equipo se quedaba colgado).
int00:
        sti
        cld
        mov ax, KSEG
        mov ds, ax
        mov si, msg_div0
        call kputs
        mov byte [indos], 0
        mov ax, 0x4CFF
        jmp int21
        section .low
int20:
        mov ax, 0x4C00
        jmp l_int21
int27:
        add dx, 15
        rcr dx, 1                   ; (con el acarreo: DX puede pasar de FFF0h)
        shr dx, 3
        mov ax, 0x3100
        jmp l_int21
int22:
        jmp int_iret
int23:
        mov byte [cs:term_type], 1
        mov ax, 0x4C03
        jmp l_int21
int24:
        mov al, 3
        iret
        section .text
; INT 25h / INT 26h: leer / escribir sectores absolutos de una unidad.
; AL = unidad, CX = sectores, DX = primer sector, DS:BX = búfer;
; CX = FFFFh: DS:BX -> paquete {dd sector, dw cuenta, dd búfer}.
; Vuelven con RETF dejando los indicadores en la pila (como en DOS).
int25:
        push ax
        mov al, 2
        jmp abs_io
int26:
        push ax
        mov al, 3
; Como INT 21h, trabajan en la pila de disco del núcleo (si no se llaman
; desde dentro del DOS) y cuentan en InDOS.
%macro ABS_LEAVE 0
        cli
        dec byte [indos]
        pop ax                      ; ¿se tomó la pila de disco?
        test ax, ax
        jz %%n
        mov byte [k_busy+KS_DISK], 0
        mov ss, [abs_usp+2]
        mov sp, [abs_usp]
%%n:
        sti
%endmacro
abs_io:
        cld
        pushad
        push ds
        push es
        mov bp, sp
        push ds
        pop es                      ; ES:BX = búfer o paquete del llamante
        mov si, KSEG
        mov ds, si
        mov [abs_cmd], al
        mov al, [bp+36]             ; unidad
        xor di, di
        cli
        cmp byte [indos], 0
        jne .ns
        mov [abs_usp], sp
        mov [abs_usp+2], ss
        mov ss, si
        mov sp, k_top_disk
        mov byte [k_busy+KS_DISK], 1
        inc di
.ns:
        push di
        inc byte [indos]
        sti
        mov byte [crit_off], 1
        push es
        push bx
        push cx
        push dx
        call select_raw
        pop dx
        pop cx
        pop bx
        pop es
        jc .bdrv
        ; como MS-DOS 7.1: en una unidad FAT32 estas dos no valen (los
        ; programas de disco que no la conocen la estropearían); para eso
        ; está INT 21h AX=7305h
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jnz .b32
        call es_reserva             ; [LETRAS] ni la C: reservada (es todo
        je .b32                     ; el disco: se prepara con PARTIR)
        ; una unidad sin montar todavía (nadie la ha usado) no tiene aún
        ; DF_FAT32: se monta antes (si no tiene sistema de ficheros, sigue
        ; valiendo; los disquetes no son FAT32)
        test byte [cur_drv+D_FLAGS], DF_MOUNTED
        jnz .mnt
        cmp byte [sel_drv], 2
        jb .mnt
        pushad
        push es
        call mount
        pop es
        popad
        test byte [cur_drv+D_FLAGS], DF_FAT32
        jnz .b32
.mnt:
        call fat_flush              ; (auditoría 05/12/2026, K6) la FAT a medias, al
                                    ; disco ANTES (antes se ponía fat_dirty = 0
                                    ; después, y se perdía, fuera de la unidad que fuera)
        cmp cx, 0xFFFF
        jne .short
        mov eax, [es:bx]
        mov cx, [es:bx+4]
        les bx, [es:bx+6]
        jmp .go
.short:
        movzx eax, dx
.go:
        jcxz .ok
.l:
        cmp eax, [cur_drv+D_SIZE]
        jae .bsec
        cmp byte [abs_cmd], 2
        jne .w
        call read_sector
        jmp .chk
.w:
        call write_sector
.chk:
        jc .bsec
        inc eax
        mov dx, es
        add dx, 0x20
        mov es, dx
        loop .l
.ok:
        mov byte [crit_off], 0
        cmp byte [abs_cmd], 3
        jne .ok2
        call olvida_unidad
.ok2:
        ABS_LEAVE
        pop es
        pop ds
        popad
        pop ax
        xor ax, ax
        clc
        retf
.bdrv:
        mov word [abs_err], 0x0201
        jmp .fail
.b32:
        mov word [abs_err], 0x0207  ; soporte desconocido
        jmp .fail
.bsec:
        mov word [abs_err], 0x0408
        cmp byte [abs_cmd], 3
        jne .fail
        ; escritura a medias: lo que hubiera en las cachés ya no vale
        call olvida_unidad
.fail:
        mov byte [crit_off], 0
        ABS_LEAVE
        mov ax, [abs_err]           ; AX de vuelta, en el hueco del AX guardado
        mov bp, sp
        mov [bp+36], ax
        pop es
        pop ds
        popad
        pop ax
        stc
        retf
int29:
        push ds
        push ax
        mov ax, KSEG
        mov ds, ax
        pop ax
        call con_out
        pop ds
        iret
; [REINICIO-SILENCIO] Ctrl+Alt+Supr (l_int15): el sonido, callado antes de que
; la BIOS reinicie (lib/silencio.inc)
silencio_lejos:
        call silencio
        retf
%include "silencio.inc"

        section .low
int2f:
%ifdef TRACE
        ; traza: {AX} de cada llamada al multiplex
        push ds
        push ax
        push ax
        mov ax, KSEG
        mov ds, ax
        mov al, '{'
        call ser_putc
        pop ax
        push ax
        mov al, ah
        call trace_hex
        pop ax
        call trace_hex
        cmp ah, 0x16                    ; avisos de Windows: tambien BX
        jne .tnb
        mov al, ':'
        call ser_putc
        mov al, bh
        call trace_hex
        mov al, bl
        call trace_hex
.tnb:
        mov al, '}'
        call ser_putc
        pop ax
        pop ds
%endif
        cmp ax, 0x1302
        je i2f_1302
        cmp ax, 0x4A01
        je i2f_hmaq
        cmp ax, 0x4A02
        je i2f_hmaa
        cmp ax, 0x1000              ; ¿SHARE instalado? -> sí (lo hace el núcleo)
        jne .nsh
        mov al, 0xFF
        iret
.nsh:
        cmp ah, 0x16
        je i2f_16
int_iret:
        iret

; INT 2Fh AH=16h: avisos de Windows en modo 386 mejorado. Con un DOS 5 o
; posterior, el dispositivo DOSMGR de WIN386 exige que el DOS conteste:
;   1605h  inicio: encadenar en ES:BX la estructura con los datos de instancia
;   1606h  fin
;   1607h  BX=0015h (DOSMGR), CX = subfuncion:
;          0 consulta -> CX=1, DX=segmento del DOS, ES:BX -> tabla de variables
;          1 parches pedidos en DX -> BX = los que el DOS da por hechos
;          3 tamano de la CDS (DX=1) -> CX
;          5 tamano del controlador de dispositivo ES:DI -> BX:CX
;          con AX=B97Ch y DX=A2ABh como firma de respuesta (salvo en la 0)
;          La 2 (quitar parches) y la 4 (datos que el DOS ya instancia) se
;          dejan sin contestar, igual que hace MS-DOS 6.22: asi DOSMGR
;          instancia el mismo la CDS, la SDA (INT 21h 5D06h), el enlace del
;          ultimo bloque de la SFT y la lista de dispositivos.
; Si no hay respuesta, DOSMGR solo acepta DOS 3.x y 4.x: "No se ha aceptado
; esta version de MS-DOS".
i2f_16:
        cmp al, 0x05
        je .init
        cmp al, 0x06
        je .exit
        cmp al, 0x07
        jne int_iret
        cmp bx, 0x0015
        jne int_iret
        cmp cx, 5
        je .q5
        ja int_iret
        push si
        mov si, cx
        shl si, 1
        jmp [cs:si+.tab]
.tab:   dw .q0, .q1, .no, .q3, .no
.q0:
        pop si
        mov cx, 1
        mov dx, cs
        push cs
        pop es
        mov bx, win_vars
        iret
.q1:
        ; el DOS no tiene el codigo que DOSMGR busca para parchear: se dan
        ; por hechos todos menos el de las secciones criticas (bit 0), que
        ; DOSMGR aplica con la lista (vacia) de win_vars
        mov bx, dx
        and bx, 0x001E
        jmp short .ok
.q3:
        cmp dx, 1
        jne .no
        mov cx, CDS_LEN
        jmp short .ok
.ok:
        mov ax, 0xB97C
        mov dx, 0xA2AB
.no:
        pop si
        iret
.q5:
        ; tamano del controlador de dispositivo de cabecera ES:DI -> BX:CX.
        ; DOSMGR instancia CON entero; de los dispositivos del nucleo solo se
        ; da la cabecera (su estado va en win_inst). De los demas no se sabe:
        ; sin respuesta, DOSMGR lo calcula por su cuenta.
        push ax
        mov ax, es
        cmp ax, KSEG
        pop ax
        jne int_iret
        xor bx, bx
        mov cx, 18
        mov ax, 0xB97C
        mov dx, 0xA2AB
        iret
.init:
        test dl, 1                      ; DOSX (modo estandar): nada que hacer
        jnz int_iret
        mov byte [cs:win_active], 1
        mov [cs:win_info+2], bx         ; encadenar con los anteriores
        mov [cs:win_info+4], es
        push cs
        pop es
        mov bx, win_info
        iret
.exit:
        test dl, 1
        jnz int_iret
        mov byte [cs:win_active], 0
        iret

; INT 2Fh AX=4A01h: HMA libre (BX = octetos, ES:DI -> el primero) y
; AX=4A02h: reservar BX octetos de la HMA (ES:DI -> la zona, BX redondeado a
; 16). Como en MS-DOS 5+: lo que el DOS no ocupa de la HMA es para otros
; (búferes, controladores). Sin DOS en la HMA: BX = 0 y ES:DI = FFFF:FFFF.
i2f_hmaq:
        mov di, [cs:hma_free]
        xor bx, bx
        test di, di
        jz i2f_hmano
        sub bx, di                  ; hasta FFFF:FFFF
i2f_hmaes:
        push ax
        mov ax, 0xFFFF
        mov es, ax
        pop ax
        iret
i2f_hmano:
        xor bx, bx
        mov di, 0xFFFF
        jmp i2f_hmaes
i2f_hmaa:
        mov di, [cs:hma_free]
        test di, di
        jz i2f_hmano
        add bx, 15
        jc i2f_hmano
        and bx, 0xFFF0
        push ax
        mov ax, di
        neg ax                      ; AX = octetos libres
        cmp bx, ax
        pop ax
        ja i2f_hmano
        add [cs:hma_free], bx       ; (si se acaba, queda 0: no hay más)
        jmp i2f_hmaes

; INT 2Fh AX=1302h (DOS 3.2+): cambiar el manejador de disco de DOS.
; DS:DX = nuevo, ES:BX = el de apagado -> DS:DX y ES:BX = los anteriores
; (Windows en modo mejorado lo usa para llamar al INT 13h original)
i2f_1302:
        push ax
        mov ax, ds
        xchg ax, [cs:i13_cur+2]
        mov ds, ax
        xchg dx, [cs:i13_cur]
        mov ax, es
        xchg ax, [cs:i13_halt+2]
        mov es, ax
        xchg bx, [cs:i13_halt]
        pop ax
        iret
        section .text

        section .low
; =============================================================================
;  Trozos de entrada (siempre en KSEG): por aquí entra todo lo que llama al
;  código del núcleo desde fuera, y por aquí sale el código a llamar a otros
; =============================================================================
; con el DOS en la HMA: ¿sigue abierta A20? Si no, abrirla (XMS 05h).
; No cambia registros (sí los indicadores).
a20_gate:
        cmp byte [cs:dos_high], 0
        je .r
        push ds
        push word 0xFFFF
        pop ds
        cmp dword [0x0010], HMA_SIG
        pop ds
        je .r
        push ax
        push bx
        mov ah, 0x05
        call far [cs:xms_entry]
        pop bx
        ; ¿y ahora? Si el gestor no ha podido, el puerto 92h («A20 rápida»)
        push ds
        push word 0xFFFF
        pop ds
        cmp dword [0x0010], HMA_SIG
        pop ds
        je .x
        in al, 0x92
        test al, 2
        jnz .x
        or al, 2
        and al, 0xFE
        out 0x92, al
.x:
        pop ax
.r:
        ret

; entrada al código: %1 = etiqueta de aquí, %2 = destino en el código
%macro LSTUB 2
%1:
        call a20_gate
        push word [cs:code_seg]
        push word %2
        retf
%endmacro
        LSTUB l_int00, int00
        LSTUB l_int21, int21
        LSTUB l_int25, int25
        LSTUB l_int26, int26
        LSTUB l_int29, int29
        LSTUB l_dev_con, dev_intr_con

; [REINICIO-SILENCIO] INT 15h AH=4Fh: la BIOS lo llama desde INT 09h con cada
; código de tecla, antes de mirar si es Ctrl+Alt+Supr. Con Supr (53h, también
; la gris, E0 53) y Ctrl y Alt pulsadas, la BIOS va a reiniciar en caliente:
; antes se calla el sonido (el altavoz del PC, HSPSND y la tarjeta), que si no
; sigue sonando mientras arranca la BIOS. La tecla sigue su camino.
l_int15:
        pushf                       ; (el acarreo de 4Fh es la respuesta: «CF=1,
        cmp ah, 0x4F                ; atiéndela»; los cmp lo cambiaban y la BIOS
        jne .sigue                  ; tiraba las teclas desde la 54h: E0, soltar)
        cmp al, 0x53
        jne .sigue
        push ds
        push ax
        xor ax, ax
        mov ds, ax
        mov al, [0x417]
        and al, 0x0C                ; Ctrl y Alt
        cmp al, 0x0C
        pop ax
        pop ds
        jne .sigue
        call a20_gate
        push cs
        push word .sigue
        push word [cs:code_seg]
        push word silencio_lejos
        retf
.sigue:
        popf
        jmp far [cs:old15]

; salidas: el código llama aquí (CALL/JMP lejano a KSEG) y a la vuelta se
; comprueba A20 antes de volver a él
; Como MS-DOS, la estrategia y la interrupción se llaman con ES:BX en la
; petición y DS:SI en la cabecera del driver: hay drivers que leen sus datos
; con DS sin cargarlo (PROTMAN.DOS de NDIS 2) y los comprimidos con UPX (SRDISK
; de FreeDOS) copian en DS al descomprimirse. dev_call repone DS al volver.
l_devcall:
        lds si, [cs:dc_hdr]
        call far [cs:dc_far]
        mov ax, KSEG
        mov es, ax
        mov bx, dreq
        lds si, [cs:dc_hdr]
        call far [cs:dc_far2]
        call a20_gate
        retf
l_int13:
        int 0x13
        pushf
        call a20_gate
        popf
        retf
l_int28:
        int 0x28
        call a20_gate
        retf
; INT 24h, sobre la pila del programa (crit_ask); vuelve a crit_ask.i24b
l_i24_user:
        int 0x24
        cli
        mov ss, [cs:crit_ksp+2]
        mov sp, [cs:crit_ksp]
        sti
        jmp short l_i24_back
l_i24_same:
        int 0x24
l_i24_back:
        call a20_gate
        push word [cs:code_seg]
        push word crit_ask.i24b
        retf

low_code_end:
code_seg    dw KSEG                 ; segmento en el que corre el código
xms_entry   dd 0                    ; gestor XMS (con el DOS en la HMA)
hma_free    dw 0                    ; HMA: primer octeto libre (FFFF:hma_free)
tmp_paras   dw 0                    ; párrafos del código y sus datos
dos_want    db 0                    ; CONFIG.SYS pide DOS=HIGH
dos_tmp     db 0                    ; el código espera arriba a que haya HMA
dos_high    db 0                    ; el código está en la HMA
hma_busy    db 0
msg_nohma_x db "No hay gestor de memoria extendida (XMS): ", 0
msg_nohma_b db "La memoria alta (HMA) no está disponible: ", 0
msg_nohma   db "Hispa-DOS se carga en la memoria convencional.", 13, 10, 0

; =============================================================================
;  Datos
; =============================================================================
MAXFN   equ 0x73
; pilas del núcleo (índices KS_*): fondo y tope
k_base      dw k_stk_disk, k_stk_io, k_stk_aux
k_tops      dw k_top_disk, k_top_io, k_top_aux
; (fntable, la tabla de funciones de INT 21h, va con el código: CS:)

; tablas de país (página de códigos 437) para INT 21h AH=65h
upper_tbl   dw 128
            db 0x80, 0x9A, 0x90, 0x41, 0x8E, 0x41, 0x8F, 0x80, 0x45, 0x45, 0x45, 0x49, 0x49, 0x49, 0x8E, 0x8F
            db 0x90, 0x92, 0x92, 0x4F, 0x99, 0x4F, 0x55, 0x55, 0x59, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F
            db 0x41, 0x49, 0x4F, 0x55, 0xA5, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF
            db 0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF
            db 0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF
            db 0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF
            db 0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF
            db 0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF
coll_tbl    dw 256
            db 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F
            db 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F
            db 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F
            db 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F
            db 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F
            db 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F
            db 0x60, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F
            db 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F
            db 0x43, 0x55, 0x45, 0x41, 0x41, 0x41, 0x41, 0x43, 0x45, 0x45, 0x45, 0x49, 0x49, 0x49, 0x41, 0x41
            db 0x45, 0x91, 0x92, 0x4F, 0x4F, 0x4F, 0x55, 0x55, 0x59, 0x4F, 0x55, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F
            db 0x41, 0x49, 0x4F, 0x55, 0x4E, 0x4E, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF
            db 0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF
            db 0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF
            db 0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF
            db 0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF
            db 0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF
fnterm_tbl  dw 22
            db 1, 0x00, 0xFF, 0x00, 0x00, 0x20, 0x02, 14
            db '.', '"', '/', 0x5C, '[', ']', ':', '|', '<', '>', '+', '=', ';', ','
dbcs_tbl    dw 0
all11       db "???????????"
shell_path  db "A:\COMMAND.COM", 0
            times 64 db 0
shell_tail  db 3, " /P", 13
            times 130 db 0      ; sitio para SHELL= y /D
; ---- textos del arranque (F5/F8 y el menú): solo se usan antes de repartir
;      la memoria, con el código todavía en KSEG (CS = DS), así que van con
;      el código y no ocupan sitio en la zona baja ----
        section .text
text_code_end:                      ; (de aquí en adelante, nada se ejecuta)
fntable:
        dw fn_00, fn_01, fn_02, fn_unsup, fn_unsup, fn_unsup, fn_06, fn_07  ; 00
        dw fn_08, fn_09, fn_0a, fn_0b, fn_0c, fn_0d, fn_0e, fn_0f       ; 08
        dw fn_10, fn_11, fn_12, fn_13, fn_14, fn_15, fn_16, fn_17 ; 10
        dw fn_unsup, fn_19, fn_1a, fn_unsup, fn_unsup, fn_unsup, fn_unsup, fn_1f ; 18
        dw fn_unsup, fn_21, fn_22, fn_23, fn_24, fn_25, fn_26, fn_27 ; 20
        dw fn_28, fn_29, fn_2a, fn_2b, fn_2c, fn_2d, fn_nop, fn_2f ; 28
        dw fn_30, fn_31, fn_32, fn_33, fn_34, fn_35, fn_36, fn_37     ; 30
        dw fn_38, fn_39, fn_3a, fn_3b, fn_3c, fn_3d, fn_3e, fn_3f ; 38
        dw fn_40, fn_41, fn_42, fn_43, fn_44, fn_45, fn_46, fn_47       ; 40
        dw fn_48, fn_49, fn_4a, fn_4b, fn_4c, fn_4d, fn_4e, fn_4f           ; 48
        dw fn_50, fn_51, fn_52, fn_unsup, fn_54, fn_55, fn_56, fn_57 ; 50
        dw fn_58, fn_59, fn_5a, fn_5b, fn_5c, fn_5d, fn_unsup, fn_unsup ; 58
        dw fn_60, fn_unsup, fn_62, fn_unsup, fn_unsup, fn_65, fn_66, fn_67 ; 60
        dw fn_68, fn_unsup, fn_68, fn_unsup, fn_6c, fn_unsup, fn_unsup, fn_unsup ; 68
        dw fn_unsup, fn_unsup, fn_unsup, fn_73                          ; 70

msg_bootkeys db "Iniciando Hispa-DOS...  F5 = arranque limpio  ", 0xFA, "  F8 = men", 0xA3, " de arranque", 13, 10, 0
msg_clean   db "Arranque limpio: sin CONFIG.SYS ni AUTOEXEC.BAT.", 13, 10, 0
bm_t1       db 0xDD, " Hispa-DOS ", 0xDE, "  Men", 0xA3, " de arranque", 0
bm_hcfg     db "CONFIG.SYS", 0
bm_hauto    db "AUTOEXEC.BAT", 0
bm_tauto    db "Ejecutar AUTOEXEC.BAT", 0
bm_hmem     db "Memoria", 0
bm_conv     db "Convencional", 0
bm_ext      db "Extendida", 0
bm_upp      db "Superior", 0
bm_kbs      db " KB", 0
bm_hdesc    db "L", 0xA1, "nea elegida", 0
bm_s1       db "Se cargar", 0xA0, "n ", 0
bm_s2       db " de ", 0
bm_s3       db " elementos.", 0
bm_keys     db 0x18, 0x19, " Elegir   Espacio Marcar   Intro Arrancar   F5 Limpio   Esc Todo normal", 0
            db "            "
bm_num_e    db 0
d_tab       dw dk_device, 6, d_device
            dw dk_devhigh, 8, d_device
            dw dk_files, 5, d_files
            dw dk_buffers, 7, d_buffers
            dw dk_lastdrv, 8, d_lastdrv
            dw dk_numlock, 7, d_numlock
            dw dk_shell, 5, d_shell
            dw dk_set, 3, d_set
            dw dk_install, 7, d_install
            dw dk_switches, 8, d_switches
            dw dk_dos, 3, d_dos
            dw 0
dk_device   db "DEVICE"
dk_devhigh  db "DEVICEHI"
dk_files    db "FILES"
dk_buffers  db "BUFFERS"
dk_lastdrv  db "LASTDRIV"
dk_numlock  db "NUMLOCK"
dk_shell    db "SHELL"
dk_set      db "SET"
dk_install  db "INSTALL"
dk_switches db "SWITCHES"
dk_dos      db "DOS"
d_device    db "Controlador de|dispositivo.", 0
d_xms       db "Memoria extendida|(XMS 3.0): la usan|Windows y muchos|programas.", 0
d_cd        db "Lectores de CD y DVD|(IDE y SATA).", 0
d_usb       db "USB propio: memorias,|teclado y rat", 0xA2, "n USB.", 0
d_ram       db "Disco en memoria RAM.", 0
d_files     db "Ficheros abiertos a|la vez.", 0
d_buffers   db "B", 0xA3, "feres de disco.", 0
d_lastdrv   db 0xA3, "ltima letra de|unidad.", 0
d_numlock   db "Bloq Num al arrancar.", 0
d_shell     db "Int", 0x82, "rprete de", 0xA2, "rdenes.", 0
d_set       db "Variable de entorno.", 0
d_install   db "Programa residente.", 0
d_switches  db "Opciones de arranque.", 0
d_dos       db "El n", 0xA3, "cleo, en la|memoria alta (HMA):|m", 0xA0, "s memoria|convencional libre.", 0
d_other     db "Ajuste del sistema.", 0
d_auto      db "Ordenes de inicio:|teclado, rat", 0xA2, "n,|sonido, ruta...||Espacio: s", 0xA1, ", no o|[?] paso a paso:|pregunta cada l", 0xA1, "nea|[S/N] (Esc: el resto)", 0
        section .low

            times 124 db 0
shell_fcb   times 16 db 0
shell_pb    dw 0
            dw shell_tail, KSEG
            dw shell_fcb, KSEG
            dw shell_fcb, KSEG

msg_cpu386  db 13, 10, "Hispa-DOS necesita un procesador 386 o superior.", 13, 10
            db "Este equipo tiene un 8086, 186 o 286.", 13, 10, 0
msg_banner  db 13, 10, "Hispa-DOS ", VER_STR, " - núcleo compatible con MS-DOS 6.22", 13, 10
            db "(C) 2026 Carlos Sanz y colaboradores de Hispa-DOS - GPL-2.0 o posterior", 13, 10, 13, 10, 0
msg_fatbad  db "No se puede leer el sistema de archivos de la unidad de arranque", 13, 10, 0
msg_noshell db 13, 10, "No se puede cargar el intérprete de órdenes: sistema detenido", 13, 10, 0
msg_reshell db 13, 10, "Reiniciando el intérprete de órdenes...", 13, 10, 0
msg_div0    db 13, 10, "Error de división (desbordamiento): programa terminado", 13, 10, 0
msg_rootterm db 13, 10, "El proceso raíz ha terminado: sistema detenido", 13, 10, 0

; lista de listas (INT 21h AH=52h); la palabra anterior es el primer MCB
            dw 0
lol:        dd 0                    ; +00 DPB
            dw sft_hdr, KSEG        ; +04 SFT
            dw dev_clock, KSEG      ; +08 CLOCK$
            dw dev_con, KSEG        ; +0C CON
            dw 512                  ; +10 sector máximo
            dd 0                    ; +12 búferes
            dw cds_tab, KSEG        ; +16 CDS
            dw sft_fcb, KSEG        ; +1A SFT de los FCB
            dw 0                    ; +1E
            db 0                    ; +20 unidades de bloque
            db 26                   ; +21 LASTDRIVE (entradas de la CDS)
dev_nul:    dw dev_con, KSEG        ; +22 cabecera del dispositivo NUL
            dw 0x8004
            dw dev_strat, dev_intr_null
            db "NUL     "
            times 0x40 db 0
lol_end:
dev_con:    dw dev_aux, KSEG
            dw 0x8013
            dw dev_strat, l_dev_con
            db "CON     "
dev_aux:    dw dev_prn, KSEG
            dw 0x8000
            dw dev_strat, dev_intr_null
            db "AUX     "
dev_prn:    dw dev_clock, KSEG
            dw 0xA0C0
            dw dev_strat, dev_intr_null
            db "PRN     "
dev_clock:  dw dev_com1, KSEG
            dw 0x8008
            dw dev_strat, dev_intr_null
            db "CLOCK$  "
dev_com1:   dw dev_lpt1, KSEG
            dw 0x8000
            dw dev_strat, dev_intr_null
            db "COM1    "
dev_disk:   dw 0xFFFF, 0xFFFF
            dw 0x0802
            dw dev_strat, dev_intr_null
            db 26, "HSPDSK"
            db 0
dev_lpt1:   dw 0xFFFF, 0xFFFF
            dw 0xA0C0
            dw dev_strat, dev_intr_null
            db "LPT1    "

cfg_path    db "A:\CONFIG.SYS", 0
s_comspec   db "COMSPEC=", 0
s_path      db "PATH=", 0
s_prompt    db "PROMPT=", 0
s_arranque  db "ARRANQUE=", 0
msg_letocu  db "LETRAS: la "
msg_letocu_a db "D: est", 0xA0, " ocupada; el CD/DVD ser", 0xA0, " la "
msg_letocu_b db "E:", 13, 10, 0
s_pg        db "$P$G", 0
msg_cfgunk  db "Orden no reconocida en CONFIG.SYS", 13, 10, 0
msg_cfgline db "Error en CONFIG.SYS, línea ", 0
msg_missing db "Falta o no es válido ", 0
msg_drverr  db "Error al iniciar el controlador de dispositivo ", 0
msg_crlf    db 13, 10, 0
inst_pb     dw 0
            dw itail, KSEG
            dw shell_fcb, KSEG
            dw shell_fcb, KSEG

; Swappable Data Area (SDA): estado del núcleo en los desplazamientos de
; MS-DOS 4+; 5D06h/5D0Bh la entregan a quien la necesite (DEBUG, Windows)
sda:
            db 0                    ; +00 ErrorMode
            db 0                    ; +01 InDOS
            db 0                    ; +02 unidad del error crítico
            db 0                    ; +03 lugar del último error
            dw 0                    ; +04 último error extendido
            db 0                    ; +06 acción sugerida
            db 0                    ; +07 clase de error
            dd 0                    ; +08 ES:DI del último error
            dd 0                    ; +0C DTA actual
            dw 0                    ; +10 PSP actual
            dw 0                    ; +12 SP en INT 23h
            dw 0                    ; +14 código de retorno del último proceso
            db 0                    ; +16 unidad actual
            db 0                    ; +17 indicador de BREAK extendido
            times SDA_LEN - 0x18 db 0
sda_list:   dw 2                    ; 5D0Bh: zonas de la SDA
            dw sda, KSEG, 0x0018
            dw sda + 0x18, KSEG, 0x8000 | (SDA_LEN - 0x18)
tmp_count   dw 0

; ---- Windows en modo 386 mejorado (INT 2Fh 1605h/1607h) ----
win_active  db 0
; estructura de inicio (Win386_Startup_Info)
win_info:   db 3, 0                     ; version de la estructura
            dd 0                        ; siguiente (el ES:BX recibido)
            dd 0                        ; sin dispositivo virtual
            dd 0
            dw win_inst, KSEG           ; datos de instancia
; datos propios de cada maquina virtual: {puntero, tamano}..., 0
; (la CDS y la SDA las instancia DOSMGR; aqui, lo que solo conoce el nucleo)
win_inst:   dw cur_paths, KSEG, PATHLEN*NDRV
            dw col, KSEG, 4             ; consola: columna y tecla pendiente
            dw k_inst, KSEG, k_inst_end - k_inst  ; pilas de INT 21h
            dd 0
            dw 0
; tabla de variables del DOS para DOSMGR (desplazamientos en KSEG)
win_vars:   db 6, 22                    ; version del DOS
            dw win_tmpds                ; DS guardado al entrar en INT 21h
            dw win_tmpbx                ; BX guardado al entrar en INT 21h
            dw indos                    ; InDOS
            dw win_userid               ; identificador de maquina
            dw win_crit                 ; lista de parches de seccion critica
            dw win_umbhead              ; ultimo MCB convencional
win_tmpds   dw 0
win_tmpbx   dw 0
win_userid  dw 0
win_crit    dw 0                        ; lista vacia
win_umbhead dw 0xFFFF                   ; sin memoria superior

; =============================================================================
        section .bss
bss_start:
boot_drive  resb 1
sel_drv     resb 1
op_drv      resb 1
ndrives     resb 1
bg_count    resb 1
hd_count    resb 1
hd_total    resb 1
scan_pass   resb 1
ebr_n       resb 1
ebr_base    resd 1
ebr_cur     resd 1
hd_cur      resb 1
io_cmd      resb 1
abs_cmd     resb 1
cache_bios  resb 1
fatc_bios   resb 1
            alignb 4
cache_lba   resd 1
fatc_lba    resd 1
cache_rel   resd 1
so_ch       resb 2
fatc_rel    resd 1
fatc_drv    resb 1
fat_dirty   resb 1
cf_attr     resb 1
cf_new      resb 1
x6c_act     resb 1
rn_drv      resb 1
md_clus     resd 1
md_idx      resw 1
rn_idx      resw 1
rn_dir      resd 1
rn_ent      resb 32
mnt_try     resb 1
mc_old      resd 1
vol_ser     resd NDRV               ; huella (serie + etiqueta) de cada unidad montada
fs_free     resd NDRV               ; clústeres libres (FFFFFFFFh = sin contar)
fs_dirty    resb NDRV               ; FAT32: la cuenta va por delante del FSInfo
fs_full     resb NDRV               ; se recorrió la FAT entera y no hay libres
fs_any      resb 1                  ; alguna unidad con fs_dirty
fsf_sel     resb 1
io_nrdy     resb 1
wr_fail     resb 1                  ; error de la escritura que falló (0 = ninguna)
wr_fn       resb 1                  ; función de INT 21h en curso
io_isdrv    resb 1                  ; la última E/S fue por un driver
io_derr     resb 1                  ; código de error del driver
crit_on     resb 1                  ; dentro de INT 24h
crit_off    resb 1                  ; sin INT 24h (INT 25h/26h)
crit_res    resb 1
crit_gave   resb 1                  ; unidad con «descartar» en esta orden                  ; la última E/S: «no preparada»
io_st       resb 1                  ; estado de la última INT 13h
isob_drv    resb 1
iso_next    resb 1
ife_attr    resb 1
            alignb 4
isob_lba    resd 1
ife_ext     resd 1
ife_size    resd 1
ife_pat     resw 1
ife_start   resw 1
ife_n       resw 1
iso_dirs    resb ISO_DL*ISO_ND
iso_tick    resd 1
ife_dsize   resd 1
ih_new      resw 1
hist_pos    resb 1
tab_on      resb 1                  ; autocompletado en curso (Tab seguidos)
le_ovr      resb 1                  ; edición de línea: 1 = sobrescribir
tab_tl      resw 1                  ; Tab: lo que hay detrás del cursor
tab_ol      resw 1                  ; Tab: longitud de la línea antes
tab_cur     resw 1                  ; Tab: dónde estaba el cursor
tab_dlt     resw 1                  ; Tab: cuánto se apartó lo de detrás
tab_dot     resb 1
tab_wrap    resb 1
tab_isdir   resb 1
tab_prog    resb 1                  ; Tab en la orden: solo programas
tab_pdir    resb 1                  ;   ...y carpetas (si hay ruta)
tab_ws      resw 1                  ; principio de la palabra en la línea
tab_pl      resw 1
tab_dl      resw 1                  ; longitud de la parte de carpeta
tab_idx     resw 1
tab_cnt     resw 1
tab_max     resw 1
tab_pref    resb 124
tab_pat     resb 128
tab_name    resb 14
tab_dta     resb 64
hist_head   resb 1
hist_count  resb 1
bios_nd     resb 1
sf_entry    resb 16
boot_letter resb 1
uni_modo    resb 1                  ; [LETRAS] 0 = interno C:, CD D:, USB X:; 1 = como siempre
boot_ext    resb 1                  ; se arrancó de una memoria USB (o disco extraíble)
hd_int      resb 1                  ; disco de la BIOS que es el duro interno (0 = no hay)
hd_class    resb 8                  ; por disco de la BIOS: 1 = memoria USB
hd_let      resb 8                  ; lo mismo, para las letras
hd_ord      resb 8                  ; el orden en que se recorren
du_dl       resb 1
ae_slot     resb 1
cd_base     resb 1                  ; LETRAS=CD:x (0 = la primera libre)
usb_base    resb 1                  ; LETRAS=USB:x (0 = la X:)
cu_drv      resb 1
fcb_ext     resb 1
fcb_attr    resb 1
fcb_off     resw 1
fcb_n       resw 1
fcb_want    resw 1
fcb_got     resw 1
fcb_cnt     resw 1
            alignb 4
fcb_rs      resd 1
fcb_name    resb 16
fcb_n11     resb 12
fcb_new11   resb 12
fcb_res11   resb 12
tmp_end     resw 1
ex_mode     resb 1
            alignb 4
term_addr   resd 1
ov_seg      resw 1
ov_fact     resw 1
break_flag  resb 1
cfg_inmenu  resb 1
ext_count   resb 1
lastdrive   resb 1
            alignb 4
dc_hdr      resd 1
dc_far      resd 1
dc_far2     resd 1
cd_hdr      resd 1
con_hdr     resd 1
dev_reqp    resd 1
ld_seg      resw 1
ld_paras    resw 1
ld_size     resw 1
ld_img      resw 1
ld_end      resw 1
ld_used     resw 1
ld_next     resw 1
cfg_line    resw 1
lk_sft      resb 1
lk_start    resd 1
lk_end      resd 1
i13_cur     resd 1
old15       resd 1                  ; [REINICIO-SILENCIO] INT 15h de antes
i13_halt    resd 1
boot_clean  resb 1
boot_noauto resb 1
bm_noauto   resb 1
sw_flags    resb 1
bm_n        resw 1
bm_sel      resw 1
bm_num      resw 1
bm_count    resw 1
bm_key      resb 8
cfg_val     resw 1
set_end     resw 1
inst_end    resw 1
ext_tab     resb 9*4
dreq        resb 32
dreq_sav    resb 32
cfg_key     resb 16
dpath       resb 84
ipath       resb 84
itail       resb 130
cfgl        resb 168
isobuf      resb 2048
cds_tab     resb CDS_LEN*NCDS
dpb_tab     resb DPB_LEN*NCDS
abs_err     resw 1
fn_lo       resw 1
dap         resb 16
cur_drv     resb DRV_LEN
drv_tab     resb DRV_LEN*NDRV
cur_paths   resb PATHLEN*NDRV
ser_ok      resb 1
ser_last    resb 1
col         resb 1
pend_scan   resb 1
peek_ok     resb 1
peek_ch     resb 1
            resb 1
first_mcb   resw 1
mem_top     resw 1
root_psp    resw 1
cur_clus    resw 1
dg_idx      resw 1
dg_in       resw 1
fe_dir      resd 1
fe_pat      resw 1
w_dir       resd 1
w_has       resb 1
w_name      resb 12
fentry      resb 32
pat_tmp     resb 12
fr_off      resw 1
fr_seg      resw 1
fr_left     resw 1
fr_done     resw 1
conq_len    resw 1
conq_pos    resw 1
conline     resb 132
tmpath      resb 130
npath       resb NPATH_MAX+4
ex_pb       resd 1
ex_path     resb NPATH_MAX+8
ex_plen     resw 1
ex_hdr      resb 32
ex_isexe    resw 1
ex_env      resw 1
ex_esrc     resw 1
ex_elen     resw 1
ex_psp      resw 1
ex_size     resw 1
ex_img      resd 1
ex_need     resd 1
ex_min      resw 1
ex_load     resw 1
ex_pad      resw 1                  ; relleno para no cargar un .EXE bajo 64 KB
ex_high     resb 1
ex_cur      resw 1
ex_ip       resw 1                  ; (IP y CS seguidos: se salta por aquí)
ex_cs       resw 1
ex_ss       resw 1
ex_sp       resw 1
ex_rel      resd 1
            alignb 16
ex_sft      resb SFT_LEN
sft_hdr     resb 6                  ; siguiente bloque (dd) y entradas (dw)
sft_table   resb SFT_LEN*NSFT + 6    ; con la cabecera del segundo bloque
sft_hdr2    equ sft_table + SFT_N1*SFT_LEN
sft_fcb     resb 6 + SFT_LEN*4      ; SFT de los FCB (sin uso)
            alignb 16
secbuf      resb 512
fatsec      resb 512
            alignb 2
kstack      resb 1024
kstack_top:
k_days      resw 1                  ; fecha: días desde el 1-1-1980
; ---- pilas del núcleo para INT 21h y su estado: cada máquina virtual de
;      Windows tiene su copia (win_inst) ----
k_inst:
k_busy      resb 6                  ; «en uso»: disco, consola, auxiliar (KS_*)
crit_usp    resd 1                  ; pila del programa durante INT 24h
crit_ksp    resd 1                  ; y la del núcleo
abs_usp     resd 1                  ; pila del llamante de INT 25h/26h
abs_own     resw 1
k_stk_disk  resb KS_DISK_LEN
k_top_disk:
k_stk_io    resb KS_IO_LEN
k_top_io:
k_stk_aux   resb KS_AUX_LEN
k_top_aux:
k_inst_end:
; memoria superior (UMB)
umb_xms     resd 1
umb_n       resw 1
umb_reg     resd 8                  ; zonas: segmento, párrafos
umb_first   resw 1                  ; MCB puente tras la memoria convencional
umb_link    resb 1
alloc_strat resb 1
dos_umb     resb 1
dh_on       resb 1
ld_ok       resb 1
; búfer de paso de los sectores con destino por encima de A000 (para la BIOS
; tiene que estar en memoria convencional)
bnc_buf     resb 512
            alignb 16
bss_end:

        section .ibss
; ---- datos que solo hacen falta al arrancar: van delante del código y se
;      mueven con él (se leen con CS:; bootsec, cfgbuf, cfg_dis y bm_* se
;      usan además antes de repartir la memoria, con el código todavía en
;      KSEG, donde CS = DS). Los primeros octetos son la firma que mira
;      a20_gate en FFFF:0010. Más de 4 KB: ver «Disposición». ----
img_start:  resd 1
            alignb 16
bootsec     resb 512
cfg_dis     resb MAXCL
bm_off      resw MAXIT
bm_line     resw MAXIT
cfgbuf      resb CFG_MAX
            alignb 16
ibss_end:

; datos «altos»: van detrás del código, en su segmento (CS:)
HRES_LEN    equ (NLOCKS*LK_LEN + SET_MAX + INST_MAX + HIST_N*HIST_LEN + 15) & ~15
        section .text
        ; relleno: desde text_code_end hasta el final de la imagen, 4 KB
        times (4096 - HRES_LEN - ($ - text_code_end)) * ((4096 - HRES_LEN - ($ - text_code_end)) > 0) db 0
        align 16
text_end:
hbss_start  equ text_end
        HRES lock_tab, NLOCKS*LK_LEN
        HRES setbuf, SET_MAX
        HRES instbuf, INST_MAX
        HRES hist_buf, HIST_N*HIST_LEN
%assign HOFF (HOFF + 15) & ~15
hbss_end    equ text_end + HOFF
        section .low
low_end:
; Reparto de KSEG al arrancar (antes de repartir la memoria, con todo el
; código todavía en KSEG):
;   0000 .low | .bss | .ibss (img_start) | .text | HRES (hasta hbss_end = IMG_END)
;   ... hueco (MARGEN_IMG) ...
;   INIT_ORG .init (init_start - init_end) ... hueco (MARGEN_INIT) ... 10000h
; La copia provisional del sector de arranque y la pila de los primeros
; pasos van fuera de KSEG (BOOT_SEG:0000-03FF), así que .init llega hasta el
; final del segmento. Lo que se mueve de la parte residente a .init (solo lo
; que se usa antes de mem_init: boot_select, config_load, LETRAS=, DOS=,
; F5/F8, el menú de CONFIG.SYS y el menú F8) no cambia la suma: solo deja
; más memoria libre después (y con DOS=HIGH, más HMA). Medido el 20/11/2026
; (letras de unidad + reinicio sin ruido + todo eso en .init):
;   IMG_END = EE20h, .init = 0F28h (3.880 octetos)
;   MARGEN_IMG  = INIT_ORG - (IMG_END + 64)  = 352 octetos
;   MARGEN_INIT = 10000h - (INIT_ORG + .init) = 280 octetos
; Medido otra vez el 25/11/2026 (arreglos de la auditoría: crear un archivo
; abierto, 0Dh y 336Ah, FCB en dispositivos, handles sobre el mismo archivo,
; 4 GB en FAT32, INT 25h/26h en FAT32 sin montar, carpetas de 63 letras):
;   IMG_END = F040h, .init = 0F32h; INIT_ORG de EFC0h a F0A0h
;   MARGEN_IMG  = 32 octetos, MARGEN_INIT = 46 octetos (no queda más sitio:
;   lo próximo, adelgazar)
;   27/11/2026 (0.9.32, drivers de otros: \DEV\, DS:SI en la cabecera,
;   dc_hdr tras el INIT, BUILD BPB): adelgazado (find_wname, get_sft_bx,
;   dreq_zero: 160 octetos menos) e INIT_ORG otra vez en F0A0h:
;   IMG_END = F020h, .init = 0F38h
;   MARGEN_IMG  = 64 octetos, MARGEN_INIT = 40 octetos
;   05/12/2026 (K7 de la auditoría: SFT y handle antes de vaciar; +1 octeto
;   neto quitando los .noh que ya no saltan): INIT_ORG en F0B0h
;   05/12/2026 (K8: un punto por componente, rutas de más de 127): F0C0h.
;   Con F0D0h ya no cabe .init: NO QUEDA SITIO, lo próximo, adelgazar
; Si una de las dos comprobaciones falla, se puede mover INIT_ORG (en
; múltiplos de 16) mientras la otra tenga sitio; si no lo tiene ninguna, hay
; que adelgazar el núcleo de verdad.
IMG_END     equ (((low_end - start) + 15) & ~15) + (bss_end - bss_start) + (ibss_end - img_start) + (hbss_end - text_start)
        ; la imagen, con 64 octetos de holgura, por debajo de .init
        times -((IMG_END + 64) > INIT_ORG) db 0
        ; .init, entero dentro de KSEG
        times -((INIT_ORG + (init_end - init_start)) > 0x10000) db 0
        ; el fichero (cargado en KSEG:0: .low, .text y .init) no llega a la
        ; copia de BOOT_SEG
        times -((KSEG * 16 + (((low_end - start) + 15) & ~15) + (text_end - text_start) + 16 + (init_end - init_start)) > BOOT_SEG * 16) db 0
        ; los trozos de entrada (código) tienen que caber en la primera
        ; página de 4 KB (hasta KSEG:0900h) y los datos que cambian sin parar
        ; (la SDA, y detrás .bss) tienen que empezar en la siguiente
        times -((low_code_end - start) > 0x0900) db 0
        times -((sda - start) < 0x0900) db 0

