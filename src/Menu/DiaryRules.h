#pragma once
// Dwemer: menu — the rules of the Sex Diary page (std only, offline-tested), as sslActorStats / sslConfigMenu had them.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace Menu::Rules
{
    // sslActorStats.CalcLevel: int(sqrt(abs(v) / 2 * 0.85)), 0 for v <= 0; clamped to the 7 titles (Unskilled .. GrandMaster).
    inline int XpLevel(float a_xp)
    {
        if (!(a_xp > 0.0f))
            return 0;
        const double level = std::sqrt(std::fabs(static_cast<double>(a_xp)) / 2.0 * 0.85);
        return std::clamp(static_cast<int>(std::min(level, 100.0)), 0, 6);
    }

    // sslActorStats legacy statistic "Sexuality" (SetLegacyStatistic id 14): 0..35 homo, 35..65 bi, 65..100 hetero.
    inline constexpr int kLegacySexualityStat = 14;

    // a_kind as SexLabStatistics.GetSexuality: 0 heterosexual, 1 homo, 2 bi. The legacy value that makes the actor that kind.
    inline float LegacySexualityValue(int a_kind)
    {
        switch (a_kind) {
        case 0:
            return 75.0f;
        case 1:
            return 25.0f;
        default:
            return 50.0f;
        }
    }

    // sslActorStats.ParseTime: hh:mm:ss, "--:--:--" below zero.
    inline std::string ParseTime(int a_seconds)
    {
        if (a_seconds < 0)
            return "--:--:--";
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", a_seconds / 3600, (a_seconds / 60) % 60, a_seconds % 60);
        return buffer;
    }

    // The game clock now (RE::Calendar): daysPassed, day of month (1-based), month (0 = Morning Star), year of the 4th era,
    // day of week (0 = Sundas), hour 0..24.
    struct GameClock
    {
        float daysPassed{ 0.0f };
        int day{ 1 };
        int month{ 0 };
        int year{ 201 };
        int dayOfWeek{ 0 };
        float hour{ 0.0f };
    };

    // Utility.GameTimeToString for a game time in days passed (the same month lengths as the game): counted back from now.
    inline std::string GameTimeText(float a_gameTime, const GameClock& a_now)
    {
        static constexpr int kDays[12]{ 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        static constexpr const char* kMonths[12]{ "Morning Star", "Sun's Dawn", "First Seed", "Rain's Hand", "Second Seed", "Midyear",
            "Sun's Height", "Last Seed", "Hearthfire", "Frostfall", "Sun's Dusk", "Evening Star" };
        static constexpr const char* kWeek[7]{ "Sundas", "Morndas", "Tirdas", "Middas", "Turdas", "Fredas", "Loredas" };
        if (!(a_gameTime > 0.0f))
            return "Never";

        long back = static_cast<long>(std::floor(a_now.daysPassed)) - static_cast<long>(std::floor(a_gameTime));
        back = std::max(back, 0L);  // never in the future
        int day = a_now.day;
        int month = std::clamp(a_now.month, 0, 11);
        int year = a_now.year;
        int week = a_now.dayOfWeek;
        for (long i = 0; i < back; ++i) {
            week = (week + 6) % 7;
            if (--day < 1) {
                month = (month + 11) % 12;
                if (month == 11)
                    --year;
                day = kDays[month];
            }
        }
        const float hours = (a_gameTime - std::floor(a_gameTime)) * 24.0f;
        int total = static_cast<int>(std::floor(hours * 60.0f + 0.5f));  // minutes, rounded
        total = std::clamp(total, 0, 24 * 60 - 1);
        const int h = total / 60;
        const int m = total % 60;
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "%s, %d %s, 4E %d, %d:%02d %s", kWeek[week % 7], day, kMonths[month], year,
            h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
        return buffer;
    }
}
