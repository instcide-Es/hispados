/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/o64.c - lo común de los programas nuevos de
 * la Oficina 64 (o64.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>	/* (getpid, el temporal de o64_escribe) */
#include "retro.h"
#include "o64.h"
#include "ofi_sistema.h"

/* ---- las letras ---- */
int o64_letras(void)
{
	static const char *const sitios[] = { "/sistema/letras", "/sistema/LETRAS", "/LETRAS", "/boot/prog/letras", NULL };
	const char *h = getenv("HOME"), *e = getenv("OFI_LETRAS");
	char r[600];
	int i, n = 0;

#ifdef OFI_PENTIUM
	/* (la oficina 2 de Hispa-Pentium) las mismas carpetas que Pluma 2: las
	 * letras se comparten entre todos los programas de la oficina */
	{
		char u = so_unidad_sistema();

		fmt(r, sizeof r, "%c:\\DOCUMENT\\LETRAS", u);
		n += letras_carpeta(r);
		fmt(r, sizeof r, "%c:\\LETRAS", u);
		n += letras_carpeta(r);
		fmt(r, sizeof r, "%c:\\HISPA\\LETRAS", u);
		n += letras_carpeta(r);
		if (n)
			dice("%s: %d letras TrueType del usuario", A.prog ? A.prog : "oficina2", n);
		return n;
	}
#endif
	for (i = 0; sitios[i]; i++)
		if (so_existe(sitios[i]) == 2)
			n += letras_carpeta(sitios[i]);
	if (e && so_existe(e) == 2)
		n += letras_carpeta(e);
	if (h && *h) {
		static const char *const suyas[] = { "Letras", "Documentos/Letras", ".fonts", ".local/share/fonts", NULL };

		for (i = 0; suyas[i]; i++) {
			fmt(r, sizeof r, "%s/%s", h, suyas[i]);
			if (so_existe(r) == 2)
				n += letras_carpeta(r);
		}
	}
	if (n)
		dice("%s: %d letras TrueType de fuera", A.prog ? A.prog : "oficina64", n);
	return n;
}

/* ---- deshacer sin límite ---- */
#ifdef OFI_PENTIUM
/* (un Pentium con 256 MB: las fotos de deshacer, hasta 24 MB; las más viejas se tiran) */
#define PILA_TOPE ((size_t)24 * 1024 * 1024)
#else
#define PILA_TOPE ((size_t)256 * 1024 * 1024)
#endif

static void pila_tira(o64_pila *p, int desde)
{
	int i;

	for (i = desde; i < p->cuantas; i++) {
		p->octetos -= p->n[i];
		free(p->foto[i]);
	}
	if (desde < p->cuantas)
		p->cuantas = desde;
}

void o64_pila_pon(o64_pila *p, const void *d, u32 n)
{
	u8 *c;

	/* (la misma foto que la de ahora: nada) */
	if (p->cuantas && p->actual >= 0 && p->n[p->actual] == n && !memcmp(p->foto[p->actual], d, n))
		return;
	pila_tira(p, p->actual + 1);
	if (p->cuantas == p->cabe) {
		int nc = p->cabe ? p->cabe * 2 : 64;
		u8 **f = realloc(p->foto, nc * sizeof *f);
		u32 *m;

		if (!f)
			return;
		p->foto = f;
		m = realloc(p->n, nc * sizeof *m);
		if (!m)
			return;
		p->n = m;
		p->cabe = nc;
	}
	c = malloc(n ? n : 1);
	if (!c)
		return;
	memcpy(c, d, n);
	p->foto[p->cuantas] = c;
	p->n[p->cuantas] = n;
	p->cuantas++;
	p->octetos += n;
	p->actual = p->cuantas - 1;
	/* sin límite de pasos: solo el de la memoria (se tiran las más viejas) */
	while (p->octetos > PILA_TOPE && p->cuantas > 2) {
		p->octetos -= p->n[0];
		free(p->foto[0]);
		memmove(p->foto, p->foto + 1, (p->cuantas - 1) * sizeof *p->foto);
		memmove(p->n, p->n + 1, (p->cuantas - 1) * sizeof *p->n);
		p->cuantas--;
		p->actual--;
	}
}

const u8 *o64_pila_atras(o64_pila *p, u32 *n)
{
	if (p->actual <= 0)
		return NULL;
	p->actual--;
	*n = p->n[p->actual];
	return p->foto[p->actual];
}

const u8 *o64_pila_adelante(o64_pila *p, u32 *n)
{
	if (p->actual + 1 >= p->cuantas)
		return NULL;
	p->actual++;
	*n = p->n[p->actual];
	return p->foto[p->actual];
}

int o64_pila_puede_atras(const o64_pila *p)
{
	return p->actual > 0;
}

int o64_pila_puede_adelante(const o64_pila *p)
{
	return p->actual + 1 < p->cuantas;
}

void o64_pila_vacia(o64_pila *p)
{
	pila_tira(p, 0);
	p->actual = -1;
}

/* ---- escribir y leer ---- */
int o64_escribe(const char *ruta, const void *d, u32 n, const char **error)
{
	/* (auditoría 06/12/2026) el temporal, uno por proceso (dos a la vez se
	 * pisaban el mismo «.tmp»); si la ruta no cabe, error (antes el temporal
	 * podía salir igual que la ruta); y SIN borrar el original antes: el
	 * renombrar del núcleo ya lo sustituye (vfs_renombra). Antes, si fallaba el
	 * renombrar o se iba la luz en medio, no quedaba ni el original ni la copia;
	 * ahora, si falla, se queda el temporal y se dice dónde */
	static char err[1100];
	char tmp[1040];
	void *f;
	const char *e = NULL;
	int mal;

	if (strlen(ruta) + 24 >= sizeof tmp) {
		if (error)
			*error = "la ruta es demasiado larga";
		return -1;
	}
	fmt(tmp, sizeof tmp, "%s.%d.tmp", ruta, (int)getpid());
	f = so_crea(tmp, &e);
	if (!f) {
		if (error)
			*error = e ? e : "no se puede crear";
		return -1;
	}
	mal = so_escribe(f, d, n) != 0;
	mal |= so_cierra(f) != 0;	/* (siempre: antes, si fallaba escribir, no se cerraba) */
	if (mal) {
		so_borra(tmp);
		if (error)
			*error = "no cabe o no se puede escribir";
		return -1;
	}
#ifdef OFI_PENTIUM
	/* (Hispa-Pentium) el renombrar de FAT no pisa: el de antes pasa a «.ant»,
	 * el nuevo toma su nombre y se borra el de antes (si algo falla, el de
	 * antes vuelve a su nombre: nunca se queda sin ninguno) */
	if (so_existe(ruta) == 1) {
		char ant[1040];

		fmt(ant, sizeof ant, "%s.ant", ruta);
		so_borra(ant);
		if (so_renombra(ruta, ant) == 0) {
			if (so_renombra(tmp, ruta) == 0) {
				so_borra(ant);
				return 0;
			}
			so_renombra(ant, ruta);
		}
		fmt(err, sizeof err, "no se puede poner con su nombre (lo guardado está en %s)", tmp);
		if (error)
			*error = err;
		return -1;
	}
#endif
	if (so_renombra(tmp, ruta)) {
		fmt(err, sizeof err, "no se puede poner con su nombre (lo guardado está en %s)", tmp);
		if (error)
			*error = err;
		return -1;
	}
	return 0;
}

u8 *o64_lee(const char *ruta, u32 *n, u32 max)
{
	const char *e = NULL;

	return so_lee_archivo(ruta, n, max, &e);
}

void o64_otra_ext(const char *ruta, const char *ext, char *d, u32 cabe)
{
	const char *b = sin_carpeta(ruta), *p = strrchr(b, '.');
	u32 n = p ? (u32)(p - ruta) : largo(ruta);

	if (n + 1 > cabe)
		n = cabe - 1;
	memcpy(d, ruta, n);
	d[n] = 0;
	anade(d, ".", cabe);
	anade(d, ext, cabe);
}

/* ---- el guardado automático ---- */
u32 o64_auto(u32 version, u32 guardada, const char *ext, int (*escribe)(const char *ruta),
	     const char *original, int formato, const char *titulo)
{
	u32 ms = rec_plazo(version, guardada);

	if (ms == 0xFFFFFFFFu)
		return 0;
	if (ms == 0) {
		const char *r = rec_copia(ext);

		if (escribe(r) == 0) {
			rec_apunta(original ? original : "", formato, titulo ? titulo : "", version);
			dice("%s: copia de recuperación: %s", A.prog, r);
		}
		return 0;
	}
	return ms < 50 ? 50 : ms;
}

static rec_pendiente rec_p;
static const char *rec_ext;
static void (*rec_abre)(const char *, const char *, int);

static void al_recuperar(int r)
{
	if (r == 0) {
		rec_toma(&rec_p, rec_ext);
		dice("%s: recuperada la copia %s (de «%s»)", A.prog, rec_p.copia, rec_p.original);
		rec_abre(rec_p.copia, rec_p.original, rec_p.formato);
	} else if (r == 2) {
		rec_descarta(&rec_p);
		dice("%s: copia tirada", A.prog);
	}
	A.sucio = 1;
}

void o64_ofrece_recuperar(const char *ext, void (*abre)(const char *copia, const char *original, int formato))
{
	char t[900];

	if (!rec_busca(&rec_p))
		return;
	rec_ext = ext;
	rec_abre = abre;
	fmt(t, sizeof t, "%s guardó «%s» %s, pero no llegó a guardarse con su nombre (se cerró antes). ¿Quiere abrir esa copia?",
	    A.nombre, rec_p.titulo[0] ? rec_p.titulo : "un documento nuevo", rec_p.cuando);
	dice("%s: hay una copia por recuperar: %s", A.prog, rec_p.copia);
	ap_pregunta("Recuperar un documento", t, "&Abrir la copia|Ahora &no|&Tirarla", al_recuperar);
}

/* ---- abrir y guardar ---- */
static ah_dialogo dlg;
static void (*dlg_hecho)(const char *, int);
static void dlg_abre(void);

static void al_dlg(int id)
{
	int r = ah_cerrado(&dlg, id);

	if (r == 2) {
		dlg_abre();
		return;
	}
	A.al_cambiar = NULL;
	if (r == 1 && dlg_hecho)
		dlg_hecho(dlg.ruta, dlg.tipo);
	A.sucio = 1;
}

static void al_cambiar_dlg(void)
{
	if (ah_cambia(&dlg))
		A.sucio = 1;
}

static void dlg_abre(void)
{
	int k;

	ap_cuadro_abre(ah_cuadro(&dlg), al_dlg);
	A.al_cambiar = al_cambiar_dlg;
	if (dlg.guardar)
		for (k = 0; k < dlg.q.n; k++)
			if (dlg.q.c[k].tipo == UC_CAMPO) {
				dlg.q.foco = k;
				dlg.q.c[k].ancla = 0;
				dlg.q.c[k].cursor = (int)utf8_cuenta(dlg.q.c[k].valor, largo(dlg.q.c[k].valor));
			}
}

void o64_dialogo(int guardar, const char *titulo, const char *tipos, const char *const *exts, const char *nombre, int tipo,
		 void (*hecho)(const char *ruta, int tipo))
{
	memset(&dlg, 0, sizeof dlg);
	dlg.guardar = guardar;
	dlg.titulo = titulo;
	dlg.tipos = tipos;
	dlg.exts = exts;
	dlg.tipo = tipo;
	if (nombre && *nombre) {
		const char *b = sin_carpeta(nombre);

		if (b != nombre) {
			u32 n = (u32)(b - nombre);

			if (n >= sizeof dlg.carpeta)
				n = sizeof dlg.carpeta - 1;
			memcpy(dlg.carpeta, nombre, n);
			dlg.carpeta[n] = 0;
			if (n > 1 && (dlg.carpeta[n - 1] == '/' || dlg.carpeta[n - 1] == '\\'))
				dlg.carpeta[n - 1] = 0;
		}
		copia(dlg.nombre, b, sizeof dlg.nombre);
	}
	if (!dlg.carpeta[0])
		ah_documentos(dlg.carpeta, sizeof dlg.carpeta);
	dlg_hecho = hecho;
	dlg_abre();
}

/* ---- el PDF ---- */
int o64_pdf_escribe(pdfsal *s, const char *ruta)
{
	bufer b = { 0 };
	const char *e = NULL;
	int r;

	pdf_productor(s, "" OFI_SISTEMA ", " OFI_OFICINA "");
	if (pdf_acaba(s, &b) || b.mal) {
		buf_suelta(&b);
		ap_avisa("No hay memoria para hacer el PDF");
		return -1;
	}
	r = o64_escribe(ruta, b.d, b.n, &e);
	if (r)
		ap_avisa("No se ha podido escribir %s: %s", sin_carpeta(ruta), e);
	else {
		ap_avisa("Hecho el PDF: %s", sin_carpeta(ruta));
		dice("%s: pdf %s (%u octetos)", A.prog, ruta, b.n);
	}
	buf_suelta(&b);
	return r;
}

void o64_imprime(const char *pdf, const char *titulo)
{
	char msj[300];

	msj[0] = 0;
#ifdef OFI_PENTIUM
	/* (Hispa-Pentium aún no tiene impresoras: el PDF queda hecho, y se dice dónde) */
	ap_avisa("Aún no hay impresoras en Hispa-Pentium: el PDF para imprimir está en %s", pdf);
	dice("%s: imprimir: sin impresoras; el PDF, en %s", A.prog, pdf);
	return;
#endif
	if (so_imprime(pdf, titulo, msj, sizeof msj) == 0)
		ap_avisa("Mandado a la impresora: %s", msj[0] ? msj : titulo);
	else
		ap_avisa("No se ha podido imprimir%s%s", msj[0] ? ": " : " (no hay impresora: póngala en Ajustes)", msj);
	dice("%s: imprimir: %s", A.prog, msj);
}

/* ---- los argumentos ---- */
int o64_arg(const char *args, int i, char *d, u32 cabe)
{
	const char *p = args ? args : "";
	int k = 0;

	for (;;) {
		u32 n = 0;
		int com = 0;

		while (*p == ' ')
			p++;
		if (!*p)
			return 0;
		d[0] = 0;
		while (*p && (com || *p != ' ')) {
			if (*p == '"')
				com = !com;
			else if (n + 1 < cabe)
				d[n++] = *p;
			p++;
		}
		d[n] = 0;
		if (iguales(d, "--oscuro") || iguales(d, "--claro"))
			continue;
		if (k++ == i)
			return 1;
	}
}

/* ---- el color ---- */
u32 o64_color(const char *s, u32 si_no)
{
	u32 v = 0;
	int i;

	if (!s)
		return si_no;
	if (*s == '#')
		s++;
	for (i = 0; i < 6; i++) {
		char c = s[i];

		v <<= 4;
		if (c >= '0' && c <= '9')
			v |= c - '0';
		else if (c >= 'a' && c <= 'f')
			v |= c - 'a' + 10;
		else if (c >= 'A' && c <= 'F')
			v |= c - 'A' + 10;
		else
			return si_no;
	}
	return v;
}

void o64_color_txt(u32 c, char *d)
{
	fmt(d, 8, "#%02X%02X%02X", (c >> 16) & 255, (c >> 8) & 255, c & 255);
}

u32 o64_tinta_sobre(u32 fondo)
{
	return ui_contraste(fondo, 0x000000) >= ui_contraste(fondo, 0xFFFFFF) ? 0x000000 : 0xFFFFFF;
}

/* ---- los documentos de las gamas de antes ---- */
void o64_pregunta_viejo(int clase, const char *original, const char *nuevo, void (*f)(int))
{
	static char t[900];

	fmt(t, sizeof t, "«%s» es %s.\nSe guarda en el formato nuevo, «%s», a su lado; el original no se toca.%s",
	    sin_carpeta(original), retro_nombre(clase), sin_carpeta(nuevo),
	    so_existe(nuevo) == 1 ? "\nYa hay un archivo con ese nombre: se sustituye por este." : "");
	ap_pregunta("Guardar en el formato nuevo", t, "&Guardar en el formato nuevo|Guardar &como...|Cancelar", f);
}

void o64_dice_viejo(int clase, const char *nuevo, char *d, u32 cabe)
{
	fmt(d, cabe, "es %s; al guardar se pasa al formato nuevo («%s») sin tocar el original", retro_nombre(clase), sin_carpeta(nuevo));
}
