#include "Integration/Detect.h"

#include "Integration/CumFX3D.h"
#include "Integration/OAA.h"

// Dwemer: menu
namespace Integration
{
    namespace
    {
        // Packed SKSE plugin version (major << 24 | minor << 16 | patch << 4 | build), as CommonLib writes it.
        // Plugins that are not built with CommonLib (skee) report a plain number instead: shown as is.
        std::string FormatVersion(std::uint32_t a_version)
        {
            if (a_version < (1u << 16)) {
                return std::to_string(a_version);
            }
            return std::format("{}.{}.{}", (a_version >> 24) & 0xFF, (a_version >> 16) & 0xFF, (a_version >> 4) & 0xFFF);
        }

        // First of the candidate SKSE plugin names that is loaded; empty when none is
        std::string SksePlugin(std::initializer_list<std::string_view> a_names)
        {
            for (const auto name : a_names) {
                if (const auto info = SKSE::GetPluginInfo(name)) {
                    return FormatVersion(info->version);
                }
            }
            return {};
        }

        // ESP/ESM/ESL in the active load order. Full and light (ESL-flagged) plugins are kept in two separate
        // lists, so both are searched (Papyrus GetModByName does not see light plugins at all).
        bool HasFile(std::string_view a_file)
        {
            const auto handler = RE::TESDataHandler::GetSingleton();
            return handler && (handler->LookupLoadedModByName(a_file) || handler->LookupLoadedLightModByName(a_file));
        }
    }

    Detected Detect()
    {
        Detected d;
        d.drench = SksePlugin({ "Drench" });
        d.wetFunctionNG = SksePlugin({ "WetFunctionNG", "WetFunction NG" });  // never by WetFunctionNG.esp: Drench ships a stub of it
        d.afterglow = SksePlugin({ "Afterglow" });
        d.heelsFixNative = SksePlugin({ "HeelsFixNative" });
        d.slSurvivalFramework = SksePlugin({ "SLSurvivalFramework" });
        d.chainsOfDominion = SksePlugin({ "ChainsOfDominion" });
        d.diaryOfMineFramework = SksePlugin({ "DiaryOfMineFramework" });
        d.creatureFrameworkNG = SksePlugin({ "CreatureFrameworkNG", "CreatureFramework NG" });
        d.oslAroused = SksePlugin({ "OSLAroused", "OSL Aroused" });
        d.vitalsHUD = SksePlugin({ "VitalsHUD", "Vitals HUD" });
        d.skee = SksePlugin({ "skee" });
        d.skseMenuFramework = SksePlugin({ "SKSEMenuFramework" });
        d.mfgFix = SksePlugin({ "mfgfix", "MfgFix" });
        d.accuratePenetration = SksePlugin({ "AccuratePenetration" });
        d.papyrusUtil = SksePlugin({ "PapyrusUtil" });
        d.theNewGentlemanDll = SksePlugin({ "TheNewGentleman" });
        d.lovense = SksePlugin({ "SkyrimLovense" });
        d.dbrev = SksePlugin({ "DBReV" });  // Dwemer: the name in DBReV.dll's SKSEPlugin_Version (v1.5.2)

        d.slacsEsp = HasFile("SLACS_2_Plus_SCO.esp");
        d.afterglowEsp = HasFile("Afterglow.esp");
        d.cumshotEsp = HasFile("Cumshot.esp");
        d.cumshotHybridEsp = HasFile("Cumshot - Particles Hybrid.esp");
        d.slSurvivalEsp = HasFile("SL Survival.esp");
        d.diaryOfMineEsm = HasFile("DiaryOfMine.esm");
        d.deviousDevicesEsm = HasFile("Devious Devices - Integration.esm");
        d.slaEsm = HasFile("SexLabAroused.esm");
        d.naughtyVoicesEsp = HasFile("NaughtyVoicesSLPP.esp");
        d.naughtyVoicesDialogueEsp = HasFile("NaughtyVoicesSLPP_Dialogue.esp");
        d.petiteVoicesEsp = HasFile("SLPetiteVoices.esp");
        d.playerVoiceSyncEsp = HasFile("SLPP_PlayerVoiceSync.esp");
        d.tngEsp = HasFile("TheNewGentleman.esp");
        d.xpmsse = HasFile("XPMSE.esp");  // no cheap node check without an actor: the skeleton's own ESP stands in
        d.sosEsp = HasFile("Schlongs of Skyrim.esp");
        for (const auto strapOn : { "StrapOnbyaeonv1.1.esp", "TG.esp", "Futa equippable.esp", "Skyrim_Strap_Ons.esp", "SOS Equipable Schlong.esp" }) {
            d.strapOnEsp = d.strapOnEsp || HasFile(strapOn);
        }
        d.hdtHeelsEsm = HasFile("hdtHighHeel.esm");
        d.frostfallEsp = HasFile("Frostfall.esp");

        d.deviceFilter = ::Settings::bPatchDevices && ::Settings::bDeviceSceneFilter;
        d.voiceSexSync = ::Settings::bPatchVoiceSexSync;
        d.tngGender = ::Settings::bPatchTNGGender;
        d.petiteFilter = ::Settings::bPatchPetite;
        d.dbrevDialogueBlock = ::Settings::bBlockDialogueInSceneWithDBReV;

        d.cumFX3DLoaded = CumFX3D::IsLoaded();
        d.cumFX3DStatus = CumFX3D::StatusLine();
        d.oaaLoaded = OAA::GetStatus() != OAA::Status::NotInstalled;
        d.oaaStatus = OAA::StatusLine();
        return d;
    }
}
