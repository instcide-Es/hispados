/* =============================================================================
 *  abre_url.h - (ABRIR-URL, 22/12/2026) abrir una dirección web desde el
 *  cuadro de Abrir de cualquier programa (Pluma, Cuentas, Pintura, el Lector
 *  de PDF, la oficina 2, el Mirador...): se baja con el motor de las
 *  descargas (motor.h) a la carpeta de paso del usuario (TEMP\WEB.TMP), con
 *  una ventana de avance propia (la dibuja el núcleo: no depende de la
 *  biblioteca de cada programa) y Cancelar, y se da al programa como un
 *  archivo del disco. Nunca se ejecuta nada: un programa (.BIN, .EXE, .BAT,
 *  .COM...) solo se guarda en Descargas, con un aviso. Lo bajado pasa por
 *  Escudo (esperando) antes de abrirse.
 *  Todo en UTF-8.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * ============================================================================= */
#ifndef HISPA_ABRE_URL_H
#define HISPA_ABRE_URL_H

/* lo más que se baja para abrir, si no se dice (64 MB) */
#define AU_MAX_DEFECTO (64u << 20)

/* ¿es una dirección web (http:// o https://, sin espacios delante)? */
int au_es_url(const char *t);

/* baja la dirección y deja en «ruta» (UTF-8) el archivo, listo para abrir.
 * max: lo más que se deja bajar (0: AU_MAX_DEFECTO). Da 1 si se puede abrir;
 * 0 si no (cancelado, error, un programa o un virus: ya se ha dicho en su
 * ventana, en español) */
int au_baja(const char *url, char *ruta, int cabe, unsigned max);

#endif
