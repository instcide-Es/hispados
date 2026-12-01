@ECHO OFF
PROMPT $P$G
PATH %ARRANQUE%\HISPADOS
TECLADO SP
ECHO.
ECHO Hispa-DOS desde el disquete PCMCIA: no se ha arrancado desde la tarjeta.
ECHO.
REM El informe: en el disquete y, si la tarjeta se lee, también en ella
PCMCIA /INFORME A:\PCMCIA.TXT
PCMCIA /INFORME
ECHO.
ECHO Mande el archivo PCMCIA.TXT (de la tarjeta o, si no está, del disquete).
