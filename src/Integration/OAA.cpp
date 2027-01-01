#include "OAA.h"

#include "UserData/Settings.h"

#include <atomic>
#include <fstream>
#include <functional>
#include <mutex>

namespace Integration::OAA
{
    namespace
    {
        constexpr std::string_view pluginName{ "OStimAnchorAlign" };
        constexpr const char* iniPath{ "Data/SKSE/Plugins/OStimAnchorAlign.ini" };

        // Detect() runs on the thread that starts a scene, the getters on the heel update; all under this lock
        std::mutex lock;
        Status status{ Status::NotInstalled };
        IniFlags flags{};
        std::string version{};
        std::uint32_t packedVersion{ 0 };
        std::string lastLogged{};
        // set once, by OAA's SKSE message after load; read under the lock with the rest
        std::atomic<bool> heightsAnnounced{ false };
        std::atomic<bool> leaveScenesAnnounced{ false };
        std::atomic<bool> registryDeclaresHeights{ false };

        // Packed SKSE plugin version, as CommonLib writes it
        std::string FormatVersion(std::uint32_t a_version)
        {
            return std::format("{}.{}.{}", (a_version >> 24) & 0xFF, (a_version >> 16) & 0xFF, (a_version >> 4) & 0xFFF);
        }

        std::string ReadFile(const char* a_path)
        {
            std::ifstream file{ a_path, std::ios::binary };
            if (!file) return {};
            return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
        }

        std::string HeightScenesLocked()
        {
            if (Integration::OAA::CanLeaveScenes(status, leaveScenesAnnounced, registryDeclaresHeights)) {
                return "scenes made for a height difference: on, OAA leaves them alone";
            }
            if (Integration::OAA::ReadsHeights(status, heightsAnnounced, registryDeclaresHeights, flags)) {
                return "scenes made for a height difference: on, OAA reads P++ position heights";
            }
            const std::string why = !heightsAnnounced ? "" :
                                    !registryDeclaresHeights ? "; the SexLabRegistry.pex in use has no GetPositionHeights (older script overrides it)" :
                                                               "; bSceneScale = 0 in OStimAnchorAlign.ini";
            std::string tags;
            for (const auto& tag : flags.skipHeightTags) tags += (tags.empty() ? "" : ", ") + tag;
            if (!LeavesHeights(status, packedVersion, flags, [](std::string_view) { return true; })) {
                return "scenes made for a height difference: off, " + (tags.empty() ? std::string{ "sSkipHeightTags is empty in OStimAnchorAlign.ini" } : std::string{ "they need OAA 0.12.1 or newer" }) + why;
            }
            return "scenes made for a height difference: on for scenes tagged " + tags + why;
        }

        std::string StatusLineLocked()
        {
            switch (status) {
            case Status::Active:
                return std::format("v{}, integration active: real heights, OAA aligns (heel aware: {}; {})", version, flags.heelAware ? "yes" : "no", HeightScenesLocked());
            case Status::DisabledHere:
                return std::format("v{} found, integration disabled in SexLab.ini (bOAAIntegration = 0)", version);
            case Status::SexLabOff:
                return std::format("v{} found, its SexLab support is off in OStimAnchorAlign.ini", version);
            default:
                return "Not installed";
            }
        }
    }

    void Detect()
    {
        const auto info = SKSE::GetPluginInfo(pluginName);
        // a missing INI counts as OAA's defaults
        const auto newFlags = info ? ParseIni(ReadFile(iniPath)) : IniFlags{};
        std::scoped_lock l{ lock };
        flags = newFlags;
        version = info ? FormatVersion(info->version) : std::string{};
        packedVersion = info ? info->version : 0;
        status = Decide(info != nullptr, Settings::bOAAIntegration, flags);
        if (auto line = StatusLineLocked(); line != lastLogged) {
            logger::info("OStim Anchor Align: {}", line);
            lastLogged = std::move(line);
        }
    }

    Status GetStatus()
    {
        std::scoped_lock l{ lock };
        return status;
    }

    bool IsActive()
    {
        std::scoped_lock l{ lock };
        return status == Status::Active;
    }

    bool HeelAware()
    {
        std::scoped_lock l{ lock };
        return status == Status::Active && flags.heelAware;
    }

    void OnHeightsAnnounced()
    {
        if (!heightsAnnounced.exchange(true)) {
            logger::info("OStim Anchor Align: this build reads SexLab P++ position heights (scenes made for a height difference can play).");
        }
    }

    void OnLeaveScenesAnnounced()
    {
        if (!leaveScenesAnnounced.exchange(true)) {
            logger::info("OStim Anchor Align: this build leaves scenes made for a height difference (Petite) alone.");
        }
    }

    void CheckRegistryScript()
    {
        bool found = false;
        const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        RE::BSTSmartPointer<RE::BSScript::ObjectTypeInfo> type;
        if (vm && vm->GetScriptObjectType(RE::BSFixedString("SexLabRegistry"), type) && type) {
            const auto funcs = type->GetGlobalFuncIter();
            for (std::uint32_t i = 0; funcs && i < type->GetNumGlobalFuncs(); ++i) {
                if (const auto& f = funcs[i].func; f && _stricmp(f->GetName().c_str(), "GetPositionHeights") == 0) {
                    found = true;
                    break;
                }
            }
        }
        registryDeclaresHeights = found;
        if (!found) {
            logger::warn("SexLabRegistry script without GetPositionHeights (an older SexLabRegistry.pex wins in the load order): OStim Anchor Align cannot read position heights.");
        }
    }

    bool ReadsHeights()
    {
        std::scoped_lock l{ lock };
        return Integration::OAA::ReadsHeights(status, heightsAnnounced, registryDeclaresHeights, flags);
    }

    bool CanLeaveScenes()
    {
        std::scoped_lock l{ lock };
        return Integration::OAA::CanLeaveScenes(status, leaveScenesAnnounced, registryDeclaresHeights);
    }

    bool LeavesHeightsAlone(const std::function<bool(std::string_view)>& a_hasTag)
    {
        std::scoped_lock l{ lock };
        return LeavesHeights(status, packedVersion, flags, a_hasTag);
    }

    std::string StatusLine()
    {
        std::scoped_lock l{ lock };
        return StatusLineLocked();
    }
}
