@ECHO OFF
REM Prueba del IBM ThinkPad 380XD (tools/mkprueba_380xd.sh): la PC Card, la
REM red 3Com 3C589D (el transceptor y el medio, antes y después de esperar
REM el enlace) y el sonido. El teclado del 380XD es francés (AZERTY): su
REM distribución está pendiente y aquí no se prueba. Todo queda en
REM %ARRANQUE%\PRUEBA (INFORME.TXT, RED.LOG, PCMCIA.TXT, DESCARGA.TXT) y el informe
REM del equipo en %ARRANQUE%\INFORMES\EQUIPOnn. La primera vez la lanza AUTOEXEC.BAT;
REM para repetirla: %ARRANQUE%\PRUEBA\PRUEBA
SET I=%ARRANQUE%\PRUEBA\INFORME.TXT
ECHO.
ECHO   PRUEBA DEL THINKPAD 380XD (Hispa486-2). Tarda unos minutos.
ECHO   Al final pregunta si ha sonado un pitido (S o N).
ECHO.
ECHO PRUEBA DEL THINKPAD 380XD (Hispa486-2, @VERSION@, hecha el @FECHA@) > %I%
VER >> %I%
ECHO. >> %I%
ECHO == 1. PC Card (PCMCIA) == >> %I%
%ARRANQUE%\HISPADOS\PCMCIA >> %I%
%ARRANQUE%\HISPADOS\PCMCIA /INFORME %ARRANQUE%\PRUEBA\PCMCIA.TXT /CALLA
ECHO 1/6 PC Card: hecho.
ECHO. >> %I%
ECHO == 2. Red (HSPRED /INFO, nada más arrancar) == >> %I%
%ARRANQUE%\HISPADOS\HSPRED /INFO >> %I%
ECHO. >> %I%
ECHO   Esperando 10 s a que la red vea el enlace...
ELEGIR /N /C:x /T:x,10 >NUL
ECHO == 2b. Red (HSPRED /INFO, 10 s después: el medio, el enlace) == >> %I%
%ARRANQUE%\HISPADOS\HSPRED /INFO >> %I%
ECHO. >> %I%
ECHO == 3. CONFRED (DHCP) == >> %I%
%ARRANQUE%\HISPADOS\CONFRED >> %I%
ECHO 2/6 Red: buscando una dirección (DHCP)...
ECHO. >> %I%
ECHO == 4. PING == >> %I%
%ARRANQUE%\HISPADOS\PING 1.1.1.1 /N:3 >> %I%
%ARRANQUE%\HISPADOS\PING hispados.es /N:3 >> %I%
ECHO 3/6 Red: ping hecho; ahora una descarga de 4,7 MB...
ECHO. >> %I%
ECHO == 5. DESCARGAR (4.721.831 octetos) == >> %I%
%ARRANQUE%\HISPADOS\HSPRED /INFO > %ARRANQUE%\PRUEBA\ANTES.TXT
%ARRANQUE%\HISPADOS\DESCARGA /Y http://actualiza.hispados.es/hispados-0.9.37.paq %ARRANQUE%\PRUEBA\DESCARGA.PAQ > %ARRANQUE%\PRUEBA\DESCARGA.TXT
DIR %ARRANQUE%\PRUEBA\DESCARGA.PAQ >> %I%
IF EXIST %ARRANQUE%\PRUEBA\DESCARGA.PAQ DEL %ARRANQUE%\PRUEBA\DESCARGA.PAQ
%ARRANQUE%\HISPADOS\HSPRED /INFO >> %I%
ECHO 4/6 Descarga: hecha.
ECHO. >> %I%
ECHO == 6. Sonido == >> %I%
SET >> %I%
%ARRANQUE%\HISPADOS\HSPSND /INFO >> %I%
ECHO.
ECHO   Ahora debe sonar un pitido de 2 segundos (los altavoces del portátil).
%ARRANQUE%\HISPADOS\SONAR /TONE 440 2000 >> %I%
%ARRANQUE%\HISPADOS\HSPSND /INFO >> %I%
ELEGIR /C:SNx /T:x,30 ¿Ha sonado el pitido (S o N)
IF ERRORLEVEL 3 GOTO NOCONT
IF ERRORLEVEL 2 GOTO NOSUENA
ECHO Pitido: SI ha sonado. >> %I%
GOTO SONFIN
:NOSUENA
ECHO Pitido: NO ha sonado (contestado N). >> %I%
GOTO SONFIN
:NOCONT
ECHO Pitido: no se ha contestado en 30 s. >> %I%
:SONFIN
ECHO 5/6 Sonido: hecho.
ECHO.
ECHO   Ahora el informe del equipo (unos segundos)...
%ARRANQUE%\HISPADOS\EQUIPO /INFORME /NOSONIDO >> %ARRANQUE%\PRUEBA\EQUIPO.TXT
ECHO 6/6 Informe del equipo: hecho.
ECHO. >> %I%
ECHO == Fin == >> %I%
ECHO Hecha > %ARRANQUE%\PRUEBA\HECHA.TXT
SET I=
ECHO.
ECHO   PRUEBA ACABADA. Lo que hay que mandar está en la tarjeta: la carpeta
ECHO   PRUEBA y la carpeta INFORMES. Ahora sale el escritorio.
ECHO.
