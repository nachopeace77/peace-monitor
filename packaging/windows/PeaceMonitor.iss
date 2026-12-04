; Peace Monitor - Peace Audio Labs
; Windows installer (Inno Setup). Built automatically by CMake on Windows:
;   ISCC /DAppVersion=1.1.0 /DSrcDir=<...\PeaceMonitor_artefacts\Release\VST3> /O<output> PeaceMonitor.iss
; Installs "Peace Monitor.vst3" into C:\Program Files\Common Files\VST3 and registers an uninstaller.

#ifndef AppVersion
  #define AppVersion "1.1.0"
#endif
#ifndef SrcDir
  #define SrcDir "..\..\build\PeaceMonitor_artefacts\Release\VST3"
#endif
#define Art AddBackslash(SourcePath) + "..\artwork\"

[Setup]
AppId={{D4625915-E234-5F18-A2D3-0871F6BC4C2E}
AppName=Peace Monitor
AppVersion={#AppVersion}
AppVerName=Peace Monitor {#AppVersion}
AppPublisher=Peace Audio Labs
AppCopyright=Copyright (c) Peace Audio Labs
VersionInfoVersion={#AppVersion}
VersionInfoCompany=Peace Audio Labs
VersionInfoDescription=Peace Monitor installer
; The uninstaller lives here; the plug-in itself goes to the standard VST3 folder.
DefaultDirName={commonpf64}\Peace Audio Labs\Peace Monitor
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
; Dark graphite wizard (Inno Setup 6.6+ / 7): near-black background, gold artwork
WizardStyle=modern dark
WizardBackColor=#111113
Compression=lzma2
SolidCompression=yes
OutputBaseFilename=PeaceMonitor-{#AppVersion}-Windows-Installer
UninstallDisplayName=Peace Monitor {#AppVersion} (VST3)
ShowLanguageDialog=no
LanguageDetectionMethod=uilanguage
; Ask to close the DAW if it is using the plug-in
CloseApplications=yes
RestartApplications=no
; Graphite + gold artwork (packaging/artwork), used when present
#if FileExists(Art + "win_wizard_164.bmp")
WizardImageFile={#Art}win_wizard_164.bmp,{#Art}win_wizard_246.bmp,{#Art}win_wizard_328.bmp
WizardImageStretch=no
#endif
#if FileExists(Art + "win_small_55.bmp")
WizardSmallImageFile={#Art}win_small_55.bmp,{#Art}win_small_83.bmp,{#Art}win_small_110.bmp
#endif
#if FileExists(Art + "PeaceMonitor.ico")
SetupIconFile={#Art}PeaceMonitor.ico
UninstallDisplayIcon={app}\unins000.exe
#endif

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
spanish.WelcomeLabel2=Este asistente instalará Peace Monitor {#AppVersion} (VST3) de Peace Audio Labs.%n%nEl plugin se copiará en:%nC:\Program Files\Common Files\VST3%n%nSi ya tenías una versión anterior, se reemplazará automáticamente.%n%nCierra tu DAW antes de continuar.
english.WelcomeLabel2=This wizard will install Peace Monitor {#AppVersion} (VST3) by Peace Audio Labs.%n%nThe plug-in will be copied to:%nC:\Program Files\Common Files\VST3%n%nAny previous version will be replaced automatically.%n%nPlease close your DAW before continuing.
spanish.FinishedLabel=Peace Monitor está instalado.%n%nAbre tu DAW, vuelve a escanear los plugins si hace falta y búscalo en Peace Audio Labs > Peace Monitor.
english.FinishedLabel=Peace Monitor is installed.%n%nOpen your DAW, rescan plug-ins if needed and look for Peace Audio Labs > Peace Monitor.

[InstallDelete]
; Remove any previous copy first so no stale files remain inside the bundle
Type: filesandordirs; Name: "{commoncf64}\VST3\Peace Monitor.vst3"

[Files]
Source: "{#SrcDir}\Peace Monitor.vst3\*"; DestDir: "{commoncf64}\VST3\Peace Monitor.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Peace Monitor.vst3"
