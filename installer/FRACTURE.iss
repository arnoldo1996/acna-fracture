; ---------------------------------------------------------------------------
; FRACTURE - ACNA Audio
; Installs the standalone application under Program Files\ACNA Audio\FRACTURE
; and lets the user choose the VST3 folder (default Common Files\VST3).
;
; Build with scripts\package.ps1 (or: ISCC.exe installer\FRACTURE.iss)
; ---------------------------------------------------------------------------

#define AppName "FRACTURE"
#ifndef AppVersion
  #define AppVersion "0.7.0"
#endif
#define AppPublisher "ACNA Audio"
#define AppId "{{2C0B8C7A-7D4B-4F5E-9A10-6E3D2B1C9F84}"
#define BuildDir "..\build\FRACTURE_artefacts\Release"

[Setup]
AppId={#AppId}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\ACNA Audio\{#AppName}
DefaultGroupName=ACNA Audio\{#AppName}
DisableProgramGroupPage=yes
DisableDirPage=no
OutputDir=..\dist
OutputBaseFilename=FRACTURE-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\FRACTURE.exe
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany={#AppPublisher}
VersionInfoDescription=FRACTURE - generative drum instrument and polymetric sequencer
ShowLanguageDialog=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; Standalone application and documentation
Source: "{#BuildDir}\Standalone\FRACTURE.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\*"; DestDir: "{app}\docs"; Flags: ignoreversion recursesubdirs createallsubdirs

; VST3 bundle - the destination is chosen on the VST3 folder page
Source: "{#BuildDir}\VST3\FRACTURE.vst3\*"; DestDir: "{code:GetVst3Folder}\FRACTURE.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\FRACTURE (Standalone)"; Filename: "{app}\FRACTURE.exe"
Name: "{group}\Uninstall FRACTURE"; Filename: "{uninstallexe}"
Name: "{autodesktop}\FRACTURE"; Filename: "{app}\FRACTURE.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\FRACTURE.exe"; Description: "{cm:LaunchProgram,FRACTURE}"; Flags: nowait postinstall skipifsilent

[Registry]
Root: HKLM; Subkey: "Software\ACNA Audio\FRACTURE"; ValueType: string; ValueName: "InstallLocation"; ValueData: "{app}"; Flags: uninsdeletekey
Root: HKLM; Subkey: "Software\ACNA Audio\FRACTURE"; ValueType: string; ValueName: "VST3Folder"; ValueData: "{code:GetVst3Folder}"

[Code]
var
  Vst3Page: TInputDirWizardPage;

procedure InitializeWizard;
begin
  Vst3Page := CreateInputDirPage(wpSelectDir,
    'Select VST3 Folder',
    'Where should FRACTURE.vst3 be installed?',
    'Setup will create FRACTURE.vst3 inside the folder you choose. The default is the shared VST3 folder scanned by most DAWs.',
    False, '');
  Vst3Page.Add('VST3 folder:');
  Vst3Page.Values[0] := ExpandConstant('{commonpf64}\Common Files\VST3');
end;

function GetVst3Folder(Param: String): String;
begin
  Result := Vst3Page.Values[0];
  if Result = '' then
    Result := ExpandConstant('{commonpf64}\Common Files\VST3');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;

  if CurPageID = Vst3Page.ID then
  begin
    if CompareText(ExtractFileExt(Trim(Vst3Page.Values[0])), '.vst3') = 0 then
    begin
      MsgBox('Select the folder that contains your VST3 plugins, not the FRACTURE.vst3 bundle itself.' + #13#10 + #13#10 +
             'FRACTURE.vst3 will be created inside the selected folder.', mbError, MB_OK);
      Result := False;
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Folder: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    if RegQueryStringValue(HKLM, 'Software\ACNA Audio\FRACTURE', 'VST3Folder', Folder) then
      DelTree(AddBackslash(Folder) + 'FRACTURE.vst3', True, True, True);
  end;
end;
