#pragma once

#include <vector>

// Keeps the arms calm in scenes OStim Anchor Align (any build) aligns; the rules are in ArmSteady.h.
// Both run in the frame hook on the main thread, around everything hooked there before SexLab (OAA included).
// SexLab.ini [Integrations] bOAASteadyArms = 0 switches it off (read at start).
namespace Integration::OAAArms
{
    // a_actors: the people in all scenes OAA aligns now. An actor no longer in the list is let go.
    void Before(const std::vector<RE::NiPointer<RE::Actor>>& a_actors);
    void After(float a_delta);
}
