/* principal.c - Hispa-ARM 0.0.5 (la red, adelantando la etapa 4) en la
 * Raspberry Pi 3B y 3B+ y en QEMU -M raspi3b: saluda por la serie, sube el
 * ARM a su frecuencia máxima, pone la pantalla a la resolución del monitor
 * con los datos de la placa y una zona que repite la consola serie, pone en
 * marcha el USB (DWC2) con lo que cuelgue (la red del LAN9514, un teclado),
 * la red (DHCP o dirección fija) y la consola remota (puerto 2323), y
 * atiende las órdenes que llegan por la serie, el teclado o la red
 * (consola.c, ordenes.c, remoto.c). El LED parpadea.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"
#include "red.h"
#include "usb.h"
#include "actualiza.h"

/* ---- La pantalla ---- */
static int E;			/* escala de la letra de cuerpo */
static int X0, Y_DATOS, Y_RELOJ, Y_CONSOLA, Y_PIE, LINEA, ETIQ;
static int L_USB;		/* la línea «USB:» (16); en 640 x 480 no cabe: -1 */
static int panel;		/* 1: el diagnóstico del USB; 2: y tapa la consola */
static u32 panel_cambios;
static u32 c_fondo, c_banda, c_tinta, c_suave, c_titulo, c_acento, c_bien, c_mal, c_consola;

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
	if (fh < 1) fh = 1;
	rect(fx, fy, fw, fh, color(230, 60, 50));
	rect(fx, fy + fh + fh / 2, fw, fh, color(250, 200, 40));
	rect(fx, fy + 2 * (fh + fh / 2), fw, fh, color(80, 200, 120));
}

static void linea(int n, const char *etiqueta, const char *valor, u32 tinta)
{
	int y = Y_DATOS + n * LINEA;
	int x = texto(X0, y, etiqueta, E, c_suave, c_fondo);
	int xv = X0 + ETIQ * 8 * E;
	if (x < xv)
		rect(x, y, xv - x, 16 * E, c_fondo);
	x = texto(xv, y, valor, E, tinta, c_fondo);
	rect(x, y, (int)pant.ancho - x, 16 * E, c_fondo);	/* lo que quedara */
}

static void pinta_monitor(void)
{
	char b[128];
	u32 tinta = c_tinta;
	if (monitor.hay_edid) {
		formato(b, 128, "%s%s%s%s: %u x %u a %u Hz", monitor.fabricante,
			monitor.nombre[0] ? " «" : "", monitor.nombre,
			monitor.nombre[0] ? "»" : "", monitor.ancho, monitor.alto, monitor.hz);
		if (monitor.distinta) {
			int l = (int)largo(b);
			formato(b + l, 128 - l, " (¡no es la señal!)");
			tinta = c_mal;
		}
	} else {
		formato(b, 128, "no ha dado su EDID");
		tinta = c_suave;
	}
	linea(8, "Monitor:", b, tinta);
}

/* la versión, la serie y de dónde arrancó («de la tarjeta», «en caliente»,
 * «EN PRUEBA 4:32»): en letras, no solo en color (0.0.7) */
static void pinta_version(void)
{
	char b[128], v[96];
	actualiza_linea(v, sizeof v);
	formato(b, sizeof b, "%s; EL%d, ahora EL1", v, placa.nivel_entrada);
	linea(3, "Versión y nivel:", b,
	      actualiza_en_prueba(0) || actualiza_respaldo() || actualiza_claves_de_pruebas() ? c_mal : c_tinta);
}

static void pinta_fijo(void)
{
	c_fondo   = color(14, 22, 38);
	c_banda   = color(24, 40, 70);
	c_tinta   = color(235, 240, 248);
	c_suave   = color(150, 170, 200);
	c_titulo  = color(255, 255, 255);
	c_acento  = color(40, 110, 220);
	c_bien    = color(110, 220, 140);
	c_mal     = color(255, 120, 90);
	c_consola = color(6, 10, 18);

	int pequena = pant.alto < 600;	/* 640 x 480 y parecidas */
	E = pant.ancho >= 1600 && pant.alto >= 1000 ? 2 : 1;
	X0 = pequena ? 8 : 24 * E;
	ETIQ = pequena ? 22 : 23;
	LINEA = pequena ? 16 : 18 * E + (E == 1 ? 2 : 0);
	int banda = pequena ? 76 : 100 * E;
	rect(0, 0, (int)pant.ancho, (int)pant.alto, c_fondo);
	rect(0, 0, (int)pant.ancho, banda, c_banda);
	rect(0, banda, (int)pant.ancho, 3 * E, c_acento);
	int lado = pequena ? 60 : 76 * E;
	emblema(X0, (banda - lado) / 2, lado);
	int xt = X0 + lado + (pequena ? 14 : 20 * E);
	int yt = pequena ? 4 : 10 * E;
	texto(xt, yt, "Hispa-ARM", 3 * E, c_titulo, c_banda);
	texto(xt, yt + 50 * E, "versión " HISPA_ARM_VERSION " «de pruebas» · " HISPA_ARM_ETAPA,
	      E, c_tinta, c_banda);
	if (!pequena)
		texto(xt, yt + 50 * E + 18 * E, "Familia Hispa-DOS · la gama ARM (64 bits, aarch64)",
		      E, c_suave, c_banda);
	Y_DATOS = banda + 3 * E + (pequena ? 4 : 10 * E);
	L_USB = pequena ? -1 : 16;
	Y_RELOJ = Y_DATOS + (pequena ? 16 : 17) * LINEA + (pequena ? 2 : 6 * E);

	char b[128];
	linea(0, "Placa:", placa.nombre, c_tinta);
	linea(1, "", placa.detalle, c_suave);
	u64 midr;
	__asm__ volatile("mrs %0, midr_el1" : "=r"(midr));
	formato(b, 128, "%s, 4 x Cortex-A53 (MIDR 0x%08x)", placa.cpu, (u32)midr);
	linea(2, "Procesador:", b, c_tinta);
	pinta_version();
	formato(b, 128, "%u MiB para el ARM, %u MiB para la GPU",
		placa.arm_tam >> 20, placa.gpu_tam >> 20);
	linea(4, "Memoria:", b, c_tinta);
	if (placa.serie_lo || placa.serie_hi)
		formato(b, 128, "············%04X (solo los 4 últimos)", placa.serie_lo & 0xFFFF);
	else
		formato(b, 128, "no disponible");
	linea(5, "Número de serie:", b, c_tinta);
	if (placa.firmware)
		formato(b, 128, "versión %u (0x%08x)", placa.firmware, placa.firmware);
	else
		formato(b, 128, "no disponible");
	linea(6, "Firmware de la GPU:", b, c_tinta);
	formato(b, 128, "%u x %u, 32 bits (%s), %s", pant.ancho, pant.alto,
		pant.rgb ? "RGB" : "BGR", monitor.origen);
	linea(7, "Pantalla:", b, c_tinta);
	pinta_monitor();
	formato(b, 128, "%s, 115200", serie_patas());
	linea(9, "Serie:", b, c_tinta);

	/* abajo: el pie y, entre el reloj y el pie, la consola */
	int ypie = (int)pant.alto - 16 * E - 4 * E;
	texto(X0, ypie, "Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.",
	      E, c_suave, c_fondo);
	int ycon = Y_RELOJ + 32 * E + (pequena ? 4 : 6 * E);
	Y_CONSOLA = ycon;
	Y_PIE = ypie;
	if (!pequena) {
		texto(X0, ycon, "Consola (la del cable serie, el teclado USB y lo que llega por la red):",
		      E, c_suave, c_fondo);
		ycon += 16 * E + 4 * E;
	}
	int alto = ypie - 4 * E - ycon;
	int ancho = (int)pant.ancho - 2 * X0;
	/* la consola a escala E si caben 12 filas; si no, a escala 1 */
	int ec = alto / (16 * E) >= 12 ? E : 1;
	int filas = alto / (16 * ec);
	rect(X0 - 4, ycon - 2, ancho + 8, filas * 16 * ec + 4, c_consola);
	terminal_inicia(X0, ycon, ancho, alto, ec, color(200, 215, 235), c_consola, c_bien);
	serie_conecta_eco(terminal_letra);
	terminal_refresca();
}

static void pinta_red(void)
{
	char b[160], ip[20], m[32], r[96];
	u32 tinta = c_tinta;
	if (!red_lista()) {
		formato(b, sizeof b, "sin tarjeta de red (USB: %s; %d aparatos)", dwc2_estado(), usb_cuantos());
		tinta = c_suave;
	} else {
		mac_texto(m, sizeof m, red.nic->mac, 0);
		if (red.ip)
			ip_texto(ip, sizeof ip, red.ip);
		else
			formato(ip, sizeof ip, "%s", "sin IP");
		if (red.nic->enlace)
			formato(b, sizeof b, "%s (%s), %d Mbit/s; MAC %s", ip,
				red.ip ? red.origen : dhcp_estado(), red.nic->mbps, m);
		else {
			formato(b, sizeof b, "SIN CABLE; MAC %s", m);
			tinta = c_mal;
		}
		if (red.nic->enlace && red.ip)
			tinta = c_bien;
	}
	linea(14, "Red:", b, tinta);
	remoto_estado(r, sizeof r);
	tinta = !remoto_abierta() ? c_mal : remoto_conectado() ? c_bien : c_tinta;
	linea(15, "Consola remota:", r, tinta);
	if (L_USB >= 0) {
		usb_resumen(b, sizeof b);
		linea(L_USB, "USB:", b, usb_cuantos() ? c_tinta : c_mal);
	}
}

/* ---- El diagnóstico del USB en la pantalla (0.0.4) ----
 * Sin red y sin teclado USB no hay forma de pedirle nada a la placa (salvo
 * el cable serie): el diario del USB se pinta entonces en el sitio de los
 * datos, para una foto. Si no cabe ni con la letra pequeña, tapa también
 * la zona de la consola. Se quita solo si aparece una red o un teclado. */
static int puntos(const char *s, const char *fin)
{
	int n = 0;
	for (; s < fin; s++)
		if (((u8)*s & 0xC0) != 0x80)
			n++;
	return n;
}

static int filas_diario(int cols)
{
	int filas = 0;
	const char *p = usb_diario();
	while (*p) {
		const char *f = p;
		while (*f && *f != '\n')
			f++;
		int n = puntos(p, f);
		filas += n ? (n + cols - 1) / cols : 1;
		p = *f ? f + 1 : f;
	}
	return filas;
}

static void pinta_panel(u64 segundos)
{
	int ancho = (int)pant.ancho - 2 * X0;
	int alto = Y_CONSOLA - Y_DATOS, e = E, modo = 1;
	if (filas_diario(ancho / (8 * e)) + 2 > alto / (16 * e))
		e = 1;
	if (filas_diario(ancho / 8) + 2 > alto / 16) {
		alto = Y_PIE - 4 - Y_DATOS;	/* ni así: hasta el pie */
		modo = 2;
	}
	int cols = ancho / (8 * e), filas = alto / (16 * e);
	if (cols > 255)
		cols = 255;
	if (panel != modo || panel_cambios != usb_diario_cambios()) {
		panel = modo;
		panel_cambios = usb_diario_cambios();
		terminal_tapa(modo == 2);
		rect(0, Y_DATOS, (int)pant.ancho, (modo == 2 ? Y_PIE - 4 : Y_CONSOLA) - Y_DATOS, c_fondo);
		texto(X0, Y_DATOS, "DIAGNÓSTICO DEL USB: haga una FOTO de esta pantalla para pedir ayuda",
		      e, c_titulo, c_fondo);
		int f = 1;
		const char *p = usb_diario();
		while (*p && f < filas - 1) {
			const char *fin = p;
			while (*fin && *fin != '\n')
				fin++;
			u32 tinta = *p == '!' ? c_mal : c_tinta;
			for (const char *q = p; q < fin; q++)	/* lo que va en mayúsculas («NO VA»), en rojo */
				if (q[0] == 'N' && q[1] == 'O' && (q[2] == ' ' || q[2] == '\n'))
					tinta = c_mal;
			do {
				char l[1024];
				int k = 0, n = 0;
				while (p < fin && n < cols && k < (int)sizeof l - 5) {
					l[k++] = *p++;
					while (p < fin && ((u8)*p & 0xC0) == 0x80)
						l[k++] = *p++;
					n++;
				}
				l[k] = 0;
				texto(X0, Y_DATOS + f * 16 * e, l, e, tinta, c_fondo);
				f++;
			} while (p < fin && f < filas - 1);
			if (p < fin)
				break;
			p = *fin ? fin + 1 : fin;
		}
		if (*p)
			texto(X0, Y_DATOS + (filas - 2) * 16 * e, "(no cabe todo: lo demás, por el cable serie)          ",
			      e, c_mal, c_fondo);
	}
	char b[160];
	formato(b, sizeof b, "Encendido hace %02lu:%02lu:%02lu (vive). Sin red ni teclado USB. Hispa-ARM %s en %s",
		segundos / 3600, (segundos / 60) % 60, segundos % 60, HISPA_ARM_VERSION, placa.nombre);
	int y = Y_DATOS + (filas - 1) * 16 * e;
	int x = texto(X0, y, b, e, c_bien, c_fondo);
	rect(x, y, (int)pant.ancho - x, 16 * e, c_fondo);
}

/* mientras se pone en marcha el USB: el último paso, en su línea (si se
 * quedara colgado, se ve dónde) */
static void usb_paso(void)
{
	if (!pantalla_lista || panel)
		return;
	linea(L_USB >= 0 ? L_USB : 14, "USB:", usb_ultimo(), c_suave);	/* sin sitio, en el de «Red:» */
	terminal_refresca();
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
	linea(10, "Temperatura de la CPU:", b, vivo.temp >= CALOR_FRENA ? c_mal : c_tinta);
	if (actualiza_en_caliente() || actualiza_en_prueba(0))
		pinta_version();	/* lo que queda de la prueba */
	megahercios(t, 32, vivo.arm);
	megahercios(m, 32, vivo.arm_max);
	megahercios(mm, 32, vivo.arm_medida);
	u32 tinta = c_tinta;
	if (frec_frenada)
		formato(b, 128, "%s: bajada por el calor (máxima %s)", t, m), tinta = c_mal;
	else if (frec_modo == FREC_MINIMA)
		formato(b, 128, "%s (puesta a la mínima; máxima %s)", t, m);
	else if (vivo.arm_medida)
		formato(b, 128, "%s (medida %s, máxima %s)", t, mm, m);
	else
		formato(b, 128, "%s (máxima %s)", t, m);
	if (vivo.arm && vivo.arm == vivo.arm_max)
		tinta = c_bien;
	linea(11, "Frecuencia del ARM:", b, tinta);
	u32 mala;
	const char *a = alimentacion(&mala);
	linea(12, "Alimentación:", a, mala ? c_mal : (vivo.hay_aviso ? c_bien : c_suave));
	formato(b, 128, "%u,%u MHz; %lu interrupciones (8/s)",
		(u32)(reloj_frecuencia() / 1000000), (u32)(reloj_frecuencia() % 1000000) / 100000, tics);
	linea(13, "Temporizador de ARM:", b, c_tinta);
	pinta_red();

	u64 h = segundos / 3600, mi = (segundos / 60) % 60, s = segundos % 60;
	formato(b, 128, "Encendido hace %02lu:%02lu:%02lu  (%lu s)", h, mi, s, segundos);
	int x = texto(X0, Y_RELOJ, b, 2 * E, c_bien, c_fondo);
	rect(x, Y_RELOJ, (int)pant.ancho - x, 32 * E, c_fondo);
}

/* «apaga»: en el sitio del reloj (que ya no avanzará), el aviso en rojo */
void pinta_parado(void)
{
	if (!pantalla_lista)
		return;
	const char *m = "Parado: ya se puede desenchufar";
	u32 rojo = color(170, 20, 20);
	rect(0, Y_RELOJ - 4 * E, (int)pant.ancho, 40 * E, rojo);
	texto(X0, Y_RELOJ, m, 2 * E, color(255, 255, 255), rojo);
}

void principal(u64 nivel, u64 dtb, u64 magia, u64 bloque)
{
	/* S-5 (0.0.7): nada de suponer el estado «de fábrica»: interrupciones y
	 * reloj, desde cero (un núcleo cargado en caliente hereda lo del otro) */
	irq_desde_cero();
	/* ¿se entra en caliente, con el vigilante armado? (K-7; refresco fijo 1) */
	actualiza_inicia(magia, bloque, dtb);
	placa_lee((int)nivel);
	arranque_lee(actualiza_dtb());
	serie_inicia(placa.reloj_core, placa.reloj_uart);
	serie_dice("");
	serie_dice("Hispa-ARM %s «de pruebas» (%s)", HISPA_ARM_VERSION, HISPA_ARM_ETAPA);
	serie_dice("Familia Hispa-DOS. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.");
	serie_dice("Entró en EL%d; ahora en EL1. Solo trabaja el núcleo 0; los otros 3 esperan.", placa.nivel_entrada);
	serie_dice("Serie por %s a 115200 (reloj de la GPU %u Hz, de la PL011 %u Hz); se lee de la %s.",
		   serie_patas(), placa.reloj_core, placa.reloj_uart, serie_consola());
	serie_dice("Placa: %s, %s", placa.nombre, placa.detalle);
	serie_dice("Procesador: %s. Memoria: %u MiB para el ARM, %u MiB para la GPU.",
		   placa.cpu, placa.arm_tam >> 20, placa.gpu_tam >> 20);
	if (placa.serie_lo || placa.serie_hi)
		serie_dice("Número de serie: ············%04X", placa.serie_lo & 0xFFFF);
	serie_dice("Firmware de la GPU: versión %u.", placa.firmware);
	actualiza_configura();
#ifdef PRUEBA_CUELGUE
	MARCA_NO_PLACA(marca_prueba_cuelgue, "PRUEBA_CUELGUE");
	if (actualiza_en_caliente() || actualiza_en_prueba(0)) {	/* (etapa 2) o EN PRUEBA desde la tarjeta */
		serie_dice("Prueba: cargado en caliente, me cuelgo antes de llegar al bucle (el vigilante tiene que reiniciar).");
		for (;;)
			;
	}
#endif

	/* el LED antes que la pantalla: si la pantalla falla, el LED lo dice */
	int directo = placa.tipo == 0x0D || placa.tipo == 0x0E;
	led_inicia(directo);
	serie_dice("LED de actividad: %s.", directo ? "GPIO 29 (3B+/3A+)" : "pata 130 del expansor, por el buzón");
	reloj_interrupciones(8);
	serie_dice("Temporizador genérico: %u Hz, 8 interrupciones por segundo.", (u32)reloj_frecuencia());

	/* la frecuencia: el firmware deja el ARM a la mínima; a la máxima */
	char antes[24], ahora_f[24], maxima[24];
	megahercios(antes, sizeof antes, placa_pide1(0x00030002, 3));
	frecuencia_modo(FREC_MAXIMA);
	megahercios(ahora_f, sizeof ahora_f, vivo.arm);
	megahercios(maxima, sizeof maxima, vivo.arm_max);
	serie_dice("Frecuencia del ARM: estaba a %s; ahora a %s (la máxima es %s).", antes, ahora_f, maxima);

	monitor_lee();
	if (monitor.hay_edid)
		serie_dice("Monitor: %s «%s», %u x %u a %u Hz (su EDID).", monitor.fabricante,
			   monitor.nombre, monitor.ancho, monitor.alto, monitor.hz);
	else
		serie_dice("Monitor: el firmware no da su EDID.");
	if (monitor.senal_ancho)
		serie_dice("Señal HDMI: %u x %u.", monitor.senal_ancho, monitor.senal_alto);
	pantalla_lista = pantalla_inicia(monitor.fb_ancho, monitor.fb_alto);
	if (pantalla_lista) {
		serie_dice("Pantalla: %u x %u, 32 bits por punto, paso %u, %s (%s).",
			   pant.ancho, pant.alto, pant.paso * 4, pant.rgb ? "RGB" : "BGR", monitor.origen);
	} else
		serie_dice("Pantalla: la GPU no ha dado framebuffer (¿HDMI sin conectar?). Sigo sin ella.");
	if (monitor.distinta)
		serie_dice("Ojo: la señal HDMI no es la del monitor (orden «pantalla»).");
	placa_vivo();
	if (pantalla_lista)
		pinta_fijo();
	actualiza_paso_arranque("pantalla");	/* K-1: refresco fijo 2 */

	/* el USB (DWC2 y el LAN9514), la red y la consola remota */
	serie_dice("cmdline.txt: %s.", arranque_origen());
	usb_al_anotar = usb_paso;
	usb_inicia();
	actualiza_paso_arranque("usb");		/* K-1: refresco fijo 3 */
	red_inicia();
	actualiza_paso_arranque("red");		/* K-1: refresco fijo 4 (y luego, solo el bucle) */
	if (!red_lista())
		serie_dice("Red: no hay tarjeta de red.");
	reloj_eventos();	/* despertar ~1000 veces por segundo para sondear */
	if (pantalla_lista)
		pinta_red();

	serie_dice("");
	serie_dice("Escriba «ayuda» para ver las órdenes.");
	consola_inicia(&con_serie, serie_letra);

	u64 f = reloj_frecuencia();
	u64 ultimo = (u64)-1, ultimo_vive = 0;
	for (;;) {
		int c;
		serie_sondea();
		while ((c = serie_lee()) >= 0)
			consola_octeto(&con_serie, c);
		red_sondea();
		teclado_sondea();
		terminal_refresca();

		u64 cuenta = reloj_cuenta();
		u64 seg = cuenta / f;
		led_actualiza(cuenta);
		if (seg != ultimo) {
			ultimo = seg;
			/* K-1: el vigilante se refresca AQUÍ, en el bucle principal
			 * (nunca en la interrupción del reloj: un núcleo colgado
			 * con el reloj vivo no se reiniciaría nunca) */
			actualiza_segundo(seg);
			placa_vivo();
			frecuencia_vigila();
			red_segundo();
			if ((seg & 1) == 0)
				usb_vigila();
			if (pantalla_lista) {
				/* sin red ni teclado USB: el diagnóstico, para la foto */
				if (!red_lista() && !teclado_hay())
					pinta_panel(seg);
				else {
					if (panel) {
						panel = 0;
						terminal_tapa(0);
						pinta_fijo();
					}
					pinta_vivo(seg);
				}
			}
			/* cada minuto sin teclear, que se vea por el cable que vive */
			if (seg >= ultimo_vive + 60 && consola_ociosa(60)) {
				char b[128], t[32], m[32];
				ultimo_vive = seg;
				grados(t, 32, vivo.temp);
				megahercios(m, 32, vivo.arm);
				formato(b, sizeof b, "Vive: %lu s desde el encendido, CPU a %s y %s.", seg, t, m);
				consola_aviso_crudo(&con_serie, b);	/* no al diario */
				terminal_refresca();
			}
#ifdef PRUEBA_EXCEPCION
			MARCA_NO_PLACA(marca_prueba_excepcion, "PRUEBA_EXCEPCION");
			if (seg >= 3) {
				serie_dice("Prueba: leo de una dirección que no existe...");
				(void)*(volatile u32 *)0xFFFF000000000000UL;
			}
#endif
		}
		/* a dormir hasta la siguiente interrupción (8 por segundo, o la
		 * de la serie al llegar una tecla) */
		irq_cierra();
		if (!serie_hay()) {
			if (red_lista() || teclado_hay())
				espera_evento();	/* el flujo de eventos del reloj: ~1 ms */
			else
				espera_interrupcion();
		}
		irq_abre();
	}
}
