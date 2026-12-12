@ECHO OFF
REM Prueba Hispa486-3 del IBM ThinkPad 380XD (tools/mkprueba_380xd_wifi.sh):
REM la Wi-Fi Lucent WaveLAN/ORiNOCO PC24E-H-ET (chip Hermes I) por la PC Card.
REM La red y la clave WEP salen de %ARRANQUE%\WIFI.TXT (Carlos lo escribe en
REM el PC antes de meter la CF): no hay que teclear nada. Todo queda en
REM %ARRANQUE%\PRUEBA: INFORME.TXT, WIFI.LOG (el registro del controlador
REM desde el arranque), WIFI2.LOG (el registro con el resumen del final),
REM PCMCIA.TXT y DESCARGA.TXT. La primera vez la lanza AUTOEXEC.BAT; para
REM repetirla: %ARRANQUE%\PRUEBA\PRUEBA
SET I=%ARRANQUE%\PRUEBA\INFORME.TXT
ECHO.
ECHO   PRUEBA DEL WI-FI DEL THINKPAD 380XD (Hispa486-3). Tarda unos minutos.
ECHO   No hay que tocar nada.
ECHO.
ECHO PRUEBA DEL WI-FI DEL THINKPAD 380XD (Hispa486-3, @VERSION@, hecha el @FECHA@) > %I%
VER >> %I%
ECHO. >> %I%
ECHO == 1. PC Card (PCMCIA) == >> %I%
%ARRANQUE%\HISPADOS\PCMCIA >> %I%
%ARRANQUE%\HISPADOS\PCMCIA /INFORME %ARRANQUE%\PRUEBA\PCMCIA.TXT /CALLA
ECHO 1/6 PC Card: hecho.
ECHO. >> %I%
ECHO == 2. La red y la clave de WIFI.TXT == >> %I%
TYPE %ARRANQUE%\WIFI.TXT | FIND "RED=" >> %I%
ECHO. >> %I%
ECHO == 3. WIFI (el controlador) y WIFI REDES == >> %I%
%ARRANQUE%\HISPADOS\WIFI >> %I%
%ARRANQUE%\HISPADOS\WIFI REDES >> %I%
%ARRANQUE%\HISPADOS\WIFI REDES >> %I%
TYPE %I% | FIND "dBm"
ECHO 2/6 Redes: buscadas (arriba, las que se ven).
ECHO. >> %I%
ECHO == 4. WIFI CONECTAR con WIFI.TXT == >> %I%
%ARRANQUE%\HISPADOS\WIFI CONECTAR /F:%ARRANQUE%\WIFI.TXT > %ARRANQUE%\PRUEBA\CONECTA.TXT
TYPE %ARRANQUE%\PRUEBA\CONECTA.TXT
TYPE %ARRANQUE%\PRUEBA\CONECTA.TXT >> %I%
%ARRANQUE%\HISPADOS\WIFI >> %I%
ECHO 3/6 Conectar: hecho (arriba, lo que ha dicho).
ECHO. >> %I%
ECHO == 5. CONFRED (DHCP) == >> %I%
%ARRANQUE%\HISPADOS\CONFRED >> %I%
%ARRANQUE%\HISPADOS\WIFI >> %I%
ECHO 4/6 Dirección (DHCP): pedida.
ECHO. >> %I%
ECHO == 6. PING == >> %I%
%ARRANQUE%\HISPADOS\PING 1.1.1.1 /N:4 >> %I%
%ARRANQUE%\HISPADOS\PING hispados.es /N:4 >> %I%
ECHO 5/6 Ping: hecho; ahora una descarga de 4,7 MB (puede tardar unos minutos)...
ECHO. >> %I%
ECHO == 7. DESCARGAR (4.721.831 octetos) == >> %I%
%ARRANQUE%\HISPADOS\DESCARGA /Y http://actualiza.hispados.es/hispados-0.9.37.paq %ARRANQUE%\PRUEBA\DESCARGA.PAQ > %ARRANQUE%\PRUEBA\DESCARGA.TXT
DIR %ARRANQUE%\PRUEBA\DESCARGA.PAQ >> %I%
IF EXIST %ARRANQUE%\PRUEBA\DESCARGA.PAQ DEL %ARRANQUE%\PRUEBA\DESCARGA.PAQ
%ARRANQUE%\HISPADOS\WIFI >> %I%
ECHO. >> %I%
ECHO == 8. El registro del controlador (WIFI2.LOG) == >> %I%
%ARRANQUE%\HISPADOS\WIFI REGISTRO %ARRANQUE%\PRUEBA\WIFI2.LOG >> %I%
ECHO 6/6 Descarga y registro: hechos.
ECHO. >> %I%
ECHO == Fin == >> %I%
ECHO Hecha > %ARRANQUE%\PRUEBA\HECHA.TXT
SET I=
ECHO.
ECHO   PRUEBA ACABADA. Lo que hay que mandar está en la tarjeta: la carpeta
ECHO   PRUEBA. Ahora sale el escritorio.
ECHO.
