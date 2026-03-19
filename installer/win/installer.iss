; WavCult AutoTune — Inno Setup Installer Script
; Compile with Inno Setup 6+ (https://jrsoftware.org/isinfo.php)
;
; Prerequisites: Build the plugin with CMake first:
;   cmake -B build -G "Visual Studio 17 2022" -A x64
;   cmake --build build --config Release

#define MyAppName "WavCult AutoTune"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "WavCult"
#define MyAppURL "https://github.com/wavcultcyber"

[Setup]
AppId={{A1B2C3D4-E5F6-7890-ABCD-EF1234567890}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={commonpf}\WavCult\AutoTune
DefaultGroupName={#MyAppPublisher}
AllowNoIcons=yes
OutputDir=..\..\installer\output
OutputBaseFilename=WavCultAutoTune-{#MyAppVersion}-Windows
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesInstallIn64BitMode=x64compatible
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\uninstall.ico
LicenseFile=
PrivilegesRequired=admin

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full installation"
Name: "vst3only"; Description: "VST3 only"

[Components]
Name: "vst3"; Description: "VST3 Plugin"; Types: full vst3only; Flags: fixed
Name: "standalone"; Description: "Standalone Application"; Types: full

[Files]
; VST3 Plugin — install to system VST3 folder
Source: "..\..\build\WavCultAutoTune_artefacts\Release\VST3\WavCult AutoTune.vst3\*"; \
    DestDir: "{commoncf}\VST3\WavCult AutoTune.vst3"; \
    Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

; Standalone app (optional)
Source: "..\..\build\WavCultAutoTune_artefacts\Release\Standalone\WavCult AutoTune.exe"; \
    DestDir: "{app}"; Components: standalone; Flags: ignoreversion; \
    Check: FileExists(ExpandConstant('{#SetupSetting("SourceDir")}\..\..\build\WavCultAutoTune_artefacts\Release\Standalone\WavCult AutoTune.exe'))

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\WavCult AutoTune.exe"; Components: standalone
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"

[Run]
; Rescan plugins in common hosts (optional, informational)
Filename: "{cmd}"; Parameters: "/c echo Plugin installed to {commoncf}\VST3\"; \
    Description: "VST3 installed"; Flags: runhidden

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf}\VST3\WavCult AutoTune.vst3"

[Messages]
WelcomeLabel2=This will install {#MyAppName} {#MyAppVersion} on your computer.%n%nThe VST3 plugin will be installed to:%n  C:\Program Files\Common Files\VST3\%n%nPlease close any DAWs before continuing.
FinishedLabel=Setup has finished installing {#MyAppName}.%n%nOpen your DAW and rescan for plugins to find "{#MyAppName}".
