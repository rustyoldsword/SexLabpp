#pragma once
// Dwemer: pult - the always-on scene control pult (Prism-style), drawn by SceneHUD in pult mode.
#include "Thread/Interface/Pult/PultClothing.h"
#include "Thread/Interface/Pult/PultState.h"

#include <mutex>
#include <string>
#include <vector>

#include "Util/Script.h"  // Dwemer: menu

namespace Thread
{
    class Instance;
}

namespace Thread::Interface
{
    class SceneHUD;
}

namespace Thread::Interface::Pult
{
    enum class PultAction : std::uint8_t
    {
        Browse = 0,
        Freeze = 1,
        SpeedUp = 2,
        SpeedDown = 3,
        Climax = 4,
    };

    class ScenePult final
    {
      public:
        void Render(SceneHUD& a_hud);
        static void RenderHiddenBadge(SceneHUD& a_hud);
        void Reset();
        void OnHotkey(SceneHUD& a_hud, PultAction a_action);
        // From the Papyrus thread: the action runs in the next Render (game/render thread).
        void QueueHotkey(PultAction a_action)
        {
            std::scoped_lock lock{ _queueLock };
            _queue.push_back(a_action);
        }
        [[nodiscard]] bool KeepsHeels() const { return _clothing.KeepHeels(); }
        void SetTarget(RE::Actor* a_actor) { _target = a_actor ? a_actor->GetHandle() : RE::ActorHandle{}; }  // a handle: survives the actor unloading
        [[nodiscard]] const SceneHistory& History() const { return _history; }
        // Dwemer: menu - the pult is switched off in a running scene: undo what only the pult can undo (Freeze, Mute).
        // Works on the pult's thread directly, whether or not the HUD is linked to it right now.
        void OnSwitchedOff(Instance& a_inst, RE::TESQuest* a_thread, const Script::CallbackPtr& a_callback);
        // Dwemer: menu - the "classic interface" question is dropped (counts as No); closed on its next draw.
        void CancelClassicAsk() { _askClassic = false; _askClassicOpen = false; }

      private:
        void RenderFull(SceneHUD& a_hud);
        void RenderCollapsed(SceneHUD& a_hud);
        // Dwemer: menu - the Yes/No question of the classic-interface button (header and folded line).
        void RenderClassicAsk(SceneHUD& a_hud);
        void AskClassic() { _askClassic = true; _askClassicOpen = true; }
        // Window placement shared by both looks: the bottom-left corner stays put when the height changes.
        void PlaceWindow(float a_width, float a_height);
        void ApplySpeed(SceneHUD& a_hud, const FreezeState::Apply& a_apply);
        static void ApplySpeed(Instance& a_inst, RE::TESQuest* a_thread, const Script::CallbackPtr& a_callback,
            const FreezeState::Apply& a_apply);  // Dwemer: menu
        void StepSpeed(SceneHUD& a_hud, int a_direction);
        void ToggleFreeze(SceneHUD& a_hud);
        void Climax(SceneHUD& a_hud);
        void GoToScene(SceneHUD& a_hud, const std::string& a_id);
        void SceneBack(SceneHUD& a_hud);
        void SceneForward(SceneHUD& a_hud);

        FreezeState _freeze;
        SceneHistory _history;
        PultClothing _clothing;
        bool _mute{ false };
        RE::ActorHandle _target{};
        std::string _lastSceneId;
        float _lastHeight{ 0.0f };  // window height drawn last frame (bottom anchor)
        WindowSpot _spot;           // the place the user dragged the pult to
        bool _askClassic{ false };      // Dwemer: menu - the question is wanted on screen
        bool _askClassicOpen{ false };  // OpenPopup still to be called for it
        std::mutex _queueLock;
        std::vector<PultAction> _queue;
    };
}
