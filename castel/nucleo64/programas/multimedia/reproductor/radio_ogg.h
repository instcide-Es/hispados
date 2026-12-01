/* radio_ogg.h - el Reproductor de Hispa-64: Ogg Vorbis de a poco (radio_ogg.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef RP_RADIO_OGG_H
#define RP_RADIO_OGG_H
/* NULL si aún no basta (*falta = 1) o no es Vorbis (*falta = 0) */
void *rpv_abre(const unsigned char *d, int n, int *usados, int *hz, int *canales, int *falta);
int rpv_trozo(void *v, const unsigned char *d, int n, int *usados, float *s, int cabe);
void rpv_cierra(void *v);
#endif
