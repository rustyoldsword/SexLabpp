// Dwemer: menu — page "Dwemer Patches" (spec §4 item 9): the "Connected" bar, the scene pult card, the patch switches.
#include "Integration/Detect.h"
#include "Integration/IntegrationRules.h"
#include "Menu/Actions.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Thread/Interface/Pult/PultStyle.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>

namespace Menu::Pages
{
    namespace
    {
        namespace ui = ImGuiMCP;
        namespace Style = Thread::Interface::Pult::Style;

        constexpr std::uint64_t kRefreshMs = 3000;
        constexpr ui::ImU32 kWarn = IM_COL32(230, 150, 60, 255);  // orange: a warning of an integration line

        // ---- detection cache. Detect() reads game data, so it runs in a main-thread task; the render thread reads the copy.
        using Lines = std::vector<Integration::Line>;
        std::mutex g_lock;
        std::shared_ptr<const Lines> g_lines;  // null until the first detection finished
        std::uint64_t g_lastRefreshMs{ 0 };    // render thread
        std::atomic_bool g_refreshQueued{ false };
        bool g_showAll{ false };               // render thread
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPagePatches, applied by the render thread

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        std::shared_ptr<const Lines> Current()
        {
            std::scoped_lock lock(g_lock);
            return g_lines;
        }

        void Refresh()
        {
            const auto now = NowMs();
            if (Current() && now - g_lastRefreshMs < kRefreshMs)  // Dwemer: menu - read under the lock
                return;
            if (g_refreshQueued.exchange(true))
                return;
            g_lastRefreshMs = now;
            SKSE::GetTaskInterface()->AddTask([]() {
                auto lines = std::make_shared<const Lines>(Integration::BuildIntegrations(Integration::Detect()));
                {
                    std::scoped_lock lock(g_lock);
                    g_lines = std::move(lines);
                }
                g_refreshQueued = false;
            });
        }

        // One coloured piece of a flowing line: stays on the line while it fits, else starts the next one.
        void Piece(const std::string& a_text, ui::ImU32 a_color, float a_right, float a_lastRight)
        {
            const float gap = ui::GetStyle()->ItemSpacing.x;
            if (a_lastRight > 0.0f && a_lastRight + gap + ui::CalcTextSize(a_text.c_str()).x <= a_right)
                ui::SameLine(0.0f, gap);
            ui::PushStyleColor(ui::ImGuiCol_Text, a_color);
            ui::TextUnformatted(a_text.c_str());
            ui::PopStyleColor();
        }

        void ConnectedBar(const Lines& a_lines)
        {
            const auto& palette = Style::Theme();
            const auto names = Integration::ConnectedNames(a_lines);
            const float right = ui::GetCursorScreenPos().x + ui::GetContentRegionAvail().x;
            Piece("Connected:", palette.gold, right, 0.0f);
            float last = ui::GetItemRectMax().x;
            for (std::size_t i = 0; i < names.size(); ++i) {
                const bool missing = names[i].starts_with("! ");
                std::string text = missing ? names[i].substr(2) + " (missing)" : names[i];
                if (i + 1 < names.size())
                    text += ",";
                Piece(text, missing ? palette.danger.text : palette.text, right, last);
                last = ui::GetItemRectMax().x;
            }
            if (names.empty())
                Piece("nothing yet", palette.muted, right, last);
            ui::SameLine();
            if (ui::SmallButton(g_showAll ? "hide list##all" : std::format("all {}##all", a_lines.size()).c_str()))
                g_showAll = !g_showAll;
        }

        void FullList(const Lines& a_lines)
        {
            const auto& palette = Style::Theme();
            const float nameColumn = 230.0f;
            ui::Spacing();
            std::string group;
            for (const auto& line : a_lines) {
                if (line.group != group) {
                    group = line.group;
                    ui::Spacing();
                    ui::PushStyleColor(ui::ImGuiCol_Text, palette.goldLight);
                    ui::TextUnformatted(group.c_str());
                    ui::PopStyleColor();
                }
                const bool bad = line.required && !line.on;
                const float start = ui::GetCursorPosX();
                ui::PushStyleColor(ui::ImGuiCol_Text, bad ? palette.danger.text : (line.on ? palette.text : palette.muted));
                ui::TextUnformatted(std::format("  {}", line.name).c_str());
                ui::PopStyleColor();
                ui::SameLine(start + nameColumn);
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
                ui::TextWrapped("%s", line.detail.c_str());
                ui::PopStyleColor();
                if (!line.warning.empty()) {
                    ui::PushStyleColor(ui::ImGuiCol_Text, kWarn);
                    ui::TextWrapped("  %s", line.warning.c_str());
                    ui::PopStyleColor();
                }
            }
            ui::Spacing();
        }

        void Bar()
        {
            const auto lines = Current();
            if (!lines) {
                W::Note("Connected: checking...");
                return;
            }
            ConnectedBar(*lines);
            if (g_showAll)
                FullList(*lines);
            ui::Spacing();
        }

        // Texts of the MCM (RSOPatchInfo in sslConfigMenu.psc)
        constexpr const char* kTipPult =
            "Always-on scene control pult, bottom left. The mouse key switches mouse/camera without pausing; the SexLab P+ menu has "
            "its own key; the hide key hides all UI.\nOff: stock scene HUD. Applies from the next scene.";
        constexpr const char* kTipPetite =
            "Short adult actors (Petite) take part in scenes and get scenes tagged Petite, petite smf/msmf seating and Petite "
            "voices.\nOff: stock scale check and scene choice. Applies from the next scene.";
        constexpr const char* kTipHeels =
            "High heels in scenes: an actor standing on the feet keeps the heels and is scaled to the animation, everyone else has "
            "the heel lift removed; heels are not stripped.\nOff: stock scaling. Applies from the next scene.";
        constexpr const char* kTipDevices =
            "Scenes are chosen by the Devious Devices each actor wears (belt, plug, gag, bra, hobble dress, bound arms), with DD's "
            "own rules, so DD no longer ends or replaces the scene.\nOff: stock scene choice. Applies from the next scene.";
        constexpr const char* kTipStraponScenes =
            "A cast of women only is also offered the scenes with a male role; SexLab equips a strap-on for whoever plays it. "
            "Adult scenes only: Petite packs are never added.\nOff: only scenes made for women. Applies from the next scene.";
        constexpr const char* kTipStraponChance =
            "A cast of women only: how often a scene is played with a strap-on, the rest are lesbian scenes. One roll for the "
            "whole scene; Browse still lists both kinds.\nWhen the mod that starts the scene offers only one kind, that kind "
            "plays. Applies from the next scene.";
        constexpr const char* kTipEnjoyment =
            "Keeps the fraction of every enjoyment tick, so actors with a small gain (most male roles) no longer get stuck below "
            "orgasm.\nOff: stock enjoyment. Applies at once.";
        constexpr const char* kTipClothing =
            "Clothing tab in the scene HUD and the strip/redress rules of Wardrobe.yaml.\nOff: stock stripping, the tab is hidden. "
            "Applies from the next strip.";
        constexpr const char* kTipTNGGender =
            "Reads TNG_Gentlewoman when SexLab requests an actor's sex. No scanner or forced faction writes. Manual SexLab gender "
            "overrides take priority. Disable the standalone GenderBenderTNG scanner when using this integration.";
        constexpr const char* kTipTNGFuta =
            "On: a female-bodied actor with the TNG marker uses Male roles, like GenderBenderTNG. Off: uses SexLab Futa. Changes no "
            "race or body. Voice follows body sex separately. Applies to the next actor classification; existing threads keep their "
            "captured sex.";
        constexpr const char* kTipVoiceSync =
            "Keeps compatible saved voices. Replaces wrong-sex voices using body sex, independently of SexLab role gender. Syncs on "
            "new/load game, RaceMenu close and every voice request, including changes by other mods before the next scene.";
        constexpr const char* kTipStance =
            "After a scene the player's weapon stance is put back in order: a draw that got stuck without a ready animation graph "
            "is resynced, drift during the scene is reverted, and a weapon-draw block left behind after the scene is lifted.\n"
            "Off: none of that is done; a stuck draw and a leftover draw block are only written to the log as warnings.";
        constexpr const char* kTipTilt =
            "After a scene an actor whose body node was left rotated is straightened.\nOff: the rotation is left as it is; only a warning is written to the log.";
    }

    void ResetPagePatches()
    {
        {
            std::scoped_lock lock(g_lock);
            g_lines.reset();
        }
        g_resetPending = true;
    }

    void RenderPatches()
    {
        if (g_resetPending.exchange(false))  // another save was loaded: detect again
            g_lastRefreshMs = 0;
        const auto& info = kPages[kPatches];
        PageHeader(kPatches, info.icon, info.title, info.hasReset);

        if (!W::detail::Collecting()) {  // detection and the bar are not widgets: nothing for the hidden collect pass
            Refresh();
            Bar();
        }

        // Scene pult: first, full width, highlighted; everything but the master switch and the menu key greys out with it
        if (W::BeginCard(Icon::scenes, "Scene pult", true, true)) {
            W::Toggle("bPatchScenePult", "Use the scene pult", kTipPult);
            W::Note("Off: the stock P+ scene HUD comes back at once.");
            const bool off = !Actions::Get<bool>("bPatchScenePult");
            W::SliderF("fPultScale", "Pult size", 0.5f, 1.5f, 0.05f, "%.2f",
                "Size of the pult and the vials, on top of the HUD scale. The -/+ buttons on the pult change it too.", off);
            // Dwemer: menu - works with the pult off too (opens the stock menu, as the Mouse and camera key), so never greyed
            W::Key("iPultMenu", Menu::HotkeyLabel("iPultMenu"), nullptr,
                "Opens the stock SexLab P+ menu (the tabs on the right) from the pult. With the pult off it opens and "
                "closes the stock menu in the classic scene interface, as the Mouse and camera key does.");
            W::Key("iPultBrowse", Menu::HotkeyLabel("iPultBrowse"), nullptr, "Same as the Browse button of the pult, from the keyboard.", off);
            W::Key("iPultFreeze", Menu::HotkeyLabel("iPultFreeze"), nullptr, "Same as the Freeze / resume button of the pult, from the keyboard.", off);
            W::Key("iPultSpeedUp", Menu::HotkeyLabel("iPultSpeedUp"), nullptr, "Same as the speed-up button of the pult, from the keyboard.", off);
            W::Key("iPultSpeedDown", Menu::HotkeyLabel("iPultSpeedDown"), nullptr, "Same as the speed-down button of the pult, from the keyboard.", off);
            W::Key("iPultClimax", Menu::HotkeyLabel("iPultClimax"), nullptr, "Same as the Climax button of the pult, from the keyboard.", off);
            W::EndCard();
        }

        W::BeginColumns();
        if (W::BeginCard(Icon::animations, "Scenes")) {
            W::Toggle("bPatchPetite", "Petite profiles", kTipPetite);
            W::Toggle("bPatchHeels", "Heels compensation", kTipHeels);
            W::Toggle("bPatchDevices", "Devious Devices filter", kTipDevices);
            W::Toggle("bPatchStraponScenes", "Strap-on scenes", kTipStraponScenes);
            W::SliderI("iStraponSceneChance", "Strap-on chance", 0, 100, 5, "%d%%", kTipStraponChance,
                !Actions::Get<bool>("bPatchStraponScenes"));
            W::Toggle("bPatchEnjoyment", "Enjoyment fix", kTipEnjoyment);
            W::Toggle("bPatchClothing", "Clothing tab", kTipClothing);
            W::EndCard();
        }
        W::NextColumn();
        if (W::BeginCard(Icon::sound, "Gender, voice, after a scene")) {
            W::Toggle("bPatchTNGGender", "TNG gender", kTipTNGGender);
            W::Toggle("bTNGFutaAsMale", "TNG futa as male", kTipTNGFuta);
            W::Toggle("bPatchVoiceSexSync", "Voice sex sync", kTipVoiceSync);
            W::Toggle("bPatchStanceGuard", "Stance guard", kTipStance);
            W::Toggle("bPatchTiltGuard", "Tilt guard", kTipTilt);
            W::EndCard();
        }
        W::EndColumns();

        W::Note("All switches off = stock SexLab P+.");
    }
}
