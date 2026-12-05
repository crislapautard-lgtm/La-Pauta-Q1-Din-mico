; Instalador de La Pauta Q1 Dinamico (Inno Setup 6)
#define Nombre "La Pauta Q1 Dinamico"

[Setup]
AppId={{7C3F1A92-5B4E-4D8A-9E61-2A7D0C5B8F14}
AppName={#Nombre}
AppVersion=1.0.0
AppPublisher=La Pauta
DefaultDirName={autopf}\La Pauta\Q1 Dinamico
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=salida
OutputBaseFilename=LaPautaQ1-Instalador
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#Nombre}

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\build\LaPautaQ1_artefacts\Release\VST3\{#Nombre}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Nombre}.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
