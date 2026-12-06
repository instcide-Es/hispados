#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""tests/juegos/hlanto.py CARPETA OBJETOS: (HL-ANTOLOGÍA) el «juego de
mentira» con las mismas importaciones que pedía el Half-Life 1 «Anthology»
de Carlos (WIN32 COMPRUEBA en el Acer One 10, 06/12/2026; sus nombres de
archivo, sin nada del juego): cada .EXE y .DLL importa lo que faltaba (y
con eso, sus DLL). WIN32 COMPRUEBA de la carpeta tiene que decir «está
todo». Necesita gcc (-m32) y tools/elf2pe.py."""
import os, subprocess, sys

K = 'KERNEL32.dll'
STEAM_K32 = ('GetThreadTimes UnregisterWait RegisterWaitForSingleObject GetNumaHighestNodeNumber DeleteTimerQueueTimer '
             'ChangeTimerQueueTimer CreateTimerQueueTimer GetLogicalProcessorInformation CreateTimerQueue FindFirstFileExW '
             'InterlockedPopEntrySList GetTimeFormatW GetDateFormatW FreeLibraryAndExitThread SystemTimeToTzSpecificLocalTime '
             'PeekNamedPipe InterlockedFlushSList InterlockedPushEntrySList CreateProcessW VirtualAllocEx VirtualProtectEx '
             'VirtualQueryEx ReadProcessMemory WriteProcessMemory GetThreadContext SetThreadContext FlushInstructionCache '
             'CreateFileMappingW MapViewOfFileEx VerSetConditionMask GetProcessId CreateToolhelp32Snapshot Module32FirstW '
             'Module32NextW GetSystemDirectoryW EncodePointer DecodePointer QueueUserWorkItem QueryDepthSList UnregisterWaitEx '
             'GetModuleHandleExW').split()
MOTOR = {K: ['GetProcessTimes'], 'GDI32.dll': 'GetGlyphOutlineA GetCharABCWidthsW AddFontResourceExA RemoveFontResourceExA'.split()}
ARCHIVOS = {
    'HL.EXE': {K: ['GetModuleHandleA', 'LoadLibraryA']},
    'HW.DLL': MOTOR,
    'SW.DLL': MOTOR,
    'SWDS.DLL': MOTOR,
    'VGUI2.DLL': {'SHLWAPI.dll': 'PathFileExistsA StrStrIA PathRemoveFileSpecA SHDeleteKeyA'.split(),
                  'GDI32.dll': MOTOR['GDI32.dll'],
                  'OLE32.dll': 'RevokeDragDrop RegisterDragDrop ReleaseStgMedium'.split()},
    'VSTDLIB.DLL': {K: 'FoldStringW EncodePointer DecodePointer'.split(), 'USER32.dll': ['CharLowerW']},
    'TIER0.DLL': {K: 'DeviceIoControl EncodePointer DecodePointer HeapWalk'.split()},
    'AVCODEC-53.DLL': {K: 'GetThreadContext SetThreadContext'.split()},
    'SDL2.DLL': {'WINMM.dll': 'waveOutGetErrorTextW waveOutGetDevCapsW'.split(),
                 'IMM32.dll': ('ImmGetContext ImmReleaseContext ImmAssociateContext ImmGetCompositionStringW '
                               'ImmSetCompositionStringW ImmGetCandidateListW ImmNotifyIME ImmGetIMEFileNameA').split(),
                 'OLEAUT32.dll': ['SysAllocString@2', 'SysFreeString@6'],
                 K: 'GetSystemPowerStatus OutputDebugStringW FormatMessageW'.split(),
                 'USER32.dll': ('GetRawInputData GetPropW GetClassInfoW MapVirtualKeyW EnumDisplaySettingsW EnumDisplayDevicesW '
                                'ChangeDisplaySettingsExW RegisterRawInputDevices SetWindowRgn SetPropW GetWindowTextLengthW '
                                'RegisterDeviceNotificationW UnregisterDeviceNotification UnregisterClassW '
                                'GetClipboardSequenceNumber').split(),
                 'GDI32.dll': ['CreateDCW'], 'SHELL32.dll': ['DragQueryFileW'], 'OLE32.dll': ['CoSetProxyBlanket']},
    'STEAMCLIENT.DLL': {'IPHLPAPI.dll': ['GetAdaptersInfo'],
                        'WS2_32.dll': 'inet_ntop inet_pton freeaddrinfo InetPtonW WSAConnect getaddrinfo'.split(),
                        'ADVAPI32.dll': ['SystemFunction036'], 'SHELL32.dll': 'SHGetFolderPathW CommandLineToArgvW'.split(),
                        'XINPUT9_1_0.dll': 'XInputGetState XInputGetCapabilities'.split(),
                        'USER32.dll': 'UnregisterClassW SetProcessDPIAware TrackMouseEvent'.split(), K: STEAM_K32,
                        'DWMAPI.dll': 'DwmIsCompositionEnabled DwmGetWindowAttribute DwmSetWindowAttribute'.split()},
    'STEAMCLIENT_LOADER.EXE': {K: 'CreateProcessW GetPrivateProfileStringW GetModuleHandleExW FindFirstFileExW DecodePointer'.split()},
    'BIN/HL2.EXE': {K: 'GetModuleHandleExW OutputDebugStringW'.split()},
}

def main():
    sal, obj = sys.argv[1], sys.argv[2]
    raiz = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    os.makedirs(obj, exist_ok=True)
    for nombre, imp in ARCHIVOS.items():
        base = nombre.replace('/', '_').replace('.', '_').replace('-', '_').lower()
        nombres = [f.split('@')[0] for fs in imp.values() for f in fs]
        c = os.path.join(obj, base + '.c')
        with open(c, 'w') as o:
            o.write('/* lo hace tests/juegos/hlanto.py */\n')
            for f in dict.fromkeys(nombres):
                o.write('extern char %s[];\n' % f)
            o.write('void *const tabla_%s[] = { %s };\n' % (base, ', '.join(dict.fromkeys(nombres))))
            if nombre.endswith('.EXE'):
                o.write('int inicio(void) { return 0; }\n')
        o_ = os.path.join(obj, base + '.o')
        subprocess.check_call(['gcc', '-m32', '-march=i586', '-ffreestanding', '-fno-pic', '-O2', '-c', c, '-o', o_])
        args = []
        for dll, fs in imp.items():
            if dll != K:
                args += ['-i', '%s:%s' % (dll, ','.join(dict.fromkeys(fs)))]
        destino = os.path.join(sal, nombre)
        os.makedirs(os.path.dirname(destino), exist_ok=True)
        subprocess.check_call(['python3', os.path.join(raiz, 'tools', 'elf2pe.py')] + (['--dll'] if nombre.endswith('.DLL') else [])
                              + args + ['-o', destino, o_])
    print('hlanto.py: %d archivos en %s' % (len(ARCHIVOS), sal))

main()
