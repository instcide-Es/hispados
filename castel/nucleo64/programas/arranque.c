/* arranque.c - Hispa-64, el arranque seguro (docs/64/HISPA-64.md, sección
 * 86; arranque64.cas): ARRANQUE dice qué drivers están desactivados porque
 * el equipo no llegó a arrancar dos veces seguidas mientras se lanzaban, y
 * dónde se guarda la cuenta (ARRANQUE.EST). «ARRANQUE REACTIVAR NOMBRE»
 * (WDDMD, NVIDIAD, WIFID, BTD, CAMARAD, GRABAD) lo vuelve a activar para el
 * próximo arranque: solo el administrador (uid 0: «ADMIN ARRANQUE
 * REACTIVAR WIFID»). La llamada 681 (operaciones 0 y 1).
 * Idea de LiberNT 660491d4 (sin código).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sis.h"

static int es(const char *a, const char *b)
{
	while (*a && (*a | 32) == (*b | 32)) { a++; b++; }
	return !*a && !*b;
}

int principal(i64 *sp)
{
	static char t[4096];
	static char n[16];
	char **argv = (char **)(sp + 1);
	i64 r;
	int i;

	if (sp[0] > 1 && es(argv[1], "reactivar")) {
		if (sp[0] < 3) { pon("uso: ARRANQUE REACTIVAR NOMBRE (lo dice ARRANQUE)\n"); return 2; }
		for (i = 0; argv[2][i] && i < 15; i++)
			n[i] = (argv[2][i] >= 'a' && argv[2][i] <= 'z') ? argv[2][i] - 32 : argv[2][i];
		n[i] = 0;
		r = sis6(681, 1, (i64)n, 0, 0, 0, 0);
		if (r == 0) { pon(n); pon(": activado otra vez; se lanzará en el próximo arranque.\n"); return 0; }
		if (r == 1) { pon(n); pon(": activado otra vez, pero solo hasta apagar (no se ha podido guardar).\n"); return 0; }
		if (r == -EPERM) { pon("Para volver a activar un driver hace falta ser administrador: ADMIN ARRANQUE REACTIVAR "); pon(n); pon("\n"); return 1; }
		if (r == -EINVAL) { pon(n); pon(" no está desactivado por un fallo de arranque.\n"); return 1; }
		pon("ARRANQUE: no se ha podido ("); pon_n(r); pon(")\n");
		return 1;
	}
	/* (las pruebas, H-2) «ARRANQUE AVISO»: el aviso del arranque es solo para
	 * el escritorio (VENTANAS): a este programa el núcleo no se lo da (ni se
	 * lo come) */
	if (sp[0] > 1 && es(argv[1], "aviso")) {
		r = sis6(681, 2, (i64)t, sizeof t, 0, 0, 0);
		if (r == 1) { t[sizeof t - 1] = 0; pon("ARRANQUE: el núcleo me ha dado el aviso del escritorio: "); pon(t); pon("\n"); return 1; }
		pon("El aviso del arranque es solo para el escritorio (VENTANAS).\n");
		return 0;
	}
	if (sp[0] > 1) { pon("uso: ARRANQUE [REACTIVAR NOMBRE]\n"); return 2; }
	r = sis6(681, 0, (i64)t, sizeof t, 0, 0, 0);
	if (r < 0) { pon("ARRANQUE: este núcleo no tiene el arranque seguro\n"); return 1; }
	t[sizeof t - 1] = 0;
	pon(t);
	return 0;
}
