#pragma once
// Dwemer: pult - scene library search: tag:/package:/plugin:/id: prefixes, "-" to exclude, bare words as in stock P+.
// Standard library only (tests/PultLogicTest.cpp).
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace Thread::Interface::Pult
{
    struct SceneFacts
    {
        std::string_view id;
        std::string_view name;
        std::string_view package;
        std::string_view plugin;
        std::string_view author;
        std::string_view tags;  // comma-separated
    };

    class SceneQuery
    {
      public:
        static SceneQuery Parse(std::string_view a_text)
        {
            SceneQuery query;
            size_t pos = 0;
            while (pos < a_text.size()) {
                while (pos < a_text.size() && std::isspace(static_cast<unsigned char>(a_text[pos])))
                    ++pos;
                size_t end = pos;
                while (end < a_text.size() && !std::isspace(static_cast<unsigned char>(a_text[end])))
                    ++end;
                if (end > pos)
                    query.AddTerm(a_text.substr(pos, end - pos));
                pos = end;
            }
            return query;
        }

        [[nodiscard]] bool Matches(const SceneFacts& a_scene) const
        {
            return std::ranges::all_of(_terms, [&](const Term& a_term) { return TermHolds(a_term, a_scene) != a_term.negated; });
        }

      private:
        enum class Field { Any, Tag, Package, Plugin, Id };

        struct Term
        {
            Field field;
            std::string value;  // lower case
            bool negated;
        };

        static std::string Lower(std::string_view a_text)
        {
            std::string out{ a_text };
            std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return out;
        }

        static bool Contains(std::string_view a_text, std::string_view a_lowerNeedle)
        {
            return Lower(a_text).find(a_lowerNeedle) != std::string::npos;
        }

        static bool HasTag(std::string_view a_tags, std::string_view a_lowerTag)
        {
            const std::string tags = Lower(a_tags);
            size_t pos = 0;
            while (pos <= tags.size()) {
                size_t end = tags.find(',', pos);
                if (end == std::string::npos)
                    end = tags.size();
                std::string_view tag{ tags.data() + pos, end - pos };
                while (!tag.empty() && std::isspace(static_cast<unsigned char>(tag.front())))
                    tag.remove_prefix(1);
                while (!tag.empty() && std::isspace(static_cast<unsigned char>(tag.back())))
                    tag.remove_suffix(1);
                if (tag == a_lowerTag)
                    return true;
                pos = end + 1;
            }
            return false;
        }

        void AddTerm(std::string_view a_word)
        {
            bool negated = false;
            if (a_word.front() == '-') {
                negated = true;
                a_word.remove_prefix(1);
            }
            Field field = Field::Any;
            constexpr std::pair<std::string_view, Field> kPrefixes[]{
                { "tag:", Field::Tag }, { "package:", Field::Package }, { "plugin:", Field::Plugin }, { "id:", Field::Id }
            };
            const std::string lower = Lower(a_word);
            std::string_view value{ lower };
            for (const auto& [prefix, prefixField] : kPrefixes) {
                if (value.starts_with(prefix)) {
                    field = prefixField;
                    value.remove_prefix(prefix.size());
                    break;
                }
            }
            if (value.empty())
                return;  // "tag:" or a lone "-" while typing
            _terms.push_back({ field, std::string{ value }, negated });
        }

        static bool TermHolds(const Term& a_term, const SceneFacts& a_scene)
        {
            switch (a_term.field) {
            case Field::Tag:
                return HasTag(a_scene.tags, a_term.value);
            case Field::Package:
                return Contains(a_scene.package, a_term.value);
            case Field::Plugin:
                return Contains(a_scene.plugin, a_term.value);
            case Field::Id:
                return Contains(a_scene.id, a_term.value);
            case Field::Any:
            default:
                return Contains(a_scene.name, a_term.value) || Contains(a_scene.tags, a_term.value) || Contains(a_scene.author, a_term.value);
            }
        }

        std::vector<Term> _terms;
    };
}
