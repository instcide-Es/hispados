# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_wifitcp.sh - (WIFI-TCP) la parte 70 de pruebas.sh (SOLO=wifitcp), que
# lee este archivo («.»): la función parte_wifitcp, con los ayudantes de
# pruebas.sh (ok, ko, mira, saca) y sus carpetas ($AQUI, $P).
#
# Una descarga LARGA por el Wi-Fi (decenas de megas), que no se había probado
# nunca y es lo que fallaba en el Acer One 10 con las firmas del Escudo (21 y
# 25 MB: «Bajando ESCBASE.HPQ: 2 %» para siempre, o «el Wi-Fi se ha
# bloqueado»; lo demás, de menos de 2 MB, iba bien). La causa estaba en el
# cartero del núcleo (red.cas, pedir): el hueco de un pedido seguía «libre»
# mientras se llenaba, y con dos programas pidiendo a la vez a RED.BIN
# (WIFI.BIN, que le pasa las tramas sin parar, y DESCARGA, que lee su
# conexión) el reloj acababa cambiando de tarea justo ahí: los dos cogían el
# mismo hueco, uno se quedaba esperando para siempre y RED.BIN recibía un
# pedido mezclado («RED.BIN ya no conoce este Wi-Fi»: el enlace abajo, la
# conexión cortada con RST). Con el cable solo pide un programa a la vez.
#
# El punto de acceso de mentira (wifi/nucleo/sim.c) lleva un servidor HTTP
# (192.168.77.1:80, «GET /b/OCTETOS[/r/RAFAGA][/p/N]»: TCP de verdad, con
# ráfagas y una de cada N tramas perdida por el aire):
#   1. con la radio simulada: 40 MB con pérdidas, enteros y octeto a octeto
#      los que son; sin cortes ni «RED.BIN ya no conoce este Wi-Fi»;
#   2. con el controlador de la Realtek RTL8723BS contra su modelo (SDIO; la
#      cola de recepción del chip, de 16 K, se llena con las ráfagas): 20 MB.
parte_wifitcp() {
echo "== Hispa-Pentium: una descarga larga por el Wi-Fi (el servidor HTTP del punto de acceso de mentira; el cartero del núcleo con dos programas pidiendo a la vez) (WIFI-TCP) =="
local K=$P/wifitcp m n
rm -rf $K; mkdir -p $K/x
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $K/semilla.asm > /dev/null 2>&1 && nasm -f bin $K/semilla.asm -o $K/SEMILLA.BIN || { ko "(WIFI-TCP) semilla.cas no compila"; return; }
if ! $AQUI/nucleo32/disco.sh $K/d.img 32 red wifisim > $K/disco.txt 2>&1 || ! bash $AQUI/nucleo32/wifi/hacer.sh $K/WIFISIM.BIN chiprtl > $K/hacer.txt 2>&1; then
  ko "(WIFI-TCP) no se pueden hacer el disco o WIFISIM.BIN: $(tail -n 2 $K/disco.txt) $(tail -n 2 $K/hacer.txt)"
  return
fi
# un disco más grande (caben 40 MB), con lo mismo
mkfs.fat -F 32 -n HISPA -C $K/g.img 163840 > /dev/null && mcopy -s -n -i $K/d.img ::* $K/x/ > /dev/null 2>&1 && mcopy -s -i $K/g.img $K/x/* :: || { ko "(WIFI-TCP) no se puede hacer el disco grande"; return; }
# lo que tiene que llegar: cada octeto sale de su posición (sim_tcp_octeto)
python3 -I -c '
import sys
n = int(sys.argv[2])
open(sys.argv[1], "wb").write(bytes(((i * 31) ^ (i >> 8) ^ (i >> 16) ^ (i >> 24)) & 255 for i in range(n)))' $K/40.bin 40000000
head -c 20000000 $K/40.bin > $K/20.bin
# ---- 1. la radio simulada: 40 MB, con ráfagas y una de cada 37 tramas perdida ----
cp $K/g.img $K/a.img
MEMORIA=64 ESCRIBE=1 DISCO=$K/a.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN "redwifi /estado" ":pausa 8" "redwifi /conectar HispaPrueba" "clave de prueba" ":pausa 4" \
  "descargar http://192.168.77.1/b/40000000/r/48/p/37 g.bin" ":hasta 600 1 Hecho: \|DESCARGAR: " ":pausa 2" "redwifi /estado" ":pausa 2" > $K/a.sal 2>&1
tr -d '\r' < $K/a.sal | sed 's/\.\.\.*//g' > $K/a.txt
S=$K/a.txt
mira "(WIFI-TCP) 40 MB por el Wi-Fi (la radio simulada, WPA2 con las claves renovándose), con ráfagas y una de cada 37 tramas perdida: la descarga acaba" \
  "SIM: tcp: piden 40000000 octetos (ráfagas de 48 tramas; se pierde una de cada 37)" "SIM: tcp: servidos 40000000 octetos en [0-9]* segmentos ([0-9]* vueltas atrás, [0-9]* perdidos a propósito)" \
  "Hecho: g.bin, 40000000 octetos en "
if ! grep -q "ya no conoce este Wi-Fi\|corta la conexión\|RED.BIN no contesta\|DESCARGAR: \|se ha perdido la red\|excepción\|\*\*\*" $S; then
  ok "(WIFI-TCP) sin un corte: ni «RED.BIN ya no conoce este Wi-Fi», ni RST, ni el enlace abajo, ni reintentos de DESCARGAR (el cartero del núcleo no mezcla los pedidos de WIFI.BIN y de DESCARGA)"
else ko "(WIFI-TCP) la descarga larga por el Wi-Fi tiene cortes:"; grep "ya no conoce este Wi-Fi\|corta la conexión\|RED.BIN no contesta\|DESCARGAR: \|se ha perdido la red\|excepción\|\*\*\*" $S | head -6 | sed 's/^/        /'; fi
if saca $K/a.img G.BIN $K/a.bin && cmp -s $K/a.bin $K/40.bin; then ok "(WIFI-TCP) y lo bajado es, octeto a octeto, lo que mandó el punto de acceso (40.000.000 octetos)"
else ko "(WIFI-TCP) lo bajado no es lo que se mandó: $(stat -c %s $K/a.bin 2> /dev/null) octetos; $(cmp $K/a.bin $K/40.bin 2>&1 | head -1)"; fi
n=$(sed -n 's/.*SIM: tcp: servidos [0-9]* octetos en [0-9]* segmentos (\([0-9]*\) vueltas atrás.*/\1/p' $S | head -1)
if [ "${n:-0}" -ge 100 ]; then ok "(WIFI-TCP) con las pérdidas de verdad: el punto de acceso ha tenido que volver atrás $n veces (TCP de RED.BIN: ACK repetidos, sin perder el hilo)"
else ko "(WIFI-TCP) la prueba no ha perdido tramas (vueltas atrás: ${n:-ninguna})"; fi
# ---- 2. la RTL8723BS (su controlador y el SDIO, contra el modelo): 20 MB ----
python3 -I -c '
import sys
b = bytearray((k * 131 + (k >> 7)) & 255 for k in range(32108))
b[0:32] = bytes(32); b[0] = 1; b[1] = 0x53; b[2] = 0x10; b[4] = 0x23
open(sys.argv[1], "wb").write(b)' $K/rtl8723bs_nic.bin
printf 'WifiSimulada=CHIP\r\n' > $K/RED.INI
cp $K/g.img $K/b.img
mcopy -o -i $K/b.img $K/WIFISIM.BIN ::WIFI.BIN && mcopy -o -i $K/b.img $K/RED.INI :: && mmd -i $K/b.img ::FIRMWARE && mcopy -i $K/b.img $K/rtl8723bs_nic.bin ::FIRMWARE/
MEMORIA=64 ESCRIBE=1 DISCO=$K/b.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN "redwifi /estado" ":pausa 8" "redwifi /conectar HispaPrueba" "clave de prueba" ":pausa 4" \
  "descargar http://192.168.77.1/b/20000000/r/48 g.bin" ":hasta 400 1 Hecho: \|DESCARGAR: " ":pausa 2" "redwifi /estado" ":pausa 2" > $K/b.sal 2>&1
tr -d '\r' < $K/b.sal | sed 's/\.\.\.*//g' > $K/b.txt
S=$K/b.txt
mira "(WIFI-TCP) 20 MB con la Realtek RTL8723BS (su controlador y el SDIO contra el modelo; la cola de recepción del chip se llena con las ráfagas y se pierden tramas): la descarga acaba" \
  "^wifi: Se usa la radio de las Realtek RTL8723BS por SDIO" "SIM: tcp: servidos 20000000 octetos en " "Hecho: g.bin, 20000000 octetos en "
if ! grep -q "ya no conoce este Wi-Fi\|corta la conexión\|RED.BIN no contesta\|DESCARGAR: \|se ha perdido la red\|MODELO:\|AVISO: conectado\|excepción\|\*\*\*" $S \
  && saca $K/b.img G.BIN $K/b.bin && cmp -s $K/b.bin $K/20.bin; then
  ok "(WIFI-TCP) sin un corte ni una queja del modelo, y lo bajado es lo que se mandó (20.000.000 octetos)"
else ko "(WIFI-TCP) con la RTL8723BS, la descarga larga falla:"; grep "ya no conoce este Wi-Fi\|corta la conexión\|RED.BIN no contesta\|DESCARGAR: \|se ha perdido la red\|MODELO:\|AVISO: conectado\|excepción\|\*\*\*" $S | head -6 | sed 's/^/        /'; cmp $K/b.bin $K/20.bin 2>&1 | head -1 | sed 's/^/        /'; fi
}
