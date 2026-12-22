/* secuencia.h - los pedidos de archivos que se graban (cliente_anfitrion.c,
 * modo «graba», contra el servidor de pruebas) y que fuzz_analizadores.c
 * repite contra la grabación mutada. Los dos hacen EXACTAMENTE lo mismo
 * (por eso está aquí, una sola vez): si no, los números de mensaje no
 * cuadrarían y la grabación se quedaría en el primer pedido distinto.
 * Pasa por todas las respuestas con datos: CREATE, READ, WRITE,
 * QUERY_DIRECTORY (con entradas y el final), QUERY_INFO, CLOSE (con y sin
 * la información) y un error.
 * En el recurso tiene que haber: a\b.txt (unos miles de octetos), a\b→.txt
 * (con esa flecha, que no está en la 437) y otro.txt.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef SMB_PRUEBAS_SECUENCIA_H
#define SMB_PRUEBAS_SECUENCIA_H
#include "../smb2.h"
#include "../nombres.h"
#include "../perdidos.h"

static int secuencia_archivos(struct smb_conex *c)
{
	static u8 d[70000];
	u8 fid[16], nom[64];
	struct smb_info inf;
	u32 l;
	int k, r, i;

	/* un archivo: leerlo (y lo que no se puede: escribir en él, listarlo) */
	k = ruta_utf16("a\\b.txt", nom, sizeof nom);
	r = smb_crear(c, nom, (u32)k, ACC_LEER, DISP_ABRIR, 0, &inf, fid);
	smb_leer(c, fid, 0, d, 65536);
	smb_leer(c, fid, 1000, d, 100);
	smb_escribir(c, fid, 0, d, 100);
	smb_listar(c, fid, 1, d, sizeof d, &l);
	smb_info_fs(c, fid, 7, d, 64, &l);
	smb_cerrar(c, fid, &inf);
	/* una carpeta: su lista, hasta el final */
	k = ruta_utf16("a", nom, sizeof nom);
	if (!smb_crear(c, nom, (u32)k, ACC_LISTAR, DISP_ABRIR, OPC_CARPETA, 0, fid)) {
		for (i = 0; i < 3 && smb_listar(c, fid, i == 0, d, 8192, &l) == 0; i++)
			;
		smb_cerrar(c, fid, 0);
	}
	/* la raíz: la lista y el espacio */
	if (!smb_crear(c, nom, 0, ACC_LISTAR, DISP_ABRIR, OPC_CARPETA, 0, fid)) {
		smb_listar(c, fid, 1, d, sizeof d, &l);
		smb_info_fs(c, fid, 7, d, 64, &l);
		smb_cerrar(c, fid, 0);
	}
	/* escribir en uno nuevo */
	k = ruta_utf16("a\\nuevo.txt", nom, sizeof nom);
	if (!smb_crear(c, nom, (u32)k, ACC_ESCRIBIR, DISP_SOBRESCRIBIR_O_CREAR, OPC_NO_CARPETA, &inf, fid)) {
		memset(d, 'x', 200);
		smb_escribir(c, fid, 0, d, 200);
		smb_cerrar(c, fid, &inf);
	}
	/* (SM-17) por un nombre con «_»: se mira la carpeta (perdidos.c). En «a»
	 * hay «b→.txt», que se ve «b_.txt»: para borrar (no se borra: solo se
	 * abre), y para leer; y una carpeta del camino que no está */
	if (!smb_abre_modo(c, "a\\b_.txt", 0x10, &inf, fid))
		smb_cerrar(c, fid, 0);
	if (!smb_abre_modo(c, "a\\b_.txt", 0, &inf, fid))
		smb_cerrar(c, fid, 0);
	if (!smb_abre_modo(c, "a_\\b.txt", 1, &inf, fid))
		smb_cerrar(c, fid, 0);
	/* y uno que no está */
	k = ruta_utf16("no\\esta.txt", nom, sizeof nom);
	smb_crear(c, nom, (u32)k, ACC_LEER, DISP_ABRIR, 0, 0, fid);
	smb_eco(c);
	smb_sale(c);
	return r;
}
#endif
