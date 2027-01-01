#pragma once

#include "Thread/SceneSound.h"

// Dwemer: PPA (AccuratePenetration.dll) voices every stroke of a penis or strap-on it drives. The generic SexLab sound for the
// same act would only play over it. PPA reports what it drives, so nothing is guessed: props, fingers and tongues are not in
// its reports and keep the SexLab sound.
namespace Integration::PPASounds
{
    // Call once on the main thread, at kDataLoaded or later. Does nothing without PPA.
    void Connect();

    // What PPA is voicing right now on any of these actors. Any thread.
    Thread::SceneSound::Acts GetVoiced(const std::vector<RE::Actor*>& a_actors);
}
