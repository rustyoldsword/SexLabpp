// Standalone behaviour test of src/Registry/StraponRoles.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 StraponRolesTest
#include "../src/Registry/StraponRoles.h"

#include <cstdio>
#include <set>
#include <string>

using namespace Registry::StraponRoles;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    // The bits of Registry::ActorFragment::Value
    constexpr Bits BITS{ .male = 1 << 0, .female = 1 << 1, .human = 1 << 2, .futa = 1 << 4 };
    constexpr std::uint32_t M = 1 | 4, F = 2 | 4, H = 16 | 4, WOLF = 2 | (9 << 3), SUB = 1 << 9, VAMPIRE = 1 << 3;

    std::multiset<std::uint32_t> Set(std::vector<std::uint32_t> a_values) { return { a_values.begin(), a_values.end() }; }

    std::set<std::multiset<std::uint32_t>> Unique(const std::vector<std::vector<std::uint32_t>>& a_casts)
    {
        std::set<std::multiset<std::uint32_t>> result;
        for (const auto& cast : a_casts) result.insert(Set(cast));
        return result;
    }

    using Casts = std::set<std::multiset<std::uint32_t>>;
}

int main()
{
    Expect("two women: one of them may take the male role", Unique(GetCasts(BITS, { F, F })) == Casts{ Set({ M, F }) });
    Expect("never two male roles for two women", !Unique(GetCasts(BITS, { F, F })).contains(Set({ M, M })));
    Expect("three women: one or two male roles", Unique(GetCasts(BITS, { F, F, F })) == Casts{ Set({ M, F, F }), Set({ M, M, F }) });
    Expect("the submissive mark stays with its actor, either woman may wear it",
        Unique(GetCasts(BITS, { F, F | SUB })) == Casts{ Set({ M, F | SUB }), Set({ F, M | SUB }) });
    Expect("a vampire stays a vampire", Unique(GetCasts(BITS, { F | VAMPIRE, F })) == Casts{ Set({ M | VAMPIRE, F }), Set({ F | VAMPIRE, M }) });
    Expect("one woman alone: nothing to add", GetCasts(BITS, { F }).empty());
    Expect("nobody: nothing to add", GetCasts(BITS, {}).empty());
    Expect("a man is present: stock search only", GetCasts(BITS, { M, F, F }).empty());
    Expect("a futa is present: stock search only", GetCasts(BITS, { H, F }).empty());
    Expect("a creature is present: stock search only", GetCasts(BITS, { F, F, WOLF }).empty());
    Expect("two men: stock search only", GetCasts(BITS, { M, M }).empty());

    const auto tagged = [](std::set<std::string_view> a_tags) { return [=](std::string_view a_tag) { return a_tags.contains(a_tag); }; };
    Expect("a normal scene may be added", IsAllowedScene("Billyy Missionary 1", tagged({ "MF", "Vaginal" })));
    Expect("Petite scenes are never added", !IsAllowedScene("Some Scene", tagged({ "Petite" })));
    Expect("loli scenes are never added", !IsAllowedScene("Some Scene", tagged({ "loli" })));
    Expect("shota scenes are never added", !IsAllowedScene("Some Scene", tagged({ "shota" })));
    Expect("an untagged one is caught by its name, any case", !IsAllowedScene("Anub SHOTA Doggy", tagged({})) && !IsAllowedScene("Petite Doggy", tagged({})) && !IsAllowedScene("xLoli 2", tagged({})));

    const std::vector<std::string> marked{ "Anubs_Cowgirl_A1_S1", "a_shotacowgirl_A1_S1" }, clean{ "rq18B_B_Miss_A1_S1" };
    Expect("one marked only in its animation names is caught too", !IsAllowedScene("Cowgirl 7", tagged({ "MF" }), marked));
    Expect("ordinary animation names do not matter", IsAllowedScene("Cowgirl 7", tagged({ "MF" }), clean));

    // The share of strap-on scenes: a_roll is 1..100
    const auto rolled = [](int a_chance) {
        int hits = 0;
        for (int roll = 1; roll <= 100; ++roll) hits += WantsStrapon(a_chance, roll);
        return hits;
    };
    Expect("chance 15 wins 15 rolls of 100", rolled(15) == 15);
    Expect("chance 0 never wins, 100 always does", rolled(0) == 0 && rolled(100) == 100);

    // Scenes as numbers: negative = with a strap-on
    const auto isStrapon = [](int a_scene) { return a_scene < 0; };
    using Scenes = std::vector<int>;
    Scenes list{ 1, -2, 3, -4, -5 };
    Expect("without a strap-on: only the lesbian scenes stay", SetAsideOtherKind(list, false, isStrapon) == Scenes{ -2, -4, -5 } && list == Scenes{ 1, 3 });
    list = { 1, -2, 3, -4, -5 };
    Expect("with a strap-on: only the strap-on scenes stay", SetAsideOtherKind(list, true, isStrapon) == Scenes{ 1, 3 } && list == Scenes{ -2, -4, -5 });
    list = { -2, -4 };
    Expect("no lesbian scene to play: the list is left alone", SetAsideOtherKind(list, false, isStrapon).empty() && list == Scenes{ -2, -4 });
    list = { 1, 3 };
    Expect("no strap-on scene to play: the list is left alone", SetAsideOtherKind(list, true, isStrapon).empty() && list == Scenes{ 1, 3 });

    std::printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
    return failures != 0;
}
