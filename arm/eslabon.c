/* eslabon.c - el PRIMER ESLABÓN de Hispa-ARM (etapa 2): el kernel8.img de la
 * tarjeta cuando lleva el arranque con dos copias. Lo carga el firmware de la
 * GPU como a cualquier kernel8.img; él elige cuál de las dos copias del
 * sistema (NUCLEO_A.PAQ y NUCLEO_B.PAQ) arranca, la comprueba entera y salta a
 * ella con el mismo trampolín que la carga en caliente.
 *
 * Por qué hace falta: el firmware de la Pi 3 (bootcode.bin + start.elf) no
 * tiene vuelta atrás: si kernel8.img falta, da 7 destellos y se para; y
 * «tryboot» (con autoboot.txt / tryboot.txt) la documentación de Raspberry
 * Pi lo da para el cargador de la EEPROM de la Pi 4 y la 5, no para la 3. Así
 * que la vuelta atrás la hace este eslabón, que es pequeño, no se actualiza
 * por la red (Hispa-ARM nunca escribe kernel8.img) y no decide nada por la
 * firma (eso lo hizo el núcleo que guardó la copia): solo por las sumas y el
 * estado (ranuras.c, la decisión; docs/ARM.md, el diseño entero).
 *
 * Lo que lleva: la serie, el buzón, el reloj, el vigilante, la SD, FAT, el
 * SHA-512 y lo del paquete. Ni USB, ni red, ni pantalla salvo para decir que
 * no hay nada que arrancar.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ranuras.h"
#include "sd.h"
#include "copias.h"

#define ESLABON_VERSION 1
#define BUFER ((u8 *)(usize)MAPA_BUFER)

int pantalla_lista;
extern char trampolin[], trampolin_fin[];
static FatDisco disco;
static Fat fat;

static u32 reloj(u32 id)
{
	u32 d[2] = { id, 0 };
	return buzon_etiqueta(0x00030002, d, 1, 2) >= 2 ? d[1] : 0;
}

static int d_lee(void *c, u32 lba, u8 *b) { (void)c; return sd_lee(lba, b); }
static int d_escribe(void *c, u32 lba, const u8 *b) { (void)c; return sd_escribe(lba, b); }

/* no hay nada que arrancar: decirlo (serie y pantalla) y volver a probar */
static void sin_remedio(const char *que, const char *por) __attribute__((noreturn));
static void sin_remedio(const char *que, const char *por)
{
	serie_dice("ESLABÓN: %s: %s", que, por);
	serie_dice("ESLABÓN: no hay ninguna copia del sistema que se pueda arrancar. Se vuelve a probar en 30 s.");
	if (pantalla_inicia(640, 480)) {
		rect(0, 0, 640, 480, color(120, 0, 0));
		texto(16, 16, "Hispa-ARM: NO HAY SISTEMA QUE ARRANCAR", 1, color(255, 255, 255), color(120, 0, 0));
		texto(16, 48, que, 1, color(255, 255, 255), color(120, 0, 0));
		texto(16, 72, por, 1, color(255, 255, 255), color(120, 0, 0));
		texto(16, 120, "Se vuelve a probar en 30 s. Si sigue, grabe la tarjeta de nuevo", 1, color(255, 255, 255), color(120, 0, 0));
		texto(16, 144, "(o ponga la segunda micro-SD).", 1, color(255, 255, 255), color(120, 0, 0));
	}
	espera_us(30000000);
	placa_reinicia();
}

#ifdef PRUEBA_CORTE
/* el corte de luz simulado es del núcleo (tarjeta.c); el eslabón no corta */
int sd_corte_antes_de_escribir(void) { return 0; }
#endif

static void dice(const char *t) { serie_dice("%s", t); }

void excepcion(u64 tipo, u64 esr, u64 elr, u64 far, u64 spsr, u64 lr, u64 sp)
{
	(void)spsr; (void)lr; (void)sp;
	serie_dice("ESLABÓN: EXCEPCIÓN %u (ESR 0x%x, ELR 0x%x, FAR 0x%x). Se reinicia en 10 s.",
		   (u32)tipo, (u32)esr, (u32)elr, (u32)far);
	espera_us(10000000);
	placa_reinicia();
}

void principal(u64 nivel, u64 dtb, u64 magia, u64 bloque)
{
	(void)magia; (void)bloque;
	irq_desde_cero();
	serie_inicia(reloj(4), reloj(2));
	serie_dice("");
	serie_dice("Hispa-ARM: primer eslabón %u (entró en EL%u). Elige la copia del sistema.",
		   ESLABON_VERSION, (u32)nivel);

	int ok = 0;
	for (int k = 0; k < 3 && !ok; k++)
		ok = sd_inicia();
	if (!ok)
		sin_remedio("la tarjeta no contesta", sd_motivo());
	serie_dice("Tarjeta: %s, %u MiB, reloj %u kHz, %u hilos.", sd_tipo_texto(sd_info.tipo),
		   (u32)(sd_info.sectores >> 11), sd_info.reloj_hz / 1000, (u32)sd_info.ancho);
	disco.lee = d_lee;
	disco.escribe = d_escribe;
	disco.sectores = sd_info.sectores > 0xFFFFFFFFull ? 0xFFFFFFFFu : (u32)sd_info.sectores;
	int r = fat_monta(&fat, &disco);
	if (r)
		sin_remedio("la tarjeta no tiene un FAT que se pueda leer", fat.motivo);

	Decision d;
	const char *por = 0;
	if (!copias_elige(&fat, BUFER, &d, dice, &por))
		sin_remedio("ninguna de las dos copias está sana", por ? por : "?");
	Paquete p;
	if (paquete_cabecera(BUFER, 0, &p) != PAQ_BIEN)
		sin_remedio("la copia elegida no tiene cabecera", "?");
	serie_dice("Arranco la ranura %c (Hispa-ARM %u.%u.%u, serie %u)%s%s.", ranura_letra(d.ranura),
		   p.mayor, p.menor, p.parche, (u32)p.serie,
		   d.modo == MODO_PRUEBA ? " EN PRUEBA, con el vigilante armado" : d.modo == MODO_OTRA ? ": LA OTRA COPIA" : "",
		   /* «copia de respaldo» solo si lo que arranca NO es la estable (la
		    * estable está estropeada); si no, es un aviso pendiente */
		   d.nuevo.aviso && (d.modo == MODO_OTRA || (d.modo == MODO_PRUEBA && d.vale[1 - d.ranura] == 0)) ?
			" (copia de respaldo: la estable está estropeada)" : d.nuevo.aviso ? " (hay un aviso pendiente)" : "");
	if (d.nuevo.aviso)
		serie_dice("AVISO: %s.", aviso_texto(d.nuevo.aviso));

	EslBloque b;
	memset(&b, 0, sizeof b);
	b.ranura = d.ranura;
	b.modo = d.modo;
	b.aviso = d.nuevo.aviso;
	b.aviso_serie = d.nuevo.aviso_serie;
	b.suceso = d.nuevo.suceso;
	b.secuencia = d.nuevo.secuencia;
	for (int k = 0; k < RANURAS; k++) {
		b.serie[k] = d.vale[k] == 1 ? d.info[k].serie : d.nuevo.r[k].serie;
		b.vale[k] = d.vale[k];
	}
	b.dtb = dtb;
	b.eslabon_version = ESLABON_VERSION;
	esl_escribe((u8 *)(usize)MAPA_TRASPASO, &b);

	if (d.modo == MODO_PRUEBA) {
		vigilante_particion_cero();
		vigilante_arma();	/* el núcleo nuevo lo refresca y «actualiza confirma» lo para */
	} else
		vigilante_para();	/* R-2: sin prueba, el vigilante PARADO (no se fía de lo que deje el chip) */
	serie_espera_vacia();
	memcpy((void *)(usize)MAPA_TRAMPOLIN, trampolin, (usize)(trampolin_fin - trampolin));
	barrera();
	__asm__ volatile("ic iallu; dsb ish; isb" ::: "memory");
	void (*salto)(u64, u64, u64, u64, u64, u64, u64) =
		(void (*)(u64, u64, u64, u64, u64, u64, u64))(usize)MAPA_TRAMPOLIN;
	salto(MAPA_BUFER + PAQ_CABECERA, MAPA_NUCLEO, p.tam, p.memoria, dtb, ESL_MAGIA, MAPA_TRASPASO);
	for (;;)
		espera_evento();
}
