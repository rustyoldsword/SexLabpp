#pragma once

// Arms in scenes at real heights, whatever build of OStim Anchor Align (OAA) aligns them.
//
// At real heights OAA bends the arms so the hands reach the partner. Two things made them flail (bug #48):
//  1. A frame in which the animation does not write the arm again. OAA, SL Hand Guard and similar mods each turn the
//     arm and each take the pose they find for the animation's, so every one builds on the others' result and the arm
//     runs away. Before() puts the animation's own pose back in such a frame, as if it had been written again.
//  2. OAA picks the elbow side out of 9 fixed angles, anew in every frame, and hops between neighbours. After() eases
//     the elbow and the hand toward OAA's pose. Both are measured against the animation's pose of the same frame, so
//     the animation's own movement is never delayed or damped.
//
// Uses only basic engine types: work\OAA_arm_sim runs this file against OAA's real arm code.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

namespace Integration::ArmSteady
{
    inline constexpr float easeSeconds{ 0.15f };
    // Added to the hand bone's local x after our turn. The animation writes the whole bone, so a mark still in place
    // means the arm was not written since. Far below anything visible, exact in a float next to bone offsets.
    inline constexpr float mark{ 1.0f / 1024.0f };
    // The mark is believed on its own once the animation has been seen writing the hand's offset this often. Until then
    // the body has to stand still as well. If it stays in place this many frames in a row under a moving body, it is no
    // longer believed: an animation that left the hand's offset alone could freeze the arms only that long.
    inline constexpr int proofWrites{ 3 };
    inline constexpr int proofFrames{ 30 };
    // Share of the upper arm. A straighter arm has no elbow side of its own (OAA falls back to "down" at 0.05).
    inline constexpr float minBend{ 0.06f };

    struct Quat
    {
        float w{ 1.0f }, x{ 0.0f }, y{ 0.0f }, z{ 0.0f };
    };

    namespace detail
    {
        inline RE::NiMatrix3 Rotation(const RE::NiPoint3& a_axis, float a_angle)
        {
            const float c = std::cos(a_angle), s = std::sin(a_angle), t = 1.0f - c;
            const float x = a_axis.x, y = a_axis.y, z = a_axis.z;
            const float m[3][3]{ { t * x * x + c, t * x * y - s * z, t * x * z + s * y }, { t * x * y + s * z, t * y * y + c, t * y * z - s * x },
                { t * x * z - s * y, t * y * z + s * x, t * z * z + c } };
            RE::NiMatrix3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) r.entry[i][j] = m[i][j];
            return r;
        }

        inline Quat ToQuat(const RE::NiMatrix3& a_m)
        {
            const auto& e = a_m.entry;
            Quat q{ std::sqrt(std::max(0.0f, 1.0f + e[0][0] + e[1][1] + e[2][2])) * 0.5f, std::sqrt(std::max(0.0f, 1.0f + e[0][0] - e[1][1] - e[2][2])) * 0.5f,
                std::sqrt(std::max(0.0f, 1.0f - e[0][0] + e[1][1] - e[2][2])) * 0.5f, std::sqrt(std::max(0.0f, 1.0f - e[0][0] - e[1][1] + e[2][2])) * 0.5f };
            q.x = std::copysign(q.x, e[2][1] - e[1][2]);
            q.y = std::copysign(q.y, e[0][2] - e[2][0]);
            q.z = std::copysign(q.z, e[1][0] - e[0][1]);
            return q;
        }

        inline RE::NiMatrix3 ToMatrix(const Quat& q)
        {
            const float m[3][3]{ { 1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y - q.z * q.w), 2 * (q.x * q.z + q.y * q.w) },
                { 2 * (q.x * q.y + q.z * q.w), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z - q.x * q.w) },
                { 2 * (q.x * q.z - q.y * q.w), 2 * (q.y * q.z + q.x * q.w), 1 - 2 * (q.x * q.x + q.y * q.y) } };
            RE::NiMatrix3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) r.entry[i][j] = m[i][j];
            return r;
        }

        // a_from moved toward a_to by a_share, the short way round
        inline Quat Ease(const Quat& a_from, const Quat& a_to, float a_share)
        {
            const float side = a_from.w * a_to.w + a_from.x * a_to.x + a_from.y * a_to.y + a_from.z * a_to.z < 0.0f ? -1.0f : 1.0f;
            Quat q{ a_from.w + (side * a_to.w - a_from.w) * a_share, a_from.x + (side * a_to.x - a_from.x) * a_share,
                a_from.y + (side * a_to.y - a_from.y) * a_share, a_from.z + (side * a_to.z - a_from.z) * a_share };
            const float length = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
            if (!(length > 1e-6f)) return a_to;
            return { q.w / length, q.x / length, q.y / length, q.z / length };
        }

        inline float Angle(const Quat& a_q) { return 2.0f * std::acos(std::clamp(std::abs(a_q.w), 0.0f, 1.0f)); }

        inline float WrapPi(float a_angle)
        {
            constexpr float pi{ 3.14159265f };
            while (a_angle > pi) a_angle -= 2.0f * pi;
            while (a_angle < -pi) a_angle += 2.0f * pi;
            return a_angle;
        }

        inline bool Same(const RE::NiMatrix3& a_l, const RE::NiMatrix3& a_r)
        {
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    if (std::abs(a_l.entry[i][j] - a_r.entry[i][j]) > 1e-5f) return false;
            return true;
        }

        inline bool Finite(const RE::NiMatrix3& a_m)
        {
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    if (!std::isfinite(a_m.entry[i][j])) return false;
            return true;
        }

        inline void Refresh(RE::NiAVObject* a_node)
        {
            RE::NiUpdateData data{};
            a_node->Update(data);
        }
    }

    struct Arm
    {
        struct Bone
        {
            RE::NiPointer<RE::NiAVObject> node;
            RE::NiTransform animated;
        };
        std::vector<Bone> bones;  // clavicle, upper arm, forearm, hand first; then the twist and finger bones below
        bool captured{ false };
        bool marked{ false };
        RE::NiPoint3 markedAt{};
        int writes{ 0 };   // times the animation was seen writing the hand's offset over our mark
        int standing{ 0 };  // frames in a row the mark stayed in place under a moving body
        float swivel{ 0.0f };  // elbow side in effect: turn around shoulder -> wrist from the animation's elbow (radians)
        Quat turn{};           // hand in effect: world turn from the animation's hand
        RE::NiPoint3 side{};   // elbow direction in effect, in the space the upper arm hangs in
        bool sideOnly{ false };  // the animated arm was straight: side holds the elbow, swivel starts over from it
        // for the log
        std::uint32_t frames{ 0 };
        std::uint32_t restored{ 0 };
        std::uint32_t doubtful{ 0 };  // mark in place although the body moved: taken as written by the animation
        std::uint32_t eased{ 0 };
        float worstHop{ 0.0f };  // largest change of the wanted elbow side within one frame (radians)
        float lastWanted{ 0.0f };

        RE::NiAVObject* Node(std::size_t a_index) const { return a_index < bones.size() ? bones[a_index].node.get() : nullptr; }

        // a_named: clavicle, upper arm, forearm, hand (all needed); a_below: other skeleton bones under them
        bool Bind(const std::array<RE::NiAVObject*, 4>& a_named, const std::vector<RE::NiAVObject*>& a_below)
        {
            *this = {};
            for (std::size_t i = 0; i < a_named.size(); ++i) {
                if (!a_named[i] || !a_named[i]->parent || (i > 0 && !IsBelow(a_named[i], a_named[i - 1]))) {
                    bones.clear();
                    return false;
                }
                bones.push_back({ RE::NiPointer<RE::NiAVObject>(a_named[i]), {} });
            }
            for (auto* node : a_below) {
                if (node && node->parent) bones.push_back({ RE::NiPointer<RE::NiAVObject>(node), {} });
            }
            return true;
        }

        // Before anything corrects the arm this frame. a_bodyStill: bones no arm mod touches (pelvis, center of mass) are
        // where they were after the last frame. True: the animation had not written the arm, its pose was put back.
        bool Before(bool a_bodyStill)
        {
            if (bones.empty()) return false;
            ++frames;
            const bool inPlace = captured && MarkInPlace();
            if (captured && marked && !inPlace) writes = std::min(writes + 1, proofWrites);
            standing = inPlace && !a_bodyStill ? standing + 1 : 0;
            if (standing > proofFrames) writes = 0;
            const bool believed = a_bodyStill || writes >= proofWrites;
            marked = false;
            if (inPlace && !believed) {
                Node(3)->local.translate = bones[3].animated.translate;  // take our mark off, it must not add up
                ++doubtful;
            }
            if (!inPlace || !believed) {
                for (auto& bone : bones) bone.animated = bone.node->local;
                captured = true;
                return false;
            }
            for (auto& bone : bones) bone.node->local = bone.animated;
            detail::Refresh(Node(0));
            ++restored;
            return true;
        }

        // After the corrections of this frame
        void After(float a_delta)
        {
            if (bones.empty() || !captured) return;
            Steady(a_delta);
            auto* hand = Node(3);
            hand->local.translate.x += mark;
            markedAt = hand->local.translate;
            marked = true;
        }

        // The scene is over (or the 3D is going): the arm is the animation's again, also when that is not writing it now
        void Release()
        {
            if (!bones.empty() && captured && MarkInPlace()) {
                for (auto& bone : bones) bone.node->local = bone.animated;
                detail::Refresh(Node(0));
            }
            marked = false;
            captured = false;
            swivel = 0.0f;
            turn = {};
            sideOnly = false;
            side = {};
        }

    private:
        bool MarkInPlace() const
        {
            const auto& at = Node(3)->local.translate;
            return marked && at.x == markedAt.x && at.y == markedAt.y && at.z == markedAt.z;
        }

        static bool IsBelow(const RE::NiAVObject* a_node, const RE::NiAVObject* a_above)
        {
            for (const RE::NiAVObject* n = a_node->parent; n; n = n->parent)
                if (n == a_above) return true;
            return false;
        }

        // World rotation the animation gives a bone of the arm, seen from where the upper arm hangs now (OAA may lean the spine)
        RE::NiMatrix3 AnimatedWorld(RE::NiAVObject* a_bone) const
        {
            const auto* top = Node(1)->parent;
            RE::NiMatrix3 below = AnimatedLocal(a_bone);
            for (RE::NiAVObject* n = a_bone->parent; n && n != top; n = n->parent) below = AnimatedLocal(n) * below;
            return top->world.rotate * below;
        }

        RE::NiMatrix3 AnimatedLocal(const RE::NiAVObject* a_node) const
        {
            for (const auto& bone : bones)
                if (bone.node.get() == a_node) return bone.animated.rotate;
            return a_node->local.rotate;
        }

        void Steady(float a_delta)
        {
            auto* upper = Node(1);
            auto* lower = Node(2);
            auto* hand = Node(3);
            const bool corrected = !detail::Same(upper->local.rotate, bones[1].animated.rotate) || !detail::Same(lower->local.rotate, bones[2].animated.rotate) ||
                                   !detail::Same(hand->local.rotate, bones[3].animated.rotate);
            if (!corrected && std::abs(swivel) < 0.004f && detail::Angle(turn) < 0.004f) {
                swivel = lastWanted = 0.0f;
                turn = {};
                sideOnly = false;
                side = {};
                return;  // nobody bends this arm: it stays exactly as animated
            }
            const auto shoulder = upper->world.translate;
            const auto elbow = lower->world.translate - shoulder;
            const auto reach = hand->world.translate - shoulder;
            const float length = elbow.Length(), distance = reach.Length();
            if (!(length > 0.5f) || !(distance > 0.5f) || !std::isfinite(length) || !std::isfinite(distance)) return;
            const float share = a_delta > 0.0f ? 1.0f - std::exp(-a_delta / easeSeconds) : 0.0f;

            const auto handAnimated = AnimatedWorld(hand);
            const auto handWanted = detail::ToQuat(hand->world.rotate * handAnimated.Transpose());
            const auto axis = reach * (1.0f / distance);
            // the elbow where the animation has it, seen from the shoulder
            const auto elbowAnimated = AnimatedWorld(upper) * (upper->world.rotate.Transpose() * elbow);
            const auto now = elbow - axis * elbow.Dot(axis);
            const auto before = elbowAnimated - axis * elbowAnimated.Dot(axis);
            const auto around = [&](const RE::NiPoint3& a_from, const RE::NiPoint3& a_to) { return std::atan2(axis.Dot(a_from.Cross(a_to)), a_from.Dot(a_to)); };
            const auto hang = upper->parent->world.rotate;
            if (now.Length() > minBend * length) {
                float correction = 0.0f;
                auto held = hang * side;
                held = held - axis * held.Dot(axis);
                if (before.Length() > minBend * length) {
                    const float wanted = around(before, now);
                    if (sideOnly && held.Length() > 0.01f) {
                        swivel = around(before, held);  // go on from where the elbow is, not from the old angle
                        lastWanted = wanted;
                    }
                    sideOnly = false;
                    worstHop = std::max(worstHop, std::abs(detail::WrapPi(wanted - lastWanted)));
                    lastWanted = wanted;
                    swivel = detail::WrapPi(swivel + detail::WrapPi(wanted - swivel) * share);
                    correction = detail::WrapPi(swivel - wanted);
                } else {
                    // The animated arm is straight and gives no direction to measure from: ease from the last one
                    if (!sideOnly && !(held.Length() > 0.01f)) held = now;
                    sideOnly = true;
                    correction = around(now, held) * (1.0f - share);
                }
                const auto local = hang.Transpose() * (detail::Rotation(axis, correction) * upper->world.rotate);
                if (detail::Finite(local)) {
                    upper->local.rotate = local;  // around shoulder -> wrist: the wrist stays where it was put
                    detail::Refresh(upper);
                    const auto out = detail::Rotation(axis, correction) * now;
                    side = hang.Transpose() * (out * (1.0f / out.Length()));
                }
            }
            turn = detail::Ease(turn, handWanted, share);
            const auto local = hand->parent->world.rotate.Transpose() * (detail::ToMatrix(turn) * handAnimated);
            if (detail::Finite(local)) {
                hand->local.rotate = local;
                detail::Refresh(hand);
            }
            ++eased;
        }
    };

    // Which bones below the arm belong to its animated pose: the skeleton's own ("NPC L Finger20 [LF20]"), not weapons,
    // shields or anything else hung on the hand
    inline bool IsSkeletonBone(std::string_view a_name) { return a_name.starts_with("NPC "); }
}
