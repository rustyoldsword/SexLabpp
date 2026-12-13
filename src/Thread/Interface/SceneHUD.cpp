#include "SceneHUD.h"
#include "Elements/AnimSpeedOverlay.h"
#include "Elements/ClothingPanel.h"
#include "Elements/ElementCtrlPanel.h"
#include "Elements/EnjBarsOverlay.h"
#include "Elements/OffsetAdjustPanel.h"
#include "Elements/PseudoPanelStack.h"
#include "Elements/SceneSelectPanel.h"
#include "Elements/ThreadConfigPanel.h"
#include "Elements/DebugNodeDraw.h"
#include "Registry/Util/LegDebug.h"
#include "Pult/PultStyle.h"  // Dwemer: pult
#include "Pult/ScenePult.h"
#include "Pult/VialsOverlay.h"

namespace Thread::Interface
{
    struct SceneHUD::Elements
    {
        AnimSpeedOverlay animSpeedOverlay;
        EnjBarsOverlay enjoymentBarsOverlay;
        ThreadConfigPanel threadConfigPanel;
        SceneSelectPanel sceneSelectPanel;
        OffsetAdjustPanel offsetAdjustPanel;
        ClothingPanel clothingPanel;
        ElementCtrlPanel elementCtrlPanel;
        PseudoPanelStack pseudoPanelStack;
        DebugNodeDraw debugNodeDraw;
        Pult::VialsOverlay vialsOverlay;  // Dwemer: pult
    };

    SceneHUD& SceneHUD::GetSingleton()
    {
        static SceneHUD singleton;
        return singleton;
    }

    SceneHUD::~SceneHUD() = default;

    bool SceneHUD::Register()
    {
        if (_registered)
            return true;
        if (!SKSEMenuFramework::IsInstalled()) {
            logger::warn("SceneHUD::Register >> SKSE Menu Framework not installed");
            return false;
        }
        if (!_window.Register(RenderCallback, false)) {
            logger::error("SceneHUD::Register >> AddWindow failed");
            return false;
        }

        _registered = true;
        _pultInput = SKSEMenuFramework::AddInputEvent(InputCallback);  // Dwemer: pult
        logger::info("SceneHUD::Register >> UI window registered");
        return true;
    }

    void SceneHUD::Init(RE::TESQuest* a_quest)
    {
        const auto uiLock = LockUI();
        if (!a_quest)
            return;
        if (!_registered) {
            logger::warn("SceneHUD::Init >> UI window is not registered");
            return;
        }
        if (IsActive())
            Destroy();

        _linkedThread = a_quest;
        _threadScript = Script::GetScriptObject(_linkedThread, "sslThreadController");
        auto* instance = GetThreadInstance();
        if (!instance) {
            logger::warn("SceneHUD::Init >> thread instance is null");
            _linkedThread = nullptr;
            _threadScript = nullptr;
            return;
        }

        float scaleMultiplier = instance->GetThreadProperty<float>("VarUI_MenuScaleMult");
        if (scaleMultiplier <= 0.0f) {
            scaleMultiplier = 1.0f;
            instance->SetThreadProperty<float>("VarUI_MenuScaleMult", scaleMultiplier);
        }
        _scale.SetMultiplier(scaleMultiplier);

        float textScaleMultiplier = instance->GetThreadProperty<float>("VarUI_TextScaleMult");
        if (textScaleMultiplier <= 0.0f) {
            textScaleMultiplier = 1.0f;
            instance->SetThreadProperty<float>("VarUI_TextScaleMult", textScaleMultiplier);
        }
        _scale.SetTextMultiplier(textScaleMultiplier);

        _activePanel = PanelId::kNone;
        _focused = false;
        _elements = std::make_unique<Elements>();
        _elements->enjoymentBarsOverlay.Init(*instance);
        _elements->vialsOverlay.Init(*instance);  // Dwemer: pult - slots made here, updates only fill them
        if (_pultThread != a_quest) {  // Dwemer: pult - a new thread, not the same one reopened after /
            _pult.Reset();
            _pultThread = a_quest;
            _pultScript = _threadScript;
            _pultEnabled = Settings::bPatchScenePult;
        }
        _window.SetBlocksInput(false);
        _window.Open();
        logger::info("SceneHUD::Init >> scene UI active");
    }

    void SceneHUD::Destroy()
    {
        const auto uiLock = LockUI();
        if (!IsActive() && !_elements)
            return;

        _window.SetBlocksInput(false);
        _window.Close();
        SetTextInput(false);  // never leave the game in text entry
        _elements.reset();
        _focused = false;  // Dwemer: pult - never leave a closed HUD in mouse mode
        SetPultHidden(false);  // and never leave Skyrim's HUD switched off
        _activePanel = PanelId::kNone;
        _linkedThread = nullptr;
        _threadScript = nullptr;
        logger::info("SceneHUD::Destroy >> scene UI deactivated");
    }

    void __stdcall SceneHUD::RenderCallback()
    {
        auto& self = GetSingleton();
        const auto uiLock = self.LockUI();
        self.Render();
    }

    void SceneHUD::SetTextInput(bool a_allow)
    {
        if (a_allow == _textInputAllowed)
            return;
        if (auto* controls = RE::ControlMap::GetSingleton()) {
            controls->AllowTextInput(a_allow);  // a counter in the game: every true is matched by one false
            _textInputAllowed = a_allow;
            logger::info("SceneHUD: text input {}", a_allow ? "on (a text field is active)" : "off");
        }
    }

    void SceneHUD::ResetForLoad()
    {
        const auto uiLock = LockUI();
        Destroy();
        _pult.Reset();
        _pultThread = nullptr;
        _pultScript = nullptr;
        _pultEnabled = false;
        _pultMenuOpen = false;
        _menuGaveFocus = false;
    }

    void SceneHUD::Render()
    {
        // Dwemer: pult - SKSE Menu Framework freezes time while a window captures input; the scene must go on
        // (as the Chains of Dominion panel does: lifted from our own draw call, after SMF set it)
        if (_focused && _pultEnabled && _pultThread && _pultThread == _linkedThread) {
            if (auto* main = RE::Main::GetSingleton(); main && main->GetRuntimeData().freezeTime)
                main->GetRuntimeData().freezeTime = false;
        }
        // A text field (scene search, notes) was active in the last frame: let the game produce characters
        {
            const auto* io = ImGuiMCP::GetIO();
            SetTextInput(_elements && _focused && io && io->WantTextInput && ShouldRender());
        }
        // The hide key switches Skyrim's menus off (console "tm"), which would also hide the pause menu, the console
        // and message boxes, and the key is ignored while the game is paused: give the menus back as soon as one opens
        if (_menusHiddenByUs) {
            if (auto* ui = RE::UI::GetSingleton(); ui && ui->GameIsPaused())
                SetPultHidden(false);
        }
        if (!_elements || !ShouldRender())
            return;
        auto* instance = GetThreadInstance();
        if (!instance)
            return;

        // Dwemer: pult - the pult replaces the speed overlay
        Pult::Style::CaptureTheme();  // before any push: pushes overwrite the theme's colours
        const bool pultMode = IsPultMode();
        if (pultMode && _pultHidden) {
            Pult::ScenePult::RenderHiddenBadge(*this);
            return;
        }
        if (pultMode)
            _pult.Render(*this);
        else if (instance->GetThreadProperty<bool>("ElementUI_AnimSpeed"))
            _elements->animSpeedOverlay.Render(*this);

        // Dwemer: pult - vials replace the stock bars for every actor (owner 02.12: the bars must go)
        const bool enjBarsOn = instance->GetThreadProperty<bool>("ElementUI_EnjBars");
        if (pultMode) {
            if (enjBarsOn)
                _elements->vialsOverlay.Render(*this);
        } else if (enjBarsOn &&
                   instance->GetThreadProperty<bool>("VarUI_SeparateOrgasm") &&
                   instance->GetThreadProperty<bool>("VarUI_HasPlayer")) {
            _elements->enjoymentBarsOverlay.Render(*this);
        }

        if (instance->GetThreadProperty<bool>("ElementUI_DebugNodeDraw"))
            _elements->debugNodeDraw.Render(*this);

        Registry::LegDebug::Render();

        // Dwemer: pult - in pult mode open panels stay drawn in camera mode too
        if (!_focused && !(pultMode && _activePanel != PanelId::kNone))
            return;

        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_WindowRounding, _scale.Px(UI::Theme::Geometry.roundingPanel));
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_FrameRounding, _scale.Px(UI::Theme::Geometry.roundingSmall));
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_WindowBg, UI::Theme::Color.panelBackground);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Border, UI::Theme::Color.panelBorder);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Button, UI::Theme::Color.buttonIdle);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_ButtonHovered, UI::Theme::Color.buttonHovered);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_ButtonActive, UI::Theme::Color.buttonPressed);
        if (pultMode)  // Dwemer: pult - panels in the pult's colours
            Pult::Style::Push(_scale.Px(Pult::Style::roundingPx), _scale.Px(Pult::Style::plateRoundingPx));
        if (!pultMode || (_focused && _pultMenuOpen))  // Dwemer: pult - F4 gives the mouse, not the menu
            _elements->pseudoPanelStack.Render(*this);
        switch (_activePanel) {
        case PanelId::kThreadConfig:
            _elements->threadConfigPanel.Render(*this);
            break;
        case PanelId::kSceneSelect:
            _elements->sceneSelectPanel.Render(*this);
            break;
        case PanelId::kOffsetAdjust:
            _elements->offsetAdjustPanel.Render(*this);
            break;
        case PanelId::kClothing:
            _elements->clothingPanel.Render(*this);
            break;
        case PanelId::kElementControl:
            _elements->elementCtrlPanel.Render(*this);
            break;
        default:
            break;
        }
        _elements->elementCtrlPanel.RenderThemeEditor(*this);
        if (pultMode)
            Pult::Style::Pop();
        ImGuiMCP::PopStyleColor(5);
        ImGuiMCP::PopStyleVar(2);
    }

    void SceneHUD::SetFocus(bool a_focused)
    {
        const auto uiLock = LockUI();
        if (a_focused && (!_elements || !IsActive()))
            return;
        if (_focused == a_focused)
            return;

        _focused = a_focused;
        _window.SetBlocksInput(a_focused);
        if (!a_focused) {  // Dwemer: pult - the menu goes with the mouse; the next F4 brings the mouse only
            _pultMenuOpen = false;
            _menuGaveFocus = false;
        }
        if (!a_focused && !IsPultMode())  // Dwemer: pult - panels survive the switch to camera mode
            CloseAllPanels();
    }

    // Dwemer: pult
    void SceneHUD::TogglePultMenu()
    {
        const auto uiLock = LockUI();
        if (!IsPultMode() || _pultHidden || !_pultScript)
            return;
        if (_pultMenuOpen) {
            _pultMenuOpen = false;
            if (_menuGaveFocus && _focused)
                Script::DispatchMethodCall(_pultScript, "ToggleFocusSceneHUD", _callback, -1);
            _menuGaveFocus = false;
            return;
        }
        _pultMenuOpen = true;
        if (!_focused) {  // the menu needs the mouse; the controller switches it on (and keeps its state in step)
            Script::DispatchMethodCall(_pultScript, "ToggleFocusSceneHUD", _callback, 1);
            _menuGaveFocus = true;
        }
    }

    // Dwemer: pult
    void SceneHUD::OnThreadEnded(RE::TESQuest* a_quest)
    {
        const auto uiLock = LockUI();
        if (a_quest && a_quest == _pultThread) {
            _pult.Reset();
            _pultThread = nullptr;
            _pultScript = nullptr;
        }
    }

    void SceneHUD::SetPultHidden(bool a_hidden)
    {
        auto* ui = RE::UI::GetSingleton();
        if (a_hidden) {
            if (_focused && _pultScript)  // leave mouse mode first, the controller keeps its state in step
                Script::DispatchMethodCall(_pultScript, "ToggleFocusSceneHUD", _callback, -1);
            if (ui && ui->IsShowingMenus()) {
                ui->ShowMenus(false);
                _menusHiddenByUs = true;
            }
        } else if (_menusHiddenByUs) {
            if (ui)
                ui->ShowMenus(true);
            _menusHiddenByUs = false;
        }
        _pultHidden = a_hidden;
    }

    bool __stdcall SceneHUD::InputCallback(RE::InputEvent* a_event)
    {
        for (auto* event = a_event; event; event = event->next) {
            const auto* button = event->AsButtonEvent();
            if (!button || !button->IsDown())
                continue;
            // a key typed into a text field (scene search, notes) is text, not a hotkey; Right Alt is AltGr on
            // many layouts (Russian, German) and is only ever pressed together with a character
            if (const auto* io = ImGuiMCP::GetIO(); io && io->WantTextInput)
                continue;
            std::uint32_t code = button->GetIDCode();
            if (button->GetDevice() == RE::INPUT_DEVICE::kMouse)
                code += 256;
            else if (button->GetDevice() != RE::INPUT_DEVICE::kKeyboard)
                continue;
            auto& self = GetSingleton();
            const auto uiLock = self.LockUI();
            self.OnPultKey(code);
        }
        return false;  // never swallow the key
    }

    void SceneHUD::OnPultKey(std::uint32_t a_code)
    {
        // Papyrus leaves these two keys to us in a pult scene (sslThreadController.OnKeyDown, _bPultScene)
        if (!_pultEnabled || !_pultThread || !_pultScript || RE::UI::GetSingleton()->GameIsPaused())
            return;
        // Papyrus hands these keys over only in a player scene (_bPultScene = setting && HasPlayer); in an NPC scene
        // under thread control the stock keys stay with Papyrus, or each press would toggle twice
        if (_pultThread != _linkedThread || !IsPultMode())
            return;
        if (Settings::iPultMenu > 0 && a_code == static_cast<std::uint32_t>(Settings::iPultMenu)) {
            TogglePultMenu();
        } else if (a_code == static_cast<std::uint32_t>(Settings::iFocusSceneHUD)) {
            Script::DispatchMethodCall(_pultScript, "ToggleFocusSceneHUD", _callback, 0);
        } else if (a_code == static_cast<std::uint32_t>(Settings::iToggleSceneHUD)) {
            SetPultHidden(!_pultHidden);
        } else if (_focused && a_code == static_cast<std::uint32_t>(Settings::iToggleFreeCamera)) {
            // in camera mode the stock global hotkey does this; in mouse mode Papyrus never sees the key
            Script::DispatchStaticCall("SexLabUtil", "ToggleFreeCamera", _callback, -1);
        }
    }

    bool SceneHUD::IsPultMode() const
    {
        if (!_pultEnabled || _pultThread != _linkedThread || !_elements)
            return false;
        auto* instance = GetThreadInstance();
        return instance && instance->GetThreadProperty<bool>("VarUI_HasPlayer");
    }

    const Pult::SceneHistory* SceneHUD::GetPultHistory() const
    {
        return &_pult.History();
    }

    void SceneHUD::OnPultHotkey(int a_action)
    {
        const auto uiLock = LockUI();
        if (!IsPultMode() || a_action < 0 || a_action > static_cast<int>(Pult::PultAction::Climax))
            return;
        _pult.QueueHotkey(static_cast<Pult::PultAction>(a_action));  // Papyrus thread: run on the next frame
    }

    void SceneHUD::CloseAllPanels()
    {
        const auto uiLock = LockUI();
        if (_elements) {
            switch (_activePanel) {
            case PanelId::kThreadConfig:
                _elements->threadConfigPanel.Close();
                break;
            case PanelId::kSceneSelect:
                _elements->sceneSelectPanel.Close();
                break;
            case PanelId::kOffsetAdjust:
                _elements->offsetAdjustPanel.Close();
                break;
            case PanelId::kClothing:
                _elements->clothingPanel.Close();
                break;
            case PanelId::kElementControl:
                _elements->elementCtrlPanel.Close();
                break;
            default:
                break;
            }
        }
        _activePanel = PanelId::kNone;
    }

    void SceneHUD::OpenPanel(PanelId a_panel)
    {
        const auto uiLock = LockUI();
        if (!_elements || (!_focused && !IsPultMode()))  // Dwemer: pult - hotkeys open panels in camera mode
            return;
        if (_activePanel == a_panel) {
            CloseAllPanels();
            return;
        }

        CloseAllPanels();
        switch (a_panel) {
        case PanelId::kThreadConfig:
            _elements->threadConfigPanel.Open(*this);
            break;
        case PanelId::kSceneSelect:
            _elements->sceneSelectPanel.Open(*this);
            break;
        case PanelId::kOffsetAdjust:
            _elements->offsetAdjustPanel.Open(*this);
            break;
        case PanelId::kClothing:
            _elements->clothingPanel.Open(*this);
            break;
        case PanelId::kElementControl:
            _elements->elementCtrlPanel.Open(*this);
            break;
        default:
            return;
        }
        _activePanel = a_panel;
    }

    void SceneHUD::UpdateStageTimer(float a_duration, float a_timer)
    {
        const auto uiLock = LockUI();
        if (_elements)
            _elements->animSpeedOverlay.UpdateStageTimer(a_duration, a_timer);
    }

    void SceneHUD::UpdateHighlightedPartner(RE::Actor* a_partner)
    {
        const auto uiLock = LockUI();
        if (_elements) {
            _elements->enjoymentBarsOverlay.UpdateHighlightedPartner(a_partner);
            _pult.SetTarget(a_partner);  // Dwemer: pult - Climax goes to the selected partner
            _elements->vialsOverlay.UpdateHighlightedPartner(a_partner);
        }
    }

    void SceneHUD::UpdateEnjoyment(RE::Actor* a_actor, float a_enjoyment, RE::BSFixedString a_interactions)
    {
        const auto uiLock = LockUI();
        if (_elements) {
            _elements->enjoymentBarsOverlay.UpdateSlider(a_actor, a_enjoyment, a_interactions);
            _elements->vialsOverlay.UpdateEnjoyment(a_actor, a_enjoyment);  // Dwemer: pult
        }
    }

    void SceneHUD::RegisterRaiseEnjoymentAttempt(RE::Actor* a_actor, float a_nextTimeCycle)
    {
        const auto uiLock = LockUI();
        if (!_elements || IsPultMode())  // the pult draws vials, not the bars that carry the minigame's needle
            return;
        auto* instance = GetThreadInstance();
        if (instance && instance->GetThreadProperty<bool>("ElementUI_EnjBars") &&
            instance->GetThreadProperty<bool>("VarUI_SeparateOrgasm")) {
            _elements->enjoymentBarsOverlay.RegisterRaiseEnjAttempt(*this, a_actor, a_nextTimeCycle);
        }
    }

    void SceneHUD::RefreshStageOffsets()
    {
        const auto uiLock = LockUI();
        if (_elements && _activePanel == PanelId::kOffsetAdjust)
            _elements->offsetAdjustPanel.RefreshStageOffsets(*this);
    }

    void SceneHUD::RebuildSceneList()
    {
        const auto uiLock = LockUI();
        if (!_elements)
            return;
        _elements->sceneSelectPanel.RebuildEntries(*this);
        _elements->sceneSelectPanel.RebuildFilter();
    }

    bool SceneHUD::IsDebugNodeDrawEnabled() const
    {
        if (!_elements)
            return false;
        auto* instance = GetThreadInstance();
        return instance && instance->GetThreadProperty<bool>("ElementUI_DebugNodeDraw");
    }

    void SceneHUD::DebugNodeDrawBeginFrame()
    {
        if (_elements)
            _elements->debugNodeDraw.BeginFrame();
    }

    void SceneHUD::DebugNodeDrawPublish()
    {
        if (_elements)
            _elements->debugNodeDraw.Publish();
    }

    void SceneHUD::DebugNodeDrawAddRing(const RE::NiPoint3& a_center, const RE::NiPoint3& a_right, const RE::NiPoint3& a_up, float a_radius)
    {
        if (_elements)
            _elements->debugNodeDraw.AddRing(a_center, a_right, a_up, a_radius);
    }

    void SceneHUD::DebugNodeDrawAddTaperedCapsule(const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, float a_startRadius, float a_endRadius)
    {
        if (_elements)
            _elements->debugNodeDraw.AddTaperedCapsule(a_start, a_end, a_startRadius, a_endRadius);
    }
}
