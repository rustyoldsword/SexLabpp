// Dwemer: menu — page "Stripping" (spec §4 item 5): stage timers, the slot grid of iStripForms and the item rules of
// the Strip Item Editor. What the player and the target wear is read in a main-thread task into a copy the render
// thread draws; item rules are written through UserData::StripData, as sslActorLibrary.WriteStrip / EraseStrip do.
#include "Menu/Actions.h"
#include "Menu/EditorRules.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Papyrus/sslSystemConfig.h"
#include "Thread/Interface/Pult/PultStyle.h"
#include "UserData/StripData.h"
#include "Util/Script.h"

#include <array>
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>

namespace Menu::Pages
{
    namespace
    {
        namespace ui = ImGuiMCP;

        constexpr std::uint64_t kRefreshMs = 1000;
        constexpr int kSlots = 32;
        constexpr float kListHeight = 320.0f;

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        struct Item
        {
            RE::FormID id{ 0 };
            std::string name;
            std::string slots;  // tooltip: the biped slots of an armor, "Weapon", "Ammo"
            int rule{ 0 };      // -1 never, 0 unset, 1 always (StripData::CheckStrip)
        };

        struct Wearer
        {
            bool present{ false };
            std::string name;
            std::array<std::string, kSlots> worn;  // armor name per slot 30..61, empty = nothing
            std::string right;                     // equipped weapons
            std::string left;
            bool full{ false };  // the items below are the whole inventory, not only worn items
            std::vector<Item> items;
        };

        struct Snapshot
        {
            std::uint64_t serial{ 0 };
            std::array<Wearer, 2> actors;  // player, target
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::atomic_uint64_t g_serial{ 0 };
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };

        // Render thread: what the user picked.
        int g_view{ 0 };                      // 0 standard scenes, 1 dominant scenes
        std::array<bool, 2> g_full{};         // "Show full inventory" for player / target

        // A rule the user just clicked shows until a snapshot taken after the write arrives.
        struct Override
        {
            int rule{ 0 };
            std::uint64_t stamp{ 0 };
        };
        std::map<RE::FormID, Override> g_overrides;
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageStripping, applied by the render thread

        const char* SlotName(int a_bit)
        {
            static std::array<std::string, kSlots> keys = [] {
                std::array<std::string, kSlots> out;
                for (int i = 0; i < kSlots; ++i)
                    out[static_cast<std::size_t>(i)] = std::format("$SSL_Strip_{}", i);
                return out;
            }();
            static std::array<std::string, kSlots> english = [] {
                std::array<std::string, kSlots> out;
                for (int i = 0; i < kSlots; ++i)
                    out[static_cast<std::size_t>(i)] = std::format("[{}] Slot", i + 30);
                return out;
            }();
            const auto i = static_cast<std::size_t>(a_bit);
            return Tr(keys[i].c_str(), english[i].c_str());
        }

        std::string FormName(const RE::TESForm* a_form)
        {
            std::string name = a_form ? a_form->GetName() : "";
            const auto first = name.find_first_not_of(" \t");
            return first == std::string::npos ? std::string() : name;
        }

        std::string SlotList(RE::TESForm* a_form)  // main thread
        {
            if (a_form->IsWeapon())
                return "Weapon";
            if (a_form->IsAmmo())
                return "Ammo";
            const auto biped = a_form->As<RE::BGSBipedObjectForm>();
            if (!biped)
                return {};
            const auto mask = static_cast<int>(biped->GetSlotMask().underlying());
            std::string out;
            for (int i = 0; i < kSlots; ++i) {
                if (Rules::SlotOn(mask, i))
                    out += std::string(out.empty() ? "" : "\n") + SlotName(i);
            }
            return out;
        }

        RE::Actor* TargetRef()  // main thread
        {
            const auto object = GameForms::ConfigQuest ? Script::GetScriptObject(GameForms::ConfigQuest, "sslSystemConfig") : nullptr;
            return object ? Script::GetProperty<RE::Actor*>(object, "TargetRef") : nullptr;
        }

        void ReadWearer(RE::Actor* a_actor, bool a_full, Wearer& a_out)  // main thread
        {
            if (!a_actor)
                return;
            a_out.present = true;
            a_out.name = a_actor->GetDisplayFullName();
            for (int i = 0; i < kSlots; ++i) {
                const auto slot = static_cast<RE::BGSBipedObjectForm::BipedObjectSlot>(1u << i);
                if (const auto armor = a_actor->GetWornArmor(slot))
                    a_out.worn[static_cast<std::size_t>(i)] = FormName(armor);
            }
            a_out.right = FormName(a_actor->GetEquippedObject(false));
            a_out.left = FormName(a_actor->GetEquippedObject(true));
            a_out.full = a_full;
            const auto strip = UserData::StripData::GetSingleton();
            const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            for (const auto form : Papyrus::SystemConfig::GetStrippableItems(vm, 0, nullptr, a_actor, !a_full)) {
                if (!form)
                    continue;
                auto name = FormName(form);
                a_out.items.push_back({ form->GetFormID(), name.empty() ? Tr("$SSL_Unknown", "Unknown") : std::move(name), SlotList(form),
                    static_cast<int>(strip->CheckStrip(form)) });
            }
            std::ranges::sort(a_out.items, [](const Item& a, const Item& b) { return a.name < b.name; });
        }

        std::shared_ptr<const Snapshot> Read(std::array<bool, 2> a_full, std::uint64_t a_serial)  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            snap->serial = a_serial;
            ReadWearer(RE::PlayerCharacter::GetSingleton(), a_full[0], snap->actors[0]);
            ReadWearer(TargetRef(), a_full[1], snap->actors[1]);
            return snap;
        }

        bool HaveSnapshot()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot != nullptr;
        }

        // a_force: also while an earlier refresh is queued (after a write of ours, which its snapshot may predate).
        void Refresh(bool a_force = false)
        {
            const auto now = NowMs();
            if (!a_force) {
                if (HaveSnapshot() && now - g_lastRefreshMs < kRefreshMs)
                    return;
                if (g_refreshQueued.exchange(true))
                    return;
            }
            g_lastRefreshMs = now;
            const auto serial = ++g_serial;
            SKSE::GetTaskInterface()->AddTask([full = g_full, serial, a_force]() {
                auto snap = Read(full, serial);
                {
                    std::scoped_lock lock(g_lock);
                    if (!g_snapshot || g_snapshot->serial < serial)
                        g_snapshot = std::move(snap);
                }
                if (!a_force)
                    g_refreshQueued = false;
            });
        }

        std::shared_ptr<const Snapshot> Current()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot;
        }

        int ShownRule(const Snapshot& a_snap, const Item& a_item)
        {
            const auto it = g_overrides.find(a_item.id);
            if (it == g_overrides.end())
                return a_item.rule;
            if (a_snap.serial >= it->second.stamp) {
                g_overrides.erase(it);
                return a_item.rule;
            }
            return it->second.rule;
        }

        // One click: the next rule of the cycle, from the rule stored when the task runs (as the MCM read CheckStrip first).
        void CycleRule(RE::FormID a_item, int a_shown)
        {
            g_overrides[a_item] = { Rules::NextItemRule(a_shown), ++g_serial };
            SKSE::GetTaskInterface()->AddTask([a_item]() {
                const auto form = RE::TESForm::LookupByID(a_item);
                if (!form) {
                    logger::warn("SKSE menu: item {:08X} is gone, strip rule not changed", a_item);
                    return;
                }
                const auto strip = UserData::StripData::GetSingleton();
                switch (Rules::NextItemRule(static_cast<int>(strip->CheckStrip(form)))) {
                case 1:
                    strip->AddArmor(form, UserData::Strip::Always);
                    break;
                case -1:
                    strip->AddArmor(form, UserData::Strip::NoStrip);
                    break;
                default:
                    strip->RemoveArmor(form);
                    break;
                }
            });
            Refresh(true);
        }

        void ResetAllRules()
        {
            g_overrides.clear();
            SKSE::GetTaskInterface()->AddTask([]() { UserData::StripData::GetSingleton()->RemoveArmorAll(); });
            Refresh(true);
        }

        // ------------------------------------------------------------------ cards
        void Timers()
        {
            for (int t = 0; t < 4; ++t) {
                const auto label = Tr(std::format("$SSL_StageTimer_{}", t).c_str(),
                    t < 3 ? std::format("Stage {} Length", t + 1).c_str() : "Ending Stage Length");
                W::Custom("fTimers", label,
                    "How long a stage of a scene plays before it advances on its own (auto advance, NPC scenes). The last "
                    "stage uses the ending length.",
                    false, [t](float) {
                        const auto timers = Actions::Get<std::vector<float>>("fTimers");
                        float value = static_cast<std::size_t>(t) < timers.size() ? timers[static_cast<std::size_t>(t)] : 0.0f;
                        if (ui::SliderFloat("##timer", &value, 3.0f, 180.0f, "%.0f seconds"))
                            Actions::SetElement<float>("fTimers", static_cast<std::size_t>(t), std::clamp(std::round(value), 3.0f, 180.0f));
                    });
            }
        }

        std::string WornTip(const Snapshot* a_snap, int a_bit)
        {
            if (!a_snap)
                return {};
            std::string tip;
            for (const auto& actor : a_snap->actors) {
                if (!actor.present)
                    continue;
                const auto& worn = actor.worn[static_cast<std::size_t>(a_bit)];
                tip += std::format("{}{}: {}", tip.empty() ? "" : "\n", actor.name, worn.empty() ? "nothing" : worn);
            }
            return tip;
        }

        std::string WeaponTip(const Snapshot* a_snap)
        {
            if (!a_snap)
                return {};
            std::string tip;
            for (const auto& actor : a_snap->actors) {
                if (!actor.present)
                    continue;
                tip += std::format("{}{}: right {}, left {}", tip.empty() ? "" : "\n", actor.name,
                    actor.right.empty() ? "nothing" : actor.right, actor.left.empty() ? "nothing" : actor.left);
            }
            return tip;
        }

        void Tip(const std::string& a_tip)
        {
            if (!a_tip.empty() && ui::IsItemHovered(ui::ImGuiHoveredFlags_AllowWhenDisabled))
                ui::SetTooltip("%s", a_tip.c_str());
        }

        void SlotGrid(const Snapshot* a_snap, bool a_collecting)
        {
            const char* const views[2]{ Tr("$SSL_DefaultStripping", "Standard/Default Scenes"),
                Tr("$SSL_DominantStripping", "Dominant Scenes") };
            W::Custom("iStripForms", Tr("$SSL_TSModeSelect", "Scenes Category"),
                Tr("$SSL_TSModeSelectHighlight",
                    "Choose the category of scenes for which the strip settings on this page are being configured"),
                false, [&](float) {
                    if (!ui::BeginCombo("##view", views[g_view]))
                        return;
                    for (int i = 0; i < 2; ++i) {
                        if (ui::Selectable(views[i], i == g_view))
                            g_view = i;
                    }
                    ui::EndCombo();
                });
            if (a_collecting)
                return;

            const auto masks = Actions::Get<std::vector<int>>("iStripForms");
            if (masks.size() < 8) {  // Settings rejects a yaml vector of another length: this is only a guard
                W::Note("The strip settings could not be read.");
                return;
            }
            const std::array<int, 2> rows{ Rules::StripRow(g_view, false), Rules::StripRow(g_view, true) };
            const char* titles[2]{ Tr(std::format("$SSL_StrippingFst_{}", g_view).c_str(), g_view ? "Dominant Actors" : "Male Actors"),
                Tr(std::format("$SSL_StrippingSnd_{}", g_view).c_str(), g_view ? "Submissive Actors" : "Female Actors") };

            if (!ui::BeginTable("##stripgrid", 2, ui::ImGuiTableFlags_SizingStretchSame))
                return;
            const auto& palette = Thread::Interface::Pult::Style::Theme();
            ui::TableNextRow();
            for (int c = 0; c < 2; ++c) {
                ui::TableNextColumn();
                ui::PushStyleColor(ui::ImGuiCol_Text, palette.goldLight);
                ui::TextUnformatted(titles[c]);
                ui::PopStyleColor();
            }
            const auto weaponTip = WeaponTip(a_snap);
            ui::TableNextRow();
            for (int c = 0; c < 2; ++c) {
                ui::TableNextColumn();
                ui::PushID(c);
                const auto index = static_cast<std::size_t>(Rules::WeaponRow(rows[c]));
                bool on = masks[index] != 0;
                if (ui::Checkbox(Tr("$SSL_Weapons", "[--] Weapons"), &on))
                    Actions::SetElement<int>("iStripForms", index, on ? 1 : 0);
                Tip(weaponTip);
                ui::PopID();
            }
            for (int bit = 0; bit < kSlots; ++bit) {
                if (bit == 14) {
                    ui::TableNextRow();
                    for (int c = 0; c < 2; ++c) {
                        ui::TableNextColumn();
                        ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
                        ui::TextUnformatted(Tr("$SSL_ExtraSlots", "Extra Slots, not always accurately labeled"));
                        ui::PopStyleColor();
                    }
                }
                const auto tip = WornTip(a_snap, bit);
                ui::TableNextRow();
                for (int c = 0; c < 2; ++c) {
                    ui::TableNextColumn();
                    ui::PushID(bit * 2 + c);
                    const auto index = static_cast<std::size_t>(rows[c]);
                    bool on = Rules::SlotOn(masks[index], bit);
                    ui::BeginDisabled(Rules::SlotLocked(bit));
                    if (ui::Checkbox(SlotName(bit), &on))
                        Actions::SetElement<int>("iStripForms", index, Rules::ToggleSlot(masks[index], bit));
                    ui::EndDisabled();
                    Tip(tip);
                    ui::PopID();
                }
            }
            ui::EndTable();
        }

        const char* RuleText(int a_rule)
        {
            switch (a_rule) {
            case 1:
                return Tr("$SSL_AlwaysRemove", "Always Remove");
            case -1:
                return Tr("$SSL_NeverRemove", "Never Remove");
            default:
                return "---";
            }
        }

        void ItemRules(const Snapshot* a_snap, int a_who, bool a_collecting)
        {
            static const Wearer kNobody;
            const auto& actor = a_snap ? a_snap->actors[static_cast<std::size_t>(a_who)] : kNobody;
            const bool ready = a_snap && actor.full == g_full[static_cast<std::size_t>(a_who)];

            W::Custom(nullptr, Tr("$SSL_FullInventory", "Show Full Inventory"),
                Tr("$SSL_FullInventoryHighlight", "Allows all items in actor's inventory to show up for strip behavior editing"), false,
                [&](float) {
                    bool full = g_full[static_cast<std::size_t>(a_who)];
                    if (ui::Checkbox("##full", &full)) {
                        g_full[static_cast<std::size_t>(a_who)] = full;
                        Refresh(true);
                    }
                });
            if (a_collecting)
                return;
            if (!a_snap || !ready) {
                W::Note("Loading...");
                return;
            }
            if (actor.items.empty()) {
                W::Note(actor.full ? "Nothing in the inventory that SexLab can strip." :
                                     "Wears nothing SexLab can strip. Tick \"Show Full Inventory\" for the items carried.");
                return;
            }
            const auto& palette = Thread::Interface::Pult::Style::Theme();
            ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
            ui::TextUnformatted("Click a rule to change it: --- (by slot) > Never Remove > Always Remove.");
            ui::PopStyleColor();
            const int count = static_cast<int>(actor.items.size());
            const float rowHeight = ui::GetFrameHeightWithSpacing();
            const float height = std::min(kListHeight, rowHeight * static_cast<float>(count) + ui::GetStyle()->WindowPadding.y * 2.0f);
            if (ui::BeginChild(std::format("##items{}", a_who).c_str(), { 0.0f, height }, ui::ImGuiChildFlags_Border)) {
                const float buttonWidth = std::max(ui::CalcTextSize(RuleText(1)).x, ui::CalcTextSize(RuleText(-1)).x) +
                                          ui::GetStyle()->FramePadding.x * 2.0f;
                auto* clipper = ui::ImGuiListClipperManager::Create();
                ui::ImGuiListClipperManager::Begin(clipper, count, rowHeight);
                while (ui::ImGuiListClipperManager::Step(clipper)) {
                    for (int i = clipper->DisplayStart; i < clipper->DisplayEnd && i < count; ++i) {
                        const auto& item = actor.items[static_cast<std::size_t>(i)];
                        ui::PushID(i);
                        const int rule = ShownRule(*a_snap, item);
                        const auto* role = rule == 1 ? &palette.on : rule == -1 ? &palette.danger : nullptr;
                        if (role) {
                            ui::PushStyleColor(ui::ImGuiCol_Button, role->fill);
                            ui::PushStyleColor(ui::ImGuiCol_ButtonHovered, role->hovered);
                            ui::PushStyleColor(ui::ImGuiCol_Text, role->text);
                        }
                        if (ui::Button(RuleText(rule), { buttonWidth, 0.0f }))
                            CycleRule(item.id, rule);
                        if (role)
                            ui::PopStyleColor(3);
                        ui::SameLine();
                        ui::AlignTextToFramePadding();
                        ui::TextUnformatted(item.name.c_str());
                        Tip(item.slots.empty() ? item.name : item.name + "\n" + item.slots);
                        ui::PopID();
                    }
                }
                ui::ImGuiListClipperManager::End(clipper);
                ui::ImGuiListClipperManager::Destroy(clipper);
            }
            ui::EndChild();
        }
    }

    void ResetPageStripping()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderStripping()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded: its overrides belong to the same FormIDs of the old save
            g_overrides.clear();
            g_full = {};
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kStripping];
        PageHeader(kStripping, info.icon, info.title, info.hasReset);

        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        const Snapshot* snap = current.get();

        W::BeginColumns();

        if (W::BeginCard(Icon::scenes, Tr("$SSL_Timers", "Timers"))) {
            Timers();
            W::EndCard();
        }

        if (W::BeginCard(Icon::stripping, "What gets stripped")) {
            SlotGrid(snap, collecting);
            if (!collecting)
                W::Note("Hover a slot to see what the player and the target wear in it.");
            W::EndCard();
        }

        W::NextColumn();

        // Card titles must not change with the actor: rows register under the card name for the search.
        if (W::BeginCard(Icon::matchmaker, "Item rules: player")) {
            if (!collecting && snap && snap->actors[0].present)
                W::ReadOnly("Actor", snap->actors[0].name.c_str());
            ItemRules(snap, 0, collecting);
            W::EndCard();
        }

        if (W::BeginCard(Icon::matchmaker, "Item rules: target")) {
            const bool hasTarget = snap && snap->actors[1].present;
            if (!collecting && snap && !hasTarget) {
                W::Note("No target. Pick one with the Target Actor key (Hotkeys page) to edit the rules of what it wears.");
            } else {
                if (!collecting && hasTarget)
                    W::ReadOnly("Actor", snap->actors[1].name.c_str());
                ItemRules(snap, 1, collecting);
            }
            W::EndCard();
        }

        if (W::BeginCard(Icon::maintenance, "All item rules")) {
            if (W::Button("Reset all item rules",
                    "Forgets every Always Remove / Never Remove you set on an item: they strip by slot again. Rules of plugins "
                    "not loaded now are kept for when they come back.",
                    true))
                ResetAllRules();
            W::EndCard();
        }

        W::EndColumns();
    }
}
