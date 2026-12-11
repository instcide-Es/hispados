@ECHO OFF
REM Prueba sola del ThinkPad 380XD con Hispa-Pentium 0.8.24 (y la 3Com 3C589D).
REM La lanza el escritorio a los 25 s con «autoprueba» (la entrada 1 del menú).
REM Lo que sale va a PRUEBA.TXT, en esta tarjeta CF (y ARRANQUE.TXT y RED.LOG).
ECHO ==== PRUEBA DEL THINKPAD 380XD (Hispa-Pentium 0.8.24 + 3Com 3C589D) ==== > PRUEBA.TXT
VER >> PRUEBA.TXT
MEM >> PRUEBA.TXT
ECHO.
ECHO Prueba del ThinkPad 380XD: la red (3Com 3C589D), el sonido y el informe.
ECHO Lo que salga se guarda en PRUEBA.TXT, en la tarjeta CF. No toque nada.
ECHO.
ECHO ---- 1. IPCONFIG: la 3Com y la IP del router (DHCP) ---- >> PRUEBA.TXT
IPCONFIG >> PRUEBA.TXT
IPCONFIG
ECHO ---- 2. PING ---- >> PRUEBA.TXT
PING -n 4 actualiza.hispados.es >> PRUEBA.TXT
PING -n 4 1.1.1.1 >> PRUEBA.TXT
ECHO ---- 3. DESCARGAR: uno pequeño (1,5 K) y uno grande (7.561.509 octetos) ---- >> PRUEBA.TXT
DESCARGAR http://actualiza.hispados.es/versiones.txt VERSION.TXT >> PRUEBA.TXT
TYPE VERSION.TXT >> PRUEBA.TXT
ECHO Bajando 7 MB por la 3Com (unos minutos)...
DESCARGAR http://actualiza.hispados.es/hispa486-0.9.37.paq GRANDE.PAQ >> PRUEBA.TXT
DIR GRANDE.PAQ >> PRUEBA.TXT
DEL GRANDE.PAQ
PING -n 4 actualiza.hispados.es >> PRUEBA.TXT
ECHO ---- 4. EL SONIDO ---- >> PRUEBA.TXT
SONIDO /ESTADO >> PRUEBA.TXT
SONIDO /PROBAR >> PRUEBA.TXT
ECHO ---- 5. IPCONFIG /TODO (lo que ha apuntado la red) ---- >> PRUEBA.TXT
IPCONFIG /TODO >> PRUEBA.TXT
ECHO ---- 6. LOS DISPOSITIVOS ---- >> PRUEBA.TXT
DISPOSIT /INFORME >> PRUEBA.TXT
MEM >> PRUEBA.TXT
ECHO ==== FIN DE LA PRUEBA SOLA ==== >> PRUEBA.TXT
ECHO.
ECHO ==================================================================
ECHO   PRUEBA ACABADA. Lo de la red y el sonido está en PRUEBA.TXT.
ECHO   Ahora EL TECLADO: lo que dice el paso 5 del LEEME (una línea que
ECHO   empieza por ECHO y acaba en PRUEBA.TXT). Luego espere 1 minuto y
ECHO   apague (Inicio, Apagar).
ECHO ==================================================================
