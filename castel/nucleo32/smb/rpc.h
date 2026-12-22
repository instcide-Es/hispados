/* rpc.h - SMB.BIN: NetrShareEnum de srvsvc ([MS-SRVS]) por DCE/RPC (C706)
 * sobre la tubería del recurso IPC$.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_RPC_H
#define HISPA_SMB_RPC_H
#include "smb2.h"

#define RPC_MAX 128
#define RPC_E_MAL (-200)		/* la respuesta de RPC no se entiende */
#define RPC_E_NEGADO (-201)		/* el servidor no da la lista */

struct recurso {
	char nombre[81];
	char comentario[81];
	u32 tipo;			/* STYPE_: 0 disco, 1 impresora, 3 IPC; 0x80000000 especial ($) */
};

/* con c ya en IPC$: la lista (cuántos, o < 0) */
int rpc_recursos(struct smb_conex *c, struct recurso *r, int max);
/* lo de dentro (para las pruebas) */
int rpc_bind(u8 *d);
int rpc_pide_lista(u8 *d, const char *servidor);
int rpc_junta(const u8 *d, u32 n, u8 tipo, u8 *stub, u32 cabe);
int rpc_lee_lista(const u8 *d, u32 n, struct recurso *r, int max);
#endif
