// Dwemer: menu — page "Animations" (spec §4 item 6): the MCM's Toggle Animations as one filtered, clipped list. The filter
// runs sslAnimationSlots.CreateProxyArray (same arguments as the MCM) in a main-thread task; the switches write
// Scene::enabled through Registry::Library::EditScene, as SexLabRegistry.SetSceneEnabled does.
#include "Menu/Actions.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Papyrus/sslObject/sslAnimationSlots.h"
#include "Registry/Library.h"
#include "Thread/Interface/Pult/PultStyle.h"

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

        constexpr std::uint64_t kRefreshMs = 3000;  // the list only changes through this page or a script
        constexpr float kListHeight = 440.0f;
        constexpr std::size_t kTagBuffer = 256;

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        struct Filter
        {
            std::string package;  // "" = every pack
            int group{ 0 };       // 0 humans, 1 creatures, 2 everything (the MCM's _toggleGroup)
            std::string tags;     // TagDetails syntax, as the MCM's tag filter

            bool operator==(const Filter&) const = default;
        };

        struct SceneRow
        {
            std::string id;
            std::string name;
            std::string package;
            std::vector<RE::BSFixedString> tags;  // for the tooltip, joined only when hovered
            bool enabled{ true };
        };

        struct Snapshot
        {
            std::uint64_t serial{ 0 };
            Filter filter;                      // the filter the rows below belong to
            std::vector<std::string> packages;  // every pack, for the combo
            std::size_t total{ 0 };             // scenes in the registry
            std::vector<SceneRow> rows;         // the filtered scenes, sorted by name
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::atomic_uint64_t g_serial{ 0 };
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };

        // Render thread: the filter the user set.
        Filter g_filter;
        std::array<char, kTagBuffer> g_tagText{};

        // A switch the user just flipped shows until a snapshot taken after the write arrives.
        struct Override
        {
            bool enabled{ true };
            std::uint64_t stamp{ 0 };
        };
        std::map<std::string, Override> g_overrides;
        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageAnimations, applied by the render thread

        std::shared_ptr<const Snapshot> Read(const Filter& a_filter, std::uint64_t a_serial)  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            snap->serial = a_serial;
            snap->filter = a_filter;
            const auto* library = Registry::Library::GetSingleton();
            for (const auto& name : Papyrus::AnimationSlots::GetAllPackages(nullptr))
                snap->packages.emplace_back(name.c_str());
            std::ranges::sort(snap->packages);
            snap->total = library->GetSceneCount();

            const auto ids = Papyrus::AnimationSlots::CreateProxyArray(nullptr, 0, static_cast<std::uint32_t>(a_filter.group),
                RE::BSFixedString(a_filter.tags.c_str()), RE::BSFixedString(a_filter.package.c_str()));
            snap->rows.reserve(ids.size());
            for (const auto& id : ids) {
                const auto* scene = library->GetSceneById(id);
                if (!scene)
                    continue;
                SceneRow row{ scene->id, scene->name, {}, scene->tags.AsVector(), scene->enabled };
                if (const auto* package = library->GetPackageFromScene(scene))
                    row.package = package->GetName().c_str();
                snap->rows.push_back(std::move(row));
            }
            return snap;
        }

        bool HaveSnapshot()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot != nullptr;
        }

        // a_force: also while an earlier refresh is queued (a filter change or a write of ours).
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
            SKSE::GetTaskInterface()->AddTask([filter = g_filter, serial, a_force]() {
                if (serial != g_serial.load()) {  // a newer refresh or write was queued after this one: its rebuild wins
                    if (!a_force)
                        g_refreshQueued = false;
                    return;
                }
                auto snap = Read(filter, serial);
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

        bool ShownEnabled(const Snapshot& a_snap, const SceneRow& a_row)
        {
            const auto it = g_overrides.find(a_row.id);
            if (it == g_overrides.end())
                return a_row.enabled;
            if (a_snap.serial >= it->second.stamp) {
                g_overrides.erase(it);
                return a_row.enabled;
            }
            return it->second.enabled;
        }

        void SetEnabled(std::vector<std::string> a_ids, bool a_enabled)
        {
            const auto stamp = ++g_serial;
            for (const auto& id : a_ids)
                g_overrides[id] = { a_enabled, stamp };
            SKSE::GetTaskInterface()->AddTask([ids = std::move(a_ids), a_enabled]() {
                auto* library = Registry::Library::GetSingleton();
                for (const auto& id : ids)
                    library->EditScene(RE::BSFixedString(id.c_str()), [&](Registry::Scene* a_scene) { a_scene->enabled = a_enabled; });
            });
            Refresh(true);
        }

        void FilterBar(const Snapshot* a_snap)
        {
            const char* everything = Tr("$SSL_Everything", "Everything");
            W::Custom(nullptr, Tr("$SSL_TogglePackage", "Filter by Animation Pack"),
                Tr("$SSL_TogglePackageHighlight", "Filter animations of a specific animation pack/module only"), false, [&](float) {
                    if (!ui::BeginCombo("##pack", g_filter.package.empty() ? everything : g_filter.package.c_str()))
                        return;
                    if (ui::Selectable(everything, g_filter.package.empty()) && !g_filter.package.empty()) {
                        g_filter.package.clear();
                        Refresh(true);
                    }
                    if (a_snap) {
                        for (std::size_t i = 0; i < a_snap->packages.size(); ++i) {
                            ui::PushID(static_cast<int>(i));
                            const auto& name = a_snap->packages[i];
                            if (ui::Selectable(name.c_str(), name == g_filter.package) && name != g_filter.package) {
                                g_filter.package = name;
                                Refresh(true);
                            }
                            ui::PopID();
                        }
                    }
                    ui::EndCombo();
                });

            const char* const groups[3]{ Tr("$SSL_Humans", "Humans"), Tr("$SSL_Creatures", "Creatures"), everything };
            W::Custom(nullptr, Tr("$SSL_ToggleGroup", "Filter by Group"),
                Tr("$SSL_togglecategoryHighlight", "Filter animations by human/creature category"), false, [&](float) {
                    if (!ui::BeginCombo("##group", groups[std::clamp(g_filter.group, 0, 2)]))
                        return;
                    for (int i = 0; i < 3; ++i) {
                        if (ui::Selectable(groups[i], i == g_filter.group) && i != g_filter.group) {
                            g_filter.group = i;
                            Refresh(true);
                        }
                    }
                    ui::EndCombo();
                });

            W::Custom(nullptr, Tr("$SSL_TagFilter", "Filter by Tags"),
                "Filter animations by tags: comma separated, as in the matchmaker. A plain tag must be there, -tag must not, "
                "~tag: at least one of the ~ tags.",
                false, [&](float) {
                    if (ui::InputTextWithHint("##tags", "e.g. Oral, -Aggressive", g_tagText.data(), g_tagText.size())) {
                        g_filter.tags = g_tagText.data();
                        Refresh(true);
                    }
                    MenuShell::GetSingleton().NoteTextInput(ui::IsItemActive());
                });
        }

        void SceneList(const Snapshot& a_snap)
        {
            const auto& palette = Thread::Interface::Pult::Style::Theme();
            if (ui::BeginChild("##scenes", { 0.0f, kListHeight }, ui::ImGuiChildFlags_Border)) {
                const int count = static_cast<int>(a_snap.rows.size());
                const float packColumn = std::floor(ui::GetContentRegionAvail().x * 0.62f);
                auto* clipper = ui::ImGuiListClipperManager::Create();
                ui::ImGuiListClipperManager::Begin(clipper, count, ui::GetFrameHeightWithSpacing());
                while (ui::ImGuiListClipperManager::Step(clipper)) {
                    for (int i = clipper->DisplayStart; i < clipper->DisplayEnd && i < count; ++i) {
                        const auto& row = a_snap.rows[static_cast<std::size_t>(i)];
                        ui::PushID(i);
                        bool enabled = ShownEnabled(a_snap, row);
                        if (ui::Checkbox(row.name.c_str(), &enabled))
                            SetEnabled({ row.id }, enabled);
                        if (ui::IsItemHovered()) {
                            std::string tags;
                            for (const auto& tag : row.tags)
                                tags += (tags.empty() ? "" : ", ") + std::string(tag.c_str());
                            ui::SetTooltip("Tags: %s", tags.empty() ? "(none)" : tags.c_str());
                        }
                        ui::SameLine(packColumn);
                        ui::PushStyleColor(ui::ImGuiCol_Text, palette.muted);
                        ui::TextUnformatted(row.package.c_str());
                        ui::PopStyleColor();
                        ui::PopID();
                    }
                }
                ui::ImGuiListClipperManager::End(clipper);
                ui::ImGuiListClipperManager::Destroy(clipper);
            }
            ui::EndChild();
        }

        std::vector<std::string> ShownIds(const Snapshot& a_snap)
        {
            std::vector<std::string> ids;
            ids.reserve(a_snap.rows.size());
            for (const auto& row : a_snap.rows)
                ids.push_back(row.id);
            return ids;
        }
    }

    void ResetPageAnimations()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderAnimations()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded: nothing of the old one stays on screen
            g_overrides.clear();
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kAnimations];
        PageHeader(kAnimations, info.icon, info.title, info.hasReset);

        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        const Snapshot* snap = current.get();
        const bool fresh = snap && snap->filter == g_filter;  // the rows belong to the filter shown

        if (W::BeginCard(Icon::animations, "Filter", true)) {
            FilterBar(snap);
            if (!collecting) {
                if (fresh)
                    W::ReadOnly("Shown", std::format("{} of {} scenes", snap->rows.size(), snap->total).c_str());
                else
                    W::ReadOnly("Shown", "...");
            }
            W::EndCard();
        }

        if (W::BeginCard(Icon::scenes, "Scenes", true)) {
            if (!collecting)
                ui::BeginDisabled(!fresh || snap->rows.empty());
            if (W::Button("Enable shown", "Switches every scene of the list below on: SexLab may pick them again.") && fresh)
                SetEnabled(ShownIds(*snap), true);
            if (W::Button("Disable shown", "Switches every scene of the list below off: SexLab no longer picks them.", true) && fresh)
                SetEnabled(ShownIds(*snap), false);
            if (!collecting)
                ui::EndDisabled();
            if (!collecting) {
                if (!fresh)
                    W::Note("Loading...");
                else if (snap->rows.empty())
                    W::Note(snap->total == 0 ? "No scenes are registered." : "No scenes match.");
                else
                    SceneList(*snap);
            }
            W::EndCard();
        }
    }
}
