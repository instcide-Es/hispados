/* principal.c - Hispa-ARM 0.0.1 (etapa 0): arranca en la Raspberry Pi 3B/3B+
 * y en QEMU -M raspi3b, saluda por la serie, pone la pantalla con los datos
 * de la placa leídos del firmware, cuenta los segundos con el temporizador
 * genérico y hace parpadear el LED de actividad.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

/* ---- Los datos de la placa, por el buzón ---- */
typedef struct {
	u32 revision, modelo, firmware;
	u32 serie_lo, serie_hi;
	u32 arm_base, arm_tam, gpu_base, gpu_tam;
	u32 reloj_core, reloj_uart;
	int tipo;		/* el campo «tipo» del código de revisión, o -1 */
	char nombre[64], detalle[96], cpu[24];
} Placa;
static Placa placa;
static int nivel_entrada;

static u32 pide1(u32 etiqueta, u32 ent)
{
	u32 d[2] = { ent, 0 };
	if (buzon_etiqueta(etiqueta, d, 1, 2) < 2)
		return 0;
	return d[1];
}

static void lee_placa(void)
{
	u32 d[2];
	d[0] = 0;
	placa.firmware = buzon_etiqueta(0x00000001, d, 0, 1) >= 1 ? d[0] : 0;
	placa.modelo   = buzon_etiqueta(0x00010001, d, 0, 1) >= 1 ? d[0] : 0;
	placa.revision = buzon_etiqueta(0x00010002, d, 0, 1) >= 1 ? d[0] : 0;
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00010004, d, 0, 2) >= 2) { placa.serie_lo = d[0]; placa.serie_hi = d[1]; }
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00010005, d, 0, 2) >= 2) { placa.arm_base = d[0]; placa.arm_tam = d[1]; }
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00010006, d, 0, 2) >= 2) { placa.gpu_base = d[0]; placa.gpu_tam = d[1]; }
	placa.reloj_core = pide1(0x00030002, 4);
	placa.reloj_uart = pide1(0x00030002, 2);

	u32 r = placa.revision;
	placa.tipo = -1;
	if (!(r & (1u << 23))) {
		formato(placa.nombre, 64, "Raspberry Pi (código antiguo 0x%x)", r);
		formato(placa.cpu, 24, "BCM2835");
		placa.detalle[0] = 0;
		return;
	}
	static const char *const tipos[] = {
		"A", "B", "A+", "B+", "2 Model B", "Alpha", "Compute Module 1", "?",
		"3 Model B", "Zero", "Compute Module 3", "?", "Zero W", "3 Model B+",
		"3 Model A+", "?", "Compute Module 3+", "4 Model B", "Zero 2 W",
		"400", "Compute Module 4",
	};
	static const char *const fabricas[] = {
		"Sony UK", "Egoman", "Embest", "Sony Japan", "Embest", "Stadium",
	};
	static const char *const cpus[] = { "BCM2835", "BCM2836", "BCM2837", "BCM2711" };
	static const u32 megas[] = { 256, 512, 1024, 2048, 4096, 8192 };
	int t = (int)((r >> 4) & 0xFF), f = (int)((r >> 16) & 15);
	int p = (int)((r >> 12) & 15), m = (int)((r >> 20) & 7);
	placa.tipo = t;
	formato(placa.nombre, 64, "Raspberry Pi %s",
		t < (int)(sizeof tipos / sizeof *tipos) ? tipos[t] : "(tipo nuevo)");
	if (t == 0x0D || t == 0x0E)
		formato(placa.cpu, 24, "BCM2837B0");
	else
		formato(placa.cpu, 24, "%s", p < 4 ? cpus[p] : "?");
	formato(placa.detalle, 96, "rev. 1.%u, %s, %u MiB (código 0x%06x)",
		r & 15, f < 6 ? fabricas[f] : "?", m < 6 ? megas[m] : 0, r);
}

/* ---- Lo que cambia: temperatura, frecuencia, alimentación ---- */
typedef struct {
	u32 temp, temp_max;		/* milésimas de grado */
	u32 arm, arm_max, arm_medida;	/* Hz */
	u32 aviso;			/* «get throttled» */
	int hay_aviso;
} Vivo;
static Vivo vivo;

static void lee_vivo(void)
{
	vivo.temp = pide1(0x00030006, 0);
	if (!vivo.temp_max)
		vivo.temp_max = pide1(0x0003000A, 0);
	vivo.arm = pide1(0x00030002, 3);
	vivo.arm_medida = pide1(0x00030047, 3);
	if (!vivo.arm_max)
		vivo.arm_max = pide1(0x00030004, 3);
	u32 d[1] = { 0xFFFF };
	vivo.hay_aviso = buzon_etiqueta(0x00030046, d, 1, 1) >= 1;
	vivo.aviso = d[0];
}

static void grados(char *b, int n, u32 mili)
{
	if (!mili)
		formato(b, n, "no disponible");
	else
		formato(b, n, "%u,%u °C", mili / 1000, (mili % 1000) / 100);
}

static void megahercios(char *b, int n, u32 hz)
{
	if (!hz)
		formato(b, n, "?");
	else
		formato(b, n, "%u MHz", (hz + 500000) / 1000000);
}

/* ---- La pantalla ---- */
static int E;			/* escala de la letra de cuerpo */
static int X0, Y_DATOS, Y_RELOJ, LINEA;
static u32 c_fondo, c_banda, c_tinta, c_suave, c_titulo, c_acento, c_bien, c_mal;

static void emblema(int x, int y, int lado)
{
	/* un cuadrado azul con la «H» de Hispa y tres franjas: las de la familia */
	int r = lado / 8;
	rect(x + r, y, lado - 2 * r, lado, c_acento);
	rect(x, y + r, lado, lado - 2 * r, c_acento);
	int e = lado / 24;
	if (e < 1) e = 1;
	int w = texto_ancho("H", e);
	texto(x + (lado - w) / 2, y + (lado - 16 * e) / 2 - lado / 10, "H", e,
	      color(255, 255, 255), c_acento);
	int fy = y + lado - lado / 4, fh = lado / 16, fx = x + lado / 6, fw = lado - lado / 3;
	rect(fx, fy, fw, fh, color(230, 60, 50));
	rect(fx, fy + fh + fh / 2, fw, fh, color(250, 200, 40));
	rect(fx, fy + 2 * (fh + fh / 2), fw, fh, color(80, 200, 120));
}

static void linea(int n, const char *etiqueta, const char *valor, u32 tinta)
{
	int y = Y_DATOS + n * LINEA;
	int x = texto(X0, y, etiqueta, E, c_suave, c_fondo);
	int xv = X0 + 23 * 8 * E;
	if (x < xv)
		rect(x, y, xv - x, 16 * E, c_fondo);
	x = texto(xv, y, valor, E, tinta, c_fondo);
	rect(x, y, (int)pant.ancho - x, 16 * E, c_fondo);	/* lo que quedara */
}

static void pinta_fijo(void)
{
	c_fondo  = color(14, 22, 38);
	c_banda  = color(24, 40, 70);
	c_tinta  = color(235, 240, 248);
	c_suave  = color(150, 170, 200);
	c_titulo = color(255, 255, 255);
	c_acento = color(40, 110, 220);
	c_bien   = color(110, 220, 140);
	c_mal    = color(255, 120, 90);

	E = pant.ancho >= 1600 ? 2 : 1;
	if (pant.alto < 600 && E > 1) E = 1;
	int pequena = pant.alto < 600;	/* 640 x 480 (QEMU) y parecidas */
	X0 = 24 * E;
	LINEA = pequena ? 17 : 20 * E;
	int banda = 120 * E;
	rect(0, 0, (int)pant.ancho, (int)pant.alto, c_fondo);
	rect(0, 0, (int)pant.ancho, banda, c_banda);
	rect(0, banda, (int)pant.ancho, 3 * E, c_acento);
	emblema(X0, 12 * E, 88 * E);
	int xt = X0 + 88 * E + 20 * E;
	texto(xt, 14 * E, "Hispa-ARM", 4 * E, c_titulo, c_banda);
	texto(xt, 14 * E + 66 * E, "versión " HISPA_ARM_VERSION " «de pruebas» · etapa 0: el arranque",
	      E, c_tinta, c_banda);
	texto(xt, 14 * E + 66 * E + 18 * E, "Familia Hispa-DOS · la gama ARM (64 bits, aarch64)",
	      E, c_suave, c_banda);
	Y_DATOS = banda + (pequena ? 14 : 24 * E);
	Y_RELOJ = Y_DATOS + 13 * LINEA + 8 * E;

	char b[128];
	linea(0, "Placa:", placa.nombre, c_tinta);
	linea(1, "", placa.detalle, c_suave);
	u64 midr;
	__asm__ volatile("mrs %0, midr_el1" : "=r"(midr));
	formato(b, 128, "%s, 4 x Cortex-A53 (MIDR 0x%08x)",
		placa.cpu, (u32)midr);
	linea(2, "Procesador:", b, c_tinta);
	formato(b, 128, "entró en EL%d; trabaja en EL1 el núcleo 0", nivel_entrada);
	linea(3, "Nivel de excepción:", b, c_tinta);
	formato(b, 128, "%u MiB para el ARM, %u MiB para la GPU",
		placa.arm_tam >> 20, placa.gpu_tam >> 20);
	linea(4, "Memoria:", b, c_tinta);
	if (placa.serie_lo || placa.serie_hi)
		formato(b, 128, "············%04X (solo los 4 últimos)",
			placa.serie_lo & 0xFFFF);
	else
		formato(b, 128, "no disponible");
	linea(5, "Número de serie:", b, c_tinta);
	if (placa.firmware)
		formato(b, 128, "versión %u (0x%08x)", placa.firmware, placa.firmware);
	else
		formato(b, 128, "no disponible");
	linea(6, "Firmware de la GPU:", b, c_tinta);
	formato(b, 128, "%u x %u, 32 bits por punto (%s)", pant.ancho, pant.alto,
		pant.rgb ? "RGB" : "BGR");
	linea(7, "Pantalla:", b, c_tinta);
	formato(b, 128, "%s, 115200 baudios", serie_patas());
	linea(8, "Serie:", b, c_tinta);

	int npie = pequena ? 2 : 3;
	int ypie = (int)pant.alto - npie * LINEA - 6 * E;
	texto(X0, ypie, "El LED verde de actividad parpadea una vez por segundo: el núcleo vive.",
	      E, c_tinta, c_fondo);
	if (!pequena)
		texto(X0, ypie + LINEA, "Lo siguiente: la consola por la serie, la tarjeta SD y el núcleo de Hispa-64.",
		      E, c_suave, c_fondo);
	texto(X0, ypie + (npie - 1) * LINEA, "Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.",
	      E, c_suave, c_fondo);
}

static void pinta_vivo(u64 segundos)
{
	char b[128], t[32], m[32], mm[32];
	grados(t, 32, vivo.temp);
	if (vivo.temp_max) {
		grados(m, 32, vivo.temp_max);
		formato(b, 128, "%s (se frena a %s)", t, m);
	} else
		formato(b, 128, "%s", t);
	linea(9, "Temperatura de la CPU:", b, vivo.temp >= 80000 ? c_mal : c_tinta);
	megahercios(t, 32, vivo.arm);
	megahercios(m, 32, vivo.arm_max);
	megahercios(mm, 32, vivo.arm_medida);
	if (vivo.arm_medida)
		formato(b, 128, "%s (medida %s, máxima %s)", t, mm, m);
	else
		formato(b, 128, "%s (máxima %s)", t, m);
	linea(10, "Frecuencia del ARM:", b, c_tinta);
	u32 tinta = c_bien;
	if (!vivo.hay_aviso)
		formato(b, 128, "no disponible"), tinta = c_suave;
	else if (vivo.aviso & 1)
		formato(b, 128, "¡POCA TENSIÓN AHORA! Usa una fuente de 5 V y 2,5 A"), tinta = c_mal;
	else if (vivo.aviso & 0x10000)
		formato(b, 128, "bien ahora, pero ha habido poca tensión (fuente floja)"), tinta = c_mal;
	else if (vivo.aviso & 0x6)
		formato(b, 128, "bien, frenada por temperatura (0x%x)", vivo.aviso), tinta = c_mal;
	else
		formato(b, 128, "bien, sin avisos de tensión ni de calor");
	linea(11, "Alimentación:", b, tinta);
	formato(b, 128, "%u,%u MHz; %lu interrupciones (8/s)",
		(u32)(reloj_frecuencia() / 1000000), (u32)(reloj_frecuencia() % 1000000) / 100000, tics);
	linea(12, "Temporizador de ARM:", b, c_tinta);

	u64 h = segundos / 3600, mi = (segundos / 60) % 60, s = segundos % 60;
	formato(b, 128, "Encendido hace %02lu:%02lu:%02lu  (%lu s)", h, mi, s, segundos);
	int x = texto(X0, Y_RELOJ, b, 2 * E, c_bien, c_fondo);
	rect(x, Y_RELOJ, (int)pant.ancho - x, 32 * E, c_fondo);
}

void principal(u64 nivel)
{
	nivel_entrada = (int)nivel;
	lee_placa();
	serie_inicia(placa.reloj_core, placa.reloj_uart);
	serie_dice("");
	serie_dice("Hispa-ARM %s «de pruebas» (etapa 0: el arranque)", HISPA_ARM_VERSION);
	serie_dice("Familia Hispa-DOS. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.");
	serie_dice("Entró en EL%d; ahora en EL1. Solo trabaja el núcleo 0; los otros 3 esperan.", nivel_entrada);
	serie_dice("Serie por %s a 115200 (reloj de la GPU %u Hz, de la PL011 %u Hz).",
		   serie_patas(), placa.reloj_core, placa.reloj_uart);
	serie_dice("Placa: %s, %s", placa.nombre, placa.detalle);
	serie_dice("Procesador: %s. Memoria: %u MiB para el ARM, %u MiB para la GPU.",
		   placa.cpu, placa.arm_tam >> 20, placa.gpu_tam >> 20);
	if (placa.serie_lo || placa.serie_hi)
		serie_dice("Número de serie: ············%04X", placa.serie_lo & 0xFFFF);
	serie_dice("Firmware de la GPU: versión %u.", placa.firmware);

	/* el LED antes que la pantalla: si la pantalla falla, el LED lo dice */
	int directo = placa.tipo == 0x0D || placa.tipo == 0x0E;
	led_inicia(directo);
	serie_dice("LED de actividad: %s.", directo ? "GPIO 29 (3B+/3A+)" : "pata 130 del expansor, por el buzón");
	reloj_interrupciones(8);
	serie_dice("Temporizador genérico: %u Hz, 8 interrupciones por segundo.", (u32)reloj_frecuencia());

	pantalla_lista = pantalla_inicia();
	if (pantalla_lista) {
		serie_dice("Pantalla: %u x %u, 32 bits por punto, paso %u, %s.",
			   pant.ancho, pant.alto, pant.paso * 4, pant.rgb ? "RGB" : "BGR");
	} else
		serie_dice("Pantalla: la GPU no ha dado framebuffer (¿HDMI sin conectar?). Sigo sin ella.");
	lee_vivo();
	if (pantalla_lista)
		pinta_fijo();

	u64 f = reloj_frecuencia(), inicio = 0;	/* el contador empieza al encender */
	u64 ultimo = (u64)-1;
	for (;;) {
		u64 ahora = reloj_cuenta() - inicio;
		u64 seg = ahora / f;
		if (!directo)		/* la 3B: el LED por el buzón, desde aquí */
			led_pon(((ahora * 2) / f) & 1 ? 0 : 1);
		if (seg != ultimo) {
			ultimo = seg;
			lee_vivo();
			if (pantalla_lista)
				pinta_vivo(seg);
			if (seg % 10 == 0) {
				char t[32], m[32];
				grados(t, 32, vivo.temp);
				megahercios(m, 32, vivo.arm);
				serie_dice("Vive: %lu s desde el encendido, %lu interrupciones, CPU a %s y %s.",
					   seg, tics, t, m);
			}
#ifdef PRUEBA_EXCEPCION
			if (seg >= 3) {
				serie_dice("Prueba: leo de una dirección que no existe...");
				(void)*(volatile u32 *)0xFFFF000000000000UL;
			}
#endif
		}
		espera_us(!directo ? 50000 : 20000);
	}
}
