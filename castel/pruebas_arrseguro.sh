# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_arrseguro.sh - la parte 87 (SOLO=arrseguro) de pruebas.sh, que lee
# este archivo («.»): (ARRANQUE-SEGURO) el driver que tumba el arranque se
# desactiva solo (nucleo32/arrseguro.cas; idea de LiberNT 660491d4, sin
# código). Con los ayudantes de pruebas.sh (ok, ko, mira, saca, miracap,
# mirabuscas) y sus carpetas ($AQUI, $P).
#
#   1. Un disco FAT16 con RED.BIN (sin instalar: el estado va en la raíz,
#      \ARRANQUE.EST) y una tarjeta e1000: «pruebacuelga=RED.BIN» es el
#      driver de prueba que tumba el arranque.
#        a) cuelga: ARRANQUE.EST (1024 octetos, dos sectores con su suma)
#           dice «fase=arrancando» y «pendientes=RED.BIN»;
#        b) uno normal llega al escritorio y pone la cuenta a cero;
#        c) y d) cuelga dos veces seguidas (la segunda, «1 seguidos»);
#        e) el tercero lo salta, llega y avisa («Volver a activarlo», pulsado);
#        f) arreglado, RED.BIN vuelve a cargarse; (A-3) el estado cambia 3
#           veces, todas EN SU SITIO (un sector): la entrada de la carpeta y
#           la cadena de la FAT de ARRANQUE.EST, iguales; su 1.er sector, cambiado.
#   2. DISPOSIT /ARRANQUE y DISPOSIT /REACTIVAR (la llamada 265).
#   3. (A-3) El corte a medias: solo ARRANQUE.NUE; el 1.er sector con la
#      suma mal (cortado al cambiarlo en su sitio): no se le culpa a ninguno
#      y lo desactivado (el 2.º) sigue; el 2.º con la suma mal: sin
#      desactivados; un ARRANQUE.EST de basura no impide arrancar.
#   4. El disco de solo lectura: sin efecto, lo desactivado se respeta y la
#      imagen no cambia.
#   5. «minimo» (la entrada a prueba de fallos de GRUB).
#   6. (A-1) Dos drivers y el culpable no es el último: RED.BIN no llega a
#      estar listo («pruebatarda=RED.BIN») y luego SONIDO.BIN (un programa
#      cualquiera con ese nombre) cuelga al empezar; dos veces: se desactiva
#      RED.BIN (pendiente en los dos, el primero que empezó), no SONIDO.BIN,
#      y el aviso dice «puede que no sea este».
#   7. (A-2) Apagar a mano antes de llegar (el intérprete, antes de sus
#      10 s, con RED.BIN aún sin estar listo) cuenta como arranque que no
#      llegó; y un driver que acaba sin colgarse (RED.BIN listo) ya no se
#      culpa aunque se apague enseguida.
#   8. Sin tarjeta de red, ni Wi-Fi, ni Bluetooth (RED.BIN a la fuerza, sin
#      tarjeta; ACPI.BIN y SONIDO.BIN de verdad): tras arrancar, la lista de
#      pendientes, vacía.

parte_arrseguro() {
echo "== (ARRANQUE-SEGURO) Hispa-Pentium: el driver que tumba el arranque se desactiva solo =="
local K=$P/arrseguro S G=$P/arrseguro/graf
rm -rf $K; mkdir -p $K $G
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $K/semilla.asm > /dev/null && nasm -f bin $K/semilla.asm -o $K/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/udisposi.cas -o $K/udisposi.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $K/udisposi.asm -o $K/DISPOSIT.BIN || { ko "udisposi.cas no compila"; return; }
$AQUI/nucleo32/disco.sh $K/d.img 16 red > $K/disco.txt 2>&1 || { ko "disco.sh no hace el disco: $(tail -n 2 $K/disco.txt)"; return; }
mcopy -i $K/d.img $K/DISPOSIT.BIN ::DISPOSIT.BIN || { ko "no se copia DISPOSIT.BIN"; return; }
cp $K/d.img $K/limpio.img
ok "SEMILLA.BIN, DISPOSIT.BIN y el disco (FAT16, RED.BIN en la raíz)"
# el ayudante: hace un ARRANQUE.EST (como el núcleo: dos sectores con su suma)
# y mira dónde está el de una imagen FAT16 (su entrada y su cadena de la FAT)
cat > $K/est.py <<'PY'
import sys
def suma(b):
    s = 0x48535345
    for i, c in enumerate(b):
        s = (((s << 5) | (s >> 27)) & 0xFFFFFFFF)
        s = (s + c + i) & 0xFFFFFFFF
    return s
def campo(t, n): return (t + ' ' * n)[:n]
def sector(cuerpo, roto=False):
    b = cuerpo.encode()
    b += b'suma=%08X\r\n' % (suma(b) ^ (1 if roto else 0))
    return b + b' ' * (510 - len(b)) + b'\r\n'
def est(fase, pend, des, cuenta, roto0=False, roto1=False):
    s0 = campo('; Hispa-Pentium: el estado del arranque (lo escribe el nucleo; DISPOSIT /ARRANQUE)', 84) \
        + '\r\nfase=' + campo(fase, 14) + '\r\npendientes=' + campo(pend, 64) + '\r\n'
    s1 = 'desactivado=' + campo(des, 64) + '\r\ncuenta=' + campo(cuenta, 80) + '\r\n'
    return sector(s0, roto0) + sector(s1, roto1)
if sys.argv[1] == 'haz':          # haz SALIDA FASE PENDIENTES DESACTIVADOS CUENTA [roto0|roto1]
    _, _, sal, fase, pend, des, cuenta, *mas = sys.argv
    open(sal, 'wb').write(est(fase, pend, des, cuenta, 'roto0' in mas, 'roto1' in mas))
elif sys.argv[1] == 'sitio':      # sitio IMAGEN: la entrada (32), la cadena de la FAT y el 1.er sector de ARRANQUE.EST, en hexadecimal
    d = open(sys.argv[2], 'rb').read()
    bps = d[11] | d[12] << 8; spc = d[13]; res = d[14] | d[15] << 8; nf = d[16]
    nraiz = d[17] | d[18] << 8; spf = d[22] | d[23] << 8
    fat = res * bps; raiz = (res + nf * spf) * bps; datos = raiz + nraiz * 32
    for i in range(nraiz):
        e = d[raiz + i * 32: raiz + i * 32 + 32]
        if e[:11] == b'ARRANQUEEST':
            c = e[26] | e[27] << 8; cad = []
            while 2 <= c < 0xFFF8 and len(cad) < 8:
                cad.append(c); c = d[fat + c * 2] | d[fat + c * 2 + 1] << 8
            off = datos + (cad[0] - 2) * spc * bps
            print(e.hex(), ','.join(map(str, cad)), d[off:off + 512].hex(), d[off + 512:off + 1024].hex())
            break
    else: print('no')
PY
est() { saca $K/d.img ARRANQUE.EST $K/est.txt; tr -d '\r' < $K/est.txt 2> /dev/null | sed 's/ *$//'; }
haz() { python3 -I $K/est.py haz "$@"; }
local NIC="-nic user,model=e1000"
cuelga() {   # el arranque $1 con el driver de prueba que cuelga RED.BIN ($2: otras palabras de prueba en su lugar)
  ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio ${2:-pruebacuelga=RED.BIN}" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" \
    $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 60 1 se cuelga al cargarse" ":pausa 2" > $K/$1.sal 2>&1
  tr -d '\r' < $K/$1.sal > $K/$1.txt
}
normal() {   # el arranque $1, normal, hasta «escritorio OK»; $2...: más órdenes
  local n=$1; shift
  ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" CAPTURAS=$G \
    $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":pausa 1" "$@" > $K/$n.sal 2>&1
  tr -d '\r' < $K/$n.sal > $K/$n.txt
}
# ---- 1 a) cuelga
cuelga a
S=$K/a.txt
mira "1 a) el driver de prueba cuelga el arranque al cargar RED.BIN (antes, a los pendientes, al disco)" \
  "^arranque seguro: (prueba, «pruebacuelga») RED.BIN se cuelga al cargarse"
if ! grep -q "^escritorio: en marcha" $S; then ok "1 a) y no llega al escritorio"; else ko "1 a) ha llegado al escritorio con RED.BIN colgado"; fi
if est | grep -qx "fase=arrancando" && est | grep -qx "pendientes=RED.BIN" && [ "$(stat -c %s $K/est.txt)" = 1024 ]; then ok "1 a) ARRANQUE.EST (en la raíz, sin instalar; 1024 octetos): «fase=arrancando», «pendientes=RED.BIN», escrito antes de colgarse"
else ko "1 a) ARRANQUE.EST: $(est | tr '\n' '|')"; fi
if ! saca $K/d.img ARRANQUE.NUE $K/nue.txt; then ok "1 a) y no queda ARRANQUE.NUE"; else ko "1 a) queda ARRANQUE.NUE"; fi
fsck.fat -n $K/d.img > $K/fsck.txt 2>&1 && ok "1 a) el disco, sano (fsck.fat) aunque se haya colgado" || ko "1 a) fsck.fat: $(tail -n 3 $K/fsck.txt | tr '\n' '|')"
# ---- 1 b) normal: la cuenta, a cero
normal b
S=$K/b.txt
mira "1 b) el siguiente (normal) ve el fallo (RED.BIN sin terminar de cargarse, 1) y llega al escritorio: «escritorio OK»" \
  "^arranque seguro: el arranque anterior no llegó al escritorio; sin terminar de cargarse: RED.BIN$" "^arranque seguro: RED.BIN, 1 seguidos sin terminar de cargarse$" \
  "^arranque seguro: RED.BIN, listo$" "^escritorio: en marcha" "^arranque seguro: escritorio OK (en .ARRANQUE.EST"
if est | grep -qx "fase=escritorio OK" && est | grep -qx "pendientes=" && est | grep -qx "cuenta="; then ok "1 b) el contador se pone a cero al llegar al escritorio (fase=escritorio OK, sin pendientes ni cuentas)"
else ko "1 b) ARRANQUE.EST: $(est | tr '\n' '|')"; fi
if ! grep -q "no se pone en marcha" $S; then ok "1 b) y no se salta nada"; else ko "1 b) se ha saltado algo: $(grep 'no se pone en marcha' $S | head -2)"; fi
# ---- 1 c) y d) dos veces seguidas
cuelga c
cuelga d
S=$K/c.txt
mira "1 c) cuelga otra vez (tras el arranque bueno no cuenta lo de antes)" "^arranque seguro: el arranque anterior llegó al escritorio" "^arranque seguro: (prueba, «pruebacuelga») RED.BIN se cuelga"
S=$K/d.txt
mira "1 d) y otra: el segundo seguido" "^arranque seguro: RED.BIN, 1 seguidos sin terminar de cargarse$" "^arranque seguro: (prueba, «pruebacuelga») RED.BIN se cuelga"
if est | grep -qx "cuenta=RED.BIN:1" && est | grep -qx "pendientes=RED.BIN"; then ok "1 d) ARRANQUE.EST lleva la cuenta (cuenta=RED.BIN:1) y RED.BIN, pendiente"
else ko "1 d) ARRANQUE.EST: $(est | tr '\n' '|')"; fi
# ---- 1 e) el tercero: lo salta, llega y avisa; «Volver a activarlo»
ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio pruebacuelga=RED.BIN" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" CAPTURAS=$G \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":hasta 20 1 (arranque seguro)" ":pausa 2" ":captura arrseguro_aviso" \
  ":busca V 0 0 800 600 negrita Volver a activarlo" ":clic @V" ":pausa 3" ":captura arrseguro_reactivado" > $K/e.sal 2>&1
tr -d '\r' < $K/e.sal > $K/e.txt
S=$K/e.txt
mira "1 e) el tercer arranque: lo desactiva (dos seguidos sin terminar de cargarse), no lo carga, llega al escritorio y avisa" \
  "^arranque seguro: RED.BIN, 2 seguidos sin terminar de cargarse$" "^arranque seguro: RED.BIN SE DESACTIVA" \
  "^arranque seguro: RED.BIN no se pone en marcha: está desactivado por un fallo de arranque" \
  "^escritorio: en marcha" "escritorio: aviso: RED.BIN (la red) se ha desactivado: (arranque seguro)" "^arranque seguro: escritorio OK"
if ! grep -q "se cuelga al cargarse\|puede que no sea este" $S; then ok "1 e) (con «pruebacuelga» aún puesto: no lo ha cargado; solo estaba él pendiente: sin «puede que no sea este»)"; else ko "1 e) ha cargado RED.BIN otra vez o dice «puede que no sea este» sin motivo"; fi
miracap "1 e) el aviso en el escritorio, en español: qué se ha desactivado, por qué y el botón" arrseguro_aviso \
  texto 0 0 800 600 "el equipo no llegó a arrancar dos veces seguidas" negrita 0 0 800 600 "Aceptar" negrita 0 0 800 600 "Volver a activarlo"
mira "1 e) «Volver a activarlo» (sin usuarios: sin preguntar): activado otra vez para el próximo arranque" "^arranque seguro: RED.BIN, activado otra vez: se pondrá en marcha en el próximo arranque" \
  "escritorio: aviso: Activado otra vez"
if ! est | grep -q "^desactivado=RED"; then ok "1 e) y ARRANQUE.EST ya no lo lleva desactivado"; else ko "1 e) ARRANQUE.EST: $(est | tr '\n' '|')"; fi
mirabuscas "1 e) el botón «Volver a activarlo»"
# ---- 1 f) arreglado: se carga otra vez; (A-3) todo en su sitio
read -r f_ent f_cad f_s0 f_s1 <<< "$(python3 -I $K/est.py sitio $K/d.img)"
normal f
S=$K/f.txt
mira "1 f) con el driver arreglado (sin «pruebacuelga»), RED.BIN se pone en marcha otra vez; (A-3) el estado cambia 3 veces (empieza, listo, escritorio OK), todas en su sitio" \
  "^arranque seguro: el arranque anterior llegó al escritorio" "^arranque seguro: RED.BIN, listo$" \
  "^arranque seguro: escritorio OK (en .ARRANQUE.EST; 3 cambios en este arranque: 3 en su sitio, de un sector, y 0 con el archivo entero; [0-9]* ms escribiendo)$"
read -r g_ent g_cad g_s0 g_s1 <<< "$(python3 -I $K/est.py sitio $K/d.img)"
if [ -n "$f_ent" ] && [ "$f_ent" = "$g_ent" ] && [ "$f_cad" = "$g_cad" ] && [ "$f_s1" = "$g_s1" ] && grep -q "fase=escritorio OK" <<< "$(echo "$g_s0" | xxd -r -p)"; then
  ok "1 f) (A-3) desde fuera: tras esos 3 cambios en su sitio, la entrada de ARRANQUE.EST en la carpeta (fecha y tamaño), su cadena de la FAT ($f_cad) y su 2.º sector, iguales; el 1.º, «escritorio OK»"
else ko "1 f) (A-3) ARRANQUE.EST ha cambiado más que su 1.er sector: entrada $( [ "$f_ent" = "$g_ent" ] && echo igual || echo distinta), cadena $f_cad/$g_cad, 2.º sector $( [ "$f_s1" = "$g_s1" ] && echo igual || echo distinto)"; fi
if ! grep -q "no se pone en marcha\|SE DESACTIVA" $S; then ok "1 f) un arranque normal no salta nada"; else ko "1 f) se ha saltado algo"; fi
fsck.fat -n $K/d.img > $K/fsck.txt 2>&1 && ok "1 f) el disco, sano (fsck.fat)" || ko "1 f) fsck.fat: $(tail -n 3 $K/fsck.txt | tr '\n' '|')"
# ---- 2. DISPOSIT /ARRANQUE y /REACTIVAR
cp $K/limpio.img $K/d.img
haz $K/hecho.est "escritorio OK" "" "BT.BIN SONIDO.BIN NOEXISTE.BIN" ""
mcopy -o -i $K/d.img $K/hecho.est ::ARRANQUE.EST
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" \
  "disposit /reactivar sonido.bin" ":pausa 2" "n" ":pausa 2" "disposit /reactivar bt.bin" ":pausa 2" "s" ":pausa 2" "disposit /reactivar hola.bin" ":pausa 2" "s" ":pausa 2" \
  "disposit /arranque" ":pausa 2" salir apagar > $K/g.sal 2>&1
tr -d '\r' < $K/g.sal > $K/g.txt
S=$K/g.txt
mira "2. DISPOSIT /ARRANQUE: lo desactivado (lo que no es un driver vigilado, fuera)" \
  "^arranque seguro: desactivados por un fallo de arranque: SONIDO.BIN, BT.BIN$" "^Desactivados por un fallo de arranque: SONIDO.BIN, BT.BIN$" "^El estado se guarda en .ARRANQUE.EST.$"
mira "2. DISPOSIT /REACTIVAR: sin el modo administrador, no; con él, sí; lo que no está desactivado, se dice" \
  "^Para volver a activar un driver hace falta el modo administrador.$" "^BT.BIN: activado otra vez; se pondrá en marcha en el próximo arranque.$" \
  "^HOLA.BIN no está desactivado por un fallo de arranque.$" "^Desactivados por un fallo de arranque: SONIDO.BIN$"
if est | grep -qx "desactivado=SONIDO.BIN"; then ok "2. ARRANQUE.EST: SONIDO.BIN sigue desactivado y BT.BIN ya no"; else ko "2. ARRANQUE.EST: $(est | tr '\n' '|')"; fi
# ---- 3. (A-3) a medias
cp $K/limpio.img $K/d.img
haz $K/nue.est "arrancando" "RED.BIN" "" "RED.BIN:1"
mcopy -o -i $K/d.img $K/nue.est ::ARRANQUE.NUE
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/h.sal 2>&1
tr -d '\r' < $K/h.sal > $K/h.txt
S=$K/h.txt
mira "3. la corriente se fue entre borrar ARRANQUE.EST y cambiar de nombre ARRANQUE.NUE: se lee ARRANQUE.NUE (y cuenta)" \
  "^arranque seguro: RED.BIN SE DESACTIVA" "^Desactivados por un fallo de arranque: RED.BIN$"
if est | grep -qx "desactivado=RED.BIN" && ! saca $K/d.img ARRANQUE.NUE $K/nue2.txt; then ok "3. y queda un ARRANQUE.EST entero (sin ARRANQUE.NUE)"; else ko "3. ARRANQUE.EST: $(est | tr '\n' '|')"; fi
cp $K/limpio.img $K/d.img
haz $K/r0.est "arrancando" "RED.BIN" "BT.BIN" "RED.BIN:1" roto0
mcopy -o -i $K/d.img $K/r0.est ::ARRANQUE.EST
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/r0.sal 2>&1
tr -d '\r' < $K/r0.sal > $K/r0.txt
S=$K/r0.txt
mira "3. (A-3) el 1.er sector cortado a medias al cambiarlo en su sitio (la suma, mal): no se le culpa a ninguno, y lo desactivado (el 2.º sector) sigue" \
  "^arranque seguro: el 1.er sector de ARRANQUE.EST no está entero" "^Desactivados por un fallo de arranque: BT.BIN$"
if ! grep -q "SE DESACTIVA" $S; then ok "3. (y RED.BIN no se desactiva por un sector roto)"; else ko "3. ha desactivado algo con el 1.er sector roto"; fi
cp $K/limpio.img $K/d.img
haz $K/r1.est "escritorio OK" "" "BT.BIN" "" roto1
mcopy -o -i $K/d.img $K/r1.est ::ARRANQUE.EST
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/r1.sal 2>&1
tr -d '\r' < $K/r1.sal > $K/r1.txt
S=$K/r1.txt
mira "3. (A-3) el 2.º sector con la suma mal: sin lo desactivado (se arranca como siempre)" \
  "^arranque seguro: el 2.º sector de ARRANQUE.EST no está entero" "^Ningún driver desactivado por un fallo de arranque.$"
cp $K/limpio.img $K/d.img
head -c 900 /dev/urandom > $K/basura.est
printf '\r\nfase=arrancando\r\npendientes=\377\376\r\ndesactivado=\r\n' >> $K/basura.est
mcopy -o -i $K/d.img $K/basura.est ::ARRANQUE.EST
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/i.sal 2>&1
tr -d '\r' < $K/i.sal > $K/i.txt
S=$K/i.txt
mira "3. un ARRANQUE.EST de basura no impide arrancar (lo que no se entiende, fuera)" "^Ningún driver desactivado por un fallo de arranque.$" "^Hasta luego.$"
# ---- 4. solo lectura
cp $K/limpio.img $K/d.img
haz $K/sl.est "arrancando" "RED.BIN" "BT.BIN" "RED.BIN:1"
mcopy -o -i $K/d.img $K/sl.est ::ARRANQUE.EST
local antes; antes=$(md5sum < $K/d.img)
SOLO_LECTURA=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/j.sal 2>&1
tr -d '\r' < $K/j.sal > $K/j.txt
S=$K/j.txt
mira "4. con el disco de solo lectura: sin efecto (no desactiva RED.BIN), se dice y lo ya desactivado se respeta" \
  "^arranque seguro: la unidad del sistema (C:) es de solo lectura" "^Desactivados por un fallo de arranque: BT.BIN$" "^(La unidad del sistema es de solo lectura: no se lleva la cuenta de los arranques.)$"
if ! grep -q "RED.BIN SE DESACTIVA" $S && [ "$(md5sum < $K/d.img)" = "$antes" ]; then ok "4. y el disco no cambia"; else ko "4. ha desactivado o ha escrito en un disco de solo lectura"; fi
# ---- 5. minimo
cp $K/limpio.img $K/d.img
ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio minimo" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":pausa 1" > $K/k.sal 2>&1
tr -d '\r' < $K/k.sal > $K/k.txt
S=$K/k.txt
mira "5. «minimo» (a prueba de fallos): ni ACPI.BIN ni RED.BIN, y el escritorio arranca" \
  "^arranque seguro: ARRANQUE MINIMO" "^arranque seguro: ACPI.BIN no se pone en marcha (el arranque mínimo)" "^arranque seguro: RED.BIN no se pone en marcha (el arranque mínimo)" \
  "^escritorio: en marcha" "^arranque seguro: escritorio OK"
# ---- 6. (A-1) dos drivers: el culpable no es el último
cp $K/limpio.img $K/d.img
mcopy -n -i $K/d.img ::HOLA.BIN $K/SONIDO.BIN && mcopy -i $K/d.img $K/SONIDO.BIN ::SONIDO.BIN || { ko "6. no se hace el SONIDO.BIN de prueba"; }
cuelga m1 "pruebatarda=RED.BIN pruebacuelga=SONIDO.BIN"
S=$K/m1.txt
mira "6. (A-1) RED.BIN empieza y no llega a estar listo; luego, ya en el escritorio, SONIDO.BIN cuelga al empezar" \
  "^arranque seguro: (prueba, «pruebacuelga») SONIDO.BIN se cuelga al cargarse"
if est | grep -qx "pendientes=RED.BIN SONIDO.BIN"; then ok "6. ARRANQUE.EST: los dos pendientes, por el orden en que empezaron (pendientes=RED.BIN SONIDO.BIN)"; else ko "6. ARRANQUE.EST: $(est | tr '\n' '|')"; fi
cuelga m2 "pruebatarda=RED.BIN pruebacuelga=SONIDO.BIN"
normal m3 ":hasta 20 1 (arranque seguro)" ":pausa 2" ":captura arrseguro_varios"
S=$K/m3.txt
mira "6. (A-1) al tercero se desactiva RED.BIN (pendiente en los dos y el primero que empezó), no SONIDO.BIN (el último), y se dice que puede que no sea este" \
  "^arranque seguro: el arranque anterior no llegó al escritorio; sin terminar de cargarse: RED.BIN SONIDO.BIN$" \
  "^arranque seguro: RED.BIN, 2 seguidos sin terminar de cargarse$" "^arranque seguro: SONIDO.BIN, 2 seguidos sin terminar de cargarse$" \
  "^arranque seguro: RED.BIN SE DESACTIVA" "^arranque seguro: (se estaban cargando otros a la vez: puede que no sea este)$" \
  "^arranque seguro: SONIDO.BIN ha acabado sin colgarse$" "^arranque seguro: escritorio OK"
if ! grep -q "SONIDO.BIN SE DESACTIVA\|SONIDO.BIN no se pone en marcha" $S && est | grep -qx "desactivado=RED.BIN"; then ok "6. (A-1) SONIDO.BIN sigue activo (y se ha cargado: un programa que acaba no se culpa)"; else ko "6. SONIDO.BIN desactivado: $(est | tr '\n' '|')"; fi
miracap "6. (A-1) el aviso dice «puede que no sea este»" arrseguro_varios texto 0 0 800 600 "puede que no sea este"
# ---- 7. (A-2) apagar a mano antes de llegar
cp $K/limpio.img $K/d.img
ESCRIBE=1 DISCO=$K/d.img ARRANQUE="ordenes pruebatarda=RED.BIN" MODULOS= QEMU_MAS="$NIC" \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 30 1 C:.>" "ipconfig" ":pausa 3" salir apagar > $K/n1.sal 2>&1
tr -d '\r' < $K/n1.sal > $K/n1.txt
S=$K/n1.txt
if grep -q "^adiós" $S && ! grep -q "escritorio OK" $S && est | grep -qx "fase=arrancando" && est | grep -qx "pendientes=RED.BIN"; then
  ok "7. (A-2) apagado a mano antes de los 10 s del intérprete, con RED.BIN sin estar listo: no se da por bueno (fase=arrancando, pendientes=RED.BIN)"
else ko "7. (A-2) apagar a mano antes de llegar: $(grep -c 'escritorio OK' $S) / $(est | tr '\n' '|')"; fi
ESCRIBE=1 DISCO=$K/d.img ARRANQUE="ordenes" MODULOS= QEMU_MAS="$NIC" \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 30 1 C:.>" "ipconfig" ":hasta 20 1 arranque seguro: RED.BIN, listo" ":pausa 1" salir apagar > $K/n2.sal 2>&1
tr -d '\r' < $K/n2.sal > $K/n2.txt
S=$K/n2.txt
mira "7. (A-2) el siguiente lo cuenta como arranque que no llegó (RED.BIN, 1); y con RED.BIN listo, apagar enseguida ya no deja a nadie pendiente" \
  "^arranque seguro: RED.BIN, 1 seguidos sin terminar de cargarse$" "^arranque seguro: RED.BIN, listo$" "^adiós"
if est | grep -qx "pendientes=" && est | grep -qx "cuenta=RED.BIN:1"; then ok "7. ARRANQUE.EST: sin pendientes (RED.BIN listo) y la cuenta de RED.BIN, aún 1 (no llegó a los 10 s)"; else ko "7. ARRANQUE.EST: $(est | tr '\n' '|')"; fi
# ---- 8. sin tarjeta de red, ni Wi-Fi, ni Bluetooth: tras arrancar, nadie pendiente
# (RED.BIN puesto a la fuerza con «conred», sin tarjeta: se apunta y se queda
# esperando una; ACPI.BIN de verdad; SONIDO.BIN de verdad, sin tarjeta: acaba)
cp $K/limpio.img $K/d.img
if bash $AQUI/../acpi/pentium/hacer.sh $K/ACPI.BIN > $K/acpi.txt 2>&1 && bash $AQUI/nucleo32/sonido/hacer.sh $K/son > $K/son.txt 2>&1 \
   && mcopy -o -i $K/d.img $K/ACPI.BIN ::ACPI.BIN && mcopy -o -i $K/d.img $K/son/SONIDO.BIN ::SONIDO.BIN; then
  ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio conred" MEMORIA=64 MODULOS= \
    $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":pausa 1" > $K/o.sal 2>&1
  tr -d '\r' < $K/o.sal > $K/o.txt
  S=$K/o.txt
  mira "8. sin tarjeta de red, ni Wi-Fi, ni Bluetooth: ACPI.BIN, RED.BIN (sin tarjeta, a la fuerza: se queda esperando una) y SONIDO.BIN (sin tarjeta: acaba) dicen que están listos" \
    "^\(> \)\?arranque seguro: ACPI.BIN, listo$" "^\(> \)\?arranque seguro: RED.BIN, listo$" "^\(> \)\?arranque seguro: SONIDO.BIN, listo$" "^\(> \)\?arranque seguro: escritorio OK"
  # (junta 23/12: una línea del registro puede salir detrás del indicador «> » de la consola del núcleo, que
  # escribe a la vez por el puerto serie: «> arranque seguro: ACPI.BIN, listo»; la línea está, y se admite así)
  if ! grep -q "aún sin decir que estaban listos" $S && est | grep -qx "pendientes=" && est | grep -qx "fase=escritorio OK"; then ok "8. tras el arranque, la lista de pendientes, vacía (ninguno se queda pendiente para siempre: ni el que sigue vivo sin aparato)"
  else ko "8. quedan pendientes: $(grep 'aún sin decir' $S) / $(est | tr '\n' '|')"; fi
else ko "8. no se hacen ACPI.BIN o SONIDO.BIN: $(tail -n 1 $K/acpi.txt) $(tail -n 1 $K/son.txt)"; fi
if ! cat $K/b.txt $K/e.txt $K/f.txt $K/g.txt $K/h.txt $K/i.txt $K/j.txt $K/k.txt $K/m3.txt $K/n1.txt $K/n2.txt $K/r0.txt $K/r1.txt | grep -q "excepción\|\*\*\*"; then ok "en esos arranques, ni una excepción ni una queja del núcleo"
else ko "el núcleo se ha quejado: $(cat $K/*.txt | grep -m3 'excepción\|\*\*\*' | tr '\n' '|')"; fi
}
