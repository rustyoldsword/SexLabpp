#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

// Adult humanoid scene compatibility only. Admission/age validation remains in Registry::Validation.
namespace Thread::AdultHeight
{
    enum class Profile
    {
        Normal,
        PetiteFemale,
        PetiteMaleSMF,
        PetiteMaleMSMF,
        PetiteMaleSMSMF,
        PetiteMaleSMFF,
        MetadataRequired,
    };

    struct Participant
    {
        bool male;
        bool female;
        float scale;
    };

    struct Role
    {
        bool male;
        bool female;
        float scale;
        bool petiteAnnotation;
        bool normalAnnotation;
    };

    // The actor's own height relative to their race (NPC height x reference scale x skeleton scale).
    inline float RaceRelativeHeight(float a_scale, float a_raceHeight)
    {
        return std::isfinite(a_raceHeight) && a_raceHeight > 0.0f ? a_scale / a_raceHeight : a_scale;
    }

    // The height a petite check compares with fPetiteAdultScale: an actor is petite when she is short by EITHER
    // measure. Relative to the race: a 0.8 NPC of a 1.03 race renders at 0.824 and must still count as petite.
    // Rendered: an actor short because of her race (a 0.8 race) is short on screen and must count as petite too;
    // the relative height alone (2.19.5) made her normal, so she got normal scenes and was stretched.
    inline float PetiteHeight(float a_scale, float a_raceHeight)
    {
        return std::min(a_scale, RaceRelativeHeight(a_scale, a_raceHeight));
    }

    // The scene scale for a petite actor shorter than fPetiteMinScale: she is raised to it, so a broken or extreme
    // tiny scale never plays a scene. At or above the floor (or with the floor off) she keeps her own height.
    inline std::optional<float> PetiteFloorScale(float a_scale, float a_floor)
    {
        if (!std::isfinite(a_scale) || a_scale <= 0.0f || !std::isfinite(a_floor) || a_floor <= 0.0f) return std::nullopt;
        return a_scale < a_floor ? std::optional{ a_floor } : std::nullopt;
    }

    inline Profile Classify(std::span<const Participant> a_actors, float a_threshold)
    {
        if (!std::isfinite(a_threshold) || a_threshold <= 0.0f) return Profile::MetadataRequired;
        size_t pm = 0, pf = 0, nm = 0, nf = 0;
        for (const auto& actor : a_actors) {
            if (!std::isfinite(actor.scale) || actor.scale <= 0.0f || actor.male == actor.female) {
                return Profile::MetadataRequired;
            }
            const bool petite = actor.scale <= a_threshold;
            if (actor.male) {
                petite ? ++pm : ++nm;
            } else {
                petite ? ++pf : ++nf;
            }
        }
        if (!(pm + pf) || !(nm + nf)) {
            return Profile::Normal;
        }
        if (pm && pf) {
            return Profile::MetadataRequired;
        }
        if (pf) {
            return Profile::PetiteFemale;
        }
        if (pm == 1 && nm == 0 && nf == 1) return Profile::PetiteMaleSMF;
        if (pm == 1 && nm == 1 && nf == 1) return Profile::PetiteMaleMSMF;
        if (pm == 2 && nm == 0 && nf == 1) return Profile::PetiteMaleSMSMF;
        if (pm == 1 && nm == 0 && nf == 2) return Profile::PetiteMaleSMFF;
        return Profile::MetadataRequired;
    }

    // Bits correspond to the five existing profile tags in declaration order. Multiple tags are ambiguous.
    inline std::optional<Profile> DecodeProfile(unsigned a_mask)
    {
        if (a_mask > 31 || (a_mask && (a_mask & (a_mask - 1)))) return std::nullopt;
        if (!a_mask) return Profile::Normal;
        for (unsigned i = 0; i < 5; ++i) {
            if (a_mask == (1u << i)) return static_cast<Profile>(i + 1);
        }
        return std::nullopt;
    }

    // The profile mask of a scene, bits in DecodeProfile order. a_hasTag(tag) says whether the scene carries a tag.
    // "loli" is the legacy name of the Petite female tag (Billyy's packs carry both). "shota" is not a profile tag:
    // Anubs' petite male scenes carry it next to their smf / msmf / smsmf / smff tag, and counting it as Petite gave
    // those scenes two profile bits, so DecodeProfile refused every petite male scene (2.19.9).
    template <class HasTag>
    unsigned SceneProfileMask(HasTag&& a_hasTag)
    {
        unsigned mask = 0;
        if (a_hasTag("Petite") || a_hasTag("loli")) mask |= 1u << 0;
        if (a_hasTag("smf")) mask |= 1u << 1;
        if (a_hasTag("msmf")) mask |= 1u << 2;
        if (a_hasTag("smsmf")) mask |= 1u << 3;
        if (a_hasTag("smff")) mask |= 1u << 4;
        return mask;
    }

    inline std::optional<std::vector<bool>> ResolveRoles(std::span<const Role> a_roles, unsigned a_mask, float a_threshold)
    {
        const auto profile = DecodeProfile(a_mask);
        if (!profile || a_roles.empty() || !std::isfinite(a_threshold) || a_threshold <= 0.0f) return std::nullopt;
        const bool explicitPetite = std::ranges::any_of(a_roles, [a_threshold](const auto& role) {
            return role.petiteAnnotation || role.scale <= a_threshold;
        });
        std::vector<bool> result;
        size_t maleIndex = 0;
        for (const auto& role : a_roles) {
            if (!std::isfinite(role.scale) || role.scale <= 0.0f ||
                (role.petiteAnnotation && role.normalAnnotation) ||
                (role.normalAnnotation && role.scale <= a_threshold)) return std::nullopt;
            if (role.male && !role.female) ++maleIndex;
            bool petite = role.petiteAnnotation || role.scale <= a_threshold;
            if (!explicitPetite && !role.normalAnnotation && *profile != Profile::Normal) {
                // Legacy profile conventions apply only when the package supplies no short-role metadata.
                if (role.male == role.female) return std::nullopt;
                petite = *profile == Profile::PetiteFemale ? role.female :
                    role.male && (*profile != Profile::PetiteMaleMSMF || maleIndex == 1);
            }
            result.push_back(petite);
        }
        return result;
    }

    inline bool MatchesProfile(Profile a_actorProfile, unsigned a_mask, const std::vector<bool>& a_roles)
    {
        const auto profile = DecodeProfile(a_mask);
        if (!profile || a_roles.empty()) return false;
        if (*profile == a_actorProfile) return true;
        // Untagged scenes may explicitly describe combinations without a legacy profile tag.
        return *profile == Profile::Normal && a_actorProfile != Profile::Normal &&
            std::ranges::any_of(a_roles, [](bool p) { return p; }) &&
            std::ranges::any_of(a_roles, [](bool p) { return !p; });
    }

    // Owner exception (2026-11-11): a "Petite"-tagged scene with two strictly female roles and no per-role height
    // metadata does not say which woman is the petite one (the legacy rule marks both). For one petite and one
    // normal-height woman either woman may take either role; every other composition keeps the rules above.
    inline bool IsUnmarkedPetiteFemalePair(Profile a_actorProfile, size_t a_actorCount, std::span<const Role> a_roles,
        unsigned a_mask, float a_threshold)
    {
        return a_actorProfile == Profile::PetiteFemale && a_actorCount == 2 && a_roles.size() == 2 &&
            DecodeProfile(a_mask) == Profile::PetiteFemale && std::isfinite(a_threshold) &&
            std::ranges::all_of(a_roles, [a_threshold](const auto& role) {
                return role.female && !role.male && !role.petiteAnnotation && !role.normalAnnotation &&
                    std::isfinite(role.scale) && role.scale > a_threshold;
            });
    }

    // OStim Anchor Align mode, human-only scene: actors keep their real heights and OAA aligns them, so any height
    // mix may use a scene animated for equal heights (no profile tag, no short role). A scene animated for a height
    // difference is refused: OAA reads every P+ position as height 1.0 and would undo the intended difference.
    // A role animated for another height (e.g. a 1.15 "big guy") is a height-difference scene as well.
    inline constexpr float realHeightRoleTolerance{ 0.05f };

    inline bool AcceptsAtRealHeight(unsigned a_mask, const std::vector<bool>& a_resolvedRoles, const std::vector<float>& a_roleScales)
    {
        return a_mask == 0 && !a_resolvedRoles.empty() && a_roleScales.size() == a_resolvedRoles.size() &&
               std::ranges::none_of(a_resolvedRoles, [](bool p) { return p; }) &&
               std::ranges::all_of(a_roleScales, [](float s) { return std::isfinite(s) && std::abs(s - 1.0f) <= realHeightRoleTolerance; });
    }

    // An OAA build that reads the position heights from P++ (SexLabRegistry.GetPositionHeights) uses each role's
    // scale as the height it was animated for, so an untagged scene may carry any sane role scale.
    inline constexpr float minRoleScale{ 0.2f };  // OAA ignores scene scales outside this range
    inline constexpr float maxRoleScale{ 5.0f };

    inline bool IsSaneRoleScale(float a_scale)
    {
        return std::isfinite(a_scale) && a_scale >= minRoleScale && a_scale <= maxRoleScale;
    }

    inline bool AcceptsWithRoleScales(unsigned a_mask, const std::vector<bool>& a_resolvedRoles, const std::vector<float>& a_roleScales)
    {
        return a_mask == 0 && !a_resolvedRoles.empty() && a_roleScales.size() == a_resolvedRoles.size() &&
               std::ranges::none_of(a_resolvedRoles, [](bool p) { return p; }) && std::ranges::all_of(a_roleScales, IsSaneRoleScale);
    }

    // The height each position is animated for, handed to OAA in scene position order. ownHeight = the actor's own
    // height: a short actor in a short role without a scale of its own is kept as she is (as P++ does without OAA).
    inline constexpr float ownHeight{ 0.0f };

    inline std::vector<float> AnimatedHeights(const std::vector<bool>& a_shortRoles, const std::vector<float>& a_roleScales, const std::vector<bool>& a_shortActors)
    {
        if (a_shortRoles.size() != a_roleScales.size() || a_shortRoles.size() != a_shortActors.size()) return {};
        std::vector<float> heights;
        for (size_t i = 0; i < a_shortRoles.size(); ++i) {
            const auto scale = IsSaneRoleScale(a_roleScales[i]) ? a_roleScales[i] : 1.0f;
            const bool ownScale = std::abs(scale - 1.0f) > realHeightRoleTolerance;
            heights.push_back(a_shortRoles[i] && a_shortActors[i] && !ownScale ? ownHeight : scale);
        }
        return heights;
    }

    // A scene animated for a height difference: a Petite profile tag or a short role. Its bodies already fit at the
    // heights of the actors, so OAA must not align anything in it (heights, hands, floor, furniture).
    inline bool IsHeightDifferenceScene(unsigned a_mask, const std::vector<bool>& a_resolvedRoles)
    {
        return a_mask != 0 || std::ranges::any_of(a_resolvedRoles, [](bool p) { return p; });
    }

    // The answer to OAA for such a scene, in every position. Only for a build that announced it knows it: an older
    // one takes a negative height for nonsense and aligns the scene as if it were animated for equal heights.
    inline constexpr float leaveAlone{ -1.0f };

    inline std::vector<float> LeaveAloneHeights(size_t a_positions)
    {
        return std::vector<float>(a_positions, leaveAlone);
    }

    inline bool MatchesAssignment(const std::vector<bool>& a_actors, const std::vector<bool>& a_roles)
    {
        if (a_actors.empty() || a_actors.size() != a_roles.size()) return false;
        // A uniformly short adult group uses an ordinary, uniformly normal-size animation at its own height.
        if (std::ranges::all_of(a_actors, [](bool p) { return p; }) &&
            std::ranges::none_of(a_roles, [](bool p) { return p; })) return true;
        return a_actors == a_roles;
    }
}
