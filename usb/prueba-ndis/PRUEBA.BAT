@ECHO OFF
REM Prueba de la red de Hispa-386 (Toshiba NB250): el driver NDIS 2 de
REM Realtek (RTEND.DOS) con HSPPMAN y HSPNDIS, o, para comparar, HSPRED.
REM Todo se añade a \RED\NDIS.LOG de la memoria: es lo que hay que mandar.
REM Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
IF "%CONFIG%"=="NDIS" GOTO EMPIEZA
IF "%CONFIG%"=="HSPRED" GOTO EMPIEZA
ECHO.
ECHO   Esta prueba va con una de las dos primeras opciones del menú de
ECHO   arranque: «Red NDIS 2 (prueba)» o «Red propia HSPRED (para comparar)».
ECHO   Reinicie (Ctrl+Alt+Supr) y elija una de las dos.
ECHO.
GOTO FIN

:EMPIEZA
ECHO.
ECHO Prueba de la red (%CONFIG%). Tarda menos de un minuto: no toque nada.
ECHO. >> %ARRANQUE%\RED\NDIS.LOG
ECHO ========================================================== >> %ARRANQUE%\RED\NDIS.LOG
ECHO === Prueba de red de Hispa-386, opción del menú: %CONFIG% >> %ARRANQUE%\RED\NDIS.LOG
ECHO ========================================================== >> %ARRANQUE%\RED\NDIS.LOG
VER >> %ARRANQUE%\RED\NDIS.LOG
ECHO   1 de 7: la tarjeta (EQUIPO /PCI)
ECHO --- EQUIPO /PCI --- >> %ARRANQUE%\RED\NDIS.LOG
EQUIPO /PCI >> %ARRANQUE%\RED\NDIS.LOG
ECHO   2 de 7: la memoria (MEM /C)
ECHO --- MEM /C --- >> %ARRANQUE%\RED\NDIS.LOG
MEM /C >> %ARRANQUE%\RED\NDIS.LOG
IF "%CONFIG%"=="HSPRED" GOTO PROPIA

ECHO   3 de 7: el driver de Realtek y HSPNDIS /P
IF NOT EXIST %ARRANQUE%\RED\RTEND.DOS GOTO FALTA
ECHO --- HSPNDIS /P --- >> %ARRANQUE%\RED\NDIS.LOG
%ARRANQUE%\HISPADOS\HSPNDIS /P >> %ARRANQUE%\RED\NDIS.LOG
IF ERRORLEVEL 1 GOTO NDISMAL
GOTO RED

:PROPIA
ECHO   3 de 7: la red propia (HSPRED)
ECHO --- HSPRED --- >> %ARRANQUE%\RED\NDIS.LOG
%ARRANQUE%\HISPADOS\HSPRED /DEPURA:%ARRANQUE%\RED\NDIS.LOG
IF ERRORLEVEL 1 GOTO REDMAL

:RED
ECHO   4 de 7: pedir dirección al router (CONFRED)
ECHO --- CONFRED --- >> %ARRANQUE%\RED\NDIS.LOG
CONFRED >> %ARRANQUE%\RED\NDIS.LOG
ECHO   5 de 7: PING al router
ECHO --- PING /P /N:4 --- >> %ARRANQUE%\RED\NDIS.LOG
PING /P /N:4 >> %ARRANQUE%\RED\NDIS.LOG
ECHO   6 de 7: descargar un archivo de actualiza.hispados.es
ECHO --- DESCARGAR --- >> %ARRANQUE%\RED\NDIS.LOG
DESCARGAR /Y http://actualiza.hispados.es/versiones.txt %ARRANQUE%\RED\VERS.TXT >> %ARRANQUE%\RED\NDIS.LOG
IF "%CONFIG%"=="HSPRED" HSPRED /INFO /DEPURA:%ARRANQUE%\RED\NDIS.LOG
GOTO DIR

:FALTA
ECHO --- FALTA RTEND.DOS en \RED: no se ha probado el NDIS 2 --- >> %ARRANQUE%\RED\NDIS.LOG
ECHO.
ECHO   ******************************************************************
ECHO   *  FALTA EL ARCHIVO RTEND.DOS EN LA CARPETA \RED DE LA MEMORIA   *
ECHO   *  Sin él no se puede probar.  Apague, lleve la memoria al PC    *
ECHO   *  con Windows y copie RTEND.DOS a la carpeta RED (lo explica    *
ECHO   *  RED\LEEME.TXT).                                               *
ECHO   ******************************************************************
GOTO DIR

:NDISMAL
ECHO --- HSPNDIS no se ha podido unir al driver de Realtek --- >> %ARRANQUE%\RED\NDIS.LOG
ECHO.
ECHO   HSPNDIS no ha podido unirse al driver de Realtek (lo pone arriba,
ECHO   en el registro). No se sigue con CONFRED ni PING.
GOTO DIR

:REDMAL
ECHO --- HSPRED no se ha cargado --- >> %ARRANQUE%\RED\NDIS.LOG
ECHO.
ECHO   HSPRED no se ha cargado (no encuentra la tarjeta).

:DIR
ECHO   7 de 7: lo que hay en \RED
ECHO --- DIR \RED --- >> %ARRANQUE%\RED\NDIS.LOG
DIR %ARRANQUE%\RED >> %ARRANQUE%\RED\NDIS.LOG
ECHO === fin (%CONFIG%) >> %ARRANQUE%\RED\NDIS.LOG
ECHO.
ECHO   Hecho. Todo está en \RED\NDIS.LOG de la memoria. Si quiere, haga
ECHO   foto de la pantalla. Ya puede apagar (APAGAR) y llevar la memoria
ECHO   al PC para mandar el archivo NDIS.LOG.
ECHO.
:FIN
