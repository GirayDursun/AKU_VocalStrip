[Setup]
AppName=AKU Vocal Strip
AppVersion=5.0
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=AKU Audio
OutputBaseFilename=AKU_Vocal_Strip_v5_Win_Setup
Compression=lzma
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Files]
Source: "build\AKU_VocalStrip_artefacts\Release\VST3\AKU Vocal Strip.vst3\*"; DestDir: "{commoncf64}\VST3\AKU Vocal Strip.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
