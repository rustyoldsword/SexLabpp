#pragma once
// Dwemer: pult - buttons of the scene pult: one line, FontAwesome icons (up to two) and/or text, a role colour,
// a hover tooltip naming icon-only buttons. Joined groups (speed presets) round only their outer corners.
#include "Thread/Interface/Pult/PultStyle.h"
#include "Thread/Interface/UI/Theme.h"

namespace Thread::Interface::Pult
{
    namespace Glyph  // FontAwesome solid, UTF-8
    {
        inline constexpr const char* chevronLeft = "\xEF\x81\x93";   // U+F053
        inline constexpr const char* chevronRight = "\xEF\x81\x94";  // U+F054
        inline constexpr const char* chevronUp = "\xEF\x81\xB7";     // U+F077
        inline constexpr const char* chevronDown = "\xEF\x81\xB8";   // U+F078
        inline constexpr const char* stepBack = "\xEF\x81\x88";      // U+F048
        inline constexpr const char* stepForward = "\xEF\x81\x91";   // U+F051
        inline constexpr const char* search = "\xEF\x80\x82";        // U+F002
        inline constexpr const char* pause = "\xEF\x81\x8C";         // U+F04C
        inline constexpr const char* play = "\xEF\x81\x8B";          // U+F04B
        inline constexpr const char* mute = "\xEF\x80\xA6";          // U+F026
        inline constexpr const char* bolt = "\xEF\x83\xA7";          // U+F0E7
        inline constexpr const char* move = "\xEF\x82\xB2";          // U+F0B2
        inline constexpr const char* swap = "\xEF\x8D\xA2";          // U+F362
        inline constexpr const char* video = "\xEF\x80\xBD";         // U+F03D
        inline constexpr const char* power = "\xEF\x80\x91";         // U+F011
        inline constexpr const char* mars = "\xEF\x88\xA2";          // U+F222
        inline constexpr const char* venus = "\xEF\x88\xA1";         // U+F221
        inline constexpr const char* arrowDown = "\xEF\x81\xA3";     // U+F063
        inline constexpr const char* arrowUp = "\xEF\x81\xA2";       // U+F062
        inline constexpr const char* lock = "\xEF\x80\xA3";          // U+F023
        inline constexpr const char* unlock = "\xEF\x82\x9C";        // U+F09C
        inline constexpr const char* shirt = "\xEF\x95\x93";         // U+F553
        inline constexpr const char* sliders = "\xEF\x87\x9E";       // U+F1DE
        inline constexpr const char* minus = "\xEF\x81\xA8";         // U+F068
        inline constexpr const char* plus = "\xEF\x81\xA7";          // U+F067
        inline constexpr const char* windowRestore = "\xEF\x8B\x92";  // U+F2D2  Dwemer: menu - classic interface
    }

    // What a button shows: up to two icons, then text.
    struct Face
    {
        const char* icon{ nullptr };
        const char* icon2{ nullptr };
        const char* text{ nullptr };
    };

    inline float IconWidth(const char* a_icon)
    {
        if (!a_icon)
            return 0.0f;
        SKSEMenuFramework::PushFont(UI::Theme::Icon::solidFont);
        const float w = ImGuiMCP::CalcTextSize(a_icon).x;
        FontAwesome::Pop();
        return w;
    }

    // Width of the content of a button (icons, gaps, text), without padding.
    inline float ContentWidth(const Face& a_face, float a_gap)
    {
        float w = 0.0f;
        int parts = 0;
        for (const char* icon : { a_face.icon, a_face.icon2 }) {
            if (icon) {
                w += IconWidth(icon);
                parts++;
            }
        }
        if (a_face.text && *a_face.text) {
            w += ImGuiMCP::CalcTextSize(a_face.text).x;
            parts++;
        }
        return w + a_gap * static_cast<float>(std::max(0, parts - 1));
    }

    inline float ButtonWidth(const Face& a_face, float a_padX, float a_gap, float a_minWidth)
    {
        return std::max(a_minWidth, ContentWidth(a_face, a_gap) + a_padX * 2.0f);
    }

    // Draws the button at the cursor (SameLine semantics are the caller's). a_corners: ImDrawFlags for joined groups.
    inline bool Button(const char* a_id, const Face& a_face, float a_width, float a_height, const Style::Role& a_role,
        float a_gap, float a_rounding, const char* a_tooltip = nullptr,
        int a_corners = ImGuiMCP::ImDrawFlags_RoundCornersAll)
    {
        const ImGuiMCP::ImVec2 min = ImGuiMCP::GetCursorScreenPos();
        const bool clicked = ImGuiMCP::InvisibleButton(a_id, { a_width, a_height });
        const bool hovered = ImGuiMCP::IsItemHovered();
        auto* dl = ImGuiMCP::GetWindowDrawList();
        const ImGuiMCP::ImVec2 max{ min.x + a_width, min.y + a_height };
        ImGuiMCP::ImDrawListManager::AddRectFilled(dl, min, max, hovered ? a_role.hovered : a_role.fill, a_rounding, a_corners);
        ImGuiMCP::ImDrawListManager::AddRect(dl, { min.x + 0.5f, min.y + 0.5f }, { max.x - 0.5f, max.y - 0.5f }, a_role.border, a_rounding, a_corners, 1.0f);

        float x = min.x + (a_width - ContentWidth(a_face, a_gap)) * 0.5f;
        for (const char* icon : { a_face.icon, a_face.icon2 }) {
            if (!icon)
                continue;
            SKSEMenuFramework::PushFont(UI::Theme::Icon::solidFont);
            const ImGuiMCP::ImVec2 size = ImGuiMCP::CalcTextSize(icon);
            ImGuiMCP::ImDrawListManager::AddText(dl, { x, min.y + (a_height - size.y) * 0.5f }, a_role.text, icon, nullptr);
            FontAwesome::Pop();
            x += size.x + a_gap;
        }
        if (a_face.text && *a_face.text) {
            const float textH = ImGuiMCP::CalcTextSize(a_face.text).y;
            ImGuiMCP::ImDrawListManager::AddText(dl, { x, min.y + (a_height - textH) * 0.5f }, a_role.text, a_face.text, nullptr);
        }
        if (hovered && a_tooltip)
            ImGuiMCP::SetTooltip("%s", a_tooltip);
        return clicked;
    }
}
