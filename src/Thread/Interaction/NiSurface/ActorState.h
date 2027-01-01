#pragma once

#include "ActorGeometry.h"
#include "OpeningDriver.h"
#include "Registry/Define/Sex.h"
#include "Registry/Util/RayCast/ObjectBound.h"

namespace Thread::Interaction::NiSurface
{
    /// Rotate a node so its reference segment points toward the target, subject to the maximum adjustment.
    bool RotateNode(RE::NiPointer<RE::NiNode> a_node, const GeometryMath::Segment& a_segment, const RE::NiPoint3& a_target, float a_maxAngle);

    struct Interaction
    {
        enum class Action
        {
            None = 0,
            Vaginal,
            Anal,
            Oral,
            Grinding,
            Deepthroat,
            Skullfuck,
            LickingShaft,
            FootJob,
            HandJob,
            Kissing,
            Facial,
            AnimObjFace,
            ToeSucking,

            Total,
        };

        Interaction(RE::ActorPtr a_partner, Action a_action, float a_distance, RE::NiPoint3 a_motion, float a_motionScale = 1.0f, std::uint8_t a_motionSource = 0) :
          partner(a_partner), action(a_action), distance(a_distance), motion(a_motion), motionScale(a_motionScale), motionSource(a_motionSource) {}

        RE::ActorPtr partner{ 0 };
        Action action{ Action::None };
        float distance{ 0.0f };
        // Relative contact position. Shaft sliding stores its normalized position in x.
        RE::NiPoint3 motion{};
        // Converts normalized motion to world units without making scale changes motion themselves.
        float motionScale{ 1.0f };
        // Distinguishes interchangeable tracked nodes so switching nodes resets rather than spikes velocity.
        std::uint8_t motionSource{ 0 };
        // Smoothed non-negative interaction-relative speed.
        float velocity{ 0.0f };
        // Dwemer: made by a held prop, not by the partner's genitals (see Interaction.cpp IsSilentPropHolder)
        bool prop{ false };

        bool operator==(const Interaction& a_rhs) const { return a_rhs.partner == partner && a_rhs.action == action; }
        bool operator<(const Interaction& a_rhs) const
        {
            const auto cmp = partner->GetFormID() <=> a_rhs.partner->GetFormID();
            return cmp == 0 ? action < a_rhs.action : cmp < 0;
        }
    };

    struct ActorState
    {
        struct MotionState
        {
            // Low-pass filtered relative contact position retained across brief detection gaps.
            RE::NiPoint3 position{};
            float scale{ 1.0f };
            float velocity{ 0.0f };
            float elapsed{ 0.0f };
        };

        struct Frame
        {
            explicit Frame(ActorState& a_state);

            bool DetectShaftHead(const Frame& a_partner, const Geometry::Shaft& a_shaft);
            bool DetectShaftCrotch(const Frame& a_partner, const Geometry::Shaft& a_shaft);
            bool DetectShaftHand(const Frame& a_partner, const Geometry::Shaft& a_shaft);
            bool DetectShaftFoot(const Frame& a_partner, const Geometry::Shaft& a_shaft);
            bool DetectPropCrotch(const Frame& a_partner);
            bool DetectVaginalOral(const Frame& a_partner);
            bool DetectVaginalContact(const Frame& a_partner);
            bool DetectVaginalLimb(const Frame& a_partner);
            bool DetectKissing(const Frame& a_partner);
            bool DetectToeSucking(const Frame& a_partner);
            bool DetectAnimObjectFace(const Frame& a_partner);

            std::optional<RE::NiPoint3> GetMouthCenter() const;
            std::optional<RE::NiPoint3> GetThroatPoint() const;

            ActorState& state;
            ObjectBound headBounds;
            std::optional<OpeningShape> mouthOpening;
            std::optional<OpeningShape> vaginalOpening;
            std::optional<OpeningShape> analOpening;
            std::vector<Interaction> interactions{};
            // Dwemer: thickest prop inside each opening this frame, 0 = none
            float vaginalPropRadius{ 0.0f };
            float analPropRadius{ 0.0f };
            // ...and how far along the canal its inner end is, from the deep bone; only the change matters
            float vaginalPropDepth{ 0.0f };
            float analPropDepth{ 0.0f };

            bool operator==(const Frame& a_rhs) const { return state == a_rhs.state; }
        };

        ActorState(RE::Actor* a_owner, Registry::Sex a_sex) :
          actor(a_owner), root(a_owner->Get3D()), geometry(a_owner), sex(a_sex) {}

        void ResetGeometry(RE::NiAVObject* a_root);
        void DriveOpenings(const Frame& a_frame, float a_delta);

        RE::ActorPtr actor;
        // Retain the root both for identity checks and until cached geometry has been released.
        RE::NiPointer<RE::NiAVObject> root;
        Geometry::ActorGeometry geometry;
        stl::enumeration<Registry::Sex> sex;
        std::set<Interaction> interactions{};
        std::unique_ptr<OpeningDriver> openings;  // Dwemer: created by the first prop
        std::map<std::tuple<RE::FormID, Interaction::Action, std::uint8_t>, MotionState> motionStates{};

        bool operator==(const ActorState& a_rhs) const { return actor == a_rhs.actor; }
    };

}  // namespace Thread::Interaction::NiSurface
