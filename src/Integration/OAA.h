#pragma once

// OStim Anchor Align (OAA) integration.
// With OAA loaded (and its SexLab support on) human scenes play at the actors' real heights: no scene scaling,
// ordinary scenes for short adults, and OAA aligns the bodies. OAA's own files are only read, never written.
// SLPP_OAA_PURE_ONLY builds just the INI parser, for the offline test (tests/OAAIntegrationTest.cpp).

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Integration::OAA
{
    // The flags of OStimAnchorAlign.ini this integration depends on. A missing key counts as on, like in OAA.
    struct IniFlags
    {
        bool enabled{ true };    // [General] bEnabled
        bool sexlab{ true };     // [SexLab] bEnabled
        bool heelAware{ true };  // [General] bHeelAware
        bool sceneScale{ true };  // [General] bSceneScale: scenes made for a height difference keep it
        // [SexLab] sSkipHeightTags: OAA (since 0.12.1) leaves the heights of scenes with one of these tags alone
        std::vector<std::string> skipHeightTags{ "petite" };
    };

    // SKSE message an OAA build sends to SexLabUtil (sender "OStimAnchorAlign") when its SexLab bridge reads
    // SexLabRegistry.GetPositionHeights. Without it, P++ cannot know OAA would honour scenes made for a height difference.
    inline constexpr std::uint32_t kReadsPositionHeights{ 0x534C4831 };  // 'SLH1'
    // ... and this one when it also leaves a scene completely alone for the answer Thread::AdultHeight::leaveAlone
    inline constexpr std::uint32_t kLeavesScenesAlone{ 0x534C4832 };  // 'SLH2'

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

        // OAA reads its bools as integers: decimal or 0x hex, non-zero = on
        inline bool ParseBool(std::string_view a_value, bool a_default)
        {
            const std::string value{ Trim(a_value) };
            if (value.empty()) return a_default;
            char* end = nullptr;
            const long n = std::strtol(value.c_str(), &end, 0);
            return end == value.c_str() ? a_default : n != 0;
        }
    }

    // The list as OAA reads it: commas or spaces between tags, any case, empty = none. Only plain tags are taken over
    // (they go into a SexLab tag filter, where ~ and - have a meaning).
    inline std::vector<std::string> ParseTags(std::string_view a_value)
    {
        std::vector<std::string> tags;
        std::string tag;
        const auto flush = [&]() {
            if (!tag.empty() && std::ranges::all_of(tag, [](unsigned char c) { return std::isalnum(c) || c == '_'; })) tags.push_back(tag);
            tag.clear();
        };
        for (const char c : a_value.substr(0, a_value.find_first_of(";#"))) {
            if (c == ',' || std::isspace(static_cast<unsigned char>(c))) flush();
            else tag.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        flush();
        return tags;
    }

    inline IniFlags ParseIni(std::string_view a_text)
    {
        if (a_text.starts_with("\xEF\xBB\xBF")) a_text.remove_prefix(3);
        IniFlags flags;
        std::string_view section;
        while (!a_text.empty()) {
            const auto eol = a_text.find('\n');
            auto line = a_text.substr(0, eol);
            a_text = eol == std::string_view::npos ? std::string_view{} : a_text.substr(eol + 1);
            if (const auto comment = line.find(';'); comment != std::string_view::npos) line = line.substr(0, comment);
            line = detail::Trim(line);
            if (line.empty()) continue;
            if (line.front() == '[') {
                const auto close = line.find(']');
                section = detail::Trim(line.substr(1, close == std::string_view::npos ? std::string_view::npos : close - 1));
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string_view::npos) continue;
            const auto key = detail::Trim(line.substr(0, eq));
            const auto value = line.substr(eq + 1);
            if (detail::IEquals(section, "General")) {
                if (detail::IEquals(key, "bEnabled")) flags.enabled = detail::ParseBool(value, true);
                else if (detail::IEquals(key, "bHeelAware")) flags.heelAware = detail::ParseBool(value, true);
                else if (detail::IEquals(key, "bSceneScale")) flags.sceneScale = detail::ParseBool(value, true);
            } else if (detail::IEquals(section, "SexLab")) {
                if (detail::IEquals(key, "bEnabled")) flags.sexlab = detail::ParseBool(value, true);
                else if (detail::IEquals(key, "sSkipHeightTags")) flags.skipHeightTags = ParseTags(value);
            }
        }
        return flags;
    }

    enum class Status
    {
        NotInstalled,
        DisabledHere,  // SexLab.ini [Integrations] bOAAIntegration = 0
        SexLabOff,     // OAA itself, or its SexLab support, is switched off in its INI
        Active
    };

    inline Status Decide(bool a_installed, bool a_integrationOn, const IniFlags& a_flags)
    {
        if (!a_installed) return Status::NotInstalled;
        if (!a_integrationOn) return Status::DisabledHere;
        if (!a_flags.enabled || !a_flags.sexlab) return Status::SexLabOff;
        return Status::Active;
    }

    // OAA uses the heights P++ hands it: its build announced it, the SexLabRegistry script that won in the load
    // order declares GetPositionHeights (an older .pex makes OAA skip the call), and OAA's scene scale option is on
    inline bool ReadsHeights(Status a_status, bool a_announced, bool a_registryDeclares, const IniFlags& a_flags)
    {
        return a_status == Status::Active && a_announced && a_registryDeclares && a_flags.sceneScale;
    }

    // OAA does nothing at all in a scene P++ tells it to leave alone: its build announced it, and it can call
    // GetPositionHeights. Its scene scale option does not matter for that.
    inline bool CanLeaveScenes(Status a_status, bool a_announced, bool a_registryDeclares)
    {
        return a_status == Status::Active && a_announced && a_registryDeclares;
    }

    // SKSE plugin version, as CommonLib packs it
    constexpr std::uint32_t PackVersion(std::uint32_t a_major, std::uint32_t a_minor, std::uint32_t a_patch)
    {
        return (a_major & 0xFF) << 24 | (a_minor & 0xFF) << 16 | (a_patch & 0xFFF) << 4;
    }

    // OAA will not touch the heights in a scene (a_hasTag says which tags it carries). A scene animated for a height
    // difference can then play with any OAA build: SexLab P++ sizes the actors itself, as without OAA.
    template <class HasTag>
    bool LeavesHeights(Status a_status, std::uint32_t a_version, const IniFlags& a_flags, HasTag&& a_hasTag)
    {
        return a_status == Status::Active && a_version >= PackVersion(0, 12, 1) &&
               std::ranges::any_of(a_flags.skipHeightTags, [&](const auto& tag) { return a_hasTag(std::string_view{ tag }); });
    }

#ifndef SLPP_OAA_PURE_ONLY
    // At kDataLoaded and again at every scene start: OAA's in-game menu saves its INI, and OAA re-reads it on every
    // scene change. Logs only when the status changes.
    void Detect();
    Status GetStatus();
    bool IsActive();
    // OAA counts the heel lift as part of the height difference ([General] bHeelAware); false when not Active
    bool HeelAware();
    // SKSE listener: OAA announced it reads the position heights (kReadsPositionHeights)
    void OnHeightsAnnounced();
    // SKSE listener: OAA announced it leaves a scene alone when told to (kLeavesScenesAlone)
    void OnLeaveScenesAnnounced();
    // kDataLoaded: does the loaded SexLabRegistry script declare GetPositionHeights
    void CheckRegistryScript();
    // OAA honours scenes made for a height difference (ReadsHeights); false when not Active
    bool ReadsHeights();
    // OAA leaves a scene completely alone when P++ says so (CanLeaveScenes); false when not Active
    bool CanLeaveScenes();
    // OAA leaves the heights in a scene with these tags alone (LeavesHeights above, with what Detect found)
    bool LeavesHeightsAlone(const std::function<bool(std::string_view)>& a_hasTag);
    // For the log and the MCM Integrations page
    std::string StatusLine();
#endif
}
