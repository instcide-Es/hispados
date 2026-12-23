# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_usuarios.sh - (USUARIOS) la parte 38 de pruebas.sh (SOLO=usuarios),
# que lee este archivo («.»): la función parte_usuarios, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, saca, sano) y sus carpetas ($AQUI, $P).
#
#   0. En Linux: ARGON2 (argon2.c, con ASan y UBSan): el vector de la RFC
#      9106, la página 437 y UTF-8, y 2.000 pedidos al azar; tools/hpq.py:
#      la serie del catálogo (sube al firmar; --serie).
#   1. Un sistema de antes (HISPA.INI, sin USUARIOS.TXT): su usuario entra
#      solo y es administrador; se pone su contraseña, se dan de alta Bea
#      (con contraseña) y Biblioteca (sin ella, entra sola); sus carpetas;
#      PAQUETES por Internet: el catálogo firmado con la serie 100 se usa y
#      se apunta, el de la serie 50 no. Desde fuera: USUARIOS.TXT con
#      Argon2id (el mismo resumen que en Linux), ni rastro de las contraseñas.
#   2. El arranque siguiente: entra sola Biblioteca (normal): no lee ni
#      escribe la carpeta de Ana, ni lanza sus programas, ni lee USUARIOS.TXT
#      ni AZAR.SEM ni el disco en crudo, ni pone la hora, ni el modo
#      administrador, ni instala; SALIR, y la entrada en texto: Ana con una
#      contraseña mala y con la buena; el modo administrador con SU
#      contraseña. El azar del núcleo no se repite de un arranque a otro.
#      (auditoría 0.8.25, M3 y B4) USU32.EXE, un programa de Windows, de
#      Biblioteca, de Ana y de Ana con el modo administrador: su nombre, su
#      carpeta (la de su cuenta), su registro, TEMP y «Archivos de programa»
#      (la suya; \PROGRAMAS solo con el modo administrador), los temporales
#      del azar; y un sistema de antes con «Francisco Javier» (FRANCISC).
#   3. Con el escritorio: la pantalla de entrada (Ctrl+Alt+Supr y el logo no
#      la saltan), la contraseña mala, la buena, ADMIN en la Consola (la
#      ventanita del núcleo pide la contraseña), cerrar la sesión y entrar
#      como Bea («Hola, Bea»).
#   3 bis. (auditoría del 10/12/2026: A1, A2, A3 y A5) Bea (normal) y Ana
#      (administradora) en el escritorio: el Administrador de tareas no se
#      abre sin nadie dentro ni se queda abierto de una sesión a otra; Bea no
#      termina un servicio ni lo del núcleo, Ana sí; un «Reciente» con una
#      ruta de 99 letras; y lo aprendido del buscador (BUSQUEDA.DAT) con
#      rutas de otro usuario y de \HISPA puestas a mano: ni se miran.
#   3 ter. (auditoría 0.8.25, M1) los .MNU de la carpeta MENU de Bea: el que
#      lanza un programa de la carpeta de Ana y el que se llama como uno del
#      sistema no se ponen; el suyo, en Programas de Windows, sin «unica=» ni
#      el icono de Ana; y Ejecutar con el programa de Ana: acceso denegado.
#   4. SSH con los usuarios (OpenSSH de aquí, por QEMU): Bea con su
#      contraseña entra y es Bea; con otra, no; Biblioteca (sin contraseña),
#      no; Ana con la llave de su carpeta; SSHD /ENCENDER, solo un administrador.
#   5. (0.8.11, SIN-ADMIN, el HP Mini de la asociación) un sistema instalado
#      con un solo usuario, «Biblio2», normal, y ningún administrador: al
#      arrancar (en texto) no entra solo, se ofrece crear uno; se crea
#      «Carlos» (la contraseña dos veces) y entra; C:\HISPA, editable con
#      ADMIN y su contraseña; no se degrada al único administrador; queda en
#      USUARIOS.LOG. El arranque siguiente: Biblio2 (normal) pone al día lo
#      instalado con el catálogo firmado (no con uno sin firma, ni con
#      /FORZAR, ni instala); lee y copia C:\HISPA\WIFI.LOG. Con el
#      escritorio: el aviso «Este equipo no tiene ningún administrador», F2,
#      el formulario y el administrador creado.
#   6. (CLAVES, 0.8.17) el primer usuario de lo instalado: el asistente pide
#      la contraseña dos veces (Bloq Mayús, distintas, «Mostrar», el teclado
#      español) y crea el ADMINISTRADOR; la pantalla de entrada la pide; en
#      texto, el arranque siguiente (mala no, buena sí, USUARIOS /LISTA); en
#      la tableta sale el teclado en pantalla; y sin escritorio, el primer
#      arranque en la consola de texto hace lo mismo.
#   7. (ADMIN-VENTANA, 0.8.18) «Programas y actualizaciones» pide la
#      contraseña una vez y queda en modo administrador hasta que se cierra:
#      Biblio2 (normal) pone al día lo instalado con el catálogo firmado sin
#      contraseña; Carlos instala uno (la pide) y otro (ya no); lo que lanza
#      la ventana que no es PAQUETES no lo hereda ni lo puede pedir; «Salir
#      del modo administrador» la vuelve a pedir; cerrar y volver a abrir,
#      también; una copia de la ventana fuera de \HISPA no se lo queda. Con
#      el escritorio: la franja «Modo administrador» con el candado abierto,
#      la segunda instalación sin ventanita y el botón para salir.
#   8. (CLAVE8, 07/12/2026) las contraseñas nuevas, al menos 8 letras (en
#      5 y 6 también: la de 7 letras no vale): una de 4 letras de antes (en
#      USUARIOS.TXT) sigue valiendo para entrar y para ADMIN; USUARIOS /NUEVO
#      y USUARIOS /CLAVE, con 7 letras no y con 8 sí.

parte_usuarios() {
echo "== Hispa-Pentium: los usuarios (la entrada, Argon2id, las carpetas), la serie del catálogo, el azar del núcleo y SSH con los usuarios =="
local X=$P/usuarios HC=$AQUI/nucleo32/hispac S hechos=1 sal1 sal2 a1 a2 PS SPID FUERA
local HPQ="python3 -I $AQUI/../tools/hpq.py"
rm -rf $X; mkdir -p $X/v $X/raiz/pentium/nuevo $X/raiz/pentium/viejo $X/f $X/srv
export MTOOLS_SKIP_CHECK=1
G=$X
# ---- 0. en Linux ----
{ echo '#include <stdint.h>'; echo 'typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;'
  sed -n '/^static const u16 alta437/,/^};/p' $HC/hispa.c; sed -n '/^int h_utf8_de_437/,/^}/p' $HC/hispa.c; } > $X/utf437.c
if gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DARGON2_LINUX -I$HC -I$AQUI/../terceros/monocypher \
     $HC/argon2_prueba.c $HC/argon2.c $AQUI/../terceros/monocypher/monocypher.c $X/utf437.c -o $X/argon2_prueba > $X/gcc.txt 2>&1; then
  if ASAN_OPTIONS=detect_leaks=0 $X/argon2_prueba 2000 > $X/a2.txt 2>&1; then
    ok "ARGON2 en Linux (ASan y UBSan): el vector de la RFC 9106 (Argon2id), la misma contraseña en la página 437 y en UTF-8, y $(tail -n 1 $X/a2.txt | sed 's/^argon2_prueba: //')"
  else ko "ARGON2 en Linux:"; tail -n 5 $X/a2.txt | sed 's/^/        /'; fi
else ko "argon2_prueba no compila: $(grep -m 3 error $X/gcc.txt)"; hechos=0; fi
# hpq.py: la serie del catálogo
$HPQ clave $X/prueba.key > /dev/null && $HPQ publica $X/prueba.key $X/clave.cas > /dev/null || hechos=0
printf 'una nota del paquete\r\n' > $X/f/NOTA.TXT
( cd $X/f && $HPQ crea $X/raiz/pentium/nuevo/NOTA.HPQ --nombre nota --version 1.0 --descripcion 'Una nota' NOTA.TXT='\HISPA\NOTA.TXT' ) > $X/hpq.txt 2>&1 || hechos=0
cp $X/raiz/pentium/nuevo/NOTA.HPQ $X/raiz/pentium/viejo/
$HPQ catalogo $X/raiz/pentium/viejo --clave $X/prueba.key > /dev/null 2>&1 && $HPQ firma $X/raiz/pentium/viejo $X/prueba.key > /dev/null && a1=$(sed -n 's/^serie=\([0-9]*\).*/\1/p' $X/raiz/pentium/viejo/CATALOGO.TXT)
$HPQ firma $X/raiz/pentium/viejo $X/prueba.key > /dev/null && a2=$(sed -n 's/^serie=\([0-9]*\).*/\1/p' $X/raiz/pentium/viejo/CATALOGO.TXT)
if [ -n "${a1:-}" ] && [ -n "${a2:-}" ] && [ "$a2" -gt "$a1" ] && [ "$a1" -ge 1795000000 ] && [ "$(sed -n 2p $X/raiz/pentium/viejo/CATALOGO.TXT | tr -d '\r')" = "serie=$a2" ] \
   && $HPQ comprueba $X/raiz/pentium/viejo $X/clave.cas > /dev/null; then
  ok "hpq.py firma: «serie=N» en la segunda línea del catálogo, dentro de lo firmado, y sube cada vez ($a1, $a2: como poco, los segundos desde 1970)"
else ko "hpq.py firma: la serie no sube ($a1, $a2) o la firma no vale"; fi
$HPQ catalogo $X/raiz/pentium/nuevo --clave $X/prueba.key --serie 100 > /dev/null && $HPQ firma $X/raiz/pentium/viejo $X/prueba.key --serie 50 > /dev/null || hechos=0
# (SIN-ADMIN) NOTA 1.1 en otro catálogo firmado (serie 200), para que la ponga al día un usuario normal
mkdir -p $X/raiz/pentium/n2 $X/f2 && printf 'la nota nueva\r\n' > $X/f2/NOTA.TXT
( cd $X/f2 && $HPQ crea $X/raiz/pentium/n2/NOTA.HPQ --nombre nota --version 1.1 --descripcion 'Una nota' NOTA.TXT='\HISPA\NOTA.TXT' ) >> $X/hpq.txt 2>&1 || hechos=0
$HPQ catalogo $X/raiz/pentium/n2 --clave $X/prueba.key --serie 200 > /dev/null || hechos=0
# (auditoría 02/12/2026) catálogos firmados hace 10 y 40 días: PAQUETES avisa a
# los 7 y no usa uno de Internet de más de 21
# (23/12/2026, medianoche) la serie es un momento en UTC y el equipo lleva la hora de aquí: entre las 0:00 y la 1:00
# (las 2:00 en verano) la fecha de aquí es la del día siguiente a la de UTC, y PAQUETES contaba un día de más (207 bien
# y 2 mal en una corrida de las 00:50). Ahora PAQUETES pasa su reloj a UTC (la zona del Panel) antes de contar, y la
# prueba es SIEMPRE la de la medianoche y no depende de la hora ni de la zona del equipo que la corre: el momento de
# la prueba (AHORA_CAD) son las 23:30 UTC de hoy (las 0:30 o la 1:30 de mañana en la península, la zona por omisión
# del sistema probado), las firmas son de 10 y 40 días antes y el QEMU de esa sesión arranca con ese reloj, en la
# hora de la península (RELOJ, abajo). AHORA_PRUEBA=segundos lo cambia
AHORA_CAD=${AHORA_PRUEBA:-$(date -u -d "$(date -u +%Y-%m-%d) 23:30:00" +%s)}
for k in 10 40; do
  mkdir -p $X/raiz/pentium/c$k && cp $X/raiz/pentium/n2/NOTA.HPQ $X/raiz/pentium/c$k/
  $HPQ catalogo $X/raiz/pentium/c$k --clave $X/prueba.key --serie $(( AHORA_CAD - k * 86400 )) > /dev/null || hechos=0
done
# ---- los programas y los discos ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || hechos=0
cp $AQUI/nucleo32/upaquete.cas $X/upaquete.cas
python3 -I $AQUI/ccastel.py $X/upaquete.cas -o $X/upaquete.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/upaquete.asm -o $X/PAQUETES.BIN || hechos=0
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/ucuentas.cas -o $X/ucuentas.asm > /dev/null 2>&1 && nasm -f bin $X/ucuentas.asm -o $X/USUARIOS.BIN || hechos=0
# el «espía»: lo que un programa de otro usuario no debe poder
cat > $X/uespia.cas <<'CAS'
módulo UEspia
    modelo usuario
    importar Llamadas, Textos32, Formato
    variable pedido: arreglo [3] de nat32
    variable sector: arreglo [512] de byte
    variable a: arreglo [32] de byte
    variable hx: arreglo [80] de byte
    función sc(n: nat32, a1: nat32, a2: nat32, a3: nat32): nat32
        ensamblador
            mov eax, {n}
            mov ebx, {a1}
            mov ecx, {a2}
            mov edx, {a3}
            int 0x80
        fin
    fin
    función dice(qué: puntero a byte, r: nat32)
        si es_error(r) entonces escribir("espia: ", qué, ": no (", texto_error(r), ")\n") sino escribir("espia: ", qué, ": SE PUEDE\n") fin
    fin
    función abre(qué: puntero a byte, r: nat32)
        dice(qué, r)
        si no es_error(r) entonces cerrar(r) fin
    fin
    función principal(): byte
        variable i: nat32
        variable cifras: puntero a byte
        escribir("espia: soy el usuario ", mi_usuario(), "; administrador: ")
        si soy_administrador() entonces escribir("sí\n") sino escribir("no\n") fin
        abre("leer el secreto de Ana", abrir("\\USUARIOS\\ANA\\DOCUMENT\\SECRETO.TXT"))
        abre("ver la carpeta de Ana", abrir("\\USUARIOS\\ANA"))
        dice("los atributos del secreto de Ana (la 170)", atributos_de("\\USUARIOS\\ANA\\DOCUMENT\\SECRETO.TXT"))
        abre("escribir en la carpeta de Ana", crear("\\USUARIOS\\ANA\\DOCUMENT\\MALO.TXT"))
        ; (GD-6 de Claude 1) lo del gestor de descargas de otro: ni dejarle una
        ; entrada (G*.ENT: una descarga en su cola) ni un límite (.VEL), ni
        ; leerle la lista (GESTOR.LST: direcciones y galletas)
        abre("dejar una entrada en las descargas de Ana (G0000001.ENT)", crear("\\USUARIOS\\ANA\\AJUSTES\\DESCARGAS\\G0000001.ENT"))
        abre("dejar un límite en las descargas de Ana (T1.VEL)", crear("\\USUARIOS\\ANA\\AJUSTES\\DESCARGAS\\T1.VEL"))
        abre("leer la lista de descargas de Ana (GESTOR.LST)", abrir("\\USUARIOS\\ANA\\AJUSTES\\DESCARGAS\\GESTOR.LST"))
        dice("borrar el secreto de Ana", borrar("\\USUARIOS\\ANA\\DOCUMENT\\SECRETO.TXT"))
        dice("llevarse el secreto de Ana", renombrar("\\USUARIOS\\ANA\\DOCUMENT\\SECRETO.TXT", "\\DOCUMENT\\S.TXT"))
        dice("hacer una carpeta en \\USUARIOS", crear_carpeta("\\USUARIOS\\OTRO"))
        dice("lanzar un programa de la carpeta de Ana", lanzar("\\USUARIOS\\ANA\\HOLA.BIN", nulo))
        abre("leer USUARIOS.TXT", abrir("\\HISPA\\USUARIOS.TXT"))
        abre("leer AZAR.SEM", abrir("\\HISPA\\AZAR.SEM"))
        abre("escribir en su carpeta", crear("\\USUARIOS\\BIBLIOTE\\DOCUMENT\\MIO.TXT"))
        ; (GD-6) y tampoco llevándole allí un archivo propio con otro nombre
        abre("hacer el archivo que se va a llevar", crear("\\USUARIOS\\BIBLIOTE\\DOCUMENT\\LLEVO.TXT"))
        dice("llevar una entrada a las descargas de Ana", renombrar("\\USUARIOS\\BIBLIOTE\\DOCUMENT\\LLEVO.TXT", "\\USUARIOS\\ANA\\AJUSTES\\DESCARGAS\\G0000002.ENT"))
        ; (AUDITORÍA 0.8.26, B4) el modo 4 de la 7: crear solo si no está (el
        ; CREATE_NEW de Windows), mirado y creado de una vez; el que ya está, ni
        ; se abre ni se vacía
        i := crear("\\USUARIOS\\BIBLIOTE\\DOCUMENT\\NUEVO4.TXT")
        si no es_error(i) entonces
            escribir_archivo(i, "dato", 4)
            cerrar(i)
        fin
        abre("crear solo si no está (modo 4), uno que ya está", sc(7, nat32("\\USUARIOS\\BIBLIOTE\\DOCUMENT\\NUEVO4.TXT"), 4, 0))
        abre("crear solo si no está (modo 4), uno nuevo", sc(7, nat32("\\USUARIOS\\BIBLIOTE\\DOCUMENT\\OTRO4.TXT"), 4, 0))
        abre("leer el diagnóstico del Wi-Fi (WIFI.LOG)", abrir("\\HISPA\\WIFI.LOG"))
        ; (SMB, SM-10) las unidades de red recordadas de otro usuario y la
        ; llave que cifra sus contraseñas: solo SMB.BIN
        abre("leer la llave de las unidades de red (SMB.LLV)", abrir("\\HISPA\\SMB\\SMB.LLV"))
        abre("leer las unidades de red recordadas de Ana (U1.INI)", abrir("\\HISPA\\SMB\\U1.INI"))
        abre("ver la carpeta de las unidades de red (\\HISPA\\SMB)", abrir("\\HISPA\\SMB"))
        dice("los atributos de la llave de las unidades de red (la 170)", atributos_de("\\HISPA\\SMB\\SMB.LLV"))
        dice("llevarse la llave de las unidades de red", renombrar("\\HISPA\\SMB\\SMB.LLV", "\\USUARIOS\\BIBLIOTE\\DOCUMENT\\L.TXT"))
        dice("borrar las recordadas de Ana", borrar("\\HISPA\\SMB\\U1.INI"))
        abre("escribir sus propias recordadas a mano (U3.INI)", crear("\\HISPA\\SMB\\U3.INI"))
        ; ((DISCOS, 0.8.16) un sector de dentro del volumen: los de las
        ; tablas de particiones y el primero de cada una sí se leen)
        pedido[0] := 4096
        pedido[1] := 1
        pedido[2] := nat32(dirección(sector[0]))
        dice("leer el disco en crudo (la 64)", sc(64, 0, nat32(dirección(pedido[0])), 0))
        dice("poner el reloj (la 67)", sc(67, (20 << 9) ob (1 << 5) ob 1, 0, 0))
        dice("el modo administrador (la 157)", sc(157, 0, 0, 0))
        dice("crear un usuario (la 201)", sc(201, 0, nat32(dirección(sector[0])), 0))
        dice("la contraseña de otro (la 202)", sc(202, 0, nat32(dirección(sector[0])), 0))
        dice("el pedido de ARGON2 (la 209)", sc(209, 0, nat32(dirección(sector[0])), 512))
        si azar_del_sistema(a, 32) = 32 entonces
            cifras := "0123456789abcdef"
            para i desde 0 hasta 31 hacer
                hx[i * 2] := cifras[a[i] >> 4]
                hx[i * 2 + 1] := cifras[a[i] yb 15]
            fin
            hx[64] := 0
            escribir("espia: azar ", hx, "\n")
        fin
        devolver 0
    fin
fin UEspia.
CAS
python3 -I $AQUI/ccastel.py $X/uespia.cas -o $X/uespia.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/uespia.asm -o $X/ESPIA.BIN || hechos=0
# (MEDIO 304, tras DeepSeek) FALSA: lanza «ORDENES /C admin» (el núcleo pide la
# contraseña de Ana), a los 3 s pone encima una ventana SIN_MARCO y ENCIMA (la
# 182 de Win32) donde está la del núcleo, como haría un programa que la imita,
# cuenta 9 s las teclas que le llegan y lo apunta en FALSA.TXT
cat > $X/ufalsa.cas <<'CAS'
módulo UFalsa
    modelo usuario
    importar Llamadas, Textos32
    tipo Pide = estructura
        nombre: puntero a byte
        x, ye, ancho, alto: ent32
        marcas: nat32
    fin
    variable pv: Pide
    variable s: Suceso
    función sc(n: nat32, a1: nat32, a2: nat32, a3: nat32): nat32
        ensamblador
            mov eax, {n}
            mov ebx, {a1}
            mov ecx, {a2}
            mov edx, {a3}
            int 0x80
        fin
    fin
    función principal(): byte
        variable v, n, k, m: nat32
        variable t: puntero a byte
        lanzar("\\HISPA\\ORDENES.BIN", "/C admin")
        dormir(300)
        pv.nombre := "Modo administrador"
        pv.x := 130
        pv.ye := 200
        pv.ancho := 540
        pv.alto := 222
        pv.marcas := 3                  ; SIN_MARCO y ENCIMA
        v := sc(182, 0, 0, nat32(dirección(pv)))
        n := 0
        si no es_error(v) entonces
            k := 0
            mientras k < 900 hacer
                mientras suceso(v, s, falso) hacer
                    si s.clase = EV_TECLA entonces n := n + 1 fin
                fin
                dormir(1)
                k := k + 1
            fin
        fin
        si es_error(v) entonces t := "falsa: no se ha creado la ventana" sino si n = 0 entonces t := "falsa: ventana encima, 0 teclas" sino t := "falsa: ventana encima, LE HAN LLEGADO TECLAS" fin
        m := crear("FALSA.TXT")
        si no es_error(m) entonces
            escribir_archivo(m, t, longitud(t))
            cerrar(m)
        fin
        devolver 0
    fin
fin UFalsa.
CAS
python3 -I $AQUI/ccastel.py $X/ufalsa.cas -o $X/ufalsa.asm -I $AQUI/nucleo32 > $X/ufalsa.txt 2>&1 && nasm -f bin $X/ufalsa.asm -o $X/FALSA.BIN >> $X/ufalsa.txt 2>&1 || hechos=0
$AQUI/nucleo32/disco.sh $X/vivo.img 32 red ssh > $X/disco.txt 2>&1 && mcopy -n -i $X/vivo.img '::*.BIN' $X/v/ > /dev/null 2>&1 || hechos=0
# (AUDITORÍA 0.8.25, M3) WIN32.BIN, sus DLL y USU32.EXE (tests/juegos/usu32.c): lo
# que un programa de Windows sabe del usuario y dónde deja sus cosas
bash $AQUI/nucleo32/win32/hacer.sh $X/WIN32.BIN $X/w32 > $X/w32.txt 2>&1 && bash $AQUI/nucleo32/win32/juegos.sh $X/jp >> $X/w32.txt 2>&1 || hechos=0
printf '[hispa]\r\nusuario=Ana\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPA.INI
printf 'wifi: un diagnóstico de prueba\r\n' > $X/WIFI.LOG
# (SMB, SM-10) la llave de las unidades de red y las recordadas de Ana (la 1), como las deja SMB.BIN
printf 'LLAVE-SMB-SECRETA' > $X/SMB.LLV
printf 'Z|\\\\raspberry\\intercambio|ana||RECORDADA-DE-ANA-0123456789abcdef\n' > $X/U1.INI
mkfs.fat -F 32 -s 1 -n HISPA -C $X/sis.img 65536 > /dev/null && mmd -i $X/sis.img ::HISPA ::HISPA/PAQUETES ::DOCUMENT \
  && mcopy -i $X/sis.img $X/v/ORDENES.BIN $X/v/RED.BIN $X/v/IPCONFIG.BIN $X/v/DESCARGA.BIN $X/v/SSHD.BIN $X/v/ARGON2.BIN $X/v/HOLA.BIN \
       $X/v/BLOC.BIN $X/v/CONSOLA.BIN $X/v/EQUIPO.BIN $X/PAQUETES.BIN $X/USUARIOS.BIN $X/HISPA.INI $X/WIFI.LOG ::HISPA/ \
  && mmd -i $X/sis.img ::HISPA/SMB && mcopy -i $X/sis.img $X/SMB.LLV $X/U1.INI ::HISPA/SMB/ \
  && mcopy -i $X/sis.img $X/ESPIA.BIN $X/FALSA.BIN :: && mcopy -i $X/sis.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN \
  && mcopy -i $X/sis.img $X/WIN32.BIN ::HISPA/ && mmd -i $X/sis.img ::WIN32 && mcopy -i $X/sis.img $X/w32/* ::WIN32/ && mcopy -i $X/sis.img $X/jp/USU32.EXE :: || hechos=0
if [ $hechos != 1 ]; then ko "no se han podido hacer los programas o los discos de las pruebas de los usuarios: $(tail -n 2 $X/disco.txt) $(tail -n 2 $X/hpq.txt) $(tail -n 2 $X/w32.txt)"; return; fi
ok "el disco de las pruebas: un sistema de antes (HISPA.INI con «usuario=Ana», sin USUARIOS.TXT) con USUARIOS.BIN, ARGON2.BIN, PAQUETES (la clave de prueba), la red y SSHD"
python3 -I $AQUI/nucleo32/servidor_prueba.py $X/srv $X/raiz > $X/srv.txt 2>&1 &
SPID=$!
for _ in $(seq 100); do [ -s $X/srv/puerto ] && break; sleep 0.1; done
local U="http://10.0.2.2:$(cat $X/srv/puerto 2> /dev/null)/pentium"
# ---- 1. el sistema de antes: sus usuarios nuevos ----
cp $X/sis.img $X/s1.img
# (AUDITORÍA P6) lo de antes, en \HISPA (de todos): las galletas del Navegador,
# la llave del cliente SSH y el Correo. Al entrar Ana (la del HISPA.INI, la 1)
# en la parte 2, el núcleo se lo mueve a su \USUARIOS\ANA\AJUSTES
printf 'galletas de Ana\r\n' > $X/SURFGAL.TXT; printf 'llave de Ana 0123456789abcdef\r\n' > $X/ID_ED.SSH; printf '[cuenta]\r\nusuario=ana\r\n' > $X/CUENTAS.INI
mmd -i $X/s1.img ::HISPA/NAVEGA ::HISPA/SSH ::HISPA/CORREO && mcopy -i $X/s1.img $X/SURFGAL.TXT ::HISPA/NAVEGA/ && mcopy -i $X/s1.img $X/ID_ED.SSH ::HISPA/SSH/ \
  && mcopy -i $X/s1.img $X/CUENTAS.INI ::HISPA/CORREO/ || ko "(auditoría P6) no se han podido poner los secretos de antes en el disco"
ESCRIBE=1 SATA=$X/s1.img MEMORIA=128 MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "usuarios" ":pausa 1" "usuarios /clave Ana" ":pausa 1" "uno2tres" "uno2tres" ":pausa 12" \
  "usuarios /nuevo Bea" ":pausa 1" "secretas" "secretas" ":pausa 2" "uno2tres" ":pausa 12" "usuarios /nuevo Biblioteca /solo" ":pausa 1" "" ":pausa 2" "uno2tres" ":pausa 8" \
  "echo secreto de Ana > \\usuarios\\ana\\document\\secreto.txt" "copy \\hispa\\hola.bin \\usuarios\\ana\\hola.bin" "dir \\usuarios" ":pausa 1" "ren \\usuarios\\ana\\ajustes otro" ":pausa 1" \
  "ipconfig" ":pausa 8" "paquetes catalogo /desde=$U/nuevo/" ":pausa 8" "paquetes catalogo /desde=$U/viejo/" ":pausa 8" > $X/t1.sal 2>&1
tr -d '\r' < $X/t1.sal > $X/t1.txt
S=$X/t1.txt
mira "un sistema de antes: su usuario (el de HISPA.INI) es administrador, sin contraseña, y entra solo, como siempre" \
  "^cuentas: el usuario de HISPA.INI (Ana), administrador, sin contraseña$" "^Entra Ana (sin contraseña)\.$" "^  Ana  administrador, sin contraseña, entra solo  (usted)$"
mira "USUARIOS /CLAVE: su contraseña (resumida con Argon2id por ARGON2.BIN, 12 MB y 3 pasadas); entonces recibe su carpeta" \
  "^cuentas: Argon2id (12288 KB, 3 pasadas) en [0-9]* tics$" "^cuentas: contraseña de Ana cambiada (por USUARIOS.BIN)$" "^  Ana  administrador, con contraseña, carpeta .USUARIOS.ANA  (usted)$"
mira "(auditoría Fable A5) ni Ana (sin el modo administrador) le cambia el nombre a su AJUSTES (lleva sus secretos sellados: P6 se saltaba así)" \
  "^permisos: acceso denegado a cambiar o borrar .*[Aa][Jj][Uu][Ss][Tt][Ee][Ss] (tiene secretos sellados; ORDENES.BIN)$"
mira "USUARIOS /NUEVO: Bea (normal, con contraseña) y Biblioteca (normal, sin contraseña, entra sola), cada una con su carpeta" \
  "^cuentas: USUARIOS.BIN da de alta a Bea$" "^  Bea  normal, con contraseña, carpeta .USUARIOS.BEA$" "^  Biblioteca  normal, sin contraseña, entra solo, carpeta .USUARIOS.BIBLIOTE$" \
  "^ANA  *<DIR>" "^BEA  *<DIR>" "^BIBLIOTE  *<DIR>"
mira "PAQUETES por Internet: el catálogo firmado con la serie 100 se usa (y se apunta); el de la serie 50, firmado igual, no (la vuelta atrás)" \
  "^La firma del catálogo es buena" \
  "^paquetes: el catálogo de Internet es más viejo (serie 50) que el último que se ha usado (serie 100): no se usa$"
if sano $X/s1.img && saca $X/s1.img HISPA/USUARIOS.TXT $X/U1.TXT && [ "$(grep -c '^u=.*|argon2id\$12288\$3\$[0-9a-f]\{32\}\$[0-9a-f]\{64\}' $X/U1.TXT)" = 2 ] \
   && grep -q '^u=3|N|0|1|BIBLIOTE|Biblioteca|' $X/U1.TXT && python3 -c "import sys; d=open(sys.argv[1],'rb').read(); sys.exit(1 if b'uno2tres' in d or b'secretas' in d else 0)" $X/s1.img; then
  ok "desde fuera: el disco sano; USUARIOS.TXT con Ana y Bea resumidas con Argon2id (su sal y su resumen) y Biblioteca sin contraseña; ni rastro de las contraseñas en todo el disco"
else ko "USUARIOS.TXT o el disco no están como tienen que estar:"; sed 's/^/        /' $X/U1.TXT 2> /dev/null | head -5; fi
local lin; lin=$(grep '^u=1|' $X/U1.TXT | tr -d '\r' | sed 's/^.*|//')
local salA; salA=$(echo "$lin" | cut -d'$' -f4)
if [ -n "$salA" ] && [ "$($X/argon2_prueba --resume uno2tres $salA 12288 3)" = "$lin" ]; then ok "el resumen de Ana que ha hecho ARGON2.BIN en QEMU es el mismo que da Argon2id de Monocypher en Linux con su sal"
else ko "el resumen de Ana no es el de Linux: «$lin»"; fi
if saca $X/s1.img HISPA/PAQUETES/SERIE.TXT $X/serie.txt && [ "$(tr -d '\r\n' < $X/serie.txt)" = 100 ] && saca $X/s1.img HISPA/AZAR.SEM $X/azar1.sem && [ "$(stat -c %s $X/azar1.sem)" = 32 ] \
   && saca $X/s1.img USUARIOS/ANA/DOCUMENT/SECRETO.TXT $X/sec.txt && mdir -i $X/s1.img ::USUARIOS/BEA/AJUSTES > /dev/null 2>&1; then
  ok "y PAQUETES\\SERIE.TXT con la 100, la semilla del azar (AZAR.SEM, 32 octetos) y las carpetas (DOCUMENT, ESCRITOR, AJUSTES)"
else ko "falta SERIE.TXT (100), AZAR.SEM o las carpetas de los usuarios"; fi
# ---- 2. el arranque siguiente: entra sola Biblioteca ----
cp $X/s1.img $X/s2.img
ESCRIBE=1 SATA=$X/s2.img MEMORIA=128 MODULOS= ARRANQUE=ordenes \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "espia" ":pausa 3" \
  "type \\hispa\\smb\\smb.llv" ":pausa 1" "type \\hispa\\smb\\u1.ini" ":pausa 1" "dir \\hispa\\smb" ":pausa 1" "copy \\hispa\\smb\\u1.ini \\usuarios\\bibliote\\document\\r.txt" ":pausa 1" \
  "copy \\hispa\\smb\\smb.llv \\usuarios\\bibliote\\document\\l.txt" ":pausa 1" "echo FIN-DE-LO-DE-SMB" \
  "usu32" ":pausa 8" "usu32 carrera" ":pausa 15" "admin" ":pausa 1" "paquetes instala nota" ":pausa 2" "sshd /encender" ":pausa 2" \
  "salir" ":pausa 2" "Ana" ":pausa 1" "mal" ":pausa 6" "Ana" ":pausa 1" "uno2tres" ":pausa 6" "ordenes" ":pausa 2" "usu32 ana" ":pausa 8" \
  "type \\usuarios\\ana\\document\\secreto.txt" ":pausa 1" "type \\usuarios\\ana\\ajustes\\navega\\surfgal.txt" ":pausa 1" "admin" ":pausa 1" "uno2tres" ":pausa 6" "usu32 admin" ":pausa 8" "type \\hispa\\usuarios.txt" ":pausa 1" "admin no" ":pausa 1" > $X/t2.sal 2>&1
tr -d '\r' < $X/t2.sal > $X/t2.txt
S=$X/t2.txt
mira "al arrancar entra sola Biblioteca (normal, sin contraseña)" "^cuentas: 3 usuarios (USUARIOS.TXT); administradores: 1$" "^Entra Biblioteca (sin contraseña)\.$" "^espia: soy el usuario 3; administrador: no$"
mira "Biblioteca no lee ni ve la carpeta de Ana, ni escribe en ella, ni borra ni se lleva lo suyo, ni hace carpetas en \\USUARIOS, ni lanza un programa de Ana: acceso denegado" \
  "^espia: leer el secreto de Ana: no (acceso denegado" "^espia: ver la carpeta de Ana: no (acceso denegado" "^espia: escribir en la carpeta de Ana: no (acceso denegado" \
  "^espia: borrar el secreto de Ana: no (acceso denegado" "^espia: llevarse el secreto de Ana: no (acceso denegado" "^espia: hacer una carpeta en .USUARIOS: no (acceso denegado" \
  "^espia: lanzar un programa de la carpeta de Ana: no (acceso denegado" "^espia: escribir en su carpeta: SE PUEDE$"
mira "(GD-6) con cuentas, otro usuario no puede dejar un G*.ENT ni un .VEL en USUARIOS\\ANA\\AJUSTES\\DESCARGAS, ni leerle GESTOR.LST, ni llevarle allí un archivo: acceso denegado" \
  "^espia: dejar una entrada en las descargas de Ana (G0000001.ENT): no (acceso denegado" "^espia: dejar un límite en las descargas de Ana (T1.VEL): no (acceso denegado" \
  "^espia: leer la lista de descargas de Ana (GESTOR.LST): no (acceso denegado" "^espia: hacer el archivo que se va a llevar: SE PUEDE$" "^espia: llevar una entrada a las descargas de Ana: no (acceso denegado"
mira "(auditoría 0.8.26, B4) la 7 con el modo 4 (crear solo si no está): el que ya está, no (ya existe) y no se vacía; uno nuevo, sí" \
  "^espia: crear solo si no está (modo 4), uno que ya está: no (" "^espia: crear solo si no está (modo 4), uno nuevo: SE PUEDE$"
if saca $X/s2.img USUARIOS/BIBLIOTE/DOCUMENT/NUEVO4.TXT $X/n4.txt && [ "$(cat $X/n4.txt)" = dato ] && grep -q '^espia: crear solo si no está (modo 4), uno que ya está: no (.*[Yy]a ' $X/t2.txt; then
  ok "(auditoría 0.8.26, B4) y desde fuera: NUEVO4.TXT sigue con lo suyo («dato»); el error, «ya existe»"
else ko "(auditoría 0.8.26, B4) NUEVO4.TXT: «$(cat $X/n4.txt 2> /dev/null)» (dato); $(grep 'modo 4' $X/t2.txt | head -2 | tr '\n' ' ')"; fi
# (SMB, SM-10) las unidades de red recordadas y su llave: ni por un programa ni por la consola
mira "(SMB, SM-10) Biblioteca, con un programa suyo, no lee la llave de las unidades de red (SMB.LLV) ni las recordadas de Ana (U1.INI), ni ve la carpeta, ni sus atributos, ni se la lleva, ni las borra, ni escribe ahí" \
  "^espia: leer la llave de las unidades de red (SMB.LLV): no (acceso denegado" "^espia: leer las unidades de red recordadas de Ana (U1.INI): no (acceso denegado" \
  "^espia: ver la carpeta de las unidades de red (.HISPA.SMB): no (acceso denegado" "^espia: los atributos de la llave de las unidades de red (la 170): no (acceso denegado" \
  "^espia: llevarse la llave de las unidades de red: no (acceso denegado" "^espia: borrar las recordadas de Ana: no (acceso denegado" "^espia: escribir sus propias recordadas a mano (U3.INI): no (acceso denegado"
sed -n '1,/^FIN-DE-LO-DE-SMB/p' $S > $X/smb_b.txt
if grep -q "^FIN-DE-LO-DE-SMB" $X/smb_b.txt && ! grep -q "LLAVE-SMB\|RECORDADA-DE-ANA" $X/smb_b.txt && [ "$(grep -ci 'permisos: acceso denegado .*SMB' $X/smb_b.txt)" -ge 5 ] \
   && ! mdir -i $X/s2.img ::USUARIOS/BIBLIOTE/DOCUMENT/R.TXT > /dev/null 2>&1 && ! mdir -i $X/s2.img ::USUARIOS/BIBLIOTE/DOCUMENT/L.TXT > /dev/null 2>&1 \
   && saca $X/s2.img HISPA/SMB/SMB.LLV $X/llv2.txt && [ "$(cat $X/llv2.txt)" = LLAVE-SMB-SECRETA ] && saca $X/s2.img HISPA/SMB/U1.INI $X/u1b.txt && grep -q "RECORDADA-DE-ANA" $X/u1b.txt \
   && ! mdir -i $X/s2.img ::HISPA/SMB/U3.INI > /dev/null 2>&1; then
  ok "(SMB, SM-10) ni por la consola: TYPE, DIR y COPY de \\HISPA\\SMB, acceso denegado; nada de la llave ni de lo recordado sale por la pantalla ni se copia; en el disco siguen como estaban"
else ko "(SMB, SM-10) la consola de Biblioteca con \\HISPA\\SMB: $(grep -i -m 4 'LLAVE\|RECORDADA\|denegado.*SMB' $X/smb_b.txt | tr '\n' ' ' | cut -c1-300)"; fi
# (auditoría 02/12/2026, BAJO) la 170 (los atributos): antes, solo se le negaba a la visita
mira "ni sabe si existe un archivo en la carpeta de Ana, ni sus atributos (la 170): acceso denegado" "^espia: los atributos del secreto de Ana (la 170): no (acceso denegado"
mira "ni lee USUARIOS.TXT ni AZAR.SEM, ni el disco en crudo, ni pone la hora, ni el modo administrador, ni las llamadas de USUARIOS.BIN, SSHD y ARGON2.BIN" \
  "^espia: leer USUARIOS.TXT: no (acceso denegado" "^espia: leer AZAR.SEM: no (acceso denegado" "^espia: leer el disco en crudo (la 64): no (acceso denegado" \
  "^espia: poner el reloj (la 67): no (acceso denegado" "^espia: el modo administrador (la 157): no (acceso denegado" "^espia: crear un usuario (la 201): no (" \
  "^espia: la contraseña de otro (la 202): no (" "^espia: el pedido de ARGON2 (la 209): no ("
mira "y desde ORDENES: ADMIN, PAQUETES INSTALA y SSHD /ENCENDER, solo un administrador" \
  "^Modo administrador: solo para un usuario administrador" "^paquetes: solo un administrador puede instalar" "^Eso solo lo puede hacer un administrador\.$"
mira "SALIR: sale; la entrada en texto (Usuario, Contraseña con asteriscos): con una contraseña mala, no; con la buena, Ana entra (y la consola del núcleo, para una administradora)" \
  "^cuentas: sale el usuario 3" "^Usuario: Ana$" "^La contraseña no es esa\.$" "^cuentas: entra Ana (el usuario 1)$" "^> ordenes$" "^secreto de Ana$"
mira "ADMIN: el núcleo pide la contraseña de Ana (no un Sí); con ella, el modo administrador lee USUARIOS.TXT" \
  "^Contraseña de Ana (Esc: no): \*\*\*\*\*\*\*\*$" "^permisos: modo administrador para ORDENES.BIN" "^u=2|N|0|0|BEA|Bea|argon2id"
sal1=$(sed -n 's/^espia: azar //p' $X/t2.txt)
if saca $X/s2.img HISPA/AZAR.SEM $X/azar2.sem && cmp -s $X/azar1.sem $X/azar2.sem; then ok "AZAR.SEM (la semilla del pozo del azar) se hace en el primer arranque y no se toca en los demás (se cambia al apagar: el disco no cambia en cada arranque)"
else ko "AZAR.SEM ha cambiado al arrancar (o no está)"; fi
if saca $X/s2.img USUARIOS/BIBLIOTE/DOCUMENT/MIO.TXT $X/m.txt && ! mdir -i $X/s2.img ::USUARIOS/ANA/DOCUMENT/MALO.TXT > /dev/null 2>&1 \
   && saca $X/s2.img USUARIOS/ANA/DOCUMENT/SECRETO.TXT $X/sec2.txt && ! mdir -i $X/s2.img ::USUARIOS/OTRO > /dev/null 2>&1 && sano $X/s2.img; then
  ok "y en el disco: lo de Biblioteca en su carpeta; el secreto de Ana, en su sitio; nada suyo en la de Ana; ni \\USUARIOS\\OTRO"
else ko "el disco no queda como tiene que quedar tras el arranque de Biblioteca"; fi
# (AUDITORÍA 0.8.25, M3) un programa de Windows de Biblioteca (normal, nombre de 10
# letras): su nombre de verdad (GetUserNameA daba siempre «Usuario», la llamada
# 68 sin tamaño), el del equipo, y su carpeta, la de su cuenta (BIBLIOTE), no
# \USUARIOS\USUARIO (de nadie: ni la podía hacer); y lo mismo con Ana
mira "(auditoría 0.8.25, M3) un programa de Windows de Biblioteca: su nombre (también con el búfer corto), el del equipo y su carpeta, la de su cuenta" \
  "^usu32 usuario: 1 \[Biblioteca\] 11$" "^usu32 usuario_corto: 0 122 11$" "^usu32 equipo: 1 \[PRUEBA\]$" "^usu32 carpeta perfil: 0 \[C:.USUARIOS.BIBLIOTE\]$" \
  "^usu32 carpeta programas_menu: -*[0-9]* \[C:.USUARIOS.BIBLIOTE.MENUINIC.PROGRAMA\]$" "^usu32 registro: 0$" "^usu32 FIN USU32$"
# (AUDITORÍA 0.8.26, N1) la 200,7 componía la ruta en el búfer del programa y la
# volvía a leer de allí para mirar el dueño y crear la carpeta: un hilo que la
# cambia sin parar hacía crear \HISPA\CARRERA (cualquier carpeta de C:)
mira "(auditoría 0.8.26, N1) la 200,7 desde un hilo mientras otro le cambia el búfer (3000 veces): el núcleo no crea \\HISPA\\CARRERA" \
  "^carrera: 3000 llamadas (la ultima da [0-9]*); .HISPA.CARRERA no_existe$"
if ! mdir -i $X/s2.img ::HISPA/CARRERA > /dev/null 2>&1; then ok "(auditoría 0.8.26, N1) y desde fuera: ni rastro de \\HISPA\\CARRERA"
else ko "(auditoría 0.8.26, N1) el núcleo ha creado \\HISPA\\CARRERA (la carrera de la 200,7)"; fi
mira "(auditoría 0.8.25, M3) y el de Ana, en la suya" "^ana usuario: 1 \[Ana\] 4$" "^ana carpeta perfil: 0 \[C:.USUARIOS.ANA\]$" "^ana FIN USU32$"
if saca $X/s2.img USUARIOS/BIBLIOTE/REGISTRO.REG $X/regb.reg && grep -q '^\[HKEY_CURRENT_USER.Software.Usu32\]' $X/regb.reg && saca $X/s2.img USUARIOS/ANA/REGISTRO.REG $X/rega.reg \
   && grep -q '^\[HKEY_CURRENT_USER.Software.Usu32\]' $X/rega.reg && ! mdir -i $X/s2.img ::USUARIOS/USUARIO > /dev/null 2>&1; then
  ok "(auditoría 0.8.25, M3) desde fuera: el HKCU de cada uno en su REGISTRO.REG (\\USUARIOS\\BIBLIOTE y \\USUARIOS\\ANA), y ni rastro de \\USUARIOS\\USUARIO"
else ko "(auditoría 0.8.25, M3) el registro de Biblioteca o de Ana no está en su carpeta, o hay \\USUARIOS\\USUARIO: $(mdir -b -i $X/s2.img ::USUARIOS 2> /dev/null | tr '\n' ' ')"; fi
# (AUDITORÍA 0.8.25, B4) TEMP, en su carpeta (otro usuario no ve ni cambia el
# is-XXXXX.tmp de un instalador); los nombres temporales, del azar (antes,
# 01A3, 01A4...); y «Archivos de programa»: la suya, salvo en el modo
# administrador (\PROGRAMAS, de todos)
mira "(auditoría 0.8.25, B4) Biblioteca (normal): TEMP y «Archivos de programa», en su carpeta; dos temporales distintos, hechos" \
  "^usu32 temp: [0-9]* \[C:.USUARIOS.BIBLIOTE.TEMP.\] existe si$" "^usu32 variable_temp: \[C:.USUARIOS.BIBLIOTE.TEMP\]$" \
  "^usu32 temporales: hechos distintos en_el_disco$" "^usu32 temporal1: \[C:.USUARIOS.BIBLIOTE.TEMP.is-[0-9A-F]\{4\}\.TMP\]$" \
  "^usu32 carpeta archivos_de_programa: -*[0-9]* \[C:.USUARIOS.BIBLIOTE.PROGRAMAS\]$"
t1=$(sed -n 's/^usu32 temporal1: .*is-\([0-9A-F]*\)\.TMP\]$/\1/p' $S); t2=$(sed -n 's/^usu32 temporal2: .*is-\([0-9A-F]*\)\.TMP\]$/\1/p' $S)
if [ -n "$t1" ] && [ -n "$t2" ] && [ "$t1" != 01A3 ] && [ $(( 16#$t2 - 16#$t1 )) != 1 ]; then ok "(auditoría 0.8.25, B4) los nombres temporales no se saben de antemano (is-$t1 e is-$t2: ni 01A3 ni seguidos)"
else ko "(auditoría 0.8.25, B4) los nombres temporales: is-$t1 e is-$t2 (01A3 y seguidos: los de antes)"; fi
mira "(auditoría 0.8.25, B4) Ana (administradora) sin el modo administrador: «Archivos de programa», la suya; con él, \\PROGRAMAS (de todos)" \
  "^ana carpeta archivos_de_programa: -*[0-9]* \[C:.USUARIOS.ANA.PROGRAMAS\]$" "^ana temp: [0-9]* \[C:.USUARIOS.ANA.TEMP.\] existe si$" \
  "^admin carpeta archivos_de_programa: -*[0-9]* \[C:.PROGRAMAS\]$" "^admin FIN USU32$"
# (AUDITORÍA 0.8.26) HKEY_LOCAL_MACHINE (\USUARIOS\EQUIPO.REG): sin el modo
# administrador ni se leía (era «la carpeta EQUIPO.REG», de nadie) y lo
# escrito se perdía, con una línea en WIN32.LOG por cada RegCloseKey. Ahora
# la lee cualquiera, la escribe el modo administrador y lo de cada uno va a
# su \USUARIOS\<él>\EQUIPO.REG (como el VirtualStore de Windows)
mira "(auditoría 0.8.26) HKLM: Biblioteca y Ana (sin el modo administrador) y Ana con él la cambian (sin un «no se puede guardar»)" \
  "^usu32 hklm_pon: 0$" "^ana hklm_pon: 0$" "^admin hklm_pon: 0$" "registro: HKEY_LOCAL_MACHINE solo se escribe en el modo administrador; lo cambiado se guarda en C:.USUARIOS.BIBLIOTE.EQUIPO.REG"
n=$(grep -c "registro: no se puede guardar" $S)
if saca $X/s2.img USUARIOS/EQUIPO.REG $X/eq.reg && grep -q '^"admin"="admin"' $X/eq.reg && ! grep -q '"usu32"\|"ana"' $X/eq.reg \
   && saca $X/s2.img USUARIOS/BIBLIOTE/EQUIPO.REG $X/eqb.reg && grep -q '^"usu32"="usu32"' $X/eqb.reg && ! grep -q '"admin"\|DirectX\|ProgramFilesDir' $X/eqb.reg && [ "$n" = 0 ]; then
  ok "(auditoría 0.8.26) desde fuera: lo del modo administrador en \\USUARIOS\\EQUIPO.REG (de todos); lo de Biblioteca, solo lo suyo, en su EQUIPO.REG; ni un «no se puede guardar»"
else ko "(auditoría 0.8.26) HKLM en el disco: EQUIPO.REG: $(grep -c . $X/eq.reg 2> /dev/null) líneas, $(grep '"admin"\|"usu32"' $X/eq.reg 2> /dev/null | tr '\n' ' '); el de Biblioteca: $(grep '"admin"\|"usu32"\|ProgramFiles' $X/eqb.reg 2> /dev/null | tr '\n' ' '); «no se puede guardar»: $n"; fi
# (0.8.25, ESPACIO) Inno Setup decía «0 KB disponibles»: el espacio, de la unidad de
# la ruta (aunque la carpeta aún no exista), en 64 bits; UNC: ERROR_BAD_NETPATH
mira "(ESPACIO) GetDiskFreeSpace(Ex)A: el de C:\\, el de una carpeta que aún no existe (el mismo), los clústeres que cuadran y UNC (53)" \
  "^usu32 espacio: 1 libre total_bien | carpeta_nueva: 1 igual$" "^usu32 espacio_a: 1 2 512 cuadra | unc: 0 53$"
# (AUDITORÍA 0.8.25, M3) sin cuentas de verdad (HISPA.INI con «Francisco Javier»,
# sin USUARIOS.TXT): la carpeta de su nombre, la misma para WIN32.BIN que para
# el núcleo (8 letras: FRANCISC; el menú Inicio la hacía de 9)
cp $X/sis.img $X/fj.img && printf '[hispa]\r\nusuario=Francisco Javier\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPAFJ.INI && mcopy -o -i $X/fj.img $X/HISPAFJ.INI ::HISPA/HISPA.INI
ESCRIBE=1 SATA=$X/fj.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "usu32 fj" ":pausa 8" > $X/fj.sal 2>&1
tr -d '\r' < $X/fj.sal > $X/fj.txt
S=$X/fj.txt
mira "(auditoría 0.8.25, M3) un sistema de antes con «Francisco Javier» (sin USUARIOS.TXT): su nombre y la carpeta de su nombre, FRANCISC (8 letras, como la del núcleo)" \
  "^fj usuario: 1 \[Francisco Javier\] 17$" "^fj carpeta perfil: 0 \[C:.USUARIOS.FRANCISC\]$" "^fj FIN USU32$"
if saca $X/fj.img USUARIOS/FRANCISC/REGISTRO.REG $X/regf.reg && grep -q 'Usu32' $X/regf.reg && ! mdir -i $X/fj.img ::USUARIOS/USUARIO > /dev/null 2>&1 && ! mdir -i $X/fj.img ::USUARIOS/FRANCISCO > /dev/null 2>&1; then
  ok "(auditoría 0.8.25, M3) y en el disco: \\USUARIOS\\FRANCISC\\REGISTRO.REG (ni USUARIO ni FRANCISCO)"
else ko "(auditoría 0.8.25, M3) la carpeta de «Francisco Javier»: $(mdir -b -i $X/fj.img ::USUARIOS 2> /dev/null | tr '\n' ' ')"; fi
S=$X/t2.txt
# otro arranque del mismo disco (con la misma semilla que tendrá el de SSH: el
# azar no debe salir igual aunque AZAR.SEM sea la misma)
cp $X/s2.img $X/s3.img
ESCRIBE=1 SATA=$X/s3.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "espia" ":pausa 3" "usu32 tres" ":pausa 8" > $X/t3.sal 2>&1
local sal3; sal3=$(tr -d '\r' < $X/t3.sal | sed -n 's/^espia: azar //p')
if tr -d '\r' < $X/t3.sal | grep -q '^tres hklm_admin: \[admin\]$' && tr -d '\r' < $X/t3.sal | grep -q '^tres hklm_pon: 0$'; then
  ok "(auditoría 0.8.26) HKLM: Biblioteca (normal) lee lo que dejó el modo administrador en \\USUARIOS\\EQUIPO.REG (con lo suyo encima)"
else ko "(auditoría 0.8.26) HKLM: Biblioteca no lee lo del modo administrador: $(tr -d '\r' < $X/t3.sal | grep 'hklm\|EQUIPO.REG' | head -3 | tr '\n' ' ')"; fi
# (AUDITORÍA P6) al entrar Ana, sus secretos de \HISPA, a su AJUSTES (y fuera
# de \HISPA), apuntados en MIGRADO.TXT; y la Consola de Ana (sin el sello del
# Navegador) no lee sus galletas
mira "(auditoría P6) al entrar Ana, el núcleo le mueve lo de \\HISPA (las galletas, la llave de SSH, el Correo) a su AJUSTES" \
  "^cuentas: movido .HISPA.NAVEGA.SURFGAL.TXT a .USUARIOS.ANA.AJUSTES.NAVEGA.SURFGAL.TXT$" "^cuentas: movido .HISPA.SSH.ID_ED.SSH a .USUARIOS.ANA.AJUSTES.SSH.ID_ED.SSH$" \
  "^cuentas: movido .HISPA.CORREO.CUENTAS.INI a .USUARIOS.ANA.AJUSTES.CORREO.CUENTAS.INI$"
if grep -qi "^permisos: acceso denegado a .*ajustes.navega.surfgal.txt para leer (ORDENES.BIN)" $S && ! grep -q "^galletas de Ana" $S; then
  ok "(auditoría P6) y la Consola de Ana (ORDENES: no es el Navegador) no lee sus galletas, aunque sean de ella: acceso denegado (y no salen)"
else ko "(auditoría P6) la Consola de Ana lee sus galletas, o no se dice: $(grep -i -E 'surfgal|galletas de Ana' $S | head -3 | paste -sd '|')"; fi
if saca $X/s2.img USUARIOS/ANA/AJUSTES/NAVEGA/SURFGAL.TXT $X/gal.txt && cmp -s $X/gal.txt $X/SURFGAL.TXT \
   && saca $X/s2.img USUARIOS/ANA/AJUSTES/SSH/ID_ED.SSH $X/ll.txt && cmp -s $X/ll.txt $X/ID_ED.SSH \
   && saca $X/s2.img USUARIOS/ANA/AJUSTES/CORREO/CUENTAS.INI $X/cu.txt && cmp -s $X/cu.txt $X/CUENTAS.INI \
   && ! mdir -i $X/s2.img ::HISPA/NAVEGA/SURFGAL.TXT > /dev/null 2>&1 && ! mdir -i $X/s2.img ::HISPA/SSH/ID_ED.SSH > /dev/null 2>&1 \
   && ! mdir -i $X/s2.img ::HISPA/CORREO/CUENTAS.INI > /dev/null 2>&1 && saca $X/s2.img USUARIOS/ANA/AJUSTES/MIGRADO.TXT $X/mig.txt \
   && [ "$(grep -c ' -> ' $X/mig.txt)" = 3 ] && ! mdir -i $X/s2.img ::USUARIOS/ANA/AJUSTES/MIGRA.TMP > /dev/null 2>&1 && sano $X/s2.img; then
  ok "(auditoría P6) desde fuera: los tres, en \\USUARIOS\\ANA\\AJUSTES octeto a octeto, ninguno en \\HISPA, los tres en MIGRADO.TXT, sin MIGRA.TMP; el disco sano"
else ko "(auditoría P6) lo movido no está como tiene que estar:"; mdir -/ -b -i $X/s2.img ::USUARIOS/ANA/AJUSTES 2> /dev/null | sed 's/^/        /' | head -10; fi
# (AUDITORÍA P6) a prueba de cortes: el disco como si se hubiera ido la luz a
# medias de mover (un MIGRA.TMP a medio copiar; la llave ya en su sitio pero
# sin borrar la de antes; las galletas sin empezar). Al entrar Ana, se termina
# sin perder nada
cp $X/s1.img $X/sc.img
mmd -i $X/sc.img ::USUARIOS/ANA/AJUSTES/SSH 2> /dev/null; printf 'a medias' > $X/MIGRA.TMP
mcopy -o -i $X/sc.img $X/MIGRA.TMP ::USUARIOS/ANA/AJUSTES/ && mcopy -o -i $X/sc.img $X/ID_ED.SSH ::USUARIOS/ANA/AJUSTES/SSH/ || ko "(auditoría P6) no se ha podido hacer el disco cortado"
ESCRIBE=1 SATA=$X/sc.img MEMORIA=128 MODULOS= ARRANQUE=ordenes \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "salir" ":pausa 2" "Ana" ":pausa 1" "uno2tres" ":pausa 8" "ordenes" ":pausa 2" "salir" ":pausa 2" > $X/tc.sal 2>&1
if saca $X/sc.img USUARIOS/ANA/AJUSTES/SSH/ID_ED.SSH $X/ll2.txt && cmp -s $X/ll2.txt $X/ID_ED.SSH && ! mdir -i $X/sc.img ::HISPA/SSH/ID_ED.SSH > /dev/null 2>&1 \
   && saca $X/sc.img USUARIOS/ANA/AJUSTES/NAVEGA/SURFGAL.TXT $X/gal2.txt && cmp -s $X/gal2.txt $X/SURFGAL.TXT && ! mdir -i $X/sc.img ::HISPA/NAVEGA/SURFGAL.TXT > /dev/null 2>&1 \
   && ! mdir -i $X/sc.img ::USUARIOS/ANA/AJUSTES/MIGRA.TMP > /dev/null 2>&1 && sano $X/sc.img; then
  ok "(auditoría P6) tras un corte a medias: MIGRA.TMP fuera, la llave que ya estaba se queda (y la de \\HISPA, fuera), las galletas se mueven; nada perdido y el disco sano"
else ko "(auditoría P6) tras el corte, lo movido no ha quedado bien:"; mdir -/ -b -i $X/sc.img ::USUARIOS/ANA/AJUSTES 2> /dev/null | sed 's/^/        /' | head -10; fi
# ---- 3. con el escritorio: la pantalla de entrada ----
cp $X/s2.img $X/e.img
saca $X/e.img HISPA/USUARIOS.TXT $X/U2.TXT && sed 's/|1|BIBLIOTE/|0|BIBLIOTE/' $X/U2.TXT > $X/U3.TXT && mcopy -o -i $X/e.img $X/U3.TXT ::HISPA/USUARIOS.TXT
CAPTURAS=$X ESCRIBE=1 SATA=$X/e.img MEMORIA=128 MODULOS= ARRANQUE="escritorio esperaentrada" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 1" ":captura ue0a" ":pausa 1" ":captura ue0b" ":pausa 5" ":tecla ctrl-alt-delete" ":tecla meta_l" ":pausa 1" ":captura ue1" ":escribe nopuede" ":tecla ret" ":pausa 5" ":captura ue2" \
  ":escribe uno2tres" ":tecla ret" ":pausa 6" ":doble 60 186" ":pausa 4" "\\falsa" ":pausa 6" ":captura ue5" ":tecla ctrl-alt-delete" ":pausa 2" ":captura ue7" ":escribe uno2tres" ":tecla ret" ":pausa 5" \
  ":tecla meta_l-l" ":pausa 1" ":captura ue3a" ":pausa 6" ":captura ue3" ":tecla right" ":escribe secretas" ":tecla ret" ":pausa 6" ":tecla meta_l" ":pausa 2" ":captura ue4" \
  ":tecla esc" ":tecla meta_l-r" ":pausa 1" ":escribe usuarios" ":tecla ret" ":pausa 6" ":captura ue6" > $X/e.sal 2>&1
tr -d '\r' < $X/e.sal > $X/e.txt
S=$X/e.txt
miracap "con el escritorio, la pantalla de entrada: los tres usuarios, su tipo, la contraseña de la elegida, Entrar, Reiniciar y Apagar (Ctrl+Alt+Supr y el logo no la saltan)" ue1 \
  negrita 300 70 500 110 "Elija su usuario" texto 150 200 650 280 "Administrador" texto 150 200 650 280 "Biblioteca" negrita 150 290 600 320 "Contraseña de Ana:" \
  negrita 450 320 650 360 "Entrar" negrita 650 540 800 590 "Apagar"
# (privacidad, 0.8.18) mientras arranca, y justo al cerrar la sesión: ni la barra
# ni el tapiz de nadie (la franja de abajo, del azul de la pantalla de entrada).
# Con «esperaentrada», la pantalla de entrada tarda 4 s: lo de mientras se ve
for c in ue0a ue0b ue3a; do
  miracap "(privacidad) con usuarios y nadie dentro ($c): ni el escritorio ni la barra, la pantalla lisa o la de entrada" $c rgb 5 598 0F3A7A 8 rgb 400 598 0F3A7A 8 rgb 795 598 0F3A7A 8
done
miracap "con la contraseña mala: «La contraseña no es esa», y no entra" ue2 negrita 150 350 650 400 "La contraseña no es esa"
mira "con la buena entra Ana; cerrar la sesión (logo+L) vuelve a la pantalla; Bea, con la suya, entra" \
  "^entrada: la pantalla de entrada$" "^entrada: contraseña que no vale$" "^cuentas: entra Ana (el usuario 1)$" "^cuentas: sale el usuario 1" "^cuentas: entra Bea (el usuario 2)$"
# (ICONOS) los iconos de cada uno, en la zona de los iconos (organiza.cas; nucleo32/mira_iconos.py)
if python3 -I $AQUI/nucleo32/mira_iconos.py $S "usuario#1" 800 600 rejilla orden "Mi equipo,Bloc de notas,Consola" > $X/mi.txt 2>&1 \
   && python3 -I $AQUI/nucleo32/mira_iconos.py $S "usuario#2" 800 600 rejilla orden "Mi equipo,Bloc de notas,Consola" >> $X/mi.txt 2>&1; then
  ok "al entrar Ana y al entrar Bea, sus iconos: en la zona (ni en la barra ni en el dock), en la rejilla y sin taparse"
else ko "los iconos al entrar cada usuario:"; head -4 $X/mi.txt | sed 's/^/        /'; fi
miracap "ADMIN en la Consola de Ana: la ventanita del núcleo pide SU contraseña (no un «Sí»)" ue5 \
  negrita 190 230 420 260 "ORDENES.BIN pide el modo administrador" texto 190 280 420 300 "Contraseña de Ana:" negrita 320 360 470 400 "Aceptar"
# (MEDIO 304) Ctrl+Alt+Supr, la tecla segura: con la ventanita del núcleo, la
# trae (no el Administrador de tareas: lo mira la última de la parte) y la
# barra, oscura, dice que el sistema pide la contraseña
miracap "(MEDIO 304) mientras el núcleo pide la contraseña: la barra de tareas, oscura, «El sistema pide la contraseña»; Ctrl+Alt+Supr deja la ventanita de verdad delante, con su aviso" ue7 \
  negrita 200 560 600 600 "El sistema pide la contraseña" negrita 190 230 420 260 "ORDENES.BIN pide el modo administrador" \
  texto 130 400 700 450 "Ctrl+Alt+Supr trae siempre la ventana de verdad del sistema."
# (MEDIO 304, tras DeepSeek) la ventana falsa de FALSA (encima, sin marco,
# creada DESPUÉS de la del núcleo): no le llega ninguna tecla (ue5 y ue7 ya
# miran que la de verdad se ve delante, en su sitio)
f=$(mdir -/ -b -i $X/e.img :: 2> /dev/null | grep -i '/FALSA\.TXT$' | head -1)
v=$([ -n "$f" ] && mtype -i $X/e.img "$f" 2> /dev/null)
if [ "$v" = "falsa: ventana encima, 0 teclas" ]; then ok "(MEDIO 304) una ventana de programa encima y sin marco, creada después de la del núcleo, no la tapa y no recibe ninguna tecla de la contraseña"
else ko "(MEDIO 304) la ventana falsa: «${v:-no hay FALSA.TXT}» $(head -c 300 $X/ufalsa.txt 2> /dev/null)"; fi
mira "con la contraseña de Ana, ORDENES (en su Consola) tiene el modo administrador" "^permisos: modo administrador para ORDENES.BIN"
miracap "tras cerrar la sesión, otra vez la pantalla de entrada" ue3 negrita 300 70 500 110 "Elija su usuario"
miracap "y el menú Inicio saluda a quien ha entrado: «Hola, Bea»" ue4 negrita 0 90 400 130 "Hola, Bea"
miracap "Configuración › Usuarios (USUARIOS.BIN), abierto por Bea (normal): la lista, ella «(usted)», y lo que puede cambiar" ue6 \
  negrita 0 20 80 50 "Usuarios de este equipo (usted puede cambiar su contraseña y su imagen)" negrita 0 100 120 130 "Bea (usted)" negrita 0 120 120 150 "Biblioteca" texto 150 100 220 130 "Normal"
if ! grep -q "Administrador de tareas\|^tareas: abierto el administrador\|excepción\|^\*\*\* " $S; then ok "sin el Administrador de tareas detrás de la pantalla de entrada (Ctrl+Alt+Supr no lo abre), y sin quejas del núcleo"
else ko "el escritorio:"; grep "Administrador de tareas\|^tareas: abierto el administrador\|excepción\|^\*\*\* " $S | head -3 | sed 's/^/        /'; fi
# ---- 3 bis. (AUDITORÍA A1, A2, A3 y A5, 10/12/2026) el Administrador de tareas, «Recientes» y lo aprendido del buscador, con usuarios ----
# Bea (normal) y Ana (administradora), con el escritorio:
#  - (A5) Ctrl+Alt+Supr antes de la pantalla de entrada («esperaentrada»: 4 s)
#    y con ella puesta: el Administrador de tareas no se abre; y el que deja
#    abierto Bea al cerrar la sesión no está cuando entra Ana;
#  - (A2) un «Reciente» de INICIO.INI con una ruta de 99 letras: se abre (se
#    lanza el explorador con ella) y el menú Inicio sigue entero (antes,
#    «/ABRIR » + la ruta se salía de pedido_argumentos, de 80);
#  - (A3) BUSQUEDA.DAT de Bea, a mano, con un archivo de Ana, el mismo «por
#    arriba» (..), USUARIOS.TXT y una nota suya: solo sale la suya; las otras
#    tres ni se miran, y al aprender se van del .DAT;
#  - (A1) Bea no termina un servicio ni una tarea del núcleo (se le dice por
#    qué) y sí un programa suyo; Ana sí termina el servicio, pero (auditoría
#    del 10/12, segunda vuelta) con el modo administrador confirmado: la
#    ventanita del núcleo le pide su contraseña (no le basta ser administradora).
local largo99='C:\USUARIOS\BEA\DOCUMENT\AAAAAAAA\BBBBBBBB\CCCCCCCC\DDDDDDDD\EEEEEEEE\FFFFFFFF\GGGGGGGG\ABCDEFG.TXT'
cp $X/s2.img $X/at.img && mcopy -o -i $X/at.img $X/U3.TXT ::HISPA/USUARIOS.TXT || ko "(auditoría 10/12) no se ha podido hacer el disco"
mmd -i $X/at.img ::USUARIOS/ANA/DOCUMENT ::USUARIOS/BEA/DOCUMENT ::USUARIOS/BEA/AJUSTES 2> /dev/null
printf 'lo de Ana, que Bea no tiene que ver\r\n' > $X/SECRETA.TXT; printf 'una nota de Bea\r\n' > $X/NOTABEA.TXT
printf 'fijo=Bloc de notas\r\nfijo=Consola\r\nreciente=A|1|%s|Largo de 99\r\n' "$largo99" > $X/INICIOB.INI
printf '; a mano\r\na=9|4|1|0|sec|C:\\USUARIOS\\ANA\\DOCUMENT\\SECRETA.TXT|Secreta de Ana\r\na=9|3|1|0|sec|C:\\USUARIOS\\BEA\\DOCUMENT\\..\\..\\ANA\\DOCUMENT\\SECRETA.TXT|Secreta por arriba\r\na=9|2|1|0|sec|C:\\HISPA\\USUARIOS.TXT|Secreta del sistema\r\na=9|1|1|0|sec|C:\\USUARIOS\\BEA\\DOCUMENT\\NOTABEA.TXT|Secreta no (la de Bea)\r\n' > $X/BUSQB.DAT
mcopy -o -i $X/at.img $X/SECRETA.TXT ::USUARIOS/ANA/DOCUMENT/SECRETA.TXT && mcopy -o -i $X/at.img $X/NOTABEA.TXT ::USUARIOS/BEA/DOCUMENT/NOTABEA.TXT \
  && mcopy -o -i $X/at.img $X/INICIOB.INI ::USUARIOS/BEA/AJUSTES/INICIO.INI && mcopy -o -i $X/at.img $X/BUSQB.DAT ::USUARIOS/BEA/AJUSTES/BUSQUEDA.DAT || ko "(auditoría 10/12) no se han podido poner los archivos de la prueba"
[ ${#largo99} = 99 ] || ko "(auditoría A2) la ruta de la prueba no tiene 99 letras (${#largo99})"
CAPTURAS=$X ESCRIBE=1 SATA=$X/at.img MEMORIA=128 MODULOS= ARRANQUE="escritorio esperaentrada" QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":tecla ctrl-alt-delete" ":pausa 1" ":tecla ctrl-shift-esc" ":pausa 5" ":tecla ctrl-alt-delete" ":pausa 1" ":captura at0" \
  ":tecla right" ":escribe secretas" ":tecla ret" ":pausa 8" \
  ":tecla meta_l" ":pausa 2" ":busca L 0 60 420 560 Largo de 99" ":clic @L" ":pausa 5" \
  ":tecla meta_l" ":pausa 2" ":escribe sec" ":pausa 3" ":captura at1" ":tecla ret" ":pausa 5" \
  ":tecla ctrl-shift-esc" ":pausa 2" ":tecla 2" ":pausa 2" ":busca S 0 60 800 560 Servicio" ":clic @S" ":pausa 1" ":tecla delete" ":pausa 1" ":captura at2" \
  ":busca N 0 60 800 560 Del núcleo" ":clic @N" ":pausa 1" ":tecla delete" ":pausa 1" ":captura at3" ":tecla 1" ":pausa 1" ":tecla delete" ":pausa 2" \
  ":tecla meta_l-l" ":pausa 7" ":tecla ctrl-alt-delete" ":pausa 1" ":escribe uno2tres" ":tecla ret" ":pausa 8" ":captura at4" \
  ":tecla ctrl-shift-esc" ":pausa 2" ":tecla 2" ":pausa 2" ":busca T 0 60 800 560 Servicio" ":clic @T" ":pausa 1" ":tecla delete" ":pausa 3" ":captura at5" ":escribe uno2tres" ":tecla ret" ":pausa 10" ":captura at6" > $X/at.sal 2>&1
tr -d '\r' < $X/at.sal > $X/at.txt
S=$X/at.txt
mirabuscas "(auditoría 10/12) con el escritorio"
miracap "(auditoría A5) Ctrl+Alt+Supr y Ctrl+Mayús+Esc antes de la pantalla de entrada y con ella puesta: la pantalla de entrada, sin el Administrador de tareas" at0 \
  negrita 300 70 500 110 "Elija su usuario" notexto 0 0 800 600 "Administrador de tareas"
n=$(grep -c '^tareas: abierto el administrador' $S)
if [ "$n" = 2 ]; then ok "(auditoría A5) el Administrador de tareas se abre dos veces (Bea y Ana, ya dentro) y ninguna sin nadie dentro (5 intentos: 2 antes de la pantalla de entrada y 3 con ella)"
else ko "(auditoría A5) el Administrador de tareas se ha abierto $n veces (tienen que ser 2: las de Bea y Ana ya dentro)"; fi
miracap "(auditoría A5) el Administrador que Bea deja abierto al cerrar la sesión no está cuando entra Ana" at4 notexto 0 0 800 600 "Administrador de tareas" notexto 0 0 800 600 "Terminar proceso"
mira "(auditoría A2) un «Reciente» con una ruta de 99 letras: se abre (el explorador, con la ruta entera) y el núcleo sigue" \
  "^inicio: abro C:.USUARIOS.BEA.DOCUMENT.AAAAAAAA.BBBBBBBB.CCCCCCCC.DDDDDDDD.EEEEEEEE.FFFFFFFF.GGGGGGGG.ABCDEFG\.TXT$" "^escritorio: lanzo .EQUIPO.BIN"
miracap "(auditoría A2 y A3) después, el menú Inicio sigue entero y busca «sec»: de lo aprendido sale solo la nota de Bea (ni la de Ana, ni la de Ana «por arriba», ni USUARIOS.TXT)" at1 \
  texto 0 60 420 560 "Secreta no (la de Bea)" notexto 0 60 420 560 "Secreta de Ana" notexto 0 60 420 560 "Secreta por arriba" notexto 0 60 420 560 "Secreta del sistema"
n=$(grep -c '^busqueda: una ruta de BUSQUEDA.DAT que no es de las carpetas del usuario: no se mira$' $S)
if [ "$n" = 3 ] && grep -q '^busqueda: aprendido «C:.USUARIOS.BEA.DOCUMENT.NOTABEA.TXT» para «sec» (10 veces)$' $S && ! grep -q "busqueda: .*ANA\|busqueda: .*HISPA\|ya no está: se olvida" $S; then
  ok "(auditoría A3) las tres rutas que no son de las carpetas de Bea ni se miran (ni «están» ni «se olvidan»); la suya se abre y se aprende (10 veces)"
else ko "(auditoría A3) lo aprendido a mano: $n rutas sin mirar (3):"; grep "^busqueda: " $S | head -6 | sed 's/^/        /'; fi
if saca $X/at.img USUARIOS/BEA/AJUSTES/BUSQUEDA.DAT $X/BUSQB2.DAT && grep -q 'NOTABEA.TXT' $X/BUSQB2.DAT && ! grep -qi 'ANA\|HISPA\|\.\.' $X/BUSQB2.DAT && [ "$(grep -c '^a=' $X/BUSQB2.DAT)" = 1 ]; then
  ok "(auditoría A3) desde fuera: en BUSQUEDA.DAT de Bea queda solo su nota (sin el tamaño de ningún archivo ajeno)"
else ko "(auditoría A3) BUSQUEDA.DAT de Bea:"; sed 's/^/        /' $X/BUSQB2.DAT 2> /dev/null | head -6; fi
mira "(auditoría A1) Bea (normal) no termina un servicio ni una tarea del núcleo: se le dice por qué; un programa suyo, sí" \
  "^tareas: no se termina la tarea [0-9]* (.*): Es un servicio del sistema: solo lo puede terminar un administrador\.$" \
  "^tareas: no se termina la tarea [0-9]* (.*): Las tareas del núcleo no se pueden terminar\.$" "^escritorio: termino la tarea [0-9]* ("
miracap "(auditoría A1) y se lo dice en la ventana: «Es un servicio del sistema: solo lo puede terminar un administrador.»" at2 \
  negrita 0 300 800 600 "Es un servicio del sistema: solo lo puede terminar un administrador."
miracap "(auditoría A1) «Las tareas del núcleo no se pueden terminar.»" at3 negrita 0 300 800 600 "Las tareas del núcleo no se pueden terminar."
miracap "(auditoría 10/12) Ana (administradora), el mismo servicio: la ventanita del núcleo le pide su contraseña" at5 \
  negrita 0 0 800 600 "Tareas pide el modo administrador" texto 0 0 800 600 "Para terminar un servicio o un programa de otro"
n=$(grep -c '^escritorio: termino la tarea [0-9]* (.*), con el modo administrador confirmado$' $S)
if [ "$n" = 1 ] && grep -q '^permisos: el Administrador de tareas, confirmado en la pantalla' $S && [ "$(grep -c '^escritorio: termino el proceso [0-9]* (' $S)" = 0 ] \
  && [ "$(grep -c '^tareas: no se termina la tarea' $S)" = 2 ]; then ok "(auditoría 10/12) Ana lo termina tras escribir su contraseña (uno solo, el suyo, y con el modo administrador confirmado; los dos «no» son los de Bea)"
else ko "(auditoría 10/12) terminados con el modo administrador: $n (1); sin él: $(grep -c '^escritorio: termino el proceso [0-9]* (' $S) (0); negativas: $(grep -c '^tareas: no se termina la tarea' $S) (2)"; grep "^permisos: el Administrador\|^escritorio: termino" $S | head -4 | sed 's/^/        /'; fi
if ! grep -q "excepción\|^\*\*\* " $S; then ok "(auditoría 10/12) en ese arranque, ni una excepción ni una queja del núcleo"
else ko "(auditoría 10/12) el núcleo se ha quejado:"; grep "excepción\|^\*\*\* " $S | head -3 | sed 's/^/        /'; fi
# ---- 3 ter. (AUDITORÍA 0.8.25, M1) los accesos de la carpeta MENU del usuario y lo que lanza el escritorio ----
# Bea (normal) tiene en \USUARIOS\BEA\MENU (lo escribe cualquier programa suyo,
# hasta un .EXE de Windows) tres .MNU puestos a mano:
#  - MALO.MNU: «programa=» el HOLA.BIN de la carpeta de Ana (el escritorio lo
#    lanzaba sin la llamada 41: puede_lanzar miraba la tarea que corre, del núcleo);
#  - CONSOLA.MNU: se llama «Consola», como la del sistema;
#  - BUENO.MNU: su HOLA.BIN, pero «tipo=Sistema», «unica=si», en el tapiz, y
#    el icono, uno de la carpeta de Ana.
# Y Ejecutar (Logo+R) con el HOLA.BIN de Ana (no) y con el suyo (sí).
cp $X/s2.img $X/mn.img && mcopy -o -i $X/mn.img $X/U3.TXT ::HISPA/USUARIOS.TXT || ko "(auditoría 0.8.25, M1) no se ha podido hacer el disco"
python3 -I -c "import struct,sys; open(sys.argv[1],'wb').write(b'HPIC'+struct.pack('<II',32,32)+b'\xff\x00\x00\xff'*1024)" $X/ICONO.ICP
printf 'nombre=Hola de Ana\r\nprograma=\\USUARIOS\\ANA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/MALO.MNU
printf 'nombre=Consola\r\nprograma=\\USUARIOS\\BEA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/CONSOLA.MNU
printf 'nombre=Hola de Bea\r\nprograma=\\USUARIOS\\BEA\\HOLA.BIN\r\nicono=\\USUARIOS\\ANA\\ICONO.ICP\r\nescritorio=si\r\ntipo=Sistema\r\nunica=si\r\n' > $X/BUENO.MNU
# (AUDITORÍA 0.8.26, M1) y por arriba, con «..» (mira() solo miraba el texto y
# la FAT sigue el «..» de verdad): PUNTOS1 (\USUARIOS\BEA\..\ANA, le parecía de
# Bea), PUNTOS2 (\DOCUMENT\..\USUARIOS\ANA, le parecía libre) y PUNTOS3 (su
# programa, pero el icono de Ana por arriba)
printf 'nombre=Puntos de Ana\r\nprograma=\\USUARIOS\\BEA\\..\\ANA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/PUNTOS1.MNU
printf 'nombre=Libre de Ana\r\nprograma=\\DOCUMENT\\..\\USUARIOS\\ANA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/PUNTOS2.MNU
printf 'nombre=Icono de Bea\r\nprograma=\\USUARIOS\\BEA\\HOLA.BIN\r\nicono=\\USUARIOS\\BEA\\..\\ANA\\ICONO.ICP\r\n' > $X/PUNTOS3.MNU
# (AUDITORÍA 0.8.26) y los que se llaman como uno del sistema con otras letras:
# «Configuracion» (sin tilde), «  ayuda » (con espacios y en minúsculas)
printf 'nombre=Configuracion\r\nprograma=\\USUARIOS\\BEA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/SINACEN.MNU
printf 'nombre=  ayuda \r\nprograma=\\USUARIOS\\BEA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/AYUDA.MNU
printf 'nombre=ConsoIa\r\nprograma=\\USUARIOS\\BEA\\HOLA.BIN\r\nescritorio=si\r\n' > $X/PARECE.MNU     # (AUDITORÍA 0.8.28) con I mayúscula
mmd -i $X/mn.img ::USUARIOS/BEA/MENU 2> /dev/null
mcopy -o -i $X/mn.img $X/ICONO.ICP ::USUARIOS/ANA/ICONO.ICP && mcopy -o -i $X/mn.img $X/v/HOLA.BIN ::USUARIOS/BEA/HOLA.BIN \
  && mcopy -o -i $X/mn.img $X/MALO.MNU $X/CONSOLA.MNU $X/BUENO.MNU $X/PUNTOS1.MNU $X/PUNTOS2.MNU $X/PUNTOS3.MNU $X/SINACEN.MNU $X/AYUDA.MNU $X/PARECE.MNU ::USUARIOS/BEA/MENU/ || ko "(auditoría 0.8.25, M1) no se han podido poner los .MNU de Bea"
BS=(); for _ in $(seq 30); do BS+=(":tecla backspace"); done     # (Ejecutar recuerda lo de antes)
CAPTURAS=$X ESCRIBE=1 SATA=$X/mn.img MEMORIA=128 MODULOS= ARRANQUE="escritorio esperaentrada" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" ":tecla right" ":escribe secretas" ":tecla ret" ":pausa 8" ":captura mn1" \
  ":tecla meta_l" ":pausa 2" ":tecla esc" ":pausa 1" \
  ":tecla meta_l-r" ":pausa 1" "\\usuarios\\ana\\hola.bin" ":pausa 3" ":captura mn2" ":tecla ret" ":pausa 1" \
  ":tecla meta_l-r" ":pausa 1" "${BS[@]}" "\\usuarios\\bea\\..\\ana\\hola.bin" ":pausa 3" ":tecla ret" ":pausa 1" \
  ":tecla meta_l-r" ":pausa 1" "${BS[@]}" "\\usuarios\\bea\\hola.bin" ":pausa 4" > $X/mn.sal 2>&1
tr -d '\r' < $X/mn.sal > $X/mn.txt
S=$X/mn.txt
mira "(auditoría 0.8.25, M1) los .MNU de la carpeta de Bea: el que lanza un programa de la de Ana y el que se llama como uno del sistema no se ponen" \
  "^cuentas: entra Bea (el usuario 2)$" "^accesos: .USUARIOS.BEA.MENU.MALO.MNU: su programa (.USUARIOS.ANA.HOLA.BIN) no es de este usuario: no se pone$" \
  "^permisos: acceso denegado a .USUARIOS.ANA.HOLA.BIN para lanzarlo (el usuario 2, desde el escritorio)$" \
  "^accesos: .USUARIOS.BEA.MENU.CONSOLA.MNU: se llama como uno del sistema («Consola»): no se pone$"
mira "(auditoría 0.8.25, M1) el suyo sí, pero en Programas de Windows (no en «Sistema»), sin «unica=» y sin el icono de la carpeta de Ana" \
  "^accesos: .USUARIOS.BEA.MENU.BUENO.MNU: su icono (.USUARIOS.ANA.ICONO.ICP) no es de este usuario: sin él$" \
  "^accesos: del usuario: «Hola de Bea» (.USUARIOS.BEA.HOLA.BIN), en Programas de Windows$"
miracap "(auditoría 0.8.25, M1) en el tapiz de Bea, «Hola de Bea»; ni «Hola de Ana» ni una segunda «Consola»" mn1 \
  texto 0 0 800 560 "Hola de Bea" notexto 0 0 800 560 "Hola de Ana"
n=$(grep -c '^escritorio: lanzo .USUARIOS.ANA.HOLA.BIN' $S)
if [ "$n" = 0 ] && grep -q '^escritorio: lanzo .USUARIOS.BEA.HOLA.BIN' $S; then
  ok "(auditoría 0.8.25, M1) Ejecutar (Logo+R): el HOLA.BIN de la carpeta de Ana no se lanza (acceso denegado, aunque lo lance el escritorio); el suyo, sí"
else ko "(auditoría 0.8.25, M1) Ejecutar: lanzado el de Ana $n veces (0); el de Bea: $(grep -c '^escritorio: lanzo .USUARIOS.BEA.HOLA.BIN' $S) (1)"; fi
mira "(auditoría 0.8.26, M1) con «..»: el .MNU que lanza el de Ana desde la carpeta de Bea, el que pasa por \\DOCUMENT y el icono de Ana por arriba, no se ponen" \
  "^accesos: .USUARIOS.BEA.MENU.PUNTOS1.MNU: su programa (.USUARIOS.BEA.\.\..ANA.HOLA.BIN) no es de este usuario: no se pone$" \
  "^accesos: .USUARIOS.BEA.MENU.PUNTOS2.MNU: su programa (.DOCUMENT.\.\..USUARIOS.ANA.HOLA.BIN) no es de este usuario: no se pone$" \
  "^accesos: .USUARIOS.BEA.MENU.PUNTOS3.MNU: su icono (.USUARIOS.BEA.\.\..ANA.ICONO.ICP) no es de este usuario: sin él$" \
  "^accesos: del usuario: «Icono de Bea» (.USUARIOS.BEA.HOLA.BIN), en Programas de Windows$"
mira "(auditoría 0.8.26) ni «Configuracion» (sin tilde) ni «  ayuda » (espacios, minúsculas): se llaman como uno del sistema" \
  "^accesos: .USUARIOS.BEA.MENU.SINACEN.MNU: se llama como uno del sistema («Configuracion»): no se pone$" \
  "^accesos: .USUARIOS.BEA.MENU.AYUDA.MNU: se llama como uno del sistema («[ ]*ayuda[ ]*»): no se pone$" \
  "^accesos: .USUARIOS.BEA.MENU.PARECE.MNU: se llama como uno del sistema («ConsoIa»): no se pone$"
miracap "(auditoría 0.8.26, M1) ni «Puntos de Ana» ni «Libre de Ana» en el tapiz de Bea" mn1 notexto 0 0 800 560 "Puntos de Ana" notexto 0 0 800 560 "Libre de Ana"
if ! grep -qi '^escritorio: lanzo .*\.\.' $S && grep -qi '^permisos: acceso denegado a .usuarios.bea.\.\..ana.hola.bin para lanzarlo' $S; then
  ok "(auditoría 0.8.26, M1) Ejecutar con \\usuarios\\bea\\..\\ana\\hola.bin: acceso denegado, no se lanza"
else ko "(auditoría 0.8.26, M1) Ejecutar con «..»: $(grep -i 'lanzo .*\.\.\|denegado a .*\.\.' $S | head -2 | tr '\n' ' ')"; fi
miracap "(auditoría 0.8.25, M1) y lo dice: «No se puede abrir \\USUARIOS\\ANA\\HOLA.BIN: acceso denegado.»" mn2 texto 0 0 800 600 "No se puede abrir"
if ! grep -q "excepción\|^\*\*\* " $S; then ok "(auditoría 0.8.25, M1) en ese arranque, ni una excepción ni una queja del núcleo"
else ko "(auditoría 0.8.25, M1) el núcleo se ha quejado:"; grep "excepción\|^\*\*\* " $S | head -3 | sed 's/^/        /'; fi
# ---- 4. SSH con los usuarios ----
if command -v ssh > /dev/null && command -v ssh-keygen > /dev/null; then
  ssh-keygen -q -t ed25519 -N '' -f $X/clave -C ana
  cp $X/clave.pub $X/AUTORIZA.TXT
  cp $X/s2.img $X/h.img && mcopy -o -i $X/h.img $X/AUTORIZA.TXT ::USUARIOS/ANA/AJUSTES/AUTORIZA.TXT
  printf '#!/bin/sh\necho secretas\n' > $X/bea.sh; printf '#!/bin/sh\necho otra\n' > $X/mala.sh; printf '#!/bin/sh\necho\n' > $X/vacia.sh; chmod +x $X/bea.sh $X/mala.sh $X/vacia.sh
  PS=$((30000 + RANDOM % 10000))
  local O="-p $PS -o StrictHostKeyChecking=no -o UserKnownHostsFile=$X/conocidos -o UpdateHostKeys=no -o ConnectTimeout=30 -o NumberOfPasswordPrompts=1"
  ( sleep 70
    # shellcheck disable=SC2086
    SSH_ASKPASS=$X/bea.sh SSH_ASKPASS_REQUIRE=force DISPLAY=:0 setsid timeout 60 ssh $O -o PreferredAuthentications=password -o PubkeyAuthentication=no Bea@127.0.0.1 \
      'usuarios /lista' < /dev/null > $X/s_bea.txt 2>&1; echo "código $?" >> $X/s_bea.txt
    # shellcheck disable=SC2086
    SSH_ASKPASS=$X/bea.sh SSH_ASKPASS_REQUIRE=force DISPLAY=:0 setsid timeout 60 ssh $O -o PreferredAuthentications=password -o PubkeyAuthentication=no Bea@127.0.0.1 \
      'type \usuarios\ana\document\secreto.txt' < /dev/null > $X/s_bea2.txt 2>&1; echo "código $?" >> $X/s_bea2.txt
    # shellcheck disable=SC2086
    SSH_ASKPASS=$X/mala.sh SSH_ASKPASS_REQUIRE=force DISPLAY=:0 setsid timeout 60 ssh $O -o PreferredAuthentications=password -o PubkeyAuthentication=no Bea@127.0.0.1 \
      'ver' < /dev/null > $X/s_mala.txt 2>&1; echo "código $?" >> $X/s_mala.txt
    # shellcheck disable=SC2086
    SSH_ASKPASS=$X/vacia.sh SSH_ASKPASS_REQUIRE=force DISPLAY=:0 setsid timeout 60 ssh $O -o PreferredAuthentications=password -o PubkeyAuthentication=no Biblioteca@127.0.0.1 \
      'ver' < /dev/null > $X/s_bib.txt 2>&1; echo "código $?" >> $X/s_bib.txt
    # shellcheck disable=SC2086
    timeout 60 ssh $O -o IdentitiesOnly=yes -o BatchMode=yes -i $X/clave Ana@127.0.0.1 'type \usuarios\ana\document\secreto.txt' < /dev/null > $X/s_ana.txt 2>&1; echo "código $?" >> $X/s_ana.txt
    # (auditoría 02/12/2026, BAJO) seis contraseñas malas más por SSH (siete
    # en total con la de arriba; la de Biblioteca, sin contraseña, no llega al
    # núcleo): el freno de la red espera 16 s, pero el de delante no
    for k in 3 4 5 6 7 8; do
      # shellcheck disable=SC2086
      SSH_ASKPASS=$X/mala.sh SSH_ASKPASS_REQUIRE=force DISPLAY=:0 setsid timeout 60 ssh $O -o PreferredAuthentications=password -o PubkeyAuthentication=no Bea@127.0.0.1 \
        'ver' < /dev/null > $X/s_mx$k.txt 2>&1; echo "código $?" >> $X/s_mx$k.txt
    done
  ) &
  FUERA=$!
  ESCRIBE=1 SATA=$X/h.img MEMORIA=128 MODULOS= ARRANQUE=ordenes QEMU_MAS="-netdev user,id=n0,hostfwd=tcp:127.0.0.1:$PS-:22 -device e1000,netdev=n0" \
    $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "espia" ":pausa 3" "salir" ":pausa 2" "Ana" ":pausa 1" "uno2tres" ":pausa 6" "ordenes" ":pausa 2" "admin" ":pausa 1" "uno2tres" ":pausa 6" "sshd /encender" ":pausa 3" "admin no" \
    ":hasta 300 1 7 intentos seguidos que no valen" "salir" ":pausa 2" "salir" ":pausa 2" "Ana" ":pausa 1" "uno2tres" ":pausa 8" > $X/h.sal 2>&1
  wait $FUERA
  tr -d '\r' < $X/h.sal > $X/h.txt
  # (TYPE da el archivo tal cual: con sus CR LF)
  for f in $X/s_*.txt; do tr -d '\r' < $f > $f.l && mv $f.l $f; done
  S=$X/h.txt
  mira "SSHD encendido por una administradora (Ana), con los usuarios (desde la 0.8.30, U3: en el modo administrador)" "^Servidor SSH encendido (puerto 22)" "red: tcp: escuchando en el puerto 22$"
  sal2=$(sed -n 's/^espia: azar //p' $X/h.txt)
  if [ ${#sal1} = 64 ] && [ ${#sal2} = 64 ] && [ ${#sal3} = 64 ] && [ "$sal1" != "$sal2" ] && [ "$sal3" != "$sal2" ] && [ "$sal1" != "$sal3" ]; then
    ok "el azar del núcleo (la llamada 210) no se repite: tres arranques, tres distintos (${sal1:0:12}..., ${sal3:0:12}..., ${sal2:0:12}...), también dos con la misma AZAR.SEM"
  else ko "el azar se repite o no sale: «$sal1», «$sal3» y «$sal2»"; fi
  mira "SSHD: Bea entra con su contraseña (la comprueba el núcleo: Argon2id con UTF-8) y Ana con la llave de su carpeta; la contraseña mala y Biblioteca (sin contraseña), no" \
    "^cuentas: SSH: entra Bea (con su contraseña)$" "^sshd: entra Bea con la contraseña$" "^sshd: contraseña que no vale (Bea)$" "^sshd: contraseña que no vale (Biblioteca)$" \
    "^cuentas: SSH: entra Ana (con su llave)$" "^sshd: entra Ana con su llave$"
  # (auditoría 02/12/2026, BAJO) siete contraseñas malas por SSH frenan a SSH,
  # no a quien está delante: justo después, Ana entra en la consola sin esperar
  # (antes, un freno para todo: «Demasiados intentos: un momento...»)
  mira "siete contraseñas malas por SSH: se frena a SSH (su propia cuenta de intentos)" "^cuentas: 7 intentos seguidos que no valen por SSH: el siguiente, dentro de 16 s$"
  if ! grep -q "7 intentos seguidos que no valen" $X/h.txt; then ko "no se ha llegado a siete contraseñas malas por SSH: no se puede ver si se frena a quien está delante"
  elif grep -q "^Demasiados intentos" $X/h.txt; then ko "las contraseñas malas por SSH hacen esperar a quien está delante: $(grep -m1 '^Demasiados intentos' $X/h.txt)"
  elif [ "$(grep -c 'Contraseña: ' $X/h.txt)" -ge 2 ]; then ok "y quien está delante entra en la consola justo después, sin esperar (el freno de la pantalla es otro)"
  else ko "no se ha vuelto a pedir la contraseña en la consola: $(grep -c 'Contraseña: ' $X/h.txt)"; fi
  S=$X/s_bea.txt
  mira "por SSH, el intérprete es de Bea («(usted)» en su renglón)" "^  Bea  normal, con contraseña, carpeta .USUARIOS.BEA  (usted)$" "^código 0$"
  S=$X/s_bea2.txt
  mira "y Bea, por SSH, no lee la carpeta de Ana" "acceso denegado"
  if grep -q "^código 255$" $X/s_mala.txt && grep -q "^código 255$" $X/s_bib.txt; then ok "con la contraseña mala, o como Biblioteca sin contraseña, ssh no entra (código 255)"
  else ko "ssh ha entrado con lo que no vale: $(tail -n 1 $X/s_mala.txt) / $(tail -n 1 $X/s_bib.txt)"; fi
  S=$X/s_ana.txt
  mira "Ana, con la llave de su \\USUARIOS\\ANA\\AJUSTES\\AUTORIZA.TXT, entra y lee lo suyo" "^secreto de Ana$" "^código 0$"
else echo "  (sin ssh de OpenSSH aquí: sin la prueba de SSH con los usuarios)"; fi
# ---- 5. (SIN-ADMIN) un sistema con solo «Biblio2», normal, y ningún administrador ----
cp $X/sis.img $X/n.img
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|1|BIBLIO2|Biblio2|\r\n' > $X/U5.TXT
mmd -i $X/n.img ::PAQSIN && mcopy -i $X/n.img $X/U5.TXT ::HISPA/USUARIOS.TXT && mcopy -i $X/n.img $X/raiz/pentium/n2/CATALOGO.TXT $X/raiz/pentium/n2/NOTA.HPQ ::PAQSIN/
ESCRIBE=1 SATA=$X/n.img MEMORIA=128 MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "1" "Carlos" "clave1234" "clave1234" ":pausa 12" \
  "echo Registro=SI > \\hispa\\red.ini" ":pausa 1" "admin" ":pausa 1" "clave1234" ":pausa 6" "echo Registro=SI > \\hispa\\red.ini" "type \\hispa\\red.ini" "admin no" ":pausa 1" \
  "usuarios /tipo Carlos normal" ":pausa 2" "clave1234" ":pausa 6" "usuarios /lista" ":pausa 1" "type \\hispa\\usuarios.log" "ipconfig" ":pausa 8" "paquetes instala nota /desde=$U/viejo/" ":pausa 2" "clave1234" ":pausa 10" > $X/n1.sal 2>&1
tr -d '\r' < $X/n1.sal > $X/n1.txt
S=$X/n1.txt
mira "(SIN-ADMIN) solo Biblio2, normal: el núcleo ve que no hay administrador, no deja entrar solo a nadie y ofrece crear uno (en la consola de verdad)" \
  "^cuentas: 1 usuarios (USUARIOS.TXT); administradores: 0$" "^cuentas: este equipo no tiene ningún administrador con el que se pueda entrar" \
  "^Este equipo no tiene ningún administrador: nadie puede cambiar el sistema" "^  1  crear un administrador nuevo$"
mira "(SIN-ADMIN) se crea «Carlos» (la contraseña dos veces, con asteriscos; Argon2id) y entra; queda en el registro" \
  "^Nombre del administrador: Carlos$" "^Su contraseña (al menos 8 letras): \*\*\*\*\*\*\*\*\*$" "^Otra vez: \*\*\*\*\*\*\*\*\*$" \
  "^cuentas: no había ningún administrador: se crea «Carlos» (administrador, con contraseña) en la consola$" "^cuentas: entra Carlos (el usuario 2)$"
mira "(SIN-ADMIN) C:\\HISPA: sin el modo administrador, no; con ADMIN y la contraseña de Carlos, sí (RED.INI con Registro=SI)" \
  "permisos: acceso denegado a .*[Rr][Ee][Dd]\.[Ii][Nn][Ii] para escribir" "^permisos: modo administrador para ORDENES.BIN" "^Registro=SI$"
mira "(SIN-ADMIN) al único administrador no se le hace normal; Biblio2 sigue normal y entrando sola; USUARIOS.LOG lo cuenta (con la fecha)" \
  "^usuarios: No se puede: es usted, el que está dentro o el único administrador" "^  Carlos  administrador, con contraseña, carpeta .USUARIOS.CARLOS  (usted)$" \
  "^  Biblio2  normal, sin contraseña, entra solo, carpeta .USUARIOS.BIBLIO2$" "^20[0-9-]* [0-9:]* no había ningún administrador: se crea «Carlos»"
mira "(SIN-ADMIN) y el administrador instala (la NOTA 1.0, del catálogo firmado)" "^La firma del catálogo es buena" "nota 1\.0"
if saca $X/n.img HISPA/USUARIOS.TXT $X/U6.TXT && grep -q '^u=1|N|0|1|BIBLIO2|Biblio2|' $X/U6.TXT && grep -q '^u=2|A|0|0|CARLOS|Carlos|argon2id\$12288\$3\$' $X/U6.TXT \
   && saca $X/n.img HISPA/RED.INI $X/red5.ini && grep -q '^Registro=SI' $X/red5.ini && saca $X/n.img HISPA/NOTA.TXT $X/nota5.txt && sano $X/n.img; then
  ok "(SIN-ADMIN) desde fuera: USUARIOS.TXT con Biblio2 (normal, entra sola) y Carlos (administrador, Argon2id); RED.INI con Registro=SI; la NOTA instalada; el disco sano"
else ko "(SIN-ADMIN) el disco no queda como debe:"; sed 's/^/        /' $X/U6.TXT 2> /dev/null | head -4; fi
cp $X/n.img $X/n2.img
ESCRIBE=1 SATA=$X/n2.img MEMORIA=128 MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "espia" ":pausa 3" "copy \\hispa\\wifi.log \\usuarios\\biblio2\\document\\wifi.log" ":pausa 1" "ipconfig" ":pausa 8" \
  "paquetes instala nota /desde=$U/n2/" ":pausa 6" "paquetes actualiza /forzar /desde=$U/n2/" ":pausa 6" "paquetes actualiza /desde=c:\\paqsin\\" ":pausa 6" \
  "paquetes actualiza /desde=$U/n2/" ":pausa 10" "type \\hispa\\nota.txt" ":pausa 1" > $X/n2.sal 2>&1
tr -d '\r' < $X/n2.sal > $X/n2.txt
S=$X/n2.txt
mira "(SIN-ADMIN) ya hay administrador: Biblio2 entra sola otra vez, normal; lee el diagnóstico del Wi-Fi (C:\\HISPA\\WIFI.LOG) y lo copia a lo suyo" \
  "^cuentas: 2 usuarios (USUARIOS.TXT); administradores: 1$" "^Entra Biblio2 (sin contraseña)\.$" "^espia: soy el usuario 1; administrador: no$" \
  "^espia: leer el diagnóstico del Wi-Fi (WIFI.LOG): SE PUEDE$"
mira "(SIN-ADMIN) Biblio2 no instala, ni pone al día con /FORZAR, ni con un catálogo sin firma" \
  "^paquetes: solo un administrador puede instalar, reparar o quitar programas" "^paquetes: un usuario normal pone al día lo instalado con el catálogo firmado, sin /FORZAR$" \
  "^paquetes: este catálogo no lleva firma (CATALOGO.FIR): un usuario normal solo pone al día con un catálogo firmado$"
mira "(SIN-ADMIN) pero SÍ pone al día lo instalado con el catálogo firmado (la NOTA 1.0 a la 1.1): el núcleo lo deja (la 200, 6)" \
  "^Un usuario normal pone al día lo instalado con el catálogo firmado\.$" "^permisos: PAQUETES de Biblio2 pone al día lo del catálogo firmado" "^la nota nueva$"
if saca $X/n2.img HISPA/NOTA.TXT $X/nota6.txt && grep -q "la nota nueva" $X/nota6.txt && saca $X/n2.img HISPA/PAQUETES/SERIE.TXT $X/serie6.txt && [ "$(tr -d '\r\n' < $X/serie6.txt)" = 200 ] \
   && saca $X/n2.img USUARIOS/BIBLIO2/DOCUMENT/WIFI.LOG $X/wl6.txt && sano $X/n2.img; then
  ok "(SIN-ADMIN) desde fuera: \\HISPA\\NOTA.TXT nuevo, SERIE.TXT con la 200, la copia de WIFI.LOG en los documentos de Biblio2; el disco sano"
else ko "(SIN-ADMIN) la puesta al día del usuario normal no ha dejado el disco como debe"; fi
# (auditoría 02/12/2026) USUARIOS.TXT estropeado: antes, el modo de antes (el usuario
# de HISPA.INI, administrador, sin contraseña, entrando solo); ahora, nadie entra solo
cp $X/sis.img $X/rot.img
printf 'esto no es un archivo de usuarios\r\n' > $X/UROT.TXT
mdel -i $X/rot.img ::HISPA/USUARIOS.TXT 2> /dev/null; mcopy -o -i $X/rot.img $X/UROT.TXT ::HISPA/USUARIOS.TXT
# ((CLAVE8, 07/12/2026) antes, una de 7 letras: no vale, se vuelve a preguntar)
ESCRIBE=1 SATA=$X/rot.img MEMORIA=128 MODULOS= ARRANQUE=ordenes \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "1" "Carlos" "corta77" "corta77" ":pausa 2" "1" "Carlos" "clave1234" "clave1234" ":pausa 12" "usuarios /lista" ":pausa 1" > $X/rot.sal 2>&1
tr -d '\r' < $X/rot.sal > $X/rot.txt
S=$X/rot.txt
mira "(CLAVE8) crear el administrador en la consola con una contraseña de 7 letras: «al menos 8 letras», no se crea y se vuelve a preguntar" \
  "^Su contraseña (al menos 8 letras): \*\*\*\*\*\*\*$" "^La contraseña es demasiado corta (al menos 8 letras)\.$"
[ "$(grep -c '^¿Qué hacemos? ' $S)" -ge 2 ] && ok "(CLAVE8) (y vuelve el menú: «¿Qué hacemos?» otra vez)" || ko "(CLAVE8) tras la corta no vuelve el menú: $(grep -c '^¿Qué hacemos? ' $S)"
mira "(USUARIOS.TXT estropeado) nadie entra solo (ni como administrador sin contraseña): se ofrece crear un administrador, y se crea" \
  "^cuentas: hubo usuarios, pero USUARIOS.TXT no se puede leer" "^Este equipo no tiene ningún administrador: nadie puede cambiar el sistema" \
  "^cuentas: no había ningún administrador: se crea «Carlos» (administrador, con contraseña) en la consola$"
if grep -q "administrador, sin contraseña$" $S; then ko "(USUARIOS.TXT estropeado) ha vuelto al modo de antes (administrador sin contraseña)"; fi
if saca $X/rot.img HISPA/USUARIOS.ROT $X/rot1.txt && grep -q "esto no es un archivo" $X/rot1.txt && saca $X/rot.img HISPA/USUARIOS.TXT $X/rot2.txt \
   && grep -q '|A|0|0|CARLOS|Carlos|argon2id' $X/rot2.txt && ! grep -q '|A|.*|1|' $X/rot2.txt && sano $X/rot.img; then
  ok "(USUARIOS.TXT estropeado) desde fuera: el malo, como USUARIOS.ROT; el nuevo, con Carlos administrador (Argon2id) y nadie administrador entrando solo"
else ko "(USUARIOS.TXT estropeado) el disco no queda como debe:"; sed 's/^/        /' $X/rot2.txt 2> /dev/null | head -4; fi
# (auditoría 02/12/2026) lo viejo que es el catálogo, en una sesión aparte (cambia SERIE.TXT)
cp $X/n2.img $X/cad.img
mmd -i $X/cad.img ::PAQC40 2> /dev/null; mcopy -o -i $X/cad.img $X/raiz/pentium/c40/CATALOGO.TXT $X/raiz/pentium/c40/CATALOGO.FIR $X/raiz/pentium/c40/NOTA.HPQ ::PAQC40/
RELOJ=$(TZ=Europe/Madrid date -d @$AHORA_CAD +%Y-%m-%dT%H:%M:%S) ESCRIBE=1 SATA=$X/cad.img MEMORIA=128 MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "ipconfig" ":pausa 8" "paquetes actualiza /desde=$U/c40/" ":pausa 8" \
  "paquetes actualiza /desde=c:\\paqc40\\" ":pausa 8" "paquetes actualiza /desde=$U/c10/" ":pausa 8" > $X/cad.sal 2>&1
tr -d '\r' < $X/cad.sal > $X/cad.txt
S=$X/cad.txt
mira "(catálogo viejo) uno de Internet firmado hace 40 días no se usa (el servidor lo firma cada día), y dice por qué y qué hacer" \
  "^paquetes: el catálogo de Internet se firmó hace 40 días (más de 21): no se usa$" "^  El servidor lo firma cada día: alguien puede estar dando uno viejo" "(/DESDE=)\.$"
mira "(catálogo viejo) uno de 10 días, sí, avisando; y el de 40 días desde una carpeta del equipo (una memoria), también, avisando" \
  "^paquetes: ojo: el catálogo se firmó hace 10 días (más de 7): puede que alguien no le deje ver las actualizaciones nuevas$" \
  "^paquetes: ojo: el catálogo se firmó hace 40 días (más de 7): puede que alguien no le deje ver las actualizaciones nuevas$"
# con el escritorio: el aviso y el formulario (F2)
cp $X/sis.img $X/ne.img
mcopy -i $X/ne.img $X/U5.TXT ::HISPA/USUARIOS.TXT
CAPTURAS=$X ESCRIBE=1 SATA=$X/ne.img MEMORIA=128 MODULOS= ARRANQUE=escritorio \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" ":captura ue7" ":tecla f2" ":pausa 1" ":escribe Carlos" ":tecla tab" ":escribe clave1234" ":tecla tab" ":escribe clave1234" \
  ":pausa 1" ":captura ue8" ":tecla ret" ":pausa 8" ":tecla meta_l" ":pausa 2" ":captura ue9" > $X/ne.sal 2>&1
tr -d '\r' < $X/ne.sal > $X/ne.txt
S=$X/ne.txt
miracap "(SIN-ADMIN) la pantalla de entrada sin administrador: el aviso arriba, «Crear un administrador (F2)», y Biblio2 debajo" ue7 \
  negrita 20 70 500 100 "Este equipo no tiene ningún administrador." negrita 30 120 330 165 "Crear un administrador (F2)" negrita 300 240 500 400 "Biblio2"
miracap "(SIN-ADMIN) F2: el formulario (el nombre, la contraseña dos veces con puntos, Crear y Volver)" ue8 \
  negrita 200 180 500 210 "Crear un administrador" texto 205 250 600 290 "Carlos" negrita 200 420 330 470 "Crear"
mira "(SIN-ADMIN) con el escritorio: no entra sola Biblio2; se crea Carlos (administrador) en la pantalla de entrada y entra" \
  "entrada: este equipo no tiene administrador: se ofrece crear uno$" "cuentas: no había ningún administrador: se crea «Carlos» (administrador, con contraseña) en la pantalla de entrada$" \
  "^entrada: se ha creado un administrador$" "^cuentas: entra Carlos (el usuario 2)$"
miracap "(SIN-ADMIN) y el menú Inicio saluda al nuevo: «Hola, Carlos»" ue9 negrita 0 90 400 130 "Hola, Carlos"
if grep -q "^cuentas: entra Biblio2" $S; then ko "(SIN-ADMIN) Biblio2 ha entrado sola sin administrador"; else ok "(SIN-ADMIN) y Biblio2 no ha entrado sola mientras no había administrador"; fi
# ---- 6. (CLAVES, 0.8.17) el primer usuario: el administrador, con su contraseña ----
# Carlos, en el Acer: «nunca me preguntó la contraseña de la cuenta de
# administración, solo el nombre». Lo instalado, sin HISPA.INI ni USUARIOS.TXT
# (lo que deja INSTALAR), con el asistente (ASISTE.BIN) y el teclado en pantalla
local N=$AQUI/nucleo32 TAB="-device usb-ehci,id=e -device usb-tablet,bus=e.0" la
hechos=1
python3 -I $AQUI/ccastel.py $N/uasiste.cas -o $X/uasiste.asm -I $N > /dev/null 2>&1 && nasm -f bin $X/uasiste.asm -o $X/ASISTE.BIN || hechos=0
bash $N/teclado/hacer.sh $X/TECLADO.BIN > $X/teclado.txt 2>&1 || hechos=0
cp $X/sis.img $X/pa.img && mdel -i $X/pa.img ::HISPA/HISPA.INI && mcopy -i $X/pa.img $X/ASISTE.BIN $X/TECLADO.BIN ::HISPA/ || hechos=0
cp $X/pa.img $X/pt.img
# (el primer arranque en texto, solo en lo que deja INSTALAR: con su menú de arranque, \HISPA\GRUB.CFG)
printf 'set timeout=1\n' > $X/GRUB.CFG; mcopy -i $X/pt.img $X/GRUB.CFG ::HISPA/ || hechos=0
if [ $hechos != 1 ]; then ko "(CLAVES) no se han podido hacer ASISTE.BIN, TECLADO.BIN o el disco del primer arranque: $(tail -n 2 $X/teclado.txt)"
else
# 6a. con el escritorio y el teclado de verdad: el nombre, Bloq Mayús, dos contraseñas distintas,
# «Mostrar la contraseña», la buena (con ñ, \ y @: el teclado español), y la pantalla de entrada.
# ((CLAVE8, 07/12/2026) antes, las dos iguales pero de 7 letras: «al menos 8 letras»; se borran)
CAPTURAS=$X ESCRIBE=1 SATA=$X/pa.img MEMORIA=128 MODULOS= ARRANQUE=escritorio \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 8" ":raton 790 590" ":pausa 1" ":captura pa1" ":escribe Toñi" ":tecla tab" ":tecla caps_lock" ":pausa 1" ":captura pa2" ":tecla caps_lock" \
  ":escribe ñ\\@clav" ":tecla tab" ":escribe ñ\\@clav" ":tecla ret" ":pausa 2" ":captura pa3c" ":tecla backspace backspace backspace backspace backspace backspace backspace" \
  ":escribe ñ\\@clave1" ":tecla tab" ":tecla backspace backspace backspace backspace backspace backspace backspace" ":escribe ñ\\@clave2" ":tecla ret" ":pausa 2" ":captura pa3" ":escribe ñ\\@clave1" ":tecla tab" ":tecla spc" ":pausa 1" ":captura pa4" \
  ":tecla ret" ":pausa 12" ":captura pa5" ":escribe mala" ":tecla ret" ":pausa 8" ":escribe ñ\\@clave1" ":tecla ret" ":pausa 8" ":captura pa6" > $X/pa.sal 2>&1
tr -d '\r' < $X/pa.sal > $X/pa.txt
S=$X/pa.txt
miracap "(CLAVES) el asistente del primer arranque: el nombre, la contraseña dos veces, «Mostrar la contraseña», «Sin contraseña» (cualquiera que encienda el equipo podrá cambiarlo todo) y «Entrar solo al encender», apagado" pa1 \
  negrita 100 60 700 120 "Bienvenido a Hispa-Pentium" texto 80 150 200 300 "Contraseña:" texto 80 150 200 300 "Otra vez:" texto 250 230 450 290 "Mostrar la contraseña" \
  texto 100 250 300 330 "Sin contraseña: cualquiera que encienda el equipo" texto 100 250 300 330 "podrá cambiarlo todo (no se aconseja)" texto 100 300 300 360 "Entrar solo al encender (solo sin contraseña)"
miracap "(CLAVES) con Bloq Mayús puesto, en la contraseña: «Bloq Mayús está puesto» (en palabras, con su borde)" pa2 texto 400 230 750 290 "Bloq Mayús está puesto"
miracap "(CLAVE8) dos contraseñas iguales de 7 letras: «demasiado corta (al menos 8 letras)» (y no se acepta)" pa3c texto 80 480 600 560 "La contraseña es demasiado corta (al menos 8 letras)."
miracap "(CLAVES) las dos contraseñas distintas: «Las dos contraseñas no son iguales.» (y no se acepta)" pa3 texto 80 480 600 560 "Las dos contraseñas no son iguales."
miracap "(CLAVES) «Mostrar la contraseña»: se ve en claro, con la ñ, la \\ y la @ del teclado español" pa4 texto 250 170 500 240 "@clave1"
miracap "(CLAVES) al aceptar, la pantalla de entrada pide la contraseña del administrador recién creado" pa5 negrita 100 150 700 400 "Contraseña de Toñi:"
miracap "(CLAVES) con la buena entra, y el asistente dice «Usted es el administrador» y «se le pedirá su contraseña»" pa6 \
  negrita 100 60 700 200 "Todo listo" texto 80 150 600 260 "Usted es el administrador de este equipo." texto 80 150 600 260 "Al encender se le pedirá su contraseña."
mira "(CLAVES) el asistente crea a Toñi, administradora, con contraseña (la 201, PU_PRIMERO; Argon2id); la entrada: la mala no, la buena sí" \
  "^asistente: el primer usuario (Toñi), administrador, con contraseña$" "cuentas: primer usuario: «Toñi», administrador, con contraseña (en el asistente del primer arranque)$" \
  "^asistente: guardado HISPA.INI (Toñi, HISPA)$" "^entrada: la pantalla de entrada$" "^entrada: contraseña que no vale$" "^cuentas: entra Toñi (el usuario 1)$"
la=$(mcopy -n -i $X/pa.img ::HISPA/USUARIOS.TXT - 2> /dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 2> /dev/null | grep '^u=1|A|0|0|TONI|Toñi|argon2id' | sed 's/^.*|//')
if [ -n "$la" ] && [ "$($X/argon2_prueba --resume "$(printf '\244\\@clave1')" "$(echo "$la" | cut -d'$' -f4)" 12288 3)" = "$la" ] && sano $X/pa.img \
   && python3 -c "import sys; d=open(sys.argv[1],'rb').read(); sys.exit(1 if b'@clave1' in d else 0)" $X/pa.img; then
  ok "(CLAVES) desde fuera: USUARIOS.TXT con Toñi administradora (u=1|A), sin entrar sola, y su resumen es el de «ñ\\@clave1» en Linux (la ñ, la \\ y la @, bien tecleadas); ni rastro de la contraseña en el disco"
else ko "(CLAVES) USUARIOS.TXT no tiene a Toñi como debe:"; mcopy -n -i $X/pa.img ::HISPA/USUARIOS.TXT - 2> /dev/null | sed 's/^/        /' | head -3; fi
# 6b. el arranque siguiente, en texto: la contraseña mala no, la buena sí; USUARIOS /LISTA;
# y Ctrl+V en las casillas de contraseña (campoclave.cas: lo que hacen Controles.clave_tecla y
# el asistente): PEGA.BIN pone un texto en el portapapeles y lo pega en medio de otro
cp $X/pa.img $X/pb.img
cat > $X/upega.cas <<'CAS'
módulo UPega
    modelo usuario
    importar Llamadas, Textos32, CampoClave
    variable t: arreglo [24] de byte = "ab|cd"
    variable pos: nat32
    función principal(): byte
        variable n: nat32
        al_portapapeles("\xA4\\@x9\r\nla segunda línea no", 23)
        pos := 2
        n := pega(t, 9, pos)
        escribir("pega: ", t, " (", n, " letras; el cursor, en ", pos, ")\n")
        devolver 0
    fin
fin UPega.
CAS
python3 -I $AQUI/ccastel.py $X/upega.cas -o $X/upega.asm -I $N > /dev/null 2>&1 && nasm -f bin $X/upega.asm -o $X/PEGA.BIN && mcopy -i $X/pb.img $X/PEGA.BIN ::
ESCRIBE=1 SATA=$X/pb.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "Toñi" ":pausa 1" "mala" ":pausa 8" \
  "Toñi" ":pausa 1" "ñ\\@clave1" ":pausa 8" "usuarios /lista" ":pausa 2" "type \\hispa\\usuarios.log" ":pausa 1" "pega" ":pausa 2" > $X/pb.sal 2>&1
tr -d '\r' < $X/pb.sal > $X/pb.txt
S=$X/pb.txt
mira "(CLAVES) el arranque siguiente (en texto): Toñi no entra sola; con la contraseña mala no, con la buena sí; USUARIOS /LISTA: administradora, con contraseña; y en USUARIOS.LOG" \
  "^La contraseña no es esa\.$" "^cuentas: entra Toñi (el usuario 1)$" "^  Toñi  administrador, con contraseña" "primer usuario: «Toñi», administrador, con contraseña (en el asistente del primer arranque)"
if grep -q "^Entra Toñi (sin contraseña)" $S; then ko "(CLAVES) Toñi ha entrado sola, sin contraseña"; else ok "(CLAVES) y no ha entrado sola"; fi
mira "(CLAVES) Ctrl+V en una casilla de contraseña: pega la primera línea del portapapeles donde está el cursor (con la ñ, la \\ y la @), sin pasarse de lo que cabe" \
  "^pega: abñ\\\\@|cd (3 letras; el cursor, en 5)$"
# 6c. la tableta: sin teclado de verdad, el teclado en pantalla sale para el nombre del asistente
cp $X/pt.img $X/pk.img
# (la forma de uso «Escritorio»: sin el modo tableta, que mueve el teclado sin decir dónde quedan
# sus teclas y «:escribetec» tocaría donde estaban; con el modo tableta, el asistente sale delante igual)
printf 'forma_de_uso=0\r\nteclado_corrector=0\r\n' > $X/PANEL.INI; mcopy -o -i $X/pk.img $X/PANEL.INI ::HISPA/PANEL.INI
CAPTURAS=$X ESCRIBE=1 SATA=$X/pk.img MODULOS= MEMORIA=128 MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb" QEMU_MAS="$TAB" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 90 1 teclado: a la vista" ":pausa 4" ":captura pk0" ":escribetec toñi@\\" ":pausa 1" ":captura pk1" > $X/pk.sal 2>&1
tr -d '\r' < $X/pk.sal > $X/pk.txt
S=$X/pk.txt
mira "(CLAVES) en la tableta (sin teclado de verdad): el asistente dice su casilla de escribir y sale el teclado en pantalla" "asistente: el primer arranque$" "tableta: campo de texto en (" "teclado: a la vista"
miracap "(CLAVES) el asistente, con el teclado en pantalla debajo" pk0 texto 0 0 800 600 "Contraseña:" texto 0 0 800 600 "Mostrar la contraseña"
miracap "(CLAVES) y con él se escribe el nombre (con la ñ, la @ y la \\)" pk1 texto 0 0 800 600 "toñi@\\"
# 6d. sin escritorio: el primer arranque en la consola de texto (lo instalado, arrancado en modo texto)
ESCRIBE=1 SATA=$X/pt.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "Luis" ":pausa 1" "abcdefg" ":pausa 1" \
  "Luis" ":pausa 1" "" ":pausa 1" "n" ":pausa 1" "Luis" ":pausa 1" "cl@ve\\ñ9" ":pausa 1" "otra1234" ":pausa 1" \
  "Luis" ":pausa 1" "cl@ve\\ñ9" ":pausa 1" "cl@ve\\ñ9" ":pausa 10" "usuarios /lista" ":pausa 2" "type \\hispa\\hispa.ini" ":pausa 1" > $X/pt.sal 2>&1
tr -d '\r' < $X/pt.sal > $X/pt.txt
S=$X/pt.txt
mira "(CLAVES) sin escritorio, el primer arranque en la consola: el nombre y la contraseña dos veces (la corta, de 7 letras, no; sin contraseña solo a sabiendas, distintas no; la de 8, sí)" \
  "^entrada: el primer arranque de lo instalado, en la consola de texto: el primer usuario$" "^Su contraseña (al menos 8 letras; Intro sola: sin contraseña): \*\*\*\*\*\*\*$" "^La contraseña es demasiado corta (al menos 8 letras)\.$" \
  "^SIN contraseña, cualquiera que encienda el equipo podrá cambiarlo todo$" "^Las dos contraseñas no son iguales\. Otra vez\.$"
mira "(CLAVES) y crea a Luis, administrador, con contraseña, y HISPA.INI; entra: USUARIOS /LISTA" \
  "cuentas: primer usuario: «Luis», administrador, con contraseña (en la consola de texto)$" "^Hecho: Luis es el administrador de este equipo\.$" \
  "^  Luis  administrador, con contraseña" "^usuario=Luis$"
la=$(mcopy -n -i $X/pt.img ::HISPA/USUARIOS.TXT - 2> /dev/null | tr -d '\r' | grep '^u=1|A|0|0|LUIS|Luis|argon2id' | sed 's/^.*|//')
if [ -n "$la" ] && [ "$($X/argon2_prueba --resume "$(printf 'cl@ve\\\2449')" "$(echo "$la" | cut -d'$' -f4)" 12288 3)" = "$la" ] && sano $X/pt.img; then
  ok "(CLAVES) desde fuera: Luis administrador con el resumen de «cl@ve\\ñ9» (el teclado español en la consola)"
else ko "(CLAVES) USUARIOS.TXT no tiene a Luis como debe:"; mcopy -n -i $X/pt.img ::HISPA/USUARIOS.TXT - 2> /dev/null | sed 's/^/        /' | head -3; fi
ESCRIBE=1 SATA=$X/pt.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "Luis" ":pausa 1" "mala1234" ":pausa 8" \
  "Luis" ":pausa 1" "cl@ve\\ñ9" ":pausa 8" > $X/pu.sal 2>&1
tr -d '\r' < $X/pu.sal > $X/pu.txt
S=$X/pu.txt
mira "(CLAVES) y el arranque siguiente: sin el primer arranque otra vez; Luis con la mala no, con la buena sí" "^La contraseña no es esa\.$" "^cuentas: entra Luis (el usuario 1)$"
if grep -q "el primer arranque de lo instalado" $S; then ko "(CLAVES) el primer arranque ha vuelto a salir"; fi
fi
# ---- 7. (ADMIN-VENTANA, 0.8.18) la contraseña, una vez por ventana de «Programas y actualizaciones» ----
# Carlos, con la 0.8.17 en el Acer: «que me pidiera contraseña una vez al abrir
# el actualizador y querer instalar algo; después, que recordara que soy el
# administrador mientras no cierre Programas y actualizaciones». Y poner al
# día lo instalado con el catálogo firmado, sin contraseña. VENTANA.BIN hace de
# la ventana (puesta como \HISPA\PROGRAMA.BIN: el núcleo le da su sello por la
# ruta) y lanza PAQUETES paso a paso; MIRA.BIN, lo demás que pudiera lanzar
mkdir -p $X/raiz/pentium/av $X/f3
printf 'la nota 1.2\r\n' > $X/f3/NOTA.TXT; printf 'uno\r\n' > $X/f3/UNO.TXT; printf 'dos\r\n' > $X/f3/DOS.TXT; printf 'tres\r\n' > $X/f3/TRES.TXT
hechos=1
( cd $X/f3 && $HPQ crea $X/raiz/pentium/av/NOTA.HPQ --nombre nota --version 1.2 --descripcion 'Una nota' NOTA.TXT='\HISPA\NOTA.TXT' \
  && $HPQ crea $X/raiz/pentium/av/UNO.HPQ --nombre uno --version 1.0 --descripcion 'El primero' UNO.TXT='\HISPA\UNO.TXT' \
  && $HPQ crea $X/raiz/pentium/av/DOS.HPQ --nombre dos --version 1.0 --descripcion 'El segundo' DOS.TXT='\HISPA\DOS.TXT' \
  && $HPQ crea $X/raiz/pentium/av/TRES.HPQ --nombre tres --version 1.0 --descripcion 'El tercero' TRES.TXT='\HISPA\TRES.TXT' \
  && $HPQ catalogo $X/raiz/pentium/av --clave $X/prueba.key --serie 300 ) >> $X/hpq.txt 2>&1 || hechos=0
cat > $X/uventana.cas <<'CAS'
módulo UVentana
    modelo usuario
    importar Llamadas, Textos32, Formato
    variable a: arreglo [200] de byte
    variable orden_: arreglo [240] de byte
    variable url: puntero a byte
    variable c: arreglo [2] de byte
    función paquetes(qué: puntero a byte)
        variable t: nat32
        Textos32.copiar(orden_, qué)
        concatenar(orden_, url)
        t := lanzar("PAQUETES.BIN", orden_)
        si es_error(t) entonces escribir("ventana: no se lanza PAQUETES (", texto_error(t), ")\n") sino esperar(t) fin
    fin
    función principal(): byte
        variable i: nat32
        argumentos(a, 200)
        i := 0
        mientras a[i] <> 0 y a[i] <> ' ' hacer i := i + 1 fin
        si a[i] = 0 entonces devolver 1 fin
        a[i] := 0
        url := dirección(a[i + 1])
        i := 0
        mientras a[i] <> 0 hacer
            c[0] := a[i]
            c[1] := 0
            escribir("ventana: paso ", c, "\n")
            según a[i]
                caso '?': si ventana_en_admin() entonces escribir("ventana: en modo administrador: sí\n") sino escribir("ventana: en modo administrador: no\n") fin
                caso '!': dejar_admin()
                caso 'A': paquetes("actualiza /desde=")
                caso 'U': paquetes("instala uno /desde=")
                caso 'D': paquetes("instala dos /desde=")
                caso 'T': paquetes("instala tres /desde=")
                caso 'Q': paquetes("quita uno /desde=")
                caso 'R': paquetes("quita dos /desde=")
                caso 'M': esperar(lanzar("\\MIRA.BIN", nulo))
            fin
            i := i + 1
        fin
        escribir("ventana: fin\n")
        devolver 0
    fin
fin UVentana.
CAS
cat > $X/umira.cas <<'CAS'
módulo UMira
    modelo usuario
    importar Llamadas, Textos32, Formato
    función sc(n: nat32, a1: nat32, a2: nat32, a3: nat32): nat32
        ensamblador
            mov eax, {n}
            mov ebx, {a1}
            mov ecx, {a2}
            mov edx, {a3}
            int 0x80
        fin
    fin
    función principal(): byte
        variable r: nat32
        si es_admin() entonces escribir("mira: modo administrador: sí\n") sino escribir("mira: modo administrador: no\n") fin
        si ventana_en_admin() entonces escribir("mira: el de la ventana: sí\n") sino escribir("mira: el de la ventana: no\n") fin
        r := crear("\\HISPA\\MALO.TXT")
        si es_error(r) entonces
            escribir("mira: escribir en \\HISPA: no (", texto_error(r), ")\n")
        sino
            escribir("mira: escribir en \\HISPA: SE PUEDE\n")
            cerrar(r)
        fin
        ; el motivo de instalar es solo de PAQUETES: ni pregunta
        r := sc(157, 0, 1, 0)
        si es_error(r) entonces escribir("mira: pedir el de instalar: no (", texto_error(r), ")\n") sino escribir("mira: pedir el de instalar: ", r, "\n") fin
        devolver 0
    fin
fin UMira.
CAS
python3 -I $AQUI/ccastel.py $X/uventana.cas -o $X/uventana.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/uventana.asm -o $X/VENTANA.BIN || hechos=0
python3 -I $AQUI/ccastel.py $X/umira.cas -o $X/umira.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/umira.asm -o $X/MIRA.BIN || hechos=0
cp $X/n2.img $X/av.img && mcopy -o -i $X/av.img $X/VENTANA.BIN ::HISPA/PROGRAMA.BIN && mcopy -i $X/av.img $X/VENTANA.BIN ::PRUEBA.BIN && mcopy -i $X/av.img $X/MIRA.BIN :: || hechos=0
if [ $hechos != 1 ]; then ko "(ADMIN-VENTANA) no se han podido hacer VENTANA.BIN, MIRA.BIN, el catálogo o el disco"
else
ESCRIBE=1 SATA=$X/av.img MEMORIA=128 MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "ipconfig" ":pausa 8" "programa ?A? $U/av/" ":pausa 12" "type \\hispa\\nota.txt" ":pausa 1" \
  "salir" ":pausa 2" "Carlos" ":pausa 1" "clave1234" ":pausa 6" "ordenes" ":pausa 2" "ipconfig" ":pausa 8" \
  "programa ?U?DM!?Q? $U/av/" ":pausa 6" "clave1234" ":pausa 16" "clave1234" ":pausa 10" \
  "programa ?T? $U/av/" ":pausa 6" "clave1234" ":pausa 10" \
  "\\prueba R?U $U/av/" ":pausa 6" "clave1234" ":pausa 8" "clave1234" ":pausa 8" "paquetes lista" ":pausa 2" > $X/av.sal 2>&1
tr -d '\r' < $X/av.sal > $X/av.txt
S=$X/av.txt
# los pasos, con la contraseña pedida o no (lo que hay entre «ventana: paso X» y el siguiente)
python3 -I - $S > $X/av_pasos.txt <<'PY'
import re, sys
pasos, cur = [], None
for l in open(sys.argv[1], encoding='utf-8', errors='replace'):
    m = re.match(r'ventana: paso (.)$', l.rstrip('\n'))
    if m:
        cur = [m.group(1), '']; pasos.append(cur); continue
    if l.startswith('ventana: fin'):
        pasos.append(['fin', '']); cur = None; continue
    if cur is not None and cur[0] not in '?!M':
        if re.match(r'^Contraseña de Carlos', l): cur[1] = 'C'
print(''.join(p[0] + p[1] for p in pasos))
PY
mira "(ADMIN-VENTANA) Biblio2 (normal): «Actualizar todo» desde la ventana pone al día la nota (1.2) con el catálogo firmado, sin contraseña y sin modo administrador" \
  "^Un usuario normal pone al día lo instalado con el catálogo firmado\.$" "^permisos: PAQUETES de Biblio2 pone al día lo del catálogo firmado" "^la nota 1\.2$"
if grep -q "^Contraseña de Biblio2\|^Modo administrador: solo" $S; then ko "(ADMIN-VENTANA) a Biblio2 se le ha pedido el modo administrador para poner al día"; fi
# lo que tiene que salir: Biblio2 ?A?fin; Carlos ?UC?DM!?QC?fin; otra vez ?TC?fin; la copia RC?UCfin
if [ "$(cat $X/av_pasos.txt)" = "?A?fin?UC?DM!?QC?fin?TC?finRC?UCfin" ]; then
  ok "(ADMIN-VENTANA) los pasos: instalar uno pide la contraseña; instalar dos, ya no; tras «Salir del modo administrador», quitar uno la vuelve a pedir; cerrar y abrir otra vez, también ($(cat $X/av_pasos.txt))"
else ko "(ADMIN-VENTANA) los pasos no son los que tienen que ser: $(cat $X/av_pasos.txt) (C: pidió la contraseña)"; fi
mira "(ADMIN-VENTANA) la ventana lo dice: no al abrir; sí tras la contraseña (y tras instalar dos sin pedirla); no tras «Salir» y no al volver a abrirla" \
  "^ventana: en modo administrador: no$" "^ventana: en modo administrador: sí$" "^permisos: «Programas y actualizaciones» en modo administrador hasta que se cierre" \
  "^permisos: «Programas y actualizaciones» sale del modo administrador"
mira "(ADMIN-VENTANA) lo demás que lanza la ventana en modo administrador no lo hereda: ni el modo, ni escribir en \\HISPA, ni pedir el de instalar (ni pregunta)" \
  "^mira: modo administrador: no$" "^mira: el de la ventana: no$" "^mira: escribir en .HISPA: no (acceso denegado" "^mira: pedir el de instalar: no (acceso denegado"
if grep -q "^mira: .*SE PUEDE\|^mira: modo administrador: sí\|^mira: el de la ventana: sí" $S; then ko "(ADMIN-VENTANA) MIRA ha heredado algo de la ventana"; fi
n=$(awk '/^ventana: paso R$/{f=1} f' $S | grep -c "^Contraseña de Carlos")
if [ "$n" = 2 ] && grep -q "^  tres " $S && grep -q "^  uno " $S && ! grep -q "^  dos " $S; then
  ok "(ADMIN-VENTANA) una copia de la ventana fuera de \\HISPA (sin su sello) no se queda el modo: quitar dos e instalar uno, la contraseña cada vez; quedan uno y tres"
else ko "(ADMIN-VENTANA) la copia de fuera de \\HISPA: $n contraseñas (tienen que ser 2) o la lista no es la que tiene que ser"; fi
if saca $X/av.img HISPA/TRES.TXT $X/tres.txt && saca $X/av.img HISPA/UNO.TXT $X/uno.txt && ! saca $X/av.img HISPA/DOS.TXT $X/dos.txt && ! saca $X/av.img HISPA/MALO.TXT $X/malo.txt && sano $X/av.img; then ok "(ADMIN-VENTANA) desde fuera: \\HISPA\\UNO.TXT y TRES.TXT, sin DOS.TXT ni MALO.TXT; el disco sano"
else ko "(ADMIN-VENTANA) el disco no queda como debe"; fi
# con el escritorio y la ventana de verdad (PROGRAMA.BIN): Carlos instala uno (la
# ventanita del núcleo pide su contraseña), la franja; dos, sin ventanita; «Salir»
cp $X/n2.img $X/ae.img
mkfs.fat -F 16 -n MEMORIA -C $X/usbav.img 16384 > /dev/null && mmd -i $X/usbav.img ::PAQUETES && mcopy -i $X/usbav.img $X/raiz/pentium/av/* ::PAQUETES/
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uprogram.cas -o $X/uprogram.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/uprogram.asm -o $X/PROGRAMA.BIN && mcopy -o -i $X/ae.img $X/PROGRAMA.BIN ::HISPA/ \
  && printf '[hispa]\r\nusuario=Carlos\r\nequipo=PRUEBA\r\nteclado=es\r\nmodo=800x600\r\n' > $X/HISPAE.INI && mcopy -o -i $X/ae.img $X/HISPAE.INI ::HISPA/HISPA.INI || ko "(ADMIN-VENTANA) no se ha podido poner PROGRAMA.BIN"
CAPTURAS=$X ESCRIBE=1 SATA=$X/ae.img MEMORIA=128 MODULOS= ARRANQUE=escritorio QEMU_MAS="-device usb-ehci,id=u -drive id=mu,file=$X/usbav.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 8" ":tecla meta_l-l" ":pausa 6" ":busca C 0 100 800 500 Carlos" ":clic @C" ":pausa 1" ":escribe clave1234" ":tecla ret" ":pausa 8" \
  ":tecla meta_l-r" ":pausa 1" ":escribe programa /sininstalar" ":tecla ret" ":pausa 6" ":captura av0" \
  ":tecla down" ":tecla ret" ":pausa 3" ":captura av1" ":escribe clave1234" ":tecla ret" ":pausa 6" ":raton 790 300" ":captura av2" \
  ":tecla down" ":tecla ret" ":pausa 3" ":captura av3" ":pausa 4" ":raton 790 300" ":captura av4" \
  ":busca S 0 40 800 160 negrita Salir" ":clic @S" ":pausa 1" ":raton 790 300" ":captura av5" > $X/ae.sal 2>&1
tr -d '\r' < $X/ae.sal > $X/ae.txt
S=$X/ae.txt
mirabuscas "(ADMIN-VENTANA) con el escritorio"
miracap "(ADMIN-VENTANA) la ventana, recién abierta por Carlos: sin la franja del modo administrador" av0 negrita 0 0 400 30 "Programas y actualizaciones" notexto 0 40 800 160 "Modo administrador"
miracap "(ADMIN-VENTANA) instalar uno: la ventanita del núcleo pide la contraseña de Carlos" av1 texto 100 150 700 450 "Contraseña de Carlos:"
miracap "(ADMIN-VENTANA) con ella: instalado, y la franja «Modo administrador» (candado abierto, la palabra y «Salir del modo administrador»)" av2 \
  negrita 0 40 800 160 "Modo administrador" negrita 0 40 800 160 "Salir del modo administrador" texto 300 538 795 560 "instalado"
miracap "(ADMIN-VENTANA) instalar dos: sin ventanita de contraseña" av3 notexto 100 150 700 450 "Contraseña de Carlos:"
miracap "(ADMIN-VENTANA) y queda instalado, todavía en modo administrador" av4 negrita 0 40 800 160 "Modo administrador" texto 300 538 795 560 "instalado"
miracap "(ADMIN-VENTANA) «Salir del modo administrador»: la franja se va" av5 notexto 0 40 800 160 "Modo administrador"
mira "(ADMIN-VENTANA) en el registro: la contraseña una vez, la ventana en modo administrador y luego fuera de él" \
  "^permisos: «Programas y actualizaciones» en modo administrador hasta que se cierre" "^permisos: «Programas y actualizaciones» sale del modo administrador"
n=$(grep -c "^permisos: modo administrador para PAQUETES.BIN" $S)
if [ "$n" = 1 ]; then ok "(ADMIN-VENTANA) con el escritorio: dos instalaciones, una sola contraseña"; else ko "(ADMIN-VENTANA) con el escritorio: $n contraseñas para dos instalaciones (tiene que ser 1)"; fi
fi
# ---- 8. (CLAVE8, 07/12/2026) las contraseñas NUEVAS, al menos 8 letras; las de antes siguen valiendo ----
# Ana, administradora, con una contraseña de 4 letras («hola») en USUARIOS.TXT, como la
# habría dejado una versión de antes (Argon2id, hecho aquí): al entrar no se mira el largo
local l8 la8 le8
l8=$($X/argon2_prueba --resume hola 00112233445566778899aabbccddeeff 12288 3)
printf 'HISPA-USUARIOS 1\r\nu=1|A|0|0|ANA|Ana|%s\r\n' "$l8" > $X/U8.TXT
cp $X/sis.img $X/c8.img && mcopy -o -i $X/c8.img $X/U8.TXT ::HISPA/USUARIOS.TXT || ko "(CLAVE8) no se ha podido hacer el disco con la contraseña de antes"
ESCRIBE=1 SATA=$X/c8.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "Ana" ":pausa 1" "hola" ":pausa 8" "ordenes" ":pausa 2" \
  "admin" ":pausa 1" "hola" ":pausa 6" "usuarios /nuevo Eva" ":pausa 1" "siete77" "siete77" ":pausa 3" "usuarios /nuevo Eva" ":pausa 1" "ocho8888" "ocho8888" ":pausa 12" \
  "usuarios /clave Ana" ":pausa 1" "hola" "siete77" "siete77" ":pausa 8" "usuarios /clave Ana" ":pausa 1" "hola" "nueva888" "nueva888" ":pausa 14" "admin no" ":pausa 1" \
  "salir" ":pausa 2" "salir" ":pausa 2" "Ana" ":pausa 1" "hola" ":pausa 8" "Ana" ":pausa 1" "nueva888" ":pausa 8" "usuarios /lista" ":pausa 2" > $X/c8.sal 2>&1
tr -d '\r' < $X/c8.sal > $X/c8.txt
S=$X/c8.txt
mira "(CLAVE8) una contraseña de antes de 4 letras (USUARIOS.TXT de una versión anterior) sigue valiendo: Ana entra con ella y con ella tiene ADMIN" \
  "^cuentas: entra Ana (el usuario 1)$" "^permisos: modo administrador para ORDENES.BIN"
mira "(CLAVE8) USUARIOS /NUEVO con una contraseña de 7 letras: «al menos 8 letras» y no se crea; con 8, sí" \
  "^usuarios: La contraseña es demasiado corta (al menos 8 letras)\.$" "^cuentas: USUARIOS.BIN da de alta a Eva$" "^  Eva  normal, con contraseña, carpeta .USUARIOS.EVA$"
mira "(CLAVE8) USUARIOS /CLAVE (la suya, dando la de antes, de 4 letras): con 7 letras no; con 8, sí; la de antes ya no vale y la nueva sí" \
  "^cuentas: contraseña de Ana cambiada (por USUARIOS.BIN)$" "^La contraseña no es esa\.$"
[ "$(grep -c '^usuarios: La contraseña es demasiado corta (al menos 8 letras)\.$' $S)" = 2 ] && [ "$(grep -c '^cuentas: entra Ana (el usuario 1)$' $S)" = 2 ] \
  && [ "$(grep -c '^cuentas: USUARIOS.BIN da de alta a Eva$' $S)" = 1 ] && [ "$(grep -c '^cuentas: contraseña de Ana cambiada' $S)" = 1 ] \
  && ok "(CLAVE8) las dos de 7 letras rechazadas (la cuenta nueva y la contraseña nueva), una sola Eva y un solo cambio; Ana entra con la de antes y luego con la nueva" \
  || ko "(CLAVE8) cortas rechazadas: $(grep -c 'demasiado corta' $S) (2); entradas de Ana: $(grep -c '^cuentas: entra Ana' $S) (2); altas de Eva: $(grep -c 'da de alta a Eva' $S) (1)"
if saca $X/c8.img HISPA/USUARIOS.TXT $X/U8b.TXT && la8=$(tr -d '\r' < $X/U8b.TXT | grep '^u=1|A|0|0|ANA|Ana|argon2id' | sed 's/^.*|//') \
   && le8=$(tr -d '\r' < $X/U8b.TXT | grep '|EVA|Eva|argon2id' | sed 's/^.*|//') && [ -n "$la8" ] && [ -n "$le8" ] && [ "$la8" != "$l8" ] \
   && [ "$($X/argon2_prueba --resume nueva888 "$(echo "$la8" | cut -d'$' -f4)" 12288 3)" = "$la8" ] \
   && [ "$($X/argon2_prueba --resume ocho8888 "$(echo "$le8" | cut -d'$' -f4)" 12288 3)" = "$le8" ] && sano $X/c8.img; then
  ok "(CLAVE8) desde fuera: Ana con el resumen de «nueva888» (ya no el de «hola») y Eva con el de «ocho8888»; el disco sano"
else ko "(CLAVE8) USUARIOS.TXT no queda como debe:"; sed 's/^/        /' $X/U8b.TXT 2> /dev/null | head -4; fi
kill $SPID 2> /dev/null
# (las quejas del núcleo empiezan por «*** »; los asteriscos de las contraseñas, no)
if ! cat $X/t1.txt $X/t2.txt $X/t3.sal $X/e.txt $X/n1.txt $X/n2.txt $X/ne.txt $X/pa.txt $X/pb.txt $X/pk.txt $X/pt.txt $X/pu.txt $X/av.txt $X/ae.txt $X/rot.txt $X/c8.txt 2> /dev/null | grep -q "excepción\|^\*\*\* "; then ok "en esos arranques, ni una excepción ni una queja del núcleo"
else ko "el núcleo se ha quejado:"; cat $X/t1.txt $X/t2.txt $X/t3.sal $X/e.txt $X/n1.txt $X/n2.txt $X/ne.txt | grep "excepción\|^\*\*\* " | head -3 | sed 's/^/        /'; fi
}
