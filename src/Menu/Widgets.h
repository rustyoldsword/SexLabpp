#pragma once
// Dwemer: menu — the controls of the settings pages. A row: label on the left, control on the right, tooltip on
// hover, greyed when disabled. Every row adds itself to the search index the first time it is drawn (a hidden
// "collect" pass draws every page once, so the search knows all pages before they were opened). Value widgets
// return true when the user changed the value; the write itself goes through Menu::Actions.
#include "Menu/SearchIndex.h"

#include <functional>
#include <span>
#include <string>

namespace Menu
{
    // Translated text of a stock P+ "$SSL_..." key (cached), a_english when the key is unknown.
    const char* Tr(const char* a_key, const char* a_english);

    namespace W
    {
        bool Toggle(const char* setting, const char* label, const char* tip, bool disabled = false);
        bool SliderF(const char* setting, const char* label, float min, float max, float step, const char* fmt, const char* tip,
            bool disabled = false);
        bool SliderI(const char* setting, const char* label, int min, int max, int step, const char* fmt, const char* tip,
            bool disabled = false);
        bool Combo(const char* setting, const char* label, std::span<const char* const> items, const char* tip, bool disabled = false);
        // Slider of a 0..1 float setting shown as a real percentage ("70%"), a_step as a fraction (0.05 = 5%).
        bool SliderPercent(const char* setting, const char* label, float step, const char* tip, bool disabled = false);
        // A row with a control of the page's own (combo over cached game data, text field). a_draw gets the control
        // width and is called with the control position already set; it is not called in the collect pass.
        // a_setting registers the row for search and "Reset page" (nullptr for user data that a reset must not touch).
        void Custom(const char* setting, const char* label, const char* tip, bool disabled, const std::function<void(float)>& draw,
            const char* sub = nullptr);
        // Hotkey: name button (click, then press), x clears (not on mandatory keys), reset arrow when != default,
        // "(!)" and "Also on this key" on a conflict, Yes/No before binding a taken key. a_sub: grey line under the label.
        bool Key(const char* setting, const char* label, const char* sub, const char* tip, bool disabled = false);
        // Key plus three small buttons Mouse 1 / 2 / 3 (stored as 256 / 257 / 258): the left and right button cannot be
        // captured (they drive the menu), so the enjoyment-game keys take them from here.
        bool KeyMouse(const char* setting, const char* label, const char* sub, const char* tip, bool disabled = false);
        // danger: Yes/No first; then true in the frame after "Yes".
        bool Button(const char* label, const char* tip, bool danger = false);
        void ReadOnly(const char* label, const char* value);
        void Note(const char* text);

        // if (BeginCard(...)) { rows; EndCard(); }  fullWidth: spans both columns (an open column pair is closed
        // before it and reopened after it). highlight: gold frame (the card the page is about).
        bool BeginCard(const char* icon, const char* title, bool fullWidth = false, bool highlight = false);
        void EndCard();

        // Two columns of cards; one when the window is narrower than ~760 px.
        void BeginColumns();
        void NextColumn();
        void EndColumns();

        // Yes/No modal; Esc = No. DrawAsk once a frame after the page (the page entry does it).
        void Ask(std::string text, std::function<void()> onYes);
        void DrawAsk();

        // The current page / card (rows register under them) and the collect pass.
        namespace detail
        {
            void BeginPage(int a_page);
            int CurrentPage();
            bool Collecting();
            void SetCollecting(bool a_on);
            const std::vector<SearchEntry>& Index();

            // Search hit clicked: scroll to that row when its page is drawn.
            void SetJump(const SearchEntry& a_entry);
            const SearchEntry* Jump();
            void ClearJump();

            // Drops an open Yes/No and a danger button's pending "Yes" (menu closed, page changed).
            void ResetQuestions();
        }
    }
}
