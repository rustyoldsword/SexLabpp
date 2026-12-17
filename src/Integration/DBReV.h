#pragma once

// Dwemer: Dragonborn ReVoiced (closed-source SKSE plugin "DBReV", hooks the dialogue topic click).
// Proven by A/B tests (16.12): with DBReV loaded, an NPC that starts dialogue with the player during her SexLab scene,
// skipped or closed by the player, leaves her unable to move or act after the scene (survives save/load); without
// DBReV the same sequence is fine. With DBReV loaded and [Integrations] bBlockDialogueInSceneWithDBReV on, NPCs
// cannot start dialogue with the player while she is in a SexLab scene. Without DBReV nothing is installed.
namespace Integration::DBReV
{
    // kDataLoaded, after Settings::Initialize: detects the DLL, logs the result once and installs the start gate.
    void Install();
}
