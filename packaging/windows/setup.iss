; The launcher's installer (Inno Setup 6 or 7). build.ps1 -Package passes:
;   /DAppVersion=1.2.3 /DStage=<folder with the deployed launcher> /DOut=<folder>
; It installs per user, so updating never asks for administrator rights.

#define AppName "Resident Evil Decomp Launcher"
#define AppExe "relauncher.exe"

[Setup]
AppId={{0C0D0B45-8A53-4D61-9B0B-5C8A6E0C21F7}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Resident Evil Decomp
AppPublisherURL=https://github.com/ecruells/resident-evil-decomp-launcher
DefaultDirName={localappdata}\Programs\{#AppName}
DisableProgramGroupPage=yes
DefaultGroupName={#AppName}
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.18362
OutputDir={#Out}
OutputBaseFilename=resident-evil-decomp-launcher-{#AppVersion}-windows-x64-setup
SetupIconFile=icon.ico
UninstallDisplayIcon={app}\{#AppExe}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\..\LICENSE
CloseApplications=yes
RestartApplications=no

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[InstallDelete]
; An update may drop files; nothing of the player's is in this folder.
Type: filesandordirs; Name: "{app}\qml"

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
; The launcher's own update runs this silently and wants to come back.
Filename: "{app}\{#AppExe}"; Flags: nowait; Check: Relaunch

[Code]
function Relaunch: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/RELAUNCH') = 0 then
      Result := True;
end;
