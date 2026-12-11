/* ins.h - (INSTALA) lo común de las pruebas de lo que pedía el instalador de
 * Carlos (el SETUP.EXE de su Half-Life: Inno Setup 5 en Unicode, Asistente
 * de compatibilidad, 11/12/2026): las declaraciones de Win32 que faltaban,
 * con los nombres y los números de la documentación pública de Microsoft.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef INS_H
#define INS_H
#include "hla.h"
/* KERNEL32 */
WCHAR *WINAPI lstrcpynW(WCHAR *, const WCHAR *, int);
u32 WINAPI GetProfileStringW(const WCHAR *, const WCHAR *, const WCHAR *, WCHAR *, u32);
BOOL WINAPI WriteProfileStringW(const WCHAR *, const WCHAR *, const WCHAR *);
BOOL WINAPI WritePrivateProfileStringW(const WCHAR *, const WCHAR *, const WCHAR *, const WCHAR *);
u32 WINAPI GetPrivateProfileStringW(const WCHAR *, const WCHAR *, const WCHAR *, WCHAR *, u32, const WCHAR *);
HANDLE WINAPI OpenMutexW(u32, BOOL, const WCHAR *);
HANDLE WINAPI CreateMutexW(void *, BOOL, const WCHAR *);
u16 WINAPI GlobalAddAtomW(const WCHAR *);
u16 WINAPI GlobalFindAtomW(const WCHAR *);
u32 WINAPI GlobalGetAtomNameW(u16, WCHAR *, int);
u32 WINAPI GetWindowsDirectoryW(WCHAR *, u32);
u32 WINAPI GetWindowsDirectoryA(char *, u32);
u32 WINAPI GetFileAttributesW(const WCHAR *);
char *strcat(char *, const char *);
u32 WINAPI GetShortPathNameW(const WCHAR *, WCHAR *, u32);
BOOL WINAPI GetDiskFreeSpaceW(const WCHAR *, u32 *, u32 *, u32 *, u32 *);
BOOL WINAPI GetComputerNameW(WCHAR *, u32 *);
BOOL WINAPI EnumCalendarInfoW(BOOL (WINAPI *)(WCHAR *), u32, u32, u32);
BOOL WINAPI EnumCalendarInfoA(BOOL (WINAPI *)(char *), u32, u32, u32);
int WINAPI GetCalendarInfoW(u32, u32, u32, WCHAR *, int, u32 *);
BOOL WINAPI SetThreadLocale(u32);
u32 WINAPI GetThreadLocale(void);
typedef struct { u32 interno, interno_alto, desp, desp_alto; HANDLE evento; } OVERLAPPED;
BOOL WINAPI GetOverlappedResult(HANDLE, OVERLAPPED *, u32 *, BOOL);
HANDLE WINAPI CreateNamedPipeW(const WCHAR *, u32, u32, u32, u32, u32, u32, void *);
BOOL WINAPI SetNamedPipeHandleState(HANDLE, u32 *, u32 *, u32 *);
BOOL WINAPI TransactNamedPipe(HANDLE, void *, u32, void *, u32, u32 *, OVERLAPPED *);
BOOL WINAPI WaitNamedPipeW(const WCHAR *, u32);
BOOL WINAPI CallNamedPipeA(const char *, void *, u32, void *, u32, u32 *, u32);
HANDLE WINAPI CreateEventA(void *, BOOL, BOOL, const char *);
u32 WINAPI WaitForSingleObject(HANDLE, u32);
BOOL WINAPI SetEnvironmentVariableA(const char *, const char *);
u32 WINAPI GetVersion(void);
BOOL WINAPI GetVersionExW(void *);
HMODULE WINAPI LoadLibraryW(const WCHAR *);
BOOL WINAPI GetExitCodeProcess(HANDLE, u32 *);
/* ADVAPI32 */
BOOL WINAPI LookupPrivilegeValueW(const WCHAR *, const WCHAR *, u32 *);
BOOL WINAPI GetUserNameW(WCHAR *, u32 *);
/* VERSION */
u32 WINAPI GetFileVersionInfoSizeW(const WCHAR *, u32 *);
BOOL WINAPI GetFileVersionInfoW(const WCHAR *, u32, u32, void *);
BOOL WINAPI VerQueryValueW(const void *, const WCHAR *, void **, u32 *);
u32 WINAPI GetFileVersionInfoSizeA(const char *, u32 *);
BOOL WINAPI GetFileVersionInfoA(const char *, u32, u32, void *);
BOOL WINAPI VerQueryValueA(const void *, const char *, void **, u32 *);
/* MPR */
u32 WINAPI WNetGetConnectionW(const WCHAR *, WCHAR *, u32 *);
u32 WINAPI WNetGetUniversalNameW(const WCHAR *, u32, void *, u32 *);
u32 WINAPI WNetOpenEnumW(u32, u32, u32, void *, HANDLE *);
u32 WINAPI WNetEnumResourceW(HANDLE, u32 *, void *, u32 *);
u32 WINAPI WNetCloseEnum(HANDLE);
/* SHELL32 */
HINSTANCE WINAPI ShellExecuteW(HWND, const WCHAR *, const WCHAR *, const WCHAR *, const WCHAR *, int);
typedef struct { u32 tam, mask; HWND h; const WCHAR *op, *f, *p, *dir; int show; HINSTANCE inst; void *idl; const WCHAR *clase; HKEY k; u32 tecla; HANDLE icono; HANDLE proc; } SHELLEXECUTEINFOW;
BOOL WINAPI ShellExecuteExW(SHELLEXECUTEINFOW *);
typedef struct { HANDLE ic; int i; u32 at; WCHAR nombre[260]; WCHAR tipo[80]; } SHFILEINFOW;
u32 WINAPI SHGetFileInfoW(const WCHAR *, u32, SHFILEINFOW *, u32, u32);
HANDLE WINAPI ExtractIconW(HINSTANCE, const WCHAR *, u32);
BOOL WINAPI SHGetPathFromIDListW(const void *, WCHAR *);
int WINAPI SHGetSpecialFolderLocation(HWND, int, void **);
int WINAPI SHGetMalloc(void **);
typedef struct { HWND dueno; const void *raiz; WCHAR *nombre; const WCHAR *titulo; u32 fl; void *f; i32 lp; int im; } BROWSEINFOW;
void *WINAPI SHBrowseForFolderW(BROWSEINFOW *);
/* COMDLG32 */
typedef struct { u32 tam; HWND dueno; HINSTANCE inst; const WCHAR *filtro; WCHAR *fprop; u32 mprop, indice; WCHAR *archivo; u32 max_archivo;
	WCHAR *titulo_arch; u32 max_titulo; const WCHAR *carpeta, *titulo; u32 fl; u16 desp_nombre, desp_ext; const WCHAR *ext; i32 dato; void *gancho; const WCHAR *plantilla; } OPENFILENAMEW;
BOOL WINAPI GetOpenFileNameW(OPENFILENAMEW *);
BOOL WINAPI GetSaveFileNameW(OPENFILENAMEW *);
/* un WCHAR a hex (para ver lo que no es ASCII) */
static inline char *hx(const WCHAR *w, int n)
{
	static char b[2][200];
	static int k;
	int i, o = 0;
	k ^= 1;
	for (i = 0; i < n && w[i] && o < 190; i++)
		o += sprintf(b[k] + o, "%s%04x", i ? "." : "", w[i]);
	b[k][o] = 0;
	return b[k];
}
#endif
