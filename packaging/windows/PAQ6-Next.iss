#define MyAppName "PAQ6-Next"
#define MyAppVersion "0.1.0"
#define MyAppPublisher "PAQ6-Next"
[Setup]
AppId={{D8D24E13-1D4A-4E21-9B9A-6F7D6E6C6A10}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\PAQ6-Next
DefaultGroupName=PAQ6-Next
OutputDir=..\..\build
OutputBaseFilename=PAQ6-Next-Setup-x64
ArchitecturesInstallIn64BitMode=x64
ArchitecturesAllowed=x64
PrivilegesRequired=lowest
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\PAQ6NextDashboard.exe
[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"
[Files]
Source: "..\..\build\installer-stage\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{group}\PAQ6-Next"; Filename: "{app}\PAQ6NextDashboard.exe"
Name: "{autodesktop}\PAQ6-Next"; Filename: "{app}\PAQ6NextDashboard.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\PAQ6NextDashboard.exe"; Description: "Launch PAQ6-Next"; Flags: nowait postinstall skipifsilent
