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

    // OStim Anchor Align mode (2026-12-04): human scenes play at real heights, so only scenes animated for equal
    // heights may be used, by any height mix. Scenes animated for a height difference would be "corrected" by OAA.
    const std::vector<float> unit{ 1.0f, 1.0f };
    Expect("oaa_accepts_untagged_normal_roles", AcceptsAtRealHeight(MaskOf({ "Vaginal", "MF" }), { false, false }, unit));
    Expect("oaa_rejects_petite_tag", !AcceptsAtRealHeight(MaskOf({ "Petite", "Vaginal" }), { false, false }, unit));
    Expect("oaa_rejects_loli_tag", !AcceptsAtRealHeight(MaskOf({ "loli" }), { false, false }, unit));
    for (const auto tag : { "smf", "msmf", "smsmf", "smff" }) {
        const std::string name = std::string{ "oaa_rejects_petite_male_tag_" } + tag;
        Expect(name.c_str(), !AcceptsAtRealHeight(MaskOf({ "shota", tag }), { false, false }, unit));
    }
    Expect("oaa_rejects_petite_role_metadata", !AcceptsAtRealHeight(MaskOf({ "Vaginal" }), { true, false }, unit));
    Expect("oaa_accepts_shota_alone_untagged", AcceptsAtRealHeight(MaskOf({ "shota" }), { false, false }, unit));
    Expect("oaa_rejects_empty_roles", !AcceptsAtRealHeight(0, {}, {}));
    // a role animated for another height (big guy 1.15, 0.9) is a height-difference scene too: OAA reads it as 1.0
    Expect("oaa_rejects_big_role_scale", !AcceptsAtRealHeight(0, { false, false }, { 1.15f, 1.0f }));
    Expect("oaa_rejects_0_9_role_scale", !AcceptsAtRealHeight(0, { false, false }, { 1.0f, 0.9f }));
    Expect("oaa_accepts_near_unit_role_scale", AcceptsAtRealHeight(0, { false, false }, { 1.03f, 0.98f }));
    Expect("oaa_rejects_role_scale_count_mismatch", !AcceptsAtRealHeight(0, { false, false }, { 1.0f }));
    // creature scenes keep the old path: the Petite tag still decodes as before
    Expect("oaa_creature_scene_unchanged", DecodesTo(MaskOf({ "Petite" }), Profile::PetiteFemale));

    // Step 2 (2026-12-04): an OAA that reads the position heights from P++ takes untagged scenes with any role
    // scale (it uses the scale as the height the role was animated for)
    Expect("oaa_heights_accepts_big_role_scale", AcceptsWithRoleScales(0, { false, false }, { 1.15f, 1.0f }));
    Expect("oaa_heights_accepts_unit_roles", AcceptsWithRoleScales(MaskOf({ "Vaginal" }), { false, false }, unit));
    Expect("oaa_heights_rejects_petite_tag", !AcceptsWithRoleScales(MaskOf({ "Petite" }), { false, false }, unit));
    Expect("oaa_heights_rejects_short_role", !AcceptsWithRoleScales(0, { true, false }, unit));
    Expect("oaa_heights_rejects_nonsense_scale", !AcceptsWithRoleScales(0, { false, false }, { 0.1f, 1.0f }));
    Expect("oaa_heights_rejects_nan_scale", !AcceptsWithRoleScales(0, { false, false }, { std::nanf(""), 1.0f }));
    Expect("oaa_heights_rejects_empty", !AcceptsWithRoleScales(0, {}, {}));
    Expect("oaa_heights_rejects_count_mismatch", !AcceptsWithRoleScales(0, { false, false }, { 1.0f }));

    // The height each position is animated for, as handed to OAA: the role scale, or 0 = the actor's own height
    // for a short actor in a short role without a scale of its own (P++ keeps such an actor as she is)
    {
        const auto h = AnimatedHeights({ true, false }, { 1.0f, 1.0f }, { true, false });
        Expect("heights_short_role_short_actor_own_height", h.size() == 2 && h[0] == ownHeight && h[1] == 1.0f);
    }
    {
        const auto h = AnimatedHeights({ true, false }, { 0.85f, 1.0f }, { true, false });
        Expect("heights_short_role_with_scale_uses_scale", h.size() == 2 && h[0] == 0.85f && h[1] == 1.0f);
    }
    {
        const auto h = AnimatedHeights({ false, false }, { 1.15f, 1.0f }, { false, true });
        Expect("heights_normal_roles_use_role_scale", h.size() == 2 && h[0] == 1.15f && h[1] == 1.0f);
    }
    {
        // all short women in an ordinary scene: the roles are animated for 1.0, OAA aligns both
        const auto h = AnimatedHeights({ false, false }, { 1.0f, 1.0f }, { true, true });
        Expect("heights_short_group_normal_scene_unit", h.size() == 2 && h[0] == 1.0f && h[1] == 1.0f);
    }
    {
        const auto h = AnimatedHeights({ false }, { std::nanf("") }, { false });
        Expect("heights_nonsense_scale_is_unit", h.size() == 1 && h[0] == 1.0f);
    }
    // Scenes made for a height difference already fit: OAA has no business in them (owner, 2026-12-30)
    Expect("difference_petite_tag", IsHeightDifferenceScene(MaskOf({ "Petite", "Vaginal" }), { false, true }));
    Expect("difference_petite_tag_unmarked_roles", IsHeightDifferenceScene(MaskOf({ "Petite" }), { false, false }));
    Expect("difference_petite_male_tag", IsHeightDifferenceScene(MaskOf({ "smf" }), { true, false }));
    Expect("difference_short_role_without_tag", IsHeightDifferenceScene(MaskOf({ "Vaginal" }), { true, false }));
    Expect("difference_ordinary_scene_is_not", !IsHeightDifferenceScene(MaskOf({ "Vaginal" }), { false, false }));
    {
        const auto h = LeaveAloneHeights(3);
        Expect("leave_alone_every_position", h.size() == 3 && std::ranges::all_of(h, [](float v) { return v == leaveAlone; }));
        Expect("leave_alone_is_no_real_height", leaveAlone < 0.0f && leaveAlone != ownHeight);
    }
    Expect("heights_count_mismatch_empty", AnimatedHeights({ true, false }, { 1.0f }, { true, false }).empty());

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
