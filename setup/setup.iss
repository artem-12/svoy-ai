; Скрипт установщика «Свой ИИ» для Inno Setup 6
; Free:  & "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" setup.iss
;        -> setup\output\svoyai-setup-1.3.exe
; Pro:   & "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" /DPro=1 setup.iss
;        -> setup\output\svoyai-pro-setup-1.3.exe
; Модели (Qwen2.5-7B ~4.4 ГБ) в установщик НЕ входят — скачиваются из
; программы при первом запуске.

#define MyAppVer    "1.3"
#ifdef Pro
  #define MyAppName "Свой ИИ Pro"
  #define MyAppFull "Свой ИИ Pro — приватный ИИ-ассистент на вашем ПК"
  #define SrcExe    "..\build\svoyai-pro.exe"
  #define AppIdStr  "{{7B2E5D4C-8A91-4F6E-B3C2-1D9E8A7F6C5D}"
#else
  #define MyAppName "Свой ИИ"
  #define MyAppFull "Свой ИИ — приватный ИИ-ассистент на вашем ПК"
  #define SrcExe    "..\build\svoyai.exe"
  #define AppIdStr  "{{9F4A2C7E-3B81-4D5A-A6C3-1E7D92B48F55}"
#endif

[Setup]
AppId={#AppIdStr}
AppName={#MyAppName}
AppVersion={#MyAppVer}
AppVerName={#MyAppFull} {#MyAppVer}
AppPublisher=SvoyAI
VersionInfoVersion=1.3.0.0
VersionInfoProductVersion=1.3.0.0
VersionInfoDescription={#MyAppFull} — установщик
SetupIconFile=..\res\app.ico
DefaultDirName={autopf}\SvoyAI
UsePreviousAppDir=no
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\svoyai.exe
UninstallDisplayName={#MyAppFull} {#MyAppVer}
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=output
#ifdef Pro
  OutputBaseFilename=svoyai-pro-setup-{#MyAppVer}
#else
  OutputBaseFilename=svoyai-setup-{#MyAppVer}
#endif
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "Ярлык на рабочем столе"; GroupDescription: "Дополнительно:"

[Files]
Source: "{#SrcExe}"; DestName: "svoyai.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\llm\*.exe"; DestDir: "{app}\llm"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\llm\*.dll"; DestDir: "{app}\llm"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\README.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\svoyai.exe"
Name: "{group}\Как пользоваться"; Filename: "{app}\README.txt"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\svoyai.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\svoyai.exe"; Description: "Запустить {#MyAppName}"; Flags: nowait postinstall skipifsilent