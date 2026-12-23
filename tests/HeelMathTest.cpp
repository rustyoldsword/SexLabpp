// Standalone behaviour test of src/Registry/Util/HeelMath.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 HeelMathTest
#include "../src/Registry/Util/HeelMath.h"

#include <cstdio>

using namespace Registry::HeelMath;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }
}

int main()
{
    // OStim Anchor Align mode: the heel lift stays, OAA counts it as height; no body or leg fit from us
    {
        const auto fit = LiftOnlyFit(6.5f);
        Expect("lift_only_fit_keeps_body", fit.body == 1.0f && fit.legScale == 1.0f && fit.kneeShift == 0.0f &&
                                               fit.ankleShift == 0.0f && fit.lift == 6.5f);
    }
    Expect("oaa_heel_aware_uses_lift_only", UseLiftOnlyFit(true, true));
    Expect("oaa_heel_unaware_keeps_full_fit", !UseLiftOnlyFit(true, false));
    Expect("no_oaa_keeps_full_fit", !UseLiftOnlyFit(false, true) && !UseLiftOnlyFit(false, false));

    // Drift: re-solve only when what the fit is built from changed, never because another plugin moved the node
    const HeelInputs applied{ 6.0f, true, 1.0f, true, 0 };
    Expect("drift_raw_offset_ignored", !HeelInputsChanged(applied, applied));
    Expect("drift_heel_key_change_resolves", HeelInputsChanged(applied, HeelInputs{ 8.0f, true, 1.0f, true, 0 }));
    Expect("drift_shoes_removed_resolves", HeelInputsChanged(applied, HeelInputs{ 0.0f, false, 1.0f, true, 0 }));
    Expect("drift_shoes_put_on_resolves", HeelInputsChanged(HeelInputs{ 0.0f, false, 1.0f, true, 0 }, applied));
    Expect("drift_scale_change_resolves", HeelInputsChanged(applied, HeelInputs{ 6.0f, true, 0.95f, true, 0 }));
    Expect("drift_tiny_noise_ignored", !HeelInputsChanged(applied, HeelInputs{ 6.01f, true, 1.0005f, true, 0 }));
    // our own key wiped by another mod (RemoveAllReferenceTransforms): the scene scale must come back
    Expect("drift_own_key_wiped_resolves", HeelInputsChanged(applied, HeelInputs{ 6.0f, true, 1.0f, false, 0 }));

    // Other mods' NiOverride keys on "NPC" (HeelsFix, body scale mods): any change re-solves, order does not matter
    {
        KeyDigest a, b;
        a.Add("HeelsFix.esp", KeyDigest::Position, 0.0f, 0.0f, 5.0f);
        a.Add("BodyScale", KeyDigest::Scale, 1.1f);
        b.Add("BodyScale", KeyDigest::Scale, 1.1f);
        b.Add("HeelsFix.esp", KeyDigest::Position, 0.0f, 0.0f, 5.0f);
        Expect("digest_order_independent", a.Value() == b.Value());
        KeyDigest c;
        c.Add("HeelsFix.esp", KeyDigest::Position, 0.0f, 0.0f, 7.0f);
        c.Add("BodyScale", KeyDigest::Scale, 1.1f);
        Expect("digest_foreign_heel_change_differs", c.Value() != a.Value());
        KeyDigest d;
        d.Add("HeelsFix.esp", KeyDigest::Position, 0.0f, 0.0f, 5.004f);
        d.Add("BodyScale", KeyDigest::Scale, 1.1f);
        Expect("digest_tiny_noise_same", d.Value() == a.Value());
        KeyDigest e;
        e.Add("HeelsFix.esp", KeyDigest::Position, 0.0f, 0.0f, 5.0f);
        Expect("digest_key_removed_differs", e.Value() != a.Value());
        Expect("digest_empty_is_zero", KeyDigest{}.Value() == 0);
        Expect("drift_foreign_keys_change_resolves",
            HeelInputsChanged(HeelInputs{ 6.0f, true, 1.0f, true, a.Value() }, HeelInputs{ 6.0f, true, 1.0f, true, c.Value() }));
    }

    // Bug #48: RaceMenu's HasNodeTransformScale removes the key it is asked about, so our key is looked up while
    // visiting. What one visit of the "NPC" keys has to report:
    {
        NodeKeyScan ours{ "NPC", "SexLabRegistry", "internal" };
        ours.Scale("NPC", "SexLabRegistry", 1.0f);
        ours.Position("NPC", "SexLabRegistry", 0.0f, 0.0f, -6.0f);
        ours.Position("NPC", "internal", 0.0f, 0.0f, 6.0f);
        Expect("scan_finds_own_scale_key", ours.HasOwnKey());
        Expect("scan_own_and_heel_keys_are_not_foreign", ours.ForeignKeys() == 0);

        NodeKeyScan wiped{ "NPC", "SexLabRegistry", "internal" };
        wiped.Position("NPC", "SexLabRegistry", 0.0f, 0.0f, -6.0f);  // position alone: the scene scale is gone
        wiped.Scale("NPC L Thigh [LThg]", "SexLabRegistry", 0.97f);  // our leg scale sits on another node
        Expect("scan_own_scale_key_missing", !wiped.HasOwnKey());

        NodeKeyScan foreign{ "NPC", "SexLabRegistry", "internal" };
        foreign.Scale("NPC", "BodyScale", 1.1f);
        foreign.Scale("NPC", nullptr, 1.0f);
        Expect("scan_foreign_key_counts", !foreign.HasOwnKey() && foreign.ForeignKeys() != 0);

        NodeKeyScan otherCase{ "NPC", "SexLabRegistry", "internal" };
        otherCase.Scale("npc", "sexlabregistry", 1.0f);  // SKEE strings are case-insensitive
        Expect("scan_ignores_case", otherCase.HasOwnKey() && otherCase.ForeignKeys() == 0);
    }

    // OAA gives up the "NPC" node for the session when it finds it rewritten 5 frames in a row, so a heel blend at real
    // heights writes every second frame only; without OAA every frame, as before
    {
        BlendGate gate;
        int inRow = 0, worst = 0, writes = 0;
        for (int f = 0; f < 18; ++f) {
            const bool write = gate.Write(true);
            inRow = write ? inRow + 1 : 0;
            worst = std::max(worst, inRow);
            writes += write;
        }
        Expect("blend_shares_the_node", worst == 1 && writes == 9);
        BlendGate alone;
        bool every = true;
        for (int f = 0; f < 18; ++f) every = every && alone.Write(false);
        Expect("blend_alone_writes_every_frame", every);
        BlendGate fresh;
        Expect("blend_starts_at_once", fresh.Write(true));
    }

    // Standing on 7-unit heels, pelvis 70 units up: the usual fit shrinks the body a little; a petite actor raised
    // to the fPetiteMinScale floor (bodyMin 1) keeps her body scale and the legs/joints take the lift
    {
        StandingInput in;
        in.heel = 7.0f;
        in.pelvis = { 70.0f, 1.0f };
        in.head = { 120.0f, 0.2f };
        in.legDrop = 75.0f;
        const auto usual = SolveStanding(in);
        Expect("standing_fit_shrinks_body_normally", usual.body < 1.0f);
        in.bodyMin = 1.0f;
        const auto floor = SolveStanding(in);
        Expect("standing_fit_never_shrinks_below_petite_floor", floor.body == 1.0f);
        Expect("standing_fit_floor_legs_take_the_lift", floor.legScale < 1.0f || floor.kneeShift > 0.0f || floor.ankleShift > 0.0f || floor.lift < in.heel);
    }

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
