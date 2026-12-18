; FlowGraph 1.0.0 Windows 安装脚本（Inno Setup 6）
; 使用前请先在仓库根目录执行 scripts\build_windows.bat，确保 build\deploy 内容完整。

#define MyAppName "FlowGraph 流程图"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "FlowGraph"
#define MyAppExeName "FlowGraph.exe"
#define RepoRoot "..\.."

[Setup]
AppId={{8F4E2E8A-6B3A-4E1D-9B5E-7C2D1A6F4B10}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\FlowGraph
DefaultGroupName=FlowGraph
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#RepoRoot}\dist
OutputBaseFilename=FlowGraph-{#MyAppVersion}-win64-setup
SetupIconFile={#RepoRoot}\resources\icons\app\FlowGraph.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
DisableWelcomePage=no

#if FileExists(CompilerPath + "Languages\ChineseSimplified.isl")
[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
#else
[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
#endif

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加任务:"; Flags: unchecked
Name: "runapp"; Description: "安装完成后运行 FlowGraph"; Flags: postinstall unchecked

[Files]
Source: "{#RepoRoot}\build\deploy\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoRoot}\build\deploy\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall skipifsourcedoesntexist

[Icons]
Name: "{autoprograms}\FlowGraph 流程图"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\FlowGraph 流程图"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: ".fg"; ValueType: string; ValueName: ""; ValueData: "FlowGraph.Document"; Flags: uninsdeletevalue
Root: HKA; Subkey: "FlowGraph.Document"; ValueType: string; ValueName: ""; ValueData: "FlowGraph 流程图文档"; Flags: uninsdeletekey
Root: HKA; Subkey: "FlowGraph.Document\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#MyAppExeName},0"
Root: HKA; Subkey: "FlowGraph.Document\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""

[Run]
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "正在安装 Microsoft Visual C++ 运行库..."; Flags: waituntilterminated runhidden; Check: FileExists(ExpandConstant('{tmp}\vc_redist.x64.exe'))
Filename: "{app}\{#MyAppExeName}"; Description: "运行 FlowGraph 流程图"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}\*"
