#pragma once

// 3D CumFX (third-party SKSE plugin, 3DCumFX.dll) integration.
// In an OStim/SexLab scene 3D CumFX takes two keys for its hand controls (SprayKey, AimKey; by default the left and
// the right mouse button), in the free camera and first person only unless OnlyFreeCamera = 0. SexLab's enjoyment game
// uses the same two mouse buttons by default, so one click raised enjoyment and sprayed at once. While 3D CumFX's
// controls would take a key, the enjoyment game leaves it alone. Its file is only read, never written.
// SLPP_CUMFX3D_PURE_ONLY builds just the INI parser, for the offline test (tests/CumFX3DTest.cpp).

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

namespace Integration::CumFX3D
{
    struct Controls
    {
        bool enabled{ true };        // [General] Enabled and [Controls] Enabled
        std::uint32_t sprayKey{ 0x100 };
        std::uint32_t aimKey{ 0x101 };
        bool onlyFreeCamera{ true };  // [Controls] OnlyFreeCamera: free camera and first person only
    };

    namespace detail
    {
        inline std::string_view Trim(std::string_view a_s)
        {
            const auto first = a_s.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) return {};
            const auto last = a_s.find_last_not_of(" \t\r\n");
            return a_s.substr(first, last - first + 1);
        }

        inline bool IEquals(std::string_view a_l, std::string_view a_r)
        {
            return a_l.size() == a_r.size() && std::equal(a_l.begin(), a_l.end(), a_r.begin(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        }

        // 3D CumFX reads numbers as decimal or 0x hex; text after the number (a comment) is ignored
        inline bool ParseNumber(std::string_view a_value, long& a_out)
        {
            const std::string value{ Trim(a_value) };
            if (value.empty()) return false;
            char* end = nullptr;
            const long n = std::strtol(value.c_str(), &end, 0);
            if (end == value.c_str()) return false;
            a_out = n;
            return true;
        }
    }

    // What the file says; anything missing or unreadable keeps 3D CumFX's own default
    inline Controls ParseIni(std::string_view a_text)
    {
        if (a_text.starts_with("\xEF\xBB\xBF")) a_text.remove_prefix(3);
        Controls c{};
        bool generalOn = true, controlsOn = true;
        std::string_view section{};
        while (!a_text.empty()) {
            const auto eol = a_text.find('\n');
            auto line = detail::Trim(a_text.substr(0, eol));
            a_text = eol == std::string_view::npos ? std::string_view{} : a_text.substr(eol + 1);
            if (line.empty() || line.front() == ';' || line.front() == '#') continue;
            if (line.front() == '[') {
                const auto close = line.find(']');
                section = close == std::string_view::npos ? std::string_view{} : detail::Trim(line.substr(1, close - 1));
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string_view::npos) continue;
            const auto key = detail::Trim(line.substr(0, eq));
            auto value = line.substr(eq + 1);
            if (const auto comment = value.find(';'); comment != std::string_view::npos) value = value.substr(0, comment);
            long n = 0;
            if (!detail::ParseNumber(value, n)) continue;
            if (detail::IEquals(section, "General") && detail::IEquals(key, "Enabled")) {
                generalOn = n != 0;
            } else if (detail::IEquals(section, "Controls")) {
                if (detail::IEquals(key, "Enabled")) controlsOn = n != 0;
                else if (detail::IEquals(key, "SprayKey") && n > 0) c.sprayKey = static_cast<std::uint32_t>(n);
                else if (detail::IEquals(key, "AimKey") && n > 0) c.aimKey = static_cast<std::uint32_t>(n);
                else if (detail::IEquals(key, "OnlyFreeCamera")) c.onlyFreeCamera = n != 0;
            }
        }
        c.enabled = generalOn && controlsOn;
        return c;
    }

    // Whether 3D CumFX's scene controls take a_key in this camera state
    inline bool TakesKey(const Controls& a_controls, std::uint32_t a_key, bool a_freeOrFirstPerson)
    {
        if (!a_controls.enabled || a_key == 0) return false;
        if (a_key != a_controls.sprayKey && a_key != a_controls.aimKey) return false;
        return !a_controls.onlyFreeCamera || a_freeOrFirstPerson;
    }

#ifndef SLPP_CUMFX3D_PURE_ONLY
    [[nodiscard]] bool IsLoaded();
    // In a scene, now: 3D CumFX is loaded and its hand controls would take a_key (Papyrus key code)
    [[nodiscard]] bool TakesKeyNow(std::uint32_t a_key);
    [[nodiscard]] std::string StatusLine();
#endif
}
