// Standalone behaviour test of src/Thread/Interaction/NiSurface/OpeningMath.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 OpeningMathTest
#include "../src/Thread/Interaction/NiSurface/OpeningMath.h"

#include <cstdio>
#include <limits>
#include <string>

using namespace Thread::Interaction::NiSurface::OpeningMath;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    float Run(float a_from, float a_target, float a_seconds, int a_fps)
    {
        for (int i = 0; i < static_cast<int>(a_seconds * a_fps); ++i) a_from = Approach(a_from, a_target, 1.0f / a_fps);
        return a_from;
    }
}

int main()
{
    // What she sees is the skin, not the bone. Side walls measured on the installed meshes (rest half-gap, shift per unit of
    // bone travel): 3BA 0.20 + 0.225, UBE 0.09 + 0.150, 3BA anus 0.04 + 0.130, UBE anus 0.02 + 0.125.
    struct Mesh { bool vagina, ube; float rest, shift; };
    for (const auto& mesh : { Mesh{ true, false, 0.20f, 0.225f }, Mesh{ true, true, 0.09f, 0.150f }, Mesh{ false, false, 0.04f, 0.130f }, Mesh{ false, true, 0.02f, 0.125f } }) {
        const auto wall = [&](float a_radius) { return mesh.rest + mesh.shift * TargetTravel(a_radius, GetGape(mesh.vagina, mesh.ube)); };
        const auto label = std::string(mesh.vagina ? "vagina" : "anus") + (mesh.ube ? "_ube" : "_3ba");
        Expect((label + "_wall_reaches_a_thin_prop").c_str(), wall(1.0f) > 0.95f && wall(1.0f) < 1.3f);
        Expect((label + "_wall_near_a_leito_double_dildo").c_str(), wall(1.47f) > 1.47f * 0.85f);
        // past this the mesh folds (10% of the moving skin turned over)
        Expect((label + "_never_folds").c_str(), TargetTravel(6.0f, GetGape(mesh.vagina, mesh.ube)) <= (mesh.vagina ? (mesh.ube ? 8.0f : 6.0f) : 10.0f));
    }
    Expect("thicker_opens_wider", TargetTravel(1.2f, GetGape(true, false)) > TargetTravel(0.8f, GetGape(true, false)));
    Expect("owner_scale", TargetTravel(1.0f, GetGape(true, false), 0.5f) == TargetTravel(1.0f, GetGape(true, false)) * 0.5f);
    Expect("owner_scale_goes_past_the_limit", TargetTravel(6.0f, GetGape(true, false), 1.5f) > TargetTravel(6.0f, GetGape(true, false)));
    Expect("bad_scale_is_safe", TargetTravel(1.0f, GetGape(true, false), -3.0f) == 0.0f);
    Expect("bad_radius_stays_closed", TargetTravel(std::numeric_limits<float>::quiet_NaN(), GetGape(true, false)) == 0.0f && TargetTravel(-1.0f, GetGape(true, false)) == 0.0f);

    Expect("opens", Run(0.0f, 2.0f, 0.5f, 60) > 1.95f);
    Expect("closes_to_exact_zero", Run(2.0f, 0.0f, 2.0f, 60) == 0.0f);
    Expect("same_speed_at_any_fps", std::abs(Run(0.0f, 2.0f, 0.1f, 30) - Run(0.0f, 2.0f, 0.1f, 120)) < 0.02f);
    Expect("pause_changes_nothing", Approach(1.0f, 2.0f, 0.0f) == 1.0f);

    // nothing else writes the bone: 100 frames must not add up
    {
        Tracker tracker;
        std::array<float, 3> bone{ 1.0f, 2.0f, 3.0f };
        for (int i = 0; i < 100; ++i) bone = tracker.Apply(bone, { 0.5f, 0.0f, 0.0f });
        Expect("no_pile_up_when_bone_is_ours", bone[0] == 1.5f);
        bone = tracker.Apply(bone, { 0.0f, 0.0f, 0.0f });
        Expect("returns_to_rest", bone == std::array<float, 3>{ 1.0f, 2.0f, 3.0f });
    }
    // the animation writes the bone every frame: its motion is kept
    {
        Tracker tracker;
        tracker.Apply({ 1.0f, 0.0f, 0.0f }, { 0.5f, 0.0f, 0.0f });
        const auto bone = tracker.Apply({ 1.2f, 0.0f, 0.0f }, { 0.5f, 0.0f, 0.0f });
        Expect("follows_animation", std::abs(bone[0] - 1.7f) < 1e-5f);
    }

    // The rim sticks to the moving prop. Depth grows as the prop goes in; positive shift = rim drawn inwards.
    {
        const auto stroke = [](int a_fps, float a_seconds, float a_speed) {
            Grip grip;
            float shift = 0.0f;
            for (int i = 0; i <= static_cast<int>(a_seconds * a_fps); ++i) shift = grip.Follow(true, a_speed * i / a_fps, 1.0f / a_fps);
            return shift;
        };
        Expect("grip_in_pulls_in", stroke(60, 0.4f, 15.0f) > 0.25f);
        Expect("grip_out_pulls_out", stroke(60, 0.4f, -15.0f) < -0.25f);
        Expect("grip_faster_pulls_more", stroke(60, 0.4f, 20.0f) > stroke(60, 0.4f, 8.0f) * 1.5f);
        Expect("grip_limited", stroke(60, 1.0f, 100.0f) <= Grip::LIMIT);
        Expect("grip_same_at_any_fps", std::abs(stroke(30, 0.4f, 12.0f) - stroke(120, 0.4f, 12.0f)) < 0.05f);

        // a real thrust: 6 units deep, once a second. The rim must visibly travel both ways, without a drift.
        Grip grip;
        float low = 0.0f, high = 0.0f;
        for (int i = 0; i < 600; ++i) {
            const auto shift = grip.Follow(true, 3.0f * std::sin(6.2832f * i / 60), 1.0f / 60);
            if (i > 120) low = std::min(low, shift), high = std::max(high, shift);
        }
        Expect("grip_thrust_moves_both_ways", high > 0.3f && low < -0.3f && std::abs(high + low) < 0.1f);

        Grip rest;
        rest.Follow(true, 0.0f, 1.0f / 60);
        for (int i = 1; i <= 20; ++i) rest.Follow(true, i * 0.3f, 1.0f / 60);
        float still = 1.0f;
        for (int i = 0; i < 60; ++i) still = rest.Follow(true, 6.0f, 1.0f / 60);
        Expect("grip_lets_go_when_the_prop_stops", std::abs(still) < 0.01f);

        Grip jump;
        jump.Follow(true, 0.0f, 1.0f / 60);
        Expect("grip_ignores_a_stage_change", jump.Follow(true, 12.0f, 1.0f / 60) == 0.0f);
        Grip again;
        again.Follow(true, 0.0f, 1.0f / 60);
        again.Follow(false, 0.0f, 1.0f / 60);
        Expect("grip_entry_is_not_a_stroke", again.Follow(true, 2.0f, 1.0f / 60) == 0.0f);
        Expect("grip_pause_and_bad_input", again.Follow(true, 2.0f, 0.0f) == 0.0f && again.Follow(true, std::numeric_limits<float>::quiet_NaN(), 1.0f / 60) == 0.0f);
    }

    // another mod puts the bone back every frame: the log must say so
    {
        Tracker tracker;
        Report ours, theirs;
        std::array<float, 3> bone{};
        int reports = 0;
        for (int i = 0; i < 120; ++i) {
            reports += ours.Add(tracker.Overwritten(bone), 2.0f, 0.5f + i * 0.01f, 1.0f / 60);
            bone = tracker.Apply(bone, { 2.0f, 0.0f, 0.0f });
        }
        tracker = {};
        for (int i = 0; i < 120; ++i) {
            bone = {};
            theirs.Add(tracker.Overwritten(bone), 2.0f, 0.5f, 1.0f / 60);
            tracker.Apply(bone, { 2.0f, 0.0f, 0.0f });
        }
        Expect("report_ours_survives", ours.overwritten == 0 && ours.frames == 120);
        Expect("report_sees_overwriting", theirs.overwritten == 119);
        Expect("report_once_after_a_second", reports == 1);
        Expect("report_skin_growth", ours.skinClosed == 0.5f && ours.skinWidest > 1.6f && theirs.skinWidest == 0.5f);
    }

    std::printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
