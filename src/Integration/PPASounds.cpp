#include "PPASounds.h"

#include "AccuratePenetrationAPI.h"

namespace Integration::PPASounds
{
    namespace
    {
        namespace API = AccuratePenetration::API;
        using Clock = std::chrono::steady_clock;

        // A penis that slips out between two strokes, or a short pause, does not bring the SexLab sound back.
        constexpr auto kHold = 1500ms;
        constexpr float kMinDepth = 0.5f;

        struct Contact
        {
            Clock::time_point body{};
            Clock::time_point oral{};
        };

        std::mutex g_lock;
        std::unordered_map<std::uint32_t, Contact> g_contacts;  // by the native handle of the receiving actor

        void Note(Contact& a_contact, const API::InteractionPartner& a_partner, Clock::time_point a_now)
        {
            using Site = API::PenetrationSite;
            switch (a_partner.site) {
            case Site::Mouth:
                if (a_partner.penetrationDepth >= kMinDepth) a_contact.oral = a_now;
                break;
            case Site::Vagina:
            case Site::Anus:
            case Site::Both:
                if (a_partner.penetrationDepth >= kMinDepth) a_contact.body = a_now;
                break;
            case Site::HandL:
            case Site::HandR:
            case Site::Hands:
                a_contact.body = a_now;
                break;
            default:
                break;
            }
        }

        void __cdecl OnUpdate(const API::AnimationUpdateEvent* a_event, void*)
        {
            if (!a_event || a_event->apiVersion != API::kVersion || a_event->size < sizeof(API::AnimationUpdateEvent)) {
                return;
            }
            const auto receiver = a_event->receiver.native_handle();
            std::scoped_lock lock{ g_lock };
            if (a_event->ending) {
                g_contacts.erase(receiver);
                return;
            }
            const auto now = Clock::now();
            auto& contact = g_contacts[receiver];
            if (a_event->selfInteraction) {
                Note(contact, *a_event->selfInteraction, now);
            }
            for (std::uint32_t i = 0; a_event->actors && i < a_event->actorCount; ++i) {
                Note(contact, a_event->actors[i], now);
            }
        }
    }

    void Connect()
    {
        const auto module = GetModuleHandleW(API::kPluginDLL);
        if (!module) {
            return;
        }
        using GetApi = const API::InterfaceV1*(__cdecl*)();
        const auto getApi = reinterpret_cast<GetApi>(GetProcAddress(module, API::kGetAPIFunctionNameV1));
        const auto* api = getApi ? getApi() : nullptr;
        const bool usable = api && api->version == API::kVersion && api->size >= sizeof(API::InterfaceV1) && api->RegisterAnimationUpdateListener;
        const bool connected = usable && api->RegisterAnimationUpdateListener(OnUpdate, nullptr) != 0;
        logger::info("Scene sound: PPA found, its reports are {}.", connected ? "used" : "not available, SexLab sounds stay on");
    }

    Thread::SceneSound::Acts GetVoiced(const std::vector<RE::Actor*>& a_actors)
    {
        Thread::SceneSound::Acts result{};
        const auto since = Clock::now() - kHold;
        std::scoped_lock lock{ g_lock };
        for (auto* actor : a_actors) {
            if (!actor) {
                continue;
            }
            if (const auto it = g_contacts.find(actor->GetHandle().native_handle()); it != g_contacts.end()) {
                result.body |= it->second.body > since;
                result.oral |= it->second.oral > since;
            }
        }
        return result;
    }
}
