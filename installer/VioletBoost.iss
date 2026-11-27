#define AppName "Violet Boost"
#define AppVersion "1.1.0"

[Setup]
AppId={{B6F0C2B1-6B1A-4C57-9A53-3D3F6A4E5F10}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Violet Boost
DefaultDirName={autopf}\VioletBoost
DefaultGroupName={#AppName}
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\installer_out
OutputBaseFilename=VioletBoost-Setup
SetupIconFile=..\app.ico
UninstallDisplayIcon={app}\VioletBoost.exe
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
WizardStyle=modern

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "..\dist\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\VioletBoost.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\VioletBoost.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\VioletBoost.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent shellexec

[UninstallRun]
Filename: "schtasks"; Parameters: "/Delete /TN VioletBoost /F"; Flags: runhidden; RunOnceId: "DelAutostart"
