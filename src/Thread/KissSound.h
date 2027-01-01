#pragma once

// Dwemer: a soft kiss for stages of kissing. Plays the files cyupa01-04 of SexLab's own oral set directly: the sound record of
// that set also holds blowjob sounds, and its volume is meant for them.
namespace Thread::KissSound
{
    // At the head of a_actor. Any thread; the sound starts on the main one. Volume: SexLab.ini fKissSoundVolume x MCM SFX volume.
    void Play(RE::Actor* a_actor);
}
