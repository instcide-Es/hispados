/* sms_nativo.c - (CONSOLAS) el núcleo de Hispa-System en C (sms.c, z80.c,
 * psg.c) como programa de Linux, para las pruebas: lo mismo que hace
 * tests/hispasms/smsnativo.asm con el de Hispa-386 (los mismos argumentos),
 * para comparar los dos cuadro a cuadro.
 *
 * uso: sms_nativo ROM CUADROS IMAGEN.pgm [GUION|-] [MEMORIA|-] [SONIDO|-] [SAV]
 *   GUION    un octeto por cuadro: los botones del mando 1 (bit 0 arriba,
 *            1 abajo, 2 izquierda, 3 derecha, 4 botón 1, 5 botón 2) y el 7,
 *            el de pausa
 *   MEMORIA  la RAM (8 KB) y la del cartucho (32 KB), tal cual
 *   SONIDO   las muestras (22.050 por segundo, o SMS_HZ; 16 bits con signo, un canal)
 *   SAV      una partida guardada, a la RAM del cartucho antes del primer cuadro
 *   Con SMS_PAL=1, en PAL; con SMS_PPM=archivo, además la imagen en colores
 *   (P6); con SMS_VELOCIDAD=1 dice por la salida de errores cuántos cuadros
 *   por segundo da; con SMS_LINEAS=1, cuántas líneas tiene el cuadro y en
 *   qué línea salta la interrupción de cuadro (para la prueba de PAL).
 * sms_nativo -c PROGRAMA.COM
 *   un programa de CP/M (las pruebas del Z80): memoria plana, el programa en
 *   100h y las funciones 2 y 9 del sistema, por la salida normal.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../consola.h"
#include "../sms.h"
#include "../z80.h"

static unsigned char *lee(const char *ruta, long *n)
{
	FILE *f = fopen(ruta, "rb");
	unsigned char *d;

	if (!f)
		return 0;
	fseek(f, 0, SEEK_END);
	*n = ftell(f);
	fseek(f, 0, SEEK_SET);
	d = malloc((size_t)*n + 1);
	if (!d || fread(d, 1, (size_t)*n, f) != (size_t)*n) {
		fclose(f);
		free(d);
		return 0;
	}
	fclose(f);
	return d;
}

static void letra(char c) { putchar(c); if (c == '\n') fflush(stdout); }

int main(int argc, char **argv)
{
	const struct consola *c = &consola_sms;
	unsigned char *rom, *guion = 0;
	long n, ng = 0, i, cuadros;
	char error[160];
	FILE *son = 0, *f;
	c_i16 m[8192];
	const char *e;
	clock_t t0;

	if (argc >= 3 && !strcmp(argv[1], "-c")) {
		rom = lee(argv[2], &n);
		if (!rom)
			return 1;
		return sms_cpm(rom, (c_u32)n, letra, 0);
	}
	if (argc < 4)
		return 2;
	rom = lee(argv[1], &n);
	if (!rom || !n)
		return 1;
	if ((e = getenv("SMS_PAL")) && *e == '1')
		c->opcion("pal", 1);
	c->sonido_hz((e = getenv("SMS_HZ")) ? (c_u32)atoi(e) : 22050);
	if (c->cargar(rom, (c_u32)n, error, sizeof error)) {
		fprintf(stderr, "sms_nativo: %s\n", error);
		return 1;
	}
	cuadros = atol(argv[2]);
	if (argc > 4 && strcmp(argv[4], "-"))
		guion = lee(argv[4], &ng);
	if (argc > 6 && strcmp(argv[6], "-"))
		son = fopen(argv[6], "wb");
	if (argc > 7) {
		long ns;
		unsigned char *s = lee(argv[7], &ns);
		c_u32 largo;
		c_u8 *p = sms_pila_dentro(&largo);
		if (s) {
			memcpy(p, s, (size_t)(ns < (long)largo ? ns : (long)largo));
			free(s);
		}
	}
	t0 = clock();
	for (i = 0; i < cuadros; i++) {
		unsigned b = guion && i < ng ? guion[i] : 0, cb = b & 0x0F;
		int k;
		if (b & 0x10)
			cb |= CB_B;	/* el botón 1 */
		if (b & 0x20)
			cb |= CB_A;	/* el botón 2 */
		if (b & 0x80)
			cb |= CB_START;	/* la pausa */
		c->cuadro(cb, 0);
		k = c->sonido(m, 8192);
		if (son)
			fwrite(m, 2, (size_t)k, son);
		if (getenv("SMS_PC"))
			fprintf(stderr, "cuadro %ld: PC=%04X SP=%04X AF=%04X BC=%04X DE=%04X HL=%04X\n", i, Z.pc, Z.sp, Z.af.w, Z.bc.w, Z.de.w, Z.hl.w);
		if (getenv("SMS_LINEAS") && i == cuadros - 1)
			fprintf(stderr, "sms_nativo: %s, %u cuadros por segundo x 1000\n", c->descripcion(), c->hz_mil());
	}
	if ((e = getenv("SMS_VELOCIDAD")) && *e == '1') {
		double s = (double)(clock() - t0) / CLOCKS_PER_SEC;
		fprintf(stderr, "sms_nativo: %ld cuadros en %.2f s: %.0f cuadros por segundo\n", cuadros, s, s > 0 ? cuadros / s : 0);
	}
	if (son)
		fclose(son);
	f = fopen(argv[3], "wb");
	if (!f)
		return 1;
	fprintf(f, "P5\n256 192\n255\n");
	fwrite(c->puntos(), 1, 256 * 192, f);
	fclose(f);
	if ((e = getenv("SMS_PPM"))) {
		const c_u32 *p = c->imagen();
		f = fopen(e, "wb");
		if (f) {
			fprintf(f, "P6\n256 192\n255\n");
			for (i = 0; i < 256 * 192; i++) {
				unsigned char t[3] = { (unsigned char)(p[i] >> 16), (unsigned char)(p[i] >> 8), (unsigned char)p[i] };
				fwrite(t, 1, 3, f);
			}
			fclose(f);
		}
	}
	if (argc > 5 && strcmp(argv[5], "-")) {
		c_u32 largo;
		c_u8 *p = sms_pila_dentro(&largo);
		f = fopen(argv[5], "wb");
		if (!f)
			return 1;
		fwrite(sms_ram_entera(), 1, 0x2000, f);
		fwrite(p, 1, largo, f);
		fclose(f);
	}
	free(rom);
	free(guion);
	return 0;
}
