# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_repack.sh - (REPACK) la parte 81 de pruebas.sh (SOLO=repack), que
# lee este archivo («.»): la función parte_repack, con los ayudantes de
# pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# Lo que pedía el instalador «repack» del Half-Life de Carlos (12/12/2026:
# Inno Setup + ISDone.dll + unarc.dll de FreeArc + CLS-MSC.DLL), que se
# paraba al empezar a extraer:
#   1. REPACK.EXE (tests/juegos/repack.c): las funciones que faltaban, una a
#      una (RtlMoveMemory y las de NTDLL, las de Unicode, los recursos, la
#      estación de ventanas, LookupAccountSidW, IShellFolder, las Var* de
#      OLEAUT32, _lrotr y _wrmdir) y 400 HANDLE a la vez (eran 96).
#   2. REPACK /DLLMAIN: el cargador llama a DllMain como Windows (guardando
#      registros y pila; una excepción que se le escapa hace fallar la carga;
#      FALSE, también; y una excepción recogida dentro no deja una vuelta
#      vieja): DMCDECL, DMRET (la entrada «ret» sin quitar los argumentos,
#      como la del CLS-MSC.DLL de Carlos), DMCOGE, DMFALLA y DMNO.
#   3. REPACK /ARC: como Inno con ISDone (ISDPRUE.DLL desde la carpeta
#      temporal), la UNARC.DLL de mentira con sus códecs cargados dentro de
#      su DllMain (cls-prue.dll, con RtlMoveMemory, y cls-ret.dll), 300
#      semáforos a la vez, y la suma que no cuadra (MALA.ARC: -12).
#      (0.8.27) La de mentira trabaja como la de verdad (un hilo que extrae
#      y el de quien llama diciendo los pasos), e ISDPRUE llama a WIN32
#      desde su función de vuelta (como el guion de Inno detrás de ISDone:
#      KERNEL32 y USER32, con cerrojo y sin él) y otra vez al volver de
#      FreeArcExtract, donde fallaba un GetTickCount («al leer de 0x208c»):
#      su fflush(stdout) tomaba por FILE los saltos «jmp [iat]» de la DLL
#      (j.h importaba el dato _iob por su nombre, y elf2pe.py daba la
#      dirección de su salto) y pisaba los de al lado. Ahora elf2pe.py no
#      enlaza un dato de una DLL tomado por su nombre (se prueba aquí).
#   4. Si se ha bajado (tests/thirdparty/fetch_repack.sh): la unarc.dll de
#      verdad de FreeArc extrae TestArchive.arc (TestFile.txt, 681 octetos).
#   5. Y si además está Inno Setup 5.6.1 (fetch_inno.sh) y ISDone.dll (que
#      no se puede repartir: solo se usa aquí): Inno se instala, su ISCC.EXE
#      compila tests/juegos/repack/PRUEBA.ISS (Inno + ISDone + unarc, como un
#      «repack») DENTRO de Hispa-Pentium, y el instalador que sale extrae el
#      archivo con ISArcExtract, sin ventanas (/VERYSILENT).
#   6. (0.8.27, RENDIMIENTO) con la unarc.dll de verdad, un .arc grande hecho
#      aquí (tests/juegos/repack/haz_arc_grande.py, REPACK_MB megas dentro, 48
#      si no se dice: rep+delta+lzma, lzma y storing) en un disco IDE de 400
#      MB, con 1 GB y un procesador (la máquina de Carlos): todos los
#      archivos con su CRC, el disco por DMA de bus maestro y, con KVM (si
#      /dev/kvm se puede abrir), al menos REPACK_MBS MB/s (4 si no se dice;
#      la 0.8.26 iba a 0,12 MB/s y la 0.8.27 pasa de 6). Sin KVM (QEMU
#      emulando el procesador) solo se dice la velocidad.

parte_repack() {
echo "== Hispa-Pentium: los instaladores «repack» (Inno Setup + ISDone + unarc.dll de FreeArc) (REPACK) =="
local X=$P/repack D=$AQUI/../tests/thirdparty/dl/repack INNO=$AQUI/../tests/thirdparty/dl/inno/innosetup-5.6.1-unicode.exe
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
if ! bash $AQUI/nucleo32/win32/disco.sh $X/d.img > $X/disco.txt 2>&1 || ! bash $AQUI/nucleo32/win32/juegos.sh $X/jp > $X/jp.txt 2>&1; then
  ko "no se hacen el disco o los programas de prueba: $(tail -3 $X/disco.txt $X/jp.txt | tr '\n' ' ')"
  return
fi
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
mmd -i $X/d.img ::JUEGOS ::RPKD
mcopy -s -i $X/d.img $X/jp/* ::JUEGOS/
local O=("cd \\JUEGOS" "REPACK" ":pausa 15" "REPACK /DLLMAIN" ":pausa 8"
  "REPACK /ARC C:\\JUEGOS\\RPK C:\\JUEGOS\\RPK\\PRUEBA.ARC C:\\RPKD" ":pausa 8"
  "REPACK /ARC C:\\JUEGOS\\RPK C:\\JUEGOS\\RPK\\MALA.ARC C:\\RPKD\\MALA" ":pausa 8")
local real=
if [ -f $D/unarc.dll ] && [ -f $D/TestArchive.arc ]; then
  real=1
  mmd -i $X/d.img ::JUEGOS/RPK2 ::RPKD2
  mcopy -i $X/d.img $X/jp/RPK/ISDPRUE.DLL $D/unarc.dll ::JUEGOS/RPK2/
  mcopy -i $X/d.img $D/TestArchive.arc ::JUEGOS/RPK2/TEST.ARC
  O+=("REPACK /ARC C:\\JUEGOS\\RPK2 C:\\JUEGOS\\RPK2\\TEST.ARC C:\\RPKD2" ":pausa 25")
fi
ESCRIBE=1 DISCO=$X/d.img ARRANQUE=ordenes MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${O[@]}" > $X/consola.sal 2>&1
tr -d '\r' < $X/consola.sal | grep -v '^\[w32\]' > $X/consola.txt
S=$X/consola.txt
# ---- 1. las funciones ----
mira "(REPACK) RtlMoveMemory, RtlFillMemory y RtlZeroMemory (importadas de KERNEL32, y en NTDLL); el título de la consola en Unicode; CharToOemW y OemToCharW (ñ es A4h en la 437)" \
  "^rtl: 0xxxxxxx ntdll$" "^titulo_w: 16 igual$" "^oem: 41a46f2082 ida_y_vuelta$"
mira "(REPACK) GetProcessWorkingSetSize (200 K y 1380 K), la estación de ventanas (WinSta0), el portapapeles sin visor, SetSearchPathMode y GetNativeSystemInfo" \
  "^workingset: 1 204800 1413120$" "^estacion: si 1 WinSta0 16$" "^portapapeles: 0 0$" "^searchpathmode: 1 0 87$" "^nativesysteminfo: 4096 1$"
mira "(REPACK) ExpandEnvironmentStringsW, SearchPathW (ISPP.DLL de ISCC) y GetTempFileNameW, como las de ANSI" \
  "^expand_w: largo_bien igual$" "^searchpath_w: 20 C:.JUEGOS.REPACK.EXE REPACK.EXE$" "^tempfile_w: num existe C:.JUEGOS.RPKxxxx.TMP$"
mira "(REPACK) los recursos: EnumResourceTypesW, EnumResourceNamesW/A (por número y por nombre), EnumResourceLanguagesW y FindResourceExW con su idioma (0C0A; 0409 no está: 1815)" \
  "^recursos_tipos: 3 4 6 14 $" "^recursos_nombres: PRINCIPAL 1 2 $" "^recursos_idiomas: c0a $" "^findresourceexw: es neutro - 1815 menu$"
mira "(REPACK) NtQueryInformationFile (el nombre de un HANDLE, su tamaño, la posición, el búfer corto y una clase que no hay) y NtQuerySystemInformation (lo básico y los HANDLE abiertos, agrandando el búfer como ISDone)" \
  "^ntfile_nombre: 0 40 .JUEGOS.REPACK.TXT$" "^ntfile_estandar: 0 10 0 | posicion 0 10 | corto 80000005 36 | clase c0000003$" \
  "^ntsys_basica: 0 44 4096 1 | corto c0000004 44 | handles 0 el_suyo$" "^ntsys_clase: c0000003$"
mira "(REPACK) LookupAccountSidW (Administradores de BUILTIN; con el búfer corto, 122 y lo que hace falta) y GetAce" \
  "^lookupaccountsid: 0 122 16 8 | Administradores BUILTIN 4$" "^getace: 1 1f01ff 0 87$"
mira "(REPACK) SHGetDesktopFolder: ParseDisplayName, SHGetDataFromIDListA, GetDisplayNameOf, BindToObject, un nombre relativo y uno que no hay" \
  "^shgetdesktopfolder: 0 si$" "^parsedisplayname: 0 9 60000000$" "^shgetdatafromidlist: 0 JUEGOS 10$" "^getdisplaynameof: 0 0 C:.JUEGOS$" \
  "^bindtoobject: 0 si$" "^relativo: 0 C:.JUEGOS.REPACK.EXE$" "^nohay: 80070002 nula$"
mira "(REPACK) las Var* de OLEAUT32 (las que busca la unidad Variants de Delphi): sumar, comparar, dividir, los bits, los textos y las conversiones" \
  "^var_todas: si$" "^var_add: 3 5 | 5 45$" "^var_cmp: 0 2 1$" "^var_div: 5 35 | 3 | 1 | 5 | 14 | cero 80020012$" \
  "^var_bits: 8 14 6 neg -12 not 11 0$" "^var_texto: 8 abcd 0$" "^var_de_texto: 123 -1 25 True$"
mira "(REPACK) MSVCRT: _lrotr, _lrotl, _wmkdir y _wrmdir; y 400 HANDLE a la vez (eran 96: unarc.dll pide más de 200 semáforos)" \
  "^msvcrt: 78123456 34567812 0 0 borrada$" "^handles: 400 de 400$" "^FIN REPACK$"
# ---- 2. el cargador ----
mira "(REPACK) DllMain como en Windows: una «cdecl» que estropea EBX, ESI y EDI, y la de solo «ret» (la del CLS-MSC de Carlos), cargan; una excepción recogida dentro de ella no deja una vuelta vieja; si se le escapa una, o dice FALSE, LoadLibrary da NULL con ERROR_DLL_INIT_FAILED (1114)" \
  "^dllmain_DMCDECL: cargada 0 42$" "^dllmain_DMRET: cargada 0 42$" "^dllmain_DMCOGE: cargada 0 42 c0000005$" "^dllmain_DMFALLA: nula 1114 0$" "^dllmain_DMNO: nula 1114 0$" "^FIN DLLMAIN$"
# ---- 3. como Inno con ISDone, con la UNARC.DLL de mentira ----
mira "(REPACK) como Inno con ISDone: la DLL desde la carpeta temporal (LoadLibraryEx), su unarc.dll al lado (GetModuleFileName de su HINSTANCE), FreeArcExtract y UnloadDLL; los dos códecs cargados dentro de la DllMain de unarc; 300 semáforos; el archivo extraído" \
  "^arc_isdprue: si$" "^isd_carga: si FreeArcExtract UnloadDLL$" "^unarcp: codecs 2, semaforos 300 de 300$" "^isd_paso: filename 0 REPACK.TXT$" "^isd_paso: write 2040 -$" "^isd_extrae: 0$"
mira "(REPACK) y con la suma que no cuadra, el error de unarc (-12, «failed CRC check»), sin romperse" \
  "^isd_paso: error -12 ERROR: file C:.RPKD.MALA.REPACK.TXT failed CRC check$" "^arc_resultado: -12$"
# (0.8.27) las llamadas a WIN32 desde la función de vuelta y al volver, en cada extracción
local nv=2; [ -n "$real" ] && nv=3
if [ "$(grep -c "^isd_vuelta: con llamadas a WIN32 desde la funcion de vuelta, 0 mal; despues, 0 mal; su codigo, intacto; stdout, el de MSVCRT$" $S)" = $nv ] && [ "$(grep -c "^isd_vuelta:" $S)" = $nv ]; then
  ok "(REPACK) la función de vuelta de FreeArcExtract llama a WIN32 (GetTickCount, lstrlenA, GetModuleHandleA, GetModuleFileNameA, CharUpperBuffA, Set/GetLastError y fflush(stdout)) con el otro hilo esperando, y otra vez al volver: todo bien, el código de la DLL intacto y stdout es el de MSVCRT ($nv extracciones)"
else ko "(REPACK) las llamadas a WIN32 desde la función de vuelta de FreeArcExtract (debían ser $nv, bien): $(grep "^isd_vuelta:" $S | tr '\n' ' ')"; fi
# (0.8.27) elf2pe.py: un dato de una DLL (_iob de MSVCRT) no se enlaza por su nombre, sí por su casilla
printf 'typedef struct { char *p; int n; } F;\nextern F _iob[];\nint fflush(F *);\nint WINAPI_(void) { return fflush(&_iob[1]); }\n' > $X/dato_mal.c
printf 'typedef struct { char *p; int n; } F;\nextern F *__imp__iob;\nint fflush(F *);\nint WINAPI_(void) { return fflush(__imp__iob + 1); }\n' > $X/dato_bien.c
if gcc -m32 -march=i586 -O2 -ffreestanding -fno-pic -fno-builtin -fno-asynchronous-unwind-tables -c $X/dato_mal.c -o $X/dato_mal.o 2> $X/dato.txt \
   && gcc -m32 -march=i586 -O2 -ffreestanding -fno-pic -fno-builtin -fno-asynchronous-unwind-tables -c $X/dato_bien.c -o $X/dato_bien.o 2>> $X/dato.txt \
   && ! python3 -I $AQUI/../tools/elf2pe.py --dll -l $AQUI/../build/MSVCRT.DLL -o $X/DATOMAL.DLL $X/dato_mal.o >> $X/dato.txt 2>&1 \
   && grep -q "«_iob» es un dato de MSVCRT.DLL" $X/dato.txt && [ ! -s $X/DATOMAL.DLL ] \
   && python3 -I $AQUI/../tools/elf2pe.py --dll -l $AQUI/../build/MSVCRT.DLL -o $X/DATOBIEN.DLL $X/dato_bien.o >> $X/dato.txt 2>&1 && [ -s $X/DATOBIEN.DLL ]; then
  ok "(REPACK) elf2pe.py no enlaza un dato de una DLL tomado por su nombre («extern FILE _iob[]»: daría la dirección de su salto) y sí por su casilla de la IAT (__imp__iob)"
else ko "(REPACK) elf2pe.py y los datos de una DLL: $(tail -2 $X/dato.txt | tr '\n' ' ')"; fi
if mtype -i $X/d.img ::RPKD/REPACK.TXT 2>/dev/null | head -1 | LC_ALL=C grep -aq "^L.nea 01 de la prueba de los instaladores repack."; then ok "(REPACK) C:\\RPKD\\REPACK.TXT, en el disco"; else ko "(REPACK) no está C:\\RPKD\\REPACK.TXT"; fi
if mtype -i $X/d.img ::USUARIOS/USUARIO/WIN32.LOG 2>/dev/null | tr -d '\r' > $X/win32.log && LC_ALL=C grep -aq "la DllMain de DMFALLA.DLL (1) ha fallado: excepci.\{1,2\}n 0xc0000005 en DMFALLA.DLL+0x" $X/win32.log \
   && LC_ALL=C grep -aq "la DllMain de DMNO.DLL ha dicho que no (FALSE)" $X/win32.log && ! LC_ALL=C grep -aq "EXCEPCI.\{1,2\}N SIN MANEJADOR\|LLAMA A UNA QUE FALTA" $X/win32.log; then
  ok "(REPACK) WIN32.LOG dice qué DllMain ha fallado y por qué (y ni una excepción sin manejador ni una función que falte)"
else ko "(REPACK) WIN32.LOG no tiene lo que debe: $(grep -a "DllMain\|EXCEPCI\|FALTA" $X/win32.log | head -4 | tr '\n' ' ')"; fi
# ---- 4. la unarc.dll de verdad ----
if [ -n "$real" ]; then
  mira "(REPACK) la unarc.dll de FreeArc (de verdad): FreeArcExtract extrae TestArchive.arc (sus pasos: total, filename, read, write)" \
    "^isd_paso: filename 0 TestFile.txt$" "^isd_paso: read 0 -$" "^isd_paso: write 0 -$" "^isd_extrae: 0$"
  if mtype -i $X/d.img ::RPKD2/TestFile.txt 2>/dev/null > $X/testfile.txt && [ "$(stat -c %s $X/testfile.txt)" = 681 ] && grep -q "^abcdefghijklmnopqrstuvwxyz" $X/testfile.txt; then
    ok "(REPACK) C:\\RPKD2\\TestFile.txt, de 681 octetos y con lo que debe"
  else ko "(REPACK) TestFile.txt no está o no es como debe ($(stat -c %s $X/testfile.txt 2>/dev/null) octetos)"; fi
else
  echo "  (sin la unarc.dll de FreeArc: tests/thirdparty/fetch_repack.sh)"
fi
# ---- 5. Inno + ISDone + unarc, de punta a punta, compilado dentro ----
if [ -n "$real" ] && [ -f $D/ISDone.dll ] && [ -f $INNO ]; then
  cp $X/d.img $X/e.img
  mmd -i $X/e.img ::IS
  mcopy -i $X/e.img $INNO ::JUEGOS/ISETUP.EXE
  mcopy -i $X/e.img $D/ISDone.dll $D/unarc.dll ::IS/
  mcopy -i $X/e.img $D/TestArchive.arc ::IS/TEST.ARC
  sed 's/$/\r/' $AQUI/../tests/juegos/repack/PRUEBA.ISS > $X/PRUEBA.ISS
  mcopy -i $X/e.img $X/PRUEBA.ISS ::IS/
  mdel -i $X/e.img ::USUARIOS/USUARIO/WIN32.LOG 2>/dev/null
  ESCRIBE=1 DISCO=$X/e.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 186" ":pausa 4" \
    ":escribe \\JUEGOS\\ISETUP.EXE /SP- /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=C:\\PRUEBA /MERGETASKS=!fileassoc" ":tecla ret" ":pausa 90" \
    ":escribe C:\\PRUEBA\\ISCC.EXE C:\\IS\\PRUEBA.ISS" ":tecla ret" ":pausa 50" \
    ":escribe C:\\IS\\ISPRUEBA.EXE /VERYSILENT /SUPPRESSMSGBOXES /LOG=C:\\IS\\IS.LOG" ":tecla ret" ":pausa 100" > $X/inno.sal 2>&1
  mtype -i $X/e.img ::IS/IS.LOG 2>/dev/null | tr -d '\r' > $X/is.log
  S=$X/is.log
  mira "(REPACK) Inno Setup 5.6.1 compila PRUEBA.ISS dentro (ISCC.EXE, con ISPP) y el instalador, con ISDone.dll 0.6 y la unarc.dll de FreeArc, extrae el archivo (ISDoneInit, el progreso por su función de vuelta, ISArcExtract)" \
    "ISPRUEBA: ISDoneInit=1" "ISPRUEBA: progreso 1000 1000" "ISPRUEBA: ISArcExtract=1" "Installation process succeeded."
  if mtype -i $X/e.img ::ISDEST/TestFile.txt 2>/dev/null > $X/isdest.txt && [ "$(stat -c %s $X/isdest.txt)" = 681 ]; then ok "(REPACK) C:\\ISDEST\\TestFile.txt, extraído por el instalador (681 octetos)"
  else ko "(REPACK) el instalador no ha extraído C:\\ISDEST\\TestFile.txt"; fi
  if ! grep -q "excepción\|\*\*\*" $X/inno.sal && ! mtype -i $X/e.img ::USUARIOS/USUARIO/WIN32.LOG 2>/dev/null | LC_ALL=C grep -aq "EXCEPCI.\{1,2\}N SIN MANEJADOR\|LLAMA A UNA QUE FALTA\|no quedan HANDLE"; then
    ok "(REPACK) ni una excepción sin manejador, ni una función que falte, ni la tabla de HANDLE llena"
  else ko "(REPACK) algo se ha quejado: $(grep "excepción\|\*\*\*" $X/inno.sal | head -2 | tr '\n' ' ') $(mtype -i $X/e.img ::USUARIOS/USUARIO/WIN32.LOG 2>/dev/null | grep -a "EXCEPCI\|FALTA\|HANDLE" | head -2 | tr '\n' ' ')"; fi
else
  echo "  (sin Inno Setup o sin ISDone.dll: tests/thirdparty/fetch_inno.sh y fetch_repack.sh)"
fi
# ---- 6. (0.8.27) la velocidad: un .arc grande, en un disco IDE ----
if [ -n "$real" ] && python3 -I -c "import lzma" 2>/dev/null; then
  local MB=${REPACK_MB:-48} kvm= v ms mal=0 n=0
  [ -r /dev/kvm ] && [ -w /dev/kvm ] && kvm=-enable-kvm
  python3 -I $AQUI/../tests/juegos/repack/haz_arc_grande.py $X/G.ARC $MB --lista $X/g.txt > $X/haz.txt 2>&1
  rm -rf $X/gd; mkdir -p $X/gd
  rm -f $X/g.img; truncate -s 400M $X/g.img; mkfs.fat -F 32 -n HISPA $X/g.img > /dev/null
  mcopy -s -i $X/d.img '::*' $X/gd/ && mcopy -s -i $X/g.img $X/gd/* :: && rm -rf $X/gd
  mmd -i $X/g.img ::JUEGOS/RPKG
  mcopy -o -i $X/g.img $X/jp/RPK/ISDPRUE.DLL $D/unarc.dll ::JUEGOS/RPKG/
  mcopy -o -i $X/g.img $X/G.ARC ::G.ARC
  # (LATENCIA.EXE la lanza y, mientras extrae, cada 20 ms abre y lee un
  # archivo pequeño, como el escritorio al abrir el menú Inicio)
  ESCRIBE=1 DISCO=$X/g.img ARRANQUE=ordenes MODULOS= MEMORIA=1024 QEMU_MAS="$kvm -smp 1" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
    "cd \\JUEGOS" "LATENCIA C:\\JUEGOS\\REPACK.EXE REPACK.EXE /ARC C:\\JUEGOS\\RPKG C:\\G.ARC C:\\GRANDE" ":hasta 1500 1 ^latencia:" > $X/grande.sal 2>&1
  tr -d '\r' < $X/grande.sal | grep -v '^\[w32\]' > $X/grande.txt
  S=$X/grande.txt
  mira "(REPACK, 0.8.27) el disco IDE va por DMA de bus maestro (el de VirtualBox y QEMU: la PIIX)" "^ata: los discos IDE van por DMA de bus maestro (puertos [0-9A-Fa-f]*h)\.$"
  mira "(REPACK, 0.8.27) la unarc.dll de FreeArc extrae el .arc grande de $MB MB (rep+delta+lzma, lzma y storing)" "^isd_extrae: 0$" "^arc_resultado: 0$"
  # (el ratón congelado: otro programa no espera por el disco más de 1 s)
  v=$(sed -n 's/^latencia: \([0-9]*\) lecturas, la peor \([0-9]*\) ms, \([0-9]*\) por encima.*/\1 \2 \3/p' $S | tail -1)
  if [ -n "$v" ] && [ "$(echo $v | cut -d' ' -f1)" -gt 10 ] && [ "$(echo $v | cut -d' ' -f3)" = 0 ]; then
    ok "(REPACK, 0.8.27) mientras extrae, otro programa abre y lee un archivo cada 20 ms sin esperar más de 1 s (lecturas, la peor en ms: $(echo $v | cut -d' ' -f1-2))"
  else ko "(REPACK, 0.8.27) otro programa espera por el disco mientras se extrae: $(grep '^latencia:' $S | tail -1)"; fi
  while read -r nom tam c; do
    n=$((n + 1))
    v=$(mtype -i $X/g.img "::GRANDE/$(echo "$nom" | tr '\\' /)" 2>/dev/null | python3 -I -c "import sys,zlib;d=sys.stdin.buffer.read();print('%d %08x'%(len(d),zlib.crc32(d)&0xffffffff))")
    [ "$v" = "$tam $c" ] || { mal=$((mal + 1)); echo "        $nom: $v (debía ser $tam $c)"; }
  done < $X/g.txt
  if [ $n -gt 0 ] && [ $mal = 0 ]; then ok "(REPACK, 0.8.27) los $n archivos extraídos, con su tamaño y su CRC"; else ko "(REPACK, 0.8.27) $mal de $n archivos extraídos mal o que faltan"; fi
  ms=$(sed -n 's/^isd_tiempo: \([0-9]*\) ms.*/\1/p' $S | tail -1)
  if [ -n "$ms" ] && [ "$ms" -gt 0 ]; then
    v=$(python3 -I -c "print('%.1f' % ($MB * 1000.0 / $ms))")
    if [ -n "$kvm" ]; then
      if python3 -I -c "import sys; sys.exit(0 if $MB * 1000.0 / $ms >= ${REPACK_MBS:-4} else 1)"; then
        ok "(REPACK, 0.8.27) la velocidad con KVM: $v MB/s ($MB MB en $ms ms; hacen falta ${REPACK_MBS:-4})"
      else ko "(REPACK, 0.8.27) la velocidad con KVM: $v MB/s ($MB MB en $ms ms), menos de ${REPACK_MBS:-4}"; fi
    else
      echo "  (sin KVM: $v MB/s, $MB MB en $ms ms; la velocidad solo se comprueba con KVM)"
    fi
  else ko "(REPACK, 0.8.27) no se sabe lo que ha tardado (isd_tiempo)"; fi
  rm -f $X/g.img $X/G.ARC
else
  echo "  (sin la unarc.dll de FreeArc o sin el lzma de Python: la prueba de la velocidad no se hace)"
fi
}
