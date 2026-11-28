// Standalone behaviour test of src/Thread/AdultHeightPolicy.h (no game, no CommonLib).
// Build: cl /std:c++latest /EHsc /nologo tests\AdultHeightPolicyTest.cpp /Fe:<out>.exe
// Tag sets below are the real stage tags of the installed Petite packs (Anubs Petite 04.2026, Billyy Petite 9.4).
#include "../src/Thread/AdultHeightPolicy.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <initializer_list>
#include <set>
#include <string>
#include <string_view>

using namespace Thread::AdultHeight;

namespace
{
    int failures = 0;

    std::string Lower(std::string_view s)
    {
        std::string r{ s };
        std::ranges::transform(r, r.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return r;
    }

    // A scene with these tags; tag lookup is case-insensitive like BSFixedString.
    unsigned MaskOf(std::initializer_list<std::string_view> a_tags)
    {
        std::set<std::string> tags;
        for (auto t : a_tags) tags.insert(Lower(t));
        return SceneProfileMask([&](std::string_view t) { return tags.contains(Lower(t)); });
    }

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    bool DecodesTo(unsigned a_mask, Profile a_profile)
    {
        const auto p = DecodeProfile(a_mask);
        return p && *p == a_profile;
    }
}

int main()
{
    // Anubs petite male scenes: "shota" next to the male profile tag.
    Expect("Anubs shota+smf is PetiteMaleSMF", DecodesTo(MaskOf({ "shota", "smf" }), Profile::PetiteMaleSMF));
    Expect("Anubs shota+msmf is PetiteMaleMSMF", DecodesTo(MaskOf({ "shota", "msmf" }), Profile::PetiteMaleMSMF));
    Expect("Anubs shota+smsmf is PetiteMaleSMSMF", DecodesTo(MaskOf({ "shota", "smsmf" }), Profile::PetiteMaleSMSMF));
    Expect("Anubs shota+smff is PetiteMaleSMFF", DecodesTo(MaskOf({ "shota", "smff" }), Profile::PetiteMaleSMFF));
    Expect("Anubs shota alone stays Normal (as before 2.19.9)", DecodesTo(MaskOf({ "shota" }), Profile::Normal));

    // Billyy petite scenes: "Petite" and its legacy name "loli".
    Expect("Billyy Petite+loli is PetiteFemale", DecodesTo(MaskOf({ "Petite", "loli" }), Profile::PetiteFemale));
    Expect("loli alone is PetiteFemale", DecodesTo(MaskOf({ "loli" }), Profile::PetiteFemale));
    Expect("Petite alone is PetiteFemale", DecodesTo(MaskOf({ "petite" }), Profile::PetiteFemale));
    Expect("untagged scene is Normal", DecodesTo(MaskOf({ "vaginal" }), Profile::Normal));
    Expect("Petite+smf stays ambiguous", !DecodeProfile(MaskOf({ "Petite", "smf" })).has_value());

    // Dovalab21's case: a 0.85 man with a normal woman, an Anubs MF scene (male role first, no height marks).
    const Participant actors[]{ { true, false, 0.85f }, { false, true, 1.0f } };
    const auto actorProfile = Classify(actors, 0.85f);
    Expect("0.85 man + normal woman is PetiteMaleSMF", actorProfile == Profile::PetiteMaleSMF);
    const Role roles[]{ { true, false, 1.0f, false, false }, { false, true, 1.0f, false, false } };
    const auto mask = MaskOf({ "shota", "smf" });
    const auto sceneRoles = ResolveRoles(roles, mask, 0.85f);
    Expect("Anubs smf roles resolve", sceneRoles.has_value());
    Expect("Anubs smf scene matches the actors", sceneRoles && MatchesProfile(actorProfile, mask, *sceneRoles));
    const std::vector<bool> actorShort{ true, false };
    Expect("the short man takes the male role", sceneRoles && MatchesAssignment(actorShort, *sceneRoles));

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
