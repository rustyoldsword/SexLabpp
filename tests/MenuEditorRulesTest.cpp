// Standalone behaviour test of the rules behind the Stripping and Expressions pages (src/Menu/EditorRules.h; no game).
// Run: pwsh -File tests\run-offline-test.ps1 MenuEditorRulesTest
#include "../src/Menu/EditorRules.h"

#include <cstdio>

namespace
{
    int failures = 0;

    void Check(bool a_ok, const char* a_name)
    {
        if (!a_ok) {
            ++failures;
            std::printf("FAIL %s\n", a_name);
        }
    }

    using namespace Menu::Rules;

    void StripRowsFollowTheMcmIndexRule()
    {
        // iStripForms index = 2*femaleOrSubmissive + 4*aggressive; view 0 -> 0 / 2, view 1 -> 4 / 6; +1 = weapons
        Check(StripRow(0, false) == 0, "standard, male column");
        Check(StripRow(0, true) == 2, "standard, female column");
        Check(StripRow(1, false) == 4, "dominant column");
        Check(StripRow(1, true) == 6, "submissive column");
        Check(WeaponRow(StripRow(1, true)) == 7, "weapon flag follows its row");
    }

    void StripBitsToggleAndLock()
    {
        Check(ToggleSlot(0, 0) == 1, "set slot 30");
        Check(ToggleSlot(1, 0) == 0, "clear slot 30");
        Check(ToggleSlot(1032555423, 2) == (1032555423 ^ 4), "slot 32 of the default mask");
        Check(SlotOn(ToggleSlot(0, 29), 29), "slot 59 on");
        Check(!SlotOn(1, 1), "slot 31 off");
        Check(SlotLocked(30) && SlotLocked(31), "bits 30 and 31 are locked");
        Check(!SlotLocked(29) && !SlotLocked(0), "other bits are free");
        Check(ToggleSlot(0, 31) < 0 && SlotOn(ToggleSlot(0, 31), 31), "bit 31 is the sign bit, no overflow");
    }

    void ItemRuleCyclesLikeTheMcm()
    {
        // psc:1220-1237: Never -> Always -> unset -> Never
        Check(NextItemRule(-1) == 1, "never -> always");
        Check(NextItemRule(1) == 0, "always -> unset");
        Check(NextItemRule(0) == -1, "unset -> never");
    }

    void CurrentExpressionHasLowAndHigh()
    {
        const auto l = ExpressionLevelsFor(1, 0, 2);
        Check(l.phase == 0 && l.low == 0 && l.high == 1, "version 1: level 0 and 1");
        Check(!l.hasPrev && !l.hasNext, "version 1: no phase buttons");
        Check(ExpressionLevelsFor(1, 4, 2).phase == 0, "version 1 ignores a legacy phase");
    }

    void LegacyExpressionPairsPhases()
    {
        auto l = ExpressionLevelsFor(0, 0, 5);
        Check(l.low == 0 && l.high == 1, "legacy phases 0 and 1");
        Check(!l.hasPrev && l.hasNext, "legacy first pair: next only");
        l = ExpressionLevelsFor(0, 2, 5);
        Check(l.low == 2 && l.high == 3 && l.hasPrev && l.hasNext, "legacy middle pair");
        l = ExpressionLevelsFor(0, 4, 5);
        Check(l.low == 4 && l.high == -1, "legacy last odd phase: no High (MCM showed stale values)");
        Check(l.hasPrev && !l.hasNext, "legacy last pair: previous only");
        Check(ExpressionLevelsFor(0, 6, 5).phase == 0, "phase past the end starts over");
        Check(ExpressionLevelsFor(0, 0, 1).high == -1, "one phase: no High");
        Check(ExpressionLevelsFor(0, 0, 0).high == -1, "no phase for this sex: no High");
    }

    void TestArgumentMatchesTheDispatcher()
    {
        // sslConfigMenu.SLPP_MenuAction("TestExpression"): idx = arg % 65536, low = (arg / 65536) % 2 == 0,
        // open mouth = (arg / 131072) % 2 == 1
        const int a = TestExpressionArg(7, true, false);
        Check(a % 65536 == 7 && (a / 65536) % 2 == 1 && (a / 131072) % 2 == 0, "index 7, high, closed mouth");
        const int b = TestExpressionArg(3, false, true);
        Check(b % 65536 == 3 && (b / 65536) % 2 == 0 && (b / 131072) % 2 == 1, "index 3, low, open mouth");
    }
}

int main()
{
    StripRowsFollowTheMcmIndexRule();
    StripBitsToggleAndLock();
    ItemRuleCyclesLikeTheMcm();
    CurrentExpressionHasLowAndHigh();
    LegacyExpressionPairsPhases();
    TestArgumentMatchesTheDispatcher();
    if (failures == 0)
        std::printf("MenuEditorRulesTest: all passed\n");
    return failures == 0 ? 0 : 1;
}
