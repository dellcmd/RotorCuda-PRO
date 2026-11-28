; ============================================================================
; RotorCuda-PRO v2.0 — Universal Windows x64 Installer (Inno Setup 6)
; Compatible with Windows 7 SP1 / 8 / 8.1 / 10 / 11 (64-bit)
; ============================================================================

#define MyAppName "RotorCuda-PRO"
#define MyAppVersion "2.0.0"
#define MyAppPublisher "dellcmd"
#define MyAppURL "https://github.com/dellcmd/RotorCuda-PRO"
#define MyAppExeName "RotorCuda-PRO.exe"

[Setup]
AppId={{8E9F4A12-3D4C-4B8F-9A2E-7C5D1B6E3A01}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} v{#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=RotorCuda-PRO-v2.0-Windows-x64-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
MinVersion=6.1sp1
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ChangesEnvironment=yes
DisableProgramGroupPage=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "addtopath"; Description: "Add RotorCuda-PRO and BinSort to Windows PATH (run from any terminal)"; GroupDescription: "System Integration:"

[Files]
Source: "..\dist\RotorCuda-PRO-Windows-x64\RotorCuda-PRO.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\RotorCuda-PRO-Windows-x64\supervisor.py"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\RotorCuda-PRO-Windows-x64\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\RotorCuda-PRO-Windows-x64\WINDOWS_GUIDE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\RotorCuda-PRO-Windows-x64\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\RotorCuda-PRO-Windows-x64\*.bat"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\RotorCuda-PRO-Windows-x64\BinSort\*"; DestDir: "{app}\BinSort"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Start Puzzle 71 Persistent Auto-Mode"; Filename: "{app}\Start_Puzzle71_AutoMode.bat"; WorkingDir: "{app}"
Name: "{group}\Multi-Address Mode (BinSort Helper)"; Filename: "{app}\Start_MultiAddress_BinSort.bat"; WorkingDir: "{app}"
Name: "{group}\Check GPU & Run Self-Test"; Filename: "{app}\Check_GPU_And_Benchmark.bat"; WorkingDir: "{app}"
Name: "{group}\Open RotorCuda-PRO Command Prompt"; Filename: "{app}\Open_CLI.bat"; WorkingDir: "{app}"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\RotorCuda-PRO (Puzzle 71 Auto-Mode)"; Filename: "{app}\Start_Puzzle71_AutoMode.bat"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{autodesktop}\RotorCuda-PRO (Command Prompt)"; Filename: "{app}\Open_CLI.bat"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Check_GPU_And_Benchmark.bat"; Description: "Verify NVIDIA GPU & Run Math Self-Check Now"; Flags: postinstall shellexec skipifsilent unchecked

[Code]
function EnvRootKey: Integer;
begin
  if IsAdminInstallMode then
    Result := HKEY_LOCAL_MACHINE
  else
    Result := HKEY_CURRENT_USER;
end;

function EnvSubKeyName: string;
begin
  if IsAdminInstallMode then
    Result := 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment'
  else
    Result := 'Environment';
end;

procedure AddDirToPath(DirToAdd: string);
var
  Paths: string;
begin
  if not RegQueryStringValue(EnvRootKey, EnvSubKeyName, 'Path', Paths) then
    Paths := '';
  if Pos(';' + Uppercase(DirToAdd) + ';', ';' + Uppercase(Paths) + ';') = 0 then
  begin
    if (Length(Paths) > 0) and (Paths[Length(Paths)] <> ';') then
      Paths := Paths + ';';
    Paths := Paths + DirToAdd;
    RegWriteExpandStringValue(EnvRootKey, EnvSubKeyName, 'Path', Paths);
  end;
end;

procedure RemoveDirFromPath(DirToRemove: string);
var
  Paths, UpperPaths, Target: string;
  P: Integer;
begin
  if not RegQueryStringValue(EnvRootKey, EnvSubKeyName, 'Path', Paths) then
    Exit;
  UpperPaths := ';' + Uppercase(Paths) + ';';
  Target := ';' + Uppercase(DirToRemove) + ';';
  P := Pos(Target, UpperPaths);
  if P > 0 then
  begin
    Delete(Paths, P, Length(DirToRemove) + 1);
    if (Length(Paths) > 0) and (Paths[Length(Paths)] = ';') then
      Delete(Paths, Length(Paths), 1);
    RegWriteExpandStringValue(EnvRootKey, EnvSubKeyName, 'Path', Paths);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and WizardIsTaskSelected('addtopath') then
  begin
    AddDirToPath(ExpandConstant('{app}'));
    AddDirToPath(ExpandConstant('{app}\BinSort'));
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
  begin
    RemoveDirFromPath(ExpandConstant('{app}'));
    RemoveDirFromPath(ExpandConstant('{app}\BinSort'));
  end;
end;
