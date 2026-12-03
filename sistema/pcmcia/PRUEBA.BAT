@ECHO OFF
REM Prueba de PCMCIA (docs/PCMCIA.md). Deja en A:\PCMCIA.TXT lo que se ve:
REM el controlador (82365) o el puente CardBus (su configuración PCI y sus
REM registros) y las tarjetas. Si hay tarjeta de disco (X:), escribe en ella
REM PRUEBA.TXT con la ñ y lo vuelve a leer (A:\PCMCIA2.TXT).
ECHO Prueba de PCMCIA: un momento...
A:\HISPADOS\PCMCIA /INFORME A:\PCMCIA.TXT
IF NOT EXIST X:\NUL GOTO FIN
ECHO Prueba de escritura: año, niño, señal, ¿qué tal? > X:\PRUEBA.TXT
DIR X:\ > A:\PCMCIA2.TXT
TYPE X:\PRUEBA.TXT >> A:\PCMCIA2.TXT
TYPE X:\PRUEBA.TXT
A:\HISPADOS\PCMCIA /INFORME
:FIN
ECHO.
ECHO Hecho: mande A:\PCMCIA.TXT (y A:\PCMCIA2.TXT si está).
