/* remoto.c - la consola remota de Hispa-ARM (0.0.3): el mismo intérprete de
 * órdenes que por la serie, por TCP en el puerto 2323, con líneas UTF-8
 * (vale `nc`, PuTTY en modo «Raw» o «Telnet», y arm/herramientas/
 * hispa_remoto.py). NO es SSH (eso es la etapa 5): VIAJA SIN CIFRAR y es
 * solo para la red de casa. Por eso:
 *  - solo se abre si cmdline.txt trae «hispa.clave=…» (de 8 a 64 letras
 *    visibles); sin clave, el puerto ni contesta (RST) y la pantalla lo dice;
 *  - solo acepta conexiones de la misma subred o de direcciones privadas
 *    (RFC 1918); las demás, RST;
 *  - la clave se pide al entrar y se compara en un tiempo que no depende de
 *    dónde difiere; tras 3 claves malas (contando todas las conexiones) se
 *    frena: 5 s, 10, 20… hasta 5 minutos sin dejar entrar a nadie;
 *  - una sola sesión a la vez (al que llega mientras, se le dice quién
 *    está y se le cierra); se corta tras 10 minutos sin teclear
 *    («hispa.inactividad=» en segundos, de 10 a 600, para las pruebas);
 *  - lo que se ejecuta desde la red se apunta en la consola de la serie
 *    (y en la pantalla) con la dirección de quien lo manda.
 * Telnet (RFC 854/855): al conectar, el servidor ofrece WILL ECHO y WILL
 * SGA (0.0.6, H-5 de la auditoría): un telnet de verdad (el de Windows,
 * PuTTY en «Telnet») deja de repetir en su pantalla lo que se teclea, así
 * que la clave no se ve; y como la consola repite ella misma cada letra,
 * eso vale también después (si se volviera a WONT ECHO, el telnet
 * repetiría y cada letra saldría dos veces). Las demás negociaciones se
 * rechazan (WONT/DONT).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"
#include "actualiza.h"

#define MAX_FALLOS_SESION 3
#define ESPERA_CLAVE_S    60

static char clave[65];
static int abierta;
static const char *motivo = "sin tarjeta de red";
static u32 inactividad = 600;

static Consola con_remota;
static TcpConexion *sesion;
static int fase;			/* 0: pide la clave; 1: dentro */
static u64 desde_s;
static char escrita[66];
static int escrita_n, escrita_cr, fallos_sesion;
static u32 fallos, sesiones, rechazadas;
static u64 frenada_hasta;
static Telnet telnet;

/* lo llegado se guarda aquí y se atiende desde el bucle (y no dentro de
 * otra orden que esté sondeando la red, como «ping») */
static u8 entrada[2048];
static u32 ent_mete, ent_saca;
static int ocupado;

/* lo que sale se junta y se manda de una vez */
static u8 salida[2048];
static int sal_n;
static u64 atasco_ms;		/* desde cuándo no sale nada (0: sale bien) */
#define ATASCO_ESPERA_MS 300	/* lo más que se espera, de una vez, sin avanzar */
#define ATASCO_CORTA_S   15	/* sin poder mandar nada: se corta la sesión */

/* 0.0.6 (H-1 de la auditoría): antes se esperaba hasta ~10 s a que la otra
 * punta abriera la ventana, también antes de la clave: un equipo con la
 * ventana a cero congelaba la pantalla, la serie y la vigilancia del calor.
 * Ahora: antes de la clave, nunca se espera; dentro, como mucho 300 ms SIN
 * AVANCE (mientras la otra punta va confirmando, se sigue, para que una
 * orden larga salga entera) y, si se atasca, ya no se espera más: lo que
 * no cabe se queda en salida[] para la siguiente vuelta del bucle, y si en
 * 15 s no sale nada, se corta la sesión (remoto_segundo). */
static void vacia_salida(void)
{
	if (!sesion) {
		sal_n = 0;
		return;
	}
	int k = 0;
	u64 tope = 0;
	while (k < sal_n && sesion) {
		int r = tcp_escribe(sesion, salida + k, sal_n - k);
		k += r;
		if (k >= sal_n)
			break;
		if (r > 0)
			tope = 0;			/* avanza: el plazo empieza otra vez */
		if (fase != 1 || atasco_ms)
			break;				/* no se espera */
		u64 t = red_ms();
		if (!tope)
			tope = t + ATASCO_ESPERA_MS;
		if (t >= tope) {
			atasco_ms = t;
			break;
		}
		red.nic->sondea();
		tcp_sondea();
		espera_us(1000);
	}
	if (!sesion) {
		sal_n = 0;
		return;
	}
	if (k > sal_n)
		k = sal_n;
	if (k < sal_n && !atasco_ms)
		atasco_ms = red_ms();		/* no cupo todo (antes de la clave, sin esperar) */
	for (int i = k; i < sal_n; i++)
		salida[i - k] = salida[i];
	sal_n -= k;
	if (sal_n == 0)
		atasco_ms = 0;
	else if (k > 0 && atasco_ms)
		atasco_ms = red_ms();			/* algo ha salido: cuenta otra vez */
}

static void letra(char c)
{
	if (sal_n >= (int)sizeof salida)
		vacia_salida();
	if (sal_n >= (int)sizeof salida)
		return;			/* atascada y llena: se pierde (y se cortará) */
	salida[sal_n++] = (u8)c;
}

static void dice(const char *f, ...)
{
	char b[256];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	for (const char *p = b; *p; p++) {
		if (*p == '\n')
			letra('\r');
		letra(*p);
	}
}

static void apunta(const char *f, ...)
{
	char b[200];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	consola_aviso(b);
}

static void acaba(void);

static int acepta(u32 ip, u16 puerto)
{
	(void)puerto;
	char b[20];
	if (!abierta || !red.ip)
		return 0;
	if (!ip_permitida(ip, red.ip, red.mascara, red.sin_dhcp)) {
		rechazadas++;
		ip_texto(b, sizeof b, ip);
		apunta("Consola remota: rechazada %s (no es de la red local).", b);
		return 0;
	}
	return 1;
}

static void abre(TcpConexion *c)
{
	char b[20], m[80];
	ip_texto(b, sizeof b, c->ip);
	if (sesion && sesion != c) {
		char otra[20];
		ip_texto(otra, sizeof otra, sesion->ip);
		formato(m, sizeof m, "Ya hay una sesión abierta (desde %s). Inténtelo más tarde.\r\n", otra);
		tcp_escribe(c, (const u8 *)m, (int)largo(m));
		tcp_suelta(c);
		c->dato = (void *)1;
		return;
	}
	u64 s = segundos_encendido();
	if (s < frenada_hasta) {
		formato(m, sizeof m, "Demasiadas claves malas: espere %u s.\r\n", (u32)(frenada_hasta - s));
		tcp_escribe(c, (const u8 *)m, (int)largo(m));
		tcp_suelta(c);
		c->dato = (void *)1;
		return;
	}
	sesion = c;
	fase = 0;
	desde_s = s;
	escrita_n = 0;
	escrita_cr = 0;
	fallos_sesion = 0;
	memset(&telnet, 0, sizeof telnet);
	/* H-5: «el eco lo hago yo» (y letra a letra), antes de pedir la clave */
	telnet.nuestras = (1u << TELNET_ECO) | (1u << TELNET_SGA);
	ent_mete = ent_saca = 0;
	sal_n = 0;
	atasco_ms = 0;
	sesiones++;
	apunta("Consola remota: conexión desde %s (pidiendo la clave).", b);
	static const u8 ofrece[] = { 255, 251, TELNET_ECO, 255, 251, TELNET_SGA };	/* IAC WILL … */
	for (unsigned i = 0; i < sizeof ofrece; i++)
		letra((char)ofrece[i]);
	dice("Hispa-ARM %s «de pruebas»: consola remota.\n", HISPA_ARM_VERSION);
	dice("Viaja SIN CIFRAR: solo para la red de casa.\n");
	dice("Clave: ");
	vacia_salida();
}

static void llega(TcpConexion *c, const u8 *d, int n)
{
	if (c != sesion)
		return;
	if (n == 0) {			/* la otra punta ha cerrado */
		acaba();
		return;
	}
	for (int i = 0; i < n; i++) {
		u32 sig = (ent_mete + 1) % sizeof entrada;
		if (sig == ent_saca)
			break;		/* lleno: lo demás se pierde */
		entrada[ent_mete] = d[i];
		ent_mete = sig;
	}
}

static void cerrada(TcpConexion *c)
{
	if (c != sesion)
		return;
	char b[20];
	ip_texto(b, sizeof b, c->ip);
	sesion = 0;
	sal_n = 0;
	apunta("Consola remota: %s se ha ido.", b);
	actualiza_sesion_cerrada();	/* si estaba mandando un paquete, se tira */
}

/* acabar la sesión: lo pendiente sale y luego el FIN; la sesión queda
 * libre ya (no al acabar TCP) */
static void acaba(void)
{
	if (!sesion)
		return;
	vacia_salida();
	TcpConexion *c = sesion;
	cerrada(c);
	tcp_suelta(c);
}

/* H-4: lo que cabe en entrada[] (la ventana que anuncia TCP) */
static int libre(TcpConexion *c)
{
	if (c != sesion)
		return TCP_RX;		/* la que se cierra («ocupada»): da igual */
	return (int)((ent_saca + sizeof entrada - ent_mete - 1) % sizeof entrada);
}

static const TcpServidor servidor = { REMOTO_PUERTO, acepta, abre, llega, cerrada, libre };

static void sale_remota(char c) { letra(c); }

static void clave_lista(void)
{
	char b[20];
	escrita[escrita_n] = 0;
	ip_texto(b, sizeof b, sesion->ip);
	int bien = clave_igual(escrita, clave);
	memset(escrita, 0, sizeof escrita);
	escrita_n = 0;
	if (bien) {
		fallos = 0;
		fase = 1;
		dice("\nBienvenido. Es la misma consola que la de la serie («ayuda»).\n");
		dice("Para acabar: «salir» o Ctrl+D. Se corta tras %u min sin teclear.\n",
		     (inactividad + 59) / 60);
		consola_inicia(&con_remota, sale_remota);
		con_remota.remota = 1;
		con_remota.ctrl_d = remoto_sal;
		int sin_leer = charla_sin_leer();
		if (sin_leer)
			dice("Hay %d mensaje%s de la pantalla sin leer: escriba «mensajes».\n",
			     sin_leer, sin_leer == 1 ? "" : "s");
		apunta("Consola remota: entra %s.", b);
		return;
	}
	fallos++;
	fallos_sesion++;
	apunta("Consola remota: clave mala desde %s (%u seguidas).", b, fallos);
	if (fallos >= 3) {
		u32 e = 5u << (fallos - 3 > 6 ? 6 : fallos - 3);
		if (e > 300)
			e = 300;
		frenada_hasta = segundos_encendido() + e;
		dice("\nClave incorrecta. Demasiadas: espere %u s.\n", e);
		vacia_salida();
		acaba();
		return;
	}
	if (fallos_sesion >= MAX_FALLOS_SESION) {
		dice("\nClave incorrecta.\n");
		vacia_salida();
		acaba();
		return;
	}
	dice("\nClave incorrecta.\nClave: ");
}

static void octeto(u8 c)
{
	u8 r[3];
	int nr;
	int x = telnet_filtra(&telnet, c, r, &nr);
	if (nr)
		for (int i = 0; i < nr; i++)
			letra((char)r[i]);
	if (x < 0)
		return;
	if (fase == 1) {
		if (x == '\n' && escrita_cr) {	/* el \n del \r\n de la clave */
			escrita_cr = 0;
			return;
		}
		escrita_cr = 0;
		consola_octeto(&con_remota, x);
		return;
	}
	/* la clave: sin eco, hasta Intro (\r, \n, \r\n o \r\0) */
	if (x == '\r' || x == '\n') {
		if (x == '\n' && escrita_cr) {
			escrita_cr = 0;
			return;
		}
		escrita_cr = x == '\r';
		clave_lista();
		return;
	}
	escrita_cr = 0;
	if (x == 0x7F || x == 0x08) {
		if (escrita_n)
			escrita_n--;
	} else if (x >= 0x20 && x < 0x7F && escrita_n < 65)
		escrita[escrita_n++] = (char)x;
}

void remoto_sondea(void)
{
	if (ocupado || !sesion)
		return;
	ocupado = 1;
	while (ent_saca != ent_mete && sesion) {
		if (fase == 1 && actualiza_binario()) {
			/* 0.0.7: en modo binario («actualiza recibe») lo que llega
			 * NO pasa por el filtro de telnet ni por la consola: va
			 * crudo al receptor (S-7: un 0xFF es un 0xFF y un «\r\n»
			 * son dos octetos), que gasta solo lo que le falta */
			u32 n = ent_mete >= ent_saca ? ent_mete - ent_saca : (u32)sizeof entrada - ent_saca;
			int usados = actualiza_octetos(entrada + ent_saca, (int)n);
			ent_saca = (ent_saca + (u32)usados) % sizeof entrada;
			if (actualiza_por_rematar())
				actualiza_remata();	/* comprueba; si sobran octetos, cierra (K-2) */
			else if (!usados && actualiza_binario())
				break;
			continue;
		}
		u8 c = entrada[ent_saca];
		ent_saca = (ent_saca + 1) % sizeof entrada;
		octeto(c);
	}
	vacia_salida();
	if (sesion)
		tcp_ventana(sesion);	/* H-4: lo leído deja sitio */
	ocupado = 0;
}

void remoto_segundo(void)
{
	if (!sesion)
		return;
	if (atasco_ms && red_ms() >= atasco_ms + ATASCO_CORTA_S * 1000ULL) {
		/* la otra punta no recibe nada (ventana a cero): fuera, sin FIN
		 * (no saldría) */
		TcpConexion *c = sesion;
		apunta("Consola remota: cortada (%u s sin poder mandarle nada).", ATASCO_CORTA_S);
		cerrada(c);
		c->srv = 0;
		tcp_corta(c);
		return;
	}
	if (sal_n)
		vacia_salida();
	u64 s = segundos_encendido();
	if (fase == 0 && s >= desde_s + ESPERA_CLAVE_S) {
		dice("\nSe acabó el tiempo para la clave.\n");
		vacia_salida();
		acaba();
	} else if (fase == 1 && !actualiza_binario() && s >= con_remota.ultima + inactividad) {
		dice("\r\nSe corta: %u min sin teclear.\n", (inactividad + 59) / 60);
		vacia_salida();
		apunta("Consola remota: cortada por inactividad.");
		acaba();
	}
}

/* la orden «salir» (o Ctrl+D) */
void remoto_sal(void)
{
	if (con_actual->remota && sesion) {
		con_texto("Hasta luego.\n");
		vacia_salida();
		acaba();
	} else
		con_dice("«salir» es para acabar la consola remota (esta es la de la serie).");
}

void remoto_vacia(void)
{
	if (!sesion)
		return;
	vacia_salida();
	u64 fin = red_ms() + 300;
	while (red_ms() < fin) {
		red.nic->sondea();
		tcp_sondea();
	}
}

/* ---- 0.0.7: lo que el receptor de paquetes (actualiza.c) necesita ---- */

void remoto_dice(const char *f, ...)
{
	char b[320];
	va_list a;
	if (!sesion)
		return;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	for (const char *p = b; *p; p++) {
		if (*p == '\n')
			letra('\r');
		letra(*p);
	}
	vacia_salida();
}

void remoto_echa(void) { acaba(); }

/* antes del salto en caliente: adiós, el FIN, y un rato para que salga */
void remoto_despide(void)
{
	if (!sesion)
		return;
	vacia_salida();
	acaba();
	u64 fin = red_ms() + 300;
	while (red_ms() < fin) {
		red.nic->sondea();
		tcp_sondea();
	}
}

void remoto_tira_entrada(void) { ent_saca = ent_mete; }
int remoto_pendientes(void) { return (int)((ent_mete + sizeof entrada - ent_saca) % sizeof entrada); }
void remoto_toca(void) { con_remota.ultima = segundos_encendido(); }
u32 remoto_ip_num(void) { return sesion ? sesion->ip : 0; }

/* para cada línea ejecutada desde la red: queda apuntada en la serie */
void remoto_apunta_orden(const char *linea)
{
	if (!sesion)
		return;
	char b[20];
	ip_texto(b, sizeof b, sesion->ip);
	apunta("Remota (%s)> %s", b, linea);
}

/* 0.0.6: un aviso (un mensaje de la pantalla) en la consola remota, sin
 * romper la línea que se esté escribiendo allí */
void remoto_aviso(const char *s)
{
	if (!sesion || fase != 1)
		return;
	consola_aviso_crudo(&con_remota, s);
	vacia_salida();
}

const char *remoto_ip(char *b, int n)
{
	if (sesion)
		ip_texto(b, n, sesion->ip);
	else if (n > 0)
		b[0] = 0;
	return b;
}

/* si en s sale la clave (alguien la escribió en la pantalla), se cambia por
 * «clave»: ni el diario ni el buzón la guardan nunca (clave_tapa, redpura.c) */
void remoto_tapa_clave(char *s, int n)
{
	clave_tapa(s, n, clave);
}

/* D-1 (0.0.7): cuántos octetos del final de s[0..n) son el COMIENZO de la
 * clave (de «minimo» letras o más): para no cortar una línea del diario en
 * medio de la clave y dejar un trozo a la vista */
int remoto_cola_clave(const char *s, int n, int minimo)
{
	return clave_cola(s, n, clave, minimo);
}

int remoto_abierta(void) { return abierta; }
int remoto_conectado(void) { return sesion && fase == 1; }

const char *remoto_estado(char *b, int n)
{
	char ip[20];
	if (!abierta) {
		formato(b, n, "cerrada: %s", motivo);
		return b;
	}
	if (!red.ip) {
		formato(b, n, "puerto %u, esperando dirección IP", REMOTO_PUERTO);
		return b;
	}
	u64 s = segundos_encendido();
	if (sesion) {
		ip_texto(ip, sizeof ip, sesion->ip);
		formato(b, n, "puerto %u, %s %s", REMOTO_PUERTO,
			fase ? "conectado desde" : "pidiendo la clave a", ip);
	} else if (s < frenada_hasta)
		formato(b, n, "puerto %u, frenada %u s (claves malas)", REMOTO_PUERTO,
			(u32)(frenada_hasta - s));
	else
		formato(b, n, "puerto %u, nadie conectado", REMOTO_PUERTO);
	return b;
}

void remoto_inicia(void)
{
	char b[80];
	int hay = arranque_valor("hispa.clave", b, sizeof b);
	if (arranque_valor("hispa.inactividad", escrita, sizeof escrita)) {
		u32 v = 0;
		for (const char *p = escrita; *p >= '0' && *p <= '9'; p++)
			v = v * 10 + (u32)(*p - '0');
		if (v >= 10 && v <= 600)
			inactividad = v;
		memset(escrita, 0, sizeof escrita);
	}
	if (!hay || !b[0]) {
		motivo = "falta la clave (hispa.clave= en cmdline.txt)";
		serie_dice("Consola remota: CERRADA (no hay «hispa.clave=…» en cmdline.txt; mire el LEEME).");
	} else if (!clave_valida(b)) {
		motivo = "la clave no vale (de 8 a 64 letras, sin espacios)";
		serie_dice("Consola remota: CERRADA (la clave de cmdline.txt no vale: de 8 a 64 letras y números, sin espacios ni tildes).");
	} else {
		memcpy(clave, b, sizeof clave - 1);
		clave[sizeof clave - 1] = 0;
		abierta = 1;
		tcp_escucha(&servidor);
		serie_dice("Consola remota: abierta en el puerto %u (con clave; solo la red local).", REMOTO_PUERTO);
	}
	memset(b, 0, sizeof b);
}
