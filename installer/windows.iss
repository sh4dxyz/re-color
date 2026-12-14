#define AppName "Recolor"
#ifndef Vst3Dir
  #define Vst3Dir "..\build\Recolor_artefacts\Release\VST3\Recolor.vst3"
#endif
[Setup]
AppName={#AppName}
AppVersion=0.1.0
DefaultDirName={commoncf64}\VST3\{#AppName}.vst3
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputBaseFilename=Recolor-Setup-Windows
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma
[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Flags: recursesubdirs ignoreversion
