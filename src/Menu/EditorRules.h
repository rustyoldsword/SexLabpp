#pragma once
// Dwemer: menu — the rules of the Stripping and Expressions pages (std only, offline-tested), as sslConfigMenu.psc had them.
#include <cstdint>

namespace Menu::Rules
{
    // iStripForms: index = 2*femaleOrSubmissive + 4*aggressive (sslSystemConfig.GetStripForms); the next int is the weapon flag.
    // a_view 0 = standard scenes (male / female), 1 = dominant scenes (dominant / submissive).
    inline int StripRow(int a_view, bool a_second) { return 4 * (a_view != 0 ? 1 : 0) + (a_second ? 2 : 0); }
    inline int WeaponRow(int a_row) { return a_row + 1; }

    // Bit a_bit (0..31 = biped slot 30..61) of a strip mask; bit 31 is the sign bit of the stored int.
    inline int ToggleSlot(int a_mask, int a_bit)
    {
        return static_cast<int>(static_cast<std::uint32_t>(a_mask) ^ (std::uint32_t{ 1 } << a_bit));
    }
    inline bool SlotOn(int a_mask, int a_bit) { return ((static_cast<std::uint32_t>(a_mask) >> a_bit) & 1u) != 0; }
    // Slots 60 (*3BA bodies) and 61 (*spell FX) were greyed in the MCM.
    inline bool SlotLocked(int a_bit) { return a_bit >= 30; }

    // Item rule (-1 never, 0 unset, 1 always) after one click: Never -> Always -> unset -> Never (psc:1220-1237).
    inline int NextItemRule(int a_rule)
    {
        switch (a_rule) {
        case -1:
            return 1;
        case 1:
            return 0;
        default:
            return -1;
        }
    }

    // Which stored levels the Low and High columns edit. Version >= 1: levels 0 and 1. Legacy (version 0): phases in pairs
    // (phase, phase + 1), prev / next step 2; no High when there is no next phase (the MCM kept showing the old values).
    struct ExpressionLevels
    {
        int phase{ 0 };
        int low{ 0 };
        int high{ -1 };  // -1: no High column
        bool hasPrev{ false };
        bool hasNext{ false };
    };

    inline ExpressionLevels ExpressionLevelsFor(int a_version, int a_phase, int a_phaseCount)
    {
        ExpressionLevels out;
        if (a_version >= 1) {
            out.high = 1;
            return out;
        }
        out.phase = a_phase >= 0 && a_phase < a_phaseCount ? a_phase : 0;
        out.low = out.phase;
        out.high = a_phaseCount > out.phase + 1 ? out.phase + 1 : -1;
        out.hasPrev = out.phase > 0;
        out.hasNext = a_phaseCount > out.phase + 2;
        return out;
    }

    // aiArg of SLPP_MenuAction("TestExpression"): profile index + 65536 for High + 131072 for an open mouth.
    inline int TestExpressionArg(int a_index, bool a_high, bool a_openMouth)
    {
        return a_index + (a_high ? 65536 : 0) + (a_openMouth ? 131072 : 0);
    }
}
