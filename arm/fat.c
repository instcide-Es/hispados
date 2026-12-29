/* fat.c - FAT32 y FAT16 de la primera partición MBR, sin tocar el hierro
 * (etapa 2). Escrito a partir de la especificación pública de Microsoft
 * («FAT: General Overview of On-Disk Format», 1.03): el MBR, el BPB, FSInfo,
 * las entradas de 32 octetos y las del nombre largo. Lo que no hace: FAT12,
 * subcarpetas, sectores que no sean de 512, escribir nombres largos.
 *
 * El orden de las escrituras (lo que importa si se va la luz):
 *  - un archivo NUEVO: primero los datos en grupos libres, luego la cadena en
 *    las FAT (las dos) y, lo último, su entrada. Un corte antes de la entrada
 *    deja grupos ocupados sin dueño (se pierde sitio; nada se rompe);
 *  - SUSTITUIR: la cadena nueva entera (datos y FAT) y luego UNA escritura,
 *    la del sector de su entrada (el primer grupo y el tamaño a la vez): el
 *    archivo es el viejo entero o el nuevo entero. Después se libera la vieja;
 *  - BORRAR: primero la entrada, luego la cadena;
 *  - FSInfo dice «no se sabe» (0xFFFFFFFF) en cuanto se empieza a escribir y
 *    la cuenta buena al acabar: un corte a medias no deja una cuenta falsa;
 *  - el bit de «volumen sucio» (0.0.11): la PRIMERA escritura de escribir o
 *    borrar marca el volumen sucio, si estaba limpio, y la ÚLTIMA, si todo ha
 *    ido bien, lo deja limpio otra vez. Si ya venía sucio, no se toca (ni se
 *    limpia al acabar); si la operación falla o se corta, se queda sucio.
 * Cada sector escrito se vuelve a leer y se compara.
 *
 * Segunda vuelta (auditoría): H1 tope de grupos de FAT32; H2 el
 * grupo de la raíz tiene que estar ocupado; H3 no se libera una cadena rota,
 * de tamaño 0 con grupos o cruzada con otro archivo; H4 los ciclos se ven
 * enseguida (Brent); H5 la cuenta de libres de FSInfo no se cree (se cuenta
 * al primer cambio); H6 «solo lectura» no se borra y ningún grupo queda
 * huérfano si falla la FAT a medias.
 *
 * El bit de «sucio» que se usa es el de la especificación: ClnShutBitMask de
 * FAT[1] (bit 27 en FAT32, 0x08000000; bit 15 en FAT16, 0x8000): a 1,
 * limpio; a 0, sucio. El bit de al lado (HrdErrBitMask) y los 4 de arriba de
 * FAT32 se dejan como están. El octeto de estado del BPB (BS_Reserved1, que
 * la especificación da por reservado) no se toca (docs/ARM.md, 1.10). Y
 * fat_escribe_sector (un sector de datos en su sitio, sin tocar ni la FAT ni
 * la raíz: el estado de las dos copias) tampoco lo toca.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "fat.h"

#define EOC32 0x0FFFFFF8u
#define MALO32 0x0FFFFFF7u
#define EOC16 0xFFF8u
#define MALO16 0xFFF7u
#define FECHA_FIJA (((2026 - 1980) << 9) | (12 << 5) | 17)	/* sin reloj con pila: 17/12/2026 */
#define DIR_MAX_SECTORES 4096u		/* 65536 entradas de 32 octetos */

static inline u16 l16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static inline u32 l32(const u8 *p) { return p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static inline void p16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static inline void p32(u8 *p, u32 v) { p16(p, v); p16(p + 2, v >> 16); }

static int iguales_mem(const void *a, const void *b, usize n)
{
	const u8 *x = a, *y = b;
	u8 d = 0;
	for (usize i = 0; i < n; i++)
		d |= (u8)(x[i] ^ y[i]);
	return d == 0;
}

static int mal(Fat *f, int e, const char *fm, ...)
{
	va_list a;
	__builtin_va_start(a, fm);
	formato_v(f->motivo, sizeof f->motivo, fm, a);
	__builtin_va_end(a);
	return e;
}

const char *fat_error(int e)
{
	switch (e) {
	case FAT_BIEN: return "bien";
	case FAT_E_DISCO: return "la tarjeta no lee o no escribe";
	case FAT_E_MBR: return "la tabla de particiones no vale";
	case FAT_E_BPB: return "el sistema de archivos no vale";
	case FAT_E_NO_HAY: return "no está";
	case FAT_E_CADENA: return "la cadena de grupos está rota";
	case FAT_E_LLENO: return "no queda sitio";
	case FAT_E_NOMBRE: return "el nombre no es 8.3";
	case FAT_E_EXISTE: return "ya existe";
	case FAT_E_ROTO: return "lo escrito no se lee igual";
	case FAT_E_GRANDE: return "demasiado grande";
	case FAT_E_NO_ES: return "no es un archivo";
	default: return "error";
	}
}

u32 fat_grupo_octetos(const Fat *f) { return f->spc * FAT_SECTOR; }

/* ---- los sectores (con los topes de la partición) ---- */

static int dentro(Fat *f, u32 lba)
{
	if (f->d->sectores && lba >= f->d->sectores)
		return 0;
	if (f->part_tam && (lba < f->part_ini || lba - f->part_ini >= f->part_tam))
		return 0;
	return 1;
}

/* cada 32 lecturas o escrituras, el «paso» del que usa el FAT (el núcleo:
 * refrescar el vigilante). REGLA (T-2, junto a K-1 en actualiza.c): todo
 * bucle de aquí que lea o escriba tiene que tener tope (docs/ARM.md 1.9). */
static void paso(Fat *f)
{
	if (f->d->paso && ((f->d->lecturas + f->d->escrituras) & 31) == 0)
		f->d->paso();
}

static int lee(Fat *f, u32 lba, u8 *b)
{
	if (!dentro(f, lba))
		return mal(f, FAT_E_BPB, "el sector %u está fuera de la partición o del disco", lba);
	f->d->lecturas++;
	paso(f);
	if (!f->d->lee(f->d->ctx, lba, b))
		return mal(f, FAT_E_DISCO, "no se puede leer el sector %u", lba);
	return FAT_BIEN;
}

static u8 relee[FAT_SECTOR];
static int escribe(Fat *f, u32 lba, const u8 *b)
{
	if (!dentro(f, lba))
		return mal(f, FAT_E_BPB, "el sector %u está fuera de la partición", lba);
	f->d->escrituras++;
	paso(f);
	if (!f->d->escribe(f->d->ctx, lba, b))
		return mal(f, FAT_E_DISCO, "no se puede escribir el sector %u", lba);
	if (!f->d->lee(f->d->ctx, lba, relee))
		return mal(f, FAT_E_DISCO, "no se puede releer el sector %u", lba);
	f->d->lecturas++;
	if (!iguales_mem(relee, b, FAT_SECTOR))
		return mal(f, FAT_E_ROTO, "el sector %u no se lee igual que se escribió", lba);
	return FAT_BIEN;
}

/* ---- montar ---- */

static void etiqueta_de(char *d, const u8 *p)
{
	int n = 0;
	for (int i = 0; i < 11; i++)
		d[i] = p[i] >= 0x20 && p[i] < 0x7F ? (char)p[i] : '?';
	for (n = 11; n > 0 && d[n - 1] == ' '; n--)
		;
	d[n] = 0;
}

static int ent_lee(Fat *f, u32 c, u32 *v);

int fat_monta(Fat *f, FatDisco *d)
{
	memset(f, 0, sizeof *f);
	f->d = d;
	f->fc_lba = 0xFFFFFFFFu;
	f->s_lba = 0xFFFFFFFFu;
	f->libres = 0xFFFFFFFFu;
	u8 *s = f->s;
	int r = lee(f, 0, s);
	if (r)
		return r;
	if (s[510] != 0x55 || s[511] != 0xAA)
		return mal(f, FAT_E_MBR, "el sector 0 no lleva la firma 55 AA (no hay tabla MBR)");
	const u8 *e = s + 446;
	u8 tipo = e[4];
	u32 ini = l32(e + 8), tam = l32(e + 12);
	if (tipo != 0x04 && tipo != 0x06 && tipo != 0x0E && tipo != 0x0B && tipo != 0x0C)
		return mal(f, FAT_E_MBR, "la primera partición es de tipo 0x%02x (no es FAT16 ni FAT32)", tipo);
	if (ini == 0 || tam < 64 || (u64)ini + tam > 0xFFFFFFFFull ||
	    (d->sectores && (u64)ini + tam > d->sectores))
		return mal(f, FAT_E_MBR, "la primera partición (desde %u, %u sectores) no cabe en el disco", ini, tam);
	f->part_ini = ini;
	f->part_tam = tam;
	if ((r = lee(f, ini, s)))
		return r;
	if (s[510] != 0x55 || s[511] != 0xAA)
		return mal(f, FAT_E_BPB, "el primer sector de la partición no lleva la firma 55 AA");
	u32 bps = l16(s + 11), spc = s[13], rsvd = l16(s + 14), nfats = s[16], raizent = l16(s + 17);
	u32 tot = l16(s + 19) ? l16(s + 19) : l32(s + 32);
	u32 fatsz = l16(s + 22) ? l16(s + 22) : l32(s + 36);
	if (bps != 512)
		return mal(f, FAT_E_BPB, "sectores de %u octetos (solo se sabe de 512)", bps);
	if (!spc || (spc & (spc - 1)))
		return mal(f, FAT_E_BPB, "%u sectores por grupo (tiene que ser potencia de 2)", spc);
	if (!rsvd || nfats < 1 || nfats > 2 || !fatsz)
		return mal(f, FAT_E_BPB, "el BPB no tiene sentido (reservados %u, FAT %u, tamaño de la FAT %u)", rsvd, nfats, fatsz);
	if (tot > tam || tot < 64)
		return mal(f, FAT_E_BPB, "el sistema de archivos dice %u sectores y la partición tiene %u", tot, tam);
	u32 raiz_sec = (raizent * 32 + 511) / 512;
	u64 meta = (u64)rsvd + (u64)nfats * fatsz + raiz_sec;
	if (meta >= tot)
		return mal(f, FAT_E_BPB, "las FAT y lo reservado (%u sectores) no caben en %u", (u32)meta, tot);
	u32 grupos = (u32)((tot - meta) / spc);
	if (grupos < 4085)
		return mal(f, FAT_E_BPB, "es FAT12 (%u grupos): no se sabe", grupos);
	f->tipo = grupos < 65525 ? 16 : 32;
	if (f->tipo == 32 && grupos > 0x0FFFFFF5u)	/* (H1) los números de grupo son de 28 bits */
		return mal(f, FAT_E_BPB, "FAT32 con %u grupos: más de los que caben en 28 bits (0x0FFFFFF5)", grupos);
	u32 esz = f->tipo == 32 ? 4 : 2;
	if ((u64)fatsz * 512 / esz < (u64)grupos + 2)
		return mal(f, FAT_E_BPB, "la FAT (%u sectores) no tiene sitio para %u grupos", fatsz, grupos);
	f->spc = spc;
	f->nfats = nfats;
	f->fat_tam = fatsz;
	f->fat_ini = ini + rsvd;
	f->grupos = grupos;
	f->raiz_ini = f->fat_ini + nfats * fatsz;
	f->raiz_sec = raiz_sec;
	f->datos_ini = f->raiz_ini + raiz_sec;
	f->espejo = 1;
	if (f->tipo == 16) {
		if (!raizent || l16(s + 22) == 0)
			return mal(f, FAT_E_BPB, "FAT16 sin carpeta raíz");
		etiqueta_de(f->etiqueta, s + 43);
	} else {
		if (raizent || l16(s + 22))
			return mal(f, FAT_E_BPB, "FAT32 con raíz fija o FAT de 16 bits");
		u32 ext = l16(s + 40);
		if (ext & 0x80) {
			f->espejo = 0;
			f->fat_activa = (int)(ext & 15);
			if ((u32)f->fat_activa >= nfats)
				return mal(f, FAT_E_BPB, "la FAT activa (%u) no existe", (u32)f->fat_activa);
		}
		f->raiz_grupo = l32(s + 44) & 0x0FFFFFFFu;
		if (f->raiz_grupo < 2 || f->raiz_grupo > grupos + 1)
			return mal(f, FAT_E_BPB, "la carpeta raíz empieza en el grupo %u (fuera del disco)", f->raiz_grupo);
		etiqueta_de(f->etiqueta, s + 71);
		u32 fi = l16(s + 48);
		if (fi >= 1 && fi < rsvd) {
			if ((r = lee(f, ini + fi, s)))
				return r;
			if (l32(s) == 0x41615252u && l32(s + 484) == 0x61417272u && l32(s + 508) == 0xAA550000u) {
				f->fsinfo = ini + fi;
				f->libres = l32(s + 488);
				if (f->libres > grupos)
					f->libres = 0xFFFFFFFFu;
				f->proximo = l32(s + 492);
			}
		}
	}
	if (f->proximo < 2 || f->proximo > grupos + 1)
		f->proximo = 2;
	/* (H5) la cuenta de libres de FSInfo no se cree: se apunta lo que dice
	 * y la de verdad se cuenta al primer cambio (fat_cuenta_libres) */
	f->libres_dice = f->libres;
	f->libres = 0xFFFFFFFFu;
	if (f->tipo == 32) {
		/* (H2) el grupo de la raíz tiene que estar OCUPADO en la FAT: si no,
		 * se le podría dar a un archivo nuevo */
		u32 v;
		if ((r = ent_lee(f, f->raiz_grupo, &v)))
			return r;
		if (v < 2 || v == MALO32)
			return mal(f, FAT_E_BPB, "el grupo de la carpeta raíz (%u) figura como %s en la FAT", f->raiz_grupo,
				   v == MALO32 ? "malo" : "libre");
	}
	return FAT_BIEN;
}

/* ---- la FAT ---- */

/* el sector de la FAT en memoria, a las FAT (las dos, o solo la activa si no
 * hay espejo): de la primera a la última, o al revés */
static int fc_escribe_todas(Fat *f, int al_reves)
{
	u32 rel = f->fc_lba - (f->fat_ini + (u32)f->fat_activa * f->fat_tam);
	for (u32 k = 0; k < f->nfats; k++) {
		u32 i = al_reves ? f->nfats - 1 - k : k;
		if (!f->espejo && (int)i != f->fat_activa)
			continue;
		int r = escribe(f, f->fat_ini + i * f->fat_tam + rel, f->fc);
		if (r)
			return r;
	}
	f->fc_sucio = 0;
	return FAT_BIEN;
}

static int fc_vacia(Fat *f)
{
	if (!f->fc_sucio)
		return FAT_BIEN;
	return fc_escribe_todas(f, 0);
}

static int fc_carga(Fat *f, u32 c)
{
	u32 esz = f->tipo == 32 ? 4 : 2;
	u32 lba = f->fat_ini + (u32)f->fat_activa * f->fat_tam + (c * esz) / FAT_SECTOR;
	if (lba == f->fc_lba)
		return FAT_BIEN;
	int r = fc_vacia(f);
	if (r)
		return r;
	f->fc_lba = 0xFFFFFFFFu;
	if ((r = lee(f, lba, f->fc)))
		return r;
	f->fc_lba = lba;
	return FAT_BIEN;
}

static int ent_lee(Fat *f, u32 c, u32 *v)
{
	if (c < 2 || c > f->grupos + 1)
		return mal(f, FAT_E_CADENA, "el grupo %u está fuera del disco", c);
	int r = fc_carga(f, c);
	if (r)
		return r;
	if (f->tipo == 32)
		*v = l32(f->fc + (c * 4) % FAT_SECTOR) & 0x0FFFFFFFu;
	else
		*v = l16(f->fc + (c * 2) % FAT_SECTOR);
	return FAT_BIEN;
}

static int ent_pon(Fat *f, u32 c, u32 v)
{
	if (c < 2 || c > f->grupos + 1)
		return mal(f, FAT_E_CADENA, "el grupo %u está fuera del disco", c);
	int r = fc_carga(f, c);
	if (r)
		return r;
	if (f->tipo == 32) {
		u8 *p = f->fc + (c * 4) % FAT_SECTOR;
		p32(p, (l32(p) & 0xF0000000u) | (v & 0x0FFFFFFFu));
	} else
		p16(f->fc + (c * 2) % FAT_SECTOR, v);
	f->fc_sucio = 1;
	return FAT_BIEN;
}

static u32 eoc(const Fat *f) { return f->tipo == 32 ? 0x0FFFFFFFu : 0xFFFFu; }

/* el siguiente de c: 1 y *n; 0 si c es el último; <0 si la cadena está rota */
static int siguiente(Fat *f, u32 c, u32 *n)
{
	u32 v;
	int r = ent_lee(f, c, &v);
	if (r)
		return r;
	if (v >= (f->tipo == 32 ? EOC32 : EOC16))
		return 0;
	if (v == (f->tipo == 32 ? MALO32 : MALO16))
		return mal(f, FAT_E_CADENA, "la cadena pasa por un grupo marcado como malo (%u)", c);
	if (v < 2)
		return mal(f, FAT_E_CADENA, "la cadena pasa por un grupo libre (tras el %u)", c);
	if (v > f->grupos + 1)
		return mal(f, FAT_E_CADENA, "la cadena salta fuera del disco (grupo %u -> %u)", c, v);
	*n = v;
	return 1;
}

static u32 sector_de_grupo(const Fat *f, u32 c) { return f->datos_ini + (c - 2) * f->spc; }

/* ---- la raíz ---- */

typedef struct {
	u32 grupo, sec, n;
	u32 ultimo;		/* FAT32: el último grupo de la raíz visto */
} DirIt;

static void dir_empieza(Fat *f, DirIt *it)
{
	it->grupo = f->raiz_grupo;
	it->ultimo = f->raiz_grupo;
	it->sec = 0;
	it->n = 0;
}

/* el sector en que va el recorrido: 1 y *lba; 0 si se acabó la raíz; <0 error */
static int dir_sector(Fat *f, DirIt *it, u32 *lba)
{
	if (it->n >= DIR_MAX_SECTORES)
		return mal(f, FAT_E_CADENA, "la carpeta raíz tiene más de 65536 entradas (¿un ciclo?)");
	if (f->tipo == 16) {
		if (it->sec >= f->raiz_sec)
			return 0;
		*lba = f->raiz_ini + it->sec;
		return 1;
	}
	if (!it->grupo)
		return 0;
	*lba = sector_de_grupo(f, it->grupo) + it->sec;
	return 1;
}

static int dir_avanza(Fat *f, DirIt *it)
{
	it->n++;
	it->sec++;
	if (f->tipo == 32 && it->sec >= f->spc) {
		u32 n;
		int r = siguiente(f, it->grupo, &n);
		if (r < 0)
			return r;
		it->sec = 0;
		it->ultimo = it->grupo;
		it->grupo = r ? n : 0;
		if (r)
			it->ultimo = n;
	}
	return FAT_BIEN;
}

static int carga_s(Fat *f, u32 lba)
{
	if (f->s_lba == lba)
		return FAT_BIEN;
	f->s_lba = 0xFFFFFFFFu;
	int r = lee(f, lba, f->s);
	if (!r)
		f->s_lba = lba;
	return r;
}

static int escribe_s(Fat *f)
{
	int r = escribe(f, f->s_lba, f->s);
	if (r)
		f->s_lba = 0xFFFFFFFFu;
	return r;
}

static u8 suma_lfn(const u8 *n)
{
	u8 s = 0;
	for (int i = 0; i < 11; i++)
		s = (u8)(((s & 1) << 7) + (s >> 1) + n[i]);
	return s;
}

typedef struct {
	u16 nom[260];
	int esperado, valido, n;
	u8 suma;
	u32 lba[20];
	u8 ind[20];
} Lfn;

static void lfn_suelta(Lfn *l) { l->valido = 0; l->n = 0; l->esperado = 0; l->suma = 0; }

static void lfn_mas(Lfn *l, const u8 *e, u32 lba, int ind)
{
	static const u8 pos[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };
	int ord = e[0] & 0x1F;
	if (e[0] & 0x40) {
		lfn_suelta(l);
		if (ord < 1 || ord > 20)
			return;
		for (int i = 0; i < 260; i++)
			l->nom[i] = 0;
		l->valido = 1;
		l->esperado = ord;
		l->suma = e[13];
	} else if (!l->valido || ord != l->esperado - 1 || e[13] != l->suma || ord < 1) {
		lfn_suelta(l);
		return;
	} else
		l->esperado = ord;
	if (l->n < 20) {
		l->lba[l->n] = lba;
		l->ind[l->n] = (u8)ind;
		l->n++;
	}
	for (int i = 0; i < 13; i++)
		l->nom[(ord - 1) * 13 + i] = l16(e + pos[i]);
}

static void entrada_de(Fat *f, FatEntrada *x, const u8 *e, u32 lba, int ind, Lfn *l)
{
	memset(x, 0, sizeof *x);
	int k = 0;
	for (int i = 0; i < 8 && e[i] != ' '; i++) {
		u8 c = (i == 0 && e[0] == 0x05) ? '?' : e[i];
		if ((e[12] & 0x08) && c >= 'A' && c <= 'Z')
			c = (u8)(c + 32);
		x->nombre[k++] = c >= 0x20 && c < 0x7F ? (char)c : '?';
	}
	if (e[8] != ' ') {
		x->nombre[k++] = '.';
		for (int i = 8; i < 11 && e[i] != ' '; i++) {
			u8 c = e[i];
			if ((e[12] & 0x10) && c >= 'A' && c <= 'Z')
				c = (u8)(c + 32);
			x->nombre[k++] = c >= 0x20 && c < 0x7F ? (char)c : '?';
		}
	}
	x->nombre[k] = 0;
	x->atributos = e[11];
	x->primero = (f->tipo == 32 ? (u32)l16(e + 20) << 16 : 0) | l16(e + 26);
	if (f->tipo == 32)
		x->primero &= 0x0FFFFFFFu;
	x->tam = l32(e + 28);
	x->lba = lba;
	x->ind = ind;
	if (l->valido && l->esperado == 1 && l->suma == suma_lfn(e)) {
		int j = 0;
		for (int i = 0; i < 260 && l->nom[i] && l->nom[i] != 0xFFFF; i++) {
			u32 c = l->nom[i];
			if (c < 0x20 || (c >= 0xD800 && c <= 0xDFFF))
				c = '?';
			if (c < 0x80) {
				if (j + 1 >= (int)sizeof x->largo) break;
				x->largo[j++] = (char)c;
			} else if (c < 0x800) {
				if (j + 2 >= (int)sizeof x->largo) break;
				x->largo[j++] = (char)(0xC0 | (c >> 6));
				x->largo[j++] = (char)(0x80 | (c & 0x3F));
			} else {
				if (j + 3 >= (int)sizeof x->largo) break;
				x->largo[j++] = (char)(0xE0 | (c >> 12));
				x->largo[j++] = (char)(0x80 | ((c >> 6) & 0x3F));
				x->largo[j++] = (char)(0x80 | (c & 0x3F));
			}
		}
		x->largo[j] = 0;
		x->n_lfn = l->n;
		for (int i = 0; i < l->n; i++) {
			x->lfn_lba[i] = l->lba[i];
			x->lfn_ind[i] = l->ind[i];
		}
	}
}

/* recorre la raíz; cb(f, dato, entrada) devuelve 1 para parar. Devuelve 1 si
 * cb paró, 0 si se acabó, <0 error. Las de volumen y las borradas no llegan. */
static int raiz_recorre(Fat *f, int (*cb)(Fat *f, void *dato, const FatEntrada *x), void *dato)
{
	DirIt it;
	Lfn l;
	FatEntrada x;
	u32 lba;
	int r;
	lfn_suelta(&l);
	dir_empieza(f, &it);
	while ((r = dir_sector(f, &it, &lba)) == 1) {
		if ((r = carga_s(f, lba)))
			return r;
		for (int i = 0; i < 16; i++) {
			const u8 *e = f->s + 32 * i;
			if (e[0] == 0)
				return 0;
			if (e[0] == 0xE5) {
				lfn_suelta(&l);
				continue;
			}
			if ((e[11] & 0x3F) == 0x0F) {
				lfn_mas(&l, e, lba, i);
				continue;
			}
			if (e[11] & 0x08) {
				lfn_suelta(&l);
				continue;
			}
			entrada_de(f, &x, e, lba, i, &l);
			lfn_suelta(&l);
			if (cb(f, dato, &x))
				return 1;
			if ((r = carga_s(f, lba)))	/* por si cb leyó otra cosa */
				return r;
		}
		if ((r = dir_avanza(f, &it)))
			return r;
	}
	return r;
}

typedef struct {
	int (*cb)(void *dato, const FatEntrada *e);
	void *dato;
	int n;
} ListaCb;

static int lista_uno(Fat *f, void *dato, const FatEntrada *x)
{
	(void)f;
	ListaCb *l = dato;
	l->n++;
	return l->cb(l->dato, x);
}

int fat_lista(Fat *f, int (*cb)(void *dato, const FatEntrada *e), void *dato)
{
	ListaCb l = { cb, dato, 0 };
	int r = raiz_recorre(f, lista_uno, &l);
	return r < 0 ? r : l.n;
}

int fat_nombre83(const char *s, char n[11])
{
	static const char validas[] = "!#$%&'()-@^_`{}~";
	int i = 0, k = 0;
	for (int j = 0; j < 11; j++)
		n[j] = ' ';
	if (!s[0] || s[0] == '.')
		return 0;
	for (; s[i] && s[i] != '.'; i++) {
		char c = s[i];
		if (c >= 'a' && c <= 'z')
			c = (char)(c - 32);
		int ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
		for (const char *v = validas; !ok && *v; v++)
			ok = c == *v;
		if (!ok || k >= 8)
			return 0;
		n[k++] = c;
	}
	if (s[i] == '.') {
		i++;
		if (!s[i])
			return 0;
		for (k = 8; s[i]; i++) {
			char c = s[i];
			if (c >= 'a' && c <= 'z')
				c = (char)(c - 32);
			int ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
			for (const char *v = validas; !ok && *v; v++)
				ok = c == *v;
			if (!ok || k >= 11)
				return 0;
			n[k++] = c;
		}
	}
	return 1;
}

static int igual_sin_mayus(const char *a, const char *b)
{
	for (; *a && *b; a++, b++) {
		char x = *a, y = *b;
		if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
		if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
		if (x != y)
			return 0;
	}
	return *a == *b;
}

typedef struct {
	const char *nombre;
	char n83[11];
	int vale83;
	FatEntrada *e;
} Busca;

static int busca_uno(Fat *f, void *dato, const FatEntrada *x)
{
	Busca *b = dato;
	const u8 *raw = f->s + 32 * x->ind;
	if ((b->vale83 && iguales_mem(raw, b->n83, 11)) || (x->largo[0] && igual_sin_mayus(x->largo, b->nombre))) {
		*b->e = *x;
		return 1;
	}
	return 0;
}

int fat_busca(Fat *f, const char *nombre, FatEntrada *e)
{
	Busca b;
	b.nombre = nombre;
	b.vale83 = fat_nombre83(nombre, b.n83);
	b.e = e;
	return raiz_recorre(f, busca_uno, &b);
}

/* ---- leer ---- */

/* comprueba la cadena del archivo contra su tamaño: hacen falta justo
 * ceil(tam / grupo) grupos y tras el último, fin de cadena */
static int cadena_vale(Fat *f, const FatEntrada *e, u32 *n_grupos)
{
	if (e->atributos & 0x18)
		return mal(f, FAT_E_NO_ES, "«%s» es una carpeta o una etiqueta", e->nombre);
	u32 g = fat_grupo_octetos(f);
	u32 falta = (u32)(((u64)e->tam + g - 1) / g);
	*n_grupos = falta;
	if (!falta) {
		/* (H3) tamaño 0 y, aun así, un primer grupo: no es suyo (o está
		 * cruzado con otro archivo); no se lee ni se libera */
		if (e->primero)
			return mal(f, FAT_E_CADENA, "«%s» mide 0 octetos y dice empezar en el grupo %u", e->nombre, e->primero);
		return FAT_BIEN;
	}
	if (falta > f->grupos)
		return mal(f, FAT_E_CADENA, "«%s» dice medir %u octetos: más que el disco", e->nombre, e->tam);
	u32 c = e->primero, n;
	/* (H4) los ciclos se ven enseguida (Brent): con un tamaño enorme y una
	 * cadena en ciclo no se dan millones de vueltas antes del error */
	u32 tortuga = c, potencia = 1, lam = 0;
	for (u32 i = 1; i < falta; i++) {
		int r = siguiente(f, c, &n);
		if (r < 0)
			return r;
		if (r == 0)
			return mal(f, FAT_E_CADENA, "la cadena de «%s» tiene %u grupos y le hacen falta %u", e->nombre, i, falta);
		c = n;
		if (c == tortuga)
			return mal(f, FAT_E_CADENA, "la cadena de «%s» da vueltas (un ciclo en el grupo %u)", e->nombre, c);
		if (++lam == potencia) {
			tortuga = c;
			potencia <<= 1;
			lam = 0;
		}
	}
	int r = siguiente(f, c, &n);
	if (r < 0)
		return r;
	if (r)
		return mal(f, FAT_E_CADENA, "la cadena de «%s» sigue más allá de su tamaño (¿un ciclo?)", e->nombre);
	return FAT_BIEN;
}

/* la cadena entera se comprueba siempre (cadena_vale); los DATOS, solo hasta
 * el octeto «hasta» (fat_lee del principio de un archivo no lee el resto) */
static int recorre(Fat *f, const FatEntrada *e, u32 hasta, void (*cb)(void *dato, const u8 *d, u32 n), void *dato)
{
	u32 ng;
	int r = cadena_vale(f, e, &ng);
	if (r)
		return r;
	u32 c = e->primero, queda = hasta < e->tam ? hasta : e->tam;
	for (u32 i = 0; i < ng && queda; i++) {
		u32 lba = sector_de_grupo(f, c);
		for (u32 s = 0; s < f->spc && queda; s++) {
			if ((r = lee(f, lba + s, f->s)))
				return r;
			f->s_lba = lba + s;
			u32 t = queda < FAT_SECTOR ? queda : FAT_SECTOR;
			cb(dato, f->s, t);
			queda -= t;
		}
		if (queda && i + 1 < ng && (r = siguiente(f, c, &c)) < 0)
			return r;
	}
	return FAT_BIEN;
}

int fat_recorre(Fat *f, const FatEntrada *e, void (*cb)(void *dato, const u8 *d, u32 n), void *dato)
{
	return recorre(f, e, e->tam, cb, dato);
}

typedef struct { u32 desde, pos, n, hecho; u8 *b; } Trozo;

static void copia_trozo(void *dato, const u8 *d, u32 n)
{
	Trozo *t = dato;
	for (u32 i = 0; i < n; i++, t->pos++)
		if (t->pos >= t->desde && t->hecho < t->n)
			t->b[t->hecho++] = d[i];
}

int fat_lee(Fat *f, const FatEntrada *e, u32 desde, u8 *b, u32 n)
{
	Trozo t = { desde, 0, n, 0, b };
	u64 hasta = (u64)desde + n;
	int r = recorre(f, e, hasta > e->tam ? e->tam : (u32)hasta, copia_trozo, &t);
	return r < 0 ? r : (int)t.hecho;
}

int fat_sector_de(Fat *f, const FatEntrada *e, u32 k, u32 *lba)
{
	u32 ng;
	int r = cadena_vale(f, e, &ng);
	if (r)
		return r;
	if ((u64)k * FAT_SECTOR >= e->tam)
		return mal(f, FAT_E_GRANDE, "el sector %u no es de «%s»", k, e->nombre);
	u32 c = e->primero;
	for (u32 i = 0; i < k / f->spc; i++)
		if ((r = siguiente(f, c, &c)) < 0)
			return r;
	*lba = sector_de_grupo(f, c) + k % f->spc;
	return FAT_BIEN;
}

/* ---- escribir ---- */

static int fsinfo_toca(Fat *f, u32 libres)
{
	if (!f->fsinfo)
		return FAT_BIEN;
	int r = lee(f, f->fsinfo, relee);
	if (r)
		return r;
	u8 b[FAT_SECTOR];
	memcpy(b, relee, FAT_SECTOR);
	if (l32(b) != 0x41615252u || l32(b + 484) != 0x61417272u)
		return FAT_BIEN;
	p32(b + 488, libres);
	p32(b + 492, f->proximo);
	return escribe(f, f->fsinfo, b);
}

int fat_cuenta_libres(Fat *f)
{
	u32 n = 0;
	for (u32 c = 2; c <= f->grupos + 1; c++) {
		u32 v;
		int r = ent_lee(f, c, &v);
		if (r)
			return r;
		if (v == 0)
			n++;
		if (!(c & 0x3FFF))
			paso(f);
	}
	f->libres = n;
	return FAT_BIEN;
}

/* ---- el bit de «volumen sucio» (ClnShutBitMask de FAT[1]) ----
 * FAT[1] está en el primer sector de la FAT (octeto 4 en FAT32, 2 en FAT16). */
static u32 bit_limpio(const Fat *f) { return f->tipo == 32 ? 0x08000000u : 0x8000u; }

static int fat1_lee(Fat *f, u32 *v)
{
	int r = fc_carga(f, 0);		/* el grupo 0: el primer sector de la FAT activa */
	if (r)
		return r;
	*v = f->tipo == 32 ? l32(f->fc + 4) : l16(f->fc + 2);
	return FAT_BIEN;
}

static void fat1_pon(Fat *f, u32 v)
{
	if (f->tipo == 32)
		p32(f->fc + 4, v);
	else
		p16(f->fc + 2, v);
	f->fc_sucio = 1;
}

/* al empezar: si estaba limpio, sucio, en las FAT de la primera a la última
 * (si se corta entre las dos, la primera ya dice «sucio»). Si ya venía sucio,
 * no se escribe nada y al acabar tampoco se limpia. */
static int sucio_pon(Fat *f)
{
	u32 v;
	f->sucio_mio = 0;
	int r = fat1_lee(f, &v);
	if (r)
		return r;
	if (!(v & bit_limpio(f)))
		return FAT_BIEN;
	fat1_pon(f, v & ~bit_limpio(f));
	if ((r = fc_escribe_todas(f, 0)))
		return r;
	f->sucio_mio = 1;
	return FAT_BIEN;
}

/* al acabar BIEN (lo último que se escribe): limpio otra vez, si lo puso
 * esta operación; de la última FAT a la primera, para que la primera diga
 * «limpio» solo cuando ya está todo */
static int sucio_quita(Fat *f)
{
	u32 v;
	if (!f->sucio_mio)
		return FAT_BIEN;
	f->sucio_mio = 0;
	int r = fc_vacia(f);
	if (r || (r = fat1_lee(f, &v)))
		return r;
	if (v & bit_limpio(f))
		return FAT_BIEN;
	fat1_pon(f, v | bit_limpio(f));
	return fc_escribe_todas(f, 1);
}

/* (D-1) solo LEER: 1 si el volumen está marcado sucio, 0 si limpio, <0 si no
 * se puede leer. No escribe nada. */
int fat_volumen_sucio(Fat *f)
{
	u32 v;
	int r = fat1_lee(f, &v);
	if (r)
		return r;
	return !(v & bit_limpio(f));
}

static int empieza_a_escribir(Fat *f)
{
	/* (H5) la cuenta de verdad, no la de FSInfo */
	if (f->libres == 0xFFFFFFFFu) {
		int r = fat_cuenta_libres(f);
		if (r)
			return r;
	}
	/* la primera escritura: el volumen, sucio */
	int r = sucio_pon(f);
	if (r)
		return r;
	return fsinfo_toca(f, 0xFFFFFFFFu);
}

int fat_cierra(Fat *f)
{
	int r = fc_vacia(f);
	if (r)
		return r;
	if (f->libres != 0xFFFFFFFFu) {
		u64 l = (u64)f->libres + f->quitados;
		l = l > f->puestos ? l - f->puestos : 0;
		f->libres = l > f->grupos ? 0xFFFFFFFFu : (u32)l;
	}
	f->puestos = f->quitados = 0;
	return fsinfo_toca(f, f->libres);
}

/* la operación ha ido bien: FSInfo al día y, lo último, el volumen limpio
 * (si lo ensució ella) */
static int acaba_bien(Fat *f)
{
	int r = fat_cierra(f);
	if (r)
		return r;
	return sucio_quita(f);
}

/* tras un fallo que no es del disco (llena, nombre...): FSInfo al día igual,
 * sin perder el motivo. El volumen se queda SUCIO: una operación fallida no
 * lo deja limpio */
static int cierra_tras_error(Fat *f, int r)
{
	if (r == FAT_E_DISCO)
		return r;
	char m[sizeof f->motivo];
	memcpy(m, f->motivo, sizeof m);
	fat_cierra(f);
	memcpy(f->motivo, m, sizeof m);
	return r;
}

static int busca_libre(Fat *f, u32 desde, u32 *c)
{
	if (desde < 2 || desde > f->grupos + 1)
		desde = 2;
	u32 g = desde;
	for (u32 i = 0; i < f->grupos; i++) {
		u32 v;
		int r = ent_lee(f, g, &v);
		if (r)
			return r;
		if (v == 0) {
			*c = g;
			return FAT_BIEN;
		}
		if (++g > f->grupos + 1)
			g = 2;
	}
	return mal(f, FAT_E_LLENO, "no quedan grupos libres en la tarjeta");
}

static int libera_cadena(Fat *f, u32 c)
{
	for (u32 i = 0; c && i <= f->grupos; i++) {
		u32 n;
		int s = siguiente(f, c, &n);
		int r = ent_pon(f, c, 0);
		if (r < 0)
			return r;
		f->quitados++;
		if (s <= 0)
			break;
		c = n;
	}
	return fc_vacia(f);
}

/* la cadena nueva con los datos: datos primero, luego la FAT (sin entrada) */
static int cadena_nueva(Fat *f, const u8 *d, u32 n, u32 *primero)
{
	u32 g = fat_grupo_octetos(f);
	u32 falta = (u32)(((u64)n + g - 1) / g), prev = 0, desde = f->proximo, suelto = 0;
	int r;
	*primero = 0;
	if (falta > f->grupos)
		return mal(f, FAT_E_GRANDE, "%u octetos no caben en la tarjeta", n);
	for (u32 i = 0; i < falta; i++) {
		u32 c;
		if ((r = busca_libre(f, desde, &c)))
			goto deshaz;
		u32 lba = sector_de_grupo(f, c);
		for (u32 s = 0; s < f->spc; s++) {
			u64 off = (u64)i * g + (u64)s * FAT_SECTOR;
			const u8 *fuente;
			u8 b[FAT_SECTOR];
			if (off + FAT_SECTOR <= n)
				fuente = d + off;
			else {
				memset(b, 0, FAT_SECTOR);
				if (off < n)
					memcpy(b, d + off, (usize)(n - off));
				fuente = b;
			}
			if ((r = escribe(f, lba + s, fuente)))
				goto deshaz;
		}
		if ((r = ent_pon(f, c, eoc(f))))
			goto deshaz;
		suelto = c;		/* (H6) ocupado y aún sin enganchar */
		if (prev) {
			if ((r = ent_pon(f, prev, c)))
				goto deshaz;
		} else
			*primero = c;
		suelto = 0;
		f->puestos++;
		prev = c;
		desde = c + 1;
		f->proximo = desde > f->grupos + 1 ? 2 : desde;
	}
	return fc_vacia(f);
deshaz:
	{
		char m[sizeof f->motivo];
		memcpy(m, f->motivo, sizeof m);
		if (*primero)
			libera_cadena(f, *primero);
		else if (prev)
			libera_cadena(f, prev);
		if (suelto && ent_pon(f, suelto, 0) == FAT_BIEN)	/* (H6) ni un grupo huérfano */
			fc_vacia(f);	/* (no se contó en «puestos») */
		memcpy(f->motivo, m, sizeof m);
		*primero = 0;
	}
	return r;
}

static void pon_entrada(Fat *f, u8 *e, const char n83[11], u32 primero, u32 tam)
{
	memset(e, 0, 32);
	memcpy(e, n83, 11);
	e[11] = 0x20;			/* archivo */
	p16(e + 16, FECHA_FIJA);
	p16(e + 18, FECHA_FIJA);
	p16(e + 24, FECHA_FIJA);
	if (f->tipo == 32)
		p16(e + 20, primero >> 16);
	p16(e + 26, primero & 0xFFFF);
	p32(e + 28, tam);
}

/* una entrada nueva en la raíz (en un hueco; si no hay y es FAT32, la raíz crece) */
static int crea_entrada(Fat *f, const char n83[11], u32 primero, u32 tam)
{
	DirIt it;
	u32 lba, hueco_lba = 0;
	int hueco_ind = -1, r, fin = 0;
	dir_empieza(f, &it);
	while (!fin && (r = dir_sector(f, &it, &lba)) == 1) {
		if ((r = carga_s(f, lba)))
			return r;
		for (int i = 0; i < 16; i++) {
			u8 b = f->s[32 * i];
			if (b == 0 || b == 0xE5) {
				hueco_lba = lba;
				hueco_ind = i;
				fin = 1;
				break;
			}
		}
		if (!fin && (r = dir_avanza(f, &it)))
			return r;
	}
	if (r < 0)
		return r;
	if (hueco_ind < 0) {
		if (f->tipo == 16)
			return mal(f, FAT_E_LLENO, "la carpeta raíz (FAT16) está llena");
		u32 c;
		if ((r = busca_libre(f, f->proximo, &c)))
			return r;
		u8 cero[FAT_SECTOR];
		memset(cero, 0, sizeof cero);
		for (u32 s = 0; s < f->spc; s++)
			if ((r = escribe(f, sector_de_grupo(f, c) + s, cero)))
				return r;
		if ((r = ent_pon(f, c, eoc(f))) || (r = ent_pon(f, it.ultimo, c)) || (r = fc_vacia(f)))
			return r;
		f->puestos++;
		hueco_lba = sector_de_grupo(f, c);
		hueco_ind = 0;
	}
	if ((r = carga_s(f, hueco_lba)))
		return r;
	pon_entrada(f, f->s + 32 * hueco_ind, n83, primero, tam);
	return escribe_s(f);
}

/* (H3) ¿se puede liberar la cadena vieja de «e» sin llevarse grupos de OTRO
 * archivo? Tiene que estar sana (tamaño y cadena) y ningún otro archivo de
 * la raíz puede pasar por sus grupos (cadenas cruzadas: una tarjeta rota).
 * Si no, la vieja se deja ocupada (se pierde sitio, no datos). Las cadenas
 * de más de LIB_MAX grupos no se comprueban contra las demás.
 * El tope de la búsqueda (para que con el vigilante refrescado en cada
 * lectura no dure horas): las cadenas sanas de archivos distintos no
 * comparten grupos, así que entre TODAS no pasan de f->grupos pasos; si se
 * pasa de ahí, hay cadenas cruzadas o un ciclo y la vieja no se libera. */
#define LIB_MAX 8192u
static u32 lib_g[LIB_MAX];
static u32 lib_n;
typedef struct { Fat *f; const FatEntrada *yo; int cruzada; u32 pasos; } Cruce;

static int esta(u32 c)
{
	u32 a = 0, b = lib_n;
	while (a < b) {
		u32 m = (a + b) / 2;
		if (lib_g[m] == c)
			return 1;
		if (lib_g[m] < c)
			a = m + 1;
		else
			b = m;
	}
	return 0;
}

static int mira_cruce(void *dato, const FatEntrada *o)
{
	Cruce *k = dato;
	Fat *f = k->f;
	if ((o->lba == k->yo->lba && o->ind == k->yo->ind) || (o->atributos & 0x08) || o->primero < 2)
		return 0;
	u32 c = o->primero, n, tortuga = c, potencia = 1, lam = 0;
	for (u32 i = 0; i <= f->grupos; i++) {
		if (++k->pasos > f->grupos || esta(c)) {	/* el tope entre todas, o se cruza */
			k->cruzada = 1;
			return 1;
		}
		if (siguiente(f, c, &n) <= 0)
			break;
		c = n;
		if (c == tortuga)
			break;
		if (++lam == potencia) {
			tortuga = c;
			potencia <<= 1;
			lam = 0;
		}
	}
	return 0;
}

static int liberable(Fat *f, const FatEntrada *e)
{
	u32 ng;
	char m[sizeof f->motivo];
	memcpy(m, f->motivo, sizeof m);
	int r = cadena_vale(f, e, &ng);
	memcpy(f->motivo, m, sizeof m);
	if (r || !ng)
		return 0;
	if (ng > LIB_MAX)
		return 1;
	u32 c = e->primero;
	lib_n = 0;
	for (u32 i = 0; i < ng; i++) {
		lib_g[lib_n++] = c;
		if (i + 1 < ng && siguiente(f, c, &c) <= 0)
			return 0;
	}
	for (u32 i = 1; i < lib_n; i++) {	/* ordenar (inserción: la cadena suele ir seguida) */
		u32 v = lib_g[i], j = i;
		while (j && lib_g[j - 1] > v) {
			lib_g[j] = lib_g[j - 1];
			j--;
		}
		lib_g[j] = v;
	}
	Cruce k = { f, e, 0, 0 };
	r = fat_lista(f, mira_cruce, &k);
	memcpy(f->motivo, m, sizeof m);
	return r >= 0 && !k.cruzada;
}

int fat_escribe(Fat *f, const char *nombre, const u8 *d, u32 n, int sustituir)
{
	char n83[11];
	FatEntrada e;
	u32 primero, ng;
	if (!fat_nombre83(nombre, n83))
		return mal(f, FAT_E_NOMBRE, "«%s» no es un nombre 8.3 (hasta 8 letras, punto y 3)", nombre);
	int r = fat_busca(f, nombre, &e);
	if (r < 0)
		return r;
	if (r && !sustituir)
		return mal(f, FAT_E_EXISTE, "«%s» ya existe", nombre);
	if (r && (e.atributos & 0x19))
		return mal(f, FAT_E_NO_ES, "«%s» es una carpeta o es de solo lectura", nombre);
	int existe = r;
	/* (H3) la vieja solo se libera si es sana y no está cruzada con otro
	 * archivo; si no, se sustituye igual y sus grupos se quedan ocupados */
	int libera = existe && liberable(f, &e);
	(void)ng;
	if ((r = empieza_a_escribir(f)))
		return r;
	if ((r = cadena_nueva(f, d, n, &primero)))
		return cierra_tras_error(f, r);	/* (la cadena a medias ya está liberada) */
	if (existe) {
		/* EL CAMBIO: una sola escritura, la del sector de su entrada */
		if ((r = carga_s(f, e.lba)))
			return r;
		u8 *x = f->s + 32 * e.ind;
		if (f->tipo == 32)
			p16(x + 20, primero >> 16);
		p16(x + 26, primero & 0xFFFF);
		p32(x + 28, n);
		p16(x + 24, FECHA_FIJA);
		if ((r = escribe_s(f)))
			return r;
		if (libera && (r = libera_cadena(f, e.primero)))
			return r;
	} else if ((r = crea_entrada(f, n83, primero, n))) {
		if (r != FAT_E_DISCO && primero) {	/* la raíz llena: la cadena no se queda perdida */
			char m[sizeof f->motivo];
			memcpy(m, f->motivo, sizeof m);
			libera_cadena(f, primero);
			memcpy(f->motivo, m, sizeof m);
		}
		return cierra_tras_error(f, r);
	}
	return acaba_bien(f);
}

int fat_borra(Fat *f, const char *nombre)
{
	FatEntrada e;
	u32 ng;
	int r = fat_busca(f, nombre, &e);
	if (r < 0)
		return r;
	if (!r)
		return mal(f, FAT_E_NO_HAY, "«%s» no está", nombre);
	if (e.atributos & 0x18)
		return mal(f, FAT_E_NO_ES, "«%s» es una carpeta", nombre);
	if (e.atributos & 0x01)		/* (H6) */
		return mal(f, FAT_E_NO_ES, "«%s» es de solo lectura", nombre);
	(void)ng;
	int sana = liberable(f, &e);	/* (H3) sana y sin cruzarse con otro */
	if ((r = empieza_a_escribir(f)))
		return r;
	if ((r = carga_s(f, e.lba)))
		return r;
	f->s[32 * e.ind] = 0xE5;
	if ((r = escribe_s(f)))
		return r;
	for (int i = 0; i < e.n_lfn; i++) {
		if ((r = carga_s(f, e.lfn_lba[i])))
			return r;
		f->s[32 * e.lfn_ind[i]] = 0xE5;
		if ((r = escribe_s(f)))
			return r;
	}
	/* una cadena rota o cruzada no se libera: se pierde ese sitio */
	if (sana && (r = libera_cadena(f, e.primero)))
		return r;
	return acaba_bien(f);
}

int fat_escribe_sector(Fat *f, const FatEntrada *e, u32 k, const u8 *b)
{
	u32 lba;
	int r = fat_sector_de(f, e, k, &lba);
	if (r)
		return r;
	f->s_lba = 0xFFFFFFFFu;
	return escribe(f, lba, b);
}
