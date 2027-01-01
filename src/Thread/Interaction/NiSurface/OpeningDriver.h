#pragma once

#include "OpeningMath.h"

namespace Thread::Interaction::NiSurface
{
    // Dwemer: opens the vagina / anus around a dildo from the animation. A penis or a strap-on is PPA's business; it knows
    // nothing about props. While a prop is inside, CBPC lets go of that hole's bones; they are given back afterwards.
    class OpeningDriver
    {
      public:
        explicit OpeningDriver(RE::Actor* a_actor);
        ~OpeningDriver() { Release(); }
        OpeningDriver(const OpeningDriver&) = delete;
        OpeningDriver& operator=(const OpeningDriver&) = delete;

        struct Hole
        {
            float propRadius{ 0.0f };  // the prop inside right now, 0 = none
            float propDepth{ 0.0f };   // along the canal, for the rim that follows its strokes
            float skinRadius{ 0.0f };  // the opening itself, measured on the body mesh; only reported
            RE::NiPoint3 axis{};       // world, into the body
        };

        // Main thread, once per frame.
        void Update(const Hole& a_vagina, const Hole& a_anus, float a_delta);

      private:
        struct Bone
        {
            RE::NiPointer<RE::NiNode> node;
            const OpeningMath::Direction* direction;
            OpeningMath::Tracker tracker;
        };

        struct Orifice
        {
            std::vector<Bone> bones;
            OpeningMath::Gape gape{};
            OpeningMath::Grip grip{};
            OpeningMath::Report report{};
            float travel{ 0.0f };
            bool active{ false };
            bool vagina{ false };
        };

        void Drive(Orifice& a_orifice, const Hole& a_hole, float a_delta);
        void Release();

        RE::ActorHandle actor;
        std::array<Orifice, 2> orifices;
    };
}
