// Standalone behaviour test of src/Integration/CumFX3D.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 CumFX3DTest
#define SLPP_CUMFX3D_PURE_ONLY
#include "../src/Integration/CumFX3D.h"

#include <cstdio>

using namespace Integration::CumFX3D;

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
    // the shipped 0.5.0 file (comments, hex keys, mouse buttons)
    const auto shipped = ParseIni(
        "; 3D CumFX 0.5.0\r\n[General]\r\nEnabled = 1\r\nDebug = 0\r\n[Controls]\r\n; spray\r\nEnabled = 1\r\n"
        "SprayKey = 0x100\r\nAimKey = 0x101\r\nUpKey = 0x12\r\nOnlyFreeCamera = 1\r\n");
    Expect("shipped_controls_on", shipped.enabled);
    Expect("shipped_keys_are_mouse_buttons", shipped.sprayKey == 0x100 && shipped.aimKey == 0x101);
    Expect("left_mouse_taken_in_free_camera", TakesKey(shipped, 0x100, true));
    Expect("right_mouse_taken_in_free_camera", TakesKey(shipped, 0x101, true));
    Expect("mouse_free_in_third_person", !TakesKey(shipped, 0x100, false));
    Expect("other_keys_never_taken", !TakesKey(shipped, 0x12, true) && !TakesKey(shipped, 0x39, true));

    // switched off in either section, or keys moved to the keyboard
    Expect("general_off_takes_nothing", !TakesKey(ParseIni("[General]\nEnabled = 0\n[Controls]\nEnabled = 1\n"), 0x100, true));
    Expect("controls_off_takes_nothing", !TakesKey(ParseIni("[Controls]\nEnabled = 0\n"), 0x100, true));
    const auto keyboard = ParseIni("[Controls]\nSprayKey = 0x13 ; R\nAimKey = 33\nOnlyFreeCamera = 0\n");
    Expect("keyboard_keys_read_hex_and_decimal", keyboard.sprayKey == 0x13 && keyboard.aimKey == 33);
    Expect("mouse_left_to_sexlab_when_keys_moved", !TakesKey(keyboard, 0x100, true));
    Expect("any_camera_when_only_free_camera_0", TakesKey(keyboard, 0x13, false));

    // no file: 3D CumFX's own defaults
    const auto none = ParseIni("");
    Expect("missing_file_uses_defaults", none.enabled && none.sprayKey == 0x100 && none.aimKey == 0x101 && none.onlyFreeCamera);

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
