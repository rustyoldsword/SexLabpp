#include "CumFX3D.h"

#include <filesystem>
#include <fstream>
#include <mutex>

namespace Integration::CumFX3D
{
    namespace
    {
        constexpr const char* iniPath{ "Data/SKSE/Plugins/3DCumFX.ini" };

        // Read again only when the file changes (3D CumFX re-reads it with its reload key in game too)
        std::mutex lock;
        Controls controls{};
        std::filesystem::file_time_type readAt{};
        bool read{ false };

        Controls Current()
        {
            std::scoped_lock guard{ lock };
            std::error_code ec;
            const auto stamp = std::filesystem::last_write_time(iniPath, ec);
            if (!read || (!ec && stamp != readAt)) {
                std::ifstream file{ iniPath, std::ios::binary };
                const std::string text = file ? std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} } : std::string{};
                controls = ParseIni(text);
                readAt = ec ? std::filesystem::file_time_type{} : stamp;
                read = true;
                logger::info("3D CumFX: controls {}, spray key {:X}, aim key {:X}, {}", controls.enabled ? "on" : "off", controls.sprayKey,
                    controls.aimKey, controls.onlyFreeCamera ? "free camera / first person only" : "any camera");
            }
            return controls;
        }
    }

    bool IsLoaded()
    {
        static const bool loaded = GetModuleHandleW(L"3DCumFX.dll") != nullptr;
        return loaded;
    }

    bool TakesKeyNow(std::uint32_t a_key)
    {
        if (!IsLoaded()) {
            return false;
        }
        const auto camera = RE::PlayerCamera::GetSingleton();
        const bool freeOrFirst = camera && (camera->IsInFreeCameraMode() || camera->IsInFirstPerson());
        return TakesKey(Current(), a_key, freeOrFirst);
    }

    std::string StatusLine()
    {
        if (!IsLoaded()) {
            return "Not installed";
        }
        const auto c = Current();
        if (!c.enabled) {
            return "Installed, its hand controls are off";
        }
        return std::format("Installed: its spray/aim keys ({:X}/{:X}) are left to it in scenes{}", c.sprayKey, c.aimKey,
            c.onlyFreeCamera ? " (free camera, first person)" : "");
    }
}
