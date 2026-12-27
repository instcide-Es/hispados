/* red.c - la pila IPv4 mínima de Hispa-ARM (0.0.3): la tarjeta que haya
 * (el LAN9514 de la placa o la CDC-ECM de QEMU), Ethernet, ARP, IP, ICMP
 * (contesta al ping y la orden «ping»), UDP (para DHCP) y la configuración:
 * DHCP o, si cmdline.txt lo dice, una dirección fija:
 *
 *     hispa.ip=192.168.1.30/24 hispa.puerta=192.168.1.1
 *
 * (con hispa.ip puesta NO se hace DHCP; sin el /nn, /24).
 *
 * De dónde sale: RFC 894 (IP sobre Ethernet), 826 (ARP), 791 (IP), 792
 * (ICMP: eco, tipo 8, y su respuesta, tipo 0), 768 (UDP), 1071 (la suma),
 * 1122 (lo que tiene que hacer un equipo), 5227 (el ARP «gratuito» al poner
 * la dirección), 6528 (que el número inicial de TCP salga del reloj
 * mezclado). El diseño sigue la pila de Hispa-64 (castel/nucleo64/ip64.cas),
 * sin su código (es Castel x86-64).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"
#include "usb.h"
#include "ranuras.h"

Red red;
static u8 __attribute__((aligned(4))) trama[1600];
static const u8 difusion[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

/* la caché de ARP */
#define N_ARP 8
static struct { u32 ip; u8 mac[6]; u64 cuando; int usado; } arp[N_ARP];
/* un paquete que espera la respuesta de ARP */
static u8 pendiente[1600];
static int pendiente_n;
static u32 pendiente_salto;
static u64 pendiente_ms;
static u16 ip_id;

/* lo del ping que se manda */
static u16 ping_id, ping_seq;
static volatile int ping_llegado;
static u64 ping_ms;

u64 red_ms(void)
{
	return reloj_cuenta() / (reloj_frecuencia() / 1000);
}

/* «azar» para el número inicial de TCP y el xid de DHCP: el contador de 19,2
 * MHz mezclado (RFC 6528 pide reloj + algo que no se adivine; esto es una
 * consola de la red de casa, sin cifrar: no hace falta más) */
u32 red_azar(void)
{
	static u64 s;
	u64 x = s ^ reloj_cuenta() ^ ((u64)red.ip << 17);
	if (red.nic)
		for (int i = 0; i < 6; i++)
			x ^= (u64)red.nic->mac[i] << (8 * i + 3);
	x ^= x >> 33; x *= 0xff51afd7ed558ccdULL;
	x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL;
	x ^= x >> 33;
	s = x + 0x9E3779B97F4A7C15ULL;
	return (u32)x;
}

void ip_texto(char *b, int n, u32 ip)
{
	formato(b, n, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
}

void mac_texto(char *b, int n, const u8 *m, int completa)
{
	if (completa)
		formato(b, n, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
	else
		formato(b, n, "··:··:··:··:%02X:%02X", m[4], m[5]);
}

int red_lista(void) { return red.nic != 0; }
int red_con_ip(void) { return red.ip != 0; }

/* Las tarjetas (0.0.4: puede haber más de una: el LAN9514 de la placa y un
 * adaptador USB; y pueden llegar con la placa ya en marcha). Se usa la
 * primera; si se queda sin cable y otra lo tiene, se pasa a esa. */
#define MAX_NICS 4
static RedNic *nics[MAX_NICS];
static int n_nics, config_leida;
static RedNic *sondeando;
static void arranca(void);
static int nota(RedNic *n) { return !n->enlace ? 0 : n->vigila ? 2 : 1; }

void red_nic(RedNic *n)
{
	int esta = 0;
	for (int i = 0; i < n_nics; i++)
		if (nics[i] == n)
			esta = 1;
	if (!esta && n_nics < MAX_NICS)
		nics[n_nics++] = n;
	char m[32];
	mac_texto(m, sizeof m, n->mac, 0);
	serie_dice("Red: %s, MAC %s.", n->nombre, m);
	if (!red.nic) {
		red.nic = n;
		if (config_leida)
			arranca();	/* enchufada con la placa ya en marcha */
	}
}

/* ---- Ethernet y ARP ---- */

static int ether_envia(const u8 *dst, u16 tipo, const u8 *datos, int n)
{
	if (!red.nic || n > 1500)
		return 0;
	memcpy(trama, dst, 6);
	memcpy(trama + 6, red.nic->mac, 6);
	pon16(trama + 12, tipo);
	memcpy(trama + 14, datos, (usize)n);
	int t = 14 + n;
	while (t < 60)
		trama[t++] = 0;		/* el mínimo de Ethernet */
	int r = red.nic->envia(trama, t);
	if (r > 0)
		red.nic->tx++;
	else
		red.nic->tx_mal++;
	return r > 0;
}

static void arp_apunta(u32 ip, const u8 *mac)
{
	int libre = -1, viejo = 0;
	for (int i = 0; i < N_ARP; i++) {
		if (arp[i].usado && arp[i].ip == ip) {
			memcpy(arp[i].mac, mac, 6);
			arp[i].cuando = red_ms();
			return;
		}
		if (!arp[i].usado && libre < 0)
			libre = i;
		if (arp[i].cuando < arp[viejo].cuando)
			viejo = i;
	}
	int i = libre >= 0 ? libre : viejo;
	arp[i].usado = 1;
	arp[i].ip = ip;
	memcpy(arp[i].mac, mac, 6);
	arp[i].cuando = red_ms();
}

static const u8 *arp_busca(u32 ip)
{
	for (int i = 0; i < N_ARP; i++)
		if (arp[i].usado && arp[i].ip == ip && red_ms() - arp[i].cuando < 600000)
			return arp[i].mac;
	return 0;
}

static void arp_manda(int op, u32 ip_destino, const u8 *mac_destino)
{
	u8 a[28];
	pon16(a, 1);			/* Ethernet */
	pon16(a + 2, 0x0800);		/* IPv4 */
	a[4] = 6;
	a[5] = 4;
	pon16(a + 6, (u16)op);
	memcpy(a + 8, red.nic->mac, 6);
	pon32be(a + 14, red.ip);
	if (op == 2)
		memcpy(a + 18, mac_destino, 6);
	else
		memset(a + 18, 0, 6);
	pon32be(a + 24, ip_destino);
	ether_envia(op == 2 ? mac_destino : difusion, 0x0806, a, 28);
}

static void arp_recibe(const u8 *a, int n)
{
	if (n < 28 || lee16(a) != 1 || lee16(a + 2) != 0x0800 || a[4] != 6 || a[5] != 4)
		return;
	red.arp_rx++;
	int op = lee16(a + 6);
	u32 spa = lee32be(a + 14), tpa = lee32be(a + 24);
	if (!red.ip)
		return;
	/* lo que nos pregunta o nos contesta a nosotros, se apunta */
	if (tpa == red.ip && spa)
		arp_apunta(spa, a + 8);
	if (op == 1 && tpa == red.ip)
		arp_manda(2, spa, a + 8);
	if (pendiente_n && arp_busca(pendiente_salto)) {
		ether_envia(arp_busca(pendiente_salto), 0x0800, pendiente, pendiente_n);
		pendiente_n = 0;
	}
}

/* ---- IP ---- */

static u32 difusion_subred(void)
{
	return red.mascara ? (red.ip | ~red.mascara) : 0xFFFFFFFFu;
}

int red_envia_ip(u32 destino, u8 proto, const u8 *datos, int n)
{
	u8 p[1500];
	if (!red.nic || n + 20 > 1500)
		return 0;
	p[0] = 0x45;
	p[1] = 0;
	pon16(p + 2, (u16)(20 + n));
	pon16(p + 4, ip_id++);
	pon16(p + 6, 0x4000);		/* no fragmentar */
	p[8] = 64;
	p[9] = proto;
	pon16(p + 10, 0);
	pon32be(p + 12, red.ip);
	pon32be(p + 16, destino);
	pon16(p + 10, suma_final(suma_parcial(p, 20, 0)));
	memcpy(p + 20, datos, (usize)n);
	if (destino == 0xFFFFFFFFu || destino == difusion_subred())
		return ether_envia(difusion, 0x0800, p, 20 + n);
	u32 salto = destino;
	if (red.mascara && (destino & red.mascara) != (red.ip & red.mascara))
		salto = red.puerta;
	if (!salto)
		return 0;
	const u8 *mac = arp_busca(salto);
	if (mac)
		return ether_envia(mac, 0x0800, p, 20 + n);
	/* sin su MAC: se pregunta y el paquete espera (uno; lo demás, TCP lo
	 * repite) */
	memcpy(pendiente, p, (usize)(20 + n));
	pendiente_n = 20 + n;
	pendiente_salto = salto;
	pendiente_ms = red_ms();
	arp_manda(1, salto, 0);
	return 1;
}

static void icmp_recibe(u32 origen, const u8 *d, int n)
{
	if (n < 8 || suma_final(suma_parcial(d, n, 0)) != 0)
		return;
	if (d[0] == 8 && n <= 1472) {	/* eco: se contesta lo mismo */
		u8 r[1480];
		memcpy(r, d, (usize)n);
		r[0] = 0;
		pon16(r + 2, 0);
		pon16(r + 2, suma_final(suma_parcial(r, n, 0)));
		red_envia_ip(origen, 1, r, n);
		red.eco_contestados++;
	} else if (d[0] == 0 && lee16(d + 4) == ping_id && lee16(d + 6) == ping_seq) {
		ping_llegado = 1;
		red.ping_recibidos++;
	}
}

static void udp_recibe(u32 origen, u32 destino, const u8 *d, int n)
{
	(void)destino;
	if (n < 8 || lee16(d + 4) > n || lee16(d + 4) < 8)
		return;
	red.udp_rx++;
	n = lee16(d + 4);
	if (lee16(d + 2) == 68 && lee16(d) == 67)
		dhcp_recibe(d + 8, n - 8);
	else if (lee16(d + 2) == AVISO_PUERTO_PLACA)	/* (etapa 2) el acuse del vigía */
		aviso_recibe(origen, lee16(d), d + 8, n - 8);
}

void udp_envia(u32 destino, u16 po, u16 pd, const u8 *datos, int n)
{
	u8 u[1480];
	if (n + 8 > (int)sizeof u)
		return;
	pon16(u, po);
	pon16(u + 2, pd);
	pon16(u + 4, (u16)(8 + n));
	pon16(u + 6, 0);
	memcpy(u + 8, datos, (usize)n);
	/* la suma con la pseudocabecera (RFC 768) */
	u8 ps[12];
	pon32be(ps, red.ip);
	pon32be(ps + 4, destino);
	ps[8] = 0;
	ps[9] = 17;
	pon16(ps + 10, (u16)(8 + n));
	u16 s = suma_final(suma_parcial(u, 8 + n, suma_parcial(ps, 12, 0)));
	pon16(u + 6, s ? s : 0xFFFF);
	red_envia_ip(destino, 17, u, 8 + n);
}

static void ip_recibe(const u8 *p, int n)
{
	if (n < 20 || (p[0] >> 4) != 4)
		return;
	int ihl = (p[0] & 15) * 4, total = lee16(p + 2);
	if (ihl < 20 || total < ihl || total > n || suma_final(suma_parcial(p, ihl, 0)) != 0) {
		red.descartados++;
		return;
	}
	if (lee16(p + 6) & 0x3FFF) {	/* trozos: no se juntan (no hacen falta aquí) */
		red.descartados++;
		return;
	}
	u32 origen = lee32be(p + 12), destino = lee32be(p + 16);
	int para_mi = red.ip ? (destino == red.ip || destino == 0xFFFFFFFFu ||
				destino == difusion_subred())
			     : 1;		/* sin dirección aún: lo de DHCP */
	if (!para_mi)
		return;
	red.ip_rx++;
	const u8 *d = p + ihl;
	int dn = total - ihl;
	switch (p[9]) {
	case 1:
		if (destino == red.ip)
			icmp_recibe(origen, d, dn);
		break;
	case 6:
		if (destino == red.ip) {
			red.tcp_rx++;
			tcp_recibe(origen, destino, d, dn);
		}
		break;
	case 17:
		udp_recibe(origen, destino, d, dn);
		break;
	default:
		break;
	}
}

void red_recibe(const u8 *t, int n)
{
	if (!red.nic || n < 14 || (sondeando && sondeando != red.nic))
		return;			/* lo de una tarjeta que no es la que se usa, fuera */
	red.nic->rx++;
	u16 tipo = lee16(t + 12);
	if (tipo == 0x0806)
		arp_recibe(t + 14, n - 14);
	else if (tipo == 0x0800)
		ip_recibe(t + 14, n - 14);
}

/* ---- la configuración ---- */

static void pon_fija(void)
{
	red.ip = red.fija_ip;
	red.mascara = red.fija_mascara;
	red.puerta = red.fija_puerta;
	red.origen = "fija";
	char b[20];
	ip_texto(b, sizeof b, red.ip);
	serie_dice("Red: dirección fija %s (de cmdline.txt).", b);
	if (red.nic)
		arp_manda(1, red.ip, 0);	/* ARP «gratuito» (RFC 5227) */
}

void red_inicia(void)
{
	char b[48];
	red.origen = "sin tarjeta";
	if (arranque_valor("hispa.ip", b, sizeof b) && b[0]) {
		u32 ip;
		int pre;
		if (ip_lee(b, &ip, &pre) && ip) {
			red.fija_ip = ip;
			red.fija_mascara = mascara_de(pre < 0 ? 24 : pre);
			if (arranque_valor("hispa.puerta", b, sizeof b) && ip_lee(b, &ip, 0))
				red.fija_puerta = ip;
			red.sin_dhcp = 1;
		} else
			serie_dice("Red: «hispa.ip=%s» en cmdline.txt no es una dirección; uso DHCP.", b);
	}
	config_leida = 1;
	if (red.nic)
		arranca();
}

/* con una tarjeta (la primera, o al cambiar de una a otra): la dirección y,
 * la primera vez, la consola remota */
static void arranca(void)
{
	static int remota;
	if (red.sin_dhcp)
		pon_fija();
	else {
		red.ip = 0;
		red.origen = "esperando a DHCP";
		dhcp_inicia();
	}
	if (!remota) {
		remota = 1;
		remoto_inicia();
	}
}

void red_sondea(void)
{
	if (!red.nic)
		return;
	for (int i = 0; i < n_nics; i++) {
		sondeando = nics[i];
		nics[i]->sondea();
	}
	sondeando = 0;
	tcp_sondea();
	if (pendiente_n && red_ms() - pendiente_ms > 2000)
		pendiente_n = 0;
	remoto_sondea();
}

void red_segundo(void)
{
	if (!red.nic)
		return;
	for (int i = 0; i < n_nics; i++)
		if (nics[i]->vigila)
			nics[i]->vigila();
	/* la mejor: con cable sabido (2) > con cable supuesto, la CDC-ECM,
	 * que no lo dice (1) > sin cable (0). Si otra es mejor que la que se
	 * usa durante 5 s seguidos (lo que tarda en negociar el cable), a ella. */
	static int peor;
	RedNic *mejor = red.nic;
	for (int i = 0; i < n_nics; i++)
		if (nota(nics[i]) > nota(mejor))
			mejor = nics[i];
	peor = mejor != red.nic ? peor + 1 : 0;
	if (peor >= 5) {
		red.nic = mejor;
		peor = 0;
		serie_dice("Red: paso a la tarjeta con cable: %s.", red.nic->nombre);
		arranca();
	}
	if (!red.sin_dhcp)
		dhcp_segundo();
	remoto_segundo();
}

/* ---- las órdenes ---- */

void red_orden(int narg, char **arg)
{
	char b[64], m[32];
	int completa = narg > 1 && (arg[1][0] == 'c' || arg[1][0] == 'm');
	if (!red.nic) {
		con_dice("Red: no hay tarjeta de red (USB: %s; orden «usb»).", dwc2_estado());
		return;
	}
	RedNic *n = red.nic;
	mac_texto(m, sizeof m, n->mac, completa);
	con_dice("Tarjeta:      %s", n->nombre);
	con_dice("MAC:          %s%s", m, completa ? "" : " («red completa» para verla entera)");
	if (n->enlace)
		con_dice("Enlace:       con cable, %d Mbit/s, dúplex %s", n->mbps,
			 n->duplex ? "completo" : "medio");
	else
		con_dice("Enlace:       SIN CABLE (o el otro lado apagado)");
	if (red.ip) {
		char p[20], k[20];
		ip_texto(b, sizeof b, red.ip);
		ip_texto(k, sizeof k, red.mascara);
		ip_texto(p, sizeof p, red.puerta);
		con_dice("Dirección:    %s, máscara %s (%s%s)", b, k, red.origen, red.sin_dhcp ? ", de cmdline.txt" : "");
		con_dice("Puerta:       %s%s", red.puerta ? p : "ninguna", "");
		if (red.dns) {
			ip_texto(b, sizeof b, red.dns);
			con_dice("DNS:          %s", b);
		}
		if (!red.sin_dhcp && red.concesion) {
			u64 pasado = segundos_encendido() - red.concedida;
			ip_texto(b, sizeof b, red.dhcp_servidor);
			con_dice("DHCP:         servidor %s, concesión de %u s (quedan %u s)", b,
				 red.concesion, red.concesion > pasado ? red.concesion - (u32)pasado : 0);
		}
	} else
		con_dice("Dirección:    ninguna todavía (%s)", red.sin_dhcp ? red.origen : dhcp_estado());
	con_dice("Paquetes:     %u enviados (%u mal), %u recibidos (%u mal)", n->tx, n->tx_mal,
		 n->rx, n->rx_mal);
	con_dice("              ARP %u, IP %u, TCP %u, UDP %u; %u descartados; %u pings contestados",
		 red.arp_rx, red.ip_rx, red.tcp_rx, red.udp_rx, red.descartados, red.eco_contestados);
	tcp_lista();
	con_dice("Consola remota: %s", remoto_estado(b, sizeof b));
}

void red_ping(int narg, char **arg)
{
	u32 ip;
	if (narg < 2 || !ip_lee(arg[1], &ip, 0)) {
		con_dice("Escriba «ping 192.168.1.1» (una dirección IP; aún sin nombres).");
		return;
	}
	if (!red.ip) {
		con_dice("Todavía no hay dirección IP (orden «red»).");
		return;
	}
	int veces = 4, bien = 0;
	if (narg > 2 && arg[2][0] >= '1' && arg[2][0] <= '9')
		veces = arg[2][0] - '0';
	ping_id = (u16)red_azar();
	for (int i = 0; i < veces; i++) {
		u8 e[40];
		ping_seq = (u16)(i + 1);
		e[0] = 8; e[1] = 0;
		pon16(e + 2, 0);
		pon16(e + 4, ping_id);
		pon16(e + 6, ping_seq);
		for (int k = 8; k < 40; k++)
			e[k] = (u8)('a' + (k % 26));
		pon16(e + 2, suma_final(suma_parcial(e, 40, 0)));
		ping_llegado = 0;
		ping_ms = red_ms();
		red_envia_ip(ip, 1, e, 40);
		red.ping_enviados++;
		while (!ping_llegado && red_ms() - ping_ms < 1000)
			red_sondea();
		if (ping_llegado) {
			bien++;
			con_dice("Respuesta de %s: secuencia %d, %u ms", arg[1], i + 1, (u32)(red_ms() - ping_ms));
			while (red_ms() - ping_ms < 1000)
				red_sondea();
		} else
			con_dice("Sin respuesta (secuencia %d)", i + 1);
		terminal_refresca();
	}
	con_dice("%d enviados, %d recibidos.", veces, bien);
}
