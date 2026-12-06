/* HLARED.EXE - (HL-ANTOLOGÍA) prueba de lo de la red que pedía el
 * steamclient del Half-Life 1 «Anthology» de Carlos: inet_pton e inet_ntop
 * (IPv4 e IPv6), InetPtonW, getaddrinfo y freeaddrinfo, WSAConnect, y
 * IPHLPAPI (GetAdaptersInfo, GetAdaptersAddresses) con la red de QEMU (la IP
 * 10.0.2.15, la puerta 10.0.2.2). Una línea por cosa: la prueba (parte 33)
 * las mira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hla.h"

int main(void)
{
	WSADATA wd;
	u8 a[16];
	char t[64];
	int r, n;
	ADDRINFOA h, *res = 0;
	WSAStartup(0x202, &wd);
	/* ---- inet_pton e inet_ntop ---- */
	r = inet_pton(2, "192.168.1.20", a);
	printf("inet_pton: %d %u.%u.%u.%u", r, a[0], a[1], a[2], a[3]);
	printf(" | %d %d", inet_pton(2, "192.168.1", a), inet_pton(2, "1.2.3.256", a));
	r = inet_pton(99, "1.2.3.4", a);
	n = WSAGetLastError();
	printf(" | %d %d\n", r, n);
	r = inet_pton(23, "2001:db8::ff00:42:8329", a);
	printf("inet_pton6: %d %02x%02x %02x %02x%02x", r, a[0], a[1], a[7], a[14], a[15]);
	printf(" [%s]", inet_ntop(23, a, t, sizeof t));
	inet_pton(23, "::1", a);
	printf(" [%s]", inet_ntop(23, a, t, sizeof t));
	inet_pton(23, "::ffff:10.0.2.15", a);
	printf(" [%s]", inet_ntop(23, a, t, sizeof t));
	printf(" %d %d\n", inet_pton(23, "1::2::3", a), inet_pton(23, "12345::", a));
	inet_pton(2, "10.0.2.15", a);
	printf("inet_ntop: [%s]", inet_ntop(2, a, t, sizeof t));
	r = inet_ntop(2, a, t, 4) != 0;
	printf(" %s %d", r ? "MAL" : "no_cabe", WSAGetLastError());
	r = InetPtonW(2, W("172.16.0.1"), a);
	printf(" | inetptonw: %d %u.%u.%u.%u\n", r, a[0], a[1], a[2], a[3]);
	/* ---- getaddrinfo ---- */
	memset(&h, 0, sizeof h);
	h.fam = 2;
	h.tipo = 2;
	r = getaddrinfo("127.0.0.1", "27015", &h, &res);
	printf("getaddrinfo: %d %d %d %d %u %u %s", r, res->fam, res->tipo, res->prot, res->largo, ntohs(res->dir->puerto), inet_ntoa(res->dir->ip));
	freeaddrinfo(res);
	memset(&h, 0, sizeof h);
	h.fl = 1;                                    /* AI_PASSIVE */
	r = getaddrinfo(0, "http", &h, &res);
	printf(" | pasivo: %d %u %s", r, ntohs(res->dir->puerto), inet_ntoa(res->dir->ip));
	freeaddrinfo(res);
	r = getaddrinfo("localhost", 0, 0, &res);
	printf(" | localhost: %d %s\n", r, inet_ntoa(res->dir->ip));
	freeaddrinfo(res);
	memset(&h, 0, sizeof h);
	h.fl = 4;                                    /* AI_NUMERICHOST */
	printf("getaddrinfo_errores: %d", getaddrinfo("servidor", 0, &h, &res));
	h.fl = 0;
	h.fam = 23;
	printf(" %d", getaddrinfo("1.2.3.4", 0, &h, &res));
	h.fam = 0;
	printf(" %d %d", getaddrinfo("1.2.3.4", "nohay", &h, &res), getaddrinfo(0, 0, &h, &res));
	{
		char yo[64];
		gethostname(yo, sizeof yo);
		h.fl = 2;                                /* AI_CANONNAME */
		r = getaddrinfo(yo, "27015", &h, &res);
		printf(" | propio: %d %s %s\n", r, r ? "-" : inet_ntoa(res->dir->ip), r ? "-" : (res->canon && !strcmp(res->canon, yo) ? "su_nombre" : "MAL"));
		if (!r)
			freeaddrinfo(res);
	}
	/* ---- WSAConnect ---- */
	{
		u32 s = socket(2, 1, 6);
		SOCKADDR_IN d;
		u32 qos[20];
		memset(&d, 0, sizeof d);
		d.familia = 2;
		d.puerto = htons(80);
		d.ip = inet_addr("10.0.2.2");
		r = WSAConnect(s, &d, sizeof d, 0, 0, qos, 0);
		printf("wsaconnect: %d %d\n", r, WSAGetLastError());
		closesocket(s);
	}
	/* ---- IPHLPAPI ---- */
	{
		u32 n = 640, n2 = 0;
		u8 *b = malloc(4096);
		r = GetAdaptersInfo(b, &n);
		printf("getadaptersinfo: %u %u", r, n);
		if (r == 111) {
			r = GetAdaptersInfo(b, &n);
			printf(" | %u %u %s %s %s %02x", r, *(u32 *)(b + 400), (char *)b + 432, (char *)b + 448, (char *)b + 472, b[404]);
		}
		r = GetAdaptersAddresses(2, 0x80, 0, 0, &n2);
		printf(" | addresses: %u %s", r, n2 > 376 ? "con_su_tamano" : "MAL");
		r = GetAdaptersAddresses(2, 0x80, 0, b, &n2);
		if (!r) {
			u8 *uni = *(u8 **)(b + 16);
			u8 *sa = *(u8 **)(uni + 12);
			u8 *gw = *(u8 **)(b + 164);
			printf(" %u %u %s/%u", r, *(u32 *)b, inet_ntoa(*(u32 *)(sa + 4)), uni[44]);
			printf(" puerta %s mtu %u %s", gw ? inet_ntoa(*(u32 *)(*(u8 **)(gw + 12) + 4)) : "-", *(u32 *)(b + 60), aa(*(WCHAR **)(b + 40)));
		} else
			printf(" %u", r);
		printf(" | ipv6: %u\n", GetAdaptersAddresses(23, 0, 0, b, &n2));
	}
	printf("FIN HLARED\n");
	return 0;
}
