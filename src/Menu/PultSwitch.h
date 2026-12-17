#pragma once
// Dwemer: menu — the one switch-over between the scene pult and the stock SexLab P+ scene HUD. The menu row, Reset page
// and the pult's own "classic interface" button all go through it (spec §6a). Main thread only.

namespace Menu::PultSwitch
{
    void Apply(bool a_on);
}
