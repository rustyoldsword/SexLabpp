#include "Menu/Widgets.h"

#include "Menu/Actions.h"
#include "Menu/HotkeyRules.h"
#include "Menu/KeyNames.h"
#include "Menu/MenuDefaults.h"
#include "Menu/MenuShell.h"
#include "Thread/Interface/Pult/PultStyle.h"
#include "Thread/Interface/UI/Theme.h"

#include <format>
#include <mutex>
#include <set>

// Dwemer: menu
namespace Menu
{
    namespace
    {
        namespace ui = ImGuiMCP;
        namespace Style = Thread::Interface::Pult::Style;

        constexpr const char* kIconFont = Thread::Interface::UI::Theme::Icon::solidFont;
        constexpr const char* kIconClear = "\xEF\x80\x8D";  // U+F00D xmark
        constexpr const char* kIconReset = Thread::Interface::UI::Theme::Icon::rotateLeft;
        constexpr float kCardPad = 10.0f;

        // ------------------------------------------------------------------ page, card, search index (render thread)
        int g_page{ -1 };
        std::string g_card;
        bool g_collect{ false };
        std::vector<SearchEntry> g_index;
        std::set<std::string> g_indexed;  // "page|card|label"
        std::optional<SearchEntry> g_jump;
        std::string g_flashKey;
        double g_flashUntil{ 0.0 };

        // ------------------------------------------------------------------ layout
        bool g_colsOpen{ false };
        bool g_reopenCols{ false };
        int g_cols{ 1 };
        bool g_inCard{ false };
        bool g_cardHighlight{ false };
        ui::ImVec2 g_cardStart{};
        float g_cardWidth{ 0.0f };

        // ------------------------------------------------------------------ Yes / No
        struct AskState
        {
            std::string text;
            std::function<void()> yes;
        };
        std::optional<AskState> g_ask;
        bool g_askOpen{ false };
        std::string g_confirmed;  // danger button whose Yes was clicked, "page|card|label"

        std::string RowKey(const char* a_label) { return std::format("{}|{}|{}", g_page, g_card, a_label); }

        void Register(const char* a_setting, const char* a_label, const char* a_tip)
        {
            if (!a_label || !*a_label || g_page < 0)
                return;
            if (!g_indexed.insert(RowKey(a_label)).second)
                return;
            g_index.push_back({ g_page, a_setting ? a_setting : "", g_card, a_label, a_tip ? a_tip : "" });
        }

        void Tip(const char* a_tip)
        {
            if (a_tip && *a_tip && ui::IsItemHovered(ui::ImGuiHoveredFlags_AllowWhenDisabled))
                ui::SetTooltip("%s", a_tip);
        }

        void IconText(const char* a_icon, ui::ImU32 a_color)
        {
            SKSEMenuFramework::PushFont(kIconFont);
            ui::PushStyleColor(ui::ImGuiCol_Text, a_color);
            ui::TextUnformatted(a_icon);
            ui::PopStyleColor();
            FontAwesome::Pop();
        }

        bool IconButton(const char* a_id, const char* a_icon, const char* a_tip)
        {
            SKSEMenuFramework::PushFont(kIconFont);
            const float size = ui::GetFrameHeight();
            const bool clicked = ui::Button(std::format("{}##{}", a_icon, a_id).c_str(), { size, size });
            FontAwesome::Pop();
            Tip(a_tip);
            return clicked;
        }

        // Right edge (screen x) rows may use: the card's inner edge inside a card, else the window's.
        float RightEdge()
        {
            const float avail = ui::GetCursorScreenPos().x + ui::GetContentRegionAvail().x;
            return g_inCard ? std::min(avail, g_cardStart.x + g_cardWidth - kCardPad) : avail;
        }

        float RowWidth() { return std::max(40.0f, RightEdge() - ui::GetCursorScreenPos().x); }

        // One row: the label (and its grey sub line) on the left half, the control after it on the right half.
        class Row
        {
        public:
            Row(const char* a_setting, const char* a_label, const char* a_tip, bool a_disabled, const char* a_sub = nullptr) :
                _tip(a_tip)
            {
                Register(a_setting, a_label, a_tip);
                ui::PushID(a_label);
                const auto start = ui::GetCursorScreenPos();
                _width = RowWidth();
                const float split = std::floor(_width * 0.5f);
                Highlight(a_label, start);
                ui::BeginDisabled(a_disabled);
                ui::BeginGroup();
                ui::AlignTextToFramePadding();
                ui::PushTextWrapPos(ui::GetCursorPosX() + split - ui::GetStyle()->ItemSpacing.x);
                ui::TextUnformatted(a_label);
                if (a_sub && *a_sub) {
                    ui::PushStyleColor(ui::ImGuiCol_Text, Style::Theme().muted);
                    ui::TextUnformatted(a_sub);
                    ui::PopStyleColor();
                }
                ui::PopTextWrapPos();
                ui::EndGroup();
                Tip(a_tip);
                const float gap = ui::GetStyle()->ItemSpacing.x;
                ui::SameLine(0.0f, std::max(gap, start.x + split - ui::GetItemRectMax().x));
                _controlWidth = _width - split;
                ui::SetNextItemWidth(_controlWidth);
            }

            ~Row()
            {
                if (_controlTip)
                    Tip(_tip);
                ui::EndDisabled();
                ui::PopID();
            }

            float ControlWidth() const { return _controlWidth; }
            // Rows with several controls (Key) give each control its own tooltip; the row tip stays on the label.
            void SkipControlTip() { _controlTip = false; }

        private:
            // A search hit leads here: scroll the row into view and light it up for two seconds.
            void Highlight(const char* a_label, const ui::ImVec2& a_start) const
            {
                const auto key = RowKey(a_label);
                if (g_jump && g_jump->page == g_page && g_jump->card == g_card && g_jump->label == a_label) {
                    ui::SetScrollHereY(0.3f);
                    g_flashKey = key;
                    g_flashUntil = ui::GetTime() + 2.0;
                    g_jump.reset();
                }
                if (g_flashKey == key && ui::GetTime() < g_flashUntil) {
                    ui::ImDrawListManager::AddRectFilled(ui::GetWindowDrawList(), { a_start.x - 4.0f, a_start.y - 2.0f },
                        { a_start.x + _width + 4.0f, a_start.y + ui::GetFrameHeight() + 2.0f }, Style::Theme().on.fill, Style::roundingPx,
                        ui::ImDrawFlags_RoundCornersAll);
                }
            }

            const char* _tip;
            float _width{ 0.0f };
            float _controlWidth{ 0.0f };
            bool _controlTip{ true };
        };

        template <class T>
        T SnapToStep(T a_value, T a_min, T a_max, T a_step)
        {
            if (a_step > T{}) {
                if constexpr (std::is_floating_point_v<T>)
                    a_value = a_min + std::round((a_value - a_min) / a_step) * a_step;
                else
                    a_value = a_min + ((a_value - a_min + a_step / 2) / a_step) * a_step;
            }
            return std::clamp(a_value, a_min, a_max);
        }

        // ------------------------------------------------------------------ hotkeys
        const HotkeyDef* FindHotkey(std::string_view a_setting)
        {
            const auto it = std::ranges::find_if(kHotkeys, [&](const HotkeyDef& d) { return _stricmp(std::string(d.setting).c_str(), std::string(a_setting).c_str()) == 0; });
            return it == kHotkeys.end() ? nullptr : &*it;
        }

        std::string KeyText(std::int32_t a_code)
        {
            if (a_code <= 0)
                return "not set";
            const char* name = KeyName(a_code);
            return name ? std::string(name) : std::format("Key {}", a_code);
        }

        // code -> the P++ hotkeys bound to it, built once a frame (render thread) from the shown values.
        std::unordered_map<std::int32_t, std::vector<const HotkeyDef*>> g_keyUsers;
        int g_keyUsersFrame{ -1 };

        const std::unordered_map<std::int32_t, std::vector<const HotkeyDef*>>& KeyUsers()
        {
            if (const int frame = ui::GetFrameCount(); frame != g_keyUsersFrame) {
                g_keyUsersFrame = frame;
                g_keyUsers.clear();
                for (const auto& def : kHotkeys) {
                    if (const int code = Actions::Get<int>(def.setting); code > 0)
                        g_keyUsers[code].push_back(&def);
                }
            }
            return g_keyUsers;
        }

        // Labels of the other P++ hotkeys that would also fire on a_code if a_setting were bound to it.
        std::vector<std::string> KeyClashes(std::string_view a_setting, std::int32_t a_code)
        {
            std::vector<std::string> names;
            if (a_code <= 0)
                return names;
            const auto& users = KeyUsers();
            const auto it = users.find(a_code);
            if (it == users.end())
                return names;
            for (const auto* def : it->second) {
                if (_stricmp(std::string(def->setting).c_str(), std::string(a_setting).c_str()) != 0)
                    names.emplace_back(def->label);
            }
            return names;
        }

        std::string Join(const std::vector<std::string>& a_names)
        {
            std::string out;
            for (const auto& n : a_names)
                out += (out.empty() ? "" : ", ") + n;
            return out;
        }

        void BindKey(const std::string& a_setting, std::int32_t a_code)
        {
            const auto clashes = KeyClashes(a_setting, a_code);
            if (clashes.empty()) {
                Actions::Set<int>(a_setting, a_code);
                return;
            }
            W::Ask(std::format("{} is already used by: {}.\nBoth would fire on that key. Bind it anyway?", KeyText(a_code), Join(clashes)),
                [a_setting, a_code]() { Actions::Set<int>(a_setting, a_code); });
        }
    }

    const char* Tr(const char* a_key, const char* a_english)
    {
        static std::mutex lock;
        static std::unordered_map<std::string, std::string> cache;
        std::scoped_lock guard(lock);
        auto it = cache.find(a_key);
        if (it == cache.end()) {
            std::string text;
            if (!SKSE::Translation::Translate(a_key, text) || text.empty() || text == a_key)
                text = a_english;
            // the MCM translation files write a line break as the two characters \n
            for (std::size_t pos = text.find("\\n"); pos != std::string::npos; pos = text.find("\\n", pos))
                text.replace(pos, 2, "\n");
            it = cache.emplace(a_key, std::move(text)).first;
        }
        return it->second.c_str();
    }

    namespace W
    {
        bool Toggle(const char* setting, const char* label, const char* tip, bool disabled)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return false;
            }
            Row row(setting, label, tip, disabled);
            bool value = Actions::Get<bool>(setting);
            if (!ui::Checkbox("##v", &value))
                return false;
            Actions::Set<bool>(setting, value);
            return true;
        }

        bool SliderF(const char* setting, const char* label, float min, float max, float step, const char* fmt, const char* tip, bool disabled)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return false;
            }
            Row row(setting, label, tip, disabled);
            float value = Actions::Get<float>(setting);
            if (!ui::SliderFloat("##v", &value, min, max, fmt ? fmt : "%.2f"))
                return false;
            Actions::Set<float>(setting, SnapToStep(value, min, max, step));
            return true;
        }

        bool SliderI(const char* setting, const char* label, int min, int max, int step, const char* fmt, const char* tip, bool disabled)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return false;
            }
            Row row(setting, label, tip, disabled);
            int value = Actions::Get<int>(setting);
            if (!ui::SliderInt("##v", &value, min, max, fmt ? fmt : "%d"))
                return false;
            Actions::Set<int>(setting, SnapToStep(value, min, max, step));
            return true;
        }

        bool SliderPercent(const char* setting, const char* label, float step, const char* tip, bool disabled)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return false;
            }
            Row row(setting, label, tip, disabled);
            int percent = static_cast<int>(std::lround(Actions::Get<float>(setting) * 100.0f));
            if (!ui::SliderInt("##v", &percent, 0, 100, "%d%%"))
                return false;
            const int stepPercent = std::max(1, static_cast<int>(std::lround(step * 100.0f)));
            percent = SnapToStep(percent, 0, 100, stepPercent);
            Actions::Set<float>(setting, static_cast<float>(percent) / 100.0f);
            return true;
        }

        void Custom(const char* setting, const char* label, const char* tip, bool disabled, const std::function<void(float)>& draw,
            const char* sub)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return;
            }
            Row row(setting, label, tip, disabled, sub);
            row.SkipControlTip();
            if (draw)
                draw(row.ControlWidth());
        }

        bool Combo(const char* setting, const char* label, std::span<const char* const> items, const char* tip, bool disabled)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return false;
            }
            Row row(setting, label, tip, disabled);
            const int current = Actions::Get<int>(setting);
            const bool valid = current >= 0 && static_cast<std::size_t>(current) < items.size();
            bool changed = false;
            if (ui::BeginCombo("##v", valid ? items[static_cast<std::size_t>(current)] : "?")) {
                for (std::size_t i = 0; i < items.size(); ++i) {
                    ui::PushID(static_cast<int>(i));
                    if (ui::Selectable(items[i], static_cast<int>(i) == current) && static_cast<int>(i) != current) {
                        Actions::Set<int>(setting, static_cast<int>(i));
                        changed = true;
                    }
                    ui::PopID();
                }
                ui::EndCombo();
            }
            return changed;
        }

        namespace
        {
            bool KeyImpl(const char* setting, const char* label, const char* sub, const char* tip, bool disabled, bool mouse);
        }

        bool Key(const char* setting, const char* label, const char* sub, const char* tip, bool disabled)
        {
            return KeyImpl(setting, label, sub, tip, disabled, false);
        }

        bool KeyMouse(const char* setting, const char* label, const char* sub, const char* tip, bool disabled)
        {
            return KeyImpl(setting, label, sub, tip, disabled, true);
        }

        namespace
        {
        bool KeyImpl(const char* setting, const char* label, const char* sub, const char* tip, bool disabled, bool mouse)
        {
            if (g_collect) {
                Register(setting, label, tip);
                return false;
            }
            auto& shell = MenuShell::GetSingleton();
            bool changed = false;
            const int value = Actions::Get<int>(setting);
            if (const auto code = shell.TakeCaptured(setting); code && *code != value) {
                BindKey(setting, *code);
                changed = true;
            }

            const auto* def = FindHotkey(setting);
            const bool mandatory = def && def->mandatory;
            int defaultCode = def ? def->defaultCode : 0;
            if (!def) {
                if (const auto it = Defaults().find(setting); it != Defaults().end())
                    if (const auto v = std::get_if<int>(&it->second))
                        defaultCode = *v;
            }

            Row row(setting, label, tip, disabled, sub);
            row.SkipControlTip();
            const auto& palette = Style::Theme();
            const bool waiting = shell.Capturing(setting);
            const auto clashes = value > 0 ? KeyClashes(setting, value) : std::vector<std::string>{};
            const float gap = ui::GetStyle()->ItemSpacing.x;
            const float iconSize = ui::GetFrameHeight();
            const int extras = (mandatory ? 0 : 1) + (value != defaultCode ? 1 : 0) + (mouse ? 3 : 0);
            const float nameWidth = std::max(60.0f, row.ControlWidth() - static_cast<float>(extras) * (iconSize + gap));

            int colors = 0;
            if (waiting) {
                ui::PushStyleColor(ui::ImGuiCol_Button, palette.on.fill);
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.on.text);
                colors = 2;
            } else if (value <= 0) {
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
                colors = 1;
            } else if (!clashes.empty()) {
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.danger.text);
                colors = 1;
            }
            std::string text = waiting ? "Press a key... (Esc cancels)" : KeyText(value);
            if (!waiting && !clashes.empty())
                text += "  (!)";
            if (ui::Button(std::format("{}##key", text).c_str(), { nameWidth, 0.0f })) {
                if (waiting)
                    shell.CancelCapture();
                else
                    shell.BeginCapture(setting);
            }
            ui::PopStyleColor(colors);
            if (!waiting && ui::IsItemHovered(ui::ImGuiHoveredFlags_AllowWhenDisabled)) {
                const std::string help = "Click, then press the new key. Conflicts with the game's own controls are not detected.";
                if (clashes.empty())
                    ui::SetTooltip("%s%s%s", tip ? tip : "", tip && *tip ? "\n\n" : "", help.c_str());
                else
                    ui::SetTooltip("Also on this key: %s\n\n%s", Join(clashes).c_str(), help.c_str());
            }
            if (mouse) {
                for (int n = 0; n < 3; ++n) {
                    const int code = 256 + n;
                    const bool on = value == code;
                    ui::SameLine();
                    if (on) {
                        ui::PushStyleColor(ui::ImGuiCol_Button, palette.on.fill);
                        ui::PushStyleColor(ui::ImGuiCol_Text, palette.on.text);
                    }
                    const bool clicked = ui::Button(std::format("{}##mouse{}", n + 1, n + 1).c_str(), { iconSize, iconSize });
                    if (on)
                        ui::PopStyleColor(2);
                    Tip(std::format("Mouse {}", n + 1).c_str());
                    if (clicked && waiting)
                        shell.CancelCapture();  // the picker answers the question: no armed capture left to override it
                    if (clicked && !on) {
                        BindKey(setting, code);
                        changed = true;
                    }
                }
            }
            if (!mandatory) {
                ui::SameLine();
                if (IconButton("clear", kIconClear, "Unbind") && value > 0) {
                    Actions::Set<int>(setting, -1);
                    changed = true;
                }
            }
            if (value != defaultCode) {
                ui::SameLine();
                if (IconButton("default", kIconReset, std::format("Back to the default: {}", KeyText(defaultCode)).c_str())) {
                    Actions::Set<int>(setting, defaultCode);
                    changed = true;
                }
            }
            return changed;
        }
        }  // namespace

        bool Button(const char* label, const char* tip, bool danger)
        {
            Register(nullptr, label, tip);
            if (g_collect)
                return false;
            const auto key = RowKey(label);
            if (g_confirmed == key) {
                g_confirmed.clear();
                return true;
            }
            ui::PushID(label);
            const auto& palette = Style::Theme();
            if (danger) {
                ui::PushStyleColor(ui::ImGuiCol_Button, palette.danger.fill);
                ui::PushStyleColor(ui::ImGuiCol_ButtonHovered, palette.danger.hovered);
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.danger.text);
            }
            const bool clicked = ui::Button(std::format("{}##b", label).c_str(), { RowWidth(), 0.0f });
            if (danger)
                ui::PopStyleColor(3);
            Tip(tip);
            ui::PopID();
            if (!clicked)
                return false;
            if (!danger)
                return true;
            Ask(std::format("{}?\n\n{}", label, tip ? tip : ""), [key]() { g_confirmed = key; });
            return false;
        }

        void ReadOnly(const char* label, const char* value)
        {
            if (g_collect) {
                Register(nullptr, label, nullptr);
                return;
            }
            Row row(nullptr, label, nullptr, false);
            ui::PushStyleColor(ui::ImGuiCol_Text, Style::Theme().muted);
            ui::TextUnformatted(value ? value : "");
            ui::PopStyleColor();
        }

        void Note(const char* text)
        {
            if (g_collect)
                return;
            ui::PushStyleColor(ui::ImGuiCol_Text, Style::Theme().muted);
            ui::PushTextWrapPos(ui::GetCursorPosX() + RowWidth());
            ui::TextUnformatted(text);
            ui::PopTextWrapPos();
            ui::PopStyleColor();
        }

        bool BeginCard(const char* icon, const char* title, bool fullWidth, bool highlight)
        {
            g_card = title ? title : "";
            g_cardHighlight = highlight;
            if (g_collect)
                return true;
            if (fullWidth && g_colsOpen) {
                EndColumns();
                g_reopenCols = true;
            }
            const auto& palette = Style::Theme();
            ui::PushID(g_card.c_str());
            g_cardStart = ui::GetCursorScreenPos();
            g_cardWidth = ui::GetContentRegionAvail().x;
            g_inCard = true;
            ui::BeginGroup();
            ui::Dummy({ 0.0f, kCardPad * 0.5f });
            ui::Indent(kCardPad);
            if (icon && *icon) {
                IconText(icon, palette.gold);
                ui::SameLine();
            }
            ui::PushStyleColor(ui::ImGuiCol_Text, palette.goldLight);
            ui::TextUnformatted(g_card.c_str());
            ui::PopStyleColor();
            const float y = ui::GetCursorScreenPos().y;
            ui::ImDrawListManager::AddLine(ui::GetWindowDrawList(), { g_cardStart.x + kCardPad, y },
                { g_cardStart.x + g_cardWidth - kCardPad, y }, palette.separator, 1.0f);
            ui::Dummy({ 0.0f, ui::GetStyle()->ItemSpacing.y });
            return true;
        }

        void EndCard()
        {
            if (!g_collect) {
                ui::Unindent(kCardPad);
                ui::Dummy({ 0.0f, kCardPad * 0.5f });
                ui::EndGroup();
                const float bottom = ui::GetItemRectMax().y;
                ui::ImDrawListManager::AddRect(ui::GetWindowDrawList(), g_cardStart, { g_cardStart.x + g_cardWidth, bottom },
                    g_cardHighlight ? Style::Theme().gold : Style::Theme().plateBorder, Style::plateRoundingPx,
                    ui::ImDrawFlags_RoundCornersAll, g_cardHighlight ? 2.0f : 1.0f);
                ui::Spacing();
                ui::PopID();
                g_inCard = false;
            }
            g_card.clear();
            if (g_reopenCols) {
                g_reopenCols = false;
                BeginColumns();
            }
        }

        void BeginColumns()
        {
            if (g_collect || g_colsOpen)
                return;
            g_cols = ui::GetContentRegionAvail().x >= 760.0f ? 2 : 1;
            g_colsOpen = ui::BeginTable("##slpp_columns", g_cols, ui::ImGuiTableFlags_SizingStretchSame);
            if (g_colsOpen) {
                ui::TableNextRow();
                ui::TableNextColumn();
            }
        }

        void NextColumn()
        {
            if (g_colsOpen && g_cols > 1)
                ui::TableNextColumn();
        }

        void EndColumns()
        {
            if (!g_colsOpen)
                return;
            ui::EndTable();
            g_colsOpen = false;
        }

        void Ask(std::string text, std::function<void()> onYes)
        {
            g_ask = AskState{ std::move(text), std::move(onYes) };
            g_askOpen = true;
        }

        void DrawAsk()
        {
            if (g_askOpen) {
                ui::OpenPopup("Confirm##slpp");
                g_askOpen = false;
            }
            if (!ui::BeginPopupModal("Confirm##slpp", nullptr, ui::ImGuiWindowFlags_AlwaysAutoResize))
                return;
            if (!g_ask) {  // dropped by ResetQuestions while the popup was still open
                ui::CloseCurrentPopup();
                ui::EndPopup();
                return;
            }
            ui::TextUnformatted(g_ask->text.c_str());
            ui::Spacing();
            bool close = false;
            if (ui::Button("Yes", { 120.0f, 0.0f })) {
                if (g_ask->yes)
                    g_ask->yes();
                close = true;
            }
            ui::SameLine();
            if (ui::Button("No", { 120.0f, 0.0f }) || ui::IsKeyPressed(ui::ImGuiKey_Escape, false))
                close = true;
            if (close) {
                g_ask.reset();
                ui::CloseCurrentPopup();
            }
            ui::EndPopup();
        }

        namespace detail
        {
            void BeginPage(int a_page)
            {
                g_page = a_page;
                g_card.clear();
                g_inCard = false;
                g_colsOpen = false;
                g_reopenCols = false;
            }

            int CurrentPage() { return g_page; }
            bool Collecting() { return g_collect; }
            void SetCollecting(bool a_on) { g_collect = a_on; }
            const std::vector<SearchEntry>& Index() { return g_index; }
            void SetJump(const SearchEntry& a_entry) { g_jump = a_entry; }
            const SearchEntry* Jump() { return g_jump ? &*g_jump : nullptr; }
            void ClearJump() { g_jump.reset(); }

            void ResetQuestions()
            {
                g_ask.reset();
                g_askOpen = false;
                g_confirmed.clear();
            }
        }
    }
}
