// Standalone behaviour test of the settings-menu hotkey logic (src/Menu/*.h; no game, no CommonLib).
// Run: pwsh -File tests\run-offline-test.ps1 MenuHotkeyTest
#include "../src/Menu/HotkeyRules.h"
#include "../src/Menu/KeyNames.h"
#include "../src/Menu/TextInputGuard.h"

#include <cstdio>
#include <cstring>
#include <vector>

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

    bool Is(std::int32_t a_code, const char* a_name)
    {
        const char* n = Menu::KeyName(a_code);
        return n && std::strcmp(n, a_name) == 0;
    }

    void KeyNamesCoverDefaults()
    {
        const bool ok = Is(0x39, "Space") && Is(0x2A, "Left Shift") && Is(0xB8, "Right Alt") && Is(0x51, "Num 3") &&
                        Is(0x9C, "Num Enter") && Is(0xCF, "End") && Is(0x35, "/") && Is(0x1C, "Enter") && Is(0x31, "N") &&
                        Is(0x15, "Y") && Is(0x18, "O") && Is(0x25, "K") && Is(0x3B, "F1") && Is(0x58, "F12") &&
                        Is(256, "Mouse 1") && Is(257, "Mouse 2") && Is(258, "Mouse 3") && Is(264, "Wheel Up") &&
                        Is(266, "Pad Up") && Is(281, "RT");
        Check(ok, "KeyNamesCoverDefaults");
        Check(Menu::KeyName(0) == nullptr && Menu::KeyName(-1) == nullptr && Menu::KeyName(0x54) == nullptr &&
                  Menu::KeyName(282) == nullptr,
              "KeyNamesUnknownIsNull");
    }

    void EveryDefaultHasAName()
    {
        bool ok = true;
        for (const auto& k : Menu::kHotkeys) {
            if (k.defaultCode > 0 && !Menu::KeyName(k.defaultCode))
                ok = false;
        }
        Check(ok, "EveryDefaultHasAName");
    }

    void HotkeyTableFlags()
    {
        int mandatory = 0, global = 0;
        for (const auto& k : Menu::kHotkeys) {
            mandatory += k.mandatory;
            global += k.global;
        }
        Check(mandatory == 10 && global == 3, "HotkeyTableFlags");
    }

    void MouseButtonsAndWheelNotCapturable()
    {
        Check(!Menu::IsCapturable(256, 0x3D) && !Menu::IsCapturable(257, 0x3D) && !Menu::IsCapturable(264, 0x3D) &&
                  !Menu::IsCapturable(265, 0x3D) && !Menu::IsCapturable(0x3D, 0x3D) && Menu::IsCapturable(258, 0x3D) &&
                  Menu::IsCapturable(0x30, 0x3D),
              "MouseButtonsAndWheelNotCapturable");
    }

    void CaptureStoresPressedKey()
    {
        Menu::KeyCapture c;
        c.Begin("iKeyEnd", {}, 0);
        Check(c.Active() && c.Setting() == "iKeyEnd", "CaptureBeginArms");
        const auto v = c.OnKeyDown(0x30);
        Check(v && *v == 0x30 && !c.Active(), "CaptureStoresPressedKey");
    }

    void CaptureEscCancels()
    {
        Menu::KeyCapture c;
        c.Begin("iKeyEnd", {}, 0);
        Check(!c.OnKeyDown(0x01).has_value() && !c.Active(), "CaptureEscCancels");
    }

    void CaptureIgnoresKeysHeldAtStart()
    {
        Menu::KeyCapture                c;
        const std::vector<std::int32_t> held{ 0x1C };
        c.Begin("iPultMenu", held, 0);
        Check(!c.OnKeyDown(0x1C).has_value() && c.Active(), "CaptureIgnoresHeldKey");
        c.OnKeyUp(0x1C);
        const auto v = c.OnKeyDown(0x1C);
        Check(v && *v == 0x1C, "CaptureAcceptsKeyAfterRelease");
    }

    void CaptureCancelsWhenPageNotDrawn()
    {
        Menu::KeyCapture c;
        c.Begin("iKeyEnd", {}, 0);
        c.OnPageDrawn(100);
        c.Tick(599);
        Check(c.Active(), "CaptureStaysWhileDrawn");
        c.Tick(601);
        Check(!c.Active(), "CaptureCancelsWhenPageNotDrawn");
        Check(!c.OnKeyDown(0x30).has_value(), "CaptureCancelledSwallowsNothing");
    }

    void TextInputGuardReleasesOnce()
    {
        std::vector<bool> calls;
        Menu::TextInputGuard g([&](bool a_on) { calls.push_back(a_on); });
        g.Set(true);
        g.Set(true);
        g.Release();
        g.Release();
        Check(calls.size() == 2 && calls[0] == true && calls[1] == false, "TextInputGuardReleasesOnce");
    }
}

int main()
{
    KeyNamesCoverDefaults();
    EveryDefaultHasAName();
    HotkeyTableFlags();
    MouseButtonsAndWheelNotCapturable();
    CaptureStoresPressedKey();
    CaptureEscCancels();
    CaptureIgnoresKeysHeldAtStart();
    CaptureCancelsWhenPageNotDrawn();
    TextInputGuardReleasesOnce();
    if (failures == 0)
        std::printf("OK MenuHotkeyTest\n");
    return failures == 0 ? 0 : 1;
}
