/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/discofs.h - Hispa-64: leer los discos de datos
 * (docs/64/HISPA-64.md, sección 78): ISO 9660 (ECMA-119), sus nombres
 * largos de Joliet y UDF (ECMA-167 con OSTA UDF 1.02 a 2.01, con mapas de
 * partición de tipo 1: los de los DVD y los discos grabados de hoy). Escrito
 * por nosotros desde las normas; solo lee, y no se fía de lo que lee (un
 * disco hostil no lo tumba). No sabe de dónde salen los sectores: se le da
 * la función (el servicio GRABAD, o un archivo .iso). */
#ifndef HISPA64_DISCOFS_H
#define HISPA64_DISCOFS_H
#include <stdint.h>

/* n sectores de 2048 desde lba a d; 0 si va bien */
typedef int (*dfs_lee_fn)(void *yo, uint32_t lba, uint32_t n, void *d);

enum { DFS_NADA, DFS_ISO, DFS_JOLIET, DFS_UDF };

struct dfs_entrada {
    char nombre[256];               /* UTF-8 */
    uint64_t tamano;
    int carpeta;
    /* (por dentro) ISO: el primer sector; UDF: su entrada de archivo (ICB) */
    uint32_t lba;
};

typedef struct {
    dfs_lee_fn lee;
    void *yo;
    int tipo;
    char volumen[128];
    uint32_t raiz_lba, raiz_tam;    /* ISO/Joliet */
    uint32_t part_inicio, part_largo, raiz_icb;   /* UDF */
} dfs_volumen;

/* reconoce lo que hay (UDF primero, luego Joliet, luego ISO 9660). 0 si hay algo */
int dfs_abre(dfs_volumen *v, dfs_lee_fn lee, void *yo);
const char *dfs_tipo(const dfs_volumen *v);
/* lo de una carpeta («/» es la raíz): f por cada entrada (si da algo que no
 * es 0, se para). 0 bien; -1 no está o no es una carpeta */
int dfs_lista(dfs_volumen *v, const char *ruta, int (*f)(void *yo, const struct dfs_entrada *e), void *yo);
/* una ruta («/Carpeta/archivo.txt»): 0 si está */
int dfs_busca(dfs_volumen *v, const char *ruta, struct dfs_entrada *e);
/* n octetos de un archivo desde «desde»: los leídos, o -1 */
int64_t dfs_lee(dfs_volumen *v, const struct dfs_entrada *e, uint64_t desde, void *d, uint64_t n);
#endif
