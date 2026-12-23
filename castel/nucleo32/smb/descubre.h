/* descubre.h - SMB.BIN: el «Entorno de red». Se hacen las preguntas y se
 * leen las respuestas de mDNS / DNS-SD (RFC 6762, RFC 6763, y el formato de
 * DNS de RFC 1035 4.1), del servicio de nombres de NetBIOS (RFC 1002 4.2.1
 * y 4.2.18, la pregunta de estado del nodo) y de WS-Discovery ([MS-WSD] y
 * WS-Discovery 1.1, el Probe y el ProbeMatch). Solo cliente: Hispa
 * pregunta y escucha, no contesta a nadie.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_DESCUBRE_H
#define HISPA_SMB_DESCUBRE_H
#include "cripto.h"

#define EQ_MAX 64			/* equipos que se recuerdan */

/* lo que se sabe de un equipo (los nombres, en la 437) */
struct equipo {
	u32 ip;				/* en el orden de la red (el primer octeto, el bajo) */
	char nombre[64];		/* el de NetBIOS, o el de mDNS sin «.local», o el de WSD */
	char grupo[24];			/* el grupo de trabajo (NetBIOS) */
	char modelo[48];		/* (_device-info: model=) */
	u16 puerto_smb;			/* 445, o el de _smb._tcp */
	u16 que;			/* EQ_... */
};
#define EQ_SMB 0x01			/* comparte archivos (_smb._tcp, NetBIOS «servidor», o el 445 abierto) */
#define EQ_IMPRESORA 0x02		/* _ipp / _printer */
#define EQ_WEB 0x04			/* _http */
#define EQ_PUESTO 0x08			/* _workstation */
#define EQ_MDNS 0x100
#define EQ_NBNS 0x200
#define EQ_WSD 0x400
#define EQ_SONDEO 0x800

struct entorno {
	struct equipo e[EQ_MAX];
	int n;
};

/* añade (o junta con el que ya tenga esa IP) lo sabido de un equipo */
struct equipo *entorno_pon(struct entorno *z, u32 ip);

/* las preguntas: dan cuántos octetos */
int mdns_pregunta(u8 *d, int cabe);		/* PTR de _smb._tcp, _device-info, _workstation, _http, _ipp y _printer (QU) */
int nbns_pregunta(u8 *d, int cabe, u16 id);	/* NBSTAT de «*» */
int wsd_pregunta(u8 *d, int cabe, const char *uuid);	/* el Probe (XML de SOAP) */

/* (para conectar a un nombre sin DNS) la pregunta de NetBIOS por un nombre
 * (RFC 1002 4.2.12, NAME QUERY REQUEST, de difusión) y su respuesta: la IP */
int nbns_busca(u8 *d, int cabe, u16 id, const char *nombre);
int nbns_busca_lee(const u8 *d, int n, u16 id, u32 *ip);

/* las respuestas: 0 si se entienden (y se apuntan en z), < 0 si no */
int mdns_lee(struct entorno *z, u32 ip_origen, const u8 *d, int n);
int nbns_lee(struct entorno *z, u32 ip_origen, const u8 *d, int n);
int wsd_lee(struct entorno *z, u32 ip_origen, const u8 *d, int n);

/* (para las pruebas) un nombre de DNS desde off: da el desplazamiento de
 * después del nombre, o -1. Los saltos de la compresión se cuentan (y no
 * pueden ir hacia delante ni pasar de 32): nada de bucles. */
int dns_nombre(const u8 *d, int n, int off, char *t, int cabe);
#endif
