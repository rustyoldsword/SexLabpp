#include "Integration/DBReV.h"  // Dwemer: DBReV
#include "Integration/OAA.h"
#include "Integration/PPASounds.h"
#include "Menu/MenuShell.h"  // Dwemer: menu
#include "Papyrus/Papyrus.h"
#include "Registry/Library.h"
#include "Registry/Stats.h"
#include "Registry/Util/Scale.h"
#include "Registry/Util/Wardrobe.h"
#include "Serialization.h"
#include "Thread/Collision/CollisionHandler.h"
#include "Thread/Hooks.h"
#include "Thread/Interface/FurnSelectMenu.h"
#include "Thread/Interface/SceneHUD.h"
#include "Thread/Interface/StageSelectMenu.h"
#include "Thread/Interface/UI/Theme.h"
#include "Thread/Thread.h"
#include "UserData/StripData.h"
#include "Util/AsyncIO.h"

// class EventHandler :
// 	public Singleton<EventHandler>,
// 	public RE::BSTEventSink<RE::BSAnimationGraphEvent>
// {
// public:
// 	using EventResult = RE::BSEventNotifyControl;

// 	void Register()
// 	{
// 		RE::PlayerCharacter::GetSingleton()->AddAnimationGraphEventSink(this);
// 	}

// public:
// 	EventResult ProcessEvent(const RE::BSAnimationGraphEvent* a_event, RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override
// 	{
// 		if (!a_event || a_event->holder->IsNot(RE::FormType::ActorCharacter))
// 			return EventResult::kContinue;

// 		auto source = const_cast<RE::Actor*>(a_event->holder->As<RE::Actor>());
// 		if (source->IsWeaponDrawn())
// 			logger::info("Tag = {} | Payload = {}", a_event->tag, a_event->payload);
// 		return EventResult::kContinue;
// 	}
// };

// This is a clean fix for the CrosshairRefEvent papyrus spam without changing vanilla behavior..
// It's basically SKSE's pending fix: https://github.com/ianpatt/skse64/commit/a1a9746cabb68879edf0fb22ceae0973a240102d
class CrosshairEventFilter final :
  public Singleton<CrosshairEventFilter>,
  public RE::BSTEventSink<SKSE::CrosshairRefEvent>
{
    using EventResult = RE::BSEventNotifyControl;

  public:
    void Register()
    {
        const auto eventSource = SKSE::GetCrosshairRefEventSource();
        if (!eventSource) {
            logger::error("Unable to install crosshair event filter");
            return;
        }

        eventSource->PrependEventSink(this);
        logger::info("Installed crosshair event filter");
    }

    EventResult ProcessEvent(const SKSE::CrosshairRefEvent* a_event, RE::BSTEventSource<SKSE::CrosshairRefEvent>*) override
    {
        if (!a_event)
            return EventResult::kContinue;

        const bool sendEvent = a_event->crosshairRef || _hasCrosshairRef;
        _hasCrosshairRef = static_cast<bool>(a_event->crosshairRef);
        return sendEvent ? EventResult::kContinue : EventResult::kStop;
    }

  private:
    bool _hasCrosshairRef{ false };
};

class NativePlayerVoiceSync final :
  public Singleton<NativePlayerVoiceSync>,
  public RE::BSTEventSink<RE::MenuOpenCloseEvent>
{
  public:
    void Register()
    {
        if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(this);
    }

    static void QueueSync()
    {
        SKSE::GetTaskInterface()->AddTask([] { Registry::Library::GetSingleton()->SynchronizePlayerVoice(); });
    }

    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (a_event && !a_event->opening && a_event->menuName == "RaceSex Menu") QueueSync();
        return RE::BSEventNotifyControl::kContinue;
    }
};

static void SKSEMessageHandler(SKSE::MessagingInterface::Message* message)
{
    switch (message->type) {
    case SKSE::MessagingInterface::kPostLoad:
        if (Thread::Interface::SceneHUD::GetSingleton().Register()) {
            Thread::Interface::FurnSelectMenu::GetSingleton().Register();
            Thread::Interface::StageSelectMenu::GetSingleton().Register();
            Menu::MenuShell::GetSingleton().Register();  // Dwemer: menu
        }
        break;
    case SKSE::MessagingInterface::kDataLoaded:
        Thread::Interface::UI::Theme::Load();
        Settings::Initialize();
        Integration::OAA::CheckRegistryScript();
        Integration::OAA::Detect();
        Integration::PPASounds::Connect();  // Dwemer: no SexLab sound over the acts PPA voices
        if (!GameForms::LoadData()) {
            logger::critical("Unable to load esp objects");
            const auto err =
                "Some game objects could not be loaded. This is usually due to a required game plugin not being loaded in your game."
                "See the SexLabUtil.log for more information about which form failed to load."
                "\n\nExit Game now? (Recommended yes)";
            if (REX::W32::MessageBoxA(nullptr, err, "SexLab p+ Load Data", 0x00000004) == 6)
                std::_Exit(EXIT_FAILURE);
            return;
        }
        Thread::Hooks::Install();
        Thread::Collision::CollisionHandler::Install();
        Integration::DBReV::Install();  // Dwemer: DBReV - NPC dialogue gate during scenes
        Registry::Library::GetSingleton()->Initialize();
        NativePlayerVoiceSync::GetSingleton()->Register();
        Registry::Statistics::StatisticsData::GetSingleton()->Register();
        UserData::StripData::GetSingleton()->Load();
        Registry::Wardrobe::GetSingleton()->Load();
        break;
    case SKSE::MessagingInterface::kSaveGame:
        // One worker runs the saves one after another (two quick saves never write the same file at once);
        // every file is replaced only when its new version is complete.
        Util::AsyncIO::Submit([]() {
            Settings::Save();
            Registry::Library::GetSingleton()->Save();
            UserData::StripData::GetSingleton()->Save();
            Registry::Wardrobe::GetSingleton()->Save();
        });
        break;
    case SKSE::MessagingInterface::kPreLoadGame:
        // Dwemer: pult - a load in mouse mode must not leave input captured by a scene UI of the old session
        Thread::Interface::SceneHUD::GetSingleton().ResetForLoad();
        Menu::MenuShell::GetSingleton().ResetForLoad();  // Dwemer: menu
        break;
    case SKSE::MessagingInterface::kPostLoadGame:
        // EventHandler::GetSingleton()->Register();
        // Scene actors of a mid-scene save (RemoveScale also drops their heel compensation), then the rest
        Thread::Instance::RestoreActorsAfterLoad();
        Registry::Scale::GetSingleton()->CleanupStaleHeels();
        NativePlayerVoiceSync::QueueSync();
        break;
    case SKSE::MessagingInterface::kNewGame:
        Menu::MenuShell::GetSingleton().ResetForLoad();  // Dwemer: menu
        Registry::Scale::GetSingleton()->CleanupStaleHeels();  // states of the session quit to the menu
        NativePlayerVoiceSync::QueueSync();
        break;
    }
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
    constexpr auto PLUGIN_NAME = "SexLabUtil"sv;
    const auto InitLogger = [&]() -> bool {
#ifndef NDEBUG
        auto sink = std::make_shared<spdlog::sinks::msvc_sink_mt>();
#else
        auto path = logger::log_directory();
        if (!path)
            return false;
        *path /= std::format("{}.log", PLUGIN_NAME);
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
#endif
        auto log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(log));
#ifndef NDEBUG
        spdlog::set_pattern("%s(%#): [%T] [%^%l%$] %v"s);
#else
        spdlog::set_pattern("[%T] [%^%l%$] %v"s);
#endif
        return true;
    };

    if (a_skse->IsEditor()) {
        logger::critical("Loaded in editor, marking as incompatible");
        return false;
    } else if (!InitLogger()) {
        logger::critical("Failed to initialize logger");
        return false;
    }

    SKSE::Init(a_skse, { .log = false, .trampoline = true, .trampolineSize = 64 });

    // Fixed on newer SKSE versions
    if (!REL::Module::IsAtLeast(SKSE::RUNTIME_SSE_1_7_99)) {
        CrosshairEventFilter::GetSingleton()->Register();
    }
    logger::info("{} loaded", PLUGIN_NAME);

    const auto msging = SKSE::GetMessagingInterface();
    if (!msging->RegisterListener("SKSE", SKSEMessageHandler)) {
        logger::critical("Failed to register Listener");
        return false;
    }
    // OStim Anchor Align builds that read SexLabRegistry.GetPositionHeights say so after load (not required)
    msging->RegisterListener("OStimAnchorAlign", [](SKSE::MessagingInterface::Message* a_msg) {
        if (a_msg && a_msg->type == Integration::OAA::kReadsPositionHeights) {
            Integration::OAA::OnHeightsAnnounced();
        } else if (a_msg && a_msg->type == Integration::OAA::kLeavesScenesAlone) {
            Integration::OAA::OnLeaveScenesAnnounced();
        }
    });

    if (!Papyrus::Register()) {
        logger::critical("Failed to register papyrus functions");
        return false;
    }

    const auto serialization = SKSE::GetSerializationInterface();
    serialization->SetUniqueID('slpp');
    serialization->SetSaveCallback(Serialization::Serialize::SaveCallback);
    serialization->SetLoadCallback(Serialization::Serialize::LoadCallback);
    serialization->SetRevertCallback(Serialization::Serialize::RevertCallback);
    serialization->SetFormDeleteCallback(Serialization::Serialize::FormDeleteCallback);

    logger::info("Initialization complete");

    return true;
}
