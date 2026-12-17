// Dwemer: menu
#include "Menu/Actions.h"

#include "Menu/MenuDefaults.h"
#include "Menu/PultSwitch.h"
#include "Util/AsyncIO.h"
#include "Util/Script.h"

namespace Menu::Actions
{
    namespace
    {
        // Pending writes (render thread writes, main thread clears). It also orders the menu's own write of a setting
        // against the menu's own read of it (strings / vectors); Papyrus setters and Settings::Save do not take it.
        std::mutex g_lock;
        std::map<std::string, std::pair<std::uint64_t, DefaultValue>, NoCase> g_pending;
        std::uint64_t g_seq{ 0 };
        std::atomic_bool g_dirty{ false };

        template <class T>
        T* Slot(std::string_view a_setting)
        {
            const auto it = Settings::table.find(std::string(a_setting));
            if (it == Settings::table.end())
                return nullptr;
            const auto ptr = std::get_if<T*>(&it->second);
            return ptr ? *ptr : nullptr;
        }

        bool Is(std::string_view a_setting, const char* a_name) { return _stricmp(std::string(a_setting).c_str(), a_name) == 0; }

        // What the MCM did besides the write (spec §5 action table). Main thread, only when the value changed.
        template <class T>
        void SideEffect(std::string_view a_setting, const T& a_old, const T& a_new)
        {
            if constexpr (std::is_same_v<T, bool>) {
                if (Is(a_setting, "bMatchMakerActive"))
                    Papyrus("MatchMaker", a_new ? 1 : 0);
                else if (Is(a_setting, "bPatchScenePult"))
                    PultSwitch::Apply(a_new);
            } else if constexpr (std::is_same_v<T, int>) {
                if (Is(a_setting, "iTargetActor") || Is(a_setting, "iToggleFreeCamera") || Is(a_setting, "iToggleThreadControl")) {
                    // old in the high 16 bits, new in the low ones; 0 = none (stored -1 is "none" as well)
                    const int oldCode = std::clamp(a_old, 0, 0xFFFF);
                    const int newCode = std::clamp(a_new, 0, 0xFFFF);
                    Papyrus("RegisterKey", (oldCode << 16) | newCode);
                }
            } else {
                (void)a_setting;
                (void)a_old;
                (void)a_new;
            }
        }

        const RE::TESQuest* ConfigMenuQuest()
        {
            static const RE::TESQuest* quest = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESQuest>(0x079840, ESPNAME);
            return quest;
        }
    }

    template <class T>
    void Set(std::string_view a_setting, T a_value)
    {
        std::string name(a_setting);
        if (!Slot<T>(name)) {
            logger::error("SKSE menu: no setting {} of this type", name);
            return;
        }
        std::uint64_t seq;
        {
            std::scoped_lock lock(g_lock);
            seq = ++g_seq;
            g_pending[name] = { seq, DefaultValue{ a_value } };
        }
        SKSE::GetTaskInterface()->AddTask([name = std::move(name), value = std::move(a_value), seq]() {
            T* slot = Slot<T>(name);
            T old{};
            {
                std::scoped_lock lock(g_lock);
                old = *slot;
                *slot = value;
                if (const auto it = g_pending.find(name); it != g_pending.end() && it->second.first == seq)
                    g_pending.erase(it);
            }
            if (old == value)
                return;
            g_dirty = true;
            SideEffect<T>(name, old, value);
        });
    }

    template <class T>
    T Get(std::string_view a_setting)
    {
        std::scoped_lock lock(g_lock);
        if (const auto it = g_pending.find(std::string(a_setting)); it != g_pending.end()) {
            if (const auto value = std::get_if<T>(&it->second.second))
                return *value;
        }
        const T* slot = Slot<T>(a_setting);
        return slot ? *slot : T{};
    }

    template <class T>
    void SetElement(std::string_view a_setting, std::size_t a_index, T a_value)
    {
        using Vector = std::vector<T>;
        std::string name(a_setting);
        const Vector* slot = Slot<Vector>(name);
        if (!slot) {
            logger::error("SKSE menu: no vector setting {} of this type", name);
            return;
        }
        std::uint64_t seq;
        {
            std::scoped_lock lock(g_lock);
            // the menu shows the whole vector: the pending one (an earlier element or a reset not yet written), else the setting
            Vector shown = *slot;
            if (const auto it = g_pending.find(name); it != g_pending.end()) {
                if (const auto value = std::get_if<Vector>(&it->second.second))
                    shown = *value;
            }
            if (a_index >= shown.size())
                return;
            shown[a_index] = a_value;
            seq = ++g_seq;
            g_pending[name] = { seq, DefaultValue{ std::move(shown) } };
        }
        SKSE::GetTaskInterface()->AddTask([name = std::move(name), a_index, a_value, seq]() {
            Vector* slot = Slot<Vector>(name);
            bool changed = false;
            {
                std::scoped_lock lock(g_lock);
                if (a_index < slot->size() && (*slot)[a_index] != a_value) {
                    (*slot)[a_index] = a_value;
                    changed = true;
                }
                if (const auto it = g_pending.find(name); it != g_pending.end() && it->second.first == seq)
                    g_pending.erase(it);
            }
            if (changed)
                g_dirty = true;  // no side effects: none of the vector settings had one in the MCM
        });
    }

#define MENU_ACTIONS_INSTANTIATE(TYPE)                \
    template void Set<TYPE>(std::string_view, TYPE); \
    template TYPE Get<TYPE>(std::string_view);
    MENU_ACTIONS_INSTANTIATE(bool)
    MENU_ACTIONS_INSTANTIATE(int)
    MENU_ACTIONS_INSTANTIATE(float)
    MENU_ACTIONS_INSTANTIATE(std::string)
    MENU_ACTIONS_INSTANTIATE(std::vector<int>)
    MENU_ACTIONS_INSTANTIATE(std::vector<float>)
#undef MENU_ACTIONS_INSTANTIATE
    template void SetElement<int>(std::string_view, std::size_t, int);
    template void SetElement<float>(std::string_view, std::size_t, float);

    void ResetToDefault(std::string_view a_setting)
    {
        const auto& defaults = Defaults();
        const auto it = defaults.find(std::string(a_setting));
        if (it == defaults.end()) {
            logger::error("SKSE menu: no default for {}", a_setting);
            return;
        }
        std::visit([&](const auto& a_value) { Set(a_setting, a_value); }, it->second);
    }

    void MarkDirty()
    {
        g_dirty = true;
    }

    void FlushIfDirty()
    {
        // a task, so it runs after every write the menu queued before it
        SKSE::GetTaskInterface()->AddTask([]() {
            if (g_dirty.exchange(false))
                Util::AsyncIO::Submit([]() { Settings::Save(); });
        });
    }

    void Papyrus(std::string_view a_action, int a_arg, RE::FormID a_form)
    {
        SKSE::GetTaskInterface()->AddTask([action = std::string(a_action), a_arg, a_form]() {
            // The form is looked up here, on the main thread: it may have been unloaded since the menu cached its id.
            // A form that is gone drops the action: passing none would make the script use another actor (Config.TargetRef).
            RE::TESForm* form = nullptr;
            if (a_form != 0) {
                form = RE::TESForm::LookupByID(a_form);
                if (!form) {
                    logger::warn("SKSE menu: form {:08X} of action {} is gone, action dropped", a_form, action);
                    return;
                }
            }
            const auto quest = ConfigMenuQuest();
            const auto object = quest ? Script::GetScriptObject(quest, "sslConfigMenu") : nullptr;
            if (!object) {
                logger::error("SKSE menu: sslConfigMenu script not found, action {} dropped", action);
                return;
            }
            int arg = a_arg;
            if (!Script::DispatchMethodCall(object, "SLPP_MenuAction", Script::CallbackPtr{}, RE::BSFixedString(action.c_str()), std::move(arg),
                    std::move(form)))
                logger::error("SKSE menu: SLPP_MenuAction({}, {}) was not dispatched", action, a_arg);
        });
    }

    namespace
    {
        struct Waiting
        {
            std::string action;
            int arg{ 0 };
            RE::FormID form{ 0 };
        };
        std::mutex g_onCloseLock;  // render thread adds, the thread that sees the close takes
        std::vector<Waiting> g_onClose;
    }

    void PapyrusOnClose(std::string_view a_action, int a_arg, RE::FormID a_form)
    {
        std::scoped_lock lock(g_onCloseLock);
        std::erase_if(g_onClose, [&](const Waiting& a_waiting) { return a_waiting.action == a_action; });
        g_onClose.push_back({ std::string(a_action), a_arg, a_form });
    }

    bool OnClosePending(std::string_view a_action)
    {
        std::scoped_lock lock(g_onCloseLock);
        return std::ranges::any_of(g_onClose, [&](const Waiting& a_waiting) { return a_waiting.action == a_action; });
    }

    void DropOnClose()
    {
        std::scoped_lock lock(g_onCloseLock);
        if (!g_onClose.empty())
            logger::info("SKSE menu: {} action(s) waiting for the menu to close dropped (game load)", g_onClose.size());
        g_onClose.clear();
    }

    void RunOnClose()
    {
        std::vector<Waiting> waiting;
        {
            std::scoped_lock lock(g_onCloseLock);
            waiting.swap(g_onClose);
        }
        for (const auto& w : waiting)
            Papyrus(w.action, w.arg, w.form);
    }
}
