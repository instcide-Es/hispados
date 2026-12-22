/* perdidos.c - SMB.BIN: (SM-17) las letras del servidor sin sitio en la 437.
 *
 * Los programas de Hispa ven los nombres en la página 437: una letra del
 * servidor que no está en ella se enseña como «_». Así «a→.txt» se ve
 * «a_.txt», y pedir «a_.txt» al servidor no abría nada o, peor, tocaba OTRO
 * archivo que se llamara así de verdad. Aquí, al usar una ruta con «_», se
 * mira en la carpeta del servidor qué hay que se enseñe con ese nombre
 * (nombres.c, casa_lista) y se le pide al servidor el nombre de VERDAD
 * (UTF-16) de lo que se listó:
 *  - para LEER o mirar: el que se llama así de verdad si lo hay; si no, el
 *    que se enseña así (si son varios, el primero: leer no rompe nada);
 *  - para BORRAR, CAMBIAR DE NOMBRE, los ATRIBUTOS y ABRIR PARA ESCRIBIR uno
 *    que ya está: si solo hay uno que se enseñe así, ese; si hay más de uno
 *    (el de verdad y otro, o dos que se enseñan igual), NO SE TOCA NINGUNO:
 *    SMB_E_AMBIGUO. Y si la carpeta no se puede mirar entera (no deja, es
 *    enorme, la lista no cuadra), tampoco: SMB_E_NO_MIRADA;
 *  - para CREAR (archivo o carpeta; y el nombre nuevo de un cambio de
 *    nombre, que no pasa por aquí): nunca se busca; se crea con el nombre
 *    tal cual (guardar «a_.txt» no pisa «a→.txt»);
 *  - las carpetas del camino: la que se llama así de verdad; si no la hay,
 *    la única que se enseña así (con dos: para leer, la primera; para lo
 *    demás, ambiguo).
 * No se guarda nada entre pedidos: se mira la carpeta cada vez (como los
 * nombres cortos, del_corto en servicio.c); lo que los programas piden es un
 * texto de la 437, y dos entradas que dan el mismo texto no se distinguen
 * por él: guardar el UTF-16 de lo listado no quitaría la duda. Para leer y
 * para crear, primero se prueba el nombre tal cual (lo corriente: un solo
 * CREATE) y solo si no está se mira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "perdidos.h"
#include "nombres.h"

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);

#define TAM_LISTA_P 8192
#define LISTAS_PERDIDOS 512	/* (512 listas de 8 K: decenas de miles de nombres) */

/* la ruta (437) en UTF-16 con cada parte por su nombre de verdad. 0: hecha
 * (*n_u octetos; *cambia: alguna parte no es la literal); si no, SMB_E_... */
static int ruta_de_verdad(struct smb_conex *c, const char *ruta, u32 modo, u8 *u, u32 cabe, u32 *n_u, int *cambia)
{
	static u8 lista[TAM_LISTA_P];
	u32 i = 0, k = 0;

	*cambia = 0;
	for (;;) {
		u32 ini, fin, j, ln = 0;
		int raya = 0, ultimo, r;
		struct casa ca;
		char parte[256];

		while (ruta[i] == '\\' || ruta[i] == '/')
			i++;
		if (!ruta[i])
			break;
		ini = i;
		while (ruta[i] && ruta[i] != '\\' && ruta[i] != '/') {
			if (ruta[i] == '_')
				raya = 1;
			i++;
		}
		fin = i;
		for (j = i; ruta[j] == '\\' || ruta[j] == '/'; j++)
			;
		ultimo = !ruta[j];
		memset(&ca, 0, sizeof ca);
		if (raya && fin - ini < sizeof parte && !(ultimo && MODO_CREA(modo))) {
			u8 fid[16];
			int vueltas = 0;

			memcpy(parte, ruta + ini, fin - ini);
			parte[fin - ini] = 0;
			r = smb_crear(c, u, k, ACC_LISTAR, DISP_ABRIR, OPC_CARPETA, 0, fid);
			if (r)
				return r;
			r = smb_listar(c, fid, 1, lista, sizeof lista, &ln);
			while (r == 0) {
				if (casa_lista(lista, ln, parte, &ca) || ++vueltas >= LISTAS_PERDIDOS || ln < 64) {
					r = SMB_E_NO_MIRADA;
					break;
				}
				r = smb_listar(c, fid, 0, lista, sizeof lista, &ln);
			}
			if (r == 1)
				r = 0;				/* (no hay más: la lista, entera) */
			if (r == 0 || r == SMB_E_ESTADO || r == SMB_E_NO_MIRADA)
				smb_cerrar(c, fid, 0);		/* (si se ha caído, no hay a quién) */
			if (r)
				return r;
			if (!MODO_LEE(modo) && ca.perdidos && ca.literal + ca.perdidos > 1 && (ultimo || !ca.literal))
				return SMB_E_AMBIGUO;
			if (ca.literal)
				ca.perdidos = 0;	/* (el que se llama así de verdad, por delante) */
		}
		if (k) {
			if (k + 2 > cabe)
				return SMB_E_PROTOCOLO;
			u[k++] = '\\', u[k++] = 0;
		}
		if (ca.perdidos) {
			if (ca.n_real > cabe - k)
				return SMB_E_PROTOCOLO;
			memcpy(u + k, ca.real, ca.n_real);
			k += ca.n_real;
			*cambia = 1;
		} else {
			if (2 * (fin - ini) > cabe - k)
				return SMB_E_PROTOCOLO;
			for (j = ini; j < fin; j++) {
				u16 l = de_437((u8)ruta[j]);
				u[k++] = (u8)l, u[k++] = (u8)(l >> 8);
			}
		}
	}
	*n_u = k;
	return 0;
}

static int abre_437(struct smb_conex *c, const char *ruta, const u8 *u, u32 n, u32 modo, u32 acc, u32 disp, u32 opc,
		    struct smb_info *inf, u8 fid[16])
{
	/* (lo más: una ruta de 260 letras, y cada parte cambiada por un nombre de
	 * verdad de 255 letras como mucho; si no cabe, ruta_de_verdad lo dice) */
	static u8 v[2 * 260 + 2 * 255 + 4];
	u32 nv = 0, estado;
	int r, cambia = 0;

	if (MODO_LEE(modo) || MODO_CREA(modo)) {
		r = smb_crear(c, u, n, acc, disp, opc, inf, fid);
		if (r != SMB_E_ESTADO || (c->estado != ST_NO_HAY && c->estado != ST_SIN_CAMINO))
			return r;
		/* no está con ese nombre: ¿se enseña así otro (o una carpeta del camino)? */
		estado = c->estado;
		r = ruta_de_verdad(c, ruta, modo, v, sizeof v, &nv, &cambia);
		if (r == 0 && cambia)
			return smb_crear(c, v, nv, acc, disp, opc, inf, fid);
		if (r == SMB_E_RED || r == SMB_E_TIEMPO || r == SMB_E_FIRMA || r == SMB_E_DESCONECTADO)
			return r;		/* (se ha caído al mirar: que se vuelva a entrar) */
		if (r == SMB_E_AMBIGUO)
			return r;		/* (crear dentro de una carpeta que son dos) */
		c->estado = estado;
		return SMB_E_ESTADO;
	}
	r = ruta_de_verdad(c, ruta, modo, v, sizeof v, &nv, &cambia);
	if (r == SMB_E_PROTOCOLO)
		return SMB_E_NO_MIRADA;
	if (r)
		return r;	/* (ambiguo, no mirada, lo que dijo el servidor de la carpeta, o la conexión caída) */
	return smb_crear(c, v, nv, acc, disp, opc, inf, fid);
}

/* abre (CREATE) la ruta (437, desde la raíz del recurso) según el modo de
 * fat.cas (y los de k_cambia, de 0x10 en adelante) */
int smb_abre_modo(struct smb_conex *c, const char *ruta, u32 modo, struct smb_info *inf, u8 fid[16])
{
	static u8 u[2 * 260 + 4];
	u32 acc = ACC_LEER, disp = DISP_ABRIR, opc = 0;
	int n = ruta_utf16(ruta, u, sizeof u);
	const char *q;

	if (n < 0)
		return SMB_E_PROTOCOLO;
	switch (modo) {
	case 1: acc = ACC_ESCRIBIR, disp = DISP_ABRIR, opc = OPC_NO_CARPETA; break;
	case 2: acc = ACC_ESCRIBIR, disp = DISP_SOBRESCRIBIR_O_CREAR, opc = OPC_NO_CARPETA; break;
	case 3: acc = ACC_ESCRIBIR, disp = DISP_ABRIR_O_CREAR, opc = OPC_NO_CARPETA; break;
	case 4: acc = ACC_ESCRIBIR, disp = DISP_CREAR, opc = OPC_NO_CARPETA; break;
	case 0x10: acc = ACC_BORRAR, disp = DISP_ABRIR, opc = OPC_NO_CARPETA; break;	/* (borrar un archivo) */
	case 0x11: acc = ACC_BORRAR, disp = DISP_ABRIR, opc = OPC_CARPETA; break;	/* (borrar una carpeta) */
	case 0x12: acc = 0x00110080u, disp = DISP_ABRIR, opc = 0; break;		/* (cambiar de nombre) */
	case 0x13: acc = ACC_ATRIBUTOS, disp = DISP_ABRIR, opc = 0; break;		/* (los atributos) */
	case 0x14: acc = ACC_LISTAR, disp = DISP_CREAR, opc = OPC_CARPETA; break;	/* (crear una carpeta) */
	case 0x15: acc = 0x80u, disp = DISP_ABRIR, opc = 0; break;			/* (solo mirar) */
	}
	for (q = ruta; *q; q++)
		if (*q == '_')		/* (SM-17: puede ser una letra del servidor sin sitio en la 437) */
			return abre_437(c, ruta, u, (u32)n, modo, acc, disp, opc, inf, fid);
	return smb_crear(c, u, (u32)n, acc, disp, opc, inf, fid);
}

/* el nombre NUEVO de un cambio de nombre (437, con algún «_»), en UTF-16: lo
 * último, tal cual (es un nombre que se crea); las carpetas del camino, por
 * su nombre de verdad. 0 y *n; SMB_E_AMBIGUO; o SMB_E_... si se ha caído.
 * Si la carpeta no se puede mirar, 1: úsese el nombre tal cual */
int smb_destino_437(struct smb_conex *c, const char *ruta, u8 *u, u32 cabe, u32 *n)
{
	int cambia, r = ruta_de_verdad(c, ruta, 4, u, cabe, n, &cambia);

	if (r == 0 || r == SMB_E_AMBIGUO || r == SMB_E_RED || r == SMB_E_TIEMPO || r == SMB_E_FIRMA || r == SMB_E_DESCONECTADO)
		return r;
	return 1;
}
