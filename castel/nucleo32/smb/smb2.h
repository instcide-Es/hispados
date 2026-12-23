/* smb2.h - SMB.BIN: el cliente SMB 2 y 3 ([MS-SMB2]) sobre TCP 445 ([MS-SMB2]
 * 2.1: la cabecera de 4 octetos del transporte directo). Dialectos 2.0.2,
 * 2.1, 3.0, 3.0.2 y 3.1.1 (con la preautenticación SHA-512); nunca SMB1.
 * Firma HMAC-SHA256 (2.x) y AES-128-CMAC (3.x); cifrado AES-128-CCM (3.0,
 * 3.0.2, 3.1.1) y AES-128-GCM (3.1.1). Un pedido cada vez (síncrono).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB2_H
#define HISPA_SMB2_H
#include "cripto.h"
#include "ntlm.h"

/* ---- los errores (negativos; 0 es «bien») ---- */
#define SMB_E_RED (-100)		/* la conexión se ha caído o no se ha podido hacer */
#define SMB_E_TIEMPO (-101)		/* el servidor no contesta a tiempo */
#define SMB_E_PROTOCOLO (-102)		/* lo que contesta no se entiende (o se sale de sus límites) */
#define SMB_E_FIRMA (-103)		/* la firma de la respuesta no vale */
#define SMB_E_CLAVE (-104)		/* usuario o contraseña incorrectos */
#define SMB_E_CUENTA (-105)		/* la cuenta está desactivada, bloqueada o caducada */
#define SMB_E_RECURSO (-106)		/* ese recurso compartido no existe */
#define SMB_E_CIFRADO (-107)		/* el servidor exige cifrado y no se ha podido acordar */
#define SMB_E_SIN_FIRMA (-108)		/* el servidor exige firma y la sesión (invitado) no puede */
#define SMB_E_DIALECTO (-109)		/* el servidor no habla SMB 2/3 (solo SMB1, que no se usa) */
#define SMB_E_NTLM (-110)		/* la autenticación no se entiende */
#define SMB_E_ESTADO (-111)		/* el servidor ha dicho que no: el NTSTATUS, en c->estado */
#define SMB_E_RECHAZADA (-112)		/* nadie escucha en el puerto 445 */
#define SMB_E_INALCANZABLE (-113)	/* no se encuentra el equipo */
#define SMB_E_DESCONECTADO (-114)	/* aún no hay sesión */
#define SMB_E_INVITADO (-115)		/* el servidor no deja entrar como invitado */
#define SMB_E_VALIDAR (-116)		/* la comprobación del dialecto (VALIDATE_NEGOTIATE) no cuadra: alguien en medio */
#define SMB_E_NO_USUARIO (-117)		/* se dio usuario y el servidor contesta con una sesión de invitado: no se entra */
#define SMB_E_AMBIGUO (-118)		/* (SM-17) ese nombre (con «_») se enseña igual que otro de su carpeta: no se toca */
#define SMB_E_NO_MIRADA (-119)		/* (SM-17) no se ha podido mirar la carpeta para saberlo: no se toca */

/* ---- algunos NTSTATUS ([MS-ERREF] 2.3) ---- */
#define ST_OK 0x00000000u
#define ST_PENDIENTE 0x00000103u
#define ST_MAS 0xC0000016u		/* STATUS_MORE_PROCESSING_REQUIRED */
#define ST_DESBORDA 0x80000005u		/* STATUS_BUFFER_OVERFLOW */
#define ST_NO_MAS 0x80000006u		/* STATUS_NO_MORE_FILES */
#define ST_FIN 0xC0000011u		/* STATUS_END_OF_FILE */
#define ST_LOGON 0xC000006Du
#define ST_SESION_CADUCADA 0xC000035Cu
#define ST_SESION_BORRADA 0xC0000203u
#define ST_RED_BORRADA 0xC00000C9u
#define ST_MAL_RECURSO 0xC00000CCu
#define ST_NO_HAY 0xC0000034u
#define ST_SIN_CAMINO 0xC000003Au
#define ST_NO_ARCHIVO 0xC000000Fu
#define ST_YA_ESTA 0xC0000035u
#define ST_DENEGADO 0xC0000022u
#define ST_COMPARTIDO 0xC0000043u
#define ST_NO_VACIA 0xC0000101u
#define ST_ES_CARPETA 0xC00000BAu
#define ST_NO_CARPETA 0xC0000103u
#define ST_LLENO 0xC000007Fu
#define ST_NOMBRE 0xC0000033u
#define ST_PROTEGIDO 0xC00000A2u
#define ST_NO_BORRAR 0xC0000121u
#define ST_BORRANDO 0xC0000056u
#define ST_CERRADO 0xC0000128u
#define ST_NO_SOPORTADO 0xC00000BBu
#define ST_CUOTA 0xC0000044u

/* lo que da CREATE (y CLOSE con POSTQUERY): los tiempos en FILETIME */
struct smb_info {
	u64 creado, acceso, escrito, cambiado, tam, ocupa;
	u32 atributos;
};

/* el transporte: lo pone quien usa el cliente (RED.BIN en Hispa; los
 * enchufes del anfitrión en las pruebas) */
struct smb_transporte {
	void *ctx;
	int (*conectar)(void *ctx, u32 ip, u32 puerto, u32 espera_ms);	/* >= 0: la conexión; < 0: SMB_E_... */
	int (*enviar)(void *ctx, int h, const u8 *d, u32 n);		/* 0, o SMB_E_... */
	int (*recibir)(void *ctx, int h, u8 *d, u32 cabe, u32 espera_ms);	/* > 0 los recibidos; 0: cerrada; < 0: SMB_E_... */
	void (*cerrar)(void *ctx, int h);
	void (*azar)(u8 *d, u32 n);
	u64 (*hora)(void);						/* FILETIME de ahora (UTC) */
	/* (SM-19; puede ser nulo) lo que manda el servidor antes de que el
	 * cliente saque sus claves (su respuesta al NEGOTIATE, su reto de NTLM),
	 * para removerlo en el azar: lo que saque «azar» después depende de ello */
	void (*remueve)(const u8 *d, u32 n);
};

#define SMB_TOPE_DATOS 65536		/* lo más que se lee o se escribe de una vez */
#define SMB_TAM_BUF (SMB_TOPE_DATOS + 1024)

struct smb_conex {
	const struct smb_transporte *t;
	int tcp;			/* -1: sin conexión */
	u32 ip, puerto;
	char servidor[64];		/* como lo ha escrito el usuario (o la IP), en la 437 */
	char recurso[96];		/* el recurso compartido */
	char usuario[64], dominio[64], estacion[16];
	u8 hash_nt[16];			/* MD4 de la contraseña (para volver a entrar si se cae) */
	int anonimo;			/* sin usuario: lo único con lo que se acepta una sesión de invitado */
	int exigir_firma;		/* (pruebas, y SMB.INI) firmar siempre, aunque el servidor no lo pida */
	u32 dialecto_max;		/* el más alto que se ofrece (0x311 normalmente) */
	/* lo acordado */
	u16 dialecto;
	u16 modo_servidor;
	u32 capacidades;
	u32 max_leer, max_escribir, max_trans;
	u8 guid_cliente[16], guid_servidor[16];
	u16 cifra;			/* 0: ninguno; 1: AES-128-CCM; 2: AES-128-GCM */
	u8 preauth[64];
	u8 sal[32];
	u64 sesion;
	u16 banderas_sesion;
	int firmar, cifrar, invitado;
	int claves_cifrado;		/* clave_c2s y clave_s2c están derivadas (3.x, cifrado acordado, sesión con clave):
					 * solo entonces se cifra y se acepta una respuesta cifrada */
	u8 clave_sesion[16], clave_firma[16], clave_c2s[16], clave_s2c[16];
	u32 arbol;
	u8 clase_recurso;
	u32 banderas_recurso;
	u64 siguiente_id;
	u32 creditos;
	u64 nonce;
	u32 estado;			/* el último NTSTATUS */
	u32 espera_ms;			/* lo que se espera cada respuesta */
	int listo;			/* con sesión y árbol */
	int validado;			/* el servidor ha contestado a la comprobación del dialecto, y cuadra (< 3.1.1) */
	char texto[160];		/* el detalle del último fallo (para el registro y la ventana) */
	/* el pedido y la respuesta (la respuesta, ya descifrada) */
	u8 tx[SMB_TAM_BUF + 64];
	u8 rx[SMB_TAM_BUF + 64];
	u32 n_rx;
};

void smb_prepara(struct smb_conex *c, const struct smb_transporte *t);
/* todo: TCP, NEGOTIATE, SESSION_SETUP y TREE_CONNECT al recurso */
int smb_entra(struct smb_conex *c);
void smb_sale(struct smb_conex *c);	/* TREE_DISCONNECT, LOGOFF y cerrar */
void smb_corta(struct smb_conex *c);	/* solo cerrar (sin hablar) */
/* ¿es un error que se arregla volviendo a entrar? */
int smb_caida(const struct smb_conex *c, int r);

/* las órdenes (0, o un error; con SMB_E_ESTADO, el NTSTATUS en c->estado) */
int smb_crear(struct smb_conex *c, const u8 *nombre, u32 n, u32 acceso, u32 disposicion, u32 opciones,
	      struct smb_info *info, u8 fid[16]);
int smb_cerrar(struct smb_conex *c, const u8 fid[16], struct smb_info *info);
int smb_leer(struct smb_conex *c, const u8 fid[16], u64 pos, u8 *d, u32 n);			/* >= 0: los leídos */
int smb_escribir(struct smb_conex *c, const u8 fid[16], u64 pos, const u8 *d, u32 n);	/* >= 0: los escritos */
/* QUERY_DIRECTORY de FileDirectoryInformation: lo devuelto, en d (n octetos); 1 si ya no hay más */
int smb_listar(struct smb_conex *c, const u8 fid[16], int reiniciar, u8 *d, u32 cabe, u32 *n);
/* (SM-21) lo mismo, pero solo lo que casa con el patrón (UTF-16LE, con «*» y «?»): filtra el servidor */
#define SMB_MAX_PATRON (2 * 255)
int smb_listar_patron(struct smb_conex *c, const u8 fid[16], int reiniciar, const u8 *patron, u32 np, u8 *d, u32 cabe, u32 *n);
int smb_poner(struct smb_conex *c, const u8 fid[16], u8 clase, const u8 *d, u32 n);
int smb_info_fs(struct smb_conex *c, const u8 fid[16], u8 clase, u8 *d, u32 cabe, u32 *n);
int smb_ioctl(struct smb_conex *c, const u8 fid[16], u32 ctl, const u8 *ent, u32 ne, u8 *sal, u32 cabe, u32 *ns);
int smb_eco(struct smb_conex *c);
/* (srvsvc) TREE_CONNECT a otro árbol en la misma sesión: da su número */
int smb_arbol(struct smb_conex *c, const char *recurso, u32 *arbol);
void smb_suelta_arbol(struct smb_conex *c, u32 arbol);

/* lo de dentro, para las pruebas del analizador */
int smb_mira_respuesta(struct smb_conex *c, const u8 *d, u32 n, u16 orden);

/* accesos y disposiciones ([MS-SMB2] 2.2.13, [MS-FSCC]) */
#define ACC_LEER 0x00120089u		/* FILE_GENERIC_READ */
#define ACC_ESCRIBIR 0x0012019Fu	/* FILE_GENERIC_READ | FILE_GENERIC_WRITE */
#define ACC_BORRAR 0x00010080u		/* DELETE | FILE_READ_ATTRIBUTES */
#define ACC_ATRIBUTOS 0x00000180u	/* FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES */
#define ACC_LISTAR 0x00100081u		/* FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE */
#define ACC_TUBERIA 0x0012019Fu
#define DISP_ABRIR 1u
#define DISP_CREAR 2u
#define DISP_ABRIR_O_CREAR 3u
#define DISP_SOBRESCRIBIR_O_CREAR 5u
#define OPC_CARPETA 0x00000001u
#define OPC_NO_CARPETA 0x00000040u
#define FA_CARPETA 0x10u
#endif
