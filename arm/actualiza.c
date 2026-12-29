/* actualiza.c - la carga por red firmada de Hispa-ARM (0.0.7): actualizar y
 * reiniciar la placa a distancia desde la consola remota, sin tocar la
 * micro-SD.
 *
 * Cómo va (el diseño entero, en docs/ARM.md):
 *  1. «actualiza recibe» (SOLO desde la consola remota, con su clave): la
 *     sesión pasa a MODO BINARIO y el cliente empuja el paquete (cabecera de
 *     256 octetos + la imagen). La cabecera se valida entera antes de aceptar
 *     un octeto de la imagen; la imagen va a un búfer fijo (0x01000000), con
 *     el tope contado.
 *  2. Con todo recibido: SHA-512 de la imagen, el sello y la firma Ed25519
 *     «pura» sobre etiqueta + cabecera + imagen, con una de las DOS claves
 *     públicas fijas del núcleo (principal y reserva). Solo entonces dice
 *     «FIRMA BUENA».
 *  3. «actualiza arranca» (SOLO remota): para todo lo que puede escribir en
 *     memoria por su cuenta (interrupciones, reloj, el DMA del USB, con
 *     plazos: si no se para, NO SE SALTA), VUELVE A COMPROBAR el búfer, arma
 *     el vigilante (PM_WDOG, ~16 s), deja el bloque de traspaso y salta al
 *     trampolín, que copia el núcleo nuevo a 0x80000 y entra en él.
 *  4. El núcleo nuevo arranca «EN PRUEBA»: refresca el vigilante desde su
 *     bucle principal hasta que llega «actualiza confirma» (desde la remota o
 *     desde el cable serie) o se acaba el plazo (5 min). Si se cuelga, si no
 *     levanta la red o si nadie confirma, el vigilante reinicia la placa y
 *     arranca otra vez el kernel8.img de la tarjeta. Fallar es volver.
 *
 * Las condiciones de la auditoría, dónde está cada una:
 *  K-1  el vigilante SOLO se refresca en refresca(), que SOLO se llama desde
 *       actualiza_segundo() (el bucle principal), actualiza_paso_arranque()
 *       (los puntos FIJOS del arranque), una vez al empezar «actualiza
 *       arranca» (una orden: también es el bucle) y, mientras una orden lee
 *       o escribe la tarjeta, cada 32 sectores (actualiza_paso_tarjeta, T-1).
 *       Nunca desde la interrupción del reloj.
 *       REGLA (T-2): todo bucle que lea o escriba la tarjeta (y así llame a
 *       paso() de fat.c y a actualiza_paso_tarjeta) TIENE QUE TENER TOPE: con
 *       el vigilante refrescado dentro, uno sin tope deja la placa ocupada
 *       para siempre sin que nadie la reinicie. Los topes de cada bucle, en
 *       docs/ARM.md (sección 1.9).
 *  K-2  en modo binario, cualquier fallo CIERRA LA SESIÓN (rechaza_y_cierra).
 *  K-3  en prueba no se encadena: «recibe» y «arranca» se niegan.
 *  K-4  lo que se enseña antes de la firma se dice «sin comprobar».
 *  K-5  dwc2_para_del_todo() (dwc2.c): si no para a tiempo, no se salta.
 *  K-6  el mapa: enlace.ld (ASSERT), los topes contados aquí, el trampolín.
 *  K-7  traspaso_lee() (paquete.c) y actualiza_inicia().
 *  K-9  firma_autoprueba() antes de aceptar «actualiza recibe».
 *  K-10 actualiza_antes_de_parar() y vigilante_particion_cero() (placa.c).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "actualiza.h"
#include "firma.h"
#include "red.h"
#include "ranuras.h"

/* ---- Las claves públicas fijas ----
 * Están en claves.c (bloque_claves): las de VERDAD (claves_placa.h) o las de
 * PRUEBAS de los núcleos de QEMU. Aquí no se incluye ninguna de las dos
 * cabeceras: este fichero no sabe qué claves son. (Que nada de QEMU ni de
 * prueba se compile sin CLAVES_PRUEBAS lo guarda hispa.h, con un #error, en
 * TODOS los .c: A-2.) */
#ifdef PRUEBA_FIRMA_LENTA
MARCA_NO_PLACA(marca_firma_lenta, "PRUEBA_FIRMA_LENTA");
#endif

/* A-1: las dos claves, de bloque_claves (claves.c): la 0 es la principal y la
 * 1 la de reserva. El núcleo no usa otra copia de las claves que esa. */
static const char *const nombre_clave[N_CLAVES] = { "principal", "reserva" };
static u8 huellas[N_CLAVES][8];
static int hay_clave[N_CLAVES], n_claves;

#define BUFER ((u8 *)(usize)MAPA_BUFER)
#define VERSION_NUM HISPA_ARM_MAYOR, HISPA_ARM_MENOR, HISPA_ARM_PARCHE

extern char trampolin[], trampolin_fin[];

/* ---- el estado ---- */
static int funcion = 1;			/* «hispa.actualiza=no» la apaga entera (S-3) */
static const char *sin_funcion;		/* por qué no se puede (o 0) */
static int autoprueba = -1;		/* K-9: -1 sin hacer; 0 FALLA; 1 buena */
static u32 autoprueba_ms;

static u64 arranque_s;			/* cuándo empezó ESTE núcleo */
static int en_caliente, en_prueba;
static int traspaso_bueno;
static Traspaso tras;
static u32 plazo = PLAZO_OMISION;	/* el de este núcleo si está en prueba */
static u32 plazo_mio = PLAZO_OMISION;	/* el que se le da al que arranque yo (hispa.prueba=) */
static int vuelta;			/* arrancada en frío con un núcleo de prueba sin confirmar */
static Traspaso vuelta_t;

/* (etapa 2) arrancada por el primer eslabón desde una ranura de la tarjeta */
static int de_eslabon, esl_bueno;
static EslBloque esl;
static int guardada = -1;		/* la ranura en que se ha guardado este núcleo (o -1) */
extern char __datos_inicio[];

static u64 dtb_vale;			/* el árbol de dispositivos que se usa */
static u32 dtb_tam;
static const char *dtb_pisa;		/* S-6: qué zona del mapa pisa (o 0) */

static int vig_armado, vig_permanente;
static u32 vig_refrescos;

enum { RX_NADA, RX_CABECERA, RX_IMAGEN, RX_REMATE };
static int rx_fase;
static u32 rx_n, rx_decena;
static u64 rx_inicio_ms, rx_ultimo_ms;
static u32 rx_ip;
#define RX_PARADO_MS 15000u
#define RX_TOTAL_MS  120000u

enum { PAQ_NO_HAY, PAQ_RECIBIENDO, PAQ_COMPROBADO };
static int paq_estado;
static Paquete paq;
static int paq_clave;
static u32 paq_ms;			/* lo que tardó la comprobación */
#define PAQ_MS_MAXIMO 10000u		/* A-3: con más, «actualiza arranca» se niega */
#define SCTLR_M (1u << 0)		/* A-6: la MMU */
#define SCTLR_C (1u << 2)		/*      la caché de datos */
static inline u64 sctlr_el1(void)
{
	u64 v;
	__asm__ volatile("mrs %0, sctlr_el1" : "=r"(v));
	return v;
}
static u8 paq_sha[64];

static u32 fallos_firma;		/* S-8: seguidos */
static u64 frenada_hasta;

/* ---- lo pequeño ---- */

static void apunta(const char *f, ...)
{
	char b[224];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	consola_aviso(b);		/* a la consola de la serie, a la pantalla y al diario */
}

static void version_texto(char *b, int n, u32 ma, u32 me, u32 pa)
{
	formato(b, n, "%u.%u.%u", ma, me, pa);
}

static void huella_texto(char *b, int n, const u8 *h)
{
	hex_texto(b, n, h, 8);
}

int actualiza_en_caliente(void) { return en_caliente; }
/* hay un aviso del eslabón (en la tarjeta) que nadie ha quitado */
int actualiza_aviso(void) { return de_eslabon && esl_bueno && esl.aviso != AV_NADA; }

/* la COPIA DE RESPALDO de verdad: lo que corre NO es la copia estable,
 * porque la estable estaba estropeada (el eslabón arrancó «la otra», o la
 * prueba con R-1 la que nunca se confirmó). Con los demás avisos (la nueva
 * falló o no se confirmó, el estado se rehízo...) arranca la estable y lo que
 * hay es un AVISO pendiente, no una copia de respaldo. */
int actualiza_respaldo(void)
{
	if (!actualiza_aviso() || esl.ranura < 0 || esl.ranura >= RANURAS)
		return 0;
	return esl.modo == MODO_OTRA || (esl.modo == MODO_PRUEBA && esl.vale[1 - esl.ranura] == 0);
}

/* el aviso en una frase: «<qué pasó> (la que falló: serie N)». La serie
 * apuntada es la de la versión que falló, no la de la que ha arrancado */
static void aviso_frase(char *b, int n)
{
	const char *quien = esl.aviso == AV_NO_SE_APUNTA ? "la que no se probó" :
			    esl.aviso == AV_OTRA_SIN_CONFIRMAR ? "la que no se confirmó" : "la que falló";
	if (esl.aviso_serie)
		formato(b, n, "%s (%s: serie %u)", aviso_texto(esl.aviso), quien, (u32)esl.aviso_serie);
	else
		formato(b, n, "%s", aviso_texto(esl.aviso));
}

/* «versión» y «actualiza»: el aviso, si lo hay, con su nombre */
static void aviso_dice(void)
{
	char t[300];
	if (!actualiza_aviso())
		return;
	aviso_frase(t, sizeof t);
	con_dice("%s (suceso %u): %s.", actualiza_respaldo() ? "COPIA DE RESPALDO" : "AVISO pendiente", esl.suceso, t);
}
u64 actualiza_dtb(void) { return dtb_vale; }

int actualiza_claves_de_pruebas(void)
{
	return claves_son_de_pruebas;
}

int actualiza_en_prueba(u32 *quedan)
{
	if (quedan) {
		u64 lleva = segundos_encendido() - arranque_s;
		*quedan = en_prueba && lleva < plazo ? (u32)(plazo - lleva) : 0;
	}
	return en_prueba;
}

void actualiza_linea(char *b, int n)
{
	u32 q;
	int k = formato(b, n, "%s, serie %u ", HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE);
	if (actualiza_en_prueba(&q))
		k += formato(b + k, n - k, de_eslabon ? "(de la tarjeta, ranura %c, EN PRUEBA %u:%02u)" : "(en caliente, EN PRUEBA %u:%02u)",
			     de_eslabon ? (u32)ranura_letra(esl.ranura) : q / 60, de_eslabon ? q / 60 : q % 60, q % 60);
	else if (en_caliente)
		k += formato(b + k, n - k, guardada >= 0 ? "(en caliente; guardada en la ranura %c)" : "(en caliente)",
			     ranura_letra(guardada));
	else if (de_eslabon && esl_bueno)
		k += formato(b + k, n - k, "(de la tarjeta, ranura %c%s)", ranura_letra(esl.ranura),
			     actualiza_respaldo() ? ": COPIA DE RESPALDO" : actualiza_aviso() ? "; AVISO pendiente" : "");
	else
		k += formato(b + k, n - k, "(de la tarjeta)");
	if (actualiza_claves_de_pruebas())
		formato(b + k, n - k, " CLAVES DE PRUEBAS");
}

/* ---- El vigilante (K-1) ----
 * refresca() es el ÚNICO sitio que lo refresca. Lo llaman: el bucle
 * principal (actualiza_segundo, cada segundo), los puntos fijos del arranque
 * (actualiza_paso_arranque) y «actualiza arranca» al empezar. */
static void refresca(void)
{
	if (!vig_armado)
		return;
	vig_refrescos++;
	vigilante_arma();
}

void actualiza_paso_arranque(const char *donde)
{
	(void)donde;
	refresca();
}

/* (T-1) las órdenes de la tarjeta («tarjeta», «ver», confirmar, adoptar, el
 * aviso) son del bucle principal, pero con una partición grande «tarjeta»
 * (toda la FAT y dos SHA-512) puede pasar de los 16 s del vigilante: el FAT
 * llama a esto cada 32 sectores, como hace ya «actualiza guarda». Solo
 * refresca si el vigilante está armado (permanente o EN PRUEBA). */
void actualiza_paso_tarjeta(void)
{
	refresca();
}

/* ---- Al arrancar ---- */

/* lo primero de principal(): ¿se entra en caliente? (antes de la serie: no
 * escribe nada; lo dice luego actualiza_saluda) */
void actualiza_inicia(u64 magia, u64 bloque, u64 dtb)
{
	arranque_s = segundos_encendido();
	u64 ram_fin = 0x3B000000u;	/* lo menos que tiene una Pi 3 para el ARM */
	if (magia == TRASPASO_MAGIA) {
		/* K-7: viene de otro núcleo, con el vigilante YA ARMADO. Pase lo
		 * que pase con el bloque, se está EN PRUEBA. */
		en_caliente = 1;
		en_prueba = 1;
		vig_armado = 1;
		refresca();		/* punto fijo 1 del arranque */
		traspaso_bueno = bloque == MAPA_TRASPASO &&
				 traspaso_lee((const u8 *)(usize)MAPA_TRASPASO, &tras, ram_fin) &&
				 tras.serie_a == HISPA_ARM_SERIE;
		if (!traspaso_bueno)
			traspaso_lee(0, &tras, ram_fin);	/* lo de por omisión */
		plazo = tras.plazo;
		/* el árbol: el del bloque comprobado, y solo si es el mismo de x0 */
		dtb_vale = traspaso_bueno && tras.dtb == dtb ? tras.dtb : 0;
	} else if (magia == ESL_MAGIA) {
		/* (etapa 2) lo ha arrancado el primer eslabón desde una ranura de la
		 * tarjeta. Como con el traspaso (K-7): el bloque no se cree a ciegas
		 * y, si no vale, se está EN PRUEBA (el vigilante puede estar armado). */
		de_eslabon = 1;
		esl_bueno = bloque == MAPA_TRASPASO && esl_lee((const u8 *)(usize)MAPA_TRASPASO, &esl) && esl.dtb == dtb;
		if (!esl_bueno || esl.modo == MODO_PRUEBA) {
			en_prueba = 1;
			vig_armado = 1;
			refresca();	/* punto fijo 1 del arranque */
		}
		dtb_vale = dtb;
	} else {
		dtb_vale = dtb;
		/* ¿se vuelve de un núcleo de prueba que no se confirmó? El bloque
		 * que dejó este mismo núcleo puede seguir en la RAM tras un
		 * reinicio (no tras un corte de luz). Solo sirve para DECIRLO. */
		if (traspaso_lee((const u8 *)(usize)MAPA_TRASPASO, &vuelta_t, ram_fin) &&
		    vuelta_t.serie_de == HISPA_ARM_SERIE && vuelta_t.en_prueba) {
			vuelta = 1;
			memset((void *)(usize)MAPA_TRASPASO, 0, TRASPASO_LARGO);
		}
	}
	if (dtb_vale && (dtb_vale & 7))
		dtb_vale = 0;
	if (dtb_vale >= ram_fin)
		dtb_vale = 0;
	if (dtb_vale) {
		/* lo que no empieza como un árbol (QEMU pasa 0x100 sin nada; el
		 * firmware, las ATAGS) no es un árbol: no hay nada que leer ni que
		 * guardar. Uno de verdad con un tamaño imposible se da por malo. */
		dtb_tam = dtb_tamano((const u8 *)(usize)dtb_vale);
		if (!dtb_tam)
			dtb_vale = 0;
		else if (dtb_tam < 40 || dtb_tam > (4u << 20)) {
			dtb_pisa = "un sitio que no se sabe (su tamaño no es creíble)";
		} else
			dtb_pisa = mapa_pisa(dtb_vale, dtb_tam);	/* S-6 */
	}
	/* las huellas de las claves (los 8 primeros octetos de SHA-512) */
	for (int i = 0; i < N_CLAVES; i++) {
		u8 h[64], o = 0;
		Sha512 s;
		for (int k = 0; k < 32; k++)
			o |= bloque_claves.publica[i][k];
		hay_clave[i] = o != 0;
		n_claves += hay_clave[i];
		sha512_inicia(&s);
		sha512_mas(&s, bloque_claves.publica[i], 32);
		sha512_fin(&s, h);
		memcpy(huellas[i], h, 8);
	}
}

static void cuenta_funcion(void)
{
	sin_funcion = 0;
	if (!funcion)
		sin_funcion = "está apagada en cmdline.txt (hispa.actualiza=no)";
	else if (!n_claves)
		sin_funcion = "este núcleo no lleva claves de firma (claves_placa.h está vacío)";
	else if (dtb_pisa)
		sin_funcion = "el árbol de dispositivos del firmware pisa el mapa de memoria de la carga";
	else if (placa.arm_tam && (u64)placa.arm_base + placa.arm_tam < MAPA_BUFER_FIN)
		sin_funcion = "no hay memoria bastante para el búfer de recepción";
	else if (placa.arm_base > MAPA_NUCLEO)
		sin_funcion = "la memoria del ARM no empieza donde se espera";
}

/* tras la serie y cmdline.txt: lo dice y lee «hispa.actualiza=», «hispa.prueba=»
 * y «hispa.vigilante=» */
void actualiza_configura(void)
{
	char b[24], v[24], h[20];
	if (arranque_valor("hispa.actualiza", b, sizeof b) && b[0] == 'n' && b[1] == 'o' && !b[2])
		funcion = 0;
	if (arranque_valor("hispa.prueba", b, sizeof b)) {
		u32 x = 0;
		for (const char *p = b; *p >= '0' && *p <= '9' && x < 100000; p++)
			x = x * 10 + (u32)(*p - '0');
		if (x)
			plazo_mio = plazo_recorta(x);
	}
	if (arranque_valor("hispa.vigilante", b, sizeof b) && b[0] == 's' && b[1] == 'i' && !b[2])
		vig_permanente = 1;
	cuenta_funcion();

	if (en_caliente) {
		if (traspaso_bueno) {
			char ip[20];
			version_texto(v, sizeof v, tras.de_mayor, tras.de_menor, tras.de_parche);
			ip_texto(ip, sizeof ip, tras.ip);
			serie_dice("Arranque EN CALIENTE desde Hispa-ARM %s (serie %u), pedido por %s. Protocolo de traspaso %u.",
				   v, (u32)tras.serie_de, ip, HISPA_ARM_PROTOCOLO_TRASPASO);
		} else
			serie_dice("Arranque EN CALIENTE, pero el bloque de traspaso NO VALE (magia, CRC o serie): no se usa nada de él.");
		serie_dice("EN PRUEBA: el vigilante está armado. Confirme con «actualiza confirma» antes de %u s o volverá la versión de la tarjeta.",
			   plazo);
	} else if (vuelta) {
		version_texto(v, sizeof v, vuelta_t.a_mayor, vuelta_t.a_menor, vuelta_t.a_parche);
		serie_dice("El núcleo de prueba (%s, serie %u) NO SE CONFIRMÓ: se ha vuelto a la %s de la tarjeta.",
			   v, (u32)vuelta_t.serie_a, HISPA_ARM_VERSION);
	}
	aviso_configura();
	if (de_eslabon) {
		if (!esl_bueno)
			serie_dice("Arrancada por el eslabón, pero su bloque NO VALE: se está EN PRUEBA por si acaso (confirme con «actualiza confirma»).");
		else {
			serie_dice("Arrancada por el primer eslabón (%u) desde la ranura %c (%s)%s.", esl.eslabon_version,
				   ranura_letra(esl.ranura), ranura_archivo[esl.ranura],
				   esl.modo == MODO_PRUEBA ? ": VERSIÓN NUEVA, EN PRUEBA" : esl.modo == MODO_OTRA ? ": LA OTRA COPIA" : "");
			if (esl.modo == MODO_PRUEBA)
				serie_dice("EN PRUEBA: el vigilante está armado. Confirme con «actualiza confirma» antes de %u s o volverá la copia estable.",
					   plazo_mio);
		}
		if (en_prueba)
			plazo = plazo_mio;
		if (actualiza_aviso()) {
			char t[300];
			aviso_frase(t, sizeof t);
			if (actualiza_respaldo()) {
				serie_dice("AVISO: COPIA DE RESPALDO. %s. Suceso %u.", t, esl.suceso);
				diario_apunta("AVISO: la placa está en la COPIA DE RESPALDO.");
			} else {
				serie_dice("AVISO pendiente: %s. Suceso %u.", t, esl.suceso);
				diario_apunta("AVISO pendiente del arranque con dos copias.");
			}
			diario_apunta(t);
			aviso_pon(esl.suceso, t);
		}
	}
	if (!en_caliente && (placa.rsts & 0x20))
		serie_dice("PM_RSTS 0x%x: el último reinicio fue por el vigilante («reinicia» o un núcleo de prueba sin confirmar).",
			   placa.rsts);
	if (sin_funcion)
		serie_dice("Carga por red: NO DISPONIBLE: %s.", sin_funcion);
	else {
		int k = 0;
		char t[96];
		t[0] = 0;
		for (int i = 0; i < N_CLAVES; i++)
			if (hay_clave[i]) {
				huella_texto(h, sizeof h, huellas[i]);
				k += formato(t + k, (int)sizeof t - k, "%s%s %s", k ? ", " : "", nombre_clave[i], h);
			}
		serie_dice("Carga por red firmada: serie %u; claves: %s.", (u32)HISPA_ARM_SERIE, t);
	}
	if (dtb_pisa)	/* S-6: que se sepa AL ARRANCAR */
		serie_dice("AVISO: el árbol de dispositivos (0x%08x, %u octetos) PISA %s.",
			   (u32)dtb_vale, dtb_tam, dtb_pisa);
	if (actualiza_claves_de_pruebas())
		serie_dice("CLAVES DE PRUEBAS: este núcleo es solo para QEMU. NO USAR EN LA PLACA.");
	if (vig_permanente && !vig_armado)
		serie_dice("Vigilante permanente (hispa.vigilante=si): se armará al llegar al bucle principal.");
}

/* ---- Cada segundo, desde el bucle principal ---- */

static void rechaza_y_cierra(const char *f, ...);

void actualiza_segundo(u64 seg)
{
	(void)seg;
	if (rx_fase == RX_CABECERA || rx_fase == RX_IMAGEN) {
		u64 t = red_ms();
		if (t - rx_ultimo_ms >= RX_PARADO_MS)
			rechaza_y_cierra("se ha parado a mitad (%u s sin recibir nada).", RX_PARADO_MS / 1000);
		else if (t - rx_inicio_ms >= RX_TOTAL_MS)
			rechaza_y_cierra("el paquete tarda más de %u s en llegar.", RX_TOTAL_MS / 1000);
	}
	if (en_prueba) {
		u64 lleva = segundos_encendido() - arranque_s;
		if (lleva >= plazo) {
			apunta("EN PRUEBA y sin confirmar en %u s: la placa se reinicia y vuelve la versión de la tarjeta.", plazo);
			remoto_vacia();
			terminal_refresca();
			placa_reinicia();
		}
	}
	/* el permanente de cmdline.txt se arma AQUÍ, ya en el bucle (no durante
	 * el arranque: si el USB tardara más de 16 s en ponerse en marcha, la
	 * placa se quedaría reiniciándose sin llegar nunca) */
	if (vig_permanente && !vig_armado) {
		if (vigilante_particion_cero()) {
			vig_armado = 1;
			apunta("Vigilante permanente (hispa.vigilante=si): armado; si Hispa-ARM se cuelga, la placa se reinicia sola.");
		} else {
			vig_permanente = 0;
			apunta("Vigilante permanente: NO SE ARMA (PM_RSTS 0x%x no queda con la partición a 0).", vigilante_rsts());
		}
	}
	aviso_segundo(seg);
	refresca();	/* K-1: el vigilante, aquí (el bucle principal) */
}

/* ---- Recibir (modo binario) ---- */

int actualiza_binario(void) { return rx_fase != RX_NADA; }

static void rx_acaba(void)
{
	rx_fase = RX_NADA;
	rx_n = 0;
	remoto_toca();
}

/* K-2: en modo binario, cualquier fallo cierra la sesión (lo que el cliente
 * tuviera en camino se leería, si no, como órdenes) */
static void rechaza_y_cierra(const char *f, ...)
{
	char b[200];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	rx_acaba();
	paq_estado = PAQ_NO_HAY;
	remoto_dice("\nRECHAZADO: %s\nNo se ha cambiado nada. Se cierra la sesión.\n", b);
	apunta("Actualización: paquete RECHAZADO: %s", b);
	remoto_echa();
}

void actualiza_sesion_cerrada(void)
{
	if (rx_fase == RX_NADA)
		return;
	rx_acaba();
	paq_estado = PAQ_NO_HAY;
	apunta("Actualización: la sesión se ha cortado a mitad del paquete; se tira lo recibido.");
}

static int busca_clave(const u8 *h)
{
	for (int i = 0; i < N_CLAVES; i++)
		if (hay_clave[i] && iguales(h, huellas[i], 8))
			return i;
	return -1;
}

/* Comprueba el paquete del búfer ENTERO, sin fiarse de nada guardado: la
 * cabecera otra vez, la clave, el SHA-512 de la imagen, el sello y la firma
 * sobre etiqueta + cabecera[0..192) + imagen. Devuelve 0 si es bueno (y
 * rellena *p y *clave) o el motivo (en m). */
static int comprueba_bufer_ref(Paquete *p, int *clave, char *m, int n, u64 serie_ref, u8 *sha)
{
	u8 h[64];
	Sha512 s;
	Sello sello;
	int r = paquete_cabecera(BUFER, serie_ref, p);
	if (r != PAQ_BIEN) {
		paquete_motivo(m, n, r, BUFER, serie_ref, HISPA_ARM_VERSION);
		return 1;
	}
	*clave = busca_clave(p->huella);
	if (*clave < 0) {
		char t[20];
		huella_texto(t, sizeof t, p->huella);
		formato(m, n, "firmado con una clave que esta placa no conoce (huella %s).", t);
		return 1;
	}
	const u8 *imagen = BUFER + PAQ_CABECERA;
	sha512_inicia(&s);
	sha512_mas(&s, imagen, p->tam);
	sha512_fin(&s, h);
	if (!iguales(h, BUFER + PAQ_O_SHA512, 64)) {
		formato(m, n, "ha llegado dañado (el SHA-512 de la imagen no cuadra). Mándelo otra vez.");
		return 2;
	}
	memcpy(sha, h, 64);
	/* A-3: sin caché de datos esto tarda; a mitad (hecho el SHA-512 de la
	 * imagen, falta la firma) se refresca el vigilante. Es código en línea
	 * recta, llamado desde el bucle principal o desde salta(): no rompe K-1. */
	refresca();
	if (!sello_lee(imagen, p->tam, &sello)) {
		formato(m, n, "la imagen no lleva el sello de Hispa-ARM.");
		return 1;
	}
	const char *q = sello_cuadra(&sello, p);
	if (q) {
		formato(m, n, "el sello de la imagen y la cabecera no dicen lo mismo (%s).", q);
		return 1;
	}
	if (sello.protocolo != HISPA_ARM_PROTOCOLO_TRASPASO) {
		formato(m, n, "ese núcleo pide el protocolo de traspaso %u y esta versión solo sabe el %u.",
			sello.protocolo, HISPA_ARM_PROTOCOLO_TRASPASO);
		return 1;
	}
	FirmaTrozo t[3] = {
		{ (const u8 *)PAQ_ETIQUETA, PAQ_ETIQUETA_N },
		{ BUFER, PAQ_FIRMADO },
		{ imagen, p->tam },
	};
	/* la huella solo ELIGE la clave: la firma se comprueba con la pública entera */
	if (!ed25519_comprueba(BUFER + PAQ_O_FIRMA, bloque_claves.publica[*clave], t, 3)) {
		formato(m, n, "la firma no es buena.");
		return 2;
	}
	return 0;
}

static int comprueba_bufer(Paquete *p, int *clave, char *m, int n)
{
	return comprueba_bufer_ref(p, clave, m, n, HISPA_ARM_SERIE, paq_sha);
}

static void freno_sube(void)
{
	fallos_firma++;
	if (fallos_firma >= 3) {	/* S-8: como las claves malas: 5 s, 10, 20… hasta 5 min */
		u32 e = 5u << (fallos_firma - 3 > 6 ? 6 : fallos_firma - 3);
		if (e > 300)
			e = 300;
		frenada_hasta = segundos_encendido() + e;
	}
}

/* lo llegado por la sesión en modo binario: octetos CRUDOS (sin el filtro de
 * telnet: un 0xFF es un 0xFF). Devuelve los gastados (nunca más de lo que
 * falta: el tope va contado, K-6). */
int actualiza_octetos(const u8 *d, int n)
{
	int usados = 0;
	if (n <= 0 || rx_fase == RX_NADA || rx_fase == RX_REMATE)
		return 0;
	rx_ultimo_ms = red_ms();
	if (rx_fase == RX_CABECERA) {
		while (usados < n && rx_n < PAQ_CABECERA)
			BUFER[rx_n++] = d[usados++];
		if (rx_n < PAQ_CABECERA)
			return usados;
		char m[200], h[20], ip[20];
		Paquete p;
		int r = paquete_cabecera(BUFER, HISPA_ARM_SERIE, &p);
		if (r != PAQ_BIEN) {
			paquete_motivo(m, sizeof m, r, BUFER, HISPA_ARM_SERIE, HISPA_ARM_VERSION);
			rechaza_y_cierra("%s", m);
			return usados;
		}
		if (busca_clave(p.huella) < 0) {
			huella_texto(h, sizeof h, p.huella);
			rechaza_y_cierra("firmado con una clave que esta placa no conoce (huella %s).", h);
			return usados;
		}
		paq = p;
		rx_fase = RX_IMAGEN;
		rx_decena = 0;
		/* K-4: esto son datos SIN FIRMAR todavía */
		remoto_dice("CABECERA ACEPTADA (falta comprobar la firma): dice ser %u.%u.%u «%s», serie %u, %u octetos.\n",
			    p.mayor, p.menor, p.parche, p.nombre, (u32)p.serie, p.tam);
		ip_texto(ip, sizeof ip, rx_ip);
		apunta("Actualización: recibiendo de %s un paquete SIN COMPROBAR (dice ser %u.%u.%u, serie %u, %u octetos).",
		       ip, p.mayor, p.menor, p.parche, (u32)p.serie, p.tam);
		return usados;
	}
	/* la imagen: exactamente paq.tam octetos, y nunca más */
	u32 total = PAQ_CABECERA + paq.tam;
	while (usados < n && rx_n < total && rx_n < PAQ_CABECERA + PAQ_IMAGEN_MAX)
		BUFER[rx_n++] = d[usados++];
	u32 hecho = rx_n - PAQ_CABECERA;
	u32 decena = (u32)((u64)hecho * 10 / paq.tam);
	if (decena != rx_decena && decena < 10) {
		rx_decena = decena;
		remoto_dice("VAN %u %%\n", decena * 10);
	}
	if (rx_n >= total)
		rx_fase = RX_REMATE;
	return usados;
}

int actualiza_por_rematar(void) { return rx_fase == RX_REMATE; }

/* con los t octetos justos recibidos: comprobar. Si hay octetos de más (antes
 * o después de comprobar), se cierra la sesión (K-2). */
void actualiza_remata(void)
{
	char m[200], h[20], v[24];
	Paquete p;
	int clave = -1;
	if (rx_fase != RX_REMATE)
		return;
	if (remoto_pendientes() > 0) {
		rechaza_y_cierra("han llegado octetos de más detrás del paquete.");
		return;
	}
	remoto_dice("RECIBIDO; comprobando la firma (unos segundos)...\n");
	refresca();	/* esto es el bucle principal (remoto_sondea): la comprobación tarda */
	u64 t0 = red_ms();
	int r = comprueba_bufer(&p, &clave, m, sizeof m);
	paq_ms = (u32)(red_ms() - t0);
#ifdef PRUEBA_FIRMA_LENTA
	paq_ms += 20000;	/* un núcleo de QEMU que hace como que tarda (A-3) */
#endif
	/* lo que haya llegado mientras se comprobaba */
	if (red.nic) {
		red.nic->sondea();
		tcp_sondea();
	}
	if (remoto_pendientes() > 0) {
		rechaza_y_cierra("han llegado octetos de más detrás del paquete.");
		return;
	}
	rx_acaba();		/* con los t octetos justos: se vuelve a las órdenes */
	if (r) {
		paq_estado = PAQ_NO_HAY;
		if (r == 2)
			freno_sube();
		remoto_dice("RECHAZADO: %s\nNo se ha cambiado nada.\n", m);
		apunta("Actualización: paquete RECHAZADO: %s", m);
		return;
	}
	fallos_firma = 0;
	paq = p;
	paq_clave = clave;
	paq_estado = PAQ_COMPROBADO;
	huella_texto(h, sizeof h, huellas[clave]);
	version_texto(v, sizeof v, p.mayor, p.menor, p.parche);
	remoto_dice("FIRMA BUENA (clave %s %s), comprobada en %u ms: Hispa-ARM %s «%s», serie %u.\n"
		    "Para arrancarla: «actualiza arranca».\n",
		    nombre_clave[clave], h, paq_ms, v, p.nombre, (u32)p.serie);
	hex_texto(m, sizeof m, paq_sha, 8);
	apunta("Actualización: paquete con FIRMA BUENA (clave %s): Hispa-ARM %s, serie %u, %u octetos, SHA-512 %s...",
	       nombre_clave[clave], v, (u32)p.serie, p.tam, m);
}

/* ---- Las órdenes ---- */

static int igual(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

/* K-9: la autocomprobación de la firma, una vez por arranque */
static int autoprueba_hace(void)
{
	if (autoprueba < 0) {
		refresca();	/* una orden: es el bucle principal; tarda */
		u64 t0 = red_ms();
		autoprueba = firma_autoprueba(refresca);	/* A-3: y otro entre sus dos comprobaciones */
		autoprueba_ms = (u32)(red_ms() - t0);
		if (autoprueba != 1)
			apunta("Actualización: la AUTOCOMPROBACIÓN de la firma FALLA (RFC 8032, TEST 1): no se acepta ningún paquete.");
	}
	return autoprueba == 1;
}

static void o_recibe(void)
{
	if (!con_actual->remota) {
		con_dice("«actualiza recibe» solo desde la consola remota, con la clave.");
		return;
	}
	if (sin_funcion) {
		con_dice("No se puede: la carga por red %s.", sin_funcion);
		return;
	}
	if (en_prueba) {	/* K-3 */
		con_dice("No se puede: este núcleo está EN PRUEBA. Confírmelo antes («actualiza confirma»).");
		return;
	}
	u64 s = segundos_encendido();
	if (s < frenada_hasta) {	/* S-8 */
		con_dice("Demasiados paquetes rechazados: espere %u s.", (u32)(frenada_hasta - s));
		return;
	}
	if (rx_fase != RX_NADA) {
		con_dice("Ya se está recibiendo un paquete.");
		return;
	}
	if (!autoprueba_hace()) {
		con_dice("No se puede: la autocomprobación de la firma FALLA en esta placa (RFC 8032, TEST 1).");
		return;
	}
	if (paq_estado == PAQ_COMPROBADO)
		con_dice("Se tira el paquete que había en memoria (serie %u).", (u32)paq.serie);
	paq_estado = PAQ_RECIBIENDO;
	rx_fase = RX_CABECERA;
	rx_n = 0;
	rx_inicio_ms = rx_ultimo_ms = red_ms();
	rx_ip = remoto_ip_num();
	/* lo que hubiera en camino de antes de la orden, fuera; a partir de aquí
	 * la sesión va en binario: octetos crudos, exactamente cabecera + imagen */
	remoto_tira_entrada();
	con_dice("LISTO %u+%u trozos 1024", PAQ_CABECERA, PAQ_IMAGEN_MAX);
}

static void o_comprueba(void)
{
	char m[200], h[20];
	Paquete p;
	int clave = -1;
	if (rx_fase != RX_NADA) {
		con_dice("Se está recibiendo un paquete: espere a que acabe.");
		return;
	}
	if (paq_estado != PAQ_COMPROBADO) {
		con_dice("No hay ningún paquete comprobado en memoria.");
		return;
	}
	refresca();
	u64 t0 = red_ms();
	int r = comprueba_bufer(&p, &clave, m, sizeof m);
	if (r) {
		paq_estado = PAQ_NO_HAY;
		con_dice("RECHAZADO: %s Se tira el paquete.", m);
		return;
	}
	huella_texto(h, sizeof h, huellas[clave]);
	con_dice("FIRMA BUENA (clave %s %s), comprobada en %u ms: Hispa-ARM %u.%u.%u, serie %u.",
		 nombre_clave[clave], h, (u32)(red_ms() - t0), p.mayor, p.menor, p.parche, (u32)p.serie);
}

static void o_olvida(void)
{
	if (rx_fase != RX_NADA) {
		con_dice("Se está recibiendo un paquete: no se puede tirar a mitad.");
		return;
	}
	if (paq_estado == PAQ_NO_HAY) {
		con_dice("No hay ningún paquete en memoria.");
		return;
	}
	paq_estado = PAQ_NO_HAY;
	con_dice("Paquete tirado. No se ha cambiado nada.");
}

static void o_confirma(void)
{
	char v[24];
	if (!en_prueba && !en_caliente && de_eslabon && esl_bueno && esl.modo == MODO_OTRA) {
		/* G-1: la estable estaba rota y el eslabón arrancó la otra. Confirmar
		 * es decir «esta se queda»: pasa a ser la estable (si está sana en la
		 * tarjeta) y la rota queda libre para la próxima «guarda» */
		char m[200];
		if (tarjeta_adopta(esl.ranura, m, sizeof m)) {
			con_dice("La ranura %c (la que ha arrancado) pasa a ser la copia ESTABLE de la tarjeta; la otra queda para la próxima «guarda».",
				 ranura_letra(esl.ranura));
			esl.aviso = AV_NADA;
			esl.modo = MODO_NORMAL;
			aviso_resuelto();
		} else
			con_dice("OJO: NO SE HA PODIDO APUNTAR EN LA TARJETA (%s).", m);
		return;
	}
	if (!en_prueba) {
		con_dice("Este núcleo no está en prueba: no hay nada que confirmar.");
		return;
	}
	en_prueba = 0;
	if (!vig_permanente) {
		if (vigilante_para() && !vigilante_armado_de_verdad())
			vig_armado = 0;
		else	/* no se pudo parar: no dejar de refrescarlo */
			con_dice("OJO: el vigilante no se deja parar (PM_RSTC): se sigue refrescando.");
	}
	memset((void *)(usize)MAPA_TRASPASO, 0, TRASPASO_LARGO);	/* ya no «vuelve de una prueba» */
	con_dice("Arranque bueno confirmado: Hispa-ARM %s (serie %u) se queda y se para el vigilante%s.",
		 HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE, vig_permanente ? " de la prueba (el permanente sigue)" : "");
	if (de_eslabon) {
		/* (etapa 2) arrancada de la tarjeta en prueba: pasa a ser la ESTABLE
		 * (una escritura del sector de estado) */
		char m[200];
		if (esl_bueno && tarjeta_confirma(esl.ranura, m, sizeof m)) {
			con_dice("La ranura %c pasa a ser la copia ESTABLE de la tarjeta.", ranura_letra(esl.ranura));
			esl.aviso = AV_NADA;
			esl.modo = MODO_NORMAL;
			aviso_resuelto();
		} else
			con_dice("OJO: NO SE HA PODIDO APUNTAR EN LA TARJETA (%s): al reiniciar volverá la copia estable anterior.",
				 esl_bueno ? m : "el bloque del eslabón no valía");
	} else if (traspaso_bueno) {
		version_texto(v, sizeof v, tras.de_mayor, tras.de_menor, tras.de_parche);
		con_dice("Hasta el próximo apagado o reinicio: la tarjeta sigue con la %s.", v);
	} else
		con_dice("Hasta el próximo apagado o reinicio: la tarjeta sigue con su versión.");
	char b[120];
	formato(b, sizeof b, "Actualización: arranque de Hispa-ARM %s (serie %u) CONFIRMADO desde %s.",
		HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE, con_actual->remota ? "la consola remota" : "la consola de la placa");
	if (con_actual->remota)
		apunta("%s", b);
	else
		diario_apunta(b);
}


/* (etapa 2) «actualiza guarda»: que la versión cargada en caliente SE QUEDE.
 * Solo desde la remota, solo un núcleo cargado en caliente y ya CONFIRMADO,
 * y solo si en memoria sigue SU paquete con firma buena (el mismo código que
 * está corriendo). Se escribe en la ranura que NO es la estable (tarjeta.c)
 * y queda «por probar»: el eslabón la arrancará en prueba al reiniciar. */
static void o_guarda(void)
{
	char m[220], h[20];
	Paquete p;
	int clave = -1;
	u8 sha[64];
	if (!con_actual->remota) {
		con_dice("«actualiza guarda» solo desde la consola remota, con la clave.");
		return;
	}
	if (sin_funcion) {
		con_dice("No se puede: la carga por red %s.", sin_funcion);
		return;
	}
	if (!en_caliente) {
		con_dice("No hay nada que guardar: este núcleo ha arrancado de la tarjeta.");
		return;
	}
	if (en_prueba) {
		con_dice("No se guarda: este núcleo está EN PRUEBA. Confírmelo antes («actualiza confirma»).");
		return;
	}
	if (rx_fase != RX_NADA) {
		con_dice("Se está recibiendo un paquete: espere a que acabe.");
		return;
	}
	if (guardada >= 0) {
		con_dice("Ya está guardada en la ranura %c de la tarjeta.", ranura_letra(guardada));
		return;
	}
	if (!autoprueba_hace()) {
		con_dice("No se puede: la autocomprobación de la firma FALLA en esta placa (RFC 8032, TEST 1).");
		return;
	}
	refresca();
	if (comprueba_bufer_ref(&p, &clave, m, sizeof m, HISPA_ARM_SERIE - 1, sha)) {
		con_dice("No se guarda: el paquete de este núcleo ya no está bien en memoria: %s", m);
		return;
	}
	usize codigo = (usize)(__datos_inicio - _start);
	if (p.serie != HISPA_ARM_SERIE || p.mayor != HISPA_ARM_MAYOR || p.menor != HISPA_ARM_MENOR ||
	    p.parche != HISPA_ARM_PARCHE || codigo > p.tam ||
	    !iguales(BUFER + PAQ_CABECERA, (const void *)(usize)MAPA_NUCLEO, codigo)) {
		con_dice("No se guarda: el paquete que hay en memoria (serie %u) no es el código que está en marcha.", (u32)p.serie);
		return;
	}
	huella_texto(h, sizeof h, huellas[clave]);
	con_dice("Paquete de este núcleo: FIRMA BUENA (clave %s %s) y es el código en marcha. Guardando en la tarjeta...",
		 nombre_clave[clave], h);
	remoto_vacia();
	int ranura;
	u64 t0 = red_ms();
	int ok = tarjeta_guarda(BUFER, PAQ_CABECERA + p.tam, refresca, m, sizeof m, &ranura);
	u32 ms = (u32)(red_ms() - t0);
	if (!ok) {
		con_dice("NO GUARDADA: %s. La copia estable de la tarjeta no se ha tocado.", m);
		apunta("Actualización: NO se ha podido guardar Hispa-ARM %s (serie %u) en la tarjeta: %s", HISPA_ARM_VERSION,
		       (u32)HISPA_ARM_SERIE, m);
		return;
	}
	guardada = ranura;
	con_dice("GUARDADA en la ranura %c (%s), releída y comparada con el paquete firmado (SHA-512), en %u ms.",
		 ranura_letra(ranura), ranura_archivo[ranura], ms);
	con_dice("Al próximo arranque el eslabón la arrancará EN PRUEBA: confírmela entonces con «actualiza confirma»;");
	con_dice("si no se confirma, se cuelga o está estropeada, arrancará sola la copia estable (y avisará).");
	apunta("Actualización: Hispa-ARM %s (serie %u) GUARDADA en la ranura %c de la tarjeta (por probar al reiniciar).",
	       HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE, ranura_letra(ranura));
}

static void o_aviso(int narg, char **arg)
{
	char m[200];
	if (narg >= 3 && igual(arg[2], "visto")) {
		if (!con_actual->remota) {
			con_dice("«actualiza aviso visto» solo desde la consola remota.");
			return;
		}
		if (!tarjeta_aviso_visto(m, sizeof m)) {
			con_dice("No se puede quitar el aviso de la tarjeta: %s.", m);
			return;
		}
		esl.aviso = AV_NADA;
		aviso_resuelto();
		con_dice("Aviso quitado de la tarjeta: el vigía deja de recibirlo.");
		return;
	}
	aviso_dice();
	aviso_estado();
}

static void salta(u32 ip) __attribute__((noreturn));

static void o_arranca(void)
{
	char v[24];
	if (!con_actual->remota) {
		con_dice("«actualiza arranca» solo desde la consola remota, con la clave.");
		return;
	}
	if (sin_funcion) {
		con_dice("No se puede: la carga por red %s.", sin_funcion);
		return;
	}
	if (en_prueba) {	/* K-3 */
		con_dice("No se puede: este núcleo está EN PRUEBA. Confírmelo antes («actualiza confirma»).");
		return;
	}
	if (rx_fase != RX_NADA || paq_estado != PAQ_COMPROBADO) {
		con_dice("No hay ningún paquete con FIRMA BUENA en memoria («actualiza recibe» primero).");
		return;
	}
	/* A-3: en salta() la comprobación se repite con todo parado y, luego, el
	 * núcleo nuevo tiene ~16 s para llegar a su primer refresco. Si aquí
	 * tardó más de 10 s, no se salta: mejor quedarse que reiniciar a mitad. */
	if (paq_ms > PAQ_MS_MAXIMO) {
		con_dice("No se salta: comprobar el paquete tardó %u ms (más de %u): con el vigilante armado no hay margen para comprobarlo otra vez.",
			 paq_ms, PAQ_MS_MAXIMO);
		return;
	}
	/* A-6: el trampolín copia la imagen SIN mantenimiento de la caché de
	 * datos, porque hoy no hay ni MMU ni caché de datos. Si un día se
	 * encienden y no se cambia el trampolín, no se salta. */
	if (sctlr_el1() & (SCTLR_M | SCTLR_C)) {
		con_dice("No se salta: la MMU o la caché de datos están encendidas (SCTLR_EL1 0x%x) y el salto no sabe vaciarla.",
			 (u32)sctlr_el1());
		return;
	}
	/* K-10: los bits de partición de PM_RSTS, a 0 (si no, el firmware podría
	 * arrancar de otra partición o quedarse parado). Antes de parar nada. */
	if (!vigilante_particion_cero()) {
		con_dice("No se salta: PM_RSTS (0x%x) no queda con la partición a 0.", vigilante_rsts());
		return;
	}
	version_texto(v, sizeof v, paq.mayor, paq.menor, paq.parche);
	con_dice("Arrancando Hispa-ARM %s (serie %u) en caliente. Se corta esta sesión.", v, (u32)paq.serie);
	con_dice("Si no se confirma con «actualiza confirma» en %u s, vuelve la %s de la tarjeta.",
		 plazo_mio, HISPA_ARM_VERSION);
	u32 ip = remoto_ip_num();
	apunta("Actualización: se arranca en caliente Hispa-ARM %s (serie %u); vigilante armado, %u s para confirmar.",
	       v, (u32)paq.serie, plazo_mio);
	remoto_despide();
	terminal_refresca();
	salta(ip);
}

/* El salto (apartado 4.2 del diseño). No vuelve: o entra el núcleo nuevo o
 * se reinicia la placa (y arranca la versión de la tarjeta). */
static void salta(u32 ip)
{
	char m[200];
	Paquete p;
	int clave = -1;
	refresca();		/* K-1: si el vigilante permanente está armado, antes de parar */
	serie_espera_vacia();

	/* 2. parar todo lo que puede escribir en memoria por su cuenta */
	irq_cierra();
	reloj_para();
	irq_desde_cero();
	const char *mal = dwc2_para_del_todo();		/* K-5 */
	if (mal) {
		serie_dice("NO SE SALTA: el USB no se para (%s). Se reinicia la placa: vuelve la versión de la tarjeta.", mal);
		placa_reinicia();
	}

	/* 3. con todo parado, comprobar el búfer OTRA VEZ, entero. A-3: con el
	 * vigilante permanente armado, se refresca justo antes (parar el USB ya
	 * gastó su parte) y otra vez a mitad de la comprobación. */
	refresca();
	if (comprueba_bufer(&p, &clave, m, sizeof m)) {
		serie_dice("NO SE SALTA: al comprobarlo otra vez, RECHAZADO: %s Se reinicia la placa.", m);
		placa_reinicia();
	}
	/* K-6: lo mismo que mirará el trampolín */
	if ((u64)MAPA_NUCLEO + p.memoria > MAPA_NUCLEO_FIN || p.tam > p.memoria || p.tam > PAQ_IMAGEN_MAX) {
		serie_dice("NO SE SALTA: el núcleo no cabe en su zona. Se reinicia la placa.");
		placa_reinicia();
	}

	/* 4. el vigilante, armado al máximo (~16 s) */
	if (!vigilante_particion_cero()) {
		serie_dice("NO SE SALTA: PM_RSTS no queda con la partición a 0. Se reinicia la placa.");
		placa_reinicia();
	}
	vig_armado = 1;
	vigilante_arma();

	/* 5. el bloque de traspaso */
	Traspaso t;
	memset(&t, 0, sizeof t);
	t.serie_de = HISPA_ARM_SERIE;
	t.de_mayor = HISPA_ARM_MAYOR;
	t.de_menor = HISPA_ARM_MENOR;
	t.de_parche = HISPA_ARM_PARCHE;
	t.serie_a = p.serie;
	t.a_mayor = p.mayor;
	t.a_menor = p.menor;
	t.a_parche = p.parche;
	t.ip = ip;
	t.plazo = plazo_mio;
	t.dtb = dtb_vale;
	t.dtb_tam = dtb_vale ? dtb_tam : 0;
	t.en_prueba = 1;
	traspaso_escribe((u8 *)(usize)MAPA_TRASPASO, &t);

	/* 6. el trampolín, a su sitio, y a él */
	usize largo_t = (usize)(trampolin_fin - trampolin);
	memcpy((void *)(usize)MAPA_TRAMPOLIN, trampolin, largo_t);
	serie_dice("Todo parado, comprobado otra vez y el vigilante armado: salto al núcleo nuevo (serie %u).", (u32)p.serie);
	serie_espera_vacia();
	barrera();
	__asm__ volatile("ic iallu; dsb ish; isb" ::: "memory");
	void (*salto)(u64, u64, u64, u64, u64, u64, u64) =
		(void (*)(u64, u64, u64, u64, u64, u64, u64))(usize)MAPA_TRAMPOLIN;
	salto(MAPA_BUFER + PAQ_CABECERA, MAPA_NUCLEO, p.tam, p.memoria, dtb_vale, TRASPASO_MAGIA, MAPA_TRASPASO);
	for (;;)
		espera_evento();	/* no se llega: el vigilante */
}

static void o_estado(void)
{
	char v[24], h[20], ip[20];
	u32 q;
	if (en_caliente && traspaso_bueno) {
		version_texto(v, sizeof v, tras.de_mayor, tras.de_menor, tras.de_parche);
		ip_texto(ip, sizeof ip, tras.ip);
		con_dice("Hispa-ARM %s, serie %u: arrancada EN CALIENTE desde la %s (serie %u), pedido por %s.",
			 HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE, v, (u32)tras.serie_de, ip);
	} else if (en_caliente)
		con_dice("Hispa-ARM %s, serie %u: arrancada EN CALIENTE (el bloque de traspaso no valía).",
			 HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE);
	else if (de_eslabon && esl_bueno)
		con_dice("Hispa-ARM %s, serie %u: arrancada de la tarjeta por el eslabón, ranura %c (%s)%s.", HISPA_ARM_VERSION,
			 (u32)HISPA_ARM_SERIE, ranura_letra(esl.ranura), ranura_archivo[esl.ranura],
			 esl.modo == MODO_PRUEBA ? ", versión nueva" : esl.modo == MODO_OTRA ? ", LA OTRA COPIA" : "");
	else if (de_eslabon)
		con_dice("Hispa-ARM %s, serie %u: arrancada de la tarjeta por el eslabón (su bloque no valía).",
			 HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE);
	else
		con_dice("Hispa-ARM %s, serie %u: arrancada de la tarjeta.", HISPA_ARM_VERSION, (u32)HISPA_ARM_SERIE);
	aviso_dice();
	if (de_eslabon)
		aviso_estado();
	if (guardada >= 0)
		con_dice("Guardada en la ranura %c de la tarjeta: se probará al próximo arranque.", ranura_letra(guardada));
	if (actualiza_en_prueba(&q))
		con_dice("EN PRUEBA: confirme con «actualiza confirma» antes de %u min %02u s o volverá la %s.",
			 q / 60, q % 60, de_eslabon ? "copia estable" : "versión de la tarjeta");
	else if (en_caliente && guardada < 0)
		con_dice("Arranque confirmado: se queda hasta el próximo apagado o reinicio (la tarjeta no ha cambiado).");
	if (vuelta) {
		version_texto(v, sizeof v, vuelta_t.a_mayor, vuelta_t.a_menor, vuelta_t.a_parche);
		con_dice("El núcleo de prueba (%s, serie %u) no se confirmó: se ha vuelto a la %s de la tarjeta.",
			 v, (u32)vuelta_t.serie_a, HISPA_ARM_VERSION);
	}
	if (sin_funcion)
		con_dice("Carga por red: NO DISPONIBLE: %s.", sin_funcion);
	else
		con_dice("Carga por red: disponible (solo paquetes firmados de serie mayor que %u; «actualiza recibe» y «arranca», solo desde la remota).",
			 (u32)HISPA_ARM_SERIE);
	for (int i = 0; i < N_CLAVES; i++) {
		if (hay_clave[i]) {
			huella_texto(h, sizeof h, huellas[i]);
			con_dice("Clave de firma %s: huella %s.", nombre_clave[i], h);
		} else
			con_dice("Clave de firma %s: no hay.", nombre_clave[i]);
	}
	if (actualiza_claves_de_pruebas())
		con_dice("CLAVES DE PRUEBAS: este núcleo es solo para QEMU. NO USAR EN LA PLACA.");
	if (autoprueba < 0)
		con_dice("Autocomprobación de la firma (RFC 8032, TEST 1): sin hacer (se hace al primer «actualiza recibe»).");
	else
		con_dice("Autocomprobación de la firma (RFC 8032, TEST 1): %s (%u ms).", autoprueba ? "buena" : "FALLA", autoprueba_ms);
	if (rx_fase != RX_NADA)
		con_dice("Paquete: recibiendo (%u octetos).", rx_n);
	else if (paq_estado == PAQ_COMPROBADO) {
		char sh[20];
		hex_texto(sh, sizeof sh, paq_sha, 8);
		version_texto(v, sizeof v, paq.mayor, paq.menor, paq.parche);
		con_dice("Paquete en memoria: Hispa-ARM %s «%s», serie %u, %u octetos, SHA-512 %s...: FIRMA BUENA (clave %s, %u ms).",
			 v, paq.nombre, (u32)paq.serie, paq.tam, sh, nombre_clave[paq_clave], paq_ms);
	} else
		con_dice("Paquete en memoria: ninguno.");
	u64 s = segundos_encendido();
	if (s < frenada_hasta)
		con_dice("Frenada %u s por paquetes rechazados (%u seguidos).", (u32)(frenada_hasta - s), fallos_firma);
	con_dice("Vigilante: %s; PM_RSTS 0x%x%s.",
		 !vig_armado ? "parado" : en_prueba ? "ARMADO (en prueba)" : "armado (permanente)",
		 vigilante_rsts(), (placa.rsts & 0x20) ? " (al arrancar decía: reinicio por el vigilante)" : "");
	if (dtb_vale)
		con_dice("Árbol de dispositivos: 0x%08x, %u octetos: %s%s.", (u32)dtb_vale, dtb_tam,
			 dtb_pisa ? "PISA " : "no pisa el mapa de la carga", dtb_pisa ? dtb_pisa : "");
	else
		con_dice("Árbol de dispositivos: no hay (o no vale).");
	con_dice("Plazo para confirmar lo que arranque esta versión: %u s (hispa.prueba=). Protocolo de traspaso: %u.",
		 plazo_mio, HISPA_ARM_PROTOCOLO_TRASPASO);
}

void actualiza_orden(int narg, char **arg)
{
	if (narg < 2) {
		o_estado();
		return;
	}
	const char *q = arg[1];
	if (igual(q, "recibe"))
		o_recibe();
	else if (igual(q, "comprueba"))
		o_comprueba();
	else if (igual(q, "arranca"))
		o_arranca();
	else if (igual(q, "confirma"))
		o_confirma();
	else if (igual(q, "olvida"))
		o_olvida();
	else if (igual(q, "estado"))
		o_estado();
	else if (igual(q, "guarda"))
		o_guarda();
	else if (igual(q, "aviso"))
		o_aviso(narg, arg);
	else {
		con_dice("Escriba «actualiza» (el estado), «actualiza comprueba», «actualiza confirma» o");
		con_dice("«actualiza olvida», «actualiza aviso»; «actualiza recibe», «arranca», «guarda» y");
		con_dice("«aviso visto» son solo para la consola remota (los usa hispa_remoto.py --actualiza FICHERO).");
	}
}

/* «vigilante [sí|no]»: el vigilante permanente (apagado por omisión en la 0.0.7) */
void actualiza_vigilante_orden(int narg, char **arg)
{
	if (narg > 1) {
		const char *q = arg[1];
		if (igual(q, "si") || igual(q, "sí") || igual(q, "enciende")) {
			if (!vigilante_particion_cero()) {
				con_dice("No se arma: PM_RSTS (0x%x) no queda con la partición a 0.", vigilante_rsts());
				return;
			}
			vig_permanente = 1;
			vig_armado = 1;
			refresca();	/* una orden: es el bucle principal */
		} else if (igual(q, "no") || igual(q, "apaga")) {
			vig_permanente = 0;
			if (en_prueba)
				con_dice("El permanente queda apagado, pero este núcleo está EN PRUEBA: el vigilante sigue armado hasta «actualiza confirma».");
			else {
				vig_armado = 0;
				if (!vigilante_para() || vigilante_armado_de_verdad()) {
					vig_armado = 1;
					con_dice("OJO: el vigilante no se deja parar (PM_RSTC): se sigue refrescando.");
				}
			}
		} else {
			con_dice("Escriba «vigilante», «vigilante sí» o «vigilante no».");
			return;
		}
	}
	con_dice("Vigilante (PM_WDOG, ~16 s): %s. Refrescos desde que arrancó este núcleo: %u.",
		 !vig_armado ? "parado" : en_prueba ? "ARMADO (núcleo en prueba)" : "armado (permanente)", vig_refrescos);
	if (!vig_armado)
		con_dice("Con «vigilante sí» (o hispa.vigilante=si en cmdline.txt), si Hispa-ARM se cuelga la placa se reinicia sola.");
}

/* «apaga» (K-10): con el vigilante armado la placa se volvería a encender sola */
void actualiza_antes_de_parar(void)
{
	if (vig_armado || en_prueba) {
		vig_armado = 0;
		vig_permanente = 0;
		en_prueba = 0;
		int bien = vigilante_para() && !vigilante_armado_de_verdad();
		serie_dice("Vigilante: %s antes de parar.", bien ? "parado" : "NO SE DEJA PARAR (la placa se reiniciará sola)");
	}
}
