; Alternative Windows installer. Build via Build-Installer.ps1 -Format Inno.
#ifndef AppDir
  #error Run Build-Installer.ps1 so only manifest files enter the installer.
#endif
[Setup]
AppId={{D580CF6B-CD75-4F0A-9921-F36FF456B446}
AppName=Luma Chat
AppVersion={#AppVersion}
AppPublisher=Luma Chat contributors
AppPublisherURL=https://github.com/archie294/luma-chat
DefaultDirName={localappdata}\Programs\Luma Chat
DefaultGroupName=Luma Chat
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
SetupIconFile=..\..\resources\icon.ico
UninstallDisplayIcon={app}\Luma Chat.exe
LicenseFile={#AppDir}\LICENSE
CloseApplications=yes
RestartApplications=no
OutputBaseFilename=Luma-Chat-{#AppVersion}-Setup
VersionInfoVersion={#AppVersion}.0

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
#include FileList

[Registry]
Root: HKCU; Subkey: "Software\LumaChat\Installer"; ValueType: string; ValueName: "InnoDirectory"; ValueData: "{app}"; Flags: uninsdeletevalue

[Icons]
Name: "{group}\Luma Chat"; Filename: "{app}\Luma Chat.exe"; WorkingDir: "{app}"; AppUserModelID: "LumaChat.Desktop"
Name: "{userdesktop}\Luma Chat Desktop"; Filename: "{app}\Luma Chat.exe"; WorkingDir: "{app}"; AppUserModelID: "LumaChat.Desktop"; Tasks: desktopicon

[Code]
function InitializeSetup(): Boolean;
var
  Installed, Minor: Cardinal;
begin
  Result := RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', Installed)
    and (Installed = 1)
    and RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Minor', Minor)
    and (Minor >= 44);
  if not Result then
    SuppressibleMsgBox('Install or update the Microsoft Visual C++ x64 Redistributable, then run setup again.' + #13#10 +
      'https://aka.ms/vc14/vc_redist.x64.exe', mbError, MB_OK, IDOK);
end;
