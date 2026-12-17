// Dwemer: menu — page "Maintenance" (spec §4 item 11), the MCM's Debug page: stop scenes, reinitialise, reset item rules,
// debug mode, the strap-on list, the system requirements and the registry counts. The strap-on list is a Papyrus property
// of the config quest: it is read in a main-thread task into a copy the render thread draws and changed through
// sslConfigMenu.SLPP_MenuAction ("RebuildStrapons", "RemoveStrapon").
#include "Menu/Actions.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Registry/Define/RaceKey.h"
#include "Registry/Library.h"
#include "Thread/Interface/Pult/PultStyle.h"
#include "Thread/Interface/UI/Theme.h"
#include "UserData/StripData.h"
#include "Util/Script.h"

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

        constexpr std::uint64_t kRefreshMs = 1000;
        constexpr std::uint64_t kPapyrusSettleMs = 1000;  // a Papyrus action changes the list a moment after it was queued

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        struct Strapon
        {
            std::string name;
            RE::FormID id{ 0 };  // 0 = an empty entry of the list
        };

        struct Snapshot
        {
            std::uint64_t takenMs{ 0 };
            bool hasList{ false };  // the config quest was found and Config.Strapons read
            std::vector<Strapon> strapons;
            std::size_t scenes{ 0 };
            std::size_t voices{ 0 };
            std::size_t expressions{ 0 };
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };
        std::uint64_t g_busyUntilMs{ 0 };  // render thread: strap-on buttons wait for a snapshot taken after this
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageMaintenance, applied by the render thread

        std::string FormName(const RE::TESForm* a_form)
        {
            if (!a_form)
                return "(missing)";
            const char* raw = a_form->GetName();
            std::string name = raw ? raw : "";
            return name.empty() ? std::format("{:08X}", a_form->GetFormID()) : name;
        }

        std::shared_ptr<const Snapshot> Read()  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            snap->takenMs = NowMs();
            if (const auto object = GameForms::ConfigQuest ? Script::GetScriptObject(GameForms::ConfigQuest, "sslSystemConfig") : nullptr) {
                snap->hasList = true;
                for (const auto form : Script::GetProperty<std::vector<RE::TESForm*>>(object, "Strapons"))
                    snap->strapons.push_back({ FormName(form), form ? form->GetFormID() : 0 });
            }
            const auto* library = Registry::Library::GetSingleton();
            snap->scenes = library->GetSceneCount();
            snap->voices = library->GetAllVoiceIds(Registry::RaceKey{ Registry::RaceKey::None }).size();
            library->ForEachExpression([&](const Registry::Expression&) {
                ++snap->expressions;
                return false;
            });
            return snap;
        }

        bool HaveSnapshot()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot != nullptr;
        }

        void Refresh(bool a_force = false)
        {
            const auto now = NowMs();
            if (!a_force) {
                if (HaveSnapshot() && now - g_lastRefreshMs < kRefreshMs)
                    return;
                if (g_refreshQueued.exchange(true))
                    return;
            }
            g_lastRefreshMs = now;
            SKSE::GetTaskInterface()->AddTask([a_force]() {
                auto snap = Read();
                {
                    std::scoped_lock lock(g_lock);
                    g_snapshot = std::move(snap);
                }
                if (!a_force)
                    g_refreshQueued = false;
            });
        }

        std::shared_ptr<const Snapshot> Current()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot;
        }

        // sslSystemConfig / UserData::StripData as ActorLib.ResetStripOverrides -> EraseStripAll does.
        void ResetItemRules()
        {
            SKSE::GetTaskInterface()->AddTask([]() { UserData::StripData::GetSingleton()->RemoveArmorAll(); });
        }

        // The script removes by form, so a late action cannot hit another entry; the buttons still wait for a newer snapshot
        // so the list shown is the changed one.
        void PapyrusOnList(const char* a_action, RE::FormID a_form)
        {
            Actions::Papyrus(a_action, 0, a_form);
            g_busyUntilMs = NowMs() + kPapyrusSettleMs;
            Refresh(true);
        }

        // ------------------------------------------------------------------ requirements (inventory §2.6)
        struct Requirement
        {
            const char* name;
            bool found;
            std::string detail;  // what was found, or why it fails
        };

        std::string Version(const SKSE::PluginInfo* a_info)
        {
            return a_info ? std::format("version {}", a_info->version) : "not found";
        }

        const std::vector<Requirement>& Requirements()
        {
            static const std::vector<Requirement> rows = [] {
                std::vector<Requirement> out;
                const auto plugin = [&](const char* a_name, std::initializer_list<const char*> a_plugins, const char* a_dll = nullptr) {
                    const SKSE::PluginInfo* info = nullptr;
                    for (const auto name : a_plugins) {
                        if ((info = SKSE::GetPluginInfo(name)))
                            break;
                    }
                    const bool found = info || (a_dll && GetModuleHandleA(a_dll));
                    out.push_back({ a_name, found, found ? (info ? Version(info) : std::string("loaded")) : std::string("not found") });
                };
                // SKSE: release index >= 60 (Papyrus: SKSE.GetScriptVersionRelease() >= 60).
                const auto release = SKSE::GetReleaseIndex();
                out.push_back({ "Skyrim Script Extender", release >= 60, std::format("release {}{}", release, release >= 60 ? "" : ", needs 60 or newer") });
                out.push_back({ "SexLabUtil.dll", true, "loaded" });
                // PapyrusUtil: the Papyrus check is its script version (>= 36); a DLL can only be found by name here.
                plugin("PapyrusUtil.dll", { "PapyrusUtil" }, "PapyrusUtil.dll");
                // RaceMenu: skee64 / skeevr (Papyrus also accepted NiOverride script version >= 7).
                plugin("RaceMenu", { "skee64", "skeevr" }, "skee64.dll");
                plugin("MfgFix NG", { "mfgfix" }, "MfgFix.dll");
                plugin("SKSE Menu Framework", { "SKSEMenuFramework" }, "SKSEMenuFramework.dll");
                plugin("Procedural Penis Animations", { "AccuratePenetration" }, "AccuratePenetration.dll");
                return out;
            }();
            return rows;
        }

        void DrawRequirements()
        {
            const auto& palette = Style::Theme();
            for (const auto& row : Requirements()) {
                SKSEMenuFramework::PushFont(Thread::Interface::UI::Theme::Icon::solidFont);
                ui::PushStyleColor(ui::ImGuiCol_Text, row.found ? palette.gold : palette.danger.text);
                ui::TextUnformatted(row.found ? "\xEF\x80\x8C" : "\xEF\x80\x8D");  // U+F00C check, U+F00D xmark
                ui::PopStyleColor();
                FontAwesome::Pop();
                ui::SameLine();
                ui::TextUnformatted(row.name);
                ui::SameLine();
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
                ui::TextUnformatted(std::format("({})", row.detail).c_str());
                ui::PopStyleColor();
            }
        }

        // ------------------------------------------------------------------ cards
        void StrapOnList(const Snapshot* a_snap, bool a_collecting)
        {
            if (W::Button(Tr("$SSL_RebuildStraponList", "Rebuild Strap-on List"),
                    Tr("$SSL_RebuildStraponListHighlight", "Updates the strap-ons list accessible to the framework")) &&
                !a_collecting)
                PapyrusOnList("RebuildStrapons", 0);
            if (a_collecting)
                return;
            if (!a_snap || !a_snap->hasList) {
                W::Note("The strap-on list is not available yet.");
                return;
            }
            if (a_snap->strapons.empty()) {
                W::Note(Tr("$SSL_NoStrapons", "Found no supported strap-on mods"));
                return;
            }
            const bool busy = a_snap->takenMs < g_busyUntilMs;
            ui::BeginDisabled(busy);
            for (std::size_t i = 0; i < a_snap->strapons.size(); ++i) {
                ui::PushID(static_cast<int>(i));
                ui::AlignTextToFramePadding();
                ui::TextUnformatted(a_snap->strapons[i].name.c_str());
                const char* label = Tr("$SSL_Remove", "Remove");
                const float width = ui::CalcTextSize(label).x + ui::GetStyle()->FramePadding.x * 2.0f;
                ui::SameLine(std::max(ui::GetCursorPosX(), ui::GetContentRegionMax().x - width));
                if (ui::Button(label))
                    PapyrusOnList("RemoveStrapon", a_snap->strapons[i].id);
                ui::PopID();
            }
            ui::EndDisabled();
        }
    }

    void ResetPageMaintenance()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderMaintenance()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded
            g_busyUntilMs = 0;
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kMaintenance];
        PageHeader(kMaintenance, info.icon, info.title, info.hasReset);

        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        const Snapshot* snap = current.get();

        W::BeginColumns();

        if (W::BeginCard(info.icon, "Framework")) {
            if (W::Button(Tr("$SSL_StopCurrentAnimations", "Stop Current Animations"),
                    Tr("$SSL_StopCurrentAnimationsHighlight", "Stops all active SexLab threads, regardless of player involvement"), true) &&
                !collecting)
                Actions::Papyrus("StopAll");
            if (W::Button(Tr("$SSL_CleanSystem", "Reinitialize Framework"),
                    Tr("$SSL_WarnCleanSystem",
                        "Running this will re-install the framework, resetting most script internal data. Do you want to continue?"),
                    true) &&
                !collecting)
                Actions::Papyrus("Reinit");
            W::Toggle("bDebugMode", Tr("$SSL_bDebugMode", "Debug Mode"),
                Tr("$SSL_bDebugModeHighlight",
                    "Enable extra logs for thread and scene info.\nThis can slow down the framework but may help troubleshooting issues."));
            W::EndCard();
        }

        if (W::BeginCard(Icon::stripping, "Item strip rules")) {
            if (W::Button("Reset item strip rules",
                    "Resets all custom strip settings set by the user: every Always Remove / Never Remove on an item. Rules of plugins "
                    "not loaded now are kept for when they come back.",
                    true) &&
                !collecting)
                ResetItemRules();
            W::EndCard();
        }

        if (W::BeginCard(Icon::matchmaker, Tr("$SSL_AvailableStrapons", "Available Strap-ons"))) {
            StrapOnList(snap, collecting);
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::patches, "System requirements")) {
            if (!collecting)
                DrawRequirements();
            W::EndCard();
        }

        if (W::BeginCard(Icon::animations, "Registry")) {
            if (collecting || !snap) {
                W::ReadOnly(Tr("$SSL_Animations", "Animations"), "");
                W::ReadOnly(Tr("$SSL_Voices", "Voices"), "");
                W::ReadOnly(Tr("$SSL_Expressions", "Expressions"), "");
            } else {
                W::ReadOnly(Tr("$SSL_Animations", "Animations"), std::format("{}", snap->scenes).c_str());
                W::ReadOnly(Tr("$SSL_Voices", "Voices"), std::format("{}", snap->voices).c_str());
                W::ReadOnly(Tr("$SSL_Expressions", "Expressions"), std::format("{}", snap->expressions).c_str());
            }
            W::EndCard();
        }

        W::EndColumns();
    }
}
