#pragma once

// Dwemer: menu
// Fills Integration::Detected from the game (SKSE plugin list, load order, settings). Touches game data, read only: call it
// on the main thread or a Papyrus VM thread (the native does); the menu refreshes a cached copy through an AddTask.
#include "Integration/IntegrationRules.h"

namespace Integration
{
    Detected Detect();
}
