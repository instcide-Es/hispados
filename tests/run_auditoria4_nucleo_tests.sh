#!/bin/bash
# Hallazgos MEDIOS de la auditoría del 02/12/2026 en el núcleo de Hispa-DOS
# (los ALTOS, en run_auditoria3_nucleo_tests.sh):
#  K7) crear (3Ch) sin handles libres: el error 4 y el archivo que ya estaba,
#      COMO ESTABA (antes se vaciaba y luego faltaba el handle; el N5 de
#      Hispa-8086); 5Ah sin handles: el error 4 y ningún archivo nuevo
#      (antes quedaba uno creado y sin abrir).
#  K8) un nombre con dos puntos («DATOS.DBF.BAK»): error 2 al crear y al
#      abrir, y DATOS.DBF como estaba (antes se recortaba a DATOS.DBF y se
#      vaciaba; MS-DOS 6.22, probado como caja negra, da el error 2); una ruta
#      de más de 127: error 3 (antes se recortaba: «.\.\...\DATOS.DBFXXXXX»
#      abría DATOS.DBF).
#      Tras DeepSeek (abogado del diablo): FICHAS2, la SFT llena con FCB y la
#      JFT con sitio: 3Ch y 16h, el error y los archivos como estaban; la ruta
#      larga, una que recortada a 127 sería otro archivo (D), al abrir y al
#      crear; DOSSONDA, los bordes, frente a MS-DOS 6.22 (caja negra): igual,
#      salvo dos diferencias seguras: dos puntos en 39h/41h/4Eh/56h dan 2
#      (MS-DOS, 3; en 3Ch/3Dh los dos dan 2) y más de 127 letras, error 3
#      (MS-DOS las acepta si, simplificadas, caben).
#  K9) un FCB con el índice de la SFT de un archivo abierto con un handle:
#      escribir con él (15h) falla y ese archivo sigue como estaba (antes se
#      escribía en él: fcb_sft solo miraba que la SFT estuviera en uso).
#  D2) (HSPXMS) XMS 0Bh con el handle 0 (origen o destino) y una longitud que se
#      pasa del primer mega y la HMA: error A6h y el sistema sigue (antes se
#      copiaba entero por encima de la HMA y del primer EMB: se colgaba).
#  S5) (el intérprete) «COPY A.TXT+A.TXT» sin destino: A como estaba, como
#      MS-DOS 6.22 (antes se añadía a sí mismo sin fin, hasta llenar el disco);
#      «COPY C+B» y «COPY A+B D», como siempre.
#  S2) (el intérprete) sin memoria para el entorno de /E, el heredado: un SET
#      largo dice que no hay sitio (antes escribía más allá y se colgaba); y
#      con menos memoria de la que necesita para arrancar, lo dice y sale
#      (antes se perdía): LLENAENT, de 600h a D40h párrafos libres; la cadena
#      de MCB, siempre sana.
#  S1) Ctrl+C en un CALL desde un FOR con la salida redirigida: lo de después
#      sale por la consola (antes quedaba redirigida para siempre).
#  S4) (comprobación) nueve Ctrl+C dentro de COPY CON y la redirección sigue
#      (por la serie no se reproducía el fallo de antes: cerrar los handles de
#      COPY tras un Ctrl+C se mira leyendo el código).
#  K5) dos disquetes SIN número de serie (sin 29h: antes de DOS 4) y con otro
#      nombre OEM: COPY CON con el primero, se cambia por el segundo y se
#      sigue escribiendo: el segundo, tal cual (antes se le escribían el
#      directorio y la FAT del primero).
#  K6) (comprobación) un aviso de cambio sin cambio (el MISMO disquete otra
#      vez, como hacen muchas disqueteras): COPY CON sigue y X.TXT queda con
#      las dos líneas y el disco sano.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
Q="qemu-system-i386 -display none -serial stdio -monitor none -parallel none"
conv() { tr -d '\r' < "$1" | iconv -f CP437 -t UTF-8 -c > "$1.txt"; }
check() { if grep -qF -- "$2" "$1.txt"; then echo "  OK   $2"; else echo "  FAIL $2"; fail=1; fi; }
show() { if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for f in "$@"; do echo "--- $f ---"; cat "$f.txt"; done; fi; }
nasm -f bin -o $T/FICHAS.COM tests/progs/fichas.asm || exit 1
nasm -f bin -o $T/DOSPUNTO.COM tests/progs/dospunto.asm || exit 1
nasm -f bin -o $T/FCBRANCI.COM tests/progs/fcbranci.asm || exit 1
nasm -f bin -o $T/FICHAS2.COM tests/progs/fichas2.asm || exit 1
nasm -f bin -o $T/DOSSONDA.COM tests/progs/dossonda.asm || exit 1
# B: X.TXT (para abrirlo muchas veces) e Y.TXT (con algo dentro)
mformat -C -i $T/b.img -f 1440 ::
printf 'x' > $T/X.TXT; printf 'lo que hay' > $T/Y.TXT; printf 'original' > $T/DATOS.DBF; printf 'intacto' > $T/VICTIMA.TXT
printf 'lo de y2' > $T/Y2.TXT; printf 'lo de y3' > $T/Y3.TXT; printf 'd' > $T/D
mcopy -i $T/b.img $T/X.TXT $T/Y.TXT $T/DATOS.DBF $T/VICTIMA.TXT $T/Y2.TXT $T/Y3.TXT $T/D ::
mmd -i $T/b.img ::K8 ::K8/SUB; mcopy -i $T/b.img $T/DATOS.DBF ::K8/DATOS.DBF
cp "$IMG" $T/f.img
mcopy -o -i $T/f.img $T/FICHAS.COM $T/DOSPUNTO.COM $T/FCBRANCI.COM $T/FICHAS2.COM $T/DOSSONDA.COM ::
{ sleep 6
  for c in 'B:' 'A:\FICHAS' 'A:\DOSPUNTO' 'A:\FCBRANCI' 'A:\FICHAS2' 'CD \K8' 'A:\DOSSONDA' 'CD \' 'ECHO fin-audit4'; do printf '%s\r' "$c"; sleep 2; done
  sleep 1
} | timeout 60 $Q -drive file=$T/f.img,format=raw,if=floppy,index=0 -drive file=$T/b.img,format=raw,if=floppy,index=1 \
      -boot a -no-reboot > $T/l1 2>&1
conv $T/l1
echo "== Hispa-DOS, auditoría del 02/12 (MEDIOS): K7 (crear sin handles), K8 (dos puntos, rutas largas), K9 (FCB rancio) =="
check $T/l1 "FICHAS: 3Ch=1,0004 5Ah=1,0004"
v=$(mtype -i $T/b.img ::Y.TXT 2>/dev/null)
if [ "$v" = "lo que hay" ]; then echo "  OK   K7: Y.TXT sigue como estaba"; else echo "  FAIL K7: Y.TXT = «$v»"; fail=1; fi
n=$(mdir -b -i $T/b.img :: 2>/dev/null | grep -c -i '\.TMP$')
if [ "$n" = 0 ]; then echo "  OK   K7: 5Ah no ha dejado ningún archivo"; else echo "  FAIL K7: en B: hay $n .TMP: $(mdir -b -i $T/b.img :: 2>/dev/null | tr '\n' ' ')"; fail=1; fi
r=$(mtype -i $T/b.img ::RES.TXT 2>/dev/null | tr -d '\r\n')
if [ "$r" = "crear=1,0002 abrir=1,0002 abc=1,0002 largo=1,0003 clargo=1,0003" ]; then echo "  OK   K8: dos puntos, error 2 (crear, abrir, A.B.C); más de 127, error 3 (abrir y crear)"; else echo "  FAIL K8: «$r»"; fail=1; fi
v=$(mtype -i $T/b.img ::D 2>/dev/null)
if [ "$v" = "d" ]; then echo "  OK   K8: D (lo que sería la ruta larga recortada) sigue como estaba"; else echo "  FAIL K8: D = «$v»"; fail=1; fi
check $T/l1 "FICHAS2: 3Ch=1,0004 16h=FF"
v=$(mtype -i $T/b.img ::Y2.TXT 2>/dev/null)$(mtype -i $T/b.img ::Y3.TXT 2>/dev/null)
if [ "$v" = "lo de y2lo de y3" ]; then echo "  OK   K7: con la SFT llena, Y2.TXT (3Ch) e Y3.TXT (16h) siguen como estaban"; else echo "  FAIL K7: con la SFT llena: «$v»"; fail=1; fi
r=$(mtype -i $T/b.img ::K8/RES2.TXT 2>/dev/null | tr -d '\r' | paste -sd ' ')
e="md2=1,0002 del2=1,0002 ff2=1,0002 ren2=1,0002 sube=0,0005 l127=0,0005 l128=1,0003 c132=1,0003 s5b=1,0004 s3c=1,0004"
if [ "$r" = "$e" ]; then echo "  OK   los bordes (DOSSONDA), como MS-DOS 6.22 salvo las dos diferencias apuntadas"; else echo "  FAIL DOSSONDA: «$r»"; fail=1; fi
v=$(mtype -i $T/b.img ::DATOS.DBF 2>/dev/null)
if [ "$v" = "original" ]; then echo "  OK   K8: DATOS.DBF sigue como estaba"; else echo "  FAIL K8: DATOS.DBF = «$v»"; fail=1; fi
check $T/l1 "FCBRANCI-FIN"
if grep -q '^FCB15=00' $T/l1.txt; then echo "  FAIL K9: 15h con el índice de otra SFT ha escrito (AL=00)"; fail=1; else echo "  OK   K9: 15h con el índice de otra SFT no escribe ($(grep -o '^FCB15=..' $T/l1.txt))"; fi
v=$(mtype -i $T/b.img ::VICTIMA.TXT 2>/dev/null)
if [ "$v" = "intacto" ]; then echo "  OK   K9: VICTIMA.TXT sigue como estaba"; else echo "  FAIL K9: VICTIMA.TXT = «${v:0:20}...»"; fail=1; fi
check $T/l1 "fin-audit4"
# D2, con HSPXMS
nasm -f bin -o $T/XMSH0.COM tests/progs/xmsh0.asm || exit 1
cp "$IMG" $T/x.img
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/x.img $T/CONFIG.SYS $T/XMSH0.COM ::
{ sleep 6; for c in 'A:\XMSH0' 'ECHO sigue-vivo'; do printf '%s\r' "$c"; sleep 3; done; sleep 1; } \
  | timeout 25 $Q -m 32 -drive file=$T/x.img,format=raw,if=floppy,index=0 -boot a -no-reboot > $T/l2 2>&1
conv $T/l2
check $T/l2 "XMSH0: d1=0,A6 borde=1,00 pasa=0,A6 orig=0,A4 testigo=SI"
check $T/l2 "sigue-vivo"
# S5
mformat -C -i $T/c.img -f 1440 ::
printf 'abc' > $T/A.TXT; printf 'def' > $T/B.TXT; printf 'xyz' > $T/C.TXT
mcopy -i $T/c.img $T/A.TXT $T/B.TXT $T/C.TXT ::
{ sleep 6; for c in 'B:' 'COPY A.TXT+A.TXT' 'COPY C.TXT+B.TXT' 'COPY A.TXT+B.TXT D.TXT' 'ECHO fin-s5'; do printf '%s\r' "$c"; sleep 3; done; sleep 1; } \
  | timeout 35 $Q -drive file="$IMG",format=raw,if=floppy,index=0,snapshot=on -drive file=$T/c.img,format=raw,if=floppy,index=1 -boot a -no-reboot > $T/l3 2>&1
conv $T/l3
v="$(mtype -i $T/c.img ::A.TXT 2>/dev/null)|$(mtype -i $T/c.img ::C.TXT 2>/dev/null)|$(mtype -i $T/c.img ::D.TXT 2>/dev/null)"
if [ "$v" = "abc|xyzdef|abcdef" ]; then echo "  OK   S5: COPY A+A deja A como estaba; C+B y A+B D, bien"; else echo "  FAIL S5: «$v»"; fail=1; fi
check $T/l3 "fin-s5"
# S2 y el arranque con poca memoria
nasm -f bin -o $T/LLENAENT.COM tests/progs/llenaent.asm || exit 1
cp "$IMG" $T/e.img; mcopy -o -i $T/e.img $T/LLENAENT.COM ::
{ sleep 6; for c in 'A:\LLENAENT' 'ECHO fin-s2'; do printf '%s\r' "$c"; sleep 40; done; } \
  | timeout 90 $Q -drive file=$T/e.img,format=raw,if=floppy,index=0 -boot a -no-reboot > $T/l4 2>&1
conv $T/l4
check $T/l4 "LLENAENT-FIN"
check $T/l4 "Memoria insuficiente para el intérprete de órdenes"
check $T/l4 "No queda espacio en el entorno"
if grep -q '48h=07' $T/l4.txt; then echo "  FAIL S2: la cadena de MCB, rota"; fail=1; else echo "  OK   S2: la cadena de MCB, sana con todos los huecos"; fi
check $T/l4 "fin-s2"
# S1 y S4
mformat -C -i $T/d.img -f 1440 ::; printf 'PAUSE\r\n' > $T/S.BAT; mcopy -i $T/d.img $T/S.BAT ::
{ sleep 6; printf 'B:\r'; sleep 1
  for i in 1 2 3 4 5 6 7 8 9; do printf 'COPY CON X%d.TXT\r' $i; sleep 1; printf 'hola\r'; sleep 0.5; printf '\003'; sleep 1.5; done
  printf 'ECHO redir-va > R.TXT\r'; sleep 2
  printf 'FOR %%A IN (1) DO CALL S.BAT > O.TXT\r'; sleep 2; printf '\003'; sleep 2; printf 'ECHO consola-ok\r'; sleep 2; } \
  | timeout 55 $Q -drive file="$IMG",format=raw,if=floppy,index=0,snapshot=on -drive file=$T/d.img,format=raw,if=floppy,index=1 -boot a -no-reboot > $T/l5 2>&1
conv $T/l5
if grep -q '^consola-ok' $T/l5.txt && ! mtype -i $T/d.img ::O.TXT 2>/dev/null | grep -q consola-ok; then echo "  OK   S1: tras Ctrl+C en un CALL desde un FOR redirigido, lo de después sale por la consola"; else echo "  FAIL S1: lo de después del Ctrl+C no sale por la consola"; fail=1; fi
v=$(mtype -i $T/d.img ::R.TXT 2>/dev/null | tr -d '\r\n')
if [ "$v" = "redir-va" ]; then echo "  OK   S4: tras nueve Ctrl+C en COPY CON, la redirección sigue"; else echo "  FAIL S4: R.TXT = «$v»"; fail=1; fi
# K5: el cambio de disquete sin número de serie
sinserie() { mformat -C -i $1 -f 1440 -v $2 -N 11111111 ::; python3 -I -c "
import sys; f=open(sys.argv[1],'r+b'); b=bytearray(f.read(512)); b[3:11]=sys.argv[2].encode().ljust(8)[:8]; b[0x26]=0; b[0x27:0x2B]=bytes(4); f.seek(0); f.write(b)" $1 $3; }
sinserie $T/k1.img UNO DISCO1; sinserie $T/k2.img DOS DISCO2; printf 'nada' > $T/N.TXT; mcopy -i $T/k2.img $T/N.TXT ::; cp $T/k2.img $T/k2.antes
{ sleep 6; printf 'B:\r'; sleep 1; printf 'COPY CON X.TXT\r'; sleep 1; printf 'linea uno\r'; sleep 2
  printf 'change fb %s/k2.img raw\n' $T | socat - UNIX-CONNECT:$T/m.sock > /dev/null; sleep 2
  printf 'linea dos\r'; sleep 1; printf '\032\r'; sleep 4; printf 'A\r'; sleep 2; printf 'ECHO fin-k5\r'; sleep 2; } \
  | timeout 40 qemu-system-i386 -display none -serial stdio -monitor unix:$T/m.sock,server,nowait -parallel none \
      -drive file="$IMG",format=raw,if=floppy,index=0,snapshot=on -drive file=$T/k1.img,format=raw,if=floppy,index=1,id=fb -boot a -no-reboot > $T/l6 2>&1
conv $T/l6
if cmp -s $T/k2.img $T/k2.antes; then echo "  OK   K5: el segundo disquete (sin número de serie), tal cual"; else echo "  FAIL K5: se ha escrito en el segundo disquete"; fail=1; fi
check $T/l6 "fin-k5"
# K6: la falsa alarma
mformat -C -i $T/k3.img -f 1440 -v UNO ::
{ sleep 6; printf 'B:\r'; sleep 1; printf 'COPY CON X.TXT\r'; sleep 1; printf 'linea uno\r'; sleep 2
  printf 'change fb %s/k3.img raw\n' $T | socat - UNIX-CONNECT:$T/m2.sock > /dev/null; sleep 2
  printf 'linea dos\r'; sleep 1; printf '\032\r'; sleep 4; printf 'ECHO fin-k6\r'; sleep 2; } \
  | timeout 35 qemu-system-i386 -display none -serial stdio -monitor unix:$T/m2.sock,server,nowait -parallel none \
      -drive file="$IMG",format=raw,if=floppy,index=0,snapshot=on -drive file=$T/k3.img,format=raw,if=floppy,index=1,id=fb -boot a -no-reboot > $T/l7 2>&1
conv $T/l7
v=$(mtype -i $T/k3.img ::X.TXT 2>/dev/null | tr -d '\r' | paste -sd '|')
if [ "$v" = "linea uno|linea dos" ] && fsck.fat -n $T/k3.img > /dev/null 2>&1; then echo "  OK   K6: un aviso de cambio sin cambio: X.TXT entero y el disco sano"; else echo "  FAIL K6: X.TXT = «$v», fsck: $(fsck.fat -n $T/k3.img > /dev/null 2>&1 && echo bien || echo mal)"; fail=1; fi
show $T/l1 $T/l2 $T/l3 $T/l4 $T/l5 $T/l6 $T/l7
exit $fail
