/* cmdline.c - lo que se escribe en cmdline.txt de la tarjeta (la clave de
 * la consola remota, «hispa.clave=…», y la dirección fija, «hispa.ip=…»).
 * El firmware de la GPU lee cmdline.txt y lo da de dos maneras; se prueba
 * primero la del buzón y, si no, la del árbol de dispositivos:
 *  1. la etiqueta GET_COMMAND_LINE (0x00050001) del buzón (documentación
 *     pública de Raspberry Pi, «Mailbox property interface»);
 *  2. el árbol de dispositivos (DTB) que deja en x0 al saltar a
 *     kernel8.img: la propiedad «bootargs» del nodo /chosen (formato
 *     «flattened devicetree» de la especificación pública Devicetree
 *     v0.4, capítulo 5: cabecera con la firma 0xd00dfeed, bloque de
 *     estructura con FDT_BEGIN_NODE/END_NODE/PROP/NOP/END y bloque de
 *     nombres).
 * La línea NO se escribe nunca entera por la serie ni en pantalla: el
 * firmware le añade cosas de la placa (entre ellas la MAC) y lleva la clave.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"
#include "actualiza.h"

static char linea[2048];
static const char *origen = "ninguno";

static int por_buzon(void)
{
	static volatile u32 __attribute__((aligned(16))) m[6 + 512 + 2];
	u32 tam = 512 * 4;
	m[0] = (u32)(6 + 512) * 4;
	m[1] = 0;
	m[2] = 0x00050001;
	m[3] = tam;
	m[4] = 0;
	for (u32 i = 0; i < 512; i++)
		m[5 + i] = 0;
	m[5 + 512] = 0;
	if (!buzon_llama(m) || !(m[4] & 0x80000000u))
		return 0;
	u32 n = m[4] & 0x7FFFFFFF;
	if (n > tam)
		n = tam;
	if (n >= sizeof linea)
		n = sizeof linea - 1;
	const volatile u8 *p = (const volatile u8 *)&m[5];
	u32 k = 0;
	for (u32 i = 0; i < n && p[i]; i++)
		linea[k++] = (char)p[i];
	linea[k] = 0;
	return 1;
}

static int por_dtb(u64 dtb)
{
	if (!dtb || (dtb & 7) || dtb >= 0x3F000000UL)
		return 0;
	return dtb_bootargs((const u8 *)(usize)dtb, 0x100000, linea, sizeof linea);
}

void arranque_lee(u64 dtb)
{
	linea[0] = 0;
#ifdef PRUEBA_SIN_CMDLINE
	MARCA_NO_PLACA(marca_prueba_sin_cmdline, "PRUEBA_SIN_CMDLINE");
	/* S-4: un núcleo de prueba que, cargado en caliente, se queda sin
	 * cmdline.txt (sin clave ni IP): la remota queda cerrada, nadie puede
	 * confirmar y tiene que volver la versión de la tarjeta */
	if (actualiza_en_caliente()) {
		origen = "ninguno (PRUEBA_SIN_CMDLINE)";
		return;
	}
#endif
	if (por_buzon() && linea[0])
		origen = "el buzón (GET_COMMAND_LINE)";
	else if (por_dtb(dtb) && linea[0])
		origen = "el árbol de dispositivos (/chosen/bootargs)";
	else {
		linea[0] = 0;
		origen = "ninguno (sin cmdline.txt)";
	}
	/* el Bloc de notas de Windows puede poner la marca UTF-8 (EF BB BF)
	 * delante: se cambia por espacios */
	for (usize i = 0; linea[i]; i++)
		if ((u8)linea[i] == 0xEF && (u8)linea[i + 1] == 0xBB && (u8)linea[i + 2] == 0xBF)
			linea[i] = linea[i + 1] = linea[i + 2] = ' ';
}

int arranque_valor(const char *nombre, char *b, int n)
{
	return arranque_busca(linea, nombre, b, n);
}

const char *arranque_origen(void) { return origen; }
