/* principal.c - WIN32.BIN: el arranque. El núcleo lo lanza con «U:\RUTA\
 * PROG.EXE resto» cuando se pide un programa que empieza por «MZ»
 * (usuario.cas). Prepara la TEB y la PEB (FS), el entorno y la línea de
 * órdenes, carga el .EXE (cargador.c) con sus DLL, le pone su pila y salta a
 * su entrada; si vuelve, acaba con lo que devuelva (ExitProcess).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#include "../hispac/letra_sistema.h"    /* (0.8.29) la letra del sistema, la 43: hl_letra_sistema() */
#include "../escudo/gancho_win32.h"	/* (ESCUDO) */

static char ruta_437[160];		/* (ESCUDO) la ruta tal cual llega (en la 437) */

extern char linea_ordenes[700];
void prepara_entorno(void);
void prepara_objs(void);
Modulo *cargar_exe(const char *ruta, int *falta);
void WINAPI ExitProcess(u32 c);
u32 WINAPI GetEnvironmentVariableA(const char *n, char *d, u32 cabe);
void (*al_salir_user)(void);
int es_ventanas;                 /* el programa es de ventanas (subsistema 2) */
void mensaje_fatal(const char *t);   /* user32.c: un cuadro (o la consola) */

void prepara_carpeta_usuario(void);   /* (JUEGOS) diagnostico.c */
void diag_apunta(const char *f, ...);
void diag_nota(const char *f, ...);
void diag_donde(u32 dir, char *d, u32 cabe);
const char *diag_ruta_log(void);
int comprueba(const char *args);

/* la carpeta de las DLL: \WIN32 de la unidad del sistema, o su \HISPA\WIN32 */
static void busca_carpeta(void)
{
	char l, c[40];
	Entrada e;
	/* (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1, N3) la de la 43 por la
	 * función de todos (hispac/letra_sistema.h); antes, aquí, miraba solo 8
	 * fichas y, si no la encontraba, ponía «C»: el disco de dentro de un
	 * portátil ajeno (o una memoria) hacía de sistema. Sin unidad del
	 * sistema, «?»: no se abre nada de ella */
	l = hl_letra_sistema();
	fmt(c, sizeof c, "%c:\\WIN32", l);
	if (entrada_de(c, &e, 0) && (e.atributos & 0x10)) {
		fmt(carpeta_w32, sizeof carpeta_w32, "%c:\\WIN32\\", l);
		return;
	}
	fmt(c, sizeof c, "%c:\\HISPA\\WIN32", l);
	if (entrada_de(c, &e, 0) && (e.atributos & 0x10)) {
		fmt(carpeta_w32, sizeof carpeta_w32, "%c:\\HISPA\\WIN32\\", l);
		return;
	}
	/* la de la unidad del programa (el CD sin instalar: el sistema es M:, en
	   memoria, y \WIN32 está en el CD) */
	if (ruta_exe[0] && ruta_exe[1] == ':' && ruta_exe[0] != l) {
		fmt(c, sizeof c, "%c:\\WIN32", ruta_exe[0]);
		if (entrada_de(c, &e, 0) && (e.atributos & 0x10)) {
			fmt(carpeta_w32, sizeof carpeta_w32, "%c:\\WIN32\\", ruta_exe[0]);
			return;
		}
	}
	/* sin carpeta: al lado del programa */
	copia_n(carpeta_w32, ruta_exe, sizeof carpeta_w32);
	{
		char *p = strrchr(carpeta_w32, '\\');
		if (p)
			p[1] = 0;
	}
}

/* (HL) el aviso de lo que falta, con el botón «Comprobar compatibilidad» si
 * está el Asistente de compatibilidad (\COMPAT.BIN de la unidad del sistema,
 * o su \HISPA\COMPAT.BIN): lo lanza con «/FALLO <ruta del .EXE>» */
extern const char *msg_boton_extra;
i32 WINAPI MessageBoxA(HWND padre, const char *texto, const char *titulo, u32 tipo);
static void aviso_con_compat(const char *t)
{
	char c[64], c4[64];
	static const char *sitios[] = { "%c:\\COMPAT.BIN", "%c:\\HISPA\\COMPAT.BIN" };
	u32 k, m;
	c[0] = 0;
	for (k = 0; k < 2; k++) {
		fmt(c, sizeof c, sitios[k], hl_letra_sistema());
		a437(c4, c, sizeof c4);
		m = sys_abrir(c4, 0);
		if (!ES_ERROR(m)) {
			sys_cerrar(m);
			break;
		}
		c[0] = 0;
	}
	if (!c[0] || !es_ventanas || sys_dato(13) != 1) {
		mensaje_fatal(t);
		if (c[0])
			aviso_serie("(para mirar qué le falta: %s /FALLO %s)", c, ruta_exe);
		return;
	}
	aviso_serie("%s", t);
	msg_boton_extra = "Comprobar compatibilidad";
	if (MessageBoxA(0, t, "Hispa-Pentium", 0x10) == 8) {
		char r4[200];
		a437(r4, ruta_exe, sizeof r4);
		traza("WIN32: lanzo %s /FALLO %s", c, ruta_exe);
		{
			char a[220];
			/* (0.8.19) entre comillas: «D:\\Juegos\\Half-Life 1 Anthology\\hl.exe»
			 * llegaba cortada en el primer espacio */
			fmt(a, sizeof a, "/FALLO \"%s\"", r4);
			sys_lanzar(c4, a, 1);
		}
	}
}
void error_carga(const char *t)
{
	aviso_con_compat(t);
}

/* (JUEGOS) el programa llama a una función que aún no hay: se dice cuál
 * (DLL!función, y desde dónde), se apunta y se acaba */
void falta_funcion(const char *dll, const char *f, u32 desde)
{
	char t[400], d[48];
	diag_donde(desde, d, sizeof d);
	diag_apunta("LLAMA A UNA QUE FALTA: %s!%s (desde %s); se acaba", dll, f, d);
	fmt(t, sizeof t, "Falta la función %s!%s\n\n%s la ha llamado (desde %s) y Hispa-Pentium aún no la tiene: el programa tiene que acabar.\n\n"
	    "Queda apuntado en %s. Mándenos una foto de este aviso.", dll, f, mod_exe ? mod_exe->nombre : "El programa", d, diag_ruta_log());
	aviso_con_compat(t);
	w32_salir_por("ha llamado a una función que falta", 255, 0);
}

static void prepara_teb(u32 pila_tope, u32 pila_fondo)
{
	u32 *teb = (u32 *)TEB_DIR, *peb = (u32 *)PEB_DIR;
	memset(teb, 0, 0x1000);
	memset(peb, 0, 0x1000);
	teb[0] = 0xFFFFFFFF;             /* la cadena de SEH, vacía */
	teb[1] = pila_tope;
	teb[2] = pila_fondo;
	teb[0x18 / 4] = TEB_DIR;
	teb[0x20 / 4] = sys_tarea();
	teb[0x24 / 4] = sys_tarea();
	teb[0x2C / 4] = TEB_DIR + 0xF80;   /* las TLS de las imágenes (ThreadLocalStoragePointer) */
	teb[0x30 / 4] = PEB_DIR;
	peb[8 / 4] = mod_exe ? mod_exe->base : 0x400000;
	peb[0x18 / 4] = 0x00150000;      /* el montón del proceso */
	peb[0xA4 / 4] = 4;               /* OSMajorVersion */
	peb[0xA8 / 4] = 10;
	peb[0xB0 / 4] = 1;               /* (Windows 9x) */
}

/* lo de TLS de la imagen (.tls, __declspec(thread)): sus datos, para el
 * hilo de la TEB «teb» (cada hilo, los suyos: (JUEGOS) hilos.c) y, con
 * «llama» (1 al empezar el proceso, 2 un hilo), sus funciones */
void tls_de_imagen(u32 teb, int llama)
{
	Modulo *m = mod_exe;
	TlsImagen t;
	u8 *bloque;
	/* (0.8.29, N2) el directorio, el que apuntó el cargador de la copia de
	 * la cabecera, y cada dirección dentro de la imagen (mod_tls): antes se
	 * leía de la cabecera en memoria y «n + d[4] + 16» podía dar la vuelta */
	if (!m || !mod_tls(m, &t))
		return;
	if (!llama || llama == 1) {
		bloque = m_cero(t.n + t.cero + 16);
		if (!bloque)
			return;
		if (t.n)
			memcpy(bloque, (void *)t.datos, t.n);
		((u32 *)(teb + 0xF80))[0] = (u32)bloque;
		if (t.indice)
			*(u32 *)t.indice = 0;
	}
	if (llama && t.llamadas) {
		typedef void (WINAPI *TLSF)(void *, u32, void *);
		TLSF *f;
		for (f = (TLSF *)t.llamadas; mod_cabe(m, (u32)f - m->base, 4) && *f; f++)
			(*f)((void *)m->base, (u32)llama, 0);
	}
}
static void prepara_tls(Modulo *m) { (void)m; tls_de_imagen(TEB_DIR, 1); }

static u32 entrada_exe;
/* (0.8.30, HL) la entrada del .EXE ha vuelto (sin ExitProcess): se acaba con
 * lo que ha devuelto, como Windows, y se dice */
void __attribute__((used, noreturn)) fin_de_entrada(u32 c)
{
	w32_salir_por("su entrada ha vuelto (return de main/WinMain)", c, 0);
}
static u32 __attribute__((used)) llama_entrada(void)
{
	typedef u32 (*ENT)(void);
	return ((ENT)entrada_exe)();
}

/* (entrada.asm) */
int w32_principal(void)
{
	char args[600], *p;   /* (INSTALA) eran 400 */
	u32 n, pila, tam_pila, ficha_espera = 0;
	int falta = 0;
	__asm__ volatile("fninit");
	sc(183, 9, 0, 0);                   /* (JUEGOS) sin las primeras 64 K: el puntero nulo falla */
	/* la TEB y la PEB, ya: FS apunta ahí */
	if (!v_reservar(TEB_DIR, 0x2000, 1)) {
		sys_serie("[w32] no hay memoria para la TEB\n");
		sys_salir(255);
	}
	prepara_teb(0, 0);
	hilos_prepara(TEB_DIR, 0);          /* (JUEGOS) la TEB al núcleo (FS de cada hilo) y los hilos */
	{
		void seh_prepara(void);
		seh_prepara();              /* (JUEGOS) las excepciones del procesador, a seh.c */
	}
	prepara_objs();
	{
		void k32_hora_inicio(void);
		k32_hora_inicio();              /* (HL-ANTOLOGÍA) GetProcessTimes */
	}
	n = sys_argumentos(args, sizeof args);
	if (ES_ERROR(n) || !n || !args[0]) {
		static const char t[] = "WIN32: corre los programas de Windows de 32 bits (lo lanza el sistema solo).\n";
		sys_escribir(t, sizeof t - 1);
		sys_salir(1);
	}
	/* (JUEGOS) «WIN32 COMPRUEBA programa.exe...»: mirar sin ejecutar */
	if (!strnicmp_(args, "COMPRUEBA", 9) && (args[9] == ' ' || !args[9])) {
		char resto[400];
		busca_carpeta();
		prepara_carpeta_usuario();
		prepara_entorno();              /* (AUDITORÍA 0.8.25, B4) tras la carpeta del usuario: TEMP va en ella */
		a1252(resto, args + 9, sizeof resto);
		sys_salir(comprueba(resto));
	}
	/* «U:\RUTA\PROG.EXE resto»: la ruta, en la 1252 */
	p = args;
	{
		char r[160];
		u32 k = 0;
		/* (NOMBRES-LARGOS, 0.8.19) una ruta con espacios llega entre
		 * comillas («"D:\Mis juegos\X.EXE" resto»): el núcleo las pone */
		if (*p == '"') {
			p++;
			while (*p && *p != '"' && k + 1 < sizeof r)
				r[k++] = *p++;
			if (*p == '"')
				p++;
		} else {
			while (*p && *p != ' ' && k + 1 < sizeof r)
				r[k++] = *p++;
		}
		r[k] = 0;
		a1252(ruta_exe, r, sizeof ruta_exe);
		memcpy(ruta_437, r, k + 1);	/* (ESCUDO) */
		if (*p == ' ')
			p++;
	}
	{
		u32 proceso_ficha_de_args(char *p);
		ficha_espera = proceso_ficha_de_args(p);   /* (HL-ANTOLOGÍA) CREATE_SUSPENDED */
	}
	{
		char resto[600];
		a1252(resto, p, sizeof resto);
		if (strchr(ruta_exe, ' '))
			fmt(linea_ordenes, sizeof linea_ordenes, "\"%s\"%s%s", ruta_exe, resto[0] ? " " : "", resto);
		else
			fmt(linea_ordenes, sizeof linea_ordenes, "%s%s%s", ruta_exe, resto[0] ? " " : "", resto);
	}
	busca_carpeta();
	prepara_carpeta_usuario();          /* (JUEGOS) \USUARIOS\<usuario>: el registro de WIN32 */
	prepara_entorno();                  /* (AUDITORÍA 0.8.25, B4) tras la carpeta del usuario: TEMP va en ella */
	{
		char t[16];
		if (GetEnvironmentVariableA("HISPA32", t, sizeof t) && (t[0] == 'T' || t[0] == 't'))
			traza_si = t[5] == '3' ? 3 : t[5] == '2' ? 2 : 1;
	}
	traza("WIN32: %s (Win32 en %s)", linea_ordenes, carpeta_w32);
	/* (ESCUDO) antes de cargarlo, que lo mire Escudo (si está y con su opción
	 * puesta): si encuentra algo y no se pide abrirlo igual, no se abre */
	{
		void proceso_espera_ficha(u32 f);
		proceso_espera_ficha(ficha_espera);   /* (HL-ANTOLOGÍA) hasta ResumeThread */
	}
	/* (0.8.30, HL) una línea por programa que arranca, con su línea de órdenes */
	diag_nota("ARRANCA: %s", linea_ordenes);
	if (escudo_antes(ruta_437)) {
		traza("WIN32: Escudo dice que %s no se abra", ruta_437);
		diag_nota("ACABA: Escudo no deja abrir %s", ruta_exe);
		sys_salir(255);
	}
	if (!cargar_exe(ruta_exe, &falta)) {
		char t[200];
		if (falta == 4) {
			diag_nota("ACABA: no se ha podido cargar (le falta una DLL o su DllMain ha fallado: lo de arriba)");
			sys_salir(255);
		}
		fmt(t, sizeof t, falta == 1 ? "No se encuentra %s." : falta == 3 ? "No hay memoria para %s." : "%s no es un programa de Windows de 32 bits.", ruta_exe);
		diag_nota("ACABA: %s", t);
		mensaje_fatal(t);
		sys_salir(255);
	}
	/* (0.8.29, N2) de la copia de la cabecera que apuntó el cargador */
	es_ventanas = mod_exe->subsistema == 2;
	tam_pila = mod_exe->pila_reserva;
	if (tam_pila < 0x40000)
		tam_pila = 0x40000;
	if (tam_pila > 0x1000000)
		tam_pila = 0x1000000;
	pila = v_reservar(0, tam_pila, 1);
	if (!pila) {
		diag_nota("ACABA: no hay memoria para la pila del programa (%u octetos)", tam_pila);
		mensaje_fatal("No hay memoria para la pila del programa.");
		sys_salir(255);
	}
	{
		u32 *teb = (u32 *)TEB_DIR;
		teb[1] = pila + tam_pila;
		teb[2] = pila;
		((u32 *)PEB_DIR)[2] = mod_exe->base;
	}
	hilos_prepara(TEB_DIR, mod_exe->pila_reserva ? mod_exe->pila_reserva : 0x100000);   /* (la pila de los hilos: la que pide el .EXE) */
	prepara_tls(mod_exe);
	entrada_exe = mod_exe->entrada;
	traza("a la entrada: %x (pila %x, %s)", entrada_exe, pila + tam_pila, es_ventanas ? "ventanas" : "consola");
	/* a su pila, y a la entrada */
	__asm__ volatile(
		"movl %0, %%esp\n"
		"call llama_entrada\n"
		"pushl %%eax\n"
		"call fin_de_entrada\n"
		: : "r"(pila + tam_pila - 16) : "memory");
	return 0;
}
