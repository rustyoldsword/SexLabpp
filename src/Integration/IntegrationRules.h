#pragma once

// Dwemer: menu
// Integrations list rules (spec 7a). Pure: no game, no CommonLib; the DLL fills `Detected`, this builds the lines.
// Offline test: tests/IntegrationRulesTest.cpp

#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Integration
{
    // What the DLL found. Versions: empty = SKSE plugin not loaded. Bools: ESP/ESM in the load order.
    struct Detected
    {
        // SKSE plugin versions
        std::string drench, wetFunctionNG, afterglow, heelsFixNative, slSurvivalFramework, chainsOfDominion,
            diaryOfMineFramework, creatureFrameworkNG, oslAroused, vitalsHUD, skee, skseMenuFramework, mfgFix,
            accuratePenetration, papyrusUtil, theNewGentlemanDll, lovense,
            dbrev;  // Dwemer: Dragonborn ReVoiced (SKSE name "DBReV")

        // Plugins
        bool slacsEsp{ false };           // SLACS_2_Plus_SCO.esp (old Afterglow)
        bool afterglowEsp{ false };       // Afterglow.esp
        bool cumshotEsp{ false };         // Cumshot.esp
        bool cumshotHybridEsp{ false };   // Cumshot - Particles Hybrid.esp
        bool slSurvivalEsp{ false };      // SL Survival.esp
        bool diaryOfMineEsm{ false };     // DiaryOfMine.esm
        bool deviousDevicesEsm{ false };  // Devious Devices - Integration.esm
        bool slaEsm{ false };             // SexLabAroused.esm
        bool naughtyVoicesEsp{ false };   // NaughtyVoicesSLPP.esp
        bool naughtyVoicesDialogueEsp{ false };  // NaughtyVoicesSLPP_Dialogue.esp
        bool petiteVoicesEsp{ false };    // SLPetiteVoices.esp
        bool playerVoiceSyncEsp{ false }; // SLPP_PlayerVoiceSync.esp (old standalone mod)
        bool tngEsp{ false };             // TheNewGentleman.esp
        bool xpmsse{ false };             // XPMSSE (CME nodes): detected by XPMSE.esp
        bool sosEsp{ false };             // Schlongs of Skyrim.esp
        bool strapOnEsp{ false };         // any of the strap-on ESPs
        bool hdtHeelsEsm{ false };        // hdtHighHeel.esm
        bool frostfallEsp{ false };       // Frostfall.esp
        bool vrik{ false };

        // Settings
        bool deviceFilter{ false };       // bPatchDevices && bDeviceSceneFilter
        bool voiceSexSync{ false };       // bPatchVoiceSexSync
        bool tngGender{ false };          // bPatchTNGGender
        bool petiteFilter{ false };       // bPatchPetite
        bool dbrevDialogueBlock{ false }; // Dwemer: bBlockDialogueInSceneWithDBReV

        // Status lines of the integrations that compute their own
        std::string cumFX3DStatus;
        bool cumFX3DLoaded{ false };
        std::string oaaStatus;
        bool oaaLoaded{ false };
    };

    struct Line
    {
        std::string group;
        std::string name;
        bool on{ false };
        bool required{ false };
        std::string detail;
        std::string warning;
        bool oldAfterglow{ false };  // the SLACS line: the MCM page reads it under the plain name "Afterglow"
    };

    namespace detail
    {
        inline std::string Ver(const std::string& a_v)
        {
            return "v" + a_v;
        }

        inline std::string Installed(const std::string& a_v)
        {
            return a_v.empty() ? "Not installed" : "Installed, v" + a_v;
        }
    }

    inline std::vector<Line> BuildIntegrations(const Detected& d)
    {
        using detail::Installed;
        using detail::Ver;
        std::vector<Line> r;
        const auto add = [&](const char* a_group, std::string a_name, bool a_on, bool a_required, std::string a_detail, std::string a_warning = {}) {
            r.push_back({ a_group, std::move(a_name), a_on, a_required, std::move(a_detail), std::move(a_warning) });
        };
        const auto has = [](const std::string& a_v) { return !a_v.empty(); };

        // ---- Frameworks
        const char* fw = "Frameworks";
        add(fw, "SKSE Menu Framework", has(d.skseMenuFramework), true,
            has(d.skseMenuFramework) ? Ver(d.skseMenuFramework) : "Not installed - the scene HUD, the pult and the settings menu need it");
        add(fw, "PapyrusUtil", has(d.papyrusUtil), true, has(d.papyrusUtil) ? "Installed" : "Not installed - SexLab needs it");
        add(fw, "RaceMenu (skee)", has(d.skee), true,
            has(d.skee) ? "Installed" : "Not installed - Heels Compensation and the knee fix need it");
        add(fw, "MfgFix NG", has(d.mfgFix), false,
            has(d.mfgFix) ? Ver(d.mfgFix) : "Not installed - expressions and open mouth are limited");
        add(fw, "Procedural Penis Animations", has(d.accuratePenetration), false,
            has(d.accuratePenetration) ? Ver(d.accuratePenetration) : "Not installed - recommended for alignment");

        // ---- Body and visuals
        const char* body = "Body and visuals";
        {
            const bool tng = has(d.theNewGentlemanDll) || d.tngEsp;
            std::string detail = "Not installed";
            if (tng) {
                detail = (has(d.theNewGentlemanDll) ? Ver(d.theNewGentlemanDll) + ", " : std::string{ "Installed, " }) +
                         (d.tngGender ? "gender from TNG" : "gender from TNG off");
            }
            std::string warning;
            if (!tng && d.tngGender) warning = "TNG gender is on but TNG is not installed";
            add(body, "The New Gentleman", tng, d.tngGender, std::move(detail), std::move(warning));
        }
        add(body, "XPMSSE skeleton", d.xpmsse, false,
            d.xpmsse ? "Installed, CME nodes for heel and knee fit" : "Not installed - heel and knee fit have no CME nodes");
        add(body, "Heels Fix NG", has(d.heelsFixNative), false,
            has(d.heelsFixNative) ? "Installed, v" + d.heelsFixNative + ". In SexLab scenes the heels are handled by Heels Compensation" : "Not installed");
        if (d.oaaLoaded) add(body, "OStim Anchor Align", true, false, d.oaaStatus);
        else add(body, "OStim Anchor Align", false, false, d.oaaStatus);
        {
            const bool dr = has(d.drench);
            const bool wf = has(d.wetFunctionNG);
            std::string detail = "Not installed";
            if (dr) detail = "Drench v" + d.drench;
            else if (wf) detail = "WetFunction NG v" + d.wetFunctionNG;
            std::string warning;
            if (dr && wf) warning = "Drench and WetFunction NG are both loaded - disable WetFunction NG";
            add(body, "Wet skin", dr || wf, false, std::move(detail), std::move(warning));
        }
        add(body, "Afterglow 2.0", has(d.afterglow) && d.afterglowEsp, false, Installed(d.afterglow));
        if (d.slacsEsp) {  // old mod: only when loaded
            add(body, "Afterglow (old SLACS)", true, false, "Installed");
            r.back().oldAfterglow = true;
        }
        add(body, "Cumshot NG", d.cumshotEsp, false,
            !d.cumshotEsp ? "Not installed" : (d.cumshotHybridEsp ? "Installed, particles hybrid on" : "Installed"));
        add(body, "3D CumFX", d.cumFX3DLoaded, false, d.cumFX3DStatus);
        if (d.sosEsp) add(body, "Schlongs of Skyrim", true, false, "Installed, futa by SOS faction");
        if (d.hdtHeelsEsm) add(body, "HDT High Heels", true, false, "Installed");

        // ---- Scenes and gameplay
        const char* sc = "Scenes and gameplay";
        add(sc, "Devious Devices", d.deviousDevicesEsm, false,
            !d.deviousDevicesEsm ? "Not installed - the Devious Devices filter has nothing to do" :
                                   (d.deviceFilter ? "Installed, scene filter active" : "Installed, scene filter off"));
        {
            const bool osl = has(d.oslAroused);
            add(sc, "Arousal", osl || d.slaEsm, false,
                osl ? "OSL Aroused v" + d.oslAroused : (d.slaEsm ? "SexLab Aroused" : "Not installed"));
        }
        {
            const bool fwDll = has(d.slSurvivalFramework);
            add(sc, "SexLab Survival", d.slSurvivalEsp, false,
                !d.slSurvivalEsp ? "Not installed" : (fwDll ? "Installed, framework v" + d.slSurvivalFramework : "Installed, no framework"));
        }
        {
            const bool cod = has(d.chainsOfDominion);
            const bool oldFw = has(d.diaryOfMineFramework);
            if (cod) {
                std::string warning;
                if (oldFw) warning = "The old Diary of Mine Framework is loaded too - disable it";
                add(sc, "Chains of Dominion", d.diaryOfMineEsm, false,
                    d.diaryOfMineEsm ? Ver(d.chainsOfDominion) + ", runs Diary of Mine" : "Installed, but DiaryOfMine.esm is missing",
                    std::move(warning));
            } else if (d.diaryOfMineEsm || oldFw) {
                add(sc, "Diary of Mine", d.diaryOfMineEsm, false,
                    oldFw ? "Installed, framework v" + d.diaryOfMineFramework : "Installed (original scripts)");
            } else {
                add(sc, "Chains of Dominion", false, false, "Not installed");
            }
        }
        add(sc, "Creature Framework NG", has(d.creatureFrameworkNG), false, Installed(d.creatureFrameworkNG));
        add(sc, "Vitals HUD", has(d.vitalsHUD), false, Installed(d.vitalsHUD));
        if (has(d.lovense)) add(sc, "Lovense", true, false, Installed(d.lovense));
        if (d.vrik) add(sc, "VRIK", true, false, "Installed");
        if (d.frostfallEsp) add(sc, "Frostfall", true, false, "Installed, strip exceptions");
        if (d.strapOnEsp) add(sc, "Strap-on mod", true, false, "Installed");

        // ---- Voices
        const char* vo = "Voices";
        add(vo, "Voice sex sync", d.voiceSexSync, false, d.voiceSexSync ? "Built in, on" : "Built in, off",
            d.playerVoiceSyncEsp ? "The old Player Voice Sync ESP is loaded - not needed any more" : "");
        add(vo, "NaughtyVoices", d.naughtyVoicesEsp, false,
            !d.naughtyVoicesEsp ? "Not installed" : (d.naughtyVoicesDialogueEsp ? "Voices + dialogue" : "Voices"));
        add(vo, "SexLab Petite Voices", d.petiteVoicesEsp, false,
            d.petiteVoicesEsp ? (d.petiteFilter ? "Installed, petite voice filter on" : "Installed, petite voice filter off") : "Not installed");
        // Dwemer: DBReV - with it, a skipped NPC dialogue during a scene leaves the player unable to move afterwards
        if (has(d.dbrev)) {
            add(vo, "Dragonborn ReVoiced", true, false,
                Ver(d.dbrev) + (d.dbrevDialogueBlock ? ", dialogue blocked during scenes" : ", dialogue block off"),
                d.dbrevDialogueBlock ? "" : "NPCs can start dialogue during a scene; skipping it can leave the player stuck");
        }

        return r;
    }

    // Names of the integrations that are on; required ones that are missing come first, prefixed "! ".
    inline std::vector<std::string> ConnectedNames(std::span<const Line> a_lines)
    {
        std::vector<std::string> r;
        for (const auto& l : a_lines) {
            if (l.required && !l.on) r.push_back("! " + l.name);
        }
        for (const auto& l : a_lines) {
            if (l.on) r.push_back(l.name);
        }
        return r;
    }
}
