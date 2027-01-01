// Standalone behaviour test of src/Thread/Interaction/NiSurface/PropProfile.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 PropProfileTest
// With arguments it reads vertex dumps ("x y z" per line) of real props and prints what the detector makes of them.
#include "../src/Thread/Interaction/NiSurface/PropProfile.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace Thread::Interaction::NiSurface::Prop;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    // Tube along Z from 0 to a_length, bent sideways by a_bend at the end, closed at both ends unless told otherwise
    std::vector<Vec> Tube(float a_length, float a_radius, float a_bend = 0.0f, int a_rings = 20, bool a_bottom = true, bool a_top = true)
    {
        std::vector<Vec> points;
        if (a_bottom) points.push_back({ 0, 0, 0 });
        if (a_top) points.push_back({ a_bend, 0, a_length });
        for (int i = 0; i < a_rings; ++i) {
            const auto f = static_cast<float>(i) / (a_rings - 1);
            for (int k = 0; k < 12; ++k) {
                const auto a = 6.2831853f * k / 12;
                points.push_back({ a_radius * std::cos(a) + a_bend * f * f, a_radius * std::sin(a), a_length * f });
            }
        }
        return points;
    }

    bool Near(const Vec& a_lhs, const Vec& a_rhs, float a_tolerance) { return (a_lhs - a_rhs).Length() <= a_tolerance; }
}

int main(int a_argc, char** a_argv)
{
    if (a_argc > 1) {
        for (int i = 1; i < a_argc; ++i) {
            std::ifstream file(a_argv[i]);
            std::vector<Vec> points;
            for (Vec v; file >> v.x >> v.y >> v.z;) points.push_back(v);
            const auto stem = std::filesystem::path(a_argv[i]).stem().string();   // <file>__<mesh name>
            const auto split = stem.find("__");
            const auto profile = IsExcludedName(split == std::string::npos ? stem : stem.substr(split + 2)) ? std::nullopt : BuildProfile(points);
            if (profile) {
                std::printf("PROP  %-52s length %5.1f radius %4.2f sections %zu\n", a_argv[i], profile->length, profile->radius, profile->sections.size());
            } else {
                std::printf("  -   %-52s (%zu vertices)\n", a_argv[i], points.size());
            }
        }
        return 0;
    }

    const auto dildo = BuildProfile(Tube(24.0f, 2.0f));
    Expect("tube_is_a_prop", dildo.has_value());
    Expect("tube_size", dildo && std::abs(dildo->length - 24.0f) < 0.1f && std::abs(dildo->radius - 2.0f) < 0.1f);
    if (dildo) {
        const bool up = dildo->back.z > dildo->front.z;
        const auto& top = up ? dildo->back : dildo->front;
        const auto& bottom = up ? dildo->front : dildo->back;
        Expect("tube_ends_on_centerline", Near(top, { 0, 0, 24 }, 0.1f) && Near(bottom, { 0, 0, 0 }, 0.1f));
    }

    const auto bent = BuildProfile(Tube(24.0f, 2.0f, 9.0f));
    Expect("bent_tube_is_a_prop", bent.has_value());
    if (bent) {
        float deviation = 0.0f;
        for (const auto& section : bent->sections) {
            const auto f = section.center.z / 24.0f;
            deviation = std::max(deviation, std::abs(section.center.x - 9.0f * f * f));
        }
        Expect("bent_tube_centerline_follows_bend", deviation < 1.0f);
    }

    // vertices only at both ends, as in low-poly meshes
    Expect("low_poly_two_rings_is_a_prop", BuildProfile(Tube(20.0f, 1.5f, 0.0f, 2)).has_value());

    Expect("ball_rejected", !BuildProfile(Tube(8.5f, 4.2f)));
    Expect("bench_rejected", !BuildProfile(Tube(120.0f, 5.0f)));
    Expect("table_rejected", !BuildProfile(Tube(60.0f, 15.0f)));
    Expect("rope_rejected", !BuildProfile(Tube(20.0f, 0.1f)));
    Expect("ring_piece_rejected", !BuildProfile(Tube(3.0f, 0.5f)));
    Expect("too_few_vertices_rejected", !BuildProfile(std::vector<Vec>(4)));
    Expect("degenerate_points_rejected", !BuildProfile(std::vector<Vec>(100, Vec{ 1, 2, 3 })));

    // a cuff or collar is an open tube; a cup is open on one side only and can go in with the other
    Expect("open_tube_rejected", !BuildProfile(Tube(12.0f, 2.0f, 0.0f, 20, false, false)));
    const auto cup = BuildProfile(Tube(12.0f, 2.0f, 0.0f, 20, true, false));
    Expect("cup_has_one_closed_end", cup && cup->frontClosed != cup->backClosed);
    Expect("dildo_has_two_closed_ends", dildo && dildo->frontClosed && dildo->backClosed);

    Expect("restraint_names_excluded", IsExcludedName("RCWL001") && IsExcludedName("CuffAL:10") && IsExcludedName("Chain:2") && IsExcludedName("L1_GooBase09"));
    Expect("dildo_names_kept", !IsExcludedName("Shaft001") && !IsExcludedName("dong") && !IsExcludedName("Dicku001") && !IsExcludedName("double_dildo") &&
                                   !IsExcludedName("CD1 Body") && !IsExcludedName("FrostAtronach03") && !IsExcludedName("rock and stones") && !IsExcludedName("penis002"));

    // the animation scales the node: a 2 m prop shrunk to dildo size counts, a dildo blown up to a pillar does not
    Expect("scale_applies_to_limits", BuildProfile(Tube(200.0f, 16.0f), 0.12f).has_value() && !BuildProfile(Tube(24.0f, 2.0f), 8.0f));
    Expect("zero_scale_rejected", !BuildProfile(Tube(24.0f, 2.0f), 0.0f));

    std::printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
