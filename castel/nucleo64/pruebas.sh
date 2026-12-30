#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas.sh - las pruebas de Hispa-64 (docs/64/HISPA-64.md), etapas 0 a 13 (y la 10 b):
#   - el núcleo (hispa64.cas) se compila igual con ccastel.py y NASM que con
#     ensambla.py (y, si se da CASTEL64=ruta y ENSAMB64=ruta, con ellos);
#   - arranca en QEMU por multiboot (-kernel, con HISPA64.SIM de módulo) con
#     128 MB, 3 GB (-cpu max: páginas de 1 GB) y 8 GB (qemu64: sin ellas), en
#     la mitad alta: la memoria libre, el mapa directo, sin la identidad, las
#     páginas de 4 KB, 2 MB y 1 GB puestas y quitadas (la TLB, al día), el
#     montón (2.000 y 100.000 reservas al azar, comprobadas, sin perder nada);
#   - las excepciones de prueba se explican en español, con el nombre de la
#     función y quién la ha llamado: el fallo de página, el doble fallo de
#     desbordar la pila (con la IST 1), el NMI (con la IST 2, mandado desde el
#     monitor de QEMU), escribir en el código, ejecutar en los datos, leer de
#     la identidad que ya no está; y las paradas del montón (escribir más allá
#     de un bloque, liberar dos veces); con un procesador sin modo largo, lo
#     dice y se para;
#   - arranca por UEFI de 64 bits (OVMF) con GRUB (BOOTX64.EFI, multiboot2 y
#     el módulo): con 128 MB, con 3 GB, -cpu max y 4 procesadores, y con 8 GB;
#     [0.16.1] con un procesador «de Intel» y el xHCI por encima de 4 GB, sin
#     «X64 Exception» del firmware al cerrar los servicios de arranque (las
#     tablas de páginas de C_efi_tab, de 2 MB y de 1 GB);
#     la pantalla del GOP con escritura combinada;
#   - la consola se ve en la pantalla (un pantallazo de QEMU: la letra amarilla
#     de «Memoria:», la gris del texto y la verde del final), que queda en
#     $T/pantalla.png;
#   - [etapa 2] ACPI (la RSDP de GRUB o buscada en la BIOS, la XSDT o la RSDT,
#     las sumas, la MADT, la FADT, el HPET, la MCFG), con «-machine pc» y
#     «q35», 1 y 4 procesadores, con y sin HPET («hpet=off»), por multiboot y
#     por UEFI: el reloj (el HPET o el de ACPI), el tic del APIC local (100 en
#     1 s, de 75 a 110, y entre dos cambios del segundo del CMOS, que es otro reloj),
#     el IOAPIC de verdad (el temporizador 0 del HPET, o el 8254, por una GSI),
#     el teclado PS/2 (teclas mandadas por el monitor de QEMU), el botón de
#     encendido (system_powerdown: apaga por ACPI, S5), apagar por ACPI, y la
#     lista de PCI frente a la que da QEMU («info pci»), con un puente PCIe y
#     un xHCI detrás, y una BAR de 64 bits por encima de 4 GB por UEFI.
#   - [etapa 3] el trampolín de los demás procesadores (smp64.cas) tiene los
#     octetos que saca NASM de trampolin.asm; con 1, 2, 4 y 8 procesadores
#     (-smp; con «-cpu max» también), por multiboot y por UEFI (OVMF): cuántos
#     se encienden, cien hilos que suman a la vez (con un cerrojo, «lock
#     xadd» y un mutex: el número exacto), el reparto (todos los procesadores
#     trabajan), dormir (ninguno antes de tiempo; el que más se pasa, como
#     mucho 50 ms), un suceso, semáforos (productores y consumidores: la suma
#     exacta), las prioridades (uno normal con tres de fondo: el 90 % o más
#     del trabajo es suyo; uno interactivo que duerme 10 ms les pasa por
#     delante, expropiando, y se pasa de media 25 ms como mucho), vaciar la TLB de los demás (una página quitada con
#     aviso le falla al otro; sin aviso, el otro aún la lee); la tarea ociosa
#     con mwait (ocioso=mwait, -cpu max); «sinsmp»; y los pánicos en otro
#     procesador (un fallo de página, una parada del núcleo, el desbordamiento
#     de la pila de un hilo, el NMI del monitor de QEMU con 4 procesadores):
#     se paran todos, y uno lo explica diciendo en qué procesador ha pasado.
#   - [etapa 4] los programas (programas/hazlos.sh: HOLA, MEMORIA, CUENTA y
#     MALO en C con gcc -static -nostdlib, HOLACAS en Castel, SALUDO.TXT), en
#     la unidad en memoria (los módulos: -initrd o module2), por multiboot y
#     por UEFI, con 1, 2, 4 y 8 procesadores: HOLA y HOLACAS arrancan y acaban
#     bien (argv, el vector auxiliar, getpid, uname, el reloj, nanosleep, FS,
#     open/read/lseek/close, writev, SSE); MEMORIA (brk, mmap, munmap,
#     mprotect); ocho CUENTA a la vez, cada uno con su código y sus registros
#     intactos; MALO con 24 llamadas con punteros malos (todas con su error) y
#     11 formas de fallar a la vez (cada uno cerrado con su señal y explicado
#     en español); que después no queda nada (ni memoria, ni montón, ni
#     pilas); y con 2 procesadores o más, que el aviso de quitar una página de
#     un espacio va solo al que lo tiene puesto (con SMEP, SMAP y UMIP con
#     -cpu max); y el CD (grub-mkrescue) por BIOS y por UEFI.
#   - [etapa 5] los discos y los archivos, con los discos de prueba de
#     programas/hazdiscos.sh (NVMe con GPT, SATA con MBR: FAT32, FAT12 y cuatro
#     lógicas: exFAT, FAT16 de tipo 0x0E, FAT16 de tipo 0x04 y otra exFAT con
#     cúmulos de 512 octetos,
#     dos de 3 TB con una partición más allá de 2^32 sectores, uno crudo):
#     NVMe (con MSI-X y una cola por procesador) y AHCI (con MSI), y sin
#     ellas («sinmsix sinmsi», con la AHCI aparte de «pc»); las particiones;
#     el disco crudo escrito y leído a pelo y por cuatro hilos a la vez; el
#     programa ARCHIVOS (crear, escribir, leer, O_APPEND, O_TRUNC,
#     pread/pwrite, huecos, ftruncate, nombres largos con acentos, 40
#     archivos, getdents64, rename, unlink de uno abierto, las *at, chdir,
#     los errores, un nombre de 255 letras; en FAT32, FAT16, FAT12 y exFAT;
#     la raíz fija de la FAT12, llena hasta ENOSPC); al apagar, lo que
#     quedaba en la caché, al disco; y desde el anfitrión, fsck.fat sin quejas
#     y lo dejado comprobado con mtools (FAT32, FAT16 y FAT12) y con
#     miraexfat.py (exFAT: el arranque y su suma, VolumeDirty limpio, las
#     sumas y el NameHash de cada grupo, las cadenas y el mapa de bits, y lo
#     dejado); sin «escribir», ni un octeto cambiado; y por UEFI
#     desde el disco de la imagen puesto en SATA (la partición EFI a la vista,
#     un programa arrancado desde ella).
#   - [etapa 7] musl (programas/hazmusl.sh: musl y Lua, compilados en build/
#     la primera vez): MHOLA (estático, dinámico con ld-musl y libsaludo.so, y
#     estático de posición libre), MHILOS (8 hilos, mutex, condiciones, TLS,
#     semáforos, AVX), MSENALES (las señales de verdad: sigaction, la máscara,
#     los fallos atendidos, sigaltstack, SA_RESTART, SIGCHLD, kill a un hijo
#     que no llama al sistema), MPROCESOS (fork con copiar al escribir,
#     execve, tuberías, posix_spawn), MMAPA (mmap de archivos, MAP_SHARED
#     anónima), [K-1] MCOMUN (la memoria compartida anónima entre un proceso y
#     los que salen de él: las páginas tocadas después de fork, varias
#     generaciones, regiones grandes, munmap de un trozo, mprotect, hilos a la
#     vez, execve, memfd; lo mismo que en Linux) y Lua, por multiboot con 1, 4 y 8 procesadores (-cpu max: AVX)
#     y por UEFI con 1 y 4; después, nada de más; y en el intérprete, Lua y
#     Ctrl+C a un programa que no llama al sistema (MBUCLE). Las vueltas que no
#     las necesitan llevan «sinmusl».
#   - [etapa 8] MDISP en cada arranque (/dev/null, /dev/zero, /dev/shm entre
#     dos programas, /dev/fb0 con su doble búfer, /dev/input/event0); y por
#     UEFI: los sucesos del teclado y la tableta (MDISP sucesos), VENTANAS con
#     NOTAS (guarda en exFAT), arrastrar una ventana, el menú Inicio, Pluma 2 y
#     Cuentas 2 (guardan en FAT32), Alt+F4, salir del escritorio, el cursor y
#     cls; los pantallazos, comprobados con pantallazo.py (cuenta, oscuros,
#     difiere).
#   - [etapa 9] MRED en cada arranque (los sockets por 127.0.0.1, eventfd,
#     timerfd, /dev/urandom); y la red de verdad con la de usuario de QEMU:
#     e1000, e1000e, virtio-net y la Realtek (con la RTL8139C+, «realtek=
#     ensayo»), con 1, 2, 4 y 8 procesadores: DHCP o IP fija, PING, IFCONFIG,
#     DESCARGA por HTTP y HTTPS (sha256), DNS, NTP (la hora puesta) y ECO de ida
#     y vuelta, contra los servidores de prueba del anfitrión; la zona horaria.
#   - [etapa 10] MSENALES con alarm y setitimer; MRED con /etc/localtime; MCXX
#     (C++ con la libstdc++ y musl: cxx.sh) y MTEXTO (HarfBuzz y FreeType: lo
#     mismo que en Linux) en cada arranque con musl; la red por USB (usb-net,
#     CDC-ECM), también enchufada y desenchufada en marcha; el CMOS puesto en
#     hora por NTP; las INTx por el _PRT (MIRAPRT con las tablas del ASUS, el
#     Toshiba y el HP Mini; q35 y pc); TCP con pérdidas (red=pierde): lo
#     desordenado, la escala de ventana y SACK, de Hispa-64 a Hispa-64.
#   - [etapa 11] el planificador: «Despertar en bucle» (uno INTERACTIVO que
#     espera un suceso en bucle y otro que lo señala 1000 veces, en el mismo
#     procesador) con 1, 2, 4 y 8 procesadores, y el hilo «alarmas»,
#     INTERACTIVO; MDISP con la consola parada de verdad; el intérprete, cada
#     orden al ver el indicador ({indicador}); TCP con NewReno y los SACK de la
#     otra punta (de Hispa-64 a Hispa-64 con pérdidas); la INTx del _PRT para
#     NVMe, AHCI y xHCI sin MSI (q35); select y poll de 100 tuberías
#     (MPROCESOS); ITIMER_VIRTUAL, ITIMER_PROF, getrusage y
#     CLOCK_PROCESS_CPUTIME_ID (MSENALES); el sonido (HD Audio y /dev/dsp:
#     MSONIDO, en cada arranque con musl; con intel-hda y hda-output, y con
#     ich9-intel-hda y hda-duplex, lo que graba QEMU, mirado con
#     nucleo32/sonido/oye.py: un segundo de 440 Hz y medio de 1000 Hz, sin cortes).
#   - [etapa 10 b] ICU 77.1 (MICU, en cada arranque con musl: 28 pruebas, las
#     mismas líneas que en Linux; la zona por readlink de /etc/localtime) y
#     libcurl 8.14.1 con BearSSL (MCURL: 20 pruebas por 127.0.0.1, con su
#     servidor dentro; 16 a la vez con «multi»); y por la red, contra los
#     servidores de prueba: MCURL (cinco a la vez, HTTP, a trozos, 5
#     redirecciones y HTTPS, con su sha256) y la orden CURL (-L, --cacert,
#     --resolve, sin la autoridad de prueba, -f con un 404, DNS). MHILOS: 8
#     hilos que abren y cierran descriptores a la vez (ninguno repetido).
#   - [etapa 10 g] MPOSIX en cada arranque con musl (los enlaces, 65.536
#     descriptores, el otro lado cerrado, un memfd grande, madvise, mremap,
#     EDEADLK, getcpu, flock, statfs); MLB sin pendientes; y con KVM y 3 GB,
#     LibJS (MJS: test-js-runtime, 8.449 pruebas) y Ladybird sin ventana (MWEB).
#   - [etapa 10 e] en cada arranque con musl, MIMG (zlib, libpng, libjpeg-turbo y
#     libwebp), MLIBS (las otras 12 bibliotecas de Ladybird) y MSKIA (Skia):
#     las mismas líneas que en Linux (lo dibujado por Skia, igual si va por el
#     mismo camino, y su huella, a 2 como mucho, por cualquiera); MAK, 12 grupos
#     de TestAK (las pruebas de AK de Ladybird), y los 85 en el de KVM
#     («ak=todas»); MUNIX con preadv, pwritev, fchown, /proc/self/exe y
#     close_range.
#   - [etapa 10 i] en cada arranque con musl, MCRIPTO (la WebCrypto de Ladybird:
#     las funciones de OpenSSL de hispa64/webcripto sobre BearSSL y monocypher,
#     con los vectores de las RFC y de NIST); y con KVM, las pruebas de la
#     WebCrypto de Ladybird (Tests/LibWeb/Text/input/Crypto) en el navegador
#     sin ventana (MWEB --cripto), igual que en Linux.
#   - [etapa 12] INSTALAR (en el intérprete y desde el escritorio; en un disco
#     vacío, junto a Windows en GPT y en MBR; lo instalado arranca solo por UEFI
#     y por la BIOS) y ACTUALIZAR (el catálogo firmado, la descarga que sigue,
#     las dos copias, un corte de luz, un núcleo que no arranca); la casa que
#     crece (al final: la sección de la etapa 12, con lo que dice cada prueba).
#   - [etapa 13] Secure Boot sin shim (firma/pruebas13.sh: la clave, la imagen
#     firmada con y sin Secure Boot, lo cambiado o sin firmar que no arranca,
#     INSTALAR desde la imagen firmada).
#   - [etapa 13] varios usuarios: uid, gid y los grupos (MUSUARIOS), la casa
#     de cada uno (EACCES), Argon2id (RFC 9106), la entrada en la consola
#     (ENTRAR) y en el escritorio, USUARIOS, ADMIN, la llamada 600 negada, la
#     casa de antes al primer usuario y el corte de luz a mitad (al final).
#   - [h64-archivos] las memorias USB enchufadas en marcha (se montan solas),
#     expulsar (umount2: EBUSY, EINVAL, START STOP UNIT), quitar sin expulsar
#     con un archivo abierto (EIO), la etiqueta (FS_IOC_GETFSLABEL), con
#     MEXPULSA y el monitor de QEMU (pruebas_caliente.sh).
#   - [h64-archivos] ARCHIVOS (EQUIPO) y AJUSTES: en Linux con ASan
#     (programas/equipo/pruebas_anfitrion.sh) y en el escritorio por UEFI,
#     con una memoria USB enchufada en marcha (pruebas_archivos.sh).
#   - [multimedia] al final, el paquete «multimedia» (programas/multimedia):
#     en el anfitrión con ASan (el Mirador, Pintura y el Reproductor, sus
#     pruebas.sh) y dentro de Hispa-64 (prueba_multimedia.sh: la imagen con
#     MULTIMEDIA=1, el Mirador con una foto HEIC, la galería y las
#     miniaturas, Pintura y el Reproductor con su ventana). SIN_MULTIMEDIA=1
#     se la salta.
#   - [tanda 7] la seguridad y la red privada (programas/seguridad/pruebas):
#     el túnel, el cortafuegos y los avisos del antivirus en el núcleo (MSEG);
#     el cortafuegos por la tarjeta; WireGuard y Tailscale de verdad (contra
#     Linux y Headscale); SEGURIDAD, el Escudo y SSH (al final).
#   - [juegos] los mandos de juegos (MMANDOS, con mandos simulados: «mandosim»)
#     y, al final, la imagen con el paquete «juegos» en el escritorio (MJUEGOS:
#     MSDL —SDL 2 con sus drivers, el mando como GameController, el teclado,
#     los cuadros por segundo en la ventana y a pantalla completa, el sonido sin
#     cortes—, las tres consolas con su guion —lo dibujado, igual que en el
#     anfitrión—, SERPIENTE y LADRILLOS).
# Uso: nucleo64/pruebas.sh [CARPETA_DE_TRABAJO]   (unos 8 minutos)
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:-/tmp/hispa64-pruebas}
mkdir -p "$T"
# (QEMU 10.2 con KVM en el WSL no vuelca el serie sin que nadie hable por el
# monitor: qemu-latido.sh, delante en el PATH, le pregunta cada 5 s; QEMU_LATIDO=0, sin él)
mkdir -p "$T/bin"; ln -sfn "$AQUI/qemu-latido.sh" "$T/bin/qemu-system-x86_64"; export PATH="$T/bin:$PATH"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"

echo "== Hispa-64, etapas 0 a 13 =="
# ---- compilar ----
if python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$T/hispa64.asm" -I "$C/nucleo32" > "$T/comp.txt" 2>&1 \
   && nasm -f bin "$T/hispa64.asm" -o "$T/HISPA64.BIN" 2>> "$T/comp.txt" \
   && { echo "[map symbols $T/hispa64.map]"; cat "$T/hispa64.asm"; } > "$T/hispa64m.asm" && nasm -f bin "$T/hispa64m.asm" -o "$T/HISPA64.M" \
   && cmp -s "$T/HISPA64.BIN" "$T/HISPA64.M" && python3 -I "$AQUI/simbolos.py" "$T/hispa64.map" "$T/HISPA64.SIM"; then
  ok "el núcleo se compila (ccastel.py y NASM): $(stat -c %s "$T/HISPA64.BIN") octetos, $(wc -l < "$T/hispa64.asm") líneas de ensamblador; HISPA64.SIM con $(wc -l < "$T/HISPA64.SIM") nombres"
else
  ko "el núcleo no se compila: $(head -3 "$T/comp.txt" | paste -sd ' ')"; exit 1
fi
# el «modelo de núcleo» de direcciones: ninguna etiqueta en un registro de 32
# bits en lo de 64 (a_lea_alto: «lea rsi, [T_3]»); solo en el arranque de 32
# ([0.13.2] menos las físicas, «X-0xFFFFFFFF80000000»: las de la entrada de UEFI de 64 bits, C_efi64)
n32=$(sed -n '/^bits 64/,$p' "$T/hispa64.asm" | grep -E '^ +mov e(ax|bx|cx|dx|si|di), [A-Z_]' | grep -cv -- '-0xFFFFFFFF80000000$')
nlea=$(grep -cE '^    lea r(ax|bx|cx|dx|si|di), \[[A-Z_]' "$T/hispa64.asm")
if [ "$n32" = 0 ] && [ "$nlea" -gt 100 ] && grep -q '^org 0xFFFFFFFF80100000$' "$T/hispa64.asm"; then
  ok "el «modelo de núcleo» (en 0xFFFFFFFF80100000): $nlea direcciones con «lea r.., [etiqueta]», ninguna en un registro de 32 bits en lo de 64"
else ko "el «modelo de núcleo» no sale: $n32 etiquetas en registros de 32 bits, $nlea con lea"; fi
# [0.13.3] los cerrojos y las palabras atómicas de módulo, alineados a 8 y enteros en su línea de caché
cj=$(python3 -I "$AQUI/cerrojos.py" "$T/hispa64.map" "$AQUI" 2> /dev/null | head -1)
if grep -q "^palabras atómicas/cerrojos de módulo: [0-9]\{3,\} ; sin alinear a 8: 0 ; PARTIDAS entre dos líneas de caché: 0$" <<< "$cj"; then
  ok "[0.13.3] los cerrojos de módulo: $(echo "$cj" | grep -o '[0-9]*' | head -1), todos alineados a 8 y ninguno partido entre dos líneas de caché (cerrojos.py)"
else ko "[0.13.3] hay cerrojos sin alinear o partidos: $cj"; fi
if python3 -I "$C/ensambla.py" "$T/hispa64.asm" -o "$T/HISPA64.PY" > /dev/null 2>&1 && cmp -s "$T/HISPA64.BIN" "$T/HISPA64.PY"; then
  ok "ensambla.py da los mismos octetos que NASM"
else ko "ensambla.py no da lo mismo que NASM"; fi
if [ -n "${CASTEL64:-}" ] && [ -n "${ENSAMB64:-}" ]; then
  if (cd "$AQUI" && "$CASTEL64" hispa64.cas -o "$T/hispa64c.asm" -I ../nucleo32 > "$T/c64.txt" 2>&1) && cmp -s "$T/hispa64.asm" "$T/hispa64c.asm" \
     && "$ENSAMB64" "$T/hispa64.asm" "$T/HISPA64.ENS" > /dev/null 2>&1 && cmp -s "$T/HISPA64.BIN" "$T/HISPA64.ENS"; then
    ok "CASTEL64 saca el mismo ensamblador y ENSAMB64 los mismos octetos"
  else ko "CASTEL64 o ENSAMB64 no dan lo mismo: $(head -2 "$T/c64.txt" | paste -sd ' ')"; fi
fi

# [etapa 3] el trampolín: los octetos de smp64.cas, los que saca NASM de trampolin.asm.
# Los prefijos 0x66 (operando) y 0x67 (dirección) juntos valen igual en los dos
# órdenes: NASM 2.16 pone «66 67» y NASM 3.01 «67 66». Para comparar, los dos
# lados se dejan con «66 67» (pref6667), y no da un fallo falso con NASM 3.
pref6667() { sed -E ':a; s/(^| )67 66( |$)/\166 67\2/; ta'; }
if nasm -f bin "$AQUI/trampolin.asm" -o "$T/tramp.bin" 2> /dev/null \
   && [ "$(od -An -v -tx1 "$T/tramp.bin" | tr -s ' \n' ' ' | sed 's/^ //; s/ $//' | pref6667)" = \
        "$(sed -n '/; <trampolín>/,/; <\/trampolín>/p' "$AQUI/smp64.cas" | grep -o '0x[0-9A-F][0-9A-F]' | sed 's/0x//' | tr 'A-F' 'a-f' | paste -sd ' ' | pref6667)" ] \
   && grep -q "constante LARGO_TRAMPOLÍN = $(stat -c %s "$T/tramp.bin")$" "$AQUI/smp64.cas"; then
  ok "el trampolín de los demás procesadores (16, 32 y 64 bits): los $(stat -c %s "$T/tramp.bin") octetos de smp64.cas son los de trampolin.asm (NASM)"
else ko "los octetos del trampolín de smp64.cas no son los de trampolin.asm (NASM)"; fi

# [etapa 10 f] el vDSO: los octetos de vdso64.cas, los que saca NASM de vdso64.asm
if nasm -f bin "$AQUI/vdso64.asm" -o "$T/vdso.bin" 2> /dev/null \
   && [ "$(od -An -v -tx1 "$T/vdso.bin" | tr -s ' \n' ' ' | sed 's/^ //; s/ $//')" = \
        "$(sed -n '/; <vdso>/,/; <\/vdso>/p' "$AQUI/vdso64.cas" | grep -o '0x[0-9A-F][0-9A-F]' | sed 's/0x//' | tr 'A-F' 'a-f' | paste -sd ' ')" ] \
   && grep -q "constante LARGO_VDSO = $(stat -c %s "$T/vdso.bin")$" "$AQUI/vdso64.cas" \
   && readelf -h "$T/vdso.bin" 2> /dev/null | grep -q 'DYN (Shared object file)'; then
  ok "[etapa 10 f] el vDSO: los $(stat -c %s "$T/vdso.bin") octetos de vdso64.cas son los de vdso64.asm (NASM), un ELF de posición libre (readelf)"
else ko "[etapa 10 f] los octetos del vDSO de vdso64.cas no son los de vdso64.asm (NASM)"; fi

# [etapa 4] los programas de la unidad en memoria
if "$AQUI/programas/hazlos.sh" "$T/prog" > "$T/prog.txt" 2>&1; then
  ok "los programas de prueba: $(tail -1 "$T/prog.txt" | cut -d: -f2) ($(du -cb "$T"/prog/* | tail -1 | cut -f1) octetos)"
else ko "no se hacen los programas de prueba: $(tail -2 "$T/prog.txt" | paste -sd ' ')"; fi
MODS="$T/HISPA64.SIM"
# [0.16] por multiboot (-initrd: todo a la memoria, también con 128 MB), sin lo
# de la oficina de hoy que estas pruebas no usan: las letras y los sinónimos
# (unos 30 MB) y Presentaciones, Publicaciones, Datos y Facturas. Con ellos,
# con 128 MB quedaban 28,8 MB libres y MMAPA, MCURL... se quedaban sin
# memoria. Van en las imágenes de UEFI (la etapa 8, capturas_letras.sh,
# capturas_oficina64.sh, pruebas_inicio64.sh), con 1 GB o más
N_UNIDAD=0   # (los archivos de la unidad de las pruebas: los de prog sin esos)
for f in "$T"/prog/*; do
  case "$(basename "$f")" in LETRAS.TAR|LETRAS2.TAR|SINONIM.DAT|PRESENTA|PUBLICA|DATOS|FACTURAS) continue ;; esac
  MODS="$MODS,$f"; N_UNIDAD=$((N_UNIDAD + 1))
done
# [etapa 10] lo que dibuja MTEXTO (HarfBuzz y FreeType) en Linux: en Hispa-64, lo mismo
MTX=$(cd "$T/prog" && ./MTEXTO DEJAVU.TTF 2> /dev/null | grep '^  dibujado: ')
# [etapa 10 b] lo que dice MICU (ICU: el orden, los cortes, los números, las
# fechas, IDNA...) en Linux: en Hispa-64, las mismas líneas
MIC=$(cd "$T/prog" && ./MICU 2> /dev/null | grep '^  ')
# [etapa 10 e] lo que dicen MIMG (las imágenes), MLIBS (las demás bibliotecas
# de Ladybird) y MSKIA (Skia) en Linux: en Hispa-64, lo mismo (lo de MSKIA que
# depende del camino de Skia, SSE2, ML3 o ML4, aparte: skia_bien)
MIM=$(cd "$T/prog" && ./MIMG 2> /dev/null | grep '^  ')
MLB=$( [ -x "$T/prog/MLIBS" ] && cd "$T/prog" && ./MLIBS 2> /dev/null | grep '^  ')
MSK=$(cd "$T/prog" && ./MSKIA 2> /dev/null)
# [etapa 10 e] MAK: 12 grupos de TestAK en cada arranque; los 85 («MAK todas»,
# con «ak=todas»), en el de KVM
MAKL=$(cd "$T/prog" && ./MAK 2> /dev/null | grep "^  [0-9]* grupos")
MAKT=$(cd "$T/prog" && ./MAK todas 2> /dev/null | grep "^  [0-9]* grupos")
# [etapa 10 f] lo que dice MRUST (Rust con nuestra musl) en Linux: en Hispa-64, lo mismo
MRS=$( [ -x "$T/prog/MRUST" ] && cd "$T/prog" && ./MRUST uno dos 2> /dev/null | grep '^  ')
# [etapa 10 f] las pruebas de LibUnicode, LibURL, LibIPC y LibGfx de Ladybird
# (programas/ladybird/hazlb.sh: TestLB, 46 MB, y MLB), aparte: solo en el
# arranque de KVM (MODSK); lo que dice MLB en Linux (menos lo que lleva un
# tiempo y las cuentas: en Hispa-64 hay grupos pendientes del núcleo, que MLB
# corre pero no cuenta), lo mismo en Hispa-64
mkdir -p "$T/proglb"
"$AQUI/programas/ladybird/hazlb.sh" "$T/proglb" > "$T/proglb.txt" 2>&1 || true
# [etapa 10 g] LibJS y Ladybird (hazweb.sh: los programas de build/web-obj/sal, MJS y MWEB): su arranque, aparte, con KVM
mkdir -p "$T/progweb"
"$AQUI/programas/ladybird/hazweb.sh" "$T/progweb" > "$T/progweb.txt" 2>&1 || true
MODSK=$MODS
for f in "$T"/proglb/*; do [ -f "$f" ] && MODSK="$MODSK,$f"; done
MLBL=$( [ -x "$T/proglb/MLB" ] && cd "$T/proglb" && ./MLB 2> /dev/null | grep '^  ' | grep -v ' ms)\?$' | grep -v ' grupos, ')
mlb_bien() {   # TEXTO
  [ -z "$MLBL" ] && return 0
  grep -q "^MLB: todo bien (" <<< "$1" && grep -q "^Programa «MLB»: acaba con el código 0, como debe" <<< "$1" && mismas "$MLBL" "$1"
}
# [etapa 10 f] MRELOJ (el vDSO y la hora) y MCANDADOS (los cerrojos de fcntl y
# sqlite con ellos) en Linux: en Hispa-64, las mismas líneas
MRL=$(cd "$T/prog" && ./MRELOJ 2> /dev/null | grep '^  ')
MCD=$( [ -x "$T/prog/MCANDADOS" ] && cd "$T/prog" && ./MCANDADOS 2> /dev/null | grep '^  ')
# [etapa 10 g] MPOSIX (los enlaces, 65.536 descriptores, el otro lado cerrado,
# un memfd grande, madvise, mremap, EDEADLK, getcpu) en Linux: lo mismo en Hispa-64
MPX=$( [ -x "$T/prog/MPOSIX" ] && cd "$T/prog" && ./MPOSIX 2> /dev/null | grep '^  ')
# [etapa 10 i] MCRIPTO (la WebCrypto de Ladybird: las funciones de OpenSSL de
# hispa64/webcripto, con los vectores de las normas) en Linux: lo mismo en Hispa-64
MCR=$( [ -x "$T/prog/MCRIPTO" ] && cd "$T/prog" && ./MCRIPTO 2> /dev/null | grep '^MCRIPTO: todo bien (')
# skia_bien TEXTO: MSKIA en Hispa-64 frente a MSKIA en Linux: las mismas
# líneas (menos la de lo dibujado y la huella); si el camino es el mismo, lo
# dibujado igual (el crc32 de los píxeles y del PNG); y la huella (la media de
# cada cuadro de 16 x 16), como mucho 2 de diferencia en cada color
skia_bien() {
  local v=$1 cl cv hl hv
  [ -n "$MSK" ] || return 1
  grep -q "^MSKIA: todo bien (" <<< "$MSK" || return 1
  mismas "$(grep '^  ' <<< "$MSK" | grep -v '^  dibujado\|^  huella')" "$v" || return 1
  cl=$(grep -o 'el camino: [A-Z0-9]*$' <<< "$MSK"); cv=$(grep '^MSKIA: ' <<< "$v" | grep -o 'el camino: [A-Z0-9]*$' | head -1)
  [ -n "$cv" ] || return 1
  if [ "$cl" = "$cv" ]; then grep -qxF -- "$(grep '^  dibujado' <<< "$MSK")" <<< "$v" || return 1; fi
  hl=$(grep '^  huella: ' <<< "$MSK" | cut -d' ' -f4); hv=$(grep '^  huella: ' <<< "$v" | head -1 | cut -d' ' -f4)
  [ ${#hl} -gt 100 ] && [ ${#hl} = ${#hv} ] || return 1
  python3 -I -c 'import sys; a,b=sys.argv[1],sys.argv[2]; sys.exit(0 if max(abs(int(a[i:i+2],16)-int(b[i:i+2],16)) for i in range(0,len(a),2)) <= 2 else 1)' "$hl" "$hv"
}
mismas() {   # LÍNEAS TEXTO: ¿están todas las LÍNEAS, tal cual, en TEXTO?
  local l
  [ -n "$1" ] || return 1
  while IFS= read -r l; do grep -qxF -- "$l" <<< "$2" || return 1; done <<< "$1"
}

# ---- por multiboot (QEMU -kernel): rápido, solo el puerto serie ----
# ([etapa 10 d] 240 s: con 8 procesadores, TCG y los programas de la 10 d, el
# arranque entero con musl llegaba a los 150 de antes)
# ([etapa 10 e] 360 s: MIMG, MLIBS, MSKIA y los 12 grupos de TestAK, con TCG,
# son de 30 a 90 s más; y por UEFI, 300)
mb1() {   # LÍNEA SALIDA MEMORIA [más opciones de QEMU]
  local l=$1 s=$2 m=$3; shift 3
  rm -f "$s"
  timeout 360 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "$l" -display none -serial file:"$s" \
    -monitor none $DBG -no-reboot -nic none -m "$m" "$@" > /dev/null 2>&1
}
hay() { serie "$1" | grep -q -- "$2"; }
# [etapa 13] dónde está una opción del menú Inicio (lo dice VENTANAS al abrirlo:
# con «Wi-Fi (las redes)» o «Cerrar la sesión», las de arriba suben 40 puntos)
y_inicio() { serie "$1" | grep -o "^VENTANAS: menú Inicio: la opción «$2» en y=[0-9]*" | tail -1 | grep -o '[0-9]*$'; }
# [h64-menu-inicio] «X Y»: el menú nuevo tiene columnas (lo dice con «en y=Y x=X»)
xy_inicio() { serie "$1" | grep -o "^VENTANAS: menú Inicio: la opción «$2» en y=[0-9]* x=[0-9]*" | tail -1 | sed 's/.* y=\([0-9]*\) x=\([0-9]*\)$/\2 \1/'; }
xy_sistema() { serie "$1" | grep -o '^VENTANAS: menú Inicio: «\(Instalar\|Actualizar\)[^»]*» en x=[0-9]* y=[0-9]*' | tail -1 | sed 's/.* x=\([0-9]*\) y=\([0-9]*\)$/\1 \2/'; }
# [etapa 2] lo que tiene que decir de ACPI, los relojes y las interrupciones;
# entre: ¿está el número que sigue a ese texto entre MIN y MAX?
entre() {   # SALIDA TEXTO MIN MAX
  local v; v=$(serie "$1" | grep -o -- "$2[0-9]*" | head -1 | grep -o '[0-9]*$')
  [ -n "$v" ] && [ "$v" -ge "$3" ] && [ "$v" -le "$4" ]
}
# [etapa 11 b] el tic: lo que se mide es lo del sistema, no lo del anfitrión.
# Antes se pedían de 75 (o 50) a 110 tics en 1 s, y con el servidor cargado
# salían 31, 43... La causa: el temporizador del APIC se calibraba poniendo la
# cuenta y leyendo después la hora (lo de en medio, traducir el código el TCG
# o el anfitrión sin darle el hilo, contaba como suyo: salía cada 13,9 ms en
# vez de 10); ahora la cuenta y la hora se leen juntas. Y lo que de verdad no
# es del sistema, los tics que no llegan porque el anfitrión no le da su hilo
# al procesador (el APIC junta en uno los que vencen mientras), el núcleo los
# cuenta con el TSC (Apic64.tic). Se pide: el temporizador, cada 10 ms contra
# el TSC (con QEMU sin KVM, contra el HPET o el reloj de ACPI: el mismo reloj
# que lleva el temporizador; de 9,80 a 10,20: lo programado de verdad); los que llegan más los
# que no, los 100 de 1 s (de 95 a 106) y los de entre dos segundos del CMOS
# (de 90 a 110); y que lleguen al menos MÍNIMO (30; con KVM, 90).
tics_bien() {   # SALIDA RELOJ [MÍNIMO]
  local m=${3:-30} l n p nc pc per
  l=$(serie "$1" | grep "^Tic: [0-9]* tics en 1 s (medido con $2), [0-9]* que no han llegado ([0-9]* huecos); entre dos cambios del segundo del CMOS: [0-9]* tics y [0-9]* que no han llegado; el temporizador, cada [0-9]*,[0-9][0-9] ms (contra el \(TSC\|HPET\|reloj de ACPI\))$" | head -1)
  [ -n "$l" ] || return 1
  n=$(sed 's/^Tic: \([0-9]*\) tics.*/\1/' <<< "$l"); p=$(sed 's/.*), \([0-9]*\) que no han llegado (.*/\1/' <<< "$l")
  nc=$(sed 's/.*CMOS: \([0-9]*\) tics y.*/\1/' <<< "$l"); pc=$(sed 's/.*tics y \([0-9]*\) que no.*/\1/' <<< "$l")
  per=$(sed 's/.*cada \([0-9]*\),\([0-9][0-9]\) ms.*/\1\2/' <<< "$l" | sed 's/^0*//')
  [ "$n" -ge "$m" ] && [ $((n + p)) -ge 95 ] && [ $((n + p)) -le 106 ] && [ $((nc + pc)) -ge 90 ] && [ $((nc + pc)) -le 110 ] \
    && [ "${per:-0}" -ge 980 ] && [ "$per" -le 1020 ]
}
# [etapa 3] lo de los procesadores y el planificador, con N en marcha
e3_bien() {   # SALIDA N
  local s=$1 n=$2 v; v=$(serie "$s")
  grep -q "^Procesadores: $n en marcha (APIC" <<< "$v" \
    && grep -q "^Hilos: 100 hilos que suman 1, 10000 veces cada uno, a la vez: con un cerrojo, 1000000 (exacto); con «lock xadd», 1000000; con un mutex (500 cada uno), 50000 (exacto)" <<< "$v" \
    && grep -q "^  al acabar, sus pilas y sus bloques, devueltos" <<< "$v" \
    && grep -q "^Reparto: .*(todos han trabajado)$" <<< "$v" && [ "$(grep '^Reparto:' <<< "$v" | grep -o ' %' | wc -l)" = "$n" ] \
    && grep -q "^Dormir: 8 hilos, de 20 a 160 ms, dos veces: ninguno antes de tiempo (0); el que más se pasa, " <<< "$v" \
    && entre "$s" "el que más se pasa, " 0 50 \
    && grep -q "^Suceso: 20 hilos lo esperan; antes de señalarlo, despiertos 0; después, 20$" <<< "$v" \
    && grep -q "^Despertar en bucle: uno interactivo que espera un suceso en bucle, señalado 1000 veces por uno normal en el procesador [0-9]*: despierta 1000 veces y pasa por delante (1[0-9][0-9][0-9] expropiaciones), en [0-9]* ms$" <<< "$v" \
    && grep -q "^Semáforos: 4 productores y 4 consumidores, 10000 cosas por un búfer de 16: la suma, 50005000 (exacta)$" <<< "$v" \
    && entre "$s" "^Prioridades: en el procesador [0-9]*, uno normal y tres de fondo, sin parar, 300 ms: el normal hace el " 90 100 \
    && grep -q "^  y uno interactivo que duerme 10 ms, 10 veces, en ese mismo procesador: se pasa de media [0-9,]* ms (pasa por delante: [1-9][0-9]* expropiaciones)$" <<< "$v" \
    && grep -q "^  sin los [0-9]* tics que no han llegado (el procesador parado desde fuera): [0-9]*,[0-9] ms$" <<< "$v" \
    && entre "$s" "^  sin los [0-9]* tics que no han llegado (el procesador parado desde fuera): " 0 25 \
    && { [ "$n" = 1 ] || grep -q "^  y, ya con el marco nuevo en su TLB (lee 0x2222), quitada con aviso (desmapea: 1 aviso por IPI): al [0-9]* le falla la lectura (fallo de página en 0xFFFFD00100000000, con red), como debe$" <<< "$v"; } \
    && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"
}
# [etapa 4] los programas, con N procesadores
e4_bien() {   # SALIDA N
  local s=$1 n=$2 v; v=$(serie "$s")
  grep -q "^Programas: syscall y sysret (los números de Linux x86-64), swapgs, una pila del núcleo por hilo$" <<< "$v" \
    && [ "$(grep -o "^Unidad en memoria: [0-9]* archivos: " <<< "$v" | grep -o "[0-9]*")" -ge "$N_UNIDAD" ] \
    && grep -q "^  argc = 4: HOLA uno dos tres$" <<< "$v" && grep -q "^  uname: Hispa-64 0.16.4 x86_64$" <<< "$v" \
    && grep -q "^  la unidad en memoria: SALUDO.TXT dice «Hola, soy SALUDO.TXT" <<< "$v" && grep -q "^  writev: en tres trozos$" <<< "$v" \
    && grep -q "^HOLA: todo bien (33 pruebas)$" <<< "$v" && grep -q "^Programa «HOLA uno dos tres»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^HOLACAS: todo bien (con acentos de la página 437: «añadir», «canción»)$" <<< "$v" \
    && grep -q "^Programa «HOLACAS de Castel»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MEMORIA: 29 pruebas, todas bien$" <<< "$v" \
    && [ "$(grep -c "^CUENTA [1-8]: proceso [0-9]*, 0x[0-9A-F]*, [0-9]*, igual en las dos vueltas$" <<< "$v")" = 8 ] \
    && grep -q "^A la vez: 8 procesos CUENTA: los 8 acaban con su código (10 a 80), sus registros intactos; en los procesadores " <<< "$v" \
    && { [ "$n" = 1 ] || grep "^A la vez:" <<< "$v" | grep -q "procesadores [0-9]*, [0-9]"; } \
    && grep -q "^MALO punteros: 24 llamadas con punteros malos, todas con su error (-EFAULT, -EPERM...); sigue vivo$" <<< "$v" \
    && grep -q "^El programa MALO (proceso [0-9]*) ha intentado leer la dirección 0xFFFFFFFF80100000, y no es suya: es del núcleo.$" <<< "$v" \
    && grep -q "^El programa MALO (proceso [0-9]*) ha intentado escribir en la dirección 0xFFFF800000100000, y no es suya: es del núcleo.$" <<< "$v" \
    && grep -q "^El programa MALO (proceso [0-9]*) ha dividido entre cero.$" <<< "$v" \
    && grep -q "^El programa MALO (proceso [0-9]*) ha intentado ejecutar una instrucción que no existe.$" <<< "$v" \
    && grep -q "se le ha desbordado la pila).$" <<< "$v" && grep -q "que es suya, pero es de solo leer.$" <<< "$v" \
    && [ "$(sed -n '1,/^Después: /p' <<< "$v" | grep -c "Se cierra el programa; el sistema sigue.$")" = 11 ] \
    && grep -q "^Malos: 11 programas que fallan, a la vez: todos cerrados con su señal (SIGSEGV 139, SIGFPE 136, SIGILL 132)" <<< "$v" \
    && grep -q "^No se arrancan: «NOESTA»: no está en la unidad; «SALUDO.TXT»: no es un programa ELF$" <<< "$v" \
    && grep -q "^Después: 0 procesos, 0 espacios, 0 tablas de programas; 23 arrancados, 11 cerrados por un fallo" <<< "$v" \
    && grep -q "^  la memoria: la de antes; el montón: [0-9]* bloques (los de antes); las pilas: [0-9]* (las de antes)$" <<< "$v" \
    && { [ "$n" = 1 ] || grep -q "^  quitada (desde el procesador [0-9]*, sin el espacio puesto): 1 aviso por IPI; al 1 le falla la lectura: sí" <<< "$v"; } \
    && { [ "$n" -lt 3 ] || grep -q "; al 2, al volver a ponerlo, también: sí$" <<< "$v"; } \
    && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"
}
e4_dice() {   # SALIDA
  serie "$1" | grep -E '^Programa|^HOLA|^MEMORIA|^A la vez|^Malos|^Después|^  la memoria|^  quitada|MAL|parado' | cut -c1-120 | paste -sd '|'
}
e4_ok() {   # SALIDA N QUÉ
  if e4_bien "$1" "$2"; then
    ok "etapa 4 $3: HOLA, HOLACAS, MEMORIA, 8 CUENTA a la vez ($(serie "$1" | grep '^A la vez:' | grep -o 'procesadores [0-9, ]*'| sed 's/ *$//')), MALO (24 punteros malos, 11 fallos a la vez); $(serie "$1" | grep '^Después:' | cut -d';' -f2 | sed 's/^ //'); la memoria, la de antes$( [ "$2" -gt 1 ] && echo '; la TLB de un espacio: 1 aviso, solo al que lo tiene puesto')"
  else ko "etapa 4 $3 no dice lo que debe: $(e4_dice "$1")"; fi
}
# [etapa 7] los programas de musl (estáticos, dinámicos con ld-musl, PIE) y
# Lua, con N procesadores (y «avx»: con -cpu max, los registros de AVX)
e7_bien() {   # SALIDA N [avx]
  local s=$1 n=$2 v d; v=$(serie "$s")
  d=$(sed -n '/^Después de musl: /{n;p}' <<< "$v")
  grep -q "^musl: los programas de C de hoy, con la biblioteca de C de musl (estáticos, dinámicos con ld-musl y PIE)$" <<< "$v" \
    && grep -q "^MHOLA: hola desde musl (printf); estático$" <<< "$v" \
    && grep -q "^MHOLA: hola desde musl (printf); dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000$" <<< "$v" \
    && grep -q "^MHOLA: hola desde musl (printf); estático de posición libre, en 0x555555554000$" <<< "$v" \
    && grep -q "^  libsaludo.so: hola (42)$" <<< "$v" && grep -q "^  uname: Hispa-64 0.16.4 x86_64 (etapa 13 (Wi-Fi, usuarios y Secure Boot))$" <<< "$v" \
    && grep -q "^  procesadores (sched_getaffinity): $n$" <<< "$v" \
    && [ "$(grep -c "^MHOLA: todo bien (" <<< "$v")" = 3 ] && [ "$(grep -c "^MHILOS: todo bien (" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  8 hilos que suman 2000 veces con un mutex: 16000 (exacto)" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  un productor y 8 consumidores (pthread_cond_wait, signal y broadcast): la suma, 2001000 (exacta)$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^MSENALES: todo bien (60 pruebas)$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  ITIMER_VIRTUAL y ITIMER_PROF: SIGVTALRM y SIGPROF al gastar el procesador (" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  select y poll de 100 tuberías (descriptores hasta el 2[0-9][0-9])$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  un hijo que no llama al sistema, cerrado con SIGTERM y con SIGINT$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^MPROCESOS: todo bien (30 pruebas)$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  posix_spawn (clone con CLONE_VM y CLONE_VFORK) de /MHOLA, con su salida por una tubería; y de uno que no está, ENOENT$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^  epoll de una tubería: el plazo, EPOLLIN con su dato, EPOLLONESHOT, EPOLLHUP, EPOLL_CTL_DEL$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^MMAPA: todo bien (16 pruebas)$" <<< "$v")" = 2 ] \
    && [ "$(grep -c "^MCOMUN: todo bien (39 pruebas)$" <<< "$v")" = 2 ] \
    && grep -q "^LUA: todo bien (16 pruebas); hoy es " <<< "$v" \
    && grep -q "^MDISP: todo bien (" <<< "$v" && grep -q "^Programa «MDISP»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MRED: todo bien (126 pruebas)$" <<< "$v" && grep -q "^Programa «MRED»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MRED6: todo bien (25 pruebas)$" <<< "$v" && grep -q "^Programa «MRED6»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MUNIX: todo bien (95 pruebas)$" <<< "$v" && grep -q "^Programa «MUNIX»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MPTY: todo bien (57 pruebas)$" <<< "$v" && grep -q "^Programa «MPTY»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^  SCM_RIGHTS a otro proceso (una tubería, un eventfd y un memfd hechos después del fork), MSG_CTRUNC; SCM_CREDENTIALS; memfd compartido y sus sellos; 300 pasados$" <<< "$v" \
    && grep -q "^  /tmp: 100 KB escritos, leídos y borrados; pwritev, preadv, pwritev2, preadv2 y fchown; /proc/self/exe; close_range$" <<< "$v" && grep -q "^  /tmp: FAT16 «TMP», 31,9 MB en 8179 cúmulos de 4 KB, .*; de leer y escribir$" <<< "$v" \
    && { [ -z "$MPX" ] || { grep -q "^MPOSIX: todo bien (138 pruebas)$" <<< "$v" && grep -q "^Programa «MPOSIX»: acaba con el código 0, como debe" <<< "$v" && mismas "$MPX" "$v"; }; } \
    && grep -q "^MIPC: todo bien (9 pruebas)$" <<< "$v" && grep -q "^Programa «MIPC»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^  dos mapas de 256 x 256 compartidos (memfd): 60 cuadros pintados por el otro proceso, la suma bien, en " <<< "$v" \
    && [ "$(grep -c "^MCXX: todo bien (35 pruebas)$" <<< "$v")" = 2 ] && grep -q "^Programa «MCXX»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MCXX: C++17 con la libstdc++ y musl (cxx.sh, dinámico: ld-musl, libstdc++.so.6 y libgcc_s.so.1)$" <<< "$v" && grep -q "^Programa «MCXXD»: acaba con el código 0, como debe" <<< "$v" \
    && grep -qE "^  TCP \[etapa 10\]: [1-9][0-9]* conexiones con escala de ventana" <<< "$v" \
    && grep -qE "^MSONIDO: todo bien \((1|15) pruebas\)$" <<< "$v" && grep -q "^Programa «MSONIDO»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MTEXTO: todo bien (6 pruebas)$" <<< "$v" && [ -n "$MTX" ] && grep -qxF "$MTX" <<< "$v" \
    && grep -q "^MICU: todo bien (28 pruebas)$" <<< "$v" && grep -q "^MICU: la zona del sistema: Europe/Madrid (readlink de /etc/localtime: /usr/share/zoneinfo/Europe/Madrid)$" <<< "$v" && grep -q "^Programa «MICU»: acaba con el código 0, como debe" <<< "$v" && mismas "$MIC" "$v" \
    && grep -q "^MCURL: todo bien (20 pruebas)$" <<< "$v" && grep -q "^Programa «MCURL»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^MIMG: todo bien (16 pruebas)$" <<< "$v" && grep -q "^Programa «MIMG»: acaba con el código 0, como debe" <<< "$v" && mismas "$MIM" "$v" \
    && { [ -z "$MLB" ] || { [ -n "${SIN_MLIBS:-}" ] && grep -q "^MLIBS: no se corre en este arranque («sinmlibs»)$" <<< "$v"; } || { [ -z "${SIN_MLIBS:-}" ] && grep -q "^MLIBS: todo bien (" <<< "$v" && grep -q "^Programa «MLIBS»: acaba con el código 0, como debe" <<< "$v" && mismas "$MLB" "$v"; }; } \
    && grep -q "^MSKIA: todo bien (20 pruebas)$" <<< "$v" && grep -q "^Programa «MSKIA»: acaba con el código 0, como debe" <<< "$v" && skia_bien "$v" \
    && { [ -z "$MRS" ] || { grep -q "^MRUST: todo bien (" <<< "$v" && grep -q "^Programa «MRUST uno dos»: acaba con el código 0, como debe" <<< "$v" && mismas "$MRS" "$v"; }; } \
    && grep -q "^MAK: todo bien (" <<< "$v" && grep -qE "^Programa «MAK( todas)?»: acaba con el código 0, como debe" <<< "$v" && [ -n "$MAKL" ] && [ -n "$MAKT" ] && { grep -qxF "$MAKL" <<< "$v" || grep -qxF "$MAKT" <<< "$v"; } \
    && [ "$(grep -c "^MRELOJ: todo bien (20 pruebas)$" <<< "$v")" = 2 ] && grep -q "^Programa «MRELOJ»: acaba con el código 0, como debe" <<< "$v" && grep -q "^Programa «MRELOJD»: acaba con el código 0, como debe" <<< "$v" && mismas "$MRL" "$v" \
    && grep -q "^MRELOJ: el vDSO y la hora (dinámico: ld-musl en 0x7f0000000000, el programa en 0x555555554000)$" <<< "$v" \
    && { [ -z "$MCR" ] || { grep -qxF "$MCR" <<< "$v" && grep -q "^Programa «MCRIPTO»: acaba con el código 0, como debe" <<< "$v"; }; } \
    && { [ -z "$MCD" ] || { grep -q "^MCANDADOS: todo bien (50 pruebas)$" <<< "$v" && grep -q "^Programa «MCANDADOS»: acaba con el código 0, como debe" <<< "$v" && mismas "$MCD" "$v"; }; } \
    && grep -qE "^Después de musl: .*; [1-9][0-9]* páginas de la unidad prestadas a los programas, sin copiarlas$" <<< "$v" \
    && grep -q "^  hilos: 200 std::thread, thread_local (200 destruidos), condition_variable, async, promise, timed_mutex$" <<< "$v" \
    && [ "$(grep -cE "^Programa «(MHOLA|MHOLAD|MHOLAP) uno dos»: acaba con el código 0, como debe|^Programa «(MHILOS|MHILOSD|MSENALES|MSENALESD|MPROCESOS|MPROCESOSD|MMAPA|MMAPAD|MCOMUN|MCOMUND)»: acaba con el código 0, como debe|^Programa «LUA /PRUEBA.LUA uno dos»: acaba con el código 0, como debe" <<< "$v")" = 14 ] \
    && grep -q "^Después de musl: 0 procesos, 0 en la tabla, 0 espacios, 0 tablas de programas, 0 tuberías; " <<< "$v" \
    && grep -q "^  la memoria: la de antes; el montón: [0-9]* bloques (los de antes); las pilas: [0-9]* (las de antes)$" <<< "$d" \
    && { [ "${3:-}" != avx ] || { grep -q "^  AVX: sí (xsave, XCR0 = " <<< "$v" && [ "$(grep -c "^  AVX: 8 hilos con ymm0 a ymm7 llenos, cediendo el procesador 40 veces: intactos$" <<< "$v")" = 2 ]; }; } \
    && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"
}
e7_ok() {   # SALIDA N QUÉ [avx]
  local v; v=$(serie "$1")
  if e7_bien "$1" "$2" "${4:-}"; then
    ok "etapa 7 $3: musl (MHOLA estático, dinámico con ld-musl y libsaludo.so, y PIE; MHILOS, MSENALES, MPROCESOS, MMAPA y [K-1] MCOMUN —la memoria compartida anónima tocada después de fork: 39 pruebas—, estáticos y dinámicos), Lua, [etapa 10] C++ (MCXX: 200 hilos, excepciones, flujos, regex; [etapa 10 c] con el compilador cruzado, estático y dinámico, MCXXD) y la letra (MTEXTO: HarfBuzz y FreeType, lo mismo que en Linux) y [etapa 10 b] ICU (MICU: 28 pruebas, lo mismo que en Linux; la zona, Europe/Madrid, por readlink de /etc/localtime) y libcurl (MCURL: 20 pruebas por 127.0.0.1, 16 a la vez con «multi») y [etapa 10 c] IPv6 (MRED6: TCP, UDP e ICMPv6 por ::1, los dos a la vez e IPV6_V6ONLY) y [etapa 10 d] los sockets de Unix (MUNIX: 85 pruebas, SCM_RIGHTS, SCM_CREDENTIALS, memfd, las carreras de H4 y H11, /tmp) y el IPC de Ladybird (MIPC: dos procesos, 60 cuadros por memfd) y [etapa 10 e] las bibliotecas de Ladybird (MIMG: zlib, libpng, libjpeg-turbo y libwebp; MLIBS: 12 más) y Skia (MSKIA: $(grep -o "el camino: [A-Z0-9]*" <<< "$v" | head -1), lo dibujado como en Linux) y AK de Ladybird (MAK: $(grep -o "^  [0-9]* grupos, [0-9]* casos" <<< "$v" | head -1 | sed "s/^  //") de TestAK)$( [ -n "$MRS" ] && echo " y [etapa 10 f] Rust (MRUST: $(grep -o "^MRUST: todo bien ([0-9]* pruebas" <<< "$v" | head -1 | grep -o "[0-9]* pruebas"), lo mismo que en Linux)") y [etapa 10 f] el vDSO (MRELOJ y MRELOJD: $(grep -o "^MRELOJ: en Hispa-64, el vDSO [a-z ]*" <<< "$v" | head -1 | sed "s/^MRELOJ: en Hispa-64, el vDSO //")) y los cerrojos de fcntl y flock (MCANDADOS: 50 pruebas, sqlite con su VFS de Unix)$( [ -n "$MCR" ] && echo " y [etapa 10 i] la WebCrypto (MCRIPTO: $(grep -o '[0-9]* pruebas' <<< "$MCR") con los vectores de las normas, lo mismo que en Linux)"), todo bien; $(grep '^Después de musl:' <<< "$v" | cut -d';' -f2 | sed 's/^ //'); $(grep '^Después de musl:' <<< "$v" | cut -d';' -f3 | sed 's/^ //' | cut -d' ' -f1) páginas prestadas de la unidad$( [ "${4:-}" = avx ] && echo '; los registros de AVX de 8 hilos, intactos')"
  else ko "etapa 7 $3 no dice lo que debe: $(grep -E '^Programa «[ML]|^M[A-Z]*: [0-9]* mal|^LUA:|^Después de musl|^  la memoria|MAL|parado' <<< "$v" | cut -c1-110 | paste -sd '|' | cut -c1-1500)"; fi
}
e3_dice() {   # SALIDA: lo que dice, para cuando sale mal
  serie "$1" | grep -E '^Procesadores|^Hilos|^Reparto|^Dormir|^Suceso|^Despertar|^Semáforos|^Prioridades|^  y, ya|MAL:|parado' | cut -c1-110 | paste -sd '|'
}
# la lista de PCI que da QEMU (info pci, a los 3 s: con los buses de detrás de los
# puentes ya numerados por la BIOS) y la que dice el núcleo, «BB:DD.F VVVV:AAAA»
pci_qemu() {   # opciones de QEMU
  { sleep 3; printf 'info pci\nquit\n'; } | timeout 30 qemu-system-x86_64 -display none -monitor stdio -serial none -nic none "$@" 2> /dev/null | tr -d '\r' \
    | awk '/Bus .*device .*function/ { gsub(/[,:]/, " "); b = $2; d = $4; f = $6 }
           /PCI device/ { split($NF, x, ":"); printf "%02X:%02X.%d %s:%s\n", b, d, f, toupper(x[1]), toupper(x[2]) }' | sort
}
pci_nucleo() { serie "$1" | grep -E '^  [0-9A-F]{2}:[0-9A-F]{2}\.[0-7] [0-9A-F]{4}:[0-9A-F]{4} ' | cut -d' ' -f3,4 | sort; }
pci_igual() {   # SALIDA opciones de QEMU
  local s=$1; shift
  [ -n "$(pci_nucleo "$s")" ] && [ "$(pci_nucleo "$s")" = "$(pci_qemu "$@")" ]
}
# ([Hispa-Servidor] lo libre con 128 MB depende de lo que va en la unidad en
# memoria ($MODS): con PANEL, MTLS y SFTPD (1,8 MB más) queda en unos 58,7 MB;
# por eso 55 o más, y no 60)
# ([sección 77] sin MLIBS: gasta 44 MB y aquí, con 58 MB libres, llegaba a
# quedarse con menos de 5: un pread de sqlite fallaba una vez de cada tantas.
# La memoria apurada la prueba MAPURO, más abajo; MLIBS va en los demás
# arranques, con memoria de sobra, y si su sqlite falla dice su error)
mb1 "apagar sinmlibs" "$T/mb1.txt" 128; c=$?
S=$T/mb1.txt
if [ $c = 85 ] && hay $S "^Hispa-64 0.16.4 ─ Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.$" \
   && hay $S "^Cargador: qemu, multiboot$" && serie $S | grep -qE "^Memoria: (5[5-9]|[6-9][0-9]|1[0-2][0-9]),[0-9] MB libres en [0-9]* trozos \(de 127,4 MB que da el firmware\); [0-9,]* [KM]B usados por el núcleo$" \
   && hay $S "^  sin la identidad de abajo: 1 MB ya no está en las tablas$" && hay $S "los nombres de [0-9]* funciones (HISPA64.SIM)$" \
   && hay $S "^El núcleo, en la mitad alta: 0xFFFFFFFF80100000 (código, de solo leer)" && hay $S "^TSS con pilas propias (IST)" \
   && hay $S "^Páginas: de 4 KB, puesta, leída, quitada y puesta en otro marco (la TLB, al día); de 2 MB, también; de 1 GB, no (el procesador no las tiene)$" \
   && hay $S "^  el código del núcleo, sin escribir: sí; los datos, sin ejecutar: sí; la guarda de la pila, sin poner: sí$" \
   && hay $S "^Montón: 2000 reservas y liberaciones al azar .*, comprobadas; al acabar, 0 en uso y la memoria física, la de antes" \
   && hay $S "^Montón: los sitios de los grandes se vuelven a usar: 1800 bloques .* en sitios ya usados; en la segunda mitad, la zona (.*) crece [0-9]* KB y las tablas de páginas, [01]$" \
   && hay $S "Punto de parada (int3) número 1 .*: atendido, sigue." && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "por multiboot con 128 MB: en la mitad alta, «$(serie $S | grep '^Memoria:')», sin la identidad, las páginas de 4 KB y 2 MB, el montón y «todo en orden» (código 42)"
else ko "por multiboot con 128 MB no dice lo que debe (código $c): $(serie $S | grep -E 'Memoria:|Páginas|Montón|parado' | paste -sd ' ')"; fi
# [etapa 2] lo mismo, con «-machine pc» (i440FX y PIIX4: sin MCFG, PCI por los puertos)
if [ $c = 85 ] && hay $S "^ACPI: 1.0, de «BOCHS » (la RSDP, buscada en la memoria de la BIOS); RSDT en 0x[0-9A-F]*, [0-9]* tablas: FACP APIC HPET .*DSDT (todas con la suma bien)$" \
   && hay $S "^  procesadores (MADT): 1 encendido (APIC 0)$" && hay $S "^  IOAPIC 0 en 0xFEC00000, GSI 0 a 23 (24 entradas, versión 0x20)$" \
   && hay $S "^  IRQ de ISA cambiadas: 0 -> GSI 2;" && hay $S "^  FADT: reloj de ACPI en el puerto 0x608 (24 bits), la SCI en la IRQ 9, .*botón de encendido fijo, apagar (._S5): SLP_TYP 0$" \
   && hay $S "^  HPET en 0xFED00000$" && hay $S "^  sin MCFG: la configuración de PCI, por los puertos 0xCF8 y 0xCFC$" \
   && hay $S "^Reloj: el HPET, a 100,0 MHz, 3 temporizadores, contador de 64 bits$" \
   && hay $S "^  su temporizador: [0-9]* cuentas cada 10 ms (entre 16), medido con el HPET; el tic, 100 por segundo, al vector 0x40$" \
   && tics_bien $S "el HPET" && hay $S "^IOAPIC: el temporizador 0 del HPET, por la GSI 2, al vector 0x3E: 20 de 20 interrupciones (cada 10 ms)$" \
   && hay $S "^Teclado PS/2: la IRQ 1, por la GSI 1, al vector 0x31$" && hay $S "^Botón de encendido: en modo ACPI; la SCI por la GSI 9; pulsarlo apaga el equipo$" \
   && hay $S "^PCI (por los puertos 0xCF8): [0-9]* funciones en los buses 0 a 255$" && hay $S "^Hora (CMOS): [0-3][0-9]/[01][0-9]/20[0-9][0-9] [0-2][0-9]:[0-5][0-9]:[0-5][0-9]$" \
   && pci_igual $S -m 128; then
  ok "etapa 2, por multiboot, «pc»: ACPI 1.0 (la RSDP buscada en la BIOS), la MADT, la FADT, el HPET; «$(serie $S | grep '^Tic:')»; el IOAPIC (el HPET por la GSI 2, 20 de 20), el teclado, el botón; $(pci_nucleo $S | wc -l) funciones de PCI, las mismas que dice QEMU"
else ko "etapa 2 por multiboot («pc») no dice lo que debe: $(serie $S | grep -E '^ACPI|^Tic|^IOAPIC:|^PCI|parado' | paste -sd ' ')"; fi
# [etapa 3] con un procesador: el planificador, los hilos, dormir, las esperas
if e3_bien $S 1; then
  ok "etapa 3 con 1 procesador: «$(serie $S | grep '^Hilos:' | cut -d: -f2 | cut -c1-60)...»; dormir, el suceso, los semáforos y las prioridades, bien"
else ko "etapa 3 con 1 procesador no dice lo que debe: $(e3_dice $S)"; fi
e4_ok $S 1 "por multiboot con 1 procesador («pc», 128 MB)"
SIN_MLIBS=1 e7_ok $S 1 "por multiboot con 1 procesador («pc», 128 MB; sin MLIBS)"
# [sección 77] la memoria apurada (MAPURO sola: «musl=MAPURO»): con 128 MB,
# ocupada hasta dejar 3 MB, ninguna llamada al sistema falla porque lo que
# espera en la cuarentena del montón se devuelve cuando no queda un marco
# libre; y con el núcleo de antes («prueba=cuarentenavieja»), fallan (ENOMEM)
if [ -x "$T/prog/MAPURO" ]; then
  mb1 "apagar sinred musl=MAPURO" "$T/apuro.txt" 128; c=$?
  mb1 "apagar sinred prueba=cuarentenavieja musl=MAPURO" "$T/apurov.txt" 128; cv=$?
  S=$T/apuro.txt
  if [ $c = 85 ] && hay $S "^MAPURO: todo bien (4 pruebas)$" && hay $S "^Programa «MAPURO»: acaba con el código 0, como debe" \
     && hay $S "^  la memoria apurada: [0-9]* MB ocupados hasta dejar 3 MB libres, 8 rondas de 120 vueltas; 2[0-9]* llamadas (pread, pwrite y pread a una página sin poner), 0 fallos, 0 lecturas distintas; " \
     && serie $S | grep -qE "^  sin marcos libres: [1-9][0-9]* veces \(«MAPURO» [1-9][0-9]*\); [1-9][0-9]* arregladas devolviendo lo que esperaba en la cuarentena del montón$" \
     && [ $cv = 87 ] && hay "$T/apurov.txt" "^MAPURO: ronda [0-9]*, vuelta [0-9]*: p\(read\|write\) .*da -1 (errno \(12\|14\|5\): " && hay "$T/apurov.txt" "^  MAL: ninguna llamada falla con la memoria apurada$" \
     && hay "$T/apurov.txt" "^Programa «MAPURO»: acaba con el código 1$"; then
    ok "[sección 77] la memoria apurada (MAPURO, 128 MB): «$(serie $S | grep '^  la memoria apurada:' | sed 's/^  la memoria apurada: //')»; el núcleo: «$(serie $S | grep '^  sin marcos libres:' | sed 's/^  //')»; y con el núcleo de antes («prueba=cuarentenavieja») fallan: «$(serie "$T/apurov.txt" | grep -m1 '^MAPURO: ronda' | cut -c9-)»"
  else ko "[sección 77] la memoria apurada (códigos $c y $cv): $(serie $S | grep -E '^MAPURO|^  MAL|sin marcos|apurada|parado' | head -5 | paste -sd '|' | cut -c1-500) / con el de antes: $(serie "$T/apurov.txt" | grep -E '^MAPURO|^  MAL|sin marcos|parado' | head -4 | paste -sd '|' | cut -c1-400)"; fi
fi
# [sección 77] las líneas de la consola, enteras (MLINEAS sola, KVM, 4
# procesadores): tres hilos de un programa escriben líneas cortas mientras el
# núcleo saca desde otro procesador líneas que tardan 50 ms cada una (por el
# reloj, con la línea a medio escribir); por la serie, ni una partida. Y con
# lo de antes («prueba=consolavieja»: el programa espera la línea del núcleo
# solo 200.000 vueltas de «pause», unos ms con KVM), salen partidas. Solo con
# KVM: emulado, esas 200.000 vueltas duran más que los 50 ms
líneas_dice() {   # SALIDA: «N del núcleo enteras (de L), M del programa enteras (de D), K partidas»
  serie "$1" | awk '
    /^NUCLEO: linea [0-9]+ n+ fin$/ && length($4) == 200 { nu++; next }
    /^MLINEAS: hilo [0-9], linea [0-9]+, entera de principio a fin$/ { pr++; next }
    /^MLINEAS: [0-9]+ lineas escritas$/ { dicho = $2; next }
    /^  las líneas de la consola: [0-9]+ líneas lentas/ { lentas = $6; next }
    /NUCLEO: linea|MLINEAS: hilo|nnnnnnnnnnnnnnnnnnnn|principio a fin/ { rotas++ }
    END { printf "%d del núcleo enteras (de %d), %d del programa enteras (de %d), %d partidas\n", nu, lentas, pr, dicho, rotas }'
}
if [ -x "$T/prog/MLINEAS" ] && [ -w /dev/kvm ]; then
  mb1 "apagar sinred musl=MLINEAS" "$T/lineas.txt" 256 -enable-kvm -cpu host -machine q35 -smp 4; c=$?
  mb1 "apagar sinred prueba=consolavieja musl=MLINEAS" "$T/lineasv.txt" 256 -enable-kvm -cpu host -machine q35 -smp 4; cv=$?
  LD=$(líneas_dice "$T/lineas.txt"); LV=$(líneas_dice "$T/lineasv.txt")
  if [ $c = 85 ] && hay "$T/lineas.txt" "^Programa «MLINEAS»: acaba con el código 0, como debe" \
     && grep -qE "^([2-9][0-9]|[1-9][0-9]{2,}) del núcleo enteras \(de [0-9]+\), ([2-9][0-9]|[1-9][0-9]{2,}) del programa enteras \(de [0-9]+\), 0 partidas$" <<< "$LD" \
     && [ "$(sed -E 's/^([0-9]+) del núcleo enteras \(de ([0-9]+)\), ([0-9]+) del programa enteras \(de ([0-9]+)\).*/\1=\2 \3=\4/' <<< "$LD" | awk '{ split($1, a, "="); split($2, b, "="); print (a[1] == a[2] && b[1] == b[2]) }')" = 1 ] \
     && [ $cv = 85 ] && grep -qE ", [1-9][0-9]* partidas$" <<< "$LV"; then
    ok "[sección 77] las líneas de la consola (MLINEAS, KVM, 4 procesadores; el núcleo saca líneas de 50 ms mientras tres hilos escriben las suyas): $LD; y con lo de antes («prueba=consolavieja»): $LV"
  else ko "[sección 77] las líneas de la consola (códigos $c y $cv): $LD / con lo de antes: $LV"; fi
fi
# ---- [sección 78] quien espera la línea de otro que AVANZA, la espera entera ----
# Las 2.000.000 de vueltas de castel_linea_ini son para el dueño parado; antes
# se gastaban igual con el dueño escribiendo a su paso (y se arrastraban de un
# dueño al siguiente), y el que esperaba seguía sin la línea, a media línea
# de otro: las dos, mezcladas letra a letra (la fila de la hora al suspender).
# (1) En un banco, sin QEMU (banco_linea.sh: las dos rutinas del núcleo, tal
# cual, en un programa de Linux con dos hilos): el que espera a un dueño que
# tarda 240 ms pero avanza vuelve con la línea; con «quieta» (lo de antes),
# sin ella; al dueño parado no se le espera más que antes; un chorro sin fin
# no para a nadie (1024 letras ajenas), ni una letra de tarde en tarde
# (32.000.000 de vueltas en total); la abierta, como estaba.
if command -v gcc > /dev/null; then
  if "$AQUI/banco_linea.sh" "$T/hispa64.asm" "$T/banco" > "$T/banco.txt" 2>&1; then
    ok "[sección 78] la línea de la consola, en el banco (castel_linea_ini y castel_linea_fin del núcleo, en un programa con dos hilos): $(grep '^caso 1' "$T/banco.txt" | sed 's/^caso 1: //; s/; al acabar.*//'); con lo de antes («quieta»): $(grep '^(quieta) caso 1' "$T/banco.txt" | sed 's/^(quieta) caso 1: //; s/; al acabar.*//'); al dueño parado: $(grep '^caso 2' "$T/banco.txt" | sed -E 's/^caso 2: el que espera (vuelve a los [0-9.]+ ms).*/\1, sin ella/'); con un chorro: $(grep '^caso 3' "$T/banco.txt" | sed -E 's/^caso 3: el que espera (vuelve a los [0-9.]+ ms, tras [0-9]+ letras del otro).*/\1/')"
  else ko "[sección 78] la línea de la consola, en el banco: $(tail -1 "$T/banco.txt") | $(grep -E '^(\(quieta\) )?caso [1-4]' "$T/banco.txt" | cut -c1-150 | paste -sd '|')"; fi
fi
# (2) En el núcleo, con KVM y 4 procesadores («prueba=linealenta»): un hilo
# saca 12 líneas de 240 ms (un «escribir», una letra cada 3 ms) y otro las
# suyas, una cada milisegundo: ni una mezclada. Con «prueba=lineaquieta» (lo
# de antes), las del segundo salen en medio de las del primero.
lenta_dice() {   # SALIDA: «L O D R»: las lentas enteras, las del otro enteras, las que el otro dice y las rotas
  serie "$1" | awk -v x="$(printf 'x%.0s' $(seq 80))" '
    $0 ~ ("^LENTA: linea [0-9]+ \\[" x "80\\] fin$") { l++; next }
    /^OTRA: linea [0-9]+ entera fin$/ { o++; next }
    /^  la línea lenta: 12 líneas de 240 ms/ { d = $(NF - 5); next }
    /LENTA: linea|OTRA: linea|xxxx|entera fin/ { r++ }
    END { print l + 0, o + 0, d + 0, r + 0 }'
}
if [ -w /dev/kvm ]; then
  mb1 "apagar sinred prueba=linealenta" "$T/lenta.txt" 256 -enable-kvm -cpu host -machine q35 -smp 4; c=$?
  mb1 "apagar sinred prueba=lineaquieta prueba=linealenta" "$T/lentaq.txt" 256 -enable-kvm -cpu host -machine q35 -smp 4; cv=$?
  LL=$(lenta_dice "$T/lenta.txt"); LQ=$(lenta_dice "$T/lentaq.txt")
  # shellcheck disable=SC2086
  set -- $LL; l1=$1; o1=$2; d1=$3; r1=$4
  # shellcheck disable=SC2086
  set -- $LQ; rq=$4
  if [ $c = 85 ] && [ "$l1" = 12 ] && [ "$d1" -ge 6 ] && [ "$o1" = "$d1" ] && [ "$r1" = 0 ] && [ $cv = 85 ] && [ "$rq" -gt 0 ]; then
    ok "[sección 78] la línea que tarda pero avanza (KVM, 4 procesadores; 12 líneas de 240 ms de un hilo, con una letra cada 3 ms, y las de otro mientras): las 12 enteras y las $o1 del otro, también; ninguna mezclada; con «prueba=lineaquieta» (lo de antes: a las 2.000.000 de vueltas se sigue sin la línea): $rq mezcladas"
  else ko "[sección 78] la línea que tarda pero avanza (códigos $c y $cv): lentas enteras, del otro enteras, las que dice y rotas: $LL / con «prueba=lineaquieta»: $LQ"; fi
fi
# [sección 77] la línea de la consola tiene dueño hasta su salto de línea: las
# líneas hechas a trozos (la del núcleo, con cuatro «escribir»; las de un
# programa, con tres «write») no salen mezcladas. Con dos mutantes, que sí:
# «prueba=lineavieja» (la línea se suelta al acabar cada escribir y cada
# write, como antes) y «prueba=lineadentro» (el write que espera la línea de
# otro la espera con el mutex de la consola tomado: el dueño no puede acabar
# la suya y se la quitan al pasar el tope). Con 4 procesadores, emulado y con KVM.
trozos_dice() {   # SALIDA: «N del núcleo enteras (de L), M del programa enteras (de D), K partidas»
  serie "$1" | awk '
    /^NUCLEO: trozos [0-9]+ \[uno\] \[dos\] \[tres\] fin$/ { nu++; next }
    /^MTROZOS: hilo [0-9], \[linea [0-9]+\] \[hecha a trozos\] fin$/ { pr++; next }
    /^MLINEAS: [0-9]+ lineas escritas$/ { dicho = $2; next }
    /^  las líneas de la consola: [0-9]+ líneas a trozos/ { lentas = $6; next }
    /NUCLEO: trozos|MTROZOS: hilo|\[uno\]|\[dos\]|\[tres\]|\[linea [0-9]+\]|\[hecha a trozos\]/ { rotas++ }
    END { printf "%d del núcleo enteras (de %d), %d del programa enteras (de %d), %d partidas\n", nu, lentas, pr, dicho, rotas }'
}
trozos_bien() {   # LO QUE DICE trozos_dice: de las dos, 20 o más, todas, y ni una partida
  grep -qE "^([2-9][0-9]|[1-9][0-9]{2,}) del núcleo enteras \(de [0-9]+\), ([2-9][0-9]|[1-9][0-9]{2,}) del programa enteras \(de [0-9]+\), 0 partidas$" <<< "$1" \
    && [ "$(sed -E 's/^([0-9]+) del núcleo enteras \(de ([0-9]+)\), ([0-9]+) del programa enteras \(de ([0-9]+)\).*/\1 \2 \3 \4/' <<< "$1" | awk '{ print ($1 == $2 && $3 == $4) }')" = 1 ]
}
if [ -x "$T/prog/MLINEAS" ]; then
  for modo in emulado KVM; do
    if [ $modo = KVM ]; then [ -w /dev/kvm ] || continue; OTR="-enable-kvm -cpu host"; else OTR=""; fi
    # shellcheck disable=SC2086
    mb1 "apagar sinred musl=MLINEAS+trozos" "$T/trozos.txt" 256 $OTR -machine q35 -smp 4; c=$?
    # shellcheck disable=SC2086
    mb1 "apagar sinred prueba=lineavieja musl=MLINEAS+trozos" "$T/trozosv.txt" 256 $OTR -machine q35 -smp 4; cv=$?
    # shellcheck disable=SC2086
    mb1 "apagar sinred prueba=lineadentro musl=MLINEAS+trozos" "$T/trozosd.txt" 256 $OTR -machine q35 -smp 4; cd_=$?
    LD=$(trozos_dice "$T/trozos.txt"); LV=$(trozos_dice "$T/trozosv.txt"); LM=$(trozos_dice "$T/trozosd.txt")
    if [ $c = 85 ] && hay "$T/trozos.txt" "^Programa «MLINEAS trozos»: acaba con el código 0, como debe" && trozos_bien "$LD" \
       && [ $cv = 85 ] && grep -qE ", [1-9][0-9]* partidas$" <<< "$LV" && [ $cd_ = 85 ] && grep -qE ", [1-9][0-9]* partidas$" <<< "$LM"; then
      ok "[sección 77] las líneas hechas a trozos ($modo, 4 procesadores; el núcleo hace las suyas con cuatro «escribir» mientras tres hilos hacen las suyas con tres «write»): $LD; con «prueba=lineavieja» (la línea se suelta en cada trozo): $LV; con «prueba=lineadentro» (se espera con el mutex de la consola tomado): $LM"
    else ko "[sección 77] las líneas hechas a trozos ($modo; códigos $c, $cv y $cd_): $LD / con «lineavieja»: $LV / con «lineadentro»: $LM"; fi
  done
  # [junta 3, C-1] la línea «eterna»: un programa que no acaba su línea nunca (un
  # punto cada 2 ms, 3 s) no hace esperar al núcleo su plazo entero en cada
  # línea suya: el núcleo, mientras, saca una línea entera cada 2 ms y dice
  # cuántas ha podido. Con «prueba=lineaeterna» (sin los frenos), muchas menos.
  eterna_dice() {   # SALIDA: «N D V»: las líneas del núcleo que han salido enteras, las que dice haber sacado y los avisos del vigilante
    serie "$1" | awk '/^NUCLEO: aparte [0-9]+ fin$/ { n++ } /^  las líneas de la consola: [0-9]+ líneas del núcleo mientras/ { d = $6 } /El vigilante: el procesador/ { v++ } END { print n + 0, d + 0, v + 0 }'
  }
  # (todas las del núcleo, enteras; si el anfitrión deja a la máquina sin su
  # hilo, el vigilante lo dice desde una interrupción, sin esperar la línea,
  # y puede partir una por aviso: se descuentan)
  eterna_bien() { set -- $1; [ "$2" -gt 0 ] && [ "$1" -le "$2" ] && [ "$1" -ge $(($2 - $3)) ]; }
  if [ -w /dev/kvm ]; then OTR="-enable-kvm -cpu host"; modo=KVM; else OTR=""; modo=emulado; fi
  # shellcheck disable=SC2086
  mb1 "apagar sinred musl=MLINEAS+eterna" "$T/eterna.txt" 256 $OTR -machine q35 -smp 4; c=$?
  # shellcheck disable=SC2086
  mb1 "apagar sinred prueba=lineaeterna musl=MLINEAS+eterna" "$T/eternav.txt" 256 $OTR -machine q35 -smp 4; cv=$?
  EB=$(eterna_dice "$T/eterna.txt"); EV=$(eterna_dice "$T/eternav.txt")
  if [ $c = 85 ] && [ $cv = 85 ] && hay "$T/eterna.txt" "^Programa «MLINEAS eterna»: acaba con el código 0, como debe" \
     && eterna_bien "$EB" && [ "${EV#* }" != "0 0" ] && [ "${EB%% *}" -ge $((${EV%% *} * 4)) ]; then
    ok "[junta 3, C-1] la línea que un programa no acaba nunca ($modo, 4 procesadores; un punto cada 2 ms, 3 s): el núcleo saca mientras ${EB%% *} líneas enteras (enteras, las que dice y avisos del vigilante: $EB); con «prueba=lineaeterna» (sin los frenos: espera su plazo entero en cada una), ${EV%% *} ($EV)"
  else ko "[junta 3, C-1] la línea que un programa no acaba nunca ($modo; códigos $c y $cv): del núcleo (enteras, las que dice y avisos del vigilante), «$EB»; con «lineaeterna», «$EV» (tienen que ser, como poco, cuatro veces menos, y todas enteras)"; fi
fi
# [sección 77] un fallo con la línea de la consola tomada por un procesador que
# se ha parado (las interrupciones quitadas y a dar vueltas): con la línea
# abierta (1: acabó su «escribir» sin salto de línea) o dentro de su «escribir»
# (2). Se explica entero y enseguida; con «prueba=lineasintope» (esperar la
# línea sin tope), no llega a salir.
for k in 1 2; do
  t0=$(date +%s)
  mb1 "apagar sinmedir sinpruebas prueba=lineamuerta$k" "$T/muerta$k.txt" 256 -machine q35 -smp 2; c=$?
  t1=$(date +%s); S=$T/muerta$k.txt
  rm -f "$T/muerta${k}v.txt"
  timeout 40 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "apagar sinmedir sinpruebas prueba=lineamuerta$k prueba=lineasintope" -display none \
    -serial file:"$T/muerta${k}v.txt" -monitor none $DBG -no-reboot -nic none -m 256 -machine q35 -smp 2 > /dev/null 2>&1; cv=$?
  if [ $c = 199 ] && hay $S "^LINEA MUERTA: " && hay $S "^\*\*\* Hispa-64 se ha parado: excepción 14 \*\*\*$" \
     && hay $S "^Al leer de 0x0000500000000000: la página no está (desde el núcleo).$" && hay $S "^En la función PrSmp64.pánico+" \
     && [ "$(serie $S | grep -c 'se ha parado:')" = 1 ] && [ $((t1 - t0)) -lt 30 ] \
     && [ $cv = 124 ] && hay "$T/muerta${k}v.txt" "^LINEA MUERTA: " && ! hay "$T/muerta${k}v.txt" "la página no está"; then
    ok "[sección 77] prueba=lineamuerta$k: con el dueño de la línea parado ($([ $k = 1 ] && echo "la línea abierta" || echo "dentro de su escribir")), el fallo de página de otro procesador se explica entero (en $((t1 - t0)) s); con «prueba=lineasintope», no llega a salir (QEMU cortado a los 40 s)"
  else ko "[sección 77] prueba=lineamuerta$k (código $c en $((t1 - t0)) s; con «lineasintope», $cv): $(serie $S | tail -8 | paste -sd '|' | cut -c1-400) / $(serie "$T/muerta${k}v.txt" | tail -3 | paste -sd '|' | cut -c1-200)"; fi
done
# con «q35», 4 procesadores y un puerto PCIe con un xHCI detrás (el bus 1)
PCIQ="-machine q35 -smp 4 -device pcie-root-port,id=rp1,bus=pcie.0,chassis=1 -device qemu-xhci,bus=rp1"
# shellcheck disable=SC2086
mb1 apagar "$T/q35.txt" 256 $PCIQ; c=$?
S=$T/q35.txt
# shellcheck disable=SC2086
if [ $c = 85 ] && hay $S "^  procesadores (MADT): 4 encendidos (APIC 0, 1, 2, 3)$" && hay $S "^  MCFG: PCIe por ECAM en 0xB0000000, segmento 0, buses 0 a 255$" \
   && hay $S "^  FADT: .*8042: sí" && tics_bien $S "el HPET" && hay $S "^IOAPIC: el temporizador 0 del HPET, por la GSI 1[6-9], al vector 0x3E: 20 de 20 interrupciones (cada 10 ms)$" \
   && hay $S "^PCI (PCIe, por ECAM): [0-9]* funciones en los buses 0 a 255, 1 puentes$" && hay $S "^  01:00.0 1B36:000D bus serie: USB 3 (xHCI)" \
   && hay $S "^      BAR0 0x[0-9A-F]*, 16 KB de memoria de 64 bits$" && pci_igual $S -m 256 $PCIQ && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 2, por multiboot, «q35» con 4 procesadores: la MADT con 4, PCIe por ECAM, $(pci_nucleo $S | wc -l) funciones (el puente y el xHCI del bus 1, con su BAR de 64 bits), las mismas que dice QEMU; «$(serie $S | grep '^Tic:')»"
else ko "etapa 2 con «q35» y 4 procesadores no dice lo que debe (código $c): $(serie $S | grep -E 'MADT|^Tic|^IOAPIC:|^PCI|parado' | paste -sd ' ')"; diff <(pci_nucleo $S) <(pci_qemu -m 256 $PCIQ) | head -5 | sed 's/^/        /'; fi
if e3_bien $S 4 && hay $S "^  con INIT-SIPI-SIPI y el trampolín en 0x[0-9A-F]* (16, 32 y 64 bits)"; then
  ok "etapa 3 con 4 procesadores (q35): «$(serie $S | grep '^Procesadores:')»; los 100 hilos, el número exacto; «$(serie $S | grep '^Reparto:' | cut -d: -f2- | cut -c1-80)»; la TLB de los demás, vaciada con un IPI"
else ko "etapa 3 con 4 procesadores (q35) no dice lo que debe: $(e3_dice $S)"; fi
e4_ok $S 4 "por multiboot con 4 procesadores (q35)"
e7_ok $S 4 "por multiboot con 4 procesadores (q35)"
# [etapa 10 f] el reloj del núcleo con el TSC (el de QEMU sin KVM: lo saca del
# reloj del anfitrión, el mismo para todos; probado entre los 4: no va hacia
# atrás de uno a otro) y el vDSO con él (MRELOJ y MRELOJD, sin llamar al sistema)
if hay $S "^  el reloj del núcleo: el TSC (de QEMU sin KVM, sin ir hacia atrás de un procesador a otro: 3 pruebas de 4000 vueltas por cada uno)$" \
   && hay $S "^  el azar: ChaCha20 (el bloque, como el del RFC 8439) con " \
   && [ "$(serie $S | grep -c "^MRELOJ: en Hispa-64, el vDSO con el TSC, sin llamar al sistema; ")" = 2 ]; then
  ok "[etapa 10 f] el reloj del núcleo con el TSC (QEMU sin KVM, 4 procesadores: no va hacia atrás de uno a otro) y el vDSO con él: MRELOJ y MRELOJD sin llamar al sistema ($(serie $S | grep -o 'una lectura, [0-9]* ns por musl y [0-9]* ns por la llamada al sistema' | head -1)); getrandom con ChaCha20 en ensamblador (el bloque del RFC 8439)"
else ko "[etapa 10 f] el reloj del núcleo o el vDSO no van con el TSC: $(serie $S | grep -E '^  TSC:|reloj del núcleo|^MRELOJ: en' | paste -sd '|')"; fi
# sin HPET: el reloj de ACPI y, para el IOAPIC, el 8254
for m in pc q35; do
  mb1 "apagar sinmusl" "$T/sinhpet-$m.txt" 256 -machine $m,hpet=off -smp 4; c=$?
  S=$T/sinhpet-$m.txt
  if [ $c = 85 ] && hay $S "^  sin HPET$" && hay $S "^Reloj: el reloj de ACPI (sin HPET), a 3,579 MHz$" \
     && hay $S "^  su temporizador: [0-9]* cuentas cada 10 ms (entre 16), medido con el reloj de ACPI; el tic, 100 por segundo, al vector 0x40$" \
     && tics_bien $S "el reloj de ACPI" && entre $S "^IOAPIC: el canal 0 del 8254, por la GSI 2, al vector 0x3E: " 17 23 \
     && hay $S "^  procesadores (MADT): 4 encendidos" && e3_bien $S 4; then
    ok "etapa 2 sin HPET («$m,hpet=off», 4 procesadores): el reloj de ACPI; «$(serie $S | grep '^Tic:')»; «$(serie $S | grep '^IOAPIC:' | cut -d: -f2-)»; y la etapa 3 con el reloj de ACPI (con cerrojo) en los 4"
  else ko "etapa 2 sin HPET («$m») no dice lo que debe (código $c): $(serie $S | grep -E '^Reloj|^Tic|^IOAPIC:|parado' | paste -sd ' ') $(e3_dice $S)"; fi
done
# [etapa 3] con 8 procesadores y «-cpu max»; con 2 y «-machine pc»; mwait; sinsmp
mb1 apagar "$T/smp8.txt" 512 -machine q35 -smp 8 -cpu max; c=$?
S=$T/smp8.txt
if [ $c = 85 ] && e3_bien $S 8 && hay $S "^Procesadores: 8 en marcha (APIC 0, 1, 2, 3, 4, 5, 6, 7)$"; then
  ok "etapa 3 con 8 procesadores y -cpu max: «$(serie $S | grep '^Reparto:' | cut -d: -f2- | cut -c1-110)»; «$(serie $S | grep '^Hilos:' | grep -o 'en [0-9]* ms')»; «$(serie $S | grep '^Dormir:' | grep -o 'el que más se pasa, [0-9,]* ms')»"
else ko "etapa 3 con 8 procesadores no dice lo que debe (código $c): $(e3_dice $S)"; fi
if e4_bien $S 8 && hay $S "^  SMEP: sí; SMAP: sí; UMIP: sí; PCID: "; then e4_ok $S 8 "con 8 procesadores y -cpu max (SMEP, SMAP y UMIP)"
else ko "etapa 4 con -cpu max no dice lo que debe: $(serie $S | grep SMEP) $(e4_dice $S)"; fi
e7_ok $S 8 "con 8 procesadores y -cpu max (AVX con xsave)" avx
mb1 "apagar sinmusl" "$T/smp2.txt" 256 -machine pc -smp 2; c=$?
S=$T/smp2.txt
if [ $c = 85 ] && e3_bien $S 2 && hay $S "^  quitada sin avisar y puesta en otro marco (con 0x2222): el 1 "; then
  ok "etapa 3 con 2 procesadores («pc»): $(serie $S | grep '^  quitada sin avisar' | sed 's/.*: el 1/sin avisar, el 1/'); con aviso, le falla"
else ko "etapa 3 con 2 procesadores («pc») no dice lo que debe (código $c): $(e3_dice $S)"; fi
e4_ok $S 2 "por multiboot con 2 procesadores («pc»)"
mb1 "apagar ocioso=mwait sinmusl" "$T/mwait.txt" 256 -machine q35 -smp 4 -cpu max; c=$?
S=$T/mwait.txt
if [ $c = 85 ] && e3_bien $S 4 && hay $S "la tarea ociosa, con mwait, FORZADO (ocioso=mwait)$"; then
  ok "ocioso=mwait con -cpu max y 4 procesadores: la tarea ociosa con monitor/mwait, y todo igual"
else ko "ocioso=mwait no sale (código $c): $(serie $S | grep -E '^Planificador' | cut -c1-120) $(e3_dice $S)"; fi
mb1 "apagar sinpruebas sinsmp" "$T/sinsmp.txt" 256 -machine q35 -smp 4; c=$?
if [ $c = 85 ] && hay "$T/sinsmp.txt" "^Procesadores: 1 en marcha (APIC 0) (sinsmp: los demás, apagados)$" && hay "$T/sinsmp.txt" "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "sinsmp: con 4 en la MADT, solo el que arranca (los demás, apagados)"
else ko "sinsmp no sale (código $c): $(serie "$T/sinsmp.txt" | grep -E '^Procesadores|parado' | paste -sd ' ')"; fi
# [0.13.3] el cuelgue de VirtualBox con 4 procesadores (sección 36). En
# VirtualBox (el OEM de las tablas de ACPI, «VBOX»: x-oem-id de QEMU) el
# último procesador se queda sin hilos; con vbox=todos, no
for n in 4 2; do
  mb1 "apagar sinmusl" "$T/vbox$n.txt" 256 -machine q35,x-oem-id=VBOX -smp $n; c=$?
  S=$T/vbox$n.txt; u=$((n - 1))
  if [ $c = 85 ] && hay $S "^ACPI: .* de «VBOX" && hay $S "^  VirtualBox: el último procesador (el $u) se queda sin hilos" \
     && hay $S "^Reparto: .* $u: 0 % (todos han trabajado)$" && hay $S "^Prioridades: en el procesador $((u - 1))," \
     && hay $S "^Despertar en bucle: .* en el procesador $((u - 1)): despierta 1000 veces" \
     && ! hay $S "MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
    ok "[0.13.3] en VirtualBox (ACPI de «VBOX»), con $n procesadores: el último (el $u) se queda sin hilos (0 % del reparto) y las pruebas de los hilos pasan en los demás"
  else ko "[0.13.3] VirtualBox con $n procesadores no sale (código $c): $(serie $S | grep -E '^  VirtualBox|^Reparto|MAL|parado' | cut -c1-160 | paste -sd ' ')"; fi
done
mb1 "apagar sinmusl vbox=todos" "$T/vboxt.txt" 256 -machine q35,x-oem-id=VBOX -smp 4; c=$?
S=$T/vboxt.txt
if [ $c = 85 ] && hay $S "^  VirtualBox: todos los procesadores llevan hilos (vbox=todos)$" && hay $S "^Prioridades: en el procesador 3," && ! hay $S "MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "[0.13.3] vbox=todos: en VirtualBox, todos los procesadores con hilos"
else ko "[0.13.3] vbox=todos no sale (código $c): $(serie $S | grep -E '^  VirtualBox|MAL|parado' | cut -c1-160 | paste -sd ' ')"; fi
# el temporizador de los demás procesadores (ticap) o del que arranca (tic0),
# tapado: otro lo ve (100 ms), le avisa (el socorro) y se pone otra vez
for p in ticap:3 tic0:1; do
  q=${p%%:*}; k=${p##*:}
  mb1 "apagar sinmusl prueba=$q" "$T/$q.txt" 256 -machine q35 -smp 4; c=$?
  S=$T/$q.txt
  nv=$(serie $S | grep -c "^(El vigilante: al procesador [0-3] no le llega su tic desde hace [0-9]* ms; su temporizador: tapado. Otro procesador le ha avisado: se pone otra vez.)$")
  if [ $c = 85 ] && hay $S "temporizadores tapados por la prueba: $k); " && [ "$nv" -ge 1 ] \
     && [ "$(serie $S | grep -o '^Vigilante \[0.13.3\]: [0-9]* socorros (un tic que no llegaba: [0-9]*' | grep -o '[0-9]*$')" -ge $k ] \
     && ! hay $S "MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
    ok "[0.13.3] prueba=$q: $k temporizadores tapados; otro procesador lo ve, avisa (el socorro) y se ponen otra vez ($nv dichos): las pruebas de los hilos, bien"
  else ko "[0.13.3] prueba=$q no sale (código $c): $(serie $S | grep -E 'igilante|MAL|parado' | cut -c1-200 | paste -sd ' ')"; fi
done
# lo mismo al final del arranque, con todo puesto (el vector del socorro no es de nadie más)
mb1 "apagar sinmusl sinred prueba=ticfin" "$T/ticfin.txt" 256 -machine q35 -smp 4; c=$?
S=$T/ticfin.txt
if [ $c = 85 ] && hay $S "^prueba=ticfin: 3 temporizadores tapados al final del arranque; puestos otra vez por el socorro: [3-9]" && ! hay $S "MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "[0.13.3] prueba=ticfin: 3 temporizadores tapados al final del arranque (con Suspende64 ya puesto): el socorro los pone otra vez"
else ko "[0.13.3] prueba=ticfin no sale (código $c): $(serie $S | grep -E 'ticfin|igilante|MAL|parado' | cut -c1-200 | paste -sd ' ')"; fi
# uno de cada tres avisos de replanificar, perdido
mb1 "apagar sinmusl prueba=sinipi" "$T/sinipi.txt" 256 -machine q35 -smp 4; c=$?
S=$T/sinipi.txt
if [ $c = 85 ] && hay $S "prueba=sinipi: [1-9][0-9]* tirados); " && ! hay $S "MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "[0.13.3] prueba=sinipi: con uno de cada tres avisos de replanificar perdido ($(serie $S | grep -o 'prueba=sinipi: [0-9]* tirados')), las pruebas de los hilos, bien"
else ko "[0.13.3] prueba=sinipi no sale (código $c): $(serie $S | grep -E 'igilante|avisos de|MAL|parado' | cut -c1-200 | paste -sd ' ')"; fi
# el TSC de un procesador, 3 s por detrás: el vigilante lo ve y el reloj deja el TSC
mb1 "apagar sinmusl reloj=tsc prueba=tscdesfase" "$T/tscdes.txt" 256 -machine q35 -smp 4; c=$?
S=$T/tscdes.txt
if [ $c = 85 ] && hay $S "^(El vigilante: el procesador 3 lee la hora [0-9]* us por detrás de la que ya ha leído otro: su TSC no va como el de los demás; el reloj del núcleo deja el TSC.)$" \
   && hay $S "^prueba=tscdesfase: .* el reloj del núcleo, ahora: el de siempre (ha dejado el TSC)$" && ! hay $S "MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "[0.13.3] prueba=tscdesfase: el TSC de un procesador 3 s por detrás: el vigilante lo dice, el reloj del núcleo deja el TSC y las pruebas de los hilos, bien"
else ko "[0.13.3] prueba=tscdesfase no sale (código $c): $(serie $S | grep -E 'igilante|tscdesfase|MAL|parado' | cut -c1-200 | paste -sd ' ')"; fi
# el teclado (las teclas, desde el monitor de QEMU), el botón de encendido y apagar por ACPI
con_monitor() {   # PRUEBA SALIDA ESPERA ORDEN... (las órdenes, al ver ESPERA por el puerto serie)
  local p=$1 s=$2 e=$3 q c; shift 3
  rm -f "$s" "$T/mon2.sock"
  timeout 60 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "apagar sinmedir sinpruebas prueba=$p" -display none -serial file:"$s" \
    -monitor unix:"$T/mon2.sock",server,nowait $DBG -no-reboot -nic none -m 128 -machine q35 > /dev/null 2>&1 &
  q=$!
  for _ in $(seq 1 150); do grep -q "$e" "$s" 2> /dev/null && break; sleep 0.2; done
  for o in "$@"; do python3 -I "$AQUI/pantallazo.py" orden "$T/mon2.sock" "$o" 2> /dev/null; done
  wait $q; c=$?
  return $c
}
con_monitor teclado "$T/teclado.txt" "esperando teclas" "sendkey a" "sendkey b"; c=$?
if [ $c = 85 ] && [ "$(serie "$T/teclado.txt" | grep '^Tecla: ' | paste -sd ' ')" = "Tecla: código 0x1E (pulsada) Tecla: código 0x9E (soltada) Tecla: código 0x30 (pulsada) Tecla: código 0xB0 (soltada)" ]; then
  ok "prueba=teclado: las teclas «a» y «b» del monitor de QEMU llegan por el IOAPIC (la IRQ 1): 0x1E, 0x9E, 0x30, 0xB0"
else ko "prueba=teclado no recibe las teclas (código $c): $(serie "$T/teclado.txt" | grep -E 'Tecla|Teclado' | paste -sd ' ')"; fi
con_monitor boton "$T/boton.txt" "esperando el bot" system_powerdown; c=$?
if [ $c = 0 ] && hay "$T/boton.txt" "^Botón de encendido pulsado: se apaga el equipo (ACPI, S5).$" && ! hay "$T/boton.txt" "No se ha podido apagar"; then
  ok "prueba=boton: el botón de encendido (system_powerdown) llega por la SCI y apaga el equipo por ACPI (QEMU acaba con 0)"
else ko "prueba=boton no apaga (código $c): $(serie "$T/boton.txt" | tail -3 | paste -sd ' ')"; fi
mb1 "apagar sinmedir sinpruebas sinacpica prueba=acpiapagar" "$T/acpiapagar.txt" 128; c=$?
if [ $c = 0 ] && hay "$T/acpiapagar.txt" "^Prueba: apagar por ACPI (S5, SLP_TYP 0)...$" && ! hay "$T/acpiapagar.txt" "No se ha podido apagar"; then
  ok "prueba=acpiapagar (sinacpica): apaga por ACPI (\\_S5 de la DSDT, PM1a_CNT)"
else ko "prueba=acpiapagar no apaga (código $c): $(serie "$T/acpiapagar.txt" | tail -3 | paste -sd ' ')"; fi
# [etapa 11 b] y por ACPICA: _PTS(5), \_S5 evaluado y SLP_EN (AcpiEnterSleepState)
mb1 "apagar sinmedir sinpruebas acpi=registro prueba=acpiapagar" "$T/acpiapagar2.txt" 128; c=$?
if [ $c = 0 ] && hay "$T/acpiapagar2.txt" "^Apagar: por ACPICA (_PTS(5), \\\\_S5 y SLP_EN)$" \
   && hay "$T/acpiapagar2.txt" "^ACPI: apagar: _PTS(5) y lo de antes (AcpiEnterSleepStatePrep): AE_OK" && ! hay "$T/acpiapagar2.txt" "No se ha podido apagar"; then
  ok "etapa 11 b, apagar por ACPICA: _PTS(5) y \\_S5 evaluados, SLP_TYP y SLP_EN (QEMU acaba con 0)"
else ko "etapa 11 b, apagar por ACPICA no apaga (código $c): $(serie "$T/acpiapagar2.txt" | grep -E 'Apagar|ACPI: apagar|ACPICA' | tail -4 | paste -sd '|')"; fi
# [etapa 11 b] ACPICA: la batería de mentira (tests/acpi/bateria-qemu.aml: sus métodos leen la CMOS,
# que cambia la prueba) y el brillo de mentira (brillo-qemu.aml), en «pc» y en q35
A11="$(dirname "$C")/tests/acpi"
for maq in pc q35; do
  mb1 "apagar sinmusl sinred acpi=registro prueba=acpica" "$T/acpica-$maq.txt" 256 -machine $maq -smp 2 \
    -acpitable file="$A11/bateria-qemu.aml" -acpitable file="$A11/brillo-qemu.aml" -acpitable file="$A11/tapa-qemu.aml"; c=$?
  S=$T/acpica-$maq.txt
  if [ $c = 85 ] && hay $S "^ACPICA: ACPICA64.BIN, [0-9]* KB (" && hay $S "^ACPICA: en marcha ([0-9]* KB de su montón; 0 avisos o errores de ACPICA); \\\\_S5 ([0-9]*, [0-9]*); el brillo, \\\\_SB_.HLCD (50 %)$" \
     && hay $S "^Batería 1: \\\\_SB_.HBAT$" && hay $S "^Adaptador de corriente: \\\\_SB_.HACA$" \
     && hay $S "^Prueba de ACPICA: la batería al 73 % y con el cable (CMOS 60h y 61h): 1 puesta(s), al 73 %, 3650 de 5000 mAh (de fábrica 7350), con el cable, cargando, 312 ciclos$" \
     && hay $S "^  y al 41 % sin el cable: 1 puesta(s), al 41 %, 2050 de 5000 mAh (de fábrica 7350), sin el cable" \
     && hay $S "^  y quitada: 0 baterías puestas$" \
     && hay $S "^Prueba de ACPICA: el brillo, \\\\_SB_.HLCD, 10 niveles: a 30 % (_BCM) y leído (_BQC): 30; pedido el 77 %: 80 (el nivel de _BCL más cercano)$" \
     && hay $S "^Prueba de ACPICA: Fn y subir el brillo (Notify 86h): al 90 %; dos veces Fn y bajar (87h): al 70 %$" \
     && hay $S "^  la tapa: \\\\_SB_.HTAP, abierta$" && hay $S "^Tapa: cerrada" && hay $S "^Tapa: abierta$" \
     && hay $S "^Prueba de ACPICA: la tapa, \\\\_SB_.HTAP: cerrada (Notify 80h, _LID = 0); abierta (_LID = 1)$" \
     && ! hay $S "  MAL:" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
    ok "etapa 11 b, ACPICA en «$maq»: las tablas y el espacio de nombres, la batería de mentira por _BIF, _BIX y _BST (73 % cargando, 41 % sin el cable, quitada) y el adaptador (_PSR); el brillo por _BCL, _BCM y _BQC; [etapa 11 a] las teclas del brillo (Notify 86h y 87h: al 90 % y al 70 %) y la tapa (tapa-qemu.aml: Notify 80h y _LID, cerrada y abierta; «$(serie $S | grep '^Tapa: cerrada' | head -1)»); $(serie $S | grep -o '[0-9]* KB de su montón')"
  else ko "etapa 11 b, ACPICA en «$maq» no sale (código $c): $(serie $S | grep -E '^ACPICA|^Prueba de ACPICA|^  y |MAL|parado|ACPI: falla' | head -8 | cut -c1-140 | paste -sd '|')"; fi
done
# [etapa 11 a] la batería baja: al 9 % sin el cable, el aviso; al 2 %, se apaga
# en orden (sin «apagar»: con el intérprete en marcha, como el botón; QEMU
# acaba con 0 por \_S5); y /dev/energia (MENERGIA: lo que dice, y el brillo
# puesto por él)
mb1 "sinmusl sinred prueba=bateriabaja" "$T/batbaja.txt" 256 -machine q35 -smp 2 \
  -acpitable file="$A11/bateria-qemu.aml" -acpitable file="$A11/brillo-qemu.aml" -acpitable file="$A11/tapa-qemu.aml"; c=$?
S=$T/batbaja.txt
if [ $c = 0 ] && hay $S "Batería: al 9 % y sin el cable: queda poca (el escritorio lo avisa)$" && hay $S "^Prueba de la batería baja: al 9 % sin el cable: aviso 1$" \
   && hay $S "^Batería: al 2 % y sin el cable: se apaga el equipo en orden (antes de que se apague solo)$" && hay $S "^Prueba de la batería baja: al 2 %: aviso 2$" \
   && hay $S "^Apagar: por ACPICA" && ! hay $S "  MAL:"; then
  ok "[etapa 11 a] la batería baja: al 9 % sin el cable, el aviso; al 2 %, «se apaga el equipo en orden» (como el botón: los discos vaciados y \\_S5; QEMU acaba con 0)"
else ko "[etapa 11 a] la batería baja no sale (código $c): $(serie $S | grep -E '^Batería|^Prueba de la bat|^Apagar|MAL|parado' | head -8 | cut -c1-140 | paste -sd '|')"; fi
mb1 "apagar sinred" "$T/energia.txt" 512 -machine q35 -smp 2 \
  -acpitable file="$A11/bateria-qemu.aml" -acpitable file="$A11/brillo-qemu.aml" -acpitable file="$A11/tapa-qemu.aml"; c=$?
S=$T/energia.txt
if [ $c = 85 ] && hay $S "^MENERGIA: /dev/energia: baterias=[01] bateria=-\?[0-9]* cable=-\?[01] cargando=[01] minutos=-\?[0-9]* aviso=0 tapa=1 brillo=50 suspender=[01]$" \
   && hay $S "^MENERGIA: brillo=30 escrito; leído: 30$" && hay $S "^MENERGIA: todo bien (" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "[etapa 11 a] /dev/energia (MENERGIA): «$(serie $S | grep '^MENERGIA: /dev/energia' | cut -c25-)»; el brillo puesto desde un programa (30 %)"
else ko "[etapa 11 a] /dev/energia no sale (código $c): $(serie $S | grep -E '^MENERGIA|MAL|parado' | head -6 | cut -c1-160 | paste -sd '|')"; fi
mb1 "apagar sinmusl" "$T/mb3g.txt" 3G -cpu max; c=$?
S=$T/mb3g.txt
if [ $c = 85 ] && hay $S "^Memoria: 2,9 GB libres" && hay $S "en páginas de 1 GB: [1-9]" && hay $S "; de 1 GB, también$" \
   && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "por multiboot con 3 GB y -cpu max: «$(serie $S | grep '^Memoria:' | cut -d';' -f1)»; el mapa directo con páginas de 1 GB; una de 1 GB puesta, leída y quitada"
else ko "por multiboot con 3 GB no dice lo que debe (código $c): $(serie $S | grep -E 'Memoria:|Páginas|parado' | paste -sd ' ')"; fi
mb1 "apagar sinmusl" "$T/mb8g.txt" 8G; c=$?
S=$T/mb8g.txt
if [ $c = 85 ] && hay $S "^Memoria: 7,9 GB libres en [0-9]* trozos (de 7,9 GB" && hay $S "en páginas de 1 GB: 0; de 2 MB: 4[0-9][0-9][0-9];" \
   && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "por multiboot con 8 GB (qemu64, sin páginas de 1 GB): «$(serie $S | grep '^Memoria:' | cut -d';' -f1)»; el mapa directo, con páginas de 2 MB"
else ko "por multiboot con 8 GB no dice lo que debe (código $c): $(serie $S | grep -E 'Memoria:|directo|parado' | paste -sd ' ')"; fi
mb1 "apagar sinmedir sinpruebas prueba=monton" "$T/monton.txt" 256; c=$?
if [ $c = 85 ] && hay $T/monton.txt "^Montón: 100000 reservas y liberaciones al azar (de 1 a 20025 octetos, [0-9]* grandes; 1000 a la vez), comprobadas; al acabar, 0 en uso y la memoria física, la de antes"; then
  ok "prueba=monton: $(serie $T/monton.txt | grep '^Montón: 100000' | cut -d'(' -f1)con 1000 a la vez y $(serie $T/monton.txt | grep '^Montón: 100000' | sed 's/.*octetos, \([0-9]*\) grandes.*/\1/') grandes; comprobadas, y sin perder memoria"
else ko "prueba=monton no sale (código $c): $(serie $T/monton.txt | grep -E 'Montón|parado' | paste -sd ' ')"; fi
# las excepciones: explicadas, con el nombre de la función y quién la ha llamado
for x in "pagina|14|Fallo de página (#PF)|Al leer de 0x0000500000000000: la página no está (desde el núcleo).|Llamada desde: Hispa64.provoca+" \
         "gp|13|Protección general (#GP)|Número de error: 0x0|En la función Hispa64.l64+" \
         "division|0|División por cero (#DE)|En la función Hispa64.provoca+|RIP=0x" \
         "ud|6|Instrucción no válida (#UD)|En la función Hispa64.provoca+|RIP=0x" \
         "doble|8|Doble fallo (#DF)|(Se atiende con su propia pila: la IST 1 de la TSS.)|La pila del núcleo se ha desbordado: RSP=" \
         "identidad|14|Fallo de página (#PF)|Al leer de 0x0000000000100000: la página no está (desde el núcleo).|Llamada desde: Hispa64.provoca+" \
         "codigo|14|Fallo de página (#PF)|Al escribir en 0xFFFFFFFF80100040: la página está, pero sin permiso (desde el núcleo).|En la función Hispa64.provoca+" \
         "nx|14|Fallo de página (#PF)|Al ejecutar en 0xFFFF8000|Número de error: 0x11"; do
  IFS="|" read -r p n nom det det2 <<< "$x"
  mb1 "apagar sinmedir sinpruebas prueba=$p" "$T/exc-$p.txt" 128; c=$?
  if [ $c = 199 ] && serie "$T/exc-$p.txt" | grep -q "^\*\*\* Hispa-64 se ha parado: excepción $n \*\*\*$" \
     && serie "$T/exc-$p.txt" | grep -qF "$nom" && serie "$T/exc-$p.txt" | grep -qF "$det" && serie "$T/exc-$p.txt" | grep -qF "$det2" \
     && serie "$T/exc-$p.txt" | grep -q "^R13=0x"; then
    ok "prueba=$p: la excepción $n, explicada («$nom», «$det»), con los registros"
  else ko "prueba=$p no dice la excepción $n (código $c): $(serie "$T/exc-$p.txt" | tail -12 | paste -sd ' ')"; fi
done
if serie "$T/exc-doble.txt" | grep -q "^Llamada desde: Hispa64.hondo+0x[0-9A-F]* (y [0-9]* veces más, por lo menos)$"; then
  ok "el doble fallo dice también quién ha llamado: «$(serie "$T/exc-doble.txt" | grep '^Llamada desde')»"
else ko "el doble fallo no dice quién ha llamado: $(serie "$T/exc-doble.txt" | grep Llamada)"; fi
# las paradas del montón: el código 98 (197 en QEMU)
for x in "corrupcion|se ha escrito más allá de su final (la guarda está pisada)" "dosveces|se libera dos veces"; do
  IFS="|" read -r p det <<< "$x"
  mb1 "apagar sinmedir sinpruebas prueba=$p" "$T/par-$p.txt" 128; c=$?
  if [ $c = 197 ] && hay "$T/par-$p.txt" "^\*\*\* Hispa-64 se ha parado: el montón del núcleo está estropeado \*\*\*$" \
     && hay "$T/par-$p.txt" ": $det$" && hay "$T/par-$p.txt" "^Llamada desde: Monton64.estropeado+0x[0-9A-F]* <- Monton64.libera+0x[0-9A-F]* <- Hispa64.provoca+"; then
    ok "prueba=$p: el núcleo se para y lo dice («$det»), con quién ha llamado"
  else ko "prueba=$p no para el núcleo como debe (código $c): $(serie "$T/par-$p.txt" | tail -5 | paste -sd ' ')"; fi
done
# el NMI: se lo manda el monitor de QEMU
rm -f "$T/nmi.txt" "$T/nmi.sock"
timeout 60 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "apagar sinmedir sinpruebas prueba=nmi" -display none -serial file:"$T/nmi.txt" \
  -monitor unix:"$T/nmi.sock",server,nowait $DBG -no-reboot -nic none -m 128 > /dev/null 2>&1 &
q=$!
for _ in $(seq 1 100); do grep -q "esperando un NMI" "$T/nmi.txt" 2> /dev/null && break; sleep 0.2; done
python3 -I "$AQUI/pantallazo.py" orden "$T/nmi.sock" nmi 2> /dev/null
wait $q; c=$?
if [ $c = 199 ] && hay "$T/nmi.txt" "^\*\*\* Hispa-64 se ha parado: excepción 2 \*\*\*$" && hay "$T/nmi.txt" "^(Se atiende con su propia pila: la IST 2 de la TSS.)$"; then
  ok "prueba=nmi: el NMI del monitor de QEMU se explica, atendido con su propia pila (la IST 2)"
else ko "prueba=nmi no sale (código $c): $(serie "$T/nmi.txt" | tail -4 | paste -sd ' ')"; fi
# [etapa 3] los pánicos en otro procesador: se paran todos y uno lo explica
for x in "panicoap|4|199|excepción 14|Al leer de 0x0000500000000000: la página no está (desde el núcleo).|En la función PrSmp64.pánico+" \
         "paradaap|2|197|un hilo abre un mutex que no ha cerrado él|Llamada desde: Sinc64.abre_mutex+|PrSmp64.pánico+" \
         "pilahilo|2|199|excepción 8|La pila de un hilo (o de un procesador) se ha desbordado: RSP=0xFFFFE0|(Se atiende con su propia pila: la IST 1 de la TSS.)" \
         "vigilante|4|199|excepción 2|El vigilante: este procesador lleva 5 s sin atender su tic|En la función PrSmp64.atascado"; do
  IFS="|" read -r p n cod que det det2 <<< "$x"
  mb1 "apagar sinmedir sinpruebas prueba=$p" "$T/smp-$p.txt" 256 -machine q35 -smp $n; c=$?
  S=$T/smp-$p.txt
  if [ $c = "$cod" ] && hay $S "^\*\*\* Hispa-64 se ha parado: $que \*\*\*$" && { hay $S "^En el procesador $((n - 1)) (APIC $((n - 1))); los otros $((n - 1)) se han parado.$" || { [ $n = 2 ] && hay $S "^En el procesador 1 (APIC 1); el otro se ha parado.$"; }; } \
     && serie $S | grep -qF "$det" && serie $S | grep -qF "$det2" && [ "$(serie $S | grep -c 'se ha parado:')" = 1 ]; then
    ok "prueba=$p con $n procesadores: «$(serie $S | grep '^En el procesador')», y lo explica uno solo («$que»)"
  else ko "prueba=$p con $n procesadores no se explica como debe (código $c): $(serie $S | tail -14 | paste -sd ' ' | cut -c1-300)"; fi
done
rm -f "$T/nmi4.txt" "$T/nmi4.sock"
timeout 60 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "apagar sinmedir sinpruebas prueba=nmi" -display none -serial file:"$T/nmi4.txt" \
  -monitor unix:"$T/nmi4.sock",server,nowait $DBG -no-reboot -nic none -m 128 -machine q35 -smp 4 > /dev/null 2>&1 &
q=$!
for _ in $(seq 1 100); do grep -q "esperando un NMI" "$T/nmi4.txt" 2> /dev/null && break; sleep 0.2; done
python3 -I "$AQUI/pantallazo.py" orden "$T/nmi4.sock" nmi 2> /dev/null
wait $q; c=$?
if [ $c = 199 ] && hay "$T/nmi4.txt" "^\*\*\* Hispa-64 se ha parado: excepción 2 \*\*\*$" && hay "$T/nmi4.txt" "^En el procesador [0-3] (APIC [0-3]); los otros 3 se han parado.$" \
   && [ "$(serie "$T/nmi4.txt" | grep -c 'se ha parado:')" = 1 ]; then
  ok "prueba=nmi con 4 procesadores (el NMI de QEMU llega a todos): «$(serie "$T/nmi4.txt" | grep '^En el procesador')», y uno solo lo explica"
else ko "prueba=nmi con 4 procesadores no sale (código $c): $(serie "$T/nmi4.txt" | tail -6 | paste -sd ' ')"; fi
# [etapa 10 d] un HPET de 32 bits (hpet32: como el de VirtualBox con PIIX3),
# puesto a dar la vuelta a los 4 s: la hora sigue (antes volvía atrás 5
# minutos y los que dormían no despertaban); y el vigilante no ve nada raro
mb1 "apagar sinmusl hpet32" "$T/hpet32.txt" 256 -machine q35 -smp 4; c=$?
if [ $c = 85 ] && hay "$T/hpet32.txt" "^Reloj: el HPET, a 100,0 MHz, 3 temporizadores, contador de 32 bits$" && hay "$T/hpet32.txt" "^Hispa-64 etapa 11: todo en orden.$" \
   && ! hay "$T/hpet32.txt" "El vigilante"; then
  ok "hpet32 (el HPET de 32 bits, que da la vuelta a los 4 s), con 4 procesadores: la hora sigue y todo en orden; el vigilante, callado"
else ko "hpet32 no sale (código $c): $(serie "$T/hpet32.txt" | grep -E 'Reloj|vigilante|MAL|parado' | paste -sd ' ' | cut -c1-300)"; fi
# un procesador sin el modo largo (un qemu64 sin «lm»): lo dice y se para
rm -f "$T/no64.txt"
timeout 8 qemu-system-x86_64 -cpu qemu64,-lm -kernel "$T/HISPA64.BIN" -append apagar -display none -serial file:"$T/no64.txt" \
  -monitor none $DBG -no-reboot -nic none -m 256 > /dev/null 2>&1; c=$?
if [ $c = 124 ] && grep -q "Hispa-64: el procesador no es de 64 bits. Use Hispa-Pentium." "$T/no64.txt"; then
  ok "con un procesador sin modo largo lo dice por el puerto serie y se para"
else ko "sin modo largo no lo dice (código $c): $(tr -d '\r' < "$T/no64.txt" | paste -sd ' ')"; fi

# ---- [etapa 5] los discos y los archivos ----
# los discos de prueba (programas/hazdiscos.sh), y una copia de trabajo de cada uno
DS=$T/discos
if "$AQUI/programas/hazdiscos.sh" "$DS" > "$T/discos.txt" 2>&1; then
  ok "los discos de prueba (hazdiscos.sh: GPT y MBR con lógicas, FAT32, FAT16 y FAT12 con mkfs.fat, exFAT con hazexfat.py; 3 TB dispersos): $(tail -1 "$T/discos.txt" | cut -d: -f2)"
else ko "no se hacen los discos de prueba: $(tail -2 "$T/discos.txt" | paste -sd ' ')"; fi
copia_discos() { rm -rf "$T/w5"; mkdir -p "$T/w5"; cp --sparse=always "$DS"/*.img "$T/w5/"; }
# una partición de una imagen, suelta: IMAGEN PRIMER_SECTOR SECTORES SALIDA
saca() { dd if="$1" of="$4" bs=512 skip="$2" count="$3" status=none; }
# fsck.fat -n de una partición: 0 y sin quejas (también el resumen de libres)
fsck_bien() {   # IMAGEN PRIMER_SECTOR SECTORES
  saca "$1" "$2" "$3" "$T/fsck.part"
  local r c
  r=$(fsck.fat -n -v "$T/fsck.part" 2>&1); c=$?
  [ $c = 0 ] && ! grep -qiE 'wrong|differ|dirty|bad|lost|invalid' <<< "$r"
}
fsck_dice() { fsck.fat -n "$T/fsck.part" 2>&1 | tail -1; }
# lo que deja ARCHIVOS en un volumen (comprobado desde el anfitrión, con mtools)
lo_dejado() {   # IMAGEN PRIMER_SECTOR SECTORES
  local p="$T/dejado.part" d="::Prueba de Hispa-64"
  saca "$1" "$2" "$3" "$p"
  [ "$(mtype -i "$p" ::ULTIMO.TXT 2> /dev/null)" = "Escrito sin fsync: lo vacía el apagado." ] \
    && [ "$(mtype -i "$p" "$d/adios.txt" 2> /dev/null)" = "$(printf 'Hola, MUNDO\nsegunda línea')" ] \
    && [ "$(mtype -i "$p" "$d/Un nombre muy largo con acentos áéíóú y eñe ñ.txt" 2> /dev/null)" = "¡Hola!" ] \
    && [ "$(mtype -i "$p" "$d/sub2/Dentro/movido.txt" 2> /dev/null)" = "me han movido" ] \
    && [ "$(mdir -b -i "$p" "$d/Muchos" 2> /dev/null | grep -c 'archivo número [0-9][13579].txt$')" = 20 ] \
    && [ "$(mdir -b -i "$p" "$d/Muchos" 2> /dev/null | wc -l)" = 20 ] \
    && mcopy -n -i "$p" "$d/grande.bin" "$T/grande.bin" 2> /dev/null \
    && python3 -I -c '
import sys
d = open(sys.argv[1], "rb").read()
e = bytearray(((i * 131 + (i >> 8)) & 255) for i in range(1234567))
e[500000:500100] = b"X" * 100
sys.exit(0 if d == bytes(e) else 1)' "$T/grande.bin" \
    && [ "$(mdir -i "$p" "$d" 2> /dev/null | grep -c '^hueco *bin *3 ')" = 1 ] \
    && ! mdir -i "$p" "$d" 2> /dev/null | grep -qE 'hola *txt|uno *txt|dos *txt|abierto|desde|movido'
}
# lo mismo en un exFAT (etapa 6), con miraexfat.py: el volumen bien (sin
# VolumeDirty: lo ha limpiado el apagado) y lo que ha dejado ARCHIVOS
MIRAEX="python3 -I $AQUI/programas/miraexfat.py"
exfat_bien() {   # IMAGEN PRIMER_SECTOR SECTORES (lo que dice, a miraexfat.txt)
  saca "$1" "$2" "$3" "$T/exfat.part"
  $MIRAEX "$T/exfat.part" >> "$T/miraexfat.txt" 2>&1
}
exfat_dice() { grep -m 3 MAL "$T/miraexfat.txt" | paste -sd ' '; }
lo_dejado_ex() {   # IMAGEN PRIMER_SECTOR SECTORES
  local p="$T/dejado.part" d="Prueba de Hispa-64"
  saca "$1" "$2" "$3" "$p"
  [ "$($MIRAEX "$p" tipo ULTIMO.TXT 2> /dev/null)" = "Escrito sin fsync: lo vacía el apagado." ] \
    && [ "$($MIRAEX "$p" tipo "$d/adios.txt" 2> /dev/null)" = "$(printf 'Hola, MUNDO\nsegunda línea')" ] \
    && [ "$($MIRAEX "$p" tipo "$d/UN NOMBRE MUY LARGO CON ACENTOS ÁÉÍÓÚ Y EÑE Ñ.TXT" 2> /dev/null)" = "¡Hola!" ] \
    && [ "$($MIRAEX "$p" tipo "$d/sub2/Dentro/movido.txt" 2> /dev/null)" = "me han movido" ] \
    && [ "$($MIRAEX "$p" dir "$d/Muchos" 2> /dev/null | grep -c '^archivo número [0-9][13579].txt 22$')" = 20 ] \
    && [ "$($MIRAEX "$p" dir "$d/Muchos" 2> /dev/null | wc -l)" = 20 ] \
    && $MIRAEX "$p" tipo "$d/grande.bin" > "$T/grande.bin" 2> /dev/null \
    && python3 -I -c '
import sys
d = open(sys.argv[1], "rb").read()
e = bytearray(((i * 131 + (i >> 8)) & 255) for i in range(1234567))
e[500000:500100] = b"X" * 100
sys.exit(0 if d == bytes(e) else 1)' "$T/grande.bin" \
    && [ "$($MIRAEX "$p" dir "$d" 2> /dev/null | grep -c '^hueco.bin 3$')" = 1 ] \
    && ! $MIRAEX "$p" dir "$d" 2> /dev/null | grep -qE '^(hola|uno|dos|abierto|desde|movido)' \
    && [ "$($MIRAEX "$p" dir / 2> /dev/null | grep -c '^RAIZ')" = 0 ]
}
# la SATA de prueba: FAT32 (p1), FAT12 (p2), exFAT (p5 y p8), FAT16 (p6 y p7): las escritas, bien
sata_bien() {   # IMAGEN
  rm -f "$T/miraexfat.txt"
  fsck_bien "$1" 2048 172032 && lo_dejado "$1" 2048 172032 \
    && fsck_bien "$1" 174080 8192 && lo_dejado "$1" 174080 8192 \
    && fsck_bien "$1" 251904 65536 && lo_dejado "$1" 251904 65536 \
    && fsck_bien "$1" 319488 16384 && lo_dejado "$1" 319488 16384 \
    && exfat_bien "$1" 184320 65536 && lo_dejado_ex "$1" 184320 65536 \
    && exfat_bien "$1" 337920 32768 && lo_dejado_ex "$1" 337920 32768
}
e5_bien() {   # SALIDA: lo que dice siempre una vuelta de la etapa 5 sin fallos
  local v; v=$(serie "$1")
  grep -q "^Después de los archivos: 0 abiertos, [0-9]* nodos (los de antes: las raíces), el montón como antes$" <<< "$v" \
    && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"
}
e5_dice() { serie "$1" | grep -E '^NVMe|^SATA|^  /|^ARCHIVOS|MAL|^Después de los|parado|^Al apagar' | cut -c1-140 | paste -sd '|'; }
NVME5="-drive file=$T/w5/nvme.img,if=none,id=n0,format=raw -device nvme,serial=hispa64,drive=n0"
CRUDO5="-drive file=$T/w5/crudo.img,if=none,id=n1,format=raw -device nvme,serial=crudo,drive=n1"
SATA5="-drive file=$T/w5/sata.img,if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.0"
# 1. q35 con 4 procesadores: NVMe (GPT), un NVMe crudo y SATA (MBR con una exFAT), escribiendo
copia_discos
# shellcheck disable=SC2086
mb1 "apagar escribir sinmusl" "$T/e5.txt" 256 -machine q35 -smp 4 $NVME5 $CRUDO5 $SATA5; c=$?
S=$T/e5.txt
if [ $c = 85 ] && hay $S "^NVMe: 00:0[0-9A-F].0 1B36:0010, «QEMU NVMe Ctrl» (serie hispa64), versión 1.4$" \
   && hay $S "^  BAR 0 en 0x[0-9A-F]*; 4 colas de E/S (una por procesador) de 64 órdenes; MSI-X; hasta 128 KB por orden; con caché de escritura$" \
   && hay $S "^SATA (AHCI): 00:1F.2 8086:2922, AHCI 1.0, 6 puertos, direcciones de 64 bits; MSI; 1 disco$" \
   && hay $S "^  nvme0: «QEMU NVMe Ctrl», 112,0 MB (229376 sectores de 512 octetos), tabla GPT; se puede escribir$" \
   && hay $S "^    nvme0p1: 40,0 MB, desde el sector 2048, EFI$" && hay $S "^    nvme0p2: 70,9 MB, desde el sector 83968, datos (Windows: FAT, exFAT o NTFS)$" \
   && hay $S "^  sata0: «QEMU HARDDISK», 184,0 MB (376832 sectores de 512 octetos), tabla MBR; se puede escribir$" \
   && hay $S "^    sata0p1: 84,0 MB, desde el sector 2048, FAT32$" && hay $S "^    sata0p2: 4,0 MB, desde el sector 174080, FAT12$" \
   && hay $S "^    sata0p5: 32,0 MB, desde el sector 184320, exFAT o NTFS$" && hay $S "^    sata0p6: 32,0 MB, desde el sector 251904, FAT16$" \
   && hay $S "^    sata0p7: 8,0 MB, desde el sector 319488, FAT16$" && hay $S "^    sata0p8: 16,0 MB, desde el sector 337920, exFAT o NTFS$" \
   && hay $S "^  nvme1: «QEMU NVMe Ctrl», 16,0 MB (32768 sectores de 512 octetos), sin tabla de particiones; se puede escribir$" \
   && hay $S "^Archivos (el VFS): 10 montajes$" && hay $S "^  /nvme0p1: FAT32 «ESP», .*; de leer y escribir$" \
   && hay $S "^  /nvme0p2: FAT32 «DATOS», 69,8 MB en 143076 cúmulos de 512 octetos, " && hay $S "^  /sata0p1: FAT32 «SATAFAT», 83,3 MB en 85332 cúmulos de 1 KB" \
   && hay $S "^  /sata0p5: exFAT «EXFATPRB», 31,9 MB en 8168 cúmulos de 4 KB, 31,1 MB libres; de leer y escribir$" \
   && hay $S "^  /sata0p2: FAT12 «FAT12PRB», 3,9 MB en 4081 cúmulos de 1 KB, .* libres; de leer y escribir$" \
   && hay $S "^  /sata0p6: FAT16 «FAT16PRB», 31,8 MB en 32623 cúmulos de 1 KB, .* libres; de leer y escribir$" \
   && hay $S "^  /sata0p7: FAT16 «FAT16CHICA», 7,9 MB en 16223 cúmulos de 512 octetos, .* libres; de leer y escribir$" \
   && hay $S "^  /sata0p8: exFAT «EXFAT512», 15,8 MB en 32384 cúmulos de 512 octetos, 15,5 MB libres; de leer y escribir$" \
   && hay $S "^La caché: los primeros 4 KB de los 3 discos, iguales por la caché y a pelo$" \
   && hay $S "^  escribir y leer a pelo: 1 sector, 8, 256 (128 KB), 500 (varias órdenes) y los 300 del final: iguales; más allá del final, no$" \
   && hay $S "^  4 hilos a la vez, cada uno en su procesador, 32 lecturas de 128 KB cada uno: bien; colas de NVMe usadas: 4$" \
   && hay $S "^ARCHIVOS: 7 discos de prueba (7 escritos); todo bien ([0-9]* pruebas)$" && hay $S "^Programa «ARCHIVOS auto»: acaba con el código 0, como debe" \
   && hay $S "^  la raíz fija: [1-9][0-9]* archivos hasta ENOSPC, y borrados$" \
   && hay $S "^      Canción de cuna ñandú.txt (37 octetos)$" && hay $S "^Al apagar: [1-9][0-9]* bloques sin escribir en la caché; vaciados (sync): [1-9][0-9]* escritos$" \
   && e5_bien $S; then
  ok "etapa 5 (q35, 4 procesadores, MSI-X y MSI): NVMe con 4 colas, SATA, GPT y MBR con lógicas, 8 volúmenes (FAT32, FAT16, FAT12 y exFAT, todos escritos); «$(serie $S | grep '^  leerlo entero' | cut -d: -f2- | sed 's/^ //')»; «$(serie $S | grep '^ARCHIVOS: 3')»; al apagar, lo sin vaciar, al disco"
else ko "etapa 5 en q35 no dice lo que debe (código $c): $(e5_dice $S)"; fi
e4_ok $S 4 "con los discos (q35, 4 procesadores)"
if fsck_bien "$T/w5/nvme.img" 83968 145375 && lo_dejado "$T/w5/nvme.img" 83968 145375 \
   && fsck_bien "$T/w5/nvme.img" 2048 81920 && sata_bien "$T/w5/sata.img"; then
  ok "desde el anfitrión: fsck.fat sin quejas en los dos FAT32, la FAT12 y las dos FAT16 escritas (y la EFI) y, con mtools, lo que ha dejado ARCHIVOS (los nombres largos con acentos, grande.bin byte a byte, los 20 de Muchos, ULTIMO.TXT, que vació el apagado; nada de la raíz llena de la FAT12)"
  ok "desde el anfitrión, las dos exFAT escritas, con miraexfat.py: $(cut -d: -f2- "$T/miraexfat.txt" | sed 's/^ //' | paste -sd ';' | sed 's/;/; y /'); y lo que ha dejado ARCHIVOS, leído por él"
else ko "desde el anfitrión, los volúmenes escritos no están bien: $(fsck_dice) $(exfat_dice)"; fi
# 2. 3 TB: las particiones de más allá de 2^32 sectores, por NVMe y por SATA (LBA de 48 bits)
# shellcheck disable=SC2086
mb1 "apagar escribir sinmusl" "$T/e5g.txt" 512 -machine q35 -smp 2 -drive file="$T/w5/grande.img",if=none,id=n0,format=raw -device nvme,serial=grande,drive=n0 \
  -drive file="$T/w5/grande2.img",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.1; c=$?
S=$T/e5g.txt
if [ $c = 85 ] && hay $S "^  nvme0: «QEMU NVMe Ctrl», 3072,0 GB (6442450944 sectores de 512 octetos), tabla GPT; se puede escribir$" \
   && hay $S "^    nvme0p2: 80,0 MB, desde el sector 4999999488, " && hay $S "^    sata0p2: 80,0 MB, desde el sector 4999999488, " \
   && hay $S "^  /nvme0p2: FAT32 «G2ALTO»" && hay $S "^  /sata0p2: FAT32 «G2ALTO»" \
   && hay $S "^ARCHIVOS: 4 discos de prueba (4 escritos); todo bien ([0-9]* pruebas)$" && e5_bien $S \
   && fsck_bien "$T/w5/grande.img" 4999999488 163840 && lo_dejado "$T/w5/grande.img" 4999999488 163840 \
   && fsck_bien "$T/w5/grande2.img" 4999999488 163840 && lo_dejado "$T/w5/grande2.img" 4999999488 163840; then
  ok "etapa 5 con dos discos de 3 TB (NVMe y SATA): las particiones desde el sector 4.999.999.488 (más allá de 2^32), escritas y leídas; fsck.fat sin quejas y lo dejado, bien"
else ko "etapa 5 con discos de 3 TB no sale (código $c): $(e5_dice $S) $(fsck_dice)"; fi
# 3. sin interrupciones (sinmsix sinmsi), «pc» con una AHCI aparte: se mira la cola
copia_discos
# shellcheck disable=SC2086
mb1 "apagar escribir sinmsix sinmsi sinmusl sinacpica" "$T/e5s.txt" 256 -machine pc -smp 2 $NVME5 $CRUDO5 -device ahci,id=ah \
  -drive file="$T/w5/sata.img",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ah.2; c=$?
S=$T/e5s.txt
if [ $c = 85 ] && [ "$(serie $S | grep -c '; sin interrupciones (se mira la cola);')" = 3 ] \
   && hay $S "^ARCHIVOS: 7 discos de prueba (7 escritos); todo bien" && e5_bien $S \
   && sata_bien "$T/w5/sata.img"; then
  ok "etapa 5 sin MSI ni MSI-X («pc», 2 procesadores, la AHCI aparte; sinacpica): las tres controladoras mirando la cola, y todo igual (fsck.fat y miraexfat.py, bien)"
else ko "etapa 5 sin interrupciones no sale (código $c): $(e5_dice $S) $(fsck_dice) $(exfat_dice)"; fi
# 3 c. [etapa 11 b] lo mismo con ACPICA: el _PRT de «pc» va por los enlaces LNKA-LNKD, cuyo _CRS
# es un método (lee lo programado en el PIIX): ACPICA lo resuelve, y las que tienen su GSI para
# ellas solas van por su INTx (por nivel, activa en alto, como dice el _CRS); las demás, la cola
copia_discos
# shellcheck disable=SC2086
mb1 "apagar escribir sinmsix sinmsi sinmusl" "$T/e5p.txt" 256 -machine pc -smp 2 $NVME5 $CRUDO5 -device ahci,id=ah \
  -drive file="$T/w5/sata.img",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ah.2; c=$?
S=$T/e5p.txt
if [ $c = 85 ] && hay $S "^INTx: las rutas de ACPI (_PRT): 1 tablas resueltas (1 por ACPICA, con 128 entradas por enlaces de _CRS hecho por un método), 128 entradas$" \
   && [ "$(serie $S | grep -cE 'INTx por la GSI 1[01] \(del _PRT\)')" -ge 1 ] \
   && hay $S "^ARCHIVOS: 7 discos de prueba (7 escritos); todo bien" && e5_bien $S \
   && entre $S "^Interrupciones de los discos: NVMe " 1 999999 && hay $S "; GSI tapadas por no apagarse: 0$" && sata_bien "$T/w5/sata.img"; then
  ok "etapa 11 b, sin MSI ni MSI-X en «pc», con ACPICA: el _PRT por los enlaces (su _CRS, un método), $(serie $S | grep -cE 'INTx por la GSI 1[01] \(del _PRT\)') controladora(s) por su INTx; «$(serie $S | grep '^Interrupciones de los discos' | cut -d: -f2- | sed 's/^ //')»; ARCHIVOS, fsck.fat y miraexfat.py, bien"
else ko "etapa 11 b, la INTx en «pc» por los enlaces de ACPICA no sale (código $c): $(serie $S | grep -E '^INTx|INTx por|cola|^Interrupciones|^ARCHIVOS|MAL|parado' | cut -c1-120 | paste -sd '|') $(fsck_dice) $(exfat_dice)"; fi
# 3 b. [etapa 11] sin MSI ni MSI-X en q35: la INTx de cada una por la GSI del _PRT
# (los GSIA-GSIH), con sus interrupciones (por nivel: se apagan), y el xHCI igual
copia_discos
# shellcheck disable=SC2086
mb1 "apagar escribir sinmsix sinmsi sinmusl" "$T/e5x.txt" 256 -machine q35 -smp 2 $NVME5 $CRUDO5 $SATA5 -device qemu-xhci,id=xhci -device usb-kbd,bus=xhci.0; c=$?
S=$T/e5x.txt
if [ $c = 85 ] && [ "$(serie $S | grep -cE '^  BAR 0 en .*; INTx por la GSI [0-9]* \(del _PRT\);|^SATA \(AHCI\): .*; INTx por la GSI [0-9]* \(del _PRT\); 1 disco$|^  versión .*; INTx por la GSI [0-9]* \(del _PRT\)$')" = 4 ] \
   && hay $S "^ARCHIVOS: 7 discos de prueba (7 escritos); todo bien" && e5_bien $S \
   && entre $S "^Interrupciones de los discos: NVMe " 1 999999 && entre $S ", AHCI " 1 9999999 && hay $S "; GSI tapadas por no apagarse: 0$" \
   && hay $S "«QEMU USB Keyboard»" && sata_bien "$T/w5/sata.img"; then
  ok "etapa 11, sin MSI ni MSI-X en q35: NVMe (2), AHCI y xHCI por la INTx de su GSI del _PRT; «$(serie $S | grep '^Interrupciones de los discos' | cut -d: -f2- | sed 's/^ //')»; ARCHIVOS, fsck.fat y miraexfat.py, bien"
else ko "etapa 11, la INTx de los discos y el xHCI no sale (código $c): $(serie $S | grep -E 'INTx por|^Interrupciones|^ARCHIVOS|MAL|parado' | cut -c1-120 | paste -sd '|') $(fsck_dice) $(exfat_dice)"; fi
# 4. sin «escribir»: nada cambia en los discos (ni un octeto)
copia_discos
antes=$(cat "$T"/w5/nvme.img "$T"/w5/sata.img "$T"/w5/crudo.img | md5sum)
# shellcheck disable=SC2086
mb1 "apagar sinmusl" "$T/e5r.txt" 256 -machine q35 -smp 2 $NVME5 $CRUDO5 $SATA5; c=$?
S=$T/e5r.txt
if [ $c = 85 ] && [ "$(cat "$T"/w5/nvme.img "$T"/w5/sata.img "$T"/w5/crudo.img | md5sum)" = "$antes" ] \
   && [ "$(serie $S | grep -c '; solo se lee$')" = 3 ] && hay $S "^  no se escribe en él (sin «escribir» en la línea de órdenes)$" \
   && [ "$(serie $S | grep -c '^  de solo leer (EROFS): no se escribe$')" = 7 ] \
   && hay $S "^ARCHIVOS: 7 discos de prueba (0 escritos); todo bien" && ! hay $S "^Al apagar" && e5_bien $S; then
  ok "etapa 5 sin «escribir»: todo de solo leer (EROFS), y los discos, iguales octeto a octeto (md5sum)"
else ko "etapa 5 sin «escribir» no sale (código $c): $(e5_dice $S)"; fi
# 5. el núcleo de antes de la etapa 5 no escribía; el de ahora, con los discos y sin pruebas
# shellcheck disable=SC2086
mb1 "apagar sinpruebas escribir" "$T/e5n.txt" 256 -machine q35 -smp 4 $NVME5 $CRUDO5 $SATA5; c=$?
if [ $c = 85 ] && hay "$T/e5n.txt" "^Hispa-64 etapa 11: todo en orden.$" && hay "$T/e5n.txt" "^  4 hilos a la vez"; then
  ok "sinpruebas con los discos: el disco crudo sí (es del núcleo), los programas no"
else ko "sinpruebas con los discos no sale (código $c): $(e5_dice "$T/e5n.txt")"; fi

# ---- [etapa 6] el USB: xHCI, concentradores, HID y memorias ----
"$AQUI/programas/hazusb.sh" "$T/usbd" > "$T/usbd.txt" 2>&1 || ko "hazusb.sh no hace las memorias: $(tail -2 "$T/usbd.txt" | paste -sd ' ')"
copia_usb() { rm -rf "$T/w6"; mkdir -p "$T/w6"; cp "$T/usbd/usbfat.img" "$T/usbd/usbexfat.img" "$T/w6/"; }
# los aparatos de las pruebas: un concentrador de USB 1.1 (velocidad plena) con
# el teclado y la tableta detrás, el ratón (de alta velocidad), y las dos
# memorias (de USB 3: SuperSpeed)
USBD="-device qemu-xhci,id=xhci -device usb-hub,bus=xhci.0,port=1 -device usb-kbd,bus=xhci.0,port=1.1 -device usb-tablet,bus=xhci.0,port=1.2 \
 -device usb-mouse,bus=xhci.0,port=2"
memorias() { echo "-drive if=none,id=u1,format=raw,file=$T/w6/usbfat.img -device usb-storage,bus=xhci.0,drive=u1 -drive if=none,id=u2,format=raw,file=$T/w6/usbexfat.img -device usb-storage,bus=xhci.0,drive=u2"; }
e6_dice() { serie "$1" | grep -E '^xHCI|^  versión|^USB|^  [0-9]-|^  usb|^  /usb|^ARCHIVOS|MAL|parado' | cut -c1-150 | paste -sd '|'; }
copia_usb
# shellcheck disable=SC2046,SC2086
mb1 "apagar escribir sinmusl" "$T/e6.txt" 512 -machine q35 -smp 4 $USBD $(memorias); c=$?
S=$T/e6.txt
# shellcheck disable=SC2086
if [ $c = 85 ] && hay $S "^xHCI: 00:0[0-9A-F].0 1B36:000D en 0x[0-9A-F]*$" \
   && hay $S "^  versión 1.00, 8 puertos (4 de USB 2 y 4 de USB 3), 63 ranuras, contextos de 32 octetos, direcciones de 64 bits; MSI-X$" \
   && hay $S "^USB: 6 aparatos (1 concentradores) en [0-9]* ms$" \
   && hay $S "^  1-[0-9]: 0409:55AA «QEMU USB Hub», USB 1.1, velocidad plena (12 Mbit/s), ranura [0-9]*, paquete del extremo 0: 8; concentrador de 8 puertos$" \
   && hay $S "^  1-[0-9].1: 0627:0001 «QEMU USB Keyboard», USB 2.0, velocidad plena (12 Mbit/s), ranura [0-9]*, paquete del extremo 0: 8; HID: teclado (por su descriptor, con LED)$" \
   && hay $S "^  1-[0-9].2: 0627:0001 «QEMU USB Tablet», .*; HID: tableta (por su descriptor, de 0 a 32767)$" \
   && hay $S "«QEMU USB Mouse», USB 2.0, velocidad alta (480 Mbit/s), ranura [0-9]*, paquete del extremo 0: 64; HID: ratón (por su descriptor, con rueda)$" \
   && [ "$(serie $S | grep -c '«QEMU USB HARDDRIVE», USB 3.0, velocidad SuperSpeed (5 Gbit/s), ranura [0-9]*, paquete del extremo 0: 512; almacenamiento (SCSI, Bulk-Only)$')" = 2 ] \
   && hay $S "^  usb0: «QEMU    QEMU HARDDISK», 64,0 MB (131072 sectores de 512 octetos), tabla MBR; se puede escribir$" \
   && hay $S "^    usb0p1: 63,0 MB, desde el sector 2048, FAT32$" \
   && hay $S "^  usb1: «QEMU    QEMU HARDDISK», 48,0 MB (98304 sectores de 512 octetos), sin tabla: un volumen entero; se puede escribir$" \
   && hay $S "^  /usb0p1: FAT32 «USBFAT», .*; de leer y escribir$" && hay $S "^  /usb1: exFAT «USBEXFAT», .*; de leer y escribir$" \
   && hay $S "^ARCHIVOS: 2 discos de prueba (2 escritos); todo bien ([0-9]* pruebas)$" && e4_bien $S 4; then
  ok "etapa 6, el USB (q35, 4 procesadores): xHCI con MSI-X, «$(serie $S | grep '^USB:' | cut -d' ' -f2-5)»: el concentrador de USB 1.1 con el teclado y la tableta de velocidad plena (extremo 0 de 8: Evaluate Context), el ratón de alta con rueda, dos memorias SuperSpeed; ARCHIVOS en las dos («$(serie $S | grep '^ARCHIVOS: 2 discos' | cut -d';' -f2 | sed 's/^ //')»); la etapa 4, igual"
else ko "etapa 6, el USB, no dice lo que debe (código $c): $(e6_dice $S)"; fi
saca "$T/w6/usbfat.img" 2048 129024 "$T/usbfat.part"
if fsck_bien "$T/w6/usbfat.img" 2048 129024 && lo_dejado "$T/w6/usbfat.img" 2048 129024; then
  ok "etapa 6, desde el anfitrión: la FAT32 de la memoria USB, sin quejas de fsck.fat, y lo que ha dejado ARCHIVOS, comprobado con mtools"
else ko "etapa 6: la FAT32 de la memoria USB no está bien: $(fsck_dice)"; fi
rm -f "$T/miraexfat.txt"
if exfat_bien "$T/w6/usbexfat.img" 0 98304 && ! grep -q MAL "$T/miraexfat.txt" && lo_dejado_ex "$T/w6/usbexfat.img" 0 98304; then
  ok "etapa 6, desde el anfitrión: el exFAT de la otra memoria, bien (miraexfat.py: $(tail -1 "$T/miraexfat.txt" | cut -c1-80)), y lo que ha dejado ARCHIVOS"
else ko "etapa 6: el exFAT de la memoria USB no está bien: $(exfat_dice)"; fi
# sin MSI-X: el nec-usb-xhci con MSI y el qemu-xhci mirando la cola, a la vez (dos controladoras)
copia_usb
# shellcheck disable=SC2086
mb1 "apagar escribir sinmsix sinmusl" "$T/e6b.txt" 256 -machine q35 -smp 2 -device nec-usb-xhci,id=xhci,msix=off -device usb-kbd,bus=xhci.0 \
  -drive if=none,id=u1,format=raw,file=$T/w6/usbfat.img -device usb-storage,bus=xhci.0,drive=u1 \
  -device qemu-xhci,id=x2 -drive if=none,id=u2,format=raw,file=$T/w6/usbexfat.img -device usb-storage,bus=x2.0,drive=u2; c=$?
S=$T/e6b.txt
if [ $c = 85 ] && hay $S "^xHCI: 00:0[0-9A-F].0 1033:0194 en " && hay $S "^  versión 1.00, 8 puertos .*; MSI$" \
   && hay $S "^  versión 1.00, 8 puertos .*; INTx por la GSI [0-9]* (del _PRT)$" && hay $S "^USB: 3 aparatos (0 concentradores)" \
   && hay $S "^  2-[0-9]: 46F4:0001 «QEMU USB HARDDRIVE»" && hay $S "^ARCHIVOS: 2 discos de prueba (2 escritos); todo bien ([0-9]* pruebas)$" && e4_bien $S 2; then
  ok "etapa 6, dos controladoras: el nec-usb-xhci con MSI y el qemu-xhci sin MSI-X (se mira la cola); las dos memorias, escritas por ARCHIVOS"
else ko "etapa 6 con dos controladoras no dice lo que debe (código $c): $(e6_dice $S)"; fi
# el puntero, el teclado y enchufar en marcha: con el monitor de QEMU (y la
# tableta, por QMP: «mouse_move» del monitor solo mueve en relativo)
abs_qmp() {   # SOCKET X Y (de 0 a 32767)
  python3 -I - "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
ev = [{"type": "abs", "data": {"axis": "x", "value": int(sys.argv[2])}}, {"type": "abs", "data": {"axis": "y", "value": int(sys.argv[3])}}]
f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
PY
}
con_usb() {   # SALIDA ÓRDENES -- opciones de QEMU (las órdenes, separadas por «;», al ver «Puntero: 10 s»)
  local s=$1 o=$2 q c; shift 3
  rm -f "$s" "$T/mon6.sock"
  rm -f "$T/qmp6.sock"
  timeout 90 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "apagar sinpruebas prueba=raton" -display none -serial file:"$s" \
    -monitor unix:"$T/mon6.sock",server,nowait -qmp unix:"$T/qmp6.sock",server,nowait $DBG -no-reboot -nic none -m 256 -machine q35 -device qemu-xhci,id=xhci "$@" > /dev/null 2>&1 &
  q=$!
  for _ in $(seq 1 200); do grep -q "^Puntero: 10 s" "$s" 2> /dev/null && break; sleep 0.2; done
  sleep 0.5
  IFS=';' read -ra OS <<< "$o"
  for x in "${OS[@]}"; do
    if [ "${x%% *}" = abs ]; then abs_qmp "$T/qmp6.sock" ${x#abs }; else python3 -I "$AQUI/pantallazo.py" orden "$T/mon6.sock" "$x" 2> /dev/null; fi
    sleep 0.6
  done
  wait $q; c=$?
  return $c
}
con_usb "$T/e6r.txt" "mouse_move 10 20;mouse_move -5 3 1;mouse_button 1;mouse_button 0;sendkey a;sendkey shift-b" -- -device usb-mouse,bus=xhci.0 -device usb-kbd,bus=xhci.0; c=$?
# (la Mayúscula y la b pueden llegar en el mismo informe: la línea de la Mayúscula, no siempre; las cuenta el resumen)
P=$(serie "$T/e6r.txt" | grep -E '^Puntero: \(|^Tecla USB' | grep -v '^Tecla USB: uso 0xE1$' | paste -sd '|')
if [ $c = 85 ] && [ "$P" = "Puntero: (522, 404), botones 0, rueda 0 (ratón)|Puntero: (517, 407), botones 0, rueda 1 (ratón)|Puntero: (517, 407), botones 1, rueda 1 (ratón)|Puntero: (517, 407), botones 0, rueda 1 (ratón)|Tecla USB: uso 0x4|Tecla USB: uso 0x5" ] \
   && hay "$T/e6r.txt" ", 1 clics; teclas USB: 3, LED puestos: "; then
  ok "etapa 6, el ratón USB (mouse_move y mouse_button del monitor): lo movido, la rueda y el clic, exactos; y las teclas del teclado USB (a, Mayúsculas, b)"
else ko "etapa 6, el ratón y el teclado USB no dan lo que deben (código $c): $P"; fi
con_usb "$T/e6t.txt" "abs 16384 8192;mouse_button 2;mouse_button 0;abs 32767 32767" -- -device usb-hub,bus=xhci.0,port=1 -device usb-tablet,bus=xhci.0,port=1.1; c=$?
P=$(serie "$T/e6t.txt" | grep -E '^Puntero: \(' | paste -sd '|')
if [ $c = 85 ] && grep -q "^Puntero: (51[0-2], 19[0-2]), botones 0, rueda 0 (tableta)|Puntero: (51[0-2], 19[0-2]), botones 2, rueda 0 (tableta)|Puntero: (51[0-2], 19[0-2]), botones 0, rueda 0 (tableta)|Puntero: (1023, 767), botones 0, rueda 0 (tableta)$" <<< "$P"; then
  ok "etapa 6, la tableta USB detrás del concentrador (posición absoluta de 0 a 32767): al medio, el botón derecho y a la esquina: «$(cut -d'|' -f1 <<< "$P")»"
else ko "etapa 6, la tableta USB no da lo que debe (código $c): $P"; fi
con_usb "$T/e6c.txt" "device_add usb-kbd,bus=xhci.0,id=k9;sendkey c;device_del k9;device_add usb-mouse,bus=xhci.0,port=1.3,id=m9;mouse_move 3 4;device_del h1" -- -device usb-hub,bus=xhci.0,port=1,id=h1; c=$?
S=$T/e6c.txt
if [ $c = 85 ] && hay $S "^USB: se ha enchufado 1-[0-9]: 0627:0001 «QEMU USB Keyboard», .*HID: teclado" && hay $S "^Tecla USB: uso 0x6$" \
   && hay $S "^USB: se ha enchufado 1-[0-9].3: 0627:0001 «QEMU USB Mouse», USB 2.0, velocidad plena .*HID: ratón (por su descriptor, con rueda)$" \
   && hay $S "^Puntero: (515, 388), botones 0, rueda 0 (ratón)$" && [ "$(serie $S | grep -c '^USB: se ha desenchufado ')" = 3 ] && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, enchufar y desenchufar en marcha: un teclado (su tecla llega), un ratón detrás del concentrador, y quitar el concentrador con lo que cuelga (3 desenchufados)"
else ko "etapa 6, en marcha, no sale (código $c): $(serie $S | grep -E '^USB:|^Tecla|^Puntero' | paste -sd '|')"; fi
# sinusb: no se toca
mb1 "apagar sinpruebas sinusb" "$T/e6n.txt" 256 -machine q35 -device qemu-xhci,id=xhci -device usb-kbd,bus=xhci.0; c=$?
if [ $c = 85 ] && ! hay "$T/e6n.txt" "^xHCI:" && hay "$T/e6n.txt" "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, sinusb: el xHCI, sin tocar"
else ko "etapa 6, sinusb, no sale (código $c)"; fi
# [h64-archivos] las memorias USB enchufadas en marcha y expulsarlas (pruebas_caliente.sh)
. "$AQUI/pruebas_caliente.sh"

# ---- [etapa 6] HID: los descriptores (Hidesc64) e I2C-HID (Aml64, I2c64, I2chid64) ----
# QEMU no tiene ni controladora I2C DesignWare ni HID sobre I2C, así que: los
# descriptores de informe (touchpads de verdad, los aparatos USB de QEMU) se
# analizan en el arranque (prhid64.cas, con «prueba=hid» uno a uno); los
# PNP0C50 se buscan en tablas de prueba dadas con -acpitable (la SSDT de
# prueba de Hispa-Pentium, una como la del ThinkPad E14 con «NULL», y las
# tablas de verdad del ASUS GL553VD: su DSDT, partida en SSDT de 60 KB por
# comossdt.py); sin controladora, el arranque lo dice y no falla; «sini2c»; y
# dar dirección a una BAR sin poner (la del aparato edu de QEMU, «prueba=barcero»).
I2=$AQUI/i2chid
hid_orden() {   # SALIDA QUÉ LÍNEAS...: ¿salen esas líneas, en ese orden? (las de «prueba=hid», sin los dos espacios)
  local s=$1 q=$2; shift 2
  serie "$s" | sed -n 's/^  //p' > "$T/hid.lin"
  if python3 -I - "$T/hid.lin" "$@" <<'PY' > "$T/hid.orden"; then ok "etapa 6, HID: $q"; else ko "etapa 6, HID: $q: $(cat "$T/hid.orden")"; fi
import sys
l = open(sys.argv[1], encoding='utf-8').read().split('\n')
i = 0
for q in sys.argv[2:]:
    while i < len(l) and l[i] != q:
        i += 1
    if i == len(l):
        print('falta: ' + q)
        sys.exit(1)
    i += 1
PY
}
if python3 -I "$I2/hazdatos.py" --mira; then ok "etapa 6, HID: los guiones de i2chid/ (reales.txt, sint.txt, qemu.txt) están al día en prhid64.cas (hazdatos.py)"
else ko "etapa 6, HID: prhid64.cas no lleva los guiones de ahora (vuelva a hacerlo con i2chid/hazdatos.py)"; fi
python3 -I "$I2/hazi2chid.py" "$T/i2chid.aml" && python3 -I "$I2/hazi2chid.py" "$T/i2cnull.aml" null
if cmp -s "$T/i2chid.aml" "$I2/i2chid-qemu.aml"; then ok "etapa 6, I2C-HID: hazi2chid.py hace la misma SSDT de prueba que i2chid/i2chid-qemu.aml"
else ko "etapa 6, I2C-HID: i2chid/i2chid-qemu.aml no es la que hace hazi2chid.py"; fi
mb1 "apagar sinpruebas prueba=hid" "$T/e6h.txt" 128 -machine q35; c=$?
S=$T/e6h.txt
if [ $c = 85 ] && hay $S "^HID: 16 descriptores de prueba (touchpads de verdad y los aparatos USB de QEMU): 11 ratones, 1 punteros absolutos, 2 teclados (2 con LED), 8 con modo de entrada, 1 mal hechos; 13 informes leídos, 7 descriptores HID de I2C y 6 órdenes$" \
   && hay $S "^i2c: no hay controladora I2C (Intel LPSS)$" && hay $S "^i2c-hid: ACPI no dice ningún dispositivo HID sobre I2C (PNP0C50)$" \
   && hay $S "^I2C-HID: en las tablas de ACPI (buscado sin AML, en 1 tablas: [0-9]* dispositivos): 0 dispositivos HID sobre I2C (PNP0C50)$" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, HID: los 16 descriptores de prueba, analizados en el arranque; sin controladora I2C ni PNP0C50 (QEMU), lo dice y sigue"
else ko "etapa 6, HID con prueba=hid no sale (código $c): $(serie $S | grep -E '^HID|^I2C|^i2c|MAL|parado' | paste -sd '|')"; fi
hid_orden $S "Dell XPS 9360 (Synaptics, 665 octetos): el ratón es el informe 2 y el modo de entrada, el 4; touchpad de precisión" \
  "descriptor: 665 octetos, 13 informes" "ratón: informe 2, 2 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 0, de 0 bits; 3 octetos" \
  "modo: informe 4, en el bit 0, de 8 bits; el informe, 1 octetos" "digitalizador: 5"
hid_orden $S "ELAN 04F3:300B y 04F3:3045: el ratón con rueda y AC Pan (el informe 1, 8 octetos) y el modo de dos octetos (el 3)" \
  "descriptor: 361 octetos, 11 informes" "ratón: informe 1, 2 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 24, de 8 bits; 8 octetos" \
  "pan: en el bit 32, de 8 bits" "modo: informe 3, en el bit 0, de 8 bits; el informe, 2 octetos" "descriptor: 356 octetos, 10 informes" \
  "ratón: informe 1, 2 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 24, de 8 bits; 8 octetos" "modo: informe 3, en el bit 0, de 8 bits; el informe, 2 octetos"
hid_orden $S "ELAN 04F3:313A (tres botones, el modo de 16 bits), Synaptics 06CB:CE08 (751 octetos) y Dell 06CB:75DB (521)" \
  "descriptor: 464 octetos, 14 informes" "ratón: informe 1, 3 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 0, de 0 bits; 8 octetos" \
  "modo: informe 3, en el bit 0, de 16 bits; el informe, 2 octetos" "descriptor: 751 octetos, 15 informes" \
  "ratón: informe 2, 2 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 0, de 0 bits; 3 octetos" "modo: informe 4, en el bit 0, de 8 bits; el informe, 1 octetos" \
  "descriptor: 521 octetos, 13 informes" "ratón: informe 2, 2 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 0, de 0 bits; 3 octetos"
hid_orden $S "la pantalla táctil ELAN del XPS 9360 (945 octetos, con Push y Pop): ni ratón, ni puntero absoluto (son dedos), ni modo; Touch Screen" \
  "descriptor: 945 octetos, 6 informes" "ratón: no" "absoluto: no" "teclado: no" "modo: no" "digitalizador: 4"
hid_orden $S "los informes del ELAN (con signo, botones, rueda; otro identificador o corto, no), sus descriptores HID de 30 octetos (bien y los que no valen), el modo a 0 y las órdenes" \
  "informe: dx=5 dy=-5 botones=1 rueda=1" "informe: dx=-128 dy=127 botones=2 rueda=-1" "informe: no es del ratón" "informe: no es del ratón" \
  "hid: bien: 04F3:300B, informe de 361 octetos en 0002h, entrada en 0003h (34), órdenes en 0005h, datos en 0006h" "modo 0: 05 00 33 03 06 00 05 00 03 00 00" \
  "hid: mal: no es la versión 1.00" "hid: mal: todo FFh o todo 0 (no contesta un HID)" "hid: mal: no llegan los 30 octetos" \
  "hid: mal: no dice que mide 30 octetos" "hid: mal: sus registros no tienen sentido" \
  "orden: 05 00 00 08" "orden: 05 00 00 01" "orden: 05 00 3F 03 14" "orden: 20 00 34 02"
hid_orden $S "el Dell a mano (sus informes, su descriptor HID, su modo de un octeto), uno que se acaba a medias y un ratón USB de 12 bits y 5 botones" \
  "informe: dx=-1 dy=1 botones=2 rueda=0" "informe: dx=0 dy=0 botones=3 rueda=0" "informe: no es del ratón" \
  "hid: bien: 046D:B000, informe de 665 octetos en 0020h, entrada en 0021h (64), órdenes en 0023h, datos en 0024h" "modo 0: 23 00 34 03 24 00 04 00 04 00" \
  "descriptor: 13 octetos, 1 informes, mal hecho" "ratón: no" \
  "ratón: informe 0, 5 botones en el bit 0, X en el 8, Y en el 20, de 12 bits; rueda en el 32, de 8 bits; 5 octetos" "informe: dx=-1 dy=0 botones=17 rueda=-1"
hid_orden $S "usb-mouse de QEMU (52 octetos): 5 botones, X, Y y la rueda de 8 bits, 4 octetos; sus informes" \
  "descriptor: 52 octetos, 1 informes" "ratón: informe 0, 5 botones en el bit 0, X en el 8, Y en el 16, de 8 bits; rueda en el 24, de 8 bits; 4 octetos" \
  "absoluto: no" "teclado: no" "informe: dx=5 dy=-5 botones=1 rueda=1" "informe: dx=-128 dy=127 botones=18 rueda=-1"
hid_orden $S "usb-tablet de QEMU (74 octetos): no es un ratón; el puntero absoluto, X e Y de 16 bits de 0 a 32767, la rueda, 6 octetos; sus informes" \
  "descriptor: 74 octetos, 1 informes" "ratón: no" \
  "absoluto: informe 0, 3 botones en el bit 0, X en el 8 (16 bits, de 0 a 32767), Y en el 24 (16 bits, de 0 a 32767); rueda en el 40, de 8 bits; 6 octetos" \
  "absoluto: x=16383 y=32767 botones=1 rueda=1" "absoluto: x=0 y=0 botones=6 rueda=-1" "absoluto: no es del puntero"
hid_orden $S "usb-kbd de QEMU (63 octetos): los 8 modificadores, 6 teclas de 8 bits en el bit 16 (de 0 a 255: 25 FF sin signo), 5 LED; un modificador en el arreglo, el rollover, corto; los LED" \
  "descriptor: 63 octetos, 1 informes" "teclado: informe 0, 8 modificadores en el bit 0, 6 teclas de 8 bits en el bit 16 (usos desde 00h, de 0 a 255); 8 octetos" \
  "leds: informe 0, 5 en el bit 0; 1 octetos" "teclado: modificadores 02h, teclas 04 05" "teclado: modificadores 02h, teclas 1D" \
  "teclado: no es del teclado (o demasiadas teclas a la vez)" "teclado: no es del teclado (o demasiadas teclas a la vez)" "leds 3: 03" "leds 7: 07"
hid_orden $S "un ratón con AC Pan (la rueda de lado) y un teclado NKRO con identificador (un mapa de 56 teclas) y sus LED" \
  "descriptor: 61 octetos, 1 informes" "pan: en el bit 32, de 8 bits" "informe: dx=1 dy=2 botones=4 rueda=-1" "pan=-2" \
  "descriptor: 47 octetos, 1 informes" "teclado: informe 1, 8 modificadores en el bit 0, un mapa de 56 teclas en el bit 8 (desde 04h); 8 octetos" \
  "leds: informe 1, 3 en el bit 0; 1 octetos" "teclado: modificadores 02h, teclas 04 07" "teclado: no es del teclado (o demasiadas teclas a la vez)" "leds 2: 01 02"
# la SSDT de prueba (dos touchpads, uno «ausente» con el _CRS de quien no es Windows 8)
mb1 "apagar sinpruebas" "$T/e6i.txt" 256 -machine q35 -acpitable file="$I2/i2chid-qemu.aml"; c=$?
S=$T/e6i.txt
if [ $c = 85 ] && hay $S "^I2C-HID: en las tablas de ACPI (buscado sin AML, en 2 tablas: [0-9]* dispositivos): 2 dispositivos HID sobre I2C (PNP0C50)$" \
   && hay $S "^  ._SB.PCI0.I2C1.TPD0: ELAN1200 (_CID PNP0C50), _STA 0Fh$" \
   && hay $S "^    I2cSerialBus 15h a 400 kHz por ._SB.PCI0.I2C1; la controladora: ._SB.PCI0.I2C1, _ADR 00150001h: 00:15.1$" \
   && hay $S "^    GpioInt 55; _DSM: el descriptor HID en 0001h (con el GUID de HID sobre I2C); SSCN 528/640/30; FMCN 128/160/30$" \
   && hay $S "^  ._SB.PCI0.I2C1.TPD1: SYNA2393 (_CID PNP0C50), _STA 00h$" \
   && hay $S "^    I2cSerialBus 2Ch a 100 kHz por ._SB.PCI0.I2C1, de su plantilla SBFB (su _CRS no es fijo); la controladora: ._SB.PCI0.I2C1, _ADR 00150001h: 00:15.1$" \
   && hay $S "^    Interrupt 16; _DSM: el descriptor HID en 0020h; SSCN 528/640/30; FMCN 128/160/30$" \
   && hay $S "^i2c: no hay controladora I2C (Intel LPSS)$" && hay $S "^i2c-hid: ACPI dice 2 dispositivos HID sobre I2C, pero no hay controladora I2C en marcha$" \
   && hay $S "^HID: 16 descriptores de prueba " && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, I2C-HID con la SSDT de prueba (sin AML): el ELAN1200 (15h, 400 kHz, I2C1 = 00:15.1, GpioInt 55, _DSM 0001h, SSCN/FMCN) y el Synaptics de su plantilla SBFB (2Ch, 100 kHz, _DSM 0020h); sin controladora, lo dice"
else ko "etapa 6, I2C-HID con la SSDT de prueba no sale (código $c): $(serie $S | grep -E '^I2C|^  ._SB|^    |^i2c|MAL|parado' | paste -sd '|')"; fi
# como la del ThinkPad E14 Gen 5 (Raptor Lake): «NULL» en el I2cSerialBus: la controladora, su padre
mb1 "apagar sinpruebas" "$T/e6n2.txt" 256 -machine pc -acpitable file="$T/i2cnull.aml"; c=$?
S=$T/e6n2.txt
if [ $c = 85 ] && hay $S "^    I2cSerialBus 15h a 400 kHz por NULL, de su plantilla SBFB (su _CRS no es fijo); la controladora: ._SB.PCI0.I2C0 (su padre), _ADR 00150000h: 00:15.0$" \
   && hay $S "^    Interrupt 16; _DSM: el descriptor HID en 0001h; FMCN 100/214/28$" \
   && hay $S "^    I2cSerialBus 2Ch a 400 kHz por NULL, de su plantilla SBFB (su _CRS no es fijo); la controladora: ._SB.PCI0.I2C3 (su padre), por su nombre: 00:15.3$" \
   && hay $S "^i2c-hid: ACPI dice 2 dispositivos HID sobre I2C, pero no hay controladora I2C en marcha$" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, I2C-HID como el ThinkPad E14 («NULL»): la controladora, la de su padre (I2C0 por su _ADR, 00:15.0; I2C3 por su nombre, 00:15.3)"
else ko "etapa 6, I2C-HID con «NULL» no sale (código $c): $(serie $S | grep -E '^I2C|^  ._SB|^    |^i2c|MAL|parado' | paste -sd '|')"; fi
# (auditoría 05/12/2026) sin ACPI (q35,acpi=off): ni HPET ni reloj de ACPI; el
# TSC, medido con el canal 2 del 8254, es el reloj. Antes ahora_ns() no pasaba
# de 0 y el primer espera_ns() colgaba el arranque (código 124, sin mensaje)
mb1 "apagar sinpruebas" "$T/e2s.txt" 256 -machine q35,acpi=off; c=$?
S=$T/e2s.txt
# [0.16.2] con QEMU 8.2 (el E14 y el servidor), «acpi=off» deja el HPET (y,
# con «hpet=off», el reloj de ACPI): allí no se llega a quedar sin relojes, y
# solo se comprueba que arranca entero; el caso de verdad lo ve QEMU 10 (el PC)
if [ $c = 85 ] && hay $S "^Reloj: ninguno" && hay $S "^  TSC: [1-9][0-9]* MHz" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "sin ACPI (acpi=off): el TSC, medido con el 8254, de reloj; arranca entero (antes se colgaba en el primer espera_ns)"
elif [ $c = 85 ] && ! hay $S "^Reloj: ninguno" && hay $S "^Reloj: " && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "sin ACPI (acpi=off): arranca entero; este QEMU deja un reloj («$(serie $S | grep -m1 '^Reloj: ' | cut -c8-60)»), así que el caso sin ninguno no se prueba aquí (sí con QEMU 10)"
else ko "sin ACPI no arranca (código $c): $(serie $S | tail -3 | cut -c1-120 | paste -sd '|')"; fi
# las tablas de verdad del ASUS GL553VD (su DSDT, partida en SSDT de 60 KB, y sus 10 SSDT)
rm -f "$T"/asusd*.aml
if python3 -I "$I2/comossdt.py" "$I2/asus-gl553vd/DSDT.BIN" "$T/asusd"; then
  AT=""
  for f in "$T"/asusd*.aml "$I2"/asus-gl553vd/SSDT*.BIN; do AT="$AT -acpitable file=$f"; done
  # shellcheck disable=SC2086
  mb1 "apagar sinpruebas" "$T/e6a.txt" 256 -machine q35 $AT; c=$?
  S=$T/e6a.txt
  # (QEMU 10.2 con SeaBIOS 1.17: con las de QEMU pasan de su tope para las
  # tablas de ACPI, no publica la RSDP y el núcleo sigue sin ACPI; entonces,
  # sin SSDT3 (PegSsdt) ni SSDT5 (CpuSsdt), que no tienen nada de I2C)
  ASUS_MENOS=""
  if hay $S "no se encuentra la RSDP"; then
    AT=""
    for f in "$T"/asusd*.aml "$I2"/asus-gl553vd/SSDT*.BIN; do
      case $f in */SSDT3.BIN|*/SSDT5.BIN) continue ;; esac
      AT="$AT -acpitable file=$f"
    done
    # shellcheck disable=SC2086
    mb1 "apagar sinpruebas" "$T/e6a.txt" 256 -machine q35 $AT; c=$?
    ASUS_MENOS=" (sin SSDT3 ni SSDT5: el tope de SeaBIOS para las tablas)"
  fi
  if [ $c = 85 ] && hay $S "^I2C-HID: en las tablas de ACPI (buscado sin AML, en [0-9]* tablas: [0-9]* dispositivos): 2 dispositivos HID sobre I2C (PNP0C50)$" \
     && hay $S "^  ._SB.PCI0.I2C0.TPD0: XXXX0000 (_CID PNP0C50), _STA: lo decide un método$" \
     && hay $S "^    I2cSerialBus 20h a 400 kHz por ._SB.PCI0.I2C0, de su plantilla SBFB (su _CRS no es fijo); la controladora: ._SB.PCI0.I2C0, _ADR 00150000h: 00:15.0$" \
     && hay $S "_DSM: el descriptor HID, en HID2 (lo pone su _INI) (con el GUID de HID sobre I2C)$" \
     && hay $S "^    según el BIOS, su _INI lo hace: SYNA2393 (descriptor en 0020h); 06CB2846 (descriptor en 0020h); ELAN1200 (15h a 400 kHz, descriptor en 0001h); FTE1200 (15h a 400 kHz, descriptor en 0001h)$" \
     && hay $S "^  ._SB.PCI0.I2C1.TPL1: XXXX0000 (_CID PNP0C50)" && hay $S "^    según el BIOS, su _INI lo hace: ATML3432 (4Ch a 400 kHz, descriptor en 0000h); " \
     && hay $S "^i2c-hid: ACPI dice 2 dispositivos HID sobre I2C, pero no hay controladora I2C en marcha$" && ! hay $S "trozos sin entender" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
    ok "etapa 6, I2C-HID con las tablas de verdad del ASUS GL553VD$ASUS_MENOS (sin AML, nada sin entender): TPD0 en I2C0 (00:15.0), su plantilla (20h, 400 kHz) y lo que su _INI hace según el BIOS: el ELAN1200 en 15h con el descriptor en 0001h (y SYNA2393, 06CB2846, FTE1200); TPL1 (la pantalla táctil) en I2C1"
  else ko "etapa 6, I2C-HID con las tablas del ASUS no sale (código $c): $(serie $S | grep -E '^I2C|^  ._SB|^    |^i2c|MAL|parado' | cut -c1-160 | paste -sd '|')"; fi
else ko "etapa 6, I2C-HID: comossdt.py no parte la DSDT del ASUS"; fi
# «sini2c»: ni se busca nada de I2C (las pruebas de los descriptores, sí)
mb1 "apagar sinpruebas sini2c" "$T/e6s.txt" 256 -machine q35 -acpitable file="$I2/i2chid-qemu.aml"; c=$?
S=$T/e6s.txt
if [ $c = 85 ] && hay $S "^(sini2c: ni las controladoras I2C ni los touchpads HID sobre I2C)$" && ! hay $S "^I2C-HID\|^i2c" && hay $S "^HID: 16 descriptores" && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, sini2c: ni las controladoras I2C ni los PNP0C50"
else ko "etapa 6, sini2c no sale (código $c): $(serie $S | grep -E '^I2C|^i2c|^.sini2c|parado' | paste -sd '|')"; fi
# una BAR sin poner (como las I2C de Tiger y Raptor Lake): la del edu de QEMU, a 0; Pci64.asigna_bar le da otra
mb1 "apagar sinpruebas prueba=barcero" "$T/e6b.txt" 256 -machine q35 -device edu; c=$?
S=$T/e6b.txt
if [ $c = 85 ] && hay $S "^i2c: (prueba=barcero) la zona 0 de 00:0[0-9A-F].0 1234:11E8 (estaba en 0x[0-9A-F]*), a 0: puesta en 0x[0-9A-F]* (1,0 MB); el aparato dice 0x[0-9A-F]*; se lee bien: sí$" \
   && hay $S "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 6, una BAR sin poner (la del edu de QEMU, a 0): $(serie $S | grep -o 'puesta en 0x[0-9A-F]*'), libre, y el aparato se lee bien en ella"
else ko "etapa 6, prueba=barcero no sale (código $c): $(serie $S | grep -E 'barcero|parado' | paste -sd '|')"; fi

# ---- por UEFI de 64 bits (OVMF), con GRUB y multiboot2 ----
# ---- [etapa 6] la consola y el intérprete ----
# HIJOS, en cada arranque de los de arriba (fork, execve, wait4, los huérfanos y
# los zombis; la consola como terminal; poll y select con plazo); y el
# intérprete ORDENES con las teclas del monitor de QEMU (sendkey), escritas
# con el mapa español por programas/teclas.py: las órdenes, un archivo escrito
# en un disco, un programa con sus argumentos y su código, uno que no está, los
# acentos con las teclas muertas, la ñ y AltGr, Retroceso, las flechas, la
# historia, Ctrl+U, Ctrl+C (al programa y en el indicador), Ctrl+D, y «salir»,
# que apaga. Para repetirlo con otro teclado (USB): con_interprete con sus
# opciones de QEMU.
e6c_bien() {   # SALIDA
  local v; v=$(serie "$1")
  grep -q "^Consola: una terminal (modo canónico con eco y edición de línea, y crudo), " <<< "$v" \
    && grep -q "^HIJOS: todo bien ([0-9]* pruebas)$" <<< "$v" && grep -q "^Programa «HIJOS»: acaba con el código 0, como debe" <<< "$v" \
    && grep -q "^  el hijo cerrado por su señal: estado 11 (SIGSEGV)$" <<< "$v" \
    && grep -q "^  execve de HIJOS en un hijo: sus argumentos y su entorno, lo de O_CLOEXEC cerrado: 42$" <<< "$v" \
    && grep -q "^Después de los hijos: 0 procesos, 0 en la tabla, 0 espacios, 0 tablas de programas; 4[0-9] fork, 1 execve, 4[0-9] recogidos por wait4, 2 huérfanos$" <<< "$v" \
    && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"
}
for x in mb1:1 q35:4 smp8:8 smp2:2; do
  f=$T/${x%%:*}.txt
  if e6c_bien "$f"; then
    ok "etapa 6, HIJOS con ${x##*:} procesador(es) (${x%%:*}): $(serie "$f" | grep '^HIJOS: todo bien' | sed 's/^HIJOS: //'); «$(serie "$f" | grep '^Después de los hijos:' | cut -d';' -f2 | sed 's/^ //')»"
  else ko "etapa 6, HIJOS (${x%%:*}) no dice lo que debe: $(serie "$f" | grep -E '^HIJOS|^Programa «HIJOS|^Después de los hijos|MAL|parado' | cut -c1-120 | paste -sd '|')"; fi
done
manda_teclas() {   # MONITOR.sock TEXTO... (con el mapa español; {intro} {retro} {izq} {arriba} {ctrl-c} {pausa}...)
  python3 -I "$AQUI/programas/teclas.py" "$@"
}
demo_hora() {   # TEXTO HH:MM_ANTES HH:MM_DESPUÉS DÍA: ¿dice DEMO la hora de Madrid (entre las dos) y el día?
  local l h
  l=$(grep -E "^Hoy es [a-záéíóú]+, [0-9]+ de [a-z]+ de 20[0-9]{2}, y en Madrid son las [0-9]{2}:[0-9]{2} \(horario de (invierno|verano)\)\.$" <<< "$1") || return 1
  h=$(grep -oE "son las [0-9]{2}:[0-9]{2}" <<< "$l" | cut -c9-)
  [[ ! "$h" < "$2" ]] && [[ ! "$h" > "$3" ]] && grep -q "^Hoy es [a-záéíóú]*, $4 de " <<< "$l"
}
con_interprete() {   # SALIDA TEXTO [opciones de QEMU]: «apagar sinpruebas escribir ordenes»; las teclas, al ver el indicador
  local s=$1 x=$2 q c; shift 2
  rm -f "$s" "$T/mon7.sock"
  timeout 180 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "${LINEA7:-apagar sinpruebas escribir ordenes}" -display none -serial file:"$s" \
    -monitor unix:"$T/mon7.sock",server,nowait $DBG -no-reboot -nic none -m 256 -machine q35 -smp 4 -rtc base=utc "$@" > /dev/null 2>&1 &
  q=$!
  for _ in $(seq 1 300); do grep -q "^/> " "$s" 2> /dev/null && break; sleep 0.2; done
  manda_teclas --serie "$s" "$T/mon7.sock" "$x"
  wait $q; c=$?
  return $c
}
mkdir -p "$T/w7"; rm -f "$T/w7/fat.img"
truncate -s 48M "$T/w7/fat.img" && mkfs.fat -F 32 -n ESCRIBIR "$T/w7/fat.img" > /dev/null
# ([etapa 11] {indicador}: la orden siguiente, cuando el intérprete ha vuelto a dar
# su indicador: lo tecleado antes salía, con el eco, en medio de lo que aún escribía
# la de antes, a veces)
TECLAS7='ver{intro}{indicador}listar /{intro}{indicador}cd /sata0{intro}{indicador}creardir prueba{intro}{indicador}cd prueba{intro}{indicador}escribir hola desde el teclado > saludo.txt{intro}{indicador}'
TECLAS7+='mostrar saludo.txt{intro}{indicador}copiar saludo.txt copia.txt{intro}{indicador}DIR{intro}{indicador}creardir /nada{intro}{indicador}cd /{intro}{indicador}HOLA uno dos{intro}{indicador}CUENTA 3{intro}{indicador}'
TECLAS7+='noexiste{intro}{indicador}eco canción ñandú pingüino àlex a@b#c{intro}{indicador}eco holx{retro}a{intro}{indicador}eco mudo{izq}{izq}n{intro}{indicador}{arriba}{intro}{indicador}'
TECLAS7+='basura{ctrl-u}eco limpio{intro}{indicador}echo Hola {bloqmayus}abcñ{bloqmayus}def{intro}{indicador}a medias{ctrl-c}{indicador}'
TECLAS7+='HIJOS lee{intro}{pausa}una línea{intro}{pausa}{ctrl-c}{indicador}'
TECLAS7+='HIJOS lee{intro}{pausa}otra{intro}{ctrl-d}{indicador}'
# ([etapa 10 c] las órdenes, con sus nombres en español; DIR y echo, los de siempre, también)
# [etapa 7] Lua (el de verdad, con musl) con un guion y a mano; MBUCLE, que no llama al sistema, parado con Ctrl+C
TECLAS7+='LUA /PRUEBA.LUA uno dos{intro}{indicador}LUA{intro}{pausa}{pausa}print(6 * 7, "ñandú"){intro}{pausa}{ctrl-d}{indicador}'
TECLAS7+='MBUCLE{intro}{pausa}{pausa}{pausa}{ctrl-c}{indicador}ayuda{intro}{indicador}DEMO{intro}{indicador}salir{intro}'
# [etapa 10 c] DEMO (programas/demo.cas, en Castel): la cuenta y la hora de Madrid, la de aquí
HM0=$(TZ=Europe/Madrid date +%H:%M)
con_interprete "$T/e7.txt" "$TECLAS7" -drive file="$T/w7/fat.img",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.0; c=$?
v=$(serie "$T/e7.txt")
HM1=$(TZ=Europe/Madrid date +%H:%M)
HOY=$(LC_ALL=C TZ=Europe/Madrid date +%-d)
if [ $c = 85 ] && grep -q "^ORDENES 1.0, el intérprete de órdenes de Hispa-64 (en Hispa-64 0.16.4, etapa 13 " <<< "$v" \
   && grep -q "^ *[0-9.]*  HOLA$" <<< "$v" && grep -q "^         <DIR>  sata0/$" <<< "$v" && grep -q "^  $N_UNIDAD archivos (" <<< "$v" \
   && [ "$(grep -c "^hola desde el teclado$" <<< "$v")" = 1 ] && grep -q "^            22  copia.txt$" <<< "$v" \
   && grep -q "^/sata0/prueba> " <<< "$v" \
   && grep -q "^creardir: «/nada»: es de solo leer .*(EROFS, error 30 de Linux)$" <<< "$v" \
   && grep -q "^  listar \[RUTA...\]  " <<< "$v" && grep -q "^También se entienden con los nombres de otros sistemas: dir y ls (listar),$" <<< "$v" \
   && grep -q "^6 por 7 son 42.$" <<< "$v" && demo_hora "$v" "$HM0" "$HM1" "$HOY" \
   && grep -q "^  argc = 3: HOLA uno dos$" <<< "$v" && grep -q "^HOLA: todo bien (33 pruebas)$" <<< "$v" && ! grep -q "^(HOLA " <<< "$v" \
   && grep -q "^(CUENTA ha acabado con el código 30)$" <<< "$v" \
   && grep -q "^No hay ninguna orden ni ningún programa que se llame «noexiste»" <<< "$v" \
   && grep -q "^canción ñandú pingüino àlex a@b#c$" <<< "$v" \
   && grep -q "^hola$" <<< "$v" && [ "$(grep -c "^mundo$" <<< "$v")" = 2 ] && grep -q "^limpio$" <<< "$v" && grep -q "^Hola ABCÑdef$" <<< "$v" \
   && grep -q "a medias\^C$" <<< "$v" \
   && grep -q "^  leído: una línea$" <<< "$v" && grep -q "^(HIJOS se ha cerrado por la señal 2, SIGINT: Ctrl+C)$" <<< "$v" \
   && grep -q "^  leído: otra$" <<< "$v" && grep -q "^HIJOS lee: fin del archivo$" <<< "$v" \
   && grep -q "^LUA: todo bien (16 pruebas); hoy es " <<< "$v" && grep -q "^Lua 5.5.1  Copyright (C) 1994-2026 Lua.org, PUC-Rio$" <<< "$v" \
   && grep -q "^42[[:space:]]\+ñandú$" <<< "$v" && grep -q "^MBUCLE: doy vueltas sin llamar al sistema" <<< "$v" \
   && grep -q "^(MBUCLE se ha cerrado por la señal 2, SIGINT: Ctrl+C)$" <<< "$v" \
   && grep -q "^El intérprete de órdenes ha acabado (código 0).$" <<< "$v" \
   && [ "$(mtype -i "$T/w7/fat.img" ::prueba/copia.txt 2> /dev/null)" = "hola desde el teclado" ] \
   && fsck.fat -n "$T/w7/fat.img" > "$T/w7/fsck.txt" 2>&1; then
  ok "etapa 6, el intérprete ORDENES con las teclas del monitor de QEMU (PS/2, mapa español, $(manda_teclas -n "$TECLAS7" | wc -w) teclas): ver, listar (y DIR), cd, creardir, escribir > archivo, mostrar, copiar (en el disco: fsck.fat bien), ayuda, [etapa 10 c] DEMO (6 por 7 y la hora de Madrid), EROFS, HOLA uno dos, CUENTA 3 (código 30), una que no está, «canción ñandú pingüino àlex a@b#c», Bloq Mayús, Retroceso, las flechas, la historia, Ctrl+U, Ctrl+C (en el indicador y a HIJOS: 130), Ctrl+D; [etapa 7] Lua con un guion y a mano (print(6 * 7)), y Ctrl+C a MBUCLE, que no llama al sistema; salir"
else ko "etapa 6, el intérprete no hace lo que debe (código $c): $(sed -n '/^ORDENES, el/,$p' <<< "$v" | tr -d '\b' | cut -c1-80 | paste -sd '|' | cut -c1-1500)"; fi
# [etapa 10 c] la tabla de arreglos: con «prueba=salida», el núcleo pone a
# MBUCLE un RIP no canónico justo antes de su iretq; ese iretq falla en el
# anillo 0 y, en vez de pararse el sistema, se cierra el programa (SIGSEGV)
# y el intérprete sigue
# (con KVM: el procesador de verdad falla en el iretq, en el anillo 0; con
# TCG, QEMU deja pasar el iretq y el fallo llega ya en el anillo 3, al
# ejecutar en esa dirección: también se cierra el programa, por el otro camino)
K7=""; M7="^El programa MBUCLE \(proceso [0-9]*\) ha querido volver con unos registros que no valen \(CS, SS o RIP de su marco\): se cierra \(SIGSEGV\)\.$"
# ([etapa 10 h] auditoría, vuelta 2: hay QEMU que, sin KVM, dan #GP al
# ejecutar en una dirección no canónica, y no #PF: también vale)
if [ -w /dev/kvm ]; then K7="-enable-kvm"; else M7="$M7|^El programa MBUCLE \(proceso [0-9]*\) ha intentado ejecutar en la dirección 0x8000000000000000|^El programa MBUCLE \(proceso [0-9]*\) ha hecho algo que solo puede hacer el núcleo"; fi
LINEA7="apagar sinpruebas escribir ordenes prueba=salida" con_interprete "$T/e7s.txt" 'MBUCLE{intro}{indicador}eco sigue{intro}{indicador}salir{intro}' $K7; c=$?
v=$(serie "$T/e7s.txt")
if [ $c = 85 ] && grep -qE "$M7" <<< "$v" \
   && grep -q "^(MBUCLE se ha cerrado por la señal 11" <<< "$v" && grep -q "^sigue$" <<< "$v" && grep -q "^El intérprete de órdenes ha acabado (código 0).$" <<< "$v"; then
  ok "etapa 10 c, la tabla de arreglos: el iretq de vuelta a MBUCLE con un RIP no canónico (prueba=salida$( [ -n "$K7" ] && echo ', con KVM: falla en el anillo 0')) cierra el programa (SIGSEGV), sin parar el núcleo; el intérprete sigue"
else ko "etapa 10 c, la tabla de arreglos no hace lo que debe (código $c): $(grep -E 'MBUCLE|registros que no valen|parado|sigue|intérprete' <<< "$v" | cut -c1-120 | paste -sd '|')"; fi
# lo mismo por un teclado USB (sin 8042: todo llega por tecla_hid)
TECLAS7U='echo canción ñandú a@b{intro}{indicador}echo holx{retro}a{intro}{indicador}echo Hola {bloqmayus}abc{bloqmayus}d{intro}{indicador}HOLA uno{intro}{indicador}salir{intro}'
con_interprete "$T/e7u.txt" "$TECLAS7U" -machine q35,i8042=off -device qemu-xhci,id=xhci -device usb-kbd,bus=xhci.0; c=$?
v=$(serie "$T/e7u.txt")
if [ $c = 85 ] && grep -q "^Teclado PS/2: no hay 8042" <<< "$v" && grep -q "^canción ñandú a@b$" <<< "$v" && grep -q "^hola$" <<< "$v" \
   && grep -q "^Hola ABCd$" <<< "$v" && grep -q "^  argc = 2: HOLA uno$" <<< "$v" && grep -q "^El intérprete de órdenes ha acabado (código 0).$" <<< "$v"; then
  ok "etapa 6, el intérprete con un teclado USB (sin 8042): los acentos, la ñ, AltGr, Retroceso, Bloq Mayús, HOLA uno y salir"
else ko "etapa 6, el intérprete con el teclado USB no hace lo que debe (código $c): $(sed -n '/^ORDENES, el/,$p' <<< "$v" | tr -d '\b' | cut -c1-80 | paste -sd '|' | cut -c1-800)"; fi
if [ -f $OVMF_C ] && command -v grub-mkimage > /dev/null && command -v mcopy > /dev/null; then
  "$AQUI/imagen.sh" "$T/uefi" prueba > "$T/img.txt" 2>&1 || ko "imagen.sh no hace la imagen: $(tail -2 "$T/img.txt" | paste -sd ' ')"
  # (una copia sin estrenar, para la casa de la imagen de [etapa 11 a]: desde
  # que el núcleo lee los discos virtio, los arranques de aquí abajo —que la
  # llevan como disco virtio— montan su casa y le suman «montada N veces»)
  [ -f "$T/uefi/hispa64.img" ] && cp --sparse=always "$T/uefi/hispa64.img" "$T/uefi/hispa64-nueva.img"
  # [etapa 7] (y otra sin las pruebas de musl, para las vueltas que no las necesitan)
  "$AQUI/imagen.sh" "$T/uefi-sm" prueba "apagar sinmusl" > "$T/img-sm.txt" 2>&1 || ko "imagen.sh no hace la imagen sin musl: $(tail -2 "$T/img-sm.txt" | paste -sd ' ')"
  IMG="$T/uefi/hispa64.img"
  uefi() {   # SALIDA [opciones de QEMU]
    local s=$1; shift
    rm -f "$s"; cp $OVMF_V "$T/vars.fd"
    timeout 300 qemu-system-x86_64 -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$T/vars.fd" -drive file="$IMG",format=raw,if=virtio \
      -display none -serial file:"$s" $DBG -no-reboot -nic none "$@" > /dev/null 2>&1
  }
  # ([etapa 10 e] 192 MB: con 128, GRUB no cargaba los 45 MB de la unidad: los
  # dos últimos, icudt77l.dat y libstdc++.so.6, se quedaban fuera)
  uefi "$T/uefi.txt" -m 192 -monitor none; c=$?
  S=$(serie "$T/uefi.txt")
  if [ $c = 85 ] && grep -q "Hispa-64 0.16.4 ─ Copyright" <<< "$S" && grep -q "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" <<< "$S" \
     && grep -q "^Pantalla: [0-9]* x [0-9]* puntos, 32 bits por punto" <<< "$S" && grep -q "^  consola de [0-9]* x [0-9]* letras" <<< "$S" \
     && grep -q "^  la pantalla, en 0xFFFFC00000000000, con escritura combinada (PAT)$" <<< "$S" \
     && grep -q "^  módulo del cargador: HISPA64.SIM, .*: los nombres de [0-9]* funciones (HISPA64.SIM)$" <<< "$S" \
     && grep -qE "^Memoria: ([6-9][0-9]|1[0-9][0-9]),[0-9] MB libres en [0-9]* trozos" <<< "$S" && grep -q "^Montón: 2000 reservas" <<< "$S" \
     && grep -q "^ACPI: 2.0 o más, de «BOCHS »; XSDT en 0x[0-9A-F]*, [0-9]* tablas: FACP APIC HPET MCFG .*DSDT (todas con la suma bien)$" <<< "$S" \
     && grep -q "ACPI NVS" <<< "$S" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$S"; then
    ok "por UEFI de 64 bits (OVMF + GRUB, multiboot2) con 192 MB: «$(grep '^Cargador' <<< "$S")»; «$(grep '^Memoria:' <<< "$S" | cut -d';' -f1)»; la pantalla del GOP con escritura combinada, el módulo HISPA64.SIM, RSDP 2.0 y «todo en orden»"
  else ko "por UEFI con 192 MB no dice lo que debe (código $c): $(grep -E 'Memoria:|pantalla, en|parado' <<< "$S" | paste -sd ' ')"; fi
  e7_ok "$T/uefi.txt" 1 "por UEFI (OVMF y GRUB) con 1 procesador y 192 MB"
  # [etapa 6] el USB por UEFI: OVMF deja la BAR del xHCI por encima de 4 GB, y ha usado él antes el teclado y la memoria
  copia_usb
  IMG="$T/uefi-sm/hispa64.img"
  uefi "$T/uefi6.txt" -m 512 -smp 2 -monitor none -device qemu-xhci,id=xhci -device usb-kbd,bus=xhci.0 -device usb-tablet,bus=xhci.0 \
    -drive if=none,id=u1,format=raw,file="$T/w6/usbfat.img" -device usb-storage,bus=xhci.0,drive=u1; c=$?
  S=$(serie "$T/uefi6.txt")
  if [ $c = 85 ] && grep -q "^xHCI: 00:0[0-9A-F].0 1B36:000D en 0x[0-9A-F]\{9,\} (por encima de 4 GB)$" <<< "$S" && grep -q "^USB: 3 aparatos (0 concentradores)" <<< "$S" \
     && grep -q "HID: teclado (por su descriptor, con LED)$" <<< "$S" && grep -q "HID: tableta (por su descriptor, de 0 a 32767)$" <<< "$S" \
     && grep -q "^  /usb0p1: FAT32 «USBFAT», .*; de solo leer$" <<< "$S" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$S"; then
    ok "por UEFI, el USB después de OVMF: «$(grep '^xHCI:' <<< "$S" | cut -d' ' -f4-)», el teclado, la tableta y la memoria (de solo leer)"
  else ko "por UEFI, el USB no sale (código $c): $(grep -E '^xHCI|^USB|^  /usb|parado' <<< "$S" | paste -sd '|')"; fi
  # [0.16.1] las tablas de páginas de la entrada de UEFI (C_efi_tab; sección
  # 68): GRUB entra con las suyas, que solo llegan a lo más alto del mapa de
  # memoria, y al cerrar los servicios de arranque OVMF para el xHCI, que
  # tiene la BAR por encima: «X64 Exception 0E» en el firmware. Con el
  # procesador de QEMU «de AMD» (qemu64, y el del servidor) no se veía: el mapa
  # trae lo reservado de debajo de 1 TB (0xFD00000000) y las tablas de GRUB
  # llegaban de chiripa. Con uno «de Intel», sí, si el BOOTX64.EFI es de GRUB
  # 2.14 (con el de GRUB 2.12 pasan también con el núcleo de antes: sección
  # 69): sin páginas de 1 GB (las tablas, de 2 MB) y con ellas
  for v in "2 MB:qemu64,vendor=GenuineIntel" "1 GB:qemu64,vendor=GenuineIntel,+pdpe1gb"; do
    uefi "$T/uefi-tab.txt" -m 512 -smp 2 -cpu "${v#*:}" -monitor none -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0; c=$?
    S=$(serie "$T/uefi-tab.txt")
    if [ $c = 85 ] && ! grep -q "X64 Exception" <<< "$S" && ! grep -q "^  0x000000FD00000000 - " <<< "$S" \
       && grep -q "^xHCI: 00:0[0-9A-F].0 1B36:000D en 0x[0-9A-F]\{9,\} (por encima de 4 GB)$" <<< "$S" \
       && grep -q "(por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" <<< "$S" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$S"; then
      ok "[0.16.1] por UEFI con un procesador «de Intel» (sin lo reservado de AMD en el mapa) y páginas de ${v%%:*}: el firmware cierra el xHCI de encima de 4 GB con las tablas de páginas del núcleo, sin «X64 Exception»; «$(grep '^xHCI:' <<< "$S" | cut -d' ' -f4-)»"
    else ko "[0.16.1] por UEFI con «-cpu ${v#*:}» y el xHCI (código $c): $(grep -a -E 'X64 Exception|^RIP|CR2|^xHCI|parado|^  0x000000FD' <<< "$S" | cut -c1-90 | paste -sd '|')"; fi
  done
  e4_ok "$T/uefi.txt" 1 "por UEFI (GRUB, module2) con 1 procesador"
  IMG="$T/uefi/hispa64.img"
  uefi "$T/uefi-max.txt" -m 3G -cpu max -smp 4,cores=4 -monitor none; c=$?
  S=$(serie "$T/uefi-max.txt")
  if [ $c = 85 ] && grep -q "páginas de 1 GB: sí" <<< "$S" && grep -q "; 4 procesadores lógicos en el paquete" <<< "$S" \
     && grep -q "^  0x00000001.*disponible$" <<< "$S" && grep -q "^Memoria: 2,9 GB libres" <<< "$S" && grep -q "en páginas de 1 GB: [1-9]" <<< "$S" \
     && grep -q "; de 1 GB, también$" <<< "$S" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$S" \
     && grep -q "^  procesadores (MADT): 4 encendidos (APIC 0, 1, 2, 3)$" <<< "$S" && tics_bien "$T/uefi-max.txt" "el HPET" \
     && grep -q "^IOAPIC: el temporizador 0 del HPET, por la GSI 1[6-9], al vector 0x3E: 20 de 20 interrupciones (cada 10 ms)$" <<< "$S" \
     && grep -q "^PCI (PCIe, por ECAM): [0-9]* funciones en los buses 0 a 255, 1 BAR por encima de 4 GB$" <<< "$S" \
     && grep -q "^      BAR4 0x[0-9A-F]\{9,\}, 16 KB de memoria de 64 bits (por encima de 4 GB), precargable$" <<< "$S" \
     && pci_igual "$T/uefi-max.txt" -machine q35 -m 3G -cpu max -smp 4,cores=4 -drive file="$T/uefi/hispa64.img",format=raw,if=virtio \
     && e3_bien "$T/uefi-max.txt" 4; then
    ok "por UEFI con -cpu max, 4 núcleos y 3 GB (1 por encima de 4 GB): «$(grep '^Memoria:' <<< "$S" | cut -d';' -f1)»; el mapa directo y la prueba con páginas de 1 GB; la MADT con 4; «$(grep '^Tic:' <<< "$S")»; PCIe con la BAR del disco virtio por encima de 4 GB, la misma lista que QEMU"
  else ko "por UEFI con -cpu max y 3 GB no dice lo que debe (código $c): $(grep -E 'lógicos|Memoria:|parado' <<< "$S" | paste -sd ' ') $(e3_dice "$T/uefi-max.txt")"; fi
  e4_ok "$T/uefi-max.txt" 4 "por UEFI con 4 procesadores y -cpu max"
  e7_ok "$T/uefi-max.txt" 4 "por UEFI con 4 procesadores y -cpu max (AVX con xsave)" avx
  IMG="$T/uefi-sm/hispa64.img"
  uefi "$T/uefi-8g.txt" -m 8G -cpu max -smp 8 -monitor none; c=$?
  S=$(serie "$T/uefi-8g.txt")
  if [ $c = 85 ] && grep -q "^Memoria: 7,9 GB libres" <<< "$S" && e3_bien "$T/uefi-8g.txt" 8; then
    ok "por UEFI con 8 GB y 8 procesadores: «$(grep '^Memoria:' <<< "$S" | cut -d';' -f1)»; «$(grep '^Procesadores:' <<< "$S")»; la etapa 3, bien"
  else ko "por UEFI con 8 GB y 8 procesadores no dice lo que debe (código $c): $(grep -E 'Memoria:|parado' <<< "$S" | paste -sd ' ') $(e3_dice "$T/uefi-8g.txt")"; fi
  # [etapa 2] por UEFI sin HPET (q35, el reloj de ACPI) y con «pc» (i440FX: PCI por los puertos)
  uefi "$T/uefi-sinhpet.txt" -machine q35,hpet=off -m 256 -smp 4 -monitor none; c=$?
  S=$(serie "$T/uefi-sinhpet.txt")
  if [ $c = 85 ] && grep -q "^Reloj: el reloj de ACPI (sin HPET), a 3,579 MHz$" <<< "$S" && tics_bien "$T/uefi-sinhpet.txt" "el reloj de ACPI" \
     && grep -q "^IOAPIC: el canal 0 del 8254, por la GSI 2" <<< "$S" && e3_bien "$T/uefi-sinhpet.txt" 4; then
    ok "por UEFI sin HPET (q35, 4 procesadores): el reloj de ACPI; «$(grep '^Tic:' <<< "$S")»"
  else ko "por UEFI sin HPET no dice lo que debe (código $c): $(grep -E '^Reloj|^Tic|^IOAPIC:|parado' <<< "$S" | paste -sd ' ')"; fi
  uefi "$T/uefi-pc.txt" -machine pc -m 256 -smp 2 -monitor none; c=$?
  S=$(serie "$T/uefi-pc.txt")
  if [ $c = 85 ] && grep -q "^  procesadores (MADT): 2 encendidos (APIC 0, 1)$" <<< "$S" && grep -q "^PCI (por los puertos 0xCF8): " <<< "$S" \
     && tics_bien "$T/uefi-pc.txt" "el HPET" && pci_igual "$T/uefi-pc.txt" -machine pc -m 256 -smp 2 -drive file="$T/uefi/hispa64.img",format=raw,if=virtio \
     && e3_bien "$T/uefi-pc.txt" 2; then
    ok "por UEFI con «-machine pc» (i440FX, 2 procesadores): la MADT con 2, PCI por los puertos, la misma lista que QEMU; «$(grep '^Tic:' <<< "$S")»"
  else ko "por UEFI con «pc» no dice lo que debe (código $c): $(grep -E 'MADT|^Tic|^PCI|parado' <<< "$S" | paste -sd ' ')"; fi
  # [etapa 5] por UEFI desde el disco de la imagen puesto en SATA (q35): la
  # partición EFI y la de pruebas, a la vista; un programa arrancado desde el disco
  "$AQUI/imagen.sh" "$T/uefi5" prueba "apagar escribir dir=/sata0p1 programa=/sata0p1/boot/prog/HOLACAS" > "$T/img5.txt" 2>&1 \
    || ko "imagen.sh (etapa 5) no hace la imagen: $(tail -2 "$T/img5.txt" | paste -sd ' ')"
  # ([0.13.0] HOLACAS va en HISPA64.PAQ: suelto en \boot\prog, para arrancarlo desde el disco)
  mcopy -o -i "$T/uefi5/hispa64.img@@1M" "$T/prog/HOLACAS" ::boot/prog/HOLACAS
  rm -f "$T/uefi5.txt"; cp $OVMF_V "$T/vars5.fd"
  timeout 300 qemu-system-x86_64 -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/vars5.fd" \
    -drive file="$T/uefi5/hispa64.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 -m 512 -smp 4 \
    -display none -serial file:"$T/uefi5.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
  S="$T/uefi5.txt"
  read -r i2 f2 <<< "$(sgdisk -i 2 "$T/uefi5/hispa64.img" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  # ([0.16] la EFI, de 80 MB o más: imagen.sh la hace crecer si los programas no caben)
  read -r i1 f1 <<< "$(sgdisk -i 1 "$T/uefi5/hispa64.img" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  if [ $c = 85 ] && hay $S "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" && hay $S "^    sata0p1: [0-9]*,[0-9] MB, desde el sector 2048, EFI$" \
     && hay $S "^  /sata0p1: FAT32 «HISPA64», " && hay $S "^  /sata0p2: FAT32 «PRUEBAS», " \
     && hay $S "^        BOOTX64.EFI ([0-9]* octetos)$" && hay $S "^      HISPA64.BIN ([0-9]* octetos)$" \
     && hay $S "^ARCHIVOS: 1 disco de prueba (1 escrito); todo bien" \
     && hay $S "^Programa «/sata0p1/boot/prog/HOLACAS»: acaba con el código 0, como debe" && e5_bien $S \
     && fsck_bien "$T/uefi5/hispa64.img" 2048 $(( f1 - i1 + 1 )) && fsck_bien "$T/uefi5/hispa64.img" "$i2" $(( f2 - i2 + 1 )) \
     && lo_dejado "$T/uefi5/hispa64.img" "$i2" $(( f2 - i2 + 1 )); then
    ok "etapa 5 por UEFI desde SATA (el disco de la imagen): la partición EFI a la vista (BOOTX64.EFI, HISPA64.BIN), HOLACAS arrancado desde ella, la de pruebas escrita; fsck.fat, bien en las dos"
  else ko "etapa 5 por UEFI desde SATA no sale (código $c): $(e5_dice $S) $(fsck_dice)"; fi
  # [etapa 10 e] el registro del arranque, ARRANQUE.TXT (Registro64): con
  # «registro» (aquí hay puerto serie; en un equipo sin él, sin pedirlo), en la
  # partición de pruebas del disco del que arranca; lo mismo que el puerto
  # serie, en UTF-8 y con CRLF; y el FAT, bien. (La imagen de la etapa 5
  # arranca sin «registro»: allí no debe estar.)
  "$AQUI/imagen.sh" "$T/ureg" prueba "apagar registro sinmusl" > "$T/imgreg.txt" 2>&1 \
    || ko "imagen.sh (el registro) no hace la imagen: $(tail -2 "$T/imgreg.txt" | paste -sd ' ')"
  rm -f "$T/ureg.txt"; cp $OVMF_V "$T/varsr.fd"
  timeout 300 qemu-system-x86_64 -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varsr.fd" \
    -drive file="$T/ureg/hispa64.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 -m 512 -smp 4 \
    -display none -serial file:"$T/ureg.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
  read -r r2 g2 <<< "$(sgdisk -i 2 "$T/ureg/hispa64.img" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mtype -i "$T/ureg/hispa64.img@@$((r2 * 512))" ::/ARRANQUE.TXT > "$T/ARRANQUE.TXT" 2> /dev/null
  A=$(sed '1s/^\xEF\xBB\xBF//' "$T/ARRANQUE.TXT" | tr -d '\r')
  if [ $c = 85 ] && hay "$T/ureg.txt" "^Registro: lo de arriba, en ARRANQUE.TXT de /sata0p2$" \
     && [ "$(head -c 3 "$T/ARRANQUE.TXT" | od -An -tx1 | tr -d ' ')" = efbbbf ] && grep -q $'\r$' "$T/ARRANQUE.TXT" \
     && grep -q "^Línea de órdenes: apagar registro sinmusl$" <<< "$A" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$A" \
     && [ "$(tail -1 <<< "$A")" = "(el arranque, entero)" ] \
     && [ "$(serie "$T/ureg.txt" | sed -n '/Hispa-64 0.11.* Copyright/,/^Hispa-64 etapa 11/p' | wc -l)" = "$(sed -n '/^Hispa-64 0.11.* Copyright/,/^Hispa-64 etapa 11/p' <<< "$A" | wc -l)" ] \
     && fsck_bien "$T/ureg/hispa64.img" "$r2" $(( g2 - r2 + 1 )) \
     && ! mdir -i "$T/uefi5/hispa64.img@@$((i2 * 512))" ::/ARRANQUE.TXT > /dev/null 2>&1; then
    ok "[etapa 10 e] el registro del arranque: ARRANQUE.TXT en /sata0p2 (la de pruebas del disco del que arranca), $(wc -l < "$T/ARRANQUE.TXT") líneas, las mismas que por el puerto serie, en UTF-8 y con CRLF; fsck.fat, bien; sin «registro» y con puerto serie, no se escribe"
  else ko "[etapa 10 e] el registro del arranque no sale (código $c): $(serie "$T/ureg.txt" | grep -E '^Registro|parado|MAL' | paste -sd '|'); $(wc -c < "$T/ARRANQUE.TXT") octetos; $(fsck_dice)"; fi
  # [h64-real] el informe de los dispositivos (Informe64): la imagen con
  # BIOS=1 (arranca también por la BIOS) y «informe=rapido»; por UEFI (q35,
  # 4 procesadores, el disco en SATA, la red e1000e) y por la BIOS (q35 con
  # SeaBIOS, el disco en SATA): INFORME.TXT en la de pruebas (UTF-8 con su marca y CRLF):
  # el equipo de SMBIOS («QEMU», sin el número de serie), cada aparato PCI con
  # su controlador, los _HID de ACPI, los discos leídos, la red, el pitido,
  # el resumen; «Ya está, puede apagar»; y ARRANQUE.TXT, entero; fsck.fat, bien
  BIOS=1 "$AQUI/imagen.sh" "$T/uinf" prueba "apagar informe=rapido sinmusl" > "$T/imginf.txt" 2>&1 \
    || ko "[h64-real] imagen.sh (el informe, BIOS=1) no hace la imagen: $(tail -2 "$T/imginf.txt" | paste -sd ' ')"
  read -r n2 h2 <<< "$(sgdisk -i 2 "$T/uinf/hispa64.img" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  informe_bien() {   # SERIE ARRANQUE: lo que tiene que decir
    local A
    mtype -i "$T/uinf/hispa64.img@@$((n2 * 512))" ::/INFORME.TXT > "$T/INFORME.TXT" 2> /dev/null || return 1
    mtype -i "$T/uinf/hispa64.img@@$((n2 * 512))" ::/ARRANQUE.TXT > "$T/ARRANQUE-inf.TXT" 2> /dev/null || return 1
    A=$(sed '1s/^\xEF\xBB\xBF//' "$T/INFORME.TXT" | tr -d '\r')
    [ "$(head -c 3 "$T/INFORME.TXT" | od -An -tx1 | tr -d ' ')" = efbbbf ] && grep -q $'\r$' "$T/INFORME.TXT" \
      && grep -q "^Hispa-64 [0-9.]*: informe de los dispositivos$" <<< "$A" && grep -q "^  Fabricante: QEMU$" <<< "$A" \
      && grep -q "^  Arranque: $2$" <<< "$A" && grep -q "^  SMBIOS: .*, SMBIOS [23] (" <<< "$A" \
      && grep -q "^  00:00.0 8086:.* -> puente (no necesita controlador)$" <<< "$A" \
      && grep -q " -> la pantalla del firmware (GOP o VBE), sin controlador propio ni aceleración$" <<< "$A" \
      && grep -q "^  PNP0A08: la raíz de PCI$" <<< "$A" \
      && grep -q "^Discos: [1-9][0-9]* de [1-9][0-9]* leídos bien" <<< "$A" && ! grep -q "MAL: no se puede leer" <<< "$A" \
      && grep -q "^== Resumen ==$" <<< "$A" && grep -q "^Sin controlador: [0-9]* aparatos PCI" <<< "$A" \
      && ! grep -qi "serial\|serie: [0-9A-F]\{6\}" <<< "$(grep -E '^  (Fabricante|Modelo|Placa|BIOS):' <<< "$A")" \
      && grep -q "(el informe de los dispositivos, hecho)" "$T/ARRANQUE-inf.TXT" \
      && [ "$(wc -l < "$T/ARRANQUE-inf.TXT")" -gt "$(wc -l < "$T/INFORME.TXT")" ] \
      && hay "$1" "^  Ya está, puede apagar (pulse el botón de encendido).$" \
      && fsck_bien "$T/uinf/hispa64.img" "$n2" $(( h2 - n2 + 1 ))
  }
  rm -f "$T/uinf.txt"; cp $OVMF_V "$T/varsinf.fd"
  timeout 400 qemu-system-x86_64 -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varsinf.fd" \
    -drive file="$T/uinf/hispa64.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 -m 512 -smp 4 \
    -display none -serial file:"$T/uinf.txt" -monitor none $DBG -no-reboot -nic user,model=e1000e > /dev/null 2>&1; c=$?
  if [ $c = 85 ] && informe_bien "$T/uinf.txt" "UEFI de 64 bits" && grep -q "^  ide0p2\|^  sata0p2\|leído bien" "$T/INFORME.TXT"; then
    ok "[h64-real] el informe de los dispositivos por UEFI (q35, 4 procesadores, e1000e): INFORME.TXT ($(wc -l < "$T/INFORME.TXT") líneas, UTF-8 y CRLF) en la de pruebas: «$(sed '1s/^\xEF\xBB\xBF//' "$T/INFORME.TXT" | tr -d '\r' | grep -m1 '^  Modelo:' | sed 's/^  //')», $(sed '1s/^\xEF\xBB\xBF//' "$T/INFORME.TXT" | tr -d '\r' | grep -m1 '^  SMBIOS:' | sed 's/^  //'), PCI con sus controladores, los _HID de ACPI, los discos leídos, «$(tr -d '\r' < "$T/INFORME.TXT" | grep -m1 '^Sin controlador:')»; ARRANQUE.TXT entero; «Ya está, puede apagar»; fsck.fat, bien"
  else ko "[h64-real] el informe por UEFI no sale (código $c): $(serie "$T/uinf.txt" | grep -E 'Ya está|parado|MAL' | tail -3 | paste -sd '|'); $(tr -d '\r' < "$T/INFORME.TXT" 2> /dev/null | grep -E '^  (Fabricante|Arranque|SMBIOS)' | paste -sd '|'); $(fsck_dice)"; fi
  rm -f "$T/uinfb.txt"
  timeout 400 qemu-system-x86_64 -machine q35 -drive file="$T/uinf/hispa64.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 -m 512 -smp 2 \
    -display none -serial file:"$T/uinfb.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
  if [ $c = 85 ] && grep -q "^Cargador: GRUB .*, multiboot2, con la BIOS$" <<< "$(serie "$T/uinfb.txt")" && informe_bien "$T/uinfb.txt" "BIOS (o CSM)"; then
    ok "[h64-real] la memoria USB arranca por la BIOS (q35 con SeaBIOS, SATA; boot.img en la MBR protectora y core.img en la partición 4, que busca su marca): «$(serie "$T/uinfb.txt" | grep '^Cargador')»; el informe otra vez: «$(tr -d '\r' < "$T/INFORME.TXT" | grep -m1 '^  SMBIOS:' | sed 's/^  //')»"
  else ko "[h64-real] la memoria por la BIOS no sale (código $c): $(serie "$T/uinfb.txt" | grep -E '^Cargador|Ya está|parado|MAL' | tail -3 | paste -sd '|'); $(tr -d '\r' < "$T/INFORME.TXT" 2> /dev/null | grep -E '^  (Arranque|SMBIOS)' | paste -sd '|')"; fi
  rm -f "$T/uinf/hispa64.img"
  # [etapa 4] el CD (grub-mkrescue): por BIOS (-cdrom) y por UEFI
  if command -v grub-mkrescue > /dev/null && CD=1 "$AQUI/imagen.sh" "$T/cd" prueba > "$T/cd.txt" 2>&1 && [ -s "$T/cd/hispa64-cd.iso" ]; then
    rm -f "$T/cd-bios.txt"
    timeout 300 qemu-system-x86_64 -cdrom "$T/cd/hispa64-cd.iso" -m 256 -smp 2 -display none -serial file:"$T/cd-bios.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
    if [ $c = 85 ] && grep -q "^Cargador: GRUB .*, multiboot2, con la BIOS$" <<< "$(serie "$T/cd-bios.txt")" && e4_bien "$T/cd-bios.txt" 2; then
      ok "el CD ($(( $(stat -c %s "$T/cd/hispa64-cd.iso") / 1048576 )) MB, grub-mkrescue) por BIOS (-cdrom, 2 procesadores): «$(serie "$T/cd-bios.txt" | grep '^Cargador')», los programas y «todo en orden»"
    else ko "el CD por BIOS no arranca bien (código $c): $(serie "$T/cd-bios.txt" | grep -E '^Cargador|parado' | paste -sd ' ') $(e4_dice "$T/cd-bios.txt")"; fi
    rm -f "$T/cd-uefi.txt"; cp $OVMF_V "$T/vars3.fd"
    timeout 300 qemu-system-x86_64 -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/vars3.fd" \
      -cdrom "$T/cd/hispa64-cd.iso" -m 256 -smp 4 -display none -serial file:"$T/cd-uefi.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
    if [ $c = 85 ] && grep -q "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" <<< "$(serie "$T/cd-uefi.txt")" && e4_bien "$T/cd-uefi.txt" 4; then
      ok "el CD por UEFI (OVMF, q35, 4 procesadores): «$(serie "$T/cd-uefi.txt" | grep '^Cargador')», los programas y «todo en orden»"
    else ko "el CD por UEFI no arranca bien (código $c): $(serie "$T/cd-uefi.txt" | grep -E '^Cargador|parado' | paste -sd ' ') $(e4_dice "$T/cd-uefi.txt")"; fi
    # [h64-grub214] y con el firmware de Secure Boot sin claves (apagado), que
    # protege la memoria (EFI_MEMORY_ATTRIBUTE_PROTOCOL): el GRUB 2.14 de
    # Ubuntu deja el código de sus módulos de solo leer, y relocator.mod
    # escribe en el suyo al hacer «boot»: «X64 Exception Type 0E» antes de
    # entrar en el núcleo (sección 71). El GRUB de UEFI del CD carga los
    # módulos del disco: va el relocator.mod arreglado (grubmods.py). (La
    # imagen de disco con este firmware, en la etapa 13)
    OVMF_SB=/usr/share/OVMF/OVMF_CODE_4M.secboot.fd
    if [ -f $OVMF_SB ]; then
      rm -f "$T/cd-sb.txt"; cp $OVMF_V "$T/vars3.fd"
      timeout 300 qemu-system-x86_64 -machine q35,smm=on -global driver=cfi.pflash01,property=secure,value=on -drive if=pflash,format=raw,readonly=on,file=$OVMF_SB -drive if=pflash,format=raw,file="$T/vars3.fd" \
        -cdrom "$T/cd/hispa64-cd.iso" -m 256 -smp 2 -display none -serial file:"$T/cd-sb.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
      if [ $c = 85 ] && ! grep -q "X64 Exception" <<< "$(serie "$T/cd-sb.txt")" && grep -q "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" <<< "$(serie "$T/cd-sb.txt")" && e4_bien "$T/cd-sb.txt" 2; then
        ok "[h64-grub214] el CD por UEFI con el firmware de Secure Boot sin claves (OVMF secboot: la memoria, protegida): el «boot» de GRUB entra en el núcleo sin «X64 Exception» (relocator.mod, el arreglado), los programas y «todo en orden»"
      else ko "[h64-grub214] el CD con el firmware de Secure Boot sin claves no arranca bien (código $c): $(serie "$T/cd-sb.txt" | grep -a -E 'X64 Exception|^RIP|^Cargador|parado' | cut -c1-90 | paste -sd '|') $(e4_dice "$T/cd-sb.txt")"; fi
    else echo "  (sin $OVMF_SB: no se prueba el CD con el firmware de Secure Boot)"; fi
  else ko "no se hace el CD: $(tail -2 "$T/cd.txt" | paste -sd ' ')"; fi
  # la pantalla: sin «apagar» se queda parado con todo escrito; un pantallazo
  "$AQUI/imagen.sh" "$T/uefi-p" prueba "sinmusl latido" > "$T/img2.txt" 2>&1   # ([0.13.3] con el latido: sus filas, abajo)
  rm -f "$T/pant.txt" "$T/mon.sock" "$T/pantalla.ppm"; cp $OVMF_V "$T/vars2.fd"
  timeout 120 qemu-system-x86_64 -machine q35 -m 256 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$T/vars2.fd" -drive file="$T/uefi-p/hispa64.img",format=raw,if=virtio \
    -display none -serial file:"$T/pant.txt" -monitor unix:"$T/mon.sock",server,nowait -no-reboot -nic none -smp 2 > /dev/null 2>&1 &
  q=$!
  for _ in $(seq 1 90); do grep -q "^/> " "$T/pant.txt" 2> /dev/null && break; sleep 1; done
  sleep 1
  python3 -I "$AQUI/pantallazo.py" captura "$T/mon.sock" "$T/pantalla.ppm" 2> /dev/null
  wait $q 2> /dev/null
  if [ -s "$T/pantalla.ppm" ]; then
    read -r an al am gr ve <<< "$(python3 -I "$AQUI/pantallazo.py" mira "$T/pantalla.ppm" "$T/pantalla.png")"
    if [ "${am:-0}" -gt 800 ] && [ "${gr:-0}" -gt 20000 ] && [ "${ve:-0}" -gt 300 ]; then
      ok "la consola se ve en la pantalla del GOP ($an x $al), con escritura combinada: $am puntos amarillos («Memoria: ...»), $gr grises (el texto) y $ve verdes («todo en orden»); en $T/pantalla.png"
    else ko "la pantalla no tiene la consola ($an x $al: $am amarillos, $gr grises, $ve verdes; $T/pantalla.png)"; fi
  else ko "no se ha podido sacar el pantallazo"; fi
  # [0.13.3] el latido: arriba a la derecha, una fila general y una por
  # procesador (2), dibujadas desde el tic: letras amarillas sobre azul
  if [ -s "$T/pantalla.ppm" ] && [ "${an:-0}" -ge 900 ]; then
    az=$(python3 -I "$AQUI/pantallazo.py" cuenta "$T/pantalla.ppm" $((an - 896)) 0 896 48 0000AA 8)
    aml=$(python3 -I "$AQUI/pantallazo.py" cuenta "$T/pantalla.ppm" $((an - 896)) 0 896 48 FFFF55 8)
    if [ "${az:-0}" -gt 25000 ] && [ "${aml:-0}" -gt 2000 ]; then
      ok "[0.13.3] el latido se ve arriba a la derecha (3 filas con 2 procesadores: $az puntos azules y $aml amarillos), dibujado desde el tic"
    else ko "[0.13.3] el latido no se ve en la pantalla ($az azules y $aml amarillos arriba a la derecha; $T/pantalla.png)"; fi
  else ko "[0.13.3] el latido: sin pantallazo (o de menos de 900 puntos de ancho)"; fi
  # [etapa 8] la pantalla para los programas, las ventanas y la oficina (por
  # UEFI: sin el GOP no hay /dev/fb0): MDISP con los sucesos del teclado y de
  # la tableta; VENTANAS con NOTAS (guarda en un disco exFAT), arrastrar una
  # ventana, el menú Inicio, Pluma 2 (guarda en FAT32), Cuentas 2 (una
  # fórmula, guarda), Alt+F4, salir del escritorio (la consola vuelve, con
  # el cursor) y cls (que borra de verdad). Los pantallazos, comprobados con
  # pantallazo.py (los puntos de cada color en cada sitio); las teclas, por
  # el monitor (teclas.py); el ratón, la tableta USB por QMP.
  PZ="python3 -I $AQUI/pantallazo.py"
  # ([etapa 11 a] sin la casa: así C: de la oficina es el disco de prueba, como antes)
  OFICINA_HOY=1 "$AQUI/imagen.sh" "$T/uefi-e8" prueba "apagar sinpruebas escribir ordenes sincasa" > "$T/img-e8.txt" 2>&1 || ko "imagen.sh no hace la imagen de la etapa 8: $(tail -2 "$T/img-e8.txt" | paste -sd ' ')"
  rm -f "$T/e8fat.img" "$T/e8exfat.img"
  truncate -s 48M "$T/e8fat.img" && mkfs.fat -F 32 -n DATOS "$T/e8fat.img" > /dev/null && mmd -i "$T/e8fat.img" ::/DOCUMENT
  echo "volumen exFAT de la etapa 8" > "$T/e8leeme.txt"
  python3 -I "$AQUI/programas/hazexfat.py" "$T/e8exfat.img" $(( 32 * 1048576 )) 0 EXFAT8 LEEME.TXT="$T/e8leeme.txt" > /dev/null
  S8="$T/e8.txt"; M8="$T/mon8.sock"; Q8="$T/qmp8.sock"
  rm -f "$S8" "$M8" "$Q8" "$T"/e8-*.ppm; cp $OVMF_V "$T/vars8.fd"
  timeout 400 qemu-system-x86_64 -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$T/vars8.fd" -drive file="$T/uefi-e8/hispa64.img",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$T/e8fat.img",format=raw,if=none,id=d1 -device ide-hd,drive=d1,bus=ide.1 \
    -drive file="$T/e8exfat.img",format=raw,if=none,id=d2 -device ide-hd,drive=d2,bus=ide.2 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S8" \
    -monitor unix:"$M8",server,nowait -qmp unix:"$Q8",server,nowait $DBG -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
  q=$!
  # [etapa 11 b] la hora de Madrid al empezar (el reloj de la barra tiene que dar esta o una de después)
  H8A=$(TZ=Europe/Madrid date +%s)
  espera8() {   # PATRÓN SEGUNDOS: hasta que la salida lo tenga (o se acabe el plazo)
    local i
    for i in $(seq 1 $(( $2 * 5 ))); do serie "$S8" | grep -q "$1" && return 0; sleep 0.2; done
    return 1
  }
  teclas8() { python3 -I "$AQUI/programas/teclas.py" "$M8" "$@" 2> /dev/null; sleep 0.3; }
  raton8() {   # X Y [clic]: la tableta en el punto (X, Y) de la pantalla de 1280 x 800, y un clic
    python3 -I - "$Q8" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
if len(sys.argv) > 4:
    time.sleep(0.15)
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
    sleep 0.4
  }
  boton8() {   # 1 o 0: el izquierdo, pulsado o soltado
    python3 -I - "$Q8" "$1" <<'PY' 2> /dev/null
import json, socket, sys
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": [{"type": "btn", "data": {"button": "left", "down": sys.argv[2] == '1'}}]}}) + '\n'); f.flush(); f.readline()
PY
    sleep 0.3
  }
  foto8() { $PZ foto "$M8" "$T/e8-$1.ppm" 2> /dev/null; }
  bien8=1
  paso8() { if ! espera8 "$1" "$2"; then bien8=0; echo "  (etapa 8: no llega «$1»)"; fi; }
  paso8 "^/> " 150
  # /dev/input/event0 con un programa: MDISP lee 6 sucesos (la a, la tableta, la ñ)
  teclas8 'MDISP sucesos 7{intro}'; paso8 "^MDISP: esperando 7 sucesos" 20
  teclas8 'a'; raton8 640 400; teclas8 'ñ'; paso8 "^MDISP: 7 sucesos" 20; teclas8 '{retro}'
  # (si llega antes el soltar del Intro de la orden, se salta: lo de la a en adelante)
  EV8=$(serie "$S8" | grep '^suceso: ' | sed '/^suceso: tecla 30 1$/,$!d' | head -6 | paste -sd '|')
  # el escritorio con NOTAS, que escribe en el disco exFAT
  teclas8 'VENTANAS NOTAS=/sata2/NOTA.TXT{intro}'; paso8 "ventana nueva «Notas" 60
  sleep 2
  teclas8 'Hola, exFAT: ñandú y pingüino.{intro}Otra línea.{ctrl-g}'; paso8 "^NOTAS: guardado (" 20
  sleep 1; foto8 notas
  # arrastrar la ventana por su título: de (300, 33) a (500, 133)
  raton8 300 33; boton8 1; raton8 400 83; raton8 500 133; boton8 0; paso8 "movida a (240, 148)" 10
  sleep 1; foto8 movida
  teclas8 '{esc}'; paso8 "ventana fuera «Notas" 15
  # el menú Inicio con el ratón, y Pluma desde él ([etapa 10 d] el título que
  # dice VENTANAS al verla puede ser ya el del documento, «Documento1 - Pluma»:
  # lo pone Pluma enseguida, y depende de quién llegue antes)
  raton8 50 783 clic; paso8 "menú Inicio abierto" 10
  sleep 1; foto8 inicio
  raton8 $(xy_inicio "$S8" PLUMA) clic; paso8 "ventana nueva «\(.* - \)\?Pluma»" 60; paso8 "^pluma: lista" 30
  sleep 2
  teclas8 'Carta de prueba: ñandú y pingüino.{ctrl-g}'; paso8 "^pluma: cuadro «Guardar como»" 20
  sleep 1; teclas8 'carta{intro}'; paso8 "^pluma: guardado C:.DOCUMENT.carta.PLU" 20
  sleep 1; foto8 pluma
  teclas8 '{alt-f4}'; paso8 "^pluma: adiós" 20
  # Cuentas, con una fórmula
  raton8 50 783 clic; sleep 0.5; paso8 "la opción «CUENTAS»" 10; raton8 $(xy_inicio "$S8" CUENTAS) clic; paso8 "ventana nueva «\(.* - \)\?Cuentas»" 60; paso8 "^cuentas: lista" 30
  sleep 2
  teclas8 '12{intro}30{intro}=A1*A2+1{intro}'; sleep 2; foto8 cuentas
  teclas8 '{ctrl-g}'; paso8 "^cuentas: cuadro «Guardar como»" 20
  sleep 1; teclas8 'libro{intro}'; paso8 "^cuentas: guardado " 20
  teclas8 '{alt-f4}'; paso8 "ventana fuera «libro" 20
  # [accesorios 64] la Calculadora y el Bloc de notas desde el menú Inicio, con el
  # teclado español (ñ, \, @ y €); el Bloc guarda en el disco FAT32 (Guardar como:
  # nota.txt, el nombre de serie)
  acc8=1
  pasoa8() { if ! espera8 "$1" "$2"; then acc8=0; echo "  (accesorios: no llega «$1»)"; fi; }
  raton8 50 783 clic; sleep 0.5; pasoa8 "la opción «CALCULADORA»" 10; raton8 $(xy_inicio "$S8" CALCULADORA) clic; pasoa8 "^calculadora: lista" 60
  sleep 2; teclas8 '12+30='; pasoa8 "^calculadora: pantalla 42$" 15
  sleep 1; foto8 calculadora
  teclas8 '{alt-f4}'; pasoa8 "^calculadora: adiós" 20
  raton8 50 783 clic; sleep 0.5; pasoa8 "la opción «BLOC»" 10; raton8 $(xy_inicio "$S8" BLOC) clic; pasoa8 "^bloc: lista" 60
  sleep 2; teclas8 'Año ñ \ @ €{ctrl-g}'; pasoa8 "^bloc: cuadro «Guardar como»" 20
  sleep 1; teclas8 '{intro}'; pasoa8 "^bloc: guardado " 20
  sleep 1; foto8 bloc
  teclas8 '{alt-f4}'; pasoa8 "^bloc: adiós" 20
  # salir del escritorio: la consola otra vez; cls la borra y el cursor se ve
  raton8 50 783 clic; sleep 0.8; raton8 $(xy_inicio "$S8" Consola) clic; paso8 "fuera; la pantalla vuelve a la consola" 20
  paso8 "^/> " 10; sleep 1; foto8 consola
  teclas8 'cls{intro}'; sleep 1.5; foto8 cls
  teclas8 'salir{intro}'
  wait $q; c=$?
  V8=$(serie "$S8")
  H8B=$(TZ=Europe/Madrid date +%s)
  # lo que se ve, en los pantallazos
  r() { $PZ "$@" 2> /dev/null || echo 0; }
  n_tit=$(r cuenta "$T/e8-notas.ppm" 40 21 768 24 1F3F6E)          # el título de la activa (oscuro)
  n_txt=$(r oscuros "$T/e8-notas.ppm" 48 52 400 40)                 # el texto escrito
  n_ini=$(r cuenta "$T/e8-notas.ppm" 4 770 92 26 2E7D32 6)          # el botón Inicio
  n_mov=$(r cuenta "$T/e8-movida.ppm" 240 121 768 24 1F3F6E)        # el título, donde se ha llevado
  n_dif=$(r difiere "$T/e8-notas.ppm" "$T/e8-movida.ppm" 0 0 1280 766)
  # la cabecera del menú Inicio ([h64-menu-inicio] donde diga VENTANAS: su azul
  # oscuro, de 1B3656 a 25507C, a la derecha del círculo del usuario)
  read -r cy8 cx8 cal8 <<< "$(serie "$S8" | grep -o '^VENTANAS: menú Inicio: la cabecera en y=[0-9]* (filas de [0-9]*) x=[0-9]* an=[0-9]* al=[0-9]*' | head -1 \
    | sed 's/.*y=\([0-9]*\) .* x=\([0-9]*\) an=[0-9]* al=\([0-9]*\)$/\1 \2 \3/')"
  n_men=$(r cuenta "$T/e8-inicio.ppm" $(( ${cx8:-8} + 60 )) $(( ${cy8:-20} + 4 )) 200 $(( ${cal8:-78} - 8 )) 20456A 20)
  n_plu=$(r cuenta "$T/e8-pluma.ppm" 240 170 780 500 FFFFFF)        # la página de Pluma
  # ([Oficina 64] con la cinta, la primera línea de Pluma queda en y=246..261 y
  # las filas 1 a 3 de Cuentas en y=174..233: capturas_oficina.sh)
  n_plt=$(r oscuros "$T/e8-pluma.ppm" 320 236 600 40)              # lo escrito en ella
  n_cue=$(r oscuros "$T/e8-cuentas.ppm" 56 172 90 62)               # las cifras de A1 a A3
  n_con=$(r cuenta "$T/e8-consola.ppm" 0 0 1280 800 AAAAAA)         # la consola, otra vez
  n_cls=$(r cuenta "$T/e8-cls.ppm" 0 0 1280 800 AAAAAA)             # tras cls: «/> » y el cursor
  n_cur=$(r cuenta "$T/e8-cls.ppm" 24 14 8 2 AAAAAA)                # el cursor: una raya debajo de la casilla 3 de la primera fila
  if [ $c = 85 ] && [ $bien8 = 1 ] \
     && [ "$EV8" = "suceso: tecla 30 1|suceso: letra 97|suceso: tecla 30 0|suceso: posición x 640|suceso: posición y 400|suceso: tecla 39 1" ]; then
    ok "etapa 8, /dev/input/event0 (MDISP, con EVIOCGRAB): la a (KEY_A pulsada, EV_LETRA 97, soltada), la tableta en (640, 400) y la ñ"
  else ko "etapa 8, /dev/input/event0 no da lo que debe (código $c): $EV8"; fi
  if [ $bien8 = 1 ] && [ "$n_tit" -gt 8000 ] && [ "$n_txt" -gt 300 ] && [ "$n_ini" -gt 1500 ] && [ "$n_mov" -gt 8000 ] && [ "$n_dif" -gt 50000 ] && [ "$n_men" -gt 8000 ] \
     && [ "$(python3 -I "$AQUI/programas/miraexfat.py" "$T/e8exfat.img" tipo NOTA.TXT 2> /dev/null)" = "$(printf 'Hola, exFAT: ñandú y pingüino.\nOtra línea.')" ] \
     && python3 -I "$AQUI/programas/miraexfat.py" "$T/e8exfat.img" > /dev/null 2>&1; then
    ok "etapa 8, VENTANAS y NOTAS: la ventana (título de la activa: $n_tit puntos oscuros; $n_txt de letra), la barra con Inicio ($n_ini), arrastrada por el título a (240, 148) ($n_dif puntos cambian), el menú Inicio con el ratón; NOTA.TXT guardado en el disco exFAT (miraexfat: bien, lo escrito con ñ y ü)"
  else ko "etapa 8, VENTANAS y NOTAS no hacen lo que deben: título $n_tit, letra $n_txt, Inicio $n_ini, movida $n_mov/$n_dif, menú $n_men; $(grep -E '^VENTANAS|^NOTAS|parado' <<< "$V8" | tail -6 | paste -sd '|')"; fi
  if [ $bien8 = 1 ] && [ "$n_plu" -gt 150000 ] && [ "$n_plt" -gt 400 ] && [ "$n_cue" -gt 60 ] && mdir -i "$T/e8fat.img" ::/DOCUMENT/carta.PLU > /dev/null 2>&1 \
     && [ "$(mtype -i "$T/e8fat.img" ::/DOCUMENT/carta.PLU | head -c 4 | od -An -c | tr -d ' ')" != "" ] \
     && mdir -b -i "$T/e8fat.img" ::/DOCUMENT 2> /dev/null | grep -qi 'libro' && fsck.fat -n "$T/e8fat.img" > /dev/null 2>&1; then
    ok "etapa 8, la oficina de Hispa-Pentium con so_hispa64.c: Pluma 2 (desde el menú Inicio; escrito y guardado en FAT32: DOCUMENT/carta.PLU, $(mdir -i "$T/e8fat.img" ::/DOCUMENT/carta.PLU 2> /dev/null | grep -i carta | awk '{print $3}') octetos), Cuentas 2 (12, 30 y =A1*A2+1; guardado: $(mdir -b -i "$T/e8fat.img" ::/DOCUMENT | grep -i libro | sed 's|.*/||')), Alt+F4; fsck.fat sin quejas"
  else ko "etapa 8, Pluma o Cuentas no hacen lo que deben: página $n_plu, letra $n_plt, celdas $n_cue; $(grep -E '^pluma|^cuentas|parado' <<< "$V8" | tail -6 | paste -sd '|'); $(mdir -b -i "$T/e8fat.img" ::/DOCUMENT 2>&1 | paste -sd ' ')"; fi
  # [Oficina 64] en Hispa-64, la oficina de hoy: la cinta, el tema claro y el
  # diccionario de la unidad (docs/64/HISPA-64.md, «La Oficina 64»)
  if grep -q "^pluma: tema claro, letra 14" <<< "$V8" && grep -q "^pluma: cinta: y=" <<< "$V8" && grep -q "^pluma: diccionario /DICCIO.DAT" <<< "$V8" \
     && grep -q "^cuentas: tema claro" <<< "$V8" && grep -q "^cuentas: cinta: y=" <<< "$V8"; then
    ok "[Oficina 64] Pluma y Cuentas con el aspecto de hoy en Hispa-64 (la cinta: $(grep -m1 -o '^pluma: cinta: .*' <<< "$V8" | sed 's/^pluma: cinta: //' | cut -c1-80)...; el tema claro, la letra 14) y el corrector con /DICCIO.DAT"
  else ko "[Oficina 64] Pluma y Cuentas sin el aspecto de hoy: $(grep -E '^(pluma|cuentas): (tema|cinta|diccionario|sin diccionario)' <<< "$V8" | head -4 | paste -sd '|')"; fi
  # [Oficina 64] en el anfitrión (Linux, ASan y UBSan): los temas y su contraste, la
  # cinta, el corrector, el guardado automático y la recuperación, el PDF al
  # momento, el oscuro de Cuentas, y el clásico sin pedir nada (oficina/pruebas_hoy.sh)
  if nice bash "$AQUI/../nucleo32/oficina/pruebas_hoy.sh" "$T/oficina64" > "$T/oficina64.txt" 2>&1; then
    ok "[Oficina 64] en el anfitrión: $(tail -1 "$T/oficina64.txt" | sed 's/^== //') (los temas con el contraste de las WCAG, la cinta, el corrector, el guardado automático y la recuperación en Pluma y Cuentas, el PDF al momento, el oscuro, el clásico de Hispa-Pentium)"
  else ko "[Oficina 64] en el anfitrión: $(grep 'MAL' "$T/oficina64.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/oficina64.txt")"; fi
  # [Oficina 64, 2.ª tanda] las letras del sistema en Hispa-64 (/LETRAS.TAR y
  # /LETRAS2.TAR de la unidad: 60 letras), y en el anfitrión: las letras, la
  # sustitución por medidas, Cuentas con .XLSX y .ODS (34 fórmulas), Pluma con
  # .DOCX y .ODT a PDF, el selector, los sinónimos y el índice (oficina/pruebas_letras.sh)
  if grep -q "^pluma: letras: 100 de LETRAS.TAR" <<< "$V8" && grep -q "^cuentas: letras: 100 de LETRAS.TAR" <<< "$V8"; then
    ok "[Oficina 64] las letras del sistema en Hispa-64: $(grep -m1 -o '^pluma: letras: .*' <<< "$V8" | sed 's/^pluma: letras: //') en Pluma y en Cuentas"
  else ko "[Oficina 64] sin las letras del sistema en Hispa-64: $(grep -E '^(pluma|cuentas): letras' <<< "$V8" | head -2 | paste -sd '|')"; fi
  if nice bash "$AQUI/../nucleo32/oficina/pruebas_letras.sh" "$T/letras64" > "$T/letras64.txt" 2>&1; then
    ok "[Oficina 64] las letras y la oficina de hoy en el anfitrión: $(tail -1 "$T/letras64.txt" | sed 's/^== //') (las letras y su licencia, la sustitución por medidas, 34 fórmulas en .XLSX y .ODS, .DOCX y .ODT a PDF, el selector, los sinónimos, el índice)"
  else ko "[Oficina 64] las letras y la oficina de hoy en el anfitrión: $(grep 'MAL' "$T/letras64.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/letras64.txt")"; fi
  # [Correo y Agenda 64] en el anfitrión (Linux, ASan y UBSan): el motor del
  # Correo con TLS de BearSSL contra el servidor de pruebas, la bandeja y su
  # aviso, la ventana de hoy (recibir, leer, buscar, escribir con ñ, \ y @,
  # el borrador que se guarda solo y se recupera, enviar); y la Agenda
  # (agenda64/pruebas_agenda64.sh: .ICS, festivos, CalDAV y CardDAV, el vigía)
  if nice bash "$AQUI/programas/correo64/pruebas/pruebas_correo64.sh" "$T/correo64" > "$T/correo64.txt" 2>&1; then
    ok "[Correo 64] en el anfitrión: $(tail -1 "$T/correo64.txt")"
  else ko "[Correo 64] en el anfitrión: $(grep 'MAL' "$T/correo64.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/correo64.txt")"; fi
  if [ -x "$AQUI/programas/agenda64/pruebas_agenda64.sh" ]; then
    if nice bash "$AQUI/programas/agenda64/pruebas_agenda64.sh" "$T/agenda64" > "$T/agenda64.txt" 2>&1; then
      ok "[Agenda 64] en el anfitrión: $(tail -1 "$T/agenda64.txt")"
    else ko "[Agenda 64] en el anfitrión: $(grep 'MAL' "$T/agenda64.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/agenda64.txt")"; fi
  fi
  # [accesorios 64] en Hispa-64 (lo de arriba) y en el anfitrión (Linux, ASan y
  # UBSan: programas/accesorios/pruebas_accesorios.sh)
  NA8=$(mtype -i "$T/e8fat.img" ::/DOCUMENT/nota.txt 2> /dev/null)
  if [ "$acc8" = 1 ] && [ "$NA8" = 'Año ñ \ @ €' ] && [ "$(r oscuros "$T/e8-calculadora.ppm" 100 100 900 500)" -gt 1000 ]; then
    ok "[accesorios 64] en Hispa-64: la Calculadora desde el menú Inicio (12+30= da 42, con el teclado) y el Bloc de notas (escrito «$NA8» y guardado en FAT32: DOCUMENT/nota.txt)"
  else ko "[accesorios 64] en Hispa-64: nota.txt «$NA8»; $(grep -E '^(calculadora|bloc): (lista|pantalla|guardado|aviso)' <<< "$V8" | tail -4 | paste -sd '|')"; fi
  if nice bash "$AQUI/programas/accesorios/pruebas_accesorios.sh" "$T/accesorios64" > "$T/accesorios64.txt" 2>&1; then
    ok "[accesorios 64] en el anfitrión: $(tail -1 "$T/accesorios64.txt" | sed 's/^== //') (la Calculadora, el Reloj y su vigía, el Mapa de caracteres, el Bloc de notas con su recuperación, el Lector de PDF con los formularios)"
  else ko "[accesorios 64] en el anfitrión: $(grep 'MAL' "$T/accesorios64.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/accesorios64.txt")"; fi
  # [Oficina 64, tanda 3] en el anfitrión (Linux, ASan y UBSan): Presentaciones,
  # Publicaciones, Datos y Facturas (programas/oficina64/pruebas_*.sh; los
  # cuatro en la misma carpeta: se compila una vez)
  for o64p in presenta publica datos facturas; do
    if nice bash "$AQUI/programas/oficina64/pruebas_$o64p.sh" "$T/oficina64-3" > "$T/o64-$o64p.txt" 2>&1; then
      ok "[Oficina 64, tanda 3] $o64p en el anfitrión: $(tail -1 "$T/o64-$o64p.txt" | sed 's/^== //')"
    else ko "[Oficina 64, tanda 3] $o64p en el anfitrión: $(grep 'MAL' "$T/o64-$o64p.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/o64-$o64p.txt")"; fi
  done
  # [etapa 11 b] el reloj de la barra: la hora local (zona Europa/Madrid, la de omisión; [0.15.2] el reloj de QEMU en UTC, como viene), no la UTC
  RB8=$(grep -o '^VENTANAS: la barra: el reloj, las [0-9][0-9]:[0-9][0-9]$' <<< "$V8" | head -1 | grep -o '[0-9:]*$')
  RV8=0
  if [ -n "$RB8" ]; then
    for h in $(seq $(( H8A / 60 )) $(( H8B / 60 ))); do
      [ "$(TZ=Europe/Madrid date -d @$(( h * 60 )) +%H:%M)" = "$RB8" ] && RV8=1
    done
  fi
  VER8=$(sed -n 's/^ *constante VERSIÓN = "\(.*\)"$/\1/p' "$AQUI/hispa64.cas")
  if [ $RV8 = 1 ] && grep -q "^VENTANAS: ventana nueva" <<< "$V8" && grep -q "^VENTANAS: el fondo: Hispa-64, versión $VER8$" <<< "$V8"; then
    ok "etapa 11 b, el reloj de la barra del escritorio: las $RB8, la hora de Madrid (localtime, no la UTC: $(TZ=UTC date -d @"$H8A" +%H:%M) en UTC al empezar); el fondo dice «versión $VER8» (la de uname)"
  else ko "etapa 11 b, el reloj de la barra no da la hora de Madrid o el fondo no dice la versión: «$RB8» (entre $(TZ=Europe/Madrid date -d @"$H8A" +%H:%M) y $(TZ=Europe/Madrid date -d @"$H8B" +%H:%M)); $(grep '^VENTANAS: el fondo' <<< "$V8")"; fi
  if [ $bien8 = 1 ] && [ "$n_con" -gt 20000 ] && [ "$n_cls" -lt 400 ] && [ "$n_cls" -gt 20 ] && [ "$n_cur" = 16 ] \
     && grep -q "^VENTANAS: fuera; la pantalla vuelve a la consola$" <<< "$V8"; then
    ok "etapa 8, salir del escritorio: la consola vuelve entera ($n_con puntos grises); cls la borra de verdad (quedan $n_cls: «/> » y el cursor, una raya de 8 x 2 debajo de la casilla)"
  else ko "etapa 8, la consola al salir del escritorio no está bien: $n_con grises, tras cls $n_cls, el cursor $n_cur"; fi
else
  echo "  (sin OVMF, grub-mkimage o mtools: no se prueba el arranque por UEFI)"
fi

# ---- [etapa 9] la red: e1000, e1000e, virtio-net y la Realtek (con la
# RTL8139C+ de QEMU, «realtek=ensayo»), por la red de usuario de QEMU (slirp:
# el anfitrión es 10.0.2.2), con 1, 2, 4 y 8 procesadores; los servidores de
# prueba (programas/red/servidores.py) en el anfitrión: HTTP, HTTPS (con una
# autoridad de prueba), NTP (una hora adelantada), eco y, si se puede, DNS
# (en 127.0.0.1:53, con IP fija); el eco al revés (el servidor en Hispa-64,
# por hostfwd); y RED.PRB, las órdenes que corre el núcleo (prred64.cas) ----
R9=$T/red9; mkdir -p "$R9"; SRV=$AQUI/programas/red/servidores.py; PIDS9=""
head -c 1048576 /dev/urandom > "$R9/a.bin"; SHA9=$(sha256sum "$R9/a.bin" | cut -c1-64)
rm -rf "$R9/certs"; python3 -I "$SRV" certs "$R9/certs" anfitrion.prueba > /dev/null 2>&1; cp "$R9/certs/ca.pem" "$R9/CA.PEM" 2> /dev/null
srv9() {   # VARIABLE MODO ARGUMENTOS...: arranca un servidor y deja su puerto en VARIABLE
  local v=$1 k=0; shift
  (cd "$R9" && exec python3 -I "$SRV" "$@") > "$R9/srv_$1.txt" 2>&1 & PIDS9="$PIDS9 $!"
  until grep -q '^listo' "$R9/srv_$1.txt" 2> /dev/null || [ $k -gt 50 ]; do sleep 0.2; k=$((k + 1)); done
  eval "$v=$(grep -o '^listo [0-9]*' "$R9/srv_$1.txt" | grep -o '[0-9]*$')"
}
PH9=""; PS9=""; PN9=""; PE9=""; PD9=""
srv9 PH9 http 0 a.bin; srv9 PS9 https 0 a.bin certs/servidor.pem certs/servidor.key; srv9 PN9 ntp 0 3600; srv9 PE9 eco 0
srv9 PD9 dns 53 10.0.2.2
PH6=""; srv9 PH6 http6 0 a.bin               # [etapa 10 c] HTTP por IPv6 (en ::1, que es fec0::2 para el invitado)
red9() {   # SALIDA NIC CPUS LÍNEA [dns]: arranca con RED.PRB y el cliente del eco
  local s=$1 nic=$2 n=$3 l=$4 m="RED.PRB,CA.PEM"
  if [ -n "${PRB9:-}" ]; then cp "$PRB9" "$R9/RED.PRB"; else   # [etapa 10 b] otras órdenes
  {
    echo "PING -c 3 -i 200 10.0.2.2"
    echo "IFCONFIG"
    echo "DESCARGA http://10.0.2.2:$PH9/a.bin"
    echo "DESCARGA http://10.0.2.2:$PH9/trozos"
    echo "DESCARGA -c /CA.PEM -n anfitrion.prueba https://10.0.2.2:$PS9/a.bin"
    echo "=4 DESCARGA https://10.0.2.2:$PS9/a.bin"
    if [ "${5:-}" = dns ]; then
      echo "DESCARGA -o /dev/null -c /CA.PEM https://anfitrion.prueba:$PS9/a.bin"
      echo "PING -c 1 anfitrion.prueba"
      echo "=2 DESCARGA http://noexiste.zz/"
    fi
    echo "NTP -p $PN9 10.0.2.2"
    echo "ECO cliente 10.0.2.2 $PE9 1000000"
    echo "ECO servidor 7000 1"
  } > "$R9/RED.PRB"
  fi
  for f in "$T"/prog/*; do m="$m,$f"; done
  # [etapa 10] la red por USB: usb-net (CDC-ECM) detrás de un xHCI
  local nicq="-nic user,model=$nic,hostfwd=tcp:127.0.0.1:$((${PUERTO9:-17000} + n))-:7000"
  [ "$nic" = usb-net ] && nicq="-device qemu-xhci,id=xhci -netdev user,id=u0,hostfwd=tcp:127.0.0.1:$((${PUERTO9:-17000} + n))-:7000 -device usb-net,netdev=u0,bus=xhci.0"
  rm -f "$s" "$s.eco"
  # [etapa 10 h] el cliente del eco, solo cuando el invitado ya escucha (su
  # «ECO: escuchando» en el puerto serie). Antes se conectaba desde el
  # principio y, sin respuesta en 30 s, lo dejaba y probaba otra vez: pero esa
  # conexión no se pierde, la tiene QEMU (slirp acepta en el anfitrión y manda
  # el SYN al invitado, que aún no tiene red, y lo repite hasta 75 s); si una
  # de esas repeticiones llegaba justo después del listen, el invitado se
  # quedaba con la conexión vieja (con sus 100 KB y su FIN, que slirp guarda)
  # y la devolvía entera a un cliente que ya no estaba: «1 conexiones, 102400
  # octetos devueltos» y ningún .eco. Con 8 procesadores el invitado llega al
  # listen a los ~30 s, justo el plazo del primer intento: de ahí que fallara a
  # veces desde que el arranque fue un poco más deprisa (etapa 10 g). Si el
  # invitado se da cuenta (EPIPE), no la cuenta y espera otra; si slirp ya lo
  # había aceptado todo, no se puede dar cuenta: igual en Linux.
  ( for i in $(seq 300); do grep -aq 'ECO: escuchando' "$s" 2> /dev/null && break; sleep 1; done
    for i in $(seq 20); do python3 -I -c '
import socket, sys
s = socket.create_connection(("127.0.0.1", int(sys.argv[1])), timeout=30); d = bytes(range(256)) * 400; s.sendall(d); s.shutdown(1); r = b""
while True:
    x = s.recv(65536)
    if not x: break
    r += x
sys.exit(0 if r == d else 1)' "$((${PUERTO9:-17000} + n))" 2> /dev/null && { echo bien > "$s.eco"; break; }; sleep 1; done ) &
  local cli=$!
  (cd "$R9" && timeout 300 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$m" -append "apagar sinmusl $l" -display none -serial file:"$s" \
    -monitor none $DBG -no-reboot -m 512 -machine q35 -smp "$n" -rtc base="${RTC9:-utc}" \
    $nicq > /dev/null 2>&1); local c=$?
  kill $cli 2> /dev/null; wait $cli 2> /dev/null
  return $c
}
# ([etapa 10 d] el CMOS, de -1 a 2 s del reloj: se escribe redondeado al
# segundo más cercano, y se lee y se compara truncando los dos; con el
# servidor cargado, 2 sale en una de cada seis o siete: de 20 arranques de
# la red en cuatro vueltas, 3)
red9_bien() {   # SALIDA [dns]
  local s=$1 v; v=$(serie "$s")
  [ -n "$PH9" ] && [ -n "$PS9" ] && [ -n "$PN9" ] && [ -n "$PE9" ] \
    && grep -q "^  eth0: .*, IP 10.0.2.15/24; " <<< "$v" && grep -q "^PING 10.0.2.2: 3 enviados, 3 recibidos, 0 % perdidos" <<< "$v" \
    && grep -q "^IFCONFIG: 2 interfaces$" <<< "$v" && grep -q "^puerta de enlace: 10.0.2.2 (por eth0)$" <<< "$v" \
    && [ "$(grep -c "^DESCARGA: 1048576 octetos en .*; sha256 = $SHA9$" <<< "$v")" -ge 3 ] \
    && grep -q "^DESCARGA: TLS 1.2 (suite 0x[0-9A-F]*), certificado de «anfitrion.prueba» bien$" <<< "$v" \
    && grep -q "certificado no válido: es de otro nombre" <<< "$v" \
    && { [ "${2:-}" != dns ] || { grep -q "^PING anfitrion.prueba (10.0.2.2): 56 octetos de datos" <<< "$v" && grep -q "^PING 10.0.2.2: 1 enviados, 1 recibidos" <<< "$v" && grep -q "^Programa «=2 DESCARGA\|^Programa «DESCARGA http://noexiste.zz/»: acaba con el código 2, como debe" <<< "$v" && [ "$(grep -c "^DESCARGA: 1048576 octetos en .*; sha256 = $SHA9$" <<< "$v")" -ge 4 ]; }; } \
    && grep -q "^NTP: 10.0.2.2:$PN9 dice .*; el reloj iba 36[0-9][0-9][0-9][0-9][0-9] ms atrasado .*; puesto en hora$" <<< "$v" \
    && grep -qE "^  la hora, puesta [0-9]+ veces; el CMOS, escrito [0-9]+ veces: va (-1|0|1|2) s del reloj \(en (hora local|UTC)\)$" <<< "$v" \
    && grep -q "^ECO: 1000000 octetos de ida y vuelta, iguales" <<< "$v" && grep -q "^ECO: servidor: 1 conexiones, 102400 octetos devueltos$" <<< "$v" \
    && [ -f "$s.eco" ] \
    && ! grep -q "^Programa .*: acaba con el código [0-9]*$" <<< "$v" \
    && grep -q "^Después de la red: 0 sockets (.*0 objetos$" <<< "$v" \
    && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"
}
red9_dice() { serie "$1" | grep -E '^Red|^PING [0-9a-z.]*:|^DESCARGA: [0-9c]|^NTP:|^ECO: [0-9s]|^Programa .*código [0-9]*$|MAL|parado|^Después de la red' | cut -c1-140 | paste -sd '|' | cut -c1-1800; }
red9_ok() {   # SALIDA QUÉ [dns]
  local v; v=$(serie "$1")
  if red9_bien "$1" "${3:-}"; then
    ok "etapa 9, $2: $(grep '^Red: [0-9]' <<< "$v" | head -1 | sed 's/^Red: //; s/ (y «lo».*//'), $(grep -m1 '^Red: 00' <<< "$v" | sed 's/^Red: [0-9A-F:.]* //' | cut -d, -f1); DHCP o IP fija, PING al anfitrión ($(grep '^PING 10.0.2.2:' <<< "$v" | grep -o 'máx = [0-9,/]*')), IFCONFIG, DESCARGA por HTTP, a trozos y por HTTPS (sha256 bien; sin la autoridad, rechazado)$( [ "${3:-}" = dns ] && echo ', por su nombre con DNS (y uno que no existe: código 2)'), NTP ($(grep -o 'iba [0-9]* ms atrasado' <<< "$v"): puesto en hora), ECO de ida y vuelta (1 MB) y de servidor; sin sockets al acabar"
  else ko "etapa 9, $2 no hace lo que debe: $(red9_dice "$1")"; fi
}
if [ -n "$PH9" ] && [ -n "$PS9" ] && [ -f "$R9/CA.PEM" ]; then
  red9 "$T/e9a.txt" e1000 1 ""
  red9_ok "$T/e9a.txt" "e1000 (la de VirtualBox), 1 procesador, DHCP"
  RTC9=utc red9 "$T/e9b.txt" e1000e 2 "cmos=utc zona=UTC red=pierde"
  red9_ok "$T/e9b.txt" "e1000e (82574L, con MSI), 2 procesadores, [etapa 10] tirando uno de cada 23 segmentos que llegan (red=pierde)"
  if serie "$T/e9b.txt" | grep -qE "^  TCP \[etapa 10\], después de la red: [0-9]+ conexiones con escala de ventana, [1-9][0-9]* trozos desordenados guardados y [1-9][0-9]* juntados"; then
    ok "etapa 10, TCP: lo desordenado (red=pierde), guardado en su sitio y juntado al llegar lo que faltaba: $(serie "$T/e9b.txt" | grep -o '[0-9]* trozos desordenados guardados y [0-9]* juntados' | tail -1), y las descargas, con su sha256"
  else ko "etapa 10, TCP no guarda lo desordenado: $(serie "$T/e9b.txt" | grep '^  TCP \[')"; fi
  if [ -n "$PD9" ]; then
    RTC9=localtime red9 "$T/e9c.txt" virtio-net-pci 4 "ip=10.0.2.15/24,10.0.2.2,10.0.2.2 sindhcp cmos=local" dns
    red9_ok "$T/e9c.txt" "virtio-net, 4 procesadores, IP fija y DNS (el de prueba)" dns
  else
    RTC9=localtime red9 "$T/e9c.txt" virtio-net-pci 4 "cmos=local"
    red9_ok "$T/e9c.txt" "virtio-net, 4 procesadores (sin el DNS de prueba: el puerto 53 no se deja)"
  fi
  red9 "$T/e9d.txt" rtl8139 8 "realtek=ensayo"
  red9_ok "$T/e9d.txt" "la Realtek RTL8168 (con la RTL8139C+ de QEMU, «realtek=ensayo»), 8 procesadores"
  # [etapa 10] la red por USB: CDC-ECM (la segunda configuración de usb-net; la primera, RNDIS)
  red9 "$T/e10u.txt" usb-net 2 ""
  red9_ok "$T/e10u.txt" "[etapa 10] la red por USB (usb-net de QEMU, CDC-ECM, detrás del xHCI), 2 procesadores"
  v=$(serie "$T/e10u.txt")
  if grep -q "^Red: USB 1-[0-9]* 0525:A4A2 «RNDIS/QEMU USB Network Device», CDC-ECM (la configuración 1 de 2), MAC \(40\|52\):54:00:12:34:56, a granel por los extremos 0x82 y 0x02 (de 64 octetos), con las interrupciones del xHCI$" <<< "$v"; then
    ok "etapa 10, la red por USB: la configuración de CDC-ECM (la 2.ª de las dos: la 1.ª es RNDIS), la variante 1 de los datos, la MAC de su iMACAddress, recibir sin el mutex del aparato (el xHCI despierta al hilo «red»)"
  else ko "etapa 10, la red por USB no dice lo que debe: $(grep -E '^Red: USB|^USB|^  1-' <<< "$v" | paste -sd '|')"; fi
  # [etapa 10 b] curl (la orden) y libcurl (MCURL: la interfaz «multi»), con
  # BearSSL, contra los mismos servidores: cinco a la vez (HTTP, a trozos, cinco
  # redirecciones y HTTPS con la autoridad de prueba y --resolve), con su
  # sha256; CURL con -L, con --cacert, sin ella (las autoridades de siempre, que
  # lleva dentro: rechazado), -f con un 404 y, con el DNS de prueba, por su
  # nombre y uno que no existe
  {
    echo "MCURL -c /CA.PEM -r anfitrion.prueba:$PS9:10.0.2.2 http://10.0.2.2:$PH9/a.bin http://10.0.2.2:$PH9/trozos http://10.0.2.2:$PH9/redir5 https://anfitrion.prueba:$PS9/a.bin https://anfitrion.prueba:$PS9/trozos"
    echo "CURL -sS -L -o /dev/null -w CURL:%{http_code}:%{size_download}:%{num_redirects}\\n http://10.0.2.2:$PH9/redir5"
    echo "CURL -sS -o /dev/null -w CURL:%{http_code}:%{size_download}:%{ssl_verify_result}\\n --cacert /CA.PEM --resolve anfitrion.prueba:$PS9:10.0.2.2 https://anfitrion.prueba:$PS9/a.bin"
    echo "=60 CURL -sS -o /dev/null --resolve anfitrion.prueba:$PS9:10.0.2.2 https://anfitrion.prueba:$PS9/a.bin"
    echo "=22 CURL -sSf -o /dev/null http://10.0.2.2:$PH9/no"
    if [ -n "$PD9" ]; then
      echo "CURL -sS -o /dev/null -w CURL:%{http_code}:%{size_download}:%{remote_ip}\\n --cacert /CA.PEM https://anfitrion.prueba:$PS9/a.bin"
      echo "=6 CURL -sS http://noexiste.zz/"
    fi
  } > "$R9/CURL.PRB"
  if [ -n "$PD9" ]; then l10b="ip=10.0.2.15/24,10.0.2.2,10.0.2.2 sindhcp"; else l10b=""; fi
  PRB9=$R9/CURL.PRB red9 "$T/e10b.txt" e1000e 2 "$l10b"
  v=$(serie "$T/e10b.txt")
  if [ "$(grep -c "^MCURL: http.*: 200, 1048576 octetos; sha256 = $SHA9 (https*, HTTP/1.1)$" <<< "$v")" = 5 ] \
     && grep -q "^MCURL: 5 direcciones a la vez en [0-9]* ms, 0 mal$" <<< "$v" \
     && grep -q "^CURL:200:1048576:5$" <<< "$v" && grep -q "^CURL:200:1048576:0$" <<< "$v" \
     && grep -q "^Programa «CURL -sS -o /dev/null --resolve .*»: acaba con el código 60, como debe" <<< "$v" \
     && grep -q "^Programa «CURL -sSf -o /dev/null .*/no»: acaba con el código 22, como debe" <<< "$v" \
     && { [ -z "$PD9" ] || { grep -q "^CURL:200:1048576:10.0.2.2$" <<< "$v" && grep -q "^Programa «CURL -sS http://noexiste.zz/»: acaba con el código 6, como debe" <<< "$v"; }; } \
     && ! grep -q "^Programa .*: acaba con el código [0-9]*$" <<< "$v" \
     && grep -q "^Después de la red: 0 sockets (.*0 objetos$" <<< "$v" \
     && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
    ok "etapa 10 b, curl 8.14.1 con BearSSL (e1000e, 2 procesadores$( [ -n "$PD9" ] && echo ', IP fija y el DNS de prueba')): MCURL, cinco a la vez con la interfaz «multi» (HTTP, a trozos, 5 redirecciones, HTTPS), sha256 bien ($(grep -o 'a la vez en [0-9]* ms' <<< "$v" | head -1)); CURL con -L, --cacert y --resolve, sin la autoridad de prueba (60), -f con un 404 (22)$( [ -n "$PD9" ] && echo ', por su nombre con DNS y uno que no existe (6)'); sin sockets al acabar"
  else ko "etapa 10 b, curl no hace lo que debe: $(serie "$T/e10b.txt" | grep -E '^MCURL|^CURL:|^curl:|^Programa .*CURL|MAL|parado|^Después de la red' | cut -c1-140 | paste -sd '|' | cut -c1-1800)"; fi
  # [etapa 10 c] IPv6 por la red de usuario de QEMU (anuncia fec0::/64): la
  # dirección de SLAAC, el router y el DNS del anuncio; con el DNS de prueba,
  # el AAAA de «anfitrion6.prueba» (fec0::2), tres pings de ICMPv6 y un GET
  # por TCP sobre IPv6 (MRED6); MCURL y CURL a http://[fec0::2]:PUERTO/ (lo
  # lleva QEMU a ::1 del anfitrión), con su sha256
  if [ -n "$PH6" ]; then
    {
      [ -n "$PD9" ] && echo "MRED6 red anfitrion6.prueba $PH6"
      echo "MCURL http://[fec0::2]:$PH6/a.bin"
      echo "CURL -sS -o /dev/null -w CURL6:%{http_code}:%{size_download}:%{remote_ip}\\n http://[fec0::2]:$PH6/a.bin"
    } > "$R9/V6.PRB"
    PRB9=$R9/V6.PRB red9 "$T/e10c.txt" e1000e 2 "$l10b"
    v=$(serie "$T/e10c.txt")
    if grep -qE "^    IPv6: fec0::[0-9a-f:]+/64 \(SLAAC\), de enlace fe80::[0-9a-f:]+, router fe80::[0-9a-f:]+(, DNS [0-9a-f:]+)?; [1-9][0-9]* anuncios del router" <<< "$v" \
       && grep -q "^MCURL: http://\[fec0::2\]:$PH6/a.bin: 200, 1048576 octetos; sha256 = $SHA9 (http, HTTP/1.1)$" <<< "$v" \
       && grep -q "^CURL6:200:1048576:fec0::2$" <<< "$v" \
       && { [ -z "$PD9" ] || { grep -q "^MRED6: todo bien (5 pruebas)$" <<< "$v" && grep -q "^  anfitrion6.prueba es fec0::2 (AAAA)$" <<< "$v" \
            && grep -q "^  ping de ICMPv6 a fec0::2: 3 enviados, 3 recibidos" <<< "$v" && grep -q "^  HTTP por TCP sobre IPv6, \[fec0::2\]:$PH6: 10[0-9]* octetos" <<< "$v"; }; } \
       && ! grep -q "^Programa .*: acaba con el código [0-9]*$" <<< "$v" \
       && grep -q "^Después de la red: 0 sockets (.*0 objetos$" <<< "$v" \
       && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
      ok "etapa 10 c, IPv6 por la red de QEMU (e1000e, 2 procesadores): $(grep -m1 -oE 'IPv6: fec0::[0-9a-f:]+/64 \(SLAAC\)' <<< "$v") y el router del anuncio; MCURL y CURL a [fec0::2] (sha256 bien)$( [ -n "$PD9" ] && echo '; el AAAA del DNS de prueba, 3 pings de ICMPv6 y HTTP por TCP sobre IPv6 (MRED6)'); sin sockets al acabar"
    else ko "etapa 10 c, IPv6 por la red no hace lo que debe: $(grep -E '^    IPv6|^MRED6|^  [a-z0-9]*6.prueba|^  ping de ICMPv6|^  HTTP por|^MCURL|^CURL6|^curl:|^Programa|MAL|parado|^Después de la red' <<< "$v" | cut -c1-140 | paste -sd '|' | cut -c1-1500)"; fi
  else ko "etapa 10 c, sin el servidor de HTTP por IPv6 (::1) en el anfitrión: $(head -2 "$R9/srv_http6.txt" 2> /dev/null | paste -sd ' ')"; fi
  # la zona: la hora local con cambio de horario, y el CMOS en UTC o en hora local
  # [0.15.2] sin decir nada, en QEMU el CMOS se toma en UTC (e9a, «-rtc
  # base=utc», lo de QEMU por omisión) y con «cmos=local», en hora local (e9c,
  # «-rtc base=localtime»): en los dos, la hora de Madrid (la del anfitrión,
  # que es el E14 o el VPS, en Europe/Madrid; un minuto arriba o abajo)
  v=$(serie "$T/e9b.txt"); w=$(serie "$T/e9a.txt"); x=$(serie "$T/e9c.txt")
  hm9() { grep -aoE '[0-9]{2}/[0-9]{2}/[0-9]{4} [0-9]{2}:[0-9]{2}:[0-9]{2} CES?T' <<< "$1" | head -1 | cut -d' ' -f2 | cut -c1-5; }
  bien9() { local h; h=$(hm9 "$1"); [ -n "$h" ] && for d in -60 0 60 120 180 240 300 360 420; do [ "$(TZ=Europe/Madrid date -d "@$(( $(date +%s) - d ))" +%H:%M)" = "$h" ] && return 0; done; return 1; }
  if grep -q "zona UTC (TZ=UTC0), el CMOS en UTC$" <<< "$v" && grep -q "zona Europa/Madrid (TZ=CET-1CEST,M3.5.0,M10.5.0/3), el CMOS en UTC (QEMU)$" <<< "$w" \
     && grep -q "zona Europa/Madrid (TZ=CET-1CEST,M3.5.0,M10.5.0/3), el CMOS en hora local$" <<< "$x" \
     && grep -q "la hora: [0-9/]* [0-9:]* CE[S]*T (UTC+[12])" <<< "$w" && bien9 "$w" && bien9 "$x"; then
    ok "etapa 9, la hora: $(hm9 "$w") (Europa/Madrid; [0.15.2] QEMU con su reloj en UTC, sin decir nada) y $(hm9 "$x") con «cmos=local» y el reloj de QEMU en hora local: las dos, la de Madrid del anfitrión; y en UTC con «cmos=utc zona=UTC»"
  else ko "etapa 9, la hora y la zona no salen como deben (anfitrión: $(TZ=Europe/Madrid date +%H:%M)): $(grep -o 'la hora: .*' <<< "$w") | $(grep -o 'la hora: .*' <<< "$x") | $(grep -o 'la hora: .*' <<< "$v")"; fi
else
  ko "etapa 9: no se arrancan los servidores de prueba (servidores.py): $(cat "$R9"/srv_*.txt 2> /dev/null | head -3 | paste -sd ' ')"
fi
# shellcheck disable=SC2086
kill $PIDS9 2> /dev/null

# ---- [etapa 10] las INTx por el _PRT (Aml64 y Prt64): MIRAPRT (modelo
# linux64) con las tablas de verdad del ASUS, el Toshiba y el HP Mini (lo
# que sale, igual que prt/esperado.txt); en QEMU q35, la e1000 por la GSI
# del _PRT (los GSIA-GSIH de _CRS fijo) sin mirar cada 10 ms; con «pc» (los
# LNKA de _CRS hecho por un método), la línea y mirando ----
if python3 -I "$C/ccastel.py" "$AQUI/prt/miraprt.cas" -o "$T/miraprt.asm" -I "$C/biblioteca64/linux" -I "$C/biblioteca" -I "$AQUI" > /dev/null 2>&1 \
   && nasm -f bin "$T/miraprt.asm" -o "$T/miraprt" && chmod +x "$T/miraprt"; then
  for e in "$AQUI/i2chid/asus-gl553vd" "$AQUI/../../tests/acpi/toshiba-nb250" "$AQUI/../../tests/acpi/hp-mini-5103"; do
    echo "== $(basename "$e")"; "$T/miraprt" "$e/DSDT.BIN" "$e"/SSDT*.BIN | iconv -f CP437 -t UTF-8
  done > "$T/miraprt.txt" 2>&1
  if cmp -s "$T/miraprt.txt" "$AQUI/prt/esperado.txt"; then
    ok "etapa 10, el _PRT de las tablas de verdad (MIRAPRT, en Linux): $(grep '^MIRAPRT' "$T/miraprt.txt" | cut -d, -f1,3 | sed 's/MIRAPRT: //' | paste -sd ';' | sed 's/;/; /g') (ASUS, Toshiba y HP Mini: con la GSI escrita, por nombre y dentro del método)"
  else ko "etapa 10, MIRAPRT no da lo de prt/esperado.txt: $(diff "$T/miraprt.txt" "$AQUI/prt/esperado.txt" | head -4 | paste -sd '|')"; fi
else ko "etapa 10, no se compila MIRAPRT (prt/miraprt.cas)"; fi
v=$(serie "$T/e9a.txt")
if grep -q "^INTx: las rutas de ACPI (_PRT): 1 tablas resueltas, 128 entradas$" <<< "$v" && grep -q "^Red: 00:02.0 8086:100E .*, INTx por la GSI 2[0-3] (del _PRT)$" <<< "$v" \
   && grep -qE "^  eth0: .*; [0-9]+ tramas recibidas y [0-9]+ enviadas, [1-9][0-9]+ interrupciones$" <<< "$v" && ! grep -q "mirando cada 10 ms" <<< "$v"; then
  ok "etapa 10, la INTx por el _PRT en QEMU q35: $(grep -o 'INTx por la GSI [0-9]* (del _PRT)' <<< "$v"), $(grep '^  eth0:' <<< "$v" | tail -1 | grep -o '[0-9]* interrupciones'), sin mirar cada 10 ms"
else ko "etapa 10, la e1000 de q35 no va por la GSI del _PRT: $(grep -E '^INTx|^Red: 00|^  eth0' <<< "$v" | paste -sd '|')"; fi
mb1 "apagar sinmusl sinpruebas sinacpica" "$T/e10pc.txt" 256 -machine pc -nic user,model=e1000; c=$?
v=$(serie "$T/e10pc.txt")
if [ $c = 85 ] && grep -q "^INTx: las rutas de ACPI (_PRT): 0 tablas resueltas (y 1 sin resolver: sus enlaces los hace un método), 0 entradas$" <<< "$v" \
   && grep -q "^Red: 00:03.0 8086:100E .*, INTx por la GSI 1[01] (y mirando cada 10 ms)$" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
  ok "etapa 10, con «pc» y sinacpica (los enlaces LNKA, de _CRS hecho por un método): la línea de la configuración, y mirando cada 10 ms"
else ko "etapa 10, con «pc» la INTx no sale como debe (código $c): $(grep -E '^INTx|^Red: 00|parado' <<< "$v" | paste -sd '|')"; fi
# [etapa 11 b] y con ACPICA: el _CRS de los LNKA evaluado, la e1000 por la GSI de su enlace, sin mirar cada 10 ms
mb1 "apagar sinmusl sinpruebas" "$T/e10pca.txt" 256 -machine pc -nic user,model=e1000; c=$?
v=$(serie "$T/e10pca.txt")
if [ $c = 85 ] && grep -q "^INTx: las rutas de ACPI (_PRT): 1 tablas resueltas (1 por ACPICA, con 128 entradas por enlaces de _CRS hecho por un método), 128 entradas$" <<< "$v" \
   && grep -q "^Red: 00:03.0 8086:100E .*, INTx por la GSI 1[01] (del _PRT)$" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
  ok "etapa 11 b, con «pc» y ACPICA: el _CRS de los enlaces LNKA (un método) evaluado; la e1000 $(grep -o 'INTx por la GSI [0-9]* (del _PRT)' <<< "$v"), sin mirar cada 10 ms"
else ko "etapa 11 b, con «pc» y ACPICA la INTx no sale como debe (código $c): $(grep -E '^INTx|^Red: 00|parado' <<< "$v" | paste -sd '|')"; fi
# [etapa 10] TCP entre dos de Hispa-64 (MRED, por 127.0.0.1): la escala de
# ventana y SACK por las dos puntas; con «red=pierde», lo desordenado se
# guarda, los ACK llevan SACK, y los 256 KB de ida y vuelta salen iguales
mb1 "apagar red=pierde" "$T/e10p.txt" 512 -machine q35 -smp 2; c=$?
v=$(serie "$T/e10p.txt")
if [ $c = 85 ] && grep -q "^MRED: todo bien (126 pruebas)$" <<< "$v" && grep -q "^Programa «MRED»: acaba con el código 0, como debe" <<< "$v" \
   && grep -qE "^  TCP \[etapa 10\]: [1-9][0-9]* conexiones con escala de ventana, [1-9][0-9]* trozos desordenados guardados y [1-9][0-9]* juntados, [1-9][0-9]* ACK con SACK \(red=pierde" <<< "$v" \
   && grep -qE "^  TCP \[etapa 11\]: [1-9][0-9]* recuperaciones rápidas \(NewReno\), [1-9][0-9]* acabadas; [1-9][0-9]* ACK con SACK leídos, [0-9]* huecos repetidos por ellos; la ventana de congestión, hasta [1-9][0-9]* KB$" <<< "$v" \
   && grep -q "^  256 KB en las dos direcciones a la vez (dos hilos y poll): " <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
  ok "etapa 10, TCP de Hispa-64 a Hispa-64 (MRED por 127.0.0.1, tirando uno de cada 23): $(grep -o '[0-9]* conexiones con escala de ventana, .* ACK con SACK' <<< "$v" | head -1); [etapa 11] la congestión y los SACK al mandar: $(grep '^  TCP \[etapa 11\]:' <<< "$v" | head -1 | cut -d: -f2- | sed 's/^ //'); $(grep -o '256 KB en las dos direcciones a la vez (dos hilos y poll): [0-9,]* ms' <<< "$v"); MRED, todo bien"
else ko "etapa 10, TCP con pérdidas por 127.0.0.1 no sale (código $c): $(grep -E '^MRED|^  TCP \[|MAL|parado' <<< "$v" | head -5 | paste -sd '|')"; fi
# [0.13.1] el parón de TCP (el informe de Fable, 1): con «red=ambos» se tira
# dos veces el segundo segmento de cada conexión (el original y su reenvío),
# y así vence un plazo en las dos direcciones a la vez. Antes, la que acepta
# no medía la RTT (1 s, y doblado) y lo viejo no confirmaba nada (con las dos
# rebobinadas, un ir y venir de ACK hasta ETIMEDOUT); ahora, los 256 KB en
# menos de 1 s y ningún plazo de más de 400 ms
KV10=""; [ -w /dev/kvm ] && KV10="-enable-kvm -cpu host"
# shellcheck disable=SC2086
mb1 "apagar red=ambos" "$T/e10a.txt" 512 -machine q35 -smp 2 $KV10; c=$?
v=$(serie "$T/e10a.txt")
ms10=$(grep -o '^  256 KB en las dos direcciones a la vez (dos hilos y poll): [0-9]*' <<< "$v" | grep -o '[0-9]*$')
rto10=$(grep -o 'el plazo más largo, [0-9]* ms' <<< "$v" | grep -o '[0-9]* ms' | grep -o '[0-9]*')
tir10=$(grep -o 'red=ambos: [0-9]* tirados$' <<< "$v" | grep -o '[0-9]*')
# (4 de MRED, y más de las conexiones de MRED6 y los demás: de cada una, los dos del segundo segmento)
if [ $c = 85 ] && grep -q "^MRED: todo bien (126 pruebas)$" <<< "$v" && [ "${tir10:-0}" -ge 4 ] \
   && [ -n "$ms10" ] && [ "$ms10" -lt 1000 ] && [ -n "$rto10" ] && [ "$rto10" -le 400 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
  ok "[0.13.1] TCP con un plazo en las dos direcciones a la vez (red=ambos: $tir10 segmentos tirados): los 256 KB en $ms10 ms, el plazo más largo de $rto10 ms; $(grep -o '[0-9]* segmentos viejos que confirman algo; [0-9]* ACK a lo de fuera de la ventana, [0-9]* callados' <<< "$v")"
else ko "[0.13.1] TCP con red=ambos no sale (código $c, ${ms10:-?} ms, plazo ${rto10:-?} ms): $(grep -E '^MRED|^  TCP \[0|MAL|parado' <<< "$v" | head -5 | paste -sd '|')"; fi

# [etapa 10] la red por USB enchufada en marcha (device_add, por el monitor de
# QEMU): el vigía USB la enumera, la red la toma y DHCP le da la IP; al
# desenchufarla (device_del), sin enlace
rm -f "$T/e10hp.txt" "$T/mon10.sock"
timeout 120 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "sinmusl sinpruebas" -display none -serial file:"$T/e10hp.txt" \
  -monitor unix:"$T/mon10.sock",server,nowait $DBG -no-reboot -m 256 -machine q35 -device qemu-xhci,id=xhci -netdev user,id=u0 > /dev/null 2>&1 &
q=$!
for _ in $(seq 1 300); do grep -q "todo en orden" "$T/e10hp.txt" 2> /dev/null && break; sleep 0.2; done
python3 -I "$AQUI/pantallazo.py" orden "$T/mon10.sock" "device_add usb-net,netdev=u0,bus=xhci.0,id=un" 2> /dev/null
for _ in $(seq 1 100); do serie "$T/e10hp.txt" | grep -q "^Red: eth0: IP 10.0.2.15/24 (DHCP" && break; sleep 0.2; done
python3 -I "$AQUI/pantallazo.py" orden "$T/mon10.sock" "device_del un" 2> /dev/null
for _ in $(seq 1 50); do serie "$T/e10hp.txt" | grep -q "^Red: eth0: sin enlace" && break; sleep 0.2; done
python3 -I "$AQUI/pantallazo.py" orden "$T/mon10.sock" "quit" 2> /dev/null
wait $q 2> /dev/null
v=$(serie "$T/e10hp.txt" | tr -s ' ' | sed 's/Reloj: [0-9/]* [0-9:]* (tics: [0-9]*; ocupados: [0-9]*%) //g')
if grep -q "USB: se ha enchufado 1-[0-9]*: 0525:A4A2 «RNDIS/QEMU USB Network Device»" <<< "$v" && grep -q "^Red: USB 1-[0-9]* 0525:A4A2 .*, CDC-ECM (la configuración 1 de 2)" <<< "$v" \
   && grep -q "^Red: eth0: IP 10.0.2.15/24 (DHCP de 10.0.2.2" <<< "$v" && grep -q "USB: se ha desenchufado 1-" <<< "$v" && grep -q "^Red: eth0: sin enlace" <<< "$v" && ! grep -q "parado" <<< "$v"; then
  ok "etapa 10, la red por USB enchufada en marcha (device_add): enumerada, a la red y con IP por DHCP; desenchufada (device_del): sin enlace"
else ko "etapa 10, la red por USB en marcha no sale como debe: $(grep -E 'USB: se|^Red|parado' <<< "$v" | cut -c1-120 | paste -sd '|')"; fi
# [etapa 10 f] ARRANQUE.TXT también al pararse: con el registro ya guardado una
# vez (con los discos vistos), una parada del núcleo en otro procesador
# (prueba=parada: abrir un mutex sin cerrarlo) y un fallo de página del núcleo
# (prueba=paradafallo); el disco, uno de pruebas con /boot/HISPA64.BIN y la
# marca; con 4 procesadores (los otros 3, parados): lo de la pantalla, hasta
# «Guardando el registro...», y la última línea con el motivo; el FAT, bien
printf x > "$T/reg-hispa.bin"; printf marca > "$T/reg-marca"
for q in parada paradafallo; do
  D="$T/regpar-$q.img"
  rm -f "$D"; truncate -s 64M "$D"; sgdisk -n 1:2048:+48M -t 1:0700 "$D" > /dev/null
  mformat -i "$D@@1048576" -T 98304 -F -v PRUEBAS :: && mmd -i "$D@@1048576" ::/boot && mcopy -i "$D@@1048576" "$T/reg-hispa.bin" ::/boot/HISPA64.BIN \
    && mcopy -i "$D@@1048576" "$T/reg-marca" ::/HISPA64.PRB
  mb1 "apagar registro sinmusl prueba=$q" "$T/regpar-$q.txt" 256 -machine q35 -smp 4 -drive file="$D",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0; c=$?
  mtype -i "$D@@1048576" ::/ARRANQUE.TXT > "$T/PARADA-$q.TXT" 2> /dev/null
  A=$(sed '1s/^\xEF\xBB\xBF//' "$T/PARADA-$q.TXT" | tr -d '\r')
  if [ $q = parada ]; then cod=197; mot="(parado: un hilo abre un mutex que no ha cerrado él)"; else cod=199; mot="(parado: Fallo de página (#PF)"; fi
  if [ $c = $cod ] && hay "$T/regpar-$q.txt" "^Registro: lo de arriba, en ARRANQUE.TXT de /sata0p1$" \
     && hay "$T/regpar-$q.txt" "^Registro: guardado (hasta la línea de arriba), en ARRANQUE.TXT de /sata0p1$" \
     && grep -q "^\*\*\* Hispa-64 se ha parado: " <<< "$A" && grep -q "^En el procesador [0-9]* (APIC [0-9]*); los otros 3 se han parado.$" <<< "$A" \
     && grep -q "^Guardando el registro en ARRANQUE.TXT de /sata0p1...$" <<< "$A" && grep -qF -- "$mot" <<< "$(tail -1 <<< "$A")" \
     && [ "$(serie "$T/regpar-$q.txt" | sed -n '/^Hispa-64 0.11.* Copyright/,/^Guardando el registro/p' | wc -l)" = "$(sed -n '/^Hispa-64 0.11.* Copyright/,/^Guardando el registro/p' <<< "$A" | wc -l)" ] \
     && fsck_bien "$D" 2048 98304; then
    ok "[etapa 10 f] ARRANQUE.TXT al pararse (prueba=$q, 4 procesadores): guardado otra vez con lo de la parada, $(wc -l <<< "$A") líneas, las mismas que por el puerto serie; la última, «$(tail -1 <<< "$A" | cut -c1-70)»; fsck.fat, bien"
  else ko "[etapa 10 f] ARRANQUE.TXT al pararse (prueba=$q) no sale (código $c): $(serie "$T/regpar-$q.txt" | grep -E '^Registro|registro|parado' | paste -sd '|'); $(tail -1 <<< "$A" | cut -c1-80); $(fsck_dice)"; fi
done
# ---- [etapa 11] con KVM (si lo hay): el procesador de verdad, no el TCG de
# QEMU, que deja pasar cosas (en la 10, el SS de sysret sin el RPL 3: con KVM
# en un AMD, #GP en el iretq y el doble fallo después de HOLACAS) ----
if [ -w /dev/kvm ]; then
  # ([etapa 10 f] con las pruebas de Ladybird en la unidad: MODSK)
  MODS0=$MODS; MODS=$MODSK
  mb1 "apagar ak=todas" "$T/kvm1.txt" 512 -enable-kvm -cpu host -machine q35 -smp 4; c=$?
  MODS=$MODS0
  if [ $c = 85 ] && e4_bien "$T/kvm1.txt" 4 && e7_bien "$T/kvm1.txt" 4 && grep -qxF "$MAKT" <<< "$(serie "$T/kvm1.txt")" && mlb_bien "$(serie "$T/kvm1.txt")" \
     && serie "$T/kvm1.txt" | grep -qE "^  el reloj del núcleo: (el de KVM \(pvclock, con el TSC; sin dejarlo ir hacia atrás de un procesador a otro\)|el TSC \((invariante|de KVM, estable), sin ir hacia atrás)"; then
    ok "etapa 11, con KVM (-cpu host, q35, 4 procesadores): las etapas 4 y 7 enteras (los programas, musl, C++, la letra, MRED, MSONIDO; [etapa 10 e] Skia por su camino de $(serie "$T/kvm1.txt" | grep -o "el camino: [A-Z0-9]*" | head -1 | cut -d" " -f3) y TestAK entero: $(echo "$MAKT" | sed "s/^  //"), en $(serie "$T/kvm1.txt" | grep -o "^Programa «MAK todas»: acaba con el código 0, como debe (en [0-9]* ms" | grep -o "[0-9]* ms"); [etapa 10 f] las pruebas de LibUnicode, LibURL, LibIPC, LibCrypto y LibGfx de Ladybird: $(serie "$T/kvm1.txt" | grep -o "^  [0-9]* grupos, [0-9]* casos: .*" | tail -1 | sed "s/^  //") (MLB, lo mismo que en Linux); [etapa 10 f] el reloj del núcleo: $(serie "$T/kvm1.txt" | grep "^  el reloj del núcleo: " | cut -d: -f2- | cut -d'(' -f1 | sed 's/^ //;s/ $//'); clock_gettime, $(serie "$T/kvm1.txt" | grep -o 'una lectura, [0-9]* ns por musl' | head -1 | grep -o '[0-9]* ns')), todo en orden"
  else ko "etapa 11, con KVM (-cpu host) no sale (código $c): $(e4_dice "$T/kvm1.txt") $(serie "$T/kvm1.txt" | grep -E 'Doble|parado|  MAL' | head -5 | paste -sd '|')"; fi
  # [etapa 10 g] LibJS y Ladybird sin ventana (programas/ladybird/hazweb.sh: 454 MB de
  # programas en la unidad, de ahí los 3 GB): MJS (las 8.452 pruebas de LibJS, con
  # test-js-runtime; lo mismo que en Linux: 8.449 bien y 3 fallos esperados) y MWEB
  # (el Hub de Ladybird con --headless=text sobre una página de HTML, CSS y
  # JavaScript: sus 7 líneas, como en Linux); sin red (https, a mano: el LEEME)
  if [ -x "$T/progweb/MWEB" ]; then
    MODS0=$MODS; MODS="$T/HISPA64.SIM"
    # ([adelgaza] con ld-musl, la libstdc++ y las bibliotecas compartidas de Ladybird)
    for f in MHOLA SALUDO.TXT ld-musl-x86_64.so.1 libstdc++.so.6 libgcc_s.so.1; do MODS="$MODS,$T/prog/$f"; done
    for f in MJS test-js-runtime MWEB Hub WebContent RequestServer ImageDecoder Compositor SystemProbe; do MODS="$MODS,$T/progweb/$f"; done
    for f in "$T"/progweb/lib*.so*; do MODS="$MODS,$f"; done
    timeout 900 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "apagar ladybird" -display none -serial file:"$T/kvmweb.txt" \
      -monitor none $DBG -no-reboot -nic none -m 3072 -enable-kvm -cpu host -machine q35 -smp 4 > /dev/null 2>&1; c=$?
    MODS=$MODS0
    v=$(serie "$T/kvmweb.txt")
    if [ $c = 85 ] && grep -q "^MJS: todo bien (8449 pruebas)$" <<< "$v" && grep -q "^  Tests:       3 expected failed, 8449 passed, 8452 total$" <<< "$v" \
       && grep -q "^Programa «MJS»: acaba con el código 0, como debe" <<< "$v" && grep -q "^MWEB: todo bien (7 líneas)$" <<< "$v" \
       && grep -q "^Programa «MWEB»: acaba con el código 0, como debe" <<< "$v" && grep -q "^  la memoria: la de antes;" <<< "$v"; then
      ok "[etapa 10 g] con KVM y 3 GB: LibJS (MJS: $(grep -o "^  Tests: .*" <<< "$v" | sed "s/^  Tests: *//"), en $(grep -o "^  test-js-runtime: acaba con el código 0, en [0-9]* ms" <<< "$v" | grep -o "[0-9]* ms")) y Ladybird sin ventana (MWEB: el Hub con WebContent, RequestServer, ImageDecoder y Compositor; el texto de la página de prueba, 7 de 7 líneas, en $(grep -o "^  Hub --headless=text file:///tmp/web/paginas/prueba.html: acaba con el código 0, en [0-9]* ms" <<< "$v" | grep -o "[0-9]* ms")); después, la memoria, la de antes"
    else ko "[etapa 10 g] LibJS y Ladybird sin ventana no salen (código $c): $(grep -E "^MJS|^MWEB|^  test-js-runtime|^  falta|^  errores|  MAL|parado" <<< "$v" | head -8 | paste -sd '|')"; fi
    # [etapa 10 i] en el mismo arranque, las pruebas de la WebCrypto de Ladybird
    # (MWEB --cripto: Tests/LibWeb/Text/input/Crypto, servidas por 127.0.0.1) frente
    # a lo que dan en Linux; las que no salen igual son las de lo que no hay
    # (ML-DSA, ML-KEM y X448: hispa64/webcripto/LEEME.txt): 70 de 79 como poco
    nc=$(grep -o "^MWEB: la WebCrypto de Ladybird: [0-9]* de [0-9]* iguales que en Linux$" <<< "$v")
    ni=$(grep -o ': [0-9]* de' <<< "$nc" | grep -o '[0-9]*')
    if [ -n "$nc" ] && [ "${ni:-0}" -ge 70 ] && grep -q "^Programa «MWEB --cripto»: acaba con el código 0, como debe" <<< "$v"; then
      ok "[etapa 10 i] la WebCrypto de Ladybird (sus pruebas, en el navegador sin ventana): $(sed 's/^MWEB: la WebCrypto de Ladybird: //' <<< "$nc"); las distintas: $(grep '^  cripto distinta: ' <<< "$v" | sed 's/^  cripto distinta: SubtleCrypto-//; s/ (.*//' | paste -sd ' ')"
    else ko "[etapa 10 i] la WebCrypto de Ladybird no sale: ${nc:-sin el resumen}; $(grep -E '^  cripto distinta|^  \(|^Programa «MWEB --cripto»' <<< "$v" | head -14 | cut -c1-140 | paste -sd '|')"; fi
  fi
  # [etapa 10 h] Ladybird con ventana: NAVEGADOR (la interfaz de Hispa-64 sobre el
  # Hub de Ladybird, programas/ladybird/hispa64/navegador) en el escritorio
  # (VENTANAS), por UEFI (la pantalla del GOP) con KVM y 3 GB, sin tarjeta de red, con
  # una página de la unidad (paginas/ventana.html). Se mira en los pantallazos
  # (los puntos de cada color en cada sitio: la barra, la página, lo que deja
  # ver la rueda, la otra página) y en lo que dice NAVEGADOR (cada página
  # cargada y cada título nuevo): escribir en un campo (con ñ, ú y ü: el
  # título que pone la página), la rueda, un enlace con el ratón, el botón de
  # atrás, Ctrl+T con una dirección escrita en la barra, Ctrl+W.
  if [ -x "$T/progweb/NAVEGADOR" ] && [ -f $OVMF_C ]; then
    rm -rf "$T/pnav" && mkdir -p "$T/pnav"
    for f in VENTANAS ORDENES ld-musl-x86_64.so.1 libstdc++.so.6 libgcc_s.so.1; do ln -f "$T/prog/$f" "$T/pnav/$f"; done
    for f in NAVEGADOR MWEB Hub WebContent RequestServer ImageDecoder Compositor SystemProbe; do ln -f "$T/progweb/$f" "$T/pnav/$f"; done
    for f in "$T"/progweb/lib*.so*; do ln -f "$f" "$T/pnav/"; done       # [adelgaza]
    WEB=1 PROGS_DE="$T/pnav" "$AQUI/imagen.sh" "$T/uefi-nav" prueba "escritorio navegador=file:///tmp/web/paginas/ventana.html sinpruebas sinmusl" > "$T/img-nav.txt" 2>&1 \
      || ko "[etapa 10 h] imagen.sh no hace la imagen del navegador: $(tail -2 "$T/img-nav.txt" | paste -sd ' ')"
    SN="$T/nav.txt"; MN="$T/monnav.sock"; QN="$T/qmpnav.sock"
    rm -f "$SN" "$MN" "$QN" "$T"/nav-*.ppm; cp $OVMF_V "$T/varsnav.fd"
    timeout 600 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 3072 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$T/varsnav.fd" -drive file="$T/uefi-nav/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
      -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$SN" \
      -monitor unix:"$MN",server,nowait -qmp unix:"$QN",server,nowait -no-reboot -nic none > /dev/null 2>&1 &
    qn=$!
    bienn=1
    esperan() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SN" | grep -q -- "$1" && return 0; sleep 0.2; done; bienn=0; echo "  (etapa 10 h: no llega «$1»)"; return 1; }
    cuantas() { serie "$SN" | grep -c -- "$1"; }
    fotn() { $PZN foto "$MN" "$T/nav-$1.ppm" 2> /dev/null; }
    PZN="python3 -I $AQUI/pantallazo.py"
    ratonn() {   # X Y [clic | abajo N | arriba N]
      python3 -I - "$QN" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
time.sleep(0.2)
if len(sys.argv) > 4 and sys.argv[4] == 'clic':
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
elif len(sys.argv) > 5:
    b = 'wheel-down' if sys.argv[4] == 'abajo' else 'wheel-up'
    for i in range(int(sys.argv[5])):
        for d in (True, False):
            manda([{"type": "btn", "data": {"button": b, "down": d}}]); time.sleep(0.05)
        time.sleep(0.1)
PY
      sleep 0.5
    }
    teclasn() { python3 -I "$AQUI/programas/teclas.py" "$MN" "$@" 2> /dev/null; sleep 0.3; }
    # (la ventana, maximizada: la página empieza en (1, 96) de la pantalla de 1280 x 800)
    esperan "^NAVEGADOR: cargada file:///tmp/web/paginas/ventana.html$" 240 && sleep 2
    fotn 1
    ratonn 171 224 clic; teclasn 'ñandú y pingüino'
    esperan "^NAVEGADOR: título «Escrito: ñandú y pingüino»$" 30 && sleep 1
    fotn 2
    ratonn 640 500 abajo 6; sleep 2; fotn 3
    ratonn 640 500 arriba 8; sleep 1.5; ratonn 171 146 clic; sleep 0.5
    esperan "^NAVEGADOR: cargada file:///tmp/web/paginas/otra.html$" 60 && sleep 1.5
    fotn 4
    ratonn 22 77 clic
    for i in $(seq 1 150); do [ "$(cuantas '^NAVEGADOR: cargada file:///tmp/web/paginas/ventana.html$')" -ge 2 ] && break; sleep 0.2; done
    sleep 1.5; fotn 5
    teclasn '{ctrl-t}'; sleep 1; teclasn 'file:///tmp/web/paginas/otra.html{intro}'
    for i in $(seq 1 300); do [ "$(cuantas '^NAVEGADOR: cargada file:///tmp/web/paginas/otra.html$')" -ge 2 ] && break; sleep 0.2; done
    sleep 1.5; fotn 6
    teclasn '{ctrl-w}'; sleep 2; fotn 7
    kill $qn 2> /dev/null; wait $qn 2> /dev/null
    vn=$(serie "$SN")
    rn() { $PZN "$@" 2> /dev/null || echo 0; }
    n_fon=$(rn cuenta "$T/nav-1.ppm" 1 96 1278 668 FFFBE6)         # el fondo de la página
    n_bar=$(rn cuenta "$T/nav-1.ppm" 1 56 1278 38 F6F7F9)          # la barra de herramientas
    n_pes=$(rn cuenta "$T/nav-1.ppm" 1 28 1278 28 F6F7F9)          # la pestaña activa
    n_ver=$(rn cuenta "$T/nav-1.ppm" 21 116 300 60 2E8B57)         # el enlace (verde)
    n_mo2=$(rn cuenta "$T/nav-2.ppm" 1 96 1278 668 8B2E5A)         # el bloque morado, antes de la rueda...
    n_mo3=$(rn cuenta "$T/nav-3.ppm" 1 96 1278 668 8B2E5A)         # ...y después
    n_otr=$(rn cuenta "$T/nav-4.ppm" 1 96 1278 668 E6F0FF)         # la otra página
    n_vue=$(rn cuenta "$T/nav-5.ppm" 1 96 1278 668 FFFBE6)         # atrás: la primera otra vez
    n_ot6=$(rn cuenta "$T/nav-6.ppm" 1 96 1278 668 E6F0FF)         # la pestaña nueva, con la otra
    n_p6=$(rn cuenta "$T/nav-6.ppm" 1 28 1278 28 C9CED5)           # (con dos pestañas, una en gris)
    n_p7=$(rn cuenta "$T/nav-7.ppm" 1 28 1278 28 C9CED5)           # Ctrl+W: una sola otra vez
    n_fo7=$(rn cuenta "$T/nav-7.ppm" 1 96 1278 668 FFFBE6)
    if [ $bienn = 1 ] && [ "$n_fon" -gt 300000 ] && [ "$n_bar" -gt 8000 ] && [ "$n_pes" -gt 3000 ] && [ "$n_ver" -gt 15000 ] \
       && [ "$n_mo3" -gt $(( n_mo2 + 100000 )) ] && [ "$n_otr" -gt 300000 ] && [ "$n_vue" -gt 300000 ] && [ "$n_ot6" -gt 300000 ] \
       && [ "$n_p6" -gt 3000 ] && [ "$n_p7" -lt 500 ] && [ "$n_fo7" -gt 300000 ] \
       && grep -q "^VENTANAS: ventana nueva «.*Navegador" <<< "$vn" && ! grep -qi "disk I/O error\|database is locked\|SQLITE_IOERR" <<< "$vn"; then
      ok "[etapa 10 h] Ladybird con ventana (NAVEGADOR en el escritorio, por UEFI, KVM y 3 GB): la página de la unidad pintada en la ventana ($n_fon puntos de su fondo; la barra, $n_bar; el enlace, $n_ver), lo escrito en un campo con ñ, ú y ü (el título que pone la página: «Escrito: ñandú y pingüino»), la rueda ($n_mo2 a $n_mo3 puntos del bloque de abajo), un enlace con el ratón (la otra página: $n_otr), atrás ($n_vue), Ctrl+T y una dirección escrita en la barra (dos pestañas: $n_ot6), Ctrl+W (una); con la base de datos de Ladybird (sqlite en modo WAL), sin errores"
    else ko "[etapa 10 h] Ladybird con ventana no hace lo que debe: fondo $n_fon, barra $n_bar, pestaña $n_pes, enlace $n_ver, rueda $n_mo2/$n_mo3, otra $n_otr, atrás $n_vue, Ctrl+T $n_ot6/$n_p6, Ctrl+W $n_p7/$n_fo7; $(grep -E '^NAVEGADOR|^VENTANAS: (arranca|ventana)|parado|disk I/O' <<< "$vn" | tail -8 | paste -sd '|')"; fi
  fi
  # [etapa 10 i] NAVEGADOR para el uso diario (programas/ladybird/hispa64/navegador): la
  # misma imagen de la 10 h, con la red de QEMU (el anfitrión, 10.0.2.2, con un servidor
  # HTTP que da un archivo para descargar), y la página de los cuadros (paginas/dialogos.html,
  # escrita en la barra con Ctrl+L): alert (Intro), confirm (Esc y luego Intro), prompt (lo
  # escrito), elegir un archivo (el selector de la oficina: Tab y la ruta), una lista <select>
  # (el menú del escritorio, con las flechas), el menú del botón derecho de un enlace («Abrir
  # el enlace en una pestaña nueva»), buscar en la página (Ctrl+F: «N de M», Intro la
  # siguiente), el zoom (Ctrl +, Ctrl 0), Ctrl+D (la estrella llena), Ctrl+B y Ctrl+H (sus
  # menús), ⌂ (la página de inicio propia) y una descarga a Descargas (con su aviso). Lo que
  # hace lo dice NAVEGADOR por el puerto serie; lo pintado, en los pantallazos. Y sin red
  # (el grub.cfg cambiado a «escritorio navegador sinred»): https://hispados.es/ da la página
  # propia de «Sin conexión» (su título). Y que el Hub ya
  # no pide pidfd_open (434), que ahora hay.
  if [ -x "$T/progweb/NAVEGADOR" ] && [ -f $OVMF_C ] && [ -f "$T/uefi-nav/hispa64.img" ]; then
    RI=$T/red10i; mkdir -p "$RI"; head -c 300000 /dev/urandom > "$RI/descarga.bin"
    (cd "$RI" && exec python3 -I "$AQUI/programas/red/servidores.py" http 0 descarga.bin) > "$RI/srv.txt" 2>&1 & PSI=$!
    for i in $(seq 1 50); do grep -q '^listo' "$RI/srv.txt" 2> /dev/null && break; sleep 0.2; done
    PHI=$(grep -o '^listo [0-9]*' "$RI/srv.txt" | grep -o '[0-9]*$')
    SI="$T/nav10i.txt"; MI="$T/mon10i.sock"; QI="$T/qmp10i.sock"
    rm -f "$SI" "$MI" "$QI" "$T"/n10i-*.ppm; cp $OVMF_V "$T/vars10i.fd"
    timeout 900 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 3072 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$T/vars10i.fd" -drive file="$T/uefi-nav/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
      -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$SI" \
      -monitor unix:"$MI",server,nowait -qmp unix:"$QI",server,nowait -no-reboot -nic user,model=e1000 > /dev/null 2>&1 &
    qi=$!
    bieni=1; falta=""
    esperai() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SI" | grep -q -- "$1" && return 0; sleep 0.2; done; bieni=0; falta="$falta|$1"; echo "  (etapa 10 i: no llega «$1»)"; return 1; }
    cuantasi() { serie "$SI" | grep -c -- "$1"; }
    fotoi() { python3 -I "$AQUI/pantallazo.py" foto "$MI" "$T/n10i-$1.ppm" 2> /dev/null; }
    teclasi() { python3 -I "$AQUI/programas/teclas.py" "$MI" "$@" 2> /dev/null; sleep 0.3; }
    ratoni() {   # X Y [clic | der]
      python3 -I - "$QI" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
time.sleep(0.2)
if len(sys.argv) > 4:
    b = 'left' if sys.argv[4] == 'clic' else 'right'
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": b, "down": d}}]); time.sleep(0.15)
PY
      sleep 0.5
    }
    # (la página empieza en (1, 96) de la pantalla; la de los cuadros pone todo en su sitio)
    esperai "^NAVEGADOR: cargada file:///tmp/web/paginas/ventana.html$" 240 && sleep 1.5
    teclasi '{ctrl-l}'; teclasi 'file:///tmp/web/paginas/dialogos.html{intro}'
    esperai "^NAVEGADOR: cargada file:///tmp/web/paginas/dialogos.html$" 60 && sleep 1.5
    ratoni 101 136 clic; esperai "^NAVEGADOR: cuadro «aviso»: Hola desde la página: ñandú y pingüino$" 20 && sleep 1; fotoi 1
    teclasi '{intro}'; esperai "^NAVEGADOR: título «Aviso cerrado»$" 20
    ratoni 281 136 clic; esperai "^NAVEGADOR: cuadro «confirmar»: ¿Seguimos?$" 20 && sleep 0.5
    teclasi '{esc}'; esperai "^NAVEGADOR: título «Confirmar: no»$" 20
    ratoni 281 136 clic; sleep 1; teclasi '{intro}'; esperai "^NAVEGADOR: título «Confirmar: sí»$" 20
    ratoni 461 136 clic; esperai "^NAVEGADOR: cuadro «pregunta»: ¿Cómo te llamas?$" 20 && sleep 0.5
    teclasi 'Ana{intro}'; esperai "^NAVEGADOR: título «Pregunta: Ana»$" 20
    ratoni 77 192 clic; esperai "^NAVEGADOR: cuadro «archivo»$" 20 && sleep 1; fotoi 2
    teclasi '{tab}/tmp/web/paginas/descarga.txt{intro}'
    esperai "^NAVEGADOR: título «Archivo: descarga.txt (80): Hola desde Hispa-64: un archivo para descargar y subir.»$" 30
    ratoni 121 252 clic; esperai "^VENTANAS: menú emergente de «.*» (3 opciones)$" 20 && sleep 0.5
    teclasi '{abajo}{abajo}{intro}'; esperai "^NAVEGADOR: título «Elegido: dos»$" 20
    ratoni 79 355 der; esperai "^VENTANAS: menú emergente de «.*» (12 opciones)$" 20 && sleep 0.5; fotoi 3
    ratoni 217 372 clic; esperai "^NAVEGADOR: cargada file:///tmp/web/paginas/otra.html$" 60 && sleep 1
    teclasi '{ctrl-w}'; sleep 1.5
    teclasi '{ctrl-f}'; sleep 0.5; teclasi 'pingüino'; esperai "^NAVEGADOR: buscar: 1 de 4$" 20
    teclasi '{intro}'; esperai "^NAVEGADOR: buscar: 2 de 4$" 20 && sleep 0.8; fotoi 4
    teclasi '{esc}'; sleep 0.5
    teclasi '{ctrl-mas}'; esperai "^NAVEGADOR: zoom 110 %$" 20 && sleep 1; fotoi 5
    teclasi '{ctrl-0}'; esperai "^NAVEGADOR: zoom 100 %$" 20 && sleep 0.8
    teclasi '{ctrl-d}'; esperai "^NAVEGADOR: aviso «Añadido a los marcadores: «Elegido: dos»" 20 && sleep 0.8; fotoi 6
    teclasi '{ctrl-b}'; esperai "^VENTANAS: menú emergente de «.*» (7 opciones)$" 20 && sleep 0.3; teclasi '{esc}'
    teclasi '{ctrl-h}'; esperai "^VENTANAS: menú emergente de «.*» ([5-9] opciones)$" 20 && sleep 0.3; teclasi '{esc}'
    ratoni 125 77 clic; esperai "^NAVEGADOR: cargada file://\(/tmp/web/casa\|/casa/.config/navegador\)/inicio.html$" 30 && sleep 1.5; fotoi 7
    teclasi '{ctrl-l}'; teclasi "http://10.0.2.2:$PHI/descarga.bin{intro}"
    esperai "^NAVEGADOR: descargado \(/tmp/web/casa\|/casa\)/Descargas/descarga.bin (300000 octetos)$" 90 && sleep 0.8; fotoi 8
    kill $qi 2> /dev/null; wait $qi 2> /dev/null
    kill $PSI 2> /dev/null; wait $PSI 2> /dev/null
    vi=$(serie "$SI")
    ri() { python3 -I "$AQUI/pantallazo.py" "$@" 2> /dev/null || echo 0; }
    i_atn=$(ri cuenta "$T/n10i-1.ppm" 1 96 1278 668 9CA39C)        # la página, atenuada debajo del cuadro
    i_cua=$(ri cuenta "$T/n10i-1.ppm" 1 96 1278 668 F7F9FC)        # el cuadro
    i_arc=$(ri cuenta "$T/n10i-2.ppm" 1 96 1278 668 F7F9FC)        # el selector de archivos (más grande)
    i_men=$(ri cuenta "$T/n10i-3.ppm" 1 96 1278 668 FAFAFA)        # el menú del botón derecho (VENTANAS)
    i_amar=$(ri cuenta "$T/n10i-4.ppm" 1 96 1278 600 FFFF00)       # lo encontrado, en amarillo
    i_bus=$(ri cuenta "$T/n10i-4.ppm" 1 700 1278 66 F6F7F9)        # la barra de buscar, abajo
    i_est=$(ri cuenta "$T/n10i-6.ppm" 1190 58 60 38 E8A317)        # la estrella, llena
    i_avi=$(ri cuenta "$T/n10i-6.ppm" 1 640 1278 126 FFF4D6)       # el aviso de abajo
    i_ini=$(ri cuenta "$T/n10i-7.ppm" 1 96 1278 668 F4F6F9)        # la página de inicio
    i_des=$(ri cuenta "$T/n10i-8.ppm" 1 640 1278 126 FFF4D6)       # el aviso de la descarga
    # sin red: https://hispados.es/ (el grub.cfg de la imagen, cambiado y vuelto a poner)
    SR="$T/nav10i-sinred.txt"; rm -f "$SR"; cp $OVMF_V "$T/vars10j.fd"
    OFI=1048576
    mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" ::boot/grub/grub.cfg "$T/grub-10i.cfg" 2> /dev/null
    sed 's#^\(  multiboot2 /boot/HISPA64.BIN\) .*#\1 escritorio navegador sinred sinpruebas sinmusl#' "$T/grub-10i.cfg" > "$T/grub-10j.cfg"
    mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$T/grub-10j.cfg" ::boot/grub/grub.cfg 2> /dev/null
    timeout 300 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 3072 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$T/vars10j.fd" -drive file="$T/uefi-nav/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
      -display none -serial file:"$SR" -monitor none -no-reboot -nic user,model=e1000 > /dev/null 2>&1 &
    qj=$!
    for i in $(seq 1 1200); do serie "$SR" | grep -q "^NAVEGADOR: título «Sin conexión (hispados.es)»$" && break; sleep 0.2; done
    sleep 1; kill $qj 2> /dev/null; wait $qj 2> /dev/null
    mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$T/grub-10i.cfg" ::boot/grub/grub.cfg 2> /dev/null
    vj=$(serie "$SR")
    if [ $bieni = 1 ] && [ "$i_atn" -gt 200000 ] && [ "$i_cua" -gt 20000 ] && [ "$i_arc" -gt $(( i_cua + 20000 )) ] && [ "$i_men" -gt 30000 ] \
       && [ "$i_amar" -gt 800 ] && [ "$i_bus" -gt 15000 ] && [ "$i_est" -gt 60 ] && [ "$i_avi" -gt 15000 ] && [ "$i_ini" -gt 300000 ] && [ "$i_des" -gt 15000 ] \
       && grep -q "^NAVEGADOR: cuadro cerrado (aceptado): /tmp/web/paginas/descarga.txt$" <<< "$vi" \
       && ! grep -q "llamada al sistema 434" <<< "$vi" && ! grep -qi "disk I/O error\|database is locked\|SQLITE_IOERR" <<< "$vi" \
       && grep -q "^(sinred: sin las tarjetas de red; solo «lo», 127.0.0.1)$" <<< "$vj" && grep -q "^NAVEGADOR: título «Sin conexión (hispados.es)»$" <<< "$vj" \
       && grep -q "^NAVEGADOR: cargada https://hispados.es/$" <<< "$vj"; then
      ok "[etapa 10 i] NAVEGADOR para el uso diario: los cuadros de la página (alert, confirm con Esc e Intro, prompt: «Ana»; la página atenuada, $i_atn puntos, y el cuadro, $i_cua), el selector de archivos ($i_arc puntos; el archivo, subido y leído por la página), un <select> con el menú del escritorio, el menú del botón derecho ($i_men; el enlace en una pestaña nueva), buscar en la página (2 de 4; $i_amar puntos en amarillo, la barra $i_bus), el zoom (110 % y 100 %), Ctrl+D (la estrella, $i_est), Ctrl+B y Ctrl+H, ⌂ (la página de inicio propia, $i_ini), una descarga por HTTP a Descargas (300.000 octetos, con su aviso); sin red, la página propia de «Sin conexión (hispados.es)»; sin pidfd_open que falte"
    else ko "[etapa 10 i] NAVEGADOR para el uso diario no hace lo que debe: atenuada $i_atn, cuadro $i_cua, archivo $i_arc, menú $i_men, amarillo $i_amar, buscar $i_bus, estrella $i_est, aviso $i_avi, inicio $i_ini, descarga $i_des; falta: ${falta#|}; sin red: $(grep -E '^NAVEGADOR|^\(sinred' <<< "$vj" | tail -4 | paste -sd '|'); $(grep -E '^NAVEGADOR' <<< "$vi" | tail -6 | paste -sd '|')"; fi
  fi
  # [etapa 11 b] con KVM, el tiempo es el de verdad: aquí cuentan el tic (90 o más de los 100, el
  # temporizador cada 10 ms contra el TSC) y el planificador (etapa 3 entera, el interactivo incluido)
  if [ $c = 85 ] && tics_bien "$T/kvm1.txt" "el HPET" 90 && e3_bien "$T/kvm1.txt" 4; then
    ok "etapa 11 b, con KVM: el tic ($(serie "$T/kvm1.txt" | grep '^Tic:' | cut -d';' -f1,3 | sed 's/^Tic: //')) y el planificador (la etapa 3, 4 procesadores; el interactivo: $(serie "$T/kvm1.txt" | grep -o 'se pasa de media [0-9,]* ms'))"
  else ko "etapa 11 b, con KVM, el tic o el planificador no van: $(serie "$T/kvm1.txt" | grep -E '^Tic:|^Prioridades|se pasa de media|sin los|MAL' | head -6 | paste -sd '|')"; fi
  # ([etapa 10 f] con «reloj=hpet»: el reloj del núcleo, el de antes)
  mb1 "apagar sinred reloj=hpet" "$T/kvm2.txt" 256 -enable-kvm -machine pc; c=$?
  if [ $c = 85 ] && e4_bien "$T/kvm2.txt" 1 && hay "$T/kvm2.txt" "^MRED: todo bien (126 pruebas)$" && hay "$T/kvm2.txt" "^  el reloj del núcleo: el de siempre (reloj=hpet)$"; then
    ok "etapa 11, con KVM (el procesador de QEMU por omisión, «pc», 1 procesador, sinred: solo «lo»; [etapa 10 f] con reloj=hpet: el reloj de antes): las etapas 4 y 7, y MRED por 127.0.0.1"
  else ko "etapa 11, con KVM («pc», 1 procesador) no sale (código $c): $(e4_dice "$T/kvm2.txt") $(serie "$T/kvm2.txt" | grep -E 'Doble|parado|  MAL' | head -5 | paste -sd '|')"; fi
  if [ -f "$T/uefi/hispa64.img" ] && [ -f $OVMF_C ]; then
    cp $OVMF_V "$T/kvm-vars.fd"; rm -f "$T/kvm3.txt"
    timeout 300 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -smp 2 -m 1G -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
      -drive if=pflash,format=raw,file="$T/kvm-vars.fd" -drive file="$T/uefi/hispa64.img",format=raw,if=virtio,snapshot=on -display none -serial file:"$T/kvm3.txt" \
      -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
    if [ $c = 85 ] && hay "$T/kvm3.txt" "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" && hay "$T/kvm3.txt" "^Hispa-64 etapa 11: todo en orden.$"; then
      ok "etapa 11, con KVM por UEFI (OVMF y GRUB, el disco de la imagen): todo en orden"
    else ko "etapa 11, con KVM por UEFI no sale (código $c): $(serie "$T/kvm3.txt" | grep -E 'Cargador|Doble|parado|  MAL|todo en orden' | head -5 | paste -sd '|')"; fi
  fi
else
  echo "  (sin /dev/kvm: sin las vueltas con KVM)"
fi
# ---- [etapa 11 a] la casa: /casa en el disco, con el diario y la comprobación (Casa64) ----
# Un disco NVMe con GPT y la casa (FAT32 de cúmulos de 512 octetos, el diario
# en los sectores reservados y la marca de hazcasa.py), por multiboot con
# «casa=nvme0p1» (no arranca de un disco) y KVM si lo hay: MCASA (crear,
# escribir con fsync, leer, renombrar, borrar); el corte de luz (QEMU matado a
# mitad de MCASA escribe; y en los dos momentos del diario: escrito sin la
# confirmación, y confirmado sin poner en su sitio: prueba=cortediario1 y 2),
# y al arrancar otra vez, lo del diario repetido (o no), la comprobación y
# MCASA comprueba (lo guardado con fsync, entero; lo de después, entero, a
# medias o sin estar; lo borrado, sin estar); un volumen estropeado como sin
# diario (hazcasa.py --estropea: cúmulos perdidos y un tamaño de más),
# arreglado; y fsck.fat sin quejas después de cada uno. Y por UEFI, la imagen
# (imagen.sh): /casa es la partición CASA del disco del que ha arrancado.
HC=$AQUI/programas/hazcasa.py
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
haz_casa() {   # IMAGEN
  local i f
  rm -f "$1" "$T/casa.part"; truncate -s 128M "$1"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$1" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$1" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$T/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$HC" "$T/casa.part" \
    && dd if="$T/casa.part" of="$1" bs=512 seek="$i" conv=notrunc,sparse status=none
  rm -f "$T/casa.part"
}
casa_part() { dd if="$1" of="$T/casa.part" bs=512 skip=2048 count=260063 status=none; }
casa_fsck() {   # IMAGEN: fsck.fat sin nada que decir, y la marca «cerrada bien»
  casa_part "$1"
  fsck.fat -n "$T/casa.part" > "$T/casafsck.txt" 2>&1 && [ "$(grep -vc -e '^fsck.fat ' -e 'files, [0-9]*/[0-9]* clusters$' "$T/casafsck.txt")" = 0 ] \
    && python3 -I "$HC" --mira "$T/casa.part" | grep -q ', cerrada bien, '
}
casa_mb() {   # SALIDA IMAGEN LÍNEA (por multiboot, con la casa en NVMe)
  rm -f "$1"
  # shellcheck disable=SC2086
  timeout 400 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "casa=nvme0p1 sinred $3" -display none -serial file:"$1" \
    -monitor none $DBG -no-reboot -nic none -drive file="$2",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa > /dev/null 2>&1
}
casa_corta() {   # SALIDA IMAGEN LÍNEA ESPERA: con «mcasa=escribe», QEMU matado al ver ESPERA
  local p i
  rm -f "$1"
  # (QEMU mismo, sin timeout delante: el que se mata es él; 400 s como mucho)
  # shellcheck disable=SC2086
  qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "casa=nvme0p1 sinred mcasa=escribe $3 apagar" -display none -serial file:"$1" \
    -monitor none $DBG -no-reboot -nic none -drive file="$2",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa > /dev/null 2>&1 &
  p=$!
  for i in $(seq 1 800); do sleep 0.5; serie "$1" | grep -q -- "$4" && break; kill -0 $p 2> /dev/null || break; done
  sleep 0.$((RANDOM % 9)); kill -9 $p 2> /dev/null; wait $p 2> /dev/null
}
casa_vuelve() {   # SALIDA IMAGEN: después del corte, «mcasa=comprueba»; ¿todo bien y cerrada bien?
  casa_mb "$1" "$2" "mcasa=comprueba apagar"; local c=$?
  [ $c = 85 ] && hay "$1" "^Casa: la última vez no se apagó bien (van [0-9]*): comprobada: [0-9]* carpetas y [0-9]* archivos; todo bien;" \
    && hay "$1" "^MCASA: comprobado después del corte: guardado hasta el [0-9]* (el último, el [0-9]*): [0-9]* enteros, [0-9]* a medias (de después de lo guardado), [0-9]* sin estar (borrados o de después), 0 mal$" \
    && hay "$1" "^Programa «MCASA comprueba»: acaba con el código 0, como debe" && hay "$1" "^Casa: cerrada bien (" && casa_fsck "$2"
}
casa_dice() { serie "$1" | grep -E '^Casa|^MCASA|  MAL|parado' | cut -c1-160 | paste -sd '|'; }
CI=$T/casa1.img; haz_casa "$CI"
casa_mb "$T/casa1.txt" "$CI" "mcasa=sola apagar"; c=$?
if [ $c = 85 ] && hay "$T/casa1.txt" "^Casa: /casa es nvme0p1 (FAT32, 109,2 MB, 109,2 MB libres), con diario (16,0 MB, 4079 bloques por transacción); montada 1 veces$" \
   && hay "$T/casa1.txt" "^  /casa: FAT32 «CASA», 109,2 MB en 223704 cúmulos de 512 octetos, .*; de leer y escribir$" \
   && hay "$T/casa1.txt" "^MCASA: la casa (/casa), bien: escribir con fsync, leer, renombrar con un nombre largo, borrar; " \
   && hay "$T/casa1.txt" "^Casa: cerrada bien (" && ! hay "$T/casa1.txt" "^Casa: la última vez" && casa_fsck "$CI" \
   && casa_part "$CI" && mdir -i "$T/casa.part" -b :: | grep -qx '::/Documentos/' && mdir -i "$T/casa.part" -b :: | grep -qx '::/Descargas/'; then
  ok "[etapa 11 a] la casa: «$(serie "$T/casa1.txt" | grep '^Casa: /casa' | cut -c7-)»; MCASA (fsync, leer, renombrar, borrar); Documentos y Descargas hechas; cerrada bien; fsck.fat, bien"
else ko "[etapa 11 a] la casa no sale (código $c): $(casa_dice "$T/casa1.txt"); $(tail -3 "$T/casafsck.txt" 2> /dev/null | paste -sd '|')"; fi
# el corte de luz a mitad de MCASA escribe (en un momento cualquiera)
casa_corta "$T/casa2.txt" "$CI" "" "^MCASA: hecho 30"
if hay "$T/casa2.txt" "^MCASA: hecho 30" && casa_part "$CI" && python3 -I "$HC" --mira "$T/casa.part" | grep -q 'EN USO' && casa_vuelve "$T/casa3.txt" "$CI"; then
  ok "[etapa 11 a] la casa, con un corte de luz a mitad de escribir (QEMU matado después de «$(serie "$T/casa2.txt" | grep '^MCASA: hecho' | tail -1)»): $(serie "$T/casa3.txt" | grep -o 'del diario, [0-9]* bloques puestos otra vez en su sitio' | head -1); comprobada, todo bien; «$(serie "$T/casa3.txt" | grep '^MCASA: comprobado' | sed 's/^MCASA: comprobado después del corte: //')»; fsck.fat, bien"
else ko "[etapa 11 a] la casa, después de un corte de luz: $(casa_dice "$T/casa2.txt" | tail -c 300) || $(casa_dice "$T/casa3.txt"); $(tail -3 "$T/casafsck.txt" 2> /dev/null | paste -sd '|')"; fi
# los dos momentos del diario
for k in 1 2; do
  haz_casa "$CI"
  casa_corta "$T/casa4$k.txt" "$CI" "prueba=cortediario$k" "esperando el corte"
  if [ "$k" = 1 ]; then q="el diario escrito, sin la confirmación"; else q="confirmado, sin poner en su sitio"; fi
  if hay "$T/casa4$k.txt" "^Casa: prueba del corte: $q ([0-9]* bloques); esperando el corte$" && casa_vuelve "$T/casa5$k.txt" "$CI" \
     && { { [ "$k" = 1 ] && ! hay "$T/casa5$k.txt" "puestos otra vez en su sitio"; } || { [ "$k" = 2 ] && hay "$T/casa5$k.txt" "^Casa: /casa es .*; del diario, [0-9]* bloques puestos otra vez en su sitio (la transacción [0-9]*)$"; }; }; then
    ok "[etapa 11 a] la casa, el corte con $q: $(serie "$T/casa4$k.txt" | grep -o '([0-9]* bloques)'); al arrancar, $( [ "$k" = 1 ] && echo 'la transacción a medias no se repite (lo de antes, entero)' || serie "$T/casa5$k.txt" | grep -o 'del diario, [0-9]* bloques puestos otra vez en su sitio'); «$(serie "$T/casa5$k.txt" | grep '^MCASA: comprobado' | sed 's/^MCASA: comprobado después del corte: //')»; fsck.fat, bien"
  else ko "[etapa 11 a] la casa, el corte con $q: $(casa_dice "$T/casa4$k.txt" | tail -c 300) || $(casa_dice "$T/casa5$k.txt"); $(tail -3 "$T/casafsck.txt" 2> /dev/null | paste -sd '|')"; fi
done
# un volumen estropeado como si no hubiera diario: la comprobación lo arregla
casa_part "$CI"; mcopy -i "$T/casa.part" "$AQUI/programas/saludo.txt" ::HOLA.TXT
python3 -I "$HC" --estropea "$T/casa.part" > /dev/null; dd if="$T/casa.part" of="$CI" bs=512 seek=2048 conv=notrunc status=none
casa_mb "$T/casa6.txt" "$CI" "sinmusl apagar"; c=$?
if [ $c = 85 ] && hay "$T/casa6.txt" "^Casa: la última vez no se apagó bien (van [0-9]*): comprobada: [0-9]* carpetas y [0-9]* archivos; arreglado: 0 cadenas cortadas, 1 tamaños, 0 entradas quitadas, 3 cúmulos perdidos, libres; " \
   && casa_fsck "$CI"; then
  ok "[etapa 11 a] la casa estropeada (3 cúmulos perdidos y un archivo más largo que su cadena), arreglada al arrancar: «$(serie "$T/casa6.txt" | grep -o 'arreglado: [^;]*')»; fsck.fat, bien"
else ko "[etapa 11 a] la casa estropeada no se arregla (código $c): $(casa_dice "$T/casa6.txt"); $(tail -3 "$T/casafsck.txt" 2> /dev/null | paste -sd '|')"; fi
# por UEFI, con la imagen: la casa del disco del arranque (SATA), y lo que queda en ella
if [ -f $OVMF_C ] && [ -f "$T/uefi/hispa64-nueva.img" ]; then
  cp --sparse=always "$T/uefi/hispa64-nueva.img" "$T/ucasa.img"; rm -f "$T/ucasa.txt"; cp $OVMF_V "$T/varsc.fd"
  # shellcheck disable=SC2086
  timeout 400 qemu-system-x86_64 $KV -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varsc.fd" \
    -drive file="$T/ucasa.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 -m 1024 -smp 4 \
    -display none -serial file:"$T/ucasa.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
  read -r r3 g3 <<< "$(sgdisk -i 3 "$T/ucasa.img" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  dd if="$T/ucasa.img" of="$T/casa.part" bs=512 skip="$r3" count=$(( g3 - r3 + 1 )) status=none
  if [ $c = 85 ] && hay "$T/ucasa.txt" "^Casa: /casa es sata0p3 (FAT32, [0-9]*,[0-9] MB, [0-9]*,[0-9] MB libres), con diario (16,0 MB, 4079 bloques por transacción); montada 1 veces$" \
     && hay "$T/ucasa.txt" "^MCASA: la casa (/casa), bien: " && hay "$T/ucasa.txt" "^Hispa-64 etapa 11: todo en orden.$" && hay "$T/ucasa.txt" "^Casa: cerrada bien (" \
     && fsck.fat -n "$T/casa.part" > /dev/null 2>&1 && python3 -I "$HC" --mira "$T/casa.part" | grep -q ', cerrada bien, montada 1 veces' \
     && mdir -i "$T/casa.part" -b :: | grep -qx '::/LEEME.TXT' && mdir -i "$T/casa.part" -b :: | grep -qx '::/Documentos/'; then
    ok "[etapa 11 a] por UEFI, la casa de la imagen: «$(serie "$T/ucasa.txt" | grep '^Casa: /casa' | cut -c7-)»; MCASA; todo en orden; cerrada bien (LEEME.TXT y Documentos, desde el anfitrión; fsck.fat, bien)"
  else ko "[etapa 11 a] por UEFI, la casa de la imagen no sale (código $c): $(casa_dice "$T/ucasa.txt")"; fi
  rm -f "$T/ucasa.img"
fi
rm -f "$CI" "$T/casa.part"
# ---- [etapa 11 a] suspender a la memoria (S3) y volver ----
# Por UEFI (OVMF) con KVM, q35 con S3 (ICH9-LPC.disable_s3=0), 4 procesadores,
# la imagen en SATA (con la casa), un teclado y una tableta USB: «prueba=
# suspender» se duerme (QEMU dice «suspended»), el monitor lo despierta
# (system_wakeup) y, de vuelta: los 4 procesadores (un hilo en cada uno), el
# reloj, la pantalla otra vez en su modo (los registros de Bochs, como antes;
# el pantallazo, en gráficos y no de texto, con la letra: QEMU lo da de
# 640x480 aunque los registros digan el modo de antes), el disco de la casa (escribir con fsync y leer), el
# USB otra vez enumerado, y apagar con la casa cerrada bien.
if [ -w /dev/kvm ] && [ -f $OVMF_C ]; then
  "$AQUI/imagen.sh" "$T/us3" prueba "sinred prueba=suspender apagar" > "$T/imgs3.txt" 2>&1
  rm -f "$T/s3.txt" "$T/s3.sock" "$T/s3.ppm"; cp $OVMF_V "$T/varss3.fd"
  qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -global ICH9-LPC.disable_s3=0 -m 1024 -smp 4 \
    -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varss3.fd" \
    -drive file="$T/us3/hispa64.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-kbd,bus=xhci.0 -device usb-tablet,bus=xhci.0 \
    -serial file:"$T/s3.txt" -monitor unix:"$T/s3.sock",server,nowait $DBG -no-reboot -nic none > /dev/null 2>&1 &
  q=$!
  for _ in $(seq 1 600); do hay "$T/s3.txt" "^Suspender: a dormir" && break; kill -0 $q 2> /dev/null || break; sleep 0.5; done
  sleep 2
  python3 -I "$AQUI/pantallazo.py" orden "$T/s3.sock" system_wakeup 2> /dev/null
  for _ in $(seq 1 240); do hay "$T/s3.txt" "^Prueba de suspender: de vuelta" && break; kill -0 $q 2> /dev/null || break; sleep 0.5; done
  sleep 1; python3 -I "$AQUI/pantallazo.py" foto "$T/s3.sock" "$T/s3.ppm" 2> /dev/null
  for _ in $(seq 1 240); do kill -0 $q 2> /dev/null || break; sleep 0.5; done
  kill -9 $q 2> /dev/null; wait $q; c=$?
  read -r a3 l3 _ <<< "$(python3 -I "$AQUI/pantallazo.py" mira "$T/s3.ppm" "$T/s3.png" 2> /dev/null)"
  g3=$(python3 -I "$AQUI/pantallazo.py" cuenta "$T/s3.ppm" 0 0 "${a3:-1}" "${l3:-1}" AAAAAA 30 2> /dev/null)
  if [ $c = 85 ] && hay "$T/s3.txt" "^Suspender: se puede (\\\\_S3 y la FACS; 4 procesadores" && hay "$T/s3.txt" "^Suspender: a dormir (S3, SLP_TYP [0-9]*); 3 procesadores parados$" \
     && hay "$T/s3.txt" "^Suspender: de vuelta (unos [0-9]* s dormido)$" && hay "$T/s3.txt" "^Suspender: la pantalla (la de Bochs), otra vez en su modo (" \
     && hay "$T/s3.txt" "^Suspender: los discos, otra vez: 0 de 0 NVMe y 1 de 1 SATA$" && hay "$T/s3.txt" "^Suspender: el USB, otra vez: 1 de 1 controladoras" \
     && hay "$T/s3.txt" "^Suspender: todo en marcha otra vez: 4 procesadores" && hay "$T/s3.txt" "^Prueba de suspender: de vuelta; un hilo en cada procesador: 4 de 4;" \
     && hay "$T/s3.txt" "^Prueba de suspender: el disco de la casa, de vuelta: 256 KB escritos con fsync, leídos y bien$" \
     && [ "$(serie "$T/s3.txt" | grep -c '^USB: se ha enchufado')" -ge 2 ] && hay "$T/s3.txt" "^Hispa-64 etapa 11: todo en orden.$" && hay "$T/s3.txt" "^Casa: cerrada bien (" \
     && [ "${a3:-0}" -ge 640 ] && [ "${g3:-0}" -gt 500 ]; then
    ok "[etapa 11 a] suspender (S3) y volver, por UEFI con KVM y 4 procesadores: «$(serie "$T/s3.txt" | grep '^Suspender: a dormir' | cut -c12-)», despertado desde el monitor; «$(serie "$T/s3.txt" | grep '^Prueba de suspender: de vuelta; un hilo' | cut -c33-)»; la pantalla en su modo (${a3}x${l3}, $g3 puntos de letra); el disco de la casa (AHCI), escrito y leído; el USB, $(serie "$T/s3.txt" | grep -c '^USB: se ha enchufado') aparatos otra vez; todo en orden y la casa, cerrada bien"
  else ko "[etapa 11 a] suspender (S3) no vuelve bien (código $c; pantalla ${a3:-?}x${l3:-?}, $g3 puntos de letra): $(serie "$T/s3.txt" | grep -E '^Suspender: [^(]|^Prueba de suspender|^USB: se ha|  MAL|parado' | cut -c1-120 | paste -sd '|')"; fi
fi
# ---- [0.14.1] la hora no se va al suspender (docs/64/HISPA-64.md, sección 53) ----
# Con la imagen de la prueba de S3 (otra línea: «prueba=horas3»), aguante/horas3.py:
# 10 suspensiones seguidas, despertando al cabo de ratos distintos (de 0,3 a
# 7,9 s), con el reloj de QEMU en el monótono del anfitrión; la hora que dice
# el núcleo al volver (ya justa: el hilo «hora» y el borde del segundo del
# CMOS), frente al anfitrión: de una vuelta a otra y de la primera a la
# última, 150 ms como mucho. Y con «hora=vieja» (lo de antes: sumar los
# segundos enteros del CMOS) la misma prueba ve el fallo (hasta 1 s cada vez).
if [ -w /dev/kvm ] && [ -f $OVMF_C ] && [ -f "$T/us3/hispa64.img" ]; then
  python3 -I "$AQUI/aguante/horas3.py" "$T/us3/hispa64.img" "$T/horas3" --veces 10 > "$T/horas3.txt" 2>&1
  python3 -I "$AQUI/aguante/horas3.py" "$T/us3/hispa64.img" "$T/horas3v" --veces 8 --linea hora=vieja > "$T/horas3v.txt" 2>&1
  h3() { python3 -I -c "import json,sys;print(json.loads(sys.argv[1].split(' ', 2)[2])[sys.argv[2]])" "$(grep '^HORAS3 ' "$1" | tail -1)" "$2" 2> /dev/null; }
  if grep -q '^HORAS3 bien ' "$T/horas3.txt" && grep -q '^HORAS3 MAL ' "$T/horas3v.txt" && [ "$(h3 "$T/horas3v.txt" veces)" = 8 ] && [ "$(h3 "$T/horas3v.txt" peor_ms)" -gt 150 ]; then
    ok "[0.14.1] la hora al suspender (UEFI, KVM, 4 procesadores): 10 suspensiones seguidas (de 0,3 a 7,9 s dormido); de una a otra la hora se va $(h3 "$T/horas3.txt" peor_ms) ms como mucho y de la primera a la última, $(h3 "$T/horas3.txt" total_ms) ms (el hilo «hora»: el CMOS + D en el borde del segundo); con «hora=vieja» (sumar los segundos enteros), hasta $(h3 "$T/horas3v.txt" peor_ms) ms de una a otra"
  else ko "[0.14.1] la hora se va al suspender: $(grep '^HORAS3 ' "$T/horas3.txt" | tail -1 | cut -c1-300) | con hora=vieja: $(grep '^HORAS3 ' "$T/horas3v.txt" | tail -1 | cut -c1-200)"; fi
fi
# ---- [0.15] la frecuencia del TSC, afinada contra el HPET (docs/64/HISPA-64.md, sección 55) ----
# Con «prueba=tscmal» la del arranque va un 1 % de más (la hora iría un 1 %
# atrasada, como en el E14 tras dormirse el anfitrión: un 0,7 %); el hilo
# «tsc» la mide contra el HPET (a los 7 s y cada 30) y la deja en la de verdad
# («hora=traza»: lo dice por el puerto serie). 50 s con KVM y 2 procesadores.
if [ -w /dev/kvm ] && [ -f $OVMF_C ] && [ -f "$T/us3/hispa64.img" ]; then
  python3 -I -c "import sys; sys.path.insert(0, sys.argv[1]); import aguante; aguante.prepara_imagen(sys.argv[2], sys.argv[3], sys.argv[4])" "$AQUI/aguante" "$T/us3/hispa64.img" "$T/tscmal.img" "sinred hora=traza prueba=tscmal" > /dev/null 2>&1
  cp $OVMF_V "$T/varstsc.fd"; rm -f "$T/tscmal.txt"
  timeout 50 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varstsc.fd" \
    -drive file="$T/tscmal.img",format=raw,if=none,id=b0 -device ide-hd,drive=b0,bus=ide.0 $DBG -display none -serial file:"$T/tscmal.txt" -no-reboot -nic none > /dev/null 2>&1
  rm -f "$T/tscmal.img"
  # (la última, también si va detrás del indicador del intérprete: «/> Reloj: ...»)
  l=$(serie "$T/tscmal.txt" | grep -o "Reloj: el TSC, afinado contra el HPET: [0-9]* kHz (al arrancar, [0-9]* kHz)$" | tail -1)
  x=$(sed 's/.*HPET: \([0-9]*\) kHz.*/\1/' <<< "$l"); y=$(sed 's/.*arrancar, \([0-9]*\) kHz.*/\1/' <<< "$l")
  # La de verdad es la medida del arranque (y sin el 1 %) o, si esa se fue,
  # la que dice KVM: el 02/12 en el E14 las tres medidas de 50 ms del
  # arranque coincidían pero iban un 3 % bajas (2.529 MHz; KVM, 2.611) y el
  # afinado la dejó en 2.611. Se pide que la afinada quede a menos de un
  # 0,3 % de una de las dos y a más de un 0,5 % de la del arranque.
  k=$(serie "$T/tscmal.txt" | grep -o "KVM dice [0-9]*" | head -1 | grep -o "[0-9]*$"); k=${k:-0}
  cerca() { [ $(( ($1 - $2) * ($1 - $2) )) -lt $(( ($2 * 3 / 1000) * ($2 * 3 / 1000) )) ]; }
  if [ -n "$l" ] && ! cerca "$x" "$y" && [ $(( (y - x) * (y - x) )) -gt $(( (y / 200) * (y / 200) )) ] && { cerca "$x" $((y * 100 / 101)) || { [ "$k" -gt 0 ] && cerca "$x" "$k"; }; }; then
    ok "[0.15] la frecuencia del TSC, afinada contra el HPET (KVM, «prueba=tscmal»: la del arranque, un 1 % de más): $y kHz al arrancar, $x kHz afinada ($(serie "$T/tscmal.txt" | grep -c '^Reloj: el TSC, afinado') cambios en 50 s)"
  else ko "[0.15] la frecuencia del TSC no se afina contra el HPET: «$l» $(serie "$T/tscmal.txt" | grep -E '^  TSC:|parado' | head -2 | paste -sd '|')"; fi
fi
# ---- [0.14.1] la tormenta de procesos, hilos y descriptores (docs/64/HISPA-64.md, sección 53) ----
# Con la misma imagen y otra línea («tormenta=N»: MTORMENTA y nada más), con
# KVM y 4 procesadores: seis hilos de un proceso que a la vez hacen
# posix_spawn de lo que no existe, fork, hilos que nacen y mueren, y abren y
# cierran sockets, eventfd y tuberías (20 s); y solo sockets de red contra
# fork (1000 + 15 s). Antes el núcleo se paraba en segundos: el hijo de fork
# pedía su referencia de un descriptor que otro hilo del padre ya había
# cerrado (un bloque liberado del montón) y se quedaba con él colgando.
# Y (2000 + 15 s) unos hilos abren y cierran descriptores y otros los usan a
# la vez por su número: antes la llamada leía la tabla después de tomarlo y
# seguía con un objeto a 0 (un fallo de página del núcleo en Vfs64.vfs_lee).
if [ -w /dev/kvm ] && [ -f $OVMF_C ] && [ -f "$T/us3/hispa64.img" ]; then
  tor() {   # SALIDA LÍNEA
    python3 -I -c "import sys; sys.path.insert(0, sys.argv[1]); import aguante; aguante.prepara_imagen(sys.argv[2], sys.argv[3], sys.argv[4])" "$AQUI/aguante" "$T/us3/hispa64.img" "$T/tor.img" "$2" > /dev/null 2>&1
    cp $OVMF_V "$T/varstor.fd"; rm -f "$1"
    timeout 300 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 1024 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varstor.fd" \
      -drive file="$T/tor.img",format=raw,if=none,id=b0 -device ide-hd,drive=b0,bus=ide.0 $DBG -display none -serial file:"$1" -no-reboot -nic none > /dev/null 2>&1
  }
  tor "$T/tor1.txt" "apagar sinred tormenta=20"; c1=$?
  tor "$T/tor2.txt" "apagar sinred tormenta=1015"; c2=$?
  tor "$T/tor3.txt" "apagar sinred tormenta=2015"; c3=$?
  rm -f "$T/tor.img"
  if [ $c1 = 85 ] && [ $c2 = 85 ] && [ $c3 = 85 ] && hay "$T/tor1.txt" "^MTORMENTA: todo bien (14 pruebas)$" && hay "$T/tor2.txt" "^MTORMENTA: todo bien (14 pruebas)$" && hay "$T/tor3.txt" "^MTORMENTA: todo bien (14 pruebas)$" \
     && hay "$T/tor1.txt" "^Programa «MTORMENTA 20»: acaba con el código 0, como debe" && hay "$T/tor2.txt" "^Programa «MTORMENTA 1015»: acaba con el código 0, como debe" && hay "$T/tor3.txt" "^Programa «MTORMENTA 2015»: acaba con el código 0, como debe" \
     && ! hay "$T/tor1.txt" "se ha parado" && ! hay "$T/tor2.txt" "se ha parado" && ! hay "$T/tor3.txt" "se ha parado"; then
    ok "[0.14.1] la tormenta de procesos, hilos y descriptores (UEFI, KVM, 4 procesadores; MTORMENTA, 6 hilos a la vez): 20 s de todo ($(serie "$T/tor1.txt" | grep '^  posix_spawn de lo que no existe' | sed 's/^  //')) y 15 s de sockets de red contra fork ($(serie "$T/tor2.txt" | grep '^  posix_spawn de lo que no existe' | grep -o 'fork: [0-9]*'), $(serie "$T/tor2.txt" | grep '^  posix_spawn de lo que no existe' | grep -o 'tandas de descriptores: [0-9]*')) y 15 s de usar descriptores mientras otros hilos los cierran y abren otros en su número ($(serie "$T/tor3.txt" | grep '^  posix_spawn de lo que no existe' | grep -o 'tandas de descriptores: [0-9]*') y $(serie "$T/tor3.txt" | grep '^  posix_spawn de lo que no existe' | grep -o 'existe: [0-9]*' | grep -o '[0-9]*') pasadas de read, fstat, lseek, poll, dup, fcntl y write); el núcleo no se para, el hijo no se queda con descriptores ya cerrados y cada llamada sigue con lo que tomó"
  else ko "[0.14.1] la tormenta de procesos para el núcleo o sale mal (códigos $c1, $c2 y $c3): $(serie "$T/tor1.txt" | grep -E 'MTORMENTA|  MAL|parado|En el bloque|Llamada desde' | cut -c1-200 | paste -sd '|' | cut -c1-700) || $(serie "$T/tor2.txt" | grep -E 'MTORMENTA|  MAL|parado|En el bloque|Llamada desde' | cut -c1-200 | paste -sd '|' | cut -c1-700) || $(serie "$T/tor3.txt" | grep -E 'MTORMENTA|  MAL|parado|En la función|Llamada desde' | cut -c1-200 | paste -sd '|' | cut -c1-700)"; fi
fi
# ---- [etapa 11] el sonido: HD Audio y /dev/dsp (MSONIDO), lo que graba QEMU ----
OYE="$C/nucleo32/sonido/oye.py"
sonido_bien() {   # SALIDA GRABACIÓN: dos ráfagas, de 440 Hz (1 s) y de 1000 Hz (0,5 s), sin cortes
  local r0 r1
  r0=$(python3 -I "$OYE" "$2" 440,1000 2> /dev/null | sed -n 1p); r1=$(python3 -I "$OYE" "$2" 440,1000 2> /dev/null | sed -n 2p)
  [ "$(python3 -I "$OYE" "$2" 440,1000 2> /dev/null | wc -l)" = 2 ] && hay "$1" "^MSONIDO: todo bien (15 pruebas)$" \
    && awk -v a="$r0" -v b="$r1" 'BEGIN { split(a, x, " "); split(b, y, " ");
         exit !(x[5] >= 950 && x[5] <= 1060 && x[6] >= 400 && x[6] <= 480 && x[9] == 0 && x[10] ~ /^440=(8[5-9]|9[0-9])[0-9][0-9]$/ &&
                y[5] >= 470 && y[5] <= 560 && y[6] >= 920 && y[6] <= 1080 && y[9] == 0 && y[11] ~ /^1000=(8[5-9]|9[0-9])[0-9][0-9]$/) }'
}
SON=$T/s11; mkdir -p "$SON"; rm -f "$SON"/*.wav
mb1 "apagar sinred" "$T/e11s.txt" 256 -machine q35 -smp 2 -audiodev wav,id=snd0,path="$SON/ich6.wav",out.frequency=48000 -device intel-hda -device hda-output,audiodev=snd0; c=$?
if [ $c = 85 ] && hay "$T/e11s.txt" "^Sonido: 00:0[0-9A-F].0 8086:2668, HD Audio (GCAP 4401), el códec 1AF4:0012 (con las órdenes inmediatas); el pin [0-9]* (línea) desde el DAC [0-9]*; /dev/dsp$" \
   && sonido_bien "$T/e11s.txt" "$SON/ich6.wav" && hay "$T/e11s.txt" "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 11, el sonido (intel-hda y hda-output, 2 procesadores): «$(serie "$T/e11s.txt" | grep '^Sonido:' | cut -d, -f2- | sed 's/^ //')»; MSONIDO por /dev/dsp; lo grabado: $(python3 -I "$OYE" "$SON/ich6.wav" 440,1000 | awk '{ printf "%s%s ms a %s Hz (%s cortes)", (NR > 1 ? " y " : ""), $5, $6, $9 }')"
else ko "etapa 11, el sonido (intel-hda) no sale (código $c): $(serie "$T/e11s.txt" | grep -E '^Sonido|^MSONIDO|^  /dev/dsp|MAL|parado' | paste -sd '|') $(python3 -I "$OYE" "$SON/ich6.wav" 440,1000 2>&1 | paste -sd '|')"; fi
mb1 "apagar sinred" "$T/e11s9.txt" 256 -machine q35 -audiodev wav,id=snd0,path="$SON/ich9.wav",out.frequency=48000 -device ich9-intel-hda -device hda-duplex,audiodev=snd0; c=$?
if [ $c = 85 ] && hay "$T/e11s9.txt" "^Sonido: 00:0[0-9A-F].0 8086:293E, HD Audio (GCAP 4401), el códec 1AF4:0022 " \
   && sonido_bien "$T/e11s9.txt" "$SON/ich9.wav" && hay "$T/e11s9.txt" "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "etapa 11, el sonido (ich9-intel-hda y hda-duplex, 1 procesador): lo grabado, $(python3 -I "$OYE" "$SON/ich9.wav" 440,1000 | awk '{ printf "%s%s ms a %s Hz (%s cortes)", (NR > 1 ? " y " : ""), $5, $6, $9 }')"
else ko "etapa 11, el sonido (ich9-intel-hda) no sale (código $c): $(serie "$T/e11s9.txt" | grep -E '^Sonido|^MSONIDO|MAL|parado' | paste -sd '|') $(python3 -I "$OYE" "$SON/ich9.wav" 440,1000 2>&1 | paste -sd '|')"; fi
# ---- [etapa 11 a] imprimir (programas/imprimir: IMPRIMIR, IPP sin CUPS; la orden
# PDF; Cuentas a PDF; «Imprimir…» de NAVEGADOR) contra una impresora de mentira
# en el anfitrión (imprimir/ipp_prueba.py: una «sin controlador» con PDF y PWG
# raster, y otra solo con PWG raster), que comprueba cada trabajo (el PDF entero:
# la tabla xref, los flujos, las páginas, el texto y las imágenes; el PWG raster,
# cada fila) ----
RP=$T/imprimir; rm -rf "$RP"; mkdir -p "$RP/pdf" "$RP/pwg" "$RP/tls"; IPPS=$AQUI/programas/imprimir/ipp_prueba.py
(exec python3 -I "$IPPS" "$RP/pdf" --color C81E3C) > "$RP/srv1.txt" 2>&1 & PIP1=$!
(exec python3 -I "$IPPS" "$RP/pwg" --sinpdf) > "$RP/srv2.txt" 2>&1 & PIP2=$!
for i in $(seq 1 50); do grep -q '^listo' "$RP/srv1.txt" 2> /dev/null && grep -q '^listo' "$RP/srv2.txt" 2> /dev/null && break; sleep 0.2; done
PI1=$(grep -o '^listo [0-9]*' "$RP/srv1.txt" | grep -o '[0-9]*$'); PI2=$(grep -o '^listo [0-9]*' "$RP/srv2.txt" | grep -o '[0-9]*$')
# (y otra por TLS, ipps://, con un certificado hecho por ella: el de servidores.py)
python3 -I "$AQUI/programas/red/servidores.py" certs "$RP/certs" impresora.prueba > /dev/null 2>&1
(exec python3 -I "$IPPS" "$RP/tls" --tls "$RP/certs/servidor.pem" "$RP/certs/servidor.key") > "$RP/srv4.txt" 2>&1 & PIP4=$!
for i in $(seq 1 50); do grep -q '^listo' "$RP/srv4.txt" 2> /dev/null && break; sleep 0.2; done
PI4=$(grep -o '^listo [0-9]*' "$RP/srv4.txt" | grep -o '[0-9]*$')
# (y la búsqueda con DNS-SD, por unicast al anfitrión, en 127.0.0.1:5353, si está libre)
PIP3=""; MDNS=0
if [ -n "$PI1" ]; then
  (exec python3 -I "$IPPS" --mdns "$PI1") > "$RP/srv3.txt" 2>&1 & PIP3=$!
  for i in $(seq 1 25); do grep -q '^listo' "$RP/srv3.txt" 2> /dev/null && { MDNS=1; break; }; sleep 0.2; done
fi
# (1) por multiboot, con RED.PRB: Cuentas hace el PDF de una hoja (--convierte) e
# IMPRIMIR lo manda: a la de PDF (el texto de las celdas, en el PDF que llega), a
# la de PWG raster (pintado por Hispa-PDF a 300 ppp), a la de siempre (-g, en
# /tmp/.config: HOME es «/»); sin impresora que conteste (código 3); un archivo
# que no está (6); lo que dice la impresora (-m); y PDF INFO del PDF de Cuentas
if [ -x "$T/prog/IMPRIMIR" ] && [ -x "$T/prog/CUENTAS" ] && [ -n "$PI1" ] && [ -n "$PI2" ] && [ -n "$PI4" ]; then
  printf 'Concepto;Importe\nCuota de noviembre;25,50\nBingo del jueves;61,90\nTotal;=B2+B3\n' > "$RP/PRUEBA.CSV"
  {
    echo "CUENTAS --convierte /PRUEBA.CSV /tmp/PRUEBA.PDF"
    echo "PDF INFO /tmp/PRUEBA.PDF"
    echo "IMPRIMIR -m -i ipp://10.0.2.2:$PI1/ipp/print"
    echo "IMPRIMIR -i ipp://10.0.2.2:$PI1/ipp/print -t Cuentas /tmp/PRUEBA.PDF"
    echo "IMPRIMIR -i ipp://10.0.2.2:$PI2/ipp/print -t Raster /tmp/PRUEBA.PDF"
    echo "=2 IMPRIMIR /tmp/PRUEBA.PDF"
    echo "=1 IMPRIMIR -g 10.0.2.2:$PI1/ipp/print"
    echo "IMPRIMIR -g ipp://10.0.2.2:$PI1/ipp/print"
    echo "IMPRIMIR -t Siempre /tmp/PRUEBA.PDF"
    echo "=3 IMPRIMIR -i ipp://10.0.2.2:1/ipp/print /tmp/PRUEBA.PDF"
    echo "=6 IMPRIMIR -i ipp://10.0.2.2:$PI1/ipp/print /NOESTA.PDF"
    [ $MDNS = 1 ] && echo "IMPRIMIR -b 10.0.2.2"
    echo "IMPRIMIR -i ipps://10.0.2.2:$PI4/ipp/print -t TLS1 /tmp/PRUEBA.PDF"
    echo "IMPRIMIR -i ipps://10.0.2.2:$PI4/ipp/print -t TLS2 /tmp/PRUEBA.PDF"
  } > "$RP/RED.PRB"
  m="$RP/RED.PRB,$RP/PRUEBA.CSV"; for f in "$T"/prog/*; do m="$m,$f"; done
  rm -f "$RP/mb.txt"
  timeout 300 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$m" -append "apagar sinmusl" -display none -serial file:"$RP/mb.txt" \
    -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -nic user,model=e1000 > /dev/null 2>&1; c=$?
  vp=$(serie "$RP/mb.txt"); s1=$(cat "$RP/srv1.txt"); s2=$(cat "$RP/srv2.txt")
  if [ $c = 85 ] && grep -q "^cuentas: PRUEBA.CSV (Texto separado por comas (.CSV), 1 hojas) -> PRUEBA.PDF" <<< "$vp" \
     && grep -q "^/tmp/PRUEBA.PDF: PDF 1.7, 1 páginas$" <<< "$vp" \
     && grep -q "^IMPRIMIR: la impresora: Impresora de prueba de Hispa-64 (lista)$" <<< "$vp" && grep -q "^  formatos: application/pdf image/pwg-raster" <<< "$vp" \
     && grep -q "^IMPRIMIR: mandado a ipp://10.0.2.2:$PI1/ipp/print: trabajo 1, en PDF (" <<< "$vp" \
     && grep -q "^IMPRIMIR: mandado a ipp://10.0.2.2:$PI2/ipp/print: trabajo 1, en PWG raster (1 página a 300 ppp, en color; " <<< "$vp" \
     && grep -q "^IMPRIMIR: no hay impresora: diga cuál con -i" <<< "$vp" && grep -q "^IMPRIMIR: «10.0.2.2:$PI1/ipp/print» no es una URI de impresora" <<< "$vp" \
     && grep -q "^IMPRIMIR: la impresora de siempre: ipp://10.0.2.2:$PI1/ipp/print (en /tmp/.config/impresora.txt)$" <<< "$vp" \
     && grep -q "^IMPRIMIR: mandado a ipp://10.0.2.2:$PI1/ipp/print: trabajo 2, en PDF (" <<< "$vp" \
     && grep -q "^IMPRIMIR: no se puede llegar a 10.0.2.2:1: no contesta en ese puerto" <<< "$vp" \
     && grep -q "^IMPRIMIR: /NOESTA.PDF: no está$" <<< "$vp" \
     && { [ $MDNS = 0 ] || grep -q "^IMPRIMIR: en la red: «Impresora de prueba»: ipp://10.0.2.2:$PI1/ipp/print$" <<< "$vp"; } \
     && [ "$(grep -c "^IMPRIMIR: el certificado de 10.0.2.2, la primera vez: se confía en él y se apunta su huella (SHA-256 " <<< "$vp")" = 1 ] \
     && grep -q "^IMPRIMIR: mandado a ipps://10.0.2.2:$PI4/ipp/print: trabajo 1, en PDF (" <<< "$vp" && grep -q "^IMPRIMIR: mandado a ipps://10.0.2.2:$PI4/ipp/print: trabajo 2, en PDF (" <<< "$vp" \
     && grep -q "^trabajo 2 («TLS2», application/pdf, [0-9]* octetos): PDF bien: 1 página" "$RP/srv4.txt" && grep -q "^TLS: TLSv1.2$" "$RP/srv4.txt" \
     && ! grep -q "^Programa «.*»: acaba con el código [0-9]*$" <<< "$vp" && ! grep -q "  MAL: " <<< "$vp" \
     && grep -q "^trabajo 1 («Cuentas», application/pdf, [0-9]* octetos): PDF bien: 1 página, texto «ConceptoImporteCuota de noviembre25,5Bingo del jueves61,9Total87,4PRUEBAPágina 1 de 1»$" <<< "$s1" \
     && grep -q "^trabajo 2 («Siempre», application/pdf, " <<< "$s1" \
     && grep -q "^trabajo 1 («Raster», image/pwg-raster, [0-9]* octetos): PWG bien: 1 página, 2480x3508 a 300 ppp, en sRGB; puntos oscuros: [0-9][0-9][0-9][0-9]*$" <<< "$s2"; then
    ok "[etapa 11 a] imprimir sin CUPS: Cuentas a PDF (--convierte; PDF INFO lo lee) e IMPRIMIR por IPP a una impresora de mentira: lo que admite (Get-Printer-Attributes), el PDF (llega entero, con el texto de las celdas: «Cuota de noviembre 25,5…»), a PWG raster si no admite PDF (pintado por Hispa-PDF: $(grep -o '2480x3508 a 300 ppp, en sRGB; puntos oscuros: [0-9]*' <<< "$s2")), la impresora de siempre (-g, en /tmp/.config), y los errores (sin impresora, 2; no contesta, 3; el archivo no está, 6); por TLS (ipps://, TLS 1.2 con BearSSL: el certificado de la impresora, apuntado la primera vez y comparado la segunda)$( [ $MDNS = 1 ] && echo '; y buscarla con DNS-SD (_ipp._tcp.local, por unicast al anfitrión: la multidifusión, cuando el núcleo la tenga)')"
  else ko "[etapa 11 a] imprimir sin CUPS no hace lo que debe (código $c): $(grep -E '^cuentas|^IMPRIMIR|^Programa «(IMPRIMIR|CUENTAS|PDF)|  MAL|parado' <<< "$vp" | head -14 | cut -c1-150 | paste -sd '|'); la impresora: $(grep '^trabajo\|mal hecha' "$RP"/srv?.txt | cut -c1-200 | paste -sd '|')"; fi
fi
# (2) NAVEGADOR (con la imagen del navegador de la 10 h, KVM y 3 GB): Ctrl+P y «Elegir la
# impresora…» (el cuadro de pregunta: la dirección de la de mentira), Ctrl+P e «Imprimir en …»
# (la página de prueba, paginas/imprimir.html, más alta que una hoja y con tres bloques de un
# color: llega un PDF de 2 hojas con sus puntos), y Ctrl+P y «Guardar como PDF…» (el selector de
# archivos para guardar, con el título de la página de nombre: el PDF, en la casa)
if [ -c /dev/kvm ] && [ -x "$T/progweb/NAVEGADOR" ] && [ -x "$T/prog/IMPRIMIR" ] && [ -f $OVMF_C ] && [ -f "$T/uefi-nav/hispa64.img" ] && [ -n "$PI1" ]; then
  OFI=$(( 2048 * 512 ))
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" ::boot/grub/grub.cfg "$RP/grub-antes.cfg" 2> /dev/null
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$T/prog/IMPRIMIR" ::boot/prog/IMPRIMIR 2> /dev/null
  sed 's|navegador=file:///tmp/web/paginas/ventana.html|navegador=file:///tmp/web/paginas/imprimir.html|; s|^\(  module2 /boot/HISPA64.SIM HISPA64.SIM\)$|\1\n  module2 /boot/prog/IMPRIMIR IMPRIMIR|' "$RP/grub-antes.cfg" > "$RP/grub-imp.cfg"
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$RP/grub-imp.cfg" ::boot/grub/grub.cfg 2> /dev/null
  SP="$RP/nav.txt"; MP="$RP/mon.sock"; rm -f "$SP" "$MP"; cp $OVMF_V "$RP/vars.fd"
  timeout 900 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 3072 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$RP/vars.fd" -drive file="$T/uefi-nav/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$SP" \
    -monitor unix:"$MP",server,nowait -no-reboot -nic user,model=e1000 > /dev/null 2>&1 &
  qp=$!
  bienp=1; faltap=""
  esperap() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SP" | grep -q -- "$1" && return 0; sleep 0.2; done; bienp=0; faltap="$faltap|$1"; echo "  (etapa 11 a: no llega «$1»)"; return 1; }
  teclasp() { python3 -I "$AQUI/programas/teclas.py" "$MP" "$@" 2> /dev/null; sleep 0.3; }
  esperap "^NAVEGADOR: cargada file:///tmp/web/paginas/imprimir.html$" 240 && sleep 1.5
  teclasp '{ctrl-p}'; esperap "^VENTANAS: menú emergente de «.*» (4 opciones)$" 20 && sleep 0.5
  teclasp '{abajo}{abajo}{intro}'; esperap "^NAVEGADOR: cuadro «impresora»" 20 && sleep 0.5
  teclasp "ipp://10.0.2.2:$PI1/ipp/print{intro}"; esperap "^NAVEGADOR: la impresora, ipp://10.0.2.2:$PI1/ipp/print (en \(/tmp\|/casa\)/.config/impresora.txt)$" 20
  teclasp '{ctrl-p}'; esperap "^VENTANAS: menú emergente de «.*» (4 opciones)$" 20 && sleep 0.5
  teclasp '{abajo}{abajo}{intro}'; esperap "^NAVEGADOR: imprimir: mandado a ipp://10.0.2.2:$PI1/ipp/print: trabajo [0-9]*, en PDF (.*) (código 0)$" 120
  teclasp '{ctrl-p}'; sleep 1; teclasp '{abajo}{intro}'; esperap "^NAVEGADOR: cuadro «guardar»" 20 && sleep 0.8
  teclasp '{intro}'; esperap "^NAVEGADOR: PDF hecho \(/tmp/web/casa\|/casa/Documentos\)/Hoja para imprimir.pdf ([0-9]* hojas, [0-9]* octetos)$" 120
  sleep 1
  kill $qp 2> /dev/null; wait $qp 2> /dev/null
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$RP/grub-antes.cfg" ::boot/grub/grub.cfg 2> /dev/null
  mdel -i "$T/uefi-nav/hispa64.img@@$OFI" ::boot/prog/IMPRIMIR 2> /dev/null
  vn=$(serie "$SP"); s1=$(cat "$RP/srv1.txt")
  tp=$(grep "^trabajo [0-9]* («Hoja para imprimir», application/pdf, " <<< "$s1" | tail -1)
  hp=$(grep -o "^NAVEGADOR: PDF hecho \(/tmp/web/casa\|/casa/Documentos\)/Hoja para imprimir.pdf ([0-9]* hojas" <<< "$vn" | grep -o '[0-9]* hojas' | grep -o '[0-9]*')
  rp=$(sed -n 's/.*, \([0-9]*\) puntos del color C81E3C.*/\1/p' <<< "$tp")
  if [ "$bienp" = 1 ] && grep -q ": PDF bien: 2 páginas, 2 imágenes (" <<< "$tp" && [ "${rp:-0}" -gt 1000000 ] && [ "$hp" = 2 ] \
     && grep -q "^NAVEGADOR: la casa, \(/tmp/web/casa (en la memoria: se pierde al apagar)\|/casa (en el disco)\)$" <<< "$vn"; then
    ok "[etapa 11 a] «Imprimir…» de NAVEGADOR (Ctrl+P): la impresora elegida (en /tmp/.config, la de IMPRIMIR y la oficina), la página entera pintada por Ladybird a un PDF de hojas A4 y por IPP a la de mentira ($(sed 's/.*: PDF bien: //; s/, texto.*//' <<< "$tp")), y «Guardar como PDF…» con el selector para guardar (el título de la página de nombre: 2 hojas)"
  else ko "[etapa 11 a] «Imprimir…» de NAVEGADOR no hace lo que debe: falta ${faltap#|}; la impresora: ${tp:-nada}; $(grep -E '^NAVEGADOR: (imprimir|PDF|cuadro|la impresora|aviso)|parado' <<< "$vn" | tail -8 | cut -c1-160 | paste -sd '|')"; fi
fi
# (3) Cuentas en el escritorio (la misma imagen, con el intérprete: «VENTANAS CUENTAS»): lo
# escrito en A1 y Ctrl+P: el cuadro «Imprimir» (la impresora, escrita) y la hoja, a la de PDF
if [ -c /dev/kvm ] && [ -x "$T/prog/IMPRIMIR" ] && [ -x "$T/prog/CUENTAS" ] && [ -f $OVMF_C ] && [ -f "$T/uefi-nav/hispa64.img" ] && [ -n "$PI1" ]; then
  OFI=$(( 2048 * 512 ))
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" ::boot/grub/grub.cfg "$RP/grub-antes.cfg" 2> /dev/null
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$T/prog/IMPRIMIR" ::boot/prog/IMPRIMIR 2> /dev/null
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$T/prog/CUENTAS" ::boot/prog/CUENTAS 2> /dev/null
  sed 's|escritorio navegador=file:///tmp/web/paginas/ventana.html ||; s|^\(  module2 /boot/HISPA64.SIM HISPA64.SIM\)$|\1\n  module2 /boot/prog/IMPRIMIR IMPRIMIR\n  module2 /boot/prog/CUENTAS CUENTAS|' "$RP/grub-antes.cfg" > "$RP/grub-cu.cfg"
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$RP/grub-cu.cfg" ::boot/grub/grub.cfg 2> /dev/null
  SP="$RP/cu.txt"; MP="$RP/moncu.sock"; rm -f "$SP" "$MP"; cp $OVMF_V "$RP/varscu.fd"
  timeout 600 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 3072 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$RP/varscu.fd" -drive file="$T/uefi-nav/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$SP" \
    -monitor unix:"$MP",server,nowait -no-reboot -nic user,model=e1000 > /dev/null 2>&1 &
  qp=$!
  bienp=1; faltap=""
  esperap() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SP" | grep -q -- "$1" && return 0; sleep 0.2; done; bienp=0; faltap="$faltap|$1"; echo "  (etapa 11 a: no llega «$1»)"; return 1; }
  teclasp() { python3 -I "$AQUI/programas/teclas.py" --serie "$SP" "$MP" "$@" 2> /dev/null; sleep 0.3; }
  esperap "^/.*> " 240 && sleep 1
  teclasp 'VENTANAS CUENTAS{intro}'; esperap "cuentas: lista (" 90 && sleep 2
  teclasp 'Hola, Hispa-64{intro}'; sleep 1
  teclasp '{ctrl-p}'; esperap "^cuentas: cuadro «Imprimir»" 20 && sleep 1
  teclasp "ipp://10.0.2.2:$PI1/ipp/print{intro}"; esperap "^cuentas: imprimir: " 60 && sleep 1
  kill $qp 2> /dev/null; wait $qp 2> /dev/null
  mcopy -o -i "$T/uefi-nav/hispa64.img@@$OFI" "$RP/grub-antes.cfg" ::boot/grub/grub.cfg 2> /dev/null
  mdel -i "$T/uefi-nav/hispa64.img@@$OFI" ::boot/prog/IMPRIMIR ::boot/prog/CUENTAS 2> /dev/null
  vc=$(serie "$SP"); tc=$(grep "^trabajo [0-9]* («Libro de Cuentas», application/pdf, " "$RP/srv1.txt" | tail -1)
  if [ "$bienp" = 1 ] && grep -q "^cuentas: imprimir: mandado a ipp://10.0.2.2:$PI1/ipp/print: trabajo [0-9]*, en PDF (" <<< "$vc" \
     && grep -q ": PDF bien: 1 página, texto «Hola, Hispa-64Hoja1Página 1 de 1»$" <<< "$tc"; then
    ok "[etapa 11 a] Cuentas imprime (en el escritorio, Ctrl+P: el cuadro «Imprimir» con la impresora escrita; la hoja, en PDF por IPP: $(sed 's/.*: PDF bien: //' <<< "$tc"))"
  else ko "[etapa 11 a] Cuentas no imprime: falta ${faltap#|}; la impresora: ${tc:-nada}; $(grep -E '^cuentas|parado' <<< "$vc" | tail -5 | cut -c1-160 | paste -sd '|')"; fi
fi
kill $PIP1 $PIP2 $PIP3 $PIP4 2> /dev/null; wait $PIP1 $PIP2 $PIP3 $PIP4 2> /dev/null

# ---- [adelgaza] la mezcla: varios /dev/dsp a la vez (MMEZCLA, con «mezcla»), lo que graba QEMU ----
# (dos programas y SONAR con AVISO.WAV a la vez, cada uno con su formato y su
# volumen; dos cuadradas que se saturan; GETODELAY y GETOPTR con la posición
# de la tarjeta; 4 procesadores, y con KVM si lo hay)
KVMS=""; [ -w /dev/kvm ] && KVMS="-enable-kvm -cpu host"
# shellcheck disable=SC2086
mb1 "apagar sinred mezcla mandosim" "$T/emz.txt" 512 -machine q35 -smp 4 $KVMS -audiodev wav,id=snd0,path="$SON/mezcla.wav",out.frequency=48000 -device intel-hda -device hda-output,audiodev=snd0; c=$?
if [ $c = 85 ] && hay "$T/emz.txt" "^MMEZCLA: todo bien (24 pruebas)$" && hay "$T/emz.txt" "^MSONIDO: todo bien (15 pruebas)$" \
   && python3 -I "$AQUI/oyemezcla.py" "$SON/mezcla.wav" > "$SON/mezcla.txt" 2>&1 && hay "$T/emz.txt" "^Hispa-64 etapa 11: todo en orden.$"; then
  ok "la mezcla del sonido (intel-hda, 4 procesadores$([ -n "$KVMS" ] && echo ", KVM")): dos programas y SONAR a la vez ($(grep -o 'hijo al 80 %: 1000 Hz a [0-9]*' "$SON/mezcla.txt" | grep -o '[0-9]*$') de 7.200; el aviso, $(grep -o 'AVISO.WAV): [0-9]*' "$SON/mezcla.txt" | grep -o '[0-9]*$')); sin cortes; la saturación, $(grep -o 'saturadas (32.767 o -32.768): [0-9]* de [0-9]*' "$SON/mezcla.txt" | cut -d: -f2 | sed 's/^ //') muestras sin dar la vuelta; $(serie "$T/emz.txt" | grep -o 'GETODELAY: [0-9]* y, [0-9]* ms después, [0-9]* (baja [0-9]*; en ese tiempo suenan [0-9]*)' | head -1)"
else ko "la mezcla del sonido no sale (código $c): $(serie "$T/emz.txt" | grep -E '^MMEZCLA|^MSONIDO|MAL|parado|GETODELAY' | paste -sd '|') $(grep -E '^MAL' "$SON/mezcla.txt" 2> /dev/null | paste -sd '|')"; fi
# [juegos] los mandos de juegos (MMANDOS, con «mandosim», en el mismo arranque):
# mandos simulados con los descriptores de un DualShock 4 y de un mando
# genérico; /dev/input/js*, MANDOS.INI, enchufar y desenchufar
if hay "$T/emz.txt" "^MMANDOS: todo bien (33 pruebas)$" && hay "$T/emz.txt" "^Mandos: 3 mandos vistos, [0-9]* informes, [0-9]* sucesos dados, 0 perdidos$"; then
  ok "[juegos] los mandos de juegos (MMANDOS, mandos simulados): el DualShock 4 con la configuración de fábrica (cruz = A...) y uno genérico tal cual y con MANDOS.INI (el de Hispa-Pentium); /dev/input/js0 y js1 (JSIOCGAXES, JSIOCGBUTTONS, JSIOCGNAME, el estado al abrir), poll, 100 informes seguidos sin perder ninguno, desenchufar (ENODEV, POLLERR); $(serie "$T/emz.txt" | grep -o 'del informe al programa (poll): [0-9]* µs como mucho')"
else ko "[juegos] los mandos de juegos no van: $(serie "$T/emz.txt" | grep -E '^MMANDOS|^Mandos: [0-9]|  MAL' | tail -5 | paste -sd '|')"; fi
# ---- [etapa 12] instalar en el disco y actualizar (docs/64/HISPA-64.md, sección 29) ----
# INSTALAR (programas/instalar): en el intérprete, con las teclas, en un NVMe
# vacío (una confirmación mal escrita no toca nada; luego «BORRAR» y el
# usuario), y lo instalado arranca solo, sin la memoria, por UEFI y por la
# BIOS (con la casa en el disco: suspender ya se ofrece); desde el escritorio
# de la memoria USB (UEFI), con el ratón y las teclas, en un disco GPT con un
# Windows de mentira (su partición EFI, la reservada, la de datos en NTFS y
# la de recuperación), en el espacio libre: lo de Windows, igual octeto a
# octeto (y sus entradas de la tabla), la entrada «Hispa-64» primera en el
# firmware, y sin la memoria arranca Hispa-64 (no el Windows de mentira de
# \EFI\BOOT) con «Windows» en el menú; en un disco MBR con Windows (por la
# BIOS: GRUB en la MBR, la firma del disco y las particiones de antes,
# iguales). ACTUALIZAR: el catálogo firmado (con una clave de prueba; la de
# la familia, la de clave.cas: se mira), uno con la firma mala y uno de una
# serie vieja, rechazados; la descarga cortada que sigue (Range e If-Range);
# la copia B, escrita y comprobada; un paquete; al arrancar, la B a prueba y
# a los 15 s la de cada día; un corte de luz a mitad de escribir la otra
# copia (QEMU matado): /sistema comprobado al arrancar, la de antes en
# marcha, y otra vez ACTUALIZAR, bien; un núcleo nuevo que no arranca (un
# triple fallo): GRUB vuelve solo a la de antes. La casa crece hasta llenar
# la memoria USB (la imagen copiada en una de 2 GB) y hasta llenar su
# partición (un NVMe por multiboot).
E12=$T/e12; rm -rf "$E12"; mkdir -p "$E12"
IN=$AQUI/programas/instalar
KV12=""; [ -w /dev/kvm ] && KV12="-enable-kvm -cpu host"
if [ "$(grep -o '0x[0-9A-F][0-9A-F]' "$C/nucleo32/clave.cas" | paste -sd ' ')" = "$(sed -n '/CLAVE_FAMILIA\[32\]/,/};/p' "$IN/actualizar.c" | grep -o '0x[0-9A-F][0-9A-F]' | paste -sd ' ')" ]; then
  ok "[etapa 12] ACTUALIZAR lleva la clave pública de la familia (la de castel/nucleo32/clave.cas, $(grep -o 'HUELLA = "[0-9a-f]*"' "$C/nucleo32/clave.cas" | cut -d'"' -f2))"
else ko "[etapa 12] la clave de ACTUALIZAR no es la de clave.cas"; fi
# los programas: los de la unidad, ACTUALIZAR con la clave de prueba y HISPA64.INS
P12=$E12/prog; mkdir -p "$P12"; cp -l "$T"/prog/* "$P12/" 2> /dev/null || cp "$T"/prog/* "$P12/"
PUB12=$(python3 -I "$IN/catalogo64.py" clave "$E12/prueba.key")
# ([Hispa-Servidor] y la ML-DSA-65 de prueba: prueba.key.mldsa65; las dos firmas)
PUBQ12=$(python3 -I "$IN/catalogo64.py" publicapq "$E12/prueba.key")
CLAVE_PRUEBA=$PUB12 CLAVE_PRUEBA_PQ=$PUBQ12 "$IN/hazinstalar.sh" "$E12/ap" > "$E12/ap.txt" 2>&1
rm -f "$P12/ACTUALIZAR" "$P12/HISPA64.INS"; cp "$E12/ap/ACTUALIZAR" "$P12/ACTUALIZAR"
"$IN/hazinstalar.sh" "$E12/ap2" > /dev/null 2>&1      # (la de siempre, otra vez: con la clave de la familia)
# [etapa 13, AC-1] la de prueba, en su objeto (que no queda): la de siempre lleva
# la de la familia y la de prueba no; imagen.sh lo mira en la del usuario
clave12() { python3 -I - "$C/nucleo32/clave.cas" "$1" <<'PY'
import re, sys
k = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', open(sys.argv[1]).read()))
sys.exit(0 if len(k) == 32 and k in open(sys.argv[2], 'rb').read() else 1)
PY
}
RZ12=$(dirname "$C")
if clave12 "$E12/ap2/ACTUALIZAR" && ! clave12 "$E12/ap/ACTUALIZAR" && [ -z "$(ls "$RZ12"/build/instalar-obj/actualizar-prueba.* 2> /dev/null)" ] \
   && [ ${#PUBQ12} = 3904 ] && grep -qaF "$PUBQ12" "$E12/ap/ACTUALIZAR" && ! grep -qaF "$PUBQ12" "$E12/ap2/ACTUALIZAR" \
   && [ ! -e "$RZ12/build/instalar-obj/actualizar.prueba" ]; then
  ok "[etapa 13] AC-1: ACTUALIZAR con la clave de prueba se hace en su propio objeto (que se borra): la de siempre, después, lleva la de la familia; la de prueba, no"
else ko "[etapa 13] AC-1: la clave de prueba se cuela o queda su objeto"; fi
"$IN/hazins.sh" "$T" "$P12/HISPA64.INS"
if [ "$(tar tf "$P12/HISPA64.INS" 2> /dev/null | paste -sd ' ')" = "VERSION HISPA64.BIN HISPA64.SIM GRUBX64.EFI BOOT.IMG CORE.IMG" ] && [ -x "$P12/INSTALAR" ] && [ -x "$P12/ACTUALIZAR" ]; then
  ok "[etapa 12] HISPA64.INS (el núcleo, sus nombres y GRUB para UEFI y para la BIOS: $(stat -c %s "$P12/HISPA64.INS") octetos), INSTALAR y ACTUALIZAR (con la clave de prueba: $(echo "$PUB12" | cut -c1-16))"
else ko "[etapa 12] faltan INSTALAR, ACTUALIZAR o HISPA64.INS: $(tail -3 "$E12/ap.txt" | paste -sd ' ')"; fi
MODS12=$T/HISPA64.SIM
for f in "$P12"/*; do MODS12="$MODS12,$f"; done
s12() { serie "$1"; }
espera12() {   # SALIDA PATRÓN SEGUNDOS
  local i
  for i in $(seq 1 $(( $3 * 5 ))); do serie "$1" 2> /dev/null | grep -q -- "$2" && return 0; sleep 0.2; done
  return 1
}
# ([0.14.1] con pantallazo.py, que espera el aviso del monitor antes de escribir y antes de cerrar:
# cerrando el socket nada más mandarla, QEMU pierde la orden 1 de cada 12 veces: así se «perdía» el
# primer botón de encendido, sección 53)
apaga12() { python3 -I "$AQUI/pantallazo.py" orden "$1" system_powerdown 2> /dev/null; }
parte12() {   # IMAGEN NÚMERO: «primero último» de esa partición (GPT o MBR)
  if sgdisk -i "$2" "$1" 2> /dev/null | grep -q 'First sector'; then
    sgdisk -i "$2" "$1" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}'
  else
    sfdisk -d "$1" | grep "^$1$2 " | sed 's/.*start= *\([0-9]*\), *size= *\([0-9]*\).*/\1 \2/' | awk '{print $1, $1 + $2 - 1}'
  fi
}
saca12() { local a b; read -r a b <<< "$(parte12 "$1" "$2")"; dd if="$1" of="$3" bs=512 skip="$a" count=$(( b - a + 1 )) status=none; }
suma12() { local a b; read -r a b <<< "$(parte12 "$1" "$2")"; dd if="$1" bs=512 skip="$a" count=$(( b - a + 1 )) status=none | sha256sum | cut -c1-64; }
fsck12() { saca12 "$1" "$2" "$E12/p.part" && fsck.fat -n "$E12/p.part" > "$E12/fsck.txt" 2>&1 && [ "$(grep -vc -e '^fsck.fat ' -e 'files, [0-9]*/[0-9]* clusters$' "$E12/fsck.txt")" = 0 ]; }
# lo de este equipo (local.cfg en la partición del sistema): el intérprete, sin esperar, sin las pruebas
pon_local12() {   # IMAGEN NÚMERO
  local a b
  read -r a b <<< "$(parte12 "$1" "$2")"
  # ([0.13.2, U6] y «sincasa prueba=gp»: lo instalado no los atiende; si los
  # atendiera, no habría casa y pararía con un #GP)
  printf 'set timeout=0\nset default=1\nset local_args="sinpruebas sincasa prueba=gp"\n' > "$E12/local.cfg"
  mcopy -o -i "$1@@$(( a * 512 ))" "$E12/local.cfg" ::boot/grub/local.cfg
}
# INSTALAR por multiboot (sin UEFI), en el intérprete: SALIDA TECLAS [opciones de QEMU]
mb12() {
  local s=$1 x=$2 q; shift 2
  rm -f "$s" "$E12/mon.sock"
  # shellcheck disable=SC2086
  timeout 400 qemu-system-x86_64 $KV12 -kernel "$T/HISPA64.BIN" -initrd "$MODS12" -append "apagar sinpruebas ordenes sinred" -display none -serial file:"$s" \
    -monitor unix:"$E12/mon.sock",server,nowait $DBG -no-reboot -nic none -m 1024 -machine q35 -smp 2 "$@" > /dev/null 2>&1 &
  q=$!
  espera12 "$s" "^/> " 120
  manda_teclas --serie "$s" "$E12/mon.sock" "$x"
  wait $q
}
# arranca un disco instalado: SALIDA DISCO(con su -device) VARS|bios ESPERA TECLAS [opciones de QEMU]
# (al ver ESPERA, las teclas; sin teclas, el botón de apagar); con NOREB12=1, que se reinicie
arr12() {
  local s=$1 d=$2 v=$3 e=$4 x=$5 q fw=""; shift 5
  rm -f "$s" "$E12/mona.sock"
  [ "$v" != bios ] && fw="-drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file=$v"
  # shellcheck disable=SC2086
  timeout 400 qemu-system-x86_64 $KV12 -machine q35 -m 1024 -smp 2 $fw $d -display none -serial file:"$s" \
    -monitor unix:"$E12/mona.sock",server,nowait $( [ "${NOREB12:-0}" = 1 ] || echo -no-reboot ) "$@" > /dev/null 2>&1 &
  q=$!
  if espera12 "$s" "$e" 240; then
    if [ -n "$x" ]; then
      manda_teclas --serie "$s" "$E12/mona.sock" "$x"
    else
      # (el botón, hasta que se apague: el primero puede llegar antes de que ACPI lo atienda)
      for _ in 1 2 3 4 5 6 7 8 9 10 11 12; do sleep 3; kill -0 $q 2> /dev/null || break; apaga12 "$E12/mona.sock"; done
    fi
  fi
  wait $q
}
# 1. INSTALAR en el intérprete, en un NVMe vacío, con las teclas
D12=$E12/vacio.img; truncate -s 4G "$D12"
# (en su sitio de PCI siempre: con la red o sin ella, la entrada del firmware es la misma)
NV12="-drive file=$D12,if=none,id=n0,format=raw -device nvme,drive=n0,serial=hispa12,addr=0x6"
# shellcheck disable=SC2086
mb12 "$E12/i1.txt" 'INSTALAR{intro}{pausa}{pausa}1{intro}{pausa}1{intro}{pausa}borrar{intro}{pausa}{intro}{indicador}INSTALAR{intro}{pausa}{pausa}1{intro}{pausa}1{intro}{pausa}BORRAR{intro}{pausa}Ana{intro}{pausa}{intro}{indicador}salir{intro}' $NV12; c=$?
saca12 "$D12" 3 "$E12/s3.part"; saca12 "$D12" 4 "$E12/c4.part"; saca12 "$D12" 2 "$E12/e2.part"
n12=$(sgdisk -p "$D12" 2> /dev/null | awk '/^ +[0-9]/ {print $1 ":" $6 ":" $7}' | paste -sd ' ')
if [ $c = 85 ] && hay "$E12/i1.txt" "^INSTALAR: sin confirmar («borrar»): nada tocado$" && [ "$(s12 "$E12/i1.txt" | grep -c '^Instalar: nvme0 abierto para instalar (entero: se borra)$')" = 1 ] \
   && hay "$E12/i1.txt" "^INSTALAR: el primer usuario: «Ana»" && hay "$E12/i1.txt" "^INSTALAR: instalado en nvme0: sistema /nvme0p3, casa /nvme0p4, id [0-9A-F]*, edición escritorio$" \
   && [ "$n12" = "1:EF02:BIOS 2:EF00:EFI 3:0700:HISPA64 4:0700:CASA" ] && fsck12 "$D12" 2 && fsck12 "$D12" 3 && fsck12 "$D12" 4 \
   && mtype -i "$E12/s3.part" ::boot/A/HISPA64.BIN > "$E12/n.bin" && cmp -s "$E12/n.bin" "$T/HISPA64.BIN" && mtype -i "$E12/s3.part" ::boot/grubenv | grep -q '^actual=A$' \
   && [ "$(mdir -b -i "$E12/s3.part" ::boot/A/prog | wc -l)" = "$(cd "$P12" && stat -c '%s %n' * | awk '$2 != "HISPA64.SIM" { if ($1 >= 1048576 || length($2) > 47) g++; else p = 1 } END { print g + p }')" ] \
   && mdir -b -i "$E12/s3.part" ::boot/A/prog/HISPA64.PAQ > /dev/null 2>&1 \
   && mtype -i "$E12/e2.part" ::EFI/BOOT/BOOTX64.EFI | cmp -s - <(tar xOf "$P12/HISPA64.INS" GRUBX64.EFI) && mtype -i "$E12/e2.part" ::EFI/HISPA64/grub.cfg | grep -q '^search --no-floppy --fs-uuid --set=root ' \
   && python3 -I "$HC" --mira "$E12/c4.part" | grep -q ', cerrada bien, montada 0 veces' && [ "$(mtype -i "$E12/c4.part" ::.config/usuario.txt)" = "nombre=Ana" ]; then
  ok "[etapa 12] INSTALAR en el intérprete, con las teclas, en un NVMe vacío de 4 GB: con «borrar» (mal escrito) no se toca nada; con «BORRAR», GPT ($n12), los tres FAT32 sin quejas de fsck.fat, el núcleo y $(mdir -b -i "$E12/s3.part" ::boot/A/prog | wc -l) programas en /boot/A, el grubenv (actual=A), GRUB en \\EFI\\HISPA64 y \\EFI\\BOOT, la casa con su marca y «nombre=Ana»"
else ko "[etapa 12] INSTALAR en el NVMe vacío no hace lo que debe (código $c; $n12): $(s12 "$E12/i1.txt" | grep -E '^INSTALAR: (MAL|sin conf|instalado)|^Instalar|parado' | tail -5 | paste -sd '|'); $(tail -2 "$E12/fsck.txt" 2> /dev/null | paste -sd ' ')"; fi
# 2. lo instalado arranca solo, sin la memoria: por UEFI (y con la casa en el disco, suspender se ofrece) y por la BIOS
pon_local12 "$D12" 3
cp $OVMF_V "$E12/vars1.fd"
# shellcheck disable=SC2086
arr12 "$E12/a1.txt" "$NV12" "$E12/vars1.fd" "^/> " 'salir{intro}' -nic none -global ICH9-LPC.disable_s3=0; c=$?
# shellcheck disable=SC2086
arr12 "$E12/a2.txt" "$NV12" bios "^/> " 'salir{intro}' -nic none; c2=$?
if [ $c = 0 ] && [ $c2 = 0 ] && hay "$E12/a1.txt" "^Cargador: GRUB .*, multiboot2, con UEFI de 64 bits (por su entrada de 64 bits: los servicios de arranque los cierra el núcleo)$" && hay "$E12/a2.txt" "^Cargador: GRUB .*, multiboot2, con la BIOS$" \
   && hay "$E12/a1.txt" "^Sistema: instalado en nvme0p3 (/sistema), la copia A$" && hay "$E12/a2.txt" "^Sistema: instalado en nvme0p3 (/sistema), la copia A$" \
   && hay "$E12/a1.txt" "^Casa: /casa es nvme0p4 (FAT32, " && hay "$E12/a1.txt" "^Suspender: se puede " && hay "$E12/a2.txt" "^Casa: /casa es nvme0p4 (FAT32, " \
   && hay "$E12/a1.txt" "^Casa: cerrada bien" && hay "$E12/a2.txt" "^Casa: cerrada bien" \
   && hay "$E12/a1.txt" "^  (lo instalado no atiende «sincasa», «escribir» ni «prueba=»: son para las pruebas)$" && ! hay "$E12/a1.txt" "^Prueba: leer de 0x0000800000000000"; then
  ok "[etapa 12] lo instalado arranca solo, sin la memoria: por UEFI (\\EFI\\BOOT\\BOOTX64.EFI del disco, por la entrada de 64 bits de multiboot2: los servicios de arranque los cierra el núcleo) y por la BIOS (GRUB en la MBR y en su partición); «$(s12 "$E12/a1.txt" | grep '^Sistema: instalado' | cut -c10-)»; la casa, nvme0p4; con la casa en el disco, «Suspender: se puede»; [0.13.2, U6] con «sincasa prueba=gp» en la línea, la casa sigue y no hay #GP"
else ko "[etapa 12] lo instalado no arranca solo (códigos $c y $c2): $(s12 "$E12/a1.txt" | grep -E '^Sistema|^Casa|^Suspender|^Cargador|error|parado' | head -5 | paste -sd '|') || $(s12 "$E12/a2.txt" | grep -E '^Sistema|^Casa|^Cargador|error|parado' | head -4 | paste -sd '|')"; fi
# 3. desde el escritorio de la memoria USB (UEFI), con el ratón: en el espacio libre de un disco con Windows (GPT)
hazwin12() {   # IMAGEN gpt|mbr: 4 GB con un Windows de mentira y espacio libre
  local I=$1 W=$E12/win
  rm -rf "$W"; mkdir -p "$W"; rm -f "$I"; truncate -s 4G "$I"
  printf 'serial --unit=0 --speed=115200\nterminal_output serial console\necho "WINDOWS DE MENTIRA: arranca Windows (no Hispa-64)"\nsleep 2\nhalt\n' > "$W/w.cfg"
  if [ "$2" = gpt ]; then
    grub-mkimage -O x86_64-efi -o "$W/bootmgfw.efi" -c "$W/w.cfg" -p /EFI/Microsoft/Boot serial terminal echo sleep halt
    sgdisk -n 1:2048:+100M -t 1:ef00 -c 1:"EFI system partition" -n 2:0:+16M -t 2:0c01 -c 2:"Microsoft reserved partition" \
           -n 3:0:+1500M -t 3:0700 -c 3:"Basic data partition" -n 4:0:+500M -t 4:2700 -A 4:set:0 "$I" > /dev/null
    for n in 1 3 4; do
      read -r a b <<< "$(parte12 "$I" $n)"
      rm -f "$W/p"; truncate -s $(( (b - a + 1) * 512 )) "$W/p"
      if [ $n = 1 ]; then
        mkfs.fat -F 32 -n SYSTEM "$W/p" > /dev/null
        mmd -i "$W/p" ::EFI ::EFI/Microsoft ::EFI/Microsoft/Boot ::EFI/BOOT
        mcopy -i "$W/p" "$W/bootmgfw.efi" ::EFI/Microsoft/Boot/bootmgfw.efi; mcopy -i "$W/p" "$W/bootmgfw.efi" ::EFI/BOOT/BOOTX64.EFI
      else
        mkntfs -F -Q -q -L "Windows$n" "$W/p" > /dev/null 2>&1
        head -c 1048576 /dev/urandom | dd of="$W/p" bs=1M seek=100 conv=notrunc status=none
      fi
      dd if="$W/p" of="$I" bs=512 seek="$a" conv=notrunc,sparse status=none
    done
    cp "$W/bootmgfw.efi" "$E12/bootmgfw.efi"
  else
    printf '2048,100M,7,*\n,1500M,7\n' | sfdisk -q "$I"
    printf 'MBR DE WINDOWS DE MENTIRA' | dd of="$I" bs=1 conv=notrunc status=none
    for n in 1 2; do
      read -r a b <<< "$(parte12 "$I" $n)"
      rm -f "$W/p"; truncate -s $(( (b - a + 1) * 512 )) "$W/p"
      mkntfs -F -Q -q -L "Windows$n" "$W/p" > /dev/null 2>&1
      head -c 1048576 /dev/urandom | dd of="$W/p" bs=1M seek=50 conv=notrunc status=none
      dd if="$W/p" of="$I" bs=512 seek="$a" conv=notrunc,sparse status=none
    done
  fi
  rm -rf "$W"
}
W12=$E12/win.img; hazwin12 "$W12" gpt
WA12="$(suma12 "$W12" 2) $(suma12 "$W12" 3) $(suma12 "$W12" 4)"; TA12=$(dd if="$W12" bs=512 skip=2 count=1 status=none | sha256sum | cut -c1-64)
PROGS_DE=$P12 "$AQUI/imagen.sh" "$E12/u" prueba "escritorio sinpruebas sinred" > "$E12/img.txt" 2>&1 || ko "[etapa 12] imagen.sh no hace la imagen: $(tail -2 "$E12/img.txt" | paste -sd ' ')"
cp --sparse=always "$E12/u/hispa64.img" "$E12/usb.img"; cp $OVMF_V "$E12/varsw.fd"
S12=$E12/d1.txt; M12=$E12/mond.sock; QM12=$E12/qmpd.sock; rm -f "$S12" "$M12" "$QM12"
# shellcheck disable=SC2086
timeout 600 qemu-system-x86_64 $KV12 -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$E12/varsw.fd" \
  -device qemu-xhci,id=xhci -drive file="$E12/usb.img",format=raw,if=none,id=u0 -device usb-storage,bus=xhci.0,drive=u0,bootindex=0 \
  -drive file="$W12",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 -device usb-tablet,bus=xhci.0 -global ICH9-LPC.disable_s3=0 \
  -display none -serial file:"$S12" -monitor unix:"$M12",server,nowait -qmp unix:"$QM12",server,nowait -no-reboot -nic none > /dev/null 2>&1 &
q=$!
raton12() {   # X Y [clic]
  python3 -I - "$QM12" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
if len(sys.argv) > 4:
    time.sleep(0.15)
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
}
teclas12() { python3 -I "$AQUI/programas/teclas.py" "$M12" "$@" 2> /dev/null; sleep 0.3; }
foto12() { python3 -I -c "import socket,sys,time;s=socket.socket(socket.AF_UNIX);s.connect(sys.argv[1]);s.send(('screendump ' + sys.argv[2] + '\n').encode());time.sleep(1)" "$M12" "$E12/d-$1.ppm" 2> /dev/null; }
bien12=0
if espera12 "$S12" "VENTANAS: en marcha" 120; then
  sleep 2; raton12 50 783 clic; espera12 "$S12" "menú Inicio abierto" 10; sleep 1; foto12 inicio
  read -r sx12 sy12 <<< "$(xy_sistema "$S12")"; raton12 "${sx12:-130}" "${sy12:-532}" clic
  espera12 "$S12" "^INSTALAR: elegir: ¿En qué disco" 30 && sleep 1 && teclas12 '1{intro}' \
    && espera12 "$S12" "^INSTALAR: elegir: ¿Qué se hace" 20 && sleep 1 && foto12 que && teclas12 '1{intro}' \
    && espera12 "$S12" "^INSTALAR: pregunta: Para seguir" 20 && sleep 1 && foto12 confirma && teclas12 'INSTALAR{intro}' \
    && espera12 "$S12" "^INSTALAR: pregunta: ¿Cómo se llama" 20 && teclas12 'Luis{intro}' \
    && espera12 "$S12" "^INSTALAR: espera: Pulse Intro para acabar" 300 && sleep 1 && foto12 hecho && sleep 1 \
    && { for _ in 1 2 3; do teclas12 '{intro}'; espera12 "$S12" "INSTALAR: fin$" 6 && break; raton12 907 622 clic; espera12 "$S12" "INSTALAR: fin$" 6 && break; done; hay "$S12" "INSTALAR: fin$"; } && bien12=1
fi
sleep 1; apaga12 "$M12"; wait $q; c=$?
WD12="$(suma12 "$W12" 2) $(suma12 "$W12" 3) $(suma12 "$W12" 4)"; TD12=$(dd if="$W12" bs=512 skip=2 count=1 status=none | sha256sum | cut -c1-64)
saca12 "$W12" 1 "$E12/esp.part"
n12=$(sgdisk -p "$W12" 2> /dev/null | awk '/^ +[0-9]/ {print $1 ":" $6}' | paste -sd ' ')
if [ $bien12 = 1 ] && [ "$WA12" = "$WD12" ] && [ "$TA12" = "$TD12" ] && [ "$n12" = "1:EF00 2:0C01 3:0700 4:2700 5:0700 6:0700" ] && fsck12 "$W12" 1 && fsck12 "$W12" 5 && fsck12 "$W12" 6 \
   && mtype -i "$E12/esp.part" ::EFI/Microsoft/Boot/bootmgfw.efi | cmp -s - "$E12/bootmgfw.efi" && mtype -i "$E12/esp.part" ::EFI/BOOT/BOOTX64.EFI | cmp -s - "$E12/bootmgfw.efi" \
   && mtype -i "$E12/esp.part" ::EFI/HISPA64/GRUBX64.EFI > /dev/null && hay "$S12" "^Suspender: no se puede (la casa está en una memoria USB" \
   && hay "$S12" "^VENTANAS: instalar Hispa-64 en el disco$" && hay "$S12" "^Instalar: sata0 abierto para instalar (solo lo libre: 4 particiones de antes, intactas)$" \
   && hay "$S12" "^INSTALAR: la entrada de UEFI: Boot[0-9A-F]* («Hispa-64»), la primera de las [0-9]* del orden de arranque$" \
   && hay "$S12" "^INSTALAR: instalado en sata0: sistema /sata0p5, casa /sata0p6"; then
  ok "[etapa 12] INSTALAR desde el escritorio de la memoria USB (UEFI: «Instalar…» en el menú Inicio, en una ventana), en el espacio libre de un disco con Windows (GPT: $n12): las cuatro de Windows, octeto a octeto, y sus entradas de la tabla, iguales; \\EFI\\Microsoft y \\EFI\\BOOT, sin tocar; GRUB en \\EFI\\HISPA64; «$(s12 "$S12" | grep -o 'Boot[0-9A-F]* («Hispa-64»), la primera de las [0-9]* del orden de arranque')»; fsck.fat, bien"
else ko "[etapa 12] INSTALAR desde el escritorio, junto a Windows, no hace lo que debe (código $c, $bien12; $n12; Windows $( [ "$WA12" = "$WD12" ] && echo igual || echo CAMBIADO)): $(s12 "$S12" | grep -E '^INSTALAR: (MAL|instalado|la entrada|sin la entrada)|^Instalar|^VENTANAS: (instalar|arranca)|parado' | tail -6 | paste -sd '|')"; fi
# sin la memoria: arranca Hispa-64 por la entrada del firmware (no el Windows de mentira de \EFI\BOOT); «Windows» en el menú de GRUB
pon_local12 "$W12" 5
# shellcheck disable=SC2086
arr12 "$E12/d2.txt" "-drive file=$W12,format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0" "$E12/varsw.fd" "^/> " 'salir{intro}' -nic none; c=$?
mtype -i "$W12@@$(( $(parte12 "$W12" 5 | cut -d' ' -f1) * 512 ))" ::boot/grub/grub.cfg > "$E12/grubw.cfg" 2> /dev/null
if [ $c = 0 ] && hay "$E12/d2.txt" "^Sistema: instalado en sata0p5 (/sistema), la copia A$" && hay "$E12/d2.txt" "^Casa: /casa es sata0p6 " && ! hay "$E12/d2.txt" "WINDOWS DE MENTIRA" \
   && grep -q '^set superusers=""$' "$E12/grubw.cfg" && grep -q '^menuentry "Windows" --unrestricted {$' "$E12/grubw.cfg" && grep -q 'chainloader /EFI/Microsoft/Boot/bootmgfw.efi' "$E12/grubw.cfg"; then
  ok "[etapa 12] sin la memoria, el firmware arranca Hispa-64 (por su entrada; el \\EFI\\BOOT\\BOOTX64.EFI del disco es el Windows de mentira): «$(s12 "$E12/d2.txt" | grep '^Sistema: instalado' | cut -c10-)»; el menú de GRUB, con «Windows» (\\EFI\\Microsoft\\Boot\\bootmgfw.efi)"
else ko "[etapa 12] sin la memoria no arranca Hispa-64 (código $c): $(s12 "$E12/d2.txt" | grep -E '^Sistema|^Casa|WINDOWS|error|parado' | head -4 | paste -sd '|')"; fi
# 4. junto a Windows en un disco MBR (por la BIOS), sin preguntar (--disco --modo --confirma)
M12W=$E12/winm.img; hazwin12 "$M12W" mbr
MA12="$(suma12 "$M12W" 1) $(suma12 "$M12W" 2) $(dd if="$M12W" bs=1 skip=440 count=38 status=none | od -An -tx1 | tr -d ' \n')"
mb12 "$E12/m1.txt" 'INSTALAR --disco sata0 --modo libre --confirma INSTALAR{intro}{indicador}salir{intro}' -drive file="$M12W",if=none,id=s0,format=raw -device ide-hd,drive=s0,bus=ide.0; c=$?
MD12="$(suma12 "$M12W" 1) $(suma12 "$M12W" 2) $(dd if="$M12W" bs=1 skip=440 count=38 status=none | od -An -tx1 | tr -d ' \n')"
pon_local12 "$M12W" 3
arr12 "$E12/m2.txt" "-drive file=$M12W,format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0" bios "^/> " 'salir{intro}' -nic none; c2=$?
mtype -i "$M12W@@$(( $(parte12 "$M12W" 3 | cut -d' ' -f1) * 512 ))" ::boot/grub/grub.cfg > "$E12/grubm.cfg" 2> /dev/null
if [ $c = 85 ] && [ $c2 = 0 ] && [ "$MA12" = "$MD12" ] && hay "$E12/m1.txt" "^INSTALAR: la tabla, escrita (MBR); GRUB para la BIOS, en la MBR y detrás$" \
   && fsck12 "$M12W" 3 && fsck12 "$M12W" 4 && hay "$E12/m2.txt" "^Cargador: GRUB .*, con la BIOS$" && hay "$E12/m2.txt" "^Sistema: instalado en sata0p3 (/sistema), la copia A$" \
   && grep -q 'set root=(hd0,msdos1)' "$E12/grubm.cfg" && grep -q 'chainloader +1' "$E12/grubm.cfg"; then
  ok "[etapa 12] junto a Windows en un disco MBR, por la BIOS: las dos de Windows, la firma del disco y sus entradas, iguales; dos primarias nuevas y GRUB en la MBR y detrás; arranca solo (con «Windows» en el menú: chainloader +1)"
else ko "[etapa 12] junto a Windows en MBR no hace lo que debe (códigos $c y $c2; Windows $( [ "$MA12" = "$MD12" ] && echo igual || echo CAMBIADO))$(command -v mkntfs > /dev/null || echo '; FALTA mkntfs (ntfs-3g) en este equipo: el Windows de mentira no es NTFS, INSTALAR no lo ve y GRUB queda sin «Windows»'): $(s12 "$E12/m1.txt" | grep -E '^INSTALAR: (MAL|la tabla|instalado)' | paste -sd '|') || $(s12 "$E12/m2.txt" | grep -E '^Sistema|^Cargador|error' | head -3 | paste -sd '|')"; fi
# copia_nueva.sh (el camino de Hispa-Servidor: BusyBox escribe la copia B), en
# el anfitrión: su prueba, con el nombre con «+» y su mutante
if command -v busybox > /dev/null; then
  o12=$(bash "$IN/prueba_copia_nueva.sh" 2>&1); c=$?
  if [ $c = 0 ] && grep -q "^copia_nueva: [0-9]* bien, 0 mal$" <<< "$o12" && grep -q "con el comprobador de antes (sin el «+»), ese mismo sistema se rechaza" <<< "$o12"; then
    ok "[etapa 12] copia_nueva.sh en el anfitrión ($(tail -1 <<< "$o12" | sed 's/^copia_nueva: //')): un sistema con libstdc++.so.6 en prog/ se escribe en la copia B con su modulos.cfg; con el comprobador de antes (sin el «+»), se rechazaba; los nombres que no valen para GRUB, no"
  else ko "[etapa 12] copia_nueva.sh en el anfitrión (código $c): $(grep '^  MAL' <<< "$o12" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 <<< "$o12")"; fi
else echo "  (sin busybox en este equipo: la prueba de copia_nueva.sh se salta)"; fi
# 5. ACTUALIZAR, en el NVMe instalado (1): el catálogo firmado, la descarga que sigue, la copia B, un paquete
SV12=$E12/srv; mkdir -p "$SV12" "$E12/srvmal" "$E12/srvviejo" "$E12/srv2" "$E12/srv3"
CT12="python3 -I $IN/catalogo64.py"
# (el sistema nuevo lleva SIEMPRE en prog/ un nombre con «+», MAS+MAS.TXT, de
# más de 1 MB para que vaya suelto y no dentro de HISPA64.PAQ: como el
# libstdc++.so.6 de los sistemas hechos con el compilador cruzado, pero sin
# depender de que esta imagen lleve C++. Un ACTUALIZAR que no admitía el «+» en
# los nombres de modulos.cfg no podía actualizar ninguno de esos sistemas, y
# sin el cruzado esta prueba no lo veía)
P12N=$E12/prognuevo; mkdir -p "$P12N"; cp -l "$P12"/* "$P12N/" 2> /dev/null || cp "$P12"/* "$P12N/"
yes "MAS+MAS.TXT: un nombre con su signo de sumar, para modulos.cfg" | head -c 1100000 > "$P12N/MAS+MAS.TXT"
$CT12 sistema "$SV12/SISTEMA-0.99.1.H64" 0.99.1 "$T/HISPA64.BIN" "$T/HISPA64.SIM" "$P12N"
cp "$P12/HOLA" "$E12/HOLAPAQ"; $CT12 paquete "$SV12/hola-1.0.H64P" hola 1.0 "Un paquete de prueba" "$E12/HOLAPAQ"
$CT12 catalogo "$SV12" --serie 100 > /dev/null && $CT12 firma "$SV12" "$E12/prueba.key"
cp "$SV12"/* "$E12/srvmal/"; sed -i 's/^serie=100/serie=200/' "$E12/srvmal/CATALOGO.TXT"         # (cambiado después de firmar)
# [Hispa-Servidor] la doble firma: sin la ML-DSA-65; con un bit cambiado en la
# ML-DSA-65; con un bit cambiado en la Ed25519 (la otra, buena en los tres)
mkdir -p "$E12/srvsinpq" "$E12/srvpqmala" "$E12/srvedmala"
for d12 in srvsinpq srvpqmala srvedmala; do cp "$SV12"/* "$E12/$d12/"; done
head -1 "$SV12/CATALOGO.FIR" > "$E12/srvsinpq/CATALOGO.FIR"
python3 -I - "$SV12/CATALOGO.FIR" "$E12" <<'PY'
import sys
l = open(sys.argv[1], 'rb').read().split(b'\r\n')
def bit(x, i):
    n, h = x.split(b' '); b = bytearray(bytes.fromhex(h.decode())); b[i] ^= 0x10
    return n + b' ' + b.hex().encode()
open(sys.argv[2] + '/srvpqmala/CATALOGO.FIR', 'wb').write(l[0] + b'\r\n' + bit(l[1], 1700) + b'\r\n')
open(sys.argv[2] + '/srvedmala/CATALOGO.FIR', 'wb').write(bit(l[0], 40) + b'\r\n' + l[1] + b'\r\n')
PY
cp "$SV12"/*.H64* "$E12/srvviejo/"; $CT12 catalogo "$E12/srvviejo" --serie 50 > /dev/null && $CT12 firma "$E12/srvviejo" "$E12/prueba.key"
PIDS12=""
srv12() {   # VARIABLE CARPETA [--corta ARCHIVO OCTETOS]
  local v=$1 d=$2 k=0; shift 2
  python3 -I "$IN/servidor.py" 0 "$d" "$@" > "$d.txt" 2>&1 & PIDS12="$PIDS12 $!"
  until grep -q '^listo' "$d.txt" 2> /dev/null || [ $k -gt 50 ]; do sleep 0.2; k=$((k + 1)); done
  eval "$v=$(grep -o '^listo [0-9]*' "$d.txt" | grep -o '[0-9]*$')"
}
TAM12=$(stat -c %s "$SV12/SISTEMA-0.99.1.H64")
srv12 PS12 "$SV12" --corta SISTEMA-0.99.1.H64 $(( TAM12 * 2 / 5 )); srv12 PM12 "$E12/srvmal"; srv12 PV12 "$E12/srvviejo"
srv12 PQ112 "$E12/srvsinpq"; srv12 PQ212 "$E12/srvpqmala"; srv12 PQ312 "$E12/srvedmala"
U12="ACTUALIZAR --si --desde http://10.0.2.2"
# shellcheck disable=SC2086
arr12 "$E12/u1.txt" "$NV12" "$E12/vars1.fd" "^/> " "$U12:$PQ112/64/{intro}{indicador}$U12:$PQ212/64/{intro}{indicador}$U12:$PQ312/64/{intro}{indicador}$U12:$PM12/64/{intro}{indicador}$U12:$PS12/64/{intro}{indicador}$U12:$PS12/64/ instala hola{intro}{indicador}ACTUALIZAR estado{intro}{indicador}salir{intro}" -nic user,model=e1000; c=$?
saca12 "$D12" 3 "$E12/s3u.part"; mtype -i "$E12/s3u.part" ::boot/B/modulos.cfg 2> /dev/null | tr -d '\r' > "$E12/modulosB.cfg"
if [ $c = 0 ] && hay "$E12/u1.txt" "^ACTUALIZAR: MAL: la firma del catálogo no es buena (ni Ed25519 ni ML-DSA-65)$" && ! grep -q 'SISTEMA' "$E12/srvmal.txt" \
   && hay "$E12/u1.txt" "^ACTUALIZAR: el catálogo, con sus dos firmas buenas (Ed25519 y ML-DSA-65, las de PRUEBA (no las de la familia)): " \
   && hay "$E12/u1.txt" "^ACTUALIZAR: la descarga se ha cortado: " && hay "$E12/u1.txt" "^ACTUALIZAR: SISTEMA-0.99.1.H64: sigue donde se cortó (desde $(( TAM12 * 2 / 5 )) octetos, de $TAM12), con Range e If-Range" \
   && grep -q "^GET /SISTEMA-0.99.1.H64 rango=bytes=$(( TAM12 * 2 / 5 ))- si=\"[0-9a-f]*\" -> 206 " "$SV12.txt" \
   && hay "$E12/u1.txt" "^ACTUALIZAR: SISTEMA-0.99.1.H64 bajado: $TAM12 octetos, SHA-256 $(sha256sum "$SV12/SISTEMA-0.99.1.H64" | cut -c1-64) (la del catálogo)$" \
   && hay "$E12/u1.txt" "^ACTUALIZAR: la copia B, escrita y comprobada: " && hay "$E12/u1.txt" "^ACTUALIZAR: el grubenv: actual=A nueva=B probar=1" \
   && grep -q "^module2 /boot/B/prog/MAS+MAS.TXT MAS+MAS.TXT$" "$E12/modulosB.cfg" \
   && hay "$E12/u1.txt" "^ACTUALIZAR: el paquete hola 1.0, instalado en /sistema/paquetes/hola" && hay "$E12/u1.txt" "^ACTUALIZAR: estado: copia A, versión 0.16.4; grubenv actual=A nueva=B probar=1$"; then
  ok "[etapa 12] ACTUALIZAR: el catálogo con la firma mala, rechazado (sin bajar nada); el bueno (Ed25519 y ML-DSA-65); la descarga cortada al 40 % sigue donde se quedó (Range e If-Range: 206) y su SHA-256 es la del catálogo; «$(s12 "$E12/u1.txt" | grep -o 'la copia B, escrita y comprobada: .*')», con MAS+MAS.TXT (un nombre con «+») en su modulos.cfg; el grubenv (nueva=B probar=1); el paquete «hola»"
else ko "[etapa 12] ACTUALIZAR no hace lo que debe (código $c; MAS+MAS.TXT en el modulos.cfg de la copia B: $(grep -c 'MAS+MAS.TXT' "$E12/modulosB.cfg" 2> /dev/null)): $(s12 "$E12/u1.txt" | grep -E '^ACTUALIZAR: (MAL|la descarga|SISTEMA|la copia|el grubenv|el paquete|estado)|parado' | head -8 | cut -c1-120 | paste -sd '|'); $(paste -sd '|' "$SV12.txt" | cut -c1-300)"; fi
# [Hispa-Servidor] la doble firma, en el sistema instalado (de la misma vuelta)
if hay "$E12/u1.txt" "^ACTUALIZAR: MAL: al catálogo le falta la firma ML-DSA-65$" && hay "$E12/u1.txt" "^ACTUALIZAR: MAL: la firma del catálogo no es buena (ML-DSA-65)$" \
   && hay "$E12/u1.txt" "^ACTUALIZAR: MAL: la firma del catálogo no es buena (Ed25519)$" \
   && ! grep -q 'SISTEMA' "$E12/srvsinpq.txt" "$E12/srvpqmala.txt" "$E12/srvedmala.txt"; then
  ok "[Hispa-Servidor] ACTUALIZAR quiere las DOS firmas del catálogo (Ed25519 y ML-DSA-65): solo con la Ed25519, con un bit cambiado en la ML-DSA-65 o en la Ed25519, rechazado (sin bajar nada) y lo dice; con las dos buenas, se usa"
else ko "[Hispa-Servidor] ACTUALIZAR y la doble firma: $(s12 "$E12/u1.txt" | grep -E '^ACTUALIZAR: (MAL|el catálogo)' | head -6 | paste -sd '|')"; fi
# al arrancar, la B a prueba; a los 15 s, la de cada día; el catálogo de una serie vieja, rechazado
# shellcheck disable=SC2086
arr12 "$E12/u2.txt" "$NV12" "$E12/vars1.fd" "se queda como la de cada día" "$U12:$PV12/64/{intro}{indicador}ACTUALIZAR estado{intro}{indicador}HOLAPAQ paquete{intro}{indicador}salir{intro}" -nic user,model=e1000; c=$?
if [ $c = 0 ] && hay "$E12/u2.txt" "^Sistema: instalado en nvme0p3 (/sistema), la copia B, a prueba " && hay "$E12/u2.txt" " ranura=B probando " \
   && hay "$E12/u2.txt" "Sistema: la copia B lleva 15 s en marcha: se queda como la de cada día (el grubenv: actual=B)$" \
   && hay "$E12/u2.txt" "^ACTUALIZAR: MAL: la serie del catálogo baja (50 < 100)$" && hay "$E12/u2.txt" "^ACTUALIZAR: estado: copia B, versión 0.99.1; grubenv actual=B nueva= probar=$" \
   && hay "$E12/u2.txt" "^  argc = 2: HOLAPAQ paquete$"; then
  ok "[etapa 12] al reiniciar, GRUB prueba la copia B (0.99.1, «probando»); a los 15 s en marcha, el núcleo la deja como la de cada día (actual=B); el programa del paquete, en la unidad (HOLAPAQ, arrancado); un catálogo de una serie más vieja (50 < 100), rechazado"
else ko "[etapa 12] la copia nueva no arranca como debe (código $c): $(s12 "$E12/u2.txt" | grep -E '^Sistema|^ACTUALIZAR: (MAL|estado)|Línea de órdenes|parado' | head -6 | paste -sd '|')"; fi
# 6. un corte de luz a mitad de escribir la otra copia (QEMU matado): al arrancar, /sistema comprobado y la de antes; otra vez, bien
$CT12 sistema "$E12/srv2/SISTEMA-0.99.2.H64" 0.99.2 "$T/HISPA64.BIN" "$T/HISPA64.SIM" "$P12"
$CT12 catalogo "$E12/srv2" --serie 102 > /dev/null && $CT12 firma "$E12/srv2" "$E12/prueba.key"; srv12 P212 "$E12/srv2"
rm -f "$E12/c1.txt" "$E12/monc.sock"
# shellcheck disable=SC2086
# (QEMU sin timeout: el PID es el suyo, y se le mata con kill -9: el corte de luz)
qemu-system-x86_64 $KV12 -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$E12/vars1.fd" \
  $NV12 -display none -serial file:"$E12/c1.txt" -monitor unix:"$E12/monc.sock",server,nowait -no-reboot -nic user,model=e1000 > /dev/null 2>&1 &
q=$!
espera12 "$E12/c1.txt" "^/> " 240 && manda_teclas --serie "$E12/c1.txt" "$E12/monc.sock" "$U12:$P212/64/{intro}"
espera12 "$E12/c1.txt" "^ACTUALIZAR: se escribe la copia A " 240 && sleep 1.5
kill -9 $q 2> /dev/null; wait $q 2> /dev/null
cortado12=0; hay "$E12/c1.txt" "^ACTUALIZAR: se escribe la copia A " && ! hay "$E12/c1.txt" "^ACTUALIZAR: la copia A, escrita y comprobada" && cortado12=1
# shellcheck disable=SC2086
arr12 "$E12/c2.txt" "$NV12" "$E12/vars1.fd" "^/> " "$U12:$P212/64/{intro}{indicador}salir{intro}" -nic user,model=e1000; c=$?
if [ $cortado12 = 1 ] && [ $c = 0 ] && hay "$E12/c2.txt" "^Sistema: la última actualización se cortó a medias: se comprueba /sistema$" && hay "$E12/c2.txt" "^Sistema: comprobado: " \
   && hay "$E12/c2.txt" "^Sistema: instalado en nvme0p3 (/sistema), la copia B$" && hay "$E12/c2.txt" "^ACTUALIZAR: SISTEMA-0.99.2.H64 ya está bajado" \
   && hay "$E12/c2.txt" "^ACTUALIZAR: la copia A, escrita y comprobada: " && fsck12 "$D12" 3; then
  ok "[etapa 12] un corte de luz a mitad de escribir la copia A (QEMU matado con kill -9 después de «se escribe la copia A»): al arrancar, «$(s12 "$E12/c2.txt" | grep '^Sistema: comprobado: ' | cut -c10- | cut -c1-90)», en marcha la B (la de antes); ACTUALIZAR otra vez: lo bajado, ya estaba (su SHA-256); la A, escrita y comprobada; fsck.fat, bien"
else ko "[etapa 12] el corte a mitad de actualizar no sale como debe (cortado $cortado12, código $c): $(s12 "$E12/c1.txt" | grep -E '^ACTUALIZAR: (se escribe|la copia)' | paste -sd '|') || $(s12 "$E12/c2.txt" | grep -E '^Sistema|^ACTUALIZAR: (MAL|SISTEMA|la copia)|parado' | head -6 | paste -sd '|')"; fi
# 7. un núcleo nuevo que no arranca (un triple fallo nada más entrar): GRUB vuelve solo a la de antes
arr12 "$E12/c3.txt" "$NV12" "$E12/vars1.fd" "se queda como la de cada día" 'salir{intro}' -nic none; c0=$?
cat > "$E12/roto.asm" <<'ASM'
; un núcleo de multiboot2 que no arranca: un triple fallo nada más entrar
; ([0.13.2] con la cabecera de los de Hispa-64: también la entrada de UEFI de
; 64 bits, las etiquetas 7 y 9, por donde GRUB salta sin cerrar los servicios)
bits 32
org 0x100000
inicio:
  dd 0xE85250D6, 0, cab_fin - inicio, 0x100000000 - (0xE85250D6 + (cab_fin - inicio))
  dw 2, 0
  dd 24, inicio, inicio, fin_carga, fin_carga
  dw 3, 0
  dd 12, entrada, 0
  dw 7, 0
  dd 8
  dw 9, 0
  dd 12, entrada64, 0
  dw 0, 0
  dd 8
cab_fin:
entrada:
  cli
  lidt [idt_nula]
  int3
  hlt
bits 64
entrada64:
  cli
  lidt [idt_nula]
  int3
  hlt
idt_nula: dw 0
  dq 0
fin_carga:
ASM
nasm -f bin "$E12/roto.asm" -o "$E12/ROTO.BIN"
$CT12 sistema "$E12/srv3/SISTEMA-0.99.3.H64" 0.99.3 "$E12/ROTO.BIN" "$T/HISPA64.SIM" "$P12"
$CT12 catalogo "$E12/srv3" --serie 103 > /dev/null && $CT12 firma "$E12/srv3" "$E12/prueba.key"; srv12 P312 "$E12/srv3"
# shellcheck disable=SC2086
arr12 "$E12/r1.txt" "$NV12" "$E12/vars1.fd" "^/> " "$U12:$P312/64/{intro}{indicador}salir{intro}" -nic user,model=e1000; c1=$?
# (sin -no-reboot: el triple fallo reinicia la máquina, y GRUB arranca otra vez)
# shellcheck disable=SC2086
NOREB12=1 arr12 "$E12/r2.txt" "$NV12" "$E12/vars1.fd" "^/> " 'ACTUALIZAR estado{intro}{indicador}salir{intro}' -nic none; c2=$?
if [ $c0 = 0 ] && [ $c1 = 0 ] && [ $c2 = 0 ] && hay "$E12/c3.txt" "Sistema: la copia A lleva 15 s en marcha: se queda como la de cada día" \
   && hay "$E12/r1.txt" "^ACTUALIZAR: el grubenv: actual=A nueva=B probar=1" && hay "$E12/r2.txt" "ranura=A vuelta=B" \
   && hay "$E12/r2.txt" "^Sistema: la copia B (la actualización) no llegó a arrancar bien: GRUB ha vuelto a la A$" \
   && hay "$E12/r2.txt" "^ACTUALIZAR: la copia B no arrancó (vuelta=B en el grubenv): se sigue con la A$" && hay "$E12/r2.txt" "^ACTUALIZAR: estado: copia A, versión 0.99.2; grubenv actual=A nueva= probar=$"; then
  ok "[etapa 12] la 0.99.2 (la A, después del corte) arranca y queda; la 0.99.3 con un núcleo que no arranca (un triple fallo): GRUB la prueba una vez, el equipo se reinicia y GRUB vuelve solo a la A (0.99.2): «$(s12 "$E12/r2.txt" | grep '^Sistema: la copia B (la act' | cut -c10-)»; ACTUALIZAR lo dice"
else ko "[etapa 12] el núcleo nuevo que no arranca no vuelve solo a la de antes (códigos $c0 $c1 $c2): $(s12 "$E12/c3.txt" | grep -E '^Sistema' | head -2 | paste -sd '|') || $(s12 "$E12/r2.txt" | grep -E '^Sistema|^ACTUALIZAR: (la copia|estado)|Línea de órdenes|error' | head -5 | paste -sd '|')"; fi
for p in $PIDS12; do kill "$p" 2> /dev/null; done
# 8. la casa crece: la imagen copiada en una memoria USB de 2 GB (la partición y el FAT32, hasta el final)
ST12=$E12/memoria.img; rm -f "$ST12"; truncate -s 2G "$ST12"; dd if="$E12/u/hispa64.img" of="$ST12" bs=1M conv=notrunc,sparse status=none
cp $OVMF_V "$E12/varss.fd"
US12="-device qemu-xhci,id=xhci -drive file=$ST12,format=raw,if=none,id=u0 -device usb-storage,bus=xhci.0,drive=u0"
# shellcheck disable=SC2086
arr12 "$E12/g1.txt" "$US12" "$E12/varss.fd" "VENTANAS: en marcha" "" -nic none; c=$?
# shellcheck disable=SC2086
arr12 "$E12/g2.txt" "$US12" "$E12/varss.fd" "VENTANAS: en marcha" "" -nic none; c2=$?
read -r a12 b12 <<< "$(parte12 "$ST12" 3)"
if [ $c = 0 ] && [ $c2 = 0 ] && hay "$E12/g1.txt" "^Casa: la partición usb0p3 crece hasta el final de la memoria USB: de [0-9,]* MB a 1,[0-9] GB$" \
   && hay "$E12/g1.txt" "^Casa: el FAT32 crece hasta llenar la partición: de [0-9,]* MB a 1,[0-9] GB$" && ! hay "$E12/g2.txt" "^Casa: .* crece " \
   && hay "$E12/g2.txt" "^Casa: /casa es usb0p3 (FAT32, 1,[0-9] GB, .*montada 2 veces$" && sgdisk -v "$ST12" 2>&1 | grep -q '^No problems found' \
   && [ "$b12" = $(( 2 * 1024 * 2048 - 34 )) ] && fsck12 "$ST12" 3 && python3 -I "$HC" --mira "$E12/p.part" | grep -q 'cerrada bien, montada 2 veces'; then
  ok "[etapa 12] la casa crece hasta llenar la memoria USB (la imagen de 512 MB en una de 2 GB): «$(s12 "$E12/g1.txt" | grep '^Casa: la partición' | cut -c7-)»; «$(s12 "$E12/g1.txt" | grep '^Casa: el FAT32' | cut -c7-)»; la GPT, bien (sgdisk -v) y con su copia al final; la vez siguiente, nada; fsck.fat, bien"
else ko "[etapa 12] la casa no crece en la memoria USB como debe (códigos $c y $c2, fin $b12): $(s12 "$E12/g1.txt" | grep -E '^Casa|parado' | head -4 | paste -sd '|') || $(s12 "$E12/g2.txt" | grep -E '^Casa' | head -2 | paste -sd '|')"; fi
# y en un disco fijo, hasta llenar su partición (el FAT32 hecho más pequeño que ella)
CF12=$E12/casaf.img; rm -f "$CF12" "$E12/cf.part"; truncate -s 512M "$CF12"
sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$CF12" > /dev/null
read -r a12 b12 <<< "$(parte12 "$CF12" 1)"
python3 -I "$HC" --formatea "$E12/cf.part" 614400 512 "$a12" && dd if="$E12/cf.part" of="$CF12" bs=512 seek="$a12" conv=notrunc,sparse status=none
# shellcheck disable=SC2086
timeout 200 qemu-system-x86_64 $KV12 -smp 2 -m 512 -kernel "$T/HISPA64.BIN" -initrd "$MODS12" -append "casa=nvme0p1 sinred sinmusl sinpruebas apagar" -display none -serial file:"$E12/f1.txt" \
  -monitor none $DBG -no-reboot -nic none -drive file="$CF12",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casaf > /dev/null 2>&1; c=$?
if [ $c = 85 ] && hay "$E12/f1.txt" "^Casa: el FAT32 crece hasta llenar la partición: de 2[0-9][0-9],[0-9] MB a 4[0-9][0-9],[0-9] MB$" && ! hay "$E12/f1.txt" "crece hasta el final de la memoria" \
   && hay "$E12/f1.txt" "^Casa: cerrada bien" && fsck12 "$CF12" 1; then
  ok "[etapa 12] la casa en un disco fijo crece hasta llenar su partición (sin tocar la tabla): «$(s12 "$E12/f1.txt" | grep '^Casa: el FAT32' | cut -c7-)»; fsck.fat, bien"
else ko "[etapa 12] la casa no crece hasta llenar su partición (código $c): $(s12 "$E12/f1.txt" | grep -E '^Casa|parado' | head -3 | paste -sd '|')"; fi
rm -f "$D12" "$W12" "$M12W" "$ST12" "$CF12" "$E12/usb.img" "$E12"/*.part "$E12/u/hispa64.img" "$E12/u/hispa64.vdi"
rm -f "$E12/prueba.key"
# ---- [etapa 13] el Wi-Fi (docs/64/HISPA-64.md, sección 30) ----
# En el anfitrión, compilados para 64 bits: las normas y la gestión 802.11
# con WPA2 (tests/wifi/prueba_wifi.c: los vectores de SHA-1, PBKDF2, AES,
# CCMP...; la asociación, el acuerdo de 4 pasos, las renovaciones, la
# contraseña mal, la pérdida de la red) y el controlador de la Intel 7265
# contra el modelo de la tarjeta (tests/wifi/iwl_modelo.c; con IWL_FW=ruta
# del iwlwifi-7265D-29.ucode, también con el firmware de verdad). WIFID (el
# servicio), WIFI (la orden) y REDWIFI (la ventana) en la unidad, y WIFISIM
# (con el modelo de la BCM43224) y WIFISIM4313 (el de la BCM4313). En QEMU
# (no simula Wi-Fi):
#  - el aparato «edu» de QEMU por la llamada 610: tomarlo (y no sin pedirlo
#    a propósito), sus registros (y no los que no son de su BAR), un DMA de
#    ida y vuelta con el bloque de memoria física del núcleo, y al acabar el
#    servicio, el núcleo le quita el DMA;
#  - la radio simulada (wifi/nucleo/sim.c, el punto de acceso de mentira):
#    la lista de redes, conectar sin contraseña o con una corta (no), con la
#    contraseña mal (no se conecta y no se recuerda), con la buena: WPA2,
#    wlan0 con enlace, DHCP, el DNS en /etc/resolv.conf, PING; IPv6 (SLAAC
#    con el anuncio del router de mentira, fd77::/64, y tres pings de ICMPv6
#    a fd77::1 con MRED6); el punto de acceso que desaparece 8 s: wlan0 sin
#    enlace, se vuelve a conectar sola y DHCP da la IP nueva; las
#    recordadas, olvidar; lo del servicio, negado a los demás programas;
#    WIFI como uid 1000 (MUSUARIOS como): el estado, las redes y apuntarse,
#    negado (EPERM: solo el administrador);
#  - el controlador de verdad de las Broadcom (brcmsmac y bcma de Linux, en
#    64 bits) contra el modelo de la BCM43224 y el de la BCM4313 (WIFISIM):
#    el microcódigo, la radio, WPA2, DHCP y PING por wlan0;
#  - el escritorio: el icono del Wi-Fi de la barra abre REDWIFI; con las
#    teclas, la red y una contraseña mal (con ñ, @, € y \: 17 octetos), que
#    no conecta; la buena, que sí (la IP en la ventana).
E13=$T/e13w; rm -rf "$E13"; mkdir -p "$E13"
KV13=""; [ -w /dev/kvm ] && KV13="-enable-kvm -cpu host"
W13=$AQUI/programas/wifi
RZ=$(dirname "$C")
if gcc -std=gnu11 -O2 -Wall -fno-builtin -I"$RZ/wifi/nucleo" -o "$E13/prueba_wifi" "$RZ/tests/wifi/prueba_wifi.c" "$RZ/wifi/nucleo/wpa.c" "$RZ/wifi/nucleo/w80211.c" "$RZ/wifi/nucleo/sim.c" > "$E13/cc.txt" 2>&1 \
   && gcc -std=gnu11 -O2 -Wall -Wno-unused -fno-builtin -DIWL_ANFITRION -I"$RZ/wifi/nucleo" -o "$E13/iwl_modelo" "$RZ/tests/wifi/iwl_modelo.c" "$RZ/wifi/nucleo/radio_iwl.c" "$RZ/wifi/nucleo/iwl_fw.c" "$RZ/wifi/nucleo/w80211.c" "$RZ/wifi/nucleo/wpa.c" "$RZ/wifi/nucleo/sim.c" >> "$E13/cc.txt" 2>&1; then
  "$E13/prueba_wifi" > "$E13/anf.txt" 2>&1; "$E13/iwl_modelo" ${IWL_FW:-} > "$E13/iwl.txt" 2>&1
  if tail -1 "$E13/anf.txt" | grep -q ", 0 fallos$" && tail -1 "$E13/iwl.txt" | grep -q ", 0 fallos$"; then
    ok "[etapa 13] en el anfitrión, en 64 bits: $(tail -1 "$E13/anf.txt") (las normas, 802.11 y WPA2 contra el punto de acceso de mentira); $(tail -1 "$E13/iwl.txt" | sed 's/^iwl_modelo: //')$( [ -n "${IWL_FW:-}" ] && echo ' (con el firmware de verdad)')"
  else ko "[etapa 13] las pruebas del Wi-Fi en el anfitrión fallan: $(tail -1 "$E13/anf.txt") | $(tail -1 "$E13/iwl.txt")"; fi
else ko "[etapa 13] no se compilan las pruebas del Wi-Fi del anfitrión: $(head -3 "$E13/cc.txt" | paste -sd ' ')"; fi
mkdir -p "$E13/chip" "$E13/chip4313"
if [ -x "$T/prog/WIFID" ] && [ -x "$T/prog/WIFI" ] && [ -x "$T/prog/REDWIFI" ] \
   && "$W13/hazwifi.sh" "$E13/w" chip > "$E13/hw.txt" 2>&1 && "$W13/hazwifi.sh" "$E13/w" chip4313 >> "$E13/hw.txt" 2>&1 \
   && file "$T/prog/WIFID" | grep -q 'ELF 64-bit LSB executable, x86-64.*statically linked'; then
  cp "$E13/w/WIFISIM" "$E13/chip/WIFID"; cp "$E13/w/WIFISIM4313" "$E13/chip4313/WIFID"
  ok "[etapa 13] WIFID ($(stat -c %s "$T/prog/WIFID") octetos, ELF64 sin biblioteca), WIFI y REDWIFI en la unidad; WIFISIM y WIFISIM4313 (los modelos de la BCM43224 y la BCM4313 dentro)"
else ko "[etapa 13] faltan WIFID, WIFI o REDWIFI, o no se hace WIFISIM: $(tail -3 "$E13/hw.txt" | paste -sd ' ')"; fi
# lo que dice: «hay» (de la etapa 12) y lo de la radio
hay13() { serie "$1" | grep -q -- "$2"; }
dice13() { serie "$1" | grep -E '^Wi-Fi|^wifi: (ERROR|PASO|EDU|Conectado|No se)|^WIFI|^Red: wlan0|^PING [0-9.]*:|^Programa .*código [0-9]*$|MAL|parado' | cut -c1-140 | paste -sd '|' | cut -c1-1600; }
# --- el aparato «edu» de QEMU ---
timeout 120 qemu-system-x86_64 $KV13 -kernel "$T/HISPA64.BIN" -initrd "$T/prog/WIFID" -append "apagar sinmusl sinpruebas wifi=edu" -display none -serial file:"$E13/edu.txt" \
  -monitor none $DBG -no-reboot -m 512 -machine q35 -nic none -device edu > /dev/null 2>&1; c=$?
if [ $c = 85 ] && hay13 "$E13/edu.txt" "^Wi-Fi: el servicio toma el aparato PCI 00:0[0-9a-f].0 (1234:11E8)$" && hay13 "$E13/edu.txt" "^wifi: EDU: .*identidad 010000ED, vida EDCBA987$" \
   && hay13 "$E13/edu.txt" "^wifi: EDU: DMA de ida y vuelta, 4096 octetos iguales" && hay13 "$E13/edu.txt" "^wifi: EDU: todo bien$" \
   && hay13 "$E13/edu.txt" "^Wi-Fi: la prueba del «edu» acaba con el código 0$" && hay13 "$E13/edu.txt" "^Wi-Fi: el servicio (1) ha acabado: la tarjeta, sin DMA; wlan0, sin enlace$"; then
  ok "[etapa 13] la llamada 610 con el aparato «edu» de QEMU: tomarlo (sin pedirlo a propósito, no), sus registros (los de fuera de su BAR, no), $(serie "$E13/edu.txt" | grep -o 'DMA de ida y vuelta, 4096 octetos iguales') con el bloque de memoria del núcleo; al acabar el servicio, sin DMA"
else ko "[etapa 13] el «edu» no va como debe (código $c): $(dice13 "$E13/edu.txt")"; fi
# --- la radio simulada ---
cat > "$E13/RED.PRB" <<'PRB'
WIFI
WIFI redes
=1 WIFI conectar --no-preguntar HispaPrueba
=1 WIFI conectar HispaPrueba corta
WIFI conectar HispaPrueba esta no es la buena
=1 WIFI espera 25
=1 WIFI olvidar HispaPrueba
WIFI conectar HispaPrueba clave de prueba
WIFI espera 40
WIFI
IFCONFIG
PING -c 3 -i 200 192.168.77.1
LUA /WIFIDNS.LUA
MRED6 red fd77::1
WIFI simcorte 8 otra
WIFI espera 90 192.168.77.11
PING -c 2 -i 200 192.168.77.1
MUSUARIOS como 1000 WIFI
MUSUARIOS como 1000 WIFI redes
MUSUARIOS como 1000 WIFI permisos
WIFI recordadas
WIFI olvidar HispaPrueba
WIFI recordadas
WIFI nucleo
WIFI permisos
PRB
printf 'local f = io.open("/etc/resolv.conf")\nfor l in f:lines() do print("resolv.conf: " .. l) end\n' > "$E13/WIFIDNS.LUA"
m13="$E13/RED.PRB,$E13/WIFIDNS.LUA"; for f in WIFID WIFI PING IFCONFIG LUA MRED6 MUSUARIOS ld-musl-x86_64.so.1; do m13="$m13,$T/prog/$f"; done
timeout 300 qemu-system-x86_64 $KV13 -kernel "$T/HISPA64.BIN" -initrd "$m13" -append "apagar sinmusl wifi=simula" -display none -serial file:"$E13/sim.txt" \
  -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -nic none > /dev/null 2>&1; c=$?
v=$(serie "$E13/sim.txt")
if [ $c = 85 ] && grep -q "^Red: wlan0 (Wi-Fi simulada (pruebas)), MAC 02:48:53:57:46:01, por el servicio Wi-Fi$" <<< "$v" && grep -q "^WIFI: 3 redes a la vista$" <<< "$v" \
   && grep -q "^WIFI: no se conecta a «HispaPrueba»: esa red pide contraseña$" <<< "$v" && grep -q "^WIFI: no se conecta a «HispaPrueba»: la contraseña de WPA2 tiene de 8 a 63 letras$" <<< "$v" \
   && grep -q "^WIFI: No se conecta a «HispaPrueba»: la contraseña no es la de esta red.$" <<< "$v" && grep -q "^WIFI: «HispaPrueba» no está entre las recordadas$" <<< "$v" \
   && grep -q "^wifi: La red «HispaPrueba» queda recordada en WIFI.INI (se conectará sola)$" <<< "$v" && grep -q "^Red: wlan0: IP 192.168.77.10/24 (DHCP de 192.168.77.1, 3600 s); puerta 192.168.77.1; DNS 192.168.77.1$" <<< "$v" \
   && grep -q "^WIFI: conectado a «HispaPrueba» y con IP 192.168.77.10 " <<< "$v" && grep -q "^  conectado a «HispaPrueba» (WPA2), canal 6, -47 dBm; se conecta sola$" <<< "$v" \
   && grep -q "^PING 192.168.77.1: 3 enviados, 3 recibidos, 0 % perdidos" <<< "$v" && grep -q "^resolv.conf: nameserver 192.168.77.1$" <<< "$v" \
   && grep -q "^  ping de ICMPv6 a fd77::1: 3 enviados, 3 recibidos" <<< "$v" && grep -qE "IPv6: fd77::[0-9a-f:]+/64 \(SLAAC\)" <<< "$v" \
   && grep -q "^Red: wlan0: sin enlace (sin red Wi-Fi)$" <<< "$v" && grep -q "^WIFI: conectado a «HispaPrueba» y con IP 192.168.77.11 " <<< "$v" \
   && grep -q "^PING 192.168.77.1: 2 enviados, 2 recibidos, 0 % perdidos" <<< "$v" && grep -q "^WIFI: «HispaPrueba» olvidada$" <<< "$v" && grep -q "^WIFI: 0 redes recordadas$" <<< "$v" \
   && grep -q "^WIFI: desde otro programa: leer el PCI -1, el DMA -1, apuntarse -16, entregar una trama -1, tomar un aparato -1$" <<< "$v" \
   && grep -q "^MUSUARIOS: como uid 1000 (euid 1000): /WIFI$" <<< "$v" && grep -q "^MUSUARIOS: /WIFI, como uid 1000, acaba con el código 0$" <<< "$v" \
   && [ "$(grep -c "^  conectado a «HispaPrueba» (WPA2), canal 6" <<< "$v")" -ge 2 ] && [ "$(grep -cE "^WIFI: [0-9]+ redes a la vista$" <<< "$v")" -ge 2 ] \
   && grep -q "^WIFI: desde otro programa: leer el PCI -1, el DMA -1, apuntarse -1, entregar una trama -1, tomar un aparato -1$" <<< "$v" \
   && ! grep -q "^MUSUARIOS: .*acaba con el código [1-9]" <<< "$v" \
   && ! grep -q "^Programa .*: acaba con el código [0-9]*$" <<< "$v" && ! grep -q "MAL:" <<< "$v" && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v"; then
  ok "[etapa 13] el Wi-Fi con la radio simulada (WIFID --simula): la lista, sin contraseña, corta y mal (no se conecta ni se recuerda), WPA2 con la buena, wlan0 con DHCP ($(grep -o 'con IP 192.168.77.10 (en [0-9,]* s)' <<< "$v" | head -1)), el DNS, PING; IPv6 por SLAAC ($(grep -m1 -oE 'fd77::[0-9a-f:]+/64' <<< "$v")) y 3 pings de ICMPv6; el punto de acceso fuera 8 s y otra vez dentro: conectada sola y la IP nueva por DHCP (192.168.77.11); recordadas y olvidar; lo del servicio, negado a los demás (y apuntarse, al que no es administrador); WIFI como uid 1000: el estado, las redes, conectado"
else ko "[etapa 13] el Wi-Fi simulado no hace lo que debe (código $c): $(dice13 "$E13/sim.txt")"; fi
# --- el controlador de verdad de las Broadcom contra sus modelos ---
cat > "$E13/RED2.PRB" <<'PRB'
WIFI redes
WIFI conectar HispaPrueba clave de prueba
WIFI espera 60
PING -c 3 -i 200 192.168.77.1
PRB
for k13 in chip chip4313; do
  cp "$E13/RED2.PRB" "$E13/$k13/RED.PRB"
  m13="$E13/$k13/RED.PRB,$E13/$k13/WIFID,$RZ/wifi/firmware/bcm43xx-0.fw,$RZ/wifi/firmware/bcm43xx_hdr-0.fw"
  for f in WIFI PING ld-musl-x86_64.so.1; do m13="$m13,$T/prog/$f"; done
  timeout 300 qemu-system-x86_64 $KV13 -kernel "$T/HISPA64.BIN" -initrd "$m13" -append "apagar sinmusl wifi=$k13" -display none -serial file:"$E13/$k13.txt" \
    -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -nic none > /dev/null 2>&1; c=$?
  v=$(serie "$E13/$k13.txt")
  if [ $c = 85 ] && grep -q "^wifi: PASO 3 de 3 hecho: radio en marcha" <<< "$v" && grep -q "^wifi: Microcódigo de Broadcom: /bcm43xx-0.fw, 96224 octetos$" <<< "$v" \
     && grep -q "^wifi: 802.11: CONECTADO a «HispaPrueba»$" <<< "$v" && grep -q "^Red: wlan0: IP 192.168.77.10/24" <<< "$v" \
     && grep -q "^PING 192.168.77.1: 3 enviados, 3 recibidos, 0 % perdidos" <<< "$v" && ! grep -q "MAL:" <<< "$v"; then
    ok "[etapa 13] brcmsmac y bcma de Linux en 64 bits contra el modelo de la $( [ $k13 = chip ] && echo BCM43224 || echo BCM4313) (WIFISIM): $(grep -o '^wifi: Núcleo 802.11 rev. [0-9]*; PHY tipo [0-9]* rev. [0-9]*' <<< "$v" | cut -c7-), el microcódigo, WPA2, DHCP y PING por wlan0 ($(grep -o 'máx = [0-9,/]*' <<< "$v" | head -1))"
  else ko "[etapa 13] la Broadcom de mentira ($k13) no va (código $c): $(dice13 "$E13/$k13.txt")"; fi
done
# --- el escritorio: el icono del Wi-Fi y REDWIFI, con el ratón y las teclas ---
PROGS_DE="$T/prog" "$AQUI/imagen.sh" "$E13/u" prueba "apagar sinpruebas ordenes sincasa wifi=simula" > "$E13/img.txt" 2>&1 || ko "[etapa 13] imagen.sh no hace la imagen del escritorio con el Wi-Fi: $(tail -2 "$E13/img.txt" | paste -sd ' ')"
S13="$E13/e.txt"; M13="$E13/mon.sock"; Q13="$E13/qmp.sock"
rm -f "$S13" "$M13" "$Q13"; cp $OVMF_V "$E13/vars.fd"
# shellcheck disable=SC2086
timeout 400 qemu-system-x86_64 $KV13 -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
  -drive if=pflash,format=raw,file="$E13/vars.fd" -drive file="$E13/u/hispa64.img",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
  -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S13" \
  -monitor unix:"$M13",server,nowait -qmp unix:"$Q13",server,nowait $DBG -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
q13=$!
espera13() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$S13" | grep -q -- "$1" && return 0; sleep 0.2; done; return 1; }
teclas13() { python3 -I "$AQUI/programas/teclas.py" "$M13" "$@" 2> /dev/null; sleep 0.3; }
raton13() {   # X Y: la tableta en el punto (X, Y) de la pantalla de 1280 x 800, y un clic
  python3 -I - "$Q13" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
time.sleep(0.15)
for d in (True, False):
    manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
  sleep 0.4
}
bien13=1
paso13() { if ! espera13 "$1" "$2"; then bien13=0; echo "  (etapa 13: no llega «$1»)"; fi; }
paso13 "^/> " 150
teclas13 'VENTANAS{intro}'
paso13 "^VENTANAS: la barra: el Wi-Fi, sin conectar (de x [0-9]* a [0-9]*)" 90   # (sin «$»: SONAR escribe a la vez)
read -r wx0 wx1 <<< "$(serie "$S13" | grep -m1 '^VENTANAS: la barra: el Wi-Fi, sin conectar' | grep -o 'de x [0-9]* a [0-9]*' | awk '{print $3, $5}')"
[ -n "$wx0" ] && raton13 $(( (wx0 + wx1) / 2 )) 783
paso13 "^VENTANAS: el icono del Wi-Fi: REDWIFI$" 20
paso13 "^REDWIFI: la lista: .*«HispaPrueba»" 40
k13=$(serie "$S13" | grep '^REDWIFI: la lista: .*«HispaPrueba»' | tail -1 | grep -o '[0-9]* «HispaPrueba»' | cut -d' ' -f1)
for i in $(seq 2 "${k13:-1}"); do teclas13 '{abajo}'; done
# una contraseña mal, con la ñ, @, € y \ del teclado español (17 octetos)
teclas13 'contraseña@€\x{intro}'
paso13 "^wifi: Se pide conectar con «HispaPrueba» (con una contraseña de 17 octetos" 20
paso13 "^REDWIFI: el servicio dice: No se conecta a «HispaPrueba»: la contraseña no es la de esta red.$" 60
teclas13 'clave de prueba{intro}'
# ([0.13.1] por el puerto serie, la línea de REDWIFI y la del núcleo pueden
# salir mezcladas letra a letra, como en una de las baterías: lo de REDWIFI,
# entero o el servicio que lo dice; la IP, entera o el final de la línea)
paso13 "^REDWIFI: conectado a «HispaPrueba»$\|^wifi: Conectado a «HispaPrueba» (canal" 60
paso13 "^Red: wlan0: IP 192.168.77.10/24\|DHCP de 192.168.77.1, 3600 s); puerta 192.168.77.1" 30
paso13 "^VENTANAS: la barra: el Wi-Fi, con enlace, 3 rayas" 20
sleep 2; python3 -I "$AQUI/pantallazo.py" foto "$M13" "$E13/redwifi.ppm" > /dev/null 2>&1 && python3 -I "$AQUI/pantallazo.py" mira "$E13/redwifi.ppm" "$T/redwifi.png" > /dev/null 2>&1
teclas13 '{esc}'; paso13 "^REDWIFI: fuera$" 20
kill $q13 2> /dev/null; wait $q13 2> /dev/null
if [ $bien13 = 1 ] && ! serie "$S13" | grep -q "MAL:"; then
  ok "[etapa 13] el escritorio con el Wi-Fi: el icono de la barra abre REDWIFI; con las teclas, «HispaPrueba» (la $k13.ª de la lista) y una contraseña mal con ñ, @, € y \\ (17 octetos: no se conecta, y la ventana lo dice), la buena: conectada, la IP de DHCP y el icono con 3 rayas (el pantallazo, en $T/redwifi.png)"
else ko "[etapa 13] el Wi-Fi del escritorio no va como debe: $(serie "$S13" | grep -E '^REDWIFI|^VENTANAS: (la barra: el Wi-Fi|el icono)|^wifi: (Se pide|No se|Conectado)|^Red: wlan0|MAL|parado' | cut -c1-120 | paste -sd '|' | cut -c1-1500)"; fi
rm -f "$E13/u/hispa64.img" "$E13/u/hispa64.vdi" "$E13/redwifi.ppm"

# ---- [etapa 13] Secure Boot (docs/64/HISPA-64.md, sección 32) ----
# Sin shim: el GRUB firmado con la db y con la clave GPG dentro, y las .sig
# de todo lo que carga (firma/hazclave.sh, firma/firma.sh, imagen.sh con
# FIRMA=). La clave de prueba es la «snakeoil» de OVMF (la db de
# OVMF_VARS_4M.snakeoil.fd); las pruebas, en firma/pruebas13.sh (también
# van solas): la clave y sus .auth; la imagen firmada arranca con Secure
# Boot hasta el intérprete; con un octeto del núcleo o del grub.cfg
# cambiado, no; el GRUB sin firmar o con otra clave, el firmware no lo
# arranca; sin Secure Boot, igual que siempre; INSTALAR desde la imagen
# firmada, y lo instalado arranca con Secure Boot.
P13=$T/prog
. "$AQUI/firma/pruebas13.sh"
# ---- [etapa 13] varios usuarios (docs/64/HISPA-64.md, sección 31) ----
# Por multiboot, con una casa de antes en un NVMe (Documentos/carta.txt,
# Descargas, .config/usuario.txt con «nombre=Ana María», firmware) y
# «usuarios» en la línea: el núcleo la pasa al primer usuario («anamaria»,
# administrador, sin contraseña); en el intérprete, ENTRAR le pide que la
# ponga (con ñ, €, @ y \); USUARIOS crea dos más (con la contraseña de la
# administradora), y su prueba de Argon2id (el vector de la RFC 9106);
# MUSUARIOS ids (con ADMIN y la contraseña buena; con la mala, nada):
# getuid y compañía, el vector auxiliar, /proc/self/status, setresuid,
# setreuid, setgroups, EPERM, execve, kill, las llamadas 600 y 601; INSTALAR
# sin ser administrador (la 600, negada) y con ADMIN; MUSUARIOS casa: la de
# otro, EACCES (y por su nombre 8.3, en mayúsculas, por «..», por un enlace,
# con openat), la propia, todo. Otra vez, la entrada de luis con una
# contraseña mala y con la buena, su casa y la de otra (EACCES), y ADMIN
# (la contraseña de la administradora) lee la suya. La casa de antes sin
# «nombre=» («usuario»), con un corte de luz a mitad de pasarla (QEMU
# matado con kill -9): al arrancar se acaba sola. Y por UEFI, el escritorio
# con la pantalla de entrada: la contraseña mala y la buena (con ñ, €, @ y
# \, la misma que se puso en la consola), el nombre en el menú Inicio, NOTAS
# como ella, «Cerrar la sesión», la primera contraseña de otra en la
# pantalla de entrada, e «Instalar…» con ADMIN en una ventanita (mala:
# nada; buena: INSTALAR como uid 0).
E13=$T/e13; rm -rf "$E13"; mkdir -p "$E13"
# [etapa 13, U5] en el anfitrión: un administrador sin contraseña solo la pone al
# entrar si ningún otro la tiene (el primer usuario); uno normal, sí
RZ13=$(dirname "$C"); U13=$AQUI/programas/usuarios
if gcc -O1 -w -I"$U13" -I"$RZ13/terceros/monocypher" -o "$E13/prueba_cuentas" "$U13/prueba_cuentas.c" "$U13/cuentas.c" "$RZ13/terceros/monocypher/monocypher.c" > "$E13/pc.txt" 2>&1 \
   && "$E13/prueba_cuentas" >> "$E13/pc.txt" 2>&1; then
  ok "[etapa 13] U5: $(tail -1 "$E13/pc.txt") (un administrador sin contraseña, habiendo otro con ella, no la pone al entrar: la tomaría el primero que llegara; USUARIOS crea --admin la pide)"
else ko "[etapa 13] U5: cu_puede_poner no hace lo que debe: $(tail -2 "$E13/pc.txt" | paste -sd ' ')"; fi
# (con todos los programas de la batería en la unidad, 1 GB, como en la etapa 12; solo con los de aquí, MEM13=512 basta)
HC13=$AQUI/programas/hazcasa.py
KV13=""; [ -w /dev/kvm ] && KV13="-enable-kvm -cpu host"
PW13='Clave-ñ€@\1'                      # (la contraseña de la administradora: con ñ, €, @ y \)
s13() { serie "$1"; }
cuenta13() { s13 "$1" 2> /dev/null | grep -c -- "$2"; }
espera13() {   # SALIDA PATRÓN SEGUNDOS [VECES]: hasta que PATRÓN salga VECES veces (1)
  local i
  for i in $(seq 1 $(( $3 * 5 ))); do [ "$(cuenta13 "$1" "$2")" -ge "${4:-1}" ] && return 0; sleep 0.2; done
  echo "  (etapa 13: no llega «$2»)"
  return 1
}
tec13() { python3 -I "$AQUI/programas/teclas.py" --serie "$1" "$E13/mon.sock" "$2" 2> /dev/null; sleep 0.3; }
# pide13 SALIDA PATRÓN TECLAS RESPUESTA: teclea TECLAS, espera a que PATRÓN salga una vez más y teclea RESPUESTA
pide13() {   # (sin TECLAS, el quinto: cuántas veces tiene que haber salido PATRÓN; 1 si no se dice)
  local n; n=$(cuenta13 "$1" "$2")
  if [ -n "$3" ]; then tec13 "$1" "$3"; else n=$(( ${5:-1} - 1 )); fi
  espera13 "$1" "$2" 120 $(( n + 1 )) && sleep 0.3 && tec13 "$1" "$4"
}
parte13() { sgdisk -i "$2" "$1" 2> /dev/null | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}'; }
saca13() { local a b; read -r a b <<< "$(parte13 "$1" 1)"; dd if="$1" of="$2" bs=512 skip="$a" count=$(( b - a + 1 )) status=none; }
fsck13() { saca13 "$1" "$E13/p.part" && fsck.fat -n "$E13/p.part" > "$E13/fsck.txt" 2>&1 && [ "$(grep -vc -e '^fsck.fat ' -e 'files, [0-9]*/[0-9]* clusters$' "$E13/fsck.txt")" = 0 ]; }
# una casa de antes (la de la 0.12: un solo usuario) en un disco con GPT: IMAGEN [NOMBRE]
hazcasa13() {
  local I=$1 a b
  rm -f "$I" "$E13/c.part"; truncate -s 512M "$I"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$I" > /dev/null
  read -r a b <<< "$(parte13 "$I" 1)"
  python3 -I "$HC13" --formatea "$E13/c.part" $(( b - a + 1 )) 512 "$a" > /dev/null
  mmd -i "$E13/c.part" ::Documentos ::Descargas ::.config ::.config/navegador ::firmware
  printf 'Querida Ana: la carta de la casa de antes.\n' > "$E13/carta.txt"; mcopy -i "$E13/c.part" "$E13/carta.txt" ::Documentos/carta.txt
  printf 'marcadores\n' > "$E13/m.txt"; mcopy -i "$E13/c.part" "$E13/m.txt" ::.config/navegador/marcadores.txt
  mcopy -i "$E13/c.part" "$E13/m.txt" ::Descargas/bajado.txt
  if [ -n "${2:-}" ]; then printf 'nombre=%s\n' "$2" > "$E13/u.txt"; mcopy -i "$E13/c.part" "$E13/u.txt" ::.config/usuario.txt; fi
  dd if="$E13/c.part" of="$I" bs=512 seek="$a" conv=notrunc,sparse status=none
}
# por multiboot, con ese disco como NVMe: SALIDA LÍNEA DISCO (en segundo plano: Q13)
mb13() {
  rm -f "$1" "$E13/mon.sock"
  # shellcheck disable=SC2086
  qemu-system-x86_64 $KV13 -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "$2" -display none -serial file:"$1" \
    -monitor unix:"$E13/mon.sock",server,nowait $DBG -no-reboot -nic none -m ${MEM13:-1024} -machine q35 -smp 2 \
    -drive file="$3",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa13 > /dev/null 2>&1 &
  Q13=$!
}
# espera a que acabe (como mucho S segundos; si no, kill -9 a su PID): su código
fin13() { local i; for i in $(seq 1 $(( $1 * 5 ))); do kill -0 $Q13 2> /dev/null || break; sleep 0.2; done; kill -9 $Q13 2> /dev/null; wait $Q13; }
D13=$E13/casa1.img; hazcasa13 "$D13" "Ana María"
L13="casa=nvme0p1 usuarios ordenes apagar sinpruebas sinred"
mb13 "$E13/t1.txt" "$L13" "$D13"
S=$E13/t1.txt
espera13 $S "^Usuario: " 150 && sleep 0.5 && tec13 $S 'anamaria{intro}'
pide13 $S "Contraseña nueva: " "" "$PW13{intro}"
pide13 $S "^Otra vez: " "" "$PW13{intro}"
P13="^/casa/anamaria> "
espera13 $S "$P13" 60 1 && pide13 $S "Contraseña de anamaria (para crear una cuenta): " 'USUARIOS crea luis{intro}' "$PW13{intro}"
pide13 $S "^Contraseña nueva de luis" "" 'Luis-1234{intro}'
pide13 $S "^Otra vez: " "" 'Luis-1234{intro}' 2
espera13 $S "$P13" 60 2 && pide13 $S "Contraseña de anamaria (para crear una cuenta): " 'USUARIOS crea carolinamaria --visible Carolina{intro}' "$PW13{intro}"
pide13 $S "^Contraseña nueva de carolinamaria" "" '{intro}'
espera13 $S "$P13" 60 3 && tec13 $S 'USUARIOS lista{intro}{indicador}USUARIOS prueba{intro}{indicador}'
espera13 $S "$P13" 60 5 && pide13 $S "La contraseña de Ana María:" 'ADMIN MUSUARIOS ids{intro}' "$PW13{intro}"
espera13 $S "$P13" 90 6 && pide13 $S "La contraseña de Ana María:" 'ADMIN MUSUARIOS ids{intro}' 'mala{intro}'
espera13 $S "$P13" 60 7 && tec13 $S 'INSTALAR --lista{intro}{indicador}'
espera13 $S "$P13" 60 8 && pide13 $S "La contraseña de Ana María:" 'ADMIN INSTALAR --lista{intro}' "$PW13{intro}"
espera13 $S "$P13" 60 9 && tec13 $S 'MUSUARIOS casa - anamaria luis CAROLI~1{intro}{indicador}'
espera13 $S "$P13" 60 10 && pide13 $S "La contraseña de Ana María:" 'ADMIN MUSUARIOS casa 1001 luis anamaria{intro}' "$PW13{intro}"
espera13 $S "$P13" 90 11 && tec13 $S 'salir{intro}'
fin13 60; c=$?
saca13 "$D13" "$E13/c1.part"
mtype -i "$E13/c1.part" ::.hispa/usuarios > "$E13/base1.txt" 2> /dev/null
v13=$(s13 $S)
# 1. la casa de antes, al primer usuario (con «nombre=»)
if hay $S "^Casa: la casa de antes es ahora la de «anamaria» (/casa/anamaria: 3 cosas movidas), administrador, sin contraseña (la pondrá al entrar)$" \
   && hay $S "^Usuarios: 1 en /casa/.hispa/usuarios" && [ "$(mtype -i "$E13/c1.part" ::anamaria/Documentos/carta.txt 2> /dev/null)" = "Querida Ana: la carta de la casa de antes." ] \
   && mtype -i "$E13/c1.part" ::anamaria/.config/navegador/marcadores.txt > /dev/null 2>&1 && mtype -i "$E13/c1.part" ::anamaria/.config/usuario.txt 2> /dev/null | grep -q '^nombre=Ana María$' \
   && ! mdir -b -i "$E13/c1.part" ::Documentos > /dev/null 2>&1 && mdir -b -i "$E13/c1.part" ::firmware > /dev/null 2>&1 && ! mtype -i "$E13/c1.part" ::.hispa/migra > /dev/null 2>&1; then
  ok "[etapa 13] una casa de antes (con «nombre=Ana María» de INSTALAR) pasa al primer usuario: «$(s13 $S | grep '^Casa: la casa de antes' | cut -c7- | cut -d'(' -f1)»; Documentos, Descargas y .config, movidos (renombrar, sin copiar) a /casa/anamaria; firmware se queda"
else ko "[etapa 13] la casa de antes no pasa bien al primer usuario: $(s13 $S | grep -E '^Casa|^Usuarios' | tail -4 | paste -sd '|')"; fi
# 2. la entrada en la consola, la primera vez (ponerla) y USUARIOS
if [ $c = 85 ] && hay $S "^ENTRAR: la contraseña de «anamaria», puesta$" && hay $S "^ENTRAR: entra «anamaria» (uid 1000, administrador), su casa /casa/anamaria$" \
   && hay $S "^USUARIOS: cuenta «luis» creada: uid 1001, su casa /casa/luis$" && hay $S "^USUARIOS: cuenta «carolinamaria» creada: uid 1002, su casa /casa/carolinamaria; sin contraseña" \
   && hay $S "^USUARIOS: 3 usuarios:" && grep -q '^anamaria:1000:1:Ana María:\$argon2id\$v=19\$m=65536,t=3,p=1\$[A-Za-z0-9+/]\{22\}\$[A-Za-z0-9+/]\{43\}$' "$E13/base1.txt" \
   && grep -q '^luis:1001:0:luis:\$argon2id\$v=19\$m=65536,t=3,p=1\$' "$E13/base1.txt" && grep -q '^carolinamaria:1002:0:Carolina:$' "$E13/base1.txt" \
   && mdir -b -i "$E13/c1.part" ::luis/Documentos > /dev/null 2>&1; then
  ok "[etapa 13] en la consola, ENTRAR: la administradora sin contraseña la pone (con ñ, €, @ y \\) y entra (uid 1000, HOME y la carpeta, /casa/anamaria); USUARIOS crea luis (1001) y carolinamaria (1002, sin contraseña) con la contraseña de ella; la base: Argon2id en PHC (m=65536, t=3, p=1, la sal de 16 y el hash de 32)"
else ko "[etapa 13] la entrada en la consola o USUARIOS no van (código $c): $(s13 $S | grep -E '^ENTRAR|^USUARIOS' | head -6 | paste -sd '|'); $(head -3 "$E13/base1.txt" | cut -c1-60 | paste -sd '|')"; fi
# 3. Argon2id: el vector de la RFC 9106
if hay $S "^USUARIOS: Argon2id (RFC 9106, 5.3): 0d640df58d78766c08c037a34a8b53c9d01ef0452d75b65eb52520e96b01e659: bien, el de la norma$"; then
  ok "[etapa 13] Argon2id (monocypher) en Hispa-64: el vector de la RFC 9106 (5.3: m=32, t=3, p=4, con secreto y datos), 0d640df5...6b01e659"
else ko "[etapa 13] Argon2id no da el vector de la RFC 9106: $(s13 $S | grep 'Argon2id' | head -1)"; fi
# 4. getuid y compañía (MUSUARIOS ids, como uid 0 con ADMIN)
m13=$(sed -n '/ADMIN MUSUARIOS ids/,/^MUSUARIOS: /p' <<< "$v13" | head -60)
if grep -q '^ADMIN: bien (anamaria, administrador): MUSUARIOS como uid 0$' <<< "$v13" && [ "$(grep -c '^MUSUARIOS: todo bien' <<< "$m13")" -ge 1 ] \
   && [ "$(sed -n '/^ADMIN: bien (anamaria, administrador): MUSUARIOS/,/^MUSUARIOS: /p' <<< "$v13" | grep -c '^  bien: ')" -ge 23 ] \
   && ! sed -n '/^ADMIN: bien (anamaria, administrador): MUSUARIOS/,/el hijo (1001)/p' <<< "$v13" | grep -q '^  MAL' \
   && grep -q '^  bien: el hijo (1001), todo bien$' <<< "$v13" && grep -q '^  bien: la llamada 600 (instalar) sin ser uid 0: EPERM$' <<< "$v13"; then
  ok "[etapa 13] MUSUARIOS ids (como uid 0, con ADMIN): getuid y compañía, el vector auxiliar (AT_UID...), /proc/self/status (Uid y Groups), setgroups, setresgid, setresuid, seteuid y setreuid con el guardado, EPERM sin ser 0, execve (lo guarda), kill a uid 0 (EPERM), las llamadas 600 y 601 (EPERM)"
else ko "[etapa 13] MUSUARIOS ids no sale bien: $(sed -n '/ADMIN MUSUARIOS ids/,$p' <<< "$v13" | grep -E '^  MAL|^MUSUARIOS|^ADMIN' | head -5 | paste -sd '|')"; fi
# [etapa 13, la revisión de seguridad] lo de MUSUARIOS ids al final, con
# hijos de uid 1001 y 1002: F1, F8, U2/F2, U1, F3 y F4; y ADMIN enseña la orden
s13seg=$(grep -c '^  bien: \[seguridad\] ' <<< "$v13"); s13mal=$(grep -c '^  MAL:  \[seguridad\] ' <<< "$v13")
if [ "$s13seg" -ge 8 ] && [ "$s13mal" = 0 ] && grep -q '^ADMIN: la orden entera: «MUSUARIOS ids»$' <<< "$v13" && grep -q '^  bien: \[seguridad\] F18: ' <<< "$v13"; then
  ok "[etapa 13] la seguridad (la revisión de Fable), como 1001 y 1002: el teclado y la pantalla (/dev/input/event0, /dev/fb0), EACCES (F1); /dev/energia de escribir, EACCES (F18, la 0.13.2); la hora, EPERM (F8); la memoria compartida con dueño (U2/F2); un enlace llamado ADMIN no da euid 0 (U1); SO_PEERCRED de verdad (F3); los sockets con ruta en la casa de otro, EACCES (F4); ADMIN enseña la orden entera (U3) ($s13seg de $s13seg)"
else ko "[etapa 13] la seguridad no sale bien ($s13seg bien, $s13mal mal): $(grep -E '\[seguridad\]|^ADMIN: la orden' <<< "$v13" | grep -v '^  bien' | head -5 | paste -sd '|')"; fi
# [0.15.1] la auditoría del 02/12/2026, CRÍTICOS 2 y 3 (MUSUARIOS ids): la
# terminal de un intérprete de uid 0, ni por setpgid y /dev/tty ni por
# TIOCSPGRP en un /dev/ptmx propio; y la de sshd (la abre uid 0 y la usa el
# usuario) sigue con el control de trabajos
s0151=$(grep -c '^  bien: \[seguridad\] 0\.15\.1: ' <<< "$v13")
if [ "$s0151" = 4 ]; then
  ok "[0.15.1] la terminal de otro: 1001 no entra en el grupo de un intérprete de uid 0 (setpgid, EPERM), no abre su /dev/tty, no lo pone delante con TIOCSPGRP (EPERM) y el de uid 0 sigue vivo; la terminal de sshd (de uid 0, la usa 1001): tcsetpgrp y /dev/tty, bien (4 de 4)"
else ko "[0.15.1] la terminal de otro no sale bien ($s0151 de 4): $(grep '0\.15\.1' <<< "$v13" | grep -v '^  bien' | head -3 | paste -sd '|')"; fi
# [0.15.1] la auditoría del 02/12/2026, CRÍTICO 1: UDP a un puerto cerrado con
# la cabecera de IP más larga (40 octetos de opciones), hecho a mano en el
# anfitrión (programas/red/opciones_ip.py) y metido por un «-net socket» en el
# concentrador de la red de usuario: el invitado contesta «puerto
# inalcanzable» con los 68 octetos y sigue vivo (contesta al eco y acaba bien)
P151=$(( ${PUERTO9:-17000} + 300 )); rm -f "$T/ip151.txt" "$T/ip151.py.txt"
printf 'PING -c 60 -i 500 10.0.2.2\n' > "$T/IP151.PRB"; cp "$T/IP151.PRB" "$T/RED.PRB"
python3 -I "$AQUI/programas/red/opciones_ip.py" "$((P151 + 1))" "$P151" 150 > "$T/ip151.py.txt" 2>&1 & ipy=$!
m151="$T/RED.PRB"; for f in "$T"/prog/PING; do m151="$m151,$f"; done
timeout 200 qemu-system-x86_64 -kernel "$T/HISPA64.BIN" -initrd "$m151" -append "apagar sinmusl" -display none -serial file:"$T/ip151.txt" \
  -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 \
  -net nic,model=e1000,macaddr=52:54:00:12:34:56 -net user -net socket,udp=127.0.0.1:$P151,localaddr=127.0.0.1:$((P151 + 1)) > /dev/null 2>&1; c151=$?
wait $ipy 2> /dev/null; rm -f "$T/RED.PRB"
# ([0.16.4] y los BAJOS n.º 3 y 4: los 4 orígenes falsos, tirados y contados
# como malos; a la difusión de la subred, ni eco ni «inalcanzable»)
malos151=$(serie "$T/ip151.txt" | grep -o '^Después de la red: .* \([0-9]*\) malos;' | tail -1 | grep -o '[0-9]* malos;' | grep -o '[0-9]*')
if grep -q '^OPCIONES_IP: bien' "$T/ip151.py.txt" && [ "$c151" = 85 ] && hay "$T/ip151.txt" "Programa «PING -c 60 -i 500 10.0.2.2»: acaba" && [ "${malos151:-0}" -ge 4 ]; then
  ok "[0.15.1] UDP con 40 octetos de opciones de IP a un puerto cerrado: $(sed 's/^OPCIONES_IP: bien (//; s/)$//' "$T/ip151.py.txt"); [0.16.4] $malos151 paquetes malos tirados (los orígenes falsos); el núcleo sigue y acaba bien (código $c151)"
else ko "[0.15.1] UDP con opciones de IP a un puerto cerrado, y [0.16.4] los orígenes falsos y la difusión (código $c151, ${malos151:-?} malos): $(tail -1 "$T/ip151.py.txt"); $(serie "$T/ip151.txt" | grep -aE 'MAL|xcepci|PING' | head -3 | paste -sd '|')"; fi
# 5. ADMIN con la contraseña mala: nada; INSTALAR sin ser administrador (la 600) y con ADMIN
if hay $S "^ADMIN: contraseña mala (de anamaria): no se hace nada$" && hay $S "^ADMIN: la contraseña no es esa: no se ha hecho nada.$" \
   && [ "$(grep -c '^ADMIN: bien (anamaria, administrador): MUSUARIOS como uid 0$' <<< "$v13")" = 2 ] \
   && hay $S "^INSTALAR: hace falta ser administrador: «ADMIN INSTALAR --lista»" && hay $S "^ADMIN: bien (anamaria, administrador): INSTALAR como uid 0$" \
   && hay $S "^nvme0: «"; then
  ok "[etapa 13] ADMIN: con la contraseña mala no hace nada (y espera 3 s); INSTALAR como usuario: la llamada 600, negada («$(s13 $S | grep '^INSTALAR: hace falta' | cut -c11- | cut -d'(' -f1)»); con ADMIN y la buena, como uid 0 («$(s13 $S | grep '^nvme0: «' | head -1 | cut -c1-50)»)"
else ko "[etapa 13] ADMIN o la llamada 600 no hacen lo que deben: $(s13 $S | grep -E '^ADMIN|^INSTALAR|^nvme0' | head -6 | paste -sd '|')"; fi
# 6. la casa de cada uno (MUSUARIOS casa: anamaria contra luis; luis, por ADMIN, contra anamaria)
n13=$(sed -n '/> MUSUARIOS casa - anamaria luis/,/^MUSUARIOS: /p' <<< "$v13")
n13b=$(sed -n '/^ADMIN: bien (anamaria, administrador): MUSUARIOS como uid 0$/,$p' <<< "$v13" | sed -n '/como 1001 (luis)/,/^MUSUARIOS: /p')
if grep -q '^MUSUARIOS: todo bien (' <<< "$n13" && ! grep -q '^  MAL' <<< "$n13" && grep -q 'por su nombre 8.3 (/casa/CAROLI~1/Documentos): EACCES$' <<< "$n13" \
   && grep -q '^MUSUARIOS: todo bien (' <<< "$n13b" && ! grep -q '^  MAL' <<< "$n13b" && grep -q 'leer /casa/anamaria/Documentos/carta.txt: EACCES$' <<< "$n13b"; then
  ok "[etapa 13] la casa de cada uno: la de otro, EACCES (abrir, listar, cd, crear, borrar, renombrar, stat de dentro; en mayúsculas, por «..», por un enlace de /tmp, con openat y por su nombre 8.3); se ve (stat: su uid, 0700); la propia, todo (0600, suya); /casa y /casa/firmware se leen y no se escriben; /casa/.hispa, nada; un enlace en «/», no ($(grep -o 'todo bien ([0-9]* pruebas)' <<< "$n13") y $(grep -o 'todo bien ([0-9]* pruebas)' <<< "$n13b" | tail -1))"
else ko "[etapa 13] la casa de cada uno no está bien guardada: $(grep '^  MAL' <<< "$n13$n13b" | head -4 | paste -sd '|') $(grep '^MUSUARIOS' <<< "$n13$n13b" | paste -sd '|')"; fi
# 7. otra vez (sin «usuarios»: la base ya está): luis, con una contraseña mala y con la buena; su casa y la de otra; ADMIN lee la suya
mb13 "$E13/t2.txt" "casa=nvme0p1 ordenes apagar sinpruebas sinred" "$D13"
S=$E13/t2.txt
espera13 $S "^Usuario: " 150 && sleep 0.5 && tec13 $S 'luis{intro}'
pide13 $S "^Contraseña: " "" 'Luis-1235{intro}'
espera13 $S "^Usuario: " 60 2 && sleep 0.5 && tec13 $S 'luis{intro}'
pide13 $S "^Contraseña: " "" 'Luis-1234{intro}' 2
P13="^/casa/luis> "
espera13 $S "$P13" 60 1 && tec13 $S 'eco carta de luis > Documentos/carta.txt{intro}{indicador}MUSUARIOS casa - luis anamaria{intro}{indicador}listar /casa/anamaria{intro}{indicador}'
espera13 $S "$P13" 60 4 && pide13 $S "La contraseña de Ana María:" 'ADMIN MUSUARIOS raiz luis{intro}' "$PW13{intro}"
espera13 $S "$P13" 60 5 && tec13 $S 'salir{intro}'
fin13 60; c=$?
v13=$(s13 $S)
n13=$(sed -n '/> MUSUARIOS casa - luis anamaria/,/^MUSUARIOS: /p' <<< "$v13")
if [ $c = 85 ] && grep -q '^ENTRAR: usuario o contraseña mala (1 seguida)$' <<< "$v13" && grep -q '^ENTRAR: entra «luis» (uid 1001), su casa /casa/luis$' <<< "$v13" \
   && grep -q '^MUSUARIOS: todo bien (' <<< "$n13" && ! grep -q '^  MAL' <<< "$n13" && grep -A3 '^/casa/luis> listar /casa/anamaria' <<< "$v13" | grep -q 'no hay permiso' \
   && grep -q '^ADMIN: bien (anamaria, administrador): MUSUARIOS como uid 0$' <<< "$v13" && grep -q '^  bien: uid 0 lee /casa/luis/Documentos/carta.txt (' <<< "$v13" \
   && grep -q '^  bien: uid 0 lee /casa/.hispa/usuarios$' <<< "$v13"; then
  ok "[etapa 13] la entrada de luis (no administrador): con la contraseña mala, «usuario o contraseña mala» (y 2 s); con la buena, uid 1001 en /casa/luis; la casa de ella, EACCES ($(grep -o 'todo bien ([0-9]* pruebas)' <<< "$n13"); «listar», no hay permiso); con ADMIN y la contraseña de una administradora, uid 0 lee la suya y la base"
else ko "[etapa 13] la entrada de luis no va (código $c): $(grep -E '^ENTRAR|^ADMIN|^  MAL|^MUSUARIOS' <<< "$v13" | head -6 | paste -sd '|')"; fi
# 8. una casa de antes sin «nombre=» («usuario»), con un corte de luz a mitad de pasarla
D13B=$E13/casa2.img; hazcasa13 "$D13B"
mb13 "$E13/t3.txt" "casa=nvme0p1 usuarios prueba=cortemigra ordenes sinpruebas sinred" "$D13B"
cortado13=0
espera13 "$E13/t3.txt" "^Casa: prueba de la migración: cortada a medias" 150 && sleep 1 && kill -9 $Q13 && cortado13=1
wait $Q13 2> /dev/null
saca13 "$D13B" "$E13/c3.part"
medias13=$( { mtype -i "$E13/c3.part" ::.hispa/migra > /dev/null 2>&1 && echo marca; } ; mdir -b -i "$E13/c3.part" ::usuario 2> /dev/null | wc -l; mdir -b -i "$E13/c3.part" :: 2> /dev/null | wc -l)
mb13 "$E13/t4.txt" "casa=nvme0p1 ordenes apagar sinpruebas sinred" "$D13B"
espera13 "$E13/t4.txt" "^Usuario: " 150 && sleep 0.5 && tec13 "$E13/t4.txt" '{ctrl-d}'
fin13 60; c=$?
saca13 "$D13B" "$E13/c4.part"
if [ $cortado13 = 1 ] && [ "$(head -1 <<< "$medias13")" = marca ] && hay "$E13/t4.txt" "^Casa: la casa de antes es ahora la de «usuario» (/casa/usuario: [0-9] cosas movidas, acabando la que se cortó), administrador" \
   && hay "$E13/t4.txt" "^Casa: la última vez no se apagó bien" && hay "$E13/t4.txt" "^Usuarios: 1 en /casa/.hispa/usuarios" \
   && [ "$(mtype -i "$E13/c4.part" ::usuario/Documentos/carta.txt 2> /dev/null)" = "Querida Ana: la carta de la casa de antes." ] \
   && mtype -i "$E13/c4.part" ::usuario/Descargas/bajado.txt > /dev/null 2>&1 && mtype -i "$E13/c4.part" ::usuario/.config/navegador/marcadores.txt > /dev/null 2>&1 \
   && mtype -i "$E13/c4.part" ::.hispa/usuarios 2> /dev/null | grep -q '^usuario:1000:1:usuario:$' && ! mtype -i "$E13/c4.part" ::.hispa/migra > /dev/null 2>&1 \
   && [ "$(mdir -b -i "$E13/c4.part" :: 2> /dev/null | sed 's|/$||; s|.*/||' | sort | paste -sd ' ')" = ".hispa firmware usuario" ] && fsck13 "$D13B"; then
  ok "[etapa 13] una casa de antes sin «nombre=» pasa a «usuario»; con un corte de luz a mitad (QEMU matado con kill -9 después de mover lo primero: la marca y $(sed -n 2p <<< "$medias13") en /casa/usuario), al arrancar se acaba sola («acabando la que se cortó»): todo en /casa/usuario, la base, sin la marca; fsck.fat, bien"
else ko "[etapa 13] el corte a mitad de pasar la casa no acaba bien (cortado $cortado13, $(paste -sd ' ' <<< "$medias13"), código $c): $(s13 "$E13/t4.txt" | grep -E '^Casa|^Usuarios' | tail -4 | paste -sd '|'); $(mdir -b -i "$E13/c4.part" :: 2> /dev/null | paste -sd ' '); $(tail -2 "$E13/fsck.txt" 2> /dev/null | paste -sd ' ')"; fi
# 9. el escritorio (UEFI) con la pantalla de entrada, con la casa de 1 (tres cuentas)
P13D=${P12:-$T/prog}
PROGS_DE=$P13D "$AQUI/imagen.sh" "$E13/u" prueba "escritorio sinpruebas sinred casa=nvme0p1" > "$E13/img.txt" 2>&1 || ko "[etapa 13] imagen.sh no hace la imagen: $(tail -2 "$E13/img.txt" | paste -sd ' ')"
cp $OVMF_V "$E13/vars.fd"
S=$E13/d1.txt; QM13=$E13/qmp.sock; rm -f "$S" "$E13/mon.sock" "$QM13" "$E13"/d-*.ppm
# ([0.13.0, U2] y un NVMe vacío de 4 GB, para llegar a la confirmación de INSTALAR)
rm -f "$E13/vacio.img"; truncate -s 4G "$E13/vacio.img"
# shellcheck disable=SC2086
qemu-system-x86_64 $KV13 -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$E13/vars.fd" \
  -drive file="$E13/u/hispa64.img",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
  -drive file="$D13",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa13 \
  -drive file="$E13/vacio.img",if=none,id=n1,format=raw -device nvme,drive=n1,serial=vacio13 \
  -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S" \
  -monitor unix:"$E13/mon.sock",server,nowait -qmp unix:"$QM13",server,nowait $DBG -no-reboot -nic none > /dev/null 2>&1 &
Q13=$!
raton13() {   # X Y [clic]: la tableta en (X, Y) de la pantalla de 1280 x 800, y un clic
  python3 -I - "$QM13" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
if len(sys.argv) > 4:
    time.sleep(0.15)
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
  sleep 0.4
}
foto13() { python3 -I "$AQUI/pantallazo.py" foto "$E13/mon.sock" "$E13/d-$1.ppm" 2> /dev/null; }
teclas13() { python3 -I "$AQUI/programas/teclas.py" "$E13/mon.sock" "$1" 2> /dev/null; sleep 0.3; }
bien13=0
# (sin «$»: en la serie, el «Escudo: ...» de ESCUDOD, que arranca a la vez, a veces
# sale pegado detrás, antes del salto de línea; la batería de la 0.15.2 lo vio una vez)
if espera13 $S "^VENTANAS: pantalla de entrada: 3 cuentas" 150; then
  sleep 2; foto13 entrada
  teclas13 'Clave-mala{intro}'; espera13 $S "^VENTANAS: contraseña mala para «anamaria»$" 30; sleep 2.5
  teclas13 "$PW13{intro}"
  espera13 $S "^VENTANAS: entra «anamaria» (uid 1000, administrador), su casa /casa/anamaria$" 30 && sleep 1 \
    && raton13 50 783 clic && espera13 $S "^VENTANAS: menú Inicio: «Hispa-64\( · Ana María\)\?»$" 10 && sleep 1 && foto13 inicio \
    && raton13 $(xy_inicio $S NOTAS) clic && espera13 $S "^VENTANAS: arranca /NOTAS (proceso [0-9]*, como «anamaria», uid 1000)" 20 && espera13 $S "ventana nueva «Notas" 30 \
    && sleep 1 && raton13 50 783 clic && espera13 $S "^VENTANAS: menú Inicio abierto" 10 2 && sleep 0.5 && raton13 $(xy_inicio $S "Cerrar la sesión") clic \
    && espera13 $S "^VENTANAS: sesión cerrada («anamaria»)$" 20 && espera13 $S "^VENTANAS: los programas de «anamaria» que quedaban: \(acabados\|ninguno\)$" 10 && espera13 $S "^VENTANAS: pantalla de entrada: 3 cuentas" 10 2 && sleep 1 \
    && teclas13 '{abajo}{abajo}' && sleep 0.5 && foto13 nueva && teclas13 'Caro-ñ1{intro}' && sleep 0.3 && teclas13 'Caro-ñ1{intro}' \
    && espera13 $S "^VENTANAS: la contraseña de «carolinamaria», puesta$" 30 && espera13 $S "^VENTANAS: entra «carolinamaria» (uid 1002), su casa /casa/carolinamaria$" 10 \
    && sleep 1 && raton13 50 783 clic && espera13 $S "^VENTANAS: menú Inicio abierto" 10 3 && sleep 0.5 \
    && read -r x13 y13 <<< "$(xy_sistema $S)" && raton13 "${x13:-130}" "${y13:-532}" clic \
    && espera13 $S "^VENTANAS: como administrador: pide la contraseña de «anamaria» para /INSTALAR=--ventana$" 20 \
    && sleep 1 && foto13 admin && teclas13 'mala{intro}' && espera13 $S "^VENTANAS: como administrador: contraseña mala (de «anamaria»): no se hace nada$" 30 \
    && sleep 3.5 && teclas13 '{esc}' && espera13 $S "^VENTANAS: como administrador: no (Esc)$" 10 \
    && sleep 1 && raton13 50 783 clic && sleep 0.5 && raton13 "${x13:-130}" "${y13:-532}" clic && espera13 $S "^VENTANAS: como administrador: pide la contraseña de «anamaria»" 30 2 \
    && sleep 1 && teclas13 "$PW13{intro}" && espera13 $S "^VENTANAS: como administrador: bien («anamaria»): /INSTALAR=--ventana como uid 0$" 30 \
    && espera13 $S "^VENTANAS: arranca /INSTALAR (proceso [0-9]*, como uid 0)$" 10 \
    && espera13 $S "^INSTALAR: elegir: ¿En qué disco" 30 && sleep 1 && foto13 instalar && teclas13 '1{intro}' \
    && espera13 $S "^INSTALAR: elegir: ¿Qué se hace" 20 && sleep 1 && teclas13 '1{intro}' \
    && espera13 $S "^INSTALAR: pregunta: Para seguir" 20 && sleep 1 && teclas13 'BORRAR{intro}' \
    && espera13 $S "^INSTALAR: pide la contraseña de un administrador a VENTANAS: borrar todo el disco nvme1 " 20 \
    && espera13 $S "^VENTANAS: confirmar como administrador: pide la contraseña de «anamaria» (proceso [0-9]* va a borrar todo el disco nvme1 " 20 \
    && sleep 1 && foto13 confirma && teclas13 '{esc}' && espera13 $S "^VENTANAS: confirmar como administrador: no (proceso [0-9]*)$" 10 \
    && espera13 $S "^INSTALAR: sin la contraseña de un administrador: nada tocado$" 10 \
    && ! hay $S "INSTALAR: hace falta ser administrador" && [ "$(head -c 4194304 "$E13/vacio.img" | tr -d '\0' | wc -c)" = 0 ] && bien13=1
fi
sleep 1; python3 -I "$AQUI/pantallazo.py" orden "$E13/mon.sock" system_powerdown 2> /dev/null
fin13 60; c=$?
read -r e13a <<< "$(python3 -I "$AQUI/pantallazo.py" cuenta "$E13/d-entrada.ppm" 420 200 440 400 F4F5F7 2> /dev/null)"
if [ $bien13 = 1 ] && [ "${e13a:-0}" -gt 50000 ]; then
  ok "[etapa 13] el escritorio con cuentas (UEFI): la pantalla de entrada (3; $e13a puntos de su caja); la contraseña mala, no (y 2 s); la buena (con ñ, €, @ y \\, la de la consola), entra; la cabecera del menú Inicio (con su nombre, si cabe al lado de «Instalar…» y «Suspender»); NOTAS como ella (uid 1000); «Cerrar la sesión» (y lo que le quedaba, acabado con kill(-1) como ella: U4), la entrada otra vez; carolinamaria pone su primera contraseña y entra; «Instalar…»: la contraseña de la administradora la pide VENTANAS en su pantalla (no pasa por la memoria de las ventanas: U2); la mala, nada; Esc, nada; la buena, INSTALAR como uid 0 (ve los discos: la llamada 600); [0.13.0, U2] con «BORRAR» escrito en su ventana, la contraseña otra vez, en la pantalla de VENTANAS (por el tubo que solo tiene VENTANAS); Esc: nada tocado"
else ko "[etapa 13] el escritorio con cuentas no va (código $c, $bien13, caja $e13a): $(s13 $S | grep -E '^VENTANAS: (pantalla|entra|contraseña|menú Inicio:|arranca|sesión|la contraseña)|^ADMIN|^INSTALAR: (elegir|pregunta|pide|sin la)|^VENTANAS: confirmar|parado' | tail -6 | paste -sd '|')"; fi
rm -f "$D13" "$D13B" "$E13"/*.part "$E13/u/hispa64.img" "$E13/u/hispa64.vdi" "$E13/vacio.img"
# [estable] (docs/64/HISPA-64.md, sección 37) la ligereza y el aguante, con
# aguante/aguante.py, por UEFI con KVM, 2 GB y 4 procesadores, con el núcleo
# con «estado=5» (Estado64: la memoria, el montón, los procesos, los hilos,
# los descriptores y el reposo de cada procesador, por el puerto serie):
#  - medir: el escritorio de cada día («rapido»), en reposo (el ocioso de
#    Hispa-64, del 98 % o más; VENTANAS ya no da 100 vueltas por segundo:
#    los cambios de hilo, pocos), con Pluma y Cuentas, y con el Navegador en
#    una página pesada que da el anfitrión (por la red de QEMU);
#  - U2: un programa (MVENTANAS) no ve nada de la ventana de otro (NOTAS);
#  - soak, unos minutos (AGUANTE_MIN, 8 si no se dice; el largo, aparte:
#    aguante/aguante.sh): Pluma, Cuentas y el Navegador abiertos y cerrados,
#    la consola (SONAR, CURL, PING) y el escritorio otra vez, suspender y
#    reanudar: sin fugas del núcleo ni de los programas (la memoria, el montón,
#    los hilos, los descriptores...), nada colgado y la hora en su sitio.
if [ -c /dev/kvm ] && [ -x "$T/progweb/NAVEGADOR" ] && [ -x "$T/prog/PLUMA" ] && [ -x "$T/prog/MVENTANAS" ] && [ -f $OVMF_C ]; then
  rm -rf "$T/pagu" && mkdir -p "$T/pagu"
  for f in VENTANAS ORDENES NOTAS PLUMA CUENTAS REDWIFI MVENTANAS SONAR INICIO.WAV APAGAR.WAV AVISO.WAV ERROR.WAV CURL PING DEJAVU.TTF ACPICA64.BIN ld-musl-x86_64.so.1 libstdc++.so.6 libgcc_s.so.1; do
    [ -e "$T/prog/$f" ] && ln -f "$T/prog/$f" "$T/pagu/$f"
  done
  for f in NAVEGADOR MWEB Hub WebContent RequestServer ImageDecoder Compositor SystemProbe; do ln -f "$T/progweb/$f" "$T/pagu/$f"; done
  for f in "$T"/progweb/lib*.so*; do ln -f "$f" "$T/pagu/"; done
  if WEB=1 PROGS_DE="$T/pagu" "$AQUI/imagen.sh" "$T/uefi-agu" prueba "escritorio rapido" > "$T/img-agu.txt" 2>&1; then
    # [0.14.1] (sección 53) el botón de encendido apaga el escritorio A LA PRIMERA: seis
    # arranques (2 procesadores, KVM) y, con el escritorio en marcha, un solo
    # «system_powerdown», al cabo de un rato distinto cada vez y con la orden
    # confirmada por el monitor (pantallazo.py orden: lo de «1 de cada 4-6 veces no se
    # apaga con el primer botón» era la orden, que QEMU perdía cuando el guion cerraba
    # el socket nada más mandarla); QEMU tiene que acabar en 20 s las seis veces
    bt_bien=0; bt_mal=""
    for i in 1 2 3 4 5 6; do
      rm -f "$T/bt.txt" "$T/bt.sock"; cp $OVMF_V "$T/varsbt.fd"
      timeout 300 qemu-system-x86_64 -enable-kvm -cpu host -machine q35 -m 1024 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$T/varsbt.fd" \
        -drive file="$T/uefi-agu/hispa64.img",format=raw,if=none,id=b0,snapshot=on -device ide-hd,drive=b0,bus=ide.0 -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 \
        -display none -serial file:"$T/bt.txt" -monitor unix:"$T/bt.sock",server,nowait -no-reboot -nic none > /dev/null 2>&1 &
      q=$!
      for _ in $(seq 1 900); do grep -aq "^VENTANAS: en marcha" "$T/bt.txt" 2> /dev/null && break; kill -0 $q 2> /dev/null || break; sleep 0.2; done
      sleep "$((i % 4)).$((i * 3 % 10))"
      python3 -I "$AQUI/pantallazo.py" orden "$T/bt.sock" system_powerdown 2> /dev/null
      for _ in $(seq 1 100); do kill -0 $q 2> /dev/null || break; sleep 0.2; done
      if kill -0 $q 2> /dev/null; then bt_mal="$bt_mal $i"; kill $q 2> /dev/null; else bt_bien=$((bt_bien + 1)); fi
      wait $q 2> /dev/null
    done
    if [ $bt_bien = 6 ] && hay "$T/bt.txt" "^Se apaga el equipo.$"; then
      ok "[0.14.1] el botón de encendido apaga el escritorio a la primera: 6 de 6 arranques (UEFI, KVM, 2 procesadores; un solo system_powerdown, confirmado por el monitor; «Se apaga el equipo», la casa cerrada y \\_S5 en menos de 20 s)"
    else ko "[0.14.1] el botón de encendido no apaga el escritorio a la primera: $bt_bien de 6 (mal:$bt_mal): $(serie "$T/bt.txt" | tail -2 | cut -c1-150 | paste -sd '|')"; fi
    AG="python3 -I $AQUI/aguante/aguante.py"
    $AG medir "$T/uefi-agu/hispa64.img" "$T/agu-m" --mem 2048 --smp 4 --linea rapido > "$T/agu-m.txt" 2>&1
    am=$(grep -o '^MEDIDA .*' "$T/agu-m.txt" | sed 's/^MEDIDA //')
    av() { python3 -I -c "import json,sys;m=json.loads(sys.argv[1]);print(eval(sys.argv[2], {}, m))" "$am" "$1" 2> /dev/null; }
    if [ "$(av "bien")" = True ] && [ "$(av "reposo['ocioso_pct'] >= 98")" = True ] && [ "$(av "reposo['cambios_s'] < 200")" = True ]; then
      ok "[estable] medir (UEFI, KVM, 2 GB, 4 procesadores, «rapido»): el escritorio a los $(av escritorio_s) s de encender ($(av nucleo_a_escritorio_s) s desde el núcleo); en reposo, $(av usada_reposo_mb) MB usados, el ocioso de Hispa-64 al $(av "reposo['ocioso_pct']") %, $(av "reposo['cambios_s']") cambios de hilo por segundo y QEMU al $(av "reposo['qemu_pct']") % en el anfitrión; con Pluma y Cuentas, $(av usada_oficina_mb) MB; con el Navegador en la página pesada, $(av usada_navegador_mb) MB (cargada en $(av pesada_s) s)"
    else ko "[estable] medir no sale como debe: $(av "fallo" 2> /dev/null) $(head -c 600 <<< "$am")"; fi
    $AG u2 "$T/uefi-agu/hispa64.img" "$T/agu-u2" --linea rapido > "$T/agu-u2.txt" 2>&1
    if grep -q '^U2 bien ' "$T/agu-u2.txt"; then
      ok "[estable, U2] un programa no ve la ventana de otro: NOTAS, por su socket y su bloque (hv.h); MVENTANAS, nada en los huecos del bloque común ni los búferes de los demás por su nombre"
    else ko "[estable, U2] MVENTANAS ve algo de otro o no sale: $(tail -1 "$T/agu-u2.txt" | cut -c1-400)"; fi
    # (suspendiendo otra vez: el 8042 se repone al volver de S3: sección 37, «Lo que quedaba, hecho»;
    # y 9 vueltas al menos: en un equipo rápido, en 8 minutos no hay cuatro después de la de la consola
    # y el juicio contaba como fuga el escritorio que pasa a ser hijo del intérprete)
    $AG soak "$T/uefi-agu/hispa64.img" "$T/agu-s" --mem 2048 --smp 4 --linea rapido --minutos "${AGUANTE_MIN:-8}" --vueltas 9 > "$T/agu-s.txt" 2>&1
    if grep -q '^AGUANTE bien ' "$T/agu-s.txt"; then
      ok "[estable] aguante, ${AGUANTE_MIN:-8} minutos: $(grep -o '^AGUANTE bien .*' "$T/agu-s.txt" | sed 's/^AGUANTE bien //' | cut -c1-500)"
    else ko "[estable] aguante: $(grep -E '^AGUANTE|MAL' "$T/agu-s.txt" | tail -4 | cut -c1-300 | paste -sd '|')"; fi
  else ko "[estable] imagen.sh no hace la imagen del aguante: $(tail -2 "$T/img-agu.txt" | paste -sd ' ')"; fi
fi
# ---- [h64-archivos] ARCHIVOS y AJUSTES: en Linux (con ASan y UBSan) y en el escritorio ----
if "$AQUI/programas/equipo/pruebas_anfitrion.sh" "$T/equipo-anf" > "$T/equipo-anf.txt" 2>&1; then
  ok "[h64-archivos] ARCHIVOS y AJUSTES en Linux, con ASan y UBSan (la ventana de mentira con su guion; las capturas en $T/equipo-anf/capturas): $(tail -1 "$T/equipo-anf.txt")"
else ko "[h64-archivos] ARCHIVOS y AJUSTES en Linux: $(grep 'MAL' "$T/equipo-anf.txt" | head -4 | cut -c1-200 | paste -sd '|')"; fi
. "$AQUI/pruebas_archivos.sh"
# [h64-terminal] el Terminal, las terminales virtuales, la captura de pantalla y
# las notificaciones (docs/64/HISPA-64.md, «El Terminal...»): en el anfitrión
# (programas/terminal/pruebas_terminal.sh, con ASan y UBSan) y en QEMU con el
# escritorio, en claro y en oscuro (capturas_terminal.sh: las capturas, en $T/terminal-cap)
if nice bash "$AQUI/programas/terminal/pruebas_terminal.sh" "$T/terminal-anf" > "$T/terminal-anf.txt" 2>&1; then
  ok "[h64-terminal] en el anfitrión: $(tail -1 "$T/terminal-anf.txt" | sed 's/^== //') (vt64, MPTY en Linux, el TERMINAL en claro y oscuro, los avisos)"
else ko "[h64-terminal] en el anfitrión: $(grep 'MAL' "$T/terminal-anf.txt" | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/terminal-anf.txt")"; fi
if [ -x "$T/prog/TERMINAL" ] && nice bash "$AQUI/capturas_terminal.sh" "$T/prog" "$T/terminal-cap" > "$T/terminal-qemu.txt" 2>&1; then
  ok "[h64-terminal] en QEMU: $(tail -1 "$T/terminal-qemu.txt" | sed 's/^== //') (el teclado español por el Terminal hasta AVISA, pestañas, buscar, Impr Pant, Alt+Impr Pant, una zona, la lista de los avisos; claro y oscuro)"
else ko "[h64-terminal] en QEMU: $(grep 'MAL' "$T/terminal-qemu.txt" 2> /dev/null | head -3 | cut -c1-200 | paste -sd '|'); $(tail -1 "$T/terminal-qemu.txt" 2> /dev/null)"; fi
# ---- [multimedia] el Mirador, Pintura y el Reproductor (docs/64/HISPA-64.md, «La multimedia de Hispa-64») ----
if [ "${SIN_MULTIMEDIA:-0}" != 1 ]; then
  MMT=$T/multimedia; rm -rf "$MMT"; mkdir -p "$MMT"
  if nice "$AQUI/programas/multimedia/pruebas.sh" "$MMT/anf" > "$MMT/anf.txt" 2>&1; then
    ok "[multimedia] en el anfitrión (ASan y UBSan): $(grep '^== ' "$MMT/anf.txt" | grep -v 'en el anfitrión' | sed 's/^== //' | paste -sd ';' | sed 's/;/; /g')"
  else ko "[multimedia] en el anfitrión: $(grep 'MAL\|^== ' "$MMT/anf.txt" | head -6 | cut -c1-160 | paste -sd '|')"; fi
  if nice "$AQUI/prueba_multimedia.sh" "$MMT/h64" > "$MMT/h64.txt" 2>&1; then
    ok "[multimedia] en Hispa-64 (UEFI, 4 procesadores$([ -w /dev/kvm ] && echo ", KVM")): $(grep '  bien:' "$MMT/h64.txt" | sed 's/^  bien: //' | cut -c1-170 | paste -sd ';' | sed 's/;/; /g')"
  else ko "[multimedia] en Hispa-64: $(grep 'MAL' "$MMT/h64.txt" | head -4 | cut -c1-200 | paste -sd '|')"; fi
fi

# ---- [tanda 7] la seguridad y la red privada (docs/64/HISPA-64.md, sección 45) ----
# Cada una, su guion (programas/seguridad/pruebas): sus líneas «bien» y «MAL»
# cuentan aquí. En QEMU (pruebas_seguridad.sh): MSEG tun, cortafuegos y escudo
# (lo del núcleo: /dev/net/tun, /dev/cortafuegos, /dev/escudo); el cortafuegos
# por la e1000 (UDP de fuera sin pedirlo, no; con su regla, sí; DESCARGA, NTP y
# el eco con él encendido); WireGuard contra el del núcleo Linux y Tailscale
# contra Headscale (con root, ip netns, wg y tailscaled; si no, se dice y se
# salta). En el anfitrión: SEGURIDAD (sus capturas en claro y oscuro y el
# contraste), el Escudo y SSH (contra OpenSSH, y SSHD dentro de Hispa-64).
t7() {   # NOMBRE ORDEN...
  local n=$1 l; shift
  while IFS= read -r l; do
    case "$l" in
      "  bien: "*) ok "[tanda 7] $n: ${l#  bien: }" ;;
      "  MAL:  "*) ko "[tanda 7] $n: ${l#  MAL:  }" ;;
    esac
  done < <(nice "$@" 2>&1)
}
SEGP=$AQUI/programas/seguridad/pruebas
t7 seguridad bash "$SEGP/pruebas_seguridad.sh" "$T"
t7 SEGURIDAD bash "$SEGP/capturas_seguridad.sh" "$T/capseg"
t7 Escudo bash "$SEGP/escudo.sh" "$T/escudo"
t7 Escudo bash "$SEGP/escudo_qemu.sh" "$T/escudoq" "$T"
t7 SSH env HISPA64="$T" bash "$SEGP/ssh.sh" "$T/ssh"
# ---- [servidor] Hispa-Servidor, fase 0 (docs/64/SERVIDOR.md) ----
# programas/servidor/pruebas/pruebas_servidor.sh: el gestor de servicios en el
# anfitrión; ML-KEM y SSH poscuántico contra OpenSSH; y Hispa-64 con
# «servidor» en QEMU (los servicios, el cortafuegos de serie, la hora por la
# red, SYN cookies, --recupera, los vetos y apagar en orden)
while IFS= read -r l; do
  case "$l" in
    "  bien: "*) ok "[servidor] ${l#  bien: }" ;;
    "  MAL:  "*) ko "[servidor] ${l#  MAL:  }" ;;
  esac
done < <(nice bash "$AQUI/programas/servidor/pruebas/pruebas_servidor.sh" "$T" 2>&1)
# ---- [juegos] los juegos (docs/64/HISPA-64.md, «Los juegos») ----
# La imagen con el paquete «juegos» (JUEGOS=1: SDL 2, las consolas, los
# juegos; y, en la de las pruebas, MSDL, MJUEGOS, los guiones y la ROM FALSA
# de Hispa-Spectrum) por UEFI, 4 procesadores (con KVM si lo hay), intel-hda
# grabando; en el escritorio, MJUEGOS, uno tras otro:
#   MSDL: los drivers de SDL (vídeo, sonido y mandos), el renderer por
#   software, un mando simulado como GameController (y que se va), el
#   teclado (las teclas del monitor de QEMU: pulsadas, soltadas y el texto
#   con la ñ), los cuadros por segundo en la ventana y a pantalla completa
#   (el pantallazo: sin la barra) y el la de 440 Hz sin cortes (oyejuegos.py);
#   Hispa-Nes, Hispa-System e Hispa-Spectrum con su guion: lo que dibujan, las
#   mismas sumas que las consolas en el anfitrión (nes_nativo, sms_nativo y
#   zx_nativo con el mismo guion); Hispa-Nes pasa a pantalla completa (F11)
#   a mitad (el pantallazo: la imagen x3 centrada, sin la barra);
#   SERPIENTE y LADRILLOS (a pantalla completa) jugando solos;
#   MANDOS («Configurar mando») con un mando simulado (MINYECTA hace lo que
#   pide el asistente): los 26 controles, MANDOS.INI y el núcleo.
J=$T/juegos; rm -rf "$J"; mkdir -p "$J/host"
if JUEGOS=1 "$AQUI/imagen.sh" "$J/img" prueba "apagar sinpruebas sincasa ordenes mandosim escritorio juego=MJUEGOS" > "$J/img.txt" 2>&1; then
  KO=$C/nucleo32/consolas; JO=$(dirname "$C")/build/juegos-obj
  gcc -std=gnu11 -O2 -w -o "$J/host/nes_nativo" "$KO/prueba/nes_nativo.c" "$KO/nes.c" \
    && gcc -std=gnu11 -O2 -w -o "$J/host/sms_nativo" "$KO/prueba/sms_nativo.c" "$KO/sms.c" "$KO/z80.c" "$KO/psg.c" \
    && gcc -std=gnu11 -O2 -w -o "$J/host/zx_nativo" "$KO/prueba/zx_nativo.c" "$KO/zx.c" "$KO/z80.c" "$KO/ay.c"
  # las sumas del anfitrión: «CONSOLA CUADRO SUMA» (la de los números de color de cada punto, como la de frontal_sdl.c)
  crc_pgm() { python3 -I -c 'import sys,zlib; d=open(sys.argv[1],"rb").read(); c=[];i=0
while len(c)<4:
  while d[i:i+1].isspace(): i+=1
  j=i
  while not d[j:j+1].isspace(): j+=1
  c.append(d[i:j]); i=j
print("%08X" % (zlib.crc32(d[i+1:]) & 0xFFFFFFFF))' "$1"; }
  # (los cartuchos, hechos aquí otra vez: los de la imagen van dentro de HISPA64.PAQ)
  RZ=$(dirname "$C")
  python3 -I "$RZ/tools/asm6502.py" "$RZ/nes/hispa1/hispa1.s" "$J/host/HISPA1.NES" > /dev/null
  python3 -I "$RZ/tools/asmz80.py" "$RZ/sms/buzo/buzo.s" "$J/host/BUZO.SMS" > /dev/null
  python3 -I "$RZ/tools/asmz80.py" "$KO/prueba/zx_rom.s" "$J/host/48.ROM" > /dev/null
  python3 -I "$RZ/tools/asmz80.py" "$KO/prueba/zx_prueba48.s" "$J/host/zx48.bin" > /dev/null
  python3 -I "$KO/prueba/zx_haz.py" "$J/host/zx48.bin" 48 "$J/host/PRUEBA48.Z80" > /dev/null
  : > "$J/esperadas.txt"
  for n in $(cat "$JO/nes.sumas"); do head -c "$n" "$JO/nes.bin" > "$J/host/g.bin"; "$J/host/nes_nativo" "$J/host/HISPA1.NES" "$n" "$J/host/x.pgm" "$J/host/g.bin" > /dev/null 2>&1; echo "HISPANES: cuadro $n suma $(crc_pgm "$J/host/x.pgm")" >> "$J/esperadas.txt"; done
  for n in $(cat "$JO/sms.sumas"); do head -c "$n" "$JO/sms.bin" > "$J/host/g.bin"; "$J/host/sms_nativo" "$J/host/BUZO.SMS" "$n" "$J/host/x.pgm" "$J/host/g.bin" > /dev/null 2>&1; echo "HISPASMS: cuadro $n suma $(crc_pgm "$J/host/x.pgm")" >> "$J/esperadas.txt"; done
  for n in $(cat "$JO/zx.sumas"); do head -c "$n" "$JO/zx.bin" > "$J/host/g.bin"; ZX_ROM48="$J/host/48.ROM" "$J/host/zx_nativo" "$J/host/PRUEBA48.Z80" "$n" "$J/host/x.pgm" "$J/host/g.bin" > /dev/null 2>&1; echo "HISPAZX: cuadro $n suma $(crc_pgm "$J/host/x.pgm")" >> "$J/esperadas.txt"; done
  SJ=$J/serie.txt; cp $OVMF_V "$J/vars.fd"
  # shellcheck disable=SC2086
  timeout 400 qemu-system-x86_64 -machine q35 -m 1024 -smp 4 $KVMS -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$J/vars.fd" -drive file="$J/img/hispa64.img",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -audiodev wav,id=snd0,path="$J/son.wav",out.frequency=48000 -device intel-hda -device hda-output,audiodev=snd0 \
    -display none -serial file:"$SJ" -monitor unix:"$J/mon.sock",server,nowait $DBG -no-reboot -nic none > /dev/null 2>&1 &
  qj=$!
  esperaj() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SJ" | grep -q "$1" && return 0; kill -0 $qj 2> /dev/null || return 1; sleep 0.2; done; return 1; }
  fotoj() { python3 -I "$AQUI/pantallazo.py" foto "$J/mon.sock" "$J/$1.ppm" 2> /dev/null; }
  bienj=1
  pasoj() { if ! esperaj "$1" "$2"; then bienj=0; echo "  ([juegos] no llega «$1»)"; fi; }
  pasoj "^MSDL: a pantalla completa$" 200 && sleep 2 && fotoj msdl
  pasoj "^MSDL: teclas, ahora$" 60 && sleep 1 && python3 -I "$AQUI/programas/teclas.py" "$J/mon.sock" 'añ{izq}' 2> /dev/null
  pasoj "^MSDL: \(todo bien\|[0-9]* MAL\)" 60
  pasoj "^HISPANES: cuadro 300 suma" 120 && sleep 0.5 && python3 -I "$AQUI/programas/teclas.py" "$J/mon.sock" '{f11}' 2> /dev/null
  pasoj "a pantalla completa (1280x800)" 30 && sleep 2 && fotoj nes
  pasoj "^MINYECTA: pulse Intro en MANDOS$" 150 && sleep 1 && python3 -I "$AQUI/programas/teclas.py" "$J/mon.sock" '{intro}' 2> /dev/null
  pasoj "^MINYECTA: \(bien\|MAL\)" 60 && sleep 1 && fotoj mandos && python3 -I "$AQUI/programas/teclas.py" "$J/mon.sock" '{esc}' 2> /dev/null
  pasoj "^MJUEGOS: fin$" 60
  sleep 1; kill $qj 2> /dev/null; wait $qj 2> /dev/null
  vj=$(serie "$SJ")
  # las sumas de las consolas, las del anfitrión
  sumas_mal=""
  while IFS= read -r l; do grep -qxF -- "$l" <<< "$vj" || sumas_mal="$sumas_mal|$l"; done < "$J/esperadas.txt"
  # los cuadros por segundo («de A a B por segundo, K tarde ... el peor de M ms»)
  fps() { grep "^$1" <<< "$vj" | grep -o 'de [0-9]* a [0-9]* por segundo, [0-9]* tarde.*el peor de [0-9]* ms' | head -1; }
  fps_v=$(grep -A0 '^MSDL: en la ventana' <<< "$vj" | grep -o 'de [0-9]* a [0-9]* por segundo, [0-9]* tarde')
  fps_c=$(grep '^MSDL: a pantalla completa, ' <<< "$vj" | grep -o 'de [0-9]* a [0-9]* por segundo, [0-9]* tarde')
  minimo() { grep -o 'de [0-9]*' <<< "$1" | head -1 | cut -d' ' -f2; }
  oyej=$(python3 -I "$AQUI/oyejuegos.py" "$J/son.wav" 2>&1)
  cortes_n=$(grep -o 'el sonido: [0-9]* bloques de 512 muestras a 48000 Hz, [0-9]* cortes' <<< "$vj" | head -1 | grep -o '[0-9]* cortes' | cut -d' ' -f1)
  # los pantallazos: MSDL a pantalla completa (el verde hasta abajo: sin la barra) y Hispa-Nes x3 centrada (negro a los lados y abajo)
  vm=$(python3 -I "$AQUI/pantallazo.py" cuenta "$J/msdl.ppm" 0 766 1280 34 00A000 8 2> /dev/null)
  nn=$(python3 -I "$AQUI/pantallazo.py" oscuros "$J/nes.ppm" 0 766 1280 34 30 2> /dev/null)
  ni=$(python3 -I "$AQUI/pantallazo.py" oscuros "$J/nes.ppm" 256 40 768 720 30 2> /dev/null)
  if [ $bienj = 1 ] && grep -q "^MSDL: todo bien (12 pruebas)$" <<< "$vj" && grep -q "^MSDL: SDL 2.32.10; el vídeo «hispa64», el sonido «hispa64»$" <<< "$vj" \
     && grep -q "^MSDL: tecla A pulsada$" <<< "$vj" && grep -q "^MSDL: [0-9]* sucesos de teclas; el texto: «añ»$" <<< "$vj" \
     && [ -z "$sumas_mal" ] && [ "${vm:-0}" -gt 40000 ] && [ "${nn:-0}" -gt 40000 ] && [ "${ni:-552960}" -lt 552960 ] \
     && [ "$(minimo "$fps_v")" -ge 50 ] 2> /dev/null && [ "$(minimo "$fps_c")" -ge 40 ] 2> /dev/null \
     && grep -q "^SERPIENTE: en total" <<< "$vj" && grep -q "^LADRILLOS: en total" <<< "$vj" && ! grep -q "parado\|MJUEGOS: no arranca" <<< "$vj" \
     && grep -q "^MINYECTA: bien" <<< "$vj" && grep -q "^MANDOS: Guardado: «USB 1234:5678», configurado (26 controles)$" <<< "$vj"; then
    ok "[juegos] SDL 2 y las consolas en el escritorio (UEFI$([ -n "$KVMS" ] && echo ", KVM")): MSDL (vídeo, sonido y mandos «hispa64»; el DualShock 4 simulado como GameController; las teclas con la ñ); en la ventana $fps_v, a pantalla completa $fps_c (sin la barra: $vm puntos verdes en su sitio); el sonido: $cortes_n cortes contados por el núcleo; lo grabado: $oyej; Hispa-Nes, Hispa-System e Hispa-Spectrum (con la ROM falsa de prueba), lo dibujado igual que en el anfitrión ($(wc -l < "$J/esperadas.txt") sumas); Hispa-Nes a pantalla completa con F11; $(fps HISPANES); SERPIENTE $(fps SERPIENTE); LADRILLOS $(fps LADRILLOS); «Configurar mando» (MANDOS) con un mando simulado sin configurar: los 26 controles, en MANDOS.INI y en el núcleo (MINYECTA)"
  else ko "[juegos] los juegos no van: $bienj; sumas mal: ${sumas_mal#|}; ventana «$fps_v», completa «$fps_c»; pantallazos $vm/$nn/$ni; $(grep -E '^MSDL: (MAL|todo|[0-9]* MAL)|^MJUEGOS|^MINYECTA|^MANDOS: Guardado|parado' <<< "$vj" | tail -6 | paste -sd '|')"; fi
  # el sonido sin cortes (aparte: con el equipo cargado, QEMU se queda sin procesador y la tarjeta sin datos)
  if [ "${cortes_n:-1}" = 0 ]; then ok "[juegos] el sonido de SDL sin cortes (el núcleo cuenta 0 en su voz; lo grabado: $oyej)"
  else ko "[juegos] el sonido de SDL con cortes: ${cortes_n:-?} en su voz (lo grabado: $oyej; la carga del servidor: $(cut -d' ' -f1-3 /proc/loadavg))"; fi
else ko "[juegos] imagen.sh no hace la imagen con los juegos: $(tail -2 "$J/img.txt" | paste -sd ' ')"; fi

# [etapa 14] la NVIDIA (sección 48): NVIDIAD, la sonda (QEMU no tiene
# ninguna NVIDIA: la GA106 de mentira de programas/nvidia/nv_sim.c y el
# aparato «edu» para la llamada 630)
echo "-- [etapa 14] la NVIDIA --"
E14=$T/e14; rm -rf "$E14"; mkdir -p "$E14/fw" "$E14/u"
KV14=""; [ -w /dev/kvm ] && KV14="-enable-kvm -cpu host"
PN=$(dirname "$C")/build/nvidia/prueba_nvidia
s14() { serie "$1" | grep -E '^NVIDIA|^nvidia: (RESUMEN|SIMULADA|NVIDIAD|==)|^edu:|MAL|parado' | cut -c1-150 | paste -sd '|' | cut -c1-1500; }
# en el anfitrión: la sonda contra la GA106 de mentira (y sus variantes); con NV_FW=, el firmware de verdad
if [ -x "$PN" ] && "$PN" > "$E14/anf.txt" 2>&1 && "$PN" --escribe-fw "$E14/fw" && "$PN" --escribe-rom "$E14/sim.rom"; then
  ok "[etapa 14] en el anfitrión: $(tail -1 "$E14/anf.txt") (la GA106, apagada, la GP107 del ASUS, la VBIOS mala, sin el firmware, el GSP ya en marcha, TU116, AD106; solo la sombra de la ROM se escribe, y como estaba)$( [ -n "${NV_FW:-}" ] && echo ' (con el firmware de verdad)')"
else ko "[etapa 14] prueba_nvidia: $(tail -3 "$E14/anf.txt" | paste -sd ' ')"; fi
if [ -x "$T/prog/NVIDIAD" ] && file "$T/prog/NVIDIAD" | grep -q 'ELF 64-bit LSB executable, x86-64.*statically linked'; then
  ok "[etapa 14] NVIDIAD en la unidad ($(stat -c %s "$T/prog/NVIDIAD") octetos, ELF64 estático con musl)"
else ko "[etapa 14] falta NVIDIAD en la unidad"; fi
# sin NVIDIA (la prueba del «edu» del Wi-Fi, sin «nvidia=»): no se arranca nada
if [ -f "$T/e13w/edu.txt" ] && ! hay "$T/e13w/edu.txt" "^NVIDIA" && ! hay "$T/e13w/edu.txt" "^nvidia:"; then
  ok "[etapa 14] sin NVIDIA en el PCI (y sin «nvidia=»): NVIDIAD no se arranca y no dice nada"
else ko "[etapa 14] sin NVIDIA, algo de la NVIDIA sale: $(s14 "$T/e13w/edu.txt")"; fi
# la llamada 630 con el «edu»: buscarla, tomarla (con la memoria), sus registros (los de fuera de su BAR, no), no mover sus BAR, la orden siempre con la memoria, los nombres de los archivos; al acabar, la orden PCI como estaba
timeout 120 qemu-system-x86_64 $KV14 -kernel "$T/HISPA64.BIN" -initrd "$T/prog/NVIDIAD" -append "apagar sinmusl sinpruebas sinwifi nvidia=edu" -display none -serial file:"$E14/edu.txt" \
  -monitor none $DBG -no-reboot -m 512 -machine q35 -nic none -device edu > /dev/null 2>&1; c=$?
o14=$(serie "$E14/edu.txt" | grep -o '^NVIDIA: el servicio toma el aparato PCI 00:0[0-9a-f].0 (1234:11E8; la orden PCI [0-9A-F]*)$' | grep -o 'PCI [0-9A-F]*)$' | tr -d ')' | cut -d' ' -f2)
if [ $c = 85 ] && [ -n "$o14" ] && hay "$E14/edu.txt" "^edu: la identidad del aparato (registro 0): 010000ED$" && hay "$E14/edu.txt" "^edu: los registros de fuera de su BAR: -1$" \
   && hay "$E14/edu.txt" "^edu: mover su BAR0: -1$" && hay "$E14/edu.txt" "^edu: la orden a 0: 0, y queda 0002 (con la memoria)$" && hay "$E14/edu.txt" "^edu: guardar «nv.txt»: -22$" \
   && hay "$E14/edu.txt" "^edu: todo bien$" && hay "$E14/edu.txt" "^NVIDIA: NVIDIAD ha acabado con el código 0 " \
   && hay "$E14/edu.txt" "^NVIDIA: el servicio (1) ha acabado: la orden PCI del aparato, como estaba ($o14)$"; then
  ok "[etapa 14] la llamada 630 con el aparato «edu» de QEMU: buscarlo y tomarlo (con la memoria, sin «bus master»), su identidad por la BAR0, los registros de fuera de su BAR y mover sus BAR, no; la orden, siempre con la memoria (es la pantalla); los nombres de los archivos; al acabar, la orden PCI como estaba ($o14)"
else ko "[etapa 14] la llamada 630 con el «edu» (código $c): $(s14 "$E14/edu.txt")"; fi
# la sonda entera contra la GA106 de mentira, con el firmware de mentira en la unidad
m14="$T/prog/NVIDIAD"; for f in "$E14"/fw/*; do m14="$m14,$f"; done
timeout 120 qemu-system-x86_64 $KV14 -kernel "$T/HISPA64.BIN" -initrd "$m14" -append "apagar sinmusl sinpruebas sinwifi nvidia=simula" -display none -serial file:"$E14/sim.txt" \
  -monitor none $DBG -no-reboot -m 512 -machine q35 -nic none > /dev/null 2>&1; c=$?
if [ $c = 85 ] && hay "$E14/sim.txt" "^nvidia: PMC_BOOT_0 = 176000A1: chip 176 (GA106), revisión A1; familia Ampere$" && hay "$E14/sim.txt" "^nvidia: Memoria de la tarjeta (VRAM): 12288 MB$" \
   && hay "$E14/sim.txt" "^nvidia: VBIOS: 256 KB en 3 imágenes; la suma de la primera, bien$" && hay "$E14/sim.txt" "^nvidia: VBIOS: el BIT en 00600; la versión 94.06.2f.00.4a$" \
   && hay "$E14/sim.txt" "se le puede pedir FRTS (0x15)$" && hay "$E14/sim.txt" "^nvidia: FWSEC: el fusible (8241E0) = 00000001: vale la firma 2 de las 2$" \
   && [ "$(serie "$E14/sim.txt" | grep -c '^nvidia: Firmware: .*-535.113.01.bin (/[a-z_]*-535.113.01.bin), [0-9]* octetos')" = 4 ] \
   && hay "$E14/sim.txt" "^nvidia: RESUMEN: GA106 (Ampere), 12288 MB; VBIOS 94.06.2f.00.4a bien; FWSEC listo para FRTS; firmware GSP bien; el GSP parado; WPR2 sin poner.$" \
   && hay "$E14/sim.txt" "^nvidia: SIMULADA: 2 escrituras en la tarjeta, 0 fuera de la sombra de la ROM; la sombra, como estaba; la PROM leída 0 veces con la sombra puesta$" \
   && hay "$E14/sim.txt" "^NVIDIA: NVIDIAD ha acabado con el código 0 "; then
  ok "[etapa 14] la sonda dentro de Hispa-64 contra la GA106 de mentira (nvidia=simula): los 6 pasos (el chip, 12 GB, la VBIOS con sus 3 imágenes y el BIT, FWSEC v3 con su DMEMMAPPER y la firma de su fusible, los falcon, los 4 archivos del firmware desde la unidad), solo la sombra de la ROM escrita y como estaba"
else ko "[etapa 14] la sonda con la GA106 de mentira (código $c): $(s14 "$E14/sim.txt")"; fi
# «sinnvidia»: nunca
timeout 120 qemu-system-x86_64 $KV14 -kernel "$T/HISPA64.BIN" -initrd "$m14" -append "apagar sinmusl sinpruebas sinwifi sinnvidia nvidia=simula" -display none -serial file:"$E14/sin.txt" \
  -monitor none $DBG -no-reboot -m 512 -machine q35 -nic none > /dev/null 2>&1; c=$?
if [ $c = 85 ] && ! hay "$E14/sin.txt" "^NVIDIA" && ! hay "$E14/sin.txt" "^nvidia:"; then
  ok "[etapa 14] con «sinnvidia», NVIDIAD no se arranca"
else ko "[etapa 14] «sinnvidia» (código $c): $(s14 "$E14/sin.txt")"; fi
# la memoria de la prueba, por UEFI: «nvidia=simula,prueba,apagar registro»: NVIDIA.TXT y NVBIOS.ROM
# guardados en la partición PRUEBAS (con ARRANQUE.TXT), y el equipo se apaga solo (por ACPI)
mkdir -p "$E14/uprog"; cp "$T/prog/NVIDIAD" "$E14"/fw/* "$E14/uprog/"
if [ -f $OVMF_C ] && PROGS_DE="$E14/uprog" "$AQUI/imagen.sh" "$E14/u" prueba "sinmusl sinpruebas sinwifi registro nvidia=simula,prueba,apagar" > "$E14/img.txt" 2>&1; then
  cp $OVMF_V "$E14/vars.fd"
  timeout 300 qemu-system-x86_64 $KV14 -machine q35 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$E14/vars.fd" \
    -drive file="$E14/u/hispa64.img",if=none,id=b0,format=raw -device ide-hd,drive=b0,bus=ide.0 -m 512 -smp 2 \
    -display none -serial file:"$E14/u.txt" -monitor none $DBG -no-reboot -nic none > /dev/null 2>&1; c=$?
  read -r p14 q14 <<< "$(sgdisk -i 2 "$E14/u/hispa64.img" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mtype -i "$E14/u/hispa64.img@@$((p14 * 512))" ::/NVIDIA.TXT > "$E14/NVIDIA.TXT" 2> /dev/null
  mtype -i "$E14/u/hispa64.img@@$((p14 * 512))" ::/ARRANQUE.TXT > "$E14/ARRANQUE.TXT" 2> /dev/null
  mcopy -o -i "$E14/u/hispa64.img@@$((p14 * 512))" ::/NVBIOS.ROM "$E14/NVBIOS.ROM" 2> /dev/null
  if [ $c = 0 ] && hay "$E14/u.txt" "^Se apaga el equipo.$" && grep -q $'^RESUMEN: GA106 (Ampere), 12288 MB; .*WPR2 sin poner.\r$' "$E14/NVIDIA.TXT" \
     && grep -q $'NVIDIAD: la sonda acaba (hasta el paso 6 de 6, 0 fallo(s)).\r$' "$E14/NVIDIA.TXT" && grep -q 'La VBIOS entera (256 KB), guardada en NVBIOS.ROM' "$E14/NVIDIA.TXT" \
     && cmp -s "$E14/NVBIOS.ROM" "$E14/sim.rom" && grep -q 'la prueba de la NVIDIA, acabada' "$E14/ARRANQUE.TXT" && grep -q '^nvidia: == paso 6 de 6' "$E14/ARRANQUE.TXT" \
     && fsck_bien "$E14/u/hispa64.img" "$p14" $(( q14 - p14 + 1 )); then
    ok "[etapa 14] la memoria de la prueba (UEFI, nvidia=simula,prueba,apagar): NVIDIA.TXT ($(wc -l < "$E14/NVIDIA.TXT") líneas, CRLF), NVBIOS.ROM (la VBIOS, octeto a octeto) y ARRANQUE.TXT en la partición PRUEBAS; el equipo se apaga solo (ACPI); fsck.fat, bien"
  else ko "[etapa 14] la memoria de la prueba (código $c): $(s14 "$E14/u.txt"); NVIDIA.TXT $(wc -c < "$E14/NVIDIA.TXT" 2> /dev/null) octetos, NVBIOS.ROM $(wc -c < "$E14/NVBIOS.ROM" 2> /dev/null); $(fsck_dice)"; fi
else ko "[etapa 14] imagen.sh no hace la imagen de la prueba: $(tail -2 "$E14/img.txt" | paste -sd ' ')"; fi
rm -f "$E14/u/hispa64.img"
# ---- [h64-discos] DISCOS: particionar y formatear (pruebas_discos64.sh, con este núcleo) ----
NUCLEO="$T/HISPA64.BIN" BIEN=$BIEN MAL=$MAL "$AQUI/pruebas_discos64.sh" "$T/discos" > "$T/discos.txt" 2>&1
grep -v "^== " "$T/discos.txt"
read -r b_ m_ <<< "$(sed -n 's/^== DISCOS: \([0-9]*\) bien, \([0-9]*\) mal ==$/\1 \2/p' "$T/discos.txt")"
if [ -n "$b_" ]; then BIEN=$b_; MAL=$m_; else ko "[h64-discos] pruebas_discos64.sh no ha acabado: $(tail -2 "$T/discos.txt" | paste -sd ' ')"; fi
# [h64-discos] NTFS de leer y escribir (sección 50): pruebas_ntfs64.sh, con este núcleo
"$AQUI/pruebas_ntfs64.sh" "$T" > "$T/ntfs64.txt" 2>&1; grep -E '^  (bien|MAL): ' "$T/ntfs64.txt"
BIEN=$((BIEN + $(grep -c '^  bien: ' "$T/ntfs64.txt"))); MAL=$((MAL + $(grep -c '^  MAL: ' "$T/ntfs64.txt")))
# [Bluetooth] el Bluetooth (sección 51): pruebas_bt64.sh, con este núcleo ($T/HISPA64.BIN)
"$AQUI/pruebas_bt64.sh" "$T" 2>&1 | tee "$T/bt64.txt"
BIEN=$((BIEN + $(grep -c "^  bien:" "$T/bt64.txt"))); MAL=$((MAL + $(grep -c "^  MAL:" "$T/bt64.txt")))
# [h64-termo] el Termómetro 64 (sección 54): pruebas_termo64.sh, con este núcleo
NUCLEO="$T/HISPA64.BIN" "$AQUI/pruebas_termo64.sh" "$T/termo" > "$T/termo.txt" 2>&1; grep -E '^  (bien|MAL): ' "$T/termo.txt"
BIEN=$((BIEN + $(grep -c '^  bien: ' "$T/termo.txt"))); MAL=$((MAL + $(grep -c '^  MAL: ' "$T/termo.txt")))
# [h64-menu-inicio] el menú Inicio (sección 65): pruebas_inicio64.sh, con los
# programas de la batería (abrir, buscar, fijar y quitar, plegar, lo guardado
# tras volver a arrancar, el teclado, Apagar y Reiniciar preguntan; y las
# capturas a 1024 × 768, 1920 × 1080 y en oscuro, en $T/inicio/capturas)
"$AQUI/pruebas_inicio64.sh" "$T/prog" "$T/inicio" > "$T/inicio.txt" 2>&1; grep -E '^  (bien|MAL): ' "$T/inicio.txt"
BIEN=$((BIEN + $(grep -c '^  bien: ' "$T/inicio.txt"))); MAL=$((MAL + $(grep -c '^  MAL: ' "$T/inicio.txt")))
echo "== Hispa-64: $BIEN bien, $MAL mal =="
[ $MAL = 0 ]
