// Standalone behaviour test of the integrations list rules (src/Integration/IntegrationRules.h; no game).
// Run: pwsh -File tests\run-offline-test.ps1 IntegrationRulesTest
#include "../src/Integration/IntegrationRules.h"

#include <cstdio>
#include <optional>

namespace
{
    int failures = 0;

    void Check(bool a_ok, const char* a_name)
    {
        if (!a_ok) {
            ++failures;
            std::printf("FAIL %s\n", a_name);
        }
    }

    // Returns a copy: callers pass temporaries
    std::optional<Integration::Line> Find(const std::vector<Integration::Line>& a_lines, const char* a_name)
    {
        for (const auto& l : a_lines) {
            if (l.name == a_name) return l;
        }
        return std::nullopt;
    }

    void WetSkinDrenchOnly()
    {
        Integration::Detected d;
        d.drench = "1.2.0";
        const auto lines = Integration::BuildIntegrations(d);
        const auto l = Find(lines, "Wet skin");
        Check(l.has_value() && l->on && l->warning.empty(), "WetSkinDrenchOnly");
    }

    void WetSkinBothWarn()
    {
        Integration::Detected d;
        d.drench = "1.2.0";
        d.wetFunctionNG = "1.0.0";
        const auto l = Find(Integration::BuildIntegrations(d), "Wet skin");
        Check(l.has_value() && l->on && !l->warning.empty(), "WetSkinBothWarn");
    }

    void OldAfterglowHiddenUnlessLoaded()
    {
        Integration::Detected d;
        Check(!Find(Integration::BuildIntegrations(d), "Afterglow (old SLACS)"), "OldAfterglowHidden");
        d.slacsEsp = true;
        const auto l = Find(Integration::BuildIntegrations(d), "Afterglow (old SLACS)");
        Check(l.has_value() && l->on && l->oldAfterglow, "OldAfterglowShownWhenLoaded");
    }

    void ChainsOfDominionNeedsDllAndEsm()
    {
        Integration::Detected d;
        d.chainsOfDominion = "0.9.1";
        const auto off = Find(Integration::BuildIntegrations(d), "Chains of Dominion");
        Check(off.has_value() && !off->on, "CoDDllOnlyIsOff");
        d.diaryOfMineEsm = true;
        const auto on = Find(Integration::BuildIntegrations(d), "Chains of Dominion");
        Check(on.has_value() && on->on && on->warning.empty(), "CoDDllAndEsmIsOn");
        d.diaryOfMineFramework = "8.4.1";
        const auto warn = Find(Integration::BuildIntegrations(d), "Chains of Dominion");
        Check(warn.has_value() && warn->on && !warn->warning.empty(), "CoDOldFrameworkWarns");
    }

    void VoiceSyncIsBuiltIn()
    {
        Integration::Detected d;
        d.voiceSexSync = true;
        const auto l = Find(Integration::BuildIntegrations(d), "Voice sex sync");
        Check(l.has_value() && l->on && l->warning.empty(), "VoiceSyncOn");
        d.playerVoiceSyncEsp = true;
        const auto w = Find(Integration::BuildIntegrations(d), "Voice sex sync");
        Check(w.has_value() && w->on && !w->warning.empty(), "VoiceSyncOldEspWarns");
    }

    void RequiredMissingListedFirst()
    {
        Integration::Detected d;
        d.papyrusUtil = "4.4";
        d.skee = "1";
        d.drench = "1.2.0";
        const auto lines = Integration::BuildIntegrations(d);
        const auto names = Integration::ConnectedNames(lines);
        Check(!names.empty() && names[0] == "! SKSE Menu Framework", "RequiredMissingListedFirst");
        Check(names.size() >= 4 && names[1] != "! PapyrusUtil", "InstalledRequiredNotFlagged");
    }

    void OptionalHiddenUntilDetected()
    {
        Integration::Detected d;
        Check(!Find(Integration::BuildIntegrations(d), "Lovense"), "LovenseHiddenByDefault");
        d.lovense = "1.0";
        Check(Find(Integration::BuildIntegrations(d), "Lovense").has_value(), "LovenseShownWhenDetected");
    }

    // Dwemer: DBReV - the line shows only with the DLL and says whether NPC dialogue is blocked in scenes
    void DragonbornReVoicedLine()
    {
        Integration::Detected d;
        Check(!Find(Integration::BuildIntegrations(d), "Dragonborn ReVoiced"), "DBReVHiddenByDefault");
        d.dbrev = "1.5.2";
        d.dbrevDialogueBlock = true;
        const auto on = Find(Integration::BuildIntegrations(d), "Dragonborn ReVoiced");
        Check(on.has_value() && on->on && on->detail.find("dialogue blocked during scenes") != std::string::npos &&
                  on->warning.empty(),
            "DBReVBlockOn");
        d.dbrevDialogueBlock = false;
        const auto off = Find(Integration::BuildIntegrations(d), "Dragonborn ReVoiced");
        Check(off.has_value() && off->on && off->detail.find("dialogue blocked") == std::string::npos &&
                  !off->warning.empty(),
            "DBReVBlockOffWarns");
    }
}

int main()
{
    WetSkinDrenchOnly();
    WetSkinBothWarn();
    OldAfterglowHiddenUnlessLoaded();
    ChainsOfDominionNeedsDllAndEsm();
    VoiceSyncIsBuiltIn();
    RequiredMissingListedFirst();
    OptionalHiddenUntilDetected();
    DragonbornReVoicedLine();
    std::printf(failures ? "FAILED: %d\n" : "OK\n", failures);
    return failures ? 1 : 0;
}
