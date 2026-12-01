/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/formato.h - Hispa-64, h64-discos: dar formato
 * (FAT32 o exFAT) a un volumen de un disco tomado (dk.h), en sectores de 512.
 * NTFS no (como en Hispa-Pentium: un mkntfs propio pide $UpCase, $Secure,
 * $AttrDef y $Extend hechos aquí, y sin chkdsk para juzgarlo no se arriesga). */
#ifndef FORMATO_H
#define FORMATO_H
#include <stdint.h>
#include "disco.h"

enum { FMT_NADA, FMT_FAT32, FMT_EXFAT };

const char *fmt_nombre(int fs);
uint64_t fmt_minimo(int fs);
int fmt_cabe(int fs, uint64_t sectores);
/* el volumen de los sectores [ini, ini + n) del disco tomado; 0 si va bien
 * (si no, en msj, por qué) */
int fmt_formatea(int fs, uint64_t ini, uint64_t n, const char *etiqueta, char *msj, int cabe);
/* la etiqueta como la quiere ese formato (FAT32: 11 letras de ASCII en
 * mayúsculas; exFAT: 11 letras) */
void fmt_etiqueta(int fs, const char *e, char *d, int cabe);

#endif
