#include "VialsOverlay.h"

#include "Menu/Actions.h"
#include "Thread/Interface/Pult/PultStyle.h"
#include "Thread/Interface/SceneHUD.h"

#include <cmath>

namespace Thread::Interface::Pult
{
    namespace
    {
        ImGuiMCP::ImU32 Lerp(ImGuiMCP::ImU32 a, ImGuiMCP::ImU32 b, float t)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            auto ch = [&](int shift) {
                const float ca = static_cast<float>((a >> shift) & 0xFF);
                const float cb = static_cast<float>((b >> shift) & 0xFF);
                return static_cast<ImGuiMCP::ImU32>(ca + (cb - ca) * t) << shift;
            };
            return ch(IM_COL32_R_SHIFT) | ch(IM_COL32_G_SHIFT) | ch(IM_COL32_B_SHIFT) | (0xFFu << IM_COL32_A_SHIFT);
        }

        // Liquid colour by enjoyment phase: blue below zero, rose -> magenta while rising, gold near climax.
        ImGuiMCP::ImU32 LiquidColor(float a_enjoyment)
        {
            if (a_enjoyment < 0.0f)
                return IM_COL32(72, 128, 192, 255);
            if (a_enjoyment < 60.0f)
                return Lerp(IM_COL32(150, 64, 90, 255), IM_COL32(211, 106, 138, 255), a_enjoyment / 60.0f);
            if (a_enjoyment < 90.0f)
                return Lerp(IM_COL32(211, 106, 138, 255), IM_COL32(192, 123, 216, 255), (a_enjoyment - 60.0f) / 30.0f);
            return IM_COL32(224, 162, 60, 255);
        }
    }

    void VialsOverlay::Init(Instance& a_instance)
    {
        const auto& actors = a_instance.GetActors();
        _count = actors.size();
        _slots = std::make_unique<Slot[]>(_count);
        for (size_t i = 0; i < _count; i++)
            _slots[i].formId = actors[i] ? actors[i]->GetFormID() : 0;
        _target = 0;
    }

    VialsOverlay::Slot* VialsOverlay::Find(RE::FormID a_id) const
    {
        for (size_t i = 0; i < _count; i++) {
            if (_slots[i].formId == a_id)
                return &_slots[i];
        }
        return nullptr;
    }

    void VialsOverlay::UpdateEnjoyment(RE::Actor* a_actor, float a_enjoyment)
    {
        if (!a_actor)
            return;
        if (auto* slot = Find(a_actor->GetFormID()))
            slot->enjoyment.store(a_enjoyment, std::memory_order_relaxed);
    }

    void VialsOverlay::UpdateHighlightedPartner(RE::Actor* a_actor)
    {
        if (a_actor && !a_actor->IsPlayerRef())
            _target = a_actor->GetFormID();
    }

    void VialsOverlay::Render(SceneHUD& a_hud)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        const auto& actors = inst->GetActors();
        if (actors.empty())
            return;

        auto& scale = a_hud.GetScale();
        const float size = Style::Size();
        auto px = [&](float a_units) { return scale.Px(a_units) * size; };
        auto* io = ImGuiMCP::GetIO();
        const float dt = std::clamp(io->DeltaTime, 0.0f, 0.1f);
        _time += dt;

        const float vialW = px(26.0f);
        const float vialH = px(78.0f);
        const float colW = px(64.0f);
        const float pad = px(8.0f);
        const float nameH = scale.TextPx(UI::Theme::FontSize.metadata) * size + px(4.0f);

        constexpr auto kFlags = ImGuiMCP::ImGuiWindowFlags_NoTitleBar | ImGuiMCP::ImGuiWindowFlags_NoResize |
                                ImGuiMCP::ImGuiWindowFlags_NoScrollbar | ImGuiMCP::ImGuiWindowFlags_NoCollapse |
                                ImGuiMCP::ImGuiWindowFlags_NoFocusOnAppearing | ImGuiMCP::ImGuiWindowFlags_NoNav |
                                ImGuiMCP::ImGuiWindowFlags_NoSavedSettings;
        Style::Push(px(Style::roundingPx), px(Style::plateRoundingPx));
        const ImGuiMCP::ImVec2 windowSize{ pad * 2.0f + colW * static_cast<float>(actors.size()), pad * 2.0f + vialH + nameH };
        if (_spot.TakeRestore() && WindowSpot::IsSaved(Settings::fVialsPosX, Settings::fVialsPosY))
            ImGuiMCP::SetNextWindowPos({ WindowSpot::ToPixels(Settings::fVialsPosX, io->DisplaySize.x, windowSize.x),
                                           WindowSpot::ToPixels(Settings::fVialsPosY, io->DisplaySize.y, windowSize.y) },
                ImGuiMCP::ImGuiCond_Always);
        else
            ImGuiMCP::SetNextWindowPos({ px(14.0f), px(14.0f) }, ImGuiMCP::ImGuiCond_FirstUseEver);
        ImGuiMCP::SetNextWindowSize(windowSize, ImGuiMCP::ImGuiCond_Always);
        if (!ImGuiMCP::Begin("##slpp_PultVials", nullptr, kFlags)) {
            ImGuiMCP::End();
            Style::Pop();
            return;
        }
        UI::SetWindowFontSize(scale.TextPx(UI::Theme::FontSize.metadata) * size);
        auto* dl = ImGuiMCP::GetWindowDrawList();
        const ImGuiMCP::ImVec2 origin = ImGuiMCP::GetWindowPos();
        if (const auto event = _spot.Observe(origin.x, origin.y, ImGuiMCP::IsMouseDown(0)); event != WindowSpot::Event::None) {
            Settings::fVialsPosX = WindowSpot::ToShare(origin.x, io->DisplaySize.x);
            Settings::fVialsPosY = WindowSpot::ToShare(origin.y, io->DisplaySize.y);
            if (event == WindowSpot::Event::Dropped) {
                Menu::Actions::MarkDirty();
                Menu::Actions::FlushIfDirty();
            }
        }

        for (size_t i = 0; i < actors.size(); i++) {
            RE::Actor* actor = actors[i];
            if (!actor)
                continue;
            Slot* slot = Find(actor->GetFormID());
            if (!slot)
                continue;
            const float enjoyment = slot->enjoyment.load(std::memory_order_relaxed);
            const float target = std::clamp(std::fabs(enjoyment) / 100.0f, 0.0f, 1.0f);
            slot->shown += (target - slot->shown) * (1.0f - std::exp(-4.0f * dt));
            struct
            {
                float enjoyment;
                float shown;
            } level{ enjoyment, slot->shown };

            const float colX = origin.x + pad + colW * static_cast<float>(i);
            const float x0 = colX + (colW - vialW) * 0.5f;
            const float y0 = origin.y + pad;
            const float x1 = x0 + vialW;
            const float y1 = y0 + vialH;
            const float r = vialW * 0.5f;
            const float cx = x0 + r;

            // a click selects the partner (as the enjoyment bars do); a drag moves the whole vials panel
            ImGuiMCP::SetCursorScreenPos({ colX, y0 });
            char id[32];
            std::snprintf(id, sizeof(id), "##pult_vial%zu", i);
            const bool released = ImGuiMCP::InvisibleButton(id, { colW, vialH + nameH });
            if (ImGuiMCP::IsItemActive() && ImGuiMCP::IsMouseDragging(0, px(3.0f))) {
                _dragged = true;
                _dragMove.x += io->MouseDelta.x;
                _dragMove.y += io->MouseDelta.y;
            }
            if (released && !_dragged && !actor->IsPlayerRef())
                Script::DispatchMethodCall(a_hud.GetThreadScript(), "SelectTargetPartner", a_hud.GetCallback(), std::move(actor));
            if (ImGuiMCP::IsItemDeactivated())
                _dragged = false;
            if (ImGuiMCP::IsItemHovered() && !_dragged)
                ImGuiMCP::SetTooltip("%s: %d", actors[i]->GetName(), static_cast<int>(level.enjoyment));

            // glass
            ImGuiMCP::ImDrawListManager::AddRectFilled(dl, { x0, y0 }, { x1, y1 }, IM_COL32(27, 26, 31, 235), r, 0);

            // liquid: vertical strips under a moving wave, kept inside the capsule
            const ImGuiMCP::ImU32 liquid = LiquidColor(level.enjoyment);
            const float surface = y1 - vialH * level.shown;
            const float step = std::max(1.0f, px(1.5f));
            for (float x = x0; x < x1; x += step) {
                const float dx = std::fabs(x + step * 0.5f - cx);
                if (dx >= r)
                    continue;
                const float curve = r - std::sqrt(r * r - dx * dx);
                const float top = std::max(surface + px(1.8f) * std::sin(x * 0.25f / (scale.Factor() * size) + _time * 3.0f + static_cast<float>(i)), y0 + curve);
                const float bottom = y1 - curve;
                if (top < bottom)
                    ImGuiMCP::ImDrawListManager::AddRectFilled(dl, { x, top }, { std::min(x + step, x1), bottom }, liquid, 0.0f, 0);
            }
            // bubbles rising through the liquid
            if (level.shown > 0.08f) {
                for (int b = 0; b < 3; b++) {
                    const float phase = std::fmod(_time * 0.35f + static_cast<float>(b) * 0.33f + static_cast<float>(i) * 0.17f, 1.0f);
                    const float by = y1 - px(6.0f) - phase * (y1 - surface - px(8.0f));
                    const float bx = cx + std::sin(_time * 2.0f + static_cast<float>(b * 2 + i)) * vialW * 0.2f;
                    if (by > surface + px(3.0f))
                        ImGuiMCP::ImDrawListManager::AddCircleFilled(dl, { bx, by }, px(1.6f), IM_COL32(255, 255, 255, 90), 8);
                }
            }
            // rim; gold when this is the selected partner
            const bool isTarget = actor->GetFormID() == _target;
            ImGuiMCP::ImDrawListManager::AddRect(dl, { x0, y0 }, { x1, y1 }, isTarget ? Style::gold : IM_COL32(138, 127, 108, 255), r, 0, px(1.5f));

            // name
            const char* name = actors[i]->GetName();
            const float nameW = ImGuiMCP::CalcTextSize(name).x;
            ImGuiMCP::ImDrawListManager::PushClipRect(dl, { colX, y1 }, { colX + colW, y1 + nameH }, true);
            ImGuiMCP::ImDrawListManager::AddText(dl, { colX + std::max(0.0f, (colW - nameW) * 0.5f), y1 + px(3.0f) },
                isTarget ? Style::gold : Style::textMuted, name, nullptr);
            ImGuiMCP::ImDrawListManager::PopClipRect(dl);
        }

        if (_dragMove.x != 0.0f || _dragMove.y != 0.0f) {
            const auto size2 = ImGuiMCP::GetWindowSize();
            const float x = std::clamp(origin.x + _dragMove.x, 0.0f, std::max(0.0f, io->DisplaySize.x - size2.x));
            const float y = std::clamp(origin.y + _dragMove.y, 0.0f, std::max(0.0f, io->DisplaySize.y - size2.y));
            ImGuiMCP::SetWindowPos({ x, y }, ImGuiMCP::ImGuiCond_Always);
            _dragMove = { 0.0f, 0.0f };
        }

        ImGuiMCP::End();
        Style::Pop();
    }
}
