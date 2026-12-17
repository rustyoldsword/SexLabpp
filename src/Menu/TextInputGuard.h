#pragma once
// Dwemer: menu — keeps RE::ControlMap::AllowTextInput strictly paired (the game counts every true).
#include <functional>
#include <utility>

namespace Menu
{
    class TextInputGuard
    {
    public:
        explicit TextInputGuard(std::function<void(bool)> a_apply) :
            _apply(std::move(a_apply)) {}

        // Calls through only when the state changes.
        void Set(bool a_on)
        {
            if (a_on == _on)
                return;
            _on = a_on;
            if (_apply)
                _apply(a_on);
        }

        void Release() { Set(false); }

        bool On() const { return _on; }

    private:
        std::function<void(bool)> _apply;
        bool                      _on{ false };
    };
}
