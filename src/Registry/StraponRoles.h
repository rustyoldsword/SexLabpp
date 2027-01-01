#pragma once

// Dwemer: scenes with a strap-on for a cast of women only. Packs mark the penetrating role male/futa, so the library's exact
// search by sex never offers those scenes to women, although SexLab equips a strap-on for a woman in such a role by itself.
// Plain logic without CommonLib, tested by tests/StraponRolesTest.cpp.

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace Registry::StraponRoles
{
    struct Bits
    {
        std::uint32_t male, female, human, futa;
    };

    // Every way to give some, but not all, of the women the male role. Empty unless the cast is two or more human women.
    inline std::vector<std::vector<std::uint32_t>> GetCasts(const Bits& a_bits, const std::vector<std::uint32_t>& a_cast)
    {
        const auto isWoman = [&](std::uint32_t a_value) {
            return (a_value & a_bits.human) && (a_value & a_bits.female) && !(a_value & (a_bits.male | a_bits.futa));
        };
        if (a_cast.size() < 2 || !std::ranges::all_of(a_cast, isWoman)) {
            return {};
        }
        std::vector<std::vector<std::uint32_t>> result;
        const std::uint32_t everyone = (1u << a_cast.size()) - 1;
        for (std::uint32_t wearers = 1; wearers < everyone; ++wearers) {
            auto cast = a_cast;
            for (std::size_t i = 0; i < cast.size(); ++i) {
                if (wearers & (1u << i)) {
                    cast[i] = (cast[i] & ~a_bits.female) | a_bits.male;
                }
            }
            result.push_back(std::move(cast));
        }
        return result;
    }

    // Does a roll of 1..100 win a chance given in percent?
    constexpr bool WantsStrapon(int a_chance, int a_roll) { return a_roll <= a_chance; }

    // Leaves only the wanted kind of scenes in the list and returns the others. A list of one kind only is left alone.
    template <class T, class IsStrapon>
    std::vector<T> SetAsideOtherKind(std::vector<T>& a_scenes, bool a_wantStrapon, const IsStrapon& a_isStrapon)
    {
        const auto isWanted = [&](const T& a_scene) { return a_isStrapon(a_scene) == a_wantStrapon; };
        if (std::ranges::none_of(a_scenes, isWanted)) {
            return {};
        }
        std::vector<T> others;
        std::ranges::copy_if(a_scenes, std::back_inserter(others), std::not_fn(isWanted));
        std::erase_if(a_scenes, std::not_fn(isWanted));
        return others;
    }

    // Adults only: scenes marked as Petite, loli or shota in their tags, name or animation names are never added, whatever the
    // settings say.
    template <class HasTag>
    bool IsAllowedScene(std::string_view a_name, const HasTag& a_hasTag, const std::vector<std::string>& a_events = {})
    {
        static constexpr std::array<std::string_view, 3> excluded{ "petite", "loli", "shota" };
        const auto isMarked = [](std::string_view a_text) {
            std::string text{ a_text };
            std::ranges::transform(text, text.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
            return std::ranges::any_of(excluded, [&](std::string_view a_word) { return text.contains(a_word); });
        };
        return !a_hasTag("Petite") && !a_hasTag("loli") && !a_hasTag("shota") && !isMarked(a_name) && std::ranges::none_of(a_events, isMarked);
    }
}
