@ECO OFF
REM COMPILA programa (sin el .CAS): de Castel a ensamblador, y de ahí al programa
SI .%1==. IR A USO
CASTEL %1.CAS -I \BIB
SI NIVEL 1 IR A FIN
ENSAMBLA %1.ASM
IR A FIN
:USO
ECO Se escribe asi: COMPILA SALUDO  (compila SALUDO.CAS)
:FIN
