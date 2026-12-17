// Standalone behaviour test of the rules behind the Sex Diary page (src/Menu/DiaryRules.h; no game).
// Run: pwsh -File tests\run-offline-test.ps1 MenuDiaryRulesTest
#include "../src/Menu/DiaryRules.h"

#include <cstdio>
#include <string>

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

    void XpTitleFollowsTheMcmCurve()
    {
        // sslActorStats.CalcLevel: int(sqrt(abs(v) / 2 * 0.85)) clamped 0..6 (sslConfigMenu.StatTitles has 7 names)
        Check(XpLevel(0.0f) == 0, "no xp is Unskilled");
        Check(XpLevel(-5.0f) == 0, "negative xp is Unskilled (CalcLevelFloat returns 0 below zero)");
        Check(XpLevel(2.0f) == 0, "sqrt(0.85) = 0.92 -> 0");
        Check(XpLevel(3.0f) == 1, "sqrt(1.275) = 1.12 -> 1");
        Check(XpLevel(100.0f) == 6, "sqrt(42.5) = 6.5 -> 6");
        Check(XpLevel(72.0f) == 5, "sqrt(30.6) = 5.5 -> 5");
        Check(XpLevel(1.0e9f) == 6, "huge xp is clamped to GrandMaster");
    }

    void SexualityCyclesAndWritesTheLegacyValue()
    {
        // GetSexuality 0 hetero, 1 homo, 2 bi; the legacy stat 14 is written as 75 / 25 / 50 (sslConfigMenu StatChangeSexuality)
        Check(LegacySexualityValue(0) == 75.0f, "hetero -> 75");
        Check(LegacySexualityValue(1) == 25.0f, "homo -> 25");
        Check(LegacySexualityValue(2) == 50.0f, "bi -> 50");
        Check(LegacySexualityValue(7) == 50.0f, "unknown kind falls back to bi");
        Check(kLegacySexualityStat == 14, "the legacy id of the sexuality statistic");
    }

    void TimeInScenesIsHoursMinutesSeconds()
    {
        Check(ParseTime(0) == "00:00:00", "zero");
        Check(ParseTime(61) == "00:01:01", "a minute and a second");
        Check(ParseTime(3 * 3600 + 25 * 60 + 9) == "03:25:09", "hours");
        Check(ParseTime(100 * 3600) == "100:00:00", "more than 99 hours keeps all digits");
        Check(ParseTime(-1) == "--:--:--", "negative = unknown");
    }

    void GameTimeIsShownAsADate()
    {
        // Now: Loredas (6), 17 Last Seed (month 7), 4E 201, 14:30; daysPassed 10.604167 (14.5 h into day 10)
        const GameClock now{ 10.0f + 14.5f / 24.0f, 17, 7, 201, 6, 14.5f };
        Check(GameTimeText(0.0f, now) == "Never", "no scene yet");
        Check(GameTimeText(10.0f + 9.5f / 24.0f, now) == "Loredas, 17 Last Seed, 4E 201, 9:30 AM", "earlier today");
        Check(GameTimeText(8.5f, now) == "Turdas, 15 Last Seed, 4E 201, 12:00 PM", "two days back, noon");
        const GameClock early{ 40.25f, 3, 7, 201, 2, 6.0f };
        Check(GameTimeText(37.0f, early) == "Loredas, 31 Sun's Height, 4E 201, 12:00 AM", "back over a month border");
        const GameClock january{ 400.0f, 2, 0, 202, 1, 8.0f };
        Check(GameTimeText(398.5f, january) == "Loredas, 31 Evening Star, 4E 201, 12:00 PM", "back over a year border");
    }
}

int main()
{
    XpTitleFollowsTheMcmCurve();
    SexualityCyclesAndWritesTheLegacyValue();
    TimeInScenesIsHoursMinutesSeconds();
    GameTimeIsShownAsADate();
    if (failures == 0)
        std::printf("MenuDiaryRulesTest: all passed\n");
    return failures == 0 ? 0 : 1;
}
