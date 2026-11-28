@ECHO OFF
REM La prueba del CD de música (tools/mkprueba_cdmusica.sh): todo, al final
REM de \CDMUSICA.LOG de la memoria (no borra lo de antes).
SET LOG=%ARRANQUE%\CDMUSICA.LOG
ECHO.>> %LOG%
ECHO ======== Prueba del CD de música: opción %CONFIG% (@VERSION@, @FECHA@) ========>> %LOG%
VER >> %LOG%
ECHO --- El lector y la controladora (EQUIPO /PCI) --->> %LOG%
EQUIPO /PCI >> %LOG%
ECHO --- Lo que dijo HSPSND al cargarse, y HSPSND /INFO --->> %LOG%
TYPE %ARRANQUE%\CDM\HSPSND.TXT >> %LOG%
HSPSND /INFO >> %LOG%
ECHO.
ECHO   Primero, la prueba del lector: 10 segundos de la primera canción por
ECHO   cada forma. Después de cada una pregunta si ha sonado: pulse S o N.
ECHO.
CDMUSICA R: /DIAG /LOG:%LOG%
ECHO.
ECHO   Ahora el reproductor. Teclas: flechas para elegir, Intro para tocar,
ECHO   Espacio pausa, N y P siguiente y anterior, + y - volumen, Esc salir.
PAUSE
IF "%CONFIG%"=="ANALOG" CDMUSICA R: /ANALOGICA
IF NOT "%CONFIG%"=="ANALOG" CDMUSICA R: /DIGITAL
ECHO.
ECHO   Hecho. Para apagar: APAGAR e Intro. (Para volver al reproductor: CDMUSICA)
