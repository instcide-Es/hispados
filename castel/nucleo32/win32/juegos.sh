#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/win32/juegos.sh CARPETA
# (JUEGOS) Hace los programas de prueba de «lo que pide un juego de Windows»
# (tests/juegos/*.c, docs/pentium/WIN32.md, «Lo que pide un juego»): con
# gcc -m32 -march=i586 y tools/elf2pe.py (PE de Win32 como los de MinGW,
# con MSVCRT.DLL y el arranque de w32/crt0.c), y los deja en CARPETA. Las
# funciones que no son de KERNEL32 se importan de su DLL (-i).
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(readlink -m "${1:?uso: juegos.sh CARPETA}")
cd "$RAIZ"
O=build/juegos
mkdir -p $O "$SAL"
make -s build/MSVCRT.DLL build/crt0.o build/WINMM.DLL build/DSOUND.DLL build/DINPUT.DLL build/DDRAW.DLL > /dev/null
CC="gcc -m32 -march=i586 -std=gnu11 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables -fno-builtin
    -fno-tree-loop-distribute-patterns -fno-strict-aliasing -Wall -Wno-unused -Wno-unused-function -Werror=implicit-function-declaration -Itests/juegos"
REG=ADVAPI32.dll:RegOpenKeyExA,RegOpenKeyA,RegCreateKeyExA,RegCreateKeyA,RegCloseKey,RegQueryValueExA,RegSetValueExA,RegQueryValueA,RegSetValueA,RegEnumKeyExA,RegEnumKeyA,RegEnumValueA,RegDeleteValueA,RegDeleteKeyA,RegQueryInfoKeyA,RegFlushKey
RED=WSOCK32.dll:WSAStartup,WSACleanup,WSAGetLastError,socket,bind,sendto,recvfrom,select,ioctlsocket,closesocket,setsockopt,getsockname,gethostbyname,gethostname,htons,ntohs,htonl,inet_addr,inet_ntoa
# (HL) lo que pedía Half-Life 1: Winsock por número (los de wsock32.dll de
# Windows), y las DLL de dentro que no están en la tabla de Hispa Ventanas
WSO=WSOCK32.dll:accept@1,bind@2,closesocket@3,connect@4,getsockname@6,getsockopt@7,htonl@8,htons@9,inet_addr@10,inet_ntoa@11,ioctlsocket@12,ntohl@14,ntohs@15,recv@16,recvfrom@17,select@18,send@19,sendto@20,setsockopt@21,shutdown@22,socket@23,gethostbyname@52,getprotobynumber@54,gethostname@57,WSAAsyncSelect@101,WSAAsyncGetHostByName@103,WSAGetLastError@111,WSASetLastError@112,WSAStartup@115,WSACleanup@116,__WSAFDIsSet@151
WS2=WS2_32.dll:ws2_ioctlsocket@10,ws2_inet_addr@11,ws2_inet_ntoa@12,ws2_ntohl@14
USR=USER32.dll:GetLastActivePopup,ExcludeUpdateRgn,WaitForInputIdle,ExitWindowsEx,DdeInitializeA,DdeUninitialize,DdeCreateStringHandleA,DdeQueryStringA,DdeFreeStringHandle,DdeConnect,DdeGetLastError,DdeCreateDataHandle,DdeGetData,DdeFreeDataHandle,DdeClientTransaction,PackDDElParam,UnpackDDElParam,ReuseDDElParam,FreeDDElParam
GDI=GDI32.dll:ScaleWindowExtEx,ScaleViewportExtEx,Escape,GetBoundsRect
SPL=WINSPOOL.DRV:DocumentPropertiesA
SEG=ADVAPI32.dll:InitializeSecurityDescriptor,GetSecurityDescriptorLength,IsValidSecurityDescriptor,GetSecurityDescriptorOwner,GetSecurityDescriptorGroup,GetSecurityDescriptorDacl,GetSecurityDescriptorSacl,GetSecurityDescriptorControl,SetSecurityDescriptorDacl,IsValidSid,IsValidAcl,InitializeAcl,AddAccessAllowedAce,AllocateAndInitializeSid,FreeSid,GetLengthSid,EqualSid,GetKernelObjectSecurity,SetKernelObjectSecurity,GetFileSecurityA,SetFileSecurityA,OpenProcessToken,AdjustTokenPrivileges,LookupPrivilegeValueA
INET=WININET.dll:InternetOpenA,InternetOpenUrlA,InternetConnectA,HttpOpenRequestA,HttpSendRequestA,HttpQueryInfoA,InternetReadFile,InternetCloseHandle,InternetGetConnectedState,InternetCrackUrlA
HL="-i $WSO -i $USR -i $GDI -i $SPL -i $SEG -i $INET"
# programa:extras de elf2pe (separados por «;»)
hacer() {
  local n=$1; shift
  # shellcheck disable=SC2086
  $CC -c tests/juegos/$n.c -o $O/$n.o
  python3 tools/elf2pe.py "$@" -l build/MSVCRT.DLL -l build/WINMM.DLL -t ventanas/win32.inc -o "$SAL/$(echo $n | tr a-z A-Z).EXE" build/crt0.o $O/$n.o
}
hacer falta -i WINMM.DLL:mixerNoHay
hacer sindll -i NOHAY.DLL:FuncionDeNoHay
hacer hilos
hacer seh
hacer reg -i $REG
hacer crt
hacer grande   # (0.8.29, ARCHIVOS GRANDES) más de 2 GB: castel/pruebas_grandes.sh
hacer juegov -l build/DDRAW.DLL -l build/DINPUT.DLL
hacer redudp -i $RED
hacer sonj -l build/DSOUND.DLL
# (HL) las pruebas de lo que pedía Half-Life 1
# shellcheck disable=SC2086
hacer hlk32 $HL
# shellcheck disable=SC2086
hacer hlord $HL -i $WS2
# shellcheck disable=SC2086
hacer hlmm $HL
# shellcheck disable=SC2086
hacer hlnet $HL
# shellcheck disable=SC2086
hacer hlven $HL
# (HL-ANTOLOGÍA) lo que pedía el Half-Life 1 «Anthology» de Carlos (SDL2, vgui2,
# tier0, vstdlib, steamclient): HLAK32 (KERNEL32), HLASHL (las DLL nuevas y lo
# que no necesita ventana), HLARED (la red) y HLAVEN (las ventanas)
make -s build/OLE32.DLL > /dev/null
AU="USER32.dll:CharLowerW,MapVirtualKeyW,EnumDisplayDevicesW,EnumDisplaySettingsW,ChangeDisplaySettingsExW,GetClipboardSequenceNumber,RegisterDeviceNotificationW,UnregisterDeviceNotification,SetProcessDPIAware,OpenClipboard,CloseClipboard,EmptyClipboard,SetClipboardData"
AG="GDI32.dll:GetGlyphOutlineA,GetCharABCWidthsW,AddFontResourceExA,RemoveFontResourceExA,CreateDCW"
AS="SHELL32.dll:CommandLineToArgvW,SHGetFolderPathW,DragQueryFileW"
ASH="SHLWAPI.dll:PathFileExistsA,PathRemoveFileSpecA,PathFindFileNameA,PathFindExtensionA,PathAppendA,PathCombineA,PathCanonicalizeW,PathMatchSpecA,PathIsRelativeA,StrStrIA,StrCmpLogicalW,StrToIntExA,StrFormatByteSizeA,wnsprintfA,wnsprintfW,SHSetValueA,SHGetValueA,SHDeleteKeyA"
AIM="IMM32.dll:ImmGetContext,ImmReleaseContext,ImmCreateContext,ImmDestroyContext,ImmGetCompositionStringW,ImmSetConversionStatus,ImmGetConversionStatus"
AOA="OLEAUT32.dll:SysAllocString@2,SysFreeString@6,SysStringLen@7,VariantInit@8,VariantClear@9,VariantCopy@10"
hacer hlak32 -i ADVAPI32.dll:SystemFunction036
# (0.8.30, HL) HLFIN: el thread pool y AreFileApisANSI (lo que pedía el
# Half-Life de Steam de 2023) y cómo acaba un programa (WIN32.LOG)
hacer hlfin -i SHELL32.dll:ShellExecuteA -i USER32.dll:MessageBoxA
# (0.8.27) lo que espera un programa por el disco mientras otro trabaja con él
hacer latencia
# shellcheck disable=SC2086
hacer hlashl -i $AU -i $AG -i $AS -i $ASH -i $AIM -i $AOA -i XINPUT9_1_0.dll:XInputGetState,XInputGetCapabilities \
  -i DWMAPI.dll:DwmIsCompositionEnabled,DwmGetWindowAttribute,DwmSetWindowAttribute -l build/OLE32.DLL
hacer hlared -i WS2_32.dll:getaddrinfo,freeaddrinfo,inet_pton,inet_ntop,InetPtonW,WSAConnect,WSAStartup,WSAGetLastError,socket,closesocket,htons,ntohs,inet_addr,inet_ntoa,gethostname \
  -i IPHLPAPI.dll:GetAdaptersInfo,GetAdaptersAddresses
hacer hlaven -i USER32.dll:RegisterClassW,CreateWindowExW,DefWindowProcW,SetPropW,GetPropW,GetPropA,GetClassInfoW,GetWindowTextLengthW,SetWindowRgn,RegisterRawInputDevices,GetRawInputData,TrackMouseEvent,RegisterDeviceNotificationW,UnregisterDeviceNotification,UnregisterClassW \
  -i GDI32.dll:CreateEllipticRgn,CreateRectRgn,DeleteObject -i DWMAPI.dll:DwmGetWindowAttribute -l build/OLE32.DLL
# (INSTALA) lo que pedía el instalador de Carlos (el SETUP.EXE de su Half-Life:
# Inno Setup 5 en Unicode, 11/12/2026): INSK32 (lo que no necesita ventana),
# INSVEN (las ventanas en Unicode, USER32, GDI32, MSIMG32, COMDLG32 y SHELL32;
# con PRUEBA.TTF, una letra de mentira), INCC (COMCTL32) e INOLE (OLE32 y
# OLEAUT32)
make -s build/COMCTL32.DLL > /dev/null
IADV=ADVAPI32.dll:LookupPrivilegeValueW,GetUserNameW
IVER=VERSION.dll:GetFileVersionInfoSizeW,GetFileVersionInfoW,VerQueryValueW,GetFileVersionInfoSizeA,GetFileVersionInfoA,VerQueryValueA
IMPR=MPR.dll:WNetGetConnectionW,WNetGetUniversalNameW,WNetOpenEnumW,WNetEnumResourceW,WNetCloseEnum
ISH=SHELL32.dll:ShellExecuteW,ShellExecuteExW,SHGetFileInfoW,ExtractIconW,SHGetPathFromIDListW,SHGetSpecialFolderLocation,SHGetMalloc,SHBrowseForFolderW
hacer insk32 -i $IADV -i $IVER -i $IMPR -i $ISH --res tests/juegos/insk32.rc
IUS=USER32.dll:SendMessageW,SendMessageA,PostMessageW,GetMessageW,PeekMessageW,DispatchMessageW,DispatchMessageA,CallWindowProcW,SetWindowLongW,GetWindowLongW,IsWindowUnicode,IsWindow,SetWindowTextW,GetWindowTextW,GetWindowTextA,SetWindowTextA,GetDlgItem,CharNextW,CreateMenu,CreatePopupMenu,DestroyMenu,InsertMenuW,InsertMenuItemW,GetMenuItemInfoW,SetMenuItemInfoW,GetMenuStringW,GetMenuItemCount,GetClassLongW,SetClassLongW,SendMessageTimeoutW,SendNotifyMessageW,RegisterClipboardFormatW,RegisterClipboardFormatA,FindWindowW,FindWindowExW,DrawTextExW,SetWindowsHookExW,UnhookWindowsHookEx,CallNextHookEx,LoadKeyboardLayoutW,GetKeyboardLayoutNameW,GetKeyboardLayoutList,ActivateKeyboardLayout,GetKeyNameTextW,DefFrameProcW,DefMDIChildProcW,CreateMDIWindowW,SetTimer,KillTimer,MoveWindow,GetWindowRect,GetParent,RegisterClassW,GetClassInfoW,CreateWindowExW,DefWindowProcW
IGD=GDI32.dll:CreateDIBSection,SelectObject,CreateSolidBrush,GetPixel,SetPixel,Rectangle,GetStockObject,ExtFloodFill,LineDDA,GetDCOrgEx,AddFontResourceW,RemoveFontResourceW,EnumFontsW,GetTextExtentPointW,CreateCompatibleDC,DeleteDC,DeleteObject
hacer insven -i $IUS -i $IGD -i MSIMG32.dll:AlphaBlend,TransparentBlt,GradientFill -i COMDLG32.dll:GetOpenFileNameW,GetSaveFileNameW -i $ISH -i $IVER
python3 -I tests/juegos/haz_ttf.py "$SAL/PRUEBA.TTF"
hacer incc -i USER32.dll:SendMessageW,GetDesktopWindow -l build/COMCTL32.DLL
hacer inole -i OLEAUT32.dll:SafeArrayCreate,SafeArrayCreateVector,SafeArrayDestroy,SafeArrayGetDim,SafeArrayGetElemsize,SafeArrayGetLBound,SafeArrayGetUBound,SafeArrayGetElement,SafeArrayPutElement,SafeArrayPtrOfIndex,SafeArrayAccessData,SafeArrayUnaccessData,SafeArrayLock,SafeArrayUnlock,SafeArrayCopy,SafeArrayRedim,SafeArrayGetVartype,VariantChangeType,VariantChangeTypeEx,VariantCopyInd,VariantClear,SysAllocString,SysFreeString,SysStringLen,CreateErrorInfo,SetErrorInfo,GetErrorInfo,GetActiveObject,RegisterActiveObject,RevokeActiveObject,LoadTypeLib,LoadTypeLibEx,RegisterTypeLib,UnRegisterTypeLib,QueryPathOfRegTypeLib,LoadRegTypeLib \
  -i ADVAPI32.dll:RegCreateKeyExA,RegSetValueExA,RegCloseKey -i SHELL32.dll:SHGetFolderPathW -l build/OLE32.DLL
# (AUDITORÍA 0.8.25, M3 y B4) USU32: el usuario, sus carpetas, TEMP y su HKCU
# (lo corre pruebas_usuarios.sh, con usuarios de nombre largo)
hacer usu32 -i ADVAPI32.dll:GetUserNameA,RegCreateKeyExA,RegSetValueExA,RegCloseKey,RegOpenKeyExA,RegQueryValueExA -i SHELL32.dll:SHGetFolderPathA
# (0.8.25) TECLAS: Alt Gr en un EDIT de Unicode, uno de ANSI y un RichEdit
hacer teclas -i USER32.dll:SendMessageW,GetMessageW,DispatchMessageW,GetWindowTextW,GetWindowTextA,RegisterClassW,CreateWindowExW,DefWindowProcW
# (0.8.25) ARBOL: el árbol de COMCTL32 (SysTreeView32) con las unidades y carpetas de verdad
hacer arbol -i USER32.dll:SendMessageW,GetMessageW,DispatchMessageW,RegisterClassW,CreateWindowExW,DefWindowProcW -l build/COMCTL32.DLL
# (REPACK) lo que piden los instaladores «repack» (Inno Setup + ISDone.dll +
# unarc.dll de FreeArc + códecs cls-*.dll; el SETUP.EXE del Half-Life de
# Carlos, 12/12/2026): REPACK (las funciones nuevas), sus DLL de mentira en
# RPK (ISDPRUE, como ISDone; UNARC, como la de FreeArc; CLS-PRUE, como
# CLS-MSC) con PRUEBA.ARC, y las DllMain que se portan mal en DM
hacer repack --res tests/juegos/repack.rc -i USER32.dll:CharToOemW,OemToCharW,GetProcessWindowStation,GetUserObjectInformationW,GetClipboardViewer,GetOpenClipboardWindow \
  -i NTDLL.dll:NtQueryInformationFile,NtQuerySystemInformation -i ADVAPI32.dll:AllocateAndInitializeSid,FreeSid,LookupAccountSidW,InitializeAcl,AddAccessAllowedAce,GetAce \
  -i SHELL32.dll:SHGetDesktopFolder,SHGetDataFromIDListA,SHGetPathFromIDListA,ILFree
mkdir -p "$SAL/RPK" "$SAL/DM"
for d in isdprue:ISDPRUE unarcp:UNARC clsprue:CLS-PRUE; do
  $CC -c tests/juegos/repack/${d%%:*}.c -o $O/${d%%:*}.o
  python3 tools/elf2pe.py --dll -i USER32.dll:CharToOemW,CharUpperBuffA -l build/MSVCRT.DLL -o "$SAL/RPK/${d##*:}.DLL" $O/${d%%:*}.o
done
mv "$SAL/RPK/UNARC.DLL" "$SAL/RPK/unarc.dll"
mv "$SAL/RPK/CLS-PRUE.DLL" "$SAL/RPK/cls-prue.dll"
python3 -I tests/juegos/repack/haz_arc.py "$SAL/RPK/PRUEBA.ARC" "$SAL/RPK/MALA.ARC"
for v in DMCDECL DMRET DMCOGE DMFALLA DMNO; do
  $CC -D$v -c tests/juegos/repack/dmprue.c -o $O/$v.o
  python3 tools/elf2pe.py --dll -i USER32.dll:CharUpperBuffA -o "$SAL/DM/$v.DLL" $O/$v.o
done
# (el códec de entrada mínima, «ret» sin quitar los argumentos, como el CLS-MSC de Carlos)
cp "$SAL/DM/DMRET.DLL" "$SAL/RPK/cls-ret.dll"
# y el juego de mentira con las mismas importaciones (WIN32 COMPRUEBA: «está todo»)
python3 -I tests/juegos/hlanto.py "$SAL/HLANTO" $O/hlanto > /dev/null
# (HL) el «juego de mentira» de 1999: el .EXE y VGUI.DLL en la raíz, las del mod en sus subcarpetas
mkdir -p "$SAL/JUEGO99/MOD/CL_DLLS" "$SAL/JUEGO99/MOD/DLLS"
$CC -c tests/juegos/juego99/vgui.c -o $O/vgui.o
python3 tools/elf2pe.py --dll -o "$SAL/JUEGO99/VGUI.DLL" $O/vgui.o
for d in cliente:MOD/CL_DLLS/CLIENTE servidor:MOD/DLLS/SERVIDOR; do
  $CC -c tests/juegos/juego99/${d%%:*}.c -o $O/${d%%:*}.o
  # shellcheck disable=SC2086
  python3 tools/elf2pe.py --dll $HL -i VGUI.dll:VguiPanel -l build/WINMM.DLL -t ventanas/win32.inc -o "$SAL/JUEGO99/${d##*:}.DLL" $O/${d%%:*}.o
done
$CC -c tests/juegos/juego99/juego.c -o $O/juego.o
# shellcheck disable=SC2086
python3 tools/elf2pe.py $HL -i VGUI.dll:VguiPanel -l build/MSVCRT.DLL -l build/WINMM.DLL -t ventanas/win32.inc -o "$SAL/JUEGO99/JUEGO.EXE" build/crt0.o $O/juego.o
# la DLL de JUEGOV, en su carpeta SUB
$CC -c tests/juegos/jdll.c -o $O/jdll.o
mkdir -p "$SAL/SUB"
python3 tools/elf2pe.py --dll -o "$SAL/SUB/JDLL.DLL" $O/jdll.o
echo "win32/juegos.sh: $(ls "$SAL"/*.EXE | wc -l) programas en $SAL"
