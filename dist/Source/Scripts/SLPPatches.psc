ScriptName SLPPatches Hidden
{Dwemer Edition patches for SexLab P+ 2.19 - natives in SexLabUtil.dll.
The feature switches are ordinary SexLab settings: sslSystemConfig.GetSettingBool/SetSettingBool("bPatchPetite"),
"bPatchHeels", "bPatchClothing", "bPatchDevices", "bPatchEnjoyment" (saved in SKSE\SexLab\UserData\Settings.yaml).}

; One line per known mod: "Name|on/off|Detail"
string[] Function GetIntegrations() global native
string Function GetPatchVersion() global native
; In a scene: another mod's scene controls take this key now (3D CumFX's spray/aim keys), so the enjoyment game skips it
bool Function KeyTakenByOtherMod(int aiKey) global native
; Dwemer: menu - true when the SKSE settings menu registered its pages (decided at kPostLoad); the SkyUI MCM hides itself then
bool Function SkseMenuActive() global native
