[Setup]
AppId=NordSoftware.NordToolkit.SDL3
AppName=Nord Toolkit
AppVersion={#SdkVersion}
AppPublisher=Nord Software
DefaultDirName={localappdata}\Programs\Nord Software\Nord Toolkit
DefaultGroupName=Nord Software
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
DisableProgramGroupPage=yes
UninstallDisplayName=Nord Toolkit SDL3 SDK
UninstallDisplayIcon={app}\bin\nord-gallery-windows.exe
OutputDir={#OutputRoot}
OutputBaseFilename=nord-toolkit-windows-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
LicenseFile={#SdkRoot}\LICENSE.txt
VersionInfoVersion=1.0.0.0

[Files]
Source: "{#SdkRoot}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Nord Toolkit Gallery"; Filename: "{app}\bin\nord-gallery-windows.exe"; WorkingDir: "{app}\bin"
Name: "{group}\Uninstall Nord Toolkit"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\bin\nord-gallery-windows.exe"; Description: "Launch Nord Toolkit Gallery"; Flags: nowait postinstall skipifsilent
