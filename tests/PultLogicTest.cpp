// Standalone behaviour test of the scene pult logic (src/Thread/Interface/Pult/*.h; no game, no CommonLib).
// Build: cl /std:c++latest /EHsc /nologo tests\PultLogicTest.cpp /Fe:build\PultLogicTest.exe
#include "../src/Thread/Interface/Pult/PultLayout.h"
#include "../src/Thread/Interface/Pult/PultState.h"
#include "../src/Thread/Interface/Pult/SceneQuery.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace Thread::Interface::Pult;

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

    bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

    void RowWidthSumsButtonsAndGaps()
    {
        const std::vector<float> widths{ 50.0f, 60.0f, 70.0f };
        Check(Near(RowWidth(widths, 6.0f), 192.0f), "RowWidthSumsButtonsAndGaps");
        Check(Near(RowWidth(std::vector<float>{}, 6.0f), 0.0f), "RowWidthEmptyRowIsZero");
    }

    void FlexWidthsShareTheRestAmongFlexItems()
    {
        // 3 items, gap 4: fixed 30, flex min 20, flex min 20; row 130 -> rest 130-8-70 = 52 -> 26 each
        const std::vector<float> mins{ 30.0f, 20.0f, 20.0f };
        const std::vector<bool> flex{ false, true, true };
        const auto w = FlexWidths(mins, flex, 130.0f, 4.0f);
        Check(w.size() == 3 && Near(w[0], 30.0f) && Near(w[1], 46.0f) && Near(w[2], 46.0f), "FlexWidthsShareTheRestAmongFlexItems");
        Check(Near(RowWidth(w, 4.0f), 130.0f), "FlexRowFillsTheWholeWidth");
    }

    void FlexWidthsNeverShrinkBelowMinimum()
    {
        const std::vector<float> mins{ 30.0f, 20.0f };
        const std::vector<bool> flex{ false, true };
        const auto w = FlexWidths(mins, flex, 40.0f, 4.0f);
        Check(Near(w[0], 30.0f) && Near(w[1], 20.0f), "FlexWidthsNeverShrinkBelowMinimum");
    }

    void FlexWidthsWithoutFlexItemsKeepMinimums()
    {
        const std::vector<float> mins{ 30.0f, 20.0f };
        const std::vector<bool> flex{ false, false };
        const auto w = FlexWidths(mins, flex, 200.0f, 4.0f);
        Check(Near(w[0], 30.0f) && Near(w[1], 20.0f), "FlexWidthsWithoutFlexItemsKeepMinimums");
    }

    void PultWidthIsWidestRowPlusPadding()
    {
        const std::vector<float> rows{ 192.0f, 300.0f, 250.0f };
        Check(Near(PultWidth(rows, 10.0f), 320.0f), "PultWidthIsWidestRowPlusPadding");
    }

    void FitWidthKeepsScaleWhenItFits()
    {
        Check(Near(FitScale(800.0f, 1920.0f, 16.0f), 1.0f), "FitWidthKeepsScaleWhenItFits");
    }

    void FitWidthShrinksToScreen()
    {
        Check(Near(FitScale(2400.0f, 1920.0f, 16.0f), (1920.0f - 32.0f) / 2400.0f), "FitWidthShrinksToScreen");
    }

    // Width = fixed part (padding, gaps, segments) + text part proportional to the font size.
    void TextScaleSolvesForFixedAndTextParts()
    {
        // fixed 600, text 1800 at full font: full 2400, half 1500; room 1888 -> text may take 1288 -> k = 1288/1800
        const float k = SolveTextScale(2400.0f, 1500.0f, 1888.0f);
        Check(Near(k, 1288.0f / 1800.0f), "TextScaleSolvesForFixedAndTextParts");
        Check(Near(600.0f + 1800.0f * k, 1888.0f), "TextScaleResultFitsTheRoom");
    }

    void TextScaleIsOneWhenItFits()
    {
        Check(Near(SolveTextScale(800.0f, 500.0f, 1888.0f), 1.0f), "TextScaleIsOneWhenItFits");
    }

    void TextScaleHasAFloorWhenFixedPartsAloneOverflow()
    {
        Check(Near(SolveTextScale(3000.0f, 2500.0f, 1888.0f), kMinTextScale), "TextScaleHasAFloorWhenFixedPartsAloneOverflow");
    }

    void FreezeStopsAnimationAndAutoAdvance()
    {
        FreezeState s;
        const auto a = s.Freeze(true);
        Check(Near(a.speed, 0.0f) && a.autoAdvance == false && s.frozen, "FreezeStopsAnimationAndAutoAdvance");
    }

    void ResumeRestoresSpeedAndAutoAdvance()
    {
        FreezeState s;
        s.SetSpeed(1.25f);
        s.Freeze(true);
        const auto a = s.Resume();
        Check(Near(a.speed, 1.25f) && a.autoAdvance == true && !s.frozen, "ResumeRestoresSpeedAndAutoAdvance");
    }

    void SpeedPresetWhileFrozenResumes()
    {
        FreezeState s;
        s.Freeze(false);
        const auto a = s.SetSpeed(0.5f);
        Check(Near(a.speed, 0.5f) && a.autoAdvance == false && !s.frozen, "SpeedPresetWhileFrozenResumes");
    }

    void SpeedPresetWhenNotFrozenKeepsAutoAdvance()
    {
        FreezeState s;
        const auto a = s.SetSpeed(1.5f);
        Check(Near(a.speed, 1.5f) && !a.autoAdvance.has_value(), "SpeedPresetWhenNotFrozenKeepsAutoAdvance");
    }

    void FreezeResetsOnNewThread()
    {
        FreezeState s;
        s.SetSpeed(0.75f);
        s.Freeze(true);
        s.Reset();
        Check(!s.frozen && Near(s.speed, 1.0f), "FreezeResetsOnNewThread");
    }

    void PreviousWalksBackPlayedScenes()
    {
        SceneHistory h;
        h.OnSceneStarted("A");
        h.OnSceneStarted("B");
        h.OnSceneStarted("C");
        const auto p1 = h.Previous();
        const auto p2 = h.Previous();
        const auto p3 = h.Previous();
        Check(p1 == "B" && p2 == "A" && !p3.has_value(), "PreviousWalksBackPlayedScenes");
    }

    void NextFollowsLibraryOrderAndWraps()
    {
        SceneHistory h;
        const std::vector<std::string> order{ "A", "B", "C" };
        Check(h.Next(order, "C") == "A", "NextWrapsToFirst");
        Check(h.Next(order, "A") == "B", "NextFollowsLibraryOrder");
        Check(h.Next(order, "X") == "A", "NextFromUnknownStartsAtFirst");
        Check(!h.Next(std::vector<std::string>{}, "A").has_value(), "NextOnEmptyLibraryIsNothing");
    }

    const SceneFacts kCowgirl{ "bly_cg3", "Billyy Cowgirl 3", "Billyy", "Billyy.slr", "Billyy", "vaginal,cowgirl,mf" };

    bool Q(std::string_view a_query) { return SceneQuery::Parse(a_query).Matches(kCowgirl); }

    void WindowSpotCases()
    {
        using E = WindowSpot::Event;
        Check(!WindowSpot::IsSaved(-1.0f, -1.0f) && WindowSpot::IsSaved(0.0f, 0.0f), "SpotUnsetByDefaultCornerIsAPlace");
        // 4K: dragged to 1920,1080, same place after a restart, half of it at 1080p, never off the screen
        const float share = WindowSpot::ToShare(1920.0f, 3840.0f);
        Check(WindowSpot::ToPixels(share, 3840.0f, 300.0f) == 1920.0f, "SpotSurvivesRestart");
        Check(WindowSpot::ToPixels(share, 1920.0f, 300.0f) == 960.0f, "SpotFollowsResolution");
        Check(WindowSpot::ToPixels(1.0f, 1920.0f, 300.0f) == 1620.0f, "SpotStaysOnScreen");

        WindowSpot s;
        Check(s.Observe(14, 14, true) == E::None, "SpotFirstFrameIsNotADrag");
        Check(s.Observe(20, 14, true) == E::Moved, "SpotDragMoves");
        Check(s.Observe(30, 14, false) == E::Dropped, "SpotLastStepOnReleaseIsKept");
        Check(s.Observe(30, 14, false) == E::None, "SpotDropFiresOnce");
        Check(s.Observe(90, 14, false) == E::None, "SpotMoveWithoutMouseIsNotADrag");
        s.Settle(50, 50);
        Check(s.Observe(50, 50, true) == E::None, "SpotOwnMoveUnderMouseIsNotADrag");
        Check(s.TakeRestore() && !s.TakeRestore(), "SpotRestoresOnce");
        s.Reset();
        Check(s.TakeRestore(), "SpotRestoresAgainInANewScene");
    }

    void SceneQueryCases()
    {
        Check(Q("") && Q("   "), "EmptyQueryMatchesAll");
        Check(Q("cowgirl") && Q("COWGIRL") && !Q("missionary"), "BareWordMatchesName");
        Check(Q("tag:cowgirl") && !Q("tag:cow"), "TagMatchesWholeTag");
        Check(Q("package:billyy") && Q("plugin:billyy.slr") && Q("id:cg3"), "PackagePluginIdPrefixes");
        Check(!Q("package:anubs") && !Q("plugin:anubs") && !Q("id:xyz"), "PrefixMismatchFails");
        Check(!Q("-tag:mf") && Q("-tag:ff"), "NegatedTermExcludes");
        Check(!Q("tag:cowgirl package:anubs") && Q("tag:cowgirl package:billyy"), "AllTermsMustHold");
        Check(!Q("foo:bar"), "UnknownPrefixIsBareWord");
        Check(Q("tag:") && Q("-"), "EmptyTermsAreIgnored");
    }
}

int main()
{
    RowWidthSumsButtonsAndGaps();
    FlexWidthsShareTheRestAmongFlexItems();
    FlexWidthsNeverShrinkBelowMinimum();
    FlexWidthsWithoutFlexItemsKeepMinimums();
    PultWidthIsWidestRowPlusPadding();
    FitWidthKeepsScaleWhenItFits();
    FitWidthShrinksToScreen();
    TextScaleSolvesForFixedAndTextParts();
    TextScaleIsOneWhenItFits();
    TextScaleHasAFloorWhenFixedPartsAloneOverflow();
    FreezeStopsAnimationAndAutoAdvance();
    ResumeRestoresSpeedAndAutoAdvance();
    SpeedPresetWhileFrozenResumes();
    SpeedPresetWhenNotFrozenKeepsAutoAdvance();
    FreezeResetsOnNewThread();
    PreviousWalksBackPlayedScenes();
    NextFollowsLibraryOrderAndWraps();
    WindowSpotCases();
    SceneQueryCases();
    std::printf("%d failures\n", failures);
    return failures;
}
