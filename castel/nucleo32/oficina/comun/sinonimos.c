/* sinonimos.c - [Oficina 64] los sinónimos en español (sinonimos.h).
 * El formato, el de MyThes (el de LibreOffice): la primera línea, la
 * codificación; luego, cada palabra con «palabra|N» y sus N significados,
 * uno por línea: «(clase)|sinónimo|sinónimo...».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <stdlib.h>
#include "sinonimos.h"
#include "texto.h"

static char *dic;
static u32 n_dic;
static int mirado;

int sin_hay(void)
{
	static const char *const sitios[] = { "/SINONIM.DAT", "/sistema/oficina/SINONIM.DAT", "/boot/prog/SINONIM.DAT", NULL };
	const char *e = getenv("PLUMA_SINONIMOS");
	int i;

	if (mirado)
		return dic != NULL;
	mirado = 1;
	if (e && e[0])
		dic = (char *)so_lee_archivo(e, &n_dic, 16u * 1024 * 1024, NULL);
	for (i = 0; !dic && sitios[i]; i++)
		dic = (char *)so_lee_archivo(sitios[i], &n_dic, 16u * 1024 * 1024, NULL);
	return dic != NULL;
}

/* la entrada de la palabra (en minúsculas, tal cual): dónde empieza su
 * primera línea de significados, y cuántos; -1 si no está */
static int entrada(const char *w, u32 n, u32 *desde)
{
	u32 i = 0;

	if (!n || n > 100)
		return -1;
	while (i < n_dic) {
		/* (al principio de una línea) */
		if (i + n + 1 < n_dic && !memcmp(dic + i, w, n) && dic[i + n] == '|') {
			u32 j = i + n + 1;
			int k = 0;

			while (j < n_dic && dic[j] >= '0' && dic[j] <= '9')
				k = k * 10 + (dic[j++] - '0');
			while (j < n_dic && dic[j] != '\n')
				j++;
			*desde = j + 1;
			return k;
		}
		{
			const char *s = memchr(dic + i, '\n', n_dic - i);

			if (!s)
				break;
			i = (u32)(s - dic) + 1;
		}
	}
	return -1;
}

static int copia_entrada(u32 desde, int k, char *sal, u32 cabe)
{
	u32 o = 0, j = desde;
	int hechos = 0;

	sal[0] = 0;
	while (k-- > 0 && j < n_dic) {
		u32 fin = j;
		const char *p;

		while (fin < n_dic && dic[fin] != '\n')
			fin++;
		/* (sin la clase: «-|» o «(nombre)|») */
		p = memchr(dic + j, '|', fin - j);
		if (p && (u32)(p - dic) + 1 < fin) {
			u32 a = (u32)(p - dic) + 1, l = fin - a;

			if (o + l + 2 >= cabe)
				break;
			if (hechos)
				sal[o++] = '\n';
			memcpy(sal + o, dic + a, l);
			o += l;
			sal[o] = 0;
			hechos++;
		}
		j = fin + 1;
	}
	return hechos;
}

int sin_busca(const char *palabra, u32 n, char *sal, u32 cabe)
{
	char w[128];
	u32 i, k = 0, desde;
	int m;

	if (!cabe || !sin_hay())
		return 0;
	sal[0] = 0;
	/* en minúsculas */
	for (i = 0; i < n && k + 5 < sizeof w;) {
		u32 c;

		i += (u32)utf8_lee((const u8 *)palabra + i, n - i, &c);
		k += (u32)utf8_pon(minuscula(c), w + k);
	}
	w[k] = 0;
	m = entrada(w, k, &desde);
	/* (el plural: «casas» -> «casa», «canciones» -> «cancion»... ) */
	if (m < 0 && k > 3 && w[k - 1] == 's')
		m = entrada(w, k - 1, &desde);
	if (m < 0 && k > 4 && w[k - 1] == 's' && w[k - 2] == 'e')
		m = entrada(w, k - 2, &desde);
	if (m <= 0)
		return 0;
	return copia_entrada(desde, m, sal, cabe);
}
