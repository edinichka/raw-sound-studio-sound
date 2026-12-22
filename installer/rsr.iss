; RSR installer (Inno Setup 6). Build: build_installer.bat in the repository root.
#define BuildDir "..\build"
#define HubExe BuildDir + "\Our360Hub_artefacts\Release\RSR Hub.exe"
; The version has one source: project(... VERSION x.y.z) in CMakeLists.txt.
#define AppVer GetStringFileInfo(HubExe, "ProductVersion")

; Never change AppId: updates and the uninstaller find the installed copy by it.
#define AppGuid "{D1C3B7A2-6E54-4F0B-9A38-52E7C0F4B961}"

; Two folders, each with its own page after the components page (see [Code]):
;   hub       default C:\Program Files\RSR                         silent: /DIR="..."
;   plug-ins  default C:\Program Files\Common Files\VST3\RSR       silent: /VSTDIR="..."

[Setup]
AppId={{#AppGuid}
AppName=RSR
AppVersion={#AppVer}
AppVerName=RSR {#AppVer}
AppPublisher=RSR
AppSupportURL=https://github.com/edinichka/raw-sound-studio-sound
DefaultDirName={autopf}\RSR
; The built-in folder page always comes before the components page; HubPage in [Code] replaces it.
DisableDirPage=yes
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
Name: "uk"; MessagesFile: "compiler:Languages\Ukrainian.isl"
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
uk.FullType=Повне встановлення
en.FullType=Full installation
ru.CustomType=Выборочная установка
uk.CustomType=Вибіркове встановлення
en.CustomType=Custom installation
ru.HubPageTitle=Папка RSR Hub
uk.HubPageTitle=Папка RSR Hub
en.HubPageTitle=RSR Hub folder
ru.HubPageDesc=Куда установить программу RSR Hub?
uk.HubPageDesc=Куди встановити програму RSR Hub?
en.HubPageDesc=Where should the RSR Hub program be installed?
ru.HubPageText=RSR Hub будет установлен в эту папку. Папка для плагинов выбирается отдельно.
uk.HubPageText=RSR Hub буде встановлено в цю папку. Папка для плагінів вибирається окремо.
en.HubPageText=RSR Hub will be installed in this folder. The plug-in folder is chosen separately.
ru.VstPageTitle=Папка плагинов VST3
uk.VstPageTitle=Папка плагінів VST3
en.VstPageTitle=VST3 plug-in folder
ru.VstPageDesc=Куда установить RSR Strip и RSR Bus?
uk.VstPageDesc=Куди встановити RSR Strip і RSR Bus?
en.VstPageDesc=Where should RSR Strip and RSR Bus be installed?
ru.VstPageText=Studio One сама ищет плагины в папке C:\Program Files\Common Files\VST3 и во вложенных папках.%n%nЕсли выбрать другую папку, добавьте её в настройках Studio One в список папок VST-плагинов.
uk.VstPageText=Studio One сама шукає плагіни в папці C:\Program Files\Common Files\VST3 та її підпапках.%n%nЯкщо вибрати іншу папку, додайте її до списку папок VST-плагінів у налаштуваннях Studio One.
en.VstPageText=Studio One looks for plug-ins in C:\Program Files\Common Files\VST3 and its subfolders by itself.%n%nIf you choose another folder, add it to the VST plug-in locations in the Studio One settings.
ru.ReadyHub=Папка RSR Hub:
uk.ReadyHub=Папка RSR Hub:
en.ReadyHub=RSR Hub folder:
ru.ReadyVst=Папка плагинов VST3:
uk.ReadyVst=Папка плагінів VST3:
en.ReadyVst=VST3 plug-in folder:
ru.OldDevFound=В папке плагинов есть старые версии:%n%n%1%nУ них те же внутренние коды, что у RSR Strip и RSR Bus, поэтому Studio One может загрузить старую версию вместо новой.%n%nПеренесите их из этой папки в другое место. Программа установки их не удаляет.
uk.OldDevFound=У папці плагінів є старі версії:%n%n%1%nВони мають ті самі внутрішні коди, що й RSR Strip та RSR Bus, тому Studio One може завантажити стару версію замість нової.%n%nПеремістіть їх із цієї папки в інше місце. Програма встановлення їх не видаляє.
en.OldDevFound=The plug-in folder contains old versions:%n%n%1%nThey have the same internal codes as RSR Strip and RSR Bus, so Studio One may load the old version instead of the new one.%n%nPlease move them out of this folder. Setup does not delete them.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: hub; Flags: unchecked

; Upgrades leave no second copy. Only these exact names are deleted, and only for selected components:
;  - version 0.1.0 put the bundles directly in Common Files\VST3;
;  - the previous folder, when another one is chosen now.
[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\RSR Strip.vst3"; Components: strip
Type: filesandordirs; Name: "{commoncf64}\VST3\RSR Bus.vst3"; Components: bus
Type: filesandordirs; Name: "{code:PrevStripDir}\RSR Strip.vst3"; Components: strip; Check: StripMoved
Type: filesandordirs; Name: "{code:PrevBusDir}\RSR Bus.vst3"; Components: bus; Check: BusMoved
Type: files; Name: "{code:PrevHubDir}\RSR Hub.exe"; Components: hub; Check: HubMoved
Type: dirifempty; Name: "{code:PrevHubDir}"; Components: hub; Check: HubMoved

[Files]
Source: "rsr.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "{#HubExe}"; DestDir: "{app}"; Components: hub; Flags: ignoreversion
Source: "{#BuildDir}\OwnStrip_artefacts\Release\VST3\RSR Strip.vst3\*"; DestDir: "{code:VstDir}\RSR Strip.vst3"; Components: strip; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\OwnBus_artefacts\Release\VST3\RSR Bus.vst3\*"; DestDir: "{code:VstDir}\RSR Bus.vst3"; Components: bus; Flags: ignoreversion recursesubdirs createallsubdirs

; User settings (%APPDATA%\Our360) are not listed here, so uninstalling leaves them alone.
[Icons]
Name: "{autoprograms}\RSR Hub"; Filename: "{app}\RSR Hub.exe"; Components: hub
Name: "{autodesktop}\RSR Hub"; Filename: "{app}\RSR Hub.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\RSR Hub.exe"; Description: "{cm:LaunchProgram,RSR Hub}"; Components: hub; Flags: nowait postinstall skipifsilent unchecked

[Code]
const
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#AppGuid}_is1';

var
  HubPage, VstPage: TInputDirWizardPage;
  OldDevWarned: Boolean;
  OldStripDir, OldBusDir, OldHubDir: String;

{ ---- Previous installation ('' = none) ----
  Read once at the start: Setup rewrites this registry key before RegisterPreviousData. }

procedure ReadPreviousFolders;
begin
  OldStripDir := GetPreviousData('StripDir', '');
  OldBusDir := GetPreviousData('BusDir', '');
  OldHubDir := '';
  RegQueryStringValue(HKA, UninstallKey, 'Inno Setup: App Path', OldHubDir);
end;

function PrevStripDir(Param: String): String;
begin
  Result := OldStripDir;
end;

function PrevBusDir(Param: String): String;
begin
  Result := OldBusDir;
end;

function PrevHubDir(Param: String): String;
begin
  Result := OldHubDir;
end;

{ ---- Chosen folders ---- }

function VstDir(Param: String): String;
begin
  Result := RemoveBackslashUnlessRoot(Trim(VstPage.Values[0]));
end;

function Moved(const Prev, Now: String): Boolean;
begin
  Result := (Prev <> '') and
    (CompareText(RemoveBackslashUnlessRoot(Prev), RemoveBackslashUnlessRoot(Now)) <> 0);
end;

function StripMoved: Boolean;
begin
  Result := Moved(PrevStripDir(''), VstDir(''));
end;

function BusMoved: Boolean;
begin
  Result := Moved(PrevBusDir(''), VstDir(''));
end;

function HubMoved: Boolean;
begin
  Result := Moved(PrevHubDir(''), WizardDirValue);
end;

function HubSelected: Boolean;
begin
  Result := WizardIsComponentSelected('hub');
end;

function PluginsSelected: Boolean;
begin
  Result := WizardIsComponentSelected('strip or bus');
end;

{ ---- Wizard pages ---- }

function InitialVstDir: String;
begin
  Result := ExpandConstant('{param:VSTDIR|}');
  if (Result <> '') and (Length(ExtractFileDrive(Result)) < 2) then
  begin
    Log('/VSTDIR is not a full path, ignored: ' + Result);
    Result := '';
  end;
  if Result = '' then
    Result := PrevStripDir('');
  if Result = '' then
    Result := PrevBusDir('');
  if Result = '' then
    Result := ExpandConstant('{commoncf64}\VST3\RSR');
end;

procedure InitializeWizard;
begin
  ReadPreviousFolders;

  HubPage := CreateInputDirPage(wpSelectComponents, CustomMessage('HubPageTitle'),
    CustomMessage('HubPageDesc'), CustomMessage('HubPageText'), True, 'RSR');
  HubPage.Add('');
  HubPage.Values[0] := WizardDirValue;   { default, previous folder or /DIR= }

  VstPage := CreateInputDirPage(HubPage.ID, CustomMessage('VstPageTitle'),
    CustomMessage('VstPageDesc'), CustomMessage('VstPageText'), False, '');
  VstPage.Add('');
  VstPage.Values[0] := InitialVstDir;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := ((PageID = HubPage.ID) and not HubSelected) or
            ((PageID = VstPage.ID) and not PluginsSelected);
end;

{ The "Our360 ... Dev" test builds have the same plug-in codes: only warn, never delete. }
procedure WarnAboutOldDevBuilds;
var
  Dir, Found: String;
begin
  if OldDevWarned or WizardSilent then
    exit;
  Dir := ExpandConstant('{commoncf64}\VST3\');
  Found := '';
  if WizardIsComponentSelected('strip') and FileOrDirExists(Dir + 'Our360 Strip Dev.vst3') then
    Found := Found + Dir + 'Our360 Strip Dev.vst3' + #13#10;
  if WizardIsComponentSelected('bus') and FileOrDirExists(Dir + 'Our360 Bus Dev.vst3') then
    Found := Found + Dir + 'Our360 Bus Dev.vst3' + #13#10;
  if Found <> '' then
  begin
    OldDevWarned := True;
    MsgBox(FmtMessage(CustomMessage('OldDevFound'), [Found]), mbInformation, MB_OK);
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = HubPage.ID then
    WizardForm.DirEdit.Text := RemoveBackslashUnlessRoot(Trim(HubPage.Values[0]))   { this sets the app folder }
  else if CurPageID = VstPage.ID then
    WarnAboutOldDevBuilds;
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := '';
  if HubSelected then
    Result := Result + CustomMessage('ReadyHub') + NewLine + Space + WizardDirValue + NewLine + NewLine;
  if PluginsSelected then
    Result := Result + CustomMessage('ReadyVst') + NewLine + Space + VstDir('') + NewLine + NewLine;
  Result := Result + MemoTypeInfo + NewLine + NewLine + MemoComponentsInfo;
  if MemoTasksInfo <> '' then
    Result := Result + NewLine + NewLine + MemoTasksInfo;
end;

{ Kept per plug-in: a component left out this time stays where it was. }
procedure RegisterPreviousData(PreviousDataKey: Integer);
var
  Strip, Bus: String;
begin
  Strip := PrevStripDir('');
  Bus := PrevBusDir('');
  if WizardIsComponentSelected('strip') then
    Strip := VstDir('');
  if WizardIsComponentSelected('bus') then
    Bus := VstDir('');
  SetPreviousData(PreviousDataKey, 'StripDir', Strip);
  SetPreviousData(PreviousDataKey, 'BusDir', Bus);
end;
