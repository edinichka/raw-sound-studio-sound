; RSR installer (Inno Setup 6). Build: build_installer.bat in the repository root.
#define BuildDir "..\build"
#define HubExe BuildDir + "\Our360Hub_artefacts\Release\RSR Hub.exe"
; The version has one source: project(... VERSION x.y.z) in CMakeLists.txt.
#define AppVer GetStringFileInfo(HubExe, "ProductVersion")

[Setup]
; Never change AppId: updates and the uninstaller find the installed copy by it.
AppId={{D1C3B7A2-6E54-4F0B-9A38-52E7C0F4B961}
AppName=RSR
AppVersion={#AppVer}
AppVerName=RSR {#AppVer}
AppPublisher=RSR
DefaultDirName={autopf}\RSR
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile=rsr.ico
UninstallDisplayIcon={app}\rsr.ico
OutputDir=Output
OutputBaseFilename=RSR-Setup-{#AppVer}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; Asks to close programs that hold our files (Studio One keeps loaded .vst3 files open).
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.vst3
RestartApplications=no

[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "{cm:FullType}"
Name: "custom"; Description: "{cm:CustomType}"; Flags: iscustom

[Components]
Name: "hub"; Description: "RSR Hub"; Types: full
Name: "strip"; Description: "RSR Strip (VST3)"; Types: full
Name: "bus"; Description: "RSR Bus (VST3)"; Types: full

[CustomMessages]
ru.FullType=Полная установка
en.FullType=Full installation
ru.CustomType=Выборочная установка
en.CustomType=Custom installation

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: hub; Flags: unchecked

[Files]
Source: "rsr.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#HubExe}"; DestDir: "{app}"; Components: hub; Flags: ignoreversion
Source: "{#BuildDir}\OwnStrip_artefacts\Release\VST3\RSR Strip.vst3\*"; DestDir: "{commoncf64}\VST3\RSR Strip.vst3"; Components: strip; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\OwnBus_artefacts\Release\VST3\RSR Bus.vst3\*"; DestDir: "{commoncf64}\VST3\RSR Bus.vst3"; Components: bus; Flags: ignoreversion recursesubdirs createallsubdirs

; User settings (%APPDATA%\Our360) are not listed here, so uninstalling leaves them alone.
[Icons]
Name: "{autoprograms}\RSR Hub"; Filename: "{app}\RSR Hub.exe"; Components: hub
Name: "{autodesktop}\RSR Hub"; Filename: "{app}\RSR Hub.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\RSR Hub.exe"; Description: "{cm:LaunchProgram,RSR Hub}"; Components: hub; Flags: nowait postinstall skipifsilent unchecked
