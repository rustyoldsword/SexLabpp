#include "Menu/MenuShell.h"

#include "Menu/Actions.h"
#include "Menu/KeyNames.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Thread/Interface/Pult/PultStyle.h"
#include "Thread/Interface/UI/Theme.h"
#include "Util/Script.h"

#include <format>

// Dwemer: menu
namespace Menu
{
    namespace
    {
        namespace ui = ImGuiMCP;
        namespace Style = Thread::Interface::Pult::Style;

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        bool Same(std::string_view a_lhs, std::string_view a_rhs)
        {
            return a_lhs.size() == a_rhs.size() && _strnicmp(a_lhs.data(), a_rhs.data(), a_lhs.size()) == 0;
        }

        std::string SmfIni(const char* a_key, const char* a_default)
        {
            char value[64]{};
            const auto ini = (std::filesystem::current_path() / "Data/SKSE/Plugins/SKSEMenuFramework.ini").string();
            GetPrivateProfileStringA("General", a_key, a_default, value, sizeof(value), ini.c_str());
            return value;
        }

        std::int32_t CodeOfName(const std::string& a_name, std::int32_t a_first, std::int32_t a_last)
        {
            for (std::int32_t c = a_first; c <= a_last; ++c) {
                if (const char* key = KeyName(c); key && _stricmp(key, a_name.c_str()) == 0)
                    return c;
            }
            return 0;
        }

        // SKSEMenuFramework.ini [General] ToggleKey, by name ("F1"); F1 when unreadable. Never captured.
        std::int32_t SmfToggleKey()
        {
            static const std::int32_t code = [] {
                const auto c = CodeOfName(SmfIni("ToggleKey", "F1"), 1, 255);
                return c ? c : 0x3B;
            }();
            return code;
        }

        // [General] ToggleKeyGamePad ("LB", 266+ code); 0 when its mode is OFF or the name is unknown. Never captured.
        std::int32_t SmfPadToggleKey()
        {
            static const std::int32_t code = [] {
                if (_stricmp(SmfIni("ToggleModeGamePad", "DOUBLEPRESS").c_str(), "OFF") == 0)
                    return 0;
                return CodeOfName(SmfIni("ToggleKeyGamePad", "LB"), 266, 281);
            }();
            return code;
        }

        // Keys a capture may take: never left/right click, the wheel or a menu toggle key of SMF.
        bool Capturable(std::int32_t a_code)
        {
            return IsCapturable(a_code, SmfToggleKey()) && (SmfPadToggleKey() == 0 || a_code != SmfPadToggleKey());
        }

        void ReadKeyboard(std::array<bool, 256>& a_out)
        {
            a_out.fill(false);
            auto* devices = RE::BSInputDeviceManager::GetSingleton();
            auto* keyboard = devices ? devices->GetKeyboard() : nullptr;
            if (!keyboard)
                return;
            const auto& keys = keyboard->GetRuntimeData().curState;  // DirectInput state; IsPressed() would link the device vtable
            for (std::size_t c = 1; c < 256; ++c)
                a_out[c] = (keys[c] & 0x80) != 0;
        }

        bool ReadSexLabEnabled()  // main thread
        {
            const auto quest = GameForms::ConfigQuest;  // SexLabQuestFramework, holds the SexLabFramework script
            if (!quest)
                return false;
            const auto object = Script::GetScriptObject(quest, "SexLabFramework");
            return object && _stricmp(object->currentState.c_str(), "Enabled") == 0;
        }

        // ------------------------------------------------------------------ pages
        bool g_indexed{ false };  // render thread: the collect pass ran

        void DrawInitPage(int a_page)
        {
            const auto& info = Pages::kPages[static_cast<std::size_t>(a_page)];
            const auto& palette = Style::Theme();
            ui::PushStyleColor(ui::ImGuiCol_Text, palette.goldLight);
            ui::TextUnformatted(info.title);
            ui::PopStyleColor();
            ui::Spacing();
            if (W::BeginCard(Pages::Icon::maintenance, "SexLab is being initialised...")) {
                W::Note("The settings appear here as soon as SexLab has finished setting itself up (the first seconds of a new game).");
                ui::Spacing();
                for (const auto& [name, found] : Requirements()) {
                    SKSEMenuFramework::PushFont(Thread::Interface::UI::Theme::Icon::solidFont);
                    ui::PushStyleColor(ui::ImGuiCol_Text, found ? palette.gold : palette.danger.text);
                    ui::TextUnformatted(found ? "\xEF\x80\x8C" : "\xEF\x80\x8D");  // U+F00C check, U+F00D xmark
                    ui::PopStyleColor();
                    FontAwesome::Pop();
                    ui::SameLine();
                    ui::TextUnformatted(name);
                }
                W::EndCard();
            }
        }

        // Draws every page once, invisibly, so the search knows the rows of pages not opened yet.
        void CollectIndex(int a_page)
        {
            g_indexed = true;
            W::detail::SetCollecting(true);
            ui::BeginChild("##slpp_collect", { 1.0f, 1.0f });
            for (int i = 0; i < Pages::kCount; ++i) {
                W::detail::BeginPage(i);
                Pages::kPages[static_cast<std::size_t>(i)].render();
            }
            ui::EndChild();
            W::detail::SetCollecting(false);
            W::detail::BeginPage(a_page);
        }

        void DrawPage(int a_page)
        {
            auto& shell = MenuShell::GetSingleton();
            shell.PageDrawn(a_page);
            W::detail::BeginPage(a_page);
            if (!shell.Ready()) {
                DrawInitPage(a_page);  // no widget of the page runs: no write before SexLab is set up
            } else {
                Pages::kPages[static_cast<std::size_t>(a_page)].render();
                W::EndColumns();  // a page that left its columns open
                if (!g_indexed)
                    CollectIndex(a_page);
                W::DrawAsk();  // only while ready: a question must not act before SexLab is set up
            }
            shell.EndFrame();
        }

        template <std::size_t N>
        void __stdcall PageEntry()
        {
            DrawPage(static_cast<int>(N));
        }

        template <std::size_t... I>
        constexpr auto PageEntries(std::index_sequence<I...>)
        {
            return std::array<SKSEMenuFramework::Model::RenderFunction, sizeof...(I)>{ &PageEntry<I>... };
        }

        // ------------------------------------------------------------------ header search (render thread)
        char g_search[128]{};
        std::string g_lastQuery;
        std::size_t g_lastIndexSize{ 0 };
        std::vector<std::size_t> g_hits;
    }

    MenuShell& MenuShell::GetSingleton()
    {
        static MenuShell singleton;
        return singleton;
    }

    MenuShell::MenuShell() :
        _text([](bool a_on) {
            if (auto* controls = RE::ControlMap::GetSingleton())
                controls->AllowTextInput(a_on);
        })
    {}

    bool MenuShell::Register()
    {
        if (_active)
            return true;
        if (!SKSEMenuFramework::IsInstalled() ||
            !GetMenuFrameworkFunction<SKSEMenuFramework::Model::AddSectionItemFunction>("AddSectionItem")) {
            logger::warn("SKSE menu: SMF missing or without AddSectionItem, MCM stays");
            return false;
        }
        static constexpr auto entries = PageEntries(std::make_index_sequence<Pages::kCount>{});
        SKSEMenuFramework::SetSection("SexLab P++");
        for (std::size_t i = 0; i < entries.size(); ++i)
            SKSEMenuFramework::AddSectionItem(Pages::kPages[i].title, entries[i]);
        SKSEMenuFramework::AddInputEvent(OnInput);
        SKSEMenuFramework::AddEvent(OnEvent, 0.0f);
        _active = true;
        logger::info("SKSE menu: registered {} pages", entries.size());
        return true;
    }

    bool MenuShell::Open() const
    {
        return NowMs() - _lastDrawMs.load() < KeyCapture::kStaleMs;
    }

    void MenuShell::PageDrawn(int a_page)
    {
        const auto now = NowMs();
        _lastDrawMs = now;
        const bool opening = !_open.exchange(true);
        Style::CaptureTheme();
        if (_resetQuestions.exchange(false))  // set by Closed() on another thread; the questions live on this one
            W::detail::ResetQuestions();
        if (_page != a_page) {
            if (_page >= 0) {  // another page: what the old one held ends
                CancelCapture();
                SetTextInput(false);
                W::detail::ResetQuestions();
            }
            _page = a_page;
        }
        {
            std::scoped_lock lock(_captureLock);
            _capture.OnPageDrawn(now);
        }
        PollKeyboard();
        if ((opening || now - _lastReadyPollMs >= 500) && !_readyQueued.exchange(true)) {
            _lastReadyPollMs = now;
            SKSE::GetTaskInterface()->AddTask([this]() {
                const bool ready = ReadSexLabEnabled();
                if (ready != _ready.exchange(ready))
                    logger::info("SKSE menu: SexLab {}", ready ? "ready" : "not ready (initialising)");
                _readyQueued = false;
            });
        }
    }

    void MenuShell::ResetForLoad()
    {
        _ready = false;
        Actions::DropOnClose();  // Dwemer: menu — a test queued before a load must not run in the next session
        // the snapshots and picks of the old save must not be drawn (or written to) for the new one
        Pages::ResetPageScenes();
        Pages::ResetPageSound();
        Pages::ResetPageStripping();
        Pages::ResetPageAnimations();
        Pages::ResetPageExpressions();
        Pages::ResetPagePatches();
        Pages::ResetPageSexDiary();
        Pages::ResetPageMaintenance();
    }

    void MenuShell::EndFrame()
    {
        SetTextInput(_textActiveThisFrame);
        _textActiveThisFrame = false;
    }

    void MenuShell::SetTextInput(bool a_on)
    {
        std::scoped_lock lock(_textLock);
        _text.Set(a_on);
    }

    void MenuShell::Closed()
    {
        if (!_open.exchange(false))
            return;
        CancelCapture();
        SetTextInput(false);
        _resetQuestions = true;  // an open Yes/No or a confirmed danger button does not outlive the menu
        _ready = false;          // a load or a new game may follow: the initialising card until the next poll
        Actions::FlushIfDirty();
        Actions::RunOnClose();  // Dwemer: menu — the expression test asked for on the Expressions page
        Actions::Papyrus("ConfigClose");
    }

    // ---------------------------------------------------------------------- key capture
    void MenuShell::BeginCapture(std::string_view a_setting)
    {
        std::array<bool, 256> held{};
        ReadKeyboard(held);
        std::vector<std::int32_t> codes;
        for (std::int32_t c = 1; c < 256; ++c) {
            if (held[static_cast<std::size_t>(c)])
                codes.push_back(c);
        }
        std::scoped_lock lock(_captureLock);
        _capture.Begin(a_setting, codes, NowMs());
        _captured.reset();
        _keysBefore = held;
    }

    void MenuShell::CancelCapture()
    {
        std::scoped_lock lock(_captureLock);
        _capture.Cancel();
        _captured.reset();
    }

    bool MenuShell::Capturing(std::string_view a_setting)
    {
        std::scoped_lock lock(_captureLock);
        return _capture.Active() && Same(_capture.Setting(), a_setting);
    }

    std::optional<std::int32_t> MenuShell::TakeCaptured(std::string_view a_setting)
    {
        std::scoped_lock lock(_captureLock);
        if (!_captured || !Same(_captured->first, a_setting))
            return std::nullopt;
        const auto code = _captured->second;
        _captured.reset();
        return code;
    }

    void MenuShell::FeedKey(std::int32_t a_code, bool a_down)
    {
        if (!a_down) {
            _capture.OnKeyUp(a_code);
            return;
        }
        const std::string setting(_capture.Setting());
        if (const auto value = _capture.OnKeyDown(a_code))
            _captured.emplace(setting, *value);
    }

    // Render thread: the fallback reader, for when SMF's input callback does not deliver.
    void MenuShell::PollKeyboard()
    {
        std::array<bool, 256> now{};
        {
            std::scoped_lock lock(_captureLock);
            if (!_capture.Active()) {
                _keysBefore.fill(false);
                return;
            }
        }
        ReadKeyboard(now);
        std::scoped_lock lock(_captureLock);
        for (std::int32_t c = 1; c < 256 && _capture.Active(); ++c) {
            const auto i = static_cast<std::size_t>(c);
            if (now[i] && !_keysBefore[i]) {
                if (Capturable(c))
                    FeedKey(c, true);
            } else if (!now[i] && _keysBefore[i]) {
                FeedKey(c, false);
            }
        }
        _keysBefore = now;
    }

    // Input thread. Swallows keys only while a capture waits (or its key is not yet taken by the page).
    bool __stdcall MenuShell::OnInput(RE::InputEvent* a_event)
    {
        auto& shell = GetSingleton();
        if (!shell.Open()) {  // no page drawn for 500 ms: the close event was missed
            shell.Closed();
            return false;
        }
        std::scoped_lock lock(shell._captureLock);
        shell._capture.Tick(NowMs());
        if (!shell._capture.Active() && !shell._captured)
            return false;
        bool swallow = false;
        for (auto* event = a_event; event; event = event->next) {
            const auto* button = event->AsButtonEvent();
            if (!button)
                continue;
            const auto id = static_cast<std::int32_t>(button->GetIDCode());
            std::int32_t code = 0;
            switch (button->GetDevice()) {
            case RE::INPUT_DEVICE::kKeyboard:
                code = id;
                break;
            case RE::INPUT_DEVICE::kMouse:
                code = id + 256;  // left / right / wheel are refused by IsCapturable: they drive the menu
                break;
            case RE::INPUT_DEVICE::kGamepad:
                code = static_cast<std::int32_t>(SKSE::InputMap::GamepadMaskToKeycode(static_cast<std::uint32_t>(id)));
                break;
            default:
                continue;
            }
            if (!Capturable(code))
                continue;
            swallow = true;
            if (!shell._capture.Active())
                continue;
            if (button->IsDown())
                shell.FeedKey(code, true);
            else if (button->IsUp())
                shell.FeedKey(code, false);
        }
        return swallow;
    }

    void __stdcall MenuShell::OnEvent(SKSEMenuFramework::Model::EventType a_type)
    {
        auto& shell = GetSingleton();
        if (a_type == SKSEMenuFramework::Model::EventType::kCloseMenu || !shell.Open())
            shell.Closed();
    }

    // ---------------------------------------------------------------------- header
    void PageHeader(int a_page, const char* a_icon, const char* a_title, bool a_hasReset)
    {
        W::detail::BeginPage(a_page);
        if (W::detail::Collecting())
            return;
        auto& shell = MenuShell::GetSingleton();
        const auto& palette = Style::Theme();
        const auto& index = W::detail::Index();

        SKSEMenuFramework::PushFont(Thread::Interface::UI::Theme::Icon::solidFont);
        ui::PushStyleColor(ui::ImGuiCol_Text, palette.gold);
        ui::AlignTextToFramePadding();
        ui::TextUnformatted(a_icon);
        ui::PopStyleColor();
        FontAwesome::Pop();
        ui::SameLine();
        ui::PushStyleColor(ui::ImGuiCol_Text, palette.goldLight);
        ui::TextUnformatted(a_title);
        ui::PopStyleColor();

        const float gap = ui::GetStyle()->ItemSpacing.x;
        const float resetWidth = a_hasReset ? ui::CalcTextSize("Reset page").x + ui::GetStyle()->FramePadding.x * 2.0f + gap : 0.0f;
        ui::SameLine(0.0f, gap * 4.0f);
        ui::SetNextItemWidth(std::clamp(ui::GetContentRegionAvail().x - resetWidth, 120.0f, 320.0f));
        ui::InputTextWithHint("##slpp_search", "Search all settings", g_search, sizeof(g_search));
        shell.NoteTextInput(ui::IsItemActive());
        if (a_hasReset) {
            ui::SameLine();
            if (ui::Button("Reset page")) {
                std::vector<std::string> settings;
                for (const auto& e : index) {
                    if (e.page == a_page && !e.setting.empty() && std::ranges::find(settings, e.setting) == settings.end())
                        settings.push_back(e.setting);
                }
                W::Ask(std::format("Reset the {} settings of the page \"{}\" to their defaults?\n"
                                   "Scene, voice and expression choices, strip rules and statistics are not touched.",
                           settings.size(), a_title),
                    [settings]() {
                        for (const auto& s : settings)
                            Actions::ResetToDefault(s);
                    });
            }
            if (ui::IsItemHovered())
                ui::SetTooltip("Every setting on this page back to its default, with the same effects as changing it by hand.");
        }

        // search: run again only when the text or the index changed, not every frame
        if (g_lastQuery != g_search || g_lastIndexSize != index.size()) {
            g_lastQuery = g_search;
            g_lastIndexSize = index.size();
            g_hits = Search(index, g_lastQuery);
        }
        if (g_search[0]) {
            if (g_hits.empty())
                ui::TextDisabled("No setting matches.");
            constexpr std::size_t kMaxHits = 40;
            for (std::size_t n = 0; n < g_hits.size() && n < kMaxHits; ++n) {
                const auto& e = index[g_hits[n]];
                const char* page = e.page >= 0 && e.page < Pages::kCount ? Pages::kPages[static_cast<std::size_t>(e.page)].title : "?";
                const auto text = e.card.empty() ? std::format("{} > {}##hit{}", page, e.label, n) :
                                                   std::format("{} > {} > {}##hit{}", page, e.card, e.label, n);
                if (ui::Selectable(text.c_str())) {
                    W::detail::SetJump(e);
                    g_search[0] = 0;
                }
                if (!e.tooltip.empty() && ui::IsItemHovered())
                    ui::SetTooltip("%s", e.tooltip.c_str());
            }
            if (g_hits.size() > kMaxHits)
                ui::TextDisabled("%zu more - type more words to narrow it down.", g_hits.size() - kMaxHits);
        }
        if (const auto* jump = W::detail::Jump(); jump && jump->page != a_page && jump->page >= 0 && jump->page < Pages::kCount) {
            ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
            ui::TextUnformatted(std::format("\"{}\" is on the page \"{}\" - open it in the list on the left.", jump->label,
                Pages::kPages[static_cast<std::size_t>(jump->page)].title)
                                    .c_str());
            ui::PopStyleColor();
        }
        ui::Separator();
        ui::Spacing();
    }

    std::span<const std::pair<const char*, bool>> Requirements()
    {
        static const std::vector<std::pair<const char*, bool>> rows = [] {
            const auto loaded = [](const char* a_dll) { return GetModuleHandleA(a_dll) != nullptr; };
            return std::vector<std::pair<const char*, bool>>{
                { "Skyrim Script Extender", true },
                { "SexLabUtil.dll", true },
                { "PapyrusUtil.dll", loaded("PapyrusUtil.dll") },
                { "RaceMenu", loaded("skee64.dll") },
                { "MfgFix NG", loaded("MfgFix.dll") },
                { "SKSE Menu Framework", loaded("SKSEMenuFramework.dll") },
                { "Procedural Penis Animations", loaded("AccuratePenetration.dll") },
            };
        }();
        return rows;
    }
}
