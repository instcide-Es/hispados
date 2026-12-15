/* letra_sistema.h - la letra de la unidad del SISTEMA, para los programas en C
 * de Hispa-Pentium (Escudo, Correo, el Navegador, la oficina, el Mirador,
 * Comprimidos, el Asistente de compatibilidad...).
 *
 * (AUDITORÍA 0.8.28, barrido de clase de Claude 1) La llamada 42 con 0 da la
 * unidad de TRABAJO, no la del sistema: un programa abierto con doble clic
 * desde una memoria USB nace con la de trabajo en la memoria, y tomaba de
 * allí sus firmas, sus ajustes, sus contraseñas o los programas que lanza.
 * La del sistema solo la dice la 43 (del_sistema = 1 en la ficha de la
 * unidad), como hacen ya TLS (RAICES), hispac/hispa.c y PAQUETES. Es la
 * única forma de saberla: todos usan esta (y Castel, Llamadas.letra_del_sistema).
 *
 * Sin unidad del sistema (no debería pasar), '?': no se abre nada (nunca la
 * de trabajo).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_LETRA_SISTEMA_H
#define HISPA_LETRA_SISTEMA_H

/* la dirección que se le da al núcleo: la del puntero, salvo en los
 * programas cuyos punteros no son la dirección de verdad (WIN32.BIN: LIN,
 * w32.h, que la define antes de incluir esto) */
#ifndef HL_DIRECCION
#define HL_DIRECCION(p) ((unsigned int)(p))
#endif

static inline char hl_letra_sistema(void)
{
	static char letra;
	/* la ficha de la 43: letra, clase, medio, solo lectura, total, libre,
	 * del_sistema (a los 12 octetos) y lo demás (nombre, etiqueta...) */
	struct { unsigned char letra, clase, medio, solo; unsigned int total, libre, del_sistema; unsigned char resto[64]; } u;
	unsigned int i, r;

	if (letra)
		return letra;
	for (i = 0; i < 32; i++) {
		__asm__ volatile("int $0x80" : "=a"(r) : "a"(43u), "b"(i), "c"(HL_DIRECCION(&u)), "d"(0u) : "memory");
		if (r != 1)
			break;
		if (u.del_sistema == 1 && u.letra) {
			letra = (char)(u.letra >= 'a' && u.letra <= 'z' ? u.letra - 32 : u.letra);
			return letra;
		}
	}
	return '?';
}

#endif
