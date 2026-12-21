/* dhcp.c - el cliente de DHCP (RFC 2131, con las opciones de RFC 2132):
 * DISCOVER por difusión, la OFERTA, REQUEST con la dirección ofrecida y el
 * servidor (opciones 50 y 54), y el ACK con la máscara (1), la puerta (3),
 * el DNS (6) y la concesión (51). Se renueva a la mitad de la concesión
 * (T1) pidiéndosela al mismo servidor; si se acaba sin respuesta, se
 * empieza otra vez. Las esperas, de 4 s doblándose hasta 32 s (RFC 2131,
 * 4.1). Se manda como nombre de equipo «hispa-arm» (opción 12).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"

enum { D_PARADO, D_BUSCA, D_PIDE, D_TIENE, D_RENUEVA };
static int fase = D_PARADO;
static u32 xid, ofrecida, servidor;
static u64 siguiente, espera_s;
static int intentos;
static const char *const nombres[] = { "parado", "buscando servidor DHCP",
	"pidiendo la dirección", "con dirección", "renovando" };

const char *dhcp_estado(void) { return nombres[fase]; }

static void manda(int tipo)
{
	u8 m[300];
	memset(m, 0, sizeof m);
	m[0] = 1;			/* BOOTREQUEST */
	m[1] = 1;			/* Ethernet */
	m[2] = 6;
	pon32be(m + 4, xid);
	pon16(m + 8, (u16)(segundos_encendido() > 0xFFFF ? 0xFFFF : segundos_encendido()));
	if (fase == D_RENUEVA)
		pon32be(m + 12, red.ip);	/* ciaddr */
	else
		pon16(m + 10, 0x8000);		/* que conteste por difusión */
	memcpy(m + 28, red.nic->mac, 6);
	pon32be(m + 236, 0x63825363);	/* la «galleta» mágica */
	int k = 240;
	m[k++] = 53; m[k++] = 1; m[k++] = (u8)tipo;
	m[k++] = 61; m[k++] = 7; m[k++] = 1;
	memcpy(m + k, red.nic->mac, 6); k += 6;
	m[k++] = 12; m[k++] = 9; memcpy(m + k, "hispa-arm", 9); k += 9;
	if (tipo == 3 && fase == D_PIDE) {
		m[k++] = 50; m[k++] = 4; pon32be(m + k, ofrecida); k += 4;
		m[k++] = 54; m[k++] = 4; pon32be(m + k, servidor); k += 4;
	}
	m[k++] = 55; m[k++] = 4; m[k++] = 1; m[k++] = 3; m[k++] = 6; m[k++] = 51;
	m[k++] = 255;
	u32 ip_antes = red.ip;
	if (fase != D_RENUEVA)
		red.ip = 0;		/* desde 0.0.0.0 */
	udp_envia(fase == D_RENUEVA ? servidor : 0xFFFFFFFFu, 68, 67, m, k < 300 ? 300 : k);
	red.ip = ip_antes;
}

static void empieza(void)
{
	xid = red_azar();
	fase = D_BUSCA;
	espera_s = 4;
	intentos = 0;
	manda(1);
	siguiente = segundos_encendido() + espera_s;
}

void dhcp_inicia(void)
{
	empieza();
}

void dhcp_segundo(void)
{
	u64 s = segundos_encendido();
	if (fase == D_TIENE) {
		if (s >= red.concedida + red.concesion / 2) {
			fase = D_RENUEVA;
			xid = red_azar();
			manda(3);
			siguiente = s + 10;
		}
		return;
	}
	if (fase == D_RENUEVA) {
		if (s >= red.concedida + red.concesion) {
			serie_dice("Red: se acabó la concesión de DHCP sin renovar; la pido otra vez.");
			red.ip = 0;
			red.origen = "esperando a DHCP";
			empieza();
		} else if (s >= siguiente) {
			manda(3);
			siguiente = s + 10;
		}
		return;
	}
	if ((fase == D_BUSCA || fase == D_PIDE) && s >= siguiente) {
		if (++intentos >= 4 && fase == D_PIDE)
			fase = D_BUSCA;
		if (espera_s < 32)
			espera_s *= 2;
		if (fase == D_BUSCA)
			xid = red_azar();
		manda(fase == D_BUSCA ? 1 : 3);
		siguiente = s + espera_s;
	}
}

void dhcp_recibe(const u8 *m, int n)
{
	if (n < 240 || m[0] != 2 || lee32be(m + 4) != xid || lee32be(m + 236) != 0x63825363 ||
	    !iguales(m + 28, red.nic->mac, 6))
		return;
	u32 yiaddr = lee32be(m + 16);
	int tipo = 0;
	u32 mascara = 0, puerta = 0, dns = 0, conc = 0, srv = 0;
	for (int k = 240; k < n && m[k] != 255;) {
		if (m[k] == 0) { k++; continue; }
		if (k + 1 >= n || k + 2 + m[k + 1] > n)
			break;
		int o = m[k], l = m[k + 1];
		const u8 *v = m + k + 2;
		if (o == 53 && l >= 1) tipo = v[0];
		else if (o == 1 && l >= 4) mascara = lee32be(v);
		else if (o == 3 && l >= 4) puerta = lee32be(v);
		else if (o == 6 && l >= 4) dns = lee32be(v);
		else if (o == 51 && l >= 4) conc = lee32be(v);
		else if (o == 54 && l >= 4) srv = lee32be(v);
		k += 2 + l;
	}
	if (tipo == 2 && fase == D_BUSCA && yiaddr) {		/* OFERTA */
		ofrecida = yiaddr;
		servidor = srv;
		fase = D_PIDE;
		intentos = 0;
		manda(3);
		siguiente = segundos_encendido() + 4;
	} else if (tipo == 5 && (fase == D_PIDE || fase == D_RENUEVA) && yiaddr) {	/* ACK */
		int nueva = red.ip != yiaddr;
		red.ip = yiaddr;
		/* H-2: de /16 a /30; si el router da otra cosa (o nada), /24 */
		red.mascara = mascara_valida(mascara);
		if (mascara && red.mascara != mascara)
			serie_dice("Red: la máscara del DHCP no vale (de /16 a /30): uso /24.");
		red.puerta = puerta;
		red.dns = dns;
		red.concesion = conc ? (conc > 86400 * 7 ? 86400 * 7 : conc) : 3600;
		if (red.concesion < 60)
			red.concesion = 60;
		red.concedida = segundos_encendido();
		red.dhcp_servidor = srv ? srv : servidor;
		servidor = red.dhcp_servidor;
		red.origen = "DHCP";
		fase = D_TIENE;
		if (nueva) {
			char b[20], p[20];
			ip_texto(b, sizeof b, red.ip);
			ip_texto(p, sizeof p, red.puerta);
			serie_dice("Red: dirección %s por DHCP (puerta %s, concesión de %u s).", b, p,
				   red.concesion);
		}
	} else if (tipo == 6 && fase != D_TIENE) {		/* NAK */
		serie_dice("Red: el servidor DHCP dice que no; vuelvo a empezar.");
		red.ip = 0;
		empieza();
	}
}
