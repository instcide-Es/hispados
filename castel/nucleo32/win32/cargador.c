/* cargador.c - WIN32.BIN: el cargador de PE. Pone el .EXE donde dice su
 * cabecera (ImageBase: el segmento con base 0x40000000 deja que la 0x400000
 * sea suya) y las DLL donde quepan (reubicadas); resuelve las importaciones
 * con las DLL de verdad (MSVCRT.DLL, COMCTL32.DLL, DDRAW.DLL... de Hispa-486:
 * las mismas) o con las de dentro de WIN32.BIN (KERNEL32, USER32, GDI32,
 * COMDLG32, ADVAPI32, SHELL32), y llama a sus DllMain. Lo que falta tiene un
 * trampolín que, si se llama, lo dice y acaba el programa.
 * Hecho con la especificación pública del formato PE/COFF.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"

Modulo *modulos, *mod_exe;
char ruta_exe[160], carpeta_w32[128];
u32 v_tam_zona(u32 base);

/* las DLL de dentro (cada pieza, su tabla) */
extern const Exp exp_kernel32[], exp_user32[], exp_gdi32[], exp_comdlg32[], exp_advapi32[], exp_shell32[], exp_wsock32[], exp_version[], exp_winspool[], exp_wininet[];
extern const u32 n_kernel32, n_user32, n_gdi32, n_comdlg32, n_advapi32, n_shell32, n_wsock32, n_version, n_winspool, n_wininet;
extern const Ord ord_wsock32[], ord_ws2_32[];      /* (HL) red.c: los números de Winsock */
/* (HL-ANTOLOGÍA) las que pedían SDL2, vgui2 y steamclient del Half-Life 1 de Carlos */
extern const Exp exp_shlwapi[], exp_imm32[], exp_oleaut32[], exp_iphlpapi[], exp_xinput9_1_0[], exp_dwmapi[];
extern const u32 n_shlwapi, n_imm32, n_oleaut32, n_iphlpapi, n_xinput9_1_0, n_dwmapi;
extern const Ord ord_oleaut32[];                   /* pequenas.c: los números de OLEAUT32 */
/* (INSTALA) las que pedía el instalador de Carlos (Inno Setup 5 en Unicode) */
extern const Exp exp_msimg32[], exp_mpr[], exp_shfolder[], exp_riched20[];
extern const u32 n_msimg32, n_mpr, n_shfolder, n_riched20;
static const struct { const char *nombre; const Exp *t; const u32 *n; const Ord *o; } propias[] = {
	{ "KERNEL32.DLL", exp_kernel32, &n_kernel32, 0 },
	{ "USER32.DLL", exp_user32, &n_user32, 0 },
	{ "GDI32.DLL", exp_gdi32, &n_gdi32, 0 },
	{ "COMDLG32.DLL", exp_comdlg32, &n_comdlg32, 0 },
	{ "ADVAPI32.DLL", exp_advapi32, &n_advapi32, 0 },
	{ "SHELL32.DLL", exp_shell32, &n_shell32, 0 },
	{ "WSOCK32.DLL", exp_wsock32, &n_wsock32, ord_wsock32 },
	{ "WS2_32.DLL", exp_wsock32, &n_wsock32, ord_ws2_32 },
	{ "VERSION.DLL", exp_version, &n_version, 0 },
	{ "WINSPOOL.DRV", exp_winspool, &n_winspool, 0 },
	{ "WININET.DLL", exp_wininet, &n_wininet, 0 },       /* (HL) */
	{ "KERNELBASE.DLL", exp_kernel32, &n_kernel32, 0 },
	{ "NTDLL.DLL", exp_kernel32, &n_kernel32, 0 },
	/* (HL-ANTOLOGÍA) */
	{ "SHLWAPI.DLL", exp_shlwapi, &n_shlwapi, 0 },
	{ "IMM32.DLL", exp_imm32, &n_imm32, 0 },
	{ "OLEAUT32.DLL", exp_oleaut32, &n_oleaut32, ord_oleaut32 },
	{ "IPHLPAPI.DLL", exp_iphlpapi, &n_iphlpapi, 0 },
	{ "XINPUT9_1_0.DLL", exp_xinput9_1_0, &n_xinput9_1_0, 0 },
	{ "XINPUT1_3.DLL", exp_xinput9_1_0, &n_xinput9_1_0, 0 },
	{ "XINPUT1_4.DLL", exp_xinput9_1_0, &n_xinput9_1_0, 0 },
	{ "DWMAPI.DLL", exp_dwmapi, &n_dwmapi, 0 },
	/* (INSTALA) */
	{ "MSIMG32.DLL", exp_msimg32, &n_msimg32, 0 },
	{ "MPR.DLL", exp_mpr, &n_mpr, 0 },
	{ "SHFOLDER.DLL", exp_shfolder, &n_shfolder, 0 },
	{ "RICHED20.DLL", exp_riched20, &n_riched20, 0 },     /* (las clases RichEdit son de USER32: rico.c) */
	{ "RICHED32.DLL", exp_riched20, &n_riched20, 0 },
	{ "MSFTEDIT.DLL", exp_riched20, &n_riched20, 0 },
};

/* (HL) el nombre de la función número «n» de una DLL de dentro (0 si no lo tiene) */
static const char *nombre_de_ordinal(const Ord *o, u32 n)
{
	if (!o)
		return 0;
	for (; o->nombre; o++)
		if (o->n == n)
			return o->nombre;
	return 0;
}

/* ---- los que faltan ---- */
#define MAX_FALTAN 256
static struct { char dll[32]; char f[40]; } faltan[MAX_FALTAN];
static int nfaltan;
static u8 *trampolines;
void falta_funcion(const char *dll, const char *f, u32 desde) __attribute__((noreturn));
void diag_falta_importada(const char *quien, const char *dll, const char *f);   /* (JUEGOS) diagnostico.c */
void diag_falta_dll(const char *quien, const char *dll);

/* (JUEGOS) el trampolín de la que falta: con la dirección desde la que se ha llamado */
static void __attribute__((used, regparm(2))) falta_n(u32 i, u32 desde)
{
	falta_funcion(faltan[i].dll, faltan[i].f, desde);
}
__asm__(".text\n falta_comun:\n movl (%esp), %edx\n push %eax\n call falta_n\n");

static void *trampolin(const char *quien, const char *dll, const char *f)
{
	u8 *p;
	u32 i;
	extern u8 falta_comun[];
	if (nfaltan >= MAX_FALTAN) {
		diag_falta_importada(quien, dll, f);
		return (void *)falta_comun;
	}
	if (!trampolines)
		trampolines = m_pedir(MAX_FALTAN * 12);
	i = nfaltan++;
	copia_n(faltan[i].dll, dll, sizeof faltan[i].dll);
	copia_n(faltan[i].f, f, sizeof faltan[i].f);
	p = trampolines + i * 12;
	p[0] = 0xB8;                     /* mov eax, i */
	*(u32 *)(p + 1) = i;
	p[5] = 0xE9;                     /* jmp falta_comun */
	*(u32 *)(p + 6) = (u32)falta_comun - (u32)(p + 10);
	traza("falta %s!%s (trampolín)", dll, f);
	diag_falta_importada(quien, dll, f);       /* (JUEGOS) al registro */
	return p;
}

/* ---- con HISPA32=TRAZA2, cada llamada a las de dentro sale por el puerto
 * serie (TRAZA3: también las de las DLL de fuera) ---- */
static void __attribute__((used)) dice_llamada(const char *n, u32 *pila)
{
	/* (pila: lo de pushad; detrás, la vuelta y los argumentos) */
	aviso_serie("-> %s(%x, %x, %x, %x) desde %x", n, pila[9], pila[10], pila[11], pila[12], pila[8]);
}
static void *espia(const char *nombre, void *f)
{
	u8 *p = m_pedir(32);
	char *n = m_pedir(strlen(nombre) + 1);
	strcpy(n, nombre);
	p[0] = 0x60;                                   /* pushad */
	p[1] = 0x54;                                   /* push esp */
	p[2] = 0x68; *(u32 *)(p + 3) = (u32)n;         /* push nombre */
	p[7] = 0xE8; *(u32 *)(p + 8) = (u32)dice_llamada - (u32)(p + 12);
	p[12] = 0x83; p[13] = 0xC4; p[14] = 0x08;      /* add esp, 8 */
	p[15] = 0x61;                                  /* popad */
	p[16] = 0xE9; *(u32 *)(p + 17) = (u32)f - (u32)(p + 21);
	return p;
}

/* ---- los nombres ---- */
static void nombre_base(const char *r, char *d, u32 cabe)
{
	const char *b = r, *p;
	u32 k;
	for (p = r; *p; p++)
		if (*p == '\\' || *p == '/' || *p == ':')
			b = p + 1;
	for (k = 0; b[k] && k + 1 < cabe; k++)
		d[k] = mayus(b[k]);
	d[k] = 0;
	if (!strchr(d, '.') && k + 4 < cabe)
		strcat(d, ".DLL");
}
static void alias(char *n)
{
	if (!strncmp(n, "API-MS-WIN-CRT-", 15) || !strcmp(n, "VCRUNTIME140.DLL") || !strcmp(n, "UCRTBASE.DLL") || !strcmp(n, "VCRUNTIME140_1.DLL"))
		strcpy(n, "UCRT.DLL");
	else if (!strncmp(n, "API-MS-WIN-", 11))
		strcpy(n, "KERNEL32.DLL");
	else if (!strcmp(n, "MSVCRT40.DLL") || !strcmp(n, "MSVCRT20.DLL") || !strcmp(n, "CRTDLL.DLL"))
		strcpy(n, "MSVCRT.DLL");
	else if (!strcmp(n, "COMCTL32.DLL") || !strcmp(n, "MSVCRT.DLL"))
		;
}

void nombre_dll(const char *r, char *d, u32 cabe)
{
	nombre_base(r, d, cabe);
	alias(d);
}

Modulo *mod_por_nombre(const char *nombre)
{
	char n[32];
	Modulo *m;
	nombre_base(nombre, n, sizeof n);
	alias(n);
	for (m = modulos; m; m = m->sig)
		if (!strcmp(m->nombre, n) && !m->solo_ver)    /* (0.8.28) las de solo mirar, no (como GetModuleHandle en Windows) */
			return m;
	return 0;
}
Modulo *mod_de(HANDLE h)
{
	Modulo *m;
	if (!h)
		return mod_exe;
	for (m = modulos; m; m = m->sig)
		if (m->base == (u32)h)
			return m;
	return 0;
}

/* ---- las exportaciones ---- */
static void *exp_de(Modulo *m, const char *nombre, u32 ordinal, int reenvios);
static int en_imagen(Modulo *m, u32 r, u32 n);
static int texto_en_imagen(Modulo *m, u32 r);
/* (0.8.29) «reenvios»: cuántas veces se ha reenviado ya esta búsqueda */
static void *mod_funcion_n(Modulo *m, const char *nombre, int reenvios)
{
	if (m->solo_ver == 2)          /* (0.8.28) cargada como datos: no tiene funciones */
		return 0;
	if ((u32)nombre < 0x10000)
		return exp_de(m, 0, (u32)nombre, reenvios);
	return exp_de(m, nombre, 0, reenvios);
}
void *mod_funcion(Modulo *m, const char *nombre) { return mod_funcion_n(m, nombre, 0); }
static void *exp_de(Modulo *m, const char *nombre, u32 ordinal, int reenvios)
{
	u32 *dir, *fun, *nom, ed, et, k, r = 0;
	u16 *ord;
	if (!m)
		return 0;
	if (m->propias) {
		if (!nombre)        /* (HL) por número: WSOCK32 y WS2_32 */
			nombre = nombre_de_ordinal(m->ords, ordinal);
		if (!nombre)
			return 0;
		for (k = 0; k < m->nprop; k++)
			if (!strcmp(m->propias[k].nombre, nombre))
				return m->propias[k].f;
		return 0;
	}
	/* (0.8.29, N2) el directorio, el que se apuntó al cargar de la copia de
	 * la cabecera: la de la memoria la pudo pisar una sección en la RVA 0 o
	 * una reubicación (con e_lfanew 0x7FFFFFF0 se leía fuera) */
	ed = m->dir_rva[0];
	et = m->dir_tam[0];
	/* (AUDITORÍA 0.8.28) la tabla de exportaciones de un archivo ajeno,
	 * dentro de su imagen: el directorio, las tres listas (funciones,
	 * nombres y números) y cada nombre acabado en 0 antes del final. Antes
	 * se leía lo que dijera (GetProcAddress de una DLL cargada sin resolver
	 * o de una hecha a mala idea leía fuera de ella) */
	if (!ed || !en_imagen(m, ed, 40))
		return 0;
	dir = (u32 *)(m->base + ed);
	if (dir[5] > m->tam / 4 || dir[6] > m->tam / 4 || !en_imagen(m, dir[7], dir[5] * 4) || !en_imagen(m, dir[8], dir[6] * 4) || !en_imagen(m, dir[9], dir[6] * 2))
		return 0;
	fun = (u32 *)(m->base + dir[7]);
	nom = (u32 *)(m->base + dir[8]);
	ord = (u16 *)(m->base + dir[9]);
	if (nombre) {
		for (k = 0; k < dir[6]; k++)
			if (texto_en_imagen(m, nom[k]) && !strcmp((const char *)(m->base + nom[k]), nombre)) {
				if (ord[k] < dir[5])
					r = fun[ord[k]];
				break;
			}
	} else if (ordinal >= dir[4] && ordinal - dir[4] < dir[5])
		r = fun[ordinal - dir[4]];
	if (!r || r >= m->tam)
		return 0;
	if (r >= ed && r - ed < et) {
		/* reenviada: «OTRA.Funcion». (AUDITORÍA 0.8.28) Como mucho 8 seguidas:
		 * una que se reenvía a sí misma (o en círculo) se llamaba sin fin.
		 * (0.8.29) La cuenta va con la búsqueda (era un «static» de todos:
		 * dos hilos con GetProcAddress a la vez se la cambiaban) */
		char d[48], *p;
		Modulo *o;
		int f;
		if (reenvios >= 8)
			return 0;
		copia_n(d, (const char *)(m->base + r), sizeof d < m->tam - r ? sizeof d : m->tam - r);
		p = strchr(d, '.');
		if (!p)
			return 0;
		*p++ = 0;
		o = mod_cargar(d, &f);
		return o ? mod_funcion_n(o, p, reenvios + 1) : 0;
	}
	return (void *)(m->base + r);
}

/* ---- leer el archivo ---- */
static int leer_en(u32 m, u32 pos, void *d, u32 n)
{
	if (sys_mover(m, (i32)pos, 0) != pos)
		return 0;
	return sys_leer(m, d, n) == n;
}

/* (JUEGOS) la DLL «nombre» buscada como al cargar, pero desde la carpeta
 * «carpeta» (la del programa; «» si no): para WIN32 COMPRUEBA.
 * (HL) Como Windows: un nombre sin carpeta se busca en la carpeta del .EXE
 * que arranca el programa (no en la de la DLL que lo importa: el
 * «valve\cl_dlls\client.dll» de un juego pide VGUI.DLL, que está junto a
 * HL.EXE), luego en la del sistema (\WIN32; AUDITORÍA rel-0828: antes que la
 * de trabajo), luego en la de trabajo y luego en cada carpeta del PATH */
static u32 prueba_en(const char *sitio, const char *nombre, char *ruta)
{
	char c[160];
	u32 l = strlen(sitio);
	if (l && sitio[l - 1] != '\\' && sitio[l - 1] != ':')
		fmt(ruta, 128, "%s\\%s", sitio, nombre);
	else
		fmt(ruta, 128, "%s%s", sitio, nombre);
	a437(c, ruta, sizeof c);
	return sys_abrir(c, 0);
}
u32 WINAPI GetEnvironmentVariableA(const char *n, char *d, u32 cabe);
u32 abrir_dll_desde(const char *carpeta, const char *nombre, char *ruta)
{
	char c[160], camino[400];
	u32 m;
	const char *p;
	if (strchr(nombre, '\\') || strchr(nombre, '/') || strchr(nombre, ':')) {
		/* con su carpeta: tal cual (desde la de trabajo); (JUEGOS) y, si es
		 * relativa y no está ahí, desde la del programa («valve\dlls\hl.dll») */
		char e[160];
		ruta_entera(nombre, e, sizeof e);
		copia_n(ruta, e, 128);
		a437(c, ruta, sizeof c);
		m = sys_abrir(c, 0);
		if (!ES_ERROR(m) || strchr(nombre, ':') || nombre[0] == '\\' || nombre[0] == '/' || !carpeta[0])
			return m;
		fmt(ruta, 128, "%s%s", carpeta, nombre);
		a437(c, ruta, sizeof c);
		return sys_abrir(c, 0);
	}
	/* la carpeta del programa, la del sistema, la de trabajo y el PATH.
	 * (AUDITORÍA rel-0828) La del sistema (\WIN32) ANTES que la de trabajo,
	 * como Windows (SafeDllSearchMode): un programa lanzado desde un USB o un
	 * CD (la carpeta de trabajo, la de un documento) ya no toma de allí una
	 * DLL que se llame como una del sistema */
	if (carpeta[0] && !ES_ERROR(m = prueba_en(carpeta, nombre, ruta)))
		return m;
	if (!ES_ERROR(m = prueba_en(carpeta_w32, nombre, ruta)))
		return m;
	{
		char t[160];
		ruta_entera(nombre, t, sizeof t);    /* (la de trabajo) */
		copia_n(ruta, t, 128);
		a437(c, ruta, sizeof c);
		m = sys_abrir(c, 0);
		if (!ES_ERROR(m))
			return m;
	}
	camino[0] = 0;
	GetEnvironmentVariableA("PATH", camino, sizeof camino);
	for (p = camino; *p;) {
		char d[160];
		u32 k = 0;
		while (*p && *p != ';') {
			if (k + 1 < sizeof d)
				d[k++] = *p;
			p++;
		}
		d[k] = 0;
		if (*p == ';')
			p++;
		if (k && !ES_ERROR(m = prueba_en(d, nombre, ruta)))
			return m;
	}
	return E_NO_HAY;
}
/* (HL) la carpeta del .EXE que arranca el programa («C:\JUEGOS\HL\») */
void carpeta_del_exe(char *t, u32 cabe)
{
	char *p;
	copia_n(t, ruta_exe, cabe);
	p = strrchr(t, '\\');
	if (p)
		p[1] = 0;
	else
		t[0] = 0;
}
static u32 abrir_dll(const char *nombre, char *ruta)
{
	char t[160];
	carpeta_del_exe(t, sizeof t);
	return abrir_dll_desde(t, nombre, ruta);
}

/* (JUEGOS) ¿tiene la DLL de dentro «dll» la función «fn»? 1 sí, -1 no; 0 si
 * «dll» no es de las de dentro. Con fn = 0, solo si es de dentro (1); con
 * dll = 0, si la tiene alguna (como al importar) */
int propia_tiene(const char *dll, const char *fn)
{
	u32 k, q;
	for (k = 0; k < sizeof propias / sizeof propias[0]; k++)
		if (!dll || !strcmp(propias[k].nombre, dll)) {
			if (!fn)
				return 1;
			for (q = 0; q < *propias[k].n; q++)
				if (!strcmp(propias[k].t[q].nombre, fn))
					return 1;
			if (dll)
				return -1;
		}
	return dll ? 0 : -1;
}
/* (HL) ¿tiene la DLL de dentro «dll» la función número «n»? 1 sí, -1 no, 0 no es de dentro */
int propia_tiene_ord(const char *dll, u32 n)
{
	u32 k;
	const char *f;
	for (k = 0; k < sizeof propias / sizeof propias[0]; k++)
		if (!strcmp(propias[k].nombre, dll)) {
			f = nombre_de_ordinal(propias[k].o, n);
			return f && propia_tiene(dll, f) > 0 ? 1 : -1;
		}
	return 0;
}
/* (JUEGOS) el nombre de una DLL como la busca el cargador (con sus alias) */
static void alias(char *n);
void nombre_dll(const char *r, char *d, u32 cabe);

static int importar(Modulo *m, u32 *falta);
static void suelta_deps(Modulo *m);

/* carga un PE (es_exe: el programa). Da el módulo o 0 (y en *falta, por qué:
 * 1 no está, 2 no es un PE de 386, 3 no hay memoria, 4 le falta una DLL).
 * (AUDITORÍA 0.8.26, [1]) solo_ver: 0 lo normal; 1 sin importar ni entrada
 * (DONT_RESOLVE_DLL_REFERENCES); 2 como datos: además sin reubicar */
static Modulo *cargar_pe(const char *nombre, const char *base_nombre, int es_exe, int solo_ver, int *falta)
{
	u8 cab[1024];
	char ruta[128];
	u32 f, pe, nsec, topc, ib, tam, tcab, base, k, delta;
	u32 dir_rva[16] = { 0 }, dir_tam[16] = { 0 };
	Modulo *mo;
	if (es_exe) {
		char c[160];
		copia_n(ruta, nombre, sizeof ruta);
		a437(c, ruta, sizeof c);
		f = sys_abrir(c, 0);
	} else    /* ((JUEGOS) con su carpeta si la lleva: «SUB\\JDLL.DLL») */
		f = abrir_dll(strchr(nombre, '\\') || strchr(nombre, '/') || strchr(nombre, ':') ? nombre : base_nombre, ruta);
	if (ES_ERROR(f)) {
		*falta = 1;
		return 0;
	}
	if (!leer_en(f, 0, cab, sizeof cab) || cab[0] != 'M' || cab[1] != 'Z')
		goto no_pe;
	pe = *(u32 *)(cab + 0x3C);
	if (pe > sizeof cab - 248 || memcmp(cab + pe, "PE\0\0", 4) || *(u16 *)(cab + pe + 4) != 0x14C || *(u16 *)(cab + pe + 24) != 0x10B)
		goto no_pe;
	nsec = *(u16 *)(cab + pe + 6);
	topc = *(u16 *)(cab + pe + 20);
	ib = *(u32 *)(cab + pe + 24 + 28);
	tam = *(u32 *)(cab + pe + 24 + 56);
	tcab = *(u32 *)(cab + pe + 24 + 60);
	if (pe + 24 + topc + nsec * 40 > sizeof cab)
		goto no_pe;
	/* (AUDITORÍA rel-0828, C1) las cabeceras de un archivo AJENO, acotadas:
	 * el opcional con sus directorios hasta el de reubicaciones (el 5), una
	 * imagen de 4 K a 1 G, y la entrada dentro de ella */
	if (topc < 96 + 6 * 8 || tam < 0x1000 || tam > 0x40000000u || *(u32 *)(cab + pe + 24 + 16) >= tam)
		goto no_pe;
	/* (0.8.29, N2) los directorios, de la copia (cab) y una vez: los que
	 * dice NumberOfRvaAndSizes y caben en el opcional; cada uno dentro de la
	 * imagen (si empieza fuera, ninguno; si se pasa, recortado) */
	{
		u32 nd = *(u32 *)(cab + pe + 24 + 92), i;
		if (nd > (topc - 96) / 8)
			nd = (topc - 96) / 8;
		if (nd > 16)
			nd = 16;
		for (i = 0; i < nd; i++) {
			u32 r = *(u32 *)(cab + pe + 24 + 96 + i * 8), t = *(u32 *)(cab + pe + 24 + 96 + i * 8 + 4);
			if (r && r < tam) {
				dir_rva[i] = r;
				dir_tam[i] = t < tam - r ? t : tam - r;
			}
		}
	}
	base = v_reservar(ib, tam, 1);
	if (!base) {
		/* donde quepa, si se puede reubicar */
		u32 rel = dir_rva[5];
		/* ((JUEGOS) sin .reloc pero sin la marca de «quitados», como
		 * Windows: se puede poner en otro sitio, no hay nada que cambiar) */
		if (solo_ver != 2 && ((!rel && es_exe) || (*(u16 *)(cab + pe + 22) & 1))) {
			aviso_serie("%s no cabe en 0x%x y no se puede reubicar", ruta, ib);
			*falta = 3;
			sys_cerrar(f);
			return 0;
		}
		base = v_reservar(es_exe ? 0 : 0, tam, 1);
		if (!base) {
			*falta = 3;
			sys_cerrar(f);
			return 0;
		}
	}
	/* las cabeceras y las secciones */
	if (!tcab || tcab > tam)
		tcab = 0x400;
	if (tcab > 4096)
		tcab = 4096;
	if (!leer_en(f, 0, (void *)base, tcab))
		goto mal;
	for (k = 0; k < nsec; k++) {
		u8 *s = cab + pe + 24 + topc + k * 40;
		u32 va = *(u32 *)(s + 12), traw = *(u32 *)(s + 16), praw = *(u32 *)(s + 20), vt = *(u32 *)(s + 8);
		if (vt && traw > vt)
			traw = vt;
		/* (0.8.29, N2) ninguna sección pisa la cabecera (Windows no carga
		 * una así): lo que caiga por debajo de SizeOfHeaders no se pone */
		if (va < tcab) {
			u32 salta = tcab - va;
			if (traw <= salta || praw > 0xFFFFFFFFu - salta)
				traw = 0;
			else {
				traw -= salta;
				praw += salta;
				va = tcab;
			}
		}
		/* (AUDITORÍA rel-0828, C1) sin que «va + traw» dé la vuelta: con
		 * VirtualAddress 0xFFFFFFF0 se escribía delante de la imagen */
		if (va >= tam)
			traw = 0;
		else if (traw > tam - va)
			traw = tam - va;
		if (traw && !leer_en(f, praw, (void *)(base + va), traw))
			goto mal;
	}
	sys_cerrar(f);
	mo = m_cero(sizeof *mo);
	if (!mo) {
		v_soltar(base, 0);
		*falta = 3;
		return 0;
	}
	copia_n(mo->nombre, base_nombre, sizeof mo->nombre);
	copia_n(mo->ruta, ruta, sizeof mo->ruta);
	mo->base = base;
	mo->tam = tam;
	mo->es_exe = es_exe;
	mo->refs = 1;
	mo->solo_ver = solo_ver;
	memcpy(mo->dir_rva, dir_rva, sizeof dir_rva);
	memcpy(mo->dir_tam, dir_tam, sizeof dir_tam);
	mo->tcab = tcab;
	mo->subsistema = *(u16 *)(cab + pe + 24 + 68);
	mo->ver_subsistema = (u32)*(u16 *)(cab + pe + 24 + 48) << 16 | *(u16 *)(cab + pe + 24 + 50);
	mo->pila_reserva = *(u32 *)(cab + pe + 24 + 72);
	/* (AUDITORÍA rel-0828, C3) la entrada, los recursos y las reubicaciones,
	 * de la copia de la cabecera (cab): la de la memoria la puede haber
	 * pisado una sección (con VirtualAddress 0) y decir otra cosa */
	{
		u8 *pc = cab + pe;
		/* (0.8.28) una que se carga solo para mirarla no tiene entrada: ni
		 * DllMain ni, si es un .EXE, su punto de entrada. (AUDITORÍA rel-0828,
		 * C4) Un .EXE cargado con LoadLibrary (sin la marca de DLL, 0x2000)
		 * tampoco: su entrada no es una DllMain (programas viejos cargan así
		 * otro .EXE para sus iconos) */
		mo->entrada = !solo_ver && *(u32 *)(pc + 24 + 16) && (es_exe || (*(u16 *)(pc + 22) & 0x2000)) ? base + *(u32 *)(pc + 24 + 16) : 0;
	/* (AUDITORÍA 0.8.26, [2]) los recursos, dentro de la imagen: lo que la
	 * cabecera diga de más se recorta (los de repack.c miden con rsrc_tam) */
	if (dir_rva[2]) {
		mo->rsrc = base + dir_rva[2];
		mo->rsrc_tam = dir_tam[2];
	}
	/* los reubicados (como datos, no: nadie va a ejecutar nada de ahí) */
	delta = base - ib;
	if (delta && solo_ver != 2) {
		u32 rel = dir_rva[5], rt = dir_tam[5], o = 0;
		/* (el ImageBase de la cabecera en memoria, si está en ella) */
		if (pe + 24 + 32 <= tcab)
			*(u32 *)(base + pe + 24 + 28) = base;
		/* (AUDITORÍA rel-0828, C2) todo dentro de la imagen: la tabla (ya
		 * recortada al apuntar los directorios), cada bloque dentro de la
		 * tabla y cada sitio que se cambia (pg + desplazamiento + 4) dentro
		 * de tam. (0.8.29, N2) Y nunca en la cabecera (por debajo de
		 * SizeOfHeaders): una reubicación 0x303C en la página 0 cambiaba
		 * e_lfanew y lo que se leyera luego de ella iba fuera */
		while (rel && o + 8 <= rt) {
			u32 pg = *(u32 *)(base + rel + o), n = *(u32 *)(base + rel + o + 4), j;
			if (n < 8 || n > rt - o)
				break;
			for (j = 8; j + 2 <= n; j += 2) {
				u16 e = *(u16 *)(base + rel + o + j);
				if ((e >> 12) == 3 && pg < tam && (e & 0xFFF) + 4 <= tam - pg && pg + (e & 0xFFF) >= tcab)
					*(u32 *)(base + pg + (e & 0xFFF)) += delta;
			}
			o += n;
		}
	}
	}
	mo->sig = modulos;
	modulos = mo;
	if (es_exe)
		mod_exe = mo;
	traza("cargado %s en 0x%x (%u octetos)%s", mo->ruta, base, tam, solo_ver == 2 ? " como datos" : solo_ver ? " sin resolver" : "");
	if (!solo_ver) {
		u32 fl = 0;
		if (!importar(mo, &fl)) {
			*falta = 4;
			/* ((0.8.28) una DLL a la que le falta otra no se queda a medias:
			 * se sueltan las que sí había cargado y ella) */
			if (!es_exe) {
				Modulo **p;
				for (p = &modulos; *p; p = &(*p)->sig)
					if (*p == mo) {
						*p = mo->sig;
						break;
					}
				suelta_deps(mo);
				if (--mo->refs <= 0) {
					v_soltar(mo->base, 0);
					m_soltar(mo);
				}
			}
			return 0;
		}
	}
	return mo;
no_pe:
	sys_cerrar(f);
	*falta = 2;
	return 0;
mal:
	sys_cerrar(f);
	v_soltar(base, 0);
	*falta = 2;
	return 0;
}

/* (AUDITORÍA rel-0828, C1) ¿caben n octetos en la RVA r de la imagen? ¿y un
 * texto acabado en 0? (las cabeceras de un archivo ajeno, acotadas) */
void error_carga(const char *);
int mod_cabe(const Modulo *m, u32 r, u32 n) { return m && !m->propias && r < m->tam && n <= m->tam - r; }
int mod_texto(const Modulo *m, u32 r)
{
	const char *t;
	u32 k;
	if (!mod_cabe(m, r, 1))
		return 0;
	t = (const char *)(m->base + r);
	for (k = 0; k < m->tam - r; k++)
		if (!t[k])
			return 1;
	return 0;
}
/* (0.8.29, N2) el TLS de la imagen (directorio 9, de la copia de la
 * cabecera): sus direcciones (VA, ya reubicadas) dentro de ella. Antes se
 * leía de la cabecera en memoria y se usaba lo que dijera: «n + d[4] + 16»
 * podía dar la vuelta y pedir 16 octetos para copiar 4 GB */
#define TLS_CERO_MAX (64u << 20)
int mod_tls(const Modulo *m, TlsImagen *t)
{
	u32 r, b, *d;
	memset(t, 0, sizeof *t);
	if (!m || m->propias || !(r = m->dir_rva[9]) || !mod_cabe(m, r, 24))
		return 0;
	b = m->base;
	d = (u32 *)(b + r);
	if (d[0] || d[1]) {
		if (d[0] < b || d[1] < d[0] || !mod_cabe(m, d[0] - b, d[1] - d[0]))
			return 0;
		t->datos = d[0];
		t->n = d[1] - d[0];
	}
	if (d[4] > TLS_CERO_MAX)
		return 0;
	t->cero = d[4];
	t->indice = d[2] >= b && mod_cabe(m, d[2] - b, 4) ? d[2] : 0;
	t->llamadas = d[3] >= b && mod_cabe(m, d[3] - b, 4) ? d[3] : 0;
	return 1;
}
/* (0.8.29) ¿importa «m» la función «fn» (por nombre) de «dll»? Todo dentro
 * de la imagen (instala.c: lo leía de la cabecera en memoria y sin topes) */
int mod_importa(const Modulo *m, const char *dll, const char *fn)
{
	u32 d, b, il, v, k;
	if (!m || m->propias || !m->dir_rva[1])
		return 0;
	b = m->base;
	for (d = m->dir_rva[1]; mod_cabe(m, d, 20) && *(u32 *)(b + d + 12); d += 20) {
		const u32 *e = (const u32 *)(b + d);
		const char *n = (const char *)(b + e[3]);
		if (!mod_texto(m, e[3]))
			continue;
		for (k = 0; n[k] && dll[k] && mayus((u8)n[k]) == mayus((u8)dll[k]); k++)
			;
		if (n[k] || dll[k])
			continue;
		for (il = e[0] ? e[0] : e[4]; mod_cabe(m, il, 4) && (v = *(u32 *)(b + il)); il += 4)
			if (!(v & 0x80000000u) && v <= 0xFFFFFFFDu && mod_texto(m, v + 2) && !strcmp((const char *)(b + v + 2), fn))
				return 1;
	}
	return 0;
}
static int en_imagen(Modulo *m, u32 r, u32 n) { return mod_cabe(m, r, n); }
static int texto_en_imagen(Modulo *m, u32 r) { return mod_texto(m, r); }
static int importar(Modulo *m, u32 *fl)
{
	/* (0.8.29, N2) el directorio, el apuntado al cargar (de la copia de la
	 * cabecera, no de la memoria: con e_lfanew pisado se leía fuera) */
	u32 id = m->dir_rva[1], d;
	(void)fl;
	if (!id)
		return 1;
	for (d = m->base + id; en_imagen(m, d - m->base, 20) && *(u32 *)(d + 12); d += 20) {
		const char *dll = (const char *)(m->base + *(u32 *)(d + 12));
		u32 *ilt = (u32 *)(m->base + (*(u32 *)d ? *(u32 *)d : *(u32 *)(d + 16)));
		u32 *iat = (u32 *)(m->base + *(u32 *)(d + 16));
		int f = 0;
		Modulo *o;
		if (!texto_en_imagen(m, *(u32 *)(d + 12)) || !en_imagen(m, (u32)ilt - m->base, 4) || !en_imagen(m, (u32)iat - m->base, 4)) {
			error_carga("Las importaciones de este programa están mal hechas (se salen de su imagen).");
			return 0;
		}
		o = mod_cargar(dll, &f);
		if (o) {
			/* ([6]) apuntada: se suelta con ella */
			Modulo **nd = m_pedir((m->ndeps + 1) * sizeof *nd);
			if (nd) {
				if (m->ndeps)
					memcpy(nd, m->deps, m->ndeps * sizeof *nd);
				m_soltar(m->deps);
				m->deps = nd;
				m->deps[m->ndeps++] = o;
			}
		}
		if (!o) {
			char t[200];
			if (f == 5)       /* (REPACK) */
				fmt(t, sizeof t, "No se ha podido iniciar %s (su DllMain ha fallado), que necesita %s.", dll, m->nombre);
			else
				fmt(t, sizeof t, "No se encuentra %s, que necesita %s.", dll, m->nombre);
			diag_falta_dll(m->nombre, dll);     /* (JUEGOS) */
			extern void error_carga(const char *);
			error_carga(t);
			return 0;
		}
		for (; en_imagen(m, (u32)ilt - m->base, 4) && en_imagen(m, (u32)iat - m->base, 4) && *ilt; ilt++, iat++) {
			void *p;
			const char *fn;
			char num[12];
			if (*ilt & 0x80000000u) {
				p = mod_funcion(o, (const char *)(*ilt & 0xFFFF));
				fmt(num, sizeof num, "#%u", *ilt & 0xFFFF);
				fn = num;
			} else {
				if (*ilt > 0xFFFFFFFDu || !texto_en_imagen(m, *ilt + 2))
					break;
				fn = (const char *)(m->base + *ilt + 2);
				p = mod_funcion(o, fn);
			}
			if (!p && o->propias) {
				/* (por si está en otra de las de dentro) */
				u32 j, q;
				for (j = 0; !p && j < sizeof propias / sizeof propias[0]; j++)
					for (q = 0; q < *propias[j].n; q++)
						if (!strcmp(propias[j].t[q].nombre, fn)) {
							p = propias[j].t[q].f;
							traza("%s está en %s, no en %s", fn, propias[j].nombre, o->nombre);
							break;
						}
			}
			if (!p)
				p = trampolin(m->nombre, o->nombre, fn);
			else if (traza_si >= 2 && (o->propias || traza_si >= 3))
				p = espia(fn, p);
			*iat = (u32)p;
		}
	}
	return 1;
}

/* (REPACK) da 0 si la DllMain ha dicho FALSE o se le ha escapado una
 * excepción (y lo apunta en WIN32.LOG); 1 si no */
static int dllmain_x(Modulo *m, u32 por_que, u32 *hubo_exc)
{
	u32 exc[2] = { 0, 0 }, r;
	if (m->es_exe || m->propias || !m->entrada)
		return 1;
	traza("DllMain de %s (%u)", m->nombre, por_que);
	r = seh_llama_dllmain((void *)m->entrada, (HANDLE)m->base, por_que, 0, exc);
	if (r == DLLMAIN_EXCEPCION && exc[0]) {
		void diag_apunta(const char *f, ...);
		void diag_donde(u32 dir, char *d, u32 cabe);
		char d[48];
		diag_donde(exc[1], d, sizeof d);
		diag_apunta("la DllMain de %s (%u) ha fallado: excepción 0x%08x en %s", m->nombre, por_que, exc[0], d);
		if (hubo_exc)
			*hubo_exc = 1;
		return 0;
	}
	if (por_que == 1 && !r) {
		void diag_apunta(const char *f, ...);
		diag_apunta("la DllMain de %s ha dicho que no (FALSE): no se carga", m->nombre);
		return 0;
	}
	return 1;
}
static int dllmain(Modulo *m, u32 por_que) { return dllmain_x(m, por_que, 0); }

/* (0.8.28) las DLL que ha cargado «m» al importar, soltadas (una vez) */
static void suelta_deps(Modulo *m)
{
	Modulo **d = m->deps;
	u32 n = m->ndeps, k;
	m->deps = 0;
	m->ndeps = 0;
	for (k = 0; k < n; k++)
		mod_soltar(d[k]);
	m_soltar(d);
}

/* carga la DLL «nombre» (o da la que ya está, con una cuenta más) */
Modulo *mod_cargar(const char *nombre, int *falta) { return mod_cargar_ex(nombre, 0, falta); }
/* (AUDITORÍA 0.8.26, [1]) con las banderas de LoadLibraryEx: con
 * LOAD_LIBRARY_AS_DATAFILE (2), _EXCLUSIVE (0x40) o AS_IMAGE_RESOURCE (0x20),
 * como datos (ni importa, ni reubica, ni DllMain, ni punto de entrada); con
 * DONT_RESOLVE_DLL_REFERENCES (1), reubicada pero sin importar ni DllMain.
 * Antes se tiraban: abrir un .EXE ajeno para leer su icono o su versión
 * ejecutaba su código (su entrada como si fuera una DllMain) */
Modulo *mod_cargar_ex(const char *nombre, u32 banderas, int *falta)
{
	char n[32];
	Modulo *m;
	u32 k;
	int solo_ver = banderas & 0x62 ? 2 : banderas & 1 ? 1 : 0;
	nombre_base(nombre, n, sizeof n);
	alias(n);
	/* la que ya está: una normal vale para todo (como en Windows); una de
	 * solo mirar, solo para otra de solo mirar igual */
	for (m = modulos; m; m = m->sig)
		if (!strcmp(m->nombre, n) && (!m->solo_ver || m->solo_ver == solo_ver)) {
			m->refs++;
			return m;
		}
	for (k = 0; k < sizeof propias / sizeof propias[0]; k++)
		if (!strcmp(propias[k].nombre, n)) {
			m = m_cero(sizeof *m);
			copia_n(m->nombre, n, sizeof m->nombre);
			fmt(m->ruta, sizeof m->ruta, "%s%s", carpeta_w32, n);
			m->propias = propias[k].t;
			m->nprop = *propias[k].n;
			m->ords = propias[k].o;          /* (HL) */
			/* una cabecera de mentira, para que tenga dirección (HMODULE) */
			m->base = (u32)m_cero(256);
			((u8 *)m->base)[0] = 'M';
			((u8 *)m->base)[1] = 'Z';
			m->refs = 1;
			m->sig = modulos;
			modulos = m;
			return m;
		}
	m = cargar_pe(nombre, n, 0, solo_ver, falta);
	if (m && !solo_ver && !m->iniciada) {
		m->iniciada = 1;
		u32 exc_antes = 0;
		if (!dllmain_x(m, 1, &exc_antes)) {
			/* (REPACK) como Windows: si su DllMain dice FALSE (o falla), la
			 * DLL no se queda (LoadLibrary da NULL, ERROR_DLL_INIT_FAILED);
			 * con FALSE, antes se le dice DLL_PROCESS_DETACH.
			 * (AUDITORÍA 0.8.26, [6]) Sale de la lista y suelta las que
			 * cargó al importar; pero si alguien tiene otra cuenta de ella
			 * (se cargó a sí misma en su DllMain, una importación circular)
			 * se queda hasta que la suelte, y la imagen NO se quita de la
			 * memoria: hilos, clases de ventana o funciones que haya dejado
			 * apuntando ahí durante su DllMain no caen en memoria soltada */
			Modulo **p;
			if (!exc_antes)
				dllmain(m, 0);
			m->iniciada = 0;
			m->entrada = 0;
			for (p = &modulos; *p; p = &(*p)->sig)
				if (*p == m) {
					*p = m->sig;
					break;
				}
			m->sig = 0;
			suelta_deps(m);
			m->imagen_fija = 1;      /* (la imagen se queda; mod_soltar no la quita) */
			if (--m->refs <= 0)
				m_soltar(m);
			*falta = 5;
			return 0;
		}
	}
	return m;
}

/* el programa */
Modulo *cargar_exe(const char *ruta, int *falta)
{
	char n[32];
	nombre_base(ruta, n, sizeof n);
	return cargar_pe(ruta, n, 1, 0, falta);
}

void mod_soltar(Modulo *m)
{
	Modulo **p;
	if (!m || m->es_exe || --m->refs > 0)
		return;
	if (!m->propias) {
		if (m->iniciada) {
			m->iniciada = 0;
			dllmain(m, 0);
		}
	}
	for (p = &modulos; *p; p = &(*p)->sig)
		if (*p == m) {
			*p = m->sig;
			break;
		}
	suelta_deps(m);                  /* (0.8.28) y las que cargó ella */
	if (!m->propias && !m->imagen_fija)
		v_soltar(m->base, 0);
	m_soltar(m);
}

/* (AUDITORÍA 0.8.26, [6]) las DLL de ahora, cada una con una cuenta más,
 * para llamar a sus DllMain sin recorrer la lista mientras tanto (una
 * DllMain puede soltarse a sí misma o a otra con FreeLibrary). Da cuántas
 * (y en *v la lista, que se suelta con mods_suelta) */
u32 mods_toma(Modulo ***v)
{
	Modulo *m, **l;
	u32 n = 0;
	for (m = modulos; m; m = m->sig)
		n++;
	*v = l = m_pedir((n ? n : 1) * sizeof *l);
	if (!l)
		return 0;
	n = 0;
	for (m = modulos; m; m = m->sig) {
		m->refs++;
		l[n++] = m;
	}
	return n;
}
void mods_suelta(Modulo **v, u32 n)
{
	u32 k;
	for (k = 0; k < n; k++)
		mod_soltar(v[k]);
	m_soltar(v);
}

void mods_acabar(void)
{
	Modulo **v;
	u32 n = mods_toma(&v), k;
	for (k = 0; k < n; k++)
		if (!v[k]->es_exe && !v[k]->propias && v[k]->iniciada) {
			v[k]->iniciada = 0;
			dllmain(v[k], 0);
		}
	if (v) {
		/* (al acabar el programa no se sueltan: solo se devuelve la cuenta) */
		for (k = 0; k < n; k++)
			v[k]->refs--;
		m_soltar(v);
	}
}
