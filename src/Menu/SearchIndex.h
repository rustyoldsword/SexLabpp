#pragma once
// Dwemer: menu — settings search over label and tooltip (std only, offline-testable).
#include <cctype>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Menu
{
    struct SearchEntry
    {
        int         page;
        std::string setting;  // empty for buttons / read-only rows
        std::string card;
        std::string label;
        std::string tooltip;
    };

    namespace detail
    {
        inline std::string Lower(std::string_view a_text)
        {
            std::string out(a_text);
            for (auto& c : out)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return out;
        }
    }

    // Indices of entries where every whitespace-separated query word is a case-insensitive substring of label or tooltip.
    // Empty or blank query -> empty result.
    inline std::vector<std::size_t> Search(std::span<const SearchEntry> a_entries, std::string_view a_query)
    {
        std::vector<std::string> words;
        const std::string        query = detail::Lower(a_query);
        std::size_t              i = 0;
        while (i < query.size()) {
            while (i < query.size() && std::isspace(static_cast<unsigned char>(query[i])))
                ++i;
            const auto start = i;
            while (i < query.size() && !std::isspace(static_cast<unsigned char>(query[i])))
                ++i;
            if (i > start)
                words.emplace_back(query, start, i - start);
        }

        std::vector<std::size_t> result;
        if (words.empty())
            return result;

        for (std::size_t n = 0; n < a_entries.size(); ++n) {
            const auto label = detail::Lower(a_entries[n].label);
            const auto tip = detail::Lower(a_entries[n].tooltip);
            bool       all = true;
            for (const auto& w : words) {
                if (label.find(w) == std::string::npos && tip.find(w) == std::string::npos) {
                    all = false;
                    break;
                }
            }
            if (all)
                result.push_back(n);
        }
        return result;
    }
}
