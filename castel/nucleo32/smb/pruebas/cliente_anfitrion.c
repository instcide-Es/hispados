/* cliente_anfitrion.c - pruebas de smb2.c en el anfitrión: el mismo cliente
 * de SMB.BIN, con los enchufes de Linux por transporte, contra
 * servidor_smb.py. Uso:
 *   cliente_anfitrion PUERTO USUARIO CLAVE RECURSO [dialecto_max] [modo]
 * modo: todo (por omisión), entrar (solo entrar y salir), corte, perdidos,
 * muchos, recursos, graba, y ordenes (a mano, contra un servidor de verdad:
 * ver ordenes()). CLAVE «@archivo»: la contraseña, de ese archivo.
 * SMB_DOMINIO=...: el dominio.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <poll.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../smb2.h"
#include "../nombres.h"
#include "../perdidos.h"
#include "../rpc.h"
#include "comun.h"
#include "secuencia.h"

static int t_conectar(void *ctx, u32 ip, u32 puerto, u32 espera)
{
	struct sockaddr_in a;
	int s = socket(AF_INET, SOCK_STREAM, 0);

	(void)ctx, (void)espera;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons((u16)puerto);
	a.sin_addr.s_addr = ip;
	if (connect(s, (struct sockaddr *)&a, sizeof a)) {
		int e = errno;
		close(s);
		return e == ECONNREFUSED ? SMB_E_RECHAZADA : SMB_E_INALCANZABLE;
	}
	return s;
}

static unsigned long enviados;
static int t_enviar(void *ctx, int h, const u8 *d, u32 n)
{
	enviados++;
	(void)ctx;
	while (n) {
		ssize_t r = send(h, d, n, MSG_NOSIGNAL);
		if (r <= 0)
			return SMB_E_RED;
		d += r, n -= (u32)r;
	}
	return 0;
}

static int t_recibir(void *ctx, int h, u8 *d, u32 cabe, u32 espera)
{
	struct pollfd p = { h, POLLIN, 0 };
	ssize_t r;

	(void)ctx;
	if (poll(&p, 1, (int)espera) <= 0)
		return SMB_E_TIEMPO;
	r = recv(h, d, cabe, 0);
	if (r > 0 && getenv("SMB_GRABA")) {
		FILE *f = fopen(getenv("SMB_GRABA"), "ab");
		if (f) {
			fwrite(d, 1, (size_t)r, f);
			fclose(f);
		}
	}
	return r < 0 ? SMB_E_RED : (int)r;
}

static void t_cerrar(void *ctx, int h) { (void)ctx; close(h); }
/* (SM-19) el azar de las pruebas: el pozo de SMB.BIN (cripto.c) con un
 * «núcleo» MUERTO (da siempre ceros, sin contador de ciclos ni tics): lo
 * peor que puede pasar en un Pentium. Lo que sale solo cambia por lo que
 * manda el servidor (remueve) y por el contador. Con SMB_SIN_REMOVER no se
 * remueve nada: dos procesos sacan entonces lo mismo (para verlo). */
static struct pozo_smb pozo;
static int removidos;
static void t_azar(u8 *d, u32 n)
{
	static const u8 muerto[32];
	pozo_saca(&pozo, muerto, 0, 0, d, n);
}
static void t_remueve(const u8 *d, u32 n)
{
	removidos++;
	if (!getenv("SMB_SIN_REMOVER"))
		pozo_remueve(&pozo, d, n);
}
static u64 t_hora(void) { return (u64)time(0) * 10000000ull + 116444736000000000ull; }

static const struct smb_transporte TR = { 0, t_conectar, t_enviar, t_recibir, t_cerrar, t_azar, t_hora, t_remueve };
static struct smb_conex C;

/* (los nombres de aquí van en UTF-8, como el fuente: a la 437, como en Hispa) */
static int ruta(const char *t, u8 *d)
{
	char h[512];
	utf8_a_437((const u8 *)t, (int)strlen(t), h, sizeof h);
	return ruta_utf16(h, d, 1024);
}

static int abre(const char *nombre, u32 acc, u32 disp, u32 opc, struct smb_info *i, u8 fid[16])
{
	u8 u[1024];
	int n = ruta(nombre, u);
	return smb_crear(&C, u, (u32)n, acc, disp, opc, i, fid);
}

/* --- el modo «ordenes»: para probar a mano contra un servidor de verdad ---
 * Lee órdenes de la entrada, una por línea, con las partes separadas por
 * TABULADORES (los nombres llevan espacios); los nombres, en UTF-8:
 *   lista <carpeta> [patrón]	la lista tal cual la da el servidor (el patrón, tal cual, sin pasar por la 437)
 *   m <modo hex> <ruta>	smb_abre_modo (la ruta pasa por la 437, como en Hispa) y cierra
 *   info <ruta>		tamaño, fechas y atributos
 *   sube <local> <ruta>	/ baja <ruta> <local>
 *   borra <ruta> / quita <carpeta> / carpeta <ruta> / cambia <de> <a>
 *   crudo <ruta>		crea el archivo con ese nombre TAL CUAL (UTF-16 de verdad, sin la 437)
 * Cada orden dice su resultado (r, el NTSTATUS si lo hay), los paquetes y los ms. */
static u32 a16(const char *t, u8 *d, u32 cabe)
{
	const u8 *s = (const u8 *)t;
	u32 n = 0;
	while (*s && n + 4 <= cabe) {
		u32 c = *s++;
		int mas = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
		if (mas)
			c &= 0x3F >> mas;
		while (mas-- && (*s & 0xC0) == 0x80)
			c = c << 6 | (*s++ & 0x3F);
		if (c == '/')
			c = '\\';
		if (c >= 0x10000) {
			c -= 0x10000;
			d[n++] = (u8)(0xD800 + (c >> 10)), d[n++] = (u8)((0xD800 + (c >> 10)) >> 8);
			c = 0xDC00 + (c & 0x3FF);
		}
		d[n++] = (u8)c, d[n++] = (u8)(c >> 8);
	}
	return n;
}
static void di16(const u8 *u, u32 n)
{
	u32 i;
	for (i = 0; i + 1 < n; i += 2) {
		u32 c = u[i] | u[i + 1] << 8;
		if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) {
			u32 b = u[i + 2] | u[i + 3] << 8;
			if (b >= 0xDC00 && b < 0xE000)
				c = 0x10000 + ((c - 0xD800) << 10) + (b - 0xDC00), i += 2;
		}
		if (c < 0x20 || c == 0x7F || (c >= 0xD800 && c < 0xE000))
			printf("\\u%04X", c);
		else if (c < 0x80)
			putchar((int)c);
		else if (c < 0x800)
			printf("%c%c", 0xC0 | c >> 6, 0x80 | (c & 0x3F));
		else if (c < 0x10000)
			printf("%c%c%c", 0xE0 | c >> 12, 0x80 | (c >> 6 & 0x3F), 0x80 | (c & 0x3F));
		else
			printf("%c%c%c%c", 0xF0 | c >> 18, 0x80 | (c >> 12 & 0x3F), 0x80 | (c >> 6 & 0x3F), 0x80 | (c & 0x3F));
	}
}
static long ahora_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
static void a437(const char *t, char *h, int cabe)
{
	char *p;
	utf8_a_437((const u8 *)t, (int)strlen(t), h, cabe);
	for (p = h; *p; p++)
		if (*p == '/')
			*p = '\\';
}
static int ordenes(void)
{
	static char lin[4096];
	static u8 buf[1 << 16], trozo[1 << 20];
	struct smb_info inf;
	u8 fid[16], uno = 1;
	u32 est = 0;
	int r = 0;

	while (fgets(lin, sizeof lin, stdin)) {
		char *v[4] = { 0, 0, 0, 0 }, *p = lin, h[1024], h2[1024];
		int nv = 0;
		long t0 = ahora_ms();
		unsigned long e0 = enviados;

		lin[strcspn(lin, "\r\n")] = 0;
		if (!lin[0] || lin[0] == '#')
			continue;
		while (nv < 4) {
			v[nv++] = p;
			p = strchr(p, '\t');
			if (!p)
				break;
			*p++ = 0;
		}
		C.estado = 0;
		memset(&inf, 0, sizeof inf);
		if (!strcmp(v[0], "lista") && v[1]) {
			u8 pat[SMB_MAX_PATRON];
			u32 np = a16(v[2] ? v[2] : "*", pat, sizeof pat), n, listas = 0, cuantos = 0;
			u8 u[1024];
			u32 nu = !strcmp(v[1], ".") ? 0 : a16(v[1], u, sizeof u);
			int callado = getenv("SMB_CALLADO") != 0;
			r = smb_crear(&C, u, nu, ACC_LISTAR, DISP_ABRIR, OPC_CARPETA, 0, fid);
			if (r == 0) {
				r = smb_listar_patron(&C, fid, 1, pat, np, buf, sizeof buf, &n);
				while (r == 0) {
					u32 q = 0;
					listas++;
					for (;;) {
						u32 sig, ln;
						if (q + 64 > n)
							break;
						sig = buf[q] | buf[q + 1] << 8 | buf[q + 2] << 16 | (u32)buf[q + 3] << 24;
						ln = buf[q + 60] | buf[q + 61] << 8;
						if (ln > n - q - 64)
							break;
						cuantos++;
						if (!callado) {
							u64 tam = 0, esc = 0;
							char nom[300];
							int k;
							for (k = 7; k >= 0; k--)
								tam = tam << 8 | buf[q + 40 + k], esc = esc << 8 | buf[q + 24 + k];
							utf16_a_437(buf + q + 64, (int)ln, nom, sizeof nom);
							printf("  «");
							di16(buf + q + 64, ln);
							printf("» tam %llu atr %x escrito %llu vale %d perdido %d\n", (unsigned long long)tam,
							       buf[q + 56] | buf[q + 57] << 8, (unsigned long long)((esc - 116444736000000000ull) / 10000000ull),
							       nombre_vale(buf + q + 64, ln), nombre_perdido(buf + q + 64, ln));
						}
						if (!sig)
							break;
						q += sig;
					}
					r = smb_listar_patron(&C, fid, 0, pat, np, buf, sizeof buf, &n);
				}
				est = C.estado;
				smb_cerrar(&C, fid, 0);
			} else
				est = C.estado;
			printf("lista «%s» «%s»: %u nombres en %u listas; acaba r=%d estado=%08x", v[1], v[2] ? v[2] : "*", cuantos, listas, r, est);
		} else if (!strcmp(v[0], "m") && v[2]) {
			a437(v[2], h, sizeof h);
			r = smb_abre_modo(&C, h, (u32)strtoul(v[1], 0, 16), &inf, fid);
			if (r == 0)
				smb_cerrar(&C, fid, 0);
			printf("m %s «%s»: r=%d estado=%08x tam=%llu", v[1], v[2], r, C.estado, (unsigned long long)inf.tam);
		} else if (!strcmp(v[0], "info") && v[1]) {
			a437(v[1], h, sizeof h);
			r = smb_abre_modo(&C, h, 0x15, &inf, fid);
			if (r == 0)
				smb_cerrar(&C, fid, 0);
			printf("info «%s»: r=%d estado=%08x tam=%llu atr=%x escrito=%llu creado=%llu", v[1], r, C.estado, (unsigned long long)inf.tam, inf.atributos,
			       (unsigned long long)(inf.escrito ? (inf.escrito - 116444736000000000ull) / 10000000ull : 0),
			       (unsigned long long)(inf.creado ? (inf.creado - 116444736000000000ull) / 10000000ull : 0));
		} else if (!strcmp(v[0], "sube") && v[2]) {
			FILE *f = fopen(v[1], "rb");
			u64 pos = 0;
			a437(v[2], h, sizeof h);
			r = f ? smb_abre_modo(&C, h, 2, &inf, fid) : -1;
			if (r == 0) {
				size_t k;
				while (r == 0 && (k = fread(trozo, 1, sizeof trozo, f)) > 0) {
					size_t e = 0;
					while (e < k) {
						int w = smb_escribir(&C, fid, pos, trozo + e, (u32)(k - e));
						if (w <= 0) { r = w ? w : -1; break; }
						e += (size_t)w, pos += (u64)w;
					}
				}
				smb_cerrar(&C, fid, &inf);
			}
			if (f)
				fclose(f);
			printf("sube «%s»: r=%d estado=%08x enviados=%llu tam=%llu", v[2], r, C.estado, (unsigned long long)pos, (unsigned long long)inf.tam);
		} else if (!strcmp(v[0], "baja") && v[2]) {
			FILE *f = fopen(v[2], "wb");
			u64 pos = 0;
			a437(v[1], h, sizeof h);
			r = f ? smb_abre_modo(&C, h, 0, &inf, fid) : -1;
			if (r == 0) {
				for (;;) {
					int k = smb_leer(&C, fid, pos, trozo, sizeof trozo);
					if (k <= 0) { r = k; break; }
					fwrite(trozo, 1, (size_t)k, f);
					pos += (u64)k;
				}
				smb_cerrar(&C, fid, 0);
			}
			if (f)
				fclose(f);
			printf("baja «%s»: r=%d estado=%08x leidos=%llu tam=%llu", v[1], r, C.estado, (unsigned long long)pos, (unsigned long long)inf.tam);
		} else if ((!strcmp(v[0], "borra") || !strcmp(v[0], "quita")) && v[1]) {
			a437(v[1], h, sizeof h);
			r = smb_abre_modo(&C, h, v[0][0] == 'b' ? 0x10 : 0x11, &inf, fid);
			if (r == 0) {
				int r2;
				r = smb_poner(&C, fid, 13, &uno, 1);
				est = C.estado;
				r2 = smb_cerrar(&C, fid, 0);
				if (r == 0)
					r = r2, est = C.estado;
			} else
				est = C.estado;
			printf("%s «%s»: r=%d estado=%08x", v[0], v[1], r, est);
		} else if (!strcmp(v[0], "carpeta") && v[1]) {
			a437(v[1], h, sizeof h);
			r = smb_abre_modo(&C, h, 0x14, &inf, fid);
			if (r == 0)
				smb_cerrar(&C, fid, 0);
			printf("carpeta «%s»: r=%d estado=%08x", v[1], r, C.estado);
		} else if (!strcmp(v[0], "cambia") && v[2]) {
			u8 dest[1200];
			u32 nd = 0;
			a437(v[1], h, sizeof h);
			a437(v[2], h2, sizeof h2);
			r = smb_abre_modo(&C, h, 0x12, &inf, fid);
			if (r == 0) {
				memset(dest, 0, 20);
				r = smb_destino_437(&C, h2, dest + 20, sizeof dest - 20, &nd);
				if (r == 0) {
					dest[16] = (u8)nd, dest[17] = (u8)(nd >> 8);
					r = smb_poner(&C, fid, 10, dest, 20 + nd);
				}
				est = C.estado;
				smb_cerrar(&C, fid, 0);
			} else
				est = C.estado;
			printf("cambia «%s» a «%s»: r=%d estado=%08x", v[1], v[2], r, est);
		} else if (!strcmp(v[0], "crudo") && v[1]) {
			u8 u[1024];
			u32 nu = a16(v[1], u, sizeof u);
			r = smb_crear(&C, u, nu, ACC_ESCRIBIR, DISP_SOBRESCRIBIR_O_CREAR, OPC_NO_CARPETA, &inf, fid);
			if (r == 0) {
				smb_escribir(&C, fid, 0, (const u8 *)v[1], (u32)strlen(v[1]));
				smb_cerrar(&C, fid, 0);
			}
			printf("crudo «%s»: r=%d estado=%08x", v[1], r, C.estado);
		} else {
			printf("?? %s\n", v[0]);
			continue;
		}
		printf(" [%lu paquetes, %ld ms]\n", enviados - e0, ahora_ms() - t0);
		fflush(stdout);
	}
	smb_sale(&C);
	return 0;
}

int main(int argc, char **argv)
{
	u8 fid[16], f2[16], buf[70000];
	static u8 grande[1 << 20], leido[1 << 20];
	struct smb_info inf;
	const char *modo = argc > 6 ? argv[6] : "todo";
	u32 i, n, total;
	int r;

	if (argc < 5)
		return 2;
	srand((unsigned)time(0) ^ (unsigned)getpid());
	memset(&C, 0, sizeof C);
	C.ip = inet_addr("127.0.0.1");
	C.puerto = (u32)atoi(argv[1]);
	strcpy(C.servidor, "127.0.0.1");
	strcpy(C.recurso, argv[4]);
	strcpy(C.usuario, argv[2]);
	strcpy(C.estacion, "HISPA");
	C.anonimo = !argv[2][0];
	C.dialecto_max = argc > 5 ? (u32)strtoul(argv[5], 0, 16) : 0x311;
	if (getenv("SMB_DOMINIO"))
		snprintf(C.dominio, sizeof C.dominio, "%s", getenv("SMB_DOMINIO"));
	{
		char clave[128], leida[128];
		const char *cl = argv[3];
		if (cl[0] == '@') {
			/* «@archivo»: la contraseña, de un archivo (para no ponerla en la línea de órdenes) */
			FILE *f = fopen(cl + 1, "r");
			size_t k = f ? fread(leida, 1, sizeof leida - 1, f) : 0;
			if (f)
				fclose(f);
			while (k && (leida[k - 1] == '\n' || leida[k - 1] == '\r'))
				k--;
			leida[k] = 0;
			cl = leida;
		}
		utf8_a_437((const u8 *)cl, (int)strlen(cl), clave, sizeof clave);
		memset(leida, 0, sizeof leida);
		if (ntlm_hash_nt(clave, (u32)strlen(clave), C.hash_nt))
			return 2;
		memset(clave, 0, sizeof clave);
	}
	smb_prepara(&C, &TR);
	r = smb_entra(&C);
	printf("entrar: %d (%s) dialecto %x firma %d cifra %d/%d invitado %d validado %d", r, C.texto, C.dialecto, C.firmar, C.cifrar, C.cifra, C.invitado, C.validado);
	if (r == SMB_E_ESTADO)
		printf(" estado %08x", C.estado);
	printf("\n");
	if (!strcmp(modo, "recursos")) {
		static struct recurso rr[RPC_MAX];
		int k;
		if (r)
			return -r;
		k = rpc_recursos(&C, rr, RPC_MAX);
		printf("recursos: %d\n", k);
		for (r = 0; r < k; r++)
			printf("  [%s] tipo %x «%s»\n", rr[r].nombre, rr[r].tipo, rr[r].comentario);
		smb_sale(&C);
		return k < 0;
	}
	if (!strcmp(modo, "graba")) {
		/* lo mismo que hace fuzz_analizadores.c con la conversación grabada (secuencia.h) */
		if (r)
			return -r;
		r = secuencia_archivos(&C);
		printf("graba: %d\n", r);
		return r != 0;
	}
	if (!strcmp(modo, "ordenes"))
		return r ? -r : ordenes();
	if (!strcmp(modo, "entrar")) {
		if (!r)
			smb_sale(&C);
		return r ? -r : 0;
	}
	cierto("entra en el recurso", r == 0);
	if (r)
		return 1;
	if (!strcmp(modo, "perdidos")) {
		/* (SM-17) los nombres del servidor con letras sin sitio en la 437: lo
		 * que hace SMB.BIN (perdidos.c, smb_abre_modo) con las rutas que le
		 * dan los programas. El recurso lo prepara quien llama (pruebas_smb.sh):
		 *   solo→.txt «uno»; doble_.txt «literal» y doble→.txt «flecha»;
		 *   par→.txt y par中.txt; nueva→.txt «vieja»; car→peta/dentro.txt */
		static const struct { const char *que, *ruta; u32 modo; int esp; const char *lee; } T[] = {
			{ "leer «solo_.txt» (en el servidor, «solo→.txt»): se abre el de verdad", "solo_.txt", 0, 0, "uno" },
			{ "leer «doble_.txt» habiendo «doble_.txt» y «doble→.txt»: el que se llama así de verdad", "doble_.txt", 0, 0, "literal" },
			{ "mirar «par_.txt» habiendo «par→.txt» y «par中.txt»: se abre (leer no rompe nada)", "par_.txt", 0x15, 0, 0 },
			{ "BORRAR «doble_.txt» (el de verdad y otro que se enseña igual): ambiguo, no se toca", "doble_.txt", 0x10, SMB_E_AMBIGUO, 0 },
			{ "abrir «doble_.txt» PARA ESCRIBIR: ambiguo", "doble_.txt", 1, SMB_E_AMBIGUO, 0 },
			{ "CAMBIAR DE NOMBRE «doble_.txt»: ambiguo", "doble_.txt", 0x12, SMB_E_AMBIGUO, 0 },
			{ "los ATRIBUTOS de «doble_.txt»: ambiguo", "doble_.txt", 0x13, SMB_E_AMBIGUO, 0 },
			{ "BORRAR «par_.txt» (dos que se enseñan igual, ninguno de verdad): ambiguo", "par_.txt", 0x10, SMB_E_AMBIGUO, 0 },
			{ "borrar la carpeta «par_.txt»: ambiguo también (no se mira qué son)", "par_.txt", 0x11, SMB_E_AMBIGUO, 0 },
			{ "abrir para escribir «no_esta.txt» (no hay nada que se enseñe así): no existe", "no_esta.txt", 1, SMB_E_ESTADO, 0 },
			{ "leer «car_peta\\dentro.txt» (la carpeta es «car→peta»): se abre", "car_peta\\dentro.txt", 0, 0, "dentro" },
			{ "abrir para escribir «solo_.txt»: es el único que se enseña así; se abre el de verdad", "solo_.txt", 1, 0, "uno" },
		};
		char t[64];
		u8 dest[600];
		u32 nd = 0;

		for (i = 0; i < sizeof T / sizeof T[0]; i++) {
			char h[512];
			utf8_a_437((const u8 *)T[i].ruta, (int)strlen(T[i].ruta), h, sizeof h);
			r = smb_abre_modo(&C, h, T[i].modo, &inf, fid);
			memset(t, 0, sizeof t);
			if (r == 0) {
				if (T[i].lee)
					smb_leer(&C, fid, 0, (u8 *)t, sizeof t - 1);
				smb_cerrar(&C, fid, 0);
			}
			cierto(T[i].que, r == T[i].esp && (!T[i].lee || !strcmp(t, T[i].lee)) && (r != SMB_E_ESTADO || C.estado == ST_NO_HAY));
		}
		/* crear: nunca el comodín */
		r = smb_abre_modo(&C, "nueva_.txt", 2, &inf, fid);
		if (r == 0) {
			smb_escribir(&C, fid, 0, (const u8 *)"nueva", 5);
			smb_cerrar(&C, fid, 0);
		}
		cierto("GUARDAR «nueva_.txt» habiendo «nueva→.txt»: se crea «nueva_.txt» (lo que hay en el servidor lo mira pruebas_smb.sh)", r == 0);
		r = smb_abre_modo(&C, "car_peta\\hecho_.txt", 4, &inf, fid);
		if (r == 0)
			smb_cerrar(&C, fid, 0);
		cierto("crear «car_peta\\hecho_.txt»: dentro de «car→peta», con su nombre tal cual", r == 0);
		r = smb_abre_modo(&C, "car_peta\\sub_", 0x14, &inf, fid);
		if (r == 0)
			smb_cerrar(&C, fid, 0);
		cierto("crear la carpeta «car_peta\\sub_»", r == 0);
		/* cambiar de nombre: el de verdad, al nombre nuevo tal cual, dentro de la carpeta de verdad */
		r = smb_abre_modo(&C, "car_peta\\dentro.txt", 0x12, &inf, fid);
		if (r == 0) {
			memset(dest, 0, 20);
			r = smb_destino_437(&C, "car_peta\\movido_.txt", dest + 20, sizeof dest - 20, &nd);
			if (r == 0) {
				dest[16] = (u8)nd, dest[17] = (u8)(nd >> 8);
				r = smb_poner(&C, fid, 10, dest, 20 + nd);
			}
			smb_cerrar(&C, fid, 0);
		}
		cierto("cambiar de nombre «car_peta\\dentro.txt» a «car_peta\\movido_.txt»", r == 0);
		/* borrar el único */
		r = smb_abre_modo(&C, "solo_.txt", 0x10, &inf, fid);
		if (r == 0) {
			u8 uno = 1;
			r = smb_poner(&C, fid, 13, &uno, 1);
			smb_cerrar(&C, fid, 0);
		}
		cierto("BORRAR «solo_.txt»: el único que se enseña así; se borra «solo→.txt»", r == 0);
		smb_sale(&C);
		printf("== cliente: %d bien, %d mal ==\n", bien, mal);
		return mal != 0;
	}
	if (!strcmp(modo, "muchos")) {
		/* (SM-21) una carpeta grande («muchos»: miles de «foto_NNNN.jpg», de
		 * nombre NORMAL, más «foto→0500.jpg» y «foto→9999.jpg»): borrar
		 * muchos seguidos va, y deprisa (se pide al servidor solo lo que casa
		 * con cada nombre). SMB_MUCHOS: cuántos se borran (500 si no se dice) */
		int cuantos = getenv("SMB_MUCHOS") ? atoi(getenv("SMB_MUCHOS")) : 500, hechos = 0, k;
		struct timespec t0, t1;
		char nom[64];
		u8 uno = 1;

		clock_gettime(CLOCK_MONOTONIC, &t0);
		for (k = 0; k < cuantos; k++) {
			snprintf(nom, sizeof nom, "muchos\\foto_%04d.jpg", k);
			r = smb_abre_modo(&C, nom, 0x10, &inf, fid);
			if (r == 0) {
				r = smb_poner(&C, fid, 13, &uno, 1);
				smb_cerrar(&C, fid, 0);
			}
			if (r == 0)
				hechos++;
		}
		clock_gettime(CLOCK_MONOTONIC, &t1);
		printf("muchos: %d borrados de %d en %ld ms\n", hechos, cuantos, (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000));
		cierto("carpeta grande (SM-21): se borran todos los «foto_NNNN.jpg» pedidos (nombres normales con «_»)", hechos == cuantos);
		r = smb_abre_modo(&C, "muchos\\foto_0500.jpg", 0x10, &inf, fid);
		cierto("carpeta grande: «foto_0500.jpg», con «foto→0500.jpg» al lado: ambiguo, no se toca", r == SMB_E_AMBIGUO);
		r = smb_abre_modo(&C, "muchos\\foto_9999.jpg", 0x10, &inf, fid);
		if (r == 0) {
			r = smb_poner(&C, fid, 13, &uno, 1);
			smb_cerrar(&C, fid, 0);
		}
		cierto("carpeta grande: «foto_9999.jpg» (solo está «foto→9999.jpg»): se borra el de verdad", r == 0);
		r = smb_abre_modo(&C, "muchos\\foto_0501.jpg", 1, &inf, fid);
		if (r == 0) {
			smb_escribir(&C, fid, 0, (const u8 *)"escrito", 7);
			smb_cerrar(&C, fid, 0);
		}
		cierto("carpeta grande: abrir «foto_0501.jpg» para escribir", r == 0);
		r = smb_abre_modo(&C, "muchos\\cara_.jpg", 0, &inf, fid);
		memset(buf, 0, 16);
		if (r == 0) {
			smb_leer(&C, fid, 0, buf, 15);
			smb_cerrar(&C, fid, 0);
		}
		cierto("carpeta grande: leer «cara_.jpg» (en el servidor, «cara😀.jpg»: una letra de fuera del plano básico, dos unidades de UTF-16)", r == 0 && !strcmp((char *)buf, "emoji"));
		smb_sale(&C);
		printf("== cliente: %d bien, %d mal ==\n", bien, mal);
		return mal != 0;
	}
	if (!strcmp(modo, "corte")) {
		/* el servidor corta: el pedido falla con «caída» y se vuelve a entrar */
		int caidas = 0;
		for (i = 0; i < 6; i++) {
			r = smb_eco(&C);
			if (r && smb_caida(&C, r)) {
				caidas++;
				r = smb_entra(&C);
				cierto("vuelve a entrar tras el corte", r == 0);
			}
		}
		cierto("ha habido un corte y se ha seguido", caidas == 1);
	}
	/* carpeta con eñe y archivo con acentos */
	r = abre("Carpeta año", ACC_LISTAR, DISP_CREAR, OPC_CARPETA, &inf, fid);
	cierto("crea la carpeta «Carpeta año»", r == 0);
	if (!r)
		smb_cerrar(&C, fid, 0);
	r = abre("Carpeta año\\canción ñandú.txt", ACC_ESCRIBIR, DISP_SOBRESCRIBIR_O_CREAR, OPC_NO_CARPETA, &inf, fid);
	cierto("crea «canción ñandú.txt»", r == 0);
	r = smb_escribir(&C, fid, 0, (const u8 *)"Hola desde Hispa\r\n", 18);
	cierto("escribe 18 octetos", r == 18);
	r = smb_cerrar(&C, fid, &inf);
	cierto("cierra y da el tamaño 18", r == 0 && inf.tam == 18);
	r = abre("CARPETA AÑO\\canción ñandú.txt", ACC_LEER, DISP_ABRIR, OPC_NO_CARPETA, &inf, fid);
	/* (con otra caja: Samba y el servidor de pruebas lo abren igual; no se exige) */
	if (!r)
		smb_cerrar(&C, fid, 0);
	r = abre("Carpeta año\\canción ñandú.txt", ACC_LEER, DISP_ABRIR, OPC_NO_CARPETA, &inf, fid);
	cierto("lo abre para leer", r == 0 && inf.tam == 18);
	r = smb_leer(&C, fid, 0, buf, 100);
	cierto("lee lo escrito", r == 18 && !memcmp(buf, "Hola desde Hispa\r\n", 18));
	r = smb_leer(&C, fid, 18, buf, 100);
	cierto("leer al final da 0", r == 0);
	smb_cerrar(&C, fid, 0);
	/* lista la carpeta */
	r = abre("Carpeta año", ACC_LISTAR, DISP_ABRIR, OPC_CARPETA, 0, fid);
	{
		int hallado = 0, vueltas = 0;
		r = smb_listar(&C, fid, 1, buf, sizeof buf, &n);
		while (r == 0 && vueltas++ < 10) {
			u32 p = 0;
			for (;;) {
				u32 sig, ln;
				char nom[300];
				if (p + 64 > n) break;
				sig = buf[p] | buf[p + 1] << 8 | buf[p + 2] << 16 | (u32)buf[p + 3] << 24;
				ln = buf[p + 60] | buf[p + 61] << 8;
				if (ln > n - p - 64) break;
				utf16_a_437(buf + p + 64, (int)ln, nom, sizeof nom);
				{
					char esp[64];
					utf8_a_437((const u8 *)"canción ñandú.txt", (int)strlen("canción ñandú.txt"), esp, sizeof esp);
					if (!strcmp(nom, esp)) hallado = 1;
				}
				if (!sig) break;
				p += sig;
			}
			r = smb_listar(&C, fid, 0, buf, sizeof buf, &n);
		}
		cierto("la lista de la carpeta tiene el archivo (y acaba)", hallado && r == 1);
	}
	smb_cerrar(&C, fid, 0);
	/* renombra */
	r = abre("Carpeta año\\canción ñandú.txt", ACC_BORRAR | 0x00110000u, DISP_ABRIR, 0, 0, fid);
	{
		u8 d[600];
		int k = ruta("Carpeta año\\nuevo nombre.txt", d + 20);
		memset(d, 0, 20);
		d[16] = (u8)k;
		r = smb_poner(&C, fid, 10, d, 20 + (u32)k);
		cierto("renombra a «nuevo nombre.txt»", r == 0);
	}
	smb_cerrar(&C, fid, 0);
	r = abre("Carpeta año\\canción ñandú.txt", ACC_LEER, DISP_ABRIR, 0, 0, fid);
	cierto("el nombre viejo ya no está (NO_HAY)", r == SMB_E_ESTADO && C.estado == ST_NO_HAY);
	/* un archivo grande (1 MB) a trozos */
	for (i = 0; i < sizeof grande; i++)
		grande[i] = (u8)(i * 7 + (i >> 9));
	r = abre("grande.bin", ACC_ESCRIBIR, DISP_SOBRESCRIBIR_O_CREAR, OPC_NO_CARPETA, 0, fid);
	for (total = 0; r == 0 && total < sizeof grande;) {
		int k = smb_escribir(&C, fid, total, grande + total, sizeof grande - total);
		if (k <= 0) { r = k ? k : -1; break; }
		total += (u32)k;
	}
	smb_cerrar(&C, fid, &inf);
	cierto("escribe 1 MB", r == 0 && inf.tam == sizeof grande);
	r = abre("grande.bin", ACC_LEER, DISP_ABRIR, OPC_NO_CARPETA, 0, fid);
	for (total = 0; r == 0 && total < sizeof leido;) {
		int k = smb_leer(&C, fid, total, leido + total, sizeof leido - total);
		if (k <= 0) { r = k ? k : -1; break; }
		total += (u32)k;
	}
	smb_cerrar(&C, fid, 0);
	cierto("lee 1 MB igual", r == 0 && !memcmp(grande, leido, sizeof grande));
	/* borra */
	r = abre("grande.bin", ACC_BORRAR, DISP_ABRIR, OPC_NO_CARPETA, 0, fid);
	{
		u8 uno = 1;
		r = smb_poner(&C, fid, 13, &uno, 1);
	}
	smb_cerrar(&C, fid, 0);
	r = abre("grande.bin", ACC_LEER, DISP_ABRIR, 0, 0, f2);
	cierto("borra grande.bin", r == SMB_E_ESTADO && C.estado == ST_NO_HAY);
	/* carpeta no vacía */
	r = abre("Carpeta año", ACC_BORRAR, DISP_ABRIR, OPC_CARPETA, 0, fid);
	{
		u8 uno = 1;
		r = smb_poner(&C, fid, 13, &uno, 1);
		cierto("no borra una carpeta con cosas (NO_VACIA)", r == SMB_E_ESTADO && C.estado == ST_NO_VACIA);
	}
	smb_cerrar(&C, fid, 0);
	r = abre("no\\existe.txt", ACC_LEER, DISP_ABRIR, 0, 0, fid);
	cierto("un camino que no existe da error", r == SMB_E_ESTADO);
	/* el espacio libre */
	{
		u8 d[64];
		r = abre("", ACC_LISTAR, DISP_ABRIR, OPC_CARPETA, 0, fid);
		r = r ? r : smb_info_fs(&C, fid, 7, d, sizeof d, &n);
		cierto("pide el espacio del volumen", r == 0 && n >= 32);
		smb_cerrar(&C, fid, 0);
	}
	smb_sale(&C);
	printf("== cliente: %d bien, %d mal ==\n", bien, mal);
	return mal != 0;
}
