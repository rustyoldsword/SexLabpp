#pragma once
// Dwemer: pult - Freeze state and scene history of the pult. Standard library only (tests/PultLogicTest.cpp).
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Thread::Interface::Pult
{
    inline constexpr std::array<float, 5> kSpeedPresets{ 0.5f, 0.75f, 1.0f, 1.25f, 1.5f };

    // Freeze works like Prism's SLP_PrismController.SetPaused: speed 0 and AutoAdvance off,
    // the previous AutoAdvance remembered and given back on resume. Enjoyment keeps running.
    struct FreezeState
    {
        // What the caller applies to the thread: the playback speed, and AutoAdvance when it changes.
        struct Apply
        {
            float speed;
            std::optional<bool> autoAdvance;
        };

        bool frozen{ false };
        float speed{ 1.0f };
        bool savedAutoAdvance{ false };

        Apply Freeze(bool a_currentAutoAdvance)
        {
            if (!frozen) {
                savedAutoAdvance = a_currentAutoAdvance;
                frozen = true;
            }
            return { 0.0f, false };
        }

        Apply Resume()
        {
            if (!frozen)
                return { speed, std::nullopt };
            frozen = false;
            return { speed, savedAutoAdvance };
        }

        Apply SetSpeed(float a_preset)
        {
            speed = a_preset;
            if (frozen)
                return Resume();
            return { speed, std::nullopt };
        }

        void Reset() { *this = FreezeState{}; }
    };

    // Scene arrows of the pult: back walks the scenes played in this thread, forward follows the library order.
    class SceneHistory
    {
      public:
        void OnSceneStarted(std::string_view a_id)
        {
            if (!_played.empty() && _played.back() == a_id)
                return;
            _played.emplace_back(a_id);
        }

        // The scene played before the current one; it becomes the current one.
        std::optional<std::string> Previous()
        {
            if (_played.size() < 2)
                return std::nullopt;
            _played.pop_back();
            return _played.back();
        }

        std::optional<std::string> Next(std::span<const std::string> a_libraryOrder, std::string_view a_current) const
        {
            if (a_libraryOrder.empty())
                return std::nullopt;
            const auto it = std::ranges::find(a_libraryOrder, a_current);
            if (it == a_libraryOrder.end() || it + 1 == a_libraryOrder.end())
                return a_libraryOrder.front();
            return *(it + 1);
        }

        [[nodiscard]] const std::vector<std::string>& Played() const { return _played; }
        void Reset() { _played.clear(); }

      private:
        std::vector<std::string> _played;
    };
}
