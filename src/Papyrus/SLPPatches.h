#pragma once

// Dwemer patches for SexLab P+: natives for the MCM pages "Dwemer Patches" and "Integrations".
// Script: SLPPatches.psc (native globals only). The feature switches themselves are MCM_SETTINGs (mcm.def) and
// are read/written through sslSystemConfig.GetSettingBool/SetSettingBool like every other SexLab setting.
namespace Papyrus::Patches
{
    // One line per known mod: "Name|State|Detail". State is "on", "off" or "info".
    std::vector<std::string> GetIntegrations(RE::StaticFunctionTag*);
    // Version of these patches, e.g. "2.19.0-rso.2"
    std::string GetPatchVersion(RE::StaticFunctionTag*);
    // In a scene: another mod's scene controls take this key now (3D CumFX's spray/aim), so SexLab's enjoyment
    // game leaves it alone
    bool KeyTakenByOtherMod(RE::StaticFunctionTag*, int32_t a_key);
    // Dwemer: menu — the SKSE settings menu registered its pages (the SkyUI MCM hides itself then)
    bool SkseMenuActive(RE::StaticFunctionTag*);

    inline bool Register(VM* a_vm)
    {
        REGISTERFUNC(GetIntegrations, "SLPPatches", true);
        REGISTERFUNC(GetPatchVersion, "SLPPatches", true);
        REGISTERFUNC(KeyTakenByOtherMod, "SLPPatches", true);
        REGISTERFUNC(SkseMenuActive, "SLPPatches", true);  // Dwemer: menu
        return true;
    }
}  // namespace Papyrus::Patches
