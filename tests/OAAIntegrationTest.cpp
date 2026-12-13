// Standalone behaviour test of the pure part of src/Integration/OAA.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 OAAIntegrationTest
#define SLPP_OAA_PURE_ONLY
#include "../src/Integration/OAA.h"

#include <cstdio>

using namespace Integration::OAA;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }
}

int main()
{
    {
        const auto f = ParseIni("");
        Expect("parse_defaults_on_empty", f.enabled && f.sexlab && f.heelAware);
    }
    {
        const auto f = ParseIni("[SexLab]\nbEnabled = 0\n");
        Expect("parse_sexlab_off", !f.sexlab && f.enabled && f.heelAware);
    }
    {
        const auto f = ParseIni("[General]\nbEnabled=0\n[SexLab]\nbEnabled=1");
        Expect("parse_general_off_not_confused_with_sexlab", !f.enabled && f.sexlab);
    }
    {
        const auto f = ParseIni("[General]\r\nbHeelAware = 0 ; comment\r\n");
        Expect("parse_heel_aware_off", !f.heelAware && f.enabled && f.sexlab);
    }
    {
        const auto f = ParseIni("\xEF\xBB\xBF[sexlab]\nBENABLED=0");
        Expect("parse_bom_and_case", !f.sexlab && f.enabled);
    }
    {
        const auto f = ParseIni("; bEnabled = 0\n[SexLab]\n;bEnabled=0");
        Expect("parse_comment_lines_ignored", f.enabled && f.sexlab && f.heelAware);
    }
    {
        const auto f = ParseIni("[General]\nbHeelAware = 0x0\n[SexLab]\nbEnabled = 0x1\n");
        Expect("parse_hex_values", !f.heelAware && f.sexlab);
    }
    {
        // a key of the same name in another section must not count
        const auto f = ParseIni("[Creatures]\nbEnabled = 0\n[Furniture]\nbEnabled = 0\n");
        Expect("parse_other_sections_ignored", f.enabled && f.sexlab);
    }
    // Status from what was found; re-evaluated at every scene start (OAA's own menu saves its INI in game)
    Expect("decide_not_installed", Decide(false, true, IniFlags{}) == Status::NotInstalled);
    Expect("decide_disabled_here", Decide(true, false, IniFlags{}) == Status::DisabledHere);
    Expect("decide_sexlab_off", Decide(true, true, IniFlags{ true, false, true }) == Status::SexLabOff);
    Expect("decide_oaa_off", Decide(true, true, IniFlags{ false, true, true }) == Status::SexLabOff);
    Expect("decide_active", Decide(true, true, IniFlags{}) == Status::Active);

    // Step 2: OAA reads the position heights only when its build said so and its scene scale option is on
    {
        const auto f = ParseIni("[General]\nbSceneScale = 0\n");
        Expect("parse_scene_scale_off", !f.sceneScale && f.enabled && f.sexlab && f.heelAware);
        Expect("parse_scene_scale_default_on", ParseIni("").sceneScale);
    }
    IniFlags noScale{};
    noScale.sceneScale = false;
    Expect("heights_read_when_announced", ReadsHeights(Status::Active, true, true, IniFlags{}));
    Expect("heights_not_read_without_announce", !ReadsHeights(Status::Active, false, true, IniFlags{}));
    Expect("heights_not_read_scene_scale_off", !ReadsHeights(Status::Active, true, true, noScale));
    Expect("heights_not_read_when_inactive", !ReadsHeights(Status::SexLabOff, true, true, IniFlags{}));
    // the SexLabRegistry.pex that wins in MO2 must declare GetPositionHeights, or OAA cannot call it
    Expect("heights_not_read_old_registry_script", !ReadsHeights(Status::Active, true, false, IniFlags{}));

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
