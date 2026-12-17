#include "Menu/PultSwitch.h"

#include "Menu/Actions.h"
#include "Thread/Interface/SceneHUD.h"

namespace Menu::PultSwitch
{
    // Dwemer: menu — spec §6a, in this order: (1) the setting; (2) a running player scene switches at once
    // (SceneHUD leaves mouse mode, gives back the game HUD, swaps pult <-> stock HUD, and has the thread script
    // re-register its keys through SLPP_SetPultScene); (3) Settings.yaml written right away, so quitting without
    // saving keeps the choice.
    void Apply(bool a_on)
    {
        Settings::bPatchScenePult = a_on;
        Thread::Interface::SceneHUD::GetSingleton().SetPultEnabledLive(a_on);
        Actions::MarkDirty();
        Actions::FlushIfDirty();
    }
}
