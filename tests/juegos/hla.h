/* hla.h - (HL-ANTOLOGÍA) lo común de las pruebas de lo que pedía el Half-Life
 * 1 «Anthology» de Carlos (SDL2, vgui2, tier0, vstdlib, steamclient; WIN32
 * COMPRUEBA en el Acer One 10, 06/12/2026): las declaraciones de Win32 que
 * faltaban, con los nombres y los números de la documentación pública de
 * Microsoft. Los textos de Unicode, con u"..." (de 16 bits, como WCHAR).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HLA_H
#define HLA_H
#include "hl.h"
#define W(s) ((const WCHAR *)u##s)
typedef struct { u32 lo, hi; } FILETIME;
typedef struct { u16 a, m, ds, d, h, mi, s, ms; } SYSTEMTIME;
/* KERNEL32 */
BOOL WINAPI GetProcessTimes(HANDLE, FILETIME *, FILETIME *, FILETIME *, FILETIME *);
BOOL WINAPI GetThreadTimes(HANDLE, FILETIME *, FILETIME *, FILETIME *, FILETIME *);
int WINAPI FoldStringW(u32, const WCHAR *, int, WCHAR *, int);
void *WINAPI EncodePointer(void *);
void *WINAPI DecodePointer(void *);
BOOL WINAPI DeviceIoControl(HANDLE, u32, void *, u32, void *, u32, u32 *, void *);
typedef struct { void *dato; u32 tam; u8 sobra, region; u16 banderas; u32 u[4]; } PROCESS_HEAP_ENTRY;
BOOL WINAPI HeapWalk(HANDLE, PROCESS_HEAP_ENTRY *);
HANDLE WINAPI GetProcessHeap(void);
void *WINAPI HeapAlloc(HANDLE, u32, u32);
BOOL WINAPI HeapFree(HANDLE, u32, void *);
BOOL WINAPI GetThreadContext(HANDLE, CONTEXT *);
BOOL WINAPI SetThreadContext(HANDLE, const CONTEXT *);
BOOL WINAPI GetModuleHandleExW(u32, const WCHAR *, HMODULE *);
void WINAPI OutputDebugStringW(const WCHAR *);
typedef struct { u8 ca, bandera, pct, sistema; u32 vida, vida_llena; } SYSTEM_POWER_STATUS;
BOOL WINAPI GetSystemPowerStatus(SYSTEM_POWER_STATUS *);
u32 WINAPI FormatMessageW(u32, const void *, u32, u32, WCHAR *, u32, void *);
BOOL WINAPI GetNumaHighestNodeNumber(u32 *);
BOOL WINAPI GetLogicalProcessorInformation(void *, u32 *);
typedef struct { u32 at; FILETIME c, a, e; u32 alto, bajo, r0, r1; WCHAR nombre[260]; WCHAR corto[14]; } WIN32_FIND_DATAW;
HANDLE WINAPI FindFirstFileExW(const WCHAR *, u32, WIN32_FIND_DATAW *, u32, void *, u32);
BOOL WINAPI FindClose(HANDLE);
int WINAPI GetTimeFormatW(u32, u32, const SYSTEMTIME *, const WCHAR *, WCHAR *, int);
int WINAPI GetDateFormatW(u32, u32, const SYSTEMTIME *, const WCHAR *, WCHAR *, int);
typedef struct { i32 bias; WCHAR n1[32]; SYSTEMTIME f1; i32 b1; WCHAR n2[32]; SYSTEMTIME f2; i32 b2; } TIME_ZONE_INFORMATION;
BOOL WINAPI SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *, const SYSTEMTIME *, SYSTEMTIME *);
BOOL WINAPI PeekNamedPipe(HANDLE, void *, u32, u32 *, u32 *, u32 *);
HANDLE WINAPI CreateFileMappingW(HANDLE, void *, u32, u32, u32, const WCHAR *);
void *WINAPI MapViewOfFileEx(HANDLE, u32, u32, u32, u32, void *);
u64 WINAPI VerSetConditionMask(u64, u32, u8);
typedef struct { u32 tam, mayor, menor, comp, plat; WCHAR csd[128]; u16 spmay, spmen, suite; u8 tipo, r; } OSVERSIONINFOEXW;
BOOL WINAPI VerifyVersionInfoW(OSVERSIONINFOEXW *, u32, u64);
u32 WINAPI GetProcessId(HANDLE);
HANDLE WINAPI CreateToolhelp32Snapshot(u32, u32);
typedef struct { u32 tam, id, pid, glbl, proc; u8 *base; u32 mtam; HMODULE h; WCHAR modulo[256]; WCHAR ruta[260]; } MODULEENTRY32W;
BOOL WINAPI Module32FirstW(HANDLE, MODULEENTRY32W *);
BOOL WINAPI Module32NextW(HANDLE, MODULEENTRY32W *);
u32 WINAPI GetSystemDirectoryW(WCHAR *, u32);
u32 WINAPI GetSystemDirectoryA(char *, u32);
u32 WINAPI GetPrivateProfileStringW(const WCHAR *, const WCHAR *, const WCHAR *, WCHAR *, u32, const WCHAR *);
BOOL WINAPI WritePrivateProfileStringA(const char *, const char *, const char *, const char *);
void *WINAPI VirtualAllocEx(HANDLE, void *, u32, u32, u32);
BOOL WINAPI VirtualProtectEx(HANDLE, void *, u32, u32, u32 *);
typedef struct { void *base, *abase; u32 aprot, tam, estado, prot, tipo; } MEMORY_BASIC_INFORMATION;
u32 WINAPI VirtualQueryEx(HANDLE, const void *, MEMORY_BASIC_INFORMATION *, u32);
BOOL WINAPI ReadProcessMemory(HANDLE, const void *, void *, u32, u32 *);
BOOL WINAPI WriteProcessMemory(HANDLE, void *, const void *, u32, u32 *);
BOOL WINAPI FlushInstructionCache(HANDLE, const void *, u32);
typedef struct { u32 cb; WCHAR *res, *escritorio, *titulo; u32 x, y, xs, ys, xc, yc, relleno, fl; u16 show, cbr2; void *r2; HANDLE in, out, err; } STARTUPINFOW;
typedef struct { HANDLE proc, hilo; u32 pid, tid; } PROCESS_INFORMATION;
BOOL WINAPI CreateProcessW(const WCHAR *, WCHAR *, void *, void *, BOOL, u32, void *, const WCHAR *, STARTUPINFOW *, PROCESS_INFORMATION *);
BOOL WINAPI GetExitCodeProcess(HANDLE, u32 *);
BOOL WINAPI TerminateProcess(HANDLE, u32);
u32 WINAPI GetFileAttributesA(const char *);
typedef void (WINAPI *AVISO_F)(void *, u8);
HANDLE WINAPI CreateTimerQueue(void);
BOOL WINAPI CreateTimerQueueTimer(HANDLE *, HANDLE, AVISO_F, void *, u32, u32, u32);
BOOL WINAPI ChangeTimerQueueTimer(HANDLE, HANDLE, u32, u32);
BOOL WINAPI DeleteTimerQueueTimer(HANDLE, HANDLE, HANDLE);
BOOL WINAPI DeleteTimerQueueEx(HANDLE, HANDLE);
BOOL WINAPI RegisterWaitForSingleObject(HANDLE *, HANDLE, AVISO_F, void *, u32, u32);
BOOL WINAPI UnregisterWait(HANDLE);
BOOL WINAPI UnregisterWaitEx(HANDLE, HANDLE);
BOOL WINAPI QueueUserWorkItem(HILO_F, void *, u32);
typedef struct SLE { struct SLE *sig; } SLIST_ENTRY;
typedef union { u64 v; struct { SLIST_ENTRY *prim; u16 prof, serie; } c; } SLIST_HEADER;
void WINAPI InitializeSListHead(SLIST_HEADER *);
SLIST_ENTRY *WINAPI InterlockedPushEntrySList(SLIST_HEADER *, SLIST_ENTRY *);
SLIST_ENTRY *WINAPI InterlockedPopEntrySList(SLIST_HEADER *);
SLIST_ENTRY *WINAPI InterlockedFlushSList(SLIST_HEADER *);
u16 WINAPI QueryDepthSList(SLIST_HEADER *);
void WINAPI FreeLibraryAndExitThread(HMODULE, u32);
/* ADVAPI32 */
u8 WINAPI SystemFunction036(void *, u32);
/* USER32 */
WCHAR *WINAPI CharLowerW(WCHAR *);
u32 WINAPI MapVirtualKeyW(u32, u32);
BOOL WINAPI EnumDisplayDevicesW(const WCHAR *, u32, void *, u32);
BOOL WINAPI EnumDisplaySettingsW(const WCHAR *, u32, void *);
i32 WINAPI ChangeDisplaySettingsExW(const WCHAR *, void *, HWND, u32, void *);
u32 WINAPI GetClipboardSequenceNumber(void);
BOOL WINAPI OpenClipboard(HWND);
BOOL WINAPI CloseClipboard(void);
BOOL WINAPI EmptyClipboard(void);
HANDLE WINAPI SetClipboardData(u32, HANDLE);
HANDLE WINAPI RegisterDeviceNotificationW(HANDLE, void *, u32);
BOOL WINAPI UnregisterDeviceNotification(HANDLE);
BOOL WINAPI SetProcessDPIAware(void);
BOOL WINAPI UnregisterClassW(const WCHAR *, HINSTANCE);
typedef struct { u32 style; WNDPROC proc; int ce, we; HINSTANCE inst; HANDLE icono, cursor, fondo; const WCHAR *menu, *clase; } WNDCLASSW;
u16 WINAPI RegisterClassW(const WNDCLASSW *);
BOOL WINAPI GetClassInfoW(HINSTANCE, const WCHAR *, WNDCLASSW *);
HWND WINAPI CreateWindowExW(u32, const WCHAR *, const WCHAR *, u32, int, int, int, int, HWND, HANDLE, HINSTANCE, void *);
i32 WINAPI DefWindowProcW(HWND, u32, u32, i32);
BOOL WINAPI SetPropW(HWND, const WCHAR *, HANDLE);
HANDLE WINAPI GetPropW(HWND, const WCHAR *);
HANDLE WINAPI GetPropA(HWND, const char *);
int WINAPI GetWindowTextLengthW(HWND);
int WINAPI SetWindowRgn(HWND, HANDLE, BOOL);
HANDLE WINAPI CreateRectRgn(int, int, int, int);
HANDLE WINAPI CreateEllipticRgn(int, int, int, int);
BOOL WINAPI DeleteObject(HANDLE);
typedef struct { u16 pagina, uso; u32 fl; HWND dest; } RAWINPUTDEVICE;
BOOL WINAPI RegisterRawInputDevices(const RAWINPUTDEVICE *, u32, u32);
u32 WINAPI GetRawInputData(HANDLE, u32, void *, u32 *, u32);
typedef struct { u32 tam, fl; HWND w; u32 espera; } TRACKMOUSEEVENT;
BOOL WINAPI TrackMouseEvent(TRACKMOUSEEVENT *);
/* GDI32 */
typedef struct { u32 bx, by; i32 ox, oy; i16 incx, incy; } GLYPHMETRICS;
typedef struct { u16 f11; i16 v11; u16 f12; i16 v12; u16 f21; i16 v21; u16 f22; i16 v22; } MAT2;
u32 WINAPI GetGlyphOutlineA(HDC, u32, u32, GLYPHMETRICS *, u32, void *, const MAT2 *);
BOOL WINAPI GetCharABCWidthsW(HDC, u32, u32, i32 *);
int WINAPI AddFontResourceExA(const char *, u32, void *);
BOOL WINAPI RemoveFontResourceExA(const char *, u32, void *);
HDC WINAPI CreateDCW(const WCHAR *, const WCHAR *, const WCHAR *, const void *);
/* SHELL32 */
u32 WINAPI DragQueryFileW(HANDLE, u32, WCHAR *, u32);
i32 WINAPI SHGetFolderPathW(HWND, int, HANDLE, u32, WCHAR *);
WCHAR **WINAPI CommandLineToArgvW(const WCHAR *, int *);
HANDLE WINAPI LocalFree(HANDLE);
/* WS2_32 */
typedef struct AI { int fl, fam, tipo, prot; u32 largo; char *canon; SOCKADDR_IN *dir; struct AI *sig; } ADDRINFOA;
int WINAPI getaddrinfo(const char *, const char *, const ADDRINFOA *, ADDRINFOA **);
void WINAPI freeaddrinfo(ADDRINFOA *);
int WINAPI inet_pton(int, const char *, void *);
const char *WINAPI inet_ntop(int, const void *, char *, u32);
int WINAPI InetPtonW(int, const WCHAR *, void *);
int WINAPI WSAConnect(u32, const void *, int, void *, void *, void *, void *);
/* IPHLPAPI */
u32 WINAPI GetAdaptersInfo(void *, u32 *);
u32 WINAPI GetAdaptersAddresses(u32, u32, void *, void *, u32 *);
/* SHLWAPI */
BOOL WINAPI PathFileExistsA(const char *);
BOOL WINAPI PathRemoveFileSpecA(char *);
char *WINAPI PathFindFileNameA(const char *);
char *WINAPI PathFindExtensionA(const char *);
BOOL WINAPI PathAppendA(char *, const char *);
char *WINAPI PathCombineA(char *, const char *, const char *);
BOOL WINAPI PathCanonicalizeW(WCHAR *, const WCHAR *);
BOOL WINAPI PathMatchSpecA(const char *, const char *);
BOOL WINAPI PathIsRelativeA(const char *);
char *WINAPI StrStrIA(const char *, const char *);
int WINAPI StrCmpLogicalW(const WCHAR *, const WCHAR *);
BOOL WINAPI StrToIntExA(const char *, u32, int *);
char *WINAPI StrFormatByteSizeA(u32, char *, u32);
int wnsprintfA(char *, int, const char *, ...);
int wnsprintfW(WCHAR *, int, const WCHAR *, ...);
u32 WINAPI SHSetValueA(HKEY, const char *, const char *, u32, const void *, u32);
u32 WINAPI SHGetValueA(HKEY, const char *, const char *, u32 *, void *, u32 *);
u32 WINAPI SHDeleteKeyA(HKEY, const char *);
/* IMM32 */
HANDLE WINAPI ImmGetContext(HWND);
BOOL WINAPI ImmReleaseContext(HWND, HANDLE);
HANDLE WINAPI ImmCreateContext(void);
BOOL WINAPI ImmDestroyContext(HANDLE);
int WINAPI ImmGetCompositionStringW(HANDLE, u32, void *, u32);
BOOL WINAPI ImmSetConversionStatus(HANDLE, u32, u32);
BOOL WINAPI ImmGetConversionStatus(HANDLE, u32 *, u32 *);
/* OLEAUT32 (por número) */
WCHAR *WINAPI SysAllocString(const WCHAR *);
void WINAPI SysFreeString(WCHAR *);
u32 WINAPI SysStringLen(WCHAR *);
typedef struct { u16 vt, r1, r2, r3; union { u32 v32; WCHAR *b; } u; u32 r4; } VARIANT;
void WINAPI VariantInit(VARIANT *);
u32 WINAPI VariantClear(VARIANT *);
u32 WINAPI VariantCopy(VARIANT *, const VARIANT *);
/* XINPUT9_1_0 */
u32 WINAPI XInputGetState(u32, void *);
u32 WINAPI XInputGetCapabilities(u32, u32, void *);
/* DWMAPI */
u32 WINAPI DwmIsCompositionEnabled(BOOL *);
u32 WINAPI DwmGetWindowAttribute(HWND, u32, void *, u32);
u32 WINAPI DwmSetWindowAttribute(HWND, u32, const void *, u32);
/* OLE32 */
u32 WINAPI OleInitialize(void *);
void WINAPI OleUninitialize(void);
u32 WINAPI RegisterDragDrop(HWND, void *);
u32 WINAPI RevokeDragDrop(HWND);
typedef struct { u32 tymed; void *dato; void *suelta; } STGMEDIUM;
void WINAPI ReleaseStgMedium(STGMEDIUM *);
u32 WINAPI CoSetProxyBlanket(void *, u32, u32, void *, u32, u32, void *, u32);
HANDLE WINAPI GlobalAlloc(u32, u32);
u32 WINAPI GlobalSize(HANDLE);
/* WINMM */
u32 WINAPI waveOutGetErrorTextW(u32, WCHAR *, u32);
u32 WINAPI waveOutGetDevCapsW(u32, void *, u32);

/* un texto de Unicode a la 1252 (para escribirlo) */
static inline char *aa(const WCHAR *w)
{
	static char b[4][300];
	static int k;
	int i;
	k = (k + 1) & 3;
	for (i = 0; w && w[i] && i < 299; i++)
		b[k][i] = w[i] < 256 ? (char)w[i] : '?';
	b[k][i] = 0;
	return b[k];
}
#endif
