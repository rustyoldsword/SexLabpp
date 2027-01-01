#pragma once

#include "CollisionShapes.h"
#include "PropProfile.h"

namespace Thread::Interaction::NiSurface::Geometry
{
    // Dwemer: dildos and other elongated props of an animation, on the actor's AnimObject nodes or on any other bone (in a hand,
    // on the pelvis, on a chair at the actor's root). They have no genital bones, so Shaft never sees them; their shape is
    // measured once per mesh and then follows the node.
    class PropTracker
    {
      public:
        static constexpr std::size_t NODE_COUNT{ 4 };
        static constexpr std::size_t ELSEWHERE_COUNT{ 6 };

        // One world-space shape per prop and frame. Either end may be the inserted one, so both directions are listed.
        struct Prop
        {
            std::uint8_t source;  // stable per node or prop, keeps motion tracking of two props apart
            ShaftShape forward;
            ShaftShape reversed;
            bool forwardClosed;   // only a closed end can be the inserted one
            bool reversedClosed;
        };

        void Update(RE::Actor* a_owner, const std::array<RE::NiNode*, NODE_COUNT>& a_nodes);
        const std::vector<Prop>& GetProps() const { return props; }

      private:
        struct Tracked
        {
            RE::NiPointer<RE::NiAVObject> frame;  // the profile lives in this object's space
            NiSurface::Prop::Profile profile;
        };

        struct Slot
        {
            // Retained, so an address cannot be reused by the next prop unnoticed.
            std::vector<RE::NiPointer<RE::BSGeometry>> geometries;
            std::vector<Tracked> tracked;
            bool measured{ false };
        };

        void Track(RE::Actor* a_owner, Slot& a_slot, RE::NiAVObject* a_object, std::uint8_t a_source, bool a_logRejected);

        std::array<Slot, NODE_COUNT + ELSEWHERE_COUNT> slots;
        std::array<RE::NiPointer<RE::NiAVObject>, ELSEWHERE_COUNT> elsewhere;
        std::vector<Prop> props;
    };
}
