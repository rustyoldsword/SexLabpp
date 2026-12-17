// Dwemer: menu — page "Sex Diary" (spec §4 item 10): the statistics of the tracked actors, as the MCM page showed them.
// The statistics are read in a main-thread task into a copy the render thread draws; the two writes (sexuality, reset)
// run in main-thread tasks on Registry::Statistics, as sslActorStats.SetLegacyStatistic / SexLabStatistics.ResetStatistics do.
// The left item of the SMF section is registered once with the title "Sex Diary"; "Sex Journal" (male player) is only
// the page header.
#include "Menu/DiaryRules.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Papyrus/sslActorStats.h"
#include "Registry/Define/Sex.h"
#include "Registry/Stats.h"
#include "Thread/Interface/Pult/PultStyle.h"

#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>

namespace Menu::Pages
{
    namespace
    {
        namespace ui = ImGuiMCP;
        using StatID = Registry::Statistics::ActorStats::StatisticID;

        constexpr std::uint64_t kRefreshMs = 1000;
        constexpr std::size_t kStatCount = 16;  // ids 0..15 of SexLabStatistics.GetStatistic (the legacy diary rows)

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        struct ActorEntry
        {
            RE::FormID id{ 0 };
            std::string name;
        };

        struct Snapshot
        {
            std::uint64_t serial{ 0 };
            bool playerMale{ false };            // the title "Sex Journal"
            std::vector<ActorEntry> actors;      // GetAllTrackedUniqueActorsSorted order (player first)
            RE::FormID selected{ 0 };            // the actor the values below belong to
            std::array<float, kStatCount> stats{};
            std::string lastScene;               // "Never" or the date
            int sexuality{ 0 };                  // 0 hetero, 1 homo, 2 bi
            bool selectedMale{ false };          // Gay / Lesbian
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::atomic_uint64_t g_serial{ 0 };
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };

        // Render thread: the actor the user picked (0 = the first one).
        RE::FormID g_actorId{ 0 };
        char g_filter[64]{};

        // A sexuality the user just picked shows until a snapshot taken after the write arrives.
        struct Pending
        {
            RE::FormID actor{ 0 };
            int kind{ 0 };
            std::uint64_t stamp{ 0 };
        };
        Pending g_pending;
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageSexDiary, applied by the render thread

        Rules::GameClock ReadClock()  // main thread
        {
            Rules::GameClock clock;
            if (const auto calendar = RE::Calendar::GetSingleton()) {
                clock.daysPassed = calendar->GetDaysPassed();
                clock.day = static_cast<int>(calendar->GetDay());
                clock.month = static_cast<int>(calendar->GetMonth());
                clock.year = static_cast<int>(calendar->GetYear());
                clock.dayOfWeek = static_cast<int>(calendar->GetDayOfWeek());
                clock.hour = calendar->GetHour();
            }
            return clock;
        }

        std::shared_ptr<const Snapshot> Read(RE::FormID a_actor, std::uint64_t a_serial)  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            snap->serial = a_serial;
            if (const auto player = RE::PlayerCharacter::GetSingleton()) {
                const auto base = player->GetActorBase();
                snap->playerMale = base && base->GetSex() == RE::SEX::kMale;
            }
            const auto tracked = Papyrus::ActorStats::GetAllTrackedUniqueActorsSorted(nullptr);
            RE::Actor* selected = nullptr;  // the picked actor, else the first one
            for (const auto actor : tracked) {
                if (!actor)
                    continue;
                snap->actors.push_back({ actor->GetFormID(), actor->GetDisplayFullName() });
                if (!selected || actor->GetFormID() == a_actor)
                    selected = actor;
            }
            if (!selected)
                return snap;

            auto& stats = Registry::Statistics::StatisticsData::GetSingleton()->GetStatistics(selected);
            snap->selected = selected->GetFormID();
            for (std::size_t i = 0; i < kStatCount; ++i)
                snap->stats[i] = stats.GetStatistic(static_cast<StatID>(i));
            snap->lastScene = Rules::GameTimeText(snap->stats[StatID::LastUpdate_GameTime], ReadClock());
            snap->sexuality = Papyrus::ActorStats::MapSexuality(nullptr, stats.GetStatistic(StatID::Sexuality));
            snap->selectedMale = Registry::GetSex(selected, true) == Registry::Sex::Male;
            return snap;
        }

        bool HaveSnapshot()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot != nullptr;
        }

        // a_force: also while an earlier refresh is queued (after a write of ours, which its snapshot may predate).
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
            const auto serial = ++g_serial;
            SKSE::GetTaskInterface()->AddTask([actor = g_actorId, serial, a_force]() {
                auto snap = Read(actor, serial);
                {
                    std::scoped_lock lock(g_lock);
                    if (!g_snapshot || g_snapshot->serial < serial)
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

        // ------------------------------------------------------------------ writes (main thread)
        void SetSexuality(RE::FormID a_actor, int a_kind)
        {
            g_pending = { a_actor, a_kind, ++g_serial };
            SKSE::GetTaskInterface()->AddTask([a_actor, a_kind]() {
                const auto actor = RE::TESForm::LookupByID<RE::Actor>(a_actor);
                if (!actor) {
                    logger::warn("SKSE menu: actor {:08X} is gone, sexuality not changed", a_actor);
                    return;
                }
                Papyrus::ActorStats::SetLegacyStatistic(RE::BSScript::Internal::VirtualMachine::GetSingleton(), 0, nullptr, actor,
                    Rules::kLegacySexualityStat, Rules::LegacySexualityValue(a_kind));
            });
            Refresh(true);
        }

        void ResetStatistics(RE::FormID a_actor)
        {
            SKSE::GetTaskInterface()->AddTask([a_actor]() {
                const auto actor = RE::TESForm::LookupByID<RE::Actor>(a_actor);
                if (!actor) {
                    logger::warn("SKSE menu: actor {:08X} is gone, statistics not reset", a_actor);
                    return;
                }
                Registry::Statistics::StatisticsData::GetSingleton()->DeleteStatistics(actor->GetFormID());
            });
            Refresh(true);
        }

        // ------------------------------------------------------------------ texts
        constexpr const char* kResetTip =
            "Deletes the actor from the statistics registry, which resets all sexual experience and stats of this actor, the "
            "default and the custom ones.";

        const char* XpTitle(float a_xp)
        {
            static const std::array<const char*, 7> keys{ "$SSL_Unskilled", "$SSL_Novice", "$SSL_Apprentice", "$SSL_Journeyman", "$SSL_Expert",
                "$SSL_Master", "$SSL_GrandMaster" };
            static const std::array<const char*, 7> english{ "Unskilled", "Novice", "Apprentice", "Journeyman", "Expert", "Master",
                "Grand Master" };
            const auto i = static_cast<std::size_t>(Rules::XpLevel(a_xp));
            return Tr(keys[i], english[i]);
        }

        const char* SexualityName(int a_kind, bool a_male)
        {
            switch (a_kind) {
            case 0:
                return Tr("$SSL_Heterosexual", "Heterosexual");
            case 1:
                return a_male ? Tr("$SSL_Gay", "Gay") : Tr("$SSL_Lesbian", "Lesbian");
            default:
                return Tr("$SSL_Bisexual", "Bisexual");
            }
        }

        const char* StatLabel(int a_id)
        {
            static const std::array<std::string, kStatCount> keys = [] {
                std::array<std::string, kStatCount> out;
                for (std::size_t i = 0; i < kStatCount; ++i)
                    out[i] = std::format("$SSL_Statistic_{}", i);
                return out;
            }();
            static const std::array<const char*, kStatCount> english{ "", "", "Vaginal Experience", "Anal Experience", "Oral Experience",
                "Partners: Male", "Partners: Female", "Partners: Futa", "Partners: Creature", "Times Oral", "Times Vaginal", "Times Anal",
                "Times Masturbated", "Times Submissive", "Times Dominant", "Times Total" };
            const auto i = static_cast<std::size_t>(a_id);
            return Tr(keys[i].c_str(), english[i]);
        }

        bool Matches(const std::string& a_name, const char* a_filter)
        {
            if (!*a_filter)
                return true;
            const std::string_view filter{ a_filter };
            return std::ranges::search(a_name, filter, [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); })
                       .begin() != a_name.end();
        }

        // ------------------------------------------------------------------ cards
        void ActorCard(const Snapshot& a_snap, bool a_collecting)
        {
            const auto selected = std::ranges::find(a_snap.actors, a_snap.selected, &ActorEntry::id);
            const std::string name = selected != a_snap.actors.end() ? selected->name : std::string{};

            W::Custom(nullptr, Tr("$SSL_StatSelectingMenu", "Viewing Statistics"),
                Tr("$SSL_StatSelectingMenuHighlight", "The currently selected Reference which's statistics are being displayed."), false,
                [&](float) {
                    if (!ui::BeginCombo("##actor", name.c_str()))
                        return;
                    ui::InputTextWithHint("##filter", "Search", g_filter, sizeof(g_filter));
                    MenuShell::GetSingleton().NoteTextInput(ui::IsItemActive());
                    for (std::size_t i = 0; i < a_snap.actors.size(); ++i) {
                        const auto& entry = a_snap.actors[i];
                        if (!Matches(entry.name, g_filter))
                            continue;
                        ui::PushID(static_cast<int>(i));
                        if (ui::Selectable(entry.name.c_str(), entry.id == a_snap.selected) && entry.id != a_snap.selected) {
                            g_actorId = entry.id;
                            Refresh(true);
                        }
                        ui::PopID();
                    }
                    ui::EndCombo();
                });

            int kind = a_snap.sexuality;
            if (g_pending.actor == a_snap.selected && a_snap.serial < g_pending.stamp)
                kind = g_pending.kind;
            const std::array<const char*, 3> names{ SexualityName(0, a_snap.selectedMale), SexualityName(1, a_snap.selectedMale),
                SexualityName(2, a_snap.selectedMale) };
            W::Custom(nullptr, Tr("$SSL_Sexuality", "Sexuality"), Tr("$SSL_SexualityHighlight", "Change this actor's sexuality."), false,
                [&](float) {
                    if (!ui::BeginCombo("##sexuality", names[static_cast<std::size_t>(std::clamp(kind, 0, 2))]))
                        return;
                    for (int i = 0; i < 3; ++i) {
                        if (ui::Selectable(names[static_cast<std::size_t>(i)], i == kind) && i != kind && !a_collecting)
                            SetSexuality(a_snap.selected, i);
                    }
                    ui::EndCombo();
                });

            // The question names the actor and the Yes acts on the actor captured here, not on the selection of a later frame.
            // The button is the danger button of W::Button, with the question asked here.
            if (a_collecting) {
                W::Button("Reset statistics", kResetTip, true);  // registers the row for the search
            } else {
                const auto& palette = Thread::Interface::Pult::Style::Theme();
                ui::PushStyleColor(ui::ImGuiCol_Button, palette.danger.fill);
                ui::PushStyleColor(ui::ImGuiCol_ButtonHovered, palette.danger.hovered);
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.danger.text);
                const bool clicked = W::Button("Reset statistics", kResetTip, false);
                ui::PopStyleColor(3);
                if (clicked && a_snap.selected != 0) {
                    const auto actor = a_snap.selected;
                    W::Ask(std::format("Reset statistics of {}?\n\n{}", name.empty() ? "this actor" : name, kResetTip),
                        [actor]() { ResetStatistics(actor); });
                }
            }
        }

        void StatRows(const Snapshot& a_snap, int a_first, int a_last, bool a_xp)
        {
            for (int i = a_first; i <= a_last; ++i) {
                const float value = a_snap.stats[static_cast<std::size_t>(i)];
                W::ReadOnly(StatLabel(i), a_xp ? XpTitle(value) : std::format("{}", static_cast<int>(value)).c_str());
            }
        }
    }

    void ResetPageSexDiary()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderSexDiary()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded: the picked actor and sexuality belong to the old one
            g_actorId = 0;
            g_pending = {};
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kSexDiary];
        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        static const Snapshot kEmpty;
        const Snapshot& snap = current ? *current : kEmpty;

        // The page header carries the wording; the registered title of the left item cannot change (spec: male player = Journal).
        PageHeader(kSexDiary, info.icon, snap.playerMale ? Tr("$SSL_SexJournal", "Sex Journal") : Tr("$SSL_SexDiary", info.title),
            info.hasReset);

        if (!collecting && !current) {
            W::Note("Loading...");
            return;
        }
        if (!collecting && snap.actors.empty()) {
            if (W::BeginCard(info.icon, "Statistics")) {
                W::Note("No actor has statistics yet. They appear here after the first scene.");
                W::EndCard();
            }
            return;
        }

        W::BeginColumns();

        if (W::BeginCard(info.icon, "Actor")) {
            ActorCard(snap, collecting);
            W::EndCard();
        }
        if (W::BeginCard(Icon::scenes, Tr("$SSL_Statistics", "Statistics"))) {
            W::ReadOnly(Tr("$SSL_LastTimeInScene", "Date of last Scene"), snap.lastScene.c_str());
            W::ReadOnly(Tr("$SSL_TimeInScenes", "Time spent in Scenes"),
                Rules::ParseTime(static_cast<int>(snap.stats[StatID::SecondsInScene])).c_str());
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::enjoyment, "Experience")) {
            StatRows(snap, StatID::XP_Vaginal, StatID::XP_Oral, true);
            W::EndCard();
        }
        if (W::BeginCard(Icon::matchmaker, "Partners")) {
            StatRows(snap, StatID::PartnersMale, StatID::PartnersCreature, false);
            W::EndCard();
        }
        if (W::BeginCard(Icon::animations, "Times")) {
            StatRows(snap, StatID::TimesOral, StatID::TimesTotal, false);
            W::EndCard();
        }

        W::EndColumns();
    }
}
