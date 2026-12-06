/* HLASHL.EXE - (HL-ANTOLOGÍA) prueba de las DLL nuevas y de lo que no
 * necesita ventana: SHLWAPI (rutas, textos, registro), IMM32 (sin métodos de
 * entrada), OLEAUT32 (importada por número, como la importa SDL2), XINPUT9_1_0
 * (sin mandos), DWMAPI (sin composición), la letra de GDI32
 * (GetGlyphOutlineA, GetCharABCWidthsW, AddFontResourceExA, CreateDCW), lo de
 * USER32 (CharLowerW, MapVirtualKeyW, la pantalla en W, el portapapeles, los
 * avisos de aparatos, los PPP), SHELL32 (CommandLineToArgvW,
 * SHGetFolderPathW, DragQueryFileW), WINMM (las W) y OLE32 (RegisterDragDrop
 * sin OleInitialize, ReleaseStgMedium, CoSetProxyBlanket). Una línea por
 * cosa: la prueba (parte 33) las mira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hla.h"

int main(void)
{
	char b[300], c[300];
	WCHAR wb[300];
	int r, n;
	/* ---- SHLWAPI: las rutas ---- */
	strcpy(b, "C:\\JUEGOS\\VALVE\\HL.EXE");
	printf("pathfind: %s %s", PathFindFileNameA(b), PathFindExtensionA(b));
	PathRemoveFileSpecA(b);
	printf(" | removefilespec: %s", b);
	PathAppendA(b, "..\\CSTRIKE\\cl_dlls");
	printf(" | append: %s", b);
	printf(" | combine: %s\n", PathCombineA(c, "C:\\JUEGOS\\VALVE", "..\\.\\GFX\\..\\SOUND"));
	{
		WCHAR d[100];
		PathCanonicalizeW(d, W("C:\\A\\B\\..\\..\\..\\C\\.\\D"));
		printf("canonicalize: %s", aa(d));
	}
	printf(" | match: %d %d %d", PathMatchSpecA("C:\\X\\MAPA.BSP", "*.wad;*.bsp"), PathMatchSpecA("mapa.bsp", "m?pa.*"), PathMatchSpecA("mapa.bsp", "*.mdl"));
	printf(" | relative: %d %d", PathIsRelativeA("valve\\hl.exe"), PathIsRelativeA("C:\\valve"));
	printf(" | existe: %d %d\n", PathFileExistsA("C:\\JUEGOS\\HLASHL.EXE"), PathFileExistsA("C:\\JUEGOS\\NOHAY.EXE"));
	/* ---- SHLWAPI: los textos ---- */
	{
		int v = 0;
		r = StrToIntExA("0x1F", 1, &v);
		printf("strstri: %s", StrStrIA("Half-Life Anthology", "LIFE an"));
		printf(" | logical: %d %d", StrCmpLogicalW(W("mapa2"), W("mapa10")), StrCmpLogicalW(W("b"), W("A")));
		printf(" | strtointex: %d %d", r, v);
		printf(" | bytesize: [%s]", StrFormatByteSizeA(532, b, sizeof b));
		printf(" [%s]", StrFormatByteSizeA(1331, b, sizeof b));
		printf(" [%s]", StrFormatByteSizeA(13107200, b, sizeof b));
		n = wnsprintfA(b, 8, "%s-%d", "valve", 1998);
		printf(" | wnsprintfa: %d [%s]", n, b);
		n = wnsprintfW(wb, 50, W("%s %d %5u|%-3c|%hs"), W("hola"), -3, 42u, 'x', "ansi");
		printf(" | wnsprintfw: %d [%s]\n", n, aa(wb));
	}
	/* ---- SHLWAPI: el registro ---- */
	{
		u32 t = 0, l = sizeof b, d = 0x1234, ld = 4;
		r = SHSetValueA(HKEY_CURRENT_USER, "Software\\HLAPrueba\\Steam\\ActiveProcess", "SteamClientDll", 1, "C:\\JUEGOS\\steamclient.dll", 26);
		printf("shsetvalue: %u", r);
		r = SHSetValueA(HKEY_CURRENT_USER, "Software\\HLAPrueba\\Steam\\ActiveProcess", "pid", 4, &d, 4);
		d = 0;
		memset(b, 0, sizeof b);
		r = SHGetValueA(HKEY_CURRENT_USER, "Software\\HLAPrueba\\Steam\\ActiveProcess", "SteamClientDll", &t, b, &l);
		printf(" | shgetvalue: %u %u %u [%s]", r, t, l, b);
		r = SHGetValueA(HKEY_CURRENT_USER, "Software\\HLAPrueba\\Steam\\ActiveProcess", "pid", &t, &d, &ld);
		printf(" %u %u %x", r, t, d);
		r = SHDeleteKeyA(HKEY_CURRENT_USER, "Software\\HLAPrueba");
		l = sizeof b;
		printf(" | shdeletekey: %u %u\n", r, SHGetValueA(HKEY_CURRENT_USER, "Software\\HLAPrueba\\Steam\\ActiveProcess", "pid", &t, b, &l));
	}
	/* ---- IMM32 ---- */
	{
		HANDLE h = ImmCreateContext();
		u32 cv = 0, fr = 0;
		printf("imm32: %s %d", ImmGetContext(0) ? "MAL" : "sin_ime", ImmGetCompositionStringW(0, 8, 0, 0));
		r = ImmSetConversionStatus(h, 9, 3);
		ImmGetConversionStatus(h, &cv, &fr);
		n = ImmGetCompositionStringW(h, 8, 0, 0);
		printf(" | contexto: %s %d %u %u %d %d\n", h ? "si" : "MAL", r, cv, fr, n, ImmDestroyContext(h));
	}
	/* ---- OLEAUT32 (por número) ---- */
	{
		WCHAR *s = SysAllocString(W("BSTR de prueba"));
		VARIANT v, v2;
		printf("oleaut32: %u %u [%s]", SysStringLen(s), ((u32 *)s)[-1], aa(s));
		VariantInit(&v);
		VariantInit(&v2);
		v.vt = 8;
		v.u.b = s;
		r = VariantCopy(&v2, &v);
		printf(" | variantcopy: %u %u %s", r, v2.vt, v2.u.b != s && !strcmp(aa(v2.u.b), "BSTR de prueba") ? "copia" : "MAL");
		{ u32 c1 = VariantClear(&v), c2 = VariantClear(&v2); printf(" | clear: %u %u %u\n", c1, c2, v.vt); }
		SysFreeString(0);
	}
	/* ---- XINPUT9_1_0 y DWMAPI ---- */
	{
		u8 st[16];
		BOOL comp = 7;
		printf("xinput: %u %u %u", XInputGetState(0, st), XInputGetState(4, st), XInputGetCapabilities(0, 1, st));
		u32 d1 = DwmIsCompositionEnabled(&comp), d2 = DwmGetWindowAttribute((HWND)0x5555, 9, b, 16), d3 = DwmSetWindowAttribute((HWND)0x5555, 2, b, 4);
		printf(" | dwm: %x %d %x %x\n", d1, comp, d2, d3);
	}
	/* ---- GDI32: la letra ---- */
	{
		HDC d = CreateCompatibleDC(0);
		GLYPHMETRICS gm;
		MAT2 id = { 0, 1, 0, 0, 0, 0, 0, 1 }, otra = { 0, 2, 0, 0, 0, 0, 0, 1 };
		u8 bits[512];
		i32 abc[6];
		u32 t = GetGlyphOutlineA(d, 'A', 6, &gm, 0, 0, &id), hay = 0, i;   /* GGO_GRAY8_BITMAP */
		u32 t2 = GetGlyphOutlineA(d, 'A', 6, &gm, sizeof bits, bits, &id);
		for (i = 0; i < t2 && i < sizeof bits; i++) if (bits[i] == 64) hay++;
		printf("glyphoutline: %u %u %u %u %d %d %d %s", t, t2, gm.bx, gm.by, gm.ox, gm.oy, gm.incx, hay ? "con_puntos" : "MAL");
		t = GetGlyphOutlineA(d, 'A', 1, &gm, sizeof bits, bits, &id);
		printf(" | bitmap: %u", t);
		t = GetGlyphOutlineA(d, ' ', 0, &gm, 0, 0, &id);
		printf(" | espacio: %u %u %u %d", t, gm.bx, gm.by, gm.incx);
		printf(" | nativo: %x %x\n", GetGlyphOutlineA(d, 'A', 2, &gm, 0, 0, &id), GetGlyphOutlineA(d, 'A', 6, &gm, 0, 0, &otra));
		r = GetCharABCWidthsW(d, 'A', 'B', abc);
		printf("charabcwidthsw: %d %d %d %d", r, abc[0], abc[1], abc[2]);
		printf(" | addfontresourceex: %d %d", AddFontResourceExA("C:\\JUEGOS\\VALVE\\RESOURCE\\MARLETT.TTF", 0x10, 0), RemoveFontResourceExA("C:\\X.TTF", 0x10, 0));
		printf(" | createdcw: %s\n", CreateDCW(W("\\\\.\\DISPLAY1"), 0, 0, 0) ? "si" : "MAL");
		DeleteDC(d);
	}
	/* ---- USER32 sin ventana ---- */
	{
		WCHAR t[32];
		u8 dd[840], dm[220];
		const WCHAR *o = W("ÁRBOL Ñandú ΑΒΓ АБВ Ŝ");
		int i;
		for (i = 0; o[i]; i++) t[i] = o[i];
		t[i] = 0;
		CharLowerW(t);
		printf("charlowerw: %x %x %x %x %x %x", t[0], t[6], t[13], t[17], t[20], (u32)CharLowerW((WCHAR *)(u32)'Q'));
		printf(" | mapvirtualkeyw: %u %u\n", MapVirtualKeyW(0x41, 2), MapVirtualKeyW(0x41, 0));
		memset(dd, 0, sizeof dd);
		*(u32 *)dd = 840;
		r = EnumDisplayDevicesW(0, 0, dd, 0);
		printf("displaydevices: %d %s %x", r, aa((WCHAR *)(dd + 4)), *(u32 *)(dd + 4 + 64 + 256));
		printf(" %d", EnumDisplayDevicesW(0, 1, dd, 0));
		r = EnumDisplayDevicesW(W("\\\\.\\DISPLAY1"), 0, dd, 0);
		printf(" | monitor: %d %s %x\n", r, aa((WCHAR *)(dd + 4)), *(u32 *)(dd + 4 + 64 + 256));
		memset(dm, 0, sizeof dm);
		*(u16 *)(dm + 68) = 220;
		r = EnumDisplaySettingsW(W("\\\\.\\DISPLAY1"), 0xFFFFFFFF, dm);
		printf("displaysettingsw: %d %u %u %u %x %s", r, *(u32 *)(dm + 168), *(u32 *)(dm + 172) > 0, *(u32 *)(dm + 176) > 0, *(u32 *)(dm + 72), aa((WCHAR *)dm));
		r = EnumDisplaySettingsW(0, 0, dm);
		printf(" | modo0: %d %ux%u", r, *(u32 *)(dm + 172), *(u32 *)(dm + 176));
		printf(" | otra: %d", EnumDisplaySettingsW(W("\\\\.\\DISPLAY2"), 0, dm));
		*(u32 *)(dm + 72) = 0x180000;
		printf(" | change: %d %d\n", ChangeDisplaySettingsExW(0, dm, 0, 2, 0), ChangeDisplaySettingsExW(W("\\\\.\\DISPLAY9"), dm, 0, 2, 0));
	}
	{
		u32 s1 = GetClipboardSequenceNumber(), s2, s3;
		HANDLE g = GlobalAlloc(0, 16);
		s2 = GetClipboardSequenceNumber();
		OpenClipboard(0);
		EmptyClipboard();
		strcpy((char *)g, "portapapeles");
		SetClipboardData(1, g);
		CloseClipboard();
		s3 = GetClipboardSequenceNumber();
		printf("clipboardsequence: %s %s", s1 == s2 ? "igual" : "MAL", s3 != s2 ? "cambia" : "MAL");
		u32 filtro[8] = { 32, 5, 0 };
		HANDLE h = RegisterDeviceNotificationW((HANDLE)0x5555, filtro, 0);
		printf(" | devicenotification: %s %u", h ? "MAL" : "no", GetLastError());
		r = UnregisterDeviceNotification((HANDLE)0x1234);
		printf(" %d %u", r, GetLastError());
		printf(" | dpiaware: %d\n", SetProcessDPIAware());
	}
	/* ---- SHELL32 ---- */
	{
		int na = 0;
		WCHAR **v = CommandLineToArgvW(W("\"C:\\Mis juegos\\hl.exe\" -game valve \"+map c1a0\" a\\\\\"b c\" d\\e \"x\"\"y\""), &na);
		int i;
		printf("commandlinetoargvw: %d", na);
		for (i = 0; i < na; i++)
			printf(" [%s]", aa(v[i]));
		printf(" %s\n", v[na] ? "MAL" : "nulo");
		LocalFree(v);
		v = CommandLineToArgvW(W(""), &na);
		printf("argv_vacio: %d %s\n", na, strstr(aa(v[0]), "HLASHL.EXE") ? "el_programa" : aa(v[0]));
		r = SHGetFolderPathW(0, 0x1A | 0x8000, 0, 0, wb);
		printf("shgetfolderpathw: %x %s", r, strstr(aa(wb), "APPDATA") ? "appdata" : aa(wb));
		r = SHGetFolderPathW(0, 0x25, 0, 0, wb);
		printf(" | %x %s", r, aa(wb));
		r = SHGetFolderPathW(0, 0x7F, 0, 0, wb);
		printf(" | %x\n", r);
		printf("dragqueryfilew: %u\n", DragQueryFileW((HANDLE)0x1234, 0xFFFFFFFF, 0, 0));
	}
	/* ---- WINMM (las W) y OLE32 ---- */
	{
		u8 caps[84];
		r = waveOutGetErrorTextW(32, wb, 300);
		printf("waveoutw: %d [%s] %u\n", r, aa(wb), waveOutGetDevCapsW(0, caps, 10));
		STGMEDIUM m;
		m.tymed = 1;
		m.dato = GlobalAlloc(0, 100);
		m.suelta = 0;
		ReleaseStgMedium(&m);
		printf("ole32: %x %u %s", RegisterDragDrop((HWND)0x1234, (void *)1), m.tymed, m.dato ? "MAL" : "suelto");
		printf(" %x\n", CoSetProxyBlanket(0, 0, 0, 0, 0, 0, 0, 0));
	}
	printf("FIN HLASHL\n");
	return 0;
}
