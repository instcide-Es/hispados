@ECHO OFF
REM Prueba del CD/DVD de Hispa-386 (tools/mkprueba_cd.sh): según la opción
REM del menú, HSPCD (el nuestro), UDVD2 + HSPCDX o UDVD2 + SHSUCDX. El CD,
REM en la R:. Todo se añade a \CD\CD.LOG de la memoria: es lo que hay que
REM mandar.
REM Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
IF "%CONFIG%"=="HSPCD" GOTO EMPIEZA
IF "%CONFIG%"=="CDX" GOTO EMPIEZA
IF "%CONFIG%"=="SHSU" GOTO EMPIEZA
ECHO.
ECHO   Esta prueba va con una de las tres primeras opciones del menú de
ECHO   arranque. Reinicie (Ctrl+Alt+Supr) y elija la 1, la 2 o la 3.
ECHO.
GOTO FIN

:EMPIEZA
ECHO. >> %ARRANQUE%\CD\CD.LOG
ECHO ========================================================== >> %ARRANQUE%\CD\CD.LOG
ECHO === Prueba del CD de Hispa-386, opción del menú: %CONFIG% >> %ARRANQUE%\CD\CD.LOG
ECHO ========================================================== >> %ARRANQUE%\CD\CD.LOG
VER >> %ARRANQUE%\CD\CD.LOG
ECHO --- La pantalla (lo que dijeron los drivers al arrancar) --- >> %ARRANQUE%\CD\CD.LOG
%ARRANQUE%\CD\CDPRUEBA /PANTALLA >> %ARRANQUE%\CD\CD.LOG
ECHO.
ECHO Prueba del CD (%CONFIG%). Tarda uno o dos minutos: no toque nada.
ECHO   1 de 8: la controladora SATA (EQUIPO /PCI)
ECHO --- EQUIPO /PCI --- >> %ARRANQUE%\CD\CD.LOG
EQUIPO /PCI >> %ARRANQUE%\CD\CD.LOG
IF NOT "%CONFIG%"=="SHSU" GOTO MEM
ECHO   2 de 8: SHSUCDX (si se cuelga aquí, haga una foto)
ECHO --- SHSUCDX /D:HSPLECT,R (se carga ahora) --- >> %ARRANQUE%\CD\CD.LOG
%ARRANQUE%\CD\SHSUCDX /D:HSPLECT,R >> %ARRANQUE%\CD\CD.LOG
ECHO --- SHSUCDX ha vuelto --- >> %ARRANQUE%\CD\CD.LOG
:MEM
ECHO   3 de 8: la memoria (MEM /C) y las unidades
ECHO --- MEM /C --- >> %ARRANQUE%\CD\CD.LOG
MEM /C >> %ARRANQUE%\CD\CD.LOG
ECHO --- UNIDADES --- >> %ARRANQUE%\CD\CD.LOG
UNIDADES >> %ARRANQUE%\CD\CD.LOG
ECHO   4 de 8: la interfaz de MSCDEX (CDXTEST)
ECHO --- CDXTEST (INT 2Fh 15xxh) --- >> %ARRANQUE%\CD\CD.LOG
%ARRANQUE%\CD\CDXTEST >> %ARRANQUE%\CD\CD.LOG
ECHO   5 de 8: DIR R:\
ECHO --- DIR R:\ --- >> %ARRANQUE%\CD\CD.LOG
DIR R:\ >> %ARRANQUE%\CD\CD.LOG
ECHO   6 de 8: elegir los archivos del CD
ECHO --- CDPRUEBA /ELIGE R: --- >> %ARRANQUE%\CD\CD.LOG
%ARRANQUE%\CD\CDPRUEBA /ELIGE R: %ARRANQUE%\CD\ELEGIDO.BAT >> %ARRANQUE%\CD\CD.LOG
IF ERRORLEVEL 1 GOTO NADA
CALL %ARRANQUE%\CD\ELEGIDO.BAT
ECHO   7 de 8: TYPE %CDT%
IF "%CDT%"=="" GOTO COPIA
ECHO --- TYPE %CDT% --- >> %ARRANQUE%\CD\CD.LOG
TYPE %CDT% >> %ARRANQUE%\CD\CD.LOG
ECHO. >> %ARRANQUE%\CD\CD.LOG
:COPIA
ECHO   8 de 8: COPY %CDF% a la memoria y comparar
ECHO --- COPY %CDF% --- >> %ARRANQUE%\CD\CD.LOG
COPY %CDF% %ARRANQUE%\CD\COPIA.BIN >> %ARRANQUE%\CD\CD.LOG
ECHO --- CDPRUEBA /COMPARA --- >> %ARRANQUE%\CD\CD.LOG
%ARRANQUE%\CD\CDPRUEBA /COMPARA %CDF% %ARRANQUE%\CD\COPIA.BIN >> %ARRANQUE%\CD\CD.LOG
IF ERRORLEVEL 1 GOTO DISTINTO
ECHO   La copia es idéntica al archivo del CD.
GOTO BORRA
:DISTINTO
ECHO   ¡La copia NO es idéntica (o no se ha podido leer)! Va en el registro.
:BORRA
IF EXIST %ARRANQUE%\CD\COPIA.BIN DEL %ARRANQUE%\CD\COPIA.BIN
GOTO HECHO

:NADA
ECHO --- No se lee ningún archivo de R: (¿sin CD, sin lector o sin driver?) --- >> %ARRANQUE%\CD\CD.LOG
ECHO.
ECHO   No se lee ningún archivo en la R: con esta opción. Puede ser que no
ECHO   haya CD dentro o que este driver no vea el lector: también sirve,
ECHO   queda apuntado. Siga con la siguiente opción.

:HECHO
ECHO === fin (%CONFIG%) >> %ARRANQUE%\CD\CD.LOG
ECHO.
ECHO   Hecho. Todo está en \CD\CD.LOG de la memoria. Si quiere, haga foto
ECHO   de la pantalla. Escriba APAGAR y siga con la siguiente opción.
ECHO.
:FIN
