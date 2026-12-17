#pragma once
// Dwemer: menu — every write of the SKSE settings menu. The menu draws on the render thread; values are written by
// main-thread tasks (the same write the Papyrus natives do), side effects run there too, Papyrus work goes through
// one dispatcher, sslConfigMenu.SLPP_MenuAction. Until its task ran, a written value is "pending" and the menu shows it.
#include <cstddef>
#include <optional>
#include <string_view>

namespace Menu::Actions
{
    // T: bool, int, float, std::string, std::vector<int>, std::vector<float> (the types of mcm.def).
    // Queues the write; on change runs the side-effect hook (matchmaker spells, global key registration, pult switch).
    template <class T>
    void Set(std::string_view a_setting, T a_value);

    // T: int, float. One element of a vector setting (fTimers, iStripForms), as SetSettingIntA / SetSettingFltA: only that
    // element is written, so a Papyrus write to another element in the meantime is kept. An index out of range is dropped.
    template <class T>
    void SetElement(std::string_view a_setting, std::size_t a_index, T a_value);

    // Value to show: the pending write, else the current Settings:: value; T{} for an unknown setting or wrong type.
    template <class T>
    T Get(std::string_view a_setting);

    // Set(a_setting, mcm.def default), so the same side effects run as for a change by hand.
    void ResetToDefault(std::string_view a_setting);

    // Something changed outside Set (pult switch): the next FlushIfDirty saves.
    void MarkDirty();

    // Queued after the pending writes: Settings::Save (whole table, AsyncIO worker as at a game save) if anything changed.
    void FlushIfDirty();

    // Queued: sslConfigMenu.SLPP_MenuAction(a_action, a_arg, a_form) on quest SexLabConfigurationMenu.
    // a_form: FormID of the form argument (0 = none), resolved in the task; the action is dropped when it is gone.
    void Papyrus(std::string_view a_action, int a_arg = 0, RE::FormID a_form = 0);

    // Papyrus() once the SMF window has closed (the expression test plays in the game, not behind the menu).
    // A later call with the same action replaces the waiting one.
    void PapyrusOnClose(std::string_view a_action, int a_arg = 0, RE::FormID a_form = 0);
    bool OnClosePending(std::string_view a_action);
    // MenuShell, at the closed edge: queues the waiting actions in the order they were asked for.
    void RunOnClose();
    // MenuShell::ResetForLoad (kPreLoadGame / kNewGame): the waiting actions are dropped, not run.
    void DropOnClose();
}
