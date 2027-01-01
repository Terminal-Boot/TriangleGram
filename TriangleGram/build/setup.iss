#define MyAppShortName "TriangleGram"
#define MyAppName "TriangleGram"
#define MyAppPublisher "TriangleGram contributors"
#define MyAppURL "https://github.com/Terminal-Boot/TriangleGram"
#define MyAppExeName "TriangleGram.exe"
#define MyAppId "49D63291-FCF1-42D2-AE5C-8B97630FBA81"
#define CurrentYear GetDateTimeString('yyyy','','')

[Setup]
; NOTE: The value of AppId uniquely identifies this application.
; Do not use the same AppId value in installers for other applications.
; (To generate a new GUID, click Tools | Generate GUID inside the IDE.)
AppId={{{#MyAppId}}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppCopyright={#MyAppPublisher} 2014-{#CurrentYear}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={localappdata}\Programs\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
OutputDir={#ReleasePath}
SetupIconFile={#SourcePath}..\Resources\art\icon256.ico
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\TriangleGram.exe
Compression=lzma
SolidCompression=yes
DisableStartupPrompt=yes
PrivilegesRequired=lowest
VersionInfoVersion={#MyAppVersion}.0
CloseApplications=yes
RestartApplications=no
DisableDirPage=no
DisableProgramGroupPage=no
WizardStyle=modern
#ifndef UnsignedSetup
SignTool=sha256
#endif

#ifndef MyOutputBaseFilename
  #if MyBuildTarget == "winarm"
    #define MyOutputBaseFilename "trianglesetup-arm64." + MyAppVersionFull
  #elif MyBuildTarget == "win64"
    #define MyOutputBaseFilename "trianglesetup-x64." + MyAppVersionFull
  #else
    #define MyOutputBaseFilename "trianglesetup." + MyAppVersionFull
  #endif
#endif
OutputBaseFilename={#MyOutputBaseFilename}

#if MyBuildTarget == "winarm"
  ArchitecturesAllowed="arm64"
  #define ArchModulesFolder "arm64"
  AppVerName={#MyAppName} {#MyAppVersion} arm64
#elif MyBuildTarget == "win64"
  ArchitecturesAllowed="x64compatible"
  ArchitecturesInstallIn64BitMode="x64compatible"
  #define ArchModulesFolder "x64"
  AppVerName={#MyAppName} {#MyAppVersion} 64bit
#else
  #define ArchModulesFolder "x86"
  AppVerName={#MyAppName} {#MyAppVersion} 32bit
#endif

#define ModulesFolder "modules\" + ArchModulesFolder

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "it";      MessagesFile: "compiler:Languages\Italian.isl"
Name: "es";      MessagesFile: "compiler:Languages\Spanish.isl"
Name: "de";      MessagesFile: "compiler:Languages\German.isl"
Name: "nl";      MessagesFile: "compiler:Languages\Dutch.isl"
Name: "pt_BR";   MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "ru";      MessagesFile: "compiler:Languages\Russian.isl"
Name: "fr";      MessagesFile: "compiler:Languages\French.isl"
Name: "ua";      MessagesFile: "compiler:Languages\Ukrainian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

#ifdef ShortcutCheck
Name: "checkonstart"; Description: "{cm:CheckOnStart}"; Flags: unchecked
#endif

[InstallDelete]
Type: files; Name: "{code:PreviousShortcut}"; Check: LauncherShortcut('{code:PreviousShortcut}')
Type: files; Name: "{userdesktop}\{#MyAppShortName}.lnk"; Tasks: not desktopicon; Check: LauncherShortcut('{userdesktop}\{#MyAppShortName}.lnk')
Type: files; Name: "{app}\TriangleGramStart.exe"; Check: HadLauncher

[Files]
#ifdef ShortcutCheck
Source: "{#ReleasePath}\TriangleGramStart.exe"; DestDir: "{app}"; Flags: ignoreversion; Tasks: checkonstart
#endif
Source: "{#ReleasePath}\TriangleGram.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#ReleasePath}\Updater.exe"; DestDir: "{app}"; Flags: ignoreversion
#if MyBuildTarget == "win64"
Source: "{#ReleasePath}\python\*"; DestDir: "{app}\python"; Flags: ignoreversion recursesubdirs
#endif
#if MyBuildTarget != "winarm"
Source: "{#ReleasePath}\{#ModulesFolder}\d3d\d3dcompiler_47.dll"; DestDir: "{app}\{#ModulesFolder}\d3d"; Flags: ignoreversion
#endif
; NOTE: Don't use "Flags: ignoreversion" on any shared system files

#ifdef ShortcutCheck
  #define LaunchExe "{code:LaunchPath}"
#else
  #define LaunchExe "{app}\" + MyAppExeName
#endif

[Icons]
Name: "{group}\{#MyAppShortName}"; Filename: "{app}\{#MyAppExeName}"
#ifdef ShortcutCheck
Name: "{group}\{#MyAppShortName} (GitHub)"; Filename: "{app}\TriangleGramStart.exe"; IconFilename: "{app}\{#MyAppExeName}"; Tasks: checkonstart; Check: not WizardNoIcons
#endif
Name: "{group}\{cm:UninstallProgram,{#MyAppShortName}}"; Filename: "{uninstallexe}"
Name: "{userdesktop}\{#MyAppShortName}"; Filename: "{#LaunchExe}"; IconFilename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{#LaunchExe}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppShortName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[CustomMessages]
CheckOnStart=Check GitHub via the Windows proxy from the desktop shortcut and an extra Start menu shortcut
ru.CheckOnStart=Проверять GitHub через системный прокси при запуске с рабочего стола и отдельным ярлыком в меню «Пуск»
NewerVersion=A newer version of TriangleGram is already installed in this folder.
ru.NewerVersion=В этой папке уже установлена более новая версия TriangleGram.

[Code]
const UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#MyAppId}}_is1';

function PreviousShortcut(Param: String): String;
var
  Group: String;
begin
  if RegQueryStringValue(HKEY_CURRENT_USER, UninstallKey, 'Inno Setup: Icon Group', Group) and
     (Group <> '') and (Pos(':', Group) = 0) and (Pos('/', Group) = 0) and
     (Pos('\..\', '\' + Group + '\') = 0) then
    Result := ExpandConstant('{userprograms}\') + Group
  else
    Result := ExpandConstant('{group}');
  Result := AddBackslash(Result) + '{#MyAppShortName} (GitHub).lnk';
end;

function HadLauncher: Boolean;
var
  PreviousDir: String;
begin
  Result := RegQueryStringValue(HKEY_CURRENT_USER, UninstallKey, 'InstallLocation', PreviousDir) and
    (CompareText(AddBackslash(PreviousDir), ExpandConstant('{app}\')) = 0) and
    FileExists(ExpandConstant('{app}\TriangleGramStart.exe'));
end;

function LauncherShortcut(Path: String): Boolean;
var
  Shell, Link: Variant;
begin
  Result := False;
  Path := ExpandConstant(Path);
  if not HadLauncher or not FileExists(Path) then
    Exit;
  try
    Shell := CreateOleObject('WScript.Shell');
    Link := Shell.CreateShortcut(Path);
    Result := CompareText(Link.TargetPath, ExpandConstant('{app}\TriangleGramStart.exe')) = 0;
  except
    Log(GetExceptionMessage);
  end;
end;

#ifdef ShortcutCheck
function LaunchPath(Param: String): String;
begin
  if WizardIsTaskSelected('checkonstart') then
    Result := ExpandConstant('{app}\TriangleGramStart.exe')
  else
    Result := ExpandConstant('{app}\{#MyAppExeName}');
end;
#endif
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Installed, Incoming: Int64;
begin
  Result := '';
  if GetPackedVersion(ExpandConstant('{app}\{#MyAppExeName}'), Installed) and
     StrToVersion('{#MyAppVersion}.0', Incoming) and
     (ComparePackedVersion(Installed, Incoming) > 0) then
    Result := CustomMessage('NewerVersion');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var ResultCode: Integer;
begin
  if CurUninstallStep = usUninstall then
  begin
    Exec(ExpandConstant('{app}\{#MyAppExeName}'), '-cleanup', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  end;
end;

const CSIDL_DESKTOPDIRECTORY = $0010;
      CSIDL_COMMON_DESKTOPDIRECTORY = $0019;

procedure CurStepChanged(CurStep: TSetupStep);
var ResultCode: Integer;
    HasOldKey: Boolean;
    HasNewKey: Boolean;
    HasOldLnk: Boolean;
    HasNewLnk: Boolean;
    UserDesktopLnk: String;
    CommonDesktopLnk: String;
begin
  if CurStep = ssPostInstall then
  begin
    HasNewKey := RegKeyExists(HKEY_CURRENT_USER, 'Software\Wow6432Node\Microsoft\Windows\CurrentVersion\Uninstall\{{#MyAppId}}_is1') or RegKeyExists(HKEY_CURRENT_USER, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#MyAppId}}_is1');
    HasOldKey := RegKeyExists(HKEY_LOCAL_MACHINE, 'SOFTWARE\Wow6432Node\Microsoft\Windows\CurrentVersion\Uninstall\{{#MyAppId}}_is1') or RegKeyExists(HKEY_LOCAL_MACHINE, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{{#MyAppId}}_is1');
    UserDesktopLnk := ExpandFileName(GetShellFolderByCSIDL(CSIDL_DESKTOPDIRECTORY, False) + '\{#MyAppShortName}.lnk');
    CommonDesktopLnk := ExpandFileName(GetShellFolderByCSIDL(CSIDL_COMMON_DESKTOPDIRECTORY, False) + '\{#MyAppShortName}.lnk');
    HasNewLnk := FileExists(UserDesktopLnk);
    HasOldLnk := FileExists(CommonDesktopLnk) and (UserDesktopLnk <> CommonDesktopLnk);
    if (HasOldKey and HasNewKey) or (HasOldLnk and HasNewLnk) then
    begin
      if (GetWindowsVersion >= $06000000) then // Vista or later
        ShellExec('runas', ExpandConstant('{app}\{#MyAppExeName}'), '-fixprevious', '', SW_SHOW, ewWaitUntilTerminated, ResultCode)
      else
        ShellExec('', ExpandConstant('{app}\{#MyAppExeName}'), '-fixprevious', '', SW_SHOW, ewWaitUntilTerminated, ResultCode);
    end;
  end;
end;
