#pragma once
// Dwemer: menu — the pages of the SKSE menu section "SexLab P++", in the order of the spec (§4).
#include <array>

namespace Menu::Pages
{
    enum Id : int
    {
        kScenes,
        kEnjoyment,
        kMatchmaker,
        kSound,
        kStripping,
        kAnimations,
        kExpressions,
        kHotkeys,
        kPatches,
        kSexDiary,
        kMaintenance,
        kCount
    };

    // Each draws PageHeader and its cards. Called by the shell only when SexLab is ready.
    void RenderScenes();
    void RenderEnjoyment();
    void RenderMatchmaker();
    void RenderSound();
    void RenderStripping();
    void RenderAnimations();
    void RenderExpressions();
    void RenderHotkeys();
    void RenderPatches();
    void RenderSexDiary();
    void RenderMaintenance();

    // Called by MenuShell::ResetForLoad (kPreLoadGame / kNewGame, any thread): drops the page's snapshot at once; the
    // render thread clears what the user picked (actor, overrides) before the page draws again.
    void ResetPageScenes();
    void ResetPageSound();
    void ResetPageStripping();
    void ResetPageAnimations();
    void ResetPageExpressions();
    void ResetPagePatches();
    void ResetPageSexDiary();
    void ResetPageMaintenance();

    namespace Icon  // FontAwesome solid, UTF-8
    {
        inline constexpr const char* scenes = "\xEF\x80\x88";       // U+F008 film
        inline constexpr const char* enjoyment = "\xEF\x80\x84";    // U+F004 heart
        inline constexpr const char* matchmaker = "\xEF\x94\x80";   // U+F500 user-group
        inline constexpr const char* sound = "\xEF\x80\xA8";        // U+F028 volume-high
        inline constexpr const char* stripping = "\xEF\x95\x93";    // U+F553 shirt
        inline constexpr const char* animations = "\xEF\x9C\x8C";   // U+F70C person-running
        inline constexpr const char* expressions = "\xEF\x84\x98";  // U+F118 face-smile
        inline constexpr const char* hotkeys = "\xEF\x84\x9C";      // U+F11C keyboard
        inline constexpr const char* patches = "\xEF\x82\x85";      // U+F085 gears
        inline constexpr const char* sexDiary = "\xEF\x80\xAD";     // U+F02D book
        inline constexpr const char* maintenance = "\xEF\x82\xAD";  // U+F0AD wrench
    }

    struct Info
    {
        const char* title;
        const char* icon;
        bool hasReset;  // false: the page holds only user data (spec §4 "Reset page")
        void (*render)();
    };

    inline constexpr std::array<Info, kCount> kPages{ {
        { "Scenes", Icon::scenes, true, RenderScenes },
        { "Enjoyment", Icon::enjoyment, true, RenderEnjoyment },
        { "Matchmaker", Icon::matchmaker, true, RenderMatchmaker },
        { "Sound and voices", Icon::sound, true, RenderSound },
        { "Stripping", Icon::stripping, true, RenderStripping },
        { "Animations", Icon::animations, false, RenderAnimations },
        { "Expressions", Icon::expressions, true, RenderExpressions },
        { "Hotkeys", Icon::hotkeys, true, RenderHotkeys },
        { "Dwemer Patches", Icon::patches, true, RenderPatches },
        { "Sex Diary", Icon::sexDiary, false, RenderSexDiary },
        { "Maintenance", Icon::maintenance, false, RenderMaintenance },
    } };
}
