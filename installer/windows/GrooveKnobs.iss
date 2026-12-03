; Groove Knobs — Windows installer for one plugin (Inno Setup 6).
; Built by scripts/make_installer_win.ps1 -Plugin FF|BT|BW|PP|SIB|KL|SL|CR|HS|BL|DC|HU, or:
;   iscc /DPlugin=BT /DMyAppVersion=0.1.2 /DBuildDir=<...>\BoogieTrio_artefacts\Release installer\windows\GrooveKnobs.iss

#ifndef Plugin
  #define Plugin "FF"
#endif
#if Plugin == "KL"
  #define MyAppName "Kick Lock"
  #define MyFileName "KickLock"
  #define MyAppId "{{D0FA33E8-99A4-4C9B-8869-F2AE1C683C48}"
  #define MyBuildFolder "kick_lock\KickLock_artefacts"
  ; Kick Lock ships with Kick Lock Send (on the kick's track)
  #ifndef SendDir
    #define SendDir "..\..\build-win\plugins\kick_lock_send\KickLockSend_artefacts\Release"
  #endif
#elif Plugin == "HU"
  #define MyAppName "Hands Up"
  #define MyFileName "HandsUp"
  #define MyAppId "{{355D0411-3EA4-4E1C-A410-F1B68474CF15}"
  #define MyBuildFolder "hands_up\HandsUp_artefacts"
#elif Plugin == "DC"
  #define MyAppName "Daft Chunk"
  #define MyFileName "DaftChunk"
  #define MyAppId "{{70F65623-8194-45C1-AEA1-EE00E5157F51}"
  #define MyBuildFolder "daft_chunk\DaftChunk_artefacts"
#elif Plugin == "BL"
  #define MyAppName "Ballroom"
  #define MyFileName "Ballroom"
  #define MyAppId "{{801517DA-1FBD-4EA0-89FA-9B8B803A76FF}"
  #define MyBuildFolder "ballroom\Ballroom_artefacts"
#elif Plugin == "HS"
  #define MyAppName "Head Spin"
  #define MyFileName "HeadSpin"
  #define MyAppId "{{91685611-4D7B-4623-8887-272A2C0F175C}"
  #define MyBuildFolder "headspin\HeadSpin_artefacts"
#elif Plugin == "CR"
  #define MyAppName "Crackle"
  #define MyFileName "Crackle"
  #define MyAppId "{{783AA223-2F5F-4692-8CAB-82D0005AAE69}"
  #define MyBuildFolder "crackle\Crackle_artefacts"
#elif Plugin == "SL"
  #define MyAppName "Slapper"
  #define MyFileName "Slapper"
  #define MyAppId "{{4E12FE91-FBC2-4365-B5EA-7DF528D08177}"
  #define MyBuildFolder "slapper\Slapper_artefacts"
#elif Plugin == "PP"
  #define MyAppName "Pew Pew"
  #define MyFileName "PewPew"
  #define MyAppId "{{A7969E38-1C2F-4467-9340-8E07EA24D4C6}"
  #define MyBuildFolder "pew_pew\PewPew_artefacts"
#elif Plugin == "SIB"
  #define MyAppName "Sing It Back"
  #define MyFileName "SingItBack"
  #define MyAppId "{{6A02801C-62DA-4598-A258-1987E4C95FB3}"
  #define MyBuildFolder "sing_it_back\SingItBack_artefacts"
#elif Plugin == "BT"
  #define MyAppName "Boogie Trio"
  #define MyFileName "BoogieTrio"
  #define MyAppId "{{37F3C7E7-C8E0-4CD8-A030-EB1F2A78579B}"
  #define MyBuildFolder "boogie_trio\BoogieTrio_artefacts"
#elif Plugin == "BW"
  #define MyAppName "Backwash"
  #define MyFileName "Backwash"
  #define MyAppId "{{91974E06-8EC9-4C52-9F5E-440C0D25628B}"
  #define MyBuildFolder "backwash\Backwash_artefacts"
#else
  #define MyAppName "French Filter"
  #define MyFileName "FrenchFilter"
  #define MyAppId "{{052BE9F5-4CAF-4309-A07D-2ED20F62E6A6}"
  #define MyBuildFolder "french_filter\FrenchFilter_artefacts"
#endif
#define MyPublisher "LALZIN"
#ifndef MyAppVersion
  #define MyAppVersion "0.1.12"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build-win\plugins\" + MyBuildFolder + "\Release"
#endif

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyPublisher}
DefaultDirName={autopf}\{#MyPublisher}\{#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=auto
LicenseFile=..\common\LICENSE.txt
OutputDir=..\..\dist
OutputBaseFilename={#MyFileName}-{#MyAppVersion}-Windows-Setup
; the mascot: the installer's icon, and the one in Apps & features
SetupIconFile=icons\{#MyFileName}.ico
UninstallDisplayIcon={app}\{#MyFileName}.ico
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} ({#MyPublisher})
VersionInfoVersion={#MyAppVersion}
VersionInfoCompany={#MyPublisher}
VersionInfoDescription={#MyAppName} installer — by LALZIN, with groove and love

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Types]
Name: "full"; Description: "VST3 plug-in + standalone application"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom
Name: "standalone"; Description: "Standalone application"; Types: full

[Files]
Source: "icons\{#MyFileName}.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\VST3\{#MyAppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#MyAppName}.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
Source: "{#BuildDir}\Standalone\{#MyAppName}.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: standalone
#if Plugin == "KL"
Source: "{#SendDir}\VST3\Kick Lock Send.vst3\*"; DestDir: "{commoncf64}\VST3\Kick Lock Send.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
#endif
Source: "..\common\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\common\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\common\LilitaOne-OFL.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppName}.exe"; Components: standalone

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#MyAppName}.vst3"
#if Plugin == "KL"
Type: filesandordirs; Name: "{commoncf64}\VST3\Kick Lock Send.vst3"
#endif

#if Plugin == "BW"
[CustomMessages]
en.LatencyNote=Backwash starts in LIVE mode (zero latency): it listens to the first bar, keeps it in memory and plays its swell before each hit. Turn LIVE off for the exact mode on any sound (2-second latency, compensated by your DAW on playback).
fr.LatencyNote=Backwash démarre en mode LIVE (zéro latence) : il écoute la première mesure, la garde en mémoire et rejoue son souffle avant chaque coup. Désactive LIVE pour le mode exact sur n'importe quel son (latence de 2 secondes, compensée par le logiciel en lecture).
#endif

[Messages]
en.WelcomeLabel2=This will install {#MyAppName} {#MyAppVersion} on your computer.%n%nby LALZIN — with groove and love ♥
fr.WelcomeLabel2={#MyAppName} {#MyAppVersion} va être installé sur votre ordinateur.%n%nby LALZIN — with groove and love ♥
en.FinishedLabel={#MyAppName} is installed.%n%nIn Ableton Live: Options > Preferences > Plug-Ins, enable "Use VST3 Plug-In System Folders", then Rescan.%n%nby LALZIN — with groove and love ♥
fr.FinishedLabel={#MyAppName} est installé.%n%nDans Ableton Live : Options > Préférences > Plug-Ins, activez « Use VST3 Plug-In System Folders », puis Rescan.%n%nby LALZIN — with groove and love ♥
