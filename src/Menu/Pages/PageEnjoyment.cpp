// Dwemer: menu — page "Enjoyment" (spec §4 item 2): the MCM's Enjoyment Settings plus the two enjoyment toggles that
// used to sit in Animation Settings. Rows that depend on a master toggle grey out with it, as in the MCM.
#include "Menu/Actions.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"

namespace Menu::Pages
{
    void RenderEnjoyment()
    {
        const auto& info = kPages[kEnjoyment];
        PageHeader(kEnjoyment, info.icon, info.title, info.hasReset);

        const bool enjOff = !Actions::Get<bool>("bInternalEnjoymentEnabled");                      // MCM enj_flag
        const bool gameOff = !Actions::Get<bool>("bGameEnabled") || enjOff;                         // MCM game_flag

        W::BeginColumns();

        if (W::BeginCard(Icon::enjoyment, "Internal enjoyment")) {
            W::Toggle("bInternalEnjoymentEnabled", Tr("$SSL_bInternalEnjoymentEnabled", "Enable Internal Enjoyment"),
                Tr("$SSL_bInternalEnjoymentEnabledHighlight",
                    "Toggles the internal enjoyment system. Should stay enabled unless an external mod desires to take full control of "
                    "the enjoyment calculus."));
            W::SliderF("fEnjRaiseMultInter", Tr("$SSL_fEnjRaiseMultInter", "EnjRaise Mult: Interactions"), 0.0f, 3.0f, 0.1f, "%.1f",
                Tr("$SSL_fEnjRaiseMultInterHighlight",
                    "The main multiplier/factor determining the rate at which enjoyment increases for an actor based on detected "
                    "interactions. Higher values mean faster enjoyment raise and vice versa.\nCan be reduced to zero if user desires "
                    "enjoyment raise to depend solely on the enjoyment minigame."),
                enjOff);
            W::Toggle("bSetAnimSpeedByEnjoyment", Tr("$SSL_bSetAnimSpeedByEnjoyment", "Enjoyment affected Animation Speed"),
                Tr("$SSL_bSetAnimSpeedByEnjoymentHighlight", "Base animation speed changes depending on actor enjoyment (+/-20%)."));
            W::Toggle("bEnjInterText", Tr("$SSL_bEnjInterText", "Enjoyment Interaction Text"),
                Tr("$SSL_bEnjInterTextHighlight", "Toggles the current interactions string for SceneHUD's enjoyment bars."));
            W::EndCard();
        }

        if (W::BeginCard(Icon::scenes, "Scene end")) {
            W::Toggle("bNoStaminaEndsScene", Tr("$SSL_bNoStaminaEndsScene", "No Stamina Ends Scene"),
                Tr("$SSL_bNoStaminaEndsSceneHighlight", "Ends the scene automatically when the actor's stamina is depleted."), enjOff);
            W::Toggle("bMaleOrgasmEndsScene", Tr("$SSL_bMaleOrgasmEndsScene", "Male Orgasm Ends Scene"),
                Tr("$SSL_bMaleOrgasmEndsSceneHighlight", "Ends the scene after the first male orgasm."), enjOff);
            W::Toggle("bDomMustOrgasm", Tr("$SSL_bDomMustOrgasm", "Dom Actor Must Orgasm"),
                Tr("$SSL_bDomMustOrgasmHighlight",
                    "Requires the dominant actor to orgasm before scene ends.\nThread is perpetuated by changing to similar animations "
                    "till the dominant actor has orgasmed once."),
                enjOff);
            W::Toggle("bPlayerMustOrgasm", Tr("$SSL_bPlayerMustOrgasm", "Player Must Orgasm"),
                Tr("$SSL_bPlayerMustOrgasmHighlight",
                    "Requires the player to orgasm before scene ends\nThread is perpetuated by changing to similar animations till "
                    "the player has orgasmed once."),
                enjOff);
            W::Toggle("bHighEnjOrgasmWait", Tr("$SSL_bHighEnjOrgasmWait", "High Enj Orgasm Wait"),
                Tr("$SSL_bHighEnjOrgasmWaitHighlight",
                    "Scene perpetuates if an actor's enjoyment is >75 or if the actor is in edging state regardless of orgasms "
                    "count."),
                enjOff);
            W::EndCard();
        }

        if (W::BeginCard(Icon::stripping, "Pain")) {
            W::SliderI("iMaxNoPainOrgasmMale", Tr("$SSL_iMaxNoPainOrgasmMale", "Max NoPain Orgasms Male"), 1, 4, 1, "%d",
                Tr("$SSL_iMaxNoPainOrgasmMaleHighlight",
                    "Determines the number of orgasms till which no pain penalty will be imposed on male actors."),
                enjOff);
            W::SliderI("iMaxNoPainOrgasmFemale", Tr("$SSL_iMaxNoPainOrgasmFemale", "Max NoPain Orgasms Female"), 1, 5, 1, "%d",
                Tr("$SSL_iMaxNoPainOrgasmFemaleHighlight",
                    "Determines the number of orgasms till which no pain penalty will be imposed on female/futa actors."),
                enjOff);
            W::SliderI("iNoPainRequiredTime", Tr("$SSL_iNoPainRequiredTime", "Pain Decay Time"), 0, 180, 10, "%d seconds",
                Tr("$SSL_iNoPainRequiredTimeHighlight",
                    "Time required in seconds for pain effects (e.g. from penetration for inexperienced actors) to decay during a "
                    "scene."),
                enjOff);
            W::SliderI("iNoPainRequiredXP", Tr("$SSL_iNoPainRequiredXP", "Pain Avoidance XP"), 0, 100, 5, "%d",
                Tr("$SSL_iNoPainRequiredXPHighlight",
                    "Determines the Anal and Vaginal XP required to avoid pain effects from penetration interactions."),
                enjOff);
            W::SliderF("fPainHugePPMult", Tr("$SSL_fPainHugePPMult", "Pain Mult: Huge PP"), 0.0f, 2.0f, 0.1f, "%.1f",
                Tr("$SSL_fPainHugePPMultHighlight",
                    "Additional factor enhancing pain for actors having penetration interactions in receiving position with actors "
                    "having large schlongs."),
                enjOff);
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::hotkeys, "Enjoyment game")) {
            W::Toggle("bGameEnabled", Tr("$SSL_bGameEnabled", "Enable Enjoyment Game"),
                Tr("$SSL_bGameEnabledHighlight", "Toggles the enjoyment minigame inspired from SLSO's implementation."), enjOff);
            W::SliderI("iEnjGameStaminaCost", Tr("$SSL_iEnjGameStaminaCost", "Game Stamina Cost"), 0, 50, 1, "%d",
                Tr("$SSL_iEnjGameStaminaCostHighlight", "The amount of STAMINA to be depleted upon a relevant minigame action."), gameOff);
            W::SliderI("iEnjGameMagickaCost", Tr("$SSL_iEnjGameMagickaCost", "Game Magicka Cost"), 0, 50, 1, "%d",
                Tr("$SSL_iEnjGameMagickaCostHighlight", "The amount of MAGICKA to be depleted upon a relevant minigame action."), gameOff);
            W::SliderI("iGameEnjAdjAmount", Tr("$SSL_iGameEnjAdjAmount", "Enjoyment Adjust Amount"), 0, 10, 1, "%d",
                Tr("$SSL_iGameEnjAdjAmountHighlight", "The amount of enjoyment increased or depleted upon a relevant minigame action."),
                gameOff);
            W::Toggle("bGameRequiredOnHighEnj", Tr("$SSL_bGameRequiredOnHighEnj", "Require Minigame on High Enj"),
                Tr("$SSL_bGameRequiredOnHighEnjHighlight",
                    "Toggles/disables player's enjoyment gain through collision detection when it goes above 80.\nWith this enabled, "
                    "the player will have to actively rely on the minigame to raise enjoyment further."),
                gameOff);
            W::Toggle("bGameSpamDelayPenalty", Tr("$SSL_bGameSpamDelayPenalty", "Minigame Spam/Delay Penalty"),
                Tr("$SSL_bGameSpamDelayPenaltyHighlight",
                    "Toggles enjoyment penalties along with stamina and magicka depletion for the player upon badly timed attempts at "
                    "raising enjoyment."),
                gameOff);
            W::Note("The keys of the game (raise, hold back) are on the Hotkeys page.");
            W::EndCard();
        }

        if (W::BeginCard(Icon::matchmaker, "Role multipliers")) {
            W::SliderF("fEnjMultVictim", Tr("$SSL_fEnjMultVictim", "EnjRaise Mult: Victim"), 0.0f, 2.0f, 0.1f, "%.1f",
                Tr("$SSL_fEnjMultVictimHighlight",
                    "Additional enjoyment raise multiplier for victim actors.\n(Victim state is defined by the scene's context, not "
                    "tags.)"),
                enjOff);
            W::SliderF("fEnjMultSub", Tr("$SSL_fEnjMultSub", "EnjRaise Mult: Submissive"), 0.0f, 2.0f, 0.1f, "%.1f",
                Tr("$SSL_fEnjMultSubHighlight",
                    "Additional enjoyment raise multiplier for submissive actors.\n(Submissive role is defined by SLSB's submissive "
                    "flags, not tags.)"),
                enjOff);
            W::SliderF("fEnjMultAggressor", Tr("$SSL_fEnjMultAggressor", "EnjRaise Mult: Aggressor"), 0.0f, 2.0f, 0.1f, "%.1f",
                Tr("$SSL_fEnjMultAggressorHighlight",
                    "Additional enjoyment raise multiplier for aggressor actors.\n(Aggressor state is defined by the scene's context, "
                    "not tags.)"),
                enjOff);
            W::SliderF("fEnjMultDom", Tr("$SSL_fEnjMultDom", "EnjRaise Mult: Dominant"), 0.0f, 2.0f, 0.1f, "%.1f",
                Tr("$SSL_fEnjMultDomHighlight",
                    "Additional enjoyment raise multiplier for dominant/non-sub actors.\n(Dominant role is defined by SLSB's "
                    "submissive flags, not tags.)"),
                enjOff);
            W::EndCard();
        }

        W::EndColumns();
    }
}
