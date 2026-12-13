#pragma once
// Dwemer: pult - Dress/Undress per sex and the Keep heels lock on the scene pult.

namespace Thread::Interface
{
    class SceneHUD;
}

namespace Thread::Interface::Pult
{
    class PultClothing final
    {
      public:
        // The lock only changes what our Undress takes off: it never strips footwear on its own.
        void ToggleKeepHeels(SceneHUD& a_hud);
        // a_male: male actors; otherwise female and futa actors.
        void Undress(SceneHUD& a_hud, bool a_male);
        void Dress(SceneHUD& a_hud, bool a_male);
        void Reset() { _keepHeels = true; }
        [[nodiscard]] bool KeepHeels() const { return _keepHeels; }

      private:
        bool _keepHeels{ true };
    };
}
