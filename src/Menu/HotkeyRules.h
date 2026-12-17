#pragma once
// Dwemer: menu — hotkey table, conflict rules and the key-capture state machine (std only, offline-testable).
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Menu
{
    struct HotkeyDef
    {
        std::string_view setting;
        std::string_view label;
        bool             mandatory;   // MCM M_: must stay bound
        bool             global;      // MCM R_: re-registered with the game on change
        std::int32_t     defaultCode;
    };

    // Order: Hotkeys page, then the pult card. Defaults from mcm.def.
    inline constexpr std::array<HotkeyDef, 19> kHotkeys{ {
        { "iTargetActor", "Target Actor / Change Partner", false, true, 0x31 },
        { "iToggleFreeCamera", "Toggle Free Camera Mode", false, true, 0x51 },
        { "iToggleThreadControl", "Take control of a scene", false, true, 0x15 },
        { "iKeyAdvance", "Advance Scene", true, false, 0x39 },
        { "iKeyEnd", "End Scene", true, false, 0xCF },
        { "iChangeAnimation", "Change Animation", true, false, 0x18 },
        { "iMoveScene", "Move Scene", true, false, 0x25 },
        { "iToggleSceneGraph", "Toggle Scene Graph", true, false, 0x9C },
        { "iFocusSceneHUD", "Mouse and camera", true, false, 0xB8 },
        { "iToggleSceneHUD", "Hide scene UI", true, false, 0x35 },
        { "iGameRaiseEnjKey", "Raise Enjoyment", true, false, 0x100 },
        { "iGameHoldbackKey", "Holdback", true, false, 0x101 },
        { "iKeyMod", "Modifier", true, false, 0x2A },
        { "iPultMenu", "Open SexLab P+ menu", false, false, 0x1C },
        { "iPultBrowse", "Browse scenes", false, false, 0 },
        { "iPultFreeze", "Freeze / resume", false, false, 0 },
        { "iPultSpeedUp", "Speed up", false, false, 0 },
        { "iPultSpeedDown", "Speed down", false, false, 0 },
        { "iPultClimax", "Climax", false, false, 0 },
    } };

    // The one label of a hotkey: pages and conflict texts both take it from kHotkeys, so they cannot drift.
    inline const char* HotkeyLabel(std::string_view a_setting)
    {
        for (const auto& def : kHotkeys) {
            if (def.setting == a_setting)
                return def.label.data();  // string literals: null-terminated
        }
        return "";
    }

    // Mouse 1/2 and the wheel would be eaten by the menu itself; the SMF toggle key would close it.
    inline bool IsCapturable(std::int32_t a_code, std::int32_t a_smfToggleKey)
    {
        if (a_code <= 0)
            return false;
        if (a_code == 256 || a_code == 257 || a_code == 264 || a_code == 265)
            return false;
        return a_code != a_smfToggleKey;
    }

    // Waits for one key. A capture left armed after the page stopped being drawn cancels itself.
    class KeyCapture
    {
    public:
        static constexpr std::uint64_t kStaleMs = 500;

        void Begin(std::string_view a_setting, std::span<const std::int32_t> a_heldNow, std::uint64_t a_nowMs)
        {
            _setting.assign(a_setting);
            _held.assign(a_heldNow.begin(), a_heldNow.end());
            _lastDrawnMs = a_nowMs;
            _active = true;
        }

        // Value = code to store. Esc ends the capture without a value; keys held when it began are ignored until released.
        std::optional<std::int32_t> OnKeyDown(std::int32_t a_code)
        {
            if (!_active)
                return std::nullopt;
            if (std::ranges::find(_held, a_code) != _held.end())
                return std::nullopt;
            if (a_code == 0x01) {
                Cancel();
                return std::nullopt;
            }
            _active = false;
            _held.clear();
            return a_code;
        }

        void OnKeyUp(std::int32_t a_code)
        {
            std::erase(_held, a_code);
        }

        void OnPageDrawn(std::uint64_t a_nowMs) { _lastDrawnMs = a_nowMs; }

        void Tick(std::uint64_t a_nowMs)
        {
            if (_active && a_nowMs > _lastDrawnMs && a_nowMs - _lastDrawnMs > kStaleMs)
                Cancel();
        }

        void Cancel()
        {
            _active = false;
            _held.clear();
        }

        bool             Active() const { return _active; }
        std::string_view Setting() const { return _setting; }

    private:
        std::string               _setting;
        std::vector<std::int32_t> _held;
        std::uint64_t             _lastDrawnMs{ 0 };
        bool                      _active{ false };
    };
}
