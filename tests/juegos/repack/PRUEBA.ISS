; (REPACK) Instalador de prueba: Inno Setup + ISDone.dll + unarc.dll de FreeArc, como
; los «repack» (castel/pruebas_repack.sh lo compila con ISCC.EXE DENTRO de
; Hispa-Pentium). ISDone.dll no se puede repartir: la baja solo para la prueba
; tests/thirdparty/fetch_repack.sh. Los nombres de ISDone, los de su documentación.
; Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
[Setup]
AppName=PruebaISDone
AppVersion=1.0
DefaultDirName=C:\ISDEST
DisableProgramGroupPage=yes
OutputDir=C:\IS
OutputBaseFilename=ISPRUEBA
Compression=none
Uninstallable=no
PrivilegesRequired=none

[Files]
Source: "C:\IS\ISDone.dll"; Flags: dontcopy
Source: "C:\IS\unarc.dll"; Flags: dontcopy

[Code]
type
  TCallback = function(OveralPct, CurrentPct: Integer; CurrentFile, TimeStr1, TimeStr2, TimeStr3: PAnsiChar): Longword;

function ISDoneInit(RecordFileName: AnsiString; TimeType, Comp1, Comp2, Comp3: Cardinal; WinHandle, NeededMem: Longint; callback: TCallback): Boolean;
  external 'ISDoneInit@files:ISDone.dll stdcall delayload';
function ISArcExtract(CurComponent: Cardinal; PctOfTotal: Double; InName, OutPath, ExtractedPath: AnsiString; DeleteInFile: Boolean; Password, CfgFile, WorkPath: AnsiString; ExtractPCF: Boolean): Boolean;
  external 'ISArcExtract@files:ISDone.dll stdcall delayload';

function ProgressCallback(OveralPct, CurrentPct: Integer; CurrentFile, TimeStr1, TimeStr2, TimeStr3: PAnsiChar): Longword;
begin
  Log('ISPRUEBA: progreso ' + IntToStr(OveralPct) + ' ' + IntToStr(CurrentPct));
  Result := 0;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var r: Boolean;
begin
  if CurStep = ssInstall then begin
    ExtractTemporaryFile('unarc.dll');
    Log('ISPRUEBA: tmp=' + ExpandConstant('{tmp}'));
    r := ISDoneInit(ExpandConstant('{tmp}\records.inf'), 0, 0, 0, 0, 0, 16, @ProgressCallback);
    Log('ISPRUEBA: ISDoneInit=' + IntToStr(Ord(r)));
    r := ISArcExtract(0, 100, ExpandConstant('{src}\TEST.ARC'), ExpandConstant('{app}'), '', False, '', '', ExpandConstant('{tmp}'), False);
    Log('ISPRUEBA: ISArcExtract=' + IntToStr(Ord(r)));
  end;
end;
