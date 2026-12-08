/* nucleo.c - (CAPA-BSD) lo que un controlador de BSD espera de su núcleo,
 * hecho para un servicio del anillo 3 de Hispa-Pentium (bsd/LEEME.md):
 *   - escribir (printf: a su «dmesg», que va al registro del servicio),
 *     los textos, malloc(9) y free(9), delay(9), tsleep, los candados;
 *   - timeout(9), lanzados por bsd_tic() desde el bucle del servicio;
 *   - autoconf(9): por cada aparato del PCI que sea de un controlador
 *     instalado, match y attach con su «softc»;
 *   - pci(9): la configuración, los registros base y la interrupción (que
 *     no se engancha: se sondea, también desde bsd_tic);
 *   - bus_space(9) y bus_dma(9).
 * Todo es de un solo hilo: las «interrupciones» del aparato las llama
 * bsd_tic() entre vuelta y vuelta del servicio, nunca en medio de otra
 * cosa; por eso los candados y spl no hacen falta (solo se cuentan).
 *
 * El diseño sigue el de la capa de FreeBSD/OpenBSD de Haiku (cabeceras que
 * imitan las del núcleo de origen y una biblioteca que las sirve); escrito
 * desde cero para Hispa, sin código de nadie.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/malloc.h>
#include <sys/device.h>
#include <sys/mutex.h>
#include <sys/timeout.h>
#include <sys/time.h>
#include <machine/bus.h>
#include <machine/intr.h>
#include <dev/pci/pcivar.h>
#include "capa.h"

/* ---- los puertos y la memoria de los registros ---- */
#ifdef BSD_ANFITRION
#define es_lee(m, d, n) bsd_anf_es_lee((m), (d), (n))
#define es_escribe(m, d, n, v) bsd_anf_es_escribe((m), (d), (n), (v))
#else
static inline uint32_t es_lee(int memoria, unsigned long d, int n)
{
	if (memoria) {
		if (n == 1)
			return *(volatile uint8_t *)d;
		if (n == 2)
			return *(volatile uint16_t *)d;
		return *(volatile uint32_t *)d;
	}
	if (n == 1) {
		uint8_t v;
		__asm__ __volatile__("inb %1, %0" : "=a"(v) : "Nd"((uint16_t)d));
		return v;
	}
	if (n == 2) {
		uint16_t v;
		__asm__ __volatile__("inw %1, %0" : "=a"(v) : "Nd"((uint16_t)d));
		return v;
	}
	{
		uint32_t v;
		__asm__ __volatile__("inl %1, %0" : "=a"(v) : "Nd"((uint16_t)d));
		return v;
	}
}

static inline void es_escribe(int memoria, unsigned long d, int n, uint32_t v)
{
	if (memoria) {
		if (n == 1)
			*(volatile uint8_t *)d = v;
		else if (n == 2)
			*(volatile uint16_t *)d = v;
		else
			*(volatile uint32_t *)d = v;
		return;
	}
	if (n == 1)
		__asm__ __volatile__("outb %0, %1" : : "a"((uint8_t)v), "Nd"((uint16_t)d));
	else if (n == 2)
		__asm__ __volatile__("outw %0, %1" : : "a"((uint16_t)v), "Nd"((uint16_t)d));
	else
		__asm__ __volatile__("outl %0, %1" : : "a"(v), "Nd"((uint16_t)d));
}
#endif

/* ---- escribir: el «dmesg» de los controladores ---- */
#define CABE_TEXTO 3000
static char texto[CABE_TEXTO];
static int texto_n;
static char linea[200];
static int linea_n;

const char *bsd_texto(void) { return texto; }

static void echa(char c)
{
	if (c == '\n' || linea_n >= (int)sizeof linea - 1) {
		linea[linea_n] = 0;
		if (linea_n)
			bsd_anf_apunta(linea);
		linea_n = 0;
		if (c == '\n')
			return;
	}
	linea[linea_n++] = c;
}

static void al_texto(char c)
{
	if (texto_n < CABE_TEXTO - 1) {
		texto[texto_n++] = c;
		texto[texto_n] = 0;
	}
	echa(c);
}

struct salida {
	char *d;
	size_t cabe, n;
};

static void pon(struct salida *s, char c)
{
	if (!s)
		al_texto(c);
	else {
		if (s->n + 1 < s->cabe)
			s->d[s->n] = c;
		s->n++;
	}
}

static void numero(struct salida *s, uint64_t v, int base, int mayus, int ancho, int ceros, int izq, int signo)
{
	char t[24];
	int n = 0, i;

	do {
		t[n++] = (mayus ? "0123456789ABCDEF" : "0123456789abcdef")[v % (unsigned)base];
		v /= (unsigned)base;
	} while (v);
	if (signo)
		ancho--;
	if (signo && ceros)
		pon(s, '-');
	if (!izq)
		for (i = n; i < ancho; i++)
			pon(s, ceros ? '0' : ' ');
	if (signo && !ceros)
		pon(s, '-');
	for (i = n; i > 0; i--)
		pon(s, t[i - 1]);
	if (izq)
		for (i = n; i < ancho; i++)
			pon(s, ' ');
}

/* lo de printf(9), con %b (un número y los nombres de sus bits) */
static void formato(struct salida *s, const char *f, va_list va)
{
	for (; *f; f++) {
		int ancho = 0, ceros = 0, izq = 0, largo = 0, precision = -1, i;

		if (*f != '%') {
			pon(s, *f);
			continue;
		}
		f++;
		for (;; f++) {
			if (*f == '0')
				ceros = 1;
			else if (*f == '-')
				izq = 1;
			else if (*f != '#' && *f != ' ' && *f != '+')
				break;
		}
		if (*f == '*') {
			ancho = va_arg(va, int);
			f++;
		} else
			while (*f >= '0' && *f <= '9')
				ancho = ancho * 10 + (*f++ - '0');
		if (*f == '.') {
			f++;
			precision = 0;
			if (*f == '*') {
				precision = va_arg(va, int);
				f++;
			} else
				while (*f >= '0' && *f <= '9')
					precision = precision * 10 + (*f++ - '0');
		}
		for (;; f++) {
			if (*f == 'l')
				largo++;
			else if (*f == 'q' || *f == 'j')
				largo = 2;
			else if (*f == 'z' || *f == 't')
				largo = sizeof(size_t) == 8 ? 2 : 1;
			else if (*f != 'h')
				break;
		}
		switch (*f) {
		case 'd':
		case 'i': {
			int64_t v = largo >= 2 ? va_arg(va, int64_t) : largo == 1 ? (int64_t)va_arg(va, long) : (int64_t)va_arg(va, int);

			numero(s, v < 0 ? (uint64_t)-v : (uint64_t)v, 10, 0, ancho, ceros, izq, v < 0);
			break;
		}
		case 'u':
		case 'x':
		case 'X':
		case 'o': {
			uint64_t v = largo >= 2 ? va_arg(va, uint64_t) : largo == 1 ? (uint64_t)va_arg(va, unsigned long) : (uint64_t)va_arg(va, unsigned);

			numero(s, v, *f == 'u' ? 10 : *f == 'o' ? 8 : 16, *f == 'X', ancho, ceros, izq, 0);
			break;
		}
		case 'p':
			pon(s, '0');
			pon(s, 'x');
			numero(s, (uintptr_t)va_arg(va, void *), 16, 0, 0, 0, 0, 0);
			break;
		case 'c':
			pon(s, (char)va_arg(va, int));
			break;
		case 's': {
			const char *t = va_arg(va, const char *);
			int n = 0;

			if (!t)
				t = "(null)";
			while (t[n] && (precision < 0 || n < precision))
				n++;
			if (!izq)
				for (i = n; i < ancho; i++)
					pon(s, ' ');
			for (i = 0; i < n; i++)
				pon(s, t[i]);
			if (izq)
				for (i = n; i < ancho; i++)
					pon(s, ' ');
			break;
		}
		case 'b': {
			/* el número y, detrás, «<NOMBRE,NOMBRE>» de sus bits: la
			 * cadena empieza por la base y cada nombre, por el número de
			 * su bit (1 el de abajo) */
			unsigned v = va_arg(va, unsigned);
			const char *t = va_arg(va, const char *);
			int alguno = 0, base = t && *t ? *t++ : 16;

			numero(s, v, base == 8 ? 8 : base == 10 ? 10 : 16, 0, 0, 0, 0, 0);
			while (t && *t) {
				int bit = *t++;

				if (bit >= 1 && bit <= 32 && (v & (1u << (bit - 1)))) {
					pon(s, alguno ? ',' : '<');
					alguno = 1;
					while (*t > 32)
						pon(s, *t++);
				} else
					while (*t > 32)
						t++;
			}
			if (alguno)
				pon(s, '>');
			break;
		}
		case '%':
			pon(s, '%');
			break;
		case 0:
			f--;
			break;
		default:
			pon(s, '%');
			pon(s, *f);
		}
	}
}

int bsd_printf(const char *f, ...)
{
	va_list va;

	va_start(va, f);
	formato(0, f, va);
	va_end(va);
	return 0;
}

int bsd_vsnprintf(char *d, size_t cabe, const char *f, va_list va)
{
	struct salida s = {d, cabe, 0};

	formato(&s, f, va);
	if (cabe)
		d[s.n < cabe ? s.n : cabe - 1] = 0;
	return (int)s.n;
}

int bsd_snprintf(char *d, size_t cabe, const char *f, ...)
{
	va_list va;
	int r;

	va_start(va, f);
	r = bsd_vsnprintf(d, cabe, f, va);
	va_end(va);
	return r;
}

void bsd_log(int nivel, const char *f, ...)
{
	va_list va;

	(void)nivel;
	va_start(va, f);
	formato(0, f, va);
	va_end(va);
}

/* un controlador que se da por perdido: se dice y el servicio no sigue con
 * él (no hay a dónde volver: la tarea se queda dormida; el núcleo de Hispa
 * sigue y el resto del sistema también) */
void bsd_panic(const char *f, ...)
{
	va_list va;

	bsd_printf("\npanic (un controlador de BSD): ");
	va_start(va, f);
	formato(0, f, va);
	va_end(va);
	bsd_printf("\n");
	for (;;)
		bsd_anf_duerme_us(1000000);
}

/* ---- los textos ---- */
size_t bsd_strlcpy(char *d, const char *o, size_t cabe)
{
	size_t n = 0;

	while (o[n]) {
		if (n + 1 < cabe)
			d[n] = o[n];
		n++;
	}
	if (cabe)
		d[n < cabe ? n : cabe - 1] = 0;
	return n;
}

size_t bsd_strlcat(char *d, const char *o, size_t cabe)
{
	size_t n = 0;

	while (n < cabe && d[n])
		n++;
	if (n == cabe)
		return cabe + strlen(o);
	return n + bsd_strlcpy(d + n, o, cabe - n);
}

int bsd_strncmp(const char *a, const char *b, size_t n)
{
	for (; n; n--, a++, b++) {
		if (*a != *b)
			return (unsigned char)*a - (unsigned char)*b;
		if (!*a)
			break;
	}
	return 0;
}

/* ---- malloc(9) y free(9) ----
 * Trozos de tamaños fijos (potencias de dos, de 32 octetos a 128 K) sacados
 * del montón del servicio; lo que se libera queda en la lista de su tamaño
 * para el siguiente (al montón del sistema no se devuelve nada). */
#define CLASES 13			/* 32 << 12 = 128 K */
struct trozo {
	uint32_t clase, magia;
	struct trozo *sig;
	uint32_t relleno;
};
#define MAGIA_USADO 0x42534455u
#define MAGIA_LIBRE 0x4253444Cu
static struct trozo *libres[CLASES];
static uint32_t pedidos, liberados;

void *bsd_malloc(size_t n, int tipo, int banderas)
{
	uint32_t c = 0, t = 32;
	struct trozo *z;

	(void)tipo;
	if (n > (32u << (CLASES - 1)))
		c = CLASES;		/* (más de lo que cabe: sin sumar, que da la vuelta) */
	while (c < CLASES && t < n + sizeof(struct trozo)) {
		t <<= 1;
		c++;
	}
	if (c >= CLASES) {
		if (!(banderas & (M_NOWAIT | M_CANFAIL)))
			bsd_printf("capa: malloc de %u octetos: no cabe\n", (unsigned)n);
		return NULL;
	}
	z = libres[c];
	if (z) {
		libres[c] = z->sig;
		if (z->magia != MAGIA_LIBRE)
			bsd_panic("malloc: la lista de libres esta rota");
	} else {
		z = bsd_anf_memoria(t);
		if (!z)
			return NULL;
	}
	z->clase = c;
	z->magia = MAGIA_USADO;
	pedidos++;
	if (banderas & M_ZERO)
		memset(z + 1, 0, n);
	return z + 1;
}

void *bsd_mallocarray(size_t n, size_t cada, int tipo, int banderas)
{
	if (cada && n > (32u << (CLASES - 1)) / cada)
		return NULL;
	return bsd_malloc(n * cada, tipo, banderas);
}

void bsd_free(void *p, int tipo, size_t n)
{
	struct trozo *z;

	(void)tipo;
	(void)n;
	if (!p)
		return;
	z = (struct trozo *)p - 1;
	if (z->magia != MAGIA_USADO || z->clase >= CLASES)
		bsd_panic("free de algo que no es de malloc (o dos veces)");
	z->magia = MAGIA_LIBRE;
	z->sig = libres[z->clase];
	libres[z->clase] = z;
	liberados++;
}

/* ---- el tiempo ---- */
int bsd_hz = 100;
volatile int bsd_ticks;
int bsd_cold;

void bsd_delay(int us)
{
	if (us > 0)
		bsd_anf_espera_us((uint32_t)us);
}

int bsd_tsleep_nsec(const void *canal, int prioridad, const char *nombre, uint64_t ns)
{
	(void)canal;
	(void)prioridad;
	(void)nombre;
	/* (no hay quien despierte: se duerme el rato entero; sin plazo, un tic) */
	if (ns == INFSLP)
		ns = 10000000;
	bsd_anf_duerme_us((uint32_t)(ns / 1000 > 2000000 ? 2000000 : ns / 1000));
	return EWOULDBLOCK;
}

int bsd_tsleep(const void *canal, int prioridad, const char *nombre, int tics)
{
	return bsd_tsleep_nsec(canal, prioridad, nombre, tics > 0 ? (uint64_t)tics * 10000000ULL : INFSLP);
}

void bsd_wakeup(const void *canal)
{
	(void)canal;
}

void bsd_microuptime(struct timeval *tv)
{
	uint64_t us = bsd_anf_reloj_us();

	tv->tv_sec = (time_t)(us / 1000000);
	tv->tv_usec = (long)(us % 1000000);
}

void bsd_getmicrouptime(struct timeval *tv) { bsd_microuptime(tv); }

/* ---- los candados ---- */
static int tomados;

void bsd_mtx_enter(struct mutex *m)
{
	m->mtx_tomado++;
	tomados++;
}

int bsd_mtx_enter_try(struct mutex *m)
{
	bsd_mtx_enter(m);
	return 1;
}

void bsd_mtx_leave(struct mutex *m)
{
	if (m->mtx_tomado <= 0)
		bsd_panic("mtx_leave de un candado sin tomar");
	m->mtx_tomado--;
	tomados--;
}

int bsd_candados_tomados(void) { return tomados; }

/* ---- timeout(9) ---- */
static struct timeout *en_cola;

void bsd_timeout_set(struct timeout *to, void (*f)(void *), void *arg)
{
	to->to_sig = NULL;
	to->to_func = f;
	to->to_arg = arg;
	to->to_cuando = 0;
	to->to_flags = TIMEOUT_INITIALIZED;
}

int bsd_timeout_del(struct timeout *to)
{
	struct timeout **p;

	for (p = &en_cola; *p; p = &(*p)->to_sig)
		if (*p == to) {
			*p = to->to_sig;
			to->to_sig = NULL;
			to->to_flags &= ~TIMEOUT_ONQUEUE;
			return 1;
		}
	return 0;
}

int bsd_timeout_add_usec(struct timeout *to, uint64_t us)
{
	int estaba = bsd_timeout_del(to);

	to->to_cuando = bsd_anf_reloj_us() + us;
	to->to_sig = en_cola;
	en_cola = to;
	to->to_flags |= TIMEOUT_ONQUEUE;
	return !estaba;
}

int bsd_timeout_add(struct timeout *to, int tics) { return bsd_timeout_add_usec(to, (uint64_t)(tics > 0 ? tics : 1) * 10000); }
int bsd_timeout_add_sec(struct timeout *to, int s) { return bsd_timeout_add_usec(to, (uint64_t)s * 1000000); }
int bsd_timeout_add_msec(struct timeout *to, uint64_t ms) { return bsd_timeout_add_usec(to, ms * 1000); }
int bsd_timeout_add_nsec(struct timeout *to, uint64_t ns) { return bsd_timeout_add_usec(to, ns / 1000); }

/* ---- las interrupciones, por sondeo ---- */
#define MAX_IRQ 8
static struct {
	int (*f)(void *);
	void *arg;
	uint32_t tag;
	int usado, intx;		/* intx: la línea INTx no se ha dejado apagar */
} irqs[MAX_IRQ];
static int en_tic;

void bsd_tic(void)
{
	uint64_t ahora = bsd_anf_reloj_us();
	struct timeout *to, **p;
	int i, vueltas = 0;

	if (en_tic)
		return;
	en_tic = 1;
	bsd_ticks = (int)(ahora / 10000);
	for (i = 0; i < MAX_IRQ; i++)
		if (irqs[i].usado)
			irqs[i].f(irqs[i].arg);
	/* los timeout vencidos, de uno en uno (el que se lanza puede tocar la cola) */
	while (vueltas++ < 64) {
		for (p = &en_cola; (to = *p) != NULL; p = &to->to_sig)
			if (to->to_cuando <= ahora)
				break;
		if (!to)
			break;
		*p = to->to_sig;
		to->to_sig = NULL;
		to->to_flags &= ~TIMEOUT_ONQUEUE;
		to->to_func(to->to_arg);
	}
	en_tic = 0;
}

/* ---- autoconf(9) ---- */
static struct device raiz = {.dv_xname = "pci0"};
static struct device *todos;
static struct cfdata datos_cf[BSD_MAX_CANDIDATOS];
static struct bsd_candidato candidatos[BSD_MAX_CANDIDATOS];
static int n_candidatos;
struct bsd_puesto bsd_ultimo;
static struct hispa_pci_chipset chipset;
static struct hispa_bus_dma_tag etiqueta_dma;

struct bsd_candidato *bsd_candidato_nuevo(void)
{
	if (n_candidatos >= BSD_MAX_CANDIDATOS)
		return NULL;
	memset(&candidatos[n_candidatos], 0, sizeof candidatos[0]);
	return &candidatos[n_candidatos++];
}

struct device *bsd_config_found_sm(struct device *padre, void *aux, cfprint_t imprime, cfmatch_t mira)
{
	/* (los hijos de un controlador —audio(4), midi(4)— no son dispositivos
	 * aquí: lo suyo lo hace la parte de la capa de su clase, audio.c) */
	(void)padre;
	(void)aux;
	(void)imprime;
	(void)mira;
	return NULL;
}

int bsd_config_activate_children(struct device *d, int que)
{
	(void)d;
	(void)que;
	return 0;
}

int bsd_config_detach(struct device *d, int banderas)
{
	(void)d;
	(void)banderas;
	return 0;
}

void bsd_config_defer(struct device *d, void (*f)(struct device *))
{
	f(d);
}

static int es_de(const struct bsd_candidato *c, uint32_t id)
{
	uint32_t i;

	for (i = 0; i < c->ficha.n_ids && i < HBD_MAX_IDS; i++)
		if (c->ficha.ids[i].fabricante == (id & 0xFFFF) &&
		    (c->ficha.ids[i].producto == (id >> 16) || c->ficha.ids[i].producto == HBD_CUALQUIERA))
			return 1;
	return 0;
}

static int pon_aparato(struct bsd_candidato *c, int k, uint32_t a, uint32_t id)
{
	struct pci_attach_args pa;
	struct cfdata *cf = &datos_cf[k];
	struct device *d;
	uint32_t linea;
	int antes = texto_n;

	if (c->fallo)
		return 0;
	if (!c->cargado) {
		if (!bsd_modulo_carga(c) || !c->ficha.ca || !c->ficha.cd) {
			c->fallo = 1;
			bsd_printf("capa: el controlador %s (%s) no se ha podido cargar\n", c->ficha.nombre, c->ruta);
			return 0;
		}
		c->cargado = 1;
		bsd_printf("capa: cargado el controlador %s (%s; %s)\n", c->ficha.nombre, c->ficha.origen, c->ficha.licencia);
	}
	memset(&pa, 0, sizeof pa);
	pa.pa_iot = HISPA_BUS_PUERTOS;
	pa.pa_memt = HISPA_BUS_MEMORIA;
	pa.pa_dmat = &etiqueta_dma;
	pa.pa_pc = &chipset;
	pa.pa_bus = (a >> 16) & 0xFF;
	pa.pa_device = (a >> 11) & 31;
	pa.pa_function = (a >> 8) & 7;
	pa.pa_tag = a;
	pa.pa_intrtag = a;
	pa.pa_id = id;
	pa.pa_class = bsd_anf_pci_lee(a, 0x08, 4);
	linea = bsd_anf_pci_lee(a, 0x3C, 4);
	pa.pa_intrline = linea & 0xFF;
	pa.pa_intrpin = pa.pa_rawintrpin = (linea >> 8) & 0xFF;
	pa.pa_flags = PCI_FLAGS_IO_ENABLED | PCI_FLAGS_MEM_ENABLED;
	cf->cf_attach = c->ficha.ca;
	cf->cf_driver = c->ficha.cd;
	cf->cf_fstate = 1;
	if (c->ficha.ca->ca_devsize < sizeof(struct device) || c->ficha.ca->ca_devsize > 0x10000) {
		bsd_printf("capa: %s: el tamaño de su softc (%u) no puede ser\n", c->ficha.nombre, (unsigned)c->ficha.ca->ca_devsize);
		return 0;
	}
	if (c->ficha.ca->ca_match(&raiz, cf, &pa) <= 0)
		return 0;
	d = bsd_malloc(c->ficha.ca->ca_devsize, M_DEVBUF, M_ZERO | M_NOWAIT);
	if (!d)
		return 0;
	d->dv_class = c->ficha.cd->cd_class;
	d->dv_cfdata = cf;
	d->dv_unit = c->ficha.cd->cd_ndevs++;
	cf->cf_unit = d->dv_unit;
	bsd_snprintf(d->dv_xname, sizeof d->dv_xname, "%s%d", c->ficha.cd->cd_name ? c->ficha.cd->cd_name : c->ficha.nombre, d->dv_unit);
	d->dv_parent = &raiz;
	d->dv_flags = DVF_ACTIVE;
	d->dv_sig = todos;
	todos = d;
	/* el aparato, despierto: puertos, memoria y «bus master» */
	bsd_anf_pci_escribe(a, 0x04, bsd_anf_pci_lee(a, 0x04, 2) | 7, 2);
	bsd_strlcpy(bsd_ultimo.nombre, d->dv_xname, sizeof bsd_ultimo.nombre);
	bsd_ultimo.de = c;
	bsd_ultimo.pci = a;
	bsd_ultimo.id = id;
	bsd_ultimo.irq = pa.pa_intrline;
	/* como «dmesg»: «autri0 at pci0 dev 6 function 0» y lo que diga attach */
	bsd_printf("%s at pci0 dev %u function %u (%04x:%04x)", d->dv_xname, pa.pa_device, pa.pa_function, id & 0xFFFF, id >> 16);
	c->ficha.ca->ca_attach(&raiz, d, &pa);
	if (texto_n > antes && texto[texto_n - 1] != '\n')
		bsd_printf("\n");
	if (tomados)
		bsd_printf("capa: %s ha dejado %d candados tomados en attach\n", d->dv_xname, tomados);
	return 1;
}

int bsd_busca(uint32_t clase)
{
	uint32_t bus, ap, fn, a, id;
	int k, n = 0;

	for (bus = 0; bus < 8; bus++)
		for (ap = 0; ap < 32; ap++)
			for (fn = 0; fn < 8; fn++) {
				a = bus << 16 | ap << 11 | fn << 8;
				id = bsd_anf_pci_lee(a, 0, 4);
				if ((id & 0xFFFF) == 0xFFFF || (id & 0xFFFF) == 0) {
					if (fn == 0)
						break;
					continue;
				}
				for (k = 0; k < n_candidatos; k++)
					if (candidatos[k].ficha.clase == clase && es_de(&candidatos[k], id) &&
					    pon_aparato(&candidatos[k], k, a, id)) {
						n++;
						break;
					}
				if (fn == 0 && !(bsd_anf_pci_lee(a, 0x0C, 4) & 0x800000))
					break;
			}
	return n;
}

void bsd_inicia(void)
{
	texto_n = 0;
	texto[0] = 0;
}

/* ---- pci(9) ---- */
pcireg_t bsd_pci_conf_read(pci_chipset_tag_t pc, pcitag_t tag, int reg)
{
	(void)pc;
	return bsd_anf_pci_lee(tag, (uint32_t)reg & 0xFC, 4);
}

void bsd_pci_conf_write(pci_chipset_tag_t pc, pcitag_t tag, int reg, pcireg_t v)
{
	(void)pc;
	bsd_anf_pci_escribe(tag, (uint32_t)reg & 0xFC, v, 4);
}

pcitag_t bsd_pci_make_tag(pci_chipset_tag_t pc, int bus, int ap, int fn)
{
	(void)pc;
	return (pcitag_t)bus << 16 | (pcitag_t)ap << 11 | (pcitag_t)fn << 8;
}

void bsd_pci_decompose_tag(pci_chipset_tag_t pc, pcitag_t tag, int *bus, int *ap, int *fn)
{
	(void)pc;
	if (bus)
		*bus = (tag >> 16) & 0xFF;
	if (ap)
		*ap = (tag >> 11) & 31;
	if (fn)
		*fn = (tag >> 8) & 7;
}

/* un registro base: qué es, dónde está y cuánto ocupa (midiéndolo: todo a
 * unos y volver a leer, con el aparato sin atender mientras) */
int bsd_pci_mapreg_info(pci_chipset_tag_t pc, pcitag_t tag, int reg, pcireg_t tipo, bus_addr_t *base, bus_size_t *largo, int *banderas)
{
	uint32_t v, m, orden;

	(void)pc;
	if (reg < 0x10 || reg > 0x24 || (reg & 3))
		return EINVAL;
	v = bsd_anf_pci_lee(tag, reg, 4);
	if (v == 0xFFFFFFFF)
		return ENXIO;
	if ((v & 1) != (tipo & 1))
		return EINVAL;
	if (!(v & 1) && (v & 6) != (tipo & 6))
		return EINVAL;		/* (memoria de otra clase que la pedida: de 32 o de 64 bits) */
	if (!(v & 1) && (v & 6) == 4 && bsd_anf_pci_lee(tag, reg + 4, 4) != 0)
		return EINVAL;		/* (de 64 bits y por encima de los 4 GB) */
	if (!(v & ~(v & 1 ? 3u : 15u)))
		return ENXIO;		/* (sin dirección: no está puesto) */
	orden = bsd_anf_pci_lee(tag, 0x04, 2);
	bsd_anf_pci_escribe(tag, 0x04, orden & ~3u, 2);
	bsd_anf_pci_escribe(tag, reg, 0xFFFFFFFF, 4);
	m = bsd_anf_pci_lee(tag, reg, 4);
	bsd_anf_pci_escribe(tag, reg, v, 4);
	bsd_anf_pci_escribe(tag, 0x04, orden, 2);
	if (v & 1) {
		m &= ~3u;
		if (base)
			*base = v & ~3u;
		if (largo)
			*largo = m ? ((~m + 1) & 0xFFFF) : 0;
	} else {
		m &= ~15u;
		if (base)
			*base = v & ~15u;
		if (largo)
			*largo = m ? ~m + 1 : 0;
	}
	if (banderas)
		*banderas = 0;
	return 0;
}

pcireg_t bsd_pci_mapreg_type(pci_chipset_tag_t pc, pcitag_t tag, int reg)
{
	uint32_t v = bsd_anf_pci_lee(tag, reg, 4);

	(void)pc;
	return v & 1 ? 1 : (v & 6);
}

int bsd_pci_mapreg_probe(pci_chipset_tag_t pc, pcitag_t tag, int reg, pcireg_t *tipo)
{
	uint32_t v = bsd_anf_pci_lee(tag, reg, 4);

	(void)pc;
	if (v == 0xFFFFFFFF || !(v & ~(v & 1 ? 3u : 15u)))
		return 0;
	if (tipo)
		*tipo = v & 1 ? 1 : (v & 6);
	return 1;
}

int bsd_bus_space_map(bus_space_tag_t t, bus_addr_t dir, bus_size_t n, int banderas, bus_space_handle_t *h)
{
	(void)banderas;
	if (t == HISPA_BUS_PUERTOS) {
		*h = dir;
		return 0;
	}
	*h = (bus_space_handle_t)(uintptr_t)bsd_anf_registros((uint32_t)dir, (uint32_t)n);
	return *h ? 0 : ENOMEM;
}

int bsd_pci_mapreg_map(struct pci_attach_args *pa, int reg, pcireg_t tipo, int banderas, bus_space_tag_t *tp, bus_space_handle_t *hp,
		       bus_addr_t *basep, bus_size_t *largop, bus_size_t tope)
{
	bus_addr_t base = 0;
	bus_size_t largo = 0;
	bus_space_handle_t h;
	bus_space_tag_t t = tipo & 1 ? HISPA_BUS_PUERTOS : HISPA_BUS_MEMORIA;
	int e = bsd_pci_mapreg_info(pa->pa_pc, pa->pa_tag, reg, tipo, &base, &largo, NULL);

	if (e)
		return e;
	if (!largo || largo > 0x1000000)
		return ENXIO;
	if (tope && largo > tope)
		largo = tope;
	e = bsd_bus_space_map(t, base, largo, banderas, &h);
	if (e)
		return e;
	if (tp)
		*tp = t;
	if (hp)
		*hp = h;
	if (basep)
		*basep = base;
	if (largop)
		*largop = largo;
	return 0;
}

int bsd_pci_get_capability(pci_chipset_tag_t pc, pcitag_t tag, int cual, int *donde, pcireg_t *valor)
{
	uint32_t p;
	int n = 0;

	(void)pc;
	if (!(bsd_anf_pci_lee(tag, 0x06, 2) & 0x10))
		return 0;
	p = bsd_anf_pci_lee(tag, 0x34, 1) & 0xFC;
	while (p >= 0x40 && n++ < 48) {
		uint32_t v = bsd_anf_pci_lee(tag, p, 4);

		if ((int)(v & 0xFF) == cual) {
			if (donde)
				*donde = (int)p;
			if (valor)
				*valor = v;
			return 1;
		}
		p = (v >> 8) & 0xFC;
	}
	return 0;
}

int bsd_pci_matchbyid(struct pci_attach_args *pa, const struct pci_matchid *ids, int n)
{
	int i;

	for (i = 0; i < n; i++)
		if (PCI_VENDOR(pa->pa_id) == ids[i].pm_vid && PCI_PRODUCT(pa->pa_id) == ids[i].pm_pid)
			return 1;
	return 0;
}

int bsd_pci_set_powerstate(pci_chipset_tag_t pc, pcitag_t tag, int estado)
{
	int p;
	pcireg_t v;

	if (!bsd_pci_get_capability(pc, tag, 0x01, &p, NULL))
		return 0;
	v = bsd_anf_pci_lee(tag, p + 4, 2);
	if ((v & 3) != (uint32_t)(estado & 3)) {
		bsd_anf_pci_escribe(tag, p + 4, (v & ~3u) | (estado & 3), 2);
		bsd_anf_espera_us(20000);
	}
	return 0;
}

int bsd_pci_intr_map(struct pci_attach_args *pa, pci_intr_handle_t *ih)
{
	if (!pa->pa_intrpin)
		return -1;
	ih->ih_tag = pa->pa_tag;
	ih->ih_linea = pa->pa_intrline;
	ih->ih_patilla = pa->pa_intrpin;
	return 0;
}

int bsd_pci_intr_map_msi(struct pci_attach_args *pa, pci_intr_handle_t *ih)
{
	(void)pa;
	(void)ih;
	return -1;
}

const char *bsd_pci_intr_string(pci_chipset_tag_t pc, pci_intr_handle_t ih)
{
	static char t[24];

	(void)pc;
	bsd_snprintf(t, sizeof t, "irq %d (por sondeo)", ih.ih_linea);
	return t;
}

void *bsd_pci_intr_establish(pci_chipset_tag_t pc, pci_intr_handle_t ih, int nivel, int (*f)(void *), void *arg, const char *nombre)
{
	int i;

	(void)pc;
	(void)nivel;
	(void)nombre;
	for (i = 0; i < MAX_IRQ; i++)
		if (irqs[i].usado && irqs[i].f == f && irqs[i].arg == arg)
			return &irqs[i];	/* (ya estaba) */
	for (i = 0; i < MAX_IRQ; i++)
		if (!irqs[i].usado) {
			irqs[i].f = f;
			irqs[i].arg = arg;
			irqs[i].tag = ih.ih_tag;
			irqs[i].usado = 1;
			/* la línea INTx, apagada si el aparato lo admite (PCI 2.3): se
			 * sondea. Si no se deja (un aparato de PCI 2.1), se dice: su
			 * línea quedará afirmada entre aviso y sondeo */
			bsd_anf_pci_escribe(ih.ih_tag, 0x04, bsd_anf_pci_lee(ih.ih_tag, 0x04, 2) | 0x400, 2);
			irqs[i].intx = !(bsd_anf_pci_lee(ih.ih_tag, 0x04, 2) & 0x400);
			if (irqs[i].intx)
				bsd_printf("\ncapa: el aparato no deja apagar su linea de interrupcion (INTx, la IRQ %d): se sondea igual", ih.ih_linea);
			return &irqs[i];
		}
	return NULL;
}

void bsd_pci_intr_disestablish(pci_chipset_tag_t pc, void *v)
{
	int i;

	(void)pc;
	for (i = 0; i < MAX_IRQ; i++)
		if (v == &irqs[i] && irqs[i].usado) {
			irqs[i].usado = 0;
			if (!irqs[i].intx)
				bsd_anf_pci_escribe(irqs[i].tag, 0x04, bsd_anf_pci_lee(irqs[i].tag, 0x04, 2) & ~0x400u, 2);
		}
}

/* ---- bus_space(9) ---- */
void bsd_bus_space_unmap(bus_space_tag_t t, bus_space_handle_t h, bus_size_t n)
{
	/* (lo que el servicio ve de los registros se queda a la vista) */
	(void)t;
	(void)h;
	(void)n;
}

int bsd_bus_space_subregion(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o, bus_size_t n, bus_space_handle_t *nh)
{
	(void)t;
	(void)n;
	*nh = h + o;
	return 0;
}

void *bsd_bus_space_vaddr(bus_space_tag_t t, bus_space_handle_t h)
{
	return t == HISPA_BUS_MEMORIA ? (void *)(uintptr_t)h : NULL;
}

u_int8_t bsd_bus_space_read_1(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o) { return es_lee(t, h + o, 1); }
u_int16_t bsd_bus_space_read_2(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o) { return es_lee(t, h + o, 2); }
u_int32_t bsd_bus_space_read_4(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o) { return es_lee(t, h + o, 4); }
void bsd_bus_space_write_1(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o, u_int8_t v) { es_escribe(t, h + o, 1, v); }
void bsd_bus_space_write_2(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o, u_int16_t v) { es_escribe(t, h + o, 2, v); }
void bsd_bus_space_write_4(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o, u_int32_t v) { es_escribe(t, h + o, 4, v); }

#define VARIOS_LEE(nombre, tipo, ancho, paso)										\
	void bsd_bus_space_##nombre(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o, tipo *d, bus_size_t n)	\
	{														\
		bus_size_t i;												\
		for (i = 0; i < n; i++)											\
			d[i] = (tipo)es_lee(t, h + o + i * (paso), ancho);						\
	}
#define VARIOS_ESCRIBE(nombre, tipo, ancho, paso)									\
	void bsd_bus_space_##nombre(bus_space_tag_t t, bus_space_handle_t h, bus_size_t o, const tipo *d, bus_size_t n)	\
	{														\
		bus_size_t i;												\
		for (i = 0; i < n; i++)											\
			es_escribe(t, h + o + i * (paso), ancho, d[i]);							\
	}
VARIOS_LEE(read_multi_1, u_int8_t, 1, 0)
VARIOS_LEE(read_multi_2, u_int16_t, 2, 0)
VARIOS_LEE(read_multi_4, u_int32_t, 4, 0)
VARIOS_ESCRIBE(write_multi_1, u_int8_t, 1, 0)
VARIOS_ESCRIBE(write_multi_2, u_int16_t, 2, 0)
VARIOS_ESCRIBE(write_multi_4, u_int32_t, 4, 0)
VARIOS_LEE(read_region_1, u_int8_t, 1, 1)
VARIOS_LEE(read_region_4, u_int32_t, 4, 4)
VARIOS_ESCRIBE(write_region_1, u_int8_t, 1, 1)
VARIOS_ESCRIBE(write_region_4, u_int32_t, 4, 4)

/* ---- bus_dma(9) ----
 * La memoria de DMA: física, seguida, de la llamada 196 del servicio. Lo
 * que se libera queda apuntado para el siguiente que pida el mismo tamaño
 * (al núcleo no se devuelve hasta que el servicio acaba). */
#define MAX_DMA 24
static struct {
	void *v;
	uint32_t fis, paginas;
	int usado;
} zonas[MAX_DMA];

uint32_t bsd_dma_fisica(const void *p)
{
	int i;

	for (i = 0; i < MAX_DMA; i++)
		if (zonas[i].v && (const char *)p >= (const char *)zonas[i].v &&
		    (const char *)p < (const char *)zonas[i].v + zonas[i].paginas * PAGE_SIZE)
			return zonas[i].fis + (uint32_t)((const char *)p - (const char *)zonas[i].v);
	return 0xFFFFFFFF;
}

int bsd_bus_dmamem_alloc(bus_dma_tag_t t, bus_size_t n, bus_size_t alineado, bus_size_t frontera, bus_dma_segment_t *segs, int nsegs,
			 int *rsegs, int banderas)
{
	uint32_t paginas, fis = 0;
	int i, libre = -1;
	void *v;

	(void)t;
	(void)frontera;
	if (!n || nsegs < 1 || (alineado & (alineado - 1)))
		return EINVAL;
	if (n > 16 * PAGE_SIZE)
		return ENOMEM;		/* (la llamada 196 da hasta 64 K seguidos) */
	paginas = (uint32_t)((n + PAGE_MASK) >> PAGE_SHIFT);
	for (i = 0; i < MAX_DMA; i++) {
		if (zonas[i].v && !zonas[i].usado && zonas[i].paginas == paginas && !(alineado > 1 && (zonas[i].fis & (alineado - 1)))) {
			zonas[i].usado = 1;
			if (banderas & BUS_DMA_ZERO)
				memset(zonas[i].v, 0, paginas * PAGE_SIZE);
			segs[0].ds_addr = zonas[i].fis;
			segs[0].ds_len = n;
			*rsegs = 1;
			return 0;
		}
		if (!zonas[i].v && libre < 0)
			libre = i;
	}
	if (libre < 0)
		return ENOMEM;
	/* alineado a más de una página: de la zona baja, que no cruza 64 K (con
	 * 64 K justos sale alineada a 64 K) */
	v = bsd_anf_dma(paginas, &fis, alineado > PAGE_SIZE);
	if (!v && alineado > PAGE_SIZE)
		v = bsd_anf_dma(paginas, &fis, 0);
	if (!v)
		return ENOMEM;
	if (alineado > 1 && (fis & (alineado - 1)))
		bsd_printf("capa: la memoria de DMA (%x, %u K) no ha salido alineada a %x como pedia el controlador\n", fis, paginas * 4,
			   (unsigned)alineado);
	zonas[libre].v = v;
	zonas[libre].fis = fis;
	zonas[libre].paginas = paginas;
	zonas[libre].usado = 1;
	memset(v, 0, paginas * PAGE_SIZE);
	segs[0].ds_addr = fis;
	segs[0].ds_len = n;
	*rsegs = 1;
	return 0;
}

void bsd_bus_dmamem_free(bus_dma_tag_t t, bus_dma_segment_t *segs, int nsegs)
{
	int i;

	(void)t;
	(void)nsegs;
	for (i = 0; i < MAX_DMA; i++)
		if (zonas[i].v && zonas[i].fis == segs[0].ds_addr)
			zonas[i].usado = 0;
}

int bsd_bus_dmamem_map(bus_dma_tag_t t, bus_dma_segment_t *segs, int nsegs, size_t n, caddr_t *kva, int banderas)
{
	int i;

	(void)t;
	(void)nsegs;
	(void)n;
	(void)banderas;
	for (i = 0; i < MAX_DMA; i++)
		if (zonas[i].v && zonas[i].fis == segs[0].ds_addr) {
			*kva = zonas[i].v;
			return 0;
		}
	return EINVAL;
}

void bsd_bus_dmamem_unmap(bus_dma_tag_t t, caddr_t kva, size_t n)
{
	(void)t;
	(void)kva;
	(void)n;
}

int bsd_bus_dmamap_create(bus_dma_tag_t t, bus_size_t n, int nsegs, bus_size_t maxseg, bus_size_t frontera, int banderas, bus_dmamap_t *mp)
{
	struct bus_dmamap *m = bsd_malloc(sizeof *m, M_DEVBUF, M_ZERO | M_NOWAIT);

	(void)t;
	(void)maxseg;
	(void)frontera;
	(void)banderas;
	if (!m)
		return ENOMEM;
	m->_dm_size = n;
	m->_dm_segcnt = nsegs;
	*mp = m;
	return 0;
}

void bsd_bus_dmamap_destroy(bus_dma_tag_t t, bus_dmamap_t m)
{
	(void)t;
	bsd_free(m, M_DEVBUF, sizeof *m);
}

int bsd_bus_dmamap_load(bus_dma_tag_t t, bus_dmamap_t m, void *buf, bus_size_t n, struct proc *p, int banderas)
{
	uint32_t fis = bsd_dma_fisica(buf);

	(void)t;
	(void)p;
	(void)banderas;
	if (!n || n > m->_dm_size)
		return EFBIG;
	if (fis != 0xFFFFFFFF && bsd_dma_fisica((const char *)buf + n - 1) != fis + (uint32_t)(n - 1)) {
		bsd_printf("capa: bus_dmamap_load: %u octetos no caben en su memoria de DMA\n", (unsigned)n);
		return EFBIG;
	}
	if (fis == 0xFFFFFFFF) {
		/* (memoria que no es de bus_dmamem_alloc: hace falta saber su
		 * dirección física, o copiarla a una que sí; para la red) */
		bsd_printf("capa: bus_dmamap_load de memoria que no es de DMA: todavia no se puede\n");
		return EINVAL;
	}
	m->dm_mapsize = n;
	m->dm_nsegs = 1;
	m->dm_segs[0].ds_addr = fis;
	m->dm_segs[0].ds_len = n;
	return 0;
}

int bsd_bus_dmamap_load_raw(bus_dma_tag_t t, bus_dmamap_t m, bus_dma_segment_t *segs, int nsegs, bus_size_t n, int banderas)
{
	int i, es = 0;

	(void)t;
	(void)banderas;
	if (nsegs != 1 || !n || n > m->_dm_size || n > segs[0].ds_len)
		return EFBIG;
	/* (solo memoria que haya dado bus_dmamem_alloc) */
	for (i = 0; i < MAX_DMA; i++)
		if (zonas[i].v && segs[0].ds_addr >= zonas[i].fis && segs[0].ds_addr - zonas[i].fis < zonas[i].paginas * PAGE_SIZE &&
		    n <= zonas[i].paginas * PAGE_SIZE - (segs[0].ds_addr - zonas[i].fis))
			es = 1;
	if (!es)
		return EINVAL;
	m->dm_mapsize = n;
	m->dm_nsegs = 1;
	m->dm_segs[0] = segs[0];
	return 0;
}

void bsd_bus_dmamap_unload(bus_dma_tag_t t, bus_dmamap_t m)
{
	(void)t;
	m->dm_mapsize = 0;
	m->dm_nsegs = 0;
}

void bsd_bus_dmamap_sync(bus_dma_tag_t t, bus_dmamap_t m, bus_addr_t o, bus_size_t n, int que)
{
	(void)t;
	(void)m;
	(void)o;
	(void)n;
	(void)que;
}
