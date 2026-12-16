#define Exe "..\build\Release\CoShell.exe"
#define Lic1 "..\vendor\LICENSE.txt"
#define Lic2 "..\vendor\pinyin.LICENSE"
[Setup]
AppName=CoShell
AppVersion=1.0.4
AppPublisher=CoShell
#ifdef TestRoot
AppId=CoShell.DisposableTest.4094B70B
PrivilegesRequired=lowest
DefaultDirName={#TestRoot}\App
OutputDir=..\build\inno673
OutputBaseFilename=CoShell-Setup-Test
#else
AppId=CoShell.4094B70B
PrivilegesRequired=admin
DefaultDirName={autopf}\CoShell
OutputDir=..\out\Installer
OutputBaseFilename=CoShell-Setup-x64
#endif
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
UsePreviousTasks=no
UsePreviousLanguage=no
DisableWelcomePage=no
DisableReadyPage=no
UninstallDisplayIcon={app}\CoShell.exe
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
CloseApplications=no
RestartApplications=no
SetupLogging=no
ChangesAssociations=no

[Languages]
Name: "zh"; MessagesFile: "..\build\inno673\ChineseSimplified.isl"
[Messages]
WelcomeLabel1=安装 CoShell
WelcomeLabel2=将为当前账户安装 CoShell，并导入便携版的菜单设置和固定项目。%n%n安装时会退出正在运行的 CoShell。原有的 CoShell 启动快捷方式会临时移出启动文件夹，卸载时恢复。便携版程序和原始配置保留。%n%n卸载会移除安装版的设置和固定列表，不会删除列表指向的文件。
[Tasks]
Name: "login"; Description: "登录 Windows 后自动在托盘运行"; GroupDescription: "启动方式"; Check: not Updating
Name: "admin"; Description: "以管理员身份运行（登录启动时无需再次确认）"; GroupDescription: "启动方式"; Check: not Updating
[Files]
Source: "{#Exe}"; Flags: dontcopy
Source: "{#Lic1}"; DestName: "Everything.LICENSE.txt"; Flags: dontcopy
Source: "{#Lic2}"; Flags: dontcopy
[UninstallDelete]
Type: dirifempty; Name: "{app}"
#ifndef TestRoot
[Run]
Filename: "{app}\CoShell.exe"; Parameters: "--startup"; Flags: postinstall nowait skipifsilent runascurrentuser; Description: "立即在托盘运行 CoShell"; Check: AdminSelected
Filename: "{app}\CoShell.exe"; Parameters: "--startup"; Flags: postinstall nowait skipifsilent runasoriginaluser; Description: "立即在托盘运行 CoShell"; Check: not AdminSelected
#endif

[Code]
const
  Hash100 = '0EFB5D4A9863B16B5EED8F0F6797362A55BDAD37355ECED64F12BBE71E0CEA97';
  Hash101 = '1B5361815DBBEF87DA3BB6D4ED07F5D6FF08B64BB0773CA43EAE21F69E9C38B0';
  Hash102 = 'A88DF24290F827110011E4D1045DDA5BCB2A987765379CD731482BF469D68C35';
  Hash103 = 'DDBA9B173AA0DDC4F6B5D11027B61B88DBF29025015B5392BD0F4BBB9A141001';
  ImageHash = '{#GetSHA256OfFile(Exe)}';
  LicenseHash = '{#GetSHA256OfFile(Lic1)}';
  PinyinHash = '{#GetSHA256OfFile(Lic2)}';
#ifdef TestRoot
  RegistryPath = 'Software\CoShell.DisposableTest.4094B70B';
#else
  RegistryPath = 'Software\CoShell.Install.4094B70B';
#endif
  AttrReparse = $400;
var
  Profile, Portable, StartLink, SavedLink, MenuLink, Target, Expected: String;
  OwnProfile, OwnApp, Moved, OwnMenu, TaskCreated, Finished, Recorded: Boolean;
  LinkHash, MenuHash: String;
  Upgrade, Replaced: Boolean;
  RestoreFile, PreviousHash: String;

function Attr(path: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function Updating: Boolean;
begin
  Result := Upgrade;
end;
function AdminSelected: Boolean;
begin
  Result := (not Upgrade) and WizardIsTaskSelected('admin');
end;
procedure Paths;
begin
#ifdef TestRoot
  Expected := '{#TestRoot}\App';
  Profile := '{#TestRoot}\Data';
  Portable := '{#TestRoot}\Old';
  StartLink := '{#TestRoot}\Startup.lnk';
  MenuLink := '{#TestRoot}\Menu.lnk';
#else
  Expected := ExpandConstant('{autopf}\CoShell');
  Profile := ExpandConstant('{localappdata}\CoShell.Installed');
  Portable := ExpandConstant('{localappdata}\CoShell');
  StartLink := ExpandConstant('{userstartup}\CoShell.lnk');
  MenuLink := ExpandConstant('{userprograms}\CoShell.lnk');
#endif
  Target := Expected + '\CoShell.exe';
  SavedLink := Profile + '\PortableStartup.backup';
  RestoreFile := Expected + '\CoShell.rollback';
end;
function SafeDir(path: String): Boolean;
begin
  Result := DirExists(path) and ((Attr(path) and AttrReparse) = 0);
end;
function Regular(path: String): Boolean;
begin
  Result := FileExists(path) and ((Attr(path) and AttrReparse) = 0);
end;
function SameFile(path, digest: String): Boolean;
begin
  Result := False;
  try
    if (Length(digest) = 64) and Regular(path) then
      Result := CompareText(GetSHA256OfFile(path), digest) = 0;
  except
    Log(GetExceptionMessage);
  end;
end;
function CanUpdate: Boolean;
var owner: String;
begin
  Result := SafeDir(Expected) and SafeDir(Profile) and
            RegQueryStringValue(HKA, RegistryPath, 'OwnerProfile', owner) and
            (CompareText(owner, Profile) = 0) and SameFile(Target, PreviousHash) and
            Regular(Expected + '\unins000.exe') and Regular(Expected + '\unins000.dat') and
            (Attr(RestoreFile) = $FFFFFFFF);
end;
procedure InitializeWizard;
begin
  Paths;
  if SafeDir(Expected) and SameFile(Target, Hash103) then PreviousHash := Hash103
  else if SafeDir(Expected) and SameFile(Target, Hash102) then PreviousHash := Hash102
  else if SafeDir(Expected) and SameFile(Target, Hash101) then PreviousHash := Hash101
  else PreviousHash := Hash100;
  Upgrade := CanUpdate;
  if Upgrade then begin
    WizardForm.WelcomeLabel1.Caption := '更新 CoShell 到 1.0.4';
    WizardForm.WelcomeLabel2.Caption := '更新会关闭正在运行的菜单，并保留现有设置、固定项目、启动快捷方式备份和登录任务。';
  end;
end;
procedure DeleteOwned(path, digest: String);
begin
  if SameFile(path, digest) then begin
    if not DeleteFile(path) then Log('Cannot remove ' + path);
  end else if FileExists(path) then Log('Preserved ' + path);
end;
function Invoke(args: String): Boolean;
var rc: Integer;
begin
  Result := False;
  if not SafeDir(Expected) or not SameFile(Target, ImageHash) then exit;
  Result := Exec(Target, args, Expected, SW_HIDE, ewWaitUntilTerminated, rc) and (rc = 0);
end;
function PortableLink: Boolean;
var shell, link: Variant;
begin
  Result := False;
  if not Regular(StartLink) then exit;
  shell := CreateOleObject('WScript.Shell');
  link := shell.CreateShortcut(StartLink);
  Result := (CompareText(ExtractFileName(link.TargetPath), 'CoShell.exe') = 0) and
            ((link.Arguments = '') or (link.Arguments = '--startup'));
end;
function StopMenu: Boolean;
#ifndef TestRoot
var h: HWND; i: Integer;
#endif
begin
  Result := True;
#ifndef TestRoot
  h := FindWindowByClassName('CoShell.Launcher');
  if h = 0 then exit;
  if not PostMessage(h, $10, 0, 0) then begin Result := False; exit; end;
  for i := 1 to 60 do begin
    Sleep(100);
    if FindWindowByClassName('CoShell.Launcher') = 0 then exit;
  end;
  Result := False;
#endif
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Paths;
  Result := '目标目录或快捷方式已存在。请先卸载旧安装版，或移走同名文件。安装程序不会覆盖它们。';
  if CompareText(ExpandConstant('{app}'), Expected) <> 0 then exit;
  if Upgrade then begin
    if not CanUpdate then exit;
  end else begin
    if (Attr(Expected) <> $FFFFFFFF) or (Attr(Profile) <> $FFFFFFFF) or
       (Attr(MenuLink) <> $FFFFFFFF) or RegKeyExists(HKA, RegistryPath) then exit;
    if (Attr(StartLink) <> $FFFFFFFF) and not PortableLink then begin
      Result := '启动目录存在无法确认归属的 CoShell.lnk，请先移走它。';
      exit;
    end;
  end;
  Result := '请从托盘退出 CoShell 后重试。';
  if not StopMenu then exit;
  Result := '';
end;
procedure ProfileFile(name: String; importing: Boolean);
var path, old: String; digest: AnsiString;
begin
  path := Profile + '\' + name;
  old := Portable + '\' + name;
  if importing then begin
    if not SafeDir(Portable) or not Regular(old) then exit;
    if not CopyFile(old, path, True) then RaiseException('无法导入 ' + name);
    digest := AnsiString(Lowercase(GetSHA256OfFile(path)));
    if not SaveStringToFile(path + ':CoShell.SHA256', digest, False) then begin
      DeleteOwned(path, String(digest));
      RaiseException('无法记录配置文件校验值，请使用 NTFS 文件系统。');
    end;
  end else if Regular(path) and LoadStringFromFile(path + ':CoShell.SHA256', digest) then
    DeleteOwned(path, String(digest));
end;
procedure DataFiles(importing: Boolean);
begin
  ProfileFile('pins.txt', importing);
  ProfileFile('library.txt', importing);
  ProfileFile('favorites.txt', importing);
  ProfileFile('places.txt', importing);
  if not importing then ProfileFile('appearance.txt', False);
end;
procedure Cleanup;
begin
  if OwnMenu then DeleteOwned(MenuLink, MenuHash);
  if OwnProfile and SafeDir(Profile) then begin
    if Moved and SameFile(SavedLink, LinkHash) and (Attr(StartLink) = $FFFFFFFF) then
      RenameFile(SavedLink, StartLink);
    DataFiles(False);
    RemoveDir(Profile);
  end;
  if OwnApp and SafeDir(Expected) then begin
    DeleteOwned(Target, ImageHash);
    DeleteOwned(Expected + '\Everything.LICENSE.txt', LicenseHash);
    DeleteOwned(Expected + '\pinyin.LICENSE', PinyinHash);
  end;
  if Recorded then begin
    RegDeleteValue(HKA, RegistryPath, 'OwnerProfile');
    RegDeleteValue(HKA, RegistryPath, 'StartLinkHash');
    RegDeleteValue(HKA, RegistryPath, 'MenuLinkHash');
    RegDeleteKeyIfEmpty(HKA, RegistryPath);
  end;
end;
procedure InstallPayload(name, digest: String);
var src, dest: String;
begin
  ExtractTemporaryFile(name);
  src := ExpandConstant('{tmp}\') + name;
  dest := Expected + '\' + name;
  if not CopyFile(src, dest, True) or not SameFile(dest, digest) then
    RaiseException('无法安装或校验 ' + name);
end;
procedure ConfigureInstall;
var level: String;
begin
    if Upgrade then begin
      if not CanUpdate or not RenameFile(Target, RestoreFile) then
        RaiseException('无法更新现有程序，请确认已退出 CoShell。');
      Replaced := True;
      InstallPayload('CoShell.exe', ImageHash);
      exit;
    end;
    if not CreateDir(Expected) then RaiseException('无法创建安装目录。');
    OwnApp := True;
    InstallPayload('CoShell.exe', ImageHash);
    InstallPayload('Everything.LICENSE.txt', LicenseHash);
    InstallPayload('pinyin.LICENSE', PinyinHash);
    if not CreateDir(Profile) then RaiseException('无法创建专用配置目录。');
    OwnProfile := True;
    DataFiles(True);
    if AdminSelected then level := 'admin' else level := 'normal';
#ifndef TestRoot
    if not Invoke('--setup-' + level) then RaiseException('无法初始化 CoShell 设置。');
#endif
    if PortableLink then begin
      LinkHash := GetSHA256OfFile(StartLink);
      if not RenameFile(StartLink, SavedLink) then RaiseException('无法暂存原启动快捷方式。');
      Moved := True;
    end;
    if (Attr(MenuLink) <> $FFFFFFFF) then RaiseException('开始菜单快捷方式已存在。');
    CreateShellLink(MenuLink, 'CoShell', Target, '', Expected, '', 0, SW_SHOWNORMAL);
    OwnMenu := True;
    MenuHash := GetSHA256OfFile(MenuLink);
    Recorded := True;
    if not RegWriteStringValue(HKA, RegistryPath, 'OwnerProfile', Profile) or
       not RegWriteStringValue(HKA, RegistryPath, 'StartLinkHash', LinkHash) or
       not RegWriteStringValue(HKA, RegistryPath, 'MenuLinkHash', MenuHash) then
      RaiseException('无法写入安装记录。');
#ifdef TestRoot
    if '{#TestCase}' = 'rollback' then RaiseException('Simulated registration failure');
#else
    if WizardIsTaskSelected('login') then begin
      if not Invoke('--login-' + level + '-new') then RaiseException('无法注册登录任务。请检查任务计划程序。');
      TaskCreated := True;
    end;
#endif
end;
procedure CurStepChanged(step: TSetupStep);
begin
  if step = ssInstall then begin
    try
      ConfigureInstall;
    except
      SuppressibleMsgBox(GetExceptionMessage, mbError, MB_OK, IDOK);
      Abort;
    end;
  end;
  if step = ssPostInstall then begin
    Finished := True;
    if Replaced then DeleteOwned(RestoreFile, PreviousHash);
  end;
end;
procedure DeinitializeSetup;
begin
  if Replaced and not Finished and SafeDir(Expected) and SameFile(RestoreFile, PreviousHash) then begin
    DeleteOwned(Target, ImageHash);
    if Attr(Target) = $FFFFFFFF then RenameFile(RestoreFile, Target);
  end;
  if OwnApp and not Finished then begin
    if TaskCreated then Invoke('--login-off');
    Cleanup;
    if SafeDir(Expected) then RemoveDir(Expected);
  end;
end;
function InitializeUninstall: Boolean;
var owner: String;
begin
  Paths;
  Result := RegQueryStringValue(HKA, RegistryPath, 'OwnerProfile', owner) and
            (CompareText(owner, Profile) = 0) and (CompareText(ExpandConstant('{app}'), Expected) = 0)
            and SafeDir(Expected);
  if not Result then begin
    MsgBox('请使用原安装账户卸载，并检查安装目录是否被替换。', mbError, MB_OK);
    exit;
  end;
  OwnApp := True;
  Recorded := True;
  OwnProfile := True;
  OwnMenu := RegQueryStringValue(HKA, RegistryPath, 'MenuLinkHash', MenuHash);
  Moved := RegQueryStringValue(HKA, RegistryPath, 'StartLinkHash', LinkHash) and (Length(LinkHash) = 64);
end;
procedure CurUninstallStepChanged(step: TUninstallStep);
begin
  if step = usUninstall then begin
#ifndef TestRoot
    if not StopMenu or not Invoke('--login-off') then begin
      SuppressibleMsgBox('无法退出 CoShell 或核实登录任务，请检查安装文件和任务计划程序。', mbError, MB_OK, IDOK);
      Abort;
    end;
#endif
    Cleanup;
  end;
  if step = usPostUninstall then begin
    if SafeDir(Expected) then RemoveDir(Expected);
    if FileExists(SavedLink) then
      SuppressibleMsgBox('原启动快捷方式未能恢复。为避免覆盖现有文件，备份保留在 ' + SavedLink,
                         mbInformation, MB_OK, IDOK);
    if DirExists(Profile) or FileExists(MenuLink) or FileExists(Target) or
       FileExists(Expected + '\Everything.LICENSE.txt') or FileExists(Expected + '\pinyin.LICENSE') then
      SuppressibleMsgBox('有文件已被修改、占用或无法确认归属，已保留。请检查开始菜单和以下目录。' +
                         Chr(13) + Chr(10) + Profile + #13#10 + Expected, mbInformation, MB_OK, IDOK);
  end;
end;
