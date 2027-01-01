#pragma once

// Dwemer: shape of a rigid penetrating prop (dildo, bottle, sword hilt ...) held on an AnimObject node.
// Plain math without CommonLib, tested offline by tests/PropProfileTest.cpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Thread::Interaction::NiSurface::Prop
{
    struct Vec
    {
        float x{ 0.0f }, y{ 0.0f }, z{ 0.0f };

        Vec operator+(const Vec& a_rhs) const { return { x + a_rhs.x, y + a_rhs.y, z + a_rhs.z }; }
        Vec operator-(const Vec& a_rhs) const { return { x - a_rhs.x, y - a_rhs.y, z - a_rhs.z }; }
        Vec operator*(float a_rhs) const { return { x * a_rhs, y * a_rhs, z * a_rhs }; }
        float Dot(const Vec& a_rhs) const { return x * a_rhs.x + y * a_rhs.y + z * a_rhs.z; }
        float Length() const { return std::sqrt(Dot(*this)); }
    };

    struct Section
    {
        Vec center;
        float radius{ 0.0f };
    };

    // Centerline from one end to the other. Either end may be the inserted one, so none is called the tip here.
    struct Profile
    {
        std::vector<Section> sections;
        Vec front;  // end past sections.front()
        Vec back;   // end past sections.back()
        // A closed end can go in. An open one is the hole of a cuff, a collar or a cup.
        bool frontClosed{ false };
        bool backClosed{ false };
        float length{ 0.0f };
        float radius{ 0.0f };
    };

    inline constexpr std::size_t MIN_VERTICES{ 24 };
    inline constexpr std::size_t SECTION_COUNT{ 6 };
    // World units. Shorter or thinner is jewelry, rope and cum; longer or thicker is furniture.
    inline constexpr float MIN_LENGTH{ 8.0f };
    inline constexpr float MAX_LENGTH{ 70.0f };
    inline constexpr float MIN_RADIUS{ 0.35f };
    inline constexpr float MAX_RADIUS{ 6.0f };
    // Length over diameter: rejects balls, cups and buckets.
    inline constexpr float MIN_ELONGATION{ 1.5f };

    // Part of an end this close to the centerline (relative to the mean radius) closes it.
    inline constexpr float CLOSED_END_RADIUS{ 0.5f };
    inline constexpr float CLOSED_END_DEPTH{ 0.12f };

    // Restraints, fluids and cloth of the common animation packs can be long and round too. None of them penetrates.
    inline bool IsExcludedName(std::string_view a_name)
    {
        std::string name{ a_name };
        std::ranges::transform(name, name.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
        static constexpr std::array<std::string_view, 27> words{ "chain", "rope", "cuff", "shackle", "collar", "strap", "bind", "yoke", "muzzle", "blindfold", "ring",
            "rag", "cloth", "goo", "cum", "liquid", "blood", "egg", "rune", "warp", "refraction", "book", "bucket", "tankard", "table", "torturepole", "armbinder" };
        return name.starts_with("rc") || std::ranges::any_of(words, [&](std::string_view a_word) { return name.contains(a_word); });
    }

    // Longest principal axis of the points (power iteration on the covariance matrix).
    inline Vec PrincipalAxis(const std::vector<Vec>& a_points, const Vec& a_mean)
    {
        float xx = 0, xy = 0, xz = 0, yy = 0, yz = 0, zz = 0;
        for (const auto& point : a_points) {
            const auto d = point - a_mean;
            xx += d.x * d.x, xy += d.x * d.y, xz += d.x * d.z, yy += d.y * d.y, yz += d.y * d.z, zz += d.z * d.z;
        }
        // Start from the row of the largest diagonal entry: it always has a component along the main axis.
        Vec axis = xx >= yy && xx >= zz ? Vec{ xx, xy, xz } : yy >= zz ? Vec{ xy, yy, yz } : Vec{ xz, yz, zz };
        for (int i = 0; i < 48; ++i) {
            const auto length = axis.Length();
            if (length <= 1e-12f) {
                return {};
            }
            axis = axis * (1.0f / length);
            axis = { xx * axis.x + xy * axis.y + xz * axis.z, xy * axis.x + yy * axis.y + yz * axis.z, xz * axis.x + yz * axis.y + zz * axis.z };
        }
        const auto length = axis.Length();
        return length > 1e-12f ? axis * (1.0f / length) : Vec{};
    }

    // a_scale: world scale of the mesh. Limits apply to the size on screen, the returned profile stays in mesh units.
    inline std::optional<Profile> BuildProfile(const std::vector<Vec>& a_points, float a_scale = 1.0f)
    {
        if (a_points.size() < MIN_VERTICES || !(a_scale > 0.0f)) {
            return std::nullopt;
        }
        Vec mean{};
        for (const auto& point : a_points) {
            mean = mean + point;
        }
        mean = mean * (1.0f / static_cast<float>(a_points.size()));
        const auto axis = PrincipalAxis(a_points, mean);
        if (axis.Length() < 0.5f) {
            return std::nullopt;
        }
        float low = (a_points.front() - mean).Dot(axis), high = low;
        for (const auto& point : a_points) {
            const auto t = (point - mean).Dot(axis);
            low = std::min(low, t);
            high = std::max(high, t);
        }
        Profile result;
        result.length = high - low;
        if (result.length * a_scale < MIN_LENGTH || result.length * a_scale > MAX_LENGTH) {
            return std::nullopt;
        }

        struct Slab
        {
            Vec low{ 1e9f, 1e9f, 1e9f }, high{ -1e9f, -1e9f, -1e9f };
            float t{ 0.0f }, radius{ 0.0f };
            std::size_t count{ 0 };
        };
        std::array<Slab, SECTION_COUNT> slabs{};
        const auto slabOf = [&](const Vec& a_point) -> Slab& {
            const auto f = ((a_point - mean).Dot(axis) - low) / result.length;
            return slabs[std::min(static_cast<std::size_t>(std::max(f, 0.0f) * SECTION_COUNT), SECTION_COUNT - 1)];
        };
        for (const auto& point : a_points) {
            auto& slab = slabOf(point);
            const auto t = (point - mean).Dot(axis);
            // Extents across the axis, not the mean: a detailed side (veins, a glans rim) must not pull the center over.
            const auto across = point - axis * t;
            slab.low = { std::min(slab.low.x, across.x), std::min(slab.low.y, across.y), std::min(slab.low.z, across.z) };
            slab.high = { std::max(slab.high.x, across.x), std::max(slab.high.y, across.y), std::max(slab.high.z, across.z) };
            slab.t += t;
            ++slab.count;
        }
        const auto centerOf = [&](const Slab& a_slab) {
            return (a_slab.low + a_slab.high) * 0.5f + axis * (a_slab.t / static_cast<float>(a_slab.count));
        };
        for (const auto& point : a_points) {
            auto& slab = slabOf(point);
            const auto offset = point - centerOf(slab);
            slab.radius += (offset - axis * offset.Dot(axis)).Length();
        }
        for (const auto& slab : slabs) {
            if (slab.count == 0) {
                continue;  // a low-poly prop may have no vertices between its ends
            }
            const auto radius = slab.radius / static_cast<float>(slab.count);
            result.sections.push_back({ centerOf(slab), radius });
            result.radius += radius;
        }
        if (result.sections.size() < 2) {
            return std::nullopt;
        }
        result.radius /= static_cast<float>(result.sections.size());
        const auto radius = result.radius * a_scale;
        if (radius < MIN_RADIUS || radius > MAX_RADIUS || result.length < 2.0f * result.radius * MIN_ELONGATION) {
            return std::nullopt;
        }
        const auto end = [&](const Section& a_section, float a_t) {
            return a_section.center + axis * (a_t - (a_section.center - mean).Dot(axis));
        };
        result.front = end(result.sections.front(), low);
        result.back = end(result.sections.back(), high);
        for (const auto& point : a_points) {
            const auto t = (point - mean).Dot(axis);
            const auto closes = [&](const Vec& a_end) {
                const auto offset = point - a_end;
                return (offset - axis * offset.Dot(axis)).Length() <= result.radius * CLOSED_END_RADIUS;
            };
            result.frontClosed |= t - low <= result.length * CLOSED_END_DEPTH && closes(result.front);
            result.backClosed |= high - t <= result.length * CLOSED_END_DEPTH && closes(result.back);
        }
        if (!result.frontClosed && !result.backClosed) {
            return std::nullopt;
        }
        return result;
    }
}
