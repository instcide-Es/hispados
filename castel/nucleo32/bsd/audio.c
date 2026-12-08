/* audio.c - (CAPA-BSD) lo que en OpenBSD hace audio(4), para el servicio de
 * sonido de Hispa-Pentium: recibe el audio_hw_if del controlador
 * (audio_attach_mi) y lo maneja como quiere SONIDO.BIN:
 *   - 16 bits con signo, estéreo, a 48 kHz (o a lo que diga el controlador);
 *   - un solo anillo de DMA, que es el del servicio (lo pide con allocm y
 *     la mezcla escribe directamente en él: sin copias);
 *   - trigger_output una vez, y la DMA dando vueltas para siempre;
 *   - el mezclador del códec abierto (maestro y auriculares al máximo, el
 *     PCM sin silencio): el volumen lo pone la mezcla del servicio.
 *
 * POR DÓNDE VA LA TARJETA. El servicio mezcla 80 ms por delante de donde
 * lee la tarjeta: tiene que saberlo con unos 10 ms de error. En BSD el
 * controlador no lo dice (audio_hw_if no tiene con qué): solo avisa (una
 * interrupción) cada vez que acaba un bloque; y aquí las interrupciones se
 * sondean (bsd_tic), así que el aviso se ve con retraso. Hay tres maneras,
 * de la mejor a la peor, y se usa la primera que se pueda:
 *
 *  1. LEÍDA DEL APARATO (POS_APARATO): la ficha del módulo trae una función
 *     que lee del aparato por dónde va (unas líneas nuestras al lado del
 *     controlador, sin tocarlo: bsd/modulos/autri_ficha.c). Exacta, como en
 *     nuestros controladores. El bloque es un cuarto del anillo y los avisos
 *     no se usan.
 *
 *  2. POR LA CUENTA DE AVISOS (POS_CUENTA): si el controlador avisa una vez
 *     por cada bloque acabado sin perder ninguno aunque se le sondee tarde
 *     (HBD_AVISOS_EXACTOS: auich), la tarjeta va por «avisos x bloque» más
 *     lo que haya corrido el reloj desde que se vio el último aviso (sin
 *     pasar del bloque siguiente). El reloj solo cuenta dentro de un bloque
 *     (un cuarto del anillo, 85 ms): si se atrasa o la tarjeta se para, el
 *     aviso siguiente lo deja todo en su sitio.
 *
 *  3. POR EL RELOJ (POS_RELOJ): de un controlador cualquiera solo se sabe que
 *     «ha habido algún aviso» (autri sin su función: si se le sondea tarde,
 *     los avisos de en medio se pierden). La cuenta la lleva el reloj del
 *     sistema (tantos octetos por segundo) y el bloque es EL ANILLO ENTERO:
 *     un aviso visto en un sondeo dice que la tarjeta ha pasado por el
 *     principio del anillo después del sondeo anterior, o sea, que está
 *     entre el principio y lo que ha podido andar desde entonces. Si la
 *     cuenta del reloj cae fuera de ese trozo, se lleva a su borde. Como el
 *     aviso es «el principio del anillo», no hay con qué confundirse: por
 *     mucho que se vaya el reloj (los tics que pierde el núcleo cuando algo
 *     tarda, un emulador con el equipo cargado), la vuelta siguiente (341
 *     ms) lo arregla. Y con las vueltas se mide a cuánto va la tarjeta de
 *     verdad respecto al reloj (cada 4 vueltas: en un emulador con el equipo
 *     cargado se han visto diferencias del 10 %), para que entre aviso y
 *     aviso la cuenta no se aparte. Hace falta sondear más a menudo de lo que
 *     dura el anillo: el servicio sondea en cada tic (tarjeta.siempre).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/malloc.h>
#include <sys/device.h>
#include <sys/fcntl.h>
#include <sys/audioio.h>
#include <dev/audio_if.h>
#include <machine/intr.h>
#include "capa.h"

struct mutex bsd_audio_lock = MUTEX_INITIALIZER(IPL_AUDIO);

static const struct audio_hw_if *hw;
static void *hdl;
static struct device hijo = {.dv_xname = "audio0"};
static struct audio_params par;
static char *anillo;
static uint32_t largo, bloque, por_segundo;
static int en_marcha, abierto;
#define POS_APARATO 1
#define POS_CUENTA 2
#define POS_RELOJ 3
static int modo, sin_aparato;
static uint32_t (*pos_aparato)(void *);
/* la posición: octetos desde que empezó (sin dar la vuelta) */
static uint64_t pos_base, t_base, t_sondeo;
static uint32_t avisos, avisos_vistos, ajustes, tardios;
/* (por el reloj) a cuánto va la tarjeta de verdad respecto al reloj: se mide
 * con las vueltas del anillo, de 4 en 4 (1,4 s) */
static uint32_t nominal, vueltas_medida, medidas;
static uint64_t t_medida, t_aviso;

struct device *bsd_audio_attach_mi(const struct audio_hw_if *h, void *asa, void *cookie, struct device *dev)
{
	(void)cookie;
	(void)dev;
	if (!hw) {
		hw = h;
		hdl = asa;
	}
	return &hijo;
}

int bsd_audioprint(void *aux, const char *nombre)
{
	(void)aux;
	(void)nombre;
	return QUIET;
}

int bsd_audio_hay(void) { return hw != NULL; }
uint32_t bsd_audio_bloque(void) { return bloque; }
uint32_t bsd_audio_avisos(void) { return avisos; }
void bsd_audio_sin_aparato(int si) { sin_aparato = si; }

const char *bsd_audio_como(void)
{
	return modo == POS_APARATO ? "leída del aparato" : modo == POS_CUENTA ? "por la cuenta de avisos" : "por el reloj";
}

void bsd_audio_cuenta(uint32_t *n_ajustes, uint32_t *n_tardios, uint32_t *octetos_por_segundo)
{
	*n_ajustes = ajustes;
	*n_tardios = tardios;
	*octetos_por_segundo = por_segundo;
}

/* ---- el mezclador ---- */
/* el control de ese nombre («master») de esa clase («outputs»): su número, o -1 */
static int control(const char *clase, const char *nombre, mixer_devinfo_t *d)
{
	mixer_devinfo_t c;
	int i;

	for (i = 0; i < 128; i++) {
		memset(d, 0, sizeof *d);
		d->index = i;
		if (hw->query_devinfo(hdl, d))
			break;
		d->label.name[MAX_AUDIO_DEV_LEN - 1] = 0;
		if (d->type != AUDIO_MIXER_VALUE || strcmp(d->label.name, nombre))
			continue;
		memset(&c, 0, sizeof c);
		c.index = d->mixer_class;
		if (hw->query_devinfo(hdl, &c))
			continue;
		c.label.name[MAX_AUDIO_DEV_LEN - 1] = 0;
		if (strcmp(c.label.name, clase))
			continue;
		return i;
	}
	return -1;
}

/* el volumen de un control, al máximo (o como esté) y con su silencio quitado
 * (o puesto) */
static void abre(const char *clase, const char *nombre, int al_maximo, int silencio)
{
	mixer_devinfo_t d, m;
	mixer_ctrl_t c;
	int i = control(clase, nombre, &d), k, n;

	if (i < 0 || !hw->set_port)
		return;
	if (al_maximo) {
		memset(&c, 0, sizeof c);
		c.dev = i;
		c.type = AUDIO_MIXER_VALUE;
		c.un.value.num_channels = d.un.v.num_channels > 0 && d.un.v.num_channels <= 8 ? d.un.v.num_channels : 2;
		for (k = 0; k < c.un.value.num_channels; k++)
			c.un.value.level[k] = AUDIO_MAX_GAIN;
		if (hw->set_port(hdl, &c))
			bsd_printf("capa: el volumen de %s.%s no se deja poner\n", clase, nombre);
	}
	/* su silencio: el control «mute» que cuelga de él */
	for (k = d.next, n = 0; k >= 0 && n < 8; n++) {
		memset(&m, 0, sizeof m);
		m.index = k;
		if (hw->query_devinfo(hdl, &m))
			break;
		m.label.name[MAX_AUDIO_DEV_LEN - 1] = 0;
		if (m.type == AUDIO_MIXER_ENUM && !strcmp(m.label.name, AudioNmute)) {
			memset(&c, 0, sizeof c);
			c.dev = k;
			c.type = AUDIO_MIXER_ENUM;
			c.un.ord = silencio ? 1 : 0;
			hw->set_port(hdl, &c);
			break;
		}
		k = m.next;
	}
}

static void aviso(void *arg)
{
	(void)arg;
	avisos++;
}

static int deja(void)
{
	if (abierto && hw->close)
		hw->close(hdl);
	abierto = 0;
	return 0;
}

int bsd_audio_prepara(uint32_t octetos, uint32_t *hz, void **donde, uint32_t *fisica)
{
	struct audio_params rec;
	const struct hbd_ficha *f = bsd_ultimo.de ? &bsd_ultimo.de->ficha : NULL;
	uint32_t b, fis;
	int e;

	if (!hw || !hw->trigger_output || !hw->set_params || !hw->allocm) {
		if (hw)
			bsd_printf("capa: el controlador de sonido no trae trigger_output, set_params o allocm: no vale\n");
		return 0;
	}
	if (anillo)
		return 0;		/* (ya está preparado) */
	if (hw->open && (e = hw->open(hdl, FWRITE)) != 0) {
		bsd_printf("capa: open del controlador de sonido: error %d\n", e);
		return 0;
	}
	abierto = 1;
	memset(&par, 0, sizeof par);
	par.sample_rate = *hz;
	par.encoding = AUDIO_ENCODING_SLINEAR_LE;
	par.precision = 16;
	par.bps = 2;
	par.msb = 1;
	par.channels = 2;
	rec = par;
	if ((e = hw->set_params(hdl, AUMODE_PLAY, AUMODE_PLAY, &par, &rec)) != 0) {
		bsd_printf("capa: set_params (16 bits, estereo, %u Hz): error %d\n", (unsigned)*hz, e);
		return deja();
	}
	if (par.precision != 16 || par.channels != 2 || par.encoding != AUDIO_ENCODING_SLINEAR_LE || par.sample_rate < 8000 ||
	    par.sample_rate > 192000) {
		bsd_printf("capa: el controlador no da 16 bits estereo con signo (da %u bits, %u canales, codificacion %u, %lu Hz)\n",
			   par.precision, par.channels, par.encoding, par.sample_rate);
		return deja();
	}
	if (hw->commit_settings && (e = hw->commit_settings(hdl)) != 0) {
		bsd_printf("capa: commit_settings: error %d\n", e);
		return deja();
	}
	if (hw->round_buffersize && hw->round_buffersize(hdl, AUMODE_PLAY, octetos) != octetos) {
		bsd_printf("capa: el controlador no quiere un anillo de %u octetos\n", (unsigned)octetos);
		return deja();
	}
	/* cómo se sabrá por dónde va (arriba) y, según eso, el bloque: el
	 * anillo entero si solo hay reloj; si no, un cuarto */
	pos_aparato = f && !sin_aparato ? f->posicion : NULL;
	modo = pos_aparato ? POS_APARATO : f && !sin_aparato && (f->banderas & HBD_AVISOS_EXACTOS) ? POS_CUENTA : POS_RELOJ;
	b = modo == POS_RELOJ ? octetos : octetos / 4;
	if (hw->round_blocksize)
		b = (uint32_t)hw->round_blocksize(hdl, (int)b);
	if (!b || (b & 3) || octetos % b) {
		bsd_printf("capa: el bloque que quiere el controlador (%u) no cabe un numero entero de veces en el anillo\n", (unsigned)b);
		return deja();
	}
	anillo = hw->allocm(hdl, AUMODE_PLAY, octetos, M_DEVBUF, M_WAITOK);
	fis = anillo ? bsd_dma_fisica(anillo) : 0xFFFFFFFF;
	if (!anillo || fis == 0xFFFFFFFF || bsd_dma_fisica(anillo + octetos - 1) != fis + octetos - 1) {
		bsd_printf("capa: el controlador no ha dado un anillo de DMA de %u octetos seguidos\n", (unsigned)octetos);
		anillo = NULL;
		return deja();
	}
	memset(anillo, 0, octetos);
	largo = octetos;
	bloque = b;
	por_segundo = nominal = (uint32_t)par.sample_rate * 4;
	*hz = (uint32_t)par.sample_rate;
	*donde = anillo;
	*fisica = fis;
	if (hw->query_devinfo) {
		abre(AudioCoutputs, AudioNmaster, 1, 0);
		abre(AudioCoutputs, AudioNheadphone, 1, 0);
		abre(AudioCinputs, AudioNdac, 0, 0);	/* (el PCM: se queda en sus 0 dB, sin silencio) */
	}
	return 1;
}

int bsd_audio_empieza(void)
{
	int e;

	if (!anillo || en_marcha)
		return en_marcha;
	avisos = avisos_vistos = 0;
	e = hw->trigger_output(hdl, anillo, anillo + largo, (int)bloque, aviso, NULL, &par);
	if (e) {
		bsd_printf("capa: trigger_output: error %d\n", e);
		return 0;
	}
	pos_base = 0;
	t_base = t_sondeo = bsd_anf_reloj_us();
	t_aviso = t_medida = 0;
	vueltas_medida = medidas = 0;
	por_segundo = nominal;
	en_marcha = 1;
	return 1;
}

/* lo que ha podido andar la tarjeta en ese tiempo (octetos) */
static uint64_t andar(uint64_t us)
{
	return us * por_segundo / 1000000;
}

static uint64_t estimada(uint64_t ahora)
{
	uint64_t e = pos_base + andar(ahora - t_base);

	/* (por la cuenta: sin pasar al bloque siguiente hasta que llegue su aviso) */
	if (modo == POS_CUENTA && e > pos_base - pos_base % bloque + bloque - 4)
		e = pos_base - pos_base % bloque + bloque - 4;
	return e;
}

void bsd_audio_sondea(void)
{
	uint64_t ahora, e, k, andado;

	bsd_tic();
	if (!en_marcha)
		return;
	ahora = bsd_anf_reloj_us();
	if (ahora < t_sondeo || ahora < t_base) {	/* (un reloj que ha ido hacia atrás: desde aquí) */
		t_sondeo = t_base = ahora;
		avisos_vistos = avisos;
		return;
	}
	andado = andar(ahora - t_sondeo);
	if (avisos != avisos_vistos && modo == POS_CUENTA) {
		/* la tarjeta acaba de pasar «avisos x bloque», hace como mucho lo
		 * andado desde el sondeo anterior (y menos de un bloque): en medio */
		avisos_vistos = avisos;
		if (andado > bloque - 4)
			andado = bloque - 4;
		pos_base = (uint64_t)avisos * bloque + andado / 2;
		t_base = ahora;
		ajustes++;
	} else if (avisos != avisos_vistos && modo == POS_RELOJ) {
		avisos_vistos = avisos;
		if (andado < largo / 2) {
			/* la tarjeta está en [k, k + andado], con k un múltiplo del
			 * anillo: el que deje ese trozo más cerca de la cuenta del reloj */
			e = estimada(ahora);
			k = e / largo * largo;
			if (e - k > andado && largo - (e - k) < e - k - andado)
				k += largo;		/* (más cerca del principio de la vuelta siguiente) */
			if (e < k) {
				e = k;
				ajustes++;
			} else if (e > k + andado) {
				e = k + andado;
				ajustes++;
			}
			pos_base = e;
			t_base = ahora;
			/* a cuánto va la tarjeta: las vueltas que ha dado desde el aviso
			 * anterior (las que digan el reloj y lo que se lleva medido, al
			 * entero más cercano), y cada 4, la cuenta: octetos por segundo */
			if (t_aviso) {
				uint64_t v = (andar(ahora - t_aviso) + largo / 2) / largo;

				if (v >= 1 && v <= 32) {
					vueltas_medida += (uint32_t)v;
					if (vueltas_medida >= 4 && ahora > t_medida) {
						uint64_t medido = (uint64_t)vueltas_medida * largo * 1000000 / (ahora - t_medida);

						/* (solo si es creíble: hasta un 15 % del nominal; la
						 * primera medida, tal cual; las demás, a medias con lo
						 * que se llevaba) */
						if (medido > nominal - nominal / 7 && medido < nominal + nominal / 7) {
							por_segundo = medidas ? (uint32_t)((por_segundo + medido) / 2) : (uint32_t)medido;
							medidas++;
						}
						vueltas_medida = 0;
						t_medida = ahora;
					}
				} else {
					vueltas_medida = 0;
					t_medida = ahora;
				}
			} else
				t_medida = ahora;
			t_aviso = ahora;
		} else
			tardios++;	/* (un sondeo tan tardío no dice nada: sigue la cuenta del reloj) */
	} else if (avisos != avisos_vistos)
		avisos_vistos = avisos;
	if (modo == POS_RELOJ && ahora - t_base > 4000000) {
		/* (la cuenta sigue con el reloj, desde aquí: sin números grandes) */
		pos_base = estimada(ahora);
		t_base = ahora;
	}
	t_sondeo = ahora;
}

uint32_t bsd_audio_posicion(void)
{
	if (!en_marcha)
		return 0;
	bsd_audio_sondea();
	if (modo == POS_APARATO)
		return (pos_aparato(hdl) % largo) & ~3u;
	return (uint32_t)(estimada(bsd_anf_reloj_us()) % largo) & ~3u;
}

void bsd_audio_calla(void)
{
	if (!hw)
		return;
	if (hw->query_devinfo) {
		abre(AudioCoutputs, AudioNmaster, 0, 1);
		abre(AudioCoutputs, AudioNheadphone, 0, 1);
		abre(AudioCinputs, AudioNdac, 0, 1);
	}
	if (en_marcha && hw->halt_output)
		hw->halt_output(hdl);
	en_marcha = 0;
	deja();
}
