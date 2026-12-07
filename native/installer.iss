#ifndef MyAppVersion
#define MyAppVersion "0.1.7"
#endif
#ifndef SourceDir
#error SourceDir must point to the deployed Windows application directory
#endif
#ifndef OutputDir
#error OutputDir must point to the installer output directory
#endif

[Setup]
AppId={{5E065169-799E-4CC6-9EF6-3A46717A93F3}
AppName=SuperSheets Music Native
AppVersion={#MyAppVersion}
AppPublisher=SuperSheets Music
AppPublisherURL=https://github.com/LightMermaid668/SuperSheets-Music-Native
AppUpdatesURL=https://github.com/LightMermaid668/SuperSheets-Music-Native/releases
DefaultDirName={localappdata}\Programs\SuperSheets Music Native
DefaultGroupName=SuperSheets Music Native
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=SuperSheets-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=AppIcon.ico
UninstallDisplayIcon={app}\SuperSheetsNative.exe
CloseApplications=yes

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\SuperSheets Music Native"; Filename: "{app}\SuperSheetsNative.exe"

[Run]
Filename: "{app}\SuperSheetsNative.exe"; Description: "Launch SuperSheets Music Native"; Flags: nowait postinstall skipifsilent
