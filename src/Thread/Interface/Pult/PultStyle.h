#pragma once
// Dwemer: pult - look of the scene pult. Colours come from the active SKSE Menu Framework theme (owner 05.12:
// the pult must follow Dwemer Atelier), captured once a frame before anything is pushed; only the role colours
// the theme has no slot for (End, male, female) are our own.
#include "SKSEMenuFramework.h"

namespace Thread::Interface::Pult::Style
{
    // fixed role colours, also used by the vials
    inline constexpr ImGuiMCP::ImU32 text = IM_COL32(228, 225, 217, 255);
    inline constexpr ImGuiMCP::ImU32 textMuted = IM_COL32(156, 147, 132, 255);
    inline constexpr ImGuiMCP::ImU32 gold = IM_COL32(214, 172, 98, 255);

    // a filled role button: fill, hovered fill, outline, text
    struct Role
    {
        ImGuiMCP::ImU32 fill;
        ImGuiMCP::ImU32 hovered;
        ImGuiMCP::ImU32 border;
        ImGuiMCP::ImU32 text;
    };

    struct Palette
    {
        ImGuiMCP::ImU32 plate;       // window, translucent (owner 02.12: light veil)
        ImGuiMCP::ImU32 plateBorder;  // thin theme frame
        ImGuiMCP::ImU32 text;
        ImGuiMCP::ImU32 muted;
        ImGuiMCP::ImU32 gold;
        ImGuiMCP::ImU32 goldLight;
        ImGuiMCP::ImU32 separator;
        ImGuiMCP::ImU32 segment;
        Role normal;
        Role on;       // selected / toggled: gold veil, gold outline, light gold text
        Role primary;  // Browse, Expand: solid gold
        Role danger;   // End
        Role male;     // pale blue
        Role female;   // pale pink
    };

    namespace detail
    {
        inline ImGuiMCP::ImU32 U32(const ImGuiMCP::ImVec4& a_c, float a_alpha = -1.0f)
        {
            const auto ch = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            return IM_COL32(ch(a_c.x), ch(a_c.y), ch(a_c.z), ch(a_alpha < 0.0f ? a_c.w : a_alpha));
        }

        inline Palette& Current()
        {
            static Palette palette{};
            return palette;
        }
    }

    // Reads the theme. Call once a frame before any PushStyleColor: pushes overwrite the style's colours.
    inline void CaptureTheme()
    {
        const auto* style = ImGuiMCP::GetStyle();
        if (!style)
            return;
        const auto c = [&](ImGuiMCP::ImGuiCol a_idx) { return style->Colors[a_idx]; };
        auto& p = detail::Current();
        const auto bg = c(ImGuiMCP::ImGuiCol_WindowBg);
        p.plate = detail::U32(bg, std::min(bg.w, 0.78f));
        p.plateBorder = detail::U32(c(ImGuiMCP::ImGuiCol_Border), 0.8f);
        p.text = detail::U32(c(ImGuiMCP::ImGuiCol_Text));
        p.muted = detail::U32(c(ImGuiMCP::ImGuiCol_TextDisabled));
        p.gold = detail::U32(c(ImGuiMCP::ImGuiCol_CheckMark));
        p.goldLight = detail::U32(c(ImGuiMCP::ImGuiCol_SliderGrabActive));
        p.separator = detail::U32(c(ImGuiMCP::ImGuiCol_Separator));
        p.segment = detail::U32(c(ImGuiMCP::ImGuiCol_Border), 1.0f);
        p.normal = { detail::U32(c(ImGuiMCP::ImGuiCol_Button)), detail::U32(c(ImGuiMCP::ImGuiCol_ButtonHovered)),
            detail::U32(c(ImGuiMCP::ImGuiCol_Border), 1.0f), p.text };
        const auto accent = c(ImGuiMCP::ImGuiCol_CheckMark);
        p.on = { detail::U32(accent, 0.22f), detail::U32(accent, 0.32f), p.gold, p.goldLight };
        p.primary = { detail::U32(c(ImGuiMCP::ImGuiCol_ButtonActive), 1.0f), p.goldLight, p.gold, detail::U32(bg, 1.0f) };
        p.danger = { IM_COL32(150, 60, 52, 64), IM_COL32(150, 60, 52, 110), IM_COL32(138, 74, 64, 255), IM_COL32(227, 165, 151, 255) };
        p.male = { IM_COL32(120, 170, 220, 41), IM_COL32(120, 170, 220, 80), IM_COL32(111, 147, 184, 255), IM_COL32(188, 214, 239, 255) };
        p.female = { IM_COL32(220, 140, 175, 41), IM_COL32(220, 140, 175, 80), IM_COL32(184, 128, 154, 255), IM_COL32(242, 198, 217, 255) };
    }

    inline const Palette& Theme() { return detail::Current(); }

    // Size of the pult and the vials (MCM "Pult size" and the -/+ buttons on the pult), on top of the HUD scale.
    inline float Size() { return std::clamp(Settings::fPultScale, 0.5f, 1.5f); }

    inline constexpr float roundingPx = 5.0f;
    inline constexpr float plateRoundingPx = 8.0f;

    // Window + button colours of the pult look (pult, vials, panels in pult mode); 6 colours, 3 vars.
    // a_frame: the thin theme frame (the pult has it; vials and panels stay frameless).
    inline void Push(float a_rounding, float a_plateRounding, bool a_frame = false)
    {
        const auto& p = Theme();
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_WindowBorderSize, a_frame ? 1.0f : 0.0f);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_WindowBg, p.plate);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Border, p.plateBorder);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Button, p.normal.fill);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_ButtonHovered, p.normal.hovered);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_ButtonActive, p.primary.fill);
        ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Text, p.text);
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_FrameRounding, a_rounding);
        ImGuiMCP::PushStyleVar(ImGuiMCP::ImGuiStyleVar_WindowRounding, a_plateRounding);
    }

    inline void Pop()
    {
        ImGuiMCP::PopStyleVar(3);
        ImGuiMCP::PopStyleColor(6);
    }
}
