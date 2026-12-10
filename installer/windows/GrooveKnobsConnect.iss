; Groove Knobs Connect — Windows installer (Inno Setup 6).
; Built by scripts/make_installer_win.ps1 -Plugin Connect, or:
;   iscc /DMyAppVersion=0.1.0 /DConnectDir=<...>\GrooveKnobsConnect_artefacts\Release installer\windows\GrooveKnobsConnect.iss
; Fixed place (the plug-ins look for it there, apps/connect/Source/ConnectLocation.h):
;   {commonpf64}\Groove Knobs\Groove Knobs Connect\Groove Knobs Connect.exe
; Same files and registry keys as the suite installer's "connect" component.

#define MyAppName "Groove Knobs Connect"
#define MyPublisher "LALZIN"
#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif
#ifndef ConnectDir
  #define ConnectDir "..\..\build-win\apps\connect\GrooveKnobsConnect_artefacts\Release"
#endif
#define MyExe "{commonpf64}\Groove Knobs\Groove Knobs Connect\Groove Knobs Connect.exe"

[Setup]
AppId={{284EEE0B-FDC5-4E39-A27A-E98D53ADE102}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyPublisher}
DefaultDirName={commonpf64}\Groove Knobs\Groove Knobs Connect
DisableDirPage=yes
DisableProgramGroupPage=yes
LicenseFile=..\common\LICENSE.txt
OutputDir=..\..\dist
OutputBaseFilename=GrooveKnobsConnect-{#MyAppVersion}-Windows-Setup
SetupIconFile=icons\GrooveKnobs.ico
UninstallDisplayIcon={app}\Groove Knobs Connect.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} ({#MyPublisher})
VersionInfoVersion={#MyAppVersion}
VersionInfoCompany={#MyPublisher}
VersionInfoDescription=Groove Knobs Connect installer — by LALZIN, with groove and love
; close a running Connect before replacing it
CloseApplications=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#ConnectDir}\Groove Knobs Connect.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\common\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\common\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\common\LilitaOne-OFL.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Groove Knobs\Groove Knobs Connect"; Filename: "{app}\Groove Knobs Connect.exe"

[Registry]
; gkconnect://plugin/<slug> opens Connect on a plug-in (the plug-ins' update button)
Root: HKLM; Subkey: "Software\Classes\gkconnect"; ValueType: string; ValueName: ""; ValueData: "URL:Groove Knobs Connect"; Flags: uninsdeletekey
Root: HKLM; Subkey: "Software\Classes\gkconnect"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKLM; Subkey: "Software\Classes\gkconnect\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: """{#MyExe}"",0"
Root: HKLM; Subkey: "Software\Classes\gkconnect\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{#MyExe}"" ""%1"""

[Run]
Filename: "{app}\Groove Knobs Connect.exe"; Description: "{cm:LaunchProgram,Groove Knobs Connect}"; Flags: postinstall nowait skipifsilent

[Messages]
en.WelcomeLabel2=This will install Groove Knobs Connect {#MyAppVersion}: the app that installs, updates and uninstalls the Groove Knobs plug-ins.%n%nby LALZIN — with groove and love ♥
fr.WelcomeLabel2=Groove Knobs Connect {#MyAppVersion} va être installé : l'application qui installe, met à jour et désinstalle les plugins Groove Knobs.%n%nby LALZIN — with groove and love ♥
