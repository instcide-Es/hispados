/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/zonas.h - los relojes del mundo del Reloj
 * de Hispa-64: las ciudades, su hora de invierno y su regla del horario de
 * verano (la de la Unión Europea, la de EE. UU., la de Chile, Australia,
 * Nueva Zelanda, Israel, Egipto, o ninguna). Sin la base de datos de las
 * zonas (Hispa-64 no la lleva): las reglas de hoy, escritas aquí; si un
 * país cambia la suya, se cambia esta tabla.
 */
#ifndef ZONAS_H
#define ZONAS_H
#include <stdint.h>

enum { V_NADA, V_UE, V_EEUU, V_CHILE, V_AUSTRALIA, V_NZ, V_ISRAEL, V_EGIPTO };

typedef struct {
	const char *ciudad;	/* «Nueva York» */
	const char *pais;	/* «Estados Unidos» */
	int minutos;		/* la hora de invierno, desde UTC */
	int verano;		/* V_* */
} zona;

extern const zona zonas[];
extern const int n_zonas;

/* la zona de esa ciudad (-1 si no está) */
int zona_de(const char *ciudad);
/* lo que va de UTC a la hora de la ciudad en el instante t (segundos) */
int zona_desfase(int z, int64_t t);
/* ¿es horario de verano allí? */
int zona_en_verano(int z, int64_t t);

#endif
