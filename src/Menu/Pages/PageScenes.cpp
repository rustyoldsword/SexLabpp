// Dwemer: menu — page "Scenes" (spec §4 item 1): the MCM's Animation Settings without the two enjoyment toggles.
#include "Menu/Actions.h"
#include "Menu/KeyNames.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Registry/Define/Sex.h"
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

        constexpr std::uint64_t kRefreshMs = 1000;
        constexpr std::uint64_t kPendingMs = 2000;  // how long a sex the user just picked is shown before the game's answer

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        // What the page shows of the game. Read in a main-thread task, copied for the render thread.
        struct Snapshot
        {
            int playerSex{ 0 };       // 0 Male, 1 Female, 2 Futa (the MCM's _Sexes)
            bool playerCreature{ false };
            bool hasTarget{ false };
            std::string targetName;
            RE::FormID targetId{ 0 };
            int targetSex{ 0 };
            bool targetCreature{ false };
            bool lovense{ false };
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };

        // Same value as SexLabRegistry.GetSex(actor, false) % 3, and whether the actor counts as a creature.
        void ReadSex(RE::Actor* a_actor, int& a_sex, bool& a_creature)
        {
            a_sex = 0;
            a_creature = !a_actor->IsHumanoid();
            switch (Registry::GetSex(a_actor, false)) {
            case Registry::Sex::Female:
                a_sex = a_creature && !Settings::bCreatureGender ? 0 : 1;
                break;
            case Registry::Sex::Futa:
                a_sex = a_creature ? (Settings::bCreatureGender ? 1 : 0) : 2;
                break;
            default:
                break;
            }
        }

        std::shared_ptr<const Snapshot> Read()  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            if (const auto player = RE::PlayerCharacter::GetSingleton())
                ReadSex(player, snap->playerSex, snap->playerCreature);
            if (const auto object = GameForms::ConfigQuest ? Script::GetScriptObject(GameForms::ConfigQuest, "sslSystemConfig") : nullptr) {
                if (const auto target = Script::GetProperty<RE::Actor*>(object, "TargetRef")) {
                    snap->hasTarget = true;
                    snap->targetName = target->GetDisplayFullName();
                    snap->targetId = target->GetFormID();
                    ReadSex(target, snap->targetSex, snap->targetCreature);
                }
            }
            snap->lovense = SKSE::GetPluginInfo("SkyrimLovense") != nullptr;  // connected toys are only known to Papyrus
            return snap;
        }

        bool HaveSnapshot()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot != nullptr;
        }

        void Refresh()
        {
            const auto now = NowMs();
            if (HaveSnapshot() && now - g_lastRefreshMs < kRefreshMs)
                return;
            if (g_refreshQueued.exchange(true))
                return;
            g_lastRefreshMs = now;
            SKSE::GetTaskInterface()->AddTask([]() {
                auto snap = Read();
                {
                    std::scoped_lock lock(g_lock);
                    g_snapshot = std::move(snap);
                }
                g_refreshQueued = false;
            });
        }

        std::shared_ptr<const Snapshot> Current()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot;
        }

        // A picked sex shows at once; the game's own answer replaces it after kPendingMs.
        struct Pending
        {
            int sex{ 0 };
            std::uint64_t until{ 0 };
            RE::FormID actor{ 0 };  // 0 = the player; a pick for another target does not show on this one
        };
        Pending g_pendingPlayer;
        Pending g_pendingTarget;
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageScenes, applied by the render thread

        void SexCombo(const char* a_label, const char* a_tip, bool a_creature, int a_shown, Pending& a_pending, const char* a_action,
            bool a_disabled, RE::FormID a_actor = 0)
        {
            W::Custom(nullptr, a_label, a_tip, a_disabled, [&](float) {
                const char* const human[3]{ Tr("$SSL_Male", "Male"), Tr("$SSL_Female", "Female"), Tr("$SSL_Futa", "Futa") };
                const int count = a_creature ? 2 : 3;  // creatures: Male / Female only
                const int shown = std::clamp(NowMs() < a_pending.until && a_pending.actor == a_actor ? a_pending.sex : a_shown, 0, count - 1);
                if (!ui::BeginCombo("##sex", human[shown]))
                    return;
                for (int i = 0; i < count; ++i) {
                    if (ui::Selectable(human[i], i == shown) && i != shown) {
                        a_pending = { i, NowMs() + kPendingMs, a_actor };
                        Actions::Papyrus(a_action, i, a_actor);  // ActorLib.TreatAsSex on the main thread, with its events
                    }
                }
                ui::EndCombo();
            });
        }

        constexpr const char* kTipSexSelect =
            "How SexLab perceives this actor's sex. This is used to determine which position(s) an actor can be placed in during "
            "scenes. Has no direct influence on how an actor acts or looks.";
    }

    void ResetPageScenes()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderScenes()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded
            g_pendingPlayer = {};
            g_pendingTarget = {};
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kScenes];
        PageHeader(kScenes, info.icon, info.title, info.hasReset);

        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        const Snapshot snap = current ? *current : Snapshot{};
        const bool known = current != nullptr;

        const char* const fade[3]{ Tr("$SSL_Never", "Never"), Tr("$SSL_UseBlack", "Black"), Tr("$SSL_UseBlur", "Blur") };
        const char* const climax[3]{ Tr("$SSL_Climax_0", "Scene (Orgasm Stages)"), Tr("$SSL_Climax_1", "Legacy (Animation End)"),
            Tr("$SSL_Climax_2", "Separate (SLSO)") };
        const char* const npcBed[3]{ Tr("$SSL_Never", "Never"), Tr("$SSL_Sometimes", "Sometimes"), Tr("$SSL_Always", "Always") };
        const char* const playerBed[5]{ Tr("$SSL_Never", "Never"), Tr("$SSL_Sometimes", "Sometimes"), Tr("$SSL_Always", "Always"),
            Tr("$SSL_AskAlways", "Ask (Always)"), Tr("$SSL_AskNotSub", "Ask (Unless Submissive)") };

        W::BeginColumns();

        if (W::BeginCard(Icon::scenes, "Player")) {
            W::Toggle("bAutoAdvance", Tr("$SSL_bAutoAdvance", "Auto Advance Stages"),
                Tr("$SSL_bAutoAdvanceHighlight", "Animations will automatically advance by timer when player is involved."));
            W::Toggle("bDisablePlayer", Tr("$SSL_bDisablePlayer", "Disable Victim Controls"),
                Tr("$SSL_bDisablePlayerHighlight", "When player is the victim in an animation, animation controls are not enabled."));
            W::Toggle("bAutoTFC", Tr("$SSL_bAutoTFC", "Automatic Free Camera"),
                Tr("$SSL_bAutoTFCHighlight",
                    "If enabled, will automatically enable the free flying camera (TFC) when animation involving the player starts."));
            W::SliderF("fAutoSUCSM", Tr("$SSL_fAutoSUCSM", "Free Camera Speed"), 1.0f, 20.0f, 1.0f, "%.0f",
                Tr("$SSL_fAutoSUCSMHighlight", "When starting the free camera this will be the default speed it will move at."));
            SexCombo(Tr("$SSL_PlayerSex", "Player Sex"), Tr("$SSL_SexSelectHighlight", kTipSexSelect), snap.playerCreature, snap.playerSex,
                g_pendingPlayer, "PlayerSex", !known);
            W::EndCard();
        }

        if (W::BeginCard(Icon::matchmaker, "Target")) {
            if (!collecting) {
                if (snap.hasTarget) {
                    W::ReadOnly("Target", snap.targetName.c_str());
                } else {
                    const int code = Actions::Get<int>("iTargetActor");
                    const char* key = code > 0 ? KeyName(code) : nullptr;
                    W::Note(key ? std::format("No target. Press {} while looking at an actor to pick one.", key).c_str() :
                                  "No target. Bind the Target Actor key (Hotkeys page), then press it while looking at an actor.");
                }
            } else {
                W::ReadOnly("Target", "");
            }
            SexCombo("Target Sex", Tr("$SSL_SexSelectHighlight", kTipSexSelect), snap.targetCreature, snap.targetSex, g_pendingTarget,
                "TargetSex", !snap.hasTarget, snap.targetId);
            W::EndCard();
        }

        if (W::BeginCard(Icon::animations, "Scene handling")) {
            W::Combo("iUseFade", Tr("$SSL_UseFade", "Use Fade"), fade,
                Tr("$SSL_UseFadeHighlight", "Apply an image modifier effect at the beginning of an animation."));
            W::Toggle("bUndressAnimation", Tr("$SSL_bUndressAnimation", "Undress Animation"),
                Tr("$SSL_bUndressAnimationHighlight", "Actors will play an undressing animation when initially stripping."));
            W::Toggle("bRedressVictim", Tr("$SSL_bRedressVictim", "Victim's Re-dress"),
                "Victims in animations dress again automatically after the animation ends. Off: they stay undressed.");
            W::Toggle("bDisableTeleport", Tr("$SSL_bDisableTeleport", "Disable Starting Teleport"),
                Tr("$SSL_bDisableTeleportHighlight",
                    "On animation start, actors will attempt to approach each other prior to the animation fully starting."));
            W::Toggle("bShowInMap", Tr("$SSL_bShowInMap", "Show Scenes on Map"),
                Tr("$SSL_bShowInMapHighlight",
                    "Get a miscellaneous quest marker for each scene playing nearby (except the ones you are participating in yourself)."));
            W::Toggle("bAdjustStage", Tr("$SSL_AdjustStage", "Adjust Stage Only"),
                Tr("$SSL_AdjustStageHighlight",
                    "Toggles whether all edits to position/stage offsets will apply for currently playing stage only."));
            W::SliderF("fAdjustStepSize", Tr("$SSL_fAdjustStepSize", "Offset Step Size"), 0.0f, 5.0f, 0.1f, "%.1f",
                Tr("$SSL_fAdjustStepSizeHighlight", "Determines the step size for offset adjustments."));
            W::Toggle("bDisableScale", Tr("$SSL_bDisableScale", "Disable Scaling / CTD Fix"),
                Tr("$SSL_bDisableScaleHighlight",
                    "Only enable if needed.\nDisables all internal uses of SetScale() within SexLab, which is known to cause crashes "
                    "during animation start for some users."));
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::sound, "Effects")) {
            W::Combo("iClimaxType", Tr("$SSL_ClimaxType", "Climax Type"), climax,
                Tr("$SSL_ClimaxTypeHighlight", "The behavior of climaxes during Scenes."));
            W::Toggle("bOrgasmEffects", Tr("$SSL_bOrgasmEffects", "Play Orgasm Effects"),
                Tr("$SSL_bOrgasmEffectsHighlight",
                    "If enabled, orgasm sounds effects will be played on each actor orgasm, also the camera shake on player orgasm."));
            W::SliderPercent("fShakeStrength", Tr("$SSL_fShakeStrength", "Shake Camera Strength"), 0.05f,
                "If \"Play Orgasm Effects\" is enabled, this is the strength of the camera shake on player orgasm.\nSet it to 0% to "
                "disable the shake.");
            W::Toggle("bUseCum", Tr("$SSL_bUseCum", "Apply Cum Effects"),
                Tr("$SSL_bUseCumHighlight",
                    "Apply a cum texture effect to receiver/victim characters after a male partner/aggressor orgasm."));
            W::SliderF("fCumTimer", Tr("$SSL_fCumTimer", "Cum Effect Timer"), 0.0f, 1800.0f, 10.0f, "%.0f seconds",
                Tr("$SSL_fCumTimerHighlight", "How long the above cum effect will display on a character."));
            W::Toggle("bUseExpressions", Tr("$SSL_bUseExpressions", "Apply Facial Expressions"),
                Tr("$SSL_bUseExpressionsHighlight",
                    "Applies selected MFG presets to an actor during animation which increases as the animation progresses in relation "
                    "to that particular characters applicable skills."));
            W::Toggle("bUseLipSync", Tr("$SSL_bUseLipSync", "Play Lip Sync Animation"),
                "Whenever an actor moans, a basic mouth movement animation will be played. The animation tends to fail to play "
                "correctly when combined with MFG facial expressions.");
            W::EndCard();
        }

        if (W::BeginCard(Icon::stripping, "Furniture")) {
            W::Combo("iNPCBed", Tr("$SSL_FurnitureNPC", "Furniture Use: NPC"), npcBed,
                Tr("$SSL_FurnitureNPCHighlight",
                    "Decide how NPC use Furniture. Specifically, decide if NPC use the furniture scenes over regular ones, when available."));
            W::Combo("iAskBed", Tr("$SSL_FurniturePlayer", "Furniture Use: Player"), playerBed,
                Tr("$SSL_FurniturePlayerHighlight",
                    "Decide when you want to use Furniture Scenes (when applicable). This overwrites the corresponding NPC setting for "
                    "scenes involving the player. The 'Ask' options open a message box."));
            W::EndCard();
        }

        if (W::BeginCard(Icon::patches, "Creatures")) {
            W::Toggle("bAllowCreatures", Tr("$SSL_bAllowCreatures", "Allow Creature Animation"),
                Tr("$SSL_bAllowCreaturesHighlight", "Allows creatures to be used in animations."));
            W::Toggle("bCreatureGender", Tr("$SSL_bCreatureGender", "Match Creature Sex"),
                Tr("$SSL_bCreatureGenderHighlight",
                    "If SexLab should differ between male and female creatures.\nSexLab usually treats all non-human actors as male."));
            W::EndCard();
        }

        if (W::BeginCard(Icon::enjoyment, "Lovense")) {
            const bool off = !snap.lovense;
            if (!collecting && off)
                W::Note("Lovense is not installed (SkyrimLovense is not loaded): these rows do nothing.");
            W::SliderI("iLovenseStrength", Tr("$SSL_iLovenseStrength", "Default Strength"), 0, 20, 1, "%d",
                Tr("$SSL_iLovenseStrengthHighlight",
                    "Vibration strength of Lovense Toys during scenes. Only applies to scenes the player is involved."),
                off);
            W::SliderI("iLovenseStrengthOrgasm", Tr("$SSL_iLovenseStrengthOrgasm", "Orgasm Strength"), 0, 20, 1, "%d",
                Tr("$SSL_iLovenseStrengthOrgasmHighlight",
                    "Vibration strength of Lovense Toys after an orgasm occurs. Only applies to the player's orgasms."),
                off);
            W::SliderF("fLovenseDurationOrgasm", Tr("$SSL_iLovenseDurationOrgasm", "Orgasm Duration"), 5.0f, 30.0f, 0.5f, "%.1f seconds",
                Tr("$SSL_iLovenseDurationOrgasmHighlight", "How long the vibration will last before resetting when an orgasm occurs."), off);
            W::EndCard();
        }

        W::EndColumns();
    }
}

