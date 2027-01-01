#include "CbpcApi.h"

namespace Integration::Cbpc
{
    namespace
    {
        constexpr std::uint32_t kApiMessage = 0x9527C191;
        constexpr std::uint32_t kMinBuild = 10800;  // 1.8.0

        using GetApi = void* (*)(unsigned int a_revision);
    }

    Interface001* Acquire()
    {
        static Interface001* cached = nullptr;
        static bool          asked = false;
        if (asked) {
            return cached;
        }
        asked = true;

        GetApi getApi = nullptr;
        SKSE::GetMessagingInterface()->Dispatch(kApiMessage, &getApi, sizeof(getApi), "CBPC");
        if (!getApi) {
            return nullptr;
        }
        const auto api = static_cast<Interface001*>(getApi(1));
        if (!api || api->getBuildNumber() < kMinBuild) {
            return nullptr;
        }
        cached = api;
        return cached;
    }
}
