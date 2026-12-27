/* ordenes.c - el intérprete de órdenes de la consola de Hispa-ARM (etapa 1).
 * Los nombres van en español; se aceptan con o sin tildes y en mayúsculas o
 * minúsculas («Versión», «version», «VERSION»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"
#include "red.h"
#include "usb.h"
#include "actualiza.h"
#include "ranuras.h"

typedef struct {
	const char *nombre;	/* en minúsculas y sin tildes: con lo que se compara */
	const char *uso;	/* cómo se escribe (con sus tildes) */
	const char *que;
	void (*hace)(int narg, char **arg);
} Orden;

#define ORDEN(f) static void f(int narg, char **arg)
ORDEN(o_ayuda); ORDEN(o_placa); ORDEN(o_memoria); ORDEN(o_hora);
ORDEN(o_temperatura); ORDEN(o_frecuencia); ORDEN(o_pantalla); ORDEN(o_led);
ORDEN(o_eco); ORDEN(o_limpia); ORDEN(o_version); ORDEN(o_reinicia); ORDEN(o_apaga);
ORDEN(o_red); ORDEN(o_ping); ORDEN(o_usb); ORDEN(o_salir);
ORDEN(o_mensaje); ORDEN(o_mensajes); ORDEN(o_diario);
ORDEN(o_actualiza); ORDEN(o_vigilante); ORDEN(o_tarjeta); ORDEN(o_ver);

static const Orden ordenes[] = {
	{ "ayuda", "ayuda", "esta lista", o_ayuda },
	{ "placa", "placa", "el modelo, el procesador, el firmware y la serie", o_placa },
	{ "memoria", "memoria", "cuánta hay y qué ocupa Hispa-ARM", o_memoria },
	{ "hora", "hora", "cuánto hace que se encendió", o_hora },
	{ "temperatura", "temperatura", "la de la CPU y la alimentación", o_temperatura },
	{ "frecuencia", "frecuencia [máxima|mínima]", "la del ARM; o la pone", o_frecuencia },
	{ "pantalla", "pantalla", "la resolución, la señal HDMI y el monitor", o_pantalla },
	{ "led", "led [enciende|apaga|parpadea]", "el LED verde", o_led },
	{ "red", "red [completa]", "la red: IP, MAC, cable, puerta, paquetes", o_red },
	{ "ping", "ping <IP> [veces]", "manda un ping a una dirección", o_ping },
	{ "usb", "usb", "los aparatos USB", o_usb },
	{ "tarjeta", "tarjeta", "la micro-SD: su FAT, los archivos y las dos copias", o_tarjeta },
	{ "ver", "ver <archivo>", "un archivo de texto de la tarjeta (config.txt…)", o_ver },
	{ "mensaje", "mensaje <texto>", "a la otra consola (pantalla <-> red); también «msg»", o_mensaje },
	{ "mensajes", "mensajes", "los últimos mensajes, de las dos partes", o_mensajes },
	{ "diario", "diario [N]", "lo último de la consola de la pantalla (30 líneas)", o_diario },
	{ "eco", "eco <texto>", "repite el texto y sus letras (probar el teclado)", o_eco },
	{ "limpia", "limpia", "limpia la pantalla (también Ctrl+L)", o_limpia },
	{ "version", "versión", "la versión de Hispa-ARM", o_version },
	{ "actualiza", "actualiza [confirma|...]", "la carga por red firmada: el estado; confirmar", o_actualiza },
	{ "vigilante", "vigilante [sí|no]", "que la placa se reinicie sola si se cuelga", o_vigilante },
	{ "reinicia", "reinicia", "reinicia la placa", o_reinicia },
	{ "apaga", "apaga", "para Hispa-ARM para desenchufar", o_apaga },
	{ "salir", "salir", "acaba la consola remota (también Ctrl+D)", o_salir },
};
static const int n_ordenes = sizeof ordenes / sizeof ordenes[0];

/* minúsculas y sin tildes, sobre la misma cadena (UTF-8: á é í ó ú ü y sus
 * mayúsculas pasan a la letra sola; Ñ pasa a ñ) */
static void normaliza(char *s)
{
	char *d = s;
	while (*s) {
		u8 c = (u8)*s;
		if (c >= 'A' && c <= 'Z') {
			*d++ = (char)(c + 32);
			s++;
		} else if (c == 0xC3 && s[1]) {
			u8 c2 = (u8)s[1];
			char q = 0;
			switch (c2) {
			case 0xA1: case 0x81: q = 'a'; break;
			case 0xA9: case 0x89: q = 'e'; break;
			case 0xAD: case 0x8D: q = 'i'; break;
			case 0xB3: case 0x93: q = 'o'; break;
			case 0xBA: case 0x9A: case 0xBC: case 0x9C: q = 'u'; break;
			default: break;
			}
			if (q) {
				*d++ = q;
			} else {
				*d++ = (char)c;
				*d++ = (char)(c2 == 0x91 ? 0xB1 : c2);	/* Ñ -> ñ */
			}
			s += 2;
		} else
			*d++ = *s++;
	}
	*d = 0;
}

static int igual(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

static void duracion(char *b, int n, u64 s)
{
	u64 d = s / 86400, h = (s / 3600) % 24, m = (s / 60) % 60;
	if (d)
		formato(b, n, "%lu días, %02lu:%02lu:%02lu", d, h, m, s % 60);
	else
		formato(b, n, "%02lu:%02lu:%02lu", h, m, s % 60);
}

/* ---- Las órdenes ---- */

static void o_ayuda(int narg, char **arg)
{
	(void)narg; (void)arg;
	con_dice("Órdenes de Hispa-ARM %s (se pueden escribir con o sin tildes):", HISPA_ARM_VERSION);
	for (int i = 0; i < n_ordenes; i++)
		con_dice("  %-24s %s", ordenes[i].uso, ordenes[i].que);
	con_dice("Teclas: flechas izquierda/derecha para moverse, arriba/abajo para las");
	con_dice("órdenes de antes, retroceso y Supr para borrar, Tab para completar.");
}

static void o_version(int narg, char **arg)
{
	(void)narg; (void)arg;
	char b[96];
	con_dice("Hispa-ARM %s «de pruebas» (%s), de la familia Hispa-DOS.", HISPA_ARM_VERSION, HISPA_ARM_ETAPA);
	actualiza_linea(b, sizeof b);
	con_dice("Versión %s.", b);
	con_dice("Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.");
}

static void o_placa(int narg, char **arg)
{
	(void)narg; (void)arg;
	u64 midr;
	__asm__ volatile("mrs %0, midr_el1" : "=r"(midr));
	con_dice("Placa:        %s", placa.nombre);
	if (placa.detalle[0])
		con_dice("              %s", placa.detalle);
	con_dice("Procesador:   %s, 4 x Cortex-A53 (MIDR 0x%08x)", placa.cpu, (u32)midr);
	con_dice("Nivel:        entró en EL%d; trabaja en EL1 el núcleo 0 (los otros 3 esperan)",
		   placa.nivel_entrada);
	if (placa.serie_lo || placa.serie_hi)
		con_dice("N.º de serie: ············%04X (solo los 4 últimos)", placa.serie_lo & 0xFFFF);
	con_dice("Firmware:     versión %u (0x%08x)", placa.firmware, placa.firmware);
	con_dice("Serie:        %s, 115200 8N1; se lee de la %s", serie_patas(), serie_consola());
}

static void o_memoria(int narg, char **arg)
{
	(void)narg; (void)arg;
	u32 ini = (u32)(usize)_start, fin = (u32)(usize)__pila_cima;
	con_dice("Memoria del ARM: %u MiB (de 0x%08x a 0x%08x)", placa.arm_tam >> 20,
		   placa.arm_base, placa.arm_base + placa.arm_tam);
	con_dice("Memoria de la GPU: %u MiB (desde 0x%08x)", placa.gpu_tam >> 20, placa.gpu_base);
	con_dice("Hispa-ARM ocupa %u KiB (de 0x%08x a 0x%08x, con 64 KiB de pila);",
		   (fin - ini + 1023) / 1024, ini, fin);
	con_dice("  el resto, %u MiB, está libre (sin MMU todavía: la etapa 3).",
		   (placa.arm_base + placa.arm_tam - fin) >> 20);
	if (pant.pix)
		con_dice("Pantalla: %u KiB en 0x%08x (en la memoria de la GPU).",
			   pant.paso * 4 * pant.alto / 1024, pantalla_direccion());
}

static void o_hora(int narg, char **arg)
{
	(void)narg; (void)arg;
	char b[48];
	u64 s = segundos_encendido();
	duracion(b, sizeof b, s);
	con_dice("Encendido hace %s (%lu s); %lu interrupciones del temporizador.", b, s, tics);
	con_dice("La Pi no tiene reloj con pila: la hora del día llegará con la red (SNTP, más adelante).");
}

static void o_temperatura(int narg, char **arg)
{
	(void)narg; (void)arg;
	char t[24], m[24];
	u32 mala;
	placa_vivo();
	grados(t, sizeof t, vivo.temp);
	grados(m, sizeof m, vivo.temp_max);
	con_dice("Temperatura de la CPU: %s (el firmware la frena a %s).", t, m);
	con_dice("Hispa-ARM baja el ARM a la mínima a %u °C y lo sube otra vez por debajo de %u °C.",
		   CALOR_FRENA / 1000, CALOR_SUELTA / 1000);
	con_dice("Alimentación: %s (0x%05x).", alimentacion(&mala), vivo.aviso);
}

static void o_frecuencia(int narg, char **arg)
{
	char a[24], mi[24], ma[24], me[24];
	if (narg > 1) {
		const char *p = arg[1];
		if (igual(p, "maxima") || igual(p, "max") || igual(p, "alta"))
			frecuencia_modo(FREC_MAXIMA);
		else if (igual(p, "minima") || igual(p, "min") || igual(p, "baja"))
			frecuencia_modo(FREC_MINIMA);
		else {
			con_dice("Escriba «frecuencia», «frecuencia máxima» o «frecuencia mínima».");
			return;
		}
		espera_us(20000);
	}
	placa_vivo();
	megahercios(a, sizeof a, vivo.arm);
	megahercios(mi, sizeof mi, vivo.arm_min);
	megahercios(ma, sizeof ma, vivo.arm_max);
	megahercios(me, sizeof me, vivo.arm_medida);
	con_dice("Frecuencia del ARM: %s (medida %s; mínima %s, máxima %s).", a, me, mi, ma);
	if (frec_modo == FREC_MINIMA)
		con_dice("Puesta a la mínima («frecuencia máxima» para subirla).");
	else if (frec_frenada)
		con_dice("Bajada a la mínima por el calor: vuelve sola a la máxima por debajo de %u °C.",
			   CALOR_SUELTA / 1000);
	else
		con_dice("Puesta a la máxima, vigilando la temperatura («frecuencia mínima» para bajarla).");
}

static void o_pantalla(int narg, char **arg)
{
	(void)narg; (void)arg;
	if (pant.pix)
		con_dice("Pantalla: %u x %u, 32 bits por punto (%s), paso %u octetos, en 0x%08x.",
			   pant.ancho, pant.alto, pant.rgb ? "RGB" : "BGR", pant.paso * 4,
			   pantalla_direccion());
	else
		con_dice("Pantalla: la GPU no ha dado framebuffer (¿HDMI sin conectar?).");
	con_dice("Tamaño elegido: %u x %u (%s).", monitor.fb_ancho, monitor.fb_alto, monitor.origen);
	if (monitor.senal_ancho)
		con_dice("Señal HDMI (la que eligió el firmware al arrancar): %u x %u.",
			   monitor.senal_ancho, monitor.senal_alto);
	else
		con_dice("Señal HDMI: el firmware no la dice.");
	if (monitor.hay_edid) {
		con_dice("Monitor (su EDID): %s%s%s%s, la suya es %u x %u a %u Hz.",
			   monitor.fabricante, monitor.nombre[0] ? " «" : "",
			   monitor.nombre, monitor.nombre[0] ? "»" : "",
			   monitor.ancho, monitor.alto, monitor.hz);
	} else
		con_dice("Monitor: el firmware no ha dado su EDID (no lo leyó o no lo dice).");
	if (monitor.distinta) {
		con_dice("La señal no es la del monitor. Para usar la suya, en config.txt de la");
		con_dice("tarjeta quite la # de estas tres líneas y deje así la última:");
		con_dice("  hdmi_group=2");
		con_dice("  hdmi_mode=87");
		con_dice("  hdmi_cvt=%u %u %u", monitor.ancho, monitor.alto, monitor.hz ? monitor.hz : 60);
	} else if (!monitor.hay_edid && monitor.senal_ancho == 640)
		con_dice("640 x 480 es la salida segura: mire en el LEEME cómo poner la del monitor.");
}

static void o_led(int narg, char **arg)
{
	static const char *const modos[] = { "parpadea (una vez por segundo)", "encendido", "apagado" };
	if (narg > 1) {
		const char *p = arg[1];
		if (igual(p, "enciende") || igual(p, "encendido") || igual(p, "si"))
			led_modo(LED_ENCENDIDO);
		else if (igual(p, "apaga") || igual(p, "apagado") || igual(p, "no"))
			led_modo(LED_APAGADO);
		else if (igual(p, "parpadea"))
			led_modo(LED_PARPADEA);
		else {
			con_dice("Escriba «led», «led enciende», «led apaga» o «led parpadea».");
			return;
		}
	}
	con_dice("LED verde de actividad: %s.", modos[led_modo_actual()]);
}

static void o_eco(int narg, char **arg)
{
	/* lo que llegó, tal cual, y sus letras: para probar el teclado */
	char b[200];
	int k = 0;
	b[0] = 0;
	for (int i = 1; i < narg; i++)
		k += formato(b + k, (int)sizeof b - k, "%s%s", i > 1 ? " " : "", arg[i]);
	con_dice("%s", b);
	int letras = 0;
	for (const u8 *p = (const u8 *)b; *p; p++)
		if ((*p & 0xC0) != 0x80)
			letras++;
	con_texto("  ");
	char t[16];
	for (const u8 *p = (const u8 *)b; *p;) {
		u32 u = *p++;
		int f = 0;
		if (u >= 0xF0) { u &= 7; f = 3; }
		else if (u >= 0xE0) { u &= 15; f = 2; }
		else if (u >= 0xC0) { u &= 31; f = 1; }
		while (f-- > 0 && (*p & 0xC0) == 0x80)
			u = (u << 6) | (*p++ & 63);
		formato(t, sizeof t, "U+%04X ", u);
		con_texto(t);
	}
	con_dice("(%d letras, %d octetos)", letras, k);
}

static void o_limpia(int narg, char **arg)
{
	(void)narg; (void)arg;
	con_texto("\x1b[2J\x1b[H");
}

static void o_actualiza(int narg, char **arg) { actualiza_orden(narg, arg); }
static void o_vigilante(int narg, char **arg) { actualiza_vigilante_orden(narg, arg); }
static void o_tarjeta(int narg, char **arg) { tarjeta_orden(narg, arg); }
static void o_ver(int narg, char **arg) { tarjeta_ver(narg, arg); }

static void o_reinicia(int narg, char **arg)
{
	(void)narg; (void)arg;
	if (actualiza_en_prueba(0))
		con_dice("Este núcleo está EN PRUEBA y sin confirmar: al reiniciar vuelve la versión de la tarjeta.");
	con_dice("Reiniciando la placa (el vigilante, PM_RSTC/PM_WDOG)...");
	remoto_vacia();
	terminal_refresca();
	placa_reinicia();
}

static void o_apaga(int narg, char **arg)
{
	(void)narg; (void)arg;
	if (actualiza_en_prueba(0))
		con_dice("Este núcleo está EN PRUEBA y sin confirmar: se para el vigilante; al volver a enchufar arranca la versión de la tarjeta.");
	con_dice("Hispa-ARM se para: el ARM a la mínima, el LED apagado, sin interrupciones.");
	con_dice("La Raspberry Pi 3 no puede cortarse la corriente: ya se puede desenchufar.");
	remoto_vacia();
	terminal_refresca();
	pinta_parado();
	placa_para();
}

static void o_red(int narg, char **arg) { red_orden(narg, arg); }
static void o_ping(int narg, char **arg) { red_ping(narg, arg); }
static void o_usb(int narg, char **arg) { (void)narg; (void)arg; usb_lista(); }
static void o_salir(int narg, char **arg) { (void)narg; (void)arg; remoto_sal(); }

/* lo escrito detrás del nombre de la orden, tal cual (con sus mayúsculas,
 * tildes y espacios): para «mensaje» */
static const char *resto = "";
static void o_mensaje(int narg, char **arg) { (void)narg; (void)arg; charla_mensaje(resto); }
static void o_mensajes(int narg, char **arg) { (void)narg; (void)arg; charla_mensajes(); }
static void o_diario(int narg, char **arg) { charla_diario(narg, arg); }

/* Tab: cuántas órdenes empiezan por el prefijo; con unica, la que es (si es
 * una); sin unica, las escribe */
int ordenes_completa(const char *prefijo, const char **unica)
{
	char p[64];
	int k = 0, i;
	for (i = 0; prefijo[i] && i < 63; i++)
		p[i] = prefijo[i];
	p[i] = 0;
	normaliza(p);
	usize l = largo(p);
	for (i = 0; i < n_ordenes; i++) {
		const char *nm = ordenes[i].nombre;
		usize j = 0;
		while (j < l && nm[j] == p[j])
			j++;
		if (j != l)
			continue;
		k++;
		if (unica)
			*unica = nm;
		else {
			con_texto(nm);
			con_texto("  ");
		}
	}
	/* lo que se completa tiene que seguir a lo escrito (sin tildes ni
	 * mayúsculas en lo escrito) */
	if (unica && k == 1 && !igual(p, prefijo) && largo(p) != largo(prefijo))
		*unica = 0;
	return k;
}

void ordenes_ejecuta(char *linea)
{
	char *arg[8];
	int narg = 0;
	static char cruda[CONSOLA_MAXL * 4 + 1];
	formato(cruda, sizeof cruda, "%s", linea);
	resto = cruda;
	while (*resto == ' ')
		resto++;
	while (*resto && *resto != ' ')
		resto++;
	char *p = linea;
	while (*p && narg < 8) {
		while (*p == ' ')
			*p++ = 0;
		if (!*p)
			break;
		arg[narg++] = p;
		while (*p && *p != ' ')
			p++;
	}
	if (!narg)
		return;
	char n0[16];
	formato(n0, sizeof n0, "%s", arg[0]);
	normaliza(n0);
	int es_mensaje = igual(n0, "mensaje") || igual(n0, "msg");
	if (con_actual->remota && !es_mensaje) {	/* el mensaje sale en su recuadro */
		/* lo que se manda por la red queda apuntado en la serie */
		char b[160];
		int k = 0;
		for (int i = 0; i < narg; i++)
			k += formato(b + k, (int)sizeof b - k, "%s%s", i ? " " : "", arg[i]);
		remoto_apunta_orden(b);
	}
	for (int i = 0; i < narg; i++)
		if (i == 0 || (!igual(arg[0], "eco") && !es_mensaje))
			normaliza(arg[i]);
	if (es_mensaje) {
		o_mensaje(narg, arg);
		return;
	}
	for (int i = 0; i < n_ordenes; i++)
		if (igual(arg[0], ordenes[i].nombre)) {
			ordenes[i].hace(narg, arg);
			return;
		}
	if (igual(arg[0], "?") || igual(arg[0], "help")) {
		o_ayuda(narg, arg);
		return;
	}
	con_dice("No conozco la orden «%s». Escriba «ayuda» para ver las que hay.", arg[0]);
}
