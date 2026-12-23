// Standalone behaviour test of src/Integration/ArmSteady.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 ArmSteadyTest
// The same header runs against OStim Anchor Align's real arm code and real clips in work\OAA_arm_sim.
#include "ReMathStub.h"

#include "../src/Integration/ArmSteady.h"

#include <cstdio>
#include <memory>

using namespace Integration::ArmSteady;
using namespace RE;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    constexpr float frame = 1.0f / 60.0f;

    // spine -> clavicle -> upper arm -> forearm -> hand -> finger, bent at the elbow
    struct Rig
    {
        std::vector<std::unique_ptr<NiAVObject>> nodes;
        NiAVObject *spine, *clavicle, *upper, *lower, *hand, *finger, *weapon;

        NiAVObject* Add(const char* a_name, NiAVObject* a_parent, NiPoint3 a_at, NiMatrix3 a_turn = {})
        {
            nodes.push_back(std::make_unique<NiAVObject>());
            auto* n = nodes.back().get();
            n->name = a_name;
            n->parent = a_parent;
            n->local.translate = a_at;
            n->local.rotate = a_turn;
            if (a_parent) a_parent->children.push_back(n);
            return n;
        }

        Rig()
        {
            spine = Add("NPC Spine2 [Spn2]", nullptr, { 0, 0, 90 });
            clavicle = Add("NPC L Clavicle [LClv]", spine, { -3, 0, 10 });
            upper = Add("NPC L UpperArm [LUar]", clavicle, { -10, 0, 0 }, detail::Rotation({ 1, 0, 0 }, 0.4f));
            lower = Add("NPC L Forearm [LLar]", upper, { 0, 2, -18 }, detail::Rotation({ 1, 0, 0 }, 1.1f));
            hand = Add("NPC L Hand [LHnd]", lower, { 0, 0, -16 }, detail::Rotation({ 0, 0, 1 }, 0.2f));
            finger = Add("NPC L Finger20 [LF20]", hand, { 0, 0, -8 });
            weapon = Add("SHIELD", hand, { 1, 0, 0 });
            Update();
        }
        void Update()
        {
            NiUpdateData d;
            spine->Update(d);
        }
        // what the animation writes in a frame in which it writes the arm
        void Animate(float a_time)
        {
            clavicle->local.rotate = {};
            clavicle->local.translate = { -3, 0, 10 };
            upper->local.translate = { -10, 0, 0 };
            upper->local.rotate = detail::Rotation({ 1, 0, 0 }, 0.4f + 0.2f * std::sin(a_time * 4.0f));
            lower->local.translate = { 0, 2, -18 };
            lower->local.rotate = detail::Rotation({ 1, 0, 0 }, 1.1f);
            hand->local.translate = { 0, 0, -16 };
            hand->local.rotate = detail::Rotation({ 0, 0, 1 }, 0.2f);
            finger->local.rotate = {};
            Update();
        }
        Arm Bound()
        {
            Arm arm;
            arm.Bind({ clavicle, upper, lower, hand }, { finger });
            return arm;
        }
        // another mod turns the elbow around shoulder -> wrist (the wrist stays)
        void SwingElbow(float a_angle)
        {
            const auto axis = (hand->world.translate - upper->world.translate) * (1.0f / (hand->world.translate - upper->world.translate).Length());
            const auto handWorld = hand->world.rotate;
            upper->local.rotate = upper->parent->world.rotate.Transpose() * (detail::Rotation(axis, a_angle) * upper->world.rotate);
            Update();
            hand->local.rotate = lower->world.rotate.Transpose() * handWorld;
            Update();
        }
    };

    float Distance(const NiPoint3& a, const NiPoint3& b) { return (a - b).Length(); }
}

int main()
{
    // An arm nobody corrects stays exactly as animated, frame after frame
    {
        Rig rig;
        auto arm = rig.Bound();
        bool same = true;
        for (int f = 0; f < 120; ++f) {
            rig.Animate(f * frame);
            const auto upper = rig.upper->local.rotate, hand = rig.hand->local.rotate;
            const auto elbow = rig.lower->world.translate;
            arm.Before(false);
            arm.After(frame);
            same = same && detail::Same(upper, rig.upper->local.rotate) && detail::Same(hand, rig.hand->local.rotate) && Distance(elbow, rig.lower->world.translate) < 1e-4f;
        }
        Expect("uncorrected_arm_untouched", same && arm.restored == 0 && arm.eased == 0);
    }

    // The animation skips the arm in 9 of 10 frames and another mod turns what it finds: without us the turns add up
    {
        Rig bare, kept;
        auto arm = kept.Bound();
        const auto push = detail::Rotation({ 0, 1, 0 }, 0.07f);
        float drift = 0.0f, driftKept = 0.0f;
        Rig clean;
        for (int f = 0; f < 60; ++f) {
            const bool written = f % 10 == 0;
            if (written) bare.Animate(f * frame), kept.Animate(f * frame), clean.Animate(f * frame);
            arm.Before(!written);
            for (auto* rig : { &bare, &kept }) {
                rig->upper->local.rotate = rig->upper->local.rotate * push;
                rig->Update();
            }
            arm.After(frame);
            drift = std::max(drift, Distance(bare.hand->world.translate, clean.hand->world.translate));
            driftKept = std::max(driftKept, Distance(kept.hand->world.translate, clean.hand->world.translate));
        }
        Expect("without_us_turns_add_up", drift > 10.0f);
        Expect("skipped_frames_start_from_the_animation", driftKept < 3.0f && arm.restored == 54);
    }

    // A frame whose pose was put back equals the animation's, other mods' leftovers on fingers and clavicle included
    {
        Rig rig;
        auto arm = rig.Bound();
        rig.Animate(0.3f);
        const auto clavicle = rig.clavicle->local.rotate, finger = rig.finger->local.rotate;
        const auto wrist = rig.hand->world.translate;
        const auto at = rig.hand->local.translate;
        arm.Before(false);
        arm.After(frame);
        rig.clavicle->local.rotate = detail::Rotation({ 0, 0, 1 }, 0.3f);
        rig.finger->local.rotate = detail::Rotation({ 1, 0, 0 }, 0.3f);
        rig.Update();
        const bool restored = arm.Before(true);
        Expect("put_back_covers_the_whole_arm", restored && detail::Same(rig.clavicle->local.rotate, clavicle) && detail::Same(rig.finger->local.rotate, finger) &&
                                                     Distance(rig.hand->world.translate, wrist) < 1e-3f && Distance(rig.hand->local.translate, at) < 1e-6f);
    }

    // Safety: the mark is still there, but the body moved. The animation did run, so its arm must not be frozen
    {
        Rig rig;
        auto arm = rig.Bound();
        rig.Animate(0.0f);
        arm.Before(false);
        arm.After(frame);
        rig.upper->local.rotate = detail::Rotation({ 1, 0, 0 }, 0.9f);  // new pose, but the hand's offset was not rewritten
        rig.Update();
        const auto pose = rig.upper->local.rotate;
        const bool restored = arm.Before(false);
        Expect("moving_body_never_freezes_the_arm", !restored && detail::Same(rig.upper->local.rotate, pose));
        arm.After(frame);
        // ... and the mark does not pile up on the bone
        for (int f = 0; f < 1000; ++f) arm.Before(false), arm.After(frame);
        Expect("mark_does_not_pile_up", std::abs(rig.hand->local.translate.x) < 0.01f);
    }

    // Once the animation has been seen writing the hand's offset, a mark in place means "not written", whatever the body
    // does: the bent arm is not taken for the animation's, so our own turn is never added twice
    {
        Rig rig;
        auto arm = rig.Bound();
        NiPoint3 last{};
        float hop = 0.0f;
        for (int f = 0; f < 200; ++f) {
            const bool written = f < 60 || f % 10 == 0;
            if (written) rig.Animate(0.0f);
            arm.Before(false);  // the body moves in every frame
            rig.SwingElbow(0.8f);
            arm.After(frame);
            if (f > 60) hop = std::max(hop, Distance(rig.lower->world.translate, last));
            last = rig.lower->world.translate;
        }
        Expect("turn_is_not_added_twice", hop < 0.1f && arm.restored > 100 && arm.doubtful == 0);
    }

    // ... but not for ever: if arms stay "not written" for long while the body moves, the animation is believed again
    {
        Rig rig;
        auto arm = rig.Bound();
        for (int f = 0; f < 10; ++f) rig.Animate(0.0f), arm.Before(false), arm.After(frame);
        // from here on the arm turns, but nothing writes the hand's offset any more
        int frozen = 0;
        for (int f = 0; f < 200; ++f) {
            const auto pose = detail::Rotation({ 1, 0, 0 }, 0.4f + 0.01f * f);
            rig.upper->local.rotate = pose;
            rig.Update();
            arm.Before(false);
            frozen += !detail::Same(rig.upper->local.rotate, pose);
            arm.After(frame);
        }
        Expect("arms_cannot_stay_frozen", frozen <= 30 && arm.doubtful > 100);
    }

    // The arm swings through straight, where it has no elbow side, while OAA keeps it bent: no snap on the way
    {
        Rig rig;
        auto arm = rig.Bound();
        NiPoint3 last{}, lastRaw{};
        float hop = 0.0f, hopRaw = 0.0f;
        for (int f = 0; f < 240; ++f) {
            rig.Animate(0.0f);
            rig.lower->local.translate = { 0, 0, -18 };
            rig.lower->local.rotate = detail::Rotation({ 1, 0, 0 }, 0.5f * std::cos(f * 0.05f));
            rig.Update();
            arm.Before(false);
            // OAA: the elbow always out to the same side of the body
            const auto S = rig.upper->world.translate, W = rig.hand->world.translate + NiPoint3{ 0, 0, 6 };
            const auto u = (W - S) * (1.0f / (W - S).Length());
            const float d = (W - S).Length(), a = 18.0f, b = 16.0f;
            const float c = std::clamp((a * a + d * d - b * b) / (2 * a * d), -1.0f, 1.0f);
            NiPoint3 side{ -1, 0, 0 };
            side = side - u * side.Dot(u);
            side = side * (1.0f / side.Length());
            const auto E = S + (u * c + side * std::sqrt(1 - c * c)) * a;
            const auto turnTo = [&](NiAVObject* n, NiPoint3 from, NiPoint3 to) {
                from = from * (1.0f / from.Length());
                to = to * (1.0f / to.Length());
                auto axis = from.Cross(to);
                const float s = axis.Length();
                if (s < 1e-6f) return;
                n->local.rotate = n->parent->world.rotate.Transpose() * (detail::Rotation(axis * (1.0f / s), std::atan2(s, from.Dot(to))) * n->world.rotate);
                rig.Update();
            };
            turnTo(rig.upper, rig.lower->world.translate - S, E - S);
            turnTo(rig.lower, rig.hand->world.translate - rig.lower->world.translate, W - rig.lower->world.translate);
            const auto raw = rig.lower->world.translate;
            arm.After(frame);
            const auto elbow = rig.lower->world.translate;
            if (f > 60) hop = std::max(hop, Distance(elbow, last)), hopRaw = std::max(hopRaw, Distance(raw, lastRaw));
            last = elbow;
            lastRaw = raw;
        }
        std::printf("     straight arm: elbow %.2f per frame, OAA alone %.2f\n", hop, hopRaw);
        Expect("no_snap_through_a_straight_arm", hop < 1.5f);
    }

    // OAA hops between two elbow sides 15 degrees apart: the elbow glides, the wrist stays where OAA put it
    {
        Rig rig;
        auto arm = rig.Bound();
        NiPoint3 last{}, lastRaw{};
        float hop = 0.0f, hopRaw = 0.0f, wristOff = 0.0f;
        for (int f = 0; f < 240; ++f) {
            rig.Animate(0.0f);
            arm.Before(false);
            rig.SwingElbow((f / 7) % 2 ? 0.52f : 0.26f);
            const auto raw = rig.lower->world.translate, wrist = rig.hand->world.translate;
            arm.After(frame);
            const auto elbow = rig.lower->world.translate;
            wristOff = std::max(wristOff, Distance(wrist, rig.hand->world.translate));
            if (f > 60) hop = std::max(hop, Distance(elbow, last)), hopRaw = std::max(hopRaw, Distance(raw, lastRaw));
            last = elbow;
            lastRaw = raw;
        }
        Expect("raw_elbow_hops", hopRaw > 1.5f);
        Expect("elbow_glides", hop < 0.25f * hopRaw);
        Expect("wrist_stays_on_target", wristOff < 0.01f);
    }

    // A lasting correction is reached, not weakened
    {
        Rig rig;
        auto arm = rig.Bound();
        NiPoint3 raw{};
        for (int f = 0; f < 120; ++f) {
            rig.Animate(0.0f);
            arm.Before(false);
            rig.SwingElbow(0.8f);
            raw = rig.lower->world.translate;
            arm.After(frame);
        }
        Expect("steady_correction_is_reached", Distance(raw, rig.lower->world.translate) < 0.05f);
        // the other mod lets go: eases back, then is left alone again
        for (int f = 0; f < 120; ++f) {
            rig.Animate(0.0f);
            raw = rig.lower->world.translate;
            arm.Before(false);
            arm.After(frame);
        }
        Expect("eases_back_to_the_animation", Distance(raw, rig.lower->world.translate) < 0.05f && arm.swivel == 0.0f);
    }

    // The animation's own fast movement is not damped by a constant correction
    {
        Rig rig, plain;
        auto arm = rig.Bound();
        float worst = 0.0f;
        for (int f = 0; f < 240; ++f) {
            rig.Animate(f * frame * 3.0f);
            plain.Animate(f * frame * 3.0f);
            arm.Before(false);
            rig.SwingElbow(0.4f);
            plain.SwingElbow(0.4f);
            arm.After(frame);
            if (f > 90) worst = std::max(worst, Distance(rig.lower->world.translate, plain.lower->world.translate));
        }
        Expect("animation_movement_not_delayed", worst < 0.1f);
    }

    // Paused game: no time passes, nothing moves
    {
        Rig rig;
        auto arm = rig.Bound();
        for (int f = 0; f < 30; ++f) {
            rig.Animate(0.0f);
            arm.Before(false);
            rig.SwingElbow(0.5f);
            arm.After(frame);
        }
        const auto elbow = rig.lower->world.translate;
        float moved = 0.0f;
        for (int f = 0; f < 200; ++f) {
            arm.Before(true);
            rig.SwingElbow(0.5f);
            arm.After(0.0f);
            moved = std::max(moved, Distance(elbow, rig.lower->world.translate));
        }
        Expect("nothing_moves_while_paused", moved < 0.01f);
    }

    // Broken input never reaches the skeleton
    {
        Rig rig;
        auto arm = rig.Bound();
        rig.Animate(0.0f);
        arm.Before(false);
        const float nan = std::nanf("");
        rig.upper->world.translate = { nan, nan, nan };
        rig.upper->local.rotate = detail::Rotation({ 1, 0, 0 }, 1.0f);
        arm.After(frame);
        Expect("nan_is_not_written", detail::Finite(rig.upper->local.rotate) && detail::Finite(rig.hand->local.rotate) && std::isfinite(arm.swivel));
    }

    // Release gives the hand its own offset back; bones outside the skeleton are not ours
    {
        Rig rig;
        auto arm = rig.Bound();
        rig.Animate(0.0f);
        const auto at = rig.hand->local.translate;
        arm.Before(false);
        arm.After(frame);
        arm.Release();
        Expect("release_removes_the_mark", rig.hand->local.translate.x == at.x && !arm.marked);
        // let go while the animation is not writing: the arm goes back to the animation's pose, not left bent
        rig.Animate(0.0f);
        const auto elbow = rig.lower->world.translate;
        arm.Before(false);
        rig.SwingElbow(0.8f);
        for (int f = 0; f < 60; ++f) arm.After(frame), arm.Before(true), rig.SwingElbow(0.8f);
        arm.After(frame);
        const bool bent = Distance(elbow, rig.lower->world.translate) > 1.0f;
        arm.Release();
        Expect("release_unbends_the_arm", bent && Distance(elbow, rig.lower->world.translate) < 1e-3f);
        Expect("only_skeleton_bones", IsSkeletonBone("NPC L Finger20 [LF20]") && !IsSkeletonBone("SHIELD") && !IsSkeletonBone("WEAPON"));
        Arm broken;
        Expect("incomplete_arm_is_left_alone", !broken.Bind({ rig.clavicle, rig.upper, nullptr, rig.hand }, {}) && !broken.Before(true));
        broken.After(frame);
    }

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
