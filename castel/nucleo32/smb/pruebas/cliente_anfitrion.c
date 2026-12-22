/* cliente_anfitrion.c - pruebas de smb2.c en el anfitrión: el mismo cliente
 * de SMB.BIN, con los enchufes de Linux por transporte, contra
 * servidor_smb.py. Uso:
 *   cliente_anfitrion PUERTO USUARIO CLAVE RECURSO [dialecto_max] [modo]
 * modo: todo (por omisión), entrar (solo entrar y salir), corte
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

static int t_enviar(void *ctx, int h, const u8 *d, u32 n)
{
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
	{
		char clave[128];
		utf8_a_437((const u8 *)argv[3], (int)strlen(argv[3]), clave, sizeof clave);
		if (ntlm_hash_nt(clave, (u32)strlen(clave), C.hash_nt))
			return 2;
		memset(clave, 0, sizeof clave);
	}
	smb_prepara(&C, &TR);
	r = smb_entra(&C);
	printf("entrar: %d (%s) dialecto %x firma %d cifra %d/%d invitado %d validado %d\n", r, C.texto, C.dialecto, C.firmar, C.cifrar, C.cifra, C.invitado, C.validado);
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
	if (!strcmp(modo, "entrar")) {
		if (!r)
			smb_sale(&C);
		return r ? -r : 0;
	}
	cierto("entra en el recurso", r == 0);
	if (r)
		return 1;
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
	/* (el servidor de pruebas distingue mayúsculas, como Samba en ext4 con «case sensitive»: no se exige) */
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
