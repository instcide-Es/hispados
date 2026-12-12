/* red.c - WIN32.BIN: WSOCK32 y WS2_32 (Winsock 1.1, lo de los clientes)
 * sobre el servicio de red de Hispa-Pentium (RED.BIN, la llamada 90: lo
 * mismo que usa redes.cas): TCP (connect, send, recv, closesocket, con y sin
 * bloqueo, select), UDP (sendto, recvfrom), el DNS (gethostbyname) y lo de
 * siempre (inet_addr, htons...). Escuchar (listen, accept) no: el servicio
 * aún no lo da. HispaRedConfig, la de Hispa-486, da la IP y la MAC.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#define API(t) t WINAPI

/* ---- el servicio de red (redes.cas: las órdenes y los errores) ---- */
enum { O_ESTADO = 1, O_RESOLVER, O_PING, O_CONECTAR, O_ENVIAR, O_RECIBIR, O_CERRAR, O_UDP, O_UDP_ENVIAR };
#define SIN_RED 0xFFFFFFEFu
#define SIN_TARJETA 0xFFFFFFEEu
#define SIN_CABLE 0xFFFFFFEDu
#define SIN_IP 0xFFFFFFECu
#define TIEMPO 0xFFFFFFEBu
#define RECHAZADA 0xFFFFFFEAu
#define NO_RESUELVE 0xFFFFFFE9u
#define CORTADA 0xFFFFFFE8u
#define ES_ERROR_RED(r) ((u32)(r) >= 0xFFFFFFE0u)
#define MAX_DATOS 8192
static u32 cab[8];
static u32 pide(u32 orden, u32 a, u32 b, u32 c, u32 d, void *datos, u32 largo, u32 cabe)
{
	u32 r, k;
	for (k = 0; k < 3; k++) {
		u32 n;
		cab[0] = orden; cab[1] = a; cab[2] = b; cab[3] = c; cab[4] = d; cab[5] = cab[6] = 0; cab[7] = largo;
		n = gc_suelta_todo();               /* (JUEGOS) el servicio tarda: los otros hilos, que sigan */
		r = sc(90, LIN(cab), datos ? LIN(datos) : 0, cabe);
		gc_retoma(n);
		/* (la red se está poniendo en marcha: se espera un poco) */
		if ((r != SIN_IP && r != SIN_CABLE) || orden == O_ESTADO)
			return r;
		sys_dormir(100);
	}
	return r;
}

static i32 ultimo;
API(i32) WSAGetLastError(void) { return ultimo; }
API(void) WSASetLastError(i32 e) { ultimo = e; }
static i32 falla(u32 r)
{
	switch (r) {
	case SIN_RED: case SIN_TARJETA: case SIN_CABLE: case SIN_IP: ultimo = 10050; break;   /* WSAENETDOWN */
	case TIEMPO: ultimo = 10060; break;          /* WSAETIMEDOUT */
	case RECHAZADA: ultimo = 10061; break;       /* WSAECONNREFUSED */
	case NO_RESUELVE: ultimo = 11001; break;     /* WSAHOST_NOT_FOUND */
	case CORTADA: ultimo = 10054; break;         /* WSAECONNRESET */
	case 0xFFFFFFE6u: ultimo = 10065; break;     /* WSAEHOSTUNREACH */
	default: ultimo = 10050;
	}
	return -1;
}

/* ---- los sockets ---- */
#define MAX_SOCK 32
typedef struct {
	int usado, tipo, sin_bloqueo, conectado, cerrado_otro;
	u32 con;                 /* la conexión del servicio (TCP) o el puerto abierto (UDP) */
	u32 ip, puerto;          /* con quién */
	u16 puerto_local;
	u8 *pre;                 /* lo recibido de antemano (por select) */
	u32 npre, ipre;
	int dgrama;              /* (JUEGOS, UDP) hay un datagrama en «pre» (de pre_ip:pre_puerto) */
	u32 pre_ip, pre_puerto;
} Sock;
static Sock socks[MAX_SOCK];
static i32 trae_udp(Sock *x, u32 espera);     /* (JUEGOS) */
static Sock *sock(u32 s)
{
	if (s < 1 || s > MAX_SOCK || !socks[s - 1].usado) {
		ultimo = 10038;                          /* WSAENOTSOCK */
		return 0;
	}
	return &socks[s - 1];
}
typedef struct { i16 fam; u16 puerto; u32 ip; u8 cero[8]; } SOCKADDR_IN;
static u16 vuelta16(u16 v) { return (v >> 8) | (v << 8); }

API(i32) WSAStartup(u16 v, u8 *d)
{
	memset(d, 0, 400);
	*(u16 *)d = v > 0x0202 ? 0x0202 : v;
	*(u16 *)(d + 2) = 0x0202;
	strcpy((char *)d + 4, "Hispa-Pentium Winsock 1.1");
	strcpy((char *)d + 261, "En marcha");
	*(u16 *)(d + 390) = MAX_SOCK;
	*(u16 *)(d + 392) = 8192;
	return 0;
}
API(i32) WSACleanup(void) { return 0; }
API(BOOL) WSAIsBlocking(void) { return FALSE; }
API(i32) WSACancelBlockingCall(void) { return 0; }
API(u32) socket(i32 fam, i32 tipo, i32 prot)
{
	i32 k;
	(void)prot;
	if (fam != 2 || (tipo != 1 && tipo != 2)) {
		ultimo = 10047;                          /* WSAEAFNOSUPPORT */
		return 0xFFFFFFFF;
	}
	for (k = 0; k < MAX_SOCK; k++)
		if (!socks[k].usado) {
			memset(&socks[k], 0, sizeof socks[k]);
			socks[k].usado = 1;
			socks[k].tipo = tipo;
			socks[k].con = 0xFFFFFFFF;
			return k + 1;
		}
	ultimo = 10024;                              /* WSAEMFILE */
	return 0xFFFFFFFF;
}
API(i32) connect(u32 s, const SOCKADDR_IN *a, i32 n)
{
	Sock *x = sock(s);
	u32 r;
	(void)n;
	if (!x)
		return -1;
	x->ip = a->ip;
	x->puerto = vuelta16(a->puerto);
	if (x->tipo == 2) {                          /* UDP: solo apunta a quién */
		x->conectado = 1;
		return 0;
	}
	r = pide(O_CONECTAR, x->ip, x->puerto, 1000, 0, 0, 0, 0);
	traza("connect(%x:%u) = %x", x->ip, x->puerto, r);
	if (ES_ERROR_RED(r))
		return falla(r);
	x->con = r;
	x->conectado = 1;
	return 0;
}
API(i32) send(u32 s, const char *p, i32 n, i32 fl)
{
	Sock *x = sock(s);
	i32 hecho = 0;
	(void)fl;
	if (!x)
		return -1;
	if (!x->conectado) {
		ultimo = 10057;                          /* WSAENOTCONN */
		return -1;
	}
	if (x->tipo == 2) {
		extern i32 WINAPI sendto(u32, const char *, i32, i32, const SOCKADDR_IN *, i32);
		SOCKADDR_IN a = { 2, vuelta16(x->puerto), x->ip, { 0 } };
		return sendto(s, p, n, fl, &a, sizeof a);
	}
	while (hecho < n) {
		u32 t = n - hecho > MAX_DATOS ? MAX_DATOS : n - hecho, r;
		r = pide(O_ENVIAR, x->con, 0, 0, 0, (void *)(p + hecho), t, 0);
		if (ES_ERROR_RED(r))
			return hecho ? hecho : falla(r);
		hecho += r;
	}
	return hecho;
}
/* lo que haya llegado, a su búfer de antes (espera: en tics). 1 si hay algo
 * (o la otra punta ha cerrado), 0 si no, -1 si error */
static int traer(Sock *x, u32 espera)
{
	u32 r;
	if (x->npre > x->ipre || x->cerrado_otro)
		return 1;
	if (!x->pre)
		x->pre = m_pedir(MAX_DATOS);
	r = pide(O_RECIBIR, x->con, espera, 0, 0, x->pre, 0, MAX_DATOS);
	if (r == TIEMPO)
		return 0;
	if (ES_ERROR_RED(r)) {
		falla(r);
		return -1;
	}
	x->ipre = 0;
	x->npre = r;
	if (!r)
		x->cerrado_otro = 1;
	return 1;
}
API(i32) recv(u32 s, char *p, i32 n, i32 fl)
{
	Sock *x = sock(s);
	i32 k;
	if (!x)
		return -1;
	if (x->tipo == 2) {
		extern i32 WINAPI recvfrom(u32, char *, i32, i32, SOCKADDR_IN *, i32 *);
		return recvfrom(s, p, n, fl, 0, 0);
	}
	if (!x->conectado) {
		ultimo = 10057;
		return -1;
	}
	for (;;) {
		k = traer(x, x->sin_bloqueo ? 0 : 50);
		if (k < 0)
			return -1;
		if (k > 0)
			break;
		if (x->sin_bloqueo) {
			ultimo = 10035;                      /* WSAEWOULDBLOCK */
			return -1;
		}
	}
	if (x->cerrado_otro && x->npre <= x->ipre)
		return 0;
	k = x->npre - x->ipre;
	if (k > n)
		k = n;
	memcpy(p, x->pre + x->ipre, k);
	if (!(fl & 2))                               /* MSG_PEEK */
		x->ipre += k;
	return k;
}
API(i32) closesocket(u32 s)
{
	Sock *x = sock(s);
	if (!x)
		return -1;
	if (x->con != 0xFFFFFFFF)
		pide(O_CERRAR, x->con, 0, 0, 0, 0, 0, 0);
	m_soltar(x->pre);
	x->usado = 0;
	return 0;
}
API(i32) shutdown(u32 s, i32 como) { (void)s; (void)como; return 0; }
API(i32) ioctlsocket(u32 s, u32 orden, u32 *v)
{
	Sock *x = sock(s);
	if (!x)
		return -1;
	if (orden == 0x8004667Eu) {                  /* FIONBIO */
		x->sin_bloqueo = *v != 0;
		return 0;
	}
	if (orden == 0x4004667Fu) {                  /* FIONREAD */
		if (x->tipo == 2) {                      /* (JUEGOS) UDP: lo que mide el siguiente datagrama */
			*v = trae_udp(x, 0) > 0 ? x->npre : 0;
			return 0;
		}
		if (x->tipo == 1 && x->conectado)
			traer(x, 0);
		*v = x->npre > x->ipre ? x->npre - x->ipre : 0;
		return 0;
	}
	ultimo = 10022;
	return -1;
}
typedef struct { u32 n; u32 s[64]; } FD_SET;
typedef struct { i32 seg, useg; } TIMEVAL;
API(i32) select(i32 nfds, FD_SET *l, FD_SET *e, FD_SET *x, const TIMEVAL *t)
{
	u32 fin = sys_tics() + (t ? (u32)(t->seg * 100 + t->useg / 10000) : 0xFFFFFFF);
	FD_SET rl, re;
	i32 total;
	(void)nfds;
	for (;;) {
		u32 k;
		total = 0;
		rl.n = re.n = 0;
		if (l)
			for (k = 0; k < l->n; k++) {
				Sock *s = sock(l->s[k]);
				if (s && s->tipo == 1 && s->conectado && traer(s, 0) != 0)
					rl.s[rl.n++] = l->s[k];
				else if (s && s->tipo == 2 && trae_udp(s, 0) > 0)   /* (JUEGOS) UDP: un datagrama esperando */
					rl.s[rl.n++] = l->s[k];
			}
		if (e)
			for (k = 0; k < e->n; k++) {
				Sock *s = sock(e->s[k]);
				if (s && (s->conectado || s->tipo == 2))
					re.s[re.n++] = e->s[k];
			}
		total = rl.n + re.n;
		if (total || (i32)(sys_tics() - fin) >= 0)
			break;
		sys_dormir(1);
	}
	if (l) *l = rl;
	if (e) *e = re;
	if (x) x->n = 0;
	return total;
}
API(i32) __WSAFDIsSet(u32 s, FD_SET *f)
{
	u32 k;
	for (k = 0; k < f->n; k++)
		if (f->s[k] == s)
			return 1;
	return 0;
}
/* (JUEGOS) el puerto UDP del socket, abierto en el servicio (uno cualquiera
 * si no se ha dicho: aquí, para saber cuál es) */
static i32 abre_udp(Sock *x)
{
	u32 r, k;
	if (x->con != 0xFFFFFFFF)
		return 0;
	for (k = 0; k < 20; k++) {
		u16 p = x->puerto_local;
		if (!p)
			p = (u16)(49152 + (sys_tics() * 7919u + k * 104729u + (u32)(x - socks) * 31u) % 16000u);
		r = pide(O_UDP, p, 0, 0, 0, 0, 0, 0);
		if (!ES_ERROR_RED(r)) {
			x->con = r;
			x->puerto_local = p;
			traza("UDP: el puerto %u (%x)", p, r);
			return 0;
		}
		if (x->puerto_local) {
			ultimo = r == 0xFFFFFFE1u || r == 0xFFFFFFE2u || r == 0xFFFFFFE3u ? 10048 : 10048;   /* WSAEADDRINUSE */
			if (r == SIN_RED || r == SIN_TARJETA || r == SIN_CABLE || r == SIN_IP)
				return falla(r);
			return -1;
		}
	}
	return falla(r);
}
/* (JUEGOS) un datagrama al búfer, si llega en «espera» ms: 1 sí, 0 no, -1 error */
static i32 trae_udp(Sock *x, u32 espera)
{
	u32 r;
	if (x->dgrama)
		return 1;
	if (abre_udp(x) < 0)
		return -1;
	if (!x->pre) {
		x->pre = m_pedir(MAX_DATOS);
		if (!x->pre) {
			ultimo = 10055;                  /* WSAENOBUFS */
			return -1;
		}
	}
	r = pide(O_RECIBIR, x->con, espera, 0, 0, x->pre, 0, MAX_DATOS);
	if (r == TIEMPO)
		return 0;
	if (ES_ERROR_RED(r)) {
		falla(r);
		return -1;
	}
	x->dgrama = 1;
	x->npre = r;
	x->pre_ip = cab[1];
	x->pre_puerto = cab[2];
	return 1;
}

API(i32) bind(u32 s, const SOCKADDR_IN *a, i32 n)
{
	Sock *x = sock(s);
	(void)n;
	if (!x)
		return -1;
	x->puerto_local = vuelta16(a->puerto);
	if (x->tipo == 2)                            /* (JUEGOS) UDP: ya recibe (un servidor) */
		return abre_udp(x);
	return 0;
}
API(i32) listen(u32 s, i32 n) { (void)s; (void)n; ultimo = 10045; return -1; }   /* WSAEOPNOTSUPP */
API(u32) accept(u32 s, SOCKADDR_IN *a, i32 *n) { (void)s; (void)a; (void)n; ultimo = 10045; return 0xFFFFFFFF; }
API(i32) sendto(u32 s, const char *p, i32 n, i32 fl, const SOCKADDR_IN *a, i32 al)
{
	Sock *x = sock(s);
	u32 r;
	(void)fl; (void)al;
	if (!x)
		return -1;
	if (x->tipo == 1)
		return send(s, p, n, fl);
	if (abre_udp(x) < 0)
		return -1;
	if (n > 1472) {
		ultimo = 10040;                          /* WSAEMSGSIZE */
		return -1;
	}
	r = pide(O_UDP_ENVIAR, x->con, a ? a->ip : x->ip, a ? vuelta16(a->puerto) : x->puerto, 0, (void *)p, n, 0);
	if (ES_ERROR_RED(r))
		return falla(r);
	return n;
}
API(i32) recvfrom(u32 s, char *p, i32 n, i32 fl, SOCKADDR_IN *a, i32 *al)
{
	Sock *x = sock(s);
	u32 r;
	(void)fl;
	if (!x)
		return -1;
	if (x->tipo == 1)
		return recv(s, p, n, fl);
	/* (JUEGOS) un datagrama entero (del búfer, si ya lo trajo select); sin
	 * bloqueo, WSAEWOULDBLOCK si no hay; con bloqueo, se espera lo que haga falta */
	for (;;) {
		i32 k = trae_udp(x, x->sin_bloqueo ? 0 : 1000);
		if (k < 0)
			return -1;
		if (k)
			break;
		if (x->sin_bloqueo) {
			ultimo = 10035;                  /* WSAEWOULDBLOCK */
			return -1;
		}
	}
	r = x->npre;
	if (r > (u32)n)
		r = (u32)n;
	memcpy(p, x->pre, r);
	if (a) {
		a->fam = 2;
		a->ip = x->pre_ip;
		a->puerto = vuelta16(x->pre_puerto);
		memset(a->cero, 0, 8);
		if (al)
			*al = 16;
	}
	if (!(fl & 2))                               /* MSG_PEEK: se queda */
		x->dgrama = 0;
	if (x->npre > (u32)n) {
		x->dgrama = 0;
		ultimo = 10040;                          /* WSAEMSGSIZE: no cabía (lo que cabe, dado) */
		return -1;
	}
	return (i32)r;
}
API(i32) setsockopt(u32 s, i32 n, i32 o, const char *v, i32 l) { (void)s; (void)n; (void)o; (void)v; (void)l; return 0; }
API(i32) getsockopt(u32 s, i32 n, i32 o, char *v, i32 *l)
{
	(void)s; (void)n; (void)o;
	if (v && l && *l >= 4) {
		*(u32 *)v = 0;
		*l = 4;
	}
	return 0;
}
API(i32) getpeername(u32 s, SOCKADDR_IN *a, i32 *n)
{
	Sock *x = sock(s);
	if (!x)
		return -1;
	a->fam = 2; a->ip = x->ip; a->puerto = vuelta16(x->puerto);
	if (n) *n = 16;
	return 0;
}
API(i32) getsockname(u32 s, SOCKADDR_IN *a, i32 *n)
{
	Sock *x = sock(s);
	u32 ip = 0;
	if (!x)
		return -1;
	sc(97, LIN(&ip), 0, 0);
	a->fam = 2; a->ip = ip; a->puerto = vuelta16(x->puerto_local);
	if (n) *n = 16;
	return 0;
}

/* ---- los nombres ---- */
static struct { char *nombre; char **alias; i16 tipo, largo; char **lista; } he;
static char he_nombre[128];
static u32 he_ip;
static char *he_ips[2], *he_alias[1];
static i32 texto_ip(const char *t, u32 *ip);
i32 WINAPI gethostname(char *d, i32 n);
API(void *) gethostbyname(const char *n)
{
	u32 ip, r;
	if (!n) {
		ultimo = 10014;
		return 0;
	}
	{
		/* (JUEGOS) el nombre del propio equipo (y «localhost»): su IP, sin el DNS */
		char yo[64];
		gethostname(yo, sizeof yo);
		if (!stricmp_(n, yo) || !stricmp_(n, "localhost")) {
			ip = 0;
			sc(97, LIN(&ip), 0, 0);
			if (!stricmp_(n, "localhost") || !ip)
				ip = 0x0100007F;
			goto tiene;
		}
	}
	if (!texto_ip(n, &ip)) {
		r = pide(O_RESOLVER, 0, 0, 0, 0, (void *)n, strlen(n), 0);
		if (ES_ERROR_RED(r)) {
			falla(r);
			return 0;
		}
		ip = cab[1];
	}
tiene:
	copia_n(he_nombre, n, sizeof he_nombre);
	he_ip = ip;
	he_ips[0] = (char *)&he_ip;
	he_ips[1] = 0;
	he_alias[0] = 0;
	he.nombre = he_nombre;
	he.alias = he_alias;
	he.tipo = 2;
	he.largo = 4;
	he.lista = he_ips;
	return &he;
}
API(void *) gethostbyaddr(const char *a, i32 l, i32 t)
{
	(void)l; (void)t;
	memcpy(&he_ip, a, 4);
	fmt(he_nombre, sizeof he_nombre, "%u.%u.%u.%u", he_ip & 255, (he_ip >> 8) & 255, (he_ip >> 16) & 255, he_ip >> 24);
	return gethostbyname(he_nombre);
}
API(i32) gethostname(char *d, i32 n)
{
	char b[64], c[64];
	b[0] = 0;
	sc(68, 3, LIN(b), sizeof b);         /* (AUDITORÍA 0.8.25, M3) con el tamaño: con 0, no escribe */
	b[sizeof b - 1] = 0;
	if (!b[0])
		strcpy(b, "HISPA-PENTIUM");
	a1252(c, b, sizeof c);
	copia_n(d, c, n);
	return 0;
}
static struct { char *nombre; char **alias; i16 puerto; char *prot; } se;
API(void *) getservbyname(const char *n, const char *p)
{
	static const struct { const char *n; u16 p; } t[] = { { "http", 80 }, { "https", 443 }, { "ftp", 21 }, { "smtp", 25 }, { "pop3", 110 }, { "telnet", 23 }, { "domain", 53 } };
	static char *nada[1];
	u32 k;
	for (k = 0; k < sizeof t / sizeof t[0]; k++)
		if (!stricmp_(n, t[k].n)) {
			se.nombre = (char *)t[k].n;
			se.alias = nada;
			se.puerto = vuelta16(t[k].p);
			se.prot = (char *)(p ? p : "tcp");
			return &se;
		}
	ultimo = 11001;
	return 0;
}
API(void *) getservbyport(i32 puerto, const char *p) { (void)puerto; (void)p; return 0; }
API(void *) getprotobyname(const char *n) { (void)n; return 0; }
API(u16) htons(u16 v) { return vuelta16(v); }
API(u16) ntohs(u16 v) { return vuelta16(v); }
API(u32) htonl(u32 v) { return (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24); }
API(u32) ntohl(u32 v) { return htonl(v); }
static i32 texto_ip(const char *s, u32 *ip)
{
	u32 r = 0, k, v;
	for (k = 0; k < 4; k++) {
		v = 0;
		if (*s < '0' || *s > '9')
			return 0;
		while (*s >= '0' && *s <= '9')
			v = v * 10 + *s++ - '0';
		if (v > 255)
			return 0;
		r |= v << (k * 8);
		if (k < 3 && *s++ != '.')
			return 0;
	}
	if (*s)
		return 0;
	*ip = r;
	return 1;
}
API(u32) inet_addr(const char *s)
{
	u32 ip;
	return texto_ip(s, &ip) ? ip : 0xFFFFFFFF;
}
API(char *) inet_ntoa(u32 a)
{
	static char b[20];
	fmt(b, sizeof b, "%u.%u.%u.%u", a & 255, (a >> 8) & 255, (a >> 16) & 255, a >> 24);
	return b;
}
API(i32) WSAAsyncSelect(u32 s, HWND h, u32 m, i32 e) { (void)s; (void)h; (void)m; (void)e; ultimo = 10045; return -1; }

/* la de Hispa-486: la IP, la máscara, la puerta y el DNS (16 octetos) y la MAC (6) */
typedef struct { u32 estado; u8 mac[8]; u32 ip, mascara, puerta, dns, servidor; u32 resto[24]; } INFO_RED;
API(i32) HispaRedConfig(u8 *c, u8 *mac)
{
	static INFO_RED i;
	u32 r = pide(O_ESTADO, 0, 0, 0, 0, &i, 0, sizeof i), k;
	for (k = 0; k < 30 && (ES_ERROR_RED(r) || i.estado != 4); k++) {
		/* (la IP aún no está: DHCP) */
		sys_dormir(20);
		r = pide(O_ESTADO, 0, 0, 0, 0, &i, 0, sizeof i);
	}
	if (ES_ERROR_RED(r) || i.estado != 4)
		return 0;
	if (c) {
		memcpy(c, &i.ip, 4);
		memcpy(c + 4, &i.mascara, 4);
		memcpy(c + 8, &i.puerta, 4);
		memcpy(c + 12, &i.dns, 4);
	}
	if (mac)
		memcpy(mac, i.mac, 6);
	return 1;
}

/* ---- (HL) lo que piden los juegos de 1998-2000 con Winsock 1.1 ---- */
BOOL WINAPI PostMessageA(HWND h, u32 m, u32 wp, u32 lp);
static u32 asinc_n = 0x100;
/* el nombre resuelto ya (el DNS espera aquí), y el aviso a la ventana, como
 * Windows al acabar: wParam la tarea, lParam el largo y el error */
API(HANDLE) WSAAsyncGetHostByName(HWND h, u32 m, const char *n, char *b, i32 l)
{
	struct { char *nombre; char **alias; i16 tipo, largo; char **lista; } *r = gethostbyname(n);
	u32 t = asinc_n++, err = 0, largo = 0;
	if (!r)
		err = ultimo ? (u32)ultimo : 11001;
	else {
		/* la hostent, con sus datos detrás, en el búfer del programa */
		u32 nl = strlen(r->nombre) + 1, hace = 16 + 8 + 4 + 8 + nl;
		if ((i32)hace > l)
			err = 10055;            /* WSAENOBUFS */
		else {
			u8 *p = (u8 *)b;
			char **alias = (char **)(p + 16), **lista = (char **)(p + 24);
			u32 *ip = (u32 *)(p + 32);
			char *nom = (char *)(p + 36);
			memcpy(ip, r->lista[0], 4);
			memcpy(nom, r->nombre, nl);
			alias[0] = 0;
			lista[0] = (char *)ip;
			lista[1] = 0;
			*(char **)p = nom;
			*(char ***)(p + 4) = alias;
			*(i16 *)(p + 8) = 2;
			*(i16 *)(p + 10) = 4;
			*(char ***)(p + 12) = lista;
			largo = hace;
		}
	}
	PostMessageA(h, m, t, (err << 16) | (largo & 0xFFFF));
	return (HANDLE)t;
}
API(HANDLE) WSAAsyncGetHostByAddr(HWND h, u32 m, const char *a, i32 al, i32 tipo, char *b, i32 l)
{
	char t[20];
	u32 ip;
	(void)al; (void)tipo;
	memcpy(&ip, a, 4);
	fmt(t, sizeof t, "%u.%u.%u.%u", ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24);
	return WSAAsyncGetHostByName(h, m, t, b, l);
}
static HANDLE asinc_no(HWND h, u32 m)
{
	u32 t = asinc_n++;
	PostMessageA(h, m, t, 11004u << 16);   /* WSANO_DATA */
	return (HANDLE)t;
}
API(HANDLE) WSAAsyncGetServByName(HWND h, u32 m, const char *n, const char *p, char *b, i32 l) { (void)n; (void)p; (void)b; (void)l; return asinc_no(h, m); }
API(HANDLE) WSAAsyncGetServByPort(HWND h, u32 m, i32 pu, const char *p, char *b, i32 l) { (void)pu; (void)p; (void)b; (void)l; return asinc_no(h, m); }
API(HANDLE) WSAAsyncGetProtoByName(HWND h, u32 m, const char *n, char *b, i32 l) { (void)n; (void)b; (void)l; return asinc_no(h, m); }
API(HANDLE) WSAAsyncGetProtoByNumber(HWND h, u32 m, i32 n, char *b, i32 l) { (void)n; (void)b; (void)l; return asinc_no(h, m); }
API(i32) WSACancelAsyncRequest(HANDLE t) { (void)t; ultimo = 10037; return -1; }   /* WSAEALREADY: ya acabó */
static void *gancho;
API(void *) WSASetBlockingHook(void *f) { void *a = gancho; gancho = f; return a; }
API(i32) WSAUnhookBlockingHook(void) { gancho = 0; return 0; }
API(void *) getprotobynumber(i32 n) { (void)n; ultimo = 11004; return 0; }
API(void *) getnetbyname(const char *n) { (void)n; ultimo = 11004; return 0; }
API(u32) inet_network(const char *s) { u32 ip = inet_addr(s); return ip == 0xFFFFFFFF ? ip : htonl(ip); }
API(i32) WSARecvEx(u32 s, char *p, i32 n, i32 *fl) { if (fl) *fl = 0; return recv(s, p, n, 0); }
API(i32) EnumProtocolsA(i32 *p, void *b, u32 *n) { (void)p; (void)b; if (n) *n = 0; return 0; }
API(i32) GetAddressByNameA(u32 ns, void *t, char *n, i32 *p, u32 r, void *a, void *b, u32 *bl, char *al, u32 *all) { (void)ns; (void)t; (void)n; (void)p; (void)r; (void)a; (void)b; (void)bl; (void)al; (void)all; ultimo = 10045; return -1; }
API(BOOL) AcceptEx(u32 l, u32 a, void *b, u32 n, u32 la, u32 ra, u32 *r, void *o) { (void)l; (void)a; (void)b; (void)n; (void)la; (void)ra; (void)r; (void)o; ultimo = 10045; return FALSE; }
API(void) GetAcceptExSockaddrs(void *b, u32 n, u32 la, u32 ra, void **l, i32 *ll, void **r, i32 *rl) { (void)b; (void)n; (void)la; (void)ra; *l = *r = 0; *ll = *rl = 0; }
API(BOOL) TransmitFile(u32 s, HANDLE f, u32 n, u32 np, void *o, void *b, u32 fl) { (void)s; (void)f; (void)n; (void)np; (void)o; (void)b; (void)fl; ultimo = 10045; return FALSE; }
API(i32) WEP(void) { return 1; }
API(void) s_perror(const char *m, i32 e) { (void)m; (void)e; }
API(u32) WsControl(u32 p, u32 a, void *b, u32 *bl, void *c, u32 *cl) { (void)p; (void)a; (void)b; (void)bl; (void)c; (void)cl; return 10045; }

/* (HL) los números de las funciones de WSOCK32.DLL y de WS2_32.DLL, como los
 * de Windows (los juegos de entonces importan WSOCK32 por número). Los
 * números, comprobados con la lista de exportaciones pública de Wine
 * (dlls/wsock32/wsock32.spec y dlls/ws2_32/ws2_32.spec), solo como
 * referencia. Las dos son iguales salvo del 10 al 12. */
#define ORD_COMUN \
	{ 1, "accept" }, { 2, "bind" }, { 3, "closesocket" }, { 4, "connect" }, { 5, "getpeername" }, { 6, "getsockname" }, \
	{ 7, "getsockopt" }, { 8, "htonl" }, { 9, "htons" }, { 13, "listen" }, { 14, "ntohl" }, { 15, "ntohs" }, { 16, "recv" }, \
	{ 17, "recvfrom" }, { 18, "select" }, { 19, "send" }, { 20, "sendto" }, { 21, "setsockopt" }, { 22, "shutdown" }, \
	{ 23, "socket" }, { 51, "gethostbyaddr" }, { 52, "gethostbyname" }, { 53, "getprotobyname" }, { 54, "getprotobynumber" }, \
	{ 55, "getservbyname" }, { 56, "getservbyport" }, { 57, "gethostname" }, { 101, "WSAAsyncSelect" }, \
	{ 102, "WSAAsyncGetHostByAddr" }, { 103, "WSAAsyncGetHostByName" }, { 104, "WSAAsyncGetProtoByNumber" }, \
	{ 105, "WSAAsyncGetProtoByName" }, { 106, "WSAAsyncGetServByPort" }, { 107, "WSAAsyncGetServByName" }, \
	{ 108, "WSACancelAsyncRequest" }, { 109, "WSASetBlockingHook" }, { 110, "WSAUnhookBlockingHook" }, \
	{ 111, "WSAGetLastError" }, { 112, "WSASetLastError" }, { 113, "WSACancelBlockingCall" }, { 114, "WSAIsBlocking" }, \
	{ 115, "WSAStartup" }, { 116, "WSACleanup" }, { 151, "__WSAFDIsSet" }, { 500, "WEP" }
const Ord ord_wsock32[] = {
	{ 10, "inet_addr" }, { 11, "inet_ntoa" }, { 12, "ioctlsocket" }, ORD_COMUN,
	{ 1001, "WsControl" }, { 1100, "inet_network" }, { 1101, "getnetbyname" }, { 1107, "WSARecvEx" }, { 1108, "s_perror" },
	{ 1109, "GetAddressByNameA" }, { 1111, "EnumProtocolsA" }, { 1140, "TransmitFile" }, { 1141, "AcceptEx" },
	{ 1142, "GetAcceptExSockaddrs" }, { 0, 0 }
};
const Ord ord_ws2_32[] = {
	{ 10, "ioctlsocket" }, { 11, "inet_addr" }, { 12, "inet_ntoa" }, ORD_COMUN, { 0, 0 }
};

/* ===========================================================================
 *  (HL-ANTOLOGÍA) Lo de WS2_32 que pedía el steamclient del Half-Life 1 de
 *  Carlos: getaddrinfo y freeaddrinfo (y las W), inet_pton e inet_ntop (IPv4
 *  e IPv6: escribir y leer las direcciones, aunque la red solo hable IPv4),
 *  InetPtonW, InetNtopW y WSAConnect. Con la documentación pública de
 *  Winsock 2 (sala limpia).
 * ========================================================================= */
void de_w(char *d, const WCHAR *s, u32 cabe);
void a_w(WCHAR *d, const char *s, u32 cabe);
typedef struct AI { i32 fl, fam, tipo, prot; u32 largo; char *canon; SOCKADDR_IN *dir; struct AI *sig; } ADDRINFOA_;
#define EAI_AGAIN 11002
#define EAI_BADFLAGS 10022
#define EAI_FAMILY 10047
#define EAI_MEMORY 8
#define EAI_NONAME 11001
#define EAI_SERVICE 10109
#define EAI_SOCKTYPE 10044
static i32 puerto_de(const char *s, i32 numerico, u16 *p)
{
	u32 v = 0;
	const char *q = s;
	if (!s) {
		*p = 0;
		return 0;
	}
	while (*q >= '0' && *q <= '9')
		v = v * 10 + (u32)(*q++ - '0');
	if (q != s && !*q && v < 65536) {
		*p = (u16)v;
		return 0;
	}
	if (numerico)
		return EAI_NONAME;
	{
		struct { char *n; char **a; i16 puerto; char *pr; } *se_ = getservbyname(s, 0);
		if (!se_)
			return EAI_SERVICE;
		*p = vuelta16((u16)se_->puerto);
	}
	return 0;
}
API(i32) getaddrinfo(const char *nodo, const char *serv, const ADDRINFOA_ *pista, ADDRINFOA_ **res)
{
	i32 fl = pista ? pista->fl : 0, fam = pista ? pista->fam : 0, tipo = pista ? pista->tipo : 0, prot = pista ? pista->prot : 0, e;
	u32 ip;
	u16 puerto;
	ADDRINFOA_ *a;
	if (!res)
		return ultimo = 10022;
	*res = 0;
	if (!nodo && !serv)
		return ultimo = EAI_NONAME;
	if (pista && (pista->largo || pista->canon || pista->dir || pista->sig))
		return ultimo = EAI_BADFLAGS;
	if ((fl & 2) && !nodo)                        /* AI_CANONNAME sin nombre */
		return ultimo = EAI_BADFLAGS;
	if (fam != 0 && fam != 2)                     /* (solo IPv4: la red no habla IPv6) */
		return ultimo = EAI_FAMILY;
	if (tipo < 0 || tipo > 5)
		return ultimo = EAI_SOCKTYPE;
	e = puerto_de(serv, fl & 8, &puerto);         /* AI_NUMERICSERV */
	if (e)
		return ultimo = e;
	if (!nodo)
		ip = (fl & 1) ? 0 : 0x0100007F;           /* AI_PASSIVE: cualquiera; si no, este mismo */
	else if (!texto_ip(nodo, &ip)) {
		struct { char *n; char **al; i16 t, l; char **lista; } *h;
		if (fl & 4)                               /* AI_NUMERICHOST */
			return ultimo = EAI_NONAME;
		h = gethostbyname(nodo);
		if (!h)
			return ultimo = (ultimo == 10050 || ultimo == 10060) ? EAI_AGAIN : EAI_NONAME;
		memcpy(&ip, h->lista[0], 4);
	}
	a = m_cero(sizeof *a + sizeof(SOCKADDR_IN) + (nodo && (fl & 2) ? strlen(nodo) + 1 : 0));
	if (!a)
		return ultimo = EAI_MEMORY;
	a->fl = fl;
	a->fam = 2;
	a->tipo = tipo;
	a->prot = prot ? prot : tipo == 1 ? 6 : tipo == 2 ? 17 : 0;
	a->largo = sizeof(SOCKADDR_IN);
	a->dir = (SOCKADDR_IN *)(a + 1);
	a->dir->fam = 2;
	a->dir->puerto = vuelta16(puerto);
	a->dir->ip = ip;
	if (nodo && (fl & 2)) {
		a->canon = (char *)(a->dir + 1);
		strcpy(a->canon, nodo);
	}
	*res = a;
	return 0;
}
API(void) freeaddrinfo(ADDRINFOA_ *a)
{
	while (a) {
		ADDRINFOA_ *s = a->sig;
		m_soltar(a);
		a = s;
	}
}
/* las W: el mismo ADDRINFO, con el nombre en Unicode */
API(i32) GetAddrInfoW(const WCHAR *nodo, const WCHAR *serv, const ADDRINFOA_ *pista, ADDRINFOA_ **res)
{
	char n[256], s[64];
	i32 r;
	if (nodo) de_w(n, nodo, sizeof n);
	if (serv) de_w(s, serv, sizeof s);
	r = getaddrinfo(nodo ? n : 0, serv ? s : 0, pista, res);
	if (!r && *res && (*res)->canon) {
		/* el nombre, en Unicode (en su propio trozo: FreeAddrInfoW lo suelta) */
		WCHAR *w = m_pedir((strlen((*res)->canon) + 1) * 2);
		if (w)
			a_w(w, (*res)->canon, strlen((*res)->canon) + 1);
		(*res)->canon = (char *)w;
		(*res)->fl |= 0x40000000;                 /* (marca: el nombre va aparte) */
	}
	return r;
}
API(void) FreeAddrInfoW(ADDRINFOA_ *a)
{
	ADDRINFOA_ *x;
	for (x = a; x; x = x->sig)
		if ((x->fl & 0x40000000) && x->canon) {
			m_soltar(x->canon);
			x->canon = 0;
		}
	freeaddrinfo(a);
}
/* las direcciones IPv6 en texto (RFC 4291: los ocho grupos, «::», y la IPv4
 * del final) */
static int texto_ip6(const char *s, u8 *d)
{
	u16 g[8];
	int n = 0, hueco = -1, k;
	if (s[0] == ':' && s[1] == ':') {
		hueco = 0;
		s += 2;
		if (!*s)
			goto fin;
	}
	for (;;) {
		u32 v = 0, cifras = 0;
		const char *ini = s;
		while (cifras < 5) {
			char c = *s;
			int x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
			if (x < 0)
				break;
			v = v * 16 + (u32)x;
			s++;
			cifras++;
		}
		if (*s == '.' && n <= 6) {
			/* la IPv4 del final */
			u32 ip;
			if (!texto_ip(ini, &ip))
				return 0;
			g[n++] = (u16)((ip & 0xFF) << 8 | (ip >> 8 & 0xFF));
			g[n++] = (u16)((ip >> 16 & 0xFF) << 8 | ip >> 24);
			break;
		}
		if (!cifras || cifras > 4 || n >= 8)
			return 0;
		g[n++] = (u16)v;
		if (!*s)
			break;
		if (*s != ':')
			return 0;
		s++;
		if (*s == ':') {
			if (hueco >= 0)
				return 0;
			hueco = n;
			s++;
			if (!*s)
				break;
		}
	}
fin:
	if (hueco < 0 && n != 8)
		return 0;
	if (hueco >= 0 && n > 7)
		return 0;
	memset(d, 0, 16);
	if (hueco < 0)
		hueco = n;
	for (k = 0; k < hueco; k++) {
		d[2 * k] = (u8)(g[k] >> 8);
		d[2 * k + 1] = (u8)g[k];
	}
	for (k = hueco; k < n; k++) {
		int j = 8 - (n - k);
		d[2 * j] = (u8)(g[k] >> 8);
		d[2 * j + 1] = (u8)g[k];
	}
	return 1;
}
API(i32) inet_pton(i32 fam, const char *s, void *d)
{
	if (!s || !d) {
		ultimo = 10014;                           /* WSAEFAULT */
		return -1;
	}
	if (fam == 2) {
		u32 ip;
		if (!texto_ip(s, &ip))
			return 0;
		memcpy(d, &ip, 4);
		return 1;
	}
	if (fam == 23)
		return texto_ip6(s, d);
	ultimo = 10047;                               /* WSAEAFNOSUPPORT */
	return -1;
}
API(i32) InetPtonW(i32 fam, const WCHAR *s, void *d)
{
	char b[64];
	u32 k;
	if (!s)
		return inet_pton(fam, 0, d);
	for (k = 0; s[k] && k + 1 < sizeof b; k++) {
		if (s[k] > 0x7F)
			return 0;                             /* (una letra que no es de una dirección) */
		b[k] = (char)s[k];
	}
	if (s[k])
		return 0;
	b[k] = 0;
	return inet_pton(fam, b, d);
}
API(const char *) inet_ntop(i32 fam, const void *a, char *d, u32 cabe)
{
	char t[48];
	const u8 *b = a;
	if (!a || !d) {
		ultimo = 87;
		return 0;
	}
	if (fam == 2)
		fmt(t, sizeof t, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
	else if (fam == 23) {
		/* RFC 5952: en minúsculas, sin ceros delante, «::» en el trozo de
		 * ceros más largo (de dos o más) */
		u16 g[8];
		int k, mejor = -1, largo = 0, o = 0;
		for (k = 0; k < 8; k++)
			g[k] = (u16)(b[2 * k] << 8 | b[2 * k + 1]);
		if (!g[0] && !g[1] && !g[2] && !g[3] && !g[4] && g[5] == 0xFFFF) {
			/* una IPv4 dentro de una IPv6 («::ffff:10.0.2.15»), como Windows */
			fmt(t, sizeof t, "::ffff:%u.%u.%u.%u", b[12], b[13], b[14], b[15]);
			goto hecho6;
		}
		for (k = 0; k < 8; ) {
			int j = k;
			while (j < 8 && !g[j])
				j++;
			if (j - k > largo && j - k >= 2) {
				largo = j - k;
				mejor = k;
			}
			k = j > k ? j : k + 1;
		}
		for (k = 0; k < 8; k++) {
			if (k == mejor) {
				t[o++] = ':';
				if (!k)
					t[o++] = ':';
				k += largo - 1;
				continue;
			}
			o += fmt(t + o, sizeof t - o, "%x", g[k]);
			if (k < 7)
				t[o++] = ':';
		}
		t[o] = 0;
	hecho6:;
	} else {
		ultimo = 10047;
		return 0;
	}
	if (strlen(t) + 1 > cabe) {
		ultimo = 87;                              /* ERROR_INVALID_PARAMETER: no cabe */
		return 0;
	}
	strcpy(d, t);
	return d;
}
API(const WCHAR *) InetNtopW(i32 fam, const void *a, WCHAR *d, u32 cabe)
{
	char t[48];
	if (!d || !inet_ntop(fam, a, t, sizeof t))
		return 0;
	if (strlen(t) + 1 > cabe) {
		ultimo = 87;
		return 0;
	}
	a_w(d, t, cabe);
	return d;
}
/* WSAConnect: connect; los datos de la conexión y la calidad de servicio no
 * los tiene TCP/IP (WSAEOPNOTSUPP, como dice MSDN) */
typedef struct { u32 largo; char *datos; } WSABUF_;
API(i32) WSAConnect(u32 s, const SOCKADDR_IN *a, i32 n, WSABUF_ *dlla, WSABUF_ *vuel, void *qos, void *gqos)
{
	if ((dlla && dlla->largo) || qos || gqos) {
		ultimo = 10045;
		return -1;
	}
	if (vuel)
		vuel->largo = 0;
	if (!a || n < (i32)sizeof(SOCKADDR_IN)) {
		ultimo = 10014;                           /* WSAEFAULT */
		return -1;
	}
	return connect(s, a, n);
}

/* ===========================================================================
 *  (HL-ANTOLOGÍA) IPHLPAPI.DLL: los datos de la tarjeta de red (la del
 *  servicio de red: su MAC, su IP, la máscara, la puerta y el DNS), con
 *  GetAdaptersInfo y GetAdaptersAddresses. Sin red, ERROR_NO_DATA.
 * ========================================================================= */
/* == IPHLPAPI == */
static int red_datos(u8 *c, u8 *mac)
{
	u32 ip = 0;
	if (sc(97, LIN(&ip), 0, 0) != 4)        /* RED_CONECTADA */
		return 0;
	return HispaRedConfig(c, mac);
}
static void ip_texto(char *d, const u8 *ip) { fmt(d, 16, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]); }
#define TAM_AI 648      /* IP_ADAPTER_INFO de 32 bits (con los time_t de 64) */
API(u32) GetAdaptersInfo(u8 *d, u32 *n)
{
	u8 c[16], mac[6];
	if (!n)
		return 87;
	if (!red_datos(c, mac))
		return 232;                               /* ERROR_NO_DATA */
	if (!d || *n < TAM_AI) {
		*n = TAM_AI;
		return 111;                               /* ERROR_BUFFER_OVERFLOW */
	}
	memset(d, 0, TAM_AI);
	*(u32 *)(d + 4) = 1;                          /* ComboIndex */
	strcpy((char *)d + 8, "{48495350-4E54-4955-4D00-000000000001}");
	strcpy((char *)d + 268, "Tarjeta de red de Hispa-Pentium");
	*(u32 *)(d + 400) = 6;
	memcpy(d + 404, mac, 6);
	*(u32 *)(d + 412) = 1;                        /* Index */
	*(u32 *)(d + 416) = 6;                        /* MIB_IF_TYPE_ETHERNET */
	*(u32 *)(d + 420) = 1;                        /* con DHCP */
	*(u32 *)(d + 424) = (u32)(d + 428);           /* CurrentIpAddress */
	ip_texto((char *)d + 432, c);                 /* IpAddressList */
	ip_texto((char *)d + 448, c + 4);
	ip_texto((char *)d + 472, c + 8);             /* GatewayList */
	strcpy((char *)d + 488, "255.255.255.255");
	strcpy((char *)d + 512, "0.0.0.0");           /* DhcpServer (no se sabe) */
	strcpy((char *)d + 528, "0.0.0.0");
	strcpy((char *)d + 556, "0.0.0.0");           /* sin WINS */
	strcpy((char *)d + 572, "0.0.0.0");
	strcpy((char *)d + 596, "0.0.0.0");
	strcpy((char *)d + 612, "0.0.0.0");
	*n = TAM_AI;
	return 0;
}
/* IP_ADAPTER_ADDRESSES (376 octetos en 32 bits) con su dirección
 * (IP_ADAPTER_UNICAST_ADDRESS, 48), su DNS y su puerta (24 cada una), sus
 * sockaddr_in y sus textos, todo en el búfer que se da */
API(u32) GetAdaptersAddresses(u32 fam, u32 fl, void *r, u8 *d, u32 *n)
{
	u8 c[16], mac[6];
	u32 hace = 376 + 48 + 24 + 24 + 3 * 16 + 40 + 2 * 2 + 64 + 64, o;
	(void)r;
	if (!n)
		return 87;
	if (fam != 0 && fam != 2 && fam != 23)
		return 87;
	if (fam == 23 || !red_datos(c, mac))
		return 232;                               /* ERROR_NO_DATA: sin IPv6, o sin red */
	if (!d || *n < hace) {
		*n = hace;
		return 111;
	}
	memset(d, 0, hace);
	o = 376;
	*(u32 *)d = 376;                              /* Length */
	*(u32 *)(d + 4) = 1;                          /* IfIndex */
	{
		char *nombre = (char *)d + o + 48 + 48 + 3 * 16;
		WCHAR *vacio, *desc, *amigo;
		u8 *uni = d + o, *dns = d + o + 48, *pta = d + o + 72;
		u8 *s1 = d + o + 96, *s2 = s1 + 16, *s3 = s2 + 16;
		strcpy(nombre, "{48495350-4E54-4955-4D00-000000000001}");
		vacio = (WCHAR *)(nombre + 40);
		desc = vacio + 2;
		amigo = desc + 32;
		a_w(desc, "Tarjeta de red de Hispa-Pentium", 32);
		a_w(amigo, "Red", 32);
		*(u32 *)(d + 12) = (u32)nombre;           /* AdapterName */
		/* la dirección: 48 octetos y su sockaddr_in */
		*(u32 *)uni = 48;
		*(u32 *)(uni + 12) = (u32)s1;
		*(u32 *)(uni + 16) = 16;
		*(u32 *)(uni + 20) = 3;                   /* IpPrefixOriginDhcp */
		*(u32 *)(uni + 24) = 3;                   /* IpSuffixOriginDhcp */
		*(u32 *)(uni + 28) = 4;                   /* IpDadStatePreferred */
		*(u32 *)(uni + 32) = *(u32 *)(uni + 36) = *(u32 *)(uni + 40) = 0xFFFFFFFFu;
		{
			u32 m = *(u32 *)(c + 4), b = 0;
			while (m) { b += m & 1; m >>= 1; }
			uni[44] = (u8)b;                      /* OnLinkPrefixLength */
		}
		s1[0] = 2; memcpy(s1 + 4, c, 4);
		if (!(fl & 2))                            /* GAA_FLAG_SKIP_UNICAST */
			*(u32 *)(d + 16) = (u32)uni;
		/* el DNS */
		*(u32 *)dns = 24;
		*(u32 *)(dns + 12) = (u32)s2;
		*(u32 *)(dns + 16) = 16;
		s2[0] = 2; memcpy(s2 + 4, c + 12, 4);
		if (!(fl & 8) && *(u32 *)(c + 12))       /* GAA_FLAG_SKIP_DNS_SERVER */
			*(u32 *)(d + 28) = (u32)dns;
		/* la puerta (solo con GAA_FLAG_INCLUDE_GATEWAYS) */
		*(u32 *)pta = 24;
		*(u32 *)(pta + 12) = (u32)s3;
		*(u32 *)(pta + 16) = 16;
		s3[0] = 2; memcpy(s3 + 4, c + 8, 4);
		if ((fl & 0x80) && *(u32 *)(c + 8))
			*(u32 *)(d + 164) = (u32)pta;
		*(u32 *)(d + 32) = (u32)vacio;            /* DnsSuffix */
		*(u32 *)(d + 36) = (u32)desc;
		*(u32 *)(d + 40) = (u32)amigo;
	}
	memcpy(d + 44, mac, 6);
	*(u32 *)(d + 52) = 6;
	*(u32 *)(d + 56) = 1 | 4 | 0x10;              /* DDNS, DHCP, IPV4_ENABLED */
	*(u32 *)(d + 60) = 1500;                      /* Mtu */
	*(u32 *)(d + 64) = 6;                         /* IF_TYPE_ETHERNET_CSMACD */
	*(u32 *)(d + 68) = 1;                         /* IfOperStatusUp */
	*(u32 *)(d + 168) = 10;                       /* Ipv4Metric */
	*n = hace;
	return 0;
}
/* GetNetworkParams y GetBestInterface, que suelen ir con ellas */
API(u32) GetBestInterface(u32 ip, u32 *i)
{
	u8 c[16], mac[6];
	(void)ip;
	if (!i)
		return 87;
	if (!red_datos(c, mac))
		return 1231;                              /* ERROR_NETWORK_UNREACHABLE */
	*i = 1;
	return 0;
}
