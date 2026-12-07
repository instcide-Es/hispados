/* bsd.c - (CAPA-BSD) el sonido con un controlador traído de BSD: lo que une
 * SONIDO.BIN (su «struct tarjeta», como hda.c o ac97.c) con la capa BSD
 * (nucleo32/bsd/, bsd/LEEME.md). El controlador es un módulo (.HBD) que se
 * busca en \HISPA\DRIVERS (o, sin instalar, en la carpeta del sistema) y se
 * carga solo si hay un aparato suyo en el PCI: hoy AUTRI.HBD (ALi M5451,
 * Trident 4DWave, SiS 7018) y AUICH.HBD (AC'97 de Intel ICH), los dos de
 * OpenBSD y sin tocar (terceros/bsd/openbsd/).
 *
 * Cuándo se usa (servicio.c): «sonido=» en \HISPA\SONIDO.INI o en la línea
 * del cargador:
 *   (nada)           nuestros controladores y, si ninguno lleva la tarjeta,
 *                    los de BSD que haya instalados;
 *   sonido=bsd       primero los de BSD; si ninguno, los nuestros;
 *   sonido=solobsd   solo los de BSD (para comparar: si no va, no suena);
 *   sonido=bsdreloj  como solobsd, pero sin usar lo que la ficha del módulo
 *                    sepa del aparato: por dónde va la tarjeta lo lleva el
 *                    reloj (para probar eso en un equipo de verdad);
 *   sonido=nuestro   solo los nuestros.
 * El anillo de 64 K del servicio es el que pide el controlador (allocm): la
 * mezcla escribe directamente en su memoria de DMA.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"
#include "capa.h"

/* ---- lo que la capa pide al servicio ---- */
uint32_t bsd_anf_pci_lee(uint32_t a, uint32_t r, int n) { return pci_lee(a, r, n); }
void bsd_anf_pci_escribe(uint32_t a, uint32_t r, uint32_t v, int n) { pci_escribe(a, r, v, n); }
void *bsd_anf_registros(uint32_t fisica, uint32_t octetos) { return registros(fisica, octetos); }
void *bsd_anf_dma(uint32_t paginas, uint32_t *fisica, int baja) { return dma(paginas, fisica, baja); }
void bsd_anf_espera_us(uint32_t us) { espera_us(us); }
void bsd_anf_duerme_us(uint32_t us) { h_dormir_us(us); }
uint64_t bsd_anf_reloj_us(void) { return h_reloj_us(); }
void *bsd_anf_memoria(uint32_t octetos) { return h_memoria(octetos); }
/* lo que dicen la capa y los controladores de BSD: al registro del servicio
 * (el puerto serie) y al del arranque del núcleo (ARRANQUE.TXT: en un equipo
 * de verdad es lo que se puede mandar) */
static void al_arranque(const char *t)
{
	char l[204];
	int n = formatear(l, sizeof l, "sonido: bsd: %s\n", t);

	if (n > 200) {
		n = 200;
		l[199] = '\n';
	}
	sc(SC_SONIDO, G_APUNTA, (u32)l, (u32)n);
}

void bsd_anf_apunta(const char *linea)
{
	h_apunta("bsd: %s", linea);
	al_arranque(linea);
}

static void di(const char *f, ...)
{
	char l[180];
	__builtin_va_list va;

	__builtin_va_start(va, f);
	vformatear(l, sizeof l, f, va);
	__builtin_va_end(va);
	bsd_anf_apunta(l);
}

static int empezar(void)
{
	return bsd_audio_empieza();
}

static u32 posicion(void)
{
	return bsd_audio_posicion();
}

static void cada_vez(void)
{
	bsd_audio_sondea();
}

static u32 avisos_antes;
static int parado_dicho;

static void vigilar(void)
{
	static u32 vueltas, dichos;
	u32 a = bsd_audio_avisos(), aj, ta, ps;

	/* cada medio segundo tiene que haber llegado algún aviso de bloque (hay
	 * de 3 a 12 por segundo): si no, la DMA del controlador está parada */
	if (++vueltas > 2 && a == avisos_antes && !parado_dicho) {
		parado_dicho = 1;
		di("%s no avisa de ningún bloque: su DMA está parada (avisos: %u)", bsd_ultimo.nombre, a);
		formatear(estado.detalle, sizeof estado.detalle, "driver de BSD %s: la DMA no anda (sin avisos)", bsd_ultimo.de->ficha.nombre);
		estado_cambiado = 1;
	}
	avisos_antes = a;
	/* (para el registro, de vez en cuando: cómo va la cuenta de la posición) */
	if ((vueltas == 20 || vueltas == 120) && dichos < 2) {
		dichos++;
		bsd_audio_cuenta(&aj, &ta, &ps);
		di("%s: %u avisos de bloque en %u s; posición %s (%u ajustes, %u sondeos tardíos; la tarjeta va a %u Hz del reloj)", bsd_ultimo.nombre, a,
		   vueltas / 2, bsd_audio_como(), aj, ta, ps / 4);
		/* (tres miradas seguidas a la posición, con 2 ms entre una y otra: en
		 * un equipo de verdad, para ver que anda y a qué paso) */
		ps = bsd_audio_posicion();
		h_dormir_us(2000);
		aj = bsd_audio_posicion();
		h_dormir_us(2000);
		ta = bsd_audio_posicion();
		di("%s: la posición, tres veces con 2 ms entre ellas: %u, %u y %u (de %u; 2 ms son 384 octetos)", bsd_ultimo.nombre, ps, aj, ta, (u32)ANILLO);
	}
	if (bsd_candados_tomados())
		di("hay %u candados tomados fuera del controlador", (u32)bsd_candados_tomados());
}

static void callar(void)
{
	bsd_audio_calla();
}

/* el códec, como lo dice el AC'97 de BSD al ponerse: «ac97: codec id
 * 0x43525934 (Cirrus Logic CS4299 rev 4)» */
static void di_codec(void)
{
	const char *t = bsd_texto(), *p = 0;
	int i, k = 0;

	for (i = 0; t[i]; i++)
		if (!memcmp(t + i, "codec id ", 9)) {
			p = t + i + 9;
			break;
		}
	if (!p) {
		formatear(estado.codec, sizeof estado.codec, "(el controlador no lo dice)");
		return;
	}
	while (p[k] && p[k] != '\n' && p[k] != '\r' && k < (int)sizeof estado.codec - 1) {
		estado.codec[k] = p[k];
		k++;
	}
	estado.codec[k] = 0;
}

void bsd_por_reloj(void)
{
	bsd_audio_sin_aparato(1);
}

int bsd_buscar(struct tarjeta *t)
{
	static int buscado;
	void *donde = 0;
	u32 hz = 48000, fis = 0;
	int n;

	if (buscado)
		return 0;
	buscado = 1;
	bsd_inicia();
	n = bsd_modulos_busca();
	if (!n)
		return 0;
	di("%u controladores de BSD instalados; se mira si alguno es de un aparato de este equipo", (u32)n);
	if (!bsd_busca(HBD_SONIDO) || !bsd_audio_hay()) {
		di("ningún controlador de BSD se ha quedado con una tarjeta de sonido");
		return 0;
	}
	if (!bsd_audio_prepara(ANILLO, &hz, &donde, &fis)) {
		di("%s está, pero no se deja preparar para sonar", bsd_ultimo.nombre);
		bsd_audio_calla();
		return 0;
	}
	anillo = donde;
	anillo_fis = fis;
	hz_salida = hz;
	estado.tarjeta = TARJETA_AC97;
	estado.pci = bsd_ultimo.pci;
	estado.puertos = 0;
	estado.irq = bsd_ultimo.irq;
	estado.salida = SALIDA_ALTAVOZ;
	formatear(estado.nombre, sizeof estado.nombre, "Driver de BSD «%s» (%x:%x)", bsd_ultimo.de->ficha.nombre, bsd_ultimo.id & 0xFFFF,
		  bsd_ultimo.id >> 16);
	di_codec();
	formatear(estado.detalle, sizeof estado.detalle, "driver de BSD %s (capa BSD); %u Hz; posición %s", bsd_ultimo.de->ficha.nombre, hz, bsd_audio_como());
	di("%s en marcha con %s (%s; licencia %s)", bsd_ultimo.nombre, bsd_ultimo.de->ruta, bsd_ultimo.de->ficha.origen, bsd_ultimo.de->ficha.licencia);
	di("%s: anillo en %x, bloque de %u octetos; la posición, %s", bsd_ultimo.nombre, fis, bsd_audio_bloque(), bsd_audio_como());
	t->empezar = empezar;
	t->posicion = posicion;
	t->cada_vez = cada_vez;
	t->vigilar = vigilar;
	t->callar = callar;
	t->siempre = 1;			/* (los avisos de bloque se sondean: bsd/audio.c) */
	return 1;
}
