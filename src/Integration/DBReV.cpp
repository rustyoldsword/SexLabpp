#include "Integration/DBReV.h"

#include "GameForms.h"

// Dwemer: DBReV - see DBReV.h
namespace Integration::DBReV
{
    namespace
    {
        constexpr auto kPluginName = "DBReV";  // SKSEPlugin_Version name in DBReV.dll v1.5.2

        bool PlayerInScene()
        {
            const auto* player = RE::PlayerCharacter::GetSingleton();
            return player && GameForms::AnimatingFaction && player->IsInFaction(GameForms::AnimatingFaction);
        }

        // A forcegreet package asks again every AI update until it gets through: one line per speaker per 10 s,
        // kept per speaker, so several NPCs approaching at once do not reset each other's throttle
        void LogBlocked(RE::Actor* a_speaker, bool a_forceGreet)
        {
            constexpr auto kInterval = std::chrono::seconds(10);
            static std::mutex lock;
            static std::unordered_map<RE::FormID, std::chrono::steady_clock::time_point> lastLogged;
            const auto id = a_speaker ? a_speaker->GetFormID() : 0;
            const auto now = std::chrono::steady_clock::now();
            {
                std::scoped_lock guard{ lock };
                std::erase_if(lastLogged, [&](const auto& a_entry) { return now - a_entry.second >= kInterval; });
                if (lastLogged.contains(id))
                    return;
                lastLogged.emplace(id, now);
            }
            logger::info("DBReV: blocked {}dialogue with the player during a SexLab scene: {} ({:08X})",
                a_forceGreet ? "forced greeting " : "", a_speaker ? a_speaker->GetDisplayFullName() : "None", id);
        }

        // Actor::SetDialogueWithPlayer (TESObjectREFR vfunc 0x41): the engine's call that makes an actor the
        // player's dialogue partner - the forcegreet procedure (guards' arrest, Diary of Mine/SLS approaches) and
        // the player's own activation of an NPC both go through it before MenuTopicManager takes the speaker and the
        // Dialogue Menu is queued. Refusing here (return false = not started) stops the menu, the topic manager and
        // DBReV's topic hooks from ever engaging. Ending a dialogue (a_flag false) always passes.
        struct SetDialogueWithPlayerHook
        {
            static void Install()
            {
                REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_Character[0] };
                original = vtable.write_vfunc(0x41, Thunk);
                logger::info("DBReV: installed the dialogue start gate (Character::SetDialogueWithPlayer)");
            }

            static bool Thunk(RE::Actor* a_speaker, bool a_flag, bool a_forceGreet, RE::TESTopicInfo* a_topic)
            {
                if (a_flag && Settings::bBlockDialogueInSceneWithDBReV && PlayerInScene()) {
                    LogBlocked(a_speaker, a_forceGreet);
                    return false;
                }
                return original(a_speaker, a_flag, a_forceGreet, a_topic);
            }

            static inline REL::Relocation<decltype(Thunk)> original;
        };

        // Evidence only, changes nothing: a Dialogue Menu that opens during the player's scene came past the gate by
        // another path. The warning names the speaker, so the next fix starts from a log line, not a guess.
        class DialogueMenuWatch final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
          public:
            static DialogueMenuWatch* GetSingleton()
            {
                static DialogueMenuWatch singleton;
                return &singleton;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && a_event->opening && a_event->menuName == RE::DialogueMenu::MENU_NAME &&
                    Settings::bBlockDialogueInSceneWithDBReV && PlayerInScene()) {
                    const auto* topics = RE::MenuTopicManager::GetSingleton();
                    const auto speaker = topics ? topics->speaker.get() : RE::NiPointer<RE::TESObjectREFR>{};
                    logger::warn("DBReV: the Dialogue Menu opened during the player's SexLab scene past the start gate, speaker {} ({:08X})",
                        speaker ? speaker->GetDisplayFullName() : "unknown", speaker ? speaker->GetFormID() : 0);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Install()
    {
        if (!SKSE::GetPluginInfo(kPluginName)) {
            logger::info("DBReV not found: NPC dialogue during SexLab scenes is left alone");
            return;
        }
        // Installed whenever DBReV loads, so the INI switch can be read per call; off = the hook only passes through
        SetDialogueWithPlayerHook::Install();
        if (auto* ui = RE::UI::GetSingleton())
            ui->AddEventSink<RE::MenuOpenCloseEvent>(DialogueMenuWatch::GetSingleton());
        if (Settings::bBlockDialogueInSceneWithDBReV)
            logger::info("DBReV found: NPC dialogue with the player is blocked during SexLab scenes");
        else
            logger::info("DBReV found: the dialogue block is off (bBlockDialogueInSceneWithDBReV = 0)");
    }
}
