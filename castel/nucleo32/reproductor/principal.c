/* principal.c - el Reproductor: por dónde empieza. En el escritorio (dos
 * clics en una canción desde Mi equipo, el menú Inicio), la ventana
 * (vista.c); en la Consola (la orden REPRODUCE), lo sencillo de aquí:
 *
 *   REPRODUCE [archivo|carpeta|lista.m3u|D:] ... [/ALEATORIO] [/REPITE]
 *             [/VOLUMEN n] [/EQ nombre] [/VELOCIDAD 1,5] [/FUNDIDO s]
 *             [/VENTANA] [/MIDE]
 *   REPRODUCE /COPIAR [D:] [/FORMATO MP3|FLAC|OGG|WAV] [/CALIDAD 192|V2|5]
 *             [/MOTOR LAME|SHINE] [/PISTAS 1,3-5] [/DESTINO carpeta]
 *             [/SEGURA] [/SINRED] [/CDDB servidor[:puerto]]
 *
 *   (COPIAR-CD) copia el CD de música a MP3 (u otro formato) en
 *   Música\Artista\Disco (copiar.c); Q o Esc lo cancela.
 *
 *   Espacio pausa; N o flecha abajo, la siguiente; P o flecha arriba, la
 *   anterior; las flechas izquierda y derecha, 10 segundos atrás o adelante;
 *   + y -, el volumen; Q o Esc, se acaba.
 *
 * /MIDE decodifica sin sonar (lo más deprisa que puede) y dice lo que cuesta
 * cada segundo de sonido: para saber cómo irá en un equipo lento.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "motor.h"
#include "util.h"
#include "vista.h"
#include "copiar.h"

static char args[1100];

/* el siguiente trozo de los argumentos (entre comillas si lleva espacios) */
static const char *trozo(const char *p, char *d, int cabe)
{
	int k = 0;

	while (*p == ' ')
		p++;
	if (*p == '"') {
		p++;
		while (*p && *p != '"' && k < cabe - 1)
			d[k++] = *p++;
		if (*p == '"')
			p++;
	} else
		while (*p && *p != ' ' && k < cabe - 1)
			d[k++] = *p++;
	d[k] = 0;
	return p;
}

/* la ruta siguiente de los argumentos: entre comillas; o, sin ellas, los
 * trozos que hagan falta para que exista (los nombres largos con espacios:
 * «\MUSICA\Mi canción.mp3» llega sin comillas desde Mi equipo) */
const char *siguiente_ruta(const char *p, char *a, int cabe)
{
	const char *q;
	char t[MAX_RUTA], j[MAX_RUTA];

	p = trozo(p, a, cabe);
	if (!a[0] || es_opcion(a) || so_existe(a, NULL))
		return p;
	copia(j, sizeof j, a);
	for (q = p; *q;) {
		q = trozo(q, t, sizeof t);
		if (!t[0] || es_opcion(t) || (int)(strlen(j) + strlen(t) + 2) > (int)sizeof j)
			break;
		anade(j, sizeof j, " ");
		anade(j, sizeof j, t);
		if (so_existe(j, NULL)) {
			copia(a, cabe, j);
			return q;
		}
	}
	return p;	/* (no existe ni juntando: el primer trozo, tal cual) */
}

int es_opcion(const char *a)
{
	return a[0] == '/' && (so_separador() != '/' || !strchr(a + 1, '/'));
}

/* (CD-MÚSICA) «E:\PISTA05.CDA» (una pista de un CD de música, como la
 * enseña Mi equipo): el número de la pista (y la letra); 0 si no es eso */
int pista_cda(const char *a, char *letra)
{
	size_t n = strlen(a);
	const char *p;
	int num = 0;

	if (n < 8 || !((a[0] >= 'A' && a[0] <= 'Z') || (a[0] >= 'a' && a[0] <= 'z')) || a[1] != ':' || (a[2] != '\\' && a[2] != '/'))
		return 0;
	if (!igual_sin_caja(a + n - 4, ".CDA"))
		return 0;
	for (p = a + 3; p < a + n - 4; p++)
		if (*p >= '0' && *p <= '9')
			num = num * 10 + (*p - '0');
	if (num < 1 || num > 99)
		return 0;
	*letra = (char)mayus(a[0]);
	return num;
}

/* añade lo que diga el argumento (un archivo, una carpeta, una lista, un CD) */
int anade_argumento(lista *l, const char *a)
{
	int carpeta = 0;
	char letra;

	if (pista_cda(a, &letra)) {
		/* (CD-MÚSICA) una pista: el CD entero (vista.c empieza por ella) */
		so_toc t;

		if (!so_cd_toc(letra, &t) && t.pistas)
			return lista_anade_cd(l, letra, &t);
	}

	if (((a[0] >= 'A' && a[0] <= 'Z') || (a[0] >= 'a' && a[0] <= 'z')) && a[1] == ':' && !a[2]) {
		/* una unidad: si es un CD de música, sus pistas */
		so_toc t;

		if (!so_cd_toc((char)mayus(a[0]), &t) && t.pistas)
			return lista_anade_cd(l, (char)mayus(a[0]), &t);
	}
	if (!so_existe(a, &carpeta)) {
		char t[400];

		fmt(t, sizeof t, "REPRODUCE: no está «%s».\n", a);
		so_dice(t);
		return -1;
	}
	return lista_anade_archivo(l, a);
}

static int mide(lista *l)
{
	int i;
	char t[300];

	for (i = 0; i < l->n; i++) {
		dec d;
		static float b[4096 * 2];
		u32 t0, ms, c0;
		u64 n = 0, ciclos = 0;
		int k, j;

		if (dec_abre(&d, &l->c[i].o))
			continue;
		for (j = 0; j < 1000 && !dec_paso(&d); j++)
			;
		if (!d.listo) {
			dec_cierra(&d);
			continue;
		}
		t0 = so_ms();
		for (;;) {
			c0 = so_ciclos();
			k = dec_lee(&d, b, 4096);
			ciclos += (u32)(so_ciclos() - c0);
			if (k <= 0)
				break;
			n += (u64)k;
		}
		ms = so_ms() - t0;
		fmt(t, sizeof t, "MIDE: %s: %s, %u Hz: %u s de sonido en %u ms (%u,%u %% del procesador); %u M ciclos\n", l->c[i].titulo,
		    d.nombre_formato, d.hz, (u32)(n / (d.hz ? d.hz : 1)), ms,
		    n ? (u32)((u64)ms * d.hz / n / 10) : 0, n ? (u32)((u64)ms * d.hz * 10 / n / 10 % 10) : 0, (u32)(ciclos / 1000000));
		so_dice(t);
		reg("%s", t);
		dec_cierra(&d);
	}
	return 0;
}

/* (para las pruebas) la tabla de las pistas del lector y la suma (CRC-32) de
 * lo que trae cada sector en crudo (READ CD, la llamada 134 con ECX = 2): en
 * un CD de datos, los 2048 octetos de dentro (desde el 16) tienen que ser
 * los de la imagen */
static u32 crc32(const u8 *d, u32 n)
{
	u32 c = 0xFFFFFFFFu, i;
	int k;

	for (i = 0; i < n; i++) {
		c ^= d[i];
		for (k = 0; k < 8; k++)
			c = c & 1 ? (c >> 1) ^ 0xEDB88320u : c >> 1;
	}
	return ~c;
}

int so_cd_lee_crudo(char letra, u32 lba, u32 n, void *d);

static int prueba_cd(char letra, u32 lba, u32 n)
{
	so_toc t;
	char s[200];
	static u8 b[2352 * 32];
	u32 i;

	if (so_cd_toc(letra, &t)) {
		so_dice("PRUEBACD: no se puede leer la tabla de las pistas.\n");
		return 1;
	}
	for (i = 0; i <= (u32)t.pistas; i++) {
		fmt(s, sizeof s, "PRUEBACD: pista %u: lba %u, control %u\n", t.pista[i].numero, t.pista[i].lba, t.pista[i].control);
		so_dice(s);
	}
	if (n > 32)
		n = 32;
	if (so_cd_lee_crudo(letra, lba, n, b)) {
		so_dice("PRUEBACD: READ CD falla.\n");
		return 1;
	}
	for (i = 0; i < n; i++) {
		fmt(s, sizeof s, "PRUEBACD: sector %u: crc %08x (de dentro) sincronía %02x%02x%02x\n", lba + i, crc32(b + i * 2352 + 16, 2048),
		    b[i * 2352], b[i * 2352 + 1], b[i * 2352 + 11]);
		so_dice(s);
	}
	return 0;
}

/* (CD-MÚSICA) /CD: espera (hasta un minuto) a que haya un CD de música en
 * algún lector, apunta lo que ve en \CDMUSICA.LOG de la unidad del programa
 * (los lectores, la tabla de las pistas y si la extracción digital va) y lo
 * pone a sonar. Para probar el lector de un equipo (la memoria de prueba del
 * ASUS): da la letra, o 0 si no hay ningún CD de música. */
static so_archivo *cd_log;

static void cd_apunta(const char *t)
{
	so_dice(t);
	if (cd_log) {
		char c[600];
		int i, k = 0;

		/* (en el archivo, con CR LF y en la página del sistema) */
		so_de_utf8(t, c, sizeof c);
		for (i = 0; c[i]; i++)
			if (c[i] == '\n') {
				if (k < i)
					so_escribe(cd_log, c + k, (u32)(i - k));
				so_escribe(cd_log, "\r\n", 2);
				k = i + 1;
			}
		if (c[k])
			so_escribe(cd_log, c + k, (u32)strlen(c + k));
	}
}

static char espera_cd(void)
{
	char letras[8], t[300], ruta[MAX_RUTA];
	static so_toc toc;
	static u8 b[2352 * 13];
	int n, i, k, vez;

	so_carpeta_propia(ruta, sizeof ruta);
	if (ruta[0] && ruta[1] == ':') {
		ruta[3] = 0;
		anade(ruta, sizeof ruta, "CDMUSICA.LOG");
		cd_log = so_crea(ruta);
	}
	cd_apunta("REPRODUCE /CD: el Reproductor de Hispa-Pentium buscando un CD de música\n");
	for (vez = 0; vez < 60; vez++) {
		n = so_lectores_cd(letras, (int)sizeof letras);
		if (vez == 0) {
			fmt(t, sizeof t, "Lectores de CD o DVD: %d", n);
			for (i = 0; i < n; i++) {
				char x[8];

				fmt(x, sizeof x, " %c:", letras[i]);
				anade(t, sizeof t, x);
			}
			anade(t, sizeof t, "\n");
			cd_apunta(t);
		}
		for (i = 0; i < n; i++) {
			u32 t0, ms;
			int bien;

			if (so_cd_toc(letras[i], &toc) || !toc.pistas || (toc.pista[0].control & 4))
				continue;
			fmt(t, sizeof t, "CD de música en %c: %d pistas\n", letras[i], toc.pistas);
			cd_apunta(t);
			for (k = 0; k < toc.pistas; k++) {
				u32 sec = toc.pista[k + 1].lba - toc.pista[k].lba;

				fmt(t, sizeof t, "  pista %2u: desde el sector %6u, %2u:%02u (%s)\n", toc.pista[k].numero, toc.pista[k].lba,
				    sec / 75 / 60, sec / 75 % 60, toc.pista[k].control & 4 ? "de datos" : "de sonido");
				cd_apunta(t);
			}
			fmt(t, sizeof t, "  final del disco: sector %u\n", toc.pista[toc.pistas].lba);
			cd_apunta(t);
			/* la extracción digital: 13 sectores del principio de la pista 1 */
			t0 = so_ms();
			bien = !so_cd_lee(letras[i], toc.pista[0].lba, 13, b);
			ms = so_ms() - t0;
			if (bien) {
				u32 j, distintos = 0;

				for (j = 1; j < sizeof b; j++)
					distintos += b[j] != b[0];
				fmt(t, sizeof t, "Extracción digital (READ CD, 2352 octetos por sector): BIEN, 13 sectores en %u ms%s\n", ms,
				    distintos ? "" : " (pero todo ceros: ¿un silencio al principio?)");
			} else
				fmt(t, sizeof t, "Extracción digital (READ CD): FALLA (el lector no la da: así no puede sonar)\n");
			cd_apunta(t);
			/* (el servicio de sonido puede no estar en marcha hasta que
			 * alguien abre un canal: se abre uno y se cierra; hasta 10 s) */
			for (k = 0; k < 20 && !so_hz_tarjeta(); k++) {
				if (so_sonido_abre(44100)) {
					u32 j;

					for (j = 0; j < 10 && !so_hz_tarjeta(); j++)
						so_duerme(200);
					so_sonido_cierra();
					break;
				}
				so_duerme(500);
			}
			if (so_hz_tarjeta())
				fmt(t, sizeof t, "Tarjeta de sonido (SONIDO.BIN): a %u Hz. Ahora suena la pista 1: diga a Carlos si se oye.\n", so_hz_tarjeta());
			else
				fmt(t, sizeof t, "Tarjeta de sonido: NINGUNA (SONIDO.BIN no la ha encontrado): no puede sonar\n");
			cd_apunta(t);
			if (cd_log)
				so_cierra(cd_log);
			cd_log = NULL;
			return letras[i];
		}
		if (vez == 0)
			cd_apunta("Todavía no hay ningún CD de música (espero hasta un minuto: ponga el CD)...\n");
		so_duerme(1000);
	}
	cd_apunta("No se ha encontrado ningún CD de música en un minuto.\n");
	if (cd_log)
		so_cierra(cd_log);
	cd_log = NULL;
	return 0;
}

/* ---- (COPIAR-CD) REPRODUCE /COPIAR ---- */
typedef struct {
	char letra;
	int formato, motor, segura, sin_red, esfuerzo;
	char calidad[16], pistas[200], destino[MAX_RUTA], cddb[80];
} pide_copia;

/* «1,3-5» -> las marcadas (por el número de la pista) */
static void marca_pistas(copia_cd *c, const char *p)
{
	int i;

	for (i = 0; i < c->n; i++)
		c->marcada[i] = 0;
	while (*p) {
		int a = a_entero(p), b = a;

		while (*p >= '0' && *p <= '9')
			p++;
		if (*p == '-') {
			p++;
			b = a_entero(p);
			while (*p >= '0' && *p <= '9')
				p++;
		}
		for (i = 0; i < c->n; i++)
			if (c->numero[i] >= a && c->numero[i] <= b)
				c->marcada[i] = 1;
		while (*p && (*p < '0' || *p > '9'))
			p++;
	}
}

static const char *resultado_de(int r)
{
	switch (r) {
	case PI_BIEN: return "bien";
	case PI_MAL: return "CON FALLOS";
	case PI_SALTADA: return "no copiada";
	}
	return "-";
}

static int copiar_consola(pide_copia *pc)
{
	static copia_cd c;
	char t[400], nom[128], aviso[160];
	int i, de, vez;
	u32 antes_ms = 0;
	char letra = pc->letra;

	if (!letra) {
		char l[8];

		for (vez = 0; vez < 30 && !letra; vez++) {
			int n = so_lectores_cd(l, (int)sizeof l), k;
			so_toc toc;

			for (k = 0; k < n && !letra; k++)
				if (!so_cd_toc(l[k], &toc) && toc.pistas)
					letra = l[k];
			if (!letra) {
				if (vez == 0)
					so_dice("REPRODUCE /COPIAR: esperando un CD de música...\n");
				so_duerme(1000);
			}
		}
		if (!letra) {
			so_dice("REPRODUCE /COPIAR: no hay ningún CD de música en los lectores.\n");
			return 1;
		}
	}
	if (copia_prepara(&c, letra)) {
		fmt(t, sizeof t, "REPRODUCE /COPIAR: %c: %s.\n", letra, c.error);
		so_dice(t);
		return 1;
	}
	cod_calidad_omision(&c.q, pc->formato);
	if (pc->formato == CF_MP3)
		c.q.kbps = 0;
	if (pc->motor == MP3_SHINE) {
		c.q.motor_mp3 = MP3_SHINE;
		c.q.kbps = 192;
	}
	if (pc->calidad[0]) {
		const char *q = pc->calidad;

		if (pc->formato == CF_MP3) {
			if (mayus(q[0]) == 'V')
				c.q.kbps = 0, c.q.vbr = q[1] ? a_entero(q + 1) : 2;
			else
				c.q.kbps = a_entero(q);
		} else if (pc->formato == CF_FLAC)
			c.q.nivel_flac = a_entero(q);
		else if (pc->formato == CF_OGG)
			c.q.calidad_ogg = a_entero(q);
	}
	if (pc->esfuerzo >= 0)
		c.q.lame_q = pc->esfuerzo;
	c.segura = pc->segura;
	if (pc->destino[0])
		copia(c.raiz, sizeof c.raiz, pc->destino);
	if (pc->cddb[0]) {
		char *dp = strchr(pc->cddb, ':');

		if (dp) {
			*dp = 0;
			c.puerto = (u32)a_entero(dp + 1);
		}
		copia(c.servidor, sizeof c.servidor, pc->cddb);
	}
	if (pc->pistas[0])
		marca_pistas(&c, pc->pistas);
	if (!pc->sin_red)
		so_dice("REPRODUCE /COPIAR: buscando los nombres del disco...\n");
	de = copia_nombres(&c, !pc->sin_red, aviso, sizeof aviso);
	fmt(t, sizeof t, "CD de música en %c: %d pistas, %08x. Nombres: %s%s%s\n", letra, c.n, c.discid,
	    de == NOM_CDTEXT ? "del CD-Text" : de == NOM_GNUDB ? "de gnudb.org" : "no hay (Pista 01...)", aviso[0] ? "; " : "", aviso);
	so_dice(t);
	reg("%s", t);
	if (c.info.anyo[0])
		fmt(t, sizeof t, "Disco: %s / %s (%s)\n", copia_artista(&c), copia_album(&c), c.info.anyo);
	else
		fmt(t, sizeof t, "Disco: %s / %s\n", copia_artista(&c), copia_album(&c));
	so_dice(t);
	for (i = 0; i < c.n; i++) {
		char tiempo[16];

		copia_titulo(&c, i, nom, sizeof nom);
		a_tiempo(c.sectores[i] / 75, tiempo, sizeof tiempo);
		fmt(t, sizeof t, "  [%c] %02d  %s  %s\n", c.marcada[i] ? 'X' : ' ', c.numero[i], tiempo, nom);
		so_dice(t);
	}
	cod_nombre(&c.q, nom, sizeof nom);
	fmt(t, sizeof t, "Formato: %s%s\n", nom, c.segura ? "; lectura segura (cada tramo, dos veces)" : "");
	so_dice(t);
	reg("%s", t);
	if (copia_empieza(&c)) {
		fmt(t, sizeof t, "REPRODUCE /COPIAR: %s.\n", c.error);
		so_dice(t);
		return 1;
	}
	{
		char u[MAX_RUTA];

		so_a_utf8(c.carpeta, u, sizeof u);
		fmt(t, sizeof t, "En: %s\n", u);
		so_dice(t);
	}
	while (copia_paso(&c, 250)) {
		int k = so_tecla();

		if (k == 'q' || k == 'Q' || k == 27 || k == 3) {
			copia_cancela(&c);
			break;
		}
		if (so_ms() - antes_ms >= 500) {
			char q[16] = "--:--";
			u32 s = copia_queda_s(&c);

			if (s)
				a_tiempo(s, q, sizeof q);
			{
				int marcadas = 0, j;

				for (j = 0; j < c.n; j++)
					marcadas += c.marcada[j];
				fmt(t, sizeof t, "\rPista %02d (%d de %d): %3u %%   Total: %3u %%   Queda: %s   ", c.numero[c.actual], c.hechas + 1, marcadas,
				    copia_va_pista(&c) / 10, copia_va_total(&c) / 10, q);
			}
			so_dice(t);
			antes_ms = so_ms();
		}
	}
	so_dice("\n");
	for (i = 0; i < c.n; i++) {
		char u[MAX_RUTA];

		if (c.resultado[i] == PI_SALTADA && !c.marcada[i])
			continue;
		copia_ruta_de(&c, i, u, sizeof u);
		if (c.malos_pista[i])
			fmt(t, sizeof t, "  %02d: %s (%u sectores sin arreglo): %s\n", c.numero[i], resultado_de(c.resultado[i]), c.malos_pista[i], base_de(u));
		else
			fmt(t, sizeof t, "  %02d: %s: %s\n", c.numero[i], resultado_de(c.resultado[i]), base_de(u));
		so_dice(t);
		reg("%s", t);
	}
	{
		u32 ms = so_ms() - c.t0, seg = c.hechos_sect / 75;

		fmt(t, sizeof t, "COPIAR: %s. %u s de sonido en %u,%u s (%u,%u veces lo que dura); leer %u ms, codificar %u ms, escribir %u ms; sectores releídos %u, dudosos %u, sin arreglo %u\n",
		    c.estado == CO_ACABADO ? "hecho" : c.estado == CO_CANCELADO ? "cancelado" : c.error, seg, ms / 1000, ms / 100 % 10,
		    ms ? (u32)((u64)seg * 1000 / ms) : 0, ms ? (u32)((u64)seg * 10000 / ms % 10) : 0, c.ms_leer, c.ms_codificar, c.ms_escribir,
		    c.reintentos, c.dudosos, c.malos);
		so_dice(t);
		reg("%s", t);
		if (c.ms_codificar) {
			fmt(t, sizeof t, "COPIAR: el codificador solo: %u,%u veces lo que dura\n", (u32)((u64)seg * 1000 / c.ms_codificar),
			    (u32)((u64)seg * 10000 / c.ms_codificar % 10));
			so_dice(t);
			reg("%s", t);
		}
	}
	i = c.estado == CO_ACABADO ? 0 : 1;
	copia_suelta(&c);
	return i;
}

static void linea_estado(motor *m, char *t, int cabe)
{
	char a[16], b[16], nom[200];
	u32 p = motor_pos_ms(m) / 1000, tot = motor_total_ms(m) / 1000;

	a_tiempo(p, a, sizeof a);
	a_tiempo(tot, b, sizeof b);
	if (m->oida >= 0 && m->oida < m->l->n)
		lista_nombre(&m->l->c[m->oida], nom, sizeof nom);
	else
		copia(nom, sizeof nom, "");
	if (strlen(nom) > 46) {
		nom[44] = 0;
		anade(nom, sizeof nom, "…");
	}
	fmt(t, cabe, "\r%s %s / %s  %s  %d %%   ", m->estado == M_PAUSA ? "[pausa] " : "", a, tot ? b : "--:--", nom, m->volumen);
}

static int consola(lista *l, int volumen, const char *eq, float velocidad, int fundido)
{
	motor m;
	char t[300], antes[300] = "";
	int oida = -2, i;
	u32 t0, p0;
	u64 ocupado = 0, total = 0;

	if (motor_prepara(&m, l)) {
		so_dice("REPRODUCE: no hay memoria.\n");
		return 1;
	}
	if (m.sin_tarjeta)
		so_dice("REPRODUCE: no hay tarjeta de sonido (o no se ha podido poner en marcha).\n");
	motor_volumen(&m, volumen);
	if (velocidad != 1.0f)
		motor_velocidad(&m, velocidad);
	m.fundido = fundido;
	if (eq && eq[0]) {
		for (i = 0; i < n_preajustes; i++)
			if (compara_llano(preajustes[i].nombre, eq) == 0) {
				int b;

				m.eq.activo = 1;
				m.eq.preamp = preajustes[i].v[0] * 10;
				for (b = 0; b < BANDAS; b++)
					m.eq.banda[b] = preajustes[i].v[b + 1] * 10;
				eq_cambia(&m.eq);
			}
		if (!m.eq.activo)
			so_dice("REPRODUCE: no hay tal ecualización (Rock, Pop, Clásica, Jazz, Voz, Graves...).\n");
	}
	motor_toca(&m, l->aleatorio ? (int)(azar() % (u32)l->n) : 0);
	t0 = so_ms();
	p0 = so_ms_propios();
	while (m.estado != M_PARADO) {
		int k = so_tecla();
		u32 c_vuelta = so_ciclos();

		if (k == ' ')
			motor_pausa(&m);
		else if (k == 'n' || k == 'N' || k == T_ABAJO)
			motor_siguiente(&m);
		else if (k == 'p' || k == 'P' || k == T_ARRIBA)
			motor_anterior(&m);
		else if (k == T_DERECHA)
			motor_busca_ms(&m, motor_pos_ms(&m) + 10000);
		else if (k == T_IZQUIERDA)
			motor_busca_ms(&m, motor_pos_ms(&m) > 10000 ? motor_pos_ms(&m) - 10000 : 0);
		else if (k == '+')
			motor_volumen(&m, m.volumen + 5);
		else if (k == '-')
			motor_volumen(&m, m.volumen - 5);
		else if (k == 'q' || k == 'Q' || k == 27 || k == 3)
			break;
		motor_ciclo(&m, 40);
		if (m.oida != oida && m.oida >= 0) {
			oida = m.oida;
			if (antes[0])
				so_dice("\n");
			reg("suena: %s", l->c[oida].titulo);
		}
		linea_estado(&m, t, sizeof t);
		if (strcmp(t, antes)) {
			so_dice(t);
			copia(antes, sizeof antes, t);
		}
		if (m.error[0]) {
			fmt(t, sizeof t, "\nREPRODUCE: %s\n", m.error);
			so_dice(t);
			reg("%s", m.error);
			m.error[0] = 0;
		}
		ocupado += (u64)(u32)(so_ciclos() - c_vuelta);
		so_duerme(motor_cola_ms(&m) > 150 ? 30 : 10);
		total += (u64)(u32)(so_ciclos() - c_vuelta);
	}
	so_dice("\n");
	if (total)
		reg("ha gastado el %u,%u %% del procesador sonando (%u ms)", (u32)(ocupado * 100 / total), (u32)(ocupado * 1000 / total % 10), so_ms() - t0);
	(void)p0;
	/* lo que quede en la cola, que suene (como mucho dos segundos; no si se
	 * ha pedido salir) */
	for (i = 0; i < 200 && motor_cola_ms(&m) > 0 && m.estado == M_PARADO; i++)
		so_duerme(10);
	motor_cierra(&m);
	return 0;
}

int principal(void)
{
	static lista l;
	char a[MAX_RUTA], eq[32] = "";
	const char *p;
	int volumen = 80, ventana = 0, medir = 0, fundido = 0, con_cd = 0, copiar = 0;
	static pide_copia pc = { .esfuerzo = -1 };
	float velocidad = 1;

	so_argumentos(args, sizeof args);
	siembra(so_ciclos() ^ so_ms());
	lista_nueva(&l);
	/* en el escritorio y sin terminal: la ventana */
	if (!so_en_consola())
		ventana = 1;
	for (p = args;;) {
		const char *antes = p;

		p = trozo(p, a, sizeof a);
		if (!a[0])
			break;
		if (!es_opcion(a))
			p = siguiente_ruta(antes, a, sizeof a);
		if (es_opcion(a)) {
			if (igual_sin_caja(a, "/ALEATORIO"))
				l.aleatorio = 1;
			else if (igual_sin_caja(a, "/REPITE"))
				l.repetir = REPITE_TODO;
			else if (igual_sin_caja(a, "/VENTANA"))
				ventana = 1;
			else if (igual_sin_caja(a, "/CONSOLA"))
				ventana = 0;
			else if (igual_sin_caja(a, "/MIDE"))
				medir = 1;
			else if (igual_sin_caja(a, "/CD"))
				con_cd = 1;	/* (CD-MÚSICA) esperar un CD de música y tocarlo */
			else if (igual_sin_caja(a, "/COPIAR"))
				copiar = 1;	/* (COPIAR-CD) */
			else if (igual_sin_caja(a, "/SEGURA"))
				pc.segura = 1;
			else if (igual_sin_caja(a, "/SINRED"))
				pc.sin_red = 1;
			else if (igual_sin_caja(a, "/FORMATO")) {
				p = trozo(p, a, sizeof a);
				pc.formato = igual_sin_caja(a, "FLAC") ? CF_FLAC : igual_sin_caja(a, "OGG") ? CF_OGG : igual_sin_caja(a, "WAV") ? CF_WAV : CF_MP3;
			} else if (igual_sin_caja(a, "/MOTOR")) {
				p = trozo(p, a, sizeof a);
				pc.motor = igual_sin_caja(a, "SHINE") ? MP3_SHINE : MP3_LAME;
			} else if (igual_sin_caja(a, "/CALIDAD"))
				p = trozo(p, pc.calidad, sizeof pc.calidad);
			else if (igual_sin_caja(a, "/PISTAS"))
				p = trozo(p, pc.pistas, sizeof pc.pistas);
			else if (igual_sin_caja(a, "/DESTINO"))
				p = siguiente_ruta(p, pc.destino, sizeof pc.destino);
			else if (igual_sin_caja(a, "/ESFUERZO")) {
				p = trozo(p, a, sizeof a);
				pc.esfuerzo = a_entero(a);
			} else if (igual_sin_caja(a, "/CDDB"))
				p = trozo(p, pc.cddb, sizeof pc.cddb);
			else if (igual_sin_caja(a, "/VOLUMEN")) {
				p = trozo(p, a, sizeof a);
				volumen = a_entero(a);
			} else if (igual_sin_caja(a, "/EQ")) {
				p = trozo(p, a, sizeof a);
				so_a_utf8(a, eq, sizeof eq);
			} else if (igual_sin_caja(a, "/VELOCIDAD")) {
				p = trozo(p, a, sizeof a);
				velocidad = (float)decimas_de(a) / 10.0f;
			} else if (igual_sin_caja(a, "/OCUPA")) {
				/* (para las pruebas) gastar todo el procesador tantos segundos */
				char b2[16];
				u32 hasta, vueltas = 0;
				volatile u32 x = 1;

				p = trozo(p, b2, sizeof b2);
				reg("OCUPA: gasto el procesador %d s", a_entero(b2));
				hasta = so_ms() + (u32)a_entero(b2) * 1000;
				while ((int)(hasta - so_ms()) > 0) {
					u32 k;

					for (k = 0; k < 100000; k++)
						x = x * 1103515245u + 12345u;
					vueltas++;
				}
				fmt(a, sizeof a, "OCUPA: %u vueltas\n", vueltas);
				so_dice(a);
				return 0;
			} else if (igual_sin_caja(a, "/PRUEBACD")) {
				char l[8], b2[16], c2[16];

				p = trozo(p, l, sizeof l);
				p = trozo(p, b2, sizeof b2);
				p = trozo(p, c2, sizeof c2);
				return prueba_cd((char)mayus(l[0]), (u32)a_entero(b2), (u32)a_entero(c2));
			} else if (igual_sin_caja(a, "/FUNDIDO")) {
				p = trozo(p, a, sizeof a);
				fundido = a_entero(a);
			} else if (igual_sin_caja(a, "/?") || igual_sin_caja(a, "/AYUDA")) {
				so_dice("REPRODUCE [archivo|carpeta|lista|D:] ... [/ALEATORIO] [/REPITE] [/VOLUMEN n] [/EQ Rock]\n"
					"          [/VELOCIDAD 1,5] [/FUNDIDO s] [/VENTANA] [/MIDE] [/CD]\n"
					"Suenan MP3, MP2, OGG, FLAC, WAV, MOD, XM, S3M, IT y los CD de música (y sus imágenes .CUE).\n"
					"/CD: espera un CD de música, apunta lo que ve en \\CDMUSICA.LOG y lo toca.\n"
					"REPRODUCE /COPIAR [D:] [/FORMATO MP3|FLAC|OGG|WAV] [/CALIDAD 192|V2|5] [/MOTOR LAME|SHINE]\n"
					"          [/PISTAS 1,3-5] [/DESTINO carpeta] [/SEGURA] [/SINRED] [/CDDB servidor:puerto]\n"
					"/COPIAR: copia el CD de música a MP3 (u otro formato) en Música\\Artista\\Disco. Q: cancelar.\n"
					"Espacio: pausa. N y P: siguiente y anterior. Flechas: 10 s. + y -: volumen. Q: salir.\n");
				return 0;
			}
			continue;
		}
		if (copiar) {
			/* (COPIAR-CD) la letra del lector */
			if (((a[0] >= 'A' && a[0] <= 'Z') || (a[0] >= 'a' && a[0] <= 'z')) && a[1] == ':')
				pc.letra = (char)mayus(a[0]);
			continue;
		}
		if (!ventana || medir)
			anade_argumento(&l, a);
		else {
			/* (para la ventana: se le pasan tal cual) */
		}
	}
	if (copiar)
		return copiar_consola(&pc);
	if (con_cd) {
		/* (CD-MÚSICA) la letra del CD, delante de lo demás (sin el /CD) */
		char letra = espera_cd(), nuevo[sizeof args];
		char *q;

		if (!letra)
			return 1;
		while ((q = strstr(args, "/CD")) || (q = strstr(args, "/cd")))
			memmove(q, q + 3, strlen(q + 3) + 1);
		fmt(nuevo, sizeof nuevo, "%c: %s", letra, args);
		copia(args, sizeof args, nuevo);
		if (!ventana || medir) {
			char u[4] = { letra, ':', 0, 0 };

			anade_argumento(&l, u);
		}
	}
	if (ventana && !medir)
		return vista_principal(args);
	while (lista_paso(&l))
		;
	if (!l.n) {
		so_dice("REPRODUCE: no hay nada que tocar. REPRODUCE /? dice cómo se usa.\n");
		return 1;
	}
	if (medir)
		return mide(&l);
	return consola(&l, volumen, eq, velocidad, fundido);
}
