#include "Thread.h"

#include "Integration/OAA.h"
#include "Registry/Define/Sex.h"
#include "Registry/StraponRoles.h"
#include "Registry/Util/Scale.h"
#include "Registry/Util/RayCast.h"
#include "Registry/Util/RayCast/Offsets.h"
#include "Thread/Interface/FurnSelectMenu.h"
#include "Util/Navmesh.h"
#include "Util/WallDetector.h"
#include "Util/World.h"
#include <future>
#include <tuple>

namespace
{
    // Voices only: petite voices are tagged Petite, loli (female) or shota (male). Scene profiles use
    // AdultHeight::SceneProfileMask, where shota is not a profile tag.
    constexpr std::string_view PETITE_ADULT_VOICE_TAG{ "~Petite,~loli,~shota" };

    bool HasSceneTag(const Registry::Scene* a_scene, const std::string_view a_tag)
    {
        return a_scene && a_scene->IsCompatibleTags(Registry::TagDetails{ a_tag });
    }

    unsigned GetSceneProfileMask(const Registry::Scene* a_scene)
    {
        return Thread::AdultHeight::SceneProfileMask([a_scene](std::string_view a_tag) { return HasSceneTag(a_scene, a_tag); });
    }

    std::optional<std::vector<Thread::AdultHeight::Role>> GetSceneRoleData(const Registry::Scene* a_scene)
    {
        std::vector<Thread::AdultHeight::Role> roles;
        for (size_t i = 0; i < a_scene->CountPositions(); ++i) {
            const auto* role = a_scene->GetNthPosition(i);
            if (!role || !role->IsHuman()) return std::nullopt;
            // Futa is an allowed actor alternative, not a second height-role gender for a Male|Futa slot.
            roles.push_back({ role->IsMale(), role->IsFemale() || (role->IsFuta() && !role->IsMale()), role->data.GetScale(),
                role->HasExtraCstm("AdultPetite"), role->HasExtraCstm("AdultNormal") });
        }
        return roles;
    }

    std::optional<std::vector<bool>> GetSceneHeightRoles(const Registry::Scene* a_scene)
    {
        const auto roles = GetSceneRoleData(a_scene);
        if (!roles) return std::nullopt;
        return Thread::AdultHeight::ResolveRoles(*roles, GetSceneProfileMask(a_scene), Settings::fPetiteAdultScale);
    }

    bool IsUnmarkedPetiteFemalePairScene(const Registry::Scene* a_scene, Thread::AdultHeight::Profile a_profile, size_t a_actorCount)
    {
        const auto roles = GetSceneRoleData(a_scene);
        return roles && Thread::AdultHeight::IsUnmarkedPetiteFemalePair(a_profile, a_actorCount, *roles,
            GetSceneProfileMask(a_scene), Settings::fPetiteAdultScale);
    }

    // ---- Devious Devices rules (SLPP-002) ---------------------------------------------------------------------
    // Devious Devices filters a scene only after it started (zadBQ00.Logic on HookAnimationStart) and, when the
    // scene conflicts with the worn devices, replaces it through the legacy API - which under P+ ends the scene or
    // falls back to a vaginal/anal one through a closed suit. Applying DD's own rules here, while the thread still
    // holds its candidate scenes, means DD finds no conflict and leaves the scene alone.
    struct DeviceKeywords
    {
        RE::BGSKeyword* belt{ nullptr };
        RE::BGSKeyword* suit{ nullptr };
        RE::BGSKeyword* plugVaginal{ nullptr };
        RE::BGSKeyword* plugAnal{ nullptr };
        RE::BGSKeyword* bra{ nullptr };
        RE::BGSKeyword* gag{ nullptr };
        RE::BGSKeyword* gagPanel{ nullptr };
        RE::BGSKeyword* permitVaginal{ nullptr };
        RE::BGSKeyword* permitAnal{ nullptr };
        RE::BGSKeyword* permitOral{ nullptr };
        RE::BGSKeyword* armbinder{ nullptr };
        RE::BGSKeyword* elbowbinder{ nullptr };
        RE::BGSKeyword* elbowTie{ nullptr };
        RE::BGSKeyword* straitJacket{ nullptr };
        RE::BGSKeyword* yoke{ nullptr };
        RE::BGSKeyword* yokeBB{ nullptr };
        RE::BGSKeyword* cuffsFront{ nullptr };
        RE::BGSKeyword* petSuit{ nullptr };
        bool            loaded{ false };

        static const DeviceKeywords& Get()
        {
            static const DeviceKeywords keywords = [] {
                DeviceKeywords k;
                const auto kw = [](const char* a_id) { return RE::TESForm::LookupByEditorID<RE::BGSKeyword>(a_id); };
                k.belt = kw("zad_DeviousBelt");
                k.suit = kw("zad_DeviousSuit");
                k.plugVaginal = kw("zad_DeviousPlugVaginal");
                k.plugAnal = kw("zad_DeviousPlugAnal");
                k.bra = kw("zad_DeviousBra");
                k.gag = kw("zad_DeviousGag");
                k.gagPanel = kw("zad_DeviousGagPanel");
                k.permitVaginal = kw("zad_PermitVaginal");
                k.permitAnal = kw("zad_PermitAnal");
                k.permitOral = kw("zad_PermitOral");
                k.armbinder = kw("zad_DeviousArmbinder");
                k.elbowbinder = kw("zad_DeviousArmbinderElbow");
                k.elbowTie = kw("zad_DeviousElbowTie");
                k.straitJacket = kw("zad_DeviousStraitJacket");
                k.yoke = kw("zad_DeviousYoke");
                k.yokeBB = kw("zad_DeviousYokeBB");
                k.cuffsFront = kw("zad_DeviousCuffsFront");
                k.petSuit = kw("zad_DeviousPetSuit");
                k.loaded = k.belt && k.suit && k.gag && k.permitVaginal && k.permitAnal && k.armbinder && k.yoke;
                logger::info("Device scene filter: Devious Devices keywords {}.", k.loaded ? "found" : "not found, filter off");
                return k;
            }();
            return keywords;
        }
    };

    // the worn armor carrying a_device; nullptr when none (DD: GetWornRenderedDeviceByKeyword)
    RE::TESObjectARMO* WornDevice(RE::Actor* a_actor, RE::BGSKeyword* a_device)
    {
        if (!a_device) {
            return nullptr;
        }
        const auto changes = a_actor->GetInventoryChanges();
        if (!changes || !changes->entryList) {
            return nullptr;
        }
        for (const auto& entry : *changes->entryList) {
            const auto armor = entry && entry->object ? entry->object->As<RE::TESObjectARMO>() : nullptr;
            if (armor && entry->IsWorn() && armor->HasKeyword(a_device)) {
                return armor;
            }
        }
        return nullptr;
    }

    // a worn device of this kind that does not carry the permit keyword (DD: IsBlockedVaginal / IsBlockedAnal)
    bool Blocks(RE::Actor* a_actor, RE::BGSKeyword* a_device, RE::BGSKeyword* a_permit)
    {
        const auto device = WornDevice(a_actor, a_device);
        return device && !(a_permit && device->HasKeyword(a_permit));
    }

    bool Wears(RE::Actor* a_actor, RE::BGSKeyword* a_device)
    {
        return WornDevice(a_actor, a_device) != nullptr;
    }

    struct DeviceRules
    {
        bool             permitVaginal{ true };
        bool             permitAnal{ true };
        bool             permitBoobs{ true };
        bool             permitOral{ true };
        bool             noBindings{ true };
        bool             noPetSuit{ true };
        std::string_view boundTag{};  // the scene tag made for the worn binding: Armbinder / Yoke / Cuffs

        bool Restricted() const { return !permitVaginal || !permitAnal || !permitBoobs || !permitOral || !noBindings || !noPetSuit; }

        std::string ToString() const
        {
            return std::format("vaginal={} anal={} boobs={} oral={} bound={} petsuit={} prefer={}", permitVaginal, permitAnal, permitBoobs, permitOral, !noBindings, !noPetSuit,
                boundTag.empty() ? std::string_view{ "-" } : boundTag);
        }
    };

    DeviceRules GetDeviceRules(const std::vector<RE::Actor*>& a_actors)
    {
        DeviceRules rules;
        const auto& k = DeviceKeywords::Get();
        if (!k.loaded) {
            return rules;
        }
        for (const auto actor : a_actors) {
            if (!actor) {
                continue;
            }
            rules.permitVaginal = rules.permitVaginal && !Blocks(actor, k.belt, k.permitVaginal) && !Blocks(actor, k.suit, k.permitVaginal) && !Blocks(actor, k.plugVaginal, k.permitVaginal);
            rules.permitAnal = rules.permitAnal && !Blocks(actor, k.belt, k.permitAnal) && !Blocks(actor, k.suit, k.permitAnal) && !Blocks(actor, k.plugAnal, k.permitAnal);
            rules.permitBoobs = rules.permitBoobs && !Wears(actor, k.bra) && !Wears(actor, k.suit);
            rules.permitOral = rules.permitOral && !(Wears(actor, k.gag) && !Wears(actor, k.gagPanel) && !Wears(actor, k.permitOral));
            // DD: zadlibs.NeedsBoundAnim
            if (Wears(actor, k.armbinder) || Wears(actor, k.elbowbinder) || Wears(actor, k.elbowTie) || Wears(actor, k.straitJacket)) {
                rules.noBindings = false;
                rules.boundTag = "Armbinder";
            } else if (Wears(actor, k.yoke) || Wears(actor, k.yokeBB)) {
                rules.noBindings = false;
                rules.boundTag = "Yoke";
            } else if (Wears(actor, k.cuffsFront)) {
                rules.noBindings = false;
                rules.boundTag = "Cuffs";
            }
            if (Wears(actor, k.petSuit)) {
                rules.noBindings = false;
                rules.noPetSuit = false;
            }
        }
        return rules;
    }

    // DD: the "does not conflict" test of zadBQ00.Logic (DD never replaces NoSwap / DeviousDevice / Estrus scenes,
    // but a closed belt or suit still rules out vaginal and anal ones)
    bool IsAllowedByDevices(const Registry::Scene* a_scene, const DeviceRules& a_rules)
    {
        const auto has = [&](std::string_view a_tag) { return HasSceneTag(a_scene, a_tag); };
        bool openings = (a_rules.permitVaginal || !(has("Vaginal") || has("Pussy"))) && (a_rules.permitAnal || !has("Anal"));
        if (!a_rules.permitVaginal && !a_rules.permitAnal) {
            // a closed crotch (hobble suit, belt): cunnilingus, fingering, facesitting, 69 or grinding scenes carry no
            // Vaginal/Pussy tag, so they are ruled out by name. What is left must name an act that needs no crotch
            // (an untagged scene may well be intercourse): blowjob, handjob, boobjob, footjob, kissing, spanking, lead-ins
            constexpr std::array crotch{ "Cunnilingus"sv, "Fingering"sv, "Masturbation"sv, "Facesit"sv, "Facesitting"sv, "69"sv, "Sixtynine"sv, "Grinding"sv,
                "Tribadism"sv, "Penetration"sv, "Toys"sv, "Fisting"sv };
            constexpr std::array safe{ "Blowjob"sv, "Handjob"sv, "Boobjob"sv, "Footjob"sv, "Kissing"sv, "Spanking"sv, "LeadIn"sv, "Teasing"sv };
            openings = openings && std::ranges::any_of(safe, has) && std::ranges::none_of(crotch, has);
        }
        if (has("NoSwap") || has("DeviousDevice") || has("Estrus")) {
            return openings;
        }
        return openings && (a_rules.permitBoobs || !has("Boobjob")) && (a_rules.permitOral || !has("Oral")) && (a_rules.noBindings || (a_rules.noPetSuit && !has("Handjob")));
    }

    std::string_view SceneProfileName(const Thread::Instance::SceneProfile a_profile)
    {
        switch (a_profile) {
        case Thread::Instance::SceneProfile::PetiteFemale:
            return "PetiteFemale";
        case Thread::Instance::SceneProfile::PetiteMaleSMF:
            return "PetiteMaleSMF";
        case Thread::Instance::SceneProfile::PetiteMaleMSMF:
            return "PetiteMaleMSMF";
        case Thread::Instance::SceneProfile::PetiteMaleSMSMF:
            return "PetiteMaleSMSMF";
        case Thread::Instance::SceneProfile::PetiteMaleSMFF:
            return "PetiteMaleSMFF";
        case Thread::Instance::SceneProfile::MetadataRequired:
            return "MetadataRequired";
        case Thread::Instance::SceneProfile::Normal:
        default:
            return "Normal";
        }
    }
}

namespace Thread
{
    Instance::Position::Position(RE::BGSRefAlias* alias, RE::Actor* actor, bool submissive, bool dominant) :
      alias(alias), data(actor, submissive), handle(actor ? actor->GetHandle() : RE::ActorHandle{})
    {
        const auto library = Registry::Library::GetSingleton();
        if (Settings::bPatchPetite) {
            // the height is read once (GetPetiteHeight walks the skeleton and logs)
            const bool shortAdult = data.IsHuman() && data.GetPetiteHeight() <= Settings::fPetiteAdultScale;
            voice = library->GetVoice(actor, Registry::TagDetails{ shortAdult ? PETITE_ADULT_VOICE_TAG : "-Petite,-loli,-shota"sv });
            if (!voice) {
                // No voice of that kind is installed for this race and sex: any voice beats a silent actor
                logger::warn("No {} voice found for actor {:X}; using any voice.", shortAdult ? "Petite" : "normal", actor->GetFormID());
                voice = library->GetVoice(actor, { "" });
            }
        } else {
            voice = library->GetVoice(actor, { "" });
        }
        if (data.IsHuman()) {
            Registry::TagDetails tags{ submissive ? "Victim" : (dominant ? "Aggressor" : "") };
            expression = library->GetExpression(tags);
        } else {
            expression = nullptr;
        }
    }

    Instance::Instance(RE::TESQuest* a_linkedQst, const std::vector<RE::Actor*>& a_submissives, const SceneMapping& a_scenes, FurniturePreference a_furniturepref) :
      linkedQst(a_linkedQst), petiteProfilesEnabled(Settings::bPatchPetite), oaaRealHeights((Integration::OAA::Detect(), Integration::OAA::IsActive())),
      oaaReadsHeights(oaaRealHeights && Integration::OAA::ReadsHeights()),
      oaaLeavesScenes(oaaRealHeights && Integration::OAA::CanLeaveScenes()),
      center(nullptr), scenes({})
    {
        const auto centerAct = InitializeReferences(a_submissives);
        const auto fragments = InitializeScenes(a_scenes, a_furniturepref);
        if (Settings::bPatchDevices) {
            FilterScenesByDevices(a_furniturepref);
        }
        RollStraponScenes();  // before the center: furniture is chosen for the scenes that can play
        InitializeCenter(centerAct, a_furniturepref);
        if (Instance::pendingQst != nullptr) {
            return;  // pending impl handled by FinalizeCenterRefSelection()
        }
        FinalizeInstanceMake();
    }

    void Instance::FinalizeInstanceMake()
    {
        auto& priorityScenes = scenes[SceneType::Custom].empty() ? scenes[SceneType::Primary] : scenes[SceneType::Custom];
        const auto& centerTy = center.offset.type;
        std::erase_if(setAsideScenes, [&](const auto* scene) { return !scene->IsCompatibleFurniture(centerTy); });
        if (!setAsideScenes.empty() && std::ranges::none_of(priorityScenes, [&](const auto* scene) { return scene->IsCompatibleFurniture(centerTy); })) {
            logger::info("Strap-on roll: no scene of the rolled kind fits the center, using the other kind.");
            priorityScenes = std::exchange(setAsideScenes, {});
        }
        for (auto&& sceneArr : scenes) {
            const auto removed = std::erase_if(sceneArr, [&](const auto& scene) {
                return !scene->IsCompatibleFurniture(centerTy);  // every scene here already passed the height rules
            });
            if (&sceneArr == &priorityScenes) {
                if (sceneArr.empty())
                    throw std::runtime_error("No compatible scenes found for thread.");
                const auto centerName = center.GetRef() ? center.GetRef()->GetDisplayFullName() : "None";
                const auto centerId = center.GetRef() ? center.GetRef()->GetFormID() : 0;
                const auto totalScenes = sceneArr.size() + removed;
                logger::info("Thread validated. Center: {}, {:X}, Scenes: {}/{} scenes are compatible.", centerName, centerId, sceneArr.size(), totalScenes);
            }
        }
        const auto firstScene = Random::draw(scenes[SceneType::LeadIn].empty() ? priorityScenes : scenes[SceneType::LeadIn]);
        [[maybe_unused]] const auto success = SetActiveScene(firstScene);
        assert(success && "Failed to set active scene.");
    }

    void Instance::LogSceneProfile(size_t totalFiltered) const
    {
        const auto profile = GetSceneProfile();
        if (IsRealHeightScene()) {
            if (oaaLeavesScenes) {
                logger::info("Petite adult scene filter: OStim Anchor Align mode (real heights, Petite scenes left alone by OAA), actors={}, removed {} scene(s) without a valid role assignment.",
                    SceneProfileName(ClassifySceneProfile()), totalFiltered);
            } else if (oaaReadsHeights) {
                logger::info("Petite adult scene filter: OStim Anchor Align mode (real heights, OAA reads the position heights), actors={}, removed {} scene(s) without a valid role assignment.",
                    SceneProfileName(ClassifySceneProfile()), totalFiltered);
            } else {
                logger::info("Petite adult scene filter: OStim Anchor Align mode (real heights), actors={}, removed {} scene(s) whose heights OAA would correct or without a valid role assignment.",
                    SceneProfileName(ClassifySceneProfile()), totalFiltered);
            }
            if (scenes[SceneType::Primary].empty() && scenes[SceneType::Custom].empty()) {
                logger::warn("OStim Anchor Align mode: no scene fits these actors at their real heights.");
            }
            return;
        }
        logger::info("Petite adult scene filter: profile={}, removed {} scene(s).", SceneProfileName(profile), totalFiltered);
        if (HasOnlyHumanActors()) {
            size_t pairScenes = 0;
            for (const auto& sceneArr : scenes) {
                pairScenes += (size_t)std::ranges::count_if(sceneArr, [&](const auto* s) { return IsUnmarkedPetiteFemalePairScene(s, profile, positions.size()); });
            }
            if (pairScenes) {
                logger::info("Petite female pair exception: kept {} Petite-tagged female-female scene(s) without role marks.", pairScenes);
            }
        }
        if (scenes[SceneType::Primary].empty() && scenes[SceneType::Custom].empty()) {
            logger::warn("Adult height compatibility: no compatible scene/role assignment for profile {}. Missing or ambiguous role metadata is not repaired by resizing actors.", SceneProfileName(profile));
        }
    }

    bool Instance::HasOnlyHumanActors() const
    {
        return !positions.empty() && std::ranges::all_of(positions, [](const auto& p) { return p.data.IsHuman(); });
    }

    bool Instance::IsRealHeightScene() const
    {
        return oaaRealHeights && HasOnlyHumanActors();
    }

    bool Instance::IsLeftAloneByOAA(const Registry::Scene* a_scene) const
    {
        if (!a_scene || !oaaLeavesScenes || !IsRealHeightScene()) return false;
        const auto roles = GetSceneHeightRoles(a_scene);
        return AdultHeight::IsHeightDifferenceScene(GetSceneProfileMask(a_scene), roles.value_or(std::vector<bool>{}));
    }

    bool Instance::IsSizedBySexLab(const Registry::Scene* a_scene) const
    {
        if (!a_scene || !petiteProfilesEnabled || !IsRealHeightScene()) return false;
        if (IsLeftAloneByOAA(a_scene)) return true;
        return GetSceneProfileMask(a_scene) != 0 &&
               Integration::OAA::LeavesHeightsAlone([tags = a_scene->tags.AsVector()](std::string_view a_tag) {
                   // what OAA gets from SexLabRegistry.GetSceneTags; a tag added as an annotation is not in it
                   return std::ranges::any_of(tags, [&](const auto& tag) { return _stricmp(tag.c_str(), std::string{ a_tag }.c_str()) == 0; });
               });
    }

    std::vector<RE::NiPointer<RE::Actor>> Instance::GetSteadyArmActors()
    {
        std::vector<RE::NiPointer<RE::Actor>> actors{};
        if (!Settings::bOAASteadyArms) {
            return actors;
        }
        std::shared_lock lock{ _mInstances };
        for (auto&& instance : instances) {
            if (!instance->activeStage || !instance->oaaRealHeights || instance->activeSceneLeftAlone) {
                continue;
            }
            for (const auto& position : instance->positions) {
                if (!position.data.IsHuman()) {
                    continue;  // OAA never bends a creature's limbs
                }
                if (auto actor = position.handle.get()) {
                    actors.push_back(std::move(actor));
                }
            }
        }
        return actors;
    }

    bool Instance::UsesHeightRules() const
    {
        return petiteProfilesEnabled || IsRealHeightScene();
    }

    Instance::SceneProfile Instance::GetSceneProfile() const
    {
        return IsRealHeightScene() ? SceneProfile::Normal : ClassifySceneProfile();
    }

    Instance::SceneProfile Instance::ClassifySceneProfile() const
    {
        std::vector<AdultHeight::Participant> actors;
        for (const auto& p : positions) {
            actors.push_back({ p.data.IsSex(Registry::Sex::Male), p.data.IsSex(Registry::Sex::Female) || p.data.IsSex(Registry::Sex::Futa),
                p.data.IsHuman() ? p.data.GetPetiteHeight() : 1.0f });
        }
        const auto profile = AdultHeight::Classify(actors, Settings::fPetiteAdultScale);
        // This change owns adult humanoid roles; retain the legacy fallback for other actor compositions.
        return !HasOnlyHumanActors() && profile == SceneProfile::MetadataRequired ? SceneProfile::Normal : profile;
    }

    bool Instance::IsCompatibleSceneProfile(const Registry::Scene* a_scene, const SceneProfile a_profile) const
    {
        if (!a_scene) return false;
        const auto mask = GetSceneProfileMask(a_scene);
        if (!HasOnlyHumanActors()) {
            const auto profile = AdultHeight::DecodeProfile(mask);
            return profile && *profile == a_profile;
        }
        const auto roles = GetSceneHeightRoles(a_scene);
        return roles && AdultHeight::MatchesProfile(a_profile, mask, *roles);
    }

    std::vector<std::vector<RE::Actor*>> Instance::GetCompatibleAssignments(const Registry::Scene* a_scene) const
    {
        if (a_scene && IsRealHeightScene()) {
            // Real heights, aligned by OStim Anchor Align. Untagged scenes with no short role: any height mix (OAA
            // reads their role scales as the animated heights when it reads ours, else only roles near 1.0).
            const auto roles = GetSceneHeightRoles(a_scene);
            const auto roleData = GetSceneRoleData(a_scene);
            if (!roles || !roleData) return {};
            std::vector<float> roleScales;
            for (const auto& r : *roleData) roleScales.push_back(r.scale);
            const auto mask = GetSceneProfileMask(a_scene);
            if (oaaReadsHeights ? AdultHeight::AcceptsWithRoleScales(mask, *roles, roleScales) : AdultHeight::AcceptsAtRealHeight(mask, *roles, roleScales)) {
                std::vector<Registry::ActorFragment> fragments;
                for (const auto& p : positions) fragments.push_back(p.data);
                return a_scene->FindAssignments(fragments);
            }
            // Scenes made for a height difference (Petite, smf, short roles): only when OAA leaves them alone or reads
            // the heights, with the petite rules, so the short actors take the short roles they are animated for.
            return oaaReadsHeights || IsLeftAloneByOAA(a_scene) || IsSizedBySexLab(a_scene) ? GetProfileAssignments(a_scene, ClassifySceneProfile(), true) : std::vector<std::vector<RE::Actor*>>{};
        }
        return GetProfileAssignments(a_scene, GetSceneProfile(), petiteProfilesEnabled);
    }

    bool Instance::IsShortActor(RE::Actor* a_actor) const
    {
        const auto p = std::ranges::find_if(positions, [a_actor](const auto& it) { return it.data.GetActor() == a_actor; });
        return p != positions.end() && p->data.GetPetiteHeight() <= Settings::fPetiteAdultScale;
    }

    std::vector<std::vector<RE::Actor*>> Instance::GetProfileAssignments(const Registry::Scene* a_scene, SceneProfile a_profile, bool a_heightRules) const
    {
        if (!a_scene || (a_heightRules && !IsCompatibleSceneProfile(a_scene, a_profile))) return {};
        std::vector<Registry::ActorFragment> fragments;
        for (const auto& p : positions) fragments.push_back(p.data);
        auto found = a_scene->FindAssignments(fragments);
        if (!a_heightRules || !HasOnlyHumanActors()) return found;
        if (std::ranges::any_of(positions, [](const auto& p) {
            return !std::isfinite(p.data.GetScale()) || p.data.GetScale() <= 0.0f;
        })) return {};
        const auto roles = GetSceneHeightRoles(a_scene);
        if (!roles) return {};
        // Owner exception: the scene does not mark which woman is petite. Billyy's Petite packs animate the petite
        // woman in the first position (owner checked 31 Petite Lesbian scenes in game 2026-11-11: with the petite
        // actor in A2 every one was swapped), so she goes first; the other order is kept only if nothing else fits.
        if (IsUnmarkedPetiteFemalePairScene(a_scene, a_profile, positions.size())) {
            std::vector<std::vector<RE::Actor*>> petiteFirst;
            std::ranges::copy_if(found, std::back_inserter(petiteFirst), [&](const auto& a) { return !a.empty() && IsShortActor(a.front()); });
            return petiteFirst.empty() ? found : petiteFirst;
        }
        std::erase_if(found, [&](const auto& assignment) {
            std::vector<bool> shortActors;
            for (auto* actor : assignment) {
                if (std::ranges::none_of(positions, [actor](const auto& it) { return it.data.GetActor() == actor; })) return true;
                shortActors.push_back(IsShortActor(actor));
            }
            return !AdultHeight::MatchesAssignment(shortActors, *roles);
        });
        return found;
    }

    std::vector<float> Instance::GetPositionHeights(const Registry::Scene* a_scene, const std::vector<RE::Actor*>& a_positions)
    {
        if (!a_scene || a_positions.empty() || a_positions.size() != a_scene->CountPositions()) return {};
        std::shared_lock lock{ _mInstances };
        for (auto&& instance : instances) {
            const auto& self = *instance;
            if (!self.IsRealHeightScene() || std::ranges::none_of(self.positions, [&](const auto& p) { return p.data.GetActor() == a_positions.front(); })) {
                continue;
            }
            // OAA reads scene, stage and positions in separate calls: answer only for the scene this thread plays now
            // (activeScene is read without the thread's own sync; a stale answer is dropped by OAA's next query)
            if (self.activeScene != a_scene) return {};
            if (self.IsLeftAloneByOAA(a_scene)) return AdultHeight::LeaveAloneHeights(a_positions.size());
            if (self.IsSizedBySexLab(a_scene)) return {};  // an OAA that knows no "leave alone" skips the heights by the tag
            const auto roles = GetSceneHeightRoles(a_scene);
            const auto roleData = GetSceneRoleData(a_scene);
            if (!roles || !roleData) return {};
            std::vector<float> roleScales;
            for (const auto& r : *roleData) roleScales.push_back(r.scale);
            std::vector<bool> shortActors;
            for (auto* actor : a_positions) shortActors.push_back(actor && self.IsShortActor(actor));
            return AdultHeight::AnimatedHeights(*roles, roleScales, shortActors);
        }
        return {};
    }

    bool Instance::IsAdmittedOnlyByPetite(RE::Actor* a_actor) const
    {
        const auto position = std::ranges::find_if(positions, [a_actor](const auto& p) { return p.data.GetActor() == a_actor; });
        // the same measure IsValidActorImpl compares with fMinScale
        return position != positions.end() && position->data.IsHuman() && Settings::bAllowShortAdultHumans &&
               position->data.GetScale() < Settings::fMinScale && position->data.GetPetiteHeight() > Settings::fPetiteAdultScale;
    }

    bool Instance::ShouldPreserveActorScale(RE::Actor* a_actor) const
    {
        const auto position = std::ranges::find_if(positions, [a_actor](const auto& p) {
            return p.data.GetActor() == a_actor;
        });
        if (position == positions.end() || !position->data.IsHuman() ||
            position->data.GetPetiteHeight() > Settings::fPetiteAdultScale) {
            return false;
        }
        // Unsupported adult mixes can only start with explicit compatible role metadata.
        if (HasOnlyHumanActors()) return true;
        // Equally short adult participants use ordinary scenes at their original scale.
        // Read the captured scales so dispatch order cannot change this decision.
        const auto allShort = std::ranges::all_of(positions, [](const auto& p) {
            return p.data.IsHuman() && p.data.GetPetiteHeight() <= Settings::fPetiteAdultScale;
        });
        return allShort || GetSceneProfile() != SceneProfile::Normal;
    }

    std::optional<float> Instance::GetPetiteFloorScale(RE::Actor* a_actor) const
    {
        const auto position = std::ranges::find_if(positions, [a_actor](const auto& p) { return p.data.GetActor() == a_actor; });
        // the scale captured when the thread was made: what is on screen now may already carry our own scaling
        return position == positions.end() ? std::nullopt : AdultHeight::PetiteFloorScale(position->data.GetScale(), Settings::fPetiteMinScale);
    }

    // Women only: one roll per thread decides between strap-on and lesbian scenes. The library offers far more of the first,
    // so an even draw over all of them plays little else. Done here and not in the library search: mods also start scenes
    // through the legacy animation lists. Scenes forced by a mod (Custom) are not touched.
    void Instance::RollStraponScenes()
    {
        const auto isWoman = [](const Position& a_position) {
            return a_position.data.IsHuman() && a_position.data.IsSex(Registry::Sex::Female) && a_position.data.IsNotSex(Registry::Sex::Male) &&
                a_position.data.IsNotSex(Registry::Sex::Futa);
        };
        if (!Settings::bPatchStraponScenes || positions.size() < 2 || !std::ranges::all_of(positions, isWoman) || !scenes[SceneType::Custom].empty()) {
            return;
        }
        // the rule of sslActorAlias.ReadyActor: a woman in a role not open to women wears a strap-on
        const auto isStrapon = [](const Registry::Scene* a_scene) {
            for (size_t i = 0; i < a_scene->CountPositions(); ++i) {
                if (!a_scene->GetNthPosition(i)->IsFemale()) {
                    return true;
                }
            }
            return false;
        };
        const auto roll = Random::draw<int>(1, 100);
        const bool wanted = Registry::StraponRoles::WantsStrapon(Settings::iStraponSceneChance, roll);
        auto& primary = scenes[SceneType::Primary];
        const auto total = primary.size();
        const auto strapon = std::ranges::count_if(primary, isStrapon);
        setAsideScenes = Registry::StraponRoles::SetAsideOtherKind(primary, wanted, isStrapon);
        Registry::StraponRoles::SetAsideOtherKind(scenes[SceneType::LeadIn], wanted, isStrapon);
        logger::info("Strap-on roll: {} of 100 (chance {}) -> {}; offered {} strap-on and {} lesbian scene(s), kept {}.", roll, Settings::iStraponSceneChance,
            wanted ? "strap-on" : "lesbian", strapon, total - strapon, primary.size());
    }

    void Instance::FilterScenesByDevices(FurniturePreference a_furniturePreference)
    {
        if (!Settings::bDeviceSceneFilter) {
            return;
        }
        std::vector<RE::Actor*> actors;
        std::vector<RE::Actor*> submissives;
        for (const auto& position : positions) {
            const auto actor = position.data.GetActor();
            actors.push_back(actor);
            if (position.data.IsSubmissive()) {
                submissives.push_back(actor);
            }
        }
        const auto rules = GetDeviceRules(actors);
        if (!rules.Restricted()) {
            return;
        }
        const bool wantMade = Settings::bDevicePreferBound && !rules.boundTag.empty();
        const auto allowed = [&](const Registry::Scene* a_scene) { return IsAllowedByDevices(a_scene, rules); };
        const auto made = [&](const Registry::Scene* a_scene) { return HasSceneTag(a_scene, rules.boundTag); };
        // the allowed scenes; with bound arms only the ones made for the binding, when there are any
        const auto narrow = [&](std::vector<const Registry::Scene*> a_list) {
            std::erase_if(a_list, [&](const auto* s) { return !allowed(s) || (UsesHeightRules() && GetCompatibleAssignments(s).empty()); });
            if (wantMade && std::ranges::any_of(a_list, made)) {
                std::erase_if(a_list, [&](const auto* s) { return !made(s); });
            }
            return a_list;
        };

        auto& custom = scenes[SceneType::Custom];
        auto& primary = scenes[SceneType::Primary];
        auto& leadIn = scenes[SceneType::LeadIn];
        const std::array<size_t, 3> before{ primary.size(), leadIn.size(), custom.size() };
        if (!custom.empty()) {
            // a mod asked for these scenes: filter them, but never empty them (DD's own fallback still runs)
            auto kept = narrow(custom);
            if (!kept.empty()) {
                custom = std::move(kept);
            } else {
                logger::warn("Device scene filter: none of the {} forced scenes fits the worn devices, left unchanged.", custom.size());
            }
        } else {
            auto kept = narrow(primary);
            if (kept.empty() || (wantMade && !std::ranges::any_of(kept, made))) {
                // nothing fitting among the caller's scenes: look through every scene registered for these actors
                const auto lib = Registry::Library::GetSingleton();
                auto subm = submissives;
                std::vector<const Registry::Scene*> found;
                do {
                    found = lib->LookupScenes(actors, {}, subm);
                    std::erase_if(found, [&](const auto* s) { return s->RequiresFurniture() && a_furniturePreference == FurniturePreference::Disallow; });
                    found = narrow(found);
                    if (!found.empty() || subm.empty())
                        break;
                    subm.pop_back();
                } while (true);
                // The library search knows nothing of the caller's tags. Keep at least the caller's intent of force:
                // a consensual request (kissing in an armbinder) never turns into a forced scene, and the other way round
                const bool callerForced = !primary.empty() && std::ranges::all_of(primary, [](const auto* s) { return s->tags.HasTag(Registry::Tag::Forced); });
                const bool callerGentle = !primary.empty() && std::ranges::none_of(primary, [](const auto* s) { return s->tags.HasTag(Registry::Tag::Forced); });
                if (callerForced || callerGentle) {
                    auto sameIntent = found;
                    std::erase_if(sameIntent, [&](const auto* s) { return s->tags.HasTag(Registry::Tag::Forced) != callerForced; });
                    // replacing scenes that fit is only worth it with the same intent; with nothing fitting, any scene beats none
                    if (!sameIntent.empty() || !kept.empty()) {
                        found = std::move(sameIntent);
                    }
                }
                if (!found.empty() && (kept.empty() || std::ranges::any_of(found, made))) {
                    kept = std::move(found);
                }
            }
            if (!kept.empty()) {
                primary = std::move(kept);
            } else {
                logger::warn("Device scene filter: no scene fits the worn devices ({}), scenes left unchanged.", rules.ToString());
            }
            // lead-ins play first: the same rules, and with bound arms only the ones made for the binding
            std::erase_if(leadIn, [&](const auto* s) { return !allowed(s) || (wantMade && !made(s)); });
        }
        logger::info("Device scene filter: {} -> scenes [{},{},{}] (were [{},{},{}]).", rules.ToString(), primary.size(), leadIn.size(), custom.size(), before[0], before[1],
            before[2]);
    }

    RE::Actor* Instance::InitializeReferences(const std::vector<RE::Actor*>& a_submissives)
    {
        RE::Actor* centerAct{ nullptr };
        linkedQst->aliasAccessLock.LockForRead();
        for (auto&& alias : linkedQst->aliases) {
            const auto aliasref = alias ? skyrim_cast<RE::BGSRefAlias*>(alias) : nullptr;
            if (!aliasref)
                continue;
            if (alias->aliasName == CENTER_REF_NAME) {
                center = { aliasref };
            } else if (const auto ref = aliasref->GetActorReference()) {
                positions.emplace_back(aliasref, ref, std::ranges::contains(a_submissives, ref), !a_submissives.empty());
                if (ref->IsPlayerRef() || !centerAct) {
                    centerAct = ref;
                }
            }
        }
        linkedQst->aliasAccessLock.UnlockForRead();
        const auto centerId = center.GetRef() ? center.GetRef()->GetFormID() : 0;
        const auto centerName = center.GetRef() ? center.GetRef()->GetDisplayFullName() : "None";
        logger::info("Thread initialized. Center: {}, {:X}, Actors: {}.", centerName, centerId, positions.size());
        return centerAct;
    }

    std::vector<Registry::ActorFragment> Instance::InitializeScenes(const SceneMapping& a_scenes, FurniturePreference a_furniturepref)
    {
        logger::info("Initializing scenes: [{},{},{}].", a_scenes[SceneType::Primary].size(), a_scenes[SceneType::LeadIn].size(), a_scenes[SceneType::Custom].size());
        const auto fragments = std::ranges::fold_left(positions, std::vector<Registry::ActorFragment>{}, [&](auto&& acc, const auto& it) {
            return (acc.push_back(it.data), acc);
        });
        // Height rules (Petite Profiles, OAA real heights) are part of "fits these actors", so a caller's list that
        // fits only by sex still falls back to the library search below, exactly as stock does for a list that
        // does not fit at all. With the rules off this is stock's FindAssignments test.
        const bool heightRules = UsesHeightRules();
        size_t heightRemoved = 0;
        const auto fits = [&](const Registry::Scene* a_scene) {
            if (!heightRules) {
                return !a_scene->FindAssignments(fragments).empty();
            }
            if (!GetCompatibleAssignments(a_scene).empty()) {
                return true;
            }
            heightRemoved += !a_scene->FindAssignments(fragments).empty();
            return false;
        };
        for (size_t i = 0; i < SceneType::Total; i++) {
            scenes[i] = std::ranges::fold_left(a_scenes[i], std::vector<const Registry::Scene*>{}, [&](auto&& acc, const Registry::Scene* it) {
                if (!fits(it)) {
                    logger::warn("Scene {}, {} has no assignments.", it->id, it->name);
                    return acc;
                } else if (it->RequiresFurniture() && a_furniturepref == FurniturePreference::Disallow) {
                    logger::warn("Scene {}, {} requires furniture, but furniture is disallowed.", it->id, it->name);
                    return acc;
                }
                acc.push_back(it);
                return acc;
            });
            if (i == SceneType::Primary && scenes[i].empty()) {
                logger::warn("No primary scenes found for thread.");
                const auto lib = Registry::Library::GetSingleton();
                auto [pos, subm] = std::ranges::fold_left(positions, std::pair{ std::vector<RE::Actor*>(), std::vector<RE::Actor*>() }, [&](auto&& acc, const auto& it) {
                    const auto actor = it.data.GetActor();
                    if (it.data.IsSubmissive()) {
                        acc.second.push_back(actor);
                    }
                    acc.first.push_back(actor);
                    return acc;
                });
                do {
                    scenes[i] = lib->LookupScenes(pos, {}, subm);
                    if (a_furniturepref == FurniturePreference::Disallow) {
                        std::erase_if(scenes[i], [](const Registry::Scene* a_scene) { return a_scene->RequiresFurniture(); });
                    }
                    if (heightRules) {
                        std::erase_if(scenes[i], [&](const auto* s) { return !fits(s); });
                    }
                    if (!scenes[i].empty())
                        break;
                    if (subm.empty())
                        break;
                    subm.pop_back();
                } while (true);
            }
        }
        logger::info("Scenes initialized: [{},{},{}].", scenes[SceneType::Primary].size(), scenes[SceneType::LeadIn].size(), scenes[SceneType::Custom].size());
        if (heightRules) {
            LogSceneProfile(heightRemoved);
        }
        return fragments;
    }

    std::vector<const Registry::Scene*>& Instance::InitializeCenter(RE::Actor* centerAct, FurniturePreference furniturePreference)
    {
        auto& prioScenes = scenes[SceneType::Custom].empty() ? scenes[SceneType::Primary] : scenes[SceneType::Custom];
        if (prioScenes.empty()) {
            throw std::runtime_error("No primary scenes found for thread.");
        }
        const auto sceneTypes = std::ranges::fold_left(prioScenes, REX::EnumSet{ Registry::FurnitureType::None }, [](auto&& acc, const auto& it) {
            return acc | it->GetFurnitureTypes();
        });
        const bool allRequireFurniture = std::ranges::all_of(prioScenes, [](const auto* a_scene) {
            return a_scene->RequiresFurniture();
        });
        FurnitureMapping furnitureMap;
        std::promise<bool> promise;
        auto future = promise.get_future();
        auto selectionMethod = GetSelectionMethod(furniturePreference);
        if (allRequireFurniture && furniturePreference != FurniturePreference::Disallow && selectionMethod == CenterSelection::Actor) {
            selectionMethod = CenterSelection::Furniture;
        }
        SKSE::GetTaskInterface()->AddTask([&]() mutable {
            if (((bool (*)(void))Offsets::NotOnGameThread.address())()) {
                logger::error("Task is not on valid thread, this should never happen and can cause random CTD/freezes");
            }
            try {
                if (center.GetRef() && InitializeFixedCenter(centerAct, prioScenes, sceneTypes)) {
                    logger::info("Using fixed center {:X} with offset {}.", center.GetRef()->GetFormID(), center.offset.type.ToString());
                } else if (sceneTypes == Registry::FurnitureType::None) {
                    logger::info("No Furniture scenes found in thread. Using actor {:X} as center.", centerAct->GetFormID());
                    center.SetReference(centerAct, {});
                } else if (selectionMethod == CenterSelection::Actor) {
                    logger::info("Using actor {:X} as center.", centerAct->GetFormID());
                    center.SetReference(centerAct, {});
                } else {
                    furnitureMap = GetUniqueFurnituesOfTypeInBound(centerAct, sceneTypes);
                    if (furnitureMap.empty()) {
                        logger::info("No furniture found in range. Using actor {:X} as center.", centerAct->GetFormID());
                        center.SetReference(centerAct, {});
                    } else if (selectionMethod == CenterSelection::SelectionMenu) {
                        promise.set_value(false);
                        return;
                    } else {
                        const auto& chosen = furnitureMap.front();
                        center.SetReference(chosen.ref, chosen.offset, chosen.worldCoordinates);
                        if (chosen.offset.type.Is(Registry::FurnitureType::None)) {
                            logger::info("Using actor {:X} as center.", centerAct->GetFormID());
                        } else if (chosen.worldCoordinates) {
                            logger::info("Using detected {} surface (source {:X}) as center.", chosen.offset.type.ToString(), chosen.displayFormId);
                        } else {
                            logger::info("Using furniture {:X} with offset {} as center.", chosen.ref->GetFormID(), chosen.offset.type.ToString());
                        }
                    }
                }
            } catch (const std::exception& e) {
                logger::error("Thread initialization failed: {}", e.what());
                if (!center.GetRef() && centerAct) {
                    center.SetReference(centerAct, {});
                }
            }
            promise.set_value(true);
        });
        future.wait();
        if (!future.get()) {
            InitializeCenterRefMenu(furnitureMap, centerAct);
        }
        return prioScenes;
    }

    bool Instance::InitializeFixedCenter(RE::Actor* centerAct, std::vector<const Registry::Scene*>& prioScenes, REX::EnumSet<Registry::FurnitureType::Value> sceneTypes)
    {
        const auto& details = center.details = Registry::Library::GetSingleton()->GetFurnitureDetails(center.GetRef());
        if (((bool (*)(void))Offsets::NotOnGameThread.address())()) {
            logger::error("Initialize Fixed Center called on wrong thread, not executing!");
            return false;
        }
        if (details) {
            const auto isCompatible = [&](Registry::FurnitureType a_type) {
                return std::ranges::any_of(prioScenes, [&](const auto& scene) { return scene->IsCompatibleFurniture(a_type); });
            };
            auto matched = PickFurnitureOffset(details->GetClosestCoordinatesInBound(center.GetRef(), sceneTypes, centerAct, GetPositionRefs()), isCompatible);
            if (!matched) {
                matched = PickFurnitureOffset(details->GetClosestCoordinates(center.GetRef(), sceneTypes, centerAct), isCompatible);
            }
            if (matched) {
                center.offset = *matched;
                return true;
            }
        }
        if (std::ranges::any_of(prioScenes, [](const auto& scene) { return scene->IsCompatibleFurniture(Registry::FurnitureType::None); })) {
            center.offset = { Registry::FurnitureType::None, {} };
            return true;
        }
        logger::warn("Center reference {:X} is not compatible with any scene.", center.GetRef()->GetFormID());
        return false;
    }

    std::optional<Registry::FurnitureOffset> Instance::PickFurnitureOffset(const std::vector<Registry::FurnitureOffset>& a_offsets, const std::function<bool(Registry::FurnitureType)>& a_isCompatible)
    {
        // Prefer a bed, otherwise the first compatible offset
        std::optional<Registry::FurnitureOffset> ret;
        for (const auto& offset : a_offsets) {
            if (!a_isCompatible(offset.type)) {
                continue;
            }
            if (offset.type.IsBed()) {
                return offset;
            }
            if (!ret) {
                ret = offset;
            }
        }
        return ret;
    }

    Instance::CenterSelection Instance::GetSelectionMethod(FurniturePreference furniturePreference)
    {
        if (furniturePreference == FurniturePreference::Disallow) {
            return CenterSelection::Actor;
        } else if (furniturePreference == FurniturePreference::Prefer) {
            return CenterSelection::Furniture;
        }
        const auto pickRandom = []() {
            return Random::draw<float>(0.0f, 1.0f) < Settings::fFurniturePreference ? CenterSelection::Furniture : CenterSelection::Actor;
        };
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto position = GetPosition(player);
        if (!position) {
            switch (Settings::FurnitureSlection(Settings::iNPCBed)) {
            case Settings::FurnitureSlection::Never:
                return CenterSelection::Actor;
            case Settings::FurnitureSlection::Always:
                return CenterSelection::Furniture;
            case Settings::FurnitureSlection::Sometimes:
                return pickRandom();
            default:
                logger::error("Invalid furniture selection setting (npc): {}", Settings::iNPCBed);
                return CenterSelection::Actor;
            }
        } else {
            switch (Settings::FurnitureSlection(Settings::iAskBed)) {
            case Settings::FurnitureSlection::Never:
                return CenterSelection::Actor;
            case Settings::FurnitureSlection::Always:
                return CenterSelection::Furniture;
            case Settings::FurnitureSlection::AskAlways:
                return CenterSelection::SelectionMenu;
            case Settings::FurnitureSlection::IfNotSubmissive:
                if (!position->data.IsSubmissive()) {
                    return CenterSelection::SelectionMenu;
                }
                __fallthrough;
            case Settings::FurnitureSlection::Sometimes:
                return pickRandom();
            default:
                logger::error("Invalid furniture selection setting (player): {}", Settings::iAskBed);
                return CenterSelection::Actor;
            }
        }
    }

    Instance::FurnitureMapping Instance::GetUniqueFurnituesOfTypeInBound(RE::Actor* a_centerAct, REX::EnumSet<Registry::FurnitureType::Value> a_furnitureTypes)
    {
        if (!a_centerAct) {
            return {};
        }

        const auto ignoredRefs = GetPositionRefs();

        std::vector<const RE::TESObjectREFR*> inUseFurniture{};
        std::vector<RE::NiPoint3> excludedWallPositions{};
        if (const auto processlist = RE::ProcessLists::GetSingleton()) {
            for (const auto& handle : processlist->highActorHandles) {
                const auto it = handle.get().get();
                if (!it || GetPosition(it))
                    continue;
                if (const auto furni = it->GetOccupiedFurniture().get()) {
                    inUseFurniture.push_back(furni.get());
                }
            }
        }
        {
            std::shared_lock lock{ _mInstances };
            for (const auto& inst : instances) {
                if (inst->isEnding) {
                    continue;
                }
                if (inst->center.worldCoordinates) {
                    excludedWallPositions.push_back(inst->center.worldCoordinates->AsNiPoint());
                } else if (const auto usedRef = inst->GetCenterRef()) {
                    inUseFurniture.push_back(usedRef);
                }
            }
        }

        const float scanRadius = Settings::fFurnitureScanRadius;
        const float scanRadiusSq = scanRadius * scanRadius;
        const float maxWalkDistance = scanRadius * 1.5f;
        const auto centerPos = a_centerAct->GetPosition();
        const auto library = Registry::Library::GetSingleton();

        struct CandidateRef
        {
            RE::TESObjectREFR* ref;
            const Registry::FurnitureDetails* details;
        };
        std::vector<CandidateRef> candidates{};
        std::vector<const RE::TESObjectREFR*> blockedDoors{};

        Util::ForEachObjectInRange(a_centerAct, maxWalkDistance, [&](RE::TESObjectREFR* a_ref) {
            if (!a_ref || a_ref->IsDisabled() || a_ref->IsDeleted()) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            if (Util::World::IsBlockingDoor(a_ref)) {
                blockedDoors.push_back(a_ref);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            if (a_ref->IsDestroyed() || centerPos.GetSquaredDistance(a_ref->GetPosition()) > scanRadiusSq) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            if (std::ranges::contains(inUseFurniture, a_ref)) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            const auto details = library->GetFurnitureDetails(a_ref);
            if (!details || details->GetTypes().none(a_furnitureTypes.get())) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            candidates.push_back({ a_ref, details });
            return RE::BSContainer::ForEachResult::kContinue;
        });

        const bool scanWalls = a_furnitureTypes.any(Registry::FurnitureType::Wall);
        if (candidates.empty() && !scanWalls) {
            return {};
        }

        const Util::World::NavmeshReachability navmesh{ a_centerAct, maxWalkDistance, blockedDoors, ignoredRefs };
        const auto fallbackReachDistance = [&](const RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_targetPos) -> std::optional<float> {
            auto refFilter = ignoredRefs;
            refFilter.push_back(a_ref);
            auto* cell = a_ref->GetParentCell();
            const glm::vec4 endPoint{ a_targetPos.x, a_targetPos.y, a_targetPos.z + 32.0f, 0.0f };
            const bool reachable = std::ranges::any_of(ignoredRefs, [&](const RE::TESObjectREFR* a_act) {
                const auto actPos = a_act->GetPosition();
                const glm::vec4 startPoint{ actPos.x, actPos.y, actPos.z + 56.0f, 0.0f };
                return !Raycast::hkpCastRayThrough(startPoint, endPoint, refFilter, cell, 8, Util::World::CanWalkPast).hit;
            });
            return reachable ? std::optional<float>{ centerPos.GetDistance(a_targetPos) } : std::nullopt;
        };

        struct ScoredFurniture
        {
            FurnitureCandidate candidate;
            float walkDist;
            float bestRefDist;
        };
        std::vector<ScoredFurniture> scoredResults{};

        for (const auto& [ref, details] : candidates) {
            const auto validOffsets = details->GetCoordinatesInBound(ref, a_furnitureTypes, ignoredRefs);
            if (validOffsets.empty()) {
                continue;
            }
            const Registry::Coordinate refCoord{ ref };
            std::map<Registry::FurnitureType, std::pair<Registry::Coordinate, float>> bestPerType{};
            for (const auto& [type, offset] : validOffsets) {
                const auto worldPos = offset.ApplyReturn(refCoord).AsNiPoint();
                const float snapRadius = type.IsBed() ? 110.0f : 80.0f;
                const auto walkDist = navmesh.HasNavmesh() ?
                                          navmesh.GetWalkDistance(worldPos, ref, snapRadius) :
                                          fallbackReachDistance(ref, worldPos);
                if (!walkDist) {
                    continue;
                }
                auto [it, inserted] = bestPerType.try_emplace(type, offset, *walkDist);
                if (!inserted && *walkDist < it->second.second) {
                    it->second = { offset, *walkDist };
                }
            }
            if (bestPerType.empty()) {
                continue;
            }
            const float bestRefDist = std::ranges::min(bestPerType | std::views::values | std::views::elements<1>);
            for (const auto& [type, entry] : bestPerType) {
                if (type.Is(Registry::FurnitureType::Wall)) {
                    excludedWallPositions.push_back(entry.first.ApplyReturn(refCoord).AsNiPoint());
                }
                scoredResults.push_back({
                    .candidate = { ref, { type, entry.first }, std::nullopt, ref->GetFormID() },
                    .walkDist = entry.second,
                    .bestRefDist = bestRefDist,
                });
            }
        }

        if (scanWalls && navmesh.HasNavmesh()) {
            constexpr float EXCLUDED_WALL_DEDUP_SQ = 90.0f * 90.0f;
            for (const auto& wall : Util::World::FindReachableWalls(navmesh, scanRadius)) {
                const auto wallPos = wall.coordinates.AsNiPoint();
                const bool nearExcluded = std::ranges::any_of(excludedWallPositions, [&](const RE::NiPoint3& a_pos) {
                    return wallPos.GetSquaredDistance(a_pos) <= EXCLUDED_WALL_DEDUP_SQ;
                });
                if (nearExcluded) {
                    continue;
                }
                scoredResults.push_back({
                    .candidate = { a_centerAct, { Registry::FurnitureType::Wall }, wall.coordinates, wall.sourceFormId },
                    .walkDist = wall.walkDist,
                    .bestRefDist = wall.walkDist,
                });
            }
        }

        // Authored furniture (beds/chairs/tables) takes priority over generic room walls
        // unless the actor is already standing right up against a wall or no other furniture exists.
        constexpr float WALL_IMMEDIATE_RADIUS = 90.0f;
        const auto sortKey = [](const ScoredFurniture& a_item) {
            const bool isDynamicWall = a_item.candidate.worldCoordinates.has_value();
            return std::tuple{
                isDynamicWall && a_item.walkDist > WALL_IMMEDIATE_RADIUS,
                a_item.bestRefDist,
                isDynamicWall,
                a_item.candidate.ref->GetFormID(),
                !a_item.candidate.offset.type.IsBed(),
                a_item.walkDist
            };
        };
        std::ranges::sort(scoredResults, {}, sortKey);
        return scoredResults | std::views::transform(&ScoredFurniture::candidate) | std::ranges::to<FurnitureMapping>();
    }

    void Instance::InitializeCenterRefMenu(const FurnitureMapping& a_furnitures, RE::Actor* a_tmpCenter)
    {
        std::vector<Interface::FurnSelectMenu::Item> items;
        const auto actName = std::format("{}", a_tmpCenter->GetDisplayFullName());
        const auto actID = std::format("0x{:X}", a_tmpCenter->GetFormID());
        items.emplace_back(actName, "", actID);
        for (const auto& candidate : a_furnitures) {
            const auto itemName = candidate.worldCoordinates ? std::string{} : std::format("{}", candidate.ref->GetDisplayFullName());
            const auto itemType = std::format("{}", candidate.offset.type.ToString());
            const auto itemID = candidate.displayFormId ? std::format("0x{:X}", candidate.displayFormId) : std::string{};
            items.emplace_back(itemName, itemType, itemID);
        }
        Instance::pendingFurnitureMap = a_furnitures;
        Instance::pendingCenterAct = a_tmpCenter;
        Instance::pendingQst = linkedQst;
        Interface::FurnSelectMenu::GetSingleton().Open(linkedQst, items);
    }

    void Instance::SetCenterRefSelected(size_t a_index)
    {
        // Called by Interface::FurnSelectMenu
        if (a_index == 0 || a_index > pendingFurnitureMap.size()) {
            logger::info("SetCenterRefSelected: using actor {:X} as center.", Instance::pendingCenterAct->GetFormID());
            center.SetReference(Instance::pendingCenterAct, {});
        } else {
            const auto selected = pendingFurnitureMap.at(a_index - 1);
            center.SetReference(selected.ref, selected.offset, selected.worldCoordinates);
            if (selected.offset.type.Is(Registry::FurnitureType::None)) {
                logger::info("SetCenterRefSelected: using actor {:X} as center.", pendingCenterAct->GetFormID());
            } else if (selected.worldCoordinates) {
                logger::info("SetCenterRefSelected: using detected {} surface (source {:X}) as center.", selected.offset.type.ToString(), selected.displayFormId);
            } else {
                logger::info("SetCenterRefSelected: using furniture {:X} with offset {} as center.", selected.ref->GetFormID(), selected.offset.type.ToString());
            }
        }
        Instance::pendingFurnitureMap.clear();
        Instance::pendingCenterAct = nullptr;
        const auto qst = Instance::pendingQst;
        Instance::pendingQst = nullptr;
        FinalizeCenterRefSelection(qst);
    }

    void Instance::FinalizeCenterRefSelection(RE::TESQuest* a_linkedQst)
    {
        std::thread([a_linkedQst]() {
            std::unique_ptr<Instance> instance{};
            {
                std::unique_lock lock{ _mInstances };
                const auto it = std::ranges::find_if(pendingInstances, [a_linkedQst](const auto& i) { return i->linkedQst == a_linkedQst; });
                if (it == pendingInstances.end()) {
                    logger::error("FinalizeCenterRefSelection: no pending instance found for TESQuest {:X}.", a_linkedQst->formID);
                    DispatchContinueSetup(a_linkedQst, false);
                    return;
                }
                instance = std::move(*it);
                pendingInstances.erase(it);
            }
            try {
                instance->FinalizeInstanceMake();
                std::unique_lock lock{ _mInstances };
                instances.emplace_back(std::move(instance));
                DispatchContinueSetup(a_linkedQst, true);
            } catch (const std::exception& e) {
                logger::error("FinalizeCenterRefSelection: Failed to complete thread instance: {}", e.what());
                DispatchContinueSetup(a_linkedQst, false);
            }
        }).detach();
    }

}  // namespace Thread
