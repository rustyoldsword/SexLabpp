#pragma once
// Dwemer: pult - width math of the scene pult. Standard library only (unit-tested in tests/PultLogicTest.cpp).
#include <algorithm>
#include <numeric>
#include <span>
#include <vector>

namespace Thread::Interface::Pult
{
    // Width of one row of buttons laid side by side.
    inline float RowWidth(std::span<const float> a_buttonWidths, float a_gap)
    {
        if (a_buttonWidths.empty())
            return 0.0f;
        const float sum = std::accumulate(a_buttonWidths.begin(), a_buttonWidths.end(), 0.0f);
        return sum + a_gap * static_cast<float>(a_buttonWidths.size() - 1);
    }

    // Widths of a row that fills a_rowWidth: fixed items keep their minimum, flex items share what is left
    // equally (never below their own minimum).
    inline std::vector<float> FlexWidths(std::span<const float> a_min, const std::vector<bool>& a_flex, float a_rowWidth, float a_gap)
    {
        std::vector<float> out(a_min.begin(), a_min.end());
        if (out.empty())
            return out;
        const float used = RowWidth(a_min, a_gap);
        const auto flexCount = std::ranges::count(a_flex, true);
        if (flexCount == 0 || a_rowWidth <= used)
            return out;
        const float extra = (a_rowWidth - used) / static_cast<float>(flexCount);
        for (size_t i = 0; i < out.size() && i < a_flex.size(); i++) {
            if (a_flex[i])
                out[i] += extra;
        }
        return out;
    }

    // The pult is as wide as its widest row, edges tight to the buttons.
    inline float PultWidth(std::span<const float> a_rowWidths, float a_padding)
    {
        const float widest = a_rowWidths.empty() ? 0.0f : *std::ranges::max_element(a_rowWidths);
        return widest + 2.0f * a_padding;
    }

    inline constexpr float kMinTextScale = 0.3f;

    // The pult width is a fixed part (padding, gaps, segments) plus a text part proportional to the font size.
    // From the width measured at the full font and at half of it, the text factor that makes the pult fit a_room
    // (1 when it already fits; kMinTextScale at the least).
    inline float SolveTextScale(float a_widthFull, float a_widthHalf, float a_room)
    {
        if (a_widthFull <= a_room)
            return 1.0f;
        const float textPart = 2.0f * (a_widthFull - a_widthHalf);
        const float fixedPart = a_widthFull - textPart;
        if (textPart <= 0.0f)
            return kMinTextScale;
        return std::clamp((a_room - fixedPart) / textPart, kMinTextScale, 1.0f);
    }

    // 1.0 when the pult fits the screen, otherwise the factor that shrinks it to fit within the margins.
    inline float FitScale(float a_pultWidth, float a_screenWidth, float a_margin)
    {
        const float room = a_screenWidth - 2.0f * a_margin;
        if (a_pultWidth <= room || a_pultWidth <= 0.0f)
            return 1.0f;
        return room / a_pultWidth;
    }
}
