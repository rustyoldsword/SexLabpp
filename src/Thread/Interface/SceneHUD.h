#pragma once

#include "Thread/Interface/UI/Scale.h"
#include "Thread/Interface/UI/Theme.h"
#include "Thread/Interface/UI/Window.h"
#include "Thread/Thread.h"
#include "Util/Script.h"

#include <memory>
#include <mutex>

#include "Thread/Interface/Pult/ScenePult.h"  // Dwemer: pult

namespace Thread::Interface
{
    enum class PanelId : std::uint8_t
    {
        kNone,
        kThreadConfig,
        kSceneSelect,
        kOffsetAdjust,
        kElementControl,
        kClothing,
    };

    class SceneHUD final
    {
      public:
        // Render and input run on the game thread, but the thread scripts call Init/Destroy/SetFocus/the updates
        // from Papyrus VM threads (natives registered tasklet-callable), and DestroyInstance frees the Instance that
        // Render reads. Every entry point therefore takes LockUI(). Lock order: LockUI() before Instance::_mInstances,
        // never the other way round. The debug node draw calls (game thread only) take no lock.
        static SceneHUD& GetSingleton();
        [[nodiscard]] std::unique_lock<std::recursive_mutex> LockUI() const { return std::unique_lock{ _uiMutex }; }
        // A save is about to load: the HUD and every pult state (thread, Freeze/Mute, history, target) are dropped
        void ResetForLoad();

        bool Register();
        void Init(RE::TESQuest* a_quest);
        void Destroy();

        void SetFocus(bool a_focused);
        void OpenPanel(PanelId a_panel);
        // Dwemer: pult - always-on pult for player scenes (bPatchScenePult); hotkey actions from Papyrus
        [[nodiscard]] bool IsPultMode() const;
        // Dwemer: the player is held captive (StorageUtil "SexLab.PlayerControlLock"): the HUD shows the scene, the
        // camera button works, nothing on it steers the scene. Set by sslThreadModel for the whole scene.
        [[nodiscard]] bool IsViewOnly() const;
        void OnPultHotkey(int a_action);
        [[nodiscard]] const Pult::SceneHistory* GetPultHistory() const;
        // The pult's Keep heels lock, for every Undress of this scene (pult buttons and the Clothing tab alike)
        [[nodiscard]] bool PultKeepsHeels() const { return IsPultMode() && _pult.KeepsHeels(); }
        // The thread is gone: its pult state (Freeze, Mute, Keep heels, scene history) goes with it.
        void OnThreadEnded(RE::TESQuest* a_quest);
        // The stock SLP+ menu (tabs on the right): in a pult scene only its own key or Settings on the pult open it.
        [[nodiscard]] bool IsPultMenuOpen() const { return _pultMenuOpen; }
        void TogglePultMenu();
        // Dwemer: menu - bPatchScenePult flipped while a scene runs (Menu::PultSwitch, main thread). Leaves mouse mode,
        // gives back the game HUD hidden with the hide key, switches the render path of the open HUD (pult <-> stock)
        // and dispatches sslThreadController.SLPP_SetPultScene so Papyrus re-registers the scene keys. Without a
        // player thread it only records the value for the thread still linked (the next scene reads the setting).
        void SetPultEnabledLive(bool a_on);
        // Called back when SLPP_SetPultScene(a_on) returned: from then on Papyrus leaves the focus/hide keys to us.
        void OnPultSceneSet(RE::TESQuest* a_quest, bool a_on);
        void CloseAllPanels();
        void SetRenderEnabled(bool a_enabled) { _renderEnabled = a_enabled; }

        void UpdateStageTimer(float a_duration, float a_timer);
        void UpdateHighlightedPartner(RE::Actor* a_partner);
        void UpdateEnjoyment(RE::Actor* a_actor, float a_enjoyment, RE::BSFixedString a_interactions);
        void RegisterRaiseEnjoymentAttempt(RE::Actor* a_actor, float a_nextTimeCycle);
        void RefreshStageOffsets();
        void RebuildSceneList();

        // Debug node overlay. Collision code feeds shapes through these only; the element itself is private to the HUD.
        [[nodiscard]] bool IsDebugNodeDrawEnabled() const;
        void DebugNodeDrawBeginFrame();
        void DebugNodeDrawPublish();
        void DebugNodeDrawAddRing(const RE::NiPoint3& a_center, const RE::NiPoint3& a_right, const RE::NiPoint3& a_up, float a_radius);
        void DebugNodeDrawAddTaperedCapsule(const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, float a_startRadius, float a_endRadius);

        [[nodiscard]] bool IsActive() const { return _linkedThread != nullptr; }
        [[nodiscard]] bool ShouldRender() const { return IsActive() && !RE::UI::GetSingleton()->GameIsPaused() && _renderEnabled; }
        [[nodiscard]] bool IsFocused() const { return _focused; }
        [[nodiscard]] bool IsPanelOpen(PanelId a_panel) const { return _activePanel == a_panel; }
        [[nodiscard]] RE::TESQuest* GetLinkedThread() const { return _linkedThread; }
        [[nodiscard]] SceneHUD* GetForThread(RE::TESQuest* a_quest) { return a_quest && _linkedThread == a_quest ? this : nullptr; }
        [[nodiscard]] Instance* GetThreadInstance() const { return _linkedThread ? Instance::GetInstance(_linkedThread) : nullptr; }
        [[nodiscard]] const Script::ObjectPtr& GetThreadScript() const { return _threadScript; }
        [[nodiscard]] const Script::CallbackPtr& GetCallback() const { return _callback; }
        [[nodiscard]] UI::Scale& GetScale() { return _scale; }

      private:
        struct Elements;

        SceneHUD() = default;
        ~SceneHUD();

        static void __stdcall RenderCallback();
        // Dwemer: pult - focus/hide/free-camera keys; in mouse mode the framework keeps keys from Papyrus
        static bool __stdcall InputCallback(RE::InputEvent* a_event);
        void OnPultKey(std::uint32_t a_code);
        bool OnClassicMenuKey(std::uint32_t a_code);  // Dwemer: menu - iPultMenu with the stock HUD
        // Hide key in a pult scene: everything goes (incl. Skyrim's HUD, as console "tm") but a small "show" plate.
        void SetPultHidden(bool a_hidden);
        void Render();

        mutable std::recursive_mutex _uiMutex;
        // The game sends typed characters (CharEvent, which SKSE Menu Framework hands to ImGui) only while text input
        // is allowed in its ControlMap. Allowed while one of our text fields is active, given back otherwise.
        void SetTextInput(bool a_allow);
        bool _textInputAllowed{ false };
        RE::TESQuest* _linkedThread{};
        Script::ObjectPtr _threadScript{};
        Script::CallbackPtr _callback{};
        UI::Scale _scale;
        UI::FrameworkWindow _window;
        std::unique_ptr<Elements> _elements;
        PanelId _activePanel{ PanelId::kNone };
        bool _registered{ false };
        bool _focused{ false };
        bool _renderEnabled{ true };

        // Dwemer: pult - lives with the thread, not with the UI: closing the HUD with / or a scene move keeps it.
        // _pultEnabled is bPatchScenePult as it was when the thread was first shown, changed live by SetPultEnabledLive.
        Pult::ScenePult _pult;
        RE::TESQuest* _pultThread{ nullptr };
        Script::ObjectPtr _pultScript{};  // sslThreadController of _pultThread, kept while the UI is hidden with /
        bool _pultEnabled{ false };
        // Dwemer: menu - the DLL owns the focus/hide keys (Papyrus _bPultScene). Follows _pultEnabled, but on a live
        // switch-on only once Papyrus has let go (OnPultSceneSet), on a switch-off at once: a key press in between is
        // dropped, never handled twice.
        bool _pultKeys{ false };
        bool _pultHidden{ false };
        bool _menusHiddenByUs{ false };  // we turned Skyrim's menus off and must turn them back on
        bool _pultMenuOpen{ false };
        bool _menuGaveFocus{ false };    // the menu key switched the mouse on, so closing the menu switches it off
        SKSEMenuFramework::Model::InputEvent* _pultInput{ nullptr };
    };
}
