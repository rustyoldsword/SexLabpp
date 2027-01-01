#pragma once

// Dwemer: how far an opening gapes around a held prop. Plain math without CommonLib, tested by tests/OpeningMathTest.cpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace Thread::Interaction::NiSurface::OpeningMath
{
    struct Direction
    {
        const char* node;
        float x, y, z;
    };

    // Bones and directions are those of PPA (ppa-body.toml, OpeningOffset*); how far they travel is not, see GetGape.
    inline constexpr std::array<Direction, 4> VAGINA{ {
        { "NPC L Pussy02", -1.0f, 0.0f, 0.0f },
        { "NPC R Pussy02", 1.0f, 0.0f, 0.0f },
        { "VaginaB1", 0.0f, -0.75f, 0.25f },
        { "Clitoral1", 0.0f, 0.125f, -0.25f },
    } };
    inline constexpr std::array<Direction, 4> ANUS{ {
        { "NPC LB Anus2", 0.0f, 1.0f, 0.0f },
        { "NPC RB Anus2", 0.0f, -1.0f, 0.0f },
        { "NPC RT Anus2", 0.8f, 0.0f, 0.32f },
        { "NPC LT Anus2", -0.8f, 0.0f, -0.32f },
    } };

    struct Gape
    {
        float perRadius;  // bone travel per unit of prop radius
        float limit;
    };

    // The skin follows these bones with a weight of only 0.12-0.23, so the walls move that much less than the bones: with PPA's
    // travel (Girth * Scale, about 1.5) a dildo of radius 1.85 moved them by 0.3 and nothing seemed to open.
    // perRadius = 1 / weight brings the side walls to the prop's surface. The limit is where the mesh starts to fold.
    // Measured on the installed 3BA and UBE bodies (24.12.2026).
    inline constexpr Gape GetGape(bool a_vagina, bool a_ube)
    {
        if (a_vagina) {
            return a_ube ? Gape{ 1.0f / 0.150f, 8.0f } : Gape{ 1.0f / 0.225f, 6.0f };
        }
        return a_ube ? Gape{ 1.0f / 0.125f, 10.0f } : Gape{ 1.0f / 0.130f, 10.0f };
    }

    // a_scale: the owner's setting; it is meant to go past the limit too.
    inline float TargetTravel(float a_radius, const Gape& a_gape, float a_scale = 1.0f)
    {
        if (!std::isfinite(a_radius) || !std::isfinite(a_scale)) {
            return 0.0f;
        }
        return std::clamp(a_radius * a_gape.perRadius, 0.0f, a_gape.limit) * std::clamp(a_scale, 0.0f, 3.0f);
    }

    inline constexpr float OPEN_TIME{ 0.06f };
    inline constexpr float CLOSE_TIME{ 0.15f };
    inline constexpr float CLOSED{ 0.01f };

    // Frame-rate independent approach; snaps to zero so that the bones are handed back.
    inline float Approach(float a_current, float a_target, float a_delta)
    {
        const auto time = a_target > a_current ? OPEN_TIME : CLOSE_TIME;
        const auto next = a_current + (a_target - a_current) * (1.0f - std::exp(-std::max(a_delta, 0.0f) / time));
        return a_target <= 0.0f && next < CLOSED ? 0.0f : next;
    }

    // The rim sticks to the prop: every stroke drags it along the canal, and it keeps slipping back to its place.
    // All lengths are world units of skin; the caller turns them into bone travel with Gape::perRadius.
    struct Grip
    {
        static constexpr float STICK{ 0.25f };       // share of the prop's motion the rim follows
        static constexpr float RELEASE{ 0.15f };     // seconds to slip back
        static constexpr float LIMIT{ 0.6f };        // more than this starts to fold the UBE mesh
        static constexpr float MAX_SPEED{ 150.0f };  // faster is not a stroke: another stage, or the other end of the prop

        float shift{ 0.0f };  // positive = drawn inwards
        float depth{ 0.0f };
        bool inside{ false };

        // a_depth: how deep the inserted end is, measured from a point of the body the rim does not move.
        float Follow(bool a_inside, float a_depth, float a_delta)
        {
            if (!(a_delta > 0.0f)) {
                return shift;
            }
            const bool valid = a_inside && std::isfinite(a_depth);
            if (valid && inside && std::abs(a_depth - depth) <= MAX_SPEED * a_delta) {
                shift += (a_depth - depth) * STICK;
            }
            inside = valid;
            depth = valid ? a_depth : 0.0f;
            shift = std::clamp(shift * std::exp(-a_delta / RELEASE), -LIMIT, LIMIT);
            return shift;
        }
    };

    // Something else (the animation) may write the bone every frame or never. If the bone still holds what we wrote, its rest
    // value is unchanged; otherwise the new value is the rest value. Keeps the offset from piling up in both cases.
    struct Tracker
    {
        std::array<float, 3> rest{};
        std::array<float, 3> written{};
        bool valid{ false };

        // Somebody moved the bone after our last write.
        bool Overwritten(const std::array<float, 3>& a_current) const { return valid && a_current != written; }

        std::array<float, 3> Apply(const std::array<float, 3>& a_current, const std::array<float, 3>& a_offset)
        {
            if (!valid || a_current != written) {
                rest = a_current;
            }
            valid = true;
            for (std::size_t i = 0; i < 3; ++i) {
                written[i] = rest[i] + a_offset[i];
            }
            return written;
        }
    };

    // Proof for the log that the opening really happened: did our bones survive the frame, and did the skin follow.
    struct Report
    {
        static constexpr float FIRST_AFTER{ 1.0f };

        float skinClosed{ 0.0f };
        float skinWidest{ 0.0f };
        float travelWidest{ 0.0f };
        float gripIn{ 0.0f };
        float gripOut{ 0.0f };
        float seconds{ 0.0f };
        std::uint32_t frames{ 0 };
        std::uint32_t overwritten{ 0 };

        // True once, a second after the opening began.
        bool Add(bool a_overwritten, float a_travel, float a_skin, float a_delta)
        {
            if (frames++ == 0) {
                skinClosed = a_skin;
            }
            overwritten += a_overwritten;
            skinWidest = std::max(skinWidest, a_skin);
            travelWidest = std::max(travelWidest, a_travel);
            const bool before = seconds < FIRST_AFTER;
            seconds += std::max(a_delta, 0.0f);
            return before && seconds >= FIRST_AFTER;
        }
    };
}
