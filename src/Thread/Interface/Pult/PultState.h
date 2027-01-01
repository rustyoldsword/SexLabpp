#pragma once
// Dwemer: pult - Freeze state and scene history of the pult. Standard library only (tests/PultLogicTest.cpp).
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

    // Remembers where the user leaves a draggable window. Kept in the settings as shares of the screen, so the place
    // survives a new scene, a restart and another resolution; -1 = the window was never moved.
    class WindowSpot
    {
      public:
        enum class Event
        {
            None,
            Moved,    // the user is dragging: take the new place
            Dropped,  // the drag is over: take the place and write the settings
        };

        [[nodiscard]] static bool IsSaved(float a_shareX, float a_shareY) { return a_shareX >= 0.0f && a_shareY >= 0.0f; }

        [[nodiscard]] static float ToShare(float a_px, float a_display)
        {
            return a_display > 0.0f ? std::clamp(a_px / a_display, 0.0f, 1.0f) : 0.0f;
        }

        // Near edge of a window of a_window pixels, kept on the screen.
        [[nodiscard]] static float ToPixels(float a_share, float a_display, float a_window)
        {
            return std::clamp(a_share * a_display, 0.0f, std::max(0.0f, a_display - a_window));
        }

        // Once a frame, before our own code moves the window: a change since Settle is the user's drag.
        Event Observe(float a_x, float a_y, bool a_mouseDown)
        {
            const bool held = a_mouseDown || _wasDown;  // the last step of a drag shows on the release frame
            if (_known && held && (a_x != _x || a_y != _y))
                _dragged = true;
            _wasDown = a_mouseDown;
            Settle(a_x, a_y);
            if (!_dragged)
                return Event::None;
            if (a_mouseDown)
                return Event::Moved;
            _dragged = false;
            return Event::Dropped;
        }

        // Our own code put the window here (clamp, new height, restore): not a drag.
        void Settle(float a_x, float a_y)
        {
            _x = a_x;
            _y = a_y;
            _known = true;
        }

        // True once per scene: the saved place still has to be applied.
        bool TakeRestore() { return !std::exchange(_restored, true); }
        void Reset() { *this = WindowSpot{}; }

      private:
        float _x{ 0.0f };
        float _y{ 0.0f };
        bool _known{ false };
        bool _wasDown{ false };
        bool _dragged{ false };
        bool _restored{ false };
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
