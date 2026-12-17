// Dwemer: menu — page "Hotkeys" (spec §4 item 8). Storage and rules of the keys are in Widgets (W::Key) and HotkeyRules.h.
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"

namespace Menu::Pages
{
    void RenderHotkeys()
    {
        const auto& info = kPages[kHotkeys];
        PageHeader(kHotkeys, info.icon, info.title, info.hasReset);

        // Modifier bar. Its own card: the line under the key says what it does for the keys below.
        if (W::BeginCard(nullptr, "Modifier", true)) {
            W::Key("iKeyMod", Menu::HotkeyLabel("iKeyMod"), "Hold it: second action of a key",
                "Holding this key while pressing Advance, the partner key or an enjoyment key gives that key a second action. "
                "The keys that have one say so under their name. Left and Right Shift always count as the modifier too, so "
                "changing this key does not remove the second actions from Shift.");
            W::EndCard();
        }

        W::BeginColumns();

        if (W::BeginCard(nullptr, "Anywhere")) {
            // Modifier actions (sslThreadController.OnKeyDown): the partner key cycles the other way inside a scene.
            W::Key("iTargetActor", Menu::HotkeyLabel("iTargetActor"), "Modifier + key: previous partner (in a scene)",
                Tr("$SSL_iTargetActorHighlight",
                    "After pressing this hotkey, place your crosshairs over an actor until you receive a notification that the actor is "
                    "targeted. In a scene it changes the partner you adjust."));
            W::Key("iToggleFreeCamera", Menu::HotkeyLabel("iToggleFreeCamera"), nullptr,
                Tr("$SSL_iToggleFreeCameraHighlight",
                    "Toggles the free flying camera, same as entering TFC in the console. Enabled at all times, in or out of a scene."));
            W::Key("iToggleThreadControl", Menu::HotkeyLabel("iToggleThreadControl"), nullptr,
                "Takes control of the scene of the actor you have targeted (or your own scene), so that the scene keys work for it. "
                "Press again to let go.");
            W::EndCard();
        }
        W::NextColumn();

        if (W::BeginCard(nullptr, "In a scene")) {
            W::Key("iKeyAdvance", Menu::HotkeyLabel("iKeyAdvance"), "Modifier + key: back one stage", "Goes to the next stage of the scene.");
            W::Key("iKeyEnd", Menu::HotkeyLabel("iKeyEnd"), nullptr, "Ends the scene you are in.");
            W::Key("iChangeAnimation", Menu::HotkeyLabel("iChangeAnimation"), nullptr, "Picks another scene for the same actors.");
            W::Key("iMoveScene", Menu::HotkeyLabel("iMoveScene"), nullptr, "Relocates the center of the scene: walk to the new spot, then hold this key.");
            W::Key("iToggleSceneGraph", Menu::HotkeyLabel("iToggleSceneGraph"), nullptr, "Shows or hides the scene graph (the stage map).");
            W::EndCard();
        }
        W::NextColumn();

        if (W::BeginCard(nullptr, "Scene interface")) {
            W::Key("iFocusSceneHUD", Menu::HotkeyLabel("iFocusSceneHUD"), nullptr,
                "Switches the mouse between the scene interface and the camera. With the scene pult the game keeps running.");
            W::Key("iToggleSceneHUD", Menu::HotkeyLabel("iToggleSceneHUD"), nullptr, "Hides or shows the scene interface (with the pult: all of it).");
            W::EndCard();
        }
        W::NextColumn();

        if (W::BeginCard(nullptr, "Enjoyment game")) {
            // The left and right mouse button cannot be captured (they drive the menu): the buttons 1-3 are the way to them.
            W::KeyMouse("iGameRaiseEnjKey", Menu::HotkeyLabel("iGameRaiseEnjKey"), "Modifier + key: for the partner",
                "Raises the enjoyment of the player in the enjoyment game (it must be on in the Enjoyment page).");
            W::KeyMouse("iGameHoldbackKey", Menu::HotkeyLabel("iGameHoldbackKey"), "Modifier + key: for the partner",
                "Holds the enjoyment of the player back in the enjoyment game (it must be on in the Enjoyment page).");
            W::EndCard();
        }

        W::EndColumns();
        W::Note("Conflicts with Skyrim's own controls are not detected.");
    }
}
