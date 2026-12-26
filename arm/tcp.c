/* tcp.c - TCP de servidor para Hispa-ARM (0.0.3): lo justo para una consola
 * remota, sin dejar de ser TCP de verdad (RFC 793, con lo que corrige RFC
 * 1122; el plazo de repetición, RFC 6298):
 *  - escuchar en un puerto; ante un SYN se pregunta al servidor si acepta a
 *    esa dirección (si no, RST), y se contesta SYN+ACK con la MSS;
 *  - lo que llega en orden se da al servidor enseguida (y se confirma); lo
 *    que llega desordenado o repetido se tira y se confirma lo esperado (la
 *    otra punta lo repite); la ventana que se anuncia es lo que de verdad
 *    le cabe al servidor (hasta 2 KiB), y solo se confirma lo que se le ha
 *    dado (0.0.6, H-4 de la auditoría: antes, 2 KiB fijos, y lo que no le
 *    cabía se perdía ya confirmado); al leer, tcp_ventana() la reabre;
 *  - lo que se manda va a un anillo de 16 KiB y sale en trozos de la MSS,
 *    lo que deje la ventana de la otra punta; con la ventana a cero, la
 *    pregunta de un octeto al vencer el plazo;
 *  - la repetición: el plazo empieza en 1 s y se dobla cada vez (hasta
 *    60 s); a las 8 repeticiones la conexión se corta (RST);
 *  - una conexión a medias (SYN recibido sin el ACK final) dura como mucho
 *    10 s (0.0.6, H-3 de la auditoría: antes ~4 min, y con TCP_CONEXIONES
 *    de ellas no entraba nadie);
 *  - el cierre: FIN en los dos sentidos (FIN_WAIT_1/2, CLOSING, CLOSE_WAIT,
 *    LAST_ACK) y TIME_WAIT de 2 s; RST a lo que no tiene conexión.
 * Pocas conexiones a la vez (TCP_CONEXIONES): la consola remota usa una y
 * otra para decir «ocupada» a quien llegue mientras tanto.
 * El diseño sigue el TCP de Hispa-64 (castel/nucleo64/tcp64.cas), mucho
 * más completo, sin su código (es Castel x86-64).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"

enum { T_CERRADA, T_SYN_RECIBIDO, T_ESTABLECIDA, T_CLOSE_WAIT, T_LAST_ACK,
       T_FIN_WAIT_1, T_FIN_WAIT_2, T_CLOSING, T_TIME_WAIT };
static const char *const nombres[] = { "cerrada", "SYN recibido", "establecida",
	"CLOSE_WAIT", "LAST_ACK", "FIN_WAIT_1", "FIN_WAIT_2", "CLOSING", "TIME_WAIT" };
const char *tcp_estado_nombre(int e) { return e >= 0 && e <= T_TIME_WAIT ? nombres[e] : "?"; }

#define F_FIN 1
#define F_SYN 2
#define F_RST 4
#define F_PSH 8
#define F_ACK 16
#define RTO_INI 1000
#define RTO_MAX 60000
#define REPETICIONES 8
#define SYN_ESPERA_MS 10000	/* lo que dura una conexión a medias */

static TcpConexion con[TCP_CONEXIONES];
static const TcpServidor *servidores[4];
static u32 enviados[TCP_CONEXIONES];	/* datos en vuelo (enviados sin confirmar) */

void tcp_escucha(const TcpServidor *s)
{
	for (int i = 0; i < 4; i++)
		if (!servidores[i]) {
			servidores[i] = s;
			return;
		}
}

int tcp_abiertas(void)
{
	int k = 0;
	for (int i = 0; i < TCP_CONEXIONES; i++)
		k += con[i].estado != T_CERRADA && con[i].estado != T_TIME_WAIT;
	return k;
}

/* para la orden «red»: las conexiones que hay */
void tcp_lista(void)
{
	char b[20];
	for (int i = 0; i < TCP_CONEXIONES; i++) {
		TcpConexion *c = &con[i];
		if (c->estado == T_CERRADA)
			continue;
		ip_texto(b, sizeof b, c->ip);
		con_dice("TCP:          %s:%u -> %u, %s", b, c->puerto, c->local, nombres[c->estado]);
	}
}

static int idx(TcpConexion *c) { return (int)(c - con); }

/* la ventana: lo que le cabe al servidor (hasta TCP_RX) */
static u32 ventana(TcpConexion *c)
{
	if (!c || !c->srv || !c->srv->libre)
		return TCP_RX;
	int l = c->srv->libre(c);
	if (l < 0)
		l = 0;
	return (u32)l > TCP_RX ? TCP_RX : (u32)l;
}

/* un segmento: flags, su número, y n octetos del anillo desde «desde» */
static void manda(u32 ip, u16 local, u16 remoto, u32 seq, u32 ack, int flags,
		  TcpConexion *c, u32 desde, int n, int con_mss)
{
	u8 s[20 + 4 + 1460];
	int h = con_mss ? 24 : 20;
	if (n > 1460)
		n = 1460;
	pon16(s, local);
	pon16(s + 2, remoto);
	pon32be(s + 4, seq);
	pon32be(s + 8, (flags & F_ACK) ? ack : 0);
	s[12] = (u8)((h / 4) << 4);
	s[13] = (u8)flags;
	u32 w = ventana(c);
	if (c)
		c->rcv_wnd = w;
	pon16(s + 14, (u16)w);
	pon16(s + 16, 0);
	pon16(s + 18, 0);
	if (con_mss) {
		s[20] = 2; s[21] = 4;
		pon16(s + 22, 1460);
	}
	for (int i = 0; i < n; i++)
		s[h + i] = c->tx[(desde + (u32)i) % TCP_TX];
	u8 ps[12];
	pon32be(ps, red.ip);
	pon32be(ps + 4, ip);
	ps[8] = 0;
	ps[9] = 6;
	pon16(ps + 10, (u16)(h + n));
	pon16(s + 16, suma_final(suma_parcial(s, h + n, suma_parcial(ps, 12, 0))));
	red_envia_ip(ip, 6, s, h + n);
}

static void manda_c(TcpConexion *c, int flags, u32 seq, u32 desde, int n, int con_mss)
{
	manda(c->ip, c->local, c->puerto, seq, c->rcv_nxt, flags, c, desde, n, con_mss);
}

static void libera(TcpConexion *c, int avisa)
{
	const TcpServidor *s = c->srv;
	int estaba = c->estado != T_CERRADA;
	c->estado = T_CERRADA;
	enviados[idx(c)] = 0;
	if (avisa && estaba && s && s->cerrada)
		s->cerrada(c);
	c->srv = 0;
	c->dato = 0;
}

/* el servidor ya no sabrá más de ella (se le avisa una vez) */
static void suelta_srv(TcpConexion *c)
{
	const TcpServidor *sv = c->srv;
	c->srv = 0;
	if (sv && sv->cerrada)
		sv->cerrada(c);
}

static void a_time_wait(TcpConexion *c)
{
	c->estado = T_TIME_WAIT;
	c->espera_ms = red_ms() + 2000;
	suelta_srv(c);
}

/* cerrar sin que el servidor sepa nada más: lo que quede se manda y luego
 * el FIN; la conexión acaba sola */
void tcp_suelta(TcpConexion *c)
{
	c->srv = 0;
	tcp_cierra(c);
}

static void arma_plazo(TcpConexion *c)
{
	c->plazo_ms = red_ms() + c->rto_ms;
}

/* lo que se pueda mandar: datos (lo que deje la ventana) y el FIN */
static void empuja(TcpConexion *c)
{
	if (c->estado != T_ESTABLECIDA && c->estado != T_CLOSE_WAIT)
		return;
	u32 *env = &enviados[idx(c)];
	while (c->tx_n > *env && c->snd_wnd > *env) {
		u32 n = c->tx_n - *env;
		if (n > c->mss)
			n = c->mss;
		if (n > c->snd_wnd - *env)
			n = c->snd_wnd - *env;
		if (*env == 0)
			arma_plazo(c);
		manda_c(c, F_ACK | F_PSH, c->snd_nxt, c->tx_ini + *env, (int)n, 0);
		*env += n;
		c->snd_nxt += n;
	}
	if (c->fin_pedido && !c->fin_enviado && c->tx_n == *env) {
		if (*env == 0)
			arma_plazo(c);
		manda_c(c, F_ACK | F_FIN, c->snd_nxt, 0, 0, 0);
		c->snd_nxt++;
		c->fin_enviado = 1;
		c->estado = c->estado == T_ESTABLECIDA ? T_FIN_WAIT_1 : T_LAST_ACK;
	}
}

int tcp_libre(TcpConexion *c)
{
	return (int)(TCP_TX - c->tx_n);
}

int tcp_escribe(TcpConexion *c, const u8 *d, int n)
{
	if (c->estado != T_ESTABLECIDA && c->estado != T_CLOSE_WAIT)
		return 0;
	if (c->fin_pedido)
		return 0;
	int k = 0;
	while (k < n && c->tx_n < TCP_TX) {
		c->tx[(c->tx_ini + c->tx_n) % TCP_TX] = d[k++];
		c->tx_n++;
	}
	empuja(c);
	return k;
}

void tcp_cierra(TcpConexion *c)
{
	if (c->estado == T_SYN_RECIBIDO) {
		tcp_corta(c);
		return;
	}
	c->fin_pedido = 1;
	empuja(c);
}

void tcp_corta(TcpConexion *c)
{
	if (c->estado == T_CERRADA)
		return;
	manda_c(c, F_RST | F_ACK, c->snd_nxt, 0, 0, 0);
	libera(c, 1);
}

static void rst_a(u32 ip, const u8 *s, int largo_seg)
{
	u16 sp = lee16(s), dp = lee16(s + 2);
	u32 seq = lee32be(s + 4), ack = lee32be(s + 8);
	int fl = s[13];
	if (fl & F_RST)
		return;
	if (fl & F_ACK)
		manda(ip, dp, sp, ack, 0, F_RST, 0, 0, 0, 0);
	else
		manda(ip, dp, sp, 0, seq + (u32)largo_seg + ((fl & F_SYN) ? 1 : 0) + ((fl & F_FIN) ? 1 : 0),
		      F_RST | F_ACK, 0, 0, 0, 0);
}

void tcp_recibe(u32 origen, u32 destino, const u8 *s, int n)
{
	if (n < 20)
		return;
	u8 ps[12];
	pon32be(ps, origen);
	pon32be(ps + 4, destino);
	ps[8] = 0;
	ps[9] = 6;
	pon16(ps + 10, (u16)n);
	if (suma_final(suma_parcial(s, n, suma_parcial(ps, 12, 0))) != 0) {
		red.descartados++;
		return;
	}
	u16 sp = lee16(s), dp = lee16(s + 2);
	u32 seq = lee32be(s + 4), ack = lee32be(s + 8);
	int off = (s[12] >> 4) * 4, fl = s[13];
	u32 win = lee16(s + 14);
	if (off < 20 || off > n)
		return;
	const u8 *d = s + off;
	int dn = n - off;

	TcpConexion *c = 0;
	for (int i = 0; i < TCP_CONEXIONES; i++)
		if (con[i].estado != T_CERRADA && con[i].ip == origen && con[i].puerto == sp &&
		    con[i].local == dp)
			c = &con[i];

	if (!c) {
		const TcpServidor *srv = 0;
		for (int i = 0; i < 4; i++)
			if (servidores[i] && servidores[i]->puerto == dp)
				srv = servidores[i];
		if (!(fl & F_SYN) || (fl & (F_ACK | F_RST)) || !srv) {
			rst_a(origen, s, dn);
			return;
		}
		if (srv->acepta && !srv->acepta(origen, sp)) {
			rst_a(origen, s, dn);
			return;
		}
		for (int i = 0; i < TCP_CONEXIONES && !c; i++)
			if (con[i].estado == T_CERRADA)
				c = &con[i];
		if (!c) {
			rst_a(origen, s, dn);
			return;
		}
		memset(c, 0, sizeof *c - 0);
		enviados[idx(c)] = 0;
		c->ip = origen;
		c->puerto = sp;
		c->local = dp;
		c->srv = srv;
		c->irs = seq;
		c->rcv_nxt = seq + 1;
		c->iss = red_azar();
		c->snd_una = c->iss;
		c->snd_nxt = c->iss + 1;
		c->snd_wnd = win;
		c->mss = 536;
		for (int k = 20; k + 1 < off;) {	/* las opciones: la MSS */
			int o = s[k];
			if (o == 0) break;
			if (o == 1) { k++; continue; }
			int l = s[k + 1];
			if (l < 2 || k + l > off) break;
			if (o == 2 && l == 4) {
				u16 m = lee16(s + k + 2);
				c->mss = m > 1460 ? 1460 : (m < 64 ? 64 : m);
			}
			k += l;
		}
		c->rto_ms = RTO_INI;
		c->ultima_ms = red_ms();
		c->estado = T_SYN_RECIBIDO;
		c->espera_ms = red_ms() + SYN_ESPERA_MS;	/* H-3 */
		manda_c(c, F_SYN | F_ACK, c->iss, 0, 0, 1);
		arma_plazo(c);
		return;
	}

	c->ultima_ms = red_ms();
	if (fl & F_RST) {
		/* RFC 5961: solo si cae en la ventana */
		if (seq - c->rcv_nxt < TCP_RX || seq == c->rcv_nxt)
			libera(c, 1);
		return;
	}
	if (fl & F_SYN) {
		if (c->estado == T_SYN_RECIBIDO && seq == c->irs)
			manda_c(c, F_SYN | F_ACK, c->iss, 0, 0, 1);	/* repetido */
		else
			manda_c(c, F_ACK, c->snd_nxt, 0, 0, 0);
		return;
	}
	if (!(fl & F_ACK))
		return;

	/* lo confirmado */
	u32 *env = &enviados[idx(c)];
	if (ack - c->snd_una > 0 && ack - c->snd_una <= c->snd_nxt - c->snd_una) {
		u32 k = ack - c->snd_una;
		if (c->estado == T_SYN_RECIBIDO && c->snd_una == c->iss) {
			k--;
			c->estado = T_ESTABLECIDA;
			c->snd_una++;
			if (c->srv && c->srv->abierta)
				c->srv->abierta(c);
			if (c->estado == T_CERRADA)
				return;
		}
		int fin_confirmado = c->fin_enviado && ack == c->snd_nxt;
		if (fin_confirmado && k)
			k--;
		if (k > *env)
			k = *env;
		c->tx_ini = (c->tx_ini + k) % TCP_TX;
		c->tx_n -= k;
		*env -= k;
		c->snd_una = ack;
		c->rto_ms = RTO_INI;
		c->repeticiones = 0;
		if (*env || (c->fin_enviado && !fin_confirmado))
			arma_plazo(c);
		if (fin_confirmado) {
			if (c->estado == T_FIN_WAIT_1)
				c->estado = T_FIN_WAIT_2;
			else if (c->estado == T_CLOSING) {
				a_time_wait(c);
			} else if (c->estado == T_LAST_ACK) {
				libera(c, 1);
				return;
			}
		}
	} else if (c->estado == T_SYN_RECIBIDO) {
		rst_a(origen, s, dn);
		return;
	}
	c->snd_wnd = win;

	/* lo que llega: en orden, al servidor; si no, se confirma lo esperado */
	int dentro = c->estado == T_ESTABLECIDA || c->estado == T_FIN_WAIT_1 || c->estado == T_FIN_WAIT_2;
	if (dn > 0) {
		if (seq == c->rcv_nxt && dentro) {
			/* solo lo que le cabe al servidor; lo demás, sin confirmar
			 * (la otra punta lo repetirá) */
			int cabe = dn;
			if (c->srv && c->srv->libre) {
				int l = c->srv->libre(c);
				if (cabe > l)
					cabe = l < 0 ? 0 : l;
			}
			if (cabe > 0) {
				c->rcv_nxt += (u32)cabe;
				if (c->srv && c->srv->llega)
					c->srv->llega(c, d, cabe);
				if (c->estado == T_CERRADA)
					return;
			}
		}
		manda_c(c, F_ACK, c->snd_nxt, 0, 0, 0);
	}
	if ((fl & F_FIN) && c->estado != T_SYN_RECIBIDO && seq + (u32)dn == c->rcv_nxt) {
		c->rcv_nxt++;
		manda_c(c, F_ACK, c->snd_nxt, 0, 0, 0);
		if (c->estado == T_ESTABLECIDA) {
			c->estado = T_CLOSE_WAIT;
			if (c->srv && c->srv->llega)
				c->srv->llega(c, 0, 0);		/* la otra punta ha cerrado */
		} else if (c->estado == T_FIN_WAIT_1) {
			if (c->fin_enviado && c->snd_una == c->snd_nxt)
				a_time_wait(c);
			else
				c->estado = T_CLOSING;
		} else if (c->estado == T_FIN_WAIT_2)
			a_time_wait(c);
	}
	empuja(c);
}

/* el servidor ha leído lo que tenía: si la ventana anunciada se había
 * quedado corta, se dice la nueva (un ACK) para que la otra punta siga */
void tcp_ventana(TcpConexion *c)
{
	if (!c || (c->estado != T_ESTABLECIDA && c->estado != T_FIN_WAIT_1 && c->estado != T_FIN_WAIT_2))
		return;
	u32 w = ventana(c), paso = c->mss < TCP_RX / 2 ? c->mss : TCP_RX / 2;
	if (w > c->rcv_wnd && (c->rcv_wnd == 0 || w - c->rcv_wnd >= paso))
		manda_c(c, F_ACK, c->snd_nxt, 0, 0, 0);
}

/* desde el bucle: las repeticiones y TIME_WAIT */
void tcp_sondea(void)
{
	u64 t = red_ms();
	for (int i = 0; i < TCP_CONEXIONES; i++) {
		TcpConexion *c = &con[i];
		if (c->estado == T_CERRADA)
			continue;
		if (c->estado == T_TIME_WAIT) {
			if (t >= c->espera_ms)
				libera(c, 1);
			continue;
		}
		if (c->estado == T_SYN_RECIBIDO && t >= c->espera_ms) {
			tcp_corta(c);		/* a medias demasiado tiempo: RST */
			continue;
		}
		u32 *env = &enviados[i];
		int pendiente = c->estado == T_SYN_RECIBIDO || *env ||
				(c->fin_enviado && c->snd_una != c->snd_nxt) ||
				(c->tx_n > *env && c->snd_wnd == 0);
		if (!pendiente || t < c->plazo_ms)
			continue;
		if (++c->repeticiones > REPETICIONES) {
			tcp_corta(c);
			continue;
		}
		c->rto_ms *= 2;
		if (c->rto_ms > RTO_MAX)
			c->rto_ms = RTO_MAX;
		arma_plazo(c);
		if (c->estado == T_SYN_RECIBIDO) {
			manda_c(c, F_SYN | F_ACK, c->iss, 0, 0, 1);
			continue;
		}
		if (*env) {
			/* desde lo primero sin confirmar */
			u32 n = *env > c->mss ? c->mss : *env;
			manda_c(c, F_ACK | F_PSH, c->snd_una, c->tx_ini, (int)n, 0);
		} else if (c->fin_enviado && c->snd_una != c->snd_nxt) {
			manda_c(c, F_ACK | F_FIN, c->snd_nxt - 1, 0, 0, 0);
		} else if (c->tx_n > 0 && c->snd_wnd == 0) {
			/* ventana a cero: la pregunta de un octeto */
			manda_c(c, F_ACK, c->snd_nxt, c->tx_ini, 1, 0);
			*env = 1;
			c->snd_nxt++;
		}
	}
}
