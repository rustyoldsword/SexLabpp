// Dwemer: menu — page "Expressions" (spec §4 item 7): the MCM's Expression Editor. The profile is read in a main-thread
// task into a copy the render thread draws; the writes call the registry behind the sslBaseExpression natives
// (Registry::Library::UpdateExpressionValues / UpdateExpressionTags / SetExpressionScaling / SetExpressionEnabled).
// The test on the player runs sslConfigMenu.TestExpressionOn after the menu closed (SLPP_MenuAction "TestExpression").
#include "Menu/Actions.h"
#include "Menu/EditorRules.h"
#include "Menu/MenuShell.h"
#include "Menu/Pages/Pages.h"
#include "Menu/Widgets.h"
#include "Papyrus/sslObject/sslExpressionSlots.h"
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

        constexpr std::uint64_t kRefreshMs = 1500;
        constexpr std::size_t kValues = Registry::Expression::Total;  // 32: [0..13] modifiers, [14..29] phonemes, mood, strength
        constexpr int kModifiers = 14;
        constexpr int kPhonemes = 16;
        constexpr int kMoodType = 30;
        constexpr int kMoodStrength = 31;
        constexpr int kMoods = 17;
        constexpr std::array<const char*, 3> kTags{ "Normal", "Victim", "Aggressor" };

        using Values = std::array<float, kValues>;

        std::uint64_t NowMs()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        struct Request
        {
            std::string id;  // "" = the first profile
            bool female{ false };
            int phase{ 0 };

            bool operator==(const Request&) const = default;
        };

        struct Snapshot
        {
            std::uint64_t serial{ 0 };
            Request request;                // what was asked for
            std::vector<std::string> ids;   // sslExpressionSlots.GetAllProfileIDs order (the test passes an index into it)
            std::string id;                 // the profile below, empty = none registered
            int version{ 0 };
            bool enabled{ true };
            int scaling{ 0 };
            std::array<bool, kTags.size()> tags{};
            std::string tagList;            // every tag, for the tooltip
            int phaseCount{ 0 };            // levels of the edited sex
            Rules::ExpressionLevels levels;
            Values low{};
            Values high{};
        };

        std::mutex g_lock;
        std::shared_ptr<const Snapshot> g_snapshot;
        std::atomic_uint64_t g_serial{ 0 };
        std::uint64_t g_lastRefreshMs{ 0 };  // render thread
        std::atomic_bool g_refreshQueued{ false };

        // Render thread: what the user picked.
        Request g_request;
        int g_testHigh{ 0 };  // 0 Low, 1 High
        bool g_testOpenMouth{ false };

        // Values the user just changed show until a snapshot taken after the write arrives.
        template <class T>
        struct Override
        {
            T value{};
            std::uint64_t stamp{ 0 };
        };
        std::map<int, Override<float>> g_values;  // key: level * kValues + index
        std::optional<Override<bool>> g_enabled;
        std::optional<Override<int>> g_scaling;
        std::array<std::optional<Override<bool>>, kTags.size()> g_tagOverrides;

        std::atomic_bool g_resetPending{ false };  // Dwemer: menu — set by ResetPageExpressions, applied by the render thread

        void ClearOverrides()
        {
            g_values.clear();
            g_enabled.reset();
            g_scaling.reset();
            g_tagOverrides = {};
        }

        template <class T>
        T Shown(std::optional<Override<T>>& a_override, const Snapshot& a_snap, T a_value)
        {
            if (!a_override)
                return a_value;
            if (a_snap.serial >= a_override->stamp) {
                a_override.reset();
                return a_value;
            }
            return a_override->value;
        }

        float ShownValue(const Snapshot& a_snap, int a_level, int a_index, float a_value)
        {
            const auto it = g_values.find(a_level * static_cast<int>(kValues) + a_index);
            if (it == g_values.end())
                return a_value;
            if (a_snap.serial >= it->second.stamp) {
                g_values.erase(it);
                return a_value;
            }
            return it->second.value;
        }

        Values LevelValues(const Registry::Expression& a_profile, bool a_female, int a_level)  // main thread
        {
            Values out{};
            const auto& data = a_profile.data[a_female ? RE::SEXES::kFemale : RE::SEXES::kMale];
            if (a_level >= 0 && static_cast<std::size_t>(a_level) < data.size())
                out = data[static_cast<std::size_t>(a_level)];
            return out;  // as GetNthValues: zeros for a level that does not exist yet
        }

        std::shared_ptr<const Snapshot> Read(const Request& a_request, std::uint64_t a_serial)  // main thread
        {
            auto snap = std::make_shared<Snapshot>();
            snap->serial = a_serial;
            snap->request = a_request;
            const auto* library = Registry::Library::GetSingleton();
            for (const auto& id : Papyrus::ExpressionSlots::GetAllProfileIDs(nullptr))
                snap->ids.emplace_back(id.c_str());
            if (snap->ids.empty())
                return snap;
            const auto picked = std::ranges::find_if(snap->ids, [&](const std::string& a_id) { return _stricmp(a_id.c_str(), a_request.id.c_str()) == 0; });
            snap->id = picked != snap->ids.end() ? *picked : snap->ids.front();
            const auto* profile = library->GetExpressionById(RE::BSFixedString(snap->id.c_str()));
            if (!profile) {
                snap->id.clear();
                return snap;
            }
            snap->version = profile->version;
            snap->enabled = profile->enabled;
            snap->scaling = static_cast<int>(profile->scaling);
            for (const auto& tag : profile->tags.AsVector()) {
                snap->tagList += (snap->tagList.empty() ? "" : ", ") + std::string(tag.c_str());
                for (std::size_t i = 0; i < kTags.size(); ++i) {
                    if (_stricmp(tag.c_str(), kTags[i]) == 0)
                        snap->tags[i] = true;
                }
            }
            const bool female = a_request.female;
            snap->phaseCount = static_cast<int>(profile->data[female ? RE::SEXES::kFemale : RE::SEXES::kMale].size());
            snap->levels = Rules::ExpressionLevelsFor(snap->version, a_request.phase, snap->phaseCount);
            snap->low = LevelValues(*profile, female, snap->levels.low);
            if (snap->levels.high >= 0)
                snap->high = LevelValues(*profile, female, snap->levels.high);
            return snap;
        }

        bool HaveSnapshot()
        {
            std::scoped_lock lock(g_lock);
            return g_snapshot != nullptr;
        }

        // a_force: also while an earlier refresh is queued (another profile, sex or phase, or a write of ours).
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
            SKSE::GetTaskInterface()->AddTask([request = g_request, serial, a_force]() {
                auto snap = Read(request, serial);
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

        void Pick(Request a_request)
        {
            if (a_request == g_request)
                return;
            g_request = std::move(a_request);
            ClearOverrides();
            Refresh(true);
        }

        // ------------------------------------------------------------------ writes (main-thread tasks, by profile id)
        void WriteEnabled(const std::string& a_id, bool a_enabled)
        {
            g_enabled = Override<bool>{ a_enabled, ++g_serial };
            SKSE::GetTaskInterface()->AddTask([a_id, a_enabled]() {
                const auto library = Registry::Library::GetSingleton();
                const RE::BSFixedString id(a_id.c_str());
                if (library->GetExpressionById(id))
                    library->SetExpressionEnabled(id, a_enabled);
            });
        }

        void WriteScaling(const std::string& a_id, int a_scaling)
        {
            g_scaling = Override<int>{ a_scaling, ++g_serial };
            SKSE::GetTaskInterface()->AddTask([a_id, a_scaling]() {
                const auto library = Registry::Library::GetSingleton();
                const RE::BSFixedString id(a_id.c_str());
                if (library->GetExpressionById(id) && a_scaling >= 0 && a_scaling < static_cast<int>(Registry::Expression::Scaling::Total))
                    library->SetExpressionScaling(id, static_cast<Registry::Expression::Scaling>(a_scaling));
            });
        }

        // As the MCM's expredittag: the tag is added or removed, every other tag of the profile stays.
        void WriteTag(const std::string& a_id, std::size_t a_tag, bool a_on)
        {
            g_tagOverrides[a_tag] = Override<bool>{ a_on, ++g_serial };
            SKSE::GetTaskInterface()->AddTask([a_id, a_tag, a_on]() {
                const auto library = Registry::Library::GetSingleton();
                const RE::BSFixedString id(a_id.c_str());
                const auto* profile = library->GetExpressionById(id);
                if (!profile)
                    return;
                auto tags = profile->tags.AsVector();
                std::erase_if(tags, [&](const RE::BSFixedString& a_t) { return _stricmp(a_t.c_str(), kTags[a_tag]) == 0; });
                if (a_on)
                    tags.emplace_back(kTags[a_tag]);
                library->UpdateExpressionTags(id, Registry::TagData{ tags });
            });
        }

        // One value of one level: the task reads the stored level and writes it back with that value (sslBaseExpression.SetValues).
        void WriteValue(const std::string& a_id, bool a_female, int a_level, int a_index, float a_value)
        {
            g_values[a_level * static_cast<int>(kValues) + a_index] = { a_value, ++g_serial };
            SKSE::GetTaskInterface()->AddTask([a_id, a_female, a_level, a_index, a_value]() {
                const auto library = Registry::Library::GetSingleton();
                const RE::BSFixedString id(a_id.c_str());
                const auto* profile = library->GetExpressionById(id);
                if (!profile)
                    return;
                const auto values = LevelValues(*profile, a_female, a_level);
                std::vector<float> out(values.begin(), values.end());
                out[static_cast<std::size_t>(a_index)] = a_value;
                library->UpdateExpressionValues(id, a_female, a_level, std::move(out));
            });
        }

        // ------------------------------------------------------------------ cards
        void ExpressionCard(const Snapshot& a_snap, bool a_fresh, bool a_collecting)
        {
            const bool none = !a_collecting && a_snap.id.empty();
            W::Custom(nullptr, Tr("$SSL_ModifyingExpression", "Modifying Expression"),
                "The expression profile you are editing. Hover it for its tags.", false, [&](float) {
                    if (ui::BeginCombo("##expr", a_snap.id.empty() ? "..." : a_snap.id.c_str())) {
                        for (std::size_t i = 0; i < a_snap.ids.size(); ++i) {
                            ui::PushID(static_cast<int>(i));
                            const auto& id = a_snap.ids[i];
                            if (ui::Selectable(id.c_str(), id == a_snap.id) && id != a_snap.id)
                                Pick({ id, g_request.female, 0 });
                            ui::PopID();
                        }
                        ui::EndCombo();
                    }
                    if (ui::IsItemHovered() && !a_snap.tagList.empty())
                        ui::SetTooltip("Tags: %s", a_snap.tagList.c_str());
                });

            const bool off = none || !a_fresh;
            W::Custom(nullptr, Tr("$SSL_Enabled", "Enabled"),
                Tr("$SSL_enableexpressionHighlight", "Enable or disable the expression being modified currently"), off, [&](float) {
                    bool enabled = Shown(g_enabled, a_snap, a_snap.enabled);
                    if (ui::Checkbox("##enabled", &enabled))
                        WriteEnabled(a_snap.id, enabled);
                });

            const char* const scales[4]{ Tr("$SSL_ScaleMode_Linear", "Linear"), Tr("$SSL_ScaleMode_Square", "Squared"),
                Tr("$SSL_ScaleMode_Cubic", "Cubic"), Tr("$SSL_ScaleMode_Exponential", "Exponential") };
            const bool legacy = a_snap.version < 1;
            W::Custom(nullptr, Tr("$SSL_ExpressionScaling", "Scaling Function"),
                legacy && !a_collecting ? "Legacy expressions (several phases) have no scaling function." :
                                          Tr("$SSL_ExpressionScalingHighlight",
                                              "Scaling behavior to map expression progress to scene enjoyment."),
                off || legacy, [&](float) {
                    const int scaling = std::clamp(Shown(g_scaling, a_snap, a_snap.scaling), 0, 3);
                    if (!ui::BeginCombo("##scaling", scales[scaling]))
                        return;
                    for (int i = 0; i < 4; ++i) {
                        if (ui::Selectable(scales[i], i == scaling) && i != scaling)
                            WriteScaling(a_snap.id, i);
                    }
                    ui::EndCombo();
                });

            const std::array<const char*, kTags.size()> labels{ Tr("$SSL_ExpressionsNormal", "Available in regular Scenes"),
                Tr("$SSL_ExpressionsVictim", "Available as submissive"), Tr("$SSL_ExpressionsAggressor", "Available as dominant") };
            const std::array<const char*, kTags.size()> tips{ "SexLab may use this expression in scenes without a victim.",
                "SexLab may use this expression on the submissive (victim) actor of a scene.",
                "SexLab may use this expression on the dominant (aggressor) actor of a scene." };
            for (std::size_t i = 0; i < kTags.size(); ++i) {
                W::Custom(nullptr, labels[i], tips[i], off, [&](float) {
                    bool on = Shown(g_tagOverrides[i], a_snap, a_snap.tags[i]);
                    if (ui::Checkbox("##tag", &on))
                        WriteTag(a_snap.id, i, on);
                });
            }

            W::Custom(nullptr, Tr("$SSL_EditFemale", "Edit Female Data"),
                "Off: the sliders below edit the values used on male actors. On: on female actors.", none, [&](float) {
                    bool female = g_request.female;
                    if (ui::Checkbox("##female", &female))
                        Pick({ g_request.id, female, 0 });
                });
        }

        void TestCard(const Snapshot& a_snap, bool a_fresh, bool a_collecting)
        {
            const bool off = a_snap.id.empty() || !a_fresh || a_snap.version < 1;
            const char* const levels[2]{ Tr("$SSL_Low", "Low"), Tr("$SSL_High", "High") };
            W::Custom(nullptr, "Profile to test", Tr("$SSL_WarnTestExpressionLowOrHight", "Test current expression's low or high profile?"),
                off, [&](float) {
                    if (!ui::BeginCombo("##testlevel", levels[g_testHigh]))
                        return;
                    for (int i = 0; i < 2; ++i) {
                        if (ui::Selectable(levels[i], i == g_testHigh))
                            g_testHigh = i;
                    }
                    ui::EndCombo();
                });
            W::Custom(nullptr, "Open mouth", Tr("$SSL_WarnTestExpressionWithOpenMouth", "Test current expression with an open mouth?"), off,
                [&](float) { ui::Checkbox("##mouth", &g_testOpenMouth); });
            if (!a_collecting)
                ui::BeginDisabled(off);
            if (W::Button(Tr("$SSL_TestOnPlayer", "Test On Player"),
                    "Shows the expression on your character once this menu is closed; the face is restored after 15 seconds.")) {
                const auto index = std::ranges::find(a_snap.ids, a_snap.id) - a_snap.ids.begin();
                const int arg = Rules::TestExpressionArg(static_cast<int>(index), g_testHigh == 1, g_testOpenMouth);
                const auto name = a_snap.id;
                W::Ask(std::format("Test the {} profile of \"{}\" on your character{}?\n\nIt plays when you close this menu; the "
                                   "face is restored after 15 seconds.",
                           g_testHigh == 1 ? "High" : "Low", name, g_testOpenMouth ? " with an open mouth" : ""),
                    [arg]() { Actions::PapyrusOnClose("TestExpression", arg); });
            }
            if (!a_collecting) {
                ui::EndDisabled();
                if (!a_snap.id.empty() && a_snap.version < 1)
                    W::Note("Legacy expressions (several phases) cannot be tested here, as in the MCM.");
                else if (Actions::OnClosePending("TestExpression"))
                    W::Note("Test queued: it runs when you close this menu.");
            }
        }

        // One slider row of a value column. a_level < 0: no such level (legacy High without a next phase).
        void ValueSlider(const Snapshot& a_snap, const Values& a_values, int a_level, int a_index, const char* a_label)
        {
            W::Custom(nullptr, a_label, nullptr, false, [&](float) {
                float value = ShownValue(a_snap, a_level, a_index, a_values[static_cast<std::size_t>(a_index)]);
                if (ui::SliderFloat("##v", &value, 0.0f, 1.0f, "%.2f")) {
                    const float snapped = std::clamp(std::round(value / 0.05f) * 0.05f, 0.0f, 1.0f);
                    WriteValue(a_snap.id, a_snap.request.female, a_level, a_index, snapped);
                }
            });
        }

        void ValueColumn(const Snapshot& a_snap, int a_column)
        {
            const int level = a_column == 0 ? a_snap.levels.low : a_snap.levels.high;
            if (level < 0) {
                W::Note("This legacy expression has no next phase: there is no High column for this pair.");
                return;
            }
            const Values& values = a_column == 0 ? a_snap.low : a_snap.high;
            const char* moods[kMoods];
            static std::array<std::string, kMoods> keys = [] {
                std::array<std::string, kMoods> out;
                for (int i = 0; i < kMoods; ++i)
                    out[static_cast<std::size_t>(i)] = std::format("$SSL_DialogueMood_{}", i);
                return out;
            }();
            for (int i = 0; i < kMoods; ++i)
                moods[i] = Tr(keys[static_cast<std::size_t>(i)].c_str(), keys[static_cast<std::size_t>(i)].c_str() + 5);
            W::Custom(nullptr, Tr("$SSL_MoodType", "Mood Type"), "The mood the face takes, at the strength below.", false, [&](float) {
                const int mood = std::clamp(
                    static_cast<int>(ShownValue(a_snap, level, kMoodType, values[static_cast<std::size_t>(kMoodType)])), 0, kMoods - 1);
                if (!ui::BeginCombo("##mood", moods[mood]))
                    return;
                for (int i = 0; i < kMoods; ++i) {
                    if (ui::Selectable(moods[i], i == mood) && i != mood)
                        WriteValue(a_snap.id, a_snap.request.female, level, kMoodType, static_cast<float>(i));
                }
                ui::EndCombo();
            });
            ValueSlider(a_snap, values, level, kMoodStrength, Tr("$SSL_MoodStrength", "Mood Strength"));

            static std::array<std::string, kModifiers + kPhonemes> labelKeys = [] {
                std::array<std::string, kModifiers + kPhonemes> out;
                for (int i = 0; i < kModifiers; ++i)
                    out[static_cast<std::size_t>(i)] = std::format("$SSL_Modifier_{}", i);
                for (int i = 0; i < kPhonemes; ++i)
                    out[static_cast<std::size_t>(kModifiers + i)] = std::format("$SSL_Phoneme_{}", i);
                return out;
            }();
            if (ui::CollapsingHeader(std::format("{}##mods", Tr("$SSL_Modifier", "Modifier")).c_str())) {
                for (int i = 0; i < kModifiers; ++i) {
                    const auto& key = labelKeys[static_cast<std::size_t>(i)];
                    ValueSlider(a_snap, values, level, i, Tr(key.c_str(), key.c_str() + 5));
                }
            }
            if (ui::CollapsingHeader(std::format("{}##phon", Tr("$SSL_Phoneme", "Phoneme")).c_str())) {
                for (int i = 0; i < kPhonemes; ++i) {
                    const auto& key = labelKeys[static_cast<std::size_t>(kModifiers + i)];
                    ValueSlider(a_snap, values, level, kModifiers + i, Tr(key.c_str(), key.c_str() + 5));
                }
            }
        }

        void PhaseBar(const Snapshot& a_snap)
        {
            const auto& l = a_snap.levels;
            const auto text = l.high >= 0 ? std::format("Legacy expression: phases {} and {} of {}", l.low + 1, l.high + 1, a_snap.phaseCount) :
                                            std::format("Legacy expression: phase {} of {}", l.low + 1, a_snap.phaseCount);
            W::Note(text.c_str());
            ui::BeginDisabled(!l.hasPrev);
            if (ui::Button(Tr("$SSL_PrevPhase", "<< Previous Phase")))
                Pick({ g_request.id, g_request.female, std::max(0, l.phase - 2) });
            ui::EndDisabled();
            ui::SameLine();
            ui::BeginDisabled(!l.hasNext);
            if (ui::Button(Tr("$SSL_NextPhase", "Next Phase >>")))
                Pick({ g_request.id, g_request.female, l.phase + 2 });
            ui::EndDisabled();
        }
    }

    void ResetPageExpressions()
    {
        {
            std::scoped_lock lock(g_lock);
            g_snapshot.reset();
        }
        g_resetPending = true;
    }

    void RenderExpressions()
    {
        if (g_resetPending.exchange(false)) {  // another save was loaded: the old save's values must not show
            ClearOverrides();
            g_lastRefreshMs = 0;
        }
        const auto& info = kPages[kExpressions];
        PageHeader(kExpressions, info.icon, info.title, info.hasReset);

        const bool collecting = W::detail::Collecting();
        if (!collecting)
            Refresh();
        const auto current = Current();
        static const Snapshot kEmpty;
        const Snapshot& snap = current ? *current : kEmpty;
        if (!collecting && current) {
            // the picks follow the data: the first profile, a phase past the end starts over
            if (g_request.id.empty() && !snap.id.empty()) {
                g_request.id = snap.id;
                Refresh(true);
            } else if (snap.request == g_request && snap.levels.phase != g_request.phase) {
                g_request.phase = snap.levels.phase;
                Refresh(true);
            }
        }
        const bool fresh = current && snap.request == g_request;  // the values belong to the profile, sex and phase picked

        W::BeginColumns();

        if (W::BeginCard(Icon::expressions, Tr("$SSL_ExpressionEditor", "Expression Editor"))) {
            if (!collecting && !current)
                W::Note("Loading...");
            else if (!collecting && snap.ids.empty())
                W::Note("No expressions are registered.");
            else
                ExpressionCard(snap, fresh, collecting);
            W::EndCard();
        }

        W::NextColumn();

        if (W::BeginCard(Icon::sound, Tr("$SSL_SyncLipsConfig", "Lip Sync"))) {
            const char* const methods[2]{ Tr("$SSL_Sync", "Sync"), Tr("$SSL_Async", "Async") };
            W::Combo("iLipsSoundTime", Tr("$SSL_LipsSoundTime", "Lip Sync Behavior"), methods,
                Tr("$SSL_LipsSoundTimeHighlight",
                    "Sync: Lips begin closing when the moan has finished playing.\nAsync: Lips close after a short delay, independent "
                    "of sound state."));
            W::Toggle("bLipsFixedValue", Tr("$SSL_bLipsFixedValue", "Lips Fixed Value"),
                Tr("$SSL_bLipsFixedValueHighlight", "If lip sync intensity should increase as enjoyment increases."));
            W::EndCard();
        }

        if (W::BeginCard(Icon::scenes, "Test")) {
            TestCard(snap, fresh, collecting);
            W::EndCard();
        }

        W::EndColumns();

        if (collecting || snap.id.empty())
            return;  // the value sliders are user data: not in the search, nothing to show without a profile
        if (!fresh) {
            W::Note("Loading...");
            return;
        }
        if (snap.version < 1)
            PhaseBar(snap);

        ui::PushID("values");  // a second column table on this page
        W::BeginColumns();
        if (W::BeginCard(Icon::expressions, Tr("$SSL_EditExpressions_0", "Expression Data (Low)"))) {
            ValueColumn(snap, 0);
            W::EndCard();
        }
        W::NextColumn();
        if (W::BeginCard(Icon::expressions, Tr("$SSL_EditExpressions_1", "Expression Data (High)"))) {
            ValueColumn(snap, 1);
            W::EndCard();
        }
        W::EndColumns();
        ui::PopID();
    }
}
