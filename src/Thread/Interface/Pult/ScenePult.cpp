#include "ScenePult.h"

#include "Menu/Actions.h"
#include "Menu/KeyNames.h"  // Dwemer: menu
#include "Menu/PultSwitch.h"  // Dwemer: menu
#include "Registry/Library.h"
#include "Thread/Interface/Pult/PultLayout.h"
#include "Thread/Interface/Pult/PultWidgets.h"
#include "Thread/Interface/SceneHUD.h"

#include <functional>

namespace Thread::Interface::Pult
{
    namespace
    {
        // One cell of a pult row: its smallest width, whether it takes a share of the spare width, and how it draws
        // itself at a position and width (rows are laid out by FlexWidths).
        struct Cell
        {
            float min;
            bool flex;
            std::function<void(ImGuiMCP::ImVec2, float, float)> draw;
        };
        using Row = std::vector<Cell>;

        float RowMinWidth(const Row& a_row, float a_gap)
        {
            std::vector<float> mins;
            for (const auto& cell : a_row)
                mins.push_back(cell.min);
            return RowWidth(mins, a_gap);
        }

        // Draws a row from a_at filling a_width.
        void DrawRow(const Row& a_row, ImGuiMCP::ImVec2 a_at, float a_width, float a_height, float a_gap)
        {
            std::vector<float> mins;
            std::vector<bool> flex;
            for (const auto& cell : a_row) {
                mins.push_back(cell.min);
                flex.push_back(cell.flex);
            }
            const auto widths = FlexWidths(mins, flex, a_width, a_gap);
            float x = a_at.x;
            for (size_t i = 0; i < a_row.size(); i++) {
                a_row[i].draw({ x, a_at.y }, widths[i], a_height);
                x += widths[i] + a_gap;
            }
        }

        // Text clipped to its cell, vertically centred.
        void DrawText(ImGuiMCP::ImDrawList* a_dl, ImGuiMCP::ImVec2 a_at, float a_w, float a_h, ImGuiMCP::ImU32 a_col, const char* a_text)
        {
            const float th = ImGuiMCP::CalcTextSize(a_text).y;
            ImGuiMCP::ImDrawListManager::PushClipRect(a_dl, a_at, { a_at.x + a_w, a_at.y + a_h }, true);
            ImGuiMCP::ImDrawListManager::AddText(a_dl, { a_at.x, a_at.y + (a_h - th) * 0.5f }, a_col, a_text, nullptr);
            ImGuiMCP::ImDrawListManager::PopClipRect(a_dl);
        }

        // Our logo (dwemermods.com), shipped as Interface/SexLab/Pult/logo.png; null when the file is missing.
        ImGuiMCP::ImTextureID Logo()
        {
            static bool loaded = false;
            static ImGuiMCP::ImTextureID texture = nullptr;
            if (!loaded) {
                loaded = true;
                const std::string path = "Data/Interface/SexLab/Pult/logo.png";
                if (std::filesystem::exists(std::filesystem::current_path() / path))
                    texture = SKSEMenuFramework::LoadTexture(path);
            }
            return texture;
        }

        constexpr const char* kClassicTip = "Switch to the classic SexLab P+ interface";  // Dwemer: menu

        constexpr auto kWindowFlags = ImGuiMCP::ImGuiWindowFlags_NoTitleBar | ImGuiMCP::ImGuiWindowFlags_NoResize |
                                      ImGuiMCP::ImGuiWindowFlags_NoScrollbar | ImGuiMCP::ImGuiWindowFlags_NoScrollWithMouse |
                                      ImGuiMCP::ImGuiWindowFlags_NoCollapse | ImGuiMCP::ImGuiWindowFlags_NoFocusOnAppearing |
                                      ImGuiMCP::ImGuiWindowFlags_NoNav | ImGuiMCP::ImGuiWindowFlags_NoSavedSettings;

        // Dwemer: menu — shared key table (src/Menu/KeyNames.h); "the key" is the pult's wording for an unbound/unknown code
        const char* KeyNameOf(std::uint32_t a_code)
        {
            const char* name = Menu::KeyName(static_cast<std::int32_t>(a_code));
            return name ? name : "the key";
        }

        const char* SceneName(Instance* a_inst)
        {
            const auto* scene = a_inst ? a_inst->GetActiveScene() : nullptr;
            return scene ? scene->name.c_str() : "";
        }

        // Stage n of m of the active scene (n 0 when the stage is not found).
        std::pair<int, int> StageOf(Instance* a_inst, std::vector<const Registry::Stage*>* a_stages = nullptr)
        {
            const auto* scene = a_inst->GetActiveScene();
            std::vector<const Registry::Stage*> stages;
            if (scene)
                stages = scene->GetAllStages();
            const auto it = std::ranges::find(stages, a_inst->GetActiveStage());
            const int idx = it == stages.end() ? 0 : static_cast<int>(it - stages.begin()) + 1;
            const int count = static_cast<int>(stages.size());
            if (a_stages)
                *a_stages = std::move(stages);
            return { idx, count };
        }
    }

    // The scene UI is hidden with the hide key: only this small plate stays, bottom left.
    void ScenePult::RenderHiddenBadge(SceneHUD& a_hud)
    {
        auto& scale = a_hud.GetScale();
        const float size = Style::Size();
        auto* io = ImGuiMCP::GetIO();
        char text[64];
        std::snprintf(text, sizeof(text), "%s: show scene UI", KeyNameOf(static_cast<std::uint32_t>(Settings::iToggleSceneHUD)));

        constexpr auto kFlags = ImGuiMCP::ImGuiWindowFlags_NoTitleBar | ImGuiMCP::ImGuiWindowFlags_NoResize |
                                ImGuiMCP::ImGuiWindowFlags_NoMove | ImGuiMCP::ImGuiWindowFlags_NoScrollbar |
                                ImGuiMCP::ImGuiWindowFlags_NoCollapse | ImGuiMCP::ImGuiWindowFlags_NoFocusOnAppearing |
                                ImGuiMCP::ImGuiWindowFlags_NoNav | ImGuiMCP::ImGuiWindowFlags_NoSavedSettings |
                                ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize | ImGuiMCP::ImGuiWindowFlags_NoInputs;
        Style::Push(scale.Px(Style::roundingPx) * size, scale.Px(Style::plateRoundingPx) * size, true);
        ImGuiMCP::SetNextWindowPos({ scale.Px(16.0f) * size, io->DisplaySize.y - scale.Px(16.0f) * size }, ImGuiMCP::ImGuiCond_Always, { 0.0f, 1.0f });
        if (ImGuiMCP::Begin("##slpp_PultHidden", nullptr, kFlags)) {
            UI::SetWindowFontSize(scale.TextPx(UI::Theme::FontSize.caption) * size);
            ImGuiMCP::TextColored(UI::Theme::ToVec4(Style::Theme().muted), "%s", text);
        }
        ImGuiMCP::End();
        Style::Pop();
    }

    void ScenePult::Reset()
    {
        CancelClassicAsk();  // Dwemer: menu - a new thread or a load never inherits the question
        _freeze.Reset();
        _history.Reset();
        _clothing.Reset();
        _mute = false;
        _target = {};
        _lastSceneId.clear();
        _spot.Reset();
        std::scoped_lock lock{ _queueLock };
        _queue.clear();
    }

    void ScenePult::ApplySpeed(SceneHUD& a_hud, const FreezeState::Apply& a_apply)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        ApplySpeed(*inst, a_hud.GetLinkedThread(), a_hud.GetCallback(), a_apply);
    }

    void ScenePult::ApplySpeed(Instance& a_inst, RE::TESQuest* a_thread, const Script::CallbackPtr& a_callback,
        const FreezeState::Apply& a_apply)
    {
        a_inst.SetAnimationPlaybackSpeed(a_apply.speed);
        Script::DispatchMethodCall(Script::GetScriptObject(a_thread, "sslThreadModel"),
            "UpdateBaseSpeed", a_callback, static_cast<float>(a_apply.speed));
        if (a_apply.autoAdvance.has_value())
            a_inst.SetThreadProperty<bool>("AutoAdvance", *a_apply.autoAdvance);
    }

    void ScenePult::StepSpeed(SceneHUD& a_hud, int a_direction)
    {
        const auto it = std::ranges::find_if(kSpeedPresets, [&](float s) { return std::fabs(s - _freeze.speed) < 0.01f; });
        int idx = it == kSpeedPresets.end() ? 2 : static_cast<int>(it - kSpeedPresets.begin());
        idx = std::clamp(idx + a_direction, 0, static_cast<int>(kSpeedPresets.size()) - 1);
        ApplySpeed(a_hud, _freeze.SetSpeed(kSpeedPresets[idx]));
    }

    void ScenePult::ToggleFreeze(SceneHUD& a_hud)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        ApplySpeed(a_hud, _freeze.frozen ? _freeze.Resume() : _freeze.Freeze(inst->GetThreadProperty<bool>("AutoAdvance")));
    }

    void ScenePult::Climax(SceneHUD& a_hud)
    {
        const auto target = _target.get();
        RE::Actor* actor = target ? target.get() : RE::PlayerCharacter::GetSingleton();
        Script::DispatchMethodCall(a_hud.GetThreadScript(), "ForceOrgasm", a_hud.GetCallback(), std::move(actor));
    }

    void ScenePult::GoToScene(SceneHUD& a_hud, const std::string& a_id)
    {
        Script::DispatchMethodCall(a_hud.GetThreadScript(), "ResetScene", a_hud.GetCallback(), RE::BSFixedString{ a_id.c_str() });
    }

    void ScenePult::SceneBack(SceneHUD& a_hud)
    {
        if (const auto prev = _history.Previous()) {
            _lastSceneId = *prev;  // do not record the jump back as a new scene
            GoToScene(a_hud, *prev);
        }
    }

    void ScenePult::SceneForward(SceneHUD& a_hud)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        std::vector<std::string> order;
        for (const auto* sc : inst->GetThreadScenes())
            order.emplace_back(sc->id);
        if (const auto next = _history.Next(order, _lastSceneId))
            GoToScene(a_hud, *next);
    }

    void ScenePult::OnHotkey(SceneHUD& a_hud, PultAction a_action)
    {
        switch (a_action) {
        case PultAction::Browse:
            a_hud.OpenPanel(PanelId::kSceneSelect);
            break;
        case PultAction::Freeze:
            ToggleFreeze(a_hud);
            break;
        case PultAction::SpeedUp:
            StepSpeed(a_hud, +1);
            break;
        case PultAction::SpeedDown:
            StepSpeed(a_hud, -1);
            break;
        case PultAction::Climax:
            Climax(a_hud);
            break;
        }
    }

    void ScenePult::PlaceWindow(float a_width, float a_height)
    {
        auto* io = ImGuiMCP::GetIO();
        const float dw = io->DisplaySize.x;
        const float dh = io->DisplaySize.y;
        const ImGuiMCP::ImVec2 pos = ImGuiMCP::GetWindowPos();
        // the bottom edge the user left it at (dragging moves the whole window, so last frame's height tells it)
        float left = pos.x;
        float bottom = pos.y + (_lastHeight > 0.0f ? _lastHeight : a_height);
        const bool restore = _spot.TakeRestore() && WindowSpot::IsSaved(Settings::fPultPosX, Settings::fPultPosY);
        if (restore) {
            left = Settings::fPultPosX * dw;
            bottom = Settings::fPultPosY * dh;
        }
        const auto event = restore ? WindowSpot::Event::None : _spot.Observe(pos.x, pos.y, ImGuiMCP::IsMouseDown(0));
        const float x = std::clamp(left, 0.0f, std::max(0.0f, dw - a_width));
        const float y = std::clamp(bottom - a_height, 0.0f, std::max(0.0f, dh - a_height));
        if (x != pos.x || y != pos.y)
            ImGuiMCP::SetWindowPos({ x, y }, ImGuiMCP::ImGuiCond_Always);
        const ImGuiMCP::ImVec2 placed = ImGuiMCP::GetWindowPos();  // ImGui rounds to whole pixels
        _spot.Settle(placed.x, placed.y);
        _lastHeight = a_height;
        if (event != WindowSpot::Event::None) {
            Settings::fPultPosX = WindowSpot::ToShare(placed.x, dw);
            Settings::fPultPosY = WindowSpot::ToShare(placed.y + a_height, dh);
        }
        if (event == WindowSpot::Event::Dropped) {
            Menu::Actions::MarkDirty();
            Menu::Actions::FlushIfDirty();
        }
    }

    void ScenePult::Render(SceneHUD& a_hud)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;

        // scene history: record every scene this thread plays
        if (const auto* scene = inst->GetActiveScene(); scene && _lastSceneId != scene->id.c_str()) {
            _lastSceneId = scene->id.c_str();
            _history.OnSceneStarted(_lastSceneId);
        }
        std::vector<PultAction> queued;
        {
            std::scoped_lock lock{ _queueLock };
            queued.swap(_queue);
        }
        for (const auto action : queued)
            OnHotkey(a_hud, action);

        if (Settings::bPultCollapsed)
            RenderCollapsed(a_hud);
        else
            RenderFull(a_hud);
        RenderClassicAsk(a_hud);  // Dwemer: menu
    }

    // Dwemer: menu
    void ScenePult::OnSwitchedOff(Instance& a_inst, RE::TESQuest* a_thread, const Script::CallbackPtr& a_callback)
    {
        CancelClassicAsk();
        if (_freeze.frozen)
            ApplySpeed(a_inst, a_thread, a_callback, _freeze.Resume());
        if (_mute) {
            _mute = false;
            a_inst.SetThreadProperty<bool>("PultMuteSFX", false);
        }
        std::scoped_lock lock{ _queueLock };  // a pult hotkey queued in the last frame must not fire on a later switch-on
        _queue.clear();
    }

    // Dwemer: menu - spec 6a. A pult-style modal over the pult; it needs the mouse, so leaving mouse mode is a No.
    void ScenePult::RenderClassicAsk(SceneHUD& a_hud)
    {
        static constexpr const char* kId = "##slpp_PultClassicAsk";
        if (!a_hud.IsFocused())
            CancelClassicAsk();
        if (_askClassicOpen) {
            ImGuiMCP::OpenPopup(kId);
            _askClassicOpen = false;
        }
        auto& scale = a_hud.GetScale();
        const float size = Style::Size();
        auto px = [&](float a_units) { return scale.Px(a_units) * size; };
        const auto& pal = Style::Theme();
        const float rounding = px(Style::roundingPx);
        auto* io = ImGuiMCP::GetIO();

        Style::Push(rounding, px(Style::plateRoundingPx), true);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_PopupBg, pal.plate);  // a popup draws PopupBg, not WindowBg
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_PopupRounding, px(Style::plateRoundingPx));
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_PopupBorderSize, 1.0f);
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_WindowPadding, ImGuiMCP::ImVec2{ px(14.0f), px(12.0f) });
        ImGuiMCP::SetNextWindowPos({ io->DisplaySize.x * 0.5f, io->DisplaySize.y * 0.5f }, ImGuiMCP::ImGuiCond_Always, { 0.5f, 0.5f });
        constexpr auto kFlags = ImGuiMCP::ImGuiWindowFlags_NoTitleBar | ImGuiMCP::ImGuiWindowFlags_NoResize |
                                ImGuiMCP::ImGuiWindowFlags_NoMove | ImGuiMCP::ImGuiWindowFlags_NoSavedSettings |
                                ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize;
        if (ImGuiMCP::BeginPopupModal(kId, nullptr, kFlags)) {
            bool close = !_askClassic;  // dropped (mouse mode left, pult hidden or switched): close as No
            if (!close) {
                UI::SetWindowFontSize(scale.TextPx(UI::Theme::FontSize.body) * size);
                ImGuiMCP::PushTextWrapPos(ImGuiMCP::GetCursorPosX() + px(340.0f));
                ImGuiMCP::TextUnformatted(
                    "Turn off the scene pult and use the classic SexLab P+ scene interface? You can turn it back on "
                    "in SKSE Menu > SexLab P++ > Dwemer Patches.");
                ImGuiMCP::PopTextWrapPos();
                ImGuiMCP::Dummy({ 0.0f, px(6.0f) });
                const float btnH = ImGuiMCP::GetFontSize() + px(10.0f);
                const float btnW = px(110.0f);
                if (Button("##pult_classic_yes", { nullptr, nullptr, "Yes" }, btnW, btnH, pal.danger, px(4.0f), rounding)) {
                    close = true;
                    SKSE::GetTaskInterface()->AddTask([]() { Menu::PultSwitch::Apply(false); });
                }
                ImGuiMCP::SameLine();
                if (Button("##pult_classic_no", { nullptr, nullptr, "No" }, btnW, btnH, pal.primary, px(4.0f), rounding) ||
                    ImGuiMCP::IsKeyPressed(ImGuiMCP::ImGuiKey_Escape, false))
                    close = true;
            }
            if (close) {
                CancelClassicAsk();
                ImGuiMCP::CloseCurrentPopup();
            }
            ImGuiMCP::EndPopup();
        }
        ImGuiMCP::PopStyleVar(3);
        ImGuiMCP::PopStyleColor(1);
        Style::Pop();
    }

    void ScenePult::RenderFull(SceneHUD& a_hud)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;

        auto& scale = a_hud.GetScale();
        const float size = Style::Size();
        auto px = [&](float a_units) { return scale.Px(a_units) * size; };
        auto* io = ImGuiMCP::GetIO();
        const auto& pal = Style::Theme();
        auto& hud = a_hud;
        const bool viewOnly = a_hud.IsViewOnly();  // captive player: stage, camera and sound; no scene controls

        const float pad = px(11.0f);
        const float gap = px(5.0f);
        const float rowGap = px(6.0f);
        const float padX = px(8.0f);
        const float iconGap = px(4.0f);
        const float rounding = px(Style::roundingPx);
        const float margin = px(16.0f);

        Style::Push(rounding, px(Style::plateRoundingPx), true);
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_WindowPadding, ImGuiMCP::ImVec2{ 0.0f, 0.0f });
        ImGuiMCP::SetNextWindowPos({ margin, io->DisplaySize.y - margin }, ImGuiMCP::ImGuiCond_FirstUseEver, { 0.0f, 1.0f });
        if (!ImGuiMCP::Begin("##slpp_ScenePult", nullptr, kWindowFlags)) {
            ImGuiMCP::End();
            ImGuiMCP::PopStyleVar(1);
            Style::Pop();
            return;
        }
        UI::SetWindowFontSize(scale.TextPx(UI::Theme::FontSize.body) * size);
        const float btnH = ImGuiMCP::GetFontSize() + px(10.0f);
        auto* dl = ImGuiMCP::GetWindowDrawList();

        // ---- cells ----
        auto button = [&](const char* a_id, Face a_face, const Style::Role& a_role, const char* a_tip, std::function<void()> a_click,
                          bool a_flex = false) {
            const float minW = ButtonWidth(a_face, padX, iconGap, btnH);
            return Cell{ minW, a_flex, [=, &a_role](ImGuiMCP::ImVec2 a_at, float a_w, float a_h) {
                ImGuiMCP::SetCursorScreenPos(a_at);
                if (Button(a_id, a_face, a_w, a_h, a_role, iconGap, rounding, a_tip) && a_click)
                    a_click();
            } };
        };
        // row captions share one width (the widest)
        static constexpr const char* kCaptions[]{ "STAGE", "SCENE", "SPEED", "ACTION", "OUTFIT" };
        float captionW = 0.0f;
        for (const char* c : kCaptions)
            captionW = std::max(captionW, ImGuiMCP::CalcTextSize(c).x);
        captionW += px(4.0f);
        auto caption = [&](const char* a_text) {
            return Cell{ captionW, false, [=, &pal](ImGuiMCP::ImVec2 a_at, float a_w, float a_h) {
                DrawText(dl, a_at, a_w, a_h, pal.muted, a_text);
            } };
        };
        auto text = [&](std::string a_text, ImGuiMCP::ImU32 a_col, bool a_flex, float a_maxW = 0.0f) {
            float w = ImGuiMCP::CalcTextSize(a_text.c_str()).x;
            if (a_maxW > 0.0f)
                w = std::min(w, a_maxW);
            return Cell{ w, a_flex, [=](ImGuiMCP::ImVec2 a_at, float a_w, float a_h) {
                DrawText(dl, a_at, a_w, a_h, a_col, a_text.c_str());
            } };
        };

        // ---- header: scene name, key hints, collapse ----
        char hint[96];
        {
            const auto focusKey = KeyNameOf(static_cast<std::uint32_t>(Settings::iFocusSceneHUD));
            const char* mouse = a_hud.IsFocused() ? "camera" : "mouse";
            if (Settings::iPultMenu > 0 && !viewOnly)
                std::snprintf(hint, sizeof(hint), "%s %s \xC2\xB7 %s menu", focusKey, mouse, KeyNameOf(static_cast<std::uint32_t>(Settings::iPultMenu)));
            else
                std::snprintf(hint, sizeof(hint), "%s %s", focusKey, mouse);
        }
        Row header;
        header.push_back(text(SceneName(inst), pal.gold, true, px(150.0f)));
        header.push_back(text(hint, pal.muted, false));
        header.push_back(button("##pult_classic", { Glyph::windowRestore }, pal.normal, kClassicTip, [this] { AskClassic(); }));  // Dwemer: menu
        header.push_back(button("##pult_collapse", { Glyph::chevronDown }, pal.normal, "Collapse the pult", [] { Settings::bPultCollapsed = true; }));

        // ---- stage ----
        std::vector<const Registry::Stage*> stages;
        const auto stageInfo = StageOf(inst, &stages);
        const int stageIdx = stageInfo.first;
        const int stageCount = stageInfo.second;
        Row stageRow;
        stageRow.push_back(caption("STAGE"));
        if (!viewOnly)
            stageRow.push_back(button("##pult_stage_prev", { Glyph::chevronLeft }, pal.normal, "Previous stage", [&] {
                Script::DispatchMethodCall(hud.GetThreadScript(), "AdvanceStage", hud.GetCallback(), true); }));
        stageRow.push_back(Cell{ px(10.0f) * std::max(1, stageCount), true, [&, stageIdx, stageCount, viewOnly](ImGuiMCP::ImVec2 a_at, float a_w, float a_h) {
            if (stageCount <= 0)
                return;
            const float segGap = px(3.0f);
            const float segW = (a_w - segGap * (stageCount - 1)) / static_cast<float>(stageCount);
            const float segH = px(5.0f);
            for (int s = 0; s < stageCount; s++) {
                const ImGuiMCP::ImVec2 cell{ a_at.x + s * (segW + segGap), a_at.y };
                ImGuiMCP::SetCursorScreenPos(cell);
                char id[24];
                std::snprintf(id, sizeof(id), "##pult_seg%d", s);
                const bool clicked = ImGuiMCP::InvisibleButton(id, { segW, a_h });
                const bool hovered = ImGuiMCP::IsItemHovered();
                const int n = s + 1;
                ImGuiMCP::ImU32 col = n < stageIdx ? pal.gold : (n == stageIdx ? pal.goldLight : pal.segment);
                if (hovered && n > stageIdx && !viewOnly)
                    col = pal.muted;
                const float y = cell.y + (a_h - segH) * 0.5f;
                ImGuiMCP::ImDrawListManager::AddRectFilled(dl, { cell.x, y }, { cell.x + segW, y + segH }, col, segH * 0.5f, 0);
                if (hovered)
                    ImGuiMCP::SetTooltip("Stage %d of %d", n, stageCount);
                if (clicked && !viewOnly) {
                    if (n < stageIdx)
                        Script::DispatchMethodCall(hud.GetThreadScript(), "GoToStage", hud.GetCallback(), static_cast<int32_t>(n));
                    else if (n > stageIdx)
                        Script::DispatchMethodCall(hud.GetThreadScript(), "AdvanceStage", hud.GetCallback(), false);
                }
            }
        } });
        if (!viewOnly)
            stageRow.push_back(button("##pult_stage_next", { Glyph::chevronRight }, pal.normal, "Next stage", [&] {
                Script::DispatchMethodCall(hud.GetThreadScript(), "AdvanceStage", hud.GetCallback(), false); }));
        {
            char count[16];
            std::snprintf(count, sizeof(count), "%d/%d", stageIdx, stageCount);
            stageRow.push_back(text(count, pal.muted, false));
        }

        // ---- scene ----
        Row sceneRow;
        sceneRow.push_back(caption("SCENE"));
        sceneRow.push_back(button("##pult_scene_prev", { Glyph::stepBack }, pal.normal, "Previous scene", [&] { SceneBack(hud); }));
        sceneRow.push_back(button("##pult_browse", { Glyph::search, nullptr, "Browse scenes" },
            hud.IsPanelOpen(PanelId::kSceneSelect) ? pal.on : pal.primary, nullptr, [&] { hud.OpenPanel(PanelId::kSceneSelect); }, true));
        sceneRow.push_back(button("##pult_scene_next", { Glyph::stepForward }, pal.normal, "Next scene", [&] { SceneForward(hud); }));

        // ---- speed: joined presets, the selected one drawn last so its gold frame is whole ----
        Row speedRow;
        speedRow.push_back(caption("SPEED"));
        {
            static constexpr const char* kLabels[]{ "0.5", "0.75", "1x", "1.25", "1.5" };
            static constexpr const char* kIds[]{ "##pult_s0", "##pult_s1", "##pult_s2", "##pult_s3", "##pult_s4" };
            std::vector<float> mins;
            for (const char* l : kLabels)
                mins.push_back(ButtonWidth({ nullptr, nullptr, l }, px(5.0f), iconGap, 0.0f));
            const float groupMin = RowWidth(mins, -1.0f);
            speedRow.push_back(Cell{ groupMin, true, [&, mins](ImGuiMCP::ImVec2 a_at, float a_w, float a_h) {
                const std::vector<bool> flex(mins.size(), true);
                const auto widths = FlexWidths(mins, flex, a_w, -1.0f);
                int selected = -1;
                for (size_t i = 0; i < kSpeedPresets.size(); i++) {
                    if (!_freeze.frozen && std::fabs(_freeze.speed - kSpeedPresets[i]) < 0.01f)
                        selected = static_cast<int>(i);
                }
                auto draw = [&](size_t i) {
                    float x = a_at.x;
                    for (size_t k = 0; k < i; k++)
                        x += widths[k] - 1.0f;
                    const int corners = i == 0 ? ImGuiMCP::ImDrawFlags_RoundCornersLeft :
                                        i + 1 == widths.size() ? ImGuiMCP::ImDrawFlags_RoundCornersRight :
                                                                 ImGuiMCP::ImDrawFlags_RoundCornersNone;
                    ImGuiMCP::SetCursorScreenPos({ x, a_at.y });
                    const auto& role = static_cast<int>(i) == selected ? pal.on : pal.normal;
                    if (Button(kIds[i], { nullptr, nullptr, kLabels[i] }, widths[i], a_h, role, iconGap, rounding, nullptr, corners))
                        ApplySpeed(hud, _freeze.SetSpeed(kSpeedPresets[i]));
                };
                for (size_t i = 0; i < widths.size(); i++) {
                    if (static_cast<int>(i) != selected)
                        draw(i);
                }
                if (selected >= 0)
                    draw(static_cast<size_t>(selected));
            } });
        }
        speedRow.push_back(button("##pult_freeze", { _freeze.frozen ? Glyph::play : Glyph::pause }, _freeze.frozen ? pal.on : pal.normal,
            _freeze.frozen ? "Resume the scene" : "Freeze the scene", [&] { ToggleFreeze(hud); }));

        // ---- actions ----
        const bool freeCam = [] {
            const auto* camera = RE::PlayerCamera::GetSingleton();
            return camera && camera->IsInFreeCameraMode();
        }();
        Row actionRow;
        actionRow.push_back(caption("ACTION"));
        actionRow.push_back(button("##pult_mute", { Glyph::mute }, _mute ? pal.on : pal.normal, _mute ? "Sound effects muted" : "Mute sound effects", [&] {
            _mute = !_mute;
            hud.GetThreadInstance()->SetThreadProperty<bool>("PultMuteSFX", _mute); }, true));
        if (!viewOnly) {
            actionRow.push_back(button("##pult_climax", { Glyph::bolt }, pal.normal, "Climax (selected partner)", [&] { Climax(hud); }, true));
            actionRow.push_back(button("##pult_align", { Glyph::move }, hud.IsPanelOpen(PanelId::kOffsetAdjust) ? pal.on : pal.normal, "Alignment", [&] {
                hud.OpenPanel(PanelId::kOffsetAdjust); }, true));
            actionRow.push_back(button("##pult_swap", { Glyph::swap }, pal.normal, "Swap roles", [&] {
                Script::DispatchMethodCall(hud.GetThreadScript(), "ChangePositions", hud.GetCallback(), false); }, true));
        }
        actionRow.push_back(button("##pult_camera", { Glyph::video, nullptr, "Free cam" }, freeCam ? pal.on : pal.normal,
            freeCam ? "Back to the fixed camera" : "Free camera", [&] {
                Script::DispatchStaticCall("SexLabUtil", "ToggleFreeCamera", hud.GetCallback(), -1); }));
        if (!viewOnly)
            actionRow.push_back(button("##pult_end", { Glyph::power, nullptr, "End" }, pal.danger, "End the scene", [&] {
                Script::DispatchMethodCall(hud.GetThreadScript(), "EndAnimation", hud.GetCallback(), false); }));

        // ---- outfit ----
        Row outfitRow;
        if (Settings::bPatchClothing && !viewOnly) {
            outfitRow.push_back(caption("OUTFIT"));
            outfitRow.push_back(button("##pult_undress_m", { Glyph::mars, Glyph::arrowDown }, pal.male, "Undress him", [&] { _clothing.Undress(hud, true); }, true));
            outfitRow.push_back(button("##pult_dress_m", { Glyph::mars, Glyph::arrowUp }, pal.male, "Dress him", [&] { _clothing.Dress(hud, true); }, true));
            outfitRow.push_back(button("##pult_undress_f", { Glyph::venus, Glyph::arrowDown }, pal.female, "Undress her", [&] { _clothing.Undress(hud, false); }, true));
            outfitRow.push_back(button("##pult_dress_f", { Glyph::venus, Glyph::arrowUp }, pal.female, "Dress her", [&] { _clothing.Dress(hud, false); }, true));
            const bool keep = _clothing.KeepHeels();
            outfitRow.push_back(button("##pult_heels", { keep ? Glyph::lock : Glyph::unlock, nullptr, "Heels" }, keep ? pal.on : pal.normal,
                keep ? "Heels stay on when undressing" : "Heels come off with the rest", [&] { _clothing.ToggleKeepHeels(hud); }));
            outfitRow.push_back(button("##pult_clothing", { Glyph::shirt }, hud.IsPanelOpen(PanelId::kClothing) ? pal.on : pal.normal, "Clothing panel", [&] {
                hud.OpenPanel(PanelId::kClothing); }));
        }

        // ---- footer: logo, name, size, stock menu ----
        Row footer;
        const auto logo = Logo();
        if (logo) {
            const float lh = btnH - px(4.0f);
            const float lw = lh * (224.0f / 256.0f);  // logo.png is 224x256
            footer.push_back(Cell{ lw, false, [=](ImGuiMCP::ImVec2 a_at, float a_w, float a_h) {
                const float y = a_at.y + (a_h - lh) * 0.5f;
                ImGuiMCP::ImDrawListManager::AddImage(dl, logo, { a_at.x, y }, { a_at.x + a_w, y + lh }, { 0, 0 }, { 1, 1 }, IM_COL32_WHITE);
            } });
        }
        footer.push_back(text("DwemerPult", pal.gold, true));
        footer.push_back(button("##pult_smaller", { Glyph::minus }, pal.normal, "Smaller pult", [] {
            Settings::fPultScale = std::clamp(Settings::fPultScale - 0.05f, 0.5f, 1.5f); }));
        footer.push_back(button("##pult_bigger", { Glyph::plus }, pal.normal, "Bigger pult", [] {
            Settings::fPultScale = std::clamp(Settings::fPultScale + 0.05f, 0.5f, 1.5f); }));
        if (!viewOnly)
            footer.push_back(button("##pult_menu", { Glyph::sliders, nullptr, "Settings" }, hud.IsPultMenuOpen() ? pal.on : pal.normal,
                "SexLab P+ menu", [&] { hud.TogglePultMenu(); }));

        // ---- size ----
        std::vector<const Row*> body{ &stageRow };
        if (!viewOnly) {
            body.push_back(&sceneRow);
            body.push_back(&speedRow);
        }
        body.push_back(&actionRow);
        if (!outfitRow.empty())
            body.push_back(&outfitRow);
        float inner = px(352.0f);
        for (const Row* row : body)
            inner = std::max(inner, RowMinWidth(*row, gap));
        inner = std::max({ inner, RowMinWidth(header, gap), RowMinWidth(footer, gap) });
        const float headerGap = px(10.0f);  // gold rule under the header
        const float footerGap = px(10.0f);  // thin rule over the footer
        const float width = inner + pad * 2.0f;
        const float height = pad + btnH + headerGap + body.size() * btnH + (body.size() - 1) * rowGap + footerGap + btnH + pad;

        ImGuiMCP::SetWindowSize({ width, height }, ImGuiMCP::ImGuiCond_Always);
        PlaceWindow(width, height);

        // ---- draw ----
        const ImGuiMCP::ImVec2 origin = ImGuiMCP::GetWindowPos();
        float y = origin.y + pad;
        const float x = origin.x + pad;
        DrawRow(header, { x, y }, inner, btnH, gap);
        y += btnH + headerGap * 0.5f;
        ImGuiMCP::ImDrawListManager::AddLine(dl, { x, y }, { x + inner, y }, (pal.gold & 0x00FFFFFF) | (115u << 24), 1.0f);
        y += headerGap * 0.5f;
        for (size_t i = 0; i < body.size(); i++) {
            DrawRow(*body[i], { x, y }, inner, btnH, gap);
            y += btnH + (i + 1 < body.size() ? rowGap : 0.0f);
        }
        y += footerGap * 0.5f;
        ImGuiMCP::ImDrawListManager::AddLine(dl, { x, y }, { x + inner, y }, pal.separator, 1.0f);
        y += footerGap * 0.5f;
        DrawRow(footer, { x, y }, inner, btnH, gap);

        ImGuiMCP::End();
        ImGuiMCP::PopStyleVar(1);
        Style::Pop();
    }

    // Folded pult: one line, bottom left - scene, stage, how to get the mouse, Expand.
    void ScenePult::RenderCollapsed(SceneHUD& a_hud)
    {
        auto* inst = a_hud.GetThreadInstance();
        auto& scale = a_hud.GetScale();
        const float size = Style::Size();
        auto px = [&](float a_units) { return scale.Px(a_units) * size; };
        auto* io = ImGuiMCP::GetIO();
        const auto& pal = Style::Theme();
        const float pad = px(7.0f);
        const float gap = px(9.0f);
        const float rounding = px(Style::roundingPx);
        const float margin = px(16.0f);

        Style::Push(rounding, px(Style::plateRoundingPx), true);
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_WindowPadding, ImGuiMCP::ImVec2{ 0.0f, 0.0f });
        ImGuiMCP::SetNextWindowPos({ margin, io->DisplaySize.y - margin }, ImGuiMCP::ImGuiCond_FirstUseEver, { 0.0f, 1.0f });
        if (!ImGuiMCP::Begin("##slpp_ScenePult", nullptr, kWindowFlags)) {
            ImGuiMCP::End();
            ImGuiMCP::PopStyleVar(1);
            Style::Pop();
            return;
        }
        UI::SetWindowFontSize(scale.TextPx(UI::Theme::FontSize.body) * size);
        const float btnH = ImGuiMCP::GetFontSize() + px(10.0f);
        auto* dl = ImGuiMCP::GetWindowDrawList();

        const auto [stageIdx, stageCount] = inst ? StageOf(inst) : std::pair{ 0, 0 };
        char info[96];
        if (a_hud.IsFocused())
            std::snprintf(info, sizeof(info), "Stage %d/%d", stageIdx, stageCount);
        else
            std::snprintf(info, sizeof(info), "Stage %d/%d \xC2\xB7 %s for mouse", stageIdx, stageCount,
                KeyNameOf(static_cast<std::uint32_t>(Settings::iFocusSceneHUD)));
        const char* name = SceneName(inst);
        const float nameW = std::min(ImGuiMCP::CalcTextSize(name).x, px(220.0f));
        const float infoW = ImGuiMCP::CalcTextSize(info).x;
        const Face expand{ Glyph::chevronUp, nullptr, "Expand" };
        const float expandW = ButtonWidth(expand, px(8.0f), px(4.0f), btnH);
        const Face classic{ Glyph::windowRestore };  // Dwemer: menu
        const float classicW = ButtonWidth(classic, px(8.0f), px(4.0f), btnH);
        const float btnGap = px(5.0f);

        const float inner = nameW + gap + infoW + gap + classicW + btnGap + expandW;
        const float width = inner + pad * 2.0f + px(4.0f);
        const float height = btnH + pad * 2.0f;
        ImGuiMCP::SetWindowSize({ width, height }, ImGuiMCP::ImGuiCond_Always);
        PlaceWindow(width, height);

        const ImGuiMCP::ImVec2 origin = ImGuiMCP::GetWindowPos();
        float x = origin.x + pad + px(4.0f);
        const float y = origin.y + pad;
        DrawText(dl, { x, y }, nameW, btnH, pal.gold, name);
        x += nameW + gap;
        DrawText(dl, { x, y }, infoW, btnH, pal.muted, info);
        x += infoW + gap;
        ImGuiMCP::SetCursorScreenPos({ x, y });
        if (Button("##pult_classic", classic, classicW, btnH, pal.normal, px(4.0f), rounding, kClassicTip))  // Dwemer: menu
            AskClassic();
        x += classicW + btnGap;
        ImGuiMCP::SetCursorScreenPos({ x, y });
        if (Button("##pult_expand", expand, expandW, btnH, pal.primary, px(4.0f), rounding, "Show the whole pult"))
            Settings::bPultCollapsed = false;

        ImGuiMCP::End();
        ImGuiMCP::PopStyleVar(1);
        Style::Pop();
    }
}
