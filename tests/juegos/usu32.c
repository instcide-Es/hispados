/* USU32.EXE - (AUDITORÍA 0.8.25, M3 y B4) lo que un programa de Windows sabe
 * del usuario que lo corre y dónde deja sus cosas: su nombre
 * (GetUserNameA, también con el búfer corto), el del equipo
 * (GetComputerNameA), su perfil, sus documentos, el menú Inicio y «Archivos
 * de programa» (SHGetFolderPathA), TEMP (GetTempPathA y la variable), dos
 * nombres temporales (GetTempFileNameA) y una clave de HKCU (se guarda en
 * su REGISTRO.REG). Lo corre castel/pruebas_usuarios.sh con usuarios de
 * nombre largo («Biblioteca»): antes de la 0.8.25, todo iba a
 * \USUARIOS\USUARIO.
 *   USU32 [MARCA]   (MARCA, delante de cada línea; si no, «usu32»)
 *   USU32 carrera   (AUDITORÍA 0.8.26, N1) la llamada 200,7 desde un hilo
 *                   mientras otro cambia el búfer a «\HISPA\CARRERA»: el
 *                   núcleo no debe crear esa carpeta (la del sistema)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "j.h"
BOOL WINAPI GetUserNameA(char *, u32 *);
BOOL WINAPI GetComputerNameA(char *, u32 *);
i32 WINAPI SHGetFolderPathA(HWND, i32, HANDLE, u32, char *);
u32 WINAPI GetTempPathA(u32, char *);
u32 WINAPI GetTempFileNameA(const char *, const char *, u32, char *);
u32 WINAPI GetEnvironmentVariableA(const char *, char *, u32);

BOOL WINAPI DeleteFileA(const char *);
u32 WINAPI GetFileAttributesA(const char *);
BOOL WINAPI GetDiskFreeSpaceExA(const char *, u64 *, u64 *, u64 *);
BOOL WINAPI GetDiskFreeSpaceA(const char *, u32 *, u32 *, u32 *, u32 *);
/* (AUDITORÍA 0.8.26, N1) el búfer que se le da al núcleo en la 200,7 y el
 * hilo que lo cambia sin parar (los hilos comparten la memoria) */
#define BASE_W32 0x40000000u
static volatile char carrera_b[32];
static volatile int carrera_fin;
static u32 sc4(u32 n, u32 a, u32 b, u32 c)
{
	u32 r;
	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}
static u32 WINAPI carrera_hilo(void *x)
{
	static const char malo[] = "\\HISPA\\CARRERA";
	u32 i;
	(void)x;
	while (!carrera_fin)
		for (i = 0; i < sizeof malo; i++)
			carrera_b[i] = malo[i];
	return 0;
}
static int carrera(void)
{
	HANDLE h;
	u32 i, r = 0;
	h = CreateThread(0, 0, carrera_hilo, 0, 0, 0);
	for (i = 0; i < 3000; i++)
		r = sc4(200, 7, (u32)carrera_b + BASE_W32, sizeof carrera_b);
	carrera_fin = 1;
	WaitForSingleObject(h, INFINITE);
	printf("carrera: 3000 llamadas (la ultima da %u); \\HISPA\\CARRERA %s\n", r,
	       GetFileAttributesA("C:\\HISPA\\CARRERA") != 0xFFFFFFFFu ? "EXISTE" : "no_existe");
	return 0;
}

int main(int argc, char **argv)
{
	const char *p = argc > 1 ? argv[1] : "usu32";   /* (lo que va delante de cada línea) */
	char b[300], t[300], t2[300];
	u32 n, r;
	HKEY k;
	static const struct { i32 c; const char *q; } carpetas[] = { { 0x28, "perfil" }, { 0x05, "documentos" }, { 0x02, "programas_menu" }, { 0x26, "archivos_de_programa" }, { 0x1A, "appdata" } };
	if (!strcmp(p, "carrera"))
		return carrera();
	n = sizeof b;
	r = GetUserNameA(b, &n);
	printf("%s usuario: %d [%s] %u\n", p, r, b, n);
	n = 3;
	r = GetUserNameA(b, &n);
	printf("%s usuario_corto: %d %u %u\n", p, r, GetLastError(), n);
	n = sizeof b;
	r = GetComputerNameA(b, &n);
	printf("%s equipo: %d [%s]\n", p, r, b);
	for (n = 0; n < sizeof carpetas / sizeof *carpetas; n++) {
		b[0] = 0;
		r = SHGetFolderPathA(NULL, carpetas[n].c, NULL, 0, b);
		printf("%s carpeta %s: %d [%s]\n", p, carpetas[n].q, r, b);
	}
	r = GetTempPathA(sizeof t, t);
	printf("%s temp: %u [%s] existe %s\n", p, r, t, GetFileAttributesA(t) != 0xFFFFFFFFu ? "si" : "no");
	b[0] = 0;
	GetEnvironmentVariableA("TEMP", b, sizeof b);
	printf("%s variable_temp: [%s]\n", p, b);
	r = GetTempFileNameA(t, "is-", 0, b);
	n = GetTempFileNameA(t, "is-", 0, t2);
	printf("%s temporales: %s %s %s\n", p, r && n ? "hechos" : "no", strcmp(b, t2) ? "distintos" : "IGUALES", GetFileAttributesA(b) != 0xFFFFFFFFu ? "en_el_disco" : "no_estan");
	printf("%s temporal1: [%s]\n", p, b);
	printf("%s temporal2: [%s]\n", p, t2);
	DeleteFileA(b);
	DeleteFileA(t2);
	/* (0.8.25) el espacio libre: de la unidad de la ruta, aunque la carpeta aún no exista; UNC, no */
	{
		u64 a = 0, to = 0, li = 0, a2 = 0;
		u32 sp = 0, bp = 0, cl = 0, ct = 0;
		BOOL e1 = GetDiskFreeSpaceExA("C:\\", &a, &to, &li), e2 = GetDiskFreeSpaceExA("C:\\PROGRAMAS\\NO\\EXISTE\\AUN", &a2, 0, 0), e3;
		printf("%s espacio: %d %s %s | carpeta_nueva: %d %s\n", p, e1, a > 0 ? "libre" : "SIN_LIBRE", to >= li && to > 0 ? "total_bien" : "TOTAL_MAL", e2, a2 == a ? "igual" : "DISTINTO");
		e3 = GetDiskFreeSpaceA("C:\\", &sp, &bp, &cl, &ct);
		{
			BOOL e4 = GetDiskFreeSpaceExA("\\\\SERVIDOR\\X\\", &a, 0, 0);
			u32 er = GetLastError();
			printf("%s espacio_a: %d %u %u %s | unc: %d %u\n", p, e3, sp, bp, (u64)cl * sp * bp == li ? "cuadra" : "NO_CUADRA", e4, er);
		}
	}
	r = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Usu32", 0, 0, 0, KEY_ALL_ACCESS, 0, &k, &n);
	RegSetValueExA(k, "Quien", 0, REG_SZ, (const u8 *)"usu32", 6);
	RegCloseKey(k);
	printf("%s registro: %d\n", p, r);
	/* (AUDITORÍA 0.8.26) HKLM: la lee cualquiera (lo que dejó el modo
	 * administrador, «admin»); sin el modo administrador, lo que se cambia va
	 * a su EQUIPO.REG; con él, al de todos */
	{
		char v[64];
		u32 t = 0, l = sizeof v;
		v[0] = 0;
		if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Usu32", 0, KEY_ALL_ACCESS, &k) == 0) {
			RegQueryValueExA(k, "admin", 0, &t, (u8 *)v, &l);
			RegCloseKey(k);
		}
		printf("%s hklm_admin: [%s]\n", p, v);
		r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\Usu32", 0, 0, 0, KEY_ALL_ACCESS, 0, &k, &n);
		RegSetValueExA(k, p, 0, REG_SZ, (const u8 *)p, strlen(p) + 1);
		RegCloseKey(k);
		printf("%s hklm_pon: %d\n", p, r);
	}
	printf("%s FIN USU32\n", p);
	return 0;
}
