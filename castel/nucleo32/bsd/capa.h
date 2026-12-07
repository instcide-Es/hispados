/* capa.h - (CAPA-BSD) la capa que deja usar en Hispa-Pentium controladores
 * de BSD sin tocarlos (bsd/LEEME.md): lo que ve de ella el servicio que la
 * aloja (hoy SONIDO.BIN: sonido/bsd.c) y lo que el servicio le tiene que dar.
 *
 *   el servicio                      la capa (bsd/)                 el módulo (.HBD)
 *   sonido/bsd.c  -- capa.h -->  nucleo.c  (autoconf, pci, bus_space,  <-- autri.c, ac97.c
 *                                           bus_dma, malloc, timeout)       (de OpenBSD,
 *                                audio.c   (lo que en BSD es audio(4))       tal cual)
 *                                modulo.c  (busca y carga los .HBD)
 *                                exporta.c (los nombres que ve un módulo)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_BSD_CAPA_H
#define HISPA_BSD_CAPA_H
#include <stdint.h>
#include <stddef.h>
#include <hispa/modulo.h>

/* ---- lo que pone el servicio que aloja la capa ---- */
uint32_t bsd_anf_pci_lee(uint32_t a, uint32_t r, int n);	/* a: bus << 16 | aparato << 11 | función << 8 */
void bsd_anf_pci_escribe(uint32_t a, uint32_t r, uint32_t v, int n);
void *bsd_anf_registros(uint32_t fisica, uint32_t octetos);	/* los registros, a la vista; 0 si no */
void *bsd_anf_dma(uint32_t paginas, uint32_t *fisica, int baja);	/* memoria física seguida; 0 si no */
void bsd_anf_espera_us(uint32_t us);				/* espera ocupada */
void bsd_anf_duerme_us(uint32_t us);				/* dejando el procesador */
uint64_t bsd_anf_reloj_us(void);
void *bsd_anf_memoria(uint32_t octetos);			/* del montón, a cero; no se devuelve */
void bsd_anf_apunta(const char *linea);				/* una línea, al registro del servicio */
#ifdef BSD_ANFITRION
/* (las pruebas en el anfitrión: el aparato es de mentira) */
uint32_t bsd_anf_es_lee(int memoria, unsigned long dir, int ancho);
void bsd_anf_es_escribe(int memoria, unsigned long dir, int ancho, uint32_t v);
#endif

/* ---- los módulos ---- */
struct bsd_candidato {
	struct hbd_ficha ficha;		/* (cd y ca, solo con el módulo cargado) */
	char ruta[80];			/* el .HBD */
	int cargado, fallo;
};
#define BSD_MAX_CANDIDATOS 16
/* apunta un controlador que se puede usar (modulo.c por cada .HBD que
 * encuentra; las pruebas, a mano); 0 si no cabe */
struct bsd_candidato *bsd_candidato_nuevo(void);
/* (modulo.c, o las pruebas) carga el módulo y pone ficha.cd y ficha.ca; 1 si va */
int bsd_modulo_carga(struct bsd_candidato *c);
/* (modulo.c) busca los .HBD de la carpeta de controladores; cuántos */
int bsd_modulos_busca(void);
/* (exporta.c) la dirección de un nombre de la capa; 0 si no está */
void *bsd_exportado(const char *nombre);

/* ---- la capa ---- */
void bsd_inicia(void);
/* recorre el PCI y, por cada aparato que sea de un controlador de esa clase
 * (HBD_SONIDO...), lo carga y le pasa match y attach; cuántos se han puesto.
 * Con «solo» (un fabricante y producto, id PCI), solo ese aparato */
int bsd_busca(uint32_t clase);
void bsd_tic(void);			/* las «interrupciones» (por sondeo) y los timeout */
const char *bsd_texto(void);		/* lo que han dicho los controladores (su «dmesg») */
uint32_t bsd_dma_fisica(const void *p);	/* la dirección física de memoria de bus_dmamem_alloc; 0xFFFFFFFF si no es */
int bsd_candados_tomados(void);
int bsd_printf(const char *f, ...);
int bsd_snprintf(char *d, size_t cabe, const char *f, ...);
void *bsd_malloc(size_t n, int tipo, int banderas);
void bsd_free(void *p, int tipo, size_t n);
size_t bsd_strlcpy(char *d, const char *o, size_t cabe);

/* lo último que se ha puesto (attach) */
struct bsd_puesto {
	char nombre[16];		/* «autri0» */
	const struct bsd_candidato *de;
	uint32_t pci, id, irq;
};
extern struct bsd_puesto bsd_ultimo;

/* ---- el sonido (audio.c): lo que en BSD hace audio(4) ---- */
int bsd_audio_hay(void);		/* ¿algún controlador ha dado un audio_hw_if? */
/* abre, pide 16 bits estéreo con signo a «*hz» (el controlador dice a cuánto
 * va de verdad), pide el anillo de DMA de «octetos» y deja el mezclador del
 * códec abierto (maestro al máximo, sin silencios); 1 si va */
int bsd_audio_prepara(uint32_t octetos, uint32_t *hz, void **anillo, uint32_t *fisica);
int bsd_audio_empieza(void);		/* la DMA en marcha, dando vueltas al anillo */
uint32_t bsd_audio_posicion(void);	/* por dónde va (octetos del anillo) */
void bsd_audio_sondea(void);		/* en cada vuelta del servicio */
void bsd_audio_calla(void);
uint32_t bsd_audio_bloque(void);	/* (para el estado) cada cuántos octetos avisa */
uint32_t bsd_audio_avisos(void);	/* (para el estado) los avisos de bloque vistos */
void bsd_audio_sin_aparato(int si);	/* (antes de preparar) no usar lo que diga la ficha: la posición, por el reloj (para probarlo) */
const char *bsd_audio_como(void);	/* cómo se sabe por dónde va: «leída del aparato», «por la cuenta de avisos», «por el reloj» */
void bsd_audio_cuenta(uint32_t *n_ajustes, uint32_t *n_tardios, uint32_t *octetos_por_segundo);
#endif
