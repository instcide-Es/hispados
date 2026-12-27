/* version.h - la versión y la SERIE de Hispa-ARM, en un solo sitio (lo leen
 * hispa.h, arranque.S —el sello—, haz_imagen.sh, pruebas_qemu.py y
 * tools/arm_paquete.py).
 *
 * La SERIE es el número que manda en las actualizaciones por red (0.0.7): solo
 * sube, y una placa no acepta un paquete cuya serie no sea MAYOR que la del
 * núcleo en marcha. La versión es para las personas. Cada serie firmada con
 * la clave de verdad se apunta en docs/ARM.md («Series firmadas») y en
 * series_firmadas.txt.
 *
 * Solo #define (lo incluye también el ensamblador).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_ARM_VERSION_H
#define HISPA_ARM_VERSION_H

#ifndef HISPA_ARM_MAYOR
#define HISPA_ARM_MAYOR  0
#endif
#ifndef HISPA_ARM_MENOR
#define HISPA_ARM_MENOR  0
#endif
#ifndef HISPA_ARM_PARCHE
#define HISPA_ARM_PARCHE 10
#endif
#ifndef HISPA_ARM_SERIE
#define HISPA_ARM_SERIE  10
#endif

/* el «protocolo de traspaso»: cómo entra un núcleo cargado en caliente (en
 * EL1, con x0 = árbol de dispositivos, x1 = «HISPAKEX», x2 = el bloque de
 * traspaso). El día que cambie (entrar en EL2…), el núcleo viejo se niega a
 * saltar a uno que pida otro número en vez de saltar a ciegas. */
#define HISPA_ARM_PROTOCOLO_TRASPASO 1

#define HISPA_CAD_(x) #x
#define HISPA_CAD(x)  HISPA_CAD_(x)
#define HISPA_ARM_VERSION HISPA_CAD(HISPA_ARM_MAYOR) "." HISPA_CAD(HISPA_ARM_MENOR) "." HISPA_CAD(HISPA_ARM_PARCHE)
#define HISPA_ARM_ETAPA   "la red (etapa 4 adelantada)"

#endif
