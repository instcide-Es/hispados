# Hispa-Pentium: novedades de cada versión

Lo que trae cada versión publicada, en pocas palabras. El detalle de cómo está
hecho va en [PENTIUM.md](../PENTIUM.md); las notas completas, en cada
[publicación de GitHub](https://github.com/instcide-Es/hispados/releases).
Los fallos de seguridad se cuentan sin detalles que sirvan para aprovecharlos.

**El Navegador sigue en pruebas**: mientras tanto, mejor no usarlo en páginas
que no sean de fiar.

<!-- 0.8.29: se rellena al cerrar la rama pentium-0829b -->

## 0.8.28 (14/12/2026, de pruebas y de seguridad)

Lo principal (instaladores con archivos de más de 2 GB, el CD en VirtualBox,
las memorias USB y los CD preparados, el modo administrador, los usuarios y
sus carpetas, los programas de Windows y el núcleo) está en las
[notas de la 0.8.28](https://github.com/instcide-Es/hispados/releases/tag/hispa-pentium-0.8.28).
Además, y no se dijo con estas palabras en todos los sitios:

- **Navegador 0.2.11**: una página con una imagen de medidas enormes o una
  tabla con un número de columnas desorbitado ya no hace escribir al Navegador
  fuera de su sitio (NV1 y NV2 de la auditoría).
- **Correo 1.0.8**: el servidor de una cuenta ya no puede cambiar los ajustes
  de las demás con un nombre de carpeta con saltos de línea, ni desbordar la
  lista de mensajes de POP3 con un recuento absurdo (CO1 y CO2).
- **Asistente de compatibilidad**: el CAB de dentro de un instalador se saca
  junto al .EXE comprobado, y el descompresor LZX ya no se sale de su sitio con
  un archivo preparado (D1 y D2).
- **Miniaturas**: con topes de puntos, de memoria y de tiempo (10 s).
- **Letras TrueType**: en la 0.8.28 solo se cerró uno de los cuatro fallos de
  las letras (el glifo de respaldo de la oficina). Los otros tres y el mismo
  fallo en el Lector de PDF quedaron para la 0.8.29.
