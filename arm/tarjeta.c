/* tarjeta.c - la micro-SD desde el núcleo (etapa 2): las órdenes «tarjeta»
 * (la tarjeta, su FAT, la raíz y el arranque con dos copias) y «ver»
 * (un archivo de texto, como config.txt), y lo que necesita la carga por red
 * para que una versión se QUEDE: guardarla en la ranura que no es la
 * estable, confirmarla tras arrancar de la tarjeta y el aviso (ranuras.h).
 *
 * La tarjeta se pone en marcha cuando hace falta (no al arrancar: así no
 * cambia nada en el tiempo del arranque ni en el salto en caliente) y cada
 * orden vuelve a leer el FAT desde el principio.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ranuras.h"
#include "sd.h"
#include "copias.h"
#include "red.h"
#include "actualiza.h"

static FatDisco disco;
static Fat fat;
static void (*vig_paso)(void);

#ifdef PRUEBA_CORTE
/* Solo en un núcleo de QEMU: «hispa.corte=N» hace que, mientras se guarda
 * una versión, la escritura N de la tarjeta no llegue y el núcleo se quede
 * parado («#CORTE N» por la serie): pruebas_qemu.py mata QEMU ahí, como un
 * corte de luz, y mira qué ha quedado en la tarjeta. */
MARCA_NO_PLACA(marca_prueba_corte, "PRUEBA_CORTE");
static int corte_activo;
static u32 corte_n, corte_cuenta;
int sd_corte_antes_de_escribir(void)
{
	if (!corte_activo)
		return 0;
	if (!corte_n) {
		char b[16];
		u32 x = 0;
		if (arranque_valor("hispa.corte", b, sizeof b))
			for (const char *p = b; *p >= '0' && *p <= '9'; p++)
				x = x * 10 + (u32)(*p - '0');
		corte_n = x ? x : 0xFFFFFFFFu;
	}
	if (++corte_cuenta >= corte_n) {
		serie_dice("#CORTE %u", corte_cuenta);
		irq_cierra();
		for (;;)
			espera_evento();
	}
	return 0;
}
static void corte_pon(int x)
{
	if (!x && corte_activo)
		serie_dice("#CORTE fin %u", corte_cuenta);	/* las escrituras que ha habido */
	corte_activo = x;
	corte_cuenta = 0;
}
#define CORTE(x) corte_pon(x)
#else
#define CORTE(x) ((void)0)
#endif

static int d_lee(void *c, u32 lba, u8 *b) { (void)c; return sd_lee(lba, b); }
static int d_escribe(void *c, u32 lba, const u8 *b) { (void)c; return sd_escribe(lba, b); }
static void d_paso(void) { if (vig_paso) vig_paso(); }

/* la tarjeta y su FAT, desde cero; 0 y el motivo en m si no */
static int prepara(char *m, int n)
{
	if (!sd_inicia()) {
		formato(m, n, "la tarjeta no está lista: %s", sd_motivo());
		return 0;
	}
	disco.lee = d_lee;
	disco.escribe = d_escribe;
	disco.paso = d_paso;
	disco.sectores = sd_info.sectores > 0xFFFFFFFFull ? 0xFFFFFFFFu : (u32)sd_info.sectores;
	int r = fat_monta(&fat, &disco);
	if (r) {
		formato(m, n, "%s: %s", fat_error(r), fat.motivo);
		return 0;
	}
	return 1;
}

/* una ranura: lo que dice el ESTADO y lo que hay DE VERDAD en la tarjeta
 * (I-1), y si su paquete vino por la red (I-2). Una ranura sin apuntar en el
 * estado no es «vacía»: puede quedar en la tarjeta un paquete (sano o no). */
static void ranura_texto(char *b, int n, const Estado *e, int r)
{
	const RanuraInfo *i = &e->r[r];
	RanuraInfo t;
	const char *q = copias_ranura_sana(&fat, r, &t);
	int hay = q ? fat_busca(&fat, ranura_archivo[r], &(FatEntrada){0}) : 1;	/* 1 está, 0 no, <0 no se lee */
	int fi = q ? -1 : copias_ranura_firmada(&fat, r);
	const char *firma = fi > 0 ? "firmado: vino por la red" : "sin firma: de la imagen grabada";
	if (!i->serie) {
		if (!q)
			formato(b, n, "sin apuntar en el estado; en la tarjeta queda un paquete sano (Hispa-ARM %u.%u.%u, serie %u, %s)",
				t.mayor, t.menor, t.parche, (u32)t.serie, firma);
		else if (hay == 1)
			formato(b, n, "sin apuntar en el estado; en la tarjeta queda un paquete ESTROPEADO (%s)", q);
		else if (hay == 0)
			formato(b, n, "sin apuntar en el estado; no hay paquete en la tarjeta");
		else
			formato(b, n, "sin apuntar en el estado; la tarjeta no se puede mirar (%s)", q);
		return;
	}
	int k = formato(b, n, "Hispa-ARM %u.%u.%u, serie %u, %u octetos%s%s", i->mayor, i->menor, i->parche,
			(u32)i->serie, i->tam, e->estable == r ? ": ESTABLE" : "",
			e->nueva == r ? (e->intentos ? ": NUEVA, por probar" : ": NUEVA, probada sin confirmar") : "");
	if (k > n - 1)
		k = n - 1;
	if (q) {
		if (hay == 1)
			formato(b + k, n - k, "; ESTROPEADA en la tarjeta (%s)", q);
		else if (hay == 0)
			formato(b + k, n - k, "; FALTA en la tarjeta (no está el archivo)");
		else
			formato(b + k, n - k, "; la tarjeta no se puede mirar (%s)", q);
		return;
	}
	formato(b + k, n - k, "; sana%s, %s", !ranura_misma(&t, i) ? " pero NO es la del estado" : "",
		fi > 0 ? "firmada (vino por la red)" : "sin firma (de la imagen grabada)");
}

static int una_linea(void *dato, const FatEntrada *e)
{
	int *n = dato;
	(*n)++;
	if (e->atributos & 0x10)
		con_dice("  %-13s %10s  %s", e->nombre, "<carpeta>", e->largo);
	else
		con_dice("  %-13s %10u  %s", e->nombre, e->tam, e->largo);
	return 0;
}

void tarjeta_orden(int narg, char **arg)
{
	(void)narg; (void)arg;
	char m[200];
	vig_paso = actualiza_paso_tarjeta;	/* (T-1) */
	if (!prepara(m, sizeof m)) {
		con_dice("Tarjeta: %s.", m);
		return;
	}
	u32 v = sd_info.version_hc;
	con_dice("Tarjeta: %s, %u MiB (%u sectores), %s.", sd_tipo_texto(sd_info.tipo),
		 (u32)(sd_info.sectores >> 11), (u32)sd_info.sectores, sd_info.fabricante);
	con_dice("Lector: EMMC (SDHCI %u.00, fabricante 0x%02x), reloj %u kHz (base %u kHz), %u hilos.",
		 ((v >> 16) & 0xFF) + 1, v >> 24, sd_info.reloj_hz / 1000, sd_info.base_hz / 1000, (u32)sd_info.ancho);
	u32 g = fat_grupo_octetos(&fat);
	fat_cuenta_libres(&fat);	/* (H5) contados, no los de FSInfo */
	if (fat.libres != 0xFFFFFFFFu)
		con_dice("Partición 1: FAT%d «%s», grupos de %u octetos, %u MiB libres de %u.", fat.tipo, fat.etiqueta, g,
			 (u32)((u64)fat.libres * g >> 20), (u32)((u64)fat.grupos * g >> 20));
	else
		con_dice("Partición 1: FAT%d «%s», grupos de %u octetos, %u MiB.", fat.tipo, fat.etiqueta, g,
			 (u32)((u64)fat.grupos * g >> 20));
	/* (D-1) el bit de «sucio» de FAT[1], solo leído: tras una escritura que no
	 * acabó (un corte de luz) se queda puesto, y aquí se ve */
	int su = fat_volumen_sucio(&fat);
	if (su == 0)
		con_dice("Volumen: limpio.");
	else if (su > 0)
		con_dice("Volumen: marcado SUCIO (una escritura no acabó, o se sacó sin expulsar): repásalo en un PC (chkdsk o fsck).");
	else
		con_dice("Volumen: no se sabe si está limpio (%s).", fat.motivo);
	con_dice("En la raíz:");
	int n = 0;
	int r = fat_lista(&fat, una_linea, &n);
	if (r < 0)
		con_dice("  (la raíz no se puede leer entera: %s)", fat.motivo);
	con_dice("  %u archivos.", (u32)n);
	Estado e;
	int copia;
	if (copias_lee_estado(&fat, &e, &copia)) {
		static char a[260], b[260];
		ranura_texto(a, sizeof a, &e, 0);
		ranura_texto(b, sizeof b, &e, 1);
		con_dice("Arranque con dos copias (estado: copia %u, secuencia %u):", (u32)copia, e.secuencia);
		con_dice("  ranura A (NUCLEO_A.PAQ): %s", a);
		con_dice("  ranura B (NUCLEO_B.PAQ): %s", b);
		if (e.aviso)
			con_dice("  AVISO %u (suceso %u): %s.", e.aviso, e.suceso, aviso_texto(e.aviso));
	} else
		con_dice("Arranque con dos copias: NO (no hay %s que valga; kernel8.img arranca directamente).", EST_ARCHIVO);
}

#define VER_MAX 16384u
#define VER_TOPE (1u << 20)	/* (H4) un archivo de texto más grande no se mira */
void tarjeta_ver(int narg, char **arg)
{
	static u8 b[VER_MAX];
	char m[200];
	FatEntrada e;
	if (narg < 2) {
		con_dice("Escriba «ver config.txt» (un archivo de texto de la raíz de la tarjeta).");
		return;
	}
	vig_paso = actualiza_paso_tarjeta;	/* (T-1) */
	if (!prepara(m, sizeof m)) {
		con_dice("Tarjeta: %s.", m);
		return;
	}
	int r = fat_busca(&fat, arg[1], &e);
	if (r < 0) {
		con_dice("No se puede buscar «%s»: %s.", arg[1], fat.motivo);
		return;
	}
	if (!r) {
		con_dice("«%s» no está en la raíz de la tarjeta.", arg[1]);
		return;
	}
	if (e.tam > VER_TOPE) {		/* (H4) ni se recorre su cadena */
		con_dice("«%s» mide %u octetos: demasiado para «ver» (hasta %u).", e.nombre, e.tam, VER_TOPE);
		return;
	}
	u32 cuantos = e.tam < VER_MAX ? e.tam : VER_MAX;
	r = fat_lee(&fat, &e, 0, b, cuantos);
	if (r < 0) {
		con_dice("No se puede leer «%s»: %s.", e.nombre, fat.motivo);
		return;
	}
	for (int i = 0; i < r; i++)
		if (b[i] == 0) {
			con_dice("«%s» (%u octetos) no es de texto (lleva octetos a cero).", e.nombre, e.tam);
			return;
		}
	con_dice("---- %s (%u octetos) ----", e.nombre, e.tam);
	/* lo de la tarjeta es hostil: ni ESC ni controles C0/C1 llegan a la consola */
	for (int i = 0; i < r; i++) {
		u8 c = b[i];
		if (c == '\n')
			con_texto("\n");
		else if (c == '\r')
			continue;
		else if (c == '\t' || (c >= 0x20 && c != 0x7F && c < 0x80))
			con_letra((char)c);
		else if (c == 0xC2 && i + 1 < r && b[i + 1] >= 0x80 && b[i + 1] < 0xA0) {
			con_letra('?');
			i++;
		} else if (c >= 0x80)
			con_letra((char)c);
		else
			con_letra('?');
	}
	if (r && b[r - 1] != '\n')
		con_texto("\n");
	if (e.tam > cuantos)
		con_dice("---- (solo los primeros %u octetos de %u) ----", cuantos, e.tam);
	else
		con_dice("---- fin ----");
}

/* ---- guardar, confirmar, el aviso (copias.c hace el trabajo) ---- */

static int remonta(Fat *f, void *ctx)
{
	char m[160];
	(void)f; (void)ctx;
	return prepara(m, sizeof m);
}

int tarjeta_guarda(const u8 *paq, u32 tam, void (*paso)(void), char *m, int n, int *ranura)
{
	vig_paso = paso;
	*ranura = -1;
	if (!prepara(m, n))
		return 0;
	CORTE(1);
	int ok = copias_guarda(&fat, paq, tam, m, n, ranura, remonta, 0);
	CORTE(0);
	return ok;
}

int tarjeta_confirma(int ranura, char *m, int n)
{
	vig_paso = actualiza_paso_tarjeta;	/* (T-1) */
	return prepara(m, n) && copias_confirma(&fat, ranura, m, n);
}

int tarjeta_adopta(int ranura, char *m, int n)
{
	vig_paso = actualiza_paso_tarjeta;	/* (T-1) */
	return prepara(m, n) && copias_adopta(&fat, ranura, m, n);
}

int tarjeta_aviso_visto(char *m, int n)
{
	vig_paso = actualiza_paso_tarjeta;	/* (T-1) */
	return prepara(m, n) && copias_aviso_visto(&fat, m, n);
}

int tarjeta_estado(Estado *e)
{
	char m[160];
	int copia;
	vig_paso = actualiza_paso_tarjeta;	/* (T-1) */
	return prepara(m, sizeof m) && copias_lee_estado(&fat, e, &copia);
}
