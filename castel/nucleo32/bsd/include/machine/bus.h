/* machine/bus.h - (CAPA-BSD) bus_space(9) y bus_dma(9) para Hispa-Pentium.
 *
 * bus_space: la etiqueta dice si son puertos o memoria y el «handle» es el
 * puerto base o la dirección donde el servicio ve los registros (la llamada
 * 197). Leer y escribir son funciones de la capa (bsd/nucleo.c), no código
 * en línea: así el mismo módulo vale en el equipo y en las pruebas del
 * anfitrión (donde el aparato es de mentira).
 *
 * bus_dma: la memoria de DMA es física y seguida (la llamada 196, hasta 64 K
 * de una vez); un mapa tiene un solo segmento. Cargar un mapa (bus_dmamap_load)
 * con memoria que no venga de bus_dmamem_alloc no se puede todavía (hará
 * falta para la red: bsd/LEEME.md).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_MACHINE_BUS_H_
#define _HISPA_BSD_MACHINE_BUS_H_
#include <sys/types.h>

typedef u_long bus_addr_t;
typedef u_long bus_size_t;
typedef int bus_space_tag_t;
typedef u_long bus_space_handle_t;
#define HISPA_BUS_PUERTOS 0
#define HISPA_BUS_MEMORIA 1
#define I386_BUS_SPACE_IO HISPA_BUS_PUERTOS
#define I386_BUS_SPACE_MEM HISPA_BUS_MEMORIA

#define BUS_SPACE_MAP_CACHEABLE 0x01
#define BUS_SPACE_MAP_LINEAR 0x02
#define BUS_SPACE_MAP_PREFETCHABLE 0x04
#define BUS_SPACE_BARRIER_READ 0x01
#define BUS_SPACE_BARRIER_WRITE 0x02

int bus_space_map(bus_space_tag_t, bus_addr_t, bus_size_t, int, bus_space_handle_t *);
void bus_space_unmap(bus_space_tag_t, bus_space_handle_t, bus_size_t);
int bus_space_subregion(bus_space_tag_t, bus_space_handle_t, bus_size_t, bus_size_t, bus_space_handle_t *);
void *bus_space_vaddr(bus_space_tag_t, bus_space_handle_t);
u_int8_t bus_space_read_1(bus_space_tag_t, bus_space_handle_t, bus_size_t);
u_int16_t bus_space_read_2(bus_space_tag_t, bus_space_handle_t, bus_size_t);
u_int32_t bus_space_read_4(bus_space_tag_t, bus_space_handle_t, bus_size_t);
void bus_space_write_1(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int8_t);
void bus_space_write_2(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int16_t);
void bus_space_write_4(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int32_t);
void bus_space_read_multi_1(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int8_t *, bus_size_t);
void bus_space_read_multi_2(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int16_t *, bus_size_t);
void bus_space_read_multi_4(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int32_t *, bus_size_t);
void bus_space_write_multi_1(bus_space_tag_t, bus_space_handle_t, bus_size_t, const u_int8_t *, bus_size_t);
void bus_space_write_multi_2(bus_space_tag_t, bus_space_handle_t, bus_size_t, const u_int16_t *, bus_size_t);
void bus_space_write_multi_4(bus_space_tag_t, bus_space_handle_t, bus_size_t, const u_int32_t *, bus_size_t);
void bus_space_read_region_1(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int8_t *, bus_size_t);
void bus_space_read_region_4(bus_space_tag_t, bus_space_handle_t, bus_size_t, u_int32_t *, bus_size_t);
void bus_space_write_region_1(bus_space_tag_t, bus_space_handle_t, bus_size_t, const u_int8_t *, bus_size_t);
void bus_space_write_region_4(bus_space_tag_t, bus_space_handle_t, bus_size_t, const u_int32_t *, bus_size_t);
#define bus_space_barrier(t, h, o, l, f) ((void)(t), (void)(h), (void)(o), (void)(l), (void)(f))

/* ---- bus_dma ---- */
#define BUS_DMA_WAITOK 0x0000
#define BUS_DMA_NOWAIT 0x0001
#define BUS_DMA_ALLOCNOW 0x0002
#define BUS_DMA_COHERENT 0x0004
#define BUS_DMA_NOCACHE 0x0800
#define BUS_DMA_ZERO 0x1000
#define BUS_DMA_READ 0x0200
#define BUS_DMA_WRITE 0x0400
#define BUS_DMA_STREAMING 0x0100
#define BUS_DMA_24BIT 0x0040
#define BUS_DMA_64BIT 0x2000
#define BUS_DMASYNC_PREREAD 0x01
#define BUS_DMASYNC_POSTREAD 0x02
#define BUS_DMASYNC_PREWRITE 0x04
#define BUS_DMASYNC_POSTWRITE 0x08

struct hispa_bus_dma_tag { int relleno; };
typedef struct hispa_bus_dma_tag *bus_dma_tag_t;
struct bus_dma_segment {
	bus_addr_t ds_addr;
	bus_size_t ds_len;
};
typedef struct bus_dma_segment bus_dma_segment_t;
struct bus_dmamap {
	bus_size_t _dm_size;
	int _dm_segcnt;
	bus_size_t dm_mapsize;
	int dm_nsegs;
	bus_dma_segment_t dm_segs[1];
};
typedef struct bus_dmamap *bus_dmamap_t;
struct mbuf;
struct uio;
struct proc;

int bus_dmamap_create(bus_dma_tag_t, bus_size_t, int, bus_size_t, bus_size_t, int, bus_dmamap_t *);
void bus_dmamap_destroy(bus_dma_tag_t, bus_dmamap_t);
int bus_dmamap_load(bus_dma_tag_t, bus_dmamap_t, void *, bus_size_t, struct proc *, int);
int bus_dmamap_load_raw(bus_dma_tag_t, bus_dmamap_t, bus_dma_segment_t *, int, bus_size_t, int);
void bus_dmamap_unload(bus_dma_tag_t, bus_dmamap_t);
void bus_dmamap_sync(bus_dma_tag_t, bus_dmamap_t, bus_addr_t, bus_size_t, int);
int bus_dmamem_alloc(bus_dma_tag_t, bus_size_t, bus_size_t, bus_size_t, bus_dma_segment_t *, int, int *, int);
void bus_dmamem_free(bus_dma_tag_t, bus_dma_segment_t *, int);
int bus_dmamem_map(bus_dma_tag_t, bus_dma_segment_t *, int, size_t, caddr_t *, int);
void bus_dmamem_unmap(bus_dma_tag_t, caddr_t, size_t);
#endif
