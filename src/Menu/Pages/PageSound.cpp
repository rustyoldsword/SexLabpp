// Dwemer: menu — page "Sound and voices" (spec §4 item 4). The voice data (cached actors, voices per race) is read in a
// main-thread task into a copy the render thread draws; the writes call the registry behind the Papyrus natives
// (sslVoiceSlots.StoreVoice / DeleteVoice, sslBaseVoice.SetEnabled) directly.
#include "Menu/Actions.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Papyrus/sslObject/sslVoiceSlots.h"
#include "Registry/Define/RaceKey.h"
#include "Registry/Library.h"
#include "Thread/Interface/Pult/PultStyle.h"
#include "Util/Script.h"

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>

namespace Menu::Pages
{
    namespace
    {
        namespace ui = ImGuiMCP;

        constexpr std::uint64_t kRefreshMs = 1500;
        constexpr float kListHeight = 300.0f;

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

        struct VoiceEntry
        {
            std::string id;       // registry id
            std::string display;  // GetDisplayName(): the label, often a "$SSL_..." key for Tr()
            std::string tags;  // comma separated, for the tooltip
            bool enabled{ true };
        };

        struct RaceEntry
        {
            std::string key;
            int id{ 0 };  // $SSL_Race_<id>
        };

        struct Snapshot
        {
            std::uint64_t serial{ 0 };
            std::vector<ActorEntry> actors;           // player first, then the target, then the others (sslVoiceSlots order)
            RE::FormID actorId{ 0 };                  // the actor the two lists below belong to
            std::string savedVoice;                   // registry id, empty = random
            std::string savedDisplay;                 // its label (the saved voice may not fit the race filter)
            std::vector<VoiceEntry> actorVoices;      // voices that fit that actor's race
            std::vector<RaceEntry> races;
            std::string race;                         // the race the list below belongs to
            std::vector<VoiceEntry> raceVoices;
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::atomic_uint64_t g_serial{ 0 };
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };

        // Render thread: what the user picked.
        RE::FormID g_actorId{ 0 };
        std::string g_race;

        // A voice switch the user just made shows until a snapshot taken after the write arrives.
        struct Override
        {
            bool enabled{ true };
            std::uint64_t stamp{ 0 };
        };
        std::map<std::string, Override> g_overrides;
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageSound, applied by the render thread

        VoiceEntry MakeVoice(const Registry::Library* a_library, const RE::BSFixedString& a_id)
        {
            VoiceEntry entry;
            entry.id = a_id.c_str();
            entry.display = entry.id;
            if (const auto* voice = a_library->GetVoiceById(a_id)) {
                entry.display = voice->GetDisplayName().c_str();
                entry.enabled = voice->enabled;
                for (const auto& tag : voice->tags.AsVector())
                    entry.tags += (entry.tags.empty() ? "" : ", ") + std::string(tag.c_str());
            }
            return entry;
        }

        RE::Actor* TargetRef()  // main thread
        {
            const auto object = GameForms::ConfigQuest ? Script::GetScriptObject(GameForms::ConfigQuest, "sslSystemConfig") : nullptr;
            return object ? Script::GetProperty<RE::Actor*>(object, "TargetRef") : nullptr;
        }

        std::shared_ptr<const Snapshot> Read(RE::FormID a_actor, const std::string& a_race, std::uint64_t a_serial)  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            snap->serial = a_serial;
            const auto* library = Registry::Library::GetSingleton();

            const auto cached = Papyrus::VoiceSlots::GetAllCachedUniqueActorsSorted(nullptr, TargetRef());
            RE::Actor* selected = nullptr;
            for (const auto actor : cached) {
                if (actor)
                    snap->actors.push_back({ actor->GetFormID(), actor->GetDisplayFullName() });
            }
            for (const auto actor : cached) {  // the picked actor, else the first one
                if (actor && (!selected || actor->GetFormID() == a_actor))
                    selected = actor;
                if (actor && actor->GetFormID() == a_actor)
                    break;
            }
            if (selected) {
                snap->actorId = selected->GetFormID();
                if (const auto* saved = library->GetSavedVoice(snap->actorId)) {
                    snap->savedVoice = saved->name.c_str();
                    snap->savedDisplay = saved->GetDisplayName().c_str();
                }
                const Registry::RaceKey key{ selected };  // None (every voice) when the race is unknown
                for (const auto& id : library->GetAllVoiceIds(key.IsValid() ? key : Registry::RaceKey{ Registry::RaceKey::None }))
                    snap->actorVoices.push_back(MakeVoice(library, id));
            }

            for (const auto& key : Registry::RaceKey::GetAllRaceKeys(false)) {
                const Registry::RaceKey race{ key };
                if (race.IsValid())
                    snap->races.push_back({ key.c_str(), static_cast<int>(race.value) });
            }
            snap->race = a_race.empty() && !snap->races.empty() ? snap->races.front().key : a_race;
            if (!snap->race.empty()) {
                const Registry::RaceKey race{ RE::BSFixedString(snap->race.c_str()) };
                if (race.IsValid()) {
                    for (const auto& id : library->GetAllVoiceIds(race))
                        snap->raceVoices.push_back(MakeVoice(library, id));
                }
            }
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
            SKSE::GetTaskInterface()->AddTask([actor = g_actorId, race = g_race, serial, a_force]() {
                auto snap = Read(actor, race, serial);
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

        void SetVoiceEnabled(const std::string& a_id, bool a_enabled)
        {
            g_overrides[a_id] = { a_enabled, ++g_serial };
            SKSE::GetTaskInterface()->AddTask(
                [a_id, a_enabled]() { Registry::Library::GetSingleton()->SetVoiceEnabled(RE::BSFixedString(a_id.c_str()), a_enabled); });
            Refresh(true);
        }

        void StoreVoice(RE::FormID a_actor, const std::string& a_voice)  // a_voice empty: back to random
        {
            SKSE::GetTaskInterface()->AddTask([a_actor, a_voice]() {
                const auto library = Registry::Library::GetSingleton();
                if (a_voice.empty())
                    library->ClearVoice(a_actor);
                else
                    library->SaveVoice(a_actor, RE::BSFixedString(a_voice.c_str()));
            });
            Refresh(true);
        }

        const char* VoiceName(const VoiceEntry& a_voice) { return Tr(a_voice.display.c_str(), a_voice.display.c_str()); }
        const char* RaceName(const RaceEntry& a_race)
        {
            return Tr(std::format("$SSL_Race_{}", a_race.id).c_str(), a_race.key.c_str());
        }

        // A bool the user switched shows at once; the registry's value after that.
        bool ShownEnabled(const Snapshot& a_snap, const VoiceEntry& a_voice)
        {
            const auto it = g_overrides.find(a_voice.id);
            if (it == g_overrides.end())
                return a_voice.enabled;
            if (a_snap.serial >= it->second.stamp) {
                g_overrides.erase(it);
                return a_voice.enabled;
            }
            return it->second.enabled;
        }

        void VoiceOfActor(const Snapshot& a_snap, bool a_collecting)
        {
            static const ActorEntry kNoActor;  // the collect pass has no data: its rows only register
            const auto actorIt = std::ranges::find(a_snap.actors, g_actorId, &ActorEntry::id);
            const auto& actor = actorIt != a_snap.actors.end() ? *actorIt : (a_snap.actors.empty() ? kNoActor : a_snap.actors.front());
            const bool fresh = a_snap.actorId == actor.id;  // the voice lists belong to the picked actor

            W::Custom(nullptr, Tr("$SSL_SelectVoiceCache", "Selected Actor"),
                Tr("$SSL_SelectVoiceCacheHighlight", "The actor which's voice you are currently viewing."), false, [&](float) {
                    if (!ui::BeginCombo("##actor", actor.name.c_str()))
                        return;
                    for (std::size_t i = 0; i < a_snap.actors.size(); ++i) {
                        ui::PushID(static_cast<int>(i));
                        const auto& entry = a_snap.actors[i];
                        if (ui::Selectable(entry.name.c_str(), entry.id == actor.id) && entry.id != actor.id) {
                            g_actorId = entry.id;
                            Refresh(true);
                        }
                        ui::PopID();
                    }
                    ui::EndCombo();
                });

            const auto saved = std::ranges::find(a_snap.actorVoices, a_snap.savedVoice, &VoiceEntry::id);
            const bool savedOutside = fresh && saved == a_snap.actorVoices.end() && !a_snap.savedVoice.empty();  // not in the race filter
            const char* shown = !fresh                              ? "..." :
                                saved != a_snap.actorVoices.end()   ? VoiceName(*saved) :
                                savedOutside                        ? Tr(a_snap.savedDisplay.c_str(), a_snap.savedDisplay.c_str()) :
                                                                      Tr("$SSL_Random", "Random");
            W::Custom(nullptr, Tr("$SSL_SelectVoiceCacheV", "Actor Voice"),
                Tr("$SSL_SelectVoiceCacheVHighlight",
                    "The SexLab Voice this actor is using.\nVoices (if not manually selected) will be set the first time an actor "
                    "partakes in an animation."),
                !fresh, [&](float) {
                    if (!ui::BeginCombo("##voice", shown))
                        return;
                    if (ui::Selectable(Tr("$SSL_Random", "Random"), saved == a_snap.actorVoices.end() && !savedOutside) &&
                        (saved != a_snap.actorVoices.end() || savedOutside))
                        StoreVoice(actor.id, {});
                    for (std::size_t i = 0; i < a_snap.actorVoices.size(); ++i) {
                        ui::PushID(static_cast<int>(i));
                        const auto& voice = a_snap.actorVoices[i];
                        const bool current = saved != a_snap.actorVoices.end() && saved->id == voice.id;
                        if (ui::Selectable(VoiceName(voice), current) && !current)
                            StoreVoice(actor.id, voice.id);
                        ui::PopID();
                    }
                    ui::EndCombo();
                });

            if (!a_collecting)
                ui::BeginDisabled(!fresh || a_snap.savedVoice.empty());
            if (W::Button("Back to random", "Forgets the voice chosen for this actor: a new one is picked at random in the next scene.")) {
                if (fresh)
                    StoreVoice(actor.id, {});
            }
            if (!a_collecting)
                ui::EndDisabled();
        }

        void VoicesByRace(const Snapshot& a_snap, bool a_collecting)
        {
            const auto raceIt = std::ranges::find(a_snap.races, g_race, &RaceEntry::key);
            const bool known = raceIt != a_snap.races.end();
            const bool fresh = a_snap.race == g_race;  // the list belongs to the picked race
            W::Custom(nullptr, Tr("$SSL_ActiveVoices", "Viewed Voices"),
                Tr("$SSL_ActiveVoicesHighlight", "The voices you are currently viewing, filtered by the specified Race."), false,
                [&](float) {
                    if (!ui::BeginCombo("##race", known ? RaceName(*raceIt) : "..."))
                        return;
                    for (std::size_t i = 0; i < a_snap.races.size(); ++i) {
                        ui::PushID(static_cast<int>(i));
                        const auto& entry = a_snap.races[i];
                        if (ui::Selectable(RaceName(entry), entry.key == g_race) && entry.key != g_race) {
                            g_race = entry.key;
                            Refresh(true);
                        }
                        ui::PopID();
                    }
                    ui::EndCombo();
                });

            if (a_collecting)
                return;
            if (!fresh) {
                W::Note("Loading...");
                return;
            }
            if (a_snap.raceVoices.empty()) {
                W::Note("No voices for this race.");
                return;
            }
            const auto& palette = Thread::Interface::Pult::Style::Theme();
            ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
            ui::TextUnformatted("Tick the voices SexLab may pick for this race. Hover a voice for its tags.");
            ui::PopStyleColor();
            if (ui::BeginChild("##voicelist", { 0.0f, kListHeight }, ui::ImGuiChildFlags_Border)) {
                const int count = static_cast<int>(a_snap.raceVoices.size());
                auto* clipper = ui::ImGuiListClipperManager::Create();
                ui::ImGuiListClipperManager::Begin(clipper, count, ui::GetFrameHeightWithSpacing());
                while (ui::ImGuiListClipperManager::Step(clipper)) {
                    for (int i = clipper->DisplayStart; i < clipper->DisplayEnd && i < count; ++i) {
                        const auto& voice = a_snap.raceVoices[static_cast<std::size_t>(i)];
                        ui::PushID(i);
                        bool enabled = ShownEnabled(a_snap, voice);
                        if (ui::Checkbox(VoiceName(voice), &enabled))
                            SetVoiceEnabled(voice.id, enabled);
                        if (!voice.tags.empty() && ui::IsItemHovered())
                            ui::SetTooltip("Tags: %s", voice.tags.c_str());
                        ui::PopID();
                    }
                }
                ui::ImGuiListClipperManager::End(clipper);
                ui::ImGuiListClipperManager::Destroy(clipper);
            }
            ui::EndChild();
        }
    }

    void ResetPageSound()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderSound()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded: the picked actor and race belong to the old one
            g_actorId = 0;
            g_race.clear();
            g_overrides.clear();
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kSound];
        PageHeader(kSound, info.icon, info.title, info.hasReset);

        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        const bool ready = current != nullptr;
        static const Snapshot kEmpty;
        const Snapshot& snap = ready ? *current : kEmpty;
        if (!collecting && ready) {  // the picks follow the data until the user chooses
            if (g_race.empty() && !snap.races.empty())
                g_race = snap.races.front().key;
            if (g_actorId == 0 && !snap.actors.empty())
                g_actorId = snap.actors.front().id;
        }

        W::BeginColumns();

        if (W::BeginCard(Icon::sound, "Volumes and delays")) {
            W::SliderPercent("fVoiceVolume", Tr("$SSL_fVoiceVolume", "Voice Volume"), 0.01f,
                Tr("$SSL_fVoiceVolumeHighlight", "The overall volume of the voices from 0% as silent to 100% as full volume."));
            W::SliderPercent("fSFXVolume", Tr("$SSL_fSFXVolume", "SFX Volume"), 0.01f,
                Tr("$SSL_fSFXVolumeHighlight", "The overall volume of the SFX from 0% as silent to 100% as full volume."));
            W::SliderF("fMaleVoiceDelay", Tr("$SSL_fMaleVoiceDelay", "Male Voice Delay"), 1.0f, 45.0f, 1.0f, "%.0f seconds",
                Tr("$SSL_fMaleVoiceDelayHighlight", "Male's will start out voicing at this interval and will decrease with each stage."));
            W::SliderF("fFemaleVoiceDelay", Tr("$SSL_fFemaleVoiceDelay", "Female Voice Delay"), 1.0f, 45.0f, 1.0f, "%.0f seconds",
                Tr("$SSL_fFemaleVoiceDelayHighlight",
                    "Female's will start out voicing at this interval and will decrease with each stage."));
            W::SliderF("fSFXDelay", Tr("$SSL_fSFXDelay", "SFX Delay"), 1.0f, 30.0f, 1.0f, "%.0f seconds",
                Tr("$SSL_fSFXDelayHighlight", "Applicable sound effects will start out at this interval and will decrease with each stage."));
            W::Note("The volume of the sound categories is applied when a game is loaded.");
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::matchmaker, "Voice of an actor")) {
            if (collecting || !snap.actors.empty()) {
                VoiceOfActor(snap, collecting);
            } else if (!ready) {
                W::Note("Loading...");
            } else {
                W::Note("No actors with a saved voice yet. An actor gets a voice the first time it takes part in a scene.");
            }
            W::EndCard();
        }

        W::EndColumns();

        if (W::BeginCard(Icon::animations, "Voices by race", true)) {
            if (collecting || ready)
                VoicesByRace(snap, collecting);
            else
                W::Note("Loading...");
            W::EndCard();
        }

        if (W::BeginCard(Icon::patches, "Other mods", true)) {
            if (W::Button("Force register voices",
                    Tr("$SSL_ForceRegisterVoicesHighlight",
                        "Sends the mod events SexLab used to send so that other mods may register their own voices and expressions. "
                        "SexLab P+ no longer sends them: use this if you use mods that need them (Devious Devices, MoreNastyCritters)."))) {
                Actions::Papyrus("ForceRegisterVoices");
            }
            W::EndCard();
        }
    }
}
