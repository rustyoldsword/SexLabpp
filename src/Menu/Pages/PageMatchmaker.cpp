// Dwemer: menu — page "Matchmaker" (spec §4 item 3). Switching it on or off adds or removes the four matchmaker spells:
// that side effect runs in Menu::Actions when bMatchMakerActive changes, as it did through Config.MatchMaker.
#include "Menu/Actions.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"

#include <array>
#include <map>

namespace Menu::Pages
{
    namespace
    {
        namespace ui = ImGuiMCP;

        constexpr std::size_t kTagBuffer = 512;

        struct TagBuffer
        {
            std::array<char, kTagBuffer> text{};
            bool active{ false };  // the field had keyboard focus in the last frame: the buffer is the truth, not the setting
        };

        // A tag text field. While it has focus the buffer is shown, else the setting (a reset or "Clear all tags" shows at once).
        // Every edit is written at once, so nothing is lost when the window closes with the field focused.
        void TagField(const char* a_setting, const char* a_label, const char* a_tip, bool a_disabled)
        {
            static std::map<std::string, TagBuffer> buffers;
            auto& buffer = buffers[a_setting];
            W::Custom(a_setting, a_label, a_tip, a_disabled, [&](float) {
                if (!buffer.active) {
                    const auto stored = Actions::Get<std::string>(a_setting);
                    const auto length = std::min(stored.size(), buffer.text.size() - 1);
                    std::copy_n(stored.data(), length, buffer.text.data());
                    buffer.text[length] = '\0';
                }
                if (ui::InputText("##tags", buffer.text.data(), buffer.text.size()))
                    Actions::Set<std::string>(a_setting, std::string(buffer.text.data()));
                buffer.active = ui::IsItemActive();
                MenuShell::GetSingleton().NoteTextInput(buffer.active);
            });
        }

        std::string Trim(std::string_view a_text)
        {
            const auto first = a_text.find_first_not_of(" \t");
            if (first == std::string_view::npos)
                return {};
            return std::string(a_text.substr(first, a_text.find_last_not_of(" \t") - first + 1));
        }

        // sslSystemConfig.ParseMMTagString: required, then ~optional, then -excluded, ", " joined.
        std::string Resulting(const std::string& a_required, const std::string& a_optional, const std::string& a_excluded)
        {
            std::string out = Trim(a_required);
            const auto add = [&](const std::string& a_list, char a_prefix) {
                std::size_t start = 0;
                while (start <= a_list.size()) {
                    auto end = a_list.find(',', start);
                    if (end == std::string::npos)
                        end = a_list.size();
                    const auto tag = Trim(std::string_view(a_list).substr(start, end - start));
                    if (!tag.empty())
                        out += (out.empty() ? "" : ", ") + std::string(1, a_prefix) + tag;
                    start = end + 1;
                }
            };
            add(a_optional, '~');
            add(a_excluded, '-');
            return out;
        }
    }

    void RenderMatchmaker()
    {
        const auto& info = kPages[kMatchmaker];
        PageHeader(kMatchmaker, info.icon, info.title, info.hasReset);

        const bool off = !Actions::Get<bool>("bMatchMakerActive");
        const bool collecting = W::detail::Collecting();

        W::BeginColumns();

        if (W::BeginCard(Icon::matchmaker, "Matchmaker")) {
            W::Toggle("bMatchMakerActive", Tr("$SSL_ToggleMatchMaker", "Enable Matchmaker"),
                Tr("$SSL_ToggleMatchMakerHighlight", "Enable Matchmaker. Spells will be added to the spell menu."));
            W::Note("Off: the matchmaker spells are taken away and the tag filter below does nothing.");
            W::EndCard();
        }

        if (W::BeginCard(Icon::scenes, "Tag settings")) {
            if (!collecting) {
                const auto result = Resulting(Actions::Get<std::string>("sRequiredTags"), Actions::Get<std::string>("sOptionalTags"),
                    Actions::Get<std::string>("sExcludedTags"));
                ui::BeginDisabled(off);
                W::ReadOnly(Tr("$SSL_InputTags", "Tags:"), result.empty() ? "(none)" : result.c_str());
                ui::EndDisabled();
            } else {
                W::ReadOnly(Tr("$SSL_InputTags", "Tags:"), "");
            }
            TagField("sRequiredTags", Tr("$SSL_InputRequiredTags", "Required Tags:"),
                Tr("$SSL_matchmakerInputRequiredTagsHighlight",
                    "A list of comma-separated tags, all of which must be present simultaneously in the filtered scene(s)"),
                off);
            TagField("sOptionalTags", Tr("$SSL_InputOptionalTags", "Optional Tags:"),
                Tr("$SSL_matchmakerInputOptionalTagsHighlight",
                    "A list of comma-separated tags, at least one of which shall be present in the filtered scene(s)"),
                off);
            TagField("sExcludedTags", Tr("$SSL_InputExcludedTags", "Excluded Tags:"),
                Tr("$SSL_matchmakerInputExcludedTagsHighlight",
                    "A list of comma-separated tags, none of which shall be present in the filtered scene(s)"),
                off);
            if (!collecting)
                ui::BeginDisabled(off);
            if (W::Button("Clear all tags", "Empties the required, optional and excluded tag fields.", true)) {
                Actions::Set<std::string>("sRequiredTags", std::string());
                Actions::Set<std::string>("sOptionalTags", std::string());
                Actions::Set<std::string>("sExcludedTags", std::string());
            }
            if (!collecting)
                ui::EndDisabled();
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::stripping, "Actor settings")) {
            W::Toggle("bSubmissivePlayer", Tr("$SSL_bSubmissivePlayer", "Submissive Player"),
                Tr("$SSL_bSubmissivePlayerHighlight", "Filter scenes with player in the submissive position"), off);
            W::Toggle("bSubmissiveTarget", Tr("$SSL_bSubmissiveTarget", "Submissive Target"),
                Tr("$SSL_bSubmissiveTargetHighlight", "Filter scenes with target actor in the submissive position"), off);
            W::EndCard();
        }

        W::EndColumns();
    }
}
