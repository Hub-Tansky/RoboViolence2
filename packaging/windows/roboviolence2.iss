; Windows installer (Inno Setup 6), built by packaging/make-package.py (ADR 0020). Unsigned (PNS-49).
; ISCC /DSourceDir=<package folder> /DInfoFile=<licence text> /DLanguagesFile=<languages.iss> /DOutputDir=<dir> /DOutputName=<file name> /DAppVersion=<version> roboviolence2.iss
; Texts: {cm:...} names are Inno Setup's own messages or keys of packaging/l10n/installer.pot; LanguagesFile is packaging/l10n.py write_inno (ADR ROBO-320).

[Setup]
; AppId identifies the installed app for upgrades and uninstall: never change it
AppId={{14FF5586-3A63-4D11-8996-60EAD6BAEFCD}
AppName=Robo Violence 2
AppVersion={#AppVersion}
AppPublisher=Robo Violence 2 contributors
DefaultDirName={autopf}\Robo Violence 2
DefaultGroupName=Robo Violence 2
; Per-user install, no admin prompt: the folder stays writable for the servers' databases
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Windows 10 22H2 (ADR 0012)
MinVersion=10.0.19045
; GPLv3 needs no acceptance to run the program (section 9): shown, not agreed to. InfoFile is NOTICE.txt, LICENSE.txt and
; licenses/LICENSE-ART.txt with each paragraph on one line (make-package.py installer_text), so the text fills the box
InfoBeforeFile={#InfoFile}
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
UninstallDisplayIcon={app}\roboviolence.exe
; The installer exe shows the game icon (relative to this script, ADR 0030)
SetupIconFile=..\icons\roboviolence2.ico
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; The OS language when it is one of the [Languages], else a choice
ShowLanguageDialog=auto

#include LanguagesFile

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "master.db,web.db"; Flags: recursesubdirs ignoreversion
; The master's databases hold bans and accounts: never overwritten by an upgrade or removed on uninstall
Source: "{#SourceDir}\master.db"; DestDir: "{app}"; Flags: onlyifdoesntexist uninsneveruninstall
Source: "{#SourceDir}\web.db"; DestDir: "{app}"; Flags: onlyifdoesntexist uninsneveruninstall

[InstallDelete]
; An update from 0.0.9 or older removes the programs' old names (ROBO-474, ROBO-475) and the desktop shortcut to the client's;
; [Icons] makes a new shortcut when the task is on. The shortcut goes first: later updates, without a bv2.exe, leave the player's own alone
Type: files; Name: "{autodesktop}\Robo Violence 2.lnk"; Check: FileExists(ExpandConstant('{app}\bv2.exe'))
Type: files; Name: "{app}\bv2.exe"
Type: files; Name: "{app}\bv2dedicated.exe"
Type: files; Name: "{app}\bv2master.exe"

[Icons]
Name: "{group}\Robo Violence 2"; Filename: "{app}\roboviolence.exe"; WorkingDir: "{app}"
Name: "{group}\{cm:UninstallProgram,Robo Violence 2}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Robo Violence 2"; Filename: "{app}\roboviolence.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[UninstallDelete]
; Installers up to 0.0.9 wrote it to turn the public server list off (ADR ROBO-155): an upgrade keeps it
Type: files; Name: "{app}\config\local\no-master.cfg"

[Run]
Filename: "{app}\roboviolence.exe"; Description: "{cm:LaunchProgram,Robo Violence 2}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent
