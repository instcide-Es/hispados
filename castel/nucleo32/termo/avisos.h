/* avisos.h - (TERMO) el bloque de AVISOS IMPORTANTES: arriba del todo en
 * INFORME.TXT y, en rojo, en la pantalla, para que un resultado grave (un
 * disco que se está muriendo, la memoria RAM que falla, el equipo que llega a
 * su límite de temperatura) NO se pase por alto. El caso del MSI GT80
 * (20/12/2026): el aviso del disco estaba bien escrito, pero quedó al final de
 * un informe larguísimo y nadie lo vio. Aquí se reúne el texto que ya escribe
 * cada prueba (no se reescribe nada) y se pone donde se ve.
 * Puro: sin llamadas al sistema, para poder probarlo en el anfitrión.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef AVISOS_H
#define AVISOS_H

#define AV_MAX 10	/* cuántos avisos caben en la lista */
/* (AV-5) el texto de cada aviso, entero: el veredicto del disco (disco.c lo
 * arma en un buffer de 700) tiene que caber SIN cortarse, porque lo que se
 * perdería es el final («…haga copia y cambie el disco»), que es lo que importa;
 * y la línea de una parada de seguridad (hasta ~345) también entra holgada */
#define AV_TXT 800	/* lo que mide el texto de cada uno */
#define AV_ATENCION 1	/* menos grave: vigílelo */
#define AV_MAL 2	/* grave: hay que hacer algo */

struct aviso {
	int nivel;		/* AV_MAL o AV_ATENCION */
	char txt[AV_TXT];	/* el texto, tal cual lo da la prueba */
};

/* mete un aviso en la lista (si cabe y tiene texto); devuelve el nuevo total */
int aviso_pon(struct aviso *av, int n, int nivel, const char *txt);

/* el bloque entero, con su cabecera «*** AVISOS IMPORTANTES ***» y una línea
 * por aviso (los MAL antes que los de ATENCIÓN); si no hay ninguno, una sola
 * línea diciéndolo. Cada línea acaba en «\r\n». Devuelve los octetos escritos. */
int avisos_bloque(char *d, int cabe, const struct aviso *av, int n);

/* el peor nivel de la lista (0 si no hay ninguno): para la banda de la pantalla */
int avisos_peor(const struct aviso *av, int n);

#endif
