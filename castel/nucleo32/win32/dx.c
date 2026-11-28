/* dx.c - WIN32.BIN: las cuatro funciones propias de USER32 que usan las DLL
 * de DirectX de Hispa-486 (w32/dx/: DDRAW, DINPUT, DSOUND, WINMM; las mismas,
 * sin tocar, salvo la hora de WINMM), hechas para Hispa-Pentium:
 *   HispaDXPantalla  la pantalla completa: la ventana del juego pasa a ser
 *                    una de Hispa-Pentium sin marco, encima de todo y del
 *                    tamaño de la pantalla (V_COMPLETA, win32.cas); su lienzo
 *                    de 32 bits es el «marco lineal» donde DDRAW pinta, y lo
 *                    que cambia se le da al núcleo (la llamada 34).
 *   HispaDXEntrada   las teclas pulsadas (la llamada 181: el mapa del núcleo,
 *                    con las que se han pulsado y soltado entre dos miradas),
 *                    el ratón (en las coordenadas del modo del juego); mandos,
 *                    no hay.
 *   HispaDXSonido    (SONIDO) un canal del sonido de Hispa-Pentium (las llamadas
 *                    190 a 193, nucleo32/sonido.cas): 48 kHz, 16 bits, estéreo,
 *                    como el HD Audio de HSPSND; la mezcla de WINMM le da
 *                    trozos de 2.048 tramas. Sin tarjeta, la de antes: en
 *                    silencio, y el tiempo pasa como si sonara.
 *   HispaDXTic       la función del programa (la mezcla y los temporizadores
 *                    de WINMM) a la que se llama al pedir mensajes y en Sleep.
 * (MULTIMEDIA, docs/MULTIMEDIA.md) Con la llamada 250 del núcleo: el retrazo
 * de verdad (o el ritmo fijo de 60 Hz, y dicho) en las operaciones 3, 5, 8
 * y 9 de la pantalla; los sucesos de entrada con su hora (la 6 de la
 * entrada) y la resolución que pide el programa (la 7: timeBeginPeriod); y
 * lo que ya ha sonado por el DAC (la 5 del sonido).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ventanas.h"
#include "k32.h"

#define API(t) t WINAPI
typedef struct { u32 ancho, alto, paso, bits, octetos; u8 *lfb; u8 masc[8]; } HXPANT;

static Wnd *juego;              /* la ventana que tiene la pantalla */
static struct { u32 estilo, ex; RECT r; int marco; } antes;
static i32 geo[6] = { 640, 480, 0, 0, 640, 480 };   /* el modo del juego y dónde se ve */
static int sucio;

static void rehacer_ventana(Wnd *w, int completa)
{
	/* la ventana del núcleo, otra vez: con las banderas de ahora */
	extern void crear_en_nucleo_(Wnd *w, u32 marcas);
	if (w->vn) {
		sys_cerrar_ventana(w->vn);
		w->vn = 0;
	}
	crear_en_nucleo_(w, completa ? (V_SIN_MARCO | V_ENCIMA | V_COMPLETA) : 0xFFFFFFFF);
}
static void llenar(HXPANT *p, Wnd *w)
{
	memset(p, 0, sizeof *p);
	p->ancho = pantalla_an;
	p->alto = pantalla_al;
	p->paso = pantalla_an * 4;
	p->bits = 32;
	p->octetos = 4;
	p->masc[0] = 8; p->masc[1] = 16;      /* rojo: 8 bits desde el 16 */
	p->masc[2] = 8; p->masc[3] = 8;
	p->masc[4] = 8; p->masc[5] = 0;
	if (w && w->lienzo.bits) {
		p->ancho = w->lienzo.an;
		p->alto = w->lienzo.al;
		p->paso = w->lienzo.paso;
		p->lfb = w->lienzo.bits;
	}
}
static void marca_caja(void)
{
	RECT r;
	if (!juego)
		return;
	r.left = geo[2]; r.top = geo[3];
	r.right = geo[2] + geo[4]; r.bottom = geo[3] + geo[5];
	ensuciar(juego, &r);
	sucio = 1;
}
API(i32) HispaDXPantalla(i32 op, u32 a, u32 b, u32 c)
{
	(void)c;
	switch (op) {
	case 0: {                                 /* tomarla para la ventana a: da su HXPANT en b */
		Wnd *w = raiz_de(wnd((HWND)a));
		if (!w)
			w = activa;
		if (!w) {
			/* (sin ventana: una para el juego) */
			HWND h = CreateWindowExA(0, "#32770", "", WS_POPUP | WS_VISIBLE, 0, 0, pantalla_an, pantalla_al, 0, 0, 0, 0);
			w = wnd(h);
			if (!w)
				return 0;
		}
		if (juego != w) {
			juego = w;
			antes.estilo = w->estilo;
			antes.ex = w->exestilo;
			antes.r = w->r;
			antes.marco = w->nucleo_marco;
			w->estilo = (w->estilo & ~(WS_CAPTION | WS_THICKFRAME | WS_BORDER)) | WS_POPUP | WS_VISIBLE;
			w->r.left = w->r.top = 0;
			w->r.right = pantalla_an;
			w->r.bottom = pantalla_al;
			rehacer_ventana(w, 1);
			sys_ventana_op(3, w->vn, 0);
			{
				u32 k;
				for (k = 0; k < (u32)(w->lienzo.an * w->lienzo.al); k++)
					((u32 *)w->lienzo.bits)[k] = 0;
			}
			ensuciar(w, 0);
			presentar(w);
			traza("DirectDraw: la pantalla, para %x (%dx%d)", (u32)w, w->lienzo.an, w->lienzo.al);
		}
		llenar((HXPANT *)b, w);
		return 1;
	}
	case 1:                                   /* soltarla */
		if (juego && wnd((HWND)juego)) {
			Wnd *w = juego;
			juego = 0;
			w->estilo = antes.estilo;
			w->exestilo = antes.ex;
			w->r = antes.r;
			rehacer_ventana(w, 0);
			if (w->estilo & WS_VISIBLE)
				sys_ventana_op(2, w->vn, 1);
			w->nc_sucio = 1;
			invalidar(w, 0, 1);
		}
		juego = 0;
		return 1;
	case 2:                                   /* la paleta (en 32 bits no hace falta) */
		return 1;
	case 3:                                   /* esperar el retrazo (y lo pintado, a la pantalla justo después) */
	case 8: {                                 /* (MULTIMEDIA) presentar en el refresco siguiente: 1 de verdad, 2 a ritmo fijo */
		u32 r;
		if (juego) {
			marca_caja();
			presentar(juego);
		}
		r = sys_refresco(juego != 0);
		if (!r) {
			/* (un núcleo sin la 250: lo de antes) */
			if (op == 8)
				return 0;
			sys_dormir(1);
			return 1;
		}
		return op == 8 ? (i32)r : 1;
	}
	case 4:                                   /* ¿la sigue teniendo? (lo que pinte, a la pantalla en la vuelta siguiente) */
		if (!juego || !wnd((HWND)juego))
			return 0;
		marca_caja();
		return activa == juego || !activa;
	case 5: {                                 /* ¿en el retrazo? */
		static int v;
		u32 d[6];
		if (sys_info_refresco(d))
			return (d[0] & 2) ? 1 : 0;
		v = !v;
		return v;
	}
	case 9: {                                 /* (MULTIMEDIA) cómo es el refresco: 6 números a «a» (docs/MULTIMEDIA.md) */
		u32 *d = (u32 *)a;
		if (!sys_info_refresco(d))
			return 0;
		return 1;
	}
	case 6:                                   /* cómo se ve: el modo y la caja */
		memcpy(geo, (void *)a, sizeof geo);
		return 1;
	case 7:                                   /* cómo es la pantalla, sin tomarla */
		llenar((HXPANT *)a, 0);
		((HXPANT *)a)->lfb = 0;
		return 1;
	}
	return 0;
}

/* ---- (JUEGOS) la pantalla del juego: con una ventana a pantalla completa
 * (DirectDraw u OpenGL con ChangeDisplaySettings), para el programa la
 * pantalla es la de su modo (640 x 480...), aunque se vea agrandada y en
 * el centro: el ratón, GetSystemMetrics y lo de su ventana, en ese modo ---- */
int en_modo_juego(void) { return juego && wnd((HWND)juego) && geo[0] > 0 && geo[1] > 0 && geo[4] > 0 && geo[5] > 0; }
int es_del_juego(Wnd *w) { return en_modo_juego() && w && raiz_de(w) == juego; }
void modo_medida(i32 *an, i32 *al) { *an = geo[0]; *al = geo[1]; }
void real_a_modo(i32 *x, i32 *y)
{
	*x = (*x - geo[2]) * geo[0] / geo[4];
	*y = (*y - geo[3]) * geo[1] / geo[5];
	if (*x < 0) *x = 0;
	if (*y < 0) *y = 0;
	if (*x >= geo[0]) *x = geo[0] - 1;
	if (*y >= geo[1]) *y = geo[1] - 1;
}
void modo_a_real(i32 *x, i32 *y)
{
	*x = geo[2] + (*x * geo[4] + geo[4] / 2) / geo[0];
	*y = geo[3] + (*y * geo[5] + geo[5] / 2) / geo[1];
}

/* ---- (JUEGOS) el CD de sonido y si hay hilos de verdad: para WINMM.DLL de
 * Pentium (MCI «cdaudio», la mezcla en otro hilo). El CD es la llamada 134,
 * la del CD de música del núcleo (la misma del Reproductor; letra 0: el
 * primer lector). op 0: las pistas, a destino, como las da READ TOC (4
 * octetos y 8 por pista, con la del final, la AA): da los octetos, o un
 * error; op 1: n sectores de sonido (hasta 64) desde lba: da n * 2352 ---- */
struct toc_cd { u32 pistas, primera; struct { u32 lba; u8 control, numero, r1, r2; } e[100]; };
API(u32) HispaCDAudio(u32 op, u32 letra, void *destino, u32 lba, u32 n)
{
	u32 r, k = gc_suelta_todo();       /* (leer el CD tarda: los demás hilos, que sigan) */
	if (op == 0) {
		static struct toc_cd t;
		u8 *o = destino;
		u32 i, p;
		r = sc(134, letra, 0, LIN(&t));
		if (r == 0 && t.pistas > 0 && t.pistas < 100) {
			o[2] = (u8)t.e[0].numero;
			o[3] = (u8)t.e[t.pistas - 1].numero;
			for (i = 0, p = 4; i <= t.pistas; i++, p += 8) {
				o[p] = 0;
				o[p + 1] = 0x10 | (t.e[i].control & 0x0F);
				o[p + 2] = i == t.pistas ? 0xAA : t.e[i].numero;
				o[p + 3] = 0;
				o[p + 4] = (u8)(t.e[i].lba >> 24);
				o[p + 5] = (u8)(t.e[i].lba >> 16);
				o[p + 6] = (u8)(t.e[i].lba >> 8);
				o[p + 7] = (u8)t.e[i].lba;
			}
			o[0] = (u8)((p - 2) >> 8);
			o[1] = (u8)(p - 2);
			r = p;
		} else if (r == 0)
			r = E_NO_VALE;            /* (sin pistas) */
	} else {
		u32 dd[3];
		if (n == 0 || n > 64) r = E_NO_VALE;
		else {
			dd[0] = lba; dd[1] = n; dd[2] = LIN(destino);
			r = sc(134, letra, 1, LIN(dd));
			if (r == 0) r = n * 2352;
		}
	}
	gc_retoma(k);
	return r;
}
API(BOOL) HispaHilosDeVerdad(void) { return k_hilos; }

/* ---- las teclas y el ratón ---- */
static u8 mapa_bios[128];
static u8 bios[0x500];
API(u32) HispaDXEntrada(i32 op, u32 a, u32 b)
{
	static u32 m[16];
	u32 k;
	switch (op) {
	case 0:                                   /* las pulsadas (por su código de la BIOS) */
		{
			extern int leer_teclas(u32 *m, int de_dx);
			leer_teclas(m, 1);
		}
		for (k = 1; k < 128; k++)
			mapa_bios[k] = ((m[k >> 5] >> (k & 31)) & 1) || ((m[(k + 128) >> 5] >> ((k + 128) & 31)) & 1);
		return (u32)mapa_bios;
	case 4: {                                 /* las pulsadas desde la vez anterior (a «a», 128) */
		u8 *d = (u8 *)a;
		for (k = 0; k < 128; k++)
			d[k] = ((m[8 + (k >> 5)] >> (k & 31)) & 1) || ((m[8 + ((k + 128) >> 5)] >> ((k + 128) & 31)) & 1);
		return 1;
	}
	case 1: {                                 /* el ratón: x, y (del modo) y los botones */
		i32 d[3], *r = (i32 *)a;
		sys_ventana_op(6, 0, LIN(d));
		if (juego && geo[4] && geo[5]) {
			r[0] = (d[0] - geo[2]) * geo[0] / geo[4];
			r[1] = (d[1] - geo[3]) * geo[1] / geo[5];
		} else {
			r[0] = d[0];
			r[1] = d[1];
		}
		r[2] = d[2] & 7;
		return 1;
	}
	case 2: {                                 /* (MULTIMEDIA) un mando USB (la 250, 5): a, cuál (0xFF y 0xFE: el 0 y el 1 de WINMM); b, su estado como el de HSPJOY */
		u32 d[16], k;
		u8 *m = (u8 *)b;
		static const u8 cruz[9] = { 1, 1 | 8, 8, 2 | 8, 2, 2 | 4, 4, 1 | 4, 0 };   /* arriba 1, abajo 2, izquierda 4, derecha 8 */
		k = a >= 0xF0 ? 0xFF - a : a;
		if (!b || !sys_mm() || ES_ERROR(sc(250, 5, k, LIN(d))) || !d[0])
			return 0;
		memset(m, 0, 32);
		m[0] = 3;                         /* tipo: un mando USB */
		m[1] = 1;                         /* presente */
		m[2] = (u8)(d[1] > 6 ? 6 : d[1]);
		m[3] = (u8)(d[2] > 16 ? 16 : d[2]);
		for (k = 0; k < 6; k++)
			m[8 + k] = (u8)(((i32)d[8 + k] + 32768) >> 8);
		m[14] = cruz[d[7] > 8 ? 8 : d[7]];
		m[16] = (u8)d[6];
		m[17] = (u8)(d[6] >> 8);
		return 1;
	}
	case 6: {                                 /* (MULTIMEDIA) los sucesos con hora: a, {desde, caben, adónde, perdidos}; con a = 0, ¿los hay? */
		u32 *p = (u32 *)a;
		if (!a)
			return sys_mm() ? 1 : 0;
		return sys_sucesos_mm(&p[0], (SucesoMM *)p[2], p[1], &p[3]);
	}
	case 7: {                                 /* (MULTIMEDIA) la resolución que pide el programa (timeBeginPeriod; 0: timeEndPeriod) */
		extern u32 periodo_pedido;
		periodo_pedido = a ? a : 10;
		return sys_mm() ? 1 : 0;
	}
	case 5: {                                 /* (JUEGOS) lo movido de verdad (dx, dy), sin el borde */
		extern BOOL WINAPI HispaRatonMovido(i32 *dx, i32 *dy);
		i32 *r = (i32 *)a;
		return HispaRatonMovido(&r[0], &r[1]) ? 1 : 0;
	}
	case 3:                                   /* «la memoria de la BIOS» (la hora: 0x46C) */
		*(u32 *)(bios + 0x46C) = sys_tics() * 182 / 1000;
		return (u32)bios;
	}
	return 0;
}

/* ---- (SONIDO) el sonido: un canal de Hispa-Pentium; sin tarjeta, una de
 * mentira de 8 bits a 22.050 Hz, en silencio ---- */
#define SC_ABRIR_CANAL 190
#define SC_DAR 191
#define SC_CANAL 192
#define C_VACIAR 3
#define C_EN_COLA 4
#define TROZO_SND 8192                 /* 2.048 tramas de 16 bits en estéreo */
#define EN_COLA_MAX (3 * TROZO_SND)    /* (unos 130 ms: lo que un juego puede ir por delante) */
static u32 canal_snd;                  /* 0: aún no se ha mirado; 0xFFFFFFFF: no hay tarjeta */
static int hay_canal(void)
{
	if (!canal_snd) {
		u32 c = sc(SC_ABRIR_CANAL, 48000, 2 | 16 << 8, 0);
		canal_snd = ES_ERROR(c) || c > 64 ? 0xFFFFFFFF : c;
		traza("DirectSound/WinMM: %s", canal_snd == 0xFFFFFFFF ? "no hay tarjeta de sonido (en silencio)" : "el canal de sonido, abierto");
	}
	return canal_snd != 0xFFFFFFFF;
}
static u32 cola_hasta;          /* (ms) cuándo acaba lo que se le ha dado (sin tarjeta) */
static u32 dados_snd;           /* (MULTIMEDIA) los octetos que han entrado en el canal */
#define C_SONADOS 8
API(i32) HispaDXSonido(i32 op, u32 a, u32 b, u32 c)
{
	u32 ahora = sys_tics() * 10;
	(void)c;
	if (op == 4) {
		/* (HL) el volumen general del sistema (el de SONIDO.BIN, la 193, 1):
		 * a = 0xFFFFFFFF lo pregunta; si no, lo pone (de 0 a 100). Da
		 * 0x100 + el volumen (el mezclador de WINMM); 0 si no hay servicio */
		u32 v = sc(193, 1, 0, a == 0xFFFFFFFF ? 0xFFFFFFFF : a > 100 ? 100 : a);
		if (ES_ERROR(v) || v > 100)
			return 0;
		return (i32)(0x100 | v);
	}
	if (hay_canal()) {
		switch (op) {
		case 0:
			return 3;                         /* «AC'97»: 48 kHz, 16 bits, estéreo */
		case 1: {                             /* un trozo: b octetos en a */
			u32 n = sc(SC_DAR, canal_snd, LIN(a), b);
			if (!ES_ERROR(n))
				dados_snd += n;
			return 1;
		}
		case 2: {                             /* cuántos trozos caben sin esperar */
			u32 n = sc(SC_CANAL, canal_snd, C_EN_COLA, 0);
			if (ES_ERROR(n) || n >= EN_COLA_MAX)
				return 0;
			return (EN_COLA_MAX - n) / TROZO_SND;
		}
		case 3:
			sc(SC_CANAL, canal_snd, C_VACIAR, 0);
			return 1;
		case 5: {                             /* (MULTIMEDIA) lo sonado de verdad: a, {sonadas, dadas, hz} en tramas */
			u32 *d = (u32 *)a, n = sc(SC_CANAL, canal_snd, C_SONADOS, 0);
			if (ES_ERROR(n))
				return 0;             /* (un núcleo o un SONIDO.BIN de antes) */
			d[0] = n / 4;
			d[1] = dados_snd / 4;
			d[2] = 48000;
			return 1;
		}
		}
		return 0;
	}
	switch (op) {
	case 0:
		return 1;                             /* «una Sound Blaster de 8 bits» */
	case 1: {                                 /* un trozo: b muestras */
		u32 ms = b * 1000 / 22050;
		if ((i32)(cola_hasta - ahora) < 0)
			cola_hasta = ahora;
		cola_hasta += ms;
		return 1;
	}
	case 2: {                                 /* cuántos trozos caben sin esperar (de 4.096 muestras: 186 ms) */
		i32 falta = (i32)(cola_hasta - ahora);
		if (falta <= 0)
			return 2;
		return falta < 186 ? 1 : 0;
	}
	case 3:
		cola_hasta = ahora;
		return 1;
	}
	return 0;
}

/* ---- la función del programa ---- */
/* (la de WINMM: stdcall con cuatro argumentos, que no mira) */
static i32 (WINAPI *f_tic)(i32, i32, i32, i32);
static void tic(void)
{
	if (f_tic)
		f_tic(0, 0, 0, 0);
}
API(i32) HispaDXTic(void *f)
{
	f_tic = f;
	tic_dx_prog = tic;
	return 1;
}

/* [GL] El puente de OPENGL32.DLL (HispaGL, w32/gl/; docs/486/OPENGL.md): en
 * Windows, SwapBuffers y las de los formatos de punto son de GDI32, que llama a
 * OPENGL32; aquí OPENGL32 da su función al cargarse (HispaGLPuente) y estas le
 * pasan la llamada (op, a, b, c), como Hispa Ventanas en Hispa-486
 * (ventanas/win32gl.inc). ChangeDisplaySettingsA (user32.c) también. */
static u32 (WINAPI *gl_puente)(u32, u32, u32, u32);
u32 gl_llama(u32 op, u32 a, u32 b, u32 c) { return gl_puente ? gl_puente(op, a, b, c) : 0; }
/* == GDI32 == */
API(i32) HispaGLPuente(void *f) { gl_puente = (u32 (WINAPI *)(u32, u32, u32, u32))f; return 1; }
API(i32) SwapBuffers(HDC h) { return (i32)gl_llama(1, (u32)h, 0, 0); }
API(i32) ChoosePixelFormat(HDC h, const void *p) { return (i32)gl_llama(2, (u32)h, (u32)p, 0); }
API(i32) SetPixelFormat(HDC h, i32 n, const void *p) { return (i32)gl_llama(3, (u32)h, (u32)n, (u32)p); }
API(i32) DescribePixelFormat(HDC h, i32 n, u32 t, void *p) { (void)h; return (i32)gl_llama(4, (u32)n, t, (u32)p); }
API(i32) GetPixelFormat(HDC h) { return (i32)gl_llama(5, (u32)h, 0, 0); }
API(i32) GetDeviceGammaRamp(HDC h, void *r) { (void)h; (void)r; return 0; }   /* (el brillo: «no se puede») */
API(i32) SetDeviceGammaRamp(HDC h, void *r) { (void)h; (void)r; return 0; }
