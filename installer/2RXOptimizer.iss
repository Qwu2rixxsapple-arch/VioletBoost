#define AppName "2RX Optimizer"
#define AppVersion "2.0.0"
#define ExeName "2RXOptimizer.exe"

[Setup]
AppId={{9E4B6C1A-2F57-4C8E-B3D1-7A5C0E2F8D64}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=2RX
DefaultDirName={autopf}\2RXOptimizer
DefaultGroupName={#AppName}
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\installer_out
OutputBaseFilename=2RXOptimizer-Setup
SetupIconFile=..\app.ico
UninstallDisplayIcon={app}\{#ExeName}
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
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#ExeName}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#ExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#ExeName}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent shellexec

[UninstallRun]
Filename: "schtasks"; Parameters: "/Delete /TN 2RXOptimizer /F"; Flags: runhidden; RunOnceId: "DelAutostart"
