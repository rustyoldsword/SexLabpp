// Standalone behaviour test of the settings-menu defaults table and search (src/Menu/*.h; no game, no CommonLib).
// Run: pwsh -File tests\run-offline-test.ps1 MenuDataTest
#include "../src/Menu/MenuDefaults.h"
#include "../src/Menu/SearchIndex.h"

#include <cstdio>
#include <vector>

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

    template <class T>
    bool DefaultIs(const char* a_key, const T& a_expected)
    {
        const auto& d = Menu::Defaults();
        const auto  it = d.find(a_key);
        if (it == d.end())
            return false;
        const auto* v = std::get_if<T>(&it->second);
        return v && *v == a_expected;
    }

    void DefaultsMatchMcmDef()
    {
        Check(DefaultIs<float>("fCumTimer", 180.f), "fCumTimer");
        Check(DefaultIs<bool>("bPatchScenePult", true), "bPatchScenePult");
        Check(DefaultIs<int>("iKeyMod", 0x2A), "iKeyMod");
        Check(DefaultIs<int>("iClimaxType", 2), "iClimaxType");
        Check(DefaultIs<std::vector<float>>("fTimers", { 10.f, 15.f, 25.f, 7.f }), "fTimers");
        Check(DefaultIs<std::string>("sRequiredTags", ""), "sRequiredTags");
        Check(DefaultIs<bool>("bpatchscenepult", true), "case-insensitive lookup");
        Check(Menu::Defaults().find("NoSuchSetting") == Menu::Defaults().end(), "unknown setting absent");
    }

    void SearchAllWordsMustMatch()
    {
        const std::vector<Menu::SearchEntry> e{
            { 0, "bPatchScenePult", "Pult", "Scene pult", "Off = stock HUD" },
            { 0, "fPultScale", "Pult", "Pult size", "" },
            { 0, "bCameraShake", "Camera", "Camera shake", "" },
        };
        using V = std::vector<std::size_t>;
        Check(Menu::Search(e, "pult") == V{ 0, 1 }, "pult");
        Check(Menu::Search(e, "stock pult") == V{ 0 }, "stock pult");
        Check(Menu::Search(e, "PULT size") == V{ 1 }, "PULT size");
        Check(Menu::Search(e, "  ").empty(), "blank query");
        Check(Menu::Search(e, "").empty(), "empty query");
        Check(Menu::Search(e, "zzz").empty(), "no match");
    }
}

int main()
{
    DefaultsMatchMcmDef();
    SearchAllWordsMustMatch();
    if (failures == 0)
        std::printf("MenuDataTest OK\n");
    return failures == 0 ? 0 : 1;
}
