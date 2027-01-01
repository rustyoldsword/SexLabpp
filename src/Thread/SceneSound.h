#pragma once

// Dwemer: which sound effect a running stage gets. Stock P+ plays the squishing sound whenever it sees neither penetration nor
// oral contact, so scenes of kissing or hugging sounded like intercourse. What the bodies do decides first; when no such
// contact is detected, the tags of the stage decide, and a stage without a sex act stays silent.
// Plain logic without CommonLib, tested by tests/SceneSoundTest.cpp.

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace Thread::SceneSound
{
    // The values are read by sslThreadModel.psc
    enum class Type : std::int32_t
    {
        None = 0,  // hugging, foreplay: no effect, and the voices stay soft
        Squishing = 1,
        Sucking = 2,
        Mixed = 3,
        Quiet = 4,  // no effect either, but not a gentle stage: PPA voices the act, or it is a rough one. Voices as usual
        Kiss = 5,  // a soft kiss (KissSound), and the voices stay soft
    };

    struct Acts
    {
        bool body{ false };  // penetration, or anything else at the crotch
        bool oral{ false };
    };

    template <class HasTag>
    Acts GetTaggedActs(const HasTag& a_hasTag)
    {
        static constexpr std::array<std::string_view, 23> body{ "Vaginal", "Anal", "Penetration", "DoublePenetration", "TriplePenetration",
            "Fingering", "Fisting", "Toys", "Grinding", "Tribadism", "Masturbation", "Handjob", "Boobjob", "Buttjob", "Footjob", "Cowgirl",
            "ReverseCowgirl", "Doggy", "Missionary", "ProneBone", "Spitroast", "ReverseSpitroast", "Oviposition" };
        static constexpr std::array<std::string_view, 9> oral{ "Oral", "Blowjob", "Deepthroat", "Cunnilingus", "SixtyNine", "69", "Rimming",
            "FaceSitting", "BreastSucking" };
        return { std::ranges::any_of(body, a_hasTag), std::ranges::any_of(oral, a_hasTag) };
    }

    // Stages without a sex act that are anything but tender
    template <class HasTag>
    bool IsRough(const HasTag& a_hasTag)
    {
        static constexpr std::array<std::string_view, 6> rough{ "Spanking", "Asphyxiation", "Humiliation", "Forced", "Ryona", "Gore" };
        return std::ranges::any_of(rough, a_hasTag);
    }

    // a_voiced: acts that already have their own sound (PPA). They count as seen, but SexLab adds nothing to them.
    constexpr Type Pick(const Acts& a_detected, const Acts& a_tagged, const Acts& a_voiced = {}, bool a_rough = false, bool a_kissing = false)
    {
        Acts acts{ a_detected.body || a_voiced.body, a_detected.oral || a_voiced.oral };
        if (!acts.body && !acts.oral) {
            acts = a_tagged;
        }
        if (!acts.body && !acts.oral) {
            return a_rough ? Type::Quiet : a_kissing ? Type::Kiss : Type::None;
        }
        acts.body = acts.body && !a_voiced.body;
        acts.oral = acts.oral && !a_voiced.oral;
        if (acts.body && acts.oral) {
            return Type::Mixed;
        }
        return acts.oral ? Type::Sucking : acts.body ? Type::Squishing : Type::Quiet;
    }
}
