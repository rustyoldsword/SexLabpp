#pragma once

#include "AdultHeightPolicy.h"

#include "Registry/Library.h"
#include "Thread/Interaction/NiSurface/CollisionManager.h"

namespace Thread
{
    class Instance
    {
        constexpr static const char* CENTER_REF_NAME{ "CenterAlias" };

      public:
        using SceneProfile = AdultHeight::Profile;

        enum class FurniturePreference
        {
            Disallow = 0,
            Allow = 1,
            Prefer = 2,
        };

        enum SceneType
        {
            Primary = 0,
            LeadIn,
            Custom,

            Total
        };

        struct FurnitureCandidate
        {
            RE::TESObjectREFR* ref{ nullptr };
            Registry::FurnitureOffset offset{};
            std::optional<Registry::Coordinate> worldCoordinates{};
            RE::FormID displayFormId{ 0 };
        };

        using FurnitureMapping = std::vector<FurnitureCandidate>;
        using SceneMapping = std::array<std::vector<const Registry::Scene*>, SceneType::Total>;

      public:
        struct Position
        {
            Position(RE::BGSRefAlias* alias, RE::Actor* actor, bool submissive, bool dominant);

            RE::BGSRefAlias* alias;
            Registry::ActorFragment data;
            RE::ActorHandle handle;  // the actor of data, safe to resolve after it is gone
            const Registry::Voice* voice{ nullptr };
            const Registry::Expression* expression{ nullptr };
            std::optional<float> ghostAlpha{ std::nullopt };
            uint8_t uniquePermutations{ 0 };
        };

        struct Center
        {
            Center(RE::BGSRefAlias* alias) :
              alias(alias) {}
            ~Center() = default;

            void SetReference(RE::TESObjectREFR* a_ref, Registry::FurnitureOffset a_offset, std::optional<Registry::Coordinate> a_worldCoord = std::nullopt);
            RE::TESObjectREFR* GetRef() const { return alias->GetReference(); }
            Registry::Coordinate GetBaseCoordinates() const;

            RE::BGSRefAlias* alias;
            Registry::FurnitureOffset offset{};
            std::optional<Registry::Coordinate> worldCoordinates{};
            const Registry::FurnitureDetails* details{ nullptr };
        };

      public:
        Instance(RE::TESQuest* a_linkedQst, const std::vector<RE::Actor*>& a_submissives, const SceneMapping& a_scenes, FurniturePreference a_furniturePreference);
        ~Instance() { UnregisterInstanceNiSurface(); }

        static void CreateInstance(RE::TESQuest* a_linkedQst, const std::vector<RE::Actor*> a_submissives, const SceneMapping& a_scenes, FurniturePreference a_furniturePreference);
        static void DestroyInstance(RE::TESQuest* a_linkedQst, bool a_preservePreparedActors = false);
        static void CancelPendingAnimations(RE::TESQuest* a_linkedQst);
        static Instance* GetInstance(RE::TESQuest* a_linkedQst);
        static Instance* GetPendingInstance(RE::TESQuest* a_linkedQst);
        // For OStim Anchor Align (SexLabRegistry.GetPositionHeights): the height each position of a_scene is animated
        // for, a_positions in scene position order; 0 = the actor's own height, -1 in every position = OAA must leave
        // the scene alone. Empty when SexLab sizes the scene and OAA goes by its tag, or when the actors are in no
        // real-height thread (OAA then reads every position as 1.0, as without P++).
        static std::vector<float> GetPositionHeights(const Registry::Scene* a_scene, const std::vector<RE::Actor*>& a_positions);
        // The people in the playing scenes OAA aligns (Integration::OAAArms); none with bOAASteadyArms = 0. Through handles:
        // it runs every frame, also between loading a save and Papyrus clearing the threads of the session before
        static std::vector<RE::NiPointer<RE::Actor>> GetSteadyArmActors();
        static void FinalizeCenterRefSelection(RE::TESQuest* a_linkedQst);
        static void DispatchContinueSetup(RE::TESQuest* a_linkedQst, bool a_result);
        static void UpdateAnimations(float a_delta);
        static void RestoreActorsAfterLoad();
        // For an actor RestoreActorsAfterLoad locked again, once: clears its saved controller flags and moves it off the
        // scene position
        static void ReleaseActorAfterLoad(RE::Actor* a_actor);
        static void ClearActorsAfterLoad();
        // Main thread, every frame: an actor RestoreActorsAfterLoad locked again is released when it has stayed out of
        // every SexLab position alias for a few seconds (its thread was reset or failed before unlocking it)
        static void SweepActorsAfterLoad(float a_delta);

      public:
        RE::FormID GetThreadID() const { return linkedQst->GetFormID(); }
        bool HasInstanceNiSurface() const { return GetInstanceNiSurface() != nullptr; }
        std::shared_ptr<Interaction::NiSurface::Scene> GetInstanceNiSurface() const { return Interaction::NiSurface::Manager::Get(linkedQst->GetFormID()); }
        void UnregisterInstanceNiSurface()
        {
            Interaction::NiSurface::Manager::Unregister(linkedQst->GetFormID());
        }

        void AdvanceScene(const Registry::Stage* a_nextStage);
        bool BeginActorRecovery();
        bool BeginPlayerDialogueWait();
        bool BeginPlayerSheatheWait();
        void RealignActors();
        bool SetActiveScene(const Registry::Scene* a_scene);
        const Registry::Scene* GetActiveScene() { return activeScene; }
        const Registry::Stage* GetActiveStage() { return activeStage; }
        std::vector<const Registry::Scene*> GetThreadScenes(SceneType a_type);
        std::vector<const Registry::Scene*> GetThreadScenes();
        // the thread's scenes and the ones set aside by the strap-on roll, for a choice by hand
        std::vector<const Registry::Scene*> GetBrowsableScenes();

        const std::vector<RE::Actor*>& GetActors();
        Position* GetPosition(RE::Actor* a_actor);
        const Registry::PositionInfo* GetPositionInfo(RE::Actor* a_actor);
        void UpdatePlacement(RE::Actor* a_actor);

        RE::TESObjectREFR* GetCenterRef() { return center.GetRef(); }
        Registry::FurnitureType GetFurnitureType() { return center.offset.type; }
        bool ReplaceCenterRef(RE::TESObjectREFR* a_ref);
        void SetCenterRefSelected(size_t a_index);

        void SetAnimationPlaybackSpeed(float playbackSpeed);
        bool RestartFixedLengthTimer();
        bool AdjustFixedLengthTimer(float a_delta);
        void SetFixedLengthTimerPaused(bool a_paused);
        bool ConsumeFixedLengthTimerExpiration();
        void OffsetAdjustSet(uint32_t actorFormId, Registry::CoordinateType axis, float value);
        void OffsetAdjustReset(bool hasFurn);

        const Registry::Expression* GetExpression(RE::Actor* a_position);
        void SetExpression(RE::Actor* a_position, const Registry::Expression* a_expression);
        const Registry::Voice* GetVoice(RE::Actor* a_position);
        void SetVoice(RE::Actor* a_position, const Registry::Voice* a_voice);
        int32_t GetUniquePermutations(RE::Actor* a_position);
        int32_t GetCurrentPermutation(RE::Actor* a_position);
        bool SetNextPermutation(RE::Actor* a_position);

        template <typename T>
        T GetThreadProperty(const std::string& a_property);
        template <typename T>
        void SetThreadProperty(const std::string& a_property, T a_val);

        // SceneHUD
        void InitSceneHUDImpl();
        void DestroySceneHUDImpl();
        void SetFocusSceneHUDImpl(bool a_focused);

        void UpdateMenuTimerDisplay(float a_duration, float a_timer);
        void EnjBarsChangeHighlightedPartner(RE::Actor* a_target);
        void EnjBarsUpdateSlider(RE::Actor* a_position, float a_enjoyment, RE::BSFixedString a_interactions);
        void RegisterRaiseEnjAttempt(RE::Actor* a_position, float a_nextTimeCycle);
        void OnStageChangedUpdateHUD();

        bool OpenStageSelectMenuImpl();
        void SetVisibilitySceneGraphImpl(bool a_open);

      private:
        struct ActiveClip
        {
            const RE::hkbClipGenerator* generator;
            std::string animationName;
            float localTime;
            float weight;
        };

        struct PendingAnimation
        {
            RE::Actor* actor;
            RE::BSFixedString event;
            std::vector<ActiveClip> previousClips;
            const RE::hkbClipGenerator* observedGenerator{ nullptr };
            std::string observedAnimation{};
            float observedLocalTime{ 0.0f };
            float elapsed{ 0.0f };
            float retryDelay{ 0.0f };
            size_t position;
            uint32_t readinessChecks{ 0 };
            uint8_t dispatchAttempts{ 0 };
            bool transitionAcknowledged{ false };
            bool playbackHeld{ false };
        };

        struct PendingRecovery
        {
            RE::Actor* actor;
            float elapsed{ 0.0f };
            bool getUpRequested{ false };
            bool getUpEndQueued{ false };
        };

        // Used by animation stages that have percise animation play time, to avoid the Papyrus 0.5
        // second poll delay
        struct FixedLengthTimer
        {
            enum class State : uint8_t
            {
                Stopped,
                Running,
                Expired,
            };

            float duration{ 0.0f };
            float remaining{ 0.0f };
            State state{ State::Stopped };
            bool paused{ false };
        };

        RE::TESQuest* linkedQst;
        const bool petiteProfilesEnabled;
        // OStim Anchor Align is active: human scenes keep the actors' real heights and OAA aligns them
        const bool oaaRealHeights;
        // ... and OAA reads the position heights from P++: scenes made for a height difference may play too
        const bool oaaReadsHeights;
        // ... and OAA leaves a scene completely alone when P++ says so: Petite scenes play as without OAA
        const bool oaaLeavesScenes;

        Center center;
        std::vector<Position> positions;
        Registry::Coordinate baseCoordinates{};
        std::vector<std::vector<RE::Actor*>> assignments{};
        std::vector<std::vector<RE::Actor*>>::iterator activeAssignment{ assignments.end() };
        const Registry::Scene* activeScene{ nullptr };
        bool activeSceneLeftAlone{ false };  // IsLeftAloneByOAA(activeScene), for the per-frame arm code
        const Registry::Stage* activeStage{ nullptr };
        SceneMapping scenes{};
        std::vector<const Registry::Scene*> setAsideScenes{};  // women only: the kind (strap-on or lesbian) that lost the roll
        std::vector<PendingAnimation> pendingAnimations{};
        std::vector<PendingRecovery> pendingRecoveries{};
        float playerSheatheElapsed{ 0.0f };
        RE::WEAPON_STATE playerSheathePreviousState{ RE::WEAPON_STATE::kSheathed };
        bool actorPreparationApplied{ false };
        bool actorRecoveryPreparationBarrier{ false };
        bool playerDialoguePending{ false };
        bool playerSheatheActionSubmitted{ false };
        bool playerSheathePending{ false };
        bool isEnding{ false };
        float animationPlaybackSpeed{ 1.0f };
        FixedLengthTimer fixedLengthTimer{};

        // used during center selection through menu
        RE::TESQuest* pendingQst{ nullptr };
        FurnitureMapping pendingFurnitureMap{};
        RE::Actor* pendingCenterAct{ nullptr };

      private:
        enum class CenterSelection
        {
            Actor,
            Furniture,
            SelectionMenu,
        };

        void FinalizeInstanceMake();
        void LogSceneProfile(size_t a_heightRemoved) const;
        void FilterScenesByDevices(FurniturePreference a_furniturePreference);
        void RollStraponScenes();
        SceneProfile GetSceneProfile() const;
        // the actors' height profile, also in OAA mode (GetSceneProfile is Normal there)
        SceneProfile ClassifySceneProfile() const;
        // the petite profile rules: a_profile compatible and short actors in the short roles (a_heightRules)
        std::vector<std::vector<RE::Actor*>> GetProfileAssignments(const Registry::Scene* a_scene, SceneProfile a_profile, bool a_heightRules) const;
        bool IsShortActor(RE::Actor* a_actor) const;
        bool IsCompatibleSceneProfile(const Registry::Scene* a_scene, SceneProfile a_profile) const;
        bool ShouldPreserveActorScale(RE::Actor* a_actor) const;
        // Human below fMinScale (stock refuses her) but above fPetiteAdultScale: admitted only by Petite Profiles
        bool IsAdmittedOnlyByPetite(RE::Actor* a_actor) const;
        // the scene scale for a preserved petite actor below fPetiteMinScale; nullopt = keep her own height
        std::optional<float> GetPetiteFloorScale(RE::Actor* a_actor) const;
        bool HasOnlyHumanActors() const;
        // human-only scene with OStim Anchor Align active: real heights, only scenes animated for equal heights
        bool IsRealHeightScene() const;
        // a_scene was animated for a height difference and OAA does nothing in it at all (told by GetPositionHeights)
        bool IsLeftAloneByOAA(const Registry::Scene* a_scene) const;
        // Real-height scene, but a_scene was animated for a height difference and OAA leaves the scene, or at least the
        // heights in it, alone: SexLab sizes the actors itself, by the petite rules, as without OAA
        bool IsSizedBySexLab(const Registry::Scene* a_scene) const;
        // scenes are checked against actor heights (petite profiles, or real heights with OAA)
        bool UsesHeightRules() const;
        std::vector<std::vector<RE::Actor*>> GetCompatibleAssignments(const Registry::Scene* a_scene) const;
        RE::Actor* InitializeReferences(const std::vector<RE::Actor*>& a_submissives);
        std::vector<Registry::ActorFragment> InitializeScenes(const SceneMapping& a_scenes, FurniturePreference a_furniturePreference);
        std::vector<const Registry::Scene*>& InitializeCenter(RE::Actor* centerAct, FurniturePreference furniturePreference);
        bool InitializeFixedCenter(RE::Actor* centerAct, std::vector<const Registry::Scene*>& prioScenes, REX::EnumSet<Registry::FurnitureType::Value> sceneTypes);
        CenterSelection GetSelectionMethod(FurniturePreference furniturePreference);
        void InitializeCenterRefMenu(const FurnitureMapping& a_furnitures, RE::Actor* a_tmpCenter);
        FurnitureMapping GetUniqueFurnituesOfTypeInBound(RE::Actor* a_centerAct, REX::EnumSet<Registry::FurnitureType::Value> a_furnitureTypes);
        std::vector<const RE::TESObjectREFR*> GetPositionRefs() const;
        static std::optional<Registry::FurnitureOffset> PickFurnitureOffset(const std::vector<Registry::FurnitureOffset>& a_offsets, const std::function<bool(Registry::FurnitureType)>& a_isCompatible);
        bool GetActiveClips(RE::Actor* a_actor, std::vector<ActiveClip>& a_clips) const;
        bool QueueActorRecoveries(bool a_preparationBarrier);
        void TryStartAnimations();
        bool HoldAnimation(PendingAnimation& a_pending);
        void ReleaseAnimations();
        bool StartFixedLengthTimer();
        void CancelFixedLengthTimer();
        void UpdateFixedLengthTimer(float a_delta);
        void UpdatePendingAnimations(float a_delta);
        void UpdateHeels(float a_delta);
        void UpdatePendingRecoveries(float a_delta);
        void ReassertPlacement(size_t a_position, bool a_force);
        static void RestorePreparedActors(RE::TESQuest* a_linkedQst);

      private:
        static inline std::shared_mutex _mInstances{};
        static inline std::vector<std::unique_ptr<Instance>> instances{};
        static inline std::vector<std::unique_ptr<Instance>> pendingInstances{};
    };

}  // namespace Thread
