; =============================================================================
;  cargabajo.asm - (MARCA-BAJA, 05/12/2026) un cargador de prueba que deja la
;  memoria como GRUB EFI en el Acer One 10: los módulos EN EL PRIMER MEGA, y
;  el primero EN LA DIRECCIÓN 0.
;
;  Por UEFI, multiboot2 no le pone suelo a los módulos y GRUB los reparte por
;  el primer mega (cada uno, en su orden, en el primer hueco donde cabe). Con
;  OVMF (QEMU) la página 0 es del firmware y el primero cae en 1000h; en el
;  Acer One 10 la página 0 está libre y INSTALAR.BIN (el primer módulo que
;  cabe) queda en la dirección 0. Ahí el núcleo le borraba 12 octetos (la
;  marca del reinicio de 5F0h, energia.cas) y el instalador se caía nada más
;  salir: «fallo de página en 0x00000000 ... en 0x400005F4».
;  En QEMU eso no se puede pedir (su cargador de -kernel pone los módulos
;  detrás del núcleo), así que este cargador lo hace:
;
;    qemu -kernel CARGABAJO.BIN -initrd "SEMILLA.BIN,INSTALAR.BIN,..." -append ...
;
;  QEMU lo carga a él (multiboot, en 64 MB) con el núcleo de verdad y sus
;  módulos como módulos suyos. Él: copia la información de multiboot y el
;  mapa de memoria (QEMU los deja en 9000h-95FFh, que se van a pisar), pone
;  el núcleo (su primer módulo) donde dice su cabecera de multiboot, copia
;  los módulos siguientes al primer mega desde la dirección 0 (los que
;  caben, página a página, hasta 9F000h), quita el núcleo de la lista de
;  módulos y salta al núcleo, que arranca como siempre (con la línea que se
;  le dio). Así, cualquier cosa que el núcleo escriba en el primer mega sin
;  ser suya se ve: un módulo deja de ser igual que su archivo.
;  Hace falta memoria por encima de 64 MB (MEMORIA=128 en probar.sh).
;  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
; =============================================================================
        bits 32
        BASE equ 0x4000000
        org BASE

        MAGIA equ 0x1BADB002
        TECHO equ 0x9F000                       ; hasta donde se reparten (detrás, la EBDA de la BIOS)
        BANDERAS equ 0x10000                    ; las direcciones, en la cabecera

inicio:
        jmp short entra
        align 4
cabecera:
        dd MAGIA
        dd BANDERAS
        dd -(MAGIA + BANDERAS)
        dd cabecera                             ; dónde está la cabecera
        dd inicio                               ; desde dónde se carga
        dd final                                ; hasta dónde
        dd final                                ; (sin más memoria a cero)
        dd entra

entra:
        cld
        ; la información de multiboot, a la copia
        mov esi, ebx
        mov edi, info
        mov ecx, 128
        rep movsb
        ; el mapa de memoria (bit 6), a la copia
        test dword [info], 0x40
        jz .sin_mapa
        mov esi, [info + 48]
        mov ecx, [info + 44]
        cmp ecx, 2048
        jbe .cabe
        mov ecx, 2048
        mov [info + 44], ecx
.cabe:  mov edi, mapa
        rep movsb
        mov dword [info + 48], mapa
.sin_mapa:
        ; los módulos: el primero, el núcleo; los demás, al primer mega
        cmp dword [info + 20], 2
        jb para
        mov edx, [info + 24]
        ; ---- el núcleo: su cabecera de multiboot (en sus primeros 8 K) ----
        mov ebp, [edx]                          ; donde lo ha dejado QEMU
        mov ebx, ebp
        lea eax, [ebp + 8192]
.busca: cmp dword [ebx], MAGIA
        jne .otra
        mov ecx, [ebx + 4]
        add ecx, [ebx + 8]
        add ecx, MAGIA
        jz .hallada
.otra:  add ebx, 4
        cmp ebx, eax
        jb .busca
        jmp para
.hallada:
        test dword [ebx + 4], 0x10000
        jz para
        ; lo cargado empieza en el archivo en (cabecera - (header_addr - load_addr))
        mov esi, ebx
        mov eax, [ebx + 12]
        sub eax, [ebx + 16]
        sub esi, eax
        mov edi, [ebx + 16]
        mov ecx, [ebx + 20]
        sub ecx, edi
        rep movsb
        ; y lo suyo a cero, hasta bss_end
        mov ecx, [ebx + 24]
        sub ecx, edi
        jbe .sin_ceros
        xor eax, eax
        rep stosb
.sin_ceros:
        mov ebx, [ebx + 28]                     ; su entrada
        ; ---- los demás módulos, al primer mega: cada uno, en su orden, en
        ; la primera página libre desde la 0 si cabe antes de TECHO (como
        ; reparte GRUB por UEFI); el que no cabe se queda donde está ----
        mov ebp, [info + 20]
        dec ebp                                 ; los que quedan
        add edx, 16
        xor edi, edi                            ; la primera página libre
.modulo:
        mov esi, [edx]
        mov ecx, [edx + 4]
        sub ecx, esi
        mov eax, edi
        add eax, ecx
        cmp eax, TECHO
        ja .siguiente
        mov [edx], edi
        mov [edx + 4], eax
        rep movsb
        add edi, 4095
        and edi, 0xFFFFF000
.siguiente:
        add edx, 16
        dec ebp
        jnz .modulo
        ; ---- la lista, sin el núcleo ----
        dec dword [info + 20]
        add dword [info + 24], 16
        mov eax, 0x2BADB002
        mov ecx, ebx
        mov ebx, info
        jmp ecx

para:   cli
        hlt
        jmp para

        align 16
info:   times 128 db 0
mapa:   times 2048 db 0
final:
