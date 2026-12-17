#pragma once
// Dwemer: menu — defaults table built from mcm.def (std only, offline-testable).
#include <map>
#include <string>
#include <variant>
#include <vector>

#include <cctype>

namespace Menu
{
    // Case-insensitive ordering for setting names (same idea as StringCmp in UserData\Settings.h, without Windows headers).
    struct NoCase
    {
        bool operator()(const std::string& a_lhs, const std::string& a_rhs) const
        {
            const auto n = a_lhs.size() < a_rhs.size() ? a_lhs.size() : a_rhs.size();
            for (std::size_t i = 0; i < n; ++i) {
                const int l = std::tolower(static_cast<unsigned char>(a_lhs[i]));
                const int r = std::tolower(static_cast<unsigned char>(a_rhs[i]));
                if (l != r)
                    return l < r;
            }
            return a_lhs.size() < a_rhs.size();
        }
    };

    using DefaultValue = std::variant<bool, int, float, std::string, std::vector<int>, std::vector<float>>;

    // Every setting of mcm.def with the .def's own default expression.
    inline const std::map<std::string, DefaultValue, NoCase>& Defaults()
    {
        using namespace std::string_literals;
        static const std::map<std::string, DefaultValue, NoCase> table{
#define MCM_SETTING(STR, DEFAULT) { #STR, DefaultValue{ DEFAULT } },
#include "../UserData/mcm.def"
#undef MCM_SETTING
        };
        return table;
    }
}
