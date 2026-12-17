#include "SLPPatches.h"

#include "Integration/CumFX3D.h"
#include "Integration/Detect.h"
#include "Integration/IntegrationRules.h"
#include "Menu/MenuShell.h"

namespace Papyrus::Patches
{
    namespace
    {
        std::string Line(std::string_view a_name, bool a_on, std::string_view a_detail)
        {
            return std::format("{}|{}|{}", a_name, a_on ? "on" : "off", a_detail);
        }
    }

    std::string GetPatchVersion(RE::StaticFunctionTag*)
    {
        return "2.19.0-rso.2";
    }

    bool KeyTakenByOtherMod(RE::StaticFunctionTag*, int32_t a_key)
    {
        return a_key > 0 && Integration::CumFX3D::TakesKeyNow(static_cast<std::uint32_t>(a_key));
    }

    // Dwemer: menu
    bool SkseMenuActive(RE::StaticFunctionTag*)
    {
        return Menu::MenuShell::GetSingleton().Active();
    }

    // Dwemer: menu
    // The rules (groups, merged lines, warnings, hidden optional entries) live in Integration/IntegrationRules.h and the
    // detection in Integration/Detect.cpp (shared with the SKSE menu); this only formats the `name|on/off|detail` lines
    // the MCM page parses.
    std::vector<std::string> GetIntegrations(RE::StaticFunctionTag*)
    {
        std::vector<std::string> ret{};
        for (const auto& l : Integration::BuildIntegrations(Integration::Detect())) {
            // The MCM page reads the old Afterglow's "who paints" flag under the plain name "Afterglow"
            const std::string_view name = l.oldAfterglow ? std::string_view{ "Afterglow" } : std::string_view{ l.name };
            ret.push_back(Line(name, l.on, l.warning.empty() ? l.detail : std::format("{} ({})", l.detail, l.warning)));
        }
        return ret;
    }
}  // namespace Papyrus::Patches
