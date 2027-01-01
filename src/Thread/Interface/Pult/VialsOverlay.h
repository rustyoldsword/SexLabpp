#pragma once
// Dwemer: pult - "liquid" enjoyment vials, one per scene actor, drawn instead of the bars in pult mode.
// Slots are made once in Init (game thread); the Papyrus thread only stores into them (atomics), Render reads.
#include "SKSEMenuFramework.h"
#include "Thread/Interface/Pult/PultState.h"

#include <atomic>
#include <memory>

namespace Thread
{
    class Instance;
}

namespace Thread::Interface
{
    class SceneHUD;
}

namespace Thread::Interface::Pult
{
    class VialsOverlay final
    {
      public:
        void Init(Instance& a_instance);
        void Render(SceneHUD& a_hud);
        void UpdateEnjoyment(RE::Actor* a_actor, float a_enjoyment);
        void UpdateHighlightedPartner(RE::Actor* a_actor);

      private:
        struct Slot
        {
            RE::FormID formId{ 0 };
            std::atomic<float> enjoyment{ 0.0f };
            float shown{ 0.0f };  // eased fill 0..1, render thread only
        };

        [[nodiscard]] Slot* Find(RE::FormID a_id) const;

        std::unique_ptr<Slot[]> _slots;
        size_t _count{ 0 };
        std::atomic<RE::FormID> _target{ 0 };
        float _time{ 0.0f };
        bool _dragged{ false };                     // the press became a drag: no partner selection on release
        ImGuiMCP::ImVec2 _dragMove{ 0.0f, 0.0f };   // drag delta gathered this frame
        WindowSpot _spot;                           // the place the user dragged the vials to
    };
}
