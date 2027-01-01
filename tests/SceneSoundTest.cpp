// Standalone behaviour test of src/Thread/SceneSound.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 SceneSoundTest
#include "../src/Thread/SceneSound.h"

#include <cstdio>
#include <set>
#include <string>

using namespace Thread::SceneSound;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, Type a_actual, Type a_expected)
    {
        const bool ok = a_actual == a_expected;
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", a_name);
        if (!ok) ++failures;
    }

    Acts Tags(std::set<std::string, std::less<>> a_tags)
    {
        return GetTaggedActs([&](std::string_view a_tag) { return a_tags.contains(a_tag); });
    }

    constexpr Acts NOTHING{}, BODY{ true, false }, ORAL{ false, true }, BOTH{ true, true };
}

int main()
{
    // Billyy Lesbian Kissing, stages 1 and 2, as tagged in the pack
    Expect("embrace before the kiss is silent", Pick(NOTHING, Tags({ "Loving", "Standing", "foreplay", "lesbian" })), Type::None);
    Expect("kissing is silent", Pick(NOTHING, Tags({ "Loving", "Standing", "foreplay", "Kissing" })), Type::None);
    Expect("lead-in is silent", Pick(NOTHING, Tags({ "LeadIn", "Hugging" })), Type::None);

    Expect("detected penetration squishes", Pick(BODY, Tags({ "Vaginal" })), Type::Squishing);
    Expect("detected penetration squishes in a kissing stage", Pick(BODY, Tags({ "Kissing" })), Type::Squishing);
    Expect("detected oral sucks", Pick(ORAL, Tags({ "Blowjob" })), Type::Sucking);
    Expect("detected oral alone does not add the tagged act", Pick(ORAL, Tags({ "Blowjob", "Vaginal" })), Type::Sucking);
    Expect("both detected are mixed", Pick(BOTH, NOTHING), Type::Mixed);

    Expect("kissing during tagged sex squishes", Pick(NOTHING, Tags({ "Kissing", "Vaginal" })), Type::Squishing);
    Expect("undetected fingering squishes", Pick(NOTHING, Tags({ "Fingering" })), Type::Squishing);
    Expect("undetected cunnilingus sucks", Pick(NOTHING, Tags({ "Cunnilingus", "Oral" })), Type::Sucking);
    Expect("undetected threesome is mixed", Pick(NOTHING, Tags({ "Anal", "Blowjob" })), Type::Mixed);

    // Third argument: what PPA voices by itself
    Expect("intercourse voiced by PPA is left to PPA", Pick(BODY, Tags({ "Vaginal" }), BODY), Type::Quiet);
    Expect("blowjob voiced by PPA is left to PPA", Pick(ORAL, Tags({ "Blowjob" }), ORAL), Type::Quiet);
    Expect("PPA in both, SexLab silent", Pick(BOTH, NOTHING, BOTH), Type::Quiet);
    Expect("a dildo next to a blowjob voiced by PPA squishes", Pick(BOTH, NOTHING, ORAL), Type::Squishing);
    Expect("licking next to intercourse voiced by PPA sucks", Pick(BOTH, NOTHING, BODY), Type::Sucking);
    Expect("handjob voiced by PPA is left to PPA", Pick(NOTHING, Tags({ "Handjob" }), BODY), Type::Quiet);
    Expect("tags do not add an act while PPA voices another", Pick(NOTHING, Tags({ "Vaginal", "Oral" }), BODY), Type::Quiet);
    Expect("without PPA nothing changes", Pick(BODY, Tags({ "Vaginal" }), NOTHING), Type::Squishing);

    // Fourth argument: None makes the voices soft, Quiet does not
    const auto rough = [](std::set<std::string, std::less<>> a_tags) { return IsRough([&](std::string_view a_tag) { return a_tags.contains(a_tag); }); };
    Expect("spanking keeps the full voice", Pick(NOTHING, NOTHING, NOTHING, rough({ "Spanking" })), Type::Quiet);
    Expect("a tender kiss gets the soft voice", Pick(NOTHING, NOTHING, NOTHING, rough({ "Kissing", "Loving" })), Type::None);
    // Fifth argument: the stage kisses
    Expect("kissing gets the kiss sound", Pick(NOTHING, NOTHING, NOTHING, false, true), Type::Kiss);
    Expect("no kiss sound over intercourse", Pick(BODY, NOTHING, NOTHING, false, true), Type::Squishing);
    Expect("no kiss sound over intercourse voiced by PPA", Pick(BODY, NOTHING, BODY, false, true), Type::Quiet);
    Expect("no kiss sound in a rough stage", Pick(NOTHING, NOTHING, NOTHING, true, true), Type::Quiet);
    Expect("rough sex still squishes", Pick(BODY, NOTHING, NOTHING, rough({ "Forced" })), Type::Squishing);

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
