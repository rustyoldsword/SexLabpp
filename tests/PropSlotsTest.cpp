// Standalone behaviour test of src/Thread/Interaction/NiSurface/PropSlots.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 PropSlotsTest
#include "../src/Thread/Interaction/NiSurface/PropSlots.h"

#include <cstdio>

using namespace Thread::Interaction::NiSurface::Prop;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    // Scene graph stand-in
    struct Node
    {
        Node* parent{ nullptr };
    };
}

int main()
{
    using Slots = std::array<int, 3>;
    const auto held = [](const Slots& a_slots, int a_value) { return std::ranges::find(a_slots, a_value) - a_slots.begin(); };

    Slots slots{};
    KeepSlots(slots, std::vector{ 7, 8 });
    Expect("both_props_get_a_slot", held(slots, 7) < 3 && held(slots, 8) < 3 && held(slots, 7) != held(slots, 8));

    // motion of a prop is tracked by its slot number: another prop leaving or the game's list being reordered must not renumber it
    const auto place = held(slots, 8);
    KeepSlots(slots, std::vector{ 8 });
    Expect("slot_survives_a_neighbour_leaving", held(slots, 8) == place && held(slots, 7) == 3);
    KeepSlots(slots, std::vector{ 9, 10, 8 });
    Expect("slot_survives_reordering", held(slots, 8) == place && held(slots, 9) < 3 && held(slots, 10) < 3);

    KeepSlots(slots, std::vector{ 9, 10, 8, 11, 12 });
    Expect("overflow_is_dropped", held(slots, 8) == place && held(slots, 11) == 3 && held(slots, 12) == 3);
    KeepSlots(slots, std::vector{ 12, 12, 12 });
    Expect("a_prop_is_listed_once", std::ranges::count(slots, 12) == 1 && std::ranges::count(slots, 0) == 2);
    KeepSlots(slots, std::vector<int>{});
    Expect("all_free_after_the_scene", std::ranges::count(slots, 0) == 3);

    // root > hand > weapon > sword; animObject > dildo; another actor
    Node root, hand{ &root }, weapon{ &hand }, sword{ &weapon }, animObject{ &hand }, dildo{ &animObject }, stranger, chair{ &stranger };
    const std::array<const Node*, 2> watched{ &animObject, nullptr };
    Expect("prop_in_the_hand_is_ours", HangsElsewhere(&sword, &root, watched));
    Expect("prop_on_a_watched_node_is_not_counted_twice", !HangsElsewhere(&dildo, &root, watched));
    Expect("prop_of_another_actor_is_not_ours", !HangsElsewhere(&chair, &root, watched));
    Expect("detached_or_missing_prop", !HangsElsewhere(&stranger, &root, watched) && !HangsElsewhere<Node>(nullptr, &root, watched));
    Expect("no_actor_3d", !HangsElsewhere<Node>(&sword, nullptr, watched));

    std::printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
